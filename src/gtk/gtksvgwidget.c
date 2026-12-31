/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * GtkSvgWidget — interactive widget wrapper around GtkSvg.
 */
#include "gtk-private.h"
#include "gtk-widgets-private.h"
#include "gtk-keyboard-private.h"
#include "svg-private.h"

#include <math.h>
#include <string.h>

struct _GtkSvgWidget {
	GtkWidget parent_instance;
	GtkSvg *svg;
	char *resource;
	GPtrArray *links; /* SvgElement* borrowed from document */
	int focus_index;
	SvgElement *hover;
	SvgElement *active;
	SvgElement *focus;
};

typedef struct {
	int unused;
} GtkSvgWidgetPrivate;

G_DEFINE_TYPE_WITH_CODE(GtkSvgWidget, gtk_svg_widget, GTK_TYPE_WIDGET,
			G_ADD_PRIVATE(GtkSvgWidget))

enum {
	PROP_RESOURCE = 1,
	PROP_STATE,
	PROP_STYLESHEET,
	PROP_SVG,
	N_PROPS
};

enum {
	SIG_ACTIVATE = 0,
	SIG_ERROR,
	N_SIGS
};

static GParamSpec *widget_props[N_PROPS];
static guint widget_signals[N_SIGS];

static void svg_widget_update_interaction(GtkSvgWidget *self)
{
	GtkSvg *svg = self->svg;
	if (!svg)
		return;
	SvgInteraction in = {
		.hover = self->hover,
		.active = self->active,
		.focus = self->focus,
		.visited = NULL,
	};
	dtk_svg_set_interaction(svg, &in);
}

static void svg_widget_clear_interaction(GtkSvgWidget *self)
{
	self->hover = NULL;
	self->active = NULL;
	self->focus = NULL;
	self->focus_index = -1;
	svg_widget_update_interaction(self);
}

static void svg_widget_refresh_links(GtkSvgWidget *self)
{
	g_ptr_array_set_size(self->links, 0);
	SvgDocument *doc = self->svg ? dtk_svg_get_document(self->svg) : NULL;
	if (doc)
		svg_document_find_links(doc, self->links);
	self->focus_index = -1;
	self->focus = NULL;
	if (self->links->len > 0) {
		for (guint i = 0; i < self->links->len; i++) {
			SvgElement *el = g_ptr_array_index(self->links, i);
			if (el->autofocus) {
				self->focus_index = (int)i;
				self->focus = el;
				break;
			}
		}
	}
	svg_widget_update_interaction(self);
}

static SvgElement *find_link_ancestor(SvgElement *el)
{
	for (SvgElement *e = el; e; e = e->parent) {
		if (e->kind == SVG_EL_A) {
			const char *href = svg_element_get_attr(e, "href");
			if (href && *href)
				return e;
		}
	}
	return NULL;
}

static int link_index(GtkSvgWidget *self, SvgElement *link)
{
	if (!link)
		return -1;
	for (guint i = 0; i < self->links->len; i++) {
		if (g_ptr_array_index(self->links, i) == link)
			return (int)i;
	}
	return -1;
}

static void svg_widget_emit_activate(GtkSvgWidget *self, SvgElement *link)
{
	if (!link || link->kind != SVG_EL_A)
		return;
	const char *id = link->id;
	const char *href = svg_element_get_attr(link, "href");
	g_signal_emit(self, widget_signals[SIG_ACTIVATE], 0, id, href);
	dtk_svg_mark_visited(self->svg, link);
}

static void svg_widget_get_padding(GtkSvgWidget *self, int *pl, int *pr, int *pt, int *pb)
{
	GtkWidget *widget = GTK_WIDGET(self);
	dtk_wx_padding(widget, 0, 0, 0, 0, pl, pr, pt, pb);
}

static SvgElement *svg_widget_pick(GtkSvgWidget *self, double x, double y)
{
	GtkWidget *widget = GTK_WIDGET(self);
	int pl = 0, pr = 0, pt = 0, pb = 0;
	svg_widget_get_padding(self, &pl, &pr, &pt, &pb);
	int cw = gtk_widget_get_width(widget) - pl - pr;
	int ch = gtk_widget_get_height(widget) - pt - pb;
	if (cw <= 0 || ch <= 0)
		return NULL;
	double lx = x - pl, ly = y - pt;
	if (lx < 0 || ly < 0 || lx >= cw || ly >= ch)
		return NULL;
	return dtk_svg_pick_element(self->svg, lx, ly, cw, ch, NULL, NULL);
}

static gboolean svg_widget_key_handler(GtkWidget *widget, GdkEvent *event, gpointer data)
{
	(void)widget;
	GtkSvgWidget *self = data;
	if (!self || !self->svg || gdk_event_get_event_type(event) != GDK_KEY_PRESS)
		return FALSE;
	guint keyval = gdk_key_event_get_keyval(event);
	GdkModifierType mods = gdk_event_get_modifier_state(event);
	if (keyval == GDK_KEY_Return || keyval == GDK_KEY_KP_Enter ||
	    keyval == GDK_KEY_space) {
		SvgElement *link = self->focus;
		if (!link && self->links->len > 0) {
			self->focus_index = 0;
			link = g_ptr_array_index(self->links, 0);
			self->focus = link;
			svg_widget_update_interaction(self);
		}
		if (link) {
			svg_widget_emit_activate(self, link);
			return TRUE;
		}
		return FALSE;
	}
	if (keyval == GDK_KEY_Tab || keyval == GDK_KEY_ISO_Left_Tab) {
		if (self->links->len <= 1)
			return FALSE;
		gboolean backward = keyval == GDK_KEY_ISO_Left_Tab ||
				    (mods & GDK_SHIFT_MASK) != 0;
		if (self->focus_index < 0) {
			self->focus_index = backward ? (int)self->links->len - 1 : 0;
			self->focus = g_ptr_array_index(self->links, self->focus_index);
			svg_widget_update_interaction(self);
			return TRUE;
		}
		int next = self->focus_index + (backward ? -1 : 1);
		if (next < 0 || next >= (int)self->links->len) {
			self->focus = NULL;
			svg_widget_update_interaction(self);
			return FALSE;
		}
		self->focus_index = next;
		self->focus = g_ptr_array_index(self->links, next);
		svg_widget_update_interaction(self);
		return TRUE;
	}
	return FALSE;
}

static gboolean svg_widget_pointer_motion(GtkWidget *widget, double x, double y)
{
	GtkSvgWidget *self = GTK_SVG_WIDGET(widget);
	if (!gtk_widget_is_sensitive(widget))
		return FALSE;
	SvgElement *hit = svg_widget_pick(self, x, y);
	SvgElement *hover_link = hit ? find_link_ancestor(hit) : NULL;
	if (self->hover != hit) {
		self->hover = hit;
		svg_widget_update_interaction(self);
	}
	gtk_widget_set_cursor_from_name(widget, hover_link ? "pointer" : NULL);
	return hit != NULL;
}

static gboolean svg_widget_pointer_press(GtkWidget *widget, double x, double y)
{
	GtkSvgWidget *self = GTK_SVG_WIDGET(widget);
	if (!gtk_widget_is_sensitive(widget))
		return FALSE;
	if (x < 0 || y < 0 || x >= gtk_widget_get_width(widget) ||
	    y >= gtk_widget_get_height(widget))
		return FALSE;
	SvgElement *hit = svg_widget_pick(self, x, y);
	SvgElement *link = hit ? find_link_ancestor(hit) : NULL;
	self->active = hit;
	self->hover = hit;
	if (link) {
		self->focus = link;
		self->focus_index = link_index(self, link);
	} else if (hit) {
		self->focus = hit;
	}
	svg_widget_update_interaction(self);
	return TRUE;
}

static gboolean svg_widget_pointer_release(GtkWidget *widget, double x, double y)
{
	GtkSvgWidget *self = GTK_SVG_WIDGET(widget);
	(void)x;
	(void)y;
	if (!gtk_widget_is_sensitive(widget))
		return FALSE;
	SvgElement *link = self->active ? find_link_ancestor(self->active) : NULL;
	if (!link && self->focus)
		link = find_link_ancestor(self->focus);
	if (link)
		svg_widget_emit_activate(self, link);
	self->active = NULL;
	svg_widget_update_interaction(self);
	return link != NULL;
}

static void svg_widget_measure(GtkWidget *widget, GtkOrientation orientation, int for_size,
			       int *minimum, int *natural, int *minimum_baseline,
			       int *natural_baseline)
{
	GtkSvgWidget *self = GTK_SVG_WIDGET(widget);
	double nat_w = 16.0, nat_h = 16.0;
	if (self->svg && self->links) {
		if (orientation == GTK_ORIENTATION_HORIZONTAL)
			gdk_paintable_compute_concrete_size(GDK_PAINTABLE(self->svg), 0.0,
							    for_size < 0 ? 0.0 : (double)for_size,
							    16.0, 16.0, &nat_w, &nat_h);
		else
			gdk_paintable_compute_concrete_size(GDK_PAINTABLE(self->svg),
							    for_size < 0 ? 0.0 : (double)for_size,
							    0.0, 16.0, 16.0, &nat_w, &nat_h);
	}
	double nat = orientation == GTK_ORIENTATION_HORIZONTAL ? nat_w : nat_h;
	if (nat < 0.0 || !isfinite(nat))
		nat = 16.0;
	if (minimum)
		*minimum = 0;
	if (natural)
		*natural = (int)ceil(nat);
	if (minimum_baseline)
		*minimum_baseline = -1;
	if (natural_baseline)
		*natural_baseline = -1;
}

static void svg_widget_snapshot(GtkWidget *widget, GtkSnapshot *snapshot)
{
	GtkSvgWidget *self = GTK_SVG_WIDGET(widget);
	int width = gtk_widget_get_width(widget);
	int height = gtk_widget_get_height(widget);
	if (width <= 0 || height <= 0 || !self->svg)
		return;
	dtk_widget_paint_background(widget, snapshot, 0.0f);
	const DtkCssStyle *style = dtk_widget_get_css_style(widget);
	int pl = 0, pr = 0, pt = 0, pb = 0;
	svg_widget_get_padding(self, &pl, &pr, &pt, &pb);
	int cw = width - pl - pr;
	int ch = height - pt - pb;
	if (cw <= 0 || ch <= 0)
		return;
	GdkRGBA colors[5];
	svg_default_symbolic_colors(colors);
	GdkRGBA fg;
	gtk_widget_get_color(widget, &fg);
	colors[0] = fg;
	double weight = style && style->font_weight > 0 ? style->font_weight : 400.0;
	gtk_snapshot_save(snapshot);
	gtk_snapshot_translate(snapshot, &GRAPHENE_POINT_INIT((float)pl, (float)pt));
	if (gtk_widget_get_overflow(widget) != GTK_OVERFLOW_VISIBLE) {
		graphene_rect_t clip = GRAPHENE_RECT_INIT(0, 0, (float)cw, (float)ch);
		gtk_snapshot_push_clip(snapshot, &clip);
		gtk_symbolic_paintable_snapshot_with_weight(GTK_SYMBOLIC_PAINTABLE(self->svg),
							    snapshot, (double)cw, (double)ch,
							    colors, 5, weight);
		gtk_snapshot_pop(snapshot);
	} else {
		gtk_symbolic_paintable_snapshot_with_weight(GTK_SYMBOLIC_PAINTABLE(self->svg),
							    snapshot, (double)cw, (double)ch,
							    colors, 5, weight);
	}
	gtk_snapshot_restore(snapshot);
}

static void svg_widget_realize(GtkWidget *widget)
{
	GtkSvgWidget *self = GTK_SVG_WIDGET(widget);
	if (self->svg) {
		gtk_svg_set_frame_clock(self->svg, gtk_widget_get_frame_clock(widget));
		gtk_svg_play(self->svg);
	}
}

static void svg_widget_error_cb(GtkSvg *svg, const GError *error, gpointer data)
{
	(void)svg;
	GtkSvgWidget *self = data;
	g_signal_emit(self, widget_signals[SIG_ERROR], 0, error);
}

static void svg_widget_invalidate_contents_cb(GtkSvg *svg, GtkSvgWidget *self)
{
	(void)svg;
	gtk_widget_queue_draw(GTK_WIDGET(self));
}

static void svg_widget_invalidate_size_cb(GtkSvg *svg, GtkSvgWidget *self)
{
	(void)svg;
	gtk_widget_queue_resize(GTK_WIDGET(self));
	gtk_widget_queue_draw(GTK_WIDGET(self));
}

static void svg_widget_get_property(GObject *object, guint prop_id, GValue *value,
				    GParamSpec *pspec)
{
	(void)pspec;
	GtkSvgWidget *self = GTK_SVG_WIDGET(object);
	switch (prop_id) {
	case PROP_RESOURCE:
		g_value_set_string(value, self->resource);
		break;
	case PROP_STATE:
		g_value_set_uint(value, self->svg ? gtk_svg_get_state(self->svg) : 0);
		break;
	case PROP_STYLESHEET:
		g_value_set_boxed(value, self->svg ? gtk_svg_get_stylesheet(self->svg) : NULL);
		break;
	case PROP_SVG:
		g_value_set_object(value, self->svg);
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
		break;
	}
}

static void svg_widget_set_property(GObject *object, guint prop_id, const GValue *value,
				    GParamSpec *pspec)
{
	(void)pspec;
	GtkSvgWidget *self = GTK_SVG_WIDGET(object);
	switch (prop_id) {
	case PROP_RESOURCE: {
		const char *res = g_value_get_string(value);
		g_free(self->resource);
		self->resource = res ? g_strdup(res) : NULL;
		if (res && *res && self->svg) {
			gtk_svg_load_from_resource(self->svg, res);
			gtk_svg_play(self->svg);
			svg_widget_refresh_links(self);
		}
		break;
	}
	case PROP_STATE:
		gtk_svg_widget_set_state(self, g_value_get_uint(value));
		break;
	case PROP_STYLESHEET:
		gtk_svg_widget_set_stylesheet(self, g_value_get_boxed(value));
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
		break;
	}
}

static void svg_widget_dispose(GObject *object)
{
	GtkSvgWidget *self = GTK_SVG_WIDGET(object);
	if (self->svg) {
		g_signal_handlers_disconnect_by_func(self->svg, G_CALLBACK(svg_widget_error_cb), self);
		g_signal_handlers_disconnect_by_func(self->svg,
						     G_CALLBACK(svg_widget_invalidate_contents_cb),
						     self);
		g_signal_handlers_disconnect_by_func(self->svg,
						     G_CALLBACK(svg_widget_invalidate_size_cb),
						     self);
		g_object_unref(self->svg);
		self->svg = NULL;
	}
	if (self->links) {
		g_ptr_array_free(self->links, TRUE);
		self->links = NULL;
	}
	g_free(self->resource);
	self->resource = NULL;
	G_OBJECT_CLASS(gtk_svg_widget_parent_class)->dispose(object);
}

static void gtk_svg_widget_class_init(GtkSvgWidgetClass *klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS(klass);
	GtkWidgetClass *widget_class = GTK_WIDGET_CLASS(klass);
	object_class->get_property = svg_widget_get_property;
	object_class->set_property = svg_widget_set_property;
	object_class->dispose = svg_widget_dispose;
	widget_class->measure = svg_widget_measure;
	widget_class->snapshot = svg_widget_snapshot;
	widget_class->realize = svg_widget_realize;
	widget_class->pointer_motion = svg_widget_pointer_motion;
	widget_class->pointer_press = svg_widget_pointer_press;
	widget_class->pointer_release = svg_widget_pointer_release;

	widget_props[PROP_RESOURCE] =
		g_param_spec_string("resource", NULL, NULL, NULL,
				    G_PARAM_READWRITE | G_PARAM_STATIC_NAME |
				    G_PARAM_EXPLICIT_NOTIFY);
	widget_props[PROP_STATE] =
		g_param_spec_uint("state", NULL, NULL, 0, G_MAXUINT, 0,
				  G_PARAM_READWRITE | G_PARAM_STATIC_NAME |
				  G_PARAM_EXPLICIT_NOTIFY);
	widget_props[PROP_STYLESHEET] =
		g_param_spec_boxed("stylesheet", NULL, NULL, G_TYPE_BYTES,
				   G_PARAM_READWRITE | G_PARAM_STATIC_NAME |
				   G_PARAM_EXPLICIT_NOTIFY);
	widget_props[PROP_SVG] =
		g_param_spec_object("svg", NULL, NULL, GTK_TYPE_SVG,
				    G_PARAM_READABLE | G_PARAM_STATIC_NAME |
				    G_PARAM_EXPLICIT_NOTIFY);
	g_object_class_install_properties(object_class, N_PROPS, widget_props);

	widget_signals[SIG_ACTIVATE] =
		g_signal_new("activate", G_TYPE_FROM_CLASS(klass), G_SIGNAL_RUN_LAST, 0,
			     NULL, NULL, NULL, G_TYPE_NONE, 2, G_TYPE_STRING, G_TYPE_STRING);
	widget_signals[SIG_ERROR] =
		g_signal_new("error", G_TYPE_FROM_CLASS(klass), G_SIGNAL_RUN_LAST, 0,
			     NULL, NULL, NULL, G_TYPE_NONE, 1, G_TYPE_ERROR);
	gtk_widget_class_set_css_name(widget_class, "svg");
}

static void gtk_svg_widget_init(GtkSvgWidget *self)
{
	GtkWidget *widget = GTK_WIDGET(self);
	gtk_widget_set_focusable(widget, TRUE);
	gtk_widget_set_can_focus(widget, TRUE);
	self->links = g_ptr_array_new();
	self->focus_index = -1;
	self->svg = gtk_svg_new();
	gtk_svg_play(self->svg);
	g_signal_connect(self->svg, "invalidate-contents",
			 G_CALLBACK(svg_widget_invalidate_contents_cb), self);
	g_signal_connect(self->svg, "invalidate-size",
			 G_CALLBACK(svg_widget_invalidate_size_cb), self);
	g_signal_connect(self->svg, "error", G_CALLBACK(svg_widget_error_cb), self);
	dtk_widget_set_key_handler(widget, svg_widget_key_handler, self);
}

GtkSvgWidget *gtk_svg_widget_new(void)
{
	return g_object_new(GTK_TYPE_SVG_WIDGET, NULL);
}

void gtk_svg_widget_load_from_bytes(GtkSvgWidget *self, GBytes *bytes)
{
	g_return_if_fail(GTK_IS_SVG_WIDGET(self));
	g_return_if_fail(bytes != NULL);
	if (self->resource) {
		g_free(self->resource);
		self->resource = NULL;
		g_object_notify_by_pspec(G_OBJECT(self), widget_props[PROP_RESOURCE]);
	}
	svg_widget_clear_interaction(self);
	gtk_svg_load_from_bytes(self->svg, bytes);
	gtk_svg_play(self->svg);
	svg_widget_refresh_links(self);
	gtk_widget_queue_resize(GTK_WIDGET(self));
	gtk_widget_queue_draw(GTK_WIDGET(self));
}

void gtk_svg_widget_set_stylesheet(GtkSvgWidget *self, GBytes *bytes)
{
	g_return_if_fail(GTK_IS_SVG_WIDGET(self));
	gtk_svg_set_stylesheet(self->svg, bytes);
	g_object_notify_by_pspec(G_OBJECT(self), widget_props[PROP_STYLESHEET]);
	gtk_widget_queue_draw(GTK_WIDGET(self));
}

GBytes *gtk_svg_widget_get_stylesheet(GtkSvgWidget *self)
{
	g_return_val_if_fail(GTK_IS_SVG_WIDGET(self), NULL);
	return gtk_svg_get_stylesheet(self->svg);
}

void gtk_svg_widget_set_state(GtkSvgWidget *self, unsigned int state)
{
	g_return_if_fail(GTK_IS_SVG_WIDGET(self));
	g_return_if_fail(state <= 63);
	if (gtk_svg_get_state(self->svg) == state)
		return;
	gtk_svg_set_state(self->svg, state);
	g_object_notify_by_pspec(G_OBJECT(self), widget_props[PROP_STATE]);
	gtk_widget_queue_draw(GTK_WIDGET(self));
}

unsigned int gtk_svg_widget_get_state(GtkSvgWidget *self)
{
	g_return_val_if_fail(GTK_IS_SVG_WIDGET(self), 0);
	return gtk_svg_get_state(self->svg);
}
