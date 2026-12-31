/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK minimal Cairo-compatible drawing context (source-compatible subset).
 *
 * Implements the small path/fill/stroke API used by GtkDrawingArea and
 * GtkSnapshot.append_cairo(), backed by DTK GSK paths and render nodes.
 * No external Cairo dependency is introduced.
 */
#ifndef __DTK_CAIRO_H__
#define __DTK_CAIRO_H__

#include <stddef.h>

#ifndef DTK_CAIRO_PUBLIC
#define DTK_CAIRO_PUBLIC __attribute__((__visibility__("default")))
#endif

#ifdef __cplusplus
extern "C" {
#endif

#ifndef __DTK_CAIRO_T_DECLARED
#define __DTK_CAIRO_T_DECLARED
typedef struct _cairo cairo_t;
#endif
typedef struct _cairo_surface cairo_surface_t;
typedef struct _cairo_pattern cairo_pattern_t;

typedef enum {
	CAIRO_STATUS_SUCCESS = 0,
	CAIRO_STATUS_NO_MEMORY,
	CAIRO_STATUS_INVALID_RESTORE,
	CAIRO_STATUS_INVALID_POP_GROUP,
	CAIRO_STATUS_NO_CURRENT_POINT,
	CAIRO_STATUS_INVALID_MATRIX,
	CAIRO_STATUS_INVALID_STATUS,
	CAIRO_STATUS_NULL_POINTER,
	CAIRO_STATUS_INVALID_STRING,
	CAIRO_STATUS_INVALID_PATH_DATA,
	CAIRO_STATUS_READ_ERROR,
	CAIRO_STATUS_WRITE_ERROR,
	CAIRO_STATUS_SURFACE_FINISHED,
	CAIRO_STATUS_SURFACE_TYPE_MISMATCH,
	CAIRO_STATUS_PATTERN_TYPE_MISMATCH,
	CAIRO_STATUS_INVALID_CONTENT,
	CAIRO_STATUS_INVALID_FORMAT,
	CAIRO_STATUS_INVALID_VISUAL
} cairo_status_t;

typedef enum {
	CAIRO_LINE_CAP_BUTT,
	CAIRO_LINE_CAP_ROUND,
	CAIRO_LINE_CAP_SQUARE
} cairo_line_cap_t;

typedef enum {
	CAIRO_LINE_JOIN_MITER,
	CAIRO_LINE_JOIN_ROUND,
	CAIRO_LINE_JOIN_BEVEL
} cairo_line_join_t;

typedef enum {
	CAIRO_FILL_RULE_WINDING,
	CAIRO_FILL_RULE_EVEN_ODD
} cairo_fill_rule_t;

DTK_CAIRO_PUBLIC cairo_t *cairo_create(cairo_surface_t *target);
DTK_CAIRO_PUBLIC cairo_t *cairo_reference(cairo_t *cr);
DTK_CAIRO_PUBLIC void cairo_destroy(cairo_t *cr);
DTK_CAIRO_PUBLIC void cairo_set_source_rgba(cairo_t *cr, double red, double green, double blue, double alpha);
DTK_CAIRO_PUBLIC void cairo_set_source_rgb(cairo_t *cr, double red, double green, double blue);
DTK_CAIRO_PUBLIC void cairo_set_line_width(cairo_t *cr, double width);
DTK_CAIRO_PUBLIC double cairo_get_line_width(cairo_t *cr);
DTK_CAIRO_PUBLIC void cairo_set_line_cap(cairo_t *cr, cairo_line_cap_t line_cap);
DTK_CAIRO_PUBLIC void cairo_set_line_join(cairo_t *cr, cairo_line_join_t line_join);
DTK_CAIRO_PUBLIC void cairo_set_fill_rule(cairo_t *cr, cairo_fill_rule_t fill_rule);
DTK_CAIRO_PUBLIC void cairo_move_to(cairo_t *cr, double x, double y);
DTK_CAIRO_PUBLIC void cairo_line_to(cairo_t *cr, double x, double y);
DTK_CAIRO_PUBLIC void cairo_rel_move_to(cairo_t *cr, double dx, double dy);
DTK_CAIRO_PUBLIC void cairo_rel_line_to(cairo_t *cr, double dx, double dy);
DTK_CAIRO_PUBLIC void cairo_arc(cairo_t *cr, double xc, double yc, double radius, double angle1,
	       double angle2);
DTK_CAIRO_PUBLIC void cairo_close_path(cairo_t *cr);
DTK_CAIRO_PUBLIC void cairo_new_path(cairo_t *cr);
DTK_CAIRO_PUBLIC void cairo_new_sub_path(cairo_t *cr);
DTK_CAIRO_PUBLIC void cairo_fill(cairo_t *cr);
DTK_CAIRO_PUBLIC void cairo_fill_preserve(cairo_t *cr);
DTK_CAIRO_PUBLIC void cairo_stroke(cairo_t *cr);
DTK_CAIRO_PUBLIC void cairo_stroke_preserve(cairo_t *cr);
DTK_CAIRO_PUBLIC cairo_status_t cairo_status(cairo_t *cr);

#ifdef __cplusplus
}
#endif

#endif /* __DTK_CAIRO_H__ */
