/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK GtkIconTheme, source-compatible with GTK 4.24
 * gtk/gtkicontheme.h (original API design by Red Hat, 2002-2003;
 * https://gitlab.gnome.org/GNOME/gtk/-/blob/main/gtk/gtkicontheme.h).
 */
#ifndef __GTK_ICON_THEME_H__
#define __GTK_ICON_THEME_H__

#if !defined (__GTK_H_INSIDE__) && !defined (GTK_COMPILATION)
#error "Only <gtk/gtk.h> can be included directly."
#endif

#include <gdk/gdk.h>
#include <gtk/gtkenums.h>
#include <gtk/gtkiconpaintable.h>

G_BEGIN_DECLS

/**
 * SECTION:gtkicontheme
 * @title: Icon Theme
 * @short_description: Looking up icons by name
 *
 * #GtkIconTheme provides a facility for looking up icons by name and size.
 * Icons are searched in an icon theme directory (using index.theme metadata,
 * inherited themes and the hicolor fallback), in search path directories and
 * in GResource trees added with gtk_icon_theme_add_resource_path().
 */

/**
 * GtkIconTheme:
 *
 * An icon theme object.
 *
 * Since: 4.0
 */
typedef struct _GtkIconTheme GtkIconTheme;

/**
 * GTK_TYPE_ICON_THEME:
 *
 * Gets the #GType of #GtkIconTheme.
 *
 * Since: 4.0
 */
#define GTK_TYPE_ICON_THEME (gtk_icon_theme_get_type())
/**
 * GTK_ICON_THEME:
 * @obj: an object to cast
 *
 * Casts @obj to #GtkIconTheme.
 *
 * Since: 4.0
 */
#define GTK_ICON_THEME(obj) \
	(G_TYPE_CHECK_INSTANCE_CAST((obj), GTK_TYPE_ICON_THEME, GtkIconTheme))
/**
 * GTK_IS_ICON_THEME:
 * @obj: an object to test
 *
 * Checks whether @obj is a #GtkIconTheme.
 *
 * Since: 4.0
 */
#define GTK_IS_ICON_THEME(obj) (G_TYPE_CHECK_INSTANCE_TYPE((obj), GTK_TYPE_ICON_THEME))

/**
 * GtkIconLookupFlags:
 * @GTK_ICON_LOOKUP_NONE: perform a regular lookup
 * @GTK_ICON_LOOKUP_FORCE_REGULAR: try to always load regular icons, even
 *   when symbolic icon names are given
 * @GTK_ICON_LOOKUP_FORCE_SYMBOLIC: try to always load symbolic icons, even
 *   when regular icon names are given
 * @GTK_ICON_LOOKUP_PRELOAD: start loading the texture in the background so
 *   it is ready when later needed
 *
 * Used to specify options for gtk_icon_theme_lookup_icon().
 */
typedef enum {
	GTK_ICON_LOOKUP_NONE = 0,
	GTK_ICON_LOOKUP_FORCE_REGULAR = 1 << 0,
	GTK_ICON_LOOKUP_FORCE_SYMBOLIC = 1 << 1,
	GTK_ICON_LOOKUP_PRELOAD = 1 << 2
} GtkIconLookupFlags;

/**
 * GTK_ICON_THEME_ERROR:
 *
 * The `GQuark` used for #GtkIconThemeError errors.
 */
#define GTK_ICON_THEME_ERROR gtk_icon_theme_error_quark()

/**
 * GtkIconThemeError:
 * @GTK_ICON_THEME_NOT_FOUND: the icon specified does not exist in the theme
 * @GTK_ICON_THEME_FAILED: an unspecified error occurred
 *
 * Error codes for #GtkIconTheme operations.
 */
typedef enum {
	GTK_ICON_THEME_NOT_FOUND,
	GTK_ICON_THEME_FAILED
} GtkIconThemeError;

/**
 * gtk_icon_theme_error_quark:
 *
 * Registers an error quark for #GtkIconTheme errors.
 *
 * Returns: the error quark
 *
 * Since: 4.0
 */
DTK_PUBLIC GQuark gtk_icon_theme_error_quark(void);

/**
 * gtk_icon_theme_get_type:
 *
 * Returns the #GType identifier for #GtkIconTheme.
 *
 * Returns: the #GType of #GtkIconTheme
 *
 * Since: 4.0
 */
DTK_PUBLIC GType gtk_icon_theme_get_type(void);

/**
 * gtk_icon_theme_new:
 *
 * Creates a new icon theme object.
 *
 * Returns: (transfer full): a new #GtkIconTheme
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkIconTheme *gtk_icon_theme_new(void);

/**
 * gtk_icon_theme_get_for_display:
 * @display: a #GdkDisplay
 *
 * Gets the icon theme object associated with @display.
 *
 * Returns: (transfer none): a unique #GtkIconTheme associated with @display
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkIconTheme *gtk_icon_theme_get_for_display(GdkDisplay *display);

/**
 * gtk_icon_theme_get_display:
 * @self: a #GtkIconTheme
 *
 * Returns the display that @self was created for.
 *
 * Returns: (nullable) (transfer none): the display of @self
 *
 * Since: 4.0
 */
DTK_PUBLIC GdkDisplay *gtk_icon_theme_get_display(GtkIconTheme *self);

/**
 * gtk_icon_theme_set_search_path:
 * @self: a #GtkIconTheme
 * @path: (array zero-terminated=1) (nullable): %NULL-terminated array of
 *   directories that are searched for icon themes
 *
 * Sets the search path for the icon theme object.
 *
 * When looking for an icon theme, DTK searches for a subdirectory of one or
 * more of the directories in @path with the same name as the icon theme
 * containing an index.theme file. Themes from multiple path elements are
 * combined to allow themes to be extended by adding icons in the user's home
 * directory.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_icon_theme_set_search_path(GtkIconTheme *self,
					       const char *const *path);

/**
 * gtk_icon_theme_get_search_path:
 * @self: a #GtkIconTheme
 *
 * Gets the current search path.
 *
 * Returns: (transfer full) (array zero-terminated=1) (nullable): a list of
 *   icon theme path directories
 *
 * Since: 4.0
 */
DTK_PUBLIC char **gtk_icon_theme_get_search_path(GtkIconTheme *self);

/**
 * gtk_icon_theme_add_search_path:
 * @self: a #GtkIconTheme
 * @path: directory name to append to the icon search path
 *
 * Appends a directory to the search path.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_icon_theme_add_search_path(GtkIconTheme *self, const char *path);

/**
 * gtk_icon_theme_set_resource_path:
 * @self: a #GtkIconTheme
 * @path: (array zero-terminated=1) (nullable): %NULL-terminated array of
 *   resource paths that are searched for icons
 *
 * Sets the resource paths that will be looked at when looking for icons,
 * similar to search paths.
 *
 * The resources are considered as part of the hicolor icon theme and must
 * be located in subdirectories that are defined in the hicolor icon theme,
 * such as `@path/16x16/actions/run.png` or `@path/scalable/actions/run.svg`.
 * Icons that are directly placed in the resource path instead of a
 * subdirectory are also considered as an ultimate fallback, like unthemed
 * icons.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_icon_theme_set_resource_path(GtkIconTheme *self,
						 const char *const *path);

/**
 * gtk_icon_theme_get_resource_path:
 * @self: a #GtkIconTheme
 *
 * Gets the current resource path.
 *
 * Returns: (transfer full) (array zero-terminated=1) (nullable): a list of
 *   resource paths
 *
 * Since: 4.0
 */
DTK_PUBLIC char **gtk_icon_theme_get_resource_path(GtkIconTheme *self);

/**
 * gtk_icon_theme_add_resource_path:
 * @self: a #GtkIconTheme
 * @path: a resource path
 *
 * Adds a resource path that will be looked at when looking for icons,
 * similar to search paths.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_icon_theme_add_resource_path(GtkIconTheme *self, const char *path);

/**
 * gtk_icon_theme_set_theme_name:
 * @self: a #GtkIconTheme
 * @theme_name: (nullable): name of the icon theme to use, or %NULL to unset
 *   a previously set custom theme
 *
 * Sets the name of the icon theme that the #GtkIconTheme object uses,
 * overriding system configuration.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_icon_theme_set_theme_name(GtkIconTheme *self, const char *theme_name);

/**
 * gtk_icon_theme_get_theme_name:
 * @self: a #GtkIconTheme
 *
 * Gets the current icon theme name.
 *
 * Returns: (transfer full): the current icon theme name
 *
 * Since: 4.0
 */
DTK_PUBLIC char *gtk_icon_theme_get_theme_name(GtkIconTheme *self);

/**
 * gtk_icon_theme_has_icon:
 * @self: a #GtkIconTheme
 * @icon_name: the name of an icon
 *
 * Checks whether an icon theme includes an icon for a particular name.
 *
 * Returns: %TRUE if @self includes an icon for @icon_name
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gtk_icon_theme_has_icon(GtkIconTheme *self, const char *icon_name);

/**
 * gtk_icon_theme_has_gicon:
 * @self: a #GtkIconTheme
 * @gicon: a #GIcon
 *
 * Checks whether an icon theme includes an icon for a particular #GIcon.
 *
 * Returns: %TRUE if @self includes an icon for @gicon
 *
 * Since: 4.2
 */
DTK_PUBLIC gboolean gtk_icon_theme_has_gicon(GtkIconTheme *self, GIcon *gicon);

/**
 * gtk_icon_theme_get_icon_sizes:
 * @self: a #GtkIconTheme
 * @icon_name: the name of an icon
 *
 * Returns an array of integers describing the sizes at which the icon is
 * available without scaling.
 *
 * A size of -1 means that the icon is available in a scalable format. The
 * array is zero-terminated.
 *
 * Returns: (array zero-terminated=1) (transfer full): a newly allocated
 *   array describing the sizes at which the icon is available
 *
 * Since: 4.0
 */
DTK_PUBLIC int *gtk_icon_theme_get_icon_sizes(GtkIconTheme *self, const char *icon_name);

/**
 * gtk_icon_theme_lookup_icon:
 * @self: a #GtkIconTheme
 * @icon_name: the name of the icon to look up
 * @fallbacks: (nullable) (array zero-terminated=1): fallback names
 * @size: desired icon size, in application pixels
 * @scale: the window scale this will be displayed on
 * @direction: text direction the icon will be displayed in
 * @flags: flags modifying the behavior of the icon lookup
 *
 * Looks up a named icon for a desired size and window scale, returning a
 * #GtkIconPaintable.
 *
 * If the available @icon_name is not available and @fallbacks are provided,
 * they will be tried in order. If no matching icon is found, a paintable
 * that renders the "missing icon" icon is returned.
 *
 * Returns: (transfer full): a #GtkIconPaintable containing information
 *   about the icon
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkIconPaintable *gtk_icon_theme_lookup_icon(GtkIconTheme *self,
							const char *icon_name,
							const char *fallbacks[],
							int size, int scale,
							GtkTextDirection direction,
							GtkIconLookupFlags flags);

/**
 * gtk_icon_theme_lookup_by_gicon:
 * @self: a #GtkIconTheme
 * @icon: the #GIcon to look up
 * @size: desired icon size, in application pixels
 * @scale: the desired scale
 * @direction: text direction the icon will be displayed in
 * @flags: flags modifying the behavior of the icon lookup
 *
 * Looks up an icon for a desired size and window scale from a #GIcon.
 *
 * Returns: (transfer full): a #GtkIconPaintable containing information
 *   about the icon
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkIconPaintable *gtk_icon_theme_lookup_by_gicon(GtkIconTheme *self, GIcon *icon,
							    int size, int scale,
							    GtkTextDirection direction,
							    GtkIconLookupFlags flags);

/**
 * gtk_icon_theme_get_icon_names:
 * @self: a #GtkIconTheme
 *
 * Lists the names of icons in the current icon theme.
 *
 * Returns: (array zero-terminated=1) (element-type utf8) (transfer full): a
 *   string array holding the names of all the icons in the theme
 *
 * Since: 4.0
 */
DTK_PUBLIC char **gtk_icon_theme_get_icon_names(GtkIconTheme *self);

G_DEFINE_AUTOPTR_CLEANUP_FUNC(GtkIconTheme, g_object_unref)

G_END_DECLS

#endif /* __GTK_ICON_THEME_H__ */
