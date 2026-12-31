/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * Behavioral tests for Adwaita preference rows, groups, pages and dialogs.
 * Links public libadwaita-1 + libgtk-4 and uses headless input hooks.
 */
#include <adwaita.h>
#include <gtk/gtk.h>
#include <gdk/gdkheadless.h>

#include <math.h>
#include <stdio.h>
#include <string.h>

static int failures;

static void count_closed(gpointer data)
{
	(*(int *)data)++;
}
#define CHECK(cond) \
	do { \
		if (!(cond)) { \
			fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
			failures++; \
		} \
	} while (0)

#define KEY_Return 0xff0d
#define KEY_Escape 0xff1b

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

static void sync_display(void)
{
	gdk_display_sync(gdk_display_get_default());
}

static GtkWidget *present_window(GtkWidget *child, int w, int h, GdkSurface **out)
{
	GtkWidget *window = gtk_window_new();
	gtk_window_set_default_size(GTK_WINDOW(window), w, h);
	if (child)
		gtk_window_set_child(GTK_WINDOW(window), child);
	gtk_window_present(GTK_WINDOW(window));
	GdkSurface *surface = gtk_native_get_surface(GTK_NATIVE(window));
	sync_display();
	if (out)
		*out = surface;
	return window;
}

static void inject_click(GdkSurface *surface, double x, double y)
{
	gdk_headless_inject_pointer_motion(surface, x, y);
	gdk_headless_inject_pointer_button(surface, 1, TRUE);
	gdk_headless_inject_pointer_button(surface, 1, FALSE);
	sync_display();
}

static void inject_key(GdkSurface *surface, guint keyval)
{
	gdk_headless_inject_key(surface, TRUE, keyval);
	gdk_headless_inject_key(surface, FALSE, keyval);
	sync_display();
}

static GtkWidget *find_class_rec(GtkWidget *widget, const char *cls, int *remaining)
{
	if (gtk_widget_has_css_class(widget, cls)) {
		if (*remaining == 0)
			return widget;
		(*remaining)--;
	}
	for (GtkWidget *c = gtk_widget_get_first_child(widget); c;
	     c = gtk_widget_get_next_sibling(c)) {
		GtkWidget *r = find_class_rec(c, cls, remaining);
		if (r)
			return r;
	}
	return NULL;
}
static GtkWidget *find_class(GtkWidget *root, const char *cls)
{
	int n = 0;
	return find_class_rec(root, cls, &n);
}
static GtkWidget *find_type_rec(GtkWidget *widget, GType type, int *remaining)
{
	if (G_TYPE_CHECK_INSTANCE_TYPE(widget, type)) {
		if (*remaining == 0)
			return widget;
		(*remaining)--;
	}
	for (GtkWidget *c = gtk_widget_get_first_child(widget); c;
	     c = gtk_widget_get_next_sibling(c)) {
		GtkWidget *r = find_type_rec(c, type, remaining);
		if (r)
			return r;
	}
	return NULL;
}
static GtkWidget *find_type(GtkWidget *root, GType type)
{
	int n = 0;
	return find_type_rec(root, type, &n);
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

static void get_bounds(GtkWidget *widget, GtkWidget *target, float *x, float *y,
		       float *w, float *h);

static void test_boxed_list_rounding(void)
{
	GtkWidget *group = adw_preferences_group_new();
	adw_preferences_group_set_title(ADW_PREFERENCES_GROUP(group), "Planned actions");
	const char *titles[] = { "Install ZIP package", "Install boot / recovery image",
				 "Package signature verification" };
	for (int i = 0; i < 3; i++) {
		GtkWidget *row = adw_action_row_new();
		adw_preferences_row_set_title(ADW_PREFERENCES_ROW(row), titles[i]);
		adw_action_row_set_subtitle(ADW_ACTION_ROW(row), "Disabled");
		gtk_widget_set_sensitive(row, FALSE);
		adw_preferences_group_add(ADW_PREFERENCES_GROUP(group), row);
	}
	gtk_widget_set_margin_start(group, 18);
	gtk_widget_set_margin_end(group, 18);
	gtk_widget_set_margin_top(group, 18);
	gtk_widget_set_margin_bottom(group, 18);
	GdkSurface *surface = NULL;
	GtkWidget *window = present_window(group, 360, 320, &surface);
	CHECK(surface != NULL);
	GtkWidget *listbox = find_class(group, "boxed-list");
	CHECK(listbox != NULL);
	float x, y, w, h;
	get_bounds(listbox, window, &x, &y, &w, &h);
	int lx = (int)lroundf(x), ly = (int)lroundf(y);
	int lw = (int)lroundf(w), lh = (int)lroundf(h);
	CHECK(lx >= 18 && lw > 100 && lh > 100);
	CHECK(lx + lw <= 360 - 18);
	guint32 pagebg = pixel_at(surface, 2, ly + lh / 2);
	guint32 card = pixel_at(surface, lx + lw - 5, ly + lh / 2);
	CHECK(card != pagebg);
	/* All four rounded corners show the page background outside the card. */
	CHECK(pixel_at(surface, lx, ly) == pagebg);
	CHECK(pixel_at(surface, lx + lw - 1, ly) == pagebg);
	CHECK(pixel_at(surface, lx, ly + lh - 1) == pagebg);
	CHECK(pixel_at(surface, lx + lw - 1, ly + lh - 1) == pagebg);
	/* And the card fill inside the corner arcs. */
	CHECK(pixel_at(surface, lx + 6, ly + 6) == card);
	CHECK(pixel_at(surface, lx + lw - 7, ly + 6) == card);
	CHECK(pixel_at(surface, lx + 6, ly + lh - 7) == card);
	CHECK(pixel_at(surface, lx + lw - 7, ly + lh - 7) == card);
	CHECK(pixel_at(surface, lx + lw - 3, ly + lh / 2) == card);
	CHECK(pixel_at(surface, 354, ly + lh / 2) == pagebg);
	CHECK(pixel_at(surface, 356, ly + lh / 2) == pagebg);
	destroy_window(window);
}

static void get_bounds(GtkWidget *widget, GtkWidget *target, float *x, float *y,
		       float *w, float *h)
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

/* ================================================================== */
/* ActionRow                                                          */
/* ================================================================== */

static int row_activated, prefix_clicked, suffix_clicked, target_clicked;

static void on_row_activated(AdwActionRow *row, gpointer data)
{
	(void)row; (void)data;
	row_activated++;
}
static void on_prefix_clicked(GtkButton *b, gpointer d) { (void)b; (void)d; prefix_clicked++; }
static void on_suffix_clicked(GtkButton *b, gpointer d) { (void)b; (void)d; suffix_clicked++; }
static void on_target_clicked(GtkButton *b, gpointer d) { (void)b; (void)d; target_clicked++; }

static void test_action_row(void)
{
	GtkWidget *row = adw_action_row_new();
	CHECK(ADW_IS_ACTION_ROW(row));
	CHECK(g_strcmp0(gtk_widget_get_css_name(row), "row") == 0);
	CHECK(gtk_widget_has_css_class(row, "action-row"));
	adw_preferences_row_set_title(ADW_PREFERENCES_ROW(row), "<b>Title</b>");
	adw_action_row_set_subtitle(ADW_ACTION_ROW(row), "<i>Sub</i>");
	CHECK(g_strcmp0(adw_action_row_get_subtitle(ADW_ACTION_ROW(row)), "<i>Sub</i>") == 0);
	GtkWidget *title = find_class(row, "title");
	GtkWidget *subtitle = find_class(row, "subtitle");
	CHECK(title != NULL && subtitle != NULL);
	CHECK(g_strcmp0(gtk_inscription_get_text(GTK_INSCRIPTION(title)), "Title") == 0);
	adw_preferences_row_set_use_underline(ADW_PREFERENCES_ROW(row), TRUE);
	CHECK(gtk_inscription_get_use_underline(GTK_INSCRIPTION(title)));
	adw_preferences_row_set_use_underline(ADW_PREFERENCES_ROW(row), FALSE);
	CHECK(!gtk_inscription_get_use_underline(GTK_INSCRIPTION(title)));
	CHECK(g_strcmp0(gtk_inscription_get_text(GTK_INSCRIPTION(subtitle)), "Sub") == 0);
	adw_preferences_row_set_use_markup(ADW_PREFERENCES_ROW(row), FALSE);
	CHECK(g_strcmp0(gtk_inscription_get_text(GTK_INSCRIPTION(title)), "<b>Title</b>") == 0);
	adw_preferences_row_set_use_markup(ADW_PREFERENCES_ROW(row), TRUE);

	GtkWidget *prefix = gtk_button_new_with_label("P");
	g_object_ref_sink(prefix);
	gtk_widget_set_size_request(prefix, 32, -1);
	g_signal_connect(prefix, "clicked", G_CALLBACK(on_prefix_clicked), NULL);
	GtkWidget *suffix = gtk_button_new_with_label("S");
	g_object_ref_sink(suffix);
	gtk_widget_set_size_request(suffix, 32, -1);
	g_signal_connect(suffix, "clicked", G_CALLBACK(on_suffix_clicked), NULL);
	adw_action_row_add_prefix(ADW_ACTION_ROW(row), prefix);
	adw_action_row_add_suffix(ADW_ACTION_ROW(row), suffix);
	CHECK(gtk_widget_get_parent(prefix) != NULL);
	CHECK(gtk_widget_get_parent(suffix) != NULL);

	GtkWidget *target = gtk_button_new_with_label("T");
	g_signal_connect(target, "clicked", G_CALLBACK(on_target_clicked), NULL);
	adw_action_row_add_suffix(ADW_ACTION_ROW(row), target);
	adw_action_row_set_activatable_widget(ADW_ACTION_ROW(row), target);
	CHECK(adw_action_row_get_activatable_widget(ADW_ACTION_ROW(row)) == target);
	g_signal_connect(row, "activated", G_CALLBACK(on_row_activated), NULL);

	GdkSurface *surface = NULL;
	GtkWidget *window = present_window(row, 320, 80, &surface);
	sync_display();
	float rx, ry, rw, rh, px, py, pw, ph, sx, sy, sw, sh, tx, ty, tw, th;
	get_bounds(row, window, &rx, &ry, &rw, &rh);
	get_bounds(prefix, row, &px, &py, &pw, &ph);
	get_bounds(suffix, row, &sx, &sy, &sw, &sh);
	get_bounds(title, row, &tx, &ty, &tw, &th);
	CHECK(rw > 200.0f);
	CHECK(px < tx);
	CHECK(sx > tx);
	CHECK(sw > 0.0f);

	row_activated = prefix_clicked = suffix_clicked = target_clicked = 0;
	/* Click title area -> row activation and activatable widget. */
	inject_click(surface, rx + rw * 0.5f, ry + rh * 0.5f);
	CHECK(row_activated == 1);
	CHECK(target_clicked == 1);
	CHECK(prefix_clicked == 0);

	/* Click prefix button -> only the button handles it. */
	inject_click(surface, rx + px + pw * 0.5f, ry + py + ph * 0.5f);
	CHECK(prefix_clicked == 1);
	CHECK(row_activated == 1);
	/* Click suffix button (not activatable target? target is last button; click S). */
	inject_click(surface, rx + sx + sw * 0.5f, ry + sy + sh * 0.5f);
	CHECK(suffix_clicked == 1);
	CHECK(row_activated == 1);

	/* Keyboard activation. */
	gtk_widget_grab_focus(row);
	sync_display();
	inject_key(surface, KEY_Return);
	CHECK(row_activated == 2);
	CHECK(target_clicked == 2);

	/* Remove prefix/suffix. */
	adw_action_row_remove(ADW_ACTION_ROW(row), prefix);
	CHECK(gtk_widget_get_parent(prefix) == NULL);
	adw_action_row_remove(ADW_ACTION_ROW(row), suffix);
	CHECK(gtk_widget_get_parent(suffix) == NULL);
	g_object_unref(prefix);
	g_object_unref(suffix);
	destroy_window(window);
}

/* ================================================================== */
/* EntryRow + PasswordEntryRow                                        */
/* ================================================================== */

static int entry_apply_count, entry_activated_count;

static void on_entry_apply(AdwEntryRow *row, gpointer data)
{
	(void)row; (void)data;
	entry_apply_count++;
}
static void on_entry_activated(AdwEntryRow *row, gpointer data)
{
	(void)row; (void)data;
	entry_activated_count++;
}

static void test_entry_row(void)
{
	GtkWidget *row = adw_entry_row_new();
	CHECK(ADW_IS_ENTRY_ROW(row));
	CHECK(GTK_IS_EDITABLE(row));
	CHECK(ADW_IS_PREFERENCES_ROW(row));
	CHECK(gtk_widget_has_css_class(row, "entry-row"));
	adw_preferences_row_set_title(ADW_PREFERENCES_ROW(row), "Name");
	GtkWidget *title = find_class(row, "entry-row-title");
	CHECK(title != NULL);
	CHECK(g_strcmp0(gtk_label_get_text(GTK_LABEL(title)), "Name") == 0);
	CHECK(gtk_widget_get_visible(title));
	GtkWidget *entry = find_type(row, GTK_TYPE_ENTRY);
	CHECK(entry != NULL);
	CHECK(gtk_editable_get_text(GTK_EDITABLE(row))[0] == '\0');

	gtk_editable_set_text(GTK_EDITABLE(row), "hello");
	CHECK(g_strcmp0(gtk_editable_get_text(GTK_EDITABLE(row)), "hello") == 0);
	CHECK(g_strcmp0(gtk_entry_get_text(GTK_ENTRY(entry)), "hello") == 0);
	CHECK(adw_entry_row_get_text_length(ADW_ENTRY_ROW(row)) == 5);
	GValue v = G_VALUE_INIT;
	g_value_init(&v, G_TYPE_STRING);
	g_object_get_property(G_OBJECT(row), "text", &v);
	CHECK(g_strcmp0(g_value_get_string(&v), "hello") == 0);
	g_value_unset(&v);

	/* max length / input hints / purpose. */
	adw_entry_row_set_max_length(ADW_ENTRY_ROW(row), 3);
	CHECK(adw_entry_row_get_max_length(ADW_ENTRY_ROW(row)) == 3);
	gtk_editable_set_text(GTK_EDITABLE(row), "abcdef");
	CHECK(adw_entry_row_get_text_length(ADW_ENTRY_ROW(row)) <= 3);
	adw_entry_row_set_max_length(ADW_ENTRY_ROW(row), 0);
	adw_entry_row_set_input_purpose(ADW_ENTRY_ROW(row), GTK_INPUT_PURPOSE_EMAIL);
	CHECK(adw_entry_row_get_input_purpose(ADW_ENTRY_ROW(row)) == GTK_INPUT_PURPOSE_EMAIL);
	adw_entry_row_set_input_hints(ADW_ENTRY_ROW(row), GTK_INPUT_HINT_NO_EMOJI);
	CHECK(adw_entry_row_get_input_hints(ADW_ENTRY_ROW(row)) == GTK_INPUT_HINT_NO_EMOJI);
	adw_entry_row_set_enable_emoji_completion(ADW_ENTRY_ROW(row), TRUE);
	CHECK(adw_entry_row_get_enable_emoji_completion(ADW_ENTRY_ROW(row)));
	adw_entry_row_set_activates_default(ADW_ENTRY_ROW(row), TRUE);
	CHECK(adw_entry_row_get_activates_default(ADW_ENTRY_ROW(row)));

	/* Prefix / suffix + apply button. */
	GtkWidget *prefix = gtk_label_new("pre");
	g_object_ref_sink(prefix);
	GtkWidget *suffix = gtk_button_new_with_label("suf");
	g_object_ref_sink(suffix);
	adw_entry_row_add_prefix(ADW_ENTRY_ROW(row), prefix);
	adw_entry_row_add_suffix(ADW_ENTRY_ROW(row), suffix);
	CHECK(gtk_widget_get_parent(prefix) != NULL);
	CHECK(gtk_widget_get_parent(suffix) != NULL);

	g_signal_connect(row, "apply", G_CALLBACK(on_entry_apply), NULL);
	g_signal_connect(row, "entry-activated", G_CALLBACK(on_entry_activated), NULL);
	adw_entry_row_set_show_apply_button(ADW_ENTRY_ROW(row), TRUE);
	CHECK(adw_entry_row_get_show_apply_button(ADW_ENTRY_ROW(row)));
	GtkWidget *apply = find_class(row, "apply-button");
	CHECK(apply != NULL);
	gtk_editable_set_text(GTK_EDITABLE(row), "value");
	CHECK(gtk_widget_get_visible(apply));
	entry_apply_count = entry_activated_count = 0;
	gtk_button_clicked(GTK_BUTTON(apply));
	CHECK(entry_apply_count == 1);

	GdkSurface *surface = NULL;
	GtkWidget *window = present_window(row, 320, 100, &surface);
	gtk_widget_grab_focus(entry);
	sync_display();
	inject_key(surface, KEY_Return);
	CHECK(entry_apply_count == 2);
	CHECK(entry_activated_count == 0);
	adw_entry_row_set_show_apply_button(ADW_ENTRY_ROW(row), FALSE);
	inject_key(surface, KEY_Return);
	CHECK(entry_activated_count == 1);

	/* Clicking the row focuses the entry. */
	gtk_window_set_focus(GTK_WINDOW(window), NULL);
	float rx, ry, rw, rh;
	get_bounds(row, window, &rx, &ry, &rw, &rh);
	gtk_window_set_focus(GTK_WINDOW(window), GTK_WIDGET(window));
	sync_display();
	inject_click(surface, rx + 3.0f, ry + rh * 0.5f);
	CHECK(gtk_window_get_focus(GTK_WINDOW(window)) == entry);
	CHECK(adw_entry_row_grab_focus_without_selecting(ADW_ENTRY_ROW(row)));

	adw_entry_row_remove(ADW_ENTRY_ROW(row), prefix);
	adw_entry_row_remove(ADW_ENTRY_ROW(row), suffix);
	CHECK(gtk_widget_get_parent(prefix) == NULL);
	CHECK(gtk_widget_get_parent(suffix) == NULL);
	g_object_unref(prefix);
	g_object_unref(suffix);
	destroy_window(window);

	/* Password row. */
	GtkWidget *prow = adw_password_entry_row_new();
	CHECK(ADW_IS_PASSWORD_ENTRY_ROW(prow));
	CHECK(ADW_IS_ENTRY_ROW(prow));
	CHECK(gtk_widget_has_css_class(prow, "password-entry-row"));
	GtkWidget *pentry = find_type(prow, GTK_TYPE_ENTRY);
	CHECK(pentry != NULL);
	CHECK(!gtk_entry_get_visibility(GTK_ENTRY(pentry)));
	GtkWidget *toggle = find_class(prow, "password-visibility-button");
	CHECK(toggle != NULL);
	gtk_button_clicked(GTK_BUTTON(toggle));
	CHECK(gtk_entry_get_visibility(GTK_ENTRY(pentry)));
	gtk_button_clicked(GTK_BUTTON(toggle));
	CHECK(!gtk_entry_get_visibility(GTK_ENTRY(pentry)));
	destroy_widget(prow);
}

/* ================================================================== */
/* SwitchRow, SpinRow, ComboRow                                       */
/* ================================================================== */

static void test_switch_row(void)
{
	GtkWidget *row = adw_switch_row_new();
	CHECK(ADW_IS_SWITCH_ROW(row));
	CHECK(ADW_IS_ACTION_ROW(row));
	CHECK(gtk_widget_has_css_class(row, "switch-row"));
	GtkWidget *sw = find_type(row, GTK_TYPE_SWITCH);
	CHECK(sw != NULL);
	CHECK(!adw_switch_row_get_active(ADW_SWITCH_ROW(row)));
	adw_switch_row_set_active(ADW_SWITCH_ROW(row), TRUE);
	CHECK(adw_switch_row_get_active(ADW_SWITCH_ROW(row)));
	CHECK(gtk_switch_get_active(GTK_SWITCH(sw)));

	GdkSurface *surface = NULL;
	GtkWidget *window = present_window(row, 320, 80, &surface);
	float rx, ry, rw, rh;
	get_bounds(row, window, &rx, &ry, &rw, &rh);
	float swx, swy, sww, swh;
	get_bounds(sw, row, &swx, &swy, &sww, &swh);
	/* Click title area of row -> toggles switch. */
	inject_click(surface, rx + 20.0f, ry + rh * 0.5f);
	CHECK(!adw_switch_row_get_active(ADW_SWITCH_ROW(row)));
	/* Click switch directly -> toggles once. */
	inject_click(surface, rx + swx + sww * 0.5f, ry + swy + swh * 0.5f);
	CHECK(adw_switch_row_get_active(ADW_SWITCH_ROW(row)));
	destroy_window(window);
}

static int spin_input_calls;
static gint on_spin_input(AdwSpinRow *row, gpointer new_value, gpointer data)
{
	(void)row; (void)data;
	spin_input_calls++;
	*(double *)new_value = 7.25;
	return TRUE;
}

static void test_spin_row(void)
{
	GtkWidget *row = adw_spin_row_new_with_range(0.0, 10.0, 1.0);
	CHECK(ADW_IS_SPIN_ROW(row));
	CHECK(ADW_IS_ACTION_ROW(row));
	CHECK(GTK_IS_EDITABLE(row));
	CHECK(gtk_widget_has_css_class(row, "spin-row"));
	GtkAdjustment *adj = adw_spin_row_get_adjustment(ADW_SPIN_ROW(row));
	CHECK(adj != NULL);
	CHECK(gtk_adjustment_get_lower(adj) == 0.0);
	CHECK(gtk_adjustment_get_upper(adj) == 10.0);
	adw_spin_row_set_value(ADW_SPIN_ROW(row), 3.5);
	CHECK(adw_spin_row_get_value(ADW_SPIN_ROW(row)) == 3.5);
	adw_spin_row_set_digits(ADW_SPIN_ROW(row), 2);
	CHECK(adw_spin_row_get_digits(ADW_SPIN_ROW(row)) == 2);
	adw_spin_row_set_climb_rate(ADW_SPIN_ROW(row), 1.5);
	CHECK(adw_spin_row_get_climb_rate(ADW_SPIN_ROW(row)) == 1.5);
	adw_spin_row_set_numeric(ADW_SPIN_ROW(row), TRUE);
	CHECK(adw_spin_row_get_numeric(ADW_SPIN_ROW(row)));
	adw_spin_row_set_snap_to_ticks(ADW_SPIN_ROW(row), TRUE);
	CHECK(adw_spin_row_get_snap_to_ticks(ADW_SPIN_ROW(row)));
	adw_spin_row_set_snap_to_ticks(ADW_SPIN_ROW(row), FALSE);
	adw_spin_row_set_wrap(ADW_SPIN_ROW(row), TRUE);
	CHECK(adw_spin_row_get_wrap(ADW_SPIN_ROW(row)));
	adw_spin_row_set_update_policy(ADW_SPIN_ROW(row), GTK_UPDATE_IF_VALID);
	CHECK(adw_spin_row_get_update_policy(ADW_SPIN_ROW(row)) == GTK_UPDATE_IF_VALID);
	adw_spin_row_set_range(ADW_SPIN_ROW(row), 0.0, 20.0);
	CHECK(gtk_adjustment_get_upper(adj) == 20.0);

	g_signal_connect(row, "input", G_CALLBACK(on_spin_input), NULL);
	spin_input_calls = 0;
	GtkWidget *spin = find_type(row, GTK_TYPE_SPIN_BUTTON);
	CHECK(spin != NULL);
	gtk_editable_set_text(GTK_EDITABLE(spin), "4");
	spin_input_calls = 0;
	adw_spin_row_update(ADW_SPIN_ROW(row));
	CHECK(spin_input_calls == 1);
	CHECK(adw_spin_row_get_value(ADW_SPIN_ROW(row)) == 7.25);
	adw_spin_row_set_value(ADW_SPIN_ROW(row), 9.0);
	double before = adw_spin_row_get_value(ADW_SPIN_ROW(row));
	CHECK(before == 9.0);
	CHECK(g_signal_lookup("output", ADW_TYPE_SPIN_ROW) != 0);
	CHECK(g_signal_lookup("wrapped", ADW_TYPE_SPIN_ROW) != 0);
	destroy_widget(row);
}

static int combo_selected_notifies;
static void on_combo_notify(GObject *obj, GParamSpec *pspec, gpointer data)
{
	(void)obj; (void)data;
	if (g_strcmp0(pspec->name, "selected") == 0)
		combo_selected_notifies++;
}

static void test_combo_row(void)
{
	GtkWidget *row = adw_combo_row_new();
	CHECK(ADW_IS_COMBO_ROW(row));
	CHECK(ADW_IS_ACTION_ROW(row));
	CHECK(gtk_widget_has_css_class(row, "combo-row"));
	const char *strings[] = { "Alpha", "Beta", "Gamma", NULL };
	GtkStringList *model = gtk_string_list_new(strings);
	adw_combo_row_set_model(ADW_COMBO_ROW(row), G_LIST_MODEL(model));
	CHECK(adw_combo_row_get_model(ADW_COMBO_ROW(row)) == G_LIST_MODEL(model));
	CHECK(adw_combo_row_get_selected(ADW_COMBO_ROW(row)) == 0);
	GtkStringObject *item = adw_combo_row_get_selected_item(ADW_COMBO_ROW(row));
	CHECK(item != NULL);
	CHECK(g_strcmp0(gtk_string_object_get_string(item), "Alpha") == 0);
	g_signal_connect(row, "notify::selected", G_CALLBACK(on_combo_notify), NULL);
	combo_selected_notifies = 0;
	adw_combo_row_set_selected(ADW_COMBO_ROW(row), 1);
	CHECK(adw_combo_row_get_selected(ADW_COMBO_ROW(row)) == 1);
	item = adw_combo_row_get_selected_item(ADW_COMBO_ROW(row));
	CHECK(g_strcmp0(gtk_string_object_get_string(item), "Beta") == 0);
	CHECK(combo_selected_notifies >= 1);
	adw_combo_row_set_use_subtitle(ADW_COMBO_ROW(row), TRUE);
	CHECK(adw_combo_row_get_use_subtitle(ADW_COMBO_ROW(row)));
	adw_combo_row_set_enable_search(ADW_COMBO_ROW(row), TRUE);
	CHECK(adw_combo_row_get_enable_search(ADW_COMBO_ROW(row)));
	adw_combo_row_set_search_match_mode(ADW_COMBO_ROW(row),
					    GTK_STRING_FILTER_MATCH_MODE_SUBSTRING);
	CHECK(adw_combo_row_get_search_match_mode(ADW_COMBO_ROW(row)) ==
	      GTK_STRING_FILTER_MATCH_MODE_SUBSTRING);
	GtkDropDown *dd = GTK_DROP_DOWN(find_type(row, GTK_TYPE_DROP_DOWN));
	CHECK(dd != NULL);
	CHECK(gtk_drop_down_get_selected(dd) == 1);
	/* Model changes propagate. */
	gtk_string_list_append(model, "Delta");
	adw_combo_row_set_selected(ADW_COMBO_ROW(row), 3);
	item = adw_combo_row_get_selected_item(ADW_COMBO_ROW(row));
	CHECK(item != NULL);
	CHECK(g_strcmp0(gtk_string_object_get_string(item), "Delta") == 0);
	g_object_unref(model);
	destroy_widget(row);
}

/* ================================================================== */
/* ExpanderRow                                                        */
/* ================================================================== */

static void test_expander_row(void)
{
	GtkWidget *row = adw_expander_row_new();
	CHECK(ADW_IS_EXPANDER_ROW(row));
	CHECK(ADW_IS_PREFERENCES_ROW(row));
	CHECK(gtk_widget_has_css_class(row, "expander-row"));
	adw_preferences_row_set_title(ADW_PREFERENCES_ROW(row), "More");
	adw_expander_row_set_subtitle(ADW_EXPANDER_ROW(row), "Options");
	CHECK(g_strcmp0(adw_expander_row_get_subtitle(ADW_EXPANDER_ROW(row)), "Options") == 0);
	CHECK(adw_expander_row_get_enable_expansion(ADW_EXPANDER_ROW(row)));
	CHECK(!adw_expander_row_get_expanded(ADW_EXPANDER_ROW(row)));
	CHECK(!adw_expander_row_get_show_enable_switch(ADW_EXPANDER_ROW(row)));

	GtkWidget *prefix = gtk_label_new("pre");
	g_object_ref_sink(prefix);
	GtkWidget *suffix = gtk_label_new("suf");
	g_object_ref_sink(suffix);
	adw_expander_row_add_prefix(ADW_EXPANDER_ROW(row), prefix);
	adw_expander_row_add_suffix(ADW_EXPANDER_ROW(row), suffix);
	CHECK(gtk_widget_get_parent(prefix) != NULL);
	CHECK(gtk_widget_get_parent(suffix) != NULL);
	GtkWidget *child = adw_action_row_new();
	g_object_ref_sink(child);
	adw_preferences_row_set_title(ADW_PREFERENCES_ROW(child), "Child row");
	adw_expander_row_add_row(ADW_EXPANDER_ROW(row), child);
	CHECK(gtk_widget_get_parent(child) != NULL);

	int min0 = 0, nat0 = 0, min1 = 0, nat1 = 0;
	gtk_widget_measure(row, GTK_ORIENTATION_VERTICAL, 400, &min0, &nat0, NULL, NULL);
	adw_expander_row_set_expanded(ADW_EXPANDER_ROW(row), TRUE);
	CHECK(adw_expander_row_get_expanded(ADW_EXPANDER_ROW(row)));
	gtk_widget_measure(row, GTK_ORIENTATION_VERTICAL, 400, &min1, &nat1, NULL, NULL);
	CHECK(min1 > min0);
	gtk_widget_allocate(row, 400, nat1, -1, NULL);
	float cx, cy, cw, ch;
	get_bounds(child, row, &cx, &cy, &cw, &ch);
	CHECK(cw > 0.0f && ch > 0.0f);

	/* Arrow toggles. */
	GtkWidget *arrow = find_class(row, "expander-row-arrow");
	CHECK(arrow != NULL);
	gtk_button_clicked(GTK_BUTTON(arrow));
	CHECK(!adw_expander_row_get_expanded(ADW_EXPANDER_ROW(row)));
	gtk_button_clicked(GTK_BUTTON(arrow));
	CHECK(adw_expander_row_get_expanded(ADW_EXPANDER_ROW(row)));

	/* Enable switch. */
	adw_expander_row_set_show_enable_switch(ADW_EXPANDER_ROW(row), TRUE);
	CHECK(adw_expander_row_get_show_enable_switch(ADW_EXPANDER_ROW(row)));
	GtkWidget *sw = find_type(row, GTK_TYPE_SWITCH);
	CHECK(sw != NULL);
	CHECK(gtk_widget_get_visible(sw));
	CHECK(gtk_switch_get_active(GTK_SWITCH(sw)));
	gtk_switch_set_active(GTK_SWITCH(sw), FALSE);
	CHECK(!adw_expander_row_get_enable_expansion(ADW_EXPANDER_ROW(row)));
	CHECK(!adw_expander_row_get_expanded(ADW_EXPANDER_ROW(row)));
	gtk_button_clicked(GTK_BUTTON(arrow));
	CHECK(!adw_expander_row_get_expanded(ADW_EXPANDER_ROW(row)));
	gtk_switch_set_active(GTK_SWITCH(sw), TRUE);
	CHECK(adw_expander_row_get_enable_expansion(ADW_EXPANDER_ROW(row)));

	adw_expander_row_remove(ADW_EXPANDER_ROW(row), prefix);
	adw_expander_row_remove(ADW_EXPANDER_ROW(row), suffix);
	adw_expander_row_remove(ADW_EXPANDER_ROW(row), child);
	CHECK(gtk_widget_get_parent(prefix) == NULL);
	CHECK(gtk_widget_get_parent(child) == NULL);
	g_object_unref(prefix);
	g_object_unref(suffix);
	g_object_unref(child);
	destroy_widget(row);
}

/* ================================================================== */
/* PreferencesGroup / Page / Dialog                                   */
/* ================================================================== */

static GtkWidget *bind_create_row(gpointer item, gpointer user_data)
{
	(void)user_data;
	GtkWidget *row = adw_action_row_new();
	adw_preferences_row_set_title(ADW_PREFERENCES_ROW(row),
				      gtk_string_object_get_string(
					      GTK_STRING_OBJECT(item)));
	return row;
}

static void test_preferences_group_page(void)
{
	GtkWidget *group = adw_preferences_group_new();
	CHECK(ADW_IS_PREFERENCES_GROUP(group));
	adw_preferences_group_set_title(ADW_PREFERENCES_GROUP(group), "General");
	adw_preferences_group_set_description(ADW_PREFERENCES_GROUP(group), "Desc");
	CHECK(g_strcmp0(adw_preferences_group_get_title(ADW_PREFERENCES_GROUP(group)),
			"General") == 0);
	CHECK(g_strcmp0(adw_preferences_group_get_description(
				ADW_PREFERENCES_GROUP(group)), "Desc") == 0);
	GtkWidget *suffix = gtk_button_new_with_label("i");
	adw_preferences_group_set_header_suffix(ADW_PREFERENCES_GROUP(group), suffix);
	CHECK(adw_preferences_group_get_header_suffix(ADW_PREFERENCES_GROUP(group)) ==
	      suffix);
	CHECK(gtk_widget_get_parent(suffix) != NULL);

	GtkWidget *r1 = adw_action_row_new();
	adw_preferences_row_set_title(ADW_PREFERENCES_ROW(r1), "One");
	GtkWidget *r2 = adw_action_row_new();
	adw_preferences_row_set_title(ADW_PREFERENCES_ROW(r2), "Two");
	adw_preferences_group_add(ADW_PREFERENCES_GROUP(group), r1);
	adw_preferences_group_add(ADW_PREFERENCES_GROUP(group), r2);
	CHECK(adw_preferences_group_get_row(ADW_PREFERENCES_GROUP(group), 0) == r1);
	CHECK(adw_preferences_group_get_row(ADW_PREFERENCES_GROUP(group), 1) == r2);
	CHECK(adw_preferences_group_get_row(ADW_PREFERENCES_GROUP(group), 2) == NULL);
	GtkWidget *listbox = find_class(group, "boxed-list");
	CHECK(listbox != NULL);
	CHECK(gtk_widget_get_parent(r1) == listbox);
	gtk_widget_allocate(group, 360, 400, -1, NULL);
	float x1, y1, w1, h1, x2, y2, w2, h2;
	get_bounds(r1, group, &x1, &y1, &w1, &h1);
	get_bounds(r2, group, &x2, &y2, &w2, &h2);
	CHECK(x1 >= 0.0f && y2 >= y1 + h1 - 1.0f);
	CHECK(w1 > 100.0f);

	adw_preferences_group_set_separate_rows(ADW_PREFERENCES_GROUP(group), TRUE);
	CHECK(adw_preferences_group_get_separate_rows(ADW_PREFERENCES_GROUP(group)));
	CHECK(gtk_list_box_get_show_separators(GTK_LIST_BOX(listbox)));
	adw_preferences_group_remove(ADW_PREFERENCES_GROUP(group), r1);
	CHECK(adw_preferences_group_get_row(ADW_PREFERENCES_GROUP(group), 0) == r2);

	/* bind_model */
	const char *strings[] = { "A", "B", NULL };
	GtkStringList *model = gtk_string_list_new(strings);
	adw_preferences_group_bind_model(ADW_PREFERENCES_GROUP(group),
					 G_LIST_MODEL(model), bind_create_row,
					 NULL, NULL);
	CHECK(adw_preferences_group_get_row(ADW_PREFERENCES_GROUP(group), 0) != NULL);
	CHECK(adw_preferences_group_get_row(ADW_PREFERENCES_GROUP(group), 1) != NULL);
	CHECK(adw_preferences_group_get_row(ADW_PREFERENCES_GROUP(group), 2) == NULL);
	gtk_string_list_append(model, "C");
	CHECK(adw_preferences_group_get_row(ADW_PREFERENCES_GROUP(group), 2) != NULL);
	g_object_unref(model);
	destroy_widget(group);

	/* Page */
	GtkWidget *page = adw_preferences_page_new();
	CHECK(ADW_IS_PREFERENCES_PAGE(page));
	adw_preferences_page_set_title(ADW_PREFERENCES_PAGE(page), "Page");
	adw_preferences_page_set_description(ADW_PREFERENCES_PAGE(page), "Page desc");
	adw_preferences_page_set_icon_name(ADW_PREFERENCES_PAGE(page), "emblem-system");
	adw_preferences_page_set_name(ADW_PREFERENCES_PAGE(page), "main");
	adw_preferences_page_set_use_underline(ADW_PREFERENCES_PAGE(page), TRUE);
	adw_preferences_page_set_description_centered(ADW_PREFERENCES_PAGE(page), TRUE);
	CHECK(g_strcmp0(adw_preferences_page_get_title(ADW_PREFERENCES_PAGE(page)),
			"Page") == 0);
	CHECK(g_strcmp0(adw_preferences_page_get_description(ADW_PREFERENCES_PAGE(page)),
			"Page desc") == 0);
	CHECK(g_strcmp0(adw_preferences_page_get_name(ADW_PREFERENCES_PAGE(page)),
			"main") == 0);
	CHECK(adw_preferences_page_get_use_underline(ADW_PREFERENCES_PAGE(page)));
	CHECK(adw_preferences_page_get_description_centered(ADW_PREFERENCES_PAGE(page)));
	CHECK(g_strcmp0(adw_preferences_page_get_icon_name(ADW_PREFERENCES_PAGE(page)),
			"emblem-system") == 0);

	GtkWidget *g1 = adw_preferences_group_new();
	adw_preferences_group_set_title(ADW_PREFERENCES_GROUP(g1), "G1");
	GtkWidget *g2 = adw_preferences_group_new();
	adw_preferences_group_set_title(ADW_PREFERENCES_GROUP(g2), "G2");
	adw_preferences_page_add(ADW_PREFERENCES_PAGE(page), ADW_PREFERENCES_GROUP(g1));
	adw_preferences_page_add(ADW_PREFERENCES_PAGE(page), ADW_PREFERENCES_GROUP(g2));
	CHECK(adw_preferences_page_get_group(ADW_PREFERENCES_PAGE(page), 0) ==
	      ADW_PREFERENCES_GROUP(g1));
	CHECK(adw_preferences_page_get_group(ADW_PREFERENCES_PAGE(page), 1) ==
	      ADW_PREFERENCES_GROUP(g2));
	CHECK(adw_preferences_page_get_group(ADW_PREFERENCES_PAGE(page), 2) == NULL);
	GtkWidget *g0 = adw_preferences_group_new();
	g_object_ref_sink(g0);
	adw_preferences_page_insert(ADW_PREFERENCES_PAGE(page),
				    ADW_PREFERENCES_GROUP(g0), 0);
	CHECK(adw_preferences_page_get_group(ADW_PREFERENCES_PAGE(page), 0) ==
	      ADW_PREFERENCES_GROUP(g0));
	adw_preferences_page_remove(ADW_PREFERENCES_PAGE(page),
				    ADW_PREFERENCES_GROUP(g0));
	CHECK(gtk_widget_get_parent(g0) == NULL);
	g_object_unref(g0);

	GtkWidget *banner = adw_banner_new("Banner");
	adw_preferences_page_set_banner(ADW_PREFERENCES_PAGE(page), ADW_BANNER(banner));
	CHECK(adw_preferences_page_get_banner(ADW_PREFERENCES_PAGE(page)) ==
	      ADW_BANNER(banner));
	GtkWidget *window = present_window(page, 400, 300, NULL);
	GtkWidget *sw = find_type(page, GTK_TYPE_SCROLLED_WINDOW);
	CHECK(sw != NULL);
	GtkAdjustment *vadj = gtk_scrolled_window_get_vadjustment(GTK_SCROLLED_WINDOW(sw));
	if (vadj)
		gtk_adjustment_set_value(vadj, 50.0);
	adw_preferences_page_scroll_to_top(ADW_PREFERENCES_PAGE(page));
	if (vadj)
		CHECK(gtk_adjustment_get_value(vadj) == gtk_adjustment_get_lower(vadj));
	destroy_window(window);

	/* PreferencesDialog */
	AdwDialog *pdialog = adw_preferences_dialog_new();
	CHECK(ADW_IS_PREFERENCES_DIALOG(pdialog));
	CHECK(ADW_IS_DIALOG(pdialog));
	GtkWidget *p1 = adw_preferences_page_new();
	adw_preferences_page_set_title(ADW_PREFERENCES_PAGE(p1), "First");
	adw_preferences_page_set_name(ADW_PREFERENCES_PAGE(p1), "first");
	GtkWidget *p2 = adw_preferences_page_new();
	adw_preferences_page_set_title(ADW_PREFERENCES_PAGE(p2), "Second");
	adw_preferences_page_set_name(ADW_PREFERENCES_PAGE(p2), "second");
	adw_preferences_dialog_add(ADW_PREFERENCES_DIALOG(pdialog),
				   ADW_PREFERENCES_PAGE(p1));
	adw_preferences_dialog_add(ADW_PREFERENCES_DIALOG(pdialog),
				   ADW_PREFERENCES_PAGE(p2));
	CHECK(adw_preferences_dialog_get_visible_page(ADW_PREFERENCES_DIALOG(pdialog)) ==
	      ADW_PREFERENCES_PAGE(p1));
	CHECK(g_strcmp0(adw_preferences_dialog_get_visible_page_name(
				ADW_PREFERENCES_DIALOG(pdialog)), "first") == 0);
	adw_preferences_dialog_set_visible_page_name(ADW_PREFERENCES_DIALOG(pdialog),
						     "second");
	CHECK(adw_preferences_dialog_get_visible_page(ADW_PREFERENCES_DIALOG(pdialog)) ==
	      ADW_PREFERENCES_PAGE(p2));
	CHECK(g_strcmp0(adw_preferences_dialog_get_visible_page_name(
				ADW_PREFERENCES_DIALOG(pdialog)), "second") == 0);
	adw_preferences_dialog_set_visible_page(ADW_PREFERENCES_DIALOG(pdialog),
						ADW_PREFERENCES_PAGE(p1));
	CHECK(adw_preferences_dialog_get_visible_page(ADW_PREFERENCES_DIALOG(pdialog)) ==
	      ADW_PREFERENCES_PAGE(p1));
	adw_preferences_dialog_set_search_enabled(ADW_PREFERENCES_DIALOG(pdialog), TRUE);
	CHECK(adw_preferences_dialog_get_search_enabled(ADW_PREFERENCES_DIALOG(pdialog)));

	GtkWidget *sub_child = gtk_label_new("Sub");
	AdwNavigationPage *sub = adw_navigation_page_new(sub_child, "Sub page");
	adw_preferences_dialog_push_subpage(ADW_PREFERENCES_DIALOG(pdialog), sub);
	CHECK(adw_navigation_view_get_visible_page(
		      ADW_NAVIGATION_VIEW(find_type(GTK_WIDGET(pdialog),
						    ADW_TYPE_NAVIGATION_VIEW))) == sub);
	CHECK(adw_preferences_dialog_pop_subpage(ADW_PREFERENCES_DIALOG(pdialog)));
	CHECK(!adw_preferences_dialog_pop_subpage(ADW_PREFERENCES_DIALOG(pdialog)));
	AdwToast *toast = adw_toast_new("Saved");
	adw_preferences_dialog_add_toast(ADW_PREFERENCES_DIALOG(pdialog), toast);
	CHECK(find_class(GTK_WIDGET(pdialog), "toast") != NULL);

	/* Present and close. */
	g_object_ref_sink(pdialog);
	GtkWidget *parent_window = gtk_window_new();
	GtkWidget *parent_label = gtk_label_new("parent");
	gtk_window_set_child(GTK_WINDOW(parent_window), parent_label);
	gtk_window_present(GTK_WINDOW(parent_window));
	sync_display();
	int closed = 0;
	g_signal_connect_swapped(pdialog, "closed", G_CALLBACK(count_closed), &closed);
	adw_dialog_present(pdialog, parent_label);
	sync_display();
	CHECK(gtk_widget_get_visible(GTK_WIDGET(pdialog)));
	CHECK(gtk_widget_is_ancestor(GTK_WIDGET(pdialog), GTK_WIDGET(parent_window)));
	CHECK(adw_dialog_close(pdialog));
	sync_display();
	CHECK(closed == 1);
	destroy_window(parent_window);
	destroy_widget(GTK_WIDGET(pdialog));
	/* p1/p2 are owned by the dialog now? pages were parented; unparent them
	 * after dialog destruction only if still alive. */
}

static void test_navigation_actions(void)
{
	AdwNavigationView *nav = ADW_NAVIGATION_VIEW(adw_navigation_view_new());
	AdwNavigationPage *p1 = adw_navigation_page_new_with_tag(gtk_label_new("one"), "One", "one");
	AdwNavigationPage *p2 = adw_navigation_page_new_with_tag(gtk_label_new("two"), "Two", "two");
	adw_navigation_view_add(nav, p1);
	adw_navigation_view_add(nav, p2);
	CHECK(adw_navigation_view_get_visible_page(nav) == p1);
	CHECK(gtk_widget_activate_action(GTK_WIDGET(nav), "navigation.push", "s", "two"));
	CHECK(adw_navigation_view_get_visible_page(nav) == p2);
	CHECK(gtk_widget_activate_action(GTK_WIDGET(nav), "navigation.pop", NULL));
	CHECK(adw_navigation_view_get_visible_page(nav) == p1);
	/* Pop at root is a safe no-op. */
	CHECK(gtk_widget_activate_action(GTK_WIDGET(nav), "navigation.pop", NULL));
	CHECK(adw_navigation_view_get_visible_page(nav) == p1);
	destroy_widget(GTK_WIDGET(nav));

	AdwPreferencesDialog *dlg = ADW_PREFERENCES_DIALOG(adw_preferences_dialog_new());
	AdwPreferencesPage *page = ADW_PREFERENCES_PAGE(adw_preferences_page_new());
	adw_preferences_page_set_title(page, "Root");
	adw_preferences_dialog_add(dlg, page);
	AdwNavigationPage *sub = adw_navigation_page_new_with_tag(gtk_label_new("sub"), "Sub", "sub");
	adw_preferences_dialog_push_subpage(dlg, sub);
	CHECK(gtk_widget_activate_action(GTK_WIDGET(dlg), "navigation.pop", NULL));
	CHECK(!adw_preferences_dialog_pop_subpage(dlg));
	destroy_widget(GTK_WIDGET(dlg));
}

/* ================================================================== */
/* Main                                                               */
/* ================================================================== *//* ================================================================== */
/* Main                                                               */
/* ================================================================== */

int main(void)
{
	if (!gtk_init_check())
		return 77;
	adw_init();
	test_action_row();
	test_entry_row();
	test_switch_row();
	test_spin_row();
	test_combo_row();
	test_expander_row();
	test_preferences_group_page();
	test_boxed_list_rounding();
	test_navigation_actions();
	if (failures) {
		fprintf(stderr, "%d failure(s)\n", failures);
		return 1;
	}
	printf("adw-rows: all checks passed\n");
	return 0;
}
