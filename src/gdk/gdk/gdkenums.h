/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK GDK enums — source-compatible subset of GDK 4 enumerations. */
#ifndef __GDK_ENUMS_H__
#define __GDK_ENUMS_H__

#include <glib.h>

/**
 * SECTION:gdkenums
 * @title: GDK Enumerations
 * @short_description: Event, input, surface and popup enumerations
 *
 * Event, input, surface and popup enumerations
 *
 * Since: 4.0
 */

G_BEGIN_DECLS

/**
 * GdkEventType:
 * @GDK_NOTHING: no event
 * @GDK_DELETE: window delete request
 * @GDK_DESTROY: window destroyed
 * @GDK_EXPOSE: expose
 * @GDK_MOTION_NOTIFY: pointer motion
 * @GDK_BUTTON_PRESS: button press
 * @GDK_BUTTON_RELEASE: button release
 * @GDK_KEY_PRESS: key press
 * @GDK_KEY_RELEASE: key release
 * @GDK_ENTER_NOTIFY: pointer enter
 * @GDK_LEAVE_NOTIFY: pointer leave
 * @GDK_FOCUS_CHANGE: focus change
 * @GDK_CONFIGURE: surface configure
 * @GDK_SCROLL: scroll
 * @GDK_TOUCH_BEGIN: touch down
 * @GDK_TOUCH_UPDATE: touch motion
 * @GDK_TOUCH_END: touch up
 * @GDK_TOUCH_CANCEL: touch cancel
 * @GDK_DRAG_ENTER: drag entered a surface
 * @GDK_DRAG_LEAVE: drag left a surface
 * @GDK_DRAG_MOTION: drag moved
 * @GDK_DROP_START: drop started
 * @GDK_EVENT_LAST: last event type value
 *
 * Event types used by the DTK event subsystem. Numeric values follow the
 * upstream GDK ordering so that event type comparisons behave identically.
 *
 * Since: 4.0
 */
typedef enum {
	GDK_NOTHING = -1,
	GDK_DELETE = 0,
	GDK_DESTROY = 1,
	GDK_EXPOSE = 2,
	GDK_MOTION_NOTIFY = 3,
	GDK_BUTTON_PRESS = 4,
	GDK_BUTTON_RELEASE = 5,
	GDK_KEY_PRESS = 6,
	GDK_KEY_RELEASE = 7,
	GDK_ENTER_NOTIFY = 8,
	GDK_LEAVE_NOTIFY = 9,
	GDK_FOCUS_CHANGE = 10,
	GDK_CONFIGURE = 11,
	GDK_SCROLL = 12,
	GDK_TOUCH_BEGIN = 19,
	GDK_TOUCH_UPDATE = 20,
	GDK_TOUCH_END = 21,
	GDK_TOUCH_CANCEL = 22,
	GDK_DRAG_ENTER = 23,
	GDK_DRAG_LEAVE = 24,
	GDK_DRAG_MOTION = 25,
	GDK_DROP_START = 26,
	GDK_EVENT_LAST = 31
} GdkEventType;

typedef enum {
	GDK_EVENT_PROPAGATE = 0,
	GDK_EVENT_STOP = 1
} GdkEventPropagation;

#define GDK_CURRENT_TIME 0

/**
 * GdkModifierType:
 * @GDK_SHIFT_MASK: shift key
 * @GDK_LOCK_MASK: caps lock or shift lock
 * @GDK_CONTROL_MASK: control key
 * @GDK_ALT_MASK: alt key
 * @GDK_MOD2_MASK: modifier 2
 * @GDK_MOD3_MASK: modifier 3
 * @GDK_MOD4_MASK: modifier 4
 * @GDK_MOD5_MASK: modifier 5
 * @GDK_BUTTON1_MASK: primary button down
 * @GDK_BUTTON2_MASK: middle button down
 * @GDK_BUTTON3_MASK: secondary button down
 * @GDK_BUTTON4_MASK: fourth button down
 * @GDK_BUTTON5_MASK: fifth button down
 * @GDK_SUPER_MASK: super key
 * @GDK_HYPER_MASK: hyper key
 * @GDK_META_MASK: meta key
 *
 * A set of bit flags representing keyboard modifiers and pressed pointer
 * buttons in events.
 *
 * Since: 4.0
 */
typedef enum {
	GDK_NO_MODIFIER_MASK = 0,
	GDK_SHIFT_MASK = 1 << 0,
	GDK_LOCK_MASK = 1 << 1,
	GDK_CONTROL_MASK = 1 << 2,
	GDK_ALT_MASK = 1 << 3,
	GDK_MOD2_MASK = 1 << 4,
	GDK_MOD3_MASK = 1 << 5,
	GDK_MOD4_MASK = 1 << 6,
	GDK_MOD5_MASK = 1 << 7,
	GDK_BUTTON1_MASK = 1 << 8,
	GDK_BUTTON2_MASK = 1 << 9,
	GDK_BUTTON3_MASK = 1 << 10,
	GDK_BUTTON4_MASK = 1 << 11,
	GDK_BUTTON5_MASK = 1 << 12,
	GDK_SUPER_MASK = 1 << 26,
	GDK_HYPER_MASK = 1 << 27,
	GDK_META_MASK = 1 << 28
} GdkModifierType;

/**
 * GdkSeatCapabilities:
 * @GDK_SEAT_CAPABILITY_NONE: no capabilities
 * @GDK_SEAT_CAPABILITY_POINTER: pointer device
 * @GDK_SEAT_CAPABILITY_TOUCH: touch device
 * @GDK_SEAT_CAPABILITY_TABLET_STYLUS: tablet stylus
 * @GDK_SEAT_CAPABILITY_KEYBOARD: keyboard
 * @GDK_SEAT_CAPABILITY_TABLET_PAD: tablet pad
 * @GDK_SEAT_CAPABILITY_ALL_POINTING: all pointing capabilities
 * @GDK_SEAT_CAPABILITY_ALL: all capabilities
 *
 * Flags describing the capabilities of a #GdkSeat.
 *
 * Since: 4.0
 */
typedef enum {
	GDK_SEAT_CAPABILITY_NONE = 0,
	GDK_SEAT_CAPABILITY_POINTER = 1 << 0,
	GDK_SEAT_CAPABILITY_TOUCH = 1 << 1,
	GDK_SEAT_CAPABILITY_TABLET_STYLUS = 1 << 2,
	GDK_SEAT_CAPABILITY_KEYBOARD = 1 << 3,
	GDK_SEAT_CAPABILITY_TABLET_PAD = 1 << 4,
	GDK_SEAT_CAPABILITY_ALL_POINTING = GDK_SEAT_CAPABILITY_POINTER |
					 GDK_SEAT_CAPABILITY_TOUCH |
					 GDK_SEAT_CAPABILITY_TABLET_STYLUS |
					 GDK_SEAT_CAPABILITY_TABLET_PAD,
	GDK_SEAT_CAPABILITY_ALL = GDK_SEAT_CAPABILITY_ALL_POINTING |
				  GDK_SEAT_CAPABILITY_KEYBOARD
} GdkSeatCapabilities;

/**
 * GdkInputSource:
 * @GDK_SOURCE_MOUSE: mouse
 * @GDK_SOURCE_PEN: pen
 * @GDK_SOURCE_KEYBOARD: keyboard
 * @GDK_SOURCE_TOUCHSCREEN: touchscreen
 * @GDK_SOURCE_TOUCHPAD: touchpad
 * @GDK_SOURCE_TRACKPOINT: trackpoint
 * @GDK_SOURCE_TABLET_PAD: tablet pad
 *
 * Describes the type of an input device.
 *
 * Since: 4.0
 */
typedef enum {
	GDK_SOURCE_MOUSE,
	GDK_SOURCE_PEN,
	GDK_SOURCE_KEYBOARD,
	GDK_SOURCE_TOUCHSCREEN,
	GDK_SOURCE_TOUCHPAD,
	GDK_SOURCE_TRACKPOINT,
	GDK_SOURCE_TABLET_PAD
} GdkInputSource;

/**
 * GdkInputMode:
 * @GDK_MODE_DISABLED: disabled
 * @GDK_MODE_SCREEN: screen coordinates
 * @GDK_MODE_WINDOW: window coordinates
 *
 * Describes how an input device reports coordinates.
 *
 * Since: 4.0
 */
typedef enum {
	GDK_MODE_DISABLED,
	GDK_MODE_SCREEN,
	GDK_MODE_WINDOW
} GdkInputMode;

/**
 * GdkFrameClockPhase:
 * @GDK_FRAME_CLOCK_PHASE_NONE: none
 * @GDK_FRAME_CLOCK_PHASE_FLUSH_EVENTS: flush events
 * @GDK_FRAME_CLOCK_PHASE_BEFORE_PAINT: before paint
 * @GDK_FRAME_CLOCK_PHASE_UPDATE: update animations
 * @GDK_FRAME_CLOCK_PHASE_LAYOUT: run layout
 * @GDK_FRAME_CLOCK_PHASE_PAINT: paint
 * @GDK_FRAME_CLOCK_PHASE_RESUME_EVENTS: resume events
 * @GDK_FRAME_CLOCK_PHASE_AFTER_PAINT: after paint
 *
 * Flags identifying the phases of a frame clock cycle. Phases are emitted
 * in the upstream order between gdk_frame_clock_begin_updating() and
 * gdk_frame_clock_end_updating().
 *
 * Since: 4.0
 */
typedef enum {
	GDK_FRAME_CLOCK_PHASE_NONE = 0,
	GDK_FRAME_CLOCK_PHASE_FLUSH_EVENTS = 1 << 0,
	GDK_FRAME_CLOCK_PHASE_BEFORE_PAINT = 1 << 1,
	GDK_FRAME_CLOCK_PHASE_UPDATE = 1 << 2,
	GDK_FRAME_CLOCK_PHASE_LAYOUT = 1 << 3,
	GDK_FRAME_CLOCK_PHASE_PAINT = 1 << 4,
	GDK_FRAME_CLOCK_PHASE_RESUME_EVENTS = 1 << 5,
	GDK_FRAME_CLOCK_PHASE_AFTER_PAINT = 1 << 6
} GdkFrameClockPhase;

/**
 * GdkToplevelState:
 * @GDK_TOPLEVEL_STATE_MINIMIZED: the surface is minimized
 * @GDK_TOPLEVEL_STATE_MAXIMIZED: the surface is maximized
 * @GDK_TOPLEVEL_STATE_STICKY: the surface is sticky
 * @GDK_TOPLEVEL_STATE_FULLSCREEN: the surface is fullscreen
 * @GDK_TOPLEVEL_STATE_ABOVE: kept above other surfaces
 * @GDK_TOPLEVEL_STATE_BELOW: kept below other surfaces
 * @GDK_TOPLEVEL_STATE_FOCUSED: presented as focused
 * @GDK_TOPLEVEL_STATE_TILED: tiled on some edge
 * @GDK_TOPLEVEL_STATE_TOP_TILED: top edge tiled
 * @GDK_TOPLEVEL_STATE_TOP_RESIZABLE: top edge resizable
 * @GDK_TOPLEVEL_STATE_RIGHT_TILED: right edge tiled
 * @GDK_TOPLEVEL_STATE_RIGHT_RESIZABLE: right edge resizable
 * @GDK_TOPLEVEL_STATE_BOTTOM_TILED: bottom edge tiled
 * @GDK_TOPLEVEL_STATE_BOTTOM_RESIZABLE: bottom edge resizable
 * @GDK_TOPLEVEL_STATE_LEFT_TILED: left edge tiled
 * @GDK_TOPLEVEL_STATE_LEFT_RESIZABLE: left edge resizable
 * @GDK_TOPLEVEL_STATE_SUSPENDED: not visible to the user
 *
 * State flags of a toplevel surface (upstream GTK 4.24 values).
 *
 * Since: 4.0
 */
typedef enum {
	GDK_TOPLEVEL_STATE_MINIMIZED = 1 << 0,
	GDK_TOPLEVEL_STATE_MAXIMIZED = 1 << 1,
	GDK_TOPLEVEL_STATE_STICKY = 1 << 2,
	GDK_TOPLEVEL_STATE_FULLSCREEN = 1 << 3,
	GDK_TOPLEVEL_STATE_ABOVE = 1 << 4,
	GDK_TOPLEVEL_STATE_BELOW = 1 << 5,
	GDK_TOPLEVEL_STATE_FOCUSED = 1 << 6,
	GDK_TOPLEVEL_STATE_TILED = 1 << 7,
	GDK_TOPLEVEL_STATE_TOP_TILED = 1 << 8,
	GDK_TOPLEVEL_STATE_TOP_RESIZABLE = 1 << 9,
	GDK_TOPLEVEL_STATE_RIGHT_TILED = 1 << 10,
	GDK_TOPLEVEL_STATE_RIGHT_RESIZABLE = 1 << 11,
	GDK_TOPLEVEL_STATE_BOTTOM_TILED = 1 << 12,
	GDK_TOPLEVEL_STATE_BOTTOM_RESIZABLE = 1 << 13,
	GDK_TOPLEVEL_STATE_LEFT_TILED = 1 << 14,
	GDK_TOPLEVEL_STATE_LEFT_RESIZABLE = 1 << 15,
	GDK_TOPLEVEL_STATE_SUSPENDED = 1 << 16
} GdkToplevelState;

/**
 * GDK_TYPE_TOPLEVEL_STATE:
 *
 * Gets the #GType of #GdkToplevelState.
 *
 * Since: 4.24
 */
#define GDK_TYPE_TOPLEVEL_STATE (gdk_toplevel_state_get_type())
/**
 * gdk_toplevel_state_get_type:
 *
 * Returns the #GType identifier for #GdkToplevelState.
 *
 * Returns: the #GType of #GdkToplevelState
 *
 * Since: 4.24
 */
DTK_PUBLIC GType gdk_toplevel_state_get_type(void);

/**
 * GdkSurfaceEdge:
 * @GDK_SURFACE_EDGE_NORTH_WEST: the top left corner
 * @GDK_SURFACE_EDGE_NORTH: the top edge
 * @GDK_SURFACE_EDGE_NORTH_EAST: the top right corner
 * @GDK_SURFACE_EDGE_WEST: the left edge
 * @GDK_SURFACE_EDGE_EAST: the right edge
 * @GDK_SURFACE_EDGE_SOUTH_WEST: the lower left corner
 * @GDK_SURFACE_EDGE_SOUTH: the lower edge
 * @GDK_SURFACE_EDGE_SOUTH_EAST: the lower right corner
 *
 * Edge of a surface, used for interactive resize requests.
 *
 * Since: 4.0
 */
typedef enum {
	GDK_SURFACE_EDGE_NORTH_WEST,
	GDK_SURFACE_EDGE_NORTH,
	GDK_SURFACE_EDGE_NORTH_EAST,
	GDK_SURFACE_EDGE_WEST,
	GDK_SURFACE_EDGE_EAST,
	GDK_SURFACE_EDGE_SOUTH_WEST,
	GDK_SURFACE_EDGE_SOUTH,
	GDK_SURFACE_EDGE_SOUTH_EAST
} GdkSurfaceEdge;

/**
 * GdkScrollDirection:
 * @GDK_SCROLL_UP: up
 * @GDK_SCROLL_DOWN: down
 * @GDK_SCROLL_LEFT: left
 * @GDK_SCROLL_RIGHT: right
 *
 * Direction of a discrete scroll event.
 *
 * Since: 4.0
 */
typedef enum {
	GDK_SCROLL_UP,
	GDK_SCROLL_DOWN,
	GDK_SCROLL_LEFT,
	GDK_SCROLL_RIGHT,
	GDK_SCROLL_SMOOTH
} GdkScrollDirection;

/**
 * GdkScrollUnit:
 * @GDK_SCROLL_UNIT_WHEEL: scroll unit is a wheel click
 * @GDK_SCROLL_UNIT_FINGER: scroll by touch/finger movement
 * @GDK_SCROLL_UNIT_CONTINUOUS: continuous scrolling device
 *
 * Scroll unit of a scroll event.
 *
 * Since: 4.0
 */
typedef enum {
	GDK_SCROLL_UNIT_WHEEL,
	GDK_SCROLL_UNIT_FINGER,
	GDK_SCROLL_UNIT_CONTINUOUS
} GdkScrollUnit;

/**
 * GdkGravity:
 * @GDK_GRAVITY_NORTH_WEST: top left corner
 * @GDK_GRAVITY_NORTH: middle of top edge
 * @GDK_GRAVITY_NORTH_EAST: top right corner
 * @GDK_GRAVITY_WEST: middle of left edge
 * @GDK_GRAVITY_CENTER: center
 * @GDK_GRAVITY_EAST: middle of right edge
 * @GDK_GRAVITY_SOUTH_WEST: lower left corner
 * @GDK_GRAVITY_SOUTH: middle of lower edge
 * @GDK_GRAVITY_SOUTH_EAST: lower right corner
 * @GDK_GRAVITY_STATIC: top left corner of the surface itself
 *
 * Reference point used by #GdkPopupLayout.
 *
 * Since: 4.0
 */
typedef enum {
	GDK_GRAVITY_NORTH_WEST = 1,
	GDK_GRAVITY_NORTH,
	GDK_GRAVITY_NORTH_EAST,
	GDK_GRAVITY_WEST,
	GDK_GRAVITY_CENTER,
	GDK_GRAVITY_EAST,
	GDK_GRAVITY_SOUTH_WEST,
	GDK_GRAVITY_SOUTH,
	GDK_GRAVITY_SOUTH_EAST,
	GDK_GRAVITY_STATIC
} GdkGravity;

/**
 * GdkAnchorHints:
 * @GDK_ANCHOR_FLIP_X: allow flipping horizontally
 * @GDK_ANCHOR_FLIP_Y: allow flipping vertically
 * @GDK_ANCHOR_SLIDE_X: allow sliding horizontally
 * @GDK_ANCHOR_SLIDE_Y: allow sliding vertically
 * @GDK_ANCHOR_RESIZE_X: allow resizing horizontally
 * @GDK_ANCHOR_RESIZE_Y: allow resizing vertically
 * @GDK_ANCHOR_FLIP: flip on both axes
 * @GDK_ANCHOR_SLIDE: slide on both axes
 * @GDK_ANCHOR_RESIZE: resize on both axes
 *
 * Positioning hints for popup constraint adjustment.
 *
 * Since: 4.0
 */
typedef enum {
	GDK_ANCHOR_FLIP_X = 1 << 0,
	GDK_ANCHOR_FLIP_Y = 1 << 1,
	GDK_ANCHOR_SLIDE_X = 1 << 2,
	GDK_ANCHOR_SLIDE_Y = 1 << 3,
	GDK_ANCHOR_RESIZE_X = 1 << 4,
	GDK_ANCHOR_RESIZE_Y = 1 << 5,
	GDK_ANCHOR_FLIP = GDK_ANCHOR_FLIP_X | GDK_ANCHOR_FLIP_Y,
	GDK_ANCHOR_SLIDE = GDK_ANCHOR_SLIDE_X | GDK_ANCHOR_SLIDE_Y,
	GDK_ANCHOR_RESIZE = GDK_ANCHOR_RESIZE_X | GDK_ANCHOR_RESIZE_Y
} GdkAnchorHints;

/**
 * GdkMemoryFormat:
 * @GDK_MEMORY_B8G8R8A8_PREMULTIPLIED: 4 bytes; blue, green, red, alpha, premultiplied
 * @GDK_MEMORY_A8R8G8B8_PREMULTIPLIED: 4 bytes; alpha, red, green, blue, premultiplied
 * @GDK_MEMORY_R8G8B8A8_PREMULTIPLIED: 4 bytes; red, green, blue, alpha, premultiplied
 * @GDK_MEMORY_B8G8R8A8: 4 bytes; blue, green, red, alpha, straight
 * @GDK_MEMORY_A8R8G8B8: 4 bytes; alpha, red, green, blue, straight
 * @GDK_MEMORY_R8G8B8A8: 4 bytes; red, green, blue, alpha, straight
 * @GDK_MEMORY_A8B8G8R8: 4 bytes; alpha, blue, green, red, straight
 * @GDK_MEMORY_R8G8B8: 3 bytes; red, green, blue, opaque
 * @GDK_MEMORY_B8G8R8: 3 bytes; blue, green, red, opaque
 * @GDK_MEMORY_N_FORMATS: number of memory formats in this DTK subset
 *
 * Describes pixel layouts accepted by #GdkTexture constructors.
 *
 * DTK implements the first nine upstream GDK memory formats (matching the
 * upstream numeric ordering); later formats stay unsupported.
 *
 * Since: 4.24
 */
typedef enum {
	GDK_MEMORY_B8G8R8A8_PREMULTIPLIED,
	GDK_MEMORY_A8R8G8B8_PREMULTIPLIED,
	GDK_MEMORY_R8G8B8A8_PREMULTIPLIED,
	GDK_MEMORY_B8G8R8A8,
	GDK_MEMORY_A8R8G8B8,
	GDK_MEMORY_R8G8B8A8,
	GDK_MEMORY_A8B8G8R8,
	GDK_MEMORY_R8G8B8,
	GDK_MEMORY_B8G8R8,
	GDK_MEMORY_N_FORMATS
} GdkMemoryFormat;

/**
 * GdkDragAction:
 * @GDK_ACTION_NONE: No action.
 * @GDK_ACTION_COPY: Copy the data.
 * @GDK_ACTION_MOVE: Move the data, i.e. copy it then delete it from the source.
 * @GDK_ACTION_LINK: Add a link to the data.
 * @GDK_ACTION_ASK: Ask the user what to do with the data.
 *
 * Actions that can be performed during drag-and-drop.
 *
 * Since: 4.0
 */
typedef enum {
	GDK_ACTION_NONE = 0,
	GDK_ACTION_COPY = 1 << 0,
	GDK_ACTION_MOVE = 1 << 1,
	GDK_ACTION_LINK = 1 << 2,
	GDK_ACTION_ASK = 1 << 3
} GdkDragAction;

/**
 * GDK_ACTION_ALL:
 *
 * Defines all possible drag-and-drop actions.
 *
 * Since: 4.24
 */
#define GDK_ACTION_ALL (GDK_ACTION_COPY | GDK_ACTION_MOVE | GDK_ACTION_LINK)

/**
 * GdkDragCancelReason:
 * @GDK_DRAG_CANCEL_NO_TARGET: There is no suitable drop target.
 * @GDK_DRAG_CANCEL_USER_CANCELLED: Drag cancelled by the user.
 * @GDK_DRAG_CANCEL_ERROR: Unspecified error.
 *
 * Used in #GdkDrag to specify the reason of a cancelled drag operation.
 *
 * Since: 4.0
 */
typedef enum {
	GDK_DRAG_CANCEL_NO_TARGET,
	GDK_DRAG_CANCEL_USER_CANCELLED,
	GDK_DRAG_CANCEL_ERROR
} GdkDragCancelReason;

/**
 * GDK_TYPE_DRAG_ACTION:
 *
 * Gets the #GType of #GdkDragAction.
 *
 * Since: 4.24
 */
#define GDK_TYPE_DRAG_ACTION (gdk_drag_action_get_type())
/**
 * gdk_drag_action_get_type:
 *
 * Returns the #GType identifier for #GdkDragAction.
 *
 * Returns: the #GType of #GdkDragAction
 *
 * Since: 4.24
 */
DTK_PUBLIC GType gdk_drag_action_get_type(void);
/**
 * GDK_TYPE_DRAG_CANCEL_REASON:
 *
 * Gets the #GType of #GdkDragCancelReason.
 *
 * Since: 4.24
 */
#define GDK_TYPE_DRAG_CANCEL_REASON (gdk_drag_cancel_reason_get_type())
/**
 * gdk_drag_cancel_reason_get_type:
 *
 * Returns the #GType identifier for #GdkDragCancelReason.
 *
 * Returns: the #GType of #GdkDragCancelReason
 *
 * Since: 4.24
 */
DTK_PUBLIC GType gdk_drag_cancel_reason_get_type(void);

G_END_DECLS

#endif /* __GDK_ENUMS_H__ */
