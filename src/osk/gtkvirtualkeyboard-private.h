/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* Internal action keyvals and helpers shared with DTK keyboard tests. */
#ifndef DTK_VIRTUAL_KEYBOARD_PRIVATE_H
#define DTK_VIRTUAL_KEYBOARD_PRIVATE_H

/* Private keyvals used for non-text layout keys. Applications should use
 * dtk_virtual_keyboard_set_layout()/hide() rather than sending these. */
#define DTK_VK_KEY_HIDE 0xfe01u
#define DTK_VK_KEY_LAYOUT_TEXT 0xfe02u
#define DTK_VK_KEY_LAYOUT_NUMBERS 0xfe03u
#define DTK_VK_KEY_LAYOUT_SYMBOLS 0xfe04u

#endif /* DTK_VIRTUAL_KEYBOARD_PRIVATE_H */
