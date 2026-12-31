#!/usr/bin/env python3
# SPDX-License-Identifier: LGPL-2.1-or-later
"""Report DTK binary sizes (unstripped/stripped/shared+static) for a Meson build.

Usage: src/tools/size-report.py BUILD_DIR [--lvgl-archive PATH] [--recovery-binary PATH]
This is a measurement helper, not a hard gate.
"""
import argparse
import os
import shutil
import subprocess
import tempfile

LIBS = [
    ("libglib-2.0", "src/glib/libglib-2.0.so.*"),
    ("libgobject-2.0", "src/gobject/libgobject-2.0.so.*"),
    ("libgio-2.0", "src/gio/libgio-2.0.so.*"),
    ("libgtk-4", "src/gtk/libgtk-4.so.*"),
    ("libadwaita-1", "src/adw/libadwaita-1.so.*"),
    ("libdtk-wayland", "src/gdk/wayland/libdtk-wayland.so.*"),
    ("libdtk-media-1", "src/media/libdtk-media-1.so.*"),
    ("libvte-2.91-gtk4", "src/vte/libvte-2.91-gtk4.so.*"),
    ("libgtksourceview-5", "src/sourceview/libgtksourceview-5.so.*"),
]
STATIC = [
    ("libglib-2.0.a", "src/glib/libglib-2.0.a"),
    ("libgobject-2.0.a", "src/gobject/libgobject-2.0.a"),
    ("libgio-2.0.a", "src/gio/libgio-2.0.a"),
    ("libgtk-4.a", "src/gtk/libgtk-4.a"),
    ("libadwaita-1.a", "src/adw/libadwaita-1.a"),
    ("libdtk-wayland.a", "src/gdk/wayland/libdtk-wayland.a"),
    ("libdtk-media-1.a", "src/media/libdtk-media-1.a"),
    ("libvte-2.91-gtk4.a", "src/vte/libvte-2.91-gtk4.a"),
    ("libgtksourceview-5.a", "src/sourceview/libgtksourceview-5.a"),
]


DTK_ALIASES = {
    "libglib-2.0": "libdlib-2.0",
    "libgobject-2.0": "libdobject-2.0",
    "libgio-2.0": "libdio-2.0",
    "libgtk-4": "libdtk-4",
    "libvte-2.91-gtk4": "libvte-2.91-dtk4",
}


def _find_glob(root, pattern):
    import glob
    hits = sorted(glob.glob(os.path.join(root, pattern)))
    # Prefer canonical soname file over symlinks.
    hits = [h for h in hits if not os.path.islink(h)]
    return hits[0] if hits else None


def find_glob(root, pattern):
    hit = _find_glob(root, pattern)
    if hit:
        return hit
    # Also support -Dlibrary-names=dtk installed-build names.
    for old, new in DTK_ALIASES.items():
        if old in pattern:
            hit = _find_glob(root, pattern.replace(old, new))
            if hit:
                return hit
    return None


def human(n):
    if n >= 1024 * 1024:
        return f"{n / (1024 * 1024):.2f} MiB"
    return f"{n / 1024:.1f} KiB"


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("build_dir")
    ap.add_argument("--lvgl-archive", default="/dev/shm/tester-build/lvgl-wayland/lib/liblvgl.a")
    ap.add_argument("--recovery-binary", default="/dev/shm/tester-build/out/bin/recovery")
    args = ap.parse_args()

    total_raw = total_stripped = 0
    print("Shared libraries (ELF, debug symbols included in build):")
    print(f"  {'library':<20} {'raw':>12} {'stripped':>12}")
    tmp = tempfile.mkdtemp(prefix="dtk-size-")
    try:
        for name, pat in LIBS:
            path = find_glob(args.build_dir, pat)
            if not path:
                print(f"  {name:<20} {'(missing)':>12}")
                continue
            raw = os.path.getsize(path)
            dst = os.path.join(tmp, os.path.basename(path))
            shutil.copyfile(path, dst)
            subprocess.run(["strip", "--strip-unneeded", dst], check=False,
                           stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
            stripped = os.path.getsize(dst)
            total_raw += raw
            total_stripped += stripped
            print(f"  {name:<20} {human(raw):>12} {human(stripped):>12}")
            os.unlink(dst)
        print(f"  {'TOTAL':<20} {human(total_raw):>12} {human(total_stripped):>12}")
        print()
        print("Static archives (before link-time GC):")
        for name, pat in STATIC:
            path = find_glob(args.build_dir, pat)
            size = human(os.path.getsize(path)) if path else "(missing)"
            print(f"  {name:<20} {size:>12}")
        print()
        if args.lvgl_archive and os.path.exists(args.lvgl_archive):
            print(f"LVGL static archive: {human(os.path.getsize(args.lvgl_archive))}")
        if args.recovery_binary and os.path.exists(args.recovery_binary):
            dst = os.path.join(tmp, "recovery")
            shutil.copyfile(args.recovery_binary, dst)
            subprocess.run(["strip", "--strip-unneeded", dst], check=False,
                           stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
            print(f"Recovery binary raw/stripped: "
                  f"{human(os.path.getsize(args.recovery_binary))} / {human(os.path.getsize(dst))}")
    finally:
        shutil.rmtree(tmp, ignore_errors=True)


if __name__ == "__main__":
    main()
