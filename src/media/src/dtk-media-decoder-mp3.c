/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK Media — MP3 decoder using minimp3 with a built frame index for
 * duration calculation and accurate seeking.
 */
#include "dtk-media-private.h"

#define MINIMP3_FLOAT_OUTPUT
#include "../third_party/minimp3.h"

#include <limits.h>

typedef struct {
	gint64 sample_offset; /* samples per channel before this frame */
	gsize offset;         /* byte offset of frame sync in file */
	gint samples;         /* samples per channel in this frame */
} Mp3Frame;

typedef struct {
	mp3dec_t dec;
	GPtrArray *frames;
	guint frame_idx;
	guint sample_offset;
	gfloat frame_pcm[MINIMP3_MAX_SAMPLES_PER_FRAME];
	guint frame_samples;
	gboolean frame_valid;
	const guint8 *data;
	gsize audio_end;
} Mp3Priv;

static gboolean mp3_frame_is_metadata(const guint8 *frame, gsize len)
{
	gsize limit = len < 80 ? len : 80;
	for (gsize i = 4; i + 4 <= limit; i++) {
		if (memcmp(frame + i, "Xing", 4) == 0 ||
		    memcmp(frame + i, "Info", 4) == 0 ||
		    memcmp(frame + i, "VBRI", 4) == 0)
			return TRUE;
	}
	return FALSE;
}

static gssize mp3_read_frames(DtkMediaDecoder *dec, gfloat *out, guint max_frames,
                              GError **error)
{
	Mp3Priv *priv = dec->priv;
	guint produced = 0;
	while (produced < max_frames && priv->frame_idx < priv->frames->len) {
		if (!priv->frame_valid) {
			Mp3Frame *frame = g_ptr_array_index(priv->frames, priv->frame_idx);
			mp3dec_frame_info_t info;
			memset(&info, 0, sizeof(info));
			gint64 rem64 = (gint64)priv->audio_end - (gint64)frame->offset;
			if (rem64 <= 0) {
				g_set_error_literal(error, DTK_MEDIA_ERROR,
				                    DTK_MEDIA_ERROR_INVALID_DATA,
				                    "Corrupt MP3 frame index");
				return -1;
			}
			int rem = rem64 > INT_MAX ? INT_MAX : (int)rem64;
			int n = mp3dec_decode_frame(&priv->dec, priv->data + frame->offset, rem,
			                            priv->frame_pcm, &info);
			if (n <= 0 || info.frame_bytes <= 0 ||
			    info.hz != (int)dec->sample_rate ||
			    info.channels != (int)dec->channels) {
				g_set_error(error, DTK_MEDIA_ERROR, DTK_MEDIA_ERROR_INVALID_DATA,
				            "MP3 decoding failed at frame %u", priv->frame_idx);
				return -1;
			}
			priv->frame_samples = (guint)n;
			priv->frame_valid = TRUE;
		}
		guint n = priv->frame_samples;
		if (priv->sample_offset >= n) {
			priv->frame_idx++;
			priv->sample_offset = 0;
			priv->frame_valid = FALSE;
			continue;
		}
		guint avail = n - priv->sample_offset;
		guint take = MIN(avail, max_frames - produced);
		memcpy(out + (gsize)produced * dec->channels,
		       priv->frame_pcm + (gsize)priv->sample_offset * dec->channels,
		       (gsize)take * dec->channels * sizeof(gfloat));
		produced += take;
		priv->sample_offset += take;
		dec->position_frames += take;
		if (priv->sample_offset >= n) {
			priv->frame_idx++;
			priv->sample_offset = 0;
			priv->frame_valid = FALSE;
		}
	}
	return (gssize)produced;
}

static gboolean mp3_seek_frame(DtkMediaDecoder *dec, gint64 target, GError **error)
{
	Mp3Priv *priv = dec->priv;
	guint count = priv->frames->len;
	/* Reset at EOF: no priming needed. */
	if (target >= dec->total_frames || count == 0) {
		mp3dec_init(&priv->dec);
		priv->frame_idx = count;
		priv->sample_offset = 0;
		priv->frame_valid = FALSE;
		dec->position_frames = dec->total_frames;
		return TRUE;
	}
	/* Binary search for the frame containing target. */
	guint lo = 0;
	guint hi = count;
	while (lo + 1 < hi) {
		guint mid = lo + (hi - lo) / 2;
		Mp3Frame *f = g_ptr_array_index(priv->frames, mid);
		if (f->sample_offset <= target)
			lo = mid;
		else
			hi = mid;
	}
	Mp3Frame *frame = g_ptr_array_index(priv->frames, lo);
	mp3dec_init(&priv->dec);
	/* Warm up the bit reservoir with up to two preceding frames. */
	guint prime_start = lo >= 2 ? lo - 2 : 0;
	gfloat scratch[MINIMP3_MAX_SAMPLES_PER_FRAME];
	for (guint i = prime_start; i < lo; i++) {
		Mp3Frame *pf = g_ptr_array_index(priv->frames, i);
		gint64 rem64 = (gint64)priv->audio_end - (gint64)pf->offset;
		if (rem64 <= 0)
			break;
		int rem = rem64 > INT_MAX ? INT_MAX : (int)rem64;
		mp3dec_frame_info_t info;
		memset(&info, 0, sizeof(info));
		mp3dec_decode_frame(&priv->dec, priv->data + pf->offset, rem, scratch, &info);
	}
	priv->frame_idx = lo;
	priv->frame_valid = FALSE;
	priv->frame_samples = 0;
	gint64 in_frame = target - frame->sample_offset;
	if (in_frame < 0)
		in_frame = 0;
	if (in_frame > frame->samples)
		in_frame = frame->samples;
	priv->sample_offset = (guint)in_frame;
	dec->position_frames = target;
	(void)error;
	return TRUE;
}

static void mp3_destroy(DtkMediaDecoder *dec)
{
	Mp3Priv *priv = dec->priv;
	if (priv) {
		if (priv->frames)
			g_ptr_array_unref(priv->frames);
		g_free(priv);
	}
	if (dec->bytes)
		g_bytes_unref(dec->bytes);
	g_free(dec->format);
	g_free(dec);
}

static const DtkMediaDecoderOps mp3_ops = {
	.read_frames = mp3_read_frames,
	.seek_frame = mp3_seek_frame,
	.destroy = mp3_destroy,
};

DtkMediaDecoder *dtk_media_mp3_decoder_open(GBytes *bytes, GError **error)
{
	gsize size = 0;
	const guint8 *data = g_bytes_get_data(bytes, &size);
	gsize start = dtk_media_id3v2_parse(data, size, NULL, NULL);
	if (start > size)
		start = size;
	gsize end = size;
	if (end - start >= 128 && memcmp(data + end - 128, "TAG", 3) == 0)
		end -= 128;
	if (end <= start || end - start > (gsize)INT_MAX) {
		g_set_error_literal(error, DTK_MEDIA_ERROR, DTK_MEDIA_ERROR_INVALID_DATA,
		                    "Invalid MP3 data");
		return NULL;
	}

	Mp3Priv *priv = g_new0(Mp3Priv, 1);
	priv->frames = g_ptr_array_new_with_free_func(g_free);
	priv->data = data;
	priv->audio_end = end;
	mp3dec_init(&priv->dec);

	/* Scan frames without decoding PCM to build the seek/duration index. */
	mp3dec_t scan;
	mp3dec_init(&scan);
	gsize pos = start;
	gint64 total_samples = 0;
	guint sample_rate = 0;
	guint channels = 0;
	guint64 bitrate_sum = 0;
	guint bitrate_count = 0;

	while (pos + 4 <= end) {
		mp3dec_frame_info_t info;
		memset(&info, 0, sizeof(info));
		gint64 rem64 = (gint64)end - (gint64)pos;
		int rem = rem64 > INT_MAX ? INT_MAX : (int)rem64;
		int samples = mp3dec_decode_frame(&scan, data + pos, rem, NULL, &info);
		if (info.frame_bytes <= 0)
			break;
		if (info.hz <= 0 || info.channels <= 0) {
			pos += (gsize)info.frame_bytes;
			continue;
		}
		gsize frame_start = pos + (gsize)info.frame_offset;
		gsize frame_len = (gsize)info.frame_bytes - (gsize)info.frame_offset;
		if (frame_start + frame_len > end)
			break;
		pos += (gsize)info.frame_bytes;

		if (sample_rate == 0) {
			sample_rate = (guint)info.hz;
			channels = (guint)info.channels;
		}
		if ((guint)info.hz != sample_rate || (guint)info.channels != channels)
			continue;
		bitrate_sum += (guint)info.bitrate_kbps;
		bitrate_count++;
		if (samples <= 0)
			continue;
		if (mp3_frame_is_metadata(data + frame_start, frame_len))
			continue;
		Mp3Frame *frame = g_new0(Mp3Frame, 1);
		frame->sample_offset = total_samples;
		frame->offset = frame_start;
		frame->samples = samples;
		g_ptr_array_add(priv->frames, frame);
		total_samples += samples;
	}

	if (priv->frames->len == 0 || sample_rate == 0 || channels == 0) {
		g_ptr_array_unref(priv->frames);
		g_free(priv);
		g_set_error_literal(error, DTK_MEDIA_ERROR, DTK_MEDIA_ERROR_INVALID_DATA,
		                    "No MP3 audio frames found");
		return NULL;
	}

	DtkMediaDecoder *dec = g_new0(DtkMediaDecoder, 1);
	dec->ops = &mp3_ops;
	dec->format = g_strdup(DTK_MEDIA_FORMAT_MP3);
	dec->bytes = g_bytes_ref(bytes);
	dec->priv = priv;
	dec->sample_rate = sample_rate;
	dec->channels = channels;
	dec->total_frames = total_samples;
	dec->position_frames = 0;
	if (bitrate_count > 0)
		dec->bitrate_kbps = (guint)((bitrate_sum + bitrate_count / 2) / bitrate_count);
	return dec;
}
