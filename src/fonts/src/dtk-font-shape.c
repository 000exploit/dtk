/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * Optional shaping/layout layer for dtk-fonts.
 *
 * Compiled unconditionally: the simple one-codepoint fallback (plus legacy
 * FT_Get_Kerning for FreeType faces) has no HarfBuzz dependency. When the
 * optional FreeType desktop backend is enabled and HarfBuzz is found at
 * configure time, DTK_FONT_HAVE_HARFBUZZ turns on the HarfBuzz backend for
 * FreeType faces. Embedded atlas faces always stay on the simple path.
 */
#include "dtk-font-private.h"

#include <stdlib.h>
#include <string.h>

#if defined(DTK_FONT_HAVE_HARFBUZZ) && defined(DTK_FONT_HAVE_FREETYPE)
#include <ft2build.h>
#include FT_FREETYPE_H
#include <hb.h>
#include <hb-ft.h>
#define DTK_FONT_SHAPE_HB 1
#else
#define DTK_FONT_SHAPE_HB 0
#endif

#if DTK_FONT_SHAPE_HB
static gboolean hb_runtime_enabled(void)
{
	const char *env = getenv("DTK_NO_HARFBUZZ");
	if (env && *env && strcmp(env, "0") != 0 && strcmp(env, "false") != 0 &&
	    strcmp(env, "no") != 0)
		return FALSE;
	return TRUE;
}
#endif

gboolean dtk_font_library_has_harfbuzz_support(void)
{
	return DTK_FONT_SHAPE_HB != 0;
}

static gsize decode_utf8_cp(const char *p, gssize remaining, gunichar *out)
{
	guchar c = (guchar)*p;
	if (c < 0x80) {
		*out = c;
		return 1;
	}
	gunichar v = g_utf8_get_char_validated(p, remaining);
	if (v == (gunichar)-1 || v == (gunichar)-2) {
		*out = 0xfffd;
		return 1;
	}
	const gchar *next = g_utf8_next_char(p);
	gsize l = (gsize)(next - p);
	if (l < 1 || (gssize)l > remaining) {
		*out = 0xfffd;
		return 1;
	}
	*out = v;
	return l;
}

#if DTK_FONT_SHAPE_HB
static guint32 codepoint_at(const char *text, gsize len, guint32 cluster)
{
	if (!text || cluster >= len)
		return 0xfffd;
	gunichar cp = 0xfffd;
	decode_utf8_cp(text + cluster, (gssize)(len - cluster), &cp);
	return cp;
}
#endif

/* Simple fallback: one glyph per decoded codepoint using the glyph advance
 * (and legacy FT_Get_Kerning pair kerning for FreeType faces when HarfBuzz
 * is unavailable or disabled). */
static gboolean shape_fallback(const DtkFontFace *cface, const char *text,
			       gsize len, DtkFontShapedRun *run)
{
	DtkFontFace *face = (DtkFontFace *)cface;
	run->used_harfbuzz = FALSE;
	if (len == 0)
		return TRUE;
	/* At most one glyph per input byte. */
	run->glyphs = g_new0(DtkFontShapedGlyph, len);
	guint n = 0;
	gsize off = 0;
	gunichar prev_cp = 0;
	gboolean have_prev = FALSE;
	while (off < len) {
		gunichar cp = 0xfffd;
		gsize l = decode_utf8_cp(text + off, (gssize)(len - off), &cp);
		if (dtk_font_codepoint_is_default_ignorable(cp)) {
			off += l;
			continue;
		}
		const DtkFontGlyph *g = dtk_font_get_glyph(face, cp);
		gint adv = 0;
		if (g)
			adv = g->advance_26_6 ? g->advance_26_6 : g->advance * 64;
		if (have_prev && face && face->kind == DTK_FONT_FACE_FREETYPE) {
			gint kern = 0;
			if (dtk_font_freetype_get_kerning(face, prev_cp, cp, &kern))
				run->glyphs[n - 1].x_advance += kern;
		}
		DtkFontShapedGlyph *sg = &run->glyphs[n++];
		sg->codepoint = cp;
		sg->glyph_id = 0;
		sg->cluster = (guint32)off;
		sg->x_advance = adv;
		sg->x_offset = 0;
		sg->y_offset = 0;
		prev_cp = cp;
		have_prev = TRUE;
		off += l;
	}
	run->n_glyphs = n;
	gint width = 0;
	for (guint i = 0; i < n; i++)
		width += run->glyphs[i].x_advance;
	run->width_26_6 = width;
	return TRUE;
}

#if DTK_FONT_SHAPE_HB
#ifdef DTK_FONT_HAVE_HB_COMPAT
void dtk_font_hb_compat_init(void);
#endif

/* HarfBuzz shaping for FreeType faces. Returns FALSE if the hb_font cannot
 * be created (caller falls back to shape_fallback). */
static gboolean shape_harfbuzz(DtkFontFace *face, const char *text, gsize len,
			       DtkFontShapedRun *run)
{
	if (!face->ft_face || len > G_MAXINT)
		return FALSE;
#ifdef DTK_FONT_HAVE_HB_COMPAT
	dtk_font_hb_compat_init();
#endif
	g_mutex_lock(&face->lock);
	hb_font_t *hb = (hb_font_t *)face->hb_font;
	if (!hb) {
		hb = hb_ft_font_create_referenced((FT_Face)face->ft_face);
		if (hb) {
			hb_ft_font_set_load_flags(hb, face->ft_load_flags);
			face->hb_font = hb;
		}
	}
	if (!hb) {
		g_mutex_unlock(&face->lock);
		return FALSE;
	}
	hb_buffer_t *buf = hb_buffer_create();
	if (!hb_buffer_allocation_successful(buf)) {
		hb_buffer_destroy(buf);
		g_mutex_unlock(&face->lock);
		return FALSE;
	}
	hb_buffer_add_utf8(buf, text, (int)len, 0, (int)len);
	hb_buffer_guess_segment_properties(buf);
	/* Default features include kern, liga, ccmp, mark, mkmk. */
	hb_shape(hb, buf, NULL, 0);
	guint n = 0;
	hb_glyph_info_t *info = hb_buffer_get_glyph_infos(buf, &n);
	hb_glyph_position_t *pos = hb_buffer_get_glyph_positions(buf, &n);
	if (n > 0 && (!info || !pos)) {
		hb_buffer_destroy(buf);
		g_mutex_unlock(&face->lock);
		return FALSE;
	}
	run->glyphs = n ? g_new0(DtkFontShapedGlyph, n) : NULL;
	run->n_glyphs = n;
	gint width = 0;
	for (guint i = 0; i < n; i++) {
		DtkFontShapedGlyph *sg = &run->glyphs[i];
		sg->cluster = info[i].cluster;
		sg->codepoint = codepoint_at(text, len, info[i].cluster);
		sg->glyph_id = info[i].codepoint;
		gint adv = pos[i].x_advance;
		if (face->ft_hint_integer_metrics)
			adv = adv >= 0 ? ((adv + 32) / 64) * 64 :
					 -(((-adv) + 32) / 64) * 64;
		sg->x_advance = adv;
		sg->x_offset = pos[i].x_offset;
		sg->y_offset = pos[i].y_offset;
		width += sg->x_advance;
	}
	hb_buffer_destroy(buf);
	run->used_harfbuzz = TRUE;
	g_mutex_unlock(&face->lock);

	/* Missing glyphs (glyph id 0) may exist in the embedded atlas fallback
	 * (symbols, box drawing). Match the unshaped path by using the atlas
	 * advance for those clusters. */
	for (guint i = 0; i < n; i++) {
		if (run->glyphs[i].glyph_id != 0)
			continue;
		const DtkFontGlyph *g = dtk_font_get_glyph(face,
							   run->glyphs[i].codepoint);
		if (g && !g->is_missing && g->advance_26_6) {
			width -= run->glyphs[i].x_advance;
			run->glyphs[i].x_advance = g->advance_26_6;
			width += g->advance_26_6;
		}
	}
	run->width_26_6 = width;
	return TRUE;
}
#endif

gboolean dtk_font_shape_text(const DtkFontFace *cface, const char *text,
			     gssize len, DtkFontShapedRun **out_run)
{
	if (out_run)
		*out_run = NULL;
	if (!cface || !dtk_font_library_init())
		return FALSE;
	if (!text) {
		text = "";
		len = 0;
	}
	if (len < 0)
		len = (gssize)strlen(text);
	DtkFontFace *face = (DtkFontFace *)cface;
	if (face->owner)
		face = face->owner;
	DtkFontShapedRun *run = g_new0(DtkFontShapedRun, 1);
	run->used_harfbuzz = FALSE;
	if (len == 0) {
		if (out_run)
			*out_run = run;
		else
			dtk_font_shaped_run_free(run);
		return TRUE;
	}
	gboolean ok = FALSE;
#if DTK_FONT_SHAPE_HB
	if (face->kind == DTK_FONT_FACE_FREETYPE && hb_runtime_enabled())
		ok = shape_harfbuzz(face, text, (gsize)len, run);
#endif
	if (!ok) {
		if (run->glyphs) {
			g_free(run->glyphs);
			run->glyphs = NULL;
		}
		run->n_glyphs = 0;
		run->width_26_6 = 0;
		ok = shape_fallback(face, text, (gsize)len, run);
	}
	if (!ok) {
		dtk_font_shaped_run_free(run);
		return FALSE;
	}
	if (out_run)
		*out_run = run;
	else
		dtk_font_shaped_run_free(run);
	return TRUE;
}

void dtk_font_shaped_run_free(DtkFontShapedRun *run)
{
	if (!run)
		return;
	g_free(run->glyphs);
	g_free(run);
}

void dtk_font_shape_face_free(DtkFontFace *face)
{
	if (!face)
		return;
#if DTK_FONT_SHAPE_HB
	if (face->hb_font) {
		hb_font_destroy((hb_font_t *)face->hb_font);
		face->hb_font = NULL;
	}
#endif
}
