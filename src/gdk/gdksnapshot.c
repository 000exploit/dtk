/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK GdkSnapshot / GtkSnapshot.
 *
 * The snapshot collects GskRenderNodes in a stack of groups. Each push
 * (clip / rounded clip / opacity) opens a group; pop() wraps the group's
 * nodes into the corresponding GskRenderNode and appends it to the parent
 * group. Translations are baked into appended primitive coordinates, so
 * the resulting node tree is expressed in toplevel coordinates.
 */
#include "gdk-private.h"
#include <gtk/gtksnapshot.h>

#include <string.h>

typedef enum {
	SNAP_ROOT = 0,
	SNAP_CLIP,
	SNAP_ROUNDED_CLIP,
	SNAP_OPACITY,
	SNAP_MASK,
	SNAP_CROSS_FADE
} SnapKind;

typedef struct {
	GskRenderNode **nodes;
	guint n_nodes;
	guint cap_nodes;
	SnapKind kind;
	GskRoundedRect rrect;
	float opacity;
	/* Staged groups (mask / cross-fade) record two stages separated by pop. */
	int phase;
	GskRenderNode *stage1;
	float progress;
	GskMaskMode mask_mode;
} SnapGroup;

#define DTK_SNAPSHOT_MAX_SAVED 32

struct _GdkSnapshot {
	GObject parent_instance;
	SnapGroup *groups;
	guint n_groups;
	guint cap_groups;
	float tx;
	float ty;
	float saved_tx[DTK_SNAPSHOT_MAX_SAVED];
	float saved_ty[DTK_SNAPSHOT_MAX_SAVED];
	int n_saved;
};

G_DEFINE_TYPE(GdkSnapshot, gdk_snapshot, G_TYPE_OBJECT)

static void snapshot_group_clear(SnapGroup *group)
{
	for (guint i = 0; i < group->n_nodes; i++)
		gsk_render_node_unref(group->nodes[i]);
	g_free(group->nodes);
	if (group->stage1)
		gsk_render_node_unref(group->stage1);
	memset(group, 0, sizeof(*group));
}

static void gdk_snapshot_finalize(GObject *object)
{
	GdkSnapshot *snapshot = GDK_SNAPSHOT(object);
	for (guint i = 0; i < snapshot->n_groups; i++)
		snapshot_group_clear(&snapshot->groups[i]);
	g_free(snapshot->groups);
	G_OBJECT_CLASS(gdk_snapshot_parent_class)->finalize(object);
}

static void gdk_snapshot_class_init(GdkSnapshotClass *klass)
{
	G_OBJECT_CLASS(klass)->finalize = gdk_snapshot_finalize;
}

static void gdk_snapshot_init(GdkSnapshot *self)
{
	self->groups = g_new0(SnapGroup, 2);
	self->cap_groups = 2;
	self->n_groups = 1;
	self->groups[0].kind = SNAP_ROOT;
}

GdkSnapshot *gdk_snapshot_ref(GdkSnapshot *snapshot)
{
	return snapshot ? g_object_ref(snapshot) : NULL;
}

void gdk_snapshot_unref(GdkSnapshot *snapshot)
{
	if (snapshot)
		g_object_unref(snapshot);
}

/* ------------------------------------------------------------------ */
/* Internal group helpers                                              */
/* ------------------------------------------------------------------ */

static SnapGroup *current_group(GdkSnapshot *snapshot)
{
	return &snapshot->groups[snapshot->n_groups - 1];
}

static void group_add_node(SnapGroup *group, GskRenderNode *node)
{
	if (!node)
		return;
	if (group->n_nodes == group->cap_nodes) {
		group->cap_nodes = group->cap_nodes ? group->cap_nodes * 2 : 4;
		group->nodes = g_renew(GskRenderNode *, group->nodes, group->cap_nodes);
	}
	group->nodes[group->n_nodes++] = gsk_render_node_ref(node);
}

static void snapshot_push_group(GdkSnapshot *snapshot, SnapKind kind)
{
	if (snapshot->n_groups == snapshot->cap_groups) {
		snapshot->cap_groups *= 2;
		snapshot->groups = g_renew(SnapGroup, snapshot->groups, snapshot->cap_groups);
	}
	SnapGroup *g = &snapshot->groups[snapshot->n_groups++];
	memset(g, 0, sizeof(*g));
	g->kind = kind;
	g->opacity = 1.0f;
}

static GskRenderNode *wrap_group(const SnapGroup *g, GskRenderNode *child)
{
	switch (g->kind) {
	case SNAP_CLIP:
		return gsk_clip_node_new(child, &g->rrect.bounds);
	case SNAP_ROUNDED_CLIP:
		return gsk_rounded_clip_node_new(child, &g->rrect);
	case SNAP_OPACITY:
		return gsk_opacity_node_new(child, g->opacity);
	default:
		return gsk_render_node_ref(child);
	}
}

/* Pop the top group and append its wrapped node to the parent. */
static GskRenderNode *snapshot_group_child(const SnapGroup *g)
{
	if (g->n_nodes == 0)
		return NULL;
	if (g->n_nodes == 1)
		return gsk_render_node_ref(g->nodes[0]);
	return gsk_container_node_new(g->nodes, g->n_nodes);
}

static void snapshot_clear_nodes(SnapGroup *g)
{
	for (guint i = 0; i < g->n_nodes; i++)
		gsk_render_node_unref(g->nodes[i]);
	g_free(g->nodes);
	g->nodes = NULL;
	g->n_nodes = 0;
	g->cap_nodes = 0;
}

static void snapshot_close_group(GdkSnapshot *snapshot)
{
	if (snapshot->n_groups <= 1)
		return;
	SnapGroup *g = current_group(snapshot);
	if (g->kind == SNAP_MASK) {
		if (g->phase == 0) {
			/* Record the mask subtree as stage 1 and keep the group open. */
			g_clear_pointer(&g->stage1, gsk_render_node_unref);
			g->stage1 = snapshot_group_child(g);
			snapshot_clear_nodes(g);
			g->phase = 1;
			return;
		}
		/* Second pop: source recorded in nodes; DTK has no GPU mask
		 * compositing, so render the source subtree (mask ignored). */
		GskRenderNode *source = snapshot_group_child(g);
		snapshot_group_clear(g);
		snapshot->n_groups--;
		if (source) {
			group_add_node(current_group(snapshot), source);
			gsk_render_node_unref(source);
		}
		return;
	}
	if (g->kind == SNAP_CROSS_FADE) {
		if (g->phase == 0) {
			g_clear_pointer(&g->stage1, gsk_render_node_unref);
			g->stage1 = snapshot_group_child(g);
			snapshot_clear_nodes(g);
			g->phase = 1;
			return;
		}
		GskRenderNode *end = snapshot_group_child(g);
		GskRenderNode *start = g->stage1;
		g->stage1 = NULL;
		float progress = dtk_clamp_f(g->progress, 0.0f, 1.0f);
		GskRenderNode *parts[2] = { NULL, NULL };
		guint n_parts = 0;
		if (start) {
			if (progress >= 1.0f)
				parts[n_parts++] = start;
			else {
				parts[n_parts] = gsk_opacity_node_new(start, 1.0f - progress);
				gsk_render_node_ref(parts[n_parts]);
				n_parts++;
				gsk_render_node_unref(start);
			}
			gsk_render_node_unref(start);
		}
		if (end) {
			if (progress <= 0.0f) {
				if (n_parts == 0)
					parts[n_parts++] = end;
				else
					gsk_render_node_unref(end);
			} else if (progress >= 1.0f) {
				if (n_parts > 0)
					gsk_render_node_unref(parts[0]);
				parts[0] = end;
				n_parts = 1;
			} else {
				GskRenderNode *op = gsk_opacity_node_new(end, progress);
				if (!op)
					op = gsk_render_node_ref(end);
				parts[n_parts++] = op;
				gsk_render_node_unref(end);
			}
		}
		GskRenderNode *result = NULL;
		if (n_parts == 1)
			result = parts[0];
		else if (n_parts == 2) {
			result = gsk_container_node_new(parts, 2);
			gsk_render_node_unref(parts[0]);
			gsk_render_node_unref(parts[1]);
		}
		snapshot_group_clear(g);
		snapshot->n_groups--;
		if (result) {
			group_add_node(current_group(snapshot), result);
			gsk_render_node_unref(result);
		}
		return;
	}
	GskRenderNode *wrapped = NULL;
	if (g->n_nodes > 0) {
		GskRenderNode *child = snapshot_group_child(g);
		wrapped = wrap_group(g, child);
		gsk_render_node_unref(child);
	}
	snapshot_group_clear(g);
	snapshot->n_groups--;
	snapshot->groups[snapshot->n_groups].n_nodes = 0;
	if (wrapped) {
		group_add_node(current_group(snapshot), wrapped);
		gsk_render_node_unref(wrapped);
	}
}

static GskRenderNode *build_group_node(const SnapGroup *g, SnapKind kind, GskRenderNode *extra)
{
	guint total = g->n_nodes + (extra ? 1 : 0);
	if (total == 0)
		return NULL;
	GskRenderNode *child;
	if (total == 1) {
		child = gsk_render_node_ref(extra ? extra : g->nodes[0]);
	} else {
		GskRenderNode **tmp = g_new(GskRenderNode *, total);
		for (guint i = 0; i < g->n_nodes; i++)
			tmp[i] = g->nodes[i];
		if (extra)
			tmp[g->n_nodes] = extra;
		child = gsk_container_node_new(tmp, total);
		g_free(tmp);
	}
	if (kind == SNAP_ROOT)
		return child;
	SnapGroup tmp_group = *g;
	tmp_group.kind = kind;
	GskRenderNode *wrapped = wrap_group(&tmp_group, child);
	gsk_render_node_unref(child);
	return wrapped;
}

static GskRenderNode *snapshot_build(GdkSnapshot *snapshot)
{
	GskRenderNode *acc = NULL;
	for (guint i = snapshot->n_groups; i-- > 0;) {
		SnapKind kind = (i == 0) ? SNAP_ROOT : snapshot->groups[i].kind;
		GskRenderNode *next = build_group_node(&snapshot->groups[i], kind, acc);
		gsk_render_node_unref(acc);
		acc = next;
	}
	return acc;
}

/* ------------------------------------------------------------------ */
/* GtkSnapshot public API                                              */
/* ------------------------------------------------------------------ */

GtkSnapshot *gtk_snapshot_new(void)
{
	return (GtkSnapshot *)g_object_new(GDK_TYPE_SNAPSHOT, NULL);
}

GskRenderNode *gtk_snapshot_free_to_node(GtkSnapshot *snapshot)
{
	g_return_val_if_fail(GDK_IS_SNAPSHOT(snapshot), NULL);
	GskRenderNode *node = snapshot_build(GDK_SNAPSHOT(snapshot));
	g_object_unref(snapshot);
	return node;
}

GskRenderNode *gtk_snapshot_to_node(GtkSnapshot *snapshot)
{
	g_return_val_if_fail(GDK_IS_SNAPSHOT(snapshot), NULL);
	return snapshot_build(GDK_SNAPSHOT(snapshot));
}

void gtk_snapshot_save(GtkSnapshot *snapshot)
{
	g_return_if_fail(GDK_IS_SNAPSHOT(snapshot));
	GdkSnapshot *s = GDK_SNAPSHOT(snapshot);
	if (s->n_saved < DTK_SNAPSHOT_MAX_SAVED) {
		s->saved_tx[s->n_saved] = s->tx;
		s->saved_ty[s->n_saved] = s->ty;
		s->n_saved++;
	}
}

void gtk_snapshot_restore(GtkSnapshot *snapshot)
{
	g_return_if_fail(GDK_IS_SNAPSHOT(snapshot));
	GdkSnapshot *s = GDK_SNAPSHOT(snapshot);
	if (s->n_saved > 0) {
		s->n_saved--;
		s->tx = s->saved_tx[s->n_saved];
		s->ty = s->saved_ty[s->n_saved];
	}
}

void gtk_snapshot_pop(GtkSnapshot *snapshot)
{
	g_return_if_fail(GDK_IS_SNAPSHOT(snapshot));
	snapshot_close_group(GDK_SNAPSHOT(snapshot));
}

void gtk_snapshot_push_opacity(GtkSnapshot *snapshot, double opacity)
{
	g_return_if_fail(GDK_IS_SNAPSHOT(snapshot));
	GdkSnapshot *s = GDK_SNAPSHOT(snapshot);
	snapshot_push_group(s, SNAP_OPACITY);
	current_group(s)->opacity = dtk_clamp_f((float)opacity, 0.0f, 1.0f);
}

void gtk_snapshot_push_clip(GtkSnapshot *snapshot, const graphene_rect_t *bounds)
{
	g_return_if_fail(GDK_IS_SNAPSHOT(snapshot));
	g_return_if_fail(bounds != NULL);
	GdkSnapshot *s = GDK_SNAPSHOT(snapshot);
	snapshot_push_group(s, SNAP_CLIP);
	SnapGroup *g = current_group(s);
	g->rrect.bounds = (graphene_rect_t){
		{ bounds->origin.x + s->tx, bounds->origin.y + s->ty },
		bounds->size
	};
}

void gtk_snapshot_push_rounded_clip(GtkSnapshot *snapshot, const GskRoundedRect *bounds)
{
	g_return_if_fail(GDK_IS_SNAPSHOT(snapshot));
	g_return_if_fail(bounds != NULL);
	GdkSnapshot *s = GDK_SNAPSHOT(snapshot);
	snapshot_push_group(s, SNAP_ROUNDED_CLIP);
	SnapGroup *g = current_group(s);
	g->rrect = *bounds;
	g->rrect.bounds.origin.x += s->tx;
	g->rrect.bounds.origin.y += s->ty;
	gsk_rounded_rect_normalize(&g->rrect);
}

void dtk_snapshot_append_layer_internal(GdkSnapshot *snapshot, DtkLayer *layer, float x,
					float y, float sx, float sy, float opacity)
{
	if (!snapshot || !layer)
		return;
	GdkSnapshot *s = GDK_SNAPSHOT(snapshot);
	GskRenderNode *node = dtk_gsk_layer_node_new(layer, x + s->tx, y + s->ty, sx, sy,
						      opacity);
	if (!node)
		return;
	group_add_node(current_group(s), node);
	gsk_render_node_unref(node);
}

void dtk_snapshot_append_layer_slice(GdkSnapshot *snapshot, DtkLayer *layer,
				     int src_x, int src_y, int src_w, int src_h,
				     float x, float y, float w, float h)
{
	if (!snapshot || !layer)
		return;
	GdkSnapshot *s = GDK_SNAPSHOT(snapshot);
	GskRenderNode *node = dtk_gsk_layer_slice_node_new(layer, src_x, src_y, src_w,
							   src_h, x + s->tx,
							   y + s->ty, w, h);
	if (!node)
		return;
	group_add_node(current_group(s), node);
	gsk_render_node_unref(node);
}

void gtk_snapshot_append_node(GtkSnapshot *snapshot, GskRenderNode *node)
{
	g_return_if_fail(GDK_IS_SNAPSHOT(snapshot));
	if (!node)
		return;
	GdkSnapshot *s = GDK_SNAPSHOT(snapshot);
	if (s->tx != 0.0f || s->ty != 0.0f) {
		GskTransform *transform = gsk_transform_translate_2d(NULL, s->tx, s->ty);
		GskRenderNode *translated = gsk_transform_node_new(node, transform);
		gsk_transform_unref(transform);
		if (translated) {
			group_add_node(current_group(s), translated);
			gsk_render_node_unref(translated);
		}
		return;
	}
	group_add_node(current_group(s), node);
}

void gtk_snapshot_append_color(GtkSnapshot *snapshot, const GdkRGBA *color,
			       const graphene_rect_t *bounds)
{
	g_return_if_fail(GDK_IS_SNAPSHOT(snapshot));
	g_return_if_fail(color != NULL);
	g_return_if_fail(bounds != NULL);
	GdkSnapshot *s = GDK_SNAPSHOT(snapshot);
	graphene_rect_t translated = *bounds;
	translated.origin.x += s->tx;
	translated.origin.y += s->ty;
	GskRenderNode *node = gsk_color_node_new(color, &translated);
	group_add_node(current_group(s), node);
	gsk_render_node_unref(node);
}


/* ------------------------------------------------------------------ */
/* Path / gradient convenience append API                              */
/* ------------------------------------------------------------------ */

void gtk_snapshot_append_fill(GtkSnapshot *snapshot, GskPath *path, GskFillRule fill_rule,
			      const GdkRGBA *color)
{
	g_return_if_fail(GDK_IS_SNAPSHOT(snapshot));
	g_return_if_fail(path != NULL);
	g_return_if_fail(color != NULL);
	graphene_rect_t bounds;
	if (!gsk_path_get_bounds(path, &bounds))
		return;
	GskRenderNode *child = gsk_color_node_new(color, &bounds);
	GskRenderNode *fill = gsk_fill_node_new(child, path, fill_rule);
	gsk_render_node_unref(child);
	if (!fill)
		return;
	gtk_snapshot_append_node(snapshot, fill);
	gsk_render_node_unref(fill);
}

void gtk_snapshot_append_stroke(GtkSnapshot *snapshot, GskPath *path,
				const GskStroke *stroke, const GdkRGBA *color)
{
	g_return_if_fail(GDK_IS_SNAPSHOT(snapshot));
	g_return_if_fail(path != NULL);
	g_return_if_fail(stroke != NULL);
	g_return_if_fail(color != NULL);
	graphene_rect_t bounds;
	if (!gsk_path_get_stroke_bounds(path, stroke, &bounds))
		return;
	GskRenderNode *child = gsk_color_node_new(color, &bounds);
	GskRenderNode *stroke_node = gsk_stroke_node_new(child, path, stroke);
	gsk_render_node_unref(child);
	if (!stroke_node)
		return;
	gtk_snapshot_append_node(snapshot, stroke_node);
	gsk_render_node_unref(stroke_node);
}

void gtk_snapshot_append_linear_gradient(GtkSnapshot *snapshot,
					 const graphene_rect_t *bounds,
					 const graphene_point_t *start_point,
					 const graphene_point_t *end_point,
					 const GskColorStop *stops, gsize n_stops)
{
	g_return_if_fail(GDK_IS_SNAPSHOT(snapshot));
	GskRenderNode *node = gsk_linear_gradient_node_new(bounds, start_point, end_point,
							    stops, n_stops);
	if (!node)
		return;
	gtk_snapshot_append_node(snapshot, node);
	gsk_render_node_unref(node);
}

void gtk_snapshot_append_repeating_linear_gradient(GtkSnapshot *snapshot,
						   const graphene_rect_t *bounds,
						   const graphene_point_t *start_point,
						   const graphene_point_t *end_point,
						   const GskColorStop *stops, gsize n_stops)
{
	g_return_if_fail(GDK_IS_SNAPSHOT(snapshot));
	GskRenderNode *node = gsk_repeating_linear_gradient_node_new(bounds, start_point,
								      end_point, stops, n_stops);
	if (!node)
		return;
	gtk_snapshot_append_node(snapshot, node);
	gsk_render_node_unref(node);
}

void gtk_snapshot_append_radial_gradient(GtkSnapshot *snapshot,
					 const graphene_rect_t *bounds,
					 const graphene_point_t *center,
					 float hradius, float vradius,
					 float start, float end,
					 const GskColorStop *stops, gsize n_stops)
{
	g_return_if_fail(GDK_IS_SNAPSHOT(snapshot));
	GskRenderNode *node = gsk_radial_gradient_node_new(bounds, center, hradius, vradius,
							    start, end, stops, n_stops);
	if (!node)
		return;
	gtk_snapshot_append_node(snapshot, node);
	gsk_render_node_unref(node);
}

void gtk_snapshot_append_repeating_radial_gradient(GtkSnapshot *snapshot,
						   const graphene_rect_t *bounds,
						   const graphene_point_t *center,
						   float hradius, float vradius,
						   float start, float end,
						   const GskColorStop *stops, gsize n_stops)
{
	g_return_if_fail(GDK_IS_SNAPSHOT(snapshot));
	GskRenderNode *node = gsk_repeating_radial_gradient_node_new(bounds, center,
								      hradius, vradius,
								      start, end, stops,
								      n_stops);
	if (!node)
		return;
	gtk_snapshot_append_node(snapshot, node);
	gsk_render_node_unref(node);
}

void gtk_snapshot_append_conic_gradient(GtkSnapshot *snapshot,
					const graphene_rect_t *bounds,
					const graphene_point_t *center,
					float rotation,
					const GskColorStop *stops, gsize n_stops)
{
	g_return_if_fail(GDK_IS_SNAPSHOT(snapshot));
	GskRenderNode *node = gsk_conic_gradient_node_new(bounds, center, rotation,
							    stops, n_stops);
	if (!node)
		return;
	gtk_snapshot_append_node(snapshot, node);
	gsk_render_node_unref(node);
}

void dtk_snapshot_append_text(GtkSnapshot *snapshot, const char *text, const GdkRGBA *color,
			      float x, float y)
{
	g_return_if_fail(GDK_IS_SNAPSHOT(snapshot));
	GdkSnapshot *s = GDK_SNAPSHOT(snapshot);
	GskRenderNode *node = dtk_gsk_text_node_new(text ? text : "", color, x + s->tx,
						    y + s->ty);
	group_add_node(current_group(s), node);
	gsk_render_node_unref(node);
}

void dtk_snapshot_append_text_style(GtkSnapshot *snapshot, const char *text,
				    const GdkRGBA *color, float x, float y,
				    const DtkTextStyle *style)
{
	g_return_if_fail(GDK_IS_SNAPSHOT(snapshot));
	DtkTextStyle st;
	if (style)
		st = *style;
	else
		dtk_text_style_init_default(&st);
	GdkSnapshot *s = GDK_SNAPSHOT(snapshot);
	GskRenderNode *node = dtk_gsk_text_node_new_styled(text ? text : "", color,
							   x + s->tx, y + s->ty,
							   &st);
	group_add_node(current_group(s), node);
	gsk_render_node_unref(node);
}

void dtk_snapshot_append_text_style_scaled(GtkSnapshot *snapshot, const char *text,
					   const GdkRGBA *color, float x, float y,
					   const DtkTextStyle *style,
					   float scale_x, float scale_y)
{
	g_return_if_fail(GDK_IS_SNAPSHOT(snapshot));
	DtkTextStyle st;
	if (style)
		st = *style;
	else
		dtk_text_style_init_default(&st);
	if (!(scale_x > 0.0f))
		scale_x = 1.0f;
	if (!(scale_y > 0.0f))
		scale_y = 1.0f;
	GdkSnapshot *s = GDK_SNAPSHOT(snapshot);
	GskRenderNode *node = dtk_gsk_text_node_new_styled_scaled(
		text ? text : "", color, x + s->tx, y + s->ty, &st, scale_x,
		scale_y);
	group_add_node(current_group(s), node);
	gsk_render_node_unref(node);
}

void dtk_snapshot_append_text_styled(GtkSnapshot *snapshot, const char *text,
				     const GdkRGBA *color, float x, float y,
				     int font_size, int font_weight,
				     gboolean font_italic,
				     gboolean font_monospace)
{
	g_return_if_fail(GDK_IS_SNAPSHOT(snapshot));
	DtkTextStyle style = {
		.font_size = font_size > 0 ? font_size : 16,
		.font_weight = font_weight > 0 ? font_weight : 400,
		.font_italic = font_italic != FALSE,
		.font_monospace = font_monospace != FALSE,
	};
	GdkSnapshot *s = GDK_SNAPSHOT(snapshot);
	GskRenderNode *node = dtk_gsk_text_node_new_styled(text ? text : "", color,
							   x + s->tx, y + s->ty,
							   &style);
	group_add_node(current_group(s), node);
	gsk_render_node_unref(node);
}

void dtk_snapshot_append_text_styled_scaled(GtkSnapshot *snapshot, const char *text,
					    const GdkRGBA *color, float x, float y,
					    int font_size, int font_weight,
					    gboolean font_italic,
					    gboolean font_monospace,
					    float scale_x, float scale_y)
{
	g_return_if_fail(GDK_IS_SNAPSHOT(snapshot));
	DtkTextStyle style = {
		.font_size = font_size > 0 ? font_size : 16,
		.font_weight = font_weight > 0 ? font_weight : 400,
		.font_italic = font_italic != FALSE,
		.font_monospace = font_monospace != FALSE,
	};
	if (!(scale_x > 0.0f))
		scale_x = 1.0f;
	if (!(scale_y > 0.0f))
		scale_y = 1.0f;
	GdkSnapshot *s = GDK_SNAPSHOT(snapshot);
	GskRenderNode *node = dtk_gsk_text_node_new_styled_scaled(
		text ? text : "", color, x + s->tx, y + s->ty, &style, scale_x,
		scale_y);
	group_add_node(current_group(s), node);
	gsk_render_node_unref(node);
}

gboolean dtk_text_measure_styled(int font_size, int font_weight,
				 gboolean font_italic, gboolean font_monospace,
				 const char *text, gssize len, int *width,
				 int *height)
{
	DtkTextStyle style = {
		.font_size = font_size > 0 ? font_size : 16,
		.font_weight = font_weight > 0 ? font_weight : 400,
		.font_italic = font_italic != FALSE,
		.font_monospace = font_monospace != FALSE,
	};
	if (width)
		*width = 0;
	if (height)
		*height = 0;
	return dtk_text_measure_style_len(&style, text, len, width, height,
					  NULL);
}

static void snapshot_style_with_family(DtkTextStyle *style, int font_size,
				       int font_weight, gboolean font_italic,
				       gboolean font_monospace, const char *font_family)
{
	style->font_size = font_size > 0 ? font_size : 16;
	style->font_weight = font_weight > 0 ? font_weight : 400;
	style->font_italic = font_italic != FALSE;
	style->font_monospace = font_monospace != FALSE;
	style->font_family[0] = '\0';
	if (font_family && *font_family)
		g_strlcpy(style->font_family, font_family, sizeof(style->font_family));
}

void dtk_snapshot_append_text_styled_family(GtkSnapshot *snapshot, const char *text,
					    const GdkRGBA *color, float x, float y,
					    int font_size, int font_weight,
					    gboolean font_italic, gboolean font_monospace,
					    const char *font_family)
{
	g_return_if_fail(GDK_IS_SNAPSHOT(snapshot));
	DtkTextStyle style;
	snapshot_style_with_family(&style, font_size, font_weight, font_italic,
				   font_monospace, font_family);
	GdkSnapshot *s = GDK_SNAPSHOT(snapshot);
	GskRenderNode *node = dtk_gsk_text_node_new_styled(text ? text : "", color,
							   x + s->tx, y + s->ty, &style);
	group_add_node(current_group(s), node);
	gsk_render_node_unref(node);
}

void dtk_snapshot_append_text_styled_family_scaled(GtkSnapshot *snapshot,
						   const char *text,
						   const GdkRGBA *color, float x, float y,
						   int font_size, int font_weight,
						   gboolean font_italic,
						   gboolean font_monospace,
						   const char *font_family,
						   float scale_x, float scale_y)
{
	g_return_if_fail(GDK_IS_SNAPSHOT(snapshot));
	DtkTextStyle style;
	snapshot_style_with_family(&style, font_size, font_weight, font_italic,
				   font_monospace, font_family);
	if (!(scale_x > 0.0f))
		scale_x = 1.0f;
	if (!(scale_y > 0.0f))
		scale_y = 1.0f;
	GdkSnapshot *s = GDK_SNAPSHOT(snapshot);
	GskRenderNode *node = dtk_gsk_text_node_new_styled_scaled(
		text ? text : "", color, x + s->tx, y + s->ty, &style, scale_x,
		scale_y);
	group_add_node(current_group(s), node);
	gsk_render_node_unref(node);
}

gboolean dtk_text_measure_styled_family(int font_size, int font_weight,
					gboolean font_italic, gboolean font_monospace,
					const char *font_family, const char *text,
					gssize len, int *width, int *height)
{
	DtkTextStyle style;
	snapshot_style_with_family(&style, font_size, font_weight, font_italic,
				   font_monospace, font_family);
	if (width)
		*width = 0;
	if (height)
		*height = 0;
	return dtk_text_measure_style_len(&style, text, len, width, height, NULL);
}

void gtk_snapshot_translate(GtkSnapshot *snapshot, const graphene_point_t *point)
{
	g_return_if_fail(GDK_IS_SNAPSHOT(snapshot));
	if (!point)
		return;
	GdkSnapshot *s = GDK_SNAPSHOT(snapshot);
	s->tx += point->x;
	s->ty += point->y;
}

void gtk_snapshot_transform(GtkSnapshot *snapshot, GskTransform *transform)
{
	g_return_if_fail(GDK_IS_SNAPSHOT(snapshot));
	if (!transform)
		return;
	float dx = 0.0f, dy = 0.0f;
	gsk_transform_to_translate(transform, &dx, &dy);
	GdkSnapshot *s = GDK_SNAPSHOT(snapshot);
	s->tx += dx;
	s->ty += dy;
}

void gtk_snapshot_scale(GtkSnapshot *snapshot, float sx, float sy)
{
	/* Scaling is not yet supported by the DTK snapshot rasterizer. */
	(void)snapshot;
	(void)sx;
	(void)sy;
}

void gtk_snapshot_rotate(GtkSnapshot *snapshot, float angle)
{
	(void)snapshot;
	(void)angle;
}

void gtk_snapshot_push_mask(GtkSnapshot *snapshot, GskMaskMode mask_mode)
{
	g_return_if_fail(GDK_IS_SNAPSHOT(snapshot));
	GdkSnapshot *s = GDK_SNAPSHOT(snapshot);
	snapshot_push_group(s, SNAP_MASK);
	SnapGroup *g = current_group(s);
	g->mask_mode = mask_mode;
	g->phase = 0;
}

void gtk_snapshot_push_cross_fade(GtkSnapshot *snapshot, double progress)
{
	g_return_if_fail(GDK_IS_SNAPSHOT(snapshot));
	GdkSnapshot *s = GDK_SNAPSHOT(snapshot);
	snapshot_push_group(s, SNAP_CROSS_FADE);
	SnapGroup *g = current_group(s);
	g->progress = (float)progress;
	g->phase = 0;
}

void gtk_snapshot_append_scaled_texture(GtkSnapshot *snapshot, GdkTexture *texture,
					GskScalingFilter filter,
					const graphene_rect_t *bounds)
{
	g_return_if_fail(GDK_IS_SNAPSHOT(snapshot));
	g_return_if_fail(GDK_IS_TEXTURE(texture));
	g_return_if_fail(bounds != NULL);
	(void)filter;
	GskRenderNode *node = gsk_texture_node_new(texture, bounds);
	if (node) {
		gtk_snapshot_append_node(snapshot, node);
		gsk_render_node_unref(node);
	}
}

void gtk_snapshot_append_inset_shadow(GtkSnapshot *snapshot, const GskRoundedRect *outline,
				      const GdkRGBA *color, float dx, float dy, float spread,
				      float blur_radius)
{
	g_return_if_fail(GDK_IS_SNAPSHOT(snapshot));
	g_return_if_fail(outline != NULL);
	g_return_if_fail(color != NULL);
	(void)dx; (void)dy; (void)spread; (void)blur_radius;
	/* Approximation: draw a subtle rounded outline fill around the box edge. */
	GdkRGBA c = *color;
	if (c.alpha <= 0.0f)
		return;
	/* DTK has no dedicated shadow node; a no-op is preferable to tinting the
	 * whole widget with the shadow color. */
}

void gtk_snapshot_append_outset_shadow(GtkSnapshot *snapshot, const GskRoundedRect *outline,
				       const GdkRGBA *color, float dx, float dy, float spread,
				       float blur_radius)
{
	g_return_if_fail(GDK_IS_SNAPSHOT(snapshot));
	g_return_if_fail(outline != NULL);
	g_return_if_fail(color != NULL);
	(void)outline; (void)color; (void)dx; (void)dy; (void)spread; (void)blur_radius;
}

void gtk_snapshot_transform_matrix(GtkSnapshot *snapshot, const graphene_matrix_t *matrix)
{
	g_return_if_fail(GDK_IS_SNAPSHOT(snapshot));
	if (!matrix)
		return;
	/* Apply the translation component when present; full matrix support is
	 * deferred until the snapshot records affine transforms. */
	GskTransform *t = gsk_transform_matrix(NULL, matrix);
	if (!t)
		return;
	float dx = 0.0f, dy = 0.0f;
	gsk_transform_to_translate(t, &dx, &dy);
	gsk_transform_unref(t);
	GdkSnapshot *s = GDK_SNAPSHOT(snapshot);
	s->tx += dx;
	s->ty += dy;
}

/* ------------------------------------------------------------------ */
/* Snapshot-backed paintable                                           */
/* ------------------------------------------------------------------ */

typedef struct {
	GObject parent_instance;
	GskRenderNode *node;
	int width;
	int height;
} DtkSnapshotPaintable;

typedef struct {
	GObjectClass parent_class;
} DtkSnapshotPaintableClass;

#define DTK_TYPE_SNAPSHOT_PAINTABLE (dtk_snapshot_paintable_get_type())
static GType dtk_snapshot_paintable_get_type(void);

static void dtk_snapshot_paintable_finalize(GObject *object)
{
	DtkSnapshotPaintable *self = (DtkSnapshotPaintable *)object;
	g_clear_pointer(&self->node, gsk_render_node_unref);
	G_OBJECT_CLASS(g_type_class_peek_parent(g_type_class_peek(DTK_TYPE_SNAPSHOT_PAINTABLE)))->finalize(object);
}

static void dtk_snapshot_paintable_class_init(DtkSnapshotPaintableClass *klass)
{
	G_OBJECT_CLASS(klass)->finalize = dtk_snapshot_paintable_finalize;
}

static void dtk_snapshot_paintable_init(DtkSnapshotPaintable *self)
{
	self->node = NULL;
	self->width = 0;
	self->height = 0;
}

static void dtk_snapshot_paintable_snapshot(GdkPaintable *paintable, GdkSnapshot *snapshot,
					    double width, double height)
{
	(void)width;
	(void)height;
	DtkSnapshotPaintable *self = (DtkSnapshotPaintable *)paintable;
	if (self->node)
		gtk_snapshot_append_node((GtkSnapshot *)snapshot, self->node);
}

static int dtk_snapshot_paintable_get_width(GdkPaintable *paintable)
{
	return ((DtkSnapshotPaintable *)paintable)->width;
}

static int dtk_snapshot_paintable_get_height(GdkPaintable *paintable)
{
	return ((DtkSnapshotPaintable *)paintable)->height;
}

static GdkPaintableFlags dtk_snapshot_paintable_get_flags(GdkPaintable *paintable)
{
	(void)paintable;
	return GDK_PAINTABLE_STATIC_SIZE | GDK_PAINTABLE_STATIC_CONTENTS;
}

static void dtk_snapshot_paintable_gdk_init(GdkPaintableInterface *iface)
{
	iface->snapshot = dtk_snapshot_paintable_snapshot;
	iface->get_intrinsic_width = dtk_snapshot_paintable_get_width;
	iface->get_intrinsic_height = dtk_snapshot_paintable_get_height;
	iface->get_flags = dtk_snapshot_paintable_get_flags;
}

static GType dtk_snapshot_paintable_get_type(void)
{
	static gsize id;
	if (g_once_init_enter(&id)) {
		GType t = g_type_register_static_simple(G_TYPE_OBJECT,
						       "DtkSnapshotPaintable",
						       sizeof(DtkSnapshotPaintableClass),
						       (GClassInitFunc)(void (*)(void))dtk_snapshot_paintable_class_init,
						       sizeof(DtkSnapshotPaintable),
						       (GInstanceInitFunc)(void (*)(void))dtk_snapshot_paintable_init, 0);
		if (t) {
			static const GInterfaceInfo info = {
				(GInterfaceInitFunc)(void (*)(void))dtk_snapshot_paintable_gdk_init,
				NULL, NULL
			};
			g_type_add_interface_static(t, GDK_TYPE_PAINTABLE, &info);
		}
		g_once_init_leave(&id, (gsize)t);
	}
	return (GType)id;
}

static GdkPaintable *dtk_snapshot_make_paintable(GskRenderNode *node, const graphene_size_t *size)
{
	DtkSnapshotPaintable *self = g_object_new(DTK_TYPE_SNAPSHOT_PAINTABLE, NULL);
	self->node = node;
	self->width = size ? (int)(size->width + 0.5f) : 0;
	self->height = size ? (int)(size->height + 0.5f) : 0;
	return (GdkPaintable *)self;
}

GdkPaintable *gtk_snapshot_free_to_paintable(GtkSnapshot *snapshot, const graphene_size_t *size)
{
	g_return_val_if_fail(GDK_IS_SNAPSHOT(snapshot), NULL);
	GskRenderNode *node = gtk_snapshot_free_to_node(snapshot);
	return dtk_snapshot_make_paintable(node, size);
}

GdkPaintable *gtk_snapshot_to_paintable(GtkSnapshot *snapshot, const graphene_size_t *size)
{
	g_return_val_if_fail(GDK_IS_SNAPSHOT(snapshot), NULL);
	GskRenderNode *node = gtk_snapshot_to_node(snapshot);
	return dtk_snapshot_make_paintable(node, size);
}
