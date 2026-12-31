# Third-Party Notices

DTK is licensed under LGPL-2.1-or-later (see LICENSE and the SPDX headers).
The third-party components listed below keep their own copyrights and
licenses. License texts are unmodified.

## Vendored libraries

Paths are relative to the group's directory.

### Compression (`src/gio/third_party/`)

- [miniz](https://github.com/richgel999/miniz) 3.1.2, MIT
  © 2013-2014 RAD Game Tools and Valve Software; 2010-2014 Rich Geldreich
  and Tenacious Software LLC; 2016 Martin Raiber
  `miniz/README.md`, `miniz/LICENSE`
- [libdeflate](https://github.com/ebiggers/libdeflate) 1.26
  (decompression only), MIT
  © 2016 Eric Biggers; 2024 Google LLC; see also per-file headers
  `libdeflate/README.md`, `libdeflate/COPYING`

### Audio decoding (`src/media/third_party/`)

- [minimp3](https://github.com/lieff/minimp3), CC0 1.0
  lieff and minimp3 authors; copied from `tester/third_party`
  `minimp3_README.md`, `minimp3_LICENSE`
- [dr_libs](https://github.com/mackron/dr_libs): `dr_flac.h` v0.13.5,
  `dr_wav.h` v0.14.7, Unlicense or MIT-0
  © 2023 David Reid
  `dr_libs_README.md`, `LICENSE`
- [stb](https://github.com/nothings/stb): `stb_vorbis.c` v1.25,
  public domain or MIT
  © 2017 Sean Barrett
  `stb_README.md`, `stb_LICENSE.txt`, `stb_vorbis_LICENSE.txt`

### Image decoding (`src/media/third_party/`)

- [stb](https://github.com/nothings/stb): `stb_image.h` v2.30,
  public domain or MIT
  © 2017 Sean Barrett
  `stb_README.md`, `stb_LICENSE.txt`, `stb_image_LICENSE.txt`

### Terminal emulation (`src/vte/libvterm/`)

- [libvterm](https://github.com/neovim/libvterm) 0.3.3 (Neovim fork), MIT
  © 2008 Paul Evans <leonerd@leonerd.org.uk>
  [Original project](https://www.leonerd.org.uk/code/libvterm/); commit
  `934bc2fbf21800ac3458a499df8820ca5fb45fd3` (2025-11-20)
  `README.upstream.md`, `README.md`, `LICENSE`

The dr_libs and stb licenses are also embedded at the end of each source file.
Upstream READMEs in `src/media/third_party/` may describe newer releases than
the vendored files. Integration notes are in each directory's `README.md`.

## Fonts and glyph data

No font binaries are committed. Glyph atlases are generated in the build
directory from fonts installed on the build machine. Details are in
src/fonts/README.md, and the OFL 1.1 text is in src/fonts/OFL-1.1.txt.

Adwaita Sans (adwaita-fonts 51.0, based on Inter), OFL-1.1
© Rasmus Andersson / RSMS; GNOME adwaita-fonts contributors.

Adwaita Mono (adwaita-fonts 51.0, based on Iosevka), OFL-1.1
© Renzhi Li (Belleve Invis); GNOME adwaita-fonts contributors.

Noto Sans Symbols, Noto Sans Mono (fallback glyphs), OFL-1.1
© Google LLC.

DejaVu Sans Mono (optional fallback), Bitstream Vera / DejaVu license
Bitstream, Inc.; Tavmjong Bah and DejaVu contributors.

Terminus16, Lat2 (fallback bitmap), OFL-1.1
Copyright (c) 1997-2004 Dimitar Zhekov <jim_com@mbox.cit.bg>.
Embedded in src/gsk/paint/font-terminus16.h.

## Protocols and API references

Parts of DTK follow GTK 4.24 and libadwaita API names and behavior. No
upstream source files are vendored, but some code is adapted or references
upstream design:

- src/gtk/dtk-kinetic-scrolling.{c,h}: adapted from GTK,
  Copyright (C) 2014 Lieven van der Heide.
- src/gsk/svg/gtk/svg/gtksvg.h, src/gtk/gtk/gtksvgwidget.h: GTK API design,
  Copyright (C) 2025 / 2026 Red Hat, Inc.

## Optional system dependencies

GnuTLS or mbedTLS, FreeType, Fontconfig, HarfBuzz, ALSA, PipeWire, libjpeg,
libwebp, libtiff, libdrm, libffi, PCRE2 and libxkbcommon are not part of DTK
and remain under their own licenses.
