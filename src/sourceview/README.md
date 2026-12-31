# DTK GtkSourceView 5 compatibility layer

A partial implementation of GtkSourceView 5 (version 5.22.0) on top of DTK's
text widgets. It does not link against system GTK or GtkSourceView.

It is enabled by default with `-Dsourceview=true` and skipped when
`graphics=false`. Syntax highlighting needs `libpcre2-8`. The pkg-config name
is `gtksourceview-5`.

## Features

- Upstream `.lang` files (version 2.0), including embedded languages
- Language detection by file name, MIME type or content
- Upstream style schemes, with built-in `Classic` and `Classic-dark`
- Incremental highlighting and context classes
- Colors, bold, italic, underline and strikethrough in `GtkTextView`

Language specs are searched for in the user and system data directories
(`gtksourceview-5` and `gtksourceview-4`). Add more directories with
`DTK_SOURCEVIEW_LANGUAGE_PATH`.

## Limitations

- No completion popup (the completion classes exist)
- No gutter, line numbers, snippets, search, annotations or auto-indent
- No bracket highlighting or file loading and saving
- Schemes do not change the view background; custom underline colors and font
  families are not rendered
- `paragraph-background` is not painted
- Cursor and selection geometry ignore text styling
- Some rare `.lang` regex and context behavior differs from upstream

## Performance

4000-line C file, headless CPU, GCC 16 `-O3`:

| Operation | Time |
| --- | --- |
| Initial highlight | ~325 ms |
| Single-line insert | ~0.48 ms |
| Opening an unclosed `/*` near the top | ~11 ms |

## Tests

```sh
meson setup build dtk -Dtests=true -Dwerror=true
ninja -C build
meson test -C build --print-errorlogs
```

Tests use specs and schemes from `data/`. Set `SV_TEST_DATA_DIR` to use
another directory.
