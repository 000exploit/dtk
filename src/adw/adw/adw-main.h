/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK libadwaita initialization. */
#ifndef __ADW_MAIN_H__
#define __ADW_MAIN_H__

#if !defined(_ADWAITA_INSIDE) && !defined(ADWAITA_COMPILATION)
#error "Only <adwaita.h> can be included directly."
#endif

#include "adw-version.h"

#include <glib.h>

/**
 * SECTION:adw-main
 * @title: Initialization
 * @short_description: Adwaita initialization
 *
 * Adwaita initialization.
 */

G_BEGIN_DECLS

/**
 * adw_init:
 *
 * Initializes Adwaita. In DTK this ensures GTK and the default theme and
 * #AdwStyleManager are initialized; it is safe to call multiple times and
 * when gtk_init() has already run.
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL void adw_init(void);
/**
 * adw_is_initialized:
 *
 * Returns whether adw_init() has completed.
 *
 * Returns: %TRUE if Adwaita is initialized
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL gboolean adw_is_initialized(void);

G_END_DECLS

#endif /* __ADW_MAIN_H__ */
