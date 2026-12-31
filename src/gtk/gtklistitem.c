/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK GtkListItem — per-item binding object managed by list widgets and
 * their factories.
 */
#include "dtk-listbase-private.h"

#include <gtk/gtklistitem.h>

struct _GtkListItem {
	GObject parent_instance;
};

typedef struct {
	gpointer item; /* owned GObject ref when item_is_object */
	gboolean item_is_object;
	guint position;
	gboolean selected;
	gboolean selectable;
	gboolean activatable;
	gboolean focusable;
	GtkWidget *child; /* borrowed while parented to parent_widget, else owned */
	GtkWidget *parent_widget; /* borrowed target cell widget */
	gboolean own_child;
	char *accessible_label;
	char *accessible_description;
} GtkListItemPrivate;

enum {
	PROP_ITEM_0 = 0,
	PROP_ITEM,
	PROP_POSITION,
	PROP_SELECTED,
	PROP_SELECTABLE,
	PROP_ACTIVATABLE,
	PROP_FOCUSABLE,
	PROP_CHILD,
	PROP_ACCESSIBLE_LABEL,
	PROP_ACCESSIBLE_DESCRIPTION,
	N_ITEM_PROPS
};

static GParamSpec *item_props[N_ITEM_PROPS];

G_DEFINE_FINAL_TYPE_WITH_PRIVATE(GtkListItem, gtk_list_item, G_TYPE_OBJECT)

static GtkListItemPrivate *item_priv(GtkListItem *self)
{
	return g_type_instance_get_private((GTypeInstance *)self, GTK_TYPE_LIST_ITEM);
}

static void gtk_list_item_set_property(GObject *object, guint prop_id, const GValue *value,
				       GParamSpec *pspec)
{
	(void)pspec;
	GtkListItem *self = GTK_LIST_ITEM(object);
	switch (prop_id) {
	case PROP_SELECTABLE:
		gtk_list_item_set_selectable(self, g_value_get_boolean(value));
		break;
	case PROP_ACTIVATABLE:
		gtk_list_item_set_activatable(self, g_value_get_boolean(value));
		break;
	case PROP_FOCUSABLE:
		gtk_list_item_set_focusable(self, g_value_get_boolean(value));
		break;
	case PROP_CHILD:
		gtk_list_item_set_child(self, g_value_get_object(value));
		break;
	case PROP_ACCESSIBLE_LABEL:
		gtk_list_item_set_accessible_label(self, g_value_get_string(value));
		break;
	case PROP_ACCESSIBLE_DESCRIPTION:
		gtk_list_item_set_accessible_description(self, g_value_get_string(value));
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
		break;
	}
}

static void gtk_list_item_get_property(GObject *object, guint prop_id, GValue *value,
				       GParamSpec *pspec)
{
	(void)pspec;
	GtkListItem *self = GTK_LIST_ITEM(object);
	GtkListItemPrivate *priv = item_priv(self);
	switch (prop_id) {
	case PROP_ITEM:
		g_value_set_object(value, priv->item_is_object ? priv->item : NULL);
		break;
	case PROP_POSITION:
		g_value_set_uint(value, priv->position);
		break;
	case PROP_SELECTED:
		g_value_set_boolean(value, priv->selected);
		break;
	case PROP_SELECTABLE:
		g_value_set_boolean(value, priv->selectable);
		break;
	case PROP_ACTIVATABLE:
		g_value_set_boolean(value, priv->activatable);
		break;
	case PROP_FOCUSABLE:
		g_value_set_boolean(value, priv->focusable);
		break;
	case PROP_CHILD:
		g_value_set_object(value, priv->child);
		break;
	case PROP_ACCESSIBLE_LABEL:
		g_value_set_string(value, priv->accessible_label);
		break;
	case PROP_ACCESSIBLE_DESCRIPTION:
		g_value_set_string(value, priv->accessible_description);
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
		break;
	}
}

static void gtk_list_item_dispose(GObject *object)
{
	GtkListItem *self = GTK_LIST_ITEM(object);
	GtkListItemPrivate *priv = item_priv(self);
	if (priv->child) {
		GtkWidget *child = priv->child;
		priv->child = NULL;
		if (priv->parent_widget && gtk_widget_get_parent(child) == priv->parent_widget)
			gtk_widget_unparent(child);
		else if (priv->own_child)
			g_object_unref(child);
		priv->own_child = FALSE;
	}
	if (priv->item && priv->item_is_object) {
		g_object_unref(priv->item);
	}
	priv->item = NULL;
	priv->item_is_object = FALSE;
	G_OBJECT_CLASS(gtk_list_item_parent_class)->dispose(object);
}

static void gtk_list_item_finalize(GObject *object)
{
	GtkListItemPrivate *priv = item_priv(GTK_LIST_ITEM(object));
	g_free(priv->accessible_label);
	g_free(priv->accessible_description);
	priv->accessible_label = NULL;
	priv->accessible_description = NULL;
	G_OBJECT_CLASS(gtk_list_item_parent_class)->finalize(object);
}

static void gtk_list_item_class_init(GtkListItemClass *klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS(klass);
	object_class->set_property = gtk_list_item_set_property;
	object_class->get_property = gtk_list_item_get_property;
	object_class->dispose = gtk_list_item_dispose;
	object_class->finalize = gtk_list_item_finalize;

	item_props[PROP_ITEM] = g_param_spec_object("item", "Item", "The model item",
						    G_TYPE_OBJECT, G_PARAM_READABLE);
	item_props[PROP_POSITION] =
		g_param_spec_uint("position", "Position", "Position in the model", 0, G_MAXUINT,
				  GTK_INVALID_LIST_POSITION, G_PARAM_READABLE);
	item_props[PROP_SELECTED] =
		g_param_spec_boolean("selected", "Selected", "Whether selected", FALSE,
				     G_PARAM_READABLE);
	item_props[PROP_SELECTABLE] =
		g_param_spec_boolean("selectable", "Selectable", "Whether selectable", TRUE,
				     G_PARAM_READWRITE);
	item_props[PROP_ACTIVATABLE] =
		g_param_spec_boolean("activatable", "Activatable", "Whether activatable", TRUE,
				     G_PARAM_READWRITE);
	item_props[PROP_FOCUSABLE] =
		g_param_spec_boolean("focusable", "Focusable", "Whether focusable", TRUE,
				     G_PARAM_READWRITE);
	item_props[PROP_CHILD] = g_param_spec_object("child", "Child", "The child widget",
						     GTK_TYPE_WIDGET, G_PARAM_READWRITE);
	item_props[PROP_ACCESSIBLE_LABEL] =
		g_param_spec_string("accessible-label", "Accessible label",
				    "Accessible label of the item", NULL, G_PARAM_READWRITE);
	item_props[PROP_ACCESSIBLE_DESCRIPTION] =
		g_param_spec_string("accessible-description", "Accessible description",
				    "Accessible description of the item", NULL,
				    G_PARAM_READWRITE);
	g_object_class_install_properties(object_class, N_ITEM_PROPS, item_props);
}

static void gtk_list_item_init(GtkListItem *self)
{
	GtkListItemPrivate *priv = item_priv(self);
	priv->item = NULL;
	priv->item_is_object = FALSE;
	priv->position = GTK_INVALID_LIST_POSITION;
	priv->selected = FALSE;
	priv->selectable = TRUE;
	priv->activatable = TRUE;
	priv->focusable = TRUE;
	priv->child = NULL;
	priv->parent_widget = NULL;
	priv->own_child = FALSE;
	priv->accessible_label = NULL;
	priv->accessible_description = NULL;
}

/* ------------------------------------------------------------------ */
/* Internal helpers used by list widgets                               */
/* ------------------------------------------------------------------ */

void dtk_list_item_set_parent_widget(GtkListItem *self, GtkWidget *parent_widget)
{
	g_return_if_fail(GTK_IS_LIST_ITEM(self));
	GtkListItemPrivate *priv = item_priv(self);
	priv->parent_widget = parent_widget;
}

void dtk_list_item_set_item_internal(GtkListItem *self, gpointer item)
{
	g_return_if_fail(GTK_IS_LIST_ITEM(self));
	GtkListItemPrivate *priv = item_priv(self);
	gpointer new_item = NULL;
	gboolean is_object = FALSE;
	if (item && G_IS_OBJECT(item)) {
		new_item = g_object_ref(item);
		is_object = TRUE;
	} else {
		new_item = item;
	}
	if (priv->item == new_item && priv->item_is_object == is_object) {
		if (new_item && is_object)
			g_object_unref(new_item);
		return;
	}
	if (priv->item && priv->item_is_object)
		g_object_unref(priv->item);
	priv->item = new_item;
	priv->item_is_object = is_object;
	g_object_notify_by_pspec(G_OBJECT(self), item_props[PROP_ITEM]);
}

void dtk_list_item_set_position_internal(GtkListItem *self, guint position)
{
	g_return_if_fail(GTK_IS_LIST_ITEM(self));
	GtkListItemPrivate *priv = item_priv(self);
	if (priv->position == position)
		return;
	priv->position = position;
	g_object_notify_by_pspec(G_OBJECT(self), item_props[PROP_POSITION]);
}

void dtk_list_item_set_selected_internal(GtkListItem *self, gboolean selected)
{
	g_return_if_fail(GTK_IS_LIST_ITEM(self));
	GtkListItemPrivate *priv = item_priv(self);
	selected = selected != FALSE;
	if (priv->selected == selected)
		return;
	priv->selected = selected;
	g_object_notify_by_pspec(G_OBJECT(self), item_props[PROP_SELECTED]);
}

void dtk_list_item_reset_flags_internal(GtkListItem *self)
{
	g_return_if_fail(GTK_IS_LIST_ITEM(self));
	gtk_list_item_set_selectable(self, TRUE);
	gtk_list_item_set_activatable(self, TRUE);
	gtk_list_item_set_focusable(self, TRUE);
	dtk_list_item_set_selected_internal(self, FALSE);
}

/* ------------------------------------------------------------------ */
/* Public API                                                          */
/* ------------------------------------------------------------------ */

gpointer gtk_list_item_get_item(GtkListItem *self)
{
	g_return_val_if_fail(GTK_IS_LIST_ITEM(self), NULL);
	return item_priv(self)->item;
}

guint gtk_list_item_get_position(GtkListItem *self)
{
	g_return_val_if_fail(GTK_IS_LIST_ITEM(self), GTK_INVALID_LIST_POSITION);
	return item_priv(self)->position;
}

gboolean gtk_list_item_get_selected(GtkListItem *self)
{
	g_return_val_if_fail(GTK_IS_LIST_ITEM(self), FALSE);
	return item_priv(self)->selected;
}

gboolean gtk_list_item_get_selectable(GtkListItem *self)
{
	g_return_val_if_fail(GTK_IS_LIST_ITEM(self), FALSE);
	return item_priv(self)->selectable;
}

void gtk_list_item_set_selectable(GtkListItem *self, gboolean selectable)
{
	g_return_if_fail(GTK_IS_LIST_ITEM(self));
	GtkListItemPrivate *priv = item_priv(self);
	selectable = selectable != FALSE;
	if (priv->selectable == selectable)
		return;
	priv->selectable = selectable;
	g_object_notify_by_pspec(G_OBJECT(self), item_props[PROP_SELECTABLE]);
}

gboolean gtk_list_item_get_activatable(GtkListItem *self)
{
	g_return_val_if_fail(GTK_IS_LIST_ITEM(self), FALSE);
	return item_priv(self)->activatable;
}

void gtk_list_item_set_activatable(GtkListItem *self, gboolean activatable)
{
	g_return_if_fail(GTK_IS_LIST_ITEM(self));
	GtkListItemPrivate *priv = item_priv(self);
	activatable = activatable != FALSE;
	if (priv->activatable == activatable)
		return;
	priv->activatable = activatable;
	g_object_notify_by_pspec(G_OBJECT(self), item_props[PROP_ACTIVATABLE]);
}

gboolean gtk_list_item_get_focusable(GtkListItem *self)
{
	g_return_val_if_fail(GTK_IS_LIST_ITEM(self), FALSE);
	return item_priv(self)->focusable;
}

void gtk_list_item_set_focusable(GtkListItem *self, gboolean focusable)
{
	g_return_if_fail(GTK_IS_LIST_ITEM(self));
	GtkListItemPrivate *priv = item_priv(self);
	focusable = focusable != FALSE;
	if (priv->focusable == focusable)
		return;
	priv->focusable = focusable;
	g_object_notify_by_pspec(G_OBJECT(self), item_props[PROP_FOCUSABLE]);
}

void gtk_list_item_set_child(GtkListItem *self, GtkWidget *child)
{
	g_return_if_fail(GTK_IS_LIST_ITEM(self));
	GtkListItemPrivate *priv = item_priv(self);
	if (child && !GTK_IS_WIDGET(child)) {
		g_warning("gtk_list_item_set_child: child is not a widget");
		return;
	}
	if (priv->child == child)
		return;
	if (priv->child) {
		GtkWidget *old = priv->child;
		priv->child = NULL;
		if (priv->parent_widget && gtk_widget_get_parent(old) == priv->parent_widget)
			gtk_widget_unparent(old);
		else if (priv->own_child)
			g_object_unref(old);
		priv->own_child = FALSE;
	}
	if (child) {
		if (priv->parent_widget) {
			if (gtk_widget_get_parent(child)) {
				g_warning("gtk_list_item_set_child: child already has a parent");
				g_object_notify_by_pspec(G_OBJECT(self), item_props[PROP_CHILD]);
				return;
			}
			gtk_widget_set_parent(child, priv->parent_widget);
			priv->child = child;
			priv->own_child = FALSE;
		} else {
			priv->child = g_object_ref_sink(child);
			priv->own_child = TRUE;
		}
	}
	g_object_notify_by_pspec(G_OBJECT(self), item_props[PROP_CHILD]);
	gtk_widget_queue_resize(priv->parent_widget ? priv->parent_widget : priv->child);
}

GtkWidget *gtk_list_item_get_child(GtkListItem *self)
{
	g_return_val_if_fail(GTK_IS_LIST_ITEM(self), NULL);
	return item_priv(self)->child;
}

void gtk_list_item_set_accessible_description(GtkListItem *self, const char *description)
{
	g_return_if_fail(GTK_IS_LIST_ITEM(self));
	GtkListItemPrivate *priv = item_priv(self);
	if (g_strcmp0(priv->accessible_description, description) == 0)
		return;
	g_free(priv->accessible_description);
	priv->accessible_description = g_strdup(description);
	g_object_notify_by_pspec(G_OBJECT(self), item_props[PROP_ACCESSIBLE_DESCRIPTION]);
}

const char *gtk_list_item_get_accessible_description(GtkListItem *self)
{
	g_return_val_if_fail(GTK_IS_LIST_ITEM(self), NULL);
	return item_priv(self)->accessible_description;
}

void gtk_list_item_set_accessible_label(GtkListItem *self, const char *label)
{
	g_return_if_fail(GTK_IS_LIST_ITEM(self));
	GtkListItemPrivate *priv = item_priv(self);
	if (g_strcmp0(priv->accessible_label, label) == 0)
		return;
	g_free(priv->accessible_label);
	priv->accessible_label = g_strdup(label);
	g_object_notify_by_pspec(G_OBJECT(self), item_props[PROP_ACCESSIBLE_LABEL]);
}

const char *gtk_list_item_get_accessible_label(GtkListItem *self)
{
	g_return_val_if_fail(GTK_IS_LIST_ITEM(self), NULL);
	return item_priv(self)->accessible_label;
}
