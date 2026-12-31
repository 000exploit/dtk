#!/usr/bin/env python3
# SPDX-License-Identifier: LGPL-2.1-or-later
"""Regenerate synthetic media fixtures for dtk-media tests.

Everything here is generated locally from sine tones, solid-color images and
hand-written tags; no third-party media is embedded. Requires python3, PIL
(Pillow), lame, flac, oggenc, vorbiscomment and (optionally) ffmpeg for the
optional formats. Fixtures are intentionally tiny (<= 0.5 s audio, 24x16 px
images) so they can be committed alongside the tests.
"""
import base64
import io
import math
import os
import struct
import subprocess
import sys
import tempfile
import wave
from PIL import Image, ImageDraw

HERE = os.path.dirname(os.path.abspath(__file__))
TMP = tempfile.mkdtemp(prefix="dtk-media-fixtures-")


def run(args):
    subprocess.run(args, check=True, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)


def write_wav_manual(path, rate, channels, bits, samples, infos=None):
    """Write PCM WAV (8-bit unsigned or 16-bit signed) with optional LIST INFO."""
    if bits == 8:
        data = bytes(samples)
        fmt_tag, block_align = 1, channels
    elif bits == 16:
        data = b"".join(struct.pack("<h", s) for s in samples)
        fmt_tag, block_align = 1, channels * 2
    else:
        raise ValueError(bits)
    fmt = struct.pack("<HHIIHH", fmt_tag, channels, rate, rate * block_align, block_align, bits)
    chunks = b"fmt " + struct.pack("<I", len(fmt)) + fmt
    if infos:
        body = b"INFO"
        for key, value in infos:
            raw = value.encode("utf-8") + b"\x00"
            body += key + struct.pack("<I", len(raw)) + raw
            if len(raw) & 1:
                body += b"\x00"
        chunks += b"LIST" + struct.pack("<I", len(body)) + body
    chunks += b"data" + struct.pack("<I", len(data)) + data
    if len(data) & 1:
        chunks += b"\x00"
    riff = b"RIFF" + struct.pack("<I", 4 + len(chunks)) + b"WAVE" + chunks
    with open(path, "wb") as f:
        f.write(riff)


def make_tone(seconds, rate, channels, freq_l, freq_r, amp_l, amp_r):
    n = int(seconds * rate)
    out = []
    for i in range(n):
        t = i / rate
        l = int(round(amp_l * 32767 * math.sin(2 * math.pi * freq_l * t)))
        if channels == 2:
            r = int(round(amp_r * 32767 * math.sin(2 * math.pi * freq_r * t)))
            out.extend((l, r))
        else:
            out.append(l)
    return out


def make_images():
    # 24x16 test image with four distinct quadrants and an opaque alpha.
    img = Image.new("RGBA", (24, 16), (0, 0, 0, 255))
    px = img.load()
    for y in range(16):
        for x in range(24):
            if x < 12 and y < 8:
                px[x, y] = (255, 0, 0, 255)
            elif x >= 12 and y < 8:
                px[x, y] = (0, 255, 0, 255)
            elif x < 12 and y >= 8:
                px[x, y] = (0, 0, 255, 255)
            else:
                px[x, y] = (255, 255, 0, 255)
    img.save(os.path.join(HERE, "fixture.png"))
    img.convert("RGB").save(os.path.join(HERE, "fixture.jpg"), quality=95, subsampling=0)
    img.convert("RGB").save(os.path.join(HERE, "fixture.bmp"))
    img.convert("RGB").save(os.path.join(HERE, "fixture.pnm"))
    img.convert("RGB").save(os.path.join(HERE, "fixture.tga"))
    img.convert("RGB").save(os.path.join(HERE, "fixture.tiff"))
    img.convert("RGB").save(os.path.join(HERE, "fixture.webp"), quality=95)
    # GIF: two-frame animation, first frame red/green, second frame blue.
    g1 = Image.new("RGB", (24, 16), (255, 0, 0))
    g2 = Image.new("RGB", (24, 16), (0, 0, 255))
    g1.save(os.path.join(HERE, "fixture.gif"), save_all=True, append_images=[g2],
            duration=100, loop=0)
    # 16x16 solid cover for audio fixtures.
    cover = Image.new("RGB", (16, 16), (200, 40, 90))
    d = ImageDraw.Draw(cover)
    d.rectangle([4, 4, 11, 11], fill=(20, 200, 120))
    cover.save(os.path.join(HERE, "cover.jpg"), quality=92, subsampling=0)
    cover.save(os.path.join(HERE, "cover.png"))
    return img


def flac_picture_block(png_bytes, mime="image/png", desc="Front cover", ptype=3):
    # FLAC METADATA_BLOCK_PICTURE body (without the 4-byte metadata header).
    return (struct.pack(">II", ptype, len(mime)) + mime.encode() +
            struct.pack(">I", len(desc)) + desc.encode("utf-8") +
            struct.pack(">IIIII", 16, 16, 24, 0, len(png_bytes)) + png_bytes)


def id3_syncsafe(n):
    return bytes(((n >> 21) & 0x7f, (n >> 14) & 0x7f, (n >> 7) & 0x7f, n & 0x7f))


def id3_frame(fid, payload):
    return fid.encode("latin1") + struct.pack(">I", len(payload)) + b"\x00\x00" + payload


def id3_text(enc, text):
    if enc == 0:
        return b"\x00" + text.encode("latin1")
    if enc == 1:
        return b"\x01" + b"\xff\xfe" + text.encode("utf-16-le")
    if enc == 3:
        return b"\x03" + text.encode("utf-8")
    raise ValueError(enc)


def build_id3v2(tags, cover_jpg):
    frames = b""
    for fid, enc, text in tags:
        frames += id3_frame(fid, id3_text(enc, text))
    comm = b"\x00eng" + b"\x00" + b"Synthetic MP3 fixture"
    frames += id3_frame("COMM", comm)
    apic = b"\x00" + b"image/jpeg\x00" + bytes([3]) + b"Front cover\x00" + cover_jpg
    frames += id3_frame("APIC", apic)
    header = b"ID3" + bytes((3, 0, 0)) + id3_syncsafe(len(frames))
    return header + frames


def build_id3v1(title, artist, album, year, comment, track):
    def fix(s, n):
        b = s.encode("latin1")[:n]
        return b + b"\x00" * (n - len(b))
    return (b"TAG" + fix(title, 30) + fix(artist, 30) + fix(album, 30) +
            fix(year, 4) + fix(comment, 28) + b"\x00" + bytes([track, 0xFF]))


def main():
    make_images()
    cover_png = open(os.path.join(HERE, "cover.png"), "rb").read()
    cover_jpg = open(os.path.join(HERE, "cover.jpg"), "rb").read()

    # WAV stereo 44.1 kHz 16-bit, 0.5 s, plus LIST INFO tags.
    stereo = make_tone(0.5, 44100, 2, 440.0, 660.0, 0.5, 0.25)
    write_wav_manual(os.path.join(HERE, "test.wav"), 44100, 2, 16, stereo, infos=[
        (b"INAM", "DTK Test WAV"), (b"IART", "DTK Tester"),
        (b"IPRD", "Media M1"), (b"ICMT", "Synthetic WAV fixture"),
        (b"ICRD", "2026"), (b"IGNR", "Test"), (b"ITRK", "2"),
    ])
    # WAV mono 8 kHz 8-bit unsigned, 0.25 s.
    mono8 = make_tone(0.25, 8000, 1, 220.0, 0, 0.4, 0)
    u8 = [max(0, min(255, int(round(128 + s / 257)))) for s in mono8]
    write_wav_manual(os.path.join(HERE, "test-mono-8k.wav"), 8000, 1, 8, u8)

    plain_wav = os.path.join(TMP, "plain.wav")
    write_wav_manual(plain_wav, 44100, 2, 16, stereo)

    # FLAC with Vorbis comments and PICTURE block.
    flac_path = os.path.join(HERE, "test.flac")
    run(["flac", "-s", "-f", "-o", flac_path, plain_wav,
         "--tag=TITLE=DTK Test FLAC", "--tag=ARTIST=DTK Tester",
         "--tag=ALBUM=Media M1", "--tag=TRACKNUMBER=5",
         "--tag=GENRE=Electronic", "--tag=DATE=2026",
         "--tag=COMMENT=Synthetic FLAC fixture",
         "--picture=3|image/jpeg|Front cover|16x16x24|" + os.path.join(HERE, "cover.jpg")])

    # OGG Vorbis with comments and METADATA_BLOCK_PICTURE.
    ogg_path = os.path.join(HERE, "test.ogg")
    run(["oggenc", "-Q", "-q", "3", "--utf8", "-t", "DTK Test OGG",
         "-a", "DTK Tester", "-l", "Media M1", "-N", "4", "-G", "Electronic",
         "-d", "2026", "-c", "COMMENT=Synthetic OGG fixture",
         "-o", ogg_path, plain_wav])
    pic_b64 = base64.b64encode(flac_picture_block(cover_jpg, mime="image/jpeg")).decode("ascii")
    tmp_ogg = os.path.join(TMP, "withpic.ogg")
    run(["vorbiscomment", "-a", "-t", "METADATA_BLOCK_PICTURE=" + pic_b64,
         ogg_path, tmp_ogg])
    with open(tmp_ogg, "rb") as src, open(ogg_path, "wb") as dst:
        dst.write(src.read())

    # MP3 CBR 128 kbps stereo 44.1 kHz, no Xing tag (-t) so frames are pure audio.
    raw_mp3 = os.path.join(TMP, "raw.mp3")
    run(["lame", "--silent", "-t", "-b", "128", "--cbr", plain_wav, raw_mp3])
    raw_bytes = open(raw_mp3, "rb").read()
    tags = [
        ("TIT2", 1, "DTK Test MP3"),   # UTF-16 with BOM
        ("TPE1", 0, "DTK Tester"),
        ("TALB", 0, "Media M1"),
        ("TRCK", 0, "3"),
        ("TCON", 0, "Electronic"),
        ("TYER", 0, "2026"),
    ]
    with open(os.path.join(HERE, "test.mp3"), "wb") as f:
        f.write(build_id3v2(tags, cover_jpg))
        f.write(raw_bytes)
        f.write(build_id3v1("ID3v1 ignored", "DTK Tester", "Media M1", "2026", "v1", 3))
    with open(os.path.join(HERE, "test-id3v1.mp3"), "wb") as f:
        f.write(raw_bytes)
        f.write(build_id3v1("DTK ID3v1 Title", "DTK Tester", "Media M1", "2026",
                            "Synthetic ID3v1", 7))

    for name in sorted(os.listdir(HERE)):
        if name.endswith((".wav", ".flac", ".ogg", ".mp3", ".png", ".jpg", ".bmp",
                          ".gif", ".pnm", ".tga", ".tiff", ".webp")):
            print(f"{name}: {os.path.getsize(os.path.join(HERE, name))} bytes")


if __name__ == "__main__":
    main()
