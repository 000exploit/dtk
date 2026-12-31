/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK GtkDialogError / GtkFileFilter / GtkFileDialog.
 *
 * DTK has no native file chooser. GtkFileDialog stores its configuration and
 * completes async requests with GTK_DIALOG_ERROR_DISMISSED on the next main
 * loop iteration, matching the user-cancelled path of upstream GTK so apps
 * can compile and run without a platform dialog.
 */
#include "gtk-private.h"
#include <gtk/gtkfiledialog.h>

GQuark gtk_dialog_error_quark(void)
{
	return g_quark_from_static_string("gtk-dialog-error-quark");
}

/* ------------------------------------------------------------------ */
/* GtkFileFilter                                                       */
/* ------------------------------------------------------------------ */

struct _GtkFileFilter {
	GObject parent_instance;
	char *name;
};

enum { FF_PROP_0, FF_PROP_NAME, FF_N_PROPS };
static GParamSpec *ff_props[FF_N_PROPS];

G_DEFINE_FINAL_TYPE(GtkFileFilter, gtk_file_filter, G_TYPE_OBJECT)

static void file_filter_finalize(GObject *object)
{
	g_free(GTK_FILE_FILTER(object)->name);
	G_OBJECT_CLASS(gtk_file_filter_parent_class)->finalize(object);
}

static void file_filter_set_property(GObject *object, guint prop_id, const GValue *value,
				     GParamSpec *pspec)
{
	(void)pspec;
	if (prop_id == FF_PROP_NAME) {
		GtkFileFilter *self = GTK_FILE_FILTER(object);
		g_free(self->name);
		self->name = g_strdup(g_value_get_string(value));
	}
}

static void file_filter_get_property(GObject *object, guint prop_id, GValue *value,
				     GParamSpec *pspec)
{
	(void)pspec;
	if (prop_id == FF_PROP_NAME)
		g_value_set_string(value, GTK_FILE_FILTER(object)->name);
}

static void gtk_file_filter_class_init(GtkFileFilterClass *klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS(klass);
	object_class->finalize = file_filter_finalize;
	object_class->set_property = file_filter_set_property;
	object_class->get_property = file_filter_get_property;
	ff_props[FF_PROP_NAME] = g_param_spec_string("name", "Name", "Filter name", NULL,
						     G_PARAM_READWRITE);
	g_object_class_install_properties(object_class, FF_N_PROPS, ff_props);
}

static void gtk_file_filter_init(GtkFileFilter *self)
{
	self->name = NULL;
}

GtkFileFilter *gtk_file_filter_new(void)
{
	return g_object_new(GTK_TYPE_FILE_FILTER, NULL);
}

void gtk_file_filter_set_name(GtkFileFilter *filter, const char *name)
{
	g_return_if_fail(GTK_IS_FILE_FILTER(filter));
	if (g_strcmp0(filter->name, name) == 0)
		return;
	g_free(filter->name);
	filter->name = g_strdup(name);
	g_object_notify_by_pspec(G_OBJECT(filter), ff_props[FF_PROP_NAME]);
}

const char *gtk_file_filter_get_name(GtkFileFilter *filter)
{
	g_return_val_if_fail(GTK_IS_FILE_FILTER(filter), NULL);
	return filter->name;
}

void gtk_file_filter_add_mime_type(GtkFileFilter *filter, const char *mime_type)
{
	g_return_if_fail(GTK_IS_FILE_FILTER(filter));
	(void)mime_type;
}

void gtk_file_filter_add_mime_types(GtkFileFilter *filter, const char **mime_types)
{
	g_return_if_fail(GTK_IS_FILE_FILTER(filter));
	(void)mime_types;
}

void gtk_file_filter_add_pattern(GtkFileFilter *filter, const char *pattern)
{
	g_return_if_fail(GTK_IS_FILE_FILTER(filter));
	(void)pattern;
}

void gtk_file_filter_add_suffix(GtkFileFilter *filter, const char *suffix)
{
	g_return_if_fail(GTK_IS_FILE_FILTER(filter));
	(void)suffix;
}

void gtk_file_filter_add_pixbuf_formats(GtkFileFilter *filter)
{
	g_return_if_fail(GTK_IS_FILE_FILTER(filter));
}

const char **gtk_file_filter_get_attributes(GtkFileFilter *filter)
{
	g_return_val_if_fail(GTK_IS_FILE_FILTER(filter), NULL);
	return NULL;
}

/* ------------------------------------------------------------------ */
/* GtkFileDialog                                                       */
/* ------------------------------------------------------------------ */

struct _GtkFileDialog {
	GObject parent_instance;
	char *title;
	gboolean modal;
	GListModel *filters;
	GtkFileFilter *default_filter;
	GFile *initial_folder;
	GFile *initial_file;
	char *initial_name;
	char *accept_label;
};

enum {
	FD_PROP_0,
	FD_PROP_TITLE,
	FD_PROP_MODAL,
	FD_PROP_FILTERS,
	FD_PROP_DEFAULT_FILTER,
	FD_PROP_INITIAL_FOLDER,
	FD_PROP_INITIAL_FILE,
	FD_PROP_INITIAL_NAME,
	FD_PROP_ACCEPT_LABEL,
	FD_N_PROPS
};
static GParamSpec *fd_props[FD_N_PROPS];

G_DEFINE_FINAL_TYPE(GtkFileDialog, gtk_file_dialog, G_TYPE_OBJECT)

static void file_dialog_finalize(GObject *object)
{
	GtkFileDialog *self = GTK_FILE_DIALOG(object);
	g_free(self->title);
	g_free(self->initial_name);
	g_free(self->accept_label);
	if (self->filters)
		g_object_unref(self->filters);
	if (self->default_filter)
		g_object_unref(self->default_filter);
	if (self->initial_folder)
		g_object_unref(self->initial_folder);
	if (self->initial_file)
		g_object_unref(self->initial_file);
	G_OBJECT_CLASS(gtk_file_dialog_parent_class)->finalize(object);
}

static void file_dialog_set_property(GObject *object, guint prop_id, const GValue *value,
				     GParamSpec *pspec)
{
	(void)pspec;
	GtkFileDialog *self = GTK_FILE_DIALOG(object);
	switch (prop_id) {
	case FD_PROP_TITLE:
		gtk_file_dialog_set_title(self, g_value_get_string(value));
		break;
	case FD_PROP_MODAL:
		gtk_file_dialog_set_modal(self, g_value_get_boolean(value));
		break;
	case FD_PROP_FILTERS:
		gtk_file_dialog_set_filters(self, g_value_get_object(value));
		break;
	case FD_PROP_DEFAULT_FILTER:
		gtk_file_dialog_set_default_filter(self, g_value_get_object(value));
		break;
	case FD_PROP_INITIAL_FOLDER:
		gtk_file_dialog_set_initial_folder(self, g_value_get_object(value));
		break;
	case FD_PROP_INITIAL_FILE:
		gtk_file_dialog_set_initial_file(self, g_value_get_object(value));
		break;
	case FD_PROP_INITIAL_NAME:
		gtk_file_dialog_set_initial_name(self, g_value_get_string(value));
		break;
	case FD_PROP_ACCEPT_LABEL:
		gtk_file_dialog_set_accept_label(self, g_value_get_string(value));
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
		break;
	}
}

static void file_dialog_get_property(GObject *object, guint prop_id, GValue *value,
				     GParamSpec *pspec)
{
	(void)pspec;
	GtkFileDialog *self = GTK_FILE_DIALOG(object);
	switch (prop_id) {
	case FD_PROP_TITLE:
		g_value_set_string(value, self->title);
		break;
	case FD_PROP_MODAL:
		g_value_set_boolean(value, self->modal);
		break;
	case FD_PROP_FILTERS:
		g_value_set_object(value, self->filters);
		break;
	case FD_PROP_DEFAULT_FILTER:
		g_value_set_object(value, self->default_filter);
		break;
	case FD_PROP_INITIAL_FOLDER:
		g_value_set_object(value, self->initial_folder);
		break;
	case FD_PROP_INITIAL_FILE:
		g_value_set_object(value, self->initial_file);
		break;
	case FD_PROP_INITIAL_NAME:
		g_value_set_string(value, self->initial_name);
		break;
	case FD_PROP_ACCEPT_LABEL:
		g_value_set_string(value, self->accept_label);
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
		break;
	}
}

static void gtk_file_dialog_class_init(GtkFileDialogClass *klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS(klass);
	object_class->finalize = file_dialog_finalize;
	object_class->set_property = file_dialog_set_property;
	object_class->get_property = file_dialog_get_property;

	fd_props[FD_PROP_TITLE] = g_param_spec_string("title", "Title", "Dialog title", NULL,
						     G_PARAM_READWRITE);
	fd_props[FD_PROP_MODAL] = g_param_spec_boolean("modal", "Modal", "Whether the dialog is modal",
						      TRUE, G_PARAM_READWRITE);
	fd_props[FD_PROP_FILTERS] = g_param_spec_object("filters", "Filters", "File filters",
						       G_TYPE_LIST_MODEL, G_PARAM_READWRITE);
	fd_props[FD_PROP_DEFAULT_FILTER] = g_param_spec_object(
		"default-filter", "Default filter", "Default file filter", GTK_TYPE_FILE_FILTER,
		G_PARAM_READWRITE);
	fd_props[FD_PROP_INITIAL_FOLDER] = g_param_spec_object(
		"initial-folder", "Initial folder", "Initial folder", G_TYPE_FILE,
		G_PARAM_READWRITE);
	fd_props[FD_PROP_INITIAL_FILE] = g_param_spec_object(
		"initial-file", "Initial file", "Initial file", G_TYPE_FILE, G_PARAM_READWRITE);
	fd_props[FD_PROP_INITIAL_NAME] = g_param_spec_string(
		"initial-name", "Initial name", "Initial file name", NULL, G_PARAM_READWRITE);
	fd_props[FD_PROP_ACCEPT_LABEL] = g_param_spec_string(
		"accept-label", "Accept label", "Accept button label", NULL, G_PARAM_READWRITE);
	g_object_class_install_properties(object_class, FD_N_PROPS, fd_props);
}

static void gtk_file_dialog_init(GtkFileDialog *self)
{
	self->title = NULL;
	self->modal = TRUE;
	self->filters = NULL;
	self->default_filter = NULL;
	self->initial_folder = NULL;
	self->initial_file = NULL;
	self->initial_name = NULL;
	self->accept_label = NULL;
}

GtkFileDialog *gtk_file_dialog_new(void)
{
	return g_object_new(GTK_TYPE_FILE_DIALOG, NULL);
}

const char *gtk_file_dialog_get_title(GtkFileDialog *self)
{
	g_return_val_if_fail(GTK_IS_FILE_DIALOG(self), NULL);
	return self->title;
}

void gtk_file_dialog_set_title(GtkFileDialog *self, const char *title)
{
	g_return_if_fail(GTK_IS_FILE_DIALOG(self));
	if (g_strcmp0(self->title, title) == 0)
		return;
	g_free(self->title);
	self->title = g_strdup(title);
	g_object_notify_by_pspec(G_OBJECT(self), fd_props[FD_PROP_TITLE]);
}

gboolean gtk_file_dialog_get_modal(GtkFileDialog *self)
{
	g_return_val_if_fail(GTK_IS_FILE_DIALOG(self), TRUE);
	return self->modal;
}

void gtk_file_dialog_set_modal(GtkFileDialog *self, gboolean modal)
{
	g_return_if_fail(GTK_IS_FILE_DIALOG(self));
	self->modal = modal != FALSE;
}

GListModel *gtk_file_dialog_get_filters(GtkFileDialog *self)
{
	g_return_val_if_fail(GTK_IS_FILE_DIALOG(self), NULL);
	return self->filters;
}

void gtk_file_dialog_set_filters(GtkFileDialog *self, GListModel *filters)
{
	g_return_if_fail(GTK_IS_FILE_DIALOG(self));
	if (self->filters == filters)
		return;
	if (filters)
		g_object_ref(filters);
	if (self->filters)
		g_object_unref(self->filters);
	self->filters = filters;
}

GtkFileFilter *gtk_file_dialog_get_default_filter(GtkFileDialog *self)
{
	g_return_val_if_fail(GTK_IS_FILE_DIALOG(self), NULL);
	return self->default_filter;
}

void gtk_file_dialog_set_default_filter(GtkFileDialog *self, GtkFileFilter *filter)
{
	g_return_if_fail(GTK_IS_FILE_DIALOG(self));
	if (self->default_filter == filter)
		return;
	if (filter)
		g_object_ref(filter);
	if (self->default_filter)
		g_object_unref(self->default_filter);
	self->default_filter = filter;
}

GFile *gtk_file_dialog_get_initial_folder(GtkFileDialog *self)
{
	g_return_val_if_fail(GTK_IS_FILE_DIALOG(self), NULL);
	return self->initial_folder;
}

void gtk_file_dialog_set_initial_folder(GtkFileDialog *self, GFile *folder)
{
	g_return_if_fail(GTK_IS_FILE_DIALOG(self));
	if (self->initial_folder == folder)
		return;
	if (folder)
		g_object_ref(folder);
	if (self->initial_folder)
		g_object_unref(self->initial_folder);
	self->initial_folder = folder;
}

const char *gtk_file_dialog_get_initial_name(GtkFileDialog *self)
{
	g_return_val_if_fail(GTK_IS_FILE_DIALOG(self), NULL);
	return self->initial_name;
}

void gtk_file_dialog_set_initial_name(GtkFileDialog *self, const char *name)
{
	g_return_if_fail(GTK_IS_FILE_DIALOG(self));
	g_free(self->initial_name);
	self->initial_name = g_strdup(name);
}

GFile *gtk_file_dialog_get_initial_file(GtkFileDialog *self)
{
	g_return_val_if_fail(GTK_IS_FILE_DIALOG(self), NULL);
	return self->initial_file;
}

void gtk_file_dialog_set_initial_file(GtkFileDialog *self, GFile *file)
{
	g_return_if_fail(GTK_IS_FILE_DIALOG(self));
	if (self->initial_file == file)
		return;
	if (file)
		g_object_ref(file);
	if (self->initial_file)
		g_object_unref(self->initial_file);
	self->initial_file = file;
}

const char *gtk_file_dialog_get_accept_label(GtkFileDialog *self)
{
	g_return_val_if_fail(GTK_IS_FILE_DIALOG(self), NULL);
	return self->accept_label;
}

void gtk_file_dialog_set_accept_label(GtkFileDialog *self, const char *accept_label)
{
	g_return_if_fail(GTK_IS_FILE_DIALOG(self));
	g_free(self->accept_label);
	self->accept_label = g_strdup(accept_label);
}

static gboolean file_dialog_dismiss_idle(gpointer data)
{
	GTask *task = data;
	g_task_return_new_error(task, GTK_DIALOG_ERROR, GTK_DIALOG_ERROR_DISMISSED,
				"File dialogs are not available in DTK");
	g_object_unref(task);
	return G_SOURCE_REMOVE;
}

static void file_dialog_dismiss_async(GtkFileDialog *self, GCancellable *cancellable,
				      GAsyncReadyCallback callback, gpointer user_data,
				      gpointer source_tag)
{
	g_return_if_fail(GTK_IS_FILE_DIALOG(self));
	GTask *task = g_task_new(self, cancellable, callback, user_data);
	g_task_set_source_tag(task, source_tag);
	g_idle_add(file_dialog_dismiss_idle, task);
}

void gtk_file_dialog_open(GtkFileDialog *self, GtkWindow *parent, GCancellable *cancellable,
			  GAsyncReadyCallback callback, gpointer user_data)
{
	(void)parent;
	file_dialog_dismiss_async(self, cancellable, callback, user_data,
				  (gpointer)gtk_file_dialog_open);
}

GFile *gtk_file_dialog_open_finish(GtkFileDialog *self, GAsyncResult *result, GError **error)
{
	g_return_val_if_fail(GTK_IS_FILE_DIALOG(self), NULL);
	g_return_val_if_fail(g_task_is_valid(result, self), NULL);
	return g_task_propagate_pointer(G_TASK(result), error);
}

void gtk_file_dialog_select_folder(GtkFileDialog *self, GtkWindow *parent,
				   GCancellable *cancellable, GAsyncReadyCallback callback,
				   gpointer user_data)
{
	(void)parent;
	file_dialog_dismiss_async(self, cancellable, callback, user_data,
				  (gpointer)gtk_file_dialog_select_folder);
}

GFile *gtk_file_dialog_select_folder_finish(GtkFileDialog *self, GAsyncResult *result,
					    GError **error)
{
	g_return_val_if_fail(GTK_IS_FILE_DIALOG(self), NULL);
	g_return_val_if_fail(g_task_is_valid(result, self), NULL);
	return g_task_propagate_pointer(G_TASK(result), error);
}

void gtk_file_dialog_save(GtkFileDialog *self, GtkWindow *parent, GCancellable *cancellable,
			  GAsyncReadyCallback callback, gpointer user_data)
{
	(void)parent;
	file_dialog_dismiss_async(self, cancellable, callback, user_data,
				  (gpointer)gtk_file_dialog_save);
}

GFile *gtk_file_dialog_save_finish(GtkFileDialog *self, GAsyncResult *result, GError **error)
{
	g_return_val_if_fail(GTK_IS_FILE_DIALOG(self), NULL);
	g_return_val_if_fail(g_task_is_valid(result, self), NULL);
	return g_task_propagate_pointer(G_TASK(result), error);
}

void gtk_file_dialog_open_multiple(GtkFileDialog *self, GtkWindow *parent,
				   GCancellable *cancellable, GAsyncReadyCallback callback,
				   gpointer user_data)
{
	(void)parent;
	file_dialog_dismiss_async(self, cancellable, callback, user_data,
				  (gpointer)gtk_file_dialog_open_multiple);
}

GListModel *gtk_file_dialog_open_multiple_finish(GtkFileDialog *self, GAsyncResult *result,
						 GError **error)
{
	g_return_val_if_fail(GTK_IS_FILE_DIALOG(self), NULL);
	g_return_val_if_fail(g_task_is_valid(result, self), NULL);
	return g_task_propagate_pointer(G_TASK(result), error);
}
