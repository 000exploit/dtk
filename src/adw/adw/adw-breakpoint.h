/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK AdwBreakpoint and AdwBreakpointCondition. */
#ifndef __ADW_BREAKPOINT_H__
#define __ADW_BREAKPOINT_H__

#if !defined(_ADWAITA_INSIDE) && !defined(ADWAITA_COMPILATION)
#error "Only <adwaita.h> can be included directly."
#endif

#include "adw-version.h"

#include <stdarg.h>
#include <gtk/gtk.h>

#include "adw-length-unit.h"

/**
 * SECTION:adw-breakpoint
 * @title: AdwBreakpoint
 * @short_description: Responsive breakpoint and condition API
 *
 * Responsive breakpoint and condition API.
 */

G_BEGIN_DECLS

/**
 * ADW_TYPE_BREAKPOINT_CONDITION:
 *
 * Gets the #GType of #AdwBreakpointCondition.
 *
 * Since: 1.4
 */
#define ADW_TYPE_BREAKPOINT_CONDITION (adw_breakpoint_condition_get_type())
/**
 * AdwBreakpointConditionLengthType:
 * @ADW_BREAKPOINT_CONDITION_MIN_WIDTH: minimum width
 * @ADW_BREAKPOINT_CONDITION_MAX_WIDTH: maximum width
 * @ADW_BREAKPOINT_CONDITION_MIN_HEIGHT: minimum height
 * @ADW_BREAKPOINT_CONDITION_MAX_HEIGHT: maximum height
 *
 * Length condition types.
 *
 * Since: 1.4
 */
typedef enum {
	ADW_BREAKPOINT_CONDITION_MIN_WIDTH,
	ADW_BREAKPOINT_CONDITION_MAX_WIDTH,
	ADW_BREAKPOINT_CONDITION_MIN_HEIGHT,
	ADW_BREAKPOINT_CONDITION_MAX_HEIGHT,
} AdwBreakpointConditionLengthType;

/**
 * AdwBreakpointConditionRatioType:
 * @ADW_BREAKPOINT_CONDITION_MIN_ASPECT_RATIO: minimum aspect ratio
 * @ADW_BREAKPOINT_CONDITION_MAX_ASPECT_RATIO: maximum aspect ratio
 *
 * Aspect ratio condition types.
 *
 * Since: 1.4
 */
typedef enum {
	ADW_BREAKPOINT_CONDITION_MIN_ASPECT_RATIO,
	ADW_BREAKPOINT_CONDITION_MAX_ASPECT_RATIO,
} AdwBreakpointConditionRatioType;

/**
 * AdwBreakpointCondition:
 *
 * An opaque parsed breakpoint condition.
 *
 * Since: 1.4
 */
typedef struct _AdwBreakpointCondition AdwBreakpointCondition;

/**
 * adw_breakpoint_condition_get_type:
 *
 * Returns the boxed #GType of #AdwBreakpointCondition.
 *
 * Returns: the boxed #GType
 *
 * Since: 1.4
 */
ADW_AVAILABLE_IN_1_4 GType adw_breakpoint_condition_get_type(void);
/**
 * adw_breakpoint_condition_new_length:
 * @type: the condition type
 * @value: the value
 * @unit: the unit
 *
 * Creates a length condition.
 *
 * Returns: (transfer full): the new condition
 *
 * Since: 1.4
 */
ADW_AVAILABLE_IN_1_4 AdwBreakpointCondition *adw_breakpoint_condition_new_length(
	AdwBreakpointConditionLengthType type, double value, AdwLengthUnit unit)
	G_GNUC_WARN_UNUSED_RESULT;
/**
 * adw_breakpoint_condition_new_ratio:
 * @type: the condition type
 * @width: ratio width
 * @height: ratio height
 *
 * Creates an aspect ratio condition.
 *
 * Returns: (transfer full): the new condition
 *
 * Since: 1.4
 */
ADW_AVAILABLE_IN_1_4 AdwBreakpointCondition *adw_breakpoint_condition_new_ratio(
	AdwBreakpointConditionRatioType type, int width, int height)
	G_GNUC_WARN_UNUSED_RESULT;
/**
 * adw_breakpoint_condition_new_and:
 * @condition_1: (transfer full): first condition
 * @condition_2: (transfer full): second condition
 *
 * Creates a condition true when both inputs are true, taking ownership of
 * both conditions.
 *
 * Returns: (transfer full): the new condition
 *
 * Since: 1.4
 */
ADW_AVAILABLE_IN_1_4 AdwBreakpointCondition *
adw_breakpoint_condition_new_and(AdwBreakpointCondition *condition_1,
				 AdwBreakpointCondition *condition_2)
	G_GNUC_WARN_UNUSED_RESULT;
/**
 * adw_breakpoint_condition_new_or:
 * @condition_1: (transfer full): first condition
 * @condition_2: (transfer full): second condition
 *
 * Creates a condition true when either input is true, taking ownership of
 * both conditions.
 *
 * Returns: (transfer full): the new condition
 *
 * Since: 1.4
 */
ADW_AVAILABLE_IN_1_4 AdwBreakpointCondition *
adw_breakpoint_condition_new_or(AdwBreakpointCondition *condition_1,
				AdwBreakpointCondition *condition_2)
	G_GNUC_WARN_UNUSED_RESULT;
/**
 * adw_breakpoint_condition_copy:
 * @self: a condition
 *
 * Copies @self.
 *
 * Returns: (transfer full): a copy of @self
 *
 * Since: 1.4
 */
ADW_AVAILABLE_IN_1_4 AdwBreakpointCondition *
adw_breakpoint_condition_copy(AdwBreakpointCondition *self);
/**
 * adw_breakpoint_condition_free:
 * @self: a condition
 *
 * Frees @self.
 *
 * Since: 1.4
 */
ADW_AVAILABLE_IN_1_4 void adw_breakpoint_condition_free(AdwBreakpointCondition *self);
/**
 * adw_breakpoint_condition_parse:
 * @str: the condition string
 *
 * Parses a condition string such as `max-width: 600sp`.
 *
 * Returns: (transfer full) (nullable): the parsed condition, or %NULL on
 * error
 *
 * Since: 1.4
 */
ADW_AVAILABLE_IN_1_4 AdwBreakpointCondition *
adw_breakpoint_condition_parse(const char *str);
/**
 * adw_breakpoint_condition_to_string:
 * @self: a condition
 *
 * Serializes @self to a string.
 *
 * Returns: (transfer full): the condition string
 *
 * Since: 1.4
 */
ADW_AVAILABLE_IN_1_4 char *adw_breakpoint_condition_to_string(
	AdwBreakpointCondition *self);

G_DEFINE_AUTOPTR_CLEANUP_FUNC(AdwBreakpointCondition, adw_breakpoint_condition_free)

/**
 * ADW_TYPE_BREAKPOINT:
 *
 * Gets the #GType of #AdwBreakpoint.
 *
 * Since: 1.4
 */
#define ADW_TYPE_BREAKPOINT (adw_breakpoint_get_type())
/**
 * adw_breakpoint_get_type:
 *
 * Returns the #GType of #AdwBreakpoint.
 *
 * Returns: the #GType
 *
 * Since: 1.4
 */
ADW_AVAILABLE_IN_1_4 GType adw_breakpoint_get_type(void);
/**
 * AdwBreakpoint:
 *
 * Describes a responsive breakpoint: a condition plus property setters
 * that are applied when the condition becomes true and restored when it
 * becomes false.
 *
 * Since: 1.4
 */
G_DECLARE_FINAL_TYPE(AdwBreakpoint, adw_breakpoint, ADW, BREAKPOINT, GObject)

/**
 * adw_breakpoint_new:
 * @condition: (transfer full): the condition
 *
 * Creates a new #AdwBreakpoint, taking ownership of @condition.
 *
 * Returns: (transfer full): the new breakpoint
 *
 * Since: 1.4
 */
ADW_AVAILABLE_IN_1_4 AdwBreakpoint *
adw_breakpoint_new(AdwBreakpointCondition *condition) G_GNUC_WARN_UNUSED_RESULT;
/**
 * adw_breakpoint_get_condition:
 * @self: an #AdwBreakpoint
 *
 * Gets the condition.
 *
 * Returns: (transfer none) (nullable): the condition
 *
 * Since: 1.4
 */
ADW_AVAILABLE_IN_1_4 AdwBreakpointCondition *
adw_breakpoint_get_condition(AdwBreakpoint *self);
/**
 * adw_breakpoint_set_condition:
 * @self: an #AdwBreakpoint
 * @condition: (nullable): the condition
 *
 * Sets the condition. The caller keeps ownership of @condition.
 *
 * Since: 1.4
 */
ADW_AVAILABLE_IN_1_4 void adw_breakpoint_set_condition(AdwBreakpoint *self,
							AdwBreakpointCondition *condition);
/**
 * adw_breakpoint_add_setter:
 * @self: an #AdwBreakpoint
 * @object: the target object
 * @property: the property name
 * @value: the value to set while applied
 *
 * Adds a setter for a property on @object.
 *
 * Since: 1.4
 */
ADW_AVAILABLE_IN_1_4 void adw_breakpoint_add_setter(AdwBreakpoint *self, GObject *object,
						     const char *property,
						     const GValue *value);
/**
 * adw_breakpoint_add_setters:
 * @self: an #AdwBreakpoint
 * @first_object: the first target object
 * @first_property: the first property name
 * @...: the first value followed by more object/property/value triplets,
 *   terminated by %NULL
 *
 * Adds multiple setters at once.
 *
 * Since: 1.4
 */
ADW_AVAILABLE_IN_1_4 void adw_breakpoint_add_setters(AdwBreakpoint *self,
						      GObject *first_object,
						      const char *first_property, ...)
	G_GNUC_NULL_TERMINATED;
/**
 * adw_breakpoint_add_settersv:
 * @self: an #AdwBreakpoint
 * @n_setters: number of setters
 * @objects: (array length=n_setters): target objects
 * @names: (array length=n_setters): property names
 * @values: (array length=n_setters): values
 *
 * Adds multiple setters from arrays.
 *
 * Since: 1.4
 */
ADW_AVAILABLE_IN_1_4 void adw_breakpoint_add_settersv(AdwBreakpoint *self, int n_setters,
							GObject *objects[],
							const char *names[],
							const GValue *values[]);
/**
 * adw_breakpoint_add_setters_valist:
 * @self: an #AdwBreakpoint
 * @first_object: the first target object
 * @first_property: the first property name
 * @args: varargs list like adw_breakpoint_add_setters()
 *
 * Adds multiple setters from a va_list.
 *
 * Since: 1.4
 */
ADW_AVAILABLE_IN_1_4 void adw_breakpoint_add_setters_valist(AdwBreakpoint *self,
							     GObject *first_object,
							     const char *first_property,
							     va_list args);

G_END_DECLS

#endif /* __ADW_BREAKPOINT_H__ */
