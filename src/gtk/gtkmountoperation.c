/* SPDX-License-Identifier: LGPL-2.1-or-later */
#include "gtk-private.h"
#include <gtk/gtkmountoperation.h>
GMountOperation *gtk_mount_operation_new(GtkWindow *parent)
{
	(void)parent;
	return g_mount_operation_new();
}
