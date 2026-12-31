/* SPDX-License-Identifier: LGPL-2.1-or-later */
#ifndef __GTK_BIN_LAYOUT_H__
#define __GTK_BIN_LAYOUT_H__
#include <gtk/gtklayoutmanager.h>
G_BEGIN_DECLS
#ifndef DTK_PUBLIC
#define DTK_PUBLIC __attribute__((__visibility__("default")))
#endif
#define GTK_TYPE_BIN_LAYOUT (gtk_bin_layout_get_type())
DTK_PUBLIC GType gtk_bin_layout_get_type(void);
G_DECLARE_FINAL_TYPE(GtkBinLayout, gtk_bin_layout, GTK, BIN_LAYOUT, GtkLayoutManager)
DTK_PUBLIC GtkLayoutManager *gtk_bin_layout_new(void);
G_END_DECLS
#endif
