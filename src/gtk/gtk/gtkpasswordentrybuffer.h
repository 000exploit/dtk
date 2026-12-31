/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK GtkPasswordEntryBuffer (secure buffer; DTK stores text in GtkEntryBuffer). */
#ifndef __GTK_PASSWORD_ENTRY_BUFFER_H__
#define __GTK_PASSWORD_ENTRY_BUFFER_H__

#include <gtk/gtkentrybuffer.h>

G_BEGIN_DECLS
#ifndef DTK_PUBLIC
#define DTK_PUBLIC __attribute__((__visibility__("default")))
#endif
#define GTK_TYPE_PASSWORD_ENTRY_BUFFER (gtk_password_entry_buffer_get_type())
DTK_PUBLIC GType gtk_password_entry_buffer_get_type(void);
G_DECLARE_FINAL_TYPE(GtkPasswordEntryBuffer, gtk_password_entry_buffer, GTK,
		     PASSWORD_ENTRY_BUFFER, GtkEntryBuffer)
DTK_PUBLIC GtkEntryBuffer *gtk_password_entry_buffer_new(void);
G_END_DECLS

#endif /* __GTK_PASSWORD_ENTRY_BUFFER_H__ */
