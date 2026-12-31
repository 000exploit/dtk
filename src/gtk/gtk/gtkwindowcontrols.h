/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK GtkWindowControls window buttons widget. */
#ifndef __GTK_WINDOW_CONTROLS_H__
#define __GTK_WINDOW_CONTROLS_H__

#include <gtk/gtkwidget.h>

/**
 * SECTION:gtkwindowcontrols
 * @title: Window Controls
 * @short_description: Window minimize, maximize and close buttons
 *
 * #GtkWindowControls draws the window control glyphs for one side of a
 * decoration layout and invokes close/minimize/maximize on the root window.
 */

G_BEGIN_DECLS

#ifndef DTK_PUBLIC
#define DTK_PUBLIC __attribute__((__visibility__("default")))
#endif

/**
 * GTK_TYPE_WINDOW_CONTROLS:
 *
 * Gets the #GType of #GtkWindowControls.
 *
 * Since: 4.0
 */
#define GTK_TYPE_WINDOW_CONTROLS (gtk_window_controls_get_type())
/**
 * gtk_window_controls_get_type:
 *
 * Returns the #GType identifier for #GtkWindowControls.
 *
 * Returns: the #GType of #GtkWindowControls
 *
 * Since: 4.0
 */
DTK_PUBLIC GType gtk_window_controls_get_type(void);
/**
 * GtkWindowControls:
 *
 * Widget drawing window control buttons.
 *
 * Since: 4.0
 */
G_DECLARE_FINAL_TYPE(GtkWindowControls, gtk_window_controls, GTK, WINDOW_CONTROLS, GtkWidget)

/**
 * gtk_window_controls_new:
 * @side: the #GtkPackType side
 *
 * Creates a new #GtkWindowControls for @side.
 *
 * Returns: (transfer none): a new floating #GtkWidget
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkWidget *gtk_window_controls_new(GtkPackType side);
/**
 * gtk_window_controls_get_side:
 * @self: a #GtkWindowControls
 *
 * Returns the side of @self.
 *
 * Returns: the #GtkPackType
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkPackType gtk_window_controls_get_side(GtkWindowControls *self);
/**
 * gtk_window_controls_set_side:
 * @self: a #GtkWindowControls
 * @side: the #GtkPackType
 *
 * Sets the side of @self.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_window_controls_set_side(GtkWindowControls *self, GtkPackType side);
/**
 * gtk_window_controls_get_decoration_layout:
 * @self: a #GtkWindowControls
 *
 * Returns the decoration layout.
 *
 * Returns: (transfer none) (nullable): the layout string
 *
 * Since: 4.0
 */
DTK_PUBLIC const char *gtk_window_controls_get_decoration_layout(GtkWindowControls *self);
/**
 * gtk_window_controls_set_decoration_layout:
 * @self: a #GtkWindowControls
 * @layout: (nullable): the decoration layout
 *
 * Sets the decoration layout string.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_window_controls_set_decoration_layout(GtkWindowControls *self,
							  const char *layout);
/**
 * gtk_window_controls_get_use_native_controls:
 * @self: a #GtkWindowControls
 *
 * Returns whether native controls are requested.
 *
 * Returns: %TRUE if native controls are used
 *
 * Since: 4.18
 */
DTK_PUBLIC gboolean gtk_window_controls_get_use_native_controls(GtkWindowControls *self);
/**
 * gtk_window_controls_set_use_native_controls:
 * @self: a #GtkWindowControls
 * @setting: whether to use native controls
 *
 * Sets whether native window controls are requested.
 *
 * Since: 4.18
 */
DTK_PUBLIC void gtk_window_controls_set_use_native_controls(GtkWindowControls *self,
							    gboolean setting);
/**
 * gtk_window_controls_get_empty:
 * @self: a #GtkWindowControls
 *
 * Returns whether @self currently draws no controls.
 *
 * Returns: %TRUE if empty
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gtk_window_controls_get_empty(GtkWindowControls *self);

G_END_DECLS

#endif /* __GTK_WINDOW_CONTROLS_H__ */
