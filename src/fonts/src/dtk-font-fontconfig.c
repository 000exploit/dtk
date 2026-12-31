/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * Optional Fontconfig system font backend for dtk-fonts.
 *
 * Compiled only when FreeType is enabled and -Dfontconfig=enabled (or auto
 * with fontconfig found). Enumerates installed families (including monospace
 * classification), resolves family/style to a font file + face index and
 * configures the FreeType role slots. Never linked into default/recovery
 * builds (-Dfreetype=disabled).
 */
#include "dtk-font-private.h"

#include <fontconfig/fontconfig.h>
#include <string.h>

static gboolean g_fc_initialized = FALSE;

static gboolean fc_ensure(void)
{
	if (g_fc_initialized)
		return TRUE;
	if (!FcInit())
		return FALSE;
	g_fc_initialized = TRUE;
	return TRUE;
}

void dtk_font_fontconfig_shutdown(void)
{
	if (!g_fc_initialized)
		return;
	g_fc_initialized = FALSE;
	FcFini();
}

__attribute__((destructor)) static void fc_cleanup_destructor(void)
{
	dtk_font_fontconfig_shutdown();
}

static gint str_ptr_cmp(gconstpointer a, gconstpointer b)
{
	const char *sa = *(const char *const *)a;
	const char *sb = *(const char *const *)b;
	return g_strcmp0(sa, sb);
}

char **dtk_font_fontconfig_list_families(gboolean monospace_only)
{
	if (!fc_ensure())
		return NULL;
	FcPattern *pat = FcPatternCreate();
	if (!pat)
		return NULL;
	if (monospace_only)
		FcPatternAddInteger(pat, FC_SPACING, FC_MONO);
	FcObjectSet *os = FcObjectSetBuild(FC_FAMILY, NULL);
	FcFontSet *fs = FcFontList(NULL, pat, os);
	FcObjectSetDestroy(os);
	FcPatternDestroy(pat);
	if (!fs)
		return NULL;
	GHashTable *seen = g_hash_table_new_full(g_str_hash, g_str_equal, g_free, NULL);
	GPtrArray *families = g_ptr_array_new();
	for (int i = 0; i < fs->nfont; i++) {
		FcChar8 *family = NULL;
		if (FcPatternGetString(fs->fonts[i], FC_FAMILY, 0, &family) != FcResultMatch ||
		    !family || !*family)
			continue;
		if (g_hash_table_contains(seen, (const char *)family))
			continue;
		char *copy = g_strdup((const char *)family);
		g_hash_table_add(seen, g_strdup(copy));
		g_ptr_array_add(families, copy);
	}
	FcFontSetDestroy(fs);
	g_hash_table_destroy(seen);
	g_ptr_array_sort(families, str_ptr_cmp);
	g_ptr_array_add(families, NULL);
	return (char **)g_ptr_array_free(families, FALSE);
}

gboolean dtk_font_fontconfig_resolve(const char *family, gboolean bold,
				     gboolean italic, gint weight,
				     gboolean monospace, char **out_path,
				     gint *out_index, gboolean *out_monospace)
{
	if (out_path)
		*out_path = NULL;
	if (out_index)
		*out_index = 0;
	if (out_monospace)
		*out_monospace = FALSE;
	if (!family || !*family || !fc_ensure())
		return FALSE;
	FcPattern *pat = FcPatternCreate();
	if (!pat)
		return FALSE;
	FcPatternAddString(pat, FC_FAMILY, (const FcChar8 *)family);
	if (weight >= 100 && weight <= 1000)
		FcPatternAddInteger(pat, FC_WEIGHT, FcWeightFromOpenType(weight));
	else if (bold)
		FcPatternAddInteger(pat, FC_WEIGHT, FC_WEIGHT_BOLD);
	if (italic)
		FcPatternAddInteger(pat, FC_SLANT, FC_SLANT_ITALIC);
	if (monospace)
		FcPatternAddInteger(pat, FC_SPACING, FC_MONO);
	FcConfigSubstitute(NULL, pat, FcMatchPattern);
	FcDefaultSubstitute(pat);
	FcResult result = FcResultNoMatch;
	FcPattern *match = FcFontMatch(NULL, pat, &result);
	FcPatternDestroy(pat);
	if (!match)
		return FALSE;
	FcChar8 *file = NULL;
	FcChar8 *matched_family = NULL;
	if (FcPatternGetString(match, FC_FILE, 0, &file) != FcResultMatch || !file ||
	    !*file) {
		FcPatternDestroy(match);
		return FALSE;
	}
	FcPatternGetString(match, FC_FAMILY, 0, &matched_family);
	gboolean generic = g_ascii_strcasecmp(family, "monospace") == 0 ||
			   g_ascii_strcasecmp(family, "sans-serif") == 0 ||
			   g_ascii_strcasecmp(family, "serif") == 0 ||
			   g_ascii_strcasecmp(family, "system-ui") == 0;
	gboolean name_ok = generic || (matched_family &&
				       g_ascii_strcasecmp((const char *)matched_family,
							  family) == 0);
	if (!name_ok) {
		FcPatternDestroy(match);
		return FALSE;
	}
	int index = 0;
	FcPatternGetInteger(match, FC_INDEX, 0, &index);
	int spacing = 0;
	FcPatternGetInteger(match, FC_SPACING, 0, &spacing);
	if (out_path)
		*out_path = g_strdup((const char *)file);
	if (out_index)
		*out_index = index;
	if (out_monospace)
		*out_monospace = spacing == FC_MONO;
	FcPatternDestroy(match);
	return TRUE;
}
