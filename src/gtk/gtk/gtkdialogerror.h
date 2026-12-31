/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK GtkDialogError — source-compatible subset of GTK 4. */
#ifndef __GTK_DIALOG_ERROR_H__
#define __GTK_DIALOG_ERROR_H__

#include <glib.h>

G_BEGIN_DECLS

/**
 * GTK_DIALOG_ERROR:
 *
 * Error domain for async dialog functions.
 *
 * Since: 4.10
 */
#define GTK_DIALOG_ERROR (gtk_dialog_error_quark())

/**
 * GtkDialogError:
 * @GTK_DIALOG_ERROR_FAILED: generic failure
 * @GTK_DIALOG_ERROR_CANCELLED: cancelled via #GCancellable
 * @GTK_DIALOG_ERROR_DISMISSED: dismissed by the user
 *
 * Error codes returned by async dialog functions.
 *
 * Since: 4.10
 */
typedef enum {
	GTK_DIALOG_ERROR_FAILED,
	GTK_DIALOG_ERROR_CANCELLED,
	GTK_DIALOG_ERROR_DISMISSED
} GtkDialogError;

DTK_PUBLIC GQuark gtk_dialog_error_quark(void);

G_END_DECLS

#endif /* __GTK_DIALOG_ERROR_H__ */
