/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK GtkCustomFilter (GTK 4). */
#ifndef __GTK_CUSTOM_FILTER_H__
#define __GTK_CUSTOM_FILTER_H__

#include <gtk/gtkstringfilter.h>

G_BEGIN_DECLS
#ifndef DTK_PUBLIC
#define DTK_PUBLIC __attribute__((__visibility__("default")))
#endif

typedef gboolean (*GtkCustomFilterFunc)(gpointer item, gpointer user_data);

#define GTK_TYPE_CUSTOM_FILTER (gtk_custom_filter_get_type())
DTK_PUBLIC GType gtk_custom_filter_get_type(void);
G_DECLARE_FINAL_TYPE(GtkCustomFilter, gtk_custom_filter, GTK, CUSTOM_FILTER, GtkFilter)
DTK_PUBLIC GtkCustomFilter *gtk_custom_filter_new(GtkCustomFilterFunc match_func,
						  gpointer user_data,
						  GDestroyNotify user_destroy);
DTK_PUBLIC void gtk_custom_filter_set_filter_func(GtkCustomFilter *self,
						  GtkCustomFilterFunc match_func,
						  gpointer user_data,
						  GDestroyNotify user_destroy);
DTK_PUBLIC void gtk_custom_filter_set_ignore_case(GtkCustomFilter *self, gboolean ignore_case);
DTK_PUBLIC gboolean gtk_custom_filter_get_ignore_case(GtkCustomFilter *self);
G_END_DECLS

#endif /* __GTK_CUSTOM_FILTER_H__ */
