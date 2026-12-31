/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK GtkSingleSelection — single item selection model wrapping a
 * GListModel with upstream autoselect/can-unselect semantics.
 */
#include "gtk-private.h"

#include <gtk/gtksingleselection.h>

#include <string.h>

struct _GtkSingleSelection {
	GObject parent_instance;
};

typedef struct {
	GListModel *model; /* owned */
	gulong model_handler;
	guint selected; /* G_MAXUINT = GTK_INVALID_LIST_POSITION */
	gboolean autoselect;
	gboolean can_unselect;
	gpointer selected_item; /* owned object ref, or raw borrowed pointer for non-objects */
} GtkSingleSelectionPrivate;

enum {
	PROP_SS_0 = 0,
	PROP_SS_MODEL,
	PROP_SS_SELECTED,
	PROP_SS_SELECTED_ITEM,
	PROP_SS_AUTOSELECT,
	PROP_SS_CAN_UNSELECT,
	PROP_SS_ITEM_TYPE,
	PROP_SS_N_ITEMS,
	N_SS_PROPS
};

static GParamSpec *ss_props[N_SS_PROPS];

static void single_selection_list_model_init(GListModelInterface *iface);
static void single_selection_model_iface_init(GtkSelectionModelInterface *iface);

G_DEFINE_FINAL_TYPE_WITH_CODE(
	GtkSingleSelection, gtk_single_selection, G_TYPE_OBJECT,
	G_ADD_PRIVATE(GtkSingleSelection)
		G_IMPLEMENT_INTERFACE(G_TYPE_LIST_MODEL, single_selection_list_model_init)
			G_IMPLEMENT_INTERFACE(GTK_TYPE_SELECTION_MODEL,
					      single_selection_model_iface_init))

static GtkSingleSelectionPrivate *ss_priv(GtkSingleSelection *self)
{
	return g_type_instance_get_private((GTypeInstance *)self, GTK_TYPE_SINGLE_SELECTION);
}

static void ss_item_release(gpointer item)
{
	if (item && G_IS_OBJECT(item))
		g_object_unref(item);
}

static guint ss_n_items(GtkSingleSelection *self)
{
	GtkSingleSelectionPrivate *priv = ss_priv(self);
	return priv->model ? g_list_model_get_n_items(priv->model) : 0;
}

static void ss_refresh_selected_item(GtkSingleSelection *self)
{
	GtkSingleSelectionPrivate *priv = ss_priv(self);
	gpointer item = NULL;
	if (priv->model && priv->selected != GTK_INVALID_LIST_POSITION &&
	    priv->selected < ss_n_items(self)) {
		item = g_list_model_get_item(priv->model, priv->selected);
		if (item && !G_IS_OBJECT(item)) {
			/* GListModel items are GObjects in upstream; keep the raw
			 * pointer borrowed without owning it if a custom model
			 * returns a plain pointer. */
			item = NULL;
		}
	}
	if (priv->selected_item != item) {
		ss_item_release(priv->selected_item);
		priv->selected_item = item;
	} else if (item) {
		g_object_unref(item);
	}
}

static void ss_emit_selection_range(GtkSingleSelection *self, guint old_sel, guint new_sel)
{
	if (old_sel == new_sel)
		return;
	guint pos, n;
	if (old_sel == GTK_INVALID_LIST_POSITION) {
		pos = new_sel;
		n = 1;
	} else if (new_sel == GTK_INVALID_LIST_POSITION) {
		pos = old_sel;
		n = 1;
	} else {
		pos = old_sel < new_sel ? old_sel : new_sel;
		guint hi = old_sel > new_sel ? old_sel : new_sel;
		n = hi - pos + 1;
	}
	gtk_selection_model_selection_changed(GTK_SELECTION_MODEL(self), pos, n);
}

static gboolean ss_apply_selected(GtkSingleSelection *self, guint new_sel, gboolean emit)
{
	GtkSingleSelectionPrivate *priv = ss_priv(self);
	if (new_sel == priv->selected)
		return FALSE;
	guint old_sel = priv->selected;
	priv->selected = new_sel;
	ss_refresh_selected_item(self);
	if (emit)
		ss_emit_selection_range(self, old_sel, new_sel);
	g_object_notify_by_pspec(G_OBJECT(self), ss_props[PROP_SS_SELECTED]);
	g_object_notify_by_pspec(G_OBJECT(self), ss_props[PROP_SS_SELECTED_ITEM]);
	return TRUE;
}

static void single_selection_items_changed(GListModel *model, guint position, guint removed,
					   guint added, gpointer data)
{
	(void)model;
	GtkSingleSelection *self = GTK_SINGLE_SELECTION(data);
	GtkSingleSelectionPrivate *priv = ss_priv(self);
	guint new_n = model ? g_list_model_get_n_items(model) : 0;
	guint old_n = new_n + removed >= added ? new_n + removed - added : 0;
	guint old_sel = priv->selected;
	guint new_sel = old_sel;

	if (old_sel != GTK_INVALID_LIST_POSITION) {
		if (old_sel < position) {
			/* unchanged */
		} else if (old_sel >= position + removed) {
			new_sel = old_sel + added - removed;
		} else {
			/* selected item was removed */
			if (priv->autoselect && new_n > 0)
				new_sel = position < new_n ? position : new_n - 1;
			else
				new_sel = GTK_INVALID_LIST_POSITION;
		}
	} else if (priv->autoselect && new_n > 0) {
		new_sel = 0;
	}
	if (new_sel != GTK_INVALID_LIST_POSITION && new_sel >= new_n)
		new_sel = priv->autoselect && new_n > 0 ? new_n - 1 : GTK_INVALID_LIST_POSITION;

	if (new_sel != old_sel) {
		priv->selected = new_sel;
		ss_refresh_selected_item(self);
	}
	g_list_model_items_changed(G_LIST_MODEL(self), position, removed, added);
	if (old_n != new_n)
		g_object_notify_by_pspec(G_OBJECT(self), ss_props[PROP_SS_N_ITEMS]);
	if (new_sel != old_sel) {
		ss_emit_selection_range(self, old_sel, new_sel);
		g_object_notify_by_pspec(G_OBJECT(self), ss_props[PROP_SS_SELECTED]);
		g_object_notify_by_pspec(G_OBJECT(self), ss_props[PROP_SS_SELECTED_ITEM]);
	}
}

static void single_selection_set_model_internal(GtkSingleSelection *self, GListModel *model,
						 GParamSpec *pspec)
{
	GtkSingleSelectionPrivate *priv = ss_priv(self);
	if (priv->model == model) {
		if (pspec)
			g_object_notify_by_pspec(G_OBJECT(self), pspec);
		return;
	}
	guint old_n = ss_n_items(self);
	guint old_sel = priv->selected;
	GType old_item_type = priv->model ? g_list_model_get_item_type(priv->model) : G_TYPE_OBJECT;
	if (priv->model) {
		if (priv->model_handler)
			g_signal_handler_disconnect(priv->model, priv->model_handler);
		priv->model_handler = 0;
		g_object_unref(priv->model);
		priv->model = NULL;
	}
	priv->model = model ? g_object_ref(model) : NULL;
	if (priv->model) {
		priv->model_handler =
			g_signal_connect(priv->model, "items-changed",
					 G_CALLBACK(single_selection_items_changed), self);
	}
	guint new_n = ss_n_items(self);
	guint new_sel = priv->autoselect && new_n > 0 ? 0 : GTK_INVALID_LIST_POSITION;
	priv->selected = new_sel;
	ss_refresh_selected_item(self);
	GType new_item_type = priv->model ? g_list_model_get_item_type(priv->model) : G_TYPE_OBJECT;
	if (old_n != 0 || new_n != 0)
		g_list_model_items_changed(G_LIST_MODEL(self), 0, old_n, new_n);
	if (new_sel != old_sel)
		ss_emit_selection_range(self, old_sel, new_sel);
	if (pspec)
		g_object_notify_by_pspec(G_OBJECT(self), pspec);
	g_object_notify_by_pspec(G_OBJECT(self), ss_props[PROP_SS_N_ITEMS]);
	g_object_notify_by_pspec(G_OBJECT(self), ss_props[PROP_SS_SELECTED]);
	g_object_notify_by_pspec(G_OBJECT(self), ss_props[PROP_SS_SELECTED_ITEM]);
	if (old_item_type != new_item_type)
		g_object_notify_by_pspec(G_OBJECT(self), ss_props[PROP_SS_ITEM_TYPE]);
}

/* ------------------------------------------------------------------ */
/* GListModel                                                          */
/* ------------------------------------------------------------------ */

static GType ss_get_item_type(GListModel *list)
{
	GtkSingleSelectionPrivate *priv = ss_priv(GTK_SINGLE_SELECTION(list));
	return priv->model ? g_list_model_get_item_type(priv->model) : G_TYPE_OBJECT;
}

static guint ss_get_n_items(GListModel *list)
{
	return ss_n_items(GTK_SINGLE_SELECTION(list));
}

static gpointer ss_get_item(GListModel *list, guint position)
{
	GtkSingleSelectionPrivate *priv = ss_priv(GTK_SINGLE_SELECTION(list));
	if (!priv->model)
		return NULL;
	return g_list_model_get_item(priv->model, position);
}

static void single_selection_list_model_init(GListModelInterface *iface)
{
	iface->get_item_type = ss_get_item_type;
	iface->get_n_items = ss_get_n_items;
	iface->get_item = ss_get_item;
}

/* ------------------------------------------------------------------ */
/* GtkSelectionModel                                                   */
/* ------------------------------------------------------------------ */

static gboolean ss_is_selected(GtkSelectionModel *model, guint position)
{
	GtkSingleSelectionPrivate *priv = ss_priv(GTK_SINGLE_SELECTION(model));
	return priv->selected != GTK_INVALID_LIST_POSITION && priv->selected == position;
}

static GtkBitset *ss_get_selection_in_range(GtkSelectionModel *model, guint position,
					    guint n_items)
{
	GtkSingleSelection *self = GTK_SINGLE_SELECTION(model);
	GtkSingleSelectionPrivate *priv = ss_priv(self);
	GtkBitset *bits = gtk_bitset_new_empty();
	if (priv->selected != GTK_INVALID_LIST_POSITION && n_items > 0 &&
	    priv->selected >= position && priv->selected - position < n_items)
		gtk_bitset_add(bits, priv->selected);
	return bits;
}

static gboolean ss_select_item(GtkSelectionModel *model, guint position, gboolean unselect_rest)
{
	(void)unselect_rest;
	GtkSingleSelection *self = GTK_SINGLE_SELECTION(model);
	GtkSingleSelectionPrivate *priv = ss_priv(self);
	guint n = ss_n_items(self);
	if (position >= n) {
		if (priv->autoselect && n > 0)
			return TRUE;
		ss_apply_selected(self, GTK_INVALID_LIST_POSITION, TRUE);
		return TRUE;
	}
	if (priv->selected == position)
		return TRUE;
	ss_apply_selected(self, position, TRUE);
	return TRUE;
}

static gboolean ss_unselect_item(GtkSelectionModel *model, guint position)
{
	GtkSingleSelection *self = GTK_SINGLE_SELECTION(model);
	GtkSingleSelectionPrivate *priv = ss_priv(self);
	if (priv->selected == GTK_INVALID_LIST_POSITION || priv->selected != position)
		return FALSE;
	if (priv->autoselect || !priv->can_unselect)
		return FALSE;
	ss_apply_selected(self, GTK_INVALID_LIST_POSITION, TRUE);
	return TRUE;
}

static gboolean ss_unselect_all(GtkSelectionModel *model)
{
	GtkSingleSelection *self = GTK_SINGLE_SELECTION(model);
	GtkSingleSelectionPrivate *priv = ss_priv(self);
	if (priv->selected == GTK_INVALID_LIST_POSITION)
		return FALSE;
	if (priv->autoselect || !priv->can_unselect)
		return FALSE;
	ss_apply_selected(self, GTK_INVALID_LIST_POSITION, TRUE);
	return TRUE;
}

static void single_selection_model_iface_init(GtkSelectionModelInterface *iface)
{
	iface->is_selected = ss_is_selected;
	iface->get_selection_in_range = ss_get_selection_in_range;
	iface->select_item = ss_select_item;
	iface->unselect_item = ss_unselect_item;
	iface->unselect_all = ss_unselect_all;
}

/* ------------------------------------------------------------------ */
/* Public API                                                          */
/* ------------------------------------------------------------------ */

GtkSingleSelection *gtk_single_selection_new(GListModel *model)
{
	GtkSingleSelection *self = g_object_new(GTK_TYPE_SINGLE_SELECTION, NULL);
	single_selection_set_model_internal(self, model, NULL);
	if (model)
		g_object_unref(model);
	return self;
}

GListModel *gtk_single_selection_get_model(GtkSingleSelection *self)
{
	g_return_val_if_fail(GTK_IS_SINGLE_SELECTION(self), NULL);
	return ss_priv(self)->model;
}

void gtk_single_selection_set_model(GtkSingleSelection *self, GListModel *model)
{
	g_return_if_fail(GTK_IS_SINGLE_SELECTION(self));
	single_selection_set_model_internal(self, model, ss_props[PROP_SS_MODEL]);
}

guint gtk_single_selection_get_selected(GtkSingleSelection *self)
{
	g_return_val_if_fail(GTK_IS_SINGLE_SELECTION(self), GTK_INVALID_LIST_POSITION);
	return ss_priv(self)->selected;
}

void gtk_single_selection_set_selected(GtkSingleSelection *self, guint position)
{
	g_return_if_fail(GTK_IS_SINGLE_SELECTION(self));
	GtkSingleSelectionPrivate *priv = ss_priv(self);
	guint n = ss_n_items(self);
	if (position >= n)
		position = GTK_INVALID_LIST_POSITION;
	if (position == priv->selected)
		return;
	if (position == GTK_INVALID_LIST_POSITION) {
		/* Property semantics: autoselect keeps a selection when the model
		 * is non-empty; otherwise unselection is always allowed. */
		if (priv->autoselect && n > 0)
			return;
		ss_apply_selected(self, GTK_INVALID_LIST_POSITION, TRUE);
		return;
	}
	ss_apply_selected(self, position, TRUE);
}

gpointer gtk_single_selection_get_selected_item(GtkSingleSelection *self)
{
	g_return_val_if_fail(GTK_IS_SINGLE_SELECTION(self), NULL);
	GtkSingleSelectionPrivate *priv = ss_priv(self);
	if (priv->selected == GTK_INVALID_LIST_POSITION || !priv->model)
		return NULL;
	if (priv->selected_item)
		return priv->selected_item;
	if (priv->selected < ss_n_items(self)) {
		gpointer item = g_list_model_get_item(priv->model, priv->selected);
		if (item && G_IS_OBJECT(item)) {
			/* Store an owned reference; the public getter returns it
			 * borrowed like upstream. */
			priv->selected_item = item;
			return item;
		}
	}
	return NULL;
}

gboolean gtk_single_selection_get_autoselect(GtkSingleSelection *self)
{
	g_return_val_if_fail(GTK_IS_SINGLE_SELECTION(self), FALSE);
	return ss_priv(self)->autoselect;
}

void gtk_single_selection_set_autoselect(GtkSingleSelection *self, gboolean autoselect)
{
	g_return_if_fail(GTK_IS_SINGLE_SELECTION(self));
	GtkSingleSelectionPrivate *priv = ss_priv(self);
	autoselect = autoselect != FALSE;
	if (priv->autoselect == autoselect)
		return;
	priv->autoselect = autoselect;
	g_object_notify_by_pspec(G_OBJECT(self), ss_props[PROP_SS_AUTOSELECT]);
	if (autoselect && priv->selected == GTK_INVALID_LIST_POSITION) {
		guint n = ss_n_items(self);
		if (n > 0)
			ss_apply_selected(self, 0, TRUE);
	}
}

gboolean gtk_single_selection_get_can_unselect(GtkSingleSelection *self)
{
	g_return_val_if_fail(GTK_IS_SINGLE_SELECTION(self), FALSE);
	return ss_priv(self)->can_unselect;
}

void gtk_single_selection_set_can_unselect(GtkSingleSelection *self, gboolean can_unselect)
{
	g_return_if_fail(GTK_IS_SINGLE_SELECTION(self));
	GtkSingleSelectionPrivate *priv = ss_priv(self);
	can_unselect = can_unselect != FALSE;
	if (priv->can_unselect == can_unselect)
		return;
	priv->can_unselect = can_unselect;
	g_object_notify_by_pspec(G_OBJECT(self), ss_props[PROP_SS_CAN_UNSELECT]);
}

/* ------------------------------------------------------------------ */
/* GObject plumbing                                                    */
/* ------------------------------------------------------------------ */

static void gtk_single_selection_set_property(GObject *object, guint prop_id,
					      const GValue *value, GParamSpec *pspec)
{
	(void)pspec;
	GtkSingleSelection *self = GTK_SINGLE_SELECTION(object);
	switch (prop_id) {
	case PROP_SS_MODEL:
		gtk_single_selection_set_model(self, g_value_get_object(value));
		break;
	case PROP_SS_SELECTED:
		gtk_single_selection_set_selected(self, g_value_get_uint(value));
		break;
	case PROP_SS_AUTOSELECT:
		gtk_single_selection_set_autoselect(self, g_value_get_boolean(value));
		break;
	case PROP_SS_CAN_UNSELECT:
		gtk_single_selection_set_can_unselect(self, g_value_get_boolean(value));
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
		break;
	}
}

static void gtk_single_selection_get_property(GObject *object, guint prop_id, GValue *value,
					      GParamSpec *pspec)
{
	(void)pspec;
	GtkSingleSelection *self = GTK_SINGLE_SELECTION(object);
	GtkSingleSelectionPrivate *priv = ss_priv(self);
	switch (prop_id) {
	case PROP_SS_MODEL:
		g_value_set_object(value, priv->model);
		break;
	case PROP_SS_SELECTED:
		g_value_set_uint(value, priv->selected);
		break;
	case PROP_SS_SELECTED_ITEM:
		g_value_set_object(value, gtk_single_selection_get_selected_item(self));
		break;
	case PROP_SS_AUTOSELECT:
		g_value_set_boolean(value, priv->autoselect);
		break;
	case PROP_SS_CAN_UNSELECT:
		g_value_set_boolean(value, priv->can_unselect);
		break;
	case PROP_SS_ITEM_TYPE:
		g_value_set_gtype(value, ss_get_item_type(G_LIST_MODEL(self)));
		break;
	case PROP_SS_N_ITEMS:
		g_value_set_uint(value, ss_n_items(self));
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
		break;
	}
}

static void gtk_single_selection_dispose(GObject *object)
{
	GtkSingleSelection *self = GTK_SINGLE_SELECTION(object);
	GtkSingleSelectionPrivate *priv = ss_priv(self);
	if (priv->model) {
		if (priv->model_handler)
			g_signal_handler_disconnect(priv->model, priv->model_handler);
		priv->model_handler = 0;
		g_clear_object(&priv->model);
	}
	ss_item_release(priv->selected_item);
	priv->selected_item = NULL;
	G_OBJECT_CLASS(gtk_single_selection_parent_class)->dispose(object);
}

static void gtk_single_selection_class_init(GtkSingleSelectionClass *klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS(klass);
	object_class->set_property = gtk_single_selection_set_property;
	object_class->get_property = gtk_single_selection_get_property;
	object_class->dispose = gtk_single_selection_dispose;

	ss_props[PROP_SS_MODEL] =
		g_param_spec_object("model", "Model", "The wrapped list model", G_TYPE_LIST_MODEL,
				    G_PARAM_READWRITE);
	ss_props[PROP_SS_SELECTED] =
		g_param_spec_uint("selected", "Selected", "Selected item position", 0,
				  G_MAXUINT, GTK_INVALID_LIST_POSITION, G_PARAM_READWRITE);
	ss_props[PROP_SS_SELECTED_ITEM] =
		g_param_spec_object("selected-item", "Selected item", "The selected item",
				    G_TYPE_OBJECT, G_PARAM_READABLE);
	ss_props[PROP_SS_AUTOSELECT] =
		g_param_spec_boolean("autoselect", "Autoselect",
				     "Whether an item is always selected", TRUE,
				     G_PARAM_READWRITE);
	ss_props[PROP_SS_CAN_UNSELECT] =
		g_param_spec_boolean("can-unselect", "Can unselect",
				     "Whether the selected item can be unselected", FALSE,
				     G_PARAM_READWRITE);
	ss_props[PROP_SS_ITEM_TYPE] =
		g_param_spec_gtype("item-type", "Item type", "Type of items", G_TYPE_OBJECT,
				   G_PARAM_READABLE);
	ss_props[PROP_SS_N_ITEMS] =
		g_param_spec_uint("n-items", "N items", "Number of items", 0, G_MAXUINT, 0,
				  G_PARAM_READABLE);
	g_object_class_install_properties(object_class, N_SS_PROPS, ss_props);
}

static void gtk_single_selection_init(GtkSingleSelection *self)
{
	GtkSingleSelectionPrivate *priv = ss_priv(self);
	priv->model = NULL;
	priv->model_handler = 0;
	priv->selected = GTK_INVALID_LIST_POSITION;
	priv->autoselect = TRUE;
	priv->can_unselect = FALSE;
	priv->selected_item = NULL;
}
