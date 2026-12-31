/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* Additional GIO APIs needed by libsoup (streams, converters, sockets,
 * resolver/proxy connectables and TLS stubs). Included from gio/gio.h. */
#ifndef __DTK_GIO_EXTRA_H__
#define __DTK_GIO_EXTRA_H__

#include <gio/gio.h>

G_BEGIN_DECLS

#ifndef GIO_AVAILABLE_IN_2_22
#define GIO_AVAILABLE_IN_2_22
#define GIO_AVAILABLE_IN_2_24
#define GIO_AVAILABLE_IN_2_26
#define GIO_AVAILABLE_IN_2_28
#define GIO_AVAILABLE_IN_2_32
#define GIO_AVAILABLE_IN_2_42
#define GIO_AVAILABLE_IN_2_46
#define GIO_AVAILABLE_IN_2_48
#define GIO_AVAILABLE_IN_2_50
#define GIO_AVAILABLE_IN_2_56
#define GIO_AVAILABLE_IN_2_64
#define GIO_AVAILABLE_IN_2_70
#define GIO_AVAILABLE_IN_2_30
#define GIO_AVAILABLE_IN_2_36
#define GIO_AVAILABLE_IN_2_38
#define GIO_AVAILABLE_IN_2_58
#define GIO_AVAILABLE_IN_2_62
#define GIO_AVAILABLE_IN_2_68
#define GIO_AVAILABLE_IN_2_72
#define GIO_AVAILABLE_IN_2_76
#define GIO_AVAILABLE_IN_2_78
#define GIO_AVAILABLE_ENUMERATOR_IN_2_62
#define GIO_AVAILABLE_ENUMERATOR_IN_2_68
#define GIO_DEPRECATED_ENUMERATOR_IN_2_74_FOR(f)
#define GIO_DEPRECATED_IN_2_54
#define GIO_DEPRECATED_IN_2_56
#define GIO_DEPRECATED_IN_2_60
#define GIO_DEPRECATED_IN_2_62
#define GIO_DEPRECATED_IN_2_66
#define GIO_DEPRECATED_IN_2_68
#define GIO_DEPRECATED_IN_2_70
#define GIO_DEPRECATED_IN_2_72
#define GIO_DEPRECATED_IN_2_74
#define GIO_AVAILABLE_ENUMERATOR_IN_2_34
#define GIO_AVAILABLE_ENUMERATOR_IN_2_40
#define GIO_AVAILABLE_ENUMERATOR_IN_2_44
#define GIO_AVAILABLE_ENUMERATOR_IN_2_46
#define GIO_AVAILABLE_ENUMERATOR_IN_2_48
#define GIO_AVAILABLE_ENUMERATOR_IN_2_50
#define GIO_AVAILABLE_ENUMERATOR_IN_2_56
#define GIO_AVAILABLE_ENUMERATOR_IN_2_60
#define GIO_AVAILABLE_ENUMERATOR_IN_2_64
#define GIO_AVAILABLE_ENUMERATOR_IN_2_70
#define GIO_AVAILABLE_ENUMERATOR_IN_2_72
#define GIO_AVAILABLE_ENUMERATOR_IN_2_74
#define GIO_AVAILABLE_TYPE_IN_2_34
#define GIO_AVAILABLE_TYPE_IN_2_40
#define GIO_AVAILABLE_TYPE_IN_2_44
#define GIO_AVAILABLE_TYPE_IN_2_46
#define GIO_AVAILABLE_TYPE_IN_2_48
#define GIO_AVAILABLE_TYPE_IN_2_50
#define GIO_AVAILABLE_TYPE_IN_2_56
#define GIO_AVAILABLE_TYPE_IN_2_60
#define GIO_AVAILABLE_TYPE_IN_2_64
#define GIO_AVAILABLE_TYPE_IN_2_70
#define GIO_AVAILABLE_TYPE_IN_2_72
#define GIO_AVAILABLE_TYPE_IN_2_74
#define GIO_AVAILABLE_MACRO_IN_2_34
#define GIO_AVAILABLE_MACRO_IN_2_40
#define GIO_AVAILABLE_MACRO_IN_2_46
#define GIO_AVAILABLE_MACRO_IN_2_48
#define GIO_AVAILABLE_MACRO_IN_2_60
#define GIO_AVAILABLE_MACRO_IN_2_66
#define GIO_AVAILABLE_MACRO_IN_2_70
#endif

#ifndef G_GNUC_FLAG_ENUM
#define G_GNUC_FLAG_ENUM
#endif
#ifndef G_GNUC_BEGIN_IGNORE_DEPRECATIONS
#define G_GNUC_BEGIN_IGNORE_DEPRECATIONS
#define G_GNUC_END_IGNORE_DEPRECATIONS
#endif

typedef struct _GConverter GConverter;
typedef struct _GInitable GInitable;
typedef struct _GProxyResolver GProxyResolver;
typedef struct _GSocketAddressEnumerator GSocketAddressEnumerator;
typedef struct _GProxyAddress GProxyAddress;

/* ------------------------------------------------------------------ */
/* Additional enums                                                     */
/* ------------------------------------------------------------------ */
typedef enum {
	G_CONVERTER_NO_FLAGS = 0,
	G_CONVERTER_INPUT_AT_END = 1 << 0,
	G_CONVERTER_FLUSH = 1 << 1
} G_GNUC_FLAG_ENUM GConverterFlags;

typedef enum {
	G_CONVERTER_ERROR = 0,
	G_CONVERTER_CONVERTED = 1,
	G_CONVERTER_FINISHED = 2,
	G_CONVERTER_FLUSHED = 3
} GConverterResult;

typedef enum {
	G_OUTPUT_STREAM_SPLICE_NONE = 0,
	G_OUTPUT_STREAM_SPLICE_CLOSE_SOURCE = 1 << 0,
	G_OUTPUT_STREAM_SPLICE_CLOSE_TARGET = 1 << 1
} G_GNUC_FLAG_ENUM GOutputStreamSpliceFlags;

typedef enum {
	G_IO_STREAM_SPLICE_NONE = 0,
	G_IO_STREAM_SPLICE_CLOSE_STREAM1 = 1 << 0,
	G_IO_STREAM_SPLICE_CLOSE_STREAM2 = 1 << 1,
	G_IO_STREAM_SPLICE_WAIT_FOR_BOTH = 1 << 2
} G_GNUC_FLAG_ENUM GIOStreamSpliceFlags;

typedef enum {
	G_ZLIB_COMPRESSOR_FORMAT_ZLIB,
	G_ZLIB_COMPRESSOR_FORMAT_GZIP,
	G_ZLIB_COMPRESSOR_FORMAT_RAW
} GZlibCompressorFormat;

#ifndef DTK_GIO_SYSTEM_CORE
typedef enum {
	G_SEEK_SET = 0,
	G_SEEK_CUR = 1,
	G_SEEK_END = 2
} GSeekType;
#endif

typedef enum {
	G_POLLABLE_RETURN_FAILED = 0,
	G_POLLABLE_RETURN_OK = 1,
	G_POLLABLE_RETURN_WOULD_BLOCK = -G_IO_ERROR_WOULD_BLOCK
} GPollableReturn;

typedef struct _GOutputVector {
	gconstpointer buffer;
	gsize size;
} GOutputVector;
typedef struct _GInputVector {
	gpointer buffer;
	gsize size;
} GInputVector;

typedef enum {
	G_RESOLVER_ERROR_NOT_FOUND,
	G_RESOLVER_ERROR_TEMPORARY_FAILURE,
	G_RESOLVER_ERROR_INTERNAL
} GResolverError;
#define G_RESOLVER_ERROR (g_resolver_error_quark())
typedef enum {
	G_RESOLVER_RECORD_SRV = 1,
	G_RESOLVER_RECORD_MX,
	G_RESOLVER_RECORD_TXT,
	G_RESOLVER_RECORD_SOA,
	G_RESOLVER_RECORD_NS
} GResolverRecordType;
typedef enum {
	G_RESOLVER_NAME_LOOKUP_FLAGS_DEFAULT = 0,
	G_RESOLVER_NAME_LOOKUP_FLAGS_IPV4_ONLY = 1 << 0,
	G_RESOLVER_NAME_LOOKUP_FLAGS_IPV6_ONLY = 1 << 1
} G_GNUC_FLAG_ENUM GResolverNameLookupFlags;

typedef enum {
	G_TLS_ERROR_UNAVAILABLE,
	G_TLS_ERROR_MISC,
	G_TLS_ERROR_BAD_CERTIFICATE,
	G_TLS_ERROR_NOT_TLS,
	G_TLS_ERROR_HANDSHAKE,
	G_TLS_ERROR_CERTIFICATE_REQUIRED,
	G_TLS_ERROR_EOF,
	G_TLS_ERROR_INAPPROPRIATE_FALLBACK,
	G_TLS_ERROR_BAD_CERTIFICATE_PASSWORD
} GTlsError;
#define G_TLS_ERROR (g_tls_error_quark())
typedef enum {
	G_TLS_CERTIFICATE_NO_FLAGS = 0,
	G_TLS_CERTIFICATE_UNKNOWN_CA = 1 << 0,
	G_TLS_CERTIFICATE_BAD_IDENTITY = 1 << 1,
	G_TLS_CERTIFICATE_NOT_ACTIVATED = 1 << 2,
	G_TLS_CERTIFICATE_EXPIRED = 1 << 3,
	G_TLS_CERTIFICATE_REVOKED = 1 << 4,
	G_TLS_CERTIFICATE_INSECURE = 1 << 5,
	G_TLS_CERTIFICATE_GENERIC_ERROR = 1 << 6,
	G_TLS_CERTIFICATE_VALIDATE_ALL = 0x007f
} G_GNUC_FLAG_ENUM GTlsCertificateFlags;
typedef enum {
	G_TLS_AUTHENTICATION_NONE,
	G_TLS_AUTHENTICATION_REQUESTED,
	G_TLS_AUTHENTICATION_REQUIRED
} GTlsAuthenticationMode;
typedef enum {
	G_TLS_CHANNEL_BINDING_TLS_UNIQUE,
	G_TLS_CHANNEL_BINDING_TLS_SERVER_END_POINT,
	G_TLS_CHANNEL_BINDING_TLS_EXPORTER
} GTlsChannelBindingType;
typedef enum {
	G_TLS_CHANNEL_BINDING_ERROR_NOT_IMPLEMENTED,
	G_TLS_CHANNEL_BINDING_ERROR_INVALID_STATE,
	G_TLS_CHANNEL_BINDING_ERROR_NOT_AVAILABLE,
	G_TLS_CHANNEL_BINDING_ERROR_NOT_SUPPORTED,
	G_TLS_CHANNEL_BINDING_ERROR_GENERAL_ERROR
} GTlsChannelBindingError;
typedef enum {
	G_TLS_REHANDSHAKE_NEVER,
	G_TLS_REHANDSHAKE_SAFELY,
	G_TLS_REHANDSHAKE_UNSAFELY
} GTlsRehandshakeMode;
typedef enum {
	G_TLS_PASSWORD_NONE = 0,
	G_TLS_PASSWORD_RETRY = 1 << 1,
	G_TLS_PASSWORD_MANY_TRIES = 1 << 2,
	G_TLS_PASSWORD_FINAL_TRY = 1 << 3,
	G_TLS_PASSWORD_PKCS11_USER = 1 << 4,
	G_TLS_PASSWORD_PKCS11_SECURITY_OFFICER = 1 << 5,
	G_TLS_PASSWORD_PKCS11_CONTEXT_SPECIFIC = 1 << 6
} G_GNUC_FLAG_ENUM GTlsPasswordFlags;
typedef enum {
	G_TLS_INTERACTION_UNHANDLED,
	G_TLS_INTERACTION_HANDLED,
	G_TLS_INTERACTION_FAILED
} GTlsInteractionResult;
typedef enum {
	G_TLS_DATABASE_VERIFY_NONE = 0
} G_GNUC_FLAG_ENUM GTlsDatabaseVerifyFlags;
typedef enum {
	G_TLS_DATABASE_LOOKUP_NONE = 0,
	G_TLS_DATABASE_LOOKUP_KEYPAIR = 1 << 0
} G_GNUC_FLAG_ENUM GTlsDatabaseLookupFlags;
typedef enum {
	G_TLS_CERTIFICATE_REQUEST_NONE = 0
} G_GNUC_FLAG_ENUM GTlsCertificateRequestFlags;
#define G_TLS_DATABASE_PURPOSE_AUTHENTICATE_SERVER "1.3.6.1.5.5.7.3.1"
#define G_TLS_DATABASE_PURPOSE_AUTHENTICATE_CLIENT "1.3.6.1.5.5.7.3.2"

typedef enum {
	G_TLS_PROTOCOL_VERSION_UNKNOWN = 0,
	G_TLS_PROTOCOL_VERSION_SSL_3_0 = 1,
	G_TLS_PROTOCOL_VERSION_TLS_1_0 = 2,
	G_TLS_PROTOCOL_VERSION_TLS_1_1 = 3,
	G_TLS_PROTOCOL_VERSION_TLS_1_2 = 4,
	G_TLS_PROTOCOL_VERSION_TLS_1_3 = 5,
	G_TLS_PROTOCOL_VERSION_DTLS_1_0 = 201,
	G_TLS_PROTOCOL_VERSION_DTLS_1_2 = 202
} GTlsProtocolVersion;

/* Enum/flags type getters used by libsoup properties */
_GLIB_EXTERN GType g_socket_client_event_get_type(void);
_GLIB_EXTERN GType g_socket_family_get_type(void);
_GLIB_EXTERN GType g_socket_type_get_type(void);
_GLIB_EXTERN GType g_socket_protocol_get_type(void);
_GLIB_EXTERN GType g_socket_msg_flags_get_type(void);
_GLIB_EXTERN GType g_socket_connect_flags_get_type(void);
_GLIB_EXTERN GType g_converter_flags_get_type(void);
_GLIB_EXTERN GType g_converter_result_get_type(void);
_GLIB_EXTERN GType g_zlib_compressor_format_get_type(void);
_GLIB_EXTERN GType g_tls_error_get_type(void);
_GLIB_EXTERN GType g_tls_certificate_flags_get_type(void);
_GLIB_EXTERN GType g_tls_authentication_mode_get_type(void);
_GLIB_EXTERN GType g_tls_rehandshake_mode_get_type(void);
_GLIB_EXTERN GType g_tls_password_flags_get_type(void);
_GLIB_EXTERN GType g_tls_interaction_result_get_type(void);
_GLIB_EXTERN GType g_tls_protocol_version_get_type(void);
_GLIB_EXTERN GType g_tls_certificate_request_flags_get_type(void);
_GLIB_EXTERN GType g_resolver_record_type_get_type(void);
#define G_TYPE_CONVERTER_FLAGS (g_converter_flags_get_type())
#define G_TYPE_CONVERTER_RESULT (g_converter_result_get_type())
#define G_TYPE_ZLIB_COMPRESSOR_FORMAT (g_zlib_compressor_format_get_type())
#define G_TYPE_TLS_ERROR (g_tls_error_get_type())
#define G_TYPE_TLS_CERTIFICATE_FLAGS (g_tls_certificate_flags_get_type())
#define G_TYPE_TLS_AUTHENTICATION_MODE (g_tls_authentication_mode_get_type())
#define G_TYPE_TLS_REHANDSHAKE_MODE (g_tls_rehandshake_mode_get_type())
#define G_TYPE_TLS_PASSWORD_FLAGS (g_tls_password_flags_get_type())
#define G_TYPE_TLS_INTERACTION_RESULT (g_tls_interaction_result_get_type())
#define G_TYPE_TLS_PROTOCOL_VERSION (g_tls_protocol_version_get_type())
#define G_TYPE_TLS_CERTIFICATE_REQUEST_FLAGS (g_tls_certificate_request_flags_get_type())
#define G_TYPE_RESOLVER_RECORD_TYPE (g_resolver_record_type_get_type())
#define G_TYPE_SOCKET_CLIENT_EVENT (g_socket_client_event_get_type())
#define G_TYPE_SOCKET_FAMILY (g_socket_family_get_type())
#define G_TYPE_SOCKET_TYPE (g_socket_type_get_type())
#define G_TYPE_SOCKET_PROTOCOL (g_socket_protocol_get_type())
#define G_TYPE_SOCKET_MSG_FLAGS (g_socket_msg_flags_get_type())
#define G_TYPE_SOCKET_CONNECT_FLAGS (g_socket_connect_flags_get_type())
#define G_TYPE_IO_CONDITION (g_io_condition_get_type())
_GLIB_EXTERN GType g_io_condition_get_type(void);
#define G_TYPE_SUBPROCESS_FLAGS (g_subprocess_flags_get_type())
_GLIB_EXTERN GType g_subprocess_flags_get_type(void);

/* ------------------------------------------------------------------ */
/* Expanded stream class layouts (upstream vfunc names and async ops)   */
/* ------------------------------------------------------------------ */
typedef struct _DTKGInputStreamClass {
	GObjectClass parent_class;
	gssize (*read_fn)(GInputStream *stream, void *buffer, gsize count,
			  GCancellable *cancellable, GError **error);
	union {
		gssize (*skip)(GInputStream *stream, gsize count, GCancellable *cancellable,
			       GError **error);
		gssize (*skip_fn)(GInputStream *stream, gsize count, GCancellable *cancellable,
				  GError **error);
	};
	gboolean (*close_fn)(GInputStream *stream, GCancellable *cancellable, GError **error);
	void (*read_async)(GInputStream *stream, void *buffer, gsize count, int io_priority,
			   GCancellable *cancellable, GAsyncReadyCallback callback,
			   gpointer user_data);
	gssize (*read_finish)(GInputStream *stream, GAsyncResult *result, GError **error);
	void (*skip_async)(GInputStream *stream, gsize count, int io_priority,
			   GCancellable *cancellable, GAsyncReadyCallback callback,
			   gpointer user_data);
	gssize (*skip_finish)(GInputStream *stream, GAsyncResult *result, GError **error);
	void (*close_async)(GInputStream *stream, int io_priority, GCancellable *cancellable,
			    GAsyncReadyCallback callback, gpointer user_data);
	gboolean (*close_finish)(GInputStream *stream, GAsyncResult *result, GError **error);
} DTKGInputStreamClass;

typedef struct _DTKGOutputStreamClass {
	GObjectClass parent_class;
	gssize (*write_fn)(GOutputStream *stream, const void *buffer, gsize count,
			   GCancellable *cancellable, GError **error);
	gssize (*splice)(GOutputStream *stream, GInputStream *source,
			 GOutputStreamSpliceFlags flags, GCancellable *cancellable,
			 GError **error);
	union {
		gboolean (*flush)(GOutputStream *stream, GCancellable *cancellable,
				  GError **error);
		gboolean (*flush_fn)(GOutputStream *stream, GCancellable *cancellable,
				     GError **error);
	};
	gboolean (*close_fn)(GOutputStream *stream, GCancellable *cancellable, GError **error);
	void (*write_async)(GOutputStream *stream, const void *buffer, gsize count,
			    int io_priority, GCancellable *cancellable,
			    GAsyncReadyCallback callback, gpointer user_data);
	gssize (*write_finish)(GOutputStream *stream, GAsyncResult *result, GError **error);
	void (*splice_async)(GOutputStream *stream, GInputStream *source,
			     GOutputStreamSpliceFlags flags, int io_priority,
			     GCancellable *cancellable, GAsyncReadyCallback callback,
			     gpointer user_data);
	gssize (*splice_finish)(GOutputStream *stream, GAsyncResult *result, GError **error);
	void (*flush_async)(GOutputStream *stream, int io_priority, GCancellable *cancellable,
			    GAsyncReadyCallback callback, gpointer user_data);
	gboolean (*flush_finish)(GOutputStream *stream, GAsyncResult *result, GError **error);
	void (*close_async)(GOutputStream *stream, int io_priority, GCancellable *cancellable,
			    GAsyncReadyCallback callback, gpointer user_data);
	gboolean (*close_finish)(GOutputStream *stream, GAsyncResult *result, GError **error);
} DTKGOutputStreamClass;

typedef struct _DTKGFileInputStreamClass { DTKGInputStreamClass parent_class; } DTKGFileInputStreamClass;
typedef struct _DTKGFileOutputStreamClass { DTKGOutputStreamClass parent_class; } DTKGFileOutputStreamClass;
typedef struct _DTKGMemoryInputStreamClass {
	DTKGInputStreamClass parent_class;
	gpointer _reserved[5];
} DTKGMemoryInputStreamClass;
typedef struct _DTKGMemoryOutputStreamClass {
	DTKGOutputStreamClass parent_class;
	gpointer _reserved[5];
} DTKGMemoryOutputStreamClass;

#undef GInputStreamClass
#undef GOutputStreamClass
#undef GFileInputStreamClass
#undef GFileOutputStreamClass
#undef GMemoryInputStreamClass
#undef GMemoryOutputStreamClass
#define GInputStreamClass DTKGInputStreamClass
#define GOutputStreamClass DTKGOutputStreamClass
#define GFileInputStreamClass DTKGFileInputStreamClass
#define GFileOutputStreamClass DTKGFileOutputStreamClass
#define GMemoryInputStreamClass DTKGMemoryInputStreamClass
#define GMemoryOutputStreamClass DTKGMemoryOutputStreamClass

typedef struct _GIOStream GIOStream;
typedef struct _GIOStreamClass GIOStreamClass;
typedef struct _GIOStreamPrivate GIOStreamPrivate;
struct _GIOStream {
	GObject parent_instance;
	GIOStreamPrivate *priv;
};
struct _GIOStreamClass {
	GObjectClass parent_class;
	GInputStream *(*get_input_stream)(GIOStream *stream);
	GOutputStream *(*get_output_stream)(GIOStream *stream);
	gboolean (*close_fn)(GIOStream *stream, GCancellable *cancellable, GError **error);
	void (*close_async)(GIOStream *stream, int io_priority, GCancellable *cancellable,
			    GAsyncReadyCallback callback, gpointer user_data);
	gboolean (*close_finish)(GIOStream *stream, GAsyncResult *result, GError **error);
	void (*_g_reserved1)(void);
	void (*_g_reserved2)(void);
	void (*_g_reserved3)(void);
	void (*_g_reserved4)(void);
	void (*_g_reserved5)(void);
	void (*_g_reserved6)(void);
	void (*_g_reserved7)(void);
	void (*_g_reserved8)(void);
	void (*_g_reserved9)(void);
	void (*_g_reserved10)(void);
};
typedef struct _DTKGSocketConnectionClass {
	GIOStreamClass parent_class;
	gpointer _reserved[6];
} DTKGSocketConnectionClass;
#undef GSocketConnectionClass
#define GSocketConnectionClass DTKGSocketConnectionClass

#define G_TYPE_IO_STREAM (g_io_stream_get_type())
#define G_IO_STREAM(o) (G_TYPE_CHECK_INSTANCE_CAST((o), G_TYPE_IO_STREAM, GIOStream))
#define G_IO_STREAM_CLASS(k) (G_TYPE_CHECK_CLASS_CAST((k), G_TYPE_IO_STREAM, GIOStreamClass))
#define G_IS_IO_STREAM(o) G_TYPE_CHECK_INSTANCE_TYPE((o), G_TYPE_IO_STREAM)
#define G_IS_IO_STREAM_CLASS(k) G_TYPE_CHECK_CLASS_TYPE((k), G_TYPE_IO_STREAM)
#define G_IO_STREAM_GET_CLASS(o) G_TYPE_INSTANCE_GET_CLASS((o), G_TYPE_IO_STREAM, GIOStreamClass)
_GLIB_EXTERN GType g_io_stream_get_type(void);
_GLIB_EXTERN GInputStream *g_io_stream_get_input_stream(GIOStream *stream);
_GLIB_EXTERN GOutputStream *g_io_stream_get_output_stream(GIOStream *stream);
_GLIB_EXTERN gboolean g_io_stream_close(GIOStream *stream, GCancellable *cancellable, GError **error);
_GLIB_EXTERN void g_io_stream_close_async(GIOStream *stream, int io_priority,
					  GCancellable *cancellable, GAsyncReadyCallback callback,
					  gpointer user_data);
_GLIB_EXTERN gboolean g_io_stream_close_finish(GIOStream *stream, GAsyncResult *result,
					       GError **error);
_GLIB_EXTERN gboolean g_io_stream_is_closed(GIOStream *stream);
_GLIB_EXTERN gboolean g_io_stream_has_pending(GIOStream *stream);
_GLIB_EXTERN gboolean g_io_stream_set_pending(GIOStream *stream, GError **error);
_GLIB_EXTERN void g_io_stream_clear_pending(GIOStream *stream);
_GLIB_EXTERN void g_io_stream_splice_async(GIOStream *stream1, GIOStream *stream2,
					   GIOStreamSpliceFlags flags, int io_priority,
					   GCancellable *cancellable, GAsyncReadyCallback callback,
					   gpointer user_data);
_GLIB_EXTERN gboolean g_io_stream_splice_finish(GAsyncResult *result, GError **error);

/* Filter streams */
typedef struct _GFilterInputStream GFilterInputStream;
typedef struct _GFilterInputStreamClass GFilterInputStreamClass;
struct _GFilterInputStream {
	GInputStream parent_instance;
	GInputStream *base_stream;
	gboolean close_base_stream;
};
struct _GFilterInputStreamClass {
	GInputStreamClass parent_class;
	void (*_g_reserved1)(void);
	void (*_g_reserved2)(void);
	void (*_g_reserved3)(void);
};
#define G_TYPE_FILTER_INPUT_STREAM (g_filter_input_stream_get_type())
#define G_FILTER_INPUT_STREAM(o) (G_TYPE_CHECK_INSTANCE_CAST((o), G_TYPE_FILTER_INPUT_STREAM, GFilterInputStream))
#define G_FILTER_INPUT_STREAM_CLASS(k) (G_TYPE_CHECK_CLASS_CAST((k), G_TYPE_FILTER_INPUT_STREAM, GFilterInputStreamClass))
#define G_IS_FILTER_INPUT_STREAM(o) G_TYPE_CHECK_INSTANCE_TYPE((o), G_TYPE_FILTER_INPUT_STREAM)
#define G_IS_FILTER_INPUT_STREAM_CLASS(k) G_TYPE_CHECK_CLASS_TYPE((k), G_TYPE_FILTER_INPUT_STREAM)
#define G_FILTER_INPUT_STREAM_GET_CLASS(o) G_TYPE_INSTANCE_GET_CLASS((o), G_TYPE_FILTER_INPUT_STREAM, GFilterInputStreamClass)
_GLIB_EXTERN GType g_filter_input_stream_get_type(void);
_GLIB_EXTERN GInputStream *g_filter_input_stream_get_base_stream(GFilterInputStream *stream);
_GLIB_EXTERN gboolean g_filter_input_stream_get_close_base_stream(GFilterInputStream *stream);
_GLIB_EXTERN void g_filter_input_stream_set_close_base_stream(GFilterInputStream *stream, gboolean close_base);

typedef struct _GFilterOutputStream GFilterOutputStream;
typedef struct _GFilterOutputStreamClass GFilterOutputStreamClass;
struct _GFilterOutputStream {
	GOutputStream parent_instance;
	GOutputStream *base_stream;
	gboolean close_base_stream;
};
struct _GFilterOutputStreamClass {
	GOutputStreamClass parent_class;
	void (*_g_reserved1)(void);
	void (*_g_reserved2)(void);
	void (*_g_reserved3)(void);
};
#define G_TYPE_FILTER_OUTPUT_STREAM (g_filter_output_stream_get_type())
#define G_FILTER_OUTPUT_STREAM(o) (G_TYPE_CHECK_INSTANCE_CAST((o), G_TYPE_FILTER_OUTPUT_STREAM, GFilterOutputStream))
#define G_FILTER_OUTPUT_STREAM_CLASS(k) (G_TYPE_CHECK_CLASS_CAST((k), G_TYPE_FILTER_OUTPUT_STREAM, GFilterOutputStreamClass))
#define G_IS_FILTER_OUTPUT_STREAM(o) G_TYPE_CHECK_INSTANCE_TYPE((o), G_TYPE_FILTER_OUTPUT_STREAM)
#define G_IS_FILTER_OUTPUT_STREAM_CLASS(k) G_TYPE_CHECK_CLASS_TYPE((k), G_TYPE_FILTER_OUTPUT_STREAM)
#define G_FILTER_OUTPUT_STREAM_GET_CLASS(o) G_TYPE_INSTANCE_GET_CLASS((o), G_TYPE_FILTER_OUTPUT_STREAM, GFilterOutputStreamClass)
_GLIB_EXTERN GType g_filter_output_stream_get_type(void);
_GLIB_EXTERN GOutputStream *g_filter_output_stream_get_base_stream(GFilterOutputStream *stream);
_GLIB_EXTERN gboolean g_filter_output_stream_get_close_base_stream(GFilterOutputStream *stream);
_GLIB_EXTERN void g_filter_output_stream_set_close_base_stream(GFilterOutputStream *stream, gboolean close_base);

/* Converter streams */
typedef struct _GConverterIface GConverterIface;
typedef GConverterIface GConverterInterface;
struct _GConverterIface {
	GTypeInterface g_iface;
	GConverterResult (*convert)(GConverter *converter, const void *inbuf, gsize inbuf_size,
				    void *outbuf, gsize outbuf_size, GConverterFlags flags,
				    gsize *bytes_read, gsize *bytes_written, GError **error);
	void (*reset)(GConverter *converter);
};
#define G_TYPE_CONVERTER (g_converter_get_type())
#define G_CONVERTER(o) (G_TYPE_CHECK_INSTANCE_CAST((o), G_TYPE_CONVERTER, GConverter))
#define G_IS_CONVERTER(o) G_TYPE_CHECK_INSTANCE_TYPE((o), G_TYPE_CONVERTER)
#define G_CONVERTER_GET_IFACE(o) (G_TYPE_INSTANCE_GET_INTERFACE((o), G_TYPE_CONVERTER, GConverterIface))
_GLIB_EXTERN GType g_converter_get_type(void);
_GLIB_EXTERN GConverterResult g_converter_convert(GConverter *converter, const void *inbuf,
						  gsize inbuf_size, void *outbuf,
						  gsize outbuf_size, GConverterFlags flags,
						  gsize *bytes_read, gsize *bytes_written,
						  GError **error);
_GLIB_EXTERN void g_converter_reset(GConverter *converter);
_GLIB_EXTERN GBytes *g_converter_convert_bytes(GConverter *converter, GBytes *bytes,
					       GError **error);

typedef struct _GConverterInputStream GConverterInputStream;
typedef struct _GConverterInputStreamClass GConverterInputStreamClass;
struct _GConverterInputStream {
	GFilterInputStream parent_instance;
	gpointer priv;
};
struct _GConverterInputStreamClass {
	GFilterInputStreamClass parent_class;
	void (*_g_reserved1)(void);
	void (*_g_reserved2)(void);
	void (*_g_reserved3)(void);
	void (*_g_reserved4)(void);
	void (*_g_reserved5)(void);
};
#define G_TYPE_CONVERTER_INPUT_STREAM (g_converter_input_stream_get_type())
#define G_CONVERTER_INPUT_STREAM(o) (G_TYPE_CHECK_INSTANCE_CAST((o), G_TYPE_CONVERTER_INPUT_STREAM, GConverterInputStream))
#define G_IS_CONVERTER_INPUT_STREAM(o) G_TYPE_CHECK_INSTANCE_TYPE((o), G_TYPE_CONVERTER_INPUT_STREAM)
#define G_CONVERTER_INPUT_STREAM_CLASS(k) (G_TYPE_CHECK_CLASS_CAST((k), G_TYPE_CONVERTER_INPUT_STREAM, GConverterInputStreamClass))
#define G_CONVERTER_INPUT_STREAM_GET_CLASS(o) (G_TYPE_INSTANCE_GET_CLASS((o), G_TYPE_CONVERTER_INPUT_STREAM, GConverterInputStreamClass))
_GLIB_EXTERN GType g_converter_input_stream_get_type(void);
_GLIB_EXTERN GInputStream *g_converter_input_stream_new(GInputStream *base_stream,
							GConverter *converter);
_GLIB_EXTERN GConverter *g_converter_input_stream_get_converter(GConverterInputStream *stream);

typedef struct _GConverterOutputStream GConverterOutputStream;
typedef struct _GConverterOutputStreamClass GConverterOutputStreamClass;
struct _GConverterOutputStream {
	GFilterOutputStream parent_instance;
	gpointer priv;
};
struct _GConverterOutputStreamClass {
	GFilterOutputStreamClass parent_class;
	void (*_g_reserved1)(void);
	void (*_g_reserved2)(void);
	void (*_g_reserved3)(void);
	void (*_g_reserved4)(void);
	void (*_g_reserved5)(void);
};
#define G_TYPE_CONVERTER_OUTPUT_STREAM (g_converter_output_stream_get_type())
#define G_CONVERTER_OUTPUT_STREAM(o) (G_TYPE_CHECK_INSTANCE_CAST((o), G_TYPE_CONVERTER_OUTPUT_STREAM, GConverterOutputStream))
#define G_IS_CONVERTER_OUTPUT_STREAM(o) G_TYPE_CHECK_INSTANCE_TYPE((o), G_TYPE_CONVERTER_OUTPUT_STREAM)
#define G_CONVERTER_OUTPUT_STREAM_CLASS(k) (G_TYPE_CHECK_CLASS_CAST((k), G_TYPE_CONVERTER_OUTPUT_STREAM, GConverterOutputStreamClass))
#define G_CONVERTER_OUTPUT_STREAM_GET_CLASS(o) (G_TYPE_INSTANCE_GET_CLASS((o), G_TYPE_CONVERTER_OUTPUT_STREAM, GConverterOutputStreamClass))
_GLIB_EXTERN GType g_converter_output_stream_get_type(void);
_GLIB_EXTERN GOutputStream *g_converter_output_stream_new(GOutputStream *base_stream,
							  GConverter *converter);
_GLIB_EXTERN GConverter *g_converter_output_stream_get_converter(GConverterOutputStream *stream);

/* GZlibCompressor / GZlibDecompressor */
typedef struct _GZlibCompressor GZlibCompressor;
typedef struct _GZlibCompressorClass GZlibCompressorClass;
struct _GZlibCompressor { GObject parent_instance; gpointer priv; };
struct _GZlibCompressorClass { GObjectClass parent_class; };
#define G_TYPE_ZLIB_COMPRESSOR (g_zlib_compressor_get_type())
#define G_ZLIB_COMPRESSOR(o) (G_TYPE_CHECK_INSTANCE_CAST((o), G_TYPE_ZLIB_COMPRESSOR, GZlibCompressor))
#define G_IS_ZLIB_COMPRESSOR(o) G_TYPE_CHECK_INSTANCE_TYPE((o), G_TYPE_ZLIB_COMPRESSOR)
_GLIB_EXTERN GType g_zlib_compressor_get_type(void);
_GLIB_EXTERN GZlibCompressor *g_zlib_compressor_new(GZlibCompressorFormat format, int level);
_GLIB_EXTERN GFileInfo *g_zlib_compressor_get_file_info(GZlibCompressor *compressor);
_GLIB_EXTERN void g_zlib_compressor_set_file_info(GZlibCompressor *compressor, GFileInfo *file_info);
_GLIB_EXTERN int g_zlib_compressor_get_os(GZlibCompressor *compressor);
_GLIB_EXTERN void g_zlib_compressor_set_os(GZlibCompressor *compressor, int os);

typedef struct _GZlibDecompressor GZlibDecompressor;
typedef struct _GZlibDecompressorClass GZlibDecompressorClass;
struct _GZlibDecompressor { GObject parent_instance; gpointer priv; };
struct _GZlibDecompressorClass { GObjectClass parent_class; };
#define G_TYPE_ZLIB_DECOMPRESSOR (g_zlib_decompressor_get_type())
#define G_ZLIB_DECOMPRESSOR(o) (G_TYPE_CHECK_INSTANCE_CAST((o), G_TYPE_ZLIB_DECOMPRESSOR, GZlibDecompressor))
#define G_IS_ZLIB_DECOMPRESSOR(o) G_TYPE_CHECK_INSTANCE_TYPE((o), G_TYPE_ZLIB_DECOMPRESSOR)
_GLIB_EXTERN GType g_zlib_decompressor_get_type(void);
_GLIB_EXTERN GZlibDecompressor *g_zlib_decompressor_new(GZlibCompressorFormat format);
_GLIB_EXTERN GFileInfo *g_zlib_decompressor_get_file_info(GZlibDecompressor *decompressor);

/* GPollable streams and seekable */
typedef struct _GPollableInputStream GPollableInputStream;
typedef struct _GPollableInputStreamInterface GPollableInputStreamInterface;
struct _GPollableInputStreamInterface {
	GTypeInterface g_iface;
	gboolean (*can_poll)(GPollableInputStream *stream);
	gboolean (*is_readable)(GPollableInputStream *stream);
	GSource *(*create_source)(GPollableInputStream *stream, GCancellable *cancellable);
	gssize (*read_nonblocking)(GPollableInputStream *stream, void *buffer, gsize count,
				   GError **error);
};
#define G_TYPE_POLLABLE_INPUT_STREAM (g_pollable_input_stream_get_type())
#define G_POLLABLE_INPUT_STREAM(o) (G_TYPE_CHECK_INSTANCE_CAST((o), G_TYPE_POLLABLE_INPUT_STREAM, GPollableInputStream))
#define G_IS_POLLABLE_INPUT_STREAM(o) G_TYPE_CHECK_INSTANCE_TYPE((o), G_TYPE_POLLABLE_INPUT_STREAM)
#define G_POLLABLE_INPUT_STREAM_GET_INTERFACE(o) (G_TYPE_INSTANCE_GET_INTERFACE((o), G_TYPE_POLLABLE_INPUT_STREAM, GPollableInputStreamInterface))
_GLIB_EXTERN GType g_pollable_input_stream_get_type(void);
_GLIB_EXTERN gboolean g_pollable_input_stream_can_poll(GPollableInputStream *stream);
_GLIB_EXTERN gboolean g_pollable_input_stream_is_readable(GPollableInputStream *stream);
_GLIB_EXTERN GSource *g_pollable_input_stream_create_source(GPollableInputStream *stream,
							    GCancellable *cancellable);
_GLIB_EXTERN gssize g_pollable_input_stream_read_nonblocking(GPollableInputStream *stream,
							     void *buffer, gsize count,
							     GCancellable *cancellable,
							     GError **error);

typedef struct _GPollableOutputStream GPollableOutputStream;
typedef struct _GPollableOutputStreamInterface GPollableOutputStreamInterface;
struct _GPollableOutputStreamInterface {
	GTypeInterface g_iface;
	gboolean (*can_poll)(GPollableOutputStream *stream);
	gboolean (*is_writable)(GPollableOutputStream *stream);
	GSource *(*create_source)(GPollableOutputStream *stream, GCancellable *cancellable);
	gssize (*write_nonblocking)(GPollableOutputStream *stream, const void *buffer, gsize count,
				    GError **error);
	GPollableReturn (*writev_nonblocking)(GPollableOutputStream *stream,
					      const GOutputVector *vectors, gsize n_vectors,
					      gsize *bytes_written, GError **error);
};
#define G_TYPE_POLLABLE_OUTPUT_STREAM (g_pollable_output_stream_get_type())
#define G_POLLABLE_OUTPUT_STREAM(o) (G_TYPE_CHECK_INSTANCE_CAST((o), G_TYPE_POLLABLE_OUTPUT_STREAM, GPollableOutputStream))
#define G_IS_POLLABLE_OUTPUT_STREAM(o) G_TYPE_CHECK_INSTANCE_TYPE((o), G_TYPE_POLLABLE_OUTPUT_STREAM)
#define G_POLLABLE_OUTPUT_STREAM_GET_INTERFACE(o) (G_TYPE_INSTANCE_GET_INTERFACE((o), G_TYPE_POLLABLE_OUTPUT_STREAM, GPollableOutputStreamInterface))
_GLIB_EXTERN GType g_pollable_output_stream_get_type(void);
_GLIB_EXTERN gboolean g_pollable_output_stream_can_poll(GPollableOutputStream *stream);
_GLIB_EXTERN gboolean g_pollable_output_stream_is_writable(GPollableOutputStream *stream);
_GLIB_EXTERN GSource *g_pollable_output_stream_create_source(GPollableOutputStream *stream,
							     GCancellable *cancellable);
_GLIB_EXTERN gssize g_pollable_output_stream_write_nonblocking(GPollableOutputStream *stream,
							       const void *buffer, gsize count,
							       GCancellable *cancellable,
							       GError **error);
_GLIB_EXTERN GPollableReturn g_pollable_output_stream_writev_nonblocking(
	GPollableOutputStream *stream, const GOutputVector *vectors, gsize n_vectors,
	gsize *bytes_written, GCancellable *cancellable, GError **error);
_GLIB_EXTERN GSource *g_pollable_source_new(gpointer pollable_stream);
_GLIB_EXTERN GSource *g_pollable_source_new_full(gpointer pollable_stream, GSource *child_source,
						 GCancellable *cancellable);
_GLIB_EXTERN gssize g_pollable_stream_read(GInputStream *stream, void *buffer, gsize count,
					   gboolean blocking, GCancellable *cancellable,
					   GError **error);
_GLIB_EXTERN gssize g_pollable_stream_write(GOutputStream *stream, const void *buffer,
					    gsize count, gboolean blocking,
					    GCancellable *cancellable, GError **error);
_GLIB_EXTERN gboolean g_pollable_stream_write_all(GOutputStream *stream, const void *buffer,
						  gsize count, gboolean blocking,
						  gsize *bytes_written,
						  GCancellable *cancellable, GError **error);

typedef struct _GSeekable GSeekable;
typedef struct _GSeekableIface GSeekableIface;
typedef GSeekableIface GSeekableInterface;
struct _GSeekableIface {
	GTypeInterface g_iface;
	goffset (*tell)(GSeekable *seekable);
	gboolean (*can_seek)(GSeekable *seekable);
	gboolean (*seek)(GSeekable *seekable, goffset offset, GSeekType type,
			 GCancellable *cancellable, GError **error);
	gboolean (*can_truncate)(GSeekable *seekable);
	gboolean (*truncate_fn)(GSeekable *seekable, goffset offset, GCancellable *cancellable,
				GError **error);
};
#define G_TYPE_SEEKABLE (g_seekable_get_type())
#define G_SEEKABLE(obj) (G_TYPE_CHECK_INSTANCE_CAST((obj), G_TYPE_SEEKABLE, GSeekable))
#define G_IS_SEEKABLE(obj) G_TYPE_CHECK_INSTANCE_TYPE((obj), G_TYPE_SEEKABLE)
#define G_SEEKABLE_GET_IFACE(obj) (G_TYPE_INSTANCE_GET_INTERFACE((obj), G_TYPE_SEEKABLE, GSeekableIface))
_GLIB_EXTERN GType g_seekable_get_type(void);
_GLIB_EXTERN goffset g_seekable_tell(GSeekable *seekable);
_GLIB_EXTERN gboolean g_seekable_can_seek(GSeekable *seekable);
_GLIB_EXTERN gboolean g_seekable_seek(GSeekable *seekable, goffset offset, GSeekType type,
				      GCancellable *cancellable, GError **error);
_GLIB_EXTERN void g_task_attach_source(GTask *task, GSource *source, GSourceFunc callback);
_GLIB_EXTERN gboolean g_seekable_can_truncate(GSeekable *seekable);
_GLIB_EXTERN gboolean g_seekable_truncate(GSeekable *seekable, goffset offset,
					  GCancellable *cancellable, GError **error);

/* GInitable */
typedef struct _GInitableIface GInitableIface;
typedef GInitableIface GInitableInterface;
struct _GInitableIface {
	GTypeInterface g_iface;
	gboolean (*init)(GInitable *initable, GCancellable *cancellable, GError **error);
};
#define G_TYPE_INITABLE (g_initable_get_type())
#define G_INITABLE(obj) (G_TYPE_CHECK_INSTANCE_CAST((obj), G_TYPE_INITABLE, GInitable))
#define G_IS_INITABLE(obj) G_TYPE_CHECK_INSTANCE_TYPE((obj), G_TYPE_INITABLE)
#define G_INITABLE_GET_IFACE(obj) (G_TYPE_INSTANCE_GET_INTERFACE((obj), G_TYPE_INITABLE, GInitableIface))
_GLIB_EXTERN GType g_initable_get_type(void);
_GLIB_EXTERN gboolean g_initable_init(GInitable *initable, GCancellable *cancellable,
				      GError **error);
_GLIB_EXTERN gpointer g_initable_new(GType object_type, GCancellable *cancellable,
				     GError **error, const gchar *first_property_name, ...);
_GLIB_EXTERN GObject *g_initable_new_valist(GType object_type, const gchar *first_property_name,
					    va_list var_args, GCancellable *cancellable,
					    GError **error);

/* Stream async additions */
_GLIB_EXTERN gboolean g_input_stream_has_pending(GInputStream *stream);
_GLIB_EXTERN gboolean g_input_stream_set_pending(GInputStream *stream, GError **error);
_GLIB_EXTERN void g_input_stream_clear_pending(GInputStream *stream);
_GLIB_EXTERN gboolean g_output_stream_set_pending(GOutputStream *stream, GError **error);
_GLIB_EXTERN void g_output_stream_clear_pending(GOutputStream *stream);
_GLIB_EXTERN gssize g_output_stream_splice(GOutputStream *stream, GInputStream *source,
					   GOutputStreamSpliceFlags flags,
					   GCancellable *cancellable, GError **error);
_GLIB_EXTERN void g_output_stream_splice_async(GOutputStream *stream, GInputStream *source,
					       GOutputStreamSpliceFlags flags,
					       int io_priority, GCancellable *cancellable,
					       GAsyncReadyCallback callback, gpointer user_data);
_GLIB_EXTERN gssize g_output_stream_splice_finish(GOutputStream *stream, GAsyncResult *result,
						  GError **error);
_GLIB_EXTERN GSource *g_cancellable_source_new(GCancellable *cancellable);

/* ------------------------------------------------------------------ */
/* Sockets, resolver and proxy connectables                             */
/* ------------------------------------------------------------------ */
typedef struct _GSocketConnectableIface GSocketConnectableIface;
typedef GSocketConnectableIface GSocketConnectableInterface;
struct _GSocketConnectableIface {
	GTypeInterface g_iface;
	GSocketAddressEnumerator *(*enumerate)(GSocketConnectable *connectable);
	GSocketAddressEnumerator *(*proxy_enumerate)(GSocketConnectable *connectable);
	gchar *(*to_string)(GSocketConnectable *connectable);
};
#define G_TYPE_SOCKET_CONNECTABLE (g_socket_connectable_get_type())
#define G_SOCKET_CONNECTABLE(obj) (G_TYPE_CHECK_INSTANCE_CAST((obj), G_TYPE_SOCKET_CONNECTABLE, GSocketConnectable))
#define G_IS_SOCKET_CONNECTABLE(obj) G_TYPE_CHECK_INSTANCE_TYPE((obj), G_TYPE_SOCKET_CONNECTABLE)
#define G_SOCKET_CONNECTABLE_GET_IFACE(obj) (G_TYPE_INSTANCE_GET_INTERFACE((obj), G_TYPE_SOCKET_CONNECTABLE, GSocketConnectableIface))
_GLIB_EXTERN GType g_socket_connectable_get_type(void);
_GLIB_EXTERN GSocketAddressEnumerator *g_socket_connectable_enumerate(GSocketConnectable *connectable);
_GLIB_EXTERN GSocketAddressEnumerator *g_socket_connectable_proxy_enumerate(GSocketConnectable *connectable);
_GLIB_EXTERN gchar *g_socket_connectable_to_string(GSocketConnectable *connectable);

typedef struct _GSocketAddressEnumerator GSocketAddressEnumerator;
typedef struct _GSocketAddressEnumeratorClass GSocketAddressEnumeratorClass;
struct _GSocketAddressEnumerator {
	GObject parent_instance;
};
struct _GSocketAddressEnumeratorClass {
	GObjectClass parent_class;
	GSocketAddress *(*next)(GSocketAddressEnumerator *enumerator, GCancellable *cancellable,
				GError **error);
	void (*next_async)(GSocketAddressEnumerator *enumerator, GCancellable *cancellable,
			   GAsyncReadyCallback callback, gpointer user_data);
	GSocketAddress *(*next_finish)(GSocketAddressEnumerator *enumerator, GAsyncResult *result,
				       GError **error);
};
#define G_TYPE_SOCKET_ADDRESS_ENUMERATOR (g_socket_address_enumerator_get_type())
#define G_SOCKET_ADDRESS_ENUMERATOR(o) (G_TYPE_CHECK_INSTANCE_CAST((o), G_TYPE_SOCKET_ADDRESS_ENUMERATOR, GSocketAddressEnumerator))
#define G_IS_SOCKET_ADDRESS_ENUMERATOR(o) G_TYPE_CHECK_INSTANCE_TYPE((o), G_TYPE_SOCKET_ADDRESS_ENUMERATOR)
#define G_SOCKET_ADDRESS_ENUMERATOR_CLASS(k) (G_TYPE_CHECK_CLASS_CAST((k), G_TYPE_SOCKET_ADDRESS_ENUMERATOR, GSocketAddressEnumeratorClass))
#define G_SOCKET_ADDRESS_ENUMERATOR_GET_CLASS(o) (G_TYPE_INSTANCE_GET_CLASS((o), G_TYPE_SOCKET_ADDRESS_ENUMERATOR, GSocketAddressEnumeratorClass))
_GLIB_EXTERN GType g_socket_address_enumerator_get_type(void);
_GLIB_EXTERN GSocketAddress *g_socket_address_enumerator_next(GSocketAddressEnumerator *enumerator,
							      GCancellable *cancellable,
							      GError **error);
_GLIB_EXTERN void g_socket_address_enumerator_next_async(GSocketAddressEnumerator *enumerator,
							 GCancellable *cancellable,
							 GAsyncReadyCallback callback,
							 gpointer user_data);
_GLIB_EXTERN GSocketAddress *g_socket_address_enumerator_next_finish(
	GSocketAddressEnumerator *enumerator, GAsyncResult *result, GError **error);

typedef struct _GNetworkAddress GNetworkAddress;
typedef struct _GNetworkAddressClass GNetworkAddressClass;
struct _GNetworkAddress {
	GObject parent_instance;
	gpointer priv;
};
struct _GNetworkAddressClass { GObjectClass parent_class; };
#define G_TYPE_NETWORK_ADDRESS (g_network_address_get_type())
#define G_NETWORK_ADDRESS(o) (G_TYPE_CHECK_INSTANCE_CAST((o), G_TYPE_NETWORK_ADDRESS, GNetworkAddress))
#define G_IS_NETWORK_ADDRESS(o) G_TYPE_CHECK_INSTANCE_TYPE((o), G_TYPE_NETWORK_ADDRESS)
_GLIB_EXTERN GType g_network_address_get_type(void);
_GLIB_EXTERN GSocketConnectable *g_network_address_new(const gchar *hostname, guint16 port);
_GLIB_EXTERN GSocketConnectable *g_network_address_new_loopback(guint16 port);
_GLIB_EXTERN GSocketConnectable *g_network_address_parse(const gchar *host_and_port,
							  guint16 default_port, GError **error);
_GLIB_EXTERN GSocketConnectable *g_network_address_parse_uri(const gchar *uri,
							      guint16 default_port, GError **error);
_GLIB_EXTERN const gchar *g_network_address_get_hostname(GNetworkAddress *addr);
_GLIB_EXTERN guint16 g_network_address_get_port(GNetworkAddress *addr);
_GLIB_EXTERN const gchar *g_network_address_get_scheme(GNetworkAddress *addr);

typedef struct _GNetworkService GNetworkService;
typedef struct _GNetworkServiceClass GNetworkServiceClass;
struct _GNetworkService {
	GObject parent_instance;
	gpointer priv;
};
struct _GNetworkServiceClass { GObjectClass parent_class; };
#define G_TYPE_NETWORK_SERVICE (g_network_service_get_type())
#define G_NETWORK_SERVICE(o) (G_TYPE_CHECK_INSTANCE_CAST((o), G_TYPE_NETWORK_SERVICE, GNetworkService))
#define G_IS_NETWORK_SERVICE(o) G_TYPE_CHECK_INSTANCE_TYPE((o), G_TYPE_NETWORK_SERVICE)
_GLIB_EXTERN GType g_network_service_get_type(void);
_GLIB_EXTERN GSocketConnectable *g_network_service_new(const gchar *service, const gchar *protocol,
						       const gchar *domain);
_GLIB_EXTERN const gchar *g_network_service_get_service(GNetworkService *srv);
_GLIB_EXTERN const gchar *g_network_service_get_protocol(GNetworkService *srv);
_GLIB_EXTERN const gchar *g_network_service_get_domain(GNetworkService *srv);
_GLIB_EXTERN const gchar *g_network_service_get_scheme(GNetworkService *srv);
_GLIB_EXTERN void g_network_service_set_scheme(GNetworkService *srv, const gchar *scheme);

typedef struct _GResolver GResolver;
typedef struct _GResolverClass GResolverClass;
struct _GResolver {
	GObject parent_instance;
	gpointer priv;
};
struct _GResolverClass {
	GObjectClass parent_class;
	void (*reload)(GResolver *resolver);
	GList *(*lookup_by_name)(GResolver *resolver, const gchar *hostname,
				 GCancellable *cancellable, GError **error);
	void (*lookup_by_name_async)(GResolver *resolver, const gchar *hostname,
				     GCancellable *cancellable, GAsyncReadyCallback callback,
				     gpointer user_data);
	GList *(*lookup_by_name_finish)(GResolver *resolver, GAsyncResult *result, GError **error);
	gchar *(*lookup_by_address)(GResolver *resolver, GInetAddress *address,
				    GCancellable *cancellable, GError **error);
	void (*lookup_by_address_async)(GResolver *resolver, GInetAddress *address,
					GCancellable *cancellable, GAsyncReadyCallback callback,
					gpointer user_data);
	gchar *(*lookup_by_address_finish)(GResolver *resolver, GAsyncResult *result,
					   GError **error);
	GList *(*lookup_service)(GResolver *resolver, const gchar *rrname,
				 GCancellable *cancellable, GError **error);
	void (*lookup_service_async)(GResolver *resolver, const gchar *rrname,
				     GCancellable *cancellable, GAsyncReadyCallback callback,
				     gpointer user_data);
	GList *(*lookup_service_finish)(GResolver *resolver, GAsyncResult *result, GError **error);
	GList *(*lookup_records)(GResolver *resolver, const gchar *rrname,
				 GResolverRecordType record_type, GCancellable *cancellable,
				 GError **error);
	void (*lookup_records_async)(GResolver *resolver, const gchar *rrname,
				     GResolverRecordType record_type, GCancellable *cancellable,
				     GAsyncReadyCallback callback, gpointer user_data);
	GList *(*lookup_records_finish)(GResolver *resolver, GAsyncResult *result, GError **error);
	void (*lookup_by_name_with_flags_async)(GResolver *resolver, const gchar *hostname,
						GResolverNameLookupFlags flags,
						GCancellable *cancellable,
						GAsyncReadyCallback callback, gpointer user_data);
	GList *(*lookup_by_name_with_flags_finish)(GResolver *resolver, GAsyncResult *result,
						   GError **error);
	GList *(*lookup_by_name_with_flags)(GResolver *resolver, const gchar *hostname,
					    GResolverNameLookupFlags flags,
					    GCancellable *cancellable, GError **error);
};
#define G_TYPE_RESOLVER (g_resolver_get_type())
#define G_RESOLVER(o) (G_TYPE_CHECK_INSTANCE_CAST((o), G_TYPE_RESOLVER, GResolver))
#define G_RESOLVER_CLASS(k) (G_TYPE_CHECK_CLASS_CAST((k), G_TYPE_RESOLVER, GResolverClass))
#define G_IS_RESOLVER(o) G_TYPE_CHECK_INSTANCE_TYPE((o), G_TYPE_RESOLVER)
#define G_RESOLVER_GET_CLASS(o) (G_TYPE_INSTANCE_GET_CLASS((o), G_TYPE_RESOLVER, GResolverClass))
_GLIB_EXTERN GType g_resolver_get_type(void);
_GLIB_EXTERN GResolver *g_resolver_get_default(void);
_GLIB_EXTERN void g_resolver_set_default(GResolver *resolver);
_GLIB_EXTERN GQuark g_resolver_error_quark(void);
_GLIB_EXTERN GList *g_resolver_lookup_by_name(GResolver *resolver, const gchar *hostname,
					      GCancellable *cancellable, GError **error);
_GLIB_EXTERN void g_resolver_lookup_by_name_async(GResolver *resolver, const gchar *hostname,
						  GCancellable *cancellable,
						  GAsyncReadyCallback callback, gpointer user_data);
_GLIB_EXTERN GList *g_resolver_lookup_by_name_finish(GResolver *resolver, GAsyncResult *result,
						     GError **error);
_GLIB_EXTERN void g_resolver_lookup_by_name_with_flags_async(
	GResolver *resolver, const gchar *hostname, GResolverNameLookupFlags flags,
	GCancellable *cancellable, GAsyncReadyCallback callback, gpointer user_data);
_GLIB_EXTERN GList *g_resolver_lookup_by_name_with_flags_finish(GResolver *resolver,
								GAsyncResult *result,
								GError **error);
_GLIB_EXTERN GList *g_resolver_lookup_by_name_with_flags(GResolver *resolver,
							 const gchar *hostname,
							 GResolverNameLookupFlags flags,
							 GCancellable *cancellable,
							 GError **error);
_GLIB_EXTERN void g_resolver_free_addresses(GList *addresses);
_GLIB_EXTERN gchar *g_resolver_lookup_by_address(GResolver *resolver, GInetAddress *address,
						 GCancellable *cancellable, GError **error);
_GLIB_EXTERN void g_resolver_lookup_by_address_async(GResolver *resolver, GInetAddress *address,
						     GCancellable *cancellable,
						     GAsyncReadyCallback callback,
						     gpointer user_data);
_GLIB_EXTERN gchar *g_resolver_lookup_by_address_finish(GResolver *resolver, GAsyncResult *result,
							GError **error);
_GLIB_EXTERN GList *g_resolver_lookup_service(GResolver *resolver, const gchar *service,
					      const gchar *protocol, const gchar *domain,
					      GCancellable *cancellable, GError **error);
_GLIB_EXTERN GList *g_resolver_lookup_records(GResolver *resolver, const gchar *rrname,
					      GResolverRecordType record_type,
					      GCancellable *cancellable, GError **error);
_GLIB_EXTERN void g_resolver_free_targets(GList *targets);

/* GSimpleProxyResolver */
typedef struct _GSimpleProxyResolver GSimpleProxyResolver;
typedef struct _GSimpleProxyResolverClass GSimpleProxyResolverClass;
struct _GSimpleProxyResolver { GObject parent_instance; gpointer priv; };
struct _GSimpleProxyResolverClass {
	GObjectClass parent_class;
	void (*_g_reserved1)(void);
	void (*_g_reserved2)(void);
	void (*_g_reserved3)(void);
	void (*_g_reserved4)(void);
	void (*_g_reserved5)(void);
};
#define G_TYPE_SIMPLE_PROXY_RESOLVER (g_simple_proxy_resolver_get_type())
#define G_SIMPLE_PROXY_RESOLVER(o) (G_TYPE_CHECK_INSTANCE_CAST((o), G_TYPE_SIMPLE_PROXY_RESOLVER, GSimpleProxyResolver))
#define G_IS_SIMPLE_PROXY_RESOLVER(o) G_TYPE_CHECK_INSTANCE_TYPE((o), G_TYPE_SIMPLE_PROXY_RESOLVER)
_GLIB_EXTERN GType g_simple_proxy_resolver_get_type(void);
_GLIB_EXTERN GProxyResolver *g_simple_proxy_resolver_new(const gchar *default_proxy, gchar **ignore_hosts);
_GLIB_EXTERN void g_simple_proxy_resolver_set_default_proxy(GSimpleProxyResolver *resolver, const gchar *default_proxy);
_GLIB_EXTERN void g_simple_proxy_resolver_set_ignore_hosts(GSimpleProxyResolver *resolver, gchar **ignore_hosts);
_GLIB_EXTERN void g_simple_proxy_resolver_set_uri_proxy(GSimpleProxyResolver *resolver, const gchar *uri_scheme, const gchar *proxy);

/* Proxy types */
typedef struct _GProxyResolverInterface GProxyResolverInterface;
struct _GProxyResolverInterface {
	GTypeInterface g_iface;
	gboolean (*is_supported)(GProxyResolver *resolver);
	gchar **(*lookup)(GProxyResolver *resolver, const gchar *uri, GCancellable *cancellable,
			  GError **error);
	void (*lookup_async)(GProxyResolver *resolver, const gchar *uri,
			     GCancellable *cancellable, GAsyncReadyCallback callback,
			     gpointer user_data);
	gchar **(*lookup_finish)(GProxyResolver *resolver, GAsyncResult *result, GError **error);
};
#define G_TYPE_PROXY_RESOLVER (g_proxy_resolver_get_type())
#define G_PROXY_RESOLVER(o) (G_TYPE_CHECK_INSTANCE_CAST((o), G_TYPE_PROXY_RESOLVER, GProxyResolver))
#define G_IS_PROXY_RESOLVER(o) G_TYPE_CHECK_INSTANCE_TYPE((o), G_TYPE_PROXY_RESOLVER)
#define G_PROXY_RESOLVER_GET_IFACE(o) (G_TYPE_INSTANCE_GET_INTERFACE((o), G_TYPE_PROXY_RESOLVER, GProxyResolverInterface))
_GLIB_EXTERN GType g_proxy_resolver_get_type(void);
_GLIB_EXTERN GProxyResolver *g_proxy_resolver_get_default(void);
_GLIB_EXTERN gboolean g_proxy_resolver_is_supported(GProxyResolver *resolver);
_GLIB_EXTERN gchar **g_proxy_resolver_lookup(GProxyResolver *resolver, const gchar *uri,
					     GCancellable *cancellable, GError **error);
_GLIB_EXTERN void g_proxy_resolver_lookup_async(GProxyResolver *resolver, const gchar *uri,
						GCancellable *cancellable,
						GAsyncReadyCallback callback, gpointer user_data);
_GLIB_EXTERN gchar **g_proxy_resolver_lookup_finish(GProxyResolver *resolver,
						    GAsyncResult *result, GError **error);

typedef struct _GProxy GProxy;
typedef struct _GProxyInterface GProxyInterface;
struct _GProxyInterface {
	GTypeInterface g_iface;
	GIOStream *(*connect)(GProxy *proxy, GIOStream *connection, GProxyAddress *proxy_address,
			      GCancellable *cancellable, GError **error);
	void (*connect_async)(GProxy *proxy, GIOStream *connection, GProxyAddress *proxy_address,
			      GCancellable *cancellable, GAsyncReadyCallback callback,
			      gpointer user_data);
	GIOStream *(*connect_finish)(GProxy *proxy, GAsyncResult *result, GError **error);
	gboolean (*supports_hostname)(GProxy *proxy);
};
#define G_TYPE_PROXY (g_proxy_get_type())
#define G_PROXY(o) (G_TYPE_CHECK_INSTANCE_CAST((o), G_TYPE_PROXY, GProxy))
#define G_IS_PROXY(o) G_TYPE_CHECK_INSTANCE_TYPE((o), G_TYPE_PROXY)
#define G_PROXY_GET_IFACE(o) (G_TYPE_INSTANCE_GET_INTERFACE((o), G_TYPE_PROXY, GProxyInterface))
_GLIB_EXTERN GType g_proxy_get_type(void);
_GLIB_EXTERN GProxy *g_proxy_get_default_for_protocol(const gchar *protocol);
_GLIB_EXTERN GIOStream *g_proxy_connect(GProxy *proxy, GIOStream *connection,
					GProxyAddress *proxy_address, GCancellable *cancellable,
					GError **error);
_GLIB_EXTERN gboolean g_proxy_supports_hostname(GProxy *proxy);

typedef struct _GProxyAddress GProxyAddress;
typedef struct _GProxyAddressClass GProxyAddressClass;
struct _GProxyAddress {
	GInetSocketAddress parent_instance;
	gpointer proxy_priv;
};
struct _GProxyAddressClass { GInetSocketAddressClass parent_class; };
#define G_TYPE_PROXY_ADDRESS (g_proxy_address_get_type())
#define G_PROXY_ADDRESS(o) (G_TYPE_CHECK_INSTANCE_CAST((o), G_TYPE_PROXY_ADDRESS, GProxyAddress))
#define G_PROXY_ADDRESS_CLASS(k) (G_TYPE_CHECK_CLASS_CAST((k), G_TYPE_PROXY_ADDRESS, GProxyAddressClass))
#define G_IS_PROXY_ADDRESS(o) G_TYPE_CHECK_INSTANCE_TYPE((o), G_TYPE_PROXY_ADDRESS)
#define G_PROXY_ADDRESS_GET_CLASS(o) (G_TYPE_INSTANCE_GET_CLASS((o), G_TYPE_PROXY_ADDRESS, GProxyAddressClass))
_GLIB_EXTERN GType g_proxy_address_get_type(void);
_GLIB_EXTERN GSocketAddress *g_proxy_address_new(GInetAddress *inetaddr, guint16 port,
						 const gchar *protocol, const gchar *dest_hostname,
						 guint16 dest_port, const gchar *username,
						 const gchar *password);
_GLIB_EXTERN const gchar *g_proxy_address_get_protocol(GProxyAddress *proxy);
_GLIB_EXTERN const gchar *g_proxy_address_get_destination_protocol(GProxyAddress *proxy);
_GLIB_EXTERN const gchar *g_proxy_address_get_destination_hostname(GProxyAddress *proxy);
_GLIB_EXTERN guint16 g_proxy_address_get_destination_port(GProxyAddress *proxy);
_GLIB_EXTERN const gchar *g_proxy_address_get_username(GProxyAddress *proxy);
_GLIB_EXTERN const gchar *g_proxy_address_get_password(GProxyAddress *proxy);
_GLIB_EXTERN const gchar *g_proxy_address_get_uri(GProxyAddress *proxy);

typedef struct _GProxyAddressEnumerator GProxyAddressEnumerator;
typedef struct _GProxyAddressEnumeratorClass GProxyAddressEnumeratorClass;
struct _GProxyAddressEnumerator {
	GSocketAddressEnumerator parent_instance;
	gpointer priv;
};
struct _GProxyAddressEnumeratorClass {
	GSocketAddressEnumeratorClass parent_class;
	void (*_g_reserved1)(void);
	void (*_g_reserved2)(void);
	void (*_g_reserved3)(void);
	void (*_g_reserved4)(void);
	void (*_g_reserved5)(void);
	void (*_g_reserved6)(void);
	void (*_g_reserved7)(void);
};
#define G_TYPE_PROXY_ADDRESS_ENUMERATOR (g_proxy_address_enumerator_get_type())
#define G_IS_PROXY_ADDRESS_ENUMERATOR(o) G_TYPE_CHECK_INSTANCE_TYPE((o), G_TYPE_PROXY_ADDRESS_ENUMERATOR)
_GLIB_EXTERN GType g_proxy_address_enumerator_get_type(void);

/* Socket client/connection factory additions */
_GLIB_EXTERN void g_socket_client_set_enable_proxy(GSocketClient *client, gboolean enable);
_GLIB_EXTERN gboolean g_socket_client_get_enable_proxy(GSocketClient *client);
_GLIB_EXTERN void g_socket_client_set_proxy_resolver(GSocketClient *client,
						     GProxyResolver *proxy_resolver);
_GLIB_EXTERN GProxyResolver *g_socket_client_get_proxy_resolver(GSocketClient *client);
_GLIB_EXTERN void g_socket_client_add_application_proxy(GSocketClient *client,
							const gchar *protocol);
_GLIB_EXTERN gboolean g_socket_client_get_tls(GSocketClient *client);
_GLIB_EXTERN void g_socket_client_set_tls(GSocketClient *client, gboolean tls);
_GLIB_EXTERN GTlsCertificateFlags g_socket_client_get_tls_validation_flags(GSocketClient *client);
_GLIB_EXTERN void g_socket_client_set_tls_validation_flags(GSocketClient *client,
							   GTlsCertificateFlags flags);
_GLIB_EXTERN GSocketConnection *g_socket_client_connect_to_service(GSocketClient *client,
								   const gchar *domain,
								   const gchar *service,
								   GCancellable *cancellable,
								   GError **error);
_GLIB_EXTERN GSocketConnection *g_socket_connection_factory_create_connection(GSocket *socket);
_GLIB_EXTERN GType g_socket_connection_factory_lookup_type(GSocketFamily family,
							   GSocketType type,
							   gint protocol);
_GLIB_EXTERN void g_socket_connection_factory_register_type(GType type, GSocketFamily family,
							    GSocketType socket_type, gint protocol);

/* ------------------------------------------------------------------ */
/* TLS stubs (types compatible with GIO; operations are unsupported)    */
/* ------------------------------------------------------------------ */
typedef struct _GTlsClientConnection GTlsClientConnection;
typedef struct _GTlsServerConnection GTlsServerConnection;
typedef struct _GTlsInteraction GTlsInteraction;
typedef struct _GTlsCertificate GTlsCertificate;
typedef struct _GTlsCertificateClass GTlsCertificateClass;
struct _GTlsCertificate {
	GObject parent_instance;
	gpointer priv;
};
struct _GTlsCertificateClass {
	GObjectClass parent_class;
	GTlsCertificateFlags (*verify)(GTlsCertificate *cert, GSocketConnectable *identity,
				       GTlsCertificate *trusted_ca);
	gpointer padding[8];
};
#define G_TYPE_TLS_CERTIFICATE (g_tls_certificate_get_type())
#define G_TLS_CERTIFICATE(o) (G_TYPE_CHECK_INSTANCE_CAST((o), G_TYPE_TLS_CERTIFICATE, GTlsCertificate))
#define G_TLS_CERTIFICATE_CLASS(k) (G_TYPE_CHECK_CLASS_CAST((k), G_TYPE_TLS_CERTIFICATE, GTlsCertificateClass))
#define G_IS_TLS_CERTIFICATE(o) G_TYPE_CHECK_INSTANCE_TYPE((o), G_TYPE_TLS_CERTIFICATE)
#define G_TLS_CERTIFICATE_GET_CLASS(o) (G_TYPE_INSTANCE_GET_CLASS((o), G_TYPE_TLS_CERTIFICATE, GTlsCertificateClass))
_GLIB_EXTERN GType g_tls_certificate_get_type(void);
_GLIB_EXTERN GTlsCertificate *g_tls_certificate_new_from_pem(const gchar *data, gssize length,
							     GError **error);
_GLIB_EXTERN GTlsCertificate *g_tls_certificate_new_from_file(const gchar *file, GError **error);
_GLIB_EXTERN GTlsCertificate *g_tls_certificate_new_from_file_with_password(const gchar *file,
									    const gchar *password,
									    GError **error);
_GLIB_EXTERN GTlsCertificate *g_tls_certificate_new_from_pkcs11_uris(const gchar *pkcs11_uri, const gchar *private_key_pkcs11_uri, GError **error);
_GLIB_EXTERN GTlsCertificate *g_tls_certificate_new_from_files(const gchar *cert_file,
							       const gchar *key_file, GError **error);
_GLIB_EXTERN GTlsCertificate *g_tls_certificate_new_from_pkcs12(const guint8 *data, gsize length,
								const gchar *password, GError **error);
_GLIB_EXTERN GList *g_tls_certificate_list_new_from_file(const gchar *file, GError **error);
_GLIB_EXTERN GTlsCertificate *g_tls_certificate_get_issuer(GTlsCertificate *cert);
_GLIB_EXTERN GTlsCertificateFlags g_tls_certificate_verify(GTlsCertificate *cert,
							   GSocketConnectable *identity,
							   GTlsCertificate *trusted_ca);
_GLIB_EXTERN gboolean g_tls_certificate_is_same(GTlsCertificate *cert_one,
						GTlsCertificate *cert_two);
_GLIB_EXTERN GDateTime *g_tls_certificate_get_not_valid_before(GTlsCertificate *cert);
_GLIB_EXTERN GDateTime *g_tls_certificate_get_not_valid_after(GTlsCertificate *cert);
_GLIB_EXTERN gchar *g_tls_certificate_get_subject_name(GTlsCertificate *cert);
_GLIB_EXTERN gchar *g_tls_certificate_get_issuer_name(GTlsCertificate *cert);
_GLIB_EXTERN GPtrArray *g_tls_certificate_get_dns_names(GTlsCertificate *cert);
_GLIB_EXTERN GPtrArray *g_tls_certificate_get_ip_addresses(GTlsCertificate *cert);

typedef struct _GTlsDatabase GTlsDatabase;
typedef struct _GTlsDatabaseClass GTlsDatabaseClass;
struct _GTlsDatabase {
	GObject parent_instance;
	gpointer priv;
};
struct _GTlsDatabaseClass {
	GObjectClass parent_class;
	GTlsCertificateFlags (*verify_chain)(GTlsDatabase *self, GTlsCertificate *chain,
					     const gchar *purpose, GSocketConnectable *identity,
					     GTlsInteraction *interaction,
					     GTlsDatabaseVerifyFlags flags,
					     GCancellable *cancellable, GError **error);
	void (*verify_chain_async)(GTlsDatabase *self, GTlsCertificate *chain,
				   const gchar *purpose, GSocketConnectable *identity,
				   GTlsInteraction *interaction, GTlsDatabaseVerifyFlags flags,
				   GCancellable *cancellable, GAsyncReadyCallback callback,
				   gpointer user_data);
	GTlsCertificateFlags (*verify_chain_finish)(GTlsDatabase *self, GAsyncResult *result,
						    GError **error);
	gchar *(*create_certificate_handle)(GTlsDatabase *self, GTlsCertificate *certificate);
	GTlsCertificate *(*lookup_certificate_for_handle)(GTlsDatabase *self, const gchar *handle,
							  GTlsInteraction *interaction,
							  GTlsDatabaseLookupFlags flags,
							  GCancellable *cancellable,
							  GError **error);
	gpointer padding[20];
};
#define G_TYPE_TLS_DATABASE (g_tls_database_get_type())
#define G_TLS_DATABASE(o) (G_TYPE_CHECK_INSTANCE_CAST((o), G_TYPE_TLS_DATABASE, GTlsDatabase))
#define G_IS_TLS_DATABASE(o) G_TYPE_CHECK_INSTANCE_TYPE((o), G_TYPE_TLS_DATABASE)
#define G_TLS_DATABASE_GET_CLASS(o) (G_TYPE_INSTANCE_GET_CLASS((o), G_TYPE_TLS_DATABASE, GTlsDatabaseClass))
_GLIB_EXTERN GType g_tls_database_get_type(void);
_GLIB_EXTERN GTlsCertificateFlags g_tls_database_verify_chain(
	GTlsDatabase *self, GTlsCertificate *chain, const gchar *purpose,
	GSocketConnectable *identity, GTlsInteraction *interaction,
	GTlsDatabaseVerifyFlags flags, GCancellable *cancellable, GError **error);
_GLIB_EXTERN gchar *g_tls_database_create_certificate_handle(GTlsDatabase *self,
							     GTlsCertificate *certificate);
_GLIB_EXTERN void g_tls_database_verify_chain_async(GTlsDatabase *self, GTlsCertificate *chain,
						    const gchar *purpose,
						    GSocketConnectable *identity,
						    GTlsInteraction *interaction,
						    GTlsDatabaseVerifyFlags flags,
						    GCancellable *cancellable,
						    GAsyncReadyCallback callback,
						    gpointer user_data);
_GLIB_EXTERN GTlsCertificateFlags g_tls_database_verify_chain_finish(GTlsDatabase *self,
								     GAsyncResult *result,
								     GError **error);
_GLIB_EXTERN GTlsCertificate *g_tls_database_lookup_certificate_for_handle(
	GTlsDatabase *self, const gchar *handle, GTlsInteraction *interaction,
	GTlsDatabaseLookupFlags flags, GCancellable *cancellable, GError **error);

typedef struct _GTlsPassword GTlsPassword;
typedef struct _GTlsPasswordClass GTlsPasswordClass;
struct _GTlsPassword {
	GObject parent_instance;
	gpointer priv;
};
struct _GTlsPasswordClass {
	GObjectClass parent_class;
	const guchar *(*get_value)(GTlsPassword *password, gsize *length);
	void (*set_value)(GTlsPassword *password, guchar *value, gssize length,
			  GDestroyNotify destroy);
	const gchar *(*get_default_warning)(GTlsPassword *password);
	gpointer padding[4];
};
#define G_TYPE_TLS_PASSWORD (g_tls_password_get_type())
#define G_TLS_PASSWORD(o) (G_TYPE_CHECK_INSTANCE_CAST((o), G_TYPE_TLS_PASSWORD, GTlsPassword))
#define G_IS_TLS_PASSWORD(o) G_TYPE_CHECK_INSTANCE_TYPE((o), G_TYPE_TLS_PASSWORD)
#define G_TLS_PASSWORD_GET_CLASS(o) (G_TYPE_INSTANCE_GET_CLASS((o), G_TYPE_TLS_PASSWORD, GTlsPasswordClass))
_GLIB_EXTERN GType g_tls_password_get_type(void);
_GLIB_EXTERN GTlsPassword *g_tls_password_new(GTlsPasswordFlags flags, const gchar *description);
_GLIB_EXTERN const guchar *g_tls_password_get_value(GTlsPassword *password, gsize *length);
_GLIB_EXTERN void g_tls_password_set_value(GTlsPassword *password, const guchar *value,
					   gssize length);
_GLIB_EXTERN void g_tls_password_set_value_full(GTlsPassword *password, guchar *value,
						gssize length, GDestroyNotify destroy);
_GLIB_EXTERN GTlsPasswordFlags g_tls_password_get_flags(GTlsPassword *password);
_GLIB_EXTERN void g_tls_password_set_flags(GTlsPassword *password, GTlsPasswordFlags flags);
_GLIB_EXTERN const gchar *g_tls_password_get_description(GTlsPassword *password);
_GLIB_EXTERN void g_tls_password_set_description(GTlsPassword *password, const gchar *description);
_GLIB_EXTERN const gchar *g_tls_password_get_warning(GTlsPassword *password);
_GLIB_EXTERN void g_tls_password_set_warning(GTlsPassword *password, const gchar *warning);

typedef struct _GTlsConnection GTlsConnection;
typedef struct _GTlsConnectionClass GTlsConnectionClass;
struct _GTlsConnection {
	GIOStream parent_instance;
	gpointer priv;
};
struct _GTlsConnectionClass {
	GIOStreamClass parent_class;
	gboolean (*accept_certificate)(GTlsConnection *connection, GTlsCertificate *peer_cert,
				       GTlsCertificateFlags errors);
	gboolean (*handshake)(GTlsConnection *conn, GCancellable *cancellable, GError **error);
	void (*handshake_async)(GTlsConnection *conn, int io_priority, GCancellable *cancellable,
				GAsyncReadyCallback callback, gpointer user_data);
	gboolean (*handshake_finish)(GTlsConnection *conn, GAsyncResult *result, GError **error);
	gpointer padding[6];
};
#define G_TYPE_TLS_CONNECTION (g_tls_connection_get_type())
#define G_TLS_CONNECTION(o) (G_TYPE_CHECK_INSTANCE_CAST((o), G_TYPE_TLS_CONNECTION, GTlsConnection))
#define G_TLS_CONNECTION_CLASS(k) (G_TYPE_CHECK_CLASS_CAST((k), G_TYPE_TLS_CONNECTION, GTlsConnectionClass))
#define G_IS_TLS_CONNECTION(o) G_TYPE_CHECK_INSTANCE_TYPE((o), G_TYPE_TLS_CONNECTION)
#define G_TLS_CONNECTION_GET_CLASS(o) (G_TYPE_INSTANCE_GET_CLASS((o), G_TYPE_TLS_CONNECTION, GTlsConnectionClass))
_GLIB_EXTERN GType g_tls_connection_get_type(void);
_GLIB_EXTERN void g_tls_connection_set_database(GTlsConnection *conn, GTlsDatabase *database);
_GLIB_EXTERN GTlsDatabase *g_tls_connection_get_database(GTlsConnection *conn);
_GLIB_EXTERN void g_tls_connection_set_use_system_certdb(GTlsConnection *conn,
							 gboolean use_system_certdb);
_GLIB_EXTERN gboolean g_tls_connection_get_use_system_certdb(GTlsConnection *conn);
_GLIB_EXTERN void g_tls_connection_set_certificate(GTlsConnection *conn,
						   GTlsCertificate *certificate);
_GLIB_EXTERN GTlsCertificate *g_tls_connection_get_certificate(GTlsConnection *conn);
_GLIB_EXTERN void g_tls_connection_set_interaction(GTlsConnection *conn,
						   GTlsInteraction *interaction);
_GLIB_EXTERN GTlsInteraction *g_tls_connection_get_interaction(GTlsConnection *conn);
_GLIB_EXTERN GTlsCertificate *g_tls_connection_get_peer_certificate(GTlsConnection *conn);
_GLIB_EXTERN GTlsCertificateFlags g_tls_connection_get_peer_certificate_errors(GTlsConnection *conn);
_GLIB_EXTERN void g_tls_connection_set_require_close_notify(GTlsConnection *conn,
							    gboolean require_close_notify);
_GLIB_EXTERN gboolean g_tls_connection_get_require_close_notify(GTlsConnection *conn);
_GLIB_EXTERN void g_tls_connection_set_rehandshake_mode(GTlsConnection *conn,
							GTlsRehandshakeMode mode);
_GLIB_EXTERN GTlsRehandshakeMode g_tls_connection_get_rehandshake_mode(GTlsConnection *conn);
_GLIB_EXTERN void g_tls_connection_set_advertised_protocols(GTlsConnection *conn,
							    const gchar *const *protocols);
_GLIB_EXTERN const gchar *g_tls_connection_get_negotiated_protocol(GTlsConnection *conn);
_GLIB_EXTERN gboolean g_tls_connection_handshake(GTlsConnection *conn, GCancellable *cancellable,
						 GError **error);
_GLIB_EXTERN void g_tls_connection_handshake_async(GTlsConnection *conn, int io_priority,
						   GCancellable *cancellable,
						   GAsyncReadyCallback callback,
						   gpointer user_data);
_GLIB_EXTERN gboolean g_tls_connection_handshake_finish(GTlsConnection *conn,
							GAsyncResult *result, GError **error);
_GLIB_EXTERN GTlsProtocolVersion g_tls_connection_get_protocol_version(GTlsConnection *conn);
_GLIB_EXTERN gchar *g_tls_connection_get_ciphersuite_name(GTlsConnection *conn);
_GLIB_EXTERN gboolean g_tls_connection_emit_accept_certificate(GTlsConnection *conn,
							       GTlsCertificate *peer_cert,
							       GTlsCertificateFlags errors);
_GLIB_EXTERN gboolean g_tls_connection_get_channel_binding_data(GTlsConnection *conn,
								GTlsChannelBindingType type,
								GByteArray *data,
								GError **error);
_GLIB_EXTERN GQuark g_tls_error_quark(void);
_GLIB_EXTERN GQuark g_tls_channel_binding_error_quark(void);
#define G_TLS_CHANNEL_BINDING_ERROR (g_tls_channel_binding_error_quark())
#define G_TLS_PASSWORD_DEFAULT_WARNING "The password is required"

typedef struct _GTlsClientConnectionInterface GTlsClientConnectionInterface;
struct _GTlsClientConnectionInterface {
	GTypeInterface g_iface;
	void (*copy_session_state)(GTlsClientConnection *conn, GTlsClientConnection *source);
};
#define G_TYPE_TLS_CLIENT_CONNECTION (g_tls_client_connection_get_type())
#define G_TLS_CLIENT_CONNECTION(o) (G_TYPE_CHECK_INSTANCE_CAST((o), G_TYPE_TLS_CLIENT_CONNECTION, GTlsClientConnection))
#define G_IS_TLS_CLIENT_CONNECTION(o) G_TYPE_CHECK_INSTANCE_TYPE((o), G_TYPE_TLS_CLIENT_CONNECTION)
_GLIB_EXTERN GType g_tls_client_connection_get_type(void);
_GLIB_EXTERN GIOStream *g_tls_client_connection_new(GIOStream *base_io_stream,
						    GSocketConnectable *server_identity,
						    GError **error);
_GLIB_EXTERN GTlsCertificateFlags g_tls_client_connection_get_validation_flags(
	GTlsClientConnection *conn);
_GLIB_EXTERN void g_tls_client_connection_set_validation_flags(GTlsClientConnection *conn,
							       GTlsCertificateFlags flags);
_GLIB_EXTERN GSocketConnectable *g_tls_client_connection_get_server_identity(
	GTlsClientConnection *conn);
_GLIB_EXTERN void g_tls_client_connection_set_server_identity(GTlsClientConnection *conn,
							      GSocketConnectable *identity);
_GLIB_EXTERN gboolean g_tls_client_connection_get_use_ssl3(GTlsClientConnection *conn);
_GLIB_EXTERN void g_tls_client_connection_set_use_ssl3(GTlsClientConnection *conn,
						       gboolean use_ssl3);
_GLIB_EXTERN GList *g_tls_client_connection_get_accepted_cas(GTlsClientConnection *conn);
_GLIB_EXTERN void g_tls_client_connection_copy_session_state(GTlsClientConnection *conn,
							     GTlsClientConnection *source);

typedef struct _GTlsServerConnectionInterface GTlsServerConnectionInterface;
struct _GTlsServerConnectionInterface { GTypeInterface g_iface; };
#define G_TYPE_TLS_SERVER_CONNECTION (g_tls_server_connection_get_type())
#define G_TLS_SERVER_CONNECTION(o) (G_TYPE_CHECK_INSTANCE_CAST((o), G_TYPE_TLS_SERVER_CONNECTION, GTlsServerConnection))
#define G_IS_TLS_SERVER_CONNECTION(o) G_TYPE_CHECK_INSTANCE_TYPE((o), G_TYPE_TLS_SERVER_CONNECTION)
_GLIB_EXTERN GType g_tls_server_connection_get_type(void);
_GLIB_EXTERN GIOStream *g_tls_server_connection_new(GIOStream *base_io_stream,
						    GTlsCertificate *certificate, GError **error);

typedef struct _GTlsBackend GTlsBackend;
typedef struct _GTlsBackendInterface GTlsBackendInterface;
struct _GTlsBackend { GTypeInterface g_iface; };
struct _GTlsBackendInterface {
	GTypeInterface g_iface;
	gboolean (*supports_tls)(GTlsBackend *backend);
	GType (*get_certificate_type)(void);
	GType (*get_client_connection_type)(void);
	GType (*get_server_connection_type)(void);
	GType (*get_file_database_type)(void);
	GTlsDatabase *(*get_default_database)(GTlsBackend *backend);
	gboolean (*supports_dtls)(GTlsBackend *backend);
	GType (*get_dtls_client_connection_type)(void);
	GType (*get_dtls_server_connection_type)(void);
};
#define G_TYPE_TLS_BACKEND (g_tls_backend_get_type())
#define G_TLS_BACKEND(o) (G_TYPE_CHECK_INSTANCE_CAST((o), G_TYPE_TLS_BACKEND, GTlsBackend))
#define G_IS_TLS_BACKEND(o) G_TYPE_CHECK_INSTANCE_TYPE((o), G_TYPE_TLS_BACKEND)
#define G_TLS_BACKEND_GET_INTERFACE(o) (G_TYPE_INSTANCE_GET_INTERFACE((o), G_TYPE_TLS_BACKEND, GTlsBackendInterface))
_GLIB_EXTERN GType g_tls_backend_get_type(void);
_GLIB_EXTERN GTlsBackend *g_tls_backend_get_default(void);
_GLIB_EXTERN GTlsDatabase *g_tls_backend_get_default_database(GTlsBackend *backend);
_GLIB_EXTERN void g_tls_backend_set_default_database(GTlsBackend *backend, GTlsDatabase *database);
_GLIB_EXTERN gboolean g_tls_backend_supports_tls(GTlsBackend *backend);
_GLIB_EXTERN gboolean g_tls_backend_supports_dtls(GTlsBackend *backend);
_GLIB_EXTERN GType g_tls_backend_get_certificate_type(GTlsBackend *backend);
_GLIB_EXTERN GType g_tls_backend_get_client_connection_type(GTlsBackend *backend);
_GLIB_EXTERN GType g_tls_backend_get_server_connection_type(GTlsBackend *backend);
_GLIB_EXTERN GType g_tls_backend_get_file_database_type(GTlsBackend *backend);

typedef struct _GTlsFileDatabaseInterface GTlsFileDatabaseInterface;
struct _GTlsFileDatabaseInterface {
	GTypeInterface g_iface;
	gpointer padding[8];
};
#define G_TYPE_TLS_FILE_DATABASE (g_tls_file_database_get_type())
#define G_TLS_FILE_DATABASE(o) (G_TYPE_CHECK_INSTANCE_CAST((o), G_TYPE_TLS_FILE_DATABASE, GTlsFileDatabase))
#define G_IS_TLS_FILE_DATABASE(o) G_TYPE_CHECK_INSTANCE_TYPE((o), G_TYPE_TLS_FILE_DATABASE)
typedef struct _GTlsFileDatabase GTlsFileDatabase;
_GLIB_EXTERN GType g_tls_file_database_get_type(void);
_GLIB_EXTERN GTlsDatabase *g_tls_file_database_new(const gchar *anchors, GError **error);
typedef struct _GTlsInteraction GTlsInteraction;
typedef struct _GTlsInteractionClass GTlsInteractionClass;
struct _GTlsInteraction {
	GObject parent_instance;
	gpointer priv;
};
struct _GTlsInteractionClass {
	GObjectClass parent_class;
	GTlsInteractionResult (*ask_password)(GTlsInteraction *interaction, GTlsPassword *password,
					       GCancellable *cancellable, GError **error);
	void (*ask_password_async)(GTlsInteraction *interaction, GTlsPassword *password,
				   GCancellable *cancellable, GAsyncReadyCallback callback,
				   gpointer user_data);
	GTlsInteractionResult (*ask_password_finish)(GTlsInteraction *interaction,
						      GAsyncResult *result, GError **error);
	GTlsInteractionResult (*request_certificate)(GTlsInteraction *interaction,
						      GTlsConnection *connection,
						      GTlsCertificateRequestFlags flags,
						      GCancellable *cancellable,
						      GError **error);
	void (*request_certificate_async)(GTlsInteraction *interaction,
					  GTlsConnection *connection,
					  GTlsCertificateRequestFlags flags,
					  GCancellable *cancellable,
					  GAsyncReadyCallback callback, gpointer user_data);
	GTlsInteractionResult (*request_certificate_finish)(GTlsInteraction *interaction,
							     GAsyncResult *result,
							     GError **error);
	gpointer padding[21];
};
#define G_TYPE_TLS_INTERACTION (g_tls_interaction_get_type())
#define G_TLS_INTERACTION(o) (G_TYPE_CHECK_INSTANCE_CAST((o), G_TYPE_TLS_INTERACTION, GTlsInteraction))
#define G_TLS_INTERACTION_CLASS(k) (G_TYPE_CHECK_CLASS_CAST((k), G_TYPE_TLS_INTERACTION, GTlsInteractionClass))
#define G_IS_TLS_INTERACTION(o) G_TYPE_CHECK_INSTANCE_TYPE((o), G_TYPE_TLS_INTERACTION)
#define G_TLS_INTERACTION_GET_CLASS(o) (G_TYPE_INSTANCE_GET_CLASS((o), G_TYPE_TLS_INTERACTION, GTlsInteractionClass))
_GLIB_EXTERN GType g_tls_interaction_get_type(void);
_GLIB_EXTERN GTlsInteractionResult g_tls_interaction_invoke_ask_password(
	GTlsInteraction *interaction, GTlsPassword *password, GCancellable *cancellable,
	GError **error);
_GLIB_EXTERN GTlsInteractionResult g_tls_interaction_ask_password(
	GTlsInteraction *interaction, GTlsPassword *password, GCancellable *cancellable,
	GError **error);
_GLIB_EXTERN void g_tls_interaction_ask_password_async(GTlsInteraction *interaction,
						       GTlsPassword *password,
						       GCancellable *cancellable,
						       GAsyncReadyCallback callback,
						       gpointer user_data);
_GLIB_EXTERN GTlsInteractionResult g_tls_interaction_ask_password_finish(
	GTlsInteraction *interaction, GAsyncResult *result, GError **error);
_GLIB_EXTERN GTlsInteractionResult g_tls_interaction_invoke_request_certificate(
	GTlsInteraction *interaction, GTlsConnection *connection,
	GTlsCertificateRequestFlags flags, GCancellable *cancellable, GError **error);
_GLIB_EXTERN GTlsInteractionResult g_tls_interaction_request_certificate(
	GTlsInteraction *interaction, GTlsConnection *connection,
	GTlsCertificateRequestFlags flags, GCancellable *cancellable, GError **error);
_GLIB_EXTERN void g_tls_interaction_request_certificate_async(GTlsInteraction *interaction,
							      GTlsConnection *connection,
							      GTlsCertificateRequestFlags flags,
							      GCancellable *cancellable,
							      GAsyncReadyCallback callback,
							      gpointer user_data);
_GLIB_EXTERN GTlsInteractionResult g_tls_interaction_request_certificate_finish(
	GTlsInteraction *interaction, GAsyncResult *result, GError **error);


/* ------------------------------------------------------------------ */
/* Data streams (GDataInputStream / GDataOutputStream)                  */
/* ------------------------------------------------------------------ */
typedef enum {
	G_DATA_STREAM_BYTE_ORDER_BIG_ENDIAN,
	G_DATA_STREAM_BYTE_ORDER_LITTLE_ENDIAN,
	G_DATA_STREAM_BYTE_ORDER_HOST_ENDIAN
} GDataStreamByteOrder;

typedef enum {
	G_DATA_STREAM_NEWLINE_TYPE_LF,
	G_DATA_STREAM_NEWLINE_TYPE_CR,
	G_DATA_STREAM_NEWLINE_TYPE_CR_LF,
	G_DATA_STREAM_NEWLINE_TYPE_ANY
} GDataStreamNewlineType;

_GLIB_EXTERN GType g_data_stream_byte_order_get_type(void);
_GLIB_EXTERN GType g_data_stream_newline_type_get_type(void);
#define G_TYPE_DATA_STREAM_BYTE_ORDER (g_data_stream_byte_order_get_type())
#define G_TYPE_DATA_STREAM_NEWLINE_TYPE (g_data_stream_newline_type_get_type())

typedef struct _GDataInputStream GDataInputStream;
typedef struct _GDataInputStreamClass GDataInputStreamClass;
struct _GDataInputStream {
	GFilterInputStream parent_instance;
	gpointer priv;
};
struct _GDataInputStreamClass {
	GFilterInputStreamClass parent_class;
	void (*_g_reserved1)(void);
	void (*_g_reserved2)(void);
	void (*_g_reserved3)(void);
	void (*_g_reserved4)(void);
	void (*_g_reserved5)(void);
};
#define G_TYPE_DATA_INPUT_STREAM (g_data_input_stream_get_type())
#define G_DATA_INPUT_STREAM(o) (G_TYPE_CHECK_INSTANCE_CAST((o), G_TYPE_DATA_INPUT_STREAM, GDataInputStream))
#define G_DATA_INPUT_STREAM_CLASS(k) (G_TYPE_CHECK_CLASS_CAST((k), G_TYPE_DATA_INPUT_STREAM, GDataInputStreamClass))
#define G_IS_DATA_INPUT_STREAM(o) (G_TYPE_CHECK_INSTANCE_TYPE((o), G_TYPE_DATA_INPUT_STREAM))
#define G_IS_DATA_INPUT_STREAM_CLASS(k) (G_TYPE_CHECK_CLASS_TYPE((k), G_TYPE_DATA_INPUT_STREAM))
#define G_DATA_INPUT_STREAM_GET_CLASS(o) (G_TYPE_INSTANCE_GET_CLASS((o), G_TYPE_DATA_INPUT_STREAM, GDataInputStreamClass))
_GLIB_EXTERN GType g_data_input_stream_get_type(void);
_GLIB_EXTERN GDataInputStream *g_data_input_stream_new(GInputStream *base_stream);
_GLIB_EXTERN void g_data_input_stream_set_byte_order(GDataInputStream *stream, GDataStreamByteOrder order);
_GLIB_EXTERN GDataStreamByteOrder g_data_input_stream_get_byte_order(GDataInputStream *stream);
_GLIB_EXTERN void g_data_input_stream_set_newline_type(GDataInputStream *stream, GDataStreamNewlineType type);
_GLIB_EXTERN GDataStreamNewlineType g_data_input_stream_get_newline_type(GDataInputStream *stream);
_GLIB_EXTERN guchar g_data_input_stream_read_byte(GDataInputStream *stream, GCancellable *cancellable, GError **error);
_GLIB_EXTERN gint16 g_data_input_stream_read_int16(GDataInputStream *stream, GCancellable *cancellable, GError **error);
_GLIB_EXTERN guint16 g_data_input_stream_read_uint16(GDataInputStream *stream, GCancellable *cancellable, GError **error);
_GLIB_EXTERN gint32 g_data_input_stream_read_int32(GDataInputStream *stream, GCancellable *cancellable, GError **error);
_GLIB_EXTERN guint32 g_data_input_stream_read_uint32(GDataInputStream *stream, GCancellable *cancellable, GError **error);
_GLIB_EXTERN gint64 g_data_input_stream_read_int64(GDataInputStream *stream, GCancellable *cancellable, GError **error);
_GLIB_EXTERN guint64 g_data_input_stream_read_uint64(GDataInputStream *stream, GCancellable *cancellable, GError **error);
_GLIB_EXTERN char *g_data_input_stream_read_line(GDataInputStream *stream, gsize *length, GCancellable *cancellable, GError **error);
_GLIB_EXTERN char *g_data_input_stream_read_line_utf8(GDataInputStream *stream, gsize *length, GCancellable *cancellable, GError **error);
_GLIB_EXTERN void g_data_input_stream_read_line_async(GDataInputStream *stream, gint io_priority, GCancellable *cancellable, GAsyncReadyCallback callback, gpointer user_data);
_GLIB_EXTERN char *g_data_input_stream_read_line_finish(GDataInputStream *stream, GAsyncResult *result, gsize *length, GError **error);
_GLIB_EXTERN char *g_data_input_stream_read_line_finish_utf8(GDataInputStream *stream, GAsyncResult *result, gsize *length, GError **error);
_GLIB_EXTERN char *g_data_input_stream_read_until(GDataInputStream *stream, const gchar *stop_chars, gsize *length, GCancellable *cancellable, GError **error);
_GLIB_EXTERN char *g_data_input_stream_read_until_utf8(GDataInputStream *stream, const gchar *stop_chars, gsize *length, GCancellable *cancellable, GError **error);
_GLIB_EXTERN void g_data_input_stream_read_until_async(GDataInputStream *stream, const gchar *stop_chars, gint io_priority, GCancellable *cancellable, GAsyncReadyCallback callback, gpointer user_data);
_GLIB_EXTERN char *g_data_input_stream_read_until_finish(GDataInputStream *stream, GAsyncResult *result, gsize *length, GError **error);

typedef struct _GDataOutputStream GDataOutputStream;
typedef struct _GDataOutputStreamClass GDataOutputStreamClass;
struct _GDataOutputStream {
	GFilterOutputStream parent_instance;
	gpointer priv;
};
struct _GDataOutputStreamClass {
	GFilterOutputStreamClass parent_class;
	void (*_g_reserved1)(void);
	void (*_g_reserved2)(void);
	void (*_g_reserved3)(void);
	void (*_g_reserved4)(void);
	void (*_g_reserved5)(void);
};
#define G_TYPE_DATA_OUTPUT_STREAM (g_data_output_stream_get_type())
#define G_DATA_OUTPUT_STREAM(o) (G_TYPE_CHECK_INSTANCE_CAST((o), G_TYPE_DATA_OUTPUT_STREAM, GDataOutputStream))
#define G_DATA_OUTPUT_STREAM_CLASS(k) (G_TYPE_CHECK_CLASS_CAST((k), G_TYPE_DATA_OUTPUT_STREAM, GDataOutputStreamClass))
#define G_IS_DATA_OUTPUT_STREAM(o) (G_TYPE_CHECK_INSTANCE_TYPE((o), G_TYPE_DATA_OUTPUT_STREAM))
#define G_IS_DATA_OUTPUT_STREAM_CLASS(k) (G_TYPE_CHECK_CLASS_TYPE((k), G_TYPE_DATA_OUTPUT_STREAM))
#define G_DATA_OUTPUT_STREAM_GET_CLASS(o) (G_TYPE_INSTANCE_GET_CLASS((o), G_TYPE_DATA_OUTPUT_STREAM, GDataOutputStreamClass))
_GLIB_EXTERN GType g_data_output_stream_get_type(void);
_GLIB_EXTERN GDataOutputStream *g_data_output_stream_new(GOutputStream *base_stream);
_GLIB_EXTERN void g_data_output_stream_set_byte_order(GDataOutputStream *stream, GDataStreamByteOrder order);
_GLIB_EXTERN GDataStreamByteOrder g_data_output_stream_get_byte_order(GDataOutputStream *stream);
_GLIB_EXTERN gboolean g_data_output_stream_put_byte(GDataOutputStream *stream, guchar data, GCancellable *cancellable, GError **error);
_GLIB_EXTERN gboolean g_data_output_stream_put_int16(GDataOutputStream *stream, gint16 data, GCancellable *cancellable, GError **error);
_GLIB_EXTERN gboolean g_data_output_stream_put_uint16(GDataOutputStream *stream, guint16 data, GCancellable *cancellable, GError **error);
_GLIB_EXTERN gboolean g_data_output_stream_put_int32(GDataOutputStream *stream, gint32 data, GCancellable *cancellable, GError **error);
_GLIB_EXTERN gboolean g_data_output_stream_put_uint32(GDataOutputStream *stream, guint32 data, GCancellable *cancellable, GError **error);
_GLIB_EXTERN gboolean g_data_output_stream_put_int64(GDataOutputStream *stream, gint64 data, GCancellable *cancellable, GError **error);
_GLIB_EXTERN gboolean g_data_output_stream_put_uint64(GDataOutputStream *stream, guint64 data, GCancellable *cancellable, GError **error);
_GLIB_EXTERN gboolean g_data_output_stream_put_string(GDataOutputStream *stream, const char *str, GCancellable *cancellable, GError **error);

/* ------------------------------------------------------------------ */
/* GAsyncInitable                                                       */
/* ------------------------------------------------------------------ */
typedef struct _GAsyncInitable GAsyncInitable;
typedef struct _GAsyncInitableIface GAsyncInitableIface;
struct _GAsyncInitableIface {
	GTypeInterface g_iface;
	void (*init_async)(GAsyncInitable *initable, int io_priority, GCancellable *cancellable, GAsyncReadyCallback callback, gpointer user_data);
	gboolean (*init_finish)(GAsyncInitable *initable, GAsyncResult *res, GError **error);
};
#define G_TYPE_ASYNC_INITABLE (g_async_initable_get_type())
#define G_ASYNC_INITABLE(obj) (G_TYPE_CHECK_INSTANCE_CAST((obj), G_TYPE_ASYNC_INITABLE, GAsyncInitable))
#define G_IS_ASYNC_INITABLE(obj) (G_TYPE_CHECK_INSTANCE_TYPE((obj), G_TYPE_ASYNC_INITABLE))
#define G_ASYNC_INITABLE_GET_IFACE(obj) (G_TYPE_INSTANCE_GET_INTERFACE((obj), G_TYPE_ASYNC_INITABLE, GAsyncInitableIface))
#define G_TYPE_IS_ASYNC_INITABLE(type) g_type_is_a((type), G_TYPE_ASYNC_INITABLE)
_GLIB_EXTERN GType g_async_initable_get_type(void);
_GLIB_EXTERN void g_async_initable_init_async(GAsyncInitable *initable, int io_priority, GCancellable *cancellable, GAsyncReadyCallback callback, gpointer user_data);
_GLIB_EXTERN gboolean g_async_initable_init_finish(GAsyncInitable *initable, GAsyncResult *res, GError **error);
_GLIB_EXTERN void g_async_initable_new_async(GType object_type, int io_priority, GCancellable *cancellable, GAsyncReadyCallback callback, gpointer user_data, const gchar *first_property_name, ...);
_GLIB_EXTERN void g_async_initable_new_valist_async(GType object_type, const gchar *first_property_name, va_list var_args, int io_priority, GCancellable *cancellable, GAsyncReadyCallback callback, gpointer user_data);
_GLIB_EXTERN GObject *g_async_initable_new_finish(GAsyncInitable *initable, GAsyncResult *res, GError **error);

/* ------------------------------------------------------------------ */
/* Credentials and Unix socket messages                                 */
/* ------------------------------------------------------------------ */
typedef enum {
	G_CREDENTIALS_TYPE_INVALID,
	G_CREDENTIALS_TYPE_LINUX_UCRED,
	G_CREDENTIALS_TYPE_FREEBSD_CMSGCRED,
	G_CREDENTIALS_TYPE_OPENBSD_SOCKPEERCRED,
	G_CREDENTIALS_TYPE_SOLARIS_UCRED,
	G_CREDENTIALS_TYPE_NETBSD_UNPCBID,
	G_CREDENTIALS_TYPE_APPLE_XUCRED,
	G_CREDENTIALS_TYPE_WIN32_PID
} GCredentialsType;
_GLIB_EXTERN GType g_credentials_type_get_type(void);
#define G_TYPE_CREDENTIALS_TYPE (g_credentials_type_get_type())
typedef struct _GCredentials GCredentials;
typedef struct _GCredentialsClass GCredentialsClass;
struct _GCredentials { GObject parent_instance; gpointer priv; };
struct _GCredentialsClass { GObjectClass parent_class; };
#define G_TYPE_CREDENTIALS (g_credentials_get_type())
#define G_CREDENTIALS(o) (G_TYPE_CHECK_INSTANCE_CAST((o), G_TYPE_CREDENTIALS, GCredentials))
#define G_CREDENTIALS_CLASS(k) (G_TYPE_CHECK_CLASS_CAST((k), G_TYPE_CREDENTIALS, GCredentialsClass))
#define G_IS_CREDENTIALS(o) (G_TYPE_CHECK_INSTANCE_TYPE((o), G_TYPE_CREDENTIALS))
#define G_IS_CREDENTIALS_CLASS(k) (G_TYPE_CHECK_CLASS_TYPE((k), G_TYPE_CREDENTIALS))
#define G_CREDENTIALS_GET_CLASS(o) (G_TYPE_INSTANCE_GET_CLASS((o), G_TYPE_CREDENTIALS, GCredentialsClass))
_GLIB_EXTERN GType g_credentials_get_type(void);
_GLIB_EXTERN GCredentials *g_credentials_new(void);
_GLIB_EXTERN gchar *g_credentials_to_string(GCredentials *credentials);
_GLIB_EXTERN gpointer g_credentials_get_native(GCredentials *credentials, GCredentialsType native_type);
_GLIB_EXTERN void g_credentials_set_native(GCredentials *credentials, GCredentialsType native_type, gpointer native);
_GLIB_EXTERN gboolean g_credentials_is_same_user(GCredentials *credentials, GCredentials *other_credentials, GError **error);
_GLIB_EXTERN pid_t g_credentials_get_unix_pid(GCredentials *credentials, GError **error);
_GLIB_EXTERN uid_t g_credentials_get_unix_user(GCredentials *credentials, GError **error);
_GLIB_EXTERN gid_t g_credentials_get_unix_group(GCredentials *credentials, GError **error);
_GLIB_EXTERN gboolean g_credentials_set_unix_user(GCredentials *credentials, uid_t uid, GError **error);

typedef struct _GSocketControlMessage GSocketControlMessage;
typedef struct _GSocketControlMessageClass GSocketControlMessageClass;
struct _GSocketControlMessageClass {
	GObjectClass parent_class;
	gsize (*get_size)(GSocketControlMessage *message);
	int (*get_level)(GSocketControlMessage *message);
	int (*get_type)(GSocketControlMessage *message);
	void (*serialize)(GSocketControlMessage *message, gpointer data);
	GSocketControlMessage *(*deserialize)(int level, int type, gsize size, gpointer data);
};
struct _GSocketControlMessage { GObject parent_instance; };
#define G_TYPE_SOCKET_CONTROL_MESSAGE (g_socket_control_message_get_type())
#define G_SOCKET_CONTROL_MESSAGE(o) (G_TYPE_CHECK_INSTANCE_CAST((o), G_TYPE_SOCKET_CONTROL_MESSAGE, GSocketControlMessage))
#define G_SOCKET_CONTROL_MESSAGE_CLASS(k) (G_TYPE_CHECK_CLASS_CAST((k), G_TYPE_SOCKET_CONTROL_MESSAGE, GSocketControlMessageClass))
#define G_IS_SOCKET_CONTROL_MESSAGE(o) (G_TYPE_CHECK_INSTANCE_TYPE((o), G_TYPE_SOCKET_CONTROL_MESSAGE))
#define G_IS_SOCKET_CONTROL_MESSAGE_CLASS(k) (G_TYPE_CHECK_CLASS_TYPE((k), G_TYPE_SOCKET_CONTROL_MESSAGE))
#define G_SOCKET_CONTROL_MESSAGE_GET_CLASS(o) (G_TYPE_INSTANCE_GET_CLASS((o), G_TYPE_SOCKET_CONTROL_MESSAGE, GSocketControlMessageClass))
_GLIB_EXTERN GType g_socket_control_message_get_type(void);
_GLIB_EXTERN gsize g_socket_control_message_get_size(GSocketControlMessage *message);
_GLIB_EXTERN int g_socket_control_message_get_level(GSocketControlMessage *message);
_GLIB_EXTERN int g_socket_control_message_get_msg_type(GSocketControlMessage *message);
_GLIB_EXTERN void g_socket_control_message_serialize(GSocketControlMessage *message, gpointer data);
_GLIB_EXTERN GSocketControlMessage *g_socket_control_message_deserialize(int level, int type, gsize size, gpointer data);

typedef struct _GInputMessage {
	GSocketAddress *address;
	GInputVector *vectors;
	guint num_vectors;
	gsize bytes_received;
	GSocketControlMessage **control_messages;
	guint num_control_messages;
	gint flags;
} GInputMessage;
typedef struct _GOutputMessage {
	GSocketAddress *address;
	GOutputVector *vectors;
	guint num_vectors;
	guint bytes_sent;
	GSocketControlMessage **control_messages;
	guint num_control_messages;
} GOutputMessage;

_GLIB_EXTERN gssize g_socket_send_message(GSocket *socket, GSocketAddress *address, GOutputVector *vectors, gint num_vectors, GSocketControlMessage **messages, gint num_messages, gint flags, GCancellable *cancellable, GError **error);
_GLIB_EXTERN gssize g_socket_receive_message(GSocket *socket, GSocketAddress **address, GInputVector *vectors, gint num_vectors, GSocketControlMessage ***messages, gint *num_messages, gint *flags, GCancellable *cancellable, GError **error);
_GLIB_EXTERN GCredentials *g_socket_get_credentials(GSocket *socket, GError **error);

/* GUnixFDList */
typedef struct _GUnixFDList GUnixFDList;
typedef struct _GUnixFDListClass GUnixFDListClass;
struct _GUnixFDList { GObject parent_instance; gpointer priv; };
struct _GUnixFDListClass { GObjectClass parent_class; };
#define G_TYPE_UNIX_FD_LIST (g_unix_fd_list_get_type())
#define G_UNIX_FD_LIST(o) (G_TYPE_CHECK_INSTANCE_CAST((o), G_TYPE_UNIX_FD_LIST, GUnixFDList))
#define G_IS_UNIX_FD_LIST(o) (G_TYPE_CHECK_INSTANCE_TYPE((o), G_TYPE_UNIX_FD_LIST))
_GLIB_EXTERN GType g_unix_fd_list_get_type(void);
_GLIB_EXTERN GUnixFDList *g_unix_fd_list_new(void);
_GLIB_EXTERN GUnixFDList *g_unix_fd_list_new_from_array(const gint *fds, gint n_fds);
_GLIB_EXTERN gint *g_unix_fd_list_steal_fds(GUnixFDList *list, gint *length);
_GLIB_EXTERN const gint *g_unix_fd_list_peek_fds(GUnixFDList *list, gint *length);
_GLIB_EXTERN gint g_unix_fd_list_append(GUnixFDList *list, gint fd, GError **error);
_GLIB_EXTERN gsize g_unix_fd_list_append_take(GUnixFDList *list, gint fd);
_GLIB_EXTERN gint g_unix_fd_list_get(GUnixFDList *list, gint index_, GError **error);
_GLIB_EXTERN gint g_unix_fd_list_peek(GUnixFDList *list, gsize index_);
_GLIB_EXTERN gint g_unix_fd_list_lookup(GUnixFDList *list, gsize index_);
_GLIB_EXTERN gint g_unix_fd_list_get_length(GUnixFDList *list);

/* GUnixFDMessage */
typedef struct _GUnixFDMessage GUnixFDMessage;
typedef struct _GUnixFDMessageClass GUnixFDMessageClass;
struct _GUnixFDMessage { GSocketControlMessage parent_instance; gpointer priv; };
struct _GUnixFDMessageClass { GSocketControlMessageClass parent_class; };
#define G_TYPE_UNIX_FD_MESSAGE (g_unix_fd_message_get_type())
#define G_UNIX_FD_MESSAGE(o) (G_TYPE_CHECK_INSTANCE_CAST((o), G_TYPE_UNIX_FD_MESSAGE, GUnixFDMessage))
#define G_IS_UNIX_FD_MESSAGE(o) (G_TYPE_CHECK_INSTANCE_TYPE((o), G_TYPE_UNIX_FD_MESSAGE))
_GLIB_EXTERN GType g_unix_fd_message_get_type(void);
_GLIB_EXTERN GSocketControlMessage *g_unix_fd_message_new(void);
_GLIB_EXTERN GSocketControlMessage *g_unix_fd_message_new_with_fd_list(GUnixFDList *fd_list);
_GLIB_EXTERN GUnixFDList *g_unix_fd_message_get_fd_list(GUnixFDMessage *message);
_GLIB_EXTERN gint *g_unix_fd_message_steal_fds(GUnixFDMessage *message, gint *length);
_GLIB_EXTERN gboolean g_unix_fd_message_append_fd(GUnixFDMessage *message, gint fd, GError **error);

/* GUnixCredentialsMessage */
typedef struct _GUnixCredentialsMessage GUnixCredentialsMessage;
typedef struct _GUnixCredentialsMessageClass GUnixCredentialsMessageClass;
struct _GUnixCredentialsMessage { GSocketControlMessage parent_instance; gpointer priv; };
struct _GUnixCredentialsMessageClass { GSocketControlMessageClass parent_class; };
#define G_TYPE_UNIX_CREDENTIALS_MESSAGE (g_unix_credentials_message_get_type())
#define G_UNIX_CREDENTIALS_MESSAGE(o) (G_TYPE_CHECK_INSTANCE_CAST((o), G_TYPE_UNIX_CREDENTIALS_MESSAGE, GUnixCredentialsMessage))
#define G_IS_UNIX_CREDENTIALS_MESSAGE(o) (G_TYPE_CHECK_INSTANCE_TYPE((o), G_TYPE_UNIX_CREDENTIALS_MESSAGE))
_GLIB_EXTERN GType g_unix_credentials_message_get_type(void);
_GLIB_EXTERN GSocketControlMessage *g_unix_credentials_message_new(void);
_GLIB_EXTERN GSocketControlMessage *g_unix_credentials_message_new_with_credentials(GCredentials *credentials);
_GLIB_EXTERN GCredentials *g_unix_credentials_message_get_credentials(GUnixCredentialsMessage *message);
_GLIB_EXTERN gboolean g_unix_credentials_message_is_supported(void);

/* GUnixConnection */
typedef struct _GUnixConnection GUnixConnection;
typedef struct _GUnixConnectionClass GUnixConnectionClass;
struct _GUnixConnection { GSocketConnection parent_instance; };
struct _GUnixConnectionClass { GSocketConnectionClass parent_class; };
#define G_TYPE_UNIX_CONNECTION (g_unix_connection_get_type())
#define G_UNIX_CONNECTION(o) (G_TYPE_CHECK_INSTANCE_CAST((o), G_TYPE_UNIX_CONNECTION, GUnixConnection))
#define G_UNIX_CONNECTION_CLASS(k) (G_TYPE_CHECK_CLASS_CAST((k), G_TYPE_UNIX_CONNECTION, GUnixConnectionClass))
#define G_IS_UNIX_CONNECTION(o) (G_TYPE_CHECK_INSTANCE_TYPE((o), G_TYPE_UNIX_CONNECTION))
#define G_IS_UNIX_CONNECTION_CLASS(k) (G_TYPE_CHECK_CLASS_TYPE((k), G_TYPE_UNIX_CONNECTION))
#define G_UNIX_CONNECTION_GET_CLASS(o) (G_TYPE_INSTANCE_GET_CLASS((o), G_TYPE_UNIX_CONNECTION, GUnixConnectionClass))
_GLIB_EXTERN GType g_unix_connection_get_type(void);
_GLIB_EXTERN gboolean g_unix_connection_send_credentials(GUnixConnection *connection, GCancellable *cancellable, GError **error);
_GLIB_EXTERN GCredentials *g_unix_connection_receive_credentials(GUnixConnection *connection, GCancellable *cancellable, GError **error);
_GLIB_EXTERN gboolean g_unix_connection_send_fd(GUnixConnection *connection, gint fd, GCancellable *cancellable, GError **error);
_GLIB_EXTERN gint g_unix_connection_receive_fd(GUnixConnection *connection, GCancellable *cancellable, GError **error);
_GLIB_EXTERN void g_unix_connection_send_credentials_async(GUnixConnection *connection, GCancellable *cancellable, GAsyncReadyCallback callback, gpointer user_data);
_GLIB_EXTERN gboolean g_unix_connection_send_credentials_finish(GUnixConnection *connection, GAsyncResult *result, GError **error);
_GLIB_EXTERN void g_unix_connection_receive_credentials_async(GUnixConnection *connection, GCancellable *cancellable, GAsyncReadyCallback callback, gpointer user_data);
_GLIB_EXTERN GCredentials *g_unix_connection_receive_credentials_finish(GUnixConnection *connection, GAsyncResult *result, GError **error);

/* Autoptr helpers for added types. */
G_DEFINE_AUTOPTR_CLEANUP_FUNC(GIOStream, g_object_unref)
G_DEFINE_AUTOPTR_CLEANUP_FUNC(GFilterInputStream, g_object_unref)
G_DEFINE_AUTOPTR_CLEANUP_FUNC(GFilterOutputStream, g_object_unref)
G_DEFINE_AUTOPTR_CLEANUP_FUNC(GConverterInputStream, g_object_unref)
G_DEFINE_AUTOPTR_CLEANUP_FUNC(GConverterOutputStream, g_object_unref)
G_DEFINE_AUTOPTR_CLEANUP_FUNC(GZlibCompressor, g_object_unref)
G_DEFINE_AUTOPTR_CLEANUP_FUNC(GZlibDecompressor, g_object_unref)
G_DEFINE_AUTOPTR_CLEANUP_FUNC(GSocketConnectable, g_object_unref)
G_DEFINE_AUTOPTR_CLEANUP_FUNC(GSocketAddressEnumerator, g_object_unref)
G_DEFINE_AUTOPTR_CLEANUP_FUNC(GNetworkAddress, g_object_unref)
G_DEFINE_AUTOPTR_CLEANUP_FUNC(GNetworkService, g_object_unref)
G_DEFINE_AUTOPTR_CLEANUP_FUNC(GResolver, g_object_unref)
G_DEFINE_AUTOPTR_CLEANUP_FUNC(GProxyResolver, g_object_unref)
G_DEFINE_AUTOPTR_CLEANUP_FUNC(GProxy, g_object_unref)
G_DEFINE_AUTOPTR_CLEANUP_FUNC(GProxyAddress, g_object_unref)
G_DEFINE_AUTOPTR_CLEANUP_FUNC(GTlsCertificate, g_object_unref)
G_DEFINE_AUTOPTR_CLEANUP_FUNC(GTlsDatabase, g_object_unref)
G_DEFINE_AUTOPTR_CLEANUP_FUNC(GTlsConnection, g_object_unref)
G_DEFINE_AUTOPTR_CLEANUP_FUNC(GTlsInteraction, g_object_unref)
G_DEFINE_AUTOPTR_CLEANUP_FUNC(GTlsPassword, g_object_unref)
G_DEFINE_AUTOPTR_CLEANUP_FUNC(GDataInputStream, g_object_unref)
G_DEFINE_AUTOPTR_CLEANUP_FUNC(GTask, g_object_unref)
G_DEFINE_AUTOPTR_CLEANUP_FUNC(GDataOutputStream, g_object_unref)
G_DEFINE_AUTOPTR_CLEANUP_FUNC(GCredentials, g_object_unref)
G_DEFINE_AUTOPTR_CLEANUP_FUNC(GUnixFDList, g_object_unref)
G_DEFINE_AUTOPTR_CLEANUP_FUNC(GSocketControlMessage, g_object_unref)
G_DEFINE_AUTOPTR_CLEANUP_FUNC(GUnixFDMessage, g_object_unref)
G_DEFINE_AUTOPTR_CLEANUP_FUNC(GUnixCredentialsMessage, g_object_unref)

/* Minimal mount-operation / launch-context base types for GTK. */
typedef struct _GMountOperation GMountOperation;
typedef struct _GMountOperationClass GMountOperationClass;
#define G_TYPE_MOUNT_OPERATION (g_mount_operation_get_type())
_GLIB_EXTERN GType g_mount_operation_get_type(void);
_GLIB_EXTERN GMountOperation *g_mount_operation_new(void);
struct _GMountOperation { GObject parent_instance; };
struct _GMountOperationClass { GObjectClass parent_class; };
G_DEFINE_AUTOPTR_CLEANUP_FUNC(GMountOperation, g_object_unref)

typedef struct _GAppLaunchContext GAppLaunchContext;
typedef struct _GAppLaunchContextClass GAppLaunchContextClass;
#define G_TYPE_APP_LAUNCH_CONTEXT (g_app_launch_context_get_type())
_GLIB_EXTERN GType g_app_launch_context_get_type(void);
_GLIB_EXTERN GAppLaunchContext *g_app_launch_context_new(void);
struct _GAppLaunchContext { GObject parent_instance; };
struct _GAppLaunchContextClass { GObjectClass parent_class; };
G_DEFINE_AUTOPTR_CLEANUP_FUNC(GAppLaunchContext, g_object_unref)


/* ------------------------------------------------------------------ */
/* Additional upstream GIO APIs used by libdex / GNOME stack clients   */
/* ------------------------------------------------------------------ */
typedef void (*GFileProgressCallback)(goffset current_num_bytes, goffset total_num_bytes,
                                      gpointer user_data);
typedef gboolean (*GFileReadMoreCallback)(const char *file_contents, goffset file_size,
                                          gpointer callback_data);

/* GSrvTarget minimal representation (SRV lookups are unsupported in DTK). */
typedef struct _GSrvTarget GSrvTarget;
struct _GSrvTarget {
	gchar *hostname;
	guint16 port;
	guint16 priority;
	guint16 weight;
};
_GLIB_EXTERN GSrvTarget *g_srv_target_copy(GSrvTarget *target);
_GLIB_EXTERN void g_srv_target_free(GSrvTarget *target);

_GLIB_EXTERN GType g_file_type_get_type(void);
#define G_TYPE_FILE_TYPE (g_file_type_get_type())

/* GFile async/file-stream additions */
_GLIB_EXTERN void g_file_new_tmp_dir_async(const char *tmpl, int io_priority,
                                           GCancellable *cancellable,
                                           GAsyncReadyCallback callback, gpointer user_data);
_GLIB_EXTERN GFile *g_file_new_tmp_dir_finish(GAsyncResult *result, GError **error);
_GLIB_EXTERN GFileInfo *g_file_query_filesystem_info(GFile *file, const char *attributes,
                                                     GCancellable *cancellable, GError **error);
_GLIB_EXTERN void g_file_query_filesystem_info_async(GFile *file, const char *attributes,
                                                     int io_priority, GCancellable *cancellable,
                                                     GAsyncReadyCallback callback,
                                                     gpointer user_data);
_GLIB_EXTERN GFileInfo *g_file_query_filesystem_info_finish(GFile *file, GAsyncResult *res,
                                                            GError **error);
typedef struct _GMount GMount;
typedef struct _GMountClass GMountClass;
struct _GMount { GObject parent_instance; };
struct _GMountClass { GObjectClass parent_class; };
#define G_TYPE_MOUNT (g_mount_get_type())
#define G_MOUNT(o) (G_TYPE_CHECK_INSTANCE_CAST((o), G_TYPE_MOUNT, GMount))
#define G_IS_MOUNT(o) G_TYPE_CHECK_INSTANCE_TYPE((o), G_TYPE_MOUNT)
_GLIB_EXTERN GType g_mount_get_type(void);
_GLIB_EXTERN GMount *g_file_find_enclosing_mount(GFile *file, GCancellable *cancellable,
                                                 GError **error);
_GLIB_EXTERN void g_file_find_enclosing_mount_async(GFile *file, int io_priority,
                                                    GCancellable *cancellable,
                                                    GAsyncReadyCallback callback,
                                                    gpointer user_data);
_GLIB_EXTERN GMount *g_file_find_enclosing_mount_finish(GFile *file, GAsyncResult *res,
                                                        GError **error);
_GLIB_EXTERN GFile *g_file_set_display_name(GFile *file, const char *display_name,
                                            GCancellable *cancellable, GError **error);
_GLIB_EXTERN void g_file_set_display_name_async(GFile *file, const char *display_name,
                                                int io_priority, GCancellable *cancellable,
                                                GAsyncReadyCallback callback, gpointer user_data);
_GLIB_EXTERN GFile *g_file_set_display_name_finish(GFile *file, GAsyncResult *res,
                                                   GError **error);
_GLIB_EXTERN gboolean g_file_trash(GFile *file, GCancellable *cancellable, GError **error);
_GLIB_EXTERN void g_file_trash_async(GFile *file, int io_priority, GCancellable *cancellable,
                                     GAsyncReadyCallback callback, gpointer user_data);
_GLIB_EXTERN gboolean g_file_trash_finish(GFile *file, GAsyncResult *result, GError **error);
_GLIB_EXTERN gboolean g_file_make_symbolic_link(GFile *file, const char *symlink_value,
                                                GCancellable *cancellable, GError **error);
_GLIB_EXTERN void g_file_make_symbolic_link_async(GFile *file, const char *symlink_value,
                                                  int io_priority, GCancellable *cancellable,
                                                  GAsyncReadyCallback callback, gpointer user_data);
_GLIB_EXTERN gboolean g_file_make_symbolic_link_finish(GFile *file, GAsyncResult *result,
                                                       GError **error);
_GLIB_EXTERN gboolean g_file_set_attributes(GFile *file, GFileInfo *info,
                                            GFileQueryInfoFlags flags, GCancellable *cancellable,
                                            GError **error);
_GLIB_EXTERN void g_file_set_attributes_async(GFile *file, GFileInfo *info,
                                              GFileQueryInfoFlags flags, int io_priority,
                                              GCancellable *cancellable,
                                              GAsyncReadyCallback callback, gpointer user_data);
_GLIB_EXTERN gboolean g_file_set_attributes_finish(GFile *file, GAsyncResult *result,
                                                   GFileInfo **info, GError **error);
_GLIB_EXTERN void g_file_load_partial_contents_async(GFile *file, GCancellable *cancellable,
                                                     GFileReadMoreCallback read_more_callback,
                                                     GAsyncReadyCallback callback,
                                                     gpointer user_data);
_GLIB_EXTERN gboolean g_file_load_partial_contents_finish(GFile *file, GAsyncResult *res,
                                                          char **contents, gsize *length,
                                                          char **etag_out, GError **error);
_GLIB_EXTERN void g_file_load_bytes_async(GFile *file, GCancellable *cancellable,
                                          GAsyncReadyCallback callback, gpointer user_data);
_GLIB_EXTERN GBytes *g_file_load_bytes_finish(GFile *file, GAsyncResult *res,
                                              gchar **etag_out, GError **error);

typedef struct _GFileIOStream GFileIOStream;
typedef struct _GFileIOStreamClass GFileIOStreamClass;
struct _GFileIOStream {
	GIOStream parent_instance;
	gpointer priv;
};
struct _GFileIOStreamClass {
	GIOStreamClass parent_class;
};
#define G_TYPE_FILE_IO_STREAM (g_file_io_stream_get_type())
#define G_FILE_IO_STREAM(o) (G_TYPE_CHECK_INSTANCE_CAST((o), G_TYPE_FILE_IO_STREAM, GFileIOStream))
#define G_IS_FILE_IO_STREAM(o) G_TYPE_CHECK_INSTANCE_TYPE((o), G_TYPE_FILE_IO_STREAM)
#define G_FILE_IO_STREAM_CLASS(k) (G_TYPE_CHECK_CLASS_CAST((k), G_TYPE_FILE_IO_STREAM, GFileIOStreamClass))
#define G_FILE_IO_STREAM_GET_CLASS(o) (G_TYPE_INSTANCE_GET_CLASS((o), G_TYPE_FILE_IO_STREAM, GFileIOStreamClass))
_GLIB_EXTERN GType g_file_io_stream_get_type(void);
_GLIB_EXTERN GFileIOStream *g_file_open_readwrite(GFile *file, GCancellable *cancellable,
                                                  GError **error);
_GLIB_EXTERN void g_file_open_readwrite_async(GFile *file, int io_priority,
                                              GCancellable *cancellable,
                                              GAsyncReadyCallback callback, gpointer user_data);
_GLIB_EXTERN GFileIOStream *g_file_open_readwrite_finish(GFile *file, GAsyncResult *res,
                                                         GError **error);
_GLIB_EXTERN GFileIOStream *g_file_create_readwrite(GFile *file, GFileCreateFlags flags,
                                                    GCancellable *cancellable, GError **error);
_GLIB_EXTERN void g_file_create_readwrite_async(GFile *file, GFileCreateFlags flags,
                                                int io_priority, GCancellable *cancellable,
                                                GAsyncReadyCallback callback, gpointer user_data);
_GLIB_EXTERN GFileIOStream *g_file_create_readwrite_finish(GFile *file, GAsyncResult *res,
                                                           GError **error);
_GLIB_EXTERN GFileIOStream *g_file_replace_readwrite(GFile *file, const char *etag,
                                                     gboolean make_backup,
                                                     GFileCreateFlags flags,
                                                     GCancellable *cancellable, GError **error);
_GLIB_EXTERN void g_file_replace_readwrite_async(GFile *file, const char *etag,
                                                 gboolean make_backup, GFileCreateFlags flags,
                                                 int io_priority, GCancellable *cancellable,
                                                 GAsyncReadyCallback callback, gpointer user_data);
_GLIB_EXTERN GFileIOStream *g_file_replace_readwrite_finish(GFile *file, GAsyncResult *res,
                                                            GError **error);
_GLIB_EXTERN GFileInfo *g_file_io_stream_query_info(GFileIOStream *stream, const char *attributes,
                                                    GCancellable *cancellable, GError **error);
_GLIB_EXTERN void g_file_io_stream_query_info_async(GFileIOStream *stream, const char *attributes,
                                                    int io_priority, GCancellable *cancellable,
                                                    GAsyncReadyCallback callback,
                                                    gpointer user_data);
_GLIB_EXTERN GFileInfo *g_file_io_stream_query_info_finish(GFileIOStream *stream,
                                                           GAsyncResult *result, GError **error);
_GLIB_EXTERN GFileInfo *g_file_input_stream_query_info(GFileInputStream *stream,
                                                       const char *attributes,
                                                       GCancellable *cancellable, GError **error);
_GLIB_EXTERN void g_file_input_stream_query_info_async(GFileInputStream *stream,
                                                       const char *attributes, int io_priority,
                                                       GCancellable *cancellable,
                                                       GAsyncReadyCallback callback,
                                                       gpointer user_data);
_GLIB_EXTERN GFileInfo *g_file_input_stream_query_info_finish(GFileInputStream *stream,
                                                              GAsyncResult *result,
                                                              GError **error);
_GLIB_EXTERN GFileInfo *g_file_output_stream_query_info(GFileOutputStream *stream,
                                                        const char *attributes,
                                                        GCancellable *cancellable, GError **error);
_GLIB_EXTERN void g_file_output_stream_query_info_async(GFileOutputStream *stream,
                                                        const char *attributes, int io_priority,
                                                        GCancellable *cancellable,
                                                        GAsyncReadyCallback callback,
                                                        gpointer user_data);
_GLIB_EXTERN GFileInfo *g_file_output_stream_query_info_finish(GFileOutputStream *stream,
                                                               GAsyncResult *result,
                                                               GError **error);
_GLIB_EXTERN void g_file_enumerator_next_files_async(GFileEnumerator *enumerator, int num_files,
                                                     int io_priority, GCancellable *cancellable,
                                                     GAsyncReadyCallback callback,
                                                     gpointer user_data);
_GLIB_EXTERN GList *g_file_enumerator_next_files_finish(GFileEnumerator *enumerator,
                                                        GAsyncResult *result, GError **error);
_GLIB_EXTERN void g_file_enumerator_close_async(GFileEnumerator *enumerator, int io_priority,
                                                GCancellable *cancellable,
                                                GAsyncReadyCallback callback, gpointer user_data);
_GLIB_EXTERN gboolean g_file_enumerator_close_finish(GFileEnumerator *enumerator,
                                                     GAsyncResult *result, GError **error);

/* GAppInfo minimal object (launching/default handlers are unsupported stubs). */
typedef struct _GAppInfo GAppInfo;
typedef struct _GAppInfoClass GAppInfoClass;
struct _GAppInfo { GObject parent_instance; gpointer priv; };
struct _GAppInfoClass { GObjectClass parent_class; };
#define G_TYPE_APP_INFO (g_app_info_get_type())
#define G_APP_INFO(o) (G_TYPE_CHECK_INSTANCE_CAST((o), G_TYPE_APP_INFO, GAppInfo))
#define G_IS_APP_INFO(o) G_TYPE_CHECK_INSTANCE_TYPE((o), G_TYPE_APP_INFO)
_GLIB_EXTERN GType g_app_info_get_type(void);
_GLIB_EXTERN void g_app_info_launch_uris_async(GAppInfo *appinfo, GList *uris,
                                               GAppLaunchContext *context,
                                               GCancellable *cancellable,
                                               GAsyncReadyCallback callback, gpointer user_data);
_GLIB_EXTERN gboolean g_app_info_launch_uris_finish(GAppInfo *appinfo, GAsyncResult *result,
                                                    GError **error);
_GLIB_EXTERN void g_app_info_get_default_for_type_async(const char *content_type,
                                                        gboolean must_support_uris,
                                                        GCancellable *cancellable,
                                                        GAsyncReadyCallback callback,
                                                        gpointer user_data);
_GLIB_EXTERN GAppInfo *g_app_info_get_default_for_type_finish(GAsyncResult *result,
                                                              GError **error);
_GLIB_EXTERN void g_app_info_get_default_for_uri_scheme_async(const char *uri_scheme,
                                                              GCancellable *cancellable,
                                                              GAsyncReadyCallback callback,
                                                              gpointer user_data);
_GLIB_EXTERN GAppInfo *g_app_info_get_default_for_uri_scheme_finish(GAsyncResult *result,
                                                                    GError **error);
_GLIB_EXTERN void g_app_info_launch_default_for_uri_async(const char *uri,
                                                          GAppLaunchContext *context,
                                                          GCancellable *cancellable,
                                                          GAsyncReadyCallback callback,
                                                          gpointer user_data);
_GLIB_EXTERN gboolean g_app_info_launch_default_for_uri_finish(GAsyncResult *result,
                                                               GError **error);
_GLIB_EXTERN GAppInfo *g_file_query_default_handler(GFile *file, GCancellable *cancellable,
                                                    GError **error);
_GLIB_EXTERN void g_file_query_default_handler_async(GFile *file, int io_priority,
                                                     GCancellable *cancellable,
                                                     GAsyncReadyCallback callback,
                                                     gpointer user_data);
_GLIB_EXTERN GAppInfo *g_file_query_default_handler_finish(GFile *file, GAsyncResult *result,
                                                           GError **error);

/* GOutputStream writev, GDataInputStream read_upto and GBufferedInputStream */
_GLIB_EXTERN gboolean g_output_stream_writev_all(GOutputStream *stream, GOutputVector *vectors,
                                                 gsize n_vectors, gsize *bytes_written,
                                                 GCancellable *cancellable, GError **error);
_GLIB_EXTERN void g_output_stream_writev_all_async(GOutputStream *stream, GOutputVector *vectors,
                                                   gsize n_vectors, int io_priority,
                                                   GCancellable *cancellable,
                                                   GAsyncReadyCallback callback,
                                                   gpointer user_data);
_GLIB_EXTERN gboolean g_output_stream_writev_all_finish(GOutputStream *stream,
                                                        GAsyncResult *result,
                                                        gsize *bytes_written, GError **error);
_GLIB_EXTERN char *g_data_input_stream_read_upto(GDataInputStream *stream, const gchar *stop_chars,
                                                 gssize stop_chars_len, gsize *length,
                                                 GCancellable *cancellable, GError **error);
_GLIB_EXTERN void g_data_input_stream_read_upto_async(GDataInputStream *stream,
                                                      const gchar *stop_chars,
                                                      gssize stop_chars_len, gint io_priority,
                                                      GCancellable *cancellable,
                                                      GAsyncReadyCallback callback,
                                                      gpointer user_data);
_GLIB_EXTERN char *g_data_input_stream_read_upto_finish(GDataInputStream *stream,
                                                        GAsyncResult *result, gsize *length,
                                                        GError **error);

typedef struct _GBufferedInputStream GBufferedInputStream;
typedef struct _GBufferedInputStreamClass GBufferedInputStreamClass;
struct _GBufferedInputStream {
	GFilterInputStream parent_instance;
	gpointer priv;
};
struct _GBufferedInputStreamClass {
	GFilterInputStreamClass parent_class;
};
#define G_TYPE_BUFFERED_INPUT_STREAM (g_buffered_input_stream_get_type())
#define G_BUFFERED_INPUT_STREAM(o) (G_TYPE_CHECK_INSTANCE_CAST((o), G_TYPE_BUFFERED_INPUT_STREAM, GBufferedInputStream))
#define G_IS_BUFFERED_INPUT_STREAM(o) G_TYPE_CHECK_INSTANCE_TYPE((o), G_TYPE_BUFFERED_INPUT_STREAM)
#define G_BUFFERED_INPUT_STREAM_CLASS(k) (G_TYPE_CHECK_CLASS_CAST((k), G_TYPE_BUFFERED_INPUT_STREAM, GBufferedInputStreamClass))
#define G_BUFFERED_INPUT_STREAM_GET_CLASS(o) (G_TYPE_INSTANCE_GET_CLASS((o), G_TYPE_BUFFERED_INPUT_STREAM, GBufferedInputStreamClass))
_GLIB_EXTERN GType g_buffered_input_stream_get_type(void);
_GLIB_EXTERN GInputStream *g_buffered_input_stream_new(GInputStream *base_stream);
_GLIB_EXTERN gssize g_buffered_input_stream_fill(GBufferedInputStream *stream, gssize count,
                                                 GCancellable *cancellable, GError **error);
_GLIB_EXTERN void g_buffered_input_stream_fill_async(GBufferedInputStream *stream, gssize count,
                                                     int io_priority, GCancellable *cancellable,
                                                     GAsyncReadyCallback callback,
                                                     gpointer user_data);
_GLIB_EXTERN gssize g_buffered_input_stream_fill_finish(GBufferedInputStream *stream,
                                                        GAsyncResult *result, GError **error);

/* Resolver/proxy/socket blanket async */
_GLIB_EXTERN void g_resolver_lookup_service_async(GResolver *resolver, const gchar *service,
                                                  const gchar *protocol, const gchar *domain,
                                                  GCancellable *cancellable,
                                                  GAsyncReadyCallback callback,
                                                  gpointer user_data);
_GLIB_EXTERN GList *g_resolver_lookup_service_finish(GResolver *resolver, GAsyncResult *result,
                                                     GError **error);
_GLIB_EXTERN void g_resolver_lookup_records_async(GResolver *resolver, const gchar *rrname,
                                                  GResolverRecordType record_type,
                                                  GCancellable *cancellable,
                                                  GAsyncReadyCallback callback,
                                                  gpointer user_data);
_GLIB_EXTERN GList *g_resolver_lookup_records_finish(GResolver *resolver, GAsyncResult *result,
                                                     GError **error);
_GLIB_EXTERN void g_proxy_connect_async(GProxy *proxy, GIOStream *connection,
                                        GProxyAddress *proxy_address, GCancellable *cancellable,
                                        GAsyncReadyCallback callback, gpointer user_data);
_GLIB_EXTERN GIOStream *g_proxy_connect_finish(GProxy *proxy, GAsyncResult *result,
                                               GError **error);
_GLIB_EXTERN void g_socket_listener_accept_async(GSocketListener *listener,
                                                 GCancellable *cancellable,
                                                 GAsyncReadyCallback callback,
                                                 gpointer user_data);
_GLIB_EXTERN GSocketConnection *g_socket_listener_accept_finish(GSocketListener *listener,
                                                                GAsyncResult *result,
                                                                GObject **source_object,
                                                                GError **error);
_GLIB_EXTERN void g_socket_client_connect_to_service_async(GSocketClient *client,
                                                           const gchar *domain,
                                                           const gchar *service,
                                                           GCancellable *cancellable,
                                                           GAsyncReadyCallback callback,
                                                           gpointer user_data);
_GLIB_EXTERN GSocketConnection *g_socket_client_connect_to_service_finish(GSocketClient *client,
                                                                          GAsyncResult *result,
                                                                          GError **error);
_GLIB_EXTERN void g_socket_client_connect_to_uri_async(GSocketClient *client, const gchar *uri,
                                                       guint16 default_port,
                                                       GCancellable *cancellable,
                                                       GAsyncReadyCallback callback,
                                                       gpointer user_data);
_GLIB_EXTERN GSocketConnection *g_socket_client_connect_to_uri_finish(GSocketClient *client,
                                                                      GAsyncResult *result,
                                                                      GError **error);
_GLIB_EXTERN gboolean g_socket_connection_connect(GSocketConnection *connection,
                                                  GSocketAddress *address,
                                                  GCancellable *cancellable, GError **error);
_GLIB_EXTERN void g_socket_connection_connect_async(GSocketConnection *connection,
                                                    GSocketAddress *address,
                                                    GCancellable *cancellable,
                                                    GAsyncReadyCallback callback,
                                                    gpointer user_data);
_GLIB_EXTERN gboolean g_socket_connection_connect_finish(GSocketConnection *connection,
                                                         GAsyncResult *result, GError **error);

/* GNetworkMonitor and GPermission minimal objects */
typedef struct _GNetworkMonitor GNetworkMonitor;
typedef struct _GNetworkMonitorClass GNetworkMonitorClass;
struct _GNetworkMonitor { GObject parent_instance; };
struct _GNetworkMonitorClass { GObjectClass parent_class; };
#define G_TYPE_NETWORK_MONITOR (g_network_monitor_get_type())
#define G_NETWORK_MONITOR(o) (G_TYPE_CHECK_INSTANCE_CAST((o), G_TYPE_NETWORK_MONITOR, GNetworkMonitor))
#define G_IS_NETWORK_MONITOR(o) G_TYPE_CHECK_INSTANCE_TYPE((o), G_TYPE_NETWORK_MONITOR)
_GLIB_EXTERN GType g_network_monitor_get_type(void);
_GLIB_EXTERN GNetworkMonitor *g_network_monitor_get_default(void);
_GLIB_EXTERN gboolean g_network_monitor_get_network_available(GNetworkMonitor *monitor);
_GLIB_EXTERN gboolean g_network_monitor_can_reach(GNetworkMonitor *monitor,
                                                  GSocketConnectable *connectable,
                                                  GCancellable *cancellable, GError **error);
_GLIB_EXTERN void g_network_monitor_can_reach_async(GNetworkMonitor *monitor,
                                                    GSocketConnectable *connectable,
                                                    GCancellable *cancellable,
                                                    GAsyncReadyCallback callback,
                                                    gpointer user_data);
_GLIB_EXTERN gboolean g_network_monitor_can_reach_finish(GNetworkMonitor *monitor,
                                                         GAsyncResult *result, GError **error);

typedef struct _GPermission GPermission;
typedef struct _GPermissionClass GPermissionClass;
struct _GPermission { GObject parent_instance; };
struct _GPermissionClass { GObjectClass parent_class; };
#define G_TYPE_PERMISSION (g_permission_get_type())
#define G_PERMISSION(o) (G_TYPE_CHECK_INSTANCE_CAST((o), G_TYPE_PERMISSION, GPermission))
#define G_IS_PERMISSION(o) G_TYPE_CHECK_INSTANCE_TYPE((o), G_TYPE_PERMISSION)
_GLIB_EXTERN GType g_permission_get_type(void);
_GLIB_EXTERN gboolean g_permission_get_allowed(GPermission *permission);
_GLIB_EXTERN gboolean g_permission_get_can_acquire(GPermission *permission);
_GLIB_EXTERN gboolean g_permission_get_can_release(GPermission *permission);
_GLIB_EXTERN gboolean g_permission_acquire(GPermission *permission, GCancellable *cancellable,
                                           GError **error);
_GLIB_EXTERN void g_permission_acquire_async(GPermission *permission, GCancellable *cancellable,
                                             GAsyncReadyCallback callback, gpointer user_data);
_GLIB_EXTERN gboolean g_permission_acquire_finish(GPermission *permission, GAsyncResult *result,
                                                  GError **error);
_GLIB_EXTERN gboolean g_permission_release(GPermission *permission, GCancellable *cancellable,
                                           GError **error);
_GLIB_EXTERN void g_permission_release_async(GPermission *permission, GCancellable *cancellable,
                                             GAsyncReadyCallback callback, gpointer user_data);
_GLIB_EXTERN gboolean g_permission_release_finish(GPermission *permission, GAsyncResult *result,
                                                  GError **error);

/* TLS database additional async lookups */
_GLIB_EXTERN void g_tls_database_lookup_certificate_for_handle_async(
	GTlsDatabase *self, const gchar *handle, GTlsInteraction *interaction,
	GTlsDatabaseLookupFlags flags, GCancellable *cancellable,
	GAsyncReadyCallback callback, gpointer user_data);
_GLIB_EXTERN GTlsCertificate *g_tls_database_lookup_certificate_for_handle_finish(
	GTlsDatabase *self, GAsyncResult *result, GError **error);
_GLIB_EXTERN void g_tls_database_lookup_certificate_issuer_async(
	GTlsDatabase *self, GTlsCertificate *certificate, GTlsInteraction *interaction,
	GTlsDatabaseLookupFlags flags, GCancellable *cancellable,
	GAsyncReadyCallback callback, gpointer user_data);
_GLIB_EXTERN GTlsCertificate *g_tls_database_lookup_certificate_issuer_finish(
	GTlsDatabase *self, GAsyncResult *result, GError **error);
_GLIB_EXTERN void g_tls_database_lookup_certificates_issued_by_async(
	GTlsDatabase *self, GByteArray *issuer_raw_dn, GTlsInteraction *interaction,
	GTlsDatabaseLookupFlags flags, GCancellable *cancellable,
	GAsyncReadyCallback callback, gpointer user_data);
_GLIB_EXTERN GList *g_tls_database_lookup_certificates_issued_by_finish(
	GTlsDatabase *self, GAsyncResult *result, GError **error);

/* GDtlsConnection unsupported stub type */
typedef struct _GDtlsConnection GDtlsConnection;
typedef struct _GDtlsConnectionClass GDtlsConnectionClass;
struct _GDtlsConnection {
	GIOStream parent_instance;
	gpointer priv;
};
struct _GDtlsConnectionClass {
	GIOStreamClass parent_class;
};
#define G_TYPE_DTLS_CONNECTION (g_dtls_connection_get_type())
#define G_DTLS_CONNECTION(o) (G_TYPE_CHECK_INSTANCE_CAST((o), G_TYPE_DTLS_CONNECTION, GDtlsConnection))
#define G_IS_DTLS_CONNECTION(o) G_TYPE_CHECK_INSTANCE_TYPE((o), G_TYPE_DTLS_CONNECTION)
#define G_DTLS_CONNECTION_CLASS(k) (G_TYPE_CHECK_CLASS_CAST((k), G_TYPE_DTLS_CONNECTION, GDtlsConnectionClass))
_GLIB_EXTERN GType g_dtls_connection_get_type(void);
_GLIB_EXTERN gboolean g_dtls_connection_handshake(GDtlsConnection *conn,
                                                  GCancellable *cancellable, GError **error);
_GLIB_EXTERN void g_dtls_connection_handshake_async(GDtlsConnection *conn, int io_priority,
                                                    GCancellable *cancellable,
                                                    GAsyncReadyCallback callback,
                                                    gpointer user_data);
_GLIB_EXTERN gboolean g_dtls_connection_handshake_finish(GDtlsConnection *conn,
                                                         GAsyncResult *result, GError **error);
_GLIB_EXTERN gboolean g_dtls_connection_shutdown(GDtlsConnection *conn, gboolean shutdown_read,
                                                 gboolean shutdown_write,
                                                 GCancellable *cancellable, GError **error);
_GLIB_EXTERN void g_dtls_connection_shutdown_async(GDtlsConnection *conn, gboolean shutdown_read,
                                                   gboolean shutdown_write, int io_priority,
                                                   GCancellable *cancellable,
                                                   GAsyncReadyCallback callback,
                                                   gpointer user_data);
_GLIB_EXTERN gboolean g_dtls_connection_shutdown_finish(GDtlsConnection *conn,
                                                        GAsyncResult *result, GError **error);
_GLIB_EXTERN gboolean g_dtls_connection_close(GDtlsConnection *conn, GCancellable *cancellable,
                                              GError **error);
_GLIB_EXTERN void g_dtls_connection_close_async(GDtlsConnection *conn, int io_priority,
                                                GCancellable *cancellable,
                                                GAsyncReadyCallback callback, gpointer user_data);
_GLIB_EXTERN gboolean g_dtls_connection_close_finish(GDtlsConnection *conn, GAsyncResult *result,
                                                     GError **error);

G_DEFINE_AUTOPTR_CLEANUP_FUNC(GMount, g_object_unref)
G_DEFINE_AUTOPTR_CLEANUP_FUNC(GFileIOStream, g_object_unref)
G_DEFINE_AUTOPTR_CLEANUP_FUNC(GAppInfo, g_object_unref)
G_DEFINE_AUTOPTR_CLEANUP_FUNC(GBufferedInputStream, g_object_unref)
G_DEFINE_AUTOPTR_CLEANUP_FUNC(GNetworkMonitor, g_object_unref)
G_DEFINE_AUTOPTR_CLEANUP_FUNC(GPermission, g_object_unref)
G_DEFINE_AUTOPTR_CLEANUP_FUNC(GDtlsConnection, g_object_unref)

_GLIB_EXTERN GSource *g_socket_create_source(GSocket *socket, GIOCondition condition, GCancellable *cancellable);

G_END_DECLS

#endif /* __DTK_GIO_EXTRA_H__ */
