/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK GSK enums. */
#ifndef __GSK_ENUMS_H__
#define __GSK_ENUMS_H__

#include <glib.h>

/**
 * SECTION:gskenums
 * @title: GSK Enumerations
 * @short_description: Render node type enumeration
 *
 * Render node type enumeration
 *
 * Since: 4.0
 */

G_BEGIN_DECLS

/**
 * GskRenderNodeType:
 * @GSK_NOT_A_RENDER_NODE: invalid node
 * @GSK_CONTAINER_NODE: container of child nodes
 * @GSK_CAIRO_NODE: cairo node (unsupported)
 * @GSK_COLOR_NODE: solid color rectangle
 * @GSK_LINEAR_GRADIENT_NODE: linear gradient
 * @GSK_REPEATING_LINEAR_GRADIENT_NODE: repeating linear gradient
 * @GSK_RADIAL_GRADIENT_NODE: radial gradient
 * @GSK_REPEATING_RADIAL_GRADIENT_NODE: repeating radial gradient
 * @GSK_CONIC_GRADIENT_NODE: conic gradient
 * @GSK_BORDER_NODE: border
 * @GSK_TEXTURE_NODE: texture
 * @GSK_INSET_SHADOW_NODE: inset shadow
 * @GSK_OUTSET_SHADOW_NODE: outset shadow
 * @GSK_TRANSFORM_NODE: transform
 * @GSK_OPACITY_NODE: opacity
 * @GSK_COLOR_MATRIX_NODE: color matrix
 * @GSK_REPEAT_NODE: repeat
 * @GSK_CLIP_NODE: rectangular clip
 * @GSK_ROUNDED_CLIP_NODE: rounded clip
 * @GSK_SHADOW_NODE: shadow
 * @GSK_BLEND_NODE: blend
 * @GSK_CROSS_FADE_NODE: cross fade
 * @GSK_TEXT_NODE: text run
 * @GSK_BLUR_NODE: blur
 * @GSK_DEBUG_NODE: debug
 * @GSK_GL_SHADER_NODE: GL shader
 * @GSK_TEXTURE_SCALE_NODE: texture scale
 * @GSK_MASK_NODE: mask
 * @GSK_FILL_NODE: fill
 * @GSK_STROKE_NODE: stroke
 * @GSK_SUBSURFACE_NODE: subsurface
 * @GSK_COMPONENT_TRANSFER_NODE: component transfer
 * @GSK_COPY_NODE: copy
 * @GSK_PASTE_NODE: paste
 * @GSK_COMPOSITE_NODE: composite
 * @GSK_ISOLATION_NODE: isolation
 * @GSK_DISPLACEMENT_NODE: displacement
 * @GSK_ARITHMETIC_NODE: arithmetic
 * @GSK_TURBULENCE_NODE: turbulence
 *
 * Node types keep the upstream GTK 4.24 ordering. DTK implements the
 * container, color, texture, clip, rounded clip, transform, opacity and text
 * nodes; other public node types are reserved for future milestones.
 *
 * Since: 4.0
 */
typedef enum {
	GSK_NOT_A_RENDER_NODE = 0,
	GSK_CONTAINER_NODE,
	GSK_CAIRO_NODE,
	GSK_COLOR_NODE,
	GSK_LINEAR_GRADIENT_NODE,
	GSK_REPEATING_LINEAR_GRADIENT_NODE,
	GSK_RADIAL_GRADIENT_NODE,
	GSK_REPEATING_RADIAL_GRADIENT_NODE,
	GSK_CONIC_GRADIENT_NODE,
	GSK_BORDER_NODE,
	GSK_TEXTURE_NODE,
	GSK_INSET_SHADOW_NODE,
	GSK_OUTSET_SHADOW_NODE,
	GSK_TRANSFORM_NODE,
	GSK_OPACITY_NODE,
	GSK_COLOR_MATRIX_NODE,
	GSK_REPEAT_NODE,
	GSK_CLIP_NODE,
	GSK_ROUNDED_CLIP_NODE,
	GSK_SHADOW_NODE,
	GSK_BLEND_NODE,
	GSK_CROSS_FADE_NODE,
	GSK_TEXT_NODE,
	GSK_BLUR_NODE,
	GSK_DEBUG_NODE,
	GSK_GL_SHADER_NODE,
	GSK_TEXTURE_SCALE_NODE,
	GSK_MASK_NODE,
	GSK_FILL_NODE,
	GSK_STROKE_NODE,
	GSK_SUBSURFACE_NODE,
	GSK_COMPONENT_TRANSFER_NODE,
	GSK_COPY_NODE,
	GSK_PASTE_NODE,
	GSK_COMPOSITE_NODE,
	GSK_ISOLATION_NODE,
	GSK_DISPLACEMENT_NODE,
	GSK_ARITHMETIC_NODE,
	GSK_TURBULENCE_NODE
} GskRenderNodeType;


/**
 * GskFillRule:
 * @GSK_FILL_RULE_WINDING: count crossings with direction (nonzero winding)
 * @GSK_FILL_RULE_EVEN_ODD: count crossings regardless of direction
 *
 * Specifies how paths are filled.
 *
 * Since: 4.14
 */
typedef enum {
	GSK_FILL_RULE_WINDING,
	GSK_FILL_RULE_EVEN_ODD
} GskFillRule;

/**
 * GskLineCap:
 * @GSK_LINE_CAP_BUTT: end exactly at the endpoint
 * @GSK_LINE_CAP_ROUND: round ending centered on the endpoint
 * @GSK_LINE_CAP_SQUARE: square ending centered on the endpoint
 *
 * Specifies how to render the start and end points of contours or dashes.
 *
 * Since: 4.14
 */
typedef enum {
	GSK_LINE_CAP_BUTT,
	GSK_LINE_CAP_ROUND,
	GSK_LINE_CAP_SQUARE
} GskLineCap;

/**
 * GskLineJoin:
 * @GSK_LINE_JOIN_MITER: sharp angled corner
 * @GSK_LINE_JOIN_ROUND: round corner
 * @GSK_LINE_JOIN_BEVEL: cut-off corner
 *
 * Specifies how to render the junction of two lines when stroking.
 *
 * Since: 4.14
 */
typedef enum {
	GSK_LINE_JOIN_MITER,
	GSK_LINE_JOIN_ROUND,
	GSK_LINE_JOIN_BEVEL
} GskLineJoin;

/**
 * GskPathOperation:
 * @GSK_PATH_MOVE: move to a point (1 point)
 * @GSK_PATH_CLOSE: close the contour with a line (2 points)
 * @GSK_PATH_LINE: straight line (2 points)
 * @GSK_PATH_QUAD: quadratic Bezier curve (3 points)
 * @GSK_PATH_CUBIC: cubic Bezier curve (4 points)
 * @GSK_PATH_CONIC: rational quadratic Bezier curve (3 points and weight)
 *
 * Describes the segments of a #GskPath.
 *
 * Since: 4.14
 */
typedef enum {
	GSK_PATH_MOVE,
	GSK_PATH_CLOSE,
	GSK_PATH_LINE,
	GSK_PATH_QUAD,
	GSK_PATH_CUBIC,
	GSK_PATH_CONIC
} GskPathOperation;

/**
 * GskPathDirection:
 * @GSK_PATH_FROM_START: tangent in path direction at start of segment
 * @GSK_PATH_TO_START: tangent against path direction at start of segment
 * @GSK_PATH_TO_END: tangent in path direction at end of segment
 * @GSK_PATH_FROM_END: tangent against path direction at end of segment
 *
 * Used to pick one of the four tangents at a point on a path.
 *
 * Since: 4.14
 */
typedef enum {
	GSK_PATH_FROM_START,
	GSK_PATH_TO_START,
	GSK_PATH_TO_END,
	GSK_PATH_FROM_END
} GskPathDirection;

/**
 * GskSnapDirection:
 * @GSK_SNAP_NONE: do not snap the value
 * @GSK_SNAP_FLOOR: use floor() to snap
 * @GSK_SNAP_CEIL: use ceil() to snap
 * @GSK_SNAP_ROUND: use round() to snap
 *
 * Specifies how a coordinate is snapped to the pixel grid.
 *
 * Since: 4.24
 */
typedef enum {
	GSK_SNAP_NONE,
	GSK_SNAP_FLOOR,
	GSK_SNAP_CEIL,
	GSK_SNAP_ROUND
} GskSnapDirection;

/**
 * GskScalingFilter:
 * @GSK_SCALING_FILTER_LINEAR: linear interpolation
 * @GSK_SCALING_FILTER_NEAREST: nearest neighbor interpolation
 * @GSK_SCALING_FILTER_TRILINEAR: linear with mipmaps
 *
 * Filters used when scaling texture data.
 *
 * Since: 4.6
 */
typedef enum {
	GSK_SCALING_FILTER_LINEAR,
	GSK_SCALING_FILTER_NEAREST,
	GSK_SCALING_FILTER_TRILINEAR
} GskScalingFilter;

/**
 * GskMaskMode:
 * @GSK_MASK_MODE_ALPHA: use the alpha channel of the mask
 * @GSK_MASK_MODE_INVERTED_ALPHA: use the inverted alpha channel
 * @GSK_MASK_MODE_LUMINANCE: use luminance multiplied by alpha
 * @GSK_MASK_MODE_INVERTED_LUMINANCE: use inverted luminance multiplied by alpha
 *
 * The mask modes available for mask nodes.
 *
 * Since: 4.10
 */
typedef enum {
	GSK_MASK_MODE_ALPHA,
	GSK_MASK_MODE_INVERTED_ALPHA,
	GSK_MASK_MODE_LUMINANCE,
	GSK_MASK_MODE_INVERTED_LUMINANCE
} GskMaskMode;

/**
 * GskSide:
 * @GSK_SIDE_TOP: top side
 * @GSK_SIDE_RIGHT: right side
 * @GSK_SIDE_BOTTOM: bottom side
 * @GSK_SIDE_LEFT: left side
 *
 * The sides of a rectangle in CSS order.
 *
 * Since: 4.24
 */
typedef enum {
	GSK_SIDE_TOP = 0,
	GSK_SIDE_RIGHT = 1,
	GSK_SIDE_BOTTOM = 2,
	GSK_SIDE_LEFT = 3
} GskSide;


G_END_DECLS

#endif /* __GSK_ENUMS_H__ */
