/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK GtkFrame — decorative frame with optional label.
 *
 * The frame box is painted through the shared CSS background/border contract
 * inside the full allocation. The label widget (an internal GtkLabel created
 * by gtk_frame_set_label(), or a caller-supplied widget) sits at the top-left
 * inside the padding; the child is allocated below it with the remaining
 * padded area. Child allocation can be customized through the
 * GtkFrameClass.compute_child_allocation vfunc.
 */
#include "gtk-private.h"
#include "gtk-widgets-private.h"

#include <math.h>
#include <string.h>

typedef struct {
	GtkWidget *child;
	GtkWidget *label_widget;
	gboolean internal_label;
	float label_xalign;
	float label_yalign;
} GtkFramePrivate;

G_DEFINE_TYPE_WITH_PRIVATE(GtkFrame, gtk_frame, GTK_TYPE_WIDGET)

static GParamSpec *frame_props[6];

enum {
	FPROP_0 = 0,
	FPROP_LABEL,
	FPROP_LABEL_XALIGN,
	FPROP_LABEL_YALIGN,
	FPROP_LABEL_WIDGET,
	FPROP_CHILD,
	N_FRAME_PROPS
};

#define FRAME_LABEL_GAP 8

static GtkFramePrivate *frame_priv(GtkFrame *self)
{
	return g_type_instance_get_private((GTypeInstance *)self, GTK_TYPE_FRAME);
}

static void frame_get_padding(GtkWidget *widget, int *pl, int *pr, int *pt, int *pb)
{
	const DtkCssStyle *css = dtk_widget_get_css_style(widget);
	*pl = css->padding_left;
	*pr = css->padding_right;
	*pt = css->padding_top;
	*pb = css->padding_bottom;
}

static void frame_label_size(GtkFrame *frame, GtkWidget *widget, int for_width, int *w, int *h)
{
	GtkFramePrivate *priv = frame_priv(frame);
	int lw = 0, lh = 0;
	if (priv->label_widget && gtk_widget_should_layout(priv->label_widget)) {
		int lmin = 0, lnat = 0;
		gtk_widget_measure(priv->label_widget, GTK_ORIENTATION_HORIZONTAL, -1, &lmin,
				   &lnat, NULL, NULL);
		gtk_widget_measure(priv->label_widget, GTK_ORIENTATION_VERTICAL,
				   for_width >= 0 ? for_width : -1, &lmin, &lh, NULL, NULL);
		lw = lnat;
		if (for_width >= 0 && lw > for_width)
			lw = for_width > 0 ? for_width : 0;
	}
	if (w)
		*w = lw;
	if (h)
		*h = lh;
	(void)widget;
}

static void gtk_frame_measure(GtkWidget *widget, GtkOrientation orientation, int for_size,
			      int *minimum, int *natural, int *minimum_baseline,
			      int *natural_baseline)
{
	GtkFrame *frame = GTK_FRAME(widget);
	GtkFramePrivate *priv = frame_priv(frame);
	int pl, pr, pt, pb;
	frame_get_padding(widget, &pl, &pr, &pt, &pb);
	int inner_for_size = for_size;
	if (for_size >= 0) {
		if (orientation == GTK_ORIENTATION_HORIZONTAL)
			inner_for_size = for_size - pt - pb;
		else
			inner_for_size = for_size - pl - pr;
		if (inner_for_size < 0)
			inner_for_size = 0;
	}
	int cmin = 0, cnat = 0;
	gboolean has_child = priv->child && gtk_widget_should_layout(priv->child);
	if (has_child)
		gtk_widget_measure(priv->child, orientation, inner_for_size, &cmin, &cnat, NULL,
				   NULL);
	int lmin = 0, lnat = 0;
	gboolean has_label = priv->label_widget && gtk_widget_should_layout(priv->label_widget);
	if (has_label) {
		if (orientation == GTK_ORIENTATION_HORIZONTAL) {
			gtk_widget_measure(priv->label_widget, orientation, -1, &lmin, &lnat,
					   NULL, NULL);
			if (lmin > cmin)
				cmin = lmin;
			if (lnat > cnat)
				cnat = lnat;
		} else {
			gtk_widget_measure(priv->label_widget, orientation, inner_for_size,
					   &lmin, &lnat, NULL, NULL);
			cmin += lmin + FRAME_LABEL_GAP;
			cnat += lnat + FRAME_LABEL_GAP;
		}
	}
	const DtkCssStyle *css = dtk_widget_get_css_style(widget);
	int pad, floor_size;
	if (orientation == GTK_ORIENTATION_HORIZONTAL) {
		pad = pl + pr;
		floor_size = css->min_width;
	} else {
		pad = pt + pb;
		floor_size = css->min_height;
	}
	cmin += pad;
	cnat += pad;
	if (cmin < floor_size)
		cmin = floor_size;
	if (cnat < cmin)
		cnat = cmin;
	if (minimum)
		*minimum = cmin;
	if (natural)
		*natural = cnat;
	if (minimum_baseline)
		*minimum_baseline = -1;
	if (natural_baseline)
		*natural_baseline = -1;
}

/* Compute the default child allocation (frame coordinates). */
static void gtk_frame_real_compute_child_allocation(GtkFrame *frame, GtkAllocation *alloc)
{
	GtkWidget *widget = GTK_WIDGET(frame);
	GtkFramePrivate *priv = frame_priv(frame);
	int pl, pr, pt, pb;
	frame_get_padding(widget, &pl, &pr, &pt, &pb);
	int width = gtk_widget_get_width(widget);
	int height = gtk_widget_get_height(widget);
	int inner_w = width - pl - pr;
	int inner_h = height - pt - pb;
	if (inner_w < 0)
		inner_w = 0;
	if (inner_h < 0)
		inner_h = 0;
	int label_h = 0;
	if (priv->label_widget && gtk_widget_should_layout(priv->label_widget)) {
		int lw = 0, lh = 0;
		frame_label_size(frame, widget, inner_w, &lw, &lh);
		label_h = lh + FRAME_LABEL_GAP;
	}
	int child_h = inner_h - label_h;
	if (child_h < 0)
		child_h = 0;
	alloc->x = pl;
	alloc->y = pt + label_h;
	alloc->width = inner_w;
	alloc->height = child_h;
}

static void gtk_frame_size_allocate(GtkWidget *widget, int width, int height, int baseline)
{
	(void)baseline;
	(void)width;
	(void)height;
	GtkFrame *frame = GTK_FRAME(widget);
	GtkFramePrivate *priv = frame_priv(frame);
	int pl, pr, pt, pb;
	frame_get_padding(widget, &pl, &pr, &pt, &pb);
	int inner_w = gtk_widget_get_width(widget) - pl - pr;
	if (inner_w < 0)
		inner_w = 0;
	if (priv->label_widget && gtk_widget_should_layout(priv->label_widget)) {
		int lw = 0, lh = 0;
		frame_label_size(frame, widget, inner_w, &lw, &lh);
		int x = pl + (int)roundf((float)(inner_w - lw) * priv->label_xalign);
		int y = pt;
		if (x < pl)
			x = pl;
		if (x + lw > pl + inner_w)
			x = pl + inner_w - lw;
		if (x < 0)
			x = 0;
		dtk_widget_layout_child(widget, priv->label_widget, x, y, lw, lh, -1);
	} else if (priv->label_widget) {
		GtkAllocation zero = { 0, 0, 0, 0 };
		gtk_widget_size_allocate(priv->label_widget, &zero, -1);
	}
	GtkAllocation child_alloc = { 0, 0, 0, 0 };
	GtkFrameClass *klass = GTK_FRAME_GET_CLASS(frame);
	if (klass->compute_child_allocation)
		klass->compute_child_allocation(frame, &child_alloc);
	else
		gtk_frame_real_compute_child_allocation(frame, &child_alloc);
	if (priv->child && gtk_widget_should_layout(priv->child)) {
		GtkAlign halign = gtk_widget_get_halign(priv->child);
		GtkAlign valign = gtk_widget_get_valign(priv->child);
		int cw = child_alloc.width, ch = child_alloc.height;
		int cx = child_alloc.x, cy = child_alloc.y;
		if (halign != GTK_ALIGN_FILL) {
			int mn = 0, nat = 0;
			gtk_widget_measure(priv->child, GTK_ORIENTATION_HORIZONTAL,
					   child_alloc.height, &mn, &nat, NULL, NULL);
			cw = CLAMP(nat, 0, child_alloc.width);
			if (halign == GTK_ALIGN_CENTER)
				cx += (child_alloc.width - cw) / 2;
			else if (halign == GTK_ALIGN_END)
				cx += child_alloc.width - cw;
		}
		if (valign != GTK_ALIGN_FILL) {
			int mn = 0, nat = 0;
			gtk_widget_measure(priv->child, GTK_ORIENTATION_VERTICAL, cw, &mn,
					   &nat, NULL, NULL);
			ch = CLAMP(nat, 0, child_alloc.height);
			if (valign == GTK_ALIGN_CENTER)
				cy += (child_alloc.height - ch) / 2;
			else if (valign == GTK_ALIGN_END)
				cy += child_alloc.height - ch;
		}
		dtk_widget_layout_child(widget, priv->child, cx, cy, cw, ch, -1);
	}
}

static void gtk_frame_snapshot(GtkWidget *widget, GtkSnapshot *snapshot)
{
	GtkFrame *frame = GTK_FRAME(widget);
	GtkFramePrivate *priv = frame_priv(frame);
	const DtkCssStyle *css = dtk_widget_get_css_style(widget);
	if (dtk_wx_has_box(css)) {
		dtk_widget_paint_background(widget, snapshot, 8.0f);
	} else {
		/* Sensible fallback when no CSS box is provided. */
		dtk_wx_paint_fallback(widget, snapshot, 8.0f, 0,
				      dtk_style_get()->button_border);
	}
	if (priv->label_widget)
		gtk_widget_snapshot_child(widget, priv->label_widget, snapshot);
	if (priv->child)
		gtk_widget_snapshot_child(widget, priv->child, snapshot);
}

static void gtk_frame_compute_expand(GtkWidget *widget, gboolean *hexpand, gboolean *vexpand)
{
	GtkFrame *frame = GTK_FRAME(widget);
	GtkFramePrivate *priv = frame_priv(frame);
	if (priv->child) {
		if (dtk_widget_compute_expand(priv->child, GTK_ORIENTATION_HORIZONTAL))
			*hexpand = TRUE;
		if (dtk_widget_compute_expand(priv->child, GTK_ORIENTATION_VERTICAL))
			*vexpand = TRUE;
	}
}

static void gtk_frame_set_property(GObject *object, guint prop_id, const GValue *value,
				   GParamSpec *pspec)
{
	GtkFrame *frame = GTK_FRAME(object);
	switch (prop_id) {
	case FPROP_LABEL:
		gtk_frame_set_label(frame, g_value_get_string(value));
		break;
	case FPROP_LABEL_XALIGN:
		gtk_frame_set_label_xalign(frame, g_value_get_float(value));
		break;
	case FPROP_LABEL_YALIGN:
		gtk_frame_set_label_yalign(frame, g_value_get_float(value));
		break;
	case FPROP_LABEL_WIDGET:
		gtk_frame_set_label_widget(frame, g_value_get_object(value));
		break;
	case FPROP_CHILD:
		gtk_frame_set_child(frame, g_value_get_object(value));
		break;
	default:
		G_OBJECT_CLASS(gtk_frame_parent_class)->set_property(object, prop_id, value,
								     pspec);
		break;
	}
}

static void gtk_frame_get_property(GObject *object, guint prop_id, GValue *value,
				   GParamSpec *pspec)
{
	GtkFrame *frame = GTK_FRAME(object);
	GtkFramePrivate *priv = frame_priv(frame);
	switch (prop_id) {
	case FPROP_LABEL:
		g_value_set_string(value, gtk_frame_get_label(frame));
		break;
	case FPROP_LABEL_XALIGN:
		g_value_set_float(value, priv->label_xalign);
		break;
	case FPROP_LABEL_YALIGN:
		g_value_set_float(value, priv->label_yalign);
		break;
	case FPROP_LABEL_WIDGET:
		g_value_set_object(value, priv->label_widget);
		break;
	case FPROP_CHILD:
		g_value_set_object(value, priv->child);
		break;
	default:
		G_OBJECT_CLASS(gtk_frame_parent_class)->get_property(object, prop_id, value,
								     pspec);
		break;
	}
}

static void gtk_frame_dispose(GObject *object)
{
	GtkFrame *frame = GTK_FRAME(object);
	GtkFramePrivate *priv = frame_priv(frame);
	if (priv->label_widget) {
		GtkWidget *label = priv->label_widget;
		priv->label_widget = NULL;
		priv->internal_label = FALSE;
		if (gtk_widget_get_parent(label) == GTK_WIDGET(frame))
			gtk_widget_unparent(label);
	}
	if (priv->child) {
		GtkWidget *child = priv->child;
		priv->child = NULL;
		if (gtk_widget_get_parent(child) == GTK_WIDGET(frame))
			gtk_widget_unparent(child);
	}
	G_OBJECT_CLASS(gtk_frame_parent_class)->dispose(object);
}

static void gtk_frame_class_init(GtkFrameClass *klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS(klass);
	GtkWidgetClass *widget_class = GTK_WIDGET_CLASS(klass);
	object_class->set_property = gtk_frame_set_property;
	object_class->get_property = gtk_frame_get_property;
	object_class->dispose = gtk_frame_dispose;
	widget_class->measure = gtk_frame_measure;
	widget_class->size_allocate = gtk_frame_size_allocate;
	widget_class->snapshot = gtk_frame_snapshot;
	widget_class->compute_expand = gtk_frame_compute_expand;
	klass->compute_child_allocation = gtk_frame_real_compute_child_allocation;
	gtk_widget_class_set_css_name(widget_class, "frame");

	frame_props[FPROP_LABEL] = g_param_spec_string("label", "Label", "The frame label",
						       NULL, G_PARAM_READWRITE);
	frame_props[FPROP_LABEL_XALIGN] =
		g_param_spec_float("label-xalign", "Label xalign", "Horizontal label alignment",
				   0.0f, 1.0f, 0.0f, G_PARAM_READWRITE);
	frame_props[FPROP_LABEL_YALIGN] =
		g_param_spec_float("label-yalign", "Label yalign", "Vertical label alignment",
				   0.0f, 1.0f, 0.0f, G_PARAM_READWRITE);
	frame_props[FPROP_LABEL_WIDGET] =
		g_param_spec_object("label-widget", "Label widget", "The label widget",
				    GTK_TYPE_WIDGET, G_PARAM_READWRITE);
	frame_props[FPROP_CHILD] = g_param_spec_object("child", "Child", "The child widget",
						       GTK_TYPE_WIDGET, G_PARAM_READWRITE);
	g_object_class_install_properties(object_class, N_FRAME_PROPS, frame_props);
}

static void gtk_frame_init(GtkFrame *self)
{
	GtkFramePrivate *priv = frame_priv(self);
	priv->child = NULL;
	priv->label_widget = NULL;
	priv->internal_label = FALSE;
	priv->label_xalign = 0.0f;
	priv->label_yalign = 0.0f;
}

GtkWidget *gtk_frame_new(const char *label)
{
	GtkFrame *frame = g_object_new(GTK_TYPE_FRAME, NULL);
	if (label)
		gtk_frame_set_label(frame, label);
	return GTK_WIDGET(frame);
}

void gtk_frame_set_label(GtkFrame *frame, const char *label)
{
	g_return_if_fail(GTK_IS_FRAME(frame));
	if (!label) {
		gtk_frame_set_label_widget(frame, NULL);
		return;
	}
	GtkWidget *label_widget = gtk_label_new(label);
	gtk_widget_set_can_target(label_widget, FALSE);
	gtk_frame_set_label_widget(frame, label_widget);
	frame_priv(frame)->internal_label = TRUE;
	g_object_notify_by_pspec(G_OBJECT(frame), frame_props[FPROP_LABEL]);
}

const char *gtk_frame_get_label(GtkFrame *frame)
{
	g_return_val_if_fail(GTK_IS_FRAME(frame), NULL);
	GtkFramePrivate *priv = frame_priv(frame);
	if (priv->label_widget && GTK_IS_LABEL(priv->label_widget))
		return gtk_label_get_text(GTK_LABEL(priv->label_widget));
	return NULL;
}

void gtk_frame_set_label_widget(GtkFrame *frame, GtkWidget *label_widget)
{
	g_return_if_fail(GTK_IS_FRAME(frame));
	GtkFramePrivate *priv = frame_priv(frame);
	if (priv->label_widget == label_widget)
		return;
	if (label_widget && gtk_widget_get_parent(label_widget) != NULL &&
	    gtk_widget_get_parent(label_widget) != GTK_WIDGET(frame)) {
		g_warning("gtk_frame_set_label_widget: widget already has a parent");
		return;
	}
	if (priv->label_widget) {
		GtkWidget *old = priv->label_widget;
		priv->label_widget = NULL;
		priv->internal_label = FALSE;
		if (gtk_widget_get_parent(old) == GTK_WIDGET(frame))
			gtk_widget_unparent(old);
	}
	if (label_widget) {
		if (gtk_widget_get_parent(label_widget) == NULL)
			gtk_widget_set_parent(label_widget, GTK_WIDGET(frame));
		priv->label_widget = label_widget;
	}
	g_object_notify_by_pspec(G_OBJECT(frame), frame_props[FPROP_LABEL_WIDGET]);
	g_object_notify_by_pspec(G_OBJECT(frame), frame_props[FPROP_LABEL]);
	gtk_widget_queue_resize(GTK_WIDGET(frame));
	gtk_widget_queue_draw(GTK_WIDGET(frame));
}

GtkWidget *gtk_frame_get_label_widget(GtkFrame *frame)
{
	g_return_val_if_fail(GTK_IS_FRAME(frame), NULL);
	return frame_priv(frame)->label_widget;
}

void gtk_frame_set_label_xalign(GtkFrame *frame, float xalign)
{
	g_return_if_fail(GTK_IS_FRAME(frame));
	if (xalign < 0.0f)
		xalign = 0.0f;
	if (xalign > 1.0f)
		xalign = 1.0f;
	GtkFramePrivate *priv = frame_priv(frame);
	if (priv->label_xalign == xalign)
		return;
	priv->label_xalign = xalign;
	g_object_notify_by_pspec(G_OBJECT(frame), frame_props[FPROP_LABEL_XALIGN]);
	gtk_widget_queue_resize(GTK_WIDGET(frame));
}

float gtk_frame_get_label_xalign(GtkFrame *frame)
{
	g_return_val_if_fail(GTK_IS_FRAME(frame), 0.0f);
	return frame_priv(frame)->label_xalign;
}

void gtk_frame_set_label_yalign(GtkFrame *frame, float yalign)
{
	g_return_if_fail(GTK_IS_FRAME(frame));
	if (yalign < 0.0f)
		yalign = 0.0f;
	if (yalign > 1.0f)
		yalign = 1.0f;
	GtkFramePrivate *priv = frame_priv(frame);
	if (priv->label_yalign == yalign)
		return;
	priv->label_yalign = yalign;
	g_object_notify_by_pspec(G_OBJECT(frame), frame_props[FPROP_LABEL_YALIGN]);
	gtk_widget_queue_resize(GTK_WIDGET(frame));
}

float gtk_frame_get_label_yalign(GtkFrame *frame)
{
	g_return_val_if_fail(GTK_IS_FRAME(frame), 0.0f);
	return frame_priv(frame)->label_yalign;
}

void gtk_frame_set_label_align(GtkFrame *frame, float xalign)
{
	gtk_frame_set_label_xalign(frame, xalign);
}

float gtk_frame_get_label_align(GtkFrame *frame)
{
	return gtk_frame_get_label_xalign(frame);
}

void gtk_frame_set_child(GtkFrame *frame, GtkWidget *child)
{
	g_return_if_fail(GTK_IS_FRAME(frame));
	GtkFramePrivate *priv = frame_priv(frame);
	if (priv->child == child)
		return;
	if (child && gtk_widget_get_parent(child) != NULL &&
	    gtk_widget_get_parent(child) != GTK_WIDGET(frame)) {
		g_warning("gtk_frame_set_child: child already has a different parent");
		return;
	}
	if (priv->child) {
		GtkWidget *old = priv->child;
		priv->child = NULL;
		if (gtk_widget_get_parent(old) == GTK_WIDGET(frame))
			gtk_widget_unparent(old);
	}
	if (child) {
		if (gtk_widget_get_parent(child) == NULL)
			gtk_widget_set_parent(child, GTK_WIDGET(frame));
		priv->child = child;
	}
	g_object_notify_by_pspec(G_OBJECT(frame), frame_props[FPROP_CHILD]);
	gtk_widget_queue_resize(GTK_WIDGET(frame));
	gtk_widget_queue_draw(GTK_WIDGET(frame));
}

GtkWidget *gtk_frame_get_child(GtkFrame *frame)
{
	g_return_val_if_fail(GTK_IS_FRAME(frame), NULL);
	return frame_priv(frame)->child;
}
