/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK AdwWrapBox flow container. */
#ifndef __ADW_WRAP_BOX_H__
#define __ADW_WRAP_BOX_H__

#if !defined(_ADWAITA_INSIDE) && !defined(ADWAITA_COMPILATION)
#error "Only <adwaita.h> can be included directly."
#endif

#include "adw-version.h"

#include <gtk/gtk.h>

#include "adw-wrap-layout.h"
#include "adw-length-unit.h"

/**
 * SECTION:adw-wrap-box
 * @title: AdwWrapBox
 * @short_description: Flow layout container
 *
 * Flow layout container.
 */

G_BEGIN_DECLS

/**
 * ADW_TYPE_WRAP_BOX:
 *
 * Gets the #GType of #AdwWrapBox.
 *
 * Since: 1.7
 */
#define ADW_TYPE_WRAP_BOX (adw_wrap_box_get_type())
/**
 * adw_wrap_box_get_type:
 *
 * Returns the #GType of #AdwWrapBox.
 *
 * Returns: the #GType
 *
 * Since: 1.7
 */
ADW_AVAILABLE_IN_1_7 GType adw_wrap_box_get_type(void);
/**
 * AdwWrapBox:
 *
 * A box-like container that wraps children into multiple lines. CSS node
 * name is `wrapbox`.
 *
 * Since: 1.7
 */
G_DECLARE_FINAL_TYPE(AdwWrapBox, adw_wrap_box, ADW, WRAP_BOX, GtkWidget)

/**
 * adw_wrap_box_new:
 *
 * Creates a new #AdwWrapBox.
 *
 * Returns: (transfer none): a new floating widget
 *
 * Since: 1.7
 */
ADW_AVAILABLE_IN_1_7 GtkWidget *adw_wrap_box_new(void) G_GNUC_WARN_UNUSED_RESULT;
/**
 * adw_wrap_box_get_child_spacing:
 * @self: an #AdwWrapBox
 *
 * Gets spacing between children in a line.
 *
 * Returns: the spacing
 *
 * Since: 1.7
 */
ADW_AVAILABLE_IN_1_7 int adw_wrap_box_get_child_spacing(AdwWrapBox *self);
/**
 * adw_wrap_box_set_child_spacing:
 * @self: an #AdwWrapBox
 * @child_spacing: the spacing
 *
 * Sets spacing between children in a line.
 *
 * Since: 1.7
 */
ADW_AVAILABLE_IN_1_7 void adw_wrap_box_set_child_spacing(AdwWrapBox *self, int child_spacing);
/**
 * adw_wrap_box_get_child_spacing_unit:
 * @self: an #AdwWrapBox
 *
 * Gets the unit for child spacing.
 *
 * Returns: the #AdwLengthUnit
 *
 * Since: 1.7
 */
ADW_AVAILABLE_IN_1_7 AdwLengthUnit adw_wrap_box_get_child_spacing_unit(AdwWrapBox *self);
/**
 * adw_wrap_box_set_child_spacing_unit:
 * @self: an #AdwWrapBox
 * @unit: the #AdwLengthUnit
 *
 * Sets the unit for child spacing.
 *
 * Since: 1.7
 */
ADW_AVAILABLE_IN_1_7 void adw_wrap_box_set_child_spacing_unit(AdwWrapBox *self,
							      AdwLengthUnit unit);
/**
 * adw_wrap_box_get_pack_direction:
 * @self: an #AdwWrapBox
 *
 * Gets the pack direction.
 *
 * Returns: the #AdwPackDirection
 *
 * Since: 1.7
 */
ADW_AVAILABLE_IN_1_7 AdwPackDirection adw_wrap_box_get_pack_direction(AdwWrapBox *self);
/**
 * adw_wrap_box_set_pack_direction:
 * @self: an #AdwWrapBox
 * @pack_direction: the #AdwPackDirection
 *
 * Sets the pack direction.
 *
 * Since: 1.7
 */
ADW_AVAILABLE_IN_1_7 void adw_wrap_box_set_pack_direction(AdwWrapBox *self,
							  AdwPackDirection pack_direction);
/**
 * adw_wrap_box_get_align:
 * @self: an #AdwWrapBox
 *
 * Gets the line alignment.
 *
 * Returns: alignment between 0.0 and 1.0
 *
 * Since: 1.7
 */
ADW_AVAILABLE_IN_1_7 float adw_wrap_box_get_align(AdwWrapBox *self);
/**
 * adw_wrap_box_set_align:
 * @self: an #AdwWrapBox
 * @align: alignment between 0.0 and 1.0
 *
 * Sets the line alignment.
 *
 * Since: 1.7
 */
ADW_AVAILABLE_IN_1_7 void adw_wrap_box_set_align(AdwWrapBox *self, float align);
/**
 * adw_wrap_box_get_justify:
 * @self: an #AdwWrapBox
 *
 * Gets the justification mode.
 *
 * Returns: the #AdwJustifyMode
 *
 * Since: 1.7
 */
ADW_AVAILABLE_IN_1_7 AdwJustifyMode adw_wrap_box_get_justify(AdwWrapBox *self);
/**
 * adw_wrap_box_set_justify:
 * @self: an #AdwWrapBox
 * @justify: the #AdwJustifyMode
 *
 * Sets the justification mode.
 *
 * Since: 1.7
 */
ADW_AVAILABLE_IN_1_7 void adw_wrap_box_set_justify(AdwWrapBox *self,
						   AdwJustifyMode justify);
/**
 * adw_wrap_box_get_justify_last_line:
 * @self: an #AdwWrapBox
 *
 * Gets whether the last line is justified too.
 *
 * Returns: %TRUE if the last line is justified
 *
 * Since: 1.7
 */
ADW_AVAILABLE_IN_1_7 gboolean adw_wrap_box_get_justify_last_line(AdwWrapBox *self);
/**
 * adw_wrap_box_set_justify_last_line:
 * @self: an #AdwWrapBox
 * @justify_last_line: whether to justify the last line
 *
 * Sets whether the last line is justified too.
 *
 * Since: 1.7
 */
ADW_AVAILABLE_IN_1_7 void adw_wrap_box_set_justify_last_line(AdwWrapBox *self,
							     gboolean justify_last_line);
/**
 * adw_wrap_box_get_line_spacing:
 * @self: an #AdwWrapBox
 *
 * Gets spacing between lines.
 *
 * Returns: the line spacing
 *
 * Since: 1.7
 */
ADW_AVAILABLE_IN_1_7 int adw_wrap_box_get_line_spacing(AdwWrapBox *self);
/**
 * adw_wrap_box_set_line_spacing:
 * @self: an #AdwWrapBox
 * @line_spacing: the line spacing
 *
 * Sets spacing between lines.
 *
 * Since: 1.7
 */
ADW_AVAILABLE_IN_1_7 void adw_wrap_box_set_line_spacing(AdwWrapBox *self, int line_spacing);
/**
 * adw_wrap_box_get_line_spacing_unit:
 * @self: an #AdwWrapBox
 *
 * Gets the unit for line spacing.
 *
 * Returns: the #AdwLengthUnit
 *
 * Since: 1.7
 */
ADW_AVAILABLE_IN_1_7 AdwLengthUnit adw_wrap_box_get_line_spacing_unit(AdwWrapBox *self);
/**
 * adw_wrap_box_set_line_spacing_unit:
 * @self: an #AdwWrapBox
 * @unit: the #AdwLengthUnit
 *
 * Sets the unit for line spacing.
 *
 * Since: 1.7
 */
ADW_AVAILABLE_IN_1_7 void adw_wrap_box_set_line_spacing_unit(AdwWrapBox *self,
							     AdwLengthUnit unit);
/**
 * adw_wrap_box_get_line_homogeneous:
 * @self: an #AdwWrapBox
 *
 * Gets whether all lines have the same thickness.
 *
 * Returns: %TRUE if lines are homogeneous
 *
 * Since: 1.7
 */
ADW_AVAILABLE_IN_1_7 gboolean adw_wrap_box_get_line_homogeneous(AdwWrapBox *self);
/**
 * adw_wrap_box_set_line_homogeneous:
 * @self: an #AdwWrapBox
 * @homogeneous: whether lines are homogeneous
 *
 * Sets whether all lines have the same thickness.
 *
 * Since: 1.7
 */
ADW_AVAILABLE_IN_1_7 void adw_wrap_box_set_line_homogeneous(AdwWrapBox *self,
							    gboolean homogeneous);
/**
 * adw_wrap_box_get_natural_line_length:
 * @self: an #AdwWrapBox
 *
 * Gets the natural line length.
 *
 * Returns: the length, or -1 if unset
 *
 * Since: 1.7
 */
ADW_AVAILABLE_IN_1_7 int adw_wrap_box_get_natural_line_length(AdwWrapBox *self);
/**
 * adw_wrap_box_set_natural_line_length:
 * @self: an #AdwWrapBox
 * @natural_line_length: the length, or -1 to unset
 *
 * Sets the natural line length.
 *
 * Since: 1.7
 */
ADW_AVAILABLE_IN_1_7 void adw_wrap_box_set_natural_line_length(AdwWrapBox *self,
							       int natural_line_length);
/**
 * adw_wrap_box_get_natural_line_length_unit:
 * @self: an #AdwWrapBox
 *
 * Gets the unit for natural line length.
 *
 * Returns: the #AdwLengthUnit
 *
 * Since: 1.7
 */
ADW_AVAILABLE_IN_1_7 AdwLengthUnit
adw_wrap_box_get_natural_line_length_unit(AdwWrapBox *self);
/**
 * adw_wrap_box_set_natural_line_length_unit:
 * @self: an #AdwWrapBox
 * @unit: the #AdwLengthUnit
 *
 * Sets the unit for natural line length.
 *
 * Since: 1.7
 */
ADW_AVAILABLE_IN_1_7 void adw_wrap_box_set_natural_line_length_unit(AdwWrapBox *self,
								    AdwLengthUnit unit);
/**
 * adw_wrap_box_get_wrap_reverse:
 * @self: an #AdwWrapBox
 *
 * Gets whether wrapping direction is reversed.
 *
 * Returns: %TRUE if reversed
 *
 * Since: 1.7
 */
ADW_AVAILABLE_IN_1_7 gboolean adw_wrap_box_get_wrap_reverse(AdwWrapBox *self);
/**
 * adw_wrap_box_set_wrap_reverse:
 * @self: an #AdwWrapBox
 * @wrap_reverse: whether to reverse wrapping
 *
 * Sets whether wrapping direction is reversed.
 *
 * Since: 1.7
 */
ADW_AVAILABLE_IN_1_7 void adw_wrap_box_set_wrap_reverse(AdwWrapBox *self,
							gboolean wrap_reverse);
/**
 * adw_wrap_box_get_wrap_policy:
 * @self: an #AdwWrapBox
 *
 * Gets the wrapping policy.
 *
 * Returns: the #AdwWrapPolicy
 *
 * Since: 1.7
 */
ADW_AVAILABLE_IN_1_7 AdwWrapPolicy adw_wrap_box_get_wrap_policy(AdwWrapBox *self);
/**
 * adw_wrap_box_set_wrap_policy:
 * @self: an #AdwWrapBox
 * @wrap_policy: the #AdwWrapPolicy
 *
 * Sets the wrapping policy.
 *
 * Since: 1.7
 */
ADW_AVAILABLE_IN_1_7 void adw_wrap_box_set_wrap_policy(AdwWrapBox *self,
						       AdwWrapPolicy wrap_policy);
/**
 * adw_wrap_box_insert_child_after:
 * @self: an #AdwWrapBox
 * @child: the child to insert
 * @sibling: (nullable): the sibling to insert after, or %NULL for the start
 *
 * Inserts @child after @sibling.
 *
 * Since: 1.7
 */
ADW_AVAILABLE_IN_1_7 void adw_wrap_box_insert_child_after(AdwWrapBox *self, GtkWidget *child,
							  GtkWidget *sibling);
/**
 * adw_wrap_box_reorder_child_after:
 * @self: an #AdwWrapBox
 * @child: the child to move
 * @sibling: (nullable): the sibling to insert after, or %NULL for the start
 *
 * Moves @child after @sibling.
 *
 * Since: 1.7
 */
ADW_AVAILABLE_IN_1_7 void adw_wrap_box_reorder_child_after(AdwWrapBox *self,
							   GtkWidget *child, GtkWidget *sibling);
/**
 * adw_wrap_box_append:
 * @self: an #AdwWrapBox
 * @child: the child widget
 *
 * Appends @child.
 *
 * Since: 1.7
 */
ADW_AVAILABLE_IN_1_7 void adw_wrap_box_append(AdwWrapBox *self, GtkWidget *child);
/**
 * adw_wrap_box_prepend:
 * @self: an #AdwWrapBox
 * @child: the child widget
 *
 * Prepends @child.
 *
 * Since: 1.7
 */
ADW_AVAILABLE_IN_1_7 void adw_wrap_box_prepend(AdwWrapBox *self, GtkWidget *child);
/**
 * adw_wrap_box_remove:
 * @self: an #AdwWrapBox
 * @child: the child widget
 *
 * Removes @child.
 *
 * Since: 1.7
 */
ADW_AVAILABLE_IN_1_7 void adw_wrap_box_remove(AdwWrapBox *self, GtkWidget *child);
/**
 * adw_wrap_box_remove_all:
 * @self: an #AdwWrapBox
 *
 * Removes all children.
 *
 * Since: 1.8
 */
ADW_AVAILABLE_IN_1_8 void adw_wrap_box_remove_all(AdwWrapBox *self);

G_END_DECLS

#endif /* __ADW_WRAP_BOX_H__ */
