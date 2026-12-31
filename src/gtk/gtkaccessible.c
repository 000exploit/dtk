/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK GtkAccessible minimal implementation. */
#include "gtk-private.h"

#include <gtk/gtkaccessible.h>

GType gtk_accessible_role_get_type(void)
{
	static gsize id;
	if (g_once_init_enter(&id)) {
		static const GEnumValue values[] = {
		{ GTK_ACCESSIBLE_ROLE_ALERT, "GTK_ACCESSIBLE_ROLE_ALERT", "alert" },
		{ GTK_ACCESSIBLE_ROLE_ALERT_DIALOG, "GTK_ACCESSIBLE_ROLE_ALERT_DIALOG", "alert-dialog" },
		{ GTK_ACCESSIBLE_ROLE_BANNER, "GTK_ACCESSIBLE_ROLE_BANNER", "banner" },
		{ GTK_ACCESSIBLE_ROLE_BUTTON, "GTK_ACCESSIBLE_ROLE_BUTTON", "button" },
		{ GTK_ACCESSIBLE_ROLE_CAPTION, "GTK_ACCESSIBLE_ROLE_CAPTION", "caption" },
		{ GTK_ACCESSIBLE_ROLE_CELL, "GTK_ACCESSIBLE_ROLE_CELL", "cell" },
		{ GTK_ACCESSIBLE_ROLE_CHECKBOX, "GTK_ACCESSIBLE_ROLE_CHECKBOX", "checkbox" },
		{ GTK_ACCESSIBLE_ROLE_COLUMN_HEADER, "GTK_ACCESSIBLE_ROLE_COLUMN_HEADER", "column-header" },
		{ GTK_ACCESSIBLE_ROLE_COMBO_BOX, "GTK_ACCESSIBLE_ROLE_COMBO_BOX", "combo-box" },
		{ GTK_ACCESSIBLE_ROLE_COMMAND, "GTK_ACCESSIBLE_ROLE_COMMAND", "command" },
		{ GTK_ACCESSIBLE_ROLE_COMPOSITE, "GTK_ACCESSIBLE_ROLE_COMPOSITE", "composite" },
		{ GTK_ACCESSIBLE_ROLE_DIALOG, "GTK_ACCESSIBLE_ROLE_DIALOG", "dialog" },
		{ GTK_ACCESSIBLE_ROLE_DOCUMENT, "GTK_ACCESSIBLE_ROLE_DOCUMENT", "document" },
		{ GTK_ACCESSIBLE_ROLE_FEED, "GTK_ACCESSIBLE_ROLE_FEED", "feed" },
		{ GTK_ACCESSIBLE_ROLE_FORM, "GTK_ACCESSIBLE_ROLE_FORM", "form" },
		{ GTK_ACCESSIBLE_ROLE_GENERIC, "GTK_ACCESSIBLE_ROLE_GENERIC", "generic" },
		{ GTK_ACCESSIBLE_ROLE_GRID, "GTK_ACCESSIBLE_ROLE_GRID", "grid" },
		{ GTK_ACCESSIBLE_ROLE_GRID_CELL, "GTK_ACCESSIBLE_ROLE_GRID_CELL", "grid-cell" },
		{ GTK_ACCESSIBLE_ROLE_GROUP, "GTK_ACCESSIBLE_ROLE_GROUP", "group" },
		{ GTK_ACCESSIBLE_ROLE_HEADING, "GTK_ACCESSIBLE_ROLE_HEADING", "heading" },
		{ GTK_ACCESSIBLE_ROLE_IMG, "GTK_ACCESSIBLE_ROLE_IMG", "img" },
		{ GTK_ACCESSIBLE_ROLE_INPUT, "GTK_ACCESSIBLE_ROLE_INPUT", "input" },
		{ GTK_ACCESSIBLE_ROLE_LABEL, "GTK_ACCESSIBLE_ROLE_LABEL", "label" },
		{ GTK_ACCESSIBLE_ROLE_LANDMARK, "GTK_ACCESSIBLE_ROLE_LANDMARK", "landmark" },
		{ GTK_ACCESSIBLE_ROLE_LEGEND, "GTK_ACCESSIBLE_ROLE_LEGEND", "legend" },
		{ GTK_ACCESSIBLE_ROLE_LINK, "GTK_ACCESSIBLE_ROLE_LINK", "link" },
		{ GTK_ACCESSIBLE_ROLE_LIST, "GTK_ACCESSIBLE_ROLE_LIST", "list" },
		{ GTK_ACCESSIBLE_ROLE_LIST_BOX, "GTK_ACCESSIBLE_ROLE_LIST_BOX", "list-box" },
		{ GTK_ACCESSIBLE_ROLE_LIST_ITEM, "GTK_ACCESSIBLE_ROLE_LIST_ITEM", "list-item" },
		{ GTK_ACCESSIBLE_ROLE_LOG, "GTK_ACCESSIBLE_ROLE_LOG", "log" },
		{ GTK_ACCESSIBLE_ROLE_MAIN, "GTK_ACCESSIBLE_ROLE_MAIN", "main" },
		{ GTK_ACCESSIBLE_ROLE_MARQUEE, "GTK_ACCESSIBLE_ROLE_MARQUEE", "marquee" },
		{ GTK_ACCESSIBLE_ROLE_MATH, "GTK_ACCESSIBLE_ROLE_MATH", "math" },
		{ GTK_ACCESSIBLE_ROLE_METER, "GTK_ACCESSIBLE_ROLE_METER", "meter" },
		{ GTK_ACCESSIBLE_ROLE_MENU, "GTK_ACCESSIBLE_ROLE_MENU", "menu" },
		{ GTK_ACCESSIBLE_ROLE_MENU_BAR, "GTK_ACCESSIBLE_ROLE_MENU_BAR", "menu-bar" },
		{ GTK_ACCESSIBLE_ROLE_MENU_ITEM, "GTK_ACCESSIBLE_ROLE_MENU_ITEM", "menu-item" },
		{ GTK_ACCESSIBLE_ROLE_MENU_ITEM_CHECKBOX, "GTK_ACCESSIBLE_ROLE_MENU_ITEM_CHECKBOX", "menu-item-checkbox" },
		{ GTK_ACCESSIBLE_ROLE_MENU_ITEM_RADIO, "GTK_ACCESSIBLE_ROLE_MENU_ITEM_RADIO", "menu-item-radio" },
		{ GTK_ACCESSIBLE_ROLE_NAVIGATION, "GTK_ACCESSIBLE_ROLE_NAVIGATION", "navigation" },
		{ GTK_ACCESSIBLE_ROLE_NONE, "GTK_ACCESSIBLE_ROLE_NONE", "none" },
		{ GTK_ACCESSIBLE_ROLE_NOTE, "GTK_ACCESSIBLE_ROLE_NOTE", "note" },
		{ GTK_ACCESSIBLE_ROLE_OPTION, "GTK_ACCESSIBLE_ROLE_OPTION", "option" },
		{ GTK_ACCESSIBLE_ROLE_PRESENTATION, "GTK_ACCESSIBLE_ROLE_PRESENTATION", "presentation" },
		{ GTK_ACCESSIBLE_ROLE_PROGRESS_BAR, "GTK_ACCESSIBLE_ROLE_PROGRESS_BAR", "progress-bar" },
		{ GTK_ACCESSIBLE_ROLE_RADIO, "GTK_ACCESSIBLE_ROLE_RADIO", "radio" },
		{ GTK_ACCESSIBLE_ROLE_RADIO_GROUP, "GTK_ACCESSIBLE_ROLE_RADIO_GROUP", "radio-group" },
		{ GTK_ACCESSIBLE_ROLE_RANGE, "GTK_ACCESSIBLE_ROLE_RANGE", "range" },
		{ GTK_ACCESSIBLE_ROLE_REGION, "GTK_ACCESSIBLE_ROLE_REGION", "region" },
		{ GTK_ACCESSIBLE_ROLE_ROW, "GTK_ACCESSIBLE_ROLE_ROW", "row" },
		{ GTK_ACCESSIBLE_ROLE_ROW_GROUP, "GTK_ACCESSIBLE_ROLE_ROW_GROUP", "row-group" },
		{ GTK_ACCESSIBLE_ROLE_ROW_HEADER, "GTK_ACCESSIBLE_ROLE_ROW_HEADER", "row-header" },
		{ GTK_ACCESSIBLE_ROLE_SCROLLBAR, "GTK_ACCESSIBLE_ROLE_SCROLLBAR", "scrollbar" },
		{ GTK_ACCESSIBLE_ROLE_SEARCH, "GTK_ACCESSIBLE_ROLE_SEARCH", "search" },
		{ GTK_ACCESSIBLE_ROLE_SEARCH_BOX, "GTK_ACCESSIBLE_ROLE_SEARCH_BOX", "search-box" },
		{ GTK_ACCESSIBLE_ROLE_SECTION, "GTK_ACCESSIBLE_ROLE_SECTION", "section" },
		{ GTK_ACCESSIBLE_ROLE_SECTION_HEAD, "GTK_ACCESSIBLE_ROLE_SECTION_HEAD", "section-head" },
		{ GTK_ACCESSIBLE_ROLE_SELECT, "GTK_ACCESSIBLE_ROLE_SELECT", "select" },
		{ GTK_ACCESSIBLE_ROLE_SEPARATOR, "GTK_ACCESSIBLE_ROLE_SEPARATOR", "separator" },
		{ GTK_ACCESSIBLE_ROLE_SLIDER, "GTK_ACCESSIBLE_ROLE_SLIDER", "slider" },
		{ GTK_ACCESSIBLE_ROLE_SPIN_BUTTON, "GTK_ACCESSIBLE_ROLE_SPIN_BUTTON", "spin-button" },
		{ GTK_ACCESSIBLE_ROLE_STATUS, "GTK_ACCESSIBLE_ROLE_STATUS", "status" },
		{ GTK_ACCESSIBLE_ROLE_STRUCTURE, "GTK_ACCESSIBLE_ROLE_STRUCTURE", "structure" },
		{ GTK_ACCESSIBLE_ROLE_SWITCH, "GTK_ACCESSIBLE_ROLE_SWITCH", "switch" },
		{ GTK_ACCESSIBLE_ROLE_TAB, "GTK_ACCESSIBLE_ROLE_TAB", "tab" },
		{ GTK_ACCESSIBLE_ROLE_TABLE, "GTK_ACCESSIBLE_ROLE_TABLE", "table" },
		{ GTK_ACCESSIBLE_ROLE_TAB_LIST, "GTK_ACCESSIBLE_ROLE_TAB_LIST", "tab-list" },
		{ GTK_ACCESSIBLE_ROLE_TAB_PANEL, "GTK_ACCESSIBLE_ROLE_TAB_PANEL", "tab-panel" },
		{ GTK_ACCESSIBLE_ROLE_TEXT_BOX, "GTK_ACCESSIBLE_ROLE_TEXT_BOX", "text-box" },
		{ GTK_ACCESSIBLE_ROLE_TIME, "GTK_ACCESSIBLE_ROLE_TIME", "time" },
		{ GTK_ACCESSIBLE_ROLE_TIMER, "GTK_ACCESSIBLE_ROLE_TIMER", "timer" },
		{ GTK_ACCESSIBLE_ROLE_TOOLBAR, "GTK_ACCESSIBLE_ROLE_TOOLBAR", "toolbar" },
		{ GTK_ACCESSIBLE_ROLE_TOOLTIP, "GTK_ACCESSIBLE_ROLE_TOOLTIP", "tooltip" },
		{ GTK_ACCESSIBLE_ROLE_TREE, "GTK_ACCESSIBLE_ROLE_TREE", "tree" },
		{ GTK_ACCESSIBLE_ROLE_TREE_GRID, "GTK_ACCESSIBLE_ROLE_TREE_GRID", "tree-grid" },
		{ GTK_ACCESSIBLE_ROLE_TREE_ITEM, "GTK_ACCESSIBLE_ROLE_TREE_ITEM", "tree-item" },
		{ GTK_ACCESSIBLE_ROLE_WIDGET, "GTK_ACCESSIBLE_ROLE_WIDGET", "widget" },
		{ GTK_ACCESSIBLE_ROLE_WINDOW, "GTK_ACCESSIBLE_ROLE_WINDOW", "window" },
		{ GTK_ACCESSIBLE_ROLE_TOGGLE_BUTTON, "GTK_ACCESSIBLE_ROLE_TOGGLE_BUTTON", "toggle-button" },
		{ GTK_ACCESSIBLE_ROLE_APPLICATION, "GTK_ACCESSIBLE_ROLE_APPLICATION", "application" },
		{ GTK_ACCESSIBLE_ROLE_PARAGRAPH, "GTK_ACCESSIBLE_ROLE_PARAGRAPH", "paragraph" },
		{ GTK_ACCESSIBLE_ROLE_BLOCK_QUOTE, "GTK_ACCESSIBLE_ROLE_BLOCK_QUOTE", "block-quote" },
		{ GTK_ACCESSIBLE_ROLE_ARTICLE, "GTK_ACCESSIBLE_ROLE_ARTICLE", "article" },
		{ GTK_ACCESSIBLE_ROLE_COMMENT, "GTK_ACCESSIBLE_ROLE_COMMENT", "comment" },
		{ GTK_ACCESSIBLE_ROLE_TERMINAL, "GTK_ACCESSIBLE_ROLE_TERMINAL", "terminal" },
			{ 0, NULL, NULL }
		};
		GType t = g_enum_register_static("GtkAccessibleRole", values);
		g_once_init_leave(&id, t);
	}
	return (GType)id;
}

G_DEFINE_INTERFACE(GtkAccessible, gtk_accessible, G_TYPE_OBJECT)

static void gtk_accessible_default_init(GtkAccessibleInterface *iface)
{
	g_object_interface_install_property(iface,
		g_param_spec_enum("accessible-role", "Accessible role", "Accessible role",
				  GTK_TYPE_ACCESSIBLE_ROLE, GTK_ACCESSIBLE_ROLE_NONE,
				  G_PARAM_READWRITE | G_PARAM_STATIC_NAME));
}

void gtk_accessible_announce(GtkAccessible *self, const char *message,
			     GtkAccessibleAnnouncementPriority priority)
{
	(void)self;
	(void)message;
	(void)priority;
}

void gtk_accessible_update_property(GtkAccessible *self, int first_property, ...)
{
	(void)self;
	(void)first_property;
}

GtkAccessibleRole gtk_accessible_get_accessible_role(GtkAccessible *self)
{
	if (GTK_IS_WIDGET(self))
		return gtk_widget_get_accessible_role(GTK_WIDGET(self));
	return GTK_ACCESSIBLE_ROLE_NONE;
}

void gtk_accessible_update_state(GtkAccessible *self, GtkAccessibleState first_state, ...)
{
	(void)self;
	(void)first_state;
}

void gtk_accessible_update_relation(GtkAccessible *self, GtkAccessibleRelation first_relation, ...)
{
	(void)self;
	(void)first_relation;
}

void gtk_accessible_reset_state(GtkAccessible *self, GtkAccessibleState state)
{
	(void)self;
	(void)state;
}

void gtk_accessible_reset_property(GtkAccessible *self, GtkAccessibleProperty property)
{
	(void)self;
	(void)property;
}

void gtk_accessible_reset_relation(GtkAccessible *self, GtkAccessibleRelation relation)
{
	(void)self;
	(void)relation;
}

/* --- GtkATContext and accessible vfunc dispatch ------------------------- */

G_DEFINE_TYPE(GtkATContext, gtk_at_context, G_TYPE_OBJECT)
static void gtk_at_context_class_init(GtkATContextClass *klass) { (void)klass; }
static void gtk_at_context_init(GtkATContext *self) { (void)self; }

GtkATContext *gtk_at_context_create(int accessible_role, GtkAccessible *accessible,
				    GdkDisplay *display)
{
	GtkATContext *self = g_object_new(GTK_TYPE_AT_CONTEXT, NULL);
	self->role = accessible_role;
	self->accessible = accessible;
	self->display = display;
	return self;
}

GtkATContext *gtk_accessible_get_at_context(GtkAccessible *self)
{
	if (!self || !GTK_IS_ACCESSIBLE(self))
		return NULL;
	GtkAccessibleInterface *iface = GTK_ACCESSIBLE_GET_IFACE(self);
	if (iface && iface->get_at_context)
		return iface->get_at_context(self);
	return NULL;
}

gboolean gtk_accessible_get_platform_state(GtkAccessible *self, GtkAccessiblePlatformState state)
{
	if (!self || !GTK_IS_ACCESSIBLE(self))
		return FALSE;
	GtkAccessibleInterface *iface = GTK_ACCESSIBLE_GET_IFACE(self);
	if (iface && iface->get_platform_state)
		return iface->get_platform_state(self, state);
	if (GTK_IS_WIDGET(self)) {
		GtkWidget *widget = GTK_WIDGET(self);
		switch (state) {
		case GTK_ACCESSIBLE_PLATFORM_STATE_FOCUSABLE:
			return gtk_widget_get_can_focus(widget);
		case GTK_ACCESSIBLE_PLATFORM_STATE_FOCUSED:
			return gtk_widget_has_focus(widget);
		case GTK_ACCESSIBLE_PLATFORM_STATE_ACTIVE:
			return gtk_widget_is_visible(widget);
		default:
			return FALSE;
		}
	}
	return FALSE;
}

GtkAccessible *gtk_accessible_get_accessible_parent(GtkAccessible *self)
{
	if (!self || !GTK_IS_ACCESSIBLE(self))
		return NULL;
	GtkAccessibleInterface *iface = GTK_ACCESSIBLE_GET_IFACE(self);
	if (iface && iface->get_accessible_parent)
		return iface->get_accessible_parent(self);
	if (GTK_IS_WIDGET(self)) {
		GtkWidget *parent = gtk_widget_get_parent(GTK_WIDGET(self));
		if (parent)
			return GTK_ACCESSIBLE(g_object_ref(parent));
	}
	return NULL;
}

void gtk_accessible_set_accessible_parent(GtkAccessible *self, GtkAccessible *parent,
					  GtkAccessible *next_sibling)
{
	(void)self; (void)parent; (void)next_sibling;
}

GtkAccessible *gtk_accessible_get_first_accessible_child(GtkAccessible *self)
{
	if (!self || !GTK_IS_ACCESSIBLE(self))
		return NULL;
	GtkAccessibleInterface *iface = GTK_ACCESSIBLE_GET_IFACE(self);
	if (iface && iface->get_first_accessible_child)
		return iface->get_first_accessible_child(self);
	if (GTK_IS_WIDGET(self)) {
		GtkWidget *child = gtk_widget_get_first_child(GTK_WIDGET(self));
		if (child)
			return GTK_ACCESSIBLE(g_object_ref(child));
	}
	return NULL;
}

GtkAccessible *gtk_accessible_get_next_accessible_sibling(GtkAccessible *self)
{
	if (!self || !GTK_IS_ACCESSIBLE(self))
		return NULL;
	GtkAccessibleInterface *iface = GTK_ACCESSIBLE_GET_IFACE(self);
	if (iface && iface->get_next_accessible_sibling)
		return iface->get_next_accessible_sibling(self);
	if (GTK_IS_WIDGET(self)) {
		GtkWidget *next = gtk_widget_get_next_sibling(GTK_WIDGET(self));
		if (next)
			return GTK_ACCESSIBLE(g_object_ref(next));
	}
	return NULL;
}

gboolean gtk_accessible_get_bounds(GtkAccessible *self, int *x, int *y, int *width, int *height)
{
	if (!self || !GTK_IS_ACCESSIBLE(self))
		return FALSE;
	GtkAccessibleInterface *iface = GTK_ACCESSIBLE_GET_IFACE(self);
	if (iface && iface->get_bounds)
		return iface->get_bounds(self, x, y, width, height);
	if (GTK_IS_WIDGET(self)) {
		GtkWidget *widget = GTK_WIDGET(self);
		if (x) *x = 0;
		if (y) *y = 0;
		if (width) *width = gtk_widget_get_width(widget);
		if (height) *height = gtk_widget_get_height(widget);
		return TRUE;
	}
	return FALSE;
}

char *gtk_accessible_get_accessible_id(GtkAccessible *self)
{
	if (!self || !GTK_IS_ACCESSIBLE(self))
		return NULL;
	GtkAccessibleInterface *iface = GTK_ACCESSIBLE_GET_IFACE(self);
	if (iface && iface->get_accessible_id)
		return iface->get_accessible_id(self);
	if (GTK_IS_WIDGET(self))
		return g_strdup(gtk_widget_get_name(GTK_WIDGET(self)));
	return NULL;
}

void gtk_accessible_update_platform_state(GtkAccessible *self, GtkAccessiblePlatformState state)
{
	(void)self; (void)state;
}
