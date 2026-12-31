/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK AdwSpinner widget. */
#ifndef __ADW_SPINNER_H__
#define __ADW_SPINNER_H__

#if !defined(_ADWAITA_INSIDE) && !defined(ADWAITA_COMPILATION)
#error "Only <adwaita.h> can be included directly."
#endif

#include "adw-version.h"

#include <gtk/gtk.h>

/**
 * SECTION:adw-spinner
 * @title: AdwSpinner
 * @short_description: Loading spinner widget
 *
 * Loading spinner widget.
 */

G_BEGIN_DECLS

/**
 * ADW_TYPE_SPINNER:
 *
 * Gets the #GType of #AdwSpinner.
 *
 * Since: 1.6
 */
#define ADW_TYPE_SPINNER (adw_spinner_get_type())
/**
 * adw_spinner_get_type:
 *
 * Returns the #GType of #AdwSpinner.
 *
 * Returns: the #GType
 *
 * Since: 1.6
 */
ADW_AVAILABLE_IN_1_6 GType adw_spinner_get_type(void);
/**
 * AdwSpinner:
 *
 * A simple spinning progress indicator. CSS node name is `spinner`.
 *
 * Since: 1.6
 */
G_DECLARE_FINAL_TYPE(AdwSpinner, adw_spinner, ADW, SPINNER, GtkWidget)

/**
 * adw_spinner_new:
 *
 * Creates a new #AdwSpinner.
 *
 * Returns: (transfer none): a new floating widget
 *
 * Since: 1.6
 */
ADW_AVAILABLE_IN_1_6 GtkWidget *adw_spinner_new(void) G_GNUC_WARN_UNUSED_RESULT;

G_END_DECLS

#endif /* __ADW_SPINNER_H__ */
