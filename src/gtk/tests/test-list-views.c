/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * Headless behavioral tests for the list-view stack:
 * GtkBitset, GtkSelectionModel, GtkSingleSelection, GtkSorter /
 * GtkCustomSorter / GtkStringSorter, GtkSortListModel, GtkListItem,
 * GtkListItemFactory / GtkSignalListItemFactory, GtkListView,
 * GtkColumnView / GtkColumnViewColumn / GtkColumnViewSorter, and
 * GtkListBox bind_model. Covers virtualization/recycling, selection,
 * activation, keyboard navigation, sorting, column layout and cleanup.
 */
#include <gtk/gtk.h>
#include <gdk/gdkheadless.h>
#include "gdk-private.h"
#include "gtk-private.h"
#include "dtk-listbase-private.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

/* Legacy layout/CSS expectations use the un-compacted default density even
 * for tiny test surfaces; opt these windows out of automatic compact mode. */
static GtkWidget *dtk_test_window_new(void)
{
	GtkWidget *window = gtk_window_new();
	dtk_window_set_auto_compact_enabled(GTK_WINDOW(window), FALSE);
	return window;
}
#define gtk_window_new() dtk_test_window_new()

static int failures;

#define CHECK(cond)                                                                           \
	do {                                                                                  \
		if (!(cond)) {                                                                \
			fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);       \
			failures++;                                                           \
		}                                                                             \
	} while (0)

static void sync_display(void)
{
	GdkDisplay *display = gdk_display_get_default();
	if (display)
		gdk_display_sync(display);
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

static void settle(void)
{
	sync_display();
	run_main_loop_ms(2);
	sync_display();
}

static GtkWidget *present_window(GtkWidget *child, int w, int h, GdkSurface **out_surface)
{
	GtkWidget *window = gtk_window_new();
	gtk_window_set_default_size(GTK_WINDOW(window), w, h);
	if (child)
		gtk_window_set_child(GTK_WINDOW(window), child);
	gtk_window_present(GTK_WINDOW(window));
	GdkSurface *surface = gtk_native_get_surface(GTK_NATIVE(window));
	GdkDisplay *display = gdk_surface_get_display(surface);
	gdk_display_sync(display);
	if (out_surface)
		*out_surface = surface;
	settle();
	return window;
}

static guint32 pixel_at(GdkSurface *surface, int x, int y)
{
	const guint8 *pixels = NULL;
	int w = 0, h = 0, stride = 0;
	if (!gdk_headless_surface_get_pixels(surface, &pixels, &w, &h, &stride))
		return 0;
	if (x < 0 || y < 0 || x >= w || y >= h)
		return 0;
	return *(const guint32 *)(const void *)(pixels + (gsize)y * stride + (gsize)x * 4);
}

static void inject_click(GdkSurface *surface, double x, double y)
{
	gdk_headless_advance_time(surface, 600);
	gdk_headless_inject_pointer_motion(surface, x, y);
	gdk_headless_inject_pointer_button(surface, GDK_BUTTON_PRIMARY, TRUE);
	gdk_headless_inject_pointer_button(surface, GDK_BUTTON_PRIMARY, FALSE);
	sync_display();
}

static void inject_double_click(GdkSurface *surface, double x, double y)
{
	gdk_headless_advance_time(surface, 600);
	gdk_headless_inject_pointer_motion(surface, x, y);
	gdk_headless_inject_pointer_button(surface, GDK_BUTTON_PRIMARY, TRUE);
	gdk_headless_inject_pointer_button(surface, GDK_BUTTON_PRIMARY, FALSE);
	gdk_headless_advance_time(surface, 50);
	gdk_headless_inject_pointer_button(surface, GDK_BUTTON_PRIMARY, TRUE);
	gdk_headless_inject_pointer_button(surface, GDK_BUTTON_PRIMARY, FALSE);
	sync_display();
}

static void inject_key(GdkSurface *surface, guint keyval)
{
	gdk_headless_inject_key(surface, TRUE, keyval);
	gdk_headless_inject_key(surface, FALSE, keyval);
	sync_display();
}

static int count_descendants(GtkWidget *widget)
{
	int count = 0;
	for (GtkWidget *child = gtk_widget_get_first_child(widget); child;
	     child = gtk_widget_get_next_sibling(child))
		count += 1 + count_descendants(child);
	return count;
}

static GtkWidget *find_label_prefix(GtkWidget *widget, const char *prefix)
{
	for (GtkWidget *child = gtk_widget_get_first_child(widget); child;
	     child = gtk_widget_get_next_sibling(child)) {
		if (GTK_IS_LABEL(child)) {
			const char *txt = gtk_label_get_text(GTK_LABEL(child));
			if (txt && g_str_has_prefix(txt, prefix))
				return child;
		}
		GtkWidget *found = find_label_prefix(child, prefix);
		if (found)
			return found;
	}
	return NULL;
}

static GtkWidget *find_first_label(GtkWidget *widget)
{
	for (GtkWidget *child = gtk_widget_get_first_child(widget); child;
	     child = gtk_widget_get_next_sibling(child)) {
		if (GTK_IS_LABEL(child))
			return child;
		GtkWidget *found = find_first_label(child);
		if (found)
			return found;
	}
	return NULL;
}

static GtkWidget *find_row_at_position(GtkWidget *view, int target_y)
{
	for (GtkWidget *child = gtk_widget_get_first_child(view); child;
	     child = gtk_widget_get_next_sibling(child)) {
		if (g_strcmp0(gtk_widget_get_css_name(child), "row") != 0)
			continue;
		GtkAllocation a;
		gtk_widget_get_allocation(child, &a);
		if (a.y <= target_y && target_y < a.y + a.height)
			return child;
	}
	return NULL;
}

/* ------------------------------------------------------------------ */
/* Bitset                                                              */
/* ------------------------------------------------------------------ */

static void test_bitset(void)
{
	GtkBitset *b = gtk_bitset_new_empty();
	CHECK(gtk_bitset_is_empty(b));
	CHECK(gtk_bitset_get_size(b) == 0);
	CHECK(gtk_bitset_get_minimum(b) == G_MAXUINT);
	CHECK(gtk_bitset_get_maximum(b) == G_MAXUINT);
	CHECK(!gtk_bitset_contains(b, 0));
	CHECK(gtk_bitset_add(b, 5));
	CHECK(!gtk_bitset_add(b, 5));
	CHECK(gtk_bitset_add(b, 1));
	gtk_bitset_add_range(b, 10, 5);
	gtk_bitset_add_range_closed(b, 20, 22);
	CHECK(gtk_bitset_get_size(b) == 1 + 1 + 5 + 3);
	CHECK(gtk_bitset_get_minimum(b) == 1);
	CHECK(gtk_bitset_get_maximum(b) == 22);
	CHECK(gtk_bitset_get_nth(b, 0) == 1);
	CHECK(gtk_bitset_get_nth(b, 1) == 5);
	CHECK(gtk_bitset_get_nth(b, 2) == 10);
	CHECK(gtk_bitset_get_nth(b, 7) == 20);
	CHECK(gtk_bitset_get_size_in_range(b, 10, 12) == 3);
	gtk_bitset_remove_range(b, 11, 2);
	CHECK(!gtk_bitset_contains(b, 11) && gtk_bitset_contains(b, 10) &&
	      gtk_bitset_contains(b, 13));
	CHECK(gtk_bitset_remove(b, 10));
	CHECK(!gtk_bitset_remove(b, 10));

	GtkBitset *copy = gtk_bitset_copy(b);
	CHECK(gtk_bitset_equals(copy, b));
	CHECK(gtk_bitset_add(copy, 99));
	CHECK(!gtk_bitset_equals(copy, b));
	gtk_bitset_shift_left(copy, 2);
	CHECK(gtk_bitset_contains(copy, 97));
	gtk_bitset_shift_right(copy, 1);
	CHECK(gtk_bitset_contains(copy, 98));
	gtk_bitset_remove_all(copy);
	CHECK(gtk_bitset_is_empty(copy));

	GtkBitset *a = gtk_bitset_new_range(0, 10);
	GtkBitset *c = gtk_bitset_new_range(5, 10);
	gtk_bitset_union(a, c);
	CHECK(gtk_bitset_get_size(a) == 15);
	gtk_bitset_intersect(a, c);
	CHECK(gtk_bitset_get_size(a) == 10);
	gtk_bitset_difference(a, c);
	CHECK(gtk_bitset_is_empty(a));
	gtk_bitset_add_rectangle(a, 10, 3, 2, 5);
	CHECK(gtk_bitset_get_size(a) == 6);
	CHECK(gtk_bitset_contains(a, 10) && gtk_bitset_contains(a, 12) &&
	      gtk_bitset_contains(a, 15) && gtk_bitset_contains(a, 17));
	gtk_bitset_remove_rectangle(a, 10, 3, 2, 5);
	CHECK(gtk_bitset_is_empty(a));
	gtk_bitset_add_range(a, 1, 5);
	gtk_bitset_splice(a, 2, 2, 4);
	CHECK(gtk_bitset_get_size(a) == 3);
	CHECK(gtk_bitset_contains(a, 1) && !gtk_bitset_contains(a, 2) &&
	      gtk_bitset_contains(a, 6) && gtk_bitset_contains(a, 7));

	GtkBitsetIter iter;
	guint value = 0;
	int count = 0;
	if (gtk_bitset_iter_init_first(&iter, a, &value)) {
		do {
			CHECK(gtk_bitset_contains(a, value));
			count++;
		} while (gtk_bitset_iter_next(&iter, &value));
	}
	CHECK(count == 3);
	CHECK(!gtk_bitset_iter_next(&iter, &value));
	CHECK(gtk_bitset_iter_init_last(&iter, a, &value));
	CHECK(value == 7);
	CHECK(gtk_bitset_iter_previous(&iter, &value));
	CHECK(value == 6);
	CHECK(gtk_bitset_iter_previous(&iter, &value));
	CHECK(value == 1);
	CHECK(gtk_bitset_iter_init_at(&iter, a, 5, &value));
	CHECK(value == 6);
	CHECK(gtk_bitset_iter_get_value(&iter) == 6);
	CHECK(gtk_bitset_iter_is_valid(&iter));

	gtk_bitset_unref(b);
	gtk_bitset_unref(copy);
	gtk_bitset_unref(a);
	gtk_bitset_unref(c);
	GtkBitset *empty = gtk_bitset_new_range(5, 0);
	CHECK(gtk_bitset_is_empty(empty));
	gtk_bitset_unref(empty);
}

/* ------------------------------------------------------------------ */
/* SingleSelection                                                     */
/* ------------------------------------------------------------------ */

typedef struct {
	int selection_changed;
	int items_changed;
	guint pos;
	guint n;
} ModelSignals;

static void on_sel_changed(GtkSelectionModel *model, guint position, guint n_items, gpointer data)
{
	(void)model;
	ModelSignals *s = data;
	s->selection_changed++;
	s->pos = position;
	s->n = n_items;
}

static void on_model_items_changed(GListModel *model, guint position, guint removed, guint added,
				   gpointer data)
{
	(void)model;
	(void)position;
	(void)removed;
	(void)added;
	((ModelSignals *)data)->items_changed++;
}

static void test_single_selection(void)
{
	const char *strings[] = { "alpha", "beta", "gamma", NULL };
	GtkStringList *list = gtk_string_list_new(strings);
	GtkSingleSelection *sel = gtk_single_selection_new(G_LIST_MODEL(g_object_ref(list)));
	CHECK(GTK_IS_SELECTION_MODEL(sel));
	CHECK(G_IS_LIST_MODEL(sel));
	CHECK(gtk_single_selection_get_autoselect(sel));
	CHECK(!gtk_single_selection_get_can_unselect(sel));
	CHECK(gtk_single_selection_get_selected(sel) == 0);
	GtkStringObject *item = gtk_single_selection_get_selected_item(sel);
	CHECK(GTK_IS_STRING_OBJECT(item));
	CHECK(g_strcmp0(gtk_string_object_get_string(item), "alpha") == 0);
	CHECK(g_list_model_get_n_items(G_LIST_MODEL(sel)) == 3);
	GtkStringObject *row = g_list_model_get_item(G_LIST_MODEL(sel), 1);
	CHECK(g_strcmp0(gtk_string_object_get_string(row), "beta") == 0);
	g_object_unref(row);

	ModelSignals sig = { 0 };
	g_signal_connect(sel, "selection-changed", G_CALLBACK(on_sel_changed), &sig);
	g_signal_connect(sel, "items-changed", G_CALLBACK(on_model_items_changed), &sig);

	CHECK(gtk_selection_model_select_item(GTK_SELECTION_MODEL(sel), 1, FALSE));
	CHECK(gtk_single_selection_get_selected(sel) == 1);
	CHECK(sig.selection_changed == 1 && sig.pos == 0 && sig.n == 2);
	CHECK(gtk_selection_model_is_selected(GTK_SELECTION_MODEL(sel), 1));
	item = gtk_single_selection_get_selected_item(sel);
	CHECK(g_strcmp0(gtk_string_object_get_string(item), "beta") == 0);
	GtkBitset *range = gtk_selection_model_get_selection_in_range(GTK_SELECTION_MODEL(sel), 1, 1);
	CHECK(gtk_bitset_contains(range, 1) && gtk_bitset_get_size(range) == 1);
	gtk_bitset_unref(range);
	CHECK(gtk_selection_model_select_item(GTK_SELECTION_MODEL(sel), 9, FALSE));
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

	/* Model changes. */
	gtk_single_selection_set_autoselect(sel, TRUE);
	CHECK(gtk_single_selection_get_selected(sel) == 0);
	gtk_single_selection_set_selected(sel, 2);
	int before = sig.items_changed;
	gtk_string_list_remove(list, 2);
	CHECK(sig.items_changed > before);
	CHECK(gtk_single_selection_get_selected(sel) == 1);
	item = gtk_single_selection_get_selected_item(sel);
	CHECK(item && g_strcmp0(gtk_string_object_get_string(item), "beta") == 0);
	gtk_single_selection_set_selected(sel, 1);
	gtk_string_list_append(list, "delta");
	CHECK(gtk_single_selection_get_selected(sel) == 1);
	CHECK(g_list_model_get_n_items(G_LIST_MODEL(sel)) == 3);
	gtk_single_selection_set_selected(sel, 99);
	CHECK(gtk_single_selection_get_selected(sel) == 1);
	gtk_single_selection_set_autoselect(sel, FALSE);
	gtk_single_selection_set_selected(sel, GTK_INVALID_LIST_POSITION);
	CHECK(gtk_single_selection_get_selected(sel) == GTK_INVALID_LIST_POSITION);

	GtkStringList *list2 = gtk_string_list_new(strings);
	gtk_single_selection_set_model(sel, G_LIST_MODEL(list2));
	CHECK(gtk_single_selection_get_model(sel) == G_LIST_MODEL(list2));
	CHECK(gtk_single_selection_get_selected(sel) == GTK_INVALID_LIST_POSITION);
	gtk_single_selection_set_model(sel, NULL);
	CHECK(gtk_single_selection_get_selected(sel) == GTK_INVALID_LIST_POSITION);
	CHECK(g_list_model_get_n_items(G_LIST_MODEL(sel)) == 0);
	g_object_unref(list2);

	g_object_unref(sel);
	g_object_unref(list);
}

/* ------------------------------------------------------------------ */
/* Sorters / SortListModel                                             */
/* ------------------------------------------------------------------ */

static int compare_strings_desc(gconstpointer a, gconstpointer b, gpointer data)
{
	(void)data;
	const char *sa = gtk_string_object_get_string((GtkStringObject *)a);
	const char *sb = gtk_string_object_get_string((GtkStringObject *)b);
	return -g_strcmp0(sa, sb);
}

static const char *sorted_name(GtkSortListModel *model, guint pos)
{
	gpointer item = g_list_model_get_item(G_LIST_MODEL(model), pos);
	if (!item)
		return "";
	const char *name = gtk_string_object_get_string(GTK_STRING_OBJECT(item));
	static char buf[64];
	g_strlcpy(buf, name, sizeof(buf));
	g_object_unref(item);
	return buf;
}

static void test_sorting(void)
{
	const char *strings[] = { "delta", "alpha", "charlie", "bravo", "echo", NULL };
	GtkStringList *list = gtk_string_list_new(strings);
	GtkCustomSorter *custom = gtk_custom_sorter_new(compare_strings_desc, NULL, NULL);
	CHECK(GTK_IS_SORTER(custom));
	CHECK(gtk_sorter_get_order(GTK_SORTER(custom)) == GTK_SORTER_ORDER_PARTIAL);
	GtkSortListModel *sorted = gtk_sort_list_model_new(G_LIST_MODEL(g_object_ref(list)),
							   GTK_SORTER(g_object_ref(custom)));
	CHECK(G_IS_LIST_MODEL(sorted));
	CHECK(g_list_model_get_n_items(G_LIST_MODEL(sorted)) == 5);
	CHECK(g_strcmp0(sorted_name(sorted, 0), "echo") == 0);
	CHECK(g_strcmp0(sorted_name(sorted, 4), "alpha") == 0);

	GtkCustomSorter *asc = gtk_custom_sorter_new(
		(GCompareDataFunc)(void (*)(void))NULL, NULL, NULL);
	gtk_custom_sorter_set_sort_func(asc, NULL, NULL, NULL);
	CHECK(gtk_sorter_get_order(GTK_SORTER(asc)) == GTK_SORTER_ORDER_NONE);
	g_object_unref(asc);

	GtkExpression *expr =
		gtk_property_expression_new(GTK_TYPE_STRING_OBJECT, NULL, "string");
	GtkStringSorter *str_sorter = gtk_string_sorter_new(expr);
	CHECK(gtk_string_sorter_get_ignore_case(str_sorter));
	CHECK(gtk_string_sorter_get_collation(str_sorter) == GTK_COLLATION_UNICODE);
	CHECK(gtk_string_sorter_get_expression(str_sorter) != NULL);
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
	gtk_sort_list_model_set_section_sorter(sorted, GTK_SORTER(str_sorter));
	CHECK(gtk_sort_list_model_get_section_sorter(sorted) == GTK_SORTER(str_sorter));

	/* Stable order and incremental model changes. */
	gtk_string_list_append(list, "aardvark");
	CHECK(g_list_model_get_n_items(G_LIST_MODEL(sorted)) == 6);
	CHECK(g_strcmp0(sorted_name(sorted, 0), "aardvark") == 0);
	gtk_string_list_remove(list, 0);
	CHECK(g_list_model_get_n_items(G_LIST_MODEL(sorted)) == 5);
	CHECK(g_strcmp0(sorted_name(sorted, 0), "aardvark") == 0);

	/* Sorter invalidation reorders. */
	gtk_string_sorter_set_ignore_case(str_sorter, TRUE);
	CHECK(g_list_model_get_n_items(G_LIST_MODEL(sorted)) == 5);

	/* Custom sorter changed signal reorders too. */
	gtk_custom_sorter_set_sort_func(custom, NULL, NULL, NULL);
	CHECK(gtk_sorter_compare(GTK_SORTER(custom), NULL, NULL) == GTK_ORDERING_EQUAL);

	gtk_sort_list_model_set_sorter(sorted, NULL);
	CHECK(g_strcmp0(sorted_name(sorted, 0), "alpha") == 0);
	gtk_sort_list_model_set_model(sorted, NULL);
	CHECK(g_list_model_get_n_items(G_LIST_MODEL(sorted)) == 0);
	gtk_sort_list_model_set_model(sorted, G_LIST_MODEL(list));
	CHECK(g_list_model_get_n_items(G_LIST_MODEL(sorted)) == 5);

	g_object_unref(sorted);
	g_object_unref(str_sorter);
	g_object_unref(custom);
	g_object_unref(list);
}

/* ------------------------------------------------------------------ */
/* ListView factory helpers                                            */
/* ------------------------------------------------------------------ */

typedef struct {
	int setup;
	int bind;
	int unbind;
	int teardown;
	int activate;
	guint activate_pos;
	int row_selectable_false;
	int row_activatable_false;
} ListCounters;

static void factory_setup(GtkSignalListItemFactory *factory, GtkListItem *item, gpointer data)
{
	(void)factory;
	ListCounters *c = data;
	c->setup++;
	GtkWidget *label = gtk_label_new("");
	gtk_label_set_xalign(GTK_LABEL(label), 0.0f);
	gtk_list_item_set_child(item, label);
}

static void factory_bind(GtkSignalListItemFactory *factory, GtkListItem *item, gpointer data)
{
	(void)factory;
	ListCounters *c = data;
	c->bind++;
	gpointer obj = gtk_list_item_get_item(item);
	const char *text = obj && GTK_IS_STRING_OBJECT(obj) ?
		gtk_string_object_get_string(GTK_STRING_OBJECT(obj)) : "";
	GtkWidget *child = gtk_list_item_get_child(item);
	if (child && GTK_IS_LABEL(child))
		gtk_label_set_text(GTK_LABEL(child), text);
	guint pos = gtk_list_item_get_position(item);
	if ((int)pos == c->row_selectable_false)
		gtk_list_item_set_selectable(item, FALSE);
	if ((int)pos == c->row_activatable_false)
		gtk_list_item_set_activatable(item, FALSE);
}

static void factory_unbind(GtkSignalListItemFactory *factory, GtkListItem *item, gpointer data)
{
	(void)factory;
	(void)item;
	((ListCounters *)data)->unbind++;
}

static void factory_teardown(GtkSignalListItemFactory *factory, GtkListItem *item, gpointer data)
{
	(void)factory;
	(void)item;
	((ListCounters *)data)->teardown++;
}

static void on_list_activate(GtkListView *view, guint position, gpointer data)
{
	(void)view;
	ListCounters *c = data;
	c->activate++;
	c->activate_pos = position;
}

static GtkListItemFactory *make_label_factory(ListCounters *c)
{
	GtkListItemFactory *factory = gtk_signal_list_item_factory_new();
	g_signal_connect(factory, "setup", G_CALLBACK(factory_setup), c);
	g_signal_connect(factory, "bind", G_CALLBACK(factory_bind), c);
	g_signal_connect(factory, "unbind", G_CALLBACK(factory_unbind), c);
	g_signal_connect(factory, "teardown", G_CALLBACK(factory_teardown), c);
	return factory;
}

static char **make_strings(guint n, guint start)
{
	char **strs = g_new0(char *, n + 1);
	for (guint i = 0; i < n; i++) {
		char buf[64];
		snprintf(buf, sizeof(buf), "item-%05u", start + i);
		strs[i] = g_strdup(buf);
	}
	return strs;
}

static void free_strings(char **strs)
{
	if (!strs)
		return;
	for (guint i = 0; strs[i]; i++)
		g_free(strs[i]);
	g_free(strs);
}

static GtkWidget *wrap_scrolled(GtkWidget *child, GtkPolicyType h, GtkPolicyType v)
{
	GtkWidget *sw = gtk_scrolled_window_new();
	gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(sw), h, v);
	gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(sw), child);
	return sw;
}

/* ------------------------------------------------------------------ */
/* ListView virtualization + interaction                               */
/* ------------------------------------------------------------------ */

static void test_list_view_virtualization_and_benchmark(void)
{
	const guint N = 10000;
	char **strs = make_strings(N, 0);
	gint64 t0 = g_get_monotonic_time();
	GtkStringList *list = gtk_string_list_new((const char *const *)strs);
	GtkSingleSelection *sel = gtk_single_selection_new(G_LIST_MODEL(g_object_ref(list)));
	ListCounters c = { 0 };
	GtkListItemFactory *factory = make_label_factory(&c);
	GtkWidget *view = gtk_list_view_new(GTK_SELECTION_MODEL(g_object_ref(sel)), factory);
	GtkWidget *sw = wrap_scrolled(view, GTK_POLICY_AUTOMATIC, GTK_POLICY_AUTOMATIC);
	gint64 t_build = g_get_monotonic_time();
	GdkSurface *surface = NULL;
	GtkWidget *window = present_window(sw, 400, 300, &surface);
	gint64 t_present = g_get_monotonic_time();
	settle();

	guint active = dtk_list_base_get_active_row_count(DTK_LIST_BASE(view));
	CHECK(active > 0 && active < 40);
	CHECK(c.setup > 0 && c.setup < 60);
	CHECK(c.bind >= c.setup);
	CHECK(c.teardown == 0);
	int widgets = count_descendants(view);
	CHECK(widgets < 200); /* far fewer than 10k rows */
	CHECK(gtk_widget_has_css_class(view, "listview"));

	GtkAdjustment *vadj = gtk_scrolled_window_get_vadjustment(GTK_SCROLLED_WINDOW(sw));
	CHECK(vadj != NULL);
	CHECK(gtk_adjustment_get_upper(vadj) > 300.0);

	/* Scroll to end with focus+select. */
	int setup_before = c.setup;
	int bind_before = c.bind;
	gint64 t_scroll0 = g_get_monotonic_time();
	gtk_list_view_scroll_to(GTK_LIST_VIEW(view), N - 1,
				GTK_LIST_SCROLL_FOCUS | GTK_LIST_SCROLL_SELECT, NULL);
	gint64 t_scroll1 = g_get_monotonic_time();
	settle();
	CHECK(gtk_single_selection_get_selected(sel) == N - 1);
	CHECK(dtk_list_base_get_cursor(DTK_LIST_BASE(view)) == N - 1);
	CHECK(dtk_list_base_get_active_row_count(DTK_LIST_BASE(view)) < 40);
	CHECK(c.setup <= setup_before + 8);
	CHECK(c.bind > bind_before);
	CHECK(c.unbind > 0);
	CHECK(gtk_adjustment_get_value(vadj) > 0.0);

	/* Scroll into the middle. */
	gint64 t_scroll2 = g_get_monotonic_time();
	gtk_list_view_scroll_to(GTK_LIST_VIEW(view), 5000, GTK_LIST_SCROLL_FOCUS, NULL);
	gint64 t_scroll3 = g_get_monotonic_time();
	settle();
	CHECK(dtk_list_base_get_cursor(DTK_LIST_BASE(view)) == 5000);
	CHECK(dtk_list_base_get_active_row_count(DTK_LIST_BASE(view)) < 40);
	CHECK(c.setup < 80);
	GtkStringObject *selected = gtk_single_selection_get_selected_item(sel);
	CHECK(selected != NULL);

	/* Text of a visible row should include "item-0500x". */
	CHECK(find_label_prefix(view, "item-050") != NULL);

	/* Model change updates visible rows. */
	gtk_string_list_splice(list, 5000, 1, (const char *const[]){ "replacement", NULL });
	settle();
	CHECK(gtk_single_selection_get_selected(sel) == GTK_INVALID_LIST_POSITION ||
	      g_list_model_get_n_items(G_LIST_MODEL(sel)) == N);
	gtk_string_list_append(list, "tail-item");
	settle();
	CHECK(g_list_model_get_n_items(G_LIST_MODEL(sel)) == N + 1);
	gtk_string_list_remove(list, N);
	settle();

	g_printerr("list-views: 10k build=%.2f ms present=%.2f ms scroll-end=%.2f ms scroll-mid=%.2f ms (setup=%d bind=%d unbind=%d)\n",
		   (double)(t_build - t0) / 1000.0, (double)(t_present - t_build) / 1000.0,
		   (double)(t_scroll1 - t_scroll0) / 1000.0,
		   (double)(t_scroll3 - t_scroll2) / 1000.0, c.setup, c.bind, c.unbind);

	gtk_window_destroy(GTK_WINDOW(window));
	sync_display();
	CHECK(c.teardown == c.setup);
	CHECK(c.teardown > 0);
	g_object_unref(sel);
	g_object_unref(list);
	free_strings(strs);
}

static void test_list_view_interaction(void)
{
	const char *strings[] = { "zero", "one", "two", "three", "four", "five", NULL };
	GtkStringList *list = gtk_string_list_new(strings);
	GtkSingleSelection *sel = gtk_single_selection_new(G_LIST_MODEL(g_object_ref(list)));
	ListCounters c = { .row_selectable_false = 3, .row_activatable_false = 4 };
	GtkListItemFactory *factory = make_label_factory(&c);
	GtkWidget *view = gtk_list_view_new(GTK_SELECTION_MODEL(g_object_ref(sel)), factory);
	g_signal_connect(view, "activate", G_CALLBACK(on_list_activate), &c);
	GtkWidget *sw = wrap_scrolled(view, GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
	GdkSurface *surface = NULL;
	GtkWidget *window = present_window(sw, 300, 300, &surface);
	settle();

	guint row_h = 36;
	GtkWidget *row0 = find_row_at_position(view, 0);
	CHECK(row0 != NULL);
	GtkAllocation alloc;
	gtk_widget_get_allocation(row0, &alloc);
	if (alloc.height > 0)
		row_h = (guint)alloc.height;
	int y0 = 0;

	/* Single click selects row 1. */
	inject_click(surface, 60, y0 + (double)row_h * 1.5);
	settle();
	CHECK(gtk_single_selection_get_selected(sel) == 1);
	CHECK(c.activate == 0);
	CHECK(gtk_widget_is_focus(view));

	/* Single click on non-selectable row 3 keeps selection. */
	inject_click(surface, 60, y0 + (double)row_h * 3.5);
	settle();
	CHECK(gtk_single_selection_get_selected(sel) == 1);

	/* Double click on row 2 activates it. */
	c.activate = 0;
	inject_double_click(surface, 60, y0 + (double)row_h * 2.5);
	settle();
	CHECK(gtk_single_selection_get_selected(sel) == 2);
	CHECK(c.activate == 1 && c.activate_pos == 2);

	/* Double click on non-activatable row 4 selects but does not activate. */
	c.activate = 0;
	inject_double_click(surface, 60, y0 + (double)row_h * 4.5);
	settle();
	CHECK(gtk_single_selection_get_selected(sel) == 4);
	CHECK(c.activate == 0);

	/* single-click-activate activates on a plain click. */
	gtk_list_view_set_single_click_activate(GTK_LIST_VIEW(view), TRUE);
	CHECK(gtk_list_view_get_single_click_activate(GTK_LIST_VIEW(view)));
	c.activate = 0;
	inject_click(surface, 60, y0 + (double)row_h * 0.5);
	settle();
	CHECK(gtk_single_selection_get_selected(sel) == 0);
	CHECK(c.activate == 1 && c.activate_pos == 0);
	gtk_list_view_set_single_click_activate(GTK_LIST_VIEW(view), FALSE);

	/* Keyboard navigation. */
	gtk_widget_grab_focus(view);
	settle();
	dtk_list_base_set_cursor(DTK_LIST_BASE(view), 0);
	c.activate = 0;
	inject_key(surface, GDK_KEY_Down);
	settle();
	CHECK(gtk_single_selection_get_selected(sel) == 1);
	inject_key(surface, GDK_KEY_End);
	settle();
	CHECK(gtk_single_selection_get_selected(sel) == 5);
	inject_key(surface, GDK_KEY_Home);
	settle();
	CHECK(gtk_single_selection_get_selected(sel) == 0);
	inject_key(surface, GDK_KEY_Down);
	inject_key(surface, GDK_KEY_space);
	settle();
	CHECK(gtk_single_selection_get_selected(sel) == 1);
	inject_key(surface, GDK_KEY_Return);
	settle();
	CHECK(c.activate == 1 && c.activate_pos == 1);

	/* Explicit scroll_to flags. */
	gtk_list_view_scroll_to(GTK_LIST_VIEW(view), 5, GTK_LIST_SCROLL_FOCUS, NULL);
	settle();
	CHECK(dtk_list_base_get_cursor(DTK_LIST_BASE(view)) == 5);
	CHECK(gtk_single_selection_get_selected(sel) == 1);

	/* Add a gesture controller to a row child without breaking selection. */
	GtkWidget *child = find_first_label(view);
	CHECK(child != NULL);
	if (child) {
		gboolean gesture_saw = FALSE;
		GtkGesture *longpress = gtk_gesture_long_press_new();
		g_signal_connect_swapped(longpress, "pressed",
					 G_CALLBACK(gtk_widget_grab_focus), NULL);
		(void)gesture_saw;
		gtk_widget_add_controller(child, GTK_EVENT_CONTROLLER(longpress));
	}

	/* Pixel smoke: selected row is visibly highlighted. */
	guint32 selected_px = pixel_at(surface, 10, y0 + (int)row_h + row_h / 2);
	guint32 unselected_px = pixel_at(surface, 10, y0 + (int)row_h * 4 + row_h / 2);
	CHECK(selected_px != unselected_px);

	/* Factory flags / cleanup. */
	gtk_list_view_set_show_separators(GTK_LIST_VIEW(view), TRUE);
	CHECK(gtk_list_view_get_show_separators(GTK_LIST_VIEW(view)));
	gtk_list_view_set_show_separators(GTK_LIST_VIEW(view), FALSE);
	gtk_list_view_set_enable_rubberband(GTK_LIST_VIEW(view), TRUE);
	CHECK(gtk_list_view_get_enable_rubberband(GTK_LIST_VIEW(view)));
	gtk_list_view_set_tab_behavior(GTK_LIST_VIEW(view), GTK_LIST_TAB_ITEM);
	CHECK(gtk_list_view_get_tab_behavior(GTK_LIST_VIEW(view)) == GTK_LIST_TAB_ITEM);
	CHECK(gtk_list_view_get_model(GTK_LIST_VIEW(view)) == GTK_SELECTION_MODEL(sel));
	CHECK(gtk_list_view_get_factory(GTK_LIST_VIEW(view)) != NULL);
	GtkListItemFactory *hf = gtk_signal_list_item_factory_new();
	gtk_list_view_set_header_factory(GTK_LIST_VIEW(view), hf);
	CHECK(gtk_list_view_get_header_factory(GTK_LIST_VIEW(view)) == hf);
	g_object_unref(hf);

	gtk_window_destroy(GTK_WINDOW(window));
	sync_display();
	CHECK(c.teardown == c.setup);
	g_object_unref(sel);
	g_object_unref(list);
}

/* ------------------------------------------------------------------ */
/* ColumnView helpers                                                  */
/* ------------------------------------------------------------------ */

typedef struct {
	int name_setup, name_bind, name_unbind, name_teardown;
	int size_setup, size_bind, size_unbind, size_teardown;
	int activate;
	guint activate_pos;
} ColCounters;

static void col_name_setup(GtkSignalListItemFactory *factory, GtkListItem *item, gpointer data)
{
	(void)factory;
	((ColCounters *)data)->name_setup++;
	GtkWidget *label = gtk_label_new("");
	gtk_label_set_xalign(GTK_LABEL(label), 0.0f);
	gtk_list_item_set_child(item, label);
}

static void col_name_bind(GtkSignalListItemFactory *factory, GtkListItem *item, gpointer data)
{
	(void)factory;
	((ColCounters *)data)->name_bind++;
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
	((ColCounters *)data)->name_unbind++;
}

static void col_name_teardown(GtkSignalListItemFactory *factory, GtkListItem *item, gpointer data)
{
	(void)factory;
	(void)item;
	((ColCounters *)data)->name_teardown++;
}

static void col_size_setup(GtkSignalListItemFactory *factory, GtkListItem *item, gpointer data)
{
	(void)factory;
	((ColCounters *)data)->size_setup++;
	GtkWidget *label = gtk_label_new("");
	gtk_label_set_xalign(GTK_LABEL(label), 0.0f);
	gtk_list_item_set_child(item, label);
}

static void col_size_bind(GtkSignalListItemFactory *factory, GtkListItem *item, gpointer data)
{
	(void)factory;
	((ColCounters *)data)->size_bind++;
	gpointer obj = gtk_list_item_get_item(item);
	const char *text = obj && GTK_IS_STRING_OBJECT(obj) ? "42 KB" : "";
	GtkWidget *label = gtk_list_item_get_child(item);
	if (label)
		gtk_label_set_text(GTK_LABEL(label), text);
}

static void col_size_unbind(GtkSignalListItemFactory *factory, GtkListItem *item, gpointer data)
{
	(void)factory;
	(void)item;
	((ColCounters *)data)->size_unbind++;
}

static void col_size_teardown(GtkSignalListItemFactory *factory, GtkListItem *item, gpointer data)
{
	(void)factory;
	(void)item;
	((ColCounters *)data)->size_teardown++;
}

static void on_column_activate(GtkColumnView *view, guint position, gpointer data)
{
	(void)view;
	ColCounters *c = data;
	c->activate++;
	c->activate_pos = position;
}

typedef struct {
	ColCounters *counters;
	const char *needle;
	int matches;
	int column;
} CellScan;

static void scan_children(GtkWidget *widget, CellScan *scan)
{
	for (GtkWidget *child = gtk_widget_get_first_child(widget); child;
	     child = gtk_widget_get_next_sibling(child)) {
		if (GTK_IS_LABEL(child)) {
			const char *text = gtk_label_get_text(GTK_LABEL(child));
			if (scan->needle && g_strcmp0(text, scan->needle) == 0)
				scan->matches++;
		}
		scan_children(child, scan);
	}
}

static void test_column_view(void)
{
	const char *strings[] = { "charlie", "alpha", "echo", "bravo", "delta", NULL };
	GtkStringList *list = gtk_string_list_new(strings);
	GtkExpression *expr =
		gtk_property_expression_new(GTK_TYPE_STRING_OBJECT, NULL, "string");
	GtkStringSorter *sorter = gtk_string_sorter_new(expr);
	ColCounters c = { 0 };
	GtkListItemFactory *name_factory = gtk_signal_list_item_factory_new();
	g_signal_connect(name_factory, "setup", G_CALLBACK(col_name_setup), &c);
	g_signal_connect(name_factory, "bind", G_CALLBACK(col_name_bind), &c);
	g_signal_connect(name_factory, "unbind", G_CALLBACK(col_name_unbind), &c);
	g_signal_connect(name_factory, "teardown", G_CALLBACK(col_name_teardown), &c);
	GtkListItemFactory *size_factory = gtk_signal_list_item_factory_new();
	g_signal_connect(size_factory, "setup", G_CALLBACK(col_size_setup), &c);
	g_signal_connect(size_factory, "bind", G_CALLBACK(col_size_bind), &c);
	g_signal_connect(size_factory, "unbind", G_CALLBACK(col_size_unbind), &c);
	g_signal_connect(size_factory, "teardown", G_CALLBACK(col_size_teardown), &c);

	GtkColumnViewColumn *name_col =
		gtk_column_view_column_new("Name", name_factory);
	CHECK(name_col != NULL);
	CHECK(g_strcmp0(gtk_column_view_column_get_title(name_col), "Name") == 0);
	CHECK(gtk_column_view_column_get_visible(name_col));
	CHECK(gtk_column_view_column_get_fixed_width(name_col) == -1);
	CHECK(!gtk_column_view_column_get_expand(name_col));
	CHECK(!gtk_column_view_column_get_resizable(name_col));
	gtk_column_view_column_set_id(name_col, "name");
	CHECK(g_strcmp0(gtk_column_view_column_get_id(name_col), "name") == 0);
	gtk_column_view_column_set_fixed_width(name_col, 160);
	CHECK(gtk_column_view_column_get_fixed_width(name_col) == 160);
	gtk_column_view_column_set_sorter(name_col, GTK_SORTER(sorter));
	CHECK(gtk_column_view_column_get_sorter(name_col) == GTK_SORTER(sorter));
	g_object_unref(sorter);
	GtkColumnViewColumn *size_col =
		gtk_column_view_column_new("Size", size_factory);
	gtk_column_view_column_set_fixed_width(size_col, 120);
	gtk_column_view_column_set_expand(size_col, TRUE);
	CHECK(gtk_column_view_column_get_expand(size_col));
	gtk_column_view_column_set_resizable(size_col, TRUE);
	CHECK(gtk_column_view_column_get_resizable(size_col));

	GtkWidget *view = gtk_column_view_new(NULL);
	CHECK(view != NULL);
	g_signal_connect(view, "activate", G_CALLBACK(on_column_activate), &c);
	CHECK(GTK_IS_COLUMN_VIEW(view));
	CHECK(g_strcmp0(gtk_widget_get_css_name(view), "columnview") == 0);
	CHECK(gtk_column_view_get_columns(GTK_COLUMN_VIEW(view)) != NULL);
	CHECK(g_list_model_get_n_items(gtk_column_view_get_columns(GTK_COLUMN_VIEW(view))) == 0);
	gtk_column_view_append_column(GTK_COLUMN_VIEW(view), name_col);
	gtk_column_view_append_column(GTK_COLUMN_VIEW(view), size_col);
	CHECK(g_list_model_get_n_items(gtk_column_view_get_columns(GTK_COLUMN_VIEW(view))) == 2);
	CHECK(gtk_column_view_column_get_column_view(name_col) == GTK_COLUMN_VIEW(view));
	CHECK(gtk_column_view_get_sorter(GTK_COLUMN_VIEW(view)) != NULL);
	GtkSortListModel *sorted = gtk_sort_list_model_new(
		G_LIST_MODEL(g_object_ref(list)),
		GTK_SORTER(g_object_ref(gtk_column_view_get_sorter(GTK_COLUMN_VIEW(view)))));
	GtkSingleSelection *sel = gtk_single_selection_new(G_LIST_MODEL(g_object_ref(sorted)));
	gtk_column_view_set_model(GTK_COLUMN_VIEW(view), GTK_SELECTION_MODEL(g_object_ref(sel)));
	CHECK(gtk_column_view_get_model(GTK_COLUMN_VIEW(view)) == GTK_SELECTION_MODEL(sel));
	CHECK(gtk_column_view_get_reorderable(GTK_COLUMN_VIEW(view)));
	gtk_column_view_set_reorderable(GTK_COLUMN_VIEW(view), FALSE);
	CHECK(!gtk_column_view_get_reorderable(GTK_COLUMN_VIEW(view)));
	gtk_column_view_set_show_row_separators(GTK_COLUMN_VIEW(view), TRUE);
	CHECK(gtk_column_view_get_show_row_separators(GTK_COLUMN_VIEW(view)));
	gtk_column_view_set_show_column_separators(GTK_COLUMN_VIEW(view), TRUE);
	CHECK(gtk_column_view_get_show_column_separators(GTK_COLUMN_VIEW(view)));
	gtk_column_view_set_enable_rubberband(GTK_COLUMN_VIEW(view), TRUE);
	CHECK(gtk_column_view_get_enable_rubberband(GTK_COLUMN_VIEW(view)));

	gtk_column_view_sort_by_column(GTK_COLUMN_VIEW(view), name_col,
				       GTK_SORT_ASCENDING);
	GtkColumnViewSorter *cvs =
		GTK_COLUMN_VIEW_SORTER(gtk_column_view_get_sorter(GTK_COLUMN_VIEW(view)));
	CHECK(gtk_column_view_sorter_get_primary_sort_column(cvs) == name_col);
	CHECK(gtk_column_view_sorter_get_primary_sort_order(cvs) == GTK_SORT_ASCENDING);
	CHECK(gtk_column_view_sorter_get_n_sort_columns(cvs) == 1);
	GtkSortType order = GTK_SORT_DESCENDING;
	CHECK(gtk_column_view_sorter_get_nth_sort_column(cvs, 0, &order) == name_col);
	CHECK(order == GTK_SORT_ASCENDING);
	CHECK(gtk_column_view_sorter_get_nth_sort_column(cvs, 1, NULL) == NULL);
	CHECK(g_strcmp0(sorted_name(sorted, 0), "alpha") == 0);

	GtkWidget *sw = wrap_scrolled(view, GTK_POLICY_AUTOMATIC, GTK_POLICY_AUTOMATIC);
	GdkSurface *surface = NULL;
	GtkWidget *window = present_window(sw, 420, 280, &surface);
	settle();

	CHECK(c.name_setup > 0 && c.size_setup > 0);
	CHECK(c.name_bind > 0 && c.size_bind > 0);
	CHECK(c.name_setup < 40 && c.size_setup < 40);
	CHECK(dtk_list_base_get_active_row_count(DTK_LIST_BASE(view)) < 30);
	CHECK(gtk_widget_has_css_class(view, "columnview"));

	/* Verify column cells display both columns for visible rows. */
	CellScan scan = { &c, "alpha", 0, 0 };
	scan_children(view, &scan);
	CHECK(scan.matches >= 1);
	CellScan scan_size = { &c, "42 KB", 0, 0 };
	scan_children(view, &scan_size);
	CHECK(scan_size.matches >= 5);

	/* Click header of first column toggles sort direction. */
	/* Header height is line height + 14; window content starts at y=0. */
	graphene_rect_t hb;
	GtkWidget *header = NULL;
	for (GtkWidget *child = gtk_widget_get_first_child(view); child;
	     child = gtk_widget_get_next_sibling(child)) {
		if (g_strcmp0(gtk_widget_get_css_name(child), "header") == 0) {
			header = child;
			break;
		}
	}
	CHECK(header != NULL);
	if (header) {
		CHECK(gtk_widget_compute_bounds(header, GTK_WIDGET(view), &hb));
		CHECK(hb.size.height >= 20.0f);
	}
	gtk_column_view_sort_by_column(GTK_COLUMN_VIEW(view), name_col,
				       GTK_SORT_ASCENDING);
	settle();
	CHECK(gtk_column_view_sorter_get_primary_sort_order(cvs) == GTK_SORT_ASCENDING);
	/* Click within header first column (x=30, y=header mid relative window). */
	double hx = 30.0;
	double hy = (header && hb.size.height > 0.0f) ? hb.size.height * 0.5 : 16.0;
	inject_click(surface, hx, hy);
	settle();
	CHECK(gtk_column_view_sorter_get_primary_sort_column(cvs) == name_col);
	CHECK(gtk_column_view_sorter_get_primary_sort_order(cvs) == GTK_SORT_DESCENDING);
	CHECK(g_strcmp0(sorted_name(sorted, 0), "echo") == 0);
	inject_click(surface, hx, hy);
	settle();
	CHECK(gtk_column_view_sorter_get_primary_sort_order(cvs) == GTK_SORT_ASCENDING);
	CHECK(g_strcmp0(sorted_name(sorted, 0), "alpha") == 0);

	/* Row click selection and double-click activation. */
	GtkWidget *row_widget = find_row_at_position(view, (int)(hb.size.height + 10.0f));
	CHECK(row_widget != NULL);
	GtkAllocation ra;
	gtk_widget_get_allocation(row_widget, &ra);
	double row_x = 40.0;
	double row_y = (double)ra.y + (double)ra.height * 0.5;
	/* If the first realized row is not position 0 it is still selectable;
	 * click the second visible row and verify selection changes. */
	inject_click(surface, row_x, row_y);
	settle();
	guint sel_after_click = gtk_single_selection_get_selected(sel);
	CHECK(sel_after_click != GTK_INVALID_LIST_POSITION);
	c.activate = 0;
	inject_double_click(surface, row_x, row_y);
	settle();
	CHECK(c.activate == 1 && c.activate_pos == sel_after_click);

	/* Single-click activation on a column row. */
	gtk_column_view_set_single_click_activate(GTK_COLUMN_VIEW(view), TRUE);
	CHECK(gtk_column_view_get_single_click_activate(GTK_COLUMN_VIEW(view)));
	c.activate = 0;
	inject_click(surface, row_x, row_y);
	settle();
	CHECK(c.activate == 1 && c.activate_pos == sel_after_click);
	gtk_column_view_set_single_click_activate(GTK_COLUMN_VIEW(view), FALSE);

	/* Column visibility toggle rebuilds cells and removes the column. */
	int size_setup_before = c.size_setup;
	gtk_column_view_column_set_visible(size_col, FALSE);
	settle();
	CHECK(!gtk_column_view_column_get_visible(size_col));
	CHECK(c.size_setup == size_setup_before); /* hidden column not recreated */
	CellScan hidden_scan = { &c, "42 KB", 0, 0 };
	scan_children(view, &hidden_scan);
	CHECK(hidden_scan.matches == 0);
	gtk_column_view_column_set_visible(size_col, TRUE);
	settle();
	CHECK(gtk_column_view_column_get_visible(size_col));
	CHECK(c.size_setup > size_setup_before);

	/* Fixed/expand width layout: sum > viewport creates horizontal scroll. */
	gtk_column_view_column_set_fixed_width(name_col, 300);
	gtk_column_view_column_set_fixed_width(size_col, 300);
	gtk_column_view_column_set_expand(size_col, FALSE);
	settle();
	GtkAdjustment *hadj = gtk_scrolled_window_get_hadjustment(GTK_SCROLLED_WINDOW(sw));
	CHECK(hadj != NULL);
	CHECK(gtk_adjustment_get_upper(hadj) >= 600.0);
	CHECK(gtk_adjustment_get_upper(hadj) > gtk_adjustment_get_page_size(hadj));
	gtk_column_view_scroll_to(GTK_COLUMN_VIEW(view), 0, size_col, GTK_LIST_SCROLL_NONE,
				  NULL);
	settle();
	CHECK(gtk_adjustment_get_value(hadj) > 0.0);
	gtk_column_view_scroll_to(GTK_COLUMN_VIEW(view), 0, name_col, GTK_LIST_SCROLL_NONE,
				  NULL);
	settle();
	CHECK(gtk_adjustment_get_value(hadj) < 1.0);

	/* Expand column fills extra viewport width when total < viewport. */
	gtk_column_view_column_set_fixed_width(name_col, 100);
	gtk_column_view_column_set_fixed_width(size_col, 100);
	gtk_column_view_column_set_expand(size_col, TRUE);
	settle();
	gtk_column_view_column_set_visible(size_col, TRUE);
	settle();
	if (header) {
		int widths[4] = { 0 };
		int count = 0;
		for (GtkWidget *child = gtk_widget_get_first_child(header); child && count < 4;
		     child = gtk_widget_get_next_sibling(child)) {
			widths[count++] = gtk_widget_get_width(child);
		}
		CHECK(count == 2);
		CHECK(widths[0] == 100);
		CHECK(widths[1] > 250);
	}

	/* Dynamic column removal and insertion. */
	GtkColumnViewColumn *third = gtk_column_view_column_new(
		"Extra", gtk_signal_list_item_factory_new());
	gtk_column_view_insert_column(GTK_COLUMN_VIEW(view), 0, third);
	settle();
	CHECK(g_list_model_get_n_items(gtk_column_view_get_columns(GTK_COLUMN_VIEW(view))) == 3);
	gtk_column_view_remove_column(GTK_COLUMN_VIEW(view), third);
	settle();
	CHECK(g_list_model_get_n_items(gtk_column_view_get_columns(GTK_COLUMN_VIEW(view))) == 2);
	CHECK(gtk_column_view_column_get_column_view(third) == NULL);
	g_object_unref(third);

	/* Model reset through sorted selection model. */
	gtk_string_list_append(list, "foxtrot");
	settle();
	CHECK(g_list_model_get_n_items(G_LIST_MODEL(sel)) == 6);
	gtk_string_list_remove(list, 5);
	settle();

	/* Pixel smoke: header and selected row drawn. */
	guint32 header_px = pixel_at(surface, 20, 8);
	CHECK(header_px != 0);
	GtkWidget *sel_row = NULL;
	for (GtkWidget *child = gtk_widget_get_first_child(view); child;
	     child = gtk_widget_get_next_sibling(child)) {
		if (g_strcmp0(gtk_widget_get_css_name(child), "row") == 0 &&
		    (gtk_widget_get_state_flags(child) & GTK_STATE_FLAG_SELECTED)) {
			sel_row = child;
			break;
		}
	}
	CHECK(sel_row != NULL);
	if (sel_row) {
		GtkAllocation sa;
		gtk_widget_get_allocation(sel_row, &sa);
		guint32 px = pixel_at(surface, 8, sa.y + sa.height / 2);
		guint32 bg = pixel_at(surface, 400, 270);
		CHECK(px != bg);
	}

	gtk_window_destroy(GTK_WINDOW(window));
	sync_display();
	CHECK(c.name_teardown == c.name_setup);
	CHECK(c.size_teardown == c.size_setup);
	g_object_unref(size_col);
	g_object_unref(name_col);
	g_object_unref(sel);
	g_object_unref(sorted);
	g_object_unref(list);
}

/* ------------------------------------------------------------------ */
/* ColumnView narrow viewport layout                                   */
/* ------------------------------------------------------------------ */

static void narrow_col_setup(GtkSignalListItemFactory *factory, GtkListItem *item,
			     gpointer data)
{
	(void)factory;
	(void)data;
	GtkWidget *label = gtk_label_new("");
	gtk_label_set_xalign(GTK_LABEL(label), 0.0f);
	gtk_label_set_ellipsize(GTK_LABEL(label), PANGO_ELLIPSIZE_END);
	gtk_label_set_max_width_chars(GTK_LABEL(label), 40);
	gtk_widget_set_hexpand(label, TRUE);
	gtk_list_item_set_child(item, label);
}

static void narrow_col_bind(GtkSignalListItemFactory *factory, GtkListItem *item,
			    gpointer data)
{
	(void)data;
	const char *key = g_object_get_data(G_OBJECT(factory), "col-key");
	gpointer obj = gtk_list_item_get_item(item);
	const char *str = obj && GTK_IS_STRING_OBJECT(obj) ?
		gtk_string_object_get_string(GTK_STRING_OBJECT(obj)) : "";
	const char *text = str;
	if (key && g_strcmp0(key, "size") == 0)
		text = "42 KB";
	else if (key && g_strcmp0(key, "modified") == 0)
		text = "2026-01-01 12:00";
	else if (key && g_strcmp0(key, "type") == 0)
		text = "File";
	GtkWidget *label = gtk_list_item_get_child(item);
	if (label)
		gtk_label_set_text(GTK_LABEL(label), text);
}

static GtkColumnViewColumn *narrow_col_new(const char *title, const char *key,
					   int fixed)
{
	GtkListItemFactory *factory =
		gtk_signal_list_item_factory_new();
	g_signal_connect(factory, "setup", G_CALLBACK(narrow_col_setup), NULL);
	g_signal_connect(factory, "bind", G_CALLBACK(narrow_col_bind), NULL);
	g_object_set_data(G_OBJECT(factory), "col-key", (gpointer)key);
	GtkColumnViewColumn *col = gtk_column_view_column_new(title, factory);
	if (fixed >= 0)
		gtk_column_view_column_set_fixed_width(col, fixed);
	return col;
}

static GtkWidget *narrow_column_view_new(GtkWidget **out_sw)
{
	const char *strings[] = {
		"a_very_long_file_name_that_would_overflow_a_narrow_phone_viewport_001.txt",
		"another_extremely_long_filename_for_narrow_layout_verification_002.log",
		"short.txt",
		NULL
	};
	GtkStringList *list = gtk_string_list_new(strings);
	GtkSingleSelection *sel =
		gtk_single_selection_new(G_LIST_MODEL(g_object_ref(list)));
	GtkWidget *view = gtk_column_view_new(GTK_SELECTION_MODEL(g_object_ref(sel)));
	gtk_column_view_set_reorderable(GTK_COLUMN_VIEW(view), FALSE);
	GtkColumnViewColumn *name = narrow_col_new("Name", "name", -1);
	GtkColumnViewColumn *size = narrow_col_new("Size", "size", 68);
	GtkColumnViewColumn *modified = narrow_col_new("Modified", "modified", 106);
	GtkColumnViewColumn *type = narrow_col_new("Type", "type", 68);
	gtk_column_view_column_set_expand(name, TRUE);
	gtk_column_view_append_column(GTK_COLUMN_VIEW(view), name);
	gtk_column_view_append_column(GTK_COLUMN_VIEW(view), size);
	gtk_column_view_append_column(GTK_COLUMN_VIEW(view), modified);
	gtk_column_view_append_column(GTK_COLUMN_VIEW(view), type);
	g_object_unref(name);
	g_object_unref(size);
	g_object_unref(modified);
	g_object_unref(type);
	GtkWidget *sw = wrap_scrolled(view, GTK_POLICY_AUTOMATIC, GTK_POLICY_AUTOMATIC);
	*out_sw = sw;
	g_object_unref(sel);
	g_object_unref(list);
	return view;
}

static GtkWidget *column_view_header(GtkWidget *view)
{
	for (GtkWidget *child = gtk_widget_get_first_child(view); child;
	     child = gtk_widget_get_next_sibling(child)) {
		if (g_strcmp0(gtk_widget_get_css_name(child), "header") == 0)
			return child;
	}
	return NULL;
}

static GtkWidget *column_view_first_row(GtkWidget *view)
{
	for (GtkWidget *child = gtk_widget_get_first_child(view); child;
	     child = gtk_widget_get_next_sibling(child)) {
		if (g_strcmp0(gtk_widget_get_css_name(child), "row") == 0)
			return child;
	}
	return NULL;
}

static void test_column_view_narrow_layout(void)
{
	const int widths[] = { 360, 480 };
	for (gsize wi = 0; wi < G_N_ELEMENTS(widths); wi++) {
		int W = widths[wi];
		GtkWidget *sw = NULL;
		GtkWidget *view = narrow_column_view_new(&sw);
		GtkWidget *window = present_window(sw, W, 400, NULL);
		settle();
		GtkWidget *header = column_view_header(view);
		CHECK(header != NULL);
		if (!header)
			continue;
		GtkWidget *hcells[8] = { 0 };
		int nh = 0;
		for (GtkWidget *c = gtk_widget_get_first_child(header); c && nh < 8;
		     c = gtk_widget_get_next_sibling(c))
			hcells[nh++] = c;
		CHECK(nh == 4);
		if (nh != 4) {
			gtk_window_destroy(GTK_WINDOW(window));
			settle();
			continue;
		}
		graphene_rect_t hr[4];
		for (int i = 0; i < 4; i++) {
			CHECK(gtk_widget_compute_bounds(hcells[i], view, &hr[i]));
			CHECK(hr[i].size.width > 0.0f);
			CHECK(hr[i].origin.x >= -0.5f);
			CHECK(hr[i].origin.x + hr[i].size.width <= (float)W + 0.5f);
			if (i > 0)
				CHECK(fabsf(hr[i].origin.x -
					    (hr[i - 1].origin.x + hr[i - 1].size.width)) < 0.6f);
		}
		CHECK(fabsf(hr[1].size.width - 68.0f) < 0.6f);
		CHECK(fabsf(hr[2].size.width - 106.0f) < 0.6f);
		CHECK(fabsf(hr[3].size.width - 68.0f) < 0.6f);
		float expect_name = (float)W - 68.0f - 106.0f - 68.0f;
		CHECK(fabsf(hr[0].size.width - expect_name) < 0.6f);
		CHECK(hr[0].size.width >= 48.0f);

		/* Realized row cells align with the matching header columns. */
		GtkWidget *row = column_view_first_row(view);
		CHECK(row != NULL);
		if (row) {
			GtkWidget *crow = gtk_widget_get_first_child(row);
			if (crow)
				CHECK(g_strcmp0(gtk_widget_get_css_name(crow), "columnrow") == 0);
			GtkWidget *cells[8] = { 0 };
			int nc = 0;
			if (crow) {
				for (GtkWidget *c = gtk_widget_get_first_child(crow);
				     c && nc < 8; c = gtk_widget_get_next_sibling(c))
					cells[nc++] = c;
			}
			CHECK(nc == 4);
			for (int i = 0; i < nc && i < 4; i++) {
				graphene_rect_t cr;
				CHECK(gtk_widget_compute_bounds(cells[i], view, &cr));
				CHECK(fabsf(cr.origin.x - hr[i].origin.x) < 0.6f);
				CHECK(fabsf(cr.size.width - hr[i].size.width) < 0.6f);
				CHECK(cr.size.width >= 48.0f);
			}
		}
		/* Pixel smoke: header and first row area are painted. */
		GdkSurface *surface = gtk_native_get_surface(GTK_NATIVE(window));
		CHECK(pixel_at(surface, 4, 4) != 0);
		CHECK(pixel_at(surface, 4, (int)hr[0].size.height * 0 + 40) != 0);
		gtk_window_destroy(GTK_WINDOW(window));
		settle();
	}

	/* When the minimum column widths exceed the viewport, horizontal
	 * scrolling becomes available and the header stays synced with cells. */
	GtkWidget *sw = NULL;
	GtkWidget *view = narrow_column_view_new(&sw);
	GdkSurface *surface = NULL;
	GtkWidget *window = present_window(sw, 260, 400, &surface);
	settle();
	GtkAdjustment *hadj = gtk_scrolled_window_get_hadjustment(GTK_SCROLLED_WINDOW(sw));
	CHECK(hadj != NULL);
	if (hadj) {
		CHECK(gtk_adjustment_get_upper(hadj) > gtk_adjustment_get_page_size(hadj));
		double max_scroll = gtk_adjustment_get_upper(hadj) -
				    gtk_adjustment_get_page_size(hadj);
		gtk_adjustment_set_value(hadj, max_scroll);
		settle();
		GtkWidget *header = column_view_header(view);
		GtkWidget *row = column_view_first_row(view);
		CHECK(header != NULL && row != NULL);
		if (header && row) {
			GtkWidget *last_header = NULL;
			for (GtkWidget *c = gtk_widget_get_first_child(header); c;
			     c = gtk_widget_get_next_sibling(c))
				last_header = c;
			CHECK(last_header != NULL);
			GtkWidget *crow = gtk_widget_get_first_child(row);
			GtkWidget *last_cell = NULL;
			if (crow) {
				for (GtkWidget *c = gtk_widget_get_first_child(crow); c;
				     c = gtk_widget_get_next_sibling(c))
					last_cell = c;
			}
			CHECK(last_cell != NULL);
			if (last_header && last_cell) {
				graphene_rect_t lhr, lcr;
				CHECK(gtk_widget_compute_bounds(last_header, sw, &lhr));
				CHECK(gtk_widget_compute_bounds(last_cell, sw, &lcr));
				CHECK(lhr.origin.x >= -1.0f);
				CHECK(lhr.origin.x + lhr.size.width <= 261.0f);
				CHECK(fabsf(lhr.origin.x - lcr.origin.x) < 1.0f);
				CHECK(fabsf(lhr.size.width - lcr.size.width) < 1.0f);
				CHECK(lcr.size.width > 0.0f);
			}
		}
	}
	gtk_window_destroy(GTK_WINDOW(window));
	settle();
}

/* ------------------------------------------------------------------ */
/* ListBox bind_model                                                  */
/* ------------------------------------------------------------------ */

typedef struct {
	int created;
	int freed;
} ListBoxBindData;

static GtkWidget *listbox_create_row(gpointer item, gpointer data)
{
	ListBoxBindData *bd = data;
	bd->created++;
	const char *text = GTK_IS_STRING_OBJECT(item) ?
		gtk_string_object_get_string(GTK_STRING_OBJECT(item)) : "";
	return gtk_label_new(text);
}

static void listbox_free_data(gpointer data)
{
	ListBoxBindData *bd = data;
	bd->freed++;
}

static void test_listbox_bind_model(void)
{
	const char *strings[] = { "a", "b", "c", NULL };
	GtkStringList *list = gtk_string_list_new(strings);
	ListBoxBindData bd = { 0 };
	GtkWidget *box = gtk_list_box_new();
	gtk_list_box_bind_model(GTK_LIST_BOX(box), G_LIST_MODEL(list), listbox_create_row, &bd,
				NULL);
	CHECK(bd.created == 3);
	CHECK(gtk_list_box_get_row_at_index(GTK_LIST_BOX(box), 0) != NULL);
	CHECK(gtk_list_box_get_row_at_index(GTK_LIST_BOX(box), 2) != NULL);
	CHECK(gtk_list_box_get_row_at_index(GTK_LIST_BOX(box), 3) == NULL);
	GtkWidget *row0 = GTK_WIDGET(gtk_list_box_get_row_at_index(GTK_LIST_BOX(box), 0));
	GtkWidget *child = gtk_list_box_row_get_child(GTK_LIST_BOX_ROW(row0));
	CHECK(child && GTK_IS_LABEL(child));
	CHECK(g_strcmp0(gtk_label_get_text(GTK_LABEL(child)), "a") == 0);

	gtk_string_list_append(list, "d");
	CHECK(bd.created == 4);
	CHECK(gtk_list_box_get_row_at_index(GTK_LIST_BOX(box), 3) != NULL);
	gtk_string_list_remove(list, 1);
	CHECK(gtk_list_box_get_row_at_index(GTK_LIST_BOX(box), 3) == NULL);
	row0 = GTK_WIDGET(gtk_list_box_get_row_at_index(GTK_LIST_BOX(box), 1));
	child = gtk_list_box_row_get_child(GTK_LIST_BOX_ROW(row0));
	CHECK(g_strcmp0(gtk_label_get_text(GTK_LABEL(child)), "c") == 0);

	/* Rebinding unbinds previous model/user data and clears old rows. */
	ListBoxBindData bd2 = { 0 };
	GtkStringList *list2 = gtk_string_list_new(strings);
	gtk_list_box_bind_model(GTK_LIST_BOX(box), G_LIST_MODEL(list2), listbox_create_row,
				&bd2, NULL);
	CHECK(bd.created == 4);
	CHECK(bd2.created == 3);
	CHECK(gtk_list_box_get_row_at_index(GTK_LIST_BOX(box), 3) == NULL);
	gtk_string_list_append(list, "should-not-appear");
	CHECK(gtk_list_box_get_row_at_index(GTK_LIST_BOX(box), 3) == NULL);

	gtk_list_box_bind_model(GTK_LIST_BOX(box), NULL, NULL, NULL, NULL);
	CHECK(gtk_list_box_get_row_at_index(GTK_LIST_BOX(box), 0) == NULL);

	/* Destroying a bound list box unbinds and frees user data. */
	GtkWidget *box2 = gtk_list_box_new();
	ListBoxBindData bd3 = { 0 };
	gtk_list_box_bind_model(GTK_LIST_BOX(box2), G_LIST_MODEL(list2), listbox_create_row,
				&bd3, listbox_free_data);
	CHECK(bd3.created == 3);
	CHECK(bd3.freed == 0);
	/* box2 is floating; sink then unref to dispose. */
	if (g_object_is_floating(box2))
		g_object_ref_sink(box2);
	g_object_unref(box2);
	CHECK(bd3.freed == 1);

	/* Cleanup box (floating). */
	if (g_object_is_floating(box))
		g_object_ref_sink(box);
	g_object_unref(box);
	g_object_unref(list);
	g_object_unref(list2);
}

/* ------------------------------------------------------------------ */
/* Factory errors / model reset / cleanup                              */
/* ------------------------------------------------------------------ */

static void test_list_view_model_reset_and_cleanup(void)
{
	const char *strings[] = { "one", "two", "three", "four", "five", "six", "seven", NULL };
	GtkStringList *list = gtk_string_list_new(strings);
	GtkSingleSelection *sel = gtk_single_selection_new(G_LIST_MODEL(g_object_ref(list)));
	ListCounters c = { 0 };
	GtkListItemFactory *factory = make_label_factory(&c);
	GtkWidget *view = gtk_list_view_new(GTK_SELECTION_MODEL(g_object_ref(sel)), factory);
	GtkWidget *sw = wrap_scrolled(view, GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
	GtkWidget *window = present_window(sw, 300, 200, NULL);
	settle();
	CHECK(c.setup > 0 && c.bind > 0);
	int bind_before = c.bind;

	/* Replace model entirely. */
	const char *strings2[] = { "red", "green", "blue", NULL };
	GtkStringList *list2 = gtk_string_list_new(strings2);
	GtkSingleSelection *sel2 = gtk_single_selection_new(G_LIST_MODEL(g_object_ref(list2)));
	gtk_list_view_set_model(GTK_LIST_VIEW(view), GTK_SELECTION_MODEL(sel2));
	settle();
	CHECK(gtk_list_view_get_model(GTK_LIST_VIEW(view)) == GTK_SELECTION_MODEL(sel2));
	CHECK(c.bind > bind_before);
	CHECK(c.setup < 40);

	/* Factory replacement tears down old items and creates new ones. */
	int teardown_before = c.teardown;
	int setup_before = c.setup;
	ListCounters c2 = { 0 };
	GtkListItemFactory *factory2 = make_label_factory(&c2);
	gtk_list_view_set_factory(GTK_LIST_VIEW(view), factory2);
	g_object_unref(factory2);
	settle();
	CHECK(c.teardown == teardown_before + setup_before);
	CHECK(c2.setup > 0 && c2.bind > 0);
	CHECK(gtk_list_view_get_factory(GTK_LIST_VIEW(view)) == factory2);

	/* Remove widget from window and destroy; all rows teardown. */
	gtk_window_destroy(GTK_WINDOW(window));
	sync_display();
	CHECK(c2.teardown == c2.setup);
	g_object_unref(sel);
	g_object_unref(sel2);
	g_object_unref(list);
	g_object_unref(list2);
}

/* ------------------------------------------------------------------ */
/* Gestures, touch, wheel scroll, multiple views                       */
/* ------------------------------------------------------------------ */

static int lp_pressed_count;
static int drag_begin_count;
static int drag_end_count;

static void on_longpress_pressed(GtkGestureLongPress *g, double x, double y, gpointer data)
{
	(void)g;
	(void)x;
	(void)y;
	lp_pressed_count++;
	(*(int *)data)++;
}

static void on_drag_begin(GtkGestureDrag *g, double x, double y, gpointer data)
{
	(void)g;
	(void)x;
	(void)y;
	drag_begin_count++;
	(*(int *)data)++;
}

static void on_drag_end(GtkGestureDrag *g, double ox, double oy, gpointer data)
{
	(void)g;
	(void)ox;
	(void)oy;
	drag_end_count++;
	(*(int *)data)++;
}

static void widget_center_in(GtkWidget *widget, GtkWidget *target, double *x, double *y)
{
	graphene_rect_t b;
	if (!gtk_widget_compute_bounds(widget, target, &b)) {
		*x = 0.0;
		*y = 0.0;
		return;
	}
	*x = b.origin.x + b.size.width * 0.5;
	*y = b.origin.y + b.size.height * 0.5;
}

static void test_list_view_gestures_scroll_and_multi(void)
{
	char **strs = make_strings(100, 0);
	GtkStringList *list = gtk_string_list_new((const char *const *)strs);
	GtkSingleSelection *sel = gtk_single_selection_new(G_LIST_MODEL(g_object_ref(list)));
	ListCounters c = { 0 };
	GtkListItemFactory *factory = make_label_factory(&c);
	GtkWidget *view = gtk_list_view_new(GTK_SELECTION_MODEL(g_object_ref(sel)), factory);
	g_signal_connect(view, "activate", G_CALLBACK(on_list_activate), &c);
	GtkWidget *sw = wrap_scrolled(view, GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
	GdkSurface *surface = NULL;
	GtkWidget *window = present_window(sw, 320, 240, &surface);
	settle();
	dtk_frame_clock_set_time(gdk_surface_get_frame_clock(surface), 1000000);
	/* Long-press on a row child selects on press, fires the gesture and
	 * suppresses single-click activation on release. */
	GtkWidget *label1 = find_label_prefix(view, "item-00001");
	CHECK(label1 != NULL);
	int lp_extra = 0;
	lp_pressed_count = 0;
	if (label1) {
		GtkGesture *lp = gtk_gesture_long_press_new();
		gtk_gesture_long_press_set_delay(GTK_GESTURE_LONG_PRESS(lp), 300);
		g_signal_connect(lp, "pressed", G_CALLBACK(on_longpress_pressed), &lp_extra);
		gtk_widget_add_controller(label1, GTK_EVENT_CONTROLLER(lp));
		gtk_list_view_set_single_click_activate(GTK_LIST_VIEW(view), TRUE);
		double lx, ly;
		widget_center_in(label1, window, &lx, &ly);
			   gtk_widget_get_mapped(window),
			   gtk_widget_get_width(label1), gtk_widget_get_height(label1),
		gdk_headless_advance_time(surface, 1000);
		gdk_headless_inject_pointer_motion(surface, lx, ly);
		gdk_headless_inject_pointer_button(surface, GDK_BUTTON_PRIMARY, TRUE);
		dtk_frame_clock_advance_by(gdk_surface_get_frame_clock(surface), 350 * 1000);
		sync_display();
		CHECK(lp_pressed_count == 1);
		CHECK(gtk_single_selection_get_selected(sel) == 1);
		c.activate = 0;
		gdk_headless_inject_pointer_button(surface, GDK_BUTTON_PRIMARY, FALSE);
		settle();
		CHECK(c.activate == 0);
		lp_pressed_count = 0;
	}

	gtk_list_view_set_single_click_activate(GTK_LIST_VIEW(view), FALSE);
	/* Drag gesture on a row child: drag-begin/end fire and selection still
	 * happens on press; release does not activate. */
	GtkWidget *label2 = find_label_prefix(view, "item-00002");
	CHECK(label2 != NULL);
	int drag_extra = 0;
	drag_begin_count = drag_end_count = 0;
	if (label2) {
		GtkGesture *drag = gtk_gesture_drag_new();
		g_signal_connect(drag, "drag-begin", G_CALLBACK(on_drag_begin), &drag_extra);
		g_signal_connect(drag, "drag-end", G_CALLBACK(on_drag_end), &drag_extra);
		gtk_widget_add_controller(label2, GTK_EVENT_CONTROLLER(drag));
		double lx, ly;
		widget_center_in(label2, window, &lx, &ly);
		gdk_headless_advance_time(surface, 1000);
		gdk_headless_inject_pointer_motion(surface, lx, ly);
		gdk_headless_inject_pointer_button(surface, GDK_BUTTON_PRIMARY, TRUE);
		gdk_headless_inject_pointer_motion(surface, lx + 24.0, ly + 4.0);
		sync_display();
		CHECK(drag_begin_count == 1);
		CHECK(gtk_single_selection_get_selected(sel) == 2);
		gdk_headless_inject_pointer_button(surface, GDK_BUTTON_PRIMARY, FALSE);
		settle();
		CHECK(drag_end_count == 1);
		CHECK(c.activate == 0);
	}
	gtk_list_view_set_single_click_activate(GTK_LIST_VIEW(view), FALSE);

	/* Touch tap selects a row. */
	GtkWidget *label3 = find_label_prefix(view, "item-00003");
	CHECK(label3 != NULL);
	if (label3) {
		double lx, ly;
		widget_center_in(label3, window, &lx, &ly);
		gdk_headless_advance_time(surface, 1000);
		gdk_headless_inject_touch(surface, GDK_TOUCH_BEGIN, lx, ly);
		gdk_headless_inject_touch(surface, GDK_TOUCH_END, lx, ly);
		settle();
		CHECK(gtk_single_selection_get_selected(sel) == 3);
	}

	/* Wheel scroll via the scrolled window. */
	GtkAdjustment *vadj = gtk_scrolled_window_get_vadjustment(GTK_SCROLLED_WINDOW(sw));
	CHECK(vadj != NULL);
	double v_before = gtk_adjustment_get_value(vadj);
	int setup_before = c.setup;
	gdk_headless_inject_scroll_ex(surface, 120, 120, 0.0, 3.0, GDK_SCROLL_DOWN,
				      GDK_SCROLL_UNIT_WHEEL, TRUE);
	settle();
	CHECK(gtk_adjustment_get_value(vadj) > v_before);
	CHECK(dtk_list_base_get_active_row_count(DTK_LIST_BASE(view)) < 30);
	CHECK(c.setup <= setup_before + 8);

	/* Multiple views coexist in one box/window with independent state. */
	const char *strings_a[] = { "A0", "A1", "A2", "A3", NULL };
	const char *strings_b[] = { "B0", "B1", "B2", "B3", NULL };
	GtkStringList *list_a = gtk_string_list_new(strings_a);
	GtkStringList *list_b = gtk_string_list_new(strings_b);
	GtkSingleSelection *sel_a =
		gtk_single_selection_new(G_LIST_MODEL(g_object_ref(list_a)));
	GtkSingleSelection *sel_b =
		gtk_single_selection_new(G_LIST_MODEL(g_object_ref(list_b)));
	ListCounters ca = { 0 }, cb = { 0 };
	GtkWidget *view_a = gtk_list_view_new(
		GTK_SELECTION_MODEL(g_object_ref(sel_a)), make_label_factory(&ca));
	GtkWidget *view_b = gtk_list_view_new(
		GTK_SELECTION_MODEL(g_object_ref(sel_b)), make_label_factory(&cb));
	GtkWidget *sw_a = wrap_scrolled(view_a, GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
	GtkWidget *sw_b = wrap_scrolled(view_b, GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
	gtk_widget_set_size_request(sw_a, 200, 120);
	gtk_widget_set_size_request(sw_b, 200, 120);
	GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 4);
	gtk_box_append(GTK_BOX(box), sw_a);
	gtk_box_append(GTK_BOX(box), sw_b);
	GdkSurface *surface2 = NULL;
	GtkWidget *window2 = present_window(box, 220, 260, &surface2);
	settle();
	CHECK(sel_a != sel_b);
	CHECK(ca.setup > 0 && cb.setup > 0);
	/* Click row B1 in the second view. */
	GtkWidget *label_b = find_label_prefix(view_b, "B1");
	CHECK(label_b != NULL);
	if (label_b) {
		double lx, ly;
		widget_center_in(label_b, window2, &lx, &ly);
		inject_click(surface2, lx, ly);
		settle();
		CHECK(gtk_single_selection_get_selected(sel_b) == 1);
		CHECK(gtk_single_selection_get_selected(sel_a) == 0);
	}
	gtk_window_destroy(GTK_WINDOW(window2));
	sync_display();
	CHECK(ca.teardown == ca.setup);
	CHECK(cb.teardown == cb.setup);
	g_object_unref(sel_a);
	g_object_unref(sel_b);
	g_object_unref(list_a);
	g_object_unref(list_b);

	gtk_window_destroy(GTK_WINDOW(window));
	sync_display();
	CHECK(c.teardown == c.setup);
	g_object_unref(sel);
	g_object_unref(list);
	free_strings(strs);
	(void)drag_extra;
	(void)lp_extra;
}


static void test_flatten_and_no_selection(void)
{
	GtkStringList *a = gtk_string_list_new((const char *const[]){ "a", "b", NULL });
	GtkStringList *b = gtk_string_list_new(NULL);
	GtkStringList *c = gtk_string_list_new((const char *const[]){ "c", NULL });
	GListStore *outer = g_list_store_new(G_TYPE_LIST_MODEL);
	g_list_store_append(outer, a);
	g_list_store_append(outer, b);
	g_list_store_append(outer, c);

	/* gtk_flatten_list_model_new() takes ownership of the model. */
	GtkFlattenListModel *flat = gtk_flatten_list_model_new(G_LIST_MODEL(outer));
	GListModel *flat_model = gtk_flatten_list_model_get_model(flat);
	CHECK(flat_model == G_LIST_MODEL(outer));
	CHECK(g_list_model_get_n_items(G_LIST_MODEL(flat)) == 3);
	CHECK(g_list_model_get_item_type(G_LIST_MODEL(flat)) ==
	      g_list_model_get_item_type(G_LIST_MODEL(a)));
	CHECK(gtk_flatten_list_model_get_model_for_item(flat, 0) == G_LIST_MODEL(a));
	CHECK(gtk_flatten_list_model_get_model_for_item(flat, 1) == G_LIST_MODEL(a));
	CHECK(gtk_flatten_list_model_get_model_for_item(flat, 2) == G_LIST_MODEL(c));
	CHECK(gtk_flatten_list_model_get_model_for_item(flat, 3) == NULL);
	GObject *item = g_list_model_get_item(G_LIST_MODEL(flat), 2);
	CHECK(GTK_IS_STRING_OBJECT(item));
	CHECK(g_strcmp0(gtk_string_object_get_string(GTK_STRING_OBJECT(item)), "c") == 0);
	g_clear_object(&item);

	/* Items appended to a nested model appear in the flat model. */
	gtk_string_list_append(b, "b1");
	CHECK(g_list_model_get_n_items(G_LIST_MODEL(flat)) == 4);
	item = g_list_model_get_item(G_LIST_MODEL(flat), 2);
	CHECK(GTK_IS_STRING_OBJECT(item));
	CHECK(g_strcmp0(gtk_string_object_get_string(GTK_STRING_OBJECT(item)), "b1") == 0);
	g_clear_object(&item);
	CHECK(gtk_flatten_list_model_get_model_for_item(flat, 2) == G_LIST_MODEL(b));

	/* Removing an outer model removes its nested items. */
	g_list_store_remove(G_LIST_STORE(flat_model), 1);
	CHECK(g_list_model_get_n_items(G_LIST_MODEL(flat)) == 3);

	/* Non-list-model outer items are ignored. */
	GListStore *mixed = g_list_store_new(G_TYPE_OBJECT);
	gtk_string_list_append(a, "a1");
	g_list_store_append(mixed, a);
	GObject *plain = g_object_new(G_TYPE_OBJECT, NULL);
	g_list_store_append(mixed, plain);
	g_object_unref(plain);
	gtk_flatten_list_model_set_model(flat, G_LIST_MODEL(mixed));
	CHECK(g_list_model_get_n_items(G_LIST_MODEL(flat)) == 3);
	gtk_flatten_list_model_set_model(flat, NULL);
	CHECK(g_list_model_get_n_items(G_LIST_MODEL(flat)) == 0);
	CHECK(gtk_flatten_list_model_get_model(flat) == NULL);
	g_object_unref(flat);
	g_object_unref(mixed);
	g_object_unref(c);
	g_object_unref(b);
	g_object_unref(a);

	/* GtkNoSelection takes ownership of the model passed to _new(). */
	GtkStringList *names = gtk_string_list_new((const char *const[]){ "one", "two", NULL });
	GtkNoSelection *none = gtk_no_selection_new(G_LIST_MODEL(names));
	CHECK(GTK_IS_SELECTION_MODEL(none));
	CHECK(gtk_no_selection_get_model(none) == G_LIST_MODEL(names));
	CHECK(g_list_model_get_n_items(G_LIST_MODEL(none)) == 2);
	CHECK(!gtk_selection_model_is_selected(GTK_SELECTION_MODEL(none), 0));
	CHECK(!gtk_selection_model_select_item(GTK_SELECTION_MODEL(none), 0, TRUE));
	CHECK(!gtk_selection_model_select_all(GTK_SELECTION_MODEL(none)));
	GtkBitset *sel = gtk_selection_model_get_selection(GTK_SELECTION_MODEL(none));
	CHECK(gtk_bitset_is_empty(sel));
	gtk_bitset_unref(sel);
	gtk_string_list_append(names, "three");
	CHECK(g_list_model_get_n_items(G_LIST_MODEL(none)) == 3);
	gtk_no_selection_set_model(none, NULL);
	CHECK(g_list_model_get_n_items(G_LIST_MODEL(none)) == 0);
	g_object_unref(none);
}

/* ---- Section headers (GtkSectionModel / GtkListHeader) ---------------- */

typedef struct {
	guint starts[16];
	guint ends[16];
	guint n_bound;
	GtkWidget *labels[16];
} HeaderCapture;

static void header_setup_cb(GtkSignalListItemFactory *factory, GObject *object,
			    gpointer data)
{
	(void)factory; (void)data;
	GtkListHeader *header = GTK_LIST_HEADER(object);
	GtkWidget *label = gtk_label_new("");
	gtk_widget_add_css_class(label, "title");
	gtk_list_header_set_child(header, label);
}

static void header_bind_cb(GtkSignalListItemFactory *factory, GObject *object,
			   gpointer data)
{
	(void)factory;
	HeaderCapture *cap = data;
	GtkListHeader *header = GTK_LIST_HEADER(object);
	if (cap->n_bound < G_N_ELEMENTS(cap->starts)) {
		cap->starts[cap->n_bound] = gtk_list_header_get_start(header);
		cap->ends[cap->n_bound] = gtk_list_header_get_end(header);
		cap->labels[cap->n_bound] = gtk_list_header_get_child(header);
		cap->n_bound++;
	}
	GtkWidget *label = gtk_list_header_get_child(header);
	GtkStringObject *item = gtk_list_header_get_item(header);
	if (label && GTK_IS_LABEL(label))
		gtk_label_set_text(GTK_LABEL(label),
				   item ? gtk_string_object_get_string(item) : "");
}

static void item_setup_cb(GtkSignalListItemFactory *factory, GObject *object,
			  gpointer data)
{
	(void)factory; (void)data;
	gtk_list_item_set_child(GTK_LIST_ITEM(object), gtk_label_new("row"));
}

static gboolean widget_contains_text(GtkWidget *widget, const char *needle)
{
	if (GTK_IS_LABEL(widget) &&
	    strstr(gtk_label_get_text(GTK_LABEL(widget)), needle) != NULL)
		return TRUE;
	for (GtkWidget *c = gtk_widget_get_first_child(widget); c;
	     c = gtk_widget_get_next_sibling(c)) {
		if (widget_contains_text(c, needle))
			return TRUE;
	}
	return FALSE;
}

static GtkWidget *find_css_name(GtkWidget *widget, const char *css_name)
{
	if (g_strcmp0(dtk_widget_get_css_name_fast(widget), css_name) == 0)
		return widget;
	for (GtkWidget *c = gtk_widget_get_first_child(widget); c;
	     c = gtk_widget_get_next_sibling(c)) {
		GtkWidget *found = find_css_name(c, css_name);
		if (found)
			return found;
	}
	return NULL;
}

static void test_section_headers(void)
{
	GtkStringList *a = gtk_string_list_new((const char *const[]){ "a1", "a2", NULL });
	GtkStringList *b = gtk_string_list_new((const char *const[]){ "b1", NULL });
	GListStore *outer = g_list_store_new(G_TYPE_LIST_MODEL);
	g_list_store_append(outer, a);
	g_list_store_append(outer, b);
	GtkFlattenListModel *flat = gtk_flatten_list_model_new(G_LIST_MODEL(outer));
	CHECK(G_TYPE_CHECK_INSTANCE_TYPE(flat, GTK_TYPE_SECTION_MODEL));
	guint st = 0, en = 0;
	gtk_section_model_get_section(GTK_SECTION_MODEL(flat), 0, &st, &en);
	CHECK(st == 0 && en == 2);
	gtk_section_model_get_section(GTK_SECTION_MODEL(flat), 2, &st, &en);
	CHECK(st == 2 && en == 3);
	gtk_section_model_get_section(GTK_SECTION_MODEL(flat), 3, &st, &en);
	CHECK(st == 3 && en == G_MAXUINT);

	/* Filter (no filter) and NoSelection pass sections through. */
	GtkFilterListModel *filtered = gtk_filter_list_model_new(
		g_object_ref(G_LIST_MODEL(flat)), NULL);
	CHECK(G_TYPE_CHECK_INSTANCE_TYPE(filtered, GTK_TYPE_SECTION_MODEL));
	gtk_section_model_get_section(GTK_SECTION_MODEL(filtered), 2, &st, &en);
	CHECK(st == 2 && en == 3);
	GtkNoSelection *sel = gtk_no_selection_new(g_object_ref(G_LIST_MODEL(filtered)));
	CHECK(G_TYPE_CHECK_INSTANCE_TYPE(sel, GTK_TYPE_SECTION_MODEL));
	gtk_section_model_get_section(GTK_SECTION_MODEL(sel), 0, &st, &en);
	CHECK(st == 0 && en == 2);

	HeaderCapture cap;
	memset(&cap, 0, sizeof(cap));
	GtkListItemFactory *hfactory = gtk_signal_list_item_factory_new();
	g_signal_connect(hfactory, "setup", G_CALLBACK(header_setup_cb), &cap);
	g_signal_connect(hfactory, "bind", G_CALLBACK(header_bind_cb), &cap);
	GtkListItemFactory *ifactory = gtk_signal_list_item_factory_new();
	g_signal_connect(ifactory, "setup", G_CALLBACK(item_setup_cb), NULL);
	GtkWidget *view = gtk_list_view_new(GTK_SELECTION_MODEL(g_object_ref(sel)), ifactory);
	gtk_list_view_set_header_factory(GTK_LIST_VIEW(view), hfactory);
	GtkWidget *scrolled = gtk_scrolled_window_new();
	gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(scrolled), view);
	GtkWidget *window = present_window(scrolled, 300, 300, NULL);
	settle();
	CHECK(cap.n_bound == 2);
	CHECK(cap.starts[0] == 0 && cap.ends[0] == 2);
	CHECK(cap.starts[1] == 2 && cap.ends[1] == 3);
	CHECK(cap.labels[0] && g_strcmp0(gtk_label_get_text(GTK_LABEL(cap.labels[0])),
					"a1") == 0);
	CHECK(cap.labels[1] && g_strcmp0(gtk_label_get_text(GTK_LABEL(cap.labels[1])),
					"b1") == 0);
	GtkWidget *header_widget = find_css_name(view, "header");
	CHECK(header_widget != NULL);
	if (header_widget) {
		CHECK(gtk_widget_get_visible(header_widget));
		CHECK(gtk_widget_get_height(header_widget) > 0);
	}
	gtk_window_destroy(GTK_WINDOW(window));
	settle();
	g_object_unref(hfactory);

	/* GtkBuilderListItemFactory header template with lookup on GtkListHeader. */
	const char *header_xml =
		"<interface><template class=\"GtkListHeader\"><property name=\"child\">"
		"<object class=\"GtkLabel\"><binding name=\"label\">"
		"<lookup name=\"string\" type=\"GtkStringObject\">"
		"<lookup name=\"item\">GtkListHeader</lookup></lookup></binding>"
		"</object></property></template></interface>";
	const char *item_xml =
		"<interface><template class=\"GtkListItem\"><property name=\"child\">"
		"<object class=\"GtkLabel\"><property name=\"label\">row</property>"
		"</object></property></template></interface>";
	GBytes *hbytes = g_bytes_new_static(header_xml, strlen(header_xml));
	GBytes *ibytes = g_bytes_new_static(item_xml, strlen(item_xml));
	GtkListItemFactory *bf_header = gtk_builder_list_item_factory_new_from_bytes(
		NULL, hbytes);
	GtkListItemFactory *bf_item = gtk_builder_list_item_factory_new_from_bytes(
		NULL, ibytes);
	g_bytes_unref(hbytes);
	g_bytes_unref(ibytes);
	GtkWidget *view2 = gtk_list_view_new(GTK_SELECTION_MODEL(g_object_ref(sel)),
					     bf_item);
	gtk_list_view_set_header_factory(GTK_LIST_VIEW(view2), bf_header);
	GtkWidget *scrolled2 = gtk_scrolled_window_new();
	gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(scrolled2), view2);
	GtkWidget *window2 = present_window(scrolled2, 300, 300, NULL);
	settle();
	CHECK(widget_contains_text(view2, "a1"));
	CHECK(widget_contains_text(view2, "b1"));
	CHECK(widget_contains_text(view2, "row"));
	gtk_window_destroy(GTK_WINDOW(window2));
	settle();
	g_object_unref(bf_header);
	g_object_unref(sel);
	g_object_unref(filtered);
	g_object_unref(flat);
	g_object_unref(a);
	g_object_unref(b);
}

int main(void)
{
	if (!gtk_init_check())
		return 77;
	test_bitset();
	test_single_selection();
	test_sorting();
	test_list_view_virtualization_and_benchmark();
	test_list_view_interaction();
	test_column_view();
	test_column_view_narrow_layout();
	test_listbox_bind_model();
	test_list_view_model_reset_and_cleanup();
	test_list_view_gestures_scroll_and_multi();
	test_flatten_and_no_selection();
	test_section_headers();
	if (failures) {
		fprintf(stderr, "test-list-views: %d failure(s)\n", failures);
		return 1;
	}
	printf("test-list-views: all checks passed\n");
	return 0;
}
