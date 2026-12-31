/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK Shell: first-class layer/shell host widget with wallpaper/background,
 * ordered named layers and hosted DtkShellWindow surfaces.
 * This is a DTK extension (namespace DtkShell/dtk_shell_*).
 */
#ifndef __DTK_SHELL_H__
#define __DTK_SHELL_H__

#include <gtk/gtk.h>
#include <dtk-shell/dtk-shell-window.h>

/**
 * SECTION:dtk-shell
 * @title: DtkShell
 * @short_description: Layer/window/background shell widget
 *
 * #DtkShell is a GtkWidget that hosts an ordered stack of named layers
 * (background/wallpaper, below-windows, windows, panels, overlays, OSK,
 * modal scrim/dialog, system/toasts and top HUD), plus #DtkShellWindow
 * surfaces embedded inside the shell. It is intended both for recovery and
 * kiosk UIs (full-area screen widgets with persistent status/nav chrome and
 * an on-screen keyboard) and for desktop-like multi-window tests/demos.
 *
 * A #DtkShell is normally set as the child of a #GtkWindow. Overlay widgets
 * owned by the root (popovers, modal AdwDialog sheets, tooltips) still render
 * above the shell's layers; shell windows themselves are laid out and
 * stacked inside the shell. The empty shell renders only its background.
 *
 * Since: 1.0
 */

G_BEGIN_DECLS

/**
 * DTK_TYPE_SHELL:
 *
 * Gets the #GType of #DtkShell.
 *
 * Since: 1.0
 */
#define DTK_TYPE_SHELL (dtk_shell_get_type())
/**
 * DTK_SHELL_TYPE:
 *
 * Alias for %DTK_TYPE_SHELL.
 *
 * Since: 1.0
 */
#define DTK_SHELL_TYPE DTK_TYPE_SHELL
/**
 * dtk_shell_get_type:
 *
 * Returns the #GType identifier for #DtkShell.
 *
 * Returns: the #GType of #DtkShell
 *
 * Since: 1.0
 */
DTK_PUBLIC GType dtk_shell_get_type(void);
/**
 * DtkShell:
 *
 * Shell widget hosting layers, background/wallpaper and shell windows.
 *
 * Since: 1.0
 */
G_DECLARE_DERIVABLE_TYPE(DtkShell, dtk_shell, DTK, SHELL, GtkWidget)

/**
 * DtkShellLayerFlags:
 * @DTK_SHELL_LAYER_NONE: default layer behavior
 * @DTK_SHELL_LAYER_INPUT_TRANSPARENT: the layer and its children are ignored by hit-testing
 * @DTK_SHELL_LAYER_MODAL: the layer paints a modal scrim and blocks lower layers
 * @DTK_SHELL_LAYER_NO_CLIP: children may paint outside their allocation
 *
 * Flags controlling a #DtkShell layer.
 *
 * Since: 1.0
 */
typedef enum {
	DTK_SHELL_LAYER_NONE = 0,
	DTK_SHELL_LAYER_INPUT_TRANSPARENT = 1 << 0,
	DTK_SHELL_LAYER_MODAL = 1 << 1,
	DTK_SHELL_LAYER_NO_CLIP = 1 << 2
} DtkShellLayerFlags;

/**
 * DtkShellBackgroundFit:
 * @DTK_SHELL_BACKGROUND_STRETCH: stretch the image to the shell bounds
 * @DTK_SHELL_BACKGROUND_COVER: scale to cover the shell, cropping overflow
 * @DTK_SHELL_BACKGROUND_CONTAIN: scale to fit inside the shell, letterboxing
 * @DTK_SHELL_BACKGROUND_TILE: repeat the image at its native size
 * @DTK_SHELL_BACKGROUND_CENTER: center the image at its native size
 * @DTK_SHELL_BACKGROUND_FILL: alias for @DTK_SHELL_BACKGROUND_STRETCH
 * @DTK_SHELL_BACKGROUND_FIT_STRETCH: alias for @DTK_SHELL_BACKGROUND_STRETCH
 * @DTK_SHELL_BACKGROUND_FIT_COVER: alias for @DTK_SHELL_BACKGROUND_COVER
 * @DTK_SHELL_BACKGROUND_FIT_CONTAIN: alias for @DTK_SHELL_BACKGROUND_CONTAIN
 * @DTK_SHELL_BACKGROUND_FIT_TILE: alias for @DTK_SHELL_BACKGROUND_TILE
 * @DTK_SHELL_BACKGROUND_FIT_CENTER: alias for @DTK_SHELL_BACKGROUND_CENTER
 *
 * Placement mode for a shell background texture or SVG.
 *
 * Since: 1.0
 */
typedef enum {
	DTK_SHELL_BACKGROUND_STRETCH,
	DTK_SHELL_BACKGROUND_COVER,
	DTK_SHELL_BACKGROUND_CONTAIN,
	DTK_SHELL_BACKGROUND_TILE,
	DTK_SHELL_BACKGROUND_CENTER,
	DTK_SHELL_BACKGROUND_FILL = DTK_SHELL_BACKGROUND_STRETCH,
	DTK_SHELL_BACKGROUND_FIT_STRETCH = DTK_SHELL_BACKGROUND_STRETCH,
	DTK_SHELL_BACKGROUND_FIT_COVER = DTK_SHELL_BACKGROUND_COVER,
	DTK_SHELL_BACKGROUND_FIT_CONTAIN = DTK_SHELL_BACKGROUND_CONTAIN,
	DTK_SHELL_BACKGROUND_FIT_TILE = DTK_SHELL_BACKGROUND_TILE,
	DTK_SHELL_BACKGROUND_FIT_CENTER = DTK_SHELL_BACKGROUND_CENTER
} DtkShellBackgroundFit;

/**
 * DtkShellClass:
 * @parent_class: parent class
 * @padding: reserved for future expansion
 *
 * Class structure of #DtkShell. The class is derivable so application-side
 * shells (such as recovery or kiosk shells built on DTK) can subclass it.
 *
 * Since: 1.0
 */
struct _DtkShellClass {
	GtkWidgetClass parent_class;

	gpointer padding[8];
};

/**
 * dtk_shell_new:
 *
 * Creates a new empty #DtkShell with its built-in layers.
 *
 * Returns: (transfer full): the new #DtkShell as a #GtkWidget
 *
 * Since: 1.0
 */
DTK_PUBLIC GtkWidget *dtk_shell_new(void);

/**
 * dtk_shell_add_layer:
 * @self: a #DtkShell
 * @name: unique layer name
 * @z_order: stacking order; lower values are below higher values
 * @flags: #DtkShellLayerFlags
 *
 * Adds a named layer. If a layer with @name already exists its z-order and
 * flags are updated and its widget is returned. Built-in layers are named
 * `background` (0), `below` (50), `windows` (100), `panels` (200),
 * `overlays` (300), `osk` (350), `modal` (400), `system` (500) and `top`
 * (600). Children can be parented to the returned container widget and fill
 * the layer.
 *
 * Returns: (transfer none) (nullable): the layer container widget
 *
 * Since: 1.0
 */
DTK_PUBLIC GtkWidget *dtk_shell_add_layer(DtkShell *self, const char *name, int z_order,
					  DtkShellLayerFlags flags);
/**
 * dtk_shell_remove_layer:
 * @self: a #DtkShell
 * @name: layer name
 *
 * Removes and destroys the named layer and its children.
 *
 * Returns: %TRUE if the layer existed
 *
 * Since: 1.0
 */
DTK_PUBLIC gboolean dtk_shell_remove_layer(DtkShell *self, const char *name);
/**
 * dtk_shell_get_layer:
 * @self: a #DtkShell
 * @name: layer name
 *
 * Returns the container widget of the named layer.
 *
 * Returns: (transfer none) (nullable): the layer widget
 *
 * Since: 1.0
 */
DTK_PUBLIC GtkWidget *dtk_shell_get_layer(DtkShell *self, const char *name);
/**
 * dtk_shell_set_layer_z:
 * @self: a #DtkShell
 * @name: layer name
 * @z_order: new stacking order
 *
 * Changes the z-order of a layer.
 *
 * Since: 1.0
 */
DTK_PUBLIC void dtk_shell_set_layer_z(DtkShell *self, const char *name, int z_order);
/**
 * dtk_shell_get_layer_z:
 * @self: a #DtkShell
 * @name: layer name
 *
 * Returns the z-order of a layer.
 *
 * Returns: the z-order, or 0 if not found
 *
 * Since: 1.0
 */
DTK_PUBLIC int dtk_shell_get_layer_z(DtkShell *self, const char *name);
/**
 * dtk_shell_set_layer_input_transparent:
 * @self: a #DtkShell
 * @name: layer name
 * @transparent: whether the layer ignores input
 *
 * Makes the layer and its subtree transparent to hit-testing.
 *
 * Since: 1.0
 */
DTK_PUBLIC void dtk_shell_set_layer_input_transparent(DtkShell *self, const char *name,
						       gboolean transparent);
/**
 * dtk_shell_get_layer_input_transparent:
 * @self: a #DtkShell
 * @name: layer name
 *
 * Returns whether a layer is input-transparent.
 *
 * Returns: %TRUE if input-transparent
 *
 * Since: 1.0
 */
DTK_PUBLIC gboolean dtk_shell_get_layer_input_transparent(DtkShell *self, const char *name);
/**
 * dtk_shell_set_layer_visible:
 * @self: a #DtkShell
 * @name: layer name
 * @visible: visibility
 *
 * Shows or hides a layer.
 *
 * Since: 1.0
 */
DTK_PUBLIC void dtk_shell_set_layer_visible(DtkShell *self, const char *name, gboolean visible);
/**
 * dtk_shell_get_layer_visible:
 * @self: a #DtkShell
 * @name: layer name
 *
 * Returns the visibility of a layer.
 *
 * Returns: %TRUE if visible
 *
 * Since: 1.0
 */
DTK_PUBLIC gboolean dtk_shell_get_layer_visible(DtkShell *self, const char *name);
/**
 * dtk_shell_set_layer_opacity:
 * @self: a #DtkShell
 * @name: layer name
 * @opacity: opacity between 0.0 and 1.0
 *
 * Sets the opacity of a layer.
 *
 * Since: 1.0
 */
DTK_PUBLIC void dtk_shell_set_layer_opacity(DtkShell *self, const char *name, double opacity);
/**
 * dtk_shell_get_layer_opacity:
 * @self: a #DtkShell
 * @name: layer name
 *
 * Returns the opacity of a layer.
 *
 * Returns: the opacity
 *
 * Since: 1.0
 */
DTK_PUBLIC double dtk_shell_get_layer_opacity(DtkShell *self, const char *name);
/**
 * dtk_shell_set_layer_clip:
 * @self: a #DtkShell
 * @name: layer name
 * @clip: whether children are clipped
 *
 * Controls whether layer children are clipped to their allocations.
 *
 * Since: 1.0
 */
DTK_PUBLIC void dtk_shell_set_layer_clip(DtkShell *self, const char *name, gboolean clip);
/**
 * dtk_shell_get_layer_clip:
 * @self: a #DtkShell
 * @name: layer name
 *
 * Returns whether a layer clips its children.
 *
 * Returns: %TRUE if clipping is enabled
 *
 * Since: 1.0
 */
DTK_PUBLIC gboolean dtk_shell_get_layer_clip(DtkShell *self, const char *name);
/**
 * dtk_shell_set_layer_modal:
 * @self: a #DtkShell
 * @name: layer name
 * @modal: whether the layer acts as a modal scrim/barrier
 *
 * Marks a layer as modal, enabling the scrim paint and input blocking.
 *
 * Since: 1.0
 */
DTK_PUBLIC void dtk_shell_set_layer_modal(DtkShell *self, const char *name, gboolean modal);
/**
 * dtk_shell_get_layer_modal:
 * @self: a #DtkShell
 * @name: layer name
 *
 * Returns whether a layer is modal.
 *
 * Returns: %TRUE if modal
 *
 * Since: 1.0
 */
DTK_PUBLIC gboolean dtk_shell_get_layer_modal(DtkShell *self, const char *name);
/**
 * dtk_shell_set_layer_child:
 * @self: a #DtkShell
 * @name: layer name
 * @child: (nullable): a widget to fill the layer, or %NULL
 *
 * Replaces all children of a layer with @child, which is allocated to fill
 * the layer.
 *
 * Since: 1.0
 */
DTK_PUBLIC void dtk_shell_set_layer_child(DtkShell *self, const char *name, GtkWidget *child);

/**
 * dtk_shell_set_background_color:
 * @self: a #DtkShell
 * @color: (nullable): background color, or %NULL to clear
 *
 * Sets a solid background color painted at the bottom of the shell.
 *
 * Since: 1.0
 */
DTK_PUBLIC void dtk_shell_set_background_color(DtkShell *self, const GdkRGBA *color);
/**
 * dtk_shell_get_background_color:
 * @self: a #DtkShell
 * @color: (out): return location for the background color
 *
 * Returns the explicit background color, if set.
 *
 * Returns: %TRUE if an explicit color is set
 *
 * Since: 1.0
 */
DTK_PUBLIC gboolean dtk_shell_get_background_color(DtkShell *self, GdkRGBA *color);
/**
 * dtk_shell_set_background_texture:
 * @self: a #DtkShell
 * @texture: (nullable): a #GdkTexture, or %NULL to clear
 *
 * Sets the background image texture. The previous SVG/background image is
 * replaced. A scaled/tiled texture is cached for the current shell size and
 * fit mode, so frames perform a 1:1 blit.
 *
 * Since: 1.0
 */
DTK_PUBLIC void dtk_shell_set_background_texture(DtkShell *self, GdkTexture *texture);
/**
 * dtk_shell_get_background_texture:
 * @self: a #DtkShell
 *
 * Returns the background texture, or %NULL.
 *
 * Returns: (transfer none) (nullable): the #GdkTexture
 *
 * Since: 1.0
 */
DTK_PUBLIC GdkTexture *dtk_shell_get_background_texture(DtkShell *self);
/**
 * dtk_shell_set_background_svg:
 * @self: a #DtkShell
 * @svg: (nullable): a #GtkSvg, or %NULL to clear
 *
 * Sets a native SVG background instead of a texture.
 *
 * Since: 1.0
 */
DTK_PUBLIC void dtk_shell_set_background_svg(DtkShell *self, GtkSvg *svg);
/**
 * dtk_shell_get_background_svg:
 * @self: a #DtkShell
 *
 * Returns the background SVG, or %NULL.
 *
 * Returns: (transfer none) (nullable): the #GtkSvg
 *
 * Since: 1.0
 */
DTK_PUBLIC GtkSvg *dtk_shell_get_background_svg(DtkShell *self);
/**
 * dtk_shell_set_background_file:
 * @self: a #DtkShell
 * @file: a #GFile
 * @error: (out) (nullable): return location for a #GError
 *
 * Loads a background image file. PNG data is decoded through #GdkTexture;
 * SVG data is loaded as a #GtkSvg. Detection uses the file extension and
 * content sniffing. On failure the previous background is preserved.
 *
 * Returns: %TRUE on success
 *
 * Since: 1.0
 */
DTK_PUBLIC gboolean dtk_shell_set_background_file(DtkShell *self, GFile *file,
						   GError **error);
/**
 * dtk_shell_set_background_path:
 * @self: a #DtkShell
 * @path: a filesystem path
 * @error: (out) (nullable): return location for a #GError
 *
 * Loads a background image from @path. See dtk_shell_set_background_file().
 *
 * Returns: %TRUE on success
 *
 * Since: 1.0
 */
DTK_PUBLIC gboolean dtk_shell_set_background_path(DtkShell *self, const char *path,
						   GError **error);
/**
 * dtk_shell_set_background_filename:
 * @self: a #DtkShell
 * @filename: a filesystem path
 * @error: (out) (nullable): return location for a #GError
 *
 * Alias for dtk_shell_set_background_path().
 *
 * Returns: %TRUE on success
 *
 * Since: 1.0
 */
DTK_PUBLIC gboolean dtk_shell_set_background_filename(DtkShell *self, const char *filename,
						       GError **error);
/**
 * dtk_shell_set_background_fit:
 * @self: a #DtkShell
 * @fit: a #DtkShellBackgroundFit
 *
 * Sets how the background image is fitted/tiled in the shell.
 *
 * Since: 1.0
 */
DTK_PUBLIC void dtk_shell_set_background_fit(DtkShell *self, DtkShellBackgroundFit fit);
/**
 * dtk_shell_get_background_fit:
 * @self: a #DtkShell
 *
 * Returns the background fit mode.
 *
 * Returns: the #DtkShellBackgroundFit
 *
 * Since: 1.0
 */
DTK_PUBLIC DtkShellBackgroundFit dtk_shell_get_background_fit(DtkShell *self);
/**
 * dtk_shell_clear_background:
 * @self: a #DtkShell
 *
 * Clears the explicit color, texture and SVG background.
 *
 * Since: 1.0
 */
DTK_PUBLIC void dtk_shell_clear_background(DtkShell *self);

/**
 * dtk_shell_add_window:
 * @self: a #DtkShell
 * @window: a #DtkShellWindow without a parent
 *
 * Adds @window to the shell's windows layer, shows it and queues a relayout.
 *
 * Since: 1.0
 */
DTK_PUBLIC void dtk_shell_add_window(DtkShell *self, DtkShellWindow *window);
/**
 * dtk_shell_remove_window:
 * @self: a #DtkShell
 * @window: a #DtkShellWindow
 *
 * Removes @window from @self and unparents it. If it was active, activates
 * and restores focus to the next topmost window.
 *
 * Returns: %TRUE if the window was hosted by @self
 *
 * Since: 1.0
 */
DTK_PUBLIC gboolean dtk_shell_remove_window(DtkShell *self, DtkShellWindow *window);
/**
 * dtk_shell_get_windows:
 * @self: a #DtkShell
 *
 * Returns the hosted shell windows in stacking order, bottom to top.
 *
 * Returns: (transfer container) (element-type DtkShellWindow): a newly
 * allocated #GList of borrowed #DtkShellWindow pointers; free with g_list_free()
 *
 * Since: 1.0
 */
DTK_PUBLIC GList *dtk_shell_get_windows(DtkShell *self);
/**
 * dtk_shell_get_n_windows:
 * @self: a #DtkShell
 *
 * Returns the number of hosted shell windows.
 *
 * Returns: the window count
 *
 * Since: 1.0
 */
DTK_PUBLIC guint dtk_shell_get_n_windows(DtkShell *self);
/**
 * dtk_shell_get_active_window:
 * @self: a #DtkShell
 *
 * Returns the active shell window, or %NULL.
 *
 * Returns: (transfer none) (nullable): the active #DtkShellWindow
 *
 * Since: 1.0
 */
DTK_PUBLIC DtkShellWindow *dtk_shell_get_active_window(DtkShell *self);
/**
 * dtk_shell_set_active_window:
 * @self: a #DtkShell
 * @window: (nullable): a #DtkShellWindow hosted by @self, or %NULL
 *
 * Makes @window active, saves the old active window's focused widget and
 * moves keyboard focus into the newly active window.
 *
 * Since: 1.0
 */
DTK_PUBLIC void dtk_shell_set_active_window(DtkShell *self, DtkShellWindow *window);
/**
 * dtk_shell_get_focus_window:
 * @self: a #DtkShell
 *
 * Returns the active window if it currently owns keyboard focus, else %NULL.
 *
 * Returns: (transfer none) (nullable): the focused #DtkShellWindow
 *
 * Since: 1.0
 */
DTK_PUBLIC DtkShellWindow *dtk_shell_get_focus_window(DtkShell *self);
/**
 * dtk_shell_get_focus_widget:
 * @self: a #DtkShell
 *
 * Returns the widget currently holding keyboard focus inside @self.
 *
 * Returns: (transfer none) (nullable): the focused #GtkWidget
 *
 * Since: 1.0
 */
DTK_PUBLIC GtkWidget *dtk_shell_get_focus_widget(DtkShell *self);
/**
 * dtk_shell_raise_window:
 * @self: a #DtkShell
 * @window: a #DtkShellWindow hosted by @self
 *
 * Raises @window to the top of its stacking group.
 *
 * Since: 1.0
 */
DTK_PUBLIC void dtk_shell_raise_window(DtkShell *self, DtkShellWindow *window);
/**
 * dtk_shell_lower_window:
 * @self: a #DtkShell
 * @window: a #DtkShellWindow hosted by @self
 *
 * Lowers @window to the bottom of its stacking group.
 *
 * Since: 1.0
 */
DTK_PUBLIC void dtk_shell_lower_window(DtkShell *self, DtkShellWindow *window);
/**
 * dtk_shell_present_window:
 * @self: a #DtkShell
 * @window: a #DtkShellWindow
 *
 * Presents @window: adds it if necessary, shows it, raises and activates it.
 *
 * Since: 1.0
 */
DTK_PUBLIC void dtk_shell_present_window(DtkShell *self, DtkShellWindow *window);
/**
 * dtk_shell_close_window:
 * @self: a #DtkShell
 * @window: a #DtkShellWindow
 *
 * Requests closing @window through #DtkShellWindow::close-request; if not
 * prevented, removes it from @self and emits #DtkShellWindow::closed.
 *
 * Since: 1.0
 */
DTK_PUBLIC void dtk_shell_close_window(DtkShell *self, DtkShellWindow *window);
/**
 * dtk_shell_get_modal_window:
 * @self: a #DtkShell
 *
 * Returns the topmost visible modal shell window, or %NULL.
 *
 * Returns: (transfer none) (nullable): the modal #DtkShellWindow
 *
 * Since: 1.0
 */
DTK_PUBLIC DtkShellWindow *dtk_shell_get_modal_window(DtkShell *self);
/**
 * dtk_shell_set_fullscreen_content:
 * @self: a #DtkShell
 * @content: (nullable): content widget for a full-screen window, or %NULL
 *
 * Creates or updates a full-screen, undecorated #DtkShellWindow covering the
 * shell for recovery-style screen widgets. Passing %NULL removes it.
 *
 * Since: 1.0
 */
DTK_PUBLIC void dtk_shell_set_fullscreen_content(DtkShell *self, GtkWidget *content);
/**
 * dtk_shell_get_fullscreen_window:
 * @self: a #DtkShell
 *
 * Returns the full-screen window created by dtk_shell_set_fullscreen_content().
 *
 * Returns: (transfer none) (nullable): the full-screen #DtkShellWindow
 *
 * Since: 1.0
 */
DTK_PUBLIC DtkShellWindow *dtk_shell_get_fullscreen_window(DtkShell *self);
/**
 * dtk_shell_set_modal_scrim:
 * @self: a #DtkShell
 * @active: whether the modal scrim layer is visible
 *
 * Shows or hides the built-in modal layer, which paints a translucent scrim
 * and blocks pointer input to lower layers.
 *
 * Since: 1.0
 */
DTK_PUBLIC void dtk_shell_set_modal_scrim(DtkShell *self, gboolean active);
/**
 * dtk_shell_get_modal_scrim:
 * @self: a #DtkShell
 *
 * Returns whether the modal scrim layer is active.
 *
 * Returns: %TRUE if active
 *
 * Since: 1.0
 */
DTK_PUBLIC gboolean dtk_shell_get_modal_scrim(DtkShell *self);

G_END_DECLS

#endif /* __DTK_SHELL_H__ */
