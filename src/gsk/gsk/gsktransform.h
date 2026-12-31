/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK GSK transform (minimal affine transform chain). */
#ifndef __GSK_TRANSFORM_H__
#define __GSK_TRANSFORM_H__

#include <gsk/gsktypes.h>

/**
 * SECTION:gsktransform
 * @title: Transforms
 * @short_description: Minimal transform chain
 *
 * Minimal transform chain
 */

G_BEGIN_DECLS

#ifndef DTK_PUBLIC
#define DTK_PUBLIC __attribute__((__visibility__("default")))
#endif

/**
 * GskTransformCategory:
 * @GSK_TRANSFORM_CATEGORY_UNKNOWN: the category is unknown
 * @GSK_TRANSFORM_CATEGORY_ANY: the transform may contain arbitrary operations
 * @GSK_TRANSFORM_CATEGORY_2D: the transform is a 2D transform
 * @GSK_TRANSFORM_CATEGORY_2D_AFFINE: the transform is a 2D affine transform
 * @GSK_TRANSFORM_CATEGORY_2D_TRANSLATE: the transform is a 2D translation
 * @GSK_TRANSFORM_CATEGORY_3D: the transform is a 3D transform
 * @GSK_TRANSFORM_CATEGORY_IDENTITY: the transform is the identity
 *
 * Describes the complexity of a #GskTransform.
 *
 * Since: 4.0
 */
typedef enum {
	GSK_TRANSFORM_CATEGORY_UNKNOWN,
	GSK_TRANSFORM_CATEGORY_ANY,
	GSK_TRANSFORM_CATEGORY_2D,
	GSK_TRANSFORM_CATEGORY_2D_AFFINE,
	GSK_TRANSFORM_CATEGORY_2D_TRANSLATE,
	GSK_TRANSFORM_CATEGORY_3D,
	GSK_TRANSFORM_CATEGORY_IDENTITY
} GskTransformCategory;

/**
 * GskTransform:
 *
 * Refcounted transform chain.
 *
 * Since: 4.0
 */
/**
 * GSK_TYPE_TRANSFORM:
 *
 * Gets the #GType of #GskTransform.
 *
 * Since: 4.0
 */
#define GSK_TYPE_TRANSFORM (gsk_transform_get_type())
/**
 * gsk_transform_get_type:
 *
 * Returns the #GType identifier for #GskTransform.
 *
 * Since: 4.0
 */
DTK_PUBLIC GType gsk_transform_get_type(void);

/**
 * gsk_transform_ref:
 * @self: (nullable) the instance
 *
 * Increases the reference count of @self.
 *
 * Returns: (transfer full) (nullable) @self
 *
 * Since: 4.0
 */
DTK_PUBLIC GskTransform *gsk_transform_ref(GskTransform *self);
/**
 * gsk_transform_unref:
 * @self: (nullable) the instance
 *
 * Decreases the reference count of @self and frees it at zero.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gsk_transform_unref(GskTransform *self);
/**
 * gsk_transform_translate:
 * @next: (nullable) the next transform in the chain, or %NULL
 * @point: a point
 *
 * Appends a 2D translation to @next and returns the new transform.
 *
 * DTK implements only translation evaluation in the CPU renderer; the returned
 * transform records the operation.
 *
 * Returns: (transfer full) (nullable) the new #GskTransform
 *
 * Since: 4.0
 */
DTK_PUBLIC GskTransform *gsk_transform_new(void);
DTK_PUBLIC GskTransform *gsk_transform_translate(GskTransform *next,
						 const graphene_point_t *point);
/**
 * gsk_transform_translate_2d:
 * @next: the next transform in the chain, or %NULL
 * @dx: the horizontal offset
 * @dy: the vertical offset
 *
 * Appends a 2D translation by @dx and @dy to @next.
 *
 * Returns: (transfer full) the new #GskTransform
 *
 * Since: 4.24
 */
DTK_PUBLIC GskTransform *gsk_transform_translate_2d(GskTransform *next, float dx, float dy);
/**
 * gsk_transform_scale:
 * @next: (nullable) the next transform in the chain, or %NULL
 * @sx: the horizontal scale factor
 * @sy: the vertical scale factor
 *
 * Appends a scale operation to @next.
 *
 * The CPU renderer applies scale transforms in transform nodes (offscreen
 * compositing for arbitrary children, direct scaling for cached layers).
 *
 * Returns: (transfer full) (nullable) the new #GskTransform
 *
 * Since: 4.0
 */
DTK_PUBLIC GskTransform *gsk_transform_scale(GskTransform *next, float sx, float sy);
/**
 * gsk_transform_rotate:
 * @next: (nullable) the next transform in the chain, or %NULL
 * @angle: the rotation angle in degrees
 *
 * Appends a rotation by @angle degrees to @next.
 *
 * The CPU renderer applies rotation transforms in transform nodes via
 * offscreen compositing.
 *
 * Returns: (transfer full) (nullable) the new #GskTransform
 *
 * Since: 4.0
 */
DTK_PUBLIC GskTransform *gsk_transform_rotate(GskTransform *next, float angle);
/**
 * gsk_transform_skew:
 * @next: (nullable) the next transform in the chain, or %NULL
 * @skew_x: skew factor in degrees on the X axis
 * @skew_y: skew factor in degrees on the Y axis
 *
 * Appends an X/Y skew operation to @next.
 *
 * Returns: (transfer full) (nullable) the new #GskTransform
 *
 * Since: 4.6
 */
DTK_PUBLIC GskTransform *gsk_transform_skew(GskTransform *next, float skew_x, float skew_y);
/**
 * gsk_transform_matrix_2d:
 * @next: (nullable) the next transform in the chain, or %NULL
 * @xx: the xx matrix member
 * @yx: the yx matrix member
 * @xy: the xy matrix member
 * @yy: the yy matrix member
 * @dx: the x translation
 * @dy: the y translation
 *
 * Appends a 2D affine matrix `[xx yx; xy yy; dx dy]` operation to @next.
 *
 * Returns: (transfer full) (nullable) the new #GskTransform
 *
 * Since: 4.20
 */
DTK_PUBLIC GskTransform *gsk_transform_matrix_2d(GskTransform *next, float xx, float yx,
						 float xy, float yy, float dx, float dy);
/**
 * gsk_transform_matrix:
 * @next: (nullable) the next transform in the chain, or %NULL
 * @matrix: the 4x4 transformation matrix
 *
 * Multiplies @next with @matrix (the 2D affine subset is used).
 *
 * Returns: (transfer full) (nullable) the new #GskTransform
 *
 * Since: 4.0
 */
DTK_PUBLIC GskTransform *gsk_transform_matrix(GskTransform *next,
					      const graphene_matrix_t *matrix);
/**
 * gsk_transform_get_category:
 * @self: (nullable) the instance
 *
 * Returns the #GskTransformCategory of @self.
 *
 * Returns: (transfer none) the category
 *
 * Since: 4.0
 */
DTK_PUBLIC GskTransformCategory gsk_transform_get_category(GskTransform *self);
/**
 * gsk_transform_to_translate:
 * @self: the instance
 * @dx: (out) the horizontal offset
 * @dy: (out) the vertical offset
 *
 * Extracts a pure translation from @self.
 *
 * Returns %TRUE if @self contains only a translation.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gsk_transform_to_translate(GskTransform *self, float *dx, float *dy);
/**
 * gsk_transform_to_2d:
 * @self: the instance
 * @out_xx: (out) return location for the xx matrix component
 * @out_yx: (out) return location for the yx matrix component
 * @out_xy: (out) return location for the xy matrix component
 * @out_yy: (out) return location for the yy matrix component
 * @out_dx: (out) return location for the x translation
 * @out_dy: (out) return location for the y translation
 *
 * Extracts the 2D affine matrix components of @self.
 *
 * Returns: %TRUE if @self can be represented as 2D
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gsk_transform_to_2d(GskTransform *self, float *out_xx, float *out_yx,
					float *out_xy, float *out_yy, float *out_dx,
					float *out_dy);
/**
 * gsk_transform_transform_point:
 * @self: the instance
 * @point: a point
 * @out_point: (out) return location for the transformed point
 *
 * Transforms @point by @self and stores the result in @out_point.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gsk_transform_transform_point(GskTransform *self,
					      const graphene_point_t *point,
					      graphene_point_t *out_point);

/* DTK internal accessors used by the CPU renderer. */
/**
 * dtk_gsk_transform_to_translation:
 * @self: the instance
 * @dx: the horizontal offset
 * @dy: the vertical offset
 *
 * Extracts the translation of @self for the CPU renderer.
 *
 * This is an internal DTK helper.
 *
 * Returns: %TRUE if a translation was extracted
 *
 * Since: 4.24
 */
gboolean dtk_gsk_transform_to_translation(GskTransform *self, float *dx, float *dy);

G_END_DECLS

#endif /* __GSK_TRANSFORM_H__ */
