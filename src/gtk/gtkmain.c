/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK GTK initialization.
 *
 * gtk_init() opens the default GDK display (headless unless GDK_BACKEND or
 * DTK_GDK_BACKEND selects another compiled-in backend). GTK 4 has no
 * gtk_main()/gtk_main_quit(); use GMainLoop or gdk_display_sync() for
 * deterministic headless tests.
 */
#include "gtk-private.h"

#include <stdlib.h>

static gboolean gtk_initialized;

gboolean gtk_init_check(void)
{
	if (gtk_initialized)
		return TRUE;
	GdkDisplay *display = gdk_display_get_default();
	if (!display)
		return FALSE;
	gtk_initialized = TRUE;
	return TRUE;
}

void gtk_init(void)
{
	if (!gtk_init_check()) {
		g_warning("gtk_init: failed to open a GDK display");
		exit(1);
	}
}

gboolean gtk_is_initialized(void)
{
	return gtk_initialized;
}

void gtk_disable_setlocale(void)
{
}

guint gtk_get_major_version(void)
{
	return GTK_MAJOR_VERSION;
}

guint gtk_get_minor_version(void)
{
	return GTK_MINOR_VERSION;
}

guint gtk_get_micro_version(void)
{
	return GTK_MICRO_VERSION;
}

guint gtk_get_binary_age(void)
{
	return 0;
}

guint gtk_get_interface_age(void)
{
	return 0;
}

const char *gtk_check_version(guint required_major, guint required_minor,
			      guint required_micro)
{
	if (GTK_CHECK_VERSION(required_major, required_minor, required_micro))
		return NULL;
	return "GTK version too old";
}
