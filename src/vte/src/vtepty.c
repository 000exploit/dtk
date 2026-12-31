/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * VtePty — POSIX pseudo-terminal allocation and child spawning.
 *
 * PTY allocation uses the same POSIX primitives as upstream libvte
 * (posix_openpt/grantpt/unlockpt, TIOCGPTPEER with ptsname_r fallback).
 * Process creation is delegated to DTK GIO's GSubprocessLauncher, which
 * handles fd installation, working directory, environment and error
 * reporting; asynchronous completion uses GTask and GAsyncResult.
 */
#include "vte-private.h"

#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <termios.h>
#include <unistd.h>

struct _VtePty {
	GObject parent_instance;
};

struct _VtePtyClass {
	GObjectClass parent_class;
};

G_DEFINE_TYPE_WITH_PRIVATE(VtePty, vte_pty, G_TYPE_OBJECT)

VtePtyPrivate *vte_pty_get_priv(VtePty *pty)
{
	return g_type_instance_get_private((GTypeInstance *)pty, VTE_TYPE_PTY);
}

static void set_errno_error(GError **error, const char *what)
{
	if (error && !*error)
		g_set_error(error, G_IO_ERROR, g_io_error_from_errno(errno), "%s: %s", what,
			    g_strerror(errno));
}

static int open_pty_master(GError **error)
{
	int fd = posix_openpt(O_RDWR | O_NOCTTY | O_NONBLOCK | O_CLOEXEC);
#ifndef __linux__
	if (fd < 0 && errno == EINVAL)
		fd = posix_openpt(O_RDWR | O_NOCTTY);
#endif
	if (fd < 0) {
		set_errno_error(error, "posix_openpt");
		return -1;
	}
	if (grantpt(fd) != 0) {
		set_errno_error(error, "grantpt");
		close(fd);
		return -1;
	}
	if (unlockpt(fd) != 0) {
		set_errno_error(error, "unlockpt");
		close(fd);
		return -1;
	}
	int fl = fcntl(fd, F_GETFL);
	if (fl >= 0)
		fcntl(fd, F_SETFL, fl | O_NONBLOCK);
	fcntl(fd, F_SETFD, FD_CLOEXEC);
	return fd;
}

static void vte_pty_finalize(GObject *object)
{
	VtePty *self = VTE_PTY(object);
	VtePtyPrivate *priv = vte_pty_get_priv(self);
	if (priv->master_fd >= 0) {
		close(priv->master_fd);
		priv->master_fd = -1;
	}
	if (priv->subprocess) {
		g_clear_object(&priv->subprocess);
	}
	G_OBJECT_CLASS(vte_pty_parent_class)->finalize(object);
}

static void vte_pty_class_init(VtePtyClass *klass)
{
	G_OBJECT_CLASS(klass)->finalize = vte_pty_finalize;
}

static void vte_pty_init(VtePty *self)
{
	VtePtyPrivate *priv = vte_pty_get_priv(self);
	priv->master_fd = -1;
	priv->flags = VTE_PTY_DEFAULT;
	priv->subprocess = NULL;
}

VtePtyFlags vte_pty_get_flags(VtePty *pty)
{
	g_return_val_if_fail(VTE_IS_PTY(pty), VTE_PTY_DEFAULT);
	return vte_pty_get_priv(pty)->flags;
}

GSubprocess *vte_pty_ref_subprocess(VtePty *pty)
{
	g_return_val_if_fail(VTE_IS_PTY(pty), NULL);
	GSubprocess *sub = vte_pty_get_priv(pty)->subprocess;
	return sub ? g_object_ref(sub) : NULL;
}

void vte_pty_set_subprocess(VtePty *pty, GSubprocess *sub)
{
	g_return_if_fail(VTE_IS_PTY(pty));
	VtePtyPrivate *priv = vte_pty_get_priv(pty);
	if (sub == priv->subprocess)
		return;
	if (sub)
		g_object_ref(sub);
	if (priv->subprocess)
		g_object_unref(priv->subprocess);
	priv->subprocess = sub;
}

void vte_pty_shutdown_fd(VtePty *pty)
{
	g_return_if_fail(VTE_IS_PTY(pty));
	VtePtyPrivate *priv = vte_pty_get_priv(pty);
	if (priv->master_fd >= 0) {
		close(priv->master_fd);
		priv->master_fd = -1;
	}
}

VtePty *vte_pty_new_sync(VtePtyFlags flags, GCancellable *cancellable, GError **error)
{
	g_return_val_if_fail(error == NULL || *error == NULL, NULL);
	if (cancellable && g_cancellable_is_cancelled(cancellable)) {
		g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_CANCELLED,
				    "Operation was cancelled");
		return NULL;
	}
	int fd = open_pty_master(error);
	if (fd < 0)
		return NULL;
	VtePty *pty = g_object_new(VTE_TYPE_PTY, NULL);
	VtePtyPrivate *priv = vte_pty_get_priv(pty);
	priv->master_fd = fd;
	priv->flags = flags;
	return pty;
}

VtePty *vte_pty_new_foreign_sync(int fd, GCancellable *cancellable, GError **error)
{
	g_return_val_if_fail(error == NULL || *error == NULL, NULL);
	if (cancellable && g_cancellable_is_cancelled(cancellable)) {
		g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_CANCELLED,
				    "Operation was cancelled");
		return NULL;
	}
	if (fd < 0) {
		g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT,
				    "Invalid PTY file descriptor");
		return NULL;
	}
	int fl = fcntl(fd, F_GETFL);
	if (fl >= 0)
		fcntl(fd, F_SETFL, fl | O_NONBLOCK);
	fcntl(fd, F_SETFD, FD_CLOEXEC);
	VtePty *pty = g_object_new(VTE_TYPE_PTY, NULL);
	VtePtyPrivate *priv = vte_pty_get_priv(pty);
	priv->master_fd = fd;
	priv->flags = VTE_PTY_DEFAULT;
	return pty;
}

int vte_pty_get_fd(VtePty *pty)
{
	g_return_val_if_fail(VTE_IS_PTY(pty), -1);
	return vte_pty_get_priv(pty)->master_fd;
}

void vte_pty_close(VtePty *pty)
{
	if (!VTE_IS_PTY(pty))
		return;
	vte_pty_shutdown_fd(pty);
}

/* Raw slave open usable in the forked child (no allocation, no GError). */
static int open_slave_raw(int master_fd, int cloexec)
{
#ifdef TIOCGPTPEER
	int peer = ioctl(master_fd, TIOCGPTPEER,
			 O_RDWR | O_NOCTTY | (cloexec ? O_CLOEXEC : 0));
	if (peer >= 0)
		return peer;
#endif
	char name[128];
	if (ptsname_r(master_fd, name, sizeof(name)) != 0) {
		const char *n = ptsname(master_fd);
		if (!n)
			return -1;
		strncpy(name, n, sizeof(name) - 1);
		name[sizeof(name) - 1] = '\0';
	}
	return open(name, O_RDWR | O_NOCTTY | (cloexec ? O_CLOEXEC : 0));
}

int vte_pty_dup_slave(VtePty *pty, GError **error)
{
	g_return_val_if_fail(VTE_IS_PTY(pty), -1);
	VtePtyPrivate *priv = vte_pty_get_priv(pty);
	if (priv->master_fd < 0) {
		g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_CLOSED,
				    "PTY is closed");
		return -1;
	}
	int fd = open_slave_raw(priv->master_fd, 1);
	if (fd < 0) {
		set_errno_error(error, "Opening PTY slave");
		return -1;
	}
	int flags = fcntl(fd, F_GETFD);
	if (flags >= 0)
		fcntl(fd, F_SETFD, flags | FD_CLOEXEC);
	return fd;
}

static void reset_child_signals(void)
{
	sigset_t set;
	sigemptyset(&set);
	sigprocmask(SIG_SETMASK, &set, NULL);
	for (int n = 1; n < NSIG; n++) {
		if (n == SIGKILL || n == SIGSTOP)
			continue;
		signal(n, SIG_DFL);
	}
}

void vte_pty_child_setup(VtePty *pty)
{
	g_return_if_fail(VTE_IS_PTY(pty));
	VtePtyPrivate *priv = vte_pty_get_priv(pty);
	if (priv->master_fd < 0)
		_exit(127);
	int slave = open_slave_raw(priv->master_fd, 1);
	if (slave < 0)
		_exit(127);
	reset_child_signals();
	if (!(priv->flags & VTE_PTY_NO_SESSION)) {
		if (setsid() == -1)
			_exit(127);
	}
	if (slave != STDIN_FILENO && dup2(slave, STDIN_FILENO) < 0)
		_exit(127);
	if (slave != STDOUT_FILENO && dup2(slave, STDOUT_FILENO) < 0)
		_exit(127);
	if (slave != STDERR_FILENO && dup2(slave, STDERR_FILENO) < 0)
		_exit(127);
	if (slave > STDERR_FILENO)
		close(slave);
#ifdef TIOCSCTTY
	if (!(priv->flags & VTE_PTY_NO_CTTY)) {
		if (ioctl(STDIN_FILENO, TIOCSCTTY, 0) != 0)
			_exit(127);
	}
#endif
}

gboolean vte_pty_set_size(VtePty *pty, int rows, int columns, GError **error)
{
	g_return_val_if_fail(VTE_IS_PTY(pty), FALSE);
	g_return_val_if_fail(error == NULL || *error == NULL, FALSE);
	VtePtyPrivate *priv = vte_pty_get_priv(pty);
	if (priv->master_fd < 0) {
		g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_CLOSED,
				    "PTY is closed");
		return FALSE;
	}
	struct winsize ws;
	memset(&ws, 0, sizeof(ws));
	ws.ws_row = (unsigned short)(rows > 0 ? rows : 24);
	ws.ws_col = (unsigned short)(columns > 0 ? columns : 80);
	if (ioctl(priv->master_fd, TIOCSWINSZ, &ws) != 0) {
		set_errno_error(error, "Failed to set window size");
		return FALSE;
	}
	return TRUE;
}

gboolean vte_pty_get_size(VtePty *pty, int *rows, int *columns, GError **error)
{
	g_return_val_if_fail(VTE_IS_PTY(pty), FALSE);
	g_return_val_if_fail(error == NULL || *error == NULL, FALSE);
	VtePtyPrivate *priv = vte_pty_get_priv(pty);
	if (priv->master_fd < 0) {
		g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_CLOSED,
				    "PTY is closed");
		return FALSE;
	}
	struct winsize ws;
	memset(&ws, 0, sizeof(ws));
	if (ioctl(priv->master_fd, TIOCGWINSZ, &ws) != 0) {
		set_errno_error(error, "Failed to get window size");
		return FALSE;
	}
	if (rows)
		*rows = ws.ws_row;
	if (columns)
		*columns = ws.ws_col;
	return TRUE;
}

gboolean vte_pty_set_utf8(VtePty *pty, gboolean utf8, GError **error)
{
	g_return_val_if_fail(VTE_IS_PTY(pty), FALSE);
	g_return_val_if_fail(error == NULL || *error == NULL, FALSE);
	VtePtyPrivate *priv = vte_pty_get_priv(pty);
	if (priv->master_fd < 0) {
		g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_CLOSED,
				    "PTY is closed");
		return FALSE;
	}
#ifdef IUTF8
	struct termios tio;
	if (tcgetattr(priv->master_fd, &tio) != 0) {
		set_errno_error(error, "tcgetattr");
		return FALSE;
	}
	if (utf8)
		tio.c_iflag |= IUTF8;
	else
		tio.c_iflag &= ~((tcflag_t)IUTF8);
	if (tcsetattr(priv->master_fd, TCSANOW, &tio) != 0) {
		set_errno_error(error, "tcsetattr");
		return FALSE;
	}
#else
	(void)utf8;
#endif
	return TRUE;
}

/* ------------------------------------------------------------------ */
/* Spawn via DTK GSubprocessLauncher                                   */
/* ------------------------------------------------------------------ */

typedef struct {
	VtePtyFlags pty_flags;
	GSpawnChildSetupFunc user_setup;
	gpointer user_data;
} ChildSetupCtx;

static void child_setup_cb(gpointer data)
{
	ChildSetupCtx *c = data;
	reset_child_signals();
	if (!(c->pty_flags & VTE_PTY_NO_SESSION)) {
		if (setsid() == -1)
			_exit(127);
	}
#ifdef TIOCSCTTY
	if (!(c->pty_flags & VTE_PTY_NO_CTTY)) {
		if (ioctl(STDIN_FILENO, TIOCSCTTY, 0) != 0)
			_exit(127);
	}
#endif
	if (c->user_setup)
		c->user_setup(c->user_data);
}

typedef struct {
	GPid pid;
	GSubprocess *subprocess; /* owned */
} SpawnResult;

static gboolean envv_has_name(const char *const *envv, const char *name)
{
	if (!envv)
		return FALSE;
	gsize len = strlen(name);
	for (guint i = 0; envv[i]; i++) {
		if (strncmp(envv[i], name, len) == 0 && envv[i][len] == '=')
			return TRUE;
	}
	return FALSE;
}

static char **build_environ(const char *const *envv, const char *cwd, gboolean inherit)
{
	char **env = inherit ? g_get_environ() : g_new0(char *, 1);
	if (!inherit)
		env[0] = NULL;

	/* Upstream starts from parent environment, forces TERM default,
	 * then applies envv (so envv can override TERM). COLORTERM and
	 * VTE_VERSION are forced afterwards. */
	if (!envv_has_name(envv, "TERM"))
		env = g_environ_setenv(env, "TERM", "xterm-256color", TRUE);
	if (envv) {
		for (guint i = 0; envv[i]; i++) {
			const char *eq = strchr(envv[i], '=');
			if (!eq)
				continue;
			char *name = g_strndup(envv[i], (gsize)(eq - envv[i]));
			env = g_environ_setenv(env, name, eq + 1, TRUE);
			g_free(name);
		}
	}
	env = g_environ_setenv(env, "COLORTERM", "truecolor", TRUE);
	env = g_environ_setenv(env, "VTE_VERSION", "8403", TRUE);
	if (cwd)
		env = g_environ_setenv(env, "PWD", cwd, TRUE);
	return env;
}

static gboolean spawn_subprocess_sync(VtePty *pty, const char *working_directory,
				     const char *const *argv, const char *const *envv,
				     int const *fds, int n_fds, int const *map_fds,
				     int n_map_fds, GSpawnFlags spawn_flags,
				     GSpawnChildSetupFunc child_setup,
				     gpointer child_setup_data,
				     GDestroyNotify child_setup_data_destroy, int timeout,
				     SpawnResult *out, GError **error)
{
	VtePtyPrivate *priv = vte_pty_get_priv(pty);
	gboolean ok = FALSE;
	GSubprocessLauncher *launcher = NULL;
	ChildSetupCtx *csc = NULL;
	int in_fd = -1, out_fd = -1, err_fd = -1;
	int *fd_owned = NULL; /* fds we still have to close ourselves */
	(void)timeout;

	g_return_val_if_fail(error == NULL || *error == NULL, FALSE);
	if (n_fds > 0) {
		fd_owned = g_new(int, n_fds);
		for (int i = 0; i < n_fds; i++)
			fd_owned[i] = (fds && fds[i] >= 0) ? fds[i] : -1;
	}
	if (!argv || !argv[0]) {
		g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT,
				    "argv must not be empty");
		goto out;
	}
	if ((spawn_flags & VTE_SPAWN_REQUIRE_SYSTEMD_SCOPE) != 0) {
		g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_NOT_SUPPORTED,
				    "systemd scope spawn is not supported");
		goto out;
	}
	if (n_map_fds > n_fds) {
		g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT,
				    "n_map_fds must not exceed n_fds");
		goto out;
	}
	for (int i = 0; i < n_map_fds; i++) {
		if (map_fds[i] >= 0 && map_fds[i] <= 2) {
			g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT,
					    "Mapping to stdin/stdout/stderr is not allowed");
			goto out;
		}
	}
	if (priv->master_fd < 0) {
		g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_CLOSED, "PTY is closed");
		goto out;
	}
	for (int i = 0; i < n_fds; i++) {
		int src = fd_owned[i];
		if (src < 0)
			continue;
		/* Upstream requires FD_CLOEXEC on passed fds. */
		int fdflags = fcntl(src, F_GETFD);
		if (fdflags < 0 || !(fdflags & FD_CLOEXEC)) {
			g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT,
					    "Passed file descriptors must have FD_CLOEXEC");
			goto out;
		}
	}

	in_fd = vte_pty_dup_slave(pty, error);
	if (in_fd < 0)
		goto out;
	out_fd = fcntl(in_fd, F_DUPFD_CLOEXEC, 0);
	if (out_fd < 0) {
		set_errno_error(error, "dup PTY slave");
		goto out;
	}
	err_fd = fcntl(in_fd, F_DUPFD_CLOEXEC, 0);
	if (err_fd < 0) {
		set_errno_error(error, "dup PTY slave");
		goto out;
	}

	GSubprocessFlags sub_flags = G_SUBPROCESS_FLAGS_NONE;
	if (spawn_flags & G_SPAWN_LEAVE_DESCRIPTORS_OPEN)
		sub_flags |= G_SUBPROCESS_FLAGS_INHERIT_FDS;
	launcher = g_subprocess_launcher_new(sub_flags);
	if (!launcher) {
		g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_FAILED,
				    "Failed to create GSubprocessLauncher");
		goto out;
	}

	g_subprocess_launcher_take_stdin_fd(launcher, in_fd);
	in_fd = -1; /* owned by launcher */
	g_subprocess_launcher_take_stdout_fd(launcher, out_fd);
	out_fd = -1;
	g_subprocess_launcher_take_stderr_fd(launcher, err_fd);
	err_fd = -1;

	for (int i = 0; i < n_fds; i++) {
		int src = fd_owned[i];
		if (src < 0)
			continue;
		int dst = (i < n_map_fds) ? map_fds[i] : -1;
		if (dst < 0) {
			/* Not mapped: consume (close) it, matching ownership. */
			close(src);
			fd_owned[i] = -1;
			continue;
		}
		g_subprocess_launcher_take_fd(launcher, src, dst);
		fd_owned[i] = -1; /* ownership transferred to launcher */
	}

	char **env = build_environ(envv, working_directory,
				   !(spawn_flags & VTE_SPAWN_NO_PARENT_ENVV));
	g_subprocess_launcher_set_environ(launcher, env);
	g_strfreev(env);
	if (working_directory)
		g_subprocess_launcher_set_cwd(launcher, working_directory);

	csc = g_new0(ChildSetupCtx, 1);
	csc->pty_flags = priv->flags;
	csc->user_setup = child_setup;
	csc->user_data = child_setup_data;
	g_subprocess_launcher_set_child_setup(launcher, child_setup_cb, csc, g_free);
	csc = NULL;

	GSubprocess *sub = g_subprocess_launcher_spawnv(launcher, argv, error);
	if (!sub)
		goto out;

	const char *id = g_subprocess_get_identifier(sub);
	long pid = id ? strtol(id, NULL, 10) : -1;
	if (pid <= 0) {
		g_object_unref(sub);
		g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_FAILED,
				    "Failed to determine child PID");
		goto out;
	}
	out->pid = (GPid)pid;
	out->subprocess = sub;
	vte_pty_set_subprocess(pty, sub);
	ok = TRUE;

out:
	if (in_fd >= 0)
		close(in_fd);
	if (out_fd >= 0)
		close(out_fd);
	if (err_fd >= 0)
		close(err_fd);
	if (launcher)
		g_object_unref(launcher);
	if (fd_owned) {
		for (int i = 0; i < n_fds; i++)
			if (fd_owned[i] >= 0)
				close(fd_owned[i]);
		g_free(fd_owned);
	}
	if (child_setup_data_destroy && child_setup_data) {
		/* Call once, matching upstream SpawnContext destruction. */
		child_setup_data_destroy(child_setup_data);
		child_setup_data_destroy = NULL;
	}
	return ok;
}


typedef struct {
	GTask *task;
	gssize pid;
	GError *error;
} SpawnDelivery;

static gboolean spawn_delivery_cb(gpointer data)
{
	SpawnDelivery *d = data;
	GTask *task = d->task;
	gssize pid = d->pid;
	GError *error = d->error;
	g_free(d);
	if (pid >= 0)
		g_task_return_int(task, pid);
	else
		g_task_return_error(task, error ? error :
				    g_error_new_literal(G_IO_ERROR, G_IO_ERROR_FAILED,
							"Spawn failed"));
	g_object_unref(task);
	return G_SOURCE_REMOVE;
}

static void spawn_task_return_async(GTask *task, gssize pid, GError *error)
{
	SpawnDelivery *d = g_new0(SpawnDelivery, 1);
	d->task = task;
	d->pid = pid;
	d->error = error;
	g_idle_add(spawn_delivery_cb, d);
}

void vte_pty_spawn_with_fds_async(VtePty *pty, const char *working_directory,
				  const char *const *argv, const char *const *envv,
				  int const *fds, int n_fds, int const *map_fds,
				  int n_map_fds, GSpawnFlags spawn_flags,
				  GSpawnChildSetupFunc child_setup,
				  gpointer child_setup_data,
				  GDestroyNotify child_setup_data_destroy, int timeout,
				  GCancellable *cancellable, GAsyncReadyCallback callback,
				  gpointer user_data)
{
	g_return_if_fail(VTE_IS_PTY(pty));
	g_return_if_fail(argv != NULL && argv[0] != NULL);

	GTask *task = g_task_new(pty, cancellable, callback, user_data);
	g_task_set_source_tag(task, (gpointer)vte_pty_spawn_async);
	g_task_set_check_cancellable(task, FALSE);

	if (cancellable && g_cancellable_is_cancelled(cancellable)) {
		for (int i = 0; i < n_fds; i++)
			if (fds && fds[i] >= 0)
				close(fds[i]);
		if (child_setup_data_destroy && child_setup_data)
			child_setup_data_destroy(child_setup_data);
		spawn_task_return_async(task, -1,
					g_error_new_literal(G_IO_ERROR, G_IO_ERROR_CANCELLED,
							    "Operation was cancelled"));
		return;
	}

	SpawnResult res = { -1, NULL };
	GError *error = NULL;
	gboolean ok = spawn_subprocess_sync(pty, working_directory, argv, envv, fds, n_fds,
					    map_fds, n_map_fds, spawn_flags, child_setup,
					    child_setup_data, child_setup_data_destroy,
					    timeout, &res, &error);
	if (ok) {
		spawn_task_return_async(task, res.pid, NULL);
		if (res.subprocess)
			g_object_unref(res.subprocess);
	} else {
		spawn_task_return_async(task, -1, error ? error : g_error_new_literal(
							     G_IO_ERROR, G_IO_ERROR_FAILED,
							     "Spawn failed"));
	}
}

void vte_pty_spawn_async(VtePty *pty, const char *working_directory, char **argv,
			 char **envv, GSpawnFlags spawn_flags,
			 GSpawnChildSetupFunc child_setup, gpointer child_setup_data,
			 GDestroyNotify child_setup_data_destroy, int timeout,
			 GCancellable *cancellable, GAsyncReadyCallback callback,
			 gpointer user_data)
{
	vte_pty_spawn_with_fds_async(pty, working_directory, (const char *const *)argv,
				     (const char *const *)envv, NULL, 0, NULL, 0,
				     spawn_flags, child_setup, child_setup_data,
				     child_setup_data_destroy, timeout, cancellable, callback,
				     user_data);
}

gboolean vte_pty_spawn_sync_internal(VtePty *pty, const char *working_directory,
				     const char *const *argv, const char *const *envv,
				     GSpawnFlags spawn_flags, GSpawnChildSetupFunc child_setup,
				     gpointer child_setup_data,
				     GDestroyNotify child_setup_data_destroy, int timeout,
				     GPid *child_pid, GError **error)
{
	g_return_val_if_fail(VTE_IS_PTY(pty), FALSE);
	SpawnResult res = { -1, NULL };
	if (!spawn_subprocess_sync(pty, working_directory, argv, envv, NULL, 0, NULL, 0,
				   spawn_flags, child_setup, child_setup_data,
				   child_setup_data_destroy, timeout, &res, error))
		return FALSE;
	if (child_pid)
		*child_pid = res.pid;
	if (res.subprocess)
		g_object_unref(res.subprocess);
	return TRUE;
}

gboolean vte_pty_spawn_finish(VtePty *pty, GAsyncResult *result, GPid *child_pid, GError **error)
{
	g_return_val_if_fail(VTE_IS_PTY(pty), FALSE);
	g_return_val_if_fail(G_IS_TASK(result), FALSE);
	if (child_pid)
		*child_pid = -1;
	if (!g_task_is_valid(result, pty)) {
		g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT,
				    "Invalid spawn result");
		return FALSE;
	}
	gssize pid = g_task_propagate_int(G_TASK(result), error);
	if (pid < 0)
		return FALSE;
	if (child_pid)
		*child_pid = (GPid)pid;
	return TRUE;
}
