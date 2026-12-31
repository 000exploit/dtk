/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK GtkRequestedSize / gtk_distribute_natural_allocation. */
#ifndef __GTK_SIZE_REQUEST_H__
#define __GTK_SIZE_REQUEST_H__

#include <glib.h>

G_BEGIN_DECLS

#ifndef DTK_PUBLIC
#define DTK_PUBLIC __attribute__((__visibility__("default")))
#endif

typedef struct _GtkRequestedSize GtkRequestedSize;
struct _GtkRequestedSize {
	gpointer data;
	int minimum_size;
	int natural_size;
};

DTK_PUBLIC int gtk_distribute_natural_allocation(int extra_space, guint n_requested_sizes,
						 GtkRequestedSize *sizes);

G_END_DECLS

#endif /* __GTK_SIZE_REQUEST_H__ */
