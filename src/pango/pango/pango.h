/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK minimal Pango type/enum compatibility header for Vala/C apps.
 * DTK renders text with its built-in bitmap font and does not link Pango;
 * this header only provides the public enums and opaque types referenced by
 * DTK GTK headers and Vala-generated C code. */
#ifndef __DTK_PANGO_H__
#define __DTK_PANGO_H__

#include <glib.h>
#include <glib-object.h>

#define PANGO_VERSION_MAJOR 1
#define PANGO_VERSION_MINOR 52
#define PANGO_VERSION_MICRO 0

#ifndef DTK_PUBLIC
#define DTK_PUBLIC __attribute__((__visibility__("default")))
#endif

G_BEGIN_DECLS

typedef struct _PangoContext PangoContext;
typedef struct _PangoFont PangoFont;
typedef struct _PangoFontFace PangoFontFace;
typedef struct _PangoFontFamily PangoFontFamily;
typedef struct _PangoFontMap PangoFontMap;
typedef struct _PangoFontDescription PangoFontDescription;
typedef struct _PangoFontMetrics PangoFontMetrics;
typedef struct _PangoGlyphString PangoGlyphString;
typedef struct _PangoGlyphInfo PangoGlyphInfo;
typedef struct _PangoLayout PangoLayout;
typedef struct _PangoLayoutIter PangoLayoutIter;
typedef struct _PangoLine PangoLine;
typedef struct _PangoAttrList PangoAttrList;
typedef struct _PangoAttribute PangoAttribute;
typedef struct _PangoTabArray PangoTabArray;
typedef struct _PangoLanguage PangoLanguage;
typedef struct _PangoRectangle PangoRectangle;
typedef struct _PangoMatrix PangoMatrix;

struct _PangoRectangle {
	int x;
	int y;
	int width;
	int height;
};
struct _PangoMatrix {
	double xx, xy, yx, yy, x0, y0;
};

typedef enum {
	PANGO_STYLE_NORMAL,
	PANGO_STYLE_OBLIQUE,
	PANGO_STYLE_ITALIC
} PangoStyle;

typedef enum {
	PANGO_VARIANT_NORMAL,
	PANGO_VARIANT_SMALL_CAPS,
	PANGO_VARIANT_ALL_SMALL_CAPS,
	PANGO_VARIANT_SMALL_CAPS_FORCED
} PangoVariant;

typedef enum {
	PANGO_WEIGHT_THIN = 100,
	PANGO_WEIGHT_ULTRALIGHT = 200,
	PANGO_WEIGHT_LIGHT = 300,
	PANGO_WEIGHT_SEMILIGHT = 350,
	PANGO_WEIGHT_BOOK = 380,
	PANGO_WEIGHT_NORMAL = 400,
	PANGO_WEIGHT_MEDIUM = 500,
	PANGO_WEIGHT_SEMIBOLD = 600,
	PANGO_WEIGHT_BOLD = 700,
	PANGO_WEIGHT_ULTRABOLD = 800,
	PANGO_WEIGHT_HEAVY = 900,
	PANGO_WEIGHT_ULTRAHEAVY = 1000
} PangoWeight;

typedef enum {
	PANGO_STRETCH_ULTRA_CONDENSED,
	PANGO_STRETCH_EXTRA_CONDENSED,
	PANGO_STRETCH_CONDENSED,
	PANGO_STRETCH_SEMI_CONDENSED,
	PANGO_STRETCH_NORMAL,
	PANGO_STRETCH_SEMI_EXPANDED,
	PANGO_STRETCH_EXPANDED,
	PANGO_STRETCH_EXTRA_EXPANDED,
	PANGO_STRETCH_ULTRA_EXPANDED
} PangoStretch;

typedef enum {
	PANGO_UNDERLINE_NONE,
	PANGO_UNDERLINE_SINGLE,
	PANGO_UNDERLINE_DOUBLE,
	PANGO_UNDERLINE_LOW,
	PANGO_UNDERLINE_ERROR,
	PANGO_UNDERLINE_SINGLE_LINE,
	PANGO_UNDERLINE_DOUBLE_LINE,
	PANGO_UNDERLINE_ERROR_LINE
} PangoUnderline;

typedef enum {
	PANGO_OVERLINE_NONE,
	PANGO_OVERLINE_SINGLE
} PangoOverline;

typedef enum {
	PANGO_ALIGN_LEFT,
	PANGO_ALIGN_CENTER,
	PANGO_ALIGN_RIGHT
} PangoAlignment;

typedef enum {
	PANGO_WRAP_WORD,
	PANGO_WRAP_CHAR,
	PANGO_WRAP_WORD_CHAR
} PangoWrapMode;

typedef enum {
	PANGO_ELLIPSIZE_NONE,
	PANGO_ELLIPSIZE_START,
	PANGO_ELLIPSIZE_MIDDLE,
	PANGO_ELLIPSIZE_END
} PangoEllipsizeMode;

typedef enum {
	PANGO_DIRECTION_LTR,
	PANGO_DIRECTION_RTL,
	PANGO_DIRECTION_TTB_LTR,
	PANGO_DIRECTION_TTB_RTL,
	PANGO_DIRECTION_WEAK_LTR,
	PANGO_DIRECTION_WEAK_RTL,
	PANGO_DIRECTION_NEUTRAL
} PangoDirection;

typedef enum {
	PANGO_SHOW_SPACES = 1 << 0,
	PANGO_SHOW_TABS = 1 << 1,
	PANGO_SHOW_LINE_BREAKS = 1 << 2,
	PANGO_SHOW_IGNORABLES = 1 << 3,
	PANGO_SHOW_PARAGRAPH_SEPARATOR = 1 << 4
} PangoShowFlags;


#define PANGO_SCALE 1024
typedef enum {
	PANGO_ATTR_INVALID,
	PANGO_ATTR_LANGUAGE,
	PANGO_ATTR_FAMILY,
	PANGO_ATTR_STYLE,
	PANGO_ATTR_WEIGHT,
	PANGO_ATTR_VARIANT,
	PANGO_ATTR_STRETCH,
	PANGO_ATTR_SIZE,
	PANGO_ATTR_FONT_DESC,
	PANGO_ATTR_FOREGROUND,
	PANGO_ATTR_BACKGROUND,
	PANGO_ATTR_UNDERLINE,
	PANGO_ATTR_STRIKETHROUGH,
	PANGO_ATTR_RISE,
	PANGO_ATTR_SHAPE,
	PANGO_ATTR_SCALE,
	PANGO_ATTR_FALLBACK,
	PANGO_ATTR_LETTER_SPACING,
	PANGO_ATTR_UNDERLINE_COLOR,
	PANGO_ATTR_STRIKETHROUGH_COLOR,
	PANGO_ATTR_ABSOLUTE_SIZE,
	PANGO_ATTR_GRAVITY,
	PANGO_ATTR_GRAVITY_HINT,
	PANGO_ATTR_FONT_FEATURES,
	PANGO_ATTR_FOREGROUND_ALPHA,
	PANGO_ATTR_BACKGROUND_ALPHA,
	PANGO_ATTR_ALLOW_BREAKS,
	PANGO_ATTR_SHOW,
	PANGO_ATTR_INSERT_HYPHENS,
	PANGO_ATTR_OVERLINE,
	PANGO_ATTR_OVERLINE_COLOR,
	PANGO_ATTR_LINE_HEIGHT,
	PANGO_ATTR_ABSOLUTE_LINE_HEIGHT,
	PANGO_ATTR_TEXT_TRANSFORM,
	PANGO_ATTR_WORD,
	PANGO_ATTR_SENTENCE,
	PANGO_ATTR_BASELINE_SHIFT,
	PANGO_ATTR_FONT_SCALE,
	PANGO_ATTR_WIDTH
} PangoAttrType;

typedef struct _PangoAttrClass PangoAttrClass;
struct _PangoAttrClass {
	PangoAttrType type;
	PangoAttribute *(*copy)(const PangoAttribute *attr);
	void (*destroy)(PangoAttribute *attr);
	gboolean (*equal)(const PangoAttribute *attr1, const PangoAttribute *attr2);
};
struct _PangoAttribute {
	const PangoAttrClass *klass;
	guint start_index;
	guint end_index;
};
typedef struct _PangoAttrString {
	PangoAttribute attr;
	char *value;
} PangoAttrString;
typedef struct _PangoAttrInt {
	PangoAttribute attr;
	int value;
} PangoAttrInt;
typedef struct _PangoAttrSize {
	PangoAttribute attr;
	int size;
	guint absolute : 1;
} PangoAttrSize;
typedef struct _PangoAttrFontDesc {
	PangoAttribute attr;
	PangoFontDescription *desc;
} PangoAttrFontDesc;

DTK_PUBLIC GType dtk_pango_attr_list_get_type(void);
#define PANGO_TYPE_ATTR_LIST (dtk_pango_attr_list_get_type())
#define PANGO_TYPE_FONT_DESCRIPTION (dtk_pango_font_description_get_type())
DTK_PUBLIC GType dtk_pango_font_description_get_type(void);
DTK_PUBLIC GType dtk_pango_font_family_get_type(void);

typedef enum {
	PANGO_FONT_MASK_FAMILY = 1 << 0,
	PANGO_FONT_MASK_STYLE = 1 << 1,
	PANGO_FONT_MASK_VARIANT = 1 << 2,
	PANGO_FONT_MASK_WEIGHT = 1 << 3,
	PANGO_FONT_MASK_STRETCH = 1 << 4,
	PANGO_FONT_MASK_SIZE = 1 << 5,
	PANGO_FONT_MASK_GRAVITY = 1 << 6,
	PANGO_FONT_MASK_VARIATIONS = 1 << 7
} PangoFontMask;

DTK_PUBLIC PangoFontDescription *pango_font_description_new(void);
DTK_PUBLIC PangoFontDescription *pango_font_description_copy(const PangoFontDescription *desc);
DTK_PUBLIC void pango_font_description_free(PangoFontDescription *desc);
DTK_PUBLIC gboolean pango_font_description_equal(const PangoFontDescription *desc1,
				      const PangoFontDescription *desc2);
DTK_PUBLIC PangoFontDescription *pango_font_description_from_string(const char *str);
DTK_PUBLIC char *pango_font_description_to_string(const PangoFontDescription *desc);
DTK_PUBLIC void pango_font_description_set_family(PangoFontDescription *desc, const char *family);
DTK_PUBLIC const char *pango_font_description_get_family(const PangoFontDescription *desc);
DTK_PUBLIC void pango_font_description_set_size(PangoFontDescription *desc, int size);
DTK_PUBLIC int pango_font_description_get_size(const PangoFontDescription *desc);
DTK_PUBLIC void pango_font_description_set_absolute_size(PangoFontDescription *desc, double size);
DTK_PUBLIC PangoFontMask pango_font_description_get_set_fields(const PangoFontDescription *desc);
DTK_PUBLIC const char *pango_font_family_get_name(PangoFontFamily *family);
DTK_PUBLIC void pango_font_map_list_families(PangoFontMap *fontmap, PangoFontFamily ***families, int *n_families);
DTK_PUBLIC PangoFontMap *pango_cairo_font_map_get_default(void);
DTK_PUBLIC const PangoLanguage *pango_language_get_default(void);
DTK_PUBLIC const char *pango_language_get_sample_string(const PangoLanguage *language);
DTK_PUBLIC PangoAttrList *pango_attr_list_new(void);
DTK_PUBLIC PangoAttrList *pango_attr_list_ref(PangoAttrList *list);
DTK_PUBLIC void pango_attr_list_unref(PangoAttrList *list);
DTK_PUBLIC void pango_attr_list_insert(PangoAttrList *list, PangoAttribute *attr);
DTK_PUBLIC PangoAttribute *pango_attr_family_new(const char *family);
DTK_PUBLIC PangoAttribute *pango_attr_font_desc_new(const PangoFontDescription *desc);
DTK_PUBLIC PangoAttribute *pango_attr_size_new_absolute(int size);
DTK_PUBLIC PangoAttribute *pango_attr_size_new(int size);
DTK_PUBLIC void pango_attr_list_change(PangoAttrList *list, PangoAttribute *attr);
DTK_PUBLIC gboolean pango_font_description_get_size_is_absolute(const PangoFontDescription *desc);
DTK_PUBLIC void pango_layout_get_pixel_size(PangoLayout *layout, int *width, int *height);
DTK_PUBLIC gboolean pango_parse_markup(const char *markup_text, int length, gunichar accel_marker,
			    PangoAttrList **attr_list, char **text, gunichar *accel_char,
			    GError **error);
G_DEFINE_AUTOPTR_CLEANUP_FUNC(PangoFontDescription, pango_font_description_free)
G_DEFINE_AUTOPTR_CLEANUP_FUNC(PangoAttrList, pango_attr_list_unref)
G_DEFINE_AUTOPTR_CLEANUP_FUNC(PangoFontFamily, g_object_unref)
G_DEFINE_AUTOPTR_CLEANUP_FUNC(PangoFontMap, g_object_unref)

G_END_DECLS

#endif /* __DTK_PANGO_H__ */
