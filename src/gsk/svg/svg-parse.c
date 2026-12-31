/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * Native SVG parser on top of DTK's GMarkup parser.
 *
 * Builds an SvgDocument tree with prebuilt GskPath geometry for basic shapes,
 * parses gpa state extensions, <style> blocks, animation elements and reports
 * recoverable parse errors through the GtkSvg error signal.
 */
#include "svg-private.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

#define SVG_MAX_DEPTH 64
#define SVG_MAX_ELEMENTS 20000
#define SVG_MAX_ERRORS 200
#define SVG_USE_MAX_DEPTH 16

typedef struct {
	SvgDocument *doc;
	GtkSvg *svg;
	GPtrArray *stack; /* SvgElement* borrowed */
	GString *css_text;
	guint n_elements;
	guint n_errors;
	GMarkupParseContext *context;
} ParseCtx;

/* ------------------------------------------------------------------ */
/* Element lifetime and helpers                                        */
/* ------------------------------------------------------------------ */

const char *svg_element_get_attr(const SvgElement *el, const char *name)
{
	if (!el || !el->attrs || !name)
		return NULL;
	const char *v = g_hash_table_lookup(el->attrs, name);
	if (!v && !strcmp(name, "href"))
		v = g_hash_table_lookup(el->attrs, "xlink:href");
	return v;
}

gboolean svg_element_has_attr(const SvgElement *el, const char *name)
{
	return svg_element_get_attr(el, name) != NULL;
}

SvgElement *svg_document_lookup_id(SvgDocument *doc, const char *id)
{
	if (!doc || !id || !doc->ids)
		return NULL;
	return g_hash_table_lookup(doc->ids, id);
}

gboolean svg_element_is_shape(const SvgElement *el)
{
	if (!el)
		return FALSE;
	switch (el->kind) {
	case SVG_EL_RECT:
	case SVG_EL_CIRCLE:
	case SVG_EL_ELLIPSE:
	case SVG_EL_LINE:
	case SVG_EL_POLYLINE:
	case SVG_EL_POLYGON:
	case SVG_EL_PATH:
	case SVG_EL_TEXT:
	case SVG_EL_TSPAN:
	case SVG_EL_IMAGE:
	case SVG_EL_USE:
		return TRUE;
	default:
		return FALSE;
	}
}

gboolean svg_element_is_container(const SvgElement *el)
{
	if (!el)
		return FALSE;
	switch (el->kind) {
	case SVG_EL_ROOT:
	case SVG_EL_G:
	case SVG_EL_A:
	case SVG_EL_SWITCH:
		return TRUE;
	default:
		return FALSE;
	}
}

gboolean svg_element_ancestor_of(const SvgElement *ancestor, const SvgElement *el)
{
	if (!ancestor || !el)
		return FALSE;
	for (const SvgElement *e = el; e; e = e->parent) {
		if (e == ancestor)
			return TRUE;
	}
	return FALSE;
}

static SvgElementKind element_kind_from_tag(const char *tag, gboolean *foreign)
{
	*foreign = FALSE;
	if (!strncmp(tag, "svg:", 4))
		tag += 4;
	else if (strchr(tag, ':')) {
		*foreign = TRUE;
		return SVG_EL_UNKNOWN;
	}
	static const struct {
		const char *name;
		SvgElementKind kind;
	} map[] = {
		{ "svg", SVG_EL_ROOT },
		{ "g", SVG_EL_G },
		{ "defs", SVG_EL_DEFS },
		{ "symbol", SVG_EL_SYMBOL },
		{ "use", SVG_EL_USE },
		{ "switch", SVG_EL_SWITCH },
		{ "rect", SVG_EL_RECT },
		{ "circle", SVG_EL_CIRCLE },
		{ "ellipse", SVG_EL_ELLIPSE },
		{ "line", SVG_EL_LINE },
		{ "polyline", SVG_EL_POLYLINE },
		{ "polygon", SVG_EL_POLYGON },
		{ "path", SVG_EL_PATH },
		{ "text", SVG_EL_TEXT },
		{ "tspan", SVG_EL_TSPAN },
		{ "image", SVG_EL_IMAGE },
		{ "a", SVG_EL_A },
		{ "linearGradient", SVG_EL_LINEAR_GRADIENT },
		{ "radialGradient", SVG_EL_RADIAL_GRADIENT },
		{ "stop", SVG_EL_STOP },
		{ "pattern", SVG_EL_PATTERN },
		{ "clipPath", SVG_EL_CLIP_PATH },
		{ "mask", SVG_EL_MASK },
		{ "title", SVG_EL_TITLE },
		{ "desc", SVG_EL_DESC },
		{ "style", SVG_EL_STYLE },
		{ "metadata", SVG_EL_METADATA },
		{ "animate", SVG_EL_ANIMATE },
		{ "animateTransform", SVG_EL_ANIMATE_TRANSFORM },
		{ "animateMotion", SVG_EL_ANIMATE_MOTION },
		{ "animateColor", SVG_EL_ANIMATE_COLOR },
		{ "set", SVG_EL_SET },
	};
	for (gsize i = 0; i < G_N_ELEMENTS(map); i++) {
		if (!strcmp(tag, map[i].name))
			return map[i].kind;
	}
	return SVG_EL_UNKNOWN;
}

static SvgElement *element_new(SvgDocument *doc, SvgElement *parent, const char *tag,
			       SvgElementKind kind)
{
	SvgElement *el = g_new0(SvgElement, 1);
	el->doc = doc;
	el->parent = parent;
	el->kind = kind;
	el->tag = g_strdup(tag);
	el->attrs = g_hash_table_new_full(g_str_hash, g_str_equal, g_free, g_free);
	el->children = g_ptr_array_new();
	if (parent)
		g_ptr_array_add(parent->children, el);
	return el;
}

static void element_free(SvgElement *el)
{
	if (!el)
		return;
	for (guint i = 0; i < el->children->len; i++)
		element_free(g_ptr_array_index(el->children, i));
	g_ptr_array_free(el->children, TRUE);
	if (el->attrs)
		g_hash_table_destroy(el->attrs);
	if (el->custom_props)
		g_hash_table_destroy(el->custom_props);
	g_free(el->tag);
	g_free(el->id);
	g_strfreev(el->classes);
	g_free(el->text);
	g_free(el->title);
	if (el->path)
		gsk_path_unref(el->path);
	g_free(el);
}

/* ------------------------------------------------------------------ */
/* Error reporting                                                     */
/* ------------------------------------------------------------------ */

static void parser_location_tag(ParseCtx *ctx, GtkSvgLocation *start, GtkSvgLocation *end)
{
	memset(start, 0, sizeof(*start));
	memset(end, 0, sizeof(*end));
	if (ctx->context) {
		gsize lines = 0, chars = 0, offset = 0;
		g_markup_parse_context_get_tag_start(ctx->context, &lines, &chars, &offset);
		start->lines = lines;
		start->line_chars = chars;
		start->bytes = offset;
		*end = *start;
	}
}

static void parser_error_at(ParseCtx *ctx, const char *element, const char *attribute,
			    int attr_index, GtkSvgError code, const char *format, ...)
		G_GNUC_PRINTF(6, 7);

static void parser_error_at(ParseCtx *ctx, const char *element, const char *attribute,
			    int attr_index, GtkSvgError code, const char *format, ...)
{
	if (!ctx || !ctx->svg)
		return;
	if (ctx->n_errors >= SVG_MAX_ERRORS) {
		ctx->doc->had_error = TRUE;
		return;
	}
	ctx->n_errors++;
	ctx->doc->had_error = TRUE;
	GtkSvgLocation start, end;
	parser_location_tag(ctx, &start, &end);
	if (ctx->context && attr_index >= 0 && attribute) {
		size_t sl = 0, sc = 0, so = 0, el_ = 0, ec = 0, eo = 0;
		g_markup_parse_context_get_attribute_position(ctx->context, (unsigned int)attr_index,
							      &sl, &sc, &so, &el_, &ec, &eo);
		start = (GtkSvgLocation){ so, sl, sc };
		end = (GtkSvgLocation){ eo, el_, ec };
	}
	va_list args;
	va_start(args, format);
	GError *err = g_error_new_valist(GTK_SVG_ERROR, code, format, args);
	va_end(args);
	dtk_svg_record_error_meta(err, element, attribute, "svg", &start, &end);
	dtk_svg_emit_error_internal(ctx->svg, err);
	g_error_free(err);
}

static int find_attr_index(const char **names, int n_names, const char *name)
{
	for (int i = 0; i < n_names && names[i]; i++) {
		if (!strcmp(names[i], name))
			return i;
	}
	return -1;
}

/* ------------------------------------------------------------------ */
/* Shape path construction                                             */
/* ------------------------------------------------------------------ */

static double viewport_w(SvgDocument *doc)
{
	double w = doc->has_viewbox ? doc->viewbox_w : doc->width;
	return w > 0 ? w : 100.0;
}

static double viewport_h(SvgDocument *doc)
{
	double h = doc->has_viewbox ? doc->viewbox_h : doc->height;
	return h > 0 ? h : 100.0;
}

static double viewport_diag(SvgDocument *doc)
{
	double w = viewport_w(doc), h = viewport_h(doc);
	return sqrt((w * w + h * h) / 2.0);
}

static double attr_length(SvgDocument *doc, const SvgElement *el, const char *name,
			  double reference, double fallback, gboolean *present)
{
	(void)doc;
	const char *v = svg_element_get_attr(el, name);
	if (present)
		*present = v != NULL;
	if (!v)
		return fallback;
	double out;
	if (!svg_parse_length(v, reference, 16.0, &out))
		return fallback;
	return out;
}

static GskPath *build_rounded_rect_path(double x, double y, double w, double h,
					double rx, double ry)
{
	if (!(w > 0.0) || !(h > 0.0))
		return NULL;
	if (rx < 0.0) rx = 0.0;
	if (ry < 0.0) ry = 0.0;
	if (rx > w / 2.0) rx = w / 2.0;
	if (ry > h / 2.0) ry = h / 2.0;
	GskPathBuilder *b = gsk_path_builder_new();
	if (rx <= 0.0 || ry <= 0.0) {
		gsk_path_builder_move_to(b, (float)x, (float)y);
		gsk_path_builder_line_to(b, (float)(x + w), (float)y);
		gsk_path_builder_line_to(b, (float)(x + w), (float)(y + h));
		gsk_path_builder_line_to(b, (float)x, (float)(y + h));
		gsk_path_builder_close(b);
	} else {
		const double k = 0.5522847498307936;
		double kx = rx * k, ky = ry * k;
		gsk_path_builder_move_to(b, (float)(x + rx), (float)y);
		gsk_path_builder_line_to(b, (float)(x + w - rx), (float)y);
		gsk_path_builder_cubic_to(b, (float)(x + w - rx + kx), (float)y,
					  (float)(x + w), (float)(y + ry - ky),
					  (float)(x + w), (float)(y + ry));
		gsk_path_builder_line_to(b, (float)(x + w), (float)(y + h - ry));
		gsk_path_builder_cubic_to(b, (float)(x + w), (float)(y + h - ry + ky),
					  (float)(x + w - rx + kx), (float)(y + h),
					  (float)(x + w - rx), (float)(y + h));
		gsk_path_builder_line_to(b, (float)(x + rx), (float)(y + h));
		gsk_path_builder_cubic_to(b, (float)(x + rx - kx), (float)(y + h),
					  (float)x, (float)(y + h - ry + ky),
					  (float)x, (float)(y + h - ry));
		gsk_path_builder_line_to(b, (float)x, (float)(y + ry));
		gsk_path_builder_cubic_to(b, (float)x, (float)(y + ry - ky),
					  (float)(x + rx - kx), (float)y,
					  (float)(x + rx), (float)y);
		gsk_path_builder_close(b);
	}
	return gsk_path_builder_free_to_path(b);
}

static GskPath *build_ellipse_path(double cx, double cy, double rx, double ry)
{
	if (!(rx > 0.0) || !(ry > 0.0))
		return NULL;
	const double k = 0.5522847498307936;
	double kx = rx * k, ky = ry * k;
	GskPathBuilder *b = gsk_path_builder_new();
	gsk_path_builder_move_to(b, (float)(cx + rx), (float)cy);
	gsk_path_builder_cubic_to(b, (float)(cx + rx), (float)(cy + ky),
				  (float)(cx + kx), (float)(cy + ry),
				  (float)cx, (float)(cy + ry));
	gsk_path_builder_cubic_to(b, (float)(cx - kx), (float)(cy + ry),
				  (float)(cx - rx), (float)(cy + ky),
				  (float)(cx - rx), (float)cy);
	gsk_path_builder_cubic_to(b, (float)(cx - rx), (float)(cy - ky),
				  (float)(cx - kx), (float)(cy - ry),
				  (float)cx, (float)(cy - ry));
	gsk_path_builder_cubic_to(b, (float)(cx + kx), (float)(cy - ry),
				  (float)(cx + rx), (float)(cy - ky),
				  (float)(cx + rx), (float)cy);
	gsk_path_builder_close(b);
	return gsk_path_builder_free_to_path(b);
}

static void build_shape_path(ParseCtx *ctx, SvgElement *el, int attr_count,
			     const char **attr_names)
{
	SvgDocument *doc = ctx->doc;
	double vw = viewport_w(doc), vh = viewport_h(doc), diag = viewport_diag(doc);
	GskPath *path = NULL;
	int err_idx;
	switch (el->kind) {
	case SVG_EL_RECT: {
		double x = attr_length(doc, el, "x", vw, 0.0, NULL);
		double y = attr_length(doc, el, "y", vh, 0.0, NULL);
		double w = attr_length(doc, el, "width", vw, 0.0, NULL);
		double h = attr_length(doc, el, "height", vh, 0.0, NULL);
		gboolean has_rx = FALSE, has_ry = FALSE;
		double rx = attr_length(doc, el, "rx", vw, 0.0, &has_rx);
		double ry = attr_length(doc, el, "ry", vh, 0.0, &has_ry);
		if (has_rx && !has_ry)
			ry = rx;
		else if (has_ry && !has_rx)
			rx = ry;
		if (w > 0.0 && h > 0.0)
			path = build_rounded_rect_path(x, y, w, h, rx, ry);
		else if (w < 0.0 || h < 0.0) {
			err_idx = find_attr_index(attr_names, attr_count, "width");
			parser_error_at(ctx, el->tag, "width", err_idx,
					GTK_SVG_ERROR_INVALID_ATTRIBUTE,
					"Rectangle width/height must not be negative");
		}
		break;
	}
	case SVG_EL_CIRCLE: {
		double cx = attr_length(doc, el, "cx", vw, 0.0, NULL);
		double cy = attr_length(doc, el, "cy", vh, 0.0, NULL);
		double r = attr_length(doc, el, "r", diag, 0.0, NULL);
		if (r < 0.0) {
			err_idx = find_attr_index(attr_names, attr_count, "r");
			parser_error_at(ctx, el->tag, "r", err_idx,
					GTK_SVG_ERROR_INVALID_ATTRIBUTE,
					"Circle radius must not be negative");
		} else if (r > 0.0) {
			path = build_ellipse_path(cx, cy, r, r);
		}
		break;
	}
	case SVG_EL_ELLIPSE: {
		double cx = attr_length(doc, el, "cx", vw, 0.0, NULL);
		double cy = attr_length(doc, el, "cy", vh, 0.0, NULL);
		double rx = attr_length(doc, el, "rx", vw, 0.0, NULL);
		double ry = attr_length(doc, el, "ry", vh, 0.0, NULL);
		if (rx < 0.0 || ry < 0.0) {
			err_idx = find_attr_index(attr_names, attr_count, "rx");
			parser_error_at(ctx, el->tag, "rx", err_idx,
					GTK_SVG_ERROR_INVALID_ATTRIBUTE,
					"Ellipse radii must not be negative");
		} else if (rx > 0.0 && ry > 0.0) {
			path = build_ellipse_path(cx, cy, rx, ry);
		}
		break;
	}
	case SVG_EL_LINE: {
		double x1 = attr_length(doc, el, "x1", vw, 0.0, NULL);
		double y1 = attr_length(doc, el, "y1", vh, 0.0, NULL);
		double x2 = attr_length(doc, el, "x2", vw, 0.0, NULL);
		double y2 = attr_length(doc, el, "y2", vh, 0.0, NULL);
		GskPathBuilder *b = gsk_path_builder_new();
		gsk_path_builder_move_to(b, (float)x1, (float)y1);
		gsk_path_builder_line_to(b, (float)x2, (float)y2);
		path = gsk_path_builder_free_to_path(b);
		break;
	}
	case SVG_EL_POLYLINE:
	case SVG_EL_POLYGON: {
		const char *points = svg_element_get_attr(el, "points");
		if (!points) {
			err_idx = find_attr_index(attr_names, attr_count, "points");
			if (err_idx >= 0)
				parser_error_at(ctx, el->tag, "points", err_idx,
						GTK_SVG_ERROR_MISSING_ATTRIBUTE,
						"Missing points attribute");
			break;
		}
		/* Parse dynamically: count values then allocate. */
		guint n = 0;
		svg_parse_number_list(points, NULL, 0, &n);
		if (n < 2)
			break;
		double *vals = g_new(double, n);
		guint got = 0;
		if (!svg_parse_number_list(points, vals, n, &got)) {
			g_free(vals);
			err_idx = find_attr_index(attr_names, attr_count, "points");
			parser_error_at(ctx, el->tag, "points", err_idx,
					GTK_SVG_ERROR_INVALID_ATTRIBUTE,
					"Invalid points attribute");
			break;
		}
		GskPathBuilder *b = gsk_path_builder_new();
		gsk_path_builder_move_to(b, (float)vals[0], (float)vals[1]);
		for (guint i = 2; i + 1 < got; i += 2)
			gsk_path_builder_line_to(b, (float)vals[i], (float)vals[i + 1]);
		if (el->kind == SVG_EL_POLYGON)
			gsk_path_builder_close(b);
		path = gsk_path_builder_free_to_path(b);
		g_free(vals);
		break;
	}
	case SVG_EL_PATH: {
		const char *d = svg_element_get_attr(el, "d");
		if (!d) {
			err_idx = find_attr_index(attr_names, attr_count, "d");
			if (err_idx >= 0)
				parser_error_at(ctx, el->tag, "d", err_idx,
						GTK_SVG_ERROR_MISSING_ATTRIBUTE,
						"Missing path data");
			break;
		}
		path = gsk_path_parse(d);
		if (!path) {
			err_idx = find_attr_index(attr_names, attr_count, "d");
			parser_error_at(ctx, el->tag, "d", err_idx,
					GTK_SVG_ERROR_INVALID_ATTRIBUTE,
					"Invalid path data");
		}
		break;
	}
	default:
		break;
	}
	el->path = path;
}

/* ------------------------------------------------------------------ */
/* Animations                                                          */
/* ------------------------------------------------------------------ */

static void animation_free(SvgAnimation *a)
{
	if (!a)
		return;
	g_free(a->target_id);
	g_free(a->attr_name);
	g_free(a->transform_type);
	g_free(a->from);
	g_free(a->to);
	g_free(a->by);
	if (a->values) {
		for (guint i = 0; i < a->n_values; i++)
			g_free(a->values[i]);
		g_free(a->values);
	}
	g_free(a->key_times);
	g_free(a->key_splines);
	g_free(a->begin);
	g_free(a->end);
	g_free(a->motion_path_data);
	g_free(a);
}

static const char *find_attr(const char **names, const char **values, int n, const char *name)
{
	for (int i = 0; i < n && names[i]; i++) {
		if (!strcmp(names[i], name))
			return values[i];
	}
	return NULL;
}

static char *parse_begin_condition(ParseCtx *ctx, SvgAnimation *a, const char *begin,
				   const char *element, int attr_index)
{
	if (!begin)
		return NULL;
	while (*begin && g_ascii_isspace(*begin))
		begin++;
	if (!strncmp(begin, "StateChange(", 12)) {
		const char *close = strchr(begin + 12, ')');
		if (!close)
			return NULL;
		char *inside = g_strndup(begin + 12, (gsize)(close - (begin + 12)));
		char *comma = strchr(inside, ',');
		char *first = inside;
		char *second = NULL;
		if (comma) {
			*comma = '\0';
			second = comma + 1;
		}
		guint64 enter = 0, leave = 0;
		gboolean ok = svg_parse_states(ctx->doc, first, &enter);
		if (ok && second) {
			ok = svg_parse_states(ctx->doc, second, &leave);
		} else if (ok && !second) {
			leave = ~enter;
		}
		if (!ok) {
			parser_error_at(ctx, element, "begin", attr_index,
					GTK_SVG_ERROR_INVALID_ATTRIBUTE,
					"Invalid StateChange condition");
			g_free(inside);
			return NULL;
		}
		a->begin_statechange = TRUE;
		a->sc_enter_states = enter;
		a->sc_leave_states = leave;
		const char *rest = close + 1;
		while (*rest && g_ascii_isspace(*rest))
			rest++;
		if (*rest) {
			double off = 0;
			char *endp = NULL;
			char *tok = g_strdup(rest);
			g_strstrip(tok);
			if (svg_parse_time_us(tok, &off, NULL))
				a->sc_offset_us = off;
			g_free(tok);
			(void)endp;
		}
		g_free(inside);
		return NULL;
	}
	/* Simple offset begin; multiple begin values separated by ';' are
	 * simplified to the earliest parseable offset. */
	const char *semi = strchr(begin, ';');
	char *tok = semi ? g_strndup(begin, (gsize)(semi - begin)) : g_strdup(begin);
	g_strstrip(tok);
	gboolean indef = FALSE;
	double offset = 0;
	if (!strcmp(tok, "indefinite")) {
		a->begin_indefinite = TRUE;
	} else if (svg_parse_time_us(tok, &offset, &indef)) {
		if (indef)
			a->begin_indefinite = TRUE;
		else
			a->begin_offset_us = offset;
	} else {
		parser_error_at(ctx, element, "begin", attr_index,
				GTK_SVG_ERROR_NOT_IMPLEMENTED,
				"Unsupported begin condition '%s'", tok);
		a->begin_indefinite = TRUE;
	}
	g_free(tok);
	return NULL;
}

static SvgAnimation *parse_animation(ParseCtx *ctx, const char *element, SvgElementKind kind,
				     const char **names, const char **values, int n)
{
	SvgAnimation *a = g_new0(SvgAnimation, 1);
	a->kind = kind == SVG_EL_ANIMATE_TRANSFORM ? SVG_ANIM_ANIMATE_TRANSFORM :
		  kind == SVG_EL_ANIMATE_MOTION ? SVG_ANIM_ANIMATE_MOTION :
		  kind == SVG_EL_SET ? SVG_ANIM_SET : SVG_ANIM_ANIMATE;
	a->dur_us = -1.0;
	a->repeat_count = 1.0;
	a->calc_mode = SVG_CALC_LINEAR;
	a->target = ctx->stack->len >= 2 ? g_ptr_array_index(ctx->stack, ctx->stack->len - 2) : NULL;
	const char *attr_name = find_attr(names, values, n, "attributeName");
	if (attr_name)
		a->attr_name = g_strdup(attr_name);
	const char *type = find_attr(names, values, n, "type");
	if (type)
		a->transform_type = g_strdup(type);
	else if (kind == SVG_EL_ANIMATE_TRANSFORM)
		a->transform_type = g_strdup("translate");
	const char *href = find_attr(names, values, n, "href");
	if (!href)
		href = find_attr(names, values, n, "xlink:href");
	if (href && *href) {
		if (*href == '#')
			href++;
		a->target_id = g_strdup(href);
	}
	const char *from = find_attr(names, values, n, "from");
	const char *to = find_attr(names, values, n, "to");
	const char *by = find_attr(names, values, n, "by");
	a->from = from ? g_strdup(from) : NULL;
	a->to = to ? g_strdup(to) : NULL;
	a->by = by ? g_strdup(by) : NULL;
	const char *vals = find_attr(names, values, n, "values");
	if (vals) {
		char **parts = g_strsplit(vals, ";", -1);
		guint count = 0;
		for (guint i = 0; parts && parts[i]; i++) {
			char *t = g_strdup(parts[i]);
			g_strstrip(t);
			if (!*t) {
				g_free(t);
				continue;
			}
			count++;
			g_free(t);
		}
		if (count > 0) {
			a->values = g_new0(char *, count);
			guint idx = 0;
			for (guint i = 0; parts && parts[i]; i++) {
				char *t = g_strdup(parts[i]);
				g_strstrip(t);
				if (!*t) {
					g_free(t);
					continue;
				}
				a->values[idx++] = t;
			}
			a->n_values = idx;
		}
		g_strfreev(parts);
	}
	const char *dur = find_attr(names, values, n, "dur");
	gboolean indefinite = FALSE;
	if (dur) {
		double us = 0;
		if (svg_parse_time_us(dur, &us, &indefinite) && !indefinite && us >= 0)
			a->dur_us = us;
		else if (!indefinite)
			parser_error_at(ctx, element, "dur", find_attr_index(names, n, "dur"),
					GTK_SVG_ERROR_INVALID_ATTRIBUTE, "Invalid dur");
	}
	const char *repeat = find_attr(names, values, n, "repeatCount");
	if (repeat) {
		if (!g_ascii_strcasecmp(repeat, "indefinite")) {
			a->repeat_indefinite = TRUE;
			a->repeat_count = -1.0;
		} else {
			double rc = 1.0;
			const char *end = NULL;
			if (svg_parse_number(repeat, &rc, &end) && end && *end == '\0' && rc >= 0) {
				if (fabs(rc - (double)(long long)rc) < 1e-9) {
					a->repeat_count = rc;
					if (rc == 0) {
						/* zero repeats: never active */
						a->repeat_count = 0;
					}
				} else if (rc > 0) {
					a->repeat_count = rc;
				}
			} else {
				parser_error_at(ctx, element, "repeatCount",
						find_attr_index(names, n, "repeatCount"),
						GTK_SVG_ERROR_INVALID_ATTRIBUTE,
						"Invalid repeatCount");
			}
		}
	}
	const char *fill = find_attr(names, values, n, "fill");
	a->freeze = fill && !strcmp(fill, "freeze");
	const char *additive = find_attr(names, values, n, "additive");
	a->additive = additive && !strcmp(additive, "sum");
	const char *accumulate = find_attr(names, values, n, "accumulate");
	a->accumulate = accumulate && !strcmp(accumulate, "sum");
	const char *calc = find_attr(names, values, n, "calcMode");
	if (calc) {
		if (!strcmp(calc, "discrete"))
			a->calc_mode = SVG_CALC_DISCRETE;
		else if (!strcmp(calc, "spline"))
			a->calc_mode = SVG_CALC_SPLINE;
		else if (!strcmp(calc, "paced"))
			a->calc_mode = SVG_CALC_PACED;
		else
			a->calc_mode = SVG_CALC_LINEAR;
	}
	const char *key_times = find_attr(names, values, n, "keyTimes");
	if (key_times) {
		guint count = 0;
		svg_parse_number_list(key_times, NULL, 0, &count);
		if (count > 0) {
			a->key_times = g_new(double, count);
			guint got = 0;
			if (svg_parse_number_list(key_times, a->key_times, count, &got))
				a->n_key_times = got;
			else {
				g_free(a->key_times);
				a->key_times = NULL;
				a->n_key_times = 0;
			}
		}
	}
	const char *splines = find_attr(names, values, n, "keySplines");
	if (splines)
		a->key_splines = g_strdup(splines);
	const char *begin = find_attr(names, values, n, "begin");
	if (begin) {
		a->begin = g_strdup(begin);
		parse_begin_condition(ctx, a, begin, element, find_attr_index(names, n, "begin"));
	}
	const char *end = find_attr(names, values, n, "end");
	if (end)
		a->end = g_strdup(end);
	const char *path = find_attr(names, values, n, "path");
	if (path)
		a->motion_path_data = g_strdup(path);
	const char *rotate = find_attr(names, values, n, "rotate");
	if (rotate) {
		if (!strcmp(rotate, "auto"))
			a->motion_rotate_auto = TRUE;
		else if (!strcmp(rotate, "auto-reverse"))
			a->motion_rotate_auto_reverse = TRUE;
	}
	if (kind == SVG_EL_ANIMATE_MOTION && !a->motion_path_data) {
		/* path may be supplied by a child <mpath>; unsupported */
		parser_error_at(ctx, element, "path", find_attr_index(names, n, "path"),
				GTK_SVG_ERROR_NOT_IMPLEMENTED,
				"animateMotion without path attribute is not supported");
	}
	if (kind != SVG_EL_ANIMATE_MOTION && !a->attr_name) {
		parser_error_at(ctx, element, "attributeName", -1,
				GTK_SVG_ERROR_MISSING_ATTRIBUTE,
				"Animation is missing attributeName");
	}
	if (a->dur_us < 0)
		a->dur_us = 0; /* zero-duration animations do nothing */
	if (a->dur_us > 0 || a->begin_indefinite) {
		ctx->doc->has_animations = TRUE;
		if (a->repeat_indefinite || (a->kind != SVG_ANIM_SET && a->dur_us <= 0))
			ctx->doc->max_animation_us = -1;
	}
	if (a->dur_us > 0) {
		double total;
		if (a->repeat_indefinite)
			total = -1;
		else
			total = (a->begin_statechange ? 0 : a->begin_offset_us) +
				a->dur_us * (a->repeat_count > 0 ? a->repeat_count : 1.0);
		if (a->begin_statechange) {
			if (a->repeat_indefinite)
				ctx->doc->max_animation_us = -1;
			else if (ctx->doc->max_animation_us >= 0) {
				double d = a->dur_us * (a->repeat_count > 0 ? a->repeat_count : 1.0);
				if (d > ctx->doc->max_animation_us)
					ctx->doc->max_animation_us = d;
			}
		} else if (total >= 0) {
			if (ctx->doc->max_animation_us >= 0 && total > ctx->doc->max_animation_us)
				ctx->doc->max_animation_us = total;
		}
	}
	return a;
}

/* ------------------------------------------------------------------ */
/* Element start/end callbacks                                         */
/* ------------------------------------------------------------------ */

static void parse_element_attrs(ParseCtx *ctx, GMarkupParseContext *context, SvgElement *el,
				const char **names, const char **values, int n)
{
	(void)context;
	SvgDocument *doc = ctx->doc;
	/* Store all attributes first. */
	for (int i = 0; i < n && names[i]; i++) {
		g_hash_table_replace(el->attrs, g_strdup(names[i]), g_strdup(values[i]));
	}
	const char *id_attr = g_hash_table_lookup(el->attrs, "id");
	if (id_attr && *id_attr) {
		g_free(el->id);
		el->id = g_strdup(id_attr);
	}
	const char *class_attr = g_hash_table_lookup(el->attrs, "class");
	if (class_attr && *class_attr) {
		GPtrArray *classes = g_ptr_array_new_with_free_func(g_free);
		const char *p = class_attr;
		while (*p) {
			while (*p && g_ascii_isspace(*p))
				p++;
			const char *s = p;
			while (*p && !g_ascii_isspace(*p))
				p++;
			if (p > s)
				g_ptr_array_add(classes, g_strndup(s, (gsize)(p - s)));
		}
		g_strfreev(el->classes);
		el->classes = g_new0(char *, classes->len + 1);
		for (guint ci = 0; ci < classes->len; ci++)
			el->classes[ci] = g_strdup(g_ptr_array_index(classes, ci));
		el->n_classes = classes->len;
		g_ptr_array_free(classes, TRUE);
	}
	/* Root-level gpa metadata must be parsed before state lists. */
	for (int i = 0; i < n && names[i]; i++) {
		const char *name = names[i];
		const char *value = values[i];
		if (!strcmp(name, "gpa:state-names")) {
			if (!(doc->features & GTK_SVG_EXTENSIONS)) {
				parser_error_at(ctx, el->tag, name, i, GTK_SVG_ERROR_FEATURE_DISABLED,
						"gpa extensions are disabled");
			} else if (!svg_parse_state_names(doc, value)) {
				parser_error_at(ctx, el->tag, name, i, GTK_SVG_ERROR_INVALID_ATTRIBUTE,
						"Invalid state names");
			}
		} else if (!strcmp(name, "gpa:version")) {
			char *tmp = g_strdup(value);
			g_strstrip(tmp);
			char *end = NULL;
			long v = strtol(tmp, &end, 10);
			if (end && *end == '\0' && end != tmp && v == 1) {
				doc->has_gpa_version = TRUE;
				doc->gpa_version = 1;
			} else {
				parser_error_at(ctx, el->tag, name, i, GTK_SVG_ERROR_INVALID_ATTRIBUTE,
						"Invalid or unsupported gpa version");
			}
			g_free(tmp);
		} else if (!strcmp(name, "gpa:rendering")) {
			if (!g_ascii_strcasecmp(value, "symbolic"))
				doc->symbolic_rendering = TRUE;
			else if (g_ascii_strcasecmp(value, "svg"))
				parser_error_at(ctx, el->tag, name, i, GTK_SVG_ERROR_INVALID_ATTRIBUTE,
						"Invalid rendering mode");
		}
	}
	/* gpa:state on root */
	const char *state_attr = svg_element_get_attr(el, "gpa:state");
	if (state_attr && el->kind == SVG_EL_ROOT) {
		int idx = find_attr_index(names, n, "gpa:state");
		if (!(doc->features & GTK_SVG_EXTENSIONS)) {
			parser_error_at(ctx, el->tag, "gpa:state", idx,
					GTK_SVG_ERROR_FEATURE_DISABLED,
					"gpa extensions are disabled");
		} else {
			double v;
			const char *end = NULL;
			int named = svg_find_state_name(doc, state_attr);
			if (svg_parse_number(state_attr, &v, &end) && end && *end == '\0' &&
			    v >= 0 && v <= 63 && floor(v) == v)
				doc->initial_state = (unsigned int)v;
			else if (named >= 0)
				doc->initial_state = (unsigned int)named;
			else
				parser_error_at(ctx, el->tag, "gpa:state", idx,
						GTK_SVG_ERROR_INVALID_ATTRIBUTE,
						"Invalid gpa state");
		}
	}
	const char *states_attr = svg_element_get_attr(el, "gpa:states");
	if (states_attr) {
		int idx = find_attr_index(names, n, "gpa:states");
		if (!(doc->features & GTK_SVG_EXTENSIONS)) {
			parser_error_at(ctx, el->tag, "gpa:states", idx,
					GTK_SVG_ERROR_FEATURE_DISABLED,
					"gpa extensions are disabled");
		} else {
			guint64 mask = 0;
			if (svg_parse_states(doc, states_attr, &mask)) {
				el->has_gpa_states = TRUE;
				el->gpa_states = mask;
			} else {
				parser_error_at(ctx, el->tag, "gpa:states", idx,
						GTK_SVG_ERROR_INVALID_ATTRIBUTE,
						"Invalid gpa states");
			}
		}
	}
	/* Validate gpa transition/animation attributes lightly. */
	const char *tt = svg_element_get_attr(el, "gpa:transition-type");
	if (tt) {
		if (strcmp(tt, "none") && strcmp(tt, "fade") && strcmp(tt, "animate") &&
		    strcmp(tt, "morph"))
			parser_error_at(ctx, el->tag, "gpa:transition-type",
					find_attr_index(names, n, "gpa:transition-type"),
					GTK_SVG_ERROR_INVALID_ATTRIBUTE,
					"Invalid transition type");
	}
	static const char *const time_attrs[] = {
		"gpa:transition-duration", "gpa:transition-delay",
		"gpa:animation-duration",
	};
	for (gsize k = 0; k < G_N_ELEMENTS(time_attrs); k++) {
		const char *v = svg_element_get_attr(el, time_attrs[k]);
		if (v) {
			double us;
			if (!svg_parse_time_us(v, &us, NULL) || us < 0)
				parser_error_at(ctx, el->tag, time_attrs[k],
						find_attr_index(names, n, time_attrs[k]),
						GTK_SVG_ERROR_INVALID_ATTRIBUTE,
						"Invalid duration");
		}
	}
	if (!strcmp(el->tag, "a")) {
		el->focusable = TRUE;
	}
	const char *tabindex = svg_element_get_attr(el, "tabindex");
	if (tabindex) {
		const char *end = NULL;
		double v;
		if (svg_parse_number(tabindex, &v, &end) && end && *end == '\0') {
			el->tabindex_set = TRUE;
			el->tabindex = (int)v;
			el->focusable = TRUE;
		} else if (!g_ascii_strcasecmp(tabindex, "focusable")) {
			el->focusable = TRUE;
		}
	}
	const char *autofocus = svg_element_get_attr(el, "autofocus");
	if (autofocus && (!g_ascii_strcasecmp(autofocus, "true") || !strcmp(autofocus, "1")))
		el->autofocus = TRUE;
	const char *focusable = svg_element_get_attr(el, "focusable");
	if (focusable) {
		if (!g_ascii_strcasecmp(focusable, "true") || !strcmp(focusable, "1"))
			el->focusable = TRUE;
		else if (!g_ascii_strcasecmp(focusable, "false") || !strcmp(focusable, "0"))
			el->focusable = FALSE;
	}
}

static void start_element_cb(GMarkupParseContext *context, const gchar *element_name,
			     const gchar **attribute_names, const gchar **attribute_values,
			     gpointer user_data, GError **error)
{
	ParseCtx *ctx = user_data;
	(void)error;
	SvgDocument *doc = ctx->doc;
	if (ctx->stack->len >= SVG_MAX_DEPTH) {
		parser_error_at(ctx, element_name, NULL, -1, GTK_SVG_ERROR_LIMITS_EXCEEDED,
				"SVG nesting depth exceeds %d", SVG_MAX_DEPTH);
		return;
	}
	if (ctx->n_elements >= SVG_MAX_ELEMENTS) {
		parser_error_at(ctx, element_name, NULL, -1, GTK_SVG_ERROR_LIMITS_EXCEEDED,
				"Too many SVG elements");
		return;
	}
	ctx->context = context;
	int attr_count = 0;
	while (attribute_names && attribute_names[attr_count])
		attr_count++;
	gboolean foreign = FALSE;
	SvgElementKind kind = element_kind_from_tag(element_name, &foreign);
	SvgElement *parent = ctx->stack->len ? g_ptr_array_index(ctx->stack, ctx->stack->len - 1) : NULL;
	if (!parent && kind != SVG_EL_ROOT) {
		parser_error_at(ctx, element_name, NULL, -1, GTK_SVG_ERROR_INVALID_ELEMENT,
				"Root element must be <svg>");
		return;
	}
	if (kind == SVG_EL_ROOT && parent) {
		/* nested <svg> viewport: parsed as group-like element with
		 * viewport attributes handled by the renderer */
		kind = SVG_EL_ROOT;
	}
	if (kind == SVG_EL_UNKNOWN) {
		if (foreign) {
			/* foreign namespace metadata/editor elements are ignored */
		} else if (!strcmp(element_name, "filter") ||
			   !strcmp(element_name, "foreignObject") ||
			   !strcmp(element_name, "textPath") ||
			   !strcmp(element_name, "marker")) {
			if (!parent || parent->kind != SVG_EL_UNKNOWN)
				parser_error_at(ctx, element_name, NULL, -1,
						GTK_SVG_ERROR_NOT_IMPLEMENTED,
						"<%s> is not supported", element_name);
		} else if (parent && parent->kind != SVG_EL_UNKNOWN) {
			parser_error_at(ctx, element_name, NULL, -1, GTK_SVG_ERROR_INVALID_ELEMENT,
					"Unknown SVG element <%s>", element_name);
		}
	}
	/* Leaf unsupported elements and metadata should not create tree nodes
	 * that affect rendering, but preserving them is harmless and keeps
	 * descendants parseable. */
	SvgElement *el = element_new(doc, parent, element_name, kind);
	ctx->n_elements++;
	if (parent == NULL) {
		doc->root = el;
		if (kind != SVG_EL_ROOT) {
			/* keep tree, renderer handles invalid root as empty */
		}
	}
	g_ptr_array_add(ctx->stack, el);
	parse_element_attrs(ctx, context, el, attribute_names, attribute_values, attr_count);

	/* Root dimension and viewBox parsing */
	if (el->kind == SVG_EL_ROOT && !el->parent) {
		const char *vb = svg_element_get_attr(el, "viewBox");
		if (vb) {
			double x = 0, y = 0, w = 0, h = 0;
			svg_parse_viewbox(vb, &x, &y, &w, &h);
			if (w > 0 && h > 0) {
				doc->has_viewbox = TRUE;
				doc->viewbox_x = x;
				doc->viewbox_y = y;
				doc->viewbox_w = w;
				doc->viewbox_h = h;
			} else {
				parser_error_at(ctx, el->tag, "viewBox",
						find_attr_index(attribute_names, attr_count, "viewBox"),
						GTK_SVG_ERROR_INVALID_ATTRIBUTE,
						"Invalid viewBox");
			}
		}
		double w = attr_length(doc, el, "width", 300.0,
				       doc->has_viewbox ? doc->viewbox_w : 300.0, NULL);
		double h = attr_length(doc, el, "height", 150.0,
				       doc->has_viewbox ? doc->viewbox_h : 150.0, NULL);
		if (w < 0 || h < 0) {
			parser_error_at(ctx, el->tag, "width",
					find_attr_index(attribute_names, attr_count, "width"),
					GTK_SVG_ERROR_INVALID_ATTRIBUTE,
					"Root SVG size must not be negative");
			doc->width = 0;
			doc->height = 0;
		} else {
			doc->width = w;
			doc->height = h;
		}
		const char *par = svg_element_get_attr(el, "preserveAspectRatio");
		if (par) {
			if (!svg_parse_preserve_aspect_ratio(par, &doc->preserve_aspect_ratio))
				parser_error_at(ctx, el->tag, "preserveAspectRatio",
						find_attr_index(attribute_names, attr_count,
								"preserveAspectRatio"),
						GTK_SVG_ERROR_INVALID_ATTRIBUTE,
						"Invalid preserveAspectRatio");
			else
				doc->has_preserve_aspect = TRUE;
		}
	}
	if (el->id) {
		/* duplicate ids: first wins */
		if (!g_hash_table_contains(doc->ids, el->id))
			g_hash_table_insert(doc->ids, el->id, el);
	}
	/* Validate transform syntax on any element */
	const char *transform = svg_element_get_attr(el, "transform");
	if (transform) {
		DtkSvgMatrix m;
		if (!svg_parse_transform(transform, &m))
			parser_error_at(ctx, el->tag, "transform",
					find_attr_index(attribute_names, attr_count, "transform"),
					GTK_SVG_ERROR_INVALID_ATTRIBUTE,
					"Invalid transform");
	}
	/* Unsupported filter attribute */
	const char *filter_attr = svg_element_get_attr(el, "filter");
	if (filter_attr && strcmp(filter_attr, "none"))
		parser_error_at(ctx, el->tag, "filter",
				find_attr_index(attribute_names, attr_count, "filter"),
				GTK_SVG_ERROR_NOT_IMPLEMENTED,
				"SVG filters are not implemented");

	build_shape_path(ctx, el, attr_count, attribute_names);

	if (el->kind == SVG_EL_ANIMATE || el->kind == SVG_EL_ANIMATE_TRANSFORM ||
	    el->kind == SVG_EL_ANIMATE_MOTION || el->kind == SVG_EL_ANIMATE_COLOR ||
	    el->kind == SVG_EL_SET) {
		SvgAnimation *anim = parse_animation(ctx, element_name, el->kind,
						     attribute_names, attribute_values, attr_count);
		g_ptr_array_add(doc->animations, anim);
	}
	if (el->kind == SVG_EL_USE) {
		if (!svg_element_get_attr(el, "href"))
			parser_error_at(ctx, el->tag, "href", -1,
					GTK_SVG_ERROR_MISSING_ATTRIBUTE,
					"<use> requires href");
	}
}

static void end_element_cb(GMarkupParseContext *context, const gchar *element_name,
			   gpointer user_data, GError **error)
{
	ParseCtx *ctx = user_data;
	(void)context;
	(void)element_name;
	(void)error;
	if (ctx->stack->len == 0)
		return;
	SvgElement *el = g_ptr_array_index(ctx->stack, ctx->stack->len - 1);
	g_ptr_array_remove_index(ctx->stack, ctx->stack->len - 1);
	if (el->id) {
		/* id may have been added at start unless attributes were parsed
		 * after; no-op here */
	}
	if (el->kind == SVG_EL_TITLE && el->parent && !el->parent->title) {
		char *t = g_strdup(el->text ? el->text : "");
		g_strstrip(t);
		if (!*t) {
			g_free(t);
			t = g_strdup(el->title ? el->title : "");
			g_strstrip(t);
		}
		if (*t)
			el->parent->title = g_strdup(t);
		g_free(t);
	}
	if (el->kind == SVG_EL_STYLE && ctx->css_text) {
		if (el->text) {
			g_string_append(ctx->css_text, el->text);
			g_string_append_c(ctx->css_text, '\n');
		}
	}
	if (el->kind == SVG_EL_TEXT || el->kind == SVG_EL_TSPAN) {
		/* collect nested <tspan> text into parent title? keep own text */
	}
}

static void text_cb(GMarkupParseContext *context, const gchar *text, gsize text_len,
		    gpointer user_data, GError **error)
{
	(void)context;
	(void)error;
	ParseCtx *ctx = user_data;
	if (ctx->stack->len == 0)
		return;
	SvgElement *el = g_ptr_array_index(ctx->stack, ctx->stack->len - 1);
	gboolean collect = el->kind == SVG_EL_TITLE || el->kind == SVG_EL_DESC ||
			   el->kind == SVG_EL_STYLE || el->kind == SVG_EL_METADATA ||
			   el->kind == SVG_EL_TEXT || el->kind == SVG_EL_TSPAN;
	if (!collect)
		return;
	if (!el->text) {
		el->text = g_strndup(text, text_len);
	} else {
		gsize old_len = strlen(el->text);
		char *buf = g_new(char, old_len + text_len + 1);
		memcpy(buf, el->text, old_len);
		memcpy(buf + old_len, text, text_len);
		buf[old_len + text_len] = '\0';
		g_free(el->text);
		el->text = buf;
	}
}

static void passthrough_cb(GMarkupParseContext *context, const gchar *text, gsize text_len,
			   gpointer user_data, GError **error)
{
	(void)context;
	(void)text;
	(void)text_len;
	(void)user_data;
	(void)error;
}

static void markup_error_cb(GMarkupParseContext *context, GError *error, gpointer user_data)
{
	ParseCtx *ctx = user_data;
	ctx->context = context;
	ctx->doc->had_error = TRUE;
	if (ctx->n_errors >= SVG_MAX_ERRORS)
		return;
	ctx->n_errors++;
	GtkSvgLocation start = { 0, 0, 0 }, end = { 0, 0, 0 };
	if (context) {
		gsize offset = g_markup_parse_context_get_offset(context);
		gint line = 0, chars = 0;
		g_markup_parse_context_get_position(context, &line, &chars);
		start = (GtkSvgLocation){ offset, (size_t)(line > 0 ? line - 1 : 0),
					  (size_t)(chars > 0 ? chars - 1 : 0) };
		end = start;
	}
	const char *elem = context ? g_markup_parse_context_get_element(context) : NULL;
	const char *msg = error && error->message ? error->message : "Invalid XML syntax";
	GError *gerr = dtk_svg_error_new(ctx->svg, GTK_SVG_ERROR_INVALID_SYNTAX,
					  elem ? elem : "svg", NULL, "svg", &start, &end,
					  "%s", msg);
	if (gerr)
		g_error_free(gerr);
}

/* ------------------------------------------------------------------ */
/* Document lifetime                                                   */
/* ------------------------------------------------------------------ */

static void free_anim(gpointer p)
{
	animation_free(p);
}

static void validate_ref_value(ParseCtx *ctx, SvgElement *el, const char *attr, const char *val)
{
	if (!val || !*val)
		return;
	if (*val == '#') {
		const char *id = val + 1;
		if (*id && !g_hash_table_contains(ctx->doc->ids, id)) {
			GtkSvgLocation loc = { 0, 0, 0 };
			GError *err = dtk_svg_error_new(ctx->svg, GTK_SVG_ERROR_INVALID_REFERENCE,
							el->tag, attr, "svg", &loc, &loc,
							"Reference '#%s' does not resolve", id);
			if (err)
				g_error_free(err);
		}
	} else if (!g_ascii_strncasecmp(val, "url(", 4)) {
		const char *p = val + 4;
		while (*p && g_ascii_isspace(*p)) p++;
		char quote = 0;
		if (*p == '"' || *p == '\'') quote = *p++;
		const char *start = p;
		while (*p && (quote ? *p != quote : *p != ')' && !g_ascii_isspace(*p))) p++;
		char *id = g_strndup(start, (gsize)(p - start));
		if (*id == '#')
			memmove(id, id + 1, strlen(id));
		if (*id && strncmp(id, "gpa:", 4) && !g_hash_table_contains(ctx->doc->ids, id)) {
			GtkSvgLocation loc = { 0, 0, 0 };
			GError *err = dtk_svg_error_new(ctx->svg, GTK_SVG_ERROR_INVALID_REFERENCE,
							el->tag, attr, "svg", &loc, &loc,
							"Reference '#%s' does not resolve", id);
			if (err)
				g_error_free(err);
		}
		g_free(id);
	}
}

static void validate_tree_refs(ParseCtx *ctx, SvgElement *el)
{
	if (!el)
		return;
	static const char *const attrs[] = {
		"href",
	};
	for (gsize k = 0; k < G_N_ELEMENTS(attrs); k++) {
		const char *val = svg_element_get_attr(el, attrs[k]);
		if (val)
			validate_ref_value(ctx, el, attrs[k], val);
	}
	for (guint i = 0; i < el->children->len; i++)
		validate_tree_refs(ctx, g_ptr_array_index(el->children, i));
}

SvgDocument *svg_document_parse(GtkSvg *svg, const guint8 *data, gsize len,
				GtkSvgFeatures features, const char *user_css,
				gsize user_css_len)
{
	SvgDocument *doc = g_new0(SvgDocument, 1);
	doc->svg = svg;
	doc->features = features;
	doc->ids = g_hash_table_new(g_str_hash, g_str_equal);
	doc->animations = g_ptr_array_new_with_free_func(free_anim);
	doc->max_animation_us = 0.0;
	doc->width = 0;
	doc->height = 0;
	doc->preserve_aspect_ratio = 5;
	if (data && len > 0) {
		doc->source = g_new(guint8, len + 1);
		memcpy(doc->source, data, len);
		doc->source[len] = '\0';
		doc->source_len = len;
	} else {
		doc->source = (guint8 *)g_strdup("");
		doc->source_len = 0;
	}
	ParseCtx ctx = { 0 };
	ctx.doc = doc;
	ctx.svg = svg;
	ctx.stack = g_ptr_array_new();
	ctx.css_text = g_string_new(NULL);
	GMarkupParser parser = {
		.start_element = start_element_cb,
		.end_element = end_element_cb,
		.text = text_cb,
		.passthrough = passthrough_cb,
		.error = markup_error_cb,
	};
	GMarkupParseContext *mc = g_markup_parse_context_new(&parser, G_MARKUP_TREAT_CDATA_AS_TEXT,
							     &ctx, NULL);
	GError *gmarkup_error = NULL;
	if (len > 0) {
		if (!g_markup_parse_context_parse(mc, (const char *)data, (gssize)len,
						  &gmarkup_error)) {
			/* markup_error callback already reported via parse error path?
			 * GMarkup invokes parser.error for parse failures. */
			if (gmarkup_error) {
				/* ensure error is emitted if callback did not (e.g.
				 * DTK implementations that only return it) */
				if (!doc->had_error)
					markup_error_cb(mc, gmarkup_error, &ctx);
				g_error_free(gmarkup_error);
			}
		} else if (!g_markup_parse_context_end_parse(mc, &gmarkup_error)) {
			if (gmarkup_error) {
				if (!doc->had_error)
					markup_error_cb(mc, gmarkup_error, &ctx);
				g_error_free(gmarkup_error);
			}
		}
	} else {
		ParseCtx *p = &ctx;
		GtkSvgLocation loc = { 0, 0, 0 };
		GError *err = dtk_svg_error_new(svg, GTK_SVG_ERROR_INVALID_SYNTAX, "svg", NULL,
						"svg", &loc, &loc, "Empty SVG document");
		g_error_free(err);
		doc->had_error = TRUE;
		p->n_errors++;
	}
	g_markup_parse_context_free(mc);
	if (doc->root && !doc->had_error)
		validate_tree_refs(&ctx, doc->root);
	if (doc->root == NULL) {
		doc->width = 0;
		doc->height = 0;
	} else if (doc->root->kind != SVG_EL_ROOT) {
		doc->width = 0;
		doc->height = 0;
	}
	if (doc->width < 0) doc->width = 0;
	if (doc->height < 0) doc->height = 0;
	doc->author_css = svg_stylesheet_parse(svg, ctx.css_text->str, ctx.css_text->len,
					       "author", FALSE);
	if (user_css && user_css_len > 0)
		doc->user_css = svg_stylesheet_parse(svg, user_css, user_css_len, "user", TRUE);
	g_string_free(ctx.css_text, TRUE);
	g_ptr_array_free(ctx.stack, TRUE);
	return doc;
}

void svg_document_free(SvgDocument *doc)
{
	if (!doc)
		return;
	if (doc->animations)
		g_ptr_array_free(doc->animations, TRUE);
	if (doc->author_css)
		svg_stylesheet_free(doc->author_css);
	if (doc->user_css)
		svg_stylesheet_free(doc->user_css);
	if (doc->ids)
		g_hash_table_destroy(doc->ids);
	if (doc->state_names)
		g_strfreev(doc->state_names);
	element_free(doc->root);
	g_free(doc->source);
	g_free(doc);
}

void svg_document_get_intrinsic(SvgDocument *doc, double *width, double *height,
				double *aspect_ratio)
{
	double w = doc ? doc->width : 0;
	double h = doc ? doc->height : 0;
	if (width) *width = w;
	if (height) *height = h;
	if (aspect_ratio) *aspect_ratio = (w > 0 && h > 0) ? w / h : 0.0;
}
