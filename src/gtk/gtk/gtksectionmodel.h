/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK GtkSectionModel — groups list model items into sections. */
#ifndef __GTK_SECTION_MODEL_H__
#define __GTK_SECTION_MODEL_H__

#include <gio/gio.h>
#include <gtk/gtktypes.h>

G_BEGIN_DECLS

#define GTK_TYPE_SECTION_MODEL (gtk_section_model_get_type())

G_DECLARE_INTERFACE(GtkSectionModel, gtk_section_model, GTK, SECTION_MODEL, GListModel)

struct _GtkSectionModelInterface {
	GTypeInterface g_iface;
	void (*get_section)(GtkSectionModel *self, guint position, guint *out_start,
			    guint *out_end);
};

DTK_PUBLIC GType gtk_section_model_get_type(void);
DTK_PUBLIC void gtk_section_model_get_section(GtkSectionModel *self, guint position,
					      guint *out_start, guint *out_end);
DTK_PUBLIC void gtk_section_model_sections_changed(GtkSectionModel *self, guint position,
						   guint n_items);

G_END_DECLS

#endif /* __GTK_SECTION_MODEL_H__ */
