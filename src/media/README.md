# DTK Media (`libdtk-media-1`)

Audio decoding, metadata, cover art, image decoding and PCM output for DTK.
It needs only GLib, GObject, GIO and the C library, and works with either
DTK's GLib or the system one.

Include `<dtk-media/dtk-media.h>`. The pkg-config name is `dtk-media-1`.

## Audio

| Format | Decoder |
| --- | --- |
| MP3 (Layers I-III) | minimp3 |
| FLAC (native and Ogg) | dr_flac |
| WAV (PCM, float, ADPCM) | dr_wav |
| Ogg Vorbis | stb_vorbis |

Opus is rejected as unsupported. AAC, WMA, MIDI and tracker formats are not
implemented.

`DtkMediaStream` opens a path, `GFile` or `GInputStream`, and outputs
interleaved F32 (default) or S16. It reads tags (ID3, Vorbis comments, WAV
INFO) and returns cover art as the original encoded bytes.

Limitations:
- The whole file is loaded into memory.
- No resampling, channel remixing or gapless playback.
- Not thread-safe.

## Images

`dtk_media_image_decode*()` returns RGBA8 pixels.

- Built in (stb_image): JPEG, BMP, GIF (first frame), PNM, TGA, PSD, HDR, PIC
- Optional system libraries: libjpeg (replaces stb for JPEG), libwebp, libtiff
- PNG is not included. DTK core registers its own codec.

Other codecs can be added with `dtk_media_image_codec_register()`.

Images are limited to 8192 px per side, 16M pixels and 64 MiB of output.

> **Security:** stb_image is a small fallback, not a hardened decoder. For
> untrusted input, use the system libraries.

## Audio output

| Backend | Notes |
| --- | --- |
| `pipewire` | Optional. `flush` does not drop data already sent to the server |
| `alsa` | Optional |
| `null` | Always built. For tests and headless use |

The default is PipeWire if its socket exists, then ALSA if a sound device is
present, then `null`. `DTK_AUDIO_BACKEND` forces a backend.

The sink is returned closed, so call `open()` first. Use one thread per sink;
the library does not create a playback thread for you.

## Build

```sh
meson setup build -Dmedia=true
meson compile -C build
meson test -C build media-stream media-sink media-image
```

Optional features take `auto`, `enabled` or `disabled`: `media-alsa`,
`media-pipewire`, `media-jpeg`, `media-webp`, `media-tiff`. Use
`-Dmedia=false` to skip the library.

## Not yet implemented

Player engine, resampling, volume and mixing, streaming decode, Opus and AAC,
playlists, device enumeration, video and GTK media widgets.

## License

LGPL-2.1-or-later. For vendored code, see `third_party/README.md` and
`../THIRD_PARTY_NOTICES.md`.
