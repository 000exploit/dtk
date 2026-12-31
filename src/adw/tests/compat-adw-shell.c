/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * Shared source-compatibility and runtime probe for the Adwaita shell,
 * layout, navigation and style manager widgets.
 *
 * The same source is compiled and executed against:
 *   - DTK libadwaita-1 + DTK libgtk-4 (headless backend), and
 *   - real upstream libadwaita-1 + GTK 4 (Wayland display; skips with 77
 *     when no display is available).
 *
 * Only documented upstream libadwaita 1.10 / GTK 4 API is used unguarded.
 * DTK-specific extensions are guarded with DTK_ADW_COMPAT_DTK.
 */
#include <adwaita.h>
#include <gtk/gtk.h>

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
	if (!window)
		return;
	gtk_window_destroy(GTK_WINDOW(window));
}

static void test_version_and_init(void)
{
	CHECK(adw_get_major_version() == 1);
	CHECK(adw_get_minor_version() >= 4);
	CHECK(adw_is_initialized());

	GtkWidget *bin = adw_bin_new();
	CHECK(ADW_IS_BIN(bin));
	GtkWidget *child = gtk_label_new("hello");
	adw_bin_set_child(ADW_BIN(bin), child);
	CHECK(adw_bin_get_child(ADW_BIN(bin)) == child);
	CHECK(gtk_widget_get_parent(child) == bin);
	adw_bin_set_child(ADW_BIN(bin), NULL);
	CHECK(adw_bin_get_child(ADW_BIN(bin)) == NULL);
	destroy_widget(bin);
}

static void test_containers(void)
{
	/* Clamp */
	GtkWidget *clamp = adw_clamp_new();
	CHECK(ADW_IS_CLAMP(clamp));
	GtkWidget *child = gtk_label_new("clamped");
	adw_clamp_set_child(ADW_CLAMP(clamp), child);
	CHECK(adw_clamp_get_child(ADW_CLAMP(clamp)) == child);
	CHECK(adw_clamp_get_maximum_size(ADW_CLAMP(clamp)) == 600);
	CHECK(adw_clamp_get_tightening_threshold(ADW_CLAMP(clamp)) == 400);
	adw_clamp_set_maximum_size(ADW_CLAMP(clamp), 320);
	adw_clamp_set_tightening_threshold(ADW_CLAMP(clamp), 200);
	CHECK(adw_clamp_get_maximum_size(ADW_CLAMP(clamp)) == 320);
	CHECK(adw_clamp_get_tightening_threshold(ADW_CLAMP(clamp)) == 200);
	adw_clamp_set_unit(ADW_CLAMP(clamp), ADW_LENGTH_UNIT_SP);
	CHECK(adw_clamp_get_unit(ADW_CLAMP(clamp)) == ADW_LENGTH_UNIT_SP);
	CHECK(g_strcmp0(gtk_widget_get_css_name(clamp), "clamp") == 0);
	destroy_widget(clamp);

	GtkWidget *clamp_scroll = adw_clamp_scrollable_new();
	CHECK(ADW_IS_CLAMP_SCROLLABLE(clamp_scroll));
#ifdef DTK_ADW_COMPAT_DTK
	GtkWidget *sc = gtk_label_new("scroll");
	adw_clamp_scrollable_set_child(ADW_CLAMP_SCROLLABLE(clamp_scroll), sc);
	CHECK(adw_clamp_scrollable_get_child(ADW_CLAMP_SCROLLABLE(clamp_scroll)) == sc);
#endif
	adw_clamp_scrollable_set_maximum_size(ADW_CLAMP_SCROLLABLE(clamp_scroll), 500);
	adw_clamp_scrollable_set_tightening_threshold(ADW_CLAMP_SCROLLABLE(clamp_scroll),
						      300);
	CHECK(adw_clamp_scrollable_get_maximum_size(ADW_CLAMP_SCROLLABLE(clamp_scroll)) ==
	      500);
	CHECK(adw_clamp_scrollable_get_tightening_threshold(
		      ADW_CLAMP_SCROLLABLE(clamp_scroll)) == 300);
	adw_clamp_scrollable_set_unit(ADW_CLAMP_SCROLLABLE(clamp_scroll),
				      ADW_LENGTH_UNIT_PT);
	CHECK(adw_clamp_scrollable_get_unit(ADW_CLAMP_SCROLLABLE(clamp_scroll)) ==
	      ADW_LENGTH_UNIT_PT);
	destroy_widget(clamp_scroll);

	/* Status page */
	GtkWidget *page = adw_status_page_new();
	CHECK(ADW_IS_STATUS_PAGE(page));
	adw_status_page_set_title(ADW_STATUS_PAGE(page), "No results");
	CHECK(g_strcmp0(adw_status_page_get_title(ADW_STATUS_PAGE(page)), "No results") ==
	      0);
	adw_status_page_set_description(ADW_STATUS_PAGE(page), "Try another search");
	CHECK(g_strcmp0(adw_status_page_get_description(ADW_STATUS_PAGE(page)),
			"Try another search") == 0);
	adw_status_page_set_icon_name(ADW_STATUS_PAGE(page), "system-search-symbolic");
	CHECK(g_strcmp0(adw_status_page_get_icon_name(ADW_STATUS_PAGE(page)),
			"system-search-symbolic") == 0);
	GtkWidget *sp_child = gtk_button_new_with_label("Retry");
	adw_status_page_set_child(ADW_STATUS_PAGE(page), sp_child);
	CHECK(adw_status_page_get_child(ADW_STATUS_PAGE(page)) == sp_child);
	destroy_widget(page);

	/* Spinner */
	GtkWidget *spinner = adw_spinner_new();
	CHECK(ADW_IS_SPINNER(spinner));
	destroy_widget(spinner);

	/* Banner */
	GtkWidget *banner = adw_banner_new("Update available");
	CHECK(ADW_IS_BANNER(banner));
	CHECK(g_strcmp0(adw_banner_get_title(ADW_BANNER(banner)), "Update available") == 0);
	adw_banner_set_title(ADW_BANNER(banner), "New title");
	CHECK(g_strcmp0(adw_banner_get_title(ADW_BANNER(banner)), "New title") == 0);
	adw_banner_set_button_label(ADW_BANNER(banner), "Install");
	CHECK(g_strcmp0(adw_banner_get_button_label(ADW_BANNER(banner)), "Install") == 0);
	CHECK(!adw_banner_get_revealed(ADW_BANNER(banner)));
	adw_banner_set_revealed(ADW_BANNER(banner), TRUE);
	CHECK(adw_banner_get_revealed(ADW_BANNER(banner)));
	adw_banner_set_use_markup(ADW_BANNER(banner), FALSE);
	CHECK(!adw_banner_get_use_markup(ADW_BANNER(banner)));
	adw_banner_set_button_style(ADW_BANNER(banner), ADW_BANNER_BUTTON_SUGGESTED);
	CHECK(adw_banner_get_button_style(ADW_BANNER(banner)) ==
	      ADW_BANNER_BUTTON_SUGGESTED);
	CHECK(g_signal_lookup("button-clicked", ADW_TYPE_BANNER) != 0);
	destroy_widget(banner);

	/* Avatar */
	GtkWidget *avatar = adw_avatar_new(48, "Ada Lovelace", TRUE);
	CHECK(ADW_IS_AVATAR(avatar));
	CHECK(adw_avatar_get_size(ADW_AVATAR(avatar)) == 48);
	CHECK(g_strcmp0(adw_avatar_get_text(ADW_AVATAR(avatar)), "Ada Lovelace") == 0);
	CHECK(adw_avatar_get_show_initials(ADW_AVATAR(avatar)));
	adw_avatar_set_size(ADW_AVATAR(avatar), 40);
	CHECK(adw_avatar_get_size(ADW_AVATAR(avatar)) == 40);
	adw_avatar_set_text(ADW_AVATAR(avatar), "Grace Hopper");
	CHECK(g_strcmp0(adw_avatar_get_text(ADW_AVATAR(avatar)), "Grace Hopper") == 0);
	adw_avatar_set_icon_name(ADW_AVATAR(avatar), "avatar-default-symbolic");
	CHECK(g_strcmp0(adw_avatar_get_icon_name(ADW_AVATAR(avatar)),
			"avatar-default-symbolic") == 0);
	adw_avatar_set_show_initials(ADW_AVATAR(avatar), FALSE);
	CHECK(!adw_avatar_get_show_initials(ADW_AVATAR(avatar)));
#ifdef DTK_ADW_COMPAT_DTK
	GdkTexture *tex = adw_avatar_draw_to_texture(ADW_AVATAR(avatar), 2);
	CHECK(tex != NULL);
	if (tex) {
		CHECK(gdk_texture_get_width(tex) == 80);
		CHECK(gdk_texture_get_height(tex) == 80);
		g_object_unref(tex);
	}
#endif
	destroy_widget(avatar);

	/* Button content */
	GtkWidget *content = adw_button_content_new();
	CHECK(ADW_IS_BUTTON_CONTENT(content));
	adw_button_content_set_label(ADW_BUTTON_CONTENT(content), "Open");
	adw_button_content_set_icon_name(ADW_BUTTON_CONTENT(content), "document-open-symbolic");
	adw_button_content_set_use_underline(ADW_BUTTON_CONTENT(content), TRUE);
	CHECK(g_strcmp0(adw_button_content_get_label(ADW_BUTTON_CONTENT(content)), "Open") ==
	      0);
	CHECK(g_strcmp0(adw_button_content_get_icon_name(ADW_BUTTON_CONTENT(content)),
			"document-open-symbolic") == 0);
	CHECK(adw_button_content_get_use_underline(ADW_BUTTON_CONTENT(content)));
	adw_button_content_set_can_shrink(ADW_BUTTON_CONTENT(content), TRUE);
	CHECK(adw_button_content_get_can_shrink(ADW_BUTTON_CONTENT(content)));
	destroy_widget(content);

	/* Preferences row / Button row */
	GtkWidget *prow = adw_preferences_row_new();
	CHECK(ADW_IS_PREFERENCES_ROW(prow));
	adw_preferences_row_set_title(ADW_PREFERENCES_ROW(prow), "Row title");
	CHECK(g_strcmp0(adw_preferences_row_get_title(ADW_PREFERENCES_ROW(prow)),
			"Row title") == 0);
	adw_preferences_row_set_use_underline(ADW_PREFERENCES_ROW(prow), TRUE);
	CHECK(adw_preferences_row_get_use_underline(ADW_PREFERENCES_ROW(prow)));
	adw_preferences_row_set_title_selectable(ADW_PREFERENCES_ROW(prow), TRUE);
	CHECK(adw_preferences_row_get_title_selectable(ADW_PREFERENCES_ROW(prow)));
	adw_preferences_row_set_use_markup(ADW_PREFERENCES_ROW(prow), FALSE);
	CHECK(!adw_preferences_row_get_use_markup(ADW_PREFERENCES_ROW(prow)));
	destroy_widget(prow);

	GtkWidget *brow = adw_button_row_new();
	CHECK(ADW_IS_BUTTON_ROW(brow));
	adw_preferences_row_set_title(ADW_PREFERENCES_ROW(brow), "Go");
	CHECK(g_strcmp0(adw_preferences_row_get_title(ADW_PREFERENCES_ROW(brow)), "Go") == 0);
	adw_button_row_set_start_icon_name(ADW_BUTTON_ROW(brow), "go-previous-symbolic");
	adw_button_row_set_end_icon_name(ADW_BUTTON_ROW(brow), "go-next-symbolic");
	CHECK(g_strcmp0(adw_button_row_get_start_icon_name(ADW_BUTTON_ROW(brow)),
			"go-previous-symbolic") == 0);
	CHECK(g_strcmp0(adw_button_row_get_end_icon_name(ADW_BUTTON_ROW(brow)),
			"go-next-symbolic") == 0);
	CHECK(g_signal_lookup("activated", ADW_TYPE_BUTTON_ROW) != 0);
	destroy_widget(brow);

	/* Window title */
	GtkWidget *title = adw_window_title_new("Title", "Subtitle");
	CHECK(ADW_IS_WINDOW_TITLE(title));
	CHECK(g_strcmp0(adw_window_title_get_title(ADW_WINDOW_TITLE(title)), "Title") == 0);
	CHECK(g_strcmp0(adw_window_title_get_subtitle(ADW_WINDOW_TITLE(title)),
			"Subtitle") == 0);
	adw_window_title_set_title(ADW_WINDOW_TITLE(title), "New title");
	adw_window_title_set_subtitle(ADW_WINDOW_TITLE(title), NULL);
	CHECK(g_strcmp0(adw_window_title_get_title(ADW_WINDOW_TITLE(title)), "New title") ==
	      0);
	CHECK(adw_window_title_get_subtitle(ADW_WINDOW_TITLE(title)) == NULL ||
	      g_strcmp0(adw_window_title_get_subtitle(ADW_WINDOW_TITLE(title)), "") == 0);
	destroy_widget(title);
}

static void test_wrap_box(void)
{
	GtkWidget *wrap = adw_wrap_box_new();
	CHECK(ADW_IS_WRAP_BOX(wrap));
	CHECK(adw_wrap_box_get_child_spacing(ADW_WRAP_BOX(wrap)) == 0);
	adw_wrap_box_set_child_spacing(ADW_WRAP_BOX(wrap), 6);
	CHECK(adw_wrap_box_get_child_spacing(ADW_WRAP_BOX(wrap)) == 6);
	adw_wrap_box_set_line_spacing(ADW_WRAP_BOX(wrap), 4);
	CHECK(adw_wrap_box_get_line_spacing(ADW_WRAP_BOX(wrap)) == 4);
	adw_wrap_box_set_align(ADW_WRAP_BOX(wrap), 0.5f);
	CHECK(adw_wrap_box_get_align(ADW_WRAP_BOX(wrap)) > 0.49f);
	adw_wrap_box_set_justify(ADW_WRAP_BOX(wrap), ADW_JUSTIFY_SPREAD);
	CHECK(adw_wrap_box_get_justify(ADW_WRAP_BOX(wrap)) == ADW_JUSTIFY_SPREAD);
	adw_wrap_box_set_justify_last_line(ADW_WRAP_BOX(wrap), TRUE);
	CHECK(adw_wrap_box_get_justify_last_line(ADW_WRAP_BOX(wrap)));
	adw_wrap_box_set_line_homogeneous(ADW_WRAP_BOX(wrap), TRUE);
	CHECK(adw_wrap_box_get_line_homogeneous(ADW_WRAP_BOX(wrap)));
	adw_wrap_box_set_natural_line_length(ADW_WRAP_BOX(wrap), 200);
	CHECK(adw_wrap_box_get_natural_line_length(ADW_WRAP_BOX(wrap)) == 200);
	adw_wrap_box_set_wrap_reverse(ADW_WRAP_BOX(wrap), TRUE);
	CHECK(adw_wrap_box_get_wrap_reverse(ADW_WRAP_BOX(wrap)));
	adw_wrap_box_set_wrap_policy(ADW_WRAP_BOX(wrap), ADW_WRAP_MINIMUM);
	CHECK(adw_wrap_box_get_wrap_policy(ADW_WRAP_BOX(wrap)) == ADW_WRAP_MINIMUM);
	adw_wrap_box_set_pack_direction(ADW_WRAP_BOX(wrap), ADW_PACK_END_TO_START);
	CHECK(adw_wrap_box_get_pack_direction(ADW_WRAP_BOX(wrap)) ==
	      ADW_PACK_END_TO_START);

	GtkWidget *a = gtk_label_new("A");
	GtkWidget *b = gtk_label_new("B");
	GtkWidget *c = gtk_label_new("C");
	adw_wrap_box_append(ADW_WRAP_BOX(wrap), a);
	adw_wrap_box_append(ADW_WRAP_BOX(wrap), b);
	adw_wrap_box_prepend(ADW_WRAP_BOX(wrap), c);
	CHECK(gtk_widget_get_parent(a) == wrap);
	CHECK(gtk_widget_get_parent(b) == wrap);
	CHECK(gtk_widget_get_parent(c) == wrap);
	adw_wrap_box_reorder_child_after(ADW_WRAP_BOX(wrap), c, a);
	adw_wrap_box_remove(ADW_WRAP_BOX(wrap), b);
	adw_wrap_box_remove_all(ADW_WRAP_BOX(wrap));
	destroy_widget(wrap);
}

static void test_toggle_group(void)
{
	GtkWidget *group = adw_toggle_group_new();
	CHECK(ADW_IS_TOGGLE_GROUP(group));
	CHECK(adw_toggle_group_get_n_toggles(ADW_TOGGLE_GROUP(group)) == 0);
	CHECK(adw_toggle_group_get_active(ADW_TOGGLE_GROUP(group)) == G_MAXUINT);

	AdwToggle *t1 = adw_toggle_new();
	adw_toggle_set_name(t1, "one");
	adw_toggle_set_label(t1, "One");
	adw_toggle_set_icon_name(t1, "document-open-symbolic");
	adw_toggle_set_tooltip(t1, "First");
	adw_toggle_set_use_underline(t1, TRUE);
	CHECK(g_strcmp0(adw_toggle_get_name(t1), "one") == 0);
	CHECK(g_strcmp0(adw_toggle_get_label(t1), "One") == 0);
	CHECK(g_strcmp0(adw_toggle_get_icon_name(t1), "document-open-symbolic") == 0);
	CHECK(g_strcmp0(adw_toggle_get_tooltip(t1), "First") == 0);
	CHECK(adw_toggle_get_use_underline(t1));
	CHECK(adw_toggle_get_enabled(t1));
	CHECK(adw_toggle_get_index(t1) == G_MAXUINT);
	adw_toggle_group_add(ADW_TOGGLE_GROUP(group), t1);
	CHECK(adw_toggle_get_index(t1) == 0);
	CHECK(adw_toggle_group_get_n_toggles(ADW_TOGGLE_GROUP(group)) == 1);
	CHECK(adw_toggle_group_get_active(ADW_TOGGLE_GROUP(group)) == 0);
	CHECK(g_strcmp0(adw_toggle_group_get_active_name(ADW_TOGGLE_GROUP(group)),
			"one") == 0);
	CHECK(adw_toggle_group_get_toggle(ADW_TOGGLE_GROUP(group), 0) == t1);
	CHECK(adw_toggle_group_get_toggle_by_name(ADW_TOGGLE_GROUP(group), "one") == t1);

	AdwToggle *t2 = adw_toggle_new();
	adw_toggle_set_name(t2, "two");
	adw_toggle_set_label(t2, "Two");
	adw_toggle_group_add(ADW_TOGGLE_GROUP(group), t2);
	CHECK(adw_toggle_group_get_n_toggles(ADW_TOGGLE_GROUP(group)) == 2);
	CHECK(adw_toggle_group_get_active(ADW_TOGGLE_GROUP(group)) == 0);
	adw_toggle_group_set_active_name(ADW_TOGGLE_GROUP(group), "two");
	CHECK(adw_toggle_group_get_active(ADW_TOGGLE_GROUP(group)) == 1);
	CHECK(g_strcmp0(adw_toggle_group_get_active_name(ADW_TOGGLE_GROUP(group)),
			"two") == 0);
	adw_toggle_set_enabled(t2, FALSE);
	CHECK(!adw_toggle_get_enabled(t2));
	adw_toggle_group_set_active(ADW_TOGGLE_GROUP(group), 0);
	CHECK(adw_toggle_group_get_active(ADW_TOGGLE_GROUP(group)) == 0);
	adw_toggle_group_set_homogeneous(ADW_TOGGLE_GROUP(group), TRUE);
	CHECK(adw_toggle_group_get_homogeneous(ADW_TOGGLE_GROUP(group)));
	adw_toggle_group_set_can_shrink(ADW_TOGGLE_GROUP(group), FALSE);
	CHECK(!adw_toggle_group_get_can_shrink(ADW_TOGGLE_GROUP(group)));
	adw_toggle_group_remove_all(ADW_TOGGLE_GROUP(group));
	CHECK(adw_toggle_group_get_n_toggles(ADW_TOGGLE_GROUP(group)) == 0);
	CHECK(adw_toggle_group_get_active(ADW_TOGGLE_GROUP(group)) == G_MAXUINT);
	destroy_widget(group);
}

static void test_carousel(void)
{
	GtkWidget *carousel = adw_carousel_new();
	CHECK(ADW_IS_CAROUSEL(carousel));
	CHECK(adw_carousel_get_n_pages(ADW_CAROUSEL(carousel)) == 0);
	GtkWidget *p1 = gtk_label_new("page 1");
	GtkWidget *p2 = gtk_label_new("page 2");
	GtkWidget *p3 = gtk_label_new("page 3");
	adw_carousel_append(ADW_CAROUSEL(carousel), p1);
	adw_carousel_append(ADW_CAROUSEL(carousel), p2);
	adw_carousel_insert(ADW_CAROUSEL(carousel), p3, 1);
	CHECK(adw_carousel_get_n_pages(ADW_CAROUSEL(carousel)) == 3);
	CHECK(adw_carousel_get_nth_page(ADW_CAROUSEL(carousel), 0) == p1);
	CHECK(adw_carousel_get_nth_page(ADW_CAROUSEL(carousel), 1) == p3);
	CHECK(adw_carousel_get_nth_page(ADW_CAROUSEL(carousel), 2) == p2);
	adw_carousel_reorder(ADW_CAROUSEL(carousel), p3, 2);
	CHECK(adw_carousel_get_nth_page(ADW_CAROUSEL(carousel), 1) == p2);
	CHECK(adw_carousel_get_nth_page(ADW_CAROUSEL(carousel), 2) == p3);
	CHECK(adw_carousel_get_interactive(ADW_CAROUSEL(carousel)));
	adw_carousel_set_interactive(ADW_CAROUSEL(carousel), FALSE);
	CHECK(!adw_carousel_get_interactive(ADW_CAROUSEL(carousel)));
	adw_carousel_set_spacing(ADW_CAROUSEL(carousel), 12);
	CHECK(adw_carousel_get_spacing(ADW_CAROUSEL(carousel)) == 12);
	adw_carousel_set_allow_mouse_drag(ADW_CAROUSEL(carousel), FALSE);
	CHECK(!adw_carousel_get_allow_mouse_drag(ADW_CAROUSEL(carousel)));
	adw_carousel_set_allow_scroll_wheel(ADW_CAROUSEL(carousel), FALSE);
	CHECK(!adw_carousel_get_allow_scroll_wheel(ADW_CAROUSEL(carousel)));
	adw_carousel_set_allow_long_swipes(ADW_CAROUSEL(carousel), TRUE);
	CHECK(adw_carousel_get_allow_long_swipes(ADW_CAROUSEL(carousel)));
	adw_carousel_set_reveal_duration(ADW_CAROUSEL(carousel), 150);
	CHECK(adw_carousel_get_reveal_duration(ADW_CAROUSEL(carousel)) == 150);
	CHECK(g_signal_lookup("page-changed", ADW_TYPE_CAROUSEL) != 0);
	adw_carousel_scroll_to(ADW_CAROUSEL(carousel), p2, FALSE);
	adw_carousel_remove(ADW_CAROUSEL(carousel), p2);
	CHECK(adw_carousel_get_n_pages(ADW_CAROUSEL(carousel)) == 2);
	destroy_widget(carousel);
}

static void test_toolbar_and_header(void)
{
	GtkWidget *tv = adw_toolbar_view_new();
	CHECK(ADW_IS_TOOLBAR_VIEW(tv));
	GtkWidget *content = gtk_label_new("content");
	adw_toolbar_view_set_content(ADW_TOOLBAR_VIEW(tv), content);
	CHECK(adw_toolbar_view_get_content(ADW_TOOLBAR_VIEW(tv)) == content);
	GtkWidget *top = adw_header_bar_new();
	GtkWidget *top2 = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
	GtkWidget *bottom = gtk_label_new("bottom");
	adw_toolbar_view_add_top_bar(ADW_TOOLBAR_VIEW(tv), top);
	adw_toolbar_view_add_top_bar(ADW_TOOLBAR_VIEW(tv), top2);
	adw_toolbar_view_add_bottom_bar(ADW_TOOLBAR_VIEW(tv), bottom);
	CHECK(adw_toolbar_view_get_top_bar_style(ADW_TOOLBAR_VIEW(tv)) == ADW_TOOLBAR_FLAT);
	adw_toolbar_view_set_top_bar_style(ADW_TOOLBAR_VIEW(tv), ADW_TOOLBAR_RAISED);
	CHECK(adw_toolbar_view_get_top_bar_style(ADW_TOOLBAR_VIEW(tv)) ==
	      ADW_TOOLBAR_RAISED);
	adw_toolbar_view_set_bottom_bar_style(ADW_TOOLBAR_VIEW(tv),
					      ADW_TOOLBAR_RAISED_BORDER);
	CHECK(adw_toolbar_view_get_bottom_bar_style(ADW_TOOLBAR_VIEW(tv)) ==
	      ADW_TOOLBAR_RAISED_BORDER);
	CHECK(adw_toolbar_view_get_reveal_top_bars(ADW_TOOLBAR_VIEW(tv)));
	CHECK(adw_toolbar_view_get_reveal_bottom_bars(ADW_TOOLBAR_VIEW(tv)));
	adw_toolbar_view_set_reveal_top_bars(ADW_TOOLBAR_VIEW(tv), FALSE);
	CHECK(!adw_toolbar_view_get_reveal_top_bars(ADW_TOOLBAR_VIEW(tv)));
	adw_toolbar_view_set_reveal_top_bars(ADW_TOOLBAR_VIEW(tv), TRUE);
	adw_toolbar_view_set_reveal_bottom_bars(ADW_TOOLBAR_VIEW(tv), FALSE);
	CHECK(!adw_toolbar_view_get_reveal_bottom_bars(ADW_TOOLBAR_VIEW(tv)));
	adw_toolbar_view_set_reveal_bottom_bars(ADW_TOOLBAR_VIEW(tv), TRUE);
	adw_toolbar_view_set_extend_content_to_top_edge(ADW_TOOLBAR_VIEW(tv), TRUE);
	CHECK(adw_toolbar_view_get_extend_content_to_top_edge(ADW_TOOLBAR_VIEW(tv)));
	adw_toolbar_view_set_extend_content_to_bottom_edge(ADW_TOOLBAR_VIEW(tv), TRUE);
	CHECK(adw_toolbar_view_get_extend_content_to_bottom_edge(ADW_TOOLBAR_VIEW(tv)));
	adw_toolbar_view_remove(ADW_TOOLBAR_VIEW(tv), top2);

	GtkWidget *hb = ADW_IS_HEADER_BAR(top) ? top : adw_header_bar_new();
	CHECK(ADW_IS_HEADER_BAR(hb));
	GtkWidget *start = gtk_button_new_from_icon_name("go-previous-symbolic");
	GtkWidget *end = gtk_button_new_from_icon_name("open-menu-symbolic");
	adw_header_bar_pack_start(ADW_HEADER_BAR(hb), start);
	adw_header_bar_pack_end(ADW_HEADER_BAR(hb), end);
	CHECK(gtk_widget_get_ancestor(start, ADW_TYPE_HEADER_BAR) == hb);
	CHECK(gtk_widget_get_ancestor(end, ADW_TYPE_HEADER_BAR) == hb);
	GtkWidget *wt = adw_window_title_new("Title", "Subtitle");
	adw_header_bar_set_title_widget(ADW_HEADER_BAR(hb), wt);
	CHECK(adw_header_bar_get_title_widget(ADW_HEADER_BAR(hb)) == wt);
	adw_header_bar_set_title_widget(ADW_HEADER_BAR(hb), NULL);
	CHECK(adw_header_bar_get_title_widget(ADW_HEADER_BAR(hb)) == NULL);
	CHECK(adw_header_bar_get_show_start_title_buttons(ADW_HEADER_BAR(hb)));
	adw_header_bar_set_show_start_title_buttons(ADW_HEADER_BAR(hb), FALSE);
	CHECK(!adw_header_bar_get_show_start_title_buttons(ADW_HEADER_BAR(hb)));
	CHECK(adw_header_bar_get_show_end_title_buttons(ADW_HEADER_BAR(hb)));
	adw_header_bar_set_show_end_title_buttons(ADW_HEADER_BAR(hb), FALSE);
	CHECK(!adw_header_bar_get_show_end_title_buttons(ADW_HEADER_BAR(hb)));
	adw_header_bar_set_show_back_button(ADW_HEADER_BAR(hb), FALSE);
	CHECK(!adw_header_bar_get_show_back_button(ADW_HEADER_BAR(hb)));
	adw_header_bar_set_decoration_layout(ADW_HEADER_BAR(hb), ":minimize,close");
	CHECK(g_strcmp0(adw_header_bar_get_decoration_layout(ADW_HEADER_BAR(hb)),
			":minimize,close") == 0);
	adw_header_bar_set_centering_policy(ADW_HEADER_BAR(hb),
					    ADW_CENTERING_POLICY_STRICT);
	CHECK(adw_header_bar_get_centering_policy(ADW_HEADER_BAR(hb)) ==
	      ADW_CENTERING_POLICY_STRICT);
	adw_header_bar_set_show_title(ADW_HEADER_BAR(hb), FALSE);
	CHECK(!adw_header_bar_get_show_title(ADW_HEADER_BAR(hb)));
	adw_header_bar_remove(ADW_HEADER_BAR(hb), start);
	destroy_widget(tv);
}

static void test_navigation(void)
{
	AdwNavigationView *nv = ADW_NAVIGATION_VIEW(adw_navigation_view_new());
	CHECK(nv != NULL);
	CHECK(adw_navigation_view_get_visible_page(nv) == NULL);
	CHECK(!adw_navigation_view_pop(nv));
	CHECK(adw_navigation_view_get_animate_transitions(nv));
	CHECK(adw_navigation_view_get_pop_on_escape(nv));
	adw_navigation_view_set_animate_transitions(nv, FALSE);
	CHECK(!adw_navigation_view_get_animate_transitions(nv));
	adw_navigation_view_set_pop_on_escape(nv, FALSE);
	CHECK(!adw_navigation_view_get_pop_on_escape(nv));
	adw_navigation_view_set_hhomogeneous(nv, TRUE);
	CHECK(adw_navigation_view_get_hhomogeneous(nv));
	adw_navigation_view_set_vhomogeneous(nv, TRUE);
	CHECK(adw_navigation_view_get_vhomogeneous(nv));

	AdwNavigationPage *p1 = adw_navigation_page_new_with_tag(
		gtk_label_new("root"), "Root", "root");
	AdwNavigationPage *p2 = adw_navigation_page_new(gtk_label_new("second"), "Second");
	AdwNavigationPage *p3 = adw_navigation_page_new_with_tag(
		gtk_label_new("third"), "Third", "third");
	CHECK(ADW_IS_NAVIGATION_PAGE(p1));
	CHECK(g_strcmp0(adw_navigation_page_get_title(p1), "Root") == 0);
	CHECK(g_strcmp0(adw_navigation_page_get_tag(p1), "root") == 0);
	CHECK(adw_navigation_page_get_can_pop(p1));
	adw_navigation_page_set_can_pop(p2, FALSE);
	CHECK(!adw_navigation_page_get_can_pop(p2));
	adw_navigation_page_set_can_pop(p2, TRUE);
	adw_navigation_view_add(nv, p1);
	adw_navigation_view_add(nv, p3);
	CHECK(adw_navigation_view_get_visible_page(nv) == p1);
	CHECK(g_strcmp0(adw_navigation_view_get_visible_page_tag(nv), "root") == 0);
	CHECK(adw_navigation_view_find_page(nv, "third") == p3);
	CHECK(adw_navigation_view_find_page(nv, "missing") == NULL);
	CHECK(!adw_navigation_view_pop(nv));

	adw_navigation_view_push(nv, p2);
	CHECK(adw_navigation_view_get_visible_page(nv) == p2);
	CHECK(adw_navigation_view_get_previous_page(nv, p2) == p1);
	adw_navigation_view_push_by_tag(nv, "third");
	CHECK(adw_navigation_view_get_visible_page(nv) == p3);
	CHECK(adw_navigation_view_get_previous_page(nv, p3) == p2);
	CHECK(adw_navigation_view_pop_to_tag(nv, "root"));
	CHECK(adw_navigation_view_get_visible_page(nv) == p1);

	GListModel *stack = adw_navigation_view_get_navigation_stack(nv);
	CHECK(stack != NULL);
	if (stack) {
		CHECK(g_list_model_get_n_items(stack) == 1);
		g_object_unref(stack);
	}
	AdwNavigationPage *pdyn = adw_navigation_page_new(gtk_label_new("dynamic"), "Dynamic");
	adw_navigation_view_push(nv, pdyn);
	const char *tags[] = { "root", "third" };
	adw_navigation_view_replace_with_tags(nv, tags, 2);
	CHECK(adw_navigation_view_get_visible_page(nv) == p3);
	CHECK(adw_navigation_view_pop_to_page(nv, p1));
	CHECK(adw_navigation_view_get_visible_page(nv) == p1);
	/* p2 was dynamic and got destroyed when replaced/popped; don't touch it. */
	destroy_widget(GTK_WIDGET(nv));
}

static void test_split_views(void)
{
	/* NavigationSplitView */
	AdwNavigationSplitView *nsv = ADW_NAVIGATION_SPLIT_VIEW(adw_navigation_split_view_new());
	CHECK(nsv != NULL);
	AdwNavigationPage *sidebar = adw_navigation_page_new(gtk_label_new("Sidebar"), "Sidebar");
	AdwNavigationPage *content = adw_navigation_page_new(gtk_label_new("Content"), "Content");
	adw_navigation_split_view_set_sidebar(nsv, sidebar);
	adw_navigation_split_view_set_content(nsv, content);
	CHECK(adw_navigation_split_view_get_sidebar(nsv) == sidebar);
	CHECK(adw_navigation_split_view_get_content(nsv) == content);
	CHECK(!adw_navigation_split_view_get_collapsed(nsv));
	CHECK(!adw_navigation_split_view_get_show_content(nsv));
	adw_navigation_split_view_set_collapsed(nsv, TRUE);
	CHECK(adw_navigation_split_view_get_collapsed(nsv));
	adw_navigation_split_view_set_show_content(nsv, TRUE);
	CHECK(adw_navigation_split_view_get_show_content(nsv));
	adw_navigation_split_view_set_sidebar_position(nsv, GTK_PACK_END);
	CHECK(adw_navigation_split_view_get_sidebar_position(nsv) == GTK_PACK_END);
	adw_navigation_split_view_set_min_sidebar_width(nsv, 200.0);
	adw_navigation_split_view_set_max_sidebar_width(nsv, 320.0);
	adw_navigation_split_view_set_sidebar_width_fraction(nsv, 0.4);
	CHECK(adw_navigation_split_view_get_min_sidebar_width(nsv) == 200.0);
	CHECK(adw_navigation_split_view_get_max_sidebar_width(nsv) == 320.0);
	CHECK(adw_navigation_split_view_get_sidebar_width_fraction(nsv) == 0.4);
	adw_navigation_split_view_set_sidebar_width_unit(nsv, ADW_LENGTH_UNIT_SP);
	CHECK(adw_navigation_split_view_get_sidebar_width_unit(nsv) == ADW_LENGTH_UNIT_SP);
	destroy_widget(GTK_WIDGET(nsv));

	/* OverlaySplitView */
	AdwOverlaySplitView *osv = ADW_OVERLAY_SPLIT_VIEW(adw_overlay_split_view_new());
	CHECK(osv != NULL);
	GtkWidget *side = gtk_label_new("Sidebar");
	GtkWidget *mainw = gtk_label_new("Content");
	adw_overlay_split_view_set_sidebar(osv, side);
	adw_overlay_split_view_set_content(osv, mainw);
	CHECK(adw_overlay_split_view_get_sidebar(osv) == side);
	CHECK(adw_overlay_split_view_get_content(osv) == mainw);
	CHECK(adw_overlay_split_view_get_show_sidebar(osv));
	CHECK(!adw_overlay_split_view_get_collapsed(osv));
	CHECK(!adw_overlay_split_view_get_pin_sidebar(osv));
	CHECK(adw_overlay_split_view_get_enable_show_gesture(osv));
	adw_overlay_split_view_set_enable_show_gesture(osv, FALSE);
	CHECK(!adw_overlay_split_view_get_enable_show_gesture(osv));
	CHECK(adw_overlay_split_view_get_enable_hide_gesture(osv));
	adw_overlay_split_view_set_enable_hide_gesture(osv, FALSE);
	CHECK(!adw_overlay_split_view_get_enable_hide_gesture(osv));
	adw_overlay_split_view_set_collapsed(osv, TRUE);
	CHECK(adw_overlay_split_view_get_collapsed(osv));
	CHECK(!adw_overlay_split_view_get_show_sidebar(osv));
	adw_overlay_split_view_set_collapsed(osv, FALSE);
	CHECK(!adw_overlay_split_view_get_collapsed(osv));
	CHECK(adw_overlay_split_view_get_show_sidebar(osv));
	adw_overlay_split_view_set_pin_sidebar(osv, TRUE);
	CHECK(adw_overlay_split_view_get_pin_sidebar(osv));
	adw_overlay_split_view_set_show_sidebar(osv, FALSE);
	adw_overlay_split_view_set_collapsed(osv, TRUE);
	CHECK(!adw_overlay_split_view_get_show_sidebar(osv));
	adw_overlay_split_view_set_collapsed(osv, FALSE);
	CHECK(!adw_overlay_split_view_get_show_sidebar(osv));
	adw_overlay_split_view_set_sidebar_position(osv, GTK_PACK_END);
	CHECK(adw_overlay_split_view_get_sidebar_position(osv) == GTK_PACK_END);
	adw_overlay_split_view_set_min_sidebar_width(osv, 210.0);
	adw_overlay_split_view_set_max_sidebar_width(osv, 340.0);
	adw_overlay_split_view_set_sidebar_width_fraction(osv, 0.3);
	CHECK(adw_overlay_split_view_get_min_sidebar_width(osv) == 210.0);
	CHECK(adw_overlay_split_view_get_max_sidebar_width(osv) == 340.0);
	CHECK(adw_overlay_split_view_get_sidebar_width_fraction(osv) == 0.3);
	adw_overlay_split_view_set_sidebar_width_unit(osv, ADW_LENGTH_UNIT_PT);
	CHECK(adw_overlay_split_view_get_sidebar_width_unit(osv) == ADW_LENGTH_UNIT_PT);
	destroy_widget(GTK_WIDGET(osv));
}

static void test_view_stack(void)
{
	AdwViewStack *stack = ADW_VIEW_STACK(adw_view_stack_new());
	CHECK(stack != NULL);
	CHECK(adw_view_stack_get_hhomogeneous(stack));
	CHECK(adw_view_stack_get_vhomogeneous(stack));
	CHECK(adw_view_stack_get_visible_child(stack) == NULL);
	GtkWidget *c1 = gtk_label_new("one");
	GtkWidget *c2 = gtk_label_new("two");
	GtkWidget *c3 = gtk_label_new("three");
	AdwViewStackPage *p1 = adw_view_stack_add_titled(stack, c1, "one", "First");
	AdwViewStackPage *p2 = adw_view_stack_add_titled_with_icon(
		stack, c2, "two", "Second", "document-open-symbolic");
	AdwViewStackPage *p3 = adw_view_stack_add(stack, c3);
	CHECK(p1 && p2 && p3);
	CHECK(adw_view_stack_get_page(stack, c1) == p1);
	CHECK(adw_view_stack_get_child_by_name(stack, "two") == c2);
	CHECK(adw_view_stack_get_visible_child(stack) == c1);
	CHECK(g_strcmp0(adw_view_stack_get_visible_child_name(stack), "one") == 0);
	CHECK(adw_view_stack_page_get_child(p1) == c1);
	CHECK(g_strcmp0(adw_view_stack_page_get_name(p1), "one") == 0);
	CHECK(g_strcmp0(adw_view_stack_page_get_title(p2), "Second") == 0);
	CHECK(g_strcmp0(adw_view_stack_page_get_icon_name(p2),
			"document-open-symbolic") == 0);
	CHECK(adw_view_stack_page_get_visible(p1));
	CHECK(!adw_view_stack_page_get_needs_attention(p2));
	adw_view_stack_page_set_needs_attention(p2, TRUE);
	CHECK(adw_view_stack_page_get_needs_attention(p2));
	adw_view_stack_page_set_badge_number(p2, 5);
	CHECK(adw_view_stack_page_get_badge_number(p2) == 5);
	adw_view_stack_page_set_use_underline(p2, TRUE);
	CHECK(adw_view_stack_page_get_use_underline(p2));
	adw_view_stack_page_set_title(p2, "Second edited");
	CHECK(g_strcmp0(adw_view_stack_page_get_title(p2), "Second edited") == 0);
	adw_view_stack_page_set_icon_name(p1, "go-home-symbolic");
	CHECK(g_strcmp0(adw_view_stack_page_get_icon_name(p1), "go-home-symbolic") == 0);
	adw_view_stack_set_visible_child(stack, c2);
	CHECK(adw_view_stack_get_visible_child(stack) == c2);
	CHECK(g_strcmp0(adw_view_stack_get_visible_child_name(stack), "two") == 0);
	adw_view_stack_set_visible_child_name(stack, "one");
	CHECK(adw_view_stack_get_visible_child(stack) == c1);
	adw_view_stack_set_hhomogeneous(stack, FALSE);
	CHECK(!adw_view_stack_get_hhomogeneous(stack));
	adw_view_stack_set_vhomogeneous(stack, FALSE);
	CHECK(!adw_view_stack_get_vhomogeneous(stack));
	adw_view_stack_set_enable_transitions(stack, TRUE);
	CHECK(adw_view_stack_get_enable_transitions(stack));
	adw_view_stack_set_transition_duration(stack, 300);
	CHECK(adw_view_stack_get_transition_duration(stack) == 300);
	CHECK(!adw_view_stack_get_transition_running(stack));
	adw_view_stack_remove(stack, c2);
	destroy_widget(GTK_WIDGET(stack));

	/* View switcher variants */
	AdwViewStack *stack2 = ADW_VIEW_STACK(adw_view_stack_new());
	g_object_ref_sink(stack2);
	GtkWidget *s1 = gtk_label_new("s1");
	GtkWidget *s2 = gtk_label_new("s2");
	adw_view_stack_add_titled_with_icon(stack2, s1, "a", "Alpha", "go-home-symbolic");
	adw_view_stack_add_titled_with_icon(stack2, s2, "b", "Beta", "document-open-symbolic");

	GtkWidget *sw = adw_view_switcher_new();
	CHECK(ADW_IS_VIEW_SWITCHER(sw));
	CHECK(adw_view_switcher_get_policy(ADW_VIEW_SWITCHER(sw)) ==
	      ADW_VIEW_SWITCHER_POLICY_NARROW);
	adw_view_switcher_set_policy(ADW_VIEW_SWITCHER(sw), ADW_VIEW_SWITCHER_POLICY_WIDE);
	CHECK(adw_view_switcher_get_policy(ADW_VIEW_SWITCHER(sw)) ==
	      ADW_VIEW_SWITCHER_POLICY_WIDE);
	adw_view_switcher_set_stack(ADW_VIEW_SWITCHER(sw), stack2);
	CHECK(adw_view_switcher_get_stack(ADW_VIEW_SWITCHER(sw)) == stack2);
	adw_view_switcher_set_stack(ADW_VIEW_SWITCHER(sw), NULL);
	CHECK(adw_view_switcher_get_stack(ADW_VIEW_SWITCHER(sw)) == NULL);
	destroy_widget(sw);

	GtkWidget *bar = adw_view_switcher_bar_new();
	CHECK(ADW_IS_VIEW_SWITCHER_BAR(bar));
	CHECK(!adw_view_switcher_bar_get_reveal(ADW_VIEW_SWITCHER_BAR(bar)));
	adw_view_switcher_bar_set_reveal(ADW_VIEW_SWITCHER_BAR(bar), TRUE);
	CHECK(adw_view_switcher_bar_get_reveal(ADW_VIEW_SWITCHER_BAR(bar)));
	adw_view_switcher_bar_set_stack(ADW_VIEW_SWITCHER_BAR(bar), stack2);
	CHECK(adw_view_switcher_bar_get_stack(ADW_VIEW_SWITCHER_BAR(bar)) == stack2);
	destroy_widget(bar);

	GtkWidget *inline_sw = adw_inline_view_switcher_new();
	CHECK(ADW_IS_INLINE_VIEW_SWITCHER(inline_sw));
	CHECK(adw_inline_view_switcher_get_display_mode(ADW_INLINE_VIEW_SWITCHER(inline_sw)) ==
	      ADW_INLINE_VIEW_SWITCHER_LABELS);
	adw_inline_view_switcher_set_display_mode(ADW_INLINE_VIEW_SWITCHER(inline_sw),
						  ADW_INLINE_VIEW_SWITCHER_BOTH);
	CHECK(adw_inline_view_switcher_get_display_mode(ADW_INLINE_VIEW_SWITCHER(inline_sw)) ==
	      ADW_INLINE_VIEW_SWITCHER_BOTH);
	adw_inline_view_switcher_set_homogeneous(ADW_INLINE_VIEW_SWITCHER(inline_sw), TRUE);
	CHECK(adw_inline_view_switcher_get_homogeneous(ADW_INLINE_VIEW_SWITCHER(inline_sw)));
	adw_inline_view_switcher_set_can_shrink(ADW_INLINE_VIEW_SWITCHER(inline_sw), TRUE);
	CHECK(adw_inline_view_switcher_get_can_shrink(ADW_INLINE_VIEW_SWITCHER(inline_sw)));
	adw_inline_view_switcher_set_stack(ADW_INLINE_VIEW_SWITCHER(inline_sw), stack2);
	CHECK(adw_inline_view_switcher_get_stack(ADW_INLINE_VIEW_SWITCHER(inline_sw)) ==
	      stack2);
	destroy_widget(inline_sw);
	g_object_unref(stack2);
}

static void test_breakpoint(void)
{
	AdwBreakpointCondition *cond = adw_breakpoint_condition_parse("max-width: 400sp");
	CHECK(cond != NULL);
	if (!cond)
		return;
	char *str = adw_breakpoint_condition_to_string(cond);
	CHECK(str != NULL && str[0] != '\0');
	if (str) {
		AdwBreakpointCondition *round = adw_breakpoint_condition_parse(str);
		CHECK(round != NULL);
		adw_breakpoint_condition_free(round);
		g_free(str);
	}
	AdwBreakpointCondition *copy = adw_breakpoint_condition_copy(cond);
	CHECK(copy != NULL);
	adw_breakpoint_condition_free(copy);
	AdwBreakpointCondition *len1 = adw_breakpoint_condition_new_length(
		ADW_BREAKPOINT_CONDITION_MIN_WIDTH, 320, ADW_LENGTH_UNIT_PX);
	AdwBreakpointCondition *len2 = adw_breakpoint_condition_new_length(
		ADW_BREAKPOINT_CONDITION_MIN_HEIGHT, 200, ADW_LENGTH_UNIT_PX);
	AdwBreakpointCondition *andc = adw_breakpoint_condition_new_and(len1, len2);
	CHECK(andc != NULL);
	adw_breakpoint_condition_free(andc);
	AdwBreakpointCondition *ratio = adw_breakpoint_condition_new_ratio(
		ADW_BREAKPOINT_CONDITION_MIN_ASPECT_RATIO, 4, 3);
	AdwBreakpointCondition *ratio2 = adw_breakpoint_condition_new_ratio(
		ADW_BREAKPOINT_CONDITION_MAX_ASPECT_RATIO, 16, 9);
	AdwBreakpointCondition *orc = adw_breakpoint_condition_new_or(ratio, ratio2);
	CHECK(orc != NULL);
	adw_breakpoint_condition_free(orc);
	CHECK(adw_breakpoint_condition_parse("not a condition") == NULL);

	GtkWidget *bin = adw_breakpoint_bin_new();
	CHECK(ADW_IS_BREAKPOINT_BIN(bin));
	GtkWidget *target = gtk_button_new_with_label("target");
	adw_breakpoint_bin_set_child(ADW_BREAKPOINT_BIN(bin), target);
	CHECK(adw_breakpoint_bin_get_child(ADW_BREAKPOINT_BIN(bin)) == target);
	AdwBreakpoint *bp = adw_breakpoint_new(cond); /* takes ownership */
	CHECK(adw_breakpoint_get_condition(bp) != NULL);
	GValue v = G_VALUE_INIT;
	g_value_init(&v, G_TYPE_INT);
	g_value_set_int(&v, 123);
	adw_breakpoint_add_setter(bp, G_OBJECT(target), "width-request", &v);
	g_value_unset(&v);
	adw_breakpoint_bin_add_breakpoint(ADW_BREAKPOINT_BIN(bin), bp);

	int mw = 0, nw = 0; gtk_widget_measure(bin, GTK_ORIENTATION_HORIZONTAL, -1, &mw, &nw, NULL, NULL);
	gtk_widget_allocate(bin, 300, 100, -1, NULL);
	int wr = 0;
	g_object_get(target, "width-request", &wr, NULL);
	CHECK(wr == 123);
	CHECK(adw_breakpoint_bin_get_current_breakpoint(ADW_BREAKPOINT_BIN(bin)) == bp);

	gtk_widget_allocate(bin, 500, 100, -1, NULL);
	g_object_get(target, "width-request", &wr, NULL);
	CHECK(wr == -1);
	CHECK(adw_breakpoint_bin_get_current_breakpoint(ADW_BREAKPOINT_BIN(bin)) == NULL);
	destroy_widget(bin);
}

static void test_window_and_application(void)
{
	/* AdwWindow */
	GtkWidget *window = adw_window_new();
	CHECK(ADW_IS_WINDOW(window));
	GtkWidget *content = gtk_label_new("content");
	adw_window_set_content(ADW_WINDOW(window), content);
	CHECK(adw_window_get_content(ADW_WINDOW(window)) == content);
	CHECK(!adw_window_get_adaptive_preview(ADW_WINDOW(window)));
	adw_window_set_adaptive_preview(ADW_WINDOW(window), TRUE);
	CHECK(adw_window_get_adaptive_preview(ADW_WINDOW(window)));
	CHECK(adw_window_get_current_breakpoint(ADW_WINDOW(window)) == NULL);
	destroy_window(window);

	/* AdwApplication + AdwApplicationWindow */
	AdwApplication *app = adw_application_new("org.dtk.CompatAdwTest",
						  G_APPLICATION_NON_UNIQUE);
	CHECK(app != NULL);
	CHECK(ADW_IS_APPLICATION(app));
	CHECK(adw_application_get_style_manager(app) != NULL);
	GError *reg_error = NULL;
	g_application_register(G_APPLICATION(app), NULL, &reg_error);
	g_clear_error(&reg_error);
	GtkWidget *aw = adw_application_window_new(GTK_APPLICATION(app));
	CHECK(ADW_IS_APPLICATION_WINDOW(aw));
	GtkWidget *acontent = gtk_label_new("app content");
	adw_application_window_set_content(ADW_APPLICATION_WINDOW(aw), acontent);
	CHECK(adw_application_window_get_content(ADW_APPLICATION_WINDOW(aw)) == acontent);
	CHECK(!adw_application_window_get_adaptive_preview(ADW_APPLICATION_WINDOW(aw)));
	adw_application_window_set_adaptive_preview(ADW_APPLICATION_WINDOW(aw), TRUE);
	CHECK(adw_application_window_get_adaptive_preview(ADW_APPLICATION_WINDOW(aw)));
	destroy_window(aw);
	g_object_unref(app);
}

static void test_style_manager(void)
{
	AdwStyleManager *sm = adw_style_manager_get_default();
	CHECK(sm != NULL);
	CHECK(ADW_IS_STYLE_MANAGER(sm));
	AdwColorScheme old_scheme = adw_style_manager_get_color_scheme(sm);
	adw_style_manager_set_color_scheme(sm, ADW_COLOR_SCHEME_FORCE_DARK);
	CHECK(adw_style_manager_get_color_scheme(sm) == ADW_COLOR_SCHEME_FORCE_DARK);
	CHECK(adw_style_manager_get_dark(sm));
	adw_style_manager_set_color_scheme(sm, ADW_COLOR_SCHEME_FORCE_LIGHT);
	CHECK(adw_style_manager_get_color_scheme(sm) == ADW_COLOR_SCHEME_FORCE_LIGHT);
	CHECK(!adw_style_manager_get_dark(sm));
	adw_style_manager_set_color_scheme(sm, old_scheme);
	CHECK(adw_style_manager_get_color_scheme(sm) == old_scheme);
	(void)adw_style_manager_get_high_contrast(sm);
	(void)adw_style_manager_get_system_supports_color_schemes(sm);
	(void)adw_style_manager_get_system_supports_accent_colors(sm);
	CHECK(adw_style_manager_get_document_font_name(sm) != NULL);
	CHECK(adw_style_manager_get_monospace_font_name(sm) != NULL);
	AdwAccentColor accent = adw_style_manager_get_accent_color(sm);
	CHECK(accent >= ADW_ACCENT_COLOR_BLUE && accent <= ADW_ACCENT_COLOR_SLATE);
	GdkRGBA *rgba = adw_style_manager_get_accent_color_rgba(sm);
	CHECK(rgba != NULL);
	if (rgba) {
		CHECK(rgba->alpha > 0.99f);
		gdk_rgba_free(rgba);
	}
	GdkRGBA c;
	adw_accent_color_to_rgba(ADW_ACCENT_COLOR_BLUE, &c);
	CHECK(c.alpha > 0.99f);
	CHECK(c.blue > c.red);
	GdkRGBA standalone;
	adw_accent_color_to_standalone_rgba(ADW_ACCENT_COLOR_BLUE, TRUE, &standalone);
	CHECK(standalone.alpha > 0.99f);
	adw_rgba_to_standalone(&c, FALSE, &standalone);
	CHECK(standalone.alpha > 0.99f);
}

static void test_length_units(void)
{
	CHECK(adw_length_unit_to_px(ADW_LENGTH_UNIT_PX, 10.0, NULL) == 10.0);
	CHECK(adw_length_unit_to_px(ADW_LENGTH_UNIT_PT, 72.0, NULL) == 96.0);
	CHECK(adw_length_unit_to_px(ADW_LENGTH_UNIT_SP, 10.0, NULL) == 10.0);
	CHECK(adw_length_unit_from_px(ADW_LENGTH_UNIT_PT, 96.0, NULL) == 72.0);
	CHECK(adw_length_unit_from_px(ADW_LENGTH_UNIT_SP, 10.0, NULL) == 10.0);
}

int main(void)
{
	if (!gtk_init_check())
		return 77;
	adw_init();
	CHECK(adw_is_initialized());

	test_version_and_init();
	test_containers();
	test_wrap_box();
	test_toggle_group();
	test_carousel();
	test_toolbar_and_header();
	test_navigation();
	test_split_views();
	test_view_stack();
	test_breakpoint();
	test_window_and_application();
	test_style_manager();
	test_length_units();

	if (failures) {
		fprintf(stderr, "%d failure(s)\n", failures);
		return 1;
	}
	return 0;
}
