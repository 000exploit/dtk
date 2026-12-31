/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK GSK base types and minimal Graphene-compatible geometry structs.
 *
 * DTK does not link libgraphene; only the small set of geometry types
 * needed by the GSK/GTK subset is provided here.
 */
#ifndef __GSK_TYPES_H__
#define __GSK_TYPES_H__

#include <gdk/gdktypes.h>


/**
 * SECTION:gsktypes
 * @title: GSK Types
 * @short_description: Base GSK types and minimal Graphene-compatible geometry
 *
 * Base GSK types and minimal Graphene-compatible geometry
 */

G_BEGIN_DECLS

#ifndef DTK_PUBLIC
#define DTK_PUBLIC __attribute__((__visibility__("default")))
#endif

#ifndef GSK_AVAILABLE_IN_ALL
/**
 * GSK_AVAILABLE_IN_ALL:
 *
 * Availability compatibility macro; expands to nothing in DTK.
 *
 * Since: 4.0
 */
#define GSK_AVAILABLE_IN_ALL
#endif

typedef struct _GskRenderNode GskRenderNode;
typedef struct _GskRenderer GskRenderer;
typedef struct _GskRendererClass GskRendererClass;
typedef struct _GskTransform GskTransform;
typedef struct _GskRoundedRect GskRoundedRect;
/**
 * GskPath:
 *
 * Opaque immutable path type. Create one with #GskPathBuilder or
 * gsk_path_parse().
 *
 * Since: 4.14
 */
typedef struct _GskPath GskPath;
/**
 * GskPathBuilder:
 *
 * Opaque path builder type.
 *
 * Since: 4.14
 */
typedef struct _GskPathBuilder GskPathBuilder;
/**
 * GskPathMeasure:
 *
 * Opaque path measurement type.
 *
 * Since: 4.14
 */
typedef struct _GskPathMeasure GskPathMeasure;
/**
 * GskPathPoint:
 *
 * A point on a path. This type is stack-allocateable.
 *
 * Since: 4.14
 */
typedef struct _GskPathPoint GskPathPoint;
/**
 * GskStroke:
 *
 * Opaque stroke description type.
 *
 * Since: 4.14
 */
typedef struct _GskStroke GskStroke;
/**
 * GskRectSnap:
 *
 * Packed description of how the four sides of a rectangle are snapped.
 *
 * Since: 4.24
 */
typedef unsigned GskRectSnap;

/* Minimal graphene geometry compatibility (layout-compatible subset). */
/**
 * graphene_point_t:
 * @x: x coordinate
 * @y: y coordinate
 *
 * A 2D point with float coordinates.
 *
 * Since: 4.0
 */
typedef struct _graphene_point_t {
	float x;
	float y;
} graphene_point_t;

/**
 * graphene_vec2_t:
 * @value: the x and y components
 *
 * A 2D vector (minimal layout-compatible subset).
 *
 * Since: 4.14
 */
typedef struct _graphene_vec2_t {
	float value[2];
} graphene_vec2_t;

/**
 * graphene_vec4_t:
 * @value: the four components
 *
 * A 4D vector (minimal layout-compatible subset).
 *
 * Since: 4.14
 */
typedef struct _graphene_vec4_t {
	float value[4];
} graphene_vec4_t;

/**
 * graphene_size_t:
 * @width: width
 * @height: height
 *
 * A 2D size with float dimensions.
 *
 * Since: 4.0
 */
typedef struct _graphene_size_t {
	float width;
	float height;
} graphene_size_t;

/**
 * graphene_rect_t:
 * @origin: the top-left corner
 * @size: the width and height
 *
 * A 2D rectangle defined by its origin and size.
 *
 * Since: 4.0
 */
typedef struct _graphene_rect_t {
	graphene_point_t origin;
	graphene_size_t size;
} graphene_rect_t;

/**
 * graphene_matrix_t:
 * @value: the 16 matrix elements in row-major order
 *
 * A 4x4 transformation matrix (minimal layout-compatible subset).
 *
 * Since: 4.0
 */
typedef struct _graphene_matrix_t {
	float value[16];
} graphene_matrix_t;

/**
 * GRAPHENE_POINT_INIT:
 * @x_: x coordinate
 * @y_: y coordinate
 *
 * Compound literal helper for #graphene_point_t.
 *
 * Since: 4.0
 */
#define GRAPHENE_POINT_INIT(x_, y_) ((graphene_point_t){ (x_), (y_) })
/**
 * GRAPHENE_SIZE_INIT:
 * @w_: width
 * @h_: height
 *
 * Compound literal helper for #graphene_size_t.
 *
 * Since: 4.0
 */
#define GRAPHENE_SIZE_INIT(w_, h_) ((graphene_size_t){ (w_), (h_) })
/**
 * GRAPHENE_RECT_INIT:
 * @x_: x coordinate
 * @y_: y coordinate
 * @w_: width
 * @h_: height
 *
 * Compound literal helper for #graphene_rect_t.
 *
 * Since: 4.0
 */
#define GRAPHENE_RECT_INIT(x_, y_, w_, h_) \
	((graphene_rect_t){ { (x_), (y_) }, { (w_), (h_) } })

/**
 * graphene_rect_init:
 * @r: the rectangle to initialize
 * @x: the x coordinate
 * @y: the y coordinate
 * @width: the width
 * @height: the height
 *
 * Initializes a #graphene_rect_t from the given coordinates.
 *
 * Returns: (transfer none) @r
 *
 * Since: 4.24
 */
static inline graphene_size_t *graphene_size_init(graphene_size_t *s, float width, float height)
{
	if (s)
		*s = GRAPHENE_SIZE_INIT(width, height);
	return s;
}

static inline gboolean graphene_rect_interpolate(const graphene_rect_t *a,
						 const graphene_rect_t *b,
						 double factor,
						 graphene_rect_t *out)
{
	if (!a || !b || !out)
		return FALSE;
	float f = (float)factor;
	out->origin.x = a->origin.x + (b->origin.x - a->origin.x) * f;
	out->origin.y = a->origin.y + (b->origin.y - a->origin.y) * f;
	out->size.width = a->size.width + (b->size.width - a->size.width) * f;
	out->size.height = a->size.height + (b->size.height - a->size.height) * f;
	return TRUE;
}

static inline graphene_rect_t *graphene_rect_init(graphene_rect_t *r,
						  float x, float y,
						  float width, float height)
{
	if (r)
		*r = GRAPHENE_RECT_INIT(x, y, width, height);
	return r;
}

/**
 * graphene_point_init:
 * @p: the point to initialize
 * @x: the x coordinate
 * @y: the y coordinate
 *
 * Initializes a #graphene_point_t from the given coordinates.
 *
 * Returns: (transfer none) @p
 *
 * Since: 4.24
 */
static inline graphene_point_t *graphene_point_init(graphene_point_t *p,
						    float x, float y)
{
	if (p)
		*p = GRAPHENE_POINT_INIT(x, y);
	return p;
}

/**
 * graphene_point_equal:
 * @a: a #graphene_point_t
 * @b: a #graphene_point_t
 *
 * Checks whether two points have identical coordinates.
 *
 * Returns: %TRUE if the points are equal
 *
 * Since: 4.24
 */
static inline gboolean graphene_point_equal(const graphene_point_t *a,
					    const graphene_point_t *b)
{
	return a && b && a->x == b->x && a->y == b->y;
}

/**
 * graphene_rect_equal:
 * @a: a #graphene_rect_t
 * @b: a #graphene_rect_t
 *
 * Checks whether two rectangles have identical origin and size.
 *
 * Returns: %TRUE if the rectangles are equal
 *
 * Since: 4.24
 */
/**
 * graphene_rect_inset:
 * @r: the rectangle
 * @d_x: horizontal inset (positive shrinks)
 * @d_y: vertical inset (positive shrinks)
 *
 * Insets the rectangle in place; negative values expand it.
 *
 * Since: 4.24
 */
static inline void graphene_rect_inset(graphene_rect_t *r, float d_x, float d_y)
{
	if (!r)
		return;
	r->origin.x += d_x;
	r->origin.y += d_y;
	r->size.width -= 2.0f * d_x;
	r->size.height -= 2.0f * d_y;
	if (r->size.width < 0.0f)
		r->size.width = 0.0f;
	if (r->size.height < 0.0f)
		r->size.height = 0.0f;
}

static inline gboolean graphene_rect_equal(const graphene_rect_t *a,
					   const graphene_rect_t *b)
{
	return a && b &&
	       graphene_point_equal(&a->origin, &b->origin) &&
	       a->size.width == b->size.width &&
	       a->size.height == b->size.height;
}

/**
 * graphene_rect_get_x:
 * @r: a #graphene_rect_t
 *
 * Returns: the x coordinate of the origin
 *
 * Since: 4.24
 */
static inline float graphene_rect_get_x(const graphene_rect_t *r)
{
	return r ? r->origin.x : 0.0f;
}

/**
 * graphene_rect_get_y:
 * @r: a #graphene_rect_t
 *
 * Returns: the y coordinate of the origin
 *
 * Since: 4.24
 */
static inline float graphene_rect_get_y(const graphene_rect_t *r)
{
	return r ? r->origin.y : 0.0f;
}

/**
 * graphene_rect_get_width:
 * @r: a #graphene_rect_t
 *
 * Returns: the width
 *
 * Since: 4.24
 */
static inline float graphene_rect_get_width(const graphene_rect_t *r)
{
	return r ? r->size.width : 0.0f;
}

/**
 * graphene_rect_get_height:
 * @r: a #graphene_rect_t
 *
 * Returns: the height
 *
 * Since: 4.24
 */
static inline float graphene_rect_get_height(const graphene_rect_t *r)
{
	return r ? r->size.height : 0.0f;
}

/**
 * graphene_rect_contains_point:
 * @rect: a #GdkRectangle
 * @point: a point
 *
 * Tests whether @point lies inside @rect.
 *
 * Returns: %TRUE if @point is inside @rect, %FALSE otherwise
 *
 * Since: 4.24
 */
static inline gboolean graphene_rect_contains_point(const graphene_rect_t *rect,
						    const graphene_point_t *point)
{
	return rect && point && point->x >= rect->origin.x &&
	       point->y >= rect->origin.y &&
	       point->x < rect->origin.x + rect->size.width &&
	       point->y < rect->origin.y + rect->size.height;
}

/**
 * graphene_vec2_init:
 * @v: the vector to initialize
 * @x: the x component
 * @y: the y component
 *
 * Initializes a 2D vector.
 *
 * Returns: (transfer none) @v
 *
 * Since: 4.14
 */
static inline graphene_vec2_t *graphene_vec2_init(graphene_vec2_t *v, float x, float y)
{
	v->value[0] = x;
	v->value[1] = y;
	return v;
}

/**
 * graphene_vec2_get_x:
 * @v: a 2D vector
 *
 * Gets the x component of a 2D vector.
 *
 * Returns: the x component of @v
 *
 * Since: 4.14
 */
static inline float graphene_vec2_get_x(const graphene_vec2_t *v)
{
	return v->value[0];
}

/**
 * graphene_vec2_get_y:
 * @v: a 2D vector
 *
 * Gets the y component of a 2D vector.
 *
 * Returns: the y component of @v
 *
 * Since: 4.14
 */
static inline float graphene_vec2_get_y(const graphene_vec2_t *v)
{
	return v->value[1];
}

G_END_DECLS

#endif /* __GSK_TYPES_H__ */
