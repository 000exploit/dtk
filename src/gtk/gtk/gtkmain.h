/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK GTK initialization entry points. */
#ifndef __GTK_MAIN_H__
#define __GTK_MAIN_H__

#include <gtk/gtktypes.h>

/**
 * SECTION:gtkmain
 * @title: Initialization
 * @short_description: GTK initialization entry points
 *
 * GTK initialization entry points
 */

G_BEGIN_DECLS

#ifndef DTK_PUBLIC
#define DTK_PUBLIC __attribute__((__visibility__("default")))
#endif

/**
 * gtk_init:
 *
 * Initializes GTK by opening the default #GdkDisplay.
 *
 * The application continues if initialization fails, matching the non-checking
 * convenience entry point.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_init(void);
/**
 * gtk_init_check:
 *
 * Initializes GTK and returns whether a usable display could be opened.
 *
 * Returns: %TRUE if GTK initialized successfully, %FALSE otherwise
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gtk_init_check(void);
/**
 * gtk_is_initialized:
 *
 * Returns whether GTK has been initialized.
 *
 * Returns: %TRUE if GTK is initialized, %FALSE otherwise
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gtk_is_initialized(void);
/**
 * gtk_disable_setlocale:
 *
 * Disables automatic locale setup on GTK initialization.
 *
 * DTK performs no locale changes; this function is a compatibility no-op.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_disable_setlocale(void);

G_END_DECLS

#endif /* __GTK_MAIN_H__ */
