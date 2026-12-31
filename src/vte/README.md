# DTK VTE compatibility layer (`src/vte/`)

A source-compatible implementation of `VteTerminal`, `VtePty` and `VteRegex`
for DTK. It uses libvterm for terminal emulation and DTK's GTK 4 stack for
rendering. It is not upstream libvte.

The API covers a subset of libvte 0.84 and reports version 0.84.3. See the
installed headers for details.

## Features

- UTF-8, 256 colors and truecolor, alternate screen, mouse, bracketed paste
- Scrollback with reflow
- Selection (word, line, block), clipboard and OSC 52
- Search, regex matching and OSC 8 hyperlinks (regex needs PCRE2)
- PTY and process spawning, terminal properties, context menu
- Sixel (DTK extension, off by default; set `DTK_VTE_ENABLE_SIXEL=1`)

## Build

VTE is enabled by default. Use `-Dvte=false` to disable it.

The library is `libvte-2.91-gtk4`, or `libvte-2.91-dtk4` with
`-Dlibrary-names=dtk`. The pkg-config names are `libvte-2.91-gtk4` and
`vte-2.91-gtk4` in both cases. There is no GTK 3 version.

## Limitations

- No ligatures, full shaping, BiDi, IME or accessibility tree
- Clipboard is text only; large OSC 52 transfers are not throttled
- Spawn: `timeout` is ignored and systemd scopes are unsupported
- Failures in `child_setup` exit with code 127 instead of returning a `GError`
- `vte_terminal_watch_child()` polls every 20 ms
- `TIOCPKT` and `VteReaper` are not available
- In GNOME Console, the Preferences pickers and regular menu items are missing

## Tests

```sh
meson setup /tmp/dtk-build dtk -Dtests=true -Dbackend-drm=true -Dwerror=true
ninja -C /tmp/dtk-build
env -u WAYLAND_DISPLAY -u DISPLAY GDK_BACKEND=headless GSK_RENDERER=cpu \
  meson test -C /tmp/dtk-build --print-errorlogs
```

Last full run (GCC 16.2.1): 111 tests, 99 passed, 12 skipped, 0 failed.
Benchmarks are in `dtk/PERF.md`.

## License

DTK code is LGPL-2.1-or-later. libvterm (`libvterm/`) is MIT, Copyright (c)
2008 Paul Evans. No upstream libvte code is included.
