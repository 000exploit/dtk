/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK Graphene GObject boxed-type compatibility header.
 *
 * valac/gtk4 vapis declare Graphene.Point/Rect/etc. with
 * cheader_filename "graphene-gobject.h" and register their boxed types with
 * graphene_*_get_type().  DTK does not link libgraphene; this header exposes
 * the geometry types from <gsk/gsktypes.h> and the boxed GType accessors
 * implemented by libgtk-4.
 */
#ifndef __DTK_GRAPHENE_GOBJECT_H__
#define __DTK_GRAPHENE_GOBJECT_H__

#include <gsk/gsktypes.h>

G_BEGIN_DECLS

#ifndef GRAPHENE_AVAILABLE_IN_1_0
#define GRAPHENE_AVAILABLE_IN_1_0
#endif
#ifndef GRAPHENE_AVAILABLE_IN_1_2
#define GRAPHENE_AVAILABLE_IN_1_2
#endif
#ifndef GRAPHENE_AVAILABLE_IN_1_4
#define GRAPHENE_AVAILABLE_IN_1_4
#endif
#ifndef GRAPHENE_AVAILABLE_IN_1_10
#define GRAPHENE_AVAILABLE_IN_1_10
#endif

/**
 * GRAPHENE_TYPE_POINT:
 *
 * Boxed #GType for #graphene_point_t.
 *
 * Since: 4.24
 */
#define GRAPHENE_TYPE_POINT (graphene_point_get_type())

/**
 * GRAPHENE_TYPE_SIZE:
 *
 * Boxed #GType for #graphene_size_t.
 *
 * Since: 4.24
 */
#define GRAPHENE_TYPE_SIZE (graphene_size_get_type())

/**
 * GRAPHENE_TYPE_RECT:
 *
 * Boxed #GType for #graphene_rect_t.
 *
 * Since: 4.24
 */
#define GRAPHENE_TYPE_RECT (graphene_rect_get_type())

/**
 * GRAPHENE_TYPE_VEC2:
 *
 * Boxed #GType for #graphene_vec2_t.
 *
 * Since: 4.24
 */
#define GRAPHENE_TYPE_VEC2 (graphene_vec2_get_type())

/**
 * GRAPHENE_TYPE_VEC4:
 *
 * Boxed #GType for #graphene_vec4_t.
 *
 * Since: 4.24
 */
#define GRAPHENE_TYPE_VEC4 (graphene_vec4_get_type())

/**
 * GRAPHENE_TYPE_MATRIX:
 *
 * Boxed #GType for #graphene_matrix_t.
 *
 * Since: 4.24
 */
#define GRAPHENE_TYPE_MATRIX (graphene_matrix_get_type())

DTK_PUBLIC GType graphene_point_get_type(void);
DTK_PUBLIC GType graphene_size_get_type(void);
DTK_PUBLIC GType graphene_rect_get_type(void);
DTK_PUBLIC GType graphene_vec2_get_type(void);
DTK_PUBLIC GType graphene_vec4_get_type(void);
DTK_PUBLIC GType graphene_matrix_get_type(void);

G_END_DECLS

#endif /* __DTK_GRAPHENE_GOBJECT_H__ */
