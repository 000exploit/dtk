/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK AdwBreakpointBin widget. */
#ifndef __ADW_BREAKPOINT_BIN_H__
#define __ADW_BREAKPOINT_BIN_H__

#if !defined(_ADWAITA_INSIDE) && !defined(ADWAITA_COMPILATION)
#error "Only <adwaita.h> can be included directly."
#endif

#include "adw-version.h"

#include <gtk/gtk.h>

#include "adw-breakpoint.h"

/**
 * SECTION:adw-breakpoint-bin
 * @title: AdwBreakpointBin
 * @short_description: Container applying breakpoints based on size
 *
 * Container applying breakpoints based on size.
 */

G_BEGIN_DECLS

/**
 * ADW_TYPE_BREAKPOINT_BIN:
 *
 * Gets the #GType of #AdwBreakpointBin.
 *
 * Since: 1.4
 */
#define ADW_TYPE_BREAKPOINT_BIN (adw_breakpoint_bin_get_type())
/**
 * adw_breakpoint_bin_get_type:
 *
 * Returns the #GType of #AdwBreakpointBin.
 *
 * Returns: the #GType
 *
 * Since: 1.4
 */
ADW_AVAILABLE_IN_1_4 GType adw_breakpoint_bin_get_type(void);
/**
 * AdwBreakpointBin:
 *
 * A single-child container that evaluates #AdwBreakpoint conditions
 * against its allocation and applies or reverts their setters.
 *
 * Since: 1.4
 */
G_DECLARE_DERIVABLE_TYPE(AdwBreakpointBin, adw_breakpoint_bin, ADW, BREAKPOINT_BIN,
			 GtkWidget)

/**
 * AdwBreakpointBinClass:
 * @parent_class: the parent class
 * @padding: reserved for future expansion
 *
 * Class structure of #AdwBreakpointBin.
 *
 * Since: 1.4
 */
struct _AdwBreakpointBinClass {
	GtkWidgetClass parent_class;

	gpointer padding[4];
};

/**
 * adw_breakpoint_bin_new:
 *
 * Creates a new #AdwBreakpointBin.
 *
 * Returns: (transfer none): a new floating widget
 *
 * Since: 1.4
 */
ADW_AVAILABLE_IN_1_4 GtkWidget *adw_breakpoint_bin_new(void) G_GNUC_WARN_UNUSED_RESULT;
/**
 * adw_breakpoint_bin_get_child:
 * @self: an #AdwBreakpointBin
 *
 * Gets the child.
 *
 * Returns: (transfer none) (nullable): the child widget
 *
 * Since: 1.4
 */
ADW_AVAILABLE_IN_1_4 GtkWidget *adw_breakpoint_bin_get_child(AdwBreakpointBin *self);
/**
 * adw_breakpoint_bin_set_child:
 * @self: an #AdwBreakpointBin
 * @child: (nullable): the child widget
 *
 * Sets the child.
 *
 * Since: 1.4
 */
ADW_AVAILABLE_IN_1_4 void adw_breakpoint_bin_set_child(AdwBreakpointBin *self,
							 GtkWidget *child);
/**
 * adw_breakpoint_bin_add_breakpoint:
 * @self: an #AdwBreakpointBin
 * @breakpoint: (transfer full): the breakpoint
 *
 * Adds @breakpoint, taking ownership of it.
 *
 * Since: 1.4
 */
ADW_AVAILABLE_IN_1_4 void adw_breakpoint_bin_add_breakpoint(AdwBreakpointBin *self,
							     AdwBreakpoint *breakpoint);
/**
 * adw_breakpoint_bin_remove_breakpoint:
 * @self: an #AdwBreakpointBin
 * @breakpoint: the breakpoint to remove
 *
 * Removes and destroys @breakpoint.
 *
 * Since: 1.5
 */
ADW_AVAILABLE_IN_1_5 void adw_breakpoint_bin_remove_breakpoint(AdwBreakpointBin *self,
								AdwBreakpoint *breakpoint);
/**
 * adw_breakpoint_bin_get_current_breakpoint:
 * @self: an #AdwBreakpointBin
 *
 * Gets the currently applied breakpoint, or %NULL.
 *
 * Returns: (transfer none) (nullable): the current #AdwBreakpoint
 *
 * Since: 1.4
 */
ADW_AVAILABLE_IN_1_4 AdwBreakpoint *
adw_breakpoint_bin_get_current_breakpoint(AdwBreakpointBin *self);

G_END_DECLS

#endif /* __ADW_BREAKPOINT_BIN_H__ */
