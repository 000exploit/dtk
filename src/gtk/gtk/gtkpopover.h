/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK GtkPopover widget (source-compatible subset of GTK 4). */
#ifndef __GTK_POPOVER_H__
#define __GTK_POPOVER_H__

#include <gtk/gtkwidget.h>

/**
 * SECTION:gtkpopover
 * @title: Popover
 * @short_description: Context-dependent bubble widget
 *
 * Context-dependent bubble widget attached to a parent widget.
 */

G_BEGIN_DECLS

#ifndef DTK_PUBLIC
#define DTK_PUBLIC __attribute__((__visibility__("default")))
#endif

/**
 * GTK_TYPE_POPOVER:
 *
 * Gets the #GType of #GtkPopover.
 *
 * Since: 4.0
 */
#define GTK_TYPE_POPOVER (gtk_popover_get_type())
/**
 * GTK_POPOVER:
 * @obj: a widget instance
 *
 * Casts @obj to #GtkPopover.
 *
 * Since: 4.0
 */
#define GTK_POPOVER(obj) (G_TYPE_CHECK_INSTANCE_CAST((obj), GTK_TYPE_POPOVER, GtkPopover))
/**
 * GTK_POPOVER_CLASS:
 * @klass: a class structure
 *
 * Casts @klass to #GtkPopoverClass.
 *
 * Since: 4.0
 */
#define GTK_POPOVER_CLASS(klass) \
	(G_TYPE_CHECK_CLASS_CAST((klass), GTK_TYPE_POPOVER, GtkPopoverClass))
/**
 * GTK_IS_POPOVER:
 * @obj: a widget instance
 *
 * Checks whether @obj is a #GtkPopover.
 *
 * Since: 4.0
 */
#define GTK_IS_POPOVER(obj) (G_TYPE_CHECK_INSTANCE_TYPE((obj), GTK_TYPE_POPOVER))
/**
 * GTK_IS_POPOVER_CLASS:
 * @klass: a class structure
 *
 * Checks whether @klass is a #GtkPopoverClass.
 *
 * Since: 4.0
 */
#define GTK_IS_POPOVER_CLASS(klass) (G_TYPE_CHECK_CLASS_TYPE((klass), GTK_TYPE_POPOVER))
/**
 * GTK_POPOVER_GET_CLASS:
 * @obj: a widget instance
 *
 * Returns the class of @obj as #GtkPopoverClass.
 *
 * Since: 4.0
 */
#define GTK_POPOVER_GET_CLASS(obj) \
	(G_TYPE_INSTANCE_GET_CLASS((obj), GTK_TYPE_POPOVER, GtkPopoverClass))

/**
 * GtkPopover:
 * @parent: parent instance
 *
 * Popover bubble widget.
 *
 * Since: 4.0
 */
struct _GtkPopover {
	GtkWidget parent;
};

/**
 * GtkPopoverClass:
 * @parent_class: parent class
 * @closed: class handler for the ::closed signal
 * @activate_default: activates the default widget
 * @reserved: reserved for future expansion
 *
 * Class structure of #GtkPopover.
 *
 * Since: 4.0
 */
struct _GtkPopoverClass {
	GtkWidgetClass parent_class;

	void (*closed)(GtkPopover *popover);
	void (*activate_default)(GtkPopover *popover);

	gpointer reserved[8];
};

/**
 * gtk_popover_get_type:
 *
 * Returns the #GType identifier for #GtkPopover.
 *
 * Returns: the #GType
 *
 * Since: 4.0
 */
DTK_PUBLIC GType gtk_popover_get_type(void);
/**
 * gtk_popover_new:
 *
 * Creates a new #GtkPopover.
 *
 * Returns: (transfer none): a new floating #GtkWidget
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkWidget *gtk_popover_new(void);
/**
 * gtk_popover_set_child:
 * @popover: a #GtkPopover
 * @child: (nullable): the child widget
 *
 * Sets the child widget of @popover.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_popover_set_child(GtkPopover *popover, GtkWidget *child);
/**
 * gtk_popover_get_child:
 * @popover: a #GtkPopover
 *
 * Returns the child widget of @popover.
 *
 * Returns: (transfer none) (nullable): the child widget
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkWidget *gtk_popover_get_child(GtkPopover *popover);
/**
 * gtk_popover_set_pointing_to:
 * @popover: a #GtkPopover
 * @rect: (nullable): rectangle in parent coordinates to point to
 *
 * Sets the rectangle that @popover points to.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_popover_set_pointing_to(GtkPopover *popover,
					    const GdkRectangle *rect);
/**
 * gtk_popover_get_pointing_to:
 * @popover: a #GtkPopover
 * @rect: (out): location for the rectangle
 *
 * Gets the rectangle that @popover points to.
 *
 * Returns: %TRUE if an explicit rectangle was set
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gtk_popover_get_pointing_to(GtkPopover *popover, GdkRectangle *rect);
/**
 * gtk_popover_set_position:
 * @popover: a #GtkPopover
 * @position: preferred #GtkPositionType
 *
 * Sets the preferred position of @popover relative to its parent.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_popover_set_position(GtkPopover *popover, GtkPositionType position);
/**
 * gtk_popover_get_position:
 * @popover: a #GtkPopover
 *
 * Returns the preferred position of @popover.
 *
 * Returns: the #GtkPositionType
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkPositionType gtk_popover_get_position(GtkPopover *popover);
/**
 * gtk_popover_set_autohide:
 * @popover: a #GtkPopover
 * @autohide: whether to dismiss on outside clicks and Escape
 *
 * Sets whether @popover closes automatically.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_popover_set_autohide(GtkPopover *popover, gboolean autohide);
/**
 * gtk_popover_get_autohide:
 * @popover: a #GtkPopover
 *
 * Returns whether @popover closes automatically.
 *
 * Returns: the autohide state
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gtk_popover_get_autohide(GtkPopover *popover);
/**
 * gtk_popover_set_has_arrow:
 * @popover: a #GtkPopover
 * @has_arrow: whether to show an arrow
 *
 * Sets whether @popover draws an arrow.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_popover_set_has_arrow(GtkPopover *popover, gboolean has_arrow);
/**
 * gtk_popover_get_has_arrow:
 * @popover: a #GtkPopover
 *
 * Returns whether @popover draws an arrow.
 *
 * Returns: %TRUE if an arrow is requested
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gtk_popover_get_has_arrow(GtkPopover *popover);
/**
 * gtk_popover_set_mnemonics_visible:
 * @popover: a #GtkPopover
 * @mnemonics_visible: whether mnemonics are visible
 *
 * Sets whether mnemonics are visible in @popover.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_popover_set_mnemonics_visible(GtkPopover *popover,
						  gboolean mnemonics_visible);
/**
 * gtk_popover_get_mnemonics_visible:
 * @popover: a #GtkPopover
 *
 * Returns whether mnemonics are visible in @popover.
 *
 * Returns: the mnemonics-visible state
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gtk_popover_get_mnemonics_visible(GtkPopover *popover);
/**
 * gtk_popover_popup:
 * @popover: a #GtkPopover
 *
 * Pops @popover up.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_popover_popup(GtkPopover *popover);
/**
 * gtk_popover_popdown:
 * @popover: a #GtkPopover
 *
 * Pops @popover down.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_popover_popdown(GtkPopover *popover);
/**
 * gtk_popover_set_offset:
 * @popover: a #GtkPopover
 * @x_offset: horizontal offset
 * @y_offset: vertical offset
 *
 * Sets an offset applied when positioning @popover.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_popover_set_offset(GtkPopover *popover, int x_offset, int y_offset);
/**
 * gtk_popover_get_offset:
 * @popover: a #GtkPopover
 * @x_offset: (out) (nullable): horizontal offset
 * @y_offset: (out) (nullable): vertical offset
 *
 * Gets the positioning offset of @popover.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_popover_get_offset(GtkPopover *popover, int *x_offset, int *y_offset);
/**
 * gtk_popover_set_cascade_popdown:
 * @popover: a #GtkPopover
 * @cascade_popdown: whether a parent popover should close after this one
 *
 * Sets whether closing a child of @popover cascades to @popover.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_popover_set_cascade_popdown(GtkPopover *popover, gboolean cascade_popdown);
/**
 * gtk_popover_get_cascade_popdown:
 * @popover: a #GtkPopover
 *
 * Returns whether cascade popdown is enabled.
 *
 * Returns: the cascade-popdown state
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gtk_popover_get_cascade_popdown(GtkPopover *popover);
/**
 * gtk_popover_set_default_widget:
 * @popover: a #GtkPopover
 * @widget: (nullable): a child widget or %NULL
 *
 * Sets the default widget activated by Enter in @popover.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_popover_set_default_widget(GtkPopover *popover, GtkWidget *widget);
/**
 * gtk_popover_present:
 * @popover: a #GtkPopover
 *
 * Ensures @popover has been allocated for presentation.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_popover_present(GtkPopover *popover);

G_DEFINE_AUTOPTR_CLEANUP_FUNC(GtkPopover, g_object_unref)

G_END_DECLS

#endif /* __GTK_POPOVER_H__ */
