/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK Wayland client: display/globals, xdg-shell toplevel, wl_shm double
 * buffering and wl_seat input decoding, implemented directly on the Wayland
 * wire protocol (no libwayland, no xkbcommon).
 *
 * Protocol message names, opcodes and signatures follow the public Wayland
 * core protocol and xdg-shell specifications (MIT licensed).  Message layout
 * is in dtw-wire.c / dtw-wire.h.
 *
 * Object ID allocation: IDs are monotonically increasing for the lifetime of
 * the connection (starting at 2; ID 1 is wl_display).  wl_display.delete_id
 * events are consumed and ignored, so IDs are never recycled.  Events for
 * objects that have already been destroyed locally are ignored (safe because
 * every bound interface version is capped to one whose fd-carrying events we
 * know; only wl_keyboard.keymap carries a descriptor).
 */
#include "dtk-wayland.h"
#include "dtw-wire.h"

#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <poll.h>
#include <stdarg.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/un.h>
#include <unistd.h>

#ifndef MFD_CLOEXEC
#define MFD_CLOEXEC 0x0001u
#endif

/* Bound versions: deliberately capped to what this implementation covers so
 * the compositor never sends newer events with unknown signatures/fds. */
#define DTW_COMPOSITOR_VERSION 4u /* attach, damage, frame, commit, buffer scale */
#define DTW_SHM_VERSION        2u /* create_pool, release, format */
#define DTW_WM_BASE_VERSION    3u /* ping/pong, toplevel+popup+positioner v3 */
#define DTW_SEAT_VERSION       8u /* caps/name, pointer frame/axis_v120, touch v8 */
#define DTW_OUTPUT_VERSION     3u /* geometry, mode, done, scale, release */
#define DTW_DATA_DEVICE_MANAGER_VERSION 3u /* selection + DnD actions */

#define DTW_MAX_SURFACE_DIM 16384u
#define DTW_MAX_TOUCHES 16
#define DTW_MAX_OFFER_MIMES 64
#define DTW_MAX_CURSOR_DIM 256u

/* Wayland core + xdg-shell opcodes (see protocol XML specifications). */
enum {
	WL_DISPLAY_SYNC = 0,
	WL_DISPLAY_GET_REGISTRY = 1,
	WL_DISPLAY_ERROR = 0,
	WL_DISPLAY_DELETE_ID = 1,

	WL_REGISTRY_BIND = 0,
	WL_REGISTRY_GLOBAL = 0,
	WL_REGISTRY_GLOBAL_REMOVE = 1,

	WL_CALLBACK_DONE = 0,

	WL_COMPOSITOR_CREATE_SURFACE = 0,
	WL_COMPOSITOR_CREATE_REGION = 1,

	WL_REGION_DESTROY = 0,
	WL_REGION_ADD = 1,
	WL_REGION_SUBTRACT = 2,

	WL_SHM_CREATE_POOL = 0,
	WL_SHM_RELEASE = 1,
	WL_SHM_FORMAT = 0,

	WL_SHM_POOL_CREATE_BUFFER = 0,
	WL_SHM_POOL_DESTROY = 1,

	WL_BUFFER_DESTROY = 0,
	WL_BUFFER_RELEASE = 0,

	WL_SURFACE_DESTROY = 0,
	WL_SURFACE_ATTACH = 1,
	WL_SURFACE_DAMAGE = 2,
	WL_SURFACE_FRAME = 3,
	WL_SURFACE_SET_OPAQUE_REGION = 4,
	WL_SURFACE_SET_INPUT_REGION = 5,
	WL_SURFACE_COMMIT = 6,
	WL_SURFACE_SET_BUFFER_SCALE = 8,
	WL_SURFACE_DAMAGE_BUFFER = 9,
	WL_SURFACE_ENTER = 0,
	WL_SURFACE_LEAVE = 1,

	WL_SUBCOMPOSITOR_DESTROY = 0,
	WL_SUBCOMPOSITOR_GET_SUBSURFACE = 1,

	WL_SUBSURFACE_DESTROY = 0,
	WL_SUBSURFACE_SET_POSITION = 1,
	WL_SUBSURFACE_PLACE_ABOVE = 2,
	WL_SUBSURFACE_PLACE_BELOW = 3,
	WL_SUBSURFACE_SET_SYNC = 4,
	WL_SUBSURFACE_SET_DESYNC = 5,

	WL_SEAT_GET_POINTER = 0,
	WL_SEAT_GET_KEYBOARD = 1,
	WL_SEAT_GET_TOUCH = 2,
	WL_SEAT_RELEASE = 3,
	WL_SEAT_CAPABILITIES = 0,
	WL_SEAT_NAME = 1,

	WL_POINTER_SET_CURSOR = 0,
	WL_POINTER_RELEASE = 1,
	WL_POINTER_ENTER = 0,
	WL_POINTER_LEAVE = 1,
	WL_POINTER_MOTION = 2,
	WL_POINTER_BUTTON = 3,
	WL_POINTER_AXIS = 4,
	WL_POINTER_FRAME = 5,
	WL_POINTER_AXIS_SOURCE = 6,
	WL_POINTER_AXIS_STOP = 7,
	WL_POINTER_AXIS_DISCRETE = 8,
	WL_POINTER_AXIS_VALUE120 = 9,

	WL_KEYBOARD_RELEASE = 0,
	WL_KEYBOARD_KEYMAP = 0,
	WL_KEYBOARD_ENTER = 1,
	WL_KEYBOARD_LEAVE = 2,
	WL_KEYBOARD_KEY = 3,
	WL_KEYBOARD_MODIFIERS = 4,
	WL_KEYBOARD_REPEAT_INFO = 5,

	WL_TOUCH_RELEASE = 0,
	WL_TOUCH_DOWN = 0,
	WL_TOUCH_UP = 1,
	WL_TOUCH_MOTION = 2,
	WL_TOUCH_FRAME = 3,
	WL_TOUCH_CANCEL = 4,
	WL_TOUCH_SHAPE = 5,
	WL_TOUCH_ORIENTATION = 6,

	WL_OUTPUT_GEOMETRY = 0,
	WL_OUTPUT_MODE = 1,
	WL_OUTPUT_DONE = 2,
	WL_OUTPUT_SCALE = 3,
	WL_OUTPUT_RELEASE = 3,

	WL_DATA_DEVICE_MANAGER_CREATE_DATA_SOURCE = 0,
	WL_DATA_DEVICE_MANAGER_GET_DATA_DEVICE = 1,
	WL_DATA_DEVICE_MANAGER_RELEASE = 2,

	WL_DATA_DEVICE_START_DRAG = 0,
	WL_DATA_DEVICE_SET_SELECTION = 1,
	WL_DATA_DEVICE_RELEASE = 2,
	WL_DATA_DEVICE_DATA_OFFER = 0,
	WL_DATA_DEVICE_ENTER = 1,
	WL_DATA_DEVICE_LEAVE = 2,
	WL_DATA_DEVICE_MOTION = 3,
	WL_DATA_DEVICE_DROP = 4,
	WL_DATA_DEVICE_SELECTION = 5,

	WL_DATA_OFFER_ACCEPT = 0,
	WL_DATA_OFFER_RECEIVE = 1,
	WL_DATA_OFFER_DESTROY = 2,
	WL_DATA_OFFER_FINISH = 3,
	WL_DATA_OFFER_SET_ACTIONS = 4,
	WL_DATA_OFFER_EVENT_OFFER = 0,
	WL_DATA_OFFER_EVENT_SOURCE_ACTIONS = 1,
	WL_DATA_OFFER_EVENT_ACTION = 2,

	WL_DATA_SOURCE_OFFER = 0,
	WL_DATA_SOURCE_DESTROY = 1,
	WL_DATA_SOURCE_SET_ACTIONS = 2,
	WL_DATA_SOURCE_TARGET = 0,
	WL_DATA_SOURCE_SEND = 1,
	WL_DATA_SOURCE_CANCELLED = 2,
	WL_DATA_SOURCE_DND_DROP_PERFORMED = 3,
	WL_DATA_SOURCE_DND_FINISHED = 4,
	WL_DATA_SOURCE_ACTION = 5,

	XDG_WM_BASE_DESTROY = 0,
	XDG_WM_BASE_CREATE_POSITIONER = 1,
	XDG_WM_BASE_GET_XDG_SURFACE = 2,
	XDG_WM_BASE_PONG = 3,
	XDG_WM_BASE_PING = 0,

	XDG_POSITIONER_DESTROY = 0,
	XDG_POSITIONER_SET_SIZE = 1,
	XDG_POSITIONER_SET_ANCHOR_RECT = 2,
	XDG_POSITIONER_SET_ANCHOR = 3,
	XDG_POSITIONER_SET_GRAVITY = 4,
	XDG_POSITIONER_SET_CONSTRAINT_ADJUSTMENT = 5,
	XDG_POSITIONER_SET_OFFSET = 6,
	XDG_POSITIONER_SET_REACTIVE = 7,
	XDG_POSITIONER_SET_PARENT_SIZE = 8,
	XDG_POSITIONER_SET_PARENT_CONFIGURE = 9,

	XDG_SURFACE_DESTROY = 0,
	XDG_SURFACE_GET_TOPLEVEL = 1,
	XDG_SURFACE_GET_POPUP = 2,
	XDG_SURFACE_SET_WINDOW_GEOMETRY = 3,
	XDG_SURFACE_ACK_CONFIGURE = 4,
	XDG_SURFACE_CONFIGURE = 0,

	XDG_TOPLEVEL_DESTROY = 0,
	XDG_TOPLEVEL_SET_TITLE = 2,
	XDG_TOPLEVEL_SET_APP_ID = 3,
	XDG_TOPLEVEL_MOVE = 5,
	XDG_TOPLEVEL_RESIZE = 6,
	XDG_TOPLEVEL_SET_MAX_SIZE = 7,
	XDG_TOPLEVEL_SET_MIN_SIZE = 8,
	XDG_TOPLEVEL_SET_MAXIMIZED = 9,
	XDG_TOPLEVEL_UNSET_MAXIMIZED = 10,
	XDG_TOPLEVEL_SET_FULLSCREEN = 11,
	XDG_TOPLEVEL_UNSET_FULLSCREEN = 12,
	XDG_TOPLEVEL_SET_MINIMIZED = 13,
	XDG_TOPLEVEL_CONFIGURE = 0,
	XDG_TOPLEVEL_CLOSE = 1,

	XDG_POPUP_DESTROY = 0,
	XDG_POPUP_GRAB = 1,
	XDG_POPUP_REPOSITION = 2,
	XDG_POPUP_CONFIGURE = 0,
	XDG_POPUP_DONE = 1,
	XDG_POPUP_REPOSITIONED = 2,

	ZXDG_DECORATION_MANAGER_DESTROY = 0,
	ZXDG_DECORATION_MANAGER_GET_TOPLEVEL_DECORATION = 1,
	ZXDG_TOPLEVEL_DECORATION_DESTROY = 0,
	ZXDG_TOPLEVEL_DECORATION_SET_MODE = 1,
	ZXDG_TOPLEVEL_DECORATION_UNSET_MODE = 2,
	ZXDG_TOPLEVEL_DECORATION_CONFIGURE = 0,

	WP_VIEWPORTER_DESTROY = 0,
	WP_VIEWPORTER_GET_VIEWPORT = 1,
	WP_VIEWPORT_DESTROY = 0,
	WP_VIEWPORT_SET_SOURCE = 1,
	WP_VIEWPORT_SET_DESTINATION = 2,

	WP_FRACTIONAL_SCALE_MANAGER_DESTROY = 0,
	WP_FRACTIONAL_SCALE_MANAGER_GET_FRACTIONAL_SCALE = 1,
	WP_FRACTIONAL_SCALE_DESTROY = 0,
	WP_FRACTIONAL_SCALE_PREFERRED_SCALE = 0,
};

enum {
	DTW_OBJ_REGISTRY = 1,
	DTW_OBJ_CALLBACK,
	DTW_OBJ_COMPOSITOR,
	DTW_OBJ_SHM,
	DTW_OBJ_WM_BASE,
	DTW_OBJ_SEAT,
	DTW_OBJ_POINTER,
	DTW_OBJ_KEYBOARD,
	DTW_OBJ_TOUCH,
	DTW_OBJ_OUTPUT,
	DTW_OBJ_SURFACE,
	DTW_OBJ_XDG_SURFACE,
	DTW_OBJ_XDG_TOPLEVEL,
	DTW_OBJ_BUFFER,
	DTW_OBJ_SUBCOMPOSITOR,
	DTW_OBJ_SUBSURFACE,
	DTW_OBJ_XDG_POPUP,
	DTW_OBJ_POSITIONER,
	DTW_OBJ_DECORATION_MANAGER,
	DTW_OBJ_DECORATION,
	DTW_OBJ_VIEWPORTER,
	DTW_OBJ_VIEWPORT,
	DTW_OBJ_FRACTIONAL_MANAGER,
	DTW_OBJ_FRACTIONAL,
	DTW_OBJ_DATA_DEVICE_MANAGER,
	DTW_OBJ_DATA_DEVICE,
	DTW_OBJ_DATA_SOURCE,
	DTW_OBJ_DATA_OFFER,
	DTW_OBJ_REGION,
};

enum {
	DTW_ROLE_TOPLEVEL = 0,
	DTW_ROLE_POPUP = 1,
	DTW_ROLE_SUBSURFACE = 2,
};

enum {
	DTW_CB_SYNC = 0,
	DTW_CB_FRAME = 1,
};

typedef struct DtwObject {
	uint32_t id;
	uint8_t type;
	uint8_t tag;
	void *ptr;
} DtwObject;

struct DtwOutput {
	DtwDisplay *display;
	uint32_t id;
	uint32_t global_name;
	uint32_t version;
	int32_t x;
	int32_t y;
	int32_t transform;
	char make[64];
	char model[64];
	int32_t width;
	int32_t height;
	int32_t refresh_mhz;
	int32_t scale;
	bool has_mode;
	bool announced;
};

typedef struct DtwShmBuffer {
	DtwDrawable drawable;
	DtwSurface *owner;
	uint32_t id;
	size_t size;
	bool busy;
	bool retired;
} DtwShmBuffer;

struct DtwSurface {
	DtwDisplay *display;
	uint8_t role;
	DtwSurface *parent;
	uint32_t surface_id;
	uint32_t xdg_surface_id;
	uint32_t toplevel_id;
	uint32_t popup_id;
	uint32_t subsurface_id;
	uint32_t decoration_id;
	uint32_t viewport_id;
	uint32_t fractional_id;
	uint32_t requested_width;
	uint32_t requested_height;
	uint32_t width;
	uint32_t height;
	uint32_t pending_width;
	uint32_t pending_height;
	bool pending_has_size;
	int32_t popup_x;
	int32_t popup_y;
	uint32_t popup_width;
	uint32_t popup_height;
	bool has_popup_configure;
	bool popup_done;
	uint32_t states;
	uint32_t pending_states;
	bool configured;
	bool closed;
	bool alpha;
	bool want_decorations;
	uint32_t decoration_mode;
	bool has_geometry;
	bool last_configure_explicit;
	int32_t geometry_x;
	int32_t geometry_y;
	int32_t geometry_width;
	int32_t geometry_height;
	int32_t buffer_scale;
	uint32_t preferred_scale;
	uint32_t frame_callback_id;
	DtwShmBuffer *current;
	DtwShmBuffer **buffers;
	size_t n_buffers;
	size_t cap_buffers;
};

typedef struct DtwDataOffer {
	uint32_t id;
	char **mimes;
	size_t n_mimes;
	size_t cap_mimes;
	uint32_t source_actions;
	uint32_t action;
} DtwDataOffer;

typedef struct DtwDataSource {
	uint32_t id;
} DtwDataSource;

typedef struct DtwTouchPoint {
	bool active;
	int32_t id;
	DtwSurface *surface;
} DtwTouchPoint;

struct DtwDisplay {
	DtwConnection *conn;
	char socket_name[128];
	bool failed;
	int last_errno;
	char error_message[320];
	DtwErrorInfo error;
	bool has_error;

	uint32_t next_id;
	DtwObject *objects;
	size_t n_objects;
	size_t cap_objects;

	uint32_t registry_id;
	uint32_t compositor_id;
	uint32_t compositor_version;
	uint32_t shm_id;
	uint32_t shm_version;
	uint32_t wm_base_id;
	uint32_t wm_base_version;
	uint32_t subcompositor_id;
	uint32_t decoration_manager_id;
	uint32_t viewporter_id;
	uint32_t fractional_manager_id;
	uint32_t data_device_manager_id;
	uint32_t data_device_manager_version;
	uint32_t data_device_id;
	bool xrgb8888;
	bool argb8888;

	bool sync_pending;
	bool sync_done;
	uint32_t sync_callback_id;
	bool read_in_progress;
	bool conn_error_pending;
	int connect_phase;
	bool connect_done;

	uint32_t seat_id;
	uint32_t seat_version;
	uint32_t seat_global_name;
	uint32_t seat_caps;
	uint32_t pointer_id;
	uint32_t keyboard_id;
	uint32_t touch_id;
	char seat_name[64];
	bool has_seat;

	DtwOutput **outputs;
	size_t n_outputs;
	size_t cap_outputs;

	DtwSurface **surfaces;
	size_t n_surfaces;
	size_t cap_surfaces;

	DtwCallbacks callbacks;
	void *callback_data;

	uint32_t pointer_time;
	DtwSurface *pointer_focus;
	DtwSurface *keyboard_focus;
	DtwTouchPoint touches[DTW_MAX_TOUCHES];

	uint32_t last_serial;
	uint32_t pointer_enter_serial;

	DtwKeymap *keymap;
	bool keymap_from_server;
	uint32_t depressed_mods;
	uint32_t latched_mods;
	uint32_t locked_mods;
	uint32_t group;
	uint32_t last_key_keysym;
	uint32_t last_key_utf8;
	uint32_t last_key_consumed;
	uint32_t last_key_level;
	uint32_t last_key_layout;

	DtwShmBuffer *cursor_buffer;
	uint32_t cursor_surface_id;
	bool cursor_visible;
	bool cursor_dirty;
	uint32_t cursor_width;
	uint32_t cursor_height;
	uint32_t cursor_hotspot_x;
	uint32_t cursor_hotspot_y;
	uint8_t *cursor_pixels;

	uint32_t selection_offer_id;
	DtwSurface *data_drag_surface;
};

/* ------------------------------------------------------------------ */
/* Error helpers                                                       */
/* ------------------------------------------------------------------ */

static void display_fail_message(DtwDisplay *d, const char *msg)
{
	if (d->failed)
		return;
	d->failed = true;
	snprintf(d->error_message, sizeof(d->error_message), "%s", msg ? msg : "unknown error");
}

static void display_fail_errno(DtwDisplay *d, const char *context)
{
	int saved = errno ? errno : EIO;
	char text[sizeof(d->error_message)];

	snprintf(text, sizeof(text), "%s: %s", context, strerror(saved));
	display_fail_message(d, text);
	d->last_errno = saved;
	errno = saved;
}

static void display_connection_error(DtwDisplay *d)
{
	const char *msg = dtw_connection_get_error(d->conn);

	if (!d->failed) {
		snprintf(d->error_message, sizeof(d->error_message), "%s",
			 msg ? msg : "Wayland connection error");
		d->failed = true;
	}
}

static void display_protocol_error(DtwDisplay *d, uint32_t object_id, uint32_t code,
				   const char *iface, const char *message)
{
	if (d->failed)
		return;
	d->failed = true;
	d->has_error = true;
	d->last_errno = EPROTO;
	d->error.object_id = object_id;
	d->error.code = code;
	snprintf(d->error.interface, sizeof(d->error.interface), "%s", iface ? iface : "unknown");
	snprintf(d->error.message, sizeof(d->error.message), "%s", message ? message : "");
	snprintf(d->error_message, sizeof(d->error_message), "Wayland protocol error: %s@%u code %u: %s",
		 iface ? iface : "unknown", object_id, code, message ? message : "");
}

static void display_protocol_fail(DtwDisplay *d, const char *fmt, ...)
	__attribute__((format(printf, 2, 3)));

static void display_protocol_fail(DtwDisplay *d, const char *fmt, ...)
{
	char msg[256];
	va_list ap;

	va_start(ap, fmt);
	vsnprintf(msg, sizeof(msg), fmt, ap);
	va_end(ap);
	display_fail_message(d, msg);
	d->last_errno = EPROTO;
}

/* ------------------------------------------------------------------ */
/* Object table                                                        */
/* ------------------------------------------------------------------ */

static const char *object_interface_name(uint8_t type)
{
	switch (type) {
	case DTW_OBJ_REGISTRY: return "wl_registry";
	case DTW_OBJ_CALLBACK: return "wl_callback";
	case DTW_OBJ_COMPOSITOR: return "wl_compositor";
	case DTW_OBJ_SHM: return "wl_shm";
	case DTW_OBJ_WM_BASE: return "xdg_wm_base";
	case DTW_OBJ_SEAT: return "wl_seat";
	case DTW_OBJ_POINTER: return "wl_pointer";
	case DTW_OBJ_KEYBOARD: return "wl_keyboard";
	case DTW_OBJ_TOUCH: return "wl_touch";
	case DTW_OBJ_OUTPUT: return "wl_output";
	case DTW_OBJ_SURFACE: return "wl_surface";
	case DTW_OBJ_XDG_SURFACE: return "xdg_surface";
	case DTW_OBJ_XDG_TOPLEVEL: return "xdg_toplevel";
	case DTW_OBJ_BUFFER: return "wl_buffer";
	case DTW_OBJ_SUBCOMPOSITOR: return "wl_subcompositor";
	case DTW_OBJ_SUBSURFACE: return "wl_subsurface";
	case DTW_OBJ_XDG_POPUP: return "xdg_popup";
	case DTW_OBJ_POSITIONER: return "xdg_positioner";
	case DTW_OBJ_DECORATION_MANAGER: return "zxdg_decoration_manager_v1";
	case DTW_OBJ_DECORATION: return "zxdg_toplevel_decoration_v1";
	case DTW_OBJ_VIEWPORTER: return "wp_viewporter";
	case DTW_OBJ_VIEWPORT: return "wp_viewport";
	case DTW_OBJ_FRACTIONAL_MANAGER: return "wp_fractional_scale_manager_v1";
	case DTW_OBJ_FRACTIONAL: return "wp_fractional_scale_v1";
	case DTW_OBJ_DATA_DEVICE_MANAGER: return "wl_data_device_manager";
	case DTW_OBJ_DATA_DEVICE: return "wl_data_device";
	case DTW_OBJ_DATA_SOURCE: return "wl_data_source";
	case DTW_OBJ_DATA_OFFER: return "wl_data_offer";
	case DTW_OBJ_REGION: return "wl_region";
	default: return "unknown";
	}
}

static DtwObject *object_find(DtwDisplay *d, uint32_t id)
{
	size_t i;

	if (id == 0)
		return NULL;
	for (i = 0; i < d->n_objects; i++) {
		if (d->objects[i].id == id)
			return &d->objects[i];
	}
	return NULL;
}

static bool object_lookup(DtwDisplay *d, uint32_t id, DtwObject *out)
{
	DtwObject *o = object_find(d, id);

	if (!o)
		return false;
	*out = *o;
	return true;
}

static void object_remove(DtwDisplay *d, uint32_t id)
{
	size_t i;

	for (i = 0; i < d->n_objects; i++) {
		if (d->objects[i].id == id) {
			d->objects[i] = d->objects[--d->n_objects];
			return;
		}
	}
}

static uint32_t alloc_id(DtwDisplay *d)
{
	int tries;

	for (tries = 0; tries < 64; tries++) {
		uint32_t id = d->next_id++;

		if (id == 0) {
			d->next_id = 2;
			continue;
		}
		if (id >= 0xff000000u) {
			errno = EOVERFLOW;
			return 0;
		}
		if (!object_find(d, id))
			return id;
	}
	errno = EAGAIN;
	return 0;
}

static uint32_t object_create(DtwDisplay *d, uint8_t type, void *ptr, uint8_t tag)
{
	uint32_t id;
	DtwObject *o;

	id = alloc_id(d);
	if (!id)
		return 0;
	if (d->n_objects == d->cap_objects) {
		size_t ncap = d->cap_objects ? d->cap_objects * 2 : 32;
		DtwObject *no = realloc(d->objects, ncap * sizeof(*no));
		if (!no) {
			errno = ENOMEM;
			return 0;
		}
		d->objects = no;
		d->cap_objects = ncap;
	}
	o = &d->objects[d->n_objects++];
	o->id = id;
	o->type = type;
	o->tag = tag;
	o->ptr = ptr;
	return id;
}

static uint32_t object_create_fixed(DtwDisplay *d, uint8_t type, void *ptr, uint8_t tag,
				    uint32_t id)
{
	DtwObject *o;

	if (!d || id == 0 || id == 1 || object_find(d, id)) {
		errno = EINVAL;
		return 0;
	}
	if (d->n_objects == d->cap_objects) {
		size_t ncap = d->cap_objects ? d->cap_objects * 2 : 32;
		DtwObject *no = realloc(d->objects, ncap * sizeof(*no));

		if (!no) {
			errno = ENOMEM;
			return 0;
		}
		d->objects = no;
		d->cap_objects = ncap;
	}
	o = &d->objects[d->n_objects++];
	o->id = id;
	o->type = type;
	o->tag = tag;
	o->ptr = ptr;
	if (id >= d->next_id && id < 0xff000000u)
		d->next_id = id + 1;
	return id;
}

static DtwSurface *surface_lookup(DtwDisplay *d, uint32_t id)
{
	DtwObject *o = object_find(d, id);

	if (!o || o->type != DTW_OBJ_SURFACE)
		return NULL;
	return o->ptr;
}

static DtwDataOffer *data_offer_lookup(DtwDisplay *d, uint32_t id)
{
	DtwObject *o;

	if (!d || !id)
		return NULL;
	o = object_find(d, id);
	if (!o || o->type != DTW_OBJ_DATA_OFFER)
		return NULL;
	return o->ptr;
}

static DtwDataSource *data_source_lookup(DtwDisplay *d, uint32_t id)
{
	DtwObject *o;

	if (!d || !id)
		return NULL;
	o = object_find(d, id);
	if (!o || o->type != DTW_OBJ_DATA_SOURCE)
		return NULL;
	return o->ptr;
}

static DtwOutput *output_lookup(DtwDisplay *d, uint32_t id)
{
	DtwObject *o = object_find(d, id);

	if (!o || o->type != DTW_OBJ_OUTPUT)
		return NULL;
	return o->ptr;
}

/* ------------------------------------------------------------------ */
/* Request queueing helpers                                            */
/* ------------------------------------------------------------------ */

static int buf_submit(DtwDisplay *d, DtwWireBuf *buf)
{
	int r = dtw_connection_queue(d->conn, buf);
	int saved = errno;

	dtw_wire_buf_destroy(buf);
	errno = saved;
	return r;
}

static int send_simple(DtwDisplay *d, uint32_t object_id, uint16_t opcode)
{
	DtwWireBuf buf;

	dtw_wire_buf_init(&buf);
	if (dtw_wire_begin(&buf, object_id, opcode) < 0 ||
	    dtw_wire_end(&buf) < 0) {
		int saved = errno;
		dtw_wire_buf_destroy(&buf);
		errno = saved;
		return -1;
	}
	return buf_submit(d, &buf);
}

static int send_uint(DtwDisplay *d, uint32_t object_id, uint16_t opcode, uint32_t value)
{
	DtwWireBuf buf;

	dtw_wire_buf_init(&buf);
	if (dtw_wire_begin(&buf, object_id, opcode) < 0 ||
	    dtw_wire_put_uint32(&buf, value) < 0 ||
	    dtw_wire_end(&buf) < 0) {
		int saved = errno;
		dtw_wire_buf_destroy(&buf);
		errno = saved;
		return -1;
	}
	return buf_submit(d, &buf);
}

static int send_two_ints(DtwDisplay *d, uint32_t object_id, uint16_t opcode,
			 int32_t a, int32_t b)
{
	DtwWireBuf buf;

	dtw_wire_buf_init(&buf);
	if (dtw_wire_begin(&buf, object_id, opcode) < 0 ||
	    dtw_wire_put_int32(&buf, a) < 0 ||
	    dtw_wire_put_int32(&buf, b) < 0 ||
	    dtw_wire_end(&buf) < 0) {
		int saved = errno;
		dtw_wire_buf_destroy(&buf);
		errno = saved;
		return -1;
	}
	return buf_submit(d, &buf);
}

static int send_string(DtwDisplay *d, uint32_t object_id, uint16_t opcode, const char *str)
{
	DtwWireBuf buf;

	dtw_wire_buf_init(&buf);
	if (dtw_wire_begin(&buf, object_id, opcode) < 0 ||
	    dtw_wire_put_string(&buf, str ? str : "") < 0 ||
	    dtw_wire_end(&buf) < 0) {
		int saved = errno;
		dtw_wire_buf_destroy(&buf);
		errno = saved;
		return -1;
	}
	return buf_submit(d, &buf);
}

static int send_new_id(DtwDisplay *d, uint32_t object_id, uint16_t opcode, uint32_t new_id)
{
	return send_uint(d, object_id, opcode, new_id);
}

static int send_registry_bind(DtwDisplay *d, uint32_t name, const char *iface,
			      uint32_t version, uint32_t new_id)
{
	DtwWireBuf buf;

	dtw_wire_buf_init(&buf);
	if (dtw_wire_begin(&buf, d->registry_id, WL_REGISTRY_BIND) < 0 ||
	    dtw_wire_put_uint32(&buf, name) < 0 ||
	    dtw_wire_put_string(&buf, iface) < 0 ||
	    dtw_wire_put_uint32(&buf, version) < 0 ||
	    dtw_wire_put_uint32(&buf, new_id) < 0 ||
	    dtw_wire_end(&buf) < 0) {
		int saved = errno;
		dtw_wire_buf_destroy(&buf);
		errno = saved;
		return -1;
	}
	return buf_submit(d, &buf);
}

/* ------------------------------------------------------------------ */
/* Globals                                                             */
/* ------------------------------------------------------------------ */

static int add_output(DtwDisplay *d, DtwOutput *out)
{
	uint32_t id;

	id = object_create(d, DTW_OBJ_OUTPUT, out, 0);
	if (!id)
		return -1;
	if (d->n_outputs == d->cap_outputs) {
		size_t ncap = d->cap_outputs ? d->cap_outputs * 2 : 4;
		DtwOutput **no = realloc(d->outputs, ncap * sizeof(*no));
		if (!no) {
			object_remove(d, id);
			errno = ENOMEM;
			return -1;
		}
		d->outputs = no;
		d->cap_outputs = ncap;
	}
	if (send_registry_bind(d, out->global_name, "wl_output", out->version, id) < 0) {
		object_remove(d, id);
		return -1;
	}
	out->id = id;
	d->outputs[d->n_outputs++] = out;
	return 0;
}

static int ensure_data_device(DtwDisplay *d)
{
	uint32_t id;
	DtwWireBuf buf;

	if (!d || !d->data_device_manager_id || !d->seat_id || d->data_device_id)
		return 0;
	id = object_create(d, DTW_OBJ_DATA_DEVICE, d, 0);
	if (!id)
		return -1;
	dtw_wire_buf_init(&buf);
	/* wl_data_device_manager.get_data_device(new_id, seat) */
	if (dtw_wire_begin(&buf, d->data_device_manager_id,
			   WL_DATA_DEVICE_MANAGER_GET_DATA_DEVICE) < 0 ||
	    dtw_wire_put_uint32(&buf, id) < 0 ||
	    dtw_wire_put_uint32(&buf, d->seat_id) < 0 ||
	    dtw_wire_end(&buf) < 0) {
		dtw_wire_buf_destroy(&buf);
		object_remove(d, id);
		return -1;
	}
	if (buf_submit(d, &buf) < 0) {
		object_remove(d, id);
		return -1;
	}
	d->data_device_id = id;
	return 0;
}

static int bind_global(DtwDisplay *d, uint32_t name, const char *iface, uint32_t version)
{
	uint32_t v, id;

	if (!iface)
		return 0;
	if (strcmp(iface, "wl_compositor") == 0) {
		if (d->compositor_id)
			return 0;
		v = version < DTW_COMPOSITOR_VERSION ? version : DTW_COMPOSITOR_VERSION;
		id = object_create(d, DTW_OBJ_COMPOSITOR, NULL, 0);
		if (!id)
			return -1;
		if (send_registry_bind(d, name, iface, v, id) < 0) {
			object_remove(d, id);
			return -1;
		}
		d->compositor_id = id;
		d->compositor_version = v;
	} else if (strcmp(iface, "wl_shm") == 0) {
		if (d->shm_id)
			return 0;
		v = version < DTW_SHM_VERSION ? version : DTW_SHM_VERSION;
		id = object_create(d, DTW_OBJ_SHM, NULL, 0);
		if (!id)
			return -1;
		if (send_registry_bind(d, name, iface, v, id) < 0) {
			object_remove(d, id);
			return -1;
		}
		d->shm_id = id;
		d->shm_version = v;
	} else if (strcmp(iface, "xdg_wm_base") == 0) {
		if (d->wm_base_id)
			return 0;
		v = version < DTW_WM_BASE_VERSION ? version : DTW_WM_BASE_VERSION;
		id = object_create(d, DTW_OBJ_WM_BASE, NULL, 0);
		if (!id)
			return -1;
		if (send_registry_bind(d, name, iface, v, id) < 0) {
			object_remove(d, id);
			return -1;
		}
		d->wm_base_id = id;
		d->wm_base_version = v;
	} else if (strcmp(iface, "wl_subcompositor") == 0) {
		if (d->subcompositor_id)
			return 0;
		id = object_create(d, DTW_OBJ_SUBCOMPOSITOR, NULL, 0);
		if (!id)
			return -1;
		if (send_registry_bind(d, name, iface, 1, id) < 0) {
			object_remove(d, id);
			return -1;
		}
		d->subcompositor_id = id;
	} else if (strcmp(iface, "zxdg_decoration_manager_v1") == 0) {
		if (d->decoration_manager_id)
			return 0;
		v = version < 1u ? version : 1u;
		id = object_create(d, DTW_OBJ_DECORATION_MANAGER, NULL, 0);
		if (!id)
			return -1;
		if (send_registry_bind(d, name, iface, v, id) < 0) {
			object_remove(d, id);
			return -1;
		}
		d->decoration_manager_id = id;
	} else if (strcmp(iface, "wp_viewporter") == 0) {
		if (d->viewporter_id)
			return 0;
		id = object_create(d, DTW_OBJ_VIEWPORTER, NULL, 0);
		if (!id)
			return -1;
		if (send_registry_bind(d, name, iface, 1, id) < 0) {
			object_remove(d, id);
			return -1;
		}
		d->viewporter_id = id;
	} else if (strcmp(iface, "wp_fractional_scale_manager_v1") == 0) {
		if (d->fractional_manager_id)
			return 0;
		id = object_create(d, DTW_OBJ_FRACTIONAL_MANAGER, NULL, 0);
		if (!id)
			return -1;
		if (send_registry_bind(d, name, iface, 1, id) < 0) {
			object_remove(d, id);
			return -1;
		}
		d->fractional_manager_id = id;
	} else if (strcmp(iface, "wl_data_device_manager") == 0) {
		if (d->data_device_manager_id)
			return 0;
		v = version < DTW_DATA_DEVICE_MANAGER_VERSION ? version :
		    DTW_DATA_DEVICE_MANAGER_VERSION;
		id = object_create(d, DTW_OBJ_DATA_DEVICE_MANAGER, NULL, 0);
		if (!id)
			return -1;
		if (send_registry_bind(d, name, iface, v, id) < 0) {
			object_remove(d, id);
			return -1;
		}
		d->data_device_manager_id = id;
		d->data_device_manager_version = v;
		if (ensure_data_device(d) < 0)
			return -1;
	} else if (strcmp(iface, "wl_seat") == 0) {
		if (d->seat_id)
			return 0;
		v = version < DTW_SEAT_VERSION ? version : DTW_SEAT_VERSION;
		id = object_create(d, DTW_OBJ_SEAT, d, 0);
		if (!id)
			return -1;
		if (send_registry_bind(d, name, iface, v, id) < 0) {
			object_remove(d, id);
			return -1;
		}
		d->seat_id = id;
		d->seat_version = v;
		d->seat_global_name = name;
		d->has_seat = true;
		if (ensure_data_device(d) < 0)
			return -1;
	} else if (strcmp(iface, "wl_output") == 0) {
		DtwOutput *out;
		v = version < DTW_OUTPUT_VERSION ? version : DTW_OUTPUT_VERSION;
		out = calloc(1, sizeof(*out));
		if (!out) {
			errno = ENOMEM;
			return -1;
		}
		out->display = d;
		out->global_name = name;
		out->version = v;
		out->scale = 1;
		snprintf(out->model, sizeof(out->model), "Wayland Output");
		if (add_output(d, out) < 0) {
			int saved = errno;
			free(out);
			errno = saved;
			return -1;
		}
	}
	return 0;
}

/* ------------------------------------------------------------------ */
/* Seat devices                                                        */
/* ------------------------------------------------------------------ */

static int create_seat_device(DtwDisplay *d, uint8_t type, uint16_t opcode, uint32_t *slot)
{
	uint32_t id;

	if (*slot)
		return 0;
	id = object_create(d, type, d, 0);
	if (!id)
		return -1;
	if (send_new_id(d, d->seat_id, opcode, id) < 0) {
		int saved = errno;
		object_remove(d, id);
		errno = saved;
		return -1;
	}
	*slot = id;
	return 0;
}

static int release_seat_device(DtwDisplay *d, uint32_t *slot, uint16_t release_opcode)
{
	uint32_t id = *slot;

	if (!id)
		return 0;
	/* release requests exist since version 3 of the seat child objects. */
	if (d->seat_version >= 3) {
		if (send_simple(d, id, release_opcode) < 0)
			return -1;
		object_remove(d, id);
		*slot = 0;
	}
	/* Older seats cannot release: keep the object so its events (and any
	 * keymap fd) are still decoded, and simply stop using it. */
	return 0;
}

static int seat_sync_devices(DtwDisplay *d)
{
	bool want;

	want = (d->seat_caps & DTW_SEAT_CAPABILITY_POINTER) != 0;
	if (want && !d->pointer_id) {
		if (create_seat_device(d, DTW_OBJ_POINTER, WL_SEAT_GET_POINTER, &d->pointer_id) < 0)
			return -1;
	} else if (!want && d->pointer_id) {
		if (release_seat_device(d, &d->pointer_id, WL_POINTER_RELEASE) < 0)
			return -1;
	}

	want = (d->seat_caps & DTW_SEAT_CAPABILITY_KEYBOARD) != 0;
	if (want && !d->keyboard_id) {
		if (create_seat_device(d, DTW_OBJ_KEYBOARD, WL_SEAT_GET_KEYBOARD, &d->keyboard_id) < 0)
			return -1;
	} else if (!want && d->keyboard_id) {
		if (release_seat_device(d, &d->keyboard_id, WL_KEYBOARD_RELEASE) < 0)
			return -1;
	}

	want = (d->seat_caps & DTW_SEAT_CAPABILITY_TOUCH) != 0;
	if (want && !d->touch_id) {
		if (create_seat_device(d, DTW_OBJ_TOUCH, WL_SEAT_GET_TOUCH, &d->touch_id) < 0)
			return -1;
	} else if (!want && d->touch_id) {
		if (release_seat_device(d, &d->touch_id, WL_TOUCH_RELEASE) < 0)
			return -1;
	}
	return 0;
}

/* ------------------------------------------------------------------ */
/* SHM buffers and surface painting                                    */
/* ------------------------------------------------------------------ */

static int create_anonymous_file(const char *name, size_t size)
{
	int fd;

	fd = memfd_create(name, MFD_CLOEXEC);
	if (fd < 0 && errno == ENOSYS) {
		const char *dir = getenv("XDG_RUNTIME_DIR");
		char path[PATH_MAX];

		if (!dir || !*dir)
			dir = "/tmp";
		snprintf(path, sizeof(path), "%s/dtk-wayland-XXXXXX", dir);
		fd = mkostemp(path, O_CLOEXEC);
		if (fd >= 0)
			unlink(path);
	}
	if (fd < 0)
		return -1;
	if (ftruncate(fd, (off_t)size) < 0) {
		int saved = errno;
		close(fd);
		errno = saved;
		return -1;
	}
	return fd;
}

static void buffer_free_mapping(DtwShmBuffer *b)
{
	if (b->drawable.data && b->size)
		munmap(b->drawable.data, b->size);
	b->drawable.data = NULL;
}

static void buffer_destroy_now(DtwDisplay *d, DtwShmBuffer *b, bool send_destroy)
{
	if (b->id) {
		if (send_destroy)
			send_simple(d, b->id, WL_BUFFER_DESTROY);
		object_remove(d, b->id);
	}
	buffer_free_mapping(b);
	free(b);
}

static void surface_remove_buffer_ptr(DtwSurface *s, DtwShmBuffer *b)
{
	size_t i;

	for (i = 0; i < s->n_buffers; i++) {
		if (s->buffers[i] == b) {
			s->buffers[i] = s->buffers[--s->n_buffers];
			return;
		}
	}
}

static void surface_prune_buffers(DtwSurface *s)
{
	uint32_t format = s->alpha ? DTW_FORMAT_ARGB8888 : DTW_FORMAT_XRGB8888;
	size_t i = 0;

	while (i < s->n_buffers) {
		DtwShmBuffer *b = s->buffers[i];

		if (b->drawable.width == s->width &&
		    b->drawable.height == s->height &&
		    b->drawable.format == format) {
			i++;
			continue;
		}
		if (b->busy) {
			b->retired = true;
			i++;
			continue;
		}
		if (s->current == b)
			s->current = NULL;
		buffer_destroy_now(s->display, b, true);
		s->buffers[i] = s->buffers[--s->n_buffers];
	}
}

static DtwShmBuffer *surface_create_buffer(DtwSurface *s)
{
	DtwDisplay *d = s->display;
	DtwShmBuffer *b;
	DtwWireBuf buf;
	uint32_t format = s->alpha ? DTW_FORMAT_ARGB8888 : DTW_FORMAT_XRGB8888;
	uint32_t pool_id, buffer_id;
	uint64_t stride64, size64;
	size_t stride, size;
	int fd = -1;
	uint8_t *map;

	if (!d->shm_id) {
		errno = ENOTSUP;
		return NULL;
	}
	if (format == DTW_FORMAT_XRGB8888 && !d->xrgb8888) {
		errno = ENOTSUP;
		return NULL;
	}
	if (format == DTW_FORMAT_ARGB8888 && !d->argb8888) {
		errno = ENOTSUP;
		return NULL;
	}
	if (s->width == 0 || s->height == 0 ||
	    s->width > DTW_MAX_SURFACE_DIM || s->height > DTW_MAX_SURFACE_DIM) {
		errno = EOVERFLOW;
		return NULL;
	}
	stride64 = (uint64_t)s->width * 4u;
	size64 = stride64 * (uint64_t)s->height;
	if (stride64 > INT32_MAX || size64 > INT32_MAX) {
		errno = EOVERFLOW;
		return NULL;
	}
	stride = (size_t)stride64;
	size = (size_t)size64;

	if (s->n_buffers == s->cap_buffers) {
		size_t ncap = s->cap_buffers ? s->cap_buffers * 2 : 4;
		DtwShmBuffer **nb = realloc(s->buffers, ncap * sizeof(*nb));
		if (!nb) {
			errno = ENOMEM;
			return NULL;
		}
		s->buffers = nb;
		s->cap_buffers = ncap;
	}

	fd = create_anonymous_file("dtk-wayland-shm", size);
	if (fd < 0)
		return NULL;
	map = mmap(NULL, size, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
	if (map == MAP_FAILED) {
		int saved = errno;
		close(fd);
		errno = saved;
		return NULL;
	}

	b = calloc(1, sizeof(*b));
	if (!b) {
		int saved = errno;
		munmap(map, size);
		close(fd);
		errno = saved;
		return NULL;
	}
	b->owner = s;
	b->size = size;
	b->drawable.data = map;
	b->drawable.width = s->width;
	b->drawable.height = s->height;
	b->drawable.stride = (uint32_t)stride;
	b->drawable.format = format;

	pool_id = alloc_id(d);
	if (!pool_id) {
		buffer_free_mapping(b);
		free(b);
		close(fd);
		return NULL;
	}
	buffer_id = object_create(d, DTW_OBJ_BUFFER, b, 0);
	if (!buffer_id) {
		int saved = errno;
		buffer_free_mapping(b);
		free(b);
		close(fd);
		errno = saved;
		return NULL;
	}
	b->id = buffer_id;

	dtw_wire_buf_init(&buf);
	/* wl_shm.create_pool(new_id, fd, int size) */
	if (dtw_wire_begin(&buf, d->shm_id, WL_SHM_CREATE_POOL) < 0 ||
	    dtw_wire_put_uint32(&buf, pool_id) < 0 ||
	    dtw_wire_put_fd(&buf, fd) < 0 ||
	    dtw_wire_put_int32(&buf, (int32_t)size) < 0 ||
	    dtw_wire_end(&buf) < 0)
		goto out_fail;
	/* wl_shm_pool.create_buffer(new_id, offset, width, height, stride, format) */
	if (dtw_wire_begin(&buf, pool_id, WL_SHM_POOL_CREATE_BUFFER) < 0 ||
	    dtw_wire_put_uint32(&buf, buffer_id) < 0 ||
	    dtw_wire_put_int32(&buf, 0) < 0 ||
	    dtw_wire_put_int32(&buf, (int32_t)s->width) < 0 ||
	    dtw_wire_put_int32(&buf, (int32_t)s->height) < 0 ||
	    dtw_wire_put_int32(&buf, (int32_t)stride) < 0 ||
	    dtw_wire_put_uint32(&buf, format) < 0 ||
	    dtw_wire_end(&buf) < 0)
		goto out_fail;
	/* wl_shm_pool.destroy() */
	if (dtw_wire_begin(&buf, pool_id, WL_SHM_POOL_DESTROY) < 0 ||
	    dtw_wire_end(&buf) < 0)
		goto out_fail;

	if (buf_submit(d, &buf) < 0)
		goto out_fail_after_submit;
	close(fd);
	s->buffers[s->n_buffers++] = b;
	return b;

out_fail:
	{
		int saved = errno;
		dtw_wire_buf_destroy(&buf);
		close(fd);
		object_remove(d, buffer_id);
		buffer_free_mapping(b);
		free(b);
		errno = saved;
		return NULL;
	}
out_fail_after_submit:
	{
		int saved = errno;
		close(fd);
		object_remove(d, buffer_id);
		buffer_free_mapping(b);
		free(b);
		errno = saved;
		return NULL;
	}
}

/* ------------------------------------------------------------------ */
/* Surface configure / lifecycle                                       */
/* ------------------------------------------------------------------ */

static void surface_apply_configure(DtwSurface *s, bool resized)
{
	if (s->role == DTW_ROLE_POPUP && s->has_popup_configure) {
		if (s->popup_width > 0 && s->popup_height > 0) {
			s->width = s->popup_width;
			s->height = s->popup_height;
		} else if (s->pending_has_size) {
			s->width = s->pending_width;
			s->height = s->pending_height;
		}
		if (!s->configured)
			s->configured = true;
		resized = true;
		s->has_popup_configure = false;
		s->pending_has_size = false;
		s->last_configure_explicit = false;
		surface_prune_buffers(s);
		if (s->display->callbacks.popup_configure)
			s->display->callbacks.popup_configure(s->display->callback_data, s,
							      s->popup_x, s->popup_y,
							      s->width, s->height);
		if (s->display->callbacks.surface_configure)
			s->display->callbacks.surface_configure(s->display->callback_data, s,
							       s->width, s->height, 0);
		return;
	}
	bool explicit_size = s->pending_has_size;

	if (!s->configured) {
		if (s->pending_has_size) {
			s->width = s->pending_width;
			s->height = s->pending_height;
		} else {
			s->width = s->requested_width;
			s->height = s->requested_height;
		}
		s->configured = true;
		resized = true;
	} else if (s->pending_has_size &&
		   (s->pending_width != s->width || s->pending_height != s->height)) {
		s->width = s->pending_width;
		s->height = s->pending_height;
		resized = true;
	}
	s->last_configure_explicit = explicit_size;
	s->states = s->pending_states;
	s->pending_states = s->states;
	s->pending_has_size = false;
	if (resized)
		surface_prune_buffers(s);
	if (s->display->callbacks.surface_configure)
		s->display->callbacks.surface_configure(s->display->callback_data, s,
						       s->width, s->height, s->states);
}

static void set_error_text(char *errbuf, size_t errlen, const char *fmt, ...)
	__attribute__((format(printf, 3, 4)));

static void set_error_text(char *errbuf, size_t errlen, const char *fmt, ...)
{
	va_list ap;

	if (!errbuf || errlen == 0)
		return;
	va_start(ap, fmt);
	vsnprintf(errbuf, errlen, fmt, ap);
	va_end(ap);
}

DtwSurface *dtw_surface_new(DtwDisplay *display, const DtwSurfaceConfig *config,
			    char *errbuf, size_t errlen)
{
	DtwDisplay *d = display;
	DtwSurface *s;
	DtwWireBuf buf;
	const char *title, *app_id;

	if (!d || !config) {
		set_error_text(errbuf, errlen, "invalid arguments");
		errno = EINVAL;
		return NULL;
	}
	if (config->width == 0 || config->height == 0 ||
	    config->width > DTW_MAX_SURFACE_DIM || config->height > DTW_MAX_SURFACE_DIM) {
		set_error_text(errbuf, errlen, "invalid surface size");
		errno = EINVAL;
		return NULL;
	}
	if (d->failed) {
		const char *msg = dtw_display_get_error_message(d);
		set_error_text(errbuf, errlen, "%s", msg ? msg : "Wayland display error");
		errno = d->last_errno ? d->last_errno : EIO;
		return NULL;
	}
	if (!d->compositor_id || !d->shm_id || !d->wm_base_id) {
		set_error_text(errbuf, errlen, "required Wayland globals are not bound");
		errno = ENOTSUP;
		return NULL;
	}
	if (d->n_surfaces == d->cap_surfaces) {
		size_t ncap = d->cap_surfaces ? d->cap_surfaces * 2 : 4;
		DtwSurface **ns = realloc(d->surfaces, ncap * sizeof(*ns));

		if (!ns) {
			int saved = errno;
			set_error_text(errbuf, errlen, "out of memory");
			errno = saved;
			return NULL;
		}
		d->surfaces = ns;
		d->cap_surfaces = ncap;
	}
	s = calloc(1, sizeof(*s));
	if (!s) {
		int saved = errno;
		set_error_text(errbuf, errlen, "out of memory");
		errno = saved;
		return NULL;
	}
	s->display = d;
	s->role = DTW_ROLE_TOPLEVEL;
	s->requested_width = config->width;
	s->requested_height = config->height;
	s->width = config->width;
	s->height = config->height;
	s->alpha = config->alpha;
	s->want_decorations = config->server_decorations;
	s->buffer_scale = 1;
	title = config->title ? config->title : "";
	app_id = config->app_id ? config->app_id : "";

	s->surface_id = object_create(d, DTW_OBJ_SURFACE, s, 0);
	if (!s->surface_id)
		goto fail;
	s->xdg_surface_id = object_create(d, DTW_OBJ_XDG_SURFACE, s, 0);
	if (!s->xdg_surface_id)
		goto fail_objects;
	s->toplevel_id = object_create(d, DTW_OBJ_XDG_TOPLEVEL, s, 0);
	if (!s->toplevel_id)
		goto fail_objects;
	if (d->viewporter_id) {
		s->viewport_id = object_create(d, DTW_OBJ_VIEWPORT, s, 0);
		if (!s->viewport_id)
			goto fail_objects;
	}
	if (d->fractional_manager_id) {
		s->fractional_id = object_create(d, DTW_OBJ_FRACTIONAL, s, 0);
		if (!s->fractional_id)
			goto fail_objects;
	}
	if (d->decoration_manager_id) {
		s->decoration_id = object_create(d, DTW_OBJ_DECORATION, s, 0);
		if (!s->decoration_id)
			goto fail_objects;
	}

	dtw_wire_buf_init(&buf);
	/* New object IDs must appear in the wire stream in increasing order. */
	if (dtw_wire_begin(&buf, d->compositor_id, WL_COMPOSITOR_CREATE_SURFACE) < 0 ||
	    dtw_wire_put_uint32(&buf, s->surface_id) < 0 ||
	    dtw_wire_end(&buf) < 0)
		goto fail_buf;
	if (dtw_wire_begin(&buf, d->wm_base_id, XDG_WM_BASE_GET_XDG_SURFACE) < 0 ||
	    dtw_wire_put_uint32(&buf, s->xdg_surface_id) < 0 ||
	    dtw_wire_put_uint32(&buf, s->surface_id) < 0 ||
	    dtw_wire_end(&buf) < 0)
		goto fail_buf;
	if (dtw_wire_begin(&buf, s->xdg_surface_id, XDG_SURFACE_GET_TOPLEVEL) < 0 ||
	    dtw_wire_put_uint32(&buf, s->toplevel_id) < 0 ||
	    dtw_wire_end(&buf) < 0)
		goto fail_buf;
	if (s->viewport_id &&
	    (dtw_wire_begin(&buf, d->viewporter_id, WP_VIEWPORTER_GET_VIEWPORT) < 0 ||
	     dtw_wire_put_uint32(&buf, s->viewport_id) < 0 ||
	     dtw_wire_put_uint32(&buf, s->surface_id) < 0 ||
	     dtw_wire_end(&buf) < 0))
		goto fail_buf;
	if (s->fractional_id &&
	    (dtw_wire_begin(&buf, d->fractional_manager_id,
			    WP_FRACTIONAL_SCALE_MANAGER_GET_FRACTIONAL_SCALE) < 0 ||
	     dtw_wire_put_uint32(&buf, s->fractional_id) < 0 ||
	     dtw_wire_put_uint32(&buf, s->surface_id) < 0 ||
	     dtw_wire_end(&buf) < 0))
		goto fail_buf;
	if (s->decoration_id &&
	    (dtw_wire_begin(&buf, d->decoration_manager_id,
			    ZXDG_DECORATION_MANAGER_GET_TOPLEVEL_DECORATION) < 0 ||
	     dtw_wire_put_uint32(&buf, s->decoration_id) < 0 ||
	     dtw_wire_put_uint32(&buf, s->toplevel_id) < 0 ||
	     dtw_wire_end(&buf) < 0 ||
	     dtw_wire_begin(&buf, s->decoration_id, ZXDG_TOPLEVEL_DECORATION_SET_MODE) < 0 ||
	     dtw_wire_put_uint32(&buf, s->want_decorations ? DTW_DECORATION_SERVER_SIDE :
							     DTW_DECORATION_CLIENT_SIDE) < 0 ||
	     dtw_wire_end(&buf) < 0))
		goto fail_buf;
	if (dtw_wire_begin(&buf, s->toplevel_id, XDG_TOPLEVEL_SET_TITLE) < 0 ||
	    dtw_wire_put_string(&buf, title) < 0 ||
	    dtw_wire_end(&buf) < 0)
		goto fail_buf;
	if (dtw_wire_begin(&buf, s->toplevel_id, XDG_TOPLEVEL_SET_APP_ID) < 0 ||
	    dtw_wire_put_string(&buf, app_id) < 0 ||
	    dtw_wire_end(&buf) < 0)
		goto fail_buf;
	/* Initial unconfigured commit requests the first xdg_surface.configure. */
	if (dtw_wire_begin(&buf, s->surface_id, WL_SURFACE_COMMIT) < 0 ||
	    dtw_wire_end(&buf) < 0)
		goto fail_buf;
	if (buf_submit(d, &buf) < 0) {
		int saved = errno;
		set_error_text(errbuf, errlen, "cannot queue surface requests: %s", strerror(saved));
		if (s->decoration_id)
			object_remove(d, s->decoration_id);
		if (s->fractional_id)
			object_remove(d, s->fractional_id);
		if (s->viewport_id)
			object_remove(d, s->viewport_id);
		object_remove(d, s->toplevel_id);
		object_remove(d, s->xdg_surface_id);
		object_remove(d, s->surface_id);
		free(s);
		errno = saved;
		return NULL;
	}
	d->surfaces[d->n_surfaces++] = s;
	return s;

fail_buf:
	{
		int saved = errno;
		dtw_wire_buf_destroy(&buf);
		set_error_text(errbuf, errlen, "cannot build surface requests: %s", strerror(saved));
		if (s->decoration_id)
			object_remove(d, s->decoration_id);
		if (s->fractional_id)
			object_remove(d, s->fractional_id);
		if (s->viewport_id)
			object_remove(d, s->viewport_id);
		object_remove(d, s->toplevel_id);
		object_remove(d, s->xdg_surface_id);
		object_remove(d, s->surface_id);
		free(s);
		errno = saved;
		return NULL;
	}
fail_objects:
	{
		int saved = errno;
		if (s->decoration_id)
			object_remove(d, s->decoration_id);
		if (s->fractional_id)
			object_remove(d, s->fractional_id);
		if (s->viewport_id)
			object_remove(d, s->viewport_id);
		if (s->toplevel_id)
			object_remove(d, s->toplevel_id);
		if (s->xdg_surface_id)
			object_remove(d, s->xdg_surface_id);
		if (s->surface_id)
			object_remove(d, s->surface_id);
		set_error_text(errbuf, errlen, "cannot allocate object: %s", strerror(saved));
		free(s);
		errno = saved;
		return NULL;
	}
fail:
	{
		int saved = errno;
		if (s->surface_id)
			object_remove(d, s->surface_id);
		set_error_text(errbuf, errlen, "cannot allocate object: %s", strerror(saved));
		free(s);
		errno = saved;
		return NULL;
	}
}

static int popup_build_positioner_requests(DtwDisplay *d, DtwWireBuf *buf, uint32_t pos_id,
					   const DtwPopupConfig *cfg)
{
	uint32_t anchor = cfg->anchor <= DTW_POPUP_BOTTOM_RIGHT ? cfg->anchor : DTW_POPUP_NONE;
	uint32_t gravity = cfg->gravity <= DTW_POPUP_BOTTOM_RIGHT ? cfg->gravity : DTW_POPUP_NONE;

	if (dtw_wire_begin(buf, pos_id, XDG_POSITIONER_SET_SIZE) < 0 ||
	    dtw_wire_put_int32(buf, (int32_t)cfg->width) < 0 ||
	    dtw_wire_put_int32(buf, (int32_t)cfg->height) < 0 ||
	    dtw_wire_end(buf) < 0)
		return -1;
	if (dtw_wire_begin(buf, pos_id, XDG_POSITIONER_SET_ANCHOR_RECT) < 0 ||
	    dtw_wire_put_int32(buf, cfg->anchor_x) < 0 ||
	    dtw_wire_put_int32(buf, cfg->anchor_y) < 0 ||
	    dtw_wire_put_int32(buf, (int32_t)cfg->anchor_width) < 0 ||
	    dtw_wire_put_int32(buf, (int32_t)cfg->anchor_height) < 0 ||
	    dtw_wire_end(buf) < 0)
		return -1;
	if (dtw_wire_begin(buf, pos_id, XDG_POSITIONER_SET_ANCHOR) < 0 ||
	    dtw_wire_put_uint32(buf, anchor) < 0 ||
	    dtw_wire_end(buf) < 0)
		return -1;
	if (dtw_wire_begin(buf, pos_id, XDG_POSITIONER_SET_GRAVITY) < 0 ||
	    dtw_wire_put_uint32(buf, gravity) < 0 ||
	    dtw_wire_end(buf) < 0)
		return -1;
	if (dtw_wire_begin(buf, pos_id, XDG_POSITIONER_SET_CONSTRAINT_ADJUSTMENT) < 0 ||
	    dtw_wire_put_uint32(buf, cfg->constraint_adjustment) < 0 ||
	    dtw_wire_end(buf) < 0)
		return -1;
	if (dtw_wire_begin(buf, pos_id, XDG_POSITIONER_SET_OFFSET) < 0 ||
	    dtw_wire_put_int32(buf, cfg->offset_x) < 0 ||
	    dtw_wire_put_int32(buf, cfg->offset_y) < 0 ||
	    dtw_wire_end(buf) < 0)
		return -1;
	if (d->wm_base_version >= 3u) {
		if (cfg->reactive &&
		    (dtw_wire_begin(buf, pos_id, XDG_POSITIONER_SET_REACTIVE) < 0 ||
		     dtw_wire_end(buf) < 0))
			return -1;
		if ((cfg->parent_width > 0 || cfg->parent_height > 0) &&
		    (dtw_wire_begin(buf, pos_id, XDG_POSITIONER_SET_PARENT_SIZE) < 0 ||
		     dtw_wire_put_int32(buf, cfg->parent_width) < 0 ||
		     dtw_wire_put_int32(buf, cfg->parent_height) < 0 ||
		     dtw_wire_end(buf) < 0))
			return -1;
		if (cfg->parent_configure &&
		    (dtw_wire_begin(buf, pos_id, XDG_POSITIONER_SET_PARENT_CONFIGURE) < 0 ||
		     dtw_wire_put_uint32(buf, cfg->parent_configure) < 0 ||
		     dtw_wire_end(buf) < 0))
			return -1;
	}
	return 0;
}

void dtw_popup_config_init(DtwPopupConfig *config, uint32_t width, uint32_t height)
{
	if (!config)
		return;
	memset(config, 0, sizeof(*config));
	config->width = width;
	config->height = height;
	config->anchor_width = 1;
	config->anchor_height = 1;
	config->anchor = DTW_POPUP_TOP_LEFT;
	config->gravity = DTW_POPUP_BOTTOM_RIGHT;
}

static void surface_remove_obj_id(DtwDisplay *d, uint32_t *id)
{
	if (*id) {
		object_remove(d, *id);
		*id = 0;
	}
}

DtwSurface *dtw_surface_new_popup(DtwDisplay *display, DtwSurface *parent,
				  const DtwPopupConfig *config, char *errbuf, size_t errlen)
{
	DtwDisplay *d = display;
	DtwSurface *s;
	DtwWireBuf buf;
	uint32_t pos_id = 0;

	if (!d || !parent || !config || parent->display != d) {
		set_error_text(errbuf, errlen, "invalid popup arguments");
		errno = EINVAL;
		return NULL;
	}
	if (config->width == 0 || config->height == 0 ||
	    config->width > DTW_MAX_SURFACE_DIM || config->height > DTW_MAX_SURFACE_DIM) {
		set_error_text(errbuf, errlen, "invalid popup size");
		errno = EINVAL;
		return NULL;
	}
	if (d->failed || !d->compositor_id || !d->shm_id || !d->wm_base_id ||
	    !parent->xdg_surface_id) {
		set_error_text(errbuf, errlen, "parent or required Wayland globals unavailable");
		errno = d->failed ? (d->last_errno ? d->last_errno : EIO) : ENOTSUP;
		return NULL;
	}
	if (d->n_surfaces == d->cap_surfaces) {
		size_t ncap = d->cap_surfaces ? d->cap_surfaces * 2 : 4;
		DtwSurface **ns = realloc(d->surfaces, ncap * sizeof(*ns));

		if (!ns) {
			set_error_text(errbuf, errlen, "out of memory");
			errno = ENOMEM;
			return NULL;
		}
		d->surfaces = ns;
		d->cap_surfaces = ncap;
	}
	s = calloc(1, sizeof(*s));
	if (!s) {
		set_error_text(errbuf, errlen, "out of memory");
		errno = ENOMEM;
		return NULL;
	}
	s->display = d;
	s->role = DTW_ROLE_POPUP;
	s->parent = parent;
	s->requested_width = config->width;
	s->requested_height = config->height;
	s->width = config->width;
	s->height = config->height;
	s->alpha = true;
	s->buffer_scale = 1;

	s->surface_id = object_create(d, DTW_OBJ_SURFACE, s, 0);
	if (!s->surface_id)
		goto fail;
	s->xdg_surface_id = object_create(d, DTW_OBJ_XDG_SURFACE, s, 0);
	if (!s->xdg_surface_id)
		goto fail;
	pos_id = object_create(d, DTW_OBJ_POSITIONER, NULL, 0);
	if (!pos_id)
		goto fail;
	s->popup_id = object_create(d, DTW_OBJ_XDG_POPUP, s, 0);
	if (!s->popup_id)
		goto fail;
	if (d->viewporter_id) {
		s->viewport_id = object_create(d, DTW_OBJ_VIEWPORT, s, 0);
		if (!s->viewport_id)
			goto fail;
	}
	if (d->fractional_manager_id) {
		s->fractional_id = object_create(d, DTW_OBJ_FRACTIONAL, s, 0);
		if (!s->fractional_id)
			goto fail;
	}

	dtw_wire_buf_init(&buf);
	if (dtw_wire_begin(&buf, d->compositor_id, WL_COMPOSITOR_CREATE_SURFACE) < 0 ||
	    dtw_wire_put_uint32(&buf, s->surface_id) < 0 ||
	    dtw_wire_end(&buf) < 0)
		goto fail_buf;
	if (dtw_wire_begin(&buf, d->wm_base_id, XDG_WM_BASE_GET_XDG_SURFACE) < 0 ||
	    dtw_wire_put_uint32(&buf, s->xdg_surface_id) < 0 ||
	    dtw_wire_put_uint32(&buf, s->surface_id) < 0 ||
	    dtw_wire_end(&buf) < 0)
		goto fail_buf;
	if (dtw_wire_begin(&buf, d->wm_base_id, XDG_WM_BASE_CREATE_POSITIONER) < 0 ||
	    dtw_wire_put_uint32(&buf, pos_id) < 0 ||
	    dtw_wire_end(&buf) < 0)
		goto fail_buf;
	if (popup_build_positioner_requests(d, &buf, pos_id, config) < 0)
		goto fail_buf;
	if (dtw_wire_begin(&buf, s->xdg_surface_id, XDG_SURFACE_GET_POPUP) < 0 ||
	    dtw_wire_put_uint32(&buf, s->popup_id) < 0 ||
	    dtw_wire_put_uint32(&buf, parent->xdg_surface_id) < 0 ||
	    dtw_wire_put_uint32(&buf, pos_id) < 0 ||
	    dtw_wire_end(&buf) < 0)
		goto fail_buf;
	if (s->viewport_id &&
	    (dtw_wire_begin(&buf, d->viewporter_id, WP_VIEWPORTER_GET_VIEWPORT) < 0 ||
	     dtw_wire_put_uint32(&buf, s->viewport_id) < 0 ||
	     dtw_wire_put_uint32(&buf, s->surface_id) < 0 ||
	     dtw_wire_end(&buf) < 0))
		goto fail_buf;
	if (s->fractional_id &&
	    (dtw_wire_begin(&buf, d->fractional_manager_id,
			    WP_FRACTIONAL_SCALE_MANAGER_GET_FRACTIONAL_SCALE) < 0 ||
	     dtw_wire_put_uint32(&buf, s->fractional_id) < 0 ||
	     dtw_wire_put_uint32(&buf, s->surface_id) < 0 ||
	     dtw_wire_end(&buf) < 0))
		goto fail_buf;
	if (dtw_wire_begin(&buf, pos_id, XDG_POSITIONER_DESTROY) < 0 ||
	    dtw_wire_end(&buf) < 0)
		goto fail_buf;
	if (dtw_wire_begin(&buf, s->surface_id, WL_SURFACE_COMMIT) < 0 ||
	    dtw_wire_end(&buf) < 0)
		goto fail_buf;
	if (buf_submit(d, &buf) < 0) {
		int saved = errno;

		object_remove(d, pos_id);
		surface_remove_obj_id(d, &s->fractional_id);
		surface_remove_obj_id(d, &s->viewport_id);
		surface_remove_obj_id(d, &s->popup_id);
		surface_remove_obj_id(d, &s->xdg_surface_id);
		surface_remove_obj_id(d, &s->surface_id);
		free(s);
		set_error_text(errbuf, errlen, "cannot queue popup requests: %s", strerror(saved));
		errno = saved;
		return NULL;
	}
	object_remove(d, pos_id);
	d->surfaces[d->n_surfaces++] = s;
	return s;

fail_buf:
	{
		int saved = errno;

		dtw_wire_buf_destroy(&buf);
		set_error_text(errbuf, errlen, "cannot build popup requests: %s", strerror(saved));
		errno = saved;
		goto fail_cleanup;
	}
fail:
	{
		int saved = errno;

		set_error_text(errbuf, errlen, "cannot allocate popup object: %s", strerror(saved));
		errno = saved;
		goto fail_cleanup;
	}
fail_cleanup:
	if (pos_id)
		object_remove(d, pos_id);
	surface_remove_obj_id(d, &s->fractional_id);
	surface_remove_obj_id(d, &s->viewport_id);
	surface_remove_obj_id(d, &s->popup_id);
	surface_remove_obj_id(d, &s->xdg_surface_id);
	surface_remove_obj_id(d, &s->surface_id);
	free(s);
	return NULL;
}

DtwSurface *dtw_surface_new_subsurface(DtwDisplay *display, DtwSurface *parent,
				       uint32_t width, uint32_t height, bool alpha,
				       char *errbuf, size_t errlen)
{
	DtwDisplay *d = display;
	DtwSurface *s;
	DtwWireBuf buf;

	if (!d || !parent || parent->display != d) {
		set_error_text(errbuf, errlen, "invalid subsurface arguments");
		errno = EINVAL;
		return NULL;
	}
	if (width == 0 || height == 0 || width > DTW_MAX_SURFACE_DIM ||
	    height > DTW_MAX_SURFACE_DIM) {
		set_error_text(errbuf, errlen, "invalid subsurface size");
		errno = EINVAL;
		return NULL;
	}
	if (d->failed || !d->compositor_id || !d->shm_id || !d->subcompositor_id) {
		set_error_text(errbuf, errlen,
			       "wl_subcompositor or required Wayland globals unavailable");
		errno = d->failed ? (d->last_errno ? d->last_errno : EIO) : ENOTSUP;
		return NULL;
	}
	if (d->n_surfaces == d->cap_surfaces) {
		size_t ncap = d->cap_surfaces ? d->cap_surfaces * 2 : 4;
		DtwSurface **ns = realloc(d->surfaces, ncap * sizeof(*ns));

		if (!ns) {
			set_error_text(errbuf, errlen, "out of memory");
			errno = ENOMEM;
			return NULL;
		}
		d->surfaces = ns;
		d->cap_surfaces = ncap;
	}
	s = calloc(1, sizeof(*s));
	if (!s) {
		set_error_text(errbuf, errlen, "out of memory");
		errno = ENOMEM;
		return NULL;
	}
	s->display = d;
	s->role = DTW_ROLE_SUBSURFACE;
	s->parent = parent;
	s->requested_width = width;
	s->requested_height = height;
	s->width = width;
	s->height = height;
	s->alpha = alpha;
	s->configured = true;
	s->buffer_scale = 1;

	s->surface_id = object_create(d, DTW_OBJ_SURFACE, s, 0);
	if (!s->surface_id)
		goto fail;
	s->subsurface_id = object_create(d, DTW_OBJ_SUBSURFACE, s, 0);
	if (!s->subsurface_id)
		goto fail;
	if (d->viewporter_id) {
		s->viewport_id = object_create(d, DTW_OBJ_VIEWPORT, s, 0);
		if (!s->viewport_id)
			goto fail;
	}
	if (d->fractional_manager_id) {
		s->fractional_id = object_create(d, DTW_OBJ_FRACTIONAL, s, 0);
		if (!s->fractional_id)
			goto fail;
	}

	dtw_wire_buf_init(&buf);
	if (dtw_wire_begin(&buf, d->compositor_id, WL_COMPOSITOR_CREATE_SURFACE) < 0 ||
	    dtw_wire_put_uint32(&buf, s->surface_id) < 0 ||
	    dtw_wire_end(&buf) < 0)
		goto fail_buf;
	if (dtw_wire_begin(&buf, d->subcompositor_id, WL_SUBCOMPOSITOR_GET_SUBSURFACE) < 0 ||
	    dtw_wire_put_uint32(&buf, s->subsurface_id) < 0 ||
	    dtw_wire_put_uint32(&buf, s->surface_id) < 0 ||
	    dtw_wire_put_uint32(&buf, parent->surface_id) < 0 ||
	    dtw_wire_end(&buf) < 0)
		goto fail_buf;
	if (s->viewport_id &&
	    (dtw_wire_begin(&buf, d->viewporter_id, WP_VIEWPORTER_GET_VIEWPORT) < 0 ||
	     dtw_wire_put_uint32(&buf, s->viewport_id) < 0 ||
	     dtw_wire_put_uint32(&buf, s->surface_id) < 0 ||
	     dtw_wire_end(&buf) < 0))
		goto fail_buf;
	if (s->fractional_id &&
	    (dtw_wire_begin(&buf, d->fractional_manager_id,
			    WP_FRACTIONAL_SCALE_MANAGER_GET_FRACTIONAL_SCALE) < 0 ||
	     dtw_wire_put_uint32(&buf, s->fractional_id) < 0 ||
	     dtw_wire_put_uint32(&buf, s->surface_id) < 0 ||
	     dtw_wire_end(&buf) < 0))
		goto fail_buf;
	if (buf_submit(d, &buf) < 0) {
		int saved = errno;

		surface_remove_obj_id(d, &s->fractional_id);
		surface_remove_obj_id(d, &s->viewport_id);
		surface_remove_obj_id(d, &s->subsurface_id);
		surface_remove_obj_id(d, &s->surface_id);
		free(s);
		set_error_text(errbuf, errlen, "cannot queue subsurface requests: %s",
			       strerror(saved));
		errno = saved;
		return NULL;
	}
	d->surfaces[d->n_surfaces++] = s;
	return s;

fail_buf:
	{
		int saved = errno;

		dtw_wire_buf_destroy(&buf);
		set_error_text(errbuf, errlen, "cannot build subsurface requests: %s",
			       strerror(saved));
		errno = saved;
		goto fail_cleanup;
	}
fail:
	{
		int saved = errno;

		set_error_text(errbuf, errlen, "cannot allocate subsurface object: %s",
			       strerror(saved));
		errno = saved;
		goto fail_cleanup;
	}
fail_cleanup:
	surface_remove_obj_id(d, &s->fractional_id);
	surface_remove_obj_id(d, &s->viewport_id);
	surface_remove_obj_id(d, &s->subsurface_id);
	surface_remove_obj_id(d, &s->surface_id);
	free(s);
	return NULL;
}

void dtw_surface_destroy(DtwSurface *s)
{
	DtwDisplay *d;
	size_t i;

	if (!s)
		return;
	d = s->display;

	/* Destroy child popups/subsurfaces first so parent wl_surface stays
	 * alive while children tear down. */
	for (i = d->n_surfaces; i > 0; i--) {
		DtwSurface *child = d->surfaces[i - 1];

		if (child && child != s && child->parent == s) {
			dtw_surface_destroy(child);
			if (d->n_surfaces < i)
				i = d->n_surfaces + 1;
		}
	}

	if (d->pointer_focus == s)
		d->pointer_focus = NULL;
	if (d->keyboard_focus == s)
		d->keyboard_focus = NULL;
	for (i = 0; i < DTW_MAX_TOUCHES; i++) {
		if (d->touches[i].active && d->touches[i].surface == s)
			d->touches[i].surface = NULL;
	}
	if (s->frame_callback_id) {
		object_remove(d, s->frame_callback_id);
		s->frame_callback_id = 0;
	}
	if (s->decoration_id) {
		send_simple(d, s->decoration_id, ZXDG_TOPLEVEL_DECORATION_DESTROY);
		object_remove(d, s->decoration_id);
		s->decoration_id = 0;
	}
	if (s->viewport_id) {
		send_simple(d, s->viewport_id, WP_VIEWPORT_DESTROY);
		object_remove(d, s->viewport_id);
		s->viewport_id = 0;
	}
	if (s->fractional_id) {
		send_simple(d, s->fractional_id, WP_FRACTIONAL_SCALE_DESTROY);
		object_remove(d, s->fractional_id);
		s->fractional_id = 0;
	}
	if (s->popup_id) {
		send_simple(d, s->popup_id, XDG_POPUP_DESTROY);
		object_remove(d, s->popup_id);
		s->popup_id = 0;
	}
	if (s->subsurface_id) {
		send_simple(d, s->subsurface_id, WL_SUBSURFACE_DESTROY);
		object_remove(d, s->subsurface_id);
		s->subsurface_id = 0;
	}
	if (s->toplevel_id) {
		send_simple(d, s->toplevel_id, XDG_TOPLEVEL_DESTROY);
		object_remove(d, s->toplevel_id);
		s->toplevel_id = 0;
	}
	if (s->xdg_surface_id) {
		send_simple(d, s->xdg_surface_id, XDG_SURFACE_DESTROY);
		object_remove(d, s->xdg_surface_id);
		s->xdg_surface_id = 0;
	}
	if (s->surface_id) {
		send_simple(d, s->surface_id, WL_SURFACE_DESTROY);
		object_remove(d, s->surface_id);
		s->surface_id = 0;
	}
	for (i = 0; i < s->n_buffers; i++) {
		DtwShmBuffer *b = s->buffers[i];

		b->owner = NULL;
		if (b->busy || b->retired) {
			/* Compositor may still reference the storage; release
			 * handling destroys and munmaps it later. */
			b->retired = true;
		} else {
			buffer_destroy_now(d, b, true);
		}
	}
	free(s->buffers);
	for (i = 0; i < d->n_surfaces; i++) {
		if (d->surfaces[i] == s) {
			d->surfaces[i] = d->surfaces[--d->n_surfaces];
			break;
		}
	}
	free(s);
}

DtwDisplay *dtw_surface_get_display(const DtwSurface *surface)
{
	return surface ? surface->display : NULL;
}

uint32_t dtw_surface_get_width(const DtwSurface *surface)
{
	return surface ? surface->width : 0;
}

uint32_t dtw_surface_get_height(const DtwSurface *surface)
{
	return surface ? surface->height : 0;
}

uint32_t dtw_surface_get_states(const DtwSurface *surface)
{
	return surface ? surface->states : 0;
}

bool dtw_surface_is_configured(const DtwSurface *surface)
{
	return surface && surface->configured;
}

bool dtw_surface_is_closed(const DtwSurface *surface)
{
	return surface && surface->closed;
}

bool dtw_surface_is_maximized(const DtwSurface *surface)
{
	return surface && (surface->states & DTW_STATE_MAXIMIZED);
}

bool dtw_surface_is_fullscreen(const DtwSurface *surface)
{
	return surface && (surface->states & DTW_STATE_FULLSCREEN);
}

bool dtw_surface_is_activated(const DtwSurface *surface)
{
	return surface && (surface->states & DTW_STATE_ACTIVATED);
}

void dtw_surface_set_title(DtwSurface *surface, const char *title)
{
	if (surface && surface->toplevel_id)
		send_string(surface->display, surface->toplevel_id, XDG_TOPLEVEL_SET_TITLE, title);
}

void dtw_surface_set_app_id(DtwSurface *surface, const char *app_id)
{
	if (surface && surface->toplevel_id)
		send_string(surface->display, surface->toplevel_id, XDG_TOPLEVEL_SET_APP_ID, app_id);
}

void dtw_surface_set_min_size(DtwSurface *surface, int32_t width, int32_t height)
{
	if (surface && surface->toplevel_id)
		send_two_ints(surface->display, surface->toplevel_id, XDG_TOPLEVEL_SET_MIN_SIZE,
			      width, height);
}

void dtw_surface_set_max_size(DtwSurface *surface, int32_t width, int32_t height)
{
	if (surface && surface->toplevel_id)
		send_two_ints(surface->display, surface->toplevel_id, XDG_TOPLEVEL_SET_MAX_SIZE,
			      width, height);
}

void dtw_surface_set_maximized(DtwSurface *surface, bool maximized)
{
	if (surface && surface->toplevel_id)
		send_simple(surface->display, surface->toplevel_id,
			    maximized ? XDG_TOPLEVEL_SET_MAXIMIZED : XDG_TOPLEVEL_UNSET_MAXIMIZED);
}

void dtw_surface_set_fullscreen(DtwSurface *surface, bool fullscreen)
{
	if (!surface || !surface->toplevel_id)
		return;
	if (fullscreen) {
		DtwWireBuf buf;

		dtw_wire_buf_init(&buf);
		if (dtw_wire_begin(&buf, surface->toplevel_id, XDG_TOPLEVEL_SET_FULLSCREEN) < 0 ||
		    dtw_wire_put_uint32(&buf, 0) < 0 || /* NULL output */
		    dtw_wire_end(&buf) < 0) {
			dtw_wire_buf_destroy(&buf);
			return;
		}
		buf_submit(surface->display, &buf);
	} else {
		send_simple(surface->display, surface->toplevel_id, XDG_TOPLEVEL_UNSET_FULLSCREEN);
	}
}

void dtw_surface_set_minimized(DtwSurface *surface)
{
	if (surface && surface->toplevel_id)
		send_simple(surface->display, surface->toplevel_id, XDG_TOPLEVEL_SET_MINIMIZED);
}

static bool resize_edge_valid(uint32_t edges)
{
	switch (edges) {
	case DTW_RESIZE_EDGE_TOP:
	case DTW_RESIZE_EDGE_BOTTOM:
	case DTW_RESIZE_EDGE_LEFT:
	case DTW_RESIZE_EDGE_TOP_LEFT:
	case DTW_RESIZE_EDGE_BOTTOM_LEFT:
	case DTW_RESIZE_EDGE_RIGHT:
	case DTW_RESIZE_EDGE_TOP_RIGHT:
	case DTW_RESIZE_EDGE_BOTTOM_RIGHT:
		return true;
	default:
		return false;
	}
}

bool dtw_surface_move(DtwSurface *surface, uint32_t serial)
{
	DtwDisplay *d;
	DtwWireBuf buf;

	if (!surface || !surface->toplevel_id || !serial)
		return false;
	d = surface->display;
	if (!d || !d->has_seat || !d->seat_id || d->failed)
		return false;
	dtw_wire_buf_init(&buf);
	if (dtw_wire_begin(&buf, surface->toplevel_id, XDG_TOPLEVEL_MOVE) < 0 ||
	    dtw_wire_put_uint32(&buf, d->seat_id) < 0 ||
	    dtw_wire_put_uint32(&buf, serial) < 0 ||
	    dtw_wire_end(&buf) < 0) {
		int saved = errno;

		dtw_wire_buf_destroy(&buf);
		errno = saved;
		return false;
	}
	if (buf_submit(d, &buf) < 0)
		return false;
	return true;
}

bool dtw_surface_resize(DtwSurface *surface, uint32_t serial, uint32_t edges)
{
	DtwDisplay *d;
	DtwWireBuf buf;

	if (!surface || !surface->toplevel_id || !serial)
		return false;
	if (!resize_edge_valid(edges))
		return false;
	d = surface->display;
	if (!d || !d->has_seat || !d->seat_id || d->failed)
		return false;
	dtw_wire_buf_init(&buf);
	if (dtw_wire_begin(&buf, surface->toplevel_id, XDG_TOPLEVEL_RESIZE) < 0 ||
	    dtw_wire_put_uint32(&buf, d->seat_id) < 0 ||
	    dtw_wire_put_uint32(&buf, serial) < 0 ||
	    dtw_wire_put_uint32(&buf, edges) < 0 ||
	    dtw_wire_end(&buf) < 0) {
		int saved = errno;

		dtw_wire_buf_destroy(&buf);
		errno = saved;
		return false;
	}
	if (buf_submit(d, &buf) < 0)
		return false;
	return true;
}

bool dtw_surface_is_popup(const DtwSurface *surface)
{
	return surface && surface->role == DTW_ROLE_POPUP;
}

bool dtw_surface_is_subsurface(const DtwSurface *surface)
{
	return surface && surface->role == DTW_ROLE_SUBSURFACE;
}

bool dtw_surface_is_popup_done(const DtwSurface *surface)
{
	return surface && surface->popup_done;
}

int32_t dtw_surface_get_popup_x(const DtwSurface *surface)
{
	return surface ? surface->popup_x : 0;
}

int32_t dtw_surface_get_popup_y(const DtwSurface *surface)
{
	return surface ? surface->popup_y : 0;
}

uint32_t dtw_surface_get_preferred_scale(const DtwSurface *surface)
{
	return surface ? surface->preferred_scale : 0;
}

int dtw_popup_grab(DtwSurface *surface, uint32_t serial)
{
	DtwDisplay *d;

	if (!surface || surface->role != DTW_ROLE_POPUP || !surface->popup_id ||
	    !surface->display->seat_id) {
		errno = EINVAL;
		return -1;
	}
	d = surface->display;
	{
		DtwWireBuf buf;

		dtw_wire_buf_init(&buf);
		if (dtw_wire_begin(&buf, surface->popup_id, XDG_POPUP_GRAB) < 0 ||
		    dtw_wire_put_uint32(&buf, d->seat_id) < 0 ||
		    dtw_wire_put_uint32(&buf, serial) < 0 ||
		    dtw_wire_end(&buf) < 0) {
			int saved = errno;

			dtw_wire_buf_destroy(&buf);
			errno = saved;
			return -1;
		}
		return buf_submit(d, &buf);
	}
}

int dtw_popup_reposition(DtwSurface *surface, const DtwPopupConfig *config, uint32_t token)
{
	DtwDisplay *d;
	uint32_t pos_id;
	DtwWireBuf buf;

	if (!surface || !config || surface->role != DTW_ROLE_POPUP || !surface->popup_id ||
	    config->width == 0 || config->height == 0 ||
	    config->width > DTW_MAX_SURFACE_DIM || config->height > DTW_MAX_SURFACE_DIM ||
	    surface->display->wm_base_version < 3u) {
		errno = EINVAL;
		return -1;
	}
	d = surface->display;
	pos_id = object_create(d, DTW_OBJ_POSITIONER, NULL, 0);
	if (!pos_id)
		return -1;
	dtw_wire_buf_init(&buf);
	if (dtw_wire_begin(&buf, d->wm_base_id, XDG_WM_BASE_CREATE_POSITIONER) < 0 ||
	    dtw_wire_put_uint32(&buf, pos_id) < 0 ||
	    dtw_wire_end(&buf) < 0 ||
	    popup_build_positioner_requests(d, &buf, pos_id, config) < 0 ||
	    dtw_wire_begin(&buf, surface->popup_id, XDG_POPUP_REPOSITION) < 0 ||
	    dtw_wire_put_uint32(&buf, pos_id) < 0 ||
	    dtw_wire_put_uint32(&buf, token) < 0 ||
	    dtw_wire_end(&buf) < 0 ||
	    dtw_wire_begin(&buf, pos_id, XDG_POSITIONER_DESTROY) < 0 ||
	    dtw_wire_end(&buf) < 0) {
		int saved = errno;

		dtw_wire_buf_destroy(&buf);
		object_remove(d, pos_id);
		errno = saved;
		return -1;
	}
	if (buf_submit(d, &buf) < 0) {
		object_remove(d, pos_id);
		return -1;
	}
	object_remove(d, pos_id);
	return 0;
}

void dtw_surface_set_decorated(DtwSurface *surface, bool decorated)
{
	if (!surface)
		return;
	surface->want_decorations = decorated;
	if (surface->decoration_id)
		send_uint(surface->display, surface->decoration_id,
			  ZXDG_TOPLEVEL_DECORATION_SET_MODE,
			  decorated ? DTW_DECORATION_SERVER_SIDE : DTW_DECORATION_CLIENT_SIDE);
}

bool dtw_surface_get_decorated(const DtwSurface *surface)
{
	if (!surface)
		return false;
	if (surface->decoration_mode)
		return surface->decoration_mode == DTW_DECORATION_SERVER_SIDE;
	return surface->want_decorations;
}

bool dtw_surface_has_decoration_manager(const DtwDisplay *display)
{
	return display && display->decoration_manager_id != 0;
}

bool dtw_surface_configure_had_size(const DtwSurface *surface)
{
	return surface && surface->last_configure_explicit;
}

uint32_t dtw_surface_get_decoration_mode(const DtwSurface *surface)
{
	if (!surface || !surface->decoration_id)
		return 0;
	if (surface->decoration_mode == DTW_DECORATION_CLIENT_SIDE ||
	    surface->decoration_mode == DTW_DECORATION_SERVER_SIDE)
		return surface->decoration_mode;
	return surface->want_decorations ? DTW_DECORATION_SERVER_SIDE :
					   DTW_DECORATION_CLIENT_SIDE;
}

bool dtw_surface_set_window_geometry(DtwSurface *surface, int32_t x, int32_t y,
				     int32_t width, int32_t height)
{
	DtwDisplay *d;
	DtwWireBuf buf;

	if (!surface || !surface->xdg_surface_id || surface->role != DTW_ROLE_TOPLEVEL)
		return false;
	if (x < 0 || y < 0 || width <= 0 || height <= 0)
		return false;
	d = surface->display;
	if (!d || d->failed)
		return false;
	dtw_wire_buf_init(&buf);
	if (dtw_wire_begin(&buf, surface->xdg_surface_id,
			   XDG_SURFACE_SET_WINDOW_GEOMETRY) < 0 ||
	    dtw_wire_put_int32(&buf, x) < 0 ||
	    dtw_wire_put_int32(&buf, y) < 0 ||
	    dtw_wire_put_int32(&buf, width) < 0 ||
	    dtw_wire_put_int32(&buf, height) < 0 ||
	    dtw_wire_end(&buf) < 0) {
		int saved = errno;

		dtw_wire_buf_destroy(&buf);
		errno = saved;
		return false;
	}
	if (buf_submit(d, &buf) < 0)
		return false;
	surface->has_geometry = true;
	surface->geometry_x = x;
	surface->geometry_y = y;
	surface->geometry_width = width;
	surface->geometry_height = height;
	return true;
}

bool dtw_surface_set_opaque_region(DtwSurface *surface, const DtwRect *rects,
				   size_t nrects)
{
	DtwDisplay *d;
	DtwWireBuf buf;
	uint32_t region_id = 0;
	size_t i;

	if (!surface || !surface->surface_id)
		return false;
	d = surface->display;
	if (!d || d->failed || !d->compositor_id)
		return false;
	if (!rects || nrects == 0) {
		dtw_wire_buf_init(&buf);
		if (dtw_wire_begin(&buf, surface->surface_id,
				   WL_SURFACE_SET_OPAQUE_REGION) < 0 ||
		    dtw_wire_put_uint32(&buf, 0) < 0 ||
		    dtw_wire_end(&buf) < 0) {
			int saved = errno;

			dtw_wire_buf_destroy(&buf);
			errno = saved;
			return false;
		}
		return buf_submit(d, &buf) == 0;
	}
	if (nrects > 256) {
		errno = EINVAL;
		return false;
	}
	region_id = object_create(d, DTW_OBJ_REGION, NULL, 0);
	if (!region_id)
		return false;
	dtw_wire_buf_init(&buf);
	if (dtw_wire_begin(&buf, d->compositor_id, WL_COMPOSITOR_CREATE_REGION) < 0 ||
	    dtw_wire_put_uint32(&buf, region_id) < 0 ||
	    dtw_wire_end(&buf) < 0)
		goto fail_buf;
	for (i = 0; i < nrects; i++) {
		if (rects[i].width <= 0 || rects[i].height <= 0)
			continue;
		if (dtw_wire_begin(&buf, region_id, WL_REGION_ADD) < 0 ||
		    dtw_wire_put_int32(&buf, rects[i].x) < 0 ||
		    dtw_wire_put_int32(&buf, rects[i].y) < 0 ||
		    dtw_wire_put_int32(&buf, rects[i].width) < 0 ||
		    dtw_wire_put_int32(&buf, rects[i].height) < 0 ||
		    dtw_wire_end(&buf) < 0)
			goto fail_buf;
	}
	if (dtw_wire_begin(&buf, surface->surface_id, WL_SURFACE_SET_OPAQUE_REGION) < 0 ||
	    dtw_wire_put_uint32(&buf, region_id) < 0 ||
	    dtw_wire_end(&buf) < 0 ||
	    dtw_wire_begin(&buf, region_id, WL_REGION_DESTROY) < 0 ||
	    dtw_wire_end(&buf) < 0)
		goto fail_buf;
	if (buf_submit(d, &buf) < 0) {
		object_remove(d, region_id);
		return false;
	}
	object_remove(d, region_id);
	return true;

fail_buf:
	{
		int saved = errno;

		dtw_wire_buf_destroy(&buf);
		object_remove(d, region_id);
		errno = saved;
		return false;
	}
}

bool dtw_surface_set_size(DtwSurface *surface, uint32_t width, uint32_t height)
{
	if (!surface || width == 0 || height == 0 ||
	    width > DTW_MAX_SURFACE_DIM || height > DTW_MAX_SURFACE_DIM) {
		errno = EINVAL;
		return false;
	}
	surface->requested_width = width;
	surface->requested_height = height;
	surface->width = width;
	surface->height = height;
	surface_prune_buffers(surface);
	return true;
}

bool dtw_surface_set_alpha(DtwSurface *surface, bool alpha)
{
	if (!surface)
		return false;
	if (alpha && !surface->display->argb8888) {
		errno = ENOTSUP;
		return false;
	}
	if (surface->alpha == alpha)
		return true;
	surface->alpha = alpha;
	surface_prune_buffers(surface);
	return true;
}

bool dtw_display_has_format(const DtwDisplay *display, uint32_t format)
{
	if (!display)
		return false;
	if (format == DTW_FORMAT_XRGB8888)
		return display->xrgb8888;
	if (format == DTW_FORMAT_ARGB8888)
		return display->argb8888;
	return false;
}

void dtw_surface_set_buffer_scale(DtwSurface *surface, int32_t scale)
{
	if (!surface || scale < 1)
		return;
	surface->buffer_scale = scale;
	if (surface->surface_id)
		send_uint(surface->display, surface->surface_id, WL_SURFACE_SET_BUFFER_SCALE,
			  (uint32_t)scale);
}

void dtw_surface_set_viewport_destination(DtwSurface *surface, int32_t width, int32_t height)
{
	if (!surface || !surface->viewport_id)
		return;
	send_two_ints(surface->display, surface->viewport_id, WP_VIEWPORT_SET_DESTINATION,
		      width, height);
}

void dtw_subsurface_set_position(DtwSurface *surface, int32_t x, int32_t y)
{
	if (!surface || !surface->subsurface_id)
		return;
	send_two_ints(surface->display, surface->subsurface_id, WL_SUBSURFACE_SET_POSITION,
		      x, y);
}

void dtw_subsurface_place_above(DtwSurface *surface, DtwSurface *sibling)
{
	if (!surface || !sibling || !surface->subsurface_id || !sibling->surface_id ||
	    surface->display != sibling->display)
		return;
	send_uint(surface->display, surface->subsurface_id, WL_SUBSURFACE_PLACE_ABOVE,
		  sibling->surface_id);
}

void dtw_subsurface_place_below(DtwSurface *surface, DtwSurface *sibling)
{
	if (!surface || !sibling || !surface->subsurface_id || !sibling->surface_id ||
	    surface->display != sibling->display)
		return;
	send_uint(surface->display, surface->subsurface_id, WL_SUBSURFACE_PLACE_BELOW,
		  sibling->surface_id);
}

void dtw_subsurface_set_sync(DtwSurface *surface)
{
	if (surface && surface->subsurface_id)
		send_simple(surface->display, surface->subsurface_id, WL_SUBSURFACE_SET_SYNC);
}

void dtw_subsurface_set_desync(DtwSurface *surface)
{
	if (surface && surface->subsurface_id)
		send_simple(surface->display, surface->subsurface_id, WL_SUBSURFACE_SET_DESYNC);
}

bool dtw_display_has_viewporter(const DtwDisplay *display)
{
	return display && display->viewporter_id != 0;
}

bool dtw_display_has_fractional_scale(const DtwDisplay *display)
{
	return display && display->fractional_manager_id != 0;
}

DtwDrawable *dtw_surface_begin_paint(DtwSurface *surface)
{
	DtwSurface *s = surface;
	uint32_t format;
	size_t matching = 0;
	DtwShmBuffer *free_buf = NULL;
	DtwShmBuffer *b;
	size_t i;

	if (!s) {
		errno = EINVAL;
		return NULL;
	}
	if (!s->configured || s->closed) {
		errno = EINVAL;
		return NULL;
	}
	if (s->width == 0 || s->height == 0) {
		errno = EINVAL;
		return NULL;
	}
	if (s->current)
		return &s->current->drawable;
	surface_prune_buffers(s);
	format = s->alpha ? DTW_FORMAT_ARGB8888 : DTW_FORMAT_XRGB8888;
	for (i = 0; i < s->n_buffers; i++) {
		DtwShmBuffer *cand = s->buffers[i];

		if (cand->retired || cand->drawable.width != s->width ||
		    cand->drawable.height != s->height ||
		    cand->drawable.format != format)
			continue;
		matching++;
		if (!cand->busy && !free_buf)
			free_buf = cand;
	}
	if (free_buf) {
		s->current = free_buf;
		return &free_buf->drawable;
	}
	if (matching >= 2) {
		/* Both buffers of this size are still held by the compositor. */
		errno = EAGAIN;
		return NULL;
	}
	b = surface_create_buffer(s);
	if (!b)
		return NULL;
	s->current = b;
	return &b->drawable;
}

int dtw_surface_present(DtwSurface *surface, const DtwRect *damage, size_t ndamage)
{
	DtwSurface *s = surface;
	DtwDisplay *d;
	DtwShmBuffer *b;
	DtwWireBuf buf;
	uint32_t frame_id = 0;
	bool have_damage = false;
	size_t i;

	if (!s || !s->current) {
		errno = EINVAL;
		return -1;
	}
	if (!s->configured) {
		errno = EINVAL;
		return -1;
	}
	d = s->display;
	b = s->current;
	dtw_wire_buf_init(&buf);

	if (!s->frame_callback_id) {
		frame_id = object_create(d, DTW_OBJ_CALLBACK, s, DTW_CB_FRAME);
		if (!frame_id) {
			int saved = errno;
			dtw_wire_buf_destroy(&buf);
			errno = saved;
			return -1;
		}
		if (dtw_wire_begin(&buf, s->surface_id, WL_SURFACE_FRAME) < 0 ||
		    dtw_wire_put_uint32(&buf, frame_id) < 0 ||
		    dtw_wire_end(&buf) < 0)
			goto fail;
	}
	/* wl_surface.attach(buffer, 0, 0) */
	if (dtw_wire_begin(&buf, s->surface_id, WL_SURFACE_ATTACH) < 0 ||
	    dtw_wire_put_uint32(&buf, b->id) < 0 ||
	    dtw_wire_put_int32(&buf, 0) < 0 ||
	    dtw_wire_put_int32(&buf, 0) < 0 ||
	    dtw_wire_end(&buf) < 0)
		goto fail;
	if (damage && ndamage) {
		for (i = 0; i < ndamage; i++) {
			const DtwRect *rect = &damage[i];

			if (rect->width <= 0 || rect->height <= 0)
				continue;
			if (dtw_wire_begin(&buf, s->surface_id, WL_SURFACE_DAMAGE) < 0 ||
			    dtw_wire_put_int32(&buf, rect->x) < 0 ||
			    dtw_wire_put_int32(&buf, rect->y) < 0 ||
			    dtw_wire_put_int32(&buf, rect->width) < 0 ||
			    dtw_wire_put_int32(&buf, rect->height) < 0 ||
			    dtw_wire_end(&buf) < 0)
				goto fail;
			have_damage = true;
		}
	}
	if (!have_damage) {
		if (dtw_wire_begin(&buf, s->surface_id, WL_SURFACE_DAMAGE) < 0 ||
		    dtw_wire_put_int32(&buf, 0) < 0 ||
		    dtw_wire_put_int32(&buf, 0) < 0 ||
		    dtw_wire_put_int32(&buf, (int32_t)s->width) < 0 ||
		    dtw_wire_put_int32(&buf, (int32_t)s->height) < 0 ||
		    dtw_wire_end(&buf) < 0)
			goto fail;
	}
	if (dtw_wire_begin(&buf, s->surface_id, WL_SURFACE_COMMIT) < 0 ||
	    dtw_wire_end(&buf) < 0)
		goto fail;
	if (buf_submit(d, &buf) < 0) {
		int saved = errno;
		if (frame_id)
			object_remove(d, frame_id);
		errno = saved;
		return -1;
	}
	if (frame_id)
		s->frame_callback_id = frame_id;
	b->busy = true;
	s->current = NULL;
	return 0;

fail:
	{
		int saved = errno;
		dtw_wire_buf_destroy(&buf);
		if (frame_id)
			object_remove(d, frame_id);
		errno = saved;
		return -1;
	}
}

/* ------------------------------------------------------------------ */
/* Cursor and hotplug helpers                                          */
/* ------------------------------------------------------------------ */

static void cursor_destroy_active(DtwDisplay *d)
{
	if (d->cursor_surface_id) {
		send_simple(d, d->cursor_surface_id, WL_SURFACE_DESTROY);
		object_remove(d, d->cursor_surface_id);
		d->cursor_surface_id = 0;
	}
	if (d->cursor_buffer) {
		DtwShmBuffer *b = d->cursor_buffer;

		if (b->id) {
			send_simple(d, b->id, WL_BUFFER_DESTROY);
			object_remove(d, b->id);
			b->id = 0;
		}
		buffer_free_mapping(b);
		free(b);
		d->cursor_buffer = NULL;
	}
}

static bool cursor_apply(DtwDisplay *d)
{
	DtwShmBuffer *b;
	DtwWireBuf buf;
	uint32_t pool_id, buffer_id, surface_id;
	uint32_t format;
	uint64_t stride64, size64;
	size_t stride, size;
	int fd = -1;
	uint8_t *map;
	uint32_t old_surface_id;
	DtwShmBuffer *old_buffer;

	if (!d || !d->pointer_id || !d->pointer_enter_serial) {
		d->cursor_dirty = true;
		return true;
	}
	d->cursor_dirty = false;
	if (!d->cursor_visible) {
		DtwWireBuf hide_buf;

		dtw_wire_buf_init(&hide_buf);
		if (dtw_wire_begin(&hide_buf, d->pointer_id, WL_POINTER_SET_CURSOR) < 0 ||
		    dtw_wire_put_uint32(&hide_buf, d->pointer_enter_serial) < 0 ||
		    dtw_wire_put_uint32(&hide_buf, 0) < 0 ||
		    dtw_wire_put_int32(&hide_buf, 0) < 0 ||
		    dtw_wire_put_int32(&hide_buf, 0) < 0 ||
		    dtw_wire_end(&hide_buf) < 0) {
			dtw_wire_buf_destroy(&hide_buf);
			return false;
		}
		if (buf_submit(d, &hide_buf) < 0)
			return false;
		cursor_destroy_active(d);
		return true;
	}
	if (d->cursor_width == 0 || d->cursor_height == 0 ||
	    d->cursor_width > DTW_MAX_CURSOR_DIM || d->cursor_height > DTW_MAX_CURSOR_DIM ||
	    !d->cursor_pixels)
		return false;
	stride64 = (uint64_t)d->cursor_width * 4u;
	size64 = stride64 * (uint64_t)d->cursor_height;
	if (stride64 > INT32_MAX || size64 > INT32_MAX)
		return false;
	stride = (size_t)stride64;
	size = (size_t)size64;

	fd = create_anonymous_file("dtk-wayland-cursor", size);
	if (fd < 0)
		return false;
	map = mmap(NULL, size, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
	if (map == MAP_FAILED) {
		int saved = errno;

		close(fd);
		errno = saved;
		return false;
	}
	memcpy(map, d->cursor_pixels, size);
	format = d->argb8888 ? DTW_FORMAT_ARGB8888 : DTW_FORMAT_XRGB8888;

	b = calloc(1, sizeof(*b));
	if (!b) {
		int saved = errno;

		munmap(map, size);
		close(fd);
		errno = saved;
		return false;
	}
	b->owner = NULL;
	b->size = size;
	b->drawable.data = map;
	b->drawable.width = d->cursor_width;
	b->drawable.height = d->cursor_height;
	b->drawable.stride = (uint32_t)stride;
	b->drawable.format = format;

	pool_id = alloc_id(d);
	if (!pool_id)
		goto fail;
	buffer_id = object_create(d, DTW_OBJ_BUFFER, b, 0);
	if (!buffer_id)
		goto fail;
	b->id = buffer_id;
	surface_id = object_create(d, DTW_OBJ_SURFACE, NULL, 1);
	if (!surface_id)
		goto fail_remove_buffer;

	dtw_wire_buf_init(&buf);
	if (dtw_wire_begin(&buf, d->shm_id, WL_SHM_CREATE_POOL) < 0 ||
	    dtw_wire_put_uint32(&buf, pool_id) < 0 ||
	    dtw_wire_put_fd(&buf, fd) < 0 ||
	    dtw_wire_put_int32(&buf, (int32_t)size) < 0 ||
	    dtw_wire_end(&buf) < 0)
		goto fail_buf;
	if (dtw_wire_begin(&buf, pool_id, WL_SHM_POOL_CREATE_BUFFER) < 0 ||
	    dtw_wire_put_uint32(&buf, buffer_id) < 0 ||
	    dtw_wire_put_int32(&buf, 0) < 0 ||
	    dtw_wire_put_int32(&buf, (int32_t)d->cursor_width) < 0 ||
	    dtw_wire_put_int32(&buf, (int32_t)d->cursor_height) < 0 ||
	    dtw_wire_put_int32(&buf, (int32_t)stride) < 0 ||
	    dtw_wire_put_uint32(&buf, format) < 0 ||
	    dtw_wire_end(&buf) < 0 ||
	    dtw_wire_begin(&buf, pool_id, WL_SHM_POOL_DESTROY) < 0 ||
	    dtw_wire_end(&buf) < 0)
		goto fail_buf;
	if (dtw_wire_begin(&buf, d->compositor_id, WL_COMPOSITOR_CREATE_SURFACE) < 0 ||
	    dtw_wire_put_uint32(&buf, surface_id) < 0 ||
	    dtw_wire_end(&buf) < 0 ||
	    dtw_wire_begin(&buf, surface_id, WL_SURFACE_ATTACH) < 0 ||
	    dtw_wire_put_uint32(&buf, buffer_id) < 0 ||
	    dtw_wire_put_int32(&buf, 0) < 0 ||
	    dtw_wire_put_int32(&buf, 0) < 0 ||
	    dtw_wire_end(&buf) < 0 ||
	    dtw_wire_begin(&buf, surface_id, WL_SURFACE_DAMAGE) < 0 ||
	    dtw_wire_put_int32(&buf, 0) < 0 ||
	    dtw_wire_put_int32(&buf, 0) < 0 ||
	    dtw_wire_put_int32(&buf, (int32_t)d->cursor_width) < 0 ||
	    dtw_wire_put_int32(&buf, (int32_t)d->cursor_height) < 0 ||
	    dtw_wire_end(&buf) < 0 ||
	    dtw_wire_begin(&buf, surface_id, WL_SURFACE_COMMIT) < 0 ||
	    dtw_wire_end(&buf) < 0 ||
	    dtw_wire_begin(&buf, d->pointer_id, WL_POINTER_SET_CURSOR) < 0 ||
	    dtw_wire_put_uint32(&buf, d->pointer_enter_serial) < 0 ||
	    dtw_wire_put_uint32(&buf, surface_id) < 0 ||
	    dtw_wire_put_int32(&buf, (int32_t)d->cursor_hotspot_x) < 0 ||
	    dtw_wire_put_int32(&buf, (int32_t)d->cursor_hotspot_y) < 0 ||
	    dtw_wire_end(&buf) < 0)
		goto fail_buf;
	if (buf_submit(d, &buf) < 0)
		goto fail_remove_surface;
	close(fd);
	old_surface_id = d->cursor_surface_id;
	old_buffer = d->cursor_buffer;
	d->cursor_surface_id = surface_id;
	d->cursor_buffer = b;
	if (old_surface_id) {
		send_simple(d, old_surface_id, WL_SURFACE_DESTROY);
		object_remove(d, old_surface_id);
	}
	if (old_buffer) {
		if (old_buffer->id) {
			send_simple(d, old_buffer->id, WL_BUFFER_DESTROY);
			object_remove(d, old_buffer->id);
			old_buffer->id = 0;
		}
		buffer_free_mapping(old_buffer);
		free(old_buffer);
	}
	return true;

fail_buf: {
	int saved = errno;

	dtw_wire_buf_destroy(&buf);
	errno = saved;
	goto fail_remove_surface;
}
fail_remove_surface:
	object_remove(d, surface_id);
fail_remove_buffer:
	object_remove(d, buffer_id);
	b->id = 0;
fail:
	{
		int saved = errno;

		buffer_free_mapping(b);
		free(b);
		close(fd);
		errno = saved;
		return false;
	}
}

bool dtw_display_set_cursor(DtwDisplay *display, const DtwCursorImage *image)
{
	DtwDisplay *d = display;

	if (!d) {
		errno = EINVAL;
		return false;
	}
	if (!image) {
		free(d->cursor_pixels);
		d->cursor_pixels = NULL;
		d->cursor_width = 0;
		d->cursor_height = 0;
		d->cursor_visible = false;
		d->cursor_dirty = true;
		if (d->pointer_id && d->pointer_enter_serial)
			return cursor_apply(d);
		return true;
	}
	if (image->width == 0 || image->height == 0 ||
	    image->width > DTW_MAX_CURSOR_DIM || image->height > DTW_MAX_CURSOR_DIM ||
	    !image->pixels) {
		errno = EINVAL;
		return false;
	}
	uint64_t size64 = (uint64_t)image->width * image->height * 4u;

	if (size64 == 0 || size64 > (uint64_t)SIZE_MAX) {
		errno = EOVERFLOW;
		return false;
	}
	uint8_t *copy = malloc((size_t)size64);

	if (!copy) {
		errno = ENOMEM;
		return false;
	}
	memcpy(copy, image->pixels, (size_t)size64);
	free(d->cursor_pixels);
	d->cursor_pixels = copy;
	d->cursor_width = image->width;
	d->cursor_height = image->height;
	d->cursor_hotspot_x = image->hotspot_x;
	d->cursor_hotspot_y = image->hotspot_y;
	d->cursor_visible = true;
	d->cursor_dirty = true;
	if (d->pointer_id && d->pointer_enter_serial)
		return cursor_apply(d);
	return true;
}

static void remove_output_global(DtwDisplay *d, uint32_t name)
{
	size_t i;

	for (i = 0; i < d->n_outputs; i++) {
		DtwOutput *out = d->outputs[i];

		if (!out || out->global_name != name)
			continue;
		if (out->version >= 3u && out->id)
			send_simple(d, out->id, WL_OUTPUT_RELEASE);
		if (out->id)
			object_remove(d, out->id);
		d->outputs[i] = d->outputs[--d->n_outputs];
		if (d->callbacks.output_removed)
			d->callbacks.output_removed(d->callback_data, out);
		free(out);
		return;
	}
}

static void remove_seat_global(DtwDisplay *d, uint32_t name)
{
	if (!d->has_seat || d->seat_global_name != name)
		return;
	if (d->data_device_id) {
		if (d->data_device_manager_version >= 2u)
			send_simple(d, d->data_device_id, WL_DATA_DEVICE_RELEASE);
		object_remove(d, d->data_device_id);
		d->data_device_id = 0;
	}
	if (d->pointer_id) {
		if (d->seat_version >= 3u)
			send_simple(d, d->pointer_id, WL_POINTER_RELEASE);
		object_remove(d, d->pointer_id);
		d->pointer_id = 0;
	}
	if (d->keyboard_id) {
		if (d->seat_version >= 3u)
			send_simple(d, d->keyboard_id, WL_KEYBOARD_RELEASE);
		object_remove(d, d->keyboard_id);
		d->keyboard_id = 0;
	}
	if (d->touch_id) {
		if (d->seat_version >= 3u)
			send_simple(d, d->touch_id, WL_TOUCH_RELEASE);
		object_remove(d, d->touch_id);
		d->touch_id = 0;
	}
	if (d->seat_version >= 5u)
		send_simple(d, d->seat_id, WL_SEAT_RELEASE);
	if (d->seat_id)
		object_remove(d, d->seat_id);
	d->seat_id = 0;
	d->seat_global_name = 0;
	d->seat_caps = 0;
	d->has_seat = false;
	d->seat_name[0] = '\0';
	d->pointer_focus = NULL;
	d->keyboard_focus = NULL;
	d->pointer_enter_serial = 0;
	d->cursor_dirty = d->cursor_visible;
	if (d->callbacks.seat_removed)
		d->callbacks.seat_removed(d->callback_data);
	if (d->callbacks.seat_capabilities)
		d->callbacks.seat_capabilities(d->callback_data, 0);
}

static void display_set_keymap(DtwDisplay *d, uint32_t format, int fd, uint32_t size)
{
	DtwKeymap *km = NULL;

	if (format == 1u && fd >= 0 && size > 0)
		km = dtw_keymap_new_from_fd(fd, size);
	if (km) {
		dtw_keymap_unref(d->keymap);
		d->keymap = km;
		d->keymap_from_server = true;
		return;
	}
	/* NO_KEYMAP or a malformed keymap: fall back to the built-in US map
	 * (or keep the previous valid server keymap). */
	if (format == 0u) {
		dtw_keymap_unref(d->keymap);
		d->keymap = dtw_keymap_new_default(NULL);
		d->keymap_from_server = false;
	}
}

/* ------------------------------------------------------------------ */
/* Event handlers                                                      */
/* ------------------------------------------------------------------ */

static int handle_display_event(DtwDisplay *d, const DtwEvent *ev, DtwWireReader *r)
{
	switch (ev->opcode) {
	case WL_DISPLAY_ERROR: {
		uint32_t object_id = dtw_reader_uint(r);
		uint32_t code = dtw_reader_uint(r);
		const char *message = dtw_reader_string(r);
		const char *iface = "unknown";
		DtwObject *o;

		if (!dtw_reader_ok(r)) {
			display_protocol_fail(d, "malformed wl_display.error event");
			return -1;
		}
		if (object_id == 1) {
			iface = "wl_display";
		} else if ((o = object_find(d, object_id)) != NULL) {
			iface = object_interface_name(o->type);
		}
		display_protocol_error(d, object_id, code, iface, message ? message : "");
		return -1;
	}
	case WL_DISPLAY_DELETE_ID:
		/* IDs are never reused; just consume the event. */
		(void)dtw_reader_uint(r);
		return 0;
	default:
		return 1;
	}
}

static int handle_registry_event(DtwDisplay *d, const DtwEvent *ev, DtwWireReader *r)
{
	switch (ev->opcode) {
	case WL_REGISTRY_GLOBAL: {
		uint32_t name = dtw_reader_uint(r);
		const char *iface = dtw_reader_string(r);
		uint32_t version = dtw_reader_uint(r);

		if (!dtw_reader_ok(r) || !iface) {
			display_protocol_fail(d, "malformed wl_registry.global event");
			return -1;
		}
		if (bind_global(d, name, iface, version) < 0) {
			display_fail_errno(d, "binding Wayland global");
			return -1;
		}
		return 0;
	}
	case WL_REGISTRY_GLOBAL_REMOVE: {
		uint32_t name = dtw_reader_uint(r);

		if (!dtw_reader_ok(r))
			return 0;
		remove_output_global(d, name);
		remove_seat_global(d, name);
		return 0;
	}
	default:
		return 1;
	}
}

static int handle_callback_event(DtwDisplay *d, const DtwObject *obj,
				 const DtwEvent *ev, DtwWireReader *r)
{
	uint32_t data;
	uint32_t id;
	uint8_t tag;
	void *ptr;

	if (ev->opcode != WL_CALLBACK_DONE)
		return 1;
	data = dtw_reader_uint(r);
	if (!dtw_reader_ok(r))
		return 0; /* dispatch_event reports the malformed event */
	id = obj->id;
	tag = obj->tag;
	ptr = obj->ptr;
	object_remove(d, id);
	if (tag == DTW_CB_SYNC) {
		d->sync_pending = false;
		d->sync_done = true;
		if (d->sync_callback_id == id)
			d->sync_callback_id = 0;
	} else if (tag == DTW_CB_FRAME) {
		DtwSurface *s = ptr;

		if (s && s->frame_callback_id == id) {
			s->frame_callback_id = 0;
			if (d->callbacks.surface_frame)
				d->callbacks.surface_frame(d->callback_data, s, data);
		}
	}
	return 0;
}

static int handle_shm_event(DtwDisplay *d, const DtwEvent *ev, DtwWireReader *r)
{
	if (ev->opcode != WL_SHM_FORMAT)
		return 1;
	uint32_t format = dtw_reader_uint(r);

	if (dtw_reader_ok(r)) {
		if (format == DTW_FORMAT_XRGB8888)
			d->xrgb8888 = true;
		else if (format == DTW_FORMAT_ARGB8888)
			d->argb8888 = true;
	}
	return 0;
}

static int handle_wm_base_event(DtwDisplay *d, const DtwEvent *ev, DtwWireReader *r)
{
	if (ev->opcode != XDG_WM_BASE_PING)
		return 1;
	uint32_t serial = dtw_reader_uint(r);

	if (!dtw_reader_ok(r))
		return 0;
	if (send_uint(d, d->wm_base_id, XDG_WM_BASE_PONG, serial) < 0) {
		display_fail_errno(d, "sending xdg_wm_base.pong");
		return -1;
	}
	return 0;
}

static int handle_seat_event(DtwDisplay *d, const DtwEvent *ev, DtwWireReader *r)
{
	switch (ev->opcode) {
	case WL_SEAT_CAPABILITIES: {
		uint32_t caps = dtw_reader_uint(r);

		if (!dtw_reader_ok(r))
			return 0;
		d->seat_caps = caps;
		if (seat_sync_devices(d) < 0) {
			display_fail_errno(d, "creating seat devices");
			return -1;
		}
		if (d->callbacks.seat_capabilities)
			d->callbacks.seat_capabilities(d->callback_data, caps);
		return 0;
	}
	case WL_SEAT_NAME: {
		const char *name = dtw_reader_string(r);

		if (!dtw_reader_ok(r))
			return 0;
		if (name)
			snprintf(d->seat_name, sizeof(d->seat_name), "%s", name);
		else
			d->seat_name[0] = '\0';
		if (d->callbacks.seat_name)
			d->callbacks.seat_name(d->callback_data, d->seat_name);
		return 0;
	}
	default:
		return 1;
	}
}

static int handle_pointer_event(DtwDisplay *d, const DtwEvent *ev, DtwWireReader *r)
{
	DtwCallbacks *cb = &d->callbacks;

	switch (ev->opcode) {
	case WL_POINTER_ENTER: {
		uint32_t serial = dtw_reader_uint(r);
		uint32_t surface_id = dtw_reader_uint(r);
		int32_t x = dtw_reader_int(r);
		int32_t y = dtw_reader_int(r);
		DtwSurface *s;

		if (!dtw_reader_ok(r))
			return 0;
		s = surface_lookup(d, surface_id);
		d->pointer_focus = s;
		d->last_serial = serial;
		d->pointer_enter_serial = serial;
		if (d->cursor_dirty || d->cursor_visible)
			(void)cursor_apply(d);
		if (cb->pointer_enter)
			cb->pointer_enter(d->callback_data, s, serial, d->pointer_time,
					  dtw_fixed_to_double(x), dtw_fixed_to_double(y));
		return 0;
	}
	case WL_POINTER_LEAVE: {
		uint32_t serial = dtw_reader_uint(r);
		uint32_t surface_id = dtw_reader_uint(r);
		DtwSurface *s;

		if (!dtw_reader_ok(r))
			return 0;
		s = surface_lookup(d, surface_id);
		if (d->pointer_focus == s)
			d->pointer_focus = NULL;
		d->pointer_enter_serial = 0;
		if (cb->pointer_leave)
			cb->pointer_leave(d->callback_data, s, serial, d->pointer_time);
		return 0;
	}
	case WL_POINTER_MOTION: {
		uint32_t time = dtw_reader_uint(r);
		int32_t x = dtw_reader_int(r);
		int32_t y = dtw_reader_int(r);

		if (!dtw_reader_ok(r))
			return 0;
		d->pointer_time = time;
		if (cb->pointer_motion)
			cb->pointer_motion(d->callback_data, d->pointer_focus, time,
					   dtw_fixed_to_double(x), dtw_fixed_to_double(y));
		return 0;
	}
	case WL_POINTER_BUTTON: {
		uint32_t serial = dtw_reader_uint(r);
		uint32_t time = dtw_reader_uint(r);
		uint32_t button = dtw_reader_uint(r);
		uint32_t state = dtw_reader_uint(r);

		if (!dtw_reader_ok(r))
			return 0;
		d->pointer_time = time;
		d->last_serial = serial;
		if (cb->pointer_button)
			cb->pointer_button(d->callback_data, d->pointer_focus, serial, time,
					   button, state);
		return 0;
	}
	case WL_POINTER_AXIS: {
		uint32_t time = dtw_reader_uint(r);
		uint32_t axis = dtw_reader_uint(r);
		int32_t value = dtw_reader_int(r);

		if (!dtw_reader_ok(r))
			return 0;
		d->pointer_time = time;
		if (cb->pointer_axis)
			cb->pointer_axis(d->callback_data, d->pointer_focus, time, axis,
					 dtw_fixed_to_double(value));
		return 0;
	}
	case WL_POINTER_FRAME:
		if (cb->pointer_frame)
			cb->pointer_frame(d->callback_data, d->pointer_focus);
		return 0;
	case WL_POINTER_AXIS_SOURCE: {
		uint32_t source = dtw_reader_uint(r);

		if (!dtw_reader_ok(r))
			return 0;
		if (cb->pointer_axis_source)
			cb->pointer_axis_source(d->callback_data, d->pointer_focus, source);
		return 0;
	}
	case WL_POINTER_AXIS_STOP: {
		uint32_t time = dtw_reader_uint(r);
		uint32_t axis = dtw_reader_uint(r);

		if (!dtw_reader_ok(r))
			return 0;
		d->pointer_time = time;
		if (cb->pointer_axis_stop)
			cb->pointer_axis_stop(d->callback_data, d->pointer_focus, time, axis);
		return 0;
	}
	case WL_POINTER_AXIS_DISCRETE: {
		uint32_t axis = dtw_reader_uint(r);
		int32_t discrete = dtw_reader_int(r);

		if (!dtw_reader_ok(r))
			return 0;
		if (cb->pointer_axis_discrete)
			cb->pointer_axis_discrete(d->callback_data, d->pointer_focus, axis, discrete);
		return 0;
	}
	case WL_POINTER_AXIS_VALUE120: {
		uint32_t axis = dtw_reader_uint(r);
		int32_t value120 = dtw_reader_int(r);

		if (!dtw_reader_ok(r))
			return 0;
		if (cb->pointer_axis_value120)
			cb->pointer_axis_value120(d->callback_data, d->pointer_focus, axis,
						  value120);
		return 0;
	}
	default:
		return 1;
	}
}

static int handle_keyboard_event(DtwDisplay *d, const DtwEvent *ev, DtwWireReader *r)
{
	DtwCallbacks *cb = &d->callbacks;

	switch (ev->opcode) {
	case WL_KEYBOARD_KEYMAP: {
		uint32_t format = dtw_reader_uint(r);
		uint32_t size = dtw_reader_uint(r); /* fd occupies no words */
		int fd;

		if (!dtw_reader_ok(r))
			return 0;
		fd = dtw_connection_pop_fd(d->conn);
		if (fd < 0) {
			display_protocol_fail(d, "wl_keyboard.keymap event without a file descriptor");
			return -1;
		}
		display_set_keymap(d, format, fd, size);
		if (cb->keyboard_keymap)
			cb->keyboard_keymap(d->callback_data, format, fd, size);
		close(fd);
		return 0;
	}
	case WL_KEYBOARD_ENTER: {
		uint32_t serial = dtw_reader_uint(r);
		uint32_t surface_id = dtw_reader_uint(r);
		size_t nbytes = 0;
		const void *keys = dtw_reader_array(r, &nbytes);
		DtwSurface *s;

		if (!dtw_reader_ok(r))
			return 0;
		if (nbytes % 4 != 0 || (nbytes > 0 && !keys)) {
			display_protocol_fail(d, "malformed wl_keyboard.enter keys array");
			return -1;
		}
		s = surface_lookup(d, surface_id);
		d->keyboard_focus = s;
		d->last_serial = serial;
		if (cb->keyboard_enter)
			cb->keyboard_enter(d->callback_data, s, serial,
					   keys ? (const uint32_t *)keys : NULL, nbytes / 4);
		return 0;
	}
	case WL_KEYBOARD_LEAVE: {
		uint32_t serial = dtw_reader_uint(r);
		uint32_t surface_id = dtw_reader_uint(r);
		DtwSurface *s;

		if (!dtw_reader_ok(r))
			return 0;
		s = surface_lookup(d, surface_id);
		if (d->keyboard_focus == s)
			d->keyboard_focus = NULL;
		d->last_serial = serial;
		if (cb->keyboard_leave)
			cb->keyboard_leave(d->callback_data, s, serial);
		return 0;
	}
	case WL_KEYBOARD_KEY: {
		uint32_t serial = dtw_reader_uint(r);
		uint32_t time = dtw_reader_uint(r);
		uint32_t key = dtw_reader_uint(r);
		uint32_t state = dtw_reader_uint(r);

		if (!dtw_reader_ok(r))
			return 0;
		d->last_serial = serial;
		{
			uint32_t utf8 = 0;

			d->last_key_keysym = dtw_keymap_get_keysym(d->keymap, key, &utf8);
			d->last_key_utf8 = utf8;
			d->last_key_consumed = dtw_keymap_get_consumed_modifiers(d->keymap, key);
			d->last_key_level = dtw_keymap_get_level(d->keymap, key);
			d->last_key_layout = dtw_keymap_get_layout(d->keymap, key);
			if (d->keymap)
				dtw_keymap_update_key(d->keymap, key,
						      state == DTW_KEY_STATE_PRESSED);
		}
		if (cb->keyboard_key)
			cb->keyboard_key(d->callback_data, d->keyboard_focus, serial, time,
					 key, state);
		return 0;
	}
	case WL_KEYBOARD_MODIFIERS: {
		uint32_t serial = dtw_reader_uint(r);
		uint32_t depressed = dtw_reader_uint(r);
		uint32_t latched = dtw_reader_uint(r);
		uint32_t locked = dtw_reader_uint(r);
		uint32_t group = dtw_reader_uint(r);

		if (!dtw_reader_ok(r))
			return 0;
		d->last_serial = serial;
		d->depressed_mods = depressed;
		d->latched_mods = latched;
		d->locked_mods = locked;
		d->group = group;
		if (d->keymap)
			dtw_keymap_update_modifiers(d->keymap, depressed, latched, locked,
						    group);
		if (cb->keyboard_modifiers)
			cb->keyboard_modifiers(d->callback_data, d->keyboard_focus, serial,
					       depressed, latched, locked, group);
		return 0;
	}
	case WL_KEYBOARD_REPEAT_INFO: {
		int32_t rate = dtw_reader_int(r);
		int32_t delay = dtw_reader_int(r);

		if (!dtw_reader_ok(r))
			return 0;
		if (cb->keyboard_repeat_info)
			cb->keyboard_repeat_info(d->callback_data, rate, delay);
		return 0;
	}
	default:
		return 1;
	}
}

static DtwTouchPoint *touch_find(DtwDisplay *d, int32_t id)
{
	size_t i;

	for (i = 0; i < DTW_MAX_TOUCHES; i++) {
		if (d->touches[i].active && d->touches[i].id == id)
			return &d->touches[i];
	}
	return NULL;
}

static DtwTouchPoint *touch_alloc(DtwDisplay *d, int32_t id)
{
	DtwTouchPoint *t = touch_find(d, id);
	size_t i;

	if (t)
		return t;
	for (i = 0; i < DTW_MAX_TOUCHES; i++) {
		if (!d->touches[i].active) {
			d->touches[i].active = true;
			d->touches[i].id = id;
			d->touches[i].surface = NULL;
			return &d->touches[i];
		}
	}
	return NULL;
}

static int handle_touch_event(DtwDisplay *d, const DtwEvent *ev, DtwWireReader *r)
{
	DtwCallbacks *cb = &d->callbacks;

	switch (ev->opcode) {
	case WL_TOUCH_DOWN: {
		uint32_t serial = dtw_reader_uint(r);
		uint32_t time = dtw_reader_uint(r);
		uint32_t surface_id = dtw_reader_uint(r);
		int32_t id = dtw_reader_int(r);
		int32_t x = dtw_reader_int(r);
		int32_t y = dtw_reader_int(r);
		DtwSurface *s;
		DtwTouchPoint *t;

		if (!dtw_reader_ok(r))
			return 0;
		s = surface_lookup(d, surface_id);
		d->last_serial = serial;
		t = touch_alloc(d, id);
		if (t)
			t->surface = s;
		if (cb->touch_down)
			cb->touch_down(d->callback_data, s, serial, time, id,
				       dtw_fixed_to_double(x), dtw_fixed_to_double(y));
		return 0;
	}
	case WL_TOUCH_UP: {
		uint32_t serial = dtw_reader_uint(r);
		uint32_t time = dtw_reader_uint(r);
		int32_t id = dtw_reader_int(r);
		DtwTouchPoint *t;
		DtwSurface *s = NULL;

		if (!dtw_reader_ok(r))
			return 0;
		t = touch_find(d, id);
		if (t) {
			s = t->surface;
			t->active = false;
			t->surface = NULL;
		}
		if (cb->touch_up)
			cb->touch_up(d->callback_data, s, serial, time, id);
		return 0;
	}
	case WL_TOUCH_MOTION: {
		uint32_t time = dtw_reader_uint(r);
		int32_t id = dtw_reader_int(r);
		int32_t x = dtw_reader_int(r);
		int32_t y = dtw_reader_int(r);
		DtwTouchPoint *t;

		if (!dtw_reader_ok(r))
			return 0;
		t = touch_find(d, id);
		if (cb->touch_motion)
			cb->touch_motion(d->callback_data, t ? t->surface : NULL, time, id,
					 dtw_fixed_to_double(x), dtw_fixed_to_double(y));
		return 0;
	}
	case WL_TOUCH_FRAME:
		if (cb->touch_frame)
			cb->touch_frame(d->callback_data);
		return 0;
	case WL_TOUCH_CANCEL: {
		size_t i;

		for (i = 0; i < DTW_MAX_TOUCHES; i++) {
			d->touches[i].active = false;
			d->touches[i].surface = NULL;
		}
		if (cb->touch_cancel)
			cb->touch_cancel(d->callback_data);
		return 0;
	}
	default:
		return 1;
	}
}

static int handle_output_event(DtwDisplay *d, const DtwObject *obj,
			       const DtwEvent *ev, DtwWireReader *r)
{
	DtwOutput *out = obj->ptr;

	(void)d;
	if (!out)
		return 1;
	switch (ev->opcode) {
	case WL_OUTPUT_GEOMETRY: {
		int32_t x = dtw_reader_int(r);
		int32_t y = dtw_reader_int(r);
		const char *make;
		const char *model;
		int32_t transform;

		(void)dtw_reader_int(r); /* physical width */
		(void)dtw_reader_int(r); /* physical height */
		(void)dtw_reader_int(r); /* subpixel */
		make = dtw_reader_string(r);
		model = dtw_reader_string(r);
		transform = dtw_reader_int(r);
		if (dtw_reader_ok(r)) {
			out->x = x;
			out->y = y;
			out->transform = transform;
			snprintf(out->make, sizeof(out->make), "%s", make ? make : "");
			snprintf(out->model, sizeof(out->model), "%s",
				 (model && *model) ? model : "Wayland Output");
		}
		return 0;
	}
	case WL_OUTPUT_MODE: {
		uint32_t flags = dtw_reader_uint(r);
		int32_t width = dtw_reader_int(r);
		int32_t height = dtw_reader_int(r);
		int32_t refresh = dtw_reader_int(r);

		if (dtw_reader_ok(r) && (flags & 1u) && width > 0 && height > 0) {
			out->width = width;
			out->height = height;
			out->refresh_mhz = refresh;
			out->has_mode = true;
		}
		return 0;
	}
	case WL_OUTPUT_DONE:
		if (!out->announced) {
			out->announced = true;
			if (d->callbacks.output_added)
				d->callbacks.output_added(d->callback_data, out);
		} else if (d->callbacks.output_changed) {
			d->callbacks.output_changed(d->callback_data, out);
		}
		return 0;
	case WL_OUTPUT_SCALE: {
		int32_t factor = dtw_reader_int(r);

		if (dtw_reader_ok(r) && factor > 0)
			out->scale = factor;
		return 0;
	}
	default:
		return 1;
	}
}

static int handle_surface_event(DtwDisplay *d, const DtwObject *obj,
				const DtwEvent *ev, DtwWireReader *r)
{
	DtwSurface *s = obj->ptr;

	if (ev->opcode == WL_SURFACE_ENTER || ev->opcode == WL_SURFACE_LEAVE) {
		uint32_t output_id = dtw_reader_uint(r);

		if (!dtw_reader_ok(r))
			return 0;
		if (s) {
			DtwOutput *out = output_lookup(d, output_id);

			if (ev->opcode == WL_SURFACE_ENTER) {
				if (d->callbacks.surface_enter)
					d->callbacks.surface_enter(d->callback_data, s, out);
			} else {
				if (d->callbacks.surface_leave)
					d->callbacks.surface_leave(d->callback_data, s, out);
			}
		}
		return 0;
	}
	return 1;
}

static int handle_xdg_surface_event(DtwDisplay *d, const DtwObject *obj,
				    const DtwEvent *ev, DtwWireReader *r)
{
	DtwSurface *s = obj->ptr;

	if (ev->opcode != XDG_SURFACE_CONFIGURE)
		return 1;
	uint32_t serial = dtw_reader_uint(r);

	if (!dtw_reader_ok(r) || !s)
		return 0;
	if (send_uint(d, s->xdg_surface_id, XDG_SURFACE_ACK_CONFIGURE, serial) < 0) {
		display_fail_errno(d, "sending xdg_surface.ack_configure");
		return -1;
	}
	surface_apply_configure(s, false);
	return 0;
}

static uint32_t normalise_toplevel_states(const void *arr, size_t nbytes)
{
	uint32_t mask = 0;
	size_t i, n = nbytes / 4;

	for (i = 0; i < n; i++) {
		uint32_t st;

		memcpy(&st, (const uint8_t *)arr + i * 4, sizeof(st));
		switch (st) {
		case 1: mask |= DTW_STATE_MAXIMIZED; break;
		case 2: mask |= DTW_STATE_FULLSCREEN; break;
		case 3: mask |= DTW_STATE_RESIZING; break;
		case 4: mask |= DTW_STATE_ACTIVATED; break;
		case 5: mask |= DTW_STATE_TILED_LEFT; break;
		case 6: mask |= DTW_STATE_TILED_RIGHT; break;
		case 7: mask |= DTW_STATE_TILED_TOP; break;
		case 8: mask |= DTW_STATE_TILED_BOTTOM; break;
		case 9: mask |= DTW_STATE_SUSPENDED; break;
		default: break;
		}
	}
	return mask;
}

static int handle_xdg_toplevel_event(DtwDisplay *d, const DtwObject *obj,
				     const DtwEvent *ev, DtwWireReader *r)
{
	DtwSurface *s = obj->ptr;

	if (!s)
		return 1;
	switch (ev->opcode) {
	case XDG_TOPLEVEL_CONFIGURE: {
		int32_t width = dtw_reader_int(r);
		int32_t height = dtw_reader_int(r);
		size_t nbytes = 0;
		const void *states = dtw_reader_array(r, &nbytes);

		if (!dtw_reader_ok(r))
			return 0;
		if (width < 0 || height < 0 || nbytes % 4 != 0 ||
		    (nbytes > 0 && !states)) {
			display_protocol_fail(d, "malformed xdg_toplevel.configure event");
			return -1;
		}
		if (width > 0 && height > 0) {
			s->pending_width = (uint32_t)width;
			s->pending_height = (uint32_t)height;
			s->pending_has_size = true;
		} else {
			s->pending_has_size = false;
		}
		s->pending_states = normalise_toplevel_states(states, nbytes);
		return 0;
	}
	case XDG_TOPLEVEL_CLOSE:
		s->closed = true;
		if (d->callbacks.surface_close)
			d->callbacks.surface_close(d->callback_data, s);
		return 0;
	default:
		return 1;
	}
}

static int handle_xdg_popup_event(DtwDisplay *d, const DtwObject *obj,
				  const DtwEvent *ev, DtwWireReader *r)
{
	DtwSurface *s = obj->ptr;

	if (!s)
		return 1;
	switch (ev->opcode) {
	case XDG_POPUP_CONFIGURE: {
		int32_t x = dtw_reader_int(r);
		int32_t y = dtw_reader_int(r);
		int32_t width = dtw_reader_int(r);
		int32_t height = dtw_reader_int(r);

		if (!dtw_reader_ok(r))
			return 0;
		if (width < 0 || height < 0) {
			display_protocol_fail(d, "malformed xdg_popup.configure event");
			return -1;
		}
		s->popup_x = x;
		s->popup_y = y;
		s->popup_width = width > 0 ? (uint32_t)width : 0;
		s->popup_height = height > 0 ? (uint32_t)height : 0;
		s->has_popup_configure = true;
		return 0;
	}
	case XDG_POPUP_DONE:
		s->popup_done = true;
		if (d->callbacks.popup_done)
			d->callbacks.popup_done(d->callback_data, s);
		return 0;
	case XDG_POPUP_REPOSITIONED: {
		uint32_t token = dtw_reader_uint(r);

		if (!dtw_reader_ok(r))
			return 0;
		if (d->callbacks.popup_repositioned)
			d->callbacks.popup_repositioned(d->callback_data, s, token);
		return 0;
	}
	default:
		return 1;
	}
}

static int handle_decoration_event(DtwDisplay *d, const DtwObject *obj,
				   const DtwEvent *ev, DtwWireReader *r)
{
	DtwSurface *s = obj->ptr;

	if (ev->opcode != ZXDG_TOPLEVEL_DECORATION_CONFIGURE)
		return 1;
	uint32_t mode = dtw_reader_uint(r);

	if (!dtw_reader_ok(r) || !s)
		return 0;
	if (mode == DTW_DECORATION_CLIENT_SIDE || mode == DTW_DECORATION_SERVER_SIDE) {
		uint32_t old = s->decoration_mode;

		s->decoration_mode = mode;
		if (old != mode && d->callbacks.surface_decoration)
			d->callbacks.surface_decoration(d->callback_data, s, mode);
	}
	return 0;
}

static int handle_fractional_event(DtwDisplay *d, const DtwObject *obj,
				   const DtwEvent *ev, DtwWireReader *r)
{
	DtwSurface *s = obj->ptr;

	if (ev->opcode != WP_FRACTIONAL_SCALE_PREFERRED_SCALE)
		return 1;
	uint32_t scale = dtw_reader_uint(r);

	if (!dtw_reader_ok(r) || !s)
		return 0;
	s->preferred_scale = scale;
	if (d->callbacks.surface_preferred_scale)
		d->callbacks.surface_preferred_scale(d->callback_data, s, scale);
	return 0;
}

static void free_data_offer(DtwDataOffer *offer)
{
	size_t i;

	if (!offer)
		return;
	for (i = 0; i < offer->n_mimes; i++)
		free(offer->mimes[i]);
	free(offer->mimes);
	free(offer);
}

static int handle_data_device_event(DtwDisplay *d, const DtwEvent *ev, DtwWireReader *r)
{
	DtwCallbacks *cb = &d->callbacks;

	switch (ev->opcode) {
	case WL_DATA_DEVICE_DATA_OFFER: {
		uint32_t new_id = dtw_reader_uint(r);
		DtwDataOffer *offer;

		if (!dtw_reader_ok(r) || !new_id)
			return 0;
		offer = calloc(1, sizeof(*offer));
		if (!offer)
			return -1;
		if (!object_create_fixed(d, DTW_OBJ_DATA_OFFER, offer, 0, new_id)) {
			free(offer);
			return 0;
		}
		offer->id = new_id;
		if (cb->data_offer)
			cb->data_offer(d->callback_data, new_id);
		return 0;
	}
	case WL_DATA_DEVICE_ENTER: {
		uint32_t serial = dtw_reader_uint(r);
		uint32_t surface_id = dtw_reader_uint(r);
		int32_t x = dtw_reader_int(r);
		int32_t y = dtw_reader_int(r);
		uint32_t offer_id = dtw_reader_uint(r);
		DtwSurface *s;

		if (!dtw_reader_ok(r))
			return 0;
		s = surface_lookup(d, surface_id);
		d->data_drag_surface = s;
		d->last_serial = serial;
		if (cb->data_enter)
			cb->data_enter(d->callback_data, s, serial,
				       dtw_fixed_to_double(x), dtw_fixed_to_double(y),
				       offer_id);
		return 0;
	}
	case WL_DATA_DEVICE_LEAVE: {
		DtwSurface *s = d->data_drag_surface;

		d->data_drag_surface = NULL;
		if (cb->data_leave)
			cb->data_leave(d->callback_data, s);
		return 0;
	}
	case WL_DATA_DEVICE_MOTION: {
		uint32_t time = dtw_reader_uint(r);
		int32_t x = dtw_reader_int(r);
		int32_t y = dtw_reader_int(r);

		if (!dtw_reader_ok(r))
			return 0;
		if (cb->data_motion)
			cb->data_motion(d->callback_data, d->data_drag_surface, time,
					dtw_fixed_to_double(x), dtw_fixed_to_double(y));
		return 0;
	}
	case WL_DATA_DEVICE_DROP:
		if (cb->data_drop)
			cb->data_drop(d->callback_data, d->data_drag_surface);
		return 0;
	case WL_DATA_DEVICE_SELECTION: {
		uint32_t offer_id = dtw_reader_uint(r);

		if (!dtw_reader_ok(r))
			return 0;
		d->selection_offer_id = offer_id;
		if (cb->data_selection)
			cb->data_selection(d->callback_data, offer_id);
		return 0;
	}
	default:
		return 1;
	}
}

static int handle_data_offer_event(DtwDisplay *d, const DtwObject *obj,
				   const DtwEvent *ev, DtwWireReader *r)
{
	DtwDataOffer *offer = obj->ptr;
	DtwCallbacks *cb = &d->callbacks;

	if (!offer)
		return 0;
	switch (ev->opcode) {
	case WL_DATA_OFFER_EVENT_OFFER: {
		const char *mime = dtw_reader_string(r);

		if (!dtw_reader_ok(r) || !mime)
			return 0;
		if (offer->n_mimes < DTW_MAX_OFFER_MIMES) {
			if (offer->n_mimes == offer->cap_mimes) {
				size_t ncap = offer->cap_mimes ? offer->cap_mimes * 2 : 4;
				char **nm = realloc(offer->mimes, ncap * sizeof(*nm));

				if (!nm)
					return -1;
				offer->mimes = nm;
				offer->cap_mimes = ncap;
			}
			offer->mimes[offer->n_mimes] = strdup(mime);
			if (!offer->mimes[offer->n_mimes])
				return -1;
			offer->n_mimes++;
		}
		if (cb->data_offer_mime)
			cb->data_offer_mime(d->callback_data, offer->id, mime);
		return 0;
	}
	case WL_DATA_OFFER_EVENT_SOURCE_ACTIONS:
		if (dtw_reader_ok(r))
			offer->source_actions = dtw_reader_uint(r);
		return 0;
	case WL_DATA_OFFER_EVENT_ACTION:
		if (dtw_reader_ok(r))
			offer->action = dtw_reader_uint(r);
		return 0;
	default:
		return 1;
	}
}

static int handle_data_source_event(DtwDisplay *d, const DtwObject *obj,
				    const DtwEvent *ev, DtwWireReader *r)
{
	DtwDataSource *source = obj->ptr;
	DtwCallbacks *cb = &d->callbacks;

	if (!source)
		return 0;
	switch (ev->opcode) {
	case WL_DATA_SOURCE_TARGET: {
		const char *mime = dtw_reader_string(r);

		if (!dtw_reader_ok(r))
			return 0;
		if (cb->data_source_target)
			cb->data_source_target(d->callback_data, source->id, mime);
		return 0;
	}
	case WL_DATA_SOURCE_SEND: {
		const char *mime = dtw_reader_string(r);
		int fd;

		if (!dtw_reader_ok(r) || !mime)
			return 0;
		fd = dtw_connection_pop_fd(d->conn);
		if (fd < 0) {
			display_protocol_fail(d, "wl_data_source.send event without a file descriptor");
			return -1;
		}
		if (cb->data_source_send)
			cb->data_source_send(d->callback_data, source->id, mime, fd);
		close(fd);
		return 0;
	}
	case WL_DATA_SOURCE_CANCELLED:
		if (cb->data_source_cancelled)
			cb->data_source_cancelled(d->callback_data, source->id);
		return 0;
	case WL_DATA_SOURCE_DND_DROP_PERFORMED:
		if (cb->data_source_drop_performed)
			cb->data_source_drop_performed(d->callback_data, source->id);
		return 0;
	case WL_DATA_SOURCE_DND_FINISHED:
		if (cb->data_source_dnd_finished)
			cb->data_source_dnd_finished(d->callback_data, source->id);
		return 0;
	case WL_DATA_SOURCE_ACTION:
		(void)dtw_reader_uint(r);
		return 0;
	default:
		return 1;
	}
}

static int handle_buffer_event(DtwDisplay *d, const DtwObject *obj,
			       const DtwEvent *ev, DtwWireReader *r)
{
	DtwShmBuffer *b = obj->ptr;

	(void)r;
	if (ev->opcode != WL_BUFFER_RELEASE)
		return 1;
	if (!b)
		return 0;
	if (!b->owner) {
		/* Active cursor buffer: keep it alive for reuse. */
		b->busy = false;
		if (b->retired) {
			if (b->id) {
				send_simple(d, b->id, WL_BUFFER_DESTROY);
				object_remove(d, b->id);
				b->id = 0;
			}
			buffer_free_mapping(b);
			free(b);
		}
		return 0;
	}
	if (b->retired) {
		DtwSurface *owner = b->owner;

		if (b->id) {
			send_simple(d, b->id, WL_BUFFER_DESTROY);
			object_remove(d, b->id);
			b->id = 0;
		}
		buffer_free_mapping(b);
		if (owner)
			surface_remove_buffer_ptr(owner, b);
		free(b);
		return 0;
	}
	b->busy = false;
	if (d->callbacks.surface_buffer_release)
		d->callbacks.surface_buffer_release(d->callback_data, b->owner);
	return 0;
}

static int dispatch_event(DtwDisplay *d, const DtwEvent *ev)
{
	DtwWireReader r;
	DtwObject obj;
	int rc;

	dtw_reader_init(&r, ev->args, ev->nwords);
	if (ev->object_id == 1) {
		rc = handle_display_event(d, ev, &r);
	} else if (!object_lookup(d, ev->object_id, &obj)) {
		/* Event for an object destroyed locally or never known. */
		return 0;
	} else {
		switch (obj.type) {
		case DTW_OBJ_REGISTRY:
			rc = handle_registry_event(d, ev, &r);
			break;
		case DTW_OBJ_CALLBACK:
			rc = handle_callback_event(d, &obj, ev, &r);
			break;
		case DTW_OBJ_SHM:
			rc = handle_shm_event(d, ev, &r);
			break;
		case DTW_OBJ_WM_BASE:
			rc = handle_wm_base_event(d, ev, &r);
			break;
		case DTW_OBJ_SEAT:
			rc = handle_seat_event(d, ev, &r);
			break;
		case DTW_OBJ_POINTER:
			rc = handle_pointer_event(d, ev, &r);
			break;
		case DTW_OBJ_KEYBOARD:
			rc = handle_keyboard_event(d, ev, &r);
			break;
		case DTW_OBJ_TOUCH:
			rc = handle_touch_event(d, ev, &r);
			break;
		case DTW_OBJ_OUTPUT:
			rc = handle_output_event(d, &obj, ev, &r);
			break;
		case DTW_OBJ_SURFACE:
			rc = handle_surface_event(d, &obj, ev, &r);
			break;
		case DTW_OBJ_XDG_SURFACE:
			rc = handle_xdg_surface_event(d, &obj, ev, &r);
			break;
		case DTW_OBJ_XDG_TOPLEVEL:
			rc = handle_xdg_toplevel_event(d, &obj, ev, &r);
			break;
		case DTW_OBJ_XDG_POPUP:
			rc = handle_xdg_popup_event(d, &obj, ev, &r);
			break;
		case DTW_OBJ_DECORATION:
			rc = handle_decoration_event(d, &obj, ev, &r);
			break;
		case DTW_OBJ_FRACTIONAL:
			rc = handle_fractional_event(d, &obj, ev, &r);
			break;
		case DTW_OBJ_DATA_DEVICE:
			rc = handle_data_device_event(d, ev, &r);
			break;
		case DTW_OBJ_DATA_OFFER:
			rc = handle_data_offer_event(d, &obj, ev, &r);
			break;
		case DTW_OBJ_DATA_SOURCE:
			rc = handle_data_source_event(d, &obj, ev, &r);
			break;
		case DTW_OBJ_BUFFER:
			rc = handle_buffer_event(d, &obj, ev, &r);
			break;
		default:
			rc = 1;
			break;
		}
	}
	if (rc < 0)
		return -1;
	if (rc == 0 && (!dtw_reader_ok(&r) || dtw_reader_remaining(&r) != 0)) {
		const char *iface = ev->object_id == 1 ? "wl_display" : object_interface_name(obj.type);

		display_protocol_fail(d, "malformed %s event (opcode %u, %zu trailing words)",
				      iface, ev->opcode, dtw_reader_remaining(&r));
		return -1;
	}
	return 0;
}

/* ------------------------------------------------------------------ */
/* Display event loop plumbing                                         */
/* ------------------------------------------------------------------ */

static int display_flush_blocking(DtwDisplay *d)
{
	for (;;) {
		int r = dtw_connection_flush(d->conn);
		struct pollfd pfd;
		int pr;

		if (r == 0)
			return 0;
		if (r < 0) {
			int saved = errno;

			display_connection_error(d);
			errno = saved;
			return -1;
		}
		pfd.fd = dtw_connection_get_fd(d->conn);
		pfd.events = POLLOUT;
		pfd.revents = 0;
		do {
			pr = poll(&pfd, 1, -1);
		} while (pr < 0 && errno == EINTR);
		if (pr < 0) {
			display_fail_errno(d, "poll for Wayland write");
			return -1;
		}
		if (!(pfd.revents & POLLOUT)) {
			display_fail_message(d, "Wayland connection closed while writing");
			errno = EPIPE;
			return -1;
		}
	}
}

static int display_read_available(DtwDisplay *d)
{
	unsigned int i;

	for (i = 0; i < 64; i++) {
		int r = dtw_connection_read(d->conn);

		if (r < 0) {
			/* A peer may send a final batch (e.g. wl_display.error)
			 * and immediately close the socket.  Dispatch queued
			 * events first so the protocol error is reported with
			 * full details; only then surface the closed socket. */
			if (dtw_connection_has_event(d->conn)) {
				d->conn_error_pending = true;
				break;
			}
			display_connection_error(d);
			return -1;
		}
		if (r == 0)
			break;
	}
	return 0;
}

static bool display_check_failed(DtwDisplay *d)
{
	if (!d->failed)
		return false;
	errno = d->last_errno ? d->last_errno : EIO;
	return true;
}

/* ------------------------------------------------------------------ */
/* Public display API                                                  */
/* ------------------------------------------------------------------ */

DtwDisplay *dtw_display_connect_begin(const char *name, char *errbuf, size_t errlen)
{
	DtwDisplay *d = NULL;
	DtwConnection *conn = NULL;
	int fd = -1;
	char socket_name[128] = "";
	char path[sizeof(((struct sockaddr_un *)0)->sun_path)];
	const char *candidate = name;
	bool use_env_socket = false;
	struct sockaddr_un addr;
	char conn_err[160];

	if (name == NULL) {
		const char *env_socket = getenv("WAYLAND_SOCKET");

		if (env_socket && *env_socket) {
			char *end = NULL;
			long v;

			errno = 0;
			v = strtol(env_socket, &end, 10);
			if (errno || !end || *end || v < 0 || v > INT_MAX) {
				set_error_text(errbuf, errlen, "invalid WAYLAND_SOCKET value '%s'", env_socket);
				errno = EINVAL;
				return NULL;
			}
			fd = (int)v;
			{
				struct stat st;

				if (fcntl(fd, F_GETFD) < 0 || fstat(fd, &st) < 0 ||
				    !S_ISSOCK(st.st_mode)) {
					set_error_text(errbuf, errlen, "WAYLAND_SOCKET fd %d is not a socket", fd);
					errno = EBADF;
					return NULL;
				}
			}
			use_env_socket = true;
			snprintf(socket_name, sizeof(socket_name), "WAYLAND_SOCKET=%d", fd);
		} else {
			const char *env = getenv("WAYLAND_DISPLAY");

			candidate = (env && *env) ? env : "wayland-0";
		}
	}

	if (!use_env_socket) {
		if (candidate[0] == '/') {
			if (strlen(candidate) >= sizeof(path)) {
				set_error_text(errbuf, errlen, "Wayland socket path is too long");
				errno = ENAMETOOLONG;
				return NULL;
			}
			snprintf(path, sizeof(path), "%s", candidate);
			snprintf(socket_name, sizeof(socket_name), "%s", candidate);
		} else {
			const char *dir = getenv("XDG_RUNTIME_DIR");
			int n;

			if (!dir || !*dir) {
				set_error_text(errbuf, errlen, "XDG_RUNTIME_DIR is not set");
				errno = ENOENT;
				return NULL;
			}
			n = snprintf(path, sizeof(path), "%s/%s", dir, candidate);
			if (n < 0 || (size_t)n >= sizeof(path)) {
				set_error_text(errbuf, errlen, "Wayland socket path is too long");
				errno = ENAMETOOLONG;
				return NULL;
			}
			snprintf(socket_name, sizeof(socket_name), "%s", candidate);
		}
		memset(&addr, 0, sizeof(addr));
		addr.sun_family = AF_UNIX;
		memcpy(addr.sun_path, path, strlen(path) + 1);
		fd = socket(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0);
		if (fd < 0) {
			int saved = errno;

			set_error_text(errbuf, errlen, "cannot create Wayland socket: %s", strerror(saved));
			errno = saved;
			return NULL;
		}
		if (connect(fd, (struct sockaddr *)&addr, sizeof(addr)) < 0) {
			int saved = errno;

			close(fd);
			set_error_text(errbuf, errlen, "cannot connect to Wayland socket '%s': %s",
				       path, strerror(saved));
			errno = saved;
			return NULL;
		}
	}

	conn = dtw_connection_new_from_fd(fd, conn_err, sizeof(conn_err));
	if (!conn) {
		int saved = errno;

		close(fd);
		set_error_text(errbuf, errlen, "%s", conn_err);
		errno = saved;
		return NULL;
	}
	if (use_env_socket)
		unsetenv("WAYLAND_SOCKET");

	d = calloc(1, sizeof(*d));
	if (!d) {
		int saved = errno;

		dtw_connection_destroy(conn);
		set_error_text(errbuf, errlen, "out of memory");
		errno = saved;
		return NULL;
	}
	d->conn = conn;
	snprintf(d->socket_name, sizeof(d->socket_name), "%s", socket_name);
	d->next_id = 2;
	d->keymap = dtw_keymap_new_default(NULL);

	d->registry_id = object_create(d, DTW_OBJ_REGISTRY, d, 0);
	if (!d->registry_id) {
		int saved = errno;

		dtw_display_disconnect(d);
		set_error_text(errbuf, errlen, "out of memory");
		errno = saved;
		return NULL;
	}
	if (send_new_id(d, 1, WL_DISPLAY_GET_REGISTRY, d->registry_id) < 0) {
		int saved = errno;

		dtw_display_disconnect(d);
		set_error_text(errbuf, errlen, "cannot queue wl_display.get_registry: %s",
			       strerror(saved));
		errno = saved;
		return NULL;
	}
	d->connect_phase = 0;
	d->connect_done = false;
	return d;
}

int dtw_display_connect_step(DtwDisplay *d, bool *need_write)
{
	if (need_write)
		*need_write = false;
	if (!d) {
		errno = EINVAL;
		return -1;
	}
	if (d->failed) {
		errno = d->last_errno ? d->last_errno : EIO;
		return -1;
	}
	if (d->connect_done)
		return 1;
	for (;;) {
		int n = dtw_display_dispatch_pending(d);

		if (n < 0)
			return -1;
		if (d->sync_done) {
			d->sync_done = false;
			d->sync_pending = false;
			d->connect_phase++;
		}
		if (d->connect_phase == 0 || d->connect_phase == 2) {
			if (!d->sync_pending) {
				if (dtw_display_sync(d) < 0)
					return -1;
				d->connect_phase++;
			}
		}
		if (d->connect_phase >= 4) {
			if (!d->compositor_id || !d->shm_id || !d->wm_base_id) {
				display_fail_message(d, "Wayland compositor is missing required globals (wl_compositor, wl_shm, xdg_wm_base)");
				d->last_errno = ENOTSUP;
				errno = ENOTSUP;
				return -1;
			}
			if (!d->xrgb8888) {
				display_fail_message(d, "Wayland compositor did not advertise wl_shm XRGB8888");
				d->last_errno = ENOTSUP;
				errno = ENOTSUP;
				return -1;
			}
			d->connect_done = true;
			return 1;
		}
		int fr = dtw_display_flush(d);

		if (fr < 0) {
			if (errno == EAGAIN) {
				if (need_write)
					*need_write = true;
				return 0;
			}
			return -1;
		}
		int pr = dtw_display_prepare_read(d);

		if (pr < 0)
			return -1;
		if (pr > 0)
			continue;
		int rr = dtw_display_read_events(d);

		if (rr < 0)
			return -1;
		pr = dtw_display_prepare_read(d);
		if (pr < 0)
			return -1;
		if (pr > 0)
			continue;
		dtw_display_cancel_read(d);
		return 0;
	}
}

DtwDisplay *dtw_display_connect(const char *name, char *errbuf, size_t errlen)
{
	DtwDisplay *d = dtw_display_connect_begin(name, errbuf, errlen);

	if (!d)
		return NULL;
	for (;;) {
		bool need_write = false;
		int r = dtw_display_connect_step(d, &need_write);

		if (r == 1)
			return d;
		if (r < 0)
			goto fail;
		struct pollfd pfd;
		int pr;

		pfd.fd = dtw_display_get_fd(d);
		pfd.events = POLLIN | (need_write ? POLLOUT : 0);
		pfd.revents = 0;
		do {
			pr = poll(&pfd, 1, -1);
		} while (pr < 0 && errno == EINTR);
		if (pr < 0) {
			display_fail_errno(d, "poll for Wayland events");
			goto fail;
		}
		if (pfd.revents & POLLNVAL) {
			display_fail_message(d, "Wayland connection closed");
			d->last_errno = EBADF;
			goto fail;
		}
	}
	/* Roundtrip 1: receive registry globals (and bind them on the fly).
	 * Roundtrip 2: let the compositor process the binds so wl_shm formats,
	 * seat capabilities/name and output info are available immediately. */
fail:
	{
		char msgcopy[sizeof(d->error_message)];
		int saved = d->last_errno ? d->last_errno : EIO;

		snprintf(msgcopy, sizeof(msgcopy), "%s", dtw_display_get_error_message(d));
		dtw_display_disconnect(d);
		set_error_text(errbuf, errlen, "%s", msgcopy);
		errno = saved;
		return NULL;
	}
}

void dtw_display_disconnect(DtwDisplay *d)
{
	size_t i;

	if (!d)
		return;
	while (d->n_surfaces > 0)
		dtw_surface_destroy(d->surfaces[d->n_surfaces - 1]);
	for (i = 0; i < d->n_objects; i++) {
		DtwObject *o = &d->objects[i];

		if (o->type == DTW_OBJ_BUFFER && o->ptr) {
			DtwShmBuffer *b = o->ptr;

			buffer_free_mapping(b);
			free(b);
		} else if (o->type == DTW_OBJ_OUTPUT && o->ptr) {
			free(o->ptr);
		} else if (o->type == DTW_OBJ_DATA_OFFER && o->ptr) {
			free_data_offer(o->ptr);
		} else if (o->type == DTW_OBJ_DATA_SOURCE && o->ptr) {
			free(o->ptr);
		}
	}
	free(d->cursor_pixels);
	dtw_keymap_unref(d->keymap);
	free(d->objects);
	free(d->outputs);
	free(d->surfaces);
	dtw_connection_destroy(d->conn);
	free(d);
}

int dtw_display_get_fd(const DtwDisplay *display)
{
	return display && display->conn ? dtw_connection_get_fd(display->conn) : -1;
}

const char *dtw_display_get_socket_name(const DtwDisplay *display)
{
	return display ? display->socket_name : NULL;
}

void dtw_display_set_callbacks(DtwDisplay *display, const DtwCallbacks *callbacks,
			       void *user_data)
{
	if (!display)
		return;
	if (callbacks)
		display->callbacks = *callbacks;
	else
		memset(&display->callbacks, 0, sizeof(display->callbacks));
	display->callback_data = user_data;
}

const DtwErrorInfo *dtw_display_get_error(const DtwDisplay *display)
{
	return display && display->has_error ? &display->error : NULL;
}

const char *dtw_display_get_error_message(const DtwDisplay *display)
{
	if (!display)
		return NULL;
	if (display->error_message[0])
		return display->error_message;
	if (display->failed && display->last_errno)
		return strerror(display->last_errno);
	return NULL;
}

int dtw_display_flush(DtwDisplay *display)
{
	int r;

	if (!display) {
		errno = EINVAL;
		return -1;
	}
	if (display_check_failed(display))
		return -1;
	r = dtw_connection_flush(display->conn);
	if (r == 0)
		return 0;
	if (r == 1) {
		errno = EAGAIN;
		return -1;
	}
	{
		int saved = errno;

		display_connection_error(display);
		errno = saved;
		return -1;
	}
}

int dtw_display_dispatch_pending(DtwDisplay *display)
{
	DtwDisplay *d = display;
	int count = 0;

	if (!d) {
		errno = EINVAL;
		return -1;
	}
	if (display_check_failed(d))
		return -1;
	for (;;) {
		DtwEvent ev;
		int r, hr;

		r = dtw_connection_poll_event(d->conn, &ev);
		if (r == 0)
			break;
		if (r < 0) {
			display_connection_error(d);
			return -1;
		}
		count++;
		hr = dispatch_event(d, &ev);
		dtw_event_destroy(&ev);
		if (hr < 0) {
			if (d->last_errno)
				errno = d->last_errno;
			return -1;
		}
	}
	if (d->conn_error_pending && !d->failed) {
		d->conn_error_pending = false;
		display_connection_error(d);
		return -1;
	}
	return count;
}

int dtw_display_sync(DtwDisplay *display)
{
	DtwDisplay *d = display;
	uint32_t id;

	if (!d) {
		errno = EINVAL;
		return -1;
	}
	if (display_check_failed(d))
		return -1;
	if (d->sync_pending) {
		errno = EBUSY;
		return -1;
	}
	id = object_create(d, DTW_OBJ_CALLBACK, NULL, DTW_CB_SYNC);
	if (!id)
		return -1;
	if (send_new_id(d, 1, WL_DISPLAY_SYNC, id) < 0) {
		int saved = errno;

		object_remove(d, id);
		errno = saved;
		return -1;
	}
	d->sync_callback_id = id;
	d->sync_pending = true;
	d->sync_done = false;
	return 0;
}

int dtw_display_roundtrip(DtwDisplay *display)
{
	DtwDisplay *d = display;

	if (!d) {
		errno = EINVAL;
		return -1;
	}
	if (display_check_failed(d))
		return -1;
	if (!d->sync_pending) {
		if (dtw_display_sync(d) < 0)
			return -1;
	}
	while (!d->sync_done) {
		struct pollfd pfd;
		bool had_events;
		int count, pr;

		/* Dispatch buffered events (including any final batch that
		 * arrived together with EOF) before attempting more I/O. */
		had_events = dtw_connection_has_event(d->conn) || d->conn_error_pending;
		count = dtw_display_dispatch_pending(d);
		if (count < 0)
			return -1;
		if (d->sync_done)
			break;
		if (had_events)
			continue;
		if (display_flush_blocking(d) < 0)
			return -1;
		if (d->sync_done)
			break;
		count = dtw_display_dispatch_pending(d);
		if (count < 0)
			return -1;
		if (d->sync_done)
			break;
		if (count > 0)
			continue;
		pfd.fd = dtw_connection_get_fd(d->conn);
		pfd.events = POLLIN;
		pfd.revents = 0;
		do {
			pr = poll(&pfd, 1, -1);
		} while (pr < 0 && errno == EINTR);
		if (pr < 0) {
			display_fail_errno(d, "poll for Wayland events");
			return -1;
		}
		if (pfd.revents & POLLIN) {
			if (display_read_available(d) < 0)
				return -1;
			continue;
		}
		if (pfd.revents & (POLLHUP | POLLERR | POLLNVAL)) {
			display_fail_message(d, "Wayland connection closed");
			errno = EPIPE;
			return -1;
		}
	}
	d->sync_done = false;
	return 0;
}

int dtw_display_dispatch(DtwDisplay *display)
{
	DtwDisplay *d = display;

	if (!d) {
		errno = EINVAL;
		return -1;
	}
	if (display_check_failed(d))
		return -1;
	for (;;) {
		struct pollfd pfd;
		int count, pr;

		count = dtw_display_dispatch_pending(d);
		if (count != 0)
			return count;
		if (display_flush_blocking(d) < 0)
			return -1;
		count = dtw_display_dispatch_pending(d);
		if (count != 0)
			return count;
		pfd.fd = dtw_connection_get_fd(d->conn);
		pfd.events = POLLIN;
		pfd.revents = 0;
		do {
			pr = poll(&pfd, 1, -1);
		} while (pr < 0 && errno == EINTR);
		if (pr < 0) {
			display_fail_errno(d, "poll for Wayland events");
			return -1;
		}
		if (pfd.revents & POLLIN) {
			if (display_read_available(d) < 0)
				return -1;
			continue;
		}
		if (pfd.revents & (POLLHUP | POLLERR | POLLNVAL)) {
			display_fail_message(d, "Wayland connection closed");
			errno = EPIPE;
			return -1;
		}
	}
}

int dtw_display_prepare_read(DtwDisplay *display)
{
	DtwDisplay *d = display;

	if (!d) {
		errno = EINVAL;
		return -1;
	}
	if (display_check_failed(d))
		return -1;
	if (d->read_in_progress) {
		errno = EBUSY;
		return -1;
	}
	if (dtw_connection_has_event(d->conn))
		return 1;
	d->read_in_progress = true;
	return 0;
}

int dtw_display_read_events(DtwDisplay *display)
{
	DtwDisplay *d = display;

	if (!d) {
		errno = EINVAL;
		return -1;
	}
	if (!d->read_in_progress) {
		errno = EINVAL;
		return -1;
	}
	d->read_in_progress = false;
	if (display_check_failed(d))
		return -1;
	return display_read_available(d);
}

void dtw_display_cancel_read(DtwDisplay *display)
{
	if (display)
		display->read_in_progress = false;
}

bool dtw_display_has_seat(const DtwDisplay *display)
{
	return display && display->has_seat;
}

const char *dtw_display_get_seat_name(const DtwDisplay *display)
{
	if (!display || !display->has_seat || !display->seat_name[0])
		return NULL;
	return display->seat_name;
}

uint32_t dtw_display_get_seat_capabilities(const DtwDisplay *display)
{
	return display ? display->seat_caps : 0;
}

size_t dtw_display_get_output_count(const DtwDisplay *display)
{
	return display ? display->n_outputs : 0;
}

DtwOutput *dtw_display_get_output(const DtwDisplay *display, size_t index)
{
	if (!display || index >= display->n_outputs)
		return NULL;
	return display->outputs[index];
}

int32_t dtw_output_get_width(const DtwOutput *output)
{
	return output ? output->width : 0;
}

int32_t dtw_output_get_height(const DtwOutput *output)
{
	return output ? output->height : 0;
}

int32_t dtw_output_get_scale(const DtwOutput *output)
{
	return output && output->scale > 0 ? output->scale : 1;
}

int32_t dtw_output_get_x(const DtwOutput *output)
{
	return output ? output->x : 0;
}

int32_t dtw_output_get_y(const DtwOutput *output)
{
	return output ? output->y : 0;
}

int32_t dtw_output_get_transform(const DtwOutput *output)
{
	return output ? output->transform : 0;
}

const char *dtw_output_get_model(const DtwOutput *output)
{
	return output ? output->model : NULL;
}

/* ------------------------------------------------------------------ */
/* Keymap/input queries and data device API                            */
/* ------------------------------------------------------------------ */

DtwKeymap *dtw_display_get_keymap(const DtwDisplay *display)
{
	return display ? display->keymap : NULL;
}

bool dtw_display_has_keymap(const DtwDisplay *display)
{
	return display && dtw_keymap_is_valid(display->keymap);
}

uint32_t dtw_display_get_last_serial(const DtwDisplay *display)
{
	return display ? display->last_serial : 0;
}

uint32_t dtw_display_get_modifiers(const DtwDisplay *display)
{
	if (!display)
		return 0;
	if (display->keymap && dtw_keymap_has_xkb(display->keymap))
		return dtw_keymap_get_modifiers(display->keymap);
	return display->depressed_mods | display->latched_mods | display->locked_mods;
}

uint32_t dtw_display_get_depressed_modifiers(const DtwDisplay *display)
{
	return display ? display->depressed_mods : 0;
}

uint32_t dtw_display_get_latched_modifiers(const DtwDisplay *display)
{
	return display ? display->latched_mods : 0;
}

uint32_t dtw_display_get_locked_modifiers(const DtwDisplay *display)
{
	return display ? display->locked_mods : 0;
}

uint32_t dtw_display_get_group(const DtwDisplay *display)
{
	return display ? display->group : 0;
}

uint32_t dtw_display_get_led_state(const DtwDisplay *display)
{
	return display ? dtw_keymap_get_led_state(display->keymap) : 0;
}

uint32_t dtw_display_key_get_keysym(const DtwDisplay *display, uint32_t evdev_keycode,
				    uint32_t *utf8_out)
{
	if (utf8_out)
		*utf8_out = 0;
	return display ? dtw_keymap_get_keysym(display->keymap, evdev_keycode, utf8_out) : 0;
}

uint32_t dtw_display_get_last_key_keysym(const DtwDisplay *display)
{
	return display ? display->last_key_keysym : 0;
}

uint32_t dtw_display_get_last_key_utf8(const DtwDisplay *display)
{
	return display ? display->last_key_utf8 : 0;
}

uint32_t dtw_display_get_last_key_consumed_modifiers(const DtwDisplay *display)
{
	return display ? display->last_key_consumed : 0;
}

uint32_t dtw_display_get_last_key_level(const DtwDisplay *display)
{
	return display ? display->last_key_level : 0;
}

uint32_t dtw_display_get_last_key_layout(const DtwDisplay *display)
{
	return display ? display->last_key_layout : 0;
}

bool dtw_display_has_data_device(const DtwDisplay *display)
{
	return display && display->data_device_id != 0;
}

uint32_t dtw_display_create_data_source(DtwDisplay *display)
{
	DtwDataSource *source;
	uint32_t id;

	if (!display || !display->data_device_manager_id || !display->data_device_id)
		return 0;
	id = object_create(display, DTW_OBJ_DATA_SOURCE, NULL, 0);
	if (!id)
		return 0;
	source = calloc(1, sizeof(*source));
	if (!source) {
		object_remove(display, id);
		return 0;
	}
	source->id = id;
	{
		DtwObject *o = object_find(display, id);

		if (!o) {
			free(source);
			return 0;
		}
		o->ptr = source;
	}
	if (send_new_id(display, display->data_device_manager_id,
			WL_DATA_DEVICE_MANAGER_CREATE_DATA_SOURCE, id) < 0) {
		object_remove(display, id);
		free(source);
		return 0;
	}
	return id;
}

void dtw_data_source_offer(DtwDisplay *display, uint32_t source_id, const char *mime_type)
{
	if (!display || !mime_type || !data_source_lookup(display, source_id))
		return;
	send_string(display, source_id, WL_DATA_SOURCE_OFFER, mime_type);
}

void dtw_data_source_set_actions(DtwDisplay *display, uint32_t source_id, uint32_t actions)
{
	if (!display || !data_source_lookup(display, source_id))
		return;
	if (display->data_device_manager_version >= 3u)
		send_uint(display, source_id, WL_DATA_SOURCE_SET_ACTIONS, actions);
}

void dtw_data_source_destroy(DtwDisplay *display, uint32_t source_id)
{
	DtwDataSource *source;

	if (!display || !source_id)
		return;
	source = data_source_lookup(display, source_id);
	if (!source)
		return;
	send_simple(display, source_id, WL_DATA_SOURCE_DESTROY);
	object_remove(display, source_id);
	free(source);
}

int dtw_display_set_selection(DtwDisplay *display, uint32_t source_id, uint32_t serial)
{
	DtwWireBuf buf;

	if (!display || !display->data_device_id) {
		errno = ENOTSUP;
		return -1;
	}
	if (source_id && !data_source_lookup(display, source_id)) {
		errno = EINVAL;
		return -1;
	}
	dtw_wire_buf_init(&buf);
	if (dtw_wire_begin(&buf, display->data_device_id, WL_DATA_DEVICE_SET_SELECTION) < 0 ||
	    dtw_wire_put_uint32(&buf, source_id) < 0 ||
	    dtw_wire_put_uint32(&buf, serial) < 0 ||
	    dtw_wire_end(&buf) < 0) {
		int saved = errno;

		dtw_wire_buf_destroy(&buf);
		errno = saved;
		return -1;
	}
	return buf_submit(display, &buf);
}

int dtw_display_start_drag(DtwDisplay *display, uint32_t source_id, DtwSurface *origin,
			   DtwSurface *icon, uint32_t serial)
{
	DtwWireBuf buf;

	if (!display || !display->data_device_id || !origin || !origin->surface_id ||
	    (source_id && !data_source_lookup(display, source_id))) {
		errno = EINVAL;
		return -1;
	}
	if (icon && (!icon->surface_id || icon->display != display)) {
		errno = EINVAL;
		return -1;
	}
	dtw_wire_buf_init(&buf);
	if (dtw_wire_begin(&buf, display->data_device_id, WL_DATA_DEVICE_START_DRAG) < 0 ||
	    dtw_wire_put_uint32(&buf, source_id) < 0 ||
	    dtw_wire_put_uint32(&buf, origin->surface_id) < 0 ||
	    dtw_wire_put_uint32(&buf, icon ? icon->surface_id : 0) < 0 ||
	    dtw_wire_put_uint32(&buf, serial) < 0 ||
	    dtw_wire_end(&buf) < 0) {
		int saved = errno;

		dtw_wire_buf_destroy(&buf);
		errno = saved;
		return -1;
	}
	return buf_submit(display, &buf);
}

void dtw_data_offer_accept(DtwDisplay *display, uint32_t offer_id, uint32_t serial,
			   const char *mime_type)
{
	DtwWireBuf buf;

	if (!display || !data_offer_lookup(display, offer_id))
		return;
	dtw_wire_buf_init(&buf);
	if (dtw_wire_begin(&buf, offer_id, WL_DATA_OFFER_ACCEPT) < 0 ||
	    dtw_wire_put_uint32(&buf, serial) < 0 ||
	    dtw_wire_put_string(&buf, mime_type) < 0 ||
	    dtw_wire_end(&buf) < 0) {
		dtw_wire_buf_destroy(&buf);
		return;
	}
	(void)buf_submit(display, &buf);
}

int dtw_data_offer_receive(DtwDisplay *display, uint32_t offer_id, const char *mime_type,
			   int fd)
{
	DtwWireBuf buf;

	if (!display || !mime_type || fd < 0 || !data_offer_lookup(display, offer_id)) {
		errno = EINVAL;
		return -1;
	}
	dtw_wire_buf_init(&buf);
	if (dtw_wire_begin(&buf, offer_id, WL_DATA_OFFER_RECEIVE) < 0 ||
	    dtw_wire_put_string(&buf, mime_type) < 0 ||
	    dtw_wire_put_fd(&buf, fd) < 0 ||
	    dtw_wire_end(&buf) < 0) {
		int saved = errno;

		dtw_wire_buf_destroy(&buf);
		errno = saved;
		return -1;
	}
	return buf_submit(display, &buf);
}

void dtw_data_offer_set_actions(DtwDisplay *display, uint32_t offer_id, uint32_t actions,
				uint32_t preferred)
{
	DtwWireBuf buf;

	if (!display || !data_offer_lookup(display, offer_id))
		return;
	dtw_wire_buf_init(&buf);
	if (dtw_wire_begin(&buf, offer_id, WL_DATA_OFFER_SET_ACTIONS) < 0 ||
	    dtw_wire_put_uint32(&buf, actions) < 0 ||
	    dtw_wire_put_uint32(&buf, preferred) < 0 ||
	    dtw_wire_end(&buf) < 0) {
		dtw_wire_buf_destroy(&buf);
		return;
	}
	(void)buf_submit(display, &buf);
}

void dtw_data_offer_finish(DtwDisplay *display, uint32_t offer_id)
{
	if (!display || !data_offer_lookup(display, offer_id))
		return;
	(void)send_simple(display, offer_id, WL_DATA_OFFER_FINISH);
}

void dtw_data_offer_destroy(DtwDisplay *display, uint32_t offer_id)
{
	DtwDataOffer *offer;

	if (!display || !offer_id)
		return;
	offer = data_offer_lookup(display, offer_id);
	if (!offer)
		return;
	send_simple(display, offer_id, WL_DATA_OFFER_DESTROY);
	if (display->selection_offer_id == offer_id)
		display->selection_offer_id = 0;
	object_remove(display, offer_id);
	free_data_offer(offer);
}

size_t dtw_data_offer_get_mime_count(DtwDisplay *display, uint32_t offer_id)
{
	DtwDataOffer *offer = data_offer_lookup(display, offer_id);

	return offer ? offer->n_mimes : 0;
}

const char *dtw_data_offer_get_mime(DtwDisplay *display, uint32_t offer_id, size_t index)
{
	DtwDataOffer *offer = data_offer_lookup(display, offer_id);

	if (!offer || index >= offer->n_mimes)
		return NULL;
	return offer->mimes[index];
}
