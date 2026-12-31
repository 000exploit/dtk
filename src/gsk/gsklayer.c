/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * Reusable offscreen layer surfaces and the internal layer render node used
 * by animated widget transitions.  Layers own a premultiplied ARGB surface
 * that is rendered once by the widget and composited per frame with
 * translate/scale/opacity via the paint layer's specialized kernels.
 */
#include "gsk-private.h"

DtkLayer *dtk_layer_new(void)
{
	DtkLayer *layer = g_new0(DtkLayer, 1);
	layer->ref_count = 1;
	return layer;
}

DtkLayer *dtk_layer_ref(DtkLayer *layer)
{
	if (layer)
		layer->ref_count++;
	return layer;
}

void dtk_layer_unref(DtkLayer *layer)
{
	if (!layer)
		return;
	if (--layer->ref_count <= 0) {
		dtk_layer_drop_surface(layer);
		g_free(layer);
	}
}

DtkPaintSurface *dtk_layer_begin_write(DtkLayer *layer, int width, int height)
{
	g_return_val_if_fail(layer != NULL, NULL);
	if (width <= 0 || height <= 0)
		return NULL;
	if (!layer->surface || layer->width != width || layer->height != height) {
		dtk_layer_drop_surface(layer);
		layer->surface = dtk_paint_surface_new(width, height, DTK_PAINT_ARGB8888);
		if (!layer->surface)
			return NULL;
		layer->width = width;
		layer->height = height;
	}
	dtk_paint_surface_clear(layer->surface, 0);
	return layer->surface;
}

DtkPaintSurface *dtk_layer_get_surface(DtkLayer *layer)
{
	return layer ? layer->surface : NULL;
}

void dtk_layer_drop_surface(DtkLayer *layer)
{
	if (!layer)
		return;
	if (layer->surface) {
		dtk_paint_surface_free(layer->surface);
		layer->surface = NULL;
	}
	layer->width = 0;
	layer->height = 0;
}

GskRenderNode *dtk_gsk_layer_node_new(DtkLayer *layer, float x, float y, float sx, float sy,
				      float opacity)
{
	g_return_val_if_fail(layer != NULL, NULL);
	DtkPaintSurface *surface = layer->surface;
	if (!surface || surface->width <= 0 || surface->height <= 0)
		return NULL;
	if (opacity <= 0.0f || sx <= 0.0f || sy <= 0.0f)
		return NULL;
	float w = (float)surface->width * sx;
	float h = (float)surface->height * sy;
	if (w < 0.0f) {
		x += w;
		w = -w;
	}
	if (h < 0.0f) {
		y += h;
		h = -h;
	}
	graphene_rect_t bounds = GRAPHENE_RECT_INIT(x, y, w, h);
	GskRenderNode *node = dtk_gsk_node_alloc(DTK_GSK_LAYER_NODE, &bounds);
	node->u.layer.layer = dtk_layer_ref(layer);
	node->u.layer.x = x;
	node->u.layer.y = y;
	node->u.layer.sx = sx;
	node->u.layer.sy = sy;
	node->u.layer.opacity = opacity > 1.0f ? 1.0f : opacity;
	return node;
}

GskRenderNode *dtk_gsk_layer_slice_node_new(DtkLayer *layer, int src_x, int src_y,
					    int src_w, int src_h, float x, float y,
					    float w, float h)
{
	g_return_val_if_fail(layer != NULL, NULL);
	DtkPaintSurface *surface = layer->surface;
	if (!surface || src_w <= 0 || src_h <= 0 || w <= 0.0f || h <= 0.0f)
		return NULL;
	if (src_x < 0 || src_y < 0 || src_x + src_w > surface->width ||
	    src_y + src_h > surface->height)
		return NULL;
	graphene_rect_t bounds = GRAPHENE_RECT_INIT(x, y, w, h);
	GskRenderNode *node = dtk_gsk_node_alloc(DTK_GSK_LAYER_SLICE_NODE, &bounds);
	node->u.layer_slice.layer = dtk_layer_ref(layer);
	node->u.layer_slice.src_x = src_x;
	node->u.layer_slice.src_y = src_y;
	node->u.layer_slice.src_w = src_w;
	node->u.layer_slice.src_h = src_h;
	node->u.layer_slice.x = x;
	node->u.layer_slice.y = y;
	node->u.layer_slice.w = w;
	node->u.layer_slice.h = h;
	return node;
}
