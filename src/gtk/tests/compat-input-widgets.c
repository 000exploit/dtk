/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * Shared source-compatibility/runtime probe for the input/display widget
 * batch. Compiled both against DTK public libgtk-4 (headless, with
 * -DDTK_WIDGETS_COMPAT_DTK) and against real upstream GTK 4.24 (host display,
 * skipping with exit 77 when no display is available). Only upstream GTK 4.24
 * API is used unguarded; DTK-only extensions are wrapped in
 * #ifdef DTK_WIDGETS_COMPAT_DTK.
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

static void bounds_in(GtkWidget *widget, GtkWidget *target, float *x, float *y, float *w,
		      float *h)
{
	graphene_rect_t b;
	if (!gtk_widget_compute_bounds(widget, target, &b)) {
		*x = *y = *w = *h = 0;
		return;
	}
	*x = b.origin.x;
	*y = b.origin.y;
	*w = b.size.width;
	*h = b.size.height;
}

/* ------------------------------------------------------------------ */
/* SpinButton                                                          */
/* ------------------------------------------------------------------ */

typedef struct {
	int value_changed;
	int wrapped;
	int output_calls;
	int input_calls;
} CompatSpinCounters;

static void on_spin_value_changed(GtkSpinButton *spin, gpointer data)
{
	(void)spin;
	((CompatSpinCounters *)data)->value_changed++;
}
static void on_spin_wrapped(GtkSpinButton *spin, gpointer data)
{
	(void)spin;
	((CompatSpinCounters *)data)->wrapped++;
}
static gboolean on_spin_output(GtkSpinButton *spin, gpointer data)
{
	((CompatSpinCounters *)data)->output_calls++;
	gtk_editable_set_text(GTK_EDITABLE(spin), "42");
	return TRUE;
}
static gint on_spin_input(GtkSpinButton *spin, gpointer new_value, gpointer data)
{
	((CompatSpinCounters *)data)->input_calls++;
	const char *text = gtk_editable_get_text(GTK_EDITABLE(spin));
	if (text && text[0] == 'V') {
		*(double *)new_value = g_ascii_strtod(text + 1, NULL);
		return TRUE;
	}
	return FALSE;
}

static void test_spin_button(void)
{
	GtkWidget *spin = gtk_spin_button_new_with_range(0.0, 10.0, 0.5);
	CHECK(GTK_IS_SPIN_BUTTON(spin));
	CHECK(gtk_spin_button_get_digits(GTK_SPIN_BUTTON(spin)) == 1);
	double min = -1, max = -1, step = -1, page = -1;
	gtk_spin_button_get_range(GTK_SPIN_BUTTON(spin), &min, &max);
	gtk_spin_button_get_increments(GTK_SPIN_BUTTON(spin), &step, &page);
	CHECK(min == 0.0 && max == 10.0);
	CHECK(step == 0.5 && page == 5.0);
	CHECK(gtk_spin_button_get_value(GTK_SPIN_BUTTON(spin)) == 0.0);
	CHECK(g_strcmp0(gtk_editable_get_text(GTK_EDITABLE(spin)), "0.0") == 0);
	CHECK(gtk_spin_button_get_numeric(GTK_SPIN_BUTTON(spin)));
	CHECK(gtk_editable_get_editable(GTK_EDITABLE(spin)));
	CHECK(gtk_spin_button_get_update_policy(GTK_SPIN_BUTTON(spin)) == GTK_UPDATE_ALWAYS);
	CHECK(!gtk_spin_button_get_wrap(GTK_SPIN_BUTTON(spin)));
	CHECK(!gtk_spin_button_get_snap_to_ticks(GTK_SPIN_BUTTON(spin)));

	CompatSpinCounters c = { 0 };
	g_signal_connect(spin, "value-changed", G_CALLBACK(on_spin_value_changed), &c);
	g_signal_connect(spin, "wrapped", G_CALLBACK(on_spin_wrapped), &c);
	gtk_spin_button_set_range(GTK_SPIN_BUTTON(spin), 1.0, 5.0);
	CHECK(gtk_spin_button_get_value(GTK_SPIN_BUTTON(spin)) == 1.0);
	CHECK(g_strcmp0(gtk_editable_get_text(GTK_EDITABLE(spin)), "1.0") == 0);
	gtk_spin_button_set_digits(GTK_SPIN_BUTTON(spin), 2);
	CHECK(gtk_spin_button_get_digits(GTK_SPIN_BUTTON(spin)) == 2);
	CHECK(g_strcmp0(gtk_editable_get_text(GTK_EDITABLE(spin)), "1.00") == 0);
	gtk_spin_button_set_increments(GTK_SPIN_BUTTON(spin), 1.0, 2.0);
	gtk_spin_button_get_increments(GTK_SPIN_BUTTON(spin), &step, &page);
	CHECK(step == 1.0 && page == 2.0);
	gtk_spin_button_spin(GTK_SPIN_BUTTON(spin), GTK_SPIN_STEP_FORWARD, 0);
	CHECK(gtk_spin_button_get_value(GTK_SPIN_BUTTON(spin)) == 2.0);
	CHECK(c.value_changed >= 1);
	gtk_spin_button_spin(GTK_SPIN_BUTTON(spin), GTK_SPIN_PAGE_FORWARD, 0);
	CHECK(gtk_spin_button_get_value(GTK_SPIN_BUTTON(spin)) == 4.0);
	gtk_spin_button_spin(GTK_SPIN_BUTTON(spin), GTK_SPIN_HOME, 0);
	CHECK(gtk_spin_button_get_value(GTK_SPIN_BUTTON(spin)) == 1.0);
	gtk_spin_button_spin(GTK_SPIN_BUTTON(spin), GTK_SPIN_END, 0);
	CHECK(gtk_spin_button_get_value(GTK_SPIN_BUTTON(spin)) == 5.0);
	gtk_spin_button_set_wrap(GTK_SPIN_BUTTON(spin), TRUE);
	CHECK(gtk_spin_button_get_wrap(GTK_SPIN_BUTTON(spin)));
	gtk_spin_button_spin(GTK_SPIN_BUTTON(spin), GTK_SPIN_STEP_FORWARD, 0);
	CHECK(gtk_spin_button_get_value(GTK_SPIN_BUTTON(spin)) == 1.0);
	CHECK(c.wrapped == 1);
	gtk_spin_button_set_wrap(GTK_SPIN_BUTTON(spin), FALSE);

	gtk_spin_button_set_value(GTK_SPIN_BUTTON(spin), 3.25);
	CHECK(gtk_spin_button_get_value(GTK_SPIN_BUTTON(spin)) == 3.25);
	CHECK(g_strcmp0(gtk_editable_get_text(GTK_EDITABLE(spin)), "3.25") == 0);
	CHECK(gtk_spin_button_get_value_as_int(GTK_SPIN_BUTTON(spin)) == 3);
	gtk_editable_set_text(GTK_EDITABLE(spin), "4.75");
	gtk_spin_button_update(GTK_SPIN_BUTTON(spin));
	CHECK(gtk_spin_button_get_value(GTK_SPIN_BUTTON(spin)) == 4.75);
	CHECK(g_strcmp0(gtk_editable_get_text(GTK_EDITABLE(spin)), "4.75") == 0);

	gtk_spin_button_set_update_policy(GTK_SPIN_BUTTON(spin), GTK_UPDATE_IF_VALID);
	CHECK(gtk_spin_button_get_update_policy(GTK_SPIN_BUTTON(spin)) == GTK_UPDATE_IF_VALID);
	gtk_spin_button_set_numeric(GTK_SPIN_BUTTON(spin), FALSE);
	CHECK(!gtk_spin_button_get_numeric(GTK_SPIN_BUTTON(spin)));
	gtk_editable_set_text(GTK_EDITABLE(spin), "bogus");
	gtk_spin_button_update(GTK_SPIN_BUTTON(spin));
	CHECK(gtk_spin_button_get_value(GTK_SPIN_BUTTON(spin)) == 4.75);
	CHECK(g_strcmp0(gtk_editable_get_text(GTK_EDITABLE(spin)), "4.75") == 0);

	gtk_spin_button_set_snap_to_ticks(GTK_SPIN_BUTTON(spin), TRUE);
	CHECK(gtk_spin_button_get_snap_to_ticks(GTK_SPIN_BUTTON(spin)));
	gtk_spin_button_set_update_policy(GTK_SPIN_BUTTON(spin), GTK_UPDATE_ALWAYS);
	gtk_editable_set_text(GTK_EDITABLE(spin), "3.7");
	gtk_spin_button_update(GTK_SPIN_BUTTON(spin));
	CHECK(gtk_spin_button_get_value(GTK_SPIN_BUTTON(spin)) == 4.0);
	gtk_spin_button_set_snap_to_ticks(GTK_SPIN_BUTTON(spin), FALSE);

	/* Shared adjustment and custom output/input signals. */
	GtkAdjustment *adj = gtk_spin_button_get_adjustment(GTK_SPIN_BUTTON(spin));
	CHECK(adj != NULL);
	gtk_adjustment_set_value(adj, 2.0);
	CHECK(gtk_spin_button_get_value(GTK_SPIN_BUTTON(spin)) == 2.0);
	gtk_spin_button_set_adjustment(GTK_SPIN_BUTTON(spin), NULL);
	CHECK(gtk_spin_button_get_adjustment(GTK_SPIN_BUTTON(spin)) != NULL);
	destroy_widget(spin);

	GtkWidget *spin2 = gtk_spin_button_new_with_range(0, 100, 1);
	CompatSpinCounters c2 = { 0 };
	g_signal_connect(spin2, "output", G_CALLBACK(on_spin_output), &c2);
	gtk_spin_button_set_value(GTK_SPIN_BUTTON(spin2), 7.0);
	CHECK(c2.output_calls >= 1);
	CHECK(g_strcmp0(gtk_editable_get_text(GTK_EDITABLE(spin2)), "42") == 0);
	destroy_widget(spin2);

	GtkWidget *spin3 = gtk_spin_button_new(NULL, 0.0, 0);
	gtk_spin_button_set_range(GTK_SPIN_BUTTON(spin3), 0.0, 100.0);
	gtk_spin_button_set_numeric(GTK_SPIN_BUTTON(spin3), FALSE);
	CompatSpinCounters c3 = { 0 };
	g_signal_connect(spin3, "input", G_CALLBACK(on_spin_input), &c3);
	gtk_editable_set_text(GTK_EDITABLE(spin3), "V17");
	gtk_spin_button_update(GTK_SPIN_BUTTON(spin3));
	CHECK(c3.input_calls == 1);
	CHECK(gtk_spin_button_get_value(GTK_SPIN_BUTTON(spin3)) == 17.0);
	gtk_spin_button_set_activates_default(GTK_SPIN_BUTTON(spin3), TRUE);
	CHECK(gtk_spin_button_get_activates_default(GTK_SPIN_BUTTON(spin3)));
	gtk_spin_button_set_climb_rate(GTK_SPIN_BUTTON(spin3), 0.5);
	CHECK(gtk_spin_button_get_climb_rate(GTK_SPIN_BUTTON(spin3)) == 0.5);
	destroy_widget(spin3);
}

/* ------------------------------------------------------------------ */
/* SearchEntry                                                         */
/* ------------------------------------------------------------------ */

typedef struct {
	int changed;
	int search_changed;
	int stop_search;
	int activate;
	int next_match;
	int previous_match;
} CompatSearchCounters;

static void on_search_changed(GtkSearchEntry *e, gpointer data)
{
	(void)e;
	((CompatSearchCounters *)data)->changed++;
}
static void on_search_search_changed(GtkSearchEntry *e, gpointer data)
{
	(void)e;
	((CompatSearchCounters *)data)->search_changed++;
}
static void on_search_stop(GtkSearchEntry *e, gpointer data)
{
	(void)e;
	((CompatSearchCounters *)data)->stop_search++;
}
static void on_search_activate(GtkSearchEntry *e, gpointer data)
{
	(void)e;
	((CompatSearchCounters *)data)->activate++;
}
static void on_search_next(GtkSearchEntry *e, gpointer data)
{
	(void)e;
	((CompatSearchCounters *)data)->next_match++;
}
static void on_search_prev(GtkSearchEntry *e, gpointer data)
{
	(void)e;
	((CompatSearchCounters *)data)->previous_match++;
}

static void test_search_entry(void)
{
	GtkWidget *search = gtk_search_entry_new();
	CHECK(GTK_IS_SEARCH_ENTRY(search));
	CHECK(gtk_search_entry_get_search_delay(GTK_SEARCH_ENTRY(search)) == 150);
	gtk_search_entry_set_search_delay(GTK_SEARCH_ENTRY(search), 0);
	CHECK(gtk_search_entry_get_search_delay(GTK_SEARCH_ENTRY(search)) == 0);
	gtk_search_entry_set_placeholder_text(GTK_SEARCH_ENTRY(search), "Find...");
	CHECK(g_strcmp0(gtk_search_entry_get_placeholder_text(GTK_SEARCH_ENTRY(search)),
			"Find...") == 0);
	gtk_search_entry_set_input_purpose(GTK_SEARCH_ENTRY(search), GTK_INPUT_PURPOSE_EMAIL);
	CHECK(gtk_search_entry_get_input_purpose(GTK_SEARCH_ENTRY(search)) ==
	      GTK_INPUT_PURPOSE_EMAIL);
	gtk_search_entry_set_input_hints(GTK_SEARCH_ENTRY(search),
					 GTK_INPUT_HINT_NO_SPELLCHECK | GTK_INPUT_HINT_NO_EMOJI);
	CHECK(gtk_search_entry_get_input_hints(GTK_SEARCH_ENTRY(search)) ==
	      (GTK_INPUT_HINT_NO_SPELLCHECK | GTK_INPUT_HINT_NO_EMOJI));
	GtkWidget *capture = gtk_label_new("capture");
	gtk_search_entry_set_key_capture_widget(GTK_SEARCH_ENTRY(search), capture);
	CHECK(gtk_search_entry_get_key_capture_widget(GTK_SEARCH_ENTRY(search)) == capture);
	gtk_search_entry_set_key_capture_widget(GTK_SEARCH_ENTRY(search), NULL);
	CHECK(gtk_search_entry_get_key_capture_widget(GTK_SEARCH_ENTRY(search)) == NULL);
	destroy_widget(capture);

	CompatSearchCounters c = { 0 };
	g_signal_connect(search, "changed", G_CALLBACK(on_search_changed), &c);
	g_signal_connect(search, "search-changed", G_CALLBACK(on_search_search_changed), &c);
	g_signal_connect(search, "stop-search", G_CALLBACK(on_search_stop), &c);
	g_signal_connect(search, "activate", G_CALLBACK(on_search_activate), &c);
	g_signal_connect(search, "next-match", G_CALLBACK(on_search_next), &c);
	g_signal_connect(search, "previous-match", G_CALLBACK(on_search_prev), &c);
	gtk_editable_set_text(GTK_EDITABLE(search), "hello");
	CHECK(g_strcmp0(gtk_editable_get_text(GTK_EDITABLE(search)), "hello") == 0);
	CHECK(c.changed >= 1);
	run_main_loop_ms(60);
	CHECK(c.search_changed >= 1);
	int sc = c.search_changed;
	gtk_editable_set_text(GTK_EDITABLE(search), "");
	CHECK(g_strcmp0(gtk_editable_get_text(GTK_EDITABLE(search)), "") == 0);
	CHECK(c.search_changed > sc);
	gtk_editable_set_text(GTK_EDITABLE(search), "abcdef");
	gtk_editable_select_region(GTK_EDITABLE(search), 0, 3);
	int s = -1, e = -1;
	CHECK(gtk_editable_get_selection_bounds(GTK_EDITABLE(search), &s, &e));
	CHECK(s == 0 && e == 3);
	gtk_editable_set_editable(GTK_EDITABLE(search), FALSE);
	CHECK(!gtk_editable_get_editable(GTK_EDITABLE(search)));
	gtk_editable_set_editable(GTK_EDITABLE(search), TRUE);
	CHECK(gtk_editable_get_editable(GTK_EDITABLE(search)));
	/* Signals are connectable in both toolkits. */
	g_signal_emit_by_name(search, "stop-search");
	CHECK(c.stop_search == 1);
	g_signal_emit_by_name(search, "next-match");
	g_signal_emit_by_name(search, "previous-match");
	CHECK(c.next_match == 1 && c.previous_match == 1);
	destroy_widget(search);
}

/* ------------------------------------------------------------------ */
/* StringList / StringObject                                           */
/* ------------------------------------------------------------------ */

typedef struct {
	int items_changed;
	guint position;
	guint removed;
	guint added;
} CompatModelSig;

static void on_items_changed(GListModel *model, guint position, guint removed, guint added,
			     gpointer data)
{
	(void)model;
	CompatModelSig *sig = data;
	sig->items_changed++;
	sig->position = position;
	sig->removed = removed;
	sig->added = added;
}

static void test_string_list(void)
{
	const char *initial[] = { "one", "two", "three", NULL };
	GtkStringList *list = gtk_string_list_new(initial);
	CHECK(GTK_IS_STRING_LIST(list));
	GListModel *model = G_LIST_MODEL(list);
	CHECK(g_type_is_a(g_list_model_get_item_type(model), G_TYPE_OBJECT));
	CHECK(g_list_model_get_n_items(model) == 3);
	CHECK(g_strcmp0(gtk_string_list_get_string(list, 1), "two") == 0);
	CHECK(gtk_string_list_get_string(list, 9) == NULL);
	CHECK(gtk_string_list_find(list, "three") == 2);
	CHECK(gtk_string_list_find(list, "missing") == G_MAXUINT);
	GObject *item = g_list_model_get_item(model, 0);
	CHECK(item != NULL && GTK_IS_STRING_OBJECT(item));
	CHECK(g_strcmp0(gtk_string_object_get_string(GTK_STRING_OBJECT(item)), "one") == 0);
	g_object_unref(item);
	GtkStringObject *obj = gtk_string_object_new("solo");
	CHECK(g_strcmp0(gtk_string_object_get_string(obj), "solo") == 0);
	g_object_unref(obj);
	CompatModelSig sig = { 0 };
	g_signal_connect(list, "items-changed", G_CALLBACK(on_items_changed), &sig);
	gtk_string_list_append(list, "four");
	CHECK(sig.items_changed == 1 && sig.position == 3 && sig.removed == 0 && sig.added == 1);
	char *owned = g_strdup("five");
	gtk_string_list_take(list, owned);
	CHECK(g_list_model_get_n_items(model) == 5);
	gtk_string_list_remove(list, 1);
	CHECK(sig.items_changed == 3 && sig.position == 1 && sig.removed == 1 && sig.added == 0);
	CHECK(g_strcmp0(gtk_string_list_get_string(list, 1), "three") == 0);
	const char *adds[] = { "x", "y", NULL };
	gtk_string_list_splice(list, 1, 2, adds);
	CHECK(sig.items_changed == 4 && sig.position == 1 && sig.removed == 2 && sig.added == 2);
	CHECK(g_strcmp0(gtk_string_list_get_string(list, 1), "x") == 0);
	CHECK(g_strcmp0(gtk_string_list_get_string(list, 2), "y") == 0);
	CHECK(g_list_model_get_n_items(model) == 4);
	g_object_unref(list);
}

/* ------------------------------------------------------------------ */
/* DropDown / Expression                                               */
/* ------------------------------------------------------------------ */

static int dd_selected_notifies;
static void on_dd_selected(GObject *obj, GParamSpec *pspec, gpointer data)
{
	(void)obj;
	(void)pspec;
	(void)data;
	dd_selected_notifies++;
}

static void test_drop_down(void)
{
	const char *strings[] = { "Red", "Green", "Blue", NULL };
	GtkWidget *dd = gtk_drop_down_new_from_strings(strings);
	CHECK(GTK_IS_DROP_DOWN(dd));
	GListModel *model = gtk_drop_down_get_model(GTK_DROP_DOWN(dd));
	CHECK(model != NULL && g_list_model_get_n_items(model) == 3);
	CHECK(gtk_drop_down_get_selected(GTK_DROP_DOWN(dd)) == 0);
	CHECK(gtk_drop_down_get_selected_item(GTK_DROP_DOWN(dd)) != NULL);
	gpointer item = gtk_drop_down_get_selected_item(GTK_DROP_DOWN(dd));
	CHECK(GTK_IS_STRING_OBJECT(item));
	CHECK(g_strcmp0(gtk_string_object_get_string(GTK_STRING_OBJECT(item)), "Red") == 0);
	CHECK(gtk_drop_down_get_show_arrow(GTK_DROP_DOWN(dd)));
	CHECK(!gtk_drop_down_get_enable_search(GTK_DROP_DOWN(dd)));
	CHECK(gtk_drop_down_get_search_match_mode(GTK_DROP_DOWN(dd)) ==
	      GTK_STRING_FILTER_MATCH_MODE_PREFIX);
	g_signal_connect(dd, "notify::selected", G_CALLBACK(on_dd_selected), NULL);
	dd_selected_notifies = 0;
	gtk_drop_down_set_selected(GTK_DROP_DOWN(dd), 2);
	CHECK(dd_selected_notifies == 1);
	CHECK(gtk_drop_down_get_selected(GTK_DROP_DOWN(dd)) == 2);
	item = gtk_drop_down_get_selected_item(GTK_DROP_DOWN(dd));
	CHECK(g_strcmp0(gtk_string_object_get_string(GTK_STRING_OBJECT(item)), "Blue") == 0);
	dd_selected_notifies = 0;
	gtk_drop_down_set_selected(GTK_DROP_DOWN(dd), 2);
	gtk_drop_down_set_selected(GTK_DROP_DOWN(dd), GTK_INVALID_LIST_POSITION);
	gtk_drop_down_set_selected(GTK_DROP_DOWN(dd), 99);
	CHECK(dd_selected_notifies == 0);
	CHECK(gtk_drop_down_get_selected(GTK_DROP_DOWN(dd)) == 2);
	gtk_drop_down_set_show_arrow(GTK_DROP_DOWN(dd), FALSE);
	CHECK(!gtk_drop_down_get_show_arrow(GTK_DROP_DOWN(dd)));
	gtk_drop_down_set_enable_search(GTK_DROP_DOWN(dd), TRUE);
	CHECK(gtk_drop_down_get_enable_search(GTK_DROP_DOWN(dd)));
	gtk_drop_down_set_search_match_mode(GTK_DROP_DOWN(dd), GTK_STRING_FILTER_MATCH_MODE_EXACT);
	CHECK(gtk_drop_down_get_search_match_mode(GTK_DROP_DOWN(dd)) ==
	      GTK_STRING_FILTER_MATCH_MODE_EXACT);
	gtk_drop_down_set_search_match_mode(GTK_DROP_DOWN(dd),
					    GTK_STRING_FILTER_MATCH_MODE_SUBSTRING);
	CHECK(gtk_drop_down_get_search_match_mode(GTK_DROP_DOWN(dd)) ==
	      GTK_STRING_FILTER_MATCH_MODE_SUBSTRING);
	/* Factories are only tested via the DTK-specific storage checks. */

	GtkStringList *list = gtk_string_list_new(strings);
	gtk_drop_down_set_model(GTK_DROP_DOWN(dd), G_LIST_MODEL(list));
	CHECK(gtk_drop_down_get_model(GTK_DROP_DOWN(dd)) == G_LIST_MODEL(list));
	CHECK(gtk_drop_down_get_selected(GTK_DROP_DOWN(dd)) == 0);
	CHECK(gtk_drop_down_get_selected_item(GTK_DROP_DOWN(dd)) != NULL);
	g_object_unref(list);
	gtk_drop_down_set_model(GTK_DROP_DOWN(dd), NULL);
	CHECK(gtk_drop_down_get_model(GTK_DROP_DOWN(dd)) == NULL);
	CHECK(gtk_drop_down_get_selected(GTK_DROP_DOWN(dd)) == GTK_INVALID_LIST_POSITION);
	CHECK(gtk_drop_down_get_selected_item(GTK_DROP_DOWN(dd)) == NULL);

	GtkExpression *expr = gtk_property_expression_new(GTK_TYPE_STRING_OBJECT, NULL, "string");
	CHECK(expr != NULL);
	CHECK(gtk_expression_get_value_type(expr) == G_TYPE_STRING);
	CHECK(!gtk_expression_is_static(expr));
	GtkStringObject *so = gtk_string_object_new("ExprValue");
	GValue value = G_VALUE_INIT;
	CHECK(gtk_expression_evaluate(expr, so, &value));
	CHECK(G_VALUE_HOLDS_STRING(&value));
	CHECK(g_strcmp0(g_value_get_string(&value), "ExprValue") == 0);
	g_value_unset(&value);
	g_object_unref(so);
	gtk_drop_down_set_expression(GTK_DROP_DOWN(dd), expr);
	CHECK(gtk_drop_down_get_expression(GTK_DROP_DOWN(dd)) == expr);
	gtk_expression_unref(expr);
	destroy_widget(dd);

	/* gtk_drop_down_new consumes the model and expression references. */
	GtkStringList *list2 = gtk_string_list_new(strings);
	GtkWidget *dd2 = gtk_drop_down_new(G_LIST_MODEL(list2), NULL);
	CHECK(GTK_IS_DROP_DOWN(dd2));
	CHECK(gtk_drop_down_get_selected(GTK_DROP_DOWN(dd2)) == 0);
	item = gtk_drop_down_get_selected_item(GTK_DROP_DOWN(dd2));
	CHECK(GTK_IS_STRING_OBJECT(item));
	CHECK(g_strcmp0(gtk_string_object_get_string(GTK_STRING_OBJECT(item)), "Red") == 0);
	destroy_widget(dd2);
}

/* ------------------------------------------------------------------ */
/* ComboBoxText                                                        */
/* ------------------------------------------------------------------ */

static int combo_changed;
static void on_combo_changed(GtkComboBoxText *combo, gpointer data)
{
	(void)combo;
	(void)data;
	combo_changed++;
}

static void test_combo_box_text(void)
{
	GtkWidget *combo = gtk_combo_box_text_new();
	CHECK(GTK_IS_COMBO_BOX_TEXT(combo));
	CHECK(gtk_combo_box_get_active(GTK_COMBO_BOX(combo)) == -1);
	CHECK(gtk_combo_box_text_get_active_text(GTK_COMBO_BOX_TEXT(combo)) == NULL);
	CHECK(gtk_combo_box_get_active_id(GTK_COMBO_BOX(combo)) == NULL);
	CHECK(!gtk_combo_box_get_has_entry(GTK_COMBO_BOX(combo)));
	g_signal_connect(combo, "changed", G_CALLBACK(on_combo_changed), NULL);
	combo_changed = 0;
	gtk_combo_box_text_append(GTK_COMBO_BOX_TEXT(combo), "a", "Alpha");
	gtk_combo_box_text_append(GTK_COMBO_BOX_TEXT(combo), "b", "Beta");
	gtk_combo_box_text_prepend(GTK_COMBO_BOX_TEXT(combo), "z", "Zero");
	gtk_combo_box_text_insert(GTK_COMBO_BOX_TEXT(combo), 1, "m", "Mid");
	CHECK(combo_changed == 0);
	CHECK(gtk_combo_box_get_active(GTK_COMBO_BOX(combo)) == -1);
	gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(combo), "Tail");
	gtk_combo_box_text_prepend_text(GTK_COMBO_BOX_TEXT(combo), "Head");
	gtk_combo_box_text_insert_text(GTK_COMBO_BOX_TEXT(combo), 2, "Ins");
	gtk_combo_box_set_active(GTK_COMBO_BOX(combo), 3);
	CHECK(combo_changed == 1);
	CHECK(gtk_combo_box_get_active(GTK_COMBO_BOX(combo)) == 3);
	CHECK(g_strcmp0(gtk_combo_box_get_active_id(GTK_COMBO_BOX(combo)), "m") == 0);
	char *text = gtk_combo_box_text_get_active_text(GTK_COMBO_BOX_TEXT(combo));
	CHECK(g_strcmp0(text, "Mid") == 0);
	g_free(text);
	CHECK(gtk_combo_box_set_active_id(GTK_COMBO_BOX(combo), "z"));
	CHECK(gtk_combo_box_get_active(GTK_COMBO_BOX(combo)) == 1);
	CHECK(g_strcmp0(gtk_combo_box_get_active_id(GTK_COMBO_BOX(combo)), "z") == 0);
	CHECK(!gtk_combo_box_set_active_id(GTK_COMBO_BOX(combo), "missing"));
	CHECK(gtk_combo_box_get_active(GTK_COMBO_BOX(combo)) == 1);
	CHECK(gtk_combo_box_set_active_id(GTK_COMBO_BOX(combo), NULL));
	CHECK(gtk_combo_box_get_active(GTK_COMBO_BOX(combo)) == -1);
	gtk_combo_box_text_remove(GTK_COMBO_BOX_TEXT(combo), 0);
	gtk_combo_box_text_remove_all(GTK_COMBO_BOX_TEXT(combo));
	CHECK(gtk_combo_box_get_active(GTK_COMBO_BOX(combo)) == -1);
	CHECK(gtk_combo_box_text_get_active_text(GTK_COMBO_BOX_TEXT(combo)) == NULL);
	destroy_widget(combo);

	GtkWidget *edit = gtk_combo_box_text_new_with_entry();
	CHECK(GTK_IS_COMBO_BOX_TEXT(edit));
	CHECK(gtk_combo_box_get_has_entry(GTK_COMBO_BOX(edit)));
	text = gtk_combo_box_text_get_active_text(GTK_COMBO_BOX_TEXT(edit));
	CHECK(g_strcmp0(text, "") == 0);
	g_free(text);
	gtk_combo_box_text_append(GTK_COMBO_BOX_TEXT(edit), "e1", "First");
	gtk_combo_box_text_append(GTK_COMBO_BOX_TEXT(edit), "e2", "Second");
	CHECK(gtk_combo_box_get_active(GTK_COMBO_BOX(edit)) == -1);
	gtk_combo_box_set_active(GTK_COMBO_BOX(edit), 1);
	CHECK(gtk_combo_box_get_active(GTK_COMBO_BOX(edit)) == 1);
	text = gtk_combo_box_text_get_active_text(GTK_COMBO_BOX_TEXT(edit));
	CHECK(g_strcmp0(text, "Second") == 0);
	g_free(text);
	CHECK(gtk_combo_box_set_active_id(GTK_COMBO_BOX(edit), "e1"));
	text = gtk_combo_box_text_get_active_text(GTK_COMBO_BOX_TEXT(edit));
	CHECK(g_strcmp0(text, "First") == 0);
	g_free(text);
	gtk_combo_box_set_active(GTK_COMBO_BOX(edit), -1);
	CHECK(gtk_combo_box_get_active(GTK_COMBO_BOX(edit)) == -1);
	text = gtk_combo_box_text_get_active_text(GTK_COMBO_BOX_TEXT(edit));
	CHECK(g_strcmp0(text, "First") == 0);
	g_free(text);
	gtk_combo_box_text_remove_all(GTK_COMBO_BOX_TEXT(edit));
	destroy_widget(edit);
}

/* ------------------------------------------------------------------ */
/* TextBuffer / Iter / Marks / TextView                                */
/* ------------------------------------------------------------------ */

static int buf_changed;
static int buf_modified;
static int buf_mark_deleted;
static void on_buf_changed(GtkTextBuffer *b, gpointer d)
{
	(void)b;
	(void)d;
	buf_changed++;
}
static void on_buf_modified(GtkTextBuffer *b, gpointer d)
{
	(void)b;
	(void)d;
	buf_modified++;
}
static void on_buf_mark_deleted(GtkTextBuffer *b, GtkTextMark *m, gpointer d)
{
	(void)b;
	(void)m;
	(void)d;
	buf_mark_deleted++;
}

static void test_text_buffer(void)
{
	GtkTextTagTable *table = gtk_text_tag_table_new();
	CHECK(table != NULL);
	GtkTextBuffer *buffer = gtk_text_buffer_new(table);
	CHECK(GTK_IS_TEXT_BUFFER(buffer));
	CHECK(gtk_text_buffer_get_tag_table(buffer) == table);
	CHECK(gtk_text_buffer_get_char_count(buffer) == 0);
	CHECK(gtk_text_buffer_get_line_count(buffer) == 1);
	CHECK(!gtk_text_buffer_get_modified(buffer));
	CHECK(!gtk_text_buffer_get_has_selection(buffer));
	g_signal_connect(buffer, "changed", G_CALLBACK(on_buf_changed), NULL);
	g_signal_connect(buffer, "modified-changed", G_CALLBACK(on_buf_modified), NULL);
	gtk_text_buffer_set_text(buffer, "hello\nworld", -1);
	CHECK(buf_changed == 1 && buf_modified == 1);
	CHECK(gtk_text_buffer_get_char_count(buffer) == 11);
	CHECK(gtk_text_buffer_get_line_count(buffer) == 2);
	CHECK(gtk_text_buffer_get_modified(buffer));
	GtkTextIter start, end;
	gtk_text_buffer_get_bounds(buffer, &start, &end);
	CHECK(gtk_text_iter_get_offset(&start) == 0);
	CHECK(gtk_text_iter_get_offset(&end) == 11);
	CHECK(gtk_text_iter_is_start(&start) && gtk_text_iter_is_end(&end));
	CHECK(gtk_text_iter_get_buffer(&start) == buffer);
	char *text = gtk_text_buffer_get_text(buffer, &start, &end, FALSE);
	CHECK(g_strcmp0(text, "hello\nworld") == 0);
	g_free(text);
	text = gtk_text_buffer_get_slice(buffer, &start, &end, TRUE);
	CHECK(g_strcmp0(text, "hello\nworld") == 0);
	g_free(text);
	GtkTextIter it;
	gtk_text_buffer_get_iter_at_offset(buffer, &it, 1);
	CHECK(gtk_text_iter_get_offset(&it) == 1);
	CHECK(gtk_text_iter_get_line(&it) == 0);
	CHECK(gtk_text_iter_get_line_offset(&it) == 1);
	CHECK(gtk_text_iter_get_line_index(&it) == 1);
	CHECK(gtk_text_iter_get_char(&it) == 'e');
	CHECK(gtk_text_iter_forward_char(&it));
	CHECK(gtk_text_iter_get_offset(&it) == 2);
	CHECK(gtk_text_iter_backward_chars(&it, 2));
	CHECK(gtk_text_iter_get_offset(&it) == 0);
	CHECK(gtk_text_buffer_get_iter_at_line(buffer, &it, 1));
	CHECK(gtk_text_iter_get_offset(&it) == 6);
	CHECK(gtk_text_iter_get_line(&it) == 1);
	CHECK(gtk_text_buffer_get_iter_at_line_offset(buffer, &it, 1, 3));
	CHECK(gtk_text_iter_get_offset(&it) == 9);
	CHECK(gtk_text_iter_get_char(&it) == 'l');
	CHECK(!gtk_text_buffer_get_iter_at_line_offset(buffer, &it, 1, 99));
	CHECK(gtk_text_iter_get_offset(&it) == 11);
	CHECK(!gtk_text_buffer_get_iter_at_line(buffer, &it, 9));
	CHECK(gtk_text_iter_get_offset(&it) == 11);
	GtkTextIter copy_i;
	gtk_text_iter_assign(&copy_i, &start);
	CHECK(gtk_text_iter_equal(&copy_i, &start));
	CHECK(gtk_text_iter_compare(&start, &end) < 0);
	GtkTextIter ordered = end;
	gtk_text_iter_order(&ordered, &copy_i);
	CHECK(gtk_text_iter_get_offset(&ordered) == 0);
	GtkTextIter *heap = gtk_text_iter_copy(&start);
	CHECK(heap != NULL && gtk_text_iter_get_offset(heap) == 0);
	gtk_text_iter_free(heap);

	gtk_text_buffer_set_text(buffer, "a\n\nb", -1);
	CHECK(gtk_text_buffer_get_line_count(buffer) == 3);
	CHECK(gtk_text_buffer_get_char_count(buffer) == 4);
	CHECK(gtk_text_buffer_get_iter_at_line(buffer, &it, 1));
	CHECK(gtk_text_iter_get_offset(&it) == 2);
	CHECK(gtk_text_iter_starts_line(&it) && gtk_text_iter_ends_line(&it));
	gtk_text_buffer_get_iter_at_line(buffer, &it, 2);
	CHECK(gtk_text_iter_get_offset(&it) == 3);
	CHECK(gtk_text_iter_get_char(&it) == 'b');

	gtk_text_buffer_set_text(buffer, "hello", -1);
	gtk_text_buffer_set_modified(buffer, FALSE);
	CHECK(!gtk_text_buffer_get_modified(buffer));
	int m = buf_modified;
	gtk_text_buffer_set_modified(buffer, TRUE);
	CHECK(gtk_text_buffer_get_modified(buffer));
	CHECK(buf_modified == m + 1);
	buf_modified = 0;
	gtk_text_buffer_set_modified(buffer, FALSE);
	gtk_text_buffer_set_modified(buffer, FALSE);
	CHECK(buf_modified == 1);

	gtk_text_buffer_get_iter_at_offset(buffer, &it, 2);
	gtk_text_buffer_insert(buffer, &it, "XYZ", -1);
	CHECK(gtk_text_iter_get_offset(&it) == 5);
	CHECK(gtk_text_buffer_get_char_count(buffer) == 8);
	gtk_text_buffer_get_bounds(buffer, &start, &end);
	text = gtk_text_buffer_get_text(buffer, &start, &end, FALSE);
	CHECK(g_strcmp0(text, "heXYZllo") == 0);
	g_free(text);
	GtkTextIter ds, de;
	gtk_text_buffer_get_iter_at_offset(buffer, &ds, 2);
	gtk_text_buffer_get_iter_at_offset(buffer, &de, 5);
	gtk_text_buffer_delete(buffer, &ds, &de);
	CHECK(gtk_text_buffer_get_char_count(buffer) == 5);
	gtk_text_buffer_get_end_iter(buffer, &it);
	CHECK(!gtk_text_buffer_insert_interactive(buffer, &it, "!", 1, FALSE));
	CHECK(gtk_text_buffer_insert_interactive(buffer, &it, "!", 1, TRUE));
	CHECK(gtk_text_buffer_get_char_count(buffer) == 6);
	gtk_text_buffer_get_iter_at_offset(buffer, &ds, 0);
	gtk_text_buffer_get_iter_at_offset(buffer, &de, 1);
	CHECK(!gtk_text_buffer_delete_interactive(buffer, &ds, &de, FALSE));
	CHECK(gtk_text_buffer_delete_interactive(buffer, &ds, &de, TRUE));

	gtk_text_buffer_set_text(buffer, "abcdef", -1);
	gtk_text_buffer_get_bounds(buffer, &start, &end);
	gtk_text_buffer_select_range(buffer, &start, &end);
	CHECK(gtk_text_buffer_get_has_selection(buffer));
	GtkTextIter s2, e2;
	CHECK(gtk_text_buffer_get_selection_bounds(buffer, &s2, &e2));
	CHECK(gtk_text_iter_get_offset(&s2) == 0);
	CHECK(gtk_text_iter_get_offset(&e2) == 6);
	gtk_text_buffer_get_bounds(buffer, &start, &end);
	gtk_text_buffer_place_cursor(buffer, &start);
	CHECK(!gtk_text_buffer_get_has_selection(buffer));
	gtk_text_buffer_insert_at_cursor(buffer, "Z", 1);
	CHECK(gtk_text_buffer_get_char_count(buffer) == 7);
	CHECK(!gtk_text_buffer_get_has_selection(buffer));
	gtk_text_buffer_get_bounds(buffer, &start, &end);
	text = gtk_text_buffer_get_text(buffer, &start, &end, FALSE);
	CHECK(g_strcmp0(text, "Zabcdef") == 0);
	g_free(text);
	gtk_text_buffer_get_bounds(buffer, &start, &end);
	gtk_text_buffer_select_range(buffer, &start, &end);
	CHECK(gtk_text_buffer_delete_selection(buffer, FALSE, TRUE));
	CHECK(gtk_text_buffer_get_char_count(buffer) == 0);

	gtk_text_buffer_set_text(buffer, "012345", -1);
	CHECK(gtk_text_buffer_get_insert(buffer) != NULL);
	CHECK(gtk_text_buffer_get_selection_bound(buffer) != NULL);
	GtkTextIter where;
	gtk_text_buffer_get_iter_at_offset(buffer, &where, 3);
	GtkTextMark *mark = gtk_text_buffer_create_mark(buffer, "probe", &where, FALSE);
	CHECK(mark != NULL);
	CHECK(gtk_text_buffer_get_mark(buffer, "probe") == mark);
	CHECK(g_strcmp0(gtk_text_mark_get_name(mark), "probe") == 0);
	CHECK(gtk_text_mark_get_buffer(mark) == buffer);
	CHECK(!gtk_text_mark_get_deleted(mark));
	CHECK(!gtk_text_mark_get_left_gravity(mark));
	gtk_text_buffer_get_iter_at_mark(buffer, &it, mark);
	CHECK(gtk_text_iter_get_offset(&it) == 3);
	gtk_text_buffer_get_iter_at_offset(buffer, &it, 1);
	gtk_text_buffer_insert(buffer, &it, "A", 1);
	gtk_text_buffer_get_iter_at_mark(buffer, &it, mark);
	CHECK(gtk_text_iter_get_offset(&it) == 4);
	gtk_text_buffer_get_iter_at_offset(buffer, &where, 5);
	gtk_text_buffer_move_mark_by_name(buffer, "probe", &where);
	gtk_text_buffer_get_iter_at_mark(buffer, &it, mark);
	CHECK(gtk_text_iter_get_offset(&it) == 5);
	g_signal_connect(buffer, "mark-deleted", G_CALLBACK(on_buf_mark_deleted), NULL);
	buf_mark_deleted = 0;
	g_object_ref(mark);
	gtk_text_buffer_delete_mark_by_name(buffer, "probe");
	CHECK(buf_mark_deleted == 1);
	CHECK(gtk_text_buffer_get_mark(buffer, "probe") == NULL);
	CHECK(gtk_text_mark_get_deleted(mark));
	g_object_unref(mark);
	g_object_unref(buffer);
	g_object_unref(table);
}

static void test_text_view(void)
{
	GtkTextBuffer *buffer = gtk_text_buffer_new(NULL);
	gtk_text_buffer_set_text(buffer, "line one\nline two\nline three", -1);
	GtkWidget *view = gtk_text_view_new_with_buffer(buffer);
	CHECK(GTK_IS_TEXT_VIEW(view));
	CHECK(gtk_text_view_get_buffer(GTK_TEXT_VIEW(view)) == buffer);
	CHECK(gtk_text_view_get_editable(GTK_TEXT_VIEW(view)));
	CHECK(gtk_text_view_get_cursor_visible(GTK_TEXT_VIEW(view)));
	CHECK(gtk_text_view_get_wrap_mode(GTK_TEXT_VIEW(view)) == GTK_WRAP_NONE);
	CHECK(gtk_text_view_get_accepts_tab(GTK_TEXT_VIEW(view)));
	CHECK(!gtk_text_view_get_overwrite(GTK_TEXT_VIEW(view)));
	CHECK(gtk_text_view_get_justification(GTK_TEXT_VIEW(view)) == GTK_JUSTIFY_LEFT);
	gtk_text_view_set_editable(GTK_TEXT_VIEW(view), FALSE);
	CHECK(!gtk_text_view_get_editable(GTK_TEXT_VIEW(view)));
	gtk_text_view_set_editable(GTK_TEXT_VIEW(view), TRUE);
	gtk_text_view_set_cursor_visible(GTK_TEXT_VIEW(view), FALSE);
	CHECK(!gtk_text_view_get_cursor_visible(GTK_TEXT_VIEW(view)));
	gtk_text_view_set_cursor_visible(GTK_TEXT_VIEW(view), TRUE);
	gtk_text_view_set_wrap_mode(GTK_TEXT_VIEW(view), GTK_WRAP_WORD_CHAR);
	CHECK(gtk_text_view_get_wrap_mode(GTK_TEXT_VIEW(view)) == GTK_WRAP_WORD_CHAR);
	gtk_text_view_set_overwrite(GTK_TEXT_VIEW(view), TRUE);
	CHECK(gtk_text_view_get_overwrite(GTK_TEXT_VIEW(view)));
	gtk_text_view_set_overwrite(GTK_TEXT_VIEW(view), FALSE);
	gtk_text_view_set_accepts_tab(GTK_TEXT_VIEW(view), FALSE);
	CHECK(!gtk_text_view_get_accepts_tab(GTK_TEXT_VIEW(view)));
	gtk_text_view_set_accepts_tab(GTK_TEXT_VIEW(view), TRUE);
	gtk_text_view_set_justification(GTK_TEXT_VIEW(view), GTK_JUSTIFY_CENTER);
	CHECK(gtk_text_view_get_justification(GTK_TEXT_VIEW(view)) == GTK_JUSTIFY_CENTER);
	gtk_text_view_set_left_margin(GTK_TEXT_VIEW(view), 4);
	gtk_text_view_set_right_margin(GTK_TEXT_VIEW(view), 5);
	gtk_text_view_set_top_margin(GTK_TEXT_VIEW(view), 3);
	gtk_text_view_set_bottom_margin(GTK_TEXT_VIEW(view), 2);
	CHECK(gtk_text_view_get_left_margin(GTK_TEXT_VIEW(view)) == 4);
	CHECK(gtk_text_view_get_right_margin(GTK_TEXT_VIEW(view)) == 5);
	CHECK(gtk_text_view_get_top_margin(GTK_TEXT_VIEW(view)) == 3);
	CHECK(gtk_text_view_get_bottom_margin(GTK_TEXT_VIEW(view)) == 2);
	gtk_text_view_set_pixels_above_lines(GTK_TEXT_VIEW(view), 1);
	gtk_text_view_set_pixels_below_lines(GTK_TEXT_VIEW(view), 2);
	gtk_text_view_set_pixels_inside_wrap(GTK_TEXT_VIEW(view), 3);
	CHECK(gtk_text_view_get_pixels_above_lines(GTK_TEXT_VIEW(view)) == 1);
	CHECK(gtk_text_view_get_pixels_below_lines(GTK_TEXT_VIEW(view)) == 2);
	CHECK(gtk_text_view_get_pixels_inside_wrap(GTK_TEXT_VIEW(view)) == 3);
	gtk_text_view_set_monospace(GTK_TEXT_VIEW(view), TRUE);
	CHECK(gtk_text_view_get_monospace(GTK_TEXT_VIEW(view)));
	CHECK(gtk_widget_has_css_class(view, "monospace"));
	gtk_text_view_set_input_purpose(GTK_TEXT_VIEW(view), GTK_INPUT_PURPOSE_NAME);
	gtk_text_view_set_input_hints(GTK_TEXT_VIEW(view), GTK_INPUT_HINT_NO_EMOJI);
	CHECK(gtk_text_view_get_input_purpose(GTK_TEXT_VIEW(view)) == GTK_INPUT_PURPOSE_NAME);
	CHECK(gtk_text_view_get_input_hints(GTK_TEXT_VIEW(view)) == GTK_INPUT_HINT_NO_EMOJI);
	gtk_text_view_set_wrap_mode(GTK_TEXT_VIEW(view), GTK_WRAP_NONE);

	GtkWidget *window = gtk_window_new();
	gtk_window_set_default_size(GTK_WINDOW(window), 320, 160);
	gtk_window_set_child(GTK_WINDOW(window), view);
	gtk_window_present(GTK_WINDOW(window));
	run_main_loop_ms(80);
	CHECK(gtk_widget_get_width(view) > 0 && gtk_widget_get_height(view) > 0);
	int min_w = 0, nat_w = 0, min_h = 0, nat_h = 0;
	gtk_widget_measure(view, GTK_ORIENTATION_HORIZONTAL, -1, &min_w, &nat_w, NULL, NULL);
	gtk_widget_measure(view, GTK_ORIENTATION_VERTICAL, -1, &min_h, &nat_h, NULL, NULL);
	CHECK(min_w >= 0 && nat_w >= min_w && min_h >= 0 && nat_h >= min_h);
	GdkRectangle rect = { 0 };
	gtk_text_view_get_visible_rect(GTK_TEXT_VIEW(view), &rect);
	CHECK(rect.width > 0 && rect.height > 0);
	GtkTextIter start;
	gtk_text_buffer_get_start_iter(buffer, &start);
	double xoff = 0, yoff = 0;
	gtk_text_view_get_visible_offset(GTK_TEXT_VIEW(view), &xoff, &yoff);
	GdkRectangle loc = { 0 };
	gtk_text_view_get_iter_location(GTK_TEXT_VIEW(view), &start, &loc);
	CHECK(loc.height > 0);
	int ly = 0, lh = 0;
	gtk_text_view_get_line_yrange(GTK_TEXT_VIEW(view), &start, &ly, &lh);
	CHECK(lh > 0);
	GtkTextIter hit;
	CHECK(gtk_text_view_get_iter_at_location(GTK_TEXT_VIEW(view), &hit, loc.x + 2,
						 loc.y + 2));
	int wx = 0, wy = 0;
	gtk_text_view_buffer_to_window_coords(GTK_TEXT_VIEW(view), GTK_TEXT_WINDOW_TEXT, 5, 6,
					      &wx, &wy);
	int bx = 0, by = 0;
	gtk_text_view_window_to_buffer_coords(GTK_TEXT_VIEW(view), GTK_TEXT_WINDOW_TEXT, wx, wy,
					      &bx, &by);
	CHECK(bx == 5 && by == 6);
	GdkRectangle strong = { 0 }, weak = { 0 };
	gtk_text_view_get_cursor_locations(GTK_TEXT_VIEW(view), NULL, &strong, &weak);
	gtk_text_view_reset_cursor_blink(GTK_TEXT_VIEW(view));
	gtk_text_buffer_get_end_iter(buffer, &hit);
	gtk_text_buffer_place_cursor(buffer, &hit);
	gtk_text_view_scroll_mark_onscreen(GTK_TEXT_VIEW(view),
					   gtk_text_buffer_get_insert(buffer));
	gtk_text_view_place_cursor_onscreen(GTK_TEXT_VIEW(view));
	gtk_text_view_scroll_to_mark(GTK_TEXT_VIEW(view), gtk_text_buffer_get_insert(buffer),
				     0.0, FALSE, 0.0, 0.0);
	gtk_text_view_move_mark_onscreen(GTK_TEXT_VIEW(view),
					 gtk_text_buffer_get_insert(buffer));
	gtk_text_view_scroll_to_iter(GTK_TEXT_VIEW(view), &start, 0.0, FALSE, 0.0, 0.0);
	/* Programmatic editing through the buffer. */
	gtk_text_buffer_set_text(buffer, "abc", -1);
	gtk_text_buffer_get_end_iter(buffer, &hit);
	gtk_text_buffer_insert(buffer, &hit, "def", -1);
	CHECK(gtk_text_buffer_get_char_count(buffer) == 6);
	gtk_text_buffer_get_bounds(buffer, &start, &hit);
	char *text = gtk_text_buffer_get_text(buffer, &start, &hit, FALSE);
	CHECK(g_strcmp0(text, "abcdef") == 0);
	g_free(text);
	gtk_window_destroy(GTK_WINDOW(window));

	/* Default buffer and buffer replacement. */
	GtkWidget *view2 = gtk_text_view_new();
	CHECK(gtk_text_view_get_buffer(GTK_TEXT_VIEW(view2)) != NULL);
	GtkTextBuffer *b2 = gtk_text_buffer_new(NULL);
	gtk_text_view_set_buffer(GTK_TEXT_VIEW(view2), b2);
	CHECK(gtk_text_view_get_buffer(GTK_TEXT_VIEW(view2)) == b2);
	gtk_text_view_set_buffer(GTK_TEXT_VIEW(view2), NULL);
	CHECK(gtk_text_view_get_buffer(GTK_TEXT_VIEW(view2)) != NULL);
	destroy_widget(view2);
	g_object_unref(b2);
	g_object_unref(buffer);
}

/* ------------------------------------------------------------------ */
/* Picture                                                             */
/* ------------------------------------------------------------------ */

static const guint8 compat_png[] = {
	0x89, 0x50, 0x4e, 0x47, 0x0d, 0x0a, 0x1a, 0x0a, 0x00, 0x00, 0x00, 0x0d, 0x49, 0x48,
	0x44, 0x52, 0x00, 0x00, 0x00, 0x02, 0x00, 0x00, 0x00, 0x02, 0x08, 0x06, 0x00, 0x00,
	0x00, 0x72, 0xb6, 0x0d, 0x24, 0x00, 0x00, 0x00, 0x07, 0x49, 0x44, 0x41, 0x54, 0x78,
	0x9c, 0x63, 0xe0, 0x12, 0x91, 0xd3, 0x9c, 0xba, 0x90, 0xde, 0x00, 0x00, 0x00, 0x07,
	0x49, 0x44, 0x41, 0x54, 0x38, 0x91, 0x62, 0xf4, 0x9f, 0xf9, 0xcf, 0xd6, 0xfc, 0x2a,
	0x32, 0x00, 0x00, 0x00, 0x07, 0x49, 0x44, 0x41, 0x54, 0x8f, 0x2f, 0x6f, 0x66, 0x9f,
	0x79, 0xc6, 0xbe, 0x68, 0xe4, 0x68, 0x00, 0x00, 0x00, 0x06, 0x49, 0x44, 0x41, 0x54,
	0x08, 0x00, 0x40, 0x96, 0x08, 0xe7, 0x48, 0x98, 0xfa, 0x01, 0x00, 0x00, 0x00, 0x00,
	0x49, 0x45, 0x4e, 0x44, 0xae, 0x42, 0x60, 0x82
};

static void test_picture(void)
{
	GBytes *bytes = g_bytes_new_static(compat_png, sizeof(compat_png));
	GError *error = NULL;
	GdkTexture *texture = gdk_texture_new_from_bytes(bytes, &error);
	g_bytes_unref(bytes);
	CHECK(texture != NULL);
	if (!texture) {
		if (error)
			g_error_free(error);
		return;
	}
	GtkWidget *pic = gtk_picture_new_for_paintable(GDK_PAINTABLE(texture));
	CHECK(GTK_IS_PICTURE(pic));
	CHECK(gtk_picture_get_paintable(GTK_PICTURE(pic)) == GDK_PAINTABLE(texture));
	CHECK(gtk_picture_get_file(GTK_PICTURE(pic)) == NULL);
	CHECK(gtk_picture_get_content_fit(GTK_PICTURE(pic)) == GTK_CONTENT_FIT_CONTAIN);
	CHECK(gtk_picture_get_keep_aspect_ratio(GTK_PICTURE(pic)));
	CHECK(gtk_picture_get_can_shrink(GTK_PICTURE(pic)));
	CHECK(gtk_picture_get_isolate_contents(GTK_PICTURE(pic)));
	CHECK(gtk_picture_get_alternative_text(GTK_PICTURE(pic)) == NULL);
	int min_w = 0, nat_w = 0;
	gtk_widget_measure(pic, GTK_ORIENTATION_HORIZONTAL, -1, &min_w, &nat_w, NULL, NULL);
	CHECK(nat_w >= 2 && min_w >= 0);
	gtk_picture_set_can_shrink(GTK_PICTURE(pic), FALSE);
	CHECK(!gtk_picture_get_can_shrink(GTK_PICTURE(pic)));
	gtk_picture_set_can_shrink(GTK_PICTURE(pic), TRUE);
	CHECK(gtk_picture_get_can_shrink(GTK_PICTURE(pic)));
	gtk_picture_set_keep_aspect_ratio(GTK_PICTURE(pic), FALSE);
	CHECK(!gtk_picture_get_keep_aspect_ratio(GTK_PICTURE(pic)));
	CHECK(gtk_picture_get_content_fit(GTK_PICTURE(pic)) == GTK_CONTENT_FIT_FILL);
	gtk_picture_set_content_fit(GTK_PICTURE(pic), GTK_CONTENT_FIT_COVER);
	CHECK(gtk_picture_get_content_fit(GTK_PICTURE(pic)) == GTK_CONTENT_FIT_COVER);
	CHECK(gtk_picture_get_keep_aspect_ratio(GTK_PICTURE(pic)));
	gtk_picture_set_content_fit(GTK_PICTURE(pic), GTK_CONTENT_FIT_SCALE_DOWN);
	CHECK(gtk_picture_get_content_fit(GTK_PICTURE(pic)) == GTK_CONTENT_FIT_SCALE_DOWN);
	gtk_picture_set_content_fit(GTK_PICTURE(pic), GTK_CONTENT_FIT_CONTAIN);
	gtk_picture_set_isolate_contents(GTK_PICTURE(pic), FALSE);
	CHECK(!gtk_picture_get_isolate_contents(GTK_PICTURE(pic)));
	gtk_picture_set_isolate_contents(GTK_PICTURE(pic), TRUE);
	CHECK(gtk_picture_get_isolate_contents(GTK_PICTURE(pic)));
	gtk_picture_set_alternative_text(GTK_PICTURE(pic), "alternative");
	CHECK(g_strcmp0(gtk_picture_get_alternative_text(GTK_PICTURE(pic)), "alternative") == 0);
	gtk_picture_set_alternative_text(GTK_PICTURE(pic), NULL);
	CHECK(gtk_picture_get_alternative_text(GTK_PICTURE(pic)) == NULL);

	char path[] = "/tmp/dtk-compat-picture-XXXXXX";
	int fd = g_mkstemp(path);
	CHECK(fd >= 0);
	if (fd >= 0) {
		CHECK(write(fd, compat_png, sizeof(compat_png)) == (ssize_t)sizeof(compat_png));
		close(fd);
		gtk_picture_set_filename(GTK_PICTURE(pic), path);
		CHECK(gtk_picture_get_paintable(GTK_PICTURE(pic)) != NULL);
		CHECK(GDK_IS_TEXTURE(gtk_picture_get_paintable(GTK_PICTURE(pic))));
		GFile *file = gtk_picture_get_file(GTK_PICTURE(pic));
		CHECK(file != NULL);
		char *fpath = g_file_get_path(file);
		CHECK(g_strcmp0(fpath, path) == 0);
		g_free(fpath);
		gtk_picture_set_file(GTK_PICTURE(pic), NULL);
		CHECK(gtk_picture_get_file(GTK_PICTURE(pic)) == NULL);
		gtk_picture_set_paintable(GTK_PICTURE(pic), GDK_PAINTABLE(texture));
		CHECK(gtk_picture_get_paintable(GTK_PICTURE(pic)) == GDK_PAINTABLE(texture));
		gtk_picture_set_filename(GTK_PICTURE(pic), path);
		gtk_picture_set_paintable(GTK_PICTURE(pic), GDK_PAINTABLE(texture));
		CHECK(gtk_picture_get_paintable(GTK_PICTURE(pic)) == GDK_PAINTABLE(texture));
		unlink(path);
	}
	GtkWidget *window = gtk_window_new();
	gtk_window_set_default_size(GTK_WINDOW(window), 100, 100);
	gtk_window_set_child(GTK_WINDOW(window), pic);
	gtk_window_present(GTK_WINDOW(window));
	run_main_loop_ms(80);
	CHECK(gtk_widget_get_width(pic) > 0 && gtk_widget_get_height(pic) > 0);
	gtk_window_destroy(GTK_WINDOW(window));
	g_object_unref(texture);

	GtkWidget *empty_pic = gtk_picture_new();
	CHECK(gtk_picture_get_paintable(GTK_PICTURE(empty_pic)) == NULL);
	destroy_widget(empty_pic);
}

/* ------------------------------------------------------------------ */
/* Inscription                                                         */
/* ------------------------------------------------------------------ */

static void test_inscription(void)
{
	GtkWidget *ins = gtk_inscription_new("Hello");
	CHECK(GTK_IS_INSCRIPTION(ins));
	CHECK(g_strcmp0(gtk_inscription_get_text(GTK_INSCRIPTION(ins)), "Hello") == 0);
	CHECK(gtk_inscription_get_min_chars(GTK_INSCRIPTION(ins)) == 3);
	CHECK(gtk_inscription_get_nat_chars(GTK_INSCRIPTION(ins)) == 0);
	CHECK(gtk_inscription_get_min_lines(GTK_INSCRIPTION(ins)) == 1);
	CHECK(gtk_inscription_get_nat_lines(GTK_INSCRIPTION(ins)) == 0);
	CHECK(gtk_inscription_get_xalign(GTK_INSCRIPTION(ins)) == 0.0f);
	CHECK(gtk_inscription_get_yalign(GTK_INSCRIPTION(ins)) == 0.5f);
	CHECK(gtk_inscription_get_text_overflow(GTK_INSCRIPTION(ins)) ==
	      GTK_INSCRIPTION_OVERFLOW_CLIP);
	CHECK(gtk_inscription_get_wrap_mode(GTK_INSCRIPTION(ins)) == PANGO_WRAP_WORD_CHAR);
	gtk_inscription_set_markup(GTK_INSCRIPTION(ins), "<b>Hi &amp; bye</b>");
	CHECK(g_strcmp0(gtk_inscription_get_text(GTK_INSCRIPTION(ins)), "Hi & bye") == 0);
#if defined(DTK_WIDGETS_COMPAT_DTK)
	CHECK(g_strcmp0(gtk_inscription_get_markup(GTK_INSCRIPTION(ins)),
			"<b>Hi &amp; bye</b>") == 0);
#endif
	gtk_inscription_set_text(GTK_INSCRIPTION(ins), "Plain");
	CHECK(g_strcmp0(gtk_inscription_get_text(GTK_INSCRIPTION(ins)), "Plain") == 0);
	gtk_inscription_set_text_overflow(GTK_INSCRIPTION(ins),
					  GTK_INSCRIPTION_OVERFLOW_ELLIPSIZE_END);
	CHECK(gtk_inscription_get_text_overflow(GTK_INSCRIPTION(ins)) ==
	      GTK_INSCRIPTION_OVERFLOW_ELLIPSIZE_END);
	gtk_inscription_set_wrap_mode(GTK_INSCRIPTION(ins), PANGO_WRAP_CHAR);
	CHECK(gtk_inscription_get_wrap_mode(GTK_INSCRIPTION(ins)) == PANGO_WRAP_CHAR);
	gtk_inscription_set_min_chars(GTK_INSCRIPTION(ins), 2);
	gtk_inscription_set_nat_chars(GTK_INSCRIPTION(ins), 6);
	gtk_inscription_set_min_lines(GTK_INSCRIPTION(ins), 2);
	gtk_inscription_set_nat_lines(GTK_INSCRIPTION(ins), 3);
	gtk_inscription_set_xalign(GTK_INSCRIPTION(ins), 0.5f);
	gtk_inscription_set_yalign(GTK_INSCRIPTION(ins), 1.0f);
	CHECK(gtk_inscription_get_min_chars(GTK_INSCRIPTION(ins)) == 2);
	CHECK(gtk_inscription_get_nat_chars(GTK_INSCRIPTION(ins)) == 6);
	CHECK(gtk_inscription_get_min_lines(GTK_INSCRIPTION(ins)) == 2);
	CHECK(gtk_inscription_get_nat_lines(GTK_INSCRIPTION(ins)) == 3);
	CHECK(gtk_inscription_get_xalign(GTK_INSCRIPTION(ins)) == 0.5f);
	CHECK(gtk_inscription_get_yalign(GTK_INSCRIPTION(ins)) == 1.0f);
	gtk_inscription_set_text(GTK_INSCRIPTION(ins), "A long inscription test string");
	int min_w = 0, nat_w = 0, min_h = 0, nat_h = 0;
	gtk_widget_measure(ins, GTK_ORIENTATION_HORIZONTAL, -1, &min_w, &nat_w, NULL, NULL);
	gtk_widget_measure(ins, GTK_ORIENTATION_VERTICAL, -1, &min_h, &nat_h, NULL, NULL);
	CHECK(min_w > 0 && nat_w >= min_w && min_h > 0 && nat_h >= min_h);
	destroy_widget(ins);
}

/* ------------------------------------------------------------------ */
/* LevelBar                                                            */
/* ------------------------------------------------------------------ */

static void test_level_bar(void)
{
	GtkWidget *bar = gtk_level_bar_new();
	CHECK(GTK_IS_LEVEL_BAR(bar));
	CHECK(gtk_level_bar_get_mode(GTK_LEVEL_BAR(bar)) == GTK_LEVEL_BAR_MODE_CONTINUOUS);
	CHECK(gtk_level_bar_get_value(GTK_LEVEL_BAR(bar)) == 0.0);
	CHECK(gtk_level_bar_get_min_value(GTK_LEVEL_BAR(bar)) == 0.0);
	CHECK(gtk_level_bar_get_max_value(GTK_LEVEL_BAR(bar)) == 1.0);
	CHECK(!gtk_level_bar_get_inverted(GTK_LEVEL_BAR(bar)));
	double val = -1;
	CHECK(gtk_level_bar_get_offset_value(GTK_LEVEL_BAR(bar), GTK_LEVEL_BAR_OFFSET_LOW, &val));
	CHECK(gtk_level_bar_get_offset_value(GTK_LEVEL_BAR(bar), GTK_LEVEL_BAR_OFFSET_HIGH, &val));
	CHECK(gtk_level_bar_get_offset_value(GTK_LEVEL_BAR(bar), GTK_LEVEL_BAR_OFFSET_FULL, &val));
	CHECK(val == 1.0);
	gtk_level_bar_add_offset_value(GTK_LEVEL_BAR(bar), "custom", 0.6);
	CHECK(gtk_level_bar_get_offset_value(GTK_LEVEL_BAR(bar), "custom", &val));
	CHECK(val == 0.6);
	gtk_level_bar_remove_offset_value(GTK_LEVEL_BAR(bar), "custom");
	CHECK(!gtk_level_bar_get_offset_value(GTK_LEVEL_BAR(bar), "custom", NULL));
	gtk_level_bar_remove_offset_value(GTK_LEVEL_BAR(bar), NULL);
	CHECK(gtk_level_bar_get_offset_value(GTK_LEVEL_BAR(bar), GTK_LEVEL_BAR_OFFSET_LOW,
					     NULL));
	gtk_level_bar_remove_offset_value(GTK_LEVEL_BAR(bar), GTK_LEVEL_BAR_OFFSET_LOW);
	CHECK(!gtk_level_bar_get_offset_value(GTK_LEVEL_BAR(bar), GTK_LEVEL_BAR_OFFSET_LOW,
					      NULL));
	gtk_level_bar_set_value(GTK_LEVEL_BAR(bar), 0.5);
	CHECK(gtk_level_bar_get_value(GTK_LEVEL_BAR(bar)) == 0.5);
	gtk_level_bar_set_value(GTK_LEVEL_BAR(bar), 2.0);
	CHECK(gtk_level_bar_get_value(GTK_LEVEL_BAR(bar)) == 2.0);
	gtk_level_bar_set_value(GTK_LEVEL_BAR(bar), -1.0);
	CHECK(gtk_level_bar_get_value(GTK_LEVEL_BAR(bar)) == -1.0);
	gtk_level_bar_set_value(GTK_LEVEL_BAR(bar), 0.5);
	gtk_level_bar_set_mode(GTK_LEVEL_BAR(bar), GTK_LEVEL_BAR_MODE_DISCRETE);
	CHECK(gtk_level_bar_get_mode(GTK_LEVEL_BAR(bar)) == GTK_LEVEL_BAR_MODE_DISCRETE);
	gtk_level_bar_set_mode(GTK_LEVEL_BAR(bar), GTK_LEVEL_BAR_MODE_CONTINUOUS);
	gtk_level_bar_set_inverted(GTK_LEVEL_BAR(bar), TRUE);
	CHECK(gtk_level_bar_get_inverted(GTK_LEVEL_BAR(bar)));
	gtk_level_bar_set_inverted(GTK_LEVEL_BAR(bar), FALSE);
	gtk_level_bar_set_min_value(GTK_LEVEL_BAR(bar), 0.5);
	CHECK(gtk_level_bar_get_min_value(GTK_LEVEL_BAR(bar)) == 0.5);
	gtk_level_bar_set_value(GTK_LEVEL_BAR(bar), 0.1);
	gtk_level_bar_set_min_value(GTK_LEVEL_BAR(bar), 0.75);
	CHECK(gtk_level_bar_get_value(GTK_LEVEL_BAR(bar)) == 0.75);
	gtk_level_bar_set_max_value(GTK_LEVEL_BAR(bar), 2.0);
	CHECK(gtk_level_bar_get_max_value(GTK_LEVEL_BAR(bar)) == 2.0);
	gtk_level_bar_set_value(GTK_LEVEL_BAR(bar), 3.0);
	gtk_level_bar_set_max_value(GTK_LEVEL_BAR(bar), 1.5);
	CHECK(gtk_level_bar_get_value(GTK_LEVEL_BAR(bar)) == 1.5);
	destroy_widget(bar);
	GtkWidget *bar2 = gtk_level_bar_new_for_interval(10.0, 20.0);
	CHECK(gtk_level_bar_get_min_value(GTK_LEVEL_BAR(bar2)) == 10.0);
	CHECK(gtk_level_bar_get_max_value(GTK_LEVEL_BAR(bar2)) == 20.0);
	CHECK(gtk_level_bar_get_value(GTK_LEVEL_BAR(bar2)) == 10.0);
	destroy_widget(bar2);
}

/* ------------------------------------------------------------------ */
/* ActionBar / WindowHandle / WindowControls / HeaderBar               */
/* ------------------------------------------------------------------ */

static void test_action_bar(void)
{
	GtkWidget *bar = gtk_action_bar_new();
	CHECK(GTK_IS_ACTION_BAR(bar));
	CHECK(gtk_action_bar_get_revealed(GTK_ACTION_BAR(bar)));
	CHECK(gtk_action_bar_get_center_widget(GTK_ACTION_BAR(bar)) == NULL);
	GtkWidget *start = gtk_button_new_with_label("Start");
	GtkWidget *end = gtk_button_new_with_label("End");
	GtkWidget *center = gtk_label_new("Center");
	gtk_action_bar_pack_start(GTK_ACTION_BAR(bar), start);
	gtk_action_bar_pack_end(GTK_ACTION_BAR(bar), end);
	gtk_action_bar_set_center_widget(GTK_ACTION_BAR(bar), center);
	CHECK(gtk_action_bar_get_center_widget(GTK_ACTION_BAR(bar)) == center);
	gtk_action_bar_remove(GTK_ACTION_BAR(bar), center);
	CHECK(gtk_action_bar_get_center_widget(GTK_ACTION_BAR(bar)) == NULL);
	center = gtk_label_new("Center");
	gtk_action_bar_set_center_widget(GTK_ACTION_BAR(bar), center);
	gtk_action_bar_set_revealed(GTK_ACTION_BAR(bar), TRUE);
	GtkWidget *window = gtk_window_new();
	gtk_window_set_default_size(GTK_WINDOW(window), 320, 80);
	gtk_window_set_child(GTK_WINDOW(window), bar);
	gtk_window_present(GTK_WINDOW(window));
	run_main_loop_ms(80);
	float sx, sy, sw, sh, cx, cy, cw, ch, ex, ey, ew, eh;
	bounds_in(start, window, &sx, &sy, &sw, &sh);
	bounds_in(center, window, &cx, &cy, &cw, &ch);
	bounds_in(end, window, &ex, &ey, &ew, &eh);
	CHECK(sw > 0 && cw > 0 && ew > 0);
	CHECK(sx < cx && cx < ex);
	gtk_action_bar_set_revealed(GTK_ACTION_BAR(bar), FALSE);
	CHECK(!gtk_action_bar_get_revealed(GTK_ACTION_BAR(bar)));
	gtk_action_bar_set_revealed(GTK_ACTION_BAR(bar), TRUE);
	gtk_window_destroy(GTK_WINDOW(window));
}

static void test_window_handle(void)
{
	GtkWidget *handle = gtk_window_handle_new();
	CHECK(GTK_IS_WINDOW_HANDLE(handle));
	CHECK(gtk_window_handle_get_child(GTK_WINDOW_HANDLE(handle)) == NULL);
	GtkWidget *label = gtk_label_new("Handle");
	gtk_window_handle_set_child(GTK_WINDOW_HANDLE(handle), label);
	CHECK(gtk_window_handle_get_child(GTK_WINDOW_HANDLE(handle)) == label);
	int min_w = 0, nat_w = 0;
	gtk_widget_measure(handle, GTK_ORIENTATION_HORIZONTAL, -1, &min_w, &nat_w, NULL, NULL);
	CHECK(nat_w > 0 && min_w > 0);
	GtkWidget *window = gtk_window_new();
	gtk_window_set_default_size(GTK_WINDOW(window), 240, 48);
	gtk_window_set_child(GTK_WINDOW(window), handle);
	gtk_window_present(GTK_WINDOW(window));
	run_main_loop_ms(80);
	float lx, ly, lw, lh;
	bounds_in(label, window, &lx, &ly, &lw, &lh);
	CHECK(lw > 0 && lh > 0);
	gtk_window_destroy(GTK_WINDOW(window));
}

static void test_window_controls(void)
{
	GtkWidget *controls = gtk_window_controls_new(GTK_PACK_END);
	CHECK(GTK_IS_WINDOW_CONTROLS(controls));
	CHECK(gtk_window_controls_get_side(GTK_WINDOW_CONTROLS(controls)) == GTK_PACK_END);
	CHECK(gtk_window_controls_get_decoration_layout(GTK_WINDOW_CONTROLS(controls)) == NULL);
	CHECK(!gtk_window_controls_get_use_native_controls(GTK_WINDOW_CONTROLS(controls)));
	gtk_window_controls_set_use_native_controls(GTK_WINDOW_CONTROLS(controls), TRUE);
	CHECK(gtk_window_controls_get_use_native_controls(GTK_WINDOW_CONTROLS(controls)));
	gtk_window_controls_set_side(GTK_WINDOW_CONTROLS(controls), GTK_PACK_START);
	CHECK(gtk_window_controls_get_side(GTK_WINDOW_CONTROLS(controls)) == GTK_PACK_START);
	gtk_window_controls_set_side(GTK_WINDOW_CONTROLS(controls), GTK_PACK_END);
	gtk_window_controls_set_decoration_layout(GTK_WINDOW_CONTROLS(controls),
						  "minimize,maximize,close");
	CHECK(g_strcmp0(gtk_window_controls_get_decoration_layout(GTK_WINDOW_CONTROLS(controls)),
			"minimize,maximize,close") == 0);
	GtkWidget *window = gtk_window_new();
	gtk_window_set_default_size(GTK_WINDOW(window), 200, 40);
	gtk_window_set_child(GTK_WINDOW(window), controls);
	gtk_window_present(GTK_WINDOW(window));
	run_main_loop_ms(80);
	int min_w = 0, nat_w = 0, min_h = 0, nat_h = 0;
	gtk_widget_measure(controls, GTK_ORIENTATION_HORIZONTAL, -1, &min_w, &nat_w, NULL, NULL);
	gtk_widget_measure(controls, GTK_ORIENTATION_VERTICAL, -1, &min_h, &nat_h, NULL, NULL);
	CHECK(min_w > 0 && nat_h > 0);
	CHECK(!gtk_window_controls_get_empty(GTK_WINDOW_CONTROLS(controls)));
	gtk_window_controls_set_side(GTK_WINDOW_CONTROLS(controls), GTK_PACK_START);
	gtk_window_controls_set_decoration_layout(GTK_WINDOW_CONTROLS(controls),
						  ":minimize,maximize,close");
	CHECK(gtk_window_controls_get_empty(GTK_WINDOW_CONTROLS(controls)));
	gtk_window_destroy(GTK_WINDOW(window));
}

static void test_header_bar(void)
{
	GtkWidget *bar = gtk_header_bar_new();
	CHECK(GTK_IS_HEADER_BAR(bar));
	CHECK(gtk_header_bar_get_title_widget(GTK_HEADER_BAR(bar)) == NULL);
	CHECK(gtk_header_bar_get_show_title_buttons(GTK_HEADER_BAR(bar)));
	CHECK(gtk_header_bar_get_decoration_layout(GTK_HEADER_BAR(bar)) == NULL);
	CHECK(!gtk_header_bar_get_use_native_controls(GTK_HEADER_BAR(bar)));
	gtk_header_bar_set_show_title_buttons(GTK_HEADER_BAR(bar), FALSE);
	CHECK(!gtk_header_bar_get_show_title_buttons(GTK_HEADER_BAR(bar)));
	gtk_header_bar_set_decoration_layout(GTK_HEADER_BAR(bar), ":minimize,maximize,close");
	CHECK(g_strcmp0(gtk_header_bar_get_decoration_layout(GTK_HEADER_BAR(bar)),
			":minimize,maximize,close") == 0);
	gtk_header_bar_set_use_native_controls(GTK_HEADER_BAR(bar), TRUE);
	CHECK(gtk_header_bar_get_use_native_controls(GTK_HEADER_BAR(bar)));
	GtkWidget *title = gtk_label_new("Title");
	GtkWidget *start = gtk_button_new_with_label("Start");
	GtkWidget *end = gtk_button_new_with_label("End");
	gtk_header_bar_set_title_widget(GTK_HEADER_BAR(bar), title);
	CHECK(gtk_header_bar_get_title_widget(GTK_HEADER_BAR(bar)) == title);
	gtk_header_bar_pack_start(GTK_HEADER_BAR(bar), start);
	gtk_header_bar_pack_end(GTK_HEADER_BAR(bar), end);
	GtkWidget *extra = gtk_label_new("Extra");
	gtk_header_bar_pack_start(GTK_HEADER_BAR(bar), extra);
	gtk_header_bar_remove(GTK_HEADER_BAR(bar), extra);
	gtk_header_bar_remove(GTK_HEADER_BAR(bar), end);
	GtkWidget *window = gtk_window_new();
	gtk_window_set_default_size(GTK_WINDOW(window), 320, 80);
	gtk_window_set_child(GTK_WINDOW(window), bar);
	gtk_window_present(GTK_WINDOW(window));
	run_main_loop_ms(80);
	float tx, ty, tw, th, sx, sy, sw, sh;
	bounds_in(title, window, &tx, &ty, &tw, &th);
	bounds_in(start, window, &sx, &sy, &sw, &sh);
	CHECK(tw > 0 && sw > 0);
	CHECK(sx < tx);
	gtk_window_destroy(GTK_WINDOW(window));
}

int main(void)
{
	if (!gtk_init_check())
		return 77;
	test_spin_button();
	test_search_entry();
	test_string_list();
	test_drop_down();
	test_combo_box_text();
	test_text_buffer();
	test_text_view();
	test_picture();
	test_inscription();
	test_level_bar();
	test_action_bar();
	test_window_handle();
	test_window_controls();
	test_header_bar();
	if (failures) {
		fprintf(stderr, "compat-input-widgets: %d failure(s)\n", failures);
		return 1;
	}
	printf("compat-input-widgets: all checks passed\n");
	return 0;
}
