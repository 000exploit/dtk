#!/usr/bin/env python3
# SPDX-License-Identifier: LGPL-2.1-or-later
import json
import os
import shutil
import subprocess
import sys
import tempfile

tool = sys.argv[1]
make_capture = sys.argv[2]
dtk_perf = sys.argv[3] if len(sys.argv) > 3 else None
failures = 0

def check(cond, msg):
    global failures
    if not cond:
        print("FAIL:", msg, file=sys.stderr)
        failures += 1

def run(cmd, env=None):
    return subprocess.run(cmd, env=env, stdout=subprocess.PIPE,
                          stderr=subprocess.PIPE, text=True)

def run_bytes(cmd, env=None):
    return subprocess.run(cmd, env=env, stdout=subprocess.PIPE,
                          stderr=subprocess.PIPE)

tmp = tempfile.mkdtemp(prefix="dtk-sysprof-tool-")
try:
    synth = os.path.join(tmp, "synthetic.syscap")
    r = run([make_capture, synth])
    check(r.returncode == 0, f"make-test-syscap failed: {r.stderr}")

    r = run([tool, "--summary", synth])
    check(r.returncode == 0 and "Capture summary" in r.stdout, f"summary failed: {r.stderr}")
    check("synthetic.span" in r.stdout and "synthetic_counter" in r.stdout,
          "summary missing synthetic data")

    r = run([tool, "--marks", synth])
    check(r.returncode == 0 and "DTKTest" in r.stdout and "synthetic.span" in r.stdout,
          "marks output missing synthetic span")

    r = run([tool, "--counters", synth])
    check(r.returncode == 0 and "synthetic_counter" in r.stdout, "counters output missing")

    r = run([tool, "--timeline", synth])
    check(r.returncode == 0 and "hello span" in r.stdout, "timeline output missing")

    r = run([tool, "--json", synth])
    check(r.returncode == 0, f"json failed: {r.stderr}")
    try:
        data = json.loads(r.stdout)
        check(data.get("marks") == 2, f"json marks expected 2 got {data.get('marks')}")
        check(any(m["name"] == "synthetic.span" for m in data.get("mark_stats", [])),
              "json missing synthetic.span")
        check(any(c["name"] == "synthetic_counter" for c in data.get("counters", [])),
              "json missing synthetic_counter")
    except Exception as e:
        check(False, f"invalid json: {e}")

    html = os.path.join(tmp, "report.html")
    r = run([tool, "--html", html, synth])
    check(r.returncode == 0 and os.path.exists(html), f"html failed: {r.stderr}")
    if os.path.exists(html):
        text = open(html, encoding="utf-8").read()
        check("DTK Sysprof report" in text and "synthetic.span" in text,
              "html missing report content")

    if dtk_perf:
        env = os.environ.copy()
        env.update({"GDK_BACKEND": "headless", "GSK_RENDERER": "cpu"})
        env.pop("SYSPROF_TRACE_FD", None)
        env.pop("SYSPROF_CONTROL_FD", None)
        env.pop("DTK_SYSPROF", None)
        dtk = os.path.join(tmp, "dtk.syscap")
        r = run([tool, "record", "--force", dtk, "--", dtk_perf,
                 "--mode", "widgets", "--frames", "3", "--warmup", "1"], env=env)
        check(r.returncode == 0 and os.path.exists(dtk),
              f"record failed rc={r.returncode}: {r.stderr}")
        r = run([tool, "--marks", dtk])
        check(r.returncode == 0, f"marks dtk failed: {r.stderr}")
        for needle in ["GTK", "frame.paint", "GDK", "frame.advance",
                       "GSK", "cpu.draw", "frame.damage"]:
            check(needle in r.stdout, f"dtk capture missing mark {needle}")
        r = run([tool, "--counters", dtk])
        check(r.returncode == 0, f"counters dtk failed: {r.stderr}")
        for needle in ["frames", "damage_pixels", "frame_advances", "render_calls"]:
            check(needle in r.stdout, f"dtk capture missing counter {needle}")
        r = run([tool, "--frames", dtk])
        check(r.returncode == 0 and "frames=" in r.stdout and "frames=0" not in r.stdout,
              f"dtk frames output bogus: {r.stdout} {r.stderr}")
        r = run([tool, "--json", dtk])
        try:
            data = json.loads(r.stdout)
            check(len(data.get("frame_data", [])) > 0, "dtk json has no frame_data")
        except Exception as e:
            check(False, f"dtk invalid json: {e}")

        merged = os.path.join(tmp, "merged.syscap")
        r = run([tool, "--merge", "--force", merged, synth, dtk])
        check(r.returncode == 0 and os.path.exists(merged), f"merge failed: {r.stderr}")
        r = run([tool, "--marks", merged])
        check("synthetic.span" in r.stdout and "frame.paint" in r.stdout,
              "merged capture missing marks")

        # The tool must also read captures produced by system sysprof-cli,
        # and its merged output must be readable by system sysprof-cli.
        cli = shutil.which("sysprof-cli")
        if cli:
            syscap = os.path.join(tmp, "sysprof-cli.syscap")
            env2 = os.environ.copy()
            env2.pop("LD_LIBRARY_PATH", None)
            env2.pop("SYSPROF_TRACE_FD", None)
            env2.pop("SYSPROF_CONTROL_FD", None)
            r = run([cli, "--use-trace-fd", "--no-perf", "--no-decode",
                     "--no-sysprofd", "--no-cpu", "--no-disk", "--no-memory",
                     "--no-network", "--no-battery", "--force", syscap, "--",
                     "/bin/sleep", "0.05"], env=env2)
            check(r.returncode == 0 and os.path.exists(syscap),
                  f"sysprof-cli capture failed rc={r.returncode}: {r.stderr}")
            if os.path.exists(syscap):
                r = run([tool, "--summary", syscap])
                check(r.returncode == 0 and "Capture summary" in r.stdout,
                      f"tool failed on sysprof-cli capture: {r.stderr}")
                r = run_bytes([cli, "--merge", merged, syscap], env=env2)
                check(r.returncode == 0 and len(r.stdout) > 256,
                      f"sysprof-cli failed to merge tool output: {r.stderr!r}")
                sysmerged = os.path.join(tmp, "sysmerged.syscap")
                with open(sysmerged, "wb") as f:
                    f.write(r.stdout)
                r = run([tool, "--marks", sysmerged])
                check(r.returncode == 0 and "frame.paint" in r.stdout
                      and "synthetic.span" in r.stdout,
                      "tool failed to read sysprof-cli merged capture")
finally:
    shutil.rmtree(tmp, ignore_errors=True)

if failures:
    print(f"test-sysprof-tool: {failures} failure(s)", file=sys.stderr)
    sys.exit(1)
print("test-sysprof-tool: all checks passed")
