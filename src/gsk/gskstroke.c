/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK GSK stroke parameters. */
#include "gsk-path-private.h"

#include <math.h>
#include <string.h>

static gpointer stroke_boxed_copy(gpointer p)
{
	return gsk_stroke_copy(p);
}

static void stroke_boxed_free(gpointer p)
{
	gsk_stroke_free(p);
}

GType gsk_stroke_get_type(void)
{
	static gsize id;
	if (g_once_init_enter(&id)) {
		GType t = g_boxed_type_register_static("GskStroke", stroke_boxed_copy,
						       stroke_boxed_free);
		g_once_init_leave(&id, t);
	}
	return (GType)id;
}

GskStroke *gsk_stroke_new(float line_width)
{
	g_return_val_if_fail(line_width >= 0.0f, NULL);
	GskStroke *self = g_new0(GskStroke, 1);
	self->line_width = line_width;
	self->line_cap = GSK_LINE_CAP_BUTT;
	self->line_join = GSK_LINE_JOIN_MITER;
	self->miter_limit = 4.0f;
	return self;
}

GskStroke *gsk_stroke_copy(const GskStroke *other)
{
	g_return_val_if_fail(other != NULL, NULL);
	GskStroke *self = g_new(GskStroke, 1);
	*self = *other;
	self->dash = NULL;
	self->n_dash = 0;
	if (other->dash && other->n_dash > 0) {
		self->dash = g_memdup2(other->dash, sizeof(float) * other->n_dash);
		self->n_dash = other->n_dash;
	}
	return self;
}

void gsk_stroke_free(GskStroke *self)
{
	if (!self)
		return;
	g_free(self->dash);
	g_free(self);
}

gboolean gsk_stroke_equal(gconstpointer stroke1, gconstpointer stroke2)
{
	if (stroke1 == stroke2)
		return TRUE;
	if (!stroke1 || !stroke2)
		return FALSE;
	const GskStroke *a = stroke1, *b = stroke2;
	if (a->line_width != b->line_width || a->line_cap != b->line_cap ||
	    a->line_join != b->line_join || a->miter_limit != b->miter_limit ||
	    a->n_dash != b->n_dash || a->dash_offset != b->dash_offset)
		return FALSE;
	for (gsize i = 0; i < a->n_dash; i++) {
		if (a->dash[i] != b->dash[i])
			return FALSE;
	}
	return TRUE;
}

void gsk_stroke_set_line_width(GskStroke *self, float line_width)
{
	g_return_if_fail(self != NULL);
	g_return_if_fail(line_width >= 0.0f);
	self->line_width = line_width;
}

float gsk_stroke_get_line_width(const GskStroke *self)
{
	g_return_val_if_fail(self != NULL, 0.0f);
	return self->line_width;
}

void gsk_stroke_set_line_cap(GskStroke *self, GskLineCap line_cap)
{
	g_return_if_fail(self != NULL);
	self->line_cap = line_cap;
}

GskLineCap gsk_stroke_get_line_cap(const GskStroke *self)
{
	g_return_val_if_fail(self != NULL, GSK_LINE_CAP_BUTT);
	return self->line_cap;
}

void gsk_stroke_set_line_join(GskStroke *self, GskLineJoin line_join)
{
	g_return_if_fail(self != NULL);
	self->line_join = line_join;
}

GskLineJoin gsk_stroke_get_line_join(const GskStroke *self)
{
	g_return_val_if_fail(self != NULL, GSK_LINE_JOIN_MITER);
	return self->line_join;
}

void gsk_stroke_set_miter_limit(GskStroke *self, float limit)
{
	g_return_if_fail(self != NULL);
	g_return_if_fail(limit >= 0.0f);
	self->miter_limit = limit;
}

float gsk_stroke_get_miter_limit(const GskStroke *self)
{
	g_return_val_if_fail(self != NULL, 4.0f);
	return self->miter_limit;
}

void gsk_stroke_set_dash(GskStroke *self, const float *dash, gsize n_dash)
{
	g_return_if_fail(self != NULL);
	g_return_if_fail(dash != NULL || n_dash == 0);
	double total = 0.0;
	for (gsize i = 0; i < n_dash; i++) {
		if (!(dash[i] >= 0.0f)) { /* catches NaN and negatives */
			g_critical("invalid value in dash array at position %zu", i);
			return;
		}
		total += dash[i];
	}
	g_free(self->dash);
	self->dash = NULL;
	self->n_dash = 0;
	if (n_dash > 0) {
		self->dash = g_memdup2(dash, sizeof(float) * n_dash);
		self->n_dash = n_dash;
	}
	self->dash_total = total;
}

const float *gsk_stroke_get_dash(const GskStroke *self, gsize *n_dash)
{
	g_return_val_if_fail(self != NULL, NULL);
	g_return_val_if_fail(n_dash != NULL, NULL);
	*n_dash = self->n_dash;
	return self->dash;
}

void gsk_stroke_set_dash_offset(GskStroke *self, float offset)
{
	g_return_if_fail(self != NULL);
	self->dash_offset = offset;
}

float gsk_stroke_get_dash_offset(const GskStroke *self)
{
	g_return_val_if_fail(self != NULL, 0.0f);
	return self->dash_offset;
}
