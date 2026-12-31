/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK VTE compatibility layer — public header macros.
 */
#ifndef __VTE_MACROS_H__
#define __VTE_MACROS_H__

#if !defined(__VTE_VTE_H_INSIDE__) && !defined(VTE_COMPILATION)
#error "Only <vte/vte.h> can be included directly."
#endif

#include <gtk/gtk.h>

/**
 * SECTION:vtemacros
 * @title: Header macros
 * @short_description: Visibility and toolkit selection helpers
 *
 * Public header decorators and small compatibility typedefs used by the
 * DTK VTE API headers.
 */

/**
 * DTK_GPID_DEFINED:
 *
 * Guard macro set when this header defines the #GPid compatibility type.
 */
#ifndef DTK_GPID_DEFINED
#define DTK_GPID_DEFINED 1
/**
 * GPid:
 *
 * Process identifier type (gint on Unix), matching upstream GLib's GPid
 * which DTK GLib does not declare.
 */
typedef gint GPid;
#endif

#if GTK_CHECK_VERSION(4, 0, 0)
#define _VTE_GTK 4
#elif GTK_CHECK_VERSION(3, 0, 0)
#define _VTE_GTK 3
#else
#error "unsupported GTK version"
#endif

/**
 * _VTE_PUBLIC:
 *
 * Export attribute applied to public VTE compatibility declarations.
 */
#ifndef _VTE_PUBLIC
#define _VTE_PUBLIC __attribute__((__visibility__("default"))) extern
#endif

#if defined(__has_attribute)
#if __has_attribute(flag_enum)
#define DTK_HAVE_FLAG_ENUM_ATTR 1
#endif
#endif
#ifdef DTK_HAVE_FLAG_ENUM_ATTR
#define _VTE_GNUC_FLAG_ENUM __attribute__((__flag_enum__))
#else
#define _VTE_GNUC_FLAG_ENUM
#endif
#ifdef __GNUC__
#define _VTE_GNUC_PACKED __attribute__((__packed__))
#else
#define _VTE_GNUC_PACKED
#endif

#ifdef VTE_COMPILATION
#define _VTE_GNUC_NONNULL(...)
#else
#if defined(__GNUC__)
#define _VTE_GNUC_NONNULL(...) __attribute__((__nonnull__(__VA_ARGS__)))
#else
#define _VTE_GNUC_NONNULL(...)
#endif
#endif

#if defined(__cplusplus) && __cplusplus >= 201103L
#define _VTE_CXX_NOEXCEPT noexcept(true)
#else
#if defined(__GNUC__)
#define _VTE_CXX_NOEXCEPT __attribute__((__nothrow__))
#else
#define _VTE_CXX_NOEXCEPT
#endif
#endif

#endif /* __VTE_MACROS_H__ */
