/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK GtkSectionModel interface. */
#include "gtk-private.h"

#include <gtk/gtksectionmodel.h>

G_DEFINE_INTERFACE(GtkSectionModel, gtk_section_model, G_TYPE_LIST_MODEL)

static void gtk_section_model_default_get_section(GtkSectionModel *self, guint position,
						  guint *out_start, guint *out_end)
{
	guint n_items = g_list_model_get_n_items(G_LIST_MODEL(self));
	if (position >= n_items) {
		*out_start = n_items;
		*out_end = G_MAXUINT;
		return;
	}
	*out_start = 0;
	*out_end = n_items;
}

static void gtk_section_model_default_init(GtkSectionModelInterface *iface)
{
	iface->get_section = gtk_section_model_default_get_section;
	g_signal_new("sections-changed", GTK_TYPE_SECTION_MODEL, G_SIGNAL_RUN_LAST, 0,
		     NULL, NULL, NULL, G_TYPE_NONE, 2, G_TYPE_UINT, G_TYPE_UINT);
}

void gtk_section_model_get_section(GtkSectionModel *self, guint position,
				   guint *out_start, guint *out_end)
{
	g_return_if_fail(GTK_IS_SECTION_MODEL(self));
	GtkSectionModelInterface *iface = GTK_SECTION_MODEL_GET_IFACE(self);
	if (!iface || !iface->get_section) {
		gtk_section_model_default_get_section(self, position, out_start, out_end);
		return;
	}
	iface->get_section(self, position, out_start, out_end);
}

void gtk_section_model_sections_changed(GtkSectionModel *self, guint position, guint n_items)
{
	g_return_if_fail(GTK_IS_SECTION_MODEL(self));
	g_signal_emit_by_name(self, "sections-changed", position, n_items);
}
