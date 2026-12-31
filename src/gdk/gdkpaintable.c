/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK GdkPaintable interface implementation.
 *
 * Provides the public entry points, default vfunc implementations and the
 * simple empty paintable constructor for #GdkPaintable.
 */
#include <gdk/gdk.h>

#include <math.h>

G_DEFINE_INTERFACE(GdkPaintable, gdk_paintable, G_TYPE_OBJECT)

enum {
	PAINTABLE_SIGNAL_INVALIDATE_CONTENTS,
	PAINTABLE_SIGNAL_INVALIDATE_SIZE,
	PAINTABLE_N_SIGNALS
};

static guint paintable_signals[PAINTABLE_N_SIGNALS];

static void gdk_paintable_default_snapshot(GdkPaintable *paintable, GdkSnapshot *snapshot,
					   double width, double height)
{
	(void)paintable;
	(void)snapshot;
	(void)width;
	(void)height;
}

static GdkPaintable *gdk_paintable_default_get_current_image(GdkPaintable *paintable)
{
	return g_object_ref(paintable);
}

static GdkPaintableFlags gdk_paintable_default_get_flags(GdkPaintable *paintable)
{
	(void)paintable;
	return (GdkPaintableFlags)0;
}

static int gdk_paintable_default_get_intrinsic_width(GdkPaintable *paintable)
{
	(void)paintable;
	return 0;
}

static int gdk_paintable_default_get_intrinsic_height(GdkPaintable *paintable)
{
	(void)paintable;
	return 0;
}

static double gdk_paintable_default_get_intrinsic_aspect_ratio(GdkPaintable *paintable)
{
	int width = gdk_paintable_get_intrinsic_width(paintable);
	int height = gdk_paintable_get_intrinsic_height(paintable);
	if (width <= 0 || height <= 0)
		return 0.0;
	return (double)width / (double)height;
}

static void gdk_paintable_default_init(GdkPaintableInterface *iface)
{
	iface->snapshot = gdk_paintable_default_snapshot;
	iface->get_current_image = gdk_paintable_default_get_current_image;
	iface->get_flags = gdk_paintable_default_get_flags;
	iface->get_intrinsic_width = gdk_paintable_default_get_intrinsic_width;
	iface->get_intrinsic_height = gdk_paintable_default_get_intrinsic_height;
	iface->get_intrinsic_aspect_ratio = gdk_paintable_default_get_intrinsic_aspect_ratio;

	paintable_signals[PAINTABLE_SIGNAL_INVALIDATE_CONTENTS] =
		g_signal_new("invalidate-contents", GDK_TYPE_PAINTABLE, G_SIGNAL_RUN_LAST, 0, NULL,
			     NULL, NULL, G_TYPE_NONE, 0);
	paintable_signals[PAINTABLE_SIGNAL_INVALIDATE_SIZE] =
		g_signal_new("invalidate-size", GDK_TYPE_PAINTABLE, G_SIGNAL_RUN_LAST, 0, NULL,
			     NULL, NULL, G_TYPE_NONE, 0);
}

static GdkPaintableInterface *paintable_iface(GdkPaintable *paintable)
{
	if (!paintable || !GDK_IS_PAINTABLE(paintable))
		return NULL;
	return GDK_PAINTABLE_GET_IFACE(paintable);
}

void gdk_paintable_snapshot(GdkPaintable *paintable, GdkSnapshot *snapshot, double width,
			    double height)
{
	GdkPaintableInterface *iface = paintable_iface(paintable);
	g_return_if_fail(iface != NULL);
	g_return_if_fail(snapshot != NULL);
	if (width <= 0.0 || height <= 0.0)
		return;
	if (iface->snapshot)
		iface->snapshot(paintable, snapshot, width, height);
}

GdkPaintable *gdk_paintable_get_current_image(GdkPaintable *paintable)
{
	GdkPaintableInterface *iface = paintable_iface(paintable);
	g_return_val_if_fail(iface != NULL, NULL);
	GdkPaintableFlags flags = gdk_paintable_get_flags(paintable);
	if ((flags & GDK_PAINTABLE_STATIC_SIZE) && (flags & GDK_PAINTABLE_STATIC_CONTENTS))
		return g_object_ref(paintable);
	if (iface->get_current_image)
		return iface->get_current_image(paintable);
	return g_object_ref(paintable);
}

GdkPaintableFlags gdk_paintable_get_flags(GdkPaintable *paintable)
{
	GdkPaintableInterface *iface = paintable_iface(paintable);
	g_return_val_if_fail(iface != NULL, 0);
	if (iface->get_flags)
		return iface->get_flags(paintable);
	return 0;
}

int gdk_paintable_get_intrinsic_width(GdkPaintable *paintable)
{
	GdkPaintableInterface *iface = paintable_iface(paintable);
	g_return_val_if_fail(iface != NULL, 0);
	if (iface->get_intrinsic_width)
		return iface->get_intrinsic_width(paintable);
	return 0;
}

int gdk_paintable_get_intrinsic_height(GdkPaintable *paintable)
{
	GdkPaintableInterface *iface = paintable_iface(paintable);
	g_return_val_if_fail(iface != NULL, 0);
	if (iface->get_intrinsic_height)
		return iface->get_intrinsic_height(paintable);
	return 0;
}

double gdk_paintable_get_intrinsic_aspect_ratio(GdkPaintable *paintable)
{
	GdkPaintableInterface *iface = paintable_iface(paintable);
	g_return_val_if_fail(iface != NULL, 0.0);
	if (iface->get_intrinsic_aspect_ratio)
		return iface->get_intrinsic_aspect_ratio(paintable);
	int width = gdk_paintable_get_intrinsic_width(paintable);
	int height = gdk_paintable_get_intrinsic_height(paintable);
	if (width <= 0 || height <= 0)
		return 0.0;
	return (double)width / (double)height;
}

void gdk_paintable_compute_concrete_size(GdkPaintable *paintable, double specified_width,
					 double specified_height, double default_width,
					 double default_height, double *concrete_width,
					 double *concrete_height)
{
	g_return_if_fail(GDK_IS_PAINTABLE(paintable));
	g_return_if_fail(specified_width >= 0.0);
	g_return_if_fail(specified_height >= 0.0);
	g_return_if_fail(default_width > 0.0);
	g_return_if_fail(default_height > 0.0);
	g_return_if_fail(concrete_width != NULL);
	g_return_if_fail(concrete_height != NULL);

	if (specified_width > 0.0 && specified_height > 0.0) {
		*concrete_width = specified_width;
		*concrete_height = specified_height;
		return;
	}
	double image_width = (double)gdk_paintable_get_intrinsic_width(paintable);
	double image_height = (double)gdk_paintable_get_intrinsic_height(paintable);
	double image_aspect = gdk_paintable_get_intrinsic_aspect_ratio(paintable);

	if (specified_width <= 0.0 && specified_height <= 0.0) {
		if (image_aspect > 0.0 && image_width <= 0.0 && image_height <= 0.0) {
			if (image_aspect * default_height > default_width) {
				*concrete_width = default_width;
				*concrete_height = default_width / image_aspect;
			} else {
				*concrete_width = default_height * image_aspect;
				*concrete_height = default_height;
			}
		} else {
			if (image_width > 0.0)
				*concrete_width = image_width;
			else if (image_aspect > 0.0)
				*concrete_width = image_height * image_aspect;
			else
				*concrete_width = default_width;
			if (image_height > 0.0)
				*concrete_height = image_height;
			else if (image_aspect > 0.0)
				*concrete_height = image_width / image_aspect;
			else
				*concrete_height = default_height;
		}
		return;
	}
	if (specified_width > 0.0) {
		*concrete_width = specified_width;
		if (image_aspect > 0.0)
			*concrete_height = specified_width / image_aspect;
		else if (image_height > 0.0)
			*concrete_height = image_height;
		else
			*concrete_height = default_height;
	} else {
		*concrete_height = specified_height;
		if (image_aspect > 0.0)
			*concrete_width = specified_height * image_aspect;
		else if (image_width > 0.0)
			*concrete_width = image_width;
		else
			*concrete_width = default_width;
	}
}

void gdk_paintable_invalidate_contents(GdkPaintable *paintable)
{
	g_return_if_fail(GDK_IS_PAINTABLE(paintable));
	/* DTK's signal lookup walks the class hierarchy (not interfaces), so
	 * concrete types may register matching signals; fall back to the
	 * interface signal id when only the interface registered one. */
	guint id = g_signal_lookup("invalidate-contents", G_OBJECT_TYPE(paintable));
	if (!id)
		id = paintable_signals[PAINTABLE_SIGNAL_INVALIDATE_CONTENTS];
	if (id)
		g_signal_emit(paintable, id, 0);
}

void gdk_paintable_invalidate_size(GdkPaintable *paintable)
{
	g_return_if_fail(GDK_IS_PAINTABLE(paintable));
	guint id = g_signal_lookup("invalidate-size", G_OBJECT_TYPE(paintable));
	if (!id)
		id = paintable_signals[PAINTABLE_SIGNAL_INVALIDATE_SIZE];
	if (id)
		g_signal_emit(paintable, id, 0);
}

/* ------------------------------------------------------------------ */
/* Empty paintable                                                     */
/* ------------------------------------------------------------------ */

#define GDK_TYPE_EMPTY_PAINTABLE (gdk_empty_paintable_get_type())
G_DECLARE_FINAL_TYPE(GdkEmptyPaintable, gdk_empty_paintable, GDK, EMPTY_PAINTABLE, GObject)

struct _GdkEmptyPaintable {
	GObject parent_instance;
	int width;
	int height;
};

static void gdk_empty_paintable_paintable_init(GdkPaintableInterface *iface);
static GdkPaintableFlags empty_get_flags(GdkPaintable *paintable);
static int empty_get_width(GdkPaintable *paintable);
static int empty_get_height(GdkPaintable *paintable);

G_DEFINE_TYPE_WITH_CODE(GdkEmptyPaintable, gdk_empty_paintable, G_TYPE_OBJECT,
			G_IMPLEMENT_INTERFACE(GDK_TYPE_PAINTABLE,
					      gdk_empty_paintable_paintable_init))

static void gdk_empty_paintable_paintable_init(GdkPaintableInterface *iface)
{
	iface->get_flags = empty_get_flags;
	iface->get_intrinsic_width = empty_get_width;
	iface->get_intrinsic_height = empty_get_height;
}

static GdkPaintableFlags empty_get_flags(GdkPaintable *paintable)
{
	(void)paintable;
	return GDK_PAINTABLE_STATIC_SIZE | GDK_PAINTABLE_STATIC_CONTENTS;
}

static int empty_get_width(GdkPaintable *paintable)
{
	return GDK_EMPTY_PAINTABLE(paintable)->width;
}

static int empty_get_height(GdkPaintable *paintable)
{
	return GDK_EMPTY_PAINTABLE(paintable)->height;
}

static void gdk_empty_paintable_class_init(GdkEmptyPaintableClass *klass)
{
	(void)klass;
}

static void gdk_empty_paintable_init(GdkEmptyPaintable *self)
{
	self->width = 0;
	self->height = 0;
}

GdkPaintable *gdk_paintable_new_empty(int intrinsic_width, int intrinsic_height)
{
	GdkEmptyPaintable *self = g_object_new(GDK_TYPE_EMPTY_PAINTABLE, NULL);
	self->width = intrinsic_width > 0 ? intrinsic_width : 0;
	self->height = intrinsic_height > 0 ? intrinsic_height : 0;
	return GDK_PAINTABLE(self);
}
