# DTK embedded fonts (`src/fonts/`)

Builds a compact font atlas (Adwaita Sans and Adwaita Mono) and embeds it into
DTK as a GResource. Default builds need no FreeType, Fontconfig, HarfBuzz or
Pango at runtime.

The `dtk_font_*` API (`include/dtk-font.h`) is internal. The file format is
described in `FORMAT.md`.

## Build requirements

The build machine needs FreeType development files, `glib-compile-resources`
and the source fonts. No font binaries or generated atlases are committed.

If fonts are not found automatically, set their paths:

```sh
meson setup build \
  -Dfont-regular=/path/AdwaitaSans-Regular.ttf \
  -Dfont-mono=/path/AdwaitaMono-Regular.ttf
```

Other options: `font-italic`, `font-bold`, `font-mono-bold`,
`font-mono-italic`, `font-mono-bold-italic`, `font-fallback` (colon-separated)
and `font-compress` (default `true`).

## Optional runtime backends

All are disabled by default.

| Feature | How to enable | Effect |
| --- | --- | --- |
| FreeType | `-Dfreetype=enabled` | Any size and weight |
| Fontconfig | also `-Dfontconfig=enabled` | System font families |
| HarfBuzz | used with FreeType if found | Shaping, kerning, ligatures |

Runtime variables:

| Variable | Effect |
| --- | --- |
| `DTK_FONT`, `DTK_FONT_BOLD` | Proportional font files |
| `DTK_FONT_MONO`, `DTK_FONT_MONO_BOLD` | Monospace font files |
| `DTK_FREETYPE_HINTING` | `native` (default), `light`, `auto`, `none` |
| `DTK_NO_HARFBUZZ=1` | Disable shaping |
| `DTK_TEXT_GAMMA` | Text contrast (default 1.0) |

## Embedded faces

32 faces:

| Face | Sizes (px) | Weights |
| --- | --- | --- |
| Sans | 11-16, 18, 20, 24, 27, 32 | 400, 700 |
| Sans italic | 12, 16 | 400 |
| Mono | 12, 14, 16, 20, 24 | 400 |
| Mono bold | 16 | 700 |
| Mono italic | 16 | 400, 700 |

Missing sizes use the nearest one, without scaling. The atlas covers Latin,
Cyrillic, punctuation, arrows, technical symbols and box drawing (952 code
points). Glyphs missing from Adwaita come from Mono faces and Noto fonts.

The compiled resource is about 1.2 MiB.

## Limitations

- No BiDi or proper line breaking
- No general font fallback for complex scripts
- Selection inside ligatures is approximate

## Tests

The `dtk-font`, `dtk-font-generator` and `dtk-font-fontconfig` tests cover
this directory. The Fontconfig test is skipped when the backend is disabled.

## Licenses

| Font | Copyright | License |
| --- | --- | --- |
| Adwaita Sans (based on Inter) | Rasmus Andersson; GNOME contributors | OFL-1.1 |
| Adwaita Mono (based on Iosevka) | Renzhi Li; GNOME contributors | OFL-1.1 |
| Noto Sans Symbols, Noto Sans Mono | Google LLC | OFL-1.1 |
| DejaVu Sans Mono (if used) | Bitstream, Inc.; DejaVu contributors | Bitstream Vera / DejaVu |
| Terminus16 (legacy fallback) | Dimitar Zhekov | OFL-1.1 |

The OFL text is in `OFL-1.1.txt`. Keep these notices when redistributing
generated atlases.
