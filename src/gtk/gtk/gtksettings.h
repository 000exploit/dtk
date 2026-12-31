/* SPDX-License-Identifier: LGPL-2.1-or-later */
#ifndef __GTK_SETTINGS_H__
#define __GTK_SETTINGS_H__
#include <gtk/gtkwidget.h>
G_BEGIN_DECLS
#ifndef DTK_PUBLIC
#define DTK_PUBLIC __attribute__((__visibility__("default")))
#endif
#define GTK_TYPE_SETTINGS (gtk_settings_get_type())
DTK_PUBLIC GType gtk_settings_get_type(void);
G_DECLARE_FINAL_TYPE(GtkSettings, gtk_settings, GTK, SETTINGS, GObject)
DTK_PUBLIC GtkSettings *gtk_settings_get_default(void);
DTK_PUBLIC GtkSettings *gtk_settings_get_for_display(GdkDisplay *display);
DTK_PUBLIC void gtk_settings_reset_property(GtkSettings *settings, const char *name);
DTK_PUBLIC void gtk_settings_set_string_property(GtkSettings *settings, const char *name,
						 const char *v_string, const char *origin);
G_END_DECLS
#endif
