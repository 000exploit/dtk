#!/usr/bin/env python3
# SPDX-License-Identifier: LGPL-2.1-or-later
"""Determinism and generator-feature checks for dtk-font-atlas."""
import os
import shutil
import struct
import subprocess
import sys
import tempfile

if len(sys.argv) < 4:
    print("usage: test-dtk-font-generator.py GEN REGULAR MONO [ITALIC MONO_BOLD MONO_ITALIC MONO_BOLD_ITALIC]")
    sys.exit(2)

gen, regular, mono = sys.argv[1:4]
extra = (sys.argv[4:] + ["", "", "", ""])[:4]
italic, mono_bold, mono_italic, mono_bold_italic = extra

fb_args = []
for cand in (
    "/usr/share/fonts/noto/NotoSansSymbols-Regular.ttf",
    "/usr/share/fonts/noto/NotoSansMono-Regular.ttf",
    "/usr/share/fonts/dejavu/DejaVuSansMono.ttf",
):
    if os.path.isfile(cand):
        fb_args += ["--fallback", cand]


def base_args(outdir):
    args = [
        gen,
        "--output-dir", outdir,
        "--regular", regular,
        "--mono", mono,
        "--sans-sizes", "12,14,16,20,24",
        "--sans-weights", "400,700",
    ]
    if italic:
        args += ["--italic", italic, "--sans-italic-sizes", "12,16",
                 "--sans-italic-weights", "400"]
    if mono_bold:
        args += ["--mono-bold", mono_bold, "--mono-bold-sizes", "16"]
    if mono_italic:
        args += ["--mono-italic", mono_italic, "--mono-italic-sizes", "16",
                 "--mono-italic-weights",
                 "400,700" if mono_bold_italic else "400"]
    if mono_bold_italic:
        args += ["--mono-bold-italic", mono_bold_italic]
    args += fb_args
    return args


def list_outputs(d):
    return sorted(os.listdir(d))


def read_all(d):
    result = {}
    for name in list_outputs(d):
        with open(os.path.join(d, name), "rb") as f:
            result[name] = f.read()
    return result


def run(cmd, expect_ok=True):
    p = subprocess.run(cmd, stdout=subprocess.PIPE, stderr=subprocess.PIPE)
    if expect_ok and p.returncode != 0:
        raise AssertionError(
            "command failed (%d): %s\nstdout:\n%s\nstderr:\n%s"
            % (p.returncode, " ".join(cmd), p.stdout.decode(),
               p.stderr.decode()))
    return p


def atlas_slice(data):
    flags = struct.unpack_from("<I", data, 16)[0]
    atlas_off, atlas_size = struct.unpack_from("<II", data, 60)
    return flags, data[atlas_off:atlas_off + atlas_size]


def main():
    with tempfile.TemporaryDirectory(prefix="dtk-font-gen-") as tmp:
        d1 = os.path.join(tmp, "a")
        d2 = os.path.join(tmp, "b")
        os.makedirs(d1)
        os.makedirs(d2)
        run(base_args(d1))
        run(base_args(d2))
        files1 = read_all(d1)
        files2 = read_all(d2)
        assert files1.keys() == files2.keys(), "output sets differ"
        assert "manifest.txt" in files1
        assert "dtk-fonts.gresource.xml" in files1
        for name in files1:
            assert files1[name] == files2[name], "non-deterministic output: " + name
        # Check compressed attribute appears by default and can be disabled.
        assert b'compressed="true"' in files1["dtk-fonts.gresource.xml"]

        # --list reports checksum ok and expected Adwaita family.
        listing = run([gen, "--list", os.path.join(d1, "sans-400-16.dtkfont")])
        out = listing.stdout.decode()
        assert "checksum: 0x" in out and "(ok)" in out, out
        assert "Adwaita Sans" in out, out
        if mono_bold:
            assert "mono-700-16.dtkfont" in files1
        if mono_italic:
            assert "monoitalic-400-16.dtkfont" in files1
            if mono_bold_italic:
                assert "monoitalic-700-16.dtkfont" in files1

        # Custom variable-font weight ladder: 400/500/600/700 all emitted
        # with distinct metadata and glyph coverage at 16px.
        d3 = os.path.join(tmp, "weights")
        os.makedirs(d3)
        run([
            gen, "--output-dir", d3,
            "--regular", regular, "--mono", mono,
            "--sans-sizes", "16", "--sans-weights", "400,500,600,700",
            "--sans-italic-sizes", "16", "--sans-italic-weights", "400",
            "--mono-sizes", "12", "--mono-weights", "400",
        ] + fb_args)
        slices = {}
        for w in (400, 500, 600, 700):
            fn = os.path.join(d3, "sans-%d-16.dtkfont" % w)
            assert os.path.isfile(fn), fn
            with open(fn, "rb") as f:
                data = f.read()
            flags, atl = atlas_slice(data)
            assert flags & 1, "4bpp flag expected"
            slices[w] = atl
            listing = run([gen, "--list", fn]).stdout.decode()
            assert "weight=%d" % w in listing, listing
        assert slices[400] != slices[700], "variable bold axis had no effect"
        assert slices[400] != slices[500] or slices[500] != slices[600] or \
            slices[600] != slices[700], "no weight intermediate variation"

        # Uncompressed resource XML fallback and 8bpp coverage option.
        d4 = os.path.join(tmp, "opts")
        os.makedirs(d4)
        run([
            gen, "--output-dir", d4,
            "--regular", regular, "--mono", mono,
            "--sans-sizes", "16", "--sans-weights", "400",
            "--mono-sizes", "12", "--mono-weights", "400",
            "--coverage-bits", "8", "--no-resource-compress",
        ])
        xml = open(os.path.join(d4, "dtk-fonts.gresource.xml"), "rb").read()
        assert b'compressed="true"' not in xml
        with open(os.path.join(d4, "sans-400-16.dtkfont"), "rb") as f:
            data = f.read()
        flags = struct.unpack_from("<I", data, 16)[0]
        assert (flags & 1) == 0, "8bpp flag should clear 4bpp bit"

        # Selective per-face coverage: small upright faces get 8bpp, large
        # display faces stay 4bpp; manifest records per-face bits.
        d5 = os.path.join(tmp, "selective")
        os.makedirs(d5)
        run([
            gen, "--output-dir", d5,
            "--regular", regular, "--mono", mono,
            "--sans-sizes", "12,24", "--sans-weights", "400",
            "--mono-sizes", "12,20", "--mono-weights", "400",
            "--coverage-bits", "selective",
        ] + fb_args)
        for fn, expect_4bpp in (("sans-400-12.dtkfont", False),
                                ("sans-400-24.dtkfont", True),
                                ("mono-400-12.dtkfont", False),
                                ("mono-400-20.dtkfont", True)):
            with open(os.path.join(d5, fn), "rb") as f:
                data = f.read()
            flags = struct.unpack_from("<I", data, 16)[0]
            assert bool(flags & 1) == expect_4bpp, (fn, flags)
        manifest = open(os.path.join(d5, "manifest.txt"), "r").read()
        by_name = {}
        for line in manifest.splitlines():
            if line.startswith("sans-") or line.startswith("mono-"):
                cols = line.split("\t")
                by_name[cols[0]] = cols
        assert by_name["sans-400-12.dtkfont"][18] == "8"
        assert by_name["sans-400-24.dtkfont"][18] == "4"
        assert by_name["mono-400-12.dtkfont"][18] == "8"
        assert by_name["mono-400-20.dtkfont"][18] == "4"

        # Invalid primary font path must fail with a clear diagnostic.
        bad = run([
            gen, "--output-dir", os.path.join(tmp, "bad"),
            "--regular", "/nonexistent/font.ttf", "--mono", mono,
            "--sans-sizes", "16", "--sans-weights", "400",
            "--mono-sizes", "12", "--mono-weights", "400",
        ], expect_ok=False)
        assert bad.returncode != 0
        assert b"cannot open font" in bad.stderr or b"regular" in bad.stderr

    print("test-dtk-font-generator: OK")
    return 0


if __name__ == "__main__":
    try:
        sys.exit(main())
    except AssertionError as e:
        print("FAIL:", e, file=sys.stderr)
        sys.exit(1)
