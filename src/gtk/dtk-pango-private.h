/* SPDX-License-Identifier: LGPL-2.1-or-later */
#ifndef DTK_PANGO_PRIVATE_H
#define DTK_PANGO_PRIVATE_H

#include "gtk-private.h"

G_BEGIN_DECLS

typedef struct {
	gboolean has_family;
	char family[96];
	gboolean has_size;
	int size_px;
	gboolean has_weight;
	int weight;
	gboolean has_italic;
	gboolean italic;
} DtkPangoFontOverride;

GType dtk_pango_attr_list_type(void);
GType dtk_pango_font_description_type(void);
GType dtk_pango_font_family_type(void);

void dtk_pango_font_override_init(DtkPangoFontOverride *out);
gboolean dtk_pango_attr_list_extract(gconstpointer attr_list,
				     DtkPangoFontOverride *out);
gboolean dtk_pango_font_description_extract(gconstpointer desc,
					    DtkPangoFontOverride *out);
void dtk_pango_apply_to_text_style(const DtkPangoFontOverride *ov,
				   DtkTextStyle *style);

/* Apply/clear a PangoAttrList font override on any DTK widget. */
void dtk_widget_apply_font_attributes(GtkWidget *widget, gconstpointer attr_list);
void dtk_widget_clear_font_attributes(GtkWidget *widget);
/* Apply GtkBuilder <attributes><attribute name= value=> entries. */
void dtk_widget_apply_builder_attributes(GtkWidget *widget, const char *const *names,
					 const char *const *values, guint n);

G_END_DECLS

#endif
