#!/bin/bash
# End-to-end terminal CPU benchmark under headless Sway (no X11).
#
# Usage: bench-terminals.sh [output-size] [frames] [modes...]
# Env: TERMS="dtk sys foot kitty" overrides terminal selection;
#      FOOT, KITTY, DTK_KGX, SYS_KGX, DTK_LDPATH, DEPS override binary paths.
# Measures only the terminal process CPU ticks between producer-go and
# post-output settle; shell/load-generator children are excluded.
set -u
SIZE="${1:-1920x1080}"
FRAMES="${2:-30}"
shift $(( $# > 2 ? 2 : $# ))
MODES=("$@")
[ ${#MODES[@]} -eq 0 ] && MODES=(logs full unicode tui)

HERE="$(cd "$(dirname "$0")" && pwd)"
RUN="${TMPDIR:-/tmp}/opencode/agent-g2-perf/term-bench-$$"
mkdir -p "$RUN/runtime" "$RUN/home/.config/dconf"
chmod 700 "$RUN/runtime"
export XDG_RUNTIME_DIR="$RUN/runtime"
export HOME="$RUN/home"
export WLR_BACKENDS=headless WLR_RENDERER=pixman WLR_LIBINPUT_NO_DEVICES=1
export WAYLAND_DISPLAY=wayland-1 SWAYSOCK="$RUN/runtime/sway.sock"
export SWAY_SIZE="$SIZE"
export DEPS="${DEPS:-/tmp/opencode/agent-g2-perf}"
export LD_LIBRARY_PATH="$DEPS/prefix/lib:${LD_LIBRARY_PATH:-}"
export GSETTINGS_BACKEND=memory
FOOT="${FOOT:-$DEPS/build/foot/foot}"
KITTY="${KITTY:-$DEPS/src/kitty-0.51.1/kitty/launcher/kitty}"
DTK_KGX="${DTK_KGX:-$DEPS/console-build/src/kgx}"
SYS_KGX="${SYS_KGX:-/usr/bin/kgx}"
DTK_LDPATH="${DTK_LDPATH:-$DEPS/dtk/src/gtk:$DEPS/dtk/src/adw:$DEPS/dtk/src/vte}"
CLK_TCK="$(getconf CLK_TCK)"

cat > "$RUN/sway.conf" <<CONF
output HEADLESS-1 resolution $SIZE
CONF
sway -c "$RUN/sway.conf" --debug >"$RUN/sway.log" 2>&1 &
SWAY_PID=$!
for _ in $(seq 80); do [ -S "$SWAYSOCK" ] && break; sleep 0.05; done
dbus-daemon --session --fork --print-address=1 > "$RUN/dbus.out"
export DBUS_SESSION_BUS_ADDRESS="$(head -1 "$RUN/dbus.out")"

cleanup() {
  kill -TERM "$SWAY_PID" 2>/dev/null
  sleep 0.2
  kill -KILL "$SWAY_PID" 2>/dev/null
  wait "$SWAY_PID" 2>/dev/null
  rm -rf "$RUN" 2>/dev/null || true
}
trap cleanup EXIT

proc_cpu_ticks() {
  local f="/proc/$1/stat"
  [ -r "$f" ] || { echo 0; return; }
  sed 's/.*) //' "$f" | awk '{print $12 + $13}'
}

run_one() {
  local term="$1" mode="$2"
  local ready="$RUN/ready" go="$RUN/go" done="$RUN/done"
  local grid="$RUN/grid" bytes="$RUN/bytes" log="$RUN/log"
  rm -f "$ready" "$go" "$done" "$grid" "$bytes" "$log"
  local inner="touch $ready; while [ ! -e $go ]; do sleep 0.01; done; BENCH_GRID=$grid BENCH_BYTES=$bytes python3 $HERE/bench-terminal-load.py $mode $FRAMES; touch $done; sleep 60"
  local pid
  case "$term" in
    foot)
      "$FOOT" -d error -W 80x24 sh -c "$inner" >"$log" 2>&1 &
      pid=$! ;;
    kitty)
      "$KITTY" -1 --config NONE -o font_size=12 sh -c "$inner" >"$log" 2>&1 &
      pid=$! ;;
    dtk)
      env DTK_VTE_ENABLE_SIXEL=1 LD_LIBRARY_PATH="$DTK_LDPATH:${LD_LIBRARY_PATH:-}" "$DTK_KGX" -e sh -c "$inner" >"$log" 2>&1 &
      pid=$! ;;
    sys)
      env GSK_RENDERER=cairo "$SYS_KGX" -e sh -c "$inner" >"$log" 2>&1 &
      pid=$! ;;
    *) echo "unknown term $term"; return 1 ;;
  esac
  local waited=0
  while [ ! -f "$ready" ] && [ "$waited" -lt 300 ]; do sleep 0.05; waited=$((waited+1)); done
  if [ ! -f "$ready" ]; then
    echo "$term $mode FAILED_START pid=$pid"
    tail -3 "$log" 2>/dev/null
    kill "$pid" 2>/dev/null; wait "$pid" 2>/dev/null
    return 1
  fi
  sleep 0.4
  local c0 c1 delta ms gw="" gh="" b="?" g="?"
  c0=$(proc_cpu_ticks "$pid")
  touch "$go"
  waited=0
  while [ ! -f "$done" ] && [ "$waited" -lt 1200 ]; do sleep 0.05; waited=$((waited+1)); done
  if [ ! -f "$done" ]; then
    echo "$term $mode TIMEOUT pid=$pid"
    kill "$pid" 2>/dev/null; wait "$pid" 2>/dev/null
    return 1
  fi
  sleep 0.5
  c1=$(proc_cpu_ticks "$pid")
  delta=$((c1 - c0))
  ms=$((delta * 1000 / CLK_TCK))
  if [ -f "$grid" ]; then read -r gw gh < "$grid"; g="${gw}x${gh}"; fi
  [ -f "$bytes" ] && b=$(cat "$bytes")
  printf '%-5s %-7s grid=%-9s bytes=%-8s cpu_ticks=%-5s cpu_ms=%s\n' \
    "$term" "$mode" "$g" "$b" "$delta" "$ms"
  pkill -TERM -P "$pid" 2>/dev/null
  kill "$pid" 2>/dev/null
  sleep 0.15
  kill -KILL "$pid" 2>/dev/null
  wait "$pid" 2>/dev/null
}

for mode in "${MODES[@]}"; do
  for term in ${TERMS:-dtk sys foot kitty}; do
    run_one "$term" "$mode"
  done
done
