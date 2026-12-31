#!/usr/bin/env python3
# SPDX-License-Identifier: LGPL-2.1-or-later
"""DTK granular core build-matrix runner.

Builds and tests DTK in fresh out-of-tree Meson build directories under
/tmp/opencode/dtk-matrix (or --out) for the core backend combinations:

  all-dtk              DTK GLib/GObject/GIO + DTK gsk/gdk/gtk/adw/fonts/media/vte
  system-core          system GLib/GObject/GIO + DTK gsk/gdk/gtk/adw/fonts/media/vte
  system-glib-dtk-gio  system GLib/GObject + DTK GIO + DTK gsk/gdk/gtk/adw-modules
  compat-system-glib   shared compatibility tests against system GLib/GIO
  dtk-glib-system-gio  unsupported reverse mix, verified to be refused clearly
  fontconfig-ft        optional all-dtk + FreeType + Fontconfig configuration
  freetype-no-fontconfig  optional all-dtk + FreeType with Fontconfig disabled

The host GLib/GObject/GIO/GTK4/libadwaita development packages and pkg-config
are required.  The script is host-only (no cross build) and forces
GSK_RENDERER=cpu and GDK_BACKEND=headless so a user's Vulkan/default GDK
selection cannot leak into the tests.
"""
from __future__ import annotations

import argparse
import fnmatch
import json
import os
import re
import shutil
import subprocess
import sys
import time
from dataclasses import dataclass, field
from pathlib import Path
from typing import Dict, List, Optional


@dataclass
class Config:
    name: str
    args: List[str]
    description: str
    expected_refusal: Optional[str] = None
    quick_tokens: List[str] = field(default_factory=list)


CONFIGS = [
    Config(
        name="all-dtk",
        args=["-Dtests=true", "-Dbackend-drm=true"],
        description="DTK GLib/GObject/GIO + DTK gsk/gdk/gtk/adw/fonts/media/vte",
        quick_tokens=["glib", "gobject", "gtype-compat", "gio", "paint",
                      "widgets", "first-surface", "svg", "csd", "dtk-font", "drm"],
    ),
    Config(
        name="system-core",
        args=["-Dcore-backend=system", "-Dgio-backend=system", "-Dtests=true"],
        description="system GLib/GObject/GIO + DTK gsk/gdk/gtk/adw/fonts/media/vte",
        quick_tokens=["widgets", "first-surface", "compat-widgets-layout",
                      "compat-gdk-gsk", "compat-gsk", "paint", "svg", "csd",
                      "dtk-font", "shell"],
    ),
    Config(
        name="system-glib-dtk-gio",
        args=["-Dcore-backend=system", "-Dgio-backend=dtk", "-Dtests=true"],
        description="system GLib/GObject + DTK GIO + DTK gsk/gdk/gtk/adw-modules",
        quick_tokens=["gtype-compat", "gio", "glistmodel", "gsettings", "gresource",
                      "gfilemonitor", "subprocess", "streams", "widgets",
                      "first-surface", "adw-dialogs"],
    ),
    Config(
        name="compat-system-glib",
        args=["-Dcompat_system_glib=true", "-Dtests=true"],
        description="shared compatibility tests against system GLib/GObject/GIO",
        quick_tokens=["compat-glib", "compat-gobject", "compat-gtype-compat",
                      "compat-gio", "compat-gsettings", "compat-gfilemonitor"],
    ),
    Config(
        name="dtk-glib-system-gio",
        args=["-Dcore-backend=dtk", "-Dgio-backend=system"],
        description="unsupported DTK GLib/GObject + system GIO mix (expected refusal)",
        expected_refusal="Unsupported backend combination",
    ),
]

# Optional font backend configurations (selected with --font-matrix or
# --only fontconfig-ft / --only freetype-no-fontconfig).
FONT_CONFIGS = [
    Config(
        name="fontconfig-ft",
        args=["-Dtests=true", "-Dbackend-drm=true", "-Dfreetype=enabled",
              "-Dfontconfig=enabled"],
        description="all-dtk + FreeType + Fontconfig system fonts",
        quick_tokens=["dtk-font", "dtk-font-fontconfig", "font-render",
                      "preferences", "widgets", "vte-terminal"],
    ),
    Config(
        name="freetype-no-fontconfig",
        args=["-Dtests=true", "-Dbackend-drm=true", "-Dfreetype=enabled",
              "-Dfontconfig=disabled"],
        description="all-dtk + FreeType only (Fontconfig disabled, lean atlas tests)",
        quick_tokens=["dtk-font", "dtk-font-fontconfig", "font-render",
                      "preferences", "vte-terminal"],
    ),
]
ALL_CONFIGS = CONFIGS + FONT_CONFIGS


def env_for_tests() -> Dict[str, str]:
    env = os.environ.copy()
    env["GSK_RENDERER"] = "cpu"
    env["GDK_BACKEND"] = "headless"
    env.pop("DISPLAY", None)
    env.pop("WAYLAND_DISPLAY", None)
    return env


def run_logged(cmd: List[str], log_path: Path, env: Dict[str, str],
               verbose: bool) -> int:
    log_path.parent.mkdir(parents=True, exist_ok=True)
    with log_path.open("w", encoding="utf-8", errors="replace") as log:
        proc = subprocess.Popen(
            cmd,
            stdout=subprocess.PIPE,
            stderr=subprocess.STDOUT,
            text=True,
            errors="replace",
            bufsize=1,
            env=env,
        )
        assert proc.stdout is not None
        for line in proc.stdout:
            log.write(line)
            if verbose:
                sys.stdout.write(line)
                sys.stdout.flush()
        return proc.wait()


def tail_file(path: Path, lines: int = 40) -> str:
    if not path.exists():
        return ""
    text = path.read_text(encoding="utf-8", errors="replace").splitlines()
    return "\n".join(text[-lines:])


def parse_test_counts(log_path: Path):
    if not log_path.exists():
        return None, None, None
    text = log_path.read_text(encoding="utf-8", errors="replace")
    def find(label: str) -> Optional[int]:
        m = re.search(rf"^{label}:\s+(\d+)\s*$", text, re.MULTILINE)
        return int(m.group(1)) if m else None
    return find("Ok"), find("Fail"), find("Skipped")


def list_tests(build_dir: Path, env: Dict[str, str]) -> List[str]:
    proc = subprocess.run(
        ["meson", "test", "-C", str(build_dir), "--list"],
        stdout=subprocess.PIPE,
        stderr=subprocess.STDOUT,
        text=True,
        errors="replace",
        env=env,
    )
    if proc.returncode != 0:
        return []
    return [line.strip() for line in proc.stdout.splitlines()
            if line.strip() and not line.startswith("Listing")]


def select_quick_tests(names: List[str], tokens: List[str]) -> List[str]:
    selected = []
    for name in names:
        short = name.split(":", 1)[-1]
        if any(token in short or token in name for token in tokens):
            selected.append(name)
    return selected


def run_config(cfg: Config, source_dir: Path, out_root: Path,
               jobs: int, quick: bool, keep: bool, verbose: bool,
               env: Dict[str, str]) -> Dict:
    cfg_dir = out_root / cfg.name
    build_dir = cfg_dir / "build"
    setup_log = cfg_dir / "setup.log"
    build_log = cfg_dir / "build.log"
    test_log = cfg_dir / "test.log"

    if cfg_dir.exists():
        shutil.rmtree(cfg_dir, ignore_errors=True)
    cfg_dir.mkdir(parents=True, exist_ok=True)

    result: Dict = {
        "name": cfg.name,
        "description": cfg.description,
        "status": "FAIL",
        "pass": None,
        "fail": None,
        "skip": None,
        "duration": 0.0,
        "logs": str(cfg_dir),
        "message": "",
    }
    started = time.monotonic()

    setup_cmd = ["meson", "setup", str(build_dir), str(source_dir)] + cfg.args
    if verbose:
        print("$ " + " ".join(setup_cmd))
    setup_rc = run_logged(setup_cmd, setup_log, env, verbose)
    setup_text = setup_log.read_text(encoding="utf-8", errors="replace")

    if cfg.expected_refusal is not None:
        if setup_rc != 0 and cfg.expected_refusal in setup_text:
            result["status"] = "PASS"
            result["message"] = "expected-refused: " + cfg.expected_refusal
            result["pass"] = 0
            result["fail"] = 0
            result["skip"] = 0
        elif setup_rc != 0:
            result["status"] = "FAIL"
            result["message"] = "configure failed with unexpected diagnostic"
        else:
            result["status"] = "FAIL"
            result["message"] = "unsupported mix unexpectedly configured"
        result["duration"] = time.monotonic() - started
        if not keep and build_dir.exists():
            shutil.rmtree(build_dir, ignore_errors=True)
        return result

    if setup_rc != 0:
        result["message"] = "meson setup failed"
        result["duration"] = time.monotonic() - started
        if not keep and build_dir.exists():
            shutil.rmtree(build_dir, ignore_errors=True)
        return result

    build_cmd = ["ninja", "-C", str(build_dir), "-j", str(jobs)]
    if verbose:
        print("$ " + " ".join(build_cmd))
    build_rc = run_logged(build_cmd, build_log, env, verbose)
    if build_rc != 0:
        result["message"] = "ninja build failed"
        result["duration"] = time.monotonic() - started
        if not keep and build_dir.exists():
            shutil.rmtree(build_dir, ignore_errors=True)
        return result

    test_cmd = ["meson", "test", "-C", str(build_dir), "--no-rebuild",
                "--print-errorlogs", "--num-processes", str(jobs)]
    if quick:
        available = list_tests(build_dir, env)
        selected = select_quick_tests(available, cfg.quick_tokens)
        if not selected:
            result["message"] = "no quick tests matched"
            result["duration"] = time.monotonic() - started
            if not keep and build_dir.exists():
                shutil.rmtree(build_dir, ignore_errors=True)
            return result
        test_cmd += selected
    if verbose:
        print("$ " + " ".join(test_cmd))
    test_rc = run_logged(test_cmd, test_log, env, verbose)
    passed, failed, skipped = parse_test_counts(test_log)
    if passed is not None and failed is not None and skipped is None:
        skipped = 0
    result["pass"] = passed
    result["fail"] = failed
    result["skip"] = skipped
    if test_rc == 0 and not failed:
        result["status"] = "PASS"
    else:
        result["status"] = "FAIL"
        result["message"] = "meson test failed"
    result["duration"] = time.monotonic() - started
    if not keep and build_dir.exists():
        shutil.rmtree(build_dir, ignore_errors=True)
    return result


def matches_only(name: str, patterns: List[str]) -> bool:
    if not patterns:
        return True
    for pat in patterns:
        if pat == name or fnmatch.fnmatch(name, pat) or pat in name:
            return True
    return False


def main(argv: Optional[List[str]] = None) -> int:
    parser = argparse.ArgumentParser(
        description="Run the DTK granular core build/test matrix.",
        formatter_class=argparse.RawDescriptionHelpFormatter,
        epilog=(
            "Configurations:\n" +
            "\n".join(f"  {c.name:<24} {c.description}" for c in ALL_CONFIGS) +
            "\n\nExamples:\n"
            "  src/tools/build-matrix.py --quick\n"
            "  src/tools/build-matrix.py --only system-core system-glib-dtk-gio --keep\n"
            "  src/tools/build-matrix.py --out /tmp/opencode/dtk-matrix --verbose\n"
        ),
    )
    parser.add_argument("--only", action="append", nargs="+", metavar="PATTERN",
                        help="run only configurations matching PATTERN "
                             "(substring or glob; accepts multiple patterns "
                             "and may be repeated)")
    parser.add_argument("--out", default="/tmp/opencode/dtk-matrix",
                        help="output root for build trees and logs "
                             "(default: /tmp/opencode/dtk-matrix)")
    parser.add_argument("--keep", action="store_true",
                        help="keep per-configuration build directories")
    parser.add_argument("--verbose", action="store_true",
                        help="stream meson/ninja/meson-test output")
    parser.add_argument("--jobs", type=int, default=os.cpu_count() or 1,
                        help="parallel ninja/meson-test jobs (default: CPUs)")
    parser.add_argument("--quick", action="store_true",
                        help="run a fast representative subset of tests")
    parser.add_argument("--font-matrix", action="store_true",
                        help="also run the optional fontconfig-ft and "
                             "freetype-no-fontconfig configurations")
    parser.add_argument("--list", action="store_true",
                        help="list configurations and exit")
    opts = parser.parse_args(argv)

    if opts.list:
        for cfg in ALL_CONFIGS:
            print(f"{cfg.name:<24} {cfg.description}")
        return 0
    if opts.jobs < 1:
        parser.error("--jobs must be >= 1")

    only_patterns: List[str] = []
    for group in (opts.only or []):
        only_patterns.extend(group)
    opts.only = only_patterns

    source_dir = Path(__file__).resolve().parents[2]
    out_root = Path(opts.out).resolve()
    out_root.mkdir(parents=True, exist_ok=True)
    env = env_for_tests()

    base_configs = list(CONFIGS)
    if opts.font_matrix:
        base_configs += FONT_CONFIGS
    pool = ALL_CONFIGS if opts.only else base_configs
    selected = [c for c in pool if matches_only(c.name, opts.only)]
    if not selected:
        print("No configurations matched --only; available: " +
              ", ".join(c.name for c in ALL_CONFIGS), file=sys.stderr)
        return 2

    results = []
    for cfg in selected:
        print(f"[matrix] {cfg.name}: {cfg.description} ...", flush=True)
        if cfg.expected_refusal is not None:
            res = run_config(cfg, source_dir, out_root, opts.jobs, opts.quick,
                             opts.keep, opts.verbose, env)
        else:
            res = run_config(cfg, source_dir, out_root, opts.jobs, opts.quick,
                             opts.keep, opts.verbose, env)
        results.append(res)
        detail = res["status"]
        if res["status"] != "PASS" and res["message"]:
            detail += f" ({res['message']})"
        print(f"[matrix] {cfg.name}: {detail} ({res['duration']:.1f}s)", flush=True)
        if res["status"] != "PASS":
            for log_name in ("setup.log", "build.log", "test.log"):
                log_path = Path(res["logs"]) / log_name
                if log_path.exists() and log_path.stat().st_size:
                    print(f"---- {log_path} (tail) ----")
                    print(tail_file(log_path, 35))
            if cfg.expected_refusal is None and res["fail"] not in (None, 0):
                pass

    # Summary table
    print()
    header = f"{'Configuration':<22} {'Status':<10} {'Pass':>5} {'Fail':>5} {'Skip':>5}  {'Time':>7}  {'Logs':<40}"
    print(header)
    print("-" * len(header))
    bad = False
    for res in results:
        if res["status"] != "PASS":
            bad = True
        p = "-" if res["pass"] is None else str(res["pass"])
        f = "-" if res["fail"] is None else str(res["fail"])
        s = "-" if res["skip"] is None else str(res["skip"])
        status = res["status"]
        print(f"{res['name']:<22} {status:<10} {p:>5} {f:>5} {s:>5}  "
              f"{res['duration']:>6.1f}s  {res['logs']}")
    print()
    for res in results:
        if res["message"]:
            print(f"{res['name']}: {res['message']}")
    summary_path = out_root / "summary.json"
    try:
        summary_path.write_text(json.dumps(results, indent=2) + "\n",
                                encoding="utf-8")
        print(f"Summary JSON: {summary_path}")
    except OSError:
        pass
    if bad:
        print("BUILD MATRIX: FAILED", file=sys.stderr)
        return 1
    print("BUILD MATRIX: OK (all selected configurations passed; "
          "expected-refused mode verified)")
    return 0


if __name__ == "__main__":
    sys.exit(main())
