/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * Single translation unit compiling the compact stb_image fallback into
 * libdtk-media. stb_image is public domain / MIT; see third_party/stb_image.h
 * and third_party/stb_image_LICENSE.txt.
 *
 * Only the needed extra codecs are compiled: STDIO, PNG (owned by DTK core),
 * JPEG when a system libjpeg backend is selected, and linear HDR conversion
 * are disabled. Allocation goes through a per-thread budget so a malformed
 * image cannot trigger unbounded allocation inside the codec.
 */
#include "dtk-media-private.h"

#if defined(__GNUC__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
#endif

static _Thread_local gsize stb_alloc_budget;

void dtk_media_stb_set_budget(gsize bytes)
{
	stb_alloc_budget = bytes;
}

static void *stb_alloc(gsize size)
{
	if (size == 0 || size > stb_alloc_budget)
		return NULL;
	stb_alloc_budget -= size;
	return g_malloc(size);
}

static void *stb_realloc(void *ptr, gsize size)
{
	if (size == 0 || size > stb_alloc_budget)
		return NULL;
	stb_alloc_budget -= size;
	return g_realloc(ptr, size);
}

static void stb_free(void *ptr)
{
	g_free(ptr);
}

#define STB_IMAGE_IMPLEMENTATION
#ifndef STBI_NO_STDIO
#define STBI_NO_STDIO
#endif
#ifndef STBI_NO_LINEAR
#define STBI_NO_LINEAR
#endif
#ifndef STBI_MAX_DIMENSIONS
#define STBI_MAX_DIMENSIONS 8192
#endif
#define STBI_MALLOC(sz) stb_alloc(sz)
#define STBI_REALLOC(p, sz) stb_realloc(p, sz)
#define STBI_FREE(p) stb_free(p)
#include "../third_party/stb_image.h"
#if defined(__GNUC__)
#pragma GCC diagnostic pop
#endif
