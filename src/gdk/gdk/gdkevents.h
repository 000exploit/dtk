/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK GDK event accessors (GdkEvent is opaque, as in GTK 4). */
#ifndef __GDK_EVENTS_H__
#define __GDK_EVENTS_H__

#include <gdk/gdktypes.h>

/**
 * SECTION:gdkevents
 * @title: Events and Input
 * @short_description: Opaque event accessors for pointer, keyboard, touch and scroll events
 *
 * Opaque event accessors for pointer, keyboard, touch and scroll events
 */

G_BEGIN_DECLS

#ifndef DTK_PUBLIC
#define DTK_PUBLIC __attribute__((__visibility__("default")))
#endif

/**
 * GdkEvent:
 *
 * Opaque event object.
 *
 * Since: 4.0
 */
/**
 * GDK_TYPE_EVENT:
 *
 * Gets the #GType of #GdkEvent.
 *
 * Since: 4.0
 */
#define GDK_TYPE_EVENT (gdk_event_get_type())
/**
 * GDK_TYPE_EVENT_SEQUENCE:
 *
 * Gets the #GType of #GdkEventSequence.
 *
 * Since: 4.24
 */
#define GDK_TYPE_EVENT_SEQUENCE (gdk_event_sequence_get_type())
/**
 * gdk_event_get_type:
 *
 * Returns the #GType identifier for #GdkEvent.
 *
 * Since: 4.0
 */
DTK_PUBLIC GType gdk_event_get_type(void);
/**
 * gdk_event_sequence_get_type:
 *
 * Returns the #GType identifier for #GdkEventSequence.
 *
 * Returns: the #GType of #GdkEventSequence
 *
 * Since: 4.24
 */
DTK_PUBLIC GType gdk_event_sequence_get_type(void);

/**
 * gdk_event_ref:
 * @event: a #GdkEvent
 *
 * Increases the reference count of @event.
 *
 * Returns: (transfer full) @event
 *
 * Since: 4.0
 */
DTK_PUBLIC GdkEvent *gdk_event_ref(GdkEvent *event);
/**
 * gdk_event_unref:
 * @event: a #GdkEvent
 *
 * Decreases the reference count of @event and frees it at zero.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gdk_event_unref(GdkEvent *event);
/**
 * gdk_event_get_event_type:
 * @event: a #GdkEvent
 *
 * Returns the #GdkEventType of @event.
 *
 * Returns: (transfer none) the event type
 *
 * Since: 4.0
 */
DTK_PUBLIC GdkEventType gdk_event_get_event_type(GdkEvent *event);
/**
 * gdk_event_get_surface:
 * @event: a #GdkEvent
 *
 * Returns the #GdkSurface associated with @event, or %NULL.
 *
 * Returns: (transfer none) (nullable) the #GdkSurface
 *
 * Since: 4.0
 */
DTK_PUBLIC GdkSurface *gdk_event_get_surface(GdkEvent *event);
/**
 * gdk_event_get_seat:
 * @event: a #GdkEvent
 *
 * Returns the #GdkSeat of @event, or %NULL.
 *
 * Returns: (transfer none) (nullable) the #GdkSeat
 *
 * Since: 4.0
 */
DTK_PUBLIC GdkSeat *gdk_event_get_seat(GdkEvent *event);
/**
 * gdk_event_get_device:
 * @event: a #GdkEvent
 *
 * Returns the #GdkDevice of @event, or %NULL.
 *
 * Returns: (transfer none) (nullable) the #GdkDevice
 *
 * Since: 4.0
 */
DTK_PUBLIC GdkDevice *gdk_event_get_device(GdkEvent *event);
/**
 * gdk_event_get_time:
 * @event: a #GdkEvent
 *
 * Returns the timestamp of @event.
 *
 * Returns: the time
 *
 * Since: 4.0
 */
DTK_PUBLIC guint32 gdk_event_get_time(GdkEvent *event);
/**
 * gdk_event_get_display:
 * @event: a #GdkEvent
 *
 * Returns the #GdkDisplay of @event, or %NULL.
 *
 * Returns: (transfer none) (nullable) the #GdkDisplay
 *
 * Since: 4.0
 */
DTK_PUBLIC GdkDisplay *gdk_event_get_display(GdkEvent *event);
/**
 * gdk_event_get_event_sequence:
 * @event: a #GdkEvent
 *
 * Returns the touch event sequence of @event, or %NULL.
 *
 * Returns: (transfer none) (nullable) the #GdkEventSequence
 *
 * Since: 4.0
 */
DTK_PUBLIC GdkEventSequence *gdk_event_get_event_sequence(GdkEvent *event);
/**
 * gdk_event_get_modifier_state:
 * @event: a #GdkEvent
 *
 * Returns the modifier state of @event.
 *
 * Returns: (transfer none) the modifier state
 *
 * Since: 4.0
 */
DTK_PUBLIC GdkModifierType gdk_event_get_modifier_state(GdkEvent *event);
/**
 * gdk_event_get_position:
 * @event: a #GdkEvent
 * @x: (out) (nullable) return location for the x coordinate
 * @y: (out) (nullable) return location for the y coordinate
 *
 * Retrieves the event coordinates of @event.
 *
 * Returns: %TRUE if the event carries coordinates, %FALSE otherwise
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gdk_event_get_position(GdkEvent *event, double *x, double *y);
/**
 * gdk_event_get_pointer_emulated:
 * @event: a #GdkEvent
 *
 * Returns whether @event is a pointer event emulated from touch or another
 * device.
 *
 * Returns: %TRUE if @event is pointer-emulated
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gdk_event_get_pointer_emulated(GdkEvent *event);
/**
 * gdk_touch_event_get_emulating_pointer:
 * @event: a #GdkEvent
 *
 * Returns whether the touch @event emulates a pointer event.
 *
 * Returns: %TRUE if the touch emulates a pointer
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gdk_touch_event_get_emulating_pointer(GdkEvent *event);
/**
 * gdk_touch_event_get_emulated:
 * @event: a #GdkEvent
 *
 * DTK convenience alias for gdk_touch_event_get_emulating_pointer().
 *
 * Returns: %TRUE if the touch emulates a pointer
 *
 * Since: 4.24
 */
DTK_PUBLIC gboolean gdk_touch_event_get_emulated(GdkEvent *event);
/**
 * gdk_event_get_button:
 * @event: a #GdkEvent
 *
 * DTK convenience accessor returning the button number of a button event.
 *
 * Returns: the button number, or 0
 *
 * Since: 4.24
 */
DTK_PUBLIC guint gdk_event_get_button(GdkEvent *event);
/**
 * gdk_event_get_keyval:
 * @event: a #GdkEvent
 *
 * DTK convenience accessor returning the keyval of a key event.
 *
 * Returns: the keyval, or 0
 *
 * Since: 4.24
 */
DTK_PUBLIC guint gdk_event_get_keyval(GdkEvent *event);
/**
 * gdk_event_get_scroll_deltas:
 * @event: a #GdkEvent
 * @dx: (out) (nullable) return location for the horizontal delta
 * @dy: (out) (nullable) return location for the vertical delta
 *
 * DTK convenience accessor for the deltas of a scroll event.
 *
 * Since: 4.24
 */
DTK_PUBLIC void gdk_event_get_scroll_deltas(GdkEvent *event, double *dx, double *dy);
/**
 * gdk_event_triggers_context_menu:
 * @event: a #GdkEvent
 *
 * Returns whether @event should trigger a context menu according to
 * platform conventions.
 *
 * Returns: %TRUE if the event triggers a context menu
 *
 * Since: 4.24
 */
DTK_PUBLIC gboolean gdk_event_triggers_context_menu(GdkEvent *event);

/**
 * gdk_button_event_get_button:
 * @event: a #GdkEvent
 *
 * Returns the button number of a button @event.
 *
 * Returns: the button
 *
 * Since: 4.0
 */
DTK_PUBLIC guint gdk_button_event_get_button(GdkEvent *event);
/**
 * gdk_key_event_get_keyval:
 * @event: a #GdkEvent
 *
 * Returns the keyval of a key @event.
 *
 * Returns: the keyval
 *
 * Since: 4.0
 */
DTK_PUBLIC guint gdk_key_event_get_keyval(GdkEvent *event);
/**
 * gdk_key_event_get_keycode:
 * @event: a #GdkEvent
 *
 * Returns the keycode of a key @event.
 *
 * Returns: the keycode
 *
 * Since: 4.0
 */
DTK_PUBLIC guint gdk_key_event_get_keycode(GdkEvent *event);
/**
 * gdk_key_event_get_consumed_modifiers:
 * @event: a #GdkEvent
 *
 * Returns the consumed modifier mask of a key @event.
 *
 * Returns: (transfer none) the consumed modifiers
 *
 * Since: 4.0
 */
DTK_PUBLIC GdkModifierType gdk_key_event_get_consumed_modifiers(GdkEvent *event);
/**
 * gdk_key_event_get_layout:
 * @event: a #GdkEvent
 *
 * Returns the keyboard layout index of a key @event.
 *
 * Returns: the layout
 *
 * Since: 4.0
 */
DTK_PUBLIC guint gdk_key_event_get_layout(GdkEvent *event);
/**
 * gdk_key_event_get_level:
 * @event: a #GdkEvent
 *
 * Returns the shift level of a key @event.
 *
 * Returns: the level
 *
 * Since: 4.0
 */
DTK_PUBLIC guint gdk_key_event_get_level(GdkEvent *event);
/**
 * gdk_key_event_is_modifier:
 * @event: a #GdkEvent
 *
 * Returns whether the key @event is a modifier key.
 *
 * Returns: %TRUE if the key event is a modifier
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gdk_key_event_is_modifier(GdkEvent *event);
/**
 * gdk_key_event_get_match:
 * @event: a #GdkEvent
 * @keyval: (out) the keyval
 * @modifiers: (out) return location for consumed modifiers
 *
 * Matches the key @event against a keyval and modifiers.
 *
 * Returns: %TRUE if the key event matches
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gdk_key_event_get_match(GdkEvent *event, guint *keyval,
					     GdkModifierType *modifiers);
/* DTK extension: Unicode codepoint produced by the key event, or 0. */
/**
 * gdk_key_event_get_unicode:
 * @event: a #GdkEvent
 *
 * Returns the Unicode codepoint produced by the key @event, or 0.
 *
 * This is a DTK extension.
 *
 * Returns: the Unicode codepoint, or 0
 *
 * Since: 4.24
 */
DTK_PUBLIC guint32 gdk_key_event_get_unicode(GdkEvent *event);
/**
 * gdk_scroll_event_get_direction:
 * @event: a #GdkEvent
 *
 * Returns the #GdkScrollDirection of a scroll @event.
 *
 * Returns: (transfer none) the direction
 *
 * Since: 4.0
 */
DTK_PUBLIC GdkScrollDirection gdk_scroll_event_get_direction(GdkEvent *event);
/**
 * gdk_scroll_event_get_deltas:
 * @event: a #GdkEvent
 * @dx: (out) (nullable) return location for the horizontal delta
 * @dy: (out) (nullable) return location for the vertical delta
 *
 * Retrieves the scroll deltas of @event.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gdk_scroll_event_get_deltas(GdkEvent *event, double *dx, double *dy);
/**
 * gdk_scroll_event_is_stop:
 * @event: a #GdkEvent
 *
 * Returns whether the scroll @event is a stop event.
 *
 * Returns: %TRUE if this is a scroll stop event
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gdk_scroll_event_is_stop(GdkEvent *event);
/**
 * gdk_scroll_event_get_unit:
 * @event: a #GdkEvent
 *
 * Returns the #GdkScrollUnit of @event.
 *
 * Returns: (transfer none) the unit
 *
 * Since: 4.8
 */
DTK_PUBLIC GdkScrollUnit gdk_scroll_event_get_unit(GdkEvent *event);

/**
 * GDK_BUTTON_PRIMARY:
 *
 * The primary mouse button number (1).
 *
 * Since: 4.0
 */
#define GDK_BUTTON_PRIMARY 1
/**
 * GDK_BUTTON_MIDDLE:
 *
 * The middle mouse button number (2).
 *
 * Since: 4.0
 */
#define GDK_BUTTON_MIDDLE 2
/**
 * GDK_BUTTON_SECONDARY:
 *
 * The secondary mouse button number (3).
 *
 * Since: 4.0
 */
#define GDK_BUTTON_SECONDARY 3

/**
 * gdk_keyval_to_unicode:
 * @keyval: a GDK keyval
 *
 * Converts a keyval to a Unicode code point when it represents a printable
 * character (Latin-1 keysyms, X11 Unicode keysyms and keypad digits).
 *
 * Returns: the Unicode code point, or 0
 *
 * Since: 4.0
 */
DTK_PUBLIC gunichar gdk_keyval_to_unicode(guint keyval);
DTK_PUBLIC const char *gdk_keyval_name(guint keyval);
DTK_PUBLIC guint gdk_keyval_to_lower(guint keyval);

G_END_DECLS

#endif /* __GDK_EVENTS_H__ */
