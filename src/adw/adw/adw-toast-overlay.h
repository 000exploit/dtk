/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK adw toast overlay.h header. */
#ifndef __ADW_ADW_TOAST_OVERLAY_H__
#define __ADW_ADW_TOAST_OVERLAY_H__

#if !defined(_ADWAITA_INSIDE) && !defined(ADWAITA_COMPILATION)
#error "Only <adwaita.h> can be included directly."
#endif

#include "adw-version.h"

#include <gtk/gtk.h>

#include "adw-toast.h"

/**
 * SECTION:adw-toast-overlay
 * @title: AdwToastOverlay
 * @short_description: Overlay displaying toasts above a child
 *
 * Overlay displaying toasts above a child
 */

G_BEGIN_DECLS

/**
 * ADW_TYPE_TOAST_OVERLAY:
 *
 * Gets the #GType of #AdwToastOverlay.
 *
 * Since: 1.0
 */
#define ADW_TYPE_TOAST_OVERLAY (adw_toast_overlay_get_type())
/**
 * adw_toast_overlay_get_type:
 *
 * Returns the #GType of #AdwToastOverlay.
 *
 * Returns: the #GType
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL GType adw_toast_overlay_get_type(void);
/**
 * AdwToastOverlay:
 *
 * An overlay displaying transient toasts at the bottom.
 *
 * Since: 1.0
 */
G_DECLARE_FINAL_TYPE(AdwToastOverlay, adw_toast_overlay, ADW, TOAST_OVERLAY, GtkWidget)
/**
 * adw_toast_overlay_new:
 *
 * Creates a new #AdwToastOverlay.
 *
 * Returns: (transfer none): a new floating widget
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL GtkWidget *adw_toast_overlay_new(void) G_GNUC_WARN_UNUSED_RESULT;
/**
 * adw_toast_overlay_get_child:
 * @self: parameter
 *
 * Gets the child widget.
 *
 * Returns: (transfer none) (nullable): the child
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL GtkWidget *adw_toast_overlay_get_child(AdwToastOverlay *self);
/**
 * adw_toast_overlay_set_child:
 * @self: parameter
 * @child: parameter
 *
 * Sets the child widget.
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL void adw_toast_overlay_set_child(AdwToastOverlay *self, GtkWidget *child);
/**
 * adw_toast_overlay_add_toast:
 * @self: parameter
 * @toast: parameter
 *
 * Adds a toast, taking ownership of @toast.
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL void adw_toast_overlay_add_toast(AdwToastOverlay *self, AdwToast *toast);
/**
 * adw_toast_overlay_dismiss_all:
 * @self: parameter
 *
 * Dismisses all toasts.
 *
 * Since: 1.7
 */
ADW_AVAILABLE_IN_1_7 void adw_toast_overlay_dismiss_all(AdwToastOverlay *self);

G_END_DECLS

#endif /* __ADW_ADW_TOAST_OVERLAY_H__ */
