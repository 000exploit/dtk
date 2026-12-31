/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * Minimal Cairo-compatible drawing context backed by GSK paths/render nodes.
 * Supports the path/fill/stroke API used by GTK apps that draw with Cairo,
 * without linking libcairo.
 */
#include "cairo-dtk-private.h"
#include <cairo-gobject.h>
#include <gtk/gtksnapshot.h>
#include <gsk/gskpathbuilder.h>
#include <gsk/gskstroke.h>
#include <math.h>
#include <string.h>

struct _cairo {
	int ref_count;
	GtkSnapshot *snapshot; /* owned */
	GskPathBuilder *builder;
	double r, g, b, a;
	double line_width;
	cairo_line_cap_t line_cap;
	cairo_line_join_t line_join;
	cairo_fill_rule_t fill_rule;
	gboolean has_current;
	double cur_x, cur_y;
	cairo_status_t status;
};

static void cairo_clear_path(cairo_t *cr)
{
	if (cr->builder)
		gsk_path_builder_unref(cr->builder);
	cr->builder = gsk_path_builder_new();
	cr->has_current = FALSE;
	cr->cur_x = 0.0;
	cr->cur_y = 0.0;
}

static cairo_t *cairo_alloc(GtkSnapshot *snapshot)
{
	cairo_t *cr = g_new0(cairo_t, 1);
	cr->ref_count = 1;
	cr->snapshot = snapshot ? g_object_ref(snapshot) : NULL;
	cr->builder = gsk_path_builder_new();
	cr->r = 0.0;
	cr->g = 0.0;
	cr->b = 0.0;
	cr->a = 1.0;
	cr->line_width = 2.0;
	cr->line_cap = CAIRO_LINE_CAP_BUTT;
	cr->line_join = CAIRO_LINE_JOIN_MITER;
	cr->fill_rule = CAIRO_FILL_RULE_WINDING;
	cr->status = CAIRO_STATUS_SUCCESS;
	return cr;
}

cairo_t *dtk_cairo_new_for_snapshot(GtkSnapshot *snapshot)
{
	return cairo_alloc(snapshot);
}

cairo_t *cairo_create(cairo_surface_t *target)
{
	(void)target;
	return cairo_alloc(NULL);
}

cairo_t *cairo_reference(cairo_t *cr)
{
	if (!cr)
		return NULL;
	cr->ref_count++;
	return cr;
}

void cairo_destroy(cairo_t *cr)
{
	if (!cr)
		return;
	if (--cr->ref_count > 0)
		return;
	if (cr->builder)
		gsk_path_builder_unref(cr->builder);
	if (cr->snapshot)
		g_object_unref(cr->snapshot);
	g_free(cr);
}

void cairo_set_source_rgba(cairo_t *cr, double red, double green, double blue, double alpha)
{
	if (!cr)
		return;
	cr->r = red < 0.0 ? 0.0 : (red > 1.0 ? 1.0 : red);
	cr->g = green < 0.0 ? 0.0 : (green > 1.0 ? 1.0 : green);
	cr->b = blue < 0.0 ? 0.0 : (blue > 1.0 ? 1.0 : blue);
	cr->a = alpha < 0.0 ? 0.0 : (alpha > 1.0 ? 1.0 : alpha);
}

void cairo_set_source_rgb(cairo_t *cr, double red, double green, double blue)
{
	cairo_set_source_rgba(cr, red, green, blue, 1.0);
}

void cairo_set_line_width(cairo_t *cr, double width)
{
	if (!cr)
		return;
	if (width < 0.0) {
		cr->status = CAIRO_STATUS_INVALID_STATUS;
		return;
	}
	cr->line_width = width;
}

double cairo_get_line_width(cairo_t *cr)
{
	return cr ? cr->line_width : 0.0;
}

void cairo_set_line_cap(cairo_t *cr, cairo_line_cap_t line_cap)
{
	if (cr)
		cr->line_cap = line_cap;
}

void cairo_set_line_join(cairo_t *cr, cairo_line_join_t line_join)
{
	if (cr)
		cr->line_join = line_join;
}

void cairo_set_fill_rule(cairo_t *cr, cairo_fill_rule_t fill_rule)
{
	if (cr)
		cr->fill_rule = fill_rule;
}

void cairo_move_to(cairo_t *cr, double x, double y)
{
	if (!cr || !cr->builder)
		return;
	gsk_path_builder_move_to(cr->builder, (float)x, (float)y);
	cr->has_current = TRUE;
	cr->cur_x = x;
	cr->cur_y = y;
}

void cairo_line_to(cairo_t *cr, double x, double y)
{
	if (!cr || !cr->builder)
		return;
	if (!cr->has_current)
		cairo_move_to(cr, 0.0, 0.0);
	gsk_path_builder_line_to(cr->builder, (float)x, (float)y);
	cr->cur_x = x;
	cr->cur_y = y;
}

void cairo_rel_move_to(cairo_t *cr, double dx, double dy)
{
	if (cr)
		cairo_move_to(cr, cr->cur_x + dx, cr->cur_y + dy);
}

void cairo_rel_line_to(cairo_t *cr, double dx, double dy)
{
	if (cr)
		cairo_line_to(cr, cr->cur_x + dx, cr->cur_y + dy);
}

void cairo_arc(cairo_t *cr, double xc, double yc, double radius, double angle1,
	       double angle2)
{
	if (!cr || !cr->builder)
		return;
	if (radius < 0.0) {
		cr->status = CAIRO_STATUS_INVALID_STATUS;
		return;
	}
	if (radius == 0.0) {
		cairo_line_to(cr, xc, yc);
		return;
	}
	if (angle2 < angle1)
		angle2 += 2.0 * G_PI;
	double span = angle2 - angle1;
	if (span > 2.0 * G_PI)
		span = 2.0 * G_PI;
	double sx = xc + radius * cos(angle1);
	double sy = yc + radius * sin(angle1);
	if (!cr->has_current)
		cairo_move_to(cr, sx, sy);
	else
		cairo_line_to(cr, sx, sy);
	int steps = (int)ceil(fabs(span) / (2.0 * G_PI) * 64.0);
	if (steps < 2)
		steps = 2;
	for (int i = 1; i <= steps; i++) {
		double t = angle1 + span * (double)i / (double)steps;
		cairo_line_to(cr, xc + radius * cos(t), yc + radius * sin(t));
	}
}

void cairo_close_path(cairo_t *cr)
{
	if (!cr || !cr->builder)
		return;
	gsk_path_builder_close(cr->builder);
	cr->has_current = FALSE;
}

void cairo_new_path(cairo_t *cr)
{
	if (cr)
		cairo_clear_path(cr);
}

void cairo_new_sub_path(cairo_t *cr)
{
	if (cr)
		cr->has_current = FALSE;
}

static GskPath *cairo_take_path(cairo_t *cr, gboolean preserve)
{
	if (!cr || !cr->builder)
		return NULL;
	GskPath *path = gsk_path_builder_to_path(cr->builder);
	if (preserve)
		gsk_path_builder_add_path(cr->builder, path);
	else
		cr->has_current = FALSE;
	return path;
}

static void cairo_emit(cairo_t *cr, gboolean stroke, gboolean preserve)
{
	if (!cr || !cr->snapshot || !cr->builder)
		return;
	GskPath *path = cairo_take_path(cr, preserve);
	if (!path)
		return;
	GdkRGBA color = { (float)cr->r, (float)cr->g, (float)cr->b, (float)cr->a };
	if (stroke) {
		GskStroke *s = gsk_stroke_new((float)cr->line_width);
		GskLineCap cap = GSK_LINE_CAP_BUTT;
		if (cr->line_cap == CAIRO_LINE_CAP_ROUND)
			cap = GSK_LINE_CAP_ROUND;
		else if (cr->line_cap == CAIRO_LINE_CAP_SQUARE)
			cap = GSK_LINE_CAP_SQUARE;
		gsk_stroke_set_line_cap(s, cap);
		GskLineJoin join = GSK_LINE_JOIN_MITER;
		if (cr->line_join == CAIRO_LINE_JOIN_ROUND)
			join = GSK_LINE_JOIN_ROUND;
		else if (cr->line_join == CAIRO_LINE_JOIN_BEVEL)
			join = GSK_LINE_JOIN_BEVEL;
		gsk_stroke_set_line_join(s, join);
		gtk_snapshot_append_stroke(cr->snapshot, path, s, &color);
		gsk_stroke_free(s);
	} else {
		GskFillRule rule = cr->fill_rule == CAIRO_FILL_RULE_EVEN_ODD ?
					   GSK_FILL_RULE_EVEN_ODD : GSK_FILL_RULE_WINDING;
		gtk_snapshot_append_fill(cr->snapshot, path, rule, &color);
	}
	gsk_path_unref(path);
}

void cairo_fill(cairo_t *cr)
{
	cairo_emit(cr, FALSE, FALSE);
}

void cairo_fill_preserve(cairo_t *cr)
{
	cairo_emit(cr, FALSE, TRUE);
}

void cairo_stroke(cairo_t *cr)
{
	cairo_emit(cr, TRUE, FALSE);
}

void cairo_stroke_preserve(cairo_t *cr)
{
	cairo_emit(cr, TRUE, TRUE);
}

cairo_status_t cairo_status(cairo_t *cr)
{
	return cr ? cr->status : CAIRO_STATUS_NULL_POINTER;
}

/* ------------------------------------------------------------------ */
/* GtkSnapshot.append_cairo                                            */
/* ------------------------------------------------------------------ */

cairo_t *gtk_snapshot_append_cairo(GtkSnapshot *snapshot, const graphene_rect_t *bounds)
{
	g_return_val_if_fail(GDK_IS_SNAPSHOT(snapshot), NULL);
	g_return_val_if_fail(bounds != NULL, NULL);
	return dtk_cairo_new_for_snapshot(snapshot);
}

/* ------------------------------------------------------------------ */
/* Minimal Cairo-GObject boxed types                                   */
/* ------------------------------------------------------------------ */

static gpointer cairo_context_boxed_copy(gpointer src)
{
	return src ? cairo_reference(src) : NULL;
}

static void cairo_context_boxed_free(gpointer data)
{
	cairo_destroy(data);
}

GType cairo_gobject_context_get_type(void)
{
	static gsize id;
	if (g_once_init_enter(&id)) {
		GType t = g_boxed_type_register_static("DtkCairoContext",
						       cairo_context_boxed_copy,
						       cairo_context_boxed_free);
		g_once_init_leave(&id, t);
	}
	return (GType)id;
}

static gpointer cairo_surface_boxed_copy(gpointer src)
{
	return src;
}

static void cairo_surface_boxed_free(gpointer data)
{
	(void)data;
}

GType cairo_gobject_surface_get_type(void)
{
	static gsize id;
	if (g_once_init_enter(&id)) {
		GType t = g_boxed_type_register_static("DtkCairoSurface",
						       cairo_surface_boxed_copy,
						       cairo_surface_boxed_free);
		g_once_init_leave(&id, t);
	}
	return (GType)id;
}
