#!/usr/bin/env python3
# SPDX-License-Identifier: LGPL-2.1-or-later
"""Deterministic terminal output generator for bench-terminals.sh.

Usage: bench-terminal-load.py MODE FRAMES
Writes the detected terminal grid to $BENCH_GRID and byte count to
$BENCH_BYTES when set. Logs/full emit FRAMES*100 lines; TUI/unicode emit
FRAMES full-screen frames sized to the terminal's actual grid.
"""
import os
import sys


def main():
    mode = sys.argv[1] if len(sys.argv) > 1 else 'tui'
    frames = int(sys.argv[2]) if len(sys.argv) > 2 else 30
    cols, rows = os.get_terminal_size(1)
    grid = os.environ.get('BENCH_GRID')
    if grid:
        with open(grid, 'w') as f:
            f.write('%d %d\n' % (cols, rows))
    out = os.fdopen(1, 'wb', buffering=0)
    written = 0

    def w(s):
        nonlocal written
        b = s.encode() if isinstance(s, str) else s
        written += len(b)
        out.write(b)

    if mode == 'tui':
        for _ in range(frames):
            parts = []
            for r in range(rows):
                parts.append('\x1b[%d;1H\x1b[48;2;%d;%d;%dm\x1b[38;2;%d;%d;%dm' % (
                    r + 1, (r * 53) % 256, (r * 97) % 256, (r * 29) % 256,
                    255 - (r * 31) % 256, (r * 61) % 256, 128))
                chars = ' .:-=+*#%@'
                parts.append(''.join(chars[(r * 3 + c) % 10] for c in range(cols)))
                parts.append('\x1b[0m')
            w(''.join(parts))
    elif mode == 'logs':
        total_lines = frames * 100
        lvls = ['\x1b[31mERROR', '\x1b[33mWARN ', '\x1b[32mINFO ', '\x1b[36mDEBUG']
        buf = []
        for l in range(total_lines):
            buf.append(
                '\x1b[90m2026-12-30T12:%02d:%02d.%03dZ\x1b[0m %s\x1b[0m '
                'service[%d]: request id=%08x latency=%dms path=/api/v1/items/%d\r\n' % (
                    l % 60, (l * 7) % 60, (l * 13) % 1000, lvls[l % 4], 1000 + l,
                    (l * 2654435761) & 0xffffffff, (l * 3) % 250, l))
            if len(buf) >= 256:
                w(''.join(buf))
                buf.clear()
        if buf:
            w(''.join(buf))
    elif mode == 'unicode':
        sample = '┌─┬─┐ ╔═╦═╗ ▁▂▃▄▅▆▇█ 日本語 한글 ◦•●◉ '
        for _ in range(frames):
            parts = []
            for r in range(rows):
                line = (sample * ((cols // max(1, len(sample))) + 1))[:cols]
                parts.append('\x1b[%d;1H\x1b[3%dm%s\x1b[0m' % (r + 1, r % 8, line))
            w(''.join(parts))
    elif mode == 'full':
        for l in range(frames * 100):
            w('\x1b[3%dm line %05d \x1b[0m\x1b[48;2;%d;%d;%dm%s\x1b[0m\r\n' % (
                l % 8, l, (l * 37) % 256, (l * 73) % 256, (l * 113) % 256,
                ' ' * min(16, cols)))
    elif mode == 'sixel':
        sw, sh = 320, 200
        colors = [(100, 0, 0), (0, 100, 0), (0, 0, 100), (100, 100, 0)]
        parts = ['\x1bPq"1;1;%d;%d' % (sw, sh)]
        for i, (r, g, b) in enumerate(colors):
            parts.append('#%d;2;%d;%d;%d' % (i, r, g, b))
        band = sh // len(colors)
        for i in range(len(colors)):
            parts.append('#%d' % i)
            parts.append(('!%d~' % sw + '-') * (band // 1))
        parts.append('\x1b\\\x1b[H')
        frame = ''.join(parts)
        for _ in range(frames):
            w(frame)
    else:
        raise SystemExit('unknown mode: ' + mode)
    w('\x1b[0m')
    out.flush()
    bf = os.environ.get('BENCH_BYTES')
    if bf:
        with open(bf, 'w') as f:
            f.write(str(written))


main()
