/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK Media — FLAC / Ogg Vorbis comments, FLAC pictures and WAV INFO parser.
 */
#include "dtk-media-private.h"

#include <string.h>

static guint32 read_be32(const guint8 *p)
{
	return ((guint32)p[0] << 24) | ((guint32)p[1] << 16) |
	       ((guint32)p[2] << 8) | (guint32)p[3];
}

static guint32 read_le32(const guint8 *p)
{
	return (guint32)p[0] | ((guint32)p[1] << 8) |
	       ((guint32)p[2] << 16) | ((guint32)p[3] << 24);
}

void dtk_media_parse_flac_picture(const guint8 *data, gsize size, GPtrArray *covers)
{
	if (!covers || size < 32)
		return;
	gsize p = 0;
	guint32 pic_type = read_be32(data + p);
	p += 4;
	guint32 mime_len = read_be32(data + p);
	p += 4;
	if (mime_len > size - p)
		return;
	gchar *mime = g_strndup((const gchar *)data + p, mime_len);
	p += mime_len;
	if (size - p < 4) {
		g_free(mime);
		return;
	}
	guint32 desc_len = read_be32(data + p);
	p += 4;
	if (desc_len > size - p) {
		g_free(mime);
		return;
	}
	gchar *desc = g_strndup((const gchar *)data + p, desc_len);
	p += desc_len;
	if (size - p < 20) {
		g_free(mime);
		g_free(desc);
		return;
	}
	p += 16; /* width, height, depth, colors */
	guint32 img_len = read_be32(data + p);
	p += 4;
	if (img_len == 0 || img_len > size - p) {
		g_free(mime);
		g_free(desc);
		return;
	}
	DtkMediaCover *cover = dtk_media_cover_new(data + p, img_len, mime, desc,
	                                           (gint)pic_type);
	if (cover)
		g_ptr_array_add(covers, cover);
	g_free(mime);
	g_free(desc);
}

static gchar *normalize_vorbis_key(const gchar *key)
{
	gchar *out = g_ascii_strdown(key, -1);
	for (gchar *p = out; *p; p++) {
		if (*p == '_' || *p == ' ')
			*p = '-';
	}
	return out;
}

void dtk_media_parse_vorbis_comment_pair(const gchar *entry,
                                         GHashTable *tags, GPtrArray *covers)
{
	if (!entry)
		return;
	const gchar *eq = strchr(entry, '=');
	if (!eq || eq == entry)
		return;
	gchar *key = g_ascii_strdown(entry, (gssize)(eq - entry));
	const gchar *value = eq + 1;
	if (strcmp(key, "metadata_block_picture") == 0) {
		if (covers) {
			gsize out_len = 0;
			guchar *blob = g_base64_decode(value, &out_len);
			if (blob) {
				dtk_media_parse_flac_picture(blob, out_len, covers);
				g_free(blob);
			}
		}
		g_free(key);
		return;
	}
	if (tags) {
		const gchar *tag_key = NULL;
		if (strcmp(key, "title") == 0)
			tag_key = DTK_MEDIA_TAG_TITLE;
		else if (strcmp(key, "artist") == 0)
			tag_key = DTK_MEDIA_TAG_ARTIST;
		else if (strcmp(key, "album") == 0)
			tag_key = DTK_MEDIA_TAG_ALBUM;
		else if (strcmp(key, "albumartist") == 0 || strcmp(key, "album-artist") == 0)
			tag_key = DTK_MEDIA_TAG_ALBUM_ARTIST;
		else if (strcmp(key, "genre") == 0)
			tag_key = DTK_MEDIA_TAG_GENRE;
		else if (strcmp(key, "date") == 0 || strcmp(key, "year") == 0)
			tag_key = DTK_MEDIA_TAG_DATE;
		else if (strcmp(key, "tracknumber") == 0 || strcmp(key, "track-number") == 0)
			tag_key = DTK_MEDIA_TAG_TRACK_NUMBER;
		else if (strcmp(key, "tracktotal") == 0 || strcmp(key, "totaltracks") == 0)
			tag_key = "track-total";
		else if (strcmp(key, "discnumber") == 0 || strcmp(key, "disc-number") == 0)
			tag_key = DTK_MEDIA_TAG_DISC_NUMBER;
		else if (strcmp(key, "comment") == 0 || strcmp(key, "description") == 0)
			tag_key = DTK_MEDIA_TAG_COMMENT;
		else if (strcmp(key, "composer") == 0)
			tag_key = DTK_MEDIA_TAG_COMPOSER;
		else if (strcmp(key, "copyright") == 0)
			tag_key = DTK_MEDIA_TAG_COPYRIGHT;
		else if (strcmp(key, "encoder") == 0 || strcmp(key, "encoded-by") == 0)
			tag_key = DTK_MEDIA_TAG_ENCODER;
		else if (strcmp(key, "organization") == 0 || strcmp(key, "publisher") == 0)
			tag_key = "publisher";
		else if (strcmp(key, "bpm") == 0)
			tag_key = "bpm";
		else if (strcmp(key, "isrc") == 0)
			tag_key = "isrc";

		gchar *norm = NULL;
		if (!tag_key) {
			norm = normalize_vorbis_key(key);
			tag_key = norm;
		}
		if (tag_key)
			dtk_media_tags_set(tags, tag_key, value, TRUE);
		g_free(norm);
	}
	g_free(key);
}

void dtk_media_parse_vorbis_comment_block(const guint8 *data, gsize size,
                                          GHashTable *tags, GPtrArray *covers)
{
	if (size < 8)
		return;
	gsize p = 0;
	guint32 vendor_len = read_le32(data + p);
	p += 4;
	if (vendor_len > size - p)
		return;
	p += vendor_len;
	if (size - p < 4)
		return;
	guint32 count = read_le32(data + p);
	p += 4;
	for (guint32 i = 0; i < count; i++) {
		if (size - p < 4)
			break;
		guint32 len = read_le32(data + p);
		p += 4;
		if (len > size - p)
			break;
		gchar *entry = g_strndup((const gchar *)data + p, len);
		dtk_media_parse_vorbis_comment_pair(entry, tags, covers);
		g_free(entry);
		p += len;
	}
}

void dtk_media_flac_parse_metadata(const guint8 *data, gsize size,
                                   GHashTable *tags, GPtrArray *covers)
{
	gsize off = dtk_media_id3v2_parse(data, size, NULL, NULL);
	if (size - off < 4 || memcmp(data + off, "fLaC", 4) != 0)
		return;
	gsize pos = off + 4;
	while (pos + 4 <= size) {
		guint8 hdr = data[pos];
		guint8 type = hdr & 0x7f;
		gboolean last = (hdr & 0x80) != 0;
		gsize len = ((gsize)data[pos + 1] << 16) |
		            ((gsize)data[pos + 2] << 8) |
		            (gsize)data[pos + 3];
		pos += 4;
		if (len > size - pos)
			break;
		if (type == 4)
			dtk_media_parse_vorbis_comment_block(data + pos, len, tags, covers);
		else if (type == 6)
			dtk_media_parse_flac_picture(data + pos, len, covers);
		pos += len;
		if (last)
			break;
	}
}

static gchar *wav_info_value(const guint8 *data, gsize len)
{
	while (len > 0 && data[len - 1] == 0)
		len--;
	gchar *s = g_strndup((const gchar *)data, len);
	g_strstrip(s);
	if (*s == '\0') {
		g_free(s);
		return NULL;
	}
	if (!g_utf8_validate(s, -1, NULL)) {
		gchar *conv = dtk_media_latin1_to_utf8(data, len);
		g_free(s);
		s = conv;
		g_strstrip(s);
		if (*s == '\0') {
			g_free(s);
			return NULL;
		}
	}
	return s;
}

void dtk_media_wav_info_parse(const guint8 *data, gsize size,
                              GHashTable *tags, GPtrArray *covers)
{
	if (size < 12 || memcmp(data, "RIFF", 4) != 0 || memcmp(data + 8, "WAVE", 4) != 0)
		return;
	gsize pos = 12;
	while (pos + 8 <= size) {
		const guint8 *id = data + pos;
		guint32 chunk_len = read_le32(data + pos + 4);
		gsize body = pos + 8;
		if (chunk_len > size - body)
			chunk_len = (guint32)(size - body);
		if (memcmp(id, "LIST", 4) == 0 && chunk_len >= 4 &&
		    memcmp(data + body, "INFO", 4) == 0) {
			gsize sp = body + 4;
			gsize end = body + chunk_len;
			while (sp + 8 <= end) {
				const guint8 *sid = data + sp;
				guint32 slen = read_le32(data + sp + 4);
				gsize sbody = sp + 8;
				if (slen > end - sbody)
					slen = (guint32)(end - sbody);
				const gchar *key = NULL;
				if (memcmp(sid, "INAM", 4) == 0)
					key = DTK_MEDIA_TAG_TITLE;
				else if (memcmp(sid, "IART", 4) == 0)
					key = DTK_MEDIA_TAG_ARTIST;
				else if (memcmp(sid, "IPRD", 4) == 0)
					key = DTK_MEDIA_TAG_ALBUM;
				else if (memcmp(sid, "ICMT", 4) == 0)
					key = DTK_MEDIA_TAG_COMMENT;
				else if (memcmp(sid, "ICRD", 4) == 0)
					key = DTK_MEDIA_TAG_DATE;
				else if (memcmp(sid, "IGNR", 4) == 0)
					key = DTK_MEDIA_TAG_GENRE;
				else if (memcmp(sid, "ITRK", 4) == 0 || memcmp(sid, "TRCK", 4) == 0)
					key = DTK_MEDIA_TAG_TRACK_NUMBER;
				else if (memcmp(sid, "ISFT", 4) == 0)
					key = DTK_MEDIA_TAG_ENCODER;
				if (key) {
					gchar *value = wav_info_value(data + sbody, slen);
					if (value) {
						dtk_media_tags_set(tags, key, value, TRUE);
						g_free(value);
					}
				}
				sp = sbody + slen + (slen & 1);
			}
		} else if ((memcmp(id, "id3 ", 4) == 0 || memcmp(id, "ID3 ", 4) == 0) &&
		           chunk_len > 0) {
			dtk_media_id3v2_parse(data + body, chunk_len, tags, covers);
		}
		pos = body + chunk_len + (chunk_len & 1);
	}
}
