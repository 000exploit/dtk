/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK GIO local file backend: GFile, GFileInfo, GFileEnumerator.
 * POSIX paths only; URIs use the file:// scheme.
 */
#include "gio-private.h"

#include <dirent.h>
#include <fcntl.h>
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

/* ------------------------------------------------------------------ */
/* Path / URI helpers                                                  */
/* ------------------------------------------------------------------ */

static gchar *dtk_canonicalize_path(const gchar *path)
{
	if (!path)
		return NULL;
	gchar *abs;
	if (path[0] == '/') {
		abs = g_strdup(path);
	} else {
		gchar *cwd = g_get_current_dir();
		abs = g_strconcat(cwd, "/", path, NULL);
		g_free(cwd);
	}
	gchar **parts = g_strsplit(abs, "/", -1);
	g_free(abs);
	guint nparts = g_strv_length(parts);
	gchar **stack = g_new0(gchar *, nparts + 1);
	guint depth = 0;
	for (guint i = 0; i < nparts; i++) {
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

static gboolean dtk_uri_unreserved(guchar c)
{
	return g_ascii_isalnum((gchar)c) || c == '-' || c == '.' || c == '_' || c == '~' ||
	       c == '/';
}

static gchar *dtk_uri_encode_path(const gchar *path)
{
	GString *out = g_string_new("file://");
	for (const guchar *p = (const guchar *)path; *p; p++) {
		if (dtk_uri_unreserved(*p)) {
			g_string_append_c(out, (gchar)*p);
		} else {
			g_string_append_printf(out, "%%%02X", (guint)*p);
		}
	}
	return g_string_free_and_steal(out);
}

static gchar *dtk_uri_decode(const gchar *s)
{
	if (!s)
		return NULL;
	GString *out = g_string_new(NULL);
	for (const gchar *p = s; *p; p++) {
		if (*p == '%' && p[1] && p[2] &&
		    g_ascii_xdigit_value(p[1]) >= 0 && g_ascii_xdigit_value(p[2]) >= 0) {
			guchar c = (guchar)((g_ascii_xdigit_value(p[1]) << 4) |
					    g_ascii_xdigit_value(p[2]));
			g_string_append_c(out, (gchar)c);
			p += 2;
		} else {
			g_string_append_c(out, *p);
		}
	}
	return g_string_free_and_steal(out);
}

/* ------------------------------------------------------------------ */
/* GFile                                                               */
/* ------------------------------------------------------------------ */

G_DEFINE_TYPE(GFile, g_file, G_TYPE_OBJECT)

static void g_file_init(GFile *self)
{
	self->path = NULL;
}

static void g_file_finalize(GObject *object)
{
	GFile *self = (GFile *)object;
	g_free(self->path);
	G_OBJECT_CLASS(g_file_parent_class)->finalize(object);
}

static void g_file_class_init(GFileClass *klass)
{
	G_OBJECT_CLASS(klass)->finalize = g_file_finalize;
}

GFile *g_file_new_for_path(const char *path)
{
	if (!path)
		return NULL;
	gchar *canon = dtk_canonicalize_path(path);
	GFile *file = g_object_new(G_TYPE_FILE, NULL);
	file->path = canon;
	return file;
}

GFile *g_file_new_for_uri(const char *uri)
{
	if (!uri)
		return NULL;
	if (g_ascii_strncasecmp(uri, "file://", 7) != 0) {
		g_warning("g_file_new_for_uri: unsupported URI scheme in '%s'", uri);
		return NULL;
	}
	const gchar *rest = uri + 7;
	const gchar *path_part = rest;
	if (*rest != '/') {
		const gchar *slash = strchr(rest, '/');
		if (!slash)
			return NULL;
		gsize host_len = (gsize)(slash - rest);
		if (host_len != 0 && !(host_len == 9 && g_ascii_strncasecmp(rest, "localhost", 9) == 0)) {
			g_warning("g_file_new_for_uri: remote file URI host not supported");
			return NULL;
		}
		path_part = slash;
	}
	gchar *decoded = dtk_uri_decode(path_part);
	if (!decoded)
		return NULL;
	GFile *file = g_file_new_for_path(decoded);
	g_free(decoded);
	return file;
}

GFile *g_file_new_for_commandline_arg(const char *arg)
{
	if (!arg)
		return NULL;
	if (g_str_has_prefix(arg, "file://"))
		return g_file_new_for_uri(arg);
	return g_file_new_for_path(arg);
}

GFile *g_file_dup(GFile *file)
{
	if (!file)
		return NULL;
	return g_file_new_for_path(file->path);
}

guint g_file_hash(gconstpointer file)
{
	const GFile *f = file;
	return f && f->path ? g_str_hash(f->path) : 0;
}

gboolean g_file_equal(GFile *file1, GFile *file2)
{
	if (file1 == file2)
		return TRUE;
	if (!file1 || !file2)
		return FALSE;
	return g_strcmp0(file1->path, file2->path) == 0;
}

char *g_file_get_basename(GFile *file)
{
	if (!file)
		return NULL;
	return g_path_get_basename(file->path);
}

char *g_file_get_path(GFile *file)
{
	return file ? g_strdup(file->path) : NULL;
}

const char *g_file_peek_path(GFile *file)
{
	return file ? file->path : NULL;
}

char *g_file_get_uri(GFile *file)
{
	return file && file->path ? dtk_uri_encode_path(file->path) : NULL;
}

char *g_file_get_uri_scheme(GFile *file)
{
	return file ? g_strdup("file") : NULL;
}

gboolean g_file_has_uri_scheme(GFile *file, const char *uri_scheme)
{
	if (!file || !uri_scheme)
		return FALSE;
	return g_ascii_strcasecmp(uri_scheme, "file") == 0;
}

gboolean g_file_is_native(GFile *file)
{
	return file != NULL;
}

GFile *g_file_get_parent(GFile *file)
{
	if (!file || !file->path || strcmp(file->path, "/") == 0)
		return NULL;
	gchar *dir = g_path_get_dirname(file->path);
	GFile *parent = g_file_new_for_path(dir);
	g_free(dir);
	return parent;
}

GFile *g_file_get_child(GFile *file, const char *name)
{
	if (!file || !file->path || !name)
		return NULL;
	while (*name == '/')
		name++;
	gchar *child;
	if (strcmp(file->path, "/") == 0)
		child = g_strconcat("/", name, NULL);
	else
		child = g_strconcat(file->path, "/", name, NULL);
	GFile *result = g_file_new_for_path(child);
	g_free(child);
	return result;
}

GFile *g_file_get_child_for_display_name(GFile *file, const char *display_name, GError **error)
{
	(void)error;
	return g_file_get_child(file, display_name);
}

GFile *g_file_resolve_relative_path(GFile *file, const char *relative_path)
{
	if (!file || !relative_path)
		return NULL;
	if (relative_path[0] == '/')
		return g_file_new_for_path(relative_path);
	return g_file_get_child(file, relative_path);
}

static gboolean dtk_check_cancelled(GError **error, GCancellable *cancellable)
{
	return g_cancellable_set_error_if_cancelled(cancellable, error);
}

static gint dtk_open_file(GFile *file, gint flags, mode_t mode, GCancellable *cancellable,
			  GError **error, const gchar *verb)
{
	if (!file || !file->path) {
		g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT,
				    "Invalid file");
		return -1;
	}
	if (dtk_check_cancelled(error, cancellable))
		return -1;
	gint fd;
	do {
		fd = open(file->path, flags | O_CLOEXEC, mode);
	} while (fd < 0 && errno == EINTR);
	if (fd < 0) {
		dtk_io_set_error(error, errno, "%s file \"%s\"", verb, file->path);
		return -1;
	}
	return fd;
}

GFileInputStream *g_file_read(GFile *file, GCancellable *cancellable, GError **error)
{
	if (!file) {
		g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT, "Invalid file");
		return NULL;
	}
	gint fd = dtk_open_file(file, O_RDONLY, 0, cancellable, error, "Error opening");
	if (fd < 0)
		return NULL;
	struct stat st;
	if (fstat(fd, &st) == 0 && S_ISDIR(st.st_mode)) {
		close(fd);
		g_set_error(error, G_IO_ERROR, G_IO_ERROR_IS_DIRECTORY,
			    "Error opening file \"%s\": Is a directory", file->path);
		return NULL;
	}
	return dtk_file_input_stream_new(fd);
}

GFileOutputStream *g_file_create(GFile *file, GFileCreateFlags flags, GCancellable *cancellable,
				 GError **error)
{
	mode_t mode = (flags & G_FILE_CREATE_PRIVATE) ? 0600 : 0666;
	gint fd = dtk_open_file(file, O_WRONLY | O_CREAT | O_EXCL, mode, cancellable, error,
				"Error creating");
	if (fd < 0)
		return NULL;
	return dtk_file_output_stream_new(fd);
}

GFileOutputStream *g_file_replace(GFile *file, const char *etag, gboolean make_backup,
				  GFileCreateFlags flags, GCancellable *cancellable,
				  GError **error)
{
	(void)etag;
	(void)make_backup;
	mode_t mode = (flags & G_FILE_CREATE_PRIVATE) ? 0600 : 0666;
	gint fd = dtk_open_file(file, O_WRONLY | O_CREAT | O_TRUNC, mode, cancellable, error,
				"Error replacing");
	if (fd < 0)
		return NULL;
	return dtk_file_output_stream_new(fd);
}

GFileOutputStream *g_file_append_to(GFile *file, GFileCreateFlags flags, GCancellable *cancellable,
				    GError **error)
{
	mode_t mode = (flags & G_FILE_CREATE_PRIVATE) ? 0600 : 0666;
	gint fd = dtk_open_file(file, O_WRONLY | O_CREAT | O_APPEND, mode, cancellable, error,
				"Error opening");
	if (fd < 0)
		return NULL;
	return dtk_file_output_stream_new(fd);
}

gboolean g_file_delete(GFile *file, GCancellable *cancellable, GError **error)
{
	if (!file) {
		g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT, "Invalid file");
		return FALSE;
	}
	if (dtk_check_cancelled(error, cancellable))
		return FALSE;
	struct stat st;
	if (lstat(file->path, &st) != 0) {
		dtk_io_set_error(error, errno, "Error deleting file \"%s\"", file->path);
		return FALSE;
	}
	int rc = S_ISDIR(st.st_mode) ? rmdir(file->path) : unlink(file->path);
	if (rc != 0) {
		dtk_io_set_error(error, errno, "Error deleting file \"%s\"", file->path);
		return FALSE;
	}
	return TRUE;
}

gboolean g_file_make_directory(GFile *file, GCancellable *cancellable, GError **error)
{
	if (!file) {
		g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT, "Invalid file");
		return FALSE;
	}
	if (dtk_check_cancelled(error, cancellable))
		return FALSE;
	if (mkdir(file->path, 0777) != 0) {
		dtk_io_set_error(error, errno, "Error creating directory \"%s\"", file->path);
		return FALSE;
	}
	return TRUE;
}

gboolean g_file_make_directory_with_parents(GFile *file, GCancellable *cancellable,
					    GError **error)
{
	if (!file || !file->path) {
		g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT, "Invalid file");
		return FALSE;
	}
	if (dtk_check_cancelled(error, cancellable))
		return FALSE;
	gchar *path = g_strdup(file->path);
	for (gchar *p = path + 1; *p; p++) {
		if (*p != '/')
			continue;
		*p = '\0';
		if (mkdir(path, 0777) != 0 && errno != EEXIST) {
			dtk_io_set_error(error, errno, "Error creating directory \"%s\"", path);
			g_free(path);
			return FALSE;
		}
		*p = '/';
	}
	if (mkdir(path, 0777) != 0) {
		if (errno == EEXIST) {
			struct stat st;
			if (stat(path, &st) == 0 && S_ISDIR(st.st_mode)) {
				g_free(path);
				return TRUE;
			}
		}
		dtk_io_set_error(error, errno, "Error creating directory \"%s\"", path);
		g_free(path);
		return FALSE;
	}
	g_free(path);
	return TRUE;
}

gboolean g_file_query_exists(GFile *file, GCancellable *cancellable)
{
	if (!file || !file->path || g_cancellable_is_cancelled(cancellable))
		return FALSE;
	struct stat st;
	return stat(file->path, &st) == 0;
}

/* ------------------------------------------------------------------ */
/* GFileInfo                                                           */
/* ------------------------------------------------------------------ */

typedef struct {
	GFileAttributeType type;
	gchar *str;
	gchar **strv;
	guint64 u64;
	gint64 i64;
	gboolean b;
} DTKFileAttr;

typedef struct DTKFileInfoPriv {
	gchar *name;
	gchar *display_name;
	gchar *edit_name;
	gchar *content_type;
	gchar *symlink_target;
	gchar *etag;
	gint64 size;
	GFileType type;
	gboolean is_hidden;
	gboolean is_backup;
	gboolean is_symlink;
	gboolean has_size;
	GHashTable *extra; /* custom attributes: name -> DTKFileAttr* */
} DTKFileInfoPriv;

static void dtk_file_attr_free(gpointer data)
{
	DTKFileAttr *a = data;
	if (!a)
		return;
	g_free(a->str);
	g_strfreev(a->strv);
	g_free(a);
}

G_DEFINE_TYPE(GFileInfo, g_file_info, G_TYPE_OBJECT)

static void g_file_info_init(GFileInfo *self)
{
	DTKFileInfoPriv *priv = g_malloc0(sizeof(DTKFileInfoPriv));
	priv->extra = g_hash_table_new_full(g_str_hash, g_str_equal, g_free,
					     dtk_file_attr_free);
	self->priv = priv;
}

static void g_file_info_finalize(GObject *object)
{
	GFileInfo *self = (GFileInfo *)object;
	DTKFileInfoPriv *priv = self->priv;
	if (priv) {
		g_free(priv->name);
		g_free(priv->display_name);
		g_free(priv->edit_name);
		g_free(priv->content_type);
		g_free(priv->symlink_target);
		g_free(priv->etag);
		if (priv->extra)
			g_hash_table_destroy(priv->extra);
		g_free(priv);
	}
	G_OBJECT_CLASS(g_file_info_parent_class)->finalize(object);
}

static void g_file_info_class_init(GFileInfoClass *klass)
{
	G_OBJECT_CLASS(klass)->finalize = g_file_info_finalize;
}

static GFileType dtk_type_from_mode(mode_t mode)
{
	if (S_ISREG(mode))
		return G_FILE_TYPE_REGULAR;
	if (S_ISDIR(mode))
		return G_FILE_TYPE_DIRECTORY;
	if (S_ISLNK(mode))
		return G_FILE_TYPE_SYMBOLIC_LINK;
	if (S_ISCHR(mode) || S_ISBLK(mode) || S_ISFIFO(mode) || S_ISSOCK(mode))
		return G_FILE_TYPE_SPECIAL;
	return G_FILE_TYPE_UNKNOWN;
}

static const gchar *dtk_info_content_type(GFileType type)
{
	switch (type) {
	case G_FILE_TYPE_DIRECTORY: return "inode/directory";
	case G_FILE_TYPE_REGULAR: return "text/plain";
	case G_FILE_TYPE_SYMBOLIC_LINK: return "inode/symlink";
	default: return "application/octet-stream";
	}
}

GFileInfo *g_file_query_info(GFile *file, const char *attributes, GFileQueryInfoFlags flags,
			     GCancellable *cancellable, GError **error)
{
	(void)attributes;
	if (!file) {
		g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT, "Invalid file");
		return NULL;
	}
	if (dtk_check_cancelled(error, cancellable))
		return NULL;
	struct stat st;
	int rc = (flags & G_FILE_QUERY_INFO_NOFOLLOW_SYMLINKS) ? lstat(file->path, &st) :
								 stat(file->path, &st);
	if (rc != 0) {
		dtk_io_set_error(error, errno, "Error when getting information for file \"%s\"",
				 file->path);
		return NULL;
	}
	struct stat lst;
	gboolean have_lstat = lstat(file->path, &lst) == 0;
	GFileInfo *info = g_object_new(G_TYPE_FILE_INFO, NULL);
	DTKFileInfoPriv *priv = info->priv;
	gchar *base = g_path_get_basename(file->path);
	priv->name = base;
	priv->display_name = g_strdup(base);
	priv->edit_name = g_strdup(base);
	priv->type = dtk_type_from_mode(st.st_mode);
	priv->content_type = g_strdup(dtk_info_content_type(priv->type));
	priv->size = (gint64)st.st_size;
	priv->has_size = TRUE;
	priv->is_hidden = base[0] == '.';
	gsize blen = strlen(base);
	priv->is_backup = blen > 0 && base[blen - 1] == '~';
	priv->is_symlink = have_lstat && S_ISLNK(lst.st_mode);
	if (priv->is_symlink) {
		char linkbuf[4096];
		ssize_t n = readlink(file->path, linkbuf, sizeof(linkbuf) - 1);
		if (n >= 0) {
			linkbuf[n] = '\0';
			priv->symlink_target = g_strdup(linkbuf);
		}
	}
	priv->etag = g_strdup_printf("%" PRId64 ":%" PRId64, (gint64)st.st_ino,
				     (gint64)st.st_size);
	return info;
}

GFileType g_file_query_file_type(GFile *file, GFileQueryInfoFlags flags,
				 GCancellable *cancellable)
{
	GFileInfo *info = g_file_query_info(file, "standard::type", flags, cancellable, NULL);
	if (!info)
		return G_FILE_TYPE_UNKNOWN;
	GFileType type = g_file_info_get_file_type(info);
	g_object_unref(info);
	return type;
}

GFileType g_file_info_get_file_type(GFileInfo *info)
{
	return info && info->priv ? ((DTKFileInfoPriv *)info->priv)->type : G_FILE_TYPE_UNKNOWN;
}

gboolean g_file_info_get_is_hidden(GFileInfo *info)
{
	return info && info->priv && ((DTKFileInfoPriv *)info->priv)->is_hidden;
}

gboolean g_file_info_get_is_backup(GFileInfo *info)
{
	return info && info->priv && ((DTKFileInfoPriv *)info->priv)->is_backup;
}

gboolean g_file_info_get_is_symlink(GFileInfo *info)
{
	return info && info->priv && ((DTKFileInfoPriv *)info->priv)->is_symlink;
}

const char *g_file_info_get_name(GFileInfo *info)
{
	return info && info->priv ? ((DTKFileInfoPriv *)info->priv)->name : NULL;
}

const char *g_file_info_get_display_name(GFileInfo *info)
{
	return info && info->priv ? ((DTKFileInfoPriv *)info->priv)->display_name : NULL;
}

const char *g_file_info_get_edit_name(GFileInfo *info)
{
	return info && info->priv ? ((DTKFileInfoPriv *)info->priv)->edit_name : NULL;
}

const char *g_file_info_get_content_type(GFileInfo *info)
{
	return info && info->priv ? ((DTKFileInfoPriv *)info->priv)->content_type : NULL;
}

goffset g_file_info_get_size(GFileInfo *info)
{
	return info && info->priv ? ((DTKFileInfoPriv *)info->priv)->size : 0;
}

const char *g_file_info_get_symlink_target(GFileInfo *info)
{
	return info && info->priv ? ((DTKFileInfoPriv *)info->priv)->symlink_target : NULL;
}

const char *g_file_info_get_etag(GFileInfo *info)
{
	return info && info->priv ? ((DTKFileInfoPriv *)info->priv)->etag : NULL;
}

gboolean g_file_info_has_attribute(GFileInfo *info, const char *attribute)
{
	if (!info || !attribute)
		return FALSE;
	DTKFileInfoPriv *priv = info->priv;
	if (strcmp(attribute, G_FILE_ATTRIBUTE_STANDARD_TYPE) == 0)
		return TRUE;
	if (strcmp(attribute, G_FILE_ATTRIBUTE_STANDARD_IS_HIDDEN) == 0)
		return TRUE;
	if (strcmp(attribute, G_FILE_ATTRIBUTE_STANDARD_IS_BACKUP) == 0)
		return TRUE;
	if (strcmp(attribute, G_FILE_ATTRIBUTE_STANDARD_IS_SYMLINK) == 0)
		return TRUE;
	if (strcmp(attribute, G_FILE_ATTRIBUTE_STANDARD_NAME) == 0)
		return priv->name != NULL;
	if (strcmp(attribute, G_FILE_ATTRIBUTE_STANDARD_DISPLAY_NAME) == 0)
		return priv->display_name != NULL;
	if (strcmp(attribute, G_FILE_ATTRIBUTE_STANDARD_EDIT_NAME) == 0)
		return priv->edit_name != NULL;
	if (strcmp(attribute, G_FILE_ATTRIBUTE_STANDARD_CONTENT_TYPE) == 0)
		return priv->content_type != NULL;
	if (strcmp(attribute, G_FILE_ATTRIBUTE_STANDARD_SIZE) == 0)
		return priv->has_size;
	if (strcmp(attribute, G_FILE_ATTRIBUTE_STANDARD_SYMLINK_TARGET) == 0)
		return priv->symlink_target != NULL;
	if (strcmp(attribute, G_FILE_ATTRIBUTE_STANDARD_ETAG) == 0)
		return priv->etag != NULL;
	if (priv->extra && g_hash_table_contains(priv->extra, attribute))
		return TRUE;
	return FALSE;
}

GFileAttributeType g_file_info_get_attribute_type(GFileInfo *info, const char *attribute)
{
	if (!info || !attribute || !g_file_info_has_attribute(info, attribute))
		return G_FILE_ATTRIBUTE_TYPE_INVALID;
	if (strcmp(attribute, G_FILE_ATTRIBUTE_STANDARD_TYPE) == 0)
		return G_FILE_ATTRIBUTE_TYPE_UINT32;
	if (strcmp(attribute, G_FILE_ATTRIBUTE_STANDARD_IS_HIDDEN) == 0 ||
	    strcmp(attribute, G_FILE_ATTRIBUTE_STANDARD_IS_BACKUP) == 0 ||
	    strcmp(attribute, G_FILE_ATTRIBUTE_STANDARD_IS_SYMLINK) == 0)
		return G_FILE_ATTRIBUTE_TYPE_BOOLEAN;
	if (strcmp(attribute, G_FILE_ATTRIBUTE_STANDARD_SIZE) == 0)
		return G_FILE_ATTRIBUTE_TYPE_UINT64;
	if (strcmp(attribute, G_FILE_ATTRIBUTE_STANDARD_NAME) == 0)
		return G_FILE_ATTRIBUTE_TYPE_BYTE_STRING;
	DTKFileInfoPriv *priv = info->priv;
	DTKFileAttr *a = priv->extra ? g_hash_table_lookup(priv->extra, attribute) : NULL;
	if (a)
		return a->type;
	return G_FILE_ATTRIBUTE_TYPE_STRING;
}

GFileAttributeStatus g_file_info_get_attribute_status(GFileInfo *info, const char *attribute)
{
	return g_file_info_has_attribute(info, attribute) ? G_FILE_ATTRIBUTE_STATUS_SET :
							    G_FILE_ATTRIBUTE_STATUS_UNSET;
}

const char *g_file_info_get_attribute_string(GFileInfo *info, const char *attribute)
{
	if (!info || !attribute)
		return NULL;
	DTKFileInfoPriv *priv = info->priv;
	if (strcmp(attribute, G_FILE_ATTRIBUTE_STANDARD_NAME) == 0)
		return priv->name;
	if (strcmp(attribute, G_FILE_ATTRIBUTE_STANDARD_DISPLAY_NAME) == 0)
		return priv->display_name;
	if (strcmp(attribute, G_FILE_ATTRIBUTE_STANDARD_EDIT_NAME) == 0)
		return priv->edit_name;
	if (strcmp(attribute, G_FILE_ATTRIBUTE_STANDARD_CONTENT_TYPE) == 0)
		return priv->content_type;
	if (strcmp(attribute, G_FILE_ATTRIBUTE_STANDARD_SYMLINK_TARGET) == 0)
		return priv->symlink_target;
	if (strcmp(attribute, G_FILE_ATTRIBUTE_STANDARD_ETAG) == 0)
		return priv->etag;
	DTKFileAttr *a = priv->extra ? g_hash_table_lookup(priv->extra, attribute) : NULL;
	if (a && (a->type == G_FILE_ATTRIBUTE_TYPE_STRING ||
		  a->type == G_FILE_ATTRIBUTE_TYPE_BYTE_STRING))
		return a->str;
	return NULL;
}

gboolean g_file_info_get_attribute_boolean(GFileInfo *info, const char *attribute)
{
	if (!info || !attribute)
		return FALSE;
	if (strcmp(attribute, G_FILE_ATTRIBUTE_STANDARD_IS_HIDDEN) == 0)
		return g_file_info_get_is_hidden(info);
	if (strcmp(attribute, G_FILE_ATTRIBUTE_STANDARD_IS_BACKUP) == 0)
		return g_file_info_get_is_backup(info);
	if (strcmp(attribute, G_FILE_ATTRIBUTE_STANDARD_IS_SYMLINK) == 0)
		return g_file_info_get_is_symlink(info);
	DTKFileInfoPriv *priv = info->priv;
	DTKFileAttr *a = priv->extra ? g_hash_table_lookup(priv->extra, attribute) : NULL;
	if (a && a->type == G_FILE_ATTRIBUTE_TYPE_BOOLEAN)
		return a->b;
	return FALSE;
}

guint32 g_file_info_get_attribute_uint32(GFileInfo *info, const char *attribute)
{
	if (attribute && strcmp(attribute, G_FILE_ATTRIBUTE_STANDARD_TYPE) == 0)
		return (guint32)g_file_info_get_file_type(info);
	if (!info || !info->priv || !attribute)
		return 0;
	DTKFileInfoPriv *priv = info->priv;
	DTKFileAttr *a = priv->extra ? g_hash_table_lookup(priv->extra, attribute) : NULL;
	if (a && a->type == G_FILE_ATTRIBUTE_TYPE_UINT32)
		return (guint32)a->u64;
	return 0;
}

guint64 g_file_info_get_attribute_uint64(GFileInfo *info, const char *attribute)
{
	if (attribute && strcmp(attribute, G_FILE_ATTRIBUTE_STANDARD_SIZE) == 0) {
		DTKFileInfoPriv *priv = info && info->priv ? info->priv : NULL;
		return priv && priv->has_size ? (guint64)priv->size : 0;
	}
	if (!info || !info->priv || !attribute)
		return 0;
	DTKFileInfoPriv *priv = info->priv;
	DTKFileAttr *a = priv->extra ? g_hash_table_lookup(priv->extra, attribute) : NULL;
	if (a && a->type == G_FILE_ATTRIBUTE_TYPE_UINT64)
		return a->u64;
	return 0;
}

gint32 g_file_info_get_attribute_int32(GFileInfo *info, const char *attribute)
{
	if (!info || !info->priv || !attribute)
		return 0;
	DTKFileInfoPriv *priv = info->priv;
	DTKFileAttr *a = priv->extra ? g_hash_table_lookup(priv->extra, attribute) : NULL;
	if (a && a->type == G_FILE_ATTRIBUTE_TYPE_INT32)
		return (gint32)a->i64;
	if (a && a->type == G_FILE_ATTRIBUTE_TYPE_INT64)
		return (gint32)a->i64;
	return (gint32)g_file_info_get_attribute_uint32(info, attribute);
}

char *g_file_info_get_attribute_as_string(GFileInfo *info, const char *attribute)
{
	if (!info || !attribute || !g_file_info_has_attribute(info, attribute))
		return NULL;
	GFileAttributeType t = g_file_info_get_attribute_type(info, attribute);
	switch (t) {
	case G_FILE_ATTRIBUTE_TYPE_BOOLEAN:
		return g_strdup(g_file_info_get_attribute_boolean(info, attribute) ? "TRUE" : "FALSE");
	case G_FILE_ATTRIBUTE_TYPE_UINT32:
		return g_strdup_printf("%u", g_file_info_get_attribute_uint32(info, attribute));
	case G_FILE_ATTRIBUTE_TYPE_UINT64:
		return g_strdup_printf("%" PRIu64, g_file_info_get_attribute_uint64(info, attribute));
	default: {
		const char *s = g_file_info_get_attribute_string(info, attribute);
		return s ? g_strdup(s) : NULL;
	}
	}
}

char **g_file_info_list_attributes(GFileInfo *info, const char *namespace)
{
	(void)namespace;
	if (!info)
		return NULL;
	static const char *attrs[] = {
		G_FILE_ATTRIBUTE_STANDARD_TYPE, G_FILE_ATTRIBUTE_STANDARD_IS_HIDDEN,
		G_FILE_ATTRIBUTE_STANDARD_IS_BACKUP, G_FILE_ATTRIBUTE_STANDARD_IS_SYMLINK,
		G_FILE_ATTRIBUTE_STANDARD_NAME, G_FILE_ATTRIBUTE_STANDARD_DISPLAY_NAME,
		G_FILE_ATTRIBUTE_STANDARD_EDIT_NAME, G_FILE_ATTRIBUTE_STANDARD_CONTENT_TYPE,
		G_FILE_ATTRIBUTE_STANDARD_SIZE,
	};
	gchar **out = g_new0(gchar *, G_N_ELEMENTS(attrs) + 1);
	guint n = 0;
	for (gsize i = 0; i < G_N_ELEMENTS(attrs); i++)
		if (g_file_info_has_attribute(info, attrs[i]))
			out[n++] = g_strdup(attrs[i]);
	return out;
}

/* ------------------------------------------------------------------ */
/* GFileEnumerator                                                     */
/* ------------------------------------------------------------------ */

typedef struct DTKEnumeratorPriv {
	DIR *dir;
	GFile *container;
	GFileQueryInfoFlags flags;
	GFileInfo *last_info;
	gboolean closed;
} DTKEnumeratorPriv;

G_DEFINE_TYPE(GFileEnumerator, g_file_enumerator, G_TYPE_OBJECT)

static void g_file_enumerator_init(GFileEnumerator *self)
{
	self->priv = g_malloc0(sizeof(DTKEnumeratorPriv));
}

static void g_file_enumerator_finalize(GObject *object)
{
	GFileEnumerator *self = (GFileEnumerator *)object;
	DTKEnumeratorPriv *priv = self->priv;
	if (priv) {
		if (priv->dir)
			closedir(priv->dir);
		if (priv->container)
			g_object_unref(priv->container);
		if (priv->last_info)
			g_object_unref(priv->last_info);
		g_free(priv);
	}
	G_OBJECT_CLASS(g_file_enumerator_parent_class)->finalize(object);
}

static void g_file_enumerator_class_init(GFileEnumeratorClass *klass)
{
	G_OBJECT_CLASS(klass)->finalize = g_file_enumerator_finalize;
}

GFileEnumerator *g_file_enumerate_children(GFile *file, const char *attributes,
					   GFileQueryInfoFlags flags, GCancellable *cancellable,
					   GError **error)
{
	(void)attributes;
	if (!file) {
		g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT, "Invalid file");
		return NULL;
	}
	if (dtk_check_cancelled(error, cancellable))
		return NULL;
	DIR *dir = opendir(file->path);
	if (!dir) {
		dtk_io_set_error(error, errno, "Error opening directory \"%s\"", file->path);
		return NULL;
	}
	GFileEnumerator *enumerator = g_object_new(G_TYPE_FILE_ENUMERATOR, NULL);
	DTKEnumeratorPriv *priv = enumerator->priv;
	priv->dir = dir;
	priv->container = g_object_ref(file);
	priv->flags = flags;
	return enumerator;
}

GFileInfo *g_file_enumerator_next_file(GFileEnumerator *enumerator, GCancellable *cancellable,
				       GError **error)
{
	if (!enumerator || !enumerator->priv) {
		g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT, "Invalid enumerator");
		return NULL;
	}
	DTKEnumeratorPriv *priv = enumerator->priv;
	if (priv->closed || !priv->dir) {
		g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_CLOSED, "Enumerator is closed");
		return NULL;
	}
	if (dtk_check_cancelled(error, cancellable))
		return NULL;
	for (;;) {
		errno = 0;
		struct dirent *ent = readdir(priv->dir);
		if (!ent) {
			if (errno != 0)
				dtk_io_set_error(error, errno, "Error reading directory");
			return NULL;
		}
		if (strcmp(ent->d_name, ".") == 0 || strcmp(ent->d_name, "..") == 0)
			continue;
		GFile *child = g_file_get_child(priv->container, ent->d_name);
		GFileInfo *info = g_file_query_info(child, "standard::*", priv->flags, cancellable,
						    error);
		g_object_unref(child);
		if (!info) {
			if (error && *error)
				return NULL;
			continue;
		}
		return info;
	}
}

gboolean g_file_enumerator_close(GFileEnumerator *enumerator, GCancellable *cancellable,
				 GError **error)
{
	if (!enumerator || !enumerator->priv) {
		g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT, "Invalid enumerator");
		return FALSE;
	}
	if (g_cancellable_set_error_if_cancelled(cancellable, error))
		return FALSE;
	DTKEnumeratorPriv *priv = enumerator->priv;
	if (!priv->closed) {
		if (priv->dir) {
			closedir(priv->dir);
			priv->dir = NULL;
		}
		priv->closed = TRUE;
		if (priv->last_info) {
			g_object_unref(priv->last_info);
			priv->last_info = NULL;
		}
	}
	return TRUE;
}

GFile *g_file_enumerator_get_container(GFileEnumerator *enumerator)
{
	if (!enumerator || !enumerator->priv)
		return NULL;
	DTKEnumeratorPriv *priv = enumerator->priv;
	/* Upstream returns a borrowed reference (transfer none). */
	return priv->container;
}

GFile *g_file_enumerator_get_child(GFileEnumerator *enumerator, GFileInfo *info)
{
	if (!enumerator || !enumerator->priv || !info)
		return NULL;
	DTKEnumeratorPriv *priv = enumerator->priv;
	return g_file_get_child(priv->container, g_file_info_get_name(info));
}

gboolean g_file_enumerator_iterate(GFileEnumerator *direnum, GFileInfo **out_info,
				   GFile **out_child, GCancellable *cancellable, GError **error)
{
	if (out_info)
		*out_info = NULL;
	if (out_child)
		*out_child = NULL;
	if (!direnum || !direnum->priv) {
		g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT, "Invalid enumerator");
		return FALSE;
	}
	DTKEnumeratorPriv *priv = direnum->priv;
	if (priv->last_info) {
		g_object_unref(priv->last_info);
		priv->last_info = NULL;
	}
	GError *local_error = NULL;
	GFileInfo *info = g_file_enumerator_next_file(direnum, cancellable, &local_error);
	if (!info) {
		if (local_error) {
			if (error)
				*error = local_error;
			else
				g_error_free(local_error);
			return FALSE;
		}
		return TRUE; /* end of enumerator */
	}
	priv->last_info = info;
	if (out_info)
		*out_info = info;
	if (out_child)
		*out_child = g_file_get_child(priv->container, g_file_info_get_name(info));
	return TRUE;
}

/* ------------------------------------------------------------------ */
/* Copy / move                                                         */
/* ------------------------------------------------------------------ */

gboolean g_file_copy(GFile *source, GFile *destination, GFileCopyFlags flags,
		     GCancellable *cancellable, void *progress_callback,
		     gpointer progress_callback_data, GError **error)
{
	(void)progress_callback;
	(void)progress_callback_data;
	if (!source || !destination || !source->path || !destination->path) {
		g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT, "Invalid file");
		return FALSE;
	}
	if (dtk_check_cancelled(error, cancellable))
		return FALSE;
	gint src = dtk_open_file(source, O_RDONLY, 0, cancellable, error, "Error opening");
	if (src < 0)
		return FALSE;
	gint dst_flags = O_WRONLY | O_CREAT | ((flags & G_FILE_COPY_OVERWRITE) ? O_TRUNC : O_EXCL);
	gint dst = open(destination->path, dst_flags | O_CLOEXEC, 0666);
	if (dst < 0) {
		dtk_io_set_error(error, errno, "Error opening file \"%s\"", destination->path);
		close(src);
		return FALSE;
	}
	gchar buf[65536];
	gboolean ok = TRUE;
	for (;;) {
		if (g_cancellable_set_error_if_cancelled(cancellable, error)) {
			ok = FALSE;
			break;
		}
		ssize_t n = read(src, buf, sizeof(buf));
		if (n < 0) {
			if (errno == EINTR)
				continue;
			dtk_io_set_error(error, errno, "Error reading file \"%s\"", source->path);
			ok = FALSE;
			break;
		}
		if (n == 0)
			break;
		ssize_t off = 0;
		while (off < n) {
			ssize_t w = write(dst, buf + off, (gsize)(n - off));
			if (w < 0) {
				if (errno == EINTR)
					continue;
				dtk_io_set_error(error, errno, "Error writing file \"%s\"",
						 destination->path);
				ok = FALSE;
				break;
			}
			if (w == 0) {
				dtk_io_set_error(error, ENOSPC, "Error writing file \"%s\"",
						 destination->path);
				ok = FALSE;
				break;
			}
			off += w;
		}
		if (!ok)
			break;
	}
	close(src);
	if (close(dst) != 0 && ok) {
		dtk_io_set_error(error, errno, "Error closing file \"%s\"", destination->path);
		ok = FALSE;
	}
	if (!ok && !(flags & G_FILE_COPY_OVERWRITE))
		unlink(destination->path);
	return ok;
}

gboolean g_file_move(GFile *source, GFile *destination, GFileCopyFlags flags,
		     GCancellable *cancellable, void *progress_callback,
		     gpointer progress_callback_data, GError **error)
{
	if (!source || !destination) {
		g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT, "Invalid file");
		return FALSE;
	}
	if (dtk_check_cancelled(error, cancellable))
		return FALSE;
	if (!(flags & G_FILE_COPY_OVERWRITE)) {
		struct stat st;
		if (lstat(destination->path, &st) == 0) {
			g_set_error(error, G_IO_ERROR, G_IO_ERROR_EXISTS,
				    "Error moving file to \"%s\": File exists", destination->path);
			return FALSE;
		}
	}
	if (rename(source->path, destination->path) != 0) {
		if (errno == EXDEV) {
			if (!g_file_copy(source, destination, flags, cancellable, progress_callback,
					 progress_callback_data, error))
				return FALSE;
			return g_file_delete(source, cancellable, error);
		}
		dtk_io_set_error(error, errno, "Error moving file \"%s\"", source->path);
		return FALSE;
	}
	return TRUE;
}

GFileInfo *g_file_info_new(void)
{
	return g_object_new(G_TYPE_FILE_INFO, NULL);
}

static DTKFileAttr *dtk_info_attr_ensure(DTKFileInfoPriv *priv, const gchar *attribute,
					 GFileAttributeType type)
{
	DTKFileAttr *a = g_hash_table_lookup(priv->extra, attribute);
	if (!a) {
		a = g_new0(DTKFileAttr, 1);
		a->type = type;
		g_hash_table_insert(priv->extra, g_strdup(attribute), a);
	} else {
		g_free(a->str);
		a->str = NULL;
		g_strfreev(a->strv);
		a->strv = NULL;
		a->u64 = 0;
		a->i64 = 0;
		a->b = FALSE;
		a->type = type;
	}
	return a;
}

gint64 g_file_info_get_attribute_int64(GFileInfo *info, const char *attribute)
{
	if (!info || !info->priv || !attribute)
		return 0;
	DTKFileInfoPriv *priv = info->priv;
	DTKFileAttr *a = priv->extra ? g_hash_table_lookup(priv->extra, attribute) : NULL;
	if (a && a->type == G_FILE_ATTRIBUTE_TYPE_INT64)
		return a->i64;
	return (gint64)g_file_info_get_attribute_uint64(info, attribute);
}

char **g_file_info_get_attribute_stringv(GFileInfo *info, const char *attribute)
{
	if (!info || !info->priv || !attribute)
		return NULL;
	DTKFileInfoPriv *priv = info->priv;
	DTKFileAttr *a = priv->extra ? g_hash_table_lookup(priv->extra, attribute) : NULL;
	if (a && a->type == G_FILE_ATTRIBUTE_TYPE_STRINGV)
		return a->strv;
	return NULL;
}

void g_file_info_set_attribute_string(GFileInfo *info, const char *attribute,
				      const char *attr_value)
{
	if (!info || !info->priv || !attribute)
		return;
	DTKFileInfoPriv *priv = info->priv;
	if (g_strcmp0(attribute, G_FILE_ATTRIBUTE_STANDARD_NAME) == 0) {
		g_file_info_set_name(info, attr_value);
		return;
	}
	if (g_strcmp0(attribute, G_FILE_ATTRIBUTE_STANDARD_DISPLAY_NAME) == 0) {
		g_file_info_set_display_name(info, attr_value);
		return;
	}
	if (g_strcmp0(attribute, G_FILE_ATTRIBUTE_STANDARD_EDIT_NAME) == 0) {
		g_file_info_set_edit_name(info, attr_value);
		return;
	}
	if (g_strcmp0(attribute, G_FILE_ATTRIBUTE_STANDARD_CONTENT_TYPE) == 0) {
		g_file_info_set_content_type(info, attr_value);
		return;
	}
	if (g_strcmp0(attribute, G_FILE_ATTRIBUTE_STANDARD_SYMLINK_TARGET) == 0) {
		g_file_info_set_symlink_target(info, attr_value);
		return;
	}
	if (!attr_value) {
		g_file_info_remove_attribute(info, attribute);
		return;
	}
	DTKFileAttr *a = dtk_info_attr_ensure(priv, attribute, G_FILE_ATTRIBUTE_TYPE_STRING);
	a->str = g_strdup(attr_value);
	if (g_strcmp0(attribute, G_FILE_ATTRIBUTE_STANDARD_ETAG) == 0) {
		g_free(priv->etag);
		priv->etag = g_strdup(attr_value);
	}
}

void g_file_info_set_attribute_stringv(GFileInfo *info, const char *attribute,
				       char **attr_value)
{
	if (!info || !info->priv || !attribute)
		return;
	DTKFileAttr *a = dtk_info_attr_ensure(info->priv, attribute,
					      G_FILE_ATTRIBUTE_TYPE_STRINGV);
	a->strv = attr_value ? g_strdupv(attr_value) : NULL;
}

void g_file_info_set_attribute_uint32(GFileInfo *info, const char *attribute, guint32 attr_value)
{
	if (!info || !info->priv || !attribute)
		return;
	if (g_strcmp0(attribute, G_FILE_ATTRIBUTE_STANDARD_TYPE) == 0) {
		g_file_info_set_file_type(info, (GFileType)attr_value);
		return;
	}
	DTKFileAttr *a = dtk_info_attr_ensure(info->priv, attribute,
					      G_FILE_ATTRIBUTE_TYPE_UINT32);
	a->u64 = attr_value;
}

void g_file_info_set_attribute_int32(GFileInfo *info, const char *attribute, gint32 attr_value)
{
	if (!info || !info->priv || !attribute)
		return;
	DTKFileAttr *a = dtk_info_attr_ensure(info->priv, attribute,
					      G_FILE_ATTRIBUTE_TYPE_INT32);
	a->i64 = attr_value;
}

void g_file_info_set_attribute_uint64(GFileInfo *info, const char *attribute, guint64 attr_value)
{
	if (!info || !info->priv || !attribute)
		return;
	if (g_strcmp0(attribute, G_FILE_ATTRIBUTE_STANDARD_SIZE) == 0) {
		g_file_info_set_size(info, (goffset)attr_value);
		return;
	}
	DTKFileAttr *a = dtk_info_attr_ensure(info->priv, attribute,
					      G_FILE_ATTRIBUTE_TYPE_UINT64);
	a->u64 = attr_value;
}

void g_file_info_set_attribute_int64(GFileInfo *info, const char *attribute, gint64 attr_value)
{
	if (!info || !info->priv || !attribute)
		return;
	DTKFileAttr *a = dtk_info_attr_ensure(info->priv, attribute,
					      G_FILE_ATTRIBUTE_TYPE_INT64);
	a->i64 = attr_value;
}

void g_file_info_set_attribute_boolean(GFileInfo *info, const char *attribute, gboolean attr_value)
{
	if (!info || !info->priv || !attribute)
		return;
	if (g_strcmp0(attribute, G_FILE_ATTRIBUTE_STANDARD_IS_HIDDEN) == 0) {
		g_file_info_set_is_hidden(info, attr_value);
		return;
	}
	if (g_strcmp0(attribute, G_FILE_ATTRIBUTE_STANDARD_IS_BACKUP) == 0) {
		g_file_info_set_is_backup(info, attr_value);
		return;
	}
	if (g_strcmp0(attribute, G_FILE_ATTRIBUTE_STANDARD_IS_SYMLINK) == 0) {
		g_file_info_set_is_symlink(info, attr_value);
		return;
	}
	DTKFileAttr *a = dtk_info_attr_ensure(info->priv, attribute,
					      G_FILE_ATTRIBUTE_TYPE_BOOLEAN);
	a->b = attr_value ? TRUE : FALSE;
}

void g_file_info_remove_attribute(GFileInfo *info, const char *attribute)
{
	if (!info || !info->priv || !attribute)
		return;
	DTKFileInfoPriv *priv = info->priv;
	if (g_hash_table_remove(priv->extra, attribute))
		return;
	if (g_strcmp0(attribute, G_FILE_ATTRIBUTE_STANDARD_NAME) == 0)
		g_clear_pointer(&priv->name, g_free);
	else if (g_strcmp0(attribute, G_FILE_ATTRIBUTE_STANDARD_DISPLAY_NAME) == 0)
		g_clear_pointer(&priv->display_name, g_free);
	else if (g_strcmp0(attribute, G_FILE_ATTRIBUTE_STANDARD_EDIT_NAME) == 0)
		g_clear_pointer(&priv->edit_name, g_free);
	else if (g_strcmp0(attribute, G_FILE_ATTRIBUTE_STANDARD_CONTENT_TYPE) == 0)
		g_clear_pointer(&priv->content_type, g_free);
	else if (g_strcmp0(attribute, G_FILE_ATTRIBUTE_STANDARD_SYMLINK_TARGET) == 0)
		g_clear_pointer(&priv->symlink_target, g_free);
	else if (g_strcmp0(attribute, G_FILE_ATTRIBUTE_STANDARD_ETAG) == 0)
		g_clear_pointer(&priv->etag, g_free);
}

void g_file_info_copy_into(GFileInfo *src, GFileInfo *dest)
{
	if (!src || !src->priv || !dest || !dest->priv)
		return;
	DTKFileInfoPriv *sp = src->priv;
	DTKFileInfoPriv *dp = dest->priv;
#define DTK_COPY_STR(field) do { g_free(dp->field); dp->field = g_strdup(sp->field); } while (0)
	DTK_COPY_STR(name);
	DTK_COPY_STR(display_name);
	DTK_COPY_STR(edit_name);
	DTK_COPY_STR(content_type);
	DTK_COPY_STR(symlink_target);
	DTK_COPY_STR(etag);
#undef DTK_COPY_STR
	dp->size = sp->size;
	dp->type = sp->type;
	dp->is_hidden = sp->is_hidden;
	dp->is_backup = sp->is_backup;
	dp->is_symlink = sp->is_symlink;
	dp->has_size = sp->has_size;
	GHashTableIter it;
	gpointer key, val;
	g_hash_table_iter_init(&it, sp->extra);
	while (g_hash_table_iter_next(&it, &key, &val)) {
		DTKFileAttr *sa = val;
		DTKFileAttr *da = dtk_info_attr_ensure(dp, key, sa->type);
		da->str = g_strdup(sa->str);
		da->strv = sa->strv ? g_strdupv(sa->strv) : NULL;
		da->u64 = sa->u64;
		da->i64 = sa->i64;
		da->b = sa->b;
	}
}

void g_file_info_set_name(GFileInfo *info, const char *name)
{
	if (!info || !info->priv)
		return;
	g_free(((DTKFileInfoPriv *)info->priv)->name);
	((DTKFileInfoPriv *)info->priv)->name = g_strdup(name);
}

void g_file_info_set_display_name(GFileInfo *info, const char *display_name)
{
	if (!info || !info->priv)
		return;
	g_free(((DTKFileInfoPriv *)info->priv)->display_name);
	((DTKFileInfoPriv *)info->priv)->display_name = g_strdup(display_name);
}

void g_file_info_set_edit_name(GFileInfo *info, const char *edit_name)
{
	if (!info || !info->priv)
		return;
	g_free(((DTKFileInfoPriv *)info->priv)->edit_name);
	((DTKFileInfoPriv *)info->priv)->edit_name = g_strdup(edit_name);
}

void g_file_info_set_content_type(GFileInfo *info, const char *content_type)
{
	if (!info || !info->priv)
		return;
	g_free(((DTKFileInfoPriv *)info->priv)->content_type);
	((DTKFileInfoPriv *)info->priv)->content_type = g_strdup(content_type);
}

void g_file_info_set_file_type(GFileInfo *info, GFileType type)
{
	if (info && info->priv)
		((DTKFileInfoPriv *)info->priv)->type = type;
}

void g_file_info_set_size(GFileInfo *info, goffset size)
{
	if (!info || !info->priv)
		return;
	DTKFileInfoPriv *priv = info->priv;
	priv->size = size;
	priv->has_size = TRUE;
}

void g_file_info_set_is_hidden(GFileInfo *info, gboolean is_hidden)
{
	if (info && info->priv)
		((DTKFileInfoPriv *)info->priv)->is_hidden = is_hidden ? TRUE : FALSE;
}

void g_file_info_set_is_backup(GFileInfo *info, gboolean is_backup)
{
	if (info && info->priv)
		((DTKFileInfoPriv *)info->priv)->is_backup = is_backup ? TRUE : FALSE;
}

void g_file_info_set_is_symlink(GFileInfo *info, gboolean is_symlink)
{
	if (info && info->priv)
		((DTKFileInfoPriv *)info->priv)->is_symlink = is_symlink ? TRUE : FALSE;
}

void g_file_info_set_symlink_target(GFileInfo *info, const char *symlink_target)
{
	if (!info || !info->priv)
		return;
	g_free(((DTKFileInfoPriv *)info->priv)->symlink_target);
	((DTKFileInfoPriv *)info->priv)->symlink_target = g_strdup(symlink_target);
}
