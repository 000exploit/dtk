/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK Virtual Keyboard: portable on-screen keyboard widget for recovery,
 * kiosk and terminal UIs. DTK extension (namespace DtkVirtualKeyboard /
 * dtk_virtual_keyboard_*); not part of upstream GTK.
 */
#ifndef __DTK_VIRTUAL_KEYBOARD_H__
#define __DTK_VIRTUAL_KEYBOARD_H__

#include <gtk/gtk.h>

/**
 * SECTION:gtkvirtualkeyboard
 * @title: DtkVirtualKeyboard
 * @short_description: On-screen keyboard widget with text, numeric, symbol and terminal layouts
 *
 * #DtkVirtualKeyboard is a portable, CPU-rendered on-screen keyboard
 * widget. It can be placed in the `osk` layer of a #DtkShell (as
 * an application recovery shell does) or used standalone inside any container.
 *
 * The keyboard provides four layouts: %DTK_VIRTUAL_KEYBOARD_LAYOUT_TEXT
 * (lower/upper QWERTY), %DTK_VIRTUAL_KEYBOARD_LAYOUT_NUMBERS (digits,
 * operators and common punctuation), %DTK_VIRTUAL_KEYBOARD_LAYOUT_SYMBOLS
 * (second symbol page) and %DTK_VIRTUAL_KEYBOARD_LAYOUT_TERMINAL (Esc, Ctrl,
 * Alt, Tab, Home, End, Del, arrows, digits, letters, Shift, Backspace,
 * Space and Enter). Keys are non-focusable custom widgets styled through
 * the CSS classes `.keyboard`, `.keyboard-row`, `.keyboard-key`,
 * `.keyboard-key-special`, `.keyboard-alt-popup` and `.keyboard-chip`;
 * theme tokens exist for both dark and light variants and follow the
 * active accent color.
 *
 * Shift toggles temporary shift; a second shift tap within 350 ms or a
 * long press toggles caps lock. Effective uppercase is
 * `shift XOR caps_lock`; pressing shift while caps lock is active clears
 * caps lock. After a character is emitted temporary shift is cleared.
 * Ctrl and Alt are sticky one-shot modifiers in the terminal layout.
 *
 * Keys with alternate characters show an inline alternate strip on long
 * press (450 ms by default). The first alternate is selected initially;
 * sliding horizontally selects another chip and releasing commits the
 * selected alternate. Backspace repeats while held after the repeat delay
 * (400 ms, 60 ms interval by default) using a frame-clock timer.
 *
 * Input is routed to an explicit target set with
 * dtk_virtual_keyboard_set_target(), otherwise to a custom key handler set
 * with dtk_virtual_keyboard_set_key_handler(), otherwise to the currently
 * focused widget of the root. #GtkEditable (GtkEntry/GtkSearchEntry),
 * #GtkTextView and VteTerminal (resolved dynamically when libvte-2.91-gtk4
 * is loaded, via vte_terminal_feed_child()) are supported. The keyboard
 * never grabs keyboard focus; clicking keys preserves the focused target.
 * If no target or handler consumes the key, ::key-pressed is still
 * emitted.
 *
 * Since: 1.0
 */

G_BEGIN_DECLS

/**
 * DTK_TYPE_VIRTUAL_KEYBOARD:
 *
 * Gets the #GType of #DtkVirtualKeyboard.
 *
 * Since: 1.0
 */
#define DTK_TYPE_VIRTUAL_KEYBOARD (dtk_virtual_keyboard_get_type())
/**
 * DTK_VIRTUAL_KEYBOARD_TYPE:
 *
 * Alias for %DTK_TYPE_VIRTUAL_KEYBOARD.
 *
 * Since: 1.0
 */
#define DTK_VIRTUAL_KEYBOARD_TYPE DTK_TYPE_VIRTUAL_KEYBOARD
/**
 * dtk_virtual_keyboard_get_type:
 *
 * Returns the #GType identifier for #DtkVirtualKeyboard.
 *
 * Returns: the #GType of #DtkVirtualKeyboard
 *
 * Since: 1.0
 */
DTK_PUBLIC GType dtk_virtual_keyboard_get_type(void);
/**
 * DtkVirtualKeyboard:
 *
 * On-screen keyboard widget.
 *
 * Since: 1.0
 */
G_DECLARE_DERIVABLE_TYPE(DtkVirtualKeyboard, dtk_virtual_keyboard, DTK, VIRTUAL_KEYBOARD,
			 GtkWidget)

/**
 * DtkVirtualKeyboardLayout:
 * @DTK_VIRTUAL_KEYBOARD_LAYOUT_TEXT: lower/upper QWERTY text layout (4 rows)
 * @DTK_VIRTUAL_KEYBOARD_LAYOUT_NUMBERS: digits, operators and punctuation (4 rows)
 * @DTK_VIRTUAL_KEYBOARD_LAYOUT_SYMBOLS: second symbol/currency page (4 rows)
 * @DTK_VIRTUAL_KEYBOARD_LAYOUT_TERMINAL: terminal layout with special keys and digits (6 rows)
 *
 * Keyboard layout pages.
 *
 * Since: 1.0
 */
typedef enum {
	DTK_VIRTUAL_KEYBOARD_LAYOUT_TEXT,
	DTK_VIRTUAL_KEYBOARD_LAYOUT_NUMBERS,
	DTK_VIRTUAL_KEYBOARD_LAYOUT_SYMBOLS,
	DTK_VIRTUAL_KEYBOARD_LAYOUT_TERMINAL
} DtkVirtualKeyboardLayout;

/**
 * DtkVirtualKeyboardKeyHandler:
 * @keyboard: the #DtkVirtualKeyboard
 * @keyval: the GDK keyval of the activated key (Unicode keysym for alternates)
 * @state: #GdkModifierType bitmask (shift/caps/ctrl/alt sticky state)
 * @text: (nullable): UTF-8 text produced by the key, or an empty string
 * @user_data: data passed to dtk_virtual_keyboard_set_key_handler()
 *
 * Callback invoked before routing a key to the target widget. Returning
 * %TRUE consumes the key (target widget routing is skipped); returning
 * %FALSE lets normal target routing proceed. ::key-pressed and
 * ::key-released are emitted in both cases.
 *
 * Returns: %TRUE if the key was consumed
 *
 * Since: 1.0
 */
typedef gboolean (*DtkVirtualKeyboardKeyHandler)(DtkVirtualKeyboard *keyboard, guint keyval,
						GdkModifierType state, const char *text,
						gpointer user_data);

/**
 * DtkVirtualKeyboardClass:
 * @parent_class: parent class
 * @padding: reserved for future expansion
 *
 * Class structure of #DtkVirtualKeyboard. The class is derivable so
 * applications can subclass the keyboard.
 *
 * Since: 1.0
 */
struct _DtkVirtualKeyboardClass {
	GtkWidgetClass parent_class;

	gpointer padding[8];
};

/**
 * dtk_virtual_keyboard_new:
 *
 * Creates a new #DtkVirtualKeyboard in the text layout. The widget is
 * initially visible (shown) and expands horizontally to fill its parent;
 * call dtk_virtual_keyboard_hide() or place it in a shell OSK layer to
 * control visibility.
 *
 * Returns: (transfer full): the new #DtkVirtualKeyboard as a #GtkWidget
 *
 * Since: 1.0
 */
DTK_PUBLIC GtkWidget *dtk_virtual_keyboard_new(void);

/**
 * dtk_virtual_keyboard_set_layout:
 * @self: a #DtkVirtualKeyboard
 * @layout: the new #DtkVirtualKeyboardLayout
 *
 * Switches the keyboard layout, rebuilds the key rows and emits
 * ::layout-changed. Shift/Ctrl/Alt are cleared; caps lock is preserved.
 *
 * Since: 1.0
 */
DTK_PUBLIC void dtk_virtual_keyboard_set_layout(DtkVirtualKeyboard *self,
						DtkVirtualKeyboardLayout layout);
/**
 * dtk_virtual_keyboard_get_layout:
 * @self: a #DtkVirtualKeyboard
 *
 * Returns the current layout.
 *
 * Returns: the #DtkVirtualKeyboardLayout
 *
 * Since: 1.0
 */
DTK_PUBLIC DtkVirtualKeyboardLayout dtk_virtual_keyboard_get_layout(DtkVirtualKeyboard *self);

/**
 * dtk_virtual_keyboard_set_shift:
 * @self: a #DtkVirtualKeyboard
 * @shift: whether temporary shift is active
 *
 * Sets temporary shift and updates key labels/states.
 *
 * Since: 1.0
 */
DTK_PUBLIC void dtk_virtual_keyboard_set_shift(DtkVirtualKeyboard *self, gboolean shift);
/**
 * dtk_virtual_keyboard_get_shift:
 * @self: a #DtkVirtualKeyboard
 *
 * Returns whether temporary shift is active.
 *
 * Returns: %TRUE if shift is active
 *
 * Since: 1.0
 */
DTK_PUBLIC gboolean dtk_virtual_keyboard_get_shift(DtkVirtualKeyboard *self);
/**
 * dtk_virtual_keyboard_set_caps_lock:
 * @self: a #DtkVirtualKeyboard
 * @caps_lock: whether caps lock is active
 *
 * Sets caps lock and updates key labels/states.
 *
 * Since: 1.0
 */
DTK_PUBLIC void dtk_virtual_keyboard_set_caps_lock(DtkVirtualKeyboard *self, gboolean caps_lock);
/**
 * dtk_virtual_keyboard_get_caps_lock:
 * @self: a #DtkVirtualKeyboard
 *
 * Returns whether caps lock is active.
 *
 * Returns: %TRUE if caps lock is active
 *
 * Since: 1.0
 */
DTK_PUBLIC gboolean dtk_virtual_keyboard_get_caps_lock(DtkVirtualKeyboard *self);

/**
 * dtk_virtual_keyboard_set_target:
 * @self: a #DtkVirtualKeyboard
 * @target: (nullable): explicit input target widget, or %NULL to use the focused widget
 *
 * Sets an explicit input target. The keyboard keeps a weak reference, so
 * destroying the target clears it automatically. When %NULL, the focused
 * widget of the keyboard's root is used.
 *
 * Since: 1.0
 */
DTK_PUBLIC void dtk_virtual_keyboard_set_target(DtkVirtualKeyboard *self, GtkWidget *target);
/**
 * dtk_virtual_keyboard_get_target:
 * @self: a #DtkVirtualKeyboard
 *
 * Returns the explicit input target, or %NULL.
 *
 * Returns: (transfer none) (nullable): the target widget
 *
 * Since: 1.0
 */
DTK_PUBLIC GtkWidget *dtk_virtual_keyboard_get_target(DtkVirtualKeyboard *self);

/**
 * dtk_virtual_keyboard_set_key_handler:
 * @self: a #DtkVirtualKeyboard
 * @handler: (nullable): key handler callback, or %NULL to clear
 * @user_data: user data for @handler
 * @destroy: (nullable): destroy notify for @user_data
 *
 * Installs a custom key handler that runs before target routing. Returning
 * %TRUE from the handler consumes the key.
 *
 * Since: 1.0
 */
DTK_PUBLIC void dtk_virtual_keyboard_set_key_handler(DtkVirtualKeyboard *self,
						     DtkVirtualKeyboardKeyHandler handler,
						     gpointer user_data,
						     GDestroyNotify destroy);

/**
 * dtk_virtual_keyboard_set_scale:
 * @self: a #DtkVirtualKeyboard
 * @scale: UI scale factor (clamped to 0.5..4.0)
 *
 * Sets the DPI/UI scale used for key minimum sizes, spacing, padding and
 * alternate chips. CSS colors/fonts still come from the theme.
 *
 * Since: 1.0
 */
DTK_PUBLIC void dtk_virtual_keyboard_set_scale(DtkVirtualKeyboard *self, double scale);
/**
 * dtk_virtual_keyboard_get_scale:
 * @self: a #DtkVirtualKeyboard
 *
 * Returns the UI scale factor.
 *
 * Returns: the scale factor
 *
 * Since: 1.0
 */
DTK_PUBLIC double dtk_virtual_keyboard_get_scale(DtkVirtualKeyboard *self);

/**
 * dtk_virtual_keyboard_set_repeat_delay:
 * @self: a #DtkVirtualKeyboard
 * @delay_ms: delay before backspace auto-repeat starts, in milliseconds
 *
 * Sets the backspace repeat initial delay (default 400 ms; 0 disables
 * auto-repeat).
 *
 * Since: 1.0
 */
DTK_PUBLIC void dtk_virtual_keyboard_set_repeat_delay(DtkVirtualKeyboard *self, guint delay_ms);
/**
 * dtk_virtual_keyboard_get_repeat_delay:
 * @self: a #DtkVirtualKeyboard
 *
 * Returns the backspace repeat initial delay in milliseconds.
 *
 * Returns: the delay in milliseconds
 *
 * Since: 1.0
 */
DTK_PUBLIC guint dtk_virtual_keyboard_get_repeat_delay(DtkVirtualKeyboard *self);
/**
 * dtk_virtual_keyboard_set_repeat_interval:
 * @self: a #DtkVirtualKeyboard
 * @interval_ms: interval between repeated backspaces, in milliseconds
 *
 * Sets the backspace repeat interval (default 60 ms, clamped to at least
 * 1 ms when repeat is active).
 *
 * Since: 1.0
 */
DTK_PUBLIC void dtk_virtual_keyboard_set_repeat_interval(DtkVirtualKeyboard *self,
							 guint interval_ms);
/**
 * dtk_virtual_keyboard_get_repeat_interval:
 * @self: a #DtkVirtualKeyboard
 *
 * Returns the backspace repeat interval in milliseconds.
 *
 * Returns: the interval in milliseconds
 *
 * Since: 1.0
 */
DTK_PUBLIC guint dtk_virtual_keyboard_get_repeat_interval(DtkVirtualKeyboard *self);
/**
 * dtk_virtual_keyboard_set_long_press_delay:
 * @self: a #DtkVirtualKeyboard
 * @delay_ms: long-press delay in milliseconds
 *
 * Sets the delay before an alternate-key strip (or caps lock for the
 * shift key) activates (default 450 ms).
 *
 * Since: 1.0
 */
DTK_PUBLIC void dtk_virtual_keyboard_set_long_press_delay(DtkVirtualKeyboard *self,
							  guint delay_ms);
/**
 * dtk_virtual_keyboard_get_long_press_delay:
 * @self: a #DtkVirtualKeyboard
 *
 * Returns the long-press delay in milliseconds.
 *
 * Returns: the delay in milliseconds
 *
 * Since: 1.0
 */
DTK_PUBLIC guint dtk_virtual_keyboard_get_long_press_delay(DtkVirtualKeyboard *self);

/**
 * dtk_virtual_keyboard_set_hide_with_hardware_keyboard:
 * @self: a #DtkVirtualKeyboard
 * @hide: whether physical key presses should hide the keyboard
 *
 * Enables optional auto-hide when dtk_virtual_keyboard_handle_hardware_key()
 * receives a physical key press while the keyboard is visible (default
 * %FALSE).
 *
 * Since: 1.0
 */
DTK_PUBLIC void dtk_virtual_keyboard_set_hide_with_hardware_keyboard(DtkVirtualKeyboard *self,
								     gboolean hide);
/**
 * dtk_virtual_keyboard_get_hide_with_hardware_keyboard:
 * @self: a #DtkVirtualKeyboard
 *
 * Returns whether physical key presses hide the keyboard.
 *
 * Returns: %TRUE if auto-hide is enabled
 *
 * Since: 1.0
 */
DTK_PUBLIC gboolean dtk_virtual_keyboard_get_hide_with_hardware_keyboard(
	DtkVirtualKeyboard *self);
/**
 * dtk_virtual_keyboard_handle_hardware_key:
 * @self: a #DtkVirtualKeyboard
 * @event: a #GdkEvent key event
 *
 * Helper for hardware keyboard events. If auto-hide is enabled and @event
 * is a physical key press while the keyboard is visible, hides the
 * keyboard and returns %TRUE. Physical keys otherwise continue to be
 * handled by the application/focused widget normally and %FALSE is
 * returned.
 *
 * Returns: %TRUE if the event was handled by hiding the keyboard
 *
 * Since: 1.0
 */
DTK_PUBLIC gboolean dtk_virtual_keyboard_handle_hardware_key(DtkVirtualKeyboard *self,
							     GdkEvent *event);

/**
 * dtk_virtual_keyboard_set_animate:
 * @self: a #DtkVirtualKeyboard
 * @animate: whether show/hide slide animation is enabled
 *
 * Enables or disables the show/hide slide animation (enabled by default;
 * disabled immediately when DTK animations are disabled or the widget is
 * unmapped).
 *
 * Since: 1.0
 */
DTK_PUBLIC void dtk_virtual_keyboard_set_animate(DtkVirtualKeyboard *self, gboolean animate);
/**
 * dtk_virtual_keyboard_get_animate:
 * @self: a #DtkVirtualKeyboard
 *
 * Returns whether the show/hide animation is enabled.
 *
 * Returns: %TRUE if animation is enabled
 *
 * Since: 1.0
 */
DTK_PUBLIC gboolean dtk_virtual_keyboard_get_animate(DtkVirtualKeyboard *self);

/**
 * dtk_virtual_keyboard_show:
 * @self: a #DtkVirtualKeyboard
 *
 * Shows the keyboard (sliding in when animation is enabled and mapped).
 * Emits ::visibility-changed when the logical visible state changes.
 *
 * Since: 1.0
 */
DTK_PUBLIC void dtk_virtual_keyboard_show(DtkVirtualKeyboard *self);
/**
 * dtk_virtual_keyboard_hide:
 * @self: a #DtkVirtualKeyboard
 *
 * Hides the keyboard (sliding out when animation is enabled and mapped).
 * Emits ::visibility-changed when the logical visible state changes.
 *
 * Since: 1.0
 */
DTK_PUBLIC void dtk_virtual_keyboard_hide(DtkVirtualKeyboard *self);
/**
 * dtk_virtual_keyboard_toggle:
 * @self: a #DtkVirtualKeyboard
 *
 * Toggles keyboard visibility.
 *
 * Since: 1.0
 */
DTK_PUBLIC void dtk_virtual_keyboard_toggle(DtkVirtualKeyboard *self);
/**
 * dtk_virtual_keyboard_get_visible:
 * @self: a #DtkVirtualKeyboard
 *
 * Returns the logical visible (shown) state. During a hide animation this
 * becomes %FALSE immediately while dtk_virtual_keyboard_get_reveal_progress()
 * decreases toward 0.
 *
 * Returns: %TRUE if the keyboard is shown
 *
 * Since: 1.0
 */
DTK_PUBLIC gboolean dtk_virtual_keyboard_get_visible(DtkVirtualKeyboard *self);
/**
 * dtk_virtual_keyboard_get_reveal_progress:
 * @self: a #DtkVirtualKeyboard
 *
 * Returns the show/hide slide progress (0 hidden .. 1 fully revealed) used
 * by the frame-clock animation and deterministic tests.
 *
 * Returns: the reveal progress
 *
 * Since: 1.0
 */
DTK_PUBLIC double dtk_virtual_keyboard_get_reveal_progress(DtkVirtualKeyboard *self);

/**
 * dtk_virtual_keyboard_send_key:
 * @self: a #DtkVirtualKeyboard
 * @keyval: GDK keyval to synthesize
 * @state: #GdkModifierType modifiers for the synthetic key
 * @text: (nullable): UTF-8 text to deliver, or %NULL to derive it from @keyval
 *
 * Synthetically activates a key through the same signal/handler/target
 * routing path as a tapped key, without changing shift/layout state.
 * Useful for tests and application shortcuts.
 *
 * Returns: %TRUE if the key was routed or emitted
 *
 * Since: 1.0
 */
DTK_PUBLIC gboolean dtk_virtual_keyboard_send_key(DtkVirtualKeyboard *self, guint keyval,
						  GdkModifierType state, const char *text);
/**
 * dtk_virtual_keyboard_activate_key:
 * @self: a #DtkVirtualKeyboard
 * @keyval: base GDK keyval of a key in the current layout
 *
 * Activates the layout key matching @keyval as if it had been clicked
 * (including shift/caps double-tap, backspace, layout switch, enter, etc.).
 * Special action keyvals use the standard GDK keysyms for Shift_L,
 * BackSpace, Return, Escape, Tab, Home, End, Delete, Control_L, Alt_L and
 * arrows; layout/hide keys use DTK private keyvals (not required by
 * applications, which should use dtk_virtual_keyboard_set_layout()/hide()).
 *
 * Returns: %TRUE if a key was found and activated
 *
 * Since: 1.0
 */
DTK_PUBLIC gboolean dtk_virtual_keyboard_activate_key(DtkVirtualKeyboard *self, guint keyval);

/**
 * dtk_virtual_keyboard_get_n_rows:
 * @self: a #DtkVirtualKeyboard
 *
 * Returns the number of key rows in the current layout.
 *
 * Returns: the row count
 *
 * Since: 1.0
 */
DTK_PUBLIC guint dtk_virtual_keyboard_get_n_rows(DtkVirtualKeyboard *self);
/**
 * dtk_virtual_keyboard_get_n_keys:
 * @self: a #DtkVirtualKeyboard
 * @row: row index
 *
 * Returns the number of key widgets in @row (spacers are not counted).
 *
 * Returns: the key count, or 0 if @row is out of range
 *
 * Since: 1.0
 */
DTK_PUBLIC guint dtk_virtual_keyboard_get_n_keys(DtkVirtualKeyboard *self, guint row);
/**
 * dtk_virtual_keyboard_get_key_label:
 * @self: a #DtkVirtualKeyboard
 * @keyval: base GDK keyval of the key
 *
 * Returns the currently displayed label of the key matching @keyval
 * (reflects shift/caps lock and layout changes). The string is owned by
 * the keyboard and valid until the next layout/label change.
 *
 * Returns: (transfer none) (nullable): the displayed label, or %NULL
 *
 * Since: 1.0
 */
DTK_PUBLIC const char *dtk_virtual_keyboard_get_key_label(DtkVirtualKeyboard *self,
							  guint keyval);
/**
 * dtk_virtual_keyboard_get_key_bounds:
 * @self: a #DtkVirtualKeyboard
 * @keyval: base GDK keyval of the key
 * @bounds: (out): return location for the key bounds in keyboard coordinates
 *
 * Returns the current allocated bounds of the key matching @keyval
 * relative to the keyboard widget. Primarily useful for deterministic
 * pointer tests and custom overlays.
 *
 * Returns: %TRUE if the key was found and has a non-empty allocation
 *
 * Since: 1.0
 */
DTK_PUBLIC gboolean dtk_virtual_keyboard_get_key_bounds(DtkVirtualKeyboard *self, guint keyval,
							GdkRectangle *bounds);
/**
 * dtk_virtual_keyboard_get_preferred_height:
 * @self: a #DtkVirtualKeyboard
 *
 * Returns the full height of the keyboard for the current layout and
 * scale, including padding and row spacing. Shells use this to reserve
 * space for the keyboard without waiting for layout.
 *
 * Returns: the preferred height in logical pixels
 *
 * Since: 1.0
 */
DTK_PUBLIC int dtk_virtual_keyboard_get_preferred_height(DtkVirtualKeyboard *self);

G_END_DECLS

#endif /* __DTK_VIRTUAL_KEYBOARD_H__ */
