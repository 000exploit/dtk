/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK GtkDragSource / GtkDropTarget — controllers and signal surface
 * compatible with GTK 4.24. Platform drag transport is not implemented;
 * controllers attach cleanly and expose properties/signals for app code.
 */
#include "gtk-private.h"
#include <gtk/gtkdragsource.h>
#include <gtk/gtkdroptarget.h>

#include <string.h>

/* ------------------------------------------------------------------ */
/* GtkDragSource                                                       */
/* ------------------------------------------------------------------ */

struct _GtkDragSource {
	GtkGestureSingle parent_instance;
	GdkContentProvider *content;
	GdkDragAction actions;
	GdkPaintable *paintable;
	int hot_x;
	int hot_y;
	GdkDrag *drag; /* borrowed/inert without platform DnD */
};

enum {
	DS_PROP_0,
	DS_PROP_CONTENT,
	DS_PROP_ACTIONS,
	DS_N_PROPS
};
static GParamSpec *ds_props[DS_N_PROPS];

enum { DS_SIG_PREPARE, DS_SIG_DRAG_BEGIN, DS_SIG_DRAG_END, DS_SIG_DRAG_CANCEL, DS_N_SIGNALS };
static guint ds_signals[DS_N_SIGNALS];

G_DEFINE_FINAL_TYPE(GtkDragSource, gtk_drag_source, GTK_TYPE_GESTURE_SINGLE)

static void gtk_drag_source_finalize(GObject *object)
{
	GtkDragSource *self = GTK_DRAG_SOURCE(object);
	if (self->content)
		g_object_unref(self->content);
	if (self->paintable)
		g_object_unref(self->paintable);
	G_OBJECT_CLASS(gtk_drag_source_parent_class)->finalize(object);
}

static void gtk_drag_source_set_property(GObject *object, guint prop_id,
					 const GValue *value, GParamSpec *pspec)
{
	(void)pspec;
	GtkDragSource *self = GTK_DRAG_SOURCE(object);
	switch (prop_id) {
	case DS_PROP_CONTENT:
		gtk_drag_source_set_content(self, g_value_get_object(value));
		break;
	case DS_PROP_ACTIONS:
		gtk_drag_source_set_actions(self, g_value_get_flags(value));
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
		break;
	}
}

static void gtk_drag_source_get_property(GObject *object, guint prop_id, GValue *value,
					 GParamSpec *pspec)
{
	(void)pspec;
	GtkDragSource *self = GTK_DRAG_SOURCE(object);
	switch (prop_id) {
	case DS_PROP_CONTENT:
		g_value_set_object(value, self->content);
		break;
	case DS_PROP_ACTIONS:
		g_value_set_flags(value, self->actions);
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
		break;
	}
}

static void gtk_drag_source_class_init(GtkDragSourceClass *klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS(klass);
	object_class->finalize = gtk_drag_source_finalize;
	object_class->set_property = gtk_drag_source_set_property;
	object_class->get_property = gtk_drag_source_get_property;

	ds_props[DS_PROP_CONTENT] = g_param_spec_object(
		"content", "Content", "The content provider", GDK_TYPE_CONTENT_PROVIDER,
		G_PARAM_READWRITE);
	ds_props[DS_PROP_ACTIONS] = g_param_spec_flags(
		"actions", "Actions", "The actions to offer", GDK_TYPE_DRAG_ACTION,
		GDK_ACTION_COPY, G_PARAM_READWRITE);
	g_object_class_install_properties(object_class, DS_N_PROPS, ds_props);

	ds_signals[DS_SIG_PREPARE] = g_signal_new(
		"prepare", GTK_TYPE_DRAG_SOURCE, G_SIGNAL_RUN_LAST, 0, NULL, NULL, NULL,
		GDK_TYPE_CONTENT_PROVIDER, 2, G_TYPE_DOUBLE, G_TYPE_DOUBLE);
	ds_signals[DS_SIG_DRAG_BEGIN] = g_signal_new(
		"drag-begin", GTK_TYPE_DRAG_SOURCE, G_SIGNAL_RUN_LAST, 0, NULL, NULL, NULL,
		G_TYPE_NONE, 1, G_TYPE_POINTER);
	ds_signals[DS_SIG_DRAG_END] = g_signal_new(
		"drag-end", GTK_TYPE_DRAG_SOURCE, G_SIGNAL_RUN_LAST, 0, NULL, NULL, NULL,
		G_TYPE_NONE, 2, G_TYPE_POINTER, G_TYPE_BOOLEAN);
	ds_signals[DS_SIG_DRAG_CANCEL] = g_signal_new(
		"drag-cancel", GTK_TYPE_DRAG_SOURCE, G_SIGNAL_RUN_LAST, 0, NULL, NULL, NULL,
		G_TYPE_BOOLEAN, 2, G_TYPE_POINTER, G_TYPE_INT);
}

static void gtk_drag_source_init(GtkDragSource *self)
{
	self->content = NULL;
	self->actions = GDK_ACTION_COPY;
	self->paintable = NULL;
	self->hot_x = 0;
	self->hot_y = 0;
	self->drag = NULL;
}

GtkDragSource *gtk_drag_source_new(void)
{
	return g_object_new(GTK_TYPE_DRAG_SOURCE, NULL);
}

void gtk_drag_source_set_content(GtkDragSource *source, GdkContentProvider *content)
{
	g_return_if_fail(GTK_IS_DRAG_SOURCE(source));
	if (source->content == content)
		return;
	if (content)
		g_object_ref(content);
	if (source->content)
		g_object_unref(source->content);
	source->content = content;
	g_object_notify_by_pspec(G_OBJECT(source), ds_props[DS_PROP_CONTENT]);
}

GdkContentProvider *gtk_drag_source_get_content(GtkDragSource *source)
{
	g_return_val_if_fail(GTK_IS_DRAG_SOURCE(source), NULL);
	return source->content;
}

void gtk_drag_source_set_actions(GtkDragSource *source, GdkDragAction actions)
{
	g_return_if_fail(GTK_IS_DRAG_SOURCE(source));
	if (source->actions == actions)
		return;
	source->actions = actions;
	g_object_notify_by_pspec(G_OBJECT(source), ds_props[DS_PROP_ACTIONS]);
}

GdkDragAction gtk_drag_source_get_actions(GtkDragSource *source)
{
	g_return_val_if_fail(GTK_IS_DRAG_SOURCE(source), GDK_ACTION_NONE);
	return source->actions;
}

void gtk_drag_source_set_icon(GtkDragSource *source, GdkPaintable *paintable, int hot_x,
			      int hot_y)
{
	g_return_if_fail(GTK_IS_DRAG_SOURCE(source));
	if (paintable)
		g_object_ref(paintable);
	if (source->paintable)
		g_object_unref(source->paintable);
	source->paintable = paintable;
	source->hot_x = hot_x;
	source->hot_y = hot_y;
}

void gtk_drag_source_drag_cancel(GtkDragSource *source)
{
	g_return_if_fail(GTK_IS_DRAG_SOURCE(source));
	source->drag = NULL;
}

GdkDrag *gtk_drag_source_get_drag(GtkDragSource *source)
{
	g_return_val_if_fail(GTK_IS_DRAG_SOURCE(source), NULL);
	return source->drag;
}

gboolean gtk_drag_check_threshold(GtkWidget *widget, int start_x, int start_y,
				  int current_x, int current_y)
{
	(void)widget;
	int dx = current_x - start_x;
	int dy = current_y - start_y;
	return dx * dx + dy * dy > 8 * 8;
}

/* ------------------------------------------------------------------ */
/* GtkDropTarget                                                       */
/* ------------------------------------------------------------------ */

struct _GtkDropTarget {
	GtkEventController parent_instance;
	GdkContentFormats *formats;
	GdkDragAction actions;
	gboolean preload;
	GType *gtypes;
	gsize n_gtypes;
	GValue value;
	GdkDrop *drop;
};

enum {
	DT_PROP_0,
	DT_PROP_ACTIONS,
	DT_PROP_PRELOAD,
	DT_N_PROPS
};
static GParamSpec *dt_props[DT_N_PROPS];

enum {
	DT_SIG_ACCEPT,
	DT_SIG_ENTER,
	DT_SIG_MOTION,
	DT_SIG_LEAVE,
	DT_SIG_DROP,
	DT_N_SIGNALS
};
static guint dt_signals[DT_N_SIGNALS];

G_DEFINE_FINAL_TYPE(GtkDropTarget, gtk_drop_target, GTK_TYPE_EVENT_CONTROLLER)

static void gtk_drop_target_finalize(GObject *object)
{
	GtkDropTarget *self = GTK_DROP_TARGET(object);
	if (self->formats)
		gdk_content_formats_unref(self->formats);
	g_free(self->gtypes);
	if (G_IS_VALUE(&self->value))
		g_value_unset(&self->value);
	G_OBJECT_CLASS(gtk_drop_target_parent_class)->finalize(object);
}

static void gtk_drop_target_set_property(GObject *object, guint prop_id,
					 const GValue *value, GParamSpec *pspec)
{
	(void)pspec;
	GtkDropTarget *self = GTK_DROP_TARGET(object);
	switch (prop_id) {
	case DT_PROP_ACTIONS:
		gtk_drop_target_set_actions(self, g_value_get_flags(value));
		break;
	case DT_PROP_PRELOAD:
		gtk_drop_target_set_preload(self, g_value_get_boolean(value));
		break;
	case 99: /* construct-only formats boxed compatibility property */
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
		break;
	}
}

static void gtk_drop_target_get_property(GObject *object, guint prop_id, GValue *value,
					 GParamSpec *pspec)
{
	(void)pspec;
	GtkDropTarget *self = GTK_DROP_TARGET(object);
	switch (prop_id) {
	case DT_PROP_ACTIONS:
		g_value_set_flags(value, self->actions);
		break;
	case DT_PROP_PRELOAD:
		g_value_set_boolean(value, self->preload);
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
		break;
	}
}

static void gtk_drop_target_class_init(GtkDropTargetClass *klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS(klass);
	object_class->finalize = gtk_drop_target_finalize;
	object_class->set_property = gtk_drop_target_set_property;
	object_class->get_property = gtk_drop_target_get_property;

	dt_props[DT_PROP_ACTIONS] = g_param_spec_flags(
		"actions", "Actions", "The actions to accept", GDK_TYPE_DRAG_ACTION,
		GDK_ACTION_COPY, G_PARAM_READWRITE);
	dt_props[DT_PROP_PRELOAD] = g_param_spec_boolean(
		"preload", "Preload", "Whether to preload drop data", FALSE, G_PARAM_READWRITE);
	g_object_class_install_properties(object_class, DT_N_PROPS, dt_props);

	dt_signals[DT_SIG_ACCEPT] = g_signal_new(
		"accept", GTK_TYPE_DROP_TARGET, G_SIGNAL_RUN_LAST, 0, NULL, NULL, NULL,
		G_TYPE_BOOLEAN, 1, G_TYPE_POINTER);
	dt_signals[DT_SIG_ENTER] = g_signal_new(
		"enter", GTK_TYPE_DROP_TARGET, G_SIGNAL_RUN_LAST, 0, NULL, NULL, NULL,
		G_TYPE_UINT, 2, G_TYPE_DOUBLE, G_TYPE_DOUBLE);
	dt_signals[DT_SIG_MOTION] = g_signal_new(
		"motion", GTK_TYPE_DROP_TARGET, G_SIGNAL_RUN_LAST, 0, NULL, NULL, NULL,
		G_TYPE_UINT, 2, G_TYPE_DOUBLE, G_TYPE_DOUBLE);
	dt_signals[DT_SIG_LEAVE] = g_signal_new(
		"leave", GTK_TYPE_DROP_TARGET, G_SIGNAL_RUN_LAST, 0, NULL, NULL, NULL,
		G_TYPE_NONE, 0);
	dt_signals[DT_SIG_DROP] = g_signal_new(
		"drop", GTK_TYPE_DROP_TARGET, G_SIGNAL_RUN_LAST, 0, NULL, NULL, NULL,
		G_TYPE_BOOLEAN, 3, G_TYPE_POINTER, G_TYPE_DOUBLE, G_TYPE_DOUBLE);
}

static void gtk_drop_target_init(GtkDropTarget *self)
{
	self->formats = NULL;
	self->actions = GDK_ACTION_COPY;
	self->preload = FALSE;
	self->gtypes = NULL;
	self->n_gtypes = 0;
	memset(&self->value, 0, sizeof(self->value));
	self->drop = NULL;
}

GtkDropTarget *gtk_drop_target_new(GType type, GdkDragAction actions)
{
	GtkDropTarget *self = g_object_new(GTK_TYPE_DROP_TARGET, NULL);
	self->actions = actions;
	if (type != G_TYPE_INVALID)
		gtk_drop_target_set_gtypes(self, &type, 1);
	else
		self->formats = gdk_content_formats_new(NULL, 0);
	return self;
}

void gtk_drop_target_set_gtypes(GtkDropTarget *self, GType *types, gsize n_types)
{
	g_return_if_fail(GTK_IS_DROP_TARGET(self));
	g_free(self->gtypes);
	self->gtypes = NULL;
	self->n_gtypes = 0;
	if (self->formats) {
		gdk_content_formats_unref(self->formats);
		self->formats = NULL;
	}
	if (!types || n_types == 0) {
		self->formats = gdk_content_formats_new(NULL, 0);
		return;
	}
	self->gtypes = g_new(GType, n_types);
	memcpy(self->gtypes, types, n_types * sizeof(GType));
	self->n_gtypes = n_types;
	self->formats = gdk_content_formats_new_for_gtype(types[0]);
}

const GType *gtk_drop_target_get_gtypes(GtkDropTarget *self, gsize *n_types)
{
	g_return_val_if_fail(GTK_IS_DROP_TARGET(self), NULL);
	if (n_types)
		*n_types = self->n_gtypes;
	return self->gtypes;
}

GdkContentFormats *gtk_drop_target_get_formats(GtkDropTarget *self)
{
	g_return_val_if_fail(GTK_IS_DROP_TARGET(self), NULL);
	return self->formats;
}

void gtk_drop_target_set_actions(GtkDropTarget *self, GdkDragAction actions)
{
	g_return_if_fail(GTK_IS_DROP_TARGET(self));
	if (self->actions == actions)
		return;
	self->actions = actions;
	g_object_notify_by_pspec(G_OBJECT(self), dt_props[DT_PROP_ACTIONS]);
}

GdkDragAction gtk_drop_target_get_actions(GtkDropTarget *self)
{
	g_return_val_if_fail(GTK_IS_DROP_TARGET(self), GDK_ACTION_NONE);
	return self->actions;
}

void gtk_drop_target_set_preload(GtkDropTarget *self, gboolean preload)
{
	g_return_if_fail(GTK_IS_DROP_TARGET(self));
	preload = preload != FALSE;
	if (self->preload == preload)
		return;
	self->preload = preload;
	g_object_notify_by_pspec(G_OBJECT(self), dt_props[DT_PROP_PRELOAD]);
}

gboolean gtk_drop_target_get_preload(GtkDropTarget *self)
{
	g_return_val_if_fail(GTK_IS_DROP_TARGET(self), FALSE);
	return self->preload;
}

GdkDrop *gtk_drop_target_get_current_drop(GtkDropTarget *self)
{
	g_return_val_if_fail(GTK_IS_DROP_TARGET(self), NULL);
	return self->drop;
}

GdkDrop *gtk_drop_target_get_drop(GtkDropTarget *self)
{
	return gtk_drop_target_get_current_drop(self);
}

const GValue *gtk_drop_target_get_value(GtkDropTarget *self)
{
	g_return_val_if_fail(GTK_IS_DROP_TARGET(self), NULL);
	return G_IS_VALUE(&self->value) ? &self->value : NULL;
}

void gtk_drop_target_reject(GtkDropTarget *self)
{
	g_return_if_fail(GTK_IS_DROP_TARGET(self));
}
