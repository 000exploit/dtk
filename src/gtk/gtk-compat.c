/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK GTK compatibility APIs required by upstream libadwaita 1.10:
 * widget utilities, observers, accelerators, buildable parser helpers,
 * enum/password helpers and small widgets (GtkFileLauncher, GtkDragIcon,
 * GtkDropControllerMotion adjacent helpers).
 */
#include "gtk-private.h"
#include "gtk-keyboard-private.h"
#include "gtk-action-private.h"
#include "dtk-pango-private.h"
#include <gtk/gtkbuildable.h>
#include <gtk/gtksettings.h>
#include <gtk/gtkshortcut.h>
#include <gtk/gtktextbuffer.h>
#include <gtk/gtkfilelauncher.h>
#include <gtk/gtkdragicon.h>
#include <stdarg.h>
#include <string.h>

/* ------------------------------------------------------------------ */
/* Widget utilities                                                    */
/* ------------------------------------------------------------------ */

GtkSettings *gtk_widget_get_settings(GtkWidget *widget)
{
	g_return_val_if_fail(GTK_IS_WIDGET(widget), NULL);
	GdkDisplay *display = gtk_widget_get_display(widget);
	return display ? gtk_settings_get_for_display(display) : gtk_settings_get_default();
}

gboolean gtk_widget_compute_expand(GtkWidget *widget, GtkOrientation orientation)
{
	g_return_val_if_fail(GTK_IS_WIDGET(widget), FALSE);
	return dtk_widget_compute_expand(widget, orientation);
}

void gtk_widget_error_bell(GtkWidget *widget)
{
	g_return_if_fail(GTK_IS_WIDGET(widget));
}

gboolean gtk_widget_mnemonic_activate(GtkWidget *widget, gboolean group_cycling)
{
	g_return_val_if_fail(GTK_IS_WIDGET(widget), FALSE);
	GtkWidgetClass *klass = GTK_WIDGET_GET_CLASS(widget);
	if (klass && klass->mnemonic_activate)
		return klass->mnemonic_activate(widget, group_cycling);
	return gtk_widget_activate(widget);
}

void gtk_widget_set_focus_on_click(GtkWidget *widget, gboolean focus_on_click)
{
	g_return_if_fail(GTK_IS_WIDGET(widget));
	g_object_set(widget, "focus-on-click", focus_on_click != FALSE, NULL);
}

gboolean gtk_widget_get_focus_on_click(GtkWidget *widget)
{
	g_return_val_if_fail(GTK_IS_WIDGET(widget), FALSE);
	return dtk_widget_get_priv(widget)->focus_on_click;
}

gboolean gtk_widget_get_receives_default(GtkWidget *widget)
{
	g_return_val_if_fail(GTK_IS_WIDGET(widget), FALSE);
	return dtk_widget_get_priv(widget)->receives_default;
}

void gtk_widget_set_receives_default(GtkWidget *widget, gboolean receives_default)
{
	g_return_if_fail(GTK_IS_WIDGET(widget));
	g_object_set(widget, "receives-default", receives_default != FALSE, NULL);
}

gboolean gtk_widget_has_default(GtkWidget *widget)
{
	g_return_val_if_fail(GTK_IS_WIDGET(widget), FALSE);
	GtkWidget *root = GTK_WIDGET(gtk_widget_get_root(widget));
	if (root && GTK_IS_WINDOW(root))
		return gtk_window_get_default_widget(GTK_WINDOW(root)) == widget;
	return FALSE;
}

gboolean gtk_widget_has_visible_focus(GtkWidget *widget)
{
	g_return_val_if_fail(GTK_IS_WIDGET(widget), FALSE);
	if (!gtk_widget_has_focus(widget))
		return FALSE;
	GtkWidget *root = GTK_WIDGET(gtk_widget_get_root(widget));
	if (root && GTK_IS_WINDOW(root))
		return gtk_window_get_focus_visible(GTK_WINDOW(root));
	return TRUE;
}

void gtk_widget_set_limit_events(GtkWidget *widget, gboolean limit_events)
{
	g_return_if_fail(GTK_IS_WIDGET(widget));
	g_object_set_data(G_OBJECT(widget), "dtk-limit-events",
			  GINT_TO_POINTER(limit_events != FALSE));
}

gboolean gtk_widget_get_limit_events(GtkWidget *widget)
{
	g_return_val_if_fail(GTK_IS_WIDGET(widget), FALSE);
	return GPOINTER_TO_INT(g_object_get_data(G_OBJECT(widget), "dtk-limit-events")) != 0;
}

/* ------------------------------------------------------------------ */
/* Live-ish snapshot list models for gtk_widget_observe_*              */
/* ------------------------------------------------------------------ */

typedef struct {
	GObject parent_instance;
	GPtrArray *items; /* owned refs */
	gboolean controllers;
} DtkWidgetObserveModel;
typedef struct { GObjectClass parent_class; } DtkWidgetObserveModelClass;

static void observe_model_iface_init(GListModelInterface *iface);
static GType dtk_observe_model_get_type(void);
static GType dtk_observe_model_type;

static GType observe_get_item_type(GListModel *model) { (void)model; return G_TYPE_OBJECT; }
static guint observe_get_n_items(GListModel *model)
{
	DtkWidgetObserveModel *self = (DtkWidgetObserveModel *)model;
	return self->items ? self->items->len : 0;
}
static gpointer observe_get_item(GListModel *model, guint pos)
{
	DtkWidgetObserveModel *self = (DtkWidgetObserveModel *)model;
	if (!self->items || pos >= self->items->len)
		return NULL;
	return g_object_ref(g_ptr_array_index(self->items, pos));
}
static void observe_model_iface_init(GListModelInterface *iface)
{
	iface->get_item_type = observe_get_item_type;
	iface->get_n_items = observe_get_n_items;
	iface->get_item = observe_get_item;
}
static void observe_model_finalize(GObject *object)
{
	DtkWidgetObserveModel *self = (DtkWidgetObserveModel *)object;
	if (self->items)
		g_ptr_array_free(self->items, TRUE);
	G_OBJECT_CLASS(g_type_class_peek_parent(g_type_class_peek(dtk_observe_model_get_type())))->finalize(object);
}
static void observe_model_class_init(DtkWidgetObserveModelClass *klass)
{
	G_OBJECT_CLASS(klass)->finalize = observe_model_finalize;
}
static void observe_model_init(DtkWidgetObserveModel *self)
{
	self->items = g_ptr_array_new_with_free_func(g_object_unref);
}
static GType dtk_observe_model_get_type(void)
{
	if (!dtk_observe_model_type) {
		GType t = g_type_register_static_simple(G_TYPE_OBJECT, "DtkWidgetObserveModel",
						       sizeof(DtkWidgetObserveModelClass),
						       (GClassInitFunc)(void (*)(void))observe_model_class_init,
						       sizeof(DtkWidgetObserveModel),
						       (GInstanceInitFunc)(void (*)(void))observe_model_init, 0);
		static const GInterfaceInfo info = {
			(GInterfaceInitFunc)(void (*)(void))observe_model_iface_init, NULL, NULL
		};
		g_type_add_interface_static(t, G_TYPE_LIST_MODEL, &info);
		dtk_observe_model_type = t;
	}
	return dtk_observe_model_type;
}

GListModel *gtk_widget_observe_children(GtkWidget *widget)
{
	g_return_val_if_fail(GTK_IS_WIDGET(widget), NULL);
	DtkWidgetObserveModel *self = g_object_new(dtk_observe_model_get_type(), NULL);
	GtkWidgetPrivate *priv = dtk_widget_get_priv(widget);
	for (GList *l = priv->children; l; l = l->next) {
		if (l->data)
			g_ptr_array_add(self->items, g_object_ref(l->data));
	}
	return G_LIST_MODEL(self);
}

GListModel *gtk_widget_observe_controllers(GtkWidget *widget)
{
	g_return_val_if_fail(GTK_IS_WIDGET(widget), NULL);
	DtkWidgetObserveModel *self = g_object_new(dtk_observe_model_get_type(), NULL);
	self->controllers = TRUE;
	GtkWidgetPrivate *priv = dtk_widget_get_priv(widget);
	for (GList *l = priv->controllers; l; l = l->next) {
		if (l->data)
			g_ptr_array_add(self->items, g_object_ref(l->data));
	}
	return G_LIST_MODEL(self);
}

/* ------------------------------------------------------------------ */
/* Accelerators                                                       */
/* ------------------------------------------------------------------ */

gboolean gtk_accelerator_parse(const char *accelerator, guint *accelerator_key,
			       GdkModifierType *accelerator_mods)
{
	guint keyval = 0;
	GdkModifierType mods = 0;
	gboolean ok = accelerator ? dtk_accel_parse(accelerator, &keyval, &mods) : FALSE;
	if (accelerator_key)
		*accelerator_key = ok ? keyval : 0;
	if (accelerator_mods)
		*accelerator_mods = ok ? mods : 0;
	return ok;
}

static char *accel_build_label(guint keyval, GdkModifierType mods, gboolean accessible)
{
	GString *s = g_string_new(NULL);
	if (mods & GDK_CONTROL_MASK) {
		if (s->len) g_string_append_c(s, '+');
		g_string_append(s, "Ctrl");
	}
	if (mods & GDK_ALT_MASK) {
		if (s->len) g_string_append_c(s, '+');
		g_string_append(s, "Alt");
	}
	if (mods & GDK_SHIFT_MASK) {
		if (s->len) g_string_append_c(s, '+');
		g_string_append(s, "Shift");
	}
	if (mods & GDK_SUPER_MASK) {
		if (s->len) g_string_append_c(s, '+');
		g_string_append(s, "Super");
	}
	if (s->len) g_string_append_c(s, '+');
	const char *name = gdk_keyval_name(keyval);
	if (name)
		g_string_append(s, name);
	(void)accessible;
	return g_string_free(s, FALSE);
}

char *gtk_accelerator_get_label(guint accelerator_key, GdkModifierType accelerator_mods)
{
	return accel_build_label(accelerator_key, accelerator_mods, FALSE);
}

char *gtk_accelerator_get_accessible_label(guint accelerator_key,
					   GdkModifierType accelerator_mods)
{
	return accel_build_label(accelerator_key, accelerator_mods, TRUE);
}

/* ------------------------------------------------------------------ */
/* Buildable parser context (minimal standalone implementation)        */
/* ------------------------------------------------------------------ */

struct _GtkBuildableParseContext {
	GPtrArray *stack; /* char* names */
	GPtrArray *parsers;
	GArray *user_data; /* gpointer */
	int line;
	int col;
};

void gtk_buildable_parse_context_push(GtkBuildableParseContext *context,
				      const GtkBuildableParser *parser, gpointer user_data)
{
	if (!context)
		return;
	g_ptr_array_add(context->parsers, (gpointer)parser);
	g_array_append_val(context->user_data, user_data);
}

gpointer gtk_buildable_parse_context_pop(GtkBuildableParseContext *context)
{
	if (!context || context->parsers->len == 0)
		return NULL;
	g_ptr_array_remove_index(context->parsers, context->parsers->len - 1);
	gpointer data = g_array_index(context->user_data, gpointer, context->user_data->len - 1);
	g_array_set_size(context->user_data, context->user_data->len - 1);
	return data;
}

const char *gtk_buildable_parse_context_get_element(GtkBuildableParseContext *context)
{
	if (!context || !context->stack || context->stack->len == 0)
		return NULL;
	return g_ptr_array_index(context->stack, context->stack->len - 1);
}

GPtrArray *gtk_buildable_parse_context_get_element_stack(GtkBuildableParseContext *context)
{
	if (!context)
		return NULL;
	if (!context->stack)
		context->stack = g_ptr_array_new_with_free_func(g_free);
	return context->stack;
}

void gtk_buildable_parse_context_get_position(GtkBuildableParseContext *context, int *line_number,
					      int *char_number)
{
	if (line_number)
		*line_number = context ? context->line : 0;
	if (char_number)
		*char_number = context ? context->col : 0;
}

void gtk_buildable_child_deprecation_warning(GtkBuildable *buildable, GtkBuilder *builder,
					     const char *type, const char *prop)
{
	(void)buildable; (void)builder; (void)type; (void)prop;
}

guint gtk_get_debug_flags(void)
{
	static guint flags;
	return flags;
}

void gtk_set_debug_flags(guint flags)
{
	(void)flags;
}

/* ------------------------------------------------------------------ */
/* GtkTextBuffer tags by name                                         */
/* ------------------------------------------------------------------ */

void gtk_text_buffer_insert_with_tags_by_name(GtkTextBuffer *buffer, GtkTextIter *iter,
					      const char *text, int len,
					      const char *first_tag_name, ...)
{
	g_return_if_fail(GTK_IS_TEXT_BUFFER(buffer));
	GtkTextIter tmp;
	if (!iter) {
		gtk_text_buffer_get_end_iter(buffer, &tmp);
		iter = &tmp;
	}
	GtkTextIter start;
	int start_off = gtk_text_iter_get_offset(iter);
	gtk_text_buffer_insert(buffer, iter, text, len);
	int end_off = gtk_text_iter_get_offset(iter);
	gtk_text_buffer_get_iter_at_offset(buffer, &start, start_off);
	GtkTextIter end_iter;
	gtk_text_buffer_get_iter_at_offset(buffer, &end_iter, end_off);
	va_list ap;
	va_start(ap, first_tag_name);
	const char *name = first_tag_name;
	while (name) {
		GtkTextTag *tag = gtk_text_buffer_create_tag(buffer, name, NULL);
		if (tag)
			gtk_text_buffer_apply_tag(buffer, tag, &start, &end_iter);
		name = va_arg(ap, const char *);
	}
	va_end(ap);
}

/* ------------------------------------------------------------------ */
/* GtkFileLauncher                                                     */
/* ------------------------------------------------------------------ */

struct _GtkFileLauncher {
	GObject parent_instance;
	GFile *file;
	gboolean always_ask;
};
G_DEFINE_FINAL_TYPE(GtkFileLauncher, gtk_file_launcher, G_TYPE_OBJECT)
static void file_launcher_finalize(GObject *object)
{
	GtkFileLauncher *self = GTK_FILE_LAUNCHER(object);
	g_clear_object(&self->file);
	G_OBJECT_CLASS(gtk_file_launcher_parent_class)->finalize(object);
}
static void gtk_file_launcher_class_init(GtkFileLauncherClass *klass)
{
	G_OBJECT_CLASS(klass)->finalize = file_launcher_finalize;
}
static void gtk_file_launcher_init(GtkFileLauncher *self) { (void)self; }
GtkFileLauncher *gtk_file_launcher_new(GFile *file)
{
	GtkFileLauncher *self = g_object_new(GTK_TYPE_FILE_LAUNCHER, NULL);
	self->file = file ? g_object_ref(file) : NULL;
	return self;
}
GFile *gtk_file_launcher_get_file(GtkFileLauncher *self)
{
	return self ? self->file : NULL;
}
void gtk_file_launcher_set_file(GtkFileLauncher *self, GFile *file)
{
	g_return_if_fail(GTK_IS_FILE_LAUNCHER(self));
	g_clear_object(&self->file);
	self->file = file ? g_object_ref(file) : NULL;
}
void gtk_file_launcher_launch(GtkFileLauncher *self, GtkWindow *parent, GCancellable *cancellable,
			      GAsyncReadyCallback callback, gpointer user_data)
{
	(void)parent;
	GTask *task = g_task_new(self, cancellable, callback, user_data);
	if (!self || !self->file)
		g_task_return_new_error_literal(task, G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT,
						"No file to launch");
	else
		g_task_return_new_error_literal(task, G_IO_ERROR, G_IO_ERROR_NOT_SUPPORTED,
						"Launching files is not implemented in DTK");
	g_object_unref(task);
}
gboolean gtk_file_launcher_launch_finish(GtkFileLauncher *self, GAsyncResult *result, GError **error)
{
	(void)self;
	g_task_propagate_boolean(G_TASK(result), error);
	return FALSE;
}

/* ------------------------------------------------------------------ */
/* GtkDragIcon                                                         */
/* ------------------------------------------------------------------ */

struct _GtkDragIcon {
	GtkWidget parent_instance;
	GtkWidget *child;
};
static GtkWidget *drag_icon_child(GtkDragIcon *self) { return self ? self->child : NULL; }
G_DEFINE_FINAL_TYPE(GtkDragIcon, gtk_drag_icon, GTK_TYPE_WIDGET)
static void drag_icon_dispose(GObject *object)
{
	GtkDragIcon *self = GTK_DRAG_ICON(object);
	if (self->child) {
		GtkWidget *child = self->child;
		self->child = NULL;
		gtk_widget_unparent(child);
	}
	G_OBJECT_CLASS(gtk_drag_icon_parent_class)->dispose(object);
}
static void drag_icon_measure(GtkWidget *widget, GtkOrientation orientation, int for_size,
			      int *minimum, int *natural, int *minb, int *natb)
{
	GtkDragIcon *self = GTK_DRAG_ICON(widget);
	if (self->child) {
		gtk_widget_measure(self->child, orientation, for_size, minimum, natural, minb, natb);
		return;
	}
	if (minimum) *minimum = 0;
	if (natural) *natural = 0;
	if (minb) *minb = -1;
	if (natb) *natb = -1;
}
static void drag_icon_allocate(GtkWidget *widget, int width, int height, int baseline)
{
	GtkDragIcon *self = GTK_DRAG_ICON(widget);
	if (self->child)
		dtk_widget_layout_child(widget, self->child, 0, 0, width, height, baseline);
}
static void gtk_drag_icon_class_init(GtkDragIconClass *klass)
{
	G_OBJECT_CLASS(klass)->dispose = drag_icon_dispose;
	GTK_WIDGET_CLASS(klass)->measure = drag_icon_measure;
	GTK_WIDGET_CLASS(klass)->size_allocate = drag_icon_allocate;
}
static void gtk_drag_icon_init(GtkDragIcon *self) { (void)self; }
GtkWidget *gtk_drag_icon_get_for_drag(GdkDrag *drag)
{
	g_return_val_if_fail(GDK_IS_DRAG(drag), NULL);
	GtkDragIcon *icon = g_object_get_data(G_OBJECT(drag), "dtk-drag-icon");
	if (!icon) {
		icon = g_object_new(GTK_TYPE_DRAG_ICON, NULL);
		g_object_set_data_full(G_OBJECT(drag), "dtk-drag-icon", icon, g_object_unref);
	}
	return GTK_WIDGET(icon);
}
void gtk_drag_icon_set_child(GtkDragIcon *self, GtkWidget *child)
{
	g_return_if_fail(GTK_IS_DRAG_ICON(self));
	if (self->child == child)
		return;
	if (self->child)
		gtk_widget_unparent(self->child);
	self->child = child;
	if (child)
		gtk_widget_set_parent(child, GTK_WIDGET(self));
}
GtkWidget *gtk_drag_icon_get_child(GtkDragIcon *self)
{
	return drag_icon_child(self);
}

/* ------------------------------------------------------------------ */
/* Misc widget APIs                                                    */
/* ------------------------------------------------------------------ */

void gtk_label_set_width_chars(GtkLabel *self, int n_chars)
{
	g_return_if_fail(GTK_IS_LABEL(self));
	gtk_label_set_max_width_chars(self, n_chars);
}

int gtk_label_get_width_chars(GtkLabel *self)
{
	g_return_val_if_fail(GTK_IS_LABEL(self), -1);
	return gtk_label_get_max_width_chars(self);
}

void gtk_label_set_lines(GtkLabel *self, int lines)
{
	g_return_if_fail(GTK_IS_LABEL(self));
	GtkLabelPrivate *priv = dtk_label_get_priv(self);
	if (priv->lines == lines)
		return;
	priv->lines = lines;
	g_object_notify(G_OBJECT(self), "lines");
}

int gtk_label_get_lines(GtkLabel *self)
{
	g_return_val_if_fail(GTK_IS_LABEL(self), -1);
	return dtk_label_get_priv(self)->lines;
}

void gtk_label_set_natural_wrap_mode(GtkLabel *self, GtkNaturalWrapMode wrap_mode)
{
	g_return_if_fail(GTK_IS_LABEL(self));
	g_object_set_data(G_OBJECT(self), "dtk-label-natural-wrap",
			  GINT_TO_POINTER((int)wrap_mode));
}

GtkNaturalWrapMode gtk_label_get_natural_wrap_mode(GtkLabel *self)
{
	g_return_val_if_fail(GTK_IS_LABEL(self), GTK_NATURAL_WRAP_INHERIT);
	return GPOINTER_TO_INT(g_object_get_data(G_OBJECT(self), "dtk-label-natural-wrap"));
}

void gtk_label_select_region(GtkLabel *self, int start_offset, int end_offset)
{
	g_return_if_fail(GTK_IS_LABEL(self));
	(void)start_offset; (void)end_offset;
}

PangoLayout *gtk_label_get_layout(GtkLabel *self)
{
	g_return_val_if_fail(GTK_IS_LABEL(self), NULL);
	return NULL;
}

const char *gtk_label_get_current_uri(GtkLabel *self)
{
	g_return_val_if_fail(GTK_IS_LABEL(self), NULL);
	return NULL;
}

void gtk_label_set_mnemonic_widget(GtkLabel *self, GtkWidget *widget)
{
	g_return_if_fail(GTK_IS_LABEL(self));
	GtkLabelPrivate *priv = dtk_label_get_priv(self);
	if (priv->mnemonic_widget == widget)
		return;
	priv->mnemonic_widget = widget;
	g_object_notify(G_OBJECT(self), "mnemonic-widget");
}

GtkWidget *gtk_label_get_mnemonic_widget(GtkLabel *self)
{
	g_return_val_if_fail(GTK_IS_LABEL(self), NULL);
	return dtk_label_get_priv(self)->mnemonic_widget;
}

GtkWidget *gtk_button_new_with_mnemonic(const char *label)
{
	GtkWidget *button = gtk_button_new_with_label(label);
	gtk_button_set_use_underline(GTK_BUTTON(button), TRUE);
	return button;
}

void gtk_button_set_use_underline(GtkButton *button, gboolean use_underline)
{
	g_return_if_fail(GTK_IS_BUTTON(button));
	GtkWidgetPrivate *priv = dtk_widget_get_priv(GTK_WIDGET(button));
	priv->use_underline = use_underline != FALSE;
	dtk_button_sync_use_underline(button);
}

gboolean gtk_button_get_use_underline(GtkButton *button)
{
	g_return_val_if_fail(GTK_IS_BUTTON(button), FALSE);
	return dtk_widget_get_priv(GTK_WIDGET(button))->use_underline;
}

/* GtkWindow extras via qdata */
void gtk_window_set_titlebar(GtkWindow *window, GtkWidget *titlebar)
{
	g_return_if_fail(GTK_IS_WINDOW(window));
	GtkWidget *old = g_object_get_data(G_OBJECT(window), "dtk-titlebar");
	if (old == titlebar)
		return;
	if (old) {
		g_object_set_data(G_OBJECT(window), "dtk-titlebar", NULL);
		gtk_widget_unparent(old);
		g_object_unref(old);
	}
	if (titlebar) {
		g_object_ref_sink(titlebar);
		g_object_set_data(G_OBJECT(window), "dtk-titlebar", titlebar);
	}
}
GtkWidget *gtk_window_get_titlebar(GtkWindow *window)
{
	g_return_val_if_fail(GTK_IS_WINDOW(window), NULL);
	return g_object_get_data(G_OBJECT(window), "dtk-titlebar");
}
void gtk_window_set_transient_for(GtkWindow *window, GtkWindow *parent)
{
	g_return_if_fail(GTK_IS_WINDOW(window));
	g_object_set_data(G_OBJECT(window), "dtk-transient-for", parent);
}
GtkWindow *gtk_window_get_transient_for(GtkWindow *window)
{
	g_return_val_if_fail(GTK_IS_WINDOW(window), NULL);
	return g_object_get_data(G_OBJECT(window), "dtk-transient-for");
}
void gtk_window_set_destroy_with_parent(GtkWindow *window, gboolean setting)
{
	g_return_if_fail(GTK_IS_WINDOW(window));
	g_object_set_data(G_OBJECT(window), "dtk-destroy-with-parent",
			  GINT_TO_POINTER(setting != FALSE));
}
gboolean gtk_window_get_destroy_with_parent(GtkWindow *window)
{
	g_return_val_if_fail(GTK_IS_WINDOW(window), FALSE);
	return GPOINTER_TO_INT(g_object_get_data(G_OBJECT(window), "dtk-destroy-with-parent")) != 0;
}
void gtk_window_set_default_widget(GtkWindow *window, GtkWidget *default_widget)
{
	g_return_if_fail(GTK_IS_WINDOW(window));
	g_object_set_data(G_OBJECT(window), "dtk-default-widget", default_widget);
}
GtkWidget *gtk_window_get_default_widget(GtkWindow *window)
{
	g_return_val_if_fail(GTK_IS_WINDOW(window), NULL);
	return g_object_get_data(G_OBJECT(window), "dtk-default-widget");
}
void gtk_window_set_focus_visible(GtkWindow *window, gboolean setting)
{
	g_return_if_fail(GTK_IS_WINDOW(window));
	GtkWindowPrivate *wp = dtk_window_get_priv(window);
	wp->focus_visible = setting != FALSE;
}
gboolean gtk_window_get_focus_visible(GtkWindow *window)
{
	g_return_val_if_fail(GTK_IS_WINDOW(window), FALSE);
	return dtk_window_get_priv(window)->focus_visible;
}

GListModel *gtk_window_get_toplevels(void)
{
	static GListStore *store;
	if (!store) {
		store = g_list_store_new(GTK_TYPE_WINDOW);
	}
	return G_LIST_MODEL(store);
}

void gtk_search_bar_set_key_capture_widget(GtkSearchBar *bar, GtkWidget *widget)
{
	g_return_if_fail(GTK_IS_SEARCH_BAR(bar));
	g_object_set_data(G_OBJECT(bar), "dtk-key-capture-widget", widget);
}
GtkWidget *gtk_search_bar_get_key_capture_widget(GtkSearchBar *bar)
{
	g_return_val_if_fail(GTK_IS_SEARCH_BAR(bar), NULL);
	return g_object_get_data(G_OBJECT(bar), "dtk-key-capture-widget");
}

void gtk_scrolled_window_set_kinetic_scrolling(GtkScrolledWindow *self, gboolean kinetic)
{
	g_return_if_fail(GTK_IS_SCROLLED_WINDOW(self));
	g_object_set_data(G_OBJECT(self), "dtk-kinetic-scrolling", GINT_TO_POINTER(kinetic != FALSE));
}
gboolean gtk_scrolled_window_get_kinetic_scrolling(GtkScrolledWindow *self)
{
	g_return_val_if_fail(GTK_IS_SCROLLED_WINDOW(self), FALSE);
	return GPOINTER_TO_INT(g_object_get_data(G_OBJECT(self), "dtk-kinetic-scrolling")) != 0;
}

void gtk_list_box_row_set_header(GtkListBoxRow *row, GtkWidget *header)
{
	g_return_if_fail(GTK_IS_LIST_BOX_ROW(row));
	g_object_set_data(G_OBJECT(row), "dtk-row-header", header);
}
GtkWidget *gtk_list_box_row_get_header(GtkListBoxRow *row)
{
	g_return_val_if_fail(GTK_IS_LIST_BOX_ROW(row), NULL);
	return g_object_get_data(G_OBJECT(row), "dtk-row-header");
}
void gtk_list_box_set_header_func(GtkListBox *box, GtkListBoxUpdateHeaderFunc func,
				  gpointer user_data, GDestroyNotify destroy)
{
	g_return_if_fail(GTK_IS_LIST_BOX(box));
	g_object_set_data(G_OBJECT(box), "dtk-header-func", (gpointer)func);
	g_object_set_data(G_OBJECT(box), "dtk-header-data", user_data);
	(void)destroy;
}
void gtk_list_box_invalidate_headers(GtkListBox *box)
{
	g_return_if_fail(GTK_IS_LIST_BOX(box));
	gtk_widget_queue_resize(GTK_WIDGET(box));
}
void gtk_list_box_set_tab_behavior(GtkListBox *box, int behavior)
{
	g_return_if_fail(GTK_IS_LIST_BOX(box));
	g_object_set(box, "tab-behavior", behavior, NULL);
}
int gtk_list_box_get_tab_behavior(GtkListBox *box)
{
	g_return_val_if_fail(GTK_IS_LIST_BOX(box), 0);
	int behavior = 0;
	g_object_get(box, "tab-behavior", &behavior, NULL);
	return behavior;
}

/* Drag actions helper */
GdkDrag *gtk_drag_source_get_drag(GtkDragSource *source);
