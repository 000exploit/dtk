/*
 * SPDX-License-Identifier: LGPL-2.1-or-later
 *
 * Vala bindings for libdtk-media-1 (audio streams, audio sinks, image codec
 * registry and decoded image buffers).  Mirrors the public C API in
 * <dtk-media/dtk-media.h>.
 */
[CCode (cheader_filename = "dtk-media/dtk-media.h", cprefix = "DtkMedia", lower_case_cprefix = "dtk_media_")]
namespace DtkMedia {
	/**
	 * Error domain and codes for DTK Media operations.
	 */
	[CCode (cname = "DtkMediaErrorCode",
	       cprefix = "DTK_MEDIA_ERROR_", has_type_id = false)]
	public errordomain Error {
		FAILED = 0,
		UNSUPPORTED,
		INVALID_DATA,
		NOT_FOUND,
		IO,
		EOF,
		NOT_SEEKABLE,
		CLOSED,
		NO_BACKEND,
		INVALID_ARGUMENT,
		STATE;

		/**
		 * Quark.
		 */
		[CCode (cname = "dtk_media_error_quark")]
		public static GLib.Quark quark ();
	}

	/**
	 * Interleaved PCM sample formats exchanged with streams and sinks.
	 */
	[CCode (cname = "DtkMediaSampleFormat",
	       cprefix = "DTK_MEDIA_SAMPLE_FORMAT_", has_type_id = false)]
	public enum SampleFormat {
		S16 = 0,
		F32 = 1
	}

	/**
	 * Sample format get bytes per sample.
	 */
	[CCode (cname = "dtk_media_sample_format_get_bytes_per_sample")]
	public static uint sample_format_get_bytes_per_sample (DtkMedia.SampleFormat format);

	/**
	 * Sample format to string.
	 */
	[CCode (cname = "dtk_media_sample_format_to_string")]
	public static unowned string? sample_format_to_string (DtkMedia.SampleFormat format);

	/**
	 * Samples f32 to s16.
	 */
	[CCode (cname = "dtk_media_samples_f32_to_s16")]
	public static void samples_f32_to_s16 ([CCode (array_length = false)] float[] src,
					       [CCode (array_length = false)] int16[] dst,
					       size_t n_samples);

	/**
	 * Samples s16 to f32.
	 */
	[CCode (cname = "dtk_media_samples_s16_to_f32")]
	public static void samples_s16_to_f32 ([CCode (array_length = false)] int16[] src,
					       [CCode (array_length = false)] float[] dst,
					       size_t n_samples);

	[CCode (cname = "DTK_MEDIA_TAG_TITLE")]
	public const string TAG_TITLE;
	[CCode (cname = "DTK_MEDIA_TAG_ARTIST")]
	public const string TAG_ARTIST;
	[CCode (cname = "DTK_MEDIA_TAG_ALBUM")]
	public const string TAG_ALBUM;
	[CCode (cname = "DTK_MEDIA_TAG_ALBUM_ARTIST")]
	public const string TAG_ALBUM_ARTIST;
	[CCode (cname = "DTK_MEDIA_TAG_GENRE")]
	public const string TAG_GENRE;
	[CCode (cname = "DTK_MEDIA_TAG_DATE")]
	public const string TAG_DATE;
	[CCode (cname = "DTK_MEDIA_TAG_TRACK_NUMBER")]
	public const string TAG_TRACK_NUMBER;
	[CCode (cname = "DTK_MEDIA_TAG_DISC_NUMBER")]
	public const string TAG_DISC_NUMBER;
	[CCode (cname = "DTK_MEDIA_TAG_COMMENT")]
	public const string TAG_COMMENT;
	[CCode (cname = "DTK_MEDIA_TAG_COMPOSER")]
	public const string TAG_COMPOSER;
	[CCode (cname = "DTK_MEDIA_TAG_COPYRIGHT")]
	public const string TAG_COPYRIGHT;
	[CCode (cname = "DTK_MEDIA_TAG_ENCODER")]
	public const string TAG_ENCODER;

	[CCode (cname = "DTK_MEDIA_FORMAT_MP3")]
	public const string FORMAT_MP3;
	[CCode (cname = "DTK_MEDIA_FORMAT_FLAC")]
	public const string FORMAT_FLAC;
	[CCode (cname = "DTK_MEDIA_FORMAT_WAV")]
	public const string FORMAT_WAV;
	[CCode (cname = "DTK_MEDIA_FORMAT_OGG")]
	public const string FORMAT_OGG;

	/**
	 * Unified seekable audio decoding stream (DtkMediaStream).
	 */
	[CCode (cname = "DtkMediaStream", type_id = "dtk_media_stream_get_type ()")]
	public class Stream : GLib.Object {
		/**
		 * Opens a media stream from a local file path; format is sniffed from
		 * content with the extension as a hint.
		 */
		[CCode (cname = "dtk_media_stream_new_for_path", has_construct_function = false)]
		public Stream.for_path (string path) throws GLib.Error;

		[CCode (cname = "dtk_media_stream_new_for_file", has_construct_function = false)]
		public Stream.for_file (GLib.File file) throws GLib.Error;

		[CCode (cname = "dtk_media_stream_new_for_gio_stream", has_construct_function = false)]
		public Stream.for_gio_stream (GLib.InputStream stream, string? hint_format = null) throws GLib.Error;

		/**
		 * Decodes up to @max_frames PCM frames into @buffer in the current
		 * output format; returns frames decoded, 0 at EOF or -1 on error.
		 */
		[CCode (cname = "dtk_media_stream_read_frames")]
		public ssize_t read_frames ([CCode (array_length = false)] uint8[] buffer, uint max_frames) throws GLib.Error;

		/**
		 * Read.
		 */
		[CCode (cname = "dtk_media_stream_read")]
		public ssize_t read ([CCode (array_length = false)] uint8[] buffer, size_t max_bytes) throws GLib.Error;

		/**
		 * Seeks to @position_us microseconds from the start of the stream.
		 */
		[CCode (cname = "dtk_media_stream_seek")]
		public bool seek (int64 position_us) throws GLib.Error;

		/**
		 * Close.
		 */
		[CCode (cname = "dtk_media_stream_close")]
		public void close ();

		/**
		 * Returns whether closed.
		 */
		[CCode (cname = "dtk_media_stream_is_closed")]
		public bool is_closed ();

		/**
		 * Eof.
		 */
		[CCode (cname = "dtk_media_stream_eof")]
		public bool eof ();

		/**
		 * Returns the position us.
		 */
		[CCode (cname = "dtk_media_stream_get_position_us")]
		public int64 get_position_us ();

		/**
		 * Returns the duration us.
		 */
		[CCode (cname = "dtk_media_stream_get_duration_us")]
		public int64 get_duration_us ();

		/**
		 * Returns the sample rate.
		 */
		[CCode (cname = "dtk_media_stream_get_sample_rate")]
		public uint get_sample_rate ();

		/**
		 * Returns the channels.
		 */
		[CCode (cname = "dtk_media_stream_get_channels")]
		public uint get_channels ();

		/**
		 * Returns the bitrate kbps.
		 */
		[CCode (cname = "dtk_media_stream_get_bitrate_kbps")]
		public uint get_bitrate_kbps ();

		/**
		 * Returns whether seekable.
		 */
		[CCode (cname = "dtk_media_stream_is_seekable")]
		public bool is_seekable ();

		/**
		 * Returns the format.
		 */
		[CCode (cname = "dtk_media_stream_get_format")]
		public unowned string? get_format ();

		/**
		 * Returns the uri.
		 */
		[CCode (cname = "dtk_media_stream_get_uri")]
		public unowned string? get_uri ();

		/**
		 * Returns the path.
		 */
		[CCode (cname = "dtk_media_stream_get_path")]
		public unowned string? get_path ();

		/**
		 * Returns the output format.
		 */
		[CCode (cname = "dtk_media_stream_get_output_format")]
		public DtkMedia.SampleFormat get_output_format ();

		/**
		 * Sets the output format.
		 */
		[CCode (cname = "dtk_media_stream_set_output_format")]
		public void set_output_format (DtkMedia.SampleFormat format);

		[CCode (cname = "dtk_media_stream_get_metadata")]
		public unowned GLib.HashTable<string, string> get_metadata ();

		/**
		 * Returns the metadata value.
		 */
		[CCode (cname = "dtk_media_stream_get_metadata_value")]
		public unowned string? get_metadata_value (string key);

		/**
		 * Returns the title.
		 */
		[CCode (cname = "dtk_media_stream_get_title")]
		public unowned string? get_title ();

		/**
		 * Returns the artist.
		 */
		[CCode (cname = "dtk_media_stream_get_artist")]
		public unowned string? get_artist ();

		/**
		 * Returns the album.
		 */
		[CCode (cname = "dtk_media_stream_get_album")]
		public unowned string? get_album ();

		/**
		 * Returns the cover count.
		 */
		[CCode (cname = "dtk_media_stream_get_cover_count")]
		public uint get_cover_count ();

		/**
		 * Returns the primary embedded cover image bytes, or null; @mime_type is
		 * borrowed and remains valid while the stream is alive.
		 */
		[CCode (cname = "dtk_media_stream_get_cover")]
		public GLib.Bytes? get_cover (out unowned string? mime_type);

		/**
		 * Returns the cover at.
		 */
		[CCode (cname = "dtk_media_stream_get_cover_at")]
		public GLib.Bytes? get_cover_at (uint index,
						  out unowned string? mime_type,
						  out unowned string? description,
						  out int picture_type);
	}

	/**
	 * PCM audio output sink base class (DtkAudioSink).
	 */
	[CCode (cname = "DtkAudioSink", type_id = "dtk_audio_sink_get_type ()")]
	public class AudioSink : GLib.Object {
		/**
		 * Open.
		 */
		[CCode (cname = "dtk_audio_sink_open")]
		public bool open (uint sample_rate, uint channels,
				  DtkMedia.SampleFormat format) throws GLib.Error;

		/**
		 * Close.
		 */
		[CCode (cname = "dtk_audio_sink_close")]
		public void close ();

		/**
		 * Returns whether open.
		 */
		[CCode (cname = "dtk_audio_sink_is_open")]
		public bool is_open ();

		/**
		 * Write.
		 */
		[CCode (cname = "dtk_audio_sink_write")]
		public ssize_t write ([CCode (array_length = false)] uint8[] data,
				      size_t n_frames, bool blocking) throws GLib.Error;

		/**
		 * Write all.
		 */
		[CCode (cname = "dtk_audio_sink_write_all")]
		public bool write_all ([CCode (array_length = false)] uint8[] data,
				       size_t n_frames,
				       GLib.Cancellable? cancellable = null) throws GLib.Error;

		/**
		 * Drain.
		 */
		[CCode (cname = "dtk_audio_sink_drain")]
		public bool drain () throws GLib.Error;

		/**
		 * Pause.
		 */
		[CCode (cname = "dtk_audio_sink_pause")]
		public bool pause (bool paused) throws GLib.Error;

		/**
		 * Flush.
		 */
		[CCode (cname = "dtk_audio_sink_flush")]
		public void flush ();

		/**
		 * Returns the latency us.
		 */
		[CCode (cname = "dtk_audio_sink_get_latency_us")]
		public uint get_latency_us ();

		/**
		 * Returns the backend name.
		 */
		[CCode (cname = "dtk_audio_sink_get_backend_name")]
		public unowned string? get_backend_name ();

		/**
		 * Sets the device.
		 */
		[CCode (cname = "dtk_audio_sink_set_device")]
		public void set_device (string? device);

		/**
		 * Returns the device.
		 */
		[CCode (cname = "dtk_audio_sink_get_device")]
		public unowned string? get_device ();

		/**
		 * Returns the sample rate.
		 */
		[CCode (cname = "dtk_audio_sink_get_sample_rate")]
		public uint get_sample_rate ();

		/**
		 * Returns the channels.
		 */
		[CCode (cname = "dtk_audio_sink_get_channels")]
		public uint get_channels ();

		/**
		 * Returns the format.
		 */
		[CCode (cname = "dtk_audio_sink_get_format")]
		public DtkMedia.SampleFormat get_format ();

		/**
		 * Returns the supported backends.
		 */
		[CCode (cname = "(gchar **) dtk_audio_sink_get_supported_backends", array_length = false, array_null_terminated = true)]
		public static unowned string[] get_supported_backends ();

		/**
		 * Backend is supported.
		 */
		[CCode (cname = "dtk_audio_sink_backend_is_supported")]
		public static bool backend_is_supported (string backend);

		/**
		 * For backend.
		 */
		[CCode (cname = "dtk_audio_sink_new_for_backend")]
		public static AudioSink for_backend (string backend) throws GLib.Error;

		/**
		 * Default.
		 */
		[CCode (cname = "dtk_audio_sink_new_default")]
		public static AudioSink @default () throws GLib.Error;
	}

	/**
	 * Null audio sink with deterministic counters (DtkNullAudioSink).
	 */
	[CCode (cname = "DtkNullAudioSink", type_id = "dtk_null_audio_sink_get_type ()")]
	public class NullAudioSink : DtkMedia.AudioSink {
		[CCode (cname = "(DtkNullAudioSink *) dtk_null_audio_sink_new")]
		public NullAudioSink ();

		/**
		 * Returns the frames written.
		 */
		[CCode (cname = "dtk_null_audio_sink_get_frames_written")]
		public uint64 get_frames_written ();

		/**
		 * Returns the bytes written.
		 */
		[CCode (cname = "dtk_null_audio_sink_get_bytes_written")]
		public uint64 get_bytes_written ();

		/**
		 * Returns the drain count.
		 */
		[CCode (cname = "dtk_null_audio_sink_get_drain_count")]
		public uint get_drain_count ();

		/**
		 * Reset stats.
		 */
		[CCode (cname = "dtk_null_audio_sink_reset_stats")]
		public void reset_stats ();

		/**
		 * Sets the write limit.
		 */
		[CCode (cname = "dtk_null_audio_sink_set_write_limit")]
		public void set_write_limit (uint max_frames);

		/**
		 * Sets the latency us.
		 */
		[CCode (cname = "dtk_null_audio_sink_set_latency_us")]
		public void set_latency_us (uint latency_us);
	}

	/**
	 * Tightly packed pixel layout of a #DtkMedia.Image.
	 */
	[CCode (cname = "DtkMediaImageFormat",
	       cprefix = "DTK_MEDIA_IMAGE_FORMAT_", has_type_id = false)]
	public enum ImageFormat {
		RGBA8 = 0,
		RGB8 = 1
	}

	[CCode (cname = "DtkMediaImage",
	       cheader_filename = "dtk-media/dtk-media.h",
	       ref_function = "dtk_media_image_ref",
	       unref_function = "dtk_media_image_unref")]
	/**
	 * Reference-counted decoded RGBA8/RGB8 pixel buffer.
	 */
	[Compact]
	public class Image {
		/**
		 * Allocates a zero-filled tightly packed image, or null on invalid size.
		 */
		[CCode (cname = "dtk_media_image_new")]
		public static Image? new_image (uint width, uint height, DtkMedia.ImageFormat format);

		/**
		 * New take.
		 */
		[CCode (cname = "dtk_media_image_new_take")]
		public static Image? new_take (uint width, uint height, DtkMedia.ImageFormat format,
					       uint8* pixels, size_t pixels_size);

		/**
		 * New copy.
		 */
		[CCode (cname = "dtk_media_image_new_copy")]
		public static Image? new_copy (uint width, uint height, DtkMedia.ImageFormat format,
					       [CCode (array_length = false)] uint8[] pixels,
					       size_t pixels_size);

		/**
		 * Returns the width.
		 */
		[CCode (cname = "dtk_media_image_get_width")]
		public uint get_width ();

		/**
		 * Returns the height.
		 */
		[CCode (cname = "dtk_media_image_get_height")]
		public uint get_height ();

		/**
		 * Returns the stride.
		 */
		[CCode (cname = "dtk_media_image_get_stride")]
		public uint get_stride ();

		/**
		 * Returns the format.
		 */
		[CCode (cname = "dtk_media_image_get_format")]
		public DtkMedia.ImageFormat get_format ();

		/**
		 * Returns the pixels.
		 */
		[CCode (cname = "(guint8 *) dtk_media_image_get_pixels", array_length = false)]
		public unowned uint8[] get_pixels (out size_t pixels_size);

		/**
		 * Steal pixels.
		 */
		[CCode (cname = "dtk_media_image_steal_pixels", array_length = false)]
		public uint8[] steal_pixels (out size_t pixels_size);

		/**
		 * Format get bytes per pixel.
		 */
		[CCode (cname = "dtk_media_image_format_get_bytes_per_pixel")]
		public static uint format_get_bytes_per_pixel (DtkMedia.ImageFormat format);

		/**
		 * Probe.
		 */
		[CCode (cname = "dtk_media_image_probe")]
		public static unowned string? probe ([CCode (array_length = false)] uint8[] data, size_t size);

		/**
		 * Decodes encoded image bytes (first frame for animated formats) into an
		 * RGBA8 image, or null with @error set.
		 */
		[CCode (cname = "dtk_media_image_decode")]
		public static Image? decode ([CCode (array_length = false)] uint8[] data,
					     size_t size) throws GLib.Error;

		/**
		 * Decode file.
		 */
		[CCode (cname = "dtk_media_image_decode_file")]
		public static Image? decode_file (GLib.File file) throws GLib.Error;

		/**
		 * Decode path.
		 */
		[CCode (cname = "dtk_media_image_decode_path")]
		public static Image? decode_path (string path) throws GLib.Error;

		/**
		 * Decode bytes.
		 */
		[CCode (cname = "dtk_media_image_decode_bytes")]
		public static Image? decode_bytes (GLib.Bytes bytes) throws GLib.Error;

		/**
		 * Returns the codec count.
		 */
		[CCode (cname = "dtk_media_image_get_codec_count")]
		public static uint get_codec_count ();

		/**
		 * Find codec.
		 */
		[CCode (cname = "(DtkMediaImageCodec *) dtk_media_image_find_codec")]
		public static DtkMedia.ImageCodec* find_codec (string name);

		/**
		 * Returns the codec.
		 */
		[CCode (cname = "(DtkMediaImageCodec *) dtk_media_image_get_codec")]
		public static DtkMedia.ImageCodec* get_codec (uint index);
	}

	[CCode (scope = "call", has_target = false)]
	public delegate bool ImageCodecCanDecode ([CCode (array_length = false)] uint8[] data,
						  size_t size, void* user_data);

	[CCode (scope = "call", has_target = false)]
	public delegate DtkMedia.Image? ImageCodecDecode ([CCode (array_length = false)] uint8[] data,
							  size_t size, out GLib.Error? error,
							  void* user_data);

	[CCode (cname = "DtkMediaImageCodec")]
	public struct ImageCodec {
		/**
		 * Name.
		 */
		public unowned string? name;
		/**
		 * Backend.
		 */
		public unowned string? backend;
		/**
		 * Mime type.
		 */
		public unowned string? mime_type;
		/**
		 * Extensions.
		 */
		public unowned string? extensions;
		/**
		 * Priority.
		 */
		public int priority;
		/**
		 * Can decode.
		 */
		public DtkMedia.ImageCodecCanDecode? can_decode;
		/**
		 * Decode.
		 */
		public DtkMedia.ImageCodecDecode? decode;
		/**
		 * User data.
		 */
		public void* user_data;

		/**
		 * Register codec.
		 */
		[CCode (cname = "dtk_media_image_codec_register")]
		public bool register_codec () throws GLib.Error;

		/**
		 * Unregister codec.
		 */
		[CCode (cname = "dtk_media_image_codec_unregister")]
		public static bool unregister_codec (string name);
	}
}
