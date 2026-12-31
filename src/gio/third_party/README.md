# Vendored compression code (DTK GIO)

DTK's runtime GIO code does not link against the system zlib. It uses two
vendored MIT-licensed libraries instead. Their copyright notices and license
files are kept unmodified.

miniz 3.1.2 (https://github.com/richgel999/miniz)
Files: miniz/miniz.{c,h}. License: miniz/LICENSE.

GZlibCompressor and GZlibDecompressor use it for streaming raw DEFLATE and
zlib. miniz does not support gzip, so DTK's GIO stream code adds the RFC 1952
header and CRC-32/ISIZE trailer around raw DEFLATE, and validates both
incrementally.

Build flags: MINIZ_NO_ARCHIVE_APIS, MINIZ_NO_STDIO, MINIZ_NO_TIME,
MINIZ_NO_ZLIB_COMPATIBLE_NAMES.

Copyright 2013-2014 RAD Game Tools and Valve Software; 2010-2014 Rich
Geldreich and Tenacious Software LLC; 2016 Martin Raiber.

libdeflate 1.26 (https://github.com/ebiggers/libdeflate)
Files: libdeflate/. License: libdeflate/COPYING.

Used for one-shot zlib decompression of compressed GResource entries. DTK
calls only libdeflate_zlib_decompress(). The vendored subset contains the
decompressor, zlib wrapper, Adler-32, CRC-32 and CPU feature detection. The
compressor, gzip wrapper and programs are omitted.

Copyright 2016 Eric Biggers; 2024 Google LLC.

Neither library has build-time or runtime configuration options in DTK. Host
tools (glib-compile-resources, dtkcss-compile, the font atlas generator) may
use the host's GLib and zlib, which are not linked into the DTK runtime.

See ../../THIRD_PARTY_NOTICES.md for the consolidated notice.
