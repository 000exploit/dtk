<!-- SPDX-License-Identifier: LGPL-2.1-or-later -->
# DTK Wayland client

A Wayland client that implements the wire protocol itself, without
`libwayland-client` or `wayland-cursor`. It needs only libc and, optionally,
`libxkbcommon`. Without xkbcommon, a US keyboard layout is used.

The API (`dtw_*`) is declared in `dtk-wayland.h`. The GDK Wayland backend uses
the same sources. It is built by default; disable it with `-Dwayland=false`.

## Files

| File | Contents |
| --- | --- |
| `dtw-wire.{c,h}` | Message encoding, socket I/O, file descriptor passing |
| `dtw-display.c` | Globals, windows, buffers, input, clipboard, outputs |
| `dtw-xkb.c`, `dtw-keysyms.c` | Keymaps and the US fallback |
| `dtk-wayland-demo.c` | Example client |

## Supported

- Core: compositor, surfaces, subsurfaces, shm, outputs
- xdg-shell: toplevels and popups
- xdg-decoration, viewporter, fractional-scale
- Keyboard, pointer and touch
- Clipboard and drag-and-drop (transport level)

Only the first `wl_seat` is used.

## Connecting

`dtw_display_connect()` uses the given socket name, or `WAYLAND_SOCKET`, or
`WAYLAND_DISPLAY` (default `wayland-0`). It fails without `wl_compositor`,
`wl_shm`, `xdg_wm_base` or the `XRGB8888` format.

## Event loop

The socket is nonblocking. Use one thread per display.

1. Call `dtw_display_prepare_read()`. If it returns 1, events are already
   queued: call `dtw_display_dispatch_pending()`. If it returns 0, poll
   `dtw_display_get_fd()` for `POLLIN`. A return of -1 is an error.
2. On `POLLIN`, call `dtw_display_read_events()`, then
   `dtw_display_dispatch_pending()`.
3. Otherwise, call `dtw_display_cancel_read()`.

If `dtw_display_flush()` fails with `EAGAIN`, wait for `POLLOUT`.
`dtw_display_dispatch()` is the blocking shortcut.

Do not call `dtw_display_roundtrip()` or `prepare_read()` from a callback.

After a protocol error, display calls return -1. See
`dtw_display_get_error_message()`.

## Painting

1. Wait for the first configure (subsurfaces are ready immediately).
2. Call `dtw_surface_begin_paint()`.
3. Draw into the buffer (`0xAARRGGBB`; alpha must be premultiplied).
4. Call `dtw_surface_present()`.

Each surface has at most two buffers of the current size. If both are busy,
`begin_paint()` fails with `EAGAIN`; retry after a frame or buffer release
callback.

Destroying a parent surface also destroys its popups and subsurfaces.

## Limitations

- Little-endian hosts only
- No cursor themes, cursor-shape, pointer constraints, relative pointer,
  pointer warp, gestures or tablets
- No compose keys, dead keys or input methods
- Buffers are rendered at scale 1, even with fractional scaling
- No xdg-output, `configure_bounds` or `wm_capabilities`
- GDK has text clipboard only: no primary selection or drag-and-drop API
- After a reconnect, the clipboard is not offered again until the next copy
- Inherited `WAYLAND_SOCKET` connections cannot reconnect
- Object IDs are never reused

## Tests and demo

```sh
meson setup /tmp/dtk-wl-build -Dgraphics=false -Dtests=true
ninja -C /tmp/dtk-wl-build
meson test -C /tmp/dtk-wl-build --print-errorlogs
```

`wayland-live` needs `sway` and is skipped without it. It runs in an isolated
headless session.

```sh
src/gdk/wayland/dtk-wayland-demo [--frames N] [--timeout-ms N] [--title T]
    [--app-id ID] [--width W] [--height H] [--socket NAME]
```
