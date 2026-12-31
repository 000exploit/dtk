/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* GtkBuilder child attachment hook for libadwaita widgets. */
#include "adw-private.h"

static gboolean attach_adw_child(GObject *parent, GObject *child, const char *child_type,
				 GError **error)
{
	(void)error;
	gboolean is_widget = GTK_IS_WIDGET(child);
	gboolean has_type = child_type && *child_type;
	const char *type = has_type ? child_type : "";

	if (ADW_IS_NAVIGATION_VIEW(parent) && ADW_IS_NAVIGATION_PAGE(child)) {
		adw_navigation_view_add(ADW_NAVIGATION_VIEW(parent),
					ADW_NAVIGATION_PAGE(child));
		return TRUE;
	}
	if (ADW_IS_WINDOW(parent) && is_widget) {
		adw_window_set_content(ADW_WINDOW(parent), GTK_WIDGET(child));
		return TRUE;
	}
	if (ADW_IS_APPLICATION_WINDOW(parent) && is_widget) {
		adw_application_window_set_content(ADW_APPLICATION_WINDOW(parent),
						   GTK_WIDGET(child));
		return TRUE;
	}
	if (ADW_IS_VIEW_STACK(parent)) {
		if (ADW_IS_VIEW_STACK_PAGE(child)) {
			adw_view_stack_add_page_object(ADW_VIEW_STACK(parent),
						       ADW_VIEW_STACK_PAGE(child));
			return TRUE;
		}
		if (is_widget) {
			adw_view_stack_add(ADW_VIEW_STACK(parent), GTK_WIDGET(child));
			return TRUE;
		}
	}
	if (ADW_IS_TOOLBAR_VIEW(parent) && is_widget) {
		if (g_strcmp0(type, "top") == 0)
			adw_toolbar_view_add_top_bar(ADW_TOOLBAR_VIEW(parent),
						     GTK_WIDGET(child));
		else if (g_strcmp0(type, "bottom") == 0)
			adw_toolbar_view_add_bottom_bar(ADW_TOOLBAR_VIEW(parent),
							GTK_WIDGET(child));
		else if (!*type)
			adw_toolbar_view_set_content(ADW_TOOLBAR_VIEW(parent),
						     GTK_WIDGET(child));
		else
			return FALSE;
		return TRUE;
	}
	if (ADW_IS_HEADER_BAR(parent) && is_widget) {
		if (g_strcmp0(type, "title") == 0)
			adw_header_bar_set_title_widget(ADW_HEADER_BAR(parent),
							GTK_WIDGET(child));
		else if (g_strcmp0(type, "end") == 0)
			adw_header_bar_pack_end(ADW_HEADER_BAR(parent), GTK_WIDGET(child));
		else
			adw_header_bar_pack_start(ADW_HEADER_BAR(parent), GTK_WIDGET(child));
		return TRUE;
	}
	if (ADW_IS_ACTION_ROW(parent) && is_widget) {
		if (g_strcmp0(type, "prefix") == 0)
			adw_action_row_add_prefix(ADW_ACTION_ROW(parent), GTK_WIDGET(child));
		else if (!*type || g_strcmp0(type, "suffix") == 0)
			adw_action_row_add_suffix(ADW_ACTION_ROW(parent), GTK_WIDGET(child));
		else
			return FALSE;
		return TRUE;
	}
	if (ADW_IS_ENTRY_ROW(parent) && is_widget) {
		if (g_strcmp0(type, "suffix") == 0)
			adw_entry_row_add_suffix(ADW_ENTRY_ROW(parent), GTK_WIDGET(child));
		else if (g_strcmp0(type, "prefix") == 0)
			adw_entry_row_add_prefix(ADW_ENTRY_ROW(parent), GTK_WIDGET(child));
		else
			return FALSE;
		return TRUE;
	}
	if (ADW_IS_EXPANDER_ROW(parent) && is_widget) {
		if (g_strcmp0(type, "suffix") == 0)
			adw_expander_row_add_suffix(ADW_EXPANDER_ROW(parent), GTK_WIDGET(child));
		else if (g_strcmp0(type, "prefix") == 0)
			adw_expander_row_add_prefix(ADW_EXPANDER_ROW(parent), GTK_WIDGET(child));
		else
			adw_expander_row_add_row(ADW_EXPANDER_ROW(parent), GTK_WIDGET(child));
		return TRUE;
	}
	if (ADW_IS_PREFERENCES_GROUP(parent) && is_widget) {
		adw_preferences_group_add(ADW_PREFERENCES_GROUP(parent), GTK_WIDGET(child));
		return TRUE;
	}
	if (ADW_IS_PREFERENCES_PAGE(parent) && ADW_IS_PREFERENCES_GROUP(child)) {
		adw_preferences_page_add(ADW_PREFERENCES_PAGE(parent),
					 ADW_PREFERENCES_GROUP(child));
		return TRUE;
	}
	if (ADW_IS_PREFERENCES_DIALOG(parent) && ADW_IS_PREFERENCES_PAGE(child)) {
		adw_preferences_dialog_add(ADW_PREFERENCES_DIALOG(parent),
					   ADW_PREFERENCES_PAGE(child));
		return TRUE;
	}
	if (ADW_IS_CAROUSEL(parent) && is_widget) {
		adw_carousel_append(ADW_CAROUSEL(parent), GTK_WIDGET(child));
		return TRUE;
	}
	if (ADW_IS_SHORTCUTS_DIALOG(parent) && ADW_IS_SHORTCUTS_SECTION(child)) {
		/* transfer-full: give the dialog its own reference */
		adw_shortcuts_dialog_add(ADW_SHORTCUTS_DIALOG(parent),
					 g_object_ref(ADW_SHORTCUTS_SECTION(child)));
		return TRUE;
	}
	if (ADW_IS_SHORTCUTS_SECTION(parent) && ADW_IS_SHORTCUTS_ITEM(child)) {
		adw_shortcuts_section_add(ADW_SHORTCUTS_SECTION(parent),
					  g_object_ref(ADW_SHORTCUTS_ITEM(child)));
		return TRUE;
	}
	if (ADW_IS_MULTI_LAYOUT_VIEW(parent)) {
		if (ADW_IS_LAYOUT(child)) {
			adw_multi_layout_view_add_layout(ADW_MULTI_LAYOUT_VIEW(parent),
							 ADW_LAYOUT(child));
			return TRUE;
		}
		if (has_type && is_widget) {
			adw_multi_layout_view_set_child(ADW_MULTI_LAYOUT_VIEW(parent), type,
							GTK_WIDGET(child));
			return TRUE;
		}
	}
	if (ADW_IS_BREAKPOINT(child)) {
		AdwBreakpoint *bp = ADW_BREAKPOINT(child);
		if (ADW_IS_BREAKPOINT_BIN(parent)) {
			adw_breakpoint_bin_add_breakpoint(ADW_BREAKPOINT_BIN(parent),
							  g_object_ref(bp));
			return TRUE;
		}
		if (ADW_IS_WINDOW(parent)) {
			adw_window_add_breakpoint(ADW_WINDOW(parent), g_object_ref(bp));
			return TRUE;
		}
		if (ADW_IS_APPLICATION_WINDOW(parent)) {
			adw_application_window_add_breakpoint(ADW_APPLICATION_WINDOW(parent), g_object_ref(bp));
			return TRUE;
		}
		if (ADW_IS_DIALOG(parent)) {
			adw_dialog_add_breakpoint(ADW_DIALOG(parent), bp);
			return TRUE;
		}
	}
	(void)type;
	return FALSE;
}

void dtk_adw_builder_init(void)
{
	dtk_builder_set_adw_attach_hook(attach_adw_child);
}
