/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK interactive SVG widget, source-compatible with GTK 4.24
 * gtk/gtksvgwidget.h (upstream design: Copyright (C) 2026 Red Hat, Inc;
 * https://gitlab.gnome.org/GNOME/gtk/-/blob/main/gtk/gtksvgwidget.h).
 */
#ifndef __GTK_SVG_WIDGET_H__
#define __GTK_SVG_WIDGET_H__

#include <gtk/gtkwidget.h>

G_BEGIN_DECLS

/**
 * SECTION:gtksvgwidget
 * @title: SVG Widget
 * @short_description: A widget that renders interactive SVG content
 *
 * #GtkSvgWidget uses a #GtkSvg internally and adds widget behavior on top
 * of it: measuring, snapshotting, animations driven by the widget's frame
 * clock, Enter/click activation of SVG links with the #GtkSvgWidget::activate
 * signal, keyboard focus traversal, hover/active/focus styling and tooltip
 * text from SVG `&lt;title&gt;` elements.
 *
 * Since: 4.24
 */

/**
 * GTK_TYPE_SVG_WIDGET:
 *
 * Gets the #GType of #GtkSvgWidget.
 *
 * Since: 4.24
 */
#define GTK_TYPE_SVG_WIDGET (gtk_svg_widget_get_type())

DTK_PUBLIC GType gtk_svg_widget_get_type(void);
G_DECLARE_FINAL_TYPE(GtkSvgWidget, gtk_svg_widget, GTK, SVG_WIDGET, GtkWidget)

/**
 * gtk_svg_widget_new:
 *
 * Creates a new, empty #GtkSvgWidget.
 *
 * Returns: (transfer full): the new widget
 *
 * Since: 4.24
 */
DTK_PUBLIC GtkSvgWidget *gtk_svg_widget_new(void);

/**
 * gtk_svg_widget_load_from_bytes:
 * @self: an SVG widget
 * @bytes: the data to load
 *
 * Loads SVG content into an existing SVG widget. This clears any previously
 * loaded content.
 *
 * To track errors while loading SVG content, connect to the
 * #GtkSvgWidget::error signal.
 *
 * Since: 4.24
 */
DTK_PUBLIC void gtk_svg_widget_load_from_bytes(GtkSvgWidget *self,
								    GBytes *bytes);

/**
 * gtk_svg_widget_set_stylesheet:
 * @self: an SVG widget
 * @bytes: (nullable): CSS data
 *
 * Sets a CSS user stylesheet to use.
 *
 * Note that styles are applied at load time, so this function must be called
 * before loading SVG.
 *
 * Since: 4.24
 */
DTK_PUBLIC void gtk_svg_widget_set_stylesheet(GtkSvgWidget *self,
								   GBytes *bytes);

/**
 * gtk_svg_widget_get_stylesheet:
 * @self: an SVG widget
 *
 * Gets the CSS user stylesheet.
 *
 * Returns: (nullable) (transfer none): a #GBytes with the CSS data
 *
 * Since: 4.24
 */
DTK_PUBLIC GBytes *gtk_svg_widget_get_stylesheet(GtkSvgWidget *self);

/**
 * gtk_svg_widget_set_state:
 * @self: an SVG widget
 * @state: the state to set, as a value between 0 and 63
 *
 * Sets the state of the widget. State changes apply transitions defined in
 * the SVG when animations are enabled.
 *
 * Since: 4.24
 */
DTK_PUBLIC void gtk_svg_widget_set_state(GtkSvgWidget *self,
							       unsigned int state);

/**
 * gtk_svg_widget_get_state:
 * @self: an SVG widget
 *
 * Gets the current state of the widget.
 *
 * Returns: the state
 *
 * Since: 4.24
 */
DTK_PUBLIC unsigned int gtk_svg_widget_get_state(GtkSvgWidget *self);

G_END_DECLS

#endif /* __GTK_SVG_WIDGET_H__ */
