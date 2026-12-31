/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * Boxed GObject types for the minimal Graphene-compatible geometry structs.
 * Vala-generated code uses g_boxed_copy()/g_boxed_free() with these types.
 */
#include "graphene-gobject.h"

static void graphene_boxed_free(gpointer data)
{
	g_free(data);
}

#define DEFINE_GRAPHENE_BOXED(fn, type_name, Type)                            \
	static gpointer copy_##Type(gpointer src)                             \
	{                                                                     \
		Type *dst;                                                    \
		if (!src)                                                     \
			return NULL;                                          \
		dst = g_new(Type, 1);                                         \
		*dst = *(const Type *)src;                                    \
		return dst;                                                   \
	}                                                                     \
	DTK_PUBLIC GType fn(void)                                             \
	{                                                                     \
		static gsize id = 0;                                          \
		if (g_once_init_enter(&id)) {                                 \
			GType t = g_boxed_type_register_static(               \
				type_name, copy_##Type, graphene_boxed_free); \
			g_once_init_leave(&id, (gsize)t);                     \
		}                                                             \
		return (GType)id;                                             \
	}

DEFINE_GRAPHENE_BOXED(graphene_point_get_type, "graphene_point_t", graphene_point_t)
DEFINE_GRAPHENE_BOXED(graphene_size_get_type, "graphene_size_t", graphene_size_t)
DEFINE_GRAPHENE_BOXED(graphene_rect_get_type, "graphene_rect_t", graphene_rect_t)
DEFINE_GRAPHENE_BOXED(graphene_vec2_get_type, "graphene_vec2_t", graphene_vec2_t)
DEFINE_GRAPHENE_BOXED(graphene_vec4_get_type, "graphene_vec4_t", graphene_vec4_t)
DEFINE_GRAPHENE_BOXED(graphene_matrix_get_type, "graphene_matrix_t", graphene_matrix_t)
