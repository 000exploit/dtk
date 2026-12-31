/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * Minimal evdev keycode -> XKB-style keysym translation for DTK's Wayland
 * frontend.  US layout only; no xkbcommon dependency.
 *
 * XKB keysym values are from the public X11/XKB keysymdef specification.
 */
#include "dtk-wayland.h"

#include <linux/input-event-codes.h>

typedef struct DtwKeyMap {
	uint16_t keycode;
	uint32_t normal;
	uint32_t shifted;
} DtwKeyMap;

#define K(c, n, s) { .keycode = (c), .normal = (uint32_t)(n), .shifted = (uint32_t)(s) }

static const DtwKeyMap keymap[] = {
	K(KEY_ESC, DTW_KEY_Escape, DTW_KEY_Escape),
	K(KEY_1, '1', '!'), K(KEY_2, '2', '@'), K(KEY_3, '3', '#'),
	K(KEY_4, '4', '$'), K(KEY_5, '5', '%'), K(KEY_6, '6', '^'),
	K(KEY_7, '7', '&'), K(KEY_8, '8', '*'), K(KEY_9, '9', '('),
	K(KEY_0, '0', ')'),
	K(KEY_MINUS, '-', '_'), K(KEY_EQUAL, '=', '+'),
	K(KEY_BACKSPACE, DTW_KEY_BackSpace, DTW_KEY_BackSpace),
	K(KEY_TAB, DTW_KEY_Tab, DTW_KEY_Tab),
	K(KEY_Q, 'q', 'Q'), K(KEY_W, 'w', 'W'), K(KEY_E, 'e', 'E'),
	K(KEY_R, 'r', 'R'), K(KEY_T, 't', 'T'), K(KEY_Y, 'y', 'Y'),
	K(KEY_U, 'u', 'U'), K(KEY_I, 'i', 'I'), K(KEY_O, 'o', 'O'),
	K(KEY_P, 'p', 'P'), K(KEY_LEFTBRACE, '[', '{'), K(KEY_RIGHTBRACE, ']', '}'),
	K(KEY_ENTER, DTW_KEY_Return, DTW_KEY_Return),
	K(KEY_LEFTCTRL, 0xffe3, 0xffe3),
	K(KEY_A, 'a', 'A'), K(KEY_S, 's', 'S'), K(KEY_D, 'd', 'D'),
	K(KEY_F, 'f', 'F'), K(KEY_G, 'g', 'G'), K(KEY_H, 'h', 'H'),
	K(KEY_J, 'j', 'J'), K(KEY_K, 'k', 'K'), K(KEY_L, 'l', 'L'),
	K(KEY_SEMICOLON, ';', ':'), K(KEY_APOSTROPHE, '\'', '"'),
	K(KEY_GRAVE, '`', '~'),
	K(KEY_LEFTSHIFT, 0xffe1, 0xffe1), K(KEY_BACKSLASH, '\\', '|'),
	K(KEY_Z, 'z', 'Z'), K(KEY_X, 'x', 'X'), K(KEY_C, 'c', 'C'),
	K(KEY_V, 'v', 'V'), K(KEY_B, 'b', 'B'), K(KEY_N, 'n', 'N'),
	K(KEY_M, 'm', 'M'), K(KEY_COMMA, ',', '<'), K(KEY_DOT, '.', '>'),
	K(KEY_SLASH, '/', '?'),
	K(KEY_RIGHTSHIFT, 0xffe2, 0xffe2), K(KEY_KPASTERISK, 0xffaa, 0xffaa),
	K(KEY_LEFTALT, 0xffe9, 0xffe9), K(KEY_SPACE, ' ', ' '),
	K(KEY_CAPSLOCK, 0xffe5, 0xffe5),
	K(KEY_F1, 0xffbe, 0xffbe), K(KEY_F2, 0xffbf, 0xffbf),
	K(KEY_F3, 0xffc0, 0xffc0), K(KEY_F4, 0xffc1, 0xffc1),
	K(KEY_F5, 0xffc2, 0xffc2), K(KEY_F6, 0xffc3, 0xffc3),
	K(KEY_F7, 0xffc4, 0xffc4), K(KEY_F8, 0xffc5, 0xffc5),
	K(KEY_F9, 0xffc6, 0xffc6), K(KEY_F10, 0xffc7, 0xffc7),
	K(KEY_NUMLOCK, 0xff7f, 0xff7f), K(KEY_SCROLLLOCK, 0xff14, 0xff14),
	K(KEY_KP7, 0xffb7, 0xffb7), K(KEY_KP8, 0xffb8, 0xffb8),
	K(KEY_KP9, 0xffb9, 0xffb9), K(KEY_KPMINUS, 0xffad, 0xffad),
	K(KEY_KP4, 0xffb4, 0xffb4), K(KEY_KP5, 0xffb5, 0xffb5),
	K(KEY_KP6, 0xffb6, 0xffb6), K(KEY_KPPLUS, 0xffab, 0xffab),
	K(KEY_KP1, 0xffb1, 0xffb1), K(KEY_KP2, 0xffb2, 0xffb2),
	K(KEY_KP3, 0xffb3, 0xffb3), K(KEY_KP0, 0xffb0, 0xffb0),
	K(KEY_KPDOT, 0xffae, 0xffae),
	K(KEY_F11, 0xffc8, 0xffc8), K(KEY_F12, 0xffc9, 0xffc9),
	K(KEY_KPENTER, 0xff8d, 0xff8d), K(KEY_RIGHTCTRL, 0xffe4, 0xffe4),
	K(KEY_KPSLASH, 0xffaf, 0xffaf), K(KEY_SYSRQ, 0xff61, 0xff61),
	K(KEY_RIGHTALT, 0xffea, 0xffea), K(KEY_HOME, DTW_KEY_Home, DTW_KEY_Home),
	K(KEY_UP, DTW_KEY_Up, DTW_KEY_Up), K(KEY_PAGEUP, DTW_KEY_Page_Up, DTW_KEY_Page_Up),
	K(KEY_LEFT, DTW_KEY_Left, DTW_KEY_Left), K(KEY_RIGHT, DTW_KEY_Right, DTW_KEY_Right),
	K(KEY_END, DTW_KEY_End, DTW_KEY_End), K(KEY_DOWN, DTW_KEY_Down, DTW_KEY_Down),
	K(KEY_PAGEDOWN, DTW_KEY_Page_Down, DTW_KEY_Page_Down),
	K(KEY_INSERT, DTW_KEY_Insert, DTW_KEY_Insert),
	K(KEY_DELETE, DTW_KEY_Delete, DTW_KEY_Delete),
	K(KEY_LEFTMETA, 0xffeb, 0xffeb), K(KEY_RIGHTMETA, 0xffec, 0xffec),
	K(KEY_MENU, 0xff67, 0xff67),
};

#undef K

uint32_t dtw_keycode_to_keysym(uint32_t evdev_keycode, bool shift)
{
	size_t i;

	if (evdev_keycode > UINT16_MAX)
		return 0;
	for (i = 0; i < sizeof(keymap) / sizeof(keymap[0]); i++) {
		if (keymap[i].keycode == (uint16_t)evdev_keycode)
			return shift ? keymap[i].shifted : keymap[i].normal;
	}
	return 0;
}

uint32_t dtw_keysym_to_ascii(uint32_t keysym)
{
	if (keysym >= 0x20u && keysym <= 0x7eu)
		return keysym;
	return 0;
}
