/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * Minimal GLib GUnicode compatibility symbols for host HarfBuzz builds.
 *
 * Some distro HarfBuzz libraries are compiled with GLib integration, so the
 * shared object has dynamic relocations against g_unichar_type(),
 * g_unichar_combining_class(), g_unichar_get_script(), compose/decompose,
 * mirror-char and ISO 15924 script helpers. DTK's core GLib implements
 * g_unichar_type() itself; the remaining helpers are supplied here so the
 * desktop HarfBuzz shared object (loaded with BIND_NOW) can resolve them.
 *
 * These compatibility implementations cover Latin/Greek/Cyrillic/common
 * punctuation and combining marks well enough for the optional shaping
 * layer; HarfBuzz's own built-in Unicode tables remain the default shaper
 * data (these hooks are only called when hb-glib integration is explicitly
 * requested or when a distro HarfBuzz selected GLib unicode funcs).
 *
 * Only compiled in -Dfreetype=enabled builds when HarfBuzz was found; never
 * part of the default/recovery library. Visibility is forced to default so
 * the dynamic loader can resolve the host HarfBuzz relocations.
 */
#include "dtk-font-private.h"

#include <stdint.h>
#include <string.h>

#define DTK_HB_EXPORT __attribute__((visibility("default")))

/* Upstream GLib enum values (must match hb-glib's mapping tables). */
enum {
	DTK_UCHAR_CONTROL = 0,
	DTK_UCHAR_FORMAT = 1,
	DTK_UCHAR_UNASSIGNED = 2,
	DTK_UCHAR_PRIVATE_USE = 3,
	DTK_UCHAR_SURROGATE = 4,
	DTK_UCHAR_LOWERCASE_LETTER = 5,
	DTK_UCHAR_MODIFIER_LETTER = 6,
	DTK_UCHAR_OTHER_LETTER = 7,
	DTK_UCHAR_TITLECASE_LETTER = 8,
	DTK_UCHAR_UPPERCASE_LETTER = 9,
	DTK_UCHAR_SPACING_MARK = 10,
	DTK_UCHAR_ENCLOSING_MARK = 11,
	DTK_UCHAR_NON_SPACING_MARK = 12,
	DTK_UCHAR_DECIMAL_NUMBER = 13,
	DTK_UCHAR_LETTER_NUMBER = 14,
	DTK_UCHAR_OTHER_NUMBER = 15,
	DTK_UCHAR_CONNECT_PUNCTUATION = 16,
	DTK_UCHAR_DASH_PUNCTUATION = 17,
	DTK_UCHAR_CLOSE_PUNCTUATION = 18,
	DTK_UCHAR_FINAL_PUNCTUATION = 19,
	DTK_UCHAR_INITIAL_PUNCTUATION = 20,
	DTK_UCHAR_OTHER_PUNCTUATION = 21,
	DTK_UCHAR_OPEN_PUNCTUATION = 22,
	DTK_UCHAR_CURRENCY_SYMBOL = 23,
	DTK_UCHAR_MODIFIER_SYMBOL = 24,
	DTK_UCHAR_MATH_SYMBOL = 25,
	DTK_UCHAR_OTHER_SYMBOL = 26,
	DTK_UCHAR_LINE_SEPARATOR = 27,
	DTK_UCHAR_PARAGRAPH_SEPARATOR = 28,
	DTK_UCHAR_SPACE_SEPARATOR = 29
};

enum {
	DTK_SCRIPT_COMMON = 0,
	DTK_SCRIPT_INHERITED = 1,
	DTK_SCRIPT_ARABIC = 2,
	DTK_SCRIPT_CYRILLIC = 8,
	DTK_SCRIPT_GREEK = 14,
	DTK_SCRIPT_HAN = 17,
	DTK_SCRIPT_HEBREW = 19,
	DTK_SCRIPT_LATIN = 25,
	DTK_SCRIPT_UNKNOWN = 61
};

typedef struct {
	guint32 lo;
	guint32 hi;
	gint8 type;
	gint8 script;
} HbCompatRange;

static const HbCompatRange k_ranges[] = {
	{ 0x0000, 0x001f, DTK_UCHAR_CONTROL, DTK_SCRIPT_COMMON },
	{ 0x0020, 0x0020, DTK_UCHAR_SPACE_SEPARATOR, DTK_SCRIPT_COMMON },
	{ 0x0021, 0x002f, DTK_UCHAR_OTHER_PUNCTUATION, DTK_SCRIPT_COMMON },
	{ 0x0030, 0x0039, DTK_UCHAR_DECIMAL_NUMBER, DTK_SCRIPT_COMMON },
	{ 0x003a, 0x0040, DTK_UCHAR_OTHER_PUNCTUATION, DTK_SCRIPT_COMMON },
	{ 0x0041, 0x005a, DTK_UCHAR_UPPERCASE_LETTER, DTK_SCRIPT_LATIN },
	{ 0x005b, 0x0060, DTK_UCHAR_OTHER_PUNCTUATION, DTK_SCRIPT_COMMON },
	{ 0x0061, 0x007a, DTK_UCHAR_LOWERCASE_LETTER, DTK_SCRIPT_LATIN },
	{ 0x007b, 0x007e, DTK_UCHAR_OTHER_PUNCTUATION, DTK_SCRIPT_COMMON },
	{ 0x007f, 0x009f, DTK_UCHAR_CONTROL, DTK_SCRIPT_COMMON },
	{ 0x00a0, 0x00a0, DTK_UCHAR_SPACE_SEPARATOR, DTK_SCRIPT_COMMON },
	{ 0x00a1, 0x00bf, DTK_UCHAR_OTHER_PUNCTUATION, DTK_SCRIPT_COMMON },
	{ 0x00c0, 0x00d6, DTK_UCHAR_UPPERCASE_LETTER, DTK_SCRIPT_LATIN },
	{ 0x00d7, 0x00d7, DTK_UCHAR_MATH_SYMBOL, DTK_SCRIPT_COMMON },
	{ 0x00d8, 0x00de, DTK_UCHAR_UPPERCASE_LETTER, DTK_SCRIPT_LATIN },
	{ 0x00df, 0x00f6, DTK_UCHAR_LOWERCASE_LETTER, DTK_SCRIPT_LATIN },
	{ 0x00f7, 0x00f7, DTK_UCHAR_MATH_SYMBOL, DTK_SCRIPT_COMMON },
	{ 0x00f8, 0x00ff, DTK_UCHAR_LOWERCASE_LETTER, DTK_SCRIPT_LATIN },
	{ 0x0100, 0x024f, DTK_UCHAR_OTHER_LETTER, DTK_SCRIPT_LATIN },
	{ 0x0300, 0x036f, DTK_UCHAR_NON_SPACING_MARK, DTK_SCRIPT_INHERITED },
	{ 0x0370, 0x03ff, DTK_UCHAR_OTHER_LETTER, DTK_SCRIPT_GREEK },
	{ 0x0400, 0x042f, DTK_UCHAR_UPPERCASE_LETTER, DTK_SCRIPT_CYRILLIC },
	{ 0x0430, 0x044f, DTK_UCHAR_LOWERCASE_LETTER, DTK_SCRIPT_CYRILLIC },
	{ 0x0450, 0x052f, DTK_UCHAR_OTHER_LETTER, DTK_SCRIPT_CYRILLIC },
	{ 0x0590, 0x05ff, DTK_UCHAR_OTHER_LETTER, DTK_SCRIPT_HEBREW },
	{ 0x0600, 0x06ff, DTK_UCHAR_OTHER_LETTER, DTK_SCRIPT_ARABIC },
	{ 0x1e00, 0x1eff, DTK_UCHAR_OTHER_LETTER, DTK_SCRIPT_LATIN },
	{ 0x2000, 0x200b, DTK_UCHAR_SPACE_SEPARATOR, DTK_SCRIPT_COMMON },
	{ 0x200c, 0x200f, DTK_UCHAR_FORMAT, DTK_SCRIPT_COMMON },
	{ 0x2010, 0x2027, DTK_UCHAR_OTHER_PUNCTUATION, DTK_SCRIPT_COMMON },
	{ 0x2030, 0x205e, DTK_UCHAR_OTHER_PUNCTUATION, DTK_SCRIPT_COMMON },
	{ 0x2190, 0x21ff, DTK_UCHAR_MATH_SYMBOL, DTK_SCRIPT_COMMON },
	{ 0x2300, 0x23ff, DTK_UCHAR_OTHER_SYMBOL, DTK_SCRIPT_COMMON },
	{ 0x2500, 0x25ff, DTK_UCHAR_OTHER_SYMBOL, DTK_SCRIPT_COMMON },
	{ 0x3000, 0x303f, DTK_UCHAR_OTHER_PUNCTUATION, DTK_SCRIPT_COMMON },
	{ 0x3040, 0x30ff, DTK_UCHAR_OTHER_LETTER, DTK_SCRIPT_HAN },
	{ 0x4e00, 0x9fff, DTK_UCHAR_OTHER_LETTER, DTK_SCRIPT_HAN },
	{ 0xff00, 0xffef, DTK_UCHAR_OTHER_PUNCTUATION, DTK_SCRIPT_COMMON }
};

static const HbCompatRange *find_range(guint32 cp)
{
	gsize lo = 0, hi = G_N_ELEMENTS(k_ranges);
	while (lo < hi) {
		gsize mid = (lo + hi) / 2;
		if (cp < k_ranges[mid].lo)
			hi = mid;
		else if (cp > k_ranges[mid].hi)
			lo = mid + 1;
		else
			return &k_ranges[mid];
	}
	return NULL;
}

/* Forward declarations (no upstream headers in DTK core for these). */
DTK_HB_EXPORT gint g_unichar_combining_class(guint32 c);
DTK_HB_EXPORT gint g_unichar_get_script(guint32 c);
DTK_HB_EXPORT gboolean g_unichar_compose(guint32 a, guint32 b, guint32 *out);
DTK_HB_EXPORT gboolean g_unichar_decompose(guint32 a, guint32 *b, guint32 *c);
DTK_HB_EXPORT gboolean g_unichar_get_mirror_char(guint32 c, guint32 *out);
DTK_HB_EXPORT guint32 g_unicode_script_to_iso15924(gint script);
DTK_HB_EXPORT gint g_unicode_script_from_iso15924(guint32 tag);
void dtk_font_hb_compat_init(void);

DTK_HB_EXPORT gint g_unichar_combining_class(guint32 c)
{
	/* Common combining marks (Latin/Greek/Cyrillic) in the 0x0300 block
	 * plus the combining diacritical supplements below 0x2000. */
	if (c >= 0x0300 && c <= 0x036f)
		return (guint8)(c == 0x0300 || c == 0x0301 || c == 0x0302 ||
					c == 0x0303 || c == 0x0304 ||
					c == 0x0306 || c == 0x0307 ||
					c == 0x0308 || c == 0x030a ||
					c == 0x030b || c == 0x030c ||
					c == 0x0327 ? 230 : 220);
	if (c >= 0x1ab0 && c <= 0x1aff)
		return 230;
	if (c >= 0x1dc0 && c <= 0x1dff)
		return 220;
	if (c == 0x20d0 || c == 0x20e1)
		return 230;
	return 0;
}

DTK_HB_EXPORT gint g_unichar_get_script(guint32 c)
{
	const HbCompatRange *r = find_range(c);
	if (r)
		return r->script;
	return DTK_SCRIPT_UNKNOWN;
}

DTK_HB_EXPORT gboolean g_unichar_compose(guint32 a, guint32 b, guint32 *out)
{
	if (out)
		*out = 0;
	/* Common Latin-1 / Latin Extended-A precomposed forms. */
	static const struct {
		guint16 base;
		guint16 mark;
		guint16 composed;
	} k_comp[] = {
		{ 'A', 0x0300, 0x00c0 }, { 'A', 0x0301, 0x00c1 },
		{ 'A', 0x0302, 0x00c2 }, { 'A', 0x0303, 0x00c3 },
		{ 'A', 0x0308, 0x00c4 }, { 'A', 0x030a, 0x00c5 },
		{ 'C', 0x0327, 0x00c7 }, { 'E', 0x0300, 0x00c8 },
		{ 'E', 0x0301, 0x00c9 }, { 'E', 0x0302, 0x00ca },
		{ 'E', 0x0308, 0x00cb }, { 'I', 0x0300, 0x00cc },
		{ 'I', 0x0301, 0x00cd }, { 'I', 0x0302, 0x00ce },
		{ 'I', 0x0308, 0x00cf }, { 'N', 0x0303, 0x00d1 },
		{ 'O', 0x0300, 0x00d2 }, { 'O', 0x0301, 0x00d3 },
		{ 'O', 0x0302, 0x00d4 }, { 'O', 0x0303, 0x00d5 },
		{ 'O', 0x0308, 0x00d6 }, { 'U', 0x0300, 0x00d9 },
		{ 'U', 0x0301, 0x00da }, { 'U', 0x0302, 0x00db },
		{ 'U', 0x0308, 0x00dc }, { 'Y', 0x0301, 0x00dd },
		{ 'a', 0x0300, 0x00e0 }, { 'a', 0x0301, 0x00e1 },
		{ 'a', 0x0302, 0x00e2 }, { 'a', 0x0303, 0x00e3 },
		{ 'a', 0x0308, 0x00e4 }, { 'a', 0x030a, 0x00e5 },
		{ 'c', 0x0327, 0x00e7 }, { 'e', 0x0300, 0x00e8 },
		{ 'e', 0x0301, 0x00e9 }, { 'e', 0x0302, 0x00ea },
		{ 'e', 0x0308, 0x00eb }, { 'i', 0x0300, 0x00ec },
		{ 'i', 0x0301, 0x00ed }, { 'i', 0x0302, 0x00ee },
		{ 'i', 0x0308, 0x00ef }, { 'n', 0x0303, 0x00f1 },
		{ 'o', 0x0300, 0x00f2 }, { 'o', 0x0301, 0x00f3 },
		{ 'o', 0x0302, 0x00f4 }, { 'o', 0x0303, 0x00f5 },
		{ 'o', 0x0308, 0x00f6 }, { 'u', 0x0300, 0x00f9 },
		{ 'u', 0x0301, 0x00fa }, { 'u', 0x0302, 0x00fb },
		{ 'u', 0x0308, 0x00fc }, { 'y', 0x0301, 0x00fd },
		{ 'y', 0x0308, 0x00ff }
	};
	for (gsize i = 0; i < G_N_ELEMENTS(k_comp); i++) {
		if (k_comp[i].base == a && k_comp[i].mark == b) {
			if (out)
				*out = k_comp[i].composed;
			return TRUE;
		}
	}
	return FALSE;
}

DTK_HB_EXPORT gboolean g_unichar_decompose(guint32 a, guint32 *b, guint32 *c)
{
	if (b)
		*b = 0;
	if (c)
		*c = 0;
	static const struct {
		guint16 composed;
		guint16 base;
		guint16 mark;
	} k_decomp[] = {
		{ 0x00c0, 'A', 0x0300 }, { 0x00c1, 'A', 0x0301 },
		{ 0x00c2, 'A', 0x0302 }, { 0x00c3, 'A', 0x0303 },
		{ 0x00c4, 'A', 0x0308 }, { 0x00c5, 'A', 0x030a },
		{ 0x00c7, 'C', 0x0327 }, { 0x00c8, 'E', 0x0300 },
		{ 0x00c9, 'E', 0x0301 }, { 0x00ca, 'E', 0x0302 },
		{ 0x00cb, 'E', 0x0308 }, { 0x00cc, 'I', 0x0300 },
		{ 0x00cd, 'I', 0x0301 }, { 0x00ce, 'I', 0x0302 },
		{ 0x00cf, 'I', 0x0308 }, { 0x00d1, 'N', 0x0303 },
		{ 0x00d2, 'O', 0x0300 }, { 0x00d3, 'O', 0x0301 },
		{ 0x00d4, 'O', 0x0302 }, { 0x00d5, 'O', 0x0303 },
		{ 0x00d6, 'O', 0x0308 }, { 0x00d9, 'U', 0x0300 },
		{ 0x00da, 'U', 0x0301 }, { 0x00db, 'U', 0x0302 },
		{ 0x00dc, 'U', 0x0308 }, { 0x00dd, 'Y', 0x0301 },
		{ 0x00e0, 'a', 0x0300 }, { 0x00e1, 'a', 0x0301 },
		{ 0x00e2, 'a', 0x0302 }, { 0x00e3, 'a', 0x0303 },
		{ 0x00e4, 'a', 0x0308 }, { 0x00e5, 'a', 0x030a },
		{ 0x00e7, 'c', 0x0327 }, { 0x00e8, 'e', 0x0300 },
		{ 0x00e9, 'e', 0x0301 }, { 0x00ea, 'e', 0x0302 },
		{ 0x00eb, 'e', 0x0308 }, { 0x00ec, 'i', 0x0300 },
		{ 0x00ed, 'i', 0x0301 }, { 0x00ee, 'i', 0x0302 },
		{ 0x00ef, 'i', 0x0308 }, { 0x00f1, 'n', 0x0303 },
		{ 0x00f2, 'o', 0x0300 }, { 0x00f3, 'o', 0x0301 },
		{ 0x00f4, 'o', 0x0302 }, { 0x00f5, 'o', 0x0303 },
		{ 0x00f6, 'o', 0x0308 }, { 0x00f9, 'u', 0x0300 },
		{ 0x00fa, 'u', 0x0301 }, { 0x00fb, 'u', 0x0302 },
		{ 0x00fc, 'u', 0x0308 }, { 0x00fd, 'y', 0x0301 },
		{ 0x00ff, 'y', 0x0308 }
	};
	for (gsize i = 0; i < G_N_ELEMENTS(k_decomp); i++) {
		if (k_decomp[i].composed == a) {
			if (b)
				*b = k_decomp[i].base;
			if (c)
				*c = k_decomp[i].mark;
			return TRUE;
		}
	}
	return FALSE;
}

DTK_HB_EXPORT gboolean g_unichar_get_mirror_char(guint32 c, guint32 *out)
{
	if (out)
		*out = c;
	switch (c) {
	case '(': if (out) *out = ')'; return TRUE;
	case ')': if (out) *out = '('; return TRUE;
	case '[': if (out) *out = ']'; return TRUE;
	case ']': if (out) *out = '['; return TRUE;
	case '{': if (out) *out = '}'; return TRUE;
	case '}': if (out) *out = '{'; return TRUE;
	case '<': if (out) *out = '>'; return TRUE;
	case '>': if (out) *out = '<'; return TRUE;
	case 0x00ab: if (out) *out = 0x00bb; return TRUE;
	case 0x00bb: if (out) *out = 0x00ab; return TRUE;
	default: return FALSE;
	}
}

DTK_HB_EXPORT guint32 g_unicode_script_to_iso15924(gint script)
{
	switch (script) {
	case DTK_SCRIPT_LATIN: return 0x4c61746e;    /* Latn */
	case DTK_SCRIPT_CYRILLIC: return 0x4379726c; /* Cyrl */
	case DTK_SCRIPT_GREEK: return 0x4772656b;    /* Grek */
	case DTK_SCRIPT_HAN: return 0x48616e69;      /* Hani */
	case DTK_SCRIPT_ARABIC: return 0x41726162;   /* Arab */
	case DTK_SCRIPT_HEBREW: return 0x48656272;   /* Hebr */
	case DTK_SCRIPT_COMMON: return 0x5a797979;   /* Zyyy */
	case DTK_SCRIPT_INHERITED: return 0x5a696e68;/* Zinh */
	default: return 0x5a7a7a7a;                  /* Zzzz */
	}
}

DTK_HB_EXPORT gint g_unicode_script_from_iso15924(guint32 tag)
{
	switch (tag) {
	case 0x4c61746e: return DTK_SCRIPT_LATIN;
	case 0x4379726c: return DTK_SCRIPT_CYRILLIC;
	case 0x4772656b: return DTK_SCRIPT_GREEK;
	case 0x48616e69: return DTK_SCRIPT_HAN;
	case 0x41726162: return DTK_SCRIPT_ARABIC;
	case 0x48656272: return DTK_SCRIPT_HEBREW;
	case 0x5a797979: return DTK_SCRIPT_COMMON;
	case 0x5a696e68: return DTK_SCRIPT_INHERITED;
	default: return DTK_SCRIPT_UNKNOWN;
	}
}

/* Keeps this object pulled from the static archive and marks the shim as
 * intentionally linked whenever the HarfBuzz backend is compiled in. */
void dtk_font_hb_compat_init(void)
{
}
