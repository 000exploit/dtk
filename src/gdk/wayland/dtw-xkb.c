/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK Wayland XKB keymap/state wrapper.
 *
 * Uses libxkbcommon when built with DTK_WAYLAND_HAVE_XKBCOMMON (pkg-config
 * xkbcommon).  Without it a dependency-free US-layout fallback keeps the API
 * functional.  Wayland keycodes are raw Linux evdev codes; XKB keycodes add
 * the standard 8-keycode offset.
 */
#include "dtk-wayland.h"

#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>

#ifdef DTK_WAYLAND_HAVE_XKBCOMMON
#include <xkbcommon/xkbcommon.h>
#endif

#define DTW_XKB_KEYCODE_OFFSET 8u
#define DTW_XKB_MAX_KEYMAP_SIZE (16u * 1024u * 1024u)

struct DtwKeymap {
	int ref_count;
	bool valid;
	bool have_xkb;
	uint32_t depressed;
	uint32_t latched;
	uint32_t locked;
	uint32_t group;
#ifdef DTK_WAYLAND_HAVE_XKBCOMMON
	struct xkb_context *xkb_context;
	struct xkb_keymap *xkb_keymap;
	struct xkb_state *xkb_state;
#endif
};

static bool keycode_ok(uint32_t evdev_keycode)
{
	return evdev_keycode > 0 && evdev_keycode <= 0xffffu;
}

static DtwKeymap *keymap_alloc(void)
{
	DtwKeymap *km = calloc(1, sizeof(*km));

	if (!km) {
		errno = ENOMEM;
		return NULL;
	}
	km->ref_count = 1;
	km->valid = true;
	return km;
}

static void keymap_clear_xkb(DtwKeymap *km)
{
#ifdef DTK_WAYLAND_HAVE_XKBCOMMON
	if (km->xkb_state) {
		xkb_state_unref(km->xkb_state);
		km->xkb_state = NULL;
	}
	if (km->xkb_keymap) {
		xkb_keymap_unref(km->xkb_keymap);
		km->xkb_keymap = NULL;
	}
	if (km->xkb_context) {
		xkb_context_unref(km->xkb_context);
		km->xkb_context = NULL;
	}
#endif
	km->have_xkb = false;
}

DtwKeymap *dtw_keymap_new_default(const char *layout)
{
	DtwKeymap *km = keymap_alloc();

	if (!km)
		return NULL;
#ifdef DTK_WAYLAND_HAVE_XKBCOMMON
	struct xkb_context *ctx = xkb_context_new(XKB_CONTEXT_NO_FLAGS);
	struct xkb_keymap *keymap = NULL;
	struct xkb_state *state = NULL;
	struct xkb_rule_names names = {
		.rules = "evdev",
		.model = "pc105",
		.layout = (layout && *layout) ? layout : "us",
		.variant = NULL,
		.options = NULL,
	};

	if (ctx)
		keymap = xkb_keymap_new_from_names(ctx, &names, XKB_KEYMAP_COMPILE_NO_FLAGS);
	if (keymap)
		state = xkb_state_new(keymap);
	if (ctx && keymap && state) {
		km->xkb_context = ctx;
		km->xkb_keymap = keymap;
		km->xkb_state = state;
		km->have_xkb = true;
		return km;
	}
	if (state)
		xkb_state_unref(state);
	if (keymap)
		xkb_keymap_unref(keymap);
	if (ctx)
		xkb_context_unref(ctx);
#else
	(void)layout;
#endif
	/* Fallback: US layout table in dtw-keysyms.c. */
	return km;
}

static DtwKeymap *keymap_from_string_internal(const char *data, size_t len)
{
	if (!data || len == 0 || len > DTW_XKB_MAX_KEYMAP_SIZE) {
		errno = EINVAL;
		return NULL;
	}
	DtwKeymap *km = keymap_alloc();

	if (!km)
		return NULL;
#ifdef DTK_WAYLAND_HAVE_XKBCOMMON
	char *copy = malloc(len + 1u);

	if (!copy) {
		km->valid = false;
		dtw_keymap_unref(km);
		errno = ENOMEM;
		return NULL;
	}
	memcpy(copy, data, len);
	copy[len] = '\0';
	struct xkb_context *ctx = xkb_context_new(XKB_CONTEXT_NO_FLAGS);
	struct xkb_keymap *keymap = NULL;
	struct xkb_state *state = NULL;

	if (ctx)
		keymap = xkb_keymap_new_from_string(ctx, copy, XKB_KEYMAP_FORMAT_TEXT_V1,
						    XKB_KEYMAP_COMPILE_NO_FLAGS);
	free(copy);
	if (keymap)
		state = xkb_state_new(keymap);
	if (ctx && keymap && state) {
		km->xkb_context = ctx;
		km->xkb_keymap = keymap;
		km->xkb_state = state;
		km->have_xkb = true;
		return km;
	}
	if (state)
		xkb_state_unref(state);
	if (keymap)
		xkb_keymap_unref(keymap);
	if (ctx)
		xkb_context_unref(ctx);
	km->valid = false;
	dtw_keymap_unref(km);
	errno = EPROTO;
	return NULL;
#else
	(void)data;
	(void)len;
	/* No xkbcommon: keep fallback keymap valid. */
	return km;
#endif
}

DtwKeymap *dtw_keymap_new_from_string(const char *data, size_t len)
{
	return keymap_from_string_internal(data, len);
}

DtwKeymap *dtw_keymap_new_from_fd(int fd, size_t size)
{
	char *data;
	size_t done = 0;
	DtwKeymap *km;

	if (fd < 0 || size == 0 || size > DTW_XKB_MAX_KEYMAP_SIZE) {
		errno = EINVAL;
		return NULL;
	}
	data = malloc(size);
	if (!data) {
		errno = ENOMEM;
		return NULL;
	}
	while (done < size) {
		ssize_t n = pread(fd, data + done, size - done, (off_t)done);

		if (n < 0) {
			if (errno == EINTR)
				continue;
			free(data);
			return NULL;
		}
		if (n == 0)
			break;
		done += (size_t)n;
	}
	if (done == 0) {
		free(data);
		errno = EINVAL;
		return NULL;
	}
	km = keymap_from_string_internal(data, done);
	free(data);
	return km;
}

DtwKeymap *dtw_keymap_ref(DtwKeymap *keymap)
{
	if (keymap)
		keymap->ref_count++;
	return keymap;
}

void dtw_keymap_unref(DtwKeymap *keymap)
{
	if (!keymap)
		return;
	if (--keymap->ref_count > 0)
		return;
	keymap_clear_xkb(keymap);
	free(keymap);
}

bool dtw_keymap_is_valid(const DtwKeymap *keymap)
{
	return keymap && keymap->valid;
}

bool dtw_keymap_has_xkb(const DtwKeymap *keymap)
{
	return keymap && keymap->have_xkb;
}

char *dtw_keymap_get_as_string(const DtwKeymap *keymap)
{
	if (!keymap)
		return NULL;
#ifdef DTK_WAYLAND_HAVE_XKBCOMMON
	if (keymap->have_xkb && keymap->xkb_keymap)
		return xkb_keymap_get_as_string(keymap->xkb_keymap, XKB_KEYMAP_FORMAT_TEXT_V1);
#endif
	return NULL;
}

void dtw_keymap_update_modifiers(DtwKeymap *keymap, uint32_t depressed, uint32_t latched,
				 uint32_t locked, uint32_t group)
{
	if (!keymap)
		return;
	keymap->depressed = depressed;
	keymap->latched = latched;
	keymap->locked = locked;
	keymap->group = group;
#ifdef DTK_WAYLAND_HAVE_XKBCOMMON
	if (keymap->have_xkb && keymap->xkb_state)
		xkb_state_update_mask(keymap->xkb_state, depressed, latched, locked, 0, 0, group);
#endif
}

void dtw_keymap_update_key(DtwKeymap *keymap, uint32_t evdev_keycode, bool pressed)
{
	if (!keymap || !keycode_ok(evdev_keycode))
		return;
#ifdef DTK_WAYLAND_HAVE_XKBCOMMON
	if (keymap->have_xkb && keymap->xkb_state) {
		enum xkb_key_direction dir = pressed ? XKB_KEY_DOWN : XKB_KEY_UP;

		xkb_state_update_key(keymap->xkb_state, evdev_keycode + DTW_XKB_KEYCODE_OFFSET,
				     dir);
	}
#else
	(void)pressed;
#endif
}

uint32_t dtw_keymap_get_keysym(DtwKeymap *keymap, uint32_t evdev_keycode, uint32_t *utf8_out)
{
	if (utf8_out)
		*utf8_out = 0;
	if (!keymap || !keycode_ok(evdev_keycode))
		return 0;
#ifdef DTK_WAYLAND_HAVE_XKBCOMMON
	if (keymap->have_xkb && keymap->xkb_keymap && keymap->xkb_state) {
		xkb_keycode_t kc = (xkb_keycode_t)(evdev_keycode + DTW_XKB_KEYCODE_OFFSET);
		xkb_keysym_t sym = xkb_state_key_get_one_sym(keymap->xkb_state, kc);

		if (utf8_out)
			*utf8_out = xkb_state_key_get_utf32(keymap->xkb_state, kc);
		return (uint32_t)sym;
	}
#endif
	{
		uint32_t base = dtw_keycode_to_keysym(evdev_keycode, false);
		bool shift = ((keymap->depressed | keymap->latched) & DTW_MOD_SHIFT) != 0;
		uint32_t sym;

		if ((keymap->locked & DTW_MOD_CAPS) && base >= 'a' && base <= 'z')
			shift = !shift;
		sym = dtw_keycode_to_keysym(evdev_keycode, shift);
		if (utf8_out && sym >= 0x20u && sym <= 0x7eu)
			*utf8_out = sym;
		return sym;
	}
}

uint32_t dtw_keymap_get_utf8(DtwKeymap *keymap, uint32_t evdev_keycode)
{
	uint32_t utf8 = 0;

	(void)dtw_keymap_get_keysym(keymap, evdev_keycode, &utf8);
	return utf8;
}

uint32_t dtw_keymap_get_consumed_modifiers(DtwKeymap *keymap, uint32_t evdev_keycode)
{
	if (!keymap || !keycode_ok(evdev_keycode))
		return 0;
#ifdef DTK_WAYLAND_HAVE_XKBCOMMON
	if (keymap->have_xkb && keymap->xkb_state)
		return (uint32_t)xkb_state_key_get_consumed_mods2(
			keymap->xkb_state,
			(xkb_keycode_t)(evdev_keycode + DTW_XKB_KEYCODE_OFFSET),
			XKB_CONSUMED_MODE_XKB);
#endif
	return 0;
}

uint32_t dtw_keymap_get_level(DtwKeymap *keymap, uint32_t evdev_keycode)
{
	if (!keymap || !keycode_ok(evdev_keycode))
		return 0;
#ifdef DTK_WAYLAND_HAVE_XKBCOMMON
	if (keymap->have_xkb && keymap->xkb_state && keymap->xkb_keymap) {
		xkb_layout_index_t layout = xkb_state_key_get_layout(
			keymap->xkb_state,
			(xkb_keycode_t)(evdev_keycode + DTW_XKB_KEYCODE_OFFSET));

		return (uint32_t)xkb_state_key_get_level(
			keymap->xkb_state,
			(xkb_keycode_t)(evdev_keycode + DTW_XKB_KEYCODE_OFFSET), layout);
	}
#endif
	return (keymap->depressed | keymap->latched) & DTW_MOD_SHIFT ? 1u : 0u;
}

uint32_t dtw_keymap_get_layout(DtwKeymap *keymap, uint32_t evdev_keycode)
{
	if (!keymap || !keycode_ok(evdev_keycode))
		return 0;
#ifdef DTK_WAYLAND_HAVE_XKBCOMMON
	if (keymap->have_xkb && keymap->xkb_state)
		return (uint32_t)xkb_state_key_get_layout(
			keymap->xkb_state,
			(xkb_keycode_t)(evdev_keycode + DTW_XKB_KEYCODE_OFFSET));
#endif
	return keymap->group;
}

uint32_t dtw_keymap_get_modifiers(DtwKeymap *keymap)
{
	if (!keymap)
		return 0;
#ifdef DTK_WAYLAND_HAVE_XKBCOMMON
	if (keymap->have_xkb && keymap->xkb_state)
		return (uint32_t)xkb_state_serialize_mods(keymap->xkb_state,
							  XKB_STATE_MODS_EFFECTIVE);
#endif
	return keymap->depressed | keymap->latched | keymap->locked;
}

uint32_t dtw_keymap_get_led_state(DtwKeymap *keymap)
{
	uint32_t leds = 0;

	if (!keymap)
		return 0;
#ifdef DTK_WAYLAND_HAVE_XKBCOMMON
	if (keymap->have_xkb && keymap->xkb_state) {
		if (xkb_state_led_name_is_active(keymap->xkb_state, "Caps Lock"))
			leds |= DTW_LED_CAPS;
		if (xkb_state_led_name_is_active(keymap->xkb_state, "Num Lock"))
			leds |= DTW_LED_NUM;
		if (xkb_state_led_name_is_active(keymap->xkb_state, "Scroll Lock"))
			leds |= DTW_LED_SCROLL;
		return leds;
	}
#endif
	if (keymap->locked & DTW_MOD_CAPS)
		leds |= DTW_LED_CAPS;
	if (keymap->locked & DTW_MOD_NUM)
		leds |= DTW_LED_NUM;
	return leds;
}


