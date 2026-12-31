/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * AdwViewSwitcher, AdwViewSwitcherBar and AdwInlineViewSwitcher.
 */
#include "adw-private.h"

#include <string.h>

static void toggle_group_set_active_name_quiet(AdwToggleGroup *group, const char *name)
{
	if (g_strcmp0(adw_toggle_group_get_active_name(group), name) != 0)
		adw_toggle_group_set_active_name(group, name);
}

/* ================================================================== */
/* AdwViewSwitcher                                                    */
/* ================================================================== */

struct _AdwViewSwitcher {
	GtkWidget parent_instance;
};

typedef struct {
	GtkWidget *group;
	AdwViewStack *stack; /* strong ref */
	AdwViewSwitcherPolicy policy;
	gulong pages_handler;
	gulong visible_handler;
	gulong active_handler;
	gboolean updating;
} AdwViewSwitcherPrivate;

G_DEFINE_FINAL_TYPE_WITH_PRIVATE(AdwViewSwitcher, adw_view_switcher, GTK_TYPE_WIDGET)

enum {
	VSW_PROP_0 = 4000,
	VSW_PROP_POLICY,
	VSW_PROP_STACK,
	N_VSW_PROPS
};
static GParamSpec *vsw_props[N_VSW_PROPS];

static AdwViewSwitcherPrivate *vsw_priv(AdwViewSwitcher *self)
{
	return g_type_instance_get_private((GTypeInstance *)self, ADW_TYPE_VIEW_SWITCHER);
}

static void view_switcher_sync_active(AdwViewSwitcher *self)
{
	AdwViewSwitcherPrivate *priv = vsw_priv(self);
	if (!priv->stack || !priv->group)
		return;
	priv->updating = TRUE;
	toggle_group_set_active_name_quiet(ADW_TOGGLE_GROUP(priv->group),
					   adw_view_stack_get_visible_child_name(priv->stack));
	priv->updating = FALSE;
}

static void view_switcher_rebuild(AdwViewSwitcher *self)
{
	AdwViewSwitcherPrivate *priv = vsw_priv(self);
	if (!priv->group)
		return;
	priv->updating = TRUE;
	adw_toggle_group_remove_all(ADW_TOGGLE_GROUP(priv->group));
	if (priv->stack) {
		for (GtkWidget *child = gtk_widget_get_first_child(GTK_WIDGET(priv->stack));
		     child; child = gtk_widget_get_next_sibling(child)) {
			AdwViewStackPage *page =
				adw_view_stack_get_page(priv->stack, child);
			if (!page || !adw_view_stack_page_get_visible(page))
				continue;
			const char *name = adw_view_stack_page_get_name(page);
			const char *title = adw_view_stack_page_get_title(page);
			const char *icon = adw_view_stack_page_get_icon_name(page);
			AdwToggle *toggle = adw_toggle_new();
			adw_toggle_set_name(toggle, name);
			adw_toggle_set_use_underline(
				toggle, adw_view_stack_page_get_use_underline(page));
			if (priv->policy == ADW_VIEW_SWITCHER_POLICY_NARROW) {
				if (icon && *icon) {
					adw_toggle_set_icon_name(toggle, icon);
					if (title && *title)
						adw_toggle_set_tooltip(toggle, title);
				} else if (title && *title) {
					adw_toggle_set_label(toggle, title);
				}
			} else {
				if (icon && *icon)
					adw_toggle_set_icon_name(toggle, icon);
				if (title && *title)
					adw_toggle_set_label(toggle, title);
				if (title && *title)
					adw_toggle_set_tooltip(toggle, title);
			}
			adw_toggle_group_add(ADW_TOGGLE_GROUP(priv->group), toggle);
		}
	}
	toggle_group_set_active_name_quiet(ADW_TOGGLE_GROUP(priv->group),
					   priv->stack ?
						   adw_view_stack_get_visible_child_name(priv->stack) :
						   NULL);
	priv->updating = FALSE;
	dtk_adw_queue_update(GTK_WIDGET(self));
}

static void view_switcher_on_pages_changed(AdwViewStack *stack, gpointer user_data)
{
	(void)stack;
	AdwViewSwitcher *self = ADW_VIEW_SWITCHER(user_data);
	if (!vsw_priv(self)->updating)
		view_switcher_rebuild(self);
}

static void view_switcher_on_visible_changed(GObject *object, GParamSpec *pspec,
					     gpointer user_data)
{
	(void)object;
	(void)pspec;
	AdwViewSwitcher *self = ADW_VIEW_SWITCHER(user_data);
	if (!vsw_priv(self)->updating)
		view_switcher_sync_active(self);
}

static void view_switcher_on_group_active_changed(GObject *object, GParamSpec *pspec,
						  gpointer user_data)
{
	(void)object;
	(void)pspec;
	AdwViewSwitcher *self = ADW_VIEW_SWITCHER(user_data);
	AdwViewSwitcherPrivate *priv = vsw_priv(self);
	if (priv->updating || !priv->stack)
		return;
	const char *name = adw_toggle_group_get_active_name(ADW_TOGGLE_GROUP(priv->group));
	if (name && g_strcmp0(name, adw_view_stack_get_visible_child_name(priv->stack)) != 0) {
		priv->updating = TRUE;
		adw_view_stack_set_visible_child_name(priv->stack, name);
		priv->updating = FALSE;
	}
}

static void view_switcher_disconnect_stack(AdwViewSwitcher *self)
{
	AdwViewSwitcherPrivate *priv = vsw_priv(self);
	if (!priv->stack)
		return;
	if (priv->pages_handler)
		g_signal_handler_disconnect(priv->stack, priv->pages_handler);
	if (priv->visible_handler)
		g_signal_handler_disconnect(priv->stack, priv->visible_handler);
	priv->pages_handler = 0;
	priv->visible_handler = 0;
	g_clear_object(&priv->stack);
}

static void adw_view_switcher_get_property(GObject *object, guint prop_id, GValue *value,
					   GParamSpec *pspec)
{
	(void)pspec;
	AdwViewSwitcher *self = ADW_VIEW_SWITCHER(object);
	AdwViewSwitcherPrivate *priv = vsw_priv(self);
	switch (prop_id) {
	case VSW_PROP_POLICY:
		g_value_set_int(value, (int)priv->policy);
		break;
	case VSW_PROP_STACK:
		g_value_set_object(value, priv->stack);
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
		break;
	}
}

static void adw_view_switcher_set_property(GObject *object, guint prop_id, const GValue *value,
					   GParamSpec *pspec)
{
	(void)pspec;
	AdwViewSwitcher *self = ADW_VIEW_SWITCHER(object);
	switch (prop_id) {
	case VSW_PROP_POLICY:
		adw_view_switcher_set_policy(self, g_value_get_int(value));
		break;
	case VSW_PROP_STACK:
		adw_view_switcher_set_stack(self, g_value_get_object(value));
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
		break;
	}
}

static void adw_view_switcher_measure(GtkWidget *widget, GtkOrientation orientation,
				      int for_size, int *minimum, int *natural,
				      int *minimum_baseline, int *natural_baseline)
{
	AdwViewSwitcher *self = ADW_VIEW_SWITCHER(widget);
	AdwViewSwitcherPrivate *priv = vsw_priv(self);
	int cmin = 0, cnat = 0, cminb = -1, cnatb = -1;
	if (priv->group && gtk_widget_should_layout(priv->group)) {
		const DtkCssStyle *css = dtk_widget_get_css_style(widget);
		int child_for = for_size;
		if (for_size >= 0) {
			int pad = orientation == GTK_ORIENTATION_HORIZONTAL ?
					  css->padding_left + css->padding_right :
					  css->padding_top + css->padding_bottom;
			child_for = for_size - pad;
			if (child_for < 0)
				child_for = 0;
		}
		gtk_widget_measure(priv->group, orientation, child_for, &cmin, &cnat,
				   &cminb, &cnatb);
	}
	const DtkCssStyle *css = dtk_widget_get_css_style(widget);
	int pad = orientation == GTK_ORIENTATION_HORIZONTAL ?
			  css->padding_left + css->padding_right :
			  css->padding_top + css->padding_bottom;
	int floor = orientation == GTK_ORIENTATION_HORIZONTAL ? css->min_width :
								       css->min_height;
	int min = cmin + pad;
	int nat = cnat + pad;
	if (min < floor)
		min = floor;
	if (nat < min)
		nat = min;
	if (minimum)
		*minimum = min;
	if (natural)
		*natural = nat;
	if (minimum_baseline)
		*minimum_baseline = cminb;
	if (natural_baseline)
		*natural_baseline = cnatb;
}

static void adw_view_switcher_size_allocate(GtkWidget *widget, int width, int height,
					    int baseline)
{
	AdwViewSwitcher *self = ADW_VIEW_SWITCHER(widget);
	AdwViewSwitcherPrivate *priv = vsw_priv(self);
	if (!priv->group || !gtk_widget_should_layout(priv->group))
		return;
	const DtkCssStyle *css = dtk_widget_get_css_style(widget);
	int cw = width - css->padding_left - css->padding_right;
	int ch = height - css->padding_top - css->padding_bottom;
	if (cw < 0)
		cw = 0;
	if (ch < 0)
		ch = 0;
	dtk_widget_layout_child(widget, priv->group, css->padding_left, css->padding_top,
				cw, ch, baseline);
}

static void adw_view_switcher_snapshot(GtkWidget *widget, GtkSnapshot *snapshot)
{
	dtk_widget_paint_background(widget, snapshot, 0.0f);
	dtk_widget_snapshot_children(widget, snapshot);
}

static void adw_view_switcher_dispose(GObject *object)
{
	AdwViewSwitcher *self = ADW_VIEW_SWITCHER(object);
	AdwViewSwitcherPrivate *priv = vsw_priv(self);
	if (priv->group && priv->active_handler) {
		g_signal_handler_disconnect(priv->group, priv->active_handler);
		priv->active_handler = 0;
	}
	priv->group = NULL;
	view_switcher_disconnect_stack(self);
	G_OBJECT_CLASS(adw_view_switcher_parent_class)->dispose(object);
}

static void adw_view_switcher_class_init(AdwViewSwitcherClass *klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS(klass);
	GtkWidgetClass *widget_class = GTK_WIDGET_CLASS(klass);
	object_class->get_property = adw_view_switcher_get_property;
	object_class->set_property = adw_view_switcher_set_property;
	object_class->dispose = adw_view_switcher_dispose;
	widget_class->measure = adw_view_switcher_measure;
	widget_class->size_allocate = adw_view_switcher_size_allocate;
	widget_class->snapshot = adw_view_switcher_snapshot;
	gtk_widget_class_set_css_name(widget_class, "viewswitcher");

	vsw_props[VSW_PROP_POLICY] =
		g_param_spec_int("policy", "Policy", "Display policy",
				 ADW_VIEW_SWITCHER_POLICY_NARROW,
				 ADW_VIEW_SWITCHER_POLICY_WIDE,
				 ADW_VIEW_SWITCHER_POLICY_NARROW, G_PARAM_READWRITE);
	vsw_props[VSW_PROP_STACK] =
		g_param_spec_object("stack", "Stack", "View stack", ADW_TYPE_VIEW_STACK,
				    G_PARAM_READWRITE);
	g_object_class_install_properties(object_class, N_VSW_PROPS, vsw_props);
}

static void adw_view_switcher_init(AdwViewSwitcher *self)
{
	AdwViewSwitcherPrivate *priv = vsw_priv(self);
	priv->policy = ADW_VIEW_SWITCHER_POLICY_NARROW;
	priv->stack = NULL;
	priv->pages_handler = 0;
	priv->visible_handler = 0;
	priv->active_handler = 0;
	priv->updating = FALSE;
	priv->group = adw_toggle_group_new();
	gtk_widget_set_parent(priv->group, GTK_WIDGET(self));
	priv->active_handler = g_signal_connect(
		priv->group, "notify::active-name",
		G_CALLBACK(view_switcher_on_group_active_changed), self);
}

GtkWidget *adw_view_switcher_new(void)
{
	return g_object_new(ADW_TYPE_VIEW_SWITCHER, NULL);
}

AdwViewSwitcherPolicy adw_view_switcher_get_policy(AdwViewSwitcher *self)
{
	g_return_val_if_fail(ADW_IS_VIEW_SWITCHER(self), ADW_VIEW_SWITCHER_POLICY_NARROW);
	return vsw_priv(self)->policy;
}

void adw_view_switcher_set_policy(AdwViewSwitcher *self, AdwViewSwitcherPolicy policy)
{
	g_return_if_fail(ADW_IS_VIEW_SWITCHER(self));
	if (policy != ADW_VIEW_SWITCHER_POLICY_WIDE)
		policy = ADW_VIEW_SWITCHER_POLICY_NARROW;
	AdwViewSwitcherPrivate *priv = vsw_priv(self);
	if (priv->policy == policy)
		return;
	priv->policy = policy;
	g_object_notify_by_pspec(G_OBJECT(self), vsw_props[VSW_PROP_POLICY]);
	view_switcher_rebuild(self);
}

AdwViewStack *adw_view_switcher_get_stack(AdwViewSwitcher *self)
{
	g_return_val_if_fail(ADW_IS_VIEW_SWITCHER(self), NULL);
	return vsw_priv(self)->stack;
}

void adw_view_switcher_set_stack(AdwViewSwitcher *self, AdwViewStack *stack)
{
	g_return_if_fail(ADW_IS_VIEW_SWITCHER(self));
	g_return_if_fail(!stack || ADW_IS_VIEW_STACK(stack));
	AdwViewSwitcherPrivate *priv = vsw_priv(self);
	if (priv->stack == stack)
		return;
	view_switcher_disconnect_stack(self);
	if (stack) {
		priv->stack = g_object_ref_sink(stack);
		priv->pages_handler = g_signal_connect(
			priv->stack, "dtk-pages-changed",
			G_CALLBACK(view_switcher_on_pages_changed), self);
		priv->visible_handler = g_signal_connect(
			priv->stack, "notify::visible-child",
			G_CALLBACK(view_switcher_on_visible_changed), self);
	}
	g_object_notify_by_pspec(G_OBJECT(self), vsw_props[VSW_PROP_STACK]);
	view_switcher_rebuild(self);
}

/* ================================================================== */
/* AdwViewSwitcherBar                                                 */
/* ================================================================== */

struct _AdwViewSwitcherBar {
	GtkWidget parent_instance;
};

typedef struct {
	GtkWidget *switcher;
	gboolean reveal;
} AdwViewSwitcherBarPrivate;

G_DEFINE_FINAL_TYPE_WITH_PRIVATE(AdwViewSwitcherBar, adw_view_switcher_bar,
				 GTK_TYPE_WIDGET)

enum {
	VSB_PROP_0 = 4100,
	VSB_PROP_STACK,
	VSB_PROP_REVEAL,
	N_VSB_PROPS
};
static GParamSpec *vsb_props[N_VSB_PROPS];

static AdwViewSwitcherBarPrivate *vsb_priv(AdwViewSwitcherBar *self)
{
	return g_type_instance_get_private((GTypeInstance *)self,
					   ADW_TYPE_VIEW_SWITCHER_BAR);
}

static void adw_view_switcher_bar_get_property(GObject *object, guint prop_id,
					       GValue *value, GParamSpec *pspec)
{
	(void)pspec;
	AdwViewSwitcherBar *self = ADW_VIEW_SWITCHER_BAR(object);
	AdwViewSwitcherBarPrivate *priv = vsb_priv(self);
	switch (prop_id) {
	case VSB_PROP_STACK:
		g_value_set_object(value,
				   priv->switcher ?
					   adw_view_switcher_get_stack(
						   ADW_VIEW_SWITCHER(priv->switcher)) :
					   NULL);
		break;
	case VSB_PROP_REVEAL:
		g_value_set_boolean(value, priv->reveal);
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
		break;
	}
}

static void adw_view_switcher_bar_set_property(GObject *object, guint prop_id,
					       const GValue *value, GParamSpec *pspec)
{
	(void)pspec;
	AdwViewSwitcherBar *self = ADW_VIEW_SWITCHER_BAR(object);
	switch (prop_id) {
	case VSB_PROP_STACK:
		adw_view_switcher_bar_set_stack(self, g_value_get_object(value));
		break;
	case VSB_PROP_REVEAL:
		adw_view_switcher_bar_set_reveal(self, g_value_get_boolean(value));
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
		break;
	}
}

static void adw_view_switcher_bar_measure(GtkWidget *widget, GtkOrientation orientation,
					  int for_size, int *minimum, int *natural,
					  int *minimum_baseline, int *natural_baseline)
{
	AdwViewSwitcherBar *self = ADW_VIEW_SWITCHER_BAR(widget);
	AdwViewSwitcherBarPrivate *priv = vsb_priv(self);
	int cmin = 0, cnat = 0, cminb = -1, cnatb = -1;
	if (priv->reveal && priv->switcher && gtk_widget_should_layout(priv->switcher)) {
		const DtkCssStyle *css = dtk_widget_get_css_style(widget);
		int child_for = for_size;
		if (for_size >= 0) {
			int pad = orientation == GTK_ORIENTATION_HORIZONTAL ?
					  css->padding_left + css->padding_right :
					  css->padding_top + css->padding_bottom;
			child_for = for_size - pad;
			if (child_for < 0)
				child_for = 0;
		}
		gtk_widget_measure(priv->switcher, orientation, child_for, &cmin, &cnat,
				   &cminb, &cnatb);
	}
	int pad = 0, floor = 0;
	if (priv->reveal) {
		const DtkCssStyle *css = dtk_widget_get_css_style(widget);
		pad = orientation == GTK_ORIENTATION_HORIZONTAL ?
			      css->padding_left + css->padding_right :
			      css->padding_top + css->padding_bottom;
		floor = orientation == GTK_ORIENTATION_HORIZONTAL ? css->min_width :
								    css->min_height;
	}
	int min = cmin + pad;
	int nat = cnat + pad;
	if (min < floor)
		min = floor;
	if (nat < min)
		nat = min;
	if (minimum)
		*minimum = min;
	if (natural)
		*natural = nat;
	if (minimum_baseline)
		*minimum_baseline = cminb;
	if (natural_baseline)
		*natural_baseline = cnatb;
}

static void adw_view_switcher_bar_size_allocate(GtkWidget *widget, int width, int height,
						int baseline)
{
	AdwViewSwitcherBar *self = ADW_VIEW_SWITCHER_BAR(widget);
	AdwViewSwitcherBarPrivate *priv = vsb_priv(self);
	if (!priv->reveal || !priv->switcher)
		return;
	const DtkCssStyle *css = dtk_widget_get_css_style(widget);
	int cw = width - css->padding_left - css->padding_right;
	int ch = height - css->padding_top - css->padding_bottom;
	if (cw < 0)
		cw = 0;
	if (ch < 0)
		ch = 0;
	dtk_widget_layout_child(widget, priv->switcher, css->padding_left, css->padding_top,
				cw, ch, baseline);
}

static void adw_view_switcher_bar_snapshot(GtkWidget *widget, GtkSnapshot *snapshot)
{
	AdwViewSwitcherBar *self = ADW_VIEW_SWITCHER_BAR(widget);
	AdwViewSwitcherBarPrivate *priv = vsb_priv(self);
	if (!priv->reveal)
		return;
	dtk_widget_paint_background(widget, snapshot, 0.0f);
	dtk_widget_snapshot_children(widget, snapshot);
}

static void adw_view_switcher_bar_dispose(GObject *object)
{
	AdwViewSwitcherBar *self = ADW_VIEW_SWITCHER_BAR(object);
	vsb_priv(self)->switcher = NULL;
	G_OBJECT_CLASS(adw_view_switcher_bar_parent_class)->dispose(object);
}

static void adw_view_switcher_bar_class_init(AdwViewSwitcherBarClass *klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS(klass);
	GtkWidgetClass *widget_class = GTK_WIDGET_CLASS(klass);
	object_class->get_property = adw_view_switcher_bar_get_property;
	object_class->set_property = adw_view_switcher_bar_set_property;
	object_class->dispose = adw_view_switcher_bar_dispose;
	widget_class->measure = adw_view_switcher_bar_measure;
	widget_class->size_allocate = adw_view_switcher_bar_size_allocate;
	widget_class->snapshot = adw_view_switcher_bar_snapshot;
	gtk_widget_class_set_css_name(widget_class, "viewswitcherbar");

	vsb_props[VSB_PROP_STACK] =
		g_param_spec_object("stack", "Stack", "View stack", ADW_TYPE_VIEW_STACK,
				    G_PARAM_READWRITE);
	vsb_props[VSB_PROP_REVEAL] =
		g_param_spec_boolean("reveal", "Reveal", "Reveal the switcher bar", FALSE,
				     G_PARAM_READWRITE);
	g_object_class_install_properties(object_class, N_VSB_PROPS, vsb_props);
}

static void adw_view_switcher_bar_init(AdwViewSwitcherBar *self)
{
	AdwViewSwitcherBarPrivate *priv = vsb_priv(self);
	priv->reveal = FALSE;
	priv->switcher = adw_view_switcher_new();
	gtk_widget_set_child_visible(priv->switcher, FALSE);
	gtk_widget_set_parent(priv->switcher, GTK_WIDGET(self));
	gtk_widget_add_css_class(GTK_WIDGET(self), "viewswitcher-bar");
}

GtkWidget *adw_view_switcher_bar_new(void)
{
	return g_object_new(ADW_TYPE_VIEW_SWITCHER_BAR, NULL);
}

AdwViewStack *adw_view_switcher_bar_get_stack(AdwViewSwitcherBar *self)
{
	g_return_val_if_fail(ADW_IS_VIEW_SWITCHER_BAR(self), NULL);
	AdwViewSwitcherBarPrivate *priv = vsb_priv(self);
	return priv->switcher ?
		       adw_view_switcher_get_stack(ADW_VIEW_SWITCHER(priv->switcher)) :
		       NULL;
}

void adw_view_switcher_bar_set_stack(AdwViewSwitcherBar *self, AdwViewStack *stack)
{
	g_return_if_fail(ADW_IS_VIEW_SWITCHER_BAR(self));
	AdwViewSwitcherBarPrivate *priv = vsb_priv(self);
	if (!priv->switcher)
		return;
	if (adw_view_switcher_get_stack(ADW_VIEW_SWITCHER(priv->switcher)) == stack)
		return;
	adw_view_switcher_set_stack(ADW_VIEW_SWITCHER(priv->switcher), stack);
	g_object_notify_by_pspec(G_OBJECT(self), vsb_props[VSB_PROP_STACK]);
	dtk_adw_queue_update(GTK_WIDGET(self));
}

gboolean adw_view_switcher_bar_get_reveal(AdwViewSwitcherBar *self)
{
	g_return_val_if_fail(ADW_IS_VIEW_SWITCHER_BAR(self), FALSE);
	return vsb_priv(self)->reveal;
}

void adw_view_switcher_bar_set_reveal(AdwViewSwitcherBar *self, gboolean reveal)
{
	g_return_if_fail(ADW_IS_VIEW_SWITCHER_BAR(self));
	AdwViewSwitcherBarPrivate *priv = vsb_priv(self);
	reveal = reveal != FALSE;
	if (priv->reveal == reveal)
		return;
	priv->reveal = reveal;
	if (priv->switcher)
		gtk_widget_set_child_visible(priv->switcher, reveal);
	g_object_notify_by_pspec(G_OBJECT(self), vsb_props[VSB_PROP_REVEAL]);
	dtk_adw_queue_update(GTK_WIDGET(self));
}

/* ================================================================== */
/* AdwInlineViewSwitcher                                              */
/* ================================================================== */

struct _AdwInlineViewSwitcher {
	GtkWidget parent_instance;
};

typedef struct {
	GtkWidget *group;
	AdwViewStack *stack; /* strong ref */
	AdwInlineViewSwitcherDisplayMode display_mode;
	gboolean homogeneous;
	gboolean can_shrink;
	gulong pages_handler;
	gulong visible_handler;
	gulong active_handler;
	gboolean updating;
} AdwInlineViewSwitcherPrivate;

G_DEFINE_FINAL_TYPE_WITH_PRIVATE(AdwInlineViewSwitcher, adw_inline_view_switcher,
				 GTK_TYPE_WIDGET)

enum {
	IVS_PROP_0 = 4200,
	IVS_PROP_STACK,
	IVS_PROP_DISPLAY_MODE,
	IVS_PROP_HOMOGENEOUS,
	IVS_PROP_CAN_SHRINK,
	N_IVS_PROPS
};
static GParamSpec *ivs_props[N_IVS_PROPS];

static AdwInlineViewSwitcherPrivate *ivs_priv(AdwInlineViewSwitcher *self)
{
	return g_type_instance_get_private((GTypeInstance *)self,
					   ADW_TYPE_INLINE_VIEW_SWITCHER);
}

static void inline_switcher_sync_active(AdwInlineViewSwitcher *self)
{
	AdwInlineViewSwitcherPrivate *priv = ivs_priv(self);
	if (!priv->stack || !priv->group)
		return;
	priv->updating = TRUE;
	toggle_group_set_active_name_quiet(ADW_TOGGLE_GROUP(priv->group),
					   adw_view_stack_get_visible_child_name(priv->stack));
	priv->updating = FALSE;
}

static void inline_switcher_rebuild(AdwInlineViewSwitcher *self)
{
	AdwInlineViewSwitcherPrivate *priv = ivs_priv(self);
	if (!priv->group)
		return;
	priv->updating = TRUE;
	AdwToggleGroup *group = ADW_TOGGLE_GROUP(priv->group);
	adw_toggle_group_remove_all(group);
	gtk_widget_remove_css_class(priv->group, "labels");
	gtk_widget_remove_css_class(priv->group, "icons");
	gtk_widget_remove_css_class(priv->group, "both");
	if (priv->display_mode == ADW_INLINE_VIEW_SWITCHER_ICONS)
		gtk_widget_add_css_class(priv->group, "icons");
	else if (priv->display_mode == ADW_INLINE_VIEW_SWITCHER_BOTH)
		gtk_widget_add_css_class(priv->group, "both");
	else
		gtk_widget_add_css_class(priv->group, "labels");
	if (priv->stack) {
		for (GtkWidget *child = gtk_widget_get_first_child(GTK_WIDGET(priv->stack));
		     child; child = gtk_widget_get_next_sibling(child)) {
			AdwViewStackPage *page =
				adw_view_stack_get_page(priv->stack, child);
			if (!page || !adw_view_stack_page_get_visible(page))
				continue;
			const char *name = adw_view_stack_page_get_name(page);
			const char *title = adw_view_stack_page_get_title(page);
			const char *icon = adw_view_stack_page_get_icon_name(page);
			AdwToggle *toggle = adw_toggle_new();
			adw_toggle_set_name(toggle, name);
			adw_toggle_set_use_underline(
				toggle, adw_view_stack_page_get_use_underline(page));
			const char *label = (title && *title) ? title : name;
			if (priv->display_mode == ADW_INLINE_VIEW_SWITCHER_ICONS) {
				if (icon && *icon) {
					adw_toggle_set_icon_name(toggle, icon);
					if (title && *title)
						adw_toggle_set_tooltip(toggle, title);
				} else if (label) {
					adw_toggle_set_label(toggle, label);
				}
			} else if (priv->display_mode == ADW_INLINE_VIEW_SWITCHER_BOTH) {
				if (icon && *icon)
					adw_toggle_set_icon_name(toggle, icon);
				if (label)
					adw_toggle_set_label(toggle, label);
			} else {
				if (label)
					adw_toggle_set_label(toggle, label);
			}
			adw_toggle_group_add(group, toggle);
		}
	}
	toggle_group_set_active_name_quiet(group,
					   priv->stack ?
						   adw_view_stack_get_visible_child_name(priv->stack) :
						   NULL);
	priv->updating = FALSE;
	dtk_adw_queue_update(GTK_WIDGET(self));
}

static void inline_switcher_on_pages_changed(AdwViewStack *stack, gpointer user_data)
{
	(void)stack;
	AdwInlineViewSwitcher *self = ADW_INLINE_VIEW_SWITCHER(user_data);
	if (!ivs_priv(self)->updating)
		inline_switcher_rebuild(self);
}

static void inline_switcher_on_visible_changed(GObject *object, GParamSpec *pspec,
					       gpointer user_data)
{
	(void)object;
	(void)pspec;
	AdwInlineViewSwitcher *self = ADW_INLINE_VIEW_SWITCHER(user_data);
	if (!ivs_priv(self)->updating)
		inline_switcher_sync_active(self);
}

static void inline_switcher_on_group_active_changed(GObject *object, GParamSpec *pspec,
						    gpointer user_data)
{
	(void)object;
	(void)pspec;
	AdwInlineViewSwitcher *self = ADW_INLINE_VIEW_SWITCHER(user_data);
	AdwInlineViewSwitcherPrivate *priv = ivs_priv(self);
	if (priv->updating || !priv->stack)
		return;
	const char *name = adw_toggle_group_get_active_name(ADW_TOGGLE_GROUP(priv->group));
	if (name && g_strcmp0(name, adw_view_stack_get_visible_child_name(priv->stack)) != 0) {
		priv->updating = TRUE;
		adw_view_stack_set_visible_child_name(priv->stack, name);
		priv->updating = FALSE;
	}
}

static void inline_switcher_disconnect_stack(AdwInlineViewSwitcher *self)
{
	AdwInlineViewSwitcherPrivate *priv = ivs_priv(self);
	if (!priv->stack)
		return;
	if (priv->pages_handler)
		g_signal_handler_disconnect(priv->stack, priv->pages_handler);
	if (priv->visible_handler)
		g_signal_handler_disconnect(priv->stack, priv->visible_handler);
	priv->pages_handler = 0;
	priv->visible_handler = 0;
	g_clear_object(&priv->stack);
}

static void adw_inline_view_switcher_get_property(GObject *object, guint prop_id,
						  GValue *value, GParamSpec *pspec)
{
	(void)pspec;
	AdwInlineViewSwitcher *self = ADW_INLINE_VIEW_SWITCHER(object);
	AdwInlineViewSwitcherPrivate *priv = ivs_priv(self);
	switch (prop_id) {
	case IVS_PROP_STACK:
		g_value_set_object(value, priv->stack);
		break;
	case IVS_PROP_DISPLAY_MODE:
		g_value_set_int(value, (int)priv->display_mode);
		break;
	case IVS_PROP_HOMOGENEOUS:
		g_value_set_boolean(value, priv->homogeneous);
		break;
	case IVS_PROP_CAN_SHRINK:
		g_value_set_boolean(value, priv->can_shrink);
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
		break;
	}
}

static void adw_inline_view_switcher_set_property(GObject *object, guint prop_id,
						  const GValue *value, GParamSpec *pspec)
{
	(void)pspec;
	AdwInlineViewSwitcher *self = ADW_INLINE_VIEW_SWITCHER(object);
	switch (prop_id) {
	case IVS_PROP_STACK:
		adw_inline_view_switcher_set_stack(self, g_value_get_object(value));
		break;
	case IVS_PROP_DISPLAY_MODE:
		adw_inline_view_switcher_set_display_mode(self, g_value_get_int(value));
		break;
	case IVS_PROP_HOMOGENEOUS:
		adw_inline_view_switcher_set_homogeneous(self, g_value_get_boolean(value));
		break;
	case IVS_PROP_CAN_SHRINK:
		adw_inline_view_switcher_set_can_shrink(self, g_value_get_boolean(value));
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
		break;
	}
}

static void adw_inline_view_switcher_measure(GtkWidget *widget, GtkOrientation orientation,
					     int for_size, int *minimum, int *natural,
					     int *minimum_baseline,
					     int *natural_baseline)
{
	AdwInlineViewSwitcher *self = ADW_INLINE_VIEW_SWITCHER(widget);
	AdwInlineViewSwitcherPrivate *priv = ivs_priv(self);
	int cmin = 0, cnat = 0, cminb = -1, cnatb = -1;
	if (priv->group && gtk_widget_should_layout(priv->group)) {
		const DtkCssStyle *css = dtk_widget_get_css_style(widget);
		int child_for = for_size;
		if (for_size >= 0) {
			int pad = orientation == GTK_ORIENTATION_HORIZONTAL ?
					  css->padding_left + css->padding_right :
					  css->padding_top + css->padding_bottom;
			child_for = for_size - pad;
			if (child_for < 0)
				child_for = 0;
		}
		gtk_widget_measure(priv->group, orientation, child_for, &cmin, &cnat,
				   &cminb, &cnatb);
	}
	const DtkCssStyle *css = dtk_widget_get_css_style(widget);
	int pad = orientation == GTK_ORIENTATION_HORIZONTAL ?
			  css->padding_left + css->padding_right :
			  css->padding_top + css->padding_bottom;
	int floor = orientation == GTK_ORIENTATION_HORIZONTAL ? css->min_width :
								       css->min_height;
	int min = cmin + pad;
	int nat = cnat + pad;
	if (min < floor)
		min = floor;
	if (nat < min)
		nat = min;
	if (minimum)
		*minimum = min;
	if (natural)
		*natural = nat;
	if (minimum_baseline)
		*minimum_baseline = cminb;
	if (natural_baseline)
		*natural_baseline = cnatb;
}

static void adw_inline_view_switcher_size_allocate(GtkWidget *widget, int width,
						   int height, int baseline)
{
	AdwInlineViewSwitcher *self = ADW_INLINE_VIEW_SWITCHER(widget);
	AdwInlineViewSwitcherPrivate *priv = ivs_priv(self);
	if (!priv->group || !gtk_widget_should_layout(priv->group))
		return;
	const DtkCssStyle *css = dtk_widget_get_css_style(widget);
	int cw = width - css->padding_left - css->padding_right;
	int ch = height - css->padding_top - css->padding_bottom;
	if (cw < 0)
		cw = 0;
	if (ch < 0)
		ch = 0;
	dtk_widget_layout_child(widget, priv->group, css->padding_left, css->padding_top,
				cw, ch, baseline);
}

static void adw_inline_view_switcher_snapshot(GtkWidget *widget, GtkSnapshot *snapshot)
{
	dtk_widget_paint_background(widget, snapshot, 0.0f);
	dtk_widget_snapshot_children(widget, snapshot);
}

static void adw_inline_view_switcher_dispose(GObject *object)
{
	AdwInlineViewSwitcher *self = ADW_INLINE_VIEW_SWITCHER(object);
	AdwInlineViewSwitcherPrivate *priv = ivs_priv(self);
	if (priv->group && priv->active_handler) {
		g_signal_handler_disconnect(priv->group, priv->active_handler);
		priv->active_handler = 0;
	}
	priv->group = NULL;
	inline_switcher_disconnect_stack(self);
	G_OBJECT_CLASS(adw_inline_view_switcher_parent_class)->dispose(object);
}

static void adw_inline_view_switcher_class_init(AdwInlineViewSwitcherClass *klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS(klass);
	GtkWidgetClass *widget_class = GTK_WIDGET_CLASS(klass);
	object_class->get_property = adw_inline_view_switcher_get_property;
	object_class->set_property = adw_inline_view_switcher_set_property;
	object_class->dispose = adw_inline_view_switcher_dispose;
	widget_class->measure = adw_inline_view_switcher_measure;
	widget_class->size_allocate = adw_inline_view_switcher_size_allocate;
	widget_class->snapshot = adw_inline_view_switcher_snapshot;
	gtk_widget_class_set_css_name(widget_class, "inline-view-switcher");

	ivs_props[IVS_PROP_STACK] =
		g_param_spec_object("stack", "Stack", "View stack", ADW_TYPE_VIEW_STACK,
				    G_PARAM_READWRITE);
	ivs_props[IVS_PROP_DISPLAY_MODE] =
		g_param_spec_int("display-mode", "Display mode", "Display mode",
				 ADW_INLINE_VIEW_SWITCHER_LABELS,
				 ADW_INLINE_VIEW_SWITCHER_BOTH,
				 ADW_INLINE_VIEW_SWITCHER_LABELS, G_PARAM_READWRITE);
	ivs_props[IVS_PROP_HOMOGENEOUS] =
		g_param_spec_boolean("homogeneous", "Homogeneous", "Homogeneous", FALSE,
				     G_PARAM_READWRITE);
	ivs_props[IVS_PROP_CAN_SHRINK] =
		g_param_spec_boolean("can-shrink", "Can shrink", "Can shrink", FALSE,
				     G_PARAM_READWRITE);
	g_object_class_install_properties(object_class, N_IVS_PROPS, ivs_props);
}

static void adw_inline_view_switcher_init(AdwInlineViewSwitcher *self)
{
	AdwInlineViewSwitcherPrivate *priv = ivs_priv(self);
	priv->stack = NULL;
	priv->display_mode = ADW_INLINE_VIEW_SWITCHER_LABELS;
	priv->homogeneous = FALSE;
	priv->can_shrink = FALSE;
	priv->pages_handler = 0;
	priv->visible_handler = 0;
	priv->active_handler = 0;
	priv->updating = FALSE;
	priv->group = adw_toggle_group_new();
	gtk_widget_add_css_class(priv->group, "labels");
	adw_toggle_group_set_can_shrink(ADW_TOGGLE_GROUP(priv->group), FALSE);
	gtk_widget_set_parent(priv->group, GTK_WIDGET(self));
	priv->active_handler = g_signal_connect(
		priv->group, "notify::active-name",
		G_CALLBACK(inline_switcher_on_group_active_changed), self);
}

GtkWidget *adw_inline_view_switcher_new(void)
{
	return g_object_new(ADW_TYPE_INLINE_VIEW_SWITCHER, NULL);
}

AdwViewStack *adw_inline_view_switcher_get_stack(AdwInlineViewSwitcher *self)
{
	g_return_val_if_fail(ADW_IS_INLINE_VIEW_SWITCHER(self), NULL);
	return ivs_priv(self)->stack;
}

void adw_inline_view_switcher_set_stack(AdwInlineViewSwitcher *self,
					AdwViewStack *stack)
{
	g_return_if_fail(ADW_IS_INLINE_VIEW_SWITCHER(self));
	g_return_if_fail(!stack || ADW_IS_VIEW_STACK(stack));
	AdwInlineViewSwitcherPrivate *priv = ivs_priv(self);
	if (priv->stack == stack)
		return;
	inline_switcher_disconnect_stack(self);
	if (stack) {
		priv->stack = g_object_ref_sink(stack);
		priv->pages_handler = g_signal_connect(
			priv->stack, "dtk-pages-changed",
			G_CALLBACK(inline_switcher_on_pages_changed), self);
		priv->visible_handler = g_signal_connect(
			priv->stack, "notify::visible-child",
			G_CALLBACK(inline_switcher_on_visible_changed), self);
	}
	g_object_notify_by_pspec(G_OBJECT(self), ivs_props[IVS_PROP_STACK]);
	inline_switcher_rebuild(self);
}

AdwInlineViewSwitcherDisplayMode
adw_inline_view_switcher_get_display_mode(AdwInlineViewSwitcher *self)
{
	g_return_val_if_fail(ADW_IS_INLINE_VIEW_SWITCHER(self),
			     ADW_INLINE_VIEW_SWITCHER_LABELS);
	return ivs_priv(self)->display_mode;
}

void adw_inline_view_switcher_set_display_mode(AdwInlineViewSwitcher *self,
					       AdwInlineViewSwitcherDisplayMode mode)
{
	g_return_if_fail(ADW_IS_INLINE_VIEW_SWITCHER(self));
	if ((int)mode < ADW_INLINE_VIEW_SWITCHER_LABELS ||
	    (int)mode > ADW_INLINE_VIEW_SWITCHER_BOTH)
		return;
	AdwInlineViewSwitcherPrivate *priv = ivs_priv(self);
	if (priv->display_mode == mode)
		return;
	priv->display_mode = mode;
	g_object_notify_by_pspec(G_OBJECT(self), ivs_props[IVS_PROP_DISPLAY_MODE]);
	inline_switcher_rebuild(self);
}

gboolean adw_inline_view_switcher_get_homogeneous(AdwInlineViewSwitcher *self)
{
	g_return_val_if_fail(ADW_IS_INLINE_VIEW_SWITCHER(self), FALSE);
	return ivs_priv(self)->homogeneous;
}

void adw_inline_view_switcher_set_homogeneous(AdwInlineViewSwitcher *self,
					      gboolean homogeneous)
{
	g_return_if_fail(ADW_IS_INLINE_VIEW_SWITCHER(self));
	AdwInlineViewSwitcherPrivate *priv = ivs_priv(self);
	homogeneous = homogeneous != FALSE;
	if (priv->homogeneous == homogeneous)
		return;
	priv->homogeneous = homogeneous;
	if (priv->group)
		adw_toggle_group_set_homogeneous(ADW_TOGGLE_GROUP(priv->group),
						 homogeneous);
	g_object_notify_by_pspec(G_OBJECT(self), ivs_props[IVS_PROP_HOMOGENEOUS]);
	dtk_adw_queue_update(GTK_WIDGET(self));
}

gboolean adw_inline_view_switcher_get_can_shrink(AdwInlineViewSwitcher *self)
{
	g_return_val_if_fail(ADW_IS_INLINE_VIEW_SWITCHER(self), FALSE);
	return ivs_priv(self)->can_shrink;
}

void adw_inline_view_switcher_set_can_shrink(AdwInlineViewSwitcher *self,
					     gboolean can_shrink)
{
	g_return_if_fail(ADW_IS_INLINE_VIEW_SWITCHER(self));
	AdwInlineViewSwitcherPrivate *priv = ivs_priv(self);
	can_shrink = can_shrink != FALSE;
	if (priv->can_shrink == can_shrink)
		return;
	priv->can_shrink = can_shrink;
	if (priv->group)
		adw_toggle_group_set_can_shrink(ADW_TOGGLE_GROUP(priv->group),
						can_shrink);
	g_object_notify_by_pspec(G_OBJECT(self), ivs_props[IVS_PROP_CAN_SHRINK]);
}
