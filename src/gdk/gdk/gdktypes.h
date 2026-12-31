/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK GDK types — source-compatible subset of GDK 4 types.
 *
 * DTK is not ABI-compatible with upstream GDK; it provides the same names,
 * types and semantics for the supported subset.
 */
#ifndef __GDK_TYPES_H__
#define __GDK_TYPES_H__

#include <glib-object.h>
#include <stdbool.h>
#include <math.h>


/**
 * SECTION:gdktypes
 * @title: GDK Types
 * @short_description: Fundamental GDK types and forward declarations
 *
 * Fundamental GDK types and forward declarations
 */

G_BEGIN_DECLS

#ifndef DTK_PUBLIC
/**
 * DTK_PUBLIC:
 *
 * Visibility attribute applied to public DTK GTK API declarations.
 *
 * Since: 4.24
 */
#define DTK_PUBLIC __attribute__((__visibility__("default")))
#endif

#ifndef GDK_AVAILABLE_IN_ALL
/**
 * GDK_AVAILABLE_IN_ALL:
 *
 * Availability compatibility macro; expands to nothing in DTK.
 *
 * Since: 4.0
 */
#define GDK_AVAILABLE_IN_ALL
#endif
#ifndef GDK_AVAILABLE_IN_4_6
/**
 * GDK_AVAILABLE_IN_4_6:
 *
 * Availability compatibility macro; expands to nothing in DTK.
 *
 * Since: 4.6
 */
#define GDK_AVAILABLE_IN_4_6
#endif
#ifndef GDK_AVAILABLE_IN_4_12
/**
 * GDK_AVAILABLE_IN_4_12:
 *
 * Availability compatibility macro; expands to nothing in DTK.
 *
 * Since: 4.0
 */
#define GDK_AVAILABLE_IN_4_12
#endif
#ifndef GDK_AVAILABLE_IN_4_14
/**
 * GDK_AVAILABLE_IN_4_14:
 *
 * Availability compatibility macro; expands to nothing in DTK.
 *
 * Since: 4.0
 */
#define GDK_AVAILABLE_IN_4_14
#endif
#ifndef GDK_AVAILABLE_IN_4_22
/**
 * GDK_AVAILABLE_IN_4_22:
 *
 * Availability compatibility macro; expands to nothing in DTK.
 *
 * Since: 4.22
 */
#define GDK_AVAILABLE_IN_4_22
#endif
#ifndef GDK_AVAILABLE_IN_4_24
/**
 * GDK_AVAILABLE_IN_4_24:
 *
 * Availability compatibility macro; expands to nothing in DTK.
 *
 * Since: 4.24
 */
#define GDK_AVAILABLE_IN_4_24
#endif
/**
 * GDK_DECLARE_INTERNAL_TYPE:
 * @ModuleObjName: the name of the new type in CamelCase
 * @module_obj_name: the name of the new type in lowercase, with words separated by `_`
 * @MODULE: the name of the module, in all caps
 * @OBJ_NAME: the bare name of the type, in all caps
 * @ParentName: the name of the parent type, in CamelCase
 *
 * Declares a type that is derivable only by internal consumers. Compatible
 * with the upstream GDK macro of the same name.
 *
 * Since: 4.24
 */
#ifndef GDK_DECLARE_INTERNAL_TYPE
#define GDK_DECLARE_INTERNAL_TYPE(ModuleObjName, module_obj_name, MODULE, OBJ_NAME, ParentName) \
  GType module_obj_name##_get_type (void);                                                               \
  G_GNUC_BEGIN_IGNORE_DEPRECATIONS                                                                       \
  typedef struct _##ModuleObjName ModuleObjName;                                                         \
  typedef struct _##ModuleObjName##Class ModuleObjName##Class;                                           \
                                                                                                         \
  _GLIB_DEFINE_AUTOPTR_CHAINUP (ModuleObjName, ParentName)                                               \
  G_DEFINE_AUTOPTR_CLEANUP_FUNC (ModuleObjName##Class, g_type_class_unref)                               \
                                                                                                         \
  G_GNUC_UNUSED static inline ModuleObjName * MODULE##_##OBJ_NAME (gpointer ptr) {                       \
    return G_TYPE_CHECK_INSTANCE_CAST (ptr, module_obj_name##_get_type (), ModuleObjName); }             \
  G_GNUC_UNUSED static inline ModuleObjName##Class * MODULE##_##OBJ_NAME##_CLASS (gpointer ptr) {        \
    return G_TYPE_CHECK_CLASS_CAST (ptr, module_obj_name##_get_type (), ModuleObjName##Class); }         \
  G_GNUC_UNUSED static inline gboolean MODULE##_IS_##OBJ_NAME (gpointer ptr) {                           \
    return G_TYPE_CHECK_INSTANCE_TYPE (ptr, module_obj_name##_get_type ()); }                            \
  G_GNUC_UNUSED static inline gboolean MODULE##_IS_##OBJ_NAME##_CLASS (gpointer ptr) {                   \
    return G_TYPE_CHECK_CLASS_TYPE (ptr, module_obj_name##_get_type ()); }                               \
  G_GNUC_UNUSED static inline ModuleObjName##Class * MODULE##_##OBJ_NAME##_GET_CLASS (gpointer ptr) {    \
    return G_TYPE_INSTANCE_GET_CLASS (ptr, module_obj_name##_get_type (), ModuleObjName##Class); }       \
  G_GNUC_END_IGNORE_DEPRECATIONS
#endif

#ifndef GDK_DEPRECATED_IN_4_10
/**
 * GDK_DEPRECATED_IN_4_10:
 *
 * Deprecation compatibility macro; expands to nothing in DTK.
 *
 * Since: 4.0
 */
#define GDK_DEPRECATED_IN_4_10
#endif

typedef struct _GdkDisplay GdkDisplay;
typedef struct _GdkSurface GdkSurface;
typedef struct _GdkToplevel GdkToplevel;
typedef struct _GdkPopup GdkPopup;
typedef struct _GdkFrameClock GdkFrameClock;
/**
 * GdkFrameTimings:
 *
 * Opaque frame timing information (always %NULL in DTK).
 *
 * Since: 4.0
 */
typedef struct _GdkFrameTimings GdkFrameTimings;
typedef struct _GdkSeat GdkSeat;
typedef struct _GdkDevice GdkDevice;
typedef struct _GdkEvent GdkEvent;
/**
 * GdkEventSequence:
 *
 * Opaque touch event sequence identifier.
 *
 * Since: 4.0
 */
typedef struct _GdkEventSequence GdkEventSequence;
typedef struct _GdkMonitor GdkMonitor;
/**
 * GdkTexture:
 *
 * A texture object implementing #GdkPaintable.
 *
 * Since: 4.0
 */
typedef struct _GdkTexture GdkTexture;
typedef struct _GdkSnapshot GdkSnapshot;
/**
 * GdkPaintable:
 *
 * Interface for drawable content with intrinsic size.
 *
 * Since: 4.0
 */
typedef struct _GdkPaintable GdkPaintable;
/**
 * GdkDrawContext:
 *
 * Opaque drawing context type (not implemented in DTK).
 *
 * Since: 4.0
 */
typedef struct _GdkDrawContext GdkDrawContext;
typedef struct _GdkToplevelLayout GdkToplevelLayout;
typedef struct _GdkPopupLayout GdkPopupLayout;
/**
 * GdkContentFormats:
 *
 * Content format set used for clipboard and drag-and-drop negotiation.
 *
 * Since: 4.0
 */
typedef struct _GdkContentFormats GdkContentFormats;
typedef struct _GdkCursor GdkCursor;
typedef struct _GdkClipboard GdkClipboard;
/**
 * GdkContentProvider:
 *
 * Opaque content provider type (forward declaration; GDK content-provider
 * and drag-and-drop API is not implemented yet).
 *
 * Since: 4.0
 */
typedef struct _GdkContentProvider GdkContentProvider;
/**
 * GdkDrop:
 *
 * Opaque drop context type (forward declaration; drag-and-drop API is not
 * implemented yet).
 *
 * Since: 4.0
 */
typedef struct _GdkDrop GdkDrop;
/**
 * GdkDrag:
 *
 * Opaque drag context type (forward declaration; drag-and-drop API is not
 * implemented yet).
 *
 * Since: 4.0
 */
typedef struct _GdkDrag GdkDrag;

/* Cairo region forward declaration kept only for signature compatibility. */
/**
 * cairo_region_t:
 *
 * Forward declaration of Cairo's cairo_region_t kept for signature
 * compatibility. DTK does not link Cairo; functions accepting this type
 * ignore or translate it internally.
 *
 * Since: 4.24
 */
typedef struct _cairo_region cairo_region_t;

typedef struct _GdkRectangle GdkRectangle;
typedef struct _GdkRGBA GdkRGBA;

/**
 * GDK_TYPE_RECTANGLE:
 *
 * Gets the #GType of #GdkRectangle.
 *
 * Since: 4.0
 */
#define GDK_TYPE_RECTANGLE (gdk_rectangle_get_type())

G_END_DECLS

#include <gdk/gdkenums.h>
#include <gdk/gdkrectangle.h>
#include <gdk/gdkrgba.h>

#endif /* __GDK_TYPES_H__ */
