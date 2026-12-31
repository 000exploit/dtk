# DTK On-Screen Keyboard module (`src/osk/`)

Optional DTK module providing the generic `DtkVirtualKeyboard` widget
(`dtk_virtual_keyboard_*` / `DTK_TYPE_VIRTUAL_KEYBOARD`; text, numbers,
symbols and terminal layouts; focus-preserving input routing to
`GtkEditable`, `GtkTextView`, `VteTerminal` and custom handlers). It uses
internal GTK helpers and is compiled into `libgtk-4` as part of
`gtk_internal` when enabled; no separate installed library or pkg-config file
is added yet.

- Meson option: `-Dosk=enabled|disabled` (feature, default `enabled`).
  `-Dosk=disabled` omits the source, installed header, `virtual-keyboard` and
  `vte-osk` tests, docs chapter and exported symbols cleanly.
- Source: `gtkvirtualkeyboard.c`; private header
  `gtkvirtualkeyboard-private.h`.
- Public header: `gtk/gtkvirtualkeyboard.h`, installed to
  `include/gtk-4.0/gtk/gtkvirtualkeyboard.h`, included as
  `<gtk/gtkvirtualkeyboard.h>` and conditionally pulled in by `<gtk/gtk.h>`
  when installed. The header keeps the existing symbols/API while using
  the natural GTK include path; the gtk-doc section id is
  `gtkvirtualkeyboard`.
- Tests: `tests/test-virtual-keyboard.c` (`virtual-keyboard`, headless) and
  `src/vte/tests/test-vte-osk.c` (`vte-osk`, real PTY terminal routing,
  only built when both VTE and OSK are enabled).

The module is deliberately separate from core GTK so it can be evaluated or
split as its own widget/project later (for example alongside/comparing with
`stevia-osk` for Phosh). Recovery-specific policy/OSK show-hide glue remains
application-side.
