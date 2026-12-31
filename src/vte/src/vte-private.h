/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * Internal definitions shared by the DTK VTE compatibility modules.
 *
 * Nothing in this header is installed. The emulation core is libvterm (MIT,
 * vendored under vte/libvterm); everything here is original DTK code.
 */
#ifndef DTK_VTE_PRIVATE_H
#define DTK_VTE_PRIVATE_H

#include <gtk/gtk.h>
#include <gio/gio.h>
#include <glib.h>

#include <termios.h>
#include <sys/types.h>

#include "vterm.h"
#include "vterm_keycodes.h"

#include "vte/vte.h"

G_BEGIN_DECLS

/* ------------------------------------------------------------------ */
/* History rows                                                        */
/* ------------------------------------------------------------------ */

typedef struct {
	VTermScreenCell *cells; /* owned, capacity cap */
	int cols;               /* used cells stored */
	int cap;                /* allocated cells */
	gboolean continuation;
} VteRow;

typedef struct {
	gboolean has_color;
	GdkRGBA color;
} VteOptColor;

/* ------------------------------------------------------------------ */
/* VtePty private state                                               */
/* ------------------------------------------------------------------ */

typedef struct {
	int master_fd;
	VtePtyFlags flags;
	GSubprocess *subprocess; /* owned ref to most recent spawned child */
} VtePtyPrivate;

VtePtyPrivate *vte_pty_get_priv(VtePty *pty);
VtePtyFlags vte_pty_get_flags(VtePty *pty);
int vte_pty_dup_slave(VtePty *pty, GError **error);
void vte_pty_set_subprocess(VtePty *pty, GSubprocess *sub);
GSubprocess *vte_pty_ref_subprocess(VtePty *pty);
void vte_pty_shutdown_fd(VtePty *pty);

/* ------------------------------------------------------------------ */
/* VteTerminal private state                                          */
/* ------------------------------------------------------------------ */

typedef struct {
	VteTerminal *term; /* back-pointer, valid while instance is alive */
	/* libvterm core */
	VTerm *vt;
	VTermState *state;
	VTermScreen *screen;

	/* grid / metrics */
	int rows;
	int cols;
	int font_size;      /* requested font pixel size */
	int base_cell_w;    /* unscaled font cell width */
	int base_cell_h;    /* unscaled font cell height */
	int base_advance;   /* glyph advance for run batching */
	gboolean run_batch; /* cell width matches font advance */
	double font_scale;
	double cell_width_scale;
	double cell_height_scale;
	int cell_w;
	int cell_h;
	int padding;

	/* scrollback history: row 0 is the oldest retained line */
	VteRow *history;
	guint history_len;
	guint history_cap;
	guint history_head; /* physical index of logical row 0 */
	glong scrollback_lines;
	glong scroll_offset;
	gboolean rewrap_on_resize;

	/* selection in combined buffer coordinates (history + screen) */
	gboolean has_sel;
	gboolean selecting;
	long sel_start_row;      /* resolved inclusive start cell */
	long sel_start_col;
	long sel_end_row;        /* resolved inclusive end cell */
	long sel_end_col;
	long sel_anchor_row;     /* raw press origin cell */
	long sel_anchor_col;
	long sel_cursor_row;     /* raw drag/selection cursor cell */
	long sel_cursor_col;
	int sel_mode;            /* 0 = char, 1 = word, 2 = line */
	gboolean sel_block;      /* rectangular/block selection */
	gboolean selecting_had_delta;
	gint64 last_click_time_us;
	int last_click_col;
	int last_click_row;
	int click_count;
	guint autoscroll_timer_id;
	int autoscroll_dir;      /* -1 up, +1 down, 0 none */
	double pointer_x;
	double pointer_y;

	/* pointer tracking for mouse reporting */
	int mouse_row;
	int mouse_col;
	gboolean mouse_pressed;

	/* colors */
	GdkRGBA fg;
	GdkRGBA bg;
	GdkRGBA bold_color;
	GdkRGBA cursor_color;
	GdkRGBA cursor_fg;
	GdkRGBA highlight_bg;
	GdkRGBA highlight_fg;
	VteOptColor opt_bold;
	VteOptColor opt_cursor;
	VteOptColor opt_cursor_fg;
	VteOptColor opt_highlight_bg;
	VteOptColor opt_highlight_fg;
	GdkRGBA palette[256];
	guint palette_count;

	/* options */
	gboolean allow_bold;
	gboolean bold_is_bright;
	gboolean allow_hyperlink;
	gboolean audible_bell;
	gboolean scroll_on_output;
	gboolean scroll_on_keystroke;
	gboolean scroll_on_insert;
	gboolean mouse_autohide;
	gboolean input_enabled;
	gboolean clear_background;
	gboolean enable_bidi;
	gboolean enable_shaping;
	gboolean enable_a11y;
	gboolean enable_fallback_scrolling;
	gboolean scroll_unit_is_pixels;
	gboolean enable_legacy_osc777;
	gboolean enable_sixel;
	gboolean in_feed;
	gboolean cursor_moved_pending;
	gboolean xfill;
	gboolean yfill;
	gboolean suppress_legacy_signals;
	VteAlign xalign;
	VteAlign yalign;
	VteCursorBlinkMode cursor_blink_mode;
	VteCursorShape cursor_shape;
	VteTextBlinkMode text_blink_mode;
	VteEraseBinding backspace_binding;
	VteEraseBinding delete_binding;
	char *word_char_exceptions;

	/* opaque compatibility pointers */
	const PangoFontDescription *font_desc;
	const cairo_font_options_t *font_options;
	char *font_family;
	char *font_desc_family; /* extracted from font_desc (Pango) */
	int font_desc_size_px;
	GMenuModel *context_menu_model;
	GtkWidget *context_menu;
	GtkWidget *active_context_menu;

	/* regex search / match state */
	VteRegex *search_regex;
	guint32 search_flags;
	gboolean search_wrap_around;
	GPtrArray *matches;      /* VteMatch* owned */
	int next_match_tag;
	int hover_match_tag;
	long hover_match_start_row;
	long hover_match_start_col;
	long hover_match_end_row;
	long hover_match_end_col;
	char *hover_match_text;

	/* OSC 8 hyperlink spans (combined buffer coordinates) */
	GPtrArray *hyperlinks;   /* VteHyperlinkSpan* owned */
	gboolean osc8_active;
	char *osc8_uri;
	long osc8_start_row;
	long osc8_start_col;

	/* OSC 52 selection transfer */
	char *selection_buf;
	GString *osc52_buf;
	guint32 osc52_mask;
	gboolean osc52_valid;

	/* termprop values */
	GHashTable *termprop_values; /* int id -> VteTermpropValue* owned */
	GArray *pending_termprops;   /* int ids changed per batch */
	GString *osc666_buf;

	/* termprop state */
	gboolean cursor_visible;
	gboolean vt_cursor_blink;
	gboolean vt_cursor_shape_set;
	gboolean alt_screen;
	int vt_mouse_mode;
	guint32 vt_cursor_shape;

	/* OSC / titles */
	GString *osc_buf;
	GString *title_frag;
	GString *icon_frag;
	int osc_cmd;
	gboolean osc_active;
	char *window_title;
	char *icon_title;
	char *current_directory_uri;
	char *current_file_uri;

	/* PTY */
	VtePty *pty; /* owned ref */
	int pty_fd;   /* borrowed from pty, or -1 */
	GSource *pty_source;
	gpointer pty_tag;
	guint8 *write_buf;
	gsize write_len;
	gsize write_cap;
	gsize write_off;

	/* child process watch */
	GSubprocess *child;
	GPid child_pid;
	gboolean child_exited_emitted;
	gboolean eof_emitted;
	void *child_waiter; /* VteChildWaiter* owned by async callback */
	guint reap_timer_id;
	GPid external_pid;

	/* cursor/text blink timer */
	guint blink_timer_id;
	gboolean blink_phase;

	/* row scratch buffers for snapshot runs/cells */
	char *row_buf;
	gsize row_buf_cap;
	VTermScreenCell *row_cells;
	guint row_cells_cap;
	GdkRGBA *row_fg;
	GdkRGBA *row_bg;
	guint8 *row_flags;
	guint row_style_cap;

	/* Sixel image overlay (DTK extension) */
	GPtrArray *sixel_images; /* VteSixelImage* owned */
	GString *sixel_dcs;      /* pending DCS capture */
	int sixel_scan_state;    /* 0 normal, 1 ESC, 2 DCS */

	gboolean disposed;
} VteTerminalPrivate;

/* Regex match entry. */
typedef struct {
	int tag;
	VteRegex *regex; /* owned ref */
	guint32 flags;
	char *cursor_name;
} VteMatch;

/* OSC 8 hyperlink span in combined buffer coordinates (inclusive cells). */
typedef struct {
	long start_row;
	long start_col;
	long end_row;
	long end_col;
	char *uri;
} VteHyperlinkSpan;

/* Termprop value storage. */
typedef struct {
	VtePropertyType type;
	gboolean set;
	gboolean bool_value;
	gint64 int_value;
	guint64 uint_value;
	double double_value;
	GdkRGBA rgba;
	char *string;
	GBytes *bytes;
	GUri *uri;
} VteTermpropValue;

VteTerminalPrivate *vte_tp(VteTerminal *terminal);

/* ---- history / buffer helpers (vte-terminal.c) ---- */
void vte_priv_history_clear(VteTerminalPrivate *p);
void vte_priv_history_push(VteTerminalPrivate *p, int cols, const VTermScreenCell *cells,
			   gboolean continuation);
gboolean vte_priv_history_pop(VteTerminalPrivate *p, int cols, VTermScreenCell *cells);
void vte_priv_history_trim(VteTerminalPrivate *p, guint max_lines);
void vte_priv_get_cell(VteTerminalPrivate *p, long combined_row, int col,
		       VTermScreenCell *out);
void vte_priv_get_row(VteTerminalPrivate *p, long combined_row, VTermScreenCell *out);
void vte_priv_clear_selection(VteTerminalPrivate *p);
void vte_priv_emit_selection_changed(VteTerminalPrivate *p);
void vte_priv_queue_redraw(VteTerminalPrivate *p);
void vte_priv_cursor_moved(VteTerminalPrivate *p);
void vte_priv_recompute_selection(VteTerminalPrivate *p, gboolean emit);
void vte_priv_get_match_span_at(VteTerminalPrivate *p, long crow, int col,
				long *srow, int *scol, long *erow, int *ecol,
				int *tag, char **text);
char *vte_priv_check_hyperlink_at(VteTerminalPrivate *p, long crow, int col);
void vte_priv_set_termprop_uri(VteTerminalPrivate *p, int id, const char *uri);
void vte_priv_set_termprop_string(VteTerminalPrivate *p, int id, const char *value);
void vte_priv_init_termprops(VteTerminalPrivate *p);
void vte_priv_free_termprops(VteTerminalPrivate *p);
void vte_priv_emit_termprop_changed(VteTerminalPrivate *p, int id);
gboolean vte_priv_search_find(VteTerminalPrivate *p, gboolean backward);
char *vte_priv_check_match_at_internal(VteTerminalPrivate *p, long crow, int col, int *tag,
				      long *start_row, int *start_col, long *end_row,
				      int *end_col);
void vte_priv_clear_hyperlinks(VteTerminalPrivate *p);
void vte_terminal_real_copy_clipboard(VteTerminal *terminal);
void vte_terminal_real_paste_clipboard(VteTerminal *terminal);
gboolean vte_priv_termprop_info_by_name(const char *name, int *id, VtePropertyType *type,
					VtePropertyFlags *flags);
gboolean vte_priv_termprop_info_by_id(int id, VtePropertyType *type, VtePropertyFlags *flags);
int vte_priv_termprop_lookup_id(const char *name);
gboolean vte_terminal_real_termprops_changed(VteTerminal *terminal, const int *props, int n_props);
gboolean vte_regex_is_search(const VteRegex *regex);
void *vte_regex_get_code(const VteRegex *regex);

/* ---- Sixel (vte-sixel.c) ---- */
void vte_priv_sixel_init(VteTerminalPrivate *p);
void vte_priv_sixel_free(VteTerminalPrivate *p);
void vte_priv_sixel_clear(VteTerminalPrivate *p);
void vte_priv_sixel_trim(VteTerminalPrivate *p, guint drop);
void vte_priv_sixel_snapshot(VteTerminalPrivate *p, GtkSnapshot *snapshot, int ox, int oy);
void vte_priv_feed_input(VteTerminal *terminal, const char *data, gsize len);

/* ---- metrics / colors / rendering (vte-render.c) ---- */
void vte_priv_init_metrics_and_colors(VteTerminalPrivate *p);
void vte_priv_update_font_metrics(VteTerminalPrivate *p);
void vte_priv_recompute_metrics(VteTerminalPrivate *p);
void vte_priv_resolve_color(const VteTerminalPrivate *p, const VTermColor *col,
			    gboolean foreground, gboolean bold, GdkRGBA *out);
void vte_priv_cell_colors(const VteTerminalPrivate *p, const VTermScreenCell *cell,
			  gboolean selected, GdkRGBA *fg, GdkRGBA *bg);
void vte_priv_snapshot(VteTerminal *terminal, GtkSnapshot *snapshot);
void vte_priv_fill_default_palette(GdkRGBA palette[16]);

/* ---- terminal internals shared with pty/input code ---- */
void vte_priv_set_scroll_offset(VteTerminalPrivate *p, glong offset);
void vte_priv_scroll(VteTerminalPrivate *p, glong delta);
void vte_priv_apply_pty_size(VteTerminalPrivate *p);
void vte_priv_start_blink_timer(VteTerminalPrivate *p);
void vte_priv_stop_blink_timer(VteTerminalPrivate *p);

/* Internal synchronous PTY spawn shared by deprecated spawn_sync. */
gboolean vte_pty_spawn_sync_internal(VtePty *pty, const char *working_directory,
				     const char *const *argv, const char *const *envv,
				     GSpawnFlags spawn_flags, GSpawnChildSetupFunc child_setup,
				     gpointer child_setup_data,
				     GDestroyNotify child_setup_data_destroy, int timeout,
				     GPid *child_pid, GError **error);

G_END_DECLS

#endif /* DTK_VTE_PRIVATE_H */
