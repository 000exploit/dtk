# `.dtkfont` format, version 1.0

A bitmap glyph atlas generated at build time by
`src/fonts/tools/dtk-font-atlas.c`. Generated files stay in the build
directory.

All integers are little-endian. Offsets are in bytes from the start of the
file unless noted. Readers must check offsets and lengths using 64-bit
arithmetic.

## Header (112 bytes)

| Offset | Type | Field |
| ---: | --- | --- |
| 0 | char[4] | Magic `DTKF` |
| 4 | u16 | Major version (1) |
| 6 | u16 | Minor version (0) |
| 8 | u32 | Header size (112) |
| 12 | u32 | File size |
| 16 | u32 | Flags |
| 20 | u16 | Pixel size (1..512) |
| 22 | u16 | CSS weight (100..900) |
| 24 | u16 | Ascent |
| 26 | u16 | Descent |
| 28 | u16 | Line height (at least ascent + descent) |
| 30 | u16 | x-height |
| 32 | u16 | Cap height |
| 34 | i16 | Underline position (negative is below baseline) |
| 36 | u16 | Underline thickness (at least 1) |
| 38 | u16 | Reserved (0) |
| 40 | u32 | Glyph count, including the missing glyph |
| 44 | u32 | Glyph entry size (18; readers accept larger) |
| 48 | u32 | Glyph table offset |
| 52 | u32 | Range count |
| 56 | u32 | Range table offset |
| 60 | u32 | Atlas offset |
| 64 | u32 | Atlas size |
| 68 | u32 | Family name offset |
| 72 | u32 | Family name length |
| 76 | u32 | Style name offset |
| 80 | u32 | Style name length |
| 84 | u32 | Source string offset |
| 88 | u32 | Source string length |
| 92 | u32 | Checksum |
| 96 | u32 | Requested code point count |
| 100 | u32 | Embedded fallback glyph count |
| 104 | u32 | Unresolved code point count |
| 108 | u32 | Reserved (0) |

Metrics are in pixels.

**Flags:** bit 0: 4bpp (otherwise 8bpp); bit 1: bold; bit 2: italic; bit 3:
monospace. Bits 4-31 must be zero.

**Checksum:** FNV-1a 32-bit over the whole file, with bytes 92-95 treated as
zero.

**Strings:** NUL-terminated UTF-8; lengths exclude the NUL. The source string
records the font, license, fallback sources and unresolved glyph count.

## Range table

Sorted, non-overlapping, inclusive pairs of `u32 first, u32 last`. They list
the code points mapped directly in this face. Glyph lookup does not use them.

## Glyph table

Entries are sorted by code point, without duplicates.

| Offset | Type | Field |
| ---: | --- | --- |
| 0 | u32 | Code point (`0xFFFFFFFF` is the missing glyph) |
| 4 | i16 | Advance |
| 6 | i16 | X offset from the pen position |
| 8 | i16 | Y offset from the baseline, positive up |
| 10 | u16 | Bitmap width |
| 12 | u16 | Bitmap height |
| 14 | u32 | Offset within the atlas (0 if empty) |

## Atlas

Tightly cropped bitmaps, packed in glyph table order without padding.

- **8bpp:** one byte per pixel; stride is `width`.
- **4bpp:** two pixels per byte, high nibble first; stride is
  `(width + 1) / 2`. An unused nibble is zero. Encoding is
  `(gray * 15 + 127) / 255`; decoding is `nibble * 17`.

The generator defaults to 4bpp. The Meson build uses
`--coverage-bits selective`: 8bpp for upright faces up to 16 px, 4bpp for
large and italic faces.

## Manifest

`/org/dtk/fonts/manifest.txt` is tab-separated UTF-8. The first line is
`DTKF-MANIFEST 1`. Later blank lines and lines starting with `#` are ignored.

Columns, in order:

```
filename pixel weight italic mono family style ascent descent line_height
x_height cap_height underline_position underline_thickness glyph_count
requested fallback_glyphs missing coverage_bits source fallback_face
```

`italic` and `mono` are 0 or 1. `fallback_face` is optional and names another
`.dtkfont`, used for glyphs not stored in this face.

## Packaging

The manifest and fonts are compiled into a GResource under `/org/dtk/fonts`.
Font entries are zlib-compressed. If `glib-compile-resources` does not support
this, use `-Dfont-compress=false`.

## Validation

`dtk_font_validate_blob()` rejects bad magic, version, sizes, flags, ranges,
bounds, ordering, code points, strings or checksums.
