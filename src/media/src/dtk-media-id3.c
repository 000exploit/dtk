/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK Media — ID3v2.2/v2.3/v2.4 and ID3v1 metadata/cover parser.
 */
#include "dtk-media-private.h"

#include <string.h>

typedef struct {
	const gchar *frame_id;
	const gchar *tag_key;
} Id3TextMap;

static const Id3TextMap id3_text_map[] = {
	{ "TIT2", DTK_MEDIA_TAG_TITLE }, { "TT2", DTK_MEDIA_TAG_TITLE },
	{ "TPE1", DTK_MEDIA_TAG_ARTIST }, { "TP1", DTK_MEDIA_TAG_ARTIST },
	{ "TPE2", DTK_MEDIA_TAG_ALBUM_ARTIST }, { "TP2", DTK_MEDIA_TAG_ALBUM_ARTIST },
	{ "TALB", DTK_MEDIA_TAG_ALBUM }, { "TAL", DTK_MEDIA_TAG_ALBUM },
	{ "TCON", DTK_MEDIA_TAG_GENRE }, { "TCO", DTK_MEDIA_TAG_GENRE },
	{ "TRCK", DTK_MEDIA_TAG_TRACK_NUMBER }, { "TRK", DTK_MEDIA_TAG_TRACK_NUMBER },
	{ "TPOS", DTK_MEDIA_TAG_DISC_NUMBER }, { "TPA", DTK_MEDIA_TAG_DISC_NUMBER },
	{ "TYER", DTK_MEDIA_TAG_DATE }, { "TYE", DTK_MEDIA_TAG_DATE },
	{ "TDRC", DTK_MEDIA_TAG_DATE },
	{ "TCOM", DTK_MEDIA_TAG_COMPOSER }, { "TCM", DTK_MEDIA_TAG_COMPOSER },
	{ "TCOP", DTK_MEDIA_TAG_COPYRIGHT }, { "TCR", DTK_MEDIA_TAG_COPYRIGHT },
	{ "TSSE", DTK_MEDIA_TAG_ENCODER }, { "TEN", DTK_MEDIA_TAG_ENCODER },
	{ "TPUB", "publisher" }, { "TPB", "publisher" },
	{ "TBPM", "bpm" }, { "TBP", "bpm" },
	{ "TSRC", "isrc" }, { "TRC", "isrc" },
};

static gboolean id3v2_header(const guint8 *data, gsize size,
                             guint8 *version, guint8 *flags, gsize *tag_size)
{
	if (size < 10 || memcmp(data, "ID3", 3) != 0)
		return FALSE;
	if (data[3] < 2 || data[3] > 4)
		return FALSE;
	if ((data[6] | data[7] | data[8] | data[9]) & 0x80)
		return FALSE;
	*version = data[3];
	*flags = data[5];
	*tag_size = ((gsize)(data[6] & 0x7f) << 21) |
	            ((gsize)(data[7] & 0x7f) << 14) |
	            ((gsize)(data[8] & 0x7f) << 7) |
	            (gsize)(data[9] & 0x7f);
	return TRUE;
}

gsize dtk_media_id3v2_parse(const guint8 *data, gsize size,
                            GHashTable *tags, GPtrArray *covers)
{
	guint8 version, flags;
	gsize tag_size;
	if (!id3v2_header(data, size, &version, &flags, &tag_size))
		return 0;

	gsize header_total = 10 + tag_size;
	if (version == 4 && (flags & 0x10))
		header_total += 10; /* footer */
	if (header_total > size)
		header_total = size;
	if (tag_size > size - 10)
		tag_size = size - 10;

	const guint8 *payload = data + 10;
	gsize payload_len = tag_size;
	guint8 *owned = NULL;

	if (flags & 0x80) {
		/* Whole-tag unsynchronisation (v2.2/v2.3; v2.4 tag-level). */
		owned = g_malloc(payload_len ? payload_len : 1);
		gsize out = 0;
		for (gsize i = 0; i < payload_len; i++) {
			owned[out++] = payload[i];
			if (payload[i] == 0xFF && i + 1 < payload_len && payload[i + 1] == 0x00)
				i++;
		}
		payload = owned;
		payload_len = out;
	}

	gsize pos = 0;
	if (flags & 0x40) {
		if (version == 3 && payload_len >= 4) {
			gsize ext = ((gsize)payload[0] << 24) | ((gsize)payload[1] << 16) |
			            ((gsize)payload[2] << 8) | (gsize)payload[3];
			pos = 4 + ext;
		} else if (version == 4 && payload_len >= 4) {
			gsize ext = ((gsize)(payload[0] & 0x7f) << 21) |
			            ((gsize)(payload[1] & 0x7f) << 14) |
			            ((gsize)(payload[2] & 0x7f) << 7) |
			            (gsize)(payload[3] & 0x7f);
			pos = ext;
		}
		if (pos > payload_len)
			pos = payload_len;
	}

	while (pos < payload_len) {
		gchar frame_id[8] = { 0 };
		gsize frame_len;
		const guint8 *frame_flags = NULL;

		if (version == 2) {
			if (payload_len - pos < 6 || payload[pos] == 0)
				break;
			if (payload[pos] < 'A' || payload[pos] > 'Z')
				break;
			memcpy(frame_id, payload + pos, 3);
			frame_len = ((gsize)payload[pos + 3] << 16) |
			            ((gsize)payload[pos + 4] << 8) |
			            (gsize)payload[pos + 5];
			pos += 6;
		} else {
			if (payload_len - pos < 10 || payload[pos] == 0)
				break;
			if (payload[pos] < 'A' || payload[pos] > 'Z')
				break;
			memcpy(frame_id, payload + pos, 4);
			if (version == 4) {
				if (((payload[pos + 4] | payload[pos + 5] |
				      payload[pos + 6] | payload[pos + 7]) & 0x80) != 0)
					break;
				frame_len = ((gsize)(payload[pos + 4] & 0x7f) << 21) |
				            ((gsize)(payload[pos + 5] & 0x7f) << 14) |
				            ((gsize)(payload[pos + 6] & 0x7f) << 7) |
				            (gsize)(payload[pos + 7] & 0x7f);
			} else {
				frame_len = ((gsize)payload[pos + 4] << 24) |
				            ((gsize)payload[pos + 5] << 16) |
				            ((gsize)payload[pos + 6] << 8) |
				            (gsize)payload[pos + 7];
			}
			frame_flags = payload + pos + 8;
			pos += 10;
		}

		if (frame_len == 0 || frame_len > payload_len - pos)
			break;

		const guint8 *frame = payload + pos;
		gsize frame_size = frame_len;
		pos += frame_len;

		guint8 *unescaped = NULL;
		if (version == 3 && frame_flags) {
			if (frame_flags[1] & 0xC0)
				continue; /* compression/encryption unsupported */
			if (frame_flags[1] & 0x20) {
				if (frame_size < 1)
					continue;
				frame++;
				frame_size--;
			}
		} else if (version == 4 && frame_flags) {
			guint8 fmt = frame_flags[1];
			if (fmt & 0x0C)
				continue; /* compression/encryption unsupported */
			if (fmt & 0x40) {
				if (frame_size < 1)
					continue;
				frame++;
				frame_size--;
			}
			if (fmt & 0x01) {
				if (frame_size < 4)
					continue;
				frame += 4;
				frame_size -= 4;
			}
			if (fmt & 0x02) {
				unescaped = g_malloc(frame_size ? frame_size : 1);
				gsize out = 0;
				for (gsize i = 0; i < frame_size; i++) {
					unescaped[out++] = frame[i];
					if (frame[i] == 0xFF && i + 1 < frame_size &&
					    frame[i + 1] == 0x00)
						i++;
				}
				frame = unescaped;
				frame_size = out;
			}
		}

		if (frame_size == 0) {
			g_free(unescaped);
			continue;
		}

		/* --- text frames ------------------------------------------- */
		const gchar *tag_key = NULL;
		for (gsize m = 0; m < G_N_ELEMENTS(id3_text_map); m++) {
			if (strcmp(frame_id, id3_text_map[m].frame_id) == 0) {
				tag_key = id3_text_map[m].tag_key;
				break;
			}
		}
		if (tag_key && tags) {
			guint enc = frame[0];
			if (enc <= 3) {
				gchar *text = dtk_media_text_to_utf8(frame + 1, frame_size - 1, enc);
				dtk_media_tags_set(tags, tag_key, text, TRUE);
				g_free(text);
			}
			g_free(unescaped);
			continue;
		}

		/* --- comment frames ---------------------------------------- */
		if ((strcmp(frame_id, "COMM") == 0 || strcmp(frame_id, "COM") == 0) &&
		    frame_size > 4 && tags) {
			guint enc = frame[0];
			const guint8 *rest = frame + 4; /* skip encoding + language */
			gsize rest_len = frame_size - 4;
			gsize desc_end = 0;
			gboolean found = FALSE;
			if (enc == 0 || enc == 3) {
				for (gsize i = 0; i < rest_len; i++) {
					if (rest[i] == 0) {
						desc_end = i + 1;
						found = TRUE;
						break;
					}
				}
			} else if (enc == 1 || enc == 2) {
				for (gsize i = 0; i + 1 < rest_len; i += 2) {
					if (rest[i] == 0 && rest[i + 1] == 0) {
						desc_end = i + 2;
						found = TRUE;
						break;
					}
				}
			}
			if (found && desc_end < rest_len) {
				gchar *text = dtk_media_text_to_utf8(rest + desc_end,
				                                     rest_len - desc_end, enc);
				dtk_media_tags_set(tags, DTK_MEDIA_TAG_COMMENT, text, FALSE);
				g_free(text);
			}
			g_free(unescaped);
			continue;
		}

		/* --- attached picture -------------------------------------- */
		if (covers && (strcmp(frame_id, "APIC") == 0 || strcmp(frame_id, "PIC") == 0) &&
		    frame_size > 4) {
			guint enc = frame[0];
			const guint8 *p = frame + 1;
			const guint8 *end = frame + frame_size;
			gchar *mime = NULL;
			guint8 pic_type = 0;
			if (strcmp(frame_id, "APIC") == 0) {
				const guint8 *nul = memchr(p, 0, (gsize)(end - p));
				if (!nul || nul == p)
					goto pic_done;
				mime = g_strndup((const gchar *)p, (gsize)(nul - p));
				p = nul + 1;
			} else {
				if ((gsize)(end - p) < 4)
					goto pic_done;
				gchar fmtbuf[4] = { 0 };
				memcpy(fmtbuf, p, 3);
				p += 3;
				if (g_ascii_strcasecmp(fmtbuf, "PNG") == 0)
					mime = g_strdup("image/png");
				else if (g_ascii_strcasecmp(fmtbuf, "JPG") == 0)
					mime = g_strdup("image/jpeg");
				else
					mime = g_strdup_printf("image/%s", fmtbuf);
			}
			if (p >= end)
				goto pic_done;
			pic_type = *p++;
			const guint8 *desc_start = p;
			gsize desc_bytes = 0;
			gboolean found = FALSE;
			if (enc == 0 || enc == 3) {
				for (; p < end; p++) {
					if (*p == 0) {
						desc_bytes = (gsize)(p - desc_start);
						p++;
						found = TRUE;
						break;
					}
				}
			} else if (enc == 1 || enc == 2) {
				while (p + 1 < end) {
					if (p[0] == 0 && p[1] == 0) {
						desc_bytes = (gsize)(p - desc_start);
						p += 2;
						found = TRUE;
						break;
					}
					p += 2;
				}
			}
			if (found && p < end) {
				gchar *desc = dtk_media_text_to_utf8(desc_start, desc_bytes, enc);
				DtkMediaCover *cover = dtk_media_cover_new(p, (gsize)(end - p),
				                                           mime, desc, pic_type);
				if (cover)
					g_ptr_array_add(covers, cover);
				g_free(desc);
			}
pic_done:
			g_free(mime);
			g_free(unescaped);
			continue;
		}

		g_free(unescaped);
	}

	g_free(owned);
	return header_total;
}

static gchar *trim_id3v1_field(const guint8 *field, gsize len)
{
	/* Trailing NULs/spaces are padding; trim both ends after conversion. */
	gsize actual = len;
	while (actual > 0 && (field[actual - 1] == 0 || field[actual - 1] == ' '))
		actual--;
	gchar *s = dtk_media_latin1_to_utf8(field, actual);
	g_strstrip(s);
	if (*s == '\0') {
		g_free(s);
		return NULL;
	}
	return s;
}

void dtk_media_id3v1_parse(const guint8 *data, gsize size, GHashTable *tags)
{
	if (!tags || size < 128)
		return;
	const guint8 *v1 = data + size - 128;
	if (memcmp(v1, "TAG", 3) != 0)
		return;
	gchar *values[5];
	values[0] = trim_id3v1_field(v1 + 3, 30);
	values[1] = trim_id3v1_field(v1 + 33, 30);
	values[2] = trim_id3v1_field(v1 + 63, 30);
	values[3] = trim_id3v1_field(v1 + 93, 4);
	values[4] = trim_id3v1_field(v1 + 97, 28);
	const gchar *keys[5] = {
		DTK_MEDIA_TAG_TITLE, DTK_MEDIA_TAG_ARTIST, DTK_MEDIA_TAG_ALBUM,
		DTK_MEDIA_TAG_DATE, DTK_MEDIA_TAG_COMMENT
	};
	for (gsize i = 0; i < 5; i++) {
		if (values[i]) {
			dtk_media_tags_set(tags, keys[i], values[i], FALSE);
			g_free(values[i]);
		}
	}
	if (v1[125] == 0 && v1[126] != 0) {
		gchar *track = g_strdup_printf("%u", v1[126]);
		dtk_media_tags_set(tags, DTK_MEDIA_TAG_TRACK_NUMBER, track, FALSE);
		g_free(track);
	}
}
