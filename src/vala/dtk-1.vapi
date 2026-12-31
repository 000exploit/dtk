/*
 * SPDX-License-Identifier: LGPL-2.1-or-later
 *
 * Vala bindings for DTK extensions on top of the GTK 4 API.
 *
 * Core GTK 4 classes and functions are provided by the DTK gtk4.vapi
 * (see dtk-1.deps).  This file adds the DTK-specific namespace and
 * widget/function extensions shipped by libgtk-4: DtkVirtualKeyboard,
 * DtkShell/DtkShellWindow, window screenshots and text snapshot helpers.
 */
[CCode (cheader_filename = "gtk/gtk.h", cprefix = "Dtk", lower_case_cprefix = "dtk_")]
namespace Dtk {
	/**
	 * Renders @window contents to a new #Gdk.Texture.
	 */
	[CCode (cname = "dtk_window_screenshot_texture")]
	public static Gdk.Texture? window_screenshot_texture (Gtk.Window window) throws GLib.Error;

	/**
	 * Captures @window contents and writes a PNG image to @path.
	 */
	[CCode (cname = "dtk_window_screenshot")]
	public static bool window_screenshot (Gtk.Window window, string path) throws GLib.Error;

	/**
	 * Snapshot append text.
	 */
	[CCode (cname = "dtk_snapshot_append_text")]
	public static void snapshot_append_text (Gtk.Snapshot snapshot, string text,
						 Gdk.RGBA color, float x, float y);

	/**
	 * Snapshot append text styled.
	 */
	[CCode (cname = "dtk_snapshot_append_text_styled")]
	public static void snapshot_append_text_styled (Gtk.Snapshot snapshot, string text,
							Gdk.RGBA color, float x, float y,
							int font_size, int font_weight,
							bool font_italic, bool font_monospace);

	/**
	 * Snapshot append text styled scaled.
	 */
	[CCode (cname = "dtk_snapshot_append_text_styled_scaled")]
	public static void snapshot_append_text_styled_scaled (Gtk.Snapshot snapshot, string text,
							       Gdk.RGBA color, float x, float y,
							       int font_size, int font_weight,
							       bool font_italic, bool font_monospace,
							       float scale_x, float scale_y);

	/**
	 * Snapshot append text styled family.
	 */
	[CCode (cname = "dtk_snapshot_append_text_styled_family")]
	public static void snapshot_append_text_styled_family (Gtk.Snapshot snapshot, string text,
							       Gdk.RGBA color, float x, float y,
							       int font_size, int font_weight,
							       bool font_italic, bool font_monospace,
							       string? font_family);

	/**
	 * Snapshot append text styled family scaled.
	 */
	[CCode (cname = "dtk_snapshot_append_text_styled_family_scaled")]
	public static void snapshot_append_text_styled_family_scaled (Gtk.Snapshot snapshot, string text,
								      Gdk.RGBA color, float x, float y,
								      int font_size, int font_weight,
								      bool font_italic, bool font_monospace,
								      string? font_family,
								      float scale_x, float scale_y);

	/**
	 * Text measure styled.
	 */
	[CCode (cname = "dtk_text_measure_styled")]
	public static bool text_measure_styled (int font_size, int font_weight,
						bool font_italic, bool font_monospace,
						string? text, ssize_t len,
						out int width, out int height);

	/**
	 * Text measure styled family.
	 */
	[CCode (cname = "dtk_text_measure_styled_family")]
	public static bool text_measure_styled_family (int font_size, int font_weight,
						       bool font_italic, bool font_monospace,
						       string? font_family,
						       string? text, ssize_t len,
						       out int width, out int height);

	/**
	 * Widget snapshot.
	 */
	[CCode (cname = "dtk_widget_snapshot")]
	public static void widget_snapshot (Gtk.Widget widget, Gtk.Snapshot snapshot);

	/**
	 * Keyboard layout pages for #Dtk.VirtualKeyboard.
	 */
	[CCode (cname = "DtkVirtualKeyboardLayout",
	       cprefix = "DTK_VIRTUAL_KEYBOARD_LAYOUT_", has_type_id = false)]
	public enum VirtualKeyboardLayout {
		TEXT,
		NUMBERS,
		SYMBOLS,
		TERMINAL
	}

	/**
	 * Key handler callback invoked before routing a key to the target widget.
	 * Returning true consumes the key; false lets normal routing proceed.
	 */
	[CCode (scope = "notified")]
	public delegate bool VirtualKeyboardKeyHandler (Dtk.VirtualKeyboard keyboard,
							uint keyval, Gdk.ModifierType state,
							string? text);

	/**
	 * Portable on-screen keyboard widget (check DtkVirtualKeyboard in C).
	 */
	[CCode (cname = "DtkVirtualKeyboard",
	       cheader_filename = "gtk/gtkvirtualkeyboard.h",
	       type_id = "dtk_virtual_keyboard_get_type ()")]
	public class VirtualKeyboard : Gtk.Widget {
		/**
		 * Creates a new on-screen keyboard in the text layout. It is initially
		 * visible and expands horizontally to fill its parent.
		 */
		[CCode (cname = "(DtkVirtualKeyboard *) dtk_virtual_keyboard_new")]
		public VirtualKeyboard ();

		/**
		 * Switches the keyboard layout, rebuilds the key rows and emits
		 * layout_changed.
		 */
		[CCode (cname = "dtk_virtual_keyboard_set_layout")]
		public void set_layout (Dtk.VirtualKeyboardLayout layout);

		/**
		 * Returns the layout.
		 */
		[CCode (cname = "dtk_virtual_keyboard_get_layout")]
		public Dtk.VirtualKeyboardLayout get_layout ();

		/**
		 * Sets the shift.
		 */
		[CCode (cname = "dtk_virtual_keyboard_set_shift")]
		public void set_shift (bool shift);

		/**
		 * Returns the shift.
		 */
		[CCode (cname = "dtk_virtual_keyboard_get_shift")]
		public bool get_shift ();

		/**
		 * Sets the caps lock.
		 */
		[CCode (cname = "dtk_virtual_keyboard_set_caps_lock")]
		public void set_caps_lock (bool caps_lock);

		/**
		 * Returns the caps lock.
		 */
		[CCode (cname = "dtk_virtual_keyboard_get_caps_lock")]
		public bool get_caps_lock ();

		/**
		 * Sets an explicit input target widget, or null to use the focused
		 * widget of the keyboard's root.
		 */
		[CCode (cname = "dtk_virtual_keyboard_set_target")]
		public void set_target (Gtk.Widget? target);

		/**
		 * Returns the target.
		 */
		[CCode (cname = "dtk_virtual_keyboard_get_target")]
		public unowned Gtk.Widget? get_target ();

		/**
		 * Installs a custom key handler that runs before target routing.
		 */
		[CCode (cname = "dtk_virtual_keyboard_set_key_handler")]
		public void set_key_handler ([CCode (delegate_target_pos = 1.5, destroy_notify_pos = 1.75)] owned Dtk.VirtualKeyboardKeyHandler? handler);

		/**
		 * Sets the scale.
		 */
		[CCode (cname = "dtk_virtual_keyboard_set_scale")]
		public void set_scale (double scale);

		/**
		 * Returns the scale.
		 */
		[CCode (cname = "dtk_virtual_keyboard_get_scale")]
		public double get_scale ();

		/**
		 * Sets the repeat delay.
		 */
		[CCode (cname = "dtk_virtual_keyboard_set_repeat_delay")]
		public void set_repeat_delay (uint delay_ms);

		/**
		 * Returns the repeat delay.
		 */
		[CCode (cname = "dtk_virtual_keyboard_get_repeat_delay")]
		public uint get_repeat_delay ();

		/**
		 * Sets the repeat interval.
		 */
		[CCode (cname = "dtk_virtual_keyboard_set_repeat_interval")]
		public void set_repeat_interval (uint interval_ms);

		/**
		 * Returns the repeat interval.
		 */
		[CCode (cname = "dtk_virtual_keyboard_get_repeat_interval")]
		public uint get_repeat_interval ();

		/**
		 * Sets the long press delay.
		 */
		[CCode (cname = "dtk_virtual_keyboard_set_long_press_delay")]
		public void set_long_press_delay (uint delay_ms);

		/**
		 * Returns the long press delay.
		 */
		[CCode (cname = "dtk_virtual_keyboard_get_long_press_delay")]
		public uint get_long_press_delay ();

		/**
		 * Sets the hide with hardware keyboard.
		 */
		[CCode (cname = "dtk_virtual_keyboard_set_hide_with_hardware_keyboard")]
		public void set_hide_with_hardware_keyboard (bool hide);

		/**
		 * Returns the hide with hardware keyboard.
		 */
		[CCode (cname = "dtk_virtual_keyboard_get_hide_with_hardware_keyboard")]
		public bool get_hide_with_hardware_keyboard ();

		/**
		 * Handle hardware key.
		 */
		[CCode (cname = "dtk_virtual_keyboard_handle_hardware_key")]
		public bool handle_hardware_key (Gdk.Event event);

		/**
		 * Sets the animate.
		 */
		[CCode (cname = "dtk_virtual_keyboard_set_animate")]
		public void set_animate (bool animate);

		/**
		 * Returns the animate.
		 */
		[CCode (cname = "dtk_virtual_keyboard_get_animate")]
		public bool get_animate ();

		/**
		 * Shows the keyboard (sliding in when animation is enabled).
		 */
		[CCode (cname = "dtk_virtual_keyboard_show")]
		public void show_keyboard ();

		/**
		 * Hides the keyboard (sliding out when animation is enabled).
		 */
		[CCode (cname = "dtk_virtual_keyboard_hide")]
		public void hide_keyboard ();

		/**
		 * Toggle.
		 */
		[CCode (cname = "dtk_virtual_keyboard_toggle")]
		public void toggle ();

		/**
		 * Returns the visible.
		 */
		[CCode (cname = "dtk_virtual_keyboard_get_visible")]
		public bool get_visible ();

		/**
		 * Returns the reveal progress.
		 */
		[CCode (cname = "dtk_virtual_keyboard_get_reveal_progress")]
		public double get_reveal_progress ();

		/**
		 * Synthetically activates a key through the same signal/handler/target
		 * routing path as a tapped key without changing shift/layout state.
		 */
		[CCode (cname = "dtk_virtual_keyboard_send_key")]
		public bool send_key (uint keyval, Gdk.ModifierType state, string? text);

		/**
		 * Activate key.
		 */
		[CCode (cname = "dtk_virtual_keyboard_activate_key")]
		public bool activate_key (uint keyval);

		/**
		 * Returns the n rows.
		 */
		[CCode (cname = "dtk_virtual_keyboard_get_n_rows")]
		public uint get_n_rows ();

		/**
		 * Returns the n keys.
		 */
		[CCode (cname = "dtk_virtual_keyboard_get_n_keys")]
		public uint get_n_keys (uint row);

		/**
		 * Returns the key label.
		 */
		[CCode (cname = "dtk_virtual_keyboard_get_key_label")]
		public unowned string? get_key_label (uint keyval);

		/**
		 * Returns the key bounds.
		 */
		[CCode (cname = "dtk_virtual_keyboard_get_key_bounds")]
		public bool get_key_bounds (uint keyval, out Gdk.Rectangle bounds);

		/**
		 * Returns the full keyboard height for the current layout and scale.
		 */
		[CCode (cname = "dtk_virtual_keyboard_get_preferred_height")]
		public int get_preferred_height ();

		/**
		 * Key pressed.
		 */
		public signal void key_pressed (uint keyval, uint state, string text);
		/**
		 * Key released.
		 */
		public signal void key_released (uint keyval, uint state, string text);
		/**
		 * Layout changed.
		 */
		public signal void layout_changed (int layout);
		/**
		 * Visibility changed.
		 */
		public signal void visibility_changed (bool visible);
		/**
		 * Hide requested.
		 */
		public signal void hide_requested ();
	}

	/**
	 * Flags controlling a #Dtk.Shell layer.
	 */
	[CCode (cname = "DtkShellLayerFlags",
	       cprefix = "DTK_SHELL_LAYER_", has_type_id = false)]
	[Flags]
	public enum ShellLayerFlags {
		NONE = 0,
		INPUT_TRANSPARENT = 1 << 0,
		MODAL = 1 << 1,
		NO_CLIP = 1 << 2
	}

	/**
	 * Placement mode for a shell background texture or SVG.
	 */
	[CCode (cname = "DtkShellBackgroundFit",
	       cprefix = "DTK_SHELL_BACKGROUND_", has_type_id = false)]
	public enum ShellBackgroundFit {
		STRETCH,
		COVER,
		CONTAIN,
		TILE,
		CENTER
	}

	/**
	 * Decoration/header mode for a #Dtk.ShellWindow.
	 */
	[CCode (cname = "DtkShellWindowDecoration",
	       cprefix = "DTK_SHELL_WINDOW_DECORATION_", has_type_id = false)]
	public enum ShellWindowDecoration {
		NONE,
		SIMPLE,
		CUSTOM
	}

	/**
	 * Layer/window/background shell widget (check DtkShell in C).
	 */
	[CCode (cname = "DtkShell",
	       cheader_filename = "dtk-shell/dtk-shell.h",
	       type_id = "dtk_shell_get_type ()")]
	public class Shell : Gtk.Widget {
		/**
		 * Creates a new empty shell widget with its built-in named layers.
		 */
		[CCode (cname = "(DtkShell *) dtk_shell_new")]
		public Shell ();

		/**
		 * Adds or updates a named layer and returns its container widget.
		 * Built-in layers: background, below, windows, panels, overlays, osk,
		 * modal, system and top.
		 */
		[CCode (cname = "dtk_shell_add_layer")]
		public unowned Gtk.Widget? add_layer (string name, int z_order, Dtk.ShellLayerFlags flags);

		/**
		 * Remove layer.
		 */
		[CCode (cname = "dtk_shell_remove_layer")]
		public bool remove_layer (string name);

		/**
		 * Returns the layer.
		 */
		[CCode (cname = "dtk_shell_get_layer")]
		public unowned Gtk.Widget? get_layer (string name);

		/**
		 * Sets the layer z.
		 */
		[CCode (cname = "dtk_shell_set_layer_z")]
		public void set_layer_z (string name, int z_order);

		/**
		 * Returns the layer z.
		 */
		[CCode (cname = "dtk_shell_get_layer_z")]
		public int get_layer_z (string name);

		/**
		 * Sets the layer input transparent.
		 */
		[CCode (cname = "dtk_shell_set_layer_input_transparent")]
		public void set_layer_input_transparent (string name, bool transparent);

		/**
		 * Returns the layer input transparent.
		 */
		[CCode (cname = "dtk_shell_get_layer_input_transparent")]
		public bool get_layer_input_transparent (string name);

		/**
		 * Sets the layer visible.
		 */
		[CCode (cname = "dtk_shell_set_layer_visible")]
		public void set_layer_visible (string name, bool visible);

		/**
		 * Returns the layer visible.
		 */
		[CCode (cname = "dtk_shell_get_layer_visible")]
		public bool get_layer_visible (string name);

		/**
		 * Sets the layer opacity.
		 */
		[CCode (cname = "dtk_shell_set_layer_opacity")]
		public void set_layer_opacity (string name, double opacity);

		/**
		 * Returns the layer opacity.
		 */
		[CCode (cname = "dtk_shell_get_layer_opacity")]
		public double get_layer_opacity (string name);

		/**
		 * Sets the layer clip.
		 */
		[CCode (cname = "dtk_shell_set_layer_clip")]
		public void set_layer_clip (string name, bool clip);

		/**
		 * Returns the layer clip.
		 */
		[CCode (cname = "dtk_shell_get_layer_clip")]
		public bool get_layer_clip (string name);

		/**
		 * Sets the layer modal.
		 */
		[CCode (cname = "dtk_shell_set_layer_modal")]
		public void set_layer_modal (string name, bool modal);

		/**
		 * Returns the layer modal.
		 */
		[CCode (cname = "dtk_shell_get_layer_modal")]
		public bool get_layer_modal (string name);

		/**
		 * Replaces all children of a named layer with @child.
		 */
		[CCode (cname = "dtk_shell_set_layer_child")]
		public void set_layer_child (string name, Gtk.Widget? child);

		/**
		 * Sets the background color.
		 */
		[CCode (cname = "dtk_shell_set_background_color")]
		public void set_background_color (Gdk.RGBA? color);

		/**
		 * Returns the background color.
		 */
		[CCode (cname = "dtk_shell_get_background_color")]
		public bool get_background_color (out Gdk.RGBA color);

		/**
		 * Sets the background texture.
		 */
		[CCode (cname = "dtk_shell_set_background_texture")]
		public void set_background_texture (Gdk.Texture? texture);

		/**
		 * Returns the background texture.
		 */
		[CCode (cname = "dtk_shell_get_background_texture")]
		public unowned Gdk.Texture? get_background_texture ();

		/**
		 * Sets the background svg.
		 */
		[CCode (cname = "dtk_shell_set_background_svg")]
		public void set_background_svg (Gtk.Svg? svg);

		/**
		 * Returns the background svg.
		 */
		[CCode (cname = "dtk_shell_get_background_svg")]
		public unowned Gtk.Svg? get_background_svg ();

		/**
		 * Sets the background file.
		 */
		[CCode (cname = "dtk_shell_set_background_file")]
		public bool set_background_file (GLib.File file) throws GLib.Error;

		/**
		 * Loads a background image (PNG texture or SVG) from a filesystem path.
		 */
		[CCode (cname = "dtk_shell_set_background_path")]
		public bool set_background_path (string path) throws GLib.Error;

		/**
		 * Sets the background filename.
		 */
		[CCode (cname = "dtk_shell_set_background_filename")]
		public bool set_background_filename (string filename) throws GLib.Error;

		/**
		 * Sets the background fit.
		 */
		[CCode (cname = "dtk_shell_set_background_fit")]
		public void set_background_fit (Dtk.ShellBackgroundFit fit);

		/**
		 * Returns the background fit.
		 */
		[CCode (cname = "dtk_shell_get_background_fit")]
		public Dtk.ShellBackgroundFit get_background_fit ();

		/**
		 * Clear background.
		 */
		[CCode (cname = "dtk_shell_clear_background")]
		public void clear_background ();

		/**
		 * Adds a shell window to the windows layer, shows it and relayouts.
		 */
		[CCode (cname = "dtk_shell_add_window")]
		public void add_window (Dtk.ShellWindow window);

		/**
		 * Remove window.
		 */
		[CCode (cname = "dtk_shell_remove_window")]
		public bool remove_window (Dtk.ShellWindow window);

		[CCode (cname = "dtk_shell_get_windows")]
		public GLib.List<weak Dtk.ShellWindow> get_windows ();

		/**
		 * Returns the n windows.
		 */
		[CCode (cname = "dtk_shell_get_n_windows")]
		public uint get_n_windows ();

		/**
		 * Returns the active window.
		 */
		[CCode (cname = "dtk_shell_get_active_window")]
		public unowned Dtk.ShellWindow? get_active_window ();

		/**
		 * Sets the active window.
		 */
		[CCode (cname = "dtk_shell_set_active_window")]
		public void set_active_window (Dtk.ShellWindow? window);

		/**
		 * Returns the focus window.
		 */
		[CCode (cname = "dtk_shell_get_focus_window")]
		public unowned Dtk.ShellWindow? get_focus_window ();

		/**
		 * Returns the focus widget.
		 */
		[CCode (cname = "dtk_shell_get_focus_widget")]
		public unowned Gtk.Widget? get_focus_widget ();

		/**
		 * Raise window.
		 */
		[CCode (cname = "dtk_shell_raise_window")]
		public void raise_window (Dtk.ShellWindow window);

		/**
		 * Lower window.
		 */
		[CCode (cname = "dtk_shell_lower_window")]
		public void lower_window (Dtk.ShellWindow window);

		/**
		 * Present window.
		 */
		[CCode (cname = "dtk_shell_present_window")]
		public void present_window (Dtk.ShellWindow window);

		/**
		 * Close window.
		 */
		[CCode (cname = "dtk_shell_close_window")]
		public void close_window (Dtk.ShellWindow window);

		/**
		 * Returns the modal window.
		 */
		[CCode (cname = "dtk_shell_get_modal_window")]
		public unowned Dtk.ShellWindow? get_modal_window ();

		/**
		 * Sets the fullscreen content.
		 */
		[CCode (cname = "dtk_shell_set_fullscreen_content")]
		public void set_fullscreen_content (Gtk.Widget? content);

		/**
		 * Returns the fullscreen window.
		 */
		[CCode (cname = "dtk_shell_get_fullscreen_window")]
		public unowned Dtk.ShellWindow? get_fullscreen_window ();

		/**
		 * Sets the modal scrim.
		 */
		[CCode (cname = "dtk_shell_set_modal_scrim")]
		public void set_modal_scrim (bool active);

		/**
		 * Returns the modal scrim.
		 */
		[CCode (cname = "dtk_shell_get_modal_scrim")]
		public bool get_modal_scrim ();
	}

	/**
	 * Window-like surface hosted inside a Dtk.Shell (check DtkShellWindow in C).
	 */
	[CCode (cname = "DtkShellWindow",
	       cheader_filename = "dtk-shell/dtk-shell-window.h",
	       type_id = "dtk_shell_window_get_type ()")]
	public class ShellWindow : Gtk.Widget {
		/**
		 * Creates a new window-like surface hosted inside a Dtk.Shell.
		 */
		[CCode (cname = "(DtkShellWindow *) dtk_shell_window_new")]
		public ShellWindow ();

		/**
		 * Sets the content widget shown inside the window body.
		 */
		[CCode (cname = "dtk_shell_window_set_content")]
		public void set_content (Gtk.Widget? content);

		/**
		 * Returns the content.
		 */
		[CCode (cname = "dtk_shell_window_get_content")]
		public unowned Gtk.Widget? get_content ();

		/**
		 * Sets the child.
		 */
		[CCode (cname = "dtk_shell_window_set_child")]
		public void set_child (Gtk.Widget? child);

		/**
		 * Returns the child.
		 */
		[CCode (cname = "dtk_shell_window_get_child")]
		public unowned Gtk.Widget? get_child ();

		/**
		 * Sets the title.
		 */
		[CCode (cname = "dtk_shell_window_set_title")]
		public void set_title (string? title);

		/**
		 * Returns the title.
		 */
		[CCode (cname = "dtk_shell_window_get_title")]
		public unowned string? get_title ();

		/**
		 * Sets the position.
		 */
		[CCode (cname = "dtk_shell_window_set_position")]
		public void set_position (int x, int y);

		/**
		 * Returns the position.
		 */
		[CCode (cname = "dtk_shell_window_get_position")]
		public void get_position (out int x, out int y);

		/**
		 * Sets the size.
		 */
		[CCode (cname = "dtk_shell_window_set_size")]
		public void set_size (int width, int height);

		/**
		 * Returns the size.
		 */
		[CCode (cname = "dtk_shell_window_get_size")]
		public void get_size (out int width, out int height);

		/**
		 * Sets the geometry.
		 */
		[CCode (cname = "dtk_shell_window_set_geometry")]
		public void set_geometry (int x, int y, int width, int height);

		/**
		 * Returns the active.
		 */
		[CCode (cname = "dtk_shell_window_get_active")]
		public bool get_active ();

		/**
		 * Returns the focused.
		 */
		[CCode (cname = "dtk_shell_window_get_focused")]
		public bool get_focused ();

		/**
		 * Sets the active.
		 */
		[CCode (cname = "dtk_shell_window_set_active")]
		public void set_active (bool active);

		/**
		 * Sets the modal.
		 */
		[CCode (cname = "dtk_shell_window_set_modal")]
		public void set_modal (bool modal);

		/**
		 * Returns the modal.
		 */
		[CCode (cname = "dtk_shell_window_get_modal")]
		public bool get_modal ();

		/**
		 * Sets the resizable.
		 */
		[CCode (cname = "dtk_shell_window_set_resizable")]
		public void set_resizable (bool resizable);

		/**
		 * Returns the resizable.
		 */
		[CCode (cname = "dtk_shell_window_get_resizable")]
		public bool get_resizable ();

		/**
		 * Sets the movable.
		 */
		[CCode (cname = "dtk_shell_window_set_movable")]
		public void set_movable (bool movable);

		/**
		 * Returns the movable.
		 */
		[CCode (cname = "dtk_shell_window_get_movable")]
		public bool get_movable ();

		/**
		 * Sets the fullscreen.
		 */
		[CCode (cname = "dtk_shell_window_set_fullscreen")]
		public void set_fullscreen (bool fullscreen);

		/**
		 * Returns the fullscreen.
		 */
		[CCode (cname = "dtk_shell_window_get_fullscreen")]
		public bool get_fullscreen ();

		/**
		 * Sets the decoration.
		 */
		[CCode (cname = "dtk_shell_window_set_decoration")]
		public void set_decoration (Dtk.ShellWindowDecoration decoration);

		/**
		 * Returns the decoration.
		 */
		[CCode (cname = "dtk_shell_window_get_decoration")]
		public Dtk.ShellWindowDecoration get_decoration ();

		/**
		 * Sets the custom title.
		 */
		[CCode (cname = "dtk_shell_window_set_custom_title")]
		public void set_custom_title (Gtk.Widget? title_widget);

		/**
		 * Returns the custom title.
		 */
		[CCode (cname = "dtk_shell_window_get_custom_title")]
		public unowned Gtk.Widget? get_custom_title ();

		/**
		 * Sets the closable.
		 */
		[CCode (cname = "dtk_shell_window_set_closable")]
		public void set_closable (bool closable);

		/**
		 * Returns the closable.
		 */
		[CCode (cname = "dtk_shell_window_get_closable")]
		public bool get_closable ();

		/**
		 * Requests closing this window through the close_request signal.
		 */
		[CCode (cname = "dtk_shell_window_close")]
		public void close_window ();

		/**
		 * Returns the shell.
		 */
		[CCode (cname = "dtk_shell_window_get_shell")]
		public unowned Dtk.Shell? get_shell ();

		/**
		 * Close request.
		 */
		public signal bool close_request ();
		/**
		 * Closed.
		 */
		public signal void closed ();
	}
}
