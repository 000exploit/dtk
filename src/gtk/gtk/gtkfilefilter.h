/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK GtkFileFilter — source-compatible subset of GTK 4. */
#ifndef __GTK_FILE_FILTER_H__
#define __GTK_FILE_FILTER_H__

#include <gtk/gtkenums.h>
#include <gdk/gdk.h>

G_BEGIN_DECLS

/**
 * GTK_TYPE_FILE_FILTER:
 *
 * Gets the #GType of #GtkFileFilter.
 *
 * Since: 4.0
 */
#define GTK_TYPE_FILE_FILTER (gtk_file_filter_get_type())

DTK_PUBLIC GType gtk_file_filter_get_type(void);

/**
 * GtkFileFilter:
 *
 * A filter for selecting a subset of files.
 *
 * Since: 4.0
 */
G_DECLARE_FINAL_TYPE(GtkFileFilter, gtk_file_filter, GTK, FILE_FILTER, GObject)

DTK_PUBLIC GtkFileFilter *gtk_file_filter_new(void);
DTK_PUBLIC void gtk_file_filter_set_name(GtkFileFilter *filter, const char *name);
DTK_PUBLIC const char *gtk_file_filter_get_name(GtkFileFilter *filter);
DTK_PUBLIC void gtk_file_filter_add_mime_type(GtkFileFilter *filter, const char *mime_type);
DTK_PUBLIC void gtk_file_filter_add_mime_types(GtkFileFilter *filter, const char **mime_types);
DTK_PUBLIC void gtk_file_filter_add_pattern(GtkFileFilter *filter, const char *pattern);
DTK_PUBLIC void gtk_file_filter_add_suffix(GtkFileFilter *filter, const char *suffix);
DTK_PUBLIC void gtk_file_filter_add_pixbuf_formats(GtkFileFilter *filter);
DTK_PUBLIC const char **gtk_file_filter_get_attributes(GtkFileFilter *filter);

G_END_DECLS

#endif /* __GTK_FILE_FILTER_H__ */
