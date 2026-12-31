/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK Wayland client transport (no libwayland dependency).
 *
 * Self-contained Wayland wire-protocol client over AF_UNIX + SCM_RIGHTS for
 * wl_compositor, wl_shm, wl_subcompositor, xdg_wm_base (toplevel/popup/
 * positioner), xdg-decoration, wl_seat, wl_output, wp_viewporter,
 * wp_fractional_scale_v1 and wl_data_device_manager.  Only libc is required;
 * libxkbcommon is used optionally for XKB keymap/state handling when
 * available at build time (DTK_WAYLAND_HAVE_XKBCOMMON).  The API is designed
 * to plug into a GDK Wayland backend: the display exposes a nonblocking fd
 * with prepare_read/read_events/dispatch_pending for GSource integration,
 * surfaces use shm double buffering and input is delivered through
 * DtwCallbacks.
 *
 * Protocol message definitions follow the public Wayland core protocol,
 * xdg-shell, xdg-decoration, viewporter, fractional-scale and cursor-shape
 * specifications (MIT); this is an independent implementation.
 */
#ifndef DTK_WAYLAND_H
#define DTK_WAYLAND_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * DTW_API:
 *
 * Visibility attribute applied to public DTK Wayland API declarations.
 *
 * Since: 0.1
 */
#define DTW_API __attribute__((visibility("default")))

/**
 * DTW_WAYLAND_VERSION_MAJOR:
 *
 * DTK Wayland library version component (MAJOR).
 *
 * Since: 0.1
 */
#define DTW_WAYLAND_VERSION_MAJOR 0
/**
 * DTW_WAYLAND_VERSION_MINOR:
 *
 * DTK Wayland library version component (MINOR).
 *
 * Since: 0.1
 */
#define DTW_WAYLAND_VERSION_MINOR 1
/**
 * DTW_WAYLAND_VERSION_STRING:
 *
 * DTK Wayland library version component (STRING).
 *
 * Since: 0.1
 */
#define DTW_WAYLAND_VERSION_STRING "0.1"

/**
 * SECTION:dtk-wayland
 * @title: DTK Wayland Client
 * @short_description: Self-contained Wayland client transport
 *
 * DTK Wayland implements a direct Wayland wire-protocol client over AF_UNIX with SCM_RIGHTS, requiring only libc and no libwayland or xkbcommon dependency. It supports wl_compositor/wl_surface with wl_shm double buffering, xdg_wm_base/xdg_surface/xdg_toplevel, wl_seat pointer/keyboard/touch input, wl_output, and nonblocking fd-based event loop helpers for integration with GDK or a GSource.
 */
/**
 * SECTION:dtk-wayland-protocol
 * @title: Wayland protocol constants
 * @short_description: Pixel formats, input codes and state flags
 *
 * Constants mirror values from the public Wayland core protocol, xdg-shell and Linux evdev/XKB specifications used by the DTK Wayland client.
 */
/* --- protocol constants ------------------------------------------- */

/* wl_shm formats (values from the Wayland core protocol) */
/**
 * DTW_FORMAT_XRGB8888:
 *
 * wl_shm pixel format identifier for XRGB8888 (value 1).
 *
 * Since: 0.1
 */
#define DTW_FORMAT_XRGB8888 1u
/**
 * DTW_FORMAT_ARGB8888:
 *
 * wl_shm pixel format identifier for ARGB8888 (value 0).
 *
 * Since: 0.1
 */
#define DTW_FORMAT_ARGB8888 0u

/* wl_seat capabilities */
/**
 * DTW_SEAT_CAPABILITY_POINTER:
 *
 * wl_seat capability flag for POINTER.
 *
 * Since: 0.1
 */
#define DTW_SEAT_CAPABILITY_POINTER  (1u << 0)
/**
 * DTW_SEAT_CAPABILITY_KEYBOARD:
 *
 * wl_seat capability flag for KEYBOARD.
 *
 * Since: 0.1
 */
#define DTW_SEAT_CAPABILITY_KEYBOARD (1u << 1)
/**
 * DTW_SEAT_CAPABILITY_TOUCH:
 *
 * wl_seat capability flag for TOUCH.
 *
 * Since: 0.1
 */
#define DTW_SEAT_CAPABILITY_TOUCH    (1u << 2)

/* xdg_toplevel resize edges (xdg-shell resize_edge enum values) */
/**
 * DtwResizeEdge:
 * @DTW_RESIZE_EDGE_NONE: no edge
 * @DTW_RESIZE_EDGE_TOP: top edge
 * @DTW_RESIZE_EDGE_BOTTOM: bottom edge
 * @DTW_RESIZE_EDGE_LEFT: left edge
 * @DTW_RESIZE_EDGE_TOP_LEFT: top-left corner
 * @DTW_RESIZE_EDGE_BOTTOM_LEFT: bottom-left corner
 * @DTW_RESIZE_EDGE_RIGHT: right edge
 * @DTW_RESIZE_EDGE_TOP_RIGHT: top-right corner
 * @DTW_RESIZE_EDGE_BOTTOM_RIGHT: bottom-right corner
 *
 * Edge values for interactive xdg_toplevel resizing, matching the
 * xdg-shell `resize_edge` enum values.
 *
 * Since: 0.3
 */
typedef enum {
	DTW_RESIZE_EDGE_NONE = 0,
	DTW_RESIZE_EDGE_TOP = 1,
	DTW_RESIZE_EDGE_BOTTOM = 2,
	DTW_RESIZE_EDGE_LEFT = 4,
	DTW_RESIZE_EDGE_TOP_LEFT = 5,
	DTW_RESIZE_EDGE_BOTTOM_LEFT = 6,
	DTW_RESIZE_EDGE_RIGHT = 8,
	DTW_RESIZE_EDGE_TOP_RIGHT = 9,
	DTW_RESIZE_EDGE_BOTTOM_RIGHT = 10
} DtwResizeEdge;

/* xdg_toplevel states, normalised from wl_array state values */
/**
 * DTW_STATE_MAXIMIZED:
 *
 * Normalized xdg_toplevel state flag for MAXIMIZED.
 *
 * Since: 0.1
 */
#define DTW_STATE_MAXIMIZED    (1u << 0)
/**
 * DTW_STATE_FULLSCREEN:
 *
 * Normalized xdg_toplevel state flag for FULLSCREEN.
 *
 * Since: 0.1
 */
#define DTW_STATE_FULLSCREEN   (1u << 1)
/**
 * DTW_STATE_RESIZING:
 *
 * Normalized xdg_toplevel state flag for RESIZING.
 *
 * Since: 0.1
 */
#define DTW_STATE_RESIZING     (1u << 2)
/**
 * DTW_STATE_ACTIVATED:
 *
 * Normalized xdg_toplevel state flag for ACTIVATED.
 *
 * Since: 0.1
 */
#define DTW_STATE_ACTIVATED    (1u << 3)
/**
 * DTW_STATE_TILED_LEFT:
 *
 * Normalized xdg_toplevel state flag for TILED LEFT.
 *
 * Since: 0.1
 */
#define DTW_STATE_TILED_LEFT   (1u << 4)
/**
 * DTW_STATE_TILED_RIGHT:
 *
 * Normalized xdg_toplevel state flag for TILED RIGHT.
 *
 * Since: 0.1
 */
#define DTW_STATE_TILED_RIGHT  (1u << 5)
/**
 * DTW_STATE_TILED_TOP:
 *
 * Normalized xdg_toplevel state flag for TILED TOP.
 *
 * Since: 0.1
 */
#define DTW_STATE_TILED_TOP    (1u << 6)
/**
 * DTW_STATE_TILED_BOTTOM:
 *
 * Normalized xdg_toplevel state flag for TILED BOTTOM.
 *
 * Since: 0.1
 */
#define DTW_STATE_TILED_BOTTOM (1u << 7)
/**
 * DTW_STATE_SUSPENDED:
 *
 * Normalized xdg_toplevel state flag for SUSPENDED.
 *
 * Since: 0.1
 */
#define DTW_STATE_SUSPENDED    (1u << 8)

/* pointer buttons (Linux evdev codes) */
/**
 * DTW_BTN_LEFT:
 *
 * Linux evdev button code for the LEFT mouse button.
 *
 * Since: 0.1
 */
#define DTW_BTN_LEFT   0x110u
/**
 * DTW_BTN_RIGHT:
 *
 * Linux evdev button code for the RIGHT mouse button.
 *
 * Since: 0.1
 */
#define DTW_BTN_RIGHT  0x111u
/**
 * DTW_BTN_MIDDLE:
 *
 * Linux evdev button code for the MIDDLE mouse button.
 *
 * Since: 0.1
 */
#define DTW_BTN_MIDDLE 0x112u
/**
 * DTW_BTN_SIDE:
 *
 * Linux evdev button code for the SIDE mouse button.
 *
 * Since: 0.1
 */
#define DTW_BTN_SIDE   0x113u
/**
 * DTW_BTN_EXTRA:
 *
 * Linux evdev button code for the EXTRA mouse button.
 *
 * Since: 0.1
 */
#define DTW_BTN_EXTRA  0x114u

/* button / key state */
/**
 * DTW_BUTTON_STATE_RELEASED:
 *
 * Pointer button state value for RELEASED.
 *
 * Since: 0.1
 */
#define DTW_BUTTON_STATE_RELEASED 0u
/**
 * DTW_BUTTON_STATE_PRESSED:
 *
 * Pointer button state value for PRESSED.
 *
 * Since: 0.1
 */
#define DTW_BUTTON_STATE_PRESSED  1u
/**
 * DTW_KEY_STATE_RELEASED:
 *
 * Keyboard key state value for RELEASED.
 *
 * Since: 0.1
 */
#define DTW_KEY_STATE_RELEASED    0u
/**
 * DTW_KEY_STATE_PRESSED:
 *
 * Keyboard key state value for PRESSED.
 *
 * Since: 0.1
 */
#define DTW_KEY_STATE_PRESSED     1u

/* pointer axes and axis sources */
/**
 * DTW_POINTER_AXIS_VERTICAL_SCROLL:
 *
 * Pointer axis identifier for VERTICAL SCROLL scroll.
 *
 * Since: 0.1
 */
#define DTW_POINTER_AXIS_VERTICAL_SCROLL   0u
/**
 * DTW_POINTER_AXIS_HORIZONTAL_SCROLL:
 *
 * Pointer axis identifier for HORIZONTAL SCROLL scroll.
 *
 * Since: 0.1
 */
#define DTW_POINTER_AXIS_HORIZONTAL_SCROLL 1u
/**
 * DTW_POINTER_AXIS_SOURCE_WHEEL:
 *
 * Pointer axis source value for WHEEL.
 *
 * Since: 0.1
 */
#define DTW_POINTER_AXIS_SOURCE_WHEEL       0u
/**
 * DTW_POINTER_AXIS_SOURCE_FINGER:
 *
 * Pointer axis source value for FINGER.
 *
 * Since: 0.1
 */
#define DTW_POINTER_AXIS_SOURCE_FINGER      1u
/**
 * DTW_POINTER_AXIS_SOURCE_CONTINUOUS:
 *
 * Pointer axis source value for CONTINUOUS.
 *
 * Since: 0.1
 */
#define DTW_POINTER_AXIS_SOURCE_CONTINUOUS  2u
/**
 * DTW_POINTER_AXIS_SOURCE_WHEEL_TILT:
 *
 * Pointer axis source value for WHEEL TILT.
 *
 * Since: 0.1
 */
#define DTW_POINTER_AXIS_SOURCE_WHEEL_TILT  3u

/* wl_keyboard modifiers (XKB mask bits) */
/**
 * DTW_MOD_SHIFT:
 *
 * XKB modifier mask bit for SHIFT.
 *
 * Since: 0.1
 */
#define DTW_MOD_SHIFT 0x01u
/**
 * DTW_MOD_CAPS:
 *
 * XKB modifier mask bit for CAPS.
 *
 * Since: 0.1
 */
#define DTW_MOD_CAPS  0x02u
/**
 * DTW_MOD_CTRL:
 *
 * XKB modifier mask bit for CTRL.
 *
 * Since: 0.1
 */
#define DTW_MOD_CTRL  0x04u
/**
 * DTW_MOD_ALT:
 *
 * XKB modifier mask bit for ALT.
 *
 * Since: 0.1
 */
#define DTW_MOD_ALT   0x08u
/**
 * DTW_MOD_NUM:
 *
 * XKB modifier mask bit for NUM.
 *
 * Since: 0.1
 */
#define DTW_MOD_NUM   0x10u
/**
 * DTW_MOD_LOGO:
 *
 * XKB modifier mask bit for LOGO.
 *
 * Since: 0.1
 */
#define DTW_MOD_LOGO  0x40u

/* XKB LED state bitmask (derived from the active keymap/state when
 * libxkbcommon is available). */
/**
 * DTW_LED_CAPS:
 *
 * LED state bit for Caps Lock.
 *
 * Since: 0.2
 */
#define DTW_LED_CAPS   (1u << 0)
/**
 * DTW_LED_NUM:
 *
 * LED state bit for Num Lock.
 *
 * Since: 0.2
 */
#define DTW_LED_NUM    (1u << 1)
/**
 * DTW_LED_SCROLL:
 *
 * LED state bit for Scroll Lock.
 *
 * Since: 0.2
 */
#define DTW_LED_SCROLL (1u << 2)

/* xdg_positioner anchor/gravity values (match the public xdg-shell enum). */
/**
 * DTW_POPUP_NONE:
 *
 * xdg_positioner anchor/gravity value for NONE.
 *
 * Since: 0.2
 */
#define DTW_POPUP_NONE 0u
/**
 * DTW_POPUP_TOP:
 *
 * xdg_positioner anchor/gravity value for TOP.
 *
 * Since: 0.2
 */
#define DTW_POPUP_TOP 1u
/**
 * DTW_POPUP_BOTTOM:
 *
 * xdg_positioner anchor/gravity value for BOTTOM.
 *
 * Since: 0.2
 */
#define DTW_POPUP_BOTTOM 2u
/**
 * DTW_POPUP_LEFT:
 *
 * xdg_positioner anchor/gravity value for LEFT.
 *
 * Since: 0.2
 */
#define DTW_POPUP_LEFT 3u
/**
 * DTW_POPUP_RIGHT:
 *
 * xdg_positioner anchor/gravity value for RIGHT.
 *
 * Since: 0.2
 */
#define DTW_POPUP_RIGHT 4u
/**
 * DTW_POPUP_TOP_LEFT:
 *
 * xdg_positioner anchor/gravity value for TOP_LEFT.
 *
 * Since: 0.2
 */
#define DTW_POPUP_TOP_LEFT 5u
/**
 * DTW_POPUP_BOTTOM_LEFT:
 *
 * xdg_positioner anchor/gravity value for BOTTOM_LEFT.
 *
 * Since: 0.2
 */
#define DTW_POPUP_BOTTOM_LEFT 6u
/**
 * DTW_POPUP_TOP_RIGHT:
 *
 * xdg_positioner anchor/gravity value for TOP_RIGHT.
 *
 * Since: 0.2
 */
#define DTW_POPUP_TOP_RIGHT 7u
/**
 * DTW_POPUP_BOTTOM_RIGHT:
 *
 * xdg_positioner anchor/gravity value for BOTTOM_RIGHT.
 *
 * Since: 0.2
 */
#define DTW_POPUP_BOTTOM_RIGHT 8u

/* xdg_positioner constraint adjustment bits. */
/**
 * DTW_POPUP_CONSTRAINT_NONE:
 *
 * No popup constraint adjustment.
 *
 * Since: 0.2
 */
#define DTW_POPUP_CONSTRAINT_NONE 0u
/**
 * DTW_POPUP_CONSTRAINT_SLIDE_X:
 *
 * Allow sliding the popup horizontally when constrained.
 *
 * Since: 0.2
 */
#define DTW_POPUP_CONSTRAINT_SLIDE_X (1u << 0)
/**
 * DTW_POPUP_CONSTRAINT_SLIDE_Y:
 *
 * Allow sliding the popup vertically when constrained.
 *
 * Since: 0.2
 */
#define DTW_POPUP_CONSTRAINT_SLIDE_Y (1u << 1)
/**
 * DTW_POPUP_CONSTRAINT_FLIP_X:
 *
 * Allow flipping the popup horizontally when constrained.
 *
 * Since: 0.2
 */
#define DTW_POPUP_CONSTRAINT_FLIP_X (1u << 2)
/**
 * DTW_POPUP_CONSTRAINT_FLIP_Y:
 *
 * Allow flipping the popup vertically when constrained.
 *
 * Since: 0.2
 */
#define DTW_POPUP_CONSTRAINT_FLIP_Y (1u << 3)
/**
 * DTW_POPUP_CONSTRAINT_RESIZE_X:
 *
 * Allow resizing the popup horizontally when constrained.
 *
 * Since: 0.2
 */
#define DTW_POPUP_CONSTRAINT_RESIZE_X (1u << 4)
/**
 * DTW_POPUP_CONSTRAINT_RESIZE_Y:
 *
 * Allow resizing the popup vertically when constrained.
 *
 * Since: 0.2
 */
#define DTW_POPUP_CONSTRAINT_RESIZE_Y (1u << 5)

/* wl_data_device_manager DND actions (version 3). */
/**
 * DTW_DND_ACTION_NONE:
 *
 * No drag-and-drop action.
 *
 * Since: 0.2
 */
#define DTW_DND_ACTION_NONE 0u
/**
 * DTW_DND_ACTION_COPY:
 *
 * Copy drag-and-drop action.
 *
 * Since: 0.2
 */
#define DTW_DND_ACTION_COPY (1u << 0)
/**
 * DTW_DND_ACTION_MOVE:
 *
 * Move drag-and-drop action.
 *
 * Since: 0.2
 */
#define DTW_DND_ACTION_MOVE (1u << 1)
/**
 * DTW_DND_ACTION_ASK:
 *
 * Ask drag-and-drop action.
 *
 * Since: 0.2
 */
#define DTW_DND_ACTION_ASK (1u << 2)

/* xdg-decoration modes. */
/**
 * DTW_DECORATION_CLIENT_SIDE:
 *
 * xdg-decoration client-side decoration mode.
 *
 * Since: 0.2
 */
#define DTW_DECORATION_CLIENT_SIDE 1u
/**
 * DTW_DECORATION_SERVER_SIDE:
 *
 * xdg-decoration server-side decoration mode.
 *
 * Since: 0.2
 */
#define DTW_DECORATION_SERVER_SIDE 2u

/* keysym values returned by dtw_keycode_to_keysym() / used as ASCII */
/**
 * DTW_KEY_Return:
 *
 * XKB keysym constant for the Return key.
 *
 * Since: 0.1
 */
#define DTW_KEY_Return    0xff0du
/**
 * DTW_KEY_Escape:
 *
 * XKB keysym constant for the Escape key.
 *
 * Since: 0.1
 */
#define DTW_KEY_Escape    0xff1bu
/**
 * DTW_KEY_BackSpace:
 *
 * XKB keysym constant for the BackSpace key.
 *
 * Since: 0.1
 */
#define DTW_KEY_BackSpace 0xff08u
/**
 * DTW_KEY_Tab:
 *
 * XKB keysym constant for the Tab key.
 *
 * Since: 0.1
 */
#define DTW_KEY_Tab       0xff09u
/**
 * DTW_KEY_Delete:
 *
 * XKB keysym constant for the Delete key.
 *
 * Since: 0.1
 */
#define DTW_KEY_Delete    0xffffu
/**
 * DTW_KEY_Home:
 *
 * XKB keysym constant for the Home key.
 *
 * Since: 0.1
 */
#define DTW_KEY_Home      0xff50u
/**
 * DTW_KEY_Left:
 *
 * XKB keysym constant for the Left key.
 *
 * Since: 0.1
 */
#define DTW_KEY_Left      0xff51u
/**
 * DTW_KEY_Up:
 *
 * XKB keysym constant for the Up key.
 *
 * Since: 0.1
 */
#define DTW_KEY_Up        0xff52u
/**
 * DTW_KEY_Right:
 *
 * XKB keysym constant for the Right key.
 *
 * Since: 0.1
 */
#define DTW_KEY_Right     0xff53u
/**
 * DTW_KEY_Down:
 *
 * XKB keysym constant for the Down key.
 *
 * Since: 0.1
 */
#define DTW_KEY_Down      0xff54u
/**
 * DTW_KEY_Page_Up:
 *
 * XKB keysym constant for the Page Up key.
 *
 * Since: 0.1
 */
#define DTW_KEY_Page_Up   0xff55u
/**
 * DTW_KEY_Page_Down:
 *
 * XKB keysym constant for the Page Down key.
 *
 * Since: 0.1
 */
#define DTW_KEY_Page_Down 0xff56u
/**
 * DTW_KEY_End:
 *
 * XKB keysym constant for the End key.
 *
 * Since: 0.1
 */
#define DTW_KEY_End       0xff57u
/**
 * DTW_KEY_Insert:
 *
 * XKB keysym constant for the Insert key.
 *
 * Since: 0.1
 */
#define DTW_KEY_Insert    0xff63u

/**
 * SECTION:dtk-wayland-types
 * @title: Wayland client types
 * @short_description: Display, surface and input callback structures
 *
 * DtwDisplay, DtwSurface and DtwOutput are opaque client objects. DtwDrawable, DtwRect, DtwSurfaceConfig, DtwErrorInfo and DtwCallbacks are public data structures.
 */
/* --- opaque types ------------------------------------------------- */

/**
 * DtwDisplay:
 *
 * Opaque Wayland display connection state.
 *
 * Since: 0.1
 */
typedef struct DtwDisplay DtwDisplay;
/**
 * DtwSurface:
 *
 * Opaque xdg_toplevel-backed Wayland surface state.
 *
 * Since: 0.1
 */
typedef struct DtwSurface DtwSurface;
/**
 * DtwOutput:
 *
 * Opaque Wayland output information.
 *
 * Since: 0.1
 */
typedef struct DtwOutput DtwOutput;
/**
 * DtwKeymap:
 *
 * Opaque XKB keymap/state object.  When libxkbcommon is available it wraps
 * an xkb_keymap and xkb_state; otherwise it provides a US-layout fallback.
 *
 * Since: 0.2
 */
typedef struct DtwKeymap DtwKeymap;

/**
 * DtwCursorImage:
 * @width: cursor bitmap width in pixels
 * @height: cursor bitmap height in pixels
 * @hotspot_x: horizontal hotspot in pixels
 * @hotspot_y: vertical hotspot in pixels
 * @pixels: (array length=width*height): native-endian 0xAARRGGBB pixels
 *
 * Describes an ARGB8888 cursor bitmap uploaded through wl_shm.
 *
 * Since: 0.2
 */
typedef struct DtwCursorImage {
	uint32_t width;
	uint32_t height;
	uint32_t hotspot_x;
	uint32_t hotspot_y;
	const uint8_t *pixels;
} DtwCursorImage;

/**
 * DtwPopupConfig:
 * @width: popup width in logical pixels
 * @height: popup height in logical pixels
 * @anchor_x: anchor rectangle x in parent coordinates
 * @anchor_y: anchor rectangle y in parent coordinates
 * @anchor_width: anchor rectangle width
 * @anchor_height: anchor rectangle height
 * @anchor: xdg_positioner anchor point (%DTW_POPUP_*)
 * @gravity: xdg_positioner gravity (%DTW_POPUP_*)
 * @offset_x: x offset from the anchor point
 * @offset_y: y offset from the anchor point
 * @constraint_adjustment: constraint adjustment bitmask
 * @reactive: whether the popup should be repositioned reactively
 * @parent_width: optional parent width for repositioning (0 to ignore)
 * @parent_height: optional parent height for repositioning (0 to ignore)
 * @parent_configure: optional parent configure serial for repositioning
 *
 * Describes an xdg_popup positioner configuration.
 *
 * Since: 0.2
 */
typedef struct DtwPopupConfig {
	uint32_t width;
	uint32_t height;
	int32_t anchor_x;
	int32_t anchor_y;
	uint32_t anchor_width;
	uint32_t anchor_height;
	uint32_t anchor;
	uint32_t gravity;
	int32_t offset_x;
	int32_t offset_y;
	uint32_t constraint_adjustment;
	bool reactive;
	int32_t parent_width;
	int32_t parent_height;
	uint32_t parent_configure;
} DtwPopupConfig;

/* A mapped shm pixel buffer for the next frame.  Pixel layout is native
 * little-endian 0xAARRGGBB (XRGB8888 ignores the top byte). */
/**
 * DtwDrawable:
 * @data: the mapped shm pixel buffer (native-endian 0xAARRGGBB or XRGB8888)
 * @width: the drawable width in pixels
 * @height: the drawable height in pixels
 * @stride: the row stride in bytes
 * @format: the wl_shm pixel format
 *
 * The #DtwDrawable structure describes a mapped shm pixel buffer for one frame.
 */
typedef struct DtwDrawable {
	uint8_t *data;
	uint32_t width;
	uint32_t height;
	uint32_t stride;
	uint32_t format;
} DtwDrawable;

/**
 * DtwRect:
 * @x: the horizontal rectangle origin
 * @y: the vertical rectangle origin
 * @width: the rectangle width in pixels
 * @height: the rectangle height in pixels
 *
 * The #DtwRect structure describes a damage rectangle in surface pixels.
 */
typedef struct DtwRect {
	int32_t x;
	int32_t y;
	int32_t width;
	int32_t height;
} DtwRect;

/**
 * DtwSurfaceConfig:
 * @title: the window title string
 * @app_id: the application ID string
 * @width: the initial surface width in pixels
 * @height: the initial surface height in pixels
 * @alpha: whether the surface uses ARGB8888 with alpha
 * @server_decorations: whether server-side xdg-decoration is preferred
 *
 * The #DtwSurfaceConfig structure holds the initial configuration for a new surface.
 */
typedef struct DtwSurfaceConfig {
	const char *title;
	const char *app_id;
	uint32_t width;
	uint32_t height;
	bool alpha; /* true: ARGB8888, false: XRGB8888 */
	bool server_decorations; /* prefer xdg-decoration server-side if available */
} DtwSurfaceConfig;

/* Filled in by wl_display.error. */
/**
 * DtwErrorInfo:
 * @object_id: the Wayland object ID that caused the error
 * @code: the numeric error code
 * @interface: the Wayland interface name
 * @message: the human-readable error message
 *
 * The #DtwErrorInfo structure holds details of a wl_display.error event.
 */
typedef struct DtwErrorInfo {
	uint32_t object_id;
	uint32_t code;
	char interface[64];
	char message[256];
} DtwErrorInfo;

/* All callbacks are optional and are invoked from dispatch functions.
 * Callbacks must not call dtw_display_disconnect(); destroying surfaces in a
 * callback is allowed.  Pointers passed to callbacks are only valid for the
 * duration of the call. */
/**
 * DtwCallbacks:
 * @surface_configure: callback invoked when the surface is configured or resized
 * @surface_close: callback invoked when the compositor requests a close
 * @surface_frame: callback invoked when a frame has been presented
 * @surface_buffer_release: callback invoked when a buffer is released by the compositor
 * @surface_enter: callback invoked when the surface enters an output
 * @surface_leave: callback invoked when the surface leaves an output
 * @seat_capabilities: callback invoked when seat capabilities change
 * @seat_name: callback invoked when the seat name is received
 * @pointer_enter: callback invoked when the pointer enters the surface
 * @pointer_leave: callback invoked when the pointer leaves the surface
 * @pointer_motion: callback invoked on pointer motion
 * @pointer_button: callback invoked on pointer button events
 * @pointer_axis: callback invoked on pointer axis events
 * @pointer_frame: callback invoked at the end of a pointer event group
 * @pointer_axis_source: callback invoked with the pointer axis source
 * @pointer_axis_stop: callback invoked when an axis scroll stops
 * @pointer_axis_discrete: callback invoked for discrete axis steps
 * @keyboard_keymap: callback invoked when a keyboard keymap fd is received
 * @keyboard_enter: callback invoked when the keyboard focus enters the surface
 * @keyboard_leave: callback invoked when the keyboard focus leaves the surface
 * @keyboard_key: callback invoked on keyboard key events
 * @keyboard_modifiers: callback invoked when keyboard modifiers change
 * @keyboard_repeat_info: callback invoked with keyboard repeat settings
 * @touch_down: callback invoked when a touch point starts
 * @touch_up: callback invoked when a touch point ends
 * @touch_motion: callback invoked on touch motion
 * @touch_frame: callback invoked at the end of a touch event group
 * @touch_cancel: callback invoked when touch events are cancelled
 * @pointer_axis_value120: callback invoked for high-resolution axis steps
 * @popup_configure: callback invoked with the configured popup geometry
 * @popup_done: callback invoked when a popup is dismissed
 * @popup_repositioned: callback invoked when a reposition request completes
 * @surface_preferred_scale: callback invoked with preferred scale in 120ths
 * @surface_decoration: callback invoked when the effective xdg-decoration mode arrives
 * @output_added: callback invoked when an output info set is complete
 * @output_changed: callback invoked when an output changes
 * @output_removed: callback invoked before an output is removed
 * @seat_removed: callback invoked when the bound seat is removed
 * @data_offer: callback invoked when a data offer object is created
 * @data_offer_mime: callback invoked for a MIME type advertised by an offer
 * @data_selection: callback invoked when the clipboard selection changes
 * @data_enter: callback invoked when a drag enters a surface
 * @data_leave: callback invoked when a drag leaves a surface
 * @data_motion: callback invoked on drag motion
 * @data_drop: callback invoked when data is dropped on a surface
 * @data_source_target: callback invoked when the drop target changes
 * @data_source_send: callback invoked requesting data on an owned source
 * @data_source_cancelled: callback invoked when an owned source is cancelled
 * @data_source_drop_performed: callback invoked when a drag drop is performed
 * @data_source_dnd_finished: callback invoked when a drag finishes
 *
 * The #DtwCallbacks structure holds optional callbacks invoked during event dispatch. All pointers passed to callbacks are only valid for the duration of the call.
 */
typedef struct DtwCallbacks {
	/* toplevel surface */
	void (*surface_configure)(void *user_data, DtwSurface *surface,
				  uint32_t width, uint32_t height, uint32_t states);
	void (*surface_close)(void *user_data, DtwSurface *surface);
	void (*surface_frame)(void *user_data, DtwSurface *surface, uint32_t time_ms);
	void (*surface_buffer_release)(void *user_data, DtwSurface *surface);
	void (*surface_enter)(void *user_data, DtwSurface *surface, DtwOutput *output);
	void (*surface_leave)(void *user_data, DtwSurface *surface, DtwOutput *output);

	/* wl_seat */
	void (*seat_capabilities)(void *user_data, uint32_t capabilities);
	void (*seat_name)(void *user_data, const char *name);

	/* wl_pointer */
	void (*pointer_enter)(void *user_data, DtwSurface *surface, uint32_t serial,
			      uint32_t time_ms, double x, double y);
	void (*pointer_leave)(void *user_data, DtwSurface *surface, uint32_t serial,
			      uint32_t time_ms);
	void (*pointer_motion)(void *user_data, DtwSurface *surface, uint32_t time_ms,
			       double x, double y);
	void (*pointer_button)(void *user_data, DtwSurface *surface, uint32_t serial,
			       uint32_t time_ms, uint32_t button, uint32_t state);
	void (*pointer_axis)(void *user_data, DtwSurface *surface, uint32_t time_ms,
			     uint32_t axis, double value);
	void (*pointer_frame)(void *user_data, DtwSurface *surface);
	void (*pointer_axis_source)(void *user_data, DtwSurface *surface, uint32_t source);
	void (*pointer_axis_stop)(void *user_data, DtwSurface *surface, uint32_t time_ms,
				  uint32_t axis);
	void (*pointer_axis_discrete)(void *user_data, DtwSurface *surface, uint32_t axis,
				      int32_t discrete);

	/* wl_keyboard */
	void (*keyboard_keymap)(void *user_data, uint32_t format, int fd, uint32_t size);
	void (*keyboard_enter)(void *user_data, DtwSurface *surface, uint32_t serial,
			       const uint32_t *keys, size_t nkeys);
	void (*keyboard_leave)(void *user_data, DtwSurface *surface, uint32_t serial);
	void (*keyboard_key)(void *user_data, DtwSurface *surface, uint32_t serial,
			     uint32_t time_ms, uint32_t keycode, uint32_t state);
	void (*keyboard_modifiers)(void *user_data, DtwSurface *surface, uint32_t serial,
				   uint32_t depressed, uint32_t latched,
				   uint32_t locked, uint32_t group);
	void (*keyboard_repeat_info)(void *user_data, int32_t rate, int32_t delay);

	/* wl_touch */
	void (*touch_down)(void *user_data, DtwSurface *surface, uint32_t serial,
			   uint32_t time_ms, int32_t id, double x, double y);
	void (*touch_up)(void *user_data, DtwSurface *surface, uint32_t serial,
			 uint32_t time_ms, int32_t id);
	void (*touch_motion)(void *user_data, DtwSurface *surface, uint32_t time_ms,
			     int32_t id, double x, double y);
	void (*touch_frame)(void *user_data);
	void (*touch_cancel)(void *user_data);

	/* extended pointer/input (since 0.2) */
	void (*pointer_axis_value120)(void *user_data, DtwSurface *surface,
				      uint32_t axis, int32_t value120);

	/* popups and fractional scale (since 0.2) */
	void (*popup_configure)(void *user_data, DtwSurface *surface, int32_t x,
				int32_t y, uint32_t width, uint32_t height);
	void (*popup_done)(void *user_data, DtwSurface *surface);
	void (*popup_repositioned)(void *user_data, DtwSurface *surface, uint32_t token);
	void (*surface_preferred_scale)(void *user_data, DtwSurface *surface,
					uint32_t scale120);
	void (*surface_decoration)(void *user_data, DtwSurface *surface, uint32_t mode);

	/* outputs and seats (since 0.2) */
	void (*output_added)(void *user_data, DtwOutput *output);
	void (*output_changed)(void *user_data, DtwOutput *output);
	void (*output_removed)(void *user_data, DtwOutput *output);
	void (*seat_removed)(void *user_data);

	/* data device / clipboard / DnD (since 0.2) */
	void (*data_offer)(void *user_data, uint32_t offer_id);
	void (*data_offer_mime)(void *user_data, uint32_t offer_id, const char *mime_type);
	void (*data_selection)(void *user_data, uint32_t offer_id);
	void (*data_enter)(void *user_data, DtwSurface *surface, uint32_t serial,
			   double x, double y, uint32_t offer_id);
	void (*data_leave)(void *user_data, DtwSurface *surface);
	void (*data_motion)(void *user_data, DtwSurface *surface, uint32_t time_ms,
			    double x, double y);
	void (*data_drop)(void *user_data, DtwSurface *surface);
	void (*data_source_target)(void *user_data, uint32_t source_id,
				   const char *mime_type);
	void (*data_source_send)(void *user_data, uint32_t source_id,
				 const char *mime_type, int fd);
	void (*data_source_cancelled)(void *user_data, uint32_t source_id);
	void (*data_source_drop_performed)(void *user_data, uint32_t source_id);
	void (*data_source_dnd_finished)(void *user_data, uint32_t source_id);
} DtwCallbacks;

/**
 * SECTION:dtk-wayland-display
 * @title: Wayland display connection
 * @short_description: Connecting to a compositor and driving the event loop
 *
 * The display API connects directly to a Wayland compositor over AF_UNIX with SCM_RIGHTS, provides blocking and nonblocking dispatch, and exposes fd-based prepare/read/dispatch helpers for integration with a GSource or poll loop.
 */
/* --- display ------------------------------------------------------ */

/* Connect to a Wayland compositor.
 * name == NULL: adopt $WAYLAND_SOCKET fd if set, otherwise use
 *   $WAYLAND_DISPLAY (default "wayland-0").
 * name != NULL: absolute path or a socket name relative to $XDG_RUNTIME_DIR.
 * Performs the registry roundtrip and binds wl_compositor, wl_shm,
 * xdg_wm_base, wl_seat and wl_output.  On failure returns NULL and fills
 * errbuf (if non-NULL). */
/**
 * dtw_display_connect:
 * @name: (nullable): socket name or path; if %NULL, uses $WAYLAND_SOCKET or $WAYLAND_DISPLAY (default "wayland-0").
 * @errbuf: (out) (array length=errlen) (nullable): buffer receiving a human-readable error message, or %NULL.
 * @errlen: size of @errbuf in bytes.
 *
 * Connects to a Wayland compositor and binds the required globals.
 *
 * Performs the initial registry roundtrip and binds wl_compositor, wl_shm, xdg_wm_base, wl_seat and wl_output. The connection uses AF_UNIX with SCM_RIGHTS and requires no libwayland dependency.
 *
 * Returns: (transfer full) (nullable): a new #DtwDisplay, or %NULL on failure.
 *
 * Since: 0.1
 */
DTW_API DtwDisplay *dtw_display_connect(const char *name, char *errbuf, size_t errlen);
/**
 * dtw_display_connect_begin:
 * @name: (nullable): socket name or path; same meaning as dtw_display_connect().
 * @errbuf: (out) (array length=errlen) (nullable): error buffer.
 * @errlen: size of @errbuf in bytes.
 *
 * Starts a nonblocking connection handshake.  The returned display has the
 * registry request queued but has not completed its roundtrips; call
 * dtw_display_connect_step() from the event loop until it returns 1.
 *
 * Returns: (transfer full) (nullable): a partially connected #DtwDisplay.
 *
 * Since: 0.3
 */
DTW_API DtwDisplay *dtw_display_connect_begin(const char *name, char *errbuf, size_t errlen);
/**
 * dtw_display_connect_step:
 * @display: a #DtwDisplay created by dtw_display_connect_begin().
 * @need_write: (out) (nullable): set to %TRUE when the socket needs POLLOUT.
 *
 * Advances a nonblocking connection handshake without blocking.
 *
 * Returns: 1 when connected and globals are validated, 0 when more I/O is
 * needed (poll the display fd for POLLIN and, when @need_write is set,
 * POLLOUT), or -1 on failure (error available via
 * dtw_display_get_error_message()).
 *
 * Since: 0.3
 */
DTW_API int dtw_display_connect_step(DtwDisplay *display, bool *need_write);
/**
 * dtw_display_disconnect:
 * @display: a #DtwDisplay.
 *
 * Disconnects from the compositor and frees @display.
 *
 * Destroyed surfaces and buffers still in flight are cleaned up.
 *
 * Since: 0.1
 */
DTW_API void dtw_display_disconnect(DtwDisplay *display);

/* Nonblocking AF_UNIX fd of the display connection. */
/**
 * dtw_display_get_fd:
 * @display: (transfer none): a #DtwDisplay.
 *
 * Returns the nonblocking AF_UNIX file descriptor of @display.
 *
 * Returns: the display socket file descriptor, or -1 if invalid.
 *
 * Since: 0.1
 */
DTW_API int dtw_display_get_fd(const DtwDisplay *display);
/**
 * dtw_display_get_socket_name:
 * @display: (transfer none): a #DtwDisplay.
 *
 * Returns the socket name or path used by @display.
 *
 * Returns: (transfer none) (nullable): the socket name, or %NULL.
 *
 * Since: 0.1
 */
DTW_API const char *dtw_display_get_socket_name(const DtwDisplay *display);

/**
 * dtw_display_set_callbacks:
 * @display: a #DtwDisplay.
 * @callbacks: (nullable): callback table, or %NULL to clear all callbacks.
 * @user_data: (nullable): user data passed as the first argument to every callback.
 *
 * Sets the callback table and user data used for incoming events.
 *
 * The callback table is copied; @callbacks need not remain valid after this call.
 *
 * Since: 0.1
 */
DTW_API void dtw_display_set_callbacks(DtwDisplay *display,
					const DtwCallbacks *callbacks,
					void *user_data);

/* Protocol error (wl_display.error) details, or NULL if none occurred. */
/**
 * dtw_display_get_error:
 * @display: (transfer none): a #DtwDisplay.
 *
 * Returns details of the last wl_display.error protocol event.
 *
 * Returns: (transfer none) (nullable): a #DtwErrorInfo owned by @display, or %NULL.
 *
 * Since: 0.1
 */
DTW_API const DtwErrorInfo *dtw_display_get_error(const DtwDisplay *display);
/* Human readable description of the last protocol/socket error, or NULL. */
/**
 * dtw_display_get_error_message:
 * @display: (transfer none): a #DtwDisplay.
 *
 * Returns a human-readable description of the last error.
 *
 * Returns: (transfer none) (nullable): an error string owned by @display, or %NULL.
 *
 * Since: 0.1
 */
DTW_API const char *dtw_display_get_error_message(const DtwDisplay *display);

/* Flush queued requests.  Returns 0 if all bytes were written, or -1 with
 * errno == EAGAIN when the socket would block (call again after POLLOUT),
 * or -1 with a fatal error. */
/**
 * dtw_display_flush:
 * @display: a #DtwDisplay.
 *
 * Flushes queued Wayland requests to the compositor.
 *
 * Returns: 0 if all bytes were written, or -1 with errno set (EAGAIN if the socket would block).
 *
 * Since: 0.1
 */
DTW_API int dtw_display_flush(DtwDisplay *display);

/* Blocking dispatch (flush + wait for at least one event).  Returns the
 * number of events dispatched (> 0) or -1 on error. */
/**
 * dtw_display_dispatch:
 * @display: a #DtwDisplay.
 *
 * Flushes requests and blocks until at least one event is dispatched.
 *
 * Returns: the number of events dispatched, or -1 on error.
 *
 * Since: 0.1
 */
DTW_API int dtw_display_dispatch(DtwDisplay *display);
/* Dispatch events already buffered in memory without reading the socket.
 * Returns the number dispatched (0 if none) or -1 on error. */
/**
 * dtw_display_dispatch_pending:
 * @display: a #DtwDisplay.
 *
 * Dispatches events already buffered in memory without reading from the socket.
 *
 * Returns: the number of events dispatched, or -1 on error.
 *
 * Since: 0.1
 */
DTW_API int dtw_display_dispatch_pending(DtwDisplay *display);

/* libwayland-style nonblocking event loop integration:
 *   prepare_read() -> 1 if events are already pending (call
 *     dispatch_pending() instead of polling); 0 if the caller may poll the
 *     display fd (POLLIN); -1 on error.
 *   After poll reports POLLIN, call read_events() (nonblocking recvmsg;
 *     returns 0 on success, -1 on error) then dispatch_pending().
 *   If poll did not report readable, call cancel_read().
 * Do not call these from inside a callback.  Single-threaded use only. */
/**
 * dtw_display_prepare_read:
 * @display: a #DtwDisplay.
 *
 * Prepares @display for nonblocking polling and reading.
 *
 * When 1 is returned, call dtw_display_dispatch_pending() instead of polling. Do not call this from inside a callback; single-threaded use only.
 *
 * Returns: 1 if events are already pending, 0 if the caller may poll the display fd, or -1 on error.
 *
 * Since: 0.1
 */
DTW_API int dtw_display_prepare_read(DtwDisplay *display);
/**
 * dtw_display_read_events:
 * @display: a #DtwDisplay.
 *
 * Reads available events from the display socket after POLLIN.
 *
 * Uses nonblocking recvmsg and SCM_RIGHTS for file descriptors. Follow with dtw_display_dispatch_pending().
 *
 * Returns: 0 on success, or -1 on error.
 *
 * Since: 0.1
 */
DTW_API int dtw_display_read_events(DtwDisplay *display);
/**
 * dtw_display_cancel_read:
 * @display: a #DtwDisplay.
 *
 * Cancels a read preparation when poll did not report the display fd readable.
 *
 * Since: 0.1
 */
DTW_API void dtw_display_cancel_read(DtwDisplay *display);

/* Queue wl_display.sync (0 or -1 with errno == EBUSY if one is already
 * pending).  dtw_display_roundtrip() queues a sync if none is pending and
 * blocks until it completes, dispatching all intermediate events.
 * Returns 0 or -1. */
/**
 * dtw_display_sync:
 * @display: a #DtwDisplay.
 *
 * Queues a wl_display.sync request.
 *
 * Returns: 0 on success, or -1 with errno set (EBUSY if a sync is already pending).
 *
 * Since: 0.1
 */
DTW_API int dtw_display_sync(DtwDisplay *display);
/**
 * dtw_display_roundtrip:
 * @display: a #DtwDisplay.
 *
 * Queues a sync if needed and blocks until the compositor processes pending requests.
 *
 * All intermediate events are dispatched before returning.
 *
 * Returns: 0 on success, or -1 on error.
 *
 * Since: 0.1
 */
DTW_API int dtw_display_roundtrip(DtwDisplay *display);

/* Seat / output information.  Only the first advertised seat is bound. */
/**
 * dtw_display_has_seat:
 * @display: (transfer none): a #DtwDisplay.
 *
 * Checks whether a wl_seat has been advertised and bound.
 *
 * Returns: %TRUE if a seat is available.
 *
 * Since: 0.1
 */
DTW_API bool dtw_display_has_seat(const DtwDisplay *display);
/**
 * dtw_display_get_seat_name:
 * @display: (transfer none): a #DtwDisplay.
 *
 * Returns the name of the bound wl_seat.
 *
 * Returns: (transfer none) (nullable): the seat name, or %NULL if no seat is bound.
 *
 * Since: 0.1
 */
DTW_API const char *dtw_display_get_seat_name(const DtwDisplay *display);
/**
 * dtw_display_get_seat_capabilities:
 * @display: (transfer none): a #DtwDisplay.
 *
 * Returns the capabilities bitmask of the bound wl_seat.
 *
 * Returns: a combination of %DTW_SEAT_CAPABILITY_POINTER, %DTW_SEAT_CAPABILITY_KEYBOARD and %DTW_SEAT_CAPABILITY_TOUCH.
 *
 * Since: 0.1
 */
DTW_API uint32_t dtw_display_get_seat_capabilities(const DtwDisplay *display);
/**
 * dtw_display_get_output_count:
 * @display: (transfer none): a #DtwDisplay.
 *
 * Returns the number of advertised wl_output globals.
 *
 * Returns: the number of outputs.
 *
 * Since: 0.1
 */
DTW_API size_t dtw_display_get_output_count(const DtwDisplay *display);
/**
 * dtw_display_get_output:
 * @display: (transfer none): a #DtwDisplay.
 * @index: the zero-based output index.
 *
 * Returns the output at @index.
 *
 * Returns: (transfer none) (nullable): a #DtwOutput owned by @display, or %NULL.
 *
 * Since: 0.1
 */
DTW_API DtwOutput *dtw_display_get_output(const DtwDisplay *display, size_t index);
/**
 * dtw_output_get_width:
 * @output: (transfer none): a #DtwOutput.
 *
 * Returns the current width of @output in logical pixels.
 *
 * Returns: the output width.
 *
 * Since: 0.1
 */
DTW_API int32_t dtw_output_get_width(const DtwOutput *output);
/**
 * dtw_output_get_height:
 * @output: (transfer none): a #DtwOutput.
 *
 * Returns the current height of @output in logical pixels.
 *
 * Returns: the output height.
 *
 * Since: 0.1
 */
DTW_API int32_t dtw_output_get_height(const DtwOutput *output);
/**
 * dtw_output_get_scale:
 * @output: (transfer none): a #DtwOutput.
 *
 * Returns the integer scale factor of @output.
 *
 * Returns: the output scale factor.
 *
 * Since: 0.1
 */
DTW_API int32_t dtw_output_get_scale(const DtwOutput *output);

/**
 * SECTION:dtk-wayland-surface
 * @title: Wayland toplevel surfaces
 * @short_description: Creating xdg_toplevel windows and presenting frames
 *
 * A DtwSurface wraps a wl_surface and xdg_toplevel. Painting uses double-buffered wl_shm buffers obtained with dtw_surface_begin_paint() and presented with dtw_surface_present() after the initial configure event.
 */
/* --- toplevel surface -------------------------------------------- */

/* Create an xdg_toplevel backed by a wl_surface.  Requests are queued; call
 * flush/dispatch/roundtrip to drive them.  The initial wl_surface.commit is
 * issued here to request the first xdg_surface.configure.  Painting must wait
 * until dtw_surface_is_configured() becomes true. */
/**
 * dtw_surface_new:
 * @display: a #DtwDisplay.
 * @config: the initial surface configuration.
 * @errbuf: (out) (array length=errlen) (nullable): buffer receiving an error message, or %NULL.
 * @errlen: size of @errbuf in bytes.
 *
 * Creates an xdg_toplevel-backed surface on @display.
 *
 * The initial wl_surface.commit is issued here to request the first xdg_surface.configure. Painting must wait until dtw_surface_is_configured() becomes %TRUE.
 *
 * Returns: (transfer full) (nullable): a new #DtwSurface, or %NULL on failure.
 *
 * Since: 0.1
 */
DTW_API DtwSurface *dtw_surface_new(DtwDisplay *display,
				    const DtwSurfaceConfig *config,
				    char *errbuf, size_t errlen);
/* Destroys the surface and its xdg_toplevel/xdg_surface objects and queues
 * the destroy requests.  Buffers still in flight are released later (or on
 * display disconnect).  Flush/roundtrip afterwards if the compositor should
 * see the destroy requests before disconnect. */
/**
 * dtw_surface_destroy:
 * @surface: a #DtwSurface.
 *
 * Destroys @surface and queues destroy requests for its xdg and wl objects.
 *
 * Buffers still in flight are released later or on display disconnect. Call dtw_display_flush() or roundtrip afterward if the compositor should see the destroys before disconnect.
 *
 * Since: 0.1
 */
DTW_API void dtw_surface_destroy(DtwSurface *surface);

/**
 * dtw_surface_get_display:
 * @surface: (transfer none): a #DtwSurface.
 *
 * Returns the #DtwDisplay that owns @surface.
 *
 * Returns: (transfer none): the owning #DtwDisplay.
 *
 * Since: 0.1
 */
DTW_API DtwDisplay *dtw_surface_get_display(const DtwSurface *surface);
/**
 * dtw_surface_get_width:
 * @surface: (transfer none): a #DtwSurface.
 *
 * Returns the configured width of @surface.
 *
 * Returns: the surface width in pixels.
 *
 * Since: 0.1
 */
DTW_API uint32_t dtw_surface_get_width(const DtwSurface *surface);
/**
 * dtw_surface_get_height:
 * @surface: (transfer none): a #DtwSurface.
 *
 * Returns the configured height of @surface.
 *
 * Returns: the surface height in pixels.
 *
 * Since: 0.1
 */
DTW_API uint32_t dtw_surface_get_height(const DtwSurface *surface);
/**
 * dtw_surface_get_states:
 * @surface: (transfer none): a #DtwSurface.
 *
 * Returns the current normalized xdg_toplevel states of @surface.
 *
 * Returns: a bitmask of DTW_STATE_* values.
 *
 * Since: 0.1
 */
DTW_API uint32_t dtw_surface_get_states(const DtwSurface *surface);
/**
 * dtw_surface_is_configured:
 * @surface: (transfer none): a #DtwSurface.
 *
 * Checks whether @surface has received its initial configure event.
 *
 * Returns: %TRUE if the surface is configured and ready for painting.
 *
 * Since: 0.1
 */
DTW_API bool dtw_surface_is_configured(const DtwSurface *surface);
/**
 * dtw_surface_is_closed:
 * @surface: (transfer none): a #DtwSurface.
 *
 * Checks whether the compositor requested @surface to close.
 *
 * Returns: %TRUE if the surface was closed.
 *
 * Since: 0.1
 */
DTW_API bool dtw_surface_is_closed(const DtwSurface *surface);
/**
 * dtw_surface_is_maximized:
 * @surface: (transfer none): a #DtwSurface.
 *
 * Checks whether @surface is maximized.
 *
 * Returns: %TRUE if %DTW_STATE_MAXIMIZED is set.
 *
 * Since: 0.1
 */
DTW_API bool dtw_surface_is_maximized(const DtwSurface *surface);
/**
 * dtw_surface_is_fullscreen:
 * @surface: (transfer none): a #DtwSurface.
 *
 * Checks whether @surface is fullscreen.
 *
 * Returns: %TRUE if %DTW_STATE_FULLSCREEN is set.
 *
 * Since: 0.1
 */
DTW_API bool dtw_surface_is_fullscreen(const DtwSurface *surface);
/**
 * dtw_surface_is_activated:
 * @surface: (transfer none): a #DtwSurface.
 *
 * Checks whether @surface is activated (focused).
 *
 * Returns: %TRUE if %DTW_STATE_ACTIVATED is set.
 *
 * Since: 0.1
 */
DTW_API bool dtw_surface_is_activated(const DtwSurface *surface);

/**
 * dtw_surface_set_title:
 * @surface: a #DtwSurface.
 * @title: (nullable): the new title, or %NULL.
 *
 * Sets the xdg_toplevel title of @surface.
 *
 * Since: 0.1
 */
DTW_API void dtw_surface_set_title(DtwSurface *surface, const char *title);
/**
 * dtw_surface_set_app_id:
 * @surface: a #DtwSurface.
 * @app_id: (nullable): the application ID, or %NULL.
 *
 * Sets the xdg_toplevel application ID of @surface.
 *
 * Since: 0.1
 */
DTW_API void dtw_surface_set_app_id(DtwSurface *surface, const char *app_id);
/**
 * dtw_surface_set_min_size:
 * @surface: a #DtwSurface.
 * @width: minimum width in pixels.
 * @height: minimum height in pixels.
 *
 * Sets the minimum size of @surface.
 *
 * Since: 0.1
 */
DTW_API void dtw_surface_set_min_size(DtwSurface *surface, int32_t width, int32_t height);
/**
 * dtw_surface_set_max_size:
 * @surface: a #DtwSurface.
 * @width: maximum width in pixels.
 * @height: maximum height in pixels.
 *
 * Sets the maximum size of @surface.
 *
 * Since: 0.1
 */
DTW_API void dtw_surface_set_max_size(DtwSurface *surface, int32_t width, int32_t height);
/**
 * dtw_surface_set_maximized:
 * @surface: a #DtwSurface.
 * @maximized: whether to maximize the surface.
 *
 * Requests that @surface be maximized or unmaximized.
 *
 * Since: 0.1
 */
DTW_API void dtw_surface_set_maximized(DtwSurface *surface, bool maximized);
/**
 * dtw_surface_set_fullscreen:
 * @surface: a #DtwSurface.
 * @fullscreen: whether to make the surface fullscreen.
 *
 * Requests that @surface enter or leave fullscreen mode.
 *
 * Since: 0.1
 */
DTW_API void dtw_surface_set_fullscreen(DtwSurface *surface, bool fullscreen);
/**
 * dtw_surface_set_minimized:
 * @surface: a #DtwSurface.
 *
 * Requests that @surface be minimized.
 *
 * Since: 0.1
 */
DTW_API void dtw_surface_set_minimized(DtwSurface *surface);
/**
 * dtw_surface_move:
 * @surface: a toplevel #DtwSurface.
 * @serial: serial from the input event that triggered the move.
 *
 * Queues an xdg_toplevel.move request for the bound wl_seat.
 *
 * The serial must come from a recent input event (for example a pointer
 * button press, key press or touch down) delivered to @surface.  The
 * request is queued only; call dtw_display_flush() to send it.  Returns
 * %FALSE without queueing anything when @surface is not a live toplevel,
 * no seat is bound, or @serial is zero.
 *
 * Returns: %TRUE if the request was queued, %FALSE otherwise.
 *
 * Since: 0.3
 */
DTW_API bool dtw_surface_move(DtwSurface *surface, uint32_t serial);
/**
 * dtw_surface_resize:
 * @surface: a toplevel #DtwSurface.
 * @serial: serial from the input event that triggered the resize.
 * @edges: a combination of #DtwResizeEdge values.
 *
 * Queues an xdg_toplevel.resize request for the bound wl_seat.
 *
 * The serial must come from a recent input event (for example a pointer
 * button press, key press or touch down) delivered to @surface.  @edges
 * must be one of the valid xdg-shell resize edge values
 * (e.g. %DTW_RESIZE_EDGE_BOTTOM_RIGHT).  The request is queued only; call
 * dtw_display_flush() to send it.  Returns %FALSE without queueing
 * anything when @surface is not a live toplevel, no seat is bound,
 * @serial is zero or @edges is not a valid resize edge.
 *
 * Returns: %TRUE if the request was queued, %FALSE otherwise.
 *
 * Since: 0.3
 */
DTW_API bool dtw_surface_resize(DtwSurface *surface, uint32_t serial, uint32_t edges);

/* Return the drawable for the next frame (double buffered).  Allocates a
 * shm buffer sized to the current configured width/height on demand and
 * prunes/frees stale buffers.  Returns NULL before the initial configure,
 * when the size is zero, or if both buffers of the current size are still in
 * flight (errno == EAGAIN: wait for surface_frame / buffer_release and
 * retry).  The drawable stays valid until dtw_surface_present() or a resize
 * configure. */
/**
 * dtw_surface_begin_paint:
 * @surface: a #DtwSurface.
 *
 * Returns the drawable for the next frame of @surface.
 *
 * Allocates an shm buffer sized to the configured dimensions on demand and uses double buffering. Returns %NULL before configure, when the size is zero, or with errno set to EAGAIN when both buffers are still in flight.
 *
 * Returns: (transfer none) (nullable): a #DtwDrawable valid until present or resize, or %NULL.
 *
 * Since: 0.1
 */
DTW_API DtwDrawable *dtw_surface_begin_paint(DtwSurface *surface);
/* Attach the current drawable, apply damage (NULL/0 means full surface),
 * arm a frame callback if none is pending, and commit.  Returns 0 or -1. */
/**
 * dtw_surface_present:
 * @surface: a #DtwSurface.
 * @damage: (array length=ndamage) (nullable): damage rectangles, or %NULL for the full surface.
 * @ndamage: number of damage rectangles.
 *
 * Attaches the current drawable to @surface and commits it.
 *
 * Arms a frame callback if none is pending.
 *
 * Returns: 0 on success, or -1 on error.
 *
 * Since: 0.1
 */
DTW_API int dtw_surface_present(DtwSurface *surface,
				const DtwRect *damage, size_t ndamage);

/**
 * SECTION:dtk-wayland-input
 * @title: Wayland input helpers
 * @short_description: Keycode translation and fixed-point conversion
 *
 * Input events are delivered through DtwCallbacks. Keycode translation uses a built-in US layout map with no xkbcommon dependency.
 */
/* --- input / keysym helpers --------------------------------------- */

/* Convert a raw Linux evdev keycode (as delivered by wl_keyboard.key) to an
 * XKB-style keysym for a US layout, optionally applying Shift.  Returns 0
 * for unmapped keys.  No xkbcommon dependency. */
/**
 * dtw_keycode_to_keysym:
 * @evdev_keycode: a Linux evdev keycode.
 * @shift: whether Shift is applied.
 *
 * Converts a Linux evdev keycode to an XKB-style keysym for a US layout.
 *
 * No xkbcommon dependency is used.
 *
 * Returns: the keysym, or 0 for unmapped keys.
 *
 * Since: 0.1
 */
DTW_API uint32_t dtw_keycode_to_keysym(uint32_t evdev_keycode, bool shift);
/* Printable ASCII character for a keysym, or 0 if the keysym is not ASCII. */
/**
 * dtw_keysym_to_ascii:
 * @keysym: an XKB-style keysym.
 *
 * Converts a keysym to its printable ASCII character when possible.
 *
 * Returns: the ASCII character code, or 0 if not ASCII.
 *
 * Since: 0.1
 */
DTW_API uint32_t dtw_keysym_to_ascii(uint32_t keysym);

/**
 * SECTION:dtk-wayland-xkb
 * @title: Wayland XKB keymap helpers
 * @short_description: Optional libxkbcommon keymap/state handling
 *
 * DtwKeymap wraps an XKB keymap and state when the transport is built with
 * libxkbcommon (DTK_WAYLAND_HAVE_XKBCOMMON).  Without it the same API offers
 * a US-layout fallback so callers stay source-compatible.
 */

/**
 * dtw_keymap_new_default:
 * @layout: (nullable): XKB layout name, or %NULL for "us".
 *
 * Creates a keymap from the default XKB rules ("evdev" rules, "us" layout).
 *
 * Returns: (transfer full) (nullable): a new #DtwKeymap, or %NULL on failure.
 *
 * Since: 0.2
 */
DTW_API DtwKeymap *dtw_keymap_new_default(const char *layout);
/**
 * dtw_keymap_new_from_string:
 * @data: (array length=len): keymap text.
 * @len: length of @data in bytes.
 *
 * Creates a keymap from an XKB keymap string (wl_keyboard.keymap format 1).
 *
 * Returns: (transfer full) (nullable): a new #DtwKeymap, or %NULL on failure.
 *
 * Since: 0.2
 */
DTW_API DtwKeymap *dtw_keymap_new_from_string(const char *data, size_t len);
/**
 * dtw_keymap_new_from_fd:
 * @fd: readable file descriptor containing an XKB keymap.
 * @size: keymap size in bytes.
 *
 * Creates a keymap from a file descriptor (for example wl_keyboard.keymap).
 * The descriptor is not consumed or closed.
 *
 * Returns: (transfer full) (nullable): a new #DtwKeymap, or %NULL on failure.
 *
 * Since: 0.2
 */
DTW_API DtwKeymap *dtw_keymap_new_from_fd(int fd, size_t size);
/**
 * dtw_keymap_ref:
 * @keymap: (nullable): a #DtwKeymap.
 *
 * Increases the reference count of @keymap.
 *
 * Returns: (transfer full): @keymap.
 *
 * Since: 0.2
 */
DTW_API DtwKeymap *dtw_keymap_ref(DtwKeymap *keymap);
/**
 * dtw_keymap_unref:
 * @keymap: (nullable): a #DtwKeymap.
 *
 * Decreases the reference count and frees @keymap when it reaches zero.
 *
 * Since: 0.2
 */
DTW_API void dtw_keymap_unref(DtwKeymap *keymap);
/**
 * dtw_keymap_is_valid:
 * @keymap: (nullable): a #DtwKeymap.
 *
 * Checks whether @keymap has a valid XKB keymap/state or fallback state.
 *
 * Returns: %TRUE if usable.
 *
 * Since: 0.2
 */
DTW_API bool dtw_keymap_is_valid(const DtwKeymap *keymap);
/**
 * dtw_keymap_has_xkb:
 * @keymap: (nullable): a #DtwKeymap.
 *
 * Checks whether @keymap is backed by libxkbcommon rather than the fallback.
 *
 * Returns: %TRUE when built with libxkbcommon and XKB parsing succeeded.
 *
 * Since: 0.2
 */
DTW_API bool dtw_keymap_has_xkb(const DtwKeymap *keymap);
/**
 * dtw_keymap_get_as_string:
 * @keymap: a #DtwKeymap.
 *
 * Serialises the active XKB keymap to a newly allocated string.
 *
 * Returns: (transfer full) (nullable): keymap text, or %NULL.
 *
 * Since: 0.2
 */
DTW_API char *dtw_keymap_get_as_string(const DtwKeymap *keymap);
/**
 * dtw_keymap_update_modifiers:
 * @keymap: a #DtwKeymap.
 * @depressed: XKB depressed modifier mask.
 * @latched: XKB latched modifier mask.
 * @locked: XKB locked modifier mask.
 * @group: XKB layout group.
 *
 * Updates the modifier/layout state from wl_keyboard.modifiers.
 *
 * Since: 0.2
 */
DTW_API void dtw_keymap_update_modifiers(DtwKeymap *keymap, uint32_t depressed,
					 uint32_t latched, uint32_t locked,
					 uint32_t group);
/**
 * dtw_keymap_update_key:
 * @keymap: a #DtwKeymap.
 * @evdev_keycode: raw Linux evdev keycode.
 * @pressed: %TRUE for key press, %FALSE for release.
 *
 * Updates the key state for a raw evdev keycode.
 *
 * Since: 0.2
 */
DTW_API void dtw_keymap_update_key(DtwKeymap *keymap, uint32_t evdev_keycode,
				   bool pressed);
/**
 * dtw_keymap_get_keysym:
 * @keymap: a #DtwKeymap.
 * @evdev_keycode: raw Linux evdev keycode.
 * @utf8_out: (out) (optional): location receiving the Unicode codepoint.
 *
 * Translates a raw evdev keycode using the current state.
 *
 * Returns: the XKB keysym, or 0 if unmapped.
 *
 * Since: 0.2
 */
DTW_API uint32_t dtw_keymap_get_keysym(DtwKeymap *keymap, uint32_t evdev_keycode,
				       uint32_t *utf8_out);
/**
 * dtw_keymap_get_utf8:
 * @keymap: a #DtwKeymap.
 * @evdev_keycode: raw Linux evdev keycode.
 *
 * Returns the Unicode codepoint produced by an evdev keycode, or 0.
 *
 * Since: 0.2
 */
DTW_API uint32_t dtw_keymap_get_utf8(DtwKeymap *keymap, uint32_t evdev_keycode);
/**
 * dtw_keymap_get_consumed_modifiers:
 * @keymap: a #DtwKeymap.
 * @evdev_keycode: raw Linux evdev keycode.
 *
 * Returns the consumed modifier mask for a keycode in the current state.
 *
 * Since: 0.2
 */
DTW_API uint32_t dtw_keymap_get_consumed_modifiers(DtwKeymap *keymap,
						   uint32_t evdev_keycode);
/**
 * dtw_keymap_get_level:
 * @keymap: a #DtwKeymap.
 * @evdev_keycode: raw Linux evdev keycode.
 *
 * Returns the shift level selected for a keycode in the current state.
 *
 * Since: 0.2
 */
DTW_API uint32_t dtw_keymap_get_level(DtwKeymap *keymap, uint32_t evdev_keycode);
/**
 * dtw_keymap_get_layout:
 * @keymap: a #DtwKeymap.
 * @evdev_keycode: raw Linux evdev keycode.
 *
 * Returns the layout group selected for a keycode in the current state.
 *
 * Since: 0.2
 */
DTW_API uint32_t dtw_keymap_get_layout(DtwKeymap *keymap, uint32_t evdev_keycode);
/**
 * dtw_keymap_get_modifiers:
 * @keymap: a #DtwKeymap.
 *
 * Returns the effective XKB modifier mask of the current state.
 *
 * Since: 0.2
 */
DTW_API uint32_t dtw_keymap_get_modifiers(DtwKeymap *keymap);
/**
 * dtw_keymap_get_led_state:
 * @keymap: a #DtwKeymap.
 *
 * Returns the active LED bitmask (%DTW_LED_CAPS, %DTW_LED_NUM, %DTW_LED_SCROLL).
 *
 * Since: 0.2
 */
DTW_API uint32_t dtw_keymap_get_led_state(DtwKeymap *keymap);

/**
 * SECTION:dtk-wayland-extras
 * @title: Wayland surfaces, cursors, clipboard and hotplug
 * @short_description: Extended protocol coverage (decorations, popups, data device)
 */

/**
 * dtw_display_get_keymap:
 * @display: (transfer none): a #DtwDisplay.
 *
 * Returns the active server keymap, or the fallback/default keymap.
 *
 * Returns: (transfer none) (nullable): the display keymap.
 *
 * Since: 0.2
 */
DTW_API DtwKeymap *dtw_display_get_keymap(const DtwDisplay *display);
/**
 * dtw_display_has_keymap:
 * @display: (transfer none): a #DtwDisplay.
 *
 * Checks whether a usable keymap (XKB or fallback) is active.
 *
 * Returns: %TRUE if a keymap is available.
 *
 * Since: 0.2
 */
DTW_API bool dtw_display_has_keymap(const DtwDisplay *display);
/**
 * dtw_display_get_last_serial:
 * @display: (transfer none): a #DtwDisplay.
 *
 * Returns the most recent input serial (for selections and popup grabs).
 *
 * Since: 0.2
 */
DTW_API uint32_t dtw_display_get_last_serial(const DtwDisplay *display);
/**
 * dtw_display_get_modifiers:
 * @display: (transfer none): a #DtwDisplay.
 *
 * Returns the effective XKB modifier mask from the last modifiers event.
 *
 * Since: 0.2
 */
DTW_API uint32_t dtw_display_get_modifiers(const DtwDisplay *display);
/**
 * dtw_display_get_depressed_modifiers:
 * @display: (transfer none): a #DtwDisplay.
 *
 * Returns the raw depressed modifier mask.
 *
 * Since: 0.2
 */
DTW_API uint32_t dtw_display_get_depressed_modifiers(const DtwDisplay *display);
/**
 * dtw_display_get_latched_modifiers:
 * @display: (transfer none): a #DtwDisplay.
 *
 * Returns the raw latched modifier mask.
 *
 * Since: 0.2
 */
DTW_API uint32_t dtw_display_get_latched_modifiers(const DtwDisplay *display);
/**
 * dtw_display_get_locked_modifiers:
 * @display: (transfer none): a #DtwDisplay.
 *
 * Returns the raw locked modifier mask.
 *
 * Since: 0.2
 */
DTW_API uint32_t dtw_display_get_locked_modifiers(const DtwDisplay *display);
/**
 * dtw_display_get_group:
 * @display: (transfer none): a #DtwDisplay.
 *
 * Returns the current XKB layout group.
 *
 * Since: 0.2
 */
DTW_API uint32_t dtw_display_get_group(const DtwDisplay *display);
/**
 * dtw_display_get_led_state:
 * @display: (transfer none): a #DtwDisplay.
 *
 * Returns the active LED bitmask.
 *
 * Since: 0.2
 */
DTW_API uint32_t dtw_display_get_led_state(const DtwDisplay *display);
/**
 * dtw_display_key_get_keysym:
 * @display: (transfer none): a #DtwDisplay.
 * @evdev_keycode: raw Linux evdev keycode.
 * @utf8_out: (out) (optional): Unicode codepoint.
 *
 * Translates an evdev keycode using the display's current keymap state.
 *
 * Returns: XKB keysym, or 0.
 *
 * Since: 0.2
 */
DTW_API uint32_t dtw_display_key_get_keysym(const DtwDisplay *display,
					    uint32_t evdev_keycode,
					    uint32_t *utf8_out);
/**
 * dtw_display_get_last_key_keysym:
 * @display: (transfer none): a #DtwDisplay.
 *
 * Returns the keysym computed for the last keyboard key event.
 *
 * Since: 0.2
 */
DTW_API uint32_t dtw_display_get_last_key_keysym(const DtwDisplay *display);
/**
 * dtw_display_get_last_key_utf8:
 * @display: (transfer none): a #DtwDisplay.
 *
 * Returns the Unicode codepoint for the last keyboard key event.
 *
 * Since: 0.2
 */
DTW_API uint32_t dtw_display_get_last_key_utf8(const DtwDisplay *display);
/**
 * dtw_display_get_last_key_consumed_modifiers:
 * @display: (transfer none): a #DtwDisplay.
 *
 * Returns the consumed modifiers for the last keyboard key event.
 *
 * Since: 0.2
 */
DTW_API uint32_t dtw_display_get_last_key_consumed_modifiers(const DtwDisplay *display);
/**
 * dtw_display_get_last_key_level:
 * @display: (transfer none): a #DtwDisplay.
 *
 * Returns the shift level for the last keyboard key event.
 *
 * Since: 0.2
 */
DTW_API uint32_t dtw_display_get_last_key_level(const DtwDisplay *display);
/**
 * dtw_display_get_last_key_layout:
 * @display: (transfer none): a #DtwDisplay.
 *
 * Returns the layout group for the last keyboard key event.
 *
 * Since: 0.2
 */
DTW_API uint32_t dtw_display_get_last_key_layout(const DtwDisplay *display);

/**
 * dtw_display_set_cursor:
 * @display: a #DtwDisplay.
 * @image: (nullable): cursor image, or %NULL to hide the cursor.
 *
 * Uploads a shm cursor and applies it with wl_pointer.set_cursor (or defers
 * until the pointer enters a surface).  The image is copied.
 *
 * Returns: %TRUE on success.
 *
 * Since: 0.2
 */
DTW_API bool dtw_display_set_cursor(DtwDisplay *display,
				    const DtwCursorImage *image);

/**
 * dtw_popup_config_init:
 * @config: (out): configuration to initialize.
 * @width: popup width.
 * @height: popup height.
 *
 * Initializes @config with default anchors (top-left, bottom-right gravity).
 *
 * Since: 0.2
 */
DTW_API void dtw_popup_config_init(DtwPopupConfig *config, uint32_t width,
				   uint32_t height);
/**
 * dtw_surface_new_popup:
 * @display: a #DtwDisplay.
 * @parent: parent #DtwSurface (toplevel or popup).
 * @config: popup positioner configuration.
 * @errbuf: (out) (array length=errlen) (nullable): error buffer.
 * @errlen: size of @errbuf.
 *
 * Creates an xdg_popup surface attached to @parent.
 *
 * Returns: (transfer full) (nullable): a new popup surface.
 *
 * Since: 0.2
 */
DTW_API DtwSurface *dtw_surface_new_popup(DtwDisplay *display, DtwSurface *parent,
					 const DtwPopupConfig *config,
					 char *errbuf, size_t errlen);
/**
 * dtw_surface_new_subsurface:
 * @display: a #DtwDisplay.
 * @parent: parent #DtwSurface.
 * @width: subsurface width.
 * @height: subsurface height.
 * @alpha: whether ARGB8888 is used.
 * @errbuf: (out) (array length=errlen) (nullable): error buffer.
 * @errlen: size of @errbuf.
 *
 * Creates a wl_subsurface attached to @parent.
 *
 * Returns: (transfer full) (nullable): a new subsurface.
 *
 * Since: 0.2
 */
DTW_API DtwSurface *dtw_surface_new_subsurface(DtwDisplay *display, DtwSurface *parent,
					      uint32_t width, uint32_t height,
					      bool alpha, char *errbuf, size_t errlen);
/**
 * dtw_subsurface_set_position:
 * @surface: a subsurface.
 * @x: x position relative to parent.
 * @y: y position relative to parent.
 *
 * Sets the position of a subsurface.
 *
 * Since: 0.2
 */
DTW_API void dtw_subsurface_set_position(DtwSurface *surface, int32_t x, int32_t y);
/**
 * dtw_subsurface_place_above:
 * @surface: a subsurface.
 * @sibling: sibling surface.
 *
 * Places @surface above @sibling.
 *
 * Since: 0.2
 */
DTW_API void dtw_subsurface_place_above(DtwSurface *surface, DtwSurface *sibling);
/**
 * dtw_subsurface_place_below:
 * @surface: a subsurface.
 * @sibling: sibling surface.
 *
 * Places @surface below @sibling.
 *
 * Since: 0.2
 */
DTW_API void dtw_subsurface_place_below(DtwSurface *surface, DtwSurface *sibling);
/**
 * dtw_subsurface_set_sync:
 * @surface: a subsurface.
 *
 * Sets the subsurface to synchronized mode.
 *
 * Since: 0.2
 */
DTW_API void dtw_subsurface_set_sync(DtwSurface *surface);
/**
 * dtw_subsurface_set_desync:
 * @surface: a subsurface.
 *
 * Sets the subsurface to desynchronized mode.
 *
 * Since: 0.2
 */
DTW_API void dtw_subsurface_set_desync(DtwSurface *surface);
/**
 * dtw_surface_is_popup:
 * @surface: a #DtwSurface.
 *
 * Checks whether @surface is an xdg_popup.
 *
 * Returns: %TRUE for popups.
 *
 * Since: 0.2
 */
DTW_API bool dtw_surface_is_popup(const DtwSurface *surface);
/**
 * dtw_surface_is_subsurface:
 * @surface: a #DtwSurface.
 *
 * Checks whether @surface is a wl_subsurface.
 *
 * Returns: %TRUE for subsurfaces.
 *
 * Since: 0.2
 */
DTW_API bool dtw_surface_is_subsurface(const DtwSurface *surface);
/**
 * dtw_surface_is_popup_done:
 * @surface: a #DtwSurface.
 *
 * Checks whether an xdg_popup received popup_done.
 *
 * Returns: %TRUE if dismissed by the compositor.
 *
 * Since: 0.2
 */
DTW_API bool dtw_surface_is_popup_done(const DtwSurface *surface);
/**
 * dtw_surface_get_popup_x:
 * @surface: a popup #DtwSurface.
 *
 * Returns the configured popup x position relative to parent.
 *
 * Since: 0.2
 */
DTW_API int32_t dtw_surface_get_popup_x(const DtwSurface *surface);
/**
 * dtw_surface_get_popup_y:
 * @surface: a popup #DtwSurface.
 *
 * Returns the configured popup y position relative to parent.
 *
 * Since: 0.2
 */
DTW_API int32_t dtw_surface_get_popup_y(const DtwSurface *surface);
/**
 * dtw_popup_grab:
 * @surface: a popup.
 * @serial: input serial for the grab.
 *
 * Requests an explicit xdg_popup grab on the seat.
 *
 * Returns: 0 on success, -1 on error.
 *
 * Since: 0.2
 */
DTW_API int dtw_popup_grab(DtwSurface *surface, uint32_t serial);
/**
 * dtw_popup_reposition:
 * @surface: a popup.
 * @config: new positioner configuration.
 * @token: reposition token delivered in popup_repositioned.
 *
 * Requests xdg_popup.reposition with a new positioner.
 *
 * Returns: 0 on success, -1 on error.
 *
 * Since: 0.2
 */
DTW_API int dtw_popup_reposition(DtwSurface *surface, const DtwPopupConfig *config,
				 uint32_t token);
/**
 * dtw_surface_set_decorated:
 * @surface: a toplevel surface.
 * @decorated: whether server-side decorations are preferred.
 *
 * Requests server-side or client-side xdg-decoration (no-op without the
 * decoration manager).
 *
 * Since: 0.2
 */
DTW_API void dtw_surface_set_decorated(DtwSurface *surface, bool decorated);
/**
 * dtw_surface_get_decorated:
 * @surface: a toplevel surface.
 *
 * Returns the effective decoration state: %TRUE when the compositor is
 * drawing server-side decorations.
 *
 * Since: 0.2
 */
DTW_API bool dtw_surface_get_decorated(const DtwSurface *surface);
/**
 * dtw_surface_has_decoration_manager:
 * @display: a #DtwDisplay.
 *
 * Checks whether zxdg_decoration_manager_v1 is bound.
 *
 * Returns: %TRUE if xdg-decoration is available.
 *
 * Since: 0.2
 */
DTW_API bool dtw_surface_has_decoration_manager(const DtwDisplay *display);
/**
 * dtw_surface_get_decoration_mode:
 * @surface: a toplevel #DtwSurface.
 *
 * Returns the effective xdg-decoration mode negotiated for @surface, or 0
 * when no decoration manager is bound.
 *
 * Returns: %DTW_DECORATION_CLIENT_SIDE, %DTW_DECORATION_SERVER_SIDE or 0.
 *
 * Since: 0.3
 */
DTW_API uint32_t dtw_surface_get_decoration_mode(const DtwSurface *surface);
/**
 * dtw_surface_configure_had_size:
 * @surface: a #DtwSurface.
 *
 * Reports whether the most recently applied configure sequence carried an
 * explicit non-zero width/height hint from the compositor (as opposed to the
 * client-requested fallback size or a state-only configure).
 *
 * Returns: %TRUE when the last configure had an explicit size hint.
 *
 * Since: 0.3
 */
DTW_API bool dtw_surface_configure_had_size(const DtwSurface *surface);
/**
 * dtw_surface_set_window_geometry:
 * @surface: a toplevel #DtwSurface.
 * @x: content rectangle x in surface coordinates (>= 0).
 * @y: content rectangle y in surface coordinates (>= 0).
 * @width: content rectangle width (> 0).
 * @height: content rectangle height (> 0).
 *
 * Sends xdg_surface.set_window_geometry to describe the window content
 * rectangle excluding client-side shadow margins. The geometry takes effect
 * on the next surface commit.
 *
 * Returns: %TRUE when the request was queued, %FALSE on invalid arguments or error.
 *
 * Since: 0.3
 */
DTW_API bool dtw_surface_set_window_geometry(DtwSurface *surface, int32_t x, int32_t y,
					     int32_t width, int32_t height);
/**
 * dtw_surface_set_opaque_region:
 * @surface: a #DtwSurface.
 * @rects: (array length=nrects) (nullable): opaque rectangles in surface coordinates.
 * @nrects: number of rectangles, or 0 to clear the opaque region.
 *
 * Builds a temporary wl_region, adds @rects and attaches it with
 * wl_surface.set_opaque_region (or clears the region when @rects is %NULL or
 * @nrects is 0). The region is destroyed after the request is queued.
 *
 * Returns: %TRUE when the request was queued, %FALSE on error.
 *
 * Since: 0.3
 */
DTW_API bool dtw_surface_set_opaque_region(DtwSurface *surface, const DtwRect *rects,
					   size_t nrects);
/**
 * dtw_surface_set_size:
 * @surface: a #DtwSurface.
 * @width: new buffer width in pixels (> 0).
 * @height: new buffer height in pixels (> 0).
 *
 * Updates the client-side surface size used for the next wl_shm buffer
 * allocation (used by GDK when CSD shadow margins change without waiting for
 * a compositor configure event).
 *
 * Returns: %TRUE on success, %FALSE on invalid size.
 *
 * Since: 0.3
 */
DTW_API bool dtw_surface_set_size(DtwSurface *surface, uint32_t width, uint32_t height);
/**
 * dtw_surface_set_alpha:
 * @surface: a #DtwSurface.
 * @alpha: %TRUE to allocate ARGB8888 buffers, %FALSE for XRGB8888.
 *
 * Switches the surface buffer format and retires buffers of the old format.
 * Fails with ENOTSUP when ARGB8888 was not advertised by the compositor.
 *
 * Returns: %TRUE on success, %FALSE when the format is unavailable.
 *
 * Since: 0.3
 */
DTW_API bool dtw_surface_set_alpha(DtwSurface *surface, bool alpha);
/**
 * dtw_display_has_format:
 * @display: (transfer none): a #DtwDisplay.
 * @format: a wl_shm format constant such as %DTW_FORMAT_ARGB8888.
 *
 * Checks whether the compositor advertised a wl_shm pixel format.
 *
 * Returns: %TRUE if the format is supported.
 *
 * Since: 0.3
 */
DTW_API bool dtw_display_has_format(const DtwDisplay *display, uint32_t format);
/**
 * dtw_surface_set_buffer_scale:
 * @surface: a #DtwSurface.
 * @scale: buffer scale factor (>= 1).
 *
 * Sets the wl_surface buffer scale.
 *
 * Since: 0.2
 */
DTW_API void dtw_surface_set_buffer_scale(DtwSurface *surface, int32_t scale);
/**
 * dtw_surface_set_viewport_destination:
 * @surface: a #DtwSurface.
 * @width: logical destination width.
 * @height: logical destination height.
 *
 * Sets wp_viewport destination size (no-op without wp_viewporter).
 *
 * Since: 0.2
 */
DTW_API void dtw_surface_set_viewport_destination(DtwSurface *surface,
						  int32_t width, int32_t height);
/**
 * dtw_surface_get_preferred_scale:
 * @surface: a #DtwSurface.
 *
 * Returns the preferred fractional scale in 120ths, or 0 if unknown.
 *
 * Since: 0.2
 */
DTW_API uint32_t dtw_surface_get_preferred_scale(const DtwSurface *surface);
/**
 * dtw_display_has_viewporter:
 * @display: a #DtwDisplay.
 *
 * Checks whether wp_viewporter is bound.
 *
 * Returns: %TRUE if available.
 *
 * Since: 0.2
 */
DTW_API bool dtw_display_has_viewporter(const DtwDisplay *display);
/**
 * dtw_display_has_fractional_scale:
 * @display: a #DtwDisplay.
 *
 * Checks whether wp_fractional_scale_manager_v1 is bound.
 *
 * Returns: %TRUE if available.
 *
 * Since: 0.2
 */
DTW_API bool dtw_display_has_fractional_scale(const DtwDisplay *display);

/**
 * dtw_display_create_data_source:
 * @display: a #DtwDisplay.
 *
 * Creates a wl_data_source object.
 *
 * Returns: the source object id, or 0 on failure.
 *
 * Since: 0.2
 */
DTW_API uint32_t dtw_display_create_data_source(DtwDisplay *display);
/**
 * dtw_data_source_offer:
 * @display: a #DtwDisplay.
 * @source_id: a data source id.
 * @mime_type: MIME type string.
 *
 * Advertises a MIME type on a data source.
 *
 * Since: 0.2
 */
DTW_API void dtw_data_source_offer(DtwDisplay *display, uint32_t source_id,
				   const char *mime_type);
/**
 * dtw_data_source_set_actions:
 * @display: a #DtwDisplay.
 * @source_id: a data source id.
 * @actions: DnD action bitmask.
 *
 * Sets DnD actions on a data source.
 *
 * Since: 0.2
 */
DTW_API void dtw_data_source_set_actions(DtwDisplay *display, uint32_t source_id,
					 uint32_t actions);
/**
 * dtw_data_source_destroy:
 * @display: a #DtwDisplay.
 * @source_id: a data source id.
 *
 * Destroys a data source.
 *
 * Since: 0.2
 */
DTW_API void dtw_data_source_destroy(DtwDisplay *display, uint32_t source_id);
/**
 * dtw_display_set_selection:
 * @display: a #DtwDisplay.
 * @source_id: a data source id, or 0 to clear the selection.
 * @serial: serial of the input event triggering the selection.
 *
 * Sets the clipboard selection.
 *
 * Returns: 0 on success, -1 on error.
 *
 * Since: 0.2
 */
DTW_API int dtw_display_set_selection(DtwDisplay *display, uint32_t source_id,
				      uint32_t serial);
/**
 * dtw_display_start_drag:
 * @display: a #DtwDisplay.
 * @source_id: a data source id, or 0.
 * @origin: origin surface.
 * @icon: (nullable): drag icon surface.
 * @serial: implicit grab serial.
 *
 * Starts a DnD drag operation.
 *
 * Returns: 0 on success, -1 on error.
 *
 * Since: 0.2
 */
DTW_API int dtw_display_start_drag(DtwDisplay *display, uint32_t source_id,
				   DtwSurface *origin, DtwSurface *icon,
				   uint32_t serial);
/**
 * dtw_data_offer_accept:
 * @display: a #DtwDisplay.
 * @offer_id: a data offer id.
 * @serial: serial from data_enter.
 * @mime_type: (nullable): accepted MIME type, or %NULL.
 *
 * Accepts a data offer for a drag.
 *
 * Since: 0.2
 */
DTW_API void dtw_data_offer_accept(DtwDisplay *display, uint32_t offer_id,
				   uint32_t serial, const char *mime_type);
/**
 * dtw_data_offer_receive:
 * @display: a #DtwDisplay.
 * @offer_id: a data offer id.
 * @mime_type: MIME type to request.
 * @fd: writable file descriptor receiving the data.
 *
 * Requests data for @mime_type on @fd.  The descriptor is duplicated into
 * the request; the caller keeps ownership of @fd.
 *
 * Returns: 0 on success, -1 on error.
 *
 * Since: 0.2
 */
DTW_API int dtw_data_offer_receive(DtwDisplay *display, uint32_t offer_id,
				   const char *mime_type, int fd);
/**
 * dtw_data_offer_set_actions:
 * @display: a #DtwDisplay.
 * @offer_id: a data offer id.
 * @actions: supported DnD actions.
 * @preferred: preferred DnD action.
 *
 * Sets DnD actions on an accepted offer.
 *
 * Since: 0.2
 */
DTW_API void dtw_data_offer_set_actions(DtwDisplay *display, uint32_t offer_id,
					uint32_t actions, uint32_t preferred);
/**
 * dtw_data_offer_finish:
 * @display: a #DtwDisplay.
 * @offer_id: a data offer id.
 *
 * Finishes a DnD transfer on an offer.
 *
 * Since: 0.2
 */
DTW_API void dtw_data_offer_finish(DtwDisplay *display, uint32_t offer_id);
/**
 * dtw_data_offer_destroy:
 * @display: a #DtwDisplay.
 * @offer_id: a data offer id.
 *
 * Destroys a data offer.
 *
 * Since: 0.2
 */
DTW_API void dtw_data_offer_destroy(DtwDisplay *display, uint32_t offer_id);
/**
 * dtw_data_offer_get_mime_count:
 * @display: a #DtwDisplay.
 * @offer_id: a data offer id.
 *
 * Returns the number of MIME types advertised by an offer.
 *
 * Since: 0.2
 */
DTW_API size_t dtw_data_offer_get_mime_count(DtwDisplay *display, uint32_t offer_id);
/**
 * dtw_data_offer_get_mime:
 * @display: a #DtwDisplay.
 * @offer_id: a data offer id.
 * @index: zero-based MIME index.
 *
 * Returns a borrowed MIME type string from an offer.
 *
 * Returns: (transfer none) (nullable): MIME type or %NULL.
 *
 * Since: 0.2
 */
DTW_API const char *dtw_data_offer_get_mime(DtwDisplay *display, uint32_t offer_id,
					    size_t index);
/**
 * dtw_display_has_data_device:
 * @display: a #DtwDisplay.
 *
 * Checks whether a wl_data_device is bound for the seat.
 *
 * Returns: %TRUE if clipboard/DnD transport is available.
 *
 * Since: 0.2
 */
DTW_API bool dtw_display_has_data_device(const DtwDisplay *display);
/**
 * dtw_output_get_x:
 * @output: a #DtwOutput.
 *
 * Returns the output logical x position from wl_output.geometry.
 *
 * Since: 0.2
 */
DTW_API int32_t dtw_output_get_x(const DtwOutput *output);
/**
 * dtw_output_get_y:
 * @output: a #DtwOutput.
 *
 * Returns the output logical y position from wl_output.geometry.
 *
 * Since: 0.2
 */
DTW_API int32_t dtw_output_get_y(const DtwOutput *output);
/**
 * dtw_output_get_transform:
 * @output: a #DtwOutput.
 *
 * Returns the output transform from wl_output.geometry.
 *
 * Since: 0.2
 */
DTW_API int32_t dtw_output_get_transform(const DtwOutput *output);
/**
 * dtw_output_get_model:
 * @output: a #DtwOutput.
 *
 * Returns the borrowed output model string.
 *
 * Returns: (transfer none) (nullable): output model.
 *
 * Since: 0.2
 */
DTW_API const char *dtw_output_get_model(const DtwOutput *output);

/**
 * dtw_fixed_to_double:
 * @fixed: the fixed-point value.
 *
 * Converts a Wayland 24.8 fixed-point value to a double.
 *
 * Returns: the converted double value.
 *
 * Since: 0.1
 */
static inline double dtw_fixed_to_double(int32_t fixed)
{
	return (double)fixed / 256.0;
}

/**
 * dtw_double_to_fixed:
 * @value: the double value.
 *
 * Converts a double to a Wayland 24.8 fixed-point value.
 *
 * Returns: the converted fixed-point value, clamped to the 32-bit range.
 *
 * Since: 0.1
 */
static inline int32_t dtw_double_to_fixed(double value)
{
	double scaled = value * 256.0;

	if (scaled >= 2147483647.0)
		return INT32_MAX;
	if (scaled <= -2147483648.0)
		return INT32_MIN;
	return (int32_t)(scaled >= 0 ? scaled + 0.5 : scaled - 0.5);
}

#ifdef __cplusplus
}
#endif

#endif /* DTK_WAYLAND_H */
