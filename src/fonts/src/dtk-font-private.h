/* SPDX-License-Identifier: LGPL-2.1-or-later */
#ifndef DTK_FONT_PRIVATE_H
#define DTK_FONT_PRIVATE_H

#include "dtk-font.h"
#include <gio/gio.h>

G_BEGIN_DECLS

#define DTK_FONT_RESOURCE_PREFIX "/org/dtk/fonts"
#define DTK_FONT_MISSING_CODEPOINT 0xFFFFFFFFu
#define DTK_FONT_HEADER_SIZE 112u
#define DTK_FONT_GLYPH_ENTRY_MIN_SIZE 18u
#define DTK_FONT_RANGE_ENTRY_SIZE 8u

#define DTK_FONT_FLAG_4BPP   (1u << 0)
#define DTK_FONT_FLAG_BOLD   (1u << 1)
#define DTK_FONT_FLAG_ITALIC (1u << 2)
#define DTK_FONT_FLAG_MONO   (1u << 3)

#define DTK_FONT_MAX_GLYPHS 65536u
#define DTK_FONT_MAX_RANGES 65536u
#define DTK_FONT_MAX_FACES 256u

typedef enum {
	DTK_FONT_FACE_ATLAS = 0,
	DTK_FONT_FACE_FREETYPE = 1
} DtkFontFaceKind;

/* Parsed/validated view into a .dtkfont blob. Pointers borrow @data. */
typedef struct _DtkFontBlob {
	const guint8 *data;
	gsize len;
	guint32 flags;
	guint16 pixel_size;
	guint16 weight;
	guint16 ascent;
	guint16 descent;
	guint16 line_height;
	guint16 x_height;
	guint16 cap_height;
	gint16 underline_position;
	guint16 underline_thickness;
	guint32 glyph_count;
	guint32 glyph_entry_size;
	const guint8 *glyph_table;
	guint32 range_count;
	const guint8 *range_table;
	const guint8 *atlas;
	guint32 atlas_size;
	const char *family;
	guint32 family_len;
	const char *style;
	guint32 style_len;
	const char *source;
	guint32 source_len;
	guint32 requested_count;
	guint32 fallback_glyph_count;
	guint32 missing_count;
	guint32 checksum;
} DtkFontBlob;

typedef struct _DtkFontEntry DtkFontEntry;

struct _DtkFontFace {
	DtkFontFaceKind kind;
	/* Synthetic-italic alias wrapper: delegates everything to @owner. */
	DtkFontFace *owner;
	gboolean synthetic_italic;
	/* Embedded atlas metadata (also populated from manifest for lazy load). */
	DtkFontEntry *entry;
	char *filename;
	char *resource_path;
	char *family;
	char *style;
	char *source;
	char *fallback_name;
	DtkFontFace *fallback_face;
	gint pixel_size;
	gint weight;
	gboolean italic;
	gboolean mono;
	gint ascent;
	gint descent;
	gint line_height;
	gint x_height;
	gint cap_height;
	gint underline_position;
	gint underline_thickness;
	guint glyph_count;
	guint requested_count;
	guint embedded_fallback_glyphs;
	guint missing_count;
	guint coverage_bits;

	/* Lazy .dtkfont payload. */
	GMutex lock;
	guint data_state; /* 0=not loaded, 1=valid, 2=invalid */
	GBytes *blob_bytes;
	DtkFontBlob blob;
	GHashTable *glyph_cache; /* GUINT_TO_POINTER(cp) -> DtkFontGlyph* */
	DtkFontFace *synthetic_alias;

	/* FreeType-specific state (opaque here; used only by dtk-font-freetype.c). */
	gpointer ft_face;
	gpointer ft_slot_user;
	gint ft_load_flags;
	gint ft_hint_mode;
	gboolean ft_hint_integer_metrics;
	GHashTable *glyph_id_cache; /* (glyph_id << 2 | phase) -> DtkFontGlyph* */
	gpointer hb_font; /* optional hb_font_t for this FreeType face */
	char *ft_lookup_family; /* family key for family-cached FT faces */
};

struct _DtkFontEntry {
	char *filename;
	char *resource_path;
	char *family;
	char *style;
	char *source;
	char *fallback_name;
	gint pixel_size;
	gint weight;
	gboolean italic;
	gboolean mono;
	gint ascent;
	gint descent;
	gint line_height;
	gint x_height;
	gint cap_height;
	gint underline_position;
	gint underline_thickness;
	guint glyph_count;
	guint requested_count;
	guint embedded_fallback_glyphs;
	guint missing_count;
	guint coverage_bits;
	DtkFontFace *face;
};

/* Shared internal helpers. */
gboolean dtk_font_blob_parse(const guint8 *data, gsize len, DtkFontBlob *out);
const guint8 *dtk_font_glyph_entry(const DtkFontBlob *blob, guint32 index);
gboolean dtk_font_blob_find_glyph(const DtkFontBlob *blob, guint32 codepoint,
				  guint32 *out_index);
gboolean dtk_font_face_ensure_loaded(DtkFontFace *face);
DtkFontFace *dtk_font_face_resolve_fallback(DtkFontFace *face);
DtkFontGlyph *dtk_font_alloc_glyph(guint width, guint height);
const DtkFontFace *dtk_font_atlas_lookup_face(gint pixel_size, gint weight,
					      gboolean italic,
					      gboolean monospace);

/* Optional FreeType backend (dtk-font-freetype.c). */
gboolean dtk_font_freetype_lookup(gint pixel_size, gint weight,
				  gboolean italic, gboolean monospace,
				  DtkFontFace **out_face);
gboolean dtk_font_freetype_lookup_family(const char *family, gint pixel_size,
					 gint weight, gboolean italic,
					 gboolean monospace,
					 DtkFontFace **out_face);
const DtkFontGlyph *dtk_font_freetype_get_glyph(DtkFontFace *face,
						gunichar codepoint,
						guint depth);
const DtkFontGlyph *dtk_font_freetype_get_glyph_subpixel(DtkFontFace *face,
							 gunichar codepoint,
							 guint phase,
							 guint depth);
const DtkFontGlyph *dtk_font_freetype_get_glyph_id(DtkFontFace *face,
						   guint32 glyph_id,
						   gunichar codepoint,
						   guint phase,
						   guint depth);
gboolean dtk_font_freetype_get_kerning(DtkFontFace *face, gunichar left,
				       gunichar right, gint *out_26_6);
gboolean dtk_font_freetype_has_glyph(DtkFontFace *face, gunichar codepoint);
gboolean dtk_font_freetype_set_font(const char *path, gboolean monospace,
				    gboolean bold);
gboolean dtk_font_freetype_set_font_face(const char *path, gint face_index,
					 gboolean monospace, gboolean bold);
gboolean dtk_font_freetype_set_hinting(const char *mode);
const char *dtk_font_freetype_get_hinting(void);
void dtk_font_freetype_shutdown(void);

/* Optional shaping module (dtk-font-shape.c). */
void dtk_font_shape_face_free(DtkFontFace *face);


#ifdef DTK_FONT_HAVE_FONTCONFIG
/* dtk-font-fontconfig.c internal helpers. */
char **dtk_font_fontconfig_list_families(gboolean monospace_only);
void dtk_font_fontconfig_shutdown(void);
gboolean dtk_font_fontconfig_resolve(const char *family, gboolean bold,
				     gboolean italic, gint weight,
				     gboolean monospace, char **out_path,
				     gint *out_index,
				     gboolean *out_monospace);
#endif

G_END_DECLS

#endif /* DTK_FONT_PRIVATE_H */
