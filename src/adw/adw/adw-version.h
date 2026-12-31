/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK libadwaita version and availability macros. */
#ifndef __ADW_VERSION_H__
#define __ADW_VERSION_H__

#include <glib.h>

/**
 * SECTION:adw-version
 * @title: Version Information
 * @short_description: Version and availability macros
 *
 * Version and availability macros.
 */

G_BEGIN_DECLS

#ifndef DTK_PUBLIC
/**
 * DTK_PUBLIC:
 *
 * Symbol visibility attribute used on public declarations.
 *
 * Since: 1.0
 */
#define DTK_PUBLIC __attribute__((__visibility__("default")))
#endif

/**
 * ADW_MAJOR_VERSION:
 *
 * Adwaita major version component.
 *
 * Since: 1.0
 */
#define ADW_MAJOR_VERSION 1
/**
 * ADW_MINOR_VERSION:
 *
 * Adwaita minor version component.
 *
 * Since: 1.0
 */
#define ADW_MINOR_VERSION 10
/**
 * ADW_MICRO_VERSION:
 *
 * Adwaita micro version component.
 *
 * Since: 1.0
 */
#define ADW_MICRO_VERSION 0
/**
 * ADW_VERSION:
 *
 * Adwaita version as a numeric value.
 *
 * Since: 1.0
 */
#define ADW_VERSION (ADW_MAJOR_VERSION * 10000 + ADW_MINOR_VERSION * 100 + ADW_MICRO_VERSION)
/**
 * ADW_VERSION_S:
 *
 * Adwaita version, encoded as a string.
 *
 * Since: 1.0
 */
#define ADW_VERSION_S "1.10.0"
/**
 * ADW_ENCODE_VERSION:
 * @major: major version
 * @minor: minor version
 * @micro: micro version
 *
 * Encodes a version into a comparable integer.
 *
 * Since: 1.0
 */
#define ADW_ENCODE_VERSION(major, minor, micro) \
	((major) << 24 | (minor) << 16 | (micro) << 8)
/**
 * ADW_VERSION_HEX:
 *
 * Adwaita version encoded as a hexadecimal number.
 *
 * Since: 1.0
 */
#define ADW_VERSION_HEX \
	(ADW_ENCODE_VERSION(ADW_MAJOR_VERSION, ADW_MINOR_VERSION, ADW_MICRO_VERSION))
/**
 * ADW_CHECK_VERSION:
 * @major: required major version
 * @minor: required minor version
 * @micro: required micro version
 *
 * Compile-time version check. Evaluates to %TRUE when the headers are at
 * least as new as the requested version.
 *
 * Since: 1.0
 */
#define ADW_CHECK_VERSION(major, minor, micro) \
	(ADW_MAJOR_VERSION > (major) || \
	 (ADW_MAJOR_VERSION == (major) && ADW_MINOR_VERSION > (minor)) || \
	 (ADW_MAJOR_VERSION == (major) && ADW_MINOR_VERSION == (minor) && \
	  ADW_MICRO_VERSION >= (micro)))

/**
 * ADW_VERSION_1_1:
 *
 * Version macro for 1.1.
 *
 * Since: 1.1
 */
#define ADW_VERSION_1_1 (ADW_ENCODE_VERSION(1, 1, 0))
/**
 * ADW_VERSION_1_2:
 *
 * Version macro for 1.2.
 *
 * Since: 1.2
 */
#define ADW_VERSION_1_2 (ADW_ENCODE_VERSION(1, 2, 0))
/**
 * ADW_VERSION_1_3:
 *
 * Version macro for 1.3.
 *
 * Since: 1.3
 */
#define ADW_VERSION_1_3 (ADW_ENCODE_VERSION(1, 3, 0))
/**
 * ADW_VERSION_1_4:
 *
 * Version macro for 1.4.
 *
 * Since: 1.4
 */
#define ADW_VERSION_1_4 (ADW_ENCODE_VERSION(1, 4, 0))
/**
 * ADW_VERSION_1_5:
 *
 * Version macro for 1.5.
 *
 * Since: 1.5
 */
#define ADW_VERSION_1_5 (ADW_ENCODE_VERSION(1, 5, 0))
/**
 * ADW_VERSION_1_6:
 *
 * Version macro for 1.6.
 *
 * Since: 1.6
 */
#define ADW_VERSION_1_6 (ADW_ENCODE_VERSION(1, 6, 0))
/**
 * ADW_VERSION_1_7:
 *
 * Version macro for 1.7.
 *
 * Since: 1.7
 */
#define ADW_VERSION_1_7 (ADW_ENCODE_VERSION(1, 7, 0))
/**
 * ADW_VERSION_1_8:
 *
 * Version macro for 1.8.
 *
 * Since: 1.8
 */
#define ADW_VERSION_1_8 (ADW_ENCODE_VERSION(1, 8, 0))
/**
 * ADW_VERSION_1_9:
 *
 * Version macro for 1.9.
 *
 * Since: 1.9
 */
#define ADW_VERSION_1_9 (ADW_ENCODE_VERSION(1, 9, 0))
/**
 * ADW_VERSION_1_10:
 *
 * Version macro for 1.10.
 *
 * Since: 1.10
 */
#define ADW_VERSION_1_10 (ADW_ENCODE_VERSION(1, 10, 0))

/**
 * ADW_AVAILABLE_IN_ALL:
 *
 * Availability annotation for symbols present in every supported version.
 * Expands to the DTK public symbol visibility attribute.
 *
 * Since: 1.0
 */
#define ADW_AVAILABLE_IN_ALL DTK_PUBLIC

/**
 * ADW_AVAILABLE_IN_1_1:
 *
 * Availability annotation for symbols added in version 1.1.
 *
 * Since: 1.1
 */
#define ADW_AVAILABLE_IN_1_1 DTK_PUBLIC

/**
 * ADW_AVAILABLE_IN_1_2:
 *
 * Availability annotation for symbols added in version 1.2.
 *
 * Since: 1.2
 */
#define ADW_AVAILABLE_IN_1_2 DTK_PUBLIC

/**
 * ADW_AVAILABLE_IN_1_3:
 *
 * Availability annotation for symbols added in version 1.3.
 *
 * Since: 1.3
 */
#define ADW_AVAILABLE_IN_1_3 DTK_PUBLIC

/**
 * ADW_AVAILABLE_IN_1_4:
 *
 * Availability annotation for symbols added in version 1.4.
 *
 * Since: 1.4
 */
#define ADW_AVAILABLE_IN_1_4 DTK_PUBLIC

/**
 * ADW_AVAILABLE_IN_1_5:
 *
 * Availability annotation for symbols added in version 1.5.
 *
 * Since: 1.5
 */
#define ADW_AVAILABLE_IN_1_5 DTK_PUBLIC

/**
 * ADW_AVAILABLE_IN_1_6:
 *
 * Availability annotation for symbols added in version 1.6.
 *
 * Since: 1.6
 */
#define ADW_AVAILABLE_IN_1_6 DTK_PUBLIC

/**
 * ADW_AVAILABLE_IN_1_7:
 *
 * Availability annotation for symbols added in version 1.7.
 *
 * Since: 1.7
 */
#define ADW_AVAILABLE_IN_1_7 DTK_PUBLIC

/**
 * ADW_AVAILABLE_IN_1_8:
 *
 * Availability annotation for symbols added in version 1.8.
 *
 * Since: 1.8
 */
#define ADW_AVAILABLE_IN_1_8 DTK_PUBLIC

/**
 * ADW_AVAILABLE_IN_1_9:
 *
 * Availability annotation for symbols added in version 1.9.
 *
 * Since: 1.9
 */
#define ADW_AVAILABLE_IN_1_9 DTK_PUBLIC

/**
 * ADW_AVAILABLE_IN_1_10:
 *
 * Availability annotation for symbols added in version 1.10.
 *
 * Since: 1.10
 */
#define ADW_AVAILABLE_IN_1_10 DTK_PUBLIC

/**
 * ADW_DEPRECATED_IN_1_1:
 *
 * Availability annotation for symbols deprecated in version 1.1.
 *
 * Since: 1.1
 */
#define ADW_DEPRECATED_IN_1_1 DTK_PUBLIC

/**
 * ADW_DEPRECATED_IN_1_2:
 *
 * Availability annotation for symbols deprecated in version 1.2.
 *
 * Since: 1.2
 */
#define ADW_DEPRECATED_IN_1_2 DTK_PUBLIC

/**
 * ADW_DEPRECATED_IN_1_3:
 *
 * Availability annotation for symbols deprecated in version 1.3.
 *
 * Since: 1.3
 */
#define ADW_DEPRECATED_IN_1_3 DTK_PUBLIC

/**
 * ADW_DEPRECATED_IN_1_4:
 *
 * Availability annotation for symbols deprecated in version 1.4.
 *
 * Since: 1.4
 */
#define ADW_DEPRECATED_IN_1_4 DTK_PUBLIC

/**
 * ADW_DEPRECATED_IN_1_5:
 *
 * Availability annotation for symbols deprecated in version 1.5.
 *
 * Since: 1.5
 */
#define ADW_DEPRECATED_IN_1_5 DTK_PUBLIC

/**
 * ADW_DEPRECATED_IN_1_6:
 *
 * Availability annotation for symbols deprecated in version 1.6.
 *
 * Since: 1.6
 */
#define ADW_DEPRECATED_IN_1_6 DTK_PUBLIC

/**
 * ADW_DEPRECATED_IN_1_7:
 *
 * Availability annotation for symbols deprecated in version 1.7.
 *
 * Since: 1.7
 */
#define ADW_DEPRECATED_IN_1_7 DTK_PUBLIC

/**
 * ADW_DEPRECATED_IN_1_8:
 *
 * Availability annotation for symbols deprecated in version 1.8.
 *
 * Since: 1.8
 */
#define ADW_DEPRECATED_IN_1_8 DTK_PUBLIC

/**
 * ADW_DEPRECATED_IN_1_9:
 *
 * Availability annotation for symbols deprecated in version 1.9.
 *
 * Since: 1.9
 */
#define ADW_DEPRECATED_IN_1_9 DTK_PUBLIC

/**
 * ADW_DEPRECATED_IN_1_10:
 *
 * Availability annotation for symbols deprecated in version 1.10.
 *
 * Since: 1.10
 */
#define ADW_DEPRECATED_IN_1_10 DTK_PUBLIC

/**
 * adw_get_major_version:
 *
 * Gets the major version of the Adwaita library at runtime.
 *
 * Returns: the major version (1)
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL guint adw_get_major_version(void) G_GNUC_CONST;
/**
 * adw_get_minor_version:
 *
 * Gets the minor version of the Adwaita library at runtime.
 *
 * Returns: the minor version (10)
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL guint adw_get_minor_version(void) G_GNUC_CONST;
/**
 * adw_get_micro_version:
 *
 * Gets the micro version of the Adwaita library at runtime.
 *
 * Returns: the micro version (0)
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL guint adw_get_micro_version(void) G_GNUC_CONST;


/**
 * ADW_DEPRECATED_IN_1_3_FOR:
 * @replacement: the replacement symbol
 *
 * Deprecation annotation (compatibility macro).
 *
 * Since: 1.3
 */
#define ADW_DEPRECATED_IN_1_3_FOR(replacement) DTK_PUBLIC

/**
 * ADW_DEPRECATED_IN_1_4_FOR:
 * @replacement: the replacement symbol
 *
 * Deprecation annotation (compatibility macro).
 *
 * Since: 1.4
 */
#define ADW_DEPRECATED_IN_1_4_FOR(replacement) DTK_PUBLIC

/**
 * ADW_DEPRECATED_IN_1_6_FOR:
 * @replacement: the replacement symbol
 *
 * Deprecation annotation (compatibility macro).
 *
 * Since: 1.6
 */
#define ADW_DEPRECATED_IN_1_6_FOR(replacement) DTK_PUBLIC

G_END_DECLS

#endif /* __ADW_VERSION_H__ */
