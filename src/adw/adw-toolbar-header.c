/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * AdwToolbarView and AdwHeaderBar.
 */
#include "adw-private.h"

#include <math.h>
#include <string.h>

/* ================================================================== */
/* AdwToolbarView                                                     */
/* ================================================================== */

struct _AdwToolbarView {
	GtkWidget parent_instance;
};

typedef struct {
	GtkWidget *content;
	GtkWidget *top_box;
	GtkWidget *bottom_box;
	AdwToolbarStyle top_style;
	AdwToolbarStyle bottom_style;
	gboolean reveal_top;
	gboolean reveal_bottom;
	gboolean extend_top;
	gboolean extend_bottom;
	int top_height;
	int bottom_height;
} AdwToolbarViewPrivate;

G_DEFINE_FINAL_TYPE_WITH_PRIVATE(AdwToolbarView, adw_toolbar_view, GTK_TYPE_WIDGET)

enum {
	TV_PROP_0 = 3300,
	TV_PROP_CONTENT,
	TV_PROP_TOP_BAR_STYLE,
	TV_PROP_BOTTOM_BAR_STYLE,
	TV_PROP_REVEAL_TOP_BARS,
	TV_PROP_REVEAL_BOTTOM_BARS,
	TV_PROP_EXTEND_TOP,
	TV_PROP_EXTEND_BOTTOM,
	TV_PROP_TOP_BAR_HEIGHT,
	TV_PROP_BOTTOM_BAR_HEIGHT,
	N_TV_PROPS
};
static GParamSpec *tv_props[N_TV_PROPS];

static AdwToolbarViewPrivate *tv_priv(AdwToolbarView *self)
{
	return g_type_instance_get_private((GTypeInstance *)self, ADW_TYPE_TOOLBAR_VIEW);
}

static void tv_update_bar_style(GtkWidget *box, AdwToolbarStyle style)
{
	if (!box)
		return;
	gtk_widget_remove_css_class(box, "raised");
	gtk_widget_remove_css_class(box, "border");
	if (style == ADW_TOOLBAR_RAISED || style == ADW_TOOLBAR_RAISED_BORDER)
		gtk_widget_add_css_class(box, "raised");
	if (style == ADW_TOOLBAR_RAISED_BORDER)
		gtk_widget_add_css_class(box, "border");
}

static void tv_update_collapse_style(GtkWidget *box)
{
	if (!box)
		return;
	int n_visible = 0;
	for (GtkWidget *child = gtk_widget_get_first_child(box); child;
	     child = gtk_widget_get_next_sibling(child)) {
		if (gtk_widget_get_visible(child) && gtk_widget_get_child_visible(child))
			n_visible++;
	}
	if (n_visible > 1)
		gtk_widget_add_css_class(box, "collapse-spacing");
	else
		gtk_widget_remove_css_class(box, "collapse-spacing");
}

static void tv_update_undershoots(AdwToolbarView *self)
{
	AdwToolbarViewPrivate *priv = tv_priv(self);
	GtkWidget *widget = GTK_WIDGET(self);
	gboolean top = priv->top_style == ADW_TOOLBAR_FLAT && !priv->extend_top &&
		       priv->top_box && gtk_widget_get_height(priv->top_box) > 0;
	gboolean bottom = priv->bottom_style == ADW_TOOLBAR_FLAT && !priv->extend_bottom &&
			  priv->bottom_box && gtk_widget_get_height(priv->bottom_box) > 0;
	if (top)
		gtk_widget_add_css_class(widget, "undershoot-top");
	else
		gtk_widget_remove_css_class(widget, "undershoot-top");
	if (bottom)
		gtk_widget_add_css_class(widget, "undershoot-bottom");
	else
		gtk_widget_remove_css_class(widget, "undershoot-bottom");
}

static void tv_bar_child_visible_changed(GtkWidget *child, GParamSpec *pspec, gpointer data)
{
	(void)pspec;
	GtkWidget *box = gtk_widget_get_parent(child);
	if (box)
		tv_update_collapse_style(box);
	AdwToolbarView *self = ADW_TOOLBAR_VIEW(data);
	dtk_adw_queue_update(GTK_WIDGET(self));
}

static void adw_toolbar_view_get_property(GObject *object, guint prop_id, GValue *value,
					  GParamSpec *pspec)
{
	(void)pspec;
	AdwToolbarView *self = ADW_TOOLBAR_VIEW(object);
	AdwToolbarViewPrivate *priv = tv_priv(self);
	switch (prop_id) {
	case TV_PROP_CONTENT:
		g_value_set_object(value, priv->content);
		break;
	case TV_PROP_TOP_BAR_STYLE:
		g_value_set_int(value, (int)priv->top_style);
		break;
	case TV_PROP_BOTTOM_BAR_STYLE:
		g_value_set_int(value, (int)priv->bottom_style);
		break;
	case TV_PROP_REVEAL_TOP_BARS:
		g_value_set_boolean(value, priv->reveal_top);
		break;
	case TV_PROP_REVEAL_BOTTOM_BARS:
		g_value_set_boolean(value, priv->reveal_bottom);
		break;
	case TV_PROP_EXTEND_TOP:
		g_value_set_boolean(value, priv->extend_top);
		break;
	case TV_PROP_EXTEND_BOTTOM:
		g_value_set_boolean(value, priv->extend_bottom);
		break;
	case TV_PROP_TOP_BAR_HEIGHT:
		g_value_set_int(value, priv->top_height);
		break;
	case TV_PROP_BOTTOM_BAR_HEIGHT:
		g_value_set_int(value, priv->bottom_height);
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
		break;
	}
}

static void adw_toolbar_view_set_property(GObject *object, guint prop_id, const GValue *value,
					  GParamSpec *pspec)
{
	(void)pspec;
	AdwToolbarView *self = ADW_TOOLBAR_VIEW(object);
	switch (prop_id) {
	case TV_PROP_CONTENT:
		adw_toolbar_view_set_content(self, g_value_get_object(value));
		break;
	case TV_PROP_TOP_BAR_STYLE:
		adw_toolbar_view_set_top_bar_style(self, g_value_get_int(value));
		break;
	case TV_PROP_BOTTOM_BAR_STYLE:
		adw_toolbar_view_set_bottom_bar_style(self, g_value_get_int(value));
		break;
	case TV_PROP_REVEAL_TOP_BARS:
		adw_toolbar_view_set_reveal_top_bars(self, g_value_get_boolean(value));
		break;
	case TV_PROP_REVEAL_BOTTOM_BARS:
		adw_toolbar_view_set_reveal_bottom_bars(self, g_value_get_boolean(value));
		break;
	case TV_PROP_EXTEND_TOP:
		adw_toolbar_view_set_extend_content_to_top_edge(self,
								g_value_get_boolean(value));
		break;
	case TV_PROP_EXTEND_BOTTOM:
		adw_toolbar_view_set_extend_content_to_bottom_edge(
			self, g_value_get_boolean(value));
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
		break;
	}
}

static void adw_toolbar_view_measure(GtkWidget *widget, GtkOrientation orientation,
				     int for_size, int *minimum, int *natural,
				     int *minimum_baseline, int *natural_baseline)
{
	AdwToolbarView *self = ADW_TOOLBAR_VIEW(widget);
	AdwToolbarViewPrivate *priv = tv_priv(self);
	tv_update_collapse_style(priv->top_box);
	tv_update_collapse_style(priv->bottom_box);
	const DtkCssStyle *css = dtk_widget_get_css_style(widget);
	int pad_h = css->padding_left + css->padding_right;
	int pad_v = css->padding_top + css->padding_bottom;

	int top_min_w = 0, top_nat_w = 0, top_min_h = 0, top_nat_h = 0;
	int bot_min_w = 0, bot_nat_w = 0, bot_min_h = 0, bot_nat_h = 0;
	if (priv->reveal_top && priv->top_box) {
		gtk_widget_measure(priv->top_box, GTK_ORIENTATION_HORIZONTAL, -1,
				   &top_min_w, &top_nat_w, NULL, NULL);
		gtk_widget_measure(priv->top_box, GTK_ORIENTATION_VERTICAL,
				   orientation == GTK_ORIENTATION_VERTICAL && for_size >= 0 ?
					   MAX(0, for_size - pad_h) : -1,
				   &top_min_h, &top_nat_h, NULL, NULL);
	}
	if (priv->reveal_bottom && priv->bottom_box) {
		gtk_widget_measure(priv->bottom_box, GTK_ORIENTATION_HORIZONTAL, -1,
				   &bot_min_w, &bot_nat_w, NULL, NULL);
		gtk_widget_measure(priv->bottom_box, GTK_ORIENTATION_VERTICAL,
				   orientation == GTK_ORIENTATION_VERTICAL && for_size >= 0 ?
					   MAX(0, for_size - pad_h) : -1,
				   &bot_min_h, &bot_nat_h, NULL, NULL);
	}
	int cmin = 0, cnat = 0;
	if (priv->content && gtk_widget_should_layout(priv->content)) {
		if (orientation == GTK_ORIENTATION_HORIZONTAL) {
			int content_for = for_size >= 0 ? MAX(0, for_size - pad_v) : -1;
			if (for_size >= 0 &&
			    !(priv->extend_top && priv->extend_bottom)) {
				int fs_min = content_for;
				int fs_nat = content_for;
				if (!priv->extend_top) {
					fs_min -= top_min_h;
					fs_nat -= top_nat_h;
				}
				if (!priv->extend_bottom) {
					fs_min -= bot_min_h;
					fs_nat -= bot_nat_h;
				}
				fs_min = MAX(0, fs_min);
				fs_nat = MAX(0, fs_nat);
				gtk_widget_measure(priv->content, GTK_ORIENTATION_HORIZONTAL,
						   fs_min, &cmin, &cnat, NULL, NULL);
				if (fs_nat != fs_min)
					gtk_widget_measure(priv->content,
							   GTK_ORIENTATION_HORIZONTAL,
							   fs_nat, NULL, &cnat, NULL, NULL);
			} else {
				gtk_widget_measure(priv->content, GTK_ORIENTATION_HORIZONTAL,
						   content_for, &cmin, &cnat, NULL, NULL);
			}
		} else {
			int content_for = for_size >= 0 ? MAX(0, for_size - pad_h) : -1;
			gtk_widget_measure(priv->content, GTK_ORIENTATION_VERTICAL,
					   content_for, &cmin, &cnat, NULL, NULL);
		}
	}
	int min, nat;
	if (orientation == GTK_ORIENTATION_HORIZONTAL) {
		min = MAX(MAX(cmin, top_min_w), bot_min_w) + pad_h;
		nat = MAX(MAX(cnat, top_nat_w), bot_nat_w) + pad_h;
		min = MAX(min, css->min_width);
	} else if (priv->extend_top && priv->extend_bottom) {
		min = MAX(cmin, top_min_h + bot_min_h) + pad_v;
		nat = MAX(cnat, top_nat_h + bot_nat_h) + pad_v;
	} else if (priv->extend_top) {
		min = MAX(cmin, top_min_h) + bot_min_h + pad_v;
		nat = MAX(cnat, top_nat_h) + bot_nat_h + pad_v;
	} else if (priv->extend_bottom) {
		min = MAX(cmin, bot_min_h) + top_min_h + pad_v;
		nat = MAX(cnat, bot_nat_h) + top_nat_h + pad_v;
	} else {
		min = cmin + top_min_h + bot_min_h + pad_v;
		nat = cnat + top_nat_h + bot_nat_h + pad_v;
	}
	if (orientation == GTK_ORIENTATION_VERTICAL && min < css->min_height)
		min = css->min_height;
	if (nat < min)
		nat = min;
	if (minimum)
		*minimum = min;
	if (natural)
		*natural = nat;
	if (minimum_baseline)
		*minimum_baseline = -1;
	if (natural_baseline)
		*natural_baseline = -1;
}

static void adw_toolbar_view_size_allocate(GtkWidget *widget, int width, int height,
					   int baseline)
{
	AdwToolbarView *self = ADW_TOOLBAR_VIEW(widget);
	AdwToolbarViewPrivate *priv = tv_priv(self);
	const DtkCssStyle *css = dtk_widget_get_css_style(widget);
	int inner_x = css->padding_left;
	int inner_y = css->padding_top;
	int inner_w = width - css->padding_left - css->padding_right;
	int inner_h = height - css->padding_top - css->padding_bottom;
	if (inner_w < 0)
		inner_w = 0;
	if (inner_h < 0)
		inner_h = 0;

	int top_min = 0, top_nat = 0, bottom_min = 0, bottom_nat = 0;
	if (priv->reveal_top && priv->top_box) {
		gtk_widget_measure(priv->top_box, GTK_ORIENTATION_VERTICAL, inner_w,
				   &top_min, &top_nat, NULL, NULL);
	}
	if (priv->reveal_bottom && priv->bottom_box) {
		gtk_widget_measure(priv->bottom_box, GTK_ORIENTATION_VERTICAL, inner_w,
				   &bottom_min, &bottom_nat, NULL, NULL);
	}
	int content_min = 0;
	if (priv->content && gtk_widget_should_layout(priv->content)) {
		gtk_widget_measure(priv->content, GTK_ORIENTATION_VERTICAL, inner_w,
				   &content_min, NULL, NULL, NULL);
	}
	if (priv->extend_top)
		content_min -= top_min;
	if (priv->extend_bottom)
		content_min -= bottom_min;
	if (content_min < 0)
		content_min = 0;
	int top_h = inner_h - content_min - bottom_min;
	if (top_h < top_min)
		top_h = top_min;
	if (top_h > top_nat)
		top_h = top_nat;
	int bottom_h = inner_h - content_min - top_h;
	if (bottom_h < bottom_min)
		bottom_h = bottom_min;
	if (bottom_h > bottom_nat)
		bottom_h = bottom_nat;
	if (priv->top_height != top_h || priv->bottom_height != bottom_h) {
		priv->top_height = top_h;
		priv->bottom_height = bottom_h;
		g_object_notify_by_pspec(G_OBJECT(self), tv_props[TV_PROP_TOP_BAR_HEIGHT]);
		g_object_notify_by_pspec(G_OBJECT(self), tv_props[TV_PROP_BOTTOM_BAR_HEIGHT]);
	}
	if (priv->top_box) {
		if (priv->reveal_top && top_h > 0)
			dtk_widget_layout_child(widget, priv->top_box, inner_x, inner_y,
						inner_w, top_h, -1);
		else
			dtk_widget_layout_child(widget, priv->top_box, inner_x, inner_y, 0, 0,
						-1);
	}
	if (priv->bottom_box) {
		if (priv->reveal_bottom && bottom_h > 0)
			dtk_widget_layout_child(widget, priv->bottom_box, inner_x,
						inner_y + inner_h - bottom_h, inner_w,
						bottom_h, -1);
		else
			dtk_widget_layout_child(widget, priv->bottom_box, inner_x,
						inner_y + inner_h, 0, 0, -1);
	}
	if (priv->content && gtk_widget_should_layout(priv->content)) {
		int cy = inner_y + (priv->extend_top ? 0 : top_h);
		int ch = inner_h - (priv->extend_top ? 0 : top_h) -
			 (priv->extend_bottom ? 0 : bottom_h);
		if (ch < 0)
			ch = 0;
		dtk_widget_layout_child(widget, priv->content, inner_x, cy, inner_w, ch,
					baseline);
	}
	tv_update_undershoots(self);
}

static void adw_toolbar_view_compute_expand(GtkWidget *widget, gboolean *hexpand,
					    gboolean *vexpand)
{
	AdwToolbarView *self = ADW_TOOLBAR_VIEW(widget);
	AdwToolbarViewPrivate *priv = tv_priv(self);
	if (priv->content) {
		if (!*hexpand &&
		    dtk_widget_compute_expand(priv->content, GTK_ORIENTATION_HORIZONTAL))
			*hexpand = TRUE;
		if (!*vexpand &&
		    dtk_widget_compute_expand(priv->content, GTK_ORIENTATION_VERTICAL))
			*vexpand = TRUE;
	}
}

static void adw_toolbar_view_snapshot(GtkWidget *widget, GtkSnapshot *snapshot)
{
	AdwToolbarView *self = ADW_TOOLBAR_VIEW(widget);
	AdwToolbarViewPrivate *priv = tv_priv(self);
	dtk_widget_paint_background(widget, snapshot, 0.0f);
	if (priv->content)
		gtk_widget_snapshot_child(widget, priv->content, snapshot);
	if (priv->top_box)
		gtk_widget_snapshot_child(widget, priv->top_box, snapshot);
	if (priv->bottom_box)
		gtk_widget_snapshot_child(widget, priv->bottom_box, snapshot);
}

static void adw_toolbar_view_dispose(GObject *object)
{
	AdwToolbarView *self = ADW_TOOLBAR_VIEW(object);
	AdwToolbarViewPrivate *priv = tv_priv(self);
	GtkWidget *boxes[] = { priv->top_box, priv->bottom_box };
	for (gsize b = 0; b < G_N_ELEMENTS(boxes); b++) {
		GtkWidget *box = boxes[b];
		if (!box)
			continue;
		for (GtkWidget *child = gtk_widget_get_first_child(box); child;
		     child = gtk_widget_get_next_sibling(child)) {
			gpointer stored = g_object_get_data(G_OBJECT(child),
							    "dtk-toolbar-collapse-handler");
			if (stored) {
				g_signal_handler_disconnect(child,
							    (gulong)GPOINTER_TO_UINT(stored));
				g_object_set_data(G_OBJECT(child),
						  "dtk-toolbar-collapse-handler", NULL);
			}
		}
	}
	priv->content = NULL;
	priv->top_box = NULL;
	priv->bottom_box = NULL;
	G_OBJECT_CLASS(adw_toolbar_view_parent_class)->dispose(object);
}

static void adw_toolbar_view_class_init(AdwToolbarViewClass *klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS(klass);
	GtkWidgetClass *widget_class = GTK_WIDGET_CLASS(klass);
	object_class->get_property = adw_toolbar_view_get_property;
	object_class->set_property = adw_toolbar_view_set_property;
	object_class->dispose = adw_toolbar_view_dispose;
	widget_class->measure = adw_toolbar_view_measure;
	widget_class->size_allocate = adw_toolbar_view_size_allocate;
	widget_class->snapshot = adw_toolbar_view_snapshot;
	widget_class->compute_expand = adw_toolbar_view_compute_expand;
	gtk_widget_class_set_css_name(widget_class, "toolbarview");

	tv_props[TV_PROP_CONTENT] =
		g_param_spec_object("content", "Content", "Content widget", GTK_TYPE_WIDGET,
				    G_PARAM_READWRITE);
	tv_props[TV_PROP_TOP_BAR_STYLE] =
		g_param_spec_int("top-bar-style", "Top bar style", "Top bar style",
				 ADW_TOOLBAR_FLAT, ADW_TOOLBAR_RAISED_BORDER, ADW_TOOLBAR_FLAT,
				 G_PARAM_READWRITE);
	tv_props[TV_PROP_BOTTOM_BAR_STYLE] =
		g_param_spec_int("bottom-bar-style", "Bottom bar style", "Bottom bar style",
				 ADW_TOOLBAR_FLAT, ADW_TOOLBAR_RAISED_BORDER, ADW_TOOLBAR_FLAT,
				 G_PARAM_READWRITE);
	tv_props[TV_PROP_REVEAL_TOP_BARS] =
		g_param_spec_boolean("reveal-top-bars", "Reveal top bars", "Reveal top bars",
				     TRUE, G_PARAM_READWRITE);
	tv_props[TV_PROP_REVEAL_BOTTOM_BARS] =
		g_param_spec_boolean("reveal-bottom-bars", "Reveal bottom bars",
				     "Reveal bottom bars", TRUE, G_PARAM_READWRITE);
	tv_props[TV_PROP_EXTEND_TOP] =
		g_param_spec_boolean("extend-content-to-top-edge", "Extend to top edge",
				     "Extend content to top edge", FALSE, G_PARAM_READWRITE);
	tv_props[TV_PROP_EXTEND_BOTTOM] =
		g_param_spec_boolean("extend-content-to-bottom-edge", "Extend to bottom edge",
				     "Extend content to bottom edge", FALSE,
				     G_PARAM_READWRITE);
	tv_props[TV_PROP_TOP_BAR_HEIGHT] =
		g_param_spec_int("top-bar-height", "Top bar height", "Top bar height", 0,
				 100000, 0, G_PARAM_READABLE);
	tv_props[TV_PROP_BOTTOM_BAR_HEIGHT] =
		g_param_spec_int("bottom-bar-height", "Bottom bar height",
				 "Bottom bar height", 0, 100000, 0, G_PARAM_READABLE);
	g_object_class_install_properties(object_class, N_TV_PROPS, tv_props);
}

static void adw_toolbar_view_init(AdwToolbarView *self)
{
	AdwToolbarViewPrivate *priv = tv_priv(self);
	priv->content = NULL;
	priv->top_style = ADW_TOOLBAR_FLAT;
	priv->bottom_style = ADW_TOOLBAR_FLAT;
	priv->reveal_top = TRUE;
	priv->reveal_bottom = TRUE;
	priv->extend_top = FALSE;
	priv->extend_bottom = FALSE;
	priv->top_height = 0;
	priv->bottom_height = 0;

	priv->top_box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
	gtk_widget_add_css_class(priv->top_box, "top-bar");
	gtk_widget_set_parent(priv->top_box, GTK_WIDGET(self));

	priv->bottom_box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
	gtk_widget_add_css_class(priv->bottom_box, "bottom-bar");
	gtk_widget_set_parent(priv->bottom_box, GTK_WIDGET(self));
}

GtkWidget *adw_toolbar_view_new(void)
{
	return g_object_new(ADW_TYPE_TOOLBAR_VIEW, NULL);
}

GtkWidget *adw_toolbar_view_get_content(AdwToolbarView *self)
{
	g_return_val_if_fail(ADW_IS_TOOLBAR_VIEW(self), NULL);
	return tv_priv(self)->content;
}

void adw_toolbar_view_set_content(AdwToolbarView *self, GtkWidget *content)
{
	g_return_if_fail(ADW_IS_TOOLBAR_VIEW(self));
	g_return_if_fail(!content || GTK_IS_WIDGET(content));
	AdwToolbarViewPrivate *priv = tv_priv(self);
	if (priv->content == content)
		return;
	if (priv->content) {
		GtkWidget *old = priv->content;
		priv->content = NULL;
		if (gtk_widget_get_parent(old) == GTK_WIDGET(self))
			gtk_widget_unparent(old);
	}
	if (content) {
		if (gtk_widget_get_parent(content) != NULL) {
			g_warning("adw_toolbar_view_set_content: widget already has a parent");
			return;
		}
		priv->content = content;
		gtk_widget_set_parent(content, GTK_WIDGET(self));
		/* Keep child list order content, top, bottom so reverse pick hits
		 * bars first while snapshot explicitly paints content first. */
		if (priv->top_box)
			gtk_widget_insert_before(content, GTK_WIDGET(self), priv->top_box);
	}
	g_object_notify_by_pspec(G_OBJECT(self), tv_props[TV_PROP_CONTENT]);
	dtk_adw_queue_update(GTK_WIDGET(self));
}

void adw_toolbar_view_add_top_bar(AdwToolbarView *self, GtkWidget *widget)
{
	g_return_if_fail(ADW_IS_TOOLBAR_VIEW(self));
	g_return_if_fail(GTK_IS_WIDGET(widget));
	AdwToolbarViewPrivate *priv = tv_priv(self);
	if (gtk_widget_get_parent(widget) != NULL && gtk_widget_get_parent(widget) != priv->top_box) {
		g_warning("adw_toolbar_view_add_top_bar: widget already has a parent");
		return;
	}
	gtk_box_append(GTK_BOX(priv->top_box), widget);
	if (!g_object_get_data(G_OBJECT(widget), "dtk-toolbar-collapse-handler")) {
		gulong id = g_signal_connect(widget, "notify::visible",
					     G_CALLBACK(tv_bar_child_visible_changed), self);
		g_object_set_data(G_OBJECT(widget), "dtk-toolbar-collapse-handler",
				  GUINT_TO_POINTER((guint)id));
	}
	tv_update_collapse_style(priv->top_box);
	tv_update_undershoots(self);
	dtk_adw_queue_update(GTK_WIDGET(self));
}

void adw_toolbar_view_add_bottom_bar(AdwToolbarView *self, GtkWidget *widget)
{
	g_return_if_fail(ADW_IS_TOOLBAR_VIEW(self));
	g_return_if_fail(GTK_IS_WIDGET(widget));
	AdwToolbarViewPrivate *priv = tv_priv(self);
	if (gtk_widget_get_parent(widget) != NULL &&
	    gtk_widget_get_parent(widget) != priv->bottom_box) {
		g_warning("adw_toolbar_view_add_bottom_bar: widget already has a parent");
		return;
	}
	gtk_box_append(GTK_BOX(priv->bottom_box), widget);
	if (!g_object_get_data(G_OBJECT(widget), "dtk-toolbar-collapse-handler")) {
		gulong id = g_signal_connect(widget, "notify::visible",
					     G_CALLBACK(tv_bar_child_visible_changed), self);
		g_object_set_data(G_OBJECT(widget), "dtk-toolbar-collapse-handler",
				  GUINT_TO_POINTER((guint)id));
	}
	tv_update_collapse_style(priv->bottom_box);
	tv_update_undershoots(self);
	dtk_adw_queue_update(GTK_WIDGET(self));
}

void adw_toolbar_view_remove(AdwToolbarView *self, GtkWidget *widget)
{
	g_return_if_fail(ADW_IS_TOOLBAR_VIEW(self));
	g_return_if_fail(GTK_IS_WIDGET(widget));
	AdwToolbarViewPrivate *priv = tv_priv(self);
	GtkWidget *parent = gtk_widget_get_parent(widget);
	if (parent == priv->top_box || parent == priv->bottom_box) {
		gpointer stored = g_object_get_data(G_OBJECT(widget),
						    "dtk-toolbar-collapse-handler");
		if (stored) {
			g_signal_handler_disconnect(widget, (gulong)GPOINTER_TO_UINT(stored));
			g_object_set_data(G_OBJECT(widget), "dtk-toolbar-collapse-handler",
					  NULL);
		}
		gtk_box_remove(GTK_BOX(parent), widget);
	} else {
		return;
	}
	tv_update_collapse_style(priv->top_box);
	tv_update_collapse_style(priv->bottom_box);
	tv_update_undershoots(self);
	dtk_adw_queue_update(GTK_WIDGET(self));
}

AdwToolbarStyle adw_toolbar_view_get_top_bar_style(AdwToolbarView *self)
{
	g_return_val_if_fail(ADW_IS_TOOLBAR_VIEW(self), ADW_TOOLBAR_FLAT);
	return tv_priv(self)->top_style;
}

void adw_toolbar_view_set_top_bar_style(AdwToolbarView *self, AdwToolbarStyle style)
{
	g_return_if_fail(ADW_IS_TOOLBAR_VIEW(self));
	if (style != ADW_TOOLBAR_FLAT && style != ADW_TOOLBAR_RAISED &&
	    style != ADW_TOOLBAR_RAISED_BORDER)
		return;
	AdwToolbarViewPrivate *priv = tv_priv(self);
	if (priv->top_style == style)
		return;
	priv->top_style = style;
	tv_update_bar_style(priv->top_box, style);
	tv_update_undershoots(self);
	g_object_notify_by_pspec(G_OBJECT(self), tv_props[TV_PROP_TOP_BAR_STYLE]);
	dtk_adw_queue_update(GTK_WIDGET(self));
}

AdwToolbarStyle adw_toolbar_view_get_bottom_bar_style(AdwToolbarView *self)
{
	g_return_val_if_fail(ADW_IS_TOOLBAR_VIEW(self), ADW_TOOLBAR_FLAT);
	return tv_priv(self)->bottom_style;
}

void adw_toolbar_view_set_bottom_bar_style(AdwToolbarView *self, AdwToolbarStyle style)
{
	g_return_if_fail(ADW_IS_TOOLBAR_VIEW(self));
	if (style != ADW_TOOLBAR_FLAT && style != ADW_TOOLBAR_RAISED &&
	    style != ADW_TOOLBAR_RAISED_BORDER)
		return;
	AdwToolbarViewPrivate *priv = tv_priv(self);
	if (priv->bottom_style == style)
		return;
	priv->bottom_style = style;
	tv_update_bar_style(priv->bottom_box, style);
	tv_update_undershoots(self);
	g_object_notify_by_pspec(G_OBJECT(self), tv_props[TV_PROP_BOTTOM_BAR_STYLE]);
	dtk_adw_queue_update(GTK_WIDGET(self));
}

gboolean adw_toolbar_view_get_reveal_top_bars(AdwToolbarView *self)
{
	g_return_val_if_fail(ADW_IS_TOOLBAR_VIEW(self), FALSE);
	return tv_priv(self)->reveal_top;
}

void adw_toolbar_view_set_reveal_top_bars(AdwToolbarView *self, gboolean reveal)
{
	g_return_if_fail(ADW_IS_TOOLBAR_VIEW(self));
	AdwToolbarViewPrivate *priv = tv_priv(self);
	reveal = reveal != FALSE;
	if (priv->reveal_top == reveal)
		return;
	priv->reveal_top = reveal;
	if (priv->top_box)
		gtk_widget_set_child_visible(priv->top_box, reveal);
	g_object_notify_by_pspec(G_OBJECT(self), tv_props[TV_PROP_REVEAL_TOP_BARS]);
	dtk_adw_queue_update(GTK_WIDGET(self));
}

gboolean adw_toolbar_view_get_reveal_bottom_bars(AdwToolbarView *self)
{
	g_return_val_if_fail(ADW_IS_TOOLBAR_VIEW(self), FALSE);
	return tv_priv(self)->reveal_bottom;
}

void adw_toolbar_view_set_reveal_bottom_bars(AdwToolbarView *self, gboolean reveal)
{
	g_return_if_fail(ADW_IS_TOOLBAR_VIEW(self));
	AdwToolbarViewPrivate *priv = tv_priv(self);
	reveal = reveal != FALSE;
	if (priv->reveal_bottom == reveal)
		return;
	priv->reveal_bottom = reveal;
	if (priv->bottom_box)
		gtk_widget_set_child_visible(priv->bottom_box, reveal);
	g_object_notify_by_pspec(G_OBJECT(self), tv_props[TV_PROP_REVEAL_BOTTOM_BARS]);
	dtk_adw_queue_update(GTK_WIDGET(self));
}

gboolean adw_toolbar_view_get_extend_content_to_top_edge(AdwToolbarView *self)
{
	g_return_val_if_fail(ADW_IS_TOOLBAR_VIEW(self), FALSE);
	return tv_priv(self)->extend_top;
}

void adw_toolbar_view_set_extend_content_to_top_edge(AdwToolbarView *self, gboolean extend)
{
	g_return_if_fail(ADW_IS_TOOLBAR_VIEW(self));
	AdwToolbarViewPrivate *priv = tv_priv(self);
	extend = extend != FALSE;
	if (priv->extend_top == extend)
		return;
	priv->extend_top = extend;
	tv_update_undershoots(self);
	g_object_notify_by_pspec(G_OBJECT(self), tv_props[TV_PROP_EXTEND_TOP]);
	dtk_adw_queue_update(GTK_WIDGET(self));
}

gboolean adw_toolbar_view_get_extend_content_to_bottom_edge(AdwToolbarView *self)
{
	g_return_val_if_fail(ADW_IS_TOOLBAR_VIEW(self), FALSE);
	return tv_priv(self)->extend_bottom;
}

void adw_toolbar_view_set_extend_content_to_bottom_edge(AdwToolbarView *self,
							gboolean extend)
{
	g_return_if_fail(ADW_IS_TOOLBAR_VIEW(self));
	AdwToolbarViewPrivate *priv = tv_priv(self);
	extend = extend != FALSE;
	if (priv->extend_bottom == extend)
		return;
	priv->extend_bottom = extend;
	tv_update_undershoots(self);
	g_object_notify_by_pspec(G_OBJECT(self), tv_props[TV_PROP_EXTEND_BOTTOM]);
	dtk_adw_queue_update(GTK_WIDGET(self));
}

int adw_toolbar_view_get_top_bar_height(AdwToolbarView *self)
{
	g_return_val_if_fail(ADW_IS_TOOLBAR_VIEW(self), 0);
	return tv_priv(self)->top_height;
}

int adw_toolbar_view_get_bottom_bar_height(AdwToolbarView *self)
{
	g_return_val_if_fail(ADW_IS_TOOLBAR_VIEW(self), 0);
	return tv_priv(self)->bottom_height;
}

/* ================================================================== */
/* AdwHeaderBar                                                       */
/* ================================================================== */

struct _AdwHeaderBar {
	GtkWidget parent_instance;
};

typedef struct {
	GtkWidget *split_view;
	gboolean is_sidebar;
} HbSplitViewData;

typedef struct {
	GtkWidget *center_box;
	GtkWidget *start_box;
	GtkWidget *end_box;
	GtkWidget *start_controls;
	GtkWidget *end_controls;
	GtkWidget *back_button;
	GtkWidget *title_widget; /* borrowed, parented to center_box */
	GtkWidget *title_label;  /* owned reference + parented to center_box */
	gboolean show_start_title_buttons;
	gboolean show_end_title_buttons;
	gboolean show_back_button;
	gboolean show_title;
	AdwCenteringPolicy centering_policy;
	GtkSizeGroup *size_group;
	char *decoration_layout;
	gboolean dragging;
	double start_x;
	double start_y;
	double start_root_x;
	double start_root_y;
	gint64 last_press_time;
	double last_press_x;
	double last_press_y;
	GSList *split_views; /* HbSplitViewData* */
} AdwHeaderBarPrivate;

G_DEFINE_FINAL_TYPE_WITH_PRIVATE(AdwHeaderBar, adw_header_bar, GTK_TYPE_WIDGET)

enum {
	HB_PROP_0 = 3400,
	HB_PROP_TITLE_WIDGET,
	HB_PROP_SHOW_START_TITLE_BUTTONS,
	HB_PROP_SHOW_END_TITLE_BUTTONS,
	HB_PROP_SHOW_BACK_BUTTON,
	HB_PROP_DECORATION_LAYOUT,
	HB_PROP_CENTERING_POLICY,
	HB_PROP_SHOW_TITLE,
	N_HB_PROPS
};
static GParamSpec *hb_props[N_HB_PROPS];

static AdwHeaderBarPrivate *hb_priv(AdwHeaderBar *self)
{
	return g_type_instance_get_private((GTypeInstance *)self, ADW_TYPE_HEADER_BAR);
}

static AdwNavigationView *hb_find_navigation_view(AdwHeaderBar *self)
{
	for (GtkWidget *p = gtk_widget_get_parent(GTK_WIDGET(self)); p;
	     p = gtk_widget_get_parent(p)) {
		if (ADW_IS_NAVIGATION_VIEW(p))
			return ADW_NAVIGATION_VIEW(p);
	}
	return NULL;
}

static AdwDialog *hb_find_dialog(AdwHeaderBar *self)
{
	for (GtkWidget *p = gtk_widget_get_parent(GTK_WIDGET(self)); p;
	     p = gtk_widget_get_parent(p)) {
		if (ADW_IS_DIALOG(p))
			return ADW_DIALOG(p);
	}
	return NULL;
}

static gboolean hb_in_preferences_dialog(AdwHeaderBar *self)
{
	for (GtkWidget *p = gtk_widget_get_parent(GTK_WIDGET(self)); p;
	     p = gtk_widget_get_parent(p)) {
		if (ADW_IS_PREFERENCES_DIALOG(p))
			return TRUE;
	}
	return FALSE;
}

static void hb_back_clicked(GtkButton *button, gpointer user_data)
{
	(void)button;
	AdwHeaderBar *self = ADW_HEADER_BAR(user_data);
	AdwNavigationView *view = hb_find_navigation_view(self);
	if (view)
		adw_navigation_view_pop(view);
}

static void hb_update_title(AdwHeaderBar *self)
{
	AdwHeaderBarPrivate *priv = hb_priv(self);
	if (!priv->title_label)
		return;
	if (priv->title_widget) {
		gtk_widget_set_visible(priv->title_label, FALSE);
		gtk_widget_set_visible(priv->title_widget, priv->show_title);
		return;
	}
	/* AdwPreferencesDialog renders its own sheet title and navigation back
	 * button; header bars embedded in its pages (e.g. action rows with
	 * Cancel/Select) should not repeat the page title. */
	if (hb_in_preferences_dialog(self)) {
		gtk_widget_set_visible(priv->title_label, FALSE);
		return;
	}
	const char *title = NULL;
	AdwNavigationView *view = hb_find_navigation_view(self);
	if (view) {
		AdwNavigationPage *page = adw_navigation_view_get_visible_page(view);
		if (page) {
			const char *pt = adw_navigation_page_get_title(page);
			if (pt && *pt)
				title = pt;
		}
	}
	if (!title) {
		AdwDialog *dialog = hb_find_dialog(self);
		if (dialog) {
			const char *dt = adw_dialog_get_title(dialog);
			if (dt && *dt)
				title = dt;
		}
	}
	if (!title) {
		GtkRoot *root = gtk_widget_get_root(GTK_WIDGET(self));
		if (root && GTK_IS_WINDOW(root)) {
			const char *wt = gtk_window_get_title(GTK_WINDOW(root));
			if (wt && *wt)
				title = wt;
		}
	}
	if (!title)
		title = "";
	if (g_strcmp0(gtk_label_get_text(GTK_LABEL(priv->title_label)), title) != 0)
		gtk_label_set_text(GTK_LABEL(priv->title_label), title);
	gtk_widget_set_visible(priv->title_label, priv->show_title);
}

static void hb_update_box_visibility(GtkWidget *box)
{
	if (!box)
		return;
	gboolean has_visible = FALSE;
	for (GtkWidget *child = gtk_widget_get_first_child(box); child;
	     child = gtk_widget_get_next_sibling(child)) {
		if (gtk_widget_get_visible(child)) {
			has_visible = TRUE;
			break;
		}
	}
	gtk_widget_set_visible(box, has_visible);
}

static void hb_child_visible_changed(GtkWidget *child, GParamSpec *pspec, gpointer data)
{
	(void)child;
	(void)pspec;
	hb_update_box_visibility(GTK_WIDGET(data));
}

static void hb_watch_child_visibility(GtkWidget *box, GtkWidget *child)
{
	if (g_object_get_data(G_OBJECT(child), "dtk-hb-vis-handler"))
		return;
	gulong id = g_signal_connect(child, "notify::visible",
				     G_CALLBACK(hb_child_visible_changed), box);
	g_object_set_data(G_OBJECT(child), "dtk-hb-vis-handler",
			  GUINT_TO_POINTER((guint)id));
}

static void hb_unwatch_child_visibility(GtkWidget *child)
{
	gpointer stored = g_object_get_data(G_OBJECT(child), "dtk-hb-vis-handler");
	if (stored) {
		g_signal_handler_disconnect(child, (gulong)GPOINTER_TO_UINT(stored));
		g_object_set_data(G_OBJECT(child), "dtk-hb-vis-handler", NULL);
	}
}

/* Mirrors upstream AdwHeaderBar title button visibility inside split views.
 * A header bar inside a sidebar/content pane of an AdwNavigationSplitView or
 * AdwOverlaySplitView only shows start/end window controls at the window
 * edges; all interior panes stay without close/minimize/maximize buttons. */
static gboolean hb_title_buttons_visible(AdwHeaderBar *self, gboolean start)
{
	AdwHeaderBarPrivate *priv = hb_priv(self);
	gboolean show = start ? priv->show_start_title_buttons :
				priv->show_end_title_buttons;

	for (GSList *l = priv->split_views; l; l = l->next) {
		HbSplitViewData *data = l->data;
		if (ADW_IS_NAVIGATION_SPLIT_VIEW(data->split_view)) {
			AdwNavigationSplitView *sv =
				ADW_NAVIGATION_SPLIT_VIEW(data->split_view);
			gboolean collapsed = adw_navigation_split_view_get_collapsed(sv);
			GtkPackType pos =
				adw_navigation_split_view_get_sidebar_position(sv);
			if (start) {
				if (data->is_sidebar)
					show &= collapsed || pos == GTK_PACK_START;
				else
					show &= collapsed || pos == GTK_PACK_END;
			} else {
				if (data->is_sidebar)
					show &= collapsed || pos == GTK_PACK_END;
				else
					show &= collapsed || pos == GTK_PACK_START;
			}
		} else if (ADW_IS_OVERLAY_SPLIT_VIEW(data->split_view)) {
			AdwOverlaySplitView *sv =
				ADW_OVERLAY_SPLIT_VIEW(data->split_view);
			gboolean collapsed = adw_overlay_split_view_get_collapsed(sv);
			gboolean show_sidebar =
				adw_overlay_split_view_get_show_sidebar(sv);
			GtkPackType pos =
				adw_overlay_split_view_get_sidebar_position(sv);
			if (start) {
				if (data->is_sidebar)
					show &= pos == GTK_PACK_START;
				else
					show &= collapsed || !show_sidebar ||
						pos == GTK_PACK_END;
			} else {
				if (data->is_sidebar)
					show &= pos == GTK_PACK_END;
				else
					show &= collapsed || !show_sidebar ||
						pos == GTK_PACK_START;
			}
		}
	}

	/* Inside an AdwDialog, header bars only ever show the dialog close
	 * control at the end; window minimize/maximize/start controls and
	 * dialog header bars never duplicate the outer window controls. */
	if (start && hb_find_dialog(self))
		show = FALSE;
	return show;
}

static void hb_sync_split_views(AdwHeaderBar *self);

static void hb_update_buttons(AdwHeaderBar *self)
{
	AdwHeaderBarPrivate *priv = hb_priv(self);
	hb_sync_split_views(self);
	const char *layout = hb_find_dialog(self) ? ":close" :
						    priv->decoration_layout;
	gboolean show_start = hb_title_buttons_visible(self, TRUE);
	gboolean show_end = hb_title_buttons_visible(self, FALSE);
	if (priv->start_controls) {
		gtk_window_controls_set_decoration_layout(
			GTK_WINDOW_CONTROLS(priv->start_controls), layout);
		gtk_widget_set_visible(priv->start_controls,
				       show_start &&
					       !gtk_window_controls_get_empty(
						       GTK_WINDOW_CONTROLS(priv->start_controls)));
	}
	if (priv->end_controls) {
		gtk_window_controls_set_decoration_layout(
			GTK_WINDOW_CONTROLS(priv->end_controls), layout);
		gtk_widget_set_visible(priv->end_controls,
				       show_end &&
					       !gtk_window_controls_get_empty(
						       GTK_WINDOW_CONTROLS(priv->end_controls)));
	}
	AdwNavigationView *view = hb_find_navigation_view(self);
	gboolean can_pop = view ? dtk_adw_navigation_view_can_pop(view) : FALSE;
	if (priv->back_button)
		gtk_widget_set_visible(priv->back_button,
				       priv->show_back_button && can_pop);
	hb_update_box_visibility(priv->start_box);
	hb_update_box_visibility(priv->end_box);
}

static void hb_split_view_changed(AdwHeaderBar *self)
{
	hb_update_buttons(self);
	dtk_adw_queue_update(GTK_WIDGET(self));
}

static void hb_clear_split_views(AdwHeaderBar *self)
{
	AdwHeaderBarPrivate *priv = hb_priv(self);
	for (GSList *l = priv->split_views; l; l = l->next) {
		HbSplitViewData *data = l->data;
		if (data->split_view) {
			g_signal_handlers_disconnect_by_func(
				data->split_view, hb_split_view_changed, self);
		}
		g_free(data);
	}
	g_clear_pointer(&priv->split_views, g_slist_free);
}

static void hb_sync_split_views(AdwHeaderBar *self)
{
	AdwHeaderBarPrivate *priv = hb_priv(self);
	GtkWidget *widget = GTK_WIDGET(self);
	GSList *fresh = NULL;

	for (GtkWidget *p = gtk_widget_get_parent(widget); p;
	     p = gtk_widget_get_parent(p)) {
		if (GTK_IS_NATIVE(p))
			break;
		GtkWidget *split_view = NULL;
		gboolean is_sidebar = FALSE;
		if (ADW_IS_NAVIGATION_SPLIT_VIEW(p)) {
			split_view = p;
			AdwNavigationPage *sidebar =
				adw_navigation_split_view_get_sidebar(
					ADW_NAVIGATION_SPLIT_VIEW(split_view));
			if (sidebar)
				is_sidebar = widget == GTK_WIDGET(sidebar) ||
					     gtk_widget_is_ancestor(widget,
								    GTK_WIDGET(sidebar));
		} else if (ADW_IS_OVERLAY_SPLIT_VIEW(p)) {
			split_view = p;
			GtkWidget *sidebar =
				adw_overlay_split_view_get_sidebar(
					ADW_OVERLAY_SPLIT_VIEW(split_view));
			is_sidebar = sidebar && (widget == sidebar ||
						 gtk_widget_is_ancestor(widget, sidebar));
		}
		if (split_view) {
			HbSplitViewData *data = g_new0(HbSplitViewData, 1);
			data->split_view = split_view;
			data->is_sidebar = is_sidebar;
			fresh = g_slist_prepend(fresh, data);
		}
	}

	gboolean same = TRUE;
	GSList *a = priv->split_views;
	GSList *b = fresh;
	while (a && b) {
		HbSplitViewData *da = a->data;
		HbSplitViewData *db = b->data;
		if (da->split_view != db->split_view ||
		    da->is_sidebar != db->is_sidebar) {
			same = FALSE;
			break;
		}
		a = a->next;
		b = b->next;
	}
	if (same && (a || b))
		same = FALSE;
	if (same) {
		for (GSList *l = fresh; l; l = l->next)
			g_free(l->data);
		g_slist_free(fresh);
		return;
	}

	hb_clear_split_views(self);
	priv->split_views = fresh;
	for (GSList *l = fresh; l; l = l->next) {
		HbSplitViewData *data = l->data;
		g_signal_connect_swapped(data->split_view, "notify::collapsed",
					 G_CALLBACK(hb_split_view_changed), self);
		g_signal_connect_swapped(data->split_view, "notify::sidebar-position",
					 G_CALLBACK(hb_split_view_changed), self);
		if (ADW_IS_OVERLAY_SPLIT_VIEW(data->split_view))
			g_signal_connect_swapped(data->split_view, "notify::show-sidebar",
						 G_CALLBACK(hb_split_view_changed), self);
	}
}

static void adw_header_bar_realize(GtkWidget *widget)
{
	AdwHeaderBar *self = ADW_HEADER_BAR(widget);
	hb_sync_split_views(self);
	hb_update_title(self);
	hb_update_buttons(self);
	dtk_adw_queue_update(widget);
}

static void adw_header_bar_unrealize(GtkWidget *widget)
{
	hb_clear_split_views(ADW_HEADER_BAR(widget));
}

static void adw_header_bar_get_property(GObject *object, guint prop_id, GValue *value,
					GParamSpec *pspec)
{
	(void)pspec;
	AdwHeaderBar *self = ADW_HEADER_BAR(object);
	AdwHeaderBarPrivate *priv = hb_priv(self);
	switch (prop_id) {
	case HB_PROP_TITLE_WIDGET:
		g_value_set_object(value, priv->title_widget);
		break;
	case HB_PROP_SHOW_START_TITLE_BUTTONS:
		g_value_set_boolean(value, priv->show_start_title_buttons);
		break;
	case HB_PROP_SHOW_END_TITLE_BUTTONS:
		g_value_set_boolean(value, priv->show_end_title_buttons);
		break;
	case HB_PROP_SHOW_BACK_BUTTON:
		g_value_set_boolean(value, priv->show_back_button);
		break;
	case HB_PROP_DECORATION_LAYOUT:
		g_value_set_string(value, priv->decoration_layout);
		break;
	case HB_PROP_CENTERING_POLICY:
		g_value_set_int(value, (int)priv->centering_policy);
		break;
	case HB_PROP_SHOW_TITLE:
		g_value_set_boolean(value, priv->show_title);
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
		break;
	}
}

static void adw_header_bar_set_property(GObject *object, guint prop_id,
					const GValue *value, GParamSpec *pspec)
{
	(void)pspec;
	AdwHeaderBar *self = ADW_HEADER_BAR(object);
	switch (prop_id) {
	case HB_PROP_TITLE_WIDGET:
		adw_header_bar_set_title_widget(self, g_value_get_object(value));
		break;
	case HB_PROP_SHOW_START_TITLE_BUTTONS:
		adw_header_bar_set_show_start_title_buttons(self, g_value_get_boolean(value));
		break;
	case HB_PROP_SHOW_END_TITLE_BUTTONS:
		adw_header_bar_set_show_end_title_buttons(self, g_value_get_boolean(value));
		break;
	case HB_PROP_SHOW_BACK_BUTTON:
		adw_header_bar_set_show_back_button(self, g_value_get_boolean(value));
		break;
	case HB_PROP_DECORATION_LAYOUT:
		adw_header_bar_set_decoration_layout(self, g_value_get_string(value));
		break;
	case HB_PROP_CENTERING_POLICY:
		adw_header_bar_set_centering_policy(self, g_value_get_int(value));
		break;
	case HB_PROP_SHOW_TITLE:
		adw_header_bar_set_show_title(self, g_value_get_boolean(value));
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
		break;
	}
}

static void adw_header_bar_measure(GtkWidget *widget, GtkOrientation orientation,
				   int for_size, int *minimum, int *natural,
				   int *minimum_baseline, int *natural_baseline)
{
	AdwHeaderBar *self = ADW_HEADER_BAR(widget);
	AdwHeaderBarPrivate *priv = hb_priv(self);
	hb_update_title(self);
	hb_update_buttons(self);
	int cmin = 0, cnat = 0, cminb = -1, cnatb = -1;
	if (priv->center_box && gtk_widget_should_layout(priv->center_box)) {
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
		gtk_widget_measure(priv->center_box, orientation, child_for, &cmin, &cnat,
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

static void adw_header_bar_size_allocate(GtkWidget *widget, int width, int height,
					 int baseline)
{
	AdwHeaderBar *self = ADW_HEADER_BAR(widget);
	AdwHeaderBarPrivate *priv = hb_priv(self);
	hb_update_title(self);
	hb_update_buttons(self);
	if (!priv->center_box || !gtk_widget_should_layout(priv->center_box))
		return;
	const DtkCssStyle *css = dtk_widget_get_css_style(widget);
	int cw = width - css->padding_left - css->padding_right;
	int ch = height - css->padding_top - css->padding_bottom;
	if (cw < 0)
		cw = 0;
	if (ch < 0)
		ch = 0;
	dtk_widget_layout_child(widget, priv->center_box, css->padding_left,
				css->padding_top, cw, ch, baseline);
}

static void adw_header_bar_snapshot(GtkWidget *widget, GtkSnapshot *snapshot)
{
	AdwHeaderBar *self = ADW_HEADER_BAR(widget);
	hb_update_title(self);
	hb_update_buttons(self);
	dtk_widget_paint_background(widget, snapshot, 0.0f);
	dtk_widget_snapshot_children(widget, snapshot);
}

static gboolean adw_header_bar_pointer_press(GtkWidget *widget, double x, double y)
{
	AdwHeaderBar *self = ADW_HEADER_BAR(widget);
	AdwHeaderBarPrivate *priv = hb_priv(self);
	double root_x = x, root_y = y;
	GtkRoot *root = gtk_widget_get_root(widget);

	if (!gtk_widget_is_sensitive(widget) || !gtk_widget_contains(widget, x, y))
		return FALSE;
	gint64 now = g_get_monotonic_time();
	if (priv->last_press_time > 0 && now - priv->last_press_time <= 400000 &&
	    fabs(x - priv->last_press_x) < 8.0 && fabs(y - priv->last_press_y) < 8.0) {
		priv->last_press_time = 0;
		priv->dragging = FALSE;
		if (root && GTK_IS_WINDOW(root)) {
			if (gtk_window_is_maximized(GTK_WINDOW(root)))
				gtk_window_unmaximize(GTK_WINDOW(root));
			else
				gtk_window_maximize(GTK_WINDOW(root));
		}
		return TRUE;
	}
	priv->last_press_time = now;
	priv->last_press_x = x;
	priv->last_press_y = y;
	if (root) {
		graphene_point_t p;

		if (gtk_widget_compute_point(widget, GTK_WIDGET(root),
					     &GRAPHENE_POINT_INIT((float)x, (float)y), &p)) {
			root_x = p.x;
			root_y = p.y;
		}
		GtkNative *native = gtk_widget_get_native(widget);
		if (native) {
			double tx = 0.0, ty = 0.0;
			gtk_native_get_surface_transform(native, &tx, &ty);
			root_x += tx;
			root_y += ty;
		}
	}
	priv->dragging = TRUE;
	priv->start_x = x;
	priv->start_y = y;
	priv->start_root_x = root_x;
	priv->start_root_y = root_y;
	return TRUE;
}

static gboolean adw_header_bar_pointer_release(GtkWidget *widget, double x, double y)
{
	AdwHeaderBar *self = ADW_HEADER_BAR(widget);

	hb_priv(self)->dragging = FALSE;
	return gtk_widget_is_sensitive(widget) && gtk_widget_contains(widget, x, y);
}

static void adw_header_bar_pointer_cancel(GtkWidget *widget)
{
	hb_priv(ADW_HEADER_BAR(widget))->dragging = FALSE;
}

static gboolean adw_header_bar_pointer_motion(GtkWidget *widget, double x, double y)
{
	AdwHeaderBar *self = ADW_HEADER_BAR(widget);
	AdwHeaderBarPrivate *priv = hb_priv(self);

	if (!priv->dragging)
		return FALSE;
	double dx = x - priv->start_x;
	double dy = y - priv->start_y;
	if (dx * dx + dy * dy < DTK_WIDGET_DRAG_THRESHOLD * DTK_WIDGET_DRAG_THRESHOLD)
		return TRUE;
	priv->dragging = FALSE;
	GtkNative *native = gtk_widget_get_native(widget);
	if (native) {
		GdkSurface *surface = gtk_native_get_surface(native);
		if (surface && GDK_IS_SURFACE(surface) && !gdk_surface_is_destroyed(surface)) {
			gdk_toplevel_begin_move(GDK_TOPLEVEL(surface), NULL, GDK_BUTTON_PRIMARY,
						priv->start_root_x, priv->start_root_y, 0);
		}
	}
	return TRUE;
}

static void adw_header_bar_dispose(GObject *object)
{
	AdwHeaderBar *self = ADW_HEADER_BAR(object);
	AdwHeaderBarPrivate *priv = hb_priv(self);
	hb_clear_split_views(self);
	priv->center_box = NULL;
	priv->start_box = NULL;
	priv->end_box = NULL;
	priv->start_controls = NULL;
	priv->end_controls = NULL;
	priv->back_button = NULL;
	priv->title_widget = NULL;
	g_clear_object(&priv->title_label);
	g_clear_object(&priv->size_group);
	g_clear_pointer(&priv->decoration_layout, g_free);
	G_OBJECT_CLASS(adw_header_bar_parent_class)->dispose(object);
}

static void adw_header_bar_class_init(AdwHeaderBarClass *klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS(klass);
	GtkWidgetClass *widget_class = GTK_WIDGET_CLASS(klass);
	object_class->get_property = adw_header_bar_get_property;
	object_class->set_property = adw_header_bar_set_property;
	object_class->dispose = adw_header_bar_dispose;
	widget_class->realize = adw_header_bar_realize;
	widget_class->unrealize = adw_header_bar_unrealize;
	widget_class->measure = adw_header_bar_measure;
	widget_class->size_allocate = adw_header_bar_size_allocate;
	widget_class->snapshot = adw_header_bar_snapshot;
	widget_class->pointer_press = adw_header_bar_pointer_press;
	widget_class->pointer_release = adw_header_bar_pointer_release;
	widget_class->pointer_motion = adw_header_bar_pointer_motion;
	widget_class->pointer_cancel = adw_header_bar_pointer_cancel;
	gtk_widget_class_set_css_name(widget_class, "headerbar");

	hb_props[HB_PROP_TITLE_WIDGET] =
		g_param_spec_object("title-widget", "Title widget", "Title widget",
				    GTK_TYPE_WIDGET, G_PARAM_READWRITE);
	hb_props[HB_PROP_SHOW_START_TITLE_BUTTONS] =
		g_param_spec_boolean("show-start-title-buttons", "Show start title buttons",
				     "Show start title buttons", TRUE, G_PARAM_READWRITE);
	hb_props[HB_PROP_SHOW_END_TITLE_BUTTONS] =
		g_param_spec_boolean("show-end-title-buttons", "Show end title buttons",
				     "Show end title buttons", TRUE, G_PARAM_READWRITE);
	hb_props[HB_PROP_SHOW_BACK_BUTTON] =
		g_param_spec_boolean("show-back-button", "Show back button",
				     "Show back button", TRUE, G_PARAM_READWRITE);
	hb_props[HB_PROP_DECORATION_LAYOUT] =
		g_param_spec_string("decoration-layout", "Decoration layout",
				    "Decoration layout", NULL, G_PARAM_READWRITE);
	hb_props[HB_PROP_CENTERING_POLICY] =
		g_param_spec_int("centering-policy", "Centering policy", "Centering policy",
				 ADW_CENTERING_POLICY_LOOSE, ADW_CENTERING_POLICY_STRICT,
				 ADW_CENTERING_POLICY_LOOSE, G_PARAM_READWRITE);
	hb_props[HB_PROP_SHOW_TITLE] =
		g_param_spec_boolean("show-title", "Show title", "Show title", TRUE,
				     G_PARAM_READWRITE);
	g_object_class_install_properties(object_class, N_HB_PROPS, hb_props);
}

static void adw_header_bar_init(AdwHeaderBar *self)
{
	AdwHeaderBarPrivate *priv = hb_priv(self);
	priv->show_start_title_buttons = TRUE;
	priv->show_end_title_buttons = TRUE;
	priv->show_back_button = TRUE;
	priv->show_title = TRUE;
	priv->centering_policy = ADW_CENTERING_POLICY_LOOSE;
	priv->decoration_layout = NULL;
	priv->title_widget = NULL;
	priv->dragging = FALSE;

	priv->center_box = gtk_center_box_new();
	gtk_widget_set_parent(priv->center_box, GTK_WIDGET(self));

	priv->size_group = gtk_size_group_new(GTK_SIZE_GROUP_HORIZONTAL);
	gtk_center_box_set_shrink_center_last(GTK_CENTER_BOX(priv->center_box), FALSE);

	priv->start_box = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
	gtk_widget_add_css_class(priv->start_box, "start");
	gtk_widget_set_valign(priv->start_box, GTK_ALIGN_CENTER);
	gtk_widget_set_margin_end(priv->start_box, 6);
	priv->start_controls = gtk_window_controls_new(GTK_PACK_START);
	gtk_box_append(GTK_BOX(priv->start_box), priv->start_controls);

	priv->back_button = gtk_button_new_from_icon_name("go-previous-symbolic");
	gtk_widget_add_css_class(priv->back_button, "flat");
	gtk_widget_add_css_class(priv->back_button, "back");
	gtk_widget_add_css_class(priv->back_button, "back-button");
	gtk_widget_set_valign(priv->back_button, GTK_ALIGN_CENTER);
	gtk_widget_set_tooltip_text(priv->back_button, "Back");
	gtk_widget_set_accessible_role(priv->back_button, GTK_ACCESSIBLE_ROLE_BUTTON);
	gtk_accessible_update_property(GTK_ACCESSIBLE(priv->back_button),
				       GTK_ACCESSIBLE_PROPERTY_LABEL, "Back", -1);
	gtk_widget_set_visible(priv->back_button, FALSE);
	g_signal_connect(priv->back_button, "clicked", G_CALLBACK(hb_back_clicked), self);
	gtk_box_append(GTK_BOX(priv->start_box), priv->back_button);

	priv->end_box = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
	gtk_widget_add_css_class(priv->end_box, "end");
	gtk_widget_set_valign(priv->end_box, GTK_ALIGN_CENTER);
	gtk_widget_set_margin_start(priv->end_box, 6);
	priv->end_controls = gtk_window_controls_new(GTK_PACK_END);
	gtk_box_append(GTK_BOX(priv->end_box), priv->end_controls);

	gtk_center_box_set_start_widget(GTK_CENTER_BOX(priv->center_box), priv->start_box);
	gtk_center_box_set_end_widget(GTK_CENTER_BOX(priv->center_box), priv->end_box);

	GtkWidget *label = gtk_label_new("");
	gtk_widget_add_css_class(label, "title");
	gtk_label_set_xalign(GTK_LABEL(label), 0.5f);
	gtk_label_set_justify(GTK_LABEL(label), GTK_JUSTIFY_CENTER);
	gtk_label_set_ellipsize(GTK_LABEL(label), PANGO_ELLIPSIZE_END);
	gtk_widget_set_visible(label, FALSE);
	g_object_ref_sink(label);
	priv->title_label = label;
	gtk_center_box_set_center_widget(GTK_CENTER_BOX(priv->center_box), label);
}

GtkWidget *adw_header_bar_new(void)
{
	return g_object_new(ADW_TYPE_HEADER_BAR, NULL);
}

void adw_header_bar_pack_start(AdwHeaderBar *self, GtkWidget *child)
{
	g_return_if_fail(ADW_IS_HEADER_BAR(self));
	g_return_if_fail(GTK_IS_WIDGET(child));
	AdwHeaderBarPrivate *priv = hb_priv(self);
	gtk_box_append(GTK_BOX(priv->start_box), child);
	hb_watch_child_visibility(priv->start_box, child);
	hb_update_box_visibility(priv->start_box);
	dtk_adw_queue_update(GTK_WIDGET(self));
}

void adw_header_bar_pack_end(AdwHeaderBar *self, GtkWidget *child)
{
	g_return_if_fail(ADW_IS_HEADER_BAR(self));
	g_return_if_fail(GTK_IS_WIDGET(child));
	AdwHeaderBarPrivate *priv = hb_priv(self);
	/* Match upstream: end children are prepended so the automatic window
	 * controls stay at the far end of the box. */
	gtk_box_prepend(GTK_BOX(priv->end_box), child);
	hb_watch_child_visibility(priv->end_box, child);
	hb_update_box_visibility(priv->end_box);
	dtk_adw_queue_update(GTK_WIDGET(self));
}

void adw_header_bar_remove(AdwHeaderBar *self, GtkWidget *child)
{
	g_return_if_fail(ADW_IS_HEADER_BAR(self));
	g_return_if_fail(GTK_IS_WIDGET(child));
	AdwHeaderBarPrivate *priv = hb_priv(self);
	GtkWidget *parent = gtk_widget_get_parent(child);
	if (parent == priv->start_box || parent == priv->end_box) {
		hb_unwatch_child_visibility(child);
		gtk_widget_unparent(child);
		hb_update_box_visibility(priv->start_box);
		hb_update_box_visibility(priv->end_box);
		dtk_adw_queue_update(GTK_WIDGET(self));
	}
}

GtkWidget *adw_header_bar_get_title_widget(AdwHeaderBar *self)
{
	g_return_val_if_fail(ADW_IS_HEADER_BAR(self), NULL);
	return hb_priv(self)->title_widget;
}

void adw_header_bar_set_title_widget(AdwHeaderBar *self, GtkWidget *title_widget)
{
	g_return_if_fail(ADW_IS_HEADER_BAR(self));
	g_return_if_fail(!title_widget || GTK_IS_WIDGET(title_widget));
	AdwHeaderBarPrivate *priv = hb_priv(self);
	if (priv->title_widget == title_widget)
		return;
	priv->title_widget = title_widget;
	if (title_widget) {
		if (gtk_widget_get_parent(title_widget) != NULL) {
			g_warning("adw_header_bar_set_title_widget: widget already has a parent");
			priv->title_widget = NULL;
			return;
		}
		gtk_widget_set_visible(title_widget, TRUE);
		gtk_center_box_set_center_widget(GTK_CENTER_BOX(priv->center_box),
						 title_widget);
	} else {
		gtk_center_box_set_center_widget(GTK_CENTER_BOX(priv->center_box),
						 priv->title_label);
	}
	hb_update_title(self);
	g_object_notify_by_pspec(G_OBJECT(self), hb_props[HB_PROP_TITLE_WIDGET]);
	dtk_adw_queue_update(GTK_WIDGET(self));
}

gboolean adw_header_bar_get_show_start_title_buttons(AdwHeaderBar *self)
{
	g_return_val_if_fail(ADW_IS_HEADER_BAR(self), FALSE);
	return hb_priv(self)->show_start_title_buttons;
}

void adw_header_bar_set_show_start_title_buttons(AdwHeaderBar *self, gboolean setting)
{
	g_return_if_fail(ADW_IS_HEADER_BAR(self));
	AdwHeaderBarPrivate *priv = hb_priv(self);
	setting = setting != FALSE;
	if (priv->show_start_title_buttons == setting)
		return;
	priv->show_start_title_buttons = setting;
	hb_update_buttons(self);
	g_object_notify_by_pspec(G_OBJECT(self), hb_props[HB_PROP_SHOW_START_TITLE_BUTTONS]);
	dtk_adw_queue_update(GTK_WIDGET(self));
}

gboolean adw_header_bar_get_show_end_title_buttons(AdwHeaderBar *self)
{
	g_return_val_if_fail(ADW_IS_HEADER_BAR(self), FALSE);
	return hb_priv(self)->show_end_title_buttons;
}

void adw_header_bar_set_show_end_title_buttons(AdwHeaderBar *self, gboolean setting)
{
	g_return_if_fail(ADW_IS_HEADER_BAR(self));
	AdwHeaderBarPrivate *priv = hb_priv(self);
	setting = setting != FALSE;
	if (priv->show_end_title_buttons == setting)
		return;
	priv->show_end_title_buttons = setting;
	hb_update_buttons(self);
	g_object_notify_by_pspec(G_OBJECT(self), hb_props[HB_PROP_SHOW_END_TITLE_BUTTONS]);
	dtk_adw_queue_update(GTK_WIDGET(self));
}

gboolean adw_header_bar_get_show_back_button(AdwHeaderBar *self)
{
	g_return_val_if_fail(ADW_IS_HEADER_BAR(self), FALSE);
	return hb_priv(self)->show_back_button;
}

void adw_header_bar_set_show_back_button(AdwHeaderBar *self, gboolean show_back_button)
{
	g_return_if_fail(ADW_IS_HEADER_BAR(self));
	AdwHeaderBarPrivate *priv = hb_priv(self);
	show_back_button = show_back_button != FALSE;
	if (priv->show_back_button == show_back_button)
		return;
	priv->show_back_button = show_back_button;
	hb_update_buttons(self);
	g_object_notify_by_pspec(G_OBJECT(self), hb_props[HB_PROP_SHOW_BACK_BUTTON]);
	dtk_adw_queue_update(GTK_WIDGET(self));
}

const char *adw_header_bar_get_decoration_layout(AdwHeaderBar *self)
{
	g_return_val_if_fail(ADW_IS_HEADER_BAR(self), NULL);
	return hb_priv(self)->decoration_layout;
}

void adw_header_bar_set_decoration_layout(AdwHeaderBar *self, const char *layout)
{
	g_return_if_fail(ADW_IS_HEADER_BAR(self));
	AdwHeaderBarPrivate *priv = hb_priv(self);
	if (g_strcmp0(priv->decoration_layout, layout) == 0)
		return;
	g_free(priv->decoration_layout);
	priv->decoration_layout = g_strdup(layout);
	hb_update_buttons(self);
	g_object_notify_by_pspec(G_OBJECT(self), hb_props[HB_PROP_DECORATION_LAYOUT]);
	dtk_adw_queue_update(GTK_WIDGET(self));
}

AdwCenteringPolicy adw_header_bar_get_centering_policy(AdwHeaderBar *self)
{
	g_return_val_if_fail(ADW_IS_HEADER_BAR(self), ADW_CENTERING_POLICY_LOOSE);
	return hb_priv(self)->centering_policy;
}

void adw_header_bar_set_centering_policy(AdwHeaderBar *self,
					 AdwCenteringPolicy centering_policy)
{
	g_return_if_fail(ADW_IS_HEADER_BAR(self));
	if (centering_policy != ADW_CENTERING_POLICY_STRICT)
		centering_policy = ADW_CENTERING_POLICY_LOOSE;
	AdwHeaderBarPrivate *priv = hb_priv(self);
	if (priv->centering_policy == centering_policy)
		return;
	priv->centering_policy = centering_policy;
	if (priv->size_group && priv->start_box && priv->end_box) {
		if (centering_policy == ADW_CENTERING_POLICY_STRICT) {
			gtk_size_group_add_widget(priv->size_group, priv->start_box);
			gtk_size_group_add_widget(priv->size_group, priv->end_box);
		} else {
			gtk_size_group_remove_widget(priv->size_group, priv->start_box);
			gtk_size_group_remove_widget(priv->size_group, priv->end_box);
		}
	}
	g_object_notify_by_pspec(G_OBJECT(self), hb_props[HB_PROP_CENTERING_POLICY]);
	dtk_adw_queue_update(GTK_WIDGET(self));
}

gboolean adw_header_bar_get_show_title(AdwHeaderBar *self)
{
	g_return_val_if_fail(ADW_IS_HEADER_BAR(self), FALSE);
	return hb_priv(self)->show_title;
}

void adw_header_bar_set_show_title(AdwHeaderBar *self, gboolean show_title)
{
	g_return_if_fail(ADW_IS_HEADER_BAR(self));
	AdwHeaderBarPrivate *priv = hb_priv(self);
	show_title = show_title != FALSE;
	if (priv->show_title == show_title)
		return;
	priv->show_title = show_title;
	hb_update_title(self);
	g_object_notify_by_pspec(G_OBJECT(self), hb_props[HB_PROP_SHOW_TITLE]);
	dtk_adw_queue_update(GTK_WIDGET(self));
}
