#!/bin/bash
# Compare DTK libvte and system libvte on TUI-like workloads.
# Usage: bench-vte-compare.sh <dtk-build-dir> [cols rows] [modes...]
# Runs DTK VTE with the headless GDK backend and system GTK4/VTE with
# GSK_RENDERER=cairo under a private headless Sway session (plain Wayland
# socket, no X11/XWayland). Set SWAY_SIZE=3840x2160 for 4K validation.
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/../../../.." && pwd)"
DTK_BUILD="${1:?usage: $0 <dtk-build-dir> [cols rows] [modes...]}"
COLS="${2:-80}"
ROWS="${3:-24}"
shift $(( $# > 3 ? 3 : $# ))
MODES=("$@")
[ ${#MODES[@]} -eq 0 ] && MODES=(full logs unicode scroll tui)

TMP="${TMPDIR:-/tmp}/opencode/vte-compare-$$"
mkdir -p "$TMP"
trap 'rm -rf "$TMP"' EXIT

gcc -O2 -o "$TMP/bench-system" "$ROOT/dtk/src/vte/tests/bench-vte.c" \
  $(pkg-config --cflags --libs vte-2.91-gtk4 gtk4) -Wno-deprecated-declarations

run_system() {
  local mode="$1"
  cat > "$TMP/run.sh" <<EOS
#!/bin/bash
export GDK_BACKEND=wayland GSK_RENDERER=cairo
"$TMP/bench-system" --cols "$COLS" --rows "$ROWS" --frames 20 --feed-kb 1024 \\
  --mode "$mode" --settle-ms 150 --feed-pump 0 2>/dev/null | grep -E 'mode=|render:|throughput:'
EOS
  chmod +x "$TMP/run.sh"
  local runtime="$TMP/runtime"
  mkdir -p "$runtime"
  chmod 700 "$runtime"
  local conf="$TMP/sway.conf"
  echo "output HEADLESS-1 resolution ${SWAY_SIZE:-1920x1080}" > "$conf"
  (
    export XDG_RUNTIME_DIR="$runtime" HOME="$TMP/home"
    mkdir -p "$HOME/.config/dconf"
    export WLR_BACKENDS=headless WLR_RENDERER=pixman WLR_LIBINPUT_NO_DEVICES=1
    export WAYLAND_DISPLAY=wayland-1 SWAYSOCK="$runtime/sway.sock"
    sway -c "$conf" --debug >"$TMP/sway.log" 2>&1 &
    SWAY_PID=$!
    for _ in $(seq 50); do [ -S "$SWAYSOCK" ] && break; sleep 0.1; done
    sleep 0.2
    "$TMP/run.sh"
    kill "$SWAY_PID" 2>/dev/null || true
    wait "$SWAY_PID" 2>/dev/null || true
  )
}

for mode in "${MODES[@]}"; do
  echo "=== DTK libvte ${COLS}x${ROWS} mode=$mode ==="
  env -u WAYLAND_DISPLAY -u DISPLAY GDK_BACKEND=headless GSK_RENDERER=cpu \
    "$DTK_BUILD/src/vte/dtk-vte-bench" --cols "$COLS" --rows "$ROWS" \
    --frames 20 --feed-kb 1024 --mode "$mode" --feed-pump 0 | grep -E 'mode=|render:|throughput:'
  echo "=== system libvte ${COLS}x${ROWS} mode=$mode ==="
  run_system "$mode"
done
