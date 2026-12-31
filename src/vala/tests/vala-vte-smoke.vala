/*
 * SPDX-License-Identifier: LGPL-2.1-or-later
 *
 * Minimal Vala smoke test for the stock VTE binding used with DTK's
 * vte-2.91-gtk4 compatibility library.
 */
using Gtk;

int main (string[] args) {
	Gtk.init ();
	var terminal = new Vte.Terminal ();
	terminal.set_scrollback_lines (1000);
	terminal.set_scroll_on_output (false);
	terminal.set_scroll_on_keystroke (true);
	terminal.set_input_enabled (true);
	terminal.set_size (80, 24);
	terminal.set_font_scale (1.0);
	terminal.set_font_size (16);
	if (terminal.get_font_size () != 16) {
		return 1;
	}
	terminal.set_font_family ("Monospace");
	terminal.set_cell_size (8, 16);
	terminal.feed (("vala vte smoke\n").data);
	terminal.feed_child (("echo ok\n").data);
	terminal.get_text_format (Vte.Format.TEXT);
	terminal.scroll (0);
	terminal.scroll_to_bottom ();
	var pid = terminal.get_pid ();
	if (pid != -1) {
		return 1;
	}
	var background = Gdk.RGBA ();
	background.red = 0.04f;
	background.green = 0.05f;
	background.blue = 0.06f;
	background.alpha = 1.0f;
	terminal.set_color_background (background);
	terminal.set_color_foreground (background);
	terminal.set_color_cursor (background);
	return 0;
}
