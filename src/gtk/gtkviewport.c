/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK GtkViewport — scrollable clipped container.
 *
 * The viewport measures its child, allocates it to at least the viewport
 * inner size (and at least its minimum size), configures its horizontal and
 * vertical adjustments, transparently clips painting and translates the child
 * by the rounded adjustment offsets. Adjustment changes trigger an immediate
 * child re-allocation so hit-testing stays in sync with painting.
 */
#include "gtk-private.h"

#include <math.h>

struct _GtkViewport {
	GtkWidget parent_instance;
};

typedef struct {
	GtkWidget *child;
	GtkAdjustment *hadjustment;
	GtkAdjustment *vadjustment;
	gulong h_handler;
	gulong v_handler;
	gboolean scroll_to_focus;
	gboolean configuring;
	int content_w;
	int content_h;
	int viewport_w;
	int viewport_h;
} GtkViewportPrivate;

static GParamSpec *viewport_props[5];

enum {
	VPROP_0 = 0,
	VPROP_HADJUSTMENT,
	VPROP_VADJUSTMENT,
	VPROP_SCROLL_TO_FOCUS,
	VPROP_CHILD,
	N_VIEWPORT_PROPS
};

G_DEFINE_FINAL_TYPE_WITH_PRIVATE(GtkViewport, gtk_viewport, GTK_TYPE_WIDGET)

static GtkViewportPrivate *viewport_priv(GtkViewport *self)
{
	return g_type_instance_get_private((GTypeInstance *)self, GTK_TYPE_VIEWPORT);
}

static void viewport_apply_scroll(GtkViewport *self)
{
	GtkViewportPrivate *priv = viewport_priv(self);
	if (!priv->child || !gtk_widget_should_layout(priv->child))
		return;
	double hval = priv->hadjustment ? gtk_adjustment_get_value(priv->hadjustment) : 0.0;
	double vval = priv->vadjustment ? gtk_adjustment_get_value(priv->vadjustment) : 0.0;
	int sx = (int)(hval < 0.0 ? hval - 0.5 : hval + 0.5);
	int sy = (int)(vval < 0.0 ? vval - 0.5 : vval + 0.5);
	dtk_widget_layout_child(GTK_WIDGET(self), priv->child, -sx, -sy, priv->content_w,
				priv->content_h, -1);
}

static void on_viewport_adjustment_value_changed(GtkAdjustment *adjustment, gpointer data)
{
	(void)adjustment;
	GtkViewport *self = GTK_VIEWPORT(data);
	GtkViewportPrivate *priv = viewport_priv(self);
	if (priv->configuring)
		return;
	viewport_apply_scroll(self);
	gtk_widget_queue_draw(GTK_WIDGET(self));
}

static void viewport_configure_adjustment(GtkAdjustment *adj, double total, double page)
{
	if (!adj)
		return;
	if (total < 0.0)
		total = 0.0;
	if (page < 0.0)
		page = 0.0;
	double old_value = gtk_adjustment_get_value(adj);
	double step = gtk_adjustment_get_step_increment(adj);
	if (step <= 0.0)
		step = 24.0;
	double page_inc = round(page * 0.9);
	if (page_inc < 1.0)
		page_inc = 1.0;
	gtk_adjustment_configure(adj, old_value, 0.0, total, step, page_inc, page);
}

static void viewport_set_adjustment(GtkViewport *self, gboolean horizontal,
				    GtkAdjustment *adjustment)
{
	GtkViewportPrivate *priv = viewport_priv(self);
	GtkAdjustment **slot = horizontal ? &priv->hadjustment : &priv->vadjustment;
	gulong *handler = horizontal ? &priv->h_handler : &priv->v_handler;
	guint prop_id = horizontal ? VPROP_HADJUSTMENT : VPROP_VADJUSTMENT;
	gboolean created = FALSE;
	if (!adjustment) {
		adjustment = gtk_adjustment_new(0, 0, 0, 24, 48, 0);
		created = TRUE;
	}
	if (*slot == adjustment) {
		if (created)
			g_object_unref(adjustment);
		return;
	}
	if (*slot) {
		if (*handler)
			g_signal_handler_disconnect(*slot, *handler);
		g_object_unref(*slot);
	}
	*slot = g_object_ref(adjustment);
	if (created)
		g_object_unref(adjustment);
	*handler = g_signal_connect(adjustment, "value-changed",
				    G_CALLBACK(on_viewport_adjustment_value_changed), self);
	g_object_notify_by_pspec(G_OBJECT(self), viewport_props[prop_id]);
	viewport_apply_scroll(self);
	gtk_widget_queue_draw(GTK_WIDGET(self));
}

static void viewport_weak_notify(gpointer data, GObject *where)
{
	(void)where;
	GtkViewport *self = GTK_VIEWPORT(data);
	if (!self || !GTK_IS_VIEWPORT(self))
		return;
	viewport_priv(self)->child = NULL;
}

static void viewport_sync_child(GtkViewport *self)
{
	GtkViewportPrivate *priv = viewport_priv(self);
	if (priv->child && gtk_widget_get_parent(priv->child) != GTK_WIDGET(self)) {
		g_object_weak_unref(G_OBJECT(priv->child), viewport_weak_notify, self);
		priv->child = NULL;
	}
}

static void gtk_viewport_measure(GtkWidget *widget, GtkOrientation orientation, int for_size,
				 int *minimum, int *natural, int *minimum_baseline,
				 int *natural_baseline)
{
	GtkViewport *self = GTK_VIEWPORT(widget);
	GtkViewportPrivate *priv = viewport_priv(self);
	viewport_sync_child(self);
	int min = 0, nat = 0;
	if (priv->child && gtk_widget_should_layout(priv->child))
		gtk_widget_measure(priv->child, orientation, for_size, &min, &nat, NULL, NULL);
	const DtkCssStyle *css = dtk_widget_get_css_style(widget);
	int pad, floor_size;
	if (orientation == GTK_ORIENTATION_HORIZONTAL) {
		pad = css->padding_left + css->padding_right;
		floor_size = css->min_width;
	} else {
		pad = css->padding_top + css->padding_bottom;
		floor_size = css->min_height;
	}
	min += pad;
	nat += pad;
	if (min < floor_size)
		min = floor_size;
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

static void gtk_viewport_size_allocate(GtkWidget *widget, int width, int height, int baseline)
{
	(void)baseline;
	GtkViewport *self = GTK_VIEWPORT(widget);
	GtkViewportPrivate *priv = viewport_priv(self);
	viewport_sync_child(self);
	const DtkCssStyle *css = dtk_widget_get_css_style(widget);
	int inner_w = width - css->padding_left - css->padding_right;
	int inner_h = height - css->padding_top - css->padding_bottom;
	if (inner_w < 0)
		inner_w = 0;
	if (inner_h < 0)
		inner_h = 0;
	priv->viewport_w = inner_w;
	priv->viewport_h = inner_h;
	if (!priv->child || !gtk_widget_should_layout(priv->child)) {
		priv->content_w = inner_w;
		priv->content_h = inner_h;
		priv->configuring = TRUE;
		viewport_configure_adjustment(priv->hadjustment, inner_w, inner_w);
		viewport_configure_adjustment(priv->vadjustment, inner_h, inner_h);
		priv->configuring = FALSE;
		return;
	}
	int cmin_w = 0, cnat_w = 0, cmin_h = 0, cnat_h = 0;
	gtk_widget_measure(priv->child, GTK_ORIENTATION_HORIZONTAL, -1, &cmin_w, &cnat_w, NULL,
			   NULL);
	gtk_widget_measure(priv->child, GTK_ORIENTATION_VERTICAL, -1, &cmin_h, &cnat_h, NULL,
			   NULL);
	(void)cnat_w;
	(void)cnat_h;
	priv->content_w = inner_w > cmin_w ? inner_w : cmin_w;
	priv->content_h = inner_h > cmin_h ? inner_h : cmin_h;
	priv->configuring = TRUE;
	viewport_configure_adjustment(priv->hadjustment, priv->content_w, inner_w);
	viewport_configure_adjustment(priv->vadjustment, priv->content_h, inner_h);
	priv->configuring = FALSE;
	viewport_apply_scroll(self);
	gtk_widget_queue_draw(widget);
}

static void gtk_viewport_snapshot(GtkWidget *widget, GtkSnapshot *snapshot)
{
	GtkViewport *self = GTK_VIEWPORT(widget);
	GtkViewportPrivate *priv = viewport_priv(self);
	viewport_sync_child(self);
	dtk_widget_paint_background(widget, snapshot, 0.0f);
	if (!priv->child || !gtk_widget_should_layout(priv->child))
		return;
	const DtkCssStyle *css = dtk_widget_get_css_style(widget);
	int w = gtk_widget_get_width(widget);
	int h = gtk_widget_get_height(widget);
	int inner_w = w - css->padding_left - css->padding_right;
	int inner_h = h - css->padding_top - css->padding_bottom;
	if (inner_w <= 0 || inner_h <= 0)
		return;
	graphene_rect_t clip = GRAPHENE_RECT_INIT((float)css->padding_left,
						  (float)css->padding_top, (float)inner_w,
						  (float)inner_h);
	gtk_snapshot_push_clip(snapshot, &clip);
	gtk_widget_snapshot_child(widget, priv->child, snapshot);
	gtk_snapshot_pop(snapshot);
}

static void gtk_viewport_compute_expand(GtkWidget *widget, gboolean *hexpand, gboolean *vexpand)
{
	GtkViewport *self = GTK_VIEWPORT(widget);
	GtkViewportPrivate *priv = viewport_priv(self);
	viewport_sync_child(self);
	if (priv->child) {
		if (dtk_widget_compute_expand(priv->child, GTK_ORIENTATION_HORIZONTAL))
			*hexpand = TRUE;
		if (dtk_widget_compute_expand(priv->child, GTK_ORIENTATION_VERTICAL))
			*vexpand = TRUE;
	}
}

static void gtk_viewport_set_property(GObject *object, guint prop_id, const GValue *value,
				      GParamSpec *pspec)
{
	GtkViewport *self = GTK_VIEWPORT(object);
	switch (prop_id) {
	case VPROP_HADJUSTMENT:
		viewport_set_adjustment(self, TRUE, g_value_get_object(value));
		break;
	case VPROP_VADJUSTMENT:
		viewport_set_adjustment(self, FALSE, g_value_get_object(value));
		break;
	case VPROP_SCROLL_TO_FOCUS:
		gtk_viewport_set_scroll_to_focus(self, g_value_get_boolean(value));
		break;
	case VPROP_CHILD:
		gtk_viewport_set_child(self, g_value_get_object(value));
		break;
	default:
		G_OBJECT_CLASS(gtk_viewport_parent_class)->set_property(object, prop_id, value,
									pspec);
		break;
	}
}

static void gtk_viewport_get_property(GObject *object, guint prop_id, GValue *value,
				      GParamSpec *pspec)
{
	GtkViewport *self = GTK_VIEWPORT(object);
	GtkViewportPrivate *priv = viewport_priv(self);
	switch (prop_id) {
	case VPROP_HADJUSTMENT:
		g_value_set_object(value, priv->hadjustment);
		break;
	case VPROP_VADJUSTMENT:
		g_value_set_object(value, priv->vadjustment);
		break;
	case VPROP_SCROLL_TO_FOCUS:
		g_value_set_boolean(value, priv->scroll_to_focus);
		break;
	case VPROP_CHILD:
		viewport_sync_child(self);
		g_value_set_object(value, priv->child);
		break;
	default:
		G_OBJECT_CLASS(gtk_viewport_parent_class)->get_property(object, prop_id, value,
									pspec);
		break;
	}
}

static void gtk_viewport_dispose(GObject *object)
{
	GtkViewport *self = GTK_VIEWPORT(object);
	GtkViewportPrivate *priv = viewport_priv(self);
	viewport_sync_child(self);
	if (priv->child) {
		GtkWidget *child = priv->child;
		priv->child = NULL;
		g_object_weak_unref(G_OBJECT(child), viewport_weak_notify, self);
		if (gtk_widget_get_parent(child) == GTK_WIDGET(self))
			gtk_widget_unparent(child);
	}
	G_OBJECT_CLASS(gtk_viewport_parent_class)->dispose(object);
}

static void gtk_viewport_finalize(GObject *object)
{
	GtkViewport *self = GTK_VIEWPORT(object);
	GtkViewportPrivate *priv = viewport_priv(self);
	if (priv->hadjustment) {
		if (priv->h_handler)
			g_signal_handler_disconnect(priv->hadjustment, priv->h_handler);
		priv->h_handler = 0;
		g_object_unref(priv->hadjustment);
		priv->hadjustment = NULL;
	}
	if (priv->vadjustment) {
		if (priv->v_handler)
			g_signal_handler_disconnect(priv->vadjustment, priv->v_handler);
		priv->v_handler = 0;
		g_object_unref(priv->vadjustment);
		priv->vadjustment = NULL;
	}
	G_OBJECT_CLASS(gtk_viewport_parent_class)->finalize(object);
}

static void gtk_viewport_class_init(GtkViewportClass *klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS(klass);
	GtkWidgetClass *widget_class = GTK_WIDGET_CLASS(klass);
	object_class->set_property = gtk_viewport_set_property;
	object_class->get_property = gtk_viewport_get_property;
	object_class->dispose = gtk_viewport_dispose;
	object_class->finalize = gtk_viewport_finalize;
	widget_class->measure = gtk_viewport_measure;
	widget_class->size_allocate = gtk_viewport_size_allocate;
	widget_class->snapshot = gtk_viewport_snapshot;
	widget_class->compute_expand = gtk_viewport_compute_expand;
	gtk_widget_class_set_css_name(widget_class, "viewport");

	viewport_props[VPROP_HADJUSTMENT] =
		g_param_spec_object("hadjustment", "H adjustment", "Horizontal adjustment",
				    GTK_TYPE_ADJUSTMENT, G_PARAM_READWRITE);
	viewport_props[VPROP_VADJUSTMENT] =
		g_param_spec_object("vadjustment", "V adjustment", "Vertical adjustment",
				    GTK_TYPE_ADJUSTMENT, G_PARAM_READWRITE);
	viewport_props[VPROP_SCROLL_TO_FOCUS] =
		g_param_spec_boolean("scroll-to-focus", "Scroll to focus",
				     "Whether to scroll to focused descendants", FALSE,
				     G_PARAM_READWRITE);
	viewport_props[VPROP_CHILD] = g_param_spec_object("child", "Child", "The child widget",
							   GTK_TYPE_WIDGET,
							   G_PARAM_READWRITE);
	g_object_class_install_properties(object_class, N_VIEWPORT_PROPS, viewport_props);
}

static void gtk_viewport_init(GtkViewport *self)
{
	GtkViewportPrivate *priv = viewport_priv(self);
	priv->child = NULL;
	priv->scroll_to_focus = TRUE;
	priv->configuring = FALSE;
	priv->content_w = 0;
	priv->content_h = 0;
	priv->viewport_w = 0;
	priv->viewport_h = 0;
	priv->hadjustment = NULL;
	priv->vadjustment = NULL;
	priv->h_handler = 0;
	priv->v_handler = 0;
	viewport_set_adjustment(self, TRUE, NULL);
	viewport_set_adjustment(self, FALSE, NULL);
}

GtkWidget *gtk_viewport_new(GtkAdjustment *hadjustment, GtkAdjustment *vadjustment)
{
	GtkViewport *self = g_object_new(GTK_TYPE_VIEWPORT, NULL);
	if (hadjustment)
		viewport_set_adjustment(self, TRUE, hadjustment);
	if (vadjustment)
		viewport_set_adjustment(self, FALSE, vadjustment);
	return GTK_WIDGET(self);
}

gboolean gtk_viewport_get_scroll_to_focus(GtkViewport *viewport)
{
	g_return_val_if_fail(GTK_IS_VIEWPORT(viewport), FALSE);
	return viewport_priv(viewport)->scroll_to_focus;
}

void gtk_viewport_set_scroll_to_focus(GtkViewport *viewport, gboolean scroll_to_focus)
{
	g_return_if_fail(GTK_IS_VIEWPORT(viewport));
	GtkViewportPrivate *priv = viewport_priv(viewport);
	scroll_to_focus = scroll_to_focus != FALSE;
	if (priv->scroll_to_focus == scroll_to_focus)
		return;
	priv->scroll_to_focus = scroll_to_focus;
	g_object_notify_by_pspec(G_OBJECT(viewport), viewport_props[VPROP_SCROLL_TO_FOCUS]);
}

void gtk_viewport_set_child(GtkViewport *viewport, GtkWidget *child)
{
	g_return_if_fail(GTK_IS_VIEWPORT(viewport));
	GtkViewportPrivate *priv = viewport_priv(viewport);
	viewport_sync_child(viewport);
	if (child && gtk_widget_get_parent(child) != NULL &&
	    gtk_widget_get_parent(child) != GTK_WIDGET(viewport)) {
		g_warning("gtk_viewport_set_child: child already has a different parent");
		return;
	}
	if (priv->child == child)
		return;
	if (priv->child) {
		GtkWidget *old = priv->child;
		priv->child = NULL;
		g_object_weak_unref(G_OBJECT(old), viewport_weak_notify, viewport);
		if (gtk_widget_get_parent(old) == GTK_WIDGET(viewport))
			gtk_widget_unparent(old);
	}
	if (child) {
		if (gtk_widget_get_parent(child) == NULL)
			gtk_widget_set_parent(child, GTK_WIDGET(viewport));
		priv->child = child;
		g_object_weak_ref(G_OBJECT(child), viewport_weak_notify, viewport);
	}
	g_object_notify_by_pspec(G_OBJECT(viewport), viewport_props[VPROP_CHILD]);
	gtk_widget_queue_resize(GTK_WIDGET(viewport));
	gtk_widget_queue_draw(GTK_WIDGET(viewport));
}

GtkWidget *gtk_viewport_get_child(GtkViewport *viewport)
{
	g_return_val_if_fail(GTK_IS_VIEWPORT(viewport), NULL);
	viewport_sync_child(viewport);
	return viewport_priv(viewport)->child;
}

GtkAdjustment *gtk_viewport_get_hadjustment(GtkViewport *viewport)
{
	g_return_val_if_fail(GTK_IS_VIEWPORT(viewport), NULL);
	return viewport_priv(viewport)->hadjustment;
}

GtkAdjustment *gtk_viewport_get_vadjustment(GtkViewport *viewport)
{
	g_return_val_if_fail(GTK_IS_VIEWPORT(viewport), NULL);
	return viewport_priv(viewport)->vadjustment;
}
