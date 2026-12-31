/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK GtkListView — virtualized single-column list widget built on the
 * internal DtkListBase foundation and GtkListItemFactory.
 */
#include "dtk-listbase-private.h"
#include "gtk-widgets-private.h"

#include <gtk/gtklistview.h>

#include <string.h>

struct _GtkListView {
	DtkListBase parent_instance;
};

typedef struct {
	GtkListItemFactory *factory; /* owned */
	GtkListItemFactory *header_factory; /* owned */
	gboolean show_separators;
	gboolean single_click_activate;
	gboolean enable_rubberband;
	GtkListTabBehavior tab_behavior;
} GtkListViewPrivate;

enum {
	PROP_LV_0 = 0,
	PROP_LV_MODEL,
	PROP_LV_FACTORY,
	PROP_LV_HEADER_FACTORY,
	PROP_LV_SHOW_SEPARATORS,
	PROP_LV_SINGLE_CLICK_ACTIVATE,
	PROP_LV_ENABLE_RUBBERBAND,
	PROP_LV_TAB_BEHAVIOR,
	N_LV_PROPS
};

static GParamSpec *lv_props[N_LV_PROPS];

G_DEFINE_FINAL_TYPE_WITH_PRIVATE(GtkListView, gtk_list_view, DTK_TYPE_LIST_BASE)

static GtkListViewPrivate *lv_priv(GtkListView *self)
{
	return g_type_instance_get_private((GTypeInstance *)self, GTK_TYPE_LIST_VIEW);
}

/* ------------------------------------------------------------------ */
/* DtkListBaseHooks                                                    */
/* ------------------------------------------------------------------ */

static GtkWidget *lv_row_create_content(DtkListBase *base, DtkListRow *row)
{
	GtkListView *self = GTK_LIST_VIEW(base);
	GtkListViewPrivate *priv = lv_priv(self);
	GtkListItem *listitem = g_object_new(GTK_TYPE_LIST_ITEM, NULL);
	GtkWidget *cell = dtk_list_cell_new(listitem);
	gtk_widget_set_parent(cell, GTK_WIDGET(row));
	row->content = cell;
	dtk_list_item_set_parent_widget(listitem, cell);
	if (priv->factory)
		dtk_list_item_factory_setup(priv->factory, G_OBJECT(listitem));
	g_object_unref(listitem);
	if (priv->header_factory) {
		row->section_header = dtk_list_header_host_new();
		gtk_widget_set_parent(row->section_header, GTK_WIDGET(row));
		gtk_widget_set_visible(row->section_header, FALSE);
		gtk_widget_set_child_visible(row->section_header, FALSE);
		row->list_header = dtk_list_header_new_internal();
		dtk_list_header_set_parent_widget(row->list_header, row->section_header);
		dtk_list_item_factory_setup(priv->header_factory,
					    G_OBJECT(row->list_header));
	}
	return cell;
}

static void lv_row_bind(DtkListBase *base, DtkListRow *row, guint position, gpointer item)
{
	GtkListView *self = GTK_LIST_VIEW(base);
	GtkListViewPrivate *priv = lv_priv(self);
	DtkListCell *cell = DTK_LIST_ROW(row)->content ? (DtkListCell *)row->content : NULL;
	GtkListItem *listitem = cell ? dtk_list_cell_get_listitem(cell) : NULL;
	if (!listitem)
		return;
	dtk_list_item_reset_flags_internal(listitem);
	dtk_list_item_set_item_internal(listitem, item);
	dtk_list_item_set_position_internal(listitem, position);
	if (priv->factory)
		dtk_list_item_factory_bind(priv->factory, G_OBJECT(listitem));
	if (row->section_header && row->list_header && priv->header_factory) {
		gboolean show = FALSE;
		guint start = 0, end = 0;
		GtkSelectionModel *model = dtk_list_base_get_model_internal(base);
		if (model && G_TYPE_CHECK_INSTANCE_TYPE(model, GTK_TYPE_SECTION_MODEL)) {
			gtk_section_model_get_section(GTK_SECTION_MODEL(model), position,
						      &start, &end);
			show = start == position;
		}
		if (row->header_bound) {
			dtk_list_item_factory_unbind(priv->header_factory,
						     G_OBJECT(row->list_header));
			row->header_bound = FALSE;
		}
		if (show) {
			dtk_list_header_update_internal(row->list_header, item, start, end);
			gtk_widget_set_visible(row->section_header, TRUE);
			gtk_widget_set_child_visible(row->section_header, TRUE);
			dtk_list_item_factory_bind(priv->header_factory,
						   G_OBJECT(row->list_header));
			row->header_bound = TRUE;
		} else {
			gtk_widget_set_visible(row->section_header, FALSE);
			gtk_widget_set_child_visible(row->section_header, FALSE);
		}
	}
}

static void lv_row_unbind(DtkListBase *base, DtkListRow *row)
{
	GtkListView *self = GTK_LIST_VIEW(base);
	GtkListViewPrivate *priv = lv_priv(self);
	DtkListCell *cell = row->content ? (DtkListCell *)row->content : NULL;
	GtkListItem *listitem = cell ? dtk_list_cell_get_listitem(cell) : NULL;
	if (!listitem)
		return;
	if (priv->factory)
		dtk_list_item_factory_unbind(priv->factory, G_OBJECT(listitem));
	if (row->section_header && row->list_header && priv->header_factory) {
		if (row->header_bound) {
			dtk_list_item_factory_unbind(priv->header_factory,
						     G_OBJECT(row->list_header));
			row->header_bound = FALSE;
		}
		gtk_widget_set_visible(row->section_header, FALSE);
		gtk_widget_set_child_visible(row->section_header, FALSE);
	}
	dtk_list_item_set_item_internal(listitem, NULL);
	dtk_list_item_set_position_internal(listitem, GTK_INVALID_LIST_POSITION);
	dtk_list_item_set_selected_internal(listitem, FALSE);
}

static void lv_row_teardown(DtkListBase *base, DtkListRow *row)
{
	GtkListView *self = GTK_LIST_VIEW(base);
	GtkListViewPrivate *priv = lv_priv(self);
	if (row->list_header) {
		if (row->header_bound && priv->header_factory) {
			dtk_list_item_factory_unbind(priv->header_factory,
						     G_OBJECT(row->list_header));
			row->header_bound = FALSE;
		}
		if (priv->header_factory)
			dtk_list_item_factory_teardown(priv->header_factory,
						       G_OBJECT(row->list_header));
		gtk_list_header_set_child(row->list_header, NULL);
		dtk_list_header_set_parent_widget(row->list_header, NULL);
		g_object_unref(row->list_header);
		row->list_header = NULL;
	}
	if (row->section_header) {
		gtk_widget_unparent(row->section_header);
		row->section_header = NULL;
	}
	DtkListCell *cell = row->content ? (DtkListCell *)row->content : NULL;
	if (!cell)
		return;
	GtkListItem *listitem = dtk_list_cell_get_listitem(cell);
	if (!listitem)
		return;
	if (priv->factory)
		dtk_list_item_factory_teardown(priv->factory, G_OBJECT(listitem));
	gtk_list_item_set_child(listitem, NULL);
	dtk_list_cell_set_listitem(cell, NULL);
}

static void lv_row_query_flags(DtkListBase *base, DtkListRow *row)
{
	(void)base;
	DtkListCell *cell = row->content ? (DtkListCell *)row->content : NULL;
	GtkListItem *listitem = cell ? dtk_list_cell_get_listitem(cell) : NULL;
	if (!listitem)
		return;
	row->selectable = gtk_list_item_get_selectable(listitem);
	row->activatable = gtk_list_item_get_activatable(listitem);
	row->focusable = gtk_list_item_get_focusable(listitem);
}

static void lv_row_set_selected(DtkListBase *base, DtkListRow *row, gboolean selected)
{
	(void)base;
	DtkListCell *cell = row->content ? (DtkListCell *)row->content : NULL;
	GtkListItem *listitem = cell ? dtk_list_cell_get_listitem(cell) : NULL;
	if (listitem)
		dtk_list_item_set_selected_internal(listitem, selected);
}

static gboolean lv_row_is_activatable(DtkListBase *base, DtkListRow *row)
{
	(void)base;
	return row->activatable;
}

static gboolean lv_row_is_activatable_at(DtkListBase *base, guint position)
{
	DtkListRow *row = dtk_list_base_find_active_row(base, position);
	if (row)
		return row->activatable;
	return TRUE;
}

static const DtkListBaseHooks list_view_hooks = {
	.row_create_content = lv_row_create_content,
	.row_bind = lv_row_bind,
	.row_unbind = lv_row_unbind,
	.row_teardown = lv_row_teardown,
	.row_query_flags = lv_row_query_flags,
	.row_set_selected = lv_row_set_selected,
	.row_is_activatable = lv_row_is_activatable,
	.row_is_activatable_at = lv_row_is_activatable_at,
};

/* ------------------------------------------------------------------ */
/* Public API                                                          */
/* ------------------------------------------------------------------ */

GtkWidget *gtk_list_view_new(GtkSelectionModel *model, GtkListItemFactory *factory)
{
	GtkListView *self = g_object_new(GTK_TYPE_LIST_VIEW, NULL);
	gtk_list_view_set_model(self, model);
	if (model)
		g_object_unref(model);
	gtk_list_view_set_factory(self, factory);
	if (factory)
		g_object_unref(factory);
	return GTK_WIDGET(self);
}

GtkSelectionModel *gtk_list_view_get_model(GtkListView *self)
{
	g_return_val_if_fail(GTK_IS_LIST_VIEW(self), NULL);
	return dtk_list_base_get_model_internal(DTK_LIST_BASE(self));
}

void gtk_list_view_set_model(GtkListView *self, GtkSelectionModel *model)
{
	g_return_if_fail(GTK_IS_LIST_VIEW(self));
	if (dtk_list_base_get_model_internal(DTK_LIST_BASE(self)) == model) {
		g_object_notify_by_pspec(G_OBJECT(self), lv_props[PROP_LV_MODEL]);
		return;
	}
	dtk_list_base_set_model_internal(DTK_LIST_BASE(self), model);
	g_object_notify_by_pspec(G_OBJECT(self), lv_props[PROP_LV_MODEL]);
}

void gtk_list_view_set_factory(GtkListView *self, GtkListItemFactory *factory)
{
	g_return_if_fail(GTK_IS_LIST_VIEW(self));
	GtkListViewPrivate *priv = lv_priv(self);
	if (priv->factory == factory) {
		g_object_notify_by_pspec(G_OBJECT(self), lv_props[PROP_LV_FACTORY]);
		return;
	}
	/* Tear down existing rows with the old factory before swapping. */
	dtk_list_base_rebuild_rows(DTK_LIST_BASE(self));
	if (priv->factory)
		g_object_unref(priv->factory);
	priv->factory = factory ? g_object_ref(factory) : NULL;
	g_object_notify_by_pspec(G_OBJECT(self), lv_props[PROP_LV_FACTORY]);
	dtk_list_base_request_relayout(DTK_LIST_BASE(self));
}

GtkListItemFactory *gtk_list_view_get_factory(GtkListView *self)
{
	g_return_val_if_fail(GTK_IS_LIST_VIEW(self), NULL);
	return lv_priv(self)->factory;
}

void gtk_list_view_set_header_factory(GtkListView *self, GtkListItemFactory *factory)
{
	g_return_if_fail(GTK_IS_LIST_VIEW(self));
	GtkListViewPrivate *priv = lv_priv(self);
	if (priv->header_factory == factory)
		return;
	dtk_list_base_rebuild_rows(DTK_LIST_BASE(self));
	if (priv->header_factory)
		g_object_unref(priv->header_factory);
	priv->header_factory = factory ? g_object_ref(factory) : NULL;
	g_object_notify_by_pspec(G_OBJECT(self), lv_props[PROP_LV_HEADER_FACTORY]);
	dtk_list_base_request_relayout(DTK_LIST_BASE(self));
}

GtkListItemFactory *gtk_list_view_get_header_factory(GtkListView *self)
{
	g_return_val_if_fail(GTK_IS_LIST_VIEW(self), NULL);
	return lv_priv(self)->header_factory;
}

void gtk_list_view_set_show_separators(GtkListView *self, gboolean show_separators)
{
	g_return_if_fail(GTK_IS_LIST_VIEW(self));
	show_separators = show_separators != FALSE;
	GtkListViewPrivate *priv = lv_priv(self);
	if (priv->show_separators == show_separators)
		return;
	priv->show_separators = show_separators;
	dtk_list_base_set_show_separators_internal(DTK_LIST_BASE(self), show_separators);
	g_object_notify_by_pspec(G_OBJECT(self), lv_props[PROP_LV_SHOW_SEPARATORS]);
}

gboolean gtk_list_view_get_show_separators(GtkListView *self)
{
	g_return_val_if_fail(GTK_IS_LIST_VIEW(self), FALSE);
	return lv_priv(self)->show_separators;
}

void gtk_list_view_set_single_click_activate(GtkListView *self, gboolean single_click_activate)
{
	g_return_if_fail(GTK_IS_LIST_VIEW(self));
	single_click_activate = single_click_activate != FALSE;
	GtkListViewPrivate *priv = lv_priv(self);
	if (priv->single_click_activate == single_click_activate)
		return;
	priv->single_click_activate = single_click_activate;
	dtk_list_base_set_single_click_internal(DTK_LIST_BASE(self), single_click_activate);
	g_object_notify_by_pspec(G_OBJECT(self), lv_props[PROP_LV_SINGLE_CLICK_ACTIVATE]);
}

gboolean gtk_list_view_get_single_click_activate(GtkListView *self)
{
	g_return_val_if_fail(GTK_IS_LIST_VIEW(self), FALSE);
	return lv_priv(self)->single_click_activate;
}

void gtk_list_view_set_enable_rubberband(GtkListView *self, gboolean enable_rubberband)
{
	g_return_if_fail(GTK_IS_LIST_VIEW(self));
	enable_rubberband = enable_rubberband != FALSE;
	GtkListViewPrivate *priv = lv_priv(self);
	if (priv->enable_rubberband == enable_rubberband)
		return;
	priv->enable_rubberband = enable_rubberband;
	g_object_notify_by_pspec(G_OBJECT(self), lv_props[PROP_LV_ENABLE_RUBBERBAND]);
}

gboolean gtk_list_view_get_enable_rubberband(GtkListView *self)
{
	g_return_val_if_fail(GTK_IS_LIST_VIEW(self), FALSE);
	return lv_priv(self)->enable_rubberband;
}

void gtk_list_view_set_tab_behavior(GtkListView *self, GtkListTabBehavior tab_behavior)
{
	g_return_if_fail(GTK_IS_LIST_VIEW(self));
	GtkListViewPrivate *priv = lv_priv(self);
	if (priv->tab_behavior == tab_behavior)
		return;
	priv->tab_behavior = tab_behavior;
	g_object_notify_by_pspec(G_OBJECT(self), lv_props[PROP_LV_TAB_BEHAVIOR]);
}

GtkListTabBehavior gtk_list_view_get_tab_behavior(GtkListView *self)
{
	g_return_val_if_fail(GTK_IS_LIST_VIEW(self), GTK_LIST_TAB_ALL);
	return lv_priv(self)->tab_behavior;
}

void gtk_list_view_scroll_to(GtkListView *self, guint pos, GtkListScrollFlags flags,
			     GtkScrollInfo *scroll)
{
	g_return_if_fail(GTK_IS_LIST_VIEW(self));
	dtk_list_base_scroll_to_internal(DTK_LIST_BASE(self), pos, flags, scroll);
}

/* ------------------------------------------------------------------ */
/* GObject plumbing                                                    */
/* ------------------------------------------------------------------ */

static void gtk_list_view_set_property(GObject *object, guint prop_id, const GValue *value,
				       GParamSpec *pspec)
{
	(void)pspec;
	GtkListView *self = GTK_LIST_VIEW(object);
	switch (prop_id) {
	case PROP_LV_MODEL:
		gtk_list_view_set_model(self, g_value_get_object(value));
		break;
	case PROP_LV_FACTORY:
		gtk_list_view_set_factory(self, g_value_get_object(value));
		break;
	case PROP_LV_HEADER_FACTORY:
		gtk_list_view_set_header_factory(self, g_value_get_object(value));
		break;
	case PROP_LV_SHOW_SEPARATORS:
		gtk_list_view_set_show_separators(self, g_value_get_boolean(value));
		break;
	case PROP_LV_SINGLE_CLICK_ACTIVATE:
		gtk_list_view_set_single_click_activate(self, g_value_get_boolean(value));
		break;
	case PROP_LV_ENABLE_RUBBERBAND:
		gtk_list_view_set_enable_rubberband(self, g_value_get_boolean(value));
		break;
	case PROP_LV_TAB_BEHAVIOR:
		gtk_list_view_set_tab_behavior(self, (GtkListTabBehavior)g_value_get_enum(value));
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
		break;
	}
}

static void gtk_list_view_get_property(GObject *object, guint prop_id, GValue *value,
				       GParamSpec *pspec)
{
	(void)pspec;
	GtkListView *self = GTK_LIST_VIEW(object);
	GtkListViewPrivate *priv = lv_priv(self);
	switch (prop_id) {
	case PROP_LV_MODEL:
		g_value_set_object(value, gtk_list_view_get_model(self));
		break;
	case PROP_LV_FACTORY:
		g_value_set_object(value, priv->factory);
		break;
	case PROP_LV_HEADER_FACTORY:
		g_value_set_object(value, priv->header_factory);
		break;
	case PROP_LV_SHOW_SEPARATORS:
		g_value_set_boolean(value, priv->show_separators);
		break;
	case PROP_LV_SINGLE_CLICK_ACTIVATE:
		g_value_set_boolean(value, priv->single_click_activate);
		break;
	case PROP_LV_ENABLE_RUBBERBAND:
		g_value_set_boolean(value, priv->enable_rubberband);
		break;
	case PROP_LV_TAB_BEHAVIOR:
		g_value_set_enum(value, (int)priv->tab_behavior);
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
		break;
	}
}

static void gtk_list_view_finalize(GObject *object)
{
	GtkListView *self = GTK_LIST_VIEW(object);
	GtkListViewPrivate *priv = lv_priv(self);
	if (priv->factory) {
		g_object_unref(priv->factory);
		priv->factory = NULL;
	}
	if (priv->header_factory) {
		g_object_unref(priv->header_factory);
		priv->header_factory = NULL;
	}
	G_OBJECT_CLASS(gtk_list_view_parent_class)->finalize(object);
}

static void gtk_list_view_class_init(GtkListViewClass *klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS(klass);
	GtkWidgetClass *widget_class = GTK_WIDGET_CLASS(klass);
	object_class->set_property = gtk_list_view_set_property;
	object_class->get_property = gtk_list_view_get_property;
	object_class->finalize = gtk_list_view_finalize;
	gtk_widget_class_set_css_name(widget_class, "listview");

	lv_props[PROP_LV_MODEL] =
		g_param_spec_object("model", "Model", "The selection model",
				    GTK_TYPE_SELECTION_MODEL, G_PARAM_READWRITE);
	lv_props[PROP_LV_FACTORY] =
		g_param_spec_object("factory", "Factory", "The list item factory",
				    GTK_TYPE_LIST_ITEM_FACTORY, G_PARAM_READWRITE);
	lv_props[PROP_LV_HEADER_FACTORY] =
		g_param_spec_object("header-factory", "Header factory", "Header factory",
				    GTK_TYPE_LIST_ITEM_FACTORY, G_PARAM_READWRITE);
	lv_props[PROP_LV_SHOW_SEPARATORS] =
		g_param_spec_boolean("show-separators", "Show separators",
				     "Show separators between rows", FALSE,
				     G_PARAM_READWRITE);
	lv_props[PROP_LV_SINGLE_CLICK_ACTIVATE] =
		g_param_spec_boolean("single-click-activate", "Single click activate",
				     "Activate on single click", FALSE, G_PARAM_READWRITE);
	lv_props[PROP_LV_ENABLE_RUBBERBAND] =
		g_param_spec_boolean("enable-rubberband", "Enable rubberband",
				     "Enable rubberband selection", FALSE,
				     G_PARAM_READWRITE);
	lv_props[PROP_LV_TAB_BEHAVIOR] =
		g_param_spec_enum("tab-behavior", "Tab behavior", "Tab key behavior",
				  GTK_TYPE_LIST_TAB_BEHAVIOR, GTK_LIST_TAB_ALL,
				  G_PARAM_READWRITE);
	g_object_class_install_properties(object_class, N_LV_PROPS, lv_props);

	g_signal_new("activate", GTK_TYPE_LIST_VIEW, G_SIGNAL_RUN_LAST,
					  0, NULL, NULL, NULL, G_TYPE_NONE, 1, G_TYPE_UINT);
}

static void gtk_list_view_init(GtkListView *self)
{
	GtkListViewPrivate *priv = lv_priv(self);
	priv->factory = NULL;
	priv->header_factory = NULL;
	priv->show_separators = FALSE;
	priv->single_click_activate = FALSE;
	priv->enable_rubberband = FALSE;
	priv->tab_behavior = GTK_LIST_TAB_ALL;
	dtk_list_base_set_hooks(DTK_LIST_BASE(self), &list_view_hooks);
	gtk_widget_add_css_class(GTK_WIDGET(self), "listview");
}
