/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * Shared source-compatibility/runtime probe for the list-view stack.
 * Compiled both against DTK public libgtk-4 (headless) and against real
 * upstream GTK 4.24 (host display, skipping with exit 77 when unavailable).
 */
#include <gtk/gtk.h>

#include <stdio.h>
#include <string.h>
#include <unistd.h>

static int failures;

#define CHECK(cond)                                                                           \
	do {                                                                                  \
		if (!(cond)) {                                                                \
			fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);       \
			failures++;                                                           \
		}                                                                             \
	} while (0)

static void destroy_widget(GtkWidget *widget)
{
	if (!widget)
		return;
	if (g_object_is_floating(widget))
		g_object_ref_sink(widget);
	g_object_unref(widget);
}

static gboolean quit_loop_cb(gpointer data)
{
	g_main_loop_quit((GMainLoop *)data);
	return G_SOURCE_REMOVE;
}

static void run_main_loop_ms(guint ms)
{
	GMainLoop *loop = g_main_loop_new(NULL, FALSE);
	g_timeout_add(ms, quit_loop_cb, loop);
	g_main_loop_run(loop);
	g_main_loop_unref(loop);
}

/* ------------------------------------------------------------------ */
/* Bitset                                                              */
/* ------------------------------------------------------------------ */

static void test_bitset(void)
{
	GtkBitset *b = gtk_bitset_new_empty();
	CHECK(gtk_bitset_is_empty(b));
	CHECK(gtk_bitset_add(b, 5));
	CHECK(!gtk_bitset_add(b, 5));
	gtk_bitset_add_range(b, 10, 4);
	gtk_bitset_add_range_closed(b, 20, 22);
	CHECK(gtk_bitset_get_size(b) == 8);
	CHECK(gtk_bitset_get_minimum(b) == 5);
	CHECK(gtk_bitset_get_maximum(b) == 22);
	CHECK(gtk_bitset_get_nth(b, 2) == 11);
	CHECK(gtk_bitset_get_size_in_range(b, 10, 12) == 3);
	CHECK(gtk_bitset_contains(b, 20));
	gtk_bitset_remove_range(b, 11, 2);
	CHECK(!gtk_bitset_contains(b, 11) && gtk_bitset_contains(b, 13));
	CHECK(gtk_bitset_remove(b, 5));
	CHECK(!gtk_bitset_remove(b, 5));

	GtkBitset *copy = gtk_bitset_copy(b);
	CHECK(gtk_bitset_equals(copy, b));
	/* b holds {10,13,20,21,22}; shift-left subtracts indices. */
	gtk_bitset_shift_left(copy, 2);
	CHECK(gtk_bitset_contains(copy, 8));
	CHECK(gtk_bitset_contains(copy, 11));
	gtk_bitset_shift_right(copy, 1);
	CHECK(gtk_bitset_contains(copy, 9));
	CHECK(gtk_bitset_contains(copy, 12));
	gtk_bitset_remove_all(copy);
	CHECK(gtk_bitset_is_empty(copy));

	GtkBitset *a = gtk_bitset_new_range(0, 8);
	GtkBitset *c = gtk_bitset_new_range(4, 8);
	gtk_bitset_union(a, c);
	CHECK(gtk_bitset_get_size(a) == 12);
	gtk_bitset_intersect(a, c);
	CHECK(gtk_bitset_get_size(a) == 8);
	gtk_bitset_subtract(a, c);
	CHECK(gtk_bitset_is_empty(a));
	gtk_bitset_add_rectangle(a, 2, 2, 2, 4);
	CHECK(gtk_bitset_contains(a, 2) && gtk_bitset_contains(a, 6));
	gtk_bitset_remove_rectangle(a, 2, 2, 2, 4);
	CHECK(gtk_bitset_is_empty(a));
	gtk_bitset_add_range(a, 1, 5);
	gtk_bitset_splice(a, 2, 2, 4);
	CHECK(gtk_bitset_get_size(a) == 3);
	CHECK(gtk_bitset_contains(a, 1) && gtk_bitset_contains(a, 6) &&
	      gtk_bitset_contains(a, 7));
	GtkBitsetIter iter;
	guint value = 0;
	CHECK(gtk_bitset_iter_init_first(&iter, a, &value) && value == 1);
	CHECK(gtk_bitset_iter_next(&iter, &value) && value == 6);
	CHECK(gtk_bitset_iter_previous(&iter, &value) && value == 1);
	CHECK(gtk_bitset_iter_get_value(&iter) == 1);
	CHECK(gtk_bitset_iter_is_valid(&iter));
	CHECK(gtk_bitset_iter_init_at(&iter, a, 5, &value) && value == 6);
	CHECK(gtk_bitset_iter_init_last(&iter, a, &value) && value == 7);
	CHECK(!gtk_bitset_iter_next(&iter, &value));
	gtk_bitset_unref(b);
	gtk_bitset_unref(copy);
	gtk_bitset_unref(a);
	gtk_bitset_unref(c);
}

/* ------------------------------------------------------------------ */
/* SingleSelection                                                     */
/* ------------------------------------------------------------------ */

static int sel_changed_count;

static void on_selection_changed(GtkSelectionModel *model, guint position, guint n_items,
				 gpointer data)
{
	(void)model;
	(void)position;
	(void)n_items;
	(*(int *)data)++;
}

static void test_single_selection(void)
{
	const char *strings[] = { "alpha", "beta", "gamma", NULL };
	GtkStringList *list = gtk_string_list_new(strings);
	GtkSingleSelection *sel = gtk_single_selection_new(G_LIST_MODEL(g_object_ref(list)));
	CHECK(GTK_IS_SELECTION_MODEL(sel));
	CHECK(G_IS_LIST_MODEL(sel));
	CHECK(gtk_single_selection_get_model(sel) == G_LIST_MODEL(list));
	CHECK(gtk_single_selection_get_autoselect(sel));
	CHECK(!gtk_single_selection_get_can_unselect(sel));
	CHECK(gtk_single_selection_get_selected(sel) == 0);
	gpointer item = gtk_single_selection_get_selected_item(sel);
	CHECK(item && GTK_IS_STRING_OBJECT(item));
	CHECK(g_strcmp0(gtk_string_object_get_string(GTK_STRING_OBJECT(item)), "alpha") == 0);
	CHECK(g_list_model_get_n_items(G_LIST_MODEL(sel)) == 3);
	int changed = 0;
	g_signal_connect(sel, "selection-changed", G_CALLBACK(on_selection_changed), &changed);
	CHECK(gtk_selection_model_select_item(GTK_SELECTION_MODEL(sel), 1, FALSE));
	CHECK(gtk_single_selection_get_selected(sel) == 1);
	CHECK(changed == 1);
	CHECK(gtk_selection_model_is_selected(GTK_SELECTION_MODEL(sel), 1));
	GtkBitset *range =
		gtk_selection_model_get_selection_in_range(GTK_SELECTION_MODEL(sel), 1, 1);
	CHECK(gtk_bitset_contains(range, 1) && gtk_bitset_get_size(range) == 1);
	gtk_bitset_unref(range);
	changed = 0;
	CHECK(gtk_selection_model_select_item(GTK_SELECTION_MODEL(sel), 10, FALSE));
	CHECK(gtk_single_selection_get_selected(sel) == 1);
	CHECK(!gtk_selection_model_unselect_item(GTK_SELECTION_MODEL(sel), 1));
	CHECK(gtk_single_selection_get_selected(sel) == 1);
	CHECK(!gtk_selection_model_select_all(GTK_SELECTION_MODEL(sel)));
	gtk_single_selection_set_autoselect(sel, FALSE);
	gtk_single_selection_set_can_unselect(sel, TRUE);
	CHECK(gtk_selection_model_unselect_item(GTK_SELECTION_MODEL(sel), 1));
	CHECK(gtk_single_selection_get_selected(sel) == GTK_INVALID_LIST_POSITION);
	CHECK(gtk_single_selection_get_selected_item(sel) == NULL);
	CHECK(gtk_selection_model_select_item(GTK_SELECTION_MODEL(sel), 2, TRUE));
	CHECK(gtk_single_selection_get_selected(sel) == 2);
	CHECK(gtk_selection_model_unselect_all(GTK_SELECTION_MODEL(sel)));
	CHECK(gtk_single_selection_get_selected(sel) == GTK_INVALID_LIST_POSITION);

	gtk_single_selection_set_autoselect(sel, TRUE);
	CHECK(gtk_single_selection_get_selected(sel) == 0);
	gtk_single_selection_set_selected(sel, 2);
	gtk_string_list_remove(list, 2);
	CHECK(gtk_single_selection_get_selected(sel) == 1);
	item = gtk_single_selection_get_selected_item(sel);
	CHECK(item && g_strcmp0(gtk_string_object_get_string(GTK_STRING_OBJECT(item)), "beta") ==
			       0);
	gtk_string_list_append(list, "delta");
	CHECK(g_list_model_get_n_items(G_LIST_MODEL(sel)) == 3);
	gtk_single_selection_set_autoselect(sel, FALSE);
	gtk_single_selection_set_selected(sel, GTK_INVALID_LIST_POSITION);
	CHECK(gtk_single_selection_get_selected(sel) == GTK_INVALID_LIST_POSITION);
	gtk_single_selection_set_model(sel, NULL);
	CHECK(gtk_single_selection_get_model(sel) == NULL);
	CHECK(g_list_model_get_n_items(G_LIST_MODEL(sel)) == 0);
	(void)sel_changed_count;
	g_object_unref(sel);
	g_object_unref(list);
}

/* ------------------------------------------------------------------ */
/* Sorters / SortListModel                                             */
/* ------------------------------------------------------------------ */

static int compare_desc(gconstpointer a, gconstpointer b, gpointer data)
{
	(void)data;
	return -g_strcmp0(gtk_string_object_get_string((GtkStringObject *)a),
			  gtk_string_object_get_string((GtkStringObject *)b));
}

static const char *sorted_name(GtkSortListModel *model, guint pos)
{
	gpointer item = g_list_model_get_item(G_LIST_MODEL(model), pos);
	const char *name = item ? gtk_string_object_get_string(GTK_STRING_OBJECT(item)) : "";
	static char buf[64];
	g_strlcpy(buf, name, sizeof(buf));
	if (item)
		g_object_unref(item);
	return buf;
}

static void test_sorting(void)
{
	const char *strings[] = { "delta", "alpha", "charlie", "bravo", "echo", NULL };
	GtkStringList *list = gtk_string_list_new(strings);
	GtkCustomSorter *custom = gtk_custom_sorter_new(compare_desc, NULL, NULL);
	CHECK(GTK_IS_SORTER(custom));
	CHECK(gtk_sorter_get_order(GTK_SORTER(custom)) == GTK_SORTER_ORDER_PARTIAL);
	GtkSortListModel *sorted = gtk_sort_list_model_new(G_LIST_MODEL(g_object_ref(list)),
							   GTK_SORTER(g_object_ref(custom)));
	CHECK(g_list_model_get_n_items(G_LIST_MODEL(sorted)) == 5);
	CHECK(g_strcmp0(sorted_name(sorted, 0), "echo") == 0);
	CHECK(g_strcmp0(sorted_name(sorted, 4), "alpha") == 0);
	CHECK(gtk_sort_list_model_get_sorter(sorted) == GTK_SORTER(custom));
	CHECK(gtk_sort_list_model_get_model(sorted) == G_LIST_MODEL(list));

	GtkExpression *expr =
		gtk_property_expression_new(GTK_TYPE_STRING_OBJECT, NULL, "string");
	GtkStringSorter *str_sorter = gtk_string_sorter_new(expr);
	CHECK(gtk_string_sorter_get_ignore_case(str_sorter));
	CHECK(gtk_string_sorter_get_collation(str_sorter) == GTK_COLLATION_UNICODE);
	gtk_string_sorter_set_ignore_case(str_sorter, FALSE);
	CHECK(!gtk_string_sorter_get_ignore_case(str_sorter));
	gtk_string_sorter_set_collation(str_sorter, GTK_COLLATION_FILENAME);
	CHECK(gtk_string_sorter_get_collation(str_sorter) == GTK_COLLATION_FILENAME);
	gtk_sort_list_model_set_sorter(sorted, GTK_SORTER(str_sorter));
	CHECK(gtk_sort_list_model_get_sorter(sorted) == GTK_SORTER(str_sorter));
	CHECK(g_strcmp0(sorted_name(sorted, 0), "alpha") == 0);
	CHECK(g_strcmp0(sorted_name(sorted, 4), "echo") == 0);
	gtk_sort_list_model_set_incremental(sorted, TRUE);
	CHECK(gtk_sort_list_model_get_incremental(sorted));
	CHECK(gtk_sort_list_model_get_pending(sorted) == 0);
	gtk_sort_list_model_set_incremental(sorted, FALSE);
	gtk_sort_list_model_set_section_sorter(sorted, GTK_SORTER(str_sorter));
	CHECK(gtk_sort_list_model_get_section_sorter(sorted) == GTK_SORTER(str_sorter));

	gtk_string_list_append(list, "aardvark");
	CHECK(g_list_model_get_n_items(G_LIST_MODEL(sorted)) == 6);
	CHECK(g_strcmp0(sorted_name(sorted, 0), "aardvark") == 0);
	gtk_string_list_remove(list, 0);
	CHECK(g_list_model_get_n_items(G_LIST_MODEL(sorted)) == 5);
	CHECK(g_strcmp0(sorted_name(sorted, 0), "aardvark") == 0);
	gtk_sort_list_model_set_section_sorter(sorted, NULL);
	gtk_sort_list_model_set_sorter(sorted, NULL);
	CHECK(gtk_sort_list_model_get_sorter(sorted) == NULL);
	CHECK(g_strcmp0(sorted_name(sorted, 0), "alpha") == 0);
	gtk_sort_list_model_set_model(sorted, NULL);
	CHECK(g_list_model_get_n_items(G_LIST_MODEL(sorted)) == 0);
	gtk_sort_list_model_set_model(sorted, G_LIST_MODEL(list));


	g_object_unref(sorted);
	g_object_unref(str_sorter);
	g_object_unref(custom);
	g_object_unref(list);
}

/* ------------------------------------------------------------------ */
/* ListView + factory                                                  */
/* ------------------------------------------------------------------ */

typedef struct {
	int setup;
	int bind;
	int unbind;
	int teardown;
	int activate;
	guint activate_pos;
} CompatListCounters;

static void compat_setup(GtkSignalListItemFactory *factory, GtkListItem *item, gpointer data)
{
	(void)factory;
	((CompatListCounters *)data)->setup++;
	GtkWidget *label = gtk_label_new("");
	gtk_list_item_set_child(item, label);
}

static void compat_bind(GtkSignalListItemFactory *factory, GtkListItem *item, gpointer data)
{
	(void)factory;
	CompatListCounters *c = data;
	c->bind++;
	gpointer obj = gtk_list_item_get_item(item);
	const char *text = obj && GTK_IS_STRING_OBJECT(obj) ?
		gtk_string_object_get_string(GTK_STRING_OBJECT(obj)) : "";
	GtkWidget *child = gtk_list_item_get_child(item);
	CHECK(child != NULL);
	if (child && GTK_IS_LABEL(child))
		gtk_label_set_text(GTK_LABEL(child), text);
	guint pos = gtk_list_item_get_position(item);
	char acc[32];
	snprintf(acc, sizeof(acc), "row-%u", pos);
	gtk_list_item_set_accessible_label(item, acc);
	const char *got = gtk_list_item_get_accessible_label(item);
	CHECK(g_strcmp0(got, acc) == 0);
	gtk_list_item_set_accessible_description(item, "desc");
	CHECK(g_strcmp0(gtk_list_item_get_accessible_description(item), "desc") == 0);
	CHECK(gtk_list_item_get_selectable(item));
	CHECK(gtk_list_item_get_activatable(item));
	CHECK(gtk_list_item_get_focusable(item));
	gtk_list_item_set_selectable(item, TRUE);
	gtk_list_item_set_activatable(item, TRUE);
	gtk_list_item_set_focusable(item, TRUE);
	/* Touch selected getter. */
	(void)gtk_list_item_get_selected(item);
}

static void compat_unbind(GtkSignalListItemFactory *factory, GtkListItem *item, gpointer data)
{
	(void)factory;
	(void)item;
	((CompatListCounters *)data)->unbind++;
}

static void compat_teardown(GtkSignalListItemFactory *factory, GtkListItem *item,
			    gpointer data)
{
	(void)factory;
	(void)item;
	((CompatListCounters *)data)->teardown++;
}

static void compat_activate(GtkListView *view, guint position, gpointer data)
{
	(void)view;
	CompatListCounters *c = data;
	c->activate++;
	c->activate_pos = position;
}

static void test_list_view(void)
{
	const char *strings[] = { "one", "two", "three", "four", "five", NULL };
	GtkStringList *list = gtk_string_list_new(strings);
	GtkSingleSelection *sel = gtk_single_selection_new(G_LIST_MODEL(g_object_ref(list)));
	CompatListCounters c = { 0 };
	GtkListItemFactory *factory = gtk_signal_list_item_factory_new();
	CHECK(GTK_IS_LIST_ITEM_FACTORY(factory));
	CHECK(GTK_IS_SIGNAL_LIST_ITEM_FACTORY(factory));
	g_signal_connect(factory, "setup", G_CALLBACK(compat_setup), &c);
	g_signal_connect(factory, "bind", G_CALLBACK(compat_bind), &c);
	g_signal_connect(factory, "unbind", G_CALLBACK(compat_unbind), &c);
	g_signal_connect(factory, "teardown", G_CALLBACK(compat_teardown), &c);
	GtkListItemFactory *hf = gtk_signal_list_item_factory_new();
	GtkWidget *view = gtk_list_view_new(GTK_SELECTION_MODEL(g_object_ref(sel)), factory);
	CHECK(GTK_IS_LIST_VIEW(view));
	gtk_list_view_set_header_factory(GTK_LIST_VIEW(view), hf);
	CHECK(gtk_list_view_get_header_factory(GTK_LIST_VIEW(view)) == hf);
	g_object_unref(hf);
	CHECK(gtk_list_view_get_model(GTK_LIST_VIEW(view)) == GTK_SELECTION_MODEL(sel));
	CHECK(gtk_list_view_get_factory(GTK_LIST_VIEW(view)) == factory);
	gtk_list_view_set_show_separators(GTK_LIST_VIEW(view), TRUE);
	CHECK(gtk_list_view_get_show_separators(GTK_LIST_VIEW(view)));
	gtk_list_view_set_single_click_activate(GTK_LIST_VIEW(view), TRUE);
	CHECK(gtk_list_view_get_single_click_activate(GTK_LIST_VIEW(view)));
	gtk_list_view_set_single_click_activate(GTK_LIST_VIEW(view), FALSE);
	gtk_list_view_set_enable_rubberband(GTK_LIST_VIEW(view), TRUE);
	CHECK(gtk_list_view_get_enable_rubberband(GTK_LIST_VIEW(view)));
	gtk_list_view_set_tab_behavior(GTK_LIST_VIEW(view), GTK_LIST_TAB_ITEM);
	CHECK(gtk_list_view_get_tab_behavior(GTK_LIST_VIEW(view)) == GTK_LIST_TAB_ITEM);
	g_signal_connect(view, "activate", G_CALLBACK(compat_activate), &c);

	GtkWidget *sw = gtk_scrolled_window_new();
	gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(sw), GTK_POLICY_AUTOMATIC,
				       GTK_POLICY_AUTOMATIC);
	gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(sw), view);
	GtkWidget *window = gtk_window_new();
	gtk_window_set_default_size(GTK_WINDOW(window), 300, 200);
	gtk_window_set_child(GTK_WINDOW(window), sw);
	gtk_window_present(GTK_WINDOW(window));
	run_main_loop_ms(120);
	CHECK(c.setup > 0);
	CHECK(c.bind > 0);
	CHECK(c.setup >= 5);

	gtk_list_view_scroll_to(GTK_LIST_VIEW(view), 4,
				GTK_LIST_SCROLL_FOCUS | GTK_LIST_SCROLL_SELECT, NULL);
	run_main_loop_ms(80);
	CHECK(gtk_single_selection_get_selected(sel) == 4);

	gtk_window_destroy(GTK_WINDOW(window));
	run_main_loop_ms(60);
	CHECK(c.teardown > 0);
	g_object_unref(sel);
	g_object_unref(list);
}

/* ------------------------------------------------------------------ */
/* ColumnView                                                          */
/* ------------------------------------------------------------------ */

static int col_name_bind_count;
static int col_size_bind_count;

static void col_name_setup(GtkSignalListItemFactory *factory, GtkListItem *item,
			   gpointer data)
{
	(void)factory;
	(void)data;
	gtk_list_item_set_child(item, gtk_label_new(""));
}

static void col_name_bind(GtkSignalListItemFactory *factory, GtkListItem *item, gpointer data)
{
	(void)factory;
	(void)data;
	col_name_bind_count++;
	gpointer obj = gtk_list_item_get_item(item);
	const char *text = obj && GTK_IS_STRING_OBJECT(obj) ?
		gtk_string_object_get_string(GTK_STRING_OBJECT(obj)) : "";
	GtkWidget *label = gtk_list_item_get_child(item);
	if (label)
		gtk_label_set_text(GTK_LABEL(label), text);
}

static void col_name_unbind(GtkSignalListItemFactory *factory, GtkListItem *item, gpointer data)
{
	(void)factory;
	(void)item;
	(void)data;
}

static void col_name_teardown(GtkSignalListItemFactory *factory, GtkListItem *item,
			      gpointer data)
{
	(void)factory;
	(void)item;
	(void)data;
}

static void col_size_setup(GtkSignalListItemFactory *factory, GtkListItem *item, gpointer data)
{
	(void)factory;
	(void)data;
	gtk_list_item_set_child(item, gtk_label_new(""));
}

static void col_size_bind(GtkSignalListItemFactory *factory, GtkListItem *item, gpointer data)
{
	(void)factory;
	(void)data;
	col_size_bind_count++;
	GtkWidget *label = gtk_list_item_get_child(item);
	if (label)
		gtk_label_set_text(GTK_LABEL(label), "1 KB");
}

static void col_size_unbind(GtkSignalListItemFactory *factory, GtkListItem *item, gpointer data)
{
	(void)factory;
	(void)item;
	(void)data;
}

static void col_size_teardown(GtkSignalListItemFactory *factory, GtkListItem *item,
			      gpointer data)
{
	(void)factory;
	(void)item;
	(void)data;
}

static void test_column_view(void)
{
	const char *strings[] = { "charlie", "alpha", "echo", "bravo", "delta", NULL };
	GtkStringList *list = gtk_string_list_new(strings);
	GtkWidget *view = gtk_column_view_new(NULL);
	CHECK(GTK_IS_COLUMN_VIEW(view));
	CHECK(gtk_column_view_get_columns(GTK_COLUMN_VIEW(view)) != NULL);
	CHECK(g_list_model_get_n_items(gtk_column_view_get_columns(GTK_COLUMN_VIEW(view))) == 0);
	GtkListItemFactory *name_factory = gtk_signal_list_item_factory_new();
	g_signal_connect(name_factory, "setup", G_CALLBACK(col_name_setup), NULL);
	g_signal_connect(name_factory, "bind", G_CALLBACK(col_name_bind), NULL);
	g_signal_connect(name_factory, "unbind", G_CALLBACK(col_name_unbind), NULL);
	g_signal_connect(name_factory, "teardown", G_CALLBACK(col_name_teardown), NULL);
	GtkColumnViewColumn *name_col = gtk_column_view_column_new("Name", name_factory);
	CHECK(GTK_IS_COLUMN_VIEW_COLUMN(name_col));
	CHECK(g_strcmp0(gtk_column_view_column_get_title(name_col), "Name") == 0);
	gtk_column_view_column_set_title(name_col, "File");
	CHECK(g_strcmp0(gtk_column_view_column_get_title(name_col), "File") == 0);
	gtk_column_view_column_set_id(name_col, "file");
	CHECK(g_strcmp0(gtk_column_view_column_get_id(name_col), "file") == 0);
	CHECK(gtk_column_view_column_get_visible(name_col));
	gtk_column_view_column_set_visible(name_col, FALSE);
	CHECK(!gtk_column_view_column_get_visible(name_col));
	gtk_column_view_column_set_visible(name_col, TRUE);
	gtk_column_view_column_set_fixed_width(name_col, 120);
	CHECK(gtk_column_view_column_get_fixed_width(name_col) == 120);
	gtk_column_view_column_set_fixed_width(name_col, -1);
	CHECK(gtk_column_view_column_get_fixed_width(name_col) == -1);
	gtk_column_view_column_set_resizable(name_col, TRUE);
	CHECK(gtk_column_view_column_get_resizable(name_col));
	gtk_column_view_column_set_expand(name_col, TRUE);
	CHECK(gtk_column_view_column_get_expand(name_col));
	gtk_column_view_column_set_expand(name_col, FALSE);

	GtkExpression *expr =
		gtk_property_expression_new(GTK_TYPE_STRING_OBJECT, NULL, "string");
	GtkStringSorter *str_sorter = gtk_string_sorter_new(expr);
	gtk_column_view_column_set_sorter(name_col, GTK_SORTER(str_sorter));
	CHECK(gtk_column_view_column_get_sorter(name_col) == GTK_SORTER(str_sorter));
	gtk_column_view_append_column(GTK_COLUMN_VIEW(view), name_col);
	CHECK(gtk_column_view_column_get_column_view(name_col) == GTK_COLUMN_VIEW(view));
	CHECK(g_list_model_get_n_items(gtk_column_view_get_columns(GTK_COLUMN_VIEW(view))) == 1);

	GtkListItemFactory *size_factory = gtk_signal_list_item_factory_new();
	g_signal_connect(size_factory, "setup", G_CALLBACK(col_size_setup), NULL);
	g_signal_connect(size_factory, "bind", G_CALLBACK(col_size_bind), NULL);
	g_signal_connect(size_factory, "unbind", G_CALLBACK(col_size_unbind), NULL);
	g_signal_connect(size_factory, "teardown", G_CALLBACK(col_size_teardown), NULL);
	GtkColumnViewColumn *size_col = gtk_column_view_column_new("Size", size_factory);
	gtk_column_view_insert_column(GTK_COLUMN_VIEW(view), 1, size_col);
	CHECK(g_list_model_get_n_items(gtk_column_view_get_columns(GTK_COLUMN_VIEW(view))) == 2);

	GtkSortListModel *sorted = gtk_sort_list_model_new(
		G_LIST_MODEL(g_object_ref(list)),
		GTK_SORTER(g_object_ref(gtk_column_view_get_sorter(GTK_COLUMN_VIEW(view)))));
	GtkSingleSelection *sel = gtk_single_selection_new(G_LIST_MODEL(g_object_ref(sorted)));
	gtk_column_view_set_model(GTK_COLUMN_VIEW(view), GTK_SELECTION_MODEL(sel));
	CHECK(gtk_column_view_get_model(GTK_COLUMN_VIEW(view)) == GTK_SELECTION_MODEL(sel));
	gtk_column_view_set_show_row_separators(GTK_COLUMN_VIEW(view), TRUE);
	CHECK(gtk_column_view_get_show_row_separators(GTK_COLUMN_VIEW(view)));
	gtk_column_view_set_show_column_separators(GTK_COLUMN_VIEW(view), TRUE);
	CHECK(gtk_column_view_get_show_column_separators(GTK_COLUMN_VIEW(view)));
	gtk_column_view_set_reorderable(GTK_COLUMN_VIEW(view), FALSE);
	CHECK(!gtk_column_view_get_reorderable(GTK_COLUMN_VIEW(view)));
	gtk_column_view_set_enable_rubberband(GTK_COLUMN_VIEW(view), TRUE);
	CHECK(gtk_column_view_get_enable_rubberband(GTK_COLUMN_VIEW(view)));
	gtk_column_view_set_single_click_activate(GTK_COLUMN_VIEW(view), TRUE);
	CHECK(gtk_column_view_get_single_click_activate(GTK_COLUMN_VIEW(view)));
	gtk_column_view_set_single_click_activate(GTK_COLUMN_VIEW(view), FALSE);
	gtk_column_view_set_tab_behavior(GTK_COLUMN_VIEW(view), GTK_LIST_TAB_CELL);
	CHECK(gtk_column_view_get_tab_behavior(GTK_COLUMN_VIEW(view)) == GTK_LIST_TAB_CELL);
	GtkListItemFactory *row_factory = gtk_signal_list_item_factory_new();
	gtk_column_view_set_row_factory(GTK_COLUMN_VIEW(view), row_factory);
	CHECK(gtk_column_view_get_row_factory(GTK_COLUMN_VIEW(view)) == row_factory);
	gtk_column_view_set_row_factory(GTK_COLUMN_VIEW(view), NULL);
	g_object_unref(row_factory);
	GtkListItemFactory *header_factory = gtk_signal_list_item_factory_new();
	gtk_column_view_set_header_factory(GTK_COLUMN_VIEW(view), header_factory);
	CHECK(gtk_column_view_get_header_factory(GTK_COLUMN_VIEW(view)) == header_factory);
	gtk_column_view_set_header_factory(GTK_COLUMN_VIEW(view), NULL);
	g_object_unref(header_factory);

	gtk_column_view_sort_by_column(GTK_COLUMN_VIEW(view), name_col, GTK_SORT_ASCENDING);
	GtkColumnViewSorter *cvs =
		GTK_COLUMN_VIEW_SORTER(gtk_column_view_get_sorter(GTK_COLUMN_VIEW(view)));
	CHECK(gtk_column_view_sorter_get_primary_sort_column(cvs) == name_col);
	CHECK(gtk_column_view_sorter_get_primary_sort_order(cvs) == GTK_SORT_ASCENDING);
	CHECK(gtk_column_view_sorter_get_n_sort_columns(cvs) == 1);
	GtkSortType order = GTK_SORT_ASCENDING;
	CHECK(gtk_column_view_sorter_get_nth_sort_column(cvs, 0, &order) == name_col);
	CHECK(order == GTK_SORT_ASCENDING);
	CHECK(gtk_column_view_sorter_get_nth_sort_column(cvs, 1, &order) == NULL);
	CHECK(g_strcmp0(sorted_name(sorted, 0), "alpha") == 0);
	gtk_column_view_sort_by_column(GTK_COLUMN_VIEW(view), name_col, GTK_SORT_DESCENDING);
	CHECK(gtk_column_view_sorter_get_primary_sort_order(cvs) == GTK_SORT_DESCENDING);
	CHECK(g_strcmp0(sorted_name(sorted, 0), "echo") == 0);

	GtkWidget *sw = gtk_scrolled_window_new();
	gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(sw), GTK_POLICY_AUTOMATIC,
				       GTK_POLICY_AUTOMATIC);
	gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(sw), view);
	GtkWidget *window = gtk_window_new();
	gtk_window_set_default_size(GTK_WINDOW(window), 360, 240);
	gtk_window_set_child(GTK_WINDOW(window), sw);
	gtk_window_present(GTK_WINDOW(window));
	run_main_loop_ms(140);
	CHECK(col_name_bind_count > 0);
	CHECK(col_size_bind_count > 0);

	gtk_column_view_scroll_to(GTK_COLUMN_VIEW(view), 2, size_col, GTK_LIST_SCROLL_SELECT,
				  NULL);
	run_main_loop_ms(80);
	CHECK(gtk_single_selection_get_selected(sel) == 2);
	CHECK(col_name_bind_count > 0);

	gtk_column_view_column_set_visible(size_col, FALSE);
	run_main_loop_ms(60);
	CHECK(!gtk_column_view_column_get_visible(size_col));
	gtk_column_view_column_set_visible(size_col, TRUE);
	run_main_loop_ms(60);
	CHECK(gtk_column_view_column_get_visible(size_col));

	gtk_column_view_remove_column(GTK_COLUMN_VIEW(view), size_col);
	CHECK(g_list_model_get_n_items(gtk_column_view_get_columns(GTK_COLUMN_VIEW(view))) == 1);
	CHECK(gtk_column_view_column_get_column_view(size_col) == NULL);

	gtk_window_destroy(GTK_WINDOW(window));
	run_main_loop_ms(60);
	g_object_unref(size_col);
	g_object_unref(name_col);
	g_object_unref(str_sorter);
	g_object_unref(sel);
	g_object_unref(sorted);
	g_object_unref(list);
	(void)view;
}

/* ------------------------------------------------------------------ */
/* ListBox bind_model                                                  */
/* ------------------------------------------------------------------ */

typedef struct {
	int created;
	int freed;
} CompatListBoxData;

static GtkWidget *compat_listbox_create(gpointer item, gpointer data)
{
	((CompatListBoxData *)data)->created++;
	const char *text = item && GTK_IS_STRING_OBJECT(item) ?
		gtk_string_object_get_string(GTK_STRING_OBJECT(item)) : "";
	return gtk_label_new(text);
}

static void compat_listbox_free(gpointer data)
{
	((CompatListBoxData *)data)->freed++;
}

static void test_listbox_bind_model(void)
{
	const char *strings[] = { "a", "b", "c", NULL };
	GtkStringList *list = gtk_string_list_new(strings);
	CompatListBoxData data = { 0 };
	GtkWidget *box = gtk_list_box_new();
	gtk_list_box_bind_model(GTK_LIST_BOX(box), G_LIST_MODEL(list), compat_listbox_create,
				&data, NULL);
	CHECK(data.created == 3);
	CHECK(gtk_list_box_get_row_at_index(GTK_LIST_BOX(box), 0) != NULL);
	CHECK(gtk_list_box_get_row_at_index(GTK_LIST_BOX(box), 3) == NULL);
	gtk_string_list_append(list, "d");
	CHECK(data.created == 4);
	CHECK(gtk_list_box_get_row_at_index(GTK_LIST_BOX(box), 3) != NULL);
	gtk_string_list_remove(list, 1);
	CHECK(gtk_list_box_get_row_at_index(GTK_LIST_BOX(box), 3) == NULL);
	gtk_list_box_bind_model(GTK_LIST_BOX(box), NULL, NULL, NULL, NULL);
	CHECK(gtk_list_box_get_row_at_index(GTK_LIST_BOX(box), 0) == NULL);
	gtk_list_box_bind_model(GTK_LIST_BOX(box), G_LIST_MODEL(list), compat_listbox_create,
				&data, compat_listbox_free);
	destroy_widget(box);
	CHECK(data.freed == 1);
	g_object_unref(list);
}

int main(void)
{
	if (!gtk_init_check())
		return 77;
	test_bitset();
	test_single_selection();
	test_sorting();
	test_list_view();
	test_column_view();
	test_listbox_bind_model();
	if (failures) {
		fprintf(stderr, "compat-list-views: %d failure(s)\n", failures);
		return 1;
	}
	printf("compat-list-views: all checks passed\n");
	return 0;
}
