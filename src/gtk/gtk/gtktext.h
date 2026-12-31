/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK GtkText widget (GTK 4.24 single-line text editor). */
#ifndef __GTK_TEXT_H__
#define __GTK_TEXT_H__

#include <gtk/gtkentry.h>

G_BEGIN_DECLS

#ifndef DTK_PUBLIC
#define DTK_PUBLIC __attribute__((__visibility__("default")))
#endif

#define GTK_TYPE_TEXT (gtk_text_get_type())
#define GTK_TEXT(obj) (G_TYPE_CHECK_INSTANCE_CAST((obj), GTK_TYPE_TEXT, GtkText))
#define GTK_IS_TEXT(obj) (G_TYPE_CHECK_INSTANCE_TYPE((obj), GTK_TYPE_TEXT))
typedef struct _GtkText GtkText;
typedef struct _GtkTextClass GtkTextClass;
DTK_PUBLIC GType gtk_text_get_type(void);
struct _GtkText { GtkEntry parent_instance; };
struct _GtkTextClass { GtkEntryClass parent_class; };

DTK_PUBLIC GtkWidget *gtk_text_new(void);
DTK_PUBLIC GtkWidget *gtk_text_new_with_buffer(GtkEntryBuffer *buffer);
DTK_PUBLIC GtkEntryBuffer *gtk_text_get_buffer(GtkText *self);
DTK_PUBLIC void gtk_text_set_buffer(GtkText *self, GtkEntryBuffer *buffer);
DTK_PUBLIC void gtk_text_set_visibility(GtkText *self, gboolean visible);
DTK_PUBLIC gboolean gtk_text_get_visibility(GtkText *self);
DTK_PUBLIC void gtk_text_set_max_length(GtkText *self, int length);
DTK_PUBLIC int gtk_text_get_max_length(GtkText *self);
DTK_PUBLIC guint16 gtk_text_get_text_length(GtkText *self);
DTK_PUBLIC void gtk_text_set_input_purpose(GtkText *self, GtkInputPurpose purpose);
DTK_PUBLIC GtkInputPurpose gtk_text_get_input_purpose(GtkText *self);
DTK_PUBLIC void gtk_text_set_input_hints(GtkText *self, GtkInputHints hints);
DTK_PUBLIC GtkInputHints gtk_text_get_input_hints(GtkText *self);
DTK_PUBLIC void gtk_text_set_attributes(GtkText *self, PangoAttrList *attrs);
DTK_PUBLIC PangoAttrList *gtk_text_get_attributes(GtkText *self);
DTK_PUBLIC gboolean gtk_text_grab_focus_without_selecting(GtkText *self);
DTK_PUBLIC void gtk_text_set_extra_menu(GtkText *self, GMenuModel *model);
DTK_PUBLIC GMenuModel *gtk_text_get_extra_menu(GtkText *self);
DTK_PUBLIC void gtk_text_set_enable_emoji_completion(GtkText *self, gboolean enable);
DTK_PUBLIC gboolean gtk_text_get_enable_emoji_completion(GtkText *self);
DTK_PUBLIC void gtk_text_set_placeholder_text(GtkText *self, const char *text);
DTK_PUBLIC const char *gtk_text_get_placeholder_text(GtkText *self);

G_END_DECLS

#endif /* __GTK_TEXT_H__ */
