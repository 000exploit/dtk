/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* Internal bridge between GtkSnapshot/GtkDrawingArea and the Cairo subset. */
#ifndef DTK_CAIRO_PRIVATE_H
#define DTK_CAIRO_PRIVATE_H

#include "gtk-private.h"
#include <cairo.h>

G_BEGIN_DECLS

cairo_t *dtk_cairo_new_for_snapshot(GtkSnapshot *snapshot);

G_END_DECLS

#endif
