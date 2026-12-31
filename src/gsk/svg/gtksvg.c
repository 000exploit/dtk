/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * GtkSvg — native SVG paintable implementing GdkPaintable and
 * GtkSymbolicPaintable on DTK's built-in SVG parser/renderer.
 */
#include "svg-private.h"
#include "gdk-private.h"

#include <math.h>
#include <string.h>

#define SVG_MAX_SNAPSHOT_DIM 4096
#define SVG_INITIAL_PREV_STATE UINT_MAX

struct _GtkSvg {
	GObject parent_instance;
	SvgDocument *doc;
	GBytes *source_bytes;
	char *resource;
	GtkSvgFeatures features;
	gboolean playing;
	double weight;
	unsigned int state;
	unsigned int prev_state;
	GtkOverflow overflow;
	GBytes *stylesheet;
	GtkSettings *settings;
	GdkFrameClock *clock;
	gulong clock_update_id;
	gboolean has_load_time;
	gboolean manual_time;
	gint64 load_time_us;
	gint64 current_time_us;
	gint64 state_change_us;
	SvgInteraction interaction;
	guint interaction_revision;
	/* snapshot cache */
	GdkTexture *cache_texture;
	int cache_px_w, cache_px_h;
	double cache_width, cache_height;
	unsigned int cache_state, cache_prev_state;
	double cache_weight;
	int cache_overflow;
	GdkRGBA cache_colors[5];
	gsize cache_n_colors;
	guint cache_interaction_rev;
	gint64 cache_time, cache_load_time, cache_state_change;
	gboolean cache_has_framing;
};

enum {
	PROP_RESOURCE = 1,
	PROP_FEATURES,
	PROP_PLAYING,
	PROP_WEIGHT,
	PROP_STATE,
	PROP_OVERFLOW,
	PROP_STYLESHEET,
	N_PROPERTIES
};

static GParamSpec *svg_properties[N_PROPERTIES];
static guint svg_signals[3]; /* invalidate-contents, invalidate-size, error */

static void gtk_svg_paintable_init(GdkPaintableInterface *iface);
static void gtk_svg_symbolic_init(GtkSymbolicPaintableInterface *iface);

G_DEFINE_TYPE_WITH_CODE(GtkSvg, gtk_svg, G_TYPE_OBJECT,
			G_IMPLEMENT_INTERFACE(GDK_TYPE_PAINTABLE, gtk_svg_paintable_init)
			G_IMPLEMENT_INTERFACE(GTK_TYPE_SYMBOLIC_PAINTABLE, gtk_svg_symbolic_init))

static void gtk_svg_clear_cache(GtkSvg *self)
{
	if (self->cache_texture) {
		g_object_unref(self->cache_texture);
		self->cache_texture = NULL;
	}
	self->cache_px_w = self->cache_px_h = 0;
	self->cache_n_colors = 0;
}

static void gtk_svg_clock_disconnect(GtkSvg *self)
{
	if (self->clock && self->clock_update_id) {
		g_signal_handler_disconnect(self->clock, self->clock_update_id);
		self->clock_update_id = 0;
	}
}

static SvgRenderParams gtk_svg_make_params(GtkSvg *self, double width, double height,
					   int surface_w, int surface_h, const GdkRGBA *colors,
					   gsize n_colors, double weight)
{
	SvgRenderParams p;
	memset(&p, 0, sizeof(p));
	p.width = width;
	p.height = height;
	p.state = self->state;
	p.prev_state = self->prev_state;
	p.time_us = self->current_time_us;
	p.load_time_us = self->has_load_time ? self->load_time_us : 0;
	p.state_change_us = self->state_change_us;
	p.animations = (self->features & GTK_SVG_ANIMATIONS) != 0;
	p.playing = self->playing && (self->clock != NULL || self->manual_time);
	p.has_clock = self->clock != NULL;
	p.colors = colors;
	p.n_colors = n_colors;
	p.weight = weight;
	p.overflow = self->overflow;
	p.interaction = &self->interaction;
	(void)surface_w;
	(void)surface_h;
	return p;
}

static void gtk_svg_clock_update(GdkFrameClock *clock, gpointer data)
{
	GtkSvg *self = data;
	if (!self || self->clock != clock || !self->playing)
		return;
	gint64 time = gdk_frame_clock_get_frame_time(clock);
	gboolean changed = time != self->current_time_us;
	if (changed) {
		self->current_time_us = time;
		gdk_paintable_invalidate_contents(GDK_PAINTABLE(self));
	}
	GdkRGBA palette[5];
	svg_default_symbolic_colors(palette);
	SvgRenderParams p = gtk_svg_make_params(self, 0, 0, 0, 0, palette, 0, 400);
	if (self->doc && svg_document_has_running_animations(self->doc, &p)) {
		gdk_frame_clock_request_phase(clock, GDK_FRAME_CLOCK_PHASE_UPDATE);
	}
}

static void gtk_svg_clock_connect(GtkSvg *self)
{
	if (!self->clock || self->clock_update_id || !self->playing)
		return;
	self->clock_update_id = g_signal_connect(self->clock, "update",
						 G_CALLBACK(gtk_svg_clock_update), self);
	gdk_frame_clock_request_phase(self->clock, GDK_FRAME_CLOCK_PHASE_UPDATE);
}

static void gtk_svg_maybe_request_frame(GtkSvg *self)
{
	if (!self->clock || !self->playing || !self->doc)
		return;
	if (!self->clock_update_id)
		gtk_svg_clock_connect(self);
	gdk_frame_clock_request_phase(self->clock, GDK_FRAME_CLOCK_PHASE_UPDATE);
}

static void gtk_svg_clear_content(GtkSvg *self)
{
	gtk_svg_clear_cache(self);
	if (self->doc) {
		svg_document_free(self->doc);
		self->doc = NULL;
	}
	if (self->source_bytes) {
		g_bytes_unref(self->source_bytes);
		self->source_bytes = NULL;
	}
	g_free(self->resource);
	self->resource = NULL;
	self->state = 0;
	self->prev_state = SVG_INITIAL_PREV_STATE;
	self->has_load_time = FALSE;
	self->manual_time = FALSE;
	self->load_time_us = 0;
	self->current_time_us = 0;
	self->state_change_us = 0;
}

static void gtk_svg_init_from_bytes(GtkSvg *self, GBytes *bytes)
{
	if (!bytes)
		return;
	gsize len = 0;
	const guint8 *data = g_bytes_get_data(bytes, &len);
	gtk_svg_clear_content(self);
	self->source_bytes = g_bytes_ref(bytes);
	gsize css_len = 0;
	const char *css = NULL;
	if (self->stylesheet)
		css = g_bytes_get_data(self->stylesheet, &css_len);
	self->doc = svg_document_parse(self, data, len, self->features, css, css_len);
	if (self->doc) {
		self->state = self->doc->initial_state;
		self->prev_state = self->state;
	}
	if (self->playing && self->clock) {
		self->load_time_us = gdk_frame_clock_get_frame_time(self->clock);
		self->current_time_us = self->load_time_us;
		self->has_load_time = TRUE;
		gtk_svg_maybe_request_frame(self);
	}
}

static void gtk_svg_init_from_resource(GtkSvg *self, const char *path)
{
	if (!path)
		return;
	GBytes *bytes = g_resources_lookup_data(path, 0, NULL);
	if (bytes) {
		gsize len = 0;
		const guint8 *data = g_bytes_get_data(bytes, &len);
		gtk_svg_clear_content(self);
		self->resource = g_strdup(path);
		self->source_bytes = bytes; /* take ref */
		gsize css_len = 0;
		const char *css = NULL;
		if (self->stylesheet)
			css = g_bytes_get_data(self->stylesheet, &css_len);
		self->doc = svg_document_parse(self, data, len, self->features, css, css_len);
		if (self->doc) {
			self->state = self->doc->initial_state;
			self->prev_state = self->state;
		}
		if (self->playing && self->clock) {
			self->load_time_us = gdk_frame_clock_get_frame_time(self->clock);
			self->current_time_us = self->load_time_us;
			self->has_load_time = TRUE;
			gtk_svg_maybe_request_frame(self);
		}
	} else {
		gtk_svg_clear_content(self);
		self->resource = g_strdup(path);
		GError *err = g_error_new(GTK_SVG_ERROR, GTK_SVG_ERROR_INVALID_REFERENCE,
					  "Resource '%s' not found", path);
		dtk_svg_record_error_meta(err, "svg", NULL, "svg", NULL, NULL);
		dtk_svg_emit_error_internal(self, err);
		g_error_free(err);
	}
}

static void gtk_svg_get_property(GObject *object, guint prop_id, GValue *value,
				 GParamSpec *pspec)
{
	(void)pspec;
	GtkSvg *self = GTK_SVG(object);
	switch (prop_id) {
	case PROP_RESOURCE:
		g_value_set_string(value, self->resource);
		break;
	case PROP_FEATURES:
		g_value_set_int(value, (int)self->features);
		break;
	case PROP_PLAYING:
		g_value_set_boolean(value, self->playing);
		break;
	case PROP_WEIGHT:
		g_value_set_double(value, self->weight);
		break;
	case PROP_STATE:
		g_value_set_uint(value, self->state);
		break;
	case PROP_OVERFLOW:
		g_value_set_int(value, (int)self->overflow);
		break;
	case PROP_STYLESHEET:
		g_value_set_boxed(value, self->stylesheet);
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
		break;
	}
}

static void gtk_svg_set_property(GObject *object, guint prop_id, const GValue *value,
				 GParamSpec *pspec)
{
	(void)pspec;
	GtkSvg *self = GTK_SVG(object);
	switch (prop_id) {
	case PROP_RESOURCE: {
		const char *res = g_value_get_string(value);
		if (res && *res)
			gtk_svg_load_from_resource(self, res);
		break;
	}
	case PROP_FEATURES:
		gtk_svg_set_features(self, (GtkSvgFeatures)g_value_get_int(value));
		break;
	case PROP_PLAYING:
		if (g_value_get_boolean(value))
			gtk_svg_play(self);
		else
			gtk_svg_pause(self);
		break;
	case PROP_WEIGHT:
		gtk_svg_set_weight(self, g_value_get_double(value));
		break;
	case PROP_STATE:
		gtk_svg_set_state(self, g_value_get_uint(value));
		break;
	case PROP_OVERFLOW:
		gtk_svg_set_overflow(self, (GtkOverflow)g_value_get_int(value));
		break;
	case PROP_STYLESHEET:
		gtk_svg_set_stylesheet(self, g_value_get_boxed(value));
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
		break;
	}
}

static void gtk_svg_dispose(GObject *object)
{
	GtkSvg *self = GTK_SVG(object);
	gtk_svg_clock_disconnect(self);
	if (self->clock) {
		g_object_unref(self->clock);
		self->clock = NULL;
	}
	gtk_svg_clear_cache(self);
	if (self->doc) {
		svg_document_free(self->doc);
		self->doc = NULL;
	}
	if (self->source_bytes) {
		g_bytes_unref(self->source_bytes);
		self->source_bytes = NULL;
	}
	if (self->stylesheet) {
		g_bytes_unref(self->stylesheet);
		self->stylesheet = NULL;
	}
	if (self->interaction.visited) {
		g_hash_table_destroy(self->interaction.visited);
		self->interaction.visited = NULL;
	}
	g_free(self->resource);
	self->resource = NULL;
	G_OBJECT_CLASS(gtk_svg_parent_class)->dispose(object);
}

static void gtk_svg_class_init(GtkSvgClass *klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS(klass);
	object_class->get_property = gtk_svg_get_property;
	object_class->set_property = gtk_svg_set_property;
	object_class->dispose = gtk_svg_dispose;

	svg_properties[PROP_RESOURCE] =
		g_param_spec_string("resource", NULL, NULL, NULL,
				    G_PARAM_READWRITE | G_PARAM_STATIC_NAME |
				    G_PARAM_EXPLICIT_NOTIFY);
	svg_properties[PROP_FEATURES] =
		g_param_spec_int("features", NULL, NULL, 0, 255,
				 (int)GTK_SVG_DEFAULT_FEATURES,
				 G_PARAM_READWRITE | G_PARAM_STATIC_NAME |
				 G_PARAM_EXPLICIT_NOTIFY);
	svg_properties[PROP_PLAYING] =
		g_param_spec_boolean("playing", NULL, NULL, FALSE,
				     G_PARAM_READWRITE | G_PARAM_STATIC_NAME |
				     G_PARAM_EXPLICIT_NOTIFY);
	svg_properties[PROP_WEIGHT] =
		g_param_spec_double("weight", NULL, NULL, -1.0, 1000.0, -1.0,
				    G_PARAM_READWRITE | G_PARAM_STATIC_NAME |
				    G_PARAM_EXPLICIT_NOTIFY);
	svg_properties[PROP_STATE] =
		g_param_spec_uint("state", NULL, NULL, 0, G_MAXUINT, 0,
				  G_PARAM_READWRITE | G_PARAM_STATIC_NAME |
				  G_PARAM_EXPLICIT_NOTIFY);
	svg_properties[PROP_OVERFLOW] =
		g_param_spec_int("overflow", NULL, NULL, 0, 2, (int)GTK_OVERFLOW_HIDDEN,
				 G_PARAM_READWRITE | G_PARAM_STATIC_NAME |
				 G_PARAM_EXPLICIT_NOTIFY);
	svg_properties[PROP_STYLESHEET] =
		g_param_spec_boxed("stylesheet", NULL, NULL, G_TYPE_BYTES,
				   G_PARAM_READWRITE | G_PARAM_STATIC_NAME |
				   G_PARAM_EXPLICIT_NOTIFY);
	g_object_class_install_properties(object_class, N_PROPERTIES, svg_properties);

	/* Per-object invalidation signals (DTK signal lookup is class-local). */
	svg_signals[0] = g_signal_lookup("invalidate-contents", G_TYPE_FROM_CLASS(klass));
	if (!svg_signals[0])
		svg_signals[0] = g_signal_new("invalidate-contents", G_TYPE_FROM_CLASS(klass),
					      G_SIGNAL_RUN_LAST, 0, NULL, NULL, NULL, G_TYPE_NONE,
					      0);
	svg_signals[1] = g_signal_lookup("invalidate-size", G_TYPE_FROM_CLASS(klass));
	if (!svg_signals[1])
		svg_signals[1] = g_signal_new("invalidate-size", G_TYPE_FROM_CLASS(klass),
					      G_SIGNAL_RUN_LAST, 0, NULL, NULL, NULL, G_TYPE_NONE,
					      0);
	svg_signals[2] = g_signal_new("error", G_TYPE_FROM_CLASS(klass),
				      G_SIGNAL_RUN_LAST, 0, NULL, NULL, NULL, G_TYPE_NONE, 1,
				      G_TYPE_ERROR);
}

static void gtk_svg_init(GtkSvg *self)
{
	self->features = GTK_SVG_DEFAULT_FEATURES;
	self->weight = -1.0;
	self->overflow = GTK_OVERFLOW_HIDDEN;
	self->state = 0;
	self->prev_state = SVG_INITIAL_PREV_STATE;
	self->interaction.visited = g_hash_table_new(g_direct_hash, g_direct_equal);
}

/* ------------------------------------------------------------------ */
/* Paintable interfaces                                                */
/* ------------------------------------------------------------------ */

static void gtk_svg_snapshot_full(GtkSvg *self, GdkSnapshot *snapshot, double width,
				  double height, const GdkRGBA *colors, gsize n_colors,
				  double weight)
{
	if (!self->doc || !snapshot || width <= 0.0 || height <= 0.0)
		return;
	if (self->weight >= 1.0)
		weight = self->weight;
	if (weight < 1.0)
		weight = 1.0;
	if (weight > 1000.0)
		weight = 1000.0;
	int W = (int)ceil(width), H = (int)ceil(height);
	if (W < 1) W = 1;
	if (H < 1) H = 1;
	if (W > SVG_MAX_SNAPSHOT_DIM) W = SVG_MAX_SNAPSHOT_DIM;
	if (H > SVG_MAX_SNAPSHOT_DIM) H = SVG_MAX_SNAPSHOT_DIM;
	if ((gint64)W * H > 16 * 1024 * 1024) {
		double f = sqrt((16.0 * 1024.0 * 1024.0) / ((double)W * H));
		W = (int)floor(W * f);
		H = (int)floor(H * f);
		if (W < 1) W = 1;
		if (H < 1) H = 1;
	}
	gboolean has_anim = (self->features & GTK_SVG_ANIMATIONS) &&
			    (self->doc->has_animations || self->state != self->prev_state);
	gboolean has_fade = (self->features & GTK_SVG_ANIMATIONS) &&
			    (self->state != self->prev_state);
	gboolean framing = has_anim || has_fade;
	gboolean cache_ok = FALSE;
	if (self->cache_texture && self->cache_px_w == W && self->cache_px_h == H &&
	    self->cache_width == width && self->cache_height == height &&
	    self->cache_state == self->state && self->cache_prev_state == self->prev_state &&
	    self->cache_weight == weight && self->cache_overflow == (int)self->overflow &&
	    self->cache_interaction_rev == self->interaction_revision &&
	    self->cache_n_colors == n_colors) {
		cache_ok = TRUE;
		for (gsize i = 0; i < n_colors && i < 5; i++) {
			if (memcmp(&self->cache_colors[i], &colors[i], sizeof(GdkRGBA)) != 0) {
				cache_ok = FALSE;
				break;
			}
		}
		if (cache_ok && (self->cache_has_framing != framing))
			cache_ok = FALSE;
		if (cache_ok && framing) {
			if (self->cache_time != self->current_time_us ||
			    self->cache_load_time != (self->has_load_time ? self->load_time_us : 0) ||
			    self->cache_state_change != self->state_change_us)
				cache_ok = FALSE;
		}
	}
	if (!cache_ok) {
		gtk_svg_clear_cache(self);
		DtkPaintSurface *surface = dtk_paint_surface_new(W, H, DTK_PAINT_ARGB8888);
		dtk_paint_surface_clear(surface, 0);
		SvgRenderParams params = gtk_svg_make_params(self, width, height, W, H, colors,
							      n_colors, weight);
		svg_document_render(self->doc, surface, &params);
		GdkTexture *tex = dtk_texture_new_from_surface(surface);
		if (!tex)
			return;
		self->cache_texture = tex;
		self->cache_px_w = W;
		self->cache_px_h = H;
		self->cache_width = width;
		self->cache_height = height;
		self->cache_state = self->state;
		self->cache_prev_state = self->prev_state;
		self->cache_weight = weight;
		self->cache_overflow = (int)self->overflow;
		self->cache_interaction_rev = self->interaction_revision;
		self->cache_has_framing = framing;
		self->cache_n_colors = n_colors < 5 ? n_colors : 5;
		for (gsize i = 0; i < self->cache_n_colors && colors; i++)
			self->cache_colors[i] = colors[i];
		self->cache_time = self->current_time_us;
		self->cache_load_time = self->has_load_time ? self->load_time_us : 0;
		self->cache_state_change = self->state_change_us;
	}
	if (self->cache_texture)
		gdk_paintable_snapshot(GDK_PAINTABLE(self->cache_texture), snapshot, width, height);
}

static void gtk_svg_snapshot(GdkPaintable *paintable, GdkSnapshot *snapshot, double width,
			     double height)
{
	gtk_svg_snapshot_full(GTK_SVG(paintable), snapshot, width, height, NULL, 0, 400.0);
}

static void gtk_svg_snapshot_symbolic(GtkSymbolicPaintable *paintable, GdkSnapshot *snapshot,
				      double width, double height, const GdkRGBA *colors,
				      gsize n_colors)
{
	gtk_svg_snapshot_full(GTK_SVG(paintable), snapshot, width, height, colors, n_colors,
			      400.0);
}

static void gtk_svg_snapshot_with_weight(GtkSymbolicPaintable *paintable,
					 GdkSnapshot *snapshot, double width, double height,
					 const GdkRGBA *colors, gsize n_colors, double weight)
{
	gtk_svg_snapshot_full(GTK_SVG(paintable), snapshot, width, height, colors, n_colors,
			      weight);
}

static int clamp_intrinsic(double v)
{
	if (!(v > 0.0) || !isfinite(v))
		return 0;
	if (v > 1e9)
		v = 1e9;
	return (int)ceil(v);
}

static int gtk_svg_get_intrinsic_width(GdkPaintable *paintable)
{
	GtkSvg *self = GTK_SVG(paintable);
	return self->doc ? clamp_intrinsic(self->doc->width) : 0;
}

static int gtk_svg_get_intrinsic_height(GdkPaintable *paintable)
{
	GtkSvg *self = GTK_SVG(paintable);
	return self->doc ? clamp_intrinsic(self->doc->height) : 0;
}

static double gtk_svg_get_intrinsic_aspect_ratio(GdkPaintable *paintable)
{
	GtkSvg *self = GTK_SVG(paintable);
	if (!self->doc || !(self->doc->width > 0) || !(self->doc->height > 0))
		return 0.0;
	return self->doc->width / self->doc->height;
}

static GdkPaintableFlags gtk_svg_get_flags(GdkPaintable *paintable)
{
	(void)paintable;
	return (GdkPaintableFlags)0;
}

static void gtk_svg_paintable_init(GdkPaintableInterface *iface)
{
	iface->snapshot = gtk_svg_snapshot;
	iface->get_intrinsic_width = gtk_svg_get_intrinsic_width;
	iface->get_intrinsic_height = gtk_svg_get_intrinsic_height;
	iface->get_intrinsic_aspect_ratio = gtk_svg_get_intrinsic_aspect_ratio;
	iface->get_flags = gtk_svg_get_flags;
}

static void gtk_svg_symbolic_init(GtkSymbolicPaintableInterface *iface)
{
	iface->snapshot_symbolic = gtk_svg_snapshot_symbolic;
	iface->snapshot_with_weight = gtk_svg_snapshot_with_weight;
}

/* ------------------------------------------------------------------ */
/* Public API                                                          */
/* ------------------------------------------------------------------ */

GtkSvg *gtk_svg_new(void)
{
	return g_object_new(GTK_TYPE_SVG, NULL);
}

GtkSvg *gtk_svg_new_from_bytes(GBytes *bytes)
{
	g_return_val_if_fail(bytes != NULL, NULL);
	GtkSvg *self = g_object_new(GTK_TYPE_SVG, NULL);
	gtk_svg_init_from_bytes(self, bytes);
	return self;
}

GtkSvg *gtk_svg_new_from_resource(const char *path)
{
	g_return_val_if_fail(path != NULL, NULL);
	GtkSvg *self = g_object_new(GTK_TYPE_SVG, NULL);
	gtk_svg_init_from_resource(self, path);
	return self;
}

void gtk_svg_load_from_bytes(GtkSvg *self, GBytes *bytes)
{
	g_return_if_fail(GTK_IS_SVG(self));
	g_return_if_fail(bytes != NULL);
	gtk_svg_init_from_bytes(self, bytes);
	gdk_paintable_invalidate_size(GDK_PAINTABLE(self));
	gdk_paintable_invalidate_contents(GDK_PAINTABLE(self));
	g_object_notify_by_pspec(G_OBJECT(self), svg_properties[PROP_RESOURCE]);
}

void gtk_svg_load_from_resource(GtkSvg *self, const char *path)
{
	g_return_if_fail(GTK_IS_SVG(self));
	g_return_if_fail(path != NULL);
	gtk_svg_init_from_resource(self, path);
	gdk_paintable_invalidate_size(GDK_PAINTABLE(self));
	gdk_paintable_invalidate_contents(GDK_PAINTABLE(self));
	g_object_notify_by_pspec(G_OBJECT(self), svg_properties[PROP_RESOURCE]);
}

GBytes *gtk_svg_serialize(GtkSvg *self)
{
	g_return_val_if_fail(GTK_IS_SVG(self), NULL);
	if (self->doc && self->doc->source_len > 0)
		return g_bytes_new(self->doc->source, self->doc->source_len);
	if (self->source_bytes) {
		gsize len = 0;
		g_bytes_get_data(self->source_bytes, &len);
		if (len > 0)
			return g_bytes_ref(self->source_bytes);
	}
	static const char empty_svg[] =
		"<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"0\" height=\"0\"/>\n";
	return g_bytes_new_static(empty_svg, sizeof(empty_svg) - 1);
}

gboolean gtk_svg_write_to_file(GtkSvg *self, const char *filename, GError **error)
{
	g_return_val_if_fail(GTK_IS_SVG(self), FALSE);
	g_return_val_if_fail(filename != NULL, FALSE);
	g_return_val_if_fail(error == NULL || *error == NULL, FALSE);
	GBytes *bytes = gtk_svg_serialize(self);
	gsize len = 0;
	const char *data = g_bytes_get_data(bytes, &len);
	gboolean ok = g_file_set_contents(filename, data, (gssize)len, error);
	g_bytes_unref(bytes);
	return ok;
}

void gtk_svg_set_weight(GtkSvg *self, double weight)
{
	g_return_if_fail(GTK_IS_SVG(self));
	g_return_if_fail(weight >= -1.0 && weight <= 1000.0);
	if (self->weight == weight)
		return;
	self->weight = weight;
	gtk_svg_clear_cache(self);
	gdk_paintable_invalidate_contents(GDK_PAINTABLE(self));
	g_object_notify_by_pspec(G_OBJECT(self), svg_properties[PROP_WEIGHT]);
}

double gtk_svg_get_weight(GtkSvg *self)
{
	g_return_val_if_fail(GTK_IS_SVG(self), -1.0);
	return self->weight;
}

void gtk_svg_set_state(GtkSvg *self, unsigned int state)
{
	g_return_if_fail(GTK_IS_SVG(self));
	g_return_if_fail(state <= 63);
	if (self->state == state)
		return;
	unsigned int previous = self->state;
	self->prev_state = previous;
	self->state = state;
	self->state_change_us = self->current_time_us;
	gtk_svg_clear_cache(self);
	gdk_paintable_invalidate_contents(GDK_PAINTABLE(self));
	if (self->playing && self->doc && (self->features & GTK_SVG_ANIMATIONS))
		gtk_svg_maybe_request_frame(self);
	g_object_notify_by_pspec(G_OBJECT(self), svg_properties[PROP_STATE]);
}

unsigned int gtk_svg_get_state(GtkSvg *self)
{
	g_return_val_if_fail(GTK_IS_SVG(self), 0);
	return self->state;
}

const char **gtk_svg_get_state_names(GtkSvg *self, unsigned int *length)
{
	g_return_val_if_fail(GTK_IS_SVG(self), NULL);
	if (length)
		*length = self->doc ? self->doc->n_state_names : 0;
	return self->doc ? (const char **)self->doc->state_names : NULL;
}

void gtk_svg_set_frame_clock(GtkSvg *self, GdkFrameClock *clock)
{
	g_return_if_fail(GTK_IS_SVG(self));
	if (self->clock == clock)
		return;
	gboolean was_connected = self->clock_update_id != 0;
	gtk_svg_clock_disconnect(self);
	if (self->clock) {
		g_object_unref(self->clock);
		self->clock = NULL;
	}
	if (clock)
		self->clock = g_object_ref(clock);
	if (clock && self->playing) {
		gint64 now = gdk_frame_clock_get_frame_time(clock);
		if (!self->has_load_time) {
			self->load_time_us = now;
			self->current_time_us = now;
			self->has_load_time = TRUE;
		} else if (now > self->current_time_us) {
			gint64 delta = now - self->current_time_us;
			self->load_time_us += delta;
			self->state_change_us += delta;
			self->current_time_us = now;
		}
		gtk_svg_clear_cache(self);
		gdk_paintable_invalidate_contents(GDK_PAINTABLE(self));
		if (self->doc && (self->features & GTK_SVG_ANIMATIONS))
			gtk_svg_maybe_request_frame(self);
	}
	(void)was_connected;
}

void gtk_svg_play(GtkSvg *self)
{
	g_return_if_fail(GTK_IS_SVG(self));
	if (self->playing)
		return;
	self->playing = TRUE;
	if (self->clock) {
		gint64 now = gdk_frame_clock_get_frame_time(self->clock);
		if (!self->has_load_time) {
			self->load_time_us = now;
			self->current_time_us = now;
			self->has_load_time = TRUE;
		} else if (now > self->current_time_us) {
			gint64 delta = now - self->current_time_us;
			self->load_time_us += delta;
			self->state_change_us += delta;
			self->current_time_us = now;
		}
		gtk_svg_clear_cache(self);
		gdk_paintable_invalidate_contents(GDK_PAINTABLE(self));
		if (self->doc && (self->features & GTK_SVG_ANIMATIONS))
			gtk_svg_clock_connect(self);
	}
	g_object_notify_by_pspec(G_OBJECT(self), svg_properties[PROP_PLAYING]);
}

void gtk_svg_pause(GtkSvg *self)
{
	g_return_if_fail(GTK_IS_SVG(self));
	if (!self->playing)
		return;
	self->playing = FALSE;
	gtk_svg_clock_disconnect(self);
	gtk_svg_clear_cache(self);
	gdk_paintable_invalidate_contents(GDK_PAINTABLE(self));
	g_object_notify_by_pspec(G_OBJECT(self), svg_properties[PROP_PLAYING]);
}

void gtk_svg_set_overflow(GtkSvg *self, GtkOverflow overflow)
{
	g_return_if_fail(GTK_IS_SVG(self));
	g_return_if_fail(overflow == GTK_OVERFLOW_VISIBLE ||
			 overflow == GTK_OVERFLOW_HIDDEN ||
			 overflow == GTK_OVERFLOW_SCROLL);
	if (self->overflow == overflow)
		return;
	self->overflow = overflow;
	gtk_svg_clear_cache(self);
	gdk_paintable_invalidate_contents(GDK_PAINTABLE(self));
	g_object_notify_by_pspec(G_OBJECT(self), svg_properties[PROP_OVERFLOW]);
}

GtkOverflow gtk_svg_get_overflow(GtkSvg *self)
{
	g_return_val_if_fail(GTK_IS_SVG(self), GTK_OVERFLOW_HIDDEN);
	return self->overflow;
}

void gtk_svg_set_stylesheet(GtkSvg *self, GBytes *bytes)
{
	g_return_if_fail(GTK_IS_SVG(self));
	if (self->stylesheet) {
		g_bytes_unref(self->stylesheet);
		self->stylesheet = NULL;
	}
	if (bytes)
		self->stylesheet = g_bytes_ref(bytes);
	g_object_notify_by_pspec(G_OBJECT(self), svg_properties[PROP_STYLESHEET]);
}

GBytes *gtk_svg_get_stylesheet(GtkSvg *self)
{
	g_return_val_if_fail(GTK_IS_SVG(self), NULL);
	return self->stylesheet;
}

void gtk_svg_set_settings(GtkSvg *self, GtkSettings *settings)
{
	g_return_if_fail(GTK_IS_SVG(self));
	self->settings = settings;
}

void gtk_svg_set_features(GtkSvg *self, GtkSvgFeatures features)
{
	g_return_if_fail(GTK_IS_SVG(self));
	if (self->features == features)
		return;
	self->features = features;
	/* features take effect at load time; invalidate rendering so already
	 * loaded documents re-evaluate feature-gated styling next snapshot */
	gtk_svg_clear_cache(self);
	gdk_paintable_invalidate_contents(GDK_PAINTABLE(self));
	g_object_notify_by_pspec(G_OBJECT(self), svg_properties[PROP_FEATURES]);
}

GtkSvgFeatures gtk_svg_get_features(GtkSvg *self)
{
	g_return_val_if_fail(GTK_IS_SVG(self), GTK_SVG_DEFAULT_FEATURES);
	return self->features;
}

/* ------------------------------------------------------------------ */
/* Internal hooks used by GtkSvgWidget                                 */
/* ------------------------------------------------------------------ */

void dtk_svg_emit_error_internal(GtkSvg *svg, const GError *error)
{
	if (!svg || !error)
		return;
	g_signal_emit(svg, svg_signals[2], 0, error);
}

GtkSvg *dtk_svg_new_internal(void)
{
	return gtk_svg_new();
}

void dtk_svg_invalidate_interaction(GtkSvg *svg)
{
	if (!svg)
		return;
	svg->interaction_revision++;
	gtk_svg_clear_cache(svg);
	gdk_paintable_invalidate_contents(GDK_PAINTABLE(svg));
}

void dtk_svg_set_interaction(GtkSvg *svg, const SvgInteraction *in)
{
	if (!svg)
		return;
	SvgElement *hover = in ? in->hover : NULL;
	SvgElement *active = in ? in->active : NULL;
	SvgElement *focus = in ? in->focus : NULL;
	if (svg->interaction.hover == hover && svg->interaction.active == active &&
	    svg->interaction.focus == focus)
		return;
	svg->interaction.hover = hover;
	svg->interaction.active = active;
	svg->interaction.focus = focus;
	dtk_svg_invalidate_interaction(svg);
}

void dtk_svg_mark_visited(GtkSvg *svg, SvgElement *el)
{
	if (!svg || !el || !svg->interaction.visited)
		return;
	if (g_hash_table_contains(svg->interaction.visited, el))
		return;
	g_hash_table_insert(svg->interaction.visited, el, GINT_TO_POINTER(1));
	dtk_svg_invalidate_interaction(svg);
}

gboolean dtk_svg_is_playing(GtkSvg *svg)
{
	return svg && svg->playing;
}

void dtk_svg_advance_to(GtkSvg *svg, gint64 time_us)
{
	if (!svg)
		return;
	if (!svg->has_load_time) {
		svg->has_load_time = TRUE;
		svg->load_time_us = 0;
		svg->current_time_us = 0;
	}
	if (time_us < svg->current_time_us)
		return;
	svg->manual_time = TRUE;
	svg->current_time_us = time_us;
	gtk_svg_clear_cache(svg);
	gdk_paintable_invalidate_contents(GDK_PAINTABLE(svg));
}

gint64 dtk_svg_get_time(GtkSvg *svg)
{
	return svg ? svg->current_time_us : 0;
}

gint64 dtk_svg_get_load_time(GtkSvg *svg)
{
	return svg ? (svg->has_load_time ? svg->load_time_us : 0) : 0;
}

GtkSvgFeatures dtk_svg_get_features_internal(GtkSvg *svg)
{
	return svg ? svg->features : GTK_SVG_DEFAULT_FEATURES;
}

SvgDocument *dtk_svg_get_document(GtkSvg *svg)
{
	return svg ? svg->doc : NULL;
}

gboolean dtk_svg_get_size(GtkSvg *svg, double *width, double *height)
{
	if (!svg || !svg->doc || !(svg->doc->width > 0) || !(svg->doc->height > 0))
		return FALSE;
	if (width)
		*width = svg->doc->width;
	if (height)
		*height = svg->doc->height;
	return TRUE;
}

SvgElement *dtk_svg_pick_element(GtkSvg *svg, double x, double y, double width, double height,
				 double *out_x, double *out_y)
{
	if (!svg || !svg->doc || width <= 0 || height <= 0)
		return NULL;
	GdkRGBA palette[5];
	svg_default_symbolic_colors(palette);
	SvgRenderParams p = gtk_svg_make_params(svg, width, height, (int)ceil(width),
						(int)ceil(height), palette, 0, 400.0);
	return svg_document_pick(svg->doc, x, y, &p, out_x, out_y);
}
