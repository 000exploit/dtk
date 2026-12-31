/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK GtkOverlay — main child with stacked overlay children.
 *
 * The main child fills the inner area. Overlay children are measured with
 * their own minimum/natural size and placed according to their halign/valign
 * and margins; default alignment FILL makes them fill the inner area.
 * Painting and picking order: main child first (bottom), overlays in insertion
 * order (top). The main child is kept first in the widget child list so the
 * base reverse-order picker naturally hits overlays before the main child.
 */
#include "gtk-private.h"

#include <string.h>

typedef struct {
	GtkWidget *child; /* borrowed, parented to overlay */
	GtkOverlay *overlay;
	gboolean measure;
	gboolean clip;
} OverlayChild;

typedef struct {
	GtkWidget *child; /* main child, borrowed, parented to overlay */
	GList *overlays;  /* OverlayChild* */
} GtkOverlayPrivate;

struct _GtkOverlay {
	GtkWidget parent_instance;
};

static void gtk_overlay_buildable_init(GtkBuildableIface *iface);

G_DEFINE_FINAL_TYPE_WITH_CODE(GtkOverlay, gtk_overlay, GTK_TYPE_WIDGET,
	G_ADD_PRIVATE(GtkOverlay)
	G_IMPLEMENT_INTERFACE(GTK_TYPE_BUILDABLE, gtk_overlay_buildable_init))

static GtkOverlayPrivate *overlay_priv(GtkOverlay *overlay)
{
	return g_type_instance_get_private((GTypeInstance *)overlay, GTK_TYPE_OVERLAY);
}

static void overlay_main_weak(gpointer data, GObject *where_the_object_was)
{
	(void)where_the_object_was;
	GtkOverlay *overlay = GTK_OVERLAY(data);
	if (!overlay || !GTK_IS_OVERLAY(overlay))
		return;
	GtkOverlayPrivate *priv = overlay_priv(overlay);
	priv->child = NULL;
	dtk_widget_queue_resize_up(GTK_WIDGET(overlay));
}

static void overlay_child_weak(gpointer data, GObject *where_the_object_was)
{
	(void)where_the_object_was;
	OverlayChild *rec = data;
	GtkOverlay *overlay = rec->overlay;
	rec->child = NULL;
	rec->overlay = NULL;
	if (overlay && GTK_IS_OVERLAY(overlay)) {
		GtkOverlayPrivate *priv = overlay_priv(overlay);
		priv->overlays = g_list_remove(priv->overlays, rec);
		dtk_widget_queue_resize_up(GTK_WIDGET(overlay));
	}
	g_free(rec);
}

static void overlay_prune(GtkOverlay *overlay)
{
	GtkOverlayPrivate *priv = overlay_priv(overlay);
	GList *l = priv->overlays;
	while (l) {
		GList *next = l->next;
		OverlayChild *rec = l->data;
		if (!rec->child || gtk_widget_get_parent(rec->child) != GTK_WIDGET(overlay)) {
			priv->overlays = g_list_delete_link(priv->overlays, l);
			rec->overlay = NULL;
			if (rec->child)
				g_object_weak_unref(G_OBJECT(rec->child), overlay_child_weak, rec);
			rec->child = NULL;
			g_free(rec);
		}
		l = next;
	}
	if (priv->child && gtk_widget_get_parent(priv->child) != GTK_WIDGET(overlay)) {
		g_object_weak_unref(G_OBJECT(priv->child), overlay_main_weak, overlay);
		priv->child = NULL;
	}
}

static OverlayChild *overlay_find_record(GtkOverlay *overlay, GtkWidget *widget)
{
	GtkOverlayPrivate *priv = overlay_priv(overlay);
	for (GList *l = priv->overlays; l; l = l->next) {
		OverlayChild *rec = l->data;
		if (rec->child == widget)
			return rec;
	}
	return NULL;
}

static void overlay_move_child_to_front(GtkWidget *overlay, GtkWidget *child)
{
	GtkWidgetPrivate *pp = dtk_widget_get_priv(overlay);
	if (!pp->children || pp->children->data == child)
		return;
	GList *link = g_list_find(pp->children, child);
	if (link) {
		pp->children = g_list_delete_link(pp->children, link);
		pp->children = g_list_prepend(pp->children, child);
	}
}

static void gtk_overlay_measure(GtkWidget *widget, GtkOrientation orientation, int for_size,
				int *minimum, int *natural, int *minimum_baseline,
				int *natural_baseline)
{
	GtkOverlay *overlay = GTK_OVERLAY(widget);
	GtkOverlayPrivate *priv = overlay_priv(overlay);
	int min = 0, nat = 0;
	gboolean have_main = priv->child && gtk_widget_should_layout(priv->child);
	for (GList *l = priv->overlays; l; l = l->next) {
		OverlayChild *rec = l->data;
		if (!rec->child || !gtk_widget_should_layout(rec->child))
			continue;
		if (rec->child == priv->child || !have_main || rec->measure) {
			int cmin = 0, cnat = 0;
			gtk_widget_measure(rec->child, orientation, for_size, &cmin, &cnat,
					   NULL, NULL);
			if (cmin > min)
				min = cmin;
			if (cnat > nat)
				nat = cnat;
		}
	}
	if (have_main) {
		int cmin = 0, cnat = 0;
		gtk_widget_measure(priv->child, orientation, for_size, &cmin, &cnat, NULL,
				   NULL);
		if (cmin > min)
			min = cmin;
		if (cnat > nat)
			nat = cnat;
	}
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

static GtkAlign overlay_effective_align(GtkAlign align)
{
	switch (align) {
	case GTK_ALIGN_CENTER:
	case GTK_ALIGN_BASELINE_CENTER:
		return GTK_ALIGN_CENTER;
	case GTK_ALIGN_END:
	case GTK_ALIGN_BASELINE_END:
		return GTK_ALIGN_END;
	case GTK_ALIGN_FILL:
	case GTK_ALIGN_BASELINE_FILL:
		return GTK_ALIGN_FILL;
	default:
		return GTK_ALIGN_START;
	}
}

static void overlay_allocate_child(GtkOverlay *overlay, GtkWidget *child, int inner_x,
				   int inner_y, int inner_w, int inner_h)
{
	int cmin_w = 0, cnat_w = 0, cmin_h = 0, cnat_h = 0;
	gtk_widget_measure(child, GTK_ORIENTATION_HORIZONTAL, -1, &cmin_w, &cnat_w, NULL, NULL);
	gtk_widget_measure(child, GTK_ORIENTATION_VERTICAL, -1, &cmin_h, &cnat_h, NULL, NULL);
	GtkAlign ha = overlay_effective_align(gtk_widget_get_halign(child));
	GtkAlign va = overlay_effective_align(gtk_widget_get_valign(child));
	int w = cnat_w, h = cnat_h;
	if (ha == GTK_ALIGN_FILL) {
		w = inner_w;
	} else if (w > inner_w) {
		w = inner_w;
	}
	if (va == GTK_ALIGN_FILL) {
		h = inner_h;
	} else if (h > inner_h) {
		h = inner_h;
	}
	if (w < 0)
		w = 0;
	if (h < 0)
		h = 0;
	int x = inner_x, y = inner_y;
	if (ha == GTK_ALIGN_CENTER)
		x += (inner_w - w) / 2;
	else if (ha == GTK_ALIGN_END)
		x += inner_w - w;
	if (va == GTK_ALIGN_CENTER)
		y += (inner_h - h) / 2;
	else if (va == GTK_ALIGN_END)
		y += inner_h - h;
	dtk_widget_layout_child(GTK_WIDGET(overlay), child, x, y, w, h, -1);
}

static void gtk_overlay_size_allocate(GtkWidget *widget, int width, int height, int baseline)
{
	(void)baseline;
	GtkOverlay *overlay = GTK_OVERLAY(widget);
	GtkOverlayPrivate *priv = overlay_priv(overlay);
	const DtkCssStyle *css = dtk_widget_get_css_style(widget);
	int inner_x = css->padding_left;
	int inner_y = css->padding_top;
	int inner_w = width - css->padding_left - css->padding_right;
	int inner_h = height - css->padding_top - css->padding_bottom;
	if (inner_w < 0)
		inner_w = 0;
	if (inner_h < 0)
		inner_h = 0;
	if (priv->child && gtk_widget_should_layout(priv->child))
		dtk_widget_layout_child(widget, priv->child, inner_x, inner_y, inner_w, inner_h,
					-1);
	for (GList *l = priv->overlays; l; l = l->next) {
		OverlayChild *rec = l->data;
		if (!rec->child || !gtk_widget_should_layout(rec->child))
			continue;
		if (rec->child == priv->child)
			continue;
		overlay_allocate_child(overlay, rec->child, inner_x, inner_y, inner_w, inner_h);
	}
}

static void gtk_overlay_snapshot(GtkWidget *widget, GtkSnapshot *snapshot)
{
	GtkOverlay *overlay = GTK_OVERLAY(widget);
	GtkOverlayPrivate *priv = overlay_priv(overlay);
	dtk_widget_paint_background(widget, snapshot, 0.0f);
	if (priv->child)
		gtk_widget_snapshot_child(widget, priv->child, snapshot);
	for (GList *l = priv->overlays; l; l = l->next) {
		OverlayChild *rec = l->data;
		if (!rec->child || rec->child == priv->child)
			continue;
		if (rec->clip) {
			int w = gtk_widget_get_width(widget);
			int h = gtk_widget_get_height(widget);
			graphene_rect_t clip = GRAPHENE_RECT_INIT(0, 0, (float)w, (float)h);
			gtk_snapshot_push_clip(snapshot, &clip);
			gtk_widget_snapshot_child(widget, rec->child, snapshot);
			gtk_snapshot_pop(snapshot);
		} else {
			gtk_widget_snapshot_child(widget, rec->child, snapshot);
		}
	}
}

static void gtk_overlay_compute_expand(GtkWidget *widget, gboolean *hexpand, gboolean *vexpand)
{
	GtkOverlay *overlay = GTK_OVERLAY(widget);
	GtkOverlayPrivate *priv = overlay_priv(overlay);
	if (priv->child) {
		if (dtk_widget_compute_expand(priv->child, GTK_ORIENTATION_HORIZONTAL))
			*hexpand = TRUE;
		if (dtk_widget_compute_expand(priv->child, GTK_ORIENTATION_VERTICAL))
			*vexpand = TRUE;
	}
	for (GList *l = priv->overlays; l; l = l->next) {
		OverlayChild *rec = l->data;
		if (!rec->child || !gtk_widget_should_layout(rec->child))
			continue;
		if (dtk_widget_compute_expand(rec->child, GTK_ORIENTATION_HORIZONTAL))
			*hexpand = TRUE;
		if (dtk_widget_compute_expand(rec->child, GTK_ORIENTATION_VERTICAL))
			*vexpand = TRUE;
	}
}

/* ------------------------------------------------------------------ */
/* Public API                                                          */
/* ------------------------------------------------------------------ */

void gtk_overlay_set_child(GtkOverlay *overlay, GtkWidget *child)
{
	g_return_if_fail(GTK_IS_OVERLAY(overlay));
	GtkOverlayPrivate *priv = overlay_priv(overlay);
	if (child && gtk_widget_get_parent(child) != NULL &&
	    gtk_widget_get_parent(child) != GTK_WIDGET(overlay)) {
		g_warning("gtk_overlay_set_child: child already has a different parent");
		return;
	}
	overlay_prune(overlay);
	if (priv->child == child)
		return;
	/* If the new child is currently an overlay, detach that record first. */
	if (child) {
		OverlayChild *rec = overlay_find_record(overlay, child);
		if (rec) {
			priv->overlays = g_list_remove(priv->overlays, rec);
			g_object_weak_unref(G_OBJECT(child), overlay_child_weak, rec);
			g_free(rec);
		}
	}
	if (priv->child) {
		GtkWidget *old = priv->child;
		priv->child = NULL;
		g_object_weak_unref(G_OBJECT(old), overlay_main_weak, overlay);
		if (gtk_widget_get_parent(old) == GTK_WIDGET(overlay))
			gtk_widget_unparent(old);
	}
	if (child) {
		if (gtk_widget_get_parent(child) == NULL)
			gtk_widget_set_parent(child, GTK_WIDGET(overlay));
		priv->child = child;
		g_object_weak_ref(G_OBJECT(child), overlay_main_weak, overlay);
		overlay_move_child_to_front(GTK_WIDGET(overlay), child);
	}
	gtk_widget_queue_resize(GTK_WIDGET(overlay));
	gtk_widget_queue_draw(GTK_WIDGET(overlay));
}

GtkWidget *gtk_overlay_get_child(GtkOverlay *overlay)
{
	g_return_val_if_fail(GTK_IS_OVERLAY(overlay), NULL);
	return overlay_priv(overlay)->child;
}

void gtk_overlay_add_overlay(GtkOverlay *overlay, GtkWidget *widget)
{
	g_return_if_fail(GTK_IS_OVERLAY(overlay));
	g_return_if_fail(GTK_IS_WIDGET(widget));
	overlay_prune(overlay);
	GtkOverlayPrivate *priv = overlay_priv(overlay);
	if (widget == priv->child) {
		g_warning("gtk_overlay_add_overlay: widget is already the main child");
		return;
	}
	if (gtk_widget_get_parent(widget) != NULL) {
		g_warning("gtk_overlay_add_overlay: widget already has a parent");
		return;
	}
	if (overlay_find_record(overlay, widget))
		return;
	gtk_widget_set_parent(widget, GTK_WIDGET(overlay));
	OverlayChild *rec = g_new0(OverlayChild, 1);
	rec->child = widget;
	rec->overlay = overlay;
	rec->measure = FALSE;
	rec->clip = FALSE;
	g_object_weak_ref(G_OBJECT(widget), overlay_child_weak, rec);
	priv->overlays = g_list_append(priv->overlays, rec);
	gtk_widget_queue_resize(GTK_WIDGET(overlay));
	gtk_widget_queue_draw(GTK_WIDGET(overlay));
}

void gtk_overlay_remove_overlay(GtkOverlay *overlay, GtkWidget *widget)
{
	g_return_if_fail(GTK_IS_OVERLAY(overlay));
	g_return_if_fail(GTK_IS_WIDGET(widget));
	overlay_prune(overlay);
	GtkOverlayPrivate *priv = overlay_priv(overlay);
	if (widget == priv->child)
		return;
	OverlayChild *rec = overlay_find_record(overlay, widget);
	if (!rec)
		return;
	priv->overlays = g_list_remove(priv->overlays, rec);
	rec->child = NULL;
	rec->overlay = NULL;
	g_object_weak_unref(G_OBJECT(widget), overlay_child_weak, rec);
	g_free(rec);
	if (gtk_widget_get_parent(widget) == GTK_WIDGET(overlay))
		gtk_widget_unparent(widget);
	gtk_widget_queue_resize(GTK_WIDGET(overlay));
	gtk_widget_queue_draw(GTK_WIDGET(overlay));
}

gboolean gtk_overlay_get_measure_overlay(GtkOverlay *overlay, GtkWidget *widget)
{
	g_return_val_if_fail(GTK_IS_OVERLAY(overlay), FALSE);
	g_return_val_if_fail(GTK_IS_WIDGET(widget), FALSE);
	overlay_prune(overlay);
	OverlayChild *rec = overlay_find_record(overlay, widget);
	return rec ? rec->measure : FALSE;
}

void gtk_overlay_set_measure_overlay(GtkOverlay *overlay, GtkWidget *widget, gboolean measure)
{
	g_return_if_fail(GTK_IS_OVERLAY(overlay));
	g_return_if_fail(GTK_IS_WIDGET(widget));
	overlay_prune(overlay);
	OverlayChild *rec = overlay_find_record(overlay, widget);
	if (!rec)
		return;
	measure = measure != FALSE;
	if (rec->measure == measure)
		return;
	rec->measure = measure;
	gtk_widget_queue_resize(GTK_WIDGET(overlay));
}

gboolean gtk_overlay_get_clip_overlay(GtkOverlay *overlay, GtkWidget *widget)
{
	g_return_val_if_fail(GTK_IS_OVERLAY(overlay), FALSE);
	g_return_val_if_fail(GTK_IS_WIDGET(widget), FALSE);
	overlay_prune(overlay);
	OverlayChild *rec = overlay_find_record(overlay, widget);
	return rec ? rec->clip : FALSE;
}

void gtk_overlay_set_clip_overlay(GtkOverlay *overlay, GtkWidget *widget, gboolean clip)
{
	g_return_if_fail(GTK_IS_OVERLAY(overlay));
	g_return_if_fail(GTK_IS_WIDGET(widget));
	overlay_prune(overlay);
	OverlayChild *rec = overlay_find_record(overlay, widget);
	if (!rec)
		return;
	clip = clip != FALSE;
	if (rec->clip == clip)
		return;
	rec->clip = clip;
	gtk_widget_queue_draw(GTK_WIDGET(overlay));
}

static void gtk_overlay_dispose(GObject *object)
{
	GtkOverlay *overlay = GTK_OVERLAY(object);
	GtkOverlayPrivate *priv = overlay_priv(overlay);
	while (priv->overlays) {
		GList *link = priv->overlays;
		OverlayChild *rec = link->data;
		priv->overlays = g_list_delete_link(priv->overlays, link);
		GtkWidget *child = rec->child;
		rec->child = NULL;
		rec->overlay = NULL;
		if (child)
			g_object_weak_unref(G_OBJECT(child), overlay_child_weak, rec);
		g_free(rec);
		if (child && gtk_widget_get_parent(child) == GTK_WIDGET(overlay))
			gtk_widget_unparent(child);
	}
	if (priv->child) {
		GtkWidget *child = priv->child;
		priv->child = NULL;
		g_object_weak_unref(G_OBJECT(child), overlay_main_weak, overlay);
		if (gtk_widget_get_parent(child) == GTK_WIDGET(overlay))
			gtk_widget_unparent(child);
	}
	G_OBJECT_CLASS(gtk_overlay_parent_class)->dispose(object);
}

static void gtk_overlay_get_property(GObject *object, guint prop_id, GValue *value,
				     GParamSpec *pspec)
{
	(void)pspec;
	GtkOverlay *overlay = GTK_OVERLAY(object);
	if (prop_id == 1)
		g_value_set_object(value, gtk_overlay_get_child(overlay));
	else
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
}

static void gtk_overlay_set_property(GObject *object, guint prop_id, const GValue *value,
				     GParamSpec *pspec)
{
	(void)pspec;
	GtkOverlay *overlay = GTK_OVERLAY(object);
	if (prop_id == 1)
		gtk_overlay_set_child(overlay, (GtkWidget *)g_value_get_object(value));
	else
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
}

static void gtk_overlay_buildable_add_child(GtkBuildable *buildable, GtkBuilder *builder,
					    GObject *child, const char *type)
{
	(void)builder;
	g_return_if_fail(GTK_IS_OVERLAY(buildable));
	g_return_if_fail(GTK_IS_WIDGET(child));
	GtkOverlay *overlay = GTK_OVERLAY(buildable);
	if (type && strcmp(type, "overlay") == 0)
		gtk_overlay_add_overlay(overlay, GTK_WIDGET(child));
	else
		gtk_overlay_set_child(overlay, GTK_WIDGET(child));
}

static void gtk_overlay_buildable_init(GtkBuildableIface *iface)
{
	iface->add_child = gtk_overlay_buildable_add_child;
}

static void gtk_overlay_class_init(GtkOverlayClass *klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS(klass);
	GtkWidgetClass *widget_class = GTK_WIDGET_CLASS(klass);
	object_class->dispose = gtk_overlay_dispose;
	object_class->get_property = gtk_overlay_get_property;
	object_class->set_property = gtk_overlay_set_property;
	g_object_class_install_property(object_class, 1,
		g_param_spec_object("child", "Child", "Main child widget", GTK_TYPE_WIDGET,
				    G_PARAM_READWRITE));
	widget_class->measure = gtk_overlay_measure;
	widget_class->size_allocate = gtk_overlay_size_allocate;
	widget_class->snapshot = gtk_overlay_snapshot;
	widget_class->compute_expand = gtk_overlay_compute_expand;
	gtk_widget_class_set_css_name(widget_class, "overlay");
}

static void gtk_overlay_init(GtkOverlay *self)
{
	GtkOverlayPrivate *priv = overlay_priv(self);
	priv->child = NULL;
	priv->overlays = NULL;
}

GtkWidget *gtk_overlay_new(void)
{
	return g_object_new(GTK_TYPE_OVERLAY, NULL);
}
