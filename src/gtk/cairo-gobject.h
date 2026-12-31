/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK Cairo-GObject compatibility header (minimal context type). */
#ifndef __DTK_CAIRO_GOBJECT_H__
#define __DTK_CAIRO_GOBJECT_H__

#include <cairo.h>
#include <glib-object.h>

G_BEGIN_DECLS

/**
 * CAIRO_GOBJECT_TYPE_CONTEXT:
 *
 * Boxed GType for #cairo_t in DTK's Cairo subset.
 */
#define CAIRO_GOBJECT_TYPE_CONTEXT (cairo_gobject_context_get_type())
DTK_CAIRO_PUBLIC GType cairo_gobject_context_get_type(void);

/**
 * CAIRO_GOBJECT_TYPE_SURFACE:
 *
 * Boxed GType for #cairo_surface_t in DTK's Cairo subset.
 */
#define CAIRO_GOBJECT_TYPE_SURFACE (cairo_gobject_surface_get_type())
DTK_CAIRO_PUBLIC GType cairo_gobject_surface_get_type(void);

G_END_DECLS

#endif /* __DTK_CAIRO_GOBJECT_H__ */
