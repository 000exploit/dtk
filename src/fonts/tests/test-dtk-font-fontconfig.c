/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* Fontconfig + FreeType system font backend tests. Skips cleanly (exit 77)
 * when built without Fontconfig. */
#include <dtk-font.h>
#include <glib.h>

#include <stdio.h>
#include <string.h>

#ifndef DTK_FONT_TEST_HAS_FONTCONFIG
#define DTK_FONT_TEST_HAS_FONTCONFIG 0
#endif

static int failures;
#define CHECK(cond)                                                                           \
	do {                                                                                  \
		if (!(cond)) {                                                                \
			fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);       \
			failures++;                                                           \
		}                                                                             \
	} while (0)

static gboolean strv_contains_sorted(char **list, const char *needle)
{
	for (guint i = 0; list && list[i]; i++) {
		int cmp = g_strcmp0(list[i], needle);
		if (cmp == 0)
			return TRUE;
		if (cmp > 0)
			break;
	}
	return FALSE;
}

int main(void)
{
	gboolean supported = dtk_font_library_has_fontconfig_support();
	CHECK(supported == (DTK_FONT_TEST_HAS_FONTCONFIG != 0));
	if (!supported) {
		CHECK(dtk_font_library_list_fontconfig_families(FALSE) == NULL);
		CHECK(dtk_font_library_list_fontconfig_families(TRUE) == NULL);
		CHECK(dtk_font_library_get_fontconfig_family_count(FALSE) == 0);
		CHECK(dtk_font_library_get_fontconfig_family_count(TRUE) == 0);
		char *path = (char *)0x1;
		gint index = 42;
		gboolean mono = TRUE;
		CHECK(!dtk_font_library_resolve_fontconfig_family("DejaVu Sans Mono", FALSE,
								  FALSE, 400, TRUE,
								  &path, &index, &mono));
		CHECK(path == NULL && index == 0 && mono == FALSE);
		CHECK(!dtk_font_library_set_fontconfig_family("DejaVu Sans Mono", TRUE));
		if (failures)
			return 1;
		printf("dtk-font-fontconfig: Fontconfig disabled, skipping\n");
		return 77;
	}

	char **all = dtk_font_library_list_fontconfig_families(FALSE);
	char **mono = dtk_font_library_list_fontconfig_families(TRUE);
	CHECK(all != NULL && mono != NULL);
	guint n_all = 0, n_mono = 0;
	if (all)
		n_all = (guint)g_strv_length(all);
	if (mono)
		n_mono = (guint)g_strv_length(mono);
	CHECK(n_all > 0);
	CHECK(n_mono > 0);
	CHECK(n_all >= n_mono);
	CHECK(dtk_font_library_get_fontconfig_family_count(FALSE) == n_all);
	CHECK(dtk_font_library_get_fontconfig_family_count(TRUE) == n_mono);

	/* Sorted, unique, and every monospace family is present in the full list. */
	for (guint i = 0; all && all[i]; i++) {
		if (i > 0)
			CHECK(g_strcmp0(all[i - 1], all[i]) < 0);
		CHECK(all[i][0] != '\0');
	}
	for (guint i = 0; mono && mono[i]; i++) {
		if (i > 0)
			CHECK(g_strcmp0(mono[i - 1], mono[i]) < 0);
		CHECK(strv_contains_sorted(all, mono[i]));
	}

	const char *mono_family = mono && mono[0] ? mono[0] : NULL;
	/* Prefer a widely available family when installed. */
	for (guint i = 0; mono && mono[i]; i++) {
		if (strcmp(mono[i], "DejaVu Sans Mono") == 0) {
			mono_family = mono[i];
			break;
		}
	}
	const char *prop_family = NULL;
	for (guint i = 0; all && all[i]; i++) {
		if (!strv_contains_sorted(mono, all[i])) {
			prop_family = all[i];
			break;
		}
	}
	if (!prop_family && all && all[0])
		prop_family = all[0];
	CHECK(mono_family != NULL && prop_family != NULL);

	char *path = NULL;
	gint index = -1;
	gboolean is_mono = FALSE;
	CHECK(dtk_font_library_resolve_fontconfig_family(mono_family, FALSE, FALSE, 400,
							 TRUE, &path, &index, &is_mono));
	CHECK(path != NULL && g_file_test(path, G_FILE_TEST_IS_REGULAR));
	CHECK(index >= 0);
	CHECK(is_mono == TRUE);
	g_free(path);

	path = (char *)0x1;
	CHECK(!dtk_font_library_resolve_fontconfig_family("__DTK_NoSuchFamily__XYZ", FALSE,
							  FALSE, 400, FALSE, &path, &index,
							  &is_mono));
	/* For an unknown family the resolver must reject it rather than accept a
	 * silent fallback with a different family name. */
	if (path != (char *)0x1 && path != NULL)
		g_free(path);
	CHECK(path == NULL);

	/* Resolve invalid null/empty family cleanly. */
	CHECK(!dtk_font_library_resolve_fontconfig_family(NULL, FALSE, FALSE, 400, FALSE,
							  NULL, NULL, NULL));
	CHECK(!dtk_font_library_resolve_fontconfig_family("", FALSE, FALSE, 400, FALSE,
							  NULL, NULL, NULL));
	CHECK(!dtk_font_library_set_fontconfig_family("__DTK_NoSuchFamily__XYZ__", TRUE));

	/* Configure FreeType roles from Fontconfig and verify family rendering. */
	dtk_font_library_set_desktop_freetype_enabled(TRUE);
	CHECK(dtk_font_library_set_fontconfig_family(mono_family, TRUE));
	CHECK(dtk_font_library_set_fontconfig_family(prop_family, FALSE));
	const DtkFontFace *mface = dtk_font_face_lookup_family(mono_family, 16, 400, FALSE, TRUE);
	CHECK(mface != NULL);
	if (mface) {
		CHECK(dtk_font_face_get_pixel_size(mface) == 16);
		CHECK(dtk_font_face_get_weight(mface) == 400);
		CHECK(strstr(dtk_font_face_get_source(mface), "FreeType") != NULL);
		CHECK(strcmp(dtk_font_face_get_family(mface), mono_family) == 0 ||
		      g_ascii_strcasecmp(dtk_font_face_get_family(mface), mono_family) == 0);
		const DtkFontGlyph *g = dtk_font_get_glyph(mface, 'M');
		CHECK(g != NULL && g->coverage != NULL && g->width > 0);
	}
	const DtkFontFace *mbold = dtk_font_face_lookup_family(mono_family, 16, 700, FALSE, TRUE);
	CHECK(mbold != NULL && dtk_font_face_get_weight(mbold) == 700);
	const DtkFontFace *pface = dtk_font_face_lookup_family(prop_family, 15, 400, FALSE, FALSE);
	CHECK(pface != NULL);
	if (pface) {
		CHECK(strstr(dtk_font_face_get_source(pface), "FreeType") != NULL);
		CHECK(g_ascii_strcasecmp(dtk_font_face_get_family(pface), prop_family) == 0);
	}
	/* Unknown family falls back to the configured role face instead of failing. */
	const DtkFontFace *fallback =
		dtk_font_face_lookup_family("__DTK_NoSuchFamily__XYZ__", 16, 400, FALSE, TRUE);
	CHECK(fallback != NULL);

	/* Real italic font files must not be sheared a second time on top of
	 * their own italic outlines. */
	char *ipath = NULL;
	gint iidx = -1;
	gboolean imono = FALSE;
	if (dtk_font_library_resolve_fontconfig_family(mono_family, FALSE, TRUE,
						       400, TRUE, &ipath, &iidx,
						       &imono)) {
		CHECK(ipath != NULL && g_file_test(ipath, G_FILE_TEST_IS_REGULAR));
		const DtkFontFace *mital =
			dtk_font_face_lookup_family(mono_family, 16, 400, TRUE, TRUE);
		CHECK(mital != NULL);
		if (mital) {
			CHECK(dtk_font_face_get_italic(mital));
			CHECK(!dtk_font_face_get_synthetic_italic(mital));
			const DtkFontGlyph *ig = dtk_font_get_glyph(mital, 'A');
			CHECK(ig != NULL && ig->coverage != NULL && ig->width > 0);
		}
		g_free(ipath);
	}

	/* Bold faces resolve to readable font files too. */
	char *bpath = NULL;
	gint bidx = -1;
	gboolean bmono = FALSE;
	CHECK(dtk_font_library_resolve_fontconfig_family(mono_family, TRUE, FALSE, 700,
							 TRUE, &bpath, &bidx, &bmono));
	CHECK(bpath != NULL && g_file_test(bpath, G_FILE_TEST_IS_REGULAR));
	g_free(bpath);

	g_strfreev(all);
	g_strfreev(mono);
	dtk_font_library_shutdown();
	if (failures) {
		fprintf(stderr, "%d failure(s)\n", failures);
		return 1;
	}
	printf("dtk-font-fontconfig: all checks passed (%u families, %u monospace)\n", n_all,
	       n_mono);
	return 0;
}
