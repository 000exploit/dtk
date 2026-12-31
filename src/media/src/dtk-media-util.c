/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK Media — core types, sample conversion, text decoding and cover helpers.
 */
#include "dtk-media-private.h"

#include <locale.h>
#include <math.h>
#include <string.h>

G_DEFINE_QUARK(dtk-media-error-quark, dtk_media_error)

/**
 * dtk_media_sample_format_get_bytes_per_sample:
 * @format: a #DtkMediaSampleFormat
 *
 * Returns the number of bytes occupied by one sample in @format.
 *
 * Returns: bytes per sample, or 0 for an unknown format
 *
 * Since: 0.1
 */
guint dtk_media_sample_format_get_bytes_per_sample(DtkMediaSampleFormat format)
{
	switch (format) {
	case DTK_MEDIA_SAMPLE_FORMAT_S16:
		return 2;
	case DTK_MEDIA_SAMPLE_FORMAT_F32:
		return 4;
	default:
		return 0;
	}
}

/**
 * dtk_media_sample_format_to_string:
 * @format: a #DtkMediaSampleFormat
 *
 * Returns a static human-readable name for @format ("s16" or "f32").
 *
 * Returns: (transfer none): static string, or %NULL
 *
 * Since: 0.1
 */
const gchar *dtk_media_sample_format_to_string(DtkMediaSampleFormat format)
{
	switch (format) {
	case DTK_MEDIA_SAMPLE_FORMAT_S16:
		return "s16";
	case DTK_MEDIA_SAMPLE_FORMAT_F32:
		return "f32";
	default:
		return NULL;
	}
}

/**
 * dtk_media_samples_f32_to_s16:
 * @src: (array length=n_samples): interleaved float samples
 * @dst: (array length=n_samples): destination for interleaved S16 samples
 * @n_samples: number of samples (frames multiplied by channels)
 *
 * Converts interleaved float PCM in [-1.0, 1.0] to signed 16-bit PCM,
 * clamping out-of-range values.
 *
 * Since: 0.1
 */
void dtk_media_samples_f32_to_s16(const gfloat *src, gint16 *dst, gsize n_samples)
{
	for (gsize i = 0; i < n_samples; i++) {
		gfloat v = src[i];
		if (isnan(v))
			v = 0.0f;
		if (v > 1.0f)
			v = 1.0f;
		else if (v < -1.0f)
			v = -1.0f;
		dst[i] = (gint16)lrintf(v * 32767.0f);
	}
}

/**
 * dtk_media_samples_s16_to_f32:
 * @src: (array length=n_samples): interleaved S16 samples
 * @dst: (array length=n_samples): destination for interleaved float samples
 * @n_samples: number of samples (frames multiplied by channels)
 *
 * Converts interleaved signed 16-bit PCM to float PCM in [-1.0, 1.0].
 *
 * Since: 0.1
 */
void dtk_media_samples_s16_to_f32(const gint16 *src, gfloat *dst, gsize n_samples)
{
	for (gsize i = 0; i < n_samples; i++)
		dst[i] = (gfloat)src[i] / 32768.0f;
}

/* --- cover art ----------------------------------------------------------- */

DtkMediaCover *dtk_media_cover_new(const guint8 *data, gsize size,
                                   const gchar *mime_type,
                                   const gchar *description,
                                   gint picture_type)
{
	if (!data || size == 0)
		return NULL;
	DtkMediaCover *cover = g_new0(DtkMediaCover, 1);
	cover->data = g_bytes_new(data, size);
	cover->mime_type = g_strdup(mime_type ? mime_type : "application/octet-stream");
	cover->description = g_strdup(description ? description : "");
	cover->picture_type = picture_type;
	return cover;
}

void dtk_media_cover_free(gpointer data)
{
	DtkMediaCover *cover = data;
	if (!cover)
		return;
	if (cover->data)
		g_bytes_unref(cover->data);
	g_free(cover->mime_type);
	g_free(cover->description);
	g_free(cover);
}

/* --- text decoding ------------------------------------------------------- */

static void append_utf8(GString *out, gunichar cp, gboolean *pending_sep)
{
	if (cp == 0)
		return;
	if (*pending_sep && out->len > 0)
		g_string_append_c(out, '/');
	*pending_sep = FALSE;
	if (cp < 0x80) {
		g_string_append_c(out, (gchar)cp);
	} else if (cp < 0x800) {
		g_string_append_c(out, (gchar)(0xC0 | (cp >> 6)));
		g_string_append_c(out, (gchar)(0x80 | (cp & 0x3F)));
	} else if (cp < 0x10000) {
		g_string_append_c(out, (gchar)(0xE0 | (cp >> 12)));
		g_string_append_c(out, (gchar)(0x80 | ((cp >> 6) & 0x3F)));
		g_string_append_c(out, (gchar)(0x80 | (cp & 0x3F)));
	} else if (cp <= 0x10FFFF) {
		g_string_append_c(out, (gchar)(0xF0 | (cp >> 18)));
		g_string_append_c(out, (gchar)(0x80 | ((cp >> 12) & 0x3F)));
		g_string_append_c(out, (gchar)(0x80 | ((cp >> 6) & 0x3F)));
		g_string_append_c(out, (gchar)(0x80 | (cp & 0x3F)));
	}
}

gchar *dtk_media_latin1_to_utf8(const guint8 *data, gsize len)
{
	GString *out = g_string_new(NULL);
	gboolean pending_sep = FALSE;
	for (gsize i = 0; i < len; i++)
		append_utf8(out, data[i], &pending_sep);
	return g_string_free(out, FALSE);
}

gchar *dtk_media_utf16_to_utf8(const guint8 *data, gsize len, gboolean default_be)
{
	GString *out = g_string_new(NULL);
	gboolean be = default_be;
	gsize i = 0;
	if (len >= 2) {
		if (data[0] == 0xFF && data[1] == 0xFE) {
			be = FALSE;
			i = 2;
		} else if (data[0] == 0xFE && data[1] == 0xFF) {
			be = TRUE;
			i = 2;
		}
	}
	gboolean pending_sep = FALSE;
	while (i + 1 < len) {
		guint16 unit = be ? (guint16)((data[i] << 8) | data[i + 1])
		                  : (guint16)(data[i] | (data[i + 1] << 8));
		i += 2;
		if (unit == 0) {
			pending_sep = TRUE;
			continue;
		}
		gunichar cp = unit;
		if (unit >= 0xD800 && unit <= 0xDBFF && i + 1 < len) {
			guint16 lo = be ? (guint16)((data[i] << 8) | data[i + 1])
			                : (guint16)(data[i] | (data[i + 1] << 8));
			if (lo >= 0xDC00 && lo <= 0xDFFF) {
				i += 2;
				cp = 0x10000 + (((gunichar)(unit - 0xD800) << 10) |
				                (gunichar)(lo - 0xDC00));
			} else {
				cp = 0xFFFD;
			}
		} else if (unit >= 0xDC00 && unit <= 0xDFFF) {
			cp = 0xFFFD;
		}
		append_utf8(out, cp, &pending_sep);
	}
	return g_string_free(out, FALSE);
}

gchar *dtk_media_text_to_utf8(const guint8 *data, gsize len, guint encoding)
{
	switch (encoding) {
	case 0:
		return dtk_media_latin1_to_utf8(data, len);
	case 1:
		return dtk_media_utf16_to_utf8(data, len, FALSE);
	case 2:
		return dtk_media_utf16_to_utf8(data, len, TRUE);
	case 3:
	default: {
		/* UTF-8 with embedded NUL used as a multi-value separator. */
		if (memchr(data, '\0', len) == NULL) {
			gchar *s = g_strndup((const gchar *)data, len);
			if (g_utf8_validate(s, -1, NULL))
				return s;
			g_free(s);
			return dtk_media_latin1_to_utf8(data, len);
		}
		GString *out = g_string_new(NULL);
		gboolean pending_sep = FALSE;
		for (gsize i = 0; i < len; i++) {
			if (data[i] == '\0') {
				pending_sep = TRUE;
				continue;
			}
			if (pending_sep && out->len > 0)
				g_string_append_c(out, '/');
			pending_sep = FALSE;
			g_string_append_c(out, (gchar)data[i]);
		}
		gchar *s = g_string_free(out, FALSE);
		if (!g_utf8_validate(s, -1, NULL)) {
			g_free(s);
			return dtk_media_latin1_to_utf8(data, len);
		}
		return s;
	}
	}
}

void dtk_media_tags_set(GHashTable *tags, const gchar *key, const gchar *value,
                        gboolean overwrite)
{
	if (!tags || !key || !value)
		return;
	gchar *v = g_strdup(value);
	g_strstrip(v);
	if (*v == '\0') {
		g_free(v);
		return;
	}
	if (!g_utf8_validate(v, -1, NULL)) {
		gchar *conv = dtk_media_latin1_to_utf8((const guint8 *)v, strlen(v));
		g_free(v);
		v = conv;
	}
	if (!overwrite && g_hash_table_lookup(tags, key) != NULL) {
		g_free(v);
		return;
	}
	g_hash_table_replace(tags, g_strdup(key), v);
}
