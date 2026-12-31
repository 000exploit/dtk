/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK GSK render nodes, rounded rectangles, minimal transforms and the
 * CPU draw traversal used by the renderer.
 */
#include "gsk-private.h"

#include <float.h>
#include <math.h>
#include <string.h>

/* ------------------------------------------------------------------ */
/* Color helpers                                                       */
/* ------------------------------------------------------------------ */

static inline guint8 unit_to_u8(float v)
{
	if (v <= 0.0f)
		return 0;
	if (v >= 1.0f)
		return 255;
	return (guint8)lrintf(v * 255.0f);
}

guint32 dtk_rgba_to_argb_with_alpha(const GdkRGBA *rgba, float alpha)
{
	if (!rgba)
		return 0;
	return dtk_argb(unit_to_u8(rgba->alpha * alpha), unit_to_u8(rgba->red),
			unit_to_u8(rgba->green), unit_to_u8(rgba->blue));
}

guint32 dtk_rgba_to_argb(const GdkRGBA *rgba)
{
	return dtk_rgba_to_argb_with_alpha(rgba, 1.0f);
}

GdkRGBA dtk_rgba_from_argb(guint32 argb)
{
	return (GdkRGBA){ (float)dtk_argb_r(argb) / 255.0f, (float)dtk_argb_g(argb) / 255.0f,
			  (float)dtk_argb_b(argb) / 255.0f, (float)dtk_argb_a(argb) / 255.0f };
}

/* ------------------------------------------------------------------ */
/* Rounded rectangle helpers                                           */
/* ------------------------------------------------------------------ */

GskRoundedRect *gsk_rounded_rect_init(GskRoundedRect *self, const graphene_rect_t *bounds,
				      const graphene_size_t *top_left,
				      const graphene_size_t *top_right,
				      const graphene_size_t *bottom_right,
				      const graphene_size_t *bottom_left)
{
	g_return_val_if_fail(self != NULL, NULL);
	if (bounds)
		self->bounds = *bounds;
	else
		self->bounds = GRAPHENE_RECT_INIT(0, 0, 0, 0);
	self->corner[0] = top_left ? *top_left : GRAPHENE_SIZE_INIT(0, 0);
	self->corner[1] = top_right ? *top_right : GRAPHENE_SIZE_INIT(0, 0);
	self->corner[2] = bottom_right ? *bottom_right : GRAPHENE_SIZE_INIT(0, 0);
	self->corner[3] = bottom_left ? *bottom_left : GRAPHENE_SIZE_INIT(0, 0);
	return self;
}

GskRoundedRect *gsk_rounded_rect_init_from_rect(GskRoundedRect *self,
						const graphene_rect_t *bounds, float radius)
{
	graphene_size_t c = GRAPHENE_SIZE_INIT(radius, radius);
	return gsk_rounded_rect_init(self, bounds, &c, &c, &c, &c);
}

GskRoundedRect *gsk_rounded_rect_normalize(GskRoundedRect *self)
{
	if (!self)
		return NULL;
	if (self->bounds.size.width < 0) {
		self->bounds.origin.x += self->bounds.size.width;
		self->bounds.size.width = -self->bounds.size.width;
	}
	if (self->bounds.size.height < 0) {
		self->bounds.origin.y += self->bounds.size.height;
		self->bounds.size.height = -self->bounds.size.height;
	}
	return self;
}

GskRoundedRect *gsk_rounded_rect_offset(GskRoundedRect *self, float dx, float dy)
{
	if (!self)
		return NULL;
	self->bounds.origin.x += dx;
	self->bounds.origin.y += dy;
	return self;
}

GskRoundedRect *gsk_rounded_rect_shrink(GskRoundedRect *self, float top, float right,
					float bottom, float left)
{
	if (!self)
		return NULL;
	self->bounds.origin.x += left;
	self->bounds.origin.y += top;
	self->bounds.size.width -= left + right;
	self->bounds.size.height -= top + bottom;
	if (self->bounds.size.width < 0)
		self->bounds.size.width = 0;
	if (self->bounds.size.height < 0)
		self->bounds.size.height = 0;
	for (int i = 0; i < 4; i++) {
		self->corner[i].width = dtk_max_f(0.0f, self->corner[i].width -
							    (i == 0 || i == 3 ? left : right));
		self->corner[i].height = dtk_max_f(0.0f, self->corner[i].height -
							    (i < 2 ? top : bottom));
	}
	return self;
}

gboolean gsk_rounded_rect_is_empty(const GskRoundedRect *self)
{
	return !self || self->bounds.size.width <= 0 || self->bounds.size.height <= 0;
}

gboolean gsk_rounded_rect_contains_point(const GskRoundedRect *self, const graphene_point_t *point)
{
	if (!self || !point || gsk_rounded_rect_is_empty(self))
		return FALSE;
	const graphene_rect_t *b = &self->bounds;
	if (point->x < b->origin.x || point->y < b->origin.y ||
	    point->x >= b->origin.x + b->size.width ||
	    point->y >= b->origin.y + b->size.height)
		return FALSE;
	/* Check the four corner quadrants analytically. */
	float r = self->corner[0].width;
	float left = b->origin.x, top = b->origin.y;
	float right = left + b->size.width, bottom = top + b->size.height;
	if (r > 0 && point->x < left + r && point->y < top + r) {
		float dx = point->x - (left + r), dy = point->y - (top + r);
		return dx * dx + dy * dy <= r * r;
	}
	if (self->corner[1].width > 0 && point->x > right - self->corner[1].width &&
	    point->y < top + self->corner[1].height) {
		float rr = self->corner[1].width;
		float dx = point->x - (right - rr), dy = point->y - (top + rr);
		return dx * dx + dy * dy <= rr * rr;
	}
	if (self->corner[2].width > 0 && point->x > right - self->corner[2].width &&
	    point->y > bottom - self->corner[2].height) {
		float rr = self->corner[2].width;
		float dx = point->x - (right - rr), dy = point->y - (bottom - rr);
		return dx * dx + dy * dy <= rr * rr;
	}
	if (self->corner[3].width > 0 && point->x < left + self->corner[3].width &&
	    point->y > bottom - self->corner[3].height) {
		float rr = self->corner[3].width;
		float dx = point->x - (left + rr), dy = point->y - (bottom - rr);
		return dx * dx + dy * dy <= rr * rr;
	}
	return TRUE;
}

gboolean gsk_rounded_rect_intersects_rect(const GskRoundedRect *self, const graphene_rect_t *rect)
{
	if (!self || !rect || gsk_rounded_rect_is_empty(self))
		return FALSE;
	const graphene_rect_t *b = &self->bounds;
	if (b->origin.x >= rect->origin.x + rect->size.width ||
	    rect->origin.x >= b->origin.x + b->size.width ||
	    b->origin.y >= rect->origin.y + rect->size.height ||
	    rect->origin.y >= b->origin.y + b->size.height)
		return FALSE;
	return TRUE;
}

/* ------------------------------------------------------------------ */
/* Transform                                                           */
/* ------------------------------------------------------------------ */

static gpointer transform_boxed_copy(gpointer p)
{
	return gsk_transform_ref(p);
}

static void transform_boxed_free(gpointer p)
{
	gsk_transform_unref(p);
}

GType gsk_transform_get_type(void)
{
	static gsize id;
	if (g_once_init_enter(&id)) {
		GType t = g_boxed_type_register_static("GskTransform", transform_boxed_copy,
						       transform_boxed_free);
		g_once_init_leave(&id, t);
	}
	return (GType)id;
}

gboolean dtk_gsk_transform_to_translation(GskTransform *self, float *dx, float *dy);

static GskTransform *transform_alloc(void)
{
	GskTransform *t = g_new0(GskTransform, 1);
	t->ref_count = 1;
	t->xx = 1.0f;
	t->yy = 1.0f;
	return t;
}

GskTransform *gsk_transform_ref(GskTransform *self)
{
	if (self)
		self->ref_count++;
	return self;
}

void gsk_transform_unref(GskTransform *self)
{
	if (!self)
		return;
	if (--self->ref_count <= 0)
		g_free(self);
}

/* Consume @next: returns @next modified in place (or a fresh identity). */
static GskTransform *transform_take(GskTransform *next)
{
	return next ? next : transform_alloc();
}

/* Compose @next with an operation applied before it (upstream GskTransform
 * chain semantics: result = next * op, column-vector convention). */
static void transform_apply_op(GskTransform *t, float oxx, float oyx, float oxy,
			       float oyy, float odx, float ody)
{
	float nxx = t->xx * oxx + t->xy * oyx;
	float nyx = t->yx * oxx + t->yy * oyx;
	float nxy = t->xx * oxy + t->xy * oyy;
	float nyy = t->yx * oxy + t->yy * oyy;
	float ndx = t->xx * odx + t->xy * ody + t->dx;
	float ndy = t->yx * odx + t->yy * ody + t->dy;
	t->xx = nxx;
	t->yx = nyx;
	t->xy = nxy;
	t->yy = nyy;
	t->dx = ndx;
	t->dy = ndy;
}

GskTransform *gsk_transform_new(void)
{
	GskTransform *t = transform_alloc();
	t->xx = 1.0f;
	t->yy = 1.0f;
	return t;
}

GskTransform *gsk_transform_translate(GskTransform *next, const graphene_point_t *point)
{
	GskTransform *t = transform_take(next);
	if (point)
		transform_apply_op(t, 1.0f, 0.0f, 0.0f, 1.0f, point->x, point->y);
	return t;
}

GskTransform *gsk_transform_translate_2d(GskTransform *next, float dx, float dy)
{
	graphene_point_t p = GRAPHENE_POINT_INIT(dx, dy);
	return gsk_transform_translate(next, &p);
}

GskTransform *gsk_transform_scale(GskTransform *next, float sx, float sy)
{
	GskTransform *t = transform_take(next);
	transform_apply_op(t, sx, 0.0f, 0.0f, sy, 0.0f, 0.0f);
	return t;
}

GskTransform *gsk_transform_rotate(GskTransform *next, float angle)
{
	GskTransform *t = transform_take(next);
	double rad = (double)angle * (3.14159265358979323846 / 180.0);
	float c = (float)cos(rad), s = (float)sin(rad);
	transform_apply_op(t, c, s, -s, c, 0.0f, 0.0f);
	return t;
}

GskTransform *gsk_transform_skew(GskTransform *next, float skew_x, float skew_y)
{
	GskTransform *t = transform_take(next);
	double rx = (double)skew_x * (3.14159265358979323846 / 180.0);
	double ry = (double)skew_y * (3.14159265358979323846 / 180.0);
	transform_apply_op(t, 1.0f, (float)tan(ry), (float)tan(rx), 1.0f, 0.0f, 0.0f);
	return t;
}

GskTransform *gsk_transform_matrix_2d(GskTransform *next, float xx, float yx, float xy,
				      float yy, float dx, float dy)
{
	GskTransform *t = transform_take(next);
	transform_apply_op(t, xx, yx, xy, yy, dx, dy);
	return t;
}

GskTransform *gsk_transform_matrix(GskTransform *next, const graphene_matrix_t *matrix)
{
	g_return_val_if_fail(matrix != NULL, next);
	return gsk_transform_matrix_2d(next, matrix->value[0], matrix->value[1],
				       matrix->value[4], matrix->value[5],
				       matrix->value[12], matrix->value[13]);
}

GskTransformCategory gsk_transform_get_category(GskTransform *self)
{
	if (!self)
		return GSK_TRANSFORM_CATEGORY_IDENTITY;
	gboolean identity_linear = fabsf(self->xx - 1.0f) < 1e-6f &&
				   fabsf(self->yy - 1.0f) < 1e-6f &&
				   fabsf(self->xy) < 1e-6f && fabsf(self->yx) < 1e-6f;
	if (identity_linear && fabsf(self->dx) < 1e-6f && fabsf(self->dy) < 1e-6f)
		return GSK_TRANSFORM_CATEGORY_IDENTITY;
	if (identity_linear)
		return GSK_TRANSFORM_CATEGORY_2D_TRANSLATE;
	/* Axis-aligned affine (only scale/dihedral) vs general 2D rotation/skew. */
	if (fabsf(self->xy) < 1e-6f && fabsf(self->yx) < 1e-6f)
		return GSK_TRANSFORM_CATEGORY_2D_AFFINE;
	return GSK_TRANSFORM_CATEGORY_2D;
}

void gsk_transform_to_translate(GskTransform *self, float *dx, float *dy)
{
	gboolean pure = dtk_gsk_transform_to_translation(self, dx, dy);
	(void)pure;
}

gboolean gsk_transform_to_2d(GskTransform *self, float *out_xx, float *out_yx, float *out_xy,
			     float *out_yy, float *out_dx, float *out_dy)
{
	if (out_xx)
		*out_xx = self ? self->xx : 1.0f;
	if (out_yx)
		*out_yx = self ? self->yx : 0.0f;
	if (out_xy)
		*out_xy = self ? self->xy : 0.0f;
	if (out_yy)
		*out_yy = self ? self->yy : 1.0f;
	if (out_dx)
		*out_dx = self ? self->dx : 0.0f;
	if (out_dy)
		*out_dy = self ? self->dy : 0.0f;
	return TRUE;
}

void gsk_transform_transform_point(GskTransform *self, const graphene_point_t *point,
				   graphene_point_t *out_point)
{
	if (!point || !out_point)
		return;
	float x = point->x, y = point->y;
	if (self) {
		float ox = self->xx * x + self->xy * y + self->dx;
		float oy = self->yx * x + self->yy * y + self->dy;
		x = ox;
		y = oy;
	}
	*out_point = GRAPHENE_POINT_INIT(x, y);
}

gboolean dtk_gsk_transform_to_translation(GskTransform *self, float *dx, float *dy)
{
	if (!self) {
		if (dx)
			*dx = 0.0f;
		if (dy)
			*dy = 0.0f;
		return TRUE;
	}
	if (fabsf(self->xx - 1.0f) > 1e-6f || fabsf(self->yy - 1.0f) > 1e-6f ||
	    fabsf(self->xy) > 1e-6f || fabsf(self->yx) > 1e-6f) {
		if (dx)
			*dx = 0.0f;
		if (dy)
			*dy = 0.0f;
		return FALSE;
	}
	if (dx)
		*dx = self->dx;
	if (dy)
		*dy = self->dy;
	return TRUE;
}

/* ------------------------------------------------------------------ */
/* Render nodes                                                        */
/* ------------------------------------------------------------------ */

static gpointer render_node_boxed_copy(gpointer p)
{
	return gsk_render_node_ref(p);
}

static void render_node_boxed_free(gpointer p)
{
	gsk_render_node_unref(p);
}

GType gsk_render_node_get_type(void)
{
	static gsize id;
	if (g_once_init_enter(&id)) {
		GType t = g_boxed_type_register_static("GskRenderNode",
						       render_node_boxed_copy,
						       render_node_boxed_free);
		g_once_init_leave(&id, t);
	}
	return (GType)id;
}

GskRenderNode *dtk_gsk_node_alloc(GskRenderNodeType type, const graphene_rect_t *bounds)
{
	GskRenderNode *node = g_new0(GskRenderNode, 1);
	node->ref_count = 1;
	node->type = type;
	if (bounds)
		node->bounds = *bounds;
	return node;
}

GskRenderNode *gsk_render_node_ref(GskRenderNode *node)
{
	if (node)
		node->ref_count++;
	return node;
}

void gsk_render_node_unref(GskRenderNode *node)
{
	if (!node)
		return;
	if (--node->ref_count > 0)
		return;
	if (node->type == DTK_GSK_LAYER_NODE) {
		dtk_layer_unref(node->u.layer.layer);
		g_free(node);
		return;
	}
	if (node->type == DTK_GSK_LAYER_SLICE_NODE) {
		dtk_layer_unref(node->u.layer_slice.layer);
		g_free(node);
		return;
	}
	switch (node->type) {
	case GSK_CONTAINER_NODE:
		for (guint i = 0; i < node->u.container.n_children; i++)
			gsk_render_node_unref(node->u.container.children[i]);
		g_free(node->u.container.children);
		break;
	case GSK_CLIP_NODE:
		gsk_render_node_unref(node->u.clip.child);
		break;
	case GSK_ROUNDED_CLIP_NODE:
		gsk_render_node_unref(node->u.rounded_clip.child);
		break;
	case GSK_TRANSFORM_NODE:
		gsk_render_node_unref(node->u.transform.child);
		gsk_transform_unref(node->u.transform.transform);
		break;
	case GSK_OPACITY_NODE:
		gsk_render_node_unref(node->u.opacity.child);
		break;
	case GSK_TEXT_NODE:
		g_free(node->u.text.text);
		break;
	case GSK_TEXTURE_NODE:
		if (node->u.texture.texture)
			g_object_unref(node->u.texture.texture);
		break;
	case GSK_FILL_NODE:
		gsk_render_node_unref(node->u.fill.child);
		gsk_path_unref(node->u.fill.path);
		break;
	case GSK_STROKE_NODE:
		gsk_render_node_unref(node->u.stroke.child);
		gsk_path_unref(node->u.stroke.path);
		gsk_stroke_free(node->u.stroke.stroke);
		break;
	case GSK_LINEAR_GRADIENT_NODE:
	case GSK_REPEATING_LINEAR_GRADIENT_NODE:
		g_free(node->u.linear.stops);
		break;
	case GSK_RADIAL_GRADIENT_NODE:
	case GSK_REPEATING_RADIAL_GRADIENT_NODE:
		g_free(node->u.radial.stops);
		break;
	case GSK_CONIC_GRADIENT_NODE:
		g_free(node->u.conic.stops);
		break;
	default:
		break;
	}
	g_free(node);
}

GskRenderNodeType gsk_render_node_get_node_type(const GskRenderNode *node)
{
	return node ? node->type : GSK_NOT_A_RENDER_NODE;
}

void gsk_render_node_get_bounds(GskRenderNode *node, graphene_rect_t *bounds)
{
	g_return_if_fail(bounds != NULL);
	if (node)
		*bounds = node->bounds;
	else
		*bounds = GRAPHENE_RECT_INIT(0, 0, 0, 0);
}

GskRenderNode **gsk_render_node_get_children(GskRenderNode *self, gsize *n_children)
{
	if (n_children)
		*n_children = 0;
	if (!self)
		return NULL;
	if (self->type == GSK_FILL_NODE || self->type == GSK_STROKE_NODE) {
		GskRenderNode *child = self->type == GSK_FILL_NODE ?
			self->u.fill.child : self->u.stroke.child;
		if (!child)
			return NULL;
		GskRenderNode **children = g_new(GskRenderNode *, 1);
		children[0] = gsk_render_node_ref(child);
		if (n_children)
			*n_children = 1;
		return children;
	}
	if (self->type != GSK_CONTAINER_NODE || self->u.container.n_children == 0)
		return NULL;
	guint n = self->u.container.n_children;
	GskRenderNode **children = g_new(GskRenderNode *, n);
	for (guint i = 0; i < n; i++)
		children[i] = gsk_render_node_ref(self->u.container.children[i]);
	if (n_children)
		*n_children = n;
	return children;
}

gboolean gsk_render_node_get_opaque_rect(GskRenderNode *self, graphene_rect_t *out_opaque)
{
	if (!self)
		return FALSE;
	if (self->type == GSK_COLOR_NODE && self->u.color.color.alpha >= 1.0f) {
		if (out_opaque)
			*out_opaque = self->bounds;
		return TRUE;
	}
	if (self->type == GSK_OPACITY_NODE && self->u.opacity.opacity >= 1.0f)
		return gsk_render_node_get_opaque_rect(self->u.opacity.child, out_opaque);
	if (self->type == GSK_TRANSFORM_NODE &&
	    gsk_transform_get_category(self->u.transform.transform) ==
		    GSK_TRANSFORM_CATEGORY_IDENTITY)
		return gsk_render_node_get_opaque_rect(self->u.transform.child, out_opaque);
	return FALSE;
}

GBytes *gsk_render_node_serialize(GskRenderNode *node)
{
	(void)node;
	return NULL; /* serialization not implemented in this milestone */
}

gboolean gsk_render_node_write_to_file(GskRenderNode *node, const char *filename, GError **error)
{
	(void)node;
	(void)filename;
	g_set_error(error, G_FILE_ERROR, G_FILE_ERROR_FAILED,
		    "GSK render node serialization is not implemented");
	return FALSE;
}

static graphene_rect_t rect_union(const graphene_rect_t *a, const graphene_rect_t *b)
{
	float x1 = dtk_min_f(a->origin.x, b->origin.x);
	float y1 = dtk_min_f(a->origin.y, b->origin.y);
	float x2 = dtk_max_f(a->origin.x + a->size.width, b->origin.x + b->size.width);
	float y2 = dtk_max_f(a->origin.y + a->size.height, b->origin.y + b->size.height);
	return GRAPHENE_RECT_INIT(x1, y1, x2 - x1, y2 - y1);
}

/* Public node constructors. All borrow child/children references. */

GskRenderNode *gsk_color_node_new(const GdkRGBA *rgba, const graphene_rect_t *bounds)
{
	g_return_val_if_fail(rgba != NULL, NULL);
	g_return_val_if_fail(bounds != NULL, NULL);
	GskRenderNode *node = dtk_gsk_node_alloc(GSK_COLOR_NODE, bounds);
	node->u.color.color = *rgba;
	return node;
}

const GdkRGBA *gsk_color_node_get_color(const GskRenderNode *node)
{
	if (!node || node->type != GSK_COLOR_NODE)
		return NULL;
	return &node->u.color.color;
}

GskRenderNode *gsk_container_node_new(GskRenderNode **children, guint n_children)
{
	GskRenderNode *node = dtk_gsk_node_alloc(GSK_CONTAINER_NODE, NULL);
	if (n_children > 0) {
		node->u.container.children = g_new(GskRenderNode *, n_children);
		node->u.container.n_children = n_children;
		graphene_rect_t bounds = GRAPHENE_RECT_INIT(0, 0, 0, 0);
		for (guint i = 0; i < n_children; i++) {
			GskRenderNode *child = children ? children[i] : NULL;
			node->u.container.children[i] = gsk_render_node_ref(child);
			if (child) {
				bounds = (i == 0) ? child->bounds : rect_union(&bounds, &child->bounds);
			}
		}
		node->bounds = bounds;
	} else {
		node->bounds = GRAPHENE_RECT_INIT(0, 0, 0, 0);
	}
	return node;
}

guint gsk_container_node_get_n_children(const GskRenderNode *node)
{
	if (!node || node->type != GSK_CONTAINER_NODE)
		return 0;
	return node->u.container.n_children;
}

GskRenderNode *gsk_container_node_get_child(const GskRenderNode *node, guint idx)
{
	if (!node || node->type != GSK_CONTAINER_NODE || idx >= node->u.container.n_children)
		return NULL;
	return node->u.container.children[idx];
}

GskRenderNode *gsk_clip_node_new(GskRenderNode *child, const graphene_rect_t *clip)
{
	g_return_val_if_fail(child != NULL, NULL);
	g_return_val_if_fail(clip != NULL, NULL);
	GskRenderNode *node = dtk_gsk_node_alloc(GSK_CLIP_NODE, clip);
	node->u.clip.child = gsk_render_node_ref(child);
	node->u.clip.clip = *clip;
	return node;
}

GskRenderNode *gsk_clip_node_get_child(const GskRenderNode *node)
{
	if (!node || node->type != GSK_CLIP_NODE)
		return NULL;
	return node->u.clip.child;
}

const graphene_rect_t *gsk_clip_node_get_clip(const GskRenderNode *node)
{
	if (!node || node->type != GSK_CLIP_NODE)
		return NULL;
	return &node->u.clip.clip;
}

GskRenderNode *gsk_rounded_clip_node_new(GskRenderNode *child, const GskRoundedRect *clip)
{
	g_return_val_if_fail(child != NULL, NULL);
	g_return_val_if_fail(clip != NULL, NULL);
	GskRoundedRect normalized = *clip;
	gsk_rounded_rect_normalize(&normalized);
	graphene_rect_t bounds = normalized.bounds;
	GskRenderNode *node = dtk_gsk_node_alloc(GSK_ROUNDED_CLIP_NODE, &bounds);
	node->u.rounded_clip.child = gsk_render_node_ref(child);
	node->u.rounded_clip.clip = normalized;
	return node;
}

GskRenderNode *gsk_rounded_clip_node_get_child(const GskRenderNode *node)
{
	if (!node || node->type != GSK_ROUNDED_CLIP_NODE)
		return NULL;
	return node->u.rounded_clip.child;
}

const GskRoundedRect *gsk_rounded_clip_node_get_clip(const GskRenderNode *node)
{
	if (!node || node->type != GSK_ROUNDED_CLIP_NODE)
		return NULL;
	return &node->u.rounded_clip.clip;
}

GskRenderNode *gsk_transform_node_new(GskRenderNode *child, GskTransform *transform)
{
	g_return_val_if_fail(child != NULL, NULL);
	graphene_rect_t bounds = child->bounds;
	float dx = 0.0f, dy = 0.0f;
	if (dtk_gsk_transform_to_translation(transform, &dx, &dy)) {
		bounds.origin.x += dx;
		bounds.origin.y += dy;
	} else {
		const graphene_rect_t *cb = &child->bounds;
		graphene_point_t corners[4] = {
			GRAPHENE_POINT_INIT(cb->origin.x, cb->origin.y),
			GRAPHENE_POINT_INIT(cb->origin.x + cb->size.width, cb->origin.y),
			GRAPHENE_POINT_INIT(cb->origin.x, cb->origin.y + cb->size.height),
			GRAPHENE_POINT_INIT(cb->origin.x + cb->size.width,
					    cb->origin.y + cb->size.height),
		};
		float minx = FLT_MAX, miny = FLT_MAX;
		float maxx = -FLT_MAX, maxy = -FLT_MAX;
		for (int i = 0; i < 4; i++) {
			graphene_point_t out;
			gsk_transform_transform_point(transform, &corners[i], &out);
			minx = dtk_min_f(minx, out.x);
			miny = dtk_min_f(miny, out.y);
			maxx = dtk_max_f(maxx, out.x);
			maxy = dtk_max_f(maxy, out.y);
		}
		bounds = GRAPHENE_RECT_INIT(minx, miny, maxx - minx, maxy - miny);
	}
	GskRenderNode *node = dtk_gsk_node_alloc(GSK_TRANSFORM_NODE, &bounds);
	node->u.transform.child = gsk_render_node_ref(child);
	node->u.transform.transform = gsk_transform_ref(transform);
	return node;
}

GskRenderNode *gsk_transform_node_get_child(const GskRenderNode *node)
{
	if (!node || node->type != GSK_TRANSFORM_NODE)
		return NULL;
	return node->u.transform.child;
}

GskTransform *gsk_transform_node_get_transform(const GskRenderNode *node)
{
	if (!node || node->type != GSK_TRANSFORM_NODE)
		return NULL;
	return node->u.transform.transform;
}

GskRenderNode *gsk_opacity_node_new(GskRenderNode *child, float opacity)
{
	g_return_val_if_fail(child != NULL, NULL);
	graphene_rect_t bounds = child->bounds;
	GskRenderNode *node = dtk_gsk_node_alloc(GSK_OPACITY_NODE, &bounds);
	node->u.opacity.child = gsk_render_node_ref(child);
	node->u.opacity.opacity = dtk_clamp_f(opacity, 0.0f, 1.0f);
	return node;
}

GskRenderNode *gsk_opacity_node_get_child(const GskRenderNode *node)
{
	if (!node || node->type != GSK_OPACITY_NODE)
		return NULL;
	return node->u.opacity.child;
}

float gsk_opacity_node_get_opacity(const GskRenderNode *node)
{
	if (!node || node->type != GSK_OPACITY_NODE)
		return 0.0f;
	return node->u.opacity.opacity;
}

GType gsk_texture_node_get_type(void)
{
	return gsk_render_node_get_type();
}

GskRenderNode *gsk_texture_node_new(GdkTexture *texture, const graphene_rect_t *bounds)
{
	g_return_val_if_fail(GDK_IS_TEXTURE(texture), NULL);
	g_return_val_if_fail(bounds != NULL, NULL);
	graphene_rect_t normalized = *bounds;
	if (normalized.size.width < 0.0f) {
		normalized.origin.x += normalized.size.width;
		normalized.size.width = -normalized.size.width;
	}
	if (normalized.size.height < 0.0f) {
		normalized.origin.y += normalized.size.height;
		normalized.size.height = -normalized.size.height;
	}
	GskRenderNode *node = dtk_gsk_node_alloc(GSK_TEXTURE_NODE, &normalized);
	node->u.texture.texture = g_object_ref(texture);
	return node;
}

GdkTexture *gsk_texture_node_get_texture(const GskRenderNode *node)
{
	if (!node || node->type != GSK_TEXTURE_NODE)
		return NULL;
	return node->u.texture.texture;
}

GskRenderNode *dtk_gsk_text_node_new_styled(const char *text, const GdkRGBA *color,
					    float x, float y,
					    const DtkTextStyle *style)
{
	DtkTextStyle st;
	if (style)
		st = *style;
	else
		dtk_text_style_init_default(&st);
	const char *str = text ? text : "";
	const DtkFontFace *face = dtk_text_style_resolve_face(&st);
	int w = 0, h = 0;
	dtk_text_measure_style(&st, str, &w, &h);
	graphene_rect_t bounds = GRAPHENE_RECT_INIT(x, y, (float)w, (float)h);
	GskRenderNode *node = dtk_gsk_node_alloc(GSK_TEXT_NODE, &bounds);
	node->u.text.text = g_strdup(str);
	node->u.text.color = color ? *color : (GdkRGBA){ 1, 1, 1, 1 };
	node->u.text.style = st;
	node->u.text.face = face;
	return node;
}

GskRenderNode *dtk_gsk_text_node_new_styled_scaled(const char *text, const GdkRGBA *color,
						   float x, float y,
						   const DtkTextStyle *style,
						   float scale_x, float scale_y)
{
	DtkTextStyle st;
	if (style)
		st = *style;
	else
		dtk_text_style_init_default(&st);
	const char *str = text ? text : "";
	const DtkFontFace *face = dtk_text_style_resolve_face(&st);
	int w = 0, h = 0;
	dtk_text_measure_style(&st, str, &w, &h);
	if (!(scale_x > 0.0f))
		scale_x = 1.0f;
	if (!(scale_y > 0.0f))
		scale_y = 1.0f;
	graphene_rect_t bounds = GRAPHENE_RECT_INIT(x, y, (float)w * scale_x,
						    (float)h * scale_y);
	GskRenderNode *node = dtk_gsk_node_alloc(GSK_TEXT_NODE, &bounds);
	node->u.text.text = g_strdup(str);
	node->u.text.color = color ? *color : (GdkRGBA){ 1, 1, 1, 1 };
	node->u.text.style = st;
	node->u.text.face = face;
	node->u.text.scale_x = scale_x;
	node->u.text.scale_y = scale_y;
	return node;
}

GskRenderNode *dtk_gsk_text_node_new(const char *text, const GdkRGBA *color, float x, float y)
{
	DtkTextStyle style;
	dtk_text_style_init_default(&style);
	return dtk_gsk_text_node_new_styled(text, color, x, y, &style);
}

/* ------------------------------------------------------------------ */
/* CPU traversal                                                       */
/* ------------------------------------------------------------------ */

static void draw_rounded_clip(GskRenderNode *node, DtkPaintCanvas *canvas)
{
	const GskRoundedRect *clip = &node->u.rounded_clip.clip;
	const graphene_rect_t *b = &clip->bounds;
	float radii[4];
	for (int i = 0; i < 4; i++) {
		float w = clip->corner[i].width > 0.0f ? clip->corner[i].width : 0.0f;
		float h = clip->corner[i].height > 0.0f ? clip->corner[i].height : 0.0f;
		radii[i] = (w > h) ? w : h;
	}
	if (!dtk_canvas_save(canvas))
		return;
	dtk_canvas_push_clip_radii(canvas, b->origin.x, b->origin.y, b->size.width,
				   b->size.height, radii);
	dtk_gsk_render_node_draw(node->u.rounded_clip.child, canvas);
	dtk_canvas_restore(canvas);
}

/* Offscreen affine transform node rendering: rasterize the arbitrary child
 * subtree once into a temporary surface, then composite it into the canvas
 * with an inverse affine mapping (nearest-neighbour, opacity/clip aware). */
static void draw_affine_transform_node(GskRenderNode *node, DtkPaintCanvas *canvas)
{
	GskRenderNode *child = node->u.transform.child;
	GskTransform *tr = node->u.transform.transform;
	if (!child || !tr)
		return;
	float xx, yx, xy, yy, dx, dy;
	gsk_transform_to_2d(tr, &xx, &yx, &xy, &yy, &dx, &dy);
	float det = xx * yy - xy * yx;
	if (fabsf(det) < 1e-9f)
		return;
	const graphene_rect_t *cb = &child->bounds;
	int sw = (int)ceilf(cb->size.width);
	int sh = (int)ceilf(cb->size.height);
	if (sw <= 0 || sh <= 0 || sw > 32767 || sh > 32767 ||
	    (guint64)sw * (guint64)sh > 16u * 1024u * 1024u)
		return;
	DtkPaintSurface *surface = dtk_paint_surface_new(sw, sh, DTK_PAINT_ARGB8888);
	if (!surface)
		return;
	dtk_paint_surface_clear(surface, 0);
	DtkPaintCanvas off;
	DtkRect full = { 0, 0, sw, sh };
	dtk_canvas_init_with_clip(&off, surface, &full);
	dtk_canvas_translate(&off, -cb->origin.x, -cb->origin.y);
	dtk_gsk_render_node_draw(child, &off);

	float ixx = yy / det;
	float ixy = -xy / det;
	float iyx = -yx / det;
	float iyy = xx / det;
	float idx = (xy * dy - yy * dx) / det;
	float idy = (yx * dx - xx * dy) / det;
	const graphene_rect_t *nb = &node->bounds;
	dtk_canvas_draw_surface_affine(canvas, surface, nb->origin.x, nb->origin.y,
				       nb->size.width, nb->size.height,
				       ixx, iyx, ixy, iyy,
				       idx - cb->origin.x, idy - cb->origin.y, 1.0f);
	dtk_paint_surface_free(surface);
}

static inline __attribute__((always_inline)) gboolean
node_intersects_canvas(const GskRenderNode *node, const DtkPaintCanvas *canvas)
{
	const DtkCanvasState *state = &canvas->states[canvas->depth];
	const DtkRect *clip = &state->clip;
	if (clip->width <= 0 || clip->height <= 0)
		return FALSE;
	const graphene_rect_t *b = &node->bounds;
	if (b->size.width <= 0.0f || b->size.height <= 0.0f)
		return FALSE;
	float x0 = b->origin.x + (float)state->tx;
	float y0 = b->origin.y + (float)state->ty;
	float x1 = x0 + b->size.width;
	float y1 = y0 + b->size.height;
	if (x1 <= (float)clip->x || x0 >= (float)(clip->x + clip->width) ||
	    y1 <= (float)clip->y || y0 >= (float)(clip->y + clip->height))
		return FALSE;
	return TRUE;
}

void __attribute__((hot)) dtk_gsk_render_node_draw(GskRenderNode *node, DtkPaintCanvas *canvas)
{
	if (__builtin_expect(!node || !canvas, 0))
		return;
	if (!node_intersects_canvas(node, canvas))
		return;
	if (node->type == DTK_GSK_LAYER_NODE) {
		DtkLayer *layer = node->u.layer.layer;
		DtkPaintSurface *surface = dtk_layer_get_surface(layer);
		if (surface) {
			float w = (float)surface->width * node->u.layer.sx;
			float h = (float)surface->height * node->u.layer.sy;
			dtk_canvas_draw_surface_scaled(canvas, surface, node->u.layer.x,
						       node->u.layer.y, w, h,
						       node->u.layer.opacity);
		}
		return;
	}
	if (node->type == DTK_GSK_LAYER_SLICE_NODE) {
		DtkLayer *layer = node->u.layer_slice.layer;
		DtkPaintSurface *surface = dtk_layer_get_surface(layer);
		if (surface) {
			DtkPaintSurface view = *surface;
			view.pixels += (gsize)node->u.layer_slice.src_y * surface->stride +
				       (gsize)node->u.layer_slice.src_x * 4;
			view.width = node->u.layer_slice.src_w;
			view.height = node->u.layer_slice.src_h;
			dtk_canvas_draw_surface_scaled(canvas, &view, node->u.layer_slice.x,
						       node->u.layer_slice.y,
						       node->u.layer_slice.w,
						       node->u.layer_slice.h, 1.0f);
		}
		return;
	}
	switch (node->type) {
	case GSK_COLOR_NODE: {
		const graphene_rect_t *b = &node->bounds;
		dtk_canvas_fill_rect(canvas, b->origin.x, b->origin.y, b->size.width,
				     b->size.height, dtk_rgba_to_argb(&node->u.color.color));
		break;
	}
	case GSK_TEXT_NODE: {
		const graphene_rect_t *b = &node->bounds;
		if (node->u.text.scale_x != 1.0f || node->u.text.scale_y != 1.0f)
			dtk_canvas_draw_text_face_scaled(
				canvas, node->u.text.text, b->origin.x, b->origin.y,
				dtk_rgba_to_argb(&node->u.text.color),
				&node->u.text.style, node->u.text.face,
				node->u.text.scale_x, node->u.text.scale_y);
		else
			dtk_canvas_draw_text_face(canvas, node->u.text.text,
						  b->origin.x, b->origin.y,
						  dtk_rgba_to_argb(&node->u.text.color),
						  &node->u.text.style, node->u.text.face);
		break;
	}
	case GSK_CONTAINER_NODE:
		for (guint i = 0; i < node->u.container.n_children; i++)
			dtk_gsk_render_node_draw(node->u.container.children[i], canvas);
		break;
	case GSK_CLIP_NODE: {
		const graphene_rect_t *c = &node->u.clip.clip;
		if (!dtk_canvas_save(canvas))
			break;
		dtk_canvas_push_clip(canvas, c->origin.x, c->origin.y, c->size.width,
				     c->size.height, 0.0f);
		dtk_gsk_render_node_draw(node->u.clip.child, canvas);
		dtk_canvas_restore(canvas);
		break;
	}
	case GSK_ROUNDED_CLIP_NODE:
		draw_rounded_clip(node, canvas);
		break;
	case GSK_TRANSFORM_NODE: {
		GskTransform *tr = node->u.transform.transform;
		float dx = 0.0f, dy = 0.0f;
		if (dtk_gsk_transform_to_translation(tr, &dx, &dy)) {
			if (!dtk_canvas_save(canvas))
				break;
			dtk_canvas_translate(canvas, dx, dy);
			dtk_gsk_render_node_draw(node->u.transform.child, canvas);
			dtk_canvas_restore(canvas);
			break;
		}
		draw_affine_transform_node(node, canvas);
		break;
	}
	case GSK_OPACITY_NODE: {
		float prev = (float)dtk_canvas_get_opacity(canvas) / 255.0f;
		if (!dtk_canvas_save(canvas))
			break;
		dtk_canvas_set_opacity(canvas, prev * node->u.opacity.opacity);
		dtk_gsk_render_node_draw(node->u.opacity.child, canvas);
		dtk_canvas_set_opacity(canvas, prev);
		dtk_canvas_restore(canvas);
		break;
	}
	case GSK_TEXTURE_NODE: {
		const graphene_rect_t *b = &node->bounds;
		DtkPaintSurface *surface = dtk_texture_get_surface(node->u.texture.texture);
		if (surface)
			dtk_canvas_blit_premultiplied(canvas, surface, b->origin.x, b->origin.y,
						      b->size.width, b->size.height);
		break;
	}
	case GSK_FILL_NODE:
		dtk_gsk_draw_fill_node(node, canvas);
		break;
	case GSK_STROKE_NODE:
		dtk_gsk_draw_stroke_node(node, canvas);
		break;
	case GSK_LINEAR_GRADIENT_NODE:
	case GSK_REPEATING_LINEAR_GRADIENT_NODE:
	case GSK_RADIAL_GRADIENT_NODE:
	case GSK_REPEATING_RADIAL_GRADIENT_NODE:
	case GSK_CONIC_GRADIENT_NODE:
		dtk_gsk_draw_gradient_node(node, canvas);
		break;
	default:
		/* Unsupported node types draw nothing. */
		break;
	}
}
