/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK GLib file/path/environment helpers, GDir, shell quoting, POSIX spawn
 * wrappers and a compact GDateTime implementation.
 */
#include <glib.h>

#include <ctype.h>
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <pwd.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

extern char **environ;

/* ------------------------------------------------------------------ */
/* File errors                                                         */
/* ------------------------------------------------------------------ */

G_DEFINE_QUARK(g-file-error-quark, g_file_error)

GFileError g_file_error_from_errno(gint err_no)
{
	switch (err_no) {
	case EEXIST: return G_FILE_ERROR_EXIST;
	case EISDIR: return G_FILE_ERROR_ISDIR;
	case EACCES: return G_FILE_ERROR_ACCES;
	case ENAMETOOLONG: return G_FILE_ERROR_NAMETOOLONG;
	case ENOENT: return G_FILE_ERROR_NOENT;
	case ENOTDIR: return G_FILE_ERROR_NOTDIR;
	case ENXIO: return G_FILE_ERROR_NXIO;
	case ENODEV: return G_FILE_ERROR_NODEV;
	case EROFS: return G_FILE_ERROR_ROFS;
	case ETXTBSY: return G_FILE_ERROR_TXTBSY;
	case EFAULT: return G_FILE_ERROR_FAULT;
	case ELOOP: return G_FILE_ERROR_LOOP;
	case ENOSPC: return G_FILE_ERROR_NOSPC;
	case ENOMEM: return G_FILE_ERROR_NOMEM;
	case EMFILE: return G_FILE_ERROR_MFILE;
	case ENFILE: return G_FILE_ERROR_NFILE;
	case EBADF: return G_FILE_ERROR_BADF;
	case EINVAL: return G_FILE_ERROR_INVAL;
	case EPIPE: return G_FILE_ERROR_PIPE;
	case EAGAIN: return G_FILE_ERROR_AGAIN;
	case EINTR: return G_FILE_ERROR_INTR;
	case EIO: return G_FILE_ERROR_IO;
	case EPERM: return G_FILE_ERROR_PERM;
	case ENOSYS: return G_FILE_ERROR_NOSYS;
	default: return G_FILE_ERROR_FAILED;
	}
}

static void dtk_file_set_error(GError **error, gint errnum, const gchar *prefix,
			       const gchar *filename)
{
	if (error && !*error) {
		GFileError code = g_file_error_from_errno(errnum);
		gchar *msg = filename ? g_strdup_printf("%s \"%s\": %s", prefix, filename,
							g_strerror(errnum)) :
					g_strdup_printf("%s: %s", prefix, g_strerror(errnum));
		g_set_error_literal(error, G_FILE_ERROR, code, msg);
		g_free(msg);
	}
}

/* ------------------------------------------------------------------ */
/* File utilities                                                      */
/* ------------------------------------------------------------------ */

gboolean g_file_get_contents(const gchar *filename, gchar **contents, gsize *length,
			     GError **error)
{
	if (contents)
		*contents = NULL;
	if (length)
		*length = 0;
	if (!filename) {
		if (error && !*error)
			g_set_error_literal(error, G_FILE_ERROR, G_FILE_ERROR_INVAL,
					    "Filename must not be NULL");
		return FALSE;
	}
	int fd = open(filename, O_RDONLY | O_CLOEXEC);
	if (fd < 0) {
		dtk_file_set_error(error, errno, "Failed to open file", filename);
		return FALSE;
	}
	struct stat st;
	gsize cap = 0;
	if (fstat(fd, &st) == 0) {
		if (S_ISDIR(st.st_mode)) {
			close(fd);
			if (error && !*error)
				g_set_error(error, G_FILE_ERROR, G_FILE_ERROR_ISDIR,
					    "Failed to read file \"%s\": Is a directory",
					    filename);
			return FALSE;
		}
		if (S_ISREG(st.st_mode) && st.st_size > 0)
			cap = (gsize)st.st_size;
	}
	/* Pre-size regular files so loading needs one allocation, not a growing
	 * buffer plus a copy. */
	gchar *data = cap ? g_malloc(cap + 1) : NULL;
	gsize len = 0;
	guint8 buf[16384];
	for (;;) {
		ssize_t n = read(fd, buf, sizeof(buf));
		if (n < 0) {
			if (errno == EINTR)
				continue;
			int err = errno;
			close(fd);
			g_free(data);
			dtk_file_set_error(error, err, "Failed to read file", filename);
			return FALSE;
		}
		if (n == 0)
			break;
		if (len + (gsize)n > cap) {
			gsize new_cap = cap ? cap : 16384;
			while (new_cap < len + (gsize)n) {
				if (new_cap > G_MAXSIZE / 2)
					break;
				new_cap *= 2;
			}
			if (new_cap < len + (gsize)n)
				new_cap = len + (gsize)n;
			data = g_realloc(data, new_cap + 1);
			cap = new_cap;
		}
		memcpy(data + len, buf, (gsize)n);
		len += (gsize)n;
	}
	close(fd);
	if (!data)
		data = g_malloc(1);
	data[len] = '\0';
	if (contents)
		*contents = data;
	else
		g_free(data);
	if (length)
		*length = len;
	return TRUE;
}

gboolean g_file_set_contents_full(const gchar *filename, const gchar *contents, gssize length,
				  GFileSetContentsFlags flags, gint mode, GError **error)
{
	if (!filename) {
		if (error && !*error)
			g_set_error_literal(error, G_FILE_ERROR, G_FILE_ERROR_INVAL,
					    "Filename must not be NULL");
		return FALSE;
	}
	if (!contents) {
		contents = "";
		length = 0;
	}
	if (length < 0)
		length = (gssize)strlen(contents);
	if (mode == 0)
		mode = 0666;

	gchar *target = NULL;
	gboolean consistent = (flags & G_FILE_SET_CONTENTS_CONSISTENT) != 0;
	if (consistent)
		target = g_strdup_printf("%s.XXXXXX", filename);
	else
		target = g_strdup(filename);

	int fd;
	if (consistent) {
		fd = g_mkstemp_full(target, O_RDWR | O_CLOEXEC, mode);
	} else {
		fd = open(target, O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, mode);
	}
	if (fd < 0) {
		int err = errno;
		dtk_file_set_error(error, err, "Failed to open file for writing", filename);
		g_free(target);
		return FALSE;
	}
	gboolean ok = TRUE;
	gsize total = 0, want = (gsize)length;
	while (total < want) {
		ssize_t n = write(fd, contents + total, want - total);
		if (n < 0) {
			if (errno == EINTR)
				continue;
			dtk_file_set_error(error, errno, "Failed to write file", filename);
			ok = FALSE;
			break;
		}
		total += (gsize)n;
	}
	if (ok && (flags & G_FILE_SET_CONTENTS_DURABLE))
		fsync(fd);
	if (close(fd) != 0 && ok) {
		dtk_file_set_error(error, errno, "Failed to close file", filename);
		ok = FALSE;
	}
	if (ok && consistent) {
		if (rename(target, filename) != 0) {
			dtk_file_set_error(error, errno, "Failed to rename temporary file to",
					   filename);
			ok = FALSE;
		} else if (flags & G_FILE_SET_CONTENTS_DURABLE) {
			gchar *dir = g_path_get_dirname(filename);
			int dfd = open(dir, O_RDONLY | O_DIRECTORY | O_CLOEXEC);
			if (dfd >= 0) {
				fsync(dfd);
				close(dfd);
			}
			g_free(dir);
		}
	}
	if (!ok && consistent)
		unlink(target);
	g_free(target);
	return ok;
}

gboolean g_file_set_contents(const gchar *filename, const gchar *contents, gssize length,
			     GError **error)
{
	return g_file_set_contents_full(filename, contents, length, G_FILE_SET_CONTENTS_NONE,
					0666, error);
}

gchar *g_file_read_link(const gchar *filename, GError **error)
{
	gsize cap = 256;
	gchar *buf = g_malloc(cap);
	for (;;) {
		ssize_t n = readlink(filename, buf, cap - 1);
		if (n < 0) {
			dtk_file_set_error(error, errno, "Failed to read link", filename);
			g_free(buf);
			return NULL;
		}
		if ((gsize)n < cap - 1) {
			buf[n] = '\0';
			return buf;
		}
		cap *= 2;
		buf = g_realloc(buf, cap);
	}
}

gint g_mkdir(const gchar *pathname, gint mode)
{
	return mkdir(pathname, (mode_t)mode);
}

gint g_rmdir(const gchar *filename)
{
	return rmdir(filename);
}

gint g_unlink(const gchar *filename)
{
	return unlink(filename);
}

gint g_chmod(const gchar *filename, gint mode)
{
	return chmod(filename, (mode_t)mode);
}

gint g_mkdir_with_parents(const gchar *pathname, gint mode)
{
	if (!pathname)
		return -1;
	if (pathname[0] == '\0') {
		errno = ENOENT;
		return -1;
	}
	gchar *path = g_strdup(pathname);
	for (gchar *p = path + 1; *p; p++) {
		if (*p != '/')
			continue;
		*p = '\0';
		if (mkdir(path, (mode_t)mode) != 0 && errno != EEXIST) {
			g_free(path);
			return -1;
		}
		*p = '/';
	}
	if (mkdir(path, (mode_t)mode) != 0 && errno != EEXIST) {
		g_free(path);
		return -1;
	}
	g_free(path);
	return 0;
}

gchar *g_mkdtemp(gchar *tmpl)
{
	return mkdtemp(tmpl);
}

gint g_mkstemp_full(gchar *tmpl, gint flags, gint mode)
{
	(void)flags;
	(void)mode;
	return mkstemp(tmpl);
}

gint g_mkstemp(gchar *tmpl)
{
	return mkstemp(tmpl);
}

gint g_file_open_tmp(const gchar *tmpl, gchar **name_used, GError **error)
{
	gchar *path = g_strdup_printf("%s/%s", g_get_tmp_dir(), tmpl ? tmpl : "fileXXXXXX");
	int fd = mkstemp(path);
	if (fd < 0) {
		int err = errno;
		dtk_file_set_error(error, err, "Failed to create temporary file", path);
		g_free(path);
		return -1;
	}
	if (name_used)
		*name_used = path;
	else
		g_free(path);
	return fd;
}

/* ------------------------------------------------------------------ */
/* Path building                                                       */
/* ------------------------------------------------------------------ */

gchar *g_build_pathv(const gchar *separator, gchar **args)
{
	if (!args)
		return NULL;
	if (!separator)
		separator = "/";
	gsize sep_len = strlen(separator);
	GString *out = g_string_new(NULL);
	gboolean first = TRUE;
	for (gchar **arg = args; *arg; arg++) {
		const gchar *part = *arg;
		if (!*part)
			continue;
		if (!first && sep_len > 0) {
			gsize len = out->len;
			gboolean ends_sep = len >= sep_len &&
					    strncmp(out->str + len - sep_len, separator, sep_len) == 0;
			gboolean starts_sep = strncmp(part, separator, sep_len) == 0;
			if (ends_sep && starts_sep)
				part += sep_len;
			else if (!ends_sep && !starts_sep)
				g_string_append(out, separator);
		}
		g_string_append(out, part);
		first = FALSE;
	}
	return g_string_free_and_steal(out);
}

gchar *g_build_path(const gchar *separator, const gchar *first_element, ...)
{
	va_list ap;
	va_start(ap, first_element);
	gsize n = 0, cap = 8;
	gchar **args = g_new(gchar *, cap);
	const gchar *el = first_element;
	while (el) {
		if (n + 1 >= cap) {
			cap *= 2;
			args = g_renew(gchar *, args, cap);
		}
		args[n++] = (gchar *)el;
		el = va_arg(ap, const gchar *);
	}
	va_end(ap);
	args[n] = NULL;
	gchar *ret = g_build_pathv(separator, args);
	g_free(args);
	return ret;
}

gchar *g_build_filenamev(gchar **args)
{
	return g_build_pathv("/", args);
}

gchar *g_build_filename_valist(const gchar *first_element, va_list *args)
{
	GString *out = g_string_new(NULL);
	const gchar *part = first_element;
	gboolean first = TRUE;
	while (part) {
		gsize plen = strlen(part);
		if (plen > 0) {
			if (!first && out->len > 0 && out->str[out->len - 1] != '/' &&
			    part[0] != '/')
				g_string_append_c(out, '/');
			else if (out->len > 0 && out->str[out->len - 1] == '/' &&
				 part[0] == '/')
				part++;
			g_string_append(out, part);
			first = FALSE;
		}
		part = va_arg(*args, const gchar *);
	}
	if (out->len == 0)
		g_string_append_c(out, '.');
	return g_string_free_and_steal(out);
}

const gchar *g_path_skip_root(const gchar *file_name)
{
	if (!file_name)
		return NULL;
	const gchar *p = file_name;
	while (*p == '/')
		p++;
	return p;
}

gchar *g_canonicalize_filename(const gchar *filename, const gchar *relative_to)
{
	if (!filename)
		return NULL;
	GString *abs = g_string_new(NULL);
	if (filename[0] == '/') {
		g_string_append(abs, filename);
	} else {
		if (relative_to && relative_to[0]) {
			g_string_append(abs, relative_to);
			if (abs->len == 0 || abs->str[abs->len - 1] != '/')
				g_string_append_c(abs, '/');
		} else {
			gchar *cwd = g_get_current_dir();
			g_string_append(abs, cwd);
			g_free(cwd);
			if (abs->len == 0 || abs->str[abs->len - 1] != '/')
				g_string_append_c(abs, '/');
		}
		g_string_append(abs, filename);
	}
	gchar **parts = g_strsplit(abs->str, "/", -1);
	g_string_free(abs, TRUE);
	guint n = g_strv_length(parts);
	gchar **stack = g_new0(gchar *, n + 1);
	guint depth = 0;
	for (guint i = 0; i < n; i++) {
		if (parts[i][0] == '\0' || strcmp(parts[i], ".") == 0)
			continue;
		if (strcmp(parts[i], "..") == 0) {
			if (depth > 0)
				depth--;
			continue;
		}
		stack[depth++] = parts[i];
	}
	GString *out = g_string_new(NULL);
	if (depth == 0) {
		g_string_append_c(out, '/');
	} else {
		for (guint i = 0; i < depth; i++) {
			g_string_append_c(out, '/');
			g_string_append(out, stack[i]);
		}
	}
	g_free(stack);
	g_strfreev(parts);
	return g_string_free_and_steal(out);
}

/* ------------------------------------------------------------------ */
/* User directories and environment                                    */
/* ------------------------------------------------------------------ */

static gchar *dtk_home_dir;
static gchar *dtk_tmp_dir;
static gchar *dtk_user_name;
static gchar *dtk_real_name;
static gchar *dtk_host_name;
static gchar *dtk_runtime_dir;
static gchar *dtk_config_dir;
static gchar *dtk_data_dir;
static gchar *dtk_cache_dir;
static gchar *dtk_prgname;
static gchar *dtk_appname;
static gchar **dtk_system_data_dirs;
static GHashTable *dtk_special_dirs;
static pthread_mutex_t dtk_utils_lock = PTHREAD_MUTEX_INITIALIZER;

static const gchar *dtk_env_or(const gchar *var, const gchar *fallback)
{
	const gchar *v = getenv(var);
	return (v && *v) ? v : fallback;
}

const gchar *g_get_home_dir(void)
{
	if (!dtk_home_dir) {
		const gchar *home = getenv("HOME");
		if (!home || !*home) {
			struct passwd *pw = getpwuid(getuid());
			if (pw && pw->pw_dir)
				home = pw->pw_dir;
		}
		dtk_home_dir = g_strdup(home ? home : "/");
	}
	return dtk_home_dir;
}

const gchar *g_get_tmp_dir(void)
{
	if (!dtk_tmp_dir)
		dtk_tmp_dir = g_strdup(dtk_env_or("TMPDIR", "/tmp"));
	return dtk_tmp_dir;
}

const gchar *g_get_user_name(void)
{
	if (!dtk_user_name) {
		struct passwd *pw = getpwuid(getuid());
		dtk_user_name = g_strdup(pw && pw->pw_name ? pw->pw_name :
					 dtk_env_or("USER", "unknown"));
	}
	return dtk_user_name;
}

const gchar *g_get_real_name(void)
{
	if (!dtk_real_name) {
		struct passwd *pw = getpwuid(getuid());
		if (pw && pw->pw_gecos && *pw->pw_gecos)
			dtk_real_name = g_strdup(pw->pw_gecos);
		else
			dtk_real_name = g_strdup(dtk_env_or("USER", "unknown"));
	}
	return dtk_real_name;
}

const gchar *g_get_host_name(void)
{
	if (!dtk_host_name) {
		char buf[256] = "localhost";
		if (gethostname(buf, sizeof(buf) - 1) == 0)
			buf[sizeof(buf) - 1] = '\0';
		dtk_host_name = g_strdup(buf);
	}
	return dtk_host_name;
}

static const gchar *dtk_user_subdir(gchar **cache, const gchar *env, const gchar *suffix)
{
	if (!*cache) {
		const gchar *base = getenv(env);
		if (base && *base)
			*cache = g_strdup(base);
		else
			*cache = g_build_filename(g_get_home_dir(), suffix, NULL);
	}
	return *cache;
}

const gchar *g_get_user_config_dir(void)
{
	return dtk_user_subdir(&dtk_config_dir, "XDG_CONFIG_HOME", ".config");
}

const gchar *g_get_user_data_dir(void)
{
	return dtk_user_subdir(&dtk_data_dir, "XDG_DATA_HOME", ".local/share");
}

const gchar *g_get_user_cache_dir(void)
{
	return dtk_user_subdir(&dtk_cache_dir, "XDG_CACHE_HOME", ".cache");
}

const gchar *g_get_user_runtime_dir(void)
{
	if (!dtk_runtime_dir) {
		const gchar *base = getenv("XDG_RUNTIME_DIR");
		if (base && *base)
			dtk_runtime_dir = g_strdup(base);
		else
			dtk_runtime_dir = g_strdup_printf("/run/user/%u", (guint)getuid());
	}
	return dtk_runtime_dir;
}

const gchar *const *g_get_system_data_dirs(void)
{
	if (!dtk_system_data_dirs) {
		const gchar *xdg = getenv("XDG_DATA_DIRS");
		gchar *joined = xdg && *xdg ? g_strdup(xdg) :
				g_strdup("/usr/local/share:/usr/share");
		dtk_system_data_dirs = g_strsplit(joined, ":", -1);
		g_free(joined);
	}
	return (const gchar *const *)dtk_system_data_dirs;
}

const gchar *const *g_get_system_config_dirs(void)
{
	static const gchar *dirs[] = { "/etc/xdg", NULL };
	const gchar *xdg = getenv("XDG_CONFIG_DIRS");
	if (xdg && *xdg) {
		static gchar **parsed;
		if (!parsed)
			parsed = g_strsplit(xdg, ":", -1);
		return (const gchar *const *)parsed;
	}
	return dirs;
}

const gchar *g_get_prgname(void)
{
	return dtk_prgname;
}

void g_set_prgname(const gchar *prgname)
{
	g_free(dtk_prgname);
	dtk_prgname = g_strdup(prgname);
}

const gchar *g_get_application_name(void)
{
	return dtk_appname;
}

void g_set_application_name(const gchar *application_name)
{
	g_free(dtk_appname);
	dtk_appname = g_strdup(application_name);
}

const gchar *g_get_user_special_dir(GUserDirectory directory)
{
	static const char *names[] = {
		"DESKTOP", "DOCUMENTS", "DOWNLOAD", "MUSIC",
		"PICTURES", "PUBLICSHARE", "TEMPLATES", "VIDEOS"
	};
	static const char *fallbacks[] = {
		"Desktop", "Documents", "Downloads", "Music",
		"Pictures", "Public", "Templates", "Videos"
	};
	if ((gint)directory < 0 || directory >= G_USER_N_DIRECTORIES)
		return NULL;
	pthread_mutex_lock(&dtk_utils_lock);
	if (!dtk_special_dirs)
		dtk_special_dirs = g_hash_table_new_full(NULL, NULL, NULL, g_free);
	gpointer value = g_hash_table_lookup(dtk_special_dirs, GINT_TO_POINTER(directory));
	if (!value) {
		gchar *user_dirs = g_build_filename(g_get_user_config_dir(), "user-dirs.dirs", NULL);
		gchar *content = NULL;
		gsize len = 0;
		gchar *spec = NULL;
		if (g_file_get_contents(user_dirs, &content, &len, NULL)) {
			gchar *key = g_strdup_printf("XDG_%s_DIR=", names[directory]);
			gchar *line = strstr(content, key);
			if (line) {
				line += strlen(key);
				gchar *end = strchr(line, '\n');
				gsize l = end ? (gsize)(end - line) : strlen(line);
				gchar *val = g_strndup(line, l);
				g_strstrip(val);
				if (val[0] == '"')
					val++;
				if (val[strlen(val) - 1] == '"')
					val[strlen(val) - 1] = '\0';
				if (g_str_has_prefix(val, "$HOME"))
					spec = g_build_filename(g_get_home_dir(), val + 5, NULL);
				else
					spec = g_strdup(val);
				g_free(val);
			}
			g_free(key);
		}
		g_free(content);
		g_free(user_dirs);
		if (!spec)
			spec = g_build_filename(g_get_home_dir(), fallbacks[directory], NULL);
		value = spec;
		g_hash_table_insert(dtk_special_dirs, GINT_TO_POINTER(directory), value);
	}
	pthread_mutex_unlock(&dtk_utils_lock);
	return value;
}

const gchar *g_getenv(const gchar *variable)
{
	return variable ? getenv(variable) : NULL;
}

gboolean g_setenv(const gchar *variable, const gchar *value, gboolean overwrite)
{
	if (!variable || !value || strchr(variable, '='))
		return FALSE;
	return setenv(variable, value, overwrite ? 1 : 0) == 0;
}

void g_unsetenv(const gchar *variable)
{
	if (variable)
		unsetenv(variable);
}

gchar **g_get_environ(void)
{
	gsize n = 0;
	while (environ && environ[n])
		n++;
	gchar **copy = g_new0(gchar *, n + 1);
	for (gsize i = 0; i < n; i++)
		copy[i] = g_strdup(environ[i]);
	return copy;
}

gchar *g_environ_getenv(gchar **envp, const gchar *variable)
{
	if (!envp || !variable)
		return NULL;
	gsize vlen = strlen(variable);
	for (gchar **e = envp; *e; e++) {
		if (strncmp(*e, variable, vlen) == 0 && (*e)[vlen] == '=')
			return *e + vlen + 1;
	}
	return NULL;
}

gchar **g_environ_setenv(gchar **envp, const gchar *variable, const gchar *value,
			 gboolean overwrite)
{
	if (!envp)
		envp = g_new0(gchar *, 1);
	if (!variable || !value)
		return envp;
	gsize vlen = strlen(variable);
	gsize n = 0;
	while (envp[n])
		n++;
	for (gsize i = 0; i < n; i++) {
		if (strncmp(envp[i], variable, vlen) == 0 && envp[i][vlen] == '=') {
			if (!overwrite)
				return envp;
			g_free(envp[i]);
			envp[i] = g_strdup_printf("%s=%s", variable, value);
			return envp;
		}
	}
	envp = g_renew(gchar *, envp, n + 2);
	envp[n] = g_strdup_printf("%s=%s", variable, value);
	envp[n + 1] = NULL;
	return envp;
}

gchar **g_environ_unsetenv(gchar **envp, const gchar *variable)
{
	if (!envp || !variable)
		return envp;
	gsize vlen = strlen(variable);
	gsize dst = 0;
	for (gsize i = 0; envp[i]; i++) {
		if (strncmp(envp[i], variable, vlen) == 0 && envp[i][vlen] == '=') {
			g_free(envp[i]);
		} else {
			envp[dst++] = envp[i];
		}
	}
	envp[dst] = NULL;
	return envp;
}

/* ------------------------------------------------------------------ */
/* GDir                                                                */
/* ------------------------------------------------------------------ */

struct _GDir {
	DIR *dir;
	gchar *path;
};

GDir *g_dir_open(const gchar *path, guint flags, GError **error)
{
	(void)flags;
	DIR *dir = opendir(path);
	if (!dir) {
		dtk_file_set_error(error, errno, "Error opening directory", path);
		return NULL;
	}
	GDir *gdir = g_new0(GDir, 1);
	gdir->dir = dir;
	gdir->path = g_strdup(path);
	return gdir;
}

const gchar *g_dir_read_name(GDir *dir)
{
	if (!dir || !dir->dir)
		return NULL;
	struct dirent *ent;
	while ((ent = readdir(dir->dir)) != NULL) {
		if (strcmp(ent->d_name, ".") == 0 || strcmp(ent->d_name, "..") == 0)
			continue;
		return ent->d_name;
	}
	return NULL;
}

void g_dir_rewind(GDir *dir)
{
	if (dir && dir->dir)
		rewinddir(dir->dir);
}

void g_dir_close(GDir *dir)
{
	if (!dir)
		return;
	if (dir->dir)
		closedir(dir->dir);
	g_free(dir->path);
	g_free(dir);
}

/* ------------------------------------------------------------------ */
/* Shell quoting / parsing                                             */
/* ------------------------------------------------------------------ */

G_DEFINE_QUARK(g-shell-error-quark, g_shell_error)

gboolean g_shell_parse_argv(const gchar *command_line, gint *argcp, gchar ***argvp,
			    GError **error)
{
	if (argcp)
		*argcp = 0;
	if (argvp)
		*argvp = NULL;
	if (!command_line) {
		if (error && !*error)
			g_set_error_literal(error, G_SHELL_ERROR, G_SHELL_ERROR_FAILED,
					    "Empty command line");
		return FALSE;
	}
	GPtrArray *args = g_ptr_array_new_with_free_func(g_free);
	const gchar *p = command_line;
	while (*p) {
		while (*p && g_ascii_isspace(*p))
			p++;
		if (!*p)
			break;
		GString *arg = g_string_new(NULL);
		gboolean in_single = FALSE, in_double = FALSE;
		while (*p) {
			if (in_single) {
				if (*p == '\'')
					in_single = FALSE;
				else
					g_string_append_c(arg, *p);
				p++;
			} else if (in_double) {
				if (*p == '"') {
					in_double = FALSE;
					p++;
				} else if (*p == '\\' && p[1] &&
					   strchr("$`\"\\\n", p[1])) {
					if (p[1] != '\n')
						g_string_append_c(arg, p[1]);
					p += 2;
				} else {
					g_string_append_c(arg, *p++);
				}
			} else {
				if (g_ascii_isspace(*p))
					break;
				if (*p == '\'') {
					in_single = TRUE;
					p++;
				} else if (*p == '"') {
					in_double = TRUE;
					p++;
				} else if (*p == '\\') {
					if (p[1])
						g_string_append_c(arg, p[1]);
					p += p[1] ? 2 : 1;
				} else {
					g_string_append_c(arg, *p++);
				}
			}
		}
		if (in_single || in_double) {
			g_string_free(arg, TRUE);
			g_ptr_array_unref(args);
			if (error && !*error)
				g_set_error_literal(error, G_SHELL_ERROR,
						    G_SHELL_ERROR_BAD_QUOTING,
						    "Text ended before matching quote was found");
			return FALSE;
		}
		g_ptr_array_add(args, g_string_free_and_steal(arg));
	}
	if (args->len == 0) {
		g_ptr_array_unref(args);
		if (error && !*error)
			g_set_error_literal(error, G_SHELL_ERROR, G_SHELL_ERROR_EMPTY_STRING,
					    "Command line is empty");
		return FALSE;
	}
	guint n = args->len;
	gchar **argv = g_new0(gchar *, n + 1);
	for (guint i = 0; i < n; i++)
		argv[i] = g_strdup(args->pdata[i]);
	g_ptr_array_unref(args);
	if (argcp)
		*argcp = (gint)n;
	if (argvp)
		*argvp = argv;
	else
		g_strfreev(argv);
	return TRUE;
}

gchar *g_shell_quote(const gchar *unquoted_string)
{
	if (!unquoted_string)
		return NULL;
	GString *out = g_string_new("'");
	for (const gchar *p = unquoted_string; *p; p++) {
		if (*p == '\'')
			g_string_append(out, "'\\''");
		else
			g_string_append_c(out, *p);
	}
	g_string_append_c(out, '\'');
	return g_string_free_and_steal(out);
}

gchar *g_shell_unquote(const gchar *quoted_string, GError **error)
{
	if (!quoted_string)
		return NULL;
	GString *out = g_string_new(NULL);
	const gchar *p = quoted_string;
	while (*p) {
		if (*p == '\'') {
			p++;
			while (*p && *p != '\'')
				g_string_append_c(out, *p++);
			if (*p != '\'') {
				g_string_free(out, TRUE);
				if (error && !*error)
					g_set_error_literal(error, G_SHELL_ERROR,
							    G_SHELL_ERROR_BAD_QUOTING,
							    "Unterminated single quote");
				return NULL;
			}
			p++;
		} else if (*p == '"') {
			p++;
			while (*p && *p != '"') {
				if (*p == '\\' && p[1]) {
					p++;
					g_string_append_c(out, *p++);
				} else {
					g_string_append_c(out, *p++);
				}
			}
			if (*p != '"') {
				g_string_free(out, TRUE);
				if (error && !*error)
					g_set_error_literal(error, G_SHELL_ERROR,
							    G_SHELL_ERROR_BAD_QUOTING,
							    "Unterminated double quote");
				return NULL;
			}
			p++;
		} else if (*p == '\\') {
			p++;
			if (*p)
				g_string_append_c(out, *p++);
		} else {
			g_string_append_c(out, *p++);
		}
	}
	return g_string_free_and_steal(out);
}

/* ------------------------------------------------------------------ */
/* Process spawning                                                    */
/* ------------------------------------------------------------------ */

G_DEFINE_QUARK(g-spawn-error-quark, g_spawn_error)
G_DEFINE_QUARK(g-spawn-exit-error-quark, g_spawn_exit_error)

static GSpawnError dtk_spawn_errno_code(gint err)
{
	switch (err) {
	case EACCES: return G_SPAWN_ERROR_ACCES;
	case EPERM: return G_SPAWN_ERROR_PERM;
	case E2BIG: return G_SPAWN_ERROR_TOO_BIG;
	case ENOEXEC: return G_SPAWN_ERROR_NOEXEC;
	case ENAMETOOLONG: return G_SPAWN_ERROR_NAMETOOLONG;
	case ENOENT: return G_SPAWN_ERROR_NOENT;
	case ENOMEM: return G_SPAWN_ERROR_NOMEM;
	case ENOTDIR: return G_SPAWN_ERROR_NOTDIR;
	case ELOOP: return G_SPAWN_ERROR_LOOP;
	case ETXTBSY: return G_SPAWN_ERROR_TXTBUSY;
	case EIO: return G_SPAWN_ERROR_IO;
	case ENFILE: return G_SPAWN_ERROR_NFILE;
	case EMFILE: return G_SPAWN_ERROR_MFILE;
	case EINVAL: return G_SPAWN_ERROR_INVAL;
	case EISDIR: return G_SPAWN_ERROR_ISDIR;
	default: return G_SPAWN_ERROR_FAILED;
	}
}

static void dtk_spawn_exec(const gchar *working_directory, gchar **argv, gchar **envp,
			   GSpawnFlags flags, GSpawnChildSetupFunc child_setup,
			   gpointer user_data, gboolean use_stdin, gint stdin_fd,
			   gboolean use_stdout, gint stdout_fd, gboolean use_stderr,
			   gint stderr_fd, int err_pipe[2]) G_GNUC_NORETURN;
static void dtk_spawn_exec(const gchar *working_directory, gchar **argv, gchar **envp,
			   GSpawnFlags flags, GSpawnChildSetupFunc child_setup,
			   gpointer user_data, gboolean use_stdin, gint stdin_fd,
			   gboolean use_stdout, gint stdout_fd, gboolean use_stderr,
			   gint stderr_fd, int err_pipe[2])
{
	int devnull = -1;
	if (working_directory && chdir(working_directory) != 0) {
		int err = errno;
		ssize_t wr = write(err_pipe[1], &err, sizeof(err));
		(void)wr;
		_exit(127);
	}
	if (use_stdin) {
		dup2(stdin_fd, 0);
	} else if (!(flags & G_SPAWN_CHILD_INHERITS_STDIN) ||
		   (flags & G_SPAWN_STDIN_FROM_DEV_NULL)) {
		devnull = open("/dev/null", O_RDONLY);
		if (devnull >= 0) {
			dup2(devnull, 0);
			close(devnull);
		}
	}
	if (use_stdout) {
		dup2(stdout_fd, 1);
	} else if ((flags & G_SPAWN_STDOUT_TO_DEV_NULL) ||
		   !(flags & G_SPAWN_CHILD_INHERITS_STDOUT)) {
		/* Default for chosen pipe mode is handled by caller; inherit when unspecified */
	}
	if ((flags & G_SPAWN_STDOUT_TO_DEV_NULL)) {
		devnull = open("/dev/null", O_WRONLY);
		if (devnull >= 0) {
			dup2(devnull, 1);
			close(devnull);
		}
	}
	if (use_stderr) {
		dup2(stderr_fd, 2);
	} else if (flags & G_SPAWN_STDERR_TO_DEV_NULL) {
		devnull = open("/dev/null", O_WRONLY);
		if (devnull >= 0) {
			dup2(devnull, 2);
			close(devnull);
		}
	}
	if (use_stdin && stdin_fd > 2)
		close(stdin_fd);
	if (use_stdout && stdout_fd > 2)
		close(stdout_fd);
	if (use_stderr && stderr_fd > 2)
		close(stderr_fd);
	if (child_setup)
		child_setup(user_data);
	const gchar *file = argv[0];
	gchar **child_argv = argv;
	if ((flags & G_SPAWN_FILE_AND_ARGV_ZERO) && argv[1])
		child_argv = argv;
	if ((flags & G_SPAWN_SEARCH_PATH) || (flags & G_SPAWN_SEARCH_PATH_FROM_ENVP)) {
		if (envp)
			execvpe(file, child_argv, envp);
		else
			execvp(file, child_argv);
	} else {
		if (envp)
			execve(file, child_argv, envp);
		else
			execv(file, child_argv);
	}
	int err = errno;
	ssize_t wr = write(err_pipe[1], &err, sizeof(err));
	(void)wr;
	_exit(127);
}

static gboolean dtk_spawn_do(const gchar *working_directory, gchar **argv, gchar **envp,
			     GSpawnFlags flags, GSpawnChildSetupFunc child_setup,
			     gpointer user_data, gint *child_pid, gint *stdin_out,
			     gint *stdout_out, gint *stderr_out, GError **error)
{
	if (!argv || !argv[0]) {
		if (error && !*error)
			g_set_error_literal(error, G_SPAWN_ERROR, G_SPAWN_ERROR_FAILED,
					    "argv must not be empty");
		return FALSE;
	}
	int errpipe[2];
	if (pipe2(errpipe, O_CLOEXEC) != 0) {
		if (error && !*error)
			g_set_error(error, G_SPAWN_ERROR, G_SPAWN_ERROR_FAILED,
				    "Failed to create pipe: %s", g_strerror(errno));
		return FALSE;
	}
	int in_p[2] = { -1, -1 }, out_p[2] = { -1, -1 }, err_p[2] = { -1, -1 };
	gboolean want_in = stdin_out != NULL;
	gboolean want_out = stdout_out != NULL;
	gboolean want_err = stderr_out != NULL;
	if (want_in && pipe2(in_p, O_CLOEXEC) != 0)
		goto pipe_fail;
	if (want_out && pipe2(out_p, O_CLOEXEC) != 0)
		goto pipe_fail;
	if (want_err && pipe2(err_p, O_CLOEXEC) != 0)
		goto pipe_fail;

	pid_t pid = fork();
	if (pid < 0) {
		int err = errno;
		if (error && !*error)
			g_set_error(error, G_SPAWN_ERROR, G_SPAWN_ERROR_FORK,
				    "Failed to fork: %s", g_strerror(err));
		goto fail;
	}
	if (pid == 0) {
		close(errpipe[0]);
		if (want_in) {
			dup2(in_p[0], 0);
			close(in_p[0]);
			close(in_p[1]);
		}
		if (want_out) {
			dup2(out_p[1], 1);
			close(out_p[0]);
			close(out_p[1]);
		}
		if (want_err) {
			dup2(err_p[1], 2);
			close(err_p[0]);
			close(err_p[1]);
		}
		GSpawnFlags child_flags = flags;
		if (want_in)
			child_flags = (child_flags & ~G_SPAWN_STDIN_FROM_DEV_NULL) |
				      G_SPAWN_CHILD_INHERITS_STDIN;
		dtk_spawn_exec(working_directory, argv, envp, child_flags, child_setup,
			       user_data, FALSE, -1, FALSE, -1, FALSE, -1, errpipe);
	}
	close(errpipe[1]);
	if (want_in) {
		close(in_p[0]);
		in_p[0] = -1;
	}
	if (want_out) {
		close(out_p[1]);
		out_p[1] = -1;
	}
	if (want_err) {
		close(err_p[1]);
		err_p[1] = -1;
	}
	int child_errno = 0;
	ssize_t n;
	do {
		n = read(errpipe[0], &child_errno, sizeof(child_errno));
	} while (n < 0 && errno == EINTR);
	close(errpipe[0]);
	if (n == sizeof(child_errno) && child_errno != 0) {
		waitpid(pid, NULL, 0);
		if (error && !*error)
			g_set_error(error, G_SPAWN_ERROR, dtk_spawn_errno_code(child_errno),
				    "Failed to execute child process \"%s\": %s", argv[0],
				    g_strerror(child_errno));
		goto fail;
	}
	if (want_in)
		*stdin_out = in_p[1];
	if (want_out)
		*stdout_out = out_p[0];
	if (want_err)
		*stderr_out = err_p[0];
	if (child_pid)
		*child_pid = (gint)pid;
	return TRUE;

pipe_fail:
	if (error && !*error)
		g_set_error(error, G_SPAWN_ERROR, G_SPAWN_ERROR_FAILED,
			    "Failed to create pipe: %s", g_strerror(errno));
fail:
	if (in_p[0] >= 0) close(in_p[0]);
	if (in_p[1] >= 0) close(in_p[1]);
	if (out_p[0] >= 0) close(out_p[0]);
	if (out_p[1] >= 0) close(out_p[1]);
	if (err_p[0] >= 0) close(err_p[0]);
	if (err_p[1] >= 0) close(err_p[1]);
	close(errpipe[0]);
	return FALSE;
}

typedef struct DTKReapArg {
	pid_t pid;
} DTKReapArg;

static void *dtk_reaper(void *data)
{
	DTKReapArg *arg = data;
	int status;
	while (waitpid(arg->pid, &status, 0) < 0 && errno == EINTR)
		;
	g_free(arg);
	return NULL;
}

static void dtk_spawn_reap_async(pid_t pid)
{
	DTKReapArg *arg = g_new(DTKReapArg, 1);
	arg->pid = pid;
	pthread_t tid;
	pthread_attr_t attr;
	pthread_attr_init(&attr);
	pthread_attr_setdetachstate(&attr, PTHREAD_CREATE_DETACHED);
	if (pthread_create(&tid, &attr, dtk_reaper, arg) != 0)
		g_free(arg);
	pthread_attr_destroy(&attr);
}

gboolean g_spawn_async_with_pipes(const gchar *working_directory, gchar **argv, gchar **envp,
				  GSpawnFlags flags, GSpawnChildSetupFunc child_setup,
				  gpointer user_data, gint *child_pid, gint *standard_input,
				  gint *standard_output, gint *standard_error,
				  GError **error)
{
	gint pid = 0;
	gint in_fd = -1, out_fd = -1, err_fd = -1;
	gboolean ok = dtk_spawn_do(working_directory, argv, envp, flags, child_setup,
				   user_data, &pid, standard_input ? &in_fd : NULL,
				   standard_output ? &out_fd : NULL,
				   standard_error ? &err_fd : NULL, error);
	if (!ok)
		return FALSE;
	if (!(flags & G_SPAWN_DO_NOT_REAP_CHILD))
		dtk_spawn_reap_async(pid);
	if (child_pid)
		*child_pid = (flags & G_SPAWN_DO_NOT_REAP_CHILD) ? pid : 0;
	if (standard_input)
		*standard_input = in_fd;
	if (standard_output)
		*standard_output = out_fd;
	if (standard_error)
		*standard_error = err_fd;
	return TRUE;
}

gboolean g_spawn_async(const gchar *working_directory, gchar **argv, gchar **envp,
		       GSpawnFlags flags, GSpawnChildSetupFunc child_setup, gpointer user_data,
		       gint *child_pid, GError **error)
{
	return g_spawn_async_with_pipes(working_directory, argv, envp, flags, child_setup,
					user_data, child_pid, NULL, NULL, NULL, error);
}

gboolean g_spawn_sync(const gchar *working_directory, gchar **argv, gchar **envp,
		      GSpawnFlags flags, GSpawnChildSetupFunc child_setup, gpointer user_data,
		      gchar **standard_output, gchar **standard_error, gint *wait_status,
		      GError **error)
{
	if (standard_output)
		*standard_output = NULL;
	if (standard_error)
		*standard_error = NULL;
	if (wait_status)
		*wait_status = 0;
	gint pid = 0, out_fd = -1, err_fd = -1;
	if (!dtk_spawn_do(working_directory, argv, envp, flags, child_setup, user_data, &pid,
			  NULL, standard_output ? &out_fd : NULL,
			  standard_error ? &err_fd : NULL, error))
		return FALSE;
	gchar *out_str = NULL, *err_str = NULL;
	/* Read both pipes with poll to avoid deadlock on large output. */
	if (out_fd >= 0)
		fcntl(out_fd, F_SETFL, fcntl(out_fd, F_GETFL) | O_NONBLOCK);
	if (err_fd >= 0)
		fcntl(err_fd, F_SETFL, fcntl(err_fd, F_GETFL) | O_NONBLOCK);
	GString *out = g_string_new(NULL), *err = g_string_new(NULL);
	int open_count = (out_fd >= 0) + (err_fd >= 0);
	while (open_count > 0) {
		struct pollfd pfds[2];
		int nfds = 0;
		int out_idx = -1, err_idx = -1;
		if (out_fd >= 0) {
			out_idx = nfds;
			pfds[nfds++] = (struct pollfd){ .fd = out_fd, .events = POLLIN };
		}
		if (err_fd >= 0) {
			err_idx = nfds;
			pfds[nfds++] = (struct pollfd){ .fd = err_fd, .events = POLLIN };
		}
		int rc = poll(pfds, nfds, 1000);
		if (rc < 0) {
			if (errno == EINTR)
				continue;
			break;
		}
		if (rc == 0)
			break;
		gchar buf[8192];
		if (out_idx >= 0 && (pfds[out_idx].revents & (POLLIN | POLLHUP | POLLERR))) {
			ssize_t n = read(out_fd, buf, sizeof(buf));
			if (n > 0)
				g_string_append_len(out, buf, n);
			else if (n == 0 || (n < 0 && errno != EAGAIN && errno != EINTR)) {
				close(out_fd);
				out_fd = -1;
				open_count--;
			}
		}
		if (err_idx >= 0 && (pfds[err_idx].revents & (POLLIN | POLLHUP | POLLERR))) {
			ssize_t n = read(err_fd, buf, sizeof(buf));
			if (n > 0)
				g_string_append_len(err, buf, n);
			else if (n == 0 || (n < 0 && errno != EAGAIN && errno != EINTR)) {
				close(err_fd);
				err_fd = -1;
				open_count--;
			}
		}
	}
	if (out_fd >= 0)
		close(out_fd);
	if (err_fd >= 0)
		close(err_fd);
	int status = 0;
	while (waitpid(pid, &status, 0) < 0 && errno == EINTR)
		;
	if (wait_status)
		*wait_status = status;
	if (standard_output)
		out_str = g_string_free_and_steal(out);
	else
		g_string_free(out, TRUE);
	if (standard_error)
		err_str = g_string_free_and_steal(err);
	else
		g_string_free(err, TRUE);
	if (standard_output)
		*standard_output = out_str;
	if (standard_error)
		*standard_error = err_str;
	return TRUE;
}

gboolean g_spawn_command_line_sync(const gchar *command_line, gchar **standard_output,
				   gchar **standard_error, gint *wait_status, GError **error)
{
	gint argc = 0;
	gchar **argv = NULL;
	if (!g_shell_parse_argv(command_line, &argc, &argv, error))
		return FALSE;
	gboolean ok = g_spawn_sync(NULL, argv, NULL, G_SPAWN_SEARCH_PATH, NULL, NULL,
				   standard_output, standard_error, wait_status, error);
	g_strfreev(argv);
	return ok;
}

gboolean g_spawn_command_line_async(const gchar *command_line, GError **error)
{
	gint argc = 0;
	gchar **argv = NULL;
	if (!g_shell_parse_argv(command_line, &argc, &argv, error))
		return FALSE;
	gboolean ok = g_spawn_async(NULL, argv, NULL, G_SPAWN_SEARCH_PATH, NULL, NULL, NULL,
				    error);
	g_strfreev(argv);
	return ok;
}

gboolean g_spawn_check_wait_status(gint wait_status, GError **error)
{
	if (WIFEXITED(wait_status) && WEXITSTATUS(wait_status) == 0)
		return TRUE;
	if (WIFEXITED(wait_status)) {
		if (error && !*error)
			g_set_error(error, G_SPAWN_EXIT_ERROR, WEXITSTATUS(wait_status),
				    "Child process exited with code %d", WEXITSTATUS(wait_status));
	} else if (WIFSIGNALED(wait_status)) {
		if (error && !*error)
			g_set_error(error, G_SPAWN_EXIT_ERROR, 128 + WTERMSIG(wait_status),
				    "Child process killed by signal %d (%s)", WTERMSIG(wait_status),
				    g_strsignal(WTERMSIG(wait_status)));
	} else if (error && !*error) {
		g_set_error_literal(error, G_SPAWN_EXIT_ERROR, 1, "Child process failed");
	}
	return FALSE;
}

gboolean g_spawn_check_exit_status(gint wait_status, GError **error)
{
	return g_spawn_check_wait_status(wait_status, error);
}

void g_spawn_close_pid(gint pid)
{
	(void)pid;
}

/* ------------------------------------------------------------------ */
/* GDateTime                                                           */
/* ------------------------------------------------------------------ */

struct _GDateTime {
	gint ref_count;
	gint64 usec; /* microseconds since Unix epoch, UTC */
	gint offset; /* seconds east of UTC for display */
	gboolean dst;
	gchar tz_abbr[8];
};

static gint64 dtk_days_from_civil(gint64 y, gint m, gint d)
{
	y -= m <= 2;
	gint64 era = (y >= 0 ? y : y - 399) / 400;
	gint64 yoe = y - era * 400;
	gint64 doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
	gint64 doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
	return era * 146097 + doe - 719468;
}

static void dtk_civil_from_days(gint64 z, gint *year, gint *month, gint *day)
{
	z += 719468;
	gint64 era = (z >= 0 ? z : z - 146096) / 146097;
	guint64 doe = (guint64)(z - era * 146097);
	guint64 yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
	gint64 y = (gint64)yoe + era * 400;
	guint64 doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
	guint64 mp = (5 * doy + 2) / 153;
	guint64 d = doy - (153 * mp + 2) / 5 + 1;
	guint64 m = mp + (mp < 10 ? 3 : -9);
	y += m <= 2;
	if (year) *year = (gint)y;
	if (month) *month = (gint)m;
	if (day) *day = (gint)d;
}

static GDateTime *dtk_datetime_alloc(gint64 usec, gint offset, gboolean dst,
				     const gchar *abbr)
{
	GDateTime *dt = g_new0(GDateTime, 1);
	dt->ref_count = 1;
	dt->usec = usec;
	dt->offset = offset;
	dt->dst = dst;
	if (abbr)
		g_strlcpy(dt->tz_abbr, abbr, sizeof(dt->tz_abbr));
	return dt;
}

static void dtk_datetime_set_local_tz(GDateTime *dt)
{
	time_t t = (time_t)(dt->usec / 1000000);
	struct tm tm;
	localtime_r(&t, &tm);
	dt->offset = (gint)tm.tm_gmtoff;
	dt->dst = tm.tm_isdst > 0;
	g_strlcpy(dt->tz_abbr, tm.tm_zone ? tm.tm_zone : "", sizeof(dt->tz_abbr));
}

GDateTime *g_date_time_ref(GDateTime *datetime)
{
	if (datetime)
		__atomic_add_fetch(&datetime->ref_count, 1, __ATOMIC_RELAXED);
	return datetime;
}

void g_date_time_unref(GDateTime *datetime)
{
	if (!datetime)
		return;
	if (__atomic_sub_fetch(&datetime->ref_count, 1, __ATOMIC_ACQ_REL) == 0)
		g_free(datetime);
}

static GDateTime *dtk_datetime_from_unix_usec(gint64 usec, gboolean local)
{
	GDateTime *dt = dtk_datetime_alloc(usec, 0, FALSE, "UTC");
	if (local)
		dtk_datetime_set_local_tz(dt);
	return dt;
}

GDateTime *g_date_time_new_from_unix_utc_usec(gint64 usecs)
{
	return dtk_datetime_from_unix_usec(usecs, FALSE);
}

GDateTime *g_date_time_new_from_unix_local_usec(gint64 usecs)
{
	return dtk_datetime_from_unix_usec(usecs, TRUE);
}

GDateTime *g_date_time_new_from_unix_utc(gint64 t)
{
	return g_date_time_new_from_unix_utc_usec(t * 1000000);
}

GDateTime *g_date_time_new_from_unix_local(gint64 t)
{
	return g_date_time_new_from_unix_local_usec(t * 1000000);
}

GDateTime *g_date_time_new_now_utc(void)
{
	return g_date_time_new_from_unix_utc_usec(g_get_real_time());
}

GDateTime *g_date_time_new_now_local(void)
{
	return g_date_time_new_from_unix_local_usec(g_get_real_time());
}

static gboolean dtk_valid_date(gint year, gint month, gint day, gint hour, gint minute,
			       gdouble seconds)
{
	if (year < 1 || year > 9999 || month < 1 || month > 12 || day < 1 || day > 31 ||
	    hour < 0 || hour > 23 || minute < 0 || minute > 59 || seconds < 0 ||
	    seconds >= 60)
		return FALSE;
	static const gint mdays[] = { 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31 };
	gint max = mdays[month - 1];
	if (month == 2 && ((year % 4 == 0 && year % 100 != 0) || year % 400 == 0))
		max = 29;
	return day <= max;
}

GDateTime *g_date_time_new_utc(gint year, gint month, gint day, gint hour, gint minute,
			       gdouble seconds)
{
	if (!dtk_valid_date(year, month, day, hour, minute, seconds))
		return NULL;
	gint64 days = dtk_days_from_civil(year, month, day);
	gint64 sec = (gint64)hour * 3600 + (gint64)minute * 60;
	gint64 whole = (gint64)seconds;
	gint64 frac = (gint64)((seconds - (gdouble)whole) * 1000000.0 + 0.5);
	gint64 usec = days * 86400000000LL + (sec + whole) * 1000000LL + frac;
	return dtk_datetime_alloc(usec, 0, FALSE, "UTC");
}

GDateTime *g_date_time_new_local(gint year, gint month, gint day, gint hour, gint minute,
				 gdouble seconds)
{
	if (!dtk_valid_date(year, month, day, hour, minute, seconds))
		return NULL;
	struct tm tm;
	memset(&tm, 0, sizeof(tm));
	tm.tm_year = year - 1900;
	tm.tm_mon = month - 1;
	tm.tm_mday = day;
	tm.tm_hour = hour;
	tm.tm_min = minute;
	tm.tm_sec = (int)seconds;
	tm.tm_isdst = -1;
	time_t t = mktime(&tm);
	if (t == (time_t)-1 && !(year == 1969 && month == 12 && day == 31))
		return NULL;
	gint64 usec = (gint64)t * 1000000 + (gint64)((seconds - (gint)seconds) * 1000000);
	GDateTime *dt = dtk_datetime_alloc(usec, 0, FALSE, NULL);
	dtk_datetime_set_local_tz(dt);
	return dt;
}

static gint dtk_parse_int_n(const gchar *s, gint n, gboolean *ok)
{
	gint v = 0;
	for (gint i = 0; i < n; i++) {
		if (!g_ascii_isdigit(s[i])) {
			*ok = FALSE;
			return 0;
		}
		v = v * 10 + (s[i] - '0');
	}
	return v;
}

GDateTime *g_date_time_new_from_iso8601(const gchar *text, GTimeZone *default_tz)
{
	(void)default_tz;
	if (!text)
		return NULL;
	gboolean ok = TRUE;
	gsize len = strlen(text);
	if (len < 10)
		return NULL;
	gint year = dtk_parse_int_n(text, 4, &ok);
	if (!ok || text[4] != '-')
		return NULL;
	gint month = dtk_parse_int_n(text + 5, 2, &ok);
	if (!ok || text[7] != '-')
		return NULL;
	gint day = dtk_parse_int_n(text + 8, 2, &ok);
	if (!ok)
		return NULL;
	gint hour = 0, minute = 0, second = 0, usec = 0;
	gint offset = 0;
	const gchar *p = text + 10;
	if (*p == 'T' || *p == 't' || *p == ' ') {
		p++;
		if (strlen(p) < 5 || !g_ascii_isdigit(p[0]) || !g_ascii_isdigit(p[1]) ||
		    p[2] != ':' || !g_ascii_isdigit(p[3]) || !g_ascii_isdigit(p[4]))
			return NULL;
		hour = dtk_parse_int_n(p, 2, &ok);
		minute = dtk_parse_int_n(p + 3, 2, &ok);
		p += 5;
		if (*p == ':') {
			p++;
			if (!g_ascii_isdigit(p[0]) || !g_ascii_isdigit(p[1]))
				return NULL;
			second = dtk_parse_int_n(p, 2, &ok);
			p += 2;
			if (*p == '.' || *p == ',') {
				p++;
				gint scale = 100000;
				gint u = 0;
				while (g_ascii_isdigit(*p)) {
					if (scale > 0) {
						u += (*p - '0') * scale;
						scale /= 10;
					}
					p++;
				}
				usec = u;
			}
		}
	} else if (*p == '\0') {
		/* date only, midnight UTC */
	} else if (*p == 'Z' || *p == 'z') {
		/* date-only followed by zone is invalid */
		return NULL;
	} else {
		return NULL;
	}
	if (*p == 'Z' || *p == 'z') {
		offset = 0;
		p++;
	} else if (*p == '+' || *p == '-') {
		gint sign = *p == '-' ? -1 : 1;
		p++;
		if (!g_ascii_isdigit(p[0]) || !g_ascii_isdigit(p[1]))
			return NULL;
		gint oh = dtk_parse_int_n(p, 2, &ok);
		p += 2;
		if (*p == ':')
			p++;
		gint om = 0;
		if (g_ascii_isdigit(p[0]) && g_ascii_isdigit(p[1])) {
			om = dtk_parse_int_n(p, 2, &ok);
			p += 2;
		}
		offset = sign * (oh * 3600 + om * 60);
	}
	if (*p != '\0')
		return NULL;
	if (!dtk_valid_date(year, month, day, hour, minute, second))
		return NULL;
	gint64 days = dtk_days_from_civil(year, month, day);
	gint64 secs = days * 86400 + hour * 3600 + minute * 60 + second - offset;
	GDateTime *dt = dtk_datetime_alloc(secs * 1000000 + usec, offset, FALSE, NULL);
	if (offset == 0)
		g_strlcpy(dt->tz_abbr, "UTC", sizeof(dt->tz_abbr));
	return dt;
}

GDateTime *g_date_time_add(GDateTime *datetime, GTimeSpan timespan)
{
	if (!datetime)
		return NULL;
	GDateTime *dt = dtk_datetime_alloc(datetime->usec + timespan, datetime->offset,
					   datetime->dst, datetime->tz_abbr);
	return dt;
}

GDateTime *g_date_time_add_seconds(GDateTime *datetime, gdouble seconds)
{
	return g_date_time_add(datetime, (GTimeSpan)(seconds * 1000000.0 + (seconds >= 0 ? 0.5 : -0.5)));
}

GDateTime *g_date_time_add_weeks(GDateTime *datetime, gint weeks)
{
	return datetime ? g_date_time_add(datetime, (GTimeSpan)weeks * 7 * G_TIME_SPAN_DAY) : NULL;
}

GDateTime *g_date_time_add_days(GDateTime *datetime, gint days)
{
	return datetime ? g_date_time_add(datetime, (GTimeSpan)days * G_TIME_SPAN_DAY) : NULL;
}

GDateTime *g_date_time_add_hours(GDateTime *datetime, gint hours)
{
	return datetime ? g_date_time_add(datetime, (GTimeSpan)hours * G_TIME_SPAN_HOUR) : NULL;
}

GDateTime *g_date_time_add_minutes(GDateTime *datetime, gint minutes)
{
	return datetime ? g_date_time_add(datetime, (GTimeSpan)minutes * G_TIME_SPAN_MINUTE) : NULL;
}

GDateTime *g_date_time_add_months(GDateTime *datetime, gint months)
{
	if (!datetime)
		return NULL;
	gint64 wall = datetime->usec + (gint64)datetime->offset * 1000000;
	gint64 days = wall / 86400000000LL;
	gint64 rem = wall % 86400000000LL;
	if (rem < 0) {
		rem += 86400000000LL;
		days--;
	}
	gint y, m, d;
	dtk_civil_from_days(days, &y, &m, &d);
	gint total = (y * 12 + (m - 1)) + months;
	y = total / 12;
	m = total % 12;
	if (m < 0) {
		m += 12;
		y--;
	}
	m++;
	static const gint mdays[] = { 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31 };
	gint max = mdays[m - 1];
	if (m == 2 && ((y % 4 == 0 && y % 100 != 0) || y % 400 == 0))
		max = 29;
	if (d > max)
		d = max;
	gint64 new_days = dtk_days_from_civil(y, m, d);
	gint64 new_usec = new_days * 86400000000LL + rem - (gint64)datetime->offset * 1000000;
	return dtk_datetime_alloc(new_usec, datetime->offset, datetime->dst, datetime->tz_abbr);
}

GDateTime *g_date_time_add_years(GDateTime *datetime, gint years)
{
	return g_date_time_add_months(datetime, years * 12);
}

GDateTime *g_date_time_add_full(GDateTime *datetime, gint years, gint months,
				gint days, gint hours, gint minutes, gdouble seconds)
{
	if (!datetime)
		return NULL;
	GDateTime *dt = g_date_time_add_years(datetime, years);
	if (!dt)
		return NULL;
	GDateTime *next = g_date_time_add_months(dt, months);
	g_date_time_unref(dt);
	if (!next)
		return NULL;
	dt = next;
	next = g_date_time_add_days(dt, days);
	g_date_time_unref(dt);
	if (!next)
		return NULL;
	dt = next;
	next = g_date_time_add_hours(dt, hours);
	g_date_time_unref(dt);
	if (!next)
		return NULL;
	dt = next;
	next = g_date_time_add_minutes(dt, minutes);
	g_date_time_unref(dt);
	if (!next)
		return NULL;
	dt = next;
	next = g_date_time_add_seconds(dt, seconds);
	g_date_time_unref(dt);
	return next;
}

static struct tm dtk_datetime_tm(GDateTime *datetime)
{
	struct tm tm;
	memset(&tm, 0, sizeof(tm));
	gint64 local = datetime->usec + (gint64)datetime->offset * 1000000;
	gint64 sec = local / 1000000;
	gint64 us = local % 1000000;
	if (us < 0) {
		us += 1000000;
		sec--;
	}
	time_t t = (time_t)sec;
	gmtime_r(&t, &tm);
	tm.tm_gmtoff = datetime->offset;
	tm.tm_zone = datetime->tz_abbr;
	tm.tm_isdst = datetime->dst;
	return tm;
}

gint g_date_time_get_year(GDateTime *datetime)
{
	if (!datetime) return 0;
	return dtk_datetime_tm(datetime).tm_year + 1900;
}

gint g_date_time_get_month(GDateTime *datetime)
{
	if (!datetime) return 0;
	return dtk_datetime_tm(datetime).tm_mon + 1;
}

gint g_date_time_get_day_of_month(GDateTime *datetime)
{
	if (!datetime) return 0;
	return dtk_datetime_tm(datetime).tm_mday;
}

gint g_date_time_get_hour(GDateTime *datetime)
{
	if (!datetime) return 0;
	return dtk_datetime_tm(datetime).tm_hour;
}

gint g_date_time_get_minute(GDateTime *datetime)
{
	if (!datetime) return 0;
	return dtk_datetime_tm(datetime).tm_min;
}

gint g_date_time_get_second(GDateTime *datetime)
{
	if (!datetime) return 0;
	return dtk_datetime_tm(datetime).tm_sec;
}

gint g_date_time_get_microsecond(GDateTime *datetime)
{
	if (!datetime) return 0;
	gint64 us = datetime->usec % 1000000;
	if (us < 0)
		us += 1000000;
	return (gint)us;
}

gdouble g_date_time_get_seconds(GDateTime *datetime)
{
	if (!datetime) return 0;
	struct tm tm = dtk_datetime_tm(datetime);
	return tm.tm_sec + g_date_time_get_microsecond(datetime) / 1000000.0;
}

gint g_date_time_get_day_of_week(GDateTime *datetime)
{
	if (!datetime) return 0;
	struct tm tm = dtk_datetime_tm(datetime);
	return ((tm.tm_wday + 6) % 7) + 1;
}

gint g_date_time_get_day_of_year(GDateTime *datetime)
{
	if (!datetime) return 0;
	return dtk_datetime_tm(datetime).tm_yday + 1;
}

gint g_date_time_get_week_of_year(GDateTime *datetime)
{
	if (!datetime) return 0;
	struct tm tm = dtk_datetime_tm(datetime);
	char buf[8];
	if (strftime(buf, sizeof(buf), "%V", &tm) == 0)
		return 0;
	return atoi(buf);
}

gint g_date_time_get_week_numbering_year(GDateTime *datetime)
{
	if (!datetime) return 0;
	struct tm tm = dtk_datetime_tm(datetime);
	char buf[16];
	if (strftime(buf, sizeof(buf), "%G", &tm) == 0)
		return 0;
	return atoi(buf);
}

void g_date_time_get_ymd(GDateTime *datetime, gint *year, gint *month, gint *day)
{
	struct tm tm = datetime ? dtk_datetime_tm(datetime) : (struct tm){ 0 };
	if (year) *year = tm.tm_year + 1900;
	if (month) *month = tm.tm_mon + 1;
	if (day) *day = tm.tm_mday;
}

gint64 g_date_time_to_unix(GDateTime *datetime)
{
	if (!datetime) return 0;
	gint64 sec = datetime->usec / 1000000;
	if (datetime->usec % 1000000 < 0)
		sec--;
	return sec;
}

gint64 g_date_time_to_unix_usec(GDateTime *datetime)
{
	return datetime ? datetime->usec : 0;
}

GTimeSpan g_date_time_get_utc_offset(GDateTime *datetime)
{
	return datetime ? (GTimeSpan)datetime->offset * G_TIME_SPAN_SECOND : 0;
}

const gchar *g_date_time_get_timezone_abbreviation(GDateTime *datetime)
{
	if (!datetime)
		return NULL;
	if (datetime->offset == 0 && (!datetime->tz_abbr[0] ||
				      strcmp(datetime->tz_abbr, "UTC") == 0))
		return "UTC";
	return datetime->tz_abbr;
}

gboolean g_date_time_is_daylight_savings(GDateTime *datetime)
{
	return datetime ? datetime->dst : FALSE;
}

GDateTime *g_date_time_to_utc(GDateTime *datetime)
{
	if (!datetime)
		return NULL;
	return dtk_datetime_alloc(datetime->usec, 0, FALSE, "UTC");
}

GDateTime *g_date_time_to_local(GDateTime *datetime)
{
	if (!datetime)
		return NULL;
	GDateTime *dt = dtk_datetime_alloc(datetime->usec, 0, FALSE, "");
	dtk_datetime_set_local_tz(dt);
	return dt;
}

gint g_date_time_compare(gconstpointer dt1, gconstpointer dt2)
{
	const GDateTime *a = dt1, *b = dt2;
	if (a->usec < b->usec) return -1;
	if (a->usec > b->usec) return 1;
	return 0;
}

GTimeSpan g_date_time_difference(GDateTime *end, GDateTime *begin)
{
	if (!end || !begin)
		return 0;
	return end->usec - begin->usec;
}

guint g_date_time_hash(gconstpointer datetime)
{
	const GDateTime *dt = datetime;
	guint64 v = (guint64)dt->usec;
	return (guint)(v ^ (v >> 32));
}

gboolean g_date_time_equal(gconstpointer dt1, gconstpointer dt2)
{
	const GDateTime *a = dt1, *b = dt2;
	return a->usec == b->usec;
}

gchar *g_date_time_format(GDateTime *datetime, const gchar *format)
{
	if (!datetime || !format)
		return NULL;
	struct tm tm = dtk_datetime_tm(datetime);
	GString *out = g_string_new(NULL);
	const gchar *p = format;
	char buf[256];
	while (*p) {
		if (*p != '%') {
			g_string_append_c(out, *p++);
			continue;
		}
		if (p[1] == '%') {
			g_string_append_c(out, '%');
			p += 2;
			continue;
		}
		if (p[1] == 'f') {
			g_string_append_printf(out, "%06d",
					       g_date_time_get_microsecond(datetime));
			p += 2;
			continue;
		}
		if (p[1] == 'N') {
			g_string_append_printf(out, "%09d",
					       g_date_time_get_microsecond(datetime) * 1000);
			p += 2;
			continue;
		}
		if (p[1] == ':') {
			/* %:z = +hh:mm, %::z = +hh:mm:ss */
			gint off = datetime->offset;
			gchar sign = off < 0 ? '-' : '+';
			if (off < 0) off = -off;
			if (p[2] == 'z') {
				g_string_append_printf(out, "%c%02d:%02d", sign, off / 3600,
						       (off % 3600) / 60);
				p += 3;
				continue;
			}
			if (p[2] == ':' && p[3] == 'z') {
				g_string_append_printf(out, "%c%02d:%02d:%02d", sign,
						       off / 3600, (off % 3600) / 60, off % 60);
				p += 5;
				continue;
			}
		}
		/* Copy one conversion spec with flags/width/modifier. */
		const gchar *start = p;
		p++;
		while (*p && strchr("-_0^#EO+", *p))
			p++;
		while (*p && g_ascii_isdigit(*p))
			p++;
		if (*p)
			p++;
		gsize n = (gsize)(p - start);
		if (n >= sizeof(buf))
			n = sizeof(buf) - 1;
		memcpy(buf, start, n);
		buf[n] = '\0';
		char converted[256];
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wformat-nonliteral"
		size_t len = strftime(converted, sizeof(converted), buf, &tm);
#pragma GCC diagnostic pop
		if (len > 0)
			g_string_append_len(out, converted, len);
	}
	return g_string_free_and_steal(out);
}

gchar *g_date_time_format_iso8601(GDateTime *datetime)
{
	if (!datetime)
		return NULL;
	GString *out = g_string_new(NULL);
	gint64 local = datetime->usec + (gint64)datetime->offset * 1000000;
	gint64 sec = local / 1000000;
	gint64 us = local % 1000000;
	if (us < 0) {
		us += 1000000;
		sec--;
	}
	time_t t = (time_t)sec;
	struct tm tm;
	gmtime_r(&t, &tm);
	g_string_append_printf(out, "%04d-%02d-%02dT%02d:%02d:%02d",
			       tm.tm_year + 1900, tm.tm_mon + 1, tm.tm_mday, tm.tm_hour,
			       tm.tm_min, tm.tm_sec);
	if (us != 0)
		g_string_append_printf(out, ".%06lld", (long long)us);
	if (datetime->offset == 0) {
		g_string_append_c(out, 'Z');
	} else {
		gint off = datetime->offset;
		gchar sign = off < 0 ? '-' : '+';
		if (off < 0) off = -off;
		g_string_append_printf(out, "%c%02d:%02d", sign, off / 3600,
				       (off % 3600) / 60);
	}
	return g_string_free_and_steal(out);
}

gboolean g_strv_contains(const gchar *const *strv, const gchar *str)
{
	if (!strv || !str)
		return FALSE;
	for (const gchar *const *p = strv; *p; p++)
		if (g_strcmp0(*p, str) == 0)
			return TRUE;
	return FALSE;
}

gboolean g_strv_equal(const gchar *const *strv1, const gchar *const *strv2)
{
	if (strv1 == strv2)
		return TRUE;
	if (!strv1 || !strv2)
		return FALSE;
	for (guint i = 0; ; i++) {
		if (!strv1[i] && !strv2[i])
			return TRUE;
		if (!strv1[i] || !strv2[i])
			return FALSE;
		if (g_strcmp0(strv1[i], strv2[i]) != 0)
			return FALSE;
	}
}


/* ------------------------------------------------------------------ */
/* Filename / URI conversion                                           */
/* ------------------------------------------------------------------ */

static gchar *dtk_uri_encode_path(const gchar *path)
{
	GString *out = g_string_new("file://");
	for (const guchar *p = (const guchar *)path; *p; p++) {
		if (g_ascii_isalnum((gchar)*p) || *p == '-' || *p == '.' || *p == '_' ||
		    *p == '~' || *p == '/') {
			g_string_append_c(out, (gchar)*p);
		} else {
			g_string_append_printf(out, "%%%02X", (guint)*p);
		}
	}
	return g_string_free_and_steal(out);
}

gchar *g_filename_to_uri(const gchar *filename, const gchar *hostname, GError **error)
{
	if (!filename) {
		if (error && !*error)
			g_set_error_literal(error, G_FILE_ERROR, G_FILE_ERROR_INVAL,
					    "Filename must not be NULL");
		return NULL;
	}
	if (hostname && *hostname && strcmp(hostname, "localhost") != 0) {
		if (error && !*error)
			g_set_error_literal(error, G_FILE_ERROR, G_FILE_ERROR_INVAL,
					    "Non-local hostnames are not supported");
		return NULL;
	}
	if (filename[0] != '/') {
		/* Convert relative filename to absolute like upstream. */
		gchar *cwd = g_get_current_dir();
		gchar *abs = g_build_filename(cwd, filename, NULL);
		g_free(cwd);
		gchar *uri = dtk_uri_encode_path(abs);
		g_free(abs);
		return uri;
	}
	return dtk_uri_encode_path(filename);
}

static gint dtk_hexval(gchar c)
{
	if (c >= '0' && c <= '9') return c - '0';
	if (c >= 'a' && c <= 'f') return c - 'a' + 10;
	if (c >= 'A' && c <= 'F') return c - 'A' + 10;
	return -1;
}

gchar *g_filename_from_uri(const gchar *uri, gchar **hostname, GError **error)
{
	if (hostname)
		*hostname = NULL;
	if (!uri || g_ascii_strncasecmp(uri, "file://", 7) != 0) {
		if (error && !*error)
			g_set_error_literal(error, G_FILE_ERROR, G_FILE_ERROR_INVAL,
					    "URI is not a file URI");
		return NULL;
	}
	const gchar *p = uri + 7;
	const gchar *path = p;
	if (*p != '/') {
		const gchar *slash = strchr(p, '/');
		if (!slash) {
			if (error && !*error)
				g_set_error_literal(error, G_FILE_ERROR, G_FILE_ERROR_INVAL,
						    "Invalid file URI");
			return NULL;
		}
		gsize hlen = (gsize)(slash - p);
		if (hlen != 0 && !(hlen == 9 && g_ascii_strncasecmp(p, "localhost", 9) == 0)) {
			if (error && !*error)
				g_set_error_literal(error, G_FILE_ERROR, G_FILE_ERROR_INVAL,
						    "Remote file URIs are not supported");
			return NULL;
		}
		if (hostname && hlen == 9)
			*hostname = g_strdup("localhost");
		path = slash;
	}
	GString *out = g_string_new(NULL);
	for (const gchar *q = path; *q; q++) {
		if (*q == '%') {
			gint a = dtk_hexval(q[1]);
			gint b = q[1] ? dtk_hexval(q[2]) : -1;
			if (a < 0 || b < 0) {
				if (error && !*error)
					g_set_error_literal(error, G_FILE_ERROR,
							    G_FILE_ERROR_INVAL,
							    "Invalid percent escape in URI");
				g_string_free(out, TRUE);
				g_free(hostname ? *hostname : NULL);
				if (hostname) *hostname = NULL;
				return NULL;
			}
			g_string_append_c(out, (gchar)((a << 4) | b));
			q += 2;
		} else {
			g_string_append_c(out, *q);
		}
	}
	return g_string_free_and_steal(out);
}

gchar *g_filename_display_name(const gchar *filename)
{
	return g_strdup(filename ? filename : "(null)");
}

gchar *g_filename_to_utf8(const gchar *opsysstring, gssize len, gsize *bytes_read,
			  gsize *bytes_written, GError **error)
{
	(void)error;
	if (!opsysstring)
		return NULL;
	if (len < 0)
		len = (gssize)strlen(opsysstring);
	if (bytes_read) *bytes_read = (gsize)len;
	if (bytes_written) *bytes_written = (gsize)len;
	return g_strndup(opsysstring, (gsize)len);
}

gchar *g_filename_from_utf8(const gchar *utf8string, gssize len, gsize *bytes_read,
			    gsize *bytes_written, GError **error)
{
	return g_filename_to_utf8(utf8string, len, bytes_read, bytes_written, error);
}
