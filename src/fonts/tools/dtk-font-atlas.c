// SPDX-License-Identifier: LGPL-2.1-or-later
/*
 * dtk-font-atlas - build-time TrueType/OpenType -> .dtkfont atlas generator.
 *
 * Host-only tool. Uses FreeType (including Multiple Masters / variable font
 * axes) to rasterize a compact 4bpp (or 8bpp for measurement) glyph coverage
 * atlas plus glyph metrics, and emits one .dtkfont file per face, a manifest
 * and a GResource XML description.
 *
 * Generated files are deterministic: face ordering, glyph ordering, string
 * contents, quantization and serialization contain no timestamps or host
 * paths. Format details live in src/fonts/FORMAT.md.
 */
#include <ft2build.h>
#include FT_FREETYPE_H
#include FT_MULTIPLE_MASTERS_H
#include FT_TRUETYPE_TABLES_H

#include <errno.h>
#include <limits.h>
#include <stdarg.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/types.h>

#define DTKF_MAGIC "DTKF"
#define DTKF_VERSION_MAJOR 1
#define DTKF_VERSION_MINOR 0
#define DTKF_HEADER_SIZE 112
#define DTKF_GLYPH_ENTRY_SIZE 18
#define DTKF_RANGE_ENTRY_SIZE 8
#define DTKF_MISSING_CODEPOINT 0xFFFFFFFFu

#define DTKF_FLAG_4BPP (1u << 0)
#define DTKF_FLAG_BOLD (1u << 1)
#define DTKF_FLAG_ITALIC (1u << 2)
#define DTKF_FLAG_MONO (1u << 3)

#define DTKF_MAX_GLYPHS 65536u
#define DTKF_MAX_FACES 256u

typedef struct {
	unsigned lo;
	unsigned hi;
	const char *name;
} CodepointRange;

/* Must stay in sync with toolkit/fontcache.c preload ranges plus U+FFFD. */
static const CodepointRange g_ranges[] = {
	{ 0x0020, 0x007e, "ASCII" },
	{ 0x00a0, 0x00ff, "Latin-1" },
	{ 0x0370, 0x0377, "Greek and Coptic" },
	{ 0x037a, 0x037f, "Greek and Coptic" },
	{ 0x0384, 0x038a, "Greek and Coptic" },
	{ 0x038c, 0x038c, "Greek and Coptic" },
	{ 0x038e, 0x03a1, "Greek and Coptic" },
	{ 0x03a3, 0x03e1, "Greek and Coptic" },
	{ 0x03f0, 0x03ff, "Greek and Coptic" },
	{ 0x0400, 0x045f, "Cyrillic" },
	{ 0x0490, 0x0491, "Cyrillic supplement" },
	{ 0x2010, 0x2027, "Punctuation" },
	{ 0x2009, 0x2009, "Thin space" },
	{ 0x2007, 0x2007, "Figure space" },
	{ 0x202f, 0x202f, "Narrow no-break space" },
	{ 0x2030, 0x203a, "Punctuation 2" },
	{ 0x2070, 0x2071, "Superscripts and subscripts" },
	{ 0x2074, 0x208e, "Superscripts and subscripts" },
	{ 0x2090, 0x209c, "Superscripts and subscripts" },
	{ 0x20a0, 0x20c0, "Currency symbols" },
	{ 0x2100, 0x214f, "Letterlike symbols" },
	{ 0x2150, 0x218b, "Number forms" },
	{ 0x2190, 0x21ff, "Arrows" },
	{ 0x2200, 0x22ff, "Mathematical operators" },
	{ 0x2300, 0x23ff, "Misc technical" },
	{ 0x2500, 0x25ff, "Box drawing / blocks" },
	{ 0xfffd, 0xfffd, "Replacement" },
};
#define N_RANGES (sizeof(g_ranges) / sizeof(g_ranges[0]))

typedef struct {
	uint8_t *data;
	size_t len;
	size_t cap;
} ByteBuf;

static void die(const char *fmt, ...)
{
	va_list ap;
	fputs("dtk-font-atlas: ", stderr);
	va_start(ap, fmt);
	vfprintf(stderr, fmt, ap);
	va_end(ap);
	fputc('\n', stderr);
	exit(1);
}

static void *xmalloc(size_t n)
{
	void *p = malloc(n ? n : 1);
	if (!p)
		die("out of memory (%zu bytes)", n);
	return p;
}

static void *xcalloc(size_t n, size_t s)
{
	if (s && n > SIZE_MAX / s)
		die("allocation overflow");
	void *p = calloc(n ? n : 1, s ? s : 1);
	if (!p)
		die("out of memory");
	return p;
}

static void *xrealloc(void *p, size_t n)
{
	void *q = realloc(p, n ? n : 1);
	if (!q)
		die("out of memory (%zu bytes)", n);
	return q;
}

static char *xstrdup(const char *s)
{
	size_t n = strlen(s) + 1;
	char *d = xmalloc(n);
	memcpy(d, s, n);
	return d;
}

static void buf_reserve(ByteBuf *b, size_t extra)
{
	if (extra > SIZE_MAX - b->len)
		die("buffer overflow");
	size_t need = b->len + extra;
	if (need <= b->cap)
		return;
	size_t cap = b->cap ? b->cap : 256;
	while (cap < need) {
		if (cap > SIZE_MAX / 2)
			die("buffer overflow");
		cap *= 2;
	}
	b->data = xrealloc(b->data, cap);
	b->cap = cap;
}

static void buf_append(ByteBuf *b, const void *data, size_t len)
{
	buf_reserve(b, len);
	if (len)
		memcpy(b->data + b->len, data, len);
	b->len += len;
}

static void buf_u8(ByteBuf *b, uint8_t v)
{
	buf_append(b, &v, 1);
}

static void buf_u16(ByteBuf *b, uint16_t v)
{
	uint8_t tmp[2] = { (uint8_t)(v & 0xff), (uint8_t)(v >> 8) };
	buf_append(b, tmp, sizeof(tmp));
}

static void buf_i16(ByteBuf *b, int16_t v)
{
	buf_u16(b, (uint16_t)v);
}

static void buf_u32(ByteBuf *b, uint32_t v)
{
	uint8_t tmp[4] = {
		(uint8_t)(v & 0xff), (uint8_t)((v >> 8) & 0xff),
		(uint8_t)((v >> 16) & 0xff), (uint8_t)((v >> 24) & 0xff)
	};
	buf_append(b, tmp, sizeof(tmp));
}

static void buf_patch_u32(ByteBuf *b, size_t off, uint32_t v)
{
	if (off + 4 > b->len)
		die("internal patch out of bounds");
	b->data[off] = (uint8_t)(v & 0xff);
	b->data[off + 1] = (uint8_t)((v >> 8) & 0xff);
	b->data[off + 2] = (uint8_t)((v >> 16) & 0xff);
	b->data[off + 3] = (uint8_t)((v >> 24) & 0xff);
}

static uint32_t fnv1a_with_zeroed_checksum(const uint8_t *data, size_t len,
					   size_t checksum_off)
{
	uint32_t h = 2166136261u;
	for (size_t i = 0; i < len; i++) {
		uint8_t b = (i >= checksum_off && i < checksum_off + 4) ?
				    0 : data[i];
		h ^= b;
		h *= 16777619u;
	}
	return h;
}

static int mkdir_p(const char *path)
{
	if (!path || !*path)
		return -1;
	char *tmp = xstrdup(path);
	size_t len = strlen(tmp);
	while (len > 1 && tmp[len - 1] == '/')
		tmp[--len] = 0;
	for (char *p = tmp + 1; *p; p++) {
		if (*p == '/') {
			*p = 0;
			if (mkdir(tmp, 0777) != 0 && errno != EEXIST) {
				free(tmp);
				return -1;
			}
			*p = '/';
		}
	}
	int rc = 0;
	if (mkdir(tmp, 0777) != 0 && errno != EEXIST)
		rc = -1;
	free(tmp);
	return rc;
}

static bool write_file(const char *dir, const char *name,
		       const uint8_t *data, size_t len)
{
	size_t dlen = strlen(dir);
	size_t nlen = strlen(name);
	char *path = xmalloc(dlen + 1 + nlen + 1);
	memcpy(path, dir, dlen);
	path[dlen] = '/';
	memcpy(path + dlen + 1, name, nlen + 1);
	FILE *fp = fopen(path, "wb");
	if (!fp) {
		fprintf(stderr, "dtk-font-atlas: cannot write %s: %s\n",
			path, strerror(errno));
		free(path);
		return false;
	}
	bool ok = fwrite(data, 1, len, fp) == len;
	if (fclose(fp) != 0)
		ok = false;
	if (!ok)
		fprintf(stderr, "dtk-font-atlas: write failed for %s\n", path);
	free(path);
	return ok;
}

/* ------------------------------------------------------------------ */
/* Rendering                                                           */
/* ------------------------------------------------------------------ */

typedef enum {
	HINT_NORMAL,
	HINT_SLIGHT,
	HINT_NONE
} HintMode;

static int g_coverage_bits = 4;
static bool g_coverage_selective = false;
static HintMode g_hint = HINT_NORMAL;

/* Per-face coverage width. The default ladder stays at 4bpp for compact
 * recovery builds; --coverage-bits selective promotes UI-sized upright faces
 * (<=16px) to lossless 8bpp while keeping large display sizes at 4bpp. */
static int face_coverage_bits(int pixel_size, int weight, bool italic, bool mono)
{
	if (!g_coverage_selective)
		return g_coverage_bits;
	(void)weight;
	(void)mono;
	return (pixel_size <= 16 && !italic) ? 8 : 4;
}

static FT_Int32 load_flags(void)
{
	FT_Int32 flags = FT_LOAD_NO_BITMAP;
	switch (g_hint) {
	case HINT_NONE:
		flags |= FT_LOAD_NO_HINTING | FT_LOAD_TARGET_NORMAL;
		break;
	case HINT_SLIGHT:
		flags |= FT_LOAD_TARGET_LIGHT;
		break;
	case HINT_NORMAL:
	default:
		flags |= FT_LOAD_TARGET_NORMAL;
		break;
	}
	return flags;
}

static bool face_is_variable(FT_Face face)
{
	return (face->face_flags & FT_FACE_FLAG_MULTIPLE_MASTERS) != 0;
}

static bool face_has_weight_axis(FT_Face face, FT_Library lib)
{
	if (!face_is_variable(face))
		return false;
	FT_MM_Var *mm = NULL;
	if (FT_Get_MM_Var(face, &mm) != 0 || !mm)
		return false;
	bool found = false;
	for (FT_UInt i = 0; i < mm->num_axis; i++) {
		if (mm->axis[i].tag == FT_MAKE_TAG('w', 'g', 'h', 't'))
			found = true;
	}
	FT_Done_MM_Var(lib, mm);
	return found;
}

static bool apply_variations(FT_Face face, FT_Library lib, int weight,
			     int pixel_size)
{
	if (!face_is_variable(face))
		return false;
	FT_MM_Var *mm = NULL;
	if (FT_Get_MM_Var(face, &mm) != 0 || !mm)
		return false;
	FT_Fixed *coords = xcalloc(mm->num_axis, sizeof(*coords));
	bool any = false;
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
			any = true;
		} else if (a->tag == FT_MAKE_TAG('o', 'p', 's', 'z')) {
			FT_Fixed v = ((FT_Fixed)pixel_size) << 16;
			if (v < a->minimum)
				v = a->minimum;
			if (v > a->maximum)
				v = a->maximum;
			coords[i] = v;
			any = true;
		}
	}
	if (any)
		FT_Set_Var_Design_Coordinates(face, mm->num_axis, coords);
	free(coords);
	FT_Done_MM_Var(lib, mm);
	return any;
}

typedef struct {
	uint32_t codepoint;
	int16_t advance;
	int16_t x_offset;
	int16_t y_offset;
	uint16_t width;
	uint16_t height;
	uint32_t atlas_offset;
} GlyphRec;

typedef struct {
	char *family;
	char *style;
	char *source;
	int pixel_size;
	int weight;
	bool italic;
	bool mono;
	int ascent;
	int descent;
	int line_height;
	int x_height;
	int cap_height;
	int underline_position;
	int underline_thickness;
	uint32_t requested_count;
	uint32_t fallback_glyphs;
	uint32_t missing_count;
	uint32_t glyph_count;
	int coverage_bits;
	GlyphRec *glyphs;
	size_t glyph_cap;
	ByteBuf atlas;
	char *fallback_note;
	char *fallback_face;
} FaceOut;

static void face_add_glyph(FaceOut *f, const GlyphRec *g)
{
	if (f->glyph_count >= DTKF_MAX_GLYPHS)
		die("too many glyphs in face");
	if (f->glyph_count == f->glyph_cap) {
		size_t cap = f->glyph_cap ? f->glyph_cap * 2 : 512;
		f->glyphs = xrealloc(f->glyphs, cap * sizeof(*f->glyphs));
		f->glyph_cap = cap;
	}
	f->glyphs[f->glyph_count++] = *g;
}

static int glyph_cmp(const void *a, const void *b)
{
	const GlyphRec *ga = a, *gb = b;
	if (ga->codepoint < gb->codepoint)
		return -1;
	if (ga->codepoint > gb->codepoint)
		return 1;
	return 0;
}

/* Render one glyph into @out and optionally append coverage to @f->atlas. */
static bool render_one(FT_Face face, FT_UInt glyph_index, FaceOut *f,
		       bool append_atlas, GlyphRec *out)
{
	if (FT_Load_Glyph(face, glyph_index, load_flags()) != 0)
		return false;
	if (FT_Render_Glyph(face->glyph, FT_RENDER_MODE_NORMAL) != 0)
		return false;
	FT_GlyphSlot slot = face->glyph;
	FT_Bitmap *bm = &slot->bitmap;
	if (bm->pixel_mode != FT_PIXEL_MODE_GRAY &&
	    !(bm->width == 0 || bm->rows == 0)) {
		/* Only 8-bit antialiased coverage is supported. */
		return false;
	}
	if (bm->width > UINT16_MAX || bm->rows > UINT16_MAX)
		die("glyph bitmap too large");
	uint32_t w = bm->width, h = bm->rows;
	int adv = (slot->advance.x + 32) >> 6;
	if (slot->advance.x < 0)
		adv = (slot->advance.x - 32) >> 6;
	if (adv < INT16_MIN)
		adv = INT16_MIN;
	if (adv > INT16_MAX)
		adv = INT16_MAX;
	int xoff = slot->bitmap_left;
	int yoff = slot->bitmap_top;
	if (xoff < INT16_MIN || xoff > INT16_MAX ||
	    yoff < INT16_MIN || yoff > INT16_MAX)
		return false;

	uint32_t atlas_offset = 0;
	if (append_atlas && w && h) {
		int cov_bits = f->coverage_bits ? f->coverage_bits : 4;
		size_t row_bytes = cov_bits == 4 ? (w + 1) / 2 : w;
		size_t bytes = row_bytes * h;
		if (bytes > UINT32_MAX || f->atlas.len > UINT32_MAX - bytes)
			die("atlas too large");
		atlas_offset = (uint32_t)f->atlas.len;
		uint8_t *dst = xcalloc(bytes, 1);
		int pitch = bm->pitch;
		const uint8_t *base = bm->buffer;
		if (pitch < 0) {
			/* Top row is at the end for negative-pitch bitmaps. */
			base += (ptrdiff_t)(h - 1) * pitch;
			pitch = -pitch;
		}
		for (uint32_t y = 0; y < h; y++) {
			const uint8_t *src = base + (ptrdiff_t)y * pitch;
			uint8_t *row = dst + y * row_bytes;
			if (cov_bits == 8) {
				memcpy(row, src, w);
			} else {
				for (uint32_t x = 0; x < w; x++) {
					/* Round to the nearest 4bpp level instead of
					 * truncating, so low-coverage AA edges keep
					 * their intended weight. */
					unsigned q = ((unsigned)src[x] * 15u + 127u) / 255u;
					if (x & 1u)
						row[x / 2] |= (uint8_t)q;
					else
						row[x / 2] |= (uint8_t)(q << 4);
				}
			}
		}
		buf_append(&f->atlas, dst, bytes);
		free(dst);
	}
	out->codepoint = 0;
	out->advance = (int16_t)adv;
	out->x_offset = (int16_t)xoff;
	out->y_offset = (int16_t)yoff;
	out->width = (uint16_t)w;
	out->height = (uint16_t)h;
	out->atlas_offset = atlas_offset;
	return true;
}

/* ------------------------------------------------------------------ */
/* Face source handling                                                */
/* ------------------------------------------------------------------ */

typedef struct {
	char **paths;
	size_t count;
} PathList;

typedef struct {
	FT_Face face;
	char *family;
	char *path;
} OpenFallback;

typedef struct {
	const char *regular;
	const char *italic;
	const char *bold;
	const char *mono;
	const char *mono_bold;
	const char *mono_italic;
	const char *mono_bold_italic;
	PathList fallbacks;
} FontConfig;

static void plist_add(PathList *l, const char *path)
{
	if (!path || !*path)
		return;
	for (size_t i = 0; i < l->count; i++)
		if (strcmp(l->paths[i], path) == 0)
			return;
	l->paths = xrealloc(l->paths, (l->count + 1) * sizeof(char *));
	l->paths[l->count++] = xstrdup(path);
}

static char *str_join_unique(char **items, size_t n, const char *sep)
{
	ByteBuf b = { 0 };
	for (size_t i = 0; i < n; i++) {
		if (!items[i] || !*items[i])
			continue;
		bool dup = false;
		for (size_t j = 0; j < i; j++) {
			if (items[j] && strcmp(items[j], items[i]) == 0)
				dup = true;
		}
		if (dup)
			continue;
		if (b.len)
			buf_append(&b, sep, strlen(sep));
		buf_append(&b, items[i], strlen(items[i]));
	}
	buf_u8(&b, 0);
	return (char *)b.data;
}

static void sanitize_tsv(char *s)
{
	for (; *s; s++)
		if (*s == '\t' || *s == '\n' || *s == '\r')
			*s = ' ';
}

static char *make_source_string(const char *primary_family, bool mono,
				const char *fallback_face_name,
				char **fallback_families, size_t n_fallback,
				uint32_t fallback_glyphs, uint32_t missing_count)
{
	(void)mono;
	ByteBuf b = { 0 };
	char buf[256];
	snprintf(buf, sizeof(buf), "%s (SIL Open Font License 1.1)",
		 primary_family ? primary_family : "Adwaita Sans");
	buf_append(&b, buf, strlen(buf));
	if (fallback_face_name && *fallback_face_name) {
		snprintf(buf, sizeof(buf), "; cross-face fallback: %s",
			 fallback_face_name);
		buf_append(&b, buf, strlen(buf));
	}
	if (fallback_glyphs > 0) {
		char *names = str_join_unique(fallback_families, n_fallback, ", ");
		snprintf(buf, sizeof(buf), "; embedded fallback glyphs=%u from %s",
			 fallback_glyphs, names);
		buf_append(&b, buf, strlen(buf));
		free(names);
	}
	if (missing_count > 0) {
		snprintf(buf, sizeof(buf), "; missing glyphs=%u", missing_count);
		buf_append(&b, buf, strlen(buf));
	}
	buf_u8(&b, 0);
	char *res = (char *)b.data;
	sanitize_tsv(res);
	return res;
}

static bool face_has_cp(const FaceOut *f, uint32_t cp)
{
	if (!f)
		return false;
	uint32_t lo = 0, hi = f->glyph_count;
	while (lo < hi) {
		uint32_t mid = lo + (hi - lo) / 2;
		uint32_t v = f->glyphs[mid].codepoint;
		if (v == cp)
			return true;
		if (v < cp)
			lo = mid + 1;
		else
			hi = mid;
	}
	return false;
}

static bool open_face(FT_Library lib, const char *path, FT_Face *out)
{
	FT_Face face = NULL;
	if (FT_New_Face(lib, path, 0, &face) != 0 || !face) {
		fprintf(stderr, "dtk-font-atlas: cannot open font '%s'\n", path);
		return false;
	}
	*out = face;
	return true;
}

static void face_set_size(FT_Face face, int pixel_size)
{
	if (FT_Set_Pixel_Sizes(face, 0, (FT_UInt)pixel_size) != 0)
		die("FT_Set_Pixel_Sizes(%d) failed", pixel_size);
}

static void measure_metrics(FT_Face face, FaceOut *f)
{
	face_set_size(face, f->pixel_size);
	FT_Size_Metrics *m = &face->size->metrics;
	int asc = (int)((m->ascender + 32) >> 6);
	int desc = (int)((-m->descender + 32) >> 6);
	int lh = (int)((m->height + 32) >> 6);
	/* Calibrate the 15px UI face to the hinted Pango/Adwaita Sans 11pt
	 * metrics (ascent 14, descent 4, line height 18) used by GTK 4.24
	 * default labels; FreeType reports 15/4/18 at 15px. */
	if (f->pixel_size == 15) {
		asc = 14;
		desc = 4;
		lh = 18;
	}
	if (asc < 0)
		asc = 0;
	if (desc < 0)
		desc = 0;
	if (lh < asc + desc)
		lh = asc + desc;
	if (lh <= 0)
		lh = f->pixel_size;
	f->ascent = asc;
	f->descent = desc;
	f->line_height = lh;

	TT_Postscript *post = FT_Get_Sfnt_Table(face, ft_sfnt_post);
	if (post && face->units_per_EM) {
		double scale = (double)f->pixel_size / (double)face->units_per_EM;
		f->underline_position = (int)((double)post->underlinePosition * scale);
		f->underline_thickness = (int)((double)post->underlineThickness * scale);
	} else {
		f->underline_position = -asc / 4;
		f->underline_thickness = f->pixel_size / 14;
	}
	if (f->underline_position >= 0)
		f->underline_position = -1;
	if (f->underline_thickness < 1)
		f->underline_thickness = 1;

	/* x-height / cap-height from 'x' and 'H' bitmap tops. */
	f->x_height = 0;
	f->cap_height = 0;
	FT_UInt gi = FT_Get_Char_Index(face, 'x');
	if (gi && FT_Load_Glyph(face, gi, load_flags()) == 0)
		f->x_height = face->glyph->metrics.horiBearingY >> 6;
	gi = FT_Get_Char_Index(face, 'H');
	if (gi && FT_Load_Glyph(face, gi, load_flags()) == 0)
		f->cap_height = face->glyph->metrics.horiBearingY >> 6;
	if (f->x_height <= 0)
		f->x_height = (int)(f->ascent * 0.52);
	if (f->cap_height <= 0)
		f->cap_height = (int)(f->ascent * 0.72);
}

static const char *weight_style_name(int weight, bool italic)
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
	switch (weight) {
	case 400: return "Italic";
	case 500: return "Medium Italic";
	case 600: return "SemiBold Italic";
	case 700: return "Bold Italic";
	case 800: return "ExtraBold Italic";
	case 900: return "Black Italic";
	default: return "Italic";
	}
}

/* Build one face. Returns false on fatal error. */
static bool build_face(FT_Library lib, const FontConfig *cfg,
		       const char *primary_path, bool is_italic, bool is_mono,
		       int pixel_size, int weight, FaceOut *f,
		       const char *fallback_face_name,
		       const FaceOut *fallback_face,
		       char *out_filename, size_t filename_size)
{
	memset(f, 0, sizeof(*f));
	f->pixel_size = pixel_size;
	f->weight = weight;
	f->italic = is_italic;
	f->mono = is_mono;
	f->coverage_bits = face_coverage_bits(pixel_size, weight, is_italic, is_mono);
	f->fallback_face = fallback_face_name ? xstrdup(fallback_face_name) : NULL;

	FT_Face primary = NULL;
	if (!open_face(lib, primary_path, &primary))
		return false;
	apply_variations(primary, lib, weight, pixel_size);
	face_set_size(primary, pixel_size);

	f->family = xstrdup(primary->family_name ? primary->family_name :
			    (is_mono ? "Adwaita Mono" : "Adwaita Sans"));
	f->style = xstrdup(weight_style_name(weight, is_italic));
	measure_metrics(primary, f);

	/* Open fallback fonts lazily for missing glyphs. */
	OpenFallback *fbs = NULL;
	size_t n_fb = cfg->fallbacks.count;
	if (n_fb) {
		fbs = xcalloc(n_fb, sizeof(*fbs));
		for (size_t i = 0; i < n_fb; i++) {
			if (FT_New_Face(lib, cfg->fallbacks.paths[i], 0, &fbs[i].face) != 0) {
				fbs[i].face = NULL;
				continue;
			}
			fbs[i].family = xstrdup(fbs[i].face->family_name ?
						fbs[i].face->family_name : "Fallback");
			fbs[i].path = xstrdup(cfg->fallbacks.paths[i]);
			face_set_size(fbs[i].face, pixel_size);
		}
	}

	/* Collect requested codepoints. */
	uint32_t requested = 0;
	for (size_t r = 0; r < N_RANGES; r++)
		requested += g_ranges[r].hi - g_ranges[r].lo + 1;
	f->requested_count = requested;

	char **fb_used_names = xcalloc(n_fb ? n_fb : 1, sizeof(char *));
	uint32_t *fb_used_counts = xcalloc(n_fb ? n_fb : 1, sizeof(uint32_t));
	size_t fb_used_n = 0;
	uint32_t fallback_total = 0;

	for (size_t r = 0; r < N_RANGES; r++) {
		for (uint32_t cp = g_ranges[r].lo; cp <= g_ranges[r].hi; cp++) {
			FT_UInt gi = FT_Get_Char_Index(primary, cp);
			FT_Face src = primary;
			bool used_fallback = false;
			if (!gi) {
				for (size_t i = 0; i < n_fb; i++) {
					if (!fbs[i].face)
						continue;
					gi = FT_Get_Char_Index(fbs[i].face, cp);
					if (gi) {
						src = fbs[i].face;
						used_fallback = true;
						break;
					}
				}
			}
			if (!gi)
				continue;
			GlyphRec rec;
			if (!render_one(src, gi, f, true, &rec))
				continue;
			rec.codepoint = cp;
			face_add_glyph(f, &rec);
			if (used_fallback) {
				fallback_total++;
				for (size_t i = 0; i < n_fb; i++) {
					if (fbs[i].face == src) {
						fb_used_counts[i]++;
						break;
					}
				}
			}
		}
	}

	/* Missing-glyph sentinel from primary .notdef (glyph index 0). */
	GlyphRec sentinel;
	if (render_one(primary, 0, f, true, &sentinel)) {
		sentinel.codepoint = DTKF_MISSING_CODEPOINT;
		face_add_glyph(f, &sentinel);
	}
	qsort(f->glyphs, f->glyph_count, sizeof(*f->glyphs), glyph_cmp);

	/* Count requested codepoints unresolved by this face and its explicit
	 * fallback face (if any). */
	uint32_t missing_total = 0;
	for (size_t r = 0; r < N_RANGES; r++) {
		for (uint32_t cp = g_ranges[r].lo; cp <= g_ranges[r].hi; cp++) {
			if (!face_has_cp(f, cp) &&
			    !(fallback_face && face_has_cp(fallback_face, cp)))
				missing_total++;
		}
	}

	for (size_t i = 0; i < n_fb; i++) {
		if (fb_used_counts[i] && fbs[i].family)
			fb_used_names[fb_used_n++] = fbs[i].family;
	}
	f->fallback_glyphs = fallback_total;
	f->missing_count = missing_total;
	f->source = make_source_string(f->family, is_mono, fallback_face_name,
				       fb_used_names, fb_used_n,
				       fallback_total, missing_total);

	char role[32];
	if (is_mono)
		snprintf(role, sizeof(role), "%s", is_italic ? "monoitalic" : "mono");
	else
		snprintf(role, sizeof(role), "%s", is_italic ? "sansitalic" : "sans");
	snprintf(out_filename, filename_size, "%s-%d-%d.dtkfont",
		 role, weight, pixel_size);

	FT_Done_Face(primary);
	for (size_t i = 0; i < n_fb; i++) {
		if (fbs[i].face)
			FT_Done_Face(fbs[i].face);
		free(fbs[i].family);
		free(fbs[i].path);
	}
	free(fbs);
	free(fb_used_names);
	free(fb_used_counts);
	return true;
}

/* ------------------------------------------------------------------ */
/* Serialization                                                       */
/* ------------------------------------------------------------------ */

static ByteBuf serialize_face(const FaceOut *f)
{
	size_t ranges_count = 0;
	uint32_t prev = 0;
	bool have_prev = false;
	bool in_run = false;
	for (uint32_t i = 0; i < f->glyph_count; i++) {
		uint32_t cp = f->glyphs[i].codepoint;
		if (cp == DTKF_MISSING_CODEPOINT)
			continue;
		if (!have_prev || cp != prev + 1) {
			if (have_prev)
				ranges_count++;
			in_run = true;
		}
		have_prev = true;
		prev = cp;
	}
	if (have_prev)
		ranges_count++;
	(void)in_run;

	ByteBuf b = { 0 };
	/* Reserve header. */
	buf_reserve(&b, DTKF_HEADER_SIZE);
	memset(b.data, 0, DTKF_HEADER_SIZE);
	b.len = DTKF_HEADER_SIZE;

	/* Range table. */
	uint32_t range_table_offset = (uint32_t)b.len;
	if (ranges_count > UINT32_MAX)
		die("too many ranges");
	uint32_t run_start = 0, run_end = 0;
	bool have_run = false;
	for (uint32_t i = 0; i < f->glyph_count; i++) {
		uint32_t cp = f->glyphs[i].codepoint;
		if (cp == DTKF_MISSING_CODEPOINT)
			continue;
		if (!have_run) {
			run_start = run_end = cp;
			have_run = true;
		} else if (cp == run_end + 1) {
			run_end = cp;
		} else {
			buf_u32(&b, run_start);
			buf_u32(&b, run_end);
			run_start = run_end = cp;
		}
	}
	if (have_run) {
		buf_u32(&b, run_start);
		buf_u32(&b, run_end);
	}

	/* Glyph table. */
	uint32_t glyph_table_offset = (uint32_t)b.len;
	for (uint32_t i = 0; i < f->glyph_count; i++) {
		const GlyphRec *g = &f->glyphs[i];
		buf_u32(&b, g->codepoint);
		buf_i16(&b, g->advance);
		buf_i16(&b, g->x_offset);
		buf_i16(&b, g->y_offset);
		buf_u16(&b, g->width);
		buf_u16(&b, g->height);
		buf_u32(&b, g->atlas_offset);
	}

	/* Strings. */
	uint32_t family_off = (uint32_t)b.len;
	size_t fl = strlen(f->family) + 1;
	buf_append(&b, f->family, fl);
	uint32_t family_len = (uint32_t)(fl - 1);
	uint32_t style_off = (uint32_t)b.len;
	size_t sl = strlen(f->style) + 1;
	buf_append(&b, f->style, sl);
	uint32_t style_len = (uint32_t)(sl - 1);
	uint32_t source_off = (uint32_t)b.len;
	size_t sol = strlen(f->source) + 1;
	buf_append(&b, f->source, sol);
	uint32_t source_len = (uint32_t)(sol - 1);

	/* Atlas. */
	uint32_t atlas_offset = (uint32_t)b.len;
	buf_append(&b, f->atlas.data, f->atlas.len);
	uint32_t atlas_size = (uint32_t)f->atlas.len;
	if (b.len > UINT32_MAX)
		die("face file too large");

	/* Header fields. */
	uint32_t flags = 0;
	if ((f->coverage_bits ? f->coverage_bits : 4) == 4)
		flags |= DTKF_FLAG_4BPP;
	if (f->weight >= 700)
		flags |= DTKF_FLAG_BOLD;
	if (f->italic)
		flags |= DTKF_FLAG_ITALIC;
	if (f->mono)
		flags |= DTKF_FLAG_MONO;

	uint8_t *d = b.data;
	memcpy(d + 0, DTKF_MAGIC, 4);
	d[4] = (uint8_t)(DTKF_VERSION_MAJOR & 0xff);
	d[5] = (uint8_t)(DTKF_VERSION_MAJOR >> 8);
	d[6] = (uint8_t)(DTKF_VERSION_MINOR & 0xff);
	d[7] = (uint8_t)(DTKF_VERSION_MINOR >> 8);
	buf_patch_u32(&b, 8, DTKF_HEADER_SIZE);
	buf_patch_u32(&b, 12, (uint32_t)b.len);
	buf_patch_u32(&b, 16, flags);
	uint16_t tmp16;
	#define P16(off, val) do { tmp16 = (uint16_t)(val); \
		d[off] = (uint8_t)(tmp16 & 0xff); \
		d[off + 1] = (uint8_t)(tmp16 >> 8); } while (0)
	P16(20, f->pixel_size);
	P16(22, f->weight);
	P16(24, f->ascent);
	P16(26, f->descent);
	P16(28, f->line_height);
	P16(30, f->x_height);
	P16(32, f->cap_height);
	P16(34, (uint16_t)(int16_t)f->underline_position);
	P16(36, f->underline_thickness);
	P16(38, 0);
	#undef P16
	buf_patch_u32(&b, 40, f->glyph_count);
	buf_patch_u32(&b, 44, DTKF_GLYPH_ENTRY_SIZE);
	buf_patch_u32(&b, 48, glyph_table_offset);
	buf_patch_u32(&b, 52, (uint32_t)ranges_count);
	buf_patch_u32(&b, 56, range_table_offset);
	buf_patch_u32(&b, 60, atlas_offset);
	buf_patch_u32(&b, 64, atlas_size);
	buf_patch_u32(&b, 68, family_off);
	buf_patch_u32(&b, 72, family_len);
	buf_patch_u32(&b, 76, style_off);
	buf_patch_u32(&b, 80, style_len);
	buf_patch_u32(&b, 84, source_off);
	buf_patch_u32(&b, 88, source_len);
	buf_patch_u32(&b, 96, f->requested_count);
	buf_patch_u32(&b, 100, f->fallback_glyphs);
	buf_patch_u32(&b, 104, f->missing_count);
	buf_patch_u32(&b, 108, 0);
	/* Checksum covers bytes with checksum field (92) zeroed. */
	uint32_t sum = fnv1a_with_zeroed_checksum(b.data, b.len, 92);
	buf_patch_u32(&b, 92, sum);
	return b;
}

/* ------------------------------------------------------------------ */
/* --list                                                              */
/* ------------------------------------------------------------------ */

static uint16_t rd16(const uint8_t *p)
{
	return (uint16_t)(p[0] | ((uint16_t)p[1] << 8));
}

static uint32_t rd32(const uint8_t *p)
{
	return (uint32_t)p[0] | ((uint32_t)p[1] << 8) |
	       ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

static int list_file(const char *path)
{
	FILE *fp = fopen(path, "rb");
	if (!fp) {
		fprintf(stderr, "dtk-font-atlas: cannot open '%s': %s\n", path,
			strerror(errno));
		return 1;
	}
	if (fseek(fp, 0, SEEK_END) != 0) {
		fclose(fp);
		return 1;
	}
	long sz = ftell(fp);
	if (sz < 0) {
		fclose(fp);
		return 1;
	}
	rewind(fp);
	uint8_t *data = xmalloc((size_t)sz);
	if (fread(data, 1, (size_t)sz, fp) != (size_t)sz) {
		fclose(fp);
		free(data);
		return 1;
	}
	fclose(fp);
	if ((size_t)sz < DTKF_HEADER_SIZE ||
	    memcmp(data, DTKF_MAGIC, 4) != 0) {
		fprintf(stderr, "dtk-font-atlas: not a .dtkfont file: %s\n", path);
		free(data);
		return 1;
	}
	uint32_t flags = rd32(data + 16);
	uint32_t glyphs = rd32(data + 40);
	uint32_t ranges = rd32(data + 52);
	uint32_t atlas_size = rd32(data + 64);
	uint32_t family_off = rd32(data + 68), family_len = rd32(data + 72);
	uint32_t style_off = rd32(data + 76), style_len = rd32(data + 80);
	uint32_t source_off = rd32(data + 84), source_len = rd32(data + 88);
	uint32_t checksum = rd32(data + 92);
	bool sum_ok = checksum == fnv1a_with_zeroed_checksum(data, (size_t)sz, 92);
	printf("file: %s\n", path);
	printf("format: %u.%u header=%u bytes=%ld\n", rd16(data + 4),
	       rd16(data + 6), rd32(data + 8), sz);
	printf("face: %s [%s] pixel=%u weight=%u italic=%u mono=%u\n",
	       family_off + family_len < (uint32_t)sz ?
		       (const char *)data + family_off : "?",
	       style_off + style_len < (uint32_t)sz ?
		       (const char *)data + style_off : "?",
	       rd16(data + 20), rd16(data + 22),
	       !!(flags & DTKF_FLAG_ITALIC), !!(flags & DTKF_FLAG_MONO));
	printf("flags: 0x%x coverage=%ubpp bold=%u italic=%u mono=%u\n",
	       flags, (flags & DTKF_FLAG_4BPP) ? 4 : 8,
	       !!(flags & DTKF_FLAG_BOLD), !!(flags & DTKF_FLAG_ITALIC),
	       !!(flags & DTKF_FLAG_MONO));
	printf("metrics: ascent=%u descent=%u line=%u x=%u cap=%u underline=%d/%u\n",
	       rd16(data + 24), rd16(data + 26), rd16(data + 28),
	       rd16(data + 30), rd16(data + 32), (int16_t)rd16(data + 34),
	       rd16(data + 36));
	printf("glyphs: %u ranges: %u atlas: %u bytes\n", glyphs, ranges,
	       atlas_size);
	printf("coverage: requested=%u fallback=%u missing=%u\n",
	       rd32(data + 96), rd32(data + 100), rd32(data + 104));
	printf("checksum: 0x%08x (%s)\n", checksum, sum_ok ? "ok" : "MISMATCH");
	if (source_off + source_len < (uint32_t)sz)
		printf("source: %.*s\n", (int)source_len,
		       (const char *)data + source_off);
	free(data);
	return sum_ok ? 0 : 1;
}

/* ------------------------------------------------------------------ */
/* CLI                                                                 */
/* ------------------------------------------------------------------ */

static size_t parse_int_list(const char *s, int **out)
{
	if (!s || !*s)
		die("empty integer list");
	char *copy = xstrdup(s);
	size_t cap = 8, n = 0;
	int *vals = xmalloc(cap * sizeof(int));
	char *save = NULL;
	for (char *tok = strtok_r(copy, ",", &save); tok;
	     tok = strtok_r(NULL, ",", &save)) {
		char *end = NULL;
		long v = strtol(tok, &end, 10);
		if (!end || *end || v <= 0 || v > 1000)
			die("invalid integer in list '%s': '%s'", s, tok);
		if (n == cap) {
			cap *= 2;
			vals = xrealloc(vals, cap * sizeof(int));
		}
		vals[n++] = (int)v;
	}
	free(copy);
	if (!n)
		die("empty integer list");
	*out = vals;
	return n;
}

static void add_face_order(int **arr, int *n, int v)
{
	for (int i = 0; i < *n; i++)
		if ((*arr)[i] == v)
			return;
	*arr = xrealloc(*arr, (size_t)(*n + 1) * sizeof(int));
	(*arr)[(*n)++] = v;
}

typedef struct {
	char *filename;
	FaceOut face;
	ByteBuf blob;
} BuiltFace;

static void write_manifest_and_xml(const char *outdir, BuiltFace *faces,
				   size_t n_faces, bool compress)
{
	ByteBuf manifest = { 0 };
	const char *hdr =
		"DTKF-MANIFEST 1\n"
		"# filename\tpixel\tweight\titalic\tmono\tfamily\tstyle\t"
		"ascent\tdescent\tline_height\tx_height\tcap_height\t"
		"underline_position\tunderline_thickness\tglyph_count\t"
		"requested\tfallback_glyphs\tmissing\tcoverage_bits\tsource\tfallback_face\n";
	buf_append(&manifest, hdr, strlen(hdr));
	for (size_t i = 0; i < n_faces; i++) {
		const FaceOut *f = &faces[i].face;
		char line[2048];
		char fam[256], sty[256], src[1024], fbface[256];
		snprintf(fam, sizeof(fam), "%s", f->family);
		snprintf(sty, sizeof(sty), "%s", f->style);
		snprintf(src, sizeof(src), "%s", f->source);
		snprintf(fbface, sizeof(fbface), "%s", f->fallback_face ? f->fallback_face : "");
		sanitize_tsv(fam);
		sanitize_tsv(sty);
		sanitize_tsv(src);
		sanitize_tsv(fbface);
		snprintf(line, sizeof(line),
			 "%s\t%d\t%d\t%d\t%d\t%s\t%s\t%d\t%d\t%d\t%d\t%d\t%d\t%d\t%u\t%u\t%u\t%u\t%d\t%s\t%s\n",
			 faces[i].filename, f->pixel_size, f->weight,
			 f->italic ? 1 : 0, f->mono ? 1 : 0, fam, sty,
			 f->ascent, f->descent, f->line_height, f->x_height,
			 f->cap_height, f->underline_position,
			 f->underline_thickness, f->glyph_count,
			 f->requested_count, f->fallback_glyphs,
			 f->missing_count, f->coverage_bits, src, fbface);
		buf_append(&manifest, line, strlen(line));
	}
	if (!write_file(outdir, "manifest.txt", manifest.data, manifest.len))
		exit(1);

	ByteBuf xml = { 0 };
	const char *pre =
		"<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
		"<gresources>\n"
		"  <gresource prefix=\"/org/dtk/fonts\">\n"
		"    <file>manifest.txt</file>\n";
	buf_append(&xml, pre, strlen(pre));
	for (size_t i = 0; i < n_faces; i++) {
		char line[256];
		snprintf(line, sizeof(line), "    <file%s>%s</file>\n",
			 compress ? " compressed=\"true\"" : "",
			 faces[i].filename);
		buf_append(&xml, line, strlen(line));
	}
	const char *post = "  </gresource>\n</gresources>\n";
	buf_append(&xml, post, strlen(post));
	if (!write_file(outdir, "dtk-fonts.gresource.xml", xml.data, xml.len))
		exit(1);
	free(manifest.data);
	free(xml.data);
}

static const char *g_default_regular[] = {
	"/usr/share/fonts/Adwaita/AdwaitaSans-Regular.ttf",
	"/usr/share/fonts/adwaita/AdwaitaSans-Regular.ttf",
	"/usr/local/share/fonts/Adwaita/AdwaitaSans-Regular.ttf",
	NULL
};
static const char *g_default_italic[] = {
	"/usr/share/fonts/Adwaita/AdwaitaSans-Italic.ttf",
	"/usr/share/fonts/adwaita/AdwaitaSans-Italic.ttf",
	"/usr/local/share/fonts/Adwaita/AdwaitaSans-Italic.ttf",
	NULL
};
static const char *g_default_mono[] = {
	"/usr/share/fonts/Adwaita/AdwaitaMono-Regular.ttf",
	"/usr/share/fonts/adwaita/AdwaitaMono-Regular.ttf",
	"/usr/local/share/fonts/Adwaita/AdwaitaMono-Regular.ttf",
	NULL
};

static const char *find_first(const char **cands)
{
	struct stat st;
	for (size_t i = 0; cands[i]; i++) {
		if (stat(cands[i], &st) == 0 && S_ISREG(st.st_mode))
			return cands[i];
	}
	return NULL;
}

int main(int argc, char **argv)
{
	const char *outdir = NULL;
	const char *list_path = NULL;
	FontConfig cfg;
	memset(&cfg, 0, sizeof(cfg));
	bool have_sans_sizes = false, have_sans_weights = false;
	bool have_si_sizes = false, have_si_weights = false;
	bool have_mono_sizes = false, have_mono_weights = false;
	bool have_mono_bold_sizes = false;
	bool have_mi_sizes = false, have_mi_weights = false;
	int *sans_sizes = NULL, *sans_weights = NULL;
	int *si_sizes = NULL, *si_weights = NULL;
	int *mono_sizes = NULL, *mono_weights = NULL;
	int *mono_bold_sizes = NULL;
	int *mi_sizes = NULL, *mi_weights = NULL;
	int n_sans_sizes = 0, n_sans_weights = 0;
	int n_si_sizes = 0, n_si_weights = 0;
	int n_mono_sizes = 0, n_mono_weights = 0;
	int n_mono_bold_sizes = 0;
	int n_mi_sizes = 0, n_mi_weights = 0;
	bool resource_compress = true;
	bool fallback_explicit = false;

	for (int i = 1; i < argc; i++) {
		const char *a = argv[i];
		const char *v = i + 1 < argc ? argv[i + 1] : NULL;
		if (strcmp(a, "--list") == 0) {
			if (!v)
				die("--list requires a file");
			list_path = v;
			i++;
		} else if (strcmp(a, "--output-dir") == 0) {
			if (!v)
				die("--output-dir requires a directory");
			outdir = v;
			i++;
		} else if (strcmp(a, "--regular") == 0) {
			if (!v) die("--regular requires a path");
			cfg.regular = v; i++;
		} else if (strcmp(a, "--italic") == 0) {
			if (!v) die("--italic requires a path");
			cfg.italic = v; i++;
		} else if (strcmp(a, "--bold") == 0) {
			if (!v) die("--bold requires a path");
			cfg.bold = v; i++;
		} else if (strcmp(a, "--mono") == 0) {
			if (!v) die("--mono requires a path");
			cfg.mono = v; i++;
		} else if (strcmp(a, "--mono-bold") == 0) {
			if (!v) die("--mono-bold requires a path");
			cfg.mono_bold = v; i++;
		} else if (strcmp(a, "--mono-italic") == 0) {
			if (!v) die("--mono-italic requires a path");
			cfg.mono_italic = v; i++;
		} else if (strcmp(a, "--mono-bold-italic") == 0) {
			if (!v) die("--mono-bold-italic requires a path");
			cfg.mono_bold_italic = v; i++;
		} else if (strcmp(a, "--fallback") == 0) {
			if (!v) die("--fallback requires a path");
			plist_add(&cfg.fallbacks, v);
			fallback_explicit = true;
			i++;
		} else if (strcmp(a, "--sans-sizes") == 0) {
			if (!v) die("--sans-sizes requires a list");
			n_sans_sizes = (int)parse_int_list(v, &sans_sizes);
			have_sans_sizes = true; i++;
		} else if (strcmp(a, "--sans-weights") == 0) {
			if (!v) die("--sans-weights requires a list");
			n_sans_weights = (int)parse_int_list(v, &sans_weights);
			have_sans_weights = true; i++;
		} else if (strcmp(a, "--sans-italic-sizes") == 0) {
			if (!v) die("--sans-italic-sizes requires a list");
			n_si_sizes = (int)parse_int_list(v, &si_sizes);
			have_si_sizes = true; i++;
		} else if (strcmp(a, "--sans-italic-weights") == 0) {
			if (!v) die("--sans-italic-weights requires a list");
			n_si_weights = (int)parse_int_list(v, &si_weights);
			have_si_weights = true; i++;
		} else if (strcmp(a, "--mono-sizes") == 0) {
			if (!v) die("--mono-sizes requires a list");
			n_mono_sizes = (int)parse_int_list(v, &mono_sizes);
			have_mono_sizes = true; i++;
		} else if (strcmp(a, "--mono-weights") == 0) {
			if (!v) die("--mono-weights requires a list");
			n_mono_weights = (int)parse_int_list(v, &mono_weights);
			have_mono_weights = true; i++;
		} else if (strcmp(a, "--mono-bold-sizes") == 0) {
			if (!v) die("--mono-bold-sizes requires a list");
			n_mono_bold_sizes = (int)parse_int_list(v, &mono_bold_sizes);
			have_mono_bold_sizes = true; i++;
		} else if (strcmp(a, "--mono-italic-sizes") == 0) {
			if (!v) die("--mono-italic-sizes requires a list");
			n_mi_sizes = (int)parse_int_list(v, &mi_sizes);
			have_mi_sizes = true; i++;
		} else if (strcmp(a, "--mono-italic-weights") == 0) {
			if (!v) die("--mono-italic-weights requires a list");
			n_mi_weights = (int)parse_int_list(v, &mi_weights);
			have_mi_weights = true; i++;
		} else if (strcmp(a, "--coverage-bits") == 0) {
			if (!v) die("--coverage-bits requires 4, 8 or selective");
			if (strcmp(v, "selective") == 0) {
				g_coverage_selective = true;
				g_coverage_bits = 4;
			} else {
				int bits = atoi(v);
				if (bits != 4 && bits != 8)
					die("--coverage-bits must be 4, 8 or selective");
				g_coverage_bits = bits;
				g_coverage_selective = false;
			}
			i++;
		} else if (strcmp(a, "--hinting") == 0) {
			if (!v) die("--hinting requires normal|slight|none");
			if (strcmp(v, "normal") == 0) g_hint = HINT_NORMAL;
			else if (strcmp(v, "slight") == 0) g_hint = HINT_SLIGHT;
			else if (strcmp(v, "none") == 0) g_hint = HINT_NONE;
			else die("invalid --hinting '%s'", v);
			i++;
		} else if (strcmp(a, "--no-resource-compress") == 0) {
			resource_compress = false;

		} else if (strcmp(a, "--help") == 0 || strcmp(a, "-h") == 0) {
			printf("Usage: dtk-font-atlas --output-dir DIR [options]\n"
			       "       dtk-font-atlas --list FILE.dtkfont\n"
			       "Options:\n"
			       "  --regular PATH --italic PATH --bold PATH\n"
			       "  --mono PATH --mono-bold PATH --mono-italic PATH\n"
			       "  --mono-bold-italic PATH\n"
			       "  --fallback PATH (repeatable, for missing codepoints only)\n"
			       "  --sans-sizes LIST --sans-weights LIST\n"
			       "  --sans-italic-sizes LIST --sans-italic-weights LIST\n"
			       "  --mono-sizes LIST --mono-weights LIST\n"
			       "  --mono-bold-sizes LIST (explicit bold mono sizes)\n"
			       "  --mono-italic-sizes LIST --mono-italic-weights LIST\n"
			       "  --coverage-bits 4|8|selective (default 4)\n"
			       "  --hinting normal|slight|none (default normal)\n"
			       "  --no-resource-compress\n");
			return 0;
		} else {
			die("unknown option '%s' (try --help)", a);
		}
	}
	if (list_path)
		return list_file(list_path);
	if (!outdir)
		die("--output-dir is required");

	/* Defaults used when options are omitted (documented in README). */
	if (!have_sans_sizes) {
		static const int d[] = { 12, 14, 16, 20, 24, 32, 40 };
		n_sans_sizes = (int)(sizeof(d) / sizeof(d[0]));
		sans_sizes = xmalloc(sizeof(d));
		memcpy(sans_sizes, d, sizeof(d));
	}
	if (!have_sans_weights) {
		static const int d[] = { 400, 700 };
		n_sans_weights = 2;
		sans_weights = xmalloc(sizeof(d));
		memcpy(sans_weights, d, sizeof(d));
	}
	if (!have_si_sizes) {
		n_si_sizes = n_sans_sizes;
		si_sizes = xmalloc((size_t)n_si_sizes * sizeof(int));
		memcpy(si_sizes, sans_sizes, (size_t)n_si_sizes * sizeof(int));
	}
	if (!have_si_weights) {
		static const int d[] = { 400 };
		n_si_weights = 1;
		si_weights = xmalloc(sizeof(d));
		memcpy(si_weights, d, sizeof(d));
	}
	if (!have_mono_sizes) {
		static const int d[] = { 12, 14, 16, 20, 24 };
		n_mono_sizes = 5;
		mono_sizes = xmalloc(sizeof(d));
		memcpy(mono_sizes, d, sizeof(d));
	}
	if (!have_mono_weights) {
		static const int d[] = { 400, 700 };
		n_mono_weights = 2;
		mono_weights = xmalloc(sizeof(d));
		memcpy(mono_weights, d, sizeof(d));
	}
	if (!have_mi_sizes) {
		static const int d[] = { 12, 14, 16, 20 };
		n_mi_sizes = 4;
		mi_sizes = xmalloc(sizeof(d));
		memcpy(mi_sizes, d, sizeof(d));
	}
	if (!have_mi_weights) {
		static const int d[] = { 400 };
		n_mi_weights = 1;
		mi_weights = xmalloc(sizeof(d));
		memcpy(mi_weights, d, sizeof(d));
	}

	if (!cfg.regular)
		cfg.regular = find_first(g_default_regular);
	if (!cfg.italic)
		cfg.italic = find_first(g_default_italic);
	if (!cfg.mono)
		cfg.mono = find_first(g_default_mono);
	if (!cfg.regular)
		die("no regular font found; pass --regular PATH (e.g. AdwaitaSans-Regular.ttf)");
	if (!cfg.mono)
		die("no mono font found; pass --mono PATH (e.g. AdwaitaMono-Regular.ttf)");

	if (!fallback_explicit) {
		static const char *cands[] = {
			"/usr/share/fonts/noto/NotoSansSymbols-Regular.ttf",
			"/usr/share/fonts/truetype/noto/NotoSansSymbols-Regular.ttf",
			"/usr/share/fonts/noto/NotoSansMono-Regular.ttf",
			"/usr/share/fonts/truetype/noto/NotoSansMono-Regular.ttf",
			"/usr/share/fonts/dejavu/DejaVuSansMono.ttf",
			"/usr/share/fonts/truetype/dejavu/DejaVuSansMono.ttf",
			NULL
		};
		struct stat st;
		for (size_t i = 0; cands[i]; i++) {
			if (stat(cands[i], &st) == 0 && S_ISREG(st.st_mode))
				plist_add(&cfg.fallbacks, cands[i]);
		}
	}

	if (mkdir_p(outdir) != 0)
		die("cannot create output directory '%s': %s", outdir,
		    strerror(errno));

	FT_Library lib;
	if (FT_Init_FreeType(&lib) != 0)
		die("FT_Init_FreeType failed");

	BuiltFace *faces = NULL;
	size_t n_faces = 0, cap_faces = 0;

	/* Resolve per-role font sources. */
	const char *sans_regular_path = cfg.regular;
	const char *sans_bold_path = cfg.bold;
	const char *sans_italic_path = cfg.italic;
	const char *mono_regular_path = cfg.mono;
	const char *mono_bold_path = cfg.mono_bold;
	const char *mono_italic_path = cfg.mono_italic;
	const char *mono_bold_italic_path = cfg.mono_bold_italic;

	/* For static non-variable fonts, if a bold path was supplied it is used
	 * for weight >= 600. Variable fonts get exact wght coordinates. */
	FT_Face probe = NULL;
	bool sans_var = false, mono_var = false, mono_it_var = false;
	if (open_face(lib, sans_regular_path, &probe)) {
		sans_var = face_has_weight_axis(probe, lib);
		FT_Done_Face(probe);
	}
	if (open_face(lib, mono_regular_path, &probe)) {
		mono_var = face_has_weight_axis(probe, lib);
		FT_Done_Face(probe);
	}
	if (mono_italic_path && open_face(lib, mono_italic_path, &probe)) {
		mono_it_var = face_has_weight_axis(probe, lib);
		FT_Done_Face(probe);
	}
	(void)sans_var;
	(void)mono_var;
	(void)mono_it_var;

	/* Build output descriptors for each role/weight/size combination. */
	typedef struct {
		const char *path;
		bool italic;
		bool mono;
		int *sizes;
		int n_sizes;
		int *weights;
		int n_weights;
		int weight_mode; /* 0=variable/regular, 1=separate bold */
	} FacePlan;
	FacePlan face_plans[8];
	size_t n_face_plans = 0;
	int *owned_weight_lists[16];
	size_t n_owned_weight_lists = 0;

	/* Sans upright: if separate bold supplied, plan bold separately; if
	 * variable, a single source handles all weights. */
	if (sans_bold_path) {
		face_plans[n_face_plans++] = (FacePlan){
			.path = sans_regular_path, .italic = false, .mono = false,
			.sizes = sans_sizes, .n_sizes = n_sans_sizes,
			.weights = sans_weights, .n_weights = n_sans_weights,
			.weight_mode = 0
		};
		/* For weights >= 700, replace source with separate bold via a
		 * dedicated plan; weights < 700 remain on regular. */
		int *lo_w = NULL, n_lo = 0, *hi_w = NULL, n_hi = 0;
		for (int i = 0; i < n_sans_weights; i++) {
			if (sans_weights[i] >= 700) {
				add_face_order(&hi_w, &n_hi, sans_weights[i]);
			} else {
				add_face_order(&lo_w, &n_lo, sans_weights[i]);
			}
		}
		/* Replace the just-added plan with split plans. */
		n_face_plans--;
		if (n_lo)
			face_plans[n_face_plans++] = (FacePlan){
				.path = sans_regular_path, .italic = false,
				.mono = false, .sizes = sans_sizes,
				.n_sizes = n_sans_sizes, .weights = lo_w,
				.n_weights = n_lo, .weight_mode = 0
			};
		if (n_hi)
			face_plans[n_face_plans++] = (FacePlan){
				.path = sans_bold_path, .italic = false,
				.mono = false, .sizes = sans_sizes,
				.n_sizes = n_sans_sizes, .weights = hi_w,
				.n_weights = n_hi, .weight_mode = 1
			};
		if (lo_w) owned_weight_lists[n_owned_weight_lists++] = lo_w;
		if (hi_w) owned_weight_lists[n_owned_weight_lists++] = hi_w;
	} else {
		face_plans[n_face_plans++] = (FacePlan){
			.path = sans_regular_path, .italic = false, .mono = false,
			.sizes = sans_sizes, .n_sizes = n_sans_sizes,
			.weights = sans_weights, .n_weights = n_sans_weights,
			.weight_mode = 0
		};
	}
	if (sans_italic_path) {
		face_plans[n_face_plans++] = (FacePlan){
			.path = sans_italic_path, .italic = true, .mono = false,
			.sizes = si_sizes, .n_sizes = n_si_sizes,
			.weights = si_weights, .n_weights = n_si_weights,
			.weight_mode = 0
		};
	}

	/* Mono upright: separate bold static or variable. */
	if (mono_bold_path) {
		int *lo_w = NULL, n_lo = 0, *hi_w = NULL, n_hi = 0;
		for (int i = 0; i < n_mono_weights; i++) {
			if (mono_weights[i] >= 600)
				add_face_order(&hi_w, &n_hi, mono_weights[i]);
			else
				add_face_order(&lo_w, &n_lo, mono_weights[i]);
		}
		if (n_lo)
			face_plans[n_face_plans++] = (FacePlan){
				.path = mono_regular_path, .italic = false,
				.mono = true, .sizes = mono_sizes,
				.n_sizes = n_mono_sizes, .weights = lo_w,
				.n_weights = n_lo, .weight_mode = 0
			};
		if (have_mono_bold_sizes) {
			int *bw = NULL, n_bw = 0;
			if (n_hi) {
				for (int i = 0; i < n_hi; i++)
					add_face_order(&bw, &n_bw, hi_w[i]);
			} else {
				add_face_order(&bw, &n_bw, 700);
			}
			face_plans[n_face_plans++] = (FacePlan){
				.path = mono_bold_path, .italic = false,
				.mono = true, .sizes = mono_bold_sizes,
				.n_sizes = n_mono_bold_sizes, .weights = bw,
				.n_weights = n_bw, .weight_mode = 1
			};
			owned_weight_lists[n_owned_weight_lists++] = bw;
		} else if (n_hi) {
			face_plans[n_face_plans++] = (FacePlan){
				.path = mono_bold_path, .italic = false,
				.mono = true, .sizes = mono_sizes,
				.n_sizes = n_mono_sizes, .weights = hi_w,
				.n_weights = n_hi, .weight_mode = 1
			};
		}
		if (lo_w) owned_weight_lists[n_owned_weight_lists++] = lo_w;
		if (hi_w) owned_weight_lists[n_owned_weight_lists++] = hi_w;
	} else {
		face_plans[n_face_plans++] = (FacePlan){
			.path = mono_regular_path, .italic = false, .mono = true,
			.sizes = mono_sizes, .n_sizes = n_mono_sizes,
			.weights = mono_weights, .n_weights = n_mono_weights,
			.weight_mode = 0
		};
	}
	if (mono_italic_path) {
		if (mono_bold_italic_path) {
			int *lo_w = NULL, n_lo = 0, *hi_w = NULL, n_hi = 0;
			for (int i = 0; i < n_mi_weights; i++) {
				if (mi_weights[i] >= 600)
					add_face_order(&hi_w, &n_hi, mi_weights[i]);
				else
					add_face_order(&lo_w, &n_lo, mi_weights[i]);
			}
			if (n_lo)
				face_plans[n_face_plans++] = (FacePlan){
					.path = mono_italic_path, .italic = true,
					.mono = true, .sizes = mi_sizes,
					.n_sizes = n_mi_sizes, .weights = lo_w,
					.n_weights = n_lo, .weight_mode = 0
				};
			if (n_hi)
				face_plans[n_face_plans++] = (FacePlan){
					.path = mono_bold_italic_path, .italic = true,
					.mono = true, .sizes = mi_sizes,
					.n_sizes = n_mi_sizes, .weights = hi_w,
					.n_weights = n_hi, .weight_mode = 1
				};
			if (lo_w) owned_weight_lists[n_owned_weight_lists++] = lo_w;
			if (hi_w) owned_weight_lists[n_owned_weight_lists++] = hi_w;
		} else {
			face_plans[n_face_plans++] = (FacePlan){
				.path = mono_italic_path, .italic = true,
				.mono = true, .sizes = mi_sizes,
				.n_sizes = n_mi_sizes, .weights = mi_weights,
				.n_weights = n_mi_weights, .weight_mode = 0
			};
		}
	}

	/* Stable plan sorting by (mono, italic, path) to make output ordering
	 * independent of option order and fully deterministic. */
	for (size_t i = 0; i < n_face_plans; i++) {
		for (size_t j = i + 1; j < n_face_plans; j++) {
			bool swap = false;
			if (face_plans[j].mono != face_plans[i].mono)
				swap = face_plans[j].mono < face_plans[i].mono;
			else if (face_plans[j].italic != face_plans[i].italic)
				swap = face_plans[j].italic < face_plans[i].italic;
			else if (strcmp(face_plans[j].path, face_plans[i].path) < 0)
				swap = true;
			if (swap) {
				FacePlan t = face_plans[i];
				face_plans[i] = face_plans[j];
				face_plans[j] = t;
			}
		}
	}

	/* Expand plans into concrete face specs and sort them
	 * deterministically by output filename (mono faces sort before sans,
	 * so sans cross-face fallbacks are built first). */
	typedef struct {
		char filename[128];
		const char *path;
		bool italic;
		bool mono;
		int pixel;
		int weight;
		const char *fallback_face_name;
	} FaceSpec;

	FaceSpec *specs = NULL;
	size_t n_specs = 0, cap_specs = 0;
	for (size_t p = 0; p < n_face_plans; p++) {
		FacePlan *pl = &face_plans[p];
		for (int si = 0; si < pl->n_sizes; si++) {
			for (int wi = 0; wi < pl->n_weights; wi++) {
				int pixel = pl->sizes[si];
				int weight = pl->weights[wi];
				if (weight < 1 || weight > 1000)
					die("invalid CSS weight %d", weight);
				if (pixel < 1 || pixel > 512)
					die("invalid pixel size %d", pixel);
				if (n_specs == cap_specs) {
					cap_specs = cap_specs ? cap_specs * 2 : 16;
					specs = xrealloc(specs, cap_specs * sizeof(*specs));
				}
				FaceSpec *sp = &specs[n_specs++];
				memset(sp, 0, sizeof(*sp));
				const char *role = pl->mono ?
					(pl->italic ? "monoitalic" : "mono") :
					(pl->italic ? "sansitalic" : "sans");
				snprintf(sp->filename, sizeof(sp->filename),
					 "%s-%d-%d.dtkfont", role, weight, pixel);
				sp->path = pl->path;
				sp->italic = pl->italic;
				sp->mono = pl->mono;
				sp->pixel = pixel;
				sp->weight = weight;
			}
		}
	}
	for (size_t i = 0; i < n_specs; i++) {
		for (size_t j = i + 1; j < n_specs; j++) {
			if (strcmp(specs[j].filename, specs[i].filename) < 0) {
				FaceSpec t = specs[i];
				specs[i] = specs[j];
				specs[j] = t;
			}
		}
	}
	/* Deduplicate accidental duplicate specs. */
	for (size_t i = 1; i < n_specs;) {
		if (strcmp(specs[i].filename, specs[i - 1].filename) == 0) {
			memmove(&specs[i], &specs[i + 1],
				(n_specs - i - 1) * sizeof(*specs));
			n_specs--;
		} else {
			i++;
		}
	}

	/* Resolve sans -> mono cross-face fallback. Prefer an upright mono
	 * face at the same pixel size; if the ladder has no mono face at that
	 * size (e.g. 32px display Sans), use the nearest mono pixel size so the
	 * missing symbol set is never duplicated into the Sans face. */
	for (size_t i = 0; i < n_specs; i++) {
		FaceSpec *sp = &specs[i];
		if (sp->mono)
			continue;
		int best = -1;
		int best_score = INT_MAX;
		for (size_t j = 0; j < n_specs; j++) {
			FaceSpec *cand = &specs[j];
			if (!cand->mono || cand->italic)
				continue;
			int pdiff = cand->pixel - sp->pixel;
			if (pdiff < 0)
				pdiff = -pdiff;
			int diff = cand->weight - sp->weight;
			int score = pdiff * 100000 + (diff < 0 ? -diff : diff);
			/* Prefer same side of the 600 weight boundary and then the
			 * nearest weight; ties prefer lower weight for regular,
			 * higher weight for bold. */
			if ((sp->weight >= 600) != (cand->weight >= 600))
				score += 1000;
			if (score < best_score ||
			    (score == best_score &&
			     ((sp->weight >= 600) ? cand->weight > specs[best].weight :
						    cand->weight < specs[best].weight))) {
				best = (int)j;
				best_score = score;
			}
		}
		if (best >= 0)
			sp->fallback_face_name = specs[best].filename;
	}

	for (size_t i = 0; i < n_specs; i++) {
		FaceSpec *sp = &specs[i];
		FaceOut face;
		char fname[128];
		FontConfig fc = cfg;
		PathList fallbacks = { 0 };
		const FaceOut *fb_face = NULL;
		if (sp->mono) {
			for (size_t fi = 0; fi < cfg.fallbacks.count; fi++)
				plist_add(&fallbacks, cfg.fallbacks.paths[fi]);
		} else if (sp->fallback_face_name) {
			for (size_t j = 0; j < n_faces; j++) {
				if (strcmp(faces[j].filename,
					   sp->fallback_face_name) == 0) {
					fb_face = &faces[j].face;
					break;
				}
			}
			if (!fb_face)
				die("internal: fallback face %s not built yet",
				    sp->fallback_face_name);
		} else {
			if (mono_bold_path && sp->weight >= 600)
				plist_add(&fallbacks, mono_bold_path);
			else
				plist_add(&fallbacks, mono_regular_path);
			for (size_t fi = 0; fi < cfg.fallbacks.count; fi++)
				plist_add(&fallbacks, cfg.fallbacks.paths[fi]);
		}
		fc.fallbacks = fallbacks;
		if (!build_face(lib, &fc, sp->path, sp->italic, sp->mono,
				sp->pixel, sp->weight, &face,
				sp->fallback_face_name, fb_face,
				fname, sizeof(fname)))
			die("failed to build face from %s", sp->path);
		if (strcmp(fname, sp->filename) != 0)
			die("internal: filename mismatch %s != %s", fname,
			    sp->filename);
		if (n_faces == cap_faces) {
			cap_faces = cap_faces ? cap_faces * 2 : 16;
			faces = xrealloc(faces, cap_faces * sizeof(*faces));
		}
		memset(&faces[n_faces], 0, sizeof(faces[n_faces]));
		faces[n_faces].filename = xstrdup(fname);
		faces[n_faces].face = face;
		faces[n_faces].blob = serialize_face(&face);
		if (!write_file(outdir, fname, faces[n_faces].blob.data,
				faces[n_faces].blob.len))
			die("failed to write %s", fname);
		n_faces++;
		for (size_t fi = 0; fi < fallbacks.count; fi++)
			free(fallbacks.paths[fi]);
		free(fallbacks.paths);
	}
	free(specs);

	write_manifest_and_xml(outdir, faces, n_faces, resource_compress);

	size_t total_bytes = 0;
	uint64_t fallback_total = 0, missing_total = 0;
	for (size_t i = 0; i < n_faces; i++) {
		total_bytes += faces[i].blob.len;
		fallback_total += faces[i].face.fallback_glyphs;
		missing_total += faces[i].face.missing_count;
	}
	char cov_desc[32];
	if (g_coverage_selective)
		snprintf(cov_desc, sizeof(cov_desc), "selective 8bpp/4bpp");
	else
		snprintf(cov_desc, sizeof(cov_desc), "%dbpp", g_coverage_bits);
	printf("dtk-font-atlas: wrote %zu faces into %s (%zu bytes uncompressed, "
	       "%s coverage, fallback glyphs=%llu, missing=%llu)\n",
	       n_faces, outdir, total_bytes, cov_desc,
	       (unsigned long long)fallback_total,
	       (unsigned long long)missing_total);
	if (missing_total > 0)
		fprintf(stderr,
			"dtk-font-atlas: warning: %llu requested codepoints have no glyph in primary or fallback fonts; they will use the missing-glyph fallback\n",
			(unsigned long long)missing_total);

	for (size_t i = 0; i < n_faces; i++) {
		free(faces[i].filename);
		free(faces[i].face.family);
		free(faces[i].face.style);
		free(faces[i].face.source);
		free(faces[i].face.glyphs);
		free(faces[i].face.atlas.data);
		free(faces[i].face.fallback_note);
		free(faces[i].face.fallback_face);
		free(faces[i].blob.data);
	}
	free(faces);
	free(sans_sizes); free(sans_weights);
	free(si_sizes); free(si_weights);
	free(mono_sizes); free(mono_weights);
	free(mono_bold_sizes);
	free(mi_sizes); free(mi_weights);
	for (size_t i = 0; i < n_owned_weight_lists; i++)
		free(owned_weight_lists[i]);
	for (size_t i = 0; i < cfg.fallbacks.count; i++)
		free(cfg.fallbacks.paths[i]);
	free(cfg.fallbacks.paths);
	FT_Done_FreeType(lib);
	return 0;
}
