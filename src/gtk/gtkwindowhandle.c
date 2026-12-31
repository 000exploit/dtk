/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK GtkWindowHandle — single-child drag handle that starts a toplevel
 * move on pointer drag.
 */
#include "gtk-private.h"
#include "gtk-widgets-private.h"

#include <gtk/gtkwindowhandle.h>

#include <math.h>

struct _GtkWindowHandle {
	GtkWidget parent_instance;
};

typedef struct {
	GtkWidget *child; /* borrowed, owned via parent */
	gboolean dragging;
	double start_x;
	double start_y;
	double start_root_x;
	double start_root_y;
	gint64 last_press_time;
	double last_press_x;
	double last_press_y;
} GtkWindowHandlePrivate;

G_DEFINE_FINAL_TYPE_WITH_PRIVATE(GtkWindowHandle, gtk_window_handle, GTK_TYPE_WIDGET)

typedef enum {
	PROP_WH_0 = 4200,
	PROP_WH_CHILD,
	N_WH_PROPS
} WindowHandleProp;

static GParamSpec *wh_props[N_WH_PROPS];

static GtkWindowHandlePrivate *wh_priv(GtkWindowHandle *self)
{
	return g_type_instance_get_private((GTypeInstance *)self, GTK_TYPE_WINDOW_HANDLE);
}

static void gtk_window_handle_set_property(GObject *object, guint prop_id, const GValue *value,
					   GParamSpec *pspec)
{
	(void)pspec;
	if (prop_id == PROP_WH_CHILD)
		gtk_window_handle_set_child(GTK_WINDOW_HANDLE(object), g_value_get_object(value));
	else
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
}

static void gtk_window_handle_get_property(GObject *object, guint prop_id, GValue *value,
					   GParamSpec *pspec)
{
	(void)pspec;
	if (prop_id == PROP_WH_CHILD)
		g_value_set_object(value, gtk_window_handle_get_child(GTK_WINDOW_HANDLE(object)));
	else
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
}

static void gtk_window_handle_measure(GtkWidget *widget, GtkOrientation orientation,
				      int for_size, int *minimum, int *natural,
				      int *minimum_baseline, int *natural_baseline)
{
	GtkWindowHandle *self = GTK_WINDOW_HANDLE(widget);
	GtkWindowHandlePrivate *priv = wh_priv(self);
	int cmin = 0, cnat = 0, cmin_b = -1, cnat_b = -1;
	if (priv->child)
		gtk_widget_measure(priv->child, orientation, for_size, &cmin, &cnat, &cmin_b,
				   &cnat_b);
	const DtkCssStyle *style = dtk_widget_get_css_style(widget);
	int pad = 0, floor_size = 0;
	if (orientation == GTK_ORIENTATION_HORIZONTAL) {
		pad = style ? style->padding_left + style->padding_right : 0;
		floor_size = style ? style->min_width : 0;
	} else {
		pad = style ? style->padding_top + style->padding_bottom : 0;
		floor_size = style ? style->min_height : 0;
	}
	int min = cmin + pad;
	int nat = cnat + pad;
	if (min < floor_size)
		min = floor_size;
	if (nat < min)
		nat = min;
	*minimum = min;
	*natural = nat;
	if (minimum_baseline)
		*minimum_baseline = cmin_b;
	if (natural_baseline)
		*natural_baseline = cnat_b;
}

static void gtk_window_handle_size_allocate(GtkWidget *widget, int width, int height,
					    int baseline)
{
	GtkWindowHandle *self = GTK_WINDOW_HANDLE(widget);
	GtkWindowHandlePrivate *priv = wh_priv(self);
	if (!priv->child)
		return;
	const DtkCssStyle *style = dtk_widget_get_css_style(widget);
	int pl = style ? style->padding_left : 0;
	int pr = style ? style->padding_right : 0;
	int pt = style ? style->padding_top : 0;
	int pb = style ? style->padding_bottom : 0;
	int w = width - pl - pr;
	int h = height - pt - pb;
	if (w < 0)
		w = 0;
	if (h < 0)
		h = 0;
	dtk_widget_layout_child(widget, priv->child, pl, pt, w, h, baseline);
}

static void gtk_window_handle_snapshot(GtkWidget *widget, GtkSnapshot *snapshot)
{
	dtk_widget_paint_background(widget, snapshot, 0.0f);
	dtk_widget_snapshot_children(widget, snapshot);
}

static gboolean gtk_window_handle_pointer_press(GtkWidget *widget, double x, double y)
{
	if (!gtk_widget_is_sensitive(widget))
		return FALSE;
	if (!gtk_widget_contains(widget, x, y))
		return FALSE;
	GtkWindowHandlePrivate *priv = wh_priv(GTK_WINDOW_HANDLE(widget));
	int root_x = 0, root_y = 0;

	gint64 now = g_get_monotonic_time();
	if (priv->last_press_time > 0 && now - priv->last_press_time <= 400000 &&
	    fabs(x - priv->last_press_x) < 8.0 && fabs(y - priv->last_press_y) < 8.0) {
		priv->last_press_time = 0;
		priv->dragging = FALSE;
		GtkWindow *window = dtk_widget_get_window(widget);
		if (window)
			dtk_window_toggle_maximize(window);
		return TRUE;
	}
	priv->last_press_time = now;
	priv->last_press_x = x;
	priv->last_press_y = y;
	dtk_widget_get_root_offset(widget, &root_x, &root_y);
	priv->dragging = TRUE;
	priv->start_x = x;
	priv->start_y = y;
	priv->start_root_x = (double)root_x + x;
	priv->start_root_y = (double)root_y + y;
	return TRUE;
}

static gboolean gtk_window_handle_pointer_release(GtkWidget *widget, double x, double y)
{
	GtkWindowHandlePrivate *priv = wh_priv(GTK_WINDOW_HANDLE(widget));
	priv->dragging = FALSE;
	return gtk_widget_is_sensitive(widget) && gtk_widget_contains(widget, x, y);
}

static void gtk_window_handle_pointer_cancel(GtkWidget *widget)
{
	wh_priv(GTK_WINDOW_HANDLE(widget))->dragging = FALSE;
}

static gboolean gtk_window_handle_pointer_motion(GtkWidget *widget, double x, double y)
{
	GtkWindowHandlePrivate *priv = wh_priv(GTK_WINDOW_HANDLE(widget));
	if (!priv->dragging)
		return FALSE;
	double dx = x - priv->start_x;
	double dy = y - priv->start_y;
	if (dx * dx + dy * dy < DTK_WIDGET_DRAG_THRESHOLD * DTK_WIDGET_DRAG_THRESHOLD)
		return TRUE;
	priv->dragging = FALSE;
	GtkWindow *window = dtk_widget_get_window(widget);
	if (window) {
		GdkSurface *surface = dtk_window_get_surface(window);
		if (surface && GDK_IS_SURFACE(surface) && !gdk_surface_is_destroyed(surface)) {
			gdk_toplevel_begin_move(GDK_TOPLEVEL(surface), NULL, 1,
						priv->start_root_x, priv->start_root_y, 0);
		}
	}
	return TRUE;
}

static void gtk_window_handle_dispose(GObject *object)
{
	GtkWindowHandlePrivate *priv = wh_priv(GTK_WINDOW_HANDLE(object));
	if (priv->child) {
		GtkWidget *child = priv->child;
		priv->child = NULL;
		gtk_widget_unparent(child);
	}
	G_OBJECT_CLASS(gtk_window_handle_parent_class)->dispose(object);
}

static void gtk_window_handle_class_init(GtkWindowHandleClass *klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS(klass);
	GtkWidgetClass *widget_class = GTK_WIDGET_CLASS(klass);
	object_class->set_property = gtk_window_handle_set_property;
	object_class->get_property = gtk_window_handle_get_property;
	object_class->dispose = gtk_window_handle_dispose;
	widget_class->measure = gtk_window_handle_measure;
	widget_class->size_allocate = gtk_window_handle_size_allocate;
	widget_class->snapshot = gtk_window_handle_snapshot;
	widget_class->pointer_press = gtk_window_handle_pointer_press;
	widget_class->pointer_release = gtk_window_handle_pointer_release;
	widget_class->pointer_motion = gtk_window_handle_pointer_motion;
	widget_class->pointer_cancel = gtk_window_handle_pointer_cancel;
	gtk_widget_class_set_css_name(widget_class, "windowhandle");

	wh_props[PROP_WH_CHILD] =
		g_param_spec_object("child", "Child", "Child widget", GTK_TYPE_WIDGET,
				    G_PARAM_READWRITE);
	g_object_class_install_properties(object_class, N_WH_PROPS, wh_props);
}

static void gtk_window_handle_init(GtkWindowHandle *self)
{
	GtkWindowHandlePrivate *priv = wh_priv(self);
	priv->child = NULL;
	priv->dragging = FALSE;
	priv->start_x = 0;
	priv->start_y = 0;
	priv->start_root_x = 0;
	priv->start_root_y = 0;
}

GtkWidget *gtk_window_handle_new(void)
{
	return g_object_new(GTK_TYPE_WINDOW_HANDLE, NULL);
}

GtkWidget *gtk_window_handle_get_child(GtkWindowHandle *self)
{
	g_return_val_if_fail(GTK_IS_WINDOW_HANDLE(self), NULL);
	return wh_priv(self)->child;
}

void gtk_window_handle_set_child(GtkWindowHandle *self, GtkWidget *child)
{
	g_return_if_fail(GTK_IS_WINDOW_HANDLE(self));
	g_return_if_fail(child == NULL || GTK_IS_WIDGET(child));
	GtkWindowHandlePrivate *priv = wh_priv(self);
	if (priv->child == child)
		return;
	if (priv->child) {
		GtkWidget *old = priv->child;
		priv->child = NULL;
		gtk_widget_unparent(old);
	}
	if (child) {
		gtk_widget_set_parent(child, GTK_WIDGET(self));
		priv->child = child;
	}
	g_object_notify_by_pspec(G_OBJECT(self), wh_props[PROP_WH_CHILD]);
	gtk_widget_queue_resize(GTK_WIDGET(self));
	gtk_widget_queue_draw(GTK_WIDGET(self));
}
