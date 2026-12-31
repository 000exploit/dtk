/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK GtkText — single-line text widget deriving from GtkEntry (GTK 4.24). */
#include "gtk-private.h"
#include <gtk/gtktext.h>
#include <gtk/gtkentry.h>

G_DEFINE_TYPE(GtkText, gtk_text, GTK_TYPE_ENTRY)

static void gtk_text_class_init(GtkTextClass *klass) { (void)klass; }
static void gtk_text_init(GtkText *self) { (void)self; }

GtkWidget *gtk_text_new(void)
{
	return g_object_new(GTK_TYPE_TEXT, NULL);
}

GtkWidget *gtk_text_new_with_buffer(GtkEntryBuffer *buffer)
{
	return g_object_new(GTK_TYPE_TEXT, "buffer", buffer, NULL);
}

GtkEntryBuffer *gtk_text_get_buffer(GtkText *self)
{
	g_return_val_if_fail(GTK_IS_TEXT(self), NULL);
	return gtk_entry_get_buffer(GTK_ENTRY(self));
}

void gtk_text_set_buffer(GtkText *self, GtkEntryBuffer *buffer)
{
	g_return_if_fail(GTK_IS_TEXT(self));
	gtk_entry_set_buffer(GTK_ENTRY(self), buffer);
}

void gtk_text_set_visibility(GtkText *self, gboolean visible)
{
	g_return_if_fail(GTK_IS_TEXT(self));
	gtk_entry_set_visibility(GTK_ENTRY(self), visible);
}

gboolean gtk_text_get_visibility(GtkText *self)
{
	g_return_val_if_fail(GTK_IS_TEXT(self), FALSE);
	return gtk_entry_get_visibility(GTK_ENTRY(self));
}

void gtk_text_set_max_length(GtkText *self, int length)
{
	g_return_if_fail(GTK_IS_TEXT(self));
	gtk_entry_set_max_length(GTK_ENTRY(self), length);
}

int gtk_text_get_max_length(GtkText *self)
{
	g_return_val_if_fail(GTK_IS_TEXT(self), 0);
	return gtk_entry_get_max_length(GTK_ENTRY(self));
}

guint16 gtk_text_get_text_length(GtkText *self)
{
	g_return_val_if_fail(GTK_IS_TEXT(self), 0);
	return gtk_entry_get_text_length(GTK_ENTRY(self));
}

void gtk_text_set_input_purpose(GtkText *self, GtkInputPurpose purpose)
{
	g_return_if_fail(GTK_IS_TEXT(self));
	gtk_entry_set_input_purpose(GTK_ENTRY(self), purpose);
}

GtkInputPurpose gtk_text_get_input_purpose(GtkText *self)
{
	g_return_val_if_fail(GTK_IS_TEXT(self), GTK_INPUT_PURPOSE_FREE_FORM);
	return gtk_entry_get_input_purpose(GTK_ENTRY(self));
}

void gtk_text_set_input_hints(GtkText *self, GtkInputHints hints)
{
	g_return_if_fail(GTK_IS_TEXT(self));
	gtk_entry_set_input_hints(GTK_ENTRY(self), hints);
}

GtkInputHints gtk_text_get_input_hints(GtkText *self)
{
	g_return_val_if_fail(GTK_IS_TEXT(self), GTK_INPUT_HINT_NONE);
	return gtk_entry_get_input_hints(GTK_ENTRY(self));
}

void gtk_text_set_attributes(GtkText *self, PangoAttrList *attrs)
{
	g_return_if_fail(GTK_IS_TEXT(self));
	gtk_entry_set_attributes(GTK_ENTRY(self), attrs);
}

PangoAttrList *gtk_text_get_attributes(GtkText *self)
{
	g_return_val_if_fail(GTK_IS_TEXT(self), NULL);
	return gtk_entry_get_attributes(GTK_ENTRY(self));
}

gboolean gtk_text_grab_focus_without_selecting(GtkText *self)
{
	g_return_val_if_fail(GTK_IS_TEXT(self), FALSE);
	return gtk_widget_grab_focus(GTK_WIDGET(self));
}

void gtk_text_set_extra_menu(GtkText *self, GMenuModel *model)
{
	g_return_if_fail(GTK_IS_TEXT(self));
	gtk_entry_set_extra_menu(GTK_ENTRY(self), model);
}

GMenuModel *gtk_text_get_extra_menu(GtkText *self)
{
	g_return_val_if_fail(GTK_IS_TEXT(self), NULL);
	return gtk_entry_get_extra_menu(GTK_ENTRY(self));
}

void gtk_text_set_enable_emoji_completion(GtkText *self, gboolean enable)
{
	g_return_if_fail(GTK_IS_TEXT(self));
	gtk_entry_set_enable_emoji_completion(GTK_ENTRY(self), enable);
}

gboolean gtk_text_get_enable_emoji_completion(GtkText *self)
{
	g_return_val_if_fail(GTK_IS_TEXT(self), FALSE);
	return gtk_entry_get_enable_emoji_completion(GTK_ENTRY(self));
}

void gtk_text_set_placeholder_text(GtkText *self, const char *text)
{
	g_return_if_fail(GTK_IS_TEXT(self));
	gtk_entry_set_placeholder_text(GTK_ENTRY(self), text);
}

const char *gtk_text_get_placeholder_text(GtkText *self)
{
	g_return_val_if_fail(GTK_IS_TEXT(self), NULL);
	return gtk_entry_get_placeholder_text(GTK_ENTRY(self));
}
