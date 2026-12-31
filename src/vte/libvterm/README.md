# Vendored libvterm core (MIT)

This directory contains an unmodified copy of the libvterm 0.3.3 fork that is
also present at `third_party/libvterm` (commit
`934bc2fbf21800ac3458a499df8820ca5fb45fd3`, 2025-11-20). It is vendored here so
`dtk/vte` builds standalone inside DTK without reaching outside the `dtk/`
tree.

- Upstream project: https://github.com/neovim/libvterm (fork of
  https://www.leonerd.org.uk/code/libvterm/)
- Upstream README: preserved as `README.upstream.md`; this file is the DTK
  integration/provenance note.
- License: MIT, Copyright (c) 2008 Paul Evans <leonerd@leonerd.org.uk> (see
  `LICENSE`, preserved verbatim from the upstream commit). The upstream source
  files do not carry per-file copyright headers; the copyright and permission
  notice are in `LICENSE`.
- Compiled files: `src/{encoding,keyboard,mouse,parser,pen,screen,state,unicode,vterm}.c`
  into a hidden internal static library (`libvte-libvterm.a`). The generated
  tables under `src/encoding/`, `src/fullwidth.inc` and the public headers under
  `include/` are included as-is.
- No changes are made to the vendored sources.

See `../../../THIRD_PARTY_NOTICES.md` for the consolidated notice.
