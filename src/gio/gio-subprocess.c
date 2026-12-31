/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK GIO GSubprocess / GSubprocessLauncher.
 *
 * POSIX fork/exec implementation with pipe/file/silence/merge stdio modes,
 * environment/cwd/fd setup, synchronous and GTask-based asynchronous wait and
 * communicate APIs.  No shell is involved; argv is executed directly.
 */
#include "gio-private.h"

#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <pthread.h>
#include <signal.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/syscall.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

#ifndef CLOSE_RANGE_CLOEXEC
#define CLOSE_RANGE_CLOEXEC (1U << 2)
#endif

/* ------------------------------------------------------------------ */
/* Types and private data                                              */
/* ------------------------------------------------------------------ */

typedef struct {
	pid_t pid;
	gboolean reaped;
	gint wait_status;
	GOutputStream *stdin_pipe;
	GInputStream *stdout_pipe;
	GInputStream *stderr_pipe;
	gchar *identifier;
	GMutex lock;
} GSubprocessPrivate;

typedef struct {
	gint source_fd;
	gint target_fd;
} DTKFdMap;

typedef struct {
	GSubprocessFlags flags;
	gchar **env;
	gchar *cwd;
	gchar *stdin_path;
	gchar *stdout_path;
	gchar *stderr_path;
	gint stdin_fd;
	gint stdout_fd;
	gint stderr_fd;
	GPtrArray *fd_maps; /* DTKFdMap* */
	GSpawnChildSetupFunc child_setup;
	gpointer child_data;
	GDestroyNotify child_destroy;
	gboolean closed;
} GSubprocessLauncherPrivate;

#ifndef G_TYPE_SUBPROCESS_FLAGS
#define G_TYPE_SUBPROCESS_FLAGS 0 /* enum only; flags helpers use G_TYPE_FLAGS */
#endif

static GSubprocessPrivate *subprocess_get_priv(GSubprocess *subprocess)
{
	return g_type_instance_get_private((GTypeInstance *)subprocess,
					   G_TYPE_SUBPROCESS);
}

static GSubprocessLauncherPrivate *launcher_get_priv(GSubprocessLauncher *launcher)
{
	return g_type_instance_get_private((GTypeInstance *)launcher,
					   G_TYPE_SUBPROCESS_LAUNCHER);
}

G_DEFINE_TYPE_WITH_PRIVATE(GSubprocess, g_subprocess, G_TYPE_OBJECT)
G_DEFINE_TYPE_WITH_PRIVATE(GSubprocessLauncher, g_subprocess_launcher, G_TYPE_OBJECT)

/* ------------------------------------------------------------------ */
/* Error helpers                                                        */
/* ------------------------------------------------------------------ */

static GSpawnError spawn_errno_code(gint err)
{
	switch (err) {
	case EACCES:
	case EPERM:
		return err == EACCES ? G_SPAWN_ERROR_ACCES : G_SPAWN_ERROR_PERM;
	case ENOENT:
		return G_SPAWN_ERROR_NOENT;
	case ENOTDIR:
		return G_SPAWN_ERROR_NOTDIR;
	case ENOEXEC:
		return G_SPAWN_ERROR_NOEXEC;
	case E2BIG:
		return G_SPAWN_ERROR_TOO_BIG;
	case ENAMETOOLONG:
		return G_SPAWN_ERROR_NAMETOOLONG;
	case ENOMEM:
		return G_SPAWN_ERROR_NOMEM;
	case ELOOP:
		return G_SPAWN_ERROR_LOOP;
	case ETXTBSY:
		return G_SPAWN_ERROR_TXTBUSY;
	case EMFILE:
		return G_SPAWN_ERROR_MFILE;
	case ENFILE:
		return G_SPAWN_ERROR_NFILE;
	case EISDIR:
		return G_SPAWN_ERROR_ISDIR;
	case EINVAL:
		return G_SPAWN_ERROR_INVAL;
	case EIO:
		return G_SPAWN_ERROR_IO;
	default:
		return G_SPAWN_ERROR_FAILED;
	}
}

static void set_spawn_error(GError **error, gint err, const gchar *format, ...)
	G_GNUC_PRINTF(3, 4);

static void set_spawn_error(GError **error, gint err, const gchar *format, ...)
{
	if (!error || *error)
		return;
	va_list ap;
	va_start(ap, format);
	gchar *prefix = g_strdup_vprintf(format, ap);
	va_end(ap);
	gchar *msg = g_strdup_printf("%s: %s", prefix, g_strerror(err));
	g_set_error_literal(error, G_SPAWN_ERROR, spawn_errno_code(err), msg);
	g_free(prefix);
	g_free(msg);
}

static void set_io_error(GError **error, GIOErrorEnum code, const gchar *message)
{
	if (error && !*error)
		g_set_error_literal(error, G_IO_ERROR, code, message);
}

/* ------------------------------------------------------------------ */
/* Executable resolution (in parent, before fork)                      */
/* ------------------------------------------------------------------ */

static const gchar *env_lookup(char **envp, const gchar *name, gsize name_len)
{
	if (!envp)
		return NULL;
	for (gsize i = 0; envp[i]; i++) {
		if (strncmp(envp[i], name, name_len) == 0 && envp[i][name_len] == '=')
			return envp[i] + name_len + 1;
	}
	return NULL;
}

static gchar *resolve_program(const gchar *program, char **envp, GError **error)
{
	if (!program || !*program) {
		set_io_error(error, G_IO_ERROR_INVALID_ARGUMENT, "Program name is empty");
		return NULL;
	}
	if (strchr(program, '/')) {
		struct stat st;
		if (stat(program, &st) != 0) {
			set_spawn_error(error, errno, "Failed to execute child process \"%s\"",
					program);
			return NULL;
		}
		if (S_ISDIR(st.st_mode)) {
			set_spawn_error(error, EISDIR, "Failed to execute child process \"%s\"",
					program);
			return NULL;
		}
		if (access(program, X_OK) != 0) {
			set_spawn_error(error, errno, "Failed to execute child process \"%s\"",
					program);
			return NULL;
		}
		return g_strdup(program);
	}

	const gchar *path_env = env_lookup(envp, "PATH", 4);
	if (!path_env || !*path_env)
		path_env = "/usr/local/bin:/usr/bin:/bin";
	gboolean saw_eacces = FALSE;
	const gchar *p = path_env;
	while (TRUE) {
		const gchar *colon = strchr(p, ':');
		gsize dlen = colon ? (gsize)(colon - p) : strlen(p);
		gchar *dir = dlen ? g_strndup(p, dlen) : g_strdup(".");
		gchar *candidate = g_build_filename(dir, program, NULL);
		g_free(dir);
		struct stat st;
		if (stat(candidate, &st) == 0 && !S_ISDIR(st.st_mode)) {
			if (access(candidate, X_OK) == 0)
				return candidate;
			saw_eacces = TRUE;
		}
		g_free(candidate);
		if (!colon)
			break;
		p = colon + 1;
	}
	set_spawn_error(error, saw_eacces ? EACCES : ENOENT,
			"Failed to execute child process \"%s\"", program);
	return NULL;
}

/* ------------------------------------------------------------------ */
/* Spawn implementation                                                */
/* ------------------------------------------------------------------ */

static void close_fd_checked(gint fd)
{
	if (fd >= 0)
		close(fd);
}

static void install_child_fd(gint src, gint dst, gboolean *failed, gint *fail_errno)
{
	if (src < 0 || *failed)
		return;
	if (src == dst) {
		int flags = fcntl(dst, F_GETFD);
		if (flags < 0 || fcntl(dst, F_SETFD, flags & ~FD_CLOEXEC) < 0) {
			*failed = TRUE;
			*fail_errno = errno;
		}
		return;
	}
	if (dup2(src, dst) < 0) {
		*failed = TRUE;
		*fail_errno = errno;
	}
}

static void child_mark_extra_cloexec(const gint *keep, guint n_keep)
{
#ifdef SYS_close_range
	if (syscall(SYS_close_range, 3U, ~0U, CLOSE_RANGE_CLOEXEC) == 0) {
		for (guint i = 0; i < n_keep; i++) {
			if (keep[i] >= 3)
				fcntl(keep[i], F_SETFD, 0);
		}
		return;
	}
#endif
	long max_fd = sysconf(_SC_OPEN_MAX);
	if (max_fd < 0 || max_fd > 65536)
		max_fd = 1024;
	for (long fd = 3; fd < max_fd; fd++) {
		gboolean is_keep = FALSE;
		for (guint i = 0; i < n_keep; i++) {
			if (keep[i] == (gint)fd) {
				is_keep = TRUE;
				break;
			}
		}
		if (!is_keep)
			fcntl((gint)fd, F_SETFD, FD_CLOEXEC);
	}
}

static void child_fail(gint err_fd, gint err)
{
	ssize_t ignored = write(err_fd, &err, sizeof(err));
	(void)ignored;
	_exit(127);
}

static gint open_stdio_path(const gchar *path, gboolean input, GError **error)
{
	int flags = input ? O_RDONLY : (O_WRONLY | O_CREAT | O_TRUNC);
	int fd;
	do {
		fd = open(path, flags | O_CLOEXEC, 0666);
	} while (fd < 0 && errno == EINTR);
	if (fd < 0) {
		set_spawn_error(error, errno, "Failed to open \"%s\"", path);
		return -1;
	}
	return fd;
}

static GSubprocess *dtk_spawn_subprocess(const gchar *const *argv,
					 GSubprocessFlags flags,
					 char **envp,
					 const gchar *cwd,
					 const gchar *stdin_path, gint stdin_fd,
					 const gchar *stdout_path, gint stdout_fd,
					 const gchar *stderr_path, gint stderr_fd,
					 const GPtrArray *fd_maps,
					 GSpawnChildSetupFunc child_setup,
					 gpointer child_data,
					 GError **error)
{
	if (!argv || !argv[0]) {
		set_io_error(error, G_IO_ERROR_INVALID_ARGUMENT, "argv must not be empty");
		return NULL;
	}
	if (((flags & G_SUBPROCESS_FLAGS_STDIN_PIPE) &&
	     (flags & G_SUBPROCESS_FLAGS_STDIN_INHERIT)) ||
	    ((flags & G_SUBPROCESS_FLAGS_STDOUT_PIPE) &&
	     (flags & G_SUBPROCESS_FLAGS_STDOUT_SILENCE)) ||
	    ((flags & G_SUBPROCESS_FLAGS_STDERR_PIPE) &&
	     (flags & G_SUBPROCESS_FLAGS_STDERR_SILENCE)) ||
	    ((flags & G_SUBPROCESS_FLAGS_STDERR_MERGE) &&
	     (flags & (G_SUBPROCESS_FLAGS_STDERR_PIPE |
		       G_SUBPROCESS_FLAGS_STDERR_SILENCE)))) {
		set_io_error(error, G_IO_ERROR_INVALID_ARGUMENT,
			     "Conflicting GSubprocessFlags specified");
		return NULL;
	}
	GError *local_error = NULL;
	gchar *resolved = resolve_program(argv[0], envp, &local_error);
	if (!resolved) {
		if (error && !*error)
			g_propagate_error(error, local_error);
		else
			g_clear_error(&local_error);
		return NULL;
	}

	int errpipe[2] = { -1, -1 };
	/* Parent-side endpoints exposed as streams. */
	gint parent_stdin = -1, parent_stdout = -1, parent_stderr = -1;
	/* Descriptors the child should use for 0/1/2 (-1 = leave inherited). */
	gint child_in = -1, child_out = -1, child_err = -1;
	gboolean merge_stderr = FALSE;
	/* Descriptors created in the parent that parent must close after fork. */
	gint close_after_fork[8];
	guint n_close_after = 0;
	gint *child_fd_targets = NULL;
	guint n_child_targets = 0;

#define TRACK_CLOSE(fd_) \
	do { \
		if ((fd_) >= 0 && n_close_after < G_N_ELEMENTS(close_after_fork)) \
			close_after_fork[n_close_after++] = (fd_); \
	} while (0)

	if (pipe2(errpipe, O_CLOEXEC) != 0) {
		set_spawn_error(error, errno, "Failed to create pipe");
		goto fail;
	}

	/* stdin */
	if (stdin_fd >= 0) {
		child_in = stdin_fd;
	} else if (stdin_path) {
		child_in = open_stdio_path(stdin_path, TRUE, &local_error);
		if (child_in < 0)
			goto fail_local;
		TRACK_CLOSE(child_in);
	} else if (flags & G_SUBPROCESS_FLAGS_STDIN_PIPE) {
		int p[2];
		if (pipe2(p, O_CLOEXEC) != 0) {
			set_spawn_error(error, errno, "Failed to create stdin pipe");
			goto fail;
		}
		child_in = p[0];
		parent_stdin = p[1];
		TRACK_CLOSE(p[0]);
	} else if (!(flags & G_SUBPROCESS_FLAGS_STDIN_INHERIT)) {
		int fd = open("/dev/null", O_RDONLY | O_CLOEXEC);
		if (fd < 0) {
			set_spawn_error(error, errno, "Failed to open /dev/null");
			goto fail;
		}
		child_in = fd;
		TRACK_CLOSE(fd);
	}

	/* stdout */
	if (stdout_fd >= 0) {
		child_out = stdout_fd;
	} else if (stdout_path) {
		child_out = open_stdio_path(stdout_path, FALSE, &local_error);
		if (child_out < 0)
			goto fail_local;
		TRACK_CLOSE(child_out);
	} else if (flags & G_SUBPROCESS_FLAGS_STDOUT_PIPE) {
		int p[2];
		if (pipe2(p, O_CLOEXEC) != 0) {
			set_spawn_error(error, errno, "Failed to create stdout pipe");
			goto fail;
		}
		child_out = p[1];
		parent_stdout = p[0];
		TRACK_CLOSE(p[1]);
	} else if (flags & G_SUBPROCESS_FLAGS_STDOUT_SILENCE) {
		int fd = open("/dev/null", O_WRONLY | O_CLOEXEC);
		if (fd < 0) {
			set_spawn_error(error, errno, "Failed to open /dev/null");
			goto fail;
		}
		child_out = fd;
		TRACK_CLOSE(fd);
	}

	/* stderr */
	if (stderr_fd >= 0) {
		child_err = stderr_fd;
	} else if (stderr_path) {
		child_err = open_stdio_path(stderr_path, FALSE, &local_error);
		if (child_err < 0)
			goto fail_local;
		TRACK_CLOSE(child_err);
	} else if (flags & G_SUBPROCESS_FLAGS_STDERR_MERGE) {
		merge_stderr = TRUE;
	} else if (flags & G_SUBPROCESS_FLAGS_STDERR_PIPE) {
		int p[2];
		if (pipe2(p, O_CLOEXEC) != 0) {
			set_spawn_error(error, errno, "Failed to create stderr pipe");
			goto fail;
		}
		child_err = p[1];
		parent_stderr = p[0];
		TRACK_CLOSE(p[1]);
	} else if (flags & G_SUBPROCESS_FLAGS_STDERR_SILENCE) {
		int fd = open("/dev/null", O_WRONLY | O_CLOEXEC);
		if (fd < 0) {
			set_spawn_error(error, errno, "Failed to open /dev/null");
			goto fail;
		}
		child_err = fd;
		TRACK_CLOSE(fd);
	}

	gsize n_maps = fd_maps ? fd_maps->len : 0;
	if (n_maps > 0) {
		child_fd_targets = g_new0(gint, n_maps);
		for (guint i = 0; i < n_maps; i++) {
			DTKFdMap *m = g_ptr_array_index(fd_maps, i);
			child_fd_targets[n_child_targets++] = m->target_fd;
		}
	}

	pid_t pid = fork();
	if (pid < 0) {
		set_spawn_error(error, errno, "Failed to fork");
		goto fail;
	}
	if (pid == 0) {
		/* Child: async-signal-safe-ish setup only. */
		close(errpipe[0]);
		gboolean failed = FALSE;
		gint fail_errno = 0;
		if (child_in >= 0)
			install_child_fd(child_in, STDIN_FILENO, &failed, &fail_errno);
		if (!failed && child_out >= 0)
			install_child_fd(child_out, STDOUT_FILENO, &failed, &fail_errno);
		if (!failed) {
			if (merge_stderr) {
				if (dup2(STDOUT_FILENO, STDERR_FILENO) < 0) {
					failed = TRUE;
					fail_errno = errno;
				}
			} else if (child_err >= 0) {
				install_child_fd(child_err, STDERR_FILENO, &failed,
						 &fail_errno);
			}
		}
		for (guint i = 0; i < n_maps && !failed; i++) {
			DTKFdMap *m = g_ptr_array_index(fd_maps, i);
			install_child_fd(m->source_fd, m->target_fd, &failed, &fail_errno);
		}
		if (!failed && cwd && chdir(cwd) != 0) {
			failed = TRUE;
			fail_errno = errno;
		}
		if (!failed && child_setup)
			child_setup(child_data);
		if (failed)
			child_fail(errpipe[1], fail_errno);

		/* Close inherited unrelated descriptors unless INHERIT_FDS. */
		if (!(flags & G_SUBPROCESS_FLAGS_INHERIT_FDS)) {
			gint keep[16];
			guint n_keep = 0;
			for (guint i = 0; i < n_maps && n_keep < G_N_ELEMENTS(keep); i++) {
				DTKFdMap *m = g_ptr_array_index(fd_maps, i);
				if (m->target_fd >= 3)
					keep[n_keep++] = m->target_fd;
			}
			child_mark_extra_cloexec(keep, n_keep);
		}
		char *const empty_env[] = { NULL };
		char *const *child_env = envp ? envp : empty_env;
		execve(resolved, (char *const *)argv, child_env);
		child_fail(errpipe[1], errno);
	}

	/* Parent */
	close(errpipe[1]);
	errpipe[1] = -1;
	for (guint i = 0; i < n_close_after; i++)
		close_fd_checked(close_after_fork[i]);
	g_free(child_fd_targets);
	child_fd_targets = NULL;

	gint child_errno = 0;
	ssize_t n;
	do {
		n = read(errpipe[0], &child_errno, sizeof(child_errno));
	} while (n < 0 && errno == EINTR);
	close(errpipe[0]);
	errpipe[0] = -1;
	if (n == (ssize_t)sizeof(child_errno)) {
		int status;
		while (waitpid(pid, &status, 0) < 0 && errno == EINTR)
			;
		set_spawn_error(error, child_errno, "Failed to execute child process \"%s\"",
				argv[0]);
		goto fail;
	}

	GSubprocess *sub = g_object_new(G_TYPE_SUBPROCESS, NULL);
	GSubprocessPrivate *priv = subprocess_get_priv(sub);
	priv->pid = pid;
	priv->identifier = g_strdup_printf("%d", (int)pid);
	priv->wait_status = 0;
	if (parent_stdin >= 0) {
		priv->stdin_pipe = G_OUTPUT_STREAM(dtk_file_output_stream_new(parent_stdin));
		parent_stdin = -1;
	}
	if (parent_stdout >= 0) {
		priv->stdout_pipe = G_INPUT_STREAM(dtk_file_input_stream_new(parent_stdout));
		parent_stdout = -1;
	}
	if (parent_stderr >= 0) {
		priv->stderr_pipe = G_INPUT_STREAM(dtk_file_input_stream_new(parent_stderr));
		parent_stderr = -1;
	}
	g_free(resolved);
	return sub;

fail_local:
	if (error && !*error && local_error)
		g_propagate_error(error, local_error);
	else
		g_clear_error(&local_error);
fail:
	if (errpipe[0] >= 0)
		close(errpipe[0]);
	if (errpipe[1] >= 0)
		close(errpipe[1]);
	for (guint i = 0; i < n_close_after; i++)
		close_fd_checked(close_after_fork[i]);
	close_fd_checked(parent_stdin);
	close_fd_checked(parent_stdout);
	close_fd_checked(parent_stderr);
	g_free(child_fd_targets);
	g_free(resolved);
#undef TRACK_CLOSE
	return NULL;
}

/* ------------------------------------------------------------------ */
/* GSubprocess lifecycle                                               */
/* ------------------------------------------------------------------ */

static void *reap_detached_thread(void *data)
{
	uintptr_t pid_val = (uintptr_t)data;
	pid_t pid = (pid_t)pid_val;
	int status;
	while (waitpid(pid, &status, 0) < 0 && errno == EINTR)
		;
	return NULL;
}

static void g_subprocess_finalize(GObject *object)
{
	GSubprocess *sub = G_SUBPROCESS(object);
	GSubprocessPrivate *priv = subprocess_get_priv(sub);
	g_clear_object(&priv->stdin_pipe);
	g_clear_object(&priv->stdout_pipe);
	g_clear_object(&priv->stderr_pipe);
	if (!priv->reaped && priv->pid > 0) {
		int status;
		pid_t r = waitpid(priv->pid, &status, WNOHANG);
		if (r == priv->pid) {
			priv->reaped = TRUE;
		} else if (r == 0) {
			pthread_t tid;
			pthread_attr_t attr;
			pthread_attr_init(&attr);
			pthread_attr_setdetachstate(&attr, PTHREAD_CREATE_DETACHED);
			if (pthread_create(&tid, &attr, reap_detached_thread,
					   (void *)(uintptr_t)priv->pid) != 0)
				g_warning("GSubprocess: failed to spawn reaper thread");
			pthread_attr_destroy(&attr);
		}
	}
	g_free(priv->identifier);
	g_mutex_clear(&priv->lock);
	G_OBJECT_CLASS(g_subprocess_parent_class)->finalize(object);
}

static void g_subprocess_class_init(GSubprocessClass *klass)
{
	(void)klass;
	G_OBJECT_CLASS(klass)->finalize = g_subprocess_finalize;
}

static void g_subprocess_init(GSubprocess *self)
{
	GSubprocessPrivate *priv = subprocess_get_priv(self);
	g_mutex_init(&priv->lock);
	priv->pid = -1;
}

static GSubprocess *spawn_from_argv(const gchar *const *argv, GSubprocessFlags flags,
				    GError **error)
{
	GSubprocessLauncher *launcher = g_subprocess_launcher_new(flags);
	GSubprocess *sub = g_subprocess_launcher_spawnv(launcher, argv, error);
	g_object_unref(launcher);
	return sub;
}

GSubprocess *g_subprocess_newv(const gchar *const *argv, GSubprocessFlags flags,
			       GError **error)
{
	return spawn_from_argv(argv, flags, error);
}

GSubprocess *g_subprocess_new(GSubprocessFlags flags, GError **error, const gchar *argv0, ...)
{
	if (!argv0) {
		set_io_error(error, G_IO_ERROR_INVALID_ARGUMENT, "argv0 must not be NULL");
		return NULL;
	}
	GPtrArray *args = g_ptr_array_new();
	g_ptr_array_add(args, (gpointer)argv0);
	va_list ap;
	va_start(ap, argv0);
	const gchar *arg;
	while ((arg = va_arg(ap, const gchar *)) != NULL)
		g_ptr_array_add(args, (gpointer)arg);
	va_end(ap);
	g_ptr_array_add(args, NULL);
	GSubprocess *sub = spawn_from_argv((const gchar *const *)args->pdata, flags,
					   error);
	g_ptr_array_free(args, TRUE);
	return sub;
}

GOutputStream *g_subprocess_get_stdin_pipe(GSubprocess *subprocess)
{
	g_return_val_if_fail(G_IS_SUBPROCESS(subprocess), NULL);
	return subprocess_get_priv(subprocess)->stdin_pipe;
}

GInputStream *g_subprocess_get_stdout_pipe(GSubprocess *subprocess)
{
	g_return_val_if_fail(G_IS_SUBPROCESS(subprocess), NULL);
	return subprocess_get_priv(subprocess)->stdout_pipe;
}

GInputStream *g_subprocess_get_stderr_pipe(GSubprocess *subprocess)
{
	g_return_val_if_fail(G_IS_SUBPROCESS(subprocess), NULL);
	return subprocess_get_priv(subprocess)->stderr_pipe;
}

const gchar *g_subprocess_get_identifier(GSubprocess *subprocess)
{
	g_return_val_if_fail(G_IS_SUBPROCESS(subprocess), NULL);
	return subprocess_get_priv(subprocess)->identifier;
}

void g_subprocess_send_signal(GSubprocess *subprocess, gint signal_num)
{
	g_return_if_fail(G_IS_SUBPROCESS(subprocess));
	GSubprocessPrivate *priv = subprocess_get_priv(subprocess);
	g_mutex_lock(&priv->lock);
	gboolean reaped = priv->reaped;
	pid_t pid = priv->pid;
	g_mutex_unlock(&priv->lock);
	if (reaped || pid <= 0) {
		g_warning("g_subprocess_send_signal: process has already exited");
		return;
	}
	if (kill(pid, signal_num) != 0)
		g_warning("g_subprocess_send_signal: %s", g_strerror(errno));
}

void g_subprocess_force_exit(GSubprocess *subprocess)
{
	g_return_if_fail(G_IS_SUBPROCESS(subprocess));
	GSubprocessPrivate *priv = subprocess_get_priv(subprocess);
	g_mutex_lock(&priv->lock);
	gboolean reaped = priv->reaped;
	pid_t pid = priv->pid;
	g_mutex_unlock(&priv->lock);
	if (reaped || pid <= 0)
		return;
	if (kill(pid, SIGKILL) != 0 && errno != ESRCH)
		g_warning("g_subprocess_force_exit: %s", g_strerror(errno));
}

/* ------------------------------------------------------------------ */
/* Wait / status                                                       */
/* ------------------------------------------------------------------ */

static gboolean subprocess_wait_internal(GSubprocess *subprocess, GCancellable *cancellable,
					 GError **error)
{
	GSubprocessPrivate *priv = subprocess_get_priv(subprocess);
	for (;;) {
		g_mutex_lock(&priv->lock);
		if (priv->reaped) {
			g_mutex_unlock(&priv->lock);
			return TRUE;
		}
		int status = 0;
		pid_t r = waitpid(priv->pid, &status, WNOHANG);
		if (r == priv->pid) {
			priv->wait_status = status;
			priv->reaped = TRUE;
			g_mutex_unlock(&priv->lock);
			return TRUE;
		}
		if (r < 0) {
			if (errno == EINTR) {
				g_mutex_unlock(&priv->lock);
				continue;
			}
			if (errno == ECHILD) {
				/* Someone else reaped the child (e.g. SIGCHLD handler). */
				priv->reaped = TRUE;
				g_mutex_unlock(&priv->lock);
				return TRUE;
			}
			gint err = errno;
			g_mutex_unlock(&priv->lock);
			if (error && !*error)
				g_set_error(error, G_IO_ERROR, G_IO_ERROR_FAILED,
					    "waitpid failed: %s", g_strerror(err));
			return FALSE;
		}
		g_mutex_unlock(&priv->lock);
		if (cancellable && g_cancellable_set_error_if_cancelled(cancellable, error))
			return FALSE;
		struct timespec ts = { 0, 5000000L };
		nanosleep(&ts, NULL);
	}
}

gboolean g_subprocess_wait(GSubprocess *subprocess, GCancellable *cancellable, GError **error)
{
	g_return_val_if_fail(G_IS_SUBPROCESS(subprocess), FALSE);
	return subprocess_wait_internal(subprocess, cancellable, error);
}

gboolean g_subprocess_wait_check(GSubprocess *subprocess, GCancellable *cancellable,
				 GError **error)
{
	g_return_val_if_fail(G_IS_SUBPROCESS(subprocess), FALSE);
	if (!subprocess_wait_internal(subprocess, cancellable, error))
		return FALSE;
	GSubprocessPrivate *priv = subprocess_get_priv(subprocess);
	return g_spawn_check_wait_status(priv->wait_status, error);
}

typedef struct {
	gboolean check;
} WaitTaskData;

static void wait_task_func(GTask *task, gpointer source_object, gpointer task_data,
			   GCancellable *cancellable)
{
	GSubprocess *sub = G_SUBPROCESS(source_object);
	WaitTaskData *data = task_data;
	GError *error = NULL;
	gboolean ok = data && data->check ?
			      g_subprocess_wait_check(sub, cancellable, &error) :
			      g_subprocess_wait(sub, cancellable, &error);
	if (ok)
		g_task_return_boolean(task, TRUE);
	else
		g_task_return_error(task, error ? error : g_error_new_literal(
			G_IO_ERROR, G_IO_ERROR_FAILED, "wait failed"));
}

static void subprocess_wait_async_impl(GSubprocess *subprocess, gboolean check,
				       GCancellable *cancellable,
				       GAsyncReadyCallback callback, gpointer user_data)
{
	g_return_if_fail(G_IS_SUBPROCESS(subprocess));
	GTask *task = g_task_new(subprocess, cancellable, callback, user_data);
	g_task_set_source_tag(task, (gpointer)(check ? g_subprocess_wait_check_async :
					       g_subprocess_wait_async));
	WaitTaskData *data = g_new0(WaitTaskData, 1);
	data->check = check;
	g_task_set_task_data(task, data, g_free);
	g_task_run_in_thread(task, wait_task_func);
	g_object_unref(task);
}

void g_subprocess_wait_async(GSubprocess *subprocess, GCancellable *cancellable,
			     GAsyncReadyCallback callback, gpointer user_data)
{
	subprocess_wait_async_impl(subprocess, FALSE, cancellable, callback, user_data);
}

gboolean g_subprocess_wait_finish(GSubprocess *subprocess, GAsyncResult *result, GError **error)
{
	g_return_val_if_fail(G_IS_SUBPROCESS(subprocess), FALSE);
	g_return_val_if_fail(G_IS_TASK(result), FALSE);
	g_return_val_if_fail(g_task_is_valid(result, subprocess), FALSE);
	return g_task_propagate_boolean(G_TASK(result), error);
}

void g_subprocess_wait_check_async(GSubprocess *subprocess, GCancellable *cancellable,
				   GAsyncReadyCallback callback, gpointer user_data)
{
	subprocess_wait_async_impl(subprocess, TRUE, cancellable, callback, user_data);
}

gboolean g_subprocess_wait_check_finish(GSubprocess *subprocess, GAsyncResult *result,
					GError **error)
{
	g_return_val_if_fail(G_IS_SUBPROCESS(subprocess), FALSE);
	g_return_val_if_fail(G_IS_TASK(result), FALSE);
	g_return_val_if_fail(g_task_is_valid(result, subprocess), FALSE);
	return g_task_propagate_boolean(G_TASK(result), error);
}

gint g_subprocess_get_status(GSubprocess *subprocess)
{
	g_return_val_if_fail(G_IS_SUBPROCESS(subprocess), 0);
	GSubprocessPrivate *priv = subprocess_get_priv(subprocess);
	g_mutex_lock(&priv->lock);
	gint status = priv->reaped ? priv->wait_status : 0;
	g_mutex_unlock(&priv->lock);
	return status;
}

gboolean g_subprocess_get_successful(GSubprocess *subprocess)
{
	g_return_val_if_fail(G_IS_SUBPROCESS(subprocess), FALSE);
	GSubprocessPrivate *priv = subprocess_get_priv(subprocess);
	g_mutex_lock(&priv->lock);
	gboolean ok = priv->reaped && WIFEXITED(priv->wait_status) &&
		      WEXITSTATUS(priv->wait_status) == 0;
	g_mutex_unlock(&priv->lock);
	return ok;
}

gboolean g_subprocess_get_if_exited(GSubprocess *subprocess)
{
	g_return_val_if_fail(G_IS_SUBPROCESS(subprocess), FALSE);
	GSubprocessPrivate *priv = subprocess_get_priv(subprocess);
	g_mutex_lock(&priv->lock);
	gboolean ok = priv->reaped && WIFEXITED(priv->wait_status);
	g_mutex_unlock(&priv->lock);
	return ok;
}

gint g_subprocess_get_exit_status(GSubprocess *subprocess)
{
	g_return_val_if_fail(G_IS_SUBPROCESS(subprocess), 0);
	GSubprocessPrivate *priv = subprocess_get_priv(subprocess);
	g_mutex_lock(&priv->lock);
	gint code = 0;
	if (priv->reaped && WIFEXITED(priv->wait_status))
		code = WEXITSTATUS(priv->wait_status);
	g_mutex_unlock(&priv->lock);
	return code;
}

gboolean g_subprocess_get_if_signaled(GSubprocess *subprocess)
{
	g_return_val_if_fail(G_IS_SUBPROCESS(subprocess), FALSE);
	GSubprocessPrivate *priv = subprocess_get_priv(subprocess);
	g_mutex_lock(&priv->lock);
	gboolean ok = priv->reaped && WIFSIGNALED(priv->wait_status);
	g_mutex_unlock(&priv->lock);
	return ok;
}

gint g_subprocess_get_term_sig(GSubprocess *subprocess)
{
	g_return_val_if_fail(G_IS_SUBPROCESS(subprocess), 0);
	GSubprocessPrivate *priv = subprocess_get_priv(subprocess);
	g_mutex_lock(&priv->lock);
	gint sig = 0;
	if (priv->reaped && WIFSIGNALED(priv->wait_status))
		sig = WTERMSIG(priv->wait_status);
	g_mutex_unlock(&priv->lock);
	return sig;
}

/* ------------------------------------------------------------------ */
/* communicate                                                         */
/* ------------------------------------------------------------------ */

typedef struct {
	GOutputStream *stream;
	GBytes *bytes;
	gboolean close_output;
	GError *error;
	gboolean ok;
} CommWrite;

typedef struct {
	GInputStream *stream;
	GByteArray *buf;
	GError *error;
	gboolean ok;
} CommRead;

static void *comm_write_thread(void *arg)
{
	CommWrite *w = arg;
	if (w->bytes) {
		gsize size = 0;
		const guint8 *data = g_bytes_get_data(w->bytes, &size);
		if (data && size > 0)
			w->ok = g_output_stream_write_all(w->stream, data, size, NULL, NULL,
							  &w->error);
		else
			w->ok = TRUE;
	} else {
		w->ok = TRUE;
	}
	if (w->ok && w->close_output) {
		if (!g_output_stream_close(w->stream, NULL, &w->error))
			w->ok = FALSE;
	}
	return NULL;
}

static void *comm_read_thread(void *arg)
{
	CommRead *r = arg;
	GByteArray *buf = g_byte_array_new();
	guint8 chunk[8192];
	r->ok = TRUE;
	for (;;) {
		gssize n = g_input_stream_read(r->stream, chunk, sizeof(chunk), NULL, &r->error);
		if (n < 0) {
			r->ok = FALSE;
			break;
		}
		if (n == 0)
			break;
		guint8 *dst = g_byte_array_append(buf, chunk, (guint)n)->data;
		(void)dst;
	}
	r->buf = buf;
	g_input_stream_close(r->stream, NULL, NULL);
	return NULL;
}

static GBytes *byte_array_steal_bytes(GByteArray *array)
{
	guint len = array->len;
	guint8 *data = g_byte_array_free(array, FALSE);
	return g_bytes_new_take(data, len);
}

static gboolean subprocess_communicate_internal(GSubprocess *subprocess, GBytes *stdin_buf,
						GCancellable *cancellable,
						GBytes **stdout_buf, GBytes **stderr_buf,
						GError **error)
{
	if (stdout_buf)
		*stdout_buf = NULL;
	if (stderr_buf)
		*stderr_buf = NULL;
	GSubprocessPrivate *priv = subprocess_get_priv(subprocess);
	if (g_cancellable_set_error_if_cancelled(cancellable, error))
		return FALSE;
	if (stdin_buf && !priv->stdin_pipe) {
		set_io_error(error, G_IO_ERROR_INVALID_ARGUMENT,
			     "stdin_buf specified but no stdin pipe was configured");
		return FALSE;
	}

	CommWrite w = { .stream = priv->stdin_pipe, .bytes = stdin_buf,
			.close_output = TRUE, .ok = TRUE };
	CommRead ro = { .stream = priv->stdout_pipe, .ok = TRUE };
	CommRead re = { .stream = priv->stderr_pipe, .ok = TRUE };
	pthread_t tw = 0, tro = 0, tre = 0;
	gboolean has_w = FALSE, has_ro = FALSE, has_re = FALSE;

	if (priv->stdin_pipe) {
		if (stdin_buf) {
			if (pthread_create(&tw, NULL, comm_write_thread, &w) != 0) {
				set_io_error(error, G_IO_ERROR_FAILED,
					     "Failed to start stdin writer thread");
				return FALSE;
			}
			has_w = TRUE;
		} else {
			/* No input: close stdin to signal EOF. */
			if (!g_output_stream_close(priv->stdin_pipe, NULL, &w.error))
				w.ok = FALSE;
		}
	}
	if (priv->stdout_pipe) {
		if (pthread_create(&tro, NULL, comm_read_thread, &ro) != 0) {
			set_io_error(error, G_IO_ERROR_FAILED,
				     "Failed to start stdout reader thread");
			if (has_w)
				pthread_join(tw, NULL);
			return FALSE;
		}
		has_ro = TRUE;
	}
	if (priv->stderr_pipe) {
		if (pthread_create(&tre, NULL, comm_read_thread, &re) != 0) {
			set_io_error(error, G_IO_ERROR_FAILED,
				     "Failed to start stderr reader thread");
			if (has_w)
				pthread_join(tw, NULL);
			if (has_ro)
				pthread_join(tro, NULL);
			return FALSE;
		}
		has_re = TRUE;
	}
	if (has_w)
		pthread_join(tw, NULL);
	if (has_ro)
		pthread_join(tro, NULL);
	if (has_re)
		pthread_join(tre, NULL);

	GError *wait_error = NULL;
	(void)subprocess_wait_internal(subprocess, cancellable, &wait_error);
	gboolean ok = TRUE;
	GError *first_error = NULL;
	if (wait_error) {
		first_error = wait_error;
		ok = FALSE;
	}
	if (!w.ok && w.error) {
		if (!first_error)
			first_error = w.error;
		else
			g_clear_error(&w.error);
		ok = FALSE;
	} else {
		g_clear_error(&w.error);
	}
	if (has_ro && !ro.ok) {
		if (!first_error)
			first_error = ro.error;
		else
			g_clear_error(&ro.error);
		ok = FALSE;
	} else {
		g_clear_error(&ro.error);
	}
	if (has_re && !re.ok) {
		if (!first_error)
			first_error = re.error;
		else
			g_clear_error(&re.error);
		ok = FALSE;
	} else {
		g_clear_error(&re.error);
	}

	if (ok) {
		if (stdout_buf && ro.buf) {
			*stdout_buf = byte_array_steal_bytes(ro.buf);
			ro.buf = NULL;
		}
		if (stderr_buf && re.buf) {
			*stderr_buf = byte_array_steal_bytes(re.buf);
			re.buf = NULL;
		}
	} else if (first_error && error && !*error) {
		g_propagate_error(error, first_error);
		first_error = NULL;
	}
	if (ro.buf)
		g_byte_array_unref(ro.buf);
	if (re.buf)
		g_byte_array_unref(re.buf);
	g_clear_error(&first_error);
	return ok;
}

gboolean g_subprocess_communicate(GSubprocess *subprocess, GBytes *stdin_buf,
				  GCancellable *cancellable, GBytes **stdout_buf,
				  GBytes **stderr_buf, GError **error)
{
	g_return_val_if_fail(G_IS_SUBPROCESS(subprocess), FALSE);
	return subprocess_communicate_internal(subprocess, stdin_buf, cancellable,
					       stdout_buf, stderr_buf, error);
}

typedef struct {
	GBytes *stdin_buf;
	gboolean utf8;
} CommTaskData;

typedef struct {
	GBytes *stdout_buf;
	GBytes *stderr_buf;
} CommBytesResult;

typedef struct {
	gchar *stdout_buf;
	gchar *stderr_buf;
} CommUtf8Result;

static void comm_bytes_free(gpointer p)
{
	CommBytesResult *r = p;
	if (!r)
		return;
	if (r->stdout_buf)
		g_bytes_unref(r->stdout_buf);
	if (r->stderr_buf)
		g_bytes_unref(r->stderr_buf);
	g_free(r);
}

static void comm_utf8_free(gpointer p)
{
	CommUtf8Result *r = p;
	if (!r)
		return;
	g_free(r->stdout_buf);
	g_free(r->stderr_buf);
	g_free(r);
}

static gchar *bytes_to_utf8_string(GBytes *bytes, GError **error)
{
	if (!bytes)
		return NULL;
	gsize size = 0;
	const gchar *data = g_bytes_get_data(bytes, &size);
	if (!data)
		return g_strdup("");
	if (size > G_MAXUINT - 1) {
		set_io_error(error, G_IO_ERROR_INVALID_ARGUMENT,
			     "Child output is too large");
		return NULL;
	}
	gchar *out = g_malloc(size + 1);
	if (size)
		memcpy(out, data, size);
	out[size] = '\0';
	if (!g_utf8_validate(out, (gssize)size, NULL)) {
		g_free(out);
		set_io_error(error, G_IO_ERROR_INVALID_DATA,
			     "Child output was not valid UTF-8");
		return NULL;
	}
	return out;
}

static void communicate_task_func(GTask *task, gpointer source_object, gpointer task_data,
				  GCancellable *cancellable)
{
	GSubprocess *sub = G_SUBPROCESS(source_object);
	CommTaskData *data = task_data;
	GError *error = NULL;
	GBytes *out = NULL, *err = NULL;
	gboolean ok = subprocess_communicate_internal(sub, data ? data->stdin_buf : NULL,
						      cancellable, &out, &err, &error);
	if (!ok) {
		if (out)
			g_bytes_unref(out);
		if (err)
			g_bytes_unref(err);
		g_task_return_error(task, error ? error : g_error_new_literal(
			G_IO_ERROR, G_IO_ERROR_FAILED, "communicate failed"));
		return;
	}
	if (data && data->utf8) {
		CommUtf8Result *r = g_new0(CommUtf8Result, 1);
		GError *convert_error = NULL;
		r->stdout_buf = bytes_to_utf8_string(out, &convert_error);
		if (!convert_error)
			r->stderr_buf = bytes_to_utf8_string(err, &convert_error);
		if (out)
			g_bytes_unref(out);
		if (err)
			g_bytes_unref(err);
		if (convert_error) {
			comm_utf8_free(r);
			g_task_return_error(task, convert_error);
			return;
		}
		g_task_return_pointer(task, r, comm_utf8_free);
	} else {
		CommBytesResult *r = g_new0(CommBytesResult, 1);
		r->stdout_buf = out;
		r->stderr_buf = err;
		g_task_return_pointer(task, r, comm_bytes_free);
	}
}

static void comm_task_data_free(gpointer p)
{
	CommTaskData *d = p;
	if (!d)
		return;
	if (d->stdin_buf)
		g_bytes_unref(d->stdin_buf);
	g_free(d);
}

static void communicate_async_impl(GSubprocess *subprocess, GBytes *stdin_buf,
				   gboolean utf8, GCancellable *cancellable,
				   GAsyncReadyCallback callback, gpointer user_data)
{
	GTask *task = g_task_new(subprocess, cancellable, callback, user_data);
	if (utf8)
		g_task_set_source_tag(task,
				      (gpointer)(void (*)(void))g_subprocess_communicate_utf8_async);
	else
		g_task_set_source_tag(task,
				      (gpointer)(void (*)(void))g_subprocess_communicate_async);
	CommTaskData *data = g_new0(CommTaskData, 1);
	data->stdin_buf = stdin_buf ? g_bytes_ref(stdin_buf) : NULL;
	data->utf8 = utf8;
	g_task_set_task_data(task, data, comm_task_data_free);
	g_task_run_in_thread(task, communicate_task_func);
	g_object_unref(task);
}

void g_subprocess_communicate_async(GSubprocess *subprocess, GBytes *stdin_buf,
				    GCancellable *cancellable,
				    GAsyncReadyCallback callback, gpointer user_data)
{
	g_return_if_fail(G_IS_SUBPROCESS(subprocess));
	communicate_async_impl(subprocess, stdin_buf, FALSE, cancellable, callback,
			       user_data);
}

gboolean g_subprocess_communicate_finish(GSubprocess *subprocess, GAsyncResult *result,
					 GBytes **stdout_buf, GBytes **stderr_buf,
					 GError **error)
{
	g_return_val_if_fail(G_IS_SUBPROCESS(subprocess), FALSE);
	g_return_val_if_fail(G_IS_TASK(result), FALSE);
	g_return_val_if_fail(g_task_is_valid(result, subprocess), FALSE);
	if (stdout_buf)
		*stdout_buf = NULL;
	if (stderr_buf)
		*stderr_buf = NULL;
	CommBytesResult *r = g_task_propagate_pointer(G_TASK(result), error);
	if (!r)
		return FALSE;
	if (stdout_buf && r->stdout_buf) {
		*stdout_buf = r->stdout_buf;
		r->stdout_buf = NULL;
	}
	if (stderr_buf && r->stderr_buf) {
		*stderr_buf = r->stderr_buf;
		r->stderr_buf = NULL;
	}
	comm_bytes_free(r);
	return TRUE;
}

gboolean g_subprocess_communicate_utf8(GSubprocess *subprocess, const gchar *stdin_buf,
				       GCancellable *cancellable, gchar **stdout_buf,
				       gchar **stderr_buf, GError **error)
{
	g_return_val_if_fail(G_IS_SUBPROCESS(subprocess), FALSE);
	if (stdout_buf)
		*stdout_buf = NULL;
	if (stderr_buf)
		*stderr_buf = NULL;
	GBytes *in = stdin_buf ? g_bytes_new(stdin_buf, strlen(stdin_buf)) : NULL;
	GBytes *out = NULL, *err = NULL;
	gboolean ok = subprocess_communicate_internal(subprocess, in, cancellable,
						      &out, &err, error);
	if (in)
		g_bytes_unref(in);
	if (!ok) {
		if (out)
			g_bytes_unref(out);
		if (err)
			g_bytes_unref(err);
		return FALSE;
	}
	GError *convert_error = NULL;
	gchar *out_str = bytes_to_utf8_string(out, &convert_error);
	gchar *err_str = NULL;
	if (!convert_error)
		err_str = bytes_to_utf8_string(err, &convert_error);
	if (out)
		g_bytes_unref(out);
	if (err)
		g_bytes_unref(err);
	if (convert_error) {
		g_free(out_str);
		g_free(err_str);
		if (error && !*error)
			g_propagate_error(error, convert_error);
		else
			g_clear_error(&convert_error);
		return FALSE;
	}
	if (stdout_buf)
		*stdout_buf = out_str;
	else
		g_free(out_str);
	if (stderr_buf)
		*stderr_buf = err_str;
	else
		g_free(err_str);
	return TRUE;
}

void g_subprocess_communicate_utf8_async(GSubprocess *subprocess, const gchar *stdin_buf,
					 GCancellable *cancellable,
					 GAsyncReadyCallback callback, gpointer user_data)
{
	g_return_if_fail(G_IS_SUBPROCESS(subprocess));
	GBytes *in = stdin_buf ? g_bytes_new(stdin_buf, strlen(stdin_buf)) : NULL;
	communicate_async_impl(subprocess, in, TRUE, cancellable, callback, user_data);
	if (in)
		g_bytes_unref(in);
}

gboolean g_subprocess_communicate_utf8_finish(GSubprocess *subprocess, GAsyncResult *result,
					      gchar **stdout_buf, gchar **stderr_buf,
					      GError **error)
{
	g_return_val_if_fail(G_IS_SUBPROCESS(subprocess), FALSE);
	g_return_val_if_fail(G_IS_TASK(result), FALSE);
	g_return_val_if_fail(g_task_is_valid(result, subprocess), FALSE);
	if (stdout_buf)
		*stdout_buf = NULL;
	if (stderr_buf)
		*stderr_buf = NULL;
	CommUtf8Result *r = g_task_propagate_pointer(G_TASK(result), error);
	if (!r)
		return FALSE;
	if (stdout_buf) {
		*stdout_buf = r->stdout_buf;
		r->stdout_buf = NULL;
	}
	if (stderr_buf) {
		*stderr_buf = r->stderr_buf;
		r->stderr_buf = NULL;
	}
	comm_utf8_free(r);
	return TRUE;
}

/* ------------------------------------------------------------------ */
/* GSubprocessLauncher                                                 */
/* ------------------------------------------------------------------ */

static void launcher_clear_fd(gint *fd)
{
	if (*fd >= 0) {
		close(*fd);
		*fd = -1;
	}
}

static void launcher_close_owned_fds(GSubprocessLauncherPrivate *priv)
{
	launcher_clear_fd(&priv->stdin_fd);
	launcher_clear_fd(&priv->stdout_fd);
	launcher_clear_fd(&priv->stderr_fd);
	if (priv->fd_maps) {
		for (guint i = 0; i < priv->fd_maps->len; i++) {
			DTKFdMap *m = g_ptr_array_index(priv->fd_maps, i);
			if (m->source_fd >= 0)
				close(m->source_fd);
			m->source_fd = -1;
		}
		g_ptr_array_set_size(priv->fd_maps, 0);
	}
}

static void g_subprocess_launcher_finalize(GObject *object)
{
	GSubprocessLauncherPrivate *priv = launcher_get_priv(G_SUBPROCESS_LAUNCHER(object));
	launcher_close_owned_fds(priv);
	g_strfreev(priv->env);
	g_free(priv->cwd);
	g_free(priv->stdin_path);
	g_free(priv->stdout_path);
	g_free(priv->stderr_path);
	if (priv->child_destroy)
		priv->child_destroy(priv->child_data);
	priv->child_destroy = NULL;
	if (priv->fd_maps)
		g_ptr_array_unref(priv->fd_maps);
	G_OBJECT_CLASS(g_subprocess_launcher_parent_class)->finalize(object);
}

static void g_subprocess_launcher_class_init(GSubprocessLauncherClass *klass)
{
	(void)klass;
	G_OBJECT_CLASS(klass)->finalize = g_subprocess_launcher_finalize;
}

static void g_subprocess_launcher_init(GSubprocessLauncher *self)
{
	GSubprocessLauncherPrivate *priv = launcher_get_priv(self);
	priv->flags = G_SUBPROCESS_FLAGS_NONE;
	priv->env = g_get_environ();
	priv->stdin_fd = -1;
	priv->stdout_fd = -1;
	priv->stderr_fd = -1;
	priv->fd_maps = g_ptr_array_new_with_free_func(g_free);
}

GSubprocessLauncher *g_subprocess_launcher_new(GSubprocessFlags flags)
{
	GSubprocessLauncher *launcher = g_object_new(G_TYPE_SUBPROCESS_LAUNCHER, NULL);
	launcher_get_priv(launcher)->flags = flags;
	return launcher;
}

void g_subprocess_launcher_set_flags(GSubprocessLauncher *self, GSubprocessFlags flags)
{
	g_return_if_fail(G_IS_SUBPROCESS_LAUNCHER(self));
	launcher_get_priv(self)->flags = flags;
}

void g_subprocess_launcher_set_environ(GSubprocessLauncher *self, gchar **env)
{
	g_return_if_fail(G_IS_SUBPROCESS_LAUNCHER(self));
	GSubprocessLauncherPrivate *priv = launcher_get_priv(self);
	g_strfreev(priv->env);
	priv->env = env ? g_strdupv(env) : g_new0(gchar *, 1);
}

void g_subprocess_launcher_setenv(GSubprocessLauncher *self, const gchar *variable,
				  const gchar *value, gboolean overwrite)
{
	g_return_if_fail(G_IS_SUBPROCESS_LAUNCHER(self));
	g_return_if_fail(variable != NULL && value != NULL);
	GSubprocessLauncherPrivate *priv = launcher_get_priv(self);
	priv->env = g_environ_setenv(priv->env, variable, value, overwrite);
}

void g_subprocess_launcher_unsetenv(GSubprocessLauncher *self, const gchar *variable)
{
	g_return_if_fail(G_IS_SUBPROCESS_LAUNCHER(self));
	g_return_if_fail(variable != NULL);
	GSubprocessLauncherPrivate *priv = launcher_get_priv(self);
	priv->env = g_environ_unsetenv(priv->env, variable);
}

const gchar *g_subprocess_launcher_getenv(GSubprocessLauncher *self, const gchar *variable)
{
	g_return_val_if_fail(G_IS_SUBPROCESS_LAUNCHER(self), NULL);
	g_return_val_if_fail(variable != NULL, NULL);
	GSubprocessLauncherPrivate *priv = launcher_get_priv(self);
	if (!priv->env)
		return NULL;
	gsize len = strlen(variable);
	const gchar *val = env_lookup(priv->env, variable, len);
	return val;
}

void g_subprocess_launcher_set_cwd(GSubprocessLauncher *self, const gchar *cwd)
{
	g_return_if_fail(G_IS_SUBPROCESS_LAUNCHER(self));
	GSubprocessLauncherPrivate *priv = launcher_get_priv(self);
	g_free(priv->cwd);
	priv->cwd = g_strdup(cwd);
}

void g_subprocess_launcher_set_stdin_file_path(GSubprocessLauncher *self, const gchar *path)
{
	g_return_if_fail(G_IS_SUBPROCESS_LAUNCHER(self));
	GSubprocessLauncherPrivate *priv = launcher_get_priv(self);
	g_free(priv->stdin_path);
	priv->stdin_path = g_strdup(path);
}

void g_subprocess_launcher_set_stdout_file_path(GSubprocessLauncher *self, const gchar *path)
{
	g_return_if_fail(G_IS_SUBPROCESS_LAUNCHER(self));
	GSubprocessLauncherPrivate *priv = launcher_get_priv(self);
	g_free(priv->stdout_path);
	priv->stdout_path = g_strdup(path);
}

void g_subprocess_launcher_set_stderr_file_path(GSubprocessLauncher *self, const gchar *path)
{
	g_return_if_fail(G_IS_SUBPROCESS_LAUNCHER(self));
	GSubprocessLauncherPrivate *priv = launcher_get_priv(self);
	g_free(priv->stderr_path);
	priv->stderr_path = g_strdup(path);
}

void g_subprocess_launcher_take_stdin_fd(GSubprocessLauncher *self, gint fd)
{
	g_return_if_fail(G_IS_SUBPROCESS_LAUNCHER(self));
	GSubprocessLauncherPrivate *priv = launcher_get_priv(self);
	launcher_clear_fd(&priv->stdin_fd);
	priv->stdin_fd = fd;
}

void g_subprocess_launcher_take_stdout_fd(GSubprocessLauncher *self, gint fd)
{
	g_return_if_fail(G_IS_SUBPROCESS_LAUNCHER(self));
	GSubprocessLauncherPrivate *priv = launcher_get_priv(self);
	launcher_clear_fd(&priv->stdout_fd);
	priv->stdout_fd = fd;
}

void g_subprocess_launcher_take_stderr_fd(GSubprocessLauncher *self, gint fd)
{
	g_return_if_fail(G_IS_SUBPROCESS_LAUNCHER(self));
	GSubprocessLauncherPrivate *priv = launcher_get_priv(self);
	launcher_clear_fd(&priv->stderr_fd);
	priv->stderr_fd = fd;
}

void g_subprocess_launcher_take_fd(GSubprocessLauncher *self, gint source_fd, gint target_fd)
{
	g_return_if_fail(G_IS_SUBPROCESS_LAUNCHER(self));
	g_return_if_fail(source_fd >= 0 && target_fd >= 0);
	GSubprocessLauncherPrivate *priv = launcher_get_priv(self);
	DTKFdMap *m = g_new0(DTKFdMap, 1);
	m->source_fd = source_fd;
	m->target_fd = target_fd;
	g_ptr_array_add(priv->fd_maps, m);
}

void g_subprocess_launcher_close(GSubprocessLauncher *self)
{
	g_return_if_fail(G_IS_SUBPROCESS_LAUNCHER(self));
	GSubprocessLauncherPrivate *priv = launcher_get_priv(self);
	launcher_close_owned_fds(priv);
	priv->closed = TRUE;
}

void g_subprocess_launcher_set_child_setup(GSubprocessLauncher *self,
					   GSpawnChildSetupFunc child_setup,
					   gpointer user_data,
					   GDestroyNotify destroy_notify)
{
	g_return_if_fail(G_IS_SUBPROCESS_LAUNCHER(self));
	GSubprocessLauncherPrivate *priv = launcher_get_priv(self);
	if (priv->child_destroy)
		priv->child_destroy(priv->child_data);
	priv->child_setup = child_setup;
	priv->child_data = user_data;
	priv->child_destroy = destroy_notify;
}

GSubprocess *g_subprocess_launcher_spawnv(GSubprocessLauncher *self,
					  const gchar *const *argv, GError **error)
{
	g_return_val_if_fail(G_IS_SUBPROCESS_LAUNCHER(self), NULL);
	GSubprocessLauncherPrivate *priv = launcher_get_priv(self);
	if (priv->closed) {
		set_io_error(error, G_IO_ERROR_CLOSED, "Launcher is closed");
		return NULL;
	}
	GSubprocess *sub = dtk_spawn_subprocess(
		argv, priv->flags, priv->env, priv->cwd, priv->stdin_path, priv->stdin_fd,
		priv->stdout_path, priv->stdout_fd, priv->stderr_path, priv->stderr_fd,
		priv->fd_maps, priv->child_setup, priv->child_data, error);
	if (sub)
		launcher_close_owned_fds(priv);
	return sub;
}

GSubprocess *g_subprocess_launcher_spawn(GSubprocessLauncher *self, GError **error,
					 const gchar *argv0, ...)
{
	g_return_val_if_fail(G_IS_SUBPROCESS_LAUNCHER(self), NULL);
	if (!argv0) {
		set_io_error(error, G_IO_ERROR_INVALID_ARGUMENT, "argv0 must not be NULL");
		return NULL;
	}
	GPtrArray *args = g_ptr_array_new();
	g_ptr_array_add(args, (gpointer)argv0);
	va_list ap;
	va_start(ap, argv0);
	const gchar *arg;
	while ((arg = va_arg(ap, const gchar *)) != NULL)
		g_ptr_array_add(args, (gpointer)arg);
	va_end(ap);
	g_ptr_array_add(args, NULL);
	GSubprocess *sub = g_subprocess_launcher_spawnv(
		self, (const gchar *const *)args->pdata, error);
	g_ptr_array_free(args, TRUE);
	return sub;
}
