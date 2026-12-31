# Vendored third-party sources

All files here are unmodified upstream single-file libraries/headers, kept
with their upstream license notices so `dtk/media` builds standalone. No
external source media is included; test fixtures are synthetic (see
`../tests/fixtures/generate-fixtures.py`). Upstream README and license files
are included alongside the sources; the upstream copyright notices remain in
the license files and at the top/end of each source file.

| File | Upstream | Version | Copyright | License | Upstream docs |
| --- | --- | --- | --- | --- | --- |
| `minimp3.h` | https://github.com/lieff/minimp3 | copy from tester/third_party (MP3 decoder) | lieff / minimp3 authors (public-domain dedication) | CC0 1.0 Universal | `minimp3_README.md`, `minimp3_LICENSE` |
| `dr_flac.h` | https://github.com/mackron/dr_libs | v0.13.5 | Copyright 2023 David Reid | Public domain (Unlicense) or MIT-0, choose either | `dr_libs_README.md`, `LICENSE` |
| `dr_wav.h` | https://github.com/mackron/dr_libs | v0.14.7 | Copyright 2023 David Reid | Public domain (Unlicense) or MIT-0, choose either | `dr_libs_README.md`, `LICENSE` |
| `stb_vorbis.c` | https://github.com/nothings/stb | v1.25 | Copyright (c) 2017 Sean Barrett | Public domain or MIT (dual license, embedded at end of file) | `stb_README.md`, `stb_LICENSE.txt`, `stb_vorbis_LICENSE.txt` |
| `stb_image.h` | https://github.com/nothings/stb | v2.30 | Copyright (c) 2017 Sean Barrett | Public domain or MIT (dual license, embedded at end of file) | `stb_README.md`, `stb_LICENSE.txt`, `stb_image_LICENSE.txt` |

`LICENSE` in this directory is the full dr_libs dual-license text covering
`dr_flac.h` and `dr_wav.h`, matching the license statements at the end of
those headers. `minimp3_LICENSE` is the upstream CC0 1.0 text for `minimp3.h`.
`stb_LICENSE.txt` is the upstream stb repository license; the same dual-license
text is available per library in `stb_vorbis_LICENSE.txt` and
`stb_image_LICENSE.txt` and is embedded at the end of each stb source file.
The upstream READMEs are preserved as `*_README.md`; this README is the DTK
integration/provenance note.

Related upstream references for the optional/future backends (not vendored):
- PipeWire: https://gitlab.freedesktop.org/pipewire/pipewire
- ALSA: https://github.com/alsa-project/alsa-lib
- GLib/GIO: https://gitlab.gnome.org/GNOME/glib
- GStreamer (future video/GTK media layer only): https://gitlab.freedesktop.org/gstreamer/gstreamer
- Considered alternatives / references for future codec work: miniaudio https://github.com/mackron/miniaudio, Wuffs https://github.com/google/wuffs

See `../../../THIRD_PARTY_NOTICES.md` for the consolidated notice.
