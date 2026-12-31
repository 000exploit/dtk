/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK VTE compatibility layer — library version macros and queries.
 *
 * Independent implementation of the VTE 0.84 API subset on top of DTK and
 * libvterm. Version numbers follow the upstream ABI/API target (0.84.3).
 */
#ifndef __VTE_VERSION_H__
#define __VTE_VERSION_H__

#if !defined(__VTE_VTE_H_INSIDE__) && !defined(VTE_COMPILATION)
#error "Only <vte/vte.h> can be included directly."
#endif

#include <glib.h>
#include "vtemacros.h"

G_BEGIN_DECLS

/**
 * SECTION:vteversion
 * @title: Version checks
 * @short_description: Compile-time and run-time VTE compatibility version
 *
 * The version macros report the upstream libvte API level implemented by
 * this compatibility layer (0.84.3).
 */

/**
 * VTE_MAJOR_VERSION:
 *
 * Major version number of the VTE compatibility API (0).
 */
#define VTE_MAJOR_VERSION 0

/**
 * VTE_MINOR_VERSION:
 *
 * Minor version number of the VTE compatibility API (84).
 */
#define VTE_MINOR_VERSION 84

/**
 * VTE_MICRO_VERSION:
 *
 * Micro version number of the VTE compatibility API (3).
 */
#define VTE_MICRO_VERSION 3

/**
 * VTE_CHECK_VERSION:
 * @major: required major version
 * @minor: required minor version
 * @micro: required micro version
 *
 * Compile-time check for the VTE compatibility version.
 *
 * Returns: 1 if the header version is at least the requested version, else 0.
 */
#define VTE_CHECK_VERSION(major, minor, micro)                              \
	(VTE_MAJOR_VERSION > (major) ||                                      \
	 (VTE_MAJOR_VERSION == (major) && VTE_MINOR_VERSION > (minor)) ||   \
	 (VTE_MAJOR_VERSION == (major) && VTE_MINOR_VERSION == (minor) &&   \
	  VTE_MICRO_VERSION >= (micro)))

/**
 * vte_get_major_version:
 *
 * Returns the major version of the runtime library.
 *
 * Returns: the major version number
 */
_VTE_PUBLIC guint vte_get_major_version(void) G_GNUC_CONST;

/**
 * vte_get_minor_version:
 *
 * Returns the minor version of the runtime library.
 *
 * Returns: the minor version number
 */
_VTE_PUBLIC guint vte_get_minor_version(void) G_GNUC_CONST;

/**
 * vte_get_micro_version:
 *
 * Returns the micro version of the runtime library.
 *
 * Returns: the micro version number
 */
_VTE_PUBLIC guint vte_get_micro_version(void) G_GNUC_CONST;

G_END_DECLS

#endif /* __VTE_VERSION_H__ */
