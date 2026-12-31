/* SPDX-License-Identifier: LGPL-2.1-or-later */
#include "gtk-private.h"
#include <gtk/gtksearchbar.h>

struct _GtkSearchBar {
	GtkWidget parent_instance;
	GtkWidget *child;
	GtkWidget *entry;
	gboolean search_mode;
	gboolean show_close_button;
};
G_DEFINE_FINAL_TYPE(GtkSearchBar, gtk_search_bar, GTK_TYPE_WIDGET)

enum { SB_PROP_0, SB_PROP_CHILD, SB_PROP_SEARCH_MODE, SB_PROP_SHOW_CLOSE, SB_PROP_LAST };
static GParamSpec *sb_props[SB_PROP_LAST];

static GtkSearchBar *sb_from(GtkWidget *w) { return GTK_SEARCH_BAR(w); }
static void sb_set_child_impl(GtkWidget *w, GtkWidget *child)
{
	GtkSearchBar *self = sb_from(w);
	if (self->child == child)
		return;
	if (self->child)
		gtk_widget_unparent(self->child);
	self->child = child;
	if (child) {
		gtk_widget_set_parent(child, w);
		gtk_widget_set_visible(child, self->search_mode);
	}
	gtk_widget_queue_resize(w);
}

static void sb_measure(GtkWidget *widget, GtkOrientation orientation, int for_size,
		       int *minimum, int *natural, int *min_b, int *nat_b)
{
	GtkSearchBar *self = sb_from(widget);
	if (self->search_mode && self->child && gtk_widget_get_visible(self->child))
		gtk_widget_measure(self->child, orientation, for_size, minimum, natural,
				   min_b, nat_b);
	else {
		*minimum = 0;
		*natural = 0;
		if (min_b) *min_b = -1;
		if (nat_b) *nat_b = -1;
	}
}

static void sb_size_allocate(GtkWidget *widget, int width, int height, int baseline)
{
	GtkSearchBar *self = sb_from(widget);
	if (self->search_mode && self->child && gtk_widget_get_visible(self->child)) {
		GtkAllocation a = { 0, 0, width, height };
		gtk_widget_size_allocate(self->child, &a, baseline);
	} else if (self->child) {
		GtkAllocation a = { 0, 0, 0, 0 };
		gtk_widget_size_allocate(self->child, &a, baseline);
	}
}

static void sb_snapshot(GtkWidget *widget, GtkSnapshot *snapshot)
{
	GtkSearchBar *self = sb_from(widget);
	if (self->search_mode && self->child && gtk_widget_get_visible(self->child))
		gtk_widget_snapshot_child(widget, self->child, snapshot);
}

static void sb_dispose(GObject *object)
{
	GtkSearchBar *self = GTK_SEARCH_BAR(object);
	if (self->child) {
		GtkWidget *child = self->child;
		self->child = NULL;
		gtk_widget_unparent(child);
	}
	self->entry = NULL;
	G_OBJECT_CLASS(gtk_search_bar_parent_class)->dispose(object);
}

static void sb_set_property(GObject *object, guint prop_id, const GValue *value, GParamSpec *pspec)
{
	GtkSearchBar *self = GTK_SEARCH_BAR(object);
	(void)pspec;
	switch (prop_id) {
	case SB_PROP_CHILD:
		sb_set_child_impl(GTK_WIDGET(self), g_value_get_object(value));
		break;
	case SB_PROP_SEARCH_MODE:
		gtk_search_bar_set_search_mode(self, g_value_get_boolean(value));
		break;
	case SB_PROP_SHOW_CLOSE:
		self->show_close_button = g_value_get_boolean(value);
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
	}
}

static void sb_get_property(GObject *object, guint prop_id, GValue *value, GParamSpec *pspec)
{
	GtkSearchBar *self = GTK_SEARCH_BAR(object);
	(void)pspec;
	switch (prop_id) {
	case SB_PROP_CHILD:
		g_value_set_object(value, self->child);
		break;
	case SB_PROP_SEARCH_MODE:
		g_value_set_boolean(value, self->search_mode);
		break;
	case SB_PROP_SHOW_CLOSE:
		g_value_set_boolean(value, self->show_close_button);
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
	}
}

static void gtk_search_bar_class_init(GtkSearchBarClass *klass)
{
	GObjectClass *oc = G_OBJECT_CLASS(klass);
	GtkWidgetClass *wc = GTK_WIDGET_CLASS(klass);
	oc->dispose = sb_dispose;
	oc->set_property = sb_set_property;
	oc->get_property = sb_get_property;
	wc->measure = sb_measure;
	wc->size_allocate = sb_size_allocate;
	wc->snapshot = sb_snapshot;
	gtk_widget_class_set_css_name(wc, "searchbar");
	sb_props[SB_PROP_CHILD] = g_param_spec_object("child", "Child", "Child", GTK_TYPE_WIDGET,
		G_PARAM_READWRITE | G_PARAM_EXPLICIT_NOTIFY);
	sb_props[SB_PROP_SEARCH_MODE] = g_param_spec_boolean("search-mode-enabled",
		"Search mode", "Search mode", FALSE, G_PARAM_READWRITE | G_PARAM_EXPLICIT_NOTIFY);
	sb_props[SB_PROP_SHOW_CLOSE] = g_param_spec_boolean("show-close-button",
		"Show close", "Show close", TRUE, G_PARAM_READWRITE | G_PARAM_EXPLICIT_NOTIFY);
	g_object_class_install_properties(oc, SB_PROP_LAST, sb_props);
}

static void gtk_search_bar_init(GtkSearchBar *self)
{
	self->child = NULL;
	self->entry = NULL;
	self->search_mode = FALSE;
	self->show_close_button = TRUE;
}

GtkWidget *gtk_search_bar_new(void) { return GTK_WIDGET(g_object_new(GTK_TYPE_SEARCH_BAR, NULL)); }
void gtk_search_bar_set_child(GtkSearchBar *bar, GtkWidget *child) { sb_set_child_impl(GTK_WIDGET(bar), child); }
GtkWidget *gtk_search_bar_get_child(GtkSearchBar *bar) { return bar ? bar->child : NULL; }
void gtk_search_bar_connect_entry(GtkSearchBar *bar, GtkEditable *entry)
{
	g_return_if_fail(GTK_IS_SEARCH_BAR(bar));
	GtkWidget *widget = GTK_IS_WIDGET(entry) ? GTK_WIDGET(entry) : NULL;
	if (widget && GTK_IS_EDITABLE(widget)) {
		GtkEditableInterface *iface = GTK_EDITABLE_GET_IFACE(entry);
		if (iface && iface->get_delegate) {
			GtkEditable *delegate = iface->get_delegate(entry);
			if (delegate && GTK_IS_WIDGET(delegate))
				widget = GTK_WIDGET(delegate);
		}
	}
	bar->entry = widget;
}
gboolean gtk_search_bar_get_search_mode(GtkSearchBar *bar)
{
	g_return_val_if_fail(GTK_IS_SEARCH_BAR(bar), FALSE);
	return bar->search_mode;
}
void gtk_search_bar_set_search_mode(GtkSearchBar *bar, gboolean search_mode)
{
	g_return_if_fail(GTK_IS_SEARCH_BAR(bar));
	search_mode = search_mode != FALSE;
	if (bar->search_mode == search_mode)
		return;
	bar->search_mode = search_mode;
	if (bar->child)
		gtk_widget_set_visible(bar->child, search_mode);
	if (sb_props[SB_PROP_SEARCH_MODE])
		g_object_notify_by_pspec(G_OBJECT(bar), sb_props[SB_PROP_SEARCH_MODE]);
	gtk_widget_queue_resize(GTK_WIDGET(bar));
	if (search_mode) {
		if (bar->entry)
			gtk_widget_grab_focus(bar->entry);
		else if (bar->child)
			gtk_widget_child_focus(bar->child, GTK_DIR_TAB_FORWARD);
	}
}
gboolean gtk_search_bar_get_show_close_button(GtkSearchBar *bar)
{
	g_return_val_if_fail(GTK_IS_SEARCH_BAR(bar), FALSE);
	return bar->show_close_button;
}
void gtk_search_bar_set_show_close_button(GtkSearchBar *bar, gboolean visible)
{
	g_return_if_fail(GTK_IS_SEARCH_BAR(bar));
	bar->show_close_button = visible != FALSE;
}
gboolean gtk_search_bar_handle_event(GtkSearchBar *bar, GdkEvent *event)
{
	(void)bar; (void)event;
	return FALSE;
}
