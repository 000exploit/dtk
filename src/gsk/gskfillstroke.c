/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK GSK fill and stroke render nodes: constructors, bounds and getters.
 * CPU drawing is performed by gskraster.c through the shared private hooks.
 */
#include "gsk-private.h"

#include <math.h>

static graphene_rect_t rect_intersection(const graphene_rect_t *a, const graphene_rect_t *b)
{
	float x0 = dtk_max_f(a->origin.x, b->origin.x);
	float y0 = dtk_max_f(a->origin.y, b->origin.y);
	float x1 = dtk_min_f(a->origin.x + a->size.width, b->origin.x + b->size.width);
	float y1 = dtk_min_f(a->origin.y + a->size.height, b->origin.y + b->size.height);
	if (x1 <= x0 || y1 <= y0)
		return GRAPHENE_RECT_INIT(0, 0, 0, 0);
	return GRAPHENE_RECT_INIT(x0, y0, x1 - x0, y1 - y0);
}

GType gsk_fill_node_get_type(void)
{
	return gsk_render_node_get_type();
}

GskRenderNode *gsk_fill_node_new(GskRenderNode *child, GskPath *path, GskFillRule fill_rule)
{
	g_return_val_if_fail(child != NULL, NULL);
	g_return_val_if_fail(path != NULL, NULL);
	graphene_rect_t path_bounds;
	graphene_rect_t bounds = GRAPHENE_RECT_INIT(0, 0, 0, 0);
	if (gsk_path_get_bounds(path, &path_bounds))
		bounds = rect_intersection(&path_bounds, &child->bounds);
	GskRenderNode *node = dtk_gsk_node_alloc(GSK_FILL_NODE, &bounds);
	node->u.fill.child = gsk_render_node_ref(child);
	node->u.fill.path = gsk_path_ref(path);
	node->u.fill.fill_rule = fill_rule == GSK_FILL_RULE_EVEN_ODD ?
		GSK_FILL_RULE_EVEN_ODD : GSK_FILL_RULE_WINDING;
	return node;
}

GskRenderNode *gsk_fill_node_get_child(const GskRenderNode *node)
{
	if (!node || node->type != GSK_FILL_NODE)
		return NULL;
	return node->u.fill.child;
}

GskPath *gsk_fill_node_get_path(const GskRenderNode *node)
{
	if (!node || node->type != GSK_FILL_NODE)
		return NULL;
	return node->u.fill.path;
}

GskFillRule gsk_fill_node_get_fill_rule(const GskRenderNode *node)
{
	if (!node || node->type != GSK_FILL_NODE)
		return GSK_FILL_RULE_WINDING;
	return node->u.fill.fill_rule;
}

GType gsk_stroke_node_get_type(void)
{
	return gsk_render_node_get_type();
}

GskRenderNode *gsk_stroke_node_new(GskRenderNode *child, GskPath *path,
				   const GskStroke *stroke)
{
	g_return_val_if_fail(child != NULL, NULL);
	g_return_val_if_fail(path != NULL, NULL);
	g_return_val_if_fail(stroke != NULL, NULL);
	graphene_rect_t stroke_bounds;
	graphene_rect_t bounds = GRAPHENE_RECT_INIT(0, 0, 0, 0);
	if (gsk_path_get_stroke_bounds(path, stroke, &stroke_bounds))
		bounds = rect_intersection(&stroke_bounds, &child->bounds);
	GskRenderNode *node = dtk_gsk_node_alloc(GSK_STROKE_NODE, &bounds);
	node->u.stroke.child = gsk_render_node_ref(child);
	node->u.stroke.path = gsk_path_ref(path);
	node->u.stroke.stroke = gsk_stroke_copy(stroke);
	return node;
}

GskRenderNode *gsk_stroke_node_get_child(const GskRenderNode *node)
{
	if (!node || node->type != GSK_STROKE_NODE)
		return NULL;
	return node->u.stroke.child;
}

GskPath *gsk_stroke_node_get_path(const GskRenderNode *node)
{
	if (!node || node->type != GSK_STROKE_NODE)
		return NULL;
	return node->u.stroke.path;
}

const GskStroke *gsk_stroke_node_get_stroke(const GskRenderNode *node)
{
	if (!node || node->type != GSK_STROKE_NODE)
		return NULL;
	return node->u.stroke.stroke;
}

void dtk_gsk_draw_fill_node(GskRenderNode *node, DtkPaintCanvas *canvas)
{
	if (!node || node->type != GSK_FILL_NODE)
		return;
	if (node->bounds.size.width <= 0.0f || node->bounds.size.height <= 0.0f)
		return;
	dtk_gsk_rasterize_fill(node->u.fill.path, node->u.fill.fill_rule,
			       node->u.fill.child, canvas, &node->bounds);
}

void dtk_gsk_draw_stroke_node(GskRenderNode *node, DtkPaintCanvas *canvas)
{
	if (!node || node->type != GSK_STROKE_NODE)
		return;
	if (node->bounds.size.width <= 0.0f || node->bounds.size.height <= 0.0f)
		return;
	dtk_gsk_rasterize_stroke(node->u.stroke.path, node->u.stroke.stroke,
				 node->u.stroke.child, canvas, &node->bounds);
}

GskRectSnap gsk_rect_snap_new(GskSnapDirection top, GskSnapDirection right,
			      GskSnapDirection bottom, GskSnapDirection left)
{
	return (GskRectSnap)GSK_RECT_SNAP_INIT((unsigned)top, (unsigned)right,
					       (unsigned)bottom, (unsigned)left);
}

GskSnapDirection gsk_rect_snap_get_direction(GskRectSnap snap, GskSide side)
{
	unsigned shift = (unsigned)side * 8u;
	return (GskSnapDirection)((snap >> shift) & 0xffu);
}
