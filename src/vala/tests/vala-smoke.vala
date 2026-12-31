/*
 * SPDX-License-Identifier: LGPL-2.1-or-later
 *
 * Small end-to-end Vala smoke test for DTK's VAPI bindings.  It exercises the
 * stock GTK 4 / libadwaita / VTE bindings plus DTK's own extensions
 * (Dtk.VirtualKeyboard, Dtk.Shell/Dtk.ShellWindow, window screenshots, text
 * measurement) and libdtk-media-1 (audio sink and image buffers).
 */
using Gtk;
using Adw;

int main (string[] args) {
	Gtk.init ();
	Adw.init ();

	/* dtk-media-1: image buffer */
	var image = DtkMedia.Image.new_image (2, 2, DtkMedia.ImageFormat.RGBA8);
	if (image == null) {
		stderr.printf ("dtk-media image_new failed\n");
		return 1;
	}
	if (image.get_width () != 2 || image.get_height () != 2) {
		stderr.printf ("dtk-media image dimensions wrong\n");
		return 1;
	}
	size_t pixel_bytes = 0;
	unowned uint8[] pixels = image.get_pixels (out pixel_bytes);
	if (pixels.length < pixel_bytes || pixel_bytes != 2 * 2 * 4) {
		stderr.printf ("dtk-media image pixels wrong\n");
		return 1;
	}

	/* dtk-media-1: null audio sink */
	var sink = new DtkMedia.NullAudioSink ();
	try {
		if (!sink.open (48000, 2, DtkMedia.SampleFormat.S16)) {
			stderr.printf ("dtk-media sink open failed\n");
			return 1;
		}
		uint8[] samples = new uint8[16];
		if (!sink.write_all (samples, 4) || !sink.drain ()) {
			stderr.printf ("dtk-media sink write failed\n");
			return 1;
		}
		sink.close ();
	} catch (GLib.Error e) {
		stderr.printf ("dtk-media sink error: %s\n", e.message);
		return 1;
	}

	/* DTK text measurement extension */
	int text_w = 0;
	int text_h = 0;
	Dtk.text_measure_styled (16, 400, false, false, "Vala on DTK", -1,
				 out text_w, out text_h);

	/* DTK GTK extensions from the DTK-owned gtk4.vapi */
	var css = new Gtk.CssProvider ();
	try {
		if (!css.load_from_string_full ("button { }")) {
			stderr.printf ("CssProvider.load_from_string_full failed\n");
			return 1;
		}
	} catch (GLib.Error e) {
		stderr.printf ("CSS error: %s\n", e.message);
		return 1;
	}
	var click_button = new Gtk.Button.with_label ("Go");
	click_button.click ();
	var event_controller = new Gtk.EventController ();
	event_controller.set_name ("smoke-controller");
	var spinner = new Gtk.Spinner ();
	spinner.set_size (24);
	if (spinner.get_size () != 24) {
		return 1;
	}
	var long_press = new Gtk.GestureLongPress ();
	long_press.set_delay (450);
	if (long_press.get_delay () != 450) {
		return 1;
	}
	var stack = new Gtk.Stack ();
	var page = stack.add_named (new Gtk.Label ("page"), "page");
	page.set_child (new Gtk.Label ("replacement"));
	var inscription = new Gtk.Inscription ("inscription");
	inscription.set_markup ("<b>inscription</b>");
	unowned string? markup = inscription.get_markup ();
	if (markup == null) {
		return 1;
	}

	/* DTK libadwaita extension from the DTK-owned libadwaita-1.vapi */
	var style_manager = Adw.StyleManager.get_default ();
	style_manager.set_accent_color (Adw.AccentColor.BLUE);
	style_manager.set_high_contrast (false);

	/* DTK-owned GtkSourceView 5 description */
	GtkSource.init ();
	var source_buffer = new GtkSource.Buffer (null);
	var source_view = new GtkSource.View.with_buffer (source_buffer);
	source_view.set_show_line_numbers (true);
	if (!source_view.get_show_line_numbers ()) {
		return 1;
	}

	int result = 1;
	var app = new Adw.Application ("org.dtk.ValaSmoke", GLib.ApplicationFlags.NON_UNIQUE);
	app.activate.connect (() => {
		var window = new Adw.ApplicationWindow (app);
		window.title = "DTK Vala smoke";
		window.set_default_size (320, 240);

		var shell = new Dtk.Shell ();
		var vk = new Dtk.VirtualKeyboard ();
		vk.set_layout (Dtk.VirtualKeyboardLayout.TERMINAL);
		vk.visibility_changed.connect ((visible) => {
			if (visible == false) {
				debug ("keyboard hidden");
			}
		});
		vk.set_key_handler ((keyboard, keyval, state, text) => {
			return false;
		});
		if (shell.add_layer ("osk", 350, Dtk.ShellLayerFlags.NONE) == null) {
			stderr.printf ("Dtk.Shell add_layer failed\n");
			app.quit ();
			return;
		}
		shell.set_layer_child ("osk", vk);

		var shell_window = new Dtk.ShellWindow ();
		shell_window.set_title ("smoke");
		shell_window.set_content (new Gtk.Label ("Hello from Vala"));
		shell_window.set_geometry (10, 10, 200, 120);
		shell.add_window (shell_window);

		window.set_content (shell);
		window.present ();
		for (int i = 0; i < 4; i++) {
			GLib.MainContext.default ().iteration (false);
		}

		string shot_path = GLib.Path.build_filename (GLib.Environment.get_tmp_dir (),
							     "dtk-vala-smoke.png");
		try {
			if (!Dtk.window_screenshot (window, shot_path)) {
				stderr.printf ("dtk_window_screenshot returned false\n");
				app.quit ();
				return;
			}
			var texture = Dtk.window_screenshot_texture (window);
			if (texture == null) {
				stderr.printf ("dtk_window_screenshot_texture returned null\n");
				app.quit ();
				return;
			}
		} catch (GLib.Error e) {
			stderr.printf ("screenshot error: %s\n", e.message);
			app.quit ();
			return;
		}
		GLib.FileUtils.unlink (shot_path);

		result = 0;
		app.quit ();
	});
	app.run (args);
	return result;
}
