/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK GtkWindowControls — close/minimize/maximize buttons parsed from a
 * decoration layout string for one side of a titlebar.  Each control is a
 * regular GtkButton with a symbolic GtkImage child so hover/active/focus
 * states, tooltips and actions follow the Adwaita stylesheet and upstream
 * GtkWindowControls semantics.
 */
#include "gtk-private.h"
#include "gtk-widgets-private.h"

#include <gtk/gtkwindowcontrols.h>

#include <string.h>

enum {
	WC_CONTROL_MINIMIZE = 0,
	WC_CONTROL_MAXIMIZE,
	WC_CONTROL_CLOSE
};

struct _GtkWindowControls {
	GtkWidget parent_instance;
};

typedef struct {
	GtkPackType side;
	char *decoration_layout;
	gboolean use_native_controls;
	gboolean empty;
	GPtrArray *children; /* GtkWidget* owned via parent */
	char *signature;
} GtkWindowControlsPrivate;

G_DEFINE_FINAL_TYPE_WITH_PRIVATE(GtkWindowControls, gtk_window_controls, GTK_TYPE_WIDGET)

typedef enum {
	PROP_WC_0 = 4400,
	PROP_WC_SIDE,
	PROP_WC_LAYOUT,
	PROP_WC_USE_NATIVE,
	PROP_WC_EMPTY,
	N_WC_PROPS
} WindowControlsProp;

static GParamSpec *wc_props[N_WC_PROPS];

static GtkWindowControlsPrivate *wc_priv(GtkWindowControls *self)
{
	return g_type_instance_get_private((GTypeInstance *)self, GTK_TYPE_WINDOW_CONTROLS);
}

static char *wc_layout_half(GtkWindowControls *self)
{
	GtkWindowControlsPrivate *priv = wc_priv(self);
	const char *layout = priv->decoration_layout ? priv->decoration_layout : ":close";
	const char *colon = strchr(layout, ':');
	if (!colon)
		return g_strdup(layout);
	if (priv->side == GTK_PACK_START)
		return g_strndup(layout, (gsize)(colon - layout));
	return g_strdup(colon + 1);
}

static int wc_collect_controls(GtkWindowControls *self, int types[8])
{
	GtkRoot *root = gtk_widget_get_root(GTK_WIDGET(self));
	if (!root || !GTK_IS_WINDOW(root))
		return 0;
	GtkWindow *window = GTK_WINDOW(root);
	gboolean sovereign = !gtk_window_get_modal(window);
	gboolean resizable = gtk_window_get_resizable(window);
	gboolean deletable = gtk_window_get_deletable(window);
	char *half = wc_layout_half(self);
	char **tokens = g_strsplit(half ? half : "", ",", -1);
	int count = 0;
	for (int i = 0; tokens && tokens[i] && count < 8; i++) {
		char *tok = tokens[i];
		while (*tok == ' ' || *tok == '\t')
			tok++;
		char *end = tok + strlen(tok);
		while (end > tok && (end[-1] == ' ' || end[-1] == '\t'))
			end--;
		*end = '\0';
		if (strcmp(tok, "minimize") == 0 && sovereign)
			types[count++] = WC_CONTROL_MINIMIZE;
		else if (strcmp(tok, "maximize") == 0 && sovereign && resizable)
			types[count++] = WC_CONTROL_MAXIMIZE;
		else if (strcmp(tok, "close") == 0 && deletable)
			types[count++] = WC_CONTROL_CLOSE;
	}
	g_strfreev(tokens);
	g_free(half);
	return count;
}

static char *wc_build_signature(GtkWindowControls *self)
{
	GtkRoot *root = gtk_widget_get_root(GTK_WIDGET(self));
	if (!root || !GTK_IS_WINDOW(root))
		return g_strdup("empty");
	GtkWindow *window = GTK_WINDOW(root);
	int types[8];
	int count = wc_collect_controls(self, types);
	GString *sig = g_string_new(NULL);
	g_string_append_printf(sig, "%d:%d:%d:%d:%d:%d:",
			       (int)wc_priv(self)->side, count,
			       gtk_window_is_maximized(window), gtk_window_get_resizable(window),
			       gtk_window_get_deletable(window), gtk_window_get_modal(window));
	for (int i = 0; i < count; i++)
		g_string_append_printf(sig, "%d,", types[i]);
	return g_string_free(sig, FALSE);
}

static void wc_update_classes(GtkWindowControls *self)
{
	GtkWindowControlsPrivate *priv = wc_priv(self);
	if (priv->side == GTK_PACK_START) {
		gtk_widget_add_css_class(GTK_WIDGET(self), "start");
		gtk_widget_remove_css_class(GTK_WIDGET(self), "end");
	} else {
		gtk_widget_add_css_class(GTK_WIDGET(self), "end");
		gtk_widget_remove_css_class(GTK_WIDGET(self), "start");
	}
}

static void wc_clear_children(GtkWindowControls *self)
{
	GtkWindowControlsPrivate *priv = wc_priv(self);
	if (!priv->children)
		return;
	for (guint i = 0; i < priv->children->len; i++) {
		GtkWidget *child = g_ptr_array_index(priv->children, i);
		if (child && gtk_widget_get_parent(child) == GTK_WIDGET(self))
			gtk_widget_unparent(child);
	}
	g_ptr_array_set_size(priv->children, 0);
}

static GtkWidget *wc_make_button(GtkWindowControls *self, int type, gboolean maximized)
{
	(void)self;
	const char *css_class = NULL;
	const char *icon_name = NULL;
	const char *action = NULL;
	const char *tooltip = NULL;
	const char *label = NULL;
	switch (type) {
	case WC_CONTROL_MINIMIZE:
		css_class = "minimize";
		icon_name = "window-minimize-symbolic";
		action = "window.minimize";
		tooltip = "Minimize";
		label = "Minimize";
		break;
	case WC_CONTROL_MAXIMIZE:
		css_class = "maximize";
		icon_name = maximized ? "window-restore-symbolic" : "window-maximize-symbolic";
		action = "window.toggle-maximized";
		tooltip = maximized ? "Restore" : "Maximize";
		label = tooltip;
		break;
	case WC_CONTROL_CLOSE:
	default:
		css_class = "close";
		icon_name = "window-close-symbolic";
		action = "window.close";
		tooltip = "Close";
		label = "Close";
		break;
	}
	GtkWidget *button = gtk_button_new_from_icon_name(icon_name);
	gtk_widget_add_css_class(button, css_class);
	gtk_widget_add_css_class(button, "windowcontrol-button");
	gtk_widget_set_can_focus(button, FALSE);
	gtk_widget_set_valign(button, GTK_ALIGN_CENTER);
	gtk_widget_set_halign(button, GTK_ALIGN_CENTER);
	gtk_widget_set_tooltip_text(button, tooltip);
	gtk_widget_set_accessible_role(button, GTK_ACCESSIBLE_ROLE_BUTTON);
	gtk_accessible_update_property(GTK_ACCESSIBLE(button),
				       GTK_ACCESSIBLE_PROPERTY_LABEL, label, -1);
	gtk_actionable_set_action_name(GTK_ACTIONABLE(button), action);
	GtkWidget *image = gtk_button_get_child(GTK_BUTTON(button));
	if (image) {
		gtk_widget_set_can_target(image, FALSE);
		gtk_widget_set_accessible_role(image, GTK_ACCESSIBLE_ROLE_PRESENTATION);
	}
	return button;
}

static void wc_set_empty(GtkWindowControls *self, gboolean empty)
{
	GtkWindowControlsPrivate *priv = wc_priv(self);
	if (priv->empty == empty)
		return;
	priv->empty = empty;
	if (empty)
		gtk_widget_add_css_class(GTK_WIDGET(self), "empty");
	else
		gtk_widget_remove_css_class(GTK_WIDGET(self), "empty");
	if (wc_props[PROP_WC_EMPTY])
		g_object_notify_by_pspec(G_OBJECT(self), wc_props[PROP_WC_EMPTY]);
}

static void wc_sync_children(GtkWindowControls *self)
{
	GtkWindowControlsPrivate *priv = wc_priv(self);
	char *signature = wc_build_signature(self);
	if (priv->signature && g_strcmp0(priv->signature, signature) == 0) {
		g_free(signature);
		return;
	}
	g_free(priv->signature);
	priv->signature = signature;

	wc_clear_children(self);
	int types[8];
	int count = wc_collect_controls(self, types);
	GtkRoot *root = gtk_widget_get_root(GTK_WIDGET(self));
	gboolean maximized = root && GTK_IS_WINDOW(root) &&
			     gtk_window_is_maximized(GTK_WINDOW(root));
	for (int i = 0; i < count; i++) {
		GtkWidget *button = wc_make_button(self, types[i], maximized);
		gtk_widget_set_parent(button, GTK_WIDGET(self));
		g_ptr_array_add(priv->children, button);
	}
	wc_set_empty(self, count == 0);
}

static void wc_measure_dimensions(GtkWindowControls *self, GtkOrientation orientation,
				  int for_size, int *minimum, int *natural)
{
	GtkWindowControlsPrivate *priv = wc_priv(self);
	const DtkCssStyle *css = dtk_widget_get_css_style(GTK_WIDGET(self));
	int pad_h = css->padding_left + css->padding_right +
		    dtk_css_border_left(css) + dtk_css_border_right(css);
	int pad_v = css->padding_top + css->padding_bottom +
		    dtk_css_border_top(css) + dtk_css_border_bottom(css);
	int n = priv->children ? (int)priv->children->len : 0;
	int spacing = css->border_spacing_x;
	int sum_min = 0, sum_nat = 0, max_min = 0, max_nat = 0;
	int child_for = -1;
	if (for_size >= 0) {
		int opposite = orientation == GTK_ORIENTATION_HORIZONTAL ? pad_v : pad_h;
		child_for = for_size - opposite;
		if (child_for < 0)
			child_for = 0;
	}
	for (int i = 0; i < n; i++) {
		GtkWidget *child = g_ptr_array_index(priv->children, i);
		if (!gtk_widget_should_layout(child))
			continue;
		int cmin = 0, cnat = 0;
		gtk_widget_measure(child, orientation, child_for, &cmin, &cnat, NULL, NULL);
		if (cmin > max_min)
			max_min = cmin;
		if (cnat > max_nat)
			max_nat = cnat;
		sum_min += cmin;
		sum_nat += cnat;
	}
	int min, nat;
	if (orientation == GTK_ORIENTATION_HORIZONTAL) {
		min = sum_min + spacing * (n > 0 ? n - 1 : 0) + pad_h;
		nat = sum_nat + spacing * (n > 0 ? n - 1 : 0) + pad_h;
		if (min < css->min_width)
			min = css->min_width;
	} else {
		min = (n > 0 ? max_min : 0) + pad_v;
		nat = (n > 0 ? max_nat : 0) + pad_v;
		if (min < css->min_height)
			min = css->min_height;
	}
	if (nat < min)
		nat = min;
	*minimum = min;
	*natural = nat;
}

static void gtk_window_controls_measure(GtkWidget *widget, GtkOrientation orientation,
					int for_size, int *minimum, int *natural,
					int *minimum_baseline, int *natural_baseline)
{
	GtkWindowControls *self = GTK_WINDOW_CONTROLS(widget);
	wc_sync_children(self);
	wc_measure_dimensions(self, orientation, for_size, minimum, natural);
	if (minimum_baseline)
		*minimum_baseline = -1;
	if (natural_baseline)
		*natural_baseline = -1;
}

static void gtk_window_controls_size_allocate(GtkWidget *widget, int width, int height,
					      int baseline)
{
	(void)baseline;
	GtkWindowControls *self = GTK_WINDOW_CONTROLS(widget);
	wc_sync_children(self);
	GtkWindowControlsPrivate *priv = wc_priv(self);
	const DtkCssStyle *css = dtk_widget_get_css_style(widget);
	int pad_l = css->padding_left + dtk_css_border_left(css);
	int pad_r = css->padding_right + dtk_css_border_right(css);
	int pad_t = css->padding_top + dtk_css_border_top(css);
	int pad_b = css->padding_bottom + dtk_css_border_bottom(css);
	int inner_w = width - pad_l - pad_r;
	int inner_h = height - pad_t - pad_b;
	if (inner_w < 0)
		inner_w = 0;
	if (inner_h < 0)
		inner_h = 0;
	int n = priv->children ? (int)priv->children->len : 0;
	if (n == 0)
		return;
	int spacing = css->border_spacing_x;
	gboolean rtl = gtk_widget_get_direction(widget) == GTK_TEXT_DIR_RTL;
	int cursor = rtl ? pad_l + inner_w : pad_l;
	int right_cursor = pad_l + inner_w;
	for (int i = 0; i < n; i++) {
		GtkWidget *child = g_ptr_array_index(priv->children, i);
		if (!gtk_widget_should_layout(child))
			continue;
		int min_w = 0, nat_w = 0, min_h = 0, nat_h = 0;
		gtk_widget_measure(child, GTK_ORIENTATION_HORIZONTAL, inner_h, &min_w,
				   &nat_w, NULL, NULL);
		gtk_widget_measure(child, GTK_ORIENTATION_VERTICAL, nat_w, &min_h, &nat_h,
				   NULL, NULL);
		int cw = nat_w;
		if (cw > inner_w) {
			cw = min_w < inner_w ? inner_w : min_w;
			if (cw > inner_w)
				cw = inner_w;
		}
		int ch = nat_h;
		if (ch > inner_h)
			ch = min_h < inner_h ? inner_h : min_h;
		if (ch > inner_h)
			ch = inner_h;
		int y = pad_t + (inner_h - ch) / 2;
		int x;
		if (rtl) {
			x = right_cursor - cw;
			right_cursor = x - spacing;
		} else {
			x = cursor;
			cursor += cw + spacing;
		}
		dtk_widget_layout_child(widget, child, x, y, cw, ch, -1);
	}
}

static void gtk_window_controls_snapshot(GtkWidget *widget, GtkSnapshot *snapshot)
{
	GtkWindowControls *self = GTK_WINDOW_CONTROLS(widget);
	wc_sync_children(self);
	dtk_widget_paint_background(widget, snapshot, 0.0f);
	dtk_widget_snapshot_children(widget, snapshot);
}

static void gtk_window_controls_get_property(GObject *object, guint prop_id, GValue *value,
					     GParamSpec *pspec)
{
	GtkWindowControls *self = GTK_WINDOW_CONTROLS(object);
	GtkWindowControlsPrivate *priv = wc_priv(self);
	(void)pspec;
	switch (prop_id) {
	case PROP_WC_SIDE:
		g_value_set_enum(value, (int)priv->side);
		break;
	case PROP_WC_LAYOUT:
		g_value_set_string(value, priv->decoration_layout);
		break;
	case PROP_WC_USE_NATIVE:
		g_value_set_boolean(value, priv->use_native_controls);
		break;
	case PROP_WC_EMPTY:
		wc_sync_children(self);
		g_value_set_boolean(value, priv->empty);
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
		break;
	}
}

static void gtk_window_controls_set_property(GObject *object, guint prop_id,
					     const GValue *value, GParamSpec *pspec)
{
	GtkWindowControls *self = GTK_WINDOW_CONTROLS(object);
	(void)pspec;
	switch (prop_id) {
	case PROP_WC_SIDE:
		gtk_window_controls_set_side(self, (GtkPackType)g_value_get_enum(value));
		break;
	case PROP_WC_LAYOUT:
		gtk_window_controls_set_decoration_layout(self, g_value_get_string(value));
		break;
	case PROP_WC_USE_NATIVE:
		gtk_window_controls_set_use_native_controls(self, g_value_get_boolean(value));
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
		break;
	}
}

static void gtk_window_controls_dispose(GObject *object)
{
	GtkWindowControls *self = GTK_WINDOW_CONTROLS(object);
	GtkWindowControlsPrivate *priv = wc_priv(self);
	wc_clear_children(self);
	if (priv->children) {
		g_ptr_array_unref(priv->children);
		priv->children = NULL;
	}
	g_clear_pointer(&priv->decoration_layout, g_free);
	g_clear_pointer(&priv->signature, g_free);
	G_OBJECT_CLASS(gtk_window_controls_parent_class)->dispose(object);
}

static void gtk_window_controls_class_init(GtkWindowControlsClass *klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS(klass);
	GtkWidgetClass *widget_class = GTK_WIDGET_CLASS(klass);
	object_class->set_property = gtk_window_controls_set_property;
	object_class->get_property = gtk_window_controls_get_property;
	object_class->dispose = gtk_window_controls_dispose;
	widget_class->measure = gtk_window_controls_measure;
	widget_class->size_allocate = gtk_window_controls_size_allocate;
	widget_class->snapshot = gtk_window_controls_snapshot;
	gtk_widget_class_set_css_name(widget_class, "windowcontrols");
	gtk_widget_class_set_accessible_role(widget_class, GTK_ACCESSIBLE_ROLE_GROUP);

	wc_props[PROP_WC_SIDE] =
		g_param_spec_enum("side", "Side", "Pack side", GTK_TYPE_PACK_TYPE,
				  GTK_PACK_START, G_PARAM_READWRITE);
	wc_props[PROP_WC_LAYOUT] =
		g_param_spec_string("decoration-layout", "Decoration layout", "Layout string",
				    NULL, G_PARAM_READWRITE);
	wc_props[PROP_WC_USE_NATIVE] =
		g_param_spec_boolean("use-native-controls", "Use native controls",
				     "Use native controls", FALSE, G_PARAM_READWRITE);
	wc_props[PROP_WC_EMPTY] =
		g_param_spec_boolean("empty", "Empty", "Whether controls are empty", TRUE,
				     G_PARAM_READABLE);
	g_object_class_install_properties(object_class, N_WC_PROPS, wc_props);
}

static void gtk_window_controls_init(GtkWindowControls *self)
{
	GtkWindowControlsPrivate *priv = wc_priv(self);
	priv->side = GTK_PACK_START;
	priv->decoration_layout = NULL;
	priv->use_native_controls = FALSE;
	priv->empty = TRUE;
	priv->children = g_ptr_array_new();
	priv->signature = NULL;
	gtk_widget_set_can_focus(GTK_WIDGET(self), FALSE);
	gtk_widget_add_css_class(GTK_WIDGET(self), "empty");
	wc_update_classes(self);
}

GtkWidget *gtk_window_controls_new(GtkPackType side)
{
	return g_object_new(GTK_TYPE_WINDOW_CONTROLS, "side", side, NULL);
}

GtkPackType gtk_window_controls_get_side(GtkWindowControls *self)
{
	g_return_val_if_fail(GTK_IS_WINDOW_CONTROLS(self), GTK_PACK_START);
	return wc_priv(self)->side;
}

void gtk_window_controls_set_side(GtkWindowControls *self, GtkPackType side)
{
	g_return_if_fail(GTK_IS_WINDOW_CONTROLS(self));
	GtkWindowControlsPrivate *priv = wc_priv(self);
	if (side != GTK_PACK_START && side != GTK_PACK_END)
		side = GTK_PACK_START;
	if (priv->side == side)
		return;
	priv->side = side;
	wc_update_classes(self);
	wc_sync_children(self);
	g_object_notify_by_pspec(G_OBJECT(self), wc_props[PROP_WC_SIDE]);
	gtk_widget_queue_resize(GTK_WIDGET(self));
	gtk_widget_queue_draw(GTK_WIDGET(self));
}

const char *gtk_window_controls_get_decoration_layout(GtkWindowControls *self)
{
	g_return_val_if_fail(GTK_IS_WINDOW_CONTROLS(self), NULL);
	return wc_priv(self)->decoration_layout;
}

void gtk_window_controls_set_decoration_layout(GtkWindowControls *self, const char *layout)
{
	g_return_if_fail(GTK_IS_WINDOW_CONTROLS(self));
	GtkWindowControlsPrivate *priv = wc_priv(self);
	if (g_strcmp0(priv->decoration_layout, layout) == 0)
		return;
	g_free(priv->decoration_layout);
	priv->decoration_layout = g_strdup(layout);
	wc_sync_children(self);
	g_object_notify_by_pspec(G_OBJECT(self), wc_props[PROP_WC_LAYOUT]);
	gtk_widget_queue_resize(GTK_WIDGET(self));
	gtk_widget_queue_draw(GTK_WIDGET(self));
}

gboolean gtk_window_controls_get_use_native_controls(GtkWindowControls *self)
{
	g_return_val_if_fail(GTK_IS_WINDOW_CONTROLS(self), FALSE);
	return wc_priv(self)->use_native_controls;
}

void gtk_window_controls_set_use_native_controls(GtkWindowControls *self, gboolean setting)
{
	g_return_if_fail(GTK_IS_WINDOW_CONTROLS(self));
	GtkWindowControlsPrivate *priv = wc_priv(self);
	setting = setting != FALSE;
	if (priv->use_native_controls == setting)
		return;
	priv->use_native_controls = setting;
	g_object_notify_by_pspec(G_OBJECT(self), wc_props[PROP_WC_USE_NATIVE]);
}

gboolean gtk_window_controls_get_empty(GtkWindowControls *self)
{
	g_return_val_if_fail(GTK_IS_WINDOW_CONTROLS(self), TRUE);
	wc_sync_children(self);
	return wc_priv(self)->empty;
}
