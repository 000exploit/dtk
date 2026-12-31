/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * Tests for the DTK embedded font pipeline and optional FreeType backend.
 * Exercises the real DTK GResource path (/org/dtk/fonts/...), face lookup,
 * metrics, glyph coverage across all required ranges, UTF-8 measurement,
 * malformed .dtkfont validation, a small software render demo and, when
 * compiled in, the FreeType desktop backend.
 */
#include <dtk-font.h>
#include <gio/gio.h>
#include <glib.h>

#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifndef DTK_FONT_TEST_FREETYPE
#define DTK_FONT_TEST_FREETYPE 0
#endif

#if DTK_FONT_TEST_FREETYPE
#include <ft2build.h>
#include FT_FREETYPE_H
#include FT_MULTIPLE_MASTERS_H
#endif

#ifndef DTK_FONT_TEST_REGULAR_PATH
#define DTK_FONT_TEST_REGULAR_PATH ""
#endif
#ifndef DTK_FONT_TEST_MONO_PATH
#define DTK_FONT_TEST_MONO_PATH ""
#endif
#ifndef DTK_FONT_TEST_MONO_BOLD_PATH
#define DTK_FONT_TEST_MONO_BOLD_PATH ""
#endif
#ifndef DTK_FONT_TEST_COMPRESSED
#define DTK_FONT_TEST_COMPRESSED 1
#endif

static const struct {
	guint32 lo;
	guint32 hi;
	const char *name;
} k_ranges[] = {
	{ 0x0020, 0x007e, "ASCII" },
	{ 0x00a0, 0x00ff, "Latin-1" },
	{ 0x0400, 0x045f, "Cyrillic" },
	{ 0x0490, 0x0491, "Cyrillic supplement" },
	{ 0x2010, 0x2027, "Punctuation" },
	{ 0x2030, 0x203a, "Punctuation 2" },
	{ 0x2116, 0x2116, "Numero" },
	{ 0x2122, 0x2122, "Trademark" },
	{ 0x2212, 0x2212, "Minus" },
	{ 0x2190, 0x21ff, "Arrows" },
	{ 0x2300, 0x23ff, "Misc technical" },
	{ 0x2500, 0x25ff, "Box drawing / blocks" },
	{ 0xfffd, 0xfffd, "Replacement" },
};

static guint32 read_le32(const guint8 *p)
{
	return (guint32)p[0] | ((guint32)p[1] << 8) |
	       ((guint32)p[2] << 16) | ((guint32)p[3] << 24);
}

static void write_le32(guint8 *p, guint32 v)
{
	p[0] = (guint8)(v & 0xff);
	p[1] = (guint8)((v >> 8) & 0xff);
	p[2] = (guint8)((v >> 16) & 0xff);
	p[3] = (guint8)((v >> 24) & 0xff);
}

static void fix_checksum(guint8 *data, gsize len)
{
	write_le32(data + 92, 0);
	guint32 h = 2166136261u;
	for (gsize i = 0; i < len; i++) {
		h ^= data[i];
		h *= 16777619u;
	}
	write_le32(data + 92, h);
}

static guint64 glyph_hash(const DtkFontGlyph *g)
{
	guint64 h = 1469598103934665603ull;
	if (!g)
		return h;
	h ^= (guint64)g->width;
	h *= 1099511628211ull;
	h ^= (guint64)g->height;
	h *= 1099511628211ull;
	h ^= (guint64)g->advance;
	for (guint i = 0; i < g->width * g->height; i++) {
		h ^= g->coverage ? g->coverage[i] : 0;
		h *= 1099511628211ull;
	}
	return h;
}

static void test_resource_integration(void)
{
	assert(strcmp(dtk_font_library_get_resource_prefix(),
		      "/org/dtk/fonts") == 0);
	GError *error = NULL;
	GBytes *manifest = g_resources_lookup_data("/org/dtk/fonts/manifest.txt",
						   0, &error);
	assert(manifest != NULL && error == NULL);
	gsize mlen = 0;
	const char *mdata = g_bytes_get_data(manifest, &mlen);
	assert(mlen > 20);
	assert(strncmp(mdata, "DTKF-MANIFEST 1\n", 16) == 0);
	g_bytes_unref(manifest);

	gsize size = 0;
	guint32 flags = 0;
	assert(g_resources_get_info("/org/dtk/fonts/sans-400-16.dtkfont", 0,
				    &size, &flags, &error));
	assert(error == NULL && size > 0);
#if DTK_FONT_TEST_COMPRESSED
	assert((flags & G_RESOURCE_FLAGS_COMPRESSED) != 0);
#else
	assert((flags & G_RESOURCE_FLAGS_COMPRESSED) == 0);
#endif

	GBytes *face_bytes = g_resources_lookup_data(
		"/org/dtk/fonts/sans-400-16.dtkfont", 0, &error);
	assert(face_bytes != NULL && error == NULL);
	gsize blen = 0;
	const guint8 *bdata = g_bytes_get_data(face_bytes, &blen);
	assert(blen > 112 && memcmp(bdata, "DTKF", 4) == 0);
	assert(dtk_font_validate_blob(bdata, blen));

	char **children = g_resources_enumerate_children("/org/dtk/fonts", 0,
							 &error);
	assert(children != NULL && error == NULL);
	guint resource_faces = 0;
	gboolean saw_manifest = FALSE;
	for (guint i = 0; children[i]; i++) {
		gsize clen = strlen(children[i]);
		if (strcmp(children[i], "manifest.txt") == 0)
			saw_manifest = TRUE;
		if (clen > 8 &&
		    strcmp(children[i] + clen - 8, ".dtkfont") == 0)
			resource_faces++;
	}
	g_strfreev(children);
	assert(saw_manifest);
	assert(resource_faces == dtk_font_library_get_face_count());
	assert(resource_faces >= 12);

	/* Malformed blob validation (always bounds-safe, no crashes). */
	assert(dtk_font_validate_blob(NULL, 0) == FALSE);
	assert(dtk_font_validate_blob(bdata, 0) == FALSE);
	assert(dtk_font_validate_blob(bdata, blen - 1) == FALSE);
	guint8 *mut = g_malloc(blen);
	memcpy(mut, bdata, blen);
	mut[0] = 'X';
	fix_checksum(mut, blen);
	assert(dtk_font_validate_blob(mut, blen) == FALSE);
	memcpy(mut, bdata, blen);
	write_le32(mut + 60, 0xfffffff0u); /* atlas offset */
	fix_checksum(mut, blen);
	assert(dtk_font_validate_blob(mut, blen) == FALSE);
	memcpy(mut, bdata, blen);
	write_le32(mut + 40, 0x7fffffffu); /* glyph count */
	fix_checksum(mut, blen);
	assert(dtk_font_validate_blob(mut, blen) == FALSE);
	memcpy(mut, bdata, blen);
	write_le32(mut + 68, 0xfffffff0u); /* family string offset */
	fix_checksum(mut, blen);
	assert(dtk_font_validate_blob(mut, blen) == FALSE);
	memcpy(mut, bdata, blen);
	write_le32(mut + 8, 0xffffff00u); /* header size */
	fix_checksum(mut, blen);
	assert(dtk_font_validate_blob(mut, blen) == FALSE);
	memcpy(mut, bdata, blen);
	write_le32(mut + 16, 0x80000000u); /* unknown flags */
	fix_checksum(mut, blen);
	assert(dtk_font_validate_blob(mut, blen) == FALSE);
	memcpy(mut, bdata, blen);
	write_le32(mut + 92, read_le32(mut + 92) ^ 1u); /* bad checksum */
	assert(dtk_font_validate_blob(mut, blen) == FALSE);
	g_free(mut);
	g_bytes_unref(face_bytes);
}

static void test_faces_and_metrics(void)
{
	const DtkFontFace *regular = dtk_font_face_lookup(16, 400, FALSE, FALSE);
	assert(regular != NULL);
	assert(strcmp(dtk_font_face_get_family(regular), "Adwaita Sans") == 0);
	assert(dtk_font_face_get_pixel_size(regular) == 16);
	assert(dtk_font_face_get_weight(regular) == 400);
	assert(!dtk_font_face_get_bold(regular));
	assert(!dtk_font_face_get_italic(regular));
	assert(!dtk_font_face_get_synthetic_italic(regular));
	assert(!dtk_font_face_get_monospace(regular));
	assert(dtk_font_face_get_ascent(regular) > 0);
	assert(dtk_font_face_get_descent(regular) > 0);
	assert(dtk_font_face_get_line_height(regular) >=
	       dtk_font_face_get_ascent(regular) +
	       dtk_font_face_get_descent(regular));
	assert(dtk_font_face_get_x_height(regular) > 0);
	assert(dtk_font_face_get_cap_height(regular) > 0);
	assert(dtk_font_face_get_underline_position(regular) < 0);
	assert(dtk_font_face_get_underline_thickness(regular) >= 1);
	assert(dtk_font_face_get_glyph_count(regular) > 0);
	assert(dtk_font_face_get_resource_path(regular) != NULL);
	assert(strstr(dtk_font_face_get_source(regular),
		      "SIL Open Font License 1.1") != NULL);
	assert(dtk_font_face_get_fallback_face(regular) != NULL);
	assert(strcmp(dtk_font_face_get_family(
			      dtk_font_face_get_fallback_face(regular)),
		      "Adwaita Mono") == 0);

	const DtkFontFace *bold = dtk_font_face_lookup(16, 700, FALSE, FALSE);
	assert(bold != NULL && bold != regular);
	assert(dtk_font_face_get_weight(bold) == 700);
	assert(dtk_font_face_get_bold(bold));
	assert(dtk_font_face_get_pixel_size(bold) == 16);
	const DtkFontGlyph *ga = dtk_font_get_glyph(regular, 'A');
	const DtkFontGlyph *gb = dtk_font_get_glyph(bold, 'A');
	assert(ga && gb && !ga->is_missing && !gb->is_missing);
	assert(ga->advance > 0 && gb->advance > 0);
	assert(ga->width > 0 && ga->height > 0 && ga->coverage != NULL);
	assert(gb->width > 0 && gb->height > 0 && gb->coverage != NULL);
	assert(glyph_hash(ga) != glyph_hash(gb));

	/* CSS weight nearest mapping: 500 -> 400, 600 -> 700. */
	const DtkFontFace *w500 = dtk_font_face_lookup(16, 500, FALSE, FALSE);
	const DtkFontFace *w600 = dtk_font_face_lookup(16, 600, FALSE, FALSE);
	assert(dtk_font_face_get_weight(w500) == 400);
	assert(dtk_font_face_get_weight(w600) == 700);

	/* Compact UI sizes resolve to exact embedded faces (13px and 11px are
	 * no longer clamped to the 12px face). */
	const DtkFontFace *size13 = dtk_font_face_lookup(13, 400, FALSE, FALSE);
	assert(size13 != NULL && dtk_font_face_get_pixel_size(size13) == 13);
	const DtkFontFace *size13b = dtk_font_face_lookup(13, 700, FALSE, FALSE);
	assert(size13b != NULL && dtk_font_face_get_pixel_size(size13b) == 13);
	const DtkFontFace *size11 = dtk_font_face_lookup(11, 400, FALSE, FALSE);
	assert(size11 != NULL && dtk_font_face_get_pixel_size(size11) == 11);
	/* Nearest size for a tiny request is the smallest embedded face (11). */
	const DtkFontFace *size3 = dtk_font_face_lookup(-5, 400, FALSE, FALSE);
	assert(size3 != NULL && dtk_font_face_get_pixel_size(size3) == 11);
	const DtkFontFace *big = dtk_font_face_lookup(999, 400, FALSE, FALSE);
	assert(big != NULL && dtk_font_face_get_pixel_size(big) == 32);

	/* Italic: 16 has an embedded oblique face; 20 uses synthetic flag. */
	const DtkFontFace *ital16 = dtk_font_face_lookup(16, 400, TRUE, FALSE);
	assert(ital16 != NULL);
	assert(dtk_font_face_get_italic(ital16));
	assert(!dtk_font_face_get_synthetic_italic(ital16));
	assert(strstr(dtk_font_face_get_style(ital16), "Italic") != NULL);
	const DtkFontFace *ital20 = dtk_font_face_lookup(20, 400, TRUE, FALSE);
	assert(ital20 != NULL);
	assert(dtk_font_face_get_pixel_size(ital20) == 20);
	assert(dtk_font_face_get_italic(ital20));
	assert(dtk_font_face_get_synthetic_italic(ital20));
	assert(dtk_font_get_glyph(ital20, 'A') != NULL);

	/* Monospace. */
	const DtkFontFace *mono = dtk_font_face_lookup(16, 400, FALSE, TRUE);
	assert(mono != NULL);
	assert(dtk_font_face_get_monospace(mono));
	assert(strcmp(dtk_font_face_get_family(mono), "Adwaita Mono") == 0);
	const DtkFontGlyph *gi = dtk_font_get_glyph(mono, 'i');
	const DtkFontGlyph *gm = dtk_font_get_glyph(mono, 'M');
	assert(gi && gm && gi->advance == gm->advance);
	/* 32px display Sans has no same-size Mono face; its missing symbol
	 * chain falls back to the nearest upright Mono face (24px). */
	const DtkFontFace *sans32 = dtk_font_face_lookup(32, 400, FALSE, FALSE);
	const DtkFontFace *sans32b = dtk_font_face_lookup(32, 700, FALSE, FALSE);
	assert(sans32 && dtk_font_face_get_pixel_size(sans32) == 32);
	assert(sans32b && dtk_font_face_get_weight(sans32b) == 700);
	const DtkFontFace *fb32 = dtk_font_face_get_fallback_face(sans32);
	assert(fb32 != NULL);
	assert(strcmp(dtk_font_face_get_family(fb32), "Adwaita Mono") == 0);
	assert(dtk_font_face_has_glyph(sans32, 0x2500));
	const DtkFontGlyph *box32 = dtk_font_get_glyph(sans32, 0x2500);
	assert(box32 && !box32->is_missing && box32->width > 0 && box32->height > 0);
	const DtkFontGlyph *cyr32 = dtk_font_get_glyph(sans32, 0x0416);
	assert(cyr32 && !cyr32->is_missing && cyr32->width > 0);

	const DtkFontFace *mono_ital = dtk_font_face_lookup(16, 400, TRUE, TRUE);
	assert(mono_ital != NULL && dtk_font_face_get_monospace(mono_ital));
	assert(dtk_font_face_get_italic(mono_ital));
	if (!dtk_font_face_get_synthetic_italic(mono_ital))
		assert(strstr(dtk_font_face_get_style(mono_ital), "Italic") != NULL);
	const DtkFontFace *mono_bold = dtk_font_face_lookup(16, 700, FALSE, TRUE);
	assert(mono_bold != NULL && dtk_font_face_get_monospace(mono_bold));
	if (dtk_font_face_get_weight(mono_bold) == 700)
		assert(dtk_font_face_get_bold(mono_bold));
}

static void test_coverage_and_glyphs(void)
{
	/* Extended symbol coverage used by real apps: Greek pi, superscript
	 * minus, sqrt, math operators and the tabular figure space. */
	assert(dtk_font_codepoint_is_default_ignorable(0x200e));
	assert(dtk_font_codepoint_is_default_ignorable(0x200b));
	assert(dtk_font_codepoint_is_default_ignorable(0xfeff));
	assert(!dtk_font_codepoint_is_default_ignorable('A'));
	assert(!dtk_font_codepoint_is_default_ignorable(0x2007));
	const struct {
		const DtkFontFace *face;
		guint bits;
	} faces[] = {
		{ dtk_font_face_lookup(16, 400, FALSE, FALSE), 8 },
		{ dtk_font_face_lookup(16, 700, FALSE, FALSE), 8 },
		/* Real italic atlas faces stay 4bpp per the selective policy. */
		{ dtk_font_face_lookup(16, 400, TRUE, FALSE), 4 },
		{ dtk_font_face_lookup(12, 400, FALSE, TRUE), 8 },
		{ dtk_font_face_lookup(16, 400, FALSE, TRUE), 8 },
		{ dtk_font_face_lookup(20, 400, FALSE, TRUE), 4 },
	};
	for (size_t fi = 0; fi < G_N_ELEMENTS(faces); fi++) {
		const DtkFontFace *face = faces[fi].face;
		assert(face != NULL);
		guint glyphs = 0, requested = 0, emb_fb = 0, missing = 0, bits = 0;
		assert(dtk_font_face_get_coverage_stats(face, &glyphs,
							&requested, &emb_fb,
							&missing, &bits));
		assert(requested == 1544);
		assert(missing == 0);
		assert(bits == faces[fi].bits);
		assert(glyphs > 300);
		for (size_t r = 0; r < G_N_ELEMENTS(k_ranges); r++) {
			for (guint32 cp = k_ranges[r].lo; cp <= k_ranges[r].hi; cp++) {
				if (!dtk_font_face_has_glyph(face, cp)) {
					fprintf(stderr,
						"missing U+%04X in range %s on face %s\n",
						cp, k_ranges[r].name,
						dtk_font_face_get_family(face));
					assert(0);
				}
				const DtkFontGlyph *g = dtk_font_get_glyph(face, cp);
				assert(g != NULL && !g->is_missing);
				if (g->width && g->height)
					assert(g->coverage != NULL);
			}
		}
	}

	const DtkFontFace *regular = dtk_font_face_lookup(16, 400, FALSE, FALSE);
	const DtkFontFace *mono = dtk_font_face_lookup(16, 400, FALSE, TRUE);

	/* Default UI faces carry full 8-bit antialiasing (no 16-level 4bpp
	 * quantization), while large faces stay compact 4bpp. */
	const DtkFontGlyph *ga16 = dtk_font_get_glyph(regular, 'A');
	assert(ga16 && ga16->coverage && ga16->width && ga16->height);
	guint8 seen[256] = { 0 };
	gboolean non_quantized = FALSE;
	for (guint k = 0; k < ga16->width * ga16->height; k++) {
		guint8 c = ga16->coverage[k];
		seen[c] = 1;
		if (c % 17u != 0)
			non_quantized = TRUE;
	}
	guint distinct = 0;
	for (guint i = 0; i < 256; i++)
		distinct += seen[i];
	assert(distinct > 16 && non_quantized);
	const DtkFontFace *big24 = dtk_font_face_lookup(24, 400, FALSE, FALSE);
	const DtkFontGlyph *g24 = dtk_font_get_glyph(big24, 'A');
	assert(g24 && g24->coverage);
	for (guint k = 0; k < g24->width * g24->height; k++)
		assert(g24->coverage[k] % 17u == 0);

	const DtkFontGlyph *space = dtk_font_get_glyph(regular, ' ');
	assert(space && space->width == 0 && space->height == 0 &&
	       space->advance > 0 && space->coverage == NULL);

	const gunichar samples[] = { 'A', 0x0416, 0x0411, 0x2500, 0x2192,
				     0x232C, 0xFFFD };
	for (size_t i = 0; i < G_N_ELEMENTS(samples); i++) {
		const DtkFontGlyph *g = dtk_font_get_glyph(regular, samples[i]);
		assert(g && !g->is_missing);
		assert(g->advance > 0);
		if (g->width && g->height) {
			assert(g->coverage != NULL);
			guint nonzero = 0;
			for (guint k = 0; k < g->width * g->height; k++)
				if (g->coverage[k])
					nonzero++;
			/* Some glyphs (e.g. combining marks) can be sparse; for
			 * the chosen samples every one has visible ink. */
			assert(nonzero > 0);
		}
	}
	/* Cross-face fallback glyph comes from Adwaita Mono. */
	const DtkFontGlyph *box_sans = dtk_font_get_glyph(regular, 0x2500);
	const DtkFontGlyph *box_mono = dtk_font_get_glyph(mono, 0x2500);
	assert(box_sans && box_mono && !box_sans->is_missing);
	assert(box_sans->width == box_mono->width &&
	       box_sans->height == box_mono->height);

	/* Unmapped codepoint resolves to the .notdef missing placeholder. */
	const DtkFontGlyph *missing = dtk_font_get_glyph(regular, 0x1F600);
	assert(missing != NULL);
	assert(missing->is_missing);
	assert(missing->codepoint == 0xFFFFFFFFu);
	assert(!dtk_font_face_has_glyph(regular, 0x1F600));
	assert(dtk_font_get_glyph(NULL, 'A') == NULL);

	/* Repeated lookups return the same cached glyph pointer. */
	assert(dtk_font_get_glyph(regular, 'A') ==
	       dtk_font_get_glyph(regular, 'A'));
}

static void test_measure_text(void)
{
	const DtkFontFace *face = dtk_font_face_lookup(16, 400, FALSE, FALSE);
	assert(face != NULL);
	gint w = 0, h = 0, lines = 0;
	assert(dtk_font_measure_text(face, "", -1, &w, &h, &lines));
	assert(w == 0 && lines == 1 && h == dtk_font_face_get_line_height(face));

	const char *abc = "ABC";
	assert(dtk_font_measure_text(face, abc, -1, &w, &h, &lines));
	gint expected = 0;
	for (const char *p = abc; *p; p++)
		expected += dtk_font_get_glyph(face, (gunichar)*p)->advance;
	assert(w == expected && lines == 1 &&
	       h == dtk_font_face_get_line_height(face));

	const char *multi = "A\nBC";
	assert(dtk_font_measure_text(face, multi, -1, &w, &h, &lines));
	gint wa = dtk_font_get_glyph(face, 'A')->advance;
	gint wbc = dtk_font_get_glyph(face, 'B')->advance +
		   dtk_font_get_glyph(face, 'C')->advance;
	assert(lines == 2);
	assert(h == 2 * dtk_font_face_get_line_height(face));
	assert(w == (wa > wbc ? wa : wbc));

	/* Cyrillic UTF-8 (2 bytes/char). */
	const char *cyr = "ЖЖ";
	assert(dtk_font_measure_text(face, cyr, -1, &w, &h, &lines));
	assert(w == 2 * dtk_font_get_glyph(face, 0x0416)->advance);
	/* Explicit byte length cuts in the middle of the second UTF-8 char;
	 * invalid trailing byte becomes U+FFFD, never reading past len. */
	assert(dtk_font_measure_text(face, cyr, 3, &w, &h, &lines));
	assert(lines == 1 && w > 0);

	/* Invalid UTF-8 byte and tab expansion are handled safely. */
	const char invalid[] = { (char)0xff, 'A', '\t', 'B', 0 };
	assert(dtk_font_measure_text(face, invalid, -1, &w, &h, &lines));
	gint tab_expected = dtk_font_get_glyph(face, 0xFFFD)->advance +
			    dtk_font_get_glyph(face, 'A')->advance +
			    4 * dtk_font_get_glyph(face, ' ')->advance +
			    dtk_font_get_glyph(face, 'B')->advance;
	assert(lines == 1 && w == tab_expected);
	assert(dtk_font_measure_text(NULL, "A", -1, &w, &h, &lines) == FALSE);
}

static void test_shaping_fallback(void)
{
	const DtkFontFace *face = dtk_font_face_lookup(16, 400, FALSE, FALSE);
	assert(face != NULL);
	assert(dtk_font_face_get_resource_path(face) != NULL);
	DtkFontShapedRun *run = NULL;
	assert(dtk_font_shape_text(face, "AV", -1, &run));
	assert(run != NULL && run->n_glyphs == 2 && !run->used_harfbuzz);
	assert(run->glyphs[0].codepoint == 'A' && run->glyphs[0].cluster == 0);
	assert(run->glyphs[1].codepoint == 'V' && run->glyphs[1].cluster == 1);
	assert(run->glyphs[0].glyph_id == 0 && run->glyphs[0].x_offset == 0);
	const DtkFontGlyph *ga = dtk_font_get_glyph(face, 'A');
	const DtkFontGlyph *gv = dtk_font_get_glyph(face, 'V');
	assert(ga && gv && ga->advance_26_6 == ga->advance * 64);
	assert(run->glyphs[0].x_advance == ga->advance_26_6);
	assert(run->width_26_6 == ga->advance_26_6 + gv->advance_26_6);
	dtk_font_shaped_run_free(run);

	/* Cyrillic UTF-8 clusters use byte offsets. */
	assert(dtk_font_shape_text(face, "ЖЖ", -1, &run));
	assert(run && run->n_glyphs == 2);
	assert(run->glyphs[0].cluster == 0 && run->glyphs[1].cluster == 2);
	assert(run->glyphs[0].codepoint == 0x0416);
	dtk_font_shaped_run_free(run);

	/* Invalid bytes become U+FFFD without reading past the end. */
	const char invalid[] = { (char)0xff, 'A', 0 };
	assert(dtk_font_shape_text(face, invalid, -1, &run));
	assert(run && run->n_glyphs == 2);
	assert(run->glyphs[0].codepoint == 0xfffd &&
	       run->glyphs[1].codepoint == 'A');
	dtk_font_shaped_run_free(run);

	assert(dtk_font_shape_text(face, "", -1, &run));
	assert(run && run->n_glyphs == 0 && run->width_26_6 == 0 &&
	       !run->used_harfbuzz);
	dtk_font_shaped_run_free(run);
	assert(!dtk_font_shape_text(NULL, "A", -1, &run));
	assert(dtk_font_shape_text(face, "A", -1, NULL));

	/* Atlas faces ignore subpixel phases and shaped glyph ids. */
	assert(dtk_font_get_glyph_subpixel(face, 'A', 2) == ga);
	assert(dtk_font_get_shaped_glyph(face, 'A', 1234, 3) == ga);

	if (!dtk_font_library_has_freetype_support()) {
		assert(!dtk_font_library_has_harfbuzz_support());
		assert(!dtk_font_library_set_freetype_hinting("light"));
		assert(strcmp(dtk_font_library_get_freetype_hinting(),
			      "disabled") == 0);
	}
}

static void test_render_demo(void)
{
	const DtkFontFace *face = dtk_font_face_lookup(16, 400, FALSE, FALSE);
	assert(face != NULL);
	gint lh = dtk_font_face_get_line_height(face);
	int surf_w = 180, surf_h = lh * 2 + 8;
	guint8 *surface = g_malloc0((gsize)surf_w * surf_h);
	const gunichar text[] = { 'A', 0x0431, 0x2500, 0x2192, 'O', 'K' };
	int pen_x = 6;
	int baseline = lh + 4;
	int pen_x_end = pen_x;
	for (size_t i = 0; i < G_N_ELEMENTS(text); i++) {
		const DtkFontGlyph *g = dtk_font_get_glyph(face, text[i]);
		assert(g != NULL && !g->is_missing);
		for (guint y = 0; y < g->height; y++) {
			for (guint x = 0; x < g->width; x++) {
				guint8 a = g->coverage[y * g->stride + x];
				if (!a)
					continue;
				int dx = pen_x + g->x_offset + (int)x;
				int dy = baseline - g->y_offset + (int)y;
				if (dx < 0 || dy < 0 || dx >= surf_w ||
				    dy >= surf_h)
					continue;
				guint8 *dst = &surface[(gsize)dy * surf_w + dx];
				unsigned sum = *dst + a;
				*dst = (guint8)(sum > 255 ? 255 : sum);
			}
		}
		pen_x += g->advance;
		pen_x_end = pen_x;
	}
	assert(pen_x_end > 6 + 20);
	guint painted = 0;
	for (gsize i = 0; i < (gsize)surf_w * surf_h; i++)
		if (surface[i])
			painted++;
	assert(painted > 100);
	g_free(surface);
}

static void test_misc_contract(void)
{
	assert(dtk_font_library_init());
	/* Idempotent shutdown/init cycle keeps resource faces available. */
	guint before = dtk_font_library_get_face_count();
	dtk_font_library_shutdown();
	assert(dtk_font_library_get_face_count() == before);
	assert(dtk_font_library_init());
	const DtkFontFace *face = dtk_font_library_get_face(0);
	assert(face != NULL);
	const DtkFontFace *missing_idx = dtk_font_library_get_face(before + 5);
	assert(missing_idx == NULL);
	/* Getters are NULL/0 safe. */
	assert(dtk_font_face_get_family(NULL) == NULL);
	assert(dtk_font_face_get_pixel_size(NULL) == 0);
	assert(dtk_font_face_get_italic(NULL) == FALSE);
	guint dummy = 0;
	gint dw = 0;
	assert(!dtk_font_face_get_coverage_stats(NULL, &dummy, NULL, NULL,
						 NULL, NULL));
	assert(dtk_font_measure_text(NULL, NULL, 0, &dw, NULL, NULL) == FALSE);
}

#if DTK_FONT_TEST_FREETYPE
static void test_freetype_exact_coverage(const DtkFontFace *dtk_face,
					 gunichar cp, guint phase, gint weight)
{
	FT_Library lib = NULL;
	FT_Face ft = NULL;
	assert(FT_Init_FreeType(&lib) == 0);
	assert(FT_New_Face(lib, DTK_FONT_TEST_REGULAR_PATH, 0, &ft) == 0);
	FT_MM_Var *mm = NULL;
	if (FT_Get_MM_Var(ft, &mm) == 0 && mm) {
		FT_Fixed *coords = g_malloc0_n(mm->num_axis, sizeof(*coords));
		for (FT_UInt i = 0; i < mm->num_axis; i++) {
			FT_Var_Axis *a = &mm->axis[i];
			coords[i] = a->def;
			if (a->tag == FT_MAKE_TAG('w', 'g', 'h', 't'))
				coords[i] = ((FT_Fixed)weight) << 16;
			else if (a->tag == FT_MAKE_TAG('o', 'p', 's', 'z'))
				coords[i] = ((FT_Fixed)15) << 16;
		}
		assert(FT_Set_Var_Design_Coordinates(ft, mm->num_axis, coords) == 0);
		g_free(coords);
		FT_Done_MM_Var(lib, mm);
	}
	assert(FT_Set_Pixel_Sizes(ft, 0, 15) == 0);
	FT_Matrix matrix = { 0x10000, 0, 0, 0x10000 };
	FT_Vector delta = { (FT_Pos)(phase & 3u) * 16, 0 };
	FT_Set_Transform(ft, &matrix, &delta);
	FT_UInt gi = FT_Get_Char_Index(ft, cp);
	assert(gi != 0);
	FT_Int32 flags = FT_LOAD_NO_BITMAP | FT_LOAD_TARGET_NORMAL;
	assert(FT_Load_Glyph(ft, gi, flags) == 0);
	assert(FT_Render_Glyph(ft->glyph, FT_RENDER_MODE_NORMAL) == 0);
	FT_GlyphSlot slot = ft->glyph;
	FT_Bitmap *bm = &slot->bitmap;
	const DtkFontGlyph *g = phase ?
		dtk_font_get_glyph_subpixel(dtk_face, cp, phase) :
		dtk_font_get_glyph(dtk_face, cp);
	assert(g && !g->is_missing);
	assert(g->width == bm->width && g->height == bm->rows);
	assert(g->x_offset == slot->bitmap_left &&
	       g->y_offset == slot->bitmap_top);
	assert(g->advance_26_6 == (gint)slot->advance.x);
	assert(g->stride == g->width);
	int pitch = bm->pitch;
	const guint8 *base = bm->buffer;
	if (pitch < 0) {
		base += (ptrdiff_t)(bm->rows - 1) * pitch;
		pitch = -pitch;
	}
	for (guint y = 0; y < bm->rows; y++) {
		assert(memcmp(g->coverage + (gsize)y * g->stride,
			      base + (ptrdiff_t)y * pitch, bm->width) == 0);
	}
	FT_Done_Face(ft);
	FT_Done_FreeType(lib);
}
#endif

static void test_freetype_backend(void)
{
	if (!dtk_font_library_has_freetype_support()) {
		assert(!dtk_font_library_set_freetype_font(DTK_FONT_TEST_REGULAR_PATH));
		assert(!dtk_font_library_set_freetype_font_role(
			DTK_FONT_TEST_MONO_PATH, TRUE, FALSE));
		/* Runtime flag is a harmless no-op without FreeType. */
		dtk_font_library_set_desktop_freetype_enabled(TRUE);
		const DtkFontFace *face = dtk_font_face_lookup(13, 400, FALSE, FALSE);
		assert(face != NULL && dtk_font_face_get_resource_path(face) != NULL);
		dtk_font_library_set_desktop_freetype_enabled(FALSE);
		return;
	}
	assert(strlen(DTK_FONT_TEST_REGULAR_PATH) > 0);
	assert(!dtk_font_library_set_freetype_font("/definitely/not/a/font.ttf"));
	assert(dtk_font_library_set_freetype_font(DTK_FONT_TEST_REGULAR_PATH));
	if (strlen(DTK_FONT_TEST_MONO_PATH) > 0)
		assert(dtk_font_library_set_freetype_font_role(
			DTK_FONT_TEST_MONO_PATH, TRUE, FALSE));
	if (strlen(DTK_FONT_TEST_MONO_BOLD_PATH) > 0)
		assert(dtk_font_library_set_freetype_font_role(
			DTK_FONT_TEST_MONO_BOLD_PATH, TRUE, TRUE));

	dtk_font_library_set_desktop_freetype_enabled(TRUE);
	const DtkFontFace *ft13 = dtk_font_face_lookup(13, 500, FALSE, FALSE);
	assert(ft13 != NULL);
	assert(dtk_font_face_get_pixel_size(ft13) == 13);
	assert(dtk_font_face_get_weight(ft13) == 500);
	assert(dtk_font_face_get_resource_path(ft13) == NULL);
	assert(strstr(dtk_font_face_get_source(ft13), "FreeType") != NULL);
	const DtkFontGlyph *a13 = dtk_font_get_glyph(ft13, 'A');
	assert(a13 && !a13->is_missing && a13->width > 0 && a13->height > 0);
	assert(a13->coverage != NULL);
	gint w = 0, h = 0, lines = 0;
	assert(dtk_font_measure_text(ft13, "Hello", -1, &w, &h, &lines));
	assert(w > 0 && lines == 1 && h == dtk_font_face_get_line_height(ft13));
	const DtkFontGlyph *cyr = dtk_font_get_glyph(ft13, 0x0416);
	assert(cyr && !cyr->is_missing && cyr->width > 0);
	/* Missing symbol in Adwaita Sans falls back to the embedded atlas. */
	assert(dtk_font_face_has_glyph(ft13, 0x2500));
	const DtkFontGlyph *box = dtk_font_get_glyph(ft13, 0x2500);
	assert(box && !box->is_missing && box->width > 0);

	/* Variable weight axis: arbitrary 400 vs 700 render differently. */
	const DtkFontFace *ft15r = dtk_font_face_lookup(15, 400, FALSE, FALSE);
	const DtkFontFace *ft15b = dtk_font_face_lookup(15, 700, FALSE, FALSE);
	assert(ft15r && ft15b && ft15r != ft15b);
	assert(dtk_font_face_get_weight(ft15r) == 400);
	assert(dtk_font_face_get_weight(ft15b) == 700);
	assert(dtk_font_face_get_bold(ft15b));
	const DtkFontGlyph *gar = dtk_font_get_glyph(ft15r, 'A');
	const DtkFontGlyph *gab = dtk_font_get_glyph(ft15b, 'A');
	assert(gar && gab && !gar->is_missing && !gab->is_missing);
	assert(glyph_hash(gar) != glyph_hash(gab));

	/* Italic uses a synthetic shear flag with non-empty coverage. */
	const DtkFontFace *fti = dtk_font_face_lookup(13, 400, TRUE, FALSE);
	assert(fti != NULL && dtk_font_face_get_italic(fti));
	assert(dtk_font_face_get_synthetic_italic(fti));
	const DtkFontGlyph *gia = dtk_font_get_glyph(fti, 'A');
	assert(gia && !gia->is_missing && gia->width > 0);

	/* 8-bit antialiased coverage: non-binary intermediate alpha values and
	 * accurate 26.6 advances. */
	gint mid = 0;
	for (guint k = 0; k < a13->width * a13->height; k++) {
		guint8 c = a13->coverage[k];
		if (c > 0 && c < 255)
			mid++;
	}
	assert(mid > 0);
	assert(a13->advance_26_6 > 0);
	gint diff = a13->advance_26_6 - a13->advance * 64;
	if (diff < 0)
		diff = -diff;
	assert(diff <= 32);

	/* Quarter-pixel phases cache distinct A8 coverage with the same
	 * advance; shaped glyph lookup by phase matches codepoint fallback. */
	const DtkFontGlyph *h0 = dtk_font_get_glyph_subpixel(ft15r, 'H', 0);
	const DtkFontGlyph *h1 = dtk_font_get_glyph_subpixel(ft15r, 'H', 1);
	const DtkFontGlyph *h2 = dtk_font_get_glyph_subpixel(ft15r, 'H', 2);
	const DtkFontGlyph *h3 = dtk_font_get_glyph_subpixel(ft15r, 'H', 3);
	assert(h0 && h1 && h2 && h3);
	assert(h0->advance == h1->advance && h1->advance == h2->advance &&
	       h2->advance == h3->advance);
	assert(h0->advance_26_6 == h2->advance_26_6);
	assert(h0 != h2);
	assert(h0->width != h2->width || h0->x_offset != h2->x_offset ||
	       glyph_hash(h0) != glyph_hash(h2));
	assert(dtk_font_get_shaped_glyph(ft15r, 'H', 0, 1) == h1);

	/* Optional shaping layer: HarfBuzz when compiled/available, legacy
	 * FT_Get_Kerning/one-codepoint fallback otherwise. */
	DtkFontShapedRun *run = NULL;
	assert(dtk_font_shape_text(ft15r, "AV", -1, &run));
	assert(run && run->n_glyphs == 2 && run->width_26_6 > 0);
	assert(run->used_harfbuzz == dtk_font_library_has_harfbuzz_support());
	assert(run->glyphs[0].codepoint == 'A' && run->glyphs[0].cluster == 0);
	assert(run->glyphs[1].codepoint == 'V' && run->glyphs[1].cluster == 1);
	if (dtk_font_library_has_harfbuzz_support()) {
		guint gid_a = run->glyphs[0].glyph_id;
		guint gid_v = run->glyphs[1].glyph_id;
		assert(gid_a != 0 && gid_v != 0);
		const DtkFontGlyph *sa = dtk_font_get_shaped_glyph(ft15r, 'A',
								   gid_a, 0);
		const DtkFontGlyph *sv = dtk_font_get_shaped_glyph(ft15r, 'V',
								   gid_v, 0);
		assert(sa && sv && !sa->is_missing && !sv->is_missing);
		gint sum = run->glyphs[0].x_advance + run->glyphs[1].x_advance;
		assert(sum == run->width_26_6);
		assert(sum < dtk_font_get_glyph(ft15r, 'A')->advance_26_6 +
			     dtk_font_get_glyph(ft15r, 'V')->advance_26_6);
		gint wm = 0, hm = 0, lm = 0;
		assert(dtk_font_measure_text(ft15r, "AV", -1, &wm, &hm, &lm));
		assert(wm == (run->width_26_6 + 32) >> 6);
	}
	dtk_font_shaped_run_free(run);

	/* Contextual arrow ligature "->" collapses to one glyph with
	 * HarfBuzz and stays two codepoints in the fallback path. */
	assert(dtk_font_shape_text(ft15r, "->", -1, &run));
	assert(run && run->n_glyphs ==
		(dtk_font_library_has_harfbuzz_support() ? 1u : 2u));
	dtk_font_shaped_run_free(run);

	/* Cyrillic shaping keeps byte clusters and advances positive. */
	assert(dtk_font_shape_text(ft15r, "Привет", -1, &run));
	assert(run && run->n_glyphs >= 6 && run->width_26_6 > 0);
	for (guint i = 0; i < run->n_glyphs; i++)
		assert(run->glyphs[i].codepoint != 0xfffd);
	dtk_font_shaped_run_free(run);

	if (dtk_font_library_has_harfbuzz_support()) {
		/* Variable weight axis reaches shaping metrics. */
		DtkFontShapedRun *r400 = NULL, *r700 = NULL;
		assert(dtk_font_shape_text(ft15r, "Hello", -1, &r400));
		assert(dtk_font_shape_text(ft15b, "Hello", -1, &r700));
		assert(r400 && r700 && r400->used_harfbuzz &&
		       r700->used_harfbuzz);
		assert(r400->width_26_6 != r700->width_26_6);
		dtk_font_shaped_run_free(r400);
		dtk_font_shaped_run_free(r700);

		/* Runtime env switch disables HarfBuzz without recompiling. */
		g_setenv("DTK_NO_HARFBUZZ", "1", TRUE);
		assert(dtk_font_shape_text(ft15r, "AV", -1, &run));
		assert(run && !run->used_harfbuzz && run->n_glyphs == 2);
		assert(run->glyphs[0].glyph_id == 0 &&
		       run->glyphs[0].codepoint == 'A');
		assert(run->width_26_6 > 0);
		dtk_font_shaped_run_free(run);
		assert(dtk_font_shape_text(ft15r, "->", -1, &run));
		assert(run && !run->used_harfbuzz && run->n_glyphs == 2);
		dtk_font_shaped_run_free(run);
		g_unsetenv("DTK_NO_HARFBUZZ");
	}

	/* Monospace role and bold mono role (static Adwaita Mono files). */
	const DtkFontFace *ftm = dtk_font_face_lookup(13, 400, FALSE, TRUE);
	assert(ftm != NULL && dtk_font_face_get_monospace(ftm));
	assert(dtk_font_face_get_pixel_size(ftm) == 13);
	assert(dtk_font_get_glyph(ftm, 'i')->advance ==
	       dtk_font_get_glyph(ftm, 'M')->advance);
	const DtkFontFace *ftmb = dtk_font_face_lookup(13, 700, FALSE, TRUE);
	assert(ftmb != NULL && dtk_font_face_get_monospace(ftmb));
	if (dtk_font_face_get_weight(ftmb) == 700)
		assert(dtk_font_face_get_bold(ftmb));

	/* Hinting presets: env/default, explicit setter, cache invalidation. */
	const char *hint_now = dtk_font_library_get_freetype_hinting();
	assert(hint_now != NULL && strcmp(hint_now, "native") == 0);
#if DTK_FONT_TEST_FREETYPE
	/* Exact FreeType rasterizer parity: the DTK glyph bitmap must match a
	 * direct FreeType render bit-for-bit at integer and 1/4-pixel phases
	 * (no hidden resampling or coverage quantization). */
	assert(dtk_font_library_set_freetype_hinting("native"));
	ft15r = dtk_font_face_lookup(15, 400, FALSE, FALSE);
	ft15b = dtk_font_face_lookup(15, 700, FALSE, FALSE);
	test_freetype_exact_coverage(ft15r, 'A', 0, 400);
	test_freetype_exact_coverage(ft15r, 'A', 1, 400);
	test_freetype_exact_coverage(ft15r, 'g', 2, 400);
	test_freetype_exact_coverage(ft15b, 'A', 0, 700);
	assert(dtk_font_library_set_freetype_hinting(NULL));
#endif

	assert(!dtk_font_library_set_freetype_hinting("bogus"));
	const char *hint_modes[] = { "native", "light", "auto", "none" };
	guint64 hint_hashes[4] = { 0, 0, 0, 0 };
	for (size_t hi = 0; hi < 4; hi++) {
		assert(dtk_font_library_set_freetype_hinting(hint_modes[hi]));
		assert(strcmp(dtk_font_library_get_freetype_hinting(),
			      hint_modes[hi]) == 0);
		const DtkFontFace *hf = dtk_font_face_lookup(15, 400,
							     FALSE, FALSE);
		assert(hf != NULL && dtk_font_face_get_resource_path(hf) == NULL);
		const DtkFontGlyph *hg = dtk_font_get_glyph(hf, 'A');
		assert(hg && !hg->is_missing && hg->width > 0);
		hint_hashes[hi] = glyph_hash(hg);
	}
	assert(hint_hashes[0] != hint_hashes[3]); /* native vs none */
	assert(dtk_font_library_set_freetype_hinting(NULL));
	assert(strcmp(dtk_font_library_get_freetype_hinting(), "disabled") != 0);

	/* Disabling at runtime returns to embedded atlas faces. */
	dtk_font_library_set_desktop_freetype_enabled(FALSE);
	const DtkFontFace *atlas = dtk_font_face_lookup(13, 400, FALSE, FALSE);
	assert(atlas != NULL);
	assert(dtk_font_face_get_resource_path(atlas) != NULL);
	assert(dtk_font_face_get_pixel_size(atlas) == 13);
}

int main(void)
{
	assert(dtk_font_library_init());
	/* Keep atlas tests deterministic even when FreeType is compiled in. */
	dtk_font_library_set_desktop_freetype_enabled(FALSE);

	test_resource_integration();
	test_faces_and_metrics();
	test_coverage_and_glyphs();
	test_measure_text();
	test_shaping_fallback();
	test_render_demo();
	test_freetype_backend();
	test_misc_contract();

	dtk_font_library_shutdown();
	printf("test-dtk-font: OK\n");
	return 0;
}
