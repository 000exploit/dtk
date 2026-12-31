/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * Keyboard navigation, focus and selection tests for DTK/Adwaita:
 * Alt+Left navigation pop with nested views and focus save/restore,
 * focus-visible/focus-within states, popover Escape dismissal,
 * keyboard list navigation/typeahead/scroll/focus visuals for
 * GtkListBox, GtkListView and GtkColumnView, and button activation.
 */
#include <adwaita.h>
#include <gtk/gtk.h>
#include <gdk/gdkheadless.h>

#include "gtk-private.h"
#include "gtk-keyboard-private.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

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

static gboolean quit_cb(gpointer data)
{
	g_main_loop_quit(data);
	return G_SOURCE_REMOVE;
}

static void pump_ms(guint ms)
{
	GMainLoop *loop = g_main_loop_new(NULL, FALSE);
	g_timeout_add(ms, quit_cb, loop);
	g_main_loop_run(loop);
	g_main_loop_unref(loop);
}

static void settle(void)
{
	sync_display();
	pump_ms(2);
	sync_display();
}

static GtkWidget *present_window(GtkWidget *child, int w, int h, GdkSurface **out_surface)
{
	GtkWidget *window = gtk_window_new();
	gtk_window_set_default_size(GTK_WINDOW(window), w, h);
	if (child)
		gtk_window_set_child(GTK_WINDOW(window), child);
	gtk_window_present(GTK_WINDOW(window));
	sync_display();
	if (out_surface)
		*out_surface = gtk_native_get_surface(GTK_NATIVE(window));
	return window;
}

static void destroy_window(GtkWidget *window)
{
	if (!window)
		return;
	gtk_window_destroy(GTK_WINDOW(window));
	sync_display();
}

static void inject_key_full(GdkSurface *surface, guint keyval, GdkModifierType state)
{
	gdk_headless_inject_key_full(surface, TRUE, keyval, state);
	gdk_headless_inject_key_full(surface, FALSE, keyval, state);
	sync_display();
}

static void inject_key(GdkSurface *surface, guint keyval)
{
	inject_key_full(surface, keyval, 0);
}

static gboolean focus_in_page(AdwNavigationPage *page)
{
	if (!page)
		return FALSE;
	GtkRoot *root = gtk_widget_get_root(GTK_WIDGET(page));
	GtkWidget *focus = root ? gtk_root_get_focus(root) : NULL;
	if (!focus)
		return FALSE;
	for (GtkWidget *w = focus; w; w = gtk_widget_get_parent(w)) {
		if (w == GTK_WIDGET(page))
			return TRUE;
	}
	return FALSE;
}

static GtkWidget *find_focused_row(GtkWidget *root)
{
	if (!root)
		return NULL;
	if ((gtk_widget_get_state_flags(root) & GTK_STATE_FLAG_FOCUSED) != 0 &&
	    g_strcmp0(gtk_widget_get_css_name(root), "row") == 0)
		return root;
	for (GtkWidget *c = gtk_widget_get_first_child(root); c;
	     c = gtk_widget_get_next_sibling(c)) {
		GtkWidget *found = find_focused_row(c);
		if (found)
			return found;
	}
	return NULL;
}

/* ------------------------------------------------------------------ */
/* Navigation Alt+Left and focus save/restore                          */
/* ------------------------------------------------------------------ */

static void test_navigation_alt_left_and_focus(void)
{
	GtkWidget *window = gtk_window_new();
	AdwNavigationView *nav = ADW_NAVIGATION_VIEW(adw_navigation_view_new());
	adw_navigation_view_set_animate_transitions(nav, FALSE);

	GtkWidget *root_box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
	GtkWidget *root_entry = gtk_entry_new();
	gtk_entry_set_text(GTK_ENTRY(root_entry), "root");
	gtk_box_append(GTK_BOX(root_box), root_entry);
	GtkWidget *p2_box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
	GtkWidget *p2_entry = gtk_entry_new();
	gtk_entry_set_text(GTK_ENTRY(p2_entry), "two");
	gtk_box_append(GTK_BOX(p2_box), p2_entry);
	GtkWidget *p3_box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
	GtkWidget *p3_button = gtk_button_new_with_label("Three");
	gtk_box_append(GTK_BOX(p3_box), p3_button);

	AdwNavigationPage *root =
		adw_navigation_page_new_with_tag(root_box, "Root", "root");
	AdwNavigationPage *p2 =
		adw_navigation_page_new_with_tag(p2_box, "Two", "two");
	AdwNavigationPage *p3 =
		adw_navigation_page_new_with_tag(p3_box, "Three", "three");
	adw_navigation_view_add(nav, root);
	adw_navigation_view_add(nav, p2);
	adw_navigation_view_add(nav, p3);
	gtk_window_set_child(GTK_WINDOW(window), GTK_WIDGET(nav));

	GdkSurface *surface = NULL;
	gtk_window_set_default_size(GTK_WINDOW(window), 320, 240);
	gtk_window_set_child(GTK_WINDOW(window), GTK_WIDGET(nav));
	gtk_window_present(GTK_WINDOW(window));
	sync_display();
	surface = gtk_native_get_surface(GTK_NATIVE(window));
	settle();

	/* Map focuses the first focusable widget in the visible page. */
	CHECK(gtk_root_get_focus(GTK_ROOT(window)) == root_entry);
	CHECK(focus_in_page(root));

	/* Push: focus moves to the new page; Alt+Left pops and restores focus. */
	adw_navigation_view_push(nav, p2);
	settle();
	CHECK(adw_navigation_view_get_visible_page(nav) == p2);
	CHECK(gtk_root_get_focus(GTK_ROOT(window)) == p2_entry);
	gtk_widget_grab_focus(p2_entry);
	inject_key_full(surface, GDK_KEY_Left, GDK_ALT_MASK);
	CHECK(adw_navigation_view_get_visible_page(nav) == root);
	CHECK(gtk_root_get_focus(GTK_ROOT(window)) == root_entry);
	/* Entry must not consume Alt+Left or move its cursor/text. */
	CHECK(g_strcmp0(gtk_entry_get_text(GTK_ENTRY(root_entry)), "root") == 0);

	/* Saved focus per page: focus p2 entry before pushing p3, then restore. */
	adw_navigation_view_push(nav, p2);
	settle();
	gtk_widget_grab_focus(p2_entry);
	adw_navigation_view_push(nav, p3);
	settle();
	CHECK(gtk_root_get_focus(GTK_ROOT(window)) == p3_button);
	inject_key_full(surface, GDK_KEY_KP_Left, GDK_ALT_MASK);
	CHECK(adw_navigation_view_get_visible_page(nav) == p2);
	CHECK(gtk_root_get_focus(GTK_ROOT(window)) == p2_entry);
	inject_key_full(surface, GDK_KEY_Left, GDK_ALT_MASK);
	CHECK(adw_navigation_view_get_visible_page(nav) == root);
	CHECK(gtk_root_get_focus(GTK_ROOT(window)) == root_entry);

	/* At root Alt+Left is not consumed; Escape respects pop-on-escape. */
	adw_navigation_view_push(nav, p2);
	settle();
	adw_navigation_view_set_pop_on_escape(nav, FALSE);
	inject_key(surface, GDK_KEY_Escape);
	CHECK(adw_navigation_view_get_visible_page(nav) == p2);
	inject_key_full(surface, GDK_KEY_Left, GDK_ALT_MASK);
	CHECK(adw_navigation_view_get_visible_page(nav) == root);
	adw_navigation_view_set_pop_on_escape(nav, TRUE);

	/* Focus-visible / focus-within propagate along the focus chain. */
	gtk_widget_grab_focus(root_entry);
	CHECK((gtk_widget_get_state_flags(root_entry) & GTK_STATE_FLAG_FOCUS_VISIBLE) != 0);
	CHECK((gtk_widget_get_state_flags(root_entry) & GTK_STATE_FLAG_FOCUSED) != 0);
	CHECK((gtk_widget_get_state_flags(GTK_WIDGET(nav)) & GTK_STATE_FLAG_FOCUS_WITHIN) != 0);
	CHECK((gtk_widget_get_state_flags(root_box) & GTK_STATE_FLAG_FOCUS_WITHIN) != 0);

	destroy_window(window);

	/* Nested navigation: inner view handles Alt+Left before outer view. */
	GtkWidget *inner_root_box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
	GtkWidget *inner_root_btn = gtk_button_new_with_label("Inner root");
	gtk_box_append(GTK_BOX(inner_root_box), inner_root_btn);
	AdwNavigationView *inner = ADW_NAVIGATION_VIEW(adw_navigation_view_new());
	adw_navigation_view_set_animate_transitions(inner, FALSE);
	AdwNavigationPage *ir = adw_navigation_page_new_with_tag(inner_root_box, "IR", "ir");
	GtkWidget *inner2_box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
	GtkWidget *inner2_btn = gtk_button_new_with_label("Inner 2");
	gtk_box_append(GTK_BOX(inner2_box), inner2_btn);
	AdwNavigationPage *i2 = adw_navigation_page_new_with_tag(inner2_box, "I2", "i2");
	adw_navigation_view_add(inner, ir);
	adw_navigation_view_add(inner, i2);

	GtkWidget *outer_box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
	GtkWidget *outer_btn = gtk_button_new_with_label("Outer");
	gtk_box_append(GTK_BOX(outer_box), outer_btn);
	gtk_box_append(GTK_BOX(outer_box), GTK_WIDGET(inner));
	AdwNavigationPage *outer_root =
		adw_navigation_page_new_with_tag(outer_box, "Outer root", "or");
	GtkWidget *outer2_box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
	GtkWidget *outer2_btn = gtk_button_new_with_label("Outer 2");
	gtk_box_append(GTK_BOX(outer2_box), outer2_btn);
	AdwNavigationPage *outer2 =
		adw_navigation_page_new_with_tag(outer2_box, "Outer 2", "o2");
	AdwNavigationView *outer = ADW_NAVIGATION_VIEW(adw_navigation_view_new());
	adw_navigation_view_set_animate_transitions(outer, FALSE);
	adw_navigation_view_add(outer, outer_root);
	adw_navigation_view_add(outer, outer2);

	GtkWidget *win2 = present_window(GTK_WIDGET(outer), 320, 240, &surface);
	settle();
	adw_navigation_view_push(inner, i2);
	settle();
	CHECK(adw_navigation_view_get_visible_page(inner) == i2);
	CHECK(gtk_root_get_focus(GTK_ROOT(win2)) == inner2_btn);
	inject_key_full(surface, GDK_KEY_Left, GDK_ALT_MASK);
	CHECK(adw_navigation_view_get_visible_page(inner) == ir);
	CHECK(adw_navigation_view_get_visible_page(outer) == outer_root);
	CHECK(gtk_root_get_focus(GTK_ROOT(win2)) == inner_root_btn);
	/* Inner root cannot pop, so Alt+Left bubbles to outer root (no-op). */
	inject_key_full(surface, GDK_KEY_Left, GDK_ALT_MASK);
	CHECK(adw_navigation_view_get_visible_page(outer) == outer_root);
	adw_navigation_view_push(outer, outer2);
	settle();
	CHECK(gtk_root_get_focus(GTK_ROOT(win2)) == outer2_btn);
	inject_key_full(surface, GDK_KEY_Left, GDK_ALT_MASK);
	CHECK(adw_navigation_view_get_visible_page(outer) == outer_root);
	CHECK(gtk_root_get_focus(GTK_ROOT(win2)) == inner_root_btn);
	destroy_window(win2);

	/* Page with no focusable children falls back to focusing the view so
	 * Alt+Left still navigates. */
	GtkWidget *win3 = gtk_window_new();
	AdwNavigationView *nav3 = ADW_NAVIGATION_VIEW(adw_navigation_view_new());
	adw_navigation_view_set_animate_transitions(nav3, FALSE);
	AdwNavigationPage *empty1 =
		adw_navigation_page_new(gtk_label_new("empty root"), "Empty");
	AdwNavigationPage *empty2 =
		adw_navigation_page_new(gtk_label_new("empty page"), "Empty 2");
	adw_navigation_view_add(nav3, empty1);
	adw_navigation_view_add(nav3, empty2);
	gtk_window_set_default_size(GTK_WINDOW(win3), 200, 120);
	gtk_window_set_child(GTK_WINDOW(win3), GTK_WIDGET(nav3));
	gtk_window_present(GTK_WINDOW(win3));
	sync_display();
	GdkSurface *surf3 = gtk_native_get_surface(GTK_NATIVE(win3));
	settle();
	adw_navigation_view_push(nav3, empty2);
	settle();
	CHECK(gtk_root_get_focus(GTK_ROOT(win3)) == GTK_WIDGET(nav3));
	inject_key_full(surf3, GDK_KEY_Left, GDK_ALT_MASK);
	CHECK(adw_navigation_view_get_visible_page(nav3) == empty1);
	destroy_window(win3);
}

/* ------------------------------------------------------------------ */
/* Popover Escape and button activation                                */
/* ------------------------------------------------------------------ */

static void on_button_clicked(GtkButton *button, gpointer data)
{
	(void)button;
	(*(int *)data)++;
}

static void test_activation_and_escape(void)
{
	GtkWidget *window = gtk_window_new();
	GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
	GtkWidget *button = gtk_button_new_with_label("Press");
	GtkWidget *entry = gtk_entry_new();
	GtkWidget *toggle = gtk_toggle_button_new_with_label("Toggle");
	gtk_box_append(GTK_BOX(box), entry);
	gtk_box_append(GTK_BOX(box), button);
	gtk_box_append(GTK_BOX(box), toggle);
	int clicks = 0;
	g_signal_connect(button, "clicked", G_CALLBACK(on_button_clicked), &clicks);
	gtk_window_set_child(GTK_WINDOW(window), box);
	GdkSurface *surface = NULL;
	gtk_window_set_default_size(GTK_WINDOW(window), 240, 180);
	gtk_window_present(GTK_WINDOW(window));
	sync_display();
	surface = gtk_native_get_surface(GTK_NATIVE(window));
	settle();
	GtkWidget *real = window;

	gtk_widget_grab_focus(button);
	inject_key(surface, GDK_KEY_Return);
	CHECK(clicks == 1);
	inject_key(surface, GDK_KEY_space);
	CHECK(clicks == 2);
	gtk_widget_grab_focus(toggle);
	inject_key(surface, GDK_KEY_space);
	CHECK(gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(toggle)));

	/* Tab/Shift+Tab traversal through mixed widgets. */
	gtk_widget_grab_focus(entry);
	inject_key(surface, GDK_KEY_Tab);
	CHECK(gtk_root_get_focus(GTK_ROOT(real)) == button);
	inject_key_full(surface, GDK_KEY_ISO_Left_Tab, GDK_SHIFT_MASK);
	CHECK(gtk_root_get_focus(GTK_ROOT(real)) == entry);

	/* Popover opened from a button; Escape closes it while focus is inside. */
	GtkWidget *anchor = gtk_menu_button_new();
	GtkWidget *popover = gtk_popover_new();
	GtkWidget *pop_child = gtk_button_new_with_label("Action");
	gtk_popover_set_child(GTK_POPOVER(popover), pop_child);
	gtk_menu_button_set_popover(GTK_MENU_BUTTON(anchor), popover);
	gtk_box_append(GTK_BOX(box), anchor);
	settle();
	gtk_menu_button_popup(GTK_MENU_BUTTON(anchor));
	settle();
	CHECK(gtk_widget_get_visible(popover));
	gtk_widget_grab_focus(pop_child);
	settle();
	inject_key(surface, GDK_KEY_Escape);
	settle();
	CHECK(!gtk_widget_get_visible(popover));
	destroy_window(real);
}

/* ------------------------------------------------------------------ */
/* GtkListBox keyboard navigation, typeahead, scroll, focus visual     */
/* ------------------------------------------------------------------ */

static int lb_activated;
static void on_lb_activated(GtkListBox *box, GtkListBoxRow *row, gpointer data)
{
	(void)box;
	(void)row;
	*(int *)data = lb_activated + 1;
}

static void test_listbox_keyboard(void)
{
	static const char *names[] = {
		"Alpha", "Beta", "Gamma", "Delta", "Diamond", "Echo", "Foxtrot",
		"Golf", "Hotel", "India", "Juliet", "Kilo", "Lima", "Mike",
		"November", "Oscar", "Papa", "Quebec", "Romeo", "Sierra", NULL,
	};
	GtkWidget *box = gtk_list_box_new();
	for (int i = 0; names[i]; i++) {
		GtkWidget *label = gtk_label_new(names[i]);
		gtk_label_set_xalign(GTK_LABEL(label), 0.0f);
		gtk_widget_set_size_request(label, -1, 24);
		GtkWidget *row = gtk_list_box_row_new();
		gtk_list_box_row_set_child(GTK_LIST_BOX_ROW(row), label);
		gtk_list_box_append(GTK_LIST_BOX(box), row);
	}
	lb_activated = 0;
	g_signal_connect(box, "row-activated", G_CALLBACK(on_lb_activated), &lb_activated);
	GtkWidget *sw = gtk_scrolled_window_new();
	gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(sw), GTK_POLICY_NEVER,
				       GTK_POLICY_AUTOMATIC);
	gtk_widget_set_vexpand(sw, TRUE);
	gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(sw), box);
	GdkSurface *surface = NULL;
	GtkWidget *window = present_window(sw, 220, 160, &surface);
	settle();

	gtk_widget_grab_focus(box);
	settle();
	inject_key(surface, GDK_KEY_Down);
	settle();
	CHECK(GTK_WIDGET(gtk_list_box_get_selected_row(GTK_LIST_BOX(box))) ==
	      GTK_WIDGET(gtk_list_box_get_row_at_index(GTK_LIST_BOX(box), 0)));
	GtkWidget *row0 = GTK_WIDGET(gtk_list_box_get_row_at_index(GTK_LIST_BOX(box), 0));
	CHECK((gtk_widget_get_state_flags(row0) & GTK_STATE_FLAG_FOCUSED) != 0);
	CHECK(dtk_widget_get_css_style(row0)->outline_width > 0);
	inject_key(surface, GDK_KEY_Down);
	CHECK(GTK_WIDGET(gtk_list_box_get_row_at_index(GTK_LIST_BOX(box), 1)) ==
	      GTK_WIDGET(gtk_list_box_get_selected_row(GTK_LIST_BOX(box))));
	CHECK((gtk_widget_get_state_flags(row0) & GTK_STATE_FLAG_FOCUSED) == 0);
	CHECK((gtk_widget_get_state_flags(GTK_WIDGET(gtk_list_box_get_row_at_index(
		       GTK_LIST_BOX(box), 1))) & GTK_STATE_FLAG_FOCUSED) != 0);

	/* PageDown/End scroll the selected row into view. */
	inject_key(surface, GDK_KEY_End);
	settle();
	CHECK(GTK_WIDGET(gtk_list_box_get_selected_row(GTK_LIST_BOX(box))) ==
	      GTK_WIDGET(gtk_list_box_get_row_at_index(GTK_LIST_BOX(box), 19)));
	GtkAdjustment *vadj = gtk_scrolled_window_get_vadjustment(GTK_SCROLLED_WINDOW(sw));
	CHECK(vadj != NULL);
	CHECK(gtk_adjustment_get_value(vadj) > 0.0);
	inject_key(surface, GDK_KEY_Home);
	settle();
	CHECK(GTK_WIDGET(gtk_list_box_get_selected_row(GTK_LIST_BOX(box))) == row0);
	CHECK(gtk_adjustment_get_value(vadj) < 1.0);
	inject_key(surface, GDK_KEY_Page_Down);
	CHECK(GTK_WIDGET(gtk_list_box_get_selected_row(GTK_LIST_BOX(box))) != row0);
	int page_row = gtk_list_box_row_get_index(
		GTK_LIST_BOX_ROW(gtk_list_box_get_selected_row(GTK_LIST_BOX(box))));
	CHECK(page_row > 0 && page_row < 19);
	inject_key(surface, GDK_KEY_Page_Up);
	CHECK(gtk_list_box_row_get_index(
		      GTK_LIST_BOX_ROW(gtk_list_box_get_selected_row(GTK_LIST_BOX(box)))) == 0);
	inject_key(surface, GDK_KEY_End);
	inject_key(surface, GDK_KEY_Up);
	CHECK(gtk_list_box_row_get_index(
		      GTK_LIST_BOX_ROW(gtk_list_box_get_selected_row(GTK_LIST_BOX(box)))) == 18);

	/* Typeahead: single and multi-character prefixes. */
	inject_key(surface, GDK_KEY_Home);
	inject_key(surface, 'd');
	CHECK(gtk_list_box_row_get_index(
		      GTK_LIST_BOX_ROW(gtk_list_box_get_selected_row(GTK_LIST_BOX(box)))) == 3);
	inject_key(surface, 'i');
	CHECK(gtk_list_box_row_get_index(
		      GTK_LIST_BOX_ROW(gtk_list_box_get_selected_row(GTK_LIST_BOX(box)))) == 4);
	inject_key(surface, GDK_KEY_Home);
	inject_key(surface, 's');
	CHECK(gtk_list_box_row_get_index(
		      GTK_LIST_BOX_ROW(gtk_list_box_get_selected_row(GTK_LIST_BOX(box)))) == 19);

	/* Enter/Space activation and focus ring clearing on blur. */
	inject_key(surface, GDK_KEY_Return);
	CHECK(lb_activated == 1);
	inject_key(surface, GDK_KEY_space);
	CHECK(lb_activated == 2);
	gtk_window_set_focus(GTK_WINDOW(window), NULL);
	settle();
	CHECK((gtk_widget_get_state_flags(GTK_WIDGET(gtk_list_box_get_row_at_index(
		       GTK_LIST_BOX(box), 19))) & GTK_STATE_FLAG_FOCUSED) == 0);
	destroy_window(window);
}

/* ------------------------------------------------------------------ */
/* GtkListView / GtkColumnView keyboard navigation                     */
/* ------------------------------------------------------------------ */

typedef struct {
	int setup;
	int bind;
} TestFactoryCounts;

static void key_factory_setup(GtkSignalListItemFactory *factory, GtkListItem *item,
			      gpointer data)
{
	(void)factory;
	TestFactoryCounts *c = data;
	if (c)
		c->setup++;
	GtkWidget *label = gtk_label_new("");
	gtk_label_set_xalign(GTK_LABEL(label), 0.0f);
	gtk_list_item_set_child(item, label);
}

static void key_factory_bind(GtkSignalListItemFactory *factory, GtkListItem *item,
			     gpointer data)
{
	(void)factory;
	TestFactoryCounts *c = data;
	if (c)
		c->bind++;
	gpointer obj = gtk_list_item_get_item(item);
	const char *text = obj && GTK_IS_STRING_OBJECT(obj) ?
		gtk_string_object_get_string(GTK_STRING_OBJECT(obj)) : "";
	GtkWidget *label = gtk_list_item_get_child(item);
	if (label)
		gtk_label_set_text(GTK_LABEL(label), text);
}

static int lv_activated;
static guint lv_activated_pos;
static void on_lv_activate(GtkListView *view, guint pos, gpointer data)
{
	(void)view;
	*(int *)data = lv_activated + 1;
	lv_activated_pos = pos;
}

static int cv_activated;
static guint cv_activated_pos;
static void on_cv_activate(GtkColumnView *view, guint pos, gpointer data)
{
	(void)view;
	*(int *)data = cv_activated + 1;
	cv_activated_pos = pos;
}

static void test_listview_keyboard(void)
{
	static const char *names[] = {
		"Alpha", "Bravo", "Charlie", "Delta", "Diamond", "Echo", "Foxtrot",
		"Golf", "Hotel", "India", "Juliet", "Kilo", "Lima", "Mike",
		"November", "Oscar", "Papa", "Quebec", "Romeo", "Sierra",
		"Tango", "Uniform", "Victor", "Whiskey", "Xray", "Yankee", "Zulu",
		NULL,
	};
	GtkStringList *list = gtk_string_list_new(names);
	GtkSingleSelection *sel =
		gtk_single_selection_new(G_LIST_MODEL(g_object_ref(list)));
	TestFactoryCounts counts = { 0 };
	GtkListItemFactory *factory = gtk_signal_list_item_factory_new();
	g_signal_connect(factory, "setup", G_CALLBACK(key_factory_setup), &counts);
	g_signal_connect(factory, "bind", G_CALLBACK(key_factory_bind), &counts);
	GtkWidget *view = gtk_list_view_new(GTK_SELECTION_MODEL(g_object_ref(sel)), factory);
	lv_activated = 0;
	g_signal_connect(view, "activate", G_CALLBACK(on_lv_activate), &lv_activated);
	GtkWidget *sw = gtk_scrolled_window_new();
	gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(sw), GTK_POLICY_NEVER,
				       GTK_POLICY_AUTOMATIC);
	gtk_widget_set_vexpand(sw, TRUE);
	gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(sw), view);
	GdkSurface *surface = NULL;
	GtkWidget *window = present_window(sw, 240, 140, &surface);
	settle();
	gtk_widget_grab_focus(view);
	settle();
	CHECK(gtk_widget_is_focus(view));

	inject_key(surface, GDK_KEY_Down);
	settle();
	CHECK(gtk_single_selection_get_selected(sel) == 1);
	GtkWidget *focused_row = find_focused_row(view);
	CHECK(focused_row != NULL);
	if (focused_row)
		CHECK(dtk_widget_get_css_style(focused_row)->outline_width > 0);
	CHECK(dtk_widget_get_css_style(view)->outline_width >= 0);
	inject_key(surface, GDK_KEY_End);
	settle();
	CHECK(gtk_single_selection_get_selected(sel) == 26);
	GtkAdjustment *vadj = gtk_scrolled_window_get_vadjustment(GTK_SCROLLED_WINDOW(sw));
	CHECK(vadj != NULL && gtk_adjustment_get_value(vadj) > 0.0);
	inject_key(surface, GDK_KEY_Home);
	settle();
	CHECK(gtk_single_selection_get_selected(sel) == 0);
	CHECK(gtk_adjustment_get_value(vadj) < 1.0);
	inject_key(surface, GDK_KEY_Page_Down);
	CHECK(gtk_single_selection_get_selected(sel) > 0);
	inject_key(surface, GDK_KEY_Page_Up);
	CHECK(gtk_single_selection_get_selected(sel) == 0);

	/* Typeahead over model strings and off-screen rows. */
	inject_key(surface, 'z');
	settle();
	CHECK(gtk_single_selection_get_selected(sel) == 26);
	CHECK(gtk_adjustment_get_value(vadj) > 0.0);
	inject_key(surface, GDK_KEY_Home);
	settle();
	inject_key(surface, 'd');
	CHECK(gtk_single_selection_get_selected(sel) == 3);
	inject_key(surface, 'i');
	CHECK(gtk_single_selection_get_selected(sel) == 4);
	inject_key(surface, GDK_KEY_Return);
	CHECK(lv_activated == 1 && lv_activated_pos == 4);
	inject_key(surface, GDK_KEY_space);
	CHECK(lv_activated == 1); /* Space selects, Enter activates in lists */
	destroy_window(window);
	CHECK(counts.setup > 0 && counts.bind > 0);
	g_object_unref(sel);
	g_object_unref(list);
}

static void test_columnview_keyboard(void)
{
	static const char *names[] = {
		"Alpha", "Bravo", "Charlie", "Delta", "Diamond", "Echo", "Foxtrot",
		"Golf", "Hotel", "India", "Juliet", "Kilo", "Lima", "Mike",
		"November", "Oscar", "Papa", "Quebec", "Romeo", "Sierra", NULL,
	};
	GtkStringList *list = gtk_string_list_new(names);
	GtkSingleSelection *sel =
		gtk_single_selection_new(G_LIST_MODEL(g_object_ref(list)));
	GtkListItemFactory *factory = gtk_signal_list_item_factory_new();
	g_signal_connect(factory, "setup", G_CALLBACK(key_factory_setup), NULL);
	g_signal_connect(factory, "bind", G_CALLBACK(key_factory_bind), NULL);
	GtkColumnViewColumn *column = gtk_column_view_column_new("Name", factory);
	GtkWidget *view = gtk_column_view_new(GTK_SELECTION_MODEL(g_object_ref(sel)));
	cv_activated = 0;
	g_signal_connect(view, "activate", G_CALLBACK(on_cv_activate), &cv_activated);
	gtk_column_view_append_column(GTK_COLUMN_VIEW(view), column);
	GtkWidget *sw = gtk_scrolled_window_new();
	gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(sw), GTK_POLICY_NEVER,
				       GTK_POLICY_AUTOMATIC);
	gtk_widget_set_vexpand(sw, TRUE);
	gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(sw), view);
	GdkSurface *surface = NULL;
	GtkWidget *window = present_window(sw, 240, 140, &surface);
	settle();
	gtk_widget_grab_focus(view);
	settle();
	inject_key(surface, GDK_KEY_Down);
	settle();
	CHECK(gtk_single_selection_get_selected(sel) == 1);
	inject_key(surface, GDK_KEY_End);
	settle();
	CHECK(gtk_single_selection_get_selected(sel) == 19);
	GtkAdjustment *vadj = gtk_scrolled_window_get_vadjustment(GTK_SCROLLED_WINDOW(sw));
	CHECK(vadj != NULL && gtk_adjustment_get_value(vadj) > 0.0);
	inject_key(surface, GDK_KEY_Home);
	settle();
	CHECK(gtk_single_selection_get_selected(sel) == 0);
	inject_key(surface, GDK_KEY_Page_Down);
	CHECK(gtk_single_selection_get_selected(sel) > 0);
	inject_key(surface, 's');
	settle();
	CHECK(gtk_single_selection_get_selected(sel) == 19);
	inject_key(surface, GDK_KEY_Return);
	CHECK(cv_activated == 1 && cv_activated_pos == 19);
	destroy_window(window);
	g_object_unref(sel);
	g_object_unref(list);
}


/* ------------------------------------------------------------------ */
/* Modifier navigation, focus-out and shortcuts through scrolling      */
/* ------------------------------------------------------------------ */

static void inject_key_state(GdkSurface *surface, guint keyval, GdkModifierType state)
{
	inject_key_full(surface, keyval, state);
}

static void test_modifier_and_scroll_navigation(void)
{
	/* ListBox inside a scrollable layout: focus leaves at edges, Shift
	 * extends ranges in multiple mode and Ctrl moves cursor only. */
	GtkWidget *outer = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
	GtkWidget *before = gtk_button_new_with_label("Before");
	GtkWidget *box = gtk_list_box_new();
	for (int i = 0; i < 8; i++) {
		char *text = g_strdup_printf("Row %d", i);
		GtkWidget *row = gtk_list_box_row_new();
		gtk_list_box_row_set_child(GTK_LIST_BOX_ROW(row), gtk_label_new(text));
		gtk_list_box_append(GTK_LIST_BOX(box), row);
		g_free(text);
	}
	GtkWidget *sw = gtk_scrolled_window_new();
	gtk_widget_set_vexpand(sw, TRUE);
	gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(sw), GTK_POLICY_NEVER,
				       GTK_POLICY_AUTOMATIC);
	gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(sw), box);
	GtkWidget *after = gtk_button_new_with_label("After");
	gtk_box_append(GTK_BOX(outer), before);
	gtk_box_append(GTK_BOX(outer), sw);
	gtk_box_append(GTK_BOX(outer), after);
	GdkSurface *surface = NULL;
	GtkWidget *window = present_window(outer, 240, 220, &surface);
	settle();

	gtk_widget_grab_focus(box);
	settle();
	inject_key(surface, GDK_KEY_Down);
	CHECK(gtk_list_box_row_get_index(GTK_LIST_BOX_ROW(
		      gtk_list_box_get_selected_row(GTK_LIST_BOX(box)))) == 0);
	/* Up at the first row moves focus to the previous widget. */
	inject_key(surface, GDK_KEY_Up);
	settle();
	CHECK(gtk_root_get_focus(GTK_ROOT(window)) == before);
	/* Down at the last row moves focus to the next widget. */
	gtk_widget_grab_focus(box);
	inject_key(surface, GDK_KEY_End);
	settle();
	inject_key(surface, GDK_KEY_Down);
	settle();
	CHECK(gtk_root_get_focus(GTK_ROOT(window)) == after);

	/* Multiple selection: Shift extends, Ctrl moves cursor only, Ctrl+Space
	 * toggles the cursor row. */
	gtk_list_box_set_selection_mode(GTK_LIST_BOX(box), GTK_SELECTION_MULTIPLE);
	gtk_list_box_unselect_all(GTK_LIST_BOX(box));
	gtk_list_box_select_row(GTK_LIST_BOX(box), GTK_LIST_BOX_ROW(
		gtk_list_box_get_row_at_index(GTK_LIST_BOX(box), 0)));
	gtk_widget_grab_focus(box);
	settle();
	inject_key(surface, GDK_KEY_Down);
	CHECK(GTK_WIDGET(gtk_list_box_get_selected_row(GTK_LIST_BOX(box))) ==
	      GTK_WIDGET(gtk_list_box_get_row_at_index(GTK_LIST_BOX(box), 1)));
	inject_key_state(surface, GDK_KEY_Down, GDK_SHIFT_MASK);
	settle();
	GList *sel = gtk_list_box_get_selected_rows(GTK_LIST_BOX(box));
	CHECK(g_list_length(sel) == 2); /* rows 1..2 extended from selected row 1 */
	g_list_free(sel);
	inject_key_state(surface, GDK_KEY_Down, GDK_CONTROL_MASK);
	settle();
	sel = gtk_list_box_get_selected_rows(GTK_LIST_BOX(box));
	CHECK(g_list_length(sel) == 2); /* cursor moved without changing selection */
	g_list_free(sel);
	GtkWidget *row3 = GTK_WIDGET(gtk_list_box_get_row_at_index(GTK_LIST_BOX(box), 3));
	CHECK((gtk_widget_get_state_flags(row3) & GTK_STATE_FLAG_FOCUSED) != 0);
	inject_key_state(surface, GDK_KEY_space, GDK_CONTROL_MASK);
	settle();
	sel = gtk_list_box_get_selected_rows(GTK_LIST_BOX(box));
	CHECK(g_list_length(sel) == 3); /* row 3 toggled on */
	g_list_free(sel);
	destroy_window(window);

	/* Alt+Left from inside a scrolled ListBox page pops the navigation view
	 * (GtkScrolledWindow must not consume the Alt-modified arrow). */
	AdwNavigationView *nav = ADW_NAVIGATION_VIEW(adw_navigation_view_new());
	adw_navigation_view_set_animate_transitions(nav, FALSE);
	GtkWidget *p1_box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
	GtkWidget *p1_label = gtk_label_new("One");
	gtk_box_append(GTK_BOX(p1_box), p1_label);
	AdwNavigationPage *page1 =
		adw_navigation_page_new_with_tag(p1_box, "One", "one");
	GtkWidget *p2_box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
	GtkWidget *lb = gtk_list_box_new();
	for (int i = 0; i < 4; i++) {
		GtkWidget *row = gtk_list_box_row_new();
		GtkWidget *label = gtk_label_new("Item");
		gtk_widget_set_size_request(label, -1, 28);
		gtk_list_box_row_set_child(GTK_LIST_BOX_ROW(row), label);
		gtk_list_box_append(GTK_LIST_BOX(lb), row);
	}
	GtkWidget *sw2 = gtk_scrolled_window_new();
	gtk_widget_set_vexpand(sw2, TRUE);
	gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(sw2), GTK_POLICY_NEVER,
				       GTK_POLICY_AUTOMATIC);
	gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(sw2), lb);
	gtk_box_append(GTK_BOX(p2_box), sw2);
	AdwNavigationPage *page2 =
		adw_navigation_page_new_with_tag(p2_box, "Two", "two");
	adw_navigation_view_add(nav, page1);
	adw_navigation_view_add(nav, page2);
	GtkWidget *win2 = present_window(GTK_WIDGET(nav), 240, 220, &surface);
	settle();
	adw_navigation_view_push(nav, page2);
	settle();
	CHECK(adw_navigation_view_get_visible_page(nav) == page2);
	/* Focus moves to the list box (or a widget inside page2). */
	GtkRoot *r2 = GTK_ROOT(win2);
	GtkWidget *focus2 = gtk_root_get_focus(r2);
	CHECK(focus2 != NULL);
	GtkAdjustment *hadj =
		gtk_scrolled_window_get_hadjustment(GTK_SCROLLED_WINDOW(sw2));
	double hval = hadj ? gtk_adjustment_get_value(hadj) : 0.0;
	inject_key_full(surface, GDK_KEY_Left, GDK_ALT_MASK);
	CHECK(adw_navigation_view_get_visible_page(nav) == page1);
	if (hadj)
		CHECK(fabs(gtk_adjustment_get_value(hadj) - hval) < 0.01);
	destroy_window(win2);

	/* can_pop=FALSE swallows navigation shortcuts instead of propagating to a
	 * parent navigation view. */
	GtkWidget *win3 = gtk_window_new();
	AdwNavigationView *outer_nav = ADW_NAVIGATION_VIEW(adw_navigation_view_new());
	AdwNavigationView *inner_nav = ADW_NAVIGATION_VIEW(adw_navigation_view_new());
	adw_navigation_view_set_animate_transitions(outer_nav, FALSE);
	adw_navigation_view_set_animate_transitions(inner_nav, FALSE);
	AdwNavigationPage *outer_root = adw_navigation_page_new_with_tag(
		gtk_label_new("outer root"), "Outer root", "oroot");
	GtkWidget *outer2_box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
	GtkWidget *inner_root_btn = gtk_button_new_with_label("Inner root");
	gtk_box_append(GTK_BOX(outer2_box), GTK_WIDGET(inner_nav));
	AdwNavigationPage *outer2 =
		adw_navigation_page_new_with_tag(outer2_box, "Outer 2", "o2");
	AdwNavigationPage *inner_root =
		adw_navigation_page_new_with_tag(inner_root_btn, "Inner root", "ir");
	GtkWidget *inner2_box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
	GtkWidget *inner2_btn = gtk_button_new_with_label("Inner 2");
	gtk_box_append(GTK_BOX(inner2_box), inner2_btn);
	AdwNavigationPage *inner2 =
		adw_navigation_page_new_with_tag(inner2_box, "Inner 2", "i2");
	adw_navigation_page_set_can_pop(inner2, FALSE);
	adw_navigation_view_add(inner_nav, inner_root);
	adw_navigation_view_add(inner_nav, inner2);
	adw_navigation_view_add(outer_nav, outer_root);
	adw_navigation_view_add(outer_nav, outer2);
	gtk_window_set_child(GTK_WINDOW(win3), GTK_WIDGET(outer_nav));
	GdkSurface *surf3 = NULL;
	gtk_window_set_default_size(GTK_WINDOW(win3), 240, 200);
	gtk_window_present(GTK_WINDOW(win3));
	sync_display();
	surf3 = gtk_native_get_surface(GTK_NATIVE(win3));
	settle();
	adw_navigation_view_push(outer_nav, outer2);
	settle();
	gtk_widget_grab_focus(inner_root_btn);
	settle();
	adw_navigation_view_push(inner_nav, inner2);
	settle();
	CHECK(adw_navigation_view_get_visible_page(outer_nav) == outer2);
	CHECK(adw_navigation_view_get_visible_page(inner_nav) == inner2);
	CHECK(gtk_root_get_focus(GTK_ROOT(win3)) == inner2_btn);
	/* can_pop=false swallows Alt+Left; outer stays on outer2. */
	inject_key_full(surf3, GDK_KEY_Left, GDK_ALT_MASK);
	CHECK(adw_navigation_view_get_visible_page(inner_nav) == inner2);
	CHECK(adw_navigation_view_get_visible_page(outer_nav) == outer2);
	adw_navigation_page_set_can_pop(inner2, TRUE);
	inject_key_full(surf3, GDK_KEY_Left, GDK_ALT_MASK);
	CHECK(adw_navigation_view_get_visible_page(inner_nav) == inner_root);
	CHECK(adw_navigation_view_get_visible_page(outer_nav) == outer2);
	/* Inner is now at its root (cannot pop), so Alt+Left bubbles to outer. */
	CHECK(gtk_root_get_focus(GTK_ROOT(win3)) == inner_root_btn);
	inject_key_full(surf3, GDK_KEY_Left, GDK_ALT_MASK);
	CHECK(adw_navigation_view_get_visible_page(outer_nav) == outer_root);
	destroy_window(win3);
}

int main(void)
{
	if (!gtk_init_check())
		return 77;
	adw_init();
	test_navigation_alt_left_and_focus();
	test_activation_and_escape();
	test_listbox_keyboard();
	test_listview_keyboard();
	test_columnview_keyboard();
	test_modifier_and_scroll_navigation();
	if (failures) {
		fprintf(stderr, "%d failure(s)\n", failures);
		return 1;
	}
	printf("keyboard-nav: all checks passed\n");
	return 0;
}
