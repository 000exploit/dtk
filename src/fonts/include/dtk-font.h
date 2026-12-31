/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK font pipeline (internal convenience API).
 *
 * The embedded font atlas is built at compile time from the configured font
 * files (Adwaita Sans/Mono by default) and registered as GResource entries
 * under /org/dtk/fonts/. This header is used by DTK internals and tests; it
 * is not installed as a public toolkit ABI yet. All symbols use the
 * dtk_font_ prefix so the library can be linked into libgtk-4 later.
 */
#ifndef DTK_FONT_H
#define DTK_FONT_H

#include <glib.h>

G_BEGIN_DECLS

typedef struct _DtkFontFace DtkFontFace;

/**
 * DtkFontGlyph:
 * @codepoint: stored Unicode codepoint, or 0xFFFFFFFF for the missing-glyph
 *   placeholder (.notdef)
 * @advance: horizontal advance in device pixels (integer, rounded)
 * @advance_26_6: horizontal advance in 26.6 fixed-point pixels (1/64 px)
 * @x_offset: bitmap left bearing relative to the pen position, in pixels
 * @y_offset: bitmap top bearing relative to the baseline, in pixels (up)
 * @width: coverage bitmap width in pixels
 * @height: coverage bitmap height in pixels
 * @stride: bytes per coverage row (always equal to @width for A8)
 * @coverage: 8-bit alpha coverage (width * height bytes), or %NULL when the
 *   glyph has no bitmap (e.g. space). Owned by the font library and valid
 *   until dtk_font_library_shutdown().
 * @atlas_offset: byte offset of the glyph coverage in the .dtkfont atlas
 *   blob (diagnostics; 0 for empty glyphs)
 * @is_missing: %TRUE if this is the missing-glyph placeholder
 *
 * A decoded glyph descriptor. The runtime unpacks the compact 4bpp atlas
 * coverage into A8 on demand and caches it per face; FreeType-backed faces
 * naturally provide A8 coverage.
 */
typedef struct _DtkFontGlyph {
	guint32 codepoint;
	gint advance;
	gint advance_26_6;
	gint x_offset;
	gint y_offset;
	guint width;
	guint height;
	guint stride;
	const guint8 *coverage;
	guint atlas_offset;
	gboolean is_missing;
} DtkFontGlyph;

/* --- Library lifecycle and introspection --- */

/* Idempotent; loads the embedded manifest and face descriptors. Returns
 * FALSE only if the embedded resource is missing or malformed. */
gboolean dtk_font_library_init(void);

/* Frees decoded glyph caches, FreeType faces/library and registry state.
 * Safe to call multiple times; the library can be initialized again. */
void dtk_font_library_shutdown(void);

guint dtk_font_library_get_face_count(void);
const DtkFontFace *dtk_font_library_get_face(guint index);
const char *dtk_font_library_get_resource_prefix(void);

/* TRUE when compiled with the optional FreeType desktop backend
 * (-Dfreetype=enabled or auto with freetype2 found). */
gboolean dtk_font_library_has_freetype_support(void);

/* Runtime switch for the optional FreeType desktop backend. Defaults to TRUE
 * when compiled in; has no effect when FreeType support is not compiled.
 * When enabled and usable, dtk_font_face_lookup() returns a FreeType-backed
 * face for arbitrary pixel sizes/weights; otherwise it falls back to the
 * embedded atlas. */
void dtk_font_library_set_desktop_freetype_enabled(gboolean enabled);
gboolean dtk_font_library_get_desktop_freetype_enabled(void);

/* FreeType hinting preset for runtime faces: "native" (TrueType bytecode),
 * "light" (FreeType light/auto-hinter target, default; matches GNOME/Pango),
 * "auto" (forced auto-hinter) or "none" (unhinted). NULL/empty restores the
 * env DTK_FREETYPE_HINTING / compiled default. Changing the preset drops
 * cached FreeType faces. Returns FALSE when FreeType is not compiled or the
 * mode name is unknown. */
gboolean dtk_font_library_set_freetype_hinting(const char *mode);
const char *dtk_font_library_get_freetype_hinting(void);

/* TRUE when compiled with optional HarfBuzz shaping support (requires both
 * the FreeType desktop backend and HarfBuzz at build time). */
gboolean dtk_font_library_has_harfbuzz_support(void);

/* TRUE when compiled with the optional Fontconfig desktop backend
 * (-Dfontconfig=enabled, or auto with fontconfig found and -Dfreetype
 * enabled). Default/recovery builds have no Fontconfig dependency. */
gboolean dtk_font_library_has_fontconfig_support(void);

/* Enumerate installed Fontconfig families. With @monospace_only TRUE only
 * families whose primary spacing is monospace are returned. The result is a
 * NULL-terminated array owned by the caller (free with g_strfreev), sorted
 * alphabetically. Returns NULL when Fontconfig support is not compiled. */
char **dtk_font_library_list_fontconfig_families(gboolean monospace_only);
guint dtk_font_library_get_fontconfig_family_count(gboolean monospace_only);

/* Resolve a Fontconfig family and style to a font file path and face index.
 * Returns FALSE when Fontconfig is unavailable or the family is not
 * installed. Strings are owned by the caller. */
gboolean dtk_font_library_resolve_fontconfig_family(const char *family,
						    gboolean bold,
						    gboolean italic,
						    gint weight,
						    gboolean monospace,
						    char **out_path,
						    gint *out_index,
						    gboolean *out_monospace);

/* Resolve @family through Fontconfig and configure the FreeType backend role
 * (@monospace FALSE = proportional, TRUE = terminal monospace). Returns TRUE
 * when a readable regular face was installed for the role. */
gboolean dtk_font_library_set_fontconfig_family(const char *family,
						gboolean monospace);

/* Configure a runtime TrueType/OpenType file for the FreeType backend.
 * dtk_font_library_set_freetype_font() sets the proportional regular path.
 * The role variant configures (monospace, bold) slots; regular/bold/mono
 * defaults come from DTK_FONT, DTK_FONT_BOLD, DTK_FONT_MONO,
 * DTK_FONT_MONO_BOLD and standard Adwaita font locations.
 * Returns TRUE if FreeType support is compiled in and the path is readable. */
gboolean dtk_font_library_set_freetype_font(const char *path);
gboolean dtk_font_library_set_freetype_font_role(const char *path,
						 gboolean monospace,
						 gboolean bold);

/* --- Face lookup and metadata --- */

/* Selects the best matching face. Lookup order: nearest pixel size, then
 * requested italic (real oblique if available, else an upright face flagged
 * with synthetic italic), then nearest CSS weight (ties favor the lower
 * weight). Sizes clamp to the nearest embedded size. When FreeType desktop
 * rendering is enabled and a usable font is available, a FreeType-backed
 * face with the exact requested pixel size/weight is returned instead. */
const DtkFontFace *dtk_font_face_lookup(gint pixel_size, gint weight,
					gboolean italic, gboolean monospace);

/* Family-aware lookup used for Pango font attributes and terminal settings.
 * When the optional FreeType + Fontconfig desktop backend is available the
 * requested family is resolved to a font file; otherwise this falls back to
 * dtk_font_face_lookup(). */
const DtkFontFace *dtk_font_face_lookup_family(const char *family,
					       gint pixel_size, gint weight,
					       gboolean italic,
					       gboolean monospace);

const char *dtk_font_face_get_family(const DtkFontFace *face);
const char *dtk_font_face_get_style(const DtkFontFace *face);
const char *dtk_font_face_get_source(const DtkFontFace *face);
const char *dtk_font_face_get_resource_path(const DtkFontFace *face);
gint dtk_font_face_get_pixel_size(const DtkFontFace *face);
gint dtk_font_face_get_weight(const DtkFontFace *face);
gboolean dtk_font_face_get_bold(const DtkFontFace *face);
gboolean dtk_font_face_get_italic(const DtkFontFace *face);
gboolean dtk_font_face_get_synthetic_italic(const DtkFontFace *face);
gboolean dtk_font_face_get_monospace(const DtkFontFace *face);
gint dtk_font_face_get_ascent(const DtkFontFace *face);
gint dtk_font_face_get_descent(const DtkFontFace *face);
gint dtk_font_face_get_line_height(const DtkFontFace *face);
gint dtk_font_face_get_x_height(const DtkFontFace *face);
gint dtk_font_face_get_cap_height(const DtkFontFace *face);
gint dtk_font_face_get_underline_position(const DtkFontFace *face);
gint dtk_font_face_get_underline_thickness(const DtkFontFace *face);
guint dtk_font_face_get_glyph_count(const DtkFontFace *face);
gboolean dtk_font_face_get_coverage_stats(const DtkFontFace *face,
					  guint *glyph_count,
					  guint *requested_count,
					  guint *embedded_fallback_glyphs,
					  guint *missing_count,
					  guint *coverage_bits);
/* Cross-face fallback (e.g. proportional Sans -> Mono for symbols), or NULL. */
const DtkFontFace *dtk_font_face_get_fallback_face(const DtkFontFace *face);

/* --- Glyph access --- */

/* TRUE if @face can render @codepoint itself or through its fallback chain.
 * Faces/codepoints with no glyph resolve to the font's missing-glyph
 * placeholder (.notdef) at render time. */
gboolean dtk_font_face_has_glyph(const DtkFontFace *face, gunichar codepoint);

/* Look up a glyph by Unicode codepoint. The returned descriptor and coverage
 * pointer are owned by the font library/cache and remain valid until
 * dtk_font_library_shutdown(); they are safe for concurrent readers. */
const DtkFontGlyph *dtk_font_get_glyph(const DtkFontFace *face,
				       gunichar codepoint);

/* Quarter-pixel horizontal positioning: @subpixel_x selects phase
 * 0..3 = 0, 1/4, 1/2, 3/4 px. FreeType faces cache an A8 bitmap rendered with
 * that fractional outline shift; atlas faces ignore the phase and return the
 * normal glyph. The returned glyph x_offset already includes the rendered
 * phase, so callers place it at the base pixel position plus x_offset. */
const DtkFontGlyph *dtk_font_get_glyph_subpixel(const DtkFontFace *face,
						gunichar codepoint,
						guint subpixel_x);

/* Shaped-glyph lookup for a HarfBuzz glyph id (or fallback by codepoint when
 * @glyph_id is 0). FreeType faces render/cache by glyph id and subpixel
 * phase; atlas faces ignore @glyph_id and look up @codepoint. */
const DtkFontGlyph *dtk_font_get_shaped_glyph(const DtkFontFace *face,
					      gunichar codepoint,
					      guint32 glyph_id,
					      guint subpixel_x);

/* --- Optional text shaping ------------------------------------------- */

typedef struct _DtkFontShapedGlyph {
	guint32 codepoint;  /* Unicode codepoint at @cluster (fallback lookup) */
	guint32 glyph_id;   /* backend glyph id, or 0 to use @codepoint */
	guint32 cluster;    /* byte offset of the cluster in the UTF-8 input */
	gint x_advance;     /* 26.6 fixed-point pixels */
	gint x_offset;      /* 26.6 fixed-point pixels, positive right */
	gint y_offset;      /* 26.6 fixed-point pixels, positive up */
} DtkFontShapedGlyph;

typedef struct _DtkFontShapedRun {
	DtkFontShapedGlyph *glyphs;
	guint n_glyphs;
	gint width_26_6;    /* sum of x_advance, 26.6 fixed-point pixels */
	gboolean used_harfbuzz;
} DtkFontShapedRun;

/* Shape one line of UTF-8 (callers split newlines/tabs). FreeType faces use
 * HarfBuzz when compiled and enabled (kerning, ligatures, complex scripts,
 * variable axes; set DTK_NO_HARFBUZZ=1 to force the fallback) and otherwise
 * fall back to per-codepoint advances plus optional FT_Get_Kerning legacy
 * kerning. Embedded atlas faces always use the simple one-codepoint advance
 * path. Invalid UTF-8 bytes become U+FFFD. @len < 0 means NUL-terminated.
 * The caller owns the run and releases it with dtk_font_shaped_run_free(). */
gboolean dtk_font_shape_text(const DtkFontFace *face, const char *text,
			     gssize len, DtkFontShapedRun **out_run);
void dtk_font_shaped_run_free(DtkFontShapedRun *run);

/* UTF-8 text measurement. Newlines start a new line; carriage returns are
 * ignored; tabs expand to four spaces; no kerning/ligatures. @width is the
 * widest line advance, @height is line_count * line_height and @line_count is
 * at least 1. Invalid UTF-8 bytes are treated as U+FFFD. */
/* TRUE for Unicode default-ignorable format controls (LRM/RLM, ZWSP,
 * bidi embeddings/isolates, variation selectors, soft hyphen, ...) which
 * must contribute no glyph and zero advance. */
gboolean dtk_font_codepoint_is_default_ignorable(gunichar codepoint);

gboolean dtk_font_measure_text(const DtkFontFace *face, const char *text,
			       gssize len, gint *width, gint *height,
			       gint *line_count);

/* Validate a serialized .dtkfont blob (bounds, checksum, table ordering and
 * glyph coverage ranges) without allocating a face. Returns FALSE safely on
 * malformed/truncated/overflowing input. */
gboolean dtk_font_validate_blob(const guint8 *data, gsize len);

G_END_DECLS

#endif /* DTK_FONT_H */
