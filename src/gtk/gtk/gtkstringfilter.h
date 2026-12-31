/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK GtkFilter, GtkStringFilter and GtkFilterListModel. */
#ifndef __GTK_STRING_FILTER_H__
#define __GTK_STRING_FILTER_H__

#include <gio/gio.h>
#include <gtk/gtkexpression.h>

G_BEGIN_DECLS

#ifndef DTK_PUBLIC
#define DTK_PUBLIC __attribute__((__visibility__("default")))
#endif

/**
 * GtkStringFilterMatchMode:
 * @GTK_STRING_FILTER_MATCH_MODE_EXACT: exact string match
 * @GTK_STRING_FILTER_MATCH_MODE_SUBSTRING: substring match
 * @GTK_STRING_FILTER_MATCH_MODE_PREFIX: prefix match
 *
 * Specifies how search strings are matched inside text.
 *
 * Since: 4.12
 */
typedef enum {
	GTK_STRING_FILTER_MATCH_MODE_EXACT,
	GTK_STRING_FILTER_MATCH_MODE_SUBSTRING,
	GTK_STRING_FILTER_MATCH_MODE_PREFIX
} GtkStringFilterMatchMode;

/**
 * GtkFilterMatch:
 * @GTK_FILTER_MATCH_SOME: some items match
 * @GTK_FILTER_MATCH_NONE: no items match
 * @GTK_FILTER_MATCH_ALL: all items match
 *
 * Describes the strictness of a #GtkFilter.
 *
 * Since: 4.0
 */
typedef enum {
	GTK_FILTER_MATCH_SOME,
	GTK_FILTER_MATCH_NONE,
	GTK_FILTER_MATCH_ALL
} GtkFilterMatch;

/**
 * GtkFilterChange:
 * @GTK_FILTER_CHANGE_DIFFERENT: filter changed
 * @GTK_FILTER_CHANGE_LESS_STRICT: filter became less strict
 * @GTK_FILTER_CHANGE_MORE_STRICT: filter became more strict
 * @GTK_FILTER_CHANGE_DIFFERENT_REWATCH: filter changed and needs rewatching
 * @GTK_FILTER_CHANGE_LESS_STRICT_REWATCH: less strict and needs rewatching
 * @GTK_FILTER_CHANGE_MORE_STRICT_REWATCH: more strict and needs rewatching
 *
 * Describes changes to a #GtkFilter.
 *
 * Since: 4.0
 */
typedef enum {
	GTK_FILTER_CHANGE_DIFFERENT,
	GTK_FILTER_CHANGE_LESS_STRICT,
	GTK_FILTER_CHANGE_MORE_STRICT,
	GTK_FILTER_CHANGE_DIFFERENT_REWATCH,
	GTK_FILTER_CHANGE_LESS_STRICT_REWATCH,
	GTK_FILTER_CHANGE_MORE_STRICT_REWATCH
} GtkFilterChange;

DTK_PUBLIC GType gtk_filter_match_get_type(void);
DTK_PUBLIC GType gtk_filter_change_get_type(void);
DTK_PUBLIC GType gtk_string_filter_match_mode_get_type(void);
#define GTK_TYPE_STRING_FILTER_MATCH_MODE (gtk_string_filter_match_mode_get_type())

#define GTK_TYPE_FILTER (gtk_filter_get_type())
DTK_PUBLIC GType gtk_filter_get_type(void);
G_DECLARE_DERIVABLE_TYPE(GtkFilter, gtk_filter, GTK, FILTER, GObject)
struct _GtkFilterClass {
	GObjectClass parent_class;

	gboolean (*match)(GtkFilter *self, gpointer item);
	GtkFilterMatch (*get_strictness)(GtkFilter *self);
};

DTK_PUBLIC gboolean gtk_filter_match(GtkFilter *self, gpointer item);
DTK_PUBLIC GtkFilterMatch gtk_filter_get_strictness(GtkFilter *self);
DTK_PUBLIC void gtk_filter_changed(GtkFilter *self, GtkFilterChange change);

#define GTK_TYPE_STRING_FILTER (gtk_string_filter_get_type())
DTK_PUBLIC GType gtk_string_filter_get_type(void);
G_DECLARE_FINAL_TYPE(GtkStringFilter, gtk_string_filter, GTK, STRING_FILTER, GtkFilter)

DTK_PUBLIC GtkStringFilter *gtk_string_filter_new(GtkExpression *expression);
DTK_PUBLIC GtkExpression *gtk_string_filter_get_expression(GtkStringFilter *self);
DTK_PUBLIC void gtk_string_filter_set_expression(GtkStringFilter *self, GtkExpression *expression);
DTK_PUBLIC const char *gtk_string_filter_get_search(GtkStringFilter *self);
DTK_PUBLIC void gtk_string_filter_set_search(GtkStringFilter *self, const char *search);
DTK_PUBLIC gboolean gtk_string_filter_get_ignore_case(GtkStringFilter *self);
DTK_PUBLIC void gtk_string_filter_set_ignore_case(GtkStringFilter *self, gboolean ignore_case);
DTK_PUBLIC GtkStringFilterMatchMode gtk_string_filter_get_match_mode(GtkStringFilter *self);
DTK_PUBLIC void gtk_string_filter_set_match_mode(GtkStringFilter *self,
						  GtkStringFilterMatchMode mode);

#define GTK_TYPE_FILTER_LIST_MODEL (gtk_filter_list_model_get_type())
DTK_PUBLIC GType gtk_filter_list_model_get_type(void);
G_DECLARE_FINAL_TYPE(GtkFilterListModel, gtk_filter_list_model, GTK, FILTER_LIST_MODEL, GObject)

DTK_PUBLIC GtkFilterListModel *gtk_filter_list_model_new(GListModel *model, GtkFilter *filter);
DTK_PUBLIC GListModel *gtk_filter_list_model_get_model(GtkFilterListModel *self);
DTK_PUBLIC void gtk_filter_list_model_set_model(GtkFilterListModel *self, GListModel *model);
DTK_PUBLIC GtkFilter *gtk_filter_list_model_get_filter(GtkFilterListModel *self);
DTK_PUBLIC void gtk_filter_list_model_set_filter(GtkFilterListModel *self, GtkFilter *filter);
DTK_PUBLIC gboolean gtk_filter_list_model_get_incremental(GtkFilterListModel *self);
DTK_PUBLIC void gtk_filter_list_model_set_incremental(GtkFilterListModel *self,
						      gboolean incremental);
DTK_PUBLIC guint gtk_filter_list_model_get_pending(GtkFilterListModel *self);
DTK_PUBLIC gboolean gtk_filter_list_model_get_watch_items(GtkFilterListModel *self);
DTK_PUBLIC void gtk_filter_list_model_set_watch_items(GtkFilterListModel *self,
						      gboolean watch_items);

G_END_DECLS

#endif /* __GTK_STRING_FILTER_H__ */
