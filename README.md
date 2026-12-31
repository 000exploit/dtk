# DTK

A small C implementation of the GTK 4 stack for memory-constrained devices,
such as old ARM boards, tiny screens and bare displays with no desktop
environment.

DTK follows the GTK and libadwaita APIs where possible. It is not
ABI-compatible with them, so applications must be built from source against it.

<p align="center">
  <img src="screenshots/mobile-terminal-shell-example.png"
       alt="Working terminal (VTE) on the mobile phone">
  <br>
  <sub>Working terminal (VTE) on the mobile phone</sub>
</p>

## Features

- GLib, GObject, GIO, GTK 4, libadwaita, VTE, GtkSourceView and media
- Vala VAPIs for GTK 4, libadwaita, VTE, GtkSourceView, DTK extensions and `libdtk-media-1`
- Wayland (without libwayland), DRM/KMS and headless backends
- CPU rendering, with SIMD paths for ARM and x86
- Compact layout for small screens

**Limitations:** there is no usable GPU renderer, Vulkan or DMA-BUF
presentation. Many GTK widgets and properties are incomplete.

## Build

On Debian or Ubuntu:

```sh
sudo apt install build-essential meson ninja-build pkg-config \
  libffi-dev libpcre2-dev libdrm-dev

meson setup build -Dbuildtype=release -Dbackend-drm=true
meson compile -C build
```

| Option | Effect |
| --- | --- |
| `-Dbackend-drm=true` | DRM/KMS backend (needs libdrm) |
| `-Dfreetype=enabled -Dfontconfig=enabled` | Use system fonts |
| `-Dtls=auto` (or `gnutls`, `mbedtls`) | Enable TLS (off by default) |
| `-Dcore-backend=system -Dgio-backend=system` | Use system GLib and GIO |
| `-Dlibrary-names=dtk` | Install as `libdtk-4` and `libdlib-2.0` |
| `-Dtests=false` | Skip tests |

## Install

> **Warning:** by default DTK uses the GTK and GLib library names. Installing
> it into `/usr` on a normal system can overwrite system libraries.

```sh
meson setup build-install -Dbuildtype=release -Dbackend-drm=true --prefix=/usr
meson compile -C build-install
meson install -C build-install
```

## Build an application

```sh
# Use the uninstalled DTK build (run from the DTK directory)
export PKG_CONFIG_PATH="$PWD/build/meson-uninstalled${PKG_CONFIG_PATH:+:$PKG_CONFIG_PATH}"

meson setup app-build /path/to/app
meson compile -C app-build
```

For an installed DTK, point `PKG_CONFIG_PATH` at its `pkgconfig` directory.

## Run

```sh
GDK_BACKEND=wayland GSK_RENDERER=cpu ./my-app
```

Use `GDK_BACKEND=drm` on a KMS console, or `headless` without a display.
`DTK_DRM_SCALE` and `DTK_DRM_DPI` override the DRM scale.

## Test

```sh
env -u WAYLAND_DISPLAY -u DISPLAY GDK_BACKEND=headless GSK_RENDERER=cpu \
  meson test -C build --print-errorlogs
```

## License

LGPL-2.1-or-later, see `LICENSE`. Third-party code keeps its own licenses, see
`THIRD_PARTY_NOTICES.md`.
