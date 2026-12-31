/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * VteTerminal — source-compatible DTK terminal widget built on libvterm.
 *
 * The emulation core is the vendored MIT-licensed libvterm (VTerm/VTermState/
 * VTermScreen). This file owns the host-side widget: scrollback ring,
 * selection, clipboard, text extraction, input handling, PTY I/O watch,
 * child process lifecycle (via GSubprocess/GTask/GError/GCancellable) and the
 * public libvte 0.84 subset.
 */
#include "vte-private.h"
#include "dtk-profiler.h"

#include <errno.h>
#include <fcntl.h>
#include <math.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <dlfcn.h>
#include <sys/ioctl.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>

#ifdef HAVE_PCRE2
#define PCRE2_CODE_UNIT_WIDTH 8
#include <pcre2.h>
#endif

/* ------------------------------------------------------------------ */
/* Type definition and private accessors                              */
/* ------------------------------------------------------------------ */

DTK_PROFILER_COUNTER_DECL(dtk_vte_feed_calls_counter);
DTK_PROFILER_COUNTER_DECL(dtk_vte_feed_bytes_counter);

/* GDK keysyms used by the input mapper (DTK has no gdkkeysyms.h). */
#ifndef GDK_KEY_space
#define GDK_KEY_space 0x020
#endif
#ifndef GDK_KEY_Home
#define GDK_KEY_Home 0xff50
#endif
#ifndef GDK_KEY_Left
#define GDK_KEY_Left 0xff51
#endif
#ifndef GDK_KEY_Up
#define GDK_KEY_Up 0xff52
#endif
#ifndef GDK_KEY_Right
#define GDK_KEY_Right 0xff53
#endif
#ifndef GDK_KEY_Down
#define GDK_KEY_Down 0xff54
#endif
#ifndef GDK_KEY_Page_Up
#define GDK_KEY_Page_Up 0xff55
#endif
#ifndef GDK_KEY_Page_Down
#define GDK_KEY_Page_Down 0xff56
#endif
#ifndef GDK_KEY_End
#define GDK_KEY_End 0xff57
#endif
#ifndef GDK_KEY_BackSpace
#define GDK_KEY_BackSpace 0xff08
#endif
#ifndef GDK_KEY_Tab
#define GDK_KEY_Tab 0xff09
#endif
#ifndef GDK_KEY_Return
#define GDK_KEY_Return 0xff0d
#endif
#ifndef GDK_KEY_Escape
#define GDK_KEY_Escape 0xff1b
#endif
#ifndef GDK_KEY_Delete
#define GDK_KEY_Delete 0xffff
#endif
#ifndef GDK_KEY_Insert
#define GDK_KEY_Insert 0xff63
#endif
#ifndef GDK_KEY_KP_Enter
#define GDK_KEY_KP_Enter 0xff8d
#endif
#ifndef GDK_KEY_ISO_Left_Tab
#define GDK_KEY_ISO_Left_Tab 0xfe20
#endif
#ifndef GDK_KEY_KP_Tab
#define GDK_KEY_KP_Tab 0xff89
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
#ifndef GDK_KEY_KP_Page_Up
#define GDK_KEY_KP_Page_Up 0xff9a
#endif
#ifndef GDK_KEY_KP_Page_Down
#define GDK_KEY_KP_Page_Down 0xff9b
#endif
#ifndef GDK_KEY_KP_Home
#define GDK_KEY_KP_Home 0xff95
#endif
#ifndef GDK_KEY_KP_End
#define GDK_KEY_KP_End 0xff9c
#endif
#ifndef GDK_KEY_KP_Insert
#define GDK_KEY_KP_Insert 0xff9e
#endif
#ifndef GDK_KEY_KP_Delete
#define GDK_KEY_KP_Delete 0xff9f
#endif
#ifndef GDK_KEY_F1
#define GDK_KEY_F1 0xffbe
#define GDK_KEY_F2 0xffbf
#define GDK_KEY_F3 0xffc0
#define GDK_KEY_F4 0xffc1
#define GDK_KEY_F5 0xffc2
#define GDK_KEY_F6 0xffc3
#define GDK_KEY_F7 0xffc4
#define GDK_KEY_F8 0xffc5
#define GDK_KEY_F9 0xffc6
#define GDK_KEY_F10 0xffc7
#define GDK_KEY_F11 0xffc8
#define GDK_KEY_F12 0xffc9
#endif

static gboolean vte_unichar_isalnum(gunichar c)
{
	if ((c >= '0' && c <= '9') || (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z'))
		return TRUE;
	if (c >= 0x00c0 && c <= 0x024f)
		return TRUE;
	if (c >= 0x0370 && c <= 0x04ff)
		return TRUE;
	if (c >= 0x0590 && c <= 0x06ff)
		return TRUE;
	if (c >= 0x0900 && c <= 0x0dff)
		return TRUE;
	if (c >= 0x3040 && c <= 0x30ff)
		return TRUE;
	if (c >= 0x4e00 && c <= 0x9fff)
		return TRUE;
	return FALSE;
}

static gboolean vte_utf8_has_codepoint(const char *str, gunichar c)
{
	if (!str)
		return FALSE;
	const char *p = str;
	while (*p) {
		gunichar u = g_utf8_get_char(p);
		if (u == c)
			return TRUE;
		if (u == 0)
			break;
		/* Advance by UTF-8 sequence length. */
		unsigned char b = (unsigned char)*p;
		int n = b < 0x80 ? 1 : (b < 0xe0 ? 2 : (b < 0xf0 ? 3 : 4));
		for (int i = 0; i < n && *p; i++)
			p++;
	}
	return FALSE;
}

/* Event context passed to setup-context-menu handlers (pointer type). */
struct _VteEventContext {
	GdkEvent *event;
	double x;
	double y;
	gboolean has_coords;
};

GType vte_event_context_get_type(void)
{
	static GType type;
	if (!type)
		type = g_pointer_type_register_static("VteEventContext");
	return type;
}

GdkEvent *vte_event_context_get_event(VteEventContext const *context)
{
	g_return_val_if_fail(context != NULL, NULL);
	return context->event;
}

gboolean vte_event_context_get_coordinates(VteEventContext const *context, double *x, double *y)
{
	g_return_val_if_fail(context != NULL, FALSE);
	if (!context->has_coords)
		return FALSE;
	if (x)
		*x = context->x;
	if (y)
		*y = context->y;
	return TRUE;
}

G_DEFINE_TYPE_WITH_PRIVATE(VteTerminal, vte_terminal, GTK_TYPE_WIDGET)

VteTerminalPrivate *vte_tp(VteTerminal *terminal)
{
	g_return_val_if_fail(VTE_IS_TERMINAL(terminal), NULL);
	return g_type_instance_get_private((GTypeInstance *)terminal, VTE_TYPE_TERMINAL);
}

/* ------------------------------------------------------------------ */
/* Options / properties                                               */
/* ------------------------------------------------------------------ */

typedef enum {
	PROP_0,
	PROP_ALLOW_BOLD,
	PROP_ALLOW_HYPERLINK,
	PROP_AUDIBLE_BELL,
	PROP_BACKSPACE_BINDING,
	PROP_BOLD_IS_BRIGHT,
	PROP_CELL_HEIGHT_SCALE,
	PROP_CELL_WIDTH_SCALE,
	PROP_CLEAR_BACKGROUND,
	PROP_CURRENT_DIRECTORY_URI,
	PROP_CURRENT_FILE_URI,
	PROP_CURSOR_BLINK_MODE,
	PROP_CURSOR_SHAPE,
	PROP_DELETE_BINDING,
	PROP_ENABLE_A11Y,
	PROP_ENABLE_BIDI,
	PROP_ENABLE_FALLBACK_SCROLLING,
	PROP_ENABLE_LEGACY_OSC777,
	PROP_ENABLE_SHAPING,
	PROP_ENABLE_SIXEL,
	PROP_FONT_DESC,
	PROP_FONT_FAMILY,
	PROP_FONT_OPTIONS,
	PROP_FONT_SCALE,
	PROP_FONT_SIZE,
	PROP_ICON_TITLE,
	PROP_INPUT_ENABLED,
	PROP_MOUSE_AUTOHIDE,
	PROP_POINTER_AUTOHIDE,
	PROP_REWRAP_ON_RESIZE,
	PROP_SCROLL_ON_INSERT,
	PROP_SCROLL_ON_KEYSTROKE,
	PROP_SCROLL_ON_OUTPUT,
	PROP_SCROLL_UNIT_IS_PIXELS,
	PROP_SCROLLBACK_LINES,
	PROP_TEXT_BLINK_MODE,
	PROP_WINDOW_TITLE,
	PROP_WORD_CHAR_EXCEPTIONS,
	PROP_XALIGN,
	PROP_XFILL,
	PROP_YALIGN,
	PROP_YFILL,
	PROP_COLUMN_COUNT,
	PROP_ROW_COUNT,
	PROP_PTY,
	PROP_CONTEXT_MENU_MODEL,
	PROP_CONTEXT_MENU,
	PROP_LAST
} VteTerminalProp;

static GParamSpec *terminal_props[PROP_LAST];

static void vte_terminal_set_title_internal(VteTerminal *terminal, const char *title,
					    gboolean notify)
{
	VteTerminalPrivate *p = vte_tp(terminal);
	const char *new_title = title ? title : "";
	if (g_strcmp0(p->window_title, new_title) == 0)
		return;
	g_free(p->window_title);
	p->window_title = g_strdup(new_title);
	if (notify) {
		g_object_notify(G_OBJECT(terminal), "window-title");
		if (!p->suppress_legacy_signals)
			g_signal_emit_by_name(terminal, "window-title-changed");
		if (p->termprop_values)
			vte_priv_set_termprop_string(p, VTE_PROPERTY_ID_XTERM_TITLE,
						     p->window_title);
	}
}

static void vte_terminal_set_icon_title_internal(VteTerminal *terminal, const char *title,
						 gboolean notify)
{
	VteTerminalPrivate *p = vte_tp(terminal);
	const char *new_title = title ? title : "";
	if (g_strcmp0(p->icon_title, new_title) == 0)
		return;
	g_free(p->icon_title);
	p->icon_title = g_strdup(new_title);
	if (notify) {
		g_object_notify(G_OBJECT(terminal), "icon-title");
		if (!p->suppress_legacy_signals)
			g_signal_emit_by_name(terminal, "icon-title-changed");
	}
}

static void vte_terminal_set_uri_internal(VteTerminal *terminal, gboolean directory,
					  const char *uri, gboolean notify)
{
	VteTerminalPrivate *p = vte_tp(terminal);
	char **slot = directory ? &p->current_directory_uri : &p->current_file_uri;
	const char *new_uri = uri ? uri : "";
	if (g_strcmp0(*slot, new_uri) == 0)
		return;
	g_free(*slot);
	*slot = uri ? g_strdup(uri) : NULL;
	if (notify && uri) {
		g_object_notify(G_OBJECT(terminal),
				directory ? "current-directory-uri" : "current-file-uri");
		if (!p->suppress_legacy_signals)
			g_signal_emit_by_name(terminal, directory ?
							      "current-directory-uri-changed" :
							      "current-file-uri-changed");
		if (p->termprop_values)
			vte_priv_set_termprop_uri(p,
						  directory ? VTE_PROPERTY_ID_CURRENT_DIRECTORY_URI :
							      VTE_PROPERTY_ID_CURRENT_FILE_URI,
						  uri ? uri : "");
	}
}

static void update_vterm_defaults(VteTerminalPrivate *p)
{
	if (!p->state || !p->screen)
		return;
	VTermColor fg, bg;
	vterm_color_rgb(&fg, (uint8_t)(p->fg.red * 255.0f + 0.5f),
			(uint8_t)(p->fg.green * 255.0f + 0.5f),
			(uint8_t)(p->fg.blue * 255.0f + 0.5f));
	vterm_color_rgb(&bg, (uint8_t)(p->bg.red * 255.0f + 0.5f),
			(uint8_t)(p->bg.green * 255.0f + 0.5f),
			(uint8_t)(p->bg.blue * 255.0f + 0.5f));
	vterm_screen_set_default_colors(p->screen, &fg, &bg);
	for (int i = 0; i < 16; i++) {
		VTermColor c;
		vterm_color_rgb(&c, (uint8_t)(p->palette[i].red * 255.0f + 0.5f),
				(uint8_t)(p->palette[i].green * 255.0f + 0.5f),
				(uint8_t)(p->palette[i].blue * 255.0f + 0.5f));
		vterm_state_set_palette_color(p->state, i, &c);
	}
}

/* ------------------------------------------------------------------ */
/* History / combined buffer                                          */
/* ------------------------------------------------------------------ */

void vte_priv_queue_redraw(VteTerminalPrivate *p)
{
	if (p && p->term && !p->disposed && !p->in_feed)
		gtk_widget_queue_draw(GTK_WIDGET(p->term));
}

void vte_priv_cursor_moved(VteTerminalPrivate *p)
{
	if (p && p->term && !p->disposed)
		g_signal_emit_by_name(p->term, "cursor-moved");
}

static void fill_blank_cell(VTermScreenCell *cell)
{
	memset(cell, 0, sizeof(*cell));
	cell->width = 1;
	cell->fg.type = VTERM_COLOR_RGB | VTERM_COLOR_DEFAULT_FG;
	cell->bg.type = VTERM_COLOR_RGB | VTERM_COLOR_DEFAULT_BG;
}

static inline VteRow *history_row_at(VteTerminalPrivate *p, guint logical)
{
	return &p->history[(p->history_head + logical) % p->history_cap];
}

static void history_row_release(VteRow *row)
{
	g_free(row->cells);
	row->cells = NULL;
	row->cols = 0;
	row->cap = 0;
	row->continuation = FALSE;
}

void vte_priv_history_clear(VteTerminalPrivate *p)
{
	for (guint i = 0; i < p->history_len; i++)
		history_row_release(history_row_at(p, i));
	g_free(p->history);
	p->history = NULL;
	p->history_len = 0;
	p->history_cap = 0;
	p->history_head = 0;
	p->scroll_offset = 0;
	p->has_sel = FALSE;
	p->selecting = FALSE;
	vte_priv_clear_hyperlinks(p);
}

void vte_priv_clear_selection(VteTerminalPrivate *p)
{
	gboolean had = p->has_sel;
	p->has_sel = FALSE;
	p->selecting = FALSE;
	if (had) {
		vte_priv_queue_redraw(p);
		vte_priv_emit_selection_changed(p);
	}
}

void vte_priv_emit_selection_changed(VteTerminalPrivate *p)
{
	if (p && p->term && !p->disposed)
		g_signal_emit_by_name(p->term, "selection-changed");
}

static void hyperlinks_shift(VteTerminalPrivate *p, long drop);

static void history_adjust_for_drop(VteTerminalPrivate *p, guint drop)
{
	if (drop == 0)
		return;
	if (p->has_sel) {
		p->sel_start_row -= (long)drop;
		p->sel_end_row -= (long)drop;
		if (p->sel_end_row < 0) {
			p->has_sel = FALSE;
			p->selecting = FALSE;
		} else if (p->sel_start_row < 0) {
			p->sel_start_row = 0;
			p->sel_start_col = 0;
		}
	}
	if (p->scroll_offset > (glong)p->history_len)
		p->scroll_offset = (glong)p->history_len;
	if (p->hyperlinks)
		hyperlinks_shift(p, (long)drop);
	vte_priv_sixel_trim(p, drop);
}

static void history_trim_excess(VteTerminalPrivate *p)
{
	if (p->scrollback_lines < 0)
		return;
	guint limit = (guint)p->scrollback_lines;
	if (p->history_len <= limit)
		return;
	guint drop = p->history_len - limit;
	for (guint i = 0; i < drop; i++) {
		VteRow *row = &p->history[p->history_head];
		history_row_release(row);
		p->history_head = (p->history_head + 1) % p->history_cap;
	}
	p->history_len -= drop;
	if (p->history_len == 0)
		p->history_head = 0;
	history_adjust_for_drop(p, drop);
}

void vte_priv_history_trim(VteTerminalPrivate *p, guint max_lines)
{
	if (p->scrollback_lines != (glong)max_lines) {
		/* Caller is expected to have set scrollback_lines; this helper
		 * only applies trimming for the configured limit. */
	}
	history_trim_excess(p);
}

static gboolean history_grow(VteTerminalPrivate *p, guint new_cap)
{
	if (new_cap < 1)
		new_cap = 64;
	VteRow *grown = g_try_new0(VteRow, new_cap);
	if (!grown)
		return FALSE;
	for (guint i = 0; i < p->history_len; i++) {
		grown[i] = *history_row_at(p, i);
		memset(history_row_at(p, i), 0, sizeof(VteRow));
	}
	g_free(p->history);
	p->history = grown;
	p->history_cap = new_cap;
	p->history_head = 0;
	return TRUE;
}

void vte_priv_history_push(VteTerminalPrivate *p, int cols, const VTermScreenCell *cells,
			   gboolean continuation)
{
	if (cols < 0)
		cols = 0;
	if (p->scrollback_lines == 0)
		return;
	guint limit = p->scrollback_lines > 0 ? (guint)p->scrollback_lines : 0;
	if (limit > 0 && p->history_len >= limit) {
		/* Ring is full: overwrite the oldest row and reuse its cell
		 * allocation when the column count matches. */
		if (p->history_cap < limit) {
			guint want = p->history_cap ? p->history_cap * 2 : 64;
			if (want > limit)
				want = limit;
			if (!history_grow(p, want))
				return;
		}
		VteRow *row = &p->history[p->history_head];
		int need = cols > 0 ? cols : 1;
		if (!row->cells || row->cap < need) {
			g_free(row->cells);
			row->cells = g_new(VTermScreenCell, need);
			row->cap = need;
		}
		row->cols = cols;
		row->continuation = continuation;
		if (cols > 0 && cells)
			memcpy(row->cells, cells, sizeof(VTermScreenCell) * (gsize)cols);
		else
			fill_blank_cell(&row->cells[0]);
		p->history_head = (p->history_head + 1) % p->history_cap;
		if (p->scroll_offset > 0)
			p->scroll_offset++;
		history_adjust_for_drop(p, 1);
		if (p->scroll_offset > (glong)p->history_len)
			p->scroll_offset = (glong)p->history_len;
		return;
	}
	if (p->history_len == p->history_cap) {
		guint new_cap = p->history_cap ? p->history_cap * 2 : 64;
		if (limit > 0 && new_cap > limit)
			new_cap = limit;
		if (!history_grow(p, new_cap))
			return;
	}
	VteRow *row = &p->history[(p->history_head + p->history_len) % p->history_cap];
	row->cols = cols;
	row->continuation = continuation;
	int need = cols > 0 ? cols : 1;
	row->cells = g_new(VTermScreenCell, need);
	row->cap = need;
	if (cols > 0 && cells)
		memcpy(row->cells, cells, sizeof(VTermScreenCell) * (gsize)cols);
	else
		fill_blank_cell(&row->cells[0]);
	p->history_len++;
	if (p->scroll_offset > 0)
		p->scroll_offset++;
	history_trim_excess(p);
	if (p->scroll_offset > (glong)p->history_len)
		p->scroll_offset = (glong)p->history_len;
}

gboolean vte_priv_history_pop(VteTerminalPrivate *p, int cols, VTermScreenCell *cells)
{
	if (p->history_len == 0)
		return FALSE;
	VteRow *row = history_row_at(p, p->history_len - 1);
	for (int i = 0; i < cols; i++) {
		if (i < row->cols)
			cells[i] = row->cells[i];
		else
			fill_blank_cell(&cells[i]);
	}
	history_row_release(row);
	p->history_len--;
	if (p->history_len == 0)
		p->history_head = 0;
	if (p->scroll_offset > (glong)p->history_len)
		p->scroll_offset = (glong)p->history_len;
	return TRUE;
}

void vte_priv_get_cell(VteTerminalPrivate *p, long combined_row, int col,
		       VTermScreenCell *out)
{
	if (col < 0 || col >= p->cols) {
		fill_blank_cell(out);
		return;
	}
	if (combined_row < 0) {
		fill_blank_cell(out);
		return;
	}
	if ((guint)combined_row < p->history_len) {
		VteRow *row = history_row_at(p, (guint)combined_row);
		if (col < row->cols)
			*out = row->cells[col];
		else
			fill_blank_cell(out);
		return;
	}
	long srow = combined_row - (long)p->history_len;
	if (srow < 0 || srow >= p->rows || !p->screen) {
		fill_blank_cell(out);
		return;
	}
	VTermPos pos = { (int)srow, col };
	if (!vterm_screen_get_cell(p->screen, pos, out))
		fill_blank_cell(out);
}

void vte_priv_get_row(VteTerminalPrivate *p, long combined_row, VTermScreenCell *out)
{
	int cols = p->cols;
	if (combined_row < 0) {
		for (int c = 0; c < cols; c++)
			fill_blank_cell(&out[c]);
		return;
	}
	if ((guint)combined_row < p->history_len) {
		VteRow *row = history_row_at(p, (guint)combined_row);
		int stored = row->cols < cols ? row->cols : cols;
		if (stored > 0)
			memcpy(out, row->cells, sizeof(VTermScreenCell) * (gsize)stored);
		for (int c = stored; c < cols; c++)
			fill_blank_cell(&out[c]);
		return;
	}
	long srow = combined_row - (long)p->history_len;
	if (srow < 0 || srow >= p->rows || !p->screen ||
	    !vterm_screen_get_row_cells(p->screen, (int)srow, out)) {
		for (int c = 0; c < cols; c++)
			fill_blank_cell(&out[c]);
	}
}

static gboolean row_is_continuation(VteTerminalPrivate *p, long combined_row)
{
	if (combined_row < 0)
		return FALSE;
	if ((guint)combined_row < p->history_len)
		return history_row_at(p, (guint)combined_row)->continuation;
	long srow = combined_row - (long)p->history_len;
	if (srow < 0 || srow >= p->rows || !p->state)
		return FALSE;
	const VTermLineInfo *li = vterm_state_get_lineinfo(p->state, (int)srow);
	return li ? li->continuation : FALSE;
}

/* ------------------------------------------------------------------ */
/* Scrollback viewport                                                */
/* ------------------------------------------------------------------ */

void vte_priv_set_scroll_offset(VteTerminalPrivate *p, glong offset)
{
	if (offset < 0)
		offset = 0;
	if (offset > (glong)p->history_len)
		offset = (glong)p->history_len;
	if (offset == p->scroll_offset)
		return;
	p->scroll_offset = offset;
	vte_priv_queue_redraw(p);
}

void vte_priv_scroll(VteTerminalPrivate *p, glong delta)
{
	vte_priv_set_scroll_offset(p, p->scroll_offset + delta);
}

void vte_terminal_scroll_to_bottom(VteTerminal *terminal)
{
	g_return_if_fail(VTE_IS_TERMINAL(terminal));
	VteTerminalPrivate *p = vte_tp(terminal);
	vte_priv_set_scroll_offset(p, 0);
}

void vte_terminal_scroll(VteTerminal *terminal, glong delta)
{
	g_return_if_fail(VTE_IS_TERMINAL(terminal));
	VteTerminalPrivate *p = vte_tp(terminal);
	vte_priv_scroll(p, delta);
}

/* ------------------------------------------------------------------ */
/* Cursor blink timer                                                 */
/* ------------------------------------------------------------------ */

static gboolean blink_timeout_cb(gpointer data)
{
	VteTerminal *terminal = data;
	VteTerminalPrivate *p = vte_tp(terminal);
	if (!p || p->disposed) {
		return G_SOURCE_REMOVE;
	}
	p->blink_phase = !p->blink_phase;
	vte_priv_queue_redraw(p);
	return G_SOURCE_CONTINUE;
}

static gboolean blink_needed(const VteTerminalPrivate *p)
{
	if (p->cursor_blink_mode == VTE_CURSOR_BLINK_ON)
		return TRUE;
	if (p->text_blink_mode != VTE_TEXT_BLINK_NEVER)
		return TRUE;
	return FALSE;
}

void vte_priv_start_blink_timer(VteTerminalPrivate *p)
{
	if (!p || p->disposed || p->blink_timer_id || !blink_needed(p))
		return;
	p->blink_phase = TRUE;
	p->blink_timer_id = g_timeout_add(530, blink_timeout_cb, p->term);
}

void vte_priv_stop_blink_timer(VteTerminalPrivate *p)
{
	if (p && p->blink_timer_id) {
		g_source_remove(p->blink_timer_id);
		p->blink_timer_id = 0;
	}
}

static void update_blink_timer(VteTerminalPrivate *p)
{
	if (blink_needed(p))
		vte_priv_start_blink_timer(p);
	else {
		vte_priv_stop_blink_timer(p);
		p->blink_phase = TRUE;
		vte_priv_queue_redraw(p);
	}
}

/* ------------------------------------------------------------------ */
/* PTY I/O watch (GSource + unix fd)                                  */
/* ------------------------------------------------------------------ */

typedef struct {
	GSource source;
	VteTerminal *term;
	gpointer tag;
	int fd;
} PtySource;

static gboolean pty_source_prepare(GSource *source, gint *timeout)
{
	(void)source;
	if (timeout)
		*timeout = -1;
	return FALSE;
}

static gboolean pty_source_check(GSource *source)
{
	PtySource *ps = (PtySource *)source;
	if (!ps->term || !ps->tag)
		return FALSE;
	GIOCondition cond = g_source_query_unix_fd(source, ps->tag);
	return (cond & (G_IO_IN | G_IO_OUT | G_IO_HUP | G_IO_ERR)) != 0;
}

static void pty_process_io(VteTerminal *terminal, GIOCondition cond);
static void pty_flush_writes(VteTerminal *terminal);

static gboolean pty_source_dispatch(GSource *source, GSourceFunc callback, gpointer data)
{
	(void)callback;
	(void)data;
	PtySource *ps = (PtySource *)source;
	VteTerminal *terminal = ps->term;
	if (!terminal)
		return G_SOURCE_CONTINUE;
	g_object_ref(terminal);
	GIOCondition cond = g_source_query_unix_fd(source, ps->tag);
	pty_process_io(terminal, cond);
	VteTerminalPrivate *p = vte_tp(terminal);
	if (!p->disposed && p->pty_source == source && ps->term && p->pty_tag) {
		GIOCondition events = G_IO_IN | G_IO_HUP | G_IO_ERR;
		if (p->write_len > p->write_off)
			events |= G_IO_OUT;
		g_source_modify_unix_fd(source, p->pty_tag, events);
	}
	g_object_unref(terminal);
	return G_SOURCE_CONTINUE;
}

static void pty_source_finalize(GSource *source)
{
	PtySource *ps = (PtySource *)source;
	ps->term = NULL;
	ps->tag = NULL;
}

static GSourceFuncs pty_source_funcs = {
	.prepare = pty_source_prepare,
	.check = pty_source_check,
	.dispatch = pty_source_dispatch,
	.finalize = pty_source_finalize,
};

static void pty_stop_watch(VteTerminalPrivate *p)
{
	if (!p->pty_source)
		return;
	PtySource *ps = (PtySource *)p->pty_source;
	ps->term = NULL;
	ps->tag = NULL;
	g_source_destroy(p->pty_source);
	g_source_unref(p->pty_source);
	p->pty_source = NULL;
	p->pty_tag = NULL;
}

static void pty_start_watch(VteTerminalPrivate *p)
{
	if (p->pty_source || p->pty_fd < 0 || p->disposed)
		return;
	GSource *source = g_source_new(&pty_source_funcs, sizeof(PtySource));
	PtySource *ps = (PtySource *)source;
	ps->term = p->term;
	ps->fd = p->pty_fd;
	GIOCondition events = G_IO_IN | G_IO_HUP | G_IO_ERR;
	if (p->write_len > p->write_off)
		events |= G_IO_OUT;
	ps->tag = g_source_add_unix_fd(source, p->pty_fd, events);
	g_source_attach(source, NULL);
	p->pty_source = source;
	p->pty_tag = ps->tag;
}

static void clear_write_buffer(VteTerminalPrivate *p)
{
	g_free(p->write_buf);
	p->write_buf = NULL;
	p->write_len = 0;
	p->write_cap = 0;
	p->write_off = 0;
}

static void pty_update_write_events(VteTerminalPrivate *p)
{
	if (!p->pty_source || !p->pty_tag)
		return;
	GIOCondition events = G_IO_IN | G_IO_HUP | G_IO_ERR;
	if (p->write_len > p->write_off)
		events |= G_IO_OUT;
	g_source_modify_unix_fd(p->pty_source, p->pty_tag, events);
}

static void pty_flush_writes(VteTerminal *terminal)
{
	VteTerminalPrivate *p = vte_tp(terminal);
	if (p->pty_fd < 0) {
		clear_write_buffer(p);
		return;
	}
	while (p->write_len > p->write_off) {
		ssize_t n = write(p->pty_fd, p->write_buf + p->write_off,
				  p->write_len - p->write_off);
		if (n > 0) {
			p->write_off += (gsize)n;
			continue;
		}
		if (n < 0 && errno == EINTR)
			continue;
		if (n < 0 && (errno == EAGAIN || errno == EWOULDBLOCK))
			break;
		/* EIO/EPIPE or other fatal write error: discard pending data. */
		clear_write_buffer(p);
		break;
	}
	if (p->write_len > p->write_off && p->write_off > 0) {
		gsize rem = p->write_len - p->write_off;
		memmove(p->write_buf, p->write_buf + p->write_off, rem);
		p->write_len = rem;
		p->write_off = 0;
	} else if (p->write_len > 0 && p->write_off >= p->write_len) {
		clear_write_buffer(p);
	}
	pty_update_write_events(p);
}

/* Drain data currently available from the PTY master; returns TRUE on EOF. */
static gboolean pty_read_available(VteTerminal *terminal, gboolean saw_hup)
{
	VteTerminalPrivate *p = vte_tp(terminal);
	if (p->pty_fd < 0 || p->disposed)
		return FALSE;
	char buf[8192];
	gboolean eof = FALSE;
	for (;;) {
		ssize_t n = read(p->pty_fd, buf, sizeof(buf));
		if (n > 0) {
			vte_terminal_feed(terminal, buf, (gssize)n);
			if (p->disposed)
				return FALSE;
			continue;
		}
		if (n == 0) {
			eof = TRUE;
			break;
		}
		if (errno == EINTR)
			continue;
		if (errno == EAGAIN || errno == EWOULDBLOCK)
			break;
		/* EIO is the Linux PTY EOF indication. */
		if (errno == EIO)
			eof = TRUE;
		break;
	}
	if (saw_hup)
		eof = TRUE;
	return eof;
}

static void pty_emit_eof(VteTerminal *terminal)
{
	VteTerminalPrivate *p = vte_tp(terminal);
	if (p->eof_emitted || p->disposed)
		return;
	p->eof_emitted = TRUE;
	g_signal_emit_by_name(terminal, "eof");
}

static void pty_process_io(VteTerminal *terminal, GIOCondition cond)
{
	VteTerminalPrivate *p = vte_tp(terminal);
	if (p->pty_fd < 0 || p->disposed)
		return;
	if (p->write_len > p->write_off)
		pty_flush_writes(terminal);
	if (p->disposed)
		return;
	gboolean eof = FALSE;
	if (cond & (G_IO_IN | G_IO_HUP | G_IO_ERR)) {
		eof = pty_read_available(terminal, (cond & G_IO_HUP) != 0);
		if (p->disposed)
			return;
	}
	if (eof) {
		pty_stop_watch(p);
		pty_emit_eof(terminal);
	}
}

void vte_terminal_set_pty(VteTerminal *terminal, VtePty *pty)
{
	g_return_if_fail(VTE_IS_TERMINAL(terminal));
	VteTerminalPrivate *p = vte_tp(terminal);
	if (p->pty == pty)
		return;
	pty_stop_watch(p);
	clear_write_buffer(p);
	p->eof_emitted = FALSE;
	if (p->pty) {
		g_object_unref(p->pty);
		p->pty = NULL;
	}
	p->pty_fd = -1;
	if (pty) {
		p->pty = g_object_ref(pty);
		p->pty_fd = vte_pty_get_fd(pty);
		if (p->pty_fd >= 0) {
			pty_start_watch(p);
		}
	}
	if (!p->disposed)
		g_object_notify(G_OBJECT(terminal), "pty");
}

VtePty *vte_terminal_get_pty(VteTerminal *terminal)
{
	g_return_val_if_fail(VTE_IS_TERMINAL(terminal), NULL);
	VteTerminalPrivate *p = vte_tp(terminal);
	return p->pty ? g_object_ref(p->pty) : NULL;
}

void vte_priv_apply_pty_size(VteTerminalPrivate *p)
{
	if (p->pty && p->pty_fd >= 0)
		vte_pty_set_size(p->pty, p->rows, p->cols, NULL);
}

/* ------------------------------------------------------------------ */
/* Child process watch                                                */
/* ------------------------------------------------------------------ */

typedef struct {
	GWeakRef wterm;
	GCancellable *cancel;
	GPid pid;
} VteChildWaiter;

static void child_wait_ready_cb(GObject *source, GAsyncResult *result, gpointer data);

static void kill_child_pid(GPid pid)
{
	if (pid <= 0)
		return;
	pid_t self_pgrp = getpgid(0);
	pid_t pg = getpgid(pid);
	if (pg > 0 && pg != self_pgrp)
		kill(-pg, SIGHUP);
	kill(pid, SIGHUP);
}

static void vte_terminal_watch_subprocess(VteTerminal *terminal, GSubprocess *sub, GPid pid)
{
	VteTerminalPrivate *p = vte_tp(terminal);
	/* Cancel any previous waiter; its callback owns and frees itself. */
	if (p->child_waiter) {
		VteChildWaiter *oldw = p->child_waiter;
		p->child_waiter = NULL;
		if (oldw->cancel)
			g_cancellable_cancel(oldw->cancel);
	}
	if (p->child) {
		g_clear_object(&p->child);
	}
	p->child = sub; /* takes caller's ref */
	p->child_pid = pid;
	p->child_exited_emitted = FALSE;
	p->eof_emitted = FALSE;
	if (!sub)
		return;
	VteChildWaiter *w = g_new0(VteChildWaiter, 1);
	g_weak_ref_init(&w->wterm, terminal);
	w->cancel = g_cancellable_new();
	w->pid = pid;
	p->child_waiter = w;
	g_subprocess_wait_async(sub, w->cancel, child_wait_ready_cb, w);
}

static void child_wait_ready_cb(GObject *source, GAsyncResult *result, gpointer data)
{
	VteChildWaiter *w = data;
	GSubprocess *sub = G_SUBPROCESS(source);
	GError *error = NULL;
	gboolean ok = g_subprocess_wait_finish(sub, result, &error);
	VteTerminal *terminal = g_weak_ref_get(&w->wterm);
	if (terminal) {
		VteTerminalPrivate *p = vte_tp(terminal);
		gboolean is_current = (p->child_waiter == w);
		if (is_current)
			p->child_waiter = NULL;
		if (is_current && ok && !p->disposed) {
			int status = g_subprocess_get_status(sub);
			/* Drain any pending output before detaching the PTY. */
			if (p->pty_fd >= 0) {
				gboolean eof = pty_read_available(terminal, FALSE);
				if (p->disposed) {
					g_clear_error(&error);
					g_object_unref(terminal);
					g_clear_object(&w->cancel);
					g_weak_ref_clear(&w->wterm);
					g_free(w);
					return;
				}
				if (eof)
					pty_emit_eof(terminal);
			}
			if (!p->disposed) {
				pty_stop_watch(p);
				clear_write_buffer(p);
				if (p->pty) {
					g_object_unref(p->pty);
					p->pty = NULL;
				}
				p->pty_fd = -1;
				g_object_notify(G_OBJECT(terminal), "pty");
				GSubprocess *oldchild = p->child;
				p->child = NULL;
				p->child_pid = -1;
				if (!p->child_exited_emitted) {
					p->child_exited_emitted = TRUE;
					g_signal_emit_by_name(terminal, "child-exited", status);
				}
				if (oldchild)
					g_object_unref(oldchild);
			}
		} else if (is_current && !ok) {
			/* Cancelled (dispose/replace) or wait error: keep cleanup
			 * in dispose/finalize; do not emit child-exited. */
		}
		g_object_unref(terminal);
	}
	g_clear_error(&error);
	g_clear_object(&w->cancel);
	g_weak_ref_clear(&w->wterm);
	g_free(w);
}

static gboolean external_child_timer_cb(gpointer data)
{
	VteTerminal *terminal = data;
	VteTerminalPrivate *p = vte_tp(terminal);
	GPid pid = p->external_pid;
	p->reap_timer_id = 0;
	p->external_pid = -1;
	if (pid <= 0 || p->disposed)
		return G_SOURCE_REMOVE;
	int status = 0;
	pid_t r;
	do {
		r = waitpid(pid, &status, WNOHANG);
	} while (r < 0 && errno == EINTR);
	if (r == 0) {
		if (p->disposed)
			return G_SOURCE_REMOVE;
		p->external_pid = pid;
		p->reap_timer_id = g_timeout_add(20, external_child_timer_cb, terminal);
		return G_SOURCE_REMOVE;
	}
	if (r == pid) {
		p->child_exited_emitted = TRUE;
		g_signal_emit_by_name(terminal, "child-exited", status);
	}
	return G_SOURCE_REMOVE;
}

void vte_terminal_watch_child(VteTerminal *terminal, GPid child_pid)
{
	g_return_if_fail(VTE_IS_TERMINAL(terminal));
	if (child_pid <= 0)
		return;
	VteTerminalPrivate *p = vte_tp(terminal);
	if (p->reap_timer_id) {
		g_source_remove(p->reap_timer_id);
		p->reap_timer_id = 0;
	}
	p->external_pid = child_pid;
	p->child_exited_emitted = FALSE;
	p->reap_timer_id = g_timeout_add(20, external_child_timer_cb, terminal);
}

/* ------------------------------------------------------------------ */
/* Clipboard / selection                                              */
/* ------------------------------------------------------------------ */

static long viewport_start_row(const VteTerminalPrivate *p)
{
	return (long)p->history_len - p->scroll_offset;
}

static long total_buffer_rows(const VteTerminalPrivate *p)
{
	return (long)p->history_len + p->rows;
}

/* Map a continuation cell (second half of a wide character) to its base. */
static int selection_base_col(VteTerminalPrivate *p, long row, int col)
{
	int guard = 0;
	while (col > 0 && guard++ < 8) {
		VTermScreenCell cell;
		vte_priv_get_cell(p, row, col, &cell);
		if (cell.chars[0] != 0xffffffffU)
			break;
		col--;
	}
	return col;
}

static int selection_cell_width(VteTerminalPrivate *p, long row, int col)
{
	VTermScreenCell cell;
	vte_priv_get_cell(p, row, col, &cell);
	return cell.width >= 2 ? 2 : 1;
}

static gboolean is_word_cell(VteTerminalPrivate *p, long row, int col)
{
	if (col < 0 || col >= p->cols)
		return FALSE;
	col = selection_base_col(p, row, col);
	VTermScreenCell cell;
	vte_priv_get_cell(p, row, col, &cell);
	gunichar c = cell.chars[0];
	if (c == 0 || c == 0xffffffffU)
		return FALSE;
	if (vte_unichar_isalnum(c))
		return TRUE;
	if (p->word_char_exceptions && *p->word_char_exceptions &&
	    vte_utf8_has_codepoint(p->word_char_exceptions, c))
		return TRUE;
	return FALSE;
}

static void word_bounds_at(VteTerminalPrivate *p, long row, int col, long *start_row,
			   int *start_col, long *end_row, int *end_col)
{
	long total = total_buffer_rows(p);
	if (row < 0)
		row = 0;
	if (row >= total)
		row = total > 0 ? total - 1 : 0;
	if (col < 0)
		col = 0;
	if (col >= p->cols)
		col = p->cols > 0 ? p->cols - 1 : 0;
	col = selection_base_col(p, row, col);
	*start_row = *end_row = row;
	*start_col = *end_col = col;
	if (!is_word_cell(p, row, col)) {
		int w = selection_cell_width(p, row, col);
		*end_col = col + w - 1;
		if (*end_col >= p->cols)
			*end_col = p->cols - 1;
		return;
	}
	/* Expand left, crossing soft wraps. */
	long sr = row;
	int sc = col;
	for (;;) {
		int cand = sc - 1;
		if (cand >= 0) {
			cand = selection_base_col(p, sr, cand);
			if (is_word_cell(p, sr, cand)) {
				sc = cand;
				continue;
			}
			break;
		}
		if (sr > 0 && row_is_continuation(p, sr) && is_word_cell(p, sr - 1, p->cols - 1)) {
			sr--;
			sc = selection_base_col(p, sr, p->cols - 1);
			continue;
		}
		break;
	}
	/* Expand right, crossing soft wraps. */
	long er = row;
	int ec = col;
	for (;;) {
		int width = selection_cell_width(p, er, ec);
		int last = ec + width - 1;
		int cand = last + 1;
		if (cand < p->cols && is_word_cell(p, er, cand)) {
			ec = selection_base_col(p, er, cand);
			continue;
		}
		if (cand >= p->cols && er + 1 < total &&
		    row_is_continuation(p, er + 1) && is_word_cell(p, er + 1, 0)) {
			er++;
			ec = 0;
			continue;
		}
		ec = last;
		break;
	}
	*start_row = sr;
	*start_col = sc;
	*end_row = er;
	*end_col = ec;
}

static void line_bounds_at(VteTerminalPrivate *p, long row, long *start_row, long *end_row)
{
	if (row < 0)
		row = 0;
	if (row > total_buffer_rows(p) - 1)
		row = total_buffer_rows(p) - 1;
	long sr = row, er = row;
	while (sr > 0 && row_is_continuation(p, sr))
		sr--;
	while (er + 1 < total_buffer_rows(p) && row_is_continuation(p, er + 1))
		er++;
	*start_row = sr;
	*end_row = er;
}

/* Recompute the resolved selection span from the raw origin/cursor cells. */
void vte_priv_recompute_selection(VteTerminalPrivate *p, gboolean emit)
{
	gboolean had = p->has_sel;
	long sr, sc, er, ec;
	if (p->sel_mode == 1) {
		long osr, oer, csr, cer;
		int osc, oec, csc, cec;
		word_bounds_at(p, p->sel_anchor_row, (int)p->sel_anchor_col, &osr, &osc, &oer,
			       &oec);
		word_bounds_at(p, p->sel_cursor_row, (int)p->sel_cursor_col, &csr, &csc, &cer,
			       &cec);
		if (p->sel_cursor_row > p->sel_anchor_row ||
		    (p->sel_cursor_row == p->sel_anchor_row &&
		     p->sel_cursor_col >= p->sel_anchor_col)) {
			sr = osr; sc = osc; er = cer; ec = cec;
		} else {
			sr = csr; sc = csc; er = oer; ec = oec;
		}
	} else if (p->sel_mode == 2) {
		long osr, oer, csr, cer;
		line_bounds_at(p, p->sel_anchor_row, &osr, &oer);
		line_bounds_at(p, p->sel_cursor_row, &csr, &cer);
		if (p->sel_cursor_row >= p->sel_anchor_row) {
			sr = osr; sc = 0; er = cer; ec = p->cols > 0 ? p->cols - 1 : 0;
		} else {
			sr = csr; sc = 0; er = oer; ec = p->cols > 0 ? p->cols - 1 : 0;
		}
	} else if (p->sel_block) {
		sr = p->sel_anchor_row < p->sel_cursor_row ? p->sel_anchor_row :
							     p->sel_cursor_row;
		er = p->sel_anchor_row > p->sel_cursor_row ? p->sel_anchor_row :
							     p->sel_cursor_row;
		sc = p->sel_anchor_col < p->sel_cursor_col ? p->sel_anchor_col :
							     p->sel_cursor_col;
		ec = p->sel_anchor_col > p->sel_cursor_col ? p->sel_anchor_col :
							     p->sel_cursor_col;
	} else {
		if (p->sel_anchor_row < p->sel_cursor_row ||
		    (p->sel_anchor_row == p->sel_cursor_row &&
		     p->sel_anchor_col <= p->sel_cursor_col)) {
			sr = p->sel_anchor_row; sc = p->sel_anchor_col;
			er = p->sel_cursor_row; ec = p->sel_cursor_col;
		} else {
			sr = p->sel_cursor_row; sc = p->sel_cursor_col;
			er = p->sel_anchor_row; ec = p->sel_anchor_col;
		}
	}
	long total = total_buffer_rows(p);
	if (sr < 0)
		sr = 0;
	if (er >= total)
		er = total - 1;
	if (sc < 0)
		sc = 0;
	if (ec >= p->cols)
		ec = p->cols > 0 ? p->cols - 1 : 0;
	p->sel_start_row = sr;
	p->sel_start_col = sc;
	p->sel_end_row = er;
	p->sel_end_col = ec;
	gboolean nonempty = total > 0 &&
			    (sr < er || (sr == er && sc <= ec));
	gboolean changed = had != nonempty || nonempty;
	if (nonempty)
		p->has_sel = TRUE;
	else
		p->has_sel = FALSE;
	if (!nonempty && !had)
		return;
	if (emit || changed) {
		vte_priv_queue_redraw(p);
		vte_priv_emit_selection_changed(p);
	}
}

void vte_terminal_select_all(VteTerminal *terminal)
{
	g_return_if_fail(VTE_IS_TERMINAL(terminal));
	VteTerminalPrivate *p = vte_tp(terminal);
	long total = total_buffer_rows(p);
	if (total <= 0 || p->cols <= 0)
		return;
	p->has_sel = TRUE;
	p->selecting = FALSE;
	p->sel_mode = 0;
	p->sel_block = FALSE;
	p->sel_anchor_row = 0;
	p->sel_anchor_col = 0;
	p->sel_cursor_row = total - 1;
	p->sel_cursor_col = p->cols - 1;
	p->sel_start_row = 0;
	p->sel_start_col = 0;
	p->sel_end_row = total - 1;
	p->sel_end_col = p->cols - 1;
	p->selecting_had_delta = TRUE;
	vte_terminal_copy_primary(terminal);
	vte_priv_queue_redraw(p);
	vte_priv_emit_selection_changed(p);
}

void vte_terminal_unselect_all(VteTerminal *terminal)
{
	g_return_if_fail(VTE_IS_TERMINAL(terminal));
	VteTerminalPrivate *p = vte_tp(terminal);
	vte_priv_clear_selection(p);
}

gboolean vte_terminal_get_has_selection(VteTerminal *terminal)
{
	g_return_val_if_fail(VTE_IS_TERMINAL(terminal), FALSE);
	return vte_tp(terminal)->has_sel;
}

/* Forward declaration of the shared text collector (defined below). */
typedef struct {
	VteFormat format;
	gboolean preserve_trailing;
	VteTerminal *terminal;
	VteSelectionFunc is_selected;
	gpointer user_data;
	GArray *attributes;
	GString *out;
	gboolean html_span_open;
	GdkRGBA html_fg;
	GdkRGBA html_bg;
	gboolean html_bold;
	long history_len;
} VteTextCollect;

static gsize append_cell_chars(GString *out, const VTermScreenCell *cell);

static void text_collect_range(VteTerminalPrivate *p, VteTextCollect *c, long start_row,
			       long start_col, long end_row, long end_col);

static char *collect_selected_text(VteTerminal *terminal, VteFormat format, gsize *length)
{
	VteTerminalPrivate *p = vte_tp(terminal);
	if (length)
		*length = 0;
	if (!p->has_sel)
		return NULL;
	VteTextCollect c;
	memset(&c, 0, sizeof(c));
	c.format = format;
	c.preserve_trailing = p->sel_block;
	c.terminal = terminal;
	c.out = g_string_new(NULL);
	c.history_len = (long)p->history_len;
	long end_col = p->sel_end_col + 1;
	if (end_col > p->cols)
		end_col = p->cols;
	if (p->sel_block) {
		for (long row = p->sel_start_row; row <= p->sel_end_row; row++) {
			for (long col = p->sel_start_col; col <= p->sel_end_col; col++) {
				if (col < 0 || col >= p->cols)
					continue;
				VTermScreenCell cell;
				vte_priv_get_cell(p, row, (int)col, &cell);
				if (cell.chars[0] == 0xffffffffU)
					continue;
				if (cell.chars[0] == 0) {
					g_string_append_c(c.out, ' ');
				} else {
					append_cell_chars(c.out, &cell);
				}
			}
			g_string_append_c(c.out, '\n');
		}
	} else {
		text_collect_range(p, &c, p->sel_start_row, p->sel_start_col,
				   p->sel_end_row, end_col);
	}
	char *result;
	if (format == VTE_FORMAT_HTML) {
		GString *html = g_string_new("<pre>");
		g_string_append_len(html, c.out->str, (gssize)c.out->len);
		g_string_append(html, "</pre>");
		g_string_free(c.out, TRUE);
		result = g_string_free(html, FALSE);
	} else {
		result = g_string_free(c.out, FALSE);
	}
	if (length)
		*length = result ? strlen(result) : 0;
	return result;
}

char *vte_terminal_get_text_selected(VteTerminal *terminal, VteFormat format)
{
	return vte_terminal_get_text_selected_full(terminal, format, NULL);
}

char *vte_terminal_get_text_selected_full(VteTerminal *terminal, VteFormat format,
					  gsize *length)
{
	g_return_val_if_fail(VTE_IS_TERMINAL(terminal), NULL);
	if (format != VTE_FORMAT_TEXT && format != VTE_FORMAT_HTML)
		return NULL;
	return collect_selected_text(terminal, format, length);
}

static GdkClipboard *primary_clipboard_for(VteTerminal *terminal)
{
	GdkClipboard *cb = gtk_widget_get_clipboard(GTK_WIDGET(terminal));
	if (!cb)
		return NULL;
	GdkDisplay *display = gdk_clipboard_get_display(cb);
	if (!display)
		return NULL;
	return gdk_display_get_primary_clipboard(display);
}

static void copy_selection_to(VteTerminal *terminal, GdkClipboard *clipboard)
{
	VteTerminalPrivate *p = vte_tp(terminal);
	if (!clipboard || !p->has_sel)
		return;
	char *text = collect_selected_text(terminal, VTE_FORMAT_TEXT, NULL);
	if (!text)
		return;
	gdk_clipboard_set_text(clipboard, text);
	g_free(text);
}

void vte_terminal_copy_clipboard_format(VteTerminal *terminal, VteFormat format)
{
	g_return_if_fail(VTE_IS_TERMINAL(terminal));
	if (format != VTE_FORMAT_TEXT && format != VTE_FORMAT_HTML)
		return;
	VteTerminalPrivate *p = vte_tp(terminal);
	if (!p->has_sel)
		return;
	/* DTK clipboard is text-only; both formats place plain text on it. */
	copy_selection_to(terminal, gtk_widget_get_clipboard(GTK_WIDGET(terminal)));
}

void vte_terminal_paste_clipboard_from_clipboard(VteTerminal *terminal);
void vte_terminal_real_copy_clipboard(VteTerminal *terminal)
{
	vte_terminal_copy_clipboard_format(terminal, VTE_FORMAT_TEXT);
}

void vte_terminal_copy_clipboard(VteTerminal *terminal)
{
	g_return_if_fail(VTE_IS_TERMINAL(terminal));
	VteTerminalPrivate *p = vte_tp(terminal);
	if (!p->suppress_legacy_signals)
		g_signal_emit_by_name(terminal, "copy-clipboard");
}

void vte_terminal_copy_primary(VteTerminal *terminal)
{
	g_return_if_fail(VTE_IS_TERMINAL(terminal));
	VteTerminalPrivate *p = vte_tp(terminal);
	if (!p->has_sel)
		return;
	copy_selection_to(terminal, primary_clipboard_for(terminal));
}

static void paste_from_clipboard(VteTerminal *terminal, GdkClipboard *clipboard)
{
	if (!clipboard)
		return;
	char *text = gdk_clipboard_get_text(clipboard);
	if (text) {
		vte_terminal_paste_text(terminal, text);
		g_free(text);
	}
}

void vte_terminal_paste_text(VteTerminal *terminal, const char *text)
{
	g_return_if_fail(VTE_IS_TERMINAL(terminal));
	if (!text)
		return;
	VteTerminalPrivate *p = vte_tp(terminal);
	if (p->disposed || !p->input_enabled)
		return;
	if (p->scroll_on_keystroke && p->scroll_offset)
		vte_priv_set_scroll_offset(p, 0);
	/* Normalize line endings to CR for terminal input. */
	GString *norm = g_string_new(NULL);
	for (const char *s = text; *s; s++) {
		if (*s == '\r') {
			if (s[1] == '\n')
				s++;
			g_string_append_c(norm, '\r');
		} else if (*s == '\n') {
			g_string_append_c(norm, '\r');
		} else {
			g_string_append_c(norm, *s);
		}
	}
	vterm_keyboard_start_paste(p->vt);
	if (norm->len > 0)
		vte_terminal_feed_child(terminal, norm->str, (gssize)norm->len);
	vterm_keyboard_end_paste(p->vt);
	g_string_free(norm, TRUE);
}

void vte_terminal_real_paste_clipboard(VteTerminal *terminal)
{
	vte_terminal_paste_clipboard_from_clipboard(terminal);
}

void vte_terminal_paste_clipboard_from_clipboard(VteTerminal *terminal)
{
	g_return_if_fail(VTE_IS_TERMINAL(terminal));
	VteTerminalPrivate *p = vte_tp(terminal);
	paste_from_clipboard(terminal, gtk_widget_get_clipboard(GTK_WIDGET(terminal)));
	(void)p;
}

void vte_terminal_paste_clipboard(VteTerminal *terminal)
{
	g_return_if_fail(VTE_IS_TERMINAL(terminal));
	VteTerminalPrivate *p = vte_tp(terminal);
	if (!p->suppress_legacy_signals)
		g_signal_emit_by_name(terminal, "paste-clipboard");
}

void vte_terminal_paste_primary(VteTerminal *terminal)
{
	g_return_if_fail(VTE_IS_TERMINAL(terminal));
	paste_from_clipboard(terminal, primary_clipboard_for(terminal));
}

/* ------------------------------------------------------------------ */
/* Text extraction                                                    */
/* ------------------------------------------------------------------ */

static void html_append_escaped(GString *out, const char *s, gsize len)
{
	for (gsize i = 0; i < len; i++) {
		switch (s[i]) {
		case '&':
			g_string_append(out, "&amp;");
			break;
		case '<':
			g_string_append(out, "&lt;");
			break;
		case '>':
			g_string_append(out, "&gt;");
			break;
		case '"':
			g_string_append(out, "&quot;");
			break;
		default:
			g_string_append_c(out, s[i]);
			break;
		}
	}
}

static void html_close_span(VteTextCollect *c)
{
	if (c->html_span_open) {
		g_string_append(c->out, "</span>");
		c->html_span_open = FALSE;
	}
}

static void html_open_span(VteTextCollect *c, const GdkRGBA *fg, const GdkRGBA *bg,
			   gboolean bold)
{
	html_close_span(c);
	char style[160];
	snprintf(style, sizeof(style),
		 "<span style=\"color:#%02x%02x%02x;background-color:#%02x%02x%02x\">",
		   (unsigned)(fg->red * 255.0f + 0.5f), (unsigned)(fg->green * 255.0f + 0.5f),
		   (unsigned)(fg->blue * 255.0f + 0.5f), (unsigned)(bg->red * 255.0f + 0.5f),
		   (unsigned)(bg->green * 255.0f + 0.5f),
		   (unsigned)(bg->blue * 255.0f + 0.5f));
	if (bold)
		g_string_append(c->out, "<b>");
	g_string_append(c->out, style);
	c->html_span_open = TRUE;
	c->html_fg = *fg;
	c->html_bg = *bg;
	c->html_bold = bold;
}

static void append_attr_bytes(VteTextCollect *c, const VTermScreenCell *cell,
			      const GdkRGBA *fg, const GdkRGBA *bg, gsize count,
			      long row, long col, long rel_row)
{
	if (!c->attributes)
		return;
	VteCharAttributes attr;
	memset(&attr, 0, sizeof(attr));
	attr.row = rel_row;
	attr.column = col;
	attr.fore.red = (guint16)(fg->red * 65535.0f + 0.5f);
	attr.fore.green = (guint16)(fg->green * 65535.0f + 0.5f);
	attr.fore.blue = (guint16)(fg->blue * 65535.0f + 0.5f);
	attr.back.red = (guint16)(bg->red * 65535.0f + 0.5f);
	attr.back.green = (guint16)(bg->green * 65535.0f + 0.5f);
	attr.back.blue = (guint16)(bg->blue * 65535.0f + 0.5f);
	attr.underline = cell->attrs.underline ? 1 : 0;
	attr.strikethrough = cell->attrs.strike ? 1 : 0;
	attr.columns = cell->width >= 2 ? 2 : 1;
	for (gsize i = 0; i < count; i++)
		g_array_append_val(c->attributes, attr);
	(void)row;
}

static gsize append_cell_chars(GString *out, const VTermScreenCell *cell)
{
	gsize before = out->len;
	char buf[8];
	for (int i = 0; i < VTERM_MAX_CHARS_PER_CELL; i++) {
		gunichar c = cell->chars[i];
		if (!c)
			break;
		if (c > 0x10ffff || (c >= 0xd800 && c <= 0xdfff))
			c = '?';
		gsize n = 0;
		if (c < 0x80) {
			buf[n++] = (char)c;
		} else if (c < 0x800) {
			buf[n++] = (char)(0xc0 | (c >> 6));
			buf[n++] = (char)(0x80 | (c & 0x3f));
		} else if (c < 0x10000) {
			buf[n++] = (char)(0xe0 | (c >> 12));
			buf[n++] = (char)(0x80 | ((c >> 6) & 0x3f));
			buf[n++] = (char)(0x80 | (c & 0x3f));
		} else {
			buf[n++] = (char)(0xf0 | (c >> 18));
			buf[n++] = (char)(0x80 | ((c >> 12) & 0x3f));
			buf[n++] = (char)(0x80 | ((c >> 6) & 0x3f));
			buf[n++] = (char)(0x80 | (c & 0x3f));
		}
		g_string_append_len(out, buf, (gssize)n);
	}
	return out->len - before;
}

static void emit_cell_text(VteTerminalPrivate *p, VteTextCollect *c,
			   const VTermScreenCell *cell, long row, long col, long rel_row)
{
	GdkRGBA fg, bg;
	vte_priv_cell_colors(p, cell, FALSE, &fg, &bg);
	gsize added = 0;
	if (cell->chars[0] == 0) {
		if (c->format == VTE_FORMAT_HTML) {
			if (!c->html_span_open || !gdk_rgba_equal(&c->html_fg, &fg) ||
			    !gdk_rgba_equal(&c->html_bg, &bg))
				html_open_span(c, &fg, &bg, FALSE);
			g_string_append_c(c->out, ' ');
		} else {
			g_string_append_c(c->out, ' ');
		}
		added = 1;
	} else if (cell->chars[0] == 0xffffffffU) {
		added = 0;
	} else {
		GString *s = g_string_new(NULL);
		added = append_cell_chars(s, cell);
		if (c->format == VTE_FORMAT_HTML) {
			if (!c->html_span_open || !gdk_rgba_equal(&c->html_fg, &fg) ||
			    !gdk_rgba_equal(&c->html_bg, &bg) ||
			    c->html_bold != (cell->attrs.bold != 0))
				html_open_span(c, &fg, &bg, cell->attrs.bold != 0);
			html_append_escaped(c->out, s->str, s->len);
		} else {
			g_string_append_len(c->out, s->str, (gssize)s->len);
		}
		g_string_free(s, TRUE);
	}
	if (added > 0)
		append_attr_bytes(c, cell, &fg, &bg, added, row, col, rel_row);
}

static void text_collect_range(VteTerminalPrivate *p, VteTextCollect *c, long start_row,
			       long start_col, long end_row, long end_col)
{
	long total_rows = (long)p->history_len + p->rows;
	if (start_row < 0)
		start_row = 0;
	/* end_row is a boundary row: rows before it are scanned in full, and
	 * end_col cells are taken from end_row itself. Clamp an oversized
	 * boundary to total_rows so the last real row stays complete. */
	if (end_row > total_rows)
		end_row = total_rows;
	if (start_row > end_row)
		return;
	if (start_col < 0)
		start_col = 0;
	for (long row = start_row; row <= end_row; row++) {
		long limit;
		if (row >= total_rows)
			limit = 0;
		else
			limit = (row == end_row) ? end_col : p->cols;
		if (limit > p->cols)
			limit = p->cols;
		if (limit < 0)
			limit = 0;
		long col_start = (row == start_row) ? start_col : 0;
		if (col_start < 0)
			col_start = 0;

		/* Compute effective last column for trailing-space trimming. */
		long last_content_col = col_start - 1;
		if (!c->preserve_trailing) {
			for (long col = limit - 1; col >= col_start; col--) {
				VTermScreenCell cell;
				vte_priv_get_cell(p, row, (int)col, &cell);
				gunichar ch = cell.chars[0];
				if (ch != 0 && ch != ' ' && ch != 0xffffffffU) {
					last_content_col = col;
					break;
				}
			}
		} else {
			last_content_col = limit - 1;
		}
		gsize row_start_len = c->out->len;
		long rel_row_screen = row - (long)p->history_len;
		if (c->format == VTE_FORMAT_HTML)
			html_close_span(c);
		for (long col = col_start; col < limit; col++) {
			VTermScreenCell cell;
			vte_priv_get_cell(p, row, (int)col, &cell);
			if (!c->preserve_trailing && col > last_content_col)
				break;
			if (c->is_selected &&
			    !c->is_selected(c->terminal, (glong)col, (glong)rel_row_screen,
					    c->user_data))
				continue;
			if (cell.chars[0] == 0xffffffffU)
				continue;
			emit_cell_text(p, c, &cell, row, col, rel_row_screen);
			if (cell.width >= 2)
				col++;
		}
		if (c->format == VTE_FORMAT_HTML)
			html_close_span(c);
		if (row < end_row && !row_is_continuation(p, row + 1)) {
			/* Do not append newline if the next row has no content
			 * beyond the boundary and is the synthetic end row. */
			g_string_append_c(c->out, '\n');
			if (c->attributes && c->out->len == row_start_len + 1) {
				VteCharAttributes attr;
				memset(&attr, 0, sizeof(attr));
				g_array_append_val(c->attributes, attr);
			}
		}
	}
}

static char *text_format_view(VteTerminal *terminal, VteFormat format, gboolean preserve_trailing,
			      VteSelectionFunc is_selected, gpointer user_data,
			      GArray *attributes, gsize *length)
{
	VteTerminalPrivate *p = vte_tp(terminal);
	if (length)
		*length = 0;
	if (format != VTE_FORMAT_TEXT && format != VTE_FORMAT_HTML)
		return NULL;
	VteTextCollect c;
	memset(&c, 0, sizeof(c));
	c.format = format;
	c.preserve_trailing = preserve_trailing;
	c.terminal = terminal;
	c.is_selected = is_selected;
	c.user_data = user_data;
	c.attributes = attributes;
	c.out = g_string_new(NULL);
	c.history_len = (long)p->history_len;
	long start = viewport_start_row(p);
	long end = start + p->rows;
	text_collect_range(p, &c, start, 0, end, 0);
	char *result;
	if (format == VTE_FORMAT_HTML) {
		GString *html = g_string_new("<pre>");
		g_string_append_len(html, c.out->str, (gssize)c.out->len);
		g_string_append(html, "</pre>");
		g_string_free(c.out, TRUE);
		result = g_string_free(html, FALSE);
	} else {
		result = g_string_free(c.out, FALSE);
	}
	if (length)
		*length = result ? strlen(result) : 0;
	return result;
}

char *vte_terminal_get_text_format(VteTerminal *terminal, VteFormat format)
{
	g_return_val_if_fail(VTE_IS_TERMINAL(terminal), NULL);
	return text_format_view(terminal, format, FALSE, NULL, NULL, NULL, NULL);
}

char *vte_terminal_get_text_range_format(VteTerminal *terminal, VteFormat format,
					 glong start_row, glong start_col, glong end_row,
					 glong end_col, gsize *length)
{
	g_return_val_if_fail(VTE_IS_TERMINAL(terminal), NULL);
	VteTerminalPrivate *p = vte_tp(terminal);
	if (length)
		*length = 0;
	if (format != VTE_FORMAT_TEXT && format != VTE_FORMAT_HTML)
		return NULL;
	VteTextCollect c;
	memset(&c, 0, sizeof(c));
	c.format = format;
	c.preserve_trailing = FALSE;
	c.terminal = terminal;
	c.out = g_string_new(NULL);
	c.history_len = (long)p->history_len;
	text_collect_range(p, &c, start_row, start_col, end_row, end_col);
	char *result;
	if (format == VTE_FORMAT_HTML) {
		GString *html = g_string_new("<pre>");
		g_string_append_len(html, c.out->str, (gssize)c.out->len);
		g_string_append(html, "</pre>");
		g_string_free(c.out, TRUE);
		result = g_string_free(html, FALSE);
	} else {
		result = g_string_free(c.out, FALSE);
	}
	if (length)
		*length = result ? strlen(result) : 0;
	return result;
}

char *vte_terminal_get_text(VteTerminal *terminal, VteSelectionFunc is_selected,
			    gpointer user_data, GArray *attributes)
{
	g_return_val_if_fail(VTE_IS_TERMINAL(terminal), NULL);
	return text_format_view(terminal, VTE_FORMAT_TEXT, FALSE, is_selected, user_data,
				attributes, NULL);
}

char *vte_terminal_get_text_include_trailing_spaces(VteTerminal *terminal,
						    VteSelectionFunc is_selected,
						    gpointer user_data, GArray *attributes)
{
	g_return_val_if_fail(VTE_IS_TERMINAL(terminal), NULL);
	return text_format_view(terminal, VTE_FORMAT_TEXT, TRUE, is_selected, user_data,
				attributes, NULL);
}

char *vte_terminal_get_text_range(VteTerminal *terminal, glong start_row, glong start_col,
				  glong end_row, glong end_col, VteSelectionFunc is_selected,
				  gpointer user_data, GArray *attributes)
{
	g_return_val_if_fail(VTE_IS_TERMINAL(terminal), NULL);
	VteTerminalPrivate *p = vte_tp(terminal);
	VteTextCollect c;
	memset(&c, 0, sizeof(c));
	c.format = VTE_FORMAT_TEXT;
	c.terminal = terminal;
	c.is_selected = is_selected;
	c.user_data = user_data;
	c.attributes = attributes;
	c.out = g_string_new(NULL);
	c.history_len = (long)p->history_len;
	text_collect_range(p, &c, start_row, start_col, end_row, end_col);
	return g_string_free(c.out, FALSE);
}

gboolean vte_terminal_write_contents_sync(VteTerminal *terminal, GOutputStream *stream,
					  VteWriteFlags flags, GCancellable *cancellable,
					  GError **error)
{
	g_return_val_if_fail(VTE_IS_TERMINAL(terminal), FALSE);
	g_return_val_if_fail(G_IS_OUTPUT_STREAM(stream), FALSE);
	(void)flags;
	VteTerminalPrivate *p = vte_tp(terminal);
	VteTextCollect c;
	memset(&c, 0, sizeof(c));
	c.format = VTE_FORMAT_TEXT;
	c.terminal = terminal;
	c.out = g_string_new(NULL);
	c.history_len = (long)p->history_len;
	long total = (long)p->history_len + p->rows;
	text_collect_range(p, &c, 0, 0, total, 0);
	gsize written = 0;
	gboolean ok = g_output_stream_write_all(stream, c.out->str, c.out->len, &written,
						cancellable, error);
	g_string_free(c.out, TRUE);
	return ok;
}

/* ------------------------------------------------------------------ */
/* libvterm callbacks                                                 */
/* ------------------------------------------------------------------ */

static int cb_damage(VTermRect rect, void *user)
{
	(void)rect;
	VteTerminalPrivate *p = vte_tp((VteTerminal *)user);
	vte_priv_queue_redraw(p);
	return 1;
}

static int cb_movecursor(VTermPos pos, VTermPos oldpos, int visible, void *user)
{
	VteTerminal *terminal = user;
	VteTerminalPrivate *p = vte_tp(terminal);
	gboolean changed = pos.row != oldpos.row || pos.col != oldpos.col ||
			   (visible != 0) != p->cursor_visible;
	p->cursor_visible = visible != 0;
	if (changed) {
		if (p->in_feed) {
			p->cursor_moved_pending = TRUE;
		} else {
			vte_priv_queue_redraw(p);
			vte_priv_cursor_moved(p);
		}
	}
	return 1;
}

static void append_fragment(GString *buf, const VTermStringFragment *frag)
{
	if (frag->initial)
		g_string_truncate(buf, 0);
	if (frag->str && frag->len > 0)
		g_string_append_len(buf, frag->str, (gssize)frag->len);
	if (frag->final)
		g_string_set_size(buf, strlen(buf->str));
}

static int cb_settermprop(VTermProp prop, VTermValue *val, void *user)
{
	VteTerminal *terminal = user;
	VteTerminalPrivate *p = vte_tp(terminal);
	switch (prop) {
	case VTERM_PROP_CURSORVISIBLE:
		p->cursor_visible = val->boolean != 0;
		vte_priv_queue_redraw(p);
		break;
	case VTERM_PROP_CURSORBLINK:
		p->vt_cursor_blink = val->boolean != 0;
		vte_priv_queue_redraw(p);
		break;
	case VTERM_PROP_ALTSCREEN:
		p->alt_screen = val->boolean != 0;
		if (p->alt_screen)
			vte_priv_clear_selection(p);
		vte_priv_queue_redraw(p);
		break;
	case VTERM_PROP_CURSORSHAPE:
		p->vt_cursor_shape = (guint32)val->number;
		p->vt_cursor_shape_set = TRUE;
		vte_priv_queue_redraw(p);
		break;
	case VTERM_PROP_MOUSE:
		p->vt_mouse_mode = val->number;
		break;
	case VTERM_PROP_TITLE:
		append_fragment(p->title_frag, &val->string);
		if (val->string.final) {
			vte_terminal_set_title_internal(terminal, p->title_frag->str, TRUE);
			g_string_truncate(p->title_frag, 0);
		}
		break;
	case VTERM_PROP_ICONNAME:
		append_fragment(p->icon_frag, &val->string);
		if (val->string.final) {
			vte_terminal_set_icon_title_internal(terminal, p->icon_frag->str, TRUE);
			g_string_truncate(p->icon_frag, 0);
		}
		break;
	default:
		break;
	}
	(void)terminal;
	return 1;
}

static int cb_bell(void *user)
{
	VteTerminal *terminal = user;
	VteTerminalPrivate *p = vte_tp(terminal);
	if (!p->disposed)
		g_signal_emit_by_name(terminal, "bell");
	return 1;
}

static int cb_resize(int rows, int cols, void *user)
{
	VteTerminal *terminal = user;
	VteTerminalPrivate *p = vte_tp(terminal);
	if (rows < 1)
		rows = 1;
	if (cols < 1)
		cols = 1;
	gboolean changed = rows != p->rows || cols != p->cols;
	p->rows = rows;
	p->cols = cols;
	if (p->scroll_offset > (glong)p->history_len)
		p->scroll_offset = (glong)p->history_len;
	if (changed) {
		/* Selection coordinates depend on the column layout; clear. */
		if (p->has_sel) {
			p->has_sel = FALSE;
			p->selecting = FALSE;
			vte_priv_emit_selection_changed(p);
		}
		p->sel_start_row = p->sel_end_row = 0;
		p->sel_start_col = p->sel_end_col = 0;
		vte_priv_apply_pty_size(p);
		vte_priv_queue_redraw(p);
		g_object_notify(G_OBJECT(terminal), "column-count");
		g_object_notify(G_OBJECT(terminal), "row-count");
	}
	return 1;
}

static int cb_sb_pushline4(int cols, const VTermScreenCell *cells, bool continuation,
			   void *user)
{
	VteTerminal *terminal = user;
	VteTerminalPrivate *p = vte_tp(terminal);
	vte_priv_history_push(p, cols, cells, continuation);
	if (p->scroll_on_output && p->scroll_offset > 0)
		vte_priv_set_scroll_offset(p, 0);
	return 1;
}

static int cb_sb_pushline(int cols, const VTermScreenCell *cells, void *user)
{
	return cb_sb_pushline4(cols, cells, FALSE, user);
}

static int cb_sb_popline(int cols, VTermScreenCell *cells, void *user)
{
	VteTerminal *terminal = user;
	VteTerminalPrivate *p = vte_tp(terminal);
	return vte_priv_history_pop(p, cols, cells) ? 1 : 0;
}

static int cb_sb_clear(void *user)
{
	VteTerminal *terminal = user;
	VteTerminalPrivate *p = vte_tp(terminal);
	gboolean had_selection = p->has_sel;
	vte_priv_history_clear(p);
	vte_priv_sixel_clear(p);
	if (had_selection)
		vte_priv_emit_selection_changed(p);
	vte_priv_queue_redraw(p);
	return 1;
}

void vte_priv_clear_hyperlinks(VteTerminalPrivate *p)
{
	if (!p || !p->hyperlinks)
		return;
	for (guint i = 0; i < p->hyperlinks->len; i++) {
		VteHyperlinkSpan *s = g_ptr_array_index(p->hyperlinks, i);
		g_free(s->uri);
		g_free(s);
	}
	g_ptr_array_set_size(p->hyperlinks, 0);
	if (p->osc8_active) {
		p->osc8_active = FALSE;
		g_clear_pointer(&p->osc8_uri, g_free);
	}
}

static void hyperlinks_shift(VteTerminalPrivate *p, long drop)
{
	if (!p || !p->hyperlinks || drop == 0)
		return;
	for (guint i = 0; i < p->hyperlinks->len;) {
		VteHyperlinkSpan *s = g_ptr_array_index(p->hyperlinks, i);
		s->start_row -= drop;
		s->end_row -= drop;
		if (s->end_row < 0) {
			g_free(s->uri);
			g_free(s);
			g_ptr_array_remove_index(p->hyperlinks, i);
			continue;
		}
		if (s->start_row < 0) {
			s->start_row = 0;
			s->start_col = 0;
		}
		i++;
	}
	if (p->osc8_active) {
		p->osc8_start_row -= drop;
		if (p->osc8_start_row < 0) {
			p->osc8_start_row = 0;
			p->osc8_start_col = 0;
		}
	}
}

static void osc8_close_active(VteTerminalPrivate *p)
{
	if (!p->osc8_active)
		return;
	if (p->osc8_uri && *p->osc8_uri && p->hyperlinks) {
		VTermPos pos = { 0, 0 };
		if (p->state)
			vterm_state_get_cursorpos(p->state, &pos);
		long er = (long)p->history_len + pos.row;
		int ec = pos.col - 1;
		if (ec < 0) {
			if (pos.row > 0) {
				er--;
				ec = p->cols > 0 ? p->cols - 1 : 0;
			} else {
				er = p->osc8_start_row;
				ec = p->osc8_start_col;
			}
		}
		if (er < p->osc8_start_row ||
		    (er == p->osc8_start_row && ec < p->osc8_start_col)) {
			er = p->osc8_start_row;
			ec = p->osc8_start_col;
		}
		VteHyperlinkSpan *span = g_new0(VteHyperlinkSpan, 1);
		span->start_row = p->osc8_start_row;
		span->start_col = p->osc8_start_col;
		span->end_row = er;
		span->end_col = ec;
		span->uri = g_strdup(p->osc8_uri);
		g_ptr_array_add(p->hyperlinks, span);
	}
	p->osc8_active = FALSE;
	g_clear_pointer(&p->osc8_uri, g_free);
}

static void osc8_handle(VteTerminalPrivate *p, const char *content)
{
	/* Payload is "params;uri". */
	osc8_close_active(p);
	if (!p->allow_hyperlink || !content)
		return;
	const char *semi = strchr(content, ';');
	const char *uri = semi ? semi + 1 : content;
	if (!uri || !*uri)
		return;
	VTermPos pos = { 0, 0 };
	if (p->state)
		vterm_state_get_cursorpos(p->state, &pos);
	p->osc8_active = TRUE;
	p->osc8_uri = g_strdup(uri);
	p->osc8_start_row = (long)p->history_len + pos.row;
	p->osc8_start_col = pos.col;
}

char *vte_priv_check_hyperlink_at(VteTerminalPrivate *p, long crow, int col)
{
	if (!p || !p->allow_hyperlink || !p->hyperlinks)
		return NULL;
	if (p->osc8_active)
		osc8_close_active(p);
	if (col >= 0 && col < p->cols)
		col = selection_base_col(p, crow, col);
	for (guint i = 0; i < p->hyperlinks->len; i++) {
		VteHyperlinkSpan *s = g_ptr_array_index(p->hyperlinks, i);
		if (crow < s->start_row || crow > s->end_row)
			continue;
		if (crow == s->start_row && col < s->start_col)
			continue;
		if (crow == s->end_row && col > s->end_col)
			continue;
		return g_strdup(s->uri);
	}
	return NULL;
}

static int cb_selection_set(VTermSelectionMask mask, VTermStringFragment frag, void *user)
{
	VteTerminal *terminal = VTE_TERMINAL(user);
	VteTerminalPrivate *p = vte_tp(terminal);
	if (!p->osc52_buf)
		return 1;
	if (frag.initial) {
		g_string_truncate(p->osc52_buf, 0);
		p->osc52_mask = mask;
		p->osc52_valid = TRUE;
	}
	if (!frag.str && frag.len == 0 && frag.initial && frag.final) {
		/* Invalid base64 or unsupported sequence. */
		p->osc52_valid = FALSE;
		return 1;
	}
	if (frag.str && frag.len > 0)
		g_string_append_len(p->osc52_buf, frag.str, (gssize)frag.len);
	if (frag.final && p->osc52_valid) {
		GdkClipboard *cb = gtk_widget_get_clipboard(GTK_WIDGET(terminal));
		if (mask & VTERM_SELECTION_PRIMARY)
			cb = primary_clipboard_for(terminal);
		if (cb && p->osc52_buf->len > 0)
			gdk_clipboard_set_text(cb, p->osc52_buf->str);
	}
	return 1;
}

static int cb_selection_query(VTermSelectionMask mask, void *user)
{
	VteTerminal *terminal = VTE_TERMINAL(user);
	VteTerminalPrivate *p = vte_tp(terminal);
	GdkClipboard *cb = gtk_widget_get_clipboard(GTK_WIDGET(terminal));
	if (mask & VTERM_SELECTION_PRIMARY)
		cb = primary_clipboard_for(terminal);
	if (!cb)
		return 0;
	char *text = gdk_clipboard_get_text(cb);
	if (!text)
		return 0;
	VTermStringFragment frag = {
		.str = text,
		.len = strlen(text),
		.initial = true,
		.final = true,
	};
	vterm_state_send_selection(p->state, mask, frag);
	g_free(text);
	return 1;
}

static int cb_selection_set(VTermSelectionMask mask, VTermStringFragment frag, void *user);
static int cb_selection_query(VTermSelectionMask mask, void *user);

static int cb_osc_fallback(int command, VTermStringFragment frag, void *user)
{
	VteTerminal *terminal = user;
	VteTerminalPrivate *p = vte_tp(terminal);
	if (p->osc_buf == NULL)
		p->osc_buf = g_string_new(NULL);
	if (frag.initial) {
		g_string_truncate(p->osc_buf, 0);
		p->osc_cmd = command;
		p->osc_active = TRUE;
	}
	if (frag.str && frag.len > 0)
		g_string_append_len(p->osc_buf, frag.str, (gssize)frag.len);
	if (!frag.final)
		return 1;
	p->osc_active = FALSE;
	if (!p->osc_buf->str)
		return 1;
	switch (command) {
	case 7: /* OSC 7: current working directory URI */
		vte_terminal_set_uri_internal(terminal, TRUE, p->osc_buf->str, TRUE);
		break;
	case 6: /* OSC 6: current file URI */
		vte_terminal_set_uri_internal(terminal, FALSE, p->osc_buf->str, TRUE);
		break;
	case 8: /* OSC 8: hyperlink */
		osc8_handle(p, p->osc_buf->str);
		break;
	default:
		break;
	}
	return 1;
}

static int cb_csi_fallback(const char *leader, const long args[], int argcount,
			   const char *intermed, char command, void *user)
{
	(void)leader;
	(void)args;
	(void)argcount;
	(void)intermed;
	(void)command;
	(void)user;
	return 0;
}

static VTermScreenCallbacks screen_callbacks = {
	.damage = cb_damage,
	.moverect = NULL,
	.movecursor = cb_movecursor,
	.settermprop = cb_settermprop,
	.bell = cb_bell,
	.resize = cb_resize,
	.sb_pushline = cb_sb_pushline,
	.sb_popline = cb_sb_popline,
	.sb_clear = cb_sb_clear,
	.sb_pushline4 = cb_sb_pushline4,
};

static VTermStateFallbacks state_fallbacks = {
	.control = NULL,
	.csi = cb_csi_fallback,
	.osc = cb_osc_fallback,
	.dcs = NULL,
	.apc = NULL,
	.pm = NULL,
	.sos = NULL,
};

static void cb_output(const char *s, size_t len, void *user)
{
	VteTerminal *terminal = user;
	VteTerminalPrivate *p = vte_tp(terminal);
	if (p->disposed || len == 0)
		return;
	vte_terminal_feed_child(terminal, s, (gssize)len);
}

/* ------------------------------------------------------------------ */
/* PTY write path                                                     */
/* ------------------------------------------------------------------ */

static void feed_child_bytes(VteTerminal *terminal, const char *data, gsize len)
{
	VteTerminalPrivate *p = vte_tp(terminal);
	if (p->disposed || len == 0 || p->pty_fd < 0)
		return;
	if (p->write_len == p->write_off)
		clear_write_buffer(p);
	do {
		ssize_t n = write(p->pty_fd, data, len);
		if (n > 0) {
			data += n;
			len -= (gsize)n;
			continue;
		}
		if (n < 0 && errno == EINTR)
			continue;
		if (n < 0 && (errno == EAGAIN || errno == EWOULDBLOCK))
			break;
		/* Write error: drop incoming bytes (child gone). */
		return;
	} while (len > 0);
	if (len == 0)
		return;
	/* Queue remaining bytes for G_IO_OUT. */
	if (p->write_len + len > p->write_cap) {
		gsize new_cap = p->write_cap ? p->write_cap : 256;
		while (new_cap < p->write_len + len)
			new_cap *= 2;
		p->write_buf = g_realloc(p->write_buf, new_cap);
		p->write_cap = new_cap;
	}
	memcpy(p->write_buf + p->write_len, data, len);
	p->write_len += len;
	pty_update_write_events(p);
}

void vte_terminal_feed_child(VteTerminal *terminal, const char *text, gssize length)
{
	g_return_if_fail(VTE_IS_TERMINAL(terminal));
	if (!text)
		return;
	if (length < 0)
		length = (gssize)strlen(text);
	if (length == 0)
		return;
	if (length > 0)
		feed_child_bytes(terminal, text, (gsize)length);
}

void vte_terminal_feed_child_binary(VteTerminal *terminal, const guint8 *data, gsize length)
{
	g_return_if_fail(VTE_IS_TERMINAL(terminal));
	if (!data || length == 0)
		return;
	feed_child_bytes(terminal, (const char *)data, length);
}

void vte_terminal_feed(VteTerminal *terminal, const char *data, gssize length)
{
	g_return_if_fail(VTE_IS_TERMINAL(terminal));
	if (length == 0 || !data)
		return;
	if (length < 0)
		length = (gssize)strlen(data);
	if (length <= 0)
		return;
	VteTerminalPrivate *p = vte_tp(terminal);
	if (p->disposed)
		return;
	DTK_PROFILER_COUNTER_ENSURE(dtk_vte_feed_calls_counter, "VTE", "feed_calls",
				    "cumulative VTE feed calls");
	DTK_PROFILER_COUNTER_ENSURE(dtk_vte_feed_bytes_counter, "VTE", "feed_bytes",
				    "cumulative VTE fed bytes");
	DTK_PROFILER_COUNTER_ADD(dtk_vte_feed_calls_counter, 1);
	DTK_PROFILER_COUNTER_ADD(dtk_vte_feed_bytes_counter, (int64_t)length);
	DTK_PROFILER_SCOPE_DECL(feed_scope) = { 0 };
	DTK_PROFILER_SCOPE_BEGINF(feed_scope, "VTE", "feed",
				  "bytes=%" G_GSSIZE_FORMAT, length);
	g_object_ref(terminal);
	gboolean was_feeding = p->in_feed;
	p->in_feed = TRUE;
	vte_priv_feed_input(terminal, data, (gsize)length);
	if (!p->disposed)
		vterm_screen_flush_damage(p->screen);
	if (!was_feeding)
		p->in_feed = FALSE;
	if (!p->disposed) {
		if (!was_feeding && p->cursor_moved_pending) {
			p->cursor_moved_pending = FALSE;
			vte_priv_cursor_moved(p);
		}
		if (p->scroll_on_output && p->scroll_offset > 0)
			vte_priv_set_scroll_offset(p, 0);
		if (!p->disposed && !was_feeding) {
			vte_priv_queue_redraw(p);
			if (!p->suppress_legacy_signals)
				g_signal_emit_by_name(terminal, "contents-changed");
		}
	}
	DTK_PROFILER_SCOPE_END(feed_scope);
	g_object_unref(terminal);
}

/* ------------------------------------------------------------------ */
/* Input handling                                                     */
/* ------------------------------------------------------------------ */

/* DTK's GtkWindow key dispatch invokes a per-widget handler stored in the
 * "dtk-widget-key-handler" qdata slot (see src/gtk/gtk-keyboard.c).
 * The libvte API has no event-controller hook, so the widget registers in
 * that slot using the same two-field layout. */
typedef struct {
	gboolean (*handler)(GtkWidget *widget, GdkEvent *event, gpointer data);
	gpointer data;
} VteKeyHandlerSlot;

static gboolean terminal_key_handler(GtkWidget *widget, GdkEvent *event, gpointer data);

static void install_key_handler(VteTerminal *terminal)
{
	VteKeyHandlerSlot *slot = g_new0(VteKeyHandlerSlot, 1);
	slot->handler = terminal_key_handler;
	slot->data = terminal;
	g_object_set_qdata_full(G_OBJECT(terminal),
				g_quark_from_static_string("dtk-widget-key-handler"), slot,
				g_free);
}

static VTermModifier key_event_modifiers(GdkEvent *event)
{
	GdkModifierType state = gdk_event_get_modifier_state(event);
	VTermModifier mod = VTERM_MOD_NONE;
	if (state & GDK_SHIFT_MASK)
		mod |= VTERM_MOD_SHIFT;
	if (state & GDK_ALT_MASK)
		mod |= VTERM_MOD_ALT;
	if (state & GDK_CONTROL_MASK)
		mod |= VTERM_MOD_CTRL;
	return mod;
}

static VTermKey map_gdk_key(guint keyval)
{
	switch (keyval) {
	case GDK_KEY_Return:
	case GDK_KEY_KP_Enter:
		return VTERM_KEY_ENTER;
	case GDK_KEY_Tab:
	case GDK_KEY_ISO_Left_Tab:
	case GDK_KEY_KP_Tab:
		return VTERM_KEY_TAB;
	case GDK_KEY_BackSpace:
		return VTERM_KEY_BACKSPACE;
	case GDK_KEY_Escape:
		return VTERM_KEY_ESCAPE;
	case GDK_KEY_Up:
	case GDK_KEY_KP_Up:
		return VTERM_KEY_UP;
	case GDK_KEY_Down:
	case GDK_KEY_KP_Down:
		return VTERM_KEY_DOWN;
	case GDK_KEY_Left:
	case GDK_KEY_KP_Left:
		return VTERM_KEY_LEFT;
	case GDK_KEY_Right:
	case GDK_KEY_KP_Right:
		return VTERM_KEY_RIGHT;
	case GDK_KEY_Insert:
	case GDK_KEY_KP_Insert:
		return VTERM_KEY_INS;
	case GDK_KEY_Delete:
	case GDK_KEY_KP_Delete:
		return VTERM_KEY_DEL;
	case GDK_KEY_Home:
	case GDK_KEY_KP_Home:
		return VTERM_KEY_HOME;
	case GDK_KEY_End:
	case GDK_KEY_KP_End:
		return VTERM_KEY_END;
	case GDK_KEY_Page_Up:
	case GDK_KEY_KP_Page_Up:
		return VTERM_KEY_PAGEUP;
	case GDK_KEY_Page_Down:
	case GDK_KEY_KP_Page_Down:
		return VTERM_KEY_PAGEDOWN;
	case GDK_KEY_F1:
		return VTERM_KEY_FUNCTION(1);
	case GDK_KEY_F2:
		return VTERM_KEY_FUNCTION(2);
	case GDK_KEY_F3:
		return VTERM_KEY_FUNCTION(3);
	case GDK_KEY_F4:
		return VTERM_KEY_FUNCTION(4);
	case GDK_KEY_F5:
		return VTERM_KEY_FUNCTION(5);
	case GDK_KEY_F6:
		return VTERM_KEY_FUNCTION(6);
	case GDK_KEY_F7:
		return VTERM_KEY_FUNCTION(7);
	case GDK_KEY_F8:
		return VTERM_KEY_FUNCTION(8);
	case GDK_KEY_F9:
		return VTERM_KEY_FUNCTION(9);
	case GDK_KEY_F10:
		return VTERM_KEY_FUNCTION(10);
	case GDK_KEY_F11:
		return VTERM_KEY_FUNCTION(11);
	case GDK_KEY_F12:
		return VTERM_KEY_FUNCTION(12);
	default:
		return VTERM_KEY_NONE;
	}
}

static gboolean show_context_menu(VteTerminal *terminal, GdkEvent *event, double x, double y,
				  gboolean keyboard);
static void update_hover_state(VteTerminal *terminal, GtkWidget *widget, double x, double y);

static gboolean terminal_key_handler(GtkWidget *widget, GdkEvent *event, gpointer data)
{
	VteTerminal *terminal = VTE_TERMINAL(widget);
	(void)data;
	VteTerminalPrivate *p = vte_tp(terminal);
	if (p->disposed || !event)
		return FALSE;
	if (gdk_event_get_event_type(event) != GDK_KEY_PRESS)
		return FALSE;
	guint keyval = gdk_key_event_get_keyval(event);
	if (!keyval)
		return FALSE;
	VTermModifier mod = key_event_modifiers(event);
	GdkModifierType state = gdk_event_get_modifier_state(event);
	gboolean shift = (state & GDK_SHIFT_MASK) != 0;
	gboolean ctrl = (state & GDK_CONTROL_MASK) != 0;

	/* Context menu via Menu or Shift+F10. */
	if (keyval == GDK_KEY_Menu || (keyval == GDK_KEY_F10 && shift))
		return show_context_menu(terminal, event, -1, -1, TRUE);

	/* Scrollback keybindings (upstream VTE). */
	if (shift && !ctrl) {
		if (keyval == GDK_KEY_Page_Up) {
			glong page = p->rows > 1 ? p->rows - 1 : 1;
			vte_priv_scroll(p, page);
			return TRUE;
		}
		if (keyval == GDK_KEY_Page_Down) {
			glong page = p->rows > 1 ? p->rows - 1 : 1;
			vte_priv_scroll(p, -page);
			return TRUE;
		}
		if (keyval == GDK_KEY_Home) {
			vte_priv_set_scroll_offset(p, (glong)p->history_len);
			return TRUE;
		}
		if (keyval == GDK_KEY_End) {
			vte_priv_set_scroll_offset(p, 0);
			return TRUE;
		}
	}
	if (ctrl && shift && keyval == GDK_KEY_Up) {
		vte_priv_scroll(p, 1);
		return TRUE;
	}
	if (ctrl && shift && keyval == GDK_KEY_Down) {
		vte_priv_scroll(p, -1);
		return TRUE;
	}
	/* Keypad plus/minus adjust font size like xterm (dispatch to subclass). */
	if ((shift || ctrl) &&
	    (keyval == GDK_KEY_KP_Add || keyval == GDK_KEY_KP_Subtract ||
	     keyval == GDK_KEY_plus || keyval == GDK_KEY_minus ||
	     keyval == GDK_KEY_equal)) {
		if (keyval == GDK_KEY_KP_Subtract || keyval == GDK_KEY_minus) {
			if (!p->suppress_legacy_signals)
				g_signal_emit_by_name(terminal, "decrease-font-size");
		} else {
			if (!p->suppress_legacy_signals)
				g_signal_emit_by_name(terminal, "increase-font-size");
		}
		return TRUE;
	}
	/* Clipboard shortcuts: Insert family (upstream) and Ctrl+Shift+C/V
	 * (DTK convenience; Console's own shortcut controller intercepts first). */
	if (ctrl && !shift && (keyval == GDK_KEY_Insert || keyval == GDK_KEY_KP_Insert)) {
		if (!p->suppress_legacy_signals)
			g_signal_emit_by_name(terminal, "copy-clipboard");
		return TRUE;
	}
	if (shift && ctrl && (keyval == GDK_KEY_Insert || keyval == GDK_KEY_KP_Insert)) {
		if (!p->suppress_legacy_signals)
			g_signal_emit_by_name(terminal, "paste-clipboard");
		return TRUE;
	}
	if (shift && !ctrl && (keyval == GDK_KEY_Insert || keyval == GDK_KEY_KP_Insert)) {
		vte_terminal_paste_primary(terminal);
		return TRUE;
	}
	if (ctrl && shift && (keyval == GDK_KEY_c || keyval == GDK_KEY_C)) {
		if (!p->suppress_legacy_signals)
			g_signal_emit_by_name(terminal, "copy-clipboard");
		return TRUE;
	}
	if (ctrl && shift && (keyval == GDK_KEY_v || keyval == GDK_KEY_V)) {
		if (!p->suppress_legacy_signals)
			g_signal_emit_by_name(terminal, "paste-clipboard");
		return TRUE;
	}
	if (ctrl && shift && (keyval == GDK_KEY_a || keyval == GDK_KEY_A)) {
		vte_terminal_select_all(terminal);
		return TRUE;
	}
	if (!p->input_enabled)
		return FALSE;
	if (p->scroll_on_keystroke && p->scroll_offset)
		vte_priv_set_scroll_offset(p, 0);

	if (keyval == GDK_KEY_ISO_Left_Tab)
		mod |= VTERM_MOD_SHIFT;

	/* Backspace/Delete bindings. */
	if (keyval == GDK_KEY_BackSpace) {
		if (p->backspace_binding == VTE_ERASE_AUTO) {
			/* AUTO behaves like TTY erase char when known. */
			int erase = 0x7f;
			if (p->pty && p->pty_fd >= 0) {
				struct termios tio;
				if (tcgetattr(p->pty_fd, &tio) == 0)
					erase = tio.c_cc[VERASE];
			}
			if (ctrl)
				erase = erase == 0x7f ? 0x08 : 0x7f;
			char c = (char)erase;
			feed_child_bytes(terminal, &c, 1);
			return TRUE;
		}
		if (p->backspace_binding == VTE_ERASE_ASCII_BACKSPACE) {
			feed_child_bytes(terminal, "\x08", 1);
			return TRUE;
		}
		if (p->backspace_binding == VTE_ERASE_ASCII_DELETE) {
			feed_child_bytes(terminal, "\x7f", 1);
			return TRUE;
		}
		if (p->backspace_binding == VTE_ERASE_DELETE_SEQUENCE) {
			feed_child_bytes(terminal, "\x1b[3~", 4);
			return TRUE;
		}
		if (p->backspace_binding == VTE_ERASE_TTY) {
			int erase = 0x7f;
			if (p->pty && p->pty_fd >= 0) {
				struct termios tio;
				if (tcgetattr(p->pty_fd, &tio) == 0)
					erase = tio.c_cc[VERASE];
			}
			char c = (char)erase;
			feed_child_bytes(terminal, &c, 1);
			return TRUE;
		}
	}
	if (keyval == GDK_KEY_Delete && p->delete_binding != VTE_ERASE_AUTO) {
		if (p->delete_binding == VTE_ERASE_ASCII_BACKSPACE) {
			feed_child_bytes(terminal, "\x08", 1);
			return TRUE;
		}
		if (p->delete_binding == VTE_ERASE_ASCII_DELETE) {
			feed_child_bytes(terminal, "\x7f", 1);
			return TRUE;
		}
	}

	VTermKey key = map_gdk_key(keyval);
	if (key != VTERM_KEY_NONE) {
		vterm_keyboard_key(p->vt, key, mod);
		return TRUE;
	}

	guint32 unicode = gdk_key_event_get_unicode(event);
	if (unicode == 0) {
		if (keyval >= 0x20 && keyval <= 0x10ffff && keyval < 0xff00)
			unicode = keyval;
	}
	if (unicode != 0) {
		gunichar c = (gunichar)unicode;
		if ((mod & VTERM_MOD_CTRL) && c >= 'A' && c <= 'Z')
			c = (gunichar)(c - 'A' + 'a');
		/* GDK may already translate Ctrl+key into a C0 control byte;
		 * emit it literally instead of letting libvterm wrap it in CSI u. */
		if ((mod & VTERM_MOD_CTRL) && (c < 0x20 || c == 0x7f))
			mod &= ~(VTERM_MOD_CTRL | VTERM_MOD_SHIFT);
		vterm_keyboard_unichar(p->vt, (uint32_t)c, mod);
		return TRUE;
	}
	return FALSE;
}

/* ---- pointer selection / mouse reporting ---- */

static void grid_origin(VteTerminalPrivate *p, int *ox, int *oy)
{
	int width = gtk_widget_get_width(GTK_WIDGET(p->term));
	int height = gtk_widget_get_height(GTK_WIDGET(p->term));
	int grid_w = p->cols * p->cell_w;
	int grid_h = p->rows * p->cell_h;
	int inner_w = width - 2 * p->padding;
	int inner_h = height - 2 * p->padding;
	int x0 = p->padding, y0 = p->padding;
	if (inner_w > grid_w) {
		int slack = inner_w - grid_w;
		if (p->xalign == VTE_ALIGN_CENTER)
			x0 += slack / 2;
		else if (p->xalign == VTE_ALIGN_END)
			x0 += slack;
	}
	if (inner_h > grid_h) {
		int slack = inner_h - grid_h;
		if (p->yalign == VTE_ALIGN_CENTER)
			y0 += slack / 2;
		else if (p->yalign == VTE_ALIGN_END)
			y0 += slack;
	}
	*ox = x0;
	*oy = y0;
}

static gboolean widget_to_cell(VteTerminalPrivate *p, double x, double y, int *out_col,
			       int *out_row)
{
	int ox = 0, oy = 0;
	grid_origin(p, &ox, &oy);
	double fx = (x - ox) / (double)p->cell_w;
	double fy = (y - oy) / (double)p->cell_h;
	if (fx < 0 || fy < 0 || fx >= p->cols || fy >= p->rows)
		return FALSE;
	*out_col = (int)floor(fx);
	*out_row = (int)floor(fy);
	return TRUE;
}

static void widget_to_cell_relaxed(VteTerminalPrivate *p, double x, double y, int *out_col,
				   int *out_row, gboolean *inside, double *out_fy)
{
	int ox = 0, oy = 0;
	grid_origin(p, &ox, &oy);
	double fx = (x - ox) / (double)p->cell_w;
	double fy = (y - oy) / (double)p->cell_h;
	int col = (int)floor(fx);
	int row = (int)floor(fy);
	gboolean in = fx >= 0 && fy >= 0 && fx < p->cols && fy < p->rows;
	if (col < 0)
		col = 0;
	if (col >= p->cols)
		col = p->cols - 1;
	if (row < 0)
		row = 0;
	if (row >= p->rows)
		row = p->rows - 1;
	if (out_col)
		*out_col = col;
	if (out_row)
		*out_row = row;
	if (inside)
		*inside = in;
	if (out_fy)
		*out_fy = fy;
}

static VteMatch *find_match_by_tag(VteTerminalPrivate *p, int tag)
{
	if (!p->matches)
		return NULL;
	for (guint i = 0; i < p->matches->len; i++) {
		VteMatch *m = g_ptr_array_index(p->matches, i);
		if (m->tag == tag)
			return m;
	}
	return NULL;
}

static gboolean autoscroll_timeout_cb(gpointer data)
{
	VteTerminal *terminal = VTE_TERMINAL(data);
	VteTerminalPrivate *p = vte_tp(terminal);
	if (p->disposed || !p->selecting || p->autoscroll_dir == 0 ||
	    gtk_widget_get_parent(GTK_WIDGET(terminal)) == NULL) {
		p->autoscroll_timer_id = 0;
		return G_SOURCE_REMOVE;
	}
	gboolean moved = FALSE;
	if (p->autoscroll_dir < 0 && p->scroll_offset < (glong)p->history_len) {
		vte_priv_scroll(p, 1);
		moved = TRUE;
	} else if (p->autoscroll_dir > 0 && p->scroll_offset > 0) {
		vte_priv_scroll(p, -1);
		moved = TRUE;
	}
	if (moved) {
		int col = 0, row = 0;
		widget_to_cell_relaxed(p, p->pointer_x, p->pointer_y, &col, &row, NULL, NULL);
		p->sel_cursor_row = viewport_start_row(p) + row;
		p->sel_cursor_col = col;
		p->selecting_had_delta = TRUE;
		vte_priv_recompute_selection(p, TRUE);
	} else {
		p->autoscroll_timer_id = 0;
		return G_SOURCE_REMOVE;
	}
	return G_SOURCE_CONTINUE;
}

static void selection_update_autoscroll(VteTerminal *terminal, VteTerminalPrivate *p,
					gboolean inside, double fy)
{
	(void)terminal;
	int dir = 0;
	if (!inside || fy < 0.0) {
		if (fy < 0.0)
			dir = -1;
	}
	if (!inside && fy >= (double)p->rows)
		dir = 1;
	if (fy < 0.0)
		dir = -1;
	else if (fy >= (double)p->rows)
		dir = 1;
	if (dir == 0) {
		if (p->autoscroll_timer_id) {
			g_source_remove(p->autoscroll_timer_id);
			p->autoscroll_timer_id = 0;
		}
		p->autoscroll_dir = 0;
		return;
	}
	p->autoscroll_dir = dir;
	if (!p->autoscroll_timer_id) {
		p->autoscroll_timer_id =
			g_timeout_add(40, autoscroll_timeout_cb, terminal);
	}
}

static void selection_set_cursor_cell(VteTerminal *terminal, VteTerminalPrivate *p,
				      long crow, int col)
{
	(void)terminal;
	if (p->sel_cursor_row == crow && p->sel_cursor_col == col)
		return;
	p->sel_cursor_row = crow;
	p->sel_cursor_col = col;
	p->selecting_had_delta = TRUE;
	vte_priv_recompute_selection(p, TRUE);
}

static gboolean terminal_pointer_press_event(GtkWidget *widget, GdkEvent *event, double x,
					     double y)
{
	VteTerminal *terminal = VTE_TERMINAL(widget);
	VteTerminalPrivate *p = vte_tp(terminal);
	if (p->disposed)
		return FALSE;
	GdkEventType type = event ? gdk_event_get_event_type(event) : GDK_BUTTON_PRESS;
	guint button = event ? gdk_button_event_get_button(event) : GDK_BUTTON_PRIMARY;
	if (type == GDK_TOUCH_BEGIN || button == 0)
		button = GDK_BUTTON_PRIMARY;
	GdkModifierType state = event ? gdk_event_get_modifier_state(event) : 0;
	gboolean shift = (state & GDK_SHIFT_MASK) != 0;
	gboolean ctrl = (state & GDK_CONTROL_MASK) != 0;

	p->pointer_x = x;
	p->pointer_y = y;
	gtk_widget_grab_focus(widget);

	int col = 0, row = 0;
	if (!widget_to_cell(p, x, y, &col, &row)) {
		/* Clicks in the padding/right margin: start selection at nearest
		 * cell if the grid is not filling the widget. */
		if (type != GDK_TOUCH_BEGIN && button != GDK_BUTTON_PRIMARY)
			return FALSE;
		widget_to_cell_relaxed(p, x, y, &col, &row, NULL, NULL);
	}
	long crow = viewport_start_row(p) + row;

	if (p->vt_mouse_mode != VTERM_PROP_MOUSE_NONE) {
		if (button == GDK_BUTTON_PRIMARY && shift) {
			/* Shift overrides mouse tracking for local selection. */
		} else {
			int mb = 1;
			if (button == GDK_BUTTON_MIDDLE)
				mb = 2;
			else if (button == GDK_BUTTON_SECONDARY)
				mb = 3;
			if (button == GDK_BUTTON_PRIMARY || button == GDK_BUTTON_MIDDLE ||
			    button == GDK_BUTTON_SECONDARY) {
				p->mouse_pressed = TRUE;
				p->mouse_row = row;
				p->mouse_col = col;
				vterm_mouse_move(p->vt, row, col, key_event_modifiers(event));
				vterm_mouse_button(p->vt, mb, true, key_event_modifiers(event));
				return TRUE;
			}
		}
	}

	if (button == GDK_BUTTON_MIDDLE) {
		if (shift || p->vt_mouse_mode == VTERM_PROP_MOUSE_NONE) {
			vte_terminal_paste_primary(terminal);
			return TRUE;
		}
		return FALSE;
	}
	if (button == GDK_BUTTON_SECONDARY) {
		if ((state & (GDK_SHIFT_MASK | GDK_CONTROL_MASK | GDK_ALT_MASK)) == 0)
			return show_context_menu(terminal, event, x, y, FALSE);
		return FALSE;
	}
	if (button != GDK_BUTTON_PRIMARY)
		return FALSE;

	gint64 now = g_get_monotonic_time();
	if (p->last_click_time_us && now - p->last_click_time_us < 500000 &&
	    p->last_click_col == col && p->last_click_row == row)
		p->click_count++;
	else
		p->click_count = 1;
	if (p->click_count > 3)
		p->click_count = 1;
	p->last_click_time_us = now;
	p->last_click_col = col;
	p->last_click_row = row;

	/* Stop any leftover autoscroll. */
	if (p->autoscroll_timer_id) {
		g_source_remove(p->autoscroll_timer_id);
		p->autoscroll_timer_id = 0;
	}
	p->autoscroll_dir = 0;

	if (shift && p->has_sel) {
		/* Extend selection from existing endpoint. */
		p->selecting = TRUE;
		p->sel_mode = 0;
		p->sel_block = FALSE;
		if (p->sel_anchor_row < 0 || p->sel_anchor_row > p->sel_cursor_row + p->rows) {
			p->sel_anchor_row = p->sel_start_row;
			p->sel_anchor_col = p->sel_start_col;
		}
		p->sel_cursor_row = crow;
		p->sel_cursor_col = col;
		p->selecting_had_delta = TRUE;
		vte_priv_recompute_selection(p, TRUE);
		return TRUE;
	}

	gboolean had_sel = p->has_sel;
	p->selecting = TRUE;
	p->sel_anchor_row = crow;
	p->sel_anchor_col = col;
	p->sel_cursor_row = crow;
	p->sel_cursor_col = col;
	p->selecting_had_delta = FALSE;
	if (p->click_count >= 3) {
		p->sel_mode = 2;
		p->sel_block = FALSE;
		p->selecting_had_delta = TRUE;
	} else if (p->click_count == 2) {
		p->sel_mode = 1;
		p->sel_block = FALSE;
		p->selecting_had_delta = TRUE;
	} else {
		p->sel_mode = 0;
		p->sel_block = ctrl;
	}
	if (p->click_count >= 2) {
		p->has_sel = TRUE;
		vte_priv_recompute_selection(p, TRUE);
	} else {
		p->has_sel = FALSE;
		if (had_sel) {
			vte_priv_queue_redraw(p);
			vte_priv_emit_selection_changed(p);
		}
	}
	return TRUE;
}

static gboolean terminal_pointer_motion_event(GtkWidget *widget, GdkEvent *event, double x,
					      double y)
{
	VteTerminal *terminal = VTE_TERMINAL(widget);
	VteTerminalPrivate *p = vte_tp(terminal);
	if (p->disposed)
		return FALSE;
	p->pointer_x = x;
	p->pointer_y = y;
	int col = 0, row = 0;
	gboolean inside = FALSE;
	double fy = 0.0;
	widget_to_cell_relaxed(p, x, y, &col, &row, &inside, &fy);
	if (p->vt_mouse_mode != VTERM_PROP_MOUSE_NONE) {
		if (p->mouse_pressed) {
			if (row == p->mouse_row && col == p->mouse_col)
				return TRUE;
			p->mouse_row = row;
			p->mouse_col = col;
			vterm_mouse_move(p->vt, row, col, key_event_modifiers(event));
			if (p->vt_mouse_mode == VTERM_PROP_MOUSE_DRAG)
				vterm_mouse_button(p->vt, 1, true,
						   key_event_modifiers(event));
			return TRUE;
		}
		p->mouse_row = row;
		p->mouse_col = col;
		vterm_mouse_move(p->vt, row, col, key_event_modifiers(event));
		return FALSE;
	}
	if (p->selecting) {
		long crow = viewport_start_row(p) + row;
		selection_set_cursor_cell(terminal, p, crow, col);
		selection_update_autoscroll(terminal, p, inside, fy);
		return TRUE;
	}
	update_hover_state(terminal, widget, x, y);
	return FALSE;
}

static gboolean terminal_pointer_release_event(GtkWidget *widget, GdkEvent *event, double x,
					       double y)
{
	VteTerminal *terminal = VTE_TERMINAL(widget);
	VteTerminalPrivate *p = vte_tp(terminal);
	if (p->disposed)
		return FALSE;
	GdkEventType type = event ? gdk_event_get_event_type(event) : GDK_BUTTON_RELEASE;
	guint button = event ? gdk_button_event_get_button(event) : GDK_BUTTON_PRIMARY;
	if (type == GDK_TOUCH_END || type == GDK_TOUCH_CANCEL || button == 0)
		button = GDK_BUTTON_PRIMARY;
	p->pointer_x = x;
	p->pointer_y = y;

	if (p->autoscroll_timer_id) {
		g_source_remove(p->autoscroll_timer_id);
		p->autoscroll_timer_id = 0;
	}
	p->autoscroll_dir = 0;

	if (p->mouse_pressed && p->vt_mouse_mode != VTERM_PROP_MOUSE_NONE &&
	    button == GDK_BUTTON_PRIMARY) {
		int col = 0, row = 0;
		widget_to_cell_relaxed(p, x, y, &col, &row, NULL, NULL);
		p->mouse_pressed = FALSE;
		p->mouse_row = row;
		p->mouse_col = col;
		vterm_mouse_move(p->vt, row, col, key_event_modifiers(event));
		vterm_mouse_button(p->vt, 1, false, key_event_modifiers(event));
		return TRUE;
	}
	if (p->selecting && button == GDK_BUTTON_PRIMARY) {
		int col = 0, row = 0;
		gboolean inside = FALSE;
		widget_to_cell_relaxed(p, x, y, &col, &row, &inside, NULL);
		if (p->sel_mode != 0 || p->selecting_had_delta || p->has_sel) {
			long crow = viewport_start_row(p) + row;
			if (p->sel_cursor_row != crow || p->sel_cursor_col != col) {
				p->sel_cursor_row = crow;
				p->sel_cursor_col = col;
				p->selecting_had_delta = TRUE;
				vte_priv_recompute_selection(p, FALSE);
			}
		}
		p->selecting = FALSE;
		/* A plain click without drag clears the selection. */
		if (p->sel_mode == 0 && !p->selecting_had_delta) {
			p->has_sel = FALSE;
		}
		if (p->has_sel && p->selecting_had_delta) {
			vte_terminal_copy_primary(terminal);
		}
		vte_priv_queue_redraw(p);
		vte_priv_emit_selection_changed(p);
		return TRUE;
	}
	return FALSE;
}

/* Hover updates (match/hyperlink highlight + pointer cursor). */
static void update_hover_state(VteTerminal *terminal, GtkWidget *widget, double x, double y)
{
	VteTerminalPrivate *p = vte_tp(terminal);
	if (p->disposed)
		return;
	int col = 0, row = 0;
	if (!widget_to_cell(p, x, y, &col, &row)) {
		if (p->hover_match_tag != -1 || p->hover_match_text ||
		    p->hover_match_start_row >= 0) {
			p->hover_match_tag = -1;
			p->hover_match_start_row = p->hover_match_end_row = -1;
			g_clear_pointer(&p->hover_match_text, g_free);
			vte_priv_queue_redraw(p);
		}
		gtk_widget_set_cursor_from_name(widget, "text");
		return;
	}
	long crow = viewport_start_row(p) + row;
	char *text = NULL;
	int tag = -1;
	long sr = -1, er = -1;
	int sc = -1, ec = -1;
	text = vte_priv_check_match_at_internal(p, crow, col, &tag, &sr, &sc, &er, &ec);
	char *hyper = vte_priv_check_hyperlink_at(p, crow, col);
	gboolean changed = g_strcmp0(text, p->hover_match_text) != 0 ||
			   p->hover_match_start_row != sr ||
			   p->hover_match_start_col != sc ||
			   p->hover_match_end_row != er ||
			   p->hover_match_end_col != ec;
	if (changed) {
		g_free(p->hover_match_text);
		p->hover_match_text = text;
		text = NULL;
		p->hover_match_tag = tag;
		p->hover_match_start_row = sr;
		p->hover_match_start_col = sc;
		p->hover_match_end_row = er;
		p->hover_match_end_col = ec;
		vte_priv_queue_redraw(p);
	}
	g_free(text);
	const char *cursor = NULL;
	if (hyper) {
		cursor = "pointer";
	} else if (p->hover_match_tag >= 0) {
		VteMatch *m = find_match_by_tag(p, p->hover_match_tag);
		if (m && m->cursor_name)
			cursor = m->cursor_name;
	}
	g_free(hyper);
	gtk_widget_set_cursor_from_name(widget, cursor ? cursor : "text");
}

static gboolean terminal_pointer_motion(GtkWidget *widget, double x, double y)
{
	VteTerminal *terminal = VTE_TERMINAL(widget);
	VteTerminalPrivate *p = vte_tp(terminal);
	if (p->disposed)
		return FALSE;
	p->pointer_x = x;
	p->pointer_y = y;
	if (p->vt_mouse_mode != VTERM_PROP_MOUSE_NONE) {
		int col = 0, row = 0;
		widget_to_cell_relaxed(p, x, y, &col, &row, NULL, NULL);
		if (p->mouse_pressed) {
			if (col != p->mouse_col || row != p->mouse_row) {
				p->mouse_row = row;
				p->mouse_col = col;
				vterm_mouse_move(p->vt, row, col, VTERM_MOD_NONE);
			}
			return TRUE;
		}
		if (col != p->mouse_col || row != p->mouse_row) {
			p->mouse_col = col;
			p->mouse_row = row;
			vterm_mouse_move(p->vt, row, col, VTERM_MOD_NONE);
		}
		return FALSE;
	}
	if (p->selecting) {
		return TRUE;
	}
	update_hover_state(terminal, widget, x, y);
	return FALSE;
}

static gboolean terminal_scroll_event(GtkWidget *widget, GdkEvent *event, double x, double y)
{
	VteTerminal *terminal = VTE_TERMINAL(widget);
	VteTerminalPrivate *p = vte_tp(terminal);
	if (p->disposed)
		return FALSE;
	double dx = 0.0, dy = 0.0;
	gdk_scroll_event_get_deltas(event, &dx, &dy);
	if (dx == 0.0 && dy == 0.0) {
		GdkScrollDirection dir = gdk_scroll_event_get_direction(event);
		if (dir == GDK_SCROLL_UP)
			dy = -1.0;
		else if (dir == GDK_SCROLL_DOWN)
			dy = 1.0;
		else if (dir == GDK_SCROLL_LEFT)
			dx = -1.0;
		else if (dir == GDK_SCROLL_RIGHT)
			dx = 1.0;
	}
	if (p->vt_mouse_mode != VTERM_PROP_MOUSE_NONE) {
		int col = 0, row = 0;
		widget_to_cell_relaxed(p, x, y, &col, &row, NULL, NULL);
		if (dy != 0.0) {
			int btn = dy < 0.0 ? 4 : 5;
			VTermModifier mod = key_event_modifiers(event);
			vterm_mouse_move(p->vt, row, col, mod);
			vterm_mouse_button(p->vt, btn, true, mod);
			vterm_mouse_button(p->vt, btn, false, mod);
			return TRUE;
		}
		return FALSE;
	}
	if (dy == 0.0)
		return FALSE;
	GdkScrollUnit unit = gdk_scroll_event_get_unit(event);
	long delta = 0;
	if (unit == GDK_SCROLL_UNIT_WHEEL) {
		delta = dy > 0.0 ? -1 : 1;
	} else {
		double px = dy;
		/* Content scroll: wheel down (positive dy) moves toward live screen. */
		long lines = (long)lround(px / (double)(p->cell_h > 0 ? p->cell_h : 1));
		if (lines == 0 && px != 0.0)
			lines = px > 0 ? -1 : 1;
		delta = -lines;
	}
	vte_priv_scroll(p, delta);
	return TRUE;
}

static void default_copy_action(GtkWidget *widget, const char *action_name, GVariant *param)
{
	(void)action_name;
	(void)param;
	vte_terminal_copy_clipboard(VTE_TERMINAL(widget));
}

static void default_paste_action(GtkWidget *widget, const char *action_name, GVariant *param)
{
	(void)action_name;
	(void)param;
	vte_terminal_paste_clipboard(VTE_TERMINAL(widget));
}

static void default_select_all_action(GtkWidget *widget, const char *action_name,
				      GVariant *param)
{
	(void)action_name;
	(void)param;
	vte_terminal_select_all(VTE_TERMINAL(widget));
}

static GMenuModel *default_context_menu_model(void)
{
	static GMenuModel *model;
	if (!model) {
		GMenu *menu = g_menu_new();
		GMenu *sec = g_menu_new();
		g_menu_append(sec, "_Copy", "vte.copy");
		g_menu_append(sec, "_Paste", "vte.paste");
		g_menu_append(sec, "Select _All", "vte.select-all");
		g_menu_append_section(menu, NULL, G_MENU_MODEL(sec));
		g_object_unref(sec);
		model = G_MENU_MODEL(menu);
	}
	return model;
}

static gboolean context_menu_unparent_idle(gpointer data)
{
	GtkWidget *menu = data;
	if (gtk_widget_get_parent(menu))
		gtk_widget_unparent(menu);
	g_object_unref(menu);
	return G_SOURCE_REMOVE;
}

static void context_menu_closed_cb(GtkWidget *menu, gpointer data)
{
	VteTerminalPrivate *p = data;
	if (p && p->active_context_menu == menu)
		p->active_context_menu = NULL;
	/* GTK's popdown emits ::closed before finishing its own state update;
	 * unparent on idle so the popover is not finalized mid-emission. */
	g_idle_add(context_menu_unparent_idle, g_object_ref(menu));
}

static gboolean show_context_menu(VteTerminal *terminal, GdkEvent *event, double x, double y,
				  gboolean keyboard)
{
	VteTerminalPrivate *p = vte_tp(terminal);
	if (p->disposed)
		return FALSE;
	if (p->active_context_menu) {
		GtkWidget *old = p->active_context_menu;
		p->active_context_menu = NULL;
		gtk_widget_unparent(old);
	}
	VteEventContext ctx;
	memset(&ctx, 0, sizeof(ctx));
	ctx.event = event;
	ctx.x = x;
	ctx.y = y;
	ctx.has_coords = !keyboard && x >= 0 && y >= 0;
	if (!p->suppress_legacy_signals)
		g_signal_emit_by_name(terminal, "setup-context-menu", &ctx);
	GtkWidget *menu = NULL;
	if (p->context_menu_model) {
		menu = gtk_popover_menu_new_from_model(p->context_menu_model);
	} else if (p->context_menu) {
		menu = g_object_ref(p->context_menu);
	} else {
		menu = gtk_popover_menu_new_from_model(default_context_menu_model());
	}
	if (!menu)
		return FALSE;
	gtk_widget_add_css_class(menu, "context-menu");
	gtk_widget_set_parent(menu, GTK_WIDGET(terminal));
	p->active_context_menu = menu;
	g_signal_connect(menu, "closed", G_CALLBACK(context_menu_closed_cb), p);
	GtkPopover *pop = GTK_POPOVER(menu);
	gtk_popover_set_autohide(pop, TRUE);
	gtk_popover_set_cascade_popdown(pop, TRUE);
	gtk_popover_set_has_arrow(pop, FALSE);
	if (keyboard) {
		glong ccol = 0, crow = 0;
		VTermPos pos = { 0, 0 };
		if (p->state)
			vterm_state_get_cursorpos(p->state, &pos);
		int ox = 0, oy = 0;
		grid_origin(p, &ox, &oy);
		GdkRectangle rect = { ox + (int)pos.col * p->cell_w,
				      oy + (int)pos.row * p->cell_h, p->cell_w,
				      p->cell_h };
		gtk_popover_set_pointing_to(pop, &rect);
		(void)ccol;
		(void)crow;
	} else {
		GdkRectangle rect = { (int)x, (int)y, 1, 1 };
		gtk_popover_set_pointing_to(pop, &rect);
	}
	gtk_popover_popup(pop);
	return TRUE;
}

/* ------------------------------------------------------------------ */
/* Widget vfuncs                                                      */
/* ------------------------------------------------------------------ */

static void vte_terminal_measure(GtkWidget *widget, GtkOrientation orientation, int for_size,
				 int *minimum, int *natural, int *minimum_baseline,
				 int *natural_baseline)
{
	(void)for_size;
	VteTerminalPrivate *p = vte_tp(VTE_TERMINAL(widget));
	int cell, cells;
	if (orientation == GTK_ORIENTATION_HORIZONTAL) {
		cell = p->cell_w;
		cells = p->cols;
	} else {
		cell = p->cell_h;
		cells = p->rows;
	}
	int pad = 2 * p->padding;
	int nat = cells * cell + pad;
	int min = cell + pad;
	*minimum = min;
	*natural = nat > min ? nat : min;
	if (minimum_baseline)
		*minimum_baseline = -1;
	if (natural_baseline)
		*natural_baseline = -1;
}

static void vte_terminal_size_allocate(GtkWidget *widget, int width, int height, int baseline)
{
	(void)baseline;
	VteTerminalPrivate *p = vte_tp(VTE_TERMINAL(widget));
	int avail_w = width - 2 * p->padding;
	int avail_h = height - 2 * p->padding;
	int cols = avail_w > 0 && p->cell_w > 0 ? avail_w / p->cell_w : 1;
	int rows = avail_h > 0 && p->cell_h > 0 ? avail_h / p->cell_h : 1;
	if (cols < 1)
		cols = 1;
	if (rows < 1)
		rows = 1;
	if (cols > 65535)
		cols = 65535;
	if (rows > 65535)
		rows = 65535;
	if (cols != p->cols || rows != p->rows)
		vte_terminal_set_size(VTE_TERMINAL(widget), cols, rows);
}

static void vte_terminal_snapshot(GtkWidget *widget, GtkSnapshot *snapshot)
{
	vte_priv_snapshot(VTE_TERMINAL(widget), snapshot);
}

/* ------------------------------------------------------------------ */
/* Regex match / search / hyperlink helpers                           */
/* ------------------------------------------------------------------ */

typedef struct {
	long row;
	int col;
	gsize off;
	gsize len;
} VteLineCell;

typedef struct {
	long start_row;
	int start_col;
	long end_row;
	int end_col;
} VteSearchSpan;

/* Build the text of the logical line containing @row (joining soft-wrapped
 * rows). cells receives one entry per rendered cell in reading order with
 * its byte range in text. Trailing spaces are trimmed. Returns next row after
 * the logical line. */
static long build_logical_line(VteTerminalPrivate *p, long row, GString *text, GArray *cells)
{
	g_string_truncate(text, 0);
	g_array_set_size(cells, 0);
	long total = total_buffer_rows(p);
	if (row < 0)
		row = 0;
	long sr = row;
	while (sr > 0 && sr < total && row_is_continuation(p, sr))
		sr--;
	long r = sr;
	while (r < total) {
		for (int c = 0; c < p->cols; c++) {
			VTermScreenCell cell;
			vte_priv_get_cell(p, r, c, &cell);
			if (cell.chars[0] == 0xffffffffU)
				continue;
			gsize off = text->len;
			if (cell.chars[0] == 0) {
				g_string_append_c(text, ' ');
			} else {
				append_cell_chars(text, &cell);
			}
			gsize len = text->len - off;
			if (len > 0) {
				VteLineCell lc = { r, c, off, len };
				g_array_append_val(cells, lc);
			}
		}
		r++;
		if (r >= total || !row_is_continuation(p, r))
			break;
	}
	/* Trim trailing spaces (and any cells that consist only of them). */
	while (text->len > 0 && text->str[text->len - 1] == ' ')
		g_string_truncate(text, text->len - 1);
	while (cells->len > 0) {
		VteLineCell *lc = &g_array_index(cells, VteLineCell, cells->len - 1);
		if (lc->off + lc->len <= text->len)
			break;
		g_array_set_size(cells, cells->len - 1);
	}
	return r > sr ? r : sr + 1;
}

static gboolean cells_lookup_offset(VteTerminalPrivate *p, GArray *cells, long row, int col,
				    gsize *out_off)
{
	if (col < 0 || col >= p->cols)
		return FALSE;
	col = selection_base_col(p, row, col);
	for (guint i = 0; i < cells->len; i++) {
		VteLineCell *lc = &g_array_index(cells, VteLineCell, i);
		if (lc->row == row && lc->col == col) {
			*out_off = lc->off;
			return TRUE;
		}
	}
	return FALSE;
}

static gboolean cells_span_for_offsets(VteTerminalPrivate *p, GArray *cells, gsize so, gsize eo,
				       long *sr, int *sc, long *er, int *ec)
{
	gboolean have_start = FALSE, have_end = FALSE;
	for (guint i = 0; i < cells->len; i++) {
		VteLineCell *lc = &g_array_index(cells, VteLineCell, i);
		if (!have_start && lc->off + lc->len > so) {
			*sr = lc->row;
			*sc = lc->col;
			have_start = TRUE;
		}
		if (lc->off < eo) {
			int width = selection_cell_width(p, lc->row, lc->col);
			*er = lc->row;
			*ec = lc->col + width - 1;
			have_end = TRUE;
		}
	}
	if (!have_start || !have_end)
		return FALSE;
	if (*ec >= p->cols)
		*ec = p->cols > 0 ? p->cols - 1 : 0;
	return TRUE;
}

char *vte_priv_check_match_at_internal(VteTerminalPrivate *p, long crow, int col, int *tag,
				       long *start_row, int *start_col, long *end_row,
				       int *end_col)
{
	if (tag)
		*tag = -1;
	if (start_row)
		*start_row = -1;
	if (!p || !p->matches || p->matches->len == 0 || !p->vt)
		return NULL;
#ifdef HAVE_PCRE2
	long total = total_buffer_rows(p);
	if (crow < 0 || crow >= total || col < 0 || col >= p->cols)
		return NULL;
	GString *text = g_string_new(NULL);
	GArray *cells = g_array_new(FALSE, FALSE, sizeof(VteLineCell));
	build_logical_line(p, crow, text, cells);
	gsize off = 0;
	if (!cells_lookup_offset(p, cells, crow, col, &off)) {
		g_string_free(text, TRUE);
		g_array_free(cells, TRUE);
		return NULL;
	}
	pcre2_match_data *md = pcre2_match_data_create(64, NULL);
	char *result = NULL;
	for (guint mi = 0; mi < p->matches->len && !result; mi++) {
		VteMatch *m = g_ptr_array_index(p->matches, mi);
		if (!m->regex)
			continue;
		pcre2_code *code = vte_regex_get_code(m->regex);
		if (!code)
			continue;
		uint32_t flags = m->flags | PCRE2_NO_UTF_CHECK | PCRE2_NOTEMPTY;
		PCRE2_SIZE pos = 0;
		while (pos < text->len) {
			int r = pcre2_match(code, (PCRE2_SPTR)text->str, text->len, pos, flags,
					    md, NULL);
			if (r < 0)
				break;
			PCRE2_SIZE *ov = pcre2_get_ovector_pointer(md);
			PCRE2_SIZE so = ov[0], eo = ov[1];
			if (so == PCRE2_UNSET || eo == PCRE2_UNSET)
				break;
			if (off >= so && off < eo) {
				long sr = 0, er = 0;
				int sc = col, ec = col;
				if (cells_span_for_offsets(p, cells, so, eo, &sr, &sc, &er,
							   &ec)) {
					result = g_strndup(text->str + so, eo - so);
					if (tag)
						*tag = m->tag;
					if (start_row)
						*start_row = sr;
					if (start_col)
						*start_col = sc;
					if (end_row)
						*end_row = er;
					if (end_col)
						*end_col = ec;
				}
				break;
			}
			if (eo <= pos)
				pos++;
			else
				pos = eo;
		}
	}
	pcre2_match_data_free(md);
	g_string_free(text, TRUE);
	g_array_free(cells, TRUE);
	return result;
#else
	(void)crow;
	(void)col;
	(void)start_row;
	(void)start_col;
	(void)end_row;
	(void)end_col;
	return NULL;
#endif
}

static void collect_search_spans(VteTerminalPrivate *p, GPtrArray *spans)
{
#ifdef HAVE_PCRE2
	if (!p->search_regex || !p->vt)
		return;
	pcre2_code *code = vte_regex_get_code(p->search_regex);
	if (!code)
		return;
	pcre2_match_data *md = pcre2_match_data_create(64, NULL);
	GString *text = g_string_new(NULL);
	GArray *cells = g_array_new(FALSE, FALSE, sizeof(VteLineCell));
	long total = total_buffer_rows(p);
	long row = 0;
	while (row < total) {
		long next_row = build_logical_line(p, row, text, cells);
		PCRE2_SIZE pos = 0;
		while (pos < text->len) {
			int r = pcre2_match(code, (PCRE2_SPTR)text->str, text->len, pos,
					    p->search_flags | PCRE2_NO_UTF_CHECK |
						    PCRE2_NOTEMPTY,
					    md, NULL);
			if (r < 0)
				break;
			PCRE2_SIZE *ov = pcre2_get_ovector_pointer(md);
			PCRE2_SIZE so = ov[0], eo = ov[1];
			if (so == PCRE2_UNSET || eo == PCRE2_UNSET)
				break;
			VteSearchSpan *sp = g_new0(VteSearchSpan, 1);
			if (cells_span_for_offsets(p, cells, so, eo, &sp->start_row,
						   &sp->start_col, &sp->end_row,
						   &sp->end_col))
				g_ptr_array_add(spans, sp);
			else
				g_free(sp);
			if (eo <= pos)
				pos++;
			else
				pos = eo;
		}
		row = next_row > row ? next_row : row + 1;
	}
	g_string_free(text, TRUE);
	g_array_free(cells, TRUE);
	pcre2_match_data_free(md);
#else
	(void)p;
	(void)spans;
#endif
}

static gboolean pos_after(long r1, int c1, long r2, int c2)
{
	return r1 > r2 || (r1 == r2 && c1 > c2);
}

gboolean vte_priv_search_find(VteTerminalPrivate *p, gboolean backward)
{
	if (!p || !p->search_regex)
		return FALSE;
	GPtrArray *spans = g_ptr_array_new_with_free_func(g_free);
	collect_search_spans(p, spans);
	gboolean found = FALSE;
	if (spans->len > 0) {
		VteSearchSpan *chosen = NULL;
		long top = viewport_start_row(p);
		long bottom = top + p->rows;
		if (backward) {
			for (guint i = spans->len; i > 0; i--) {
				VteSearchSpan *sp = g_ptr_array_index(spans, i - 1);
				if (p->has_sel) {
					if (sp->start_row < p->sel_start_row ||
					    (sp->start_row == p->sel_start_row &&
					     sp->start_col < p->sel_start_col)) {
						chosen = sp;
						break;
					}
				} else if (sp->start_row < top) {
					chosen = sp;
					break;
				}
			}
			if (!chosen && p->search_wrap_around)
				chosen = g_ptr_array_index(spans, spans->len - 1);
		} else {
			for (guint i = 0; i < spans->len; i++) {
				VteSearchSpan *sp = g_ptr_array_index(spans, i);
				if (p->has_sel) {
					if (pos_after(sp->start_row, sp->start_col,
						      p->sel_end_row, p->sel_end_col)) {
						chosen = sp;
						break;
					}
				} else if (sp->start_row >= top && sp->start_row < bottom) {
					chosen = sp;
					break;
				}
			}
			if (!chosen && p->search_wrap_around)
				chosen = g_ptr_array_index(spans, 0);
		}
		if (chosen) {
			p->has_sel = TRUE;
			p->selecting = FALSE;
			p->sel_mode = 0;
			p->sel_block = FALSE;
			p->sel_anchor_row = chosen->start_row;
			p->sel_anchor_col = chosen->start_col;
			p->sel_cursor_row = chosen->end_row;
			p->sel_cursor_col = chosen->end_col;
			p->sel_start_row = chosen->start_row;
			p->sel_start_col = chosen->start_col;
			p->sel_end_row = chosen->end_row;
			p->sel_end_col = chosen->end_col;
			p->selecting_had_delta = TRUE;
			long cur_top = viewport_start_row(p);
			if (chosen->start_row < cur_top ||
			    chosen->start_row >= cur_top + p->rows ||
			    chosen->end_row >= cur_top + p->rows) {
				long new_top;
				if (chosen->end_row >= cur_top + p->rows)
					new_top = chosen->end_row - p->rows + 1;
				else
					new_top = chosen->start_row;
				if (new_top < 0)
					new_top = 0;
				if (new_top > (long)p->history_len)
					new_top = (long)p->history_len;
				p->scroll_offset = (long)p->history_len - new_top;
				if (p->scroll_offset < 0)
					p->scroll_offset = 0;
				if (p->scroll_offset > (glong)p->history_len)
					p->scroll_offset = (glong)p->history_len;
			}
			vte_priv_queue_redraw(p);
			vte_priv_emit_selection_changed(p);
			found = TRUE;
		}
	}
	g_ptr_array_free(spans, TRUE);
	if (!found) {
		if (p->has_sel) {
			p->has_sel = FALSE;
			p->selecting = FALSE;
			vte_priv_queue_redraw(p);
			vte_priv_emit_selection_changed(p);
		}
		return FALSE;
	}
	return TRUE;
}

int vte_terminal_match_add_regex(VteTerminal *terminal, VteRegex *regex, guint32 flags)
{
	g_return_val_if_fail(VTE_IS_TERMINAL(terminal), -1);
	g_return_val_if_fail(regex != NULL, -1);
	VteTerminalPrivate *p = vte_tp(terminal);
	if (vte_regex_is_search(regex)) {
		g_warning("vte_terminal_match_add_regex: regex was created for search");
		return -1;
	}
	VteMatch *m = g_new0(VteMatch, 1);
	m->tag = p->next_match_tag++;
	m->regex = vte_regex_ref(regex);
	m->flags = flags;
	g_ptr_array_add(p->matches, m);
	return m->tag;
}

void vte_terminal_match_set_cursor_name(VteTerminal *terminal, int tag, const char *cursor_name)
{
	g_return_if_fail(VTE_IS_TERMINAL(terminal));
	g_return_if_fail(tag >= 0);
	g_return_if_fail(cursor_name != NULL);
	VteTerminalPrivate *p = vte_tp(terminal);
	VteMatch *m = find_match_by_tag(p, tag);
	if (!m)
		return;
	g_free(m->cursor_name);
	m->cursor_name = g_strdup(cursor_name);
}

void vte_terminal_match_remove(VteTerminal *terminal, int tag)
{
	g_return_if_fail(VTE_IS_TERMINAL(terminal));
	VteTerminalPrivate *p = vte_tp(terminal);
	for (guint i = 0; i < p->matches->len; i++) {
		VteMatch *m = g_ptr_array_index(p->matches, i);
		if (m->tag == tag) {
			if (m->regex)
				vte_regex_unref(m->regex);
			g_free(m->cursor_name);
			g_free(m);
			g_ptr_array_remove_index(p->matches, i);
			if (p->hover_match_tag == tag) {
				p->hover_match_tag = -1;
				g_clear_pointer(&p->hover_match_text, g_free);
				p->hover_match_start_row = p->hover_match_end_row = -1;
			}
			return;
		}
	}
}

void vte_terminal_match_remove_all(VteTerminal *terminal)
{
	g_return_if_fail(VTE_IS_TERMINAL(terminal));
	VteTerminalPrivate *p = vte_tp(terminal);
	for (guint i = 0; i < p->matches->len; i++) {
		VteMatch *m = g_ptr_array_index(p->matches, i);
		if (m->regex)
			vte_regex_unref(m->regex);
		g_free(m->cursor_name);
		g_free(m);
	}
	g_ptr_array_set_size(p->matches, 0);
	p->hover_match_tag = -1;
	g_clear_pointer(&p->hover_match_text, g_free);
	p->hover_match_start_row = p->hover_match_end_row = -1;
	vte_priv_queue_redraw(p);
}

char *vte_terminal_check_match_at(VteTerminal *terminal, double x, double y, int *tag)
{
	g_return_val_if_fail(VTE_IS_TERMINAL(terminal), NULL);
	if (tag)
		*tag = -1;
	VteTerminalPrivate *p = vte_tp(terminal);
	int col = 0, row = 0;
	if (!widget_to_cell(p, x, y, &col, &row))
		return NULL;
	long crow = viewport_start_row(p) + row;
	return vte_priv_check_match_at_internal(p, crow, col, tag, NULL, NULL, NULL, NULL);
}

char *vte_terminal_check_hyperlink_at(VteTerminal *terminal, double x, double y)
{
	g_return_val_if_fail(VTE_IS_TERMINAL(terminal), NULL);
	VteTerminalPrivate *p = vte_tp(terminal);
	int col = 0, row = 0;
	if (!widget_to_cell(p, x, y, &col, &row))
		return NULL;
	long crow = viewport_start_row(p) + row;
	return vte_priv_check_hyperlink_at(p, crow, col);
}

void vte_terminal_search_set_regex(VteTerminal *terminal, VteRegex *regex, guint32 flags)
{
	g_return_if_fail(VTE_IS_TERMINAL(terminal));
	VteTerminalPrivate *p = vte_tp(terminal);
	if (regex && !vte_regex_is_search(regex)) {
		g_warning("vte_terminal_search_set_regex: regex was created for matching");
		return;
	}
	if (p->search_regex == regex && p->search_flags == flags)
		return;
	if (p->search_regex)
		vte_regex_unref(p->search_regex);
	p->search_regex = regex ? vte_regex_ref(regex) : NULL;
	p->search_flags = flags;
}

VteRegex *vte_terminal_search_get_regex(VteTerminal *terminal)
{
	g_return_val_if_fail(VTE_IS_TERMINAL(terminal), NULL);
	return vte_tp(terminal)->search_regex;
}

void vte_terminal_search_set_wrap_around(VteTerminal *terminal, gboolean wrap_around)
{
	g_return_if_fail(VTE_IS_TERMINAL(terminal));
	vte_tp(terminal)->search_wrap_around = wrap_around != FALSE;
}

gboolean vte_terminal_search_get_wrap_around(VteTerminal *terminal)
{
	g_return_val_if_fail(VTE_IS_TERMINAL(terminal), FALSE);
	return vte_tp(terminal)->search_wrap_around;
}

gboolean vte_terminal_search_find_previous(VteTerminal *terminal)
{
	g_return_val_if_fail(VTE_IS_TERMINAL(terminal), FALSE);
	return vte_priv_search_find(vte_tp(terminal), TRUE);
}

gboolean vte_terminal_search_find_next(VteTerminal *terminal)
{
	g_return_val_if_fail(VTE_IS_TERMINAL(terminal), FALSE);
	return vte_priv_search_find(vte_tp(terminal), FALSE);
}

/* ------------------------------------------------------------------ */
/* GObject lifecycle                                                  */
/* ------------------------------------------------------------------ */

static void vte_terminal_dispose(GObject *object)
{
	VteTerminal *terminal = VTE_TERMINAL(object);
	VteTerminalPrivate *p = vte_tp(terminal);
	if (!p->disposed) {
		p->disposed = TRUE;
		if (p->autoscroll_timer_id) {
			g_source_remove(p->autoscroll_timer_id);
			p->autoscroll_timer_id = 0;
		}
		if (p->active_context_menu) {
			GtkWidget *menu = p->active_context_menu;
			p->active_context_menu = NULL;
			gtk_widget_unparent(menu);
		}
		vte_priv_stop_blink_timer(p);
		if (p->reap_timer_id) {
			g_source_remove(p->reap_timer_id);
			p->reap_timer_id = 0;
		}
		p->external_pid = -1;
		if (p->child_waiter) {
			VteChildWaiter *w = p->child_waiter;
			p->child_waiter = NULL;
			if (w->cancel)
				g_cancellable_cancel(w->cancel);
		}
		if (p->child && p->child_pid > 0 && !p->child_exited_emitted) {
			GPid pid = p->child_pid;
			kill_child_pid(pid);
		}
		if (p->child)
			g_clear_object(&p->child);
		pty_stop_watch(p);
		clear_write_buffer(p);
		if (p->pty) {
			g_object_unref(p->pty);
			p->pty = NULL;
		}
		p->pty_fd = -1;
	}
	G_OBJECT_CLASS(vte_terminal_parent_class)->dispose(object);
}

static void vte_terminal_finalize(GObject *object)
{
	VteTerminal *terminal = VTE_TERMINAL(object);
	VteTerminalPrivate *p = vte_tp(terminal);
	pty_stop_watch(p);
	if (p->reap_timer_id) {
		g_source_remove(p->reap_timer_id);
		p->reap_timer_id = 0;
	}
	vte_priv_stop_blink_timer(p);
	if (p->child)
		g_clear_object(&p->child);
	if (p->pty) {
		g_object_unref(p->pty);
		p->pty = NULL;
	}
	clear_write_buffer(p);
	vte_priv_history_clear(p);
	if (p->vt) {
		vterm_free(p->vt);
		p->vt = NULL;
		p->state = NULL;
		p->screen = NULL;
	}
	g_free(p->window_title);
	g_free(p->icon_title);
	g_free(p->current_directory_uri);
	g_free(p->current_file_uri);
	g_free(p->word_char_exceptions);
	g_free(p->font_family);
	g_free(p->font_desc_family);
	if (p->osc_buf)
		g_string_free(p->osc_buf, TRUE);
	if (p->title_frag)
		g_string_free(p->title_frag, TRUE);
	if (p->icon_frag)
		g_string_free(p->icon_frag, TRUE);
	g_free(p->row_buf);
	g_free(p->row_cells);
	g_free(p->row_fg);
	g_free(p->row_bg);
	g_free(p->row_flags);
	if (p->context_menu_model)
		g_object_unref(p->context_menu_model);
	if (p->context_menu)
		g_object_unref(p->context_menu);
	if (p->search_regex)
		vte_regex_unref(p->search_regex);
	if (p->matches) {
		for (guint i = 0; i < p->matches->len; i++) {
			VteMatch *m = g_ptr_array_index(p->matches, i);
			if (m->regex)
				vte_regex_unref(m->regex);
			g_free(m->cursor_name);
			g_free(m);
		}
		g_ptr_array_free(p->matches, TRUE);
	}
	if (p->hyperlinks) {
		vte_priv_clear_hyperlinks(p);
		g_ptr_array_free(p->hyperlinks, TRUE);
		p->hyperlinks = NULL;
	}
	g_free(p->hover_match_text);
	g_free(p->osc8_uri);
	g_free(p->selection_buf);
	if (p->osc52_buf)
		g_string_free(p->osc52_buf, TRUE);
	p->selection_buf = NULL;
	p->osc52_buf = NULL;
	vte_priv_clear_hyperlinks(p);
	vte_priv_sixel_free(p);
	vte_priv_free_termprops(p);
	G_OBJECT_CLASS(vte_terminal_parent_class)->finalize(object);
}

static void vte_terminal_set_property(GObject *object, guint prop_id, const GValue *value,
				      GParamSpec *pspec)
{
	VteTerminal *terminal = VTE_TERMINAL(object);
	VteTerminalPrivate *p = vte_tp(terminal);
	switch (prop_id) {
	case PROP_ALLOW_BOLD:
		vte_terminal_set_allow_bold(terminal, g_value_get_boolean(value));
		break;
	case PROP_ALLOW_HYPERLINK:
		vte_terminal_set_allow_hyperlink(terminal, g_value_get_boolean(value));
		break;
	case PROP_AUDIBLE_BELL:
		vte_terminal_set_audible_bell(terminal, g_value_get_boolean(value));
		break;
	case PROP_BACKSPACE_BINDING:
		vte_terminal_set_backspace_binding(terminal,
						   (VteEraseBinding)g_value_get_enum(value));
		break;
	case PROP_BOLD_IS_BRIGHT:
		vte_terminal_set_bold_is_bright(terminal, g_value_get_boolean(value));
		break;
	case PROP_CELL_HEIGHT_SCALE:
		vte_terminal_set_cell_height_scale(terminal, g_value_get_double(value));
		break;
	case PROP_CELL_WIDTH_SCALE:
		vte_terminal_set_cell_width_scale(terminal, g_value_get_double(value));
		break;
	case PROP_CLEAR_BACKGROUND:
		vte_terminal_set_clear_background(terminal, g_value_get_boolean(value));
		break;
	case PROP_CURRENT_DIRECTORY_URI:
		vte_terminal_set_uri_internal(terminal, TRUE, g_value_get_string(value), TRUE);
		break;
	case PROP_CURRENT_FILE_URI:
		vte_terminal_set_uri_internal(terminal, FALSE, g_value_get_string(value), TRUE);
		break;
	case PROP_CURSOR_BLINK_MODE:
		vte_terminal_set_cursor_blink_mode(terminal,
						   (VteCursorBlinkMode)g_value_get_enum(value));
		break;
	case PROP_CURSOR_SHAPE:
		vte_terminal_set_cursor_shape(terminal, (VteCursorShape)g_value_get_enum(value));
		break;
	case PROP_DELETE_BINDING:
		vte_terminal_set_delete_binding(terminal,
						(VteEraseBinding)g_value_get_enum(value));
		break;
	case PROP_ENABLE_A11Y:
		vte_terminal_set_enable_a11y(terminal, g_value_get_boolean(value));
		break;
	case PROP_ENABLE_BIDI:
		vte_terminal_set_enable_bidi(terminal, g_value_get_boolean(value));
		break;
	case PROP_ENABLE_FALLBACK_SCROLLING:
		vte_terminal_set_enable_fallback_scrolling(terminal, g_value_get_boolean(value));
		break;
	case PROP_ENABLE_LEGACY_OSC777:
		vte_terminal_set_enable_legacy_osc777(terminal, g_value_get_boolean(value));
		break;
	case PROP_ENABLE_SHAPING:
		vte_terminal_set_enable_shaping(terminal, g_value_get_boolean(value));
		break;
	case PROP_ENABLE_SIXEL:
		vte_terminal_set_enable_sixel(terminal, g_value_get_boolean(value));
		break;
	case PROP_FONT_DESC:
		vte_terminal_set_font(terminal, (const PangoFontDescription *)g_value_get_pointer(value));
		break;
	case PROP_FONT_FAMILY:
		vte_terminal_set_font_family(terminal, g_value_get_string(value));
		break;
	case PROP_FONT_OPTIONS:
		vte_terminal_set_font_options(terminal,
					      (const cairo_font_options_t *)g_value_get_pointer(value));
		break;
	case PROP_FONT_SCALE:
		vte_terminal_set_font_scale(terminal, g_value_get_double(value));
		break;
	case PROP_FONT_SIZE:
		vte_terminal_set_font_size(terminal, g_value_get_int(value));
		break;
	case PROP_ICON_TITLE:
		vte_terminal_set_icon_title_internal(terminal, g_value_get_string(value), TRUE);
		break;
	case PROP_INPUT_ENABLED:
		vte_terminal_set_input_enabled(terminal, g_value_get_boolean(value));
		break;
	case PROP_MOUSE_AUTOHIDE:
	case PROP_POINTER_AUTOHIDE:
		vte_terminal_set_mouse_autohide(terminal, g_value_get_boolean(value));
		break;
	case PROP_REWRAP_ON_RESIZE:
		vte_terminal_set_rewrap_on_resize(terminal, g_value_get_boolean(value));
		break;
	case PROP_SCROLL_ON_INSERT:
		vte_terminal_set_scroll_on_insert(terminal, g_value_get_boolean(value));
		break;
	case PROP_SCROLL_ON_KEYSTROKE:
		vte_terminal_set_scroll_on_keystroke(terminal, g_value_get_boolean(value));
		break;
	case PROP_SCROLL_ON_OUTPUT:
		vte_terminal_set_scroll_on_output(terminal, g_value_get_boolean(value));
		break;
	case PROP_SCROLL_UNIT_IS_PIXELS:
		vte_terminal_set_scroll_unit_is_pixels(terminal, g_value_get_boolean(value));
		break;
	case PROP_SCROLLBACK_LINES:
		vte_terminal_set_scrollback_lines(terminal, g_value_get_int(value));
		break;
	case PROP_TEXT_BLINK_MODE:
		vte_terminal_set_text_blink_mode(terminal,
						 (VteTextBlinkMode)g_value_get_enum(value));
		break;
	case PROP_WINDOW_TITLE:
		vte_terminal_set_title_internal(terminal, g_value_get_string(value), TRUE);
		break;
	case PROP_WORD_CHAR_EXCEPTIONS:
		vte_terminal_set_word_char_exceptions(terminal, g_value_get_string(value));
		break;
	case PROP_XALIGN:
		vte_terminal_set_xalign(terminal, (VteAlign)g_value_get_enum(value));
		break;
	case PROP_XFILL:
		vte_terminal_set_xfill(terminal, g_value_get_boolean(value));
		break;
	case PROP_YALIGN:
		vte_terminal_set_yalign(terminal, (VteAlign)g_value_get_enum(value));
		break;
	case PROP_YFILL:
		vte_terminal_set_yfill(terminal, g_value_get_boolean(value));
		break;
	case PROP_PTY:
		vte_terminal_set_pty(terminal, (VtePty *)g_value_get_object(value));
		break;
	case PROP_CONTEXT_MENU_MODEL:
		vte_terminal_set_context_menu_model(terminal, g_value_get_object(value));
		break;
	case PROP_CONTEXT_MENU:
		vte_terminal_set_context_menu(terminal, g_value_get_object(value));
		break;
	case PROP_COLUMN_COUNT:
	case PROP_ROW_COUNT:
		break;
	default:
		G_OBJECT_CLASS(vte_terminal_parent_class)->set_property(object, prop_id, value,
									pspec);
		break;
	}
	(void)p;
}

static void vte_terminal_get_property(GObject *object, guint prop_id, GValue *value,
				      GParamSpec *pspec)
{
	VteTerminal *terminal = VTE_TERMINAL(object);
	VteTerminalPrivate *p = vte_tp(terminal);
	switch (prop_id) {
	case PROP_ALLOW_BOLD:
		g_value_set_boolean(value, p->allow_bold);
		break;
	case PROP_ALLOW_HYPERLINK:
		g_value_set_boolean(value, p->allow_hyperlink);
		break;
	case PROP_AUDIBLE_BELL:
		g_value_set_boolean(value, p->audible_bell);
		break;
	case PROP_BACKSPACE_BINDING:
		g_value_set_enum(value, (gint)p->backspace_binding);
		break;
	case PROP_BOLD_IS_BRIGHT:
		g_value_set_boolean(value, p->bold_is_bright);
		break;
	case PROP_CELL_HEIGHT_SCALE:
		g_value_set_double(value, p->cell_height_scale);
		break;
	case PROP_CELL_WIDTH_SCALE:
		g_value_set_double(value, p->cell_width_scale);
		break;
	case PROP_CLEAR_BACKGROUND:
		g_value_set_boolean(value, p->clear_background);
		break;
	case PROP_CURRENT_DIRECTORY_URI:
		g_value_set_string(value, p->current_directory_uri);
		break;
	case PROP_CURRENT_FILE_URI:
		g_value_set_string(value, p->current_file_uri);
		break;
	case PROP_CURSOR_BLINK_MODE:
		g_value_set_enum(value, (gint)p->cursor_blink_mode);
		break;
	case PROP_CURSOR_SHAPE:
		g_value_set_enum(value, (gint)p->cursor_shape);
		break;
	case PROP_DELETE_BINDING:
		g_value_set_enum(value, (gint)p->delete_binding);
		break;
	case PROP_ENABLE_A11Y:
		g_value_set_boolean(value, p->enable_a11y);
		break;
	case PROP_ENABLE_BIDI:
		g_value_set_boolean(value, p->enable_bidi);
		break;
	case PROP_ENABLE_FALLBACK_SCROLLING:
		g_value_set_boolean(value, p->enable_fallback_scrolling);
		break;
	case PROP_ENABLE_LEGACY_OSC777:
		g_value_set_boolean(value, p->enable_legacy_osc777);
		break;
	case PROP_ENABLE_SHAPING:
		g_value_set_boolean(value, p->enable_shaping);
		break;
	case PROP_ENABLE_SIXEL:
		g_value_set_boolean(value, p->enable_sixel);
		break;
	case PROP_FONT_DESC:
		g_value_set_pointer(value, (gpointer)p->font_desc);
		break;
	case PROP_FONT_FAMILY:
		g_value_set_string(value, p->font_family);
		break;
	case PROP_FONT_OPTIONS:
		g_value_set_pointer(value, (gpointer)p->font_options);
		break;
	case PROP_FONT_SCALE:
		g_value_set_double(value, p->font_scale);
		break;
	case PROP_FONT_SIZE:
		g_value_set_int(value, p->font_size);
		break;
	case PROP_ICON_TITLE:
		g_value_set_string(value, p->icon_title);
		break;
	case PROP_INPUT_ENABLED:
		g_value_set_boolean(value, p->input_enabled);
		break;
	case PROP_MOUSE_AUTOHIDE:
	case PROP_POINTER_AUTOHIDE:
		g_value_set_boolean(value, p->mouse_autohide);
		break;
	case PROP_REWRAP_ON_RESIZE:
		g_value_set_boolean(value, p->rewrap_on_resize);
		break;
	case PROP_SCROLL_ON_INSERT:
		g_value_set_boolean(value, p->scroll_on_insert);
		break;
	case PROP_SCROLL_ON_KEYSTROKE:
		g_value_set_boolean(value, p->scroll_on_keystroke);
		break;
	case PROP_SCROLL_ON_OUTPUT:
		g_value_set_boolean(value, p->scroll_on_output);
		break;
	case PROP_SCROLL_UNIT_IS_PIXELS:
		g_value_set_boolean(value, p->scroll_unit_is_pixels);
		break;
	case PROP_SCROLLBACK_LINES:
		g_value_set_int(value, (gint)p->scrollback_lines);
		break;
	case PROP_TEXT_BLINK_MODE:
		g_value_set_enum(value, (gint)p->text_blink_mode);
		break;
	case PROP_WINDOW_TITLE:
		g_value_set_string(value, p->window_title);
		break;
	case PROP_WORD_CHAR_EXCEPTIONS:
		g_value_set_string(value, p->word_char_exceptions);
		break;
	case PROP_XALIGN:
		g_value_set_enum(value, (gint)p->xalign);
		break;
	case PROP_XFILL:
		g_value_set_boolean(value, p->xfill);
		break;
	case PROP_YALIGN:
		g_value_set_enum(value, (gint)p->yalign);
		break;
	case PROP_YFILL:
		g_value_set_boolean(value, p->yfill);
		break;
	case PROP_COLUMN_COUNT:
		g_value_set_int(value, p->cols);
		break;
	case PROP_ROW_COUNT:
		g_value_set_int(value, p->rows);
		break;
	case PROP_PTY:
		g_value_set_object(value, p->pty);
		break;
	case PROP_CONTEXT_MENU_MODEL:
		g_value_set_object(value, p->context_menu_model);
		break;
	case PROP_CONTEXT_MENU:
		g_value_set_object(value, p->context_menu);
		break;
	default:
		G_OBJECT_CLASS(vte_terminal_parent_class)->get_property(object, prop_id, value,
									pspec);
		break;
	}
}

static void vte_terminal_init(VteTerminal *self)
{
	VteTerminalPrivate *p = vte_tp(self);
	p->term = self;
	p->rows = 24;
	p->cols = 80;
	p->scrollback_lines = 1000;
	p->scroll_offset = 0;
	p->allow_bold = TRUE;
	p->bold_is_bright = TRUE;
	p->allow_hyperlink = FALSE;
	p->audible_bell = TRUE;
	p->scroll_on_output = FALSE;
	p->scroll_on_keystroke = TRUE;
	p->scroll_on_insert = FALSE;
	p->mouse_autohide = FALSE;
	p->input_enabled = TRUE;
	p->clear_background = TRUE;
	p->enable_bidi = FALSE;
	p->enable_shaping = FALSE;
	p->enable_a11y = FALSE;
	p->enable_fallback_scrolling = FALSE;
	p->scroll_unit_is_pixels = FALSE;
	p->enable_legacy_osc777 = FALSE;
	p->enable_sixel = FALSE;
	p->in_feed = FALSE;
	p->cursor_moved_pending = FALSE;
	{
		const char *sx = g_getenv("DTK_VTE_ENABLE_SIXEL");
		if (sx && *sx && strcmp(sx, "0") != 0)
			p->enable_sixel = TRUE;
	}
	p->rewrap_on_resize = TRUE;
	p->xalign = VTE_ALIGN_START;
	p->yalign = VTE_ALIGN_START;
	p->cursor_blink_mode = VTE_CURSOR_BLINK_SYSTEM;
	p->cursor_shape = VTE_CURSOR_SHAPE_BLOCK;
	p->text_blink_mode = VTE_TEXT_BLINK_NEVER;
	p->backspace_binding = VTE_ERASE_AUTO;
	p->delete_binding = VTE_ERASE_AUTO;
	p->cursor_visible = TRUE;
	p->vt_cursor_blink = TRUE;
	p->vt_cursor_shape = VTERM_PROP_CURSORSHAPE_BLOCK;
	p->pty_fd = -1;
	p->child_pid = -1;
	p->external_pid = -1;
	p->blink_phase = TRUE;
	p->osc_buf = g_string_new(NULL);
	p->title_frag = g_string_new(NULL);
	p->icon_frag = g_string_new(NULL);
	p->word_char_exceptions = g_strdup("-,./?%&#:_");
	p->window_title = g_strdup("");
	p->icon_title = g_strdup("");
	p->matches = g_ptr_array_new();
	p->hyperlinks = g_ptr_array_new();
	p->next_match_tag = 0;
	p->hover_match_tag = -1;
	p->hover_match_start_row = p->hover_match_end_row = -1;
	p->selection_buf = g_malloc(4096);
	p->osc52_buf = g_string_new(NULL);
	vte_priv_init_termprops(p);
	vte_priv_sixel_init(p);
	vte_priv_init_metrics_and_colors(p);
	vte_priv_recompute_metrics(p);

	p->vt = vterm_new(p->rows, p->cols);
	vterm_set_utf8(p->vt, 1);
	p->state = vterm_obtain_state(p->vt);
	p->screen = vterm_obtain_screen(p->vt);
	vterm_screen_enable_altscreen(p->screen, 1);
	vterm_screen_enable_reflow(p->screen, p->rewrap_on_resize);
	vterm_screen_callbacks_has_pushline4(p->screen);
	vterm_screen_set_callbacks(p->screen, &screen_callbacks, self);
	/* The widget repaints the whole visible grid at the end of feed/input,
	 * so per-cell damage tracking and callbacks are unnecessary. */
	vterm_screen_set_damage_merge(p->screen, VTERM_DAMAGE_NONE);
	vterm_screen_set_unrecognised_fallbacks(p->screen, &state_fallbacks, self);
	vterm_output_set_callback(p->vt, cb_output, self);
	vterm_state_set_bold_highbright(p->state, p->bold_is_bright ? 1 : 0);
	{
		static const VTermSelectionCallbacks sel_cb = {
			.set = cb_selection_set,
			.query = cb_selection_query,
		};
		vterm_state_set_selection_callbacks(p->state, &sel_cb, self,
						    p->selection_buf, 4096);
	}
	update_vterm_defaults(p);
	vterm_screen_reset(p->screen, 0);

	gtk_widget_set_can_focus(GTK_WIDGET(self), TRUE);
	gtk_widget_set_focusable(GTK_WIDGET(self), TRUE);
	install_key_handler(self);
}

static void vte_terminal_class_init(VteTerminalClass *klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS(klass);
	GtkWidgetClass *widget_class = GTK_WIDGET_CLASS(klass);
	object_class->set_property = vte_terminal_set_property;
	object_class->get_property = vte_terminal_get_property;
	object_class->dispose = vte_terminal_dispose;
	object_class->finalize = vte_terminal_finalize;
	widget_class->measure = vte_terminal_measure;
	widget_class->size_allocate = vte_terminal_size_allocate;
	widget_class->snapshot = vte_terminal_snapshot;
	widget_class->pointer_press_event = terminal_pointer_press_event;
	widget_class->pointer_motion_event = terminal_pointer_motion_event;
	widget_class->pointer_release_event = terminal_pointer_release_event;
	widget_class->scroll_event = terminal_scroll_event;
	widget_class->pointer_motion = terminal_pointer_motion;
	klass->copy_clipboard = vte_terminal_real_copy_clipboard;
	klass->paste_clipboard = vte_terminal_real_paste_clipboard;
	klass->termprops_changed = vte_terminal_real_termprops_changed;
	gtk_widget_class_install_action(widget_class, "vte.copy", NULL,
					default_copy_action);
	gtk_widget_class_install_action(widget_class, "vte.paste", NULL,
					default_paste_action);
	gtk_widget_class_install_action(widget_class, "vte.select-all", NULL,
					default_select_all_action);
	gtk_widget_class_set_css_name(widget_class, "vte-terminal");

	/* Signals */
	g_signal_new("eof", VTE_TYPE_TERMINAL, G_SIGNAL_RUN_LAST,
		     (guint)G_STRUCT_OFFSET(VteTerminalClass, eof), NULL, NULL, NULL,
		     G_TYPE_NONE, 0);
	g_signal_new("child-exited", VTE_TYPE_TERMINAL, G_SIGNAL_RUN_LAST,
		     (guint)G_STRUCT_OFFSET(VteTerminalClass, child_exited), NULL, NULL, NULL,
		     G_TYPE_NONE, 1, G_TYPE_INT);
	g_signal_new("encoding-changed", VTE_TYPE_TERMINAL, G_SIGNAL_RUN_LAST,
		     (guint)G_STRUCT_OFFSET(VteTerminalClass, encoding_changed), NULL, NULL,
		     NULL, G_TYPE_NONE, 0);
	g_signal_new("char-size-changed", VTE_TYPE_TERMINAL, G_SIGNAL_RUN_LAST,
		     (guint)G_STRUCT_OFFSET(VteTerminalClass, char_size_changed), NULL, NULL,
		     NULL, G_TYPE_NONE, 2, G_TYPE_UINT, G_TYPE_UINT);
	g_signal_new("window-title-changed", VTE_TYPE_TERMINAL, G_SIGNAL_RUN_LAST,
		     (guint)G_STRUCT_OFFSET(VteTerminalClass, window_title_changed), NULL,
		     NULL, NULL, G_TYPE_NONE, 0);
	g_signal_new("icon-title-changed", VTE_TYPE_TERMINAL, G_SIGNAL_RUN_LAST,
		     (guint)G_STRUCT_OFFSET(VteTerminalClass, icon_title_changed), NULL, NULL,
		     NULL, G_TYPE_NONE, 0);
	g_signal_new("current-directory-uri-changed", VTE_TYPE_TERMINAL, G_SIGNAL_RUN_LAST,
		     0, NULL, NULL, NULL, G_TYPE_NONE, 0);
	g_signal_new("current-file-uri-changed", VTE_TYPE_TERMINAL, G_SIGNAL_RUN_LAST, 0, NULL,
		     NULL, NULL, G_TYPE_NONE, 0);
	g_signal_new("selection-changed", VTE_TYPE_TERMINAL, G_SIGNAL_RUN_LAST,
		     (guint)G_STRUCT_OFFSET(VteTerminalClass, selection_changed), NULL, NULL,
		     NULL, G_TYPE_NONE, 0);
	g_signal_new("contents-changed", VTE_TYPE_TERMINAL, G_SIGNAL_RUN_LAST,
		     (guint)G_STRUCT_OFFSET(VteTerminalClass, contents_changed), NULL, NULL,
		     NULL, G_TYPE_NONE, 0);
	g_signal_new("cursor-moved", VTE_TYPE_TERMINAL, G_SIGNAL_RUN_LAST,
		     (guint)G_STRUCT_OFFSET(VteTerminalClass, cursor_moved), NULL, NULL, NULL,
		     G_TYPE_NONE, 0);
	g_signal_new("commit", VTE_TYPE_TERMINAL, G_SIGNAL_RUN_LAST,
		     (guint)G_STRUCT_OFFSET(VteTerminalClass, commit), NULL, NULL, NULL,
		     G_TYPE_NONE, 2, G_TYPE_STRING, G_TYPE_UINT);
	g_signal_new("copy-clipboard", VTE_TYPE_TERMINAL, G_SIGNAL_RUN_LAST,
		     (guint)G_STRUCT_OFFSET(VteTerminalClass, copy_clipboard), NULL, NULL,
		     NULL, G_TYPE_NONE, 0);
	g_signal_new("paste-clipboard", VTE_TYPE_TERMINAL, G_SIGNAL_RUN_LAST,
		     (guint)G_STRUCT_OFFSET(VteTerminalClass, paste_clipboard), NULL, NULL,
		     NULL, G_TYPE_NONE, 0);
	g_signal_new("bell", VTE_TYPE_TERMINAL, G_SIGNAL_RUN_LAST,
		     (guint)G_STRUCT_OFFSET(VteTerminalClass, bell), NULL, NULL, NULL,
		     G_TYPE_NONE, 0);
	g_signal_new("increase-font-size", VTE_TYPE_TERMINAL, G_SIGNAL_RUN_LAST,
		     (guint)G_STRUCT_OFFSET(VteTerminalClass, increase_font_size), NULL, NULL,
		     NULL, G_TYPE_NONE, 0);
	g_signal_new("decrease-font-size", VTE_TYPE_TERMINAL, G_SIGNAL_RUN_LAST,
		     (guint)G_STRUCT_OFFSET(VteTerminalClass, decrease_font_size), NULL, NULL,
		     NULL, G_TYPE_NONE, 0);
	g_signal_new("hyperlink-hover-uri-changed", VTE_TYPE_TERMINAL, G_SIGNAL_RUN_LAST, 0,
		     NULL, NULL, NULL, G_TYPE_NONE, 0);
	g_signal_new("setup-context-menu", VTE_TYPE_TERMINAL, G_SIGNAL_RUN_LAST,
		     (guint)G_STRUCT_OFFSET(VteTerminalClass, setup_context_menu), NULL, NULL,
		     NULL, G_TYPE_NONE, 1, G_TYPE_POINTER);
	g_signal_new("termprops-changed", VTE_TYPE_TERMINAL, G_SIGNAL_RUN_LAST,
		     (guint)G_STRUCT_OFFSET(VteTerminalClass, termprops_changed),
		     g_signal_accumulator_true_handled, NULL, NULL, G_TYPE_BOOLEAN, 2,
		     G_TYPE_POINTER, G_TYPE_INT);
	g_signal_new("termprop-changed", VTE_TYPE_TERMINAL,
		     G_SIGNAL_RUN_LAST | G_SIGNAL_DETAILED,
		     (guint)G_STRUCT_OFFSET(VteTerminalClass, termprop_changed), NULL, NULL,
		     NULL, G_TYPE_NONE, 1, G_TYPE_STRING);

	/* Properties */
	terminal_props[PROP_ALLOW_BOLD] = g_param_spec_boolean(
		"allow-bold", "Allow bold", "Render bold text with synthetic double strike",
		TRUE, G_PARAM_READWRITE);
	terminal_props[PROP_ALLOW_HYPERLINK] = g_param_spec_boolean(
		"allow-hyperlink", "Allow hyperlink", "Accept OSC 8 hyperlinks (stored)",
		FALSE, G_PARAM_READWRITE);
	terminal_props[PROP_AUDIBLE_BELL] = g_param_spec_boolean(
		"audible-bell", "Audible bell", "Whether the bell is audible", TRUE,
		G_PARAM_READWRITE);
	terminal_props[PROP_BACKSPACE_BINDING] = g_param_spec_enum(
		"backspace-binding", "Backspace binding", "Encoding of Backspace key",
		VTE_TYPE_ERASE_BINDING, VTE_ERASE_AUTO, G_PARAM_READWRITE);
	terminal_props[PROP_BOLD_IS_BRIGHT] = g_param_spec_boolean(
		"bold-is-bright", "Bold is bright", "Use bright colors for bold text", TRUE,
		G_PARAM_READWRITE);
	terminal_props[PROP_CELL_HEIGHT_SCALE] = g_param_spec_double(
		"cell-height-scale", "Cell height scale", "Vertical cell scale", 0.1, 10.0,
		1.0, G_PARAM_READWRITE);
	terminal_props[PROP_CELL_WIDTH_SCALE] = g_param_spec_double(
		"cell-width-scale", "Cell width scale", "Horizontal cell scale", 0.1, 10.0,
		1.0, G_PARAM_READWRITE);
	terminal_props[PROP_CLEAR_BACKGROUND] = g_param_spec_boolean(
		"clear-background", "Clear background", "Paint default background", TRUE,
		G_PARAM_READWRITE);
	terminal_props[PROP_CURRENT_DIRECTORY_URI] = g_param_spec_string(
		"current-directory-uri", "Current directory URI", "OSC 7 directory URI", NULL,
		G_PARAM_READWRITE);
	terminal_props[PROP_CURRENT_FILE_URI] = g_param_spec_string(
		"current-file-uri", "Current file URI", "OSC 6 file URI", NULL,
		G_PARAM_READWRITE);
	terminal_props[PROP_CURSOR_BLINK_MODE] = g_param_spec_enum(
		"cursor-blink-mode", "Cursor blink mode", "Cursor blinking mode",
		VTE_TYPE_CURSOR_BLINK_MODE, VTE_CURSOR_BLINK_SYSTEM, G_PARAM_READWRITE);
	terminal_props[PROP_CURSOR_SHAPE] = g_param_spec_enum(
		"cursor-shape", "Cursor shape", "Cursor shape", VTE_TYPE_CURSOR_SHAPE,
		VTE_CURSOR_SHAPE_BLOCK, G_PARAM_READWRITE);
	terminal_props[PROP_DELETE_BINDING] = g_param_spec_enum(
		"delete-binding", "Delete binding", "Encoding of Delete key",
		VTE_TYPE_ERASE_BINDING, VTE_ERASE_AUTO, G_PARAM_READWRITE);
	terminal_props[PROP_ENABLE_A11Y] = g_param_spec_boolean(
		"enable-a11y", "Enable a11y", "Accessibility flag (unimplemented)", FALSE,
		G_PARAM_READWRITE);
	terminal_props[PROP_ENABLE_BIDI] = g_param_spec_boolean(
		"enable-bidi", "Enable BiDi", "BiDi flag (unimplemented)", FALSE,
		G_PARAM_READWRITE);
	terminal_props[PROP_ENABLE_FALLBACK_SCROLLING] = g_param_spec_boolean(
		"enable-fallback-scrolling", "Enable fallback scrolling", "Compatibility flag",
		FALSE, G_PARAM_READWRITE);
	terminal_props[PROP_ENABLE_LEGACY_OSC777] = g_param_spec_boolean(
		"enable-legacy-osc777", "Enable legacy OSC 777", "Compatibility flag", FALSE,
		G_PARAM_READWRITE);
	terminal_props[PROP_ENABLE_SHAPING] = g_param_spec_boolean(
		"enable-shaping", "Enable shaping", "Shaping flag (unimplemented)", FALSE,
		G_PARAM_READWRITE);
	terminal_props[PROP_ENABLE_SIXEL] = g_param_spec_boolean(
		"enable-sixel", "Enable Sixel", "Enable Sixel graphics (DTK extension)", FALSE,
		G_PARAM_READWRITE);
	terminal_props[PROP_FONT_DESC] = g_param_spec_pointer(
		"font-desc", "Font description", "Opaque PangoFontDescription pointer", 0);
	terminal_props[PROP_FONT_FAMILY] = g_param_spec_string(
		"font-family", "Font family", "Requested font family name", NULL,
		G_PARAM_READWRITE);
	terminal_props[PROP_FONT_OPTIONS] = g_param_spec_pointer(
		"font-options", "Font options", "Opaque Cairo font options pointer", 0);
	terminal_props[PROP_FONT_SCALE] = g_param_spec_double(
		"font-scale", "Font scale", "Font scale factor", 0.25, 4.0, 1.0,
		G_PARAM_READWRITE);
	terminal_props[PROP_FONT_SIZE] = g_param_spec_int(
		"font-size", "Font size", "Cell height in pixels", 6, 256, 16,
		G_PARAM_READWRITE);
	terminal_props[PROP_ICON_TITLE] = g_param_spec_string(
		"icon-title", "Icon title", "Icon title (OSC 1)", "", G_PARAM_READWRITE);
	terminal_props[PROP_INPUT_ENABLED] = g_param_spec_boolean(
		"input-enabled", "Input enabled", "Forward user input to the child", TRUE,
		G_PARAM_READWRITE);
	terminal_props[PROP_MOUSE_AUTOHIDE] = g_param_spec_boolean(
		"mouse-autohide", "Mouse autohide", "Hide pointer while typing", FALSE,
		G_PARAM_READWRITE);
	terminal_props[PROP_POINTER_AUTOHIDE] = g_param_spec_boolean(
		"pointer-autohide", "Pointer autohide", "Upstream alias for mouse-autohide",
		FALSE, G_PARAM_READWRITE);
	terminal_props[PROP_REWRAP_ON_RESIZE] = g_param_spec_boolean(
		"rewrap-on-resize", "Rewrap on resize", "Reflow lines on resize", TRUE,
		G_PARAM_READWRITE);
	terminal_props[PROP_SCROLL_ON_INSERT] = g_param_spec_boolean(
		"scroll-on-insert", "Scroll on insert", "Compatibility flag", FALSE,
		G_PARAM_READWRITE);
	terminal_props[PROP_SCROLL_ON_KEYSTROKE] = g_param_spec_boolean(
		"scroll-on-keystroke", "Scroll on keystroke", "Scroll to bottom on key input",
		TRUE, G_PARAM_READWRITE);
	terminal_props[PROP_SCROLL_ON_OUTPUT] = g_param_spec_boolean(
		"scroll-on-output", "Scroll on output", "Scroll to bottom on new output", FALSE,
		G_PARAM_READWRITE);
	terminal_props[PROP_SCROLL_UNIT_IS_PIXELS] = g_param_spec_boolean(
		"scroll-unit-is-pixels", "Scroll unit is pixels", "Compatibility flag", FALSE,
		G_PARAM_READWRITE);
	terminal_props[PROP_SCROLLBACK_LINES] = g_param_spec_int(
		"scrollback-lines", "Scrollback lines", "Saved history lines (-1 unlimited)",
		-1, G_MAXINT, 1000, G_PARAM_READWRITE);
	terminal_props[PROP_TEXT_BLINK_MODE] = g_param_spec_enum(
		"text-blink-mode", "Text blink mode", "When SGR blink text blinks",
		VTE_TYPE_TEXT_BLINK_MODE, VTE_TEXT_BLINK_NEVER, G_PARAM_READWRITE);
	terminal_props[PROP_WINDOW_TITLE] = g_param_spec_string(
		"window-title", "Window title", "xterm window title (OSC 0/2)", "",
		G_PARAM_READWRITE);
	terminal_props[PROP_WORD_CHAR_EXCEPTIONS] = g_param_spec_string(
		"word-char-exceptions", "Word char exceptions", "Extra word characters",
		"-,./?%&#:_", G_PARAM_READWRITE);
	terminal_props[PROP_XALIGN] = g_param_spec_enum(
		"xalign", "X align", "Horizontal grid alignment", VTE_TYPE_ALIGN,
		VTE_ALIGN_START, G_PARAM_READWRITE);
	terminal_props[PROP_XFILL] = g_param_spec_boolean(
		"xfill", "X fill", "Compatibility flag", FALSE, G_PARAM_READWRITE);
	terminal_props[PROP_YALIGN] = g_param_spec_enum(
		"yalign", "Y align", "Vertical grid alignment", VTE_TYPE_ALIGN,
		VTE_ALIGN_START, G_PARAM_READWRITE);
	terminal_props[PROP_YFILL] = g_param_spec_boolean(
		"yfill", "Y fill", "Compatibility flag", FALSE, G_PARAM_READWRITE);
	terminal_props[PROP_COLUMN_COUNT] = g_param_spec_int(
		"column-count", "Column count", "Number of grid columns", 0, 65535, 80,
		G_PARAM_READABLE);
	terminal_props[PROP_ROW_COUNT] = g_param_spec_int(
		"row-count", "Row count", "Number of grid rows", 0, 65535, 24, G_PARAM_READABLE);
	terminal_props[PROP_PTY] = g_param_spec_object(
		"pty", "PTY", "Attached pseudo-terminal", VTE_TYPE_PTY, G_PARAM_READWRITE);
	terminal_props[PROP_CONTEXT_MENU_MODEL] = g_param_spec_object(
		"context-menu-model", "Context menu model", "Context menu model",
		G_TYPE_MENU_MODEL, G_PARAM_READWRITE);
	terminal_props[PROP_CONTEXT_MENU] = g_param_spec_object(
		"context-menu", "Context menu", "Context menu widget",
		GTK_TYPE_WIDGET, G_PARAM_READWRITE);
	g_object_class_install_properties(object_class, PROP_LAST, terminal_props);
}

/* ------------------------------------------------------------------ */
/* Public API                                                         */
/* ------------------------------------------------------------------ */

GtkWidget *vte_terminal_new(void)
{
	return GTK_WIDGET(g_object_new(VTE_TYPE_TERMINAL, NULL));
}

VtePty *vte_terminal_pty_new_sync(VteTerminal *terminal, VtePtyFlags flags,
				  GCancellable *cancellable, GError **error)
{
	g_return_val_if_fail(VTE_IS_TERMINAL(terminal), NULL);
	VtePty *pty = vte_pty_new_sync(flags, cancellable, error);
	if (!pty)
		return NULL;
	VteTerminalPrivate *p = vte_tp(terminal);
	vte_pty_set_size(pty, p->rows, p->cols, NULL);
	return pty;
}

void vte_terminal_set_word_char_exceptions(VteTerminal *terminal, const char *exceptions)
{
	g_return_if_fail(VTE_IS_TERMINAL(terminal));
	VteTerminalPrivate *p = vte_tp(terminal);
	if (g_strcmp0(p->word_char_exceptions, exceptions) == 0)
		return;
	g_free(p->word_char_exceptions);
	p->word_char_exceptions = g_strdup(exceptions);
	g_object_notify(G_OBJECT(terminal), "word-char-exceptions");
}

const char *vte_terminal_get_word_char_exceptions(VteTerminal *terminal)
{
	g_return_val_if_fail(VTE_IS_TERMINAL(terminal), NULL);
	return vte_tp(terminal)->word_char_exceptions;
}

void vte_terminal_set_size(VteTerminal *terminal, glong columns, glong rows)
{
	g_return_if_fail(VTE_IS_TERMINAL(terminal));
	if (columns < 1)
		columns = 1;
	if (rows < 1)
		rows = 1;
	if (columns > 65535)
		columns = 65535;
	if (rows > 65535)
		rows = 65535;
	VteTerminalPrivate *p = vte_tp(terminal);
	if (columns == p->cols && rows == p->rows)
		return;
	/* Let libvterm invoke cb_resize which updates p->rows/cols and PTY. */
	vterm_set_size(p->vt, (int)rows, (int)columns);
	if (p->cols != columns || p->rows != rows) {
		/* Safety in case libvterm did not invoke the screen resize. */
		p->cols = (int)columns;
		p->rows = (int)rows;
		vte_priv_apply_pty_size(p);
	}
	gtk_widget_queue_resize(GTK_WIDGET(terminal));
}

void vte_terminal_set_font_scale(VteTerminal *terminal, gdouble scale)
{
	g_return_if_fail(VTE_IS_TERMINAL(terminal));
	if (!(scale > 0.0))
		return;
	/* Upstream VTE_VTE_FONT_SCALE_MIN/MAX in vtedefines.h. */
	if (scale < 0.25)
		scale = 0.25;
	if (scale > 4.0)
		scale = 4.0;
	VteTerminalPrivate *p = vte_tp(terminal);
	if (p->font_scale == scale)
		return;
	p->font_scale = scale;
	vte_priv_recompute_metrics(p);
	g_object_notify(G_OBJECT(terminal), "font-scale");
	gtk_widget_queue_resize(GTK_WIDGET(terminal));
	g_signal_emit_by_name(terminal, "char-size-changed", (guint)p->cell_w,
			      (guint)p->cell_h);
}

gdouble vte_terminal_get_font_scale(VteTerminal *terminal)
{
	g_return_val_if_fail(VTE_IS_TERMINAL(terminal), 1.0);
	return vte_tp(terminal)->font_scale;
}

void vte_terminal_set_font_options(VteTerminal *terminal, const cairo_font_options_t *font_options)
{
	g_return_if_fail(VTE_IS_TERMINAL(terminal));
	VteTerminalPrivate *p = vte_tp(terminal);
	p->font_options = font_options;
	g_object_notify(G_OBJECT(terminal), "font-options");
}

const cairo_font_options_t *vte_terminal_get_font_options(VteTerminal *terminal)
{
	g_return_val_if_fail(VTE_IS_TERMINAL(terminal), NULL);
	return vte_tp(terminal)->font_options;
}

void vte_terminal_set_cell_width_scale(VteTerminal *terminal, double scale)
{
	g_return_if_fail(VTE_IS_TERMINAL(terminal));
	if (!(scale > 0.0) || scale > 10.0)
		return;
	VteTerminalPrivate *p = vte_tp(terminal);
	if (p->cell_width_scale == scale)
		return;
	p->cell_width_scale = scale;
	vte_priv_recompute_metrics(p);
	g_object_notify(G_OBJECT(terminal), "cell-width-scale");
	gtk_widget_queue_resize(GTK_WIDGET(terminal));
	g_signal_emit_by_name(terminal, "char-size-changed", (guint)p->cell_w,
			      (guint)p->cell_h);
}

double vte_terminal_get_cell_width_scale(VteTerminal *terminal)
{
	g_return_val_if_fail(VTE_IS_TERMINAL(terminal), 1.0);
	return vte_tp(terminal)->cell_width_scale;
}

void vte_terminal_set_cell_height_scale(VteTerminal *terminal, double scale)
{
	g_return_if_fail(VTE_IS_TERMINAL(terminal));
	if (!(scale > 0.0) || scale > 10.0)
		return;
	VteTerminalPrivate *p = vte_tp(terminal);
	if (p->cell_height_scale == scale)
		return;
	p->cell_height_scale = scale;
	vte_priv_recompute_metrics(p);
	g_object_notify(G_OBJECT(terminal), "cell-height-scale");
	gtk_widget_queue_resize(GTK_WIDGET(terminal));
	g_signal_emit_by_name(terminal, "char-size-changed", (guint)p->cell_w,
			      (guint)p->cell_h);
}

double vte_terminal_get_cell_height_scale(VteTerminal *terminal)
{
	g_return_val_if_fail(VTE_IS_TERMINAL(terminal), 1.0);
	return vte_tp(terminal)->cell_height_scale;
}

void vte_terminal_set_text_blink_mode(VteTerminal *terminal, VteTextBlinkMode mode)
{
	g_return_if_fail(VTE_IS_TERMINAL(terminal));
	VteTerminalPrivate *p = vte_tp(terminal);
	if (p->text_blink_mode == mode)
		return;
	p->text_blink_mode = mode;
	g_object_notify(G_OBJECT(terminal), "text-blink-mode");
	update_blink_timer(p);
	vte_priv_queue_redraw(p);
}

VteTextBlinkMode vte_terminal_get_text_blink_mode(VteTerminal *terminal)
{
	g_return_val_if_fail(VTE_IS_TERMINAL(terminal), VTE_TEXT_BLINK_NEVER);
	return vte_tp(terminal)->text_blink_mode;
}

void vte_terminal_set_audible_bell(VteTerminal *terminal, gboolean is_audible)
{
	g_return_if_fail(VTE_IS_TERMINAL(terminal));
	VteTerminalPrivate *p = vte_tp(terminal);
	is_audible = is_audible != FALSE;
	if (p->audible_bell == is_audible)
		return;
	p->audible_bell = is_audible;
	g_object_notify(G_OBJECT(terminal), "audible-bell");
}

gboolean vte_terminal_get_audible_bell(VteTerminal *terminal)
{
	g_return_val_if_fail(VTE_IS_TERMINAL(terminal), TRUE);
	return vte_tp(terminal)->audible_bell;
}

void vte_terminal_set_scroll_on_output(VteTerminal *terminal, gboolean scroll)
{
	g_return_if_fail(VTE_IS_TERMINAL(terminal));
	VteTerminalPrivate *p = vte_tp(terminal);
	scroll = scroll != FALSE;
	if (p->scroll_on_output == scroll)
		return;
	p->scroll_on_output = scroll;
	g_object_notify(G_OBJECT(terminal), "scroll-on-output");
}

gboolean vte_terminal_get_scroll_on_output(VteTerminal *terminal)
{
	g_return_val_if_fail(VTE_IS_TERMINAL(terminal), FALSE);
	return vte_tp(terminal)->scroll_on_output;
}

void vte_terminal_set_scroll_on_insert(VteTerminal *terminal, gboolean scroll)
{
	g_return_if_fail(VTE_IS_TERMINAL(terminal));
	VteTerminalPrivate *p = vte_tp(terminal);
	scroll = scroll != FALSE;
	if (p->scroll_on_insert == scroll)
		return;
	p->scroll_on_insert = scroll;
	g_object_notify(G_OBJECT(terminal), "scroll-on-insert");
}

gboolean vte_terminal_get_scroll_on_insert(VteTerminal *terminal)
{
	g_return_val_if_fail(VTE_IS_TERMINAL(terminal), FALSE);
	return vte_tp(terminal)->scroll_on_insert;
}

void vte_terminal_set_scroll_on_keystroke(VteTerminal *terminal, gboolean scroll)
{
	g_return_if_fail(VTE_IS_TERMINAL(terminal));
	VteTerminalPrivate *p = vte_tp(terminal);
	scroll = scroll != FALSE;
	if (p->scroll_on_keystroke == scroll)
		return;
	p->scroll_on_keystroke = scroll;
	g_object_notify(G_OBJECT(terminal), "scroll-on-keystroke");
}

gboolean vte_terminal_get_scroll_on_keystroke(VteTerminal *terminal)
{
	g_return_val_if_fail(VTE_IS_TERMINAL(terminal), TRUE);
	return vte_tp(terminal)->scroll_on_keystroke;
}

void vte_terminal_set_enable_fallback_scrolling(VteTerminal *terminal, gboolean enable)
{
	g_return_if_fail(VTE_IS_TERMINAL(terminal));
	VteTerminalPrivate *p = vte_tp(terminal);
	p->enable_fallback_scrolling = enable != FALSE;
	g_object_notify(G_OBJECT(terminal), "enable-fallback-scrolling");
}

gboolean vte_terminal_get_enable_fallback_scrolling(VteTerminal *terminal)
{
	g_return_val_if_fail(VTE_IS_TERMINAL(terminal), FALSE);
	return vte_tp(terminal)->enable_fallback_scrolling;
}

void vte_terminal_set_scroll_unit_is_pixels(VteTerminal *terminal, gboolean enable)
{
	g_return_if_fail(VTE_IS_TERMINAL(terminal));
	VteTerminalPrivate *p = vte_tp(terminal);
	p->scroll_unit_is_pixels = enable != FALSE;
	g_object_notify(G_OBJECT(terminal), "scroll-unit-is-pixels");
}

gboolean vte_terminal_get_scroll_unit_is_pixels(VteTerminal *terminal)
{
	g_return_val_if_fail(VTE_IS_TERMINAL(terminal), FALSE);
	return vte_tp(terminal)->scroll_unit_is_pixels;
}

void vte_terminal_set_color_bold(VteTerminal *terminal, const GdkRGBA *bold)
{
	g_return_if_fail(VTE_IS_TERMINAL(terminal));
	VteTerminalPrivate *p = vte_tp(terminal);
	if (bold) {
		p->opt_bold.has_color = TRUE;
		p->opt_bold.color = *bold;
	} else {
		p->opt_bold.has_color = FALSE;
	}
	vte_priv_queue_redraw(p);
}

void vte_terminal_set_color_foreground(VteTerminal *terminal, const GdkRGBA *foreground)
{
	g_return_if_fail(VTE_IS_TERMINAL(terminal));
	g_return_if_fail(foreground != NULL);
	VteTerminalPrivate *p = vte_tp(terminal);
	p->fg = *foreground;
	update_vterm_defaults(p);
	vte_priv_queue_redraw(p);
}

void vte_terminal_set_color_background(VteTerminal *terminal, const GdkRGBA *background)
{
	g_return_if_fail(VTE_IS_TERMINAL(terminal));
	g_return_if_fail(background != NULL);
	VteTerminalPrivate *p = vte_tp(terminal);
	p->bg = *background;
	update_vterm_defaults(p);
	vte_priv_queue_redraw(p);
}

void vte_terminal_set_color_cursor(VteTerminal *terminal, const GdkRGBA *cursor_background)
{
	g_return_if_fail(VTE_IS_TERMINAL(terminal));
	VteTerminalPrivate *p = vte_tp(terminal);
	if (cursor_background) {
		p->opt_cursor.has_color = TRUE;
		p->opt_cursor.color = *cursor_background;
	} else {
		p->opt_cursor.has_color = FALSE;
	}
	vte_priv_queue_redraw(p);
}

void vte_terminal_set_color_cursor_foreground(VteTerminal *terminal,
					      const GdkRGBA *cursor_foreground)
{
	g_return_if_fail(VTE_IS_TERMINAL(terminal));
	VteTerminalPrivate *p = vte_tp(terminal);
	if (cursor_foreground) {
		p->opt_cursor_fg.has_color = TRUE;
		p->opt_cursor_fg.color = *cursor_foreground;
	} else {
		p->opt_cursor_fg.has_color = FALSE;
	}
	vte_priv_queue_redraw(p);
}

void vte_terminal_set_color_highlight(VteTerminal *terminal, const GdkRGBA *highlight_background)
{
	g_return_if_fail(VTE_IS_TERMINAL(terminal));
	VteTerminalPrivate *p = vte_tp(terminal);
	if (highlight_background) {
		p->opt_highlight_bg.has_color = TRUE;
		p->opt_highlight_bg.color = *highlight_background;
	} else {
		p->opt_highlight_bg.has_color = FALSE;
	}
	vte_priv_queue_redraw(p);
}

void vte_terminal_set_color_highlight_foreground(VteTerminal *terminal,
						 const GdkRGBA *highlight_foreground)
{
	g_return_if_fail(VTE_IS_TERMINAL(terminal));
	VteTerminalPrivate *p = vte_tp(terminal);
	if (highlight_foreground) {
		p->opt_highlight_fg.has_color = TRUE;
		p->opt_highlight_fg.color = *highlight_foreground;
	} else {
		p->opt_highlight_fg.has_color = FALSE;
	}
	vte_priv_queue_redraw(p);
}

void vte_terminal_set_colors(VteTerminal *terminal, const GdkRGBA *foreground,
			     const GdkRGBA *background, const GdkRGBA *palette,
			     gsize palette_size)
{
	g_return_if_fail(VTE_IS_TERMINAL(terminal));
	VteTerminalPrivate *p = vte_tp(terminal);
	if (foreground)
		p->fg = *foreground;
	if (background)
		p->bg = *background;
	if (palette && palette_size > 0) {
		gsize n = palette_size < 256 ? palette_size : 256;
		for (gsize i = 0; i < n; i++)
			p->palette[i] = palette[i];
	}
	update_vterm_defaults(p);
	vte_priv_queue_redraw(p);
}

void vte_terminal_set_default_colors(VteTerminal *terminal)
{
	g_return_if_fail(VTE_IS_TERMINAL(terminal));
	VteTerminalPrivate *p = vte_tp(terminal);
	VteTerminalPrivate fresh;
	memset(&fresh, 0, sizeof(fresh));
	vte_priv_init_metrics_and_colors(&fresh);
	p->fg = fresh.fg;
	p->bg = fresh.bg;
	p->bold_color = fresh.bold_color;
	p->cursor_color = fresh.cursor_color;
	p->cursor_fg = fresh.cursor_fg;
	p->highlight_bg = fresh.highlight_bg;
	p->highlight_fg = fresh.highlight_fg;
	p->opt_bold.has_color = FALSE;
	p->opt_cursor.has_color = FALSE;
	p->opt_cursor_fg.has_color = FALSE;
	p->opt_highlight_bg.has_color = FALSE;
	p->opt_highlight_fg.has_color = FALSE;
	memcpy(p->palette, fresh.palette, sizeof(p->palette));
	update_vterm_defaults(p);
	vte_priv_queue_redraw(p);
}

void vte_terminal_set_cursor_blink_mode(VteTerminal *terminal, VteCursorBlinkMode mode)
{
	g_return_if_fail(VTE_IS_TERMINAL(terminal));
	VteTerminalPrivate *p = vte_tp(terminal);
	if (p->cursor_blink_mode == mode)
		return;
	p->cursor_blink_mode = mode;
	g_object_notify(G_OBJECT(terminal), "cursor-blink-mode");
	update_blink_timer(p);
}

VteCursorBlinkMode vte_terminal_get_cursor_blink_mode(VteTerminal *terminal)
{
	g_return_val_if_fail(VTE_IS_TERMINAL(terminal), VTE_CURSOR_BLINK_SYSTEM);
	return vte_tp(terminal)->cursor_blink_mode;
}

void vte_terminal_set_cursor_shape(VteTerminal *terminal, VteCursorShape shape)
{
	g_return_if_fail(VTE_IS_TERMINAL(terminal));
	VteTerminalPrivate *p = vte_tp(terminal);
	if (p->cursor_shape == shape)
		return;
	p->cursor_shape = shape;
	p->vt_cursor_shape_set = FALSE;
	g_object_notify(G_OBJECT(terminal), "cursor-shape");
	vte_priv_queue_redraw(p);
}

VteCursorShape vte_terminal_get_cursor_shape(VteTerminal *terminal)
{
	g_return_val_if_fail(VTE_IS_TERMINAL(terminal), VTE_CURSOR_SHAPE_BLOCK);
	return vte_tp(terminal)->cursor_shape;
}

void vte_terminal_set_scrollback_lines(VteTerminal *terminal, glong lines)
{
	g_return_if_fail(VTE_IS_TERMINAL(terminal));
	VteTerminalPrivate *p = vte_tp(terminal);
	if (lines < -1)
		lines = -1;
	if (p->scrollback_lines == lines)
		return;
	p->scrollback_lines = lines;
	history_trim_excess(p);
	g_object_notify(G_OBJECT(terminal), "scrollback-lines");
	vte_priv_queue_redraw(p);
}

glong vte_terminal_get_scrollback_lines(VteTerminal *terminal)
{
	g_return_val_if_fail(VTE_IS_TERMINAL(terminal), 0);
	return vte_tp(terminal)->scrollback_lines;
}

static void vte_extract_font_desc(const void *font_desc, char **out_family,
				  int *out_size_px)
{
	if (out_family)
		*out_family = NULL;
	if (out_size_px)
		*out_size_px = 0;
	if (!font_desc)
		return;
	const char *(*get_family)(const void *) =
		(const char *(*)(const void *))(void (*)(void))dlsym(
			RTLD_DEFAULT, "pango_font_description_get_family");
	int (*get_size)(const void *) =
		(int (*)(const void *))(void (*)(void))dlsym(
			RTLD_DEFAULT, "pango_font_description_get_size");
	gboolean (*get_abs)(const void *) =
		(gboolean (*)(const void *))(void (*)(void))dlsym(
			RTLD_DEFAULT, "pango_font_description_get_size_is_absolute");
	if (get_family && out_family) {
		const char *family = get_family(font_desc);
		if (family && *family)
			*out_family = g_strdup(family);
	}
	if (get_size && out_size_px) {
		int pango_size = get_size(font_desc);
		if (pango_size > 0) {
			double value = (double)pango_size / 1024.0;
			gboolean absolute = get_abs ? get_abs(font_desc) : FALSE;
			double px = absolute ? value : value * (96.0 / 72.0);
			int ipx = (int)(px + 0.5);
			if (ipx < 4)
				ipx = 4;
			if (ipx > 512)
				ipx = 512;
			*out_size_px = ipx;
		}
	}
}

void vte_terminal_set_font(VteTerminal *terminal, const PangoFontDescription *font_desc)
{
	g_return_if_fail(VTE_IS_TERMINAL(terminal));
	VteTerminalPrivate *p = vte_tp(terminal);
	p->font_desc = font_desc;
	g_free(p->font_desc_family);
	p->font_desc_family = NULL;
	p->font_desc_size_px = 0;
	vte_extract_font_desc(font_desc, &p->font_desc_family, &p->font_desc_size_px);
	vte_priv_update_font_metrics(p);
	vte_priv_recompute_metrics(p);
	g_object_notify(G_OBJECT(terminal), "font-desc");
	gtk_widget_queue_resize(GTK_WIDGET(terminal));
	vte_priv_queue_redraw(p);
	g_signal_emit_by_name(terminal, "char-size-changed", (guint)p->cell_w,
			      (guint)p->cell_h);
}

const PangoFontDescription *vte_terminal_get_font(VteTerminal *terminal)
{
	g_return_val_if_fail(VTE_IS_TERMINAL(terminal), NULL);
	return vte_tp(terminal)->font_desc;
}

void vte_terminal_set_bold_is_bright(VteTerminal *terminal, gboolean bold_is_bright)
{
	g_return_if_fail(VTE_IS_TERMINAL(terminal));
	VteTerminalPrivate *p = vte_tp(terminal);
	bold_is_bright = bold_is_bright != FALSE;
	if (p->bold_is_bright == bold_is_bright)
		return;
	p->bold_is_bright = bold_is_bright;
	if (p->state)
		vterm_state_set_bold_highbright(p->state, bold_is_bright ? 1 : 0);
	g_object_notify(G_OBJECT(terminal), "bold-is-bright");
	vte_priv_queue_redraw(p);
}

gboolean vte_terminal_get_bold_is_bright(VteTerminal *terminal)
{
	g_return_val_if_fail(VTE_IS_TERMINAL(terminal), TRUE);
	return vte_tp(terminal)->bold_is_bright;
}

void vte_terminal_set_allow_hyperlink(VteTerminal *terminal, gboolean allow_hyperlink)
{
	g_return_if_fail(VTE_IS_TERMINAL(terminal));
	VteTerminalPrivate *p = vte_tp(terminal);
	allow_hyperlink = allow_hyperlink != FALSE;
	if (p->allow_hyperlink == allow_hyperlink)
		return;
	p->allow_hyperlink = allow_hyperlink;
	if (!allow_hyperlink) {
		vte_priv_clear_hyperlinks(p);
		vte_priv_queue_redraw(p);
	}
	g_object_notify(G_OBJECT(terminal), "allow-hyperlink");
}

gboolean vte_terminal_get_allow_hyperlink(VteTerminal *terminal)
{
	g_return_val_if_fail(VTE_IS_TERMINAL(terminal), FALSE);
	return vte_tp(terminal)->allow_hyperlink;
}

void vte_terminal_set_backspace_binding(VteTerminal *terminal, VteEraseBinding binding)
{
	g_return_if_fail(VTE_IS_TERMINAL(terminal));
	VteTerminalPrivate *p = vte_tp(terminal);
	if (p->backspace_binding == binding)
		return;
	p->backspace_binding = binding;
	g_object_notify(G_OBJECT(terminal), "backspace-binding");
}

void vte_terminal_set_delete_binding(VteTerminal *terminal, VteEraseBinding binding)
{
	g_return_if_fail(VTE_IS_TERMINAL(terminal));
	VteTerminalPrivate *p = vte_tp(terminal);
	if (p->delete_binding == binding)
		return;
	p->delete_binding = binding;
	g_object_notify(G_OBJECT(terminal), "delete-binding");
}

void vte_terminal_set_enable_a11y(VteTerminal *terminal, gboolean enable_a11y)
{
	g_return_if_fail(VTE_IS_TERMINAL(terminal));
	VteTerminalPrivate *p = vte_tp(terminal);
	enable_a11y = enable_a11y != FALSE;
	if (p->enable_a11y == enable_a11y)
		return;
	p->enable_a11y = enable_a11y;
	g_object_notify(G_OBJECT(terminal), "enable-a11y");
}

gboolean vte_terminal_get_enable_a11y(VteTerminal *terminal)
{
	g_return_val_if_fail(VTE_IS_TERMINAL(terminal), FALSE);
	return vte_tp(terminal)->enable_a11y;
}

void vte_terminal_set_enable_bidi(VteTerminal *terminal, gboolean enable_bidi)
{
	g_return_if_fail(VTE_IS_TERMINAL(terminal));
	VteTerminalPrivate *p = vte_tp(terminal);
	enable_bidi = enable_bidi != FALSE;
	if (p->enable_bidi == enable_bidi)
		return;
	p->enable_bidi = enable_bidi;
	g_object_notify(G_OBJECT(terminal), "enable-bidi");
}

gboolean vte_terminal_get_enable_bidi(VteTerminal *terminal)
{
	g_return_val_if_fail(VTE_IS_TERMINAL(terminal), FALSE);
	return vte_tp(terminal)->enable_bidi;
}

void vte_terminal_set_enable_shaping(VteTerminal *terminal, gboolean enable_shaping)
{
	g_return_if_fail(VTE_IS_TERMINAL(terminal));
	VteTerminalPrivate *p = vte_tp(terminal);
	enable_shaping = enable_shaping != FALSE;
	if (p->enable_shaping == enable_shaping)
		return;
	p->enable_shaping = enable_shaping;
	g_object_notify(G_OBJECT(terminal), "enable-shaping");
}

gboolean vte_terminal_get_enable_shaping(VteTerminal *terminal)
{
	g_return_val_if_fail(VTE_IS_TERMINAL(terminal), FALSE);
	return vte_tp(terminal)->enable_shaping;
}

void vte_terminal_set_mouse_autohide(VteTerminal *terminal, gboolean setting)
{
	g_return_if_fail(VTE_IS_TERMINAL(terminal));
	VteTerminalPrivate *p = vte_tp(terminal);
	setting = setting != FALSE;
	if (p->mouse_autohide == setting)
		return;
	p->mouse_autohide = setting;
	g_object_notify(G_OBJECT(terminal), "mouse-autohide");
	g_object_notify(G_OBJECT(terminal), "pointer-autohide");
}

gboolean vte_terminal_get_mouse_autohide(VteTerminal *terminal)
{
	g_return_val_if_fail(VTE_IS_TERMINAL(terminal), FALSE);
	return vte_tp(terminal)->mouse_autohide;
}

void vte_terminal_reset(VteTerminal *terminal, gboolean clear_tabstops, gboolean clear_history)
{
	g_return_if_fail(VTE_IS_TERMINAL(terminal));
	(void)clear_tabstops;
	VteTerminalPrivate *p = vte_tp(terminal);
	if (p->disposed)
		return;
	g_object_ref(terminal);
	if (clear_history)
		vte_priv_history_clear(p);
	vte_priv_sixel_clear(p);
	p->scroll_offset = 0;
	p->has_sel = FALSE;
	p->selecting = FALSE;
	p->vt_cursor_shape_set = FALSE;
	if (p->screen)
		vterm_screen_reset(p->screen, 1);
	if (clear_history)
		history_trim_excess(p);
	vte_priv_queue_redraw(p);
	g_object_unref(terminal);
}

void vte_terminal_get_cursor_position(VteTerminal *terminal, glong *column, glong *row)
{
	g_return_if_fail(VTE_IS_TERMINAL(terminal));
	VteTerminalPrivate *p = vte_tp(terminal);
	VTermPos pos = { 0, 0 };
	if (p->state)
		vterm_state_get_cursorpos(p->state, &pos);
	if (column)
		*column = pos.col;
	if (row)
		*row = pos.row;
}

glong vte_terminal_get_char_width(VteTerminal *terminal)
{
	g_return_val_if_fail(VTE_IS_TERMINAL(terminal), 0);
	return vte_tp(terminal)->cell_w;
}

glong vte_terminal_get_char_height(VteTerminal *terminal)
{
	g_return_val_if_fail(VTE_IS_TERMINAL(terminal), 0);
	return vte_tp(terminal)->cell_h;
}

glong vte_terminal_get_row_count(VteTerminal *terminal)
{
	g_return_val_if_fail(VTE_IS_TERMINAL(terminal), 0);
	return vte_tp(terminal)->rows;
}

glong vte_terminal_get_column_count(VteTerminal *terminal)
{
	g_return_val_if_fail(VTE_IS_TERMINAL(terminal), 0);
	return vte_tp(terminal)->cols;
}

const char *vte_terminal_get_window_title(VteTerminal *terminal)
{
	g_return_val_if_fail(VTE_IS_TERMINAL(terminal), NULL);
	return vte_tp(terminal)->window_title;
}

const char *vte_terminal_get_icon_title(VteTerminal *terminal)
{
	g_return_val_if_fail(VTE_IS_TERMINAL(terminal), NULL);
	return vte_tp(terminal)->icon_title;
}

const char *vte_terminal_get_current_directory_uri(VteTerminal *terminal)
{
	g_return_val_if_fail(VTE_IS_TERMINAL(terminal), NULL);
	return vte_tp(terminal)->current_directory_uri;
}

const char *vte_terminal_get_current_file_uri(VteTerminal *terminal)
{
	g_return_val_if_fail(VTE_IS_TERMINAL(terminal), NULL);
	return vte_tp(terminal)->current_file_uri;
}

void vte_terminal_set_input_enabled(VteTerminal *terminal, gboolean enabled)
{
	g_return_if_fail(VTE_IS_TERMINAL(terminal));
	VteTerminalPrivate *p = vte_tp(terminal);
	enabled = enabled != FALSE;
	if (p->input_enabled == enabled)
		return;
	p->input_enabled = enabled;
	g_object_notify(G_OBJECT(terminal), "input-enabled");
}

gboolean vte_terminal_get_input_enabled(VteTerminal *terminal)
{
	g_return_val_if_fail(VTE_IS_TERMINAL(terminal), TRUE);
	return vte_tp(terminal)->input_enabled;
}

void vte_terminal_set_clear_background(VteTerminal *terminal, gboolean setting)
{
	g_return_if_fail(VTE_IS_TERMINAL(terminal));
	VteTerminalPrivate *p = vte_tp(terminal);
	setting = setting != FALSE;
	if (p->clear_background == setting)
		return;
	p->clear_background = setting;
	g_object_notify(G_OBJECT(terminal), "clear-background");
	vte_priv_queue_redraw(p);
}

void vte_terminal_get_color_background_for_draw(VteTerminal *terminal, GdkRGBA *color)
{
	g_return_if_fail(VTE_IS_TERMINAL(terminal));
	g_return_if_fail(color != NULL);
	*color = vte_tp(terminal)->bg;
}

void vte_terminal_set_suppress_legacy_signals(VteTerminal *terminal)
{
	g_return_if_fail(VTE_IS_TERMINAL(terminal));
	vte_tp(terminal)->suppress_legacy_signals = TRUE;
}

void vte_terminal_set_enable_sixel(VteTerminal *terminal, gboolean enabled)
{
	g_return_if_fail(VTE_IS_TERMINAL(terminal));
	VteTerminalPrivate *p = vte_tp(terminal);
	enabled = enabled != FALSE;
	if (p->enable_sixel == enabled)
		return;
	p->enable_sixel = enabled;
	vte_priv_queue_redraw(p);
	g_object_notify(G_OBJECT(terminal), "enable-sixel");
}

gboolean vte_terminal_get_enable_sixel(VteTerminal *terminal)
{
	g_return_val_if_fail(VTE_IS_TERMINAL(terminal), FALSE);
	return vte_tp(terminal)->enable_sixel;
}

void vte_terminal_set_xalign(VteTerminal *terminal, VteAlign align)
{
	g_return_if_fail(VTE_IS_TERMINAL(terminal));
	VteTerminalPrivate *p = vte_tp(terminal);
	if (p->xalign == align)
		return;
	p->xalign = align;
	g_object_notify(G_OBJECT(terminal), "xalign");
	vte_priv_queue_redraw(p);
}

VteAlign vte_terminal_get_xalign(VteTerminal *terminal)
{
	g_return_val_if_fail(VTE_IS_TERMINAL(terminal), VTE_ALIGN_START);
	return vte_tp(terminal)->xalign;
}

void vte_terminal_set_yalign(VteTerminal *terminal, VteAlign align)
{
	g_return_if_fail(VTE_IS_TERMINAL(terminal));
	VteTerminalPrivate *p = vte_tp(terminal);
	if (p->yalign == align)
		return;
	p->yalign = align;
	g_object_notify(G_OBJECT(terminal), "yalign");
	vte_priv_queue_redraw(p);
}

VteAlign vte_terminal_get_yalign(VteTerminal *terminal)
{
	g_return_val_if_fail(VTE_IS_TERMINAL(terminal), VTE_ALIGN_START);
	return vte_tp(terminal)->yalign;
}

void vte_terminal_set_xfill(VteTerminal *terminal, gboolean fill)
{
	g_return_if_fail(VTE_IS_TERMINAL(terminal));
	VteTerminalPrivate *p = vte_tp(terminal);
	fill = fill != FALSE;
	if (p->xfill == fill)
		return;
	p->xfill = fill;
	g_object_notify(G_OBJECT(terminal), "xfill");
}

gboolean vte_terminal_get_xfill(VteTerminal *terminal)
{
	g_return_val_if_fail(VTE_IS_TERMINAL(terminal), FALSE);
	return vte_tp(terminal)->xfill;
}

void vte_terminal_set_yfill(VteTerminal *terminal, gboolean fill)
{
	g_return_if_fail(VTE_IS_TERMINAL(terminal));
	VteTerminalPrivate *p = vte_tp(terminal);
	fill = fill != FALSE;
	if (p->yfill == fill)
		return;
	p->yfill = fill;
	g_object_notify(G_OBJECT(terminal), "yfill");
}

gboolean vte_terminal_get_yfill(VteTerminal *terminal)
{
	g_return_val_if_fail(VTE_IS_TERMINAL(terminal), FALSE);
	return vte_tp(terminal)->yfill;
}

void vte_terminal_set_enable_legacy_osc777(VteTerminal *terminal, gboolean enable)
{
	g_return_if_fail(VTE_IS_TERMINAL(terminal));
	VteTerminalPrivate *p = vte_tp(terminal);
	enable = enable != FALSE;
	if (p->enable_legacy_osc777 == enable)
		return;
	p->enable_legacy_osc777 = enable;
	g_object_notify(G_OBJECT(terminal), "enable-legacy-osc777");
}

gboolean vte_terminal_get_enable_legacy_osc777(VteTerminal *terminal)
{
	g_return_val_if_fail(VTE_IS_TERMINAL(terminal), FALSE);
	return vte_tp(terminal)->enable_legacy_osc777;
}

void vte_terminal_set_context_menu_model(VteTerminal *terminal, GMenuModel *model)
{
	g_return_if_fail(VTE_IS_TERMINAL(terminal));
	VteTerminalPrivate *p = vte_tp(terminal);
	if (p->context_menu_model == model)
		return;
	if (model)
		g_object_ref(model);
	if (p->context_menu_model)
		g_object_unref(p->context_menu_model);
	p->context_menu_model = model;
}

GMenuModel *vte_terminal_get_context_menu_model(VteTerminal *terminal)
{
	g_return_val_if_fail(VTE_IS_TERMINAL(terminal), NULL);
	return vte_tp(terminal)->context_menu_model;
}

void vte_terminal_set_context_menu(VteTerminal *terminal, GtkWidget *menu)
{
	g_return_if_fail(VTE_IS_TERMINAL(terminal));
	VteTerminalPrivate *p = vte_tp(terminal);
	if (p->context_menu == menu)
		return;
	if (menu)
		g_object_ref(menu);
	if (p->context_menu)
		g_object_unref(p->context_menu);
	p->context_menu = menu;
}

GtkWidget *vte_terminal_get_context_menu(VteTerminal *terminal)
{
	g_return_val_if_fail(VTE_IS_TERMINAL(terminal), NULL);
	return vte_tp(terminal)->context_menu;
}

GPid vte_terminal_get_pid(VteTerminal *terminal)
{
	g_return_val_if_fail(VTE_IS_TERMINAL(terminal), -1);
	return vte_tp(terminal)->child_pid;
}

void vte_terminal_set_font_size(VteTerminal *terminal, int pixel_size)
{
	g_return_if_fail(VTE_IS_TERMINAL(terminal));
	if (pixel_size < 6)
		pixel_size = 6;
	if (pixel_size > 256)
		pixel_size = 256;
	VteTerminalPrivate *p = vte_tp(terminal);
	if (p->font_size == pixel_size && p->font_desc_size_px == 0)
		return;
	p->font_size = pixel_size;
	p->font_desc_size_px = 0;
	vte_priv_update_font_metrics(p);
	vte_priv_recompute_metrics(p);
	g_object_notify(G_OBJECT(terminal), "font-size");
	gtk_widget_queue_resize(GTK_WIDGET(terminal));
	g_signal_emit_by_name(terminal, "char-size-changed", (guint)p->cell_w,
			      (guint)p->cell_h);
}

int vte_terminal_get_font_size(VteTerminal *terminal)
{
	g_return_val_if_fail(VTE_IS_TERMINAL(terminal), 0);
	return vte_tp(terminal)->font_size;
}

void vte_terminal_set_font_family(VteTerminal *terminal, const char *family)
{
	g_return_if_fail(VTE_IS_TERMINAL(terminal));
	VteTerminalPrivate *p = vte_tp(terminal);
	if (g_strcmp0(p->font_family, family) == 0)
		return;
	g_free(p->font_family);
	p->font_family = g_strdup(family);
	vte_priv_update_font_metrics(p);
	vte_priv_recompute_metrics(p);
	g_object_notify(G_OBJECT(terminal), "font-family");
	gtk_widget_queue_resize(GTK_WIDGET(terminal));
	vte_priv_queue_redraw(p);
	g_signal_emit_by_name(terminal, "char-size-changed", (guint)p->cell_w,
			      (guint)p->cell_h);
}

const char *vte_terminal_get_font_family(VteTerminal *terminal)
{
	g_return_val_if_fail(VTE_IS_TERMINAL(terminal), NULL);
	return vte_tp(terminal)->font_family;
}

void vte_terminal_set_cell_size(VteTerminal *terminal, int width, int height)
{
	g_return_if_fail(VTE_IS_TERMINAL(terminal));
	if (width < 4)
		width = 4;
	if (width > 256)
		width = 256;
	if (height < 6)
		height = 6;
	if (height > 256)
		height = 256;
	VteTerminalPrivate *p = vte_tp(terminal);
	if (p->base_cell_w == width && p->base_cell_h == height)
		return;
	p->base_cell_w = width;
	p->base_cell_h = height;
	vte_priv_recompute_metrics(p);
	g_object_notify(G_OBJECT(terminal), "font-size");
	gtk_widget_queue_resize(GTK_WIDGET(terminal));
	g_signal_emit_by_name(terminal, "char-size-changed", (guint)p->cell_w,
			      (guint)p->cell_h);
}

/* ------------------------------------------------------------------ */
/* Deprecated / compatibility API                                     */
/* ------------------------------------------------------------------ */

void vte_terminal_set_rewrap_on_resize(VteTerminal *terminal, gboolean rewrap)
{
	g_return_if_fail(VTE_IS_TERMINAL(terminal));
	VteTerminalPrivate *p = vte_tp(terminal);
	rewrap = rewrap != FALSE;
	if (p->rewrap_on_resize == rewrap)
		return;
	p->rewrap_on_resize = rewrap;
	if (p->screen)
		vterm_screen_enable_reflow(p->screen, rewrap);
	g_object_notify(G_OBJECT(terminal), "rewrap-on-resize");
}

gboolean vte_terminal_get_rewrap_on_resize(VteTerminal *terminal)
{
	g_return_val_if_fail(VTE_IS_TERMINAL(terminal), TRUE);
	return vte_tp(terminal)->rewrap_on_resize;
}

void vte_terminal_set_allow_bold(VteTerminal *terminal, gboolean allow_bold)
{
	g_return_if_fail(VTE_IS_TERMINAL(terminal));
	VteTerminalPrivate *p = vte_tp(terminal);
	allow_bold = allow_bold != FALSE;
	if (p->allow_bold == allow_bold)
		return;
	p->allow_bold = allow_bold;
	g_object_notify(G_OBJECT(terminal), "allow-bold");
	vte_priv_queue_redraw(p);
}

gboolean vte_terminal_get_allow_bold(VteTerminal *terminal)
{
	g_return_val_if_fail(VTE_IS_TERMINAL(terminal), TRUE);
	return vte_tp(terminal)->allow_bold;
}

gboolean vte_terminal_set_encoding(VteTerminal *terminal, const char *codeset, GError **error)
{
	g_return_val_if_fail(VTE_IS_TERMINAL(terminal), FALSE);
	if (!codeset || g_ascii_strcasecmp(codeset, "UTF-8") != 0) {
		g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_NOT_SUPPORTED,
				    "Only UTF-8 encoding is supported");
		return FALSE;
	}
	g_signal_emit_by_name(terminal, "encoding-changed");
	return TRUE;
}

const char *vte_terminal_get_encoding(VteTerminal *terminal)
{
	g_return_val_if_fail(VTE_IS_TERMINAL(terminal), NULL);
	return "UTF-8";
}

char **vte_get_encodings(gboolean include_aliases)
{
	(void)include_aliases;
	char **res = g_new0(char *, 2);
	res[0] = g_strdup("UTF-8");
	return res;
}

gboolean vte_get_encoding_supported(const char *encoding)
{
	return encoding && g_ascii_strcasecmp(encoding, "UTF-8") == 0;
}

/* ------------------------------------------------------------------ */
/* Spawn API                                                          */
/* ------------------------------------------------------------------ */

typedef struct {
	GWeakRef wterm;
	VteTerminalSpawnAsyncCallback callback;
	gpointer user_data;
} VteSpawnCallbackData;

static VteSpawnCallbackData *spawn_data_new(VteTerminal *terminal,
					    VteTerminalSpawnAsyncCallback callback,
					    gpointer user_data)
{
	VteSpawnCallbackData *d = g_new0(VteSpawnCallbackData, 1);
	g_weak_ref_init(&d->wterm, terminal);
	d->callback = callback;
	d->user_data = user_data;
	return d;
}

static void spawn_data_free(VteSpawnCallbackData *d)
{
	g_weak_ref_clear(&d->wterm);
	g_free(d);
}

typedef struct {
	GTask *task;
	GError *error;
} VteSpawnErrorIdle;

static gboolean spawn_error_idle_cb(gpointer user_data)
{
	VteSpawnErrorIdle *ei = user_data;
	GTask *task = ei->task;
	GError *error = ei->error;
	g_free(ei);
	g_task_return_error(task, error);
	g_object_unref(task);
	return G_SOURCE_REMOVE;
}

static void terminal_spawn_async_cb(GObject *source, GAsyncResult *result, gpointer data)
{
	VteSpawnCallbackData *d = data;
	GPid pid = -1;
	GError *error = NULL;
	VtePty *pty = source ? VTE_PTY(source) : NULL;
	if (pty) {
		vte_pty_spawn_finish(pty, result, &pid, &error);
	} else {
		g_task_propagate_int(G_TASK(result), &error);
		if (!error)
			error = g_error_new_literal(G_IO_ERROR, G_IO_ERROR_FAILED,
						    "Failed to spawn child process");
	}
	VteTerminal *terminal = g_weak_ref_get(&d->wterm);
	if (terminal) {
		VteTerminalPrivate *p = vte_tp(terminal);
		if (pid != -1 && pty && !p->disposed) {
			vte_terminal_set_pty(terminal, pty);
			GSubprocess *sub = vte_pty_ref_subprocess(pty);
			if (sub) {
				vte_terminal_watch_subprocess(terminal, sub, pid);
			} else {
				vte_terminal_watch_child(terminal, pid);
			}
		} else if (pid != -1) {
			kill_child_pid(pid);
		} else if (pty && !p->disposed) {
			vte_terminal_set_pty(terminal, NULL);
		}
		if (d->callback) {
			if (!p->disposed || pty)
				d->callback(terminal, pid, error, d->user_data);
		}
		g_object_unref(terminal);
	} else {
		if (pid != -1)
			kill_child_pid(pid);
		if (d->callback)
			d->callback(NULL, pid, error, d->user_data);
	}
	g_clear_error(&error);
	spawn_data_free(d);
}

void vte_terminal_spawn_with_fds_async(VteTerminal *terminal, VtePtyFlags pty_flags,
				       const char *working_directory,
				       const char *const *argv, const char *const *envv,
				       int const *fds, int n_fds, int const *map_fds,
				       int n_map_fds, GSpawnFlags spawn_flags,
				       GSpawnChildSetupFunc child_setup,
				       gpointer child_setup_data,
				       GDestroyNotify child_setup_data_destroy, int timeout,
				       GCancellable *cancellable,
				       VteTerminalSpawnAsyncCallback callback, gpointer user_data)
{
	g_return_if_fail(VTE_IS_TERMINAL(terminal));
	g_return_if_fail(argv != NULL && argv[0] != NULL);
	VteSpawnCallbackData *d = spawn_data_new(terminal, callback, user_data);
	GError *error = NULL;
	VtePty *pty = vte_terminal_pty_new_sync(terminal, pty_flags, cancellable, &error);
	if (!pty) {
		GTask *task = g_task_new(NULL, cancellable, terminal_spawn_async_cb, d);
		g_task_set_source_tag(task, (gpointer)vte_terminal_spawn_async);
		/* Deliver asynchronously, like upstream spawn_async. */
		GError *err = error ? error : g_error_new_literal(
						 G_IO_ERROR, G_IO_ERROR_FAILED,
						 "Failed to create PTY");
		VteSpawnErrorIdle *ei = g_new0(VteSpawnErrorIdle, 1);
		ei->task = task;
		ei->error = err;
		g_idle_add(spawn_error_idle_cb, ei);
		return;
	}
	vte_pty_spawn_with_fds_async(pty, working_directory, argv, envv, fds, n_fds, map_fds,
				     n_map_fds, spawn_flags, child_setup, child_setup_data,
				     child_setup_data_destroy, timeout, cancellable,
				     terminal_spawn_async_cb, d);
	g_object_unref(pty);
}

void vte_terminal_spawn_async(VteTerminal *terminal, VtePtyFlags pty_flags,
			      const char *working_directory, char **argv, char **envv,
			      GSpawnFlags spawn_flags, GSpawnChildSetupFunc child_setup,
			      gpointer child_setup_data, GDestroyNotify child_setup_data_destroy,
			      int timeout, GCancellable *cancellable,
			      VteTerminalSpawnAsyncCallback callback, gpointer user_data)
{
	vte_terminal_spawn_with_fds_async(terminal, pty_flags, working_directory,
					  (const char *const *)argv,
					  (const char *const *)envv, NULL, 0, NULL, 0,
					  spawn_flags, child_setup, child_setup_data,
					  child_setup_data_destroy, timeout, cancellable,
					  callback, user_data);
}

gboolean vte_terminal_spawn_sync(VteTerminal *terminal, VtePtyFlags pty_flags,
				 const char *working_directory, char **argv, char **envv,
				 GSpawnFlags spawn_flags, GSpawnChildSetupFunc child_setup,
				 gpointer child_setup_data, GPid *child_pid,
				 GCancellable *cancellable, GError **error)
{
	g_return_val_if_fail(VTE_IS_TERMINAL(terminal), FALSE);
	g_return_val_if_fail(argv != NULL && argv[0] != NULL, FALSE);
	VtePty *pty = vte_terminal_pty_new_sync(terminal, pty_flags, cancellable, error);
	if (!pty)
		return FALSE;
	GPid pid = -1;
	if (!vte_pty_spawn_sync_internal(pty, working_directory,
					 (const char *const *)argv,
					 (const char *const *)envv, spawn_flags, child_setup,
					 child_setup_data, NULL, -1, &pid, error)) {
		g_object_unref(pty);
		return FALSE;
	}
	VteTerminal *self = terminal;
	vte_terminal_set_pty(self, pty);
	GSubprocess *sub = vte_pty_ref_subprocess(pty);
	if (sub)
		vte_terminal_watch_subprocess(self, sub, pid);
	else
		vte_terminal_watch_child(self, pid);
	g_object_unref(pty);
	if (child_pid)
		*child_pid = pid;
	return TRUE;
}
