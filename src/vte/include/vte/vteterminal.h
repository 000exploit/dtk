/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK VTE compatibility layer — VteTerminal widget.
 *
 * Public API subset compatible with libvte 0.84 (vte-2.91-gtk4). The widget
 * is implemented with DTK GTK/GDK/GSK and the MIT-licensed libvterm core; it
 * does not depend on Pango, Cairo, upstream libvte or GTK.
 */
#ifndef __VTE_TERMINAL_H__
#define __VTE_TERMINAL_H__

#if !defined(__VTE_VTE_H_INSIDE__) && !defined(VTE_COMPILATION)
#error "Only <vte/vte.h> can be included directly."
#endif

#include <stdint.h>

#include <glib.h>
#include <gio/gio.h>
#include <gtk/gtk.h>

#include "vtemacros.h"
#include "vteenums.h"
#include "vtepty.h"

G_BEGIN_DECLS

/**
 * SECTION:vteterminal
 * @title: VteTerminal
 * @short_description: Terminal emulator widget
 *
 * #VteTerminal is a #GtkWidget subclass that emulates an xterm-compatible
 * terminal using libvterm and renders its cell grid with the DTK toolkit.
 * The widget can be fed bytes directly with vte_terminal_feed() or connected
 * to a child process on a pseudo-terminal with vte_terminal_spawn_async().
 * The supported API is the source-compatible libvte 0.84 subset documented
 * in this header; Pango/Cairo based font metrics and Sixel images are not
 * available.
 */

/* Opaque types used by upstream-compatible signatures. They are deliberately
 * forward-declared only: DTK has no Pango or Cairo dependency. */
/**
 * PangoFontDescription:
 *
 * Opaque forward declaration for signature compatibility with libvte; DTK
 * never dereferences it.
 */
typedef struct _PangoFontDescription PangoFontDescription;
/**
 * cairo_font_options_t:
 *
 * Opaque forward declaration for signature compatibility with libvte; DTK
 * stores the pointer without inspecting it.
 */
typedef struct _cairo_font_options cairo_font_options_t;
/**
 * VteEventContext:
 *
 * Opaque context for an input event delivered to a terminal signal handler.
 */
typedef struct _VteEventContext VteEventContext;
#define VTE_TYPE_EVENT_CONTEXT (vte_event_context_get_type())

/**
 * VTE_TYPE_TERMINAL:
 *
 * Gets the #GType of #VteTerminal.
 */
#define VTE_TYPE_TERMINAL (vte_terminal_get_type())
/**
 * VTE_TERMINAL:
 * @obj: an object
 *
 * Casts @obj to #VteTerminal.
 */
#define VTE_TERMINAL(obj) (G_TYPE_CHECK_INSTANCE_CAST((obj), VTE_TYPE_TERMINAL, VteTerminal))
/**
 * VTE_TERMINAL_CLASS:
 * @klass: a class structure
 *
 * Casts @klass to #VteTerminalClass.
 */
#define VTE_TERMINAL_CLASS(klass) \
	(G_TYPE_CHECK_CLASS_CAST((klass), VTE_TYPE_TERMINAL, VteTerminalClass))
/**
 * VTE_IS_TERMINAL:
 * @obj: an object
 *
 * Checks whether @obj is a #VteTerminal.
 */
#define VTE_IS_TERMINAL(obj) (G_TYPE_CHECK_INSTANCE_TYPE((obj), VTE_TYPE_TERMINAL))
/**
 * VTE_IS_TERMINAL_CLASS:
 * @klass: a class structure
 *
 * Checks whether @klass is a #VteTerminalClass.
 */
#define VTE_IS_TERMINAL_CLASS(klass) \
	(G_TYPE_CHECK_CLASS_TYPE((klass), VTE_TYPE_TERMINAL))
/**
 * VTE_TERMINAL_GET_CLASS:
 * @obj: a #VteTerminal
 *
 * Gets the class structure of @obj.
 */
#define VTE_TERMINAL_GET_CLASS(obj) \
	(G_TYPE_INSTANCE_GET_CLASS((obj), VTE_TYPE_TERMINAL, VteTerminalClass))

/**
 * VteTerminal:
 * @widget: the parent #GtkWidget
 *
 * The terminal widget instance. Its only public member is the parent
 * #GtkWidget; all state is private.
 */
typedef struct _VteTerminal VteTerminal;
/**
 * VteTerminalClass:
 * @parent_class: parent widget class
 * @eof: default handler for the `eof` signal
 * @child_exited: default handler for `child-exited`
 * @encoding_changed: default handler for `encoding-changed`
 * @char_size_changed: default handler for `char-size-changed`
 * @window_title_changed: default handler for `window-title-changed`
 * @icon_title_changed: default handler for `icon-title-changed`
 * @selection_changed: default handler for `selection-changed`
 * @contents_changed: default handler for `contents-changed`
 * @cursor_moved: default handler for `cursor-moved`
 * @commit: default handler for `commit`
 * @copy_clipboard: default handler for `copy-clipboard`
 * @paste_clipboard: default handler for `paste-clipboard`
 * @bell: default handler for `bell`
 * @increase_font_size: default handler for `increase-font-size`
 * @decrease_font_size: default handler for `decrease-font-size`
 * @deiconify_window: default handler for `deiconify-window` (unused)
 * @iconify_window: default handler for `iconify-window` (unused)
 * @raise_window: default handler for `raise-window` (unused)
 * @lower_window: default handler for `lower-window` (unused)
 * @refresh_window: default handler for `refresh-window` (unused)
 * @restore_window: default handler for `restore-window` (unused)
 * @maximize_window: default handler for `maximize-window` (unused)
 * @resize_window: default handler for `resize-window` (unused)
 * @move_window: default handler for `move-window` (unused)
 * @setup_context_menu: default handler for `setup-context-menu` (unused)
 * @termprops_changed: default handler for `termprops-changed` (unused)
 * @termprop_changed: default handler for `termprop-changed` (unused)
 * @_padding: reserved for ABI-compatible future vfunc slots
 * @priv: reserved class private pointer
 *
 * Class structure for #VteTerminal, laid out like upstream VTE 0.84.
 */
typedef struct _VteTerminalClass VteTerminalClass;
/**
 * VteTerminalClassPrivate:
 *
 * Opaque class-private data pointer kept for structure compatibility.
 */
typedef struct _VteTerminalClassPrivate VteTerminalClassPrivate;

struct _VteTerminal {
	GtkWidget widget;
};

struct _VteTerminalClass {
	GtkWidgetClass parent_class;

	void (*eof)(VteTerminal *terminal);
	void (*child_exited)(VteTerminal *terminal, int status);
	void (*encoding_changed)(VteTerminal *terminal);
	void (*char_size_changed)(VteTerminal *terminal, guint char_width, guint char_height);
	void (*window_title_changed)(VteTerminal *terminal);
	void (*icon_title_changed)(VteTerminal *terminal);
	void (*selection_changed)(VteTerminal *terminal);
	void (*contents_changed)(VteTerminal *terminal);
	void (*cursor_moved)(VteTerminal *terminal);
	void (*commit)(VteTerminal *terminal, const gchar *text, guint size);

	void (*deiconify_window)(VteTerminal *terminal);
	void (*iconify_window)(VteTerminal *terminal);
	void (*raise_window)(VteTerminal *terminal);
	void (*lower_window)(VteTerminal *terminal);
	void (*refresh_window)(VteTerminal *terminal);
	void (*restore_window)(VteTerminal *terminal);
	void (*maximize_window)(VteTerminal *terminal);
	void (*resize_window)(VteTerminal *terminal, guint width, guint height);
	void (*move_window)(VteTerminal *terminal, guint x, guint y);

	void (*increase_font_size)(VteTerminal *terminal);
	void (*decrease_font_size)(VteTerminal *terminal);

	void (*copy_clipboard)(VteTerminal *terminal);
	void (*paste_clipboard)(VteTerminal *terminal);
	void (*bell)(VteTerminal *terminal);

	void (*setup_context_menu)(VteTerminal *terminal, VteEventContext const *context);
	gboolean (*termprops_changed)(VteTerminal *terminal, const int *props, int n_props);
	void (*termprop_changed)(VteTerminal *terminal, const char *prop);

	gpointer _padding[13];
	VteTerminalClassPrivate *priv;
};

/**
 * vte_terminal_get_type:
 *
 * Registers and returns the #GType of #VteTerminal.
 *
 * Returns: the #GType
 */
_VTE_PUBLIC GType vte_terminal_get_type(void);

/**
 * vte_terminal_new:
 *
 * Creates a new terminal widget with default 80x24 grid and 1000 lines of
 * scrollback. The returned widget has a floating reference.
 *
 * Returns: (transfer full): a new #VteTerminal
 */
_VTE_PUBLIC GtkWidget *vte_terminal_new(void) _VTE_CXX_NOEXCEPT;

/**
 * vte_terminal_pty_new_sync:
 * @terminal: a #VteTerminal
 * @flags: #VtePtyFlags
 * @cancellable: (nullable): optional #GCancellable, unused
 * @error: return location for a #GError, or %NULL
 *
 * Creates a new #VtePty sized to the terminal's current grid.
 *
 * Returns: (transfer full) (nullable): the new #VtePty, or %NULL on error
 */
_VTE_PUBLIC VtePty *vte_terminal_pty_new_sync(VteTerminal *terminal, VtePtyFlags flags,
					      GCancellable *cancellable,
					      GError **error) _VTE_CXX_NOEXCEPT
	_VTE_GNUC_NONNULL(1);

/**
 * vte_terminal_watch_child:
 * @terminal: a #VteTerminal
 * @child_pid: a child process ID previously spawned with DO_NOT_REAP_CHILD
 *
 * Watches an external child process and emits #VteTerminal::child-exited with
 * its wait status when it terminates. DTK implements this with a polling
 * timeout source (`waitpid(WNOHANG)`), because DTK GLib does not provide
 * `g_child_watch_add()`. Processes spawned through vte_terminal_spawn_async()
 * are watched with GSubprocess instead and do not use this fallback.
 */
_VTE_PUBLIC void vte_terminal_watch_child(VteTerminal *terminal,
					  GPid child_pid) _VTE_CXX_NOEXCEPT
	_VTE_GNUC_NONNULL(1);

/**
 * VteTerminalSpawnAsyncCallback:
 * @terminal: (nullable): the #VteTerminal, or %NULL if destroyed
 * @pid: the child PID on success, or -1 on error
 * @error: (nullable): a #GError on failure
 * @user_data: data passed to vte_terminal_spawn_async()
 *
 * Callback invoked asynchronously when spawning a child completes.
 */
typedef void (*VteTerminalSpawnAsyncCallback)(VteTerminal *terminal, GPid pid,
					      GError *error, gpointer user_data);

/**
 * vte_terminal_spawn_async:
 * @terminal: a #VteTerminal
 * @pty_flags: #VtePtyFlags
 * @working_directory: (nullable): child working directory, or %NULL
 * @argv: (array zero-terminated=1): program and arguments
 * @envv: (nullable) (array zero-terminated=1): environment additions
 * @spawn_flags: #GSpawnFlags plus VTE_SPAWN_* bits
 * @child_setup: (nullable): extra child setup callback
 * @child_setup_data: data for @child_setup
 * @child_setup_data_destroy: (nullable): destroy notify for @child_setup_data
 * @timeout: timeout in ms, -1 for default, or G_MAXINT
 * @cancellable: (nullable): optional #GCancellable
 * @callback: (nullable): #VteTerminalSpawnAsyncCallback
 * @user_data: data for @callback
 *
 * Allocates a PTY, spawns @argv on it with DTK #GSubprocessLauncher, attaches
 * the PTY to @terminal and starts reading its output. On success @callback is
 * called asynchronously with the child PID; the child is watched and emits
 * #VteTerminal::child-exited when it terminates. The child environment gets
 * "TERM=xterm-256color" unless overridden in @envv, and always gets
 * "COLORTERM=truecolor" and "VTE_VERSION".
 */
_VTE_PUBLIC void vte_terminal_spawn_async(VteTerminal *terminal, VtePtyFlags pty_flags,
					  const char *working_directory, char **argv,
					  char **envv, GSpawnFlags spawn_flags,
					  GSpawnChildSetupFunc child_setup,
					  gpointer child_setup_data,
					  GDestroyNotify child_setup_data_destroy,
					  int timeout, GCancellable *cancellable,
					  VteTerminalSpawnAsyncCallback callback,
					  gpointer user_data) _VTE_CXX_NOEXCEPT
	_VTE_GNUC_NONNULL(1, 4);

/**
 * vte_terminal_spawn_with_fds_async:
 * @terminal: a #VteTerminal
 * @pty_flags: #VtePtyFlags
 * @working_directory: (nullable): child working directory, or %NULL
 * @argv: (array zero-terminated=1): program and arguments
 * @envv: (nullable) (array zero-terminated=1): environment additions
 * @fds: (nullable) (array length=n_fds): descriptors to pass, ownership taken
 * @n_fds: number of entries in @fds
 * @map_fds: (nullable) (array length=n_map_fds): target descriptor numbers
 * @n_map_fds: number of entries in @map_fds
 * @spawn_flags: #GSpawnFlags plus VTE_SPAWN_* bits
 * @child_setup: (nullable): extra child setup callback
 * @child_setup_data: data for @child_setup
 * @child_setup_data_destroy: (nullable): destroy notify for @child_setup_data
 * @timeout: timeout in ms, -1 for default, or G_MAXINT
 * @cancellable: (nullable): optional #GCancellable
 * @callback: (nullable): #VteTerminalSpawnAsyncCallback
 * @user_data: data for @callback
 *
 * Like vte_terminal_spawn_async() but also maps @fds into the child process.
 */
_VTE_PUBLIC void vte_terminal_spawn_with_fds_async(VteTerminal *terminal,
						   VtePtyFlags pty_flags,
						   const char *working_directory,
						   const char *const *argv,
						   const char *const *envv,
						   int const *fds, int n_fds,
						   int const *map_fds, int n_map_fds,
						   GSpawnFlags spawn_flags,
						   GSpawnChildSetupFunc child_setup,
						   gpointer child_setup_data,
						   GDestroyNotify child_setup_data_destroy,
						   int timeout, GCancellable *cancellable,
						   VteTerminalSpawnAsyncCallback callback,
						   gpointer user_data) _VTE_CXX_NOEXCEPT
	_VTE_GNUC_NONNULL(1, 4);

/**
 * vte_terminal_feed:
 * @terminal: a #VteTerminal
 * @data: (array length=length) (element-type guint8) (nullable): bytes to parse
 * @length: number of bytes, or -1 if @data is NUL-terminated
 *
 * Feeds raw terminal output bytes into the emulator, exactly as if they were
 * read from the PTY master. Works without any spawned child.
 */
_VTE_PUBLIC void vte_terminal_feed(VteTerminal *terminal, const char *data,
				   gssize length) _VTE_CXX_NOEXCEPT
	_VTE_GNUC_NONNULL(1);

/**
 * vte_terminal_feed_child:
 * @terminal: a #VteTerminal
 * @text: bytes to send to the child
 * @length: number of bytes, or -1 if @text is NUL-terminated
 *
 * Sends bytes to the child process through the PTY master as if typed by
 * the user. Bytes are buffered when the non-blocking PTY cannot accept them
 * immediately. No-op when no PTY is attached.
 */
_VTE_PUBLIC void vte_terminal_feed_child(VteTerminal *terminal, const char *text,
					 gssize length) _VTE_CXX_NOEXCEPT
	_VTE_GNUC_NONNULL(1);

/**
 * vte_terminal_feed_child_binary:
 * @terminal: a #VteTerminal
 * @data: (array length=length) (element-type guint8): raw bytes
 * @length: number of bytes
 *
 * Sends raw binary bytes to the child process through the PTY.
 */
_VTE_PUBLIC void vte_terminal_feed_child_binary(VteTerminal *terminal,
						const guint8 *data,
						gsize length) _VTE_CXX_NOEXCEPT
	_VTE_GNUC_NONNULL(1);

/**
 * vte_terminal_copy_clipboard_format:
 * @terminal: a #VteTerminal
 * @format: #VteFormat to export
 *
 * Copies the current selection to the GDK clipboard. For %VTE_FORMAT_HTML
 * the DTK clipboard has text-only support, so plain text is placed on the
 * clipboard; HTML export is available from the text getters.
 */
_VTE_PUBLIC void vte_terminal_copy_clipboard_format(VteTerminal *terminal,
						    VteFormat format) _VTE_CXX_NOEXCEPT
	_VTE_GNUC_NONNULL(1);

/**
 * vte_terminal_paste_clipboard:
 * @terminal: a #VteTerminal
 *
 * Reads text from the GDK clipboard and sends it to the child, wrapped in
 * bracketed-paste markers when mode 2004 is active.
 */
_VTE_PUBLIC void vte_terminal_paste_clipboard(VteTerminal *terminal) _VTE_CXX_NOEXCEPT
	_VTE_GNUC_NONNULL(1);

/**
 * vte_terminal_paste_text:
 * @terminal: a #VteTerminal
 * @text: UTF-8 text to paste
 *
 * Pastes @text into the terminal as keyboard input, applying bracketed-paste
 * markers when enabled. Newlines are normalized to carriage returns.
 */
_VTE_PUBLIC void vte_terminal_paste_text(VteTerminal *terminal,
					 const char *text) _VTE_CXX_NOEXCEPT
	_VTE_GNUC_NONNULL(1);

/**
 * vte_terminal_copy_primary:
 * @terminal: a #VteTerminal
 *
 * Copies the current selection to the primary clipboard. DTK has one
 * clipboard per display, so this writes the same GDK clipboard as
 * vte_terminal_copy_clipboard_format().
 */
_VTE_PUBLIC void vte_terminal_copy_primary(VteTerminal *terminal) _VTE_CXX_NOEXCEPT
	_VTE_GNUC_NONNULL(1);

/**
 * vte_terminal_paste_primary:
 * @terminal: a #VteTerminal
 *
 * Pastes from the primary clipboard. DTK maps this to the same GDK clipboard
 * used by vte_terminal_paste_clipboard().
 */
_VTE_PUBLIC void vte_terminal_paste_primary(VteTerminal *terminal) _VTE_CXX_NOEXCEPT
	_VTE_GNUC_NONNULL(1);

/**
 * vte_terminal_select_all:
 * @terminal: a #VteTerminal
 *
 * Selects the entire scrollback and visible screen.
 */
_VTE_PUBLIC void vte_terminal_select_all(VteTerminal *terminal) _VTE_CXX_NOEXCEPT
	_VTE_GNUC_NONNULL(1);

/**
 * vte_terminal_unselect_all:
 * @terminal: a #VteTerminal
 *
 * Clears the current selection.
 */
_VTE_PUBLIC void vte_terminal_unselect_all(VteTerminal *terminal) _VTE_CXX_NOEXCEPT
	_VTE_GNUC_NONNULL(1);

/**
 * vte_terminal_set_word_char_exceptions:
 * @terminal: a #VteTerminal
 * @exceptions: string of non-alphanumeric word characters, or %NULL
 *
 * Stores the word-character exception string. Word selection is not
 * implemented in DTK; the string is kept for API compatibility.
 */
_VTE_PUBLIC void vte_terminal_set_word_char_exceptions(VteTerminal *terminal,
						       const char *exceptions) _VTE_CXX_NOEXCEPT
	_VTE_GNUC_NONNULL(1);

/**
 * vte_terminal_get_word_char_exceptions:
 * @terminal: a #VteTerminal
 *
 * Returns the stored word-character exception string.
 *
 * Returns: (transfer none) (nullable): the exception string
 */
_VTE_PUBLIC const char *vte_terminal_get_word_char_exceptions(VteTerminal *terminal) _VTE_CXX_NOEXCEPT
	_VTE_GNUC_NONNULL(1);

/**
 * vte_terminal_set_size:
 * @terminal: a #VteTerminal
 * @columns: new column count (clamped to 1..65535)
 * @rows: new row count (clamped to 1..65535)
 *
 * Resizes the terminal grid. Calls `vterm_set_size()`, updates the PTY
 * window size (SIGWINCH) and requests a relayout/redraw.
 */
_VTE_PUBLIC void vte_terminal_set_size(VteTerminal *terminal, glong columns,
				       glong rows) _VTE_CXX_NOEXCEPT
	_VTE_GNUC_NONNULL(1);

/**
 * vte_terminal_set_font_scale:
 * @terminal: a #VteTerminal
 * @scale: positive scale factor for the cell metrics
 *
 * Sets the font scale used to derive cell width/height from the base cell
 * metric. DTK scales cell spacing; the built-in 8x16 bitmap glyphs are not
 * resampled.
 */
_VTE_PUBLIC void vte_terminal_set_font_scale(VteTerminal *terminal,
					     gdouble scale) _VTE_CXX_NOEXCEPT
	_VTE_GNUC_NONNULL(1);

/**
 * vte_terminal_get_font_scale:
 * @terminal: a #VteTerminal
 *
 * Returns the current font scale factor.
 *
 * Returns: the scale factor
 */
_VTE_PUBLIC gdouble vte_terminal_get_font_scale(VteTerminal *terminal) _VTE_CXX_NOEXCEPT
	_VTE_GNUC_NONNULL(1);

/**
 * vte_terminal_set_font_options:
 * @terminal: a #VteTerminal
 * @font_options: (nullable): opaque Cairo font options pointer, or %NULL
 *
 * Stores the pointer for API compatibility. DTK has no Cairo font backend;
 * the value is otherwise unused.
 */
_VTE_PUBLIC void vte_terminal_set_font_options(VteTerminal *terminal,
					       const cairo_font_options_t *font_options)
	_VTE_CXX_NOEXCEPT _VTE_GNUC_NONNULL(1);

/**
 * vte_terminal_get_font_options:
 * @terminal: a #VteTerminal
 *
 * Returns the pointer previously stored by
 * vte_terminal_set_font_options().
 *
 * Returns: (transfer none) (nullable): the stored opaque pointer
 */
_VTE_PUBLIC const cairo_font_options_t *vte_terminal_get_font_options(VteTerminal *terminal)
	_VTE_CXX_NOEXCEPT _VTE_GNUC_NONNULL(1);

/**
 * vte_terminal_set_cell_width_scale:
 * @terminal: a #VteTerminal
 * @scale: positive horizontal cell-scale multiplier
 *
 * Additional horizontal spacing multiplier applied to the cell width.
 */
_VTE_PUBLIC void vte_terminal_set_cell_width_scale(VteTerminal *terminal,
						   double scale) _VTE_CXX_NOEXCEPT
	_VTE_GNUC_NONNULL(1);

/**
 * vte_terminal_get_cell_width_scale:
 * @terminal: a #VteTerminal
 *
 * Returns the horizontal cell-scale multiplier.
 *
 * Returns: the multiplier
 */
_VTE_PUBLIC double vte_terminal_get_cell_width_scale(VteTerminal *terminal) _VTE_CXX_NOEXCEPT
	_VTE_GNUC_NONNULL(1);

/**
 * vte_terminal_set_cell_height_scale:
 * @terminal: a #VteTerminal
 * @scale: positive vertical cell-scale multiplier
 *
 * Additional vertical spacing multiplier applied to the cell height.
 */
_VTE_PUBLIC void vte_terminal_set_cell_height_scale(VteTerminal *terminal,
						    double scale) _VTE_CXX_NOEXCEPT
	_VTE_GNUC_NONNULL(1);

/**
 * vte_terminal_get_cell_height_scale:
 * @terminal: a #VteTerminal
 *
 * Returns the vertical cell-scale multiplier.
 *
 * Returns: the multiplier
 */
_VTE_PUBLIC double vte_terminal_get_cell_height_scale(VteTerminal *terminal) _VTE_CXX_NOEXCEPT
	_VTE_GNUC_NONNULL(1);

/**
 * vte_terminal_set_text_blink_mode:
 * @terminal: a #VteTerminal
 * @text_blink_mode: #VteTextBlinkMode
 *
 * Selects when SGR-blink text is allowed to blink. DTK stores the mode and
 * blinks matching glyphs with the cursor timer when enabled.
 */
_VTE_PUBLIC void vte_terminal_set_text_blink_mode(VteTerminal *terminal,
						  VteTextBlinkMode text_blink_mode)
	_VTE_CXX_NOEXCEPT _VTE_GNUC_NONNULL(1);

/**
 * vte_terminal_get_text_blink_mode:
 * @terminal: a #VteTerminal
 *
 * Returns the text blink mode.
 *
 * Returns: the #VteTextBlinkMode
 */
_VTE_PUBLIC VteTextBlinkMode vte_terminal_get_text_blink_mode(VteTerminal *terminal)
	_VTE_CXX_NOEXCEPT _VTE_GNUC_NONNULL(1);

/**
 * vte_terminal_set_audible_bell:
 * @terminal: a #VteTerminal
 * @is_audible: whether BEL should be treated as audible
 *
 * Stores the bell preference; DTK never produces audio and emits the `bell`
 * signal regardless.
 */
_VTE_PUBLIC void vte_terminal_set_audible_bell(VteTerminal *terminal,
					       gboolean is_audible) _VTE_CXX_NOEXCEPT
	_VTE_GNUC_NONNULL(1);

/**
 * vte_terminal_get_audible_bell:
 * @terminal: a #VteTerminal
 *
 * Returns whether the audible bell preference is set.
 *
 * Returns: %TRUE if audible bell is enabled
 */
_VTE_PUBLIC gboolean vte_terminal_get_audible_bell(VteTerminal *terminal) _VTE_CXX_NOEXCEPT
	_VTE_GNUC_NONNULL(1);

/**
 * vte_terminal_set_scroll_on_output:
 * @terminal: a #VteTerminal
 * @scroll: whether to jump to the bottom on new output
 *
 * Sets whether new output scrolls the viewport back to the bottom when the
 * user had scrolled into scrollback.
 */
_VTE_PUBLIC void vte_terminal_set_scroll_on_output(VteTerminal *terminal,
						   gboolean scroll) _VTE_CXX_NOEXCEPT
	_VTE_GNUC_NONNULL(1);

/**
 * vte_terminal_get_scroll_on_output:
 * @terminal: a #VteTerminal
 *
 * Returns the scroll-on-output setting.
 *
 * Returns: %TRUE if enabled
 */
_VTE_PUBLIC gboolean vte_terminal_get_scroll_on_output(VteTerminal *terminal) _VTE_CXX_NOEXCEPT
	_VTE_GNUC_NONNULL(1);

/**
 * vte_terminal_set_scroll_on_insert:
 * @terminal: a #VteTerminal
 * @scroll: whether to scroll on insert
 *
 * Stores the scroll-on-insert compatibility setting.
 */
_VTE_PUBLIC void vte_terminal_set_scroll_on_insert(VteTerminal *terminal,
						   gboolean scroll) _VTE_CXX_NOEXCEPT
	_VTE_GNUC_NONNULL(1);

/**
 * vte_terminal_get_scroll_on_insert:
 * @terminal: a #VteTerminal
 *
 * Returns the scroll-on-insert setting.
 *
 * Returns: %TRUE if enabled
 */
_VTE_PUBLIC gboolean vte_terminal_get_scroll_on_insert(VteTerminal *terminal) _VTE_CXX_NOEXCEPT
	_VTE_GNUC_NONNULL(1);

/**
 * vte_terminal_set_scroll_on_keystroke:
 * @terminal: a #VteTerminal
 * @scroll: whether key input jumps to the bottom
 *
 * Sets whether keyboard input scrolls the viewport to the bottom.
 */
_VTE_PUBLIC void vte_terminal_set_scroll_on_keystroke(VteTerminal *terminal,
						      gboolean scroll) _VTE_CXX_NOEXCEPT
	_VTE_GNUC_NONNULL(1);

/**
 * vte_terminal_get_scroll_on_keystroke:
 * @terminal: a #VteTerminal
 *
 * Returns the scroll-on-keystroke setting.
 *
 * Returns: %TRUE if enabled
 */
_VTE_PUBLIC gboolean vte_terminal_get_scroll_on_keystroke(VteTerminal *terminal) _VTE_CXX_NOEXCEPT
	_VTE_GNUC_NONNULL(1);

/**
 * vte_terminal_set_enable_fallback_scrolling:
 * @terminal: a #VteTerminal
 * @enable: whether alternate scrolling is allowed
 *
 * Stores the compatibility setting; scrolling is always handled internally.
 */
_VTE_PUBLIC void vte_terminal_set_enable_fallback_scrolling(VteTerminal *terminal,
							    gboolean enable) _VTE_CXX_NOEXCEPT
	_VTE_GNUC_NONNULL(1);

/**
 * vte_terminal_get_enable_fallback_scrolling:
 * @terminal: a #VteTerminal
 *
 * Returns the fallback-scrolling setting.
 *
 * Returns: %TRUE if enabled
 */
_VTE_PUBLIC gboolean vte_terminal_get_enable_fallback_scrolling(VteTerminal *terminal)
	_VTE_CXX_NOEXCEPT _VTE_GNUC_NONNULL(1);

/**
 * vte_terminal_set_scroll_unit_is_pixels:
 * @terminal: a #VteTerminal
 * @enable: whether scroll units are pixels
 *
 * Stores the compatibility setting; DTK scrolls by cell rows.
 */
_VTE_PUBLIC void vte_terminal_set_scroll_unit_is_pixels(VteTerminal *terminal,
							gboolean enable) _VTE_CXX_NOEXCEPT
	_VTE_GNUC_NONNULL(1);

/**
 * vte_terminal_get_scroll_unit_is_pixels:
 * @terminal: a #VteTerminal
 *
 * Returns the scroll-unit-is-pixels setting.
 *
 * Returns: %TRUE if pixel units are requested
 */
_VTE_PUBLIC gboolean vte_terminal_get_scroll_unit_is_pixels(VteTerminal *terminal)
	_VTE_CXX_NOEXCEPT _VTE_GNUC_NONNULL(1);

/**
 * vte_terminal_set_color_bold:
 * @terminal: a #VteTerminal
 * @bold: (nullable): bold/bright color, or %NULL to restore default
 *
 * Sets the color used for bold text and bright ANSI colors when
 * bold-is-bright is effectively applied.
 */
_VTE_PUBLIC void vte_terminal_set_color_bold(VteTerminal *terminal,
					     const GdkRGBA *bold) _VTE_CXX_NOEXCEPT
	_VTE_GNUC_NONNULL(1);

/**
 * vte_terminal_set_color_foreground:
 * @terminal: a #VteTerminal
 * @foreground: default foreground color
 *
 * Sets the default foreground color.
 */
_VTE_PUBLIC void vte_terminal_set_color_foreground(VteTerminal *terminal,
						   const GdkRGBA *foreground) _VTE_CXX_NOEXCEPT
	_VTE_GNUC_NONNULL(1, 2);

/**
 * vte_terminal_set_color_background:
 * @terminal: a #VteTerminal
 * @background: default background color
 *
 * Sets the default background color.
 */
_VTE_PUBLIC void vte_terminal_set_color_background(VteTerminal *terminal,
						   const GdkRGBA *background) _VTE_CXX_NOEXCEPT
	_VTE_GNUC_NONNULL(1, 2);

/**
 * vte_terminal_set_color_cursor:
 * @terminal: a #VteTerminal
 * @cursor_background: (nullable): cursor color, or %NULL for default
 *
 * Sets the cursor color (used for block/underline/bar cursor and as default
 * highlight background fallback).
 */
_VTE_PUBLIC void vte_terminal_set_color_cursor(VteTerminal *terminal,
					       const GdkRGBA *cursor_background) _VTE_CXX_NOEXCEPT
	_VTE_GNUC_NONNULL(1);

/**
 * vte_terminal_set_color_cursor_foreground:
 * @terminal: a #VteTerminal
 * @cursor_foreground: (nullable): glyph color under the block cursor
 *
 * Sets the foreground color used when the cursor is drawn over a glyph.
 */
_VTE_PUBLIC void vte_terminal_set_color_cursor_foreground(VteTerminal *terminal,
							  const GdkRGBA *cursor_foreground)
	_VTE_CXX_NOEXCEPT _VTE_GNUC_NONNULL(1);

/**
 * vte_terminal_set_color_highlight:
 * @terminal: a #VteTerminal
 * @highlight_background: (nullable): selection background color
 *
 * Sets the selection highlight background color.
 */
_VTE_PUBLIC void vte_terminal_set_color_highlight(VteTerminal *terminal,
						  const GdkRGBA *highlight_background)
	_VTE_CXX_NOEXCEPT _VTE_GNUC_NONNULL(1);

/**
 * vte_terminal_set_color_highlight_foreground:
 * @terminal: a #VteTerminal
 * @highlight_foreground: (nullable): selection foreground color
 *
 * Sets the selection highlight foreground color.
 */
_VTE_PUBLIC void vte_terminal_set_color_highlight_foreground(VteTerminal *terminal,
							     const GdkRGBA *highlight_foreground)
	_VTE_CXX_NOEXCEPT _VTE_GNUC_NONNULL(1);

/**
 * vte_terminal_set_colors:
 * @terminal: a #VteTerminal
 * @foreground: (nullable): default foreground, or %NULL for default
 * @background: (nullable): default background, or %NULL for default
 * @palette: (nullable) (array length=palette_size): ANSI palette entries
 * @palette_size: number of entries in @palette (typically 16 or 256)
 *
 * Sets default colors and up to 256 palette entries. Indexed colors beyond
 * @palette_size fall back to the built-in 16-color/256-color palette.
 */
_VTE_PUBLIC void vte_terminal_set_colors(VteTerminal *terminal,
					 const GdkRGBA *foreground,
					 const GdkRGBA *background,
					 const GdkRGBA *palette,
					 gsize palette_size) _VTE_CXX_NOEXCEPT
	_VTE_GNUC_NONNULL(1);

/**
 * vte_terminal_set_default_colors:
 * @terminal: a #VteTerminal
 *
 * Restores the built-in default foreground, background, cursor, highlight
 * and 16-color palette.
 */
_VTE_PUBLIC void vte_terminal_set_default_colors(VteTerminal *terminal) _VTE_CXX_NOEXCEPT
	_VTE_GNUC_NONNULL(1);

/**
 * vte_terminal_set_cursor_blink_mode:
 * @terminal: a #VteTerminal
 * @mode: #VteCursorBlinkMode
 *
 * Sets the cursor blink mode. %VTE_CURSOR_BLINK_SYSTEM is treated as off in
 * DTK because there is no desktop settings portal.
 */
_VTE_PUBLIC void vte_terminal_set_cursor_blink_mode(VteTerminal *terminal,
						    VteCursorBlinkMode mode) _VTE_CXX_NOEXCEPT
	_VTE_GNUC_NONNULL(1);

/**
 * vte_terminal_get_cursor_blink_mode:
 * @terminal: a #VteTerminal
 *
 * Returns the cursor blink mode.
 *
 * Returns: the #VteCursorBlinkMode
 */
_VTE_PUBLIC VteCursorBlinkMode vte_terminal_get_cursor_blink_mode(VteTerminal *terminal)
	_VTE_CXX_NOEXCEPT _VTE_GNUC_NONNULL(1);

/**
 * vte_terminal_set_cursor_shape:
 * @terminal: a #VteTerminal
 * @shape: #VteCursorShape
 *
 * Sets the cursor shape.
 */
_VTE_PUBLIC void vte_terminal_set_cursor_shape(VteTerminal *terminal,
					       VteCursorShape shape) _VTE_CXX_NOEXCEPT
	_VTE_GNUC_NONNULL(1);

/**
 * vte_terminal_get_cursor_shape:
 * @terminal: a #VteTerminal
 *
 * Returns the cursor shape.
 *
 * Returns: the #VteCursorShape
 */
_VTE_PUBLIC VteCursorShape vte_terminal_get_cursor_shape(VteTerminal *terminal) _VTE_CXX_NOEXCEPT
	_VTE_GNUC_NONNULL(1);

/**
 * vte_terminal_set_scrollback_lines:
 * @terminal: a #VteTerminal
 * @lines: number of saved lines, or -1 for unlimited
 *
 * Sets the scrollback history limit. Existing history is trimmed immediately
 * when it exceeds the new limit.
 */
_VTE_PUBLIC void vte_terminal_set_scrollback_lines(VteTerminal *terminal,
						   glong lines) _VTE_CXX_NOEXCEPT
	_VTE_GNUC_NONNULL(1);

/**
 * vte_terminal_get_scrollback_lines:
 * @terminal: a #VteTerminal
 *
 * Returns the configured scrollback limit.
 *
 * Returns: line limit, or -1 for unlimited
 */
_VTE_PUBLIC glong vte_terminal_get_scrollback_lines(VteTerminal *terminal) _VTE_CXX_NOEXCEPT
	_VTE_GNUC_NONNULL(1);

/**
 * vte_terminal_set_font:
 * @terminal: a #VteTerminal
 * @font_desc: (nullable): opaque Pango font description, or %NULL
 *
 * Stores the opaque pointer for API compatibility. DTK cannot interpret
 * Pango font descriptions (no Pango dependency); use the DTK extensions
 * vte_terminal_set_font_size(), vte_terminal_set_font_family() and
 * vte_terminal_set_cell_size() to control metrics.
 */
_VTE_PUBLIC void vte_terminal_set_font(VteTerminal *terminal,
				       const PangoFontDescription *font_desc) _VTE_CXX_NOEXCEPT
	_VTE_GNUC_NONNULL(1);

/**
 * vte_terminal_get_font:
 * @terminal: a #VteTerminal
 *
 * Returns the opaque pointer previously passed to vte_terminal_set_font().
 *
 * Returns: (transfer none) (nullable): the stored pointer
 */
_VTE_PUBLIC const PangoFontDescription *vte_terminal_get_font(VteTerminal *terminal)
	_VTE_CXX_NOEXCEPT _VTE_GNUC_NONNULL(1);

/**
 * vte_terminal_set_bold_is_bright:
 * @terminal: a #VteTerminal
 * @bold_is_bright: whether bold text uses bright colors
 *
 * Configures libvterm bold-to-bright color mapping and palette selection.
 */
_VTE_PUBLIC void vte_terminal_set_bold_is_bright(VteTerminal *terminal,
						 gboolean bold_is_bright) _VTE_CXX_NOEXCEPT
	_VTE_GNUC_NONNULL(1);

/**
 * vte_terminal_get_bold_is_bright:
 * @terminal: a #VteTerminal
 *
 * Returns the bold-is-bright setting.
 *
 * Returns: %TRUE if enabled
 */
_VTE_PUBLIC gboolean vte_terminal_get_bold_is_bright(VteTerminal *terminal) _VTE_CXX_NOEXCEPT
	_VTE_GNUC_NONNULL(1);

/**
 * vte_terminal_set_allow_hyperlink:
 * @terminal: a #VteTerminal
 * @allow_hyperlink: whether OSC 8 hyperlinks are accepted
 *
 * Stores the compatibility setting; OSC 8 hyperlinks are not implemented.
 */
_VTE_PUBLIC void vte_terminal_set_allow_hyperlink(VteTerminal *terminal,
						  gboolean allow_hyperlink) _VTE_CXX_NOEXCEPT
	_VTE_GNUC_NONNULL(1);

/**
 * vte_terminal_get_allow_hyperlink:
 * @terminal: a #VteTerminal
 *
 * Returns the allow-hyperlink setting.
 *
 * Returns: %TRUE if enabled
 */
_VTE_PUBLIC gboolean vte_terminal_get_allow_hyperlink(VteTerminal *terminal) _VTE_CXX_NOEXCEPT
	_VTE_GNUC_NONNULL(1);

/**
 * vte_terminal_get_has_selection:
 * @terminal: a #VteTerminal
 *
 * Returns whether a non-empty text selection exists.
 *
 * Returns: %TRUE if there is a selection
 */
_VTE_PUBLIC gboolean vte_terminal_get_has_selection(VteTerminal *terminal) _VTE_CXX_NOEXCEPT
	_VTE_GNUC_NONNULL(1);

/**
 * vte_terminal_get_text_selected:
 * @terminal: a #VteTerminal
 * @format: #VteFormat
 *
 * Returns the selected text in @format.
 *
 * Returns: (transfer full) (nullable): newly allocated string, or %NULL
 */
_VTE_PUBLIC char *vte_terminal_get_text_selected(VteTerminal *terminal,
						 VteFormat format) _VTE_CXX_NOEXCEPT
	_VTE_GNUC_NONNULL(1) G_GNUC_MALLOC;

/**
 * vte_terminal_get_text_selected_full:
 * @terminal: a #VteTerminal
 * @format: #VteFormat
 * @length: (out) (optional): return location for byte length
 *
 * Like vte_terminal_get_text_selected() and stores the byte length.
 *
 * Returns: (transfer full) (nullable): newly allocated string, or %NULL
 */
_VTE_PUBLIC char *vte_terminal_get_text_selected_full(VteTerminal *terminal,
						      VteFormat format,
						      gsize *length) _VTE_CXX_NOEXCEPT
	_VTE_GNUC_NONNULL(1) G_GNUC_MALLOC;

/**
 * vte_terminal_set_backspace_binding:
 * @terminal: a #VteTerminal
 * @binding: #VteEraseBinding for Backspace
 *
 * Sets the Backspace key encoding.
 */
_VTE_PUBLIC void vte_terminal_set_backspace_binding(VteTerminal *terminal,
						    VteEraseBinding binding) _VTE_CXX_NOEXCEPT
	_VTE_GNUC_NONNULL(1);

/**
 * vte_terminal_set_delete_binding:
 * @terminal: a #VteTerminal
 * @binding: #VteEraseBinding for Delete
 *
 * Sets the Delete key encoding.
 */
_VTE_PUBLIC void vte_terminal_set_delete_binding(VteTerminal *terminal,
						 VteEraseBinding binding) _VTE_CXX_NOEXCEPT
	_VTE_GNUC_NONNULL(1);

/**
 * vte_terminal_set_enable_a11y:
 * @terminal: a #VteTerminal
 * @enable_a11y: accessibility enable flag
 *
 * Stores the compatibility flag; DTK has no AT-SPI accessibility tree.
 */
_VTE_PUBLIC void vte_terminal_set_enable_a11y(VteTerminal *terminal,
					      gboolean enable_a11y) _VTE_CXX_NOEXCEPT
	_VTE_GNUC_NONNULL(1);

/**
 * vte_terminal_get_enable_a11y:
 * @terminal: a #VteTerminal
 *
 * Returns the stored accessibility flag.
 *
 * Returns: %TRUE if enabled
 */
_VTE_PUBLIC gboolean vte_terminal_get_enable_a11y(VteTerminal *terminal) _VTE_CXX_NOEXCEPT
	_VTE_GNUC_NONNULL(1);

/**
 * vte_terminal_set_enable_bidi:
 * @terminal: a #VteTerminal
 * @enable_bidi: BiDi enable flag
 *
 * Stores the compatibility flag; DTK does not implement BiDi reordering.
 */
_VTE_PUBLIC void vte_terminal_set_enable_bidi(VteTerminal *terminal,
					      gboolean enable_bidi) _VTE_CXX_NOEXCEPT
	_VTE_GNUC_NONNULL(1);

/**
 * vte_terminal_get_enable_bidi:
 * @terminal: a #VteTerminal
 *
 * Returns the stored BiDi flag.
 *
 * Returns: %TRUE if enabled
 */
_VTE_PUBLIC gboolean vte_terminal_get_enable_bidi(VteTerminal *terminal) _VTE_CXX_NOEXCEPT
	_VTE_GNUC_NONNULL(1);

/**
 * vte_terminal_set_enable_shaping:
 * @terminal: a #VteTerminal
 * @enable_shaping: shaping enable flag
 *
 * Stores the compatibility flag; DTK uses a fixed-cell bitmap font.
 */
_VTE_PUBLIC void vte_terminal_set_enable_shaping(VteTerminal *terminal,
						 gboolean enable_shaping) _VTE_CXX_NOEXCEPT
	_VTE_GNUC_NONNULL(1);

/**
 * vte_terminal_get_enable_shaping:
 * @terminal: a #VteTerminal
 *
 * Returns the stored shaping flag.
 *
 * Returns: %TRUE if enabled
 */
_VTE_PUBLIC gboolean vte_terminal_get_enable_shaping(VteTerminal *terminal) _VTE_CXX_NOEXCEPT
	_VTE_GNUC_NONNULL(1);

/**
 * vte_terminal_set_mouse_autohide:
 * @terminal: a #VteTerminal
 * @setting: whether to hide the mouse pointer while typing
 *
 * Stores the autohide preference; DTK does not hide pointers automatically.
 */
_VTE_PUBLIC void vte_terminal_set_mouse_autohide(VteTerminal *terminal,
						 gboolean setting) _VTE_CXX_NOEXCEPT
	_VTE_GNUC_NONNULL(1);

/**
 * vte_terminal_get_mouse_autohide:
 * @terminal: a #VteTerminal
 *
 * Returns the mouse-autohide preference.
 *
 * Returns: %TRUE if enabled
 */
_VTE_PUBLIC gboolean vte_terminal_get_mouse_autohide(VteTerminal *terminal) _VTE_CXX_NOEXCEPT
	_VTE_GNUC_NONNULL(1);

/**
 * vte_terminal_reset:
 * @terminal: a #VteTerminal
 * @clear_tabstops: currently ignored (kept for compatibility)
 * @clear_history: whether to clear scrollback and selection
 *
 * Resets the terminal emulation state like RIS, optionally clearing the
 * scrollback history. The viewport returns to the bottom.
 */
_VTE_PUBLIC void vte_terminal_reset(VteTerminal *terminal, gboolean clear_tabstops,
				    gboolean clear_history) _VTE_CXX_NOEXCEPT
	_VTE_GNUC_NONNULL(1);

/**
 * vte_terminal_get_text_format:
 * @terminal: a #VteTerminal
 * @format: #VteFormat
 *
 * Returns the currently visible terminal rows in @format. In %VTE_FORMAT_HTML
 * a minimal `<pre>` document with foreground/background spans is produced.
 * Rows are separated by newlines and trailing blank cells are trimmed.
 *
 * Returns: (transfer full) (nullable): newly allocated string, or %NULL
 */
_VTE_PUBLIC char *vte_terminal_get_text_format(VteTerminal *terminal,
					       VteFormat format) _VTE_CXX_NOEXCEPT
	_VTE_GNUC_NONNULL(1) G_GNUC_MALLOC;

/**
 * vte_terminal_get_text_range_format:
 * @terminal: a #VteTerminal
 * @format: #VteFormat
 * @start_row: first buffer row (0 = oldest scrollback row)
 * @start_col: first column (inclusive)
 * @end_row: boundary row; rows before it are read in full
 * @end_col: boundary column on @end_row (exclusive; 0 means no cells there)
 * @length: (out) (optional): return location for byte length
 *
 * Extracts a rectangular range of the combined scrollback + screen buffer.
 * Row 0 is the oldest retained scrollback row and screen row 0 is at
 * `scrollback_count`; passing `start_row=0, start_col=0, end_row=<rows>,
 * end_col=0` therefore returns the whole screen with a trailing newline when
 * no scrollback exists, matching libvte's row convention. Soft-wrapped rows
 * are joined without a newline.
 *
 * Returns: (transfer full) (nullable): newly allocated string, or %NULL
 */
_VTE_PUBLIC char *vte_terminal_get_text_range_format(VteTerminal *terminal, VteFormat format,
						     glong start_row, glong start_col,
						     glong end_row, glong end_col,
						     gsize *length) _VTE_CXX_NOEXCEPT
	_VTE_GNUC_NONNULL(1) G_GNUC_MALLOC;

/**
 * vte_terminal_get_cursor_position:
 * @terminal: a #VteTerminal
 * @column: (out) (optional): return location for zero-based column
 * @row: (out) (optional): return location for zero-based row
 *
 * Returns the cursor position within the visible screen grid.
 */
_VTE_PUBLIC void vte_terminal_get_cursor_position(VteTerminal *terminal, glong *column,
						  glong *row) _VTE_CXX_NOEXCEPT
	_VTE_GNUC_NONNULL(1);

/**
 * vte_terminal_set_pty:
 * @terminal: a #VteTerminal
 * @pty: (nullable): a #VtePty, or %NULL
 *
 * Attaches @pty to the terminal and starts reading from its master fd.
 * Passing %NULL detaches the current PTY without killing a child.
 */
_VTE_PUBLIC void vte_terminal_set_pty(VteTerminal *terminal, VtePty *pty) _VTE_CXX_NOEXCEPT
	_VTE_GNUC_NONNULL(1);

/**
 * vte_terminal_get_pty:
 * @terminal: a #VteTerminal
 *
 * Returns the PTY currently attached to the terminal.
 *
 * Returns: (transfer full) (nullable): a referenced #VtePty, or %NULL
 */
_VTE_PUBLIC VtePty *vte_terminal_get_pty(VteTerminal *terminal) _VTE_CXX_NOEXCEPT
	_VTE_GNUC_NONNULL(1);

/**
 * vte_terminal_get_char_width:
 * @terminal: a #VteTerminal
 *
 * Returns the current cell width in pixels.
 *
 * Returns: cell width
 */
_VTE_PUBLIC glong vte_terminal_get_char_width(VteTerminal *terminal) _VTE_CXX_NOEXCEPT
	_VTE_GNUC_NONNULL(1);

/**
 * vte_terminal_get_char_height:
 * @terminal: a #VteTerminal
 *
 * Returns the current cell height in pixels.
 *
 * Returns: cell height
 */
_VTE_PUBLIC glong vte_terminal_get_char_height(VteTerminal *terminal) _VTE_CXX_NOEXCEPT
	_VTE_GNUC_NONNULL(1);

/**
 * vte_terminal_get_row_count:
 * @terminal: a #VteTerminal
 *
 * Returns the number of rows in the terminal grid.
 *
 * Returns: row count
 */
_VTE_PUBLIC glong vte_terminal_get_row_count(VteTerminal *terminal) _VTE_CXX_NOEXCEPT
	_VTE_GNUC_NONNULL(1);

/**
 * vte_terminal_get_column_count:
 * @terminal: a #VteTerminal
 *
 * Returns the number of columns in the terminal grid.
 *
 * Returns: column count
 */
_VTE_PUBLIC glong vte_terminal_get_column_count(VteTerminal *terminal) _VTE_CXX_NOEXCEPT
	_VTE_GNUC_NONNULL(1);

/**
 * vte_terminal_get_window_title:
 * @terminal: a #VteTerminal
 *
 * Returns the current xterm window title set via OSC 0/2.
 *
 * Returns: (transfer none) (nullable): the title string
 */
_VTE_PUBLIC const char *vte_terminal_get_window_title(VteTerminal *terminal) _VTE_CXX_NOEXCEPT
	_VTE_GNUC_NONNULL(1);

/**
 * vte_terminal_get_current_directory_uri:
 * @terminal: a #VteTerminal
 *
 * Returns the current directory URI reported via OSC 7, if any.
 *
 * Returns: (transfer none) (nullable): the URI string
 */
_VTE_PUBLIC const char *vte_terminal_get_current_directory_uri(VteTerminal *terminal)
	_VTE_CXX_NOEXCEPT _VTE_GNUC_NONNULL(1);

/**
 * vte_terminal_get_current_file_uri:
 * @terminal: a #VteTerminal
 *
 * Returns the current file URI reported via OSC 6, if any.
 *
 * Returns: (transfer none) (nullable): the URI string
 */
_VTE_PUBLIC const char *vte_terminal_get_current_file_uri(VteTerminal *terminal)
	_VTE_CXX_NOEXCEPT _VTE_GNUC_NONNULL(1);

/**
 * vte_terminal_set_input_enabled:
 * @terminal: a #VteTerminal
 * @enabled: whether keyboard/pointer input is forwarded
 *
 * Enables or disables sending user input to the child.
 */
_VTE_PUBLIC void vte_terminal_set_input_enabled(VteTerminal *terminal,
						gboolean enabled) _VTE_CXX_NOEXCEPT
	_VTE_GNUC_NONNULL(1);

/**
 * vte_terminal_get_input_enabled:
 * @terminal: a #VteTerminal
 *
 * Returns whether input forwarding is enabled.
 *
 * Returns: %TRUE if enabled
 */
_VTE_PUBLIC gboolean vte_terminal_get_input_enabled(VteTerminal *terminal) _VTE_CXX_NOEXCEPT
	_VTE_GNUC_NONNULL(1);

/**
 * vte_terminal_set_clear_background:
 * @terminal: a #VteTerminal
 * @setting: whether to paint the default background color
 *
 * Controls whether the widget clears its full allocation with the terminal
 * background before drawing cells. When %FALSE the widget content is
 * transparent between cells.
 */
_VTE_PUBLIC void vte_terminal_set_clear_background(VteTerminal *terminal,
						   gboolean setting) _VTE_CXX_NOEXCEPT
	_VTE_GNUC_NONNULL(1);

/**
 * vte_terminal_get_color_background_for_draw:
 * @terminal: a #VteTerminal
 * @color: (out): return location for the background color
 *
 * Returns the effective background color used for clearing the widget.
 */
_VTE_PUBLIC void vte_terminal_get_color_background_for_draw(VteTerminal *terminal,
							    GdkRGBA *color) _VTE_CXX_NOEXCEPT
	_VTE_GNUC_NONNULL(1, 2);

/**
 * vte_terminal_set_suppress_legacy_signals:
 * @terminal: a #VteTerminal
 *
 * Compatibility no-op that suppresses deprecated legacy signals in upstream
 * VTE; DTK never emits the window-system request signals.
 */
_VTE_PUBLIC void vte_terminal_set_suppress_legacy_signals(VteTerminal *terminal)
	_VTE_CXX_NOEXCEPT _VTE_GNUC_NONNULL(1);

/**
 * vte_terminal_write_contents_sync:
 * @terminal: a #VteTerminal
 * @stream: a #GOutputStream
 * @flags: #VteWriteFlags
 * @cancellable: (nullable): optional #GCancellable
 * @error: return location for a #GError, or %NULL
 *
 * Writes the visible terminal text to @stream as UTF-8.
 *
 * Returns: %TRUE on success
 */
_VTE_PUBLIC gboolean vte_terminal_write_contents_sync(VteTerminal *terminal,
						      GOutputStream *stream, VteWriteFlags flags,
						      GCancellable *cancellable,
						      GError **error) _VTE_CXX_NOEXCEPT
	_VTE_GNUC_NONNULL(1, 2);

/**
 * vte_terminal_set_enable_sixel:
 * @terminal: a #VteTerminal
 * @enabled: requested Sixel support
 *
 * Stores the compatibility setting; Sixel images are not implemented and
 * DCS Sixel sequences are ignored.
 */
_VTE_PUBLIC void vte_terminal_set_enable_sixel(VteTerminal *terminal,
					       gboolean enabled) _VTE_CXX_NOEXCEPT
	_VTE_GNUC_NONNULL(1);

/**
 * vte_terminal_get_enable_sixel:
 * @terminal: a #VteTerminal
 *
 * Returns %FALSE: Sixel support is not built into DTK.
 *
 * Returns: %FALSE
 */
_VTE_PUBLIC gboolean vte_terminal_get_enable_sixel(VteTerminal *terminal) _VTE_CXX_NOEXCEPT
	_VTE_GNUC_NONNULL(1);

/**
 * vte_terminal_set_xalign:
 * @terminal: a #VteTerminal
 * @align: #VteAlign
 *
 * Sets horizontal alignment of the cell grid inside the allocation.
 */
_VTE_PUBLIC void vte_terminal_set_xalign(VteTerminal *terminal, VteAlign align)
	_VTE_CXX_NOEXCEPT _VTE_GNUC_NONNULL(1);

/**
 * vte_terminal_get_xalign:
 * @terminal: a #VteTerminal
 *
 * Returns horizontal grid alignment.
 *
 * Returns: #VteAlign
 */
_VTE_PUBLIC VteAlign vte_terminal_get_xalign(VteTerminal *terminal) _VTE_CXX_NOEXCEPT
	_VTE_GNUC_NONNULL(1);

/**
 * vte_terminal_set_yalign:
 * @terminal: a #VteTerminal
 * @align: #VteAlign
 *
 * Sets vertical alignment of the cell grid inside the allocation.
 */
_VTE_PUBLIC void vte_terminal_set_yalign(VteTerminal *terminal, VteAlign align)
	_VTE_CXX_NOEXCEPT _VTE_GNUC_NONNULL(1);

/**
 * vte_terminal_get_yalign:
 * @terminal: a #VteTerminal
 *
 * Returns vertical grid alignment.
 *
 * Returns: #VteAlign
 */
_VTE_PUBLIC VteAlign vte_terminal_get_yalign(VteTerminal *terminal) _VTE_CXX_NOEXCEPT
	_VTE_GNUC_NONNULL(1);

/**
 * vte_terminal_set_xfill:
 * @terminal: a #VteTerminal
 * @fill: whether extra horizontal space is filled with columns
 *
 * Stores the compatibility setting; DTK always uses the explicit grid size.
 */
_VTE_PUBLIC void vte_terminal_set_xfill(VteTerminal *terminal, gboolean fill)
	_VTE_CXX_NOEXCEPT _VTE_GNUC_NONNULL(1);

/**
 * vte_terminal_get_xfill:
 * @terminal: a #VteTerminal
 *
 * Returns the stored xfill setting.
 *
 * Returns: %TRUE if enabled
 */
_VTE_PUBLIC gboolean vte_terminal_get_xfill(VteTerminal *terminal) _VTE_CXX_NOEXCEPT
	_VTE_GNUC_NONNULL(1);

/**
 * vte_terminal_set_yfill:
 * @terminal: a #VteTerminal
 * @fill: whether extra vertical space is filled with rows
 *
 * Stores the compatibility setting; DTK always uses the explicit grid size.
 */
_VTE_PUBLIC void vte_terminal_set_yfill(VteTerminal *terminal, gboolean fill)
	_VTE_CXX_NOEXCEPT _VTE_GNUC_NONNULL(1);

/**
 * vte_terminal_get_yfill:
 * @terminal: a #VteTerminal
 *
 * Returns the stored yfill setting.
 *
 * Returns: %TRUE if enabled
 */
_VTE_PUBLIC gboolean vte_terminal_get_yfill(VteTerminal *terminal) _VTE_CXX_NOEXCEPT
	_VTE_GNUC_NONNULL(1);

/**
 * vte_terminal_set_enable_legacy_osc777:
 * @terminal: a #VteTerminal
 * @enable: compatibility flag
 *
 * Stores the compatibility setting; OSC 777 title handling is not separate
 * from OSC 0/2 handling in DTK.
 */
_VTE_PUBLIC void vte_terminal_set_enable_legacy_osc777(VteTerminal *terminal,
						       gboolean enable) _VTE_CXX_NOEXCEPT
	_VTE_GNUC_NONNULL(1);

/**
 * vte_terminal_get_enable_legacy_osc777:
 * @terminal: a #VteTerminal
 *
 * Returns the stored OSC 777 compatibility flag.
 *
 * Returns: %TRUE if enabled
 */
_VTE_PUBLIC gboolean vte_terminal_get_enable_legacy_osc777(VteTerminal *terminal)
	_VTE_CXX_NOEXCEPT _VTE_GNUC_NONNULL(1);

/**
 * vte_terminal_set_context_menu_model:
 * @terminal: a #VteTerminal
 * @model: (nullable): a #GMenuModel, or %NULL
 *
 * Stores a referenced context menu model for compatibility; DTK does not
 * display a context menu automatically.
 */
_VTE_PUBLIC void vte_terminal_set_context_menu_model(VteTerminal *terminal,
						     GMenuModel *model) _VTE_CXX_NOEXCEPT
	_VTE_GNUC_NONNULL(1);

/**
 * vte_terminal_get_context_menu_model:
 * @terminal: a #VteTerminal
 *
 * Returns the stored context menu model.
 *
 * Returns: (transfer none) (nullable): the model
 */
_VTE_PUBLIC GMenuModel *vte_terminal_get_context_menu_model(VteTerminal *terminal)
	_VTE_CXX_NOEXCEPT _VTE_GNUC_NONNULL(1);

/**
 * vte_terminal_set_context_menu:
 * @terminal: a #VteTerminal
 * @menu: (nullable): a #GtkWidget menu, or %NULL
 *
 * Stores a referenced context menu widget for compatibility; DTK does not
 * display it automatically.
 */
_VTE_PUBLIC void vte_terminal_set_context_menu(VteTerminal *terminal,
					       GtkWidget *menu) _VTE_CXX_NOEXCEPT
	_VTE_GNUC_NONNULL(1);

/**
 * vte_terminal_get_context_menu:
 * @terminal: a #VteTerminal
 *
 * Returns the stored context menu widget.
 *
 * Returns: (transfer none) (nullable): the menu widget
 */
_VTE_PUBLIC GtkWidget *vte_terminal_get_context_menu(VteTerminal *terminal) _VTE_CXX_NOEXCEPT
	_VTE_GNUC_NONNULL(1);

/**
 * vte_terminal_get_pid:
 * @terminal: a #VteTerminal
 *
 * DTK extension: returns the PID of the child spawned on the terminal's PTY,
 * or -1 if none is known or it has already been reaped.
 *
 * Returns: child PID or -1
 */
_VTE_PUBLIC GPid vte_terminal_get_pid(VteTerminal *terminal) _VTE_CXX_NOEXCEPT
	_VTE_GNUC_NONNULL(1);

/**
 * vte_terminal_set_font_size:
 * @terminal: a #VteTerminal
 * @pixel_size: desired cell height in pixels (clamped to 6..256)
 *
 * DTK extension: sets the base cell height; the base cell width becomes half
 * the height, preserving the 8x16 aspect ratio of the built-in bitmap font.
 * Glyphs are not rescaled; larger cells add padding around the 8x16 glyph.
 */
_VTE_PUBLIC void vte_terminal_set_font_size(VteTerminal *terminal, int pixel_size)
	_VTE_CXX_NOEXCEPT _VTE_GNUC_NONNULL(1);

/**
 * vte_terminal_get_font_size:
 * @terminal: a #VteTerminal
 *
 * DTK extension: returns the base cell height in pixels.
 *
 * Returns: pixel size
 */
_VTE_PUBLIC int vte_terminal_get_font_size(VteTerminal *terminal) _VTE_CXX_NOEXCEPT
	_VTE_GNUC_NONNULL(1);

/**
 * vte_terminal_set_font_family:
 * @terminal: a #VteTerminal
 * @family: (nullable): font family name
 *
 * DTK extension: stores the requested font family for introspection and
 * emits `char-size-changed` if cell metrics changed. DTK renders with its
 * built-in monospace bitmap font and does not load system fonts.
 */
_VTE_PUBLIC void vte_terminal_set_font_family(VteTerminal *terminal, const char *family)
	_VTE_CXX_NOEXCEPT _VTE_GNUC_NONNULL(1);

/**
 * vte_terminal_get_font_family:
 * @terminal: a #VteTerminal
 *
 * DTK extension: returns the stored font family name.
 *
 * Returns: (transfer none) (nullable): the family string
 */
_VTE_PUBLIC const char *vte_terminal_get_font_family(VteTerminal *terminal) _VTE_CXX_NOEXCEPT
	_VTE_GNUC_NONNULL(1);

/**
 * vte_terminal_set_cell_size:
 * @terminal: a #VteTerminal
 * @width: base cell width in pixels (clamped to 4..256)
 * @height: base cell height in pixels (clamped to 6..256)
 *
 * DTK extension: sets the base cell metrics before font/cell scales.
 */
_VTE_PUBLIC void vte_terminal_set_cell_size(VteTerminal *terminal, int width, int height)
	_VTE_CXX_NOEXCEPT _VTE_GNUC_NONNULL(1);

/**
 * vte_terminal_scroll_to_bottom:
 * @terminal: a #VteTerminal
 *
 * DTK extension: resets the scrollback viewport offset to the live screen.
 */
_VTE_PUBLIC void vte_terminal_scroll_to_bottom(VteTerminal *terminal) _VTE_CXX_NOEXCEPT
	_VTE_GNUC_NONNULL(1);

/**
 * vte_terminal_scroll:
 * @terminal: a #VteTerminal
 * @delta: positive scrolls back into history, negative toward the live screen
 *
 * DTK extension: scrolls the scrollback viewport by @delta lines (clamped).
 * Used by tests and by toolkits without a wheel-event path to the widget.
 */
_VTE_PUBLIC void vte_terminal_scroll(VteTerminal *terminal, glong delta) _VTE_CXX_NOEXCEPT
	_VTE_GNUC_NONNULL(1);

/* ---- event context ---- */
_VTE_PUBLIC GType vte_event_context_get_type(void);
_VTE_PUBLIC GdkEvent *vte_event_context_get_event(VteEventContext const *context)
	_VTE_CXX_NOEXCEPT _VTE_GNUC_NONNULL(1);
_VTE_PUBLIC gboolean vte_event_context_get_coordinates(VteEventContext const *context,
						       double *x, double *y)
	_VTE_CXX_NOEXCEPT _VTE_GNUC_NONNULL(1);

/* ---- regex matching and search ---- */
_VTE_PUBLIC int vte_terminal_match_add_regex(VteTerminal *terminal, VteRegex *regex,
					     guint32 flags) _VTE_CXX_NOEXCEPT
	_VTE_GNUC_NONNULL(1, 2);
_VTE_PUBLIC void vte_terminal_match_set_cursor_name(VteTerminal *terminal, int tag,
						    const char *cursor_name)
	_VTE_CXX_NOEXCEPT _VTE_GNUC_NONNULL(1, 3);
_VTE_PUBLIC void vte_terminal_match_remove(VteTerminal *terminal, int tag)
	_VTE_CXX_NOEXCEPT _VTE_GNUC_NONNULL(1);
_VTE_PUBLIC void vte_terminal_match_remove_all(VteTerminal *terminal) _VTE_CXX_NOEXCEPT
	_VTE_GNUC_NONNULL(1);
_VTE_PUBLIC char *vte_terminal_check_match_at(VteTerminal *terminal, double x, double y,
					      int *tag) _VTE_CXX_NOEXCEPT
	_VTE_GNUC_NONNULL(1) G_GNUC_MALLOC;
_VTE_PUBLIC char *vte_terminal_check_hyperlink_at(VteTerminal *terminal, double x, double y)
	_VTE_CXX_NOEXCEPT _VTE_GNUC_NONNULL(1) G_GNUC_MALLOC;
_VTE_PUBLIC void vte_terminal_search_set_regex(VteTerminal *terminal, VteRegex *regex,
					       guint32 flags) _VTE_CXX_NOEXCEPT
	_VTE_GNUC_NONNULL(1);
_VTE_PUBLIC VteRegex *vte_terminal_search_get_regex(VteTerminal *terminal) _VTE_CXX_NOEXCEPT
	_VTE_GNUC_NONNULL(1);
_VTE_PUBLIC void vte_terminal_search_set_wrap_around(VteTerminal *terminal,
						     gboolean wrap_around) _VTE_CXX_NOEXCEPT
	_VTE_GNUC_NONNULL(1);
_VTE_PUBLIC gboolean vte_terminal_search_get_wrap_around(VteTerminal *terminal)
	_VTE_CXX_NOEXCEPT _VTE_GNUC_NONNULL(1);
_VTE_PUBLIC gboolean vte_terminal_search_find_previous(VteTerminal *terminal)
	_VTE_CXX_NOEXCEPT _VTE_GNUC_NONNULL(1);
_VTE_PUBLIC gboolean vte_terminal_search_find_next(VteTerminal *terminal)
	_VTE_CXX_NOEXCEPT _VTE_GNUC_NONNULL(1);

/* ---- termprops ---- */
_VTE_PUBLIC const char *vte_terminal_get_termprop_string(VteTerminal *terminal,
							  const char *prop, size_t *size)
	_VTE_CXX_NOEXCEPT _VTE_GNUC_NONNULL(1, 2);
_VTE_PUBLIC const char *vte_terminal_get_termprop_string_by_id(VteTerminal *terminal,
							       int prop, size_t *size)
	_VTE_CXX_NOEXCEPT _VTE_GNUC_NONNULL(1);
_VTE_PUBLIC char *vte_terminal_dup_termprop_string(VteTerminal *terminal, const char *prop,
						   size_t *size) _VTE_CXX_NOEXCEPT
	_VTE_GNUC_NONNULL(1, 2);
_VTE_PUBLIC char *vte_terminal_dup_termprop_string_by_id(VteTerminal *terminal, int prop,
							 size_t *size) _VTE_CXX_NOEXCEPT
	_VTE_GNUC_NONNULL(1);
_VTE_PUBLIC const guint8 *vte_terminal_get_termprop_data(VteTerminal *terminal,
							  const char *prop, size_t *size)
	_VTE_CXX_NOEXCEPT _VTE_GNUC_NONNULL(1, 2, 3);
_VTE_PUBLIC const guint8 *vte_terminal_get_termprop_data_by_id(VteTerminal *terminal,
							       int prop, size_t *size)
	_VTE_CXX_NOEXCEPT _VTE_GNUC_NONNULL(1, 3);
_VTE_PUBLIC GBytes *vte_terminal_ref_termprop_data_bytes(VteTerminal *terminal,
							  const char *prop) _VTE_CXX_NOEXCEPT
	_VTE_GNUC_NONNULL(1, 2);
_VTE_PUBLIC GBytes *vte_terminal_ref_termprop_data_bytes_by_id(VteTerminal *terminal,
							       int prop) _VTE_CXX_NOEXCEPT
	_VTE_GNUC_NONNULL(1);
_VTE_PUBLIC GUri *vte_terminal_ref_termprop_uri(VteTerminal *terminal, const char *prop)
	_VTE_CXX_NOEXCEPT _VTE_GNUC_NONNULL(1, 2);
_VTE_PUBLIC GUri *vte_terminal_ref_termprop_uri_by_id(VteTerminal *terminal, int prop)
	_VTE_CXX_NOEXCEPT _VTE_GNUC_NONNULL(1);
_VTE_PUBLIC GdkTexture *vte_terminal_ref_termprop_image_texture(VteTerminal *terminal,
								const char *prop)
	_VTE_CXX_NOEXCEPT _VTE_GNUC_NONNULL(1, 2);
_VTE_PUBLIC GdkTexture *vte_terminal_ref_termprop_image_texture_by_id(VteTerminal *terminal,
								     int prop)
	_VTE_CXX_NOEXCEPT _VTE_GNUC_NONNULL(1);
_VTE_PUBLIC gboolean vte_terminal_get_termprop_bool(VteTerminal *terminal, const char *prop,
						    gboolean *value) _VTE_CXX_NOEXCEPT
	_VTE_GNUC_NONNULL(1, 2);
_VTE_PUBLIC gboolean vte_terminal_get_termprop_bool_by_id(VteTerminal *terminal, int prop,
							  gboolean *value)
	_VTE_CXX_NOEXCEPT _VTE_GNUC_NONNULL(1);
_VTE_PUBLIC gboolean vte_terminal_get_termprop_int(VteTerminal *terminal, const char *prop,
						   gint64 *value) _VTE_CXX_NOEXCEPT
	_VTE_GNUC_NONNULL(1, 2);
_VTE_PUBLIC gboolean vte_terminal_get_termprop_int_by_id(VteTerminal *terminal, int prop,
							 gint64 *value)
	_VTE_CXX_NOEXCEPT _VTE_GNUC_NONNULL(1);
_VTE_PUBLIC gboolean vte_terminal_get_termprop_uint(VteTerminal *terminal, const char *prop,
						    guint64 *value) _VTE_CXX_NOEXCEPT
	_VTE_GNUC_NONNULL(1, 2);
_VTE_PUBLIC gboolean vte_terminal_get_termprop_uint_by_id(VteTerminal *terminal, int prop,
							  guint64 *value)
	_VTE_CXX_NOEXCEPT _VTE_GNUC_NONNULL(1);
_VTE_PUBLIC gboolean vte_terminal_get_termprop_double(VteTerminal *terminal,
						      const char *prop, double *value)
	_VTE_CXX_NOEXCEPT _VTE_GNUC_NONNULL(1, 2);
_VTE_PUBLIC gboolean vte_terminal_get_termprop_double_by_id(VteTerminal *terminal, int prop,
							    double *value)
	_VTE_CXX_NOEXCEPT _VTE_GNUC_NONNULL(1);
_VTE_PUBLIC gboolean vte_terminal_get_termprop_rgba(VteTerminal *terminal, const char *prop,
						    GdkRGBA *color) _VTE_CXX_NOEXCEPT
	_VTE_GNUC_NONNULL(1, 2);
_VTE_PUBLIC gboolean vte_terminal_get_termprop_rgba_by_id(VteTerminal *terminal, int prop,
							  GdkRGBA *color)
	_VTE_CXX_NOEXCEPT _VTE_GNUC_NONNULL(1);
_VTE_PUBLIC gboolean vte_terminal_get_termprop_value(VteTerminal *terminal,
						     const char *prop, GValue *value)
	_VTE_CXX_NOEXCEPT _VTE_GNUC_NONNULL(1, 2, 3);
_VTE_PUBLIC gboolean vte_terminal_get_termprop_value_by_id(VteTerminal *terminal,
							   int prop, GValue *value)
	_VTE_CXX_NOEXCEPT _VTE_GNUC_NONNULL(1, 3);
_VTE_PUBLIC GVariant *vte_terminal_ref_termprop_variant(VteTerminal *terminal,
							const char *prop) _VTE_CXX_NOEXCEPT
	_VTE_GNUC_NONNULL(1, 2);
_VTE_PUBLIC GVariant *vte_terminal_ref_termprop_variant_by_id(VteTerminal *terminal,
							      int prop) _VTE_CXX_NOEXCEPT
	_VTE_GNUC_NONNULL(1);
_VTE_PUBLIC void vte_terminal_reset_termprop(VteTerminal *terminal, const char *prop)
	_VTE_CXX_NOEXCEPT _VTE_GNUC_NONNULL(1, 2);
_VTE_PUBLIC void vte_terminal_reset_termprop_by_id(VteTerminal *terminal, int prop)
	_VTE_CXX_NOEXCEPT _VTE_GNUC_NONNULL(1);

G_DEFINE_AUTOPTR_CLEANUP_FUNC(VteTerminal, g_object_unref)

G_END_DECLS

#endif /* __VTE_TERMINAL_H__ */
