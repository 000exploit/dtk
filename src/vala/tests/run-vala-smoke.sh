#!/bin/sh
# SPDX-License-Identifier: LGPL-2.1-or-later
# Compile and run the Vala VAPI smoke fixtures against an uninstalled DTK build.
set -eu

build_root=${1:?build root required}
source_root=${2:?source root required}

if ! command -v valac >/dev/null 2>&1; then
	echo "valac not found; skipping Vala smoke test" >&2
	exit 77
fi

export PKG_CONFIG_PATH="$build_root/meson-uninstalled${PKG_CONFIG_PATH:+:$PKG_CONFIG_PATH}"

# Meson test runs with build libraries on LD_LIBRARY_PATH, which makes the
# host valac load DTK's deliberately small GLib instead of the host GLib.
# Keep valac on the host environment; only the compiled test binary uses DTK.
run_valac() {
	env -u LD_LIBRARY_PATH valac "$@"
}
run_headless() {
	LD_LIBRARY_PATH="$build_root/src/gtk:$build_root/src/adw:$build_root/src/vte:$build_root/src/media:$build_root/src/glib:$build_root/src/gobject:$build_root/src/gio:$build_root/src/sourceview" \
	env -u WAYLAND_DISPLAY -u DISPLAY GDK_BACKEND=headless GSK_RENDERER=cpu "$@"
}

vapidir="$build_root/src/vala"
workdir=$(mktemp -d "${TMPDIR:-/tmp}/dtk-vala-smoke.XXXXXX")
trap 'rm -rf "$workdir"' EXIT INT TERM

run_valac --vapidir="$vapidir" \
	--pkg gtk4 --pkg libadwaita-1 --pkg gtksourceview-5 \
	--pkg dtk-1 --pkg dtk-media-1 \
	-X -Werror \
	"$source_root/src/vala/tests/vala-smoke.vala" \
	-o "$workdir/vala-smoke"

run_headless "$workdir/vala-smoke"

if [ -f "$build_root/meson-uninstalled/vte-2.91-gtk4-uninstalled.pc" ]; then
	run_valac --vapidir="$vapidir" \
		--pkg gtk4 --pkg dtk-1 --pkg vte-2.91-gtk4 \
		-X -Werror \
		"$source_root/src/vala/tests/vala-vte-smoke.vala" \
		-o "$workdir/vala-vte-smoke"

	run_headless "$workdir/vala-vte-smoke"
fi
