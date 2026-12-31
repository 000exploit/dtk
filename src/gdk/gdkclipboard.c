/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK GDK clipboard: minimal synchronous text clipboard. */
#include "gdk-private.h"

#include <string.h>

struct _GdkClipboard {
	GObject parent_instance;
	GdkDisplay *display; /* borrowed */
	char *text;
	GdkContentFormats *formats;
};

G_DEFINE_TYPE(GdkClipboard, gdk_clipboard, G_TYPE_OBJECT)

static void gdk_clipboard_finalize(GObject *object)
{
	GdkClipboard *clipboard = GDK_CLIPBOARD(object);

	g_free(clipboard->text);
	if (clipboard->formats)
		gdk_content_formats_unref(clipboard->formats);
	G_OBJECT_CLASS(gdk_clipboard_parent_class)->finalize(object);
}

static void gdk_clipboard_class_init(GdkClipboardClass *klass)
{
	G_OBJECT_CLASS(klass)->finalize = gdk_clipboard_finalize;
}

static void gdk_clipboard_init(GdkClipboard *self)
{
	(void)self;
}

GdkClipboard *gdk_display_get_clipboard(GdkDisplay *display)
{
	g_return_val_if_fail(GDK_IS_DISPLAY(display), NULL);
	if (!display->clipboard) {
		display->clipboard = g_object_new(GDK_TYPE_CLIPBOARD, NULL);
		display->clipboard->display = display;
	}
	return display->clipboard;
}

GdkClipboard *gdk_display_get_primary_clipboard(GdkDisplay *display)
{
	g_return_val_if_fail(GDK_IS_DISPLAY(display), NULL);
	if (!display->primary_clipboard) {
		display->primary_clipboard = g_object_new(GDK_TYPE_CLIPBOARD, NULL);
		display->primary_clipboard->display = display;
	}
	return display->primary_clipboard;
}

GdkDisplay *gdk_clipboard_get_display(GdkClipboard *clipboard)
{
	g_return_val_if_fail(GDK_IS_CLIPBOARD(clipboard), NULL);
	return clipboard->display;
}

gboolean gdk_clipboard_set_text(GdkClipboard *clipboard, const char *text)
{
	g_return_val_if_fail(GDK_IS_CLIPBOARD(clipboard), FALSE);
	if (!text)
		text = "";
	GdkDisplay *display = clipboard->display;

	if (display && display->backend && display->backend->name &&
	    strcmp(display->backend->name, "wayland") == 0) {
#ifdef DTK_GFX_ENABLE_WAYLAND
		gboolean ok = dtk_gdk_wayland_clipboard_set_text(display, text);

		if (ok) {
			g_free(clipboard->text);
			clipboard->text = g_strdup(text);
		}
		return ok;
#else
		return FALSE;
#endif
	}
	g_free(clipboard->text);
	clipboard->text = g_strdup(text);
	return TRUE;
}

void gdk_clipboard_set_texture(GdkClipboard *clipboard, GdkTexture *texture)
{
	g_return_if_fail(GDK_IS_CLIPBOARD(clipboard));
	(void)texture;
	/* DTK clipboard stores text only; texture transfer is not implemented. */
}

char *gdk_clipboard_get_text(GdkClipboard *clipboard)
{
	g_return_val_if_fail(GDK_IS_CLIPBOARD(clipboard), NULL);
	GdkDisplay *display = clipboard->display;

	if (display && display->backend && display->backend->name &&
	    strcmp(display->backend->name, "wayland") == 0) {
#ifdef DTK_GFX_ENABLE_WAYLAND
		char *text = dtk_gdk_wayland_clipboard_get_text(display);

		if (text)
			return text;
		if (clipboard->text)
			return g_strdup(clipboard->text);
		return NULL;
#else
		return NULL;
#endif
	}
	return clipboard->text ? g_strdup(clipboard->text) : NULL;
}

GdkContentFormats *gdk_content_formats_new(const char *const *mime_types, guint n_mime_types)
{
	GdkContentFormats *formats = g_new0(GdkContentFormats, 1);
	formats->ref_count = 1;
	if (mime_types && n_mime_types > 0) {
		formats->mime_types = g_new0(char *, n_mime_types);
		for (guint i = 0; i < n_mime_types; i++)
			formats->mime_types[i] = g_strdup(mime_types[i]);
		formats->n_mime_types = n_mime_types;
	}
	return formats;
}

GdkContentFormats *gdk_content_formats_new_for_gtype(GType type)
{
	GdkContentFormats *formats = g_new0(GdkContentFormats, 1);
	formats->ref_count = 1;
	if (type != G_TYPE_INVALID) {
		formats->types = g_new(GType, 1);
		formats->types[0] = type;
		formats->n_types = 1;
		const char *mime = NULL;
		if (type == G_TYPE_STRING)
			mime = "text/plain;charset=utf-8";
		else if (type == G_TYPE_FILE)
			mime = "text/uri-list";
		if (mime) {
			formats->mime_types = g_new0(char *, 2);
			formats->mime_types[0] = g_strdup(mime);
			formats->n_mime_types = 1;
		}
	}
	return formats;
}

const char *const *gdk_content_formats_get_mime_types(const GdkContentFormats *formats,
						      guint *n_mime_types)
{
	if (n_mime_types)
		*n_mime_types = formats ? formats->n_mime_types : 0;
	return formats ? (const char *const *)formats->mime_types : NULL;
}

gboolean gdk_content_formats_contain_mime_type(const GdkContentFormats *formats,
					       const char *mime_type)
{
	if (!formats || !mime_type)
		return FALSE;
	for (guint i = 0; i < formats->n_mime_types; i++)
		if (g_strcmp0(formats->mime_types[i], mime_type) == 0)
			return TRUE;
	return FALSE;
}

char *gdk_content_formats_to_string(const GdkContentFormats *formats)
{
	GString *out = g_string_new(NULL);
	if (formats) {
		for (guint i = 0; i < formats->n_mime_types; i++) {
			if (i > 0) g_string_append_c(out, ' ');
			g_string_append(out, formats->mime_types[i]);
		}
	}
	return g_string_free(out, FALSE);
}

GdkContentFormats *gdk_content_formats_parse(const char *string)
{
	if (!string || !*string)
		return gdk_content_formats_new(NULL, 0);
	gchar **parts = g_strsplit_set(string, " ", 0);
	guint n = 0;
	for (guint i = 0; parts[i]; i++)
		if (*parts[i]) n++;
	const char **mimes = g_new0(const char *, n + 1);
	guint j = 0;
	for (guint i = 0; parts[i]; i++)
		if (*parts[i]) mimes[j++] = parts[i];
	GdkContentFormats *f = gdk_content_formats_new(mimes, n);
	g_free(mimes);
	g_strfreev(parts);
	return f;
}

/* ---- GdkFileList boxed type ---- */
typedef struct { GSList *files; } DtkFileList;
static gpointer file_list_copy(gpointer src)
{
	DtkFileList *s = src;
	DtkFileList *d = g_new0(DtkFileList, 1);
	for (GSList *l = s ? s->files : NULL; l; l = l->next)
		d->files = g_slist_append(d->files, g_object_ref(l->data));
	return d;
}
static void file_list_free(gpointer data)
{
	DtkFileList *f = data;
	if (!f) return;
	for (GSList *l = f->files; l; l = l->next)
		g_object_unref(l->data);
	g_slist_free(f->files);
	g_free(f);
}
GType gdk_file_list_get_type(void)
{
	static GType type;
	if (!type)
		type = g_boxed_type_register_static("GdkFileList", file_list_copy, file_list_free);
	return type;
}
GSList *gdk_file_list_get_files(void *file_list)
{
	DtkFileList *f = file_list;
	return f ? f->files : NULL;
}
void *gdk_file_list_new_from_list(GSList *files)
{
	DtkFileList *f = g_new0(DtkFileList, 1);
	for (GSList *l = files; l; l = l->next)
		f->files = g_slist_append(f->files, g_object_ref(l->data));
	return f;
}
void *gdk_file_list_new_from_array(GFile **files, gsize n_files)
{
	DtkFileList *f = g_new0(DtkFileList, 1);
	for (gsize i = 0; i < n_files; i++)
		f->files = g_slist_append(f->files, g_object_ref(files[i]));
	return f;
}

GdkContentFormats *gdk_content_formats_ref(GdkContentFormats *formats)
{
	if (formats)
		formats->ref_count++;
	return formats;
}

void gdk_content_formats_unref(GdkContentFormats *formats)
{
	if (!formats)
		return;
	if (--formats->ref_count > 0)
		return;
	for (guint i = 0; i < formats->n_mime_types; i++)
		g_free(formats->mime_types[i]);
	g_free(formats->mime_types);
	g_free(formats->types);
	g_free(formats);
}

const GType *gdk_content_formats_get_gtypes(GdkContentFormats *formats, guint *n_types)
{
	if (n_types)
		*n_types = formats ? formats->n_types : 0;
	return formats ? formats->types : NULL;
}

gboolean gdk_content_formats_contain_gtype(GdkContentFormats *formats, GType type)
{
	if (!formats)
		return FALSE;
	for (guint i = 0; i < formats->n_types; i++) {
		if (formats->types[i] == type)
			return TRUE;
	}
	return FALSE;
}

GdkContentFormats *gdk_clipboard_get_formats(GdkClipboard *clipboard)
{
	g_return_val_if_fail(GDK_IS_CLIPBOARD(clipboard), NULL);
	char *text = gdk_clipboard_get_text(clipboard);
	if (clipboard->formats)
		gdk_content_formats_unref(clipboard->formats);
	clipboard->formats = (text && *text) ?
		gdk_content_formats_new_for_gtype(G_TYPE_STRING) :
		gdk_content_formats_new_for_gtype(G_TYPE_INVALID);
	g_free(text);
	return clipboard->formats;
}

void gdk_clipboard_read_text_async(GdkClipboard *clipboard, GCancellable *cancellable,
				   GAsyncReadyCallback callback, gpointer user_data)
{
	g_return_if_fail(GDK_IS_CLIPBOARD(clipboard));
	GTask *task = g_task_new(clipboard, cancellable, callback, user_data);
	char *text = gdk_clipboard_get_text(clipboard);
	g_task_return_pointer(task, text, g_free);
	g_object_unref(task);
}

char *gdk_clipboard_read_text_finish(GdkClipboard *clipboard, GAsyncResult *result,
				     GError **error)
{
	g_return_val_if_fail(GDK_IS_CLIPBOARD(clipboard), NULL);
	return (char *)g_task_propagate_pointer(G_TASK(result), error);
}


/* ---- GdkDrop (minimal) ---- */
typedef struct { GdkDisplay *display; GdkContentFormats *formats; GdkDragAction actions; GdkDrag *drag; } GdkDropPrivate;
G_DEFINE_TYPE_WITH_PRIVATE(GdkDrop, gdk_drop, G_TYPE_OBJECT)
static void gdk_drop_finalize(GObject *object)
{
	GdkDropPrivate *priv = g_type_instance_get_private((GTypeInstance *)object, gdk_drop_get_type());
	if (priv->formats)
		gdk_content_formats_unref(priv->formats);
	G_OBJECT_CLASS(gdk_drop_parent_class)->finalize(object);
}
static void gdk_drop_class_init(GdkDropClass *klass)
{
	G_OBJECT_CLASS(klass)->finalize = gdk_drop_finalize;
}
static void gdk_drop_init(GdkDrop *self) { (void)self; }
GdkDisplay *gdk_drop_get_display(GdkDrop *self) { return self ? ((GdkDropPrivate *)g_type_instance_get_private((GTypeInstance *)self, gdk_drop_get_type()))->display : NULL; }
GdkContentFormats *gdk_drop_get_formats(GdkDrop *self) { return self ? ((GdkDropPrivate *)g_type_instance_get_private((GTypeInstance *)self, gdk_drop_get_type()))->formats : NULL; }
GdkDragAction gdk_drop_get_actions(GdkDrop *self) { return self ? ((GdkDropPrivate *)g_type_instance_get_private((GTypeInstance *)self, gdk_drop_get_type()))->actions : GDK_ACTION_NONE; }
GdkDrag *gdk_drop_get_drag(GdkDrop *self) { return self ? ((GdkDropPrivate *)g_type_instance_get_private((GTypeInstance *)self, gdk_drop_get_type()))->drag : NULL; }
void gdk_drop_finish(GdkDrop *self, GdkDragAction action) { (void)self; (void)action; }
static gboolean drop_error_idle(gpointer data)
{
	GTask *task = data;
	g_task_return_new_error_literal(task, G_IO_ERROR, G_IO_ERROR_NOT_SUPPORTED,
					"Drag and drop data transfer is not implemented in DTK");
	g_object_unref(task);
	return G_SOURCE_REMOVE;
}
void gdk_drop_read_async(GdkDrop *self, const char **mime_types, int io_priority,
			 GCancellable *cancellable, GAsyncReadyCallback callback, gpointer user_data)
{
	(void)mime_types; (void)io_priority;
	GTask *task = g_task_new(self, cancellable, callback, user_data);
	g_task_set_source_tag(task, (gpointer)gdk_drop_read_async);
	g_idle_add(drop_error_idle, task);
}
GInputStream *gdk_drop_read_finish(GdkDrop *self, GAsyncResult *result,
				   const char **out_mime_type, GError **error)
{
	(void)self;
	if (out_mime_type) *out_mime_type = NULL;
	g_task_propagate_pointer(G_TASK(result), error);
	return NULL;
}
void gdk_drop_read_value_async(GdkDrop *self, GType type, int io_priority,
			       GCancellable *cancellable, GAsyncReadyCallback callback,
			       gpointer user_data)
{
	(void)type; (void)io_priority;
	GTask *task = g_task_new(self, cancellable, callback, user_data);
	g_task_set_source_tag(task, (gpointer)gdk_drop_read_value_async);
	g_idle_add(drop_error_idle, task);
}
const GValue *gdk_drop_read_value_finish(GdkDrop *self, GAsyncResult *result, GError **error)
{
	(void)self;
	g_task_propagate_pointer(G_TASK(result), error);
	return NULL;
}
