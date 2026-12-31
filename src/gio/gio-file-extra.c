/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK GIO extra file helpers and GFileIcon.
 */
#include "gio-private.h"

#include <errno.h>
#include <fcntl.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

GFile *g_file_new_build_filename(const gchar *first_element, ...)
{
	va_list ap;
	va_start(ap, first_element);
	gchar *path = g_build_filename_valist(first_element, &ap);
	va_end(ap);
	if (!path)
		return NULL;
	GFile *file = g_file_new_for_path(path);
	g_free(path);
	return file;
}

GFile *g_file_new_build_filenamev(const gchar *const *args)
{
	gchar *path = g_build_filenamev((gchar **)args);
	if (!path)
		return NULL;
	GFile *file = g_file_new_for_path(path);
	g_free(path);
	return file;
}

char *g_file_get_parse_name(GFile *file)
{
	if (!file)
		return NULL;
	if (g_file_is_native(file))
		return g_file_get_path(file);
	return g_file_get_uri(file);
}

gboolean g_file_has_parent(GFile *file, GFile *parent)
{
	if (!file)
		return FALSE;
	GFile *p = g_file_get_parent(file);
	gboolean result = parent ? (p && g_file_equal(p, parent)) : (p == NULL);
	if (p)
		g_object_unref(p);
	return result;
}

gboolean g_file_has_prefix(GFile *file, GFile *prefix)
{
	if (!file || !prefix || !file->path || !prefix->path)
		return FALSE;
	if (strcmp(file->path, prefix->path) == 0)
		return TRUE;
	gsize plen = strlen(prefix->path);
	if (strcmp(prefix->path, "/") == 0)
		return file->path[0] == '/';
	if (strncmp(file->path, prefix->path, plen) != 0)
		return FALSE;
	return file->path[plen] == '/';
}

char *g_file_get_relative_path(GFile *parent, GFile *descendant)
{
	if (!parent || !descendant || !parent->path || !descendant->path)
		return NULL;
	if (!g_file_has_prefix(descendant, parent))
		return NULL;
	gsize plen = strlen(parent->path);
	if (strcmp(parent->path, "/") == 0)
		return g_strdup(descendant->path + 1);
	if (descendant->path[plen] == '\0')
		return g_strdup("");
	if (descendant->path[plen] != '/')
		return NULL;
	return g_strdup(descendant->path + plen + 1);
}

GFile *g_file_new_tmp(const char *tmpl, GFileIOStream **iostream, GError **error)
{
	if (iostream)
		*iostream = NULL;
	gchar *path = NULL;
	gint fd = g_file_open_tmp(tmpl, &path, error);
	if (fd < 0)
		return NULL;
	close(fd);
	GFile *file = g_file_new_for_path(path);
	g_free(path);
	return file;
}

gboolean g_file_load_contents(GFile *file, GCancellable *cancellable, char **contents,
			      gsize *length, char **etag_out, GError **error)
{
	if (contents)
		*contents = NULL;
	if (length)
		*length = 0;
	if (etag_out)
		*etag_out = NULL;
	if (!file || !file->path) {
		g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT,
				    "Invalid file");
		return FALSE;
	}
	if (g_cancellable_set_error_if_cancelled(cancellable, error))
		return FALSE;
	int fd;
	do {
		fd = open(file->path, O_RDONLY | O_CLOEXEC);
	} while (fd < 0 && errno == EINTR);
	if (fd < 0) {
		dtk_io_set_error(error, errno, "Error opening file \"%s\"", file->path);
		return FALSE;
	}
	struct stat st;
	gsize cap = 0;
	if (fstat(fd, &st) == 0) {
		if (S_ISDIR(st.st_mode)) {
			close(fd);
			g_set_error(error, G_IO_ERROR, G_IO_ERROR_IS_DIRECTORY,
				    "Error reading file \"%s\": Is a directory",
				    file->path);
			return FALSE;
		}
		if (S_ISREG(st.st_mode) && st.st_size > 0)
			cap = (gsize)st.st_size;
	}
	/* Read directly into the final buffer; regular files are pre-sized from
	 * fstat() so loading does not need a growing GByteArray plus a full copy. */
	gchar *data = cap ? g_malloc(cap + 1) : NULL;
	gsize len = 0;
	guint8 buf[16384];
	for (;;) {
		if (g_cancellable_set_error_if_cancelled(cancellable, error)) {
			g_free(data);
			close(fd);
			return FALSE;
		}
		ssize_t n = read(fd, buf, sizeof(buf));
		if (n < 0) {
			if (errno == EINTR)
				continue;
			int err = errno;
			g_free(data);
			close(fd);
			dtk_io_set_error(error, err, "Error reading file \"%s\"", file->path);
			return FALSE;
		}
		if (n == 0)
			break;
		if ((gsize)n > (gsize)G_MAXUINT - len) {
			g_free(data);
			close(fd);
			g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_FAILED,
					    "File is too large");
			return FALSE;
		}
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
	if (etag_out) {
		GFileInfo *info = g_file_query_info(file, "standard::etag",
						    G_FILE_QUERY_INFO_NONE, cancellable, NULL);
		if (info) {
			*etag_out = g_strdup(g_file_info_get_etag(info));
			g_object_unref(info);
		}
	}
	return TRUE;
}

GBytes *g_file_load_bytes(GFile *file, GCancellable *cancellable, gchar **etag_out,
			  GError **error)
{
	gchar *contents = NULL;
	gsize length = 0;
	if (etag_out)
		*etag_out = NULL;
	if (!g_file_load_contents(file, cancellable, &contents, &length, etag_out, error))
		return NULL;
	return g_bytes_new_take(contents, length);
}

gboolean g_file_replace_contents(GFile *file, const char *contents, gsize length,
				 const char *etag, gboolean make_backup, GFileCreateFlags flags,
				 char **new_etag, GCancellable *cancellable, GError **error)
{
	if (new_etag)
		*new_etag = NULL;
	if (!file) {
		g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT,
				    "Invalid file");
		return FALSE;
	}
	if (!contents) {
		contents = "";
		length = 0;
	}
	GFileOutputStream *out = g_file_replace(file, etag, make_backup, flags, cancellable, error);
	if (!out)
		return FALSE;
	gsize written = 0;
	gboolean ok = g_output_stream_write_all(G_OUTPUT_STREAM(out), contents, length,
						&written, cancellable, error);
	if (ok)
		ok = g_output_stream_flush(G_OUTPUT_STREAM(out), cancellable, error);
	if (ok)
		ok = g_output_stream_close(G_OUTPUT_STREAM(out), cancellable, error);
	else
		g_output_stream_close(G_OUTPUT_STREAM(out), NULL, NULL);
	g_object_unref(out);
	if (!ok)
		return FALSE;
	if (new_etag) {
		GFileInfo *info = g_file_query_info(file, "standard::etag",
						    G_FILE_QUERY_INFO_NONE, cancellable, NULL);
		if (info) {
			*new_etag = g_strdup(g_file_info_get_etag(info));
			g_object_unref(info);
		}
	}
	return TRUE;
}

/* ------------------------------------------------------------------ */
/* GIcon / GFileIcon                                                   */
/* ------------------------------------------------------------------ */

GType g_icon_get_type(void)
{
	static gsize type_id = 0;
	if (g_once_init_enter(&type_id)) {
		GType t = g_type_register_static_simple(G_TYPE_INTERFACE, "GIcon",
						       sizeof(GIconIface), NULL, 0, NULL, 0);
		if (t)
			g_type_interface_add_prerequisite(t, G_TYPE_OBJECT);
		g_once_init_leave(&type_id, (gsize)(t));
	}
	return (GType)type_id;
}

guint g_icon_hash(gconstpointer icon)
{
	if (!icon)
		return 0;
	if (!G_IS_ICON((gpointer)icon))
		return g_direct_hash(icon);
	GIconIface *iface = G_ICON_GET_IFACE((gpointer)icon);
	if (iface && iface->hash)
		return iface->hash((GIcon *)icon);
	return g_direct_hash(icon);
}

gboolean g_icon_equal(GIcon *icon1, GIcon *icon2)
{
	if (icon1 == icon2)
		return TRUE;
	if (!icon1 || !icon2)
		return FALSE;
	if (!G_IS_ICON(icon1) || !G_IS_ICON(icon2))
		return FALSE;
	if (G_IS_FILE_ICON(icon1) && G_IS_FILE_ICON(icon2)) {
		GFile *f1 = g_file_icon_get_file((GFileIcon *)icon1);
		GFile *f2 = g_file_icon_get_file((GFileIcon *)icon2);
		return f1 && f2 && g_file_equal(f1, f2);
	}
	GIconIface *iface = G_ICON_GET_IFACE(icon1);
	return iface && iface->equal ? iface->equal(icon1, icon2) : FALSE;
}

gchar *g_icon_to_string(GIcon *icon)
{
	if (!icon)
		return NULL;
	if (G_IS_FILE_ICON(icon)) {
		GFile *file = g_file_icon_get_file((GFileIcon *)icon);
		return file ? g_file_get_parse_name(file) : NULL;
	}
	return NULL;
}

GIcon *g_icon_new_for_string(const gchar *str, GError **error)
{
	if (!str || !*str) {
		if (error && !*error)
			g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT,
					    "Invalid icon string");
		return NULL;
	}
	GFile *file = NULL;
	if (g_str_has_prefix(str, "file://"))
		file = g_file_new_for_uri(str);
	else if (str[0] == '/')
		file = g_file_new_for_path(str);
	if (!file) {
		if (error && !*error)
			g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_NOT_SUPPORTED,
					    "Unsupported icon string");
		return NULL;
	}
	GIcon *icon = g_file_icon_new(file);
	g_object_unref(file);
	return icon;
}

GVariant *g_icon_serialize(GIcon *icon)
{
	if (!icon)
		return NULL;
	gchar *str = g_icon_to_string(icon);
	if (!str)
		return NULL;
	GVariant *v = g_variant_new_string(str);
	g_free(str);
	return v;
}

GIcon *g_icon_deserialize(GVariant *value)
{
	if (!value || !g_variant_is_of_type(value, G_VARIANT_TYPE_STRING))
		return NULL;
	const gchar *str = g_variant_get_string(value, NULL);
	return g_icon_new_for_string(str, NULL);
}

static guint file_icon_hash(GIcon *icon)
{
	GFileIcon *fi = (GFileIcon *)icon;
	return fi->file ? g_file_hash(fi->file) : 0;
}

static gboolean file_icon_equal(GIcon *icon1, GIcon *icon2)
{
	GFileIcon *a = (GFileIcon *)icon1;
	GFileIcon *b = (GFileIcon *)icon2;
	return a->file && b->file && g_file_equal(a->file, b->file);
}

static GVariant *file_icon_serialize(GIcon *icon)
{
	return g_icon_serialize(icon);
}

static void g_file_icon_icon_iface_init(GIconIface *iface)
{
	iface->hash = file_icon_hash;
	iface->equal = file_icon_equal;
	iface->serialize = file_icon_serialize;
}

G_DEFINE_TYPE_WITH_CODE(GFileIcon, g_file_icon, G_TYPE_OBJECT,
			G_IMPLEMENT_INTERFACE(G_TYPE_ICON, g_file_icon_icon_iface_init))

static void g_file_icon_finalize(GObject *object)
{
	GFileIcon *self = (GFileIcon *)object;
	if (self->file)
		g_object_unref(self->file);
	G_OBJECT_CLASS(g_file_icon_parent_class)->finalize(object);
}

static void g_file_icon_class_init(GFileIconClass *klass)
{
	G_OBJECT_CLASS(klass)->finalize = g_file_icon_finalize;
}

static void g_file_icon_init(GFileIcon *self)
{
	self->file = NULL;
}

GIcon *g_file_icon_new(GFile *file)
{
	if (!file)
		return NULL;
	GFileIcon *self = g_object_new(G_TYPE_FILE_ICON, NULL);
	self->file = g_object_ref(file);
	return G_ICON(self);
}

GFile *g_file_icon_get_file(GFileIcon *icon)
{
	/* Upstream returns a borrowed reference. */
	if (!icon)
		return NULL;
	return icon->file;
}

/* ------------------------------------------------------------------ */
/* GThemedIcon                                                         */
/* ------------------------------------------------------------------ */

static void g_themed_icon_finalize(GObject *object)
{
	GThemedIcon *self = (GThemedIcon *)object;
	g_strfreev(self->names);
	GObjectClass *parent = g_type_class_peek_parent(g_type_class_peek(G_TYPE_THEMED_ICON));
	if (parent && parent->finalize)
		parent->finalize(object);
}

static void g_themed_icon_class_init(GThemedIconClass *klass)
{
	G_OBJECT_CLASS(klass)->finalize = g_themed_icon_finalize;
}

static void g_themed_icon_init(GThemedIcon *self)
{
	self->names = NULL;
}

static guint themed_icon_hash(GIcon *icon)
{
	GThemedIcon *self = (GThemedIcon *)icon;
	guint h = 0;
	if (self->names) {
		for (guint i = 0; self->names[i]; i++)
			h = h * 31u + g_str_hash(self->names[i]);
	}
	return h;
}

static gboolean themed_icon_equal(GIcon *icon1, GIcon *icon2)
{
	GThemedIcon *a = (GThemedIcon *)icon1;
	GThemedIcon *b = (GThemedIcon *)icon2;
	if (!a->names || !b->names)
		return a->names == b->names;
	for (guint i = 0; a->names[i] || b->names[i]; i++)
		if (g_strcmp0(a->names ? a->names[i] : NULL,
			      b->names ? b->names[i] : NULL) != 0)
			return FALSE;
	return TRUE;
}

static GVariant *themed_icon_serialize(GIcon *icon)
{
	GThemedIcon *self = (GThemedIcon *)icon;
	if (!self->names || !self->names[0])
		return NULL;
	return g_variant_new_string(self->names[0]);
}

static void themed_icon_icon_iface_init(GIconIface *iface)
{
	iface->hash = themed_icon_hash;
	iface->equal = themed_icon_equal;
	iface->serialize = themed_icon_serialize;
}

G_DEFINE_TYPE_WITH_CODE(GThemedIcon, g_themed_icon, G_TYPE_OBJECT,
			G_IMPLEMENT_INTERFACE(G_TYPE_ICON, themed_icon_icon_iface_init))

GIcon *g_themed_icon_new_from_names(char **iconnames, int len)
{
	GThemedIcon *self = g_object_new(G_TYPE_THEMED_ICON, NULL);
	gboolean use_len = len >= 0;
	guint n = 0;
	if (iconnames) {
		if (use_len) {
			n = (guint)len;
		} else {
			while (iconnames[n])
				n++;
		}
	}
	self->names = g_new0(char *, n + 1);
	for (guint i = 0; i < n; i++)
		self->names[i] = g_strdup(iconnames[i]);
	return G_ICON(self);
}

GIcon *g_themed_icon_new(const char *iconname)
{
	char *names[2] = { (char *)iconname, NULL };
	return g_themed_icon_new_from_names(names, 1);
}

GIcon *g_themed_icon_new_with_default_fallbacks(const char *iconname)
{
	return g_themed_icon_new(iconname);
}

const char *const *g_themed_icon_get_names(GThemedIcon *icon)
{
	return icon ? (const char *const *)icon->names : NULL;
}

static void themed_icon_add_name(GThemedIcon *icon, const char *iconname, gboolean prepend)
{
	if (!icon || !iconname)
		return;
	guint n = 0;
	if (icon->names)
		while (icon->names[n])
			n++;
	char **names = g_new0(char *, n + 2);
	names[prepend ? 0 : n] = g_strdup(iconname);
	for (guint i = 0; i < n; i++)
		names[prepend ? i + 1 : i] = g_strdup(icon->names[i]);
	g_strfreev(icon->names);
	icon->names = names;
}

void g_themed_icon_append_name(GThemedIcon *icon, const char *iconname)
{
	themed_icon_add_name(icon, iconname, FALSE);
}

void g_themed_icon_prepend_name(GThemedIcon *icon, const char *iconname)
{
	themed_icon_add_name(icon, iconname, TRUE);
}
