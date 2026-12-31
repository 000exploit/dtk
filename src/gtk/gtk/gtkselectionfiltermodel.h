/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK GtkSelectionFilterModel (GTK 4). */
#ifndef __GTK_SELECTION_FILTER_MODEL_H__
#define __GTK_SELECTION_FILTER_MODEL_H__

#include <gio/gio.h>
#include <gtk/gtkselectionmodel.h>

G_BEGIN_DECLS
#ifndef DTK_PUBLIC
#define DTK_PUBLIC __attribute__((__visibility__("default")))
#endif

#define GTK_TYPE_SELECTION_FILTER_MODEL (gtk_selection_filter_model_get_type())
DTK_PUBLIC GType gtk_selection_filter_model_get_type(void);
G_DECLARE_FINAL_TYPE(GtkSelectionFilterModel, gtk_selection_filter_model, GTK,
		     SELECTION_FILTER_MODEL, GObject)
DTK_PUBLIC GtkSelectionFilterModel *gtk_selection_filter_model_new(GtkSelectionModel *model);
DTK_PUBLIC void gtk_selection_filter_model_set_model(GtkSelectionFilterModel *self,
						     GtkSelectionModel *model);
DTK_PUBLIC GtkSelectionModel *gtk_selection_filter_model_get_model(
	GtkSelectionFilterModel *self);
G_END_DECLS

#endif /* __GTK_SELECTION_FILTER_MODEL_H__ */
