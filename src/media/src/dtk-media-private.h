/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK Media — internal shared declarations.
 */
#ifndef __DTK_MEDIA_PRIVATE_H__
#define __DTK_MEDIA_PRIVATE_H__

#include <dtk-media/dtk-media.h>
#include <string.h>

G_BEGIN_DECLS

/* --- cover art ----------------------------------------------------------- */

typedef struct {
	GBytes *data;
	gchar *mime_type;
	gchar *description;
	gint picture_type;
} DtkMediaCover;

DtkMediaCover *dtk_media_cover_new(const guint8 *data, gsize size,
                                   const gchar *mime_type,
                                   const gchar *description,
                                   gint picture_type);
void dtk_media_cover_free(gpointer cover);

/* --- metadata helpers ---------------------------------------------------- */

void dtk_media_tags_set(GHashTable *tags, const gchar *key, const gchar *value,
                        gboolean overwrite);
gchar *dtk_media_latin1_to_utf8(const guint8 *data, gsize len);
gchar *dtk_media_utf16_to_utf8(const guint8 *data, gsize len, gboolean default_be);
gchar *dtk_media_text_to_utf8(const guint8 *data, gsize len, guint encoding);

/* ID3v2 parsing returns the total number of bytes occupied by the tag. */
gsize dtk_media_id3v2_parse(const guint8 *data, gsize size,
                            GHashTable *tags, GPtrArray *covers);
void dtk_media_id3v1_parse(const guint8 *data, gsize size, GHashTable *tags);
void dtk_media_wav_info_parse(const guint8 *data, gsize size,
                              GHashTable *tags, GPtrArray *covers);
void dtk_media_parse_vorbis_comment_pair(const gchar *entry,
                                         GHashTable *tags, GPtrArray *covers);
void dtk_media_parse_vorbis_comment_block(const guint8 *data, gsize size,
                                          GHashTable *tags, GPtrArray *covers);
void dtk_media_parse_flac_picture(const guint8 *data, gsize size, GPtrArray *covers);
void dtk_media_flac_parse_metadata(const guint8 *data, gsize size,
                                   GHashTable *tags, GPtrArray *covers);
void dtk_media_ogg_parse_metadata(GBytes *bytes,
                                  GHashTable *tags, GPtrArray *covers);

/* --- decoder vtable ------------------------------------------------------ */

typedef struct _DtkMediaDecoder DtkMediaDecoder;

typedef struct {
	gssize (*read_frames)(DtkMediaDecoder *dec, gfloat *out, guint max_frames,
	                      GError **error);
	gboolean (*seek_frame)(DtkMediaDecoder *dec, gint64 frame, GError **error);
	void (*destroy)(DtkMediaDecoder *dec);
} DtkMediaDecoderOps;

struct _DtkMediaDecoder {
	const DtkMediaDecoderOps *ops;
	gchar *format;
	guint sample_rate;
	guint channels;
	guint bitrate_kbps;
	gint64 total_frames;
	gint64 position_frames;
	GBytes *bytes;
	gpointer priv;
};

DtkMediaDecoder *dtk_media_decoder_open(GBytes *bytes, const gchar *hint_format,
                                        GError **error);
gssize dtk_media_decoder_read_frames(DtkMediaDecoder *dec, gfloat *out,
                                     guint max_frames, GError **error);
gboolean dtk_media_decoder_seek_frame(DtkMediaDecoder *dec, gint64 frame,
                                      GError **error);
void dtk_media_decoder_free(DtkMediaDecoder *dec);

/* Per-format constructors (implemented in separate translation units). */
DtkMediaDecoder *dtk_media_mp3_decoder_open(GBytes *bytes, GError **error);
DtkMediaDecoder *dtk_media_flac_decoder_open(GBytes *bytes, GError **error);
DtkMediaDecoder *dtk_media_wav_decoder_open(GBytes *bytes, GError **error);
DtkMediaDecoder *dtk_media_ogg_decoder_open(GBytes *bytes, GError **error);

/* Backend constructors (compiled when the backend feature is enabled). */
DtkAudioSink *dtk_alsa_audio_sink_new(void);
DtkAudioSink *dtk_pipewire_audio_sink_new(void);
void dtk_audio_sink_finalize_close(DtkAudioSink *self);

/* --- image codec limits and optional backends ---------------------------- */
/* Conservative wrapper limits applied before any decoder allocates pixels. */
#define DTK_MEDIA_IMAGE_MAX_DIMENSION 8192u
#define DTK_MEDIA_IMAGE_MAX_PIXELS (16u * 1024u * 1024u)
#define DTK_MEDIA_IMAGE_MAX_BYTES (64u * 1024u * 1024u)

gboolean dtk_media_image_dimensions_valid(guint width, guint height,
                                          gsize *stride_out, gsize *size_out);
void dtk_media_stb_set_budget(gsize bytes);

#ifdef DTK_MEDIA_HAVE_WEBP
const DtkMediaImageCodec *dtk_media_image_webp_codec(void);
#endif
#ifdef DTK_MEDIA_HAVE_TIFF
const DtkMediaImageCodec *dtk_media_image_tiff_codec(void);
#endif
#ifdef DTK_MEDIA_HAVE_JPEG
const DtkMediaImageCodec *dtk_media_image_jpeg_codec(void);
#endif

G_END_DECLS

#endif /* __DTK_MEDIA_PRIVATE_H__ */
