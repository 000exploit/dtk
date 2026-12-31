/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK GtkSelectionModel interface and default vfunc fallbacks.
 */
#include "gtk-private.h"

#include <gtk/gtkselectionmodel.h>

static guint selection_changed_signal;

static void gtk_selection_model_default_init(GtkSelectionModelInterface *iface)
{
	(void)iface;
	selection_changed_signal =
		g_signal_new("selection-changed", GTK_TYPE_SELECTION_MODEL, G_SIGNAL_RUN_LAST,
			     0, NULL, NULL, NULL, G_TYPE_NONE, 2, G_TYPE_UINT, G_TYPE_UINT);
}

G_DEFINE_INTERFACE(GtkSelectionModel, gtk_selection_model, G_TYPE_LIST_MODEL)

void gtk_selection_model_selection_changed(GtkSelectionModel *model, guint position, guint n_items)
{
	g_return_if_fail(GTK_IS_SELECTION_MODEL(model));
	if (selection_changed_signal == 0)
		gtk_selection_model_get_type();
	if (selection_changed_signal == 0)
		return;
	g_signal_emit(model, selection_changed_signal, 0, position, n_items);
}

static guint selection_model_n_items(GtkSelectionModel *model)
{
	return g_list_model_get_n_items(G_LIST_MODEL(model));
}

gboolean gtk_selection_model_is_selected(GtkSelectionModel *model, guint position)
{
	g_return_val_if_fail(GTK_IS_SELECTION_MODEL(model), FALSE);
	GtkSelectionModelInterface *iface = GTK_SELECTION_MODEL_GET_IFACE(model);
	if (iface && iface->is_selected)
		return iface->is_selected(model, position);
	GtkBitset *bits = gtk_selection_model_get_selection_in_range(model, position, 1);
	gboolean selected = bits && gtk_bitset_contains(bits, position);
	if (bits)
		gtk_bitset_unref(bits);
	return selected;
}

GtkBitset *gtk_selection_model_get_selection(GtkSelectionModel *model)
{
	g_return_val_if_fail(GTK_IS_SELECTION_MODEL(model), NULL);
	return gtk_selection_model_get_selection_in_range(model, 0,
							  selection_model_n_items(model));
}

GtkBitset *gtk_selection_model_get_selection_in_range(GtkSelectionModel *model, guint position,
						      guint n_items)
{
	g_return_val_if_fail(GTK_IS_SELECTION_MODEL(model), NULL);
	GtkSelectionModelInterface *iface = GTK_SELECTION_MODEL_GET_IFACE(model);
	if (iface && iface->get_selection_in_range)
		return iface->get_selection_in_range(model, position, n_items);
	GtkBitset *bits = gtk_bitset_new_empty();
	if (!iface || !iface->is_selected)
		return bits;
	guint total = selection_model_n_items(model);
	for (guint i = 0; i < n_items && position + i < total; i++) {
		if (iface->is_selected(model, position + i))
			gtk_bitset_add(bits, position + i);
	}
	return bits;
}

gboolean gtk_selection_model_select_item(GtkSelectionModel *model, guint position,
					 gboolean unselect_rest)
{
	g_return_val_if_fail(GTK_IS_SELECTION_MODEL(model), FALSE);
	GtkSelectionModelInterface *iface = GTK_SELECTION_MODEL_GET_IFACE(model);
	if (iface && iface->select_item)
		return iface->select_item(model, position, unselect_rest);
	guint n = selection_model_n_items(model);
	if (position >= n)
		return FALSE;
	GtkBitset *selected = gtk_bitset_new_range(position, 1);
	GtkBitset *mask = unselect_rest ? gtk_bitset_new_range(0, n) : gtk_bitset_copy(selected);
	gboolean result = gtk_selection_model_set_selection(model, selected, mask);
	gtk_bitset_unref(selected);
	gtk_bitset_unref(mask);
	return result;
}

gboolean gtk_selection_model_unselect_item(GtkSelectionModel *model, guint position)
{
	g_return_val_if_fail(GTK_IS_SELECTION_MODEL(model), FALSE);
	GtkSelectionModelInterface *iface = GTK_SELECTION_MODEL_GET_IFACE(model);
	if (iface && iface->unselect_item)
		return iface->unselect_item(model, position);
	GtkBitset *selected = gtk_bitset_new_empty();
	GtkBitset *mask = gtk_bitset_new_range(position, 1);
	gboolean result = gtk_selection_model_set_selection(model, selected, mask);
	gtk_bitset_unref(selected);
	gtk_bitset_unref(mask);
	return result;
}

gboolean gtk_selection_model_select_range(GtkSelectionModel *model, guint position, guint n_items,
					  gboolean unselect_rest)
{
	g_return_val_if_fail(GTK_IS_SELECTION_MODEL(model), FALSE);
	GtkSelectionModelInterface *iface = GTK_SELECTION_MODEL_GET_IFACE(model);
	if (iface && iface->select_range)
		return iface->select_range(model, position, n_items, unselect_rest);
	GtkBitset *selected = gtk_bitset_new_range(position, n_items);
	GtkBitset *mask = unselect_rest ?
		gtk_bitset_new_range(0, selection_model_n_items(model)) :
		gtk_bitset_copy(selected);
	gboolean result = gtk_selection_model_set_selection(model, selected, mask);
	gtk_bitset_unref(selected);
	gtk_bitset_unref(mask);
	return result;
}

gboolean gtk_selection_model_unselect_range(GtkSelectionModel *model, guint position,
					    guint n_items)
{
	g_return_val_if_fail(GTK_IS_SELECTION_MODEL(model), FALSE);
	GtkSelectionModelInterface *iface = GTK_SELECTION_MODEL_GET_IFACE(model);
	if (iface && iface->unselect_range)
		return iface->unselect_range(model, position, n_items);
	GtkBitset *selected = gtk_bitset_new_empty();
	GtkBitset *mask = gtk_bitset_new_range(position, n_items);
	gboolean result = gtk_selection_model_set_selection(model, selected, mask);
	gtk_bitset_unref(selected);
	gtk_bitset_unref(mask);
	return result;
}

gboolean gtk_selection_model_select_all(GtkSelectionModel *model)
{
	g_return_val_if_fail(GTK_IS_SELECTION_MODEL(model), FALSE);
	GtkSelectionModelInterface *iface = GTK_SELECTION_MODEL_GET_IFACE(model);
	if (iface && iface->select_all)
		return iface->select_all(model);
	GtkBitset *all = gtk_bitset_new_range(0, selection_model_n_items(model));
	gboolean result = gtk_selection_model_set_selection(model, all, all);
	gtk_bitset_unref(all);
	return result;
}

gboolean gtk_selection_model_unselect_all(GtkSelectionModel *model)
{
	g_return_val_if_fail(GTK_IS_SELECTION_MODEL(model), FALSE);
	GtkSelectionModelInterface *iface = GTK_SELECTION_MODEL_GET_IFACE(model);
	if (iface && iface->unselect_all)
		return iface->unselect_all(model);
	GtkBitset *empty = gtk_bitset_new_empty();
	GtkBitset *all = gtk_bitset_new_range(0, selection_model_n_items(model));
	gboolean result = gtk_selection_model_set_selection(model, empty, all);
	gtk_bitset_unref(empty);
	gtk_bitset_unref(all);
	return result;
}

gboolean gtk_selection_model_set_selection(GtkSelectionModel *model, GtkBitset *selected,
					   GtkBitset *mask)
{
	g_return_val_if_fail(GTK_IS_SELECTION_MODEL(model), FALSE);
	GtkSelectionModelInterface *iface = GTK_SELECTION_MODEL_GET_IFACE(model);
	if (iface && iface->set_selection)
		return iface->set_selection(model, selected, mask);
	return FALSE;
}
