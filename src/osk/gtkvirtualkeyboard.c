/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DtkVirtualKeyboard: portable on-screen keyboard widget.
 *
 * Rows of non-focusable custom key widgets are laid out proportionally to
 * their weights, scaled by the UI scale factor and themed through CSS.
 * Input routing supports GtkEditable, GtkTextView, VteTerminal (resolved
 * dynamically through vte_terminal_feed_child when loaded), a custom key
 * handler callback and key-pressed/key-released signals. Long-press
 * alternate strips are real child widgets using `.keyboard-alt-popup` and
 * `.keyboard-chip` CSS nodes; backspace repeat, long press and the
 * show/hide slide animation use frame-clock timers/timelines.
 */
#include <gtk/gtkvirtualkeyboard.h>
#include "gtkvirtualkeyboard-private.h"
#include "gtk-private.h"
#include "gtk-widgets-private.h"
#include "gtk-keyboard-private.h"
#include "dtk-animation.h"
#include "dtk-gesture-timer.h"

#include <dlfcn.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

#ifndef GDK_KEY_Shift_L
#define GDK_KEY_Shift_L 0xffe1
#endif
#ifndef GDK_KEY_Control_L
#define GDK_KEY_Control_L 0xffe3
#endif
#ifndef GDK_KEY_Alt_L
#define GDK_KEY_Alt_L 0xffe9
#endif
#ifndef GDK_KEY_ISO_Left_Tab
#define GDK_KEY_ISO_Left_Tab 0xfe20
#endif
#ifndef GDK_KEY_KP_Enter
#define GDK_KEY_KP_Enter 0xff8d
#endif
#ifndef GDK_KEY_KP_Left
#define GDK_KEY_KP_Left 0xff96
#endif
#ifndef GDK_KEY_KP_Up
#define GDK_KEY_KP_Up 0xff97
#endif
#ifndef GDK_KEY_KP_Right
#define GDK_KEY_KP_Right 0xff98
#endif
#ifndef GDK_KEY_KP_Down
#define GDK_KEY_KP_Down 0xff99
#endif
#ifndef GDK_KEY_KP_Home
#define GDK_KEY_KP_Home 0xff95
#endif
#ifndef GDK_KEY_KP_End
#define GDK_KEY_KP_End 0xff9c
#endif

/* ------------------------------------------------------------------ */
/* Key definitions                                                     */
/* ------------------------------------------------------------------ */

typedef enum {
	VK_ACTION_NONE = 0,
	VK_ACTION_SPACER,
	VK_ACTION_SHIFT,
	VK_ACTION_BACKSPACE,
	VK_ACTION_ENTER,
	VK_ACTION_HIDE,
	VK_ACTION_SET_TEXT,
	VK_ACTION_SET_NUMBERS,
	VK_ACTION_SET_SYMBOLS,
	VK_ACTION_ESCAPE,
	VK_ACTION_TAB,
	VK_ACTION_HOME,
	VK_ACTION_END,
	VK_ACTION_DELETE,
	VK_ACTION_CTRL,
	VK_ACTION_ALT,
	VK_ACTION_LEFT,
	VK_ACTION_RIGHT,
	VK_ACTION_UP,
	VK_ACTION_DOWN
} VkAction;

typedef struct {
	const char *label; /* NULL for a spacer */
	guint keyval;      /* 0 derives from action/label */
	VkAction action;
	gboolean letter;
	gboolean special;
	double weight;
	const char *const *alts; /* NULL-terminated alternate strings */
} VkKeyDef;

typedef struct {
	const VkKeyDef *keys;
	guint n_keys;
} VkRowDef;

static const char *const alts_a[] = { "à", "á", "â", "ä", "ã", "å", "æ", NULL };
static const char *const alts_e[] = { "è", "é", "ê", "ë", "ē", "ė", "ę", NULL };
static const char *const alts_i[] = { "ì", "í", "î", "ï", "ī", "į", NULL };
static const char *const alts_o[] = { "ò", "ó", "ô", "ö", "õ", "ø", "ō", NULL };
static const char *const alts_u[] = { "ù", "ú", "û", "ü", "ū", "ů", NULL };
static const char *const alts_y[] = { "ý", "ÿ", "ŷ", NULL };
static const char *const alts_c[] = { "ç", "ć", "č", NULL };
static const char *const alts_n[] = { "ñ", "ń", "ň", NULL };
static const char *const alts_s[] = { "ß", "ś", "š", "ş", NULL };
static const char *const alts_z[] = { "ž", "ź", "ż", NULL };
static const char *const alts_l[] = { "ł", "ļ", "ľ", NULL };
static const char *const alts_d[] = { "ð", "ď", "đ", NULL };
static const char *const alts_g[] = { "ğ", "ģ", NULL };
static const char *const alts_r[] = { "ř", "ŕ", NULL };
static const char *const alts_dot[] = { ",", "?", "!", ";", ":", "…", NULL };
static const char *const alts_comma[] = { ";", ":", "!", "?", "·", NULL };
static const char *const alts_qmark[] = { "!", "¿", "¡", "…", NULL };
static const char *const alts_excl[] = { "?", "¡", "¿", NULL };
static const char *const alts_apos[] = { "‘", "’", "`", "´", NULL };
static const char *const alts_quote[] = { "“", "”", "«", "»", NULL };
static const char *const alts_minus[] = { "_", "–", "—", "·", NULL };
static const char *const alts_under[] = { "-", "–", "—", NULL };
static const char *const alts_slash[] = { "\\", "|", "÷", NULL };
static const char *const alts_at[] = { "_", "#", "&", "%", NULL };
static const char *const alts_hash[] = { "$", "%", "&", "*", NULL };
static const char *const alts_dollar[] = { "€", "£", "¥", "¢", NULL };
static const char *const alts_percent[] = { "‰", "#", NULL };
static const char *const alts_colon[] = { ";", "=", "+", NULL };
static const char *const alts_semi[] = { ":", ",", "…", NULL };
static const char *const alts_lparen[] = { "[", "{", "<", "«", NULL };
static const char *const alts_rparen[] = { "]", "}", ">", NULL };
static const char *const alts_tilde[] = { "`", "^", "|", NULL };
static const char *const alts_grave[] = { "~", "'", "\"", NULL };
static const char *const alts_bar[] = { "/", "\\", "•", NULL };
static const char *const alts_bullet[] = { "·", "○", "●", NULL };
static const char *const alts_sqrt[] = { "π", "∞", NULL };
static const char *const alts_div[] = { "×", "±", NULL };
static const char *const alts_times[] = { "÷", "±", NULL };
static const char *const alts_section[] = { "¶", "©", "®", NULL };
static const char *const alts_pound[] = { "€", "¥", "$", NULL };
static const char *const alts_yen[] = { "€", "£", "$", NULL };
static const char *const alts_lbracket[] = { "{", "(", "<", NULL };
static const char *const alts_rbracket[] = { "}", ")", ">", NULL };
static const char *const alts_lbrace[] = { "[", "(", "<", NULL };
static const char *const alts_rbrace[] = { "]", ")", ">", NULL };
static const char *const alts_eq[] = { "+", "≈", "≠", NULL };
static const char *const alts_plus[] = { "−", "±", "×", NULL };
static const char *const alts_1[] = { "!", "@", "#", "$", "%", NULL };
static const char *const alts_2[] = { "@", "#", "$", "%", "&", NULL };
static const char *const alts_3[] = { "#", "$", "%", "&", "*", NULL };
static const char *const alts_4[] = { "$", "%", "&", "*", NULL };
static const char *const alts_5[] = { "%", "&", "*", NULL };
static const char *const alts_0[] = { ")", "(", "+", "-", "=", NULL };

#define CH(c) { c, 0, VK_ACTION_NONE, FALSE, FALSE, 1.0, NULL }
#define CHA(c, a) { c, 0, VK_ACTION_NONE, FALSE, FALSE, 1.0, a }
#define CHW(c, w) { c, 0, VK_ACTION_NONE, FALSE, FALSE, w, NULL }
#define LTR(c) { c, 0, VK_ACTION_NONE, TRUE, FALSE, 1.0, NULL }
#define LTRA(c, a) { c, 0, VK_ACTION_NONE, TRUE, FALSE, 1.0, a }
#define SPACER { NULL, 0, VK_ACTION_SPACER, FALSE, FALSE, 0.5, NULL }
#define ACT(lbl, act, w) { lbl, 0, act, FALSE, TRUE, w, NULL }
#define ACTA(lbl, act, w, a) { lbl, 0, act, FALSE, TRUE, w, a }

static const VkKeyDef text_row1[] = {
	LTRA("q", NULL), LTR("w"), LTRA("e", alts_e), LTRA("r", alts_r), LTR("t"),
	LTRA("y", alts_y), LTRA("u", alts_u), LTRA("i", alts_i), LTRA("o", alts_o),
	LTR("p"),
};
static const VkKeyDef text_row2[] = {
	SPACER, LTRA("a", alts_a), LTRA("s", alts_s), LTRA("d", alts_d), LTR("f"),
	LTRA("g", alts_g), LTR("h"), LTR("j"), LTR("k"), LTRA("l", alts_l), SPACER,
};
static const VkKeyDef text_row3[] = {
	ACT("Shift", VK_ACTION_SHIFT, 1.5),
	LTRA("z", alts_z), LTR("x"), LTRA("c", alts_c), LTR("v"), LTR("b"),
	LTRA("n", alts_n), LTR("m"),
	ACT("Bksp", VK_ACTION_BACKSPACE, 1.5),
};
static const VkKeyDef text_row4[] = {
	ACT("?123", VK_ACTION_SET_NUMBERS, 1.4),
	ACTA(",", VK_ACTION_NONE, 1.0, alts_comma),
	CHW(" ", 3.4),
	ACTA(".", VK_ACTION_NONE, 1.0, alts_dot),
	ACT("Hide", VK_ACTION_HIDE, 1.2),
	ACT("Enter", VK_ACTION_ENTER, 1.8),
};
static const VkRowDef text_layout_rows[] = {
	{ text_row1, G_N_ELEMENTS(text_row1) },
	{ text_row2, G_N_ELEMENTS(text_row2) },
	{ text_row3, G_N_ELEMENTS(text_row3) },
	{ text_row4, G_N_ELEMENTS(text_row4) },
};

static const VkKeyDef numbers_row1[] = {
	ACTA("1", VK_ACTION_NONE, 1.0, alts_1), ACTA("2", VK_ACTION_NONE, 1.0, alts_2),
	ACTA("3", VK_ACTION_NONE, 1.0, alts_3), ACTA("4", VK_ACTION_NONE, 1.0, alts_4),
	ACTA("5", VK_ACTION_NONE, 1.0, alts_5), CH("6"), CH("7"), CH("8"), CH("9"),
	ACTA("0", VK_ACTION_NONE, 1.0, alts_0),
};
static const VkKeyDef numbers_row2[] = {
	ACTA("-", VK_ACTION_NONE, 1.0, alts_minus), CHA("/", alts_slash),
	CHA(":", alts_colon), CHA(";", alts_semi), CHA("(", alts_lparen),
	CHA(")", alts_rparen), CHA("$", alts_dollar), CH("&"), CHA("@", alts_at),
	CHA("\"", alts_quote),
};
static const VkKeyDef numbers_row3[] = {
	ACT("#+=", VK_ACTION_SET_SYMBOLS, 1.3),
	ACTA(".", VK_ACTION_NONE, 1.0, alts_dot), ACTA(",", VK_ACTION_NONE, 1.0, alts_comma),
	ACTA("?", VK_ACTION_NONE, 1.0, alts_qmark), ACTA("!", VK_ACTION_NONE, 1.0, alts_excl),
	ACTA("'", VK_ACTION_NONE, 1.0, alts_apos), ACTA("-", VK_ACTION_NONE, 1.0, alts_minus),
	CHA("_", alts_under), ACT("Bksp", VK_ACTION_BACKSPACE, 1.5),
};
static const VkKeyDef numbers_row4[] = {
	ACT("ABC", VK_ACTION_SET_TEXT, 1.4),
	CHW(" ", 5.0),
	ACT("Hide", VK_ACTION_HIDE, 1.2),
	ACT("Enter", VK_ACTION_ENTER, 1.8),
};
static const VkRowDef numbers_layout_rows[] = {
	{ numbers_row1, G_N_ELEMENTS(numbers_row1) },
	{ numbers_row2, G_N_ELEMENTS(numbers_row2) },
	{ numbers_row3, G_N_ELEMENTS(numbers_row3) },
	{ numbers_row4, G_N_ELEMENTS(numbers_row4) },
};

static const VkKeyDef symbols_row1[] = {
	CHA("~", alts_tilde), CHA("`", alts_grave), CHA("|", alts_bar),
	CHA("•", alts_bullet), CHA("√", alts_sqrt), CHA("÷", alts_div),
	CHA("×", alts_times), CHA("§", alts_section), CHA("£", alts_pound),
	CHA("¥", alts_yen),
};
static const VkKeyDef symbols_row2[] = {
	ACTA("!", VK_ACTION_NONE, 1.0, alts_excl), CHA("@", alts_at),
	CHA("#", alts_hash), CHA("$", alts_dollar), CHA("%", alts_percent),
	CH("^"), CH("&"), CH("*"), CHA("(", alts_lparen), CHA(")", alts_rparen),
};
static const VkKeyDef symbols_row3[] = {
	ACT("123", VK_ACTION_SET_NUMBERS, 1.3), CHA("-", alts_minus),
	CHA("_", alts_under), CHA("=", alts_eq), CHA("+", alts_plus),
	CHA("[", alts_lbracket), CHA("]", alts_rbracket), CHA("{", alts_lbrace),
	CHA("}", alts_rbrace), ACT("Bksp", VK_ACTION_BACKSPACE, 1.5),
};
static const VkKeyDef symbols_row4[] = {
	ACT("ABC", VK_ACTION_SET_TEXT, 1.4),
	CHW(" ", 5.0),
	ACT("Hide", VK_ACTION_HIDE, 1.2),
	ACT("Enter", VK_ACTION_ENTER, 1.8),
};
static const VkRowDef symbols_layout_rows[] = {
	{ symbols_row1, G_N_ELEMENTS(symbols_row1) },
	{ symbols_row2, G_N_ELEMENTS(symbols_row2) },
	{ symbols_row3, G_N_ELEMENTS(symbols_row3) },
	{ symbols_row4, G_N_ELEMENTS(symbols_row4) },
};

static const VkKeyDef terminal_row1[] = {
	ACT("ABC", VK_ACTION_SET_TEXT, 1.2),
	ACT("Esc", VK_ACTION_ESCAPE, 1.1),
	ACT("Ctrl", VK_ACTION_CTRL, 1.1),
	ACT("Alt", VK_ACTION_ALT, 1.1),
	ACT("Tab", VK_ACTION_TAB, 1.1),
	ACT("Home", VK_ACTION_HOME, 1.1),
	ACT("End", VK_ACTION_END, 1.1),
	ACT("Del", VK_ACTION_DELETE, 1.1),
	ACT("Hide", VK_ACTION_HIDE, 1.1),
};
static const VkKeyDef terminal_row2[] = {
	ACTA("1", VK_ACTION_NONE, 1.0, alts_1), ACTA("2", VK_ACTION_NONE, 1.0, alts_2),
	ACTA("3", VK_ACTION_NONE, 1.0, alts_3), ACTA("4", VK_ACTION_NONE, 1.0, alts_4),
	ACTA("5", VK_ACTION_NONE, 1.0, alts_5), CH("6"), CH("7"), CH("8"), CH("9"),
	ACTA("0", VK_ACTION_NONE, 1.0, alts_0),
};
static const VkKeyDef terminal_row3[] = {
	LTRA("q", NULL), LTR("w"), LTRA("e", alts_e), LTRA("r", alts_r), LTR("t"),
	LTRA("y", alts_y), LTRA("u", alts_u), LTRA("i", alts_i), LTRA("o", alts_o),
	LTR("p"),
};
static const VkKeyDef terminal_row_home[] = {
	SPACER, LTRA("a", alts_a), LTRA("s", alts_s), LTRA("d", alts_d), LTR("f"),
	LTRA("g", alts_g), LTR("h"), LTR("j"), LTR("k"), LTRA("l", alts_l), SPACER,
};
static const VkKeyDef terminal_row4[] = {
	ACT("Shift", VK_ACTION_SHIFT, 1.5),
	LTRA("z", alts_z), LTR("x"), LTRA("c", alts_c), LTR("v"), LTR("b"),
	LTRA("n", alts_n), LTR("m"),
	ACT("Bksp", VK_ACTION_BACKSPACE, 1.5),
};
static const VkKeyDef terminal_row5[] = {
	ACT("<", VK_ACTION_LEFT, 1.1),
	ACT("v", VK_ACTION_DOWN, 1.1),
	ACT("^", VK_ACTION_UP, 1.1),
	ACT(">", VK_ACTION_RIGHT, 1.1),
	CHW(" ", 3.0),
	ACT("Enter", VK_ACTION_ENTER, 1.7),
};
static const VkRowDef terminal_layout_rows[] = {
	{ terminal_row1, G_N_ELEMENTS(terminal_row1) },
	{ terminal_row2, G_N_ELEMENTS(terminal_row2) },
	{ terminal_row3, G_N_ELEMENTS(terminal_row3) },
	{ terminal_row_home, G_N_ELEMENTS(terminal_row_home) },
	{ terminal_row4, G_N_ELEMENTS(terminal_row4) },
	{ terminal_row5, G_N_ELEMENTS(terminal_row5) },
};

static guint vk_keyval_from_codepoint(gunichar cp)
{
	if (cp >= 0x20 && cp <= 0xff)
		return (guint)cp;
	return 0x01000000u | (guint)cp;
}

static guint vk_keyval_from_utf8(const char *text)
{
	if (!text || !*text)
		return 0;
	gunichar cp = g_utf8_get_char(text);
	if (cp == 0)
		return 0;
	return vk_keyval_from_codepoint(cp);
}

static guint vk_def_resolve_keyval(const VkKeyDef *def)
{
	if (!def)
		return 0;
	if (def->keyval)
		return def->keyval;
	switch (def->action) {
	case VK_ACTION_SHIFT: return GDK_KEY_Shift_L;
	case VK_ACTION_BACKSPACE: return GDK_KEY_BackSpace;
	case VK_ACTION_ENTER: return GDK_KEY_Return;
	case VK_ACTION_HIDE: return DTK_VK_KEY_HIDE;
	case VK_ACTION_SET_TEXT: return DTK_VK_KEY_LAYOUT_TEXT;
	case VK_ACTION_SET_NUMBERS: return DTK_VK_KEY_LAYOUT_NUMBERS;
	case VK_ACTION_SET_SYMBOLS: return DTK_VK_KEY_LAYOUT_SYMBOLS;
	case VK_ACTION_ESCAPE: return GDK_KEY_Escape;
	case VK_ACTION_TAB: return GDK_KEY_Tab;
	case VK_ACTION_HOME: return GDK_KEY_Home;
	case VK_ACTION_END: return GDK_KEY_End;
	case VK_ACTION_DELETE: return GDK_KEY_Delete;
	case VK_ACTION_CTRL: return GDK_KEY_Control_L;
	case VK_ACTION_ALT: return GDK_KEY_Alt_L;
	case VK_ACTION_LEFT: return GDK_KEY_Left;
	case VK_ACTION_RIGHT: return GDK_KEY_Right;
	case VK_ACTION_UP: return GDK_KEY_Up;
	case VK_ACTION_DOWN: return GDK_KEY_Down;
	case VK_ACTION_NONE:
	case VK_ACTION_SPACER:
	default:
		return def->label ? vk_keyval_from_utf8(def->label) : 0;
	}
}

static const VkRowDef *vk_layout_rows(DtkVirtualKeyboardLayout layout, guint *n_rows)
{
	switch (layout) {
	case DTK_VIRTUAL_KEYBOARD_LAYOUT_NUMBERS:
		*n_rows = G_N_ELEMENTS(numbers_layout_rows);
		return numbers_layout_rows;
	case DTK_VIRTUAL_KEYBOARD_LAYOUT_SYMBOLS:
		*n_rows = G_N_ELEMENTS(symbols_layout_rows);
		return symbols_layout_rows;
	case DTK_VIRTUAL_KEYBOARD_LAYOUT_TERMINAL:
		*n_rows = G_N_ELEMENTS(terminal_layout_rows);
		return terminal_layout_rows;
	case DTK_VIRTUAL_KEYBOARD_LAYOUT_TEXT:
	default:
		*n_rows = G_N_ELEMENTS(text_layout_rows);
		return text_layout_rows;
	}
}

/* ------------------------------------------------------------------ */
/* Object structs and forward declarations                             */
/* ------------------------------------------------------------------ */

typedef struct _DtkVirtualKey DtkVirtualKey;
typedef struct _DtkVirtualKeyClass DtkVirtualKeyClass;
typedef struct _DtkVkRow DtkVkRow;
typedef struct _DtkVkRowClass DtkVkRowClass;
typedef struct _DtkVkAltPopup DtkVkAltPopup;
typedef struct _DtkVkAltPopupClass DtkVkAltPopupClass;

enum {
	KB_SIGNAL_KEY_PRESSED,
	KB_SIGNAL_KEY_RELEASED,
	KB_SIGNAL_LAYOUT_CHANGED,
	KB_SIGNAL_VISIBILITY_CHANGED,
	KB_SIGNAL_HIDE_REQUESTED,
	N_KB_SIGNALS
};

typedef struct {
	DtkVirtualKeyboardLayout layout;
	gboolean shift;
	gboolean caps_lock;
	gboolean ctrl;
	gboolean alt;
	double scale;
	guint repeat_delay_ms;
	guint repeat_interval_ms;
	guint long_press_delay_ms;
	gboolean animate;
	gboolean hide_with_hw;
	gboolean shown;
	double reveal_progress;
	DtkTimeline *reveal_timeline;
	GPtrArray *rows; /* borrowed DtkVkRow widgets, owned by tree */
	GtkWidget *alt_popup; /* owned by tree */
	DtkVirtualKey *pressed_key; /* weak, cleared by key dispose */
	DtkVirtualKey *repeat_key; /* weak */
	DtkVirtualKey *longpress_key; /* weak */
	DtkVirtualKey *alt_key; /* weak */
	int alt_selected;
	int alt_n;
	int alt_x, alt_y, alt_w, alt_h, alt_chip_w, alt_gap, alt_pad;
	DtkGestureTimer longpress_timer;
	DtkGestureTimer repeat_timer;
	GtkWidget *target; /* weak */
	DtkVirtualKeyboardKeyHandler key_handler;
	gpointer key_data;
	GDestroyNotify key_destroy;
	gint64 last_shift_tap_us;
	gboolean disposing;
	gboolean disposed;
} DtkVirtualKeyboardPrivate;

struct _DtkVirtualKey {
	GtkWidget parent_instance;
	DtkVirtualKeyboard *keyboard; /* borrowed, valid while parented */
	const VkKeyDef *def;
	char *label;
	gboolean pressed;
	gboolean alt_mode;
	gboolean longpress_consumed;
	double press_x;
	double press_y;
};

struct _DtkVirtualKeyClass {
	GtkWidgetClass parent_class;
};

typedef struct {
	GtkWidget *key; /* borrowed child */
	double weight;
} VkRowItem;

struct _DtkVkRow {
	GtkWidget parent_instance;
	DtkVirtualKeyboard *keyboard;
	GPtrArray *items; /* VkRowItem* */
	double total_weight;
};

struct _DtkVkRowClass {
	GtkWidgetClass parent_class;
};

struct _DtkVkAltPopup {
	GtkWidget parent_instance;
	DtkVirtualKeyboard *keyboard;
	GPtrArray *labels; /* borrowed GtkLabel children */
};

struct _DtkVkAltPopupClass {
	GtkWidgetClass parent_class;
};

static guint key_signals[N_KB_SIGNALS];

static GType vk_key_get_type(void);
static GType vk_row_get_type(void);
static GType vk_alt_popup_get_type(void);

static DtkVirtualKeyboardPrivate *kb_priv(DtkVirtualKeyboard *self)
{
	return g_type_instance_get_private((GTypeInstance *)self, DTK_TYPE_VIRTUAL_KEYBOARD);
}

static gboolean vk_is_letter_upper(DtkVirtualKeyboard *self)
{
	DtkVirtualKeyboardPrivate *priv = kb_priv(self);
	return (priv->shift != FALSE) ^ (priv->caps_lock != FALSE);
}

static gint64 vk_now_us(DtkVirtualKeyboard *self)
{
	GdkFrameClock *clock = gtk_widget_get_frame_clock(GTK_WIDGET(self));
	if (clock)
		return gdk_frame_clock_get_frame_time(clock);
	return g_get_monotonic_time();
}

static void vk_keyboard_activate_key(DtkVirtualKeyboard *self, DtkVirtualKey *key,
				     const char *alt_text);
static void vk_keyboard_key_cancel(DtkVirtualKey *key);
static void vk_keyboard_alt_close(DtkVirtualKeyboard *self);
static void vk_keyboard_alt_update_selection(DtkVirtualKeyboard *self, int kx);
static void vk_keyboard_stop_repeat(DtkVirtualKeyboard *self);
static void vk_keyboard_cancel_timers(DtkVirtualKeyboard *self);
static void vk_keyboard_alt_open(DtkVirtualKeyboard *self, DtkVirtualKey *key);
static void vk_repeat_tick(gpointer data);
static void vk_longpress_tick(gpointer data);
static void vk_refresh_keys(DtkVirtualKeyboard *self);

/* ------------------------------------------------------------------ */
/* Alternate popup widget                                              */
/* ------------------------------------------------------------------ */

static void vk_alt_popup_clear(DtkVkAltPopup *popup)
{
	if (!popup || !popup->labels)
		return;
	for (guint i = 0; i < popup->labels->len; i++) {
		GtkWidget *label = g_ptr_array_index(popup->labels, i);
		if (label && gtk_widget_get_parent(label) == GTK_WIDGET(popup))
			gtk_widget_unparent(label);
	}
	g_ptr_array_set_size(popup->labels, 0);
}

static void vk_alt_popup_measure(GtkWidget *widget, GtkOrientation orientation, int for_size,
				 int *minimum, int *natural, int *min_baseline,
				 int *nat_baseline)
{
	(void)widget;
	(void)for_size;
	(void)orientation;
	if (minimum)
		*minimum = 0;
	if (natural)
		*natural = 0;
	if (min_baseline)
		*min_baseline = -1;
	if (nat_baseline)
		*nat_baseline = -1;
}

static void vk_alt_popup_size_allocate(GtkWidget *widget, int width, int height, int baseline)
{
	(void)baseline;
	(void)width;
	DtkVkAltPopup *popup = (DtkVkAltPopup *)widget;
	DtkVirtualKeyboard *self = popup->keyboard;
	if (!self)
		return;
	DtkVirtualKeyboardPrivate *priv = kb_priv(self);
	int pad = priv->alt_pad;
	int gap = priv->alt_gap;
	int chip_w = priv->alt_chip_w;
	int n = (int)popup->labels->len;
	int inner_h = height - 2 * pad;
	if (inner_h < 1)
		inner_h = 1;
	for (int i = 0; i < n; i++) {
		GtkWidget *label = g_ptr_array_index(popup->labels, (guint)i);
		int x = pad + i * (chip_w + gap);
		GtkAllocation rect = GDK_RECTANGLE_INIT(x, pad, chip_w, inner_h);
		gtk_widget_size_allocate(label, &rect, -1);
	}
}

static void vk_alt_popup_snapshot(GtkWidget *widget, GtkSnapshot *snapshot)
{
	dtk_widget_paint_background(widget, snapshot, 10.0f);
	dtk_widget_snapshot_children(widget, snapshot);
}

static void vk_alt_popup_dispose(GObject *object);
static void vk_alt_popup_finalize(GObject *object);

static void vk_alt_popup_class_init(DtkVkAltPopupClass *klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS(klass);
	GtkWidgetClass *widget_class = GTK_WIDGET_CLASS(klass);
	object_class->dispose = vk_alt_popup_dispose;
	object_class->finalize = vk_alt_popup_finalize;
	widget_class->measure = vk_alt_popup_measure;
	widget_class->size_allocate = vk_alt_popup_size_allocate;
	widget_class->snapshot = vk_alt_popup_snapshot;
	gtk_widget_class_set_css_name(widget_class, "keyboard-alt-popup");
}

static void vk_alt_popup_init(DtkVkAltPopup *popup)
{
	popup->keyboard = NULL;
	popup->labels = g_ptr_array_new();
	gtk_widget_set_can_target(GTK_WIDGET(popup), FALSE);
	gtk_widget_set_can_focus(GTK_WIDGET(popup), FALSE);
	gtk_widget_add_css_class(GTK_WIDGET(popup), "keyboard-alt-popup");
	gtk_widget_set_visible(GTK_WIDGET(popup), FALSE);
}

G_DEFINE_TYPE(DtkVkAltPopup, vk_alt_popup, GTK_TYPE_WIDGET)

static void vk_alt_popup_dispose(GObject *object)
{
	DtkVkAltPopup *popup = (DtkVkAltPopup *)object;
	vk_alt_popup_clear(popup);
	G_OBJECT_CLASS(vk_alt_popup_parent_class)->dispose(object);
}

static void vk_alt_popup_finalize(GObject *object)
{
	DtkVkAltPopup *popup = (DtkVkAltPopup *)object;
	if (popup->labels) {
		g_ptr_array_free(popup->labels, TRUE);
		popup->labels = NULL;
	}
	G_OBJECT_CLASS(vk_alt_popup_parent_class)->finalize(object);
}

/* ------------------------------------------------------------------ */
/* Key widget                                                          */
/* ------------------------------------------------------------------ */

static guint vk_key_height(DtkVirtualKeyboard *self)
{
	double scale = kb_priv(self)->scale;
	int h = (int)lround(40.0 * scale);
	return h < 16 ? 16 : (guint)h;
}

static int vk_spacing(DtkVirtualKeyboard *self)
{
	double scale = kb_priv(self)->scale;
	int s = (int)lround(4.0 * scale);
	return s < 1 ? 1 : s;
}

static int vk_padding(DtkVirtualKeyboard *self)
{
	double scale = kb_priv(self)->scale;
	int p = (int)lround(4.0 * scale);
	return p < 0 ? 0 : p;
}

static int vk_min_key_width(DtkVirtualKeyboard *self)
{
	double scale = kb_priv(self)->scale;
	int w = (int)lround(30.0 * scale);
	return w < 12 ? 12 : w;
}

static void vk_key_update_visual(DtkVirtualKey *key);

static void vk_key_measure(GtkWidget *widget, GtkOrientation orientation, int for_size,
			   int *minimum, int *natural, int *min_baseline, int *nat_baseline)
{
	(void)for_size;
	DtkVirtualKey *key = (DtkVirtualKey *)widget;
	int w = 0, h = 0;
	if (key->label && *key->label)
		dtk_widget_measure_text(widget, key->label, &w, &h);
	const DtkCssStyle *style = dtk_widget_get_css_style(widget);
	int md;
	if (orientation == GTK_ORIENTATION_HORIZONTAL)
		md = w + style->padding_left + style->padding_right;
	else
		md = h + style->padding_top + style->padding_bottom;
	if (md < 1)
		md = 1;
	if (minimum)
		*minimum = md;
	if (natural)
		*natural = md;
	if (min_baseline)
		*min_baseline = -1;
	if (nat_baseline)
		*nat_baseline = -1;
}

static void vk_key_snapshot(GtkWidget *widget, GtkSnapshot *snapshot)
{
	DtkVirtualKey *key = (DtkVirtualKey *)widget;
	dtk_widget_paint_background(widget, snapshot, 6.0f);
	if (!key->label || !*key->label)
		return;
	int w = gtk_widget_get_width(widget);
	int h = gtk_widget_get_height(widget);
	if (w <= 0 || h <= 0)
		return;
	int tw = 0, th = 0;
	dtk_widget_measure_text(widget, key->label, &tw, &th);
	const DtkCssStyle *style = dtk_widget_get_css_style(widget);
	int cw = w - style->padding_left - style->padding_right;
	int ch = h - style->padding_top - style->padding_bottom;
	float x = (float)style->padding_left + roundf((float)(cw - tw) * 0.5f);
	float y = (float)style->padding_top + roundf((float)(ch - th) * 0.5f);
	GdkRGBA color = dtk_rgba_from_argb(style->color);
	dtk_widget_append_text(widget, snapshot, key->label, &color, x, y);
}

static gboolean vk_key_pointer_press(GtkWidget *widget, double x, double y)
{
	DtkVirtualKey *key = (DtkVirtualKey *)widget;
	if (!gtk_widget_is_sensitive(widget) || !gtk_widget_contains(widget, x, y))
		return FALSE;
	DtkVirtualKeyboard *self = key->keyboard;
	if (!self)
		return FALSE;
	DtkVirtualKeyboardPrivate *priv = kb_priv(self);
	if (priv->disposing)
		return FALSE;
	vk_keyboard_alt_close(self);
	vk_keyboard_stop_repeat(self);
	/* A new press supersedes any still-held key (lost release, multi-touch
	 * or cancellation) so no key can stay visually/logically stuck. */
	if (priv->pressed_key && priv->pressed_key != key) {
		DtkVirtualKey *prev = priv->pressed_key;
		prev->pressed = FALSE;
		prev->alt_mode = FALSE;
		prev->longpress_consumed = FALSE;
		gtk_widget_unset_state_flags(GTK_WIDGET(prev), GTK_STATE_FLAG_ACTIVE);
	}
	key->pressed = TRUE;
	key->alt_mode = FALSE;
	key->longpress_consumed = FALSE;
	key->press_x = x;
	key->press_y = y;
	priv->pressed_key = key;
	priv->longpress_key = key;
	if (key->def->action == VK_ACTION_BACKSPACE) {
		g_object_ref(self);
		vk_keyboard_activate_key(self, key, NULL);
		if (!kb_priv(self)->disposed && key->pressed && kb_priv(self)->pressed_key == key &&
		    priv->repeat_delay_ms > 0) {
			priv->repeat_key = key;
			dtk_gesture_timer_start(&priv->repeat_timer, GTK_WIDGET(self),
						priv->repeat_delay_ms, vk_repeat_tick, self);
		}
		g_object_unref(self);
	}
	if (key->def->action == VK_ACTION_SHIFT || key->def->alts) {
		guint delay = priv->long_press_delay_ms ? priv->long_press_delay_ms : 1;
		dtk_gesture_timer_start(&priv->longpress_timer, GTK_WIDGET(self), delay,
					vk_longpress_tick, self);
	}
	return TRUE;
}

static gboolean vk_key_pointer_motion(GtkWidget *widget, double x, double y)
{
	DtkVirtualKey *key = (DtkVirtualKey *)widget;
	if (key->pressed && !key->alt_mode && key->keyboard) {
		DtkVirtualKeyboardPrivate *priv = kb_priv(key->keyboard);
		double slop = 8.0 * (priv->scale > 0.0 ? priv->scale : 1.0);
		if (fabs(x - key->press_x) > slop || fabs(y - key->press_y) > slop) {
			/* Finger moved off the key before the long-press delay:
			 * never open the alternate strip mid-drag. */
			dtk_gesture_timer_stop(&priv->longpress_timer);
			priv->longpress_key = NULL;
		}
	}
	if (key->alt_mode && key->keyboard) {
		/* Motion coordinates are key-local; translate to keyboard space. */
		GtkWidget *row_widget = gtk_widget_get_parent(widget);
		if (row_widget) {
			GtkWidgetPrivate *rp = dtk_widget_get_priv(row_widget);
			GtkWidgetPrivate *kp = dtk_widget_get_priv(widget);
			int kx = rp->allocation.x + kp->allocation.x + (int)lround(x);
			vk_keyboard_alt_update_selection(key->keyboard, kx);
		}
	}
	return gtk_widget_is_sensitive(widget);
}

static gboolean vk_key_pointer_release(GtkWidget *widget, double x, double y)
{
	DtkVirtualKey *key = (DtkVirtualKey *)widget;
	if (!key->pressed)
		return FALSE;
	DtkVirtualKeyboard *self = key->keyboard;
	key->pressed = FALSE;
	if (!self)
		return FALSE;
	DtkVirtualKeyboardPrivate *priv = kb_priv(self);
	dtk_gesture_timer_stop(&priv->longpress_timer);
	dtk_gesture_timer_stop(&priv->repeat_timer);
	priv->repeat_key = NULL;
	priv->longpress_key = NULL;
	if (priv->pressed_key == key)
		priv->pressed_key = NULL;
	if (key->longpress_consumed) {
		key->longpress_consumed = FALSE;
		key->alt_mode = FALSE;
		return TRUE;
	}
	if (key->alt_mode) {
		const char *alt = NULL;
		if (key->def->alts) {
			int idx = priv->alt_selected;
			if (idx < 0)
				idx = 0;
			for (int i = 0; i <= idx && key->def->alts[i]; i++)
				alt = key->def->alts[i];
		}
		key->alt_mode = FALSE;
		vk_keyboard_alt_close(self);
		if (alt)
			vk_keyboard_activate_key(self, key, alt);
		return TRUE;
	}
	if (key->def->action == VK_ACTION_BACKSPACE)
		return TRUE;
	if (!gtk_widget_contains(widget, x, y))
		return FALSE;
	vk_keyboard_activate_key(self, key, NULL);
	return TRUE;
}

static void vk_key_pointer_cancel(GtkWidget *widget)
{
	DtkVirtualKey *key = (DtkVirtualKey *)widget;
	key->pressed = FALSE;
	key->alt_mode = FALSE;
	key->longpress_consumed = FALSE;
	vk_keyboard_key_cancel(key);
	gtk_widget_unset_state_flags(widget, GTK_STATE_FLAG_ACTIVE);
}

static void vk_key_dispose(GObject *object);
static void vk_key_finalize(GObject *object);

static void vk_key_class_init(DtkVirtualKeyClass *klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS(klass);
	GtkWidgetClass *widget_class = GTK_WIDGET_CLASS(klass);
	object_class->dispose = vk_key_dispose;
	object_class->finalize = vk_key_finalize;
	widget_class->measure = vk_key_measure;
	widget_class->snapshot = vk_key_snapshot;
	widget_class->pointer_press = vk_key_pointer_press;
	widget_class->pointer_motion = vk_key_pointer_motion;
	widget_class->pointer_release = vk_key_pointer_release;
	widget_class->pointer_cancel = vk_key_pointer_cancel;
	gtk_widget_class_set_css_name(widget_class, "keyboard-key");
}

static void vk_key_init(DtkVirtualKey *key)
{
	key->keyboard = NULL;
	key->def = NULL;
	key->label = NULL;
	key->pressed = FALSE;
	key->alt_mode = FALSE;
	key->longpress_consumed = FALSE;
	gtk_widget_set_can_focus(GTK_WIDGET(key), FALSE);
	gtk_widget_set_focusable(GTK_WIDGET(key), FALSE);
	gtk_widget_add_css_class(GTK_WIDGET(key), "keyboard-key");
}

G_DEFINE_TYPE(DtkVirtualKey, vk_key, GTK_TYPE_WIDGET)

static void vk_key_dispose(GObject *object)
{
	DtkVirtualKey *key = (DtkVirtualKey *)object;
	vk_keyboard_key_cancel(key);
	key->keyboard = NULL;
	G_OBJECT_CLASS(vk_key_parent_class)->dispose(object);
}

static void vk_key_finalize(GObject *object)
{
	DtkVirtualKey *key = (DtkVirtualKey *)object;
	g_free(key->label);
	key->label = NULL;
	G_OBJECT_CLASS(vk_key_parent_class)->finalize(object);
}

/* ------------------------------------------------------------------ */
/* Row widget                                                          */
/* ------------------------------------------------------------------ */

static void vk_row_measure(GtkWidget *widget, GtkOrientation orientation, int for_size,
			   int *minimum, int *natural, int *min_baseline, int *nat_baseline)
{
	(void)for_size;
	DtkVkRow *row = (DtkVkRow *)widget;
	DtkVirtualKeyboard *self = row->keyboard;
	if (orientation == GTK_ORIENTATION_VERTICAL) {
		int kh = self ? (int)vk_key_height(self) : 40;
		if (minimum)
			*minimum = kh;
		if (natural)
			*natural = kh;
	} else {
		int unit = self ? vk_min_key_width(self) : 30;
		int gap = self ? vk_spacing(self) : 4;
		double total_weight = row->total_weight > 0.0 ? row->total_weight : 1.0;
		int total = (int)lround(total_weight * (double)unit) +
			    (row->items->len > 0 ? (int)(row->items->len - 1) * gap : 0);
		if (minimum)
			*minimum = total;
		if (natural)
			*natural = total;
	}
	if (min_baseline)
		*min_baseline = -1;
	if (nat_baseline)
		*nat_baseline = -1;
}

static void vk_row_size_allocate(GtkWidget *widget, int width, int height, int baseline)
{
	(void)baseline;
	DtkVkRow *row = (DtkVkRow *)widget;
	DtkVirtualKeyboard *self = row->keyboard;
	int gap = self ? vk_spacing(self) : 4;
	guint n = row->items->len;
	if (n == 0 || width <= 0)
		return;
	int total_spacing = (int)(n - 1) * gap;
	int available = width - total_spacing;
	if (available < 0)
		available = 0;
	double total = row->total_weight > 0.0 ? row->total_weight : 1.0;
	double cum = 0.0;
	int cursor = 0;
	int used = 0;
	for (guint i = 0; i < n; i++) {
		VkRowItem *item = g_ptr_array_index(row->items, i);
		int x = cursor;
		cum += item->weight;
		int boundary = (i == n - 1) ? available :
					      (int)lround((double)available * cum / total);
		int w = boundary - used;
		if (w < 0)
			w = 0;
		if (item->key) {
			GtkAllocation rect = GDK_RECTANGLE_INIT(x, 0, w, height);
			gtk_widget_size_allocate(item->key, &rect, -1);
		}
		used += w;
		cursor = x + w + gap;
	}
}

static void vk_row_snapshot(GtkWidget *widget, GtkSnapshot *snapshot)
{
	dtk_widget_snapshot_children(widget, snapshot);
}

static void vk_row_finalize(GObject *object);

static void vk_row_class_init(DtkVkRowClass *klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS(klass);
	GtkWidgetClass *widget_class = GTK_WIDGET_CLASS(klass);
	object_class->finalize = vk_row_finalize;
	widget_class->measure = vk_row_measure;
	widget_class->size_allocate = vk_row_size_allocate;
	widget_class->snapshot = vk_row_snapshot;
	gtk_widget_class_set_css_name(widget_class, "keyboard-row");
}

static void vk_row_init(DtkVkRow *row)
{
	row->keyboard = NULL;
	row->items = g_ptr_array_new_with_free_func(g_free);
	row->total_weight = 0.0;
	gtk_widget_set_can_target(GTK_WIDGET(row), FALSE);
	gtk_widget_add_css_class(GTK_WIDGET(row), "keyboard-row");
}

G_DEFINE_TYPE(DtkVkRow, vk_row, GTK_TYPE_WIDGET)

static void vk_row_finalize(GObject *object)
{
	DtkVkRow *row = (DtkVkRow *)object;
	if (row->items) {
		g_ptr_array_free(row->items, TRUE);
		row->items = NULL;
	}
	G_OBJECT_CLASS(vk_row_parent_class)->finalize(object);
}

/* ------------------------------------------------------------------ */
/* Keyboard helpers                                                    */
/* ------------------------------------------------------------------ */

static void vk_key_update_visual(DtkVirtualKey *key)
{
	DtkVirtualKeyboard *self = key->keyboard;
	if (!self || !key->def)
		return;
	DtkVirtualKeyboardPrivate *priv = kb_priv(self);
	const VkKeyDef *def = key->def;
	char *new_label;
	if (def->action == VK_ACTION_SHIFT) {
		new_label = g_strdup(priv->caps_lock ? "CAPS" : "Shift");
	} else if (def->letter) {
		if (vk_is_letter_upper(self) && def->label && g_ascii_islower(def->label[0])) {
			char up[2] = { g_ascii_toupper(def->label[0]), '\0' };
			new_label = g_strdup(up);
		} else {
			new_label = g_strdup(def->label ? def->label : "");
		}
	} else {
		new_label = g_strdup(def->label ? def->label : "");
	}
	if (g_strcmp0(key->label, new_label) != 0) {
		g_free(key->label);
		key->label = new_label;
		gtk_widget_queue_resize(GTK_WIDGET(key));
	} else {
		g_free(new_label);
	}
	gboolean checked = FALSE;
	if (def->action == VK_ACTION_SHIFT)
		checked = priv->shift || priv->caps_lock;
	else if (def->action == VK_ACTION_CTRL)
		checked = priv->ctrl;
	else if (def->action == VK_ACTION_ALT)
		checked = priv->alt;
	gtk_widget_set_state_flags(GTK_WIDGET(key), GTK_STATE_FLAG_CHECKED, !checked);
	gtk_widget_queue_draw(GTK_WIDGET(key));
}

static void vk_refresh_keys(DtkVirtualKeyboard *self)
{
	DtkVirtualKeyboardPrivate *priv = kb_priv(self);
	for (guint r = 0; r < priv->rows->len; r++) {
		DtkVkRow *row = g_ptr_array_index(priv->rows, r);
		for (guint i = 0; i < row->items->len; i++) {
			VkRowItem *item = g_ptr_array_index(row->items, i);
			if (item->key)
				vk_key_update_visual((DtkVirtualKey *)item->key);
		}
	}
}

static void vk_keyboard_full_metrics(DtkVirtualKeyboard *self, int *rows_h, int *key_h, int *gap,
				     int *pad)
{
	DtkVirtualKeyboardPrivate *priv = kb_priv(self);
	int n = priv->rows ? (int)priv->rows->len : 0;
	int kh = (int)vk_key_height(self);
	int g = vk_spacing(self);
	int p = vk_padding(self);
	int h = n * kh + (n > 0 ? (n - 1) * g : 0) + 2 * p;
	if (rows_h)
		*rows_h = h;
	if (key_h)
		*key_h = kh;
	if (gap)
		*gap = g;
	if (pad)
		*pad = p;
}

static void vk_keyboard_stop_repeat(DtkVirtualKeyboard *self)
{
	DtkVirtualKeyboardPrivate *priv = kb_priv(self);
	dtk_gesture_timer_stop(&priv->repeat_timer);
	priv->repeat_key = NULL;
}

static void vk_keyboard_cancel_timers(DtkVirtualKeyboard *self)
{
	DtkVirtualKeyboardPrivate *priv = kb_priv(self);
	dtk_gesture_timer_stop(&priv->longpress_timer);
	dtk_gesture_timer_stop(&priv->repeat_timer);
	priv->repeat_key = NULL;
	priv->longpress_key = NULL;
	priv->pressed_key = NULL;
}

static void vk_keyboard_alt_close(DtkVirtualKeyboard *self)
{
	DtkVirtualKeyboardPrivate *priv = kb_priv(self);
	if (priv->alt_key)
		priv->alt_key->alt_mode = FALSE;
	priv->alt_key = NULL;
	priv->alt_selected = 0;
	priv->alt_n = 0;
	if (priv->alt_popup) {
		DtkVkAltPopup *popup = (DtkVkAltPopup *)priv->alt_popup;
		vk_alt_popup_clear(popup);
		gtk_widget_set_visible(priv->alt_popup, FALSE);
	}
}

static void vk_keyboard_key_cancel(DtkVirtualKey *key)
{
	DtkVirtualKeyboard *self = key->keyboard;
	if (!self)
		return;
	DtkVirtualKeyboardPrivate *priv = kb_priv(self);
	if (priv->disposed) {
		key->keyboard = NULL;
		return;
	}
	if (priv->pressed_key == key) {
		dtk_gesture_timer_stop(&priv->longpress_timer);
		dtk_gesture_timer_stop(&priv->repeat_timer);
		priv->pressed_key = NULL;
		priv->repeat_key = NULL;
		priv->longpress_key = NULL;
	}
	if (priv->longpress_key == key)
		priv->longpress_key = NULL;
	if (priv->repeat_key == key)
		priv->repeat_key = NULL;
	if (priv->alt_key == key)
		vk_keyboard_alt_close(self);
	/* Keep ownership of the keyboard pointer: a cancelled press must not
	 * permanently disable the key; dispose clears it explicitly. */
}

/* ------------------------------------------------------------------ */
/* Alternate popup geometry                                            */
/* ------------------------------------------------------------------ */

static void vk_alt_compute_layout(DtkVirtualKeyboard *self)
{
	DtkVirtualKeyboardPrivate *priv = kb_priv(self);
	if (!priv->alt_key || !priv->alt_popup)
		return;
	GtkWidget *key_widget = GTK_WIDGET(priv->alt_key);
	GtkWidget *row_widget = gtk_widget_get_parent(key_widget);
	if (!row_widget) {
		priv->alt_n = 0;
		return;
	}
	GtkWidgetPrivate *rp = dtk_widget_get_priv(row_widget);
	GtkWidgetPrivate *kp = dtk_widget_get_priv(key_widget);
	int kx = rp->allocation.x + kp->allocation.x;
	int ky = rp->allocation.y + kp->allocation.y;
	int kw = kp->allocation.width;
	int kb_width = gtk_widget_get_width(GTK_WIDGET(self));
	double scale = priv->scale;
	int chip_h = (int)lround(34.0 * scale);
	if (chip_h < 18)
		chip_h = 18;
	int pad = (int)lround(4.0 * scale);
	if (pad < 1)
		pad = 1;
	int gap = (int)lround(2.0 * scale);
	if (gap < 0)
		gap = 0;
	int n = priv->alt_n;
	if (n <= 0 || kb_width <= 0)
		return;
	int max_tw = 0;
	for (int i = 0; i < n; i++) {
		const char *s = priv->alt_key->def->alts[i];
		int tw = 0, th = 0;
		if (s && *s)
			dtk_widget_measure_text(GTK_WIDGET(self), s, &tw, &th);
		if (tw > max_tw)
			max_tw = tw;
	}
	int chip_w = max_tw + (int)lround(14.0 * scale);
	int min_chip = (int)lround(30.0 * scale);
	if (chip_w < min_chip)
		chip_w = min_chip;
	int popup_w = n * chip_w + (n - 1) * gap + 2 * pad;
	int max_w = kb_width - 2 * pad;
	if (max_w < 16)
		max_w = 16;
	if (popup_w > max_w) {
		chip_w = (max_w - 2 * pad - (n - 1) * gap) / n;
		if (chip_w < 12)
			chip_w = 12;
		popup_w = n * chip_w + (n - 1) * gap + 2 * pad;
	}
	int popup_h = chip_h + 2 * pad;
	int x = kx + (kw - popup_w) / 2;
	if (x < 1)
		x = 1;
	if (x + popup_w > kb_width - 1)
		x = kb_width - 1 - popup_w;
	if (x < 0)
		x = 0;
	int y = ky - popup_h - (int)lround(3.0 * scale);
	if (y < 1)
		y = 1;
	priv->alt_x = x;
	priv->alt_y = y;
	priv->alt_w = popup_w;
	priv->alt_h = popup_h;
	priv->alt_chip_w = chip_w;
	priv->alt_gap = gap;
	priv->alt_pad = pad;
}

static void vk_alt_set_selected(DtkVirtualKeyboard *self, int index)
{
	DtkVirtualKeyboardPrivate *priv = kb_priv(self);
	if (!priv->alt_popup)
		return;
	DtkVkAltPopup *popup = (DtkVkAltPopup *)priv->alt_popup;
	if (popup->labels->len == 0)
		return;
	if (index < 0)
		index = 0;
	if (index >= (int)popup->labels->len)
		index = (int)popup->labels->len - 1;
	priv->alt_selected = index;
	for (guint i = 0; i < popup->labels->len; i++) {
		GtkWidget *label = g_ptr_array_index(popup->labels, i);
		gtk_widget_set_state_flags(label, GTK_STATE_FLAG_CHECKED,
					   i != (guint)index);
	}
	gtk_widget_queue_draw(priv->alt_popup);
	gtk_widget_queue_draw(GTK_WIDGET(self));
}

static void vk_keyboard_alt_open(DtkVirtualKeyboard *self, DtkVirtualKey *key)
{
	DtkVirtualKeyboardPrivate *priv = kb_priv(self);
	if (!key || !key->def || !key->def->alts || !priv->alt_popup)
		return;
	vk_keyboard_alt_close(self);
	DtkVkAltPopup *popup = (DtkVkAltPopup *)priv->alt_popup;
	int n = 0;
	for (const char *const *p = key->def->alts; *p; p++) {
		GtkWidget *label = gtk_label_new(*p);
		gtk_widget_add_css_class(label, "keyboard-chip");
		gtk_widget_set_can_target(label, FALSE);
		gtk_widget_set_can_focus(label, FALSE);
		gtk_widget_set_parent(label, priv->alt_popup);
		g_ptr_array_add(popup->labels, label);
		n++;
	}
	if (n == 0)
		return;
	priv->alt_key = key;
	key->alt_mode = TRUE;
	priv->alt_n = n;
	priv->alt_selected = 0;
	vk_alt_set_selected(self, 0);
	gtk_widget_set_visible(priv->alt_popup, TRUE);
	vk_alt_compute_layout(self);
	gtk_widget_queue_resize(GTK_WIDGET(self));
	gtk_widget_queue_draw(GTK_WIDGET(self));
}

static void vk_keyboard_alt_update_selection(DtkVirtualKeyboard *self, int kx)
{
	DtkVirtualKeyboardPrivate *priv = kb_priv(self);
	if (!priv->alt_key || priv->alt_n <= 0)
		return;
	int step = priv->alt_chip_w + priv->alt_gap;
	if (step <= 0)
		return;
	int rel = kx - (priv->alt_x + priv->alt_pad);
	int index = rel / step;
	if (rel < 0)
		index = 0;
	if (index < 0)
		index = 0;
	if (index >= priv->alt_n)
		index = priv->alt_n - 1;
	if (index != priv->alt_selected)
		vk_alt_set_selected(self, index);
}

/* ------------------------------------------------------------------ */
/* Keyboard layout and metrics                                         */
/* ------------------------------------------------------------------ */

static void vk_keyboard_rebuild_rows(DtkVirtualKeyboard *self)
{
	DtkVirtualKeyboardPrivate *priv = kb_priv(self);
	vk_keyboard_cancel_timers(self);
	vk_keyboard_alt_close(self);
	for (guint i = 0; i < priv->rows->len; i++) {
		GtkWidget *row = g_ptr_array_index(priv->rows, i);
		if (row && gtk_widget_get_parent(row) == GTK_WIDGET(self))
			gtk_widget_unparent(row);
	}
	g_ptr_array_set_size(priv->rows, 0);
	guint n_rows = 0;
	const VkRowDef *row_defs = vk_layout_rows(priv->layout, &n_rows);
	for (guint r = 0; r < n_rows; r++) {
		DtkVkRow *row = g_object_new(vk_row_get_type(), NULL);
		row->keyboard = self;
		for (guint k = 0; k < row_defs[r].n_keys; k++) {
			const VkKeyDef *def = &row_defs[r].keys[k];
			VkRowItem *item = g_new0(VkRowItem, 1);
			item->weight = def->weight > 0.0 ? def->weight : 1.0;
			if (def->action != VK_ACTION_SPACER) {
				DtkVirtualKey *key = g_object_new(vk_key_get_type(), NULL);
				key->keyboard = self;
				key->def = def;
				if (def->special)
					gtk_widget_add_css_class(GTK_WIDGET(key),
								 "keyboard-key-special");
				if (def->action != VK_ACTION_NONE)
					gtk_widget_add_css_class(GTK_WIDGET(key),
								 "keyboard-key-action");
				item->key = GTK_WIDGET(key);
				gtk_widget_set_parent(GTK_WIDGET(key), GTK_WIDGET(row));
			}
			row->total_weight += item->weight;
			g_ptr_array_add(row->items, item);
		}
		if (priv->alt_popup)
			gtk_widget_insert_before(GTK_WIDGET(row), GTK_WIDGET(self),
						 priv->alt_popup);
		else
			gtk_widget_set_parent(GTK_WIDGET(row), GTK_WIDGET(self));
		g_ptr_array_add(priv->rows, row);
	}
	vk_refresh_keys(self);
}

static void vk_keyboard_layout_apply(DtkVirtualKeyboard *self, DtkVirtualKeyboardLayout layout)
{
	DtkVirtualKeyboardPrivate *priv = kb_priv(self);
	if (layout < DTK_VIRTUAL_KEYBOARD_LAYOUT_TEXT ||
	    layout > DTK_VIRTUAL_KEYBOARD_LAYOUT_TERMINAL)
		return;
	if (priv->layout == layout && priv->rows->len > 0)
		return;
	priv->layout = layout;
	priv->shift = FALSE;
	priv->ctrl = FALSE;
	priv->alt = FALSE;
	vk_keyboard_rebuild_rows(self);
	gtk_widget_queue_resize(GTK_WIDGET(self));
	gtk_widget_queue_draw(GTK_WIDGET(self));
	g_signal_emit(self, key_signals[KB_SIGNAL_LAYOUT_CHANGED], 0, (int)layout);
}

/* ------------------------------------------------------------------ */
/* Input routing                                                       */
/* ------------------------------------------------------------------ */

typedef void (*VteFeedChildFunc)(GtkWidget *terminal, const char *text, gssize length);

#if defined(__GNUC__)
/* Direct weak reference works in static executables where dlsym(RTLD_DEFAULT)
 * does not search local symbols.  Shared libgtk without VTE leaves it NULL. */
extern void vte_terminal_feed_child(void *terminal, const char *data, gssize length)
	__attribute__((weak));
#endif

static VteFeedChildFunc vk_lookup_vte_feed(void)
{
	static gboolean tried = FALSE;
	static VteFeedChildFunc func = NULL;
	if (!tried) {
		tried = TRUE;
#if defined(__GNUC__)
		if (vte_terminal_feed_child) {
			func = (VteFeedChildFunc)(void (*)(void))vte_terminal_feed_child;
			return func;
		}
#endif
		union {
			void *ptr;
			VteFeedChildFunc fn;
		} u;
		u.ptr = dlsym(RTLD_DEFAULT, "vte_terminal_feed_child");
		func = u.fn;
	}
	return func;
}

static gboolean vk_widget_is_terminal(GtkWidget *widget)
{
	GType vte_type = g_type_from_name("VteTerminal");
	if (!vte_type || !widget)
		return FALSE;
	return g_type_is_a(G_OBJECT_TYPE(widget), vte_type);
}

static void vk_editable_delete_backward(GtkEditable *editable)
{
	if (!gtk_editable_get_editable(editable))
		return;
	if (gtk_editable_get_selection_bounds(editable, NULL, NULL)) {
		gtk_editable_delete_selection(editable);
		return;
	}
	const char *text = gtk_editable_get_text(editable);
	if (!text)
		return;
	int pos = gtk_editable_get_position(editable);
	int len = (int)strlen(text);
	if (pos > len)
		pos = len;
	if (pos <= 0)
		return;
	int start = (int)(g_utf8_prev_char((gchar *)text + pos) - text);
	gtk_editable_delete_text(editable, start, pos);
	gtk_editable_set_position(editable, start);
}

static void vk_editable_delete_forward(GtkEditable *editable)
{
	if (!gtk_editable_get_editable(editable))
		return;
	if (gtk_editable_get_selection_bounds(editable, NULL, NULL)) {
		gtk_editable_delete_selection(editable);
		return;
	}
	const char *text = gtk_editable_get_text(editable);
	if (!text)
		return;
	int pos = gtk_editable_get_position(editable);
	int len = (int)strlen(text);
	if (pos < 0)
		pos = 0;
	if (pos >= len)
		return;
	int end = (int)(g_utf8_next_char(text + pos) - text);
	gtk_editable_delete_text(editable, pos, end);
	gtk_editable_set_position(editable, pos);
}

static gboolean vk_route_editable(GtkWidget *target, guint keyval, GdkModifierType state,
				  const char *text)
{
	GtkEditable *editable = GTK_EDITABLE(target);
	gboolean ctrl = (state & GDK_CONTROL_MASK) != 0;
	if (keyval == GDK_KEY_BackSpace) {
		vk_editable_delete_backward(editable);
		return TRUE;
	}
	if (keyval == GDK_KEY_Delete) {
		vk_editable_delete_forward(editable);
		return TRUE;
	}
	if (keyval == GDK_KEY_Left || keyval == GDK_KEY_KP_Left) {
		const char *t = gtk_editable_get_text(editable);
		int pos = gtk_editable_get_position(editable);
		if (t && pos > 0)
			pos = (int)(g_utf8_prev_char((gchar *)t + pos) - t);
		gtk_editable_set_position(editable, pos < 0 ? 0 : pos);
		return TRUE;
	}
	if (keyval == GDK_KEY_Right || keyval == GDK_KEY_KP_Right) {
		const char *t = gtk_editable_get_text(editable);
		int pos = gtk_editable_get_position(editable);
		int len = t ? (int)strlen(t) : 0;
		if (t && pos < len)
			pos = (int)(g_utf8_next_char(t + pos) - t);
		gtk_editable_set_position(editable, pos > len ? len : pos);
		return TRUE;
	}
	if (keyval == GDK_KEY_Home || keyval == GDK_KEY_KP_Home) {
		gtk_editable_set_position(editable, 0);
		return TRUE;
	}
	if (keyval == GDK_KEY_End || keyval == GDK_KEY_KP_End) {
		const char *t = gtk_editable_get_text(editable);
		gtk_editable_set_position(editable, t ? (int)strlen(t) : 0);
		return TRUE;
	}
	if (keyval == GDK_KEY_Return || keyval == GDK_KEY_KP_Enter) {
		if (g_signal_lookup("activate", G_OBJECT_TYPE(target)) != 0)
			g_signal_emit_by_name(target, "activate");
		return TRUE;
	}
	if (keyval == GDK_KEY_Escape || keyval == GDK_KEY_Tab || keyval == GDK_KEY_ISO_Left_Tab)
		return TRUE;
	if (ctrl) {
		if (keyval == 'a' || keyval == 'A') {
			const char *t = gtk_editable_get_text(editable);
			int len = t ? (int)strlen(t) : 0;
			gtk_editable_select_region(editable, 0, len);
		}
		return TRUE;
	}
	if (!text || !*text)
		return TRUE;
	if (!gtk_editable_get_editable(editable))
		return TRUE;
	unsigned char c0 = (unsigned char)text[0];
	if (c0 < 0x20 || c0 == 0x7f)
		return TRUE;
	if (gtk_editable_get_selection_bounds(editable, NULL, NULL))
		gtk_editable_delete_selection(editable);
	int pos = gtk_editable_get_position(editable);
	gtk_editable_insert_text(editable, text, -1, &pos);
	gtk_editable_set_position(editable, pos);
	return TRUE;
}

static void vk_textview_move(GtkTextBuffer *buffer, guint keyval)
{
	GtkTextIter iter;
	gtk_text_buffer_get_iter_at_mark(buffer, &iter, gtk_text_buffer_get_insert(buffer));
	switch (keyval) {
	case GDK_KEY_Left:
	case GDK_KEY_KP_Left:
		gtk_text_iter_backward_char(&iter);
		break;
	case GDK_KEY_Right:
	case GDK_KEY_KP_Right:
		gtk_text_iter_forward_char(&iter);
		break;
	case GDK_KEY_Up:
	case GDK_KEY_KP_Up:
		gtk_text_iter_backward_line(&iter);
		break;
	case GDK_KEY_Down:
	case GDK_KEY_KP_Down:
		gtk_text_iter_forward_line(&iter);
		break;
	case GDK_KEY_Home:
	case GDK_KEY_KP_Home:
		gtk_text_iter_set_line_offset(&iter, 0);
		break;
	case GDK_KEY_End:
	case GDK_KEY_KP_End:
		gtk_text_iter_forward_to_line_end(&iter);
		break;
	default:
		break;
	}
	gtk_text_buffer_place_cursor(buffer, &iter);
}

static gboolean vk_route_textview(GtkWidget *target, guint keyval, GdkModifierType state,
				  const char *text)
{
	GtkTextView *view = GTK_TEXT_VIEW(target);
	GtkTextBuffer *buffer = gtk_text_view_get_buffer(view);
	if (!buffer)
		return TRUE;
	gboolean editable = gtk_text_view_get_editable(view);
	gboolean ctrl = (state & GDK_CONTROL_MASK) != 0;
	if (keyval == GDK_KEY_BackSpace) {
		if (!editable)
			return TRUE;
		if (gtk_text_buffer_get_has_selection(buffer)) {
			gtk_text_buffer_delete_selection(buffer, TRUE, TRUE);
		} else {
			GtkTextIter iter;
			gtk_text_buffer_get_iter_at_mark(buffer, &iter,
							 gtk_text_buffer_get_insert(buffer));
			gtk_text_buffer_backspace(buffer, &iter, TRUE, TRUE);
		}
		return TRUE;
	}
	if (keyval == GDK_KEY_Delete) {
		if (!editable)
			return TRUE;
		if (gtk_text_buffer_get_has_selection(buffer)) {
			gtk_text_buffer_delete_selection(buffer, TRUE, TRUE);
		} else {
			GtkTextIter start, end;
			gtk_text_buffer_get_iter_at_mark(buffer, &start,
							 gtk_text_buffer_get_insert(buffer));
			gtk_text_iter_assign(&end, &start);
			if (gtk_text_iter_forward_char(&end))
				gtk_text_buffer_delete_interactive(buffer, &start, &end, TRUE);
		}
		return TRUE;
	}
	if (ctrl && (keyval == GDK_KEY_Home || keyval == GDK_KEY_KP_Home ||
		     keyval == GDK_KEY_End || keyval == GDK_KEY_KP_End)) {
		GtkTextIter start, end;
		gtk_text_buffer_get_bounds(buffer, &start, &end);
		gtk_text_buffer_place_cursor(buffer,
					     (keyval == GDK_KEY_Home || keyval == GDK_KEY_KP_Home) ?
						     &start :
						     &end);
		return TRUE;
	}
	if (keyval == GDK_KEY_Left || keyval == GDK_KEY_Right || keyval == GDK_KEY_Up ||
	    keyval == GDK_KEY_Down || keyval == GDK_KEY_Home || keyval == GDK_KEY_End ||
	    keyval == GDK_KEY_KP_Left || keyval == GDK_KEY_KP_Right ||
	    keyval == GDK_KEY_KP_Up || keyval == GDK_KEY_KP_Down ||
	    keyval == GDK_KEY_KP_Home || keyval == GDK_KEY_KP_End) {
		vk_textview_move(buffer, keyval);
		return TRUE;
	}
	if (keyval == GDK_KEY_Return || keyval == GDK_KEY_KP_Enter) {
		if (editable)
			gtk_text_buffer_insert_interactive_at_cursor(buffer, "\n", 1, TRUE);
		return TRUE;
	}
	if (keyval == GDK_KEY_Tab) {
		if (editable)
			gtk_text_buffer_insert_interactive_at_cursor(buffer, "\t", 1, TRUE);
		return TRUE;
	}
	if (keyval == GDK_KEY_Escape)
		return TRUE;
	if (ctrl) {
		if (keyval == 'a' || keyval == 'A') {
			GtkTextIter start, end;
			gtk_text_buffer_get_bounds(buffer, &start, &end);
			gtk_text_buffer_select_range(buffer, &start, &end);
		}
		return TRUE;
	}
	if (!text || !*text || !editable)
		return TRUE;
	unsigned char c0 = (unsigned char)text[0];
	if (c0 < 0x20 || c0 == 0x7f)
		return TRUE;
	gtk_text_buffer_insert_interactive_at_cursor(buffer, text, -1, TRUE);
	return TRUE;
}

static char vk_ctrl_char_from_text(const char *text)
{
	if (!text || !*text)
		return 0;
	unsigned char c = (unsigned char)text[0];
	if (c >= 'a' && c <= 'z')
		return (char)(c - 'a' + 1);
	if (c >= 'A' && c <= 'Z')
		return (char)(c - 'A' + 1);
	if (c == ' ')
		return 0;
	if (c == '?')
		return 0x7f;
	if (c >= '@' && c <= '_')
		return (char)(c - '@');
	return 0;
}

static char *vk_terminal_sequence(guint keyval, GdkModifierType state, const char *text)
{
	GString *s = g_string_new(NULL);
	gboolean ctrl = (state & GDK_CONTROL_MASK) != 0;
	gboolean alt = (state & GDK_ALT_MASK) != 0;
	gboolean shift = (state & GDK_SHIFT_MASK) != 0;
	if (alt)
		g_string_append_c(s, '\x1b');
	switch (keyval) {
	case GDK_KEY_Return:
	case GDK_KEY_KP_Enter:
		g_string_append_c(s, '\r');
		break;
	case GDK_KEY_BackSpace:
		g_string_append_c(s, ctrl ? '\x08' : '\x7f');
		break;
	case GDK_KEY_Tab:
		if (shift)
			g_string_append(s, "\x1b[Z");
		else
			g_string_append_c(s, '\t');
		break;
	case GDK_KEY_ISO_Left_Tab:
		g_string_append(s, "\x1b[Z");
		break;
	case GDK_KEY_Escape:
		g_string_append_c(s, '\x1b');
		break;
	case GDK_KEY_Delete:
		g_string_append(s, "\x1b[3~");
		break;
	case GDK_KEY_Home:
	case GDK_KEY_KP_Home:
		g_string_append(s, "\x1b[H");
		break;
	case GDK_KEY_End:
	case GDK_KEY_KP_End:
		g_string_append(s, "\x1b[F");
		break;
	case GDK_KEY_Left:
	case GDK_KEY_KP_Left:
		g_string_append(s, "\x1b[D");
		break;
	case GDK_KEY_Right:
	case GDK_KEY_KP_Right:
		g_string_append(s, "\x1b[C");
		break;
	case GDK_KEY_Up:
	case GDK_KEY_KP_Up:
		g_string_append(s, "\x1b[A");
		break;
	case GDK_KEY_Down:
	case GDK_KEY_KP_Down:
		g_string_append(s, "\x1b[B");
		break;
	default:
		if (text && *text) {
			if (ctrl) {
				char c = vk_ctrl_char_from_text(text);
				if (c)
					g_string_append_c(s, c);
			} else {
				g_string_append(s, text);
			}
		} else if (keyval > 0 && keyval < 0x80) {
			char c = (char)keyval;
			if (ctrl)
				c = vk_ctrl_char_from_text(&c);
			if (c)
				g_string_append_c(s, c);
		}
		break;
	}
	return g_string_free(s, FALSE);
}

static gboolean vk_route_terminal(GtkWidget *target, guint keyval, GdkModifierType state,
				  const char *text)
{
	VteFeedChildFunc feed = vk_lookup_vte_feed();
	if (!feed)
		return FALSE;
	char *seq = vk_terminal_sequence(keyval, state, text);
	gboolean handled = FALSE;
	if (seq && *seq) {
		feed(target, seq, (gssize)strlen(seq));
		handled = TRUE;
	}
	g_free(seq);
	return handled;
}

static gboolean vk_route_target(DtkVirtualKeyboard *self, guint keyval, GdkModifierType state,
				const char *text)
{
	DtkVirtualKeyboardPrivate *priv = kb_priv(self);
	GtkWidget *target = priv->target;
	if (!target) {
		GtkRoot *root = gtk_widget_get_root(GTK_WIDGET(self));
		if (root && GTK_IS_ROOT(root))
			target = gtk_root_get_focus(root);
	}
	if (!target)
		return FALSE;
	if (vk_widget_is_terminal(target))
		return vk_route_terminal(target, keyval, state, text);
	if (GTK_IS_EDITABLE(target))
		return vk_route_editable(target, keyval, state, text);
	if (GTK_IS_TEXT_VIEW(target))
		return vk_route_textview(target, keyval, state, text);
	return FALSE;
}

static gboolean vk_dispatch(DtkVirtualKeyboard *self, guint keyval, GdkModifierType state,
			    const char *text, gboolean route)
{
	DtkVirtualKeyboardPrivate *priv = kb_priv(self);
	gboolean consumed = FALSE;
	g_object_ref(self);
	const char *safe_text = text ? text : "";
	if (route && priv->key_handler) {
		DtkVirtualKeyboardKeyHandler handler = priv->key_handler;
		consumed = handler(self, keyval, state, safe_text, priv->key_data) != FALSE;
	}
	if (route && !consumed)
		consumed = vk_route_target(self, keyval, state, safe_text);
	g_signal_emit(self, key_signals[KB_SIGNAL_KEY_PRESSED], 0, keyval, (guint)state,
		      safe_text);
	g_signal_emit(self, key_signals[KB_SIGNAL_KEY_RELEASED], 0, keyval, (guint)state,
		      safe_text);
	g_object_unref(self);
	return consumed || route;
}

static void vk_keyboard_handle_shift_release(DtkVirtualKeyboard *self)
{
	DtkVirtualKeyboardPrivate *priv = kb_priv(self);
	gint64 now = vk_now_us(self);
	if (priv->caps_lock) {
		priv->caps_lock = FALSE;
		priv->shift = FALSE;
		priv->last_shift_tap_us = 0;
	} else if (priv->last_shift_tap_us > 0 &&
		   now - priv->last_shift_tap_us <= 350000LL) {
		priv->caps_lock = TRUE;
		priv->shift = FALSE;
		priv->last_shift_tap_us = 0;
	} else {
		priv->shift = !priv->shift;
		priv->last_shift_tap_us = priv->shift ? now : 0;
	}
	vk_refresh_keys(self);
}

static void vk_keyboard_activate_key(DtkVirtualKeyboard *self, DtkVirtualKey *key,
				     const char *alt_text)
{
	if (!self || !key || !key->def)
		return;
	DtkVirtualKeyboardPrivate *priv = kb_priv(self);
	const VkKeyDef *def = key->def;
	VkAction action = def->action;
	g_object_ref(self);
	gboolean route = TRUE;
	guint keyval = 0;
	GdkModifierType state = 0;
	char text_buf[8] = { 0 };
	const char *text = "";
	if (priv->shift)
		state |= GDK_SHIFT_MASK;
	if (priv->caps_lock)
		state |= GDK_LOCK_MASK;
	if (priv->ctrl)
		state |= GDK_CONTROL_MASK;
	if (priv->alt)
		state |= GDK_ALT_MASK;
	if (action == VK_ACTION_SHIFT) {
		route = FALSE;
		keyval = GDK_KEY_Shift_L;
		text = "";
		vk_keyboard_handle_shift_release(self);
	} else if (action == VK_ACTION_CTRL) {
		priv->ctrl = !priv->ctrl;
		route = FALSE;
		keyval = GDK_KEY_Control_L;
		text = "";
		vk_refresh_keys(self);
	} else if (action == VK_ACTION_ALT) {
		priv->alt = !priv->alt;
		route = FALSE;
		keyval = GDK_KEY_Alt_L;
		text = "";
		vk_refresh_keys(self);
	} else if (action == VK_ACTION_SET_TEXT || action == VK_ACTION_SET_NUMBERS ||
		   action == VK_ACTION_SET_SYMBOLS) {
		DtkVirtualKeyboardLayout target_layout = priv->layout;
		if (action == VK_ACTION_SET_TEXT)
			target_layout = DTK_VIRTUAL_KEYBOARD_LAYOUT_TEXT;
		else if (action == VK_ACTION_SET_NUMBERS)
			target_layout = DTK_VIRTUAL_KEYBOARD_LAYOUT_NUMBERS;
		else
			target_layout = DTK_VIRTUAL_KEYBOARD_LAYOUT_SYMBOLS;
		route = FALSE;
		keyval = vk_def_resolve_keyval(def);
		text = "";
		vk_keyboard_layout_apply(self, target_layout);
	} else if (action == VK_ACTION_HIDE) {
		keyval = vk_def_resolve_keyval(def);
		text = "";
		vk_dispatch(self, keyval, state, text, FALSE);
		g_signal_emit(self, key_signals[KB_SIGNAL_HIDE_REQUESTED], 0);
		dtk_virtual_keyboard_hide(self);
		g_object_unref(self);
		return;
	} else if (action == VK_ACTION_NONE && alt_text) {
		keyval = vk_keyval_from_utf8(alt_text);
		text = alt_text;
	} else if (action == VK_ACTION_NONE) {
		if (def->letter && vk_is_letter_upper(self) && def->label &&
		    g_ascii_islower(def->label[0])) {
			text_buf[0] = g_ascii_toupper(def->label[0]);
			keyval = (guint)(unsigned char)text_buf[0];
		} else {
			const char *lbl = def->label ? def->label : "";
			keyval = vk_def_resolve_keyval(def);
			if (lbl[0] && !lbl[1])
				text_buf[0] = lbl[0];
			else
				snprintf(text_buf, sizeof(text_buf), "%s", lbl);
		}
		text = text_buf;
	} else {
		keyval = vk_def_resolve_keyval(def);
		switch (action) {
		case VK_ACTION_BACKSPACE: text = "\b"; break;
		case VK_ACTION_ENTER:
			text = priv->layout == DTK_VIRTUAL_KEYBOARD_LAYOUT_TERMINAL ? "\r" : "\n";
			break;
		case VK_ACTION_TAB: text = "\t"; break;
		case VK_ACTION_ESCAPE: text = "\x1b"; break;
		default: text = ""; break;
		}
	}
	char *safe_text = g_strdup(text ? text : "");
	vk_dispatch(self, keyval, state, safe_text, route);
	g_free(safe_text);
	if (!priv->disposed && route && action != VK_ACTION_CTRL && action != VK_ACTION_ALT) {
		gboolean changed = FALSE;
		if (priv->shift) {
			priv->shift = FALSE;
			changed = TRUE;
		}
		if (priv->ctrl) {
			priv->ctrl = FALSE;
			changed = TRUE;
		}
		if (priv->alt) {
			priv->alt = FALSE;
			changed = TRUE;
		}
		if (changed)
			vk_refresh_keys(self);
	}
	g_object_unref(self);
}

/* ------------------------------------------------------------------ */
/* Keyboard widget vfuncs                                              */
/* ------------------------------------------------------------------ */

static gboolean vk_keyboard_contains(GtkWidget *widget, double x, double y)
{
	(void)widget;
	(void)x;
	(void)y;
	return TRUE;
}

static void vk_keyboard_measure(GtkWidget *widget, GtkOrientation orientation, int for_size,
				int *minimum, int *natural, int *min_baseline,
				int *nat_baseline)
{
	(void)for_size;
	DtkVirtualKeyboard *self = DTK_VIRTUAL_KEYBOARD(widget);
	DtkVirtualKeyboardPrivate *priv = kb_priv(self);
	int full_h = 0;
	vk_keyboard_full_metrics(self, &full_h, NULL, NULL, NULL);
	if (orientation == GTK_ORIENTATION_VERTICAL) {
		if (minimum)
			*minimum = full_h;
		if (natural)
			*natural = full_h;
	} else {
		int unit = vk_min_key_width(self);
		int gap = vk_spacing(self);
		int max_w = 0;
		for (guint r = 0; r < priv->rows->len; r++) {
			DtkVkRow *row = g_ptr_array_index(priv->rows, r);
			double tw = row->total_weight > 0.0 ? row->total_weight : 1.0;
			int w = (int)lround(tw * (double)unit) +
				(row->items->len > 0 ? (int)(row->items->len - 1) * gap : 0);
			if (w > max_w)
				max_w = w;
		}
		max_w += 2 * vk_padding(self);
		int nat_w = (int)lround(480.0 * priv->scale);
		if (nat_w < max_w)
			nat_w = max_w;
		if (minimum)
			*minimum = max_w;
		if (natural)
			*natural = nat_w;
	}
	if (min_baseline)
		*min_baseline = -1;
	if (nat_baseline)
		*nat_baseline = -1;
}

static void vk_keyboard_size_allocate(GtkWidget *widget, int width, int height, int baseline)
{
	(void)baseline;
	(void)height;
	DtkVirtualKeyboard *self = DTK_VIRTUAL_KEYBOARD(widget);
	DtkVirtualKeyboardPrivate *priv = kb_priv(self);
	int key_h = 0, gap = 0, pad = 0;
	vk_keyboard_full_metrics(self, NULL, &key_h, &gap, &pad);
	int row_w = width - 2 * pad;
	if (row_w < 0)
		row_w = 0;
	int y = pad;
	for (guint r = 0; r < priv->rows->len; r++) {
		DtkVkRow *row = g_ptr_array_index(priv->rows, r);
		GtkAllocation rect = GDK_RECTANGLE_INIT(pad, y, row_w, key_h);
		gtk_widget_size_allocate(GTK_WIDGET(row), &rect, -1);
		y += key_h + gap;
	}
	if (priv->alt_popup && gtk_widget_get_visible(priv->alt_popup)) {
		vk_alt_compute_layout(self);
		if (priv->alt_n > 0 && priv->alt_w > 0 && priv->alt_h > 0) {
			GtkAllocation arect = GDK_RECTANGLE_INIT(priv->alt_x, priv->alt_y,
								 priv->alt_w, priv->alt_h);
			gtk_widget_size_allocate(priv->alt_popup, &arect, -1);
		}
	}
}

static void vk_keyboard_snapshot(GtkWidget *widget, GtkSnapshot *snapshot)
{
	DtkVirtualKeyboard *self = DTK_VIRTUAL_KEYBOARD(widget);
	DtkVirtualKeyboardPrivate *priv = kb_priv(self);
	int h = gtk_widget_get_height(widget);
	double p = priv->reveal_progress;
	if (p < 0.0)
		p = 0.0;
	if (p > 1.0)
		p = 1.0;
	float dy = (float)((1.0 - p) * (double)h);
	gtk_snapshot_save(snapshot);
	if (dy > 0.0f)
		gtk_snapshot_translate(snapshot, &GRAPHENE_POINT_INIT(0.0f, dy));
	dtk_widget_paint_background(widget, snapshot, 0.0f);
	dtk_widget_snapshot_children(widget, snapshot);
	gtk_snapshot_restore(snapshot);
}

static gboolean vk_keyboard_pointer_press(GtkWidget *widget, double x, double y)
{
	(void)widget;
	(void)x;
	(void)y;
	return TRUE;
}

static void vk_repeat_tick(gpointer data)
{
	DtkVirtualKeyboard *self = data;
	if (!self || kb_priv(self)->disposed)
		return;
	DtkVirtualKeyboardPrivate *priv = kb_priv(self);
	DtkVirtualKey *key = priv->repeat_key;
	if (!key || !key->pressed) {
		priv->repeat_key = NULL;
		return;
	}
	g_object_ref(self);
	vk_keyboard_activate_key(self, key, NULL);
	if (!kb_priv(self)->disposed && priv->repeat_key == key && key->pressed) {
		guint interval = priv->repeat_interval_ms;
		if (interval == 0)
			interval = 1;
		dtk_gesture_timer_start(&priv->repeat_timer, GTK_WIDGET(self), interval,
					vk_repeat_tick, self);
	}
	g_object_unref(self);
}

static void vk_longpress_tick(gpointer data)
{
	DtkVirtualKeyboard *self = data;
	if (!self || kb_priv(self)->disposed)
		return;
	DtkVirtualKeyboardPrivate *priv = kb_priv(self);
	DtkVirtualKey *key = priv->longpress_key;
	if (!key || priv->pressed_key != key || !key->pressed)
		return;
	if (key->def->action == VK_ACTION_SHIFT) {
		priv->caps_lock = !priv->caps_lock;
		priv->shift = FALSE;
		priv->last_shift_tap_us = 0;
		key->longpress_consumed = TRUE;
		vk_refresh_keys(self);
		return;
	}
	if (key->def->alts)
		vk_keyboard_alt_open(self, key);
}

/* ------------------------------------------------------------------ */
/* Public API                                                          */
/* ------------------------------------------------------------------ */

static void dtk_virtual_keyboard_dispose(GObject *object);
static void dtk_virtual_keyboard_finalize(GObject *object);

GtkWidget *dtk_virtual_keyboard_new(void)
{
	return g_object_new(DTK_TYPE_VIRTUAL_KEYBOARD, NULL);
}

void dtk_virtual_keyboard_set_layout(DtkVirtualKeyboard *self, DtkVirtualKeyboardLayout layout)
{
	g_return_if_fail(DTK_IS_VIRTUAL_KEYBOARD(self));
	vk_keyboard_layout_apply(self, layout);
}

DtkVirtualKeyboardLayout dtk_virtual_keyboard_get_layout(DtkVirtualKeyboard *self)
{
	g_return_val_if_fail(DTK_IS_VIRTUAL_KEYBOARD(self),
			     DTK_VIRTUAL_KEYBOARD_LAYOUT_TEXT);
	return kb_priv(self)->layout;
}

void dtk_virtual_keyboard_set_shift(DtkVirtualKeyboard *self, gboolean shift)
{
	g_return_if_fail(DTK_IS_VIRTUAL_KEYBOARD(self));
	DtkVirtualKeyboardPrivate *priv = kb_priv(self);
	shift = shift != FALSE;
	if (priv->shift == shift)
		return;
	priv->shift = shift;
	priv->last_shift_tap_us = 0;
	vk_refresh_keys(self);
}

gboolean dtk_virtual_keyboard_get_shift(DtkVirtualKeyboard *self)
{
	g_return_val_if_fail(DTK_IS_VIRTUAL_KEYBOARD(self), FALSE);
	return kb_priv(self)->shift;
}

void dtk_virtual_keyboard_set_caps_lock(DtkVirtualKeyboard *self, gboolean caps_lock)
{
	g_return_if_fail(DTK_IS_VIRTUAL_KEYBOARD(self));
	DtkVirtualKeyboardPrivate *priv = kb_priv(self);
	caps_lock = caps_lock != FALSE;
	if (priv->caps_lock == caps_lock)
		return;
	priv->caps_lock = caps_lock;
	priv->last_shift_tap_us = 0;
	vk_refresh_keys(self);
}

gboolean dtk_virtual_keyboard_get_caps_lock(DtkVirtualKeyboard *self)
{
	g_return_val_if_fail(DTK_IS_VIRTUAL_KEYBOARD(self), FALSE);
	return kb_priv(self)->caps_lock;
}

void dtk_virtual_keyboard_set_target(DtkVirtualKeyboard *self, GtkWidget *target)
{
	g_return_if_fail(DTK_IS_VIRTUAL_KEYBOARD(self));
	DtkVirtualKeyboardPrivate *priv = kb_priv(self);
	if (priv->target == target)
		return;
	if (priv->target)
		g_object_remove_weak_pointer(G_OBJECT(priv->target), (gpointer *)&priv->target);
	priv->target = target;
	if (target)
		g_object_add_weak_pointer(G_OBJECT(target), (gpointer *)&priv->target);
}

GtkWidget *dtk_virtual_keyboard_get_target(DtkVirtualKeyboard *self)
{
	g_return_val_if_fail(DTK_IS_VIRTUAL_KEYBOARD(self), NULL);
	return kb_priv(self)->target;
}

void dtk_virtual_keyboard_set_key_handler(DtkVirtualKeyboard *self,
					  DtkVirtualKeyboardKeyHandler handler,
					  gpointer user_data, GDestroyNotify destroy)
{
	g_return_if_fail(DTK_IS_VIRTUAL_KEYBOARD(self));
	DtkVirtualKeyboardPrivate *priv = kb_priv(self);
	if (priv->key_destroy)
		priv->key_destroy(priv->key_data);
	priv->key_handler = handler;
	priv->key_data = user_data;
	priv->key_destroy = destroy;
}

void dtk_virtual_keyboard_set_scale(DtkVirtualKeyboard *self, double scale)
{
	g_return_if_fail(DTK_IS_VIRTUAL_KEYBOARD(self));
	if (!(scale > 0.0))
		return;
	if (scale < 0.5)
		scale = 0.5;
	if (scale > 4.0)
		scale = 4.0;
	DtkVirtualKeyboardPrivate *priv = kb_priv(self);
	if (fabs(priv->scale - scale) < 1e-6)
		return;
	priv->scale = scale;
	gtk_widget_queue_resize(GTK_WIDGET(self));
	gtk_widget_queue_draw(GTK_WIDGET(self));
}

double dtk_virtual_keyboard_get_scale(DtkVirtualKeyboard *self)
{
	g_return_val_if_fail(DTK_IS_VIRTUAL_KEYBOARD(self), 1.0);
	return kb_priv(self)->scale;
}

void dtk_virtual_keyboard_set_repeat_delay(DtkVirtualKeyboard *self, guint delay_ms)
{
	g_return_if_fail(DTK_IS_VIRTUAL_KEYBOARD(self));
	kb_priv(self)->repeat_delay_ms = delay_ms;
}

guint dtk_virtual_keyboard_get_repeat_delay(DtkVirtualKeyboard *self)
{
	g_return_val_if_fail(DTK_IS_VIRTUAL_KEYBOARD(self), 0);
	return kb_priv(self)->repeat_delay_ms;
}

void dtk_virtual_keyboard_set_repeat_interval(DtkVirtualKeyboard *self, guint interval_ms)
{
	g_return_if_fail(DTK_IS_VIRTUAL_KEYBOARD(self));
	kb_priv(self)->repeat_interval_ms = interval_ms;
}

guint dtk_virtual_keyboard_get_repeat_interval(DtkVirtualKeyboard *self)
{
	g_return_val_if_fail(DTK_IS_VIRTUAL_KEYBOARD(self), 0);
	return kb_priv(self)->repeat_interval_ms;
}

void dtk_virtual_keyboard_set_long_press_delay(DtkVirtualKeyboard *self, guint delay_ms)
{
	g_return_if_fail(DTK_IS_VIRTUAL_KEYBOARD(self));
	kb_priv(self)->long_press_delay_ms = delay_ms;
}

guint dtk_virtual_keyboard_get_long_press_delay(DtkVirtualKeyboard *self)
{
	g_return_val_if_fail(DTK_IS_VIRTUAL_KEYBOARD(self), 0);
	return kb_priv(self)->long_press_delay_ms;
}

void dtk_virtual_keyboard_set_hide_with_hardware_keyboard(DtkVirtualKeyboard *self,
							  gboolean hide)
{
	g_return_if_fail(DTK_IS_VIRTUAL_KEYBOARD(self));
	kb_priv(self)->hide_with_hw = hide != FALSE;
}

gboolean dtk_virtual_keyboard_get_hide_with_hardware_keyboard(DtkVirtualKeyboard *self)
{
	g_return_val_if_fail(DTK_IS_VIRTUAL_KEYBOARD(self), FALSE);
	return kb_priv(self)->hide_with_hw;
}

gboolean dtk_virtual_keyboard_handle_hardware_key(DtkVirtualKeyboard *self, GdkEvent *event)
{
	g_return_val_if_fail(DTK_IS_VIRTUAL_KEYBOARD(self), FALSE);
	if (!event)
		return FALSE;
	if (gdk_event_get_event_type(event) != GDK_KEY_PRESS)
		return FALSE;
	DtkVirtualKeyboardPrivate *priv = kb_priv(self);
	if (!priv->hide_with_hw || !priv->shown)
		return FALSE;
	dtk_virtual_keyboard_hide(self);
	return TRUE;
}

void dtk_virtual_keyboard_set_animate(DtkVirtualKeyboard *self, gboolean animate)
{
	g_return_if_fail(DTK_IS_VIRTUAL_KEYBOARD(self));
	kb_priv(self)->animate = animate != FALSE;
}

gboolean dtk_virtual_keyboard_get_animate(DtkVirtualKeyboard *self)
{
	g_return_val_if_fail(DTK_IS_VIRTUAL_KEYBOARD(self), FALSE);
	return kb_priv(self)->animate;
}

static void vk_reveal_progress_cb(double progress, double elapsed_ms, gpointer data)
{
	(void)elapsed_ms;
	DtkVirtualKeyboard *self = data;
	if (!self || kb_priv(self)->disposed)
		return;
	DtkVirtualKeyboardPrivate *priv = kb_priv(self);
	if (progress < 0.0)
		progress = 0.0;
	if (progress > 1.0)
		progress = 1.0;
	priv->reveal_progress = progress;
	gtk_widget_queue_draw(GTK_WIDGET(self));
}

static void vk_reveal_done_cb(gboolean completed, gpointer data)
{
	(void)completed;
	DtkVirtualKeyboard *self = data;
	if (!self || kb_priv(self)->disposed)
		return;
	DtkVirtualKeyboardPrivate *priv = kb_priv(self);
	if (!priv->shown && priv->reveal_progress <= 0.0) {
		priv->reveal_progress = 0.0;
		gtk_widget_set_visible(GTK_WIDGET(self), FALSE);
	}
}

static void vk_ensure_reveal_timeline(DtkVirtualKeyboard *self)
{
	DtkVirtualKeyboardPrivate *priv = kb_priv(self);
	if (priv->reveal_timeline)
		return;
	priv->reveal_timeline = dtk_timeline_new(GTK_WIDGET(self));
	dtk_timeline_set_progress_func(priv->reveal_timeline, vk_reveal_progress_cb, self);
	dtk_timeline_set_done_func(priv->reveal_timeline, vk_reveal_done_cb, self);
}

static void vk_reveal_animate(DtkVirtualKeyboard *self, gboolean show)
{
	DtkVirtualKeyboardPrivate *priv = kb_priv(self);
	gboolean can_animate = priv->animate && dtk_animations_enabled() &&
			       gtk_widget_get_mapped(GTK_WIDGET(self)) &&
			       gtk_widget_get_visible(GTK_WIDGET(self));
	if (!can_animate) {
		if (priv->reveal_timeline)
			dtk_timeline_stop(priv->reveal_timeline);
		priv->reveal_progress = show ? 1.0 : 0.0;
		gtk_widget_set_visible(GTK_WIDGET(self), show);
		gtk_widget_queue_resize(GTK_WIDGET(self));
		gtk_widget_queue_draw(GTK_WIDGET(self));
		return;
	}
	vk_ensure_reveal_timeline(self);
	dtk_timeline_stop(priv->reveal_timeline);
	double from = priv->reveal_progress;
	double to = show ? 1.0 : 0.0;
	if (show && from <= 0.0) {
		gtk_widget_set_visible(GTK_WIDGET(self), TRUE);
		priv->reveal_progress = 0.0;
		from = 0.0;
	}
	if (!gtk_widget_get_visible(GTK_WIDGET(self)))
		gtk_widget_set_visible(GTK_WIDGET(self), TRUE);
	dtk_timeline_start(priv->reveal_timeline, 180, from, to, dtk_ease_out_cubic);
	if (!dtk_timeline_is_active(priv->reveal_timeline)) {
		priv->reveal_progress = to;
		if (!show)
			gtk_widget_set_visible(GTK_WIDGET(self), FALSE);
	}
	gtk_widget_queue_resize(GTK_WIDGET(self));
	gtk_widget_queue_draw(GTK_WIDGET(self));
}

static void vk_set_shown(DtkVirtualKeyboard *self, gboolean show)
{
	DtkVirtualKeyboardPrivate *priv = kb_priv(self);
	show = show != FALSE;
	if (priv->shown == show)
		return;
	priv->shown = show;
	if (show) {
		gtk_widget_set_visible(GTK_WIDGET(self), TRUE);
		vk_reveal_animate(self, TRUE);
	} else {
		vk_reveal_animate(self, FALSE);
	}
	g_signal_emit(self, key_signals[KB_SIGNAL_VISIBILITY_CHANGED], 0, show);
}

void dtk_virtual_keyboard_show(DtkVirtualKeyboard *self)
{
	g_return_if_fail(DTK_IS_VIRTUAL_KEYBOARD(self));
	vk_set_shown(self, TRUE);
}

void dtk_virtual_keyboard_hide(DtkVirtualKeyboard *self)
{
	g_return_if_fail(DTK_IS_VIRTUAL_KEYBOARD(self));
	vk_set_shown(self, FALSE);
}

void dtk_virtual_keyboard_toggle(DtkVirtualKeyboard *self)
{
	g_return_if_fail(DTK_IS_VIRTUAL_KEYBOARD(self));
	vk_set_shown(self, !kb_priv(self)->shown);
}

gboolean dtk_virtual_keyboard_get_visible(DtkVirtualKeyboard *self)
{
	g_return_val_if_fail(DTK_IS_VIRTUAL_KEYBOARD(self), FALSE);
	return kb_priv(self)->shown;
}

double dtk_virtual_keyboard_get_reveal_progress(DtkVirtualKeyboard *self)
{
	g_return_val_if_fail(DTK_IS_VIRTUAL_KEYBOARD(self), 0.0);
	return kb_priv(self)->reveal_progress;
}

gboolean dtk_virtual_keyboard_send_key(DtkVirtualKeyboard *self, guint keyval,
				       GdkModifierType state, const char *text)
{
	g_return_val_if_fail(DTK_IS_VIRTUAL_KEYBOARD(self), FALSE);
	char derived[2] = { 0, 0 };
	if (!text) {
		if (keyval >= 0x20 && keyval <= 0x7e) {
			derived[0] = (char)keyval;
		} else if (keyval == GDK_KEY_Return || keyval == GDK_KEY_KP_Enter) {
			derived[0] = '\n';
		} else if (keyval == GDK_KEY_Tab) {
			derived[0] = '\t';
		} else if (keyval == GDK_KEY_BackSpace) {
			derived[0] = '\b';
		} else if (keyval == GDK_KEY_Escape) {
			derived[0] = '\x1b';
		}
		text = derived;
	}
	return vk_dispatch(self, keyval, state, text, TRUE);
}

gboolean dtk_virtual_keyboard_activate_key(DtkVirtualKeyboard *self, guint keyval)
{
	g_return_val_if_fail(DTK_IS_VIRTUAL_KEYBOARD(self), FALSE);
	DtkVirtualKeyboardPrivate *priv = kb_priv(self);
	for (guint r = 0; r < priv->rows->len; r++) {
		DtkVkRow *row = g_ptr_array_index(priv->rows, r);
		for (guint i = 0; i < row->items->len; i++) {
			VkRowItem *item = g_ptr_array_index(row->items, i);
			if (!item->key)
				continue;
			DtkVirtualKey *key = (DtkVirtualKey *)item->key;
			if (!key->def)
				continue;
			if (vk_def_resolve_keyval(key->def) == keyval) {
				vk_keyboard_activate_key(self, key, NULL);
				return TRUE;
			}
		}
	}
	return FALSE;
}

guint dtk_virtual_keyboard_get_n_rows(DtkVirtualKeyboard *self)
{
	g_return_val_if_fail(DTK_IS_VIRTUAL_KEYBOARD(self), 0);
	return kb_priv(self)->rows->len;
}

guint dtk_virtual_keyboard_get_n_keys(DtkVirtualKeyboard *self, guint row_index)
{
	g_return_val_if_fail(DTK_IS_VIRTUAL_KEYBOARD(self), 0);
	DtkVirtualKeyboardPrivate *priv = kb_priv(self);
	if (row_index >= priv->rows->len)
		return 0;
	DtkVkRow *row = g_ptr_array_index(priv->rows, row_index);
	guint n = 0;
	for (guint i = 0; i < row->items->len; i++) {
		VkRowItem *item = g_ptr_array_index(row->items, i);
		if (item->key)
			n++;
	}
	return n;
}

const char *dtk_virtual_keyboard_get_key_label(DtkVirtualKeyboard *self, guint keyval)
{
	g_return_val_if_fail(DTK_IS_VIRTUAL_KEYBOARD(self), NULL);
	DtkVirtualKeyboardPrivate *priv = kb_priv(self);
	for (guint r = 0; r < priv->rows->len; r++) {
		DtkVkRow *row = g_ptr_array_index(priv->rows, r);
		for (guint i = 0; i < row->items->len; i++) {
			VkRowItem *item = g_ptr_array_index(row->items, i);
			if (!item->key)
				continue;
			DtkVirtualKey *key = (DtkVirtualKey *)item->key;
			if (key->def && vk_def_resolve_keyval(key->def) == keyval)
				return key->label;
		}
	}
	return NULL;
}

gboolean dtk_virtual_keyboard_get_key_bounds(DtkVirtualKeyboard *self, guint keyval,
					     GdkRectangle *bounds)
{
	g_return_val_if_fail(DTK_IS_VIRTUAL_KEYBOARD(self), FALSE);
	g_return_val_if_fail(bounds != NULL, FALSE);
	DtkVirtualKeyboardPrivate *priv = kb_priv(self);
	for (guint r = 0; r < priv->rows->len; r++) {
		DtkVkRow *row = g_ptr_array_index(priv->rows, r);
		for (guint i = 0; i < row->items->len; i++) {
			VkRowItem *item = g_ptr_array_index(row->items, i);
			if (!item->key)
				continue;
			DtkVirtualKey *key = (DtkVirtualKey *)item->key;
			if (!key->def || vk_def_resolve_keyval(key->def) != keyval)
				continue;
			GtkWidgetPrivate *rp = dtk_widget_get_priv(GTK_WIDGET(row));
			GtkWidgetPrivate *kp = dtk_widget_get_priv(GTK_WIDGET(key));
			if (kp->allocation.width <= 0 || kp->allocation.height <= 0)
				return FALSE;
			bounds->x = rp->allocation.x + kp->allocation.x;
			bounds->y = rp->allocation.y + kp->allocation.y;
			bounds->width = kp->allocation.width;
			bounds->height = kp->allocation.height;
			return TRUE;
		}
	}
	return FALSE;
}

int dtk_virtual_keyboard_get_preferred_height(DtkVirtualKeyboard *self)
{
	g_return_val_if_fail(DTK_IS_VIRTUAL_KEYBOARD(self), 0);
	int full_h = 0;
	vk_keyboard_full_metrics(self, &full_h, NULL, NULL, NULL);
	return full_h;
}

/* ------------------------------------------------------------------ */
/* Lifecycle                                                           */
/* ------------------------------------------------------------------ */

static void dtk_virtual_keyboard_class_init(DtkVirtualKeyboardClass *klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS(klass);
	GtkWidgetClass *widget_class = GTK_WIDGET_CLASS(klass);
	object_class->dispose = dtk_virtual_keyboard_dispose;
	object_class->finalize = dtk_virtual_keyboard_finalize;
	widget_class->contains = vk_keyboard_contains;
	widget_class->measure = vk_keyboard_measure;
	widget_class->size_allocate = vk_keyboard_size_allocate;
	widget_class->snapshot = vk_keyboard_snapshot;
	widget_class->pointer_press = vk_keyboard_pointer_press;
	gtk_widget_class_set_css_name(widget_class, "keyboard");

	key_signals[KB_SIGNAL_KEY_PRESSED] =
		g_signal_new("key-pressed", DTK_TYPE_VIRTUAL_KEYBOARD,
			     G_SIGNAL_RUN_LAST, 0, NULL, NULL, NULL, G_TYPE_NONE, 3,
			     G_TYPE_UINT, G_TYPE_UINT, G_TYPE_STRING);
	key_signals[KB_SIGNAL_KEY_RELEASED] =
		g_signal_new("key-released", DTK_TYPE_VIRTUAL_KEYBOARD,
			     G_SIGNAL_RUN_LAST, 0, NULL, NULL, NULL, G_TYPE_NONE, 3,
			     G_TYPE_UINT, G_TYPE_UINT, G_TYPE_STRING);
	key_signals[KB_SIGNAL_LAYOUT_CHANGED] =
		g_signal_new("layout-changed", DTK_TYPE_VIRTUAL_KEYBOARD,
			     G_SIGNAL_RUN_LAST, 0, NULL, NULL, NULL, G_TYPE_NONE, 1,
			     G_TYPE_INT);
	key_signals[KB_SIGNAL_VISIBILITY_CHANGED] =
		g_signal_new("visibility-changed", DTK_TYPE_VIRTUAL_KEYBOARD,
			     G_SIGNAL_RUN_LAST, 0, NULL, NULL, NULL, G_TYPE_NONE, 1,
			     G_TYPE_BOOLEAN);
	key_signals[KB_SIGNAL_HIDE_REQUESTED] =
		g_signal_new("hide-requested", DTK_TYPE_VIRTUAL_KEYBOARD,
			     G_SIGNAL_RUN_LAST, 0, NULL, NULL, NULL, G_TYPE_NONE, 0);
}

static void dtk_virtual_keyboard_init(DtkVirtualKeyboard *self)
{
	DtkVirtualKeyboardPrivate *priv = kb_priv(self);
	priv->layout = DTK_VIRTUAL_KEYBOARD_LAYOUT_TEXT;
	priv->scale = 1.0;
	priv->repeat_delay_ms = 400;
	priv->repeat_interval_ms = 60;
	priv->long_press_delay_ms = 450;
	priv->animate = TRUE;
	priv->shown = TRUE;
	priv->reveal_progress = 1.0;
	priv->rows = g_ptr_array_new();
	priv->alt_popup = g_object_new(vk_alt_popup_get_type(), NULL);
	DtkVkAltPopup *popup = (DtkVkAltPopup *)priv->alt_popup;
	popup->keyboard = self;
	gtk_widget_set_parent(priv->alt_popup, GTK_WIDGET(self));
	gtk_widget_add_css_class(GTK_WIDGET(self), "keyboard");
	gtk_widget_set_can_focus(GTK_WIDGET(self), FALSE);
	gtk_widget_set_focusable(GTK_WIDGET(self), FALSE);
	gtk_widget_set_hexpand(GTK_WIDGET(self), TRUE);
	vk_keyboard_rebuild_rows(self);
}

G_DEFINE_TYPE_WITH_PRIVATE(DtkVirtualKeyboard, dtk_virtual_keyboard, GTK_TYPE_WIDGET)

static void dtk_virtual_keyboard_dispose(GObject *object)
{
	DtkVirtualKeyboard *self = DTK_VIRTUAL_KEYBOARD(object);
	DtkVirtualKeyboardPrivate *priv = kb_priv(self);
	if (priv->disposing)
		return;
	priv->disposing = TRUE;
	priv->disposed = TRUE;
	vk_keyboard_cancel_timers(self);
	if (priv->reveal_timeline) {
		dtk_timeline_free(priv->reveal_timeline);
		priv->reveal_timeline = NULL;
	}
	priv->alt_popup = NULL;
	if (priv->key_destroy) {
		priv->key_destroy(priv->key_data);
		priv->key_data = NULL;
		priv->key_destroy = NULL;
	}
	priv->key_handler = NULL;
	if (priv->target) {
		g_object_remove_weak_pointer(G_OBJECT(priv->target), (gpointer *)&priv->target);
		priv->target = NULL;
	}
	G_OBJECT_CLASS(dtk_virtual_keyboard_parent_class)->dispose(object);
}

static void dtk_virtual_keyboard_finalize(GObject *object)
{
	DtkVirtualKeyboard *self = DTK_VIRTUAL_KEYBOARD(object);
	DtkVirtualKeyboardPrivate *priv = kb_priv(self);
	if (priv->rows) {
		g_ptr_array_free(priv->rows, TRUE);
		priv->rows = NULL;
	}
	G_OBJECT_CLASS(dtk_virtual_keyboard_parent_class)->finalize(object);
}
