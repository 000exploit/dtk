/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* Internal path contour representation and geometry helpers. */
#ifndef DTK_GSK_PATH_PRIVATE_H
#define DTK_GSK_PATH_PRIVATE_H

#include <gsk/gsk.h>

G_BEGIN_DECLS

typedef struct {
	GskPathOperation op;
	graphene_point_t pts[4];
	float weight;
} DtkPathOp;

typedef enum {
	DTK_CONTOUR_STANDARD = 0,
	DTK_CONTOUR_RECT,
	DTK_CONTOUR_CIRCLE
} DtkContourKind;

typedef struct {
	DtkPathOp *ops;
	guint n_ops;
	gboolean closed;
	gboolean zero_length;
	DtkContourKind kind;
} DtkPathContour;

struct _GskPath {
	gint ref_count;
	guint n_contours;
	DtkPathContour *contours;
};

struct _GskStroke {
	float line_width;
	GskLineCap line_cap;
	GskLineJoin line_join;
	float miter_limit;
	float *dash;
	gsize n_dash;
	double dash_total;
	float dash_offset;
};

/* Geometry evaluation. t is clamped to [0,1]. */
void dtk_path_op_eval(const DtkPathOp *op, double t, graphene_point_t *out);
/* Unnormalized derivative with respect to t. */
void dtk_path_op_derivative(const DtkPathOp *op, double t, double *dx, double *dy);
/* Number of uniform parameter steps for flattening a curve of @control_len. */
guint dtk_path_curve_steps(double control_len, double tolerance);
/* Appends flattened points (starting with the contour start point) to @out.
 * @out is an array of graphene_point_t. */
void dtk_path_flatten_contour(const DtkPathContour *contour, double tolerance, GArray *out);
/* Copies a path into a newly built path translated by (dx, dy). */
GskPath *dtk_path_translate(GskPath *path, float dx, float dy);

G_END_DECLS

#endif /* DTK_GSK_PATH_PRIVATE_H */
