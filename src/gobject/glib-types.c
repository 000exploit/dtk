/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* Boxed GTypes for GLib-owned values. */
#include <glib-object.h>

GType g_uri_get_type(void)
{
	static gsize id = 0;
	if (g_once_init_enter(&id))
		g_once_init_leave(&id, g_boxed_type_register_static("GUri",
			(GBoxedCopyFunc)(void (*)(void))g_uri_ref,
			(GBoxedFreeFunc)(void (*)(void))g_uri_unref));
	return (GType)id;
}

GType g_bytes_get_type(void)
{
	static gsize id = 0;
	if (g_once_init_enter(&id))
		g_once_init_leave(&id, g_boxed_type_register_static("GBytes",
			(GBoxedCopyFunc)(void (*)(void))g_bytes_ref,
			(GBoxedFreeFunc)(void (*)(void))g_bytes_unref));
	return (GType)id;
}

GType g_error_get_type(void)
{
	static gsize id = 0;
	if (g_once_init_enter(&id))
		g_once_init_leave(&id, g_boxed_type_register_static("GError",
			(GBoxedCopyFunc)(void (*)(void))g_error_copy,
			(GBoxedFreeFunc)(void (*)(void))g_error_free));
	return (GType)id;
}

GType g_hash_table_get_type(void)
{
	static gsize id = 0;
	if (g_once_init_enter(&id))
		g_once_init_leave(&id, g_boxed_type_register_static("GHashTable",
			(GBoxedCopyFunc)(void (*)(void))g_hash_table_ref,
			(GBoxedFreeFunc)(void (*)(void))g_hash_table_unref));
	return (GType)id;
}

static gpointer dtk_strv_boxed_copy(gpointer v)
{
	return g_strdupv((gchar **)v);
}

GType g_strv_get_type(void)
{
	static gsize id = 0;
	if (g_once_init_enter(&id))
		g_once_init_leave(&id, g_boxed_type_register_static("GStrv",
			dtk_strv_boxed_copy, (GBoxedFreeFunc)(void (*)(void))g_strfreev));
	return (GType)id;
}

GType g_date_time_get_type(void)
{
	static gsize id = 0;
	if (g_once_init_enter(&id))
		g_once_init_leave(&id, g_boxed_type_register_static("GDateTime",
			(GBoxedCopyFunc)(void (*)(void))g_date_time_ref,
			(GBoxedFreeFunc)(void (*)(void))g_date_time_unref));
	return (GType)id;
}
