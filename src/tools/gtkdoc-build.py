#!/usr/bin/env python3
# SPDX-License-Identifier: LGPL-2.1-or-later
"""Build DTK reference documentation with real gtk-doc tools.

No documentation tree is kept in the source tree: this helper scans the
public headers directly, generates a minimal DocBook main file in the build
directory and runs gtkdoc-scan/mkdb/mkhtml/fixxref out-of-tree.
"""
import argparse
import html
import os
import shutil
import re
import subprocess
import sys

SCAN_DEFAULT_IGNORE = (
    "_GLIB_EXTERN|G_GNUC_|G_DEPRECATED|GLIB_DEPRECATED|GLIB_AVAILABLE|"
    "GTK_DEPRECATED|GTK_AVAILABLE|GDK_DEPRECATED|GDK_AVAILABLE|"
    "G_GNUC_INTERNAL|DTK_PUBLIC|DTW_API|G_BEGIN_DECLS|G_END_DECLS"
)


def run(cmd, cwd):
    print("gtk-doc:", " ".join(cmd), flush=True)
    subprocess.run(cmd, cwd=cwd, check=True)


def write_main_xml(path, book_id, title, chapters):
    lines = [
        '<?xml version="1.0"?>',
        '<!DOCTYPE book PUBLIC "-//OASIS//DTD DocBook XML 4.3//EN"',
        '  "http://www.oasis-open.org/docbook/xml/4.3/docbookx.dtd">',
        f'<book id="{html.escape(book_id)}" xmlns:xi="http://www.w3.org/2001/XInclude">',
        f'  <title>{html.escape(title)}</title>',
    ]
    for idx, (ctitle, basename) in enumerate(chapters):
        lines += [
            f'  <chapter id="chapter-{idx}">',
            f'    <title>{html.escape(ctitle)}</title>',
            f'    <xi:include href="xml/{html.escape(basename)}.xml"/>',
            '  </chapter>',
        ]
    lines.append('</book>')
    with open(path, "w", encoding="utf-8") as f:
        f.write("\n".join(lines) + "\n")


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--module", required=True)
    ap.add_argument("--book-id", required=True)
    ap.add_argument("--title", required=True)
    ap.add_argument("--out-dir", required=True)
    ap.add_argument("--stamp", required=True)
    ap.add_argument("--src-dir", action="append", required=True)
    ap.add_argument("--chapter", action="append", required=True,
                    help="TITLE=XML_BASENAME")
    ap.add_argument("--ignore-headers", action="append", default=[])
    ap.add_argument("--ignore-decorators", default=SCAN_DEFAULT_IGNORE)
    args = ap.parse_args()

    out_dir = os.path.abspath(args.out_dir)
    html_dir = os.path.join(out_dir, "html")
    xml_dir = os.path.join(out_dir, "xml")
    os.makedirs(out_dir, exist_ok=True)
    shutil.rmtree(html_dir, ignore_errors=True)
    os.makedirs(html_dir, exist_ok=True)
    # Always regenerate sections from headers (headers are source of truth).
    for name in os.listdir(out_dir):
        if name.startswith(args.module + "-") or name.startswith(args.module + "."):
            p = os.path.join(out_dir, name)
            if os.path.isfile(p):
                os.unlink(p)
    shutil.rmtree(xml_dir, ignore_errors=True)

    main_xml = os.path.join(out_dir, args.module + "-main.xml")
    chapters = []
    for spec in args.chapter:
        title, sep, basename = spec.partition("=")
        if not sep or not basename:
            sys.exit(f"bad --chapter value: {spec}")
        chapters.append((title, basename))
    write_main_xml(main_xml, args.book_id, args.title, chapters)

    scan = ["gtkdoc-scan", f"--module={args.module}",
            f"--ignore-decorators={args.ignore_decorators}"]
    for d in args.src_dir:
        scan.append(f"--source-dir={os.path.abspath(d)}")
    if args.ignore_headers:
        scan.append("--ignore-headers=" + " ".join(args.ignore_headers))
    run(scan, out_dir)

    # gtkdoc-scan groups symbols by header file. A type that is declared as a
    # forward typedef in one header and defined in another ends up in two
    # sections; gtkdoc-mkdb then processes the struct twice and reports the
    # fields of the second declaration as missing. Keep only the first
    # occurrence so each symbol is documented once.
    sections_path = os.path.join(out_dir, args.module + "-sections.txt")
    if os.path.isfile(sections_path):
        seen = set()
        lines = []
        with open(sections_path, encoding="utf-8") as f:
            for line in f:
                stripped = line.strip()
                if re.match(r"^[A-Za-z_][A-Za-z0-9_]*$", stripped):
                    if stripped in seen:
                        continue
                    seen.add(stripped)
                lines.append(line)
        with open(sections_path, "w", encoding="utf-8") as f:
            f.writelines(lines)

    mkdb = ["gtkdoc-mkdb", f"--module={args.module}", "--output-format=xml",
            "--xml-mode", f"--main-sgml-file={main_xml}"]
    for d in args.src_dir:
        mkdb.append(f"--source-dir={os.path.abspath(d)}")
    run(mkdb, out_dir)

    # gtkdoc-mkhtml resolves xi:include href="xml/..." relative to the main
    # XML directory (out_dir), which is the parent of html/.
    run(["gtkdoc-mkhtml", f"--path={out_dir}:{os.path.dirname(os.path.abspath(main_xml))}",
         args.module, f"../{os.path.basename(main_xml)}"], html_dir)
    run(["gtkdoc-fixxref", f"--module={args.module}", "--module-dir=html"], out_dir)

    with open(args.stamp, "w", encoding="utf-8") as f:
        f.write("ok\n")
    print(f"Documentation generated in {html_dir}", flush=True)


if __name__ == "__main__":
    main()
