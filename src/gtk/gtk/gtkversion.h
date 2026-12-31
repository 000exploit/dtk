/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK GTK version macros. DTK advertises a GTK 4.24-compatible subset. */
#ifndef __GTK_VERSION_H__
#define __GTK_VERSION_H__

#include <gtk/gtktypes.h>

/**
 * GTK_MAJOR_VERSION:
 *
 * The compiled GTK major version (4).
 *
 * Since: 4.0
 */
#define GTK_MAJOR_VERSION 4
/**
 * GTK_MINOR_VERSION:
 *
 * The compiled GTK minor version (24).
 *
 * Since: 4.0
 */
#define GTK_MINOR_VERSION 24
/**
 * GTK_MICRO_VERSION:
 *
 * The compiled GTK micro version (0).
 *
 * Since: 4.0
 */
#define GTK_MICRO_VERSION 0

/**
 * GTK_VERSION_4_0:
 *
 * Compile-time availability macro for GTK 4.0 APIs (always 1).
 *
 * Since: 4.0
 */
#define GTK_VERSION_4_0 1
/**
 * GTK_VERSION_4_10:
 *
 * Compile-time availability macro for GTK 4.10 APIs (always 1).
 *
 * Since: 4.0
 */
#define GTK_VERSION_4_10 1
/**
 * GTK_VERSION_4_12:
 *
 * Compile-time availability macro for GTK 4.12 APIs (always 1).
 *
 * Since: 4.0
 */
#define GTK_VERSION_4_12 1
/**
 * GTK_VERSION_4_14:
 *
 * Compile-time availability macro for GTK 4.14 APIs (always 1).
 *
 * Since: 4.0
 */
#define GTK_VERSION_4_14 1
/**
 * GTK_VERSION_4_16:
 *
 * Compile-time availability macro for GTK 4.16 APIs (always 1).
 *
 * Since: 4.0
 */
#define GTK_VERSION_4_16 1
/**
 * GTK_VERSION_4_18:
 *
 * Compile-time availability macro for GTK 4.18 APIs (always 1).
 *
 * Since: 4.0
 */
#define GTK_VERSION_4_18 1
/**
 * GTK_VERSION_4_20:
 *
 * Compile-time availability macro for GTK 4.20 APIs (always 1).
 *
 * Since: 4.0
 */
#define GTK_VERSION_4_20 1
/**
 * GTK_VERSION_4_22:
 *
 * Compile-time availability macro for GTK 4.22 APIs (always 1).
 *
 * Since: 4.0
 */
#define GTK_VERSION_4_22 1
/**
 * GTK_VERSION_4_24:
 *
 * Compile-time availability macro for GTK 4.24 APIs (always 1).
 *
 * Since: 4.0
 */
#define GTK_VERSION_4_24 1

/**
 * gtk_get_major_version:
 *
 * Returns the GTK major version (4).
 *
 * Returns: the major version
 *
 * Since: 4.0
 */
DTK_PUBLIC guint gtk_get_major_version(void);
/**
 * gtk_get_minor_version:
 *
 * Returns the GTK minor version (24).
 *
 * Returns: the minor version
 *
 * Since: 4.0
 */
DTK_PUBLIC guint gtk_get_minor_version(void);
/**
 * gtk_get_micro_version:
 *
 * Returns the GTK micro version (0).
 *
 * Returns: the micro version
 *
 * Since: 4.0
 */
DTK_PUBLIC guint gtk_get_micro_version(void);
/**
 * gtk_get_binary_age:
 *
 * Returns the binary interface age of the library.
 *
 * DTK reports 0.
 *
 * Returns: the binary age
 *
 * Since: 4.0
 */
DTK_PUBLIC guint gtk_get_binary_age(void);
/**
 * gtk_get_interface_age:
 *
 * Returns the interface age of the library.
 *
 * DTK reports 0.
 *
 * Returns: the interface age
 *
 * Since: 4.0
 */
DTK_PUBLIC guint gtk_get_interface_age(void);
/**
 * gtk_check_version:
 * @required_major: the required major version
 * @required_minor: the required minor version
 * @required_micro: the required micro version
 *
 * Checks whether the DTK GTK library is at least the required version.
 *
 * Returns %NULL if compatible, otherwise a human-readable error message.
 *
 * Returns: (transfer none) (nullable) %NULL if compatible, otherwise an error message
 *
 * Since: 4.0
 */
DTK_PUBLIC const char *gtk_check_version(guint required_major, guint required_minor,
					 guint required_micro);

/**
 * GTK_CHECK_VERSION:
 * @major: required major version
 * @minor: required minor version
 * @micro: required micro version
 *
 * Checks at compile time whether the compiled GTK version is at least @major.@minor.@micro.
 *
 * Since: 4.0
 */
#define GTK_CHECK_VERSION(major, minor, micro) \
	(GTK_MAJOR_VERSION > (major) || \
	 (GTK_MAJOR_VERSION == (major) && GTK_MINOR_VERSION > (minor)) || \
	 (GTK_MAJOR_VERSION == (major) && GTK_MINOR_VERSION == (minor) && \
	  GTK_MICRO_VERSION >= (micro)))

/**
 * SECTION:gtkversion
 * @title: Version
 * @short_description: Compile-time and run-time version checks
 *
 * Compile-time and run-time version checks
 */

#endif /* __GTK_VERSION_H__ */
