/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * GType values for the public SVG enumerations. DTK's compact GObject
 * implementation has no enum/flags registration helpers, so the enum types
 * are registered as named boxed types carrying a single integer. They are
 * valid non-zero GTypes for source compatibility; properties use integer
 * specs internally.
 */
#define GTK_COMPILATION
#include <gtk/gtk.h>

static gpointer svg_flags_copy(gpointer boxed)
{
	if (!boxed)
		return NULL;
	GtkSvgFeatures *copy = g_new(GtkSvgFeatures, 1);
	*copy = *(const GtkSvgFeatures *)boxed;
	return copy;
}

static void svg_flags_free(gpointer boxed)
{
	g_free(boxed);
}

GType gtk_svg_features_get_type(void)
{
	static gsize id;
	if (g_once_init_enter(&id)) {
		GType t = g_boxed_type_register_static("GtkSvgFeatures", svg_flags_copy,
						       svg_flags_free);
		g_once_init_leave(&id, t);
	}
	return (GType)id;
}

GType gtk_svg_error_get_type(void)
{
	static gsize id;
	if (g_once_init_enter(&id)) {
		GType t = g_boxed_type_register_static("GtkSvgError", svg_flags_copy,
						       svg_flags_free);
		g_once_init_leave(&id, t);
	}
	return (GType)id;
}
