/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * Single translation unit compiling stb_vorbis into libdtk-media.
 * stb_vorbis is public domain / MIT; see third_party/stb_vorbis.c.
 */
#define STB_VORBIS_NO_STDIO
#define STB_VORBIS_NO_PUSHDATA_API
#include "../third_party/stb_vorbis.c"
