/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK GtkStyleProvider interface — source-compatible subset of GTK 4.
 *
 * The interface mirrors upstream gtkstyleprovider.h closely enough for
 * canonical GTK4 styling code to compile unchanged. DTK keeps provider
 * storage global because the toolkit has a single default display.
 */
#ifndef __GTK_STYLE_PROVIDER_H__
#define __GTK_STYLE_PROVIDER_H__

#include <glib-object.h>
#include <gdk/gdk.h>
#include <gtk/gtktypes.h>

/**
 * SECTION:gtkstyleprovider
 * @title: Style Providers
 * @short_description: Style information provider interface and priorities
 *
 * Style information provider interface and priorities
 *
 * Since: 4.0
 */

G_BEGIN_DECLS

#ifndef DTK_PUBLIC
#define DTK_PUBLIC __attribute__((__visibility__("default")))
#endif

/**
 * GTK_TYPE_STYLE_PROVIDER:
 *
 * Gets the #GType of #GtkStyleProvider.
 *
 * Since: 4.0
 */
#define GTK_TYPE_STYLE_PROVIDER (gtk_style_provider_get_type())

/**
 * GtkStyleProvider:
 *
 * Opaque type for style information providers. Implemented by
 * #GtkCssProvider; passed to
 * gtk_style_context_add_provider_for_display().
 *
 * Since: 4.0
 */
typedef struct _GtkStyleProvider GtkStyleProvider;

/**
 * GTK_STYLE_PROVIDER:
 * @o: a #GObject
 *
 * Casts @o to a #GtkStyleProvider.
 *
 * Since: 4.0
 */
#define GTK_STYLE_PROVIDER(o) \
	(G_TYPE_CHECK_INSTANCE_CAST((o), GTK_TYPE_STYLE_PROVIDER, GtkStyleProvider))
/**
 * GTK_IS_STYLE_PROVIDER:
 * @o: a #GObject
 *
 * Checks whether @o is a #GtkStyleProvider.
 *
 * Since: 4.0
 */
#define GTK_IS_STYLE_PROVIDER(o) \
	(G_TYPE_CHECK_INSTANCE_TYPE((o), GTK_TYPE_STYLE_PROVIDER))

/**
 * GTK_STYLE_PROVIDER_PRIORITY_FALLBACK:
 *
 * Priority for default style information used in the absence of themes.
 *
 * Since: 4.0
 */
#define GTK_STYLE_PROVIDER_PRIORITY_FALLBACK 1
/**
 * GTK_STYLE_PROVIDER_PRIORITY_THEME:
 *
 * Priority for theme style information.
 *
 * Since: 4.0
 */
#define GTK_STYLE_PROVIDER_PRIORITY_THEME 200
/**
 * GTK_STYLE_PROVIDER_PRIORITY_SETTINGS:
 *
 * Priority for style information provided via GtkSettings.
 *
 * Since: 4.0
 */
#define GTK_STYLE_PROVIDER_PRIORITY_SETTINGS 400
/**
 * GTK_STYLE_PROVIDER_PRIORITY_APPLICATION:
 *
 * Priority for application-specific style information.
 *
 * Since: 4.0
 */
#define GTK_STYLE_PROVIDER_PRIORITY_APPLICATION 600
/**
 * GTK_STYLE_PROVIDER_PRIORITY_USER:
 *
 * Priority for user style information (last word).
 *
 * Since: 4.0
 */
#define GTK_STYLE_PROVIDER_PRIORITY_USER 800

/**
 * gtk_style_provider_get_type:
 *
 * Returns the #GType identifier for #GtkStyleProvider.
 *
 * Since: 4.0
 */
DTK_PUBLIC GType gtk_style_provider_get_type(void);

/**
 * gtk_style_context_add_provider_for_display:
 * @display: a #GdkDisplay
 * @provider: a #GtkStyleProvider
 * @priority: the provider priority
 *
 * Adds @provider to the provider list of @display with @priority.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_style_context_add_provider_for_display(GdkDisplay *display,
							   GtkStyleProvider *provider,
							   guint priority);
/**
 * gtk_style_context_remove_provider_for_display:
 * @display: a #GdkDisplay
 * @provider: a #GtkStyleProvider
 *
 * Removes @provider from the provider list of @display.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_style_context_remove_provider_for_display(GdkDisplay *display,
							      GtkStyleProvider *provider);

G_DEFINE_AUTOPTR_CLEANUP_FUNC(GtkStyleProvider, g_object_unref)

G_END_DECLS

#endif /* __GTK_STYLE_PROVIDER_H__ */
