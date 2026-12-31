/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK GtkHeaderBar — compact titlebar container with centered title widget
 * (or fallback window title) and start/end child boxes.
 */
#include "gtk-private.h"
#include "gtk-widgets-private.h"

#include <gtk/gtkheaderbar.h>

#include <math.h>
#include <string.h>

struct _GtkHeaderBar {
	GtkWidget parent_instance;
};

typedef struct {
	GtkWidget *center_box;
	GtkWidget *start_box;
	GtkWidget *end_box;
	GtkWidget *title_widget; /* borrowed, owned via center_box */
	GtkWidget *title_label;  /* owned ref, fallback title */
	GtkWidget *start_controls;
	GtkWidget *end_controls;
	gboolean show_title_buttons;
	char *decoration_layout;
	gboolean use_native_controls;
	gboolean dragging;
	double start_x;
	double start_y;
	double start_root_x;
	double start_root_y;
	gint64 last_press_time;
	double last_press_x;
	double last_press_y;
} GtkHeaderBarPrivate;

G_DEFINE_FINAL_TYPE_WITH_PRIVATE(GtkHeaderBar, gtk_header_bar, GTK_TYPE_WIDGET)

typedef enum {
	PROP_HB_0 = 4600,
	PROP_HB_TITLE_WIDGET,
	PROP_HB_SHOW_TITLE_BUTTONS,
	PROP_HB_DECORATION_LAYOUT,
	PROP_HB_USE_NATIVE,
	N_HB_PROPS
} HeaderBarProp;

static GParamSpec *hb_props[N_HB_PROPS];

static GtkHeaderBarPrivate *hb_priv(GtkHeaderBar *self)
{
	return g_type_instance_get_private((GTypeInstance *)self, GTK_TYPE_HEADER_BAR);
}

static void hb_update_fallback_title(GtkHeaderBar *self)
{
	GtkHeaderBarPrivate *priv = hb_priv(self);
	if (priv->title_widget || !priv->title_label)
		return;
	const char *title = "";
	GtkRoot *root = gtk_widget_get_root(GTK_WIDGET(self));
	if (root && GTK_IS_WINDOW(root)) {
		const char *wt = gtk_window_get_title(GTK_WINDOW(root));
		if (wt)
			title = wt;
	}
	if (g_strcmp0(gtk_label_get_text(GTK_LABEL(priv->title_label)), title) != 0)
		gtk_label_set_text(GTK_LABEL(priv->title_label), title);
}

static void gtk_header_bar_set_property(GObject *object, guint prop_id, const GValue *value,
					GParamSpec *pspec)
{
	GtkHeaderBar *self = GTK_HEADER_BAR(object);
	(void)pspec;
	switch (prop_id) {
	case PROP_HB_TITLE_WIDGET:
		gtk_header_bar_set_title_widget(self, g_value_get_object(value));
		break;
	case PROP_HB_SHOW_TITLE_BUTTONS:
		gtk_header_bar_set_show_title_buttons(self, g_value_get_boolean(value));
		break;
	case PROP_HB_DECORATION_LAYOUT:
		gtk_header_bar_set_decoration_layout(self, g_value_get_string(value));
		break;
	case PROP_HB_USE_NATIVE:
		gtk_header_bar_set_use_native_controls(self, g_value_get_boolean(value));
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
		break;
	}
}

static void gtk_header_bar_get_property(GObject *object, guint prop_id, GValue *value,
					GParamSpec *pspec)
{
	GtkHeaderBar *self = GTK_HEADER_BAR(object);
	GtkHeaderBarPrivate *priv = hb_priv(self);
	(void)pspec;
	switch (prop_id) {
	case PROP_HB_TITLE_WIDGET:
		g_value_set_object(value, priv->title_widget);
		break;
	case PROP_HB_SHOW_TITLE_BUTTONS:
		g_value_set_boolean(value, priv->show_title_buttons);
		break;
	case PROP_HB_DECORATION_LAYOUT:
		g_value_set_string(value, priv->decoration_layout);
		break;
	case PROP_HB_USE_NATIVE:
		g_value_set_boolean(value, priv->use_native_controls);
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
		break;
	}
}

static void hb_update_controls(GtkHeaderBar *self)
{
	GtkHeaderBarPrivate *priv = hb_priv(self);
	if (priv->start_controls)
		gtk_widget_set_visible(priv->start_controls,
				       priv->show_title_buttons &&
					       !gtk_window_controls_get_empty(
						       GTK_WINDOW_CONTROLS(priv->start_controls)));
	if (priv->end_controls)
		gtk_widget_set_visible(priv->end_controls,
				       priv->show_title_buttons &&
					       !gtk_window_controls_get_empty(
						       GTK_WINDOW_CONTROLS(priv->end_controls)));
}

static void gtk_header_bar_measure(GtkWidget *widget, GtkOrientation orientation, int for_size,
				   int *minimum, int *natural, int *minimum_baseline,
				   int *natural_baseline)
{
	GtkHeaderBar *self = GTK_HEADER_BAR(widget);
	GtkHeaderBarPrivate *priv = hb_priv(self);
	hb_update_fallback_title(self);
	hb_update_controls(self);
	int pl = 8, pr = 8, pt = 6, pb = 6;
	dtk_wx_padding(widget, 8, 8, 6, 6, &pl, &pr, &pt, &pb);
	int cmin = 0, cnat = 0, cmin_b = -1, cnat_b = -1;
	if (priv->center_box) {
		int child_for = -1;
		if (for_size >= 0) {
			child_for = for_size - (orientation == GTK_ORIENTATION_HORIZONTAL ?
							pt + pb :
							pl + pr);
			if (child_for < 0)
				child_for = 0;
		}
		gtk_widget_measure(priv->center_box, orientation, child_for, &cmin, &cnat,
				   &cmin_b, &cnat_b);
	}
	int pad = orientation == GTK_ORIENTATION_HORIZONTAL ? pl + pr : pt + pb;
	const DtkCssStyle *style = dtk_widget_get_css_style(widget);
	int floor_size = 0;
	if (style)
		floor_size = orientation == GTK_ORIENTATION_HORIZONTAL ? style->min_width :
									  style->min_height;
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

static void gtk_header_bar_size_allocate(GtkWidget *widget, int width, int height, int baseline)
{
	GtkHeaderBar *self = GTK_HEADER_BAR(widget);
	GtkHeaderBarPrivate *priv = hb_priv(self);
	hb_update_fallback_title(self);
	hb_update_controls(self);
	if (!priv->center_box)
		return;
	int pl = 8, pr = 8, pt = 6, pb = 6;
	dtk_wx_padding(widget, 8, 8, 6, 6, &pl, &pr, &pt, &pb);
	int w = width - pl - pr;
	int h = height - pt - pb;
	if (w < 0)
		w = 0;
	if (h < 0)
		h = 0;
	dtk_widget_layout_child(widget, priv->center_box, pl, pt, w, h, baseline);
}

static void gtk_header_bar_snapshot(GtkWidget *widget, GtkSnapshot *snapshot)
{
	GtkHeaderBar *self = GTK_HEADER_BAR(widget);
	hb_update_fallback_title(self);
	hb_update_controls(self);
	dtk_widget_paint_background(widget, snapshot, 0.0f);
	dtk_widget_snapshot_children(widget, snapshot);
}

static gboolean gtk_header_bar_pointer_press(GtkWidget *widget, double x, double y)
{
	GtkHeaderBarPrivate *priv = hb_priv(GTK_HEADER_BAR(widget));
	int root_x = 0, root_y = 0;

	if (!gtk_widget_is_sensitive(widget) || !gtk_widget_contains(widget, x, y))
		return FALSE;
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

static gboolean gtk_header_bar_pointer_release(GtkWidget *widget, double x, double y)
{
	hb_priv(GTK_HEADER_BAR(widget))->dragging = FALSE;
	return gtk_widget_is_sensitive(widget) && gtk_widget_contains(widget, x, y);
}

static void gtk_header_bar_pointer_cancel(GtkWidget *widget)
{
	hb_priv(GTK_HEADER_BAR(widget))->dragging = FALSE;
}

static gboolean gtk_header_bar_pointer_motion(GtkWidget *widget, double x, double y)
{
	GtkHeaderBarPrivate *priv = hb_priv(GTK_HEADER_BAR(widget));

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
			gdk_toplevel_begin_move(GDK_TOPLEVEL(surface), NULL, GDK_BUTTON_PRIMARY,
						priv->start_root_x, priv->start_root_y, 0);
		}
	}
	return TRUE;
}

static void gtk_header_bar_dispose(GObject *object)
{
	GtkHeaderBar *self = GTK_HEADER_BAR(object);
	GtkHeaderBarPrivate *priv = hb_priv(self);
	if (priv->center_box) {
		GtkWidget *center = priv->center_box;
		priv->center_box = NULL;
		priv->start_box = NULL;
		priv->end_box = NULL;
		priv->title_widget = NULL;
		priv->start_controls = NULL;
		priv->end_controls = NULL;
		gtk_widget_unparent(center);
	}
	if (priv->title_label) {
		g_object_unref(priv->title_label);
		priv->title_label = NULL;
	}
	g_free(priv->decoration_layout);
	priv->decoration_layout = NULL;
	G_OBJECT_CLASS(gtk_header_bar_parent_class)->dispose(object);
}

static void gtk_header_bar_class_init(GtkHeaderBarClass *klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS(klass);
	GtkWidgetClass *widget_class = GTK_WIDGET_CLASS(klass);
	object_class->set_property = gtk_header_bar_set_property;
	object_class->get_property = gtk_header_bar_get_property;
	object_class->dispose = gtk_header_bar_dispose;
	widget_class->measure = gtk_header_bar_measure;
	widget_class->size_allocate = gtk_header_bar_size_allocate;
	widget_class->snapshot = gtk_header_bar_snapshot;
	widget_class->pointer_press = gtk_header_bar_pointer_press;
	widget_class->pointer_release = gtk_header_bar_pointer_release;
	widget_class->pointer_motion = gtk_header_bar_pointer_motion;
	widget_class->pointer_cancel = gtk_header_bar_pointer_cancel;
	gtk_widget_class_set_css_name(widget_class, "headerbar");

	hb_props[PROP_HB_TITLE_WIDGET] =
		g_param_spec_object("title-widget", "Title widget", "Centered title widget",
				    GTK_TYPE_WIDGET, G_PARAM_READWRITE);
	hb_props[PROP_HB_SHOW_TITLE_BUTTONS] =
		g_param_spec_boolean("show-title-buttons", "Show title buttons",
				     "Whether title buttons are shown", TRUE, G_PARAM_READWRITE);
	hb_props[PROP_HB_DECORATION_LAYOUT] =
		g_param_spec_string("decoration-layout", "Decoration layout", "Layout string",
				    NULL, G_PARAM_READWRITE);
	hb_props[PROP_HB_USE_NATIVE] =
		g_param_spec_boolean("use-native-controls", "Use native controls",
				     "Use native window controls", FALSE, G_PARAM_READWRITE);
	g_object_class_install_properties(object_class, N_HB_PROPS, hb_props);
}

static void gtk_header_bar_init(GtkHeaderBar *self)
{
	GtkHeaderBarPrivate *priv = hb_priv(self);
	priv->show_title_buttons = TRUE;
	priv->use_native_controls = FALSE;
	priv->dragging = FALSE;
	gtk_widget_add_css_class(GTK_WIDGET(self), "titlebar");
	priv->center_box = gtk_center_box_new();
	priv->start_box = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
	priv->end_box = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
	gtk_widget_add_css_class(priv->start_box, "start");
	gtk_widget_add_css_class(priv->end_box, "end");
	gtk_widget_set_valign(priv->start_box, GTK_ALIGN_CENTER);
	gtk_widget_set_valign(priv->end_box, GTK_ALIGN_CENTER);
	priv->start_controls = gtk_window_controls_new(GTK_PACK_START);
	priv->end_controls = gtk_window_controls_new(GTK_PACK_END);
	gtk_box_append(GTK_BOX(priv->start_box), priv->start_controls);
	gtk_box_append(GTK_BOX(priv->end_box), priv->end_controls);
	gtk_center_box_set_start_widget(GTK_CENTER_BOX(priv->center_box), priv->start_box);
	gtk_center_box_set_end_widget(GTK_CENTER_BOX(priv->center_box), priv->end_box);
	gtk_widget_set_parent(priv->center_box, GTK_WIDGET(self));
	priv->title_label = gtk_label_new("");
	gtk_widget_add_css_class(priv->title_label, "title");
	gtk_label_set_xalign(GTK_LABEL(priv->title_label), 0.5f);
	gtk_label_set_justify(GTK_LABEL(priv->title_label), GTK_JUSTIFY_CENTER);
	gtk_label_set_ellipsize(GTK_LABEL(priv->title_label), PANGO_ELLIPSIZE_END);
	g_object_ref_sink(priv->title_label);
	gtk_center_box_set_center_widget(GTK_CENTER_BOX(priv->center_box), priv->title_label);
}

GtkWidget *gtk_header_bar_new(void)
{
	return g_object_new(GTK_TYPE_HEADER_BAR, NULL);
}

void gtk_header_bar_set_title_widget(GtkHeaderBar *bar, GtkWidget *title_widget)
{
	g_return_if_fail(GTK_IS_HEADER_BAR(bar));
	GtkHeaderBarPrivate *priv = hb_priv(bar);
	if (priv->title_widget == title_widget)
		return;
	if (priv->title_widget) {
		priv->title_widget = NULL;
		gtk_center_box_set_center_widget(GTK_CENTER_BOX(priv->center_box), NULL);
	}
	if (title_widget) {
		priv->title_widget = title_widget;
		gtk_center_box_set_center_widget(GTK_CENTER_BOX(priv->center_box),
						 title_widget);
	} else {
		hb_update_fallback_title(bar);
		gtk_center_box_set_center_widget(GTK_CENTER_BOX(priv->center_box),
						 priv->title_label);
	}
	g_object_notify_by_pspec(G_OBJECT(bar), hb_props[PROP_HB_TITLE_WIDGET]);
	gtk_widget_queue_resize(GTK_WIDGET(bar));
}

GtkWidget *gtk_header_bar_get_title_widget(GtkHeaderBar *bar)
{
	g_return_val_if_fail(GTK_IS_HEADER_BAR(bar), NULL);
	return hb_priv(bar)->title_widget;
}

void gtk_header_bar_pack_start(GtkHeaderBar *bar, GtkWidget *child)
{
	g_return_if_fail(GTK_IS_HEADER_BAR(bar));
	g_return_if_fail(GTK_IS_WIDGET(child));
	gtk_box_append(GTK_BOX(hb_priv(bar)->start_box), child);
}

void gtk_header_bar_pack_end(GtkHeaderBar *bar, GtkWidget *child)
{
	g_return_if_fail(GTK_IS_HEADER_BAR(bar));
	g_return_if_fail(GTK_IS_WIDGET(child));
	GtkHeaderBarPrivate *priv = hb_priv(bar);
	if (priv->end_controls && gtk_widget_get_parent(priv->end_controls) == priv->end_box)
		gtk_widget_insert_before(child, priv->end_box, priv->end_controls);
	else
		gtk_box_append(GTK_BOX(priv->end_box), child);
}

void gtk_header_bar_remove(GtkHeaderBar *bar, GtkWidget *child)
{
	g_return_if_fail(GTK_IS_HEADER_BAR(bar));
	if (!child)
		return;
	GtkHeaderBarPrivate *priv = hb_priv(bar);
	if (priv->title_widget == child) {
		gtk_header_bar_set_title_widget(bar, NULL);
		return;
	}
	if (gtk_widget_get_parent(child) == priv->start_box)
		gtk_box_remove(GTK_BOX(priv->start_box), child);
	else if (gtk_widget_get_parent(child) == priv->end_box)
		gtk_box_remove(GTK_BOX(priv->end_box), child);
}

gboolean gtk_header_bar_get_show_title_buttons(GtkHeaderBar *bar)
{
	g_return_val_if_fail(GTK_IS_HEADER_BAR(bar), FALSE);
	return hb_priv(bar)->show_title_buttons;
}

void gtk_header_bar_set_show_title_buttons(GtkHeaderBar *bar, gboolean setting)
{
	g_return_if_fail(GTK_IS_HEADER_BAR(bar));
	GtkHeaderBarPrivate *priv = hb_priv(bar);
	setting = setting != FALSE;
	if (priv->show_title_buttons == setting)
		return;
	priv->show_title_buttons = setting;
	hb_update_controls(bar);
	g_object_notify_by_pspec(G_OBJECT(bar), hb_props[PROP_HB_SHOW_TITLE_BUTTONS]);
	gtk_widget_queue_resize(GTK_WIDGET(bar));
	gtk_widget_queue_draw(GTK_WIDGET(bar));
}

void gtk_header_bar_set_decoration_layout(GtkHeaderBar *bar, const char *layout)
{
	g_return_if_fail(GTK_IS_HEADER_BAR(bar));
	GtkHeaderBarPrivate *priv = hb_priv(bar);
	if (g_strcmp0(priv->decoration_layout, layout) == 0)
		return;
	g_free(priv->decoration_layout);
	priv->decoration_layout = g_strdup(layout);
	if (priv->start_controls)
		gtk_window_controls_set_decoration_layout(
			GTK_WINDOW_CONTROLS(priv->start_controls), layout);
	if (priv->end_controls)
		gtk_window_controls_set_decoration_layout(
			GTK_WINDOW_CONTROLS(priv->end_controls), layout);
	hb_update_controls(bar);
	g_object_notify_by_pspec(G_OBJECT(bar), hb_props[PROP_HB_DECORATION_LAYOUT]);
	gtk_widget_queue_resize(GTK_WIDGET(bar));
	gtk_widget_queue_draw(GTK_WIDGET(bar));
}

const char *gtk_header_bar_get_decoration_layout(GtkHeaderBar *bar)
{
	g_return_val_if_fail(GTK_IS_HEADER_BAR(bar), NULL);
	return hb_priv(bar)->decoration_layout;
}

gboolean gtk_header_bar_get_use_native_controls(GtkHeaderBar *bar)
{
	g_return_val_if_fail(GTK_IS_HEADER_BAR(bar), FALSE);
	return hb_priv(bar)->use_native_controls;
}

void gtk_header_bar_set_use_native_controls(GtkHeaderBar *bar, gboolean setting)
{
	g_return_if_fail(GTK_IS_HEADER_BAR(bar));
	GtkHeaderBarPrivate *priv = hb_priv(bar);
	setting = setting != FALSE;
	if (priv->use_native_controls == setting)
		return;
	priv->use_native_controls = setting;
	g_object_notify_by_pspec(G_OBJECT(bar), hb_props[PROP_HB_USE_NATIVE]);
}
