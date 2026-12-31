/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * Shared runtime/API source-compatibility probe for the Adwaita part 2
 * additions (preference rows/pages, dialogs, toasts, animation).
 *
 * Compiled and run against DTK libadwaita-1 + libgtk-4 (headless), and
 * against real upstream libadwaita 1.10 + GTK 4.24 (needs a display, skips
 * with 77 otherwise).  Only public libadwaita/GTK API is used; DTK-specific
 * extensions are guarded by DTK_ADW_COMPAT_DTK.
 */
#include <adwaita.h>
#include <gtk/gtk.h>

#include <math.h>
#include <stdio.h>
#include <string.h>

static int failures;
#define CHECK(cond) \
	do { \
		if (!(cond)) { \
			fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
			failures++; \
		} \
	} while (0)
#define CHECK_NEAR(a, b, eps) \
	do { \
		double _a = (a), _b = (b); \
		if (fabs(_a - _b) > (eps)) { \
			fprintf(stderr, "FAIL %s:%d: %g != %g\n", __FILE__, __LINE__, \
				_a, _b); \
			failures++; \
		} \
	} while (0)

static void destroy_widget(GtkWidget *widget)
{
	if (!widget)
		return;
	if (g_object_is_floating(widget))
		g_object_ref_sink(widget);
	g_object_unref(widget);
}
static void destroy_window(GtkWidget *window)
{
	if (window)
		gtk_window_destroy(GTK_WINDOW(window));
}
static gboolean quit_loop_cb(gpointer data)
{
	g_main_loop_quit(data);
	return G_SOURCE_REMOVE;
}
static void run_loop(guint ms)
{
	GMainLoop *loop = g_main_loop_new(NULL, FALSE);
	g_timeout_add(ms, quit_loop_cb, loop);
	g_main_loop_run(loop);
	g_main_loop_unref(loop);
}
static void run_until_flag(int *flag, guint timeout_ms)
{
	gint64 start = g_get_monotonic_time();
	while (!*flag) {
		while (g_main_context_iteration(NULL, FALSE))
			;
		if ((g_get_monotonic_time() - start) / 1000 > timeout_ms)
			break;
		g_usleep(1000);
	}
}
static GtkWidget *find_button_label_rec(GtkWidget *widget, const char *label)
{
	if (GTK_IS_BUTTON(widget)) {
		const char *l = gtk_button_get_label(GTK_BUTTON(widget));
		if (l && g_strcmp0(l, label) == 0)
			return widget;
		for (GtkWidget *c = gtk_widget_get_first_child(widget); c;
		     c = gtk_widget_get_next_sibling(c)) {
			if (GTK_IS_LABEL(c) &&
			    g_strcmp0(gtk_label_get_text(GTK_LABEL(c)), label) == 0)
				return widget;
		}
	}
	for (GtkWidget *c = gtk_widget_get_first_child(widget); c;
	     c = gtk_widget_get_next_sibling(c)) {
		GtkWidget *r = find_button_label_rec(c, label);
		if (r)
			return r;
	}
	return NULL;
}
static GtkWidget *find_button_label(GtkWidget *root, const char *label)
{
	return find_button_label_rec(root, label);
}

static void test_enums_and_easing(void)
{
	CHECK(adw_response_appearance_get_type() != 0);
	CHECK(adw_animation_state_get_type() != 0);
	CHECK(adw_dialog_presentation_mode_get_type() != 0);
	CHECK(adw_easing_get_type() != 0);
	CHECK(adw_toast_priority_get_type() != 0);
	CHECK_NEAR(adw_easing_ease(ADW_LINEAR, 0.25), 0.25, 1e-9);
	CHECK_NEAR(adw_easing_ease(ADW_EASE_IN_QUAD, 0.25), 0.0625, 1e-9);
	CHECK_NEAR(adw_easing_ease(ADW_EASE_OUT_CUBIC, 0.25), 0.578125, 1e-9);
	CHECK_NEAR(adw_easing_ease(ADW_EASE_IN_OUT_CUBIC, 0.25), 0.0625, 1e-9);
	CHECK_NEAR(adw_easing_ease(ADW_EASE_OUT_BOUNCE, 0.25), 0.47265625, 1e-5);
	CHECK_NEAR(adw_easing_ease(ADW_EASE, 0.25), 0.408511, 1e-4);
	CHECK_NEAR(adw_easing_ease(ADW_EASE_IN, 0.25), 0.093465, 1e-4);
	CHECK_NEAR(adw_easing_ease(ADW_EASE_OUT, 0.25), 0.378138, 1e-4);
	CHECK_NEAR(adw_easing_ease(ADW_EASE_IN_OUT, 0.25), 0.129162, 1e-4);
	CHECK_NEAR(adw_lerp(10.0, 20.0, 0.25), 12.5, 1e-9);
	GtkWidget *w = gtk_label_new("animations");
	adw_get_enable_animations(w);
	destroy_widget(w);
}

static int action_row_activated;
static void on_action_row_activated(AdwActionRow *row, gpointer data)
{
	(void)row; (void)data;
	action_row_activated++;
}

static void test_action_row(void)
{
	GtkWidget *row = adw_action_row_new();
	CHECK(ADW_IS_ACTION_ROW(row));
	CHECK(ADW_IS_PREFERENCES_ROW(row));
	adw_preferences_row_set_title(ADW_PREFERENCES_ROW(row), "Title");
	adw_action_row_set_subtitle(ADW_ACTION_ROW(row), "Subtitle");
	CHECK(g_strcmp0(adw_action_row_get_subtitle(ADW_ACTION_ROW(row)), "Subtitle") == 0);
	adw_action_row_set_subtitle_lines(ADW_ACTION_ROW(row), 2);
	CHECK(adw_action_row_get_subtitle_lines(ADW_ACTION_ROW(row)) == 2);
	adw_action_row_set_title_lines(ADW_ACTION_ROW(row), 1);
	CHECK(adw_action_row_get_title_lines(ADW_ACTION_ROW(row)) == 1);
	adw_action_row_set_subtitle_selectable(ADW_ACTION_ROW(row), TRUE);
	CHECK(adw_action_row_get_subtitle_selectable(ADW_ACTION_ROW(row)));
	adw_action_row_set_icon_name(ADW_ACTION_ROW(row), "go-next-symbolic");
	CHECK(g_strcmp0(adw_action_row_get_icon_name(ADW_ACTION_ROW(row)),
			"go-next-symbolic") == 0);
	GtkWidget *prefix = gtk_label_new("pre");
	g_object_ref_sink(prefix);
	GtkWidget *suffix = gtk_button_new_with_label("suf");
	g_object_ref_sink(suffix);
	adw_action_row_add_prefix(ADW_ACTION_ROW(row), prefix);
	adw_action_row_add_suffix(ADW_ACTION_ROW(row), suffix);
	adw_action_row_set_activatable_widget(ADW_ACTION_ROW(row), suffix);
	CHECK(adw_action_row_get_activatable_widget(ADW_ACTION_ROW(row)) == suffix);
	CHECK(GTK_IS_ACTIONABLE(row));
	gtk_actionable_set_action_name(GTK_ACTIONABLE(row), "app.test");
	CHECK(g_strcmp0(gtk_actionable_get_action_name(GTK_ACTIONABLE(row)),
			"app.test") == 0);
	GVariant *v = g_variant_ref_sink(g_variant_new_int32(5));
	gtk_actionable_set_action_target_value(GTK_ACTIONABLE(row), v);
	GVariant *got = gtk_actionable_get_action_target_value(GTK_ACTIONABLE(row));
	CHECK(got != NULL && g_variant_get_int32(got) == 5);
	g_variant_unref(v);
	action_row_activated = 0;
	g_signal_connect(row, "activated", G_CALLBACK(on_action_row_activated), NULL);
	adw_action_row_activate(ADW_ACTION_ROW(row));
	CHECK(action_row_activated == 1);
	adw_action_row_remove(ADW_ACTION_ROW(row), prefix);
	adw_action_row_remove(ADW_ACTION_ROW(row), suffix);
	CHECK(gtk_widget_get_parent(prefix) == NULL);
	CHECK(gtk_widget_get_parent(suffix) == NULL);
	g_object_unref(prefix);
	g_object_unref(suffix);
	destroy_widget(row);
}

static void test_entry_and_rows(void)
{
	GtkWidget *row = adw_entry_row_new();
	CHECK(ADW_IS_ENTRY_ROW(row));
	CHECK(GTK_IS_EDITABLE(row));
	adw_preferences_row_set_title(ADW_PREFERENCES_ROW(row), "Entry");
	gtk_editable_set_text(GTK_EDITABLE(row), "hello");
	CHECK(g_strcmp0(gtk_editable_get_text(GTK_EDITABLE(row)), "hello") == 0);
	CHECK(adw_entry_row_get_text_length(ADW_ENTRY_ROW(row)) == 5);
	adw_entry_row_set_show_apply_button(ADW_ENTRY_ROW(row), TRUE);
	CHECK(adw_entry_row_get_show_apply_button(ADW_ENTRY_ROW(row)));
	adw_entry_row_set_input_purpose(ADW_ENTRY_ROW(row), GTK_INPUT_PURPOSE_EMAIL);
	CHECK(adw_entry_row_get_input_purpose(ADW_ENTRY_ROW(row)) == GTK_INPUT_PURPOSE_EMAIL);
	adw_entry_row_set_input_hints(ADW_ENTRY_ROW(row), GTK_INPUT_HINT_NO_EMOJI);
	CHECK(adw_entry_row_get_input_hints(ADW_ENTRY_ROW(row)) == GTK_INPUT_HINT_NO_EMOJI);
	adw_entry_row_set_enable_emoji_completion(ADW_ENTRY_ROW(row), TRUE);
	CHECK(adw_entry_row_get_enable_emoji_completion(ADW_ENTRY_ROW(row)));
	adw_entry_row_set_activates_default(ADW_ENTRY_ROW(row), TRUE);
	CHECK(adw_entry_row_get_activates_default(ADW_ENTRY_ROW(row)));
	adw_entry_row_set_max_length(ADW_ENTRY_ROW(row), 8);
	CHECK(adw_entry_row_get_max_length(ADW_ENTRY_ROW(row)) == 8);
	CHECK(g_signal_lookup("apply", ADW_TYPE_ENTRY_ROW) != 0);
	CHECK(g_signal_lookup("entry-activated", ADW_TYPE_ENTRY_ROW) != 0);
	GtkWidget *pre = gtk_label_new("p");
	g_object_ref_sink(pre);
	GtkWidget *suf = gtk_label_new("s");
	g_object_ref_sink(suf);
	adw_entry_row_add_prefix(ADW_ENTRY_ROW(row), pre);
	adw_entry_row_add_suffix(ADW_ENTRY_ROW(row), suf);
	adw_entry_row_remove(ADW_ENTRY_ROW(row), pre);
	CHECK(gtk_widget_get_parent(pre) == NULL);
	g_object_unref(pre);
	g_object_unref(suf);
	destroy_widget(row);

	GtkWidget *prow = adw_password_entry_row_new();
	CHECK(ADW_IS_PASSWORD_ENTRY_ROW(prow));
	CHECK(ADW_IS_ENTRY_ROW(prow));
	destroy_widget(prow);

	GtkWidget *swrow = adw_switch_row_new();
	CHECK(ADW_IS_SWITCH_ROW(swrow));
	CHECK(!adw_switch_row_get_active(ADW_SWITCH_ROW(swrow)));
	adw_switch_row_set_active(ADW_SWITCH_ROW(swrow), TRUE);
	CHECK(adw_switch_row_get_active(ADW_SWITCH_ROW(swrow)));
	destroy_widget(swrow);

	GtkWidget *spinrow = adw_spin_row_new_with_range(0.0, 10.0, 1.0);
	CHECK(ADW_IS_SPIN_ROW(spinrow));
	CHECK(GTK_IS_EDITABLE(spinrow));
	GtkAdjustment *adj = adw_spin_row_get_adjustment(ADW_SPIN_ROW(spinrow));
	CHECK(adj != NULL);
	CHECK(gtk_adjustment_get_lower(adj) == 0.0);
	CHECK(gtk_adjustment_get_upper(adj) == 10.0);
	adw_spin_row_set_value(ADW_SPIN_ROW(spinrow), 4.5);
	CHECK(adw_spin_row_get_value(ADW_SPIN_ROW(spinrow)) == 4.5);
	adw_spin_row_set_digits(ADW_SPIN_ROW(spinrow), 2);
	CHECK(adw_spin_row_get_digits(ADW_SPIN_ROW(spinrow)) == 2);
	adw_spin_row_set_climb_rate(ADW_SPIN_ROW(spinrow), 2.0);
	CHECK(adw_spin_row_get_climb_rate(ADW_SPIN_ROW(spinrow)) == 2.0);
	adw_spin_row_set_numeric(ADW_SPIN_ROW(spinrow), TRUE);
	CHECK(adw_spin_row_get_numeric(ADW_SPIN_ROW(spinrow)));
	adw_spin_row_set_wrap(ADW_SPIN_ROW(spinrow), TRUE);
	CHECK(adw_spin_row_get_wrap(ADW_SPIN_ROW(spinrow)));
	adw_spin_row_set_snap_to_ticks(ADW_SPIN_ROW(spinrow), TRUE);
	CHECK(adw_spin_row_get_snap_to_ticks(ADW_SPIN_ROW(spinrow)));
	adw_spin_row_set_update_policy(ADW_SPIN_ROW(spinrow), GTK_UPDATE_IF_VALID);
	CHECK(adw_spin_row_get_update_policy(ADW_SPIN_ROW(spinrow)) ==
	      GTK_UPDATE_IF_VALID);
	adw_spin_row_set_range(ADW_SPIN_ROW(spinrow), 0.0, 20.0);
	CHECK(gtk_adjustment_get_upper(adj) == 20.0);
	adw_spin_row_update(ADW_SPIN_ROW(spinrow));
	CHECK(g_signal_lookup("input", ADW_TYPE_SPIN_ROW) != 0);
	CHECK(g_signal_lookup("output", ADW_TYPE_SPIN_ROW) != 0);
	CHECK(g_signal_lookup("wrapped", ADW_TYPE_SPIN_ROW) != 0);
	destroy_widget(spinrow);
}

static int combo_notify;
static void on_combo_notify(GObject *o, GParamSpec *pspec, gpointer d)
{
	(void)o; (void)d;
	if (g_strcmp0(pspec->name, "selected") == 0)
		combo_notify++;
}

static void test_combo_and_expander(void)
{
	GtkWidget *row = adw_combo_row_new();
	CHECK(ADW_IS_COMBO_ROW(row));
	const char *strings[] = { "One", "Two", "Three", NULL };
	GtkStringList *model = gtk_string_list_new(strings);
	adw_combo_row_set_model(ADW_COMBO_ROW(row), G_LIST_MODEL(model));
	CHECK(adw_combo_row_get_model(ADW_COMBO_ROW(row)) == G_LIST_MODEL(model));
	adw_combo_row_set_selected(ADW_COMBO_ROW(row), 1);
	CHECK(adw_combo_row_get_selected(ADW_COMBO_ROW(row)) == 1);
	GtkStringObject *item = adw_combo_row_get_selected_item(ADW_COMBO_ROW(row));
	CHECK(item != NULL && GTK_IS_STRING_OBJECT(item));
	if (item)
		CHECK(g_strcmp0(gtk_string_object_get_string(item), "Two") == 0);
	combo_notify = 0;
	g_signal_connect(row, "notify::selected", G_CALLBACK(on_combo_notify), NULL);
	adw_combo_row_set_selected(ADW_COMBO_ROW(row), 2);
	CHECK(combo_notify >= 1);
	CHECK(adw_combo_row_get_selected(ADW_COMBO_ROW(row)) == 2);
	adw_combo_row_set_use_subtitle(ADW_COMBO_ROW(row), TRUE);
	CHECK(adw_combo_row_get_use_subtitle(ADW_COMBO_ROW(row)));
	adw_combo_row_set_enable_search(ADW_COMBO_ROW(row), TRUE);
	CHECK(adw_combo_row_get_enable_search(ADW_COMBO_ROW(row)));
	adw_combo_row_set_search_match_mode(ADW_COMBO_ROW(row),
					    GTK_STRING_FILTER_MATCH_MODE_SUBSTRING);
	CHECK(adw_combo_row_get_search_match_mode(ADW_COMBO_ROW(row)) ==
	      GTK_STRING_FILTER_MATCH_MODE_SUBSTRING);
	g_object_unref(model);
	destroy_widget(row);

	GtkWidget *erow = adw_expander_row_new();
	CHECK(ADW_IS_EXPANDER_ROW(erow));
	CHECK(adw_expander_row_get_enable_expansion(ADW_EXPANDER_ROW(erow)));
	CHECK(!adw_expander_row_get_expanded(ADW_EXPANDER_ROW(erow)));
	adw_expander_row_set_subtitle(ADW_EXPANDER_ROW(erow), "Sub");
	CHECK(g_strcmp0(adw_expander_row_get_subtitle(ADW_EXPANDER_ROW(erow)),
			"Sub") == 0);
	adw_expander_row_set_title_lines(ADW_EXPANDER_ROW(erow), 1);
	adw_expander_row_set_subtitle_lines(ADW_EXPANDER_ROW(erow), 2);
	CHECK(adw_expander_row_get_title_lines(ADW_EXPANDER_ROW(erow)) == 1);
	CHECK(adw_expander_row_get_subtitle_lines(ADW_EXPANDER_ROW(erow)) == 2);
	adw_expander_row_set_show_enable_switch(ADW_EXPANDER_ROW(erow), TRUE);
	CHECK(adw_expander_row_get_show_enable_switch(ADW_EXPANDER_ROW(erow)));
	GtkWidget *pre = gtk_label_new("p");
	g_object_ref_sink(pre);
	GtkWidget *suf = gtk_label_new("s");
	g_object_ref_sink(suf);
	GtkWidget *child = adw_action_row_new();
	g_object_ref_sink(child);
	adw_expander_row_add_prefix(ADW_EXPANDER_ROW(erow), pre);
	adw_expander_row_add_suffix(ADW_EXPANDER_ROW(erow), suf);
	adw_expander_row_add_row(ADW_EXPANDER_ROW(erow), child);
	adw_expander_row_set_expanded(ADW_EXPANDER_ROW(erow), TRUE);
	CHECK(adw_expander_row_get_expanded(ADW_EXPANDER_ROW(erow)));
	adw_expander_row_set_enable_expansion(ADW_EXPANDER_ROW(erow), FALSE);
	CHECK(!adw_expander_row_get_enable_expansion(ADW_EXPANDER_ROW(erow)));
	adw_expander_row_remove(ADW_EXPANDER_ROW(erow), pre);
	adw_expander_row_remove(ADW_EXPANDER_ROW(erow), suf);
	adw_expander_row_remove(ADW_EXPANDER_ROW(erow), child);
	CHECK(gtk_widget_get_parent(pre) == NULL);
	CHECK(gtk_widget_get_parent(child) == NULL);
	g_object_unref(pre);
	g_object_unref(suf);
	g_object_unref(child);
	destroy_widget(erow);
}

static GtkWidget *compat_create_row(gpointer item, gpointer data)
{
	(void)data;
	GtkWidget *row = adw_action_row_new();
	adw_preferences_row_set_title(ADW_PREFERENCES_ROW(row),
				      gtk_string_object_get_string(GTK_STRING_OBJECT(item)));
	return row;
}

static void test_preferences(void)
{
	GtkWidget *group = adw_preferences_group_new();
	CHECK(ADW_IS_PREFERENCES_GROUP(group));
	adw_preferences_group_set_title(ADW_PREFERENCES_GROUP(group), "Group");
	adw_preferences_group_set_description(ADW_PREFERENCES_GROUP(group), "Description");
	CHECK(g_strcmp0(adw_preferences_group_get_title(ADW_PREFERENCES_GROUP(group)),
			"Group") == 0);
	CHECK(g_strcmp0(adw_preferences_group_get_description(
				ADW_PREFERENCES_GROUP(group)), "Description") == 0);
	GtkWidget *suffix = gtk_button_new_with_label("!");
	adw_preferences_group_set_header_suffix(ADW_PREFERENCES_GROUP(group), suffix);
	CHECK(adw_preferences_group_get_header_suffix(ADW_PREFERENCES_GROUP(group)) ==
	      suffix);
	GtkWidget *r1 = adw_action_row_new();
	GtkWidget *r2 = adw_action_row_new();
	adw_preferences_group_add(ADW_PREFERENCES_GROUP(group), r1);
	adw_preferences_group_add(ADW_PREFERENCES_GROUP(group), r2);
	CHECK(adw_preferences_group_get_row(ADW_PREFERENCES_GROUP(group), 0) == r1);
	CHECK(adw_preferences_group_get_row(ADW_PREFERENCES_GROUP(group), 1) == r2);
	CHECK(adw_preferences_group_get_row(ADW_PREFERENCES_GROUP(group), 2) == NULL);
	adw_preferences_group_set_separate_rows(ADW_PREFERENCES_GROUP(group), TRUE);
	CHECK(adw_preferences_group_get_separate_rows(ADW_PREFERENCES_GROUP(group)));
	adw_preferences_group_remove(ADW_PREFERENCES_GROUP(group), r1);
	CHECK(adw_preferences_group_get_row(ADW_PREFERENCES_GROUP(group), 0) == r2);
	destroy_widget(group);

	GtkWidget *group2 = adw_preferences_group_new();
	const char *strings[] = { "A", "B", NULL };
	GtkStringList *model = gtk_string_list_new(strings);
	adw_preferences_group_bind_model(ADW_PREFERENCES_GROUP(group2),
					 G_LIST_MODEL(model), compat_create_row, NULL,
					 NULL);
	CHECK(adw_preferences_group_get_row(ADW_PREFERENCES_GROUP(group2), 0) != NULL);
	CHECK(adw_preferences_group_get_row(ADW_PREFERENCES_GROUP(group2), 1) != NULL);
	gtk_string_list_append(model, "C");
	CHECK(adw_preferences_group_get_row(ADW_PREFERENCES_GROUP(group2), 2) != NULL);
	g_object_unref(model);
	destroy_widget(group2);

	GtkWidget *page = adw_preferences_page_new();
	CHECK(ADW_IS_PREFERENCES_PAGE(page));
	adw_preferences_page_set_title(ADW_PREFERENCES_PAGE(page), "Page");
	adw_preferences_page_set_description(ADW_PREFERENCES_PAGE(page), "Page description");
	adw_preferences_page_set_icon_name(ADW_PREFERENCES_PAGE(page), "emblem-system-symbolic");
	adw_preferences_page_set_name(ADW_PREFERENCES_PAGE(page), "page1");
	adw_preferences_page_set_use_underline(ADW_PREFERENCES_PAGE(page), TRUE);
	adw_preferences_page_set_description_centered(ADW_PREFERENCES_PAGE(page), TRUE);
	CHECK(g_strcmp0(adw_preferences_page_get_title(ADW_PREFERENCES_PAGE(page)),
			"Page") == 0);
	CHECK(g_strcmp0(adw_preferences_page_get_description(ADW_PREFERENCES_PAGE(page)),
			"Page description") == 0);
	CHECK(g_strcmp0(adw_preferences_page_get_icon_name(ADW_PREFERENCES_PAGE(page)),
			"emblem-system-symbolic") == 0);
	CHECK(g_strcmp0(adw_preferences_page_get_name(ADW_PREFERENCES_PAGE(page)),
			"page1") == 0);
	CHECK(adw_preferences_page_get_use_underline(ADW_PREFERENCES_PAGE(page)));
	CHECK(adw_preferences_page_get_description_centered(ADW_PREFERENCES_PAGE(page)));
	GtkWidget *g1 = adw_preferences_group_new();
	GtkWidget *g2 = adw_preferences_group_new();
	adw_preferences_page_add(ADW_PREFERENCES_PAGE(page), ADW_PREFERENCES_GROUP(g1));
	adw_preferences_page_add(ADW_PREFERENCES_PAGE(page), ADW_PREFERENCES_GROUP(g2));
	CHECK(adw_preferences_page_get_group(ADW_PREFERENCES_PAGE(page), 0) ==
	      ADW_PREFERENCES_GROUP(g1));
	CHECK(adw_preferences_page_get_group(ADW_PREFERENCES_PAGE(page), 1) ==
	      ADW_PREFERENCES_GROUP(g2));
	GtkWidget *g0 = adw_preferences_group_new();
	g_object_ref_sink(g0);
	adw_preferences_page_insert(ADW_PREFERENCES_PAGE(page),
				    ADW_PREFERENCES_GROUP(g0), 0);
	CHECK(adw_preferences_page_get_group(ADW_PREFERENCES_PAGE(page), 0) ==
	      ADW_PREFERENCES_GROUP(g0));
	adw_preferences_page_remove(ADW_PREFERENCES_PAGE(page),
				    ADW_PREFERENCES_GROUP(g0));
	g_object_unref(g0);
	GtkWidget *banner = adw_banner_new("Banner");
	adw_preferences_page_set_banner(ADW_PREFERENCES_PAGE(page), ADW_BANNER(banner));
	CHECK(adw_preferences_page_get_banner(ADW_PREFERENCES_PAGE(page)) ==
	      ADW_BANNER(banner));
	adw_preferences_page_set_banner(ADW_PREFERENCES_PAGE(page), NULL);
	adw_preferences_page_scroll_to_top(ADW_PREFERENCES_PAGE(page));
	destroy_widget(page);
}

static int dialog_closed;
static void on_dialog_closed(AdwDialog *dialog, gpointer data)
{
	(void)dialog; (void)data;
	dialog_closed++;
}

static void test_window_dialogs(void)
{
	GtkWidget *window = adw_window_new();
	CHECK(ADW_IS_WINDOW(window));
	GtkWidget *content = gtk_label_new("window content");
	adw_window_set_content(ADW_WINDOW(window), content);
	GListModel *model = adw_window_get_dialogs(ADW_WINDOW(window));
	CHECK(model != NULL);
	CHECK(g_list_model_get_n_items(model) == 0);
	CHECK(adw_window_get_visible_dialog(ADW_WINDOW(window)) == NULL);
	CHECK(g_object_class_find_property(G_OBJECT_GET_CLASS(window),
					   "dialogs") != NULL);
	CHECK(g_object_class_find_property(G_OBJECT_GET_CLASS(window),
					   "visible-dialog") != NULL);
	gtk_window_present(GTK_WINDOW(window));
	run_loop(100);

	AdwDialog *dialog = adw_dialog_new();
	g_object_ref_sink(dialog);
	adw_dialog_set_child(dialog, gtk_label_new("window dialog"));
	dialog_closed = 0;
	g_signal_connect(dialog, "closed", G_CALLBACK(on_dialog_closed), NULL);
	adw_dialog_present(dialog, content);
	run_loop(150);
	CHECK(g_list_model_get_n_items(model) == 1);
	gpointer item = g_list_model_get_item(model, 0);
	CHECK(item == dialog);
	if (item)
		g_object_unref(item);
	CHECK(adw_window_get_visible_dialog(ADW_WINDOW(window)) == dialog);
	CHECK(adw_dialog_close(dialog));
	run_until_flag(&dialog_closed, 2000);
	CHECK(g_list_model_get_n_items(model) == 0);
	CHECK(adw_window_get_visible_dialog(ADW_WINDOW(window)) == NULL);
	destroy_widget(GTK_WIDGET(dialog));
	destroy_window(window);

	AdwApplication *app = adw_application_new("org.dtk.CompatDialogWindow",
						  G_APPLICATION_NON_UNIQUE);
	CHECK(app != NULL);
	GError *reg_error = NULL;
	g_application_register(G_APPLICATION(app), NULL, &reg_error);
	g_clear_error(&reg_error);
	GtkWidget *aw = adw_application_window_new(GTK_APPLICATION(app));
	CHECK(ADW_IS_APPLICATION_WINDOW(aw));
	GtkWidget *acontent = gtk_label_new("app content");
	adw_application_window_set_content(ADW_APPLICATION_WINDOW(aw), acontent);
	GListModel *amodel = adw_application_window_get_dialogs(
		ADW_APPLICATION_WINDOW(aw));
	CHECK(amodel != NULL);
	CHECK(g_list_model_get_n_items(amodel) == 0);
	CHECK(adw_application_window_get_visible_dialog(
		      ADW_APPLICATION_WINDOW(aw)) == NULL);
	CHECK(g_object_class_find_property(G_OBJECT_GET_CLASS(aw),
					   "dialogs") != NULL);
	CHECK(g_object_class_find_property(G_OBJECT_GET_CLASS(aw),
					   "visible-dialog") != NULL);
	destroy_window(aw);
	g_object_unref(app);
}


static void test_dialogs(void)
{
	GtkWidget *window = gtk_window_new();
	GtkWidget *parent = gtk_label_new("parent");
	gtk_window_set_default_size(GTK_WINDOW(window), 400, 300);
	gtk_window_set_child(GTK_WINDOW(window), parent);
	gtk_window_present(GTK_WINDOW(window));
	run_loop(150);

	AdwDialog *dialog = adw_dialog_new();
	CHECK(ADW_IS_DIALOG(dialog));
	adw_dialog_set_title(dialog, "Title");
	CHECK(g_strcmp0(adw_dialog_get_title(dialog), "Title") == 0);
	adw_dialog_set_can_close(dialog, TRUE);
	CHECK(adw_dialog_get_can_close(dialog));
	adw_dialog_set_content_width(dialog, 250);
	adw_dialog_set_content_height(dialog, 150);
	CHECK(adw_dialog_get_content_width(dialog) == 250);
	CHECK(adw_dialog_get_content_height(dialog) == 150);
	adw_dialog_set_follows_content_size(dialog, TRUE);
	CHECK(adw_dialog_get_follows_content_size(dialog));
	adw_dialog_set_presentation_mode(dialog, ADW_DIALOG_FLOATING);
	CHECK(adw_dialog_get_presentation_mode(dialog) == ADW_DIALOG_FLOATING);
	adw_dialog_set_presentation_mode(dialog, ADW_DIALOG_AUTO);
	GtkWidget *content = gtk_label_new("Dialog content");
	adw_dialog_set_child(dialog, content);
	CHECK(adw_dialog_get_child(dialog) == content);
	GtkWidget *focus = gtk_button_new_with_label("Focus");
	adw_dialog_set_focus(dialog, focus);
	CHECK(adw_dialog_get_focus(dialog) == focus);
	adw_dialog_set_default_widget(dialog, focus);
	CHECK(adw_dialog_get_default_widget(dialog) == focus);
	CHECK(g_signal_lookup("closed", ADW_TYPE_DIALOG) != 0);
	CHECK(g_signal_lookup("close-attempt", ADW_TYPE_DIALOG) != 0);
	g_object_ref_sink(dialog);
	dialog_closed = 0;
	g_signal_connect(dialog, "closed", G_CALLBACK(on_dialog_closed), NULL);
	adw_dialog_present(dialog, parent);
	run_loop(250);
	CHECK(gtk_widget_get_visible(GTK_WIDGET(dialog)));
	CHECK(adw_dialog_close(dialog));
	run_until_flag(&dialog_closed, 2000);
	CHECK(dialog_closed == 1);
	destroy_widget(GTK_WIDGET(dialog));

	/* can-close FALSE blocks close. */
	AdwDialog *dialog2 = adw_dialog_new();
	g_object_ref_sink(dialog2);
	dialog_closed = 0;
	g_signal_connect(dialog2, "closed", G_CALLBACK(on_dialog_closed), NULL);
	adw_dialog_set_can_close(dialog2, FALSE);
	adw_dialog_present(dialog2, parent);
	run_loop(250);
	CHECK(!adw_dialog_close(dialog2));
	CHECK(dialog_closed == 0);
	adw_dialog_set_can_close(dialog2, TRUE);
	CHECK(adw_dialog_close(dialog2));
	run_until_flag(&dialog_closed, 2000);
	CHECK(dialog_closed == 1);
	destroy_widget(GTK_WIDGET(dialog2));

	destroy_window(window);
}

static int alert_responses;
static char *alert_last_response;
static void on_alert_response(AdwAlertDialog *dialog, const char *response, gpointer data)
{
	(void)dialog; (void)data;
	alert_responses++;
	g_free(alert_last_response);
	alert_last_response = g_strdup(response);
}
static int choose_done;
static char *choose_result;
static void on_choose_ready(GObject *source, GAsyncResult *res, gpointer data)
{
	(void)data;
	AdwAlertDialog *dialog = ADW_ALERT_DIALOG(source);
	choose_result = g_strdup(adw_alert_dialog_choose_finish(dialog, res));
	choose_done = 1;
}

static void test_alert_dialog(void)
{
	AdwDialog *d = adw_alert_dialog_new("Heading", "Body");
	CHECK(ADW_IS_ALERT_DIALOG(d));
	AdwAlertDialog *alert = ADW_ALERT_DIALOG(d);
	CHECK(g_strcmp0(adw_alert_dialog_get_heading(alert), "Heading") == 0);
	CHECK(g_strcmp0(adw_alert_dialog_get_body(alert), "Body") == 0);
	adw_alert_dialog_set_heading(alert, "H2");
	CHECK(g_strcmp0(adw_alert_dialog_get_heading(alert), "H2") == 0);
	adw_alert_dialog_set_heading_use_markup(alert, TRUE);
	CHECK(adw_alert_dialog_get_heading_use_markup(alert));
	adw_alert_dialog_set_body(alert, "B2");
	CHECK(g_strcmp0(adw_alert_dialog_get_body(alert), "B2") == 0);
	adw_alert_dialog_set_body_use_markup(alert, TRUE);
	CHECK(adw_alert_dialog_get_body_use_markup(alert));
	adw_alert_dialog_format_heading(alert, "N %d", 5);
	CHECK(g_strcmp0(adw_alert_dialog_get_heading(alert), "N 5") == 0);
	adw_alert_dialog_format_body(alert, "B %s", "x");
	CHECK(g_strcmp0(adw_alert_dialog_get_body(alert), "B x") == 0);
	GtkWidget *extra = gtk_label_new("extra");
	adw_alert_dialog_set_extra_child(alert, extra);
	CHECK(adw_alert_dialog_get_extra_child(alert) == extra);
	adw_alert_dialog_set_prefer_wide_layout(alert, TRUE);
	CHECK(adw_alert_dialog_get_prefer_wide_layout(alert));
	adw_alert_dialog_add_response(alert, "cancel", "Cancel");
	adw_alert_dialog_add_responses(alert, "ok", "OK", "delete", "Delete", NULL);
	CHECK(adw_alert_dialog_has_response(alert, "ok"));
	CHECK(adw_alert_dialog_has_response(alert, "cancel"));
	CHECK(!adw_alert_dialog_has_response(alert, "missing"));
	CHECK(g_strcmp0(adw_alert_dialog_get_response_label(alert, "ok"), "OK") == 0);
	adw_alert_dialog_set_response_label(alert, "ok", "Okay");
	CHECK(g_strcmp0(adw_alert_dialog_get_response_label(alert, "ok"), "Okay") == 0);
	adw_alert_dialog_set_response_appearance(alert, "ok", ADW_RESPONSE_SUGGESTED);
	CHECK(adw_alert_dialog_get_response_appearance(alert, "ok") ==
	      ADW_RESPONSE_SUGGESTED);
	adw_alert_dialog_set_response_appearance(alert, "delete",
						 ADW_RESPONSE_DESTRUCTIVE);
	CHECK(adw_alert_dialog_get_response_appearance(alert, "delete") ==
	      ADW_RESPONSE_DESTRUCTIVE);
	adw_alert_dialog_set_response_enabled(alert, "ok", TRUE);
	CHECK(adw_alert_dialog_get_response_enabled(alert, "ok"));
	adw_alert_dialog_set_default_response(alert, "ok");
	CHECK(g_strcmp0(adw_alert_dialog_get_default_response(alert), "ok") == 0);
	adw_alert_dialog_set_close_response(alert, "cancel");
	CHECK(g_strcmp0(adw_alert_dialog_get_close_response(alert), "cancel") == 0);
	adw_alert_dialog_remove_response(alert, "delete");
	CHECK(!adw_alert_dialog_has_response(alert, "delete"));
	CHECK(g_signal_lookup("response", ADW_TYPE_ALERT_DIALOG) != 0);

	GtkWidget *window = gtk_window_new();
	GtkWidget *parent = gtk_label_new("parent");
	gtk_window_set_default_size(GTK_WINDOW(window), 400, 300);
	gtk_window_set_child(GTK_WINDOW(window), parent);
	gtk_window_present(GTK_WINDOW(window));
	run_loop(150);
	g_object_ref_sink(alert);
	alert_responses = 0;
	g_free(alert_last_response); alert_last_response = NULL;
	g_signal_connect(alert, "response", G_CALLBACK(on_alert_response), NULL);
	choose_done = 0;
	g_free(choose_result); choose_result = NULL;
	adw_alert_dialog_choose(alert, parent, NULL, on_choose_ready, NULL);
	run_loop(60);
	GtkWidget *button = find_button_label(GTK_WIDGET(alert), "Okay");
	CHECK(button != NULL);
	if (button)
		gtk_widget_activate(button);
	run_until_flag(&choose_done, 1000);
	CHECK(choose_done);
	CHECK(g_strcmp0(choose_result, "ok") == 0);
	CHECK(alert_responses >= 1);
	CHECK(g_strcmp0(alert_last_response, "ok") == 0);
	g_free(choose_result); choose_result = NULL;
	g_free(alert_last_response); alert_last_response = NULL;
	destroy_widget(GTK_WIDGET(alert));
	destroy_window(window);
}

static int message_responses;
static char *message_response;
static void on_message_response(AdwMessageDialog *d, const char *response, gpointer data)
{
	(void)d; (void)data;
	message_responses++;
	g_free(message_response);
	message_response = g_strdup(response);
}
static void test_message_dialog(void)
{
	GtkWidget *parent = gtk_window_new();
	gtk_window_present(GTK_WINDOW(parent));
	run_loop(100);
	GtkWidget *md = adw_message_dialog_new(GTK_WINDOW(parent), "Heading", "Body");
	CHECK(ADW_IS_MESSAGE_DIALOG(md));
	CHECK(GTK_IS_WINDOW(md));
	CHECK(g_strcmp0(adw_message_dialog_get_heading(ADW_MESSAGE_DIALOG(md)),
			"Heading") == 0);
	CHECK(g_strcmp0(adw_message_dialog_get_body(ADW_MESSAGE_DIALOG(md)),
			"Body") == 0);
	adw_message_dialog_set_heading(ADW_MESSAGE_DIALOG(md), "H2");
	CHECK(g_strcmp0(adw_message_dialog_get_heading(ADW_MESSAGE_DIALOG(md)),
			"H2") == 0);
	adw_message_dialog_set_heading_use_markup(ADW_MESSAGE_DIALOG(md), TRUE);
	CHECK(adw_message_dialog_get_heading_use_markup(ADW_MESSAGE_DIALOG(md)));
	adw_message_dialog_set_body(ADW_MESSAGE_DIALOG(md), "B2");
	CHECK(g_strcmp0(adw_message_dialog_get_body(ADW_MESSAGE_DIALOG(md)),
			"B2") == 0);
	adw_message_dialog_set_body_use_markup(ADW_MESSAGE_DIALOG(md), TRUE);
	CHECK(adw_message_dialog_get_body_use_markup(ADW_MESSAGE_DIALOG(md)));
	GtkWidget *extra = gtk_label_new("extra");
	adw_message_dialog_set_extra_child(ADW_MESSAGE_DIALOG(md), extra);
	CHECK(adw_message_dialog_get_extra_child(ADW_MESSAGE_DIALOG(md)) == extra);
	adw_message_dialog_add_responses(ADW_MESSAGE_DIALOG(md), "cancel", "Cancel",
					 "ok", "OK", NULL);
	CHECK(adw_message_dialog_has_response(ADW_MESSAGE_DIALOG(md), "ok"));
	adw_message_dialog_set_response_label(ADW_MESSAGE_DIALOG(md), "ok", "Okay");
	CHECK(g_strcmp0(adw_message_dialog_get_response_label(
				ADW_MESSAGE_DIALOG(md), "ok"), "Okay") == 0);
	adw_message_dialog_set_response_appearance(ADW_MESSAGE_DIALOG(md), "ok",
						   ADW_RESPONSE_SUGGESTED);
	CHECK(adw_message_dialog_get_response_appearance(ADW_MESSAGE_DIALOG(md),
							 "ok") ==
	      ADW_RESPONSE_SUGGESTED);
	adw_message_dialog_set_response_enabled(ADW_MESSAGE_DIALOG(md), "ok", TRUE);
	CHECK(adw_message_dialog_get_response_enabled(ADW_MESSAGE_DIALOG(md), "ok"));
	adw_message_dialog_set_default_response(ADW_MESSAGE_DIALOG(md), "ok");
	CHECK(g_strcmp0(adw_message_dialog_get_default_response(
				ADW_MESSAGE_DIALOG(md)), "ok") == 0);
	adw_message_dialog_set_close_response(ADW_MESSAGE_DIALOG(md), "cancel");
	CHECK(g_strcmp0(adw_message_dialog_get_close_response(
				ADW_MESSAGE_DIALOG(md)), "cancel") == 0);
	message_responses = 0;
	g_free(message_response); message_response = NULL;
	g_signal_connect(md, "response", G_CALLBACK(on_message_response), NULL);
	g_object_ref(md);
	adw_message_dialog_response(ADW_MESSAGE_DIALOG(md), "ok");
	run_loop(60);
	CHECK(message_responses == 1);
	CHECK(g_strcmp0(message_response, "ok") == 0);
	g_free(message_response); message_response = NULL;
	destroy_widget(md);
	destroy_window(parent);
}

static gboolean on_about_activate_link(AdwAboutDialog *d, const char *uri, gpointer data)
{
	(void)d; (void)data; (void)uri;
	return TRUE;
}

static void test_about_and_shortcuts(void)
{
	AdwDialog *d = adw_about_dialog_new();
	CHECK(ADW_IS_ABOUT_DIALOG(d));
	AdwAboutDialog *about = ADW_ABOUT_DIALOG(d);
	adw_about_dialog_set_application_name(about, "App");
	adw_about_dialog_set_application_icon(about, "application-x-executable");
	adw_about_dialog_set_developer_name(about, "Developer");
	adw_about_dialog_set_version(about, "1.0");
	adw_about_dialog_set_release_notes_version(about, "1.0");
	adw_about_dialog_set_release_notes(about, "<p>Notes</p>");
	adw_about_dialog_set_comments(about, "Comments");
	adw_about_dialog_set_website(about, "https://example.org");
	adw_about_dialog_set_support_url(about, "https://example.org/support");
	adw_about_dialog_set_issue_url(about, "https://example.org/issues");
	adw_about_dialog_set_debug_info(about, "debug");
	adw_about_dialog_set_debug_info_filename(about, "debug.txt");
	const char *people[] = { "Alice", "Bob", NULL };
	adw_about_dialog_set_developers(about, people);
	adw_about_dialog_set_designers(about, people);
	adw_about_dialog_set_artists(about, people);
	adw_about_dialog_set_documenters(about, people);
	adw_about_dialog_set_translator_credits(about, "Translators");
	adw_about_dialog_set_copyright(about, "(c) 2026");
	adw_about_dialog_set_license_type(about, GTK_LICENSE_MIT_X11);
	adw_about_dialog_set_license(about, "Custom License");
	adw_about_dialog_add_link(about, "Home", "https://example.org/home");
	adw_about_dialog_add_credit_section(about, "Credits", people);
	adw_about_dialog_add_acknowledgement_section(about, "Thanks", people);
	adw_about_dialog_add_legal_section(about, "Legal", "(c)", GTK_LICENSE_MIT_X11,
					   "MIT");
	adw_about_dialog_add_other_app(about, "org.example.App", "Other", "Summary");
	adw_about_dialog_set_other_apps_title(about, "Other Apps");
	CHECK(g_strcmp0(adw_about_dialog_get_application_name(about), "App") == 0);
	CHECK(g_strcmp0(adw_about_dialog_get_application_icon(about),
			"application-x-executable") == 0);
	CHECK(g_strcmp0(adw_about_dialog_get_developer_name(about), "Developer") == 0);
	CHECK(g_strcmp0(adw_about_dialog_get_version(about), "1.0") == 0);
	CHECK(g_strcmp0(adw_about_dialog_get_release_notes_version(about), "1.0") == 0);
	CHECK(g_strcmp0(adw_about_dialog_get_release_notes(about), "<p>Notes</p>") == 0);
	CHECK(g_strcmp0(adw_about_dialog_get_comments(about), "Comments") == 0);
	CHECK(g_strcmp0(adw_about_dialog_get_website(about), "https://example.org") == 0);
	CHECK(g_strcmp0(adw_about_dialog_get_support_url(about),
			"https://example.org/support") == 0);
	CHECK(g_strcmp0(adw_about_dialog_get_issue_url(about),
			"https://example.org/issues") == 0);
	CHECK(g_strcmp0(adw_about_dialog_get_debug_info(about), "debug") == 0);
	CHECK(g_strcmp0(adw_about_dialog_get_debug_info_filename(about),
			"debug.txt") == 0);
	const char * const *devs = adw_about_dialog_get_developers(about);
	CHECK(devs != NULL && g_strv_length((char **)devs) == 2);
	CHECK(adw_about_dialog_get_designers(about) != NULL);
	CHECK(adw_about_dialog_get_artists(about) != NULL);
	CHECK(adw_about_dialog_get_documenters(about) != NULL);
	CHECK(g_strcmp0(adw_about_dialog_get_translator_credits(about),
			"Translators") == 0);
	CHECK(g_strcmp0(adw_about_dialog_get_copyright(about), "(c) 2026") == 0);
	CHECK(g_strcmp0(adw_about_dialog_get_license(about), "Custom License") == 0);
	CHECK(adw_about_dialog_get_license_type(about) == GTK_LICENSE_CUSTOM);
	CHECK(g_strcmp0(adw_about_dialog_get_other_apps_title(about),
			"Other Apps") == 0);
	CHECK(g_signal_lookup("activate-link", ADW_TYPE_ABOUT_DIALOG) != 0);
	g_signal_connect(about, "activate-link",
			 G_CALLBACK(on_about_activate_link), NULL);
	destroy_widget(GTK_WIDGET(d));

	GtkWidget *aw = adw_about_window_new();
	CHECK(ADW_IS_ABOUT_WINDOW(aw));
	adw_about_window_set_application_name(ADW_ABOUT_WINDOW(aw), "Win");
	adw_about_window_set_version(ADW_ABOUT_WINDOW(aw), "2.0");
	adw_about_window_set_developers(ADW_ABOUT_WINDOW(aw), people);
	adw_about_window_add_link(ADW_ABOUT_WINDOW(aw), "Site", "https://example.org");
	adw_about_window_add_credit_section(ADW_ABOUT_WINDOW(aw), "C", people);
	adw_about_window_add_acknowledgement_section(ADW_ABOUT_WINDOW(aw), "A",
						     people);
	adw_about_window_add_legal_section(ADW_ABOUT_WINDOW(aw), "L", "(c)",
					   GTK_LICENSE_MIT_X11, "MIT");
	CHECK(g_strcmp0(adw_about_window_get_application_name(ADW_ABOUT_WINDOW(aw)),
			"Win") == 0);
	CHECK(g_strcmp0(adw_about_window_get_version(ADW_ABOUT_WINDOW(aw)), "2.0") == 0);
	CHECK(adw_about_window_get_developers(ADW_ABOUT_WINDOW(aw)) != NULL);
	destroy_window(aw);

	/* Shortcuts */
	AdwShortcutsItem *item = adw_shortcuts_item_new("Open", "<Control>o");
	CHECK(ADW_IS_SHORTCUTS_ITEM(item));
	CHECK(g_strcmp0(adw_shortcuts_item_get_title(item), "Open") == 0);
	CHECK(g_strcmp0(adw_shortcuts_item_get_accelerator(item), "<Control>o") == 0);
	adw_shortcuts_item_set_subtitle(item, "Open a file");
	adw_shortcuts_item_set_action_name(item, "win.open");
	adw_shortcuts_item_set_direction(item, GTK_TEXT_DIR_LTR);
	CHECK(g_strcmp0(adw_shortcuts_item_get_subtitle(item), "Open a file") == 0);
	CHECK(g_strcmp0(adw_shortcuts_item_get_action_name(item), "win.open") == 0);
	CHECK(adw_shortcuts_item_get_direction(item) == GTK_TEXT_DIR_LTR);
	AdwShortcutsItem *item2 = adw_shortcuts_item_new_from_action("Quit",
								     "app.quit");
	CHECK(g_strcmp0(adw_shortcuts_item_get_action_name(item2), "app.quit") == 0);
	AdwShortcutsSection *section = adw_shortcuts_section_new("General");
	CHECK(G_IS_LIST_MODEL(section));
	adw_shortcuts_section_set_title(section, "Section");
	CHECK(g_strcmp0(adw_shortcuts_section_get_title(section), "Section") == 0);
	adw_shortcuts_section_add(section, item);
	adw_shortcuts_section_add(section, item2);
	CHECK(g_list_model_get_n_items(G_LIST_MODEL(section)) == 2);
	CHECK(g_list_model_get_item_type(G_LIST_MODEL(section)) ==
	      ADW_TYPE_SHORTCUTS_ITEM);
	gpointer it = g_list_model_get_item(G_LIST_MODEL(section), 0);
	CHECK(it != NULL);
	if (it) {
		CHECK(g_strcmp0(adw_shortcuts_item_get_title(it), "Open") == 0);
		g_object_unref(it);
	}
	AdwDialog *sd = adw_shortcuts_dialog_new();
	CHECK(ADW_IS_SHORTCUTS_DIALOG(sd));
	adw_shortcuts_dialog_add(ADW_SHORTCUTS_DIALOG(sd), section);
	AdwShortcutsItem *item3 = adw_shortcuts_item_new("New", "<Control>n");
	adw_shortcuts_section_add(section, item3);
	CHECK(g_list_model_get_n_items(G_LIST_MODEL(section)) == 3);
	destroy_widget(GTK_WIDGET(sd));
}

static int toast_dismissed;
static int toast_button_clicked;
static void on_toast_dismissed(AdwToast *t, gpointer data)
{
	(void)t; (void)data;
	toast_dismissed++;
}
static void on_toast_button_clicked(AdwToast *t, gpointer data)
{
	(void)t; (void)data;
	toast_button_clicked++;
}

static void test_toasts(void)
{
	AdwToast *toast = adw_toast_new("Hello");
	CHECK(ADW_IS_TOAST(toast));
	CHECK(g_strcmp0(adw_toast_get_title(toast), "Hello") == 0);
	adw_toast_set_title(toast, "Title");
	CHECK(g_strcmp0(adw_toast_get_title(toast), "Title") == 0);
	adw_toast_set_button_label(toast, "Undo");
	CHECK(g_strcmp0(adw_toast_get_button_label(toast), "Undo") == 0);
	adw_toast_set_action_name(toast, "win.undo");
	CHECK(g_strcmp0(adw_toast_get_action_name(toast), "win.undo") == 0);
	GVariant *v = g_variant_ref_sink(g_variant_new_int32(3));
	adw_toast_set_action_target_value(toast, v);
	GVariant *got = adw_toast_get_action_target_value(toast);
	CHECK(got != NULL && g_variant_get_int32(got) == 3);
	g_variant_unref(v);
	adw_toast_set_priority(toast, ADW_TOAST_PRIORITY_HIGH);
	CHECK(adw_toast_get_priority(toast) == ADW_TOAST_PRIORITY_HIGH);
	adw_toast_set_timeout(toast, 2);
	CHECK(adw_toast_get_timeout(toast) == 2);
	adw_toast_set_use_markup(toast, FALSE);
	CHECK(!adw_toast_get_use_markup(toast));
	GtkWidget *custom = gtk_label_new("Custom");
	g_object_ref_sink(custom);
	adw_toast_set_custom_title(toast, custom);
	CHECK(adw_toast_get_custom_title(toast) == custom);
	g_object_unref(toast);
	g_object_unref(custom);
	AdwToast *fmt = adw_toast_new_format("Value %d", 4);
	CHECK(g_strcmp0(adw_toast_get_title(fmt), "Value 4") == 0);
	g_object_unref(fmt);
	CHECK(g_signal_lookup("dismissed", ADW_TYPE_TOAST) != 0);
	CHECK(g_signal_lookup("button-clicked", ADW_TYPE_TOAST) != 0);

	GtkWidget *overlay = adw_toast_overlay_new();
	CHECK(ADW_IS_TOAST_OVERLAY(overlay));
	GtkWidget *child = gtk_label_new("content");
	adw_toast_overlay_set_child(ADW_TOAST_OVERLAY(overlay), child);
	CHECK(adw_toast_overlay_get_child(ADW_TOAST_OVERLAY(overlay)) == child);
	adw_toast_overlay_dismiss_all(ADW_TOAST_OVERLAY(overlay));
	GtkWidget *window = gtk_window_new();
	gtk_window_set_default_size(GTK_WINDOW(window), 360, 180);
	gtk_window_set_child(GTK_WINDOW(window), overlay);
	gtk_window_present(GTK_WINDOW(window));
	run_loop(150);

	AdwToast *t = adw_toast_new("Toast");
	adw_toast_set_button_label(t, "Undo");
	adw_toast_set_timeout(t, 0);
	toast_dismissed = toast_button_clicked = 0;
	g_signal_connect(t, "dismissed", G_CALLBACK(on_toast_dismissed), NULL);
	g_signal_connect(t, "button-clicked", G_CALLBACK(on_toast_button_clicked), NULL);
	adw_toast_overlay_add_toast(ADW_TOAST_OVERLAY(overlay), t);
	run_loop(60);
	GtkWidget *button = find_button_label(overlay, "Undo");
	CHECK(button != NULL);
	if (button)
		gtk_widget_activate(button);
	run_until_flag(&toast_button_clicked, 1000);
	CHECK(toast_button_clicked == 1);
	run_until_flag(&toast_dismissed, 1000);
	CHECK(toast_dismissed >= 1);
	/* Queued toast then dismiss_all. */
	AdwToast *t2 = adw_toast_new("Second");
	AdwToast *t3 = adw_toast_new("Third");
	adw_toast_set_timeout(t2, 0);
	adw_toast_set_timeout(t3, 0);
	adw_toast_overlay_add_toast(ADW_TOAST_OVERLAY(overlay), t2);
	adw_toast_overlay_add_toast(ADW_TOAST_OVERLAY(overlay), t3);
	adw_toast_overlay_dismiss_all(ADW_TOAST_OVERLAY(overlay));
	run_loop(30);
	destroy_window(window);
}

static int anim_cb_calls;
static int anim_target_destroyed;
static void on_anim_cb(double value, gpointer data)
{
	(void)data;
	(void)value;
	anim_cb_calls++;
}
static void on_anim_destroy(gpointer data)
{
	int *count = data;
	(*count)++;
}

static void test_animations(void)
{
	GtkWidget *label = gtk_label_new("widget");
	g_object_ref_sink(label);
	anim_cb_calls = 0;
	AdwAnimationTarget *cb = adw_callback_animation_target_new(
		on_anim_cb, &anim_target_destroyed, on_anim_destroy);
	CHECK(cb != NULL);
	anim_target_destroyed = 0;
	AdwAnimation *ta = adw_timed_animation_new(label, 10.0, 20.0, 100, cb);
	CHECK(ta != NULL);
	CHECK(ADW_IS_ANIMATION(ta));
	CHECK(ADW_IS_TIMED_ANIMATION(ta));
	CHECK(adw_animation_get_widget(ta) == label);
	CHECK(adw_animation_get_target(ta) == cb);
	CHECK(adw_timed_animation_get_value_from(ADW_TIMED_ANIMATION(ta)) == 10.0);
	CHECK(adw_timed_animation_get_value_to(ADW_TIMED_ANIMATION(ta)) == 20.0);
	CHECK(adw_timed_animation_get_duration(ADW_TIMED_ANIMATION(ta)) == 100);
	CHECK(adw_timed_animation_get_easing(ADW_TIMED_ANIMATION(ta)) ==
	      ADW_EASE_OUT_CUBIC);
	CHECK(adw_timed_animation_get_repeat_count(ADW_TIMED_ANIMATION(ta)) == 1);
	CHECK(!adw_timed_animation_get_reverse(ADW_TIMED_ANIMATION(ta)));
	CHECK(!adw_timed_animation_get_alternate(ADW_TIMED_ANIMATION(ta)));
	adw_timed_animation_set_value_from(ADW_TIMED_ANIMATION(ta), 1.0);
	adw_timed_animation_set_value_to(ADW_TIMED_ANIMATION(ta), 2.0);
	adw_timed_animation_set_duration(ADW_TIMED_ANIMATION(ta), 200);
	adw_timed_animation_set_easing(ADW_TIMED_ANIMATION(ta), ADW_LINEAR);
	adw_timed_animation_set_repeat_count(ADW_TIMED_ANIMATION(ta), 2);
	adw_timed_animation_set_reverse(ADW_TIMED_ANIMATION(ta), TRUE);
	adw_timed_animation_set_alternate(ADW_TIMED_ANIMATION(ta), TRUE);
	CHECK(adw_timed_animation_get_value_from(ADW_TIMED_ANIMATION(ta)) == 1.0);
	CHECK(adw_timed_animation_get_value_to(ADW_TIMED_ANIMATION(ta)) == 2.0);
	CHECK(adw_timed_animation_get_duration(ADW_TIMED_ANIMATION(ta)) == 200);
	CHECK(adw_timed_animation_get_easing(ADW_TIMED_ANIMATION(ta)) == ADW_LINEAR);
	CHECK(adw_timed_animation_get_repeat_count(ADW_TIMED_ANIMATION(ta)) == 2);
	CHECK(adw_timed_animation_get_reverse(ADW_TIMED_ANIMATION(ta)));
	CHECK(adw_timed_animation_get_alternate(ADW_TIMED_ANIMATION(ta)));
	adw_timed_animation_set_reverse(ADW_TIMED_ANIMATION(ta), FALSE);
	adw_timed_animation_set_alternate(ADW_TIMED_ANIMATION(ta), FALSE);
	adw_timed_animation_set_repeat_count(ADW_TIMED_ANIMATION(ta), 1);
	adw_animation_skip(ta);
	CHECK(adw_animation_get_state(ta) == ADW_ANIMATION_FINISHED);
	CHECK(adw_animation_get_value(ta) == 2.0);
	CHECK(anim_cb_calls >= 1);
	adw_animation_reset(ta);
	CHECK(adw_animation_get_state(ta) == ADW_ANIMATION_IDLE);
	CHECK(adw_animation_get_value(ta) == 1.0);
	adw_animation_set_follow_enable_animations_setting(ta, FALSE);
	CHECK(!adw_animation_get_follow_enable_animations_setting(ta));
	adw_animation_set_follow_enable_animations_setting(ta, TRUE);
	CHECK(adw_animation_get_follow_enable_animations_setting(ta));
	CHECK(g_signal_lookup("done", ADW_TYPE_ANIMATION) != 0);
	g_object_unref(ta);
	CHECK(anim_target_destroyed == 1);

	/* Property target */
	GtkAdjustment *adj = gtk_adjustment_new(0.0, 0.0, 100.0, 1.0, 10.0, 0.0);
	AdwAnimationTarget *pt = adw_property_animation_target_new(G_OBJECT(adj),
								   "value");
	CHECK(ADW_IS_PROPERTY_ANIMATION_TARGET(pt));
	CHECK(adw_property_animation_target_get_object(
		      ADW_PROPERTY_ANIMATION_TARGET(pt)) == G_OBJECT(adj));
	CHECK(adw_property_animation_target_get_pspec(
		      ADW_PROPERTY_ANIMATION_TARGET(pt)) != NULL);
	AdwAnimation *pa = adw_timed_animation_new(label, 0.0, 75.0, 100, pt);
	adw_animation_skip(pa);
	CHECK(gtk_adjustment_get_value(adj) == 75.0);
	g_object_unref(pa);
	g_object_unref(adj);

	AdwAnimationTarget *nt = adw_none_animation_target_new();
	CHECK(ADW_IS_NONE_ANIMATION_TARGET(nt));
	g_object_unref(nt);

	/* Spring animation */
	AdwSpringParams *params = adw_spring_params_new(0.5, 1.0, 100.0);
	AdwAnimationTarget *st = adw_callback_animation_target_new(
		on_anim_cb, NULL, NULL);
	AdwSpringAnimation *sa = ADW_SPRING_ANIMATION(adw_spring_animation_new(
		label, 0.0, 100.0, params, st));
	CHECK(sa != NULL);
	CHECK(ADW_IS_SPRING_ANIMATION(sa));
	CHECK(adw_spring_animation_get_spring_params(sa) == params);
	CHECK(adw_spring_animation_get_value_from(sa) == 0.0);
	CHECK(adw_spring_animation_get_value_to(sa) == 100.0);
	CHECK(adw_spring_animation_get_initial_velocity(sa) == 0.0);
	CHECK_NEAR(adw_spring_animation_get_epsilon(sa), 0.001, 1e-9);
	CHECK(!adw_spring_animation_get_clamp(sa));
	CHECK_NEAR(adw_spring_animation_calculate_value(sa, 0), 0.0, 1e-3);
	CHECK_NEAR(adw_spring_animation_calculate_value(sa, 100), 34.03, 0.5);
	CHECK_NEAR(adw_spring_animation_calculate_value(sa, 1000), 100.0, 1.0);
	CHECK_NEAR(adw_spring_animation_calculate_velocity(sa, 100), 533.5, 5.0);
	guint est = adw_spring_animation_get_estimated_duration(sa);
	CHECK(est >= 1300 && est <= 1500);
	adw_spring_animation_set_clamp(sa, TRUE);
	CHECK(adw_spring_animation_get_clamp(sa));
	CHECK_NEAR(adw_spring_animation_calculate_value(sa, 300), 112.435, 0.5);
	adw_spring_animation_set_initial_velocity(sa, 50.0);
	CHECK(adw_spring_animation_get_initial_velocity(sa) == 50.0);
	adw_spring_animation_set_epsilon(sa, 0.01);
	CHECK_NEAR(adw_spring_animation_get_epsilon(sa), 0.01, 1e-9);
	adw_spring_animation_set_value_from(sa, 1.0);
	adw_spring_animation_set_value_to(sa, 5.0);
	CHECK(adw_spring_animation_get_value_from(sa) == 1.0);
	CHECK(adw_spring_animation_get_value_to(sa) == 5.0);
	adw_animation_skip(ADW_ANIMATION(sa));
	CHECK(adw_animation_get_state(ADW_ANIMATION(sa)) == ADW_ANIMATION_FINISHED);
	CHECK(adw_animation_get_value(ADW_ANIMATION(sa)) == 5.0);
	adw_animation_reset(ADW_ANIMATION(sa));
	CHECK(adw_animation_get_state(ADW_ANIMATION(sa)) == ADW_ANIMATION_IDLE);
	g_object_unref(sa);
	destroy_widget(label);
}

int main(void)
{
	if (!gtk_init_check())
		return 77;
	adw_init();
	CHECK(adw_is_initialized());
	test_enums_and_easing();
	test_action_row();
	test_entry_and_rows();
	test_combo_and_expander();
	test_preferences();
	test_dialogs();
	test_window_dialogs();
	test_alert_dialog();
	test_message_dialog();
	test_about_and_shortcuts();
	test_toasts();
	test_animations();
	if (failures) {
		fprintf(stderr, "%d failure(s)\n", failures);
		return 1;
	}
	return 0;
}
