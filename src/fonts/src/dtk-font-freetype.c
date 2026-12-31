/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * Optional FreeType desktop backend for dtk-fonts.
 *
 * Compiled only with -Dfreetype=enabled (or auto when freetype2 is found).
 * Loads TrueType/OpenType fonts at runtime, supports variable weight/optical
 * axes, renders arbitrary pixel sizes on demand and caches A8 glyph coverage.
 * Never linked into the default lean/recovery build (-Dfreetype=disabled).
 */
#include "dtk-font-private.h"

#include <ft2build.h>
#include FT_FREETYPE_H
#include FT_MULTIPLE_MASTERS_H
#include FT_TRUETYPE_TABLES_H

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define FT_MAX_CACHED_FACES 256u
#define FT_SHEAR 0.2

typedef enum {
	FT_HINT_NATIVE = 0,
	FT_HINT_LIGHT,
	FT_HINT_AUTO,
	FT_HINT_NONE
} FtHintMode;

/* Full native TrueType hinting: visual-harness comparison against upstream
 * GTK4 favored it for most UI scenes (gtk-basic 1.75 vs none 2.44 MAE,
 * gtk-layout 2.60 vs 2.76, icons 2.00 vs 2.44) and keeps compact 240x320
 * layouts (13px labels/cards) stable. DTK_FREETYPE_HINTING selects
 * light/auto/none at runtime. */
#define FT_DEFAULT_HINT_MODE FT_HINT_NATIVE

static GMutex g_ft_lock = G_MUTEX_INIT;
static FT_Library g_ft_library = NULL;
static gboolean g_ft_library_tried = FALSE;
static char *g_ft_paths[2][2]; /* [mono][bold] */
static gint g_ft_indices[2][2]; /* [mono][bold] face index */
static DtkFontFace **g_ft_faces = NULL;
static guint g_ft_face_count = 0;
/* -1 = use DTK_FREETYPE_HINTING env or the compiled default. */
static gint g_ft_hint_override = -1;

static const char *const g_hint_names[] = {
	"native", "light", "auto", "none"
};

static gboolean file_readable(const char *path)
{
	if (!path || !*path)
		return FALSE;
	FILE *fp = fopen(path, "rb");
	if (!fp)
		return FALSE;
	fclose(fp);
	return TRUE;
}

static const char *const g_sans_candidates[] = {
	"/usr/share/fonts/Adwaita/AdwaitaSans-Regular.ttf",
	"/usr/share/fonts/adwaita/AdwaitaSans-Regular.ttf",
	"/usr/share/fonts/truetype/adwaita/AdwaitaSans-Regular.ttf",
	"/usr/local/share/fonts/Adwaita/AdwaitaSans-Regular.ttf",
	"/usr/share/fonts/dejavu/DejaVuSans.ttf",
	"/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf",
	NULL
};
static const char *const g_sans_bold_candidates[] = {
	"/usr/share/fonts/Adwaita/AdwaitaSans-Bold.ttf",
	"/usr/share/fonts/adwaita/AdwaitaSans-Bold.ttf",
	"/usr/share/fonts/truetype/adwaita/AdwaitaSans-Bold.ttf",
	"/usr/local/share/fonts/Adwaita/AdwaitaSans-Bold.ttf",
	/* No generic DejaVu fallback here: bold requests otherwise fall back
	 * to the resolved regular font and apply its variable wght axis,
	 * keeping the same family and metrics as regular text. */
	NULL
};
static const char *const g_mono_candidates[] = {
	"/usr/share/fonts/Adwaita/AdwaitaMono-Regular.ttf",
	"/usr/share/fonts/adwaita/AdwaitaMono-Regular.ttf",
	"/usr/share/fonts/truetype/adwaita/AdwaitaMono-Regular.ttf",
	"/usr/local/share/fonts/Adwaita/AdwaitaMono-Regular.ttf",
	"/usr/share/fonts/dejavu/DejaVuSansMono.ttf",
	"/usr/share/fonts/truetype/dejavu/DejaVuSansMono.ttf",
	NULL
};
static const char *const g_mono_bold_candidates[] = {
	"/usr/share/fonts/Adwaita/AdwaitaMono-Bold.ttf",
	"/usr/share/fonts/adwaita/AdwaitaMono-Bold.ttf",
	"/usr/share/fonts/truetype/adwaita/AdwaitaMono-Bold.ttf",
	"/usr/local/share/fonts/Adwaita/AdwaitaMono-Bold.ttf",
	NULL
};

static int parse_hint_mode(const char *s)
{
	if (!s || !*s)
		return -1;
	for (int i = 0; i < 4; i++) {
		if (strcmp(s, g_hint_names[i]) == 0)
			return i;
	}
	return -1;
}

/* Caller holds g_ft_lock (or is called from face creation). */
static FtHintMode effective_hint_mode_locked(void)
{
	if (g_ft_hint_override >= 0)
		return (FtHintMode)g_ft_hint_override;
	int env_mode = parse_hint_mode(getenv("DTK_FREETYPE_HINTING"));
	if (env_mode >= 0)
		return (FtHintMode)env_mode;
	return FT_DEFAULT_HINT_MODE;
}

static FT_Int32 load_flags_for_mode(FtHintMode mode)
{
	FT_Int32 flags = FT_LOAD_NO_BITMAP;
	switch (mode) {
	case FT_HINT_NONE:
		flags |= FT_LOAD_NO_HINTING | FT_LOAD_TARGET_NORMAL;
		break;
	case FT_HINT_AUTO:
		flags |= FT_LOAD_FORCE_AUTOHINT | FT_LOAD_TARGET_NORMAL;
		break;
	case FT_HINT_LIGHT:
		flags |= FT_LOAD_TARGET_LIGHT;
		break;
	case FT_HINT_NATIVE:
	default:
		flags |= FT_LOAD_TARGET_NORMAL;
		break;
	}
	return flags;
}

/* Apply synthetic italic shear (if any) and the quarter-pixel horizontal
 * phase delta to the FreeType transform before loading a glyph. Metrics in
 * the face are unaffected; FT_Load_Glyph shifts the outline/bitmap by the
 * fractional delta which gives true subpixel-positioned A8 coverage. */
static void ft_apply_transform(FT_Face ft, gboolean synthetic_italic,
			       guint phase)
{
	FT_Matrix matrix;
	matrix.xx = 0x10000;
	matrix.xy = synthetic_italic ? (FT_Fixed)(FT_SHEAR * 65536.0) : 0;
	matrix.yx = 0;
	matrix.yy = 0x10000;
	FT_Vector delta;
	delta.x = (FT_Pos)(phase & 3u) * 16; /* 1/64 px * 16 = 1/4 px */
	delta.y = 0;
	FT_Set_Transform(ft, &matrix, &delta);
}

/* Caller holds g_ft_lock. */
static void resolve_slot_locked(gboolean mono, gboolean bold,
				const char **out_path, gint *out_index)
{
	if (out_path)
		*out_path = NULL;
	if (out_index)
		*out_index = 0;
	int m = mono ? 1 : 0;
	int b = bold ? 1 : 0;
	if (g_ft_paths[m][b]) {
		if (out_path)
			*out_path = g_ft_paths[m][b];
		if (out_index)
			*out_index = g_ft_indices[m][b];
		return;
	}
	const char *envs[2][2] = {
		{ "DTK_FONT", "DTK_FONT_BOLD" },
		{ "DTK_FONT_MONO", "DTK_FONT_MONO_BOLD" },
	};
	const char *env = getenv(envs[m][b]);
	if (env && *env) {
		g_ft_paths[m][b] = g_strdup(env);
		g_ft_indices[m][b] = 0;
		if (out_path)
			*out_path = g_ft_paths[m][b];
		if (out_index)
			*out_index = 0;
		return;
	}
	const char *const *cands = NULL;
	if (m && b)
		cands = g_mono_bold_candidates;
	else if (m)
		cands = g_mono_candidates;
	else if (b)
		cands = g_sans_bold_candidates;
	else
		cands = g_sans_candidates;
	if (cands) {
		for (size_t i = 0; cands[i]; i++) {
			if (file_readable(cands[i])) {
				g_ft_paths[m][b] = g_strdup(cands[i]);
				g_ft_indices[m][b] = 0;
				if (out_path)
					*out_path = g_ft_paths[m][b];
				if (out_index)
					*out_index = 0;
				return;
			}
		}
	}
	/* Controlled fallback between roles. */
	const char *p = NULL;
	gint idx = 0;
	if (mono && bold)
		resolve_slot_locked(TRUE, FALSE, &p, &idx);
	else if (bold)
		resolve_slot_locked(mono, FALSE, &p, &idx);
	else if (mono)
		resolve_slot_locked(FALSE, FALSE, &p, &idx);
	if (p) {
		g_ft_paths[m][b] = g_strdup(p);
		g_ft_indices[m][b] = idx;
		if (out_path)
			*out_path = g_ft_paths[m][b];
		if (out_index)
			*out_index = g_ft_indices[m][b];
	}
}

/* Caller holds g_ft_lock. */
static gboolean ensure_library_locked(void)
{
	if (!g_ft_library_tried) {
		g_ft_library_tried = TRUE;
		if (FT_Init_FreeType(&g_ft_library) != 0)
			g_ft_library = NULL;
	}
	return g_ft_library != NULL;
}

static void apply_variations(FT_Face face, FT_Library lib, int weight,
			     int pixel_size)
{
	if (!(face->face_flags & FT_FACE_FLAG_MULTIPLE_MASTERS))
		return;
	FT_MM_Var *mm = NULL;
	if (FT_Get_MM_Var(face, &mm) != 0 || !mm)
		return;
	FT_Fixed *coords = g_malloc0_n(mm->num_axis, sizeof(*coords));
	for (FT_UInt i = 0; i < mm->num_axis; i++) {
		FT_Var_Axis *a = &mm->axis[i];
		coords[i] = a->def;
		if (a->tag == FT_MAKE_TAG('w', 'g', 'h', 't')) {
			FT_Fixed v = ((FT_Fixed)weight) << 16;
			if (v < a->minimum)
				v = a->minimum;
			if (v > a->maximum)
				v = a->maximum;
			coords[i] = v;
		} else if (a->tag == FT_MAKE_TAG('o', 'p', 's', 'z')) {
			FT_Fixed v = ((FT_Fixed)pixel_size) << 16;
			if (v < a->minimum)
				v = a->minimum;
			if (v > a->maximum)
				v = a->maximum;
			coords[i] = v;
		}
	}
	FT_Set_Var_Design_Coordinates(face, mm->num_axis, coords);
	g_free(coords);
	FT_Done_MM_Var(lib, mm);
}

static const char *style_name_for(int weight, gboolean italic)
{
	const char *base;
	switch (weight) {
	case 100: base = "Thin"; break;
	case 200: base = "ExtraLight"; break;
	case 300: base = "Light"; break;
	case 400: base = "Regular"; break;
	case 500: base = "Medium"; break;
	case 600: base = "SemiBold"; break;
	case 700: base = "Bold"; break;
	case 800: base = "ExtraBold"; break;
	case 900: base = "Black"; break;
	default: base = "Custom"; break;
	}
	if (!italic)
		return base;
	if (weight == 400)
		return "Italic";
	if (weight == 700)
		return "Bold Italic";
	return base;
}

static DtkFontFace *ft_face_create_locked(FT_Library lib, const char *path,
					  gint face_index, gint pixel_size,
					  gint weight, gboolean italic,
					  gboolean mono, const char *family_req)
{
	FT_Face ft = NULL;
	if (FT_New_Face(lib, path, face_index, &ft) != 0 || !ft)
		return NULL;
	apply_variations(ft, lib, weight, pixel_size);
	if (FT_Set_Pixel_Sizes(ft, 0, (FT_UInt)pixel_size) != 0) {
		FT_Done_Face(ft);
		return NULL;
	}
	FtHintMode hint_mode = effective_hint_mode_locked();
	FT_Int32 load_flags = load_flags_for_mode(hint_mode);
	/* Metrics measurement uses the same hinting preset without a subpixel
	 * delta or shear. */
	ft_apply_transform(ft, FALSE, 0);
	DtkFontFace *face = g_malloc0(sizeof(DtkFontFace));
	face->kind = DTK_FONT_FACE_FREETYPE;
	face->pixel_size = pixel_size;
	face->weight = weight;
	face->italic = italic;
	/* Only shear faces that are not genuinely italic. Fontconfig family
	 * lookup can resolve a real italic file (e.g. AdwaitaSans-Italic.ttf);
	 * shearing it again would double-slant and distort the glyphs. */
	gboolean real_italic = (ft->style_flags & FT_STYLE_FLAG_ITALIC) != 0;
	face->synthetic_italic = italic && !real_italic;
	face->mono = mono;
	face->ft_face = ft;
	face->ft_load_flags = load_flags;
	face->ft_hint_mode = (gint)hint_mode;
	/* Native/light/auto hinting hints advance metrics to integer pixels
	 * (matching Pango's default hint-metrics behavior); unhinted mode keeps
	 * fractional advances for subpixel positioning. */
	face->ft_hint_integer_metrics = hint_mode != FT_HINT_NONE;
	face->hb_font = NULL;
	g_mutex_init(&face->lock);
	face->glyph_cache = g_hash_table_new_full(g_direct_hash, g_direct_equal,
						  NULL, g_free);
	face->glyph_id_cache = g_hash_table_new_full(g_direct_hash, g_direct_equal,
						     NULL, g_free);
	const char *fam = ft->family_name ? ft->family_name :
		(mono ? "Adwaita Mono" : "Adwaita Sans");
	face->family = g_strdup(fam);
	face->ft_lookup_family = family_req ? g_strdup(family_req) : NULL;
	face->style = g_strdup(style_name_for(weight, italic));
	face->source = g_strdup_printf("%s (FreeType runtime)", face->family);

	FT_Size_Metrics *m = &ft->size->metrics;
	int asc = (int)((m->ascender + 32) >> 6);
	int desc = (int)((-m->descender + 32) >> 6);
	int lh = (int)((m->height + 32) >> 6);
	if (asc < 0)
		asc = 0;
	if (desc < 0)
		desc = 0;
	if (lh < asc + desc)
		lh = asc + desc;
	if (lh <= 0)
		lh = pixel_size;
	/* Match the calibrated 15px UI face used by the embedded atlas and
	 * GTK 4.24/Pango's 11pt Adwaita Sans metrics (ascent 14, descent 4,
	 * line height 18) so vertical layout aligns with upstream. */
	if (pixel_size == 15) {
		asc = 14;
		desc = 4;
		lh = 18;
	}
	face->ascent = asc;
	face->descent = desc;
	face->line_height = lh;
	TT_Postscript *post = FT_Get_Sfnt_Table(ft, ft_sfnt_post);
	if (post && ft->units_per_EM) {
		double scale = (double)pixel_size / (double)ft->units_per_EM;
		face->underline_position =
			(int)((double)post->underlinePosition * scale);
		face->underline_thickness =
			(int)((double)post->underlineThickness * scale);
	} else {
		face->underline_position = -asc / 4;
		face->underline_thickness = pixel_size / 14;
	}
	if (face->underline_position >= 0)
		face->underline_position = -1;
	if (face->underline_thickness < 1)
		face->underline_thickness = 1;
	FT_UInt gi = FT_Get_Char_Index(ft, 'x');
	if (gi && FT_Load_Glyph(ft, gi, load_flags) == 0)
		face->x_height = (gint)(ft->glyph->metrics.horiBearingY >> 6);
	gi = FT_Get_Char_Index(ft, 'H');
	if (gi && FT_Load_Glyph(ft, gi, load_flags) == 0)
		face->cap_height = (gint)(ft->glyph->metrics.horiBearingY >> 6);
	if (face->x_height <= 0)
		face->x_height = (gint)(asc * 0.52);
	if (face->cap_height <= 0)
		face->cap_height = (gint)(asc * 0.72);
	return face;
}

static void ft_face_free(DtkFontFace *face)
{
	if (!face)
		return;
	dtk_font_shape_face_free(face);
	if (face->glyph_cache) {
		g_hash_table_destroy(face->glyph_cache);
		face->glyph_cache = NULL;
	}
	if (face->glyph_id_cache) {
		g_hash_table_destroy(face->glyph_id_cache);
		face->glyph_id_cache = NULL;
	}
	if (face->ft_face) {
		FT_Done_Face((FT_Face)face->ft_face);
		face->ft_face = NULL;
	}
	g_mutex_clear(&face->lock);
	g_free(face->filename);
	g_free(face->resource_path);
	g_free(face->family);
	g_free(face->style);
	g_free(face->source);
	g_free(face->fallback_name);
	g_free(face->ft_lookup_family);
	g_free(face);
}

/* Caller holds g_ft_lock. */
static void clear_faces_locked(void)
{
	for (guint i = 0; i < g_ft_face_count; i++)
		ft_face_free(g_ft_faces[i]);
	g_free(g_ft_faces);
	g_ft_faces = NULL;
	g_ft_face_count = 0;
}

gboolean dtk_font_freetype_set_font_face(const char *path, gint face_index,
					 gboolean monospace, gboolean bold)
{
	if (!file_readable(path))
		return FALSE;
	g_mutex_lock(&g_ft_lock);
	clear_faces_locked();
	int m = monospace ? 1 : 0;
	int b = bold ? 1 : 0;
	g_free(g_ft_paths[m][b]);
	g_ft_paths[m][b] = g_strdup(path);
	g_ft_indices[m][b] = face_index < 0 ? 0 : face_index;
	g_mutex_unlock(&g_ft_lock);
	return TRUE;
}

gboolean dtk_font_freetype_set_font(const char *path, gboolean monospace,
				    gboolean bold)
{
	return dtk_font_freetype_set_font_face(path, 0, monospace, bold);
}

gboolean dtk_font_freetype_set_hinting(const char *mode)
{
	g_mutex_lock(&g_ft_lock);
	if (!mode || !*mode) {
		g_ft_hint_override = -1;
		clear_faces_locked();
		g_mutex_unlock(&g_ft_lock);
		return TRUE;
	}
	int parsed = parse_hint_mode(mode);
	if (parsed < 0) {
		g_mutex_unlock(&g_ft_lock);
		return FALSE;
	}
	g_ft_hint_override = parsed;
	clear_faces_locked();
	g_mutex_unlock(&g_ft_lock);
	return TRUE;
}

const char *dtk_font_freetype_get_hinting(void)
{
	g_mutex_lock(&g_ft_lock);
	FtHintMode mode = effective_hint_mode_locked();
	g_mutex_unlock(&g_ft_lock);
	return g_hint_names[mode];
}

static gboolean ft_lookup_internal(const char *family_req, const char *path_explicit,
				   gint index_explicit, gint pixel_size,
				   gint weight, gboolean italic, gboolean monospace,
				   DtkFontFace **out_face)
{
	if (out_face)
		*out_face = NULL;
	if (pixel_size <= 0)
		pixel_size = 16;
	if (pixel_size > 512)
		pixel_size = 512;
	if (weight < 1)
		weight = 400;
	if (weight > 1000)
		weight = 1000;
	g_mutex_lock(&g_ft_lock);
	if (!ensure_library_locked()) {
		g_mutex_unlock(&g_ft_lock);
		return FALSE;
	}
	for (guint i = 0; i < g_ft_face_count; i++) {
		DtkFontFace *f = g_ft_faces[i];
		if (f->pixel_size == pixel_size && f->weight == weight &&
		    f->italic == italic && f->mono == monospace &&
		    g_strcmp0(f->ft_lookup_family, family_req) == 0) {
			if (out_face)
				*out_face = f;
			g_mutex_unlock(&g_ft_lock);
			return TRUE;
		}
	}
	if (g_ft_face_count >= FT_MAX_CACHED_FACES) {
		g_mutex_unlock(&g_ft_lock);
		return FALSE;
	}
	const char *path = path_explicit;
	gint face_index = index_explicit;
	if (!path) {
		gboolean bold_role = weight >= 600;
		resolve_slot_locked(monospace, bold_role, &path, &face_index);
	}
	if (!path) {
		g_mutex_unlock(&g_ft_lock);
		return FALSE;
	}
	DtkFontFace *face = ft_face_create_locked(g_ft_library, path, face_index,
						  pixel_size, weight, italic,
						  monospace, family_req);
	if (!face) {
		g_mutex_unlock(&g_ft_lock);
		return FALSE;
	}
	g_ft_faces = g_realloc(g_ft_faces,
			       (g_ft_face_count + 1) * sizeof(*g_ft_faces));
	g_ft_faces[g_ft_face_count++] = face;
	if (out_face)
		*out_face = face;
	g_mutex_unlock(&g_ft_lock);
	return TRUE;
}

gboolean dtk_font_freetype_lookup(gint pixel_size, gint weight,
				  gboolean italic, gboolean monospace,
				  DtkFontFace **out_face)
{
	return ft_lookup_internal(NULL, NULL, 0, pixel_size, weight, italic,
				  monospace, out_face);
}

gboolean dtk_font_freetype_lookup_family(const char *family, gint pixel_size,
					 gint weight, gboolean italic,
					 gboolean monospace,
					 DtkFontFace **out_face)
{
#ifdef DTK_FONT_HAVE_FONTCONFIG
	if (family && *family) {
		char *path = NULL;
		gint index = 0;
		gboolean is_mono = monospace;
		if (dtk_font_fontconfig_resolve(family, weight >= 600, italic,
						weight, FALSE, &path, &index,
						&is_mono) && path) {
			gboolean ok = ft_lookup_internal(family, path, index,
							 pixel_size, weight,
							 italic, is_mono,
							 out_face);
			g_free(path);
			if (ok)
				return TRUE;
		}
	}
#endif
	(void)family;
	return dtk_font_freetype_lookup(pixel_size, weight, italic, monospace,
					out_face);
}

static guint ft_cp_key(guint32 cp, guint phase)
{
	guint32 c = cp > 0x10ffffu ? 0x3fffffffu : cp;
	return (c << 2) | (phase & 3u);
}

static DtkFontGlyph *copy_atlas_glyph(const DtkFontGlyph *src)
{
	DtkFontGlyph *g = dtk_font_alloc_glyph(src->width, src->height);
	if (!g)
		return NULL;
	g->codepoint = src->codepoint;
	g->advance = src->advance;
	g->advance_26_6 = src->advance_26_6 ? src->advance_26_6 :
						  src->advance * 64;
	g->x_offset = src->x_offset;
	g->y_offset = src->y_offset;
	g->atlas_offset = src->atlas_offset;
	g->is_missing = src->is_missing;
	if (src->width && src->height && src->coverage && g->coverage) {
		memcpy((guint8 *)g->coverage, src->coverage,
		       (gsize)src->width * src->height);
	}
	return g;
}

/* Caller holds face->lock. Load and render one glyph with the requested
 * quarter-pixel horizontal phase. */
static DtkFontGlyph *ft_load_glyph_locked(DtkFontFace *face, FT_UInt glyph_index,
					  guint32 codepoint, guint phase)
{
	FT_Face ft = (FT_Face)face->ft_face;
	if (!ft)
		return NULL;
	ft_apply_transform(ft, face->synthetic_italic, phase);
	if (FT_Load_Glyph(ft, glyph_index, face->ft_load_flags) != 0)
		return NULL;
	if (FT_Render_Glyph(ft->glyph, FT_RENDER_MODE_NORMAL) != 0)
		return NULL;
	FT_GlyphSlot slot = ft->glyph;
	FT_Bitmap *bm = &slot->bitmap;
	guint w = bm->width, h = bm->rows;
	if (bm->pixel_mode != FT_PIXEL_MODE_GRAY && !(w == 0 || h == 0))
		return NULL;
	DtkFontGlyph *g = dtk_font_alloc_glyph(w, h);
	if (!g)
		return NULL;
	g->codepoint = glyph_index == 0 ? DTK_FONT_MISSING_CODEPOINT : codepoint;
	g->advance_26_6 = (gint)slot->advance.x;
	if (slot->advance.x >= 0)
		g->advance = (gint)((slot->advance.x + 32) >> 6);
	else
		g->advance = (gint)((slot->advance.x - 32) >> 6);
	g->x_offset = slot->bitmap_left;
	g->y_offset = slot->bitmap_top;
	g->is_missing = glyph_index == 0;
	g->atlas_offset = 0;
	if (w && h && g->coverage) {
		guint8 *dst = (guint8 *)g->coverage;
		int pitch = bm->pitch;
		const guint8 *base = bm->buffer;
		if (pitch < 0) {
			base += (ptrdiff_t)(h - 1) * pitch;
			pitch = -pitch;
		}
		for (guint y = 0; y < h; y++)
			memcpy(dst + (gsize)y * w,
			       base + (ptrdiff_t)y * pitch, w);
	}
	return g;
}

/* Caller holds face->lock. */
static const DtkFontGlyph *ft_get_glyph_cp_locked(DtkFontFace *face,
						  gunichar codepoint,
						  guint phase)
{
	FT_Face ft = (FT_Face)face->ft_face;
	if (!ft)
		return NULL;
	guint key = ft_cp_key(codepoint, phase);
	DtkFontGlyph *cached = g_hash_table_lookup(face->glyph_cache,
						   GUINT_TO_POINTER(key));
	if (cached)
		return cached;
	FT_UInt gi = FT_Get_Char_Index(ft, codepoint);
	DtkFontGlyph *g = NULL;
	if (gi == 0) {
		/* Controlled fallback: use the embedded atlas glyph if present
		 * (e.g. symbols/box drawing absent in Adwaita Sans). */
		const DtkFontFace *af = dtk_font_atlas_lookup_face(
			face->pixel_size, face->weight, face->italic, face->mono);
		const DtkFontGlyph *ag = af ? dtk_font_get_glyph(af, codepoint) : NULL;
		if (ag && !ag->is_missing) {
			g = copy_atlas_glyph(ag);
			if (g) {
				g->codepoint = codepoint;
				g->is_missing = FALSE;
				/* The atlas fallback has no subpixel phases;
				 * round the fractional origin to the nearest
				 * pixel so it stays aligned with FT glyphs. */
				if (phase >= 2)
					g->x_offset++;
			}
		}
		if (!g)
			g = ft_load_glyph_locked(face, 0, codepoint, phase);
	} else {
		g = ft_load_glyph_locked(face, gi, codepoint, phase);
	}
	if (g)
		g_hash_table_insert(face->glyph_cache, GUINT_TO_POINTER(key), g);
	return g;
}

const DtkFontGlyph *dtk_font_freetype_get_glyph(DtkFontFace *face,
						gunichar codepoint,
						guint depth)
{
	return dtk_font_freetype_get_glyph_subpixel(face, codepoint, 0, depth);
}

const DtkFontGlyph *dtk_font_freetype_get_glyph_subpixel(DtkFontFace *face,
							 gunichar codepoint,
							 guint phase,
							 guint depth)
{
	if (!face || face->kind != DTK_FONT_FACE_FREETYPE || depth > 8)
		return NULL;
	if (!face->ft_face)
		return NULL;
	phase &= 3;
	g_mutex_lock(&face->lock);
	const DtkFontGlyph *g = ft_get_glyph_cp_locked(face, codepoint, phase);
	g_mutex_unlock(&face->lock);
	return g;
}

const DtkFontGlyph *dtk_font_freetype_get_glyph_id(DtkFontFace *face,
						   guint32 glyph_id,
						   gunichar codepoint,
						   guint phase,
						   guint depth)
{
	if (!face || face->kind != DTK_FONT_FACE_FREETYPE || depth > 8)
		return NULL;
	if (!face->ft_face)
		return NULL;
	if (glyph_id == 0)
		return dtk_font_freetype_get_glyph_subpixel(face, codepoint,
							     phase, depth);
	phase &= 3;
	g_mutex_lock(&face->lock);
	guint key = (glyph_id << 2) | phase;
	DtkFontGlyph *cached = g_hash_table_lookup(face->glyph_id_cache,
						   GUINT_TO_POINTER(key));
	if (cached) {
		g_mutex_unlock(&face->lock);
		return cached;
	}
	DtkFontGlyph *g = ft_load_glyph_locked(face, glyph_id,
						(gunichar)codepoint, phase);
	if (g)
		g_hash_table_insert(face->glyph_id_cache, GUINT_TO_POINTER(key), g);
	g_mutex_unlock(&face->lock);
	return g;
}

gboolean dtk_font_freetype_get_kerning(DtkFontFace *face, gunichar left,
				       gunichar right, gint *out_26_6)
{
	if (out_26_6)
		*out_26_6 = 0;
	if (!face || face->kind != DTK_FONT_FACE_FREETYPE || !face->ft_face)
		return FALSE;
	FT_Face ft = (FT_Face)face->ft_face;
	if (!FT_HAS_KERNING(ft))
		return FALSE;
	g_mutex_lock(&face->lock);
	FT_UInt l = FT_Get_Char_Index(ft, left);
	FT_UInt r = FT_Get_Char_Index(ft, right);
	FT_Vector delta;
	gboolean ok = FALSE;
	if (l && r && FT_Get_Kerning(ft, l, r, FT_KERNING_UNFITTED, &delta) == 0) {
		if (out_26_6)
			*out_26_6 = (gint)delta.x;
		ok = TRUE;
	}
	g_mutex_unlock(&face->lock);
	return ok;
}

gboolean dtk_font_freetype_has_glyph(DtkFontFace *face, gunichar codepoint)
{
	if (!face || face->kind != DTK_FONT_FACE_FREETYPE)
		return FALSE;
	FT_Face ft = (FT_Face)face->ft_face;
	if (!ft)
		return FALSE;
	g_mutex_lock(&face->lock);
	gboolean ok = FT_Get_Char_Index(ft, codepoint) != 0;
	g_mutex_unlock(&face->lock);
	if (ok)
		return TRUE;
	const DtkFontFace *af = dtk_font_atlas_lookup_face(
		face->pixel_size, face->weight, face->italic, face->mono);
	return af ? dtk_font_face_has_glyph(af, codepoint) : FALSE;
}

void dtk_font_freetype_shutdown(void)
{
	g_mutex_lock(&g_ft_lock);
	clear_faces_locked();
	for (int m = 0; m < 2; m++) {
		for (int b = 0; b < 2; b++) {
			g_free(g_ft_paths[m][b]);
			g_ft_paths[m][b] = NULL;
			g_ft_indices[m][b] = 0;
		}
	}
	if (g_ft_library) {
		FT_Done_FreeType(g_ft_library);
		g_ft_library = NULL;
	}
	g_ft_library_tried = FALSE;
	g_ft_hint_override = -1;
	g_mutex_unlock(&g_ft_lock);
}
