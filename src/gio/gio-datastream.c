/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * GDataInputStream / GDataOutputStream over GInputStream/GOutputStream.
 */
#include "gio-private.h"

#include <string.h>

#if defined(__BYTE_ORDER__) && defined(__ORDER_LITTLE_ENDIAN__)
#define DTK_HOST_IS_LITTLE (__BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__)
#else
#define DTK_HOST_IS_LITTLE 1
#endif

static gboolean dtk_data_is_little_endian(GDataStreamByteOrder order)
{
	if (order == G_DATA_STREAM_BYTE_ORDER_LITTLE_ENDIAN)
		return TRUE;
	if (order == G_DATA_STREAM_BYTE_ORDER_BIG_ENDIAN)
		return FALSE;
	return DTK_HOST_IS_LITTLE;
}

/* ------------------------------------------------------------------ */
/* Enum types                                                           */
/* ------------------------------------------------------------------ */

static const GEnumValue dtk_byte_order_values[] = {
	{ G_DATA_STREAM_BYTE_ORDER_BIG_ENDIAN, "G_DATA_STREAM_BYTE_ORDER_BIG_ENDIAN", "big-endian" },
	{ G_DATA_STREAM_BYTE_ORDER_LITTLE_ENDIAN, "G_DATA_STREAM_BYTE_ORDER_LITTLE_ENDIAN", "little-endian" },
	{ G_DATA_STREAM_BYTE_ORDER_HOST_ENDIAN, "G_DATA_STREAM_BYTE_ORDER_HOST_ENDIAN", "host-endian" },
	{ 0, NULL, NULL }
};

static const GEnumValue dtk_newline_type_values[] = {
	{ G_DATA_STREAM_NEWLINE_TYPE_LF, "G_DATA_STREAM_NEWLINE_TYPE_LF", "lf" },
	{ G_DATA_STREAM_NEWLINE_TYPE_CR, "G_DATA_STREAM_NEWLINE_TYPE_CR", "cr" },
	{ G_DATA_STREAM_NEWLINE_TYPE_CR_LF, "G_DATA_STREAM_NEWLINE_TYPE_CR_LF", "cr-lf" },
	{ G_DATA_STREAM_NEWLINE_TYPE_ANY, "G_DATA_STREAM_NEWLINE_TYPE_ANY", "any" },
	{ 0, NULL, NULL }
};

GType g_data_stream_byte_order_get_type(void)
{
	static gsize id = 0;
	if (g_once_init_enter(&id))
		g_once_init_leave(&id, g_enum_register_static("GDataStreamByteOrder",
							       dtk_byte_order_values));
	return (GType)id;
}

GType g_data_stream_newline_type_get_type(void)
{
	static gsize id = 0;
	if (g_once_init_enter(&id))
		g_once_init_leave(&id, g_enum_register_static("GDataStreamNewlineType",
							       dtk_newline_type_values));
	return (GType)id;
}

/* ------------------------------------------------------------------ */
/* Shared helpers                                                       */
/* ------------------------------------------------------------------ */

static gboolean dtk_data_write_all(GOutputStream *stream, const void *buf, gsize len,
				   GCancellable *cancellable, GError **error)
{
	return g_output_stream_write_all(stream, buf, len, NULL, cancellable, error);
}

/* ------------------------------------------------------------------ */
/* GDataInputStream                                                     */
/* ------------------------------------------------------------------ */

typedef struct {
	GDataStreamByteOrder byte_order;
	GDataStreamNewlineType newline_type;
	gint pushback;
	gboolean has_pushback;
} DTKDataInputStreamPriv;
#define DIN_PRIV(self) ((DTKDataInputStreamPriv *)((GDataInputStream *)(self))->priv)

enum { DIN_PROP_0, DIN_PROP_BYTE_ORDER = 100, DIN_PROP_NEWLINE_TYPE };

G_DEFINE_TYPE(GDataInputStream, g_data_input_stream, G_TYPE_FILTER_INPUT_STREAM)

static void g_data_input_stream_finalize(GObject *object)
{
	GDataInputStream *self = G_DATA_INPUT_STREAM(object);
	g_free(DIN_PRIV(self));
	self->priv = NULL;
	G_OBJECT_CLASS(g_data_input_stream_parent_class)->finalize(object);
}

static void g_data_input_stream_set_property(GObject *object, guint id,
					     const GValue *value, GParamSpec *pspec)
{
	(void)pspec;
	GDataInputStream *self = G_DATA_INPUT_STREAM(object);
	DTKDataInputStreamPriv *priv = DIN_PRIV(self);
	switch (id) {
	case DIN_PROP_BYTE_ORDER:
		priv->byte_order = g_value_get_enum(value);
		break;
	case DIN_PROP_NEWLINE_TYPE:
		priv->newline_type = g_value_get_enum(value);
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, id, pspec);
		break;
	}
}

static void g_data_input_stream_get_property(GObject *object, guint id,
					     GValue *value, GParamSpec *pspec)
{
	(void)pspec;
	GDataInputStream *self = G_DATA_INPUT_STREAM(object);
	DTKDataInputStreamPriv *priv = DIN_PRIV(self);
	switch (id) {
	case DIN_PROP_BYTE_ORDER:
		g_value_set_enum(value, priv->byte_order);
		break;
	case DIN_PROP_NEWLINE_TYPE:
		g_value_set_enum(value, priv->newline_type);
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, id, pspec);
		break;
	}
}

static void g_data_input_stream_class_init(GDataInputStreamClass *klass)
{
	GObjectClass *oc = G_OBJECT_CLASS(klass);
	oc->finalize = g_data_input_stream_finalize;
	oc->set_property = g_data_input_stream_set_property;
	oc->get_property = g_data_input_stream_get_property;
	g_object_class_install_property(oc, DIN_PROP_BYTE_ORDER,
		g_param_spec_enum("byte-order", "Byte order", "Byte order",
				  G_TYPE_DATA_STREAM_BYTE_ORDER,
				  G_DATA_STREAM_BYTE_ORDER_BIG_ENDIAN,
				  G_PARAM_READWRITE | G_PARAM_STATIC_STRINGS));
	g_object_class_install_property(oc, DIN_PROP_NEWLINE_TYPE,
		g_param_spec_enum("newline-type", "Newline type", "Newline type",
				  G_TYPE_DATA_STREAM_NEWLINE_TYPE,
				  G_DATA_STREAM_NEWLINE_TYPE_LF,
				  G_PARAM_READWRITE | G_PARAM_STATIC_STRINGS));
}

static void g_data_input_stream_init(GDataInputStream *self)
{
	DTKDataInputStreamPriv *priv = g_new0(DTKDataInputStreamPriv, 1);
	priv->byte_order = G_DATA_STREAM_BYTE_ORDER_BIG_ENDIAN;
	priv->newline_type = G_DATA_STREAM_NEWLINE_TYPE_LF;
	priv->pushback = -1;
	self->priv = priv;
}

GDataInputStream *g_data_input_stream_new(GInputStream *base_stream)
{
	g_return_val_if_fail(G_IS_INPUT_STREAM(base_stream), NULL);
	return g_object_new(G_TYPE_DATA_INPUT_STREAM,
			    "base-stream", base_stream,
			    "close-base-stream", TRUE,
			    NULL);
}

void g_data_input_stream_set_byte_order(GDataInputStream *stream, GDataStreamByteOrder order)
{
	if (!stream || !stream->priv)
		return;
	if (DIN_PRIV(stream)->byte_order == order)
		return;
	DIN_PRIV(stream)->byte_order = order;
	g_object_notify(G_OBJECT(stream), "byte-order");
}

GDataStreamByteOrder g_data_input_stream_get_byte_order(GDataInputStream *stream)
{
	if (!stream || !stream->priv)
		return G_DATA_STREAM_BYTE_ORDER_HOST_ENDIAN;
	return DIN_PRIV(stream)->byte_order;
}

void g_data_input_stream_set_newline_type(GDataInputStream *stream, GDataStreamNewlineType type)
{
	if (!stream || !stream->priv)
		return;
	if (DIN_PRIV(stream)->newline_type == type)
		return;
	DIN_PRIV(stream)->newline_type = type;
	g_object_notify(G_OBJECT(stream), "newline-type");
}

GDataStreamNewlineType g_data_input_stream_get_newline_type(GDataInputStream *stream)
{
	if (!stream || !stream->priv)
		return G_DATA_STREAM_NEWLINE_TYPE_LF;
	return DIN_PRIV(stream)->newline_type;
}

static gint dtk_data_input_raw_byte(GDataInputStream *stream, GCancellable *cancellable,
				    GError **error)
{
	GFilterInputStream *filter = G_FILTER_INPUT_STREAM(stream);
	if (!filter->base_stream) {
		if (error && !*error)
			g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_NOT_CONNECTED,
					    "Filter stream has no base stream");
		return -1;
	}
	guchar b = 0;
	gsize got = 0;
	if (!g_input_stream_read_all(filter->base_stream, &b, 1, &got, cancellable, error))
		return -1;
	if (got == 0)
		return -2; /* EOF */
	return b;
}

static gint dtk_data_input_next_byte(GDataInputStream *stream, GCancellable *cancellable,
				     GError **error)
{
	DTKDataInputStreamPriv *priv = stream->priv;
	if (priv->has_pushback) {
		priv->has_pushback = FALSE;
		return priv->pushback;
	}
	return dtk_data_input_raw_byte(stream, cancellable, error);
}

guchar g_data_input_stream_read_byte(GDataInputStream *stream, GCancellable *cancellable,
				     GError **error)
{
	g_return_val_if_fail(G_IS_DATA_INPUT_STREAM(stream), 0);
	gint b = dtk_data_input_next_byte(stream, cancellable, error);
	return b < 0 ? 0 : (guchar)b;
}

static gboolean dtk_data_input_read_uint(GDataInputStream *stream, gsize n, guint64 *out,
					 GCancellable *cancellable, GError **error)
{
	guchar buf[8];
	for (gsize i = 0; i < n; i++) {
		gint b = dtk_data_input_next_byte(stream, cancellable, error);
		if (b < 0) {
			if (b == -2 && error && !*error)
				g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_PARTIAL_INPUT,
						    "Stream ended unexpectedly");
			return FALSE;
		}
		buf[i] = (guchar)b;
	}
	gboolean little = dtk_data_is_little_endian(DIN_PRIV(stream)->byte_order);
	guint64 v = 0;
	if (little) {
		for (gsize i = n; i > 0; i--)
			v = (v << 8) | buf[i - 1];
	} else {
		for (gsize i = 0; i < n; i++)
			v = (v << 8) | buf[i];
	}
	*out = v;
	return TRUE;
}

gint16 g_data_input_stream_read_int16(GDataInputStream *stream, GCancellable *cancellable,
				      GError **error)
{
	guint64 v = 0;
	if (!dtk_data_input_read_uint(stream, 2, &v, cancellable, error))
		return 0;
	return (gint16)(guint16)v;
}

guint16 g_data_input_stream_read_uint16(GDataInputStream *stream, GCancellable *cancellable,
					GError **error)
{
	guint64 v = 0;
	if (!dtk_data_input_read_uint(stream, 2, &v, cancellable, error))
		return 0;
	return (guint16)v;
}

gint32 g_data_input_stream_read_int32(GDataInputStream *stream, GCancellable *cancellable,
				      GError **error)
{
	guint64 v = 0;
	if (!dtk_data_input_read_uint(stream, 4, &v, cancellable, error))
		return 0;
	return (gint32)(guint32)v;
}

guint32 g_data_input_stream_read_uint32(GDataInputStream *stream, GCancellable *cancellable,
					GError **error)
{
	guint64 v = 0;
	if (!dtk_data_input_read_uint(stream, 4, &v, cancellable, error))
		return 0;
	return (guint32)v;
}

gint64 g_data_input_stream_read_int64(GDataInputStream *stream, GCancellable *cancellable,
				      GError **error)
{
	guint64 v = 0;
	if (!dtk_data_input_read_uint(stream, 8, &v, cancellable, error))
		return 0;
	return (gint64)v;
}

guint64 g_data_input_stream_read_uint64(GDataInputStream *stream, GCancellable *cancellable,
					GError **error)
{
	guint64 v = 0;
	if (!dtk_data_input_read_uint(stream, 8, &v, cancellable, error))
		return 0;
	return v;
}

static gchar *dtk_data_input_read_until_internal(GDataInputStream *stream,
						 const gchar *stop_chars,
						 gsize *length,
						 GCancellable *cancellable,
						 GError **error)
{
	g_return_val_if_fail(G_IS_DATA_INPUT_STREAM(stream), NULL);
	g_return_val_if_fail(stop_chars != NULL, NULL);
	if (length)
		*length = 0;
	GString *ret = g_string_new(NULL);
	for (;;) {
		gint b = dtk_data_input_next_byte(stream, cancellable, error);
		if (b == -1) {
			g_string_free(ret, TRUE);
			return NULL;
		}
		if (b == -2) {
			if (ret->len == 0) {
				g_string_free(ret, TRUE);
				return NULL;
			}
			break;
		}
		if (strchr(stop_chars, (gchar)b) != NULL)
			break;
		g_string_append_c(ret, (gchar)b);
	}
	if (length)
		*length = ret->len;
	return g_string_free(ret, FALSE);
}

char *g_data_input_stream_read_until(GDataInputStream *stream, const gchar *stop_chars,
				     gsize *length, GCancellable *cancellable, GError **error)
{
	return dtk_data_input_read_until_internal(stream, stop_chars, length,
						  cancellable, error);
}

static gboolean dtk_data_stop_char(const gchar *stop_chars, gssize stop_chars_len, guchar b)
{
	if (!stop_chars)
		return FALSE;
	if (stop_chars_len < 0)
		return strchr(stop_chars, (gchar)b) != NULL;
	for (gssize i = 0; i < stop_chars_len; i++) {
		if ((guchar)stop_chars[i] == b)
			return TRUE;
	}
	return FALSE;
}

char *g_data_input_stream_read_upto(GDataInputStream *stream, const gchar *stop_chars,
				    gssize stop_chars_len, gsize *length,
				    GCancellable *cancellable, GError **error)
{
	g_return_val_if_fail(G_IS_DATA_INPUT_STREAM(stream), NULL);
	g_return_val_if_fail(stop_chars != NULL, NULL);
	if (length)
		*length = 0;
	GString *ret = g_string_new(NULL);
	for (;;) {
		gint b = dtk_data_input_next_byte(stream, cancellable, error);
		if (b == -1) {
			g_string_free(ret, TRUE);
			return NULL;
		}
		if (b == -2) {
			if (ret->len == 0) {
				g_string_free(ret, TRUE);
				return NULL;
			}
			break;
		}
		if (dtk_data_stop_char(stop_chars, stop_chars_len, (guchar)b)) {
			DTKDataInputStreamPriv *priv = DIN_PRIV(stream);
			priv->pushback = b;
			priv->has_pushback = TRUE;
			break;
		}
		g_string_append_c(ret, (gchar)b);
	}
	if (length)
		*length = ret->len;
	return g_string_free(ret, FALSE);
}

char *g_data_input_stream_read_until_utf8(GDataInputStream *stream, const gchar *stop_chars,
					  gsize *length, GCancellable *cancellable,
					  GError **error)
{
	return g_data_input_stream_read_until(stream, stop_chars, length, cancellable, error);
}

char *g_data_input_stream_read_line(GDataInputStream *stream, gsize *length,
				    GCancellable *cancellable, GError **error)
{
	g_return_val_if_fail(G_IS_DATA_INPUT_STREAM(stream), NULL);
	if (length)
		*length = 0;
	DTKDataInputStreamPriv *priv = stream->priv;
	GString *ret = g_string_new(NULL);
	gboolean saw_cr = FALSE;
	gboolean stop = FALSE;
	for (;;) {
		gint b = dtk_data_input_next_byte(stream, cancellable, error);
		if (b == -1) {
			g_string_free(ret, TRUE);
			return NULL;
		}
		if (b == -2) {
			if (ret->len == 0 && !saw_cr) {
				g_string_free(ret, TRUE);
				return NULL;
			}
			break;
		}
		if (saw_cr) {
			if (priv->newline_type == G_DATA_STREAM_NEWLINE_TYPE_CR_LF ||
			    priv->newline_type == G_DATA_STREAM_NEWLINE_TYPE_ANY) {
				if (b == '\n')
					break;
				priv->has_pushback = TRUE;
				priv->pushback = b;
				break;
			}
			saw_cr = FALSE;
		}
		if (b == '\n' &&
		    (priv->newline_type == G_DATA_STREAM_NEWLINE_TYPE_LF ||
		     priv->newline_type == G_DATA_STREAM_NEWLINE_TYPE_ANY)) {
			break;
		}
		if (b == '\r' &&
		    (priv->newline_type == G_DATA_STREAM_NEWLINE_TYPE_CR ||
		     priv->newline_type == G_DATA_STREAM_NEWLINE_TYPE_CR_LF ||
		     priv->newline_type == G_DATA_STREAM_NEWLINE_TYPE_ANY)) {
			if (priv->newline_type == G_DATA_STREAM_NEWLINE_TYPE_CR)
				break;
			saw_cr = TRUE;
			continue;
		}
		if (saw_cr) {
			/* Not applicable; handled above */
		}
		g_string_append_c(ret, (gchar)b);
		(void)stop;
	}
	if (length)
		*length = ret->len;
	return g_string_free(ret, FALSE);
}

char *g_data_input_stream_read_line_utf8(GDataInputStream *stream, gsize *length,
					  GCancellable *cancellable, GError **error)
{
	return g_data_input_stream_read_line(stream, length, cancellable, error);
}

/* Async line/until */
typedef struct {
	gchar *stop_chars;
	gsize length;
	gboolean is_line;
} DTKDataReadTaskData;

static void dtk_data_read_task_free(gpointer p)
{
	DTKDataReadTaskData *d = p;
	g_free(d->stop_chars);
	g_free(d);
}

static void dtk_data_read_worker(GTask *task, gpointer source, gpointer data,
				 GCancellable *cancellable)
{
	GDataInputStream *stream = G_DATA_INPUT_STREAM(source);
	DTKDataReadTaskData *d = data;
	GError *error = NULL;
	gchar *res = d->is_line ?
		g_data_input_stream_read_line(stream, &d->length, cancellable, &error) :
		g_data_input_stream_read_until(stream, d->stop_chars, &d->length,
					       cancellable, &error);
	if (res)
		g_task_return_pointer(task, res, g_free);
	else if (error)
		g_task_return_error(task, error);
	else
		g_task_return_pointer(task, NULL, NULL);
}

static void dtk_data_read_start(GDataInputStream *stream, const gchar *stop_chars,
				gboolean is_line, gint io_priority,
				GCancellable *cancellable, GAsyncReadyCallback callback,
				gpointer user_data, gpointer source_tag)
{
	if (!G_IS_DATA_INPUT_STREAM(stream)) {
		g_task_report_new_error(NULL, callback, user_data, source_tag,
					G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT,
					"stream is not a GDataInputStream");
		return;
	}
	GTask *task = g_task_new(stream, cancellable, callback, user_data);
	g_task_set_source_tag(task, source_tag);
	g_task_set_priority(task, io_priority);
	DTKDataReadTaskData *d = g_new0(DTKDataReadTaskData, 1);
	d->is_line = is_line;
	d->stop_chars = stop_chars ? g_strdup(stop_chars) : NULL;
	g_task_set_task_data(task, d, dtk_data_read_task_free);
	g_task_run_in_thread(task, dtk_data_read_worker);
	g_object_unref(task);
}

static char *dtk_data_read_finish(GDataInputStream *stream, GAsyncResult *result,
				  gsize *length, GError **error)
{
	if (length)
		*length = 0;
	if (!G_IS_DATA_INPUT_STREAM(stream) || !result) {
		if (error && !*error)
			g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT,
					    "Invalid arguments");
		return NULL;
	}
	if (!g_task_is_valid(result, stream)) {
		if (error && !*error)
			g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT,
					    "Invalid async result");
		return NULL;
	}
	DTKDataReadTaskData *d = g_task_get_task_data(G_TASK(result));
	if (d && length)
		*length = d->length;
	return g_task_propagate_pointer(G_TASK(result), error);
}

void g_data_input_stream_read_line_async(GDataInputStream *stream, gint io_priority,
					 GCancellable *cancellable,
					 GAsyncReadyCallback callback, gpointer user_data)
{
	dtk_data_read_start(stream, NULL, TRUE, io_priority, cancellable,
			    callback, user_data, (gpointer)g_data_input_stream_read_line_async);
}

char *g_data_input_stream_read_line_finish(GDataInputStream *stream, GAsyncResult *result,
					    gsize *length, GError **error)
{
	return dtk_data_read_finish(stream, result, length, error);
}

char *g_data_input_stream_read_line_finish_utf8(GDataInputStream *stream,
						GAsyncResult *result, gsize *length,
						GError **error)
{
	return dtk_data_read_finish(stream, result, length, error);
}

void g_data_input_stream_read_until_async(GDataInputStream *stream, const gchar *stop_chars,
					  gint io_priority, GCancellable *cancellable,
					  GAsyncReadyCallback callback, gpointer user_data)
{
	dtk_data_read_start(stream, stop_chars, FALSE, io_priority, cancellable,
			    callback, user_data, (gpointer)g_data_input_stream_read_until_async);
}

char *g_data_input_stream_read_until_finish(GDataInputStream *stream, GAsyncResult *result,
					    gsize *length, GError **error)
{
	return dtk_data_read_finish(stream, result, length, error);
}

/* ------------------------------------------------------------------ */
/* GDataOutputStream                                                    */
/* ------------------------------------------------------------------ */

typedef struct {
	GDataStreamByteOrder byte_order;
} DTKDataOutputStreamPriv;
#define DOUT_PRIV(self) ((DTKDataOutputStreamPriv *)((GDataOutputStream *)(self))->priv)

enum { DOUT_PROP_0, DOUT_PROP_BYTE_ORDER = 100 };

G_DEFINE_TYPE(GDataOutputStream, g_data_output_stream, G_TYPE_FILTER_OUTPUT_STREAM)

static void g_data_output_stream_finalize(GObject *object)
{
	GDataOutputStream *self = G_DATA_OUTPUT_STREAM(object);
	g_free(DOUT_PRIV(self));
	self->priv = NULL;
	G_OBJECT_CLASS(g_data_output_stream_parent_class)->finalize(object);
}

static void g_data_output_stream_set_property(GObject *object, guint id,
					      const GValue *value, GParamSpec *pspec)
{
	(void)pspec;
	GDataOutputStream *self = G_DATA_OUTPUT_STREAM(object);
	switch (id) {
	case DOUT_PROP_BYTE_ORDER:
		DOUT_PRIV(self)->byte_order = g_value_get_enum(value);
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, id, pspec);
		break;
	}
}

static void g_data_output_stream_get_property(GObject *object, guint id,
					      GValue *value, GParamSpec *pspec)
{
	(void)pspec;
	GDataOutputStream *self = G_DATA_OUTPUT_STREAM(object);
	switch (id) {
	case DOUT_PROP_BYTE_ORDER:
		g_value_set_enum(value, DOUT_PRIV(self)->byte_order);
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, id, pspec);
		break;
	}
}

static void g_data_output_stream_class_init(GDataOutputStreamClass *klass)
{
	GObjectClass *oc = G_OBJECT_CLASS(klass);
	oc->finalize = g_data_output_stream_finalize;
	oc->set_property = g_data_output_stream_set_property;
	oc->get_property = g_data_output_stream_get_property;
	g_object_class_install_property(oc, DOUT_PROP_BYTE_ORDER,
		g_param_spec_enum("byte-order", "Byte order", "Byte order",
				  G_TYPE_DATA_STREAM_BYTE_ORDER,
				  G_DATA_STREAM_BYTE_ORDER_BIG_ENDIAN,
				  G_PARAM_READWRITE | G_PARAM_STATIC_STRINGS));
}

static void g_data_output_stream_init(GDataOutputStream *self)
{
	DTKDataOutputStreamPriv *priv = g_new0(DTKDataOutputStreamPriv, 1);
	priv->byte_order = G_DATA_STREAM_BYTE_ORDER_BIG_ENDIAN;
	self->priv = priv;
}

GDataOutputStream *g_data_output_stream_new(GOutputStream *base_stream)
{
	g_return_val_if_fail(G_IS_OUTPUT_STREAM(base_stream), NULL);
	return g_object_new(G_TYPE_DATA_OUTPUT_STREAM,
			    "base-stream", base_stream,
			    "close-base-stream", TRUE,
			    NULL);
}

void g_data_output_stream_set_byte_order(GDataOutputStream *stream, GDataStreamByteOrder order)
{
	if (!stream || !stream->priv)
		return;
	if (DOUT_PRIV(stream)->byte_order == order)
		return;
	DOUT_PRIV(stream)->byte_order = order;
	g_object_notify(G_OBJECT(stream), "byte-order");
}

GDataStreamByteOrder g_data_output_stream_get_byte_order(GDataOutputStream *stream)
{
	if (!stream || !stream->priv)
		return G_DATA_STREAM_BYTE_ORDER_HOST_ENDIAN;
	return DOUT_PRIV(stream)->byte_order;
}

static gboolean dtk_data_output_put_uint(GDataOutputStream *stream, guint64 v, gsize n,
					 GCancellable *cancellable, GError **error)
{
	GFilterOutputStream *filter = G_FILTER_OUTPUT_STREAM(stream);
	if (!filter->base_stream) {
		if (error && !*error)
			g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_NOT_CONNECTED,
					    "Filter stream has no base stream");
		return FALSE;
	}
	guchar buf[8];
	gboolean little = dtk_data_is_little_endian(DOUT_PRIV(stream)->byte_order);
	if (little) {
		for (gsize i = 0; i < n; i++) {
			buf[i] = (guchar)(v & 0xff);
			v >>= 8;
		}
	} else {
		for (gsize i = n; i > 0; i--) {
			buf[i - 1] = (guchar)(v & 0xff);
			v >>= 8;
		}
	}
	return dtk_data_write_all(filter->base_stream, buf, n, cancellable, error);
}

gboolean g_data_output_stream_put_byte(GDataOutputStream *stream, guchar data,
				       GCancellable *cancellable, GError **error)
{
	g_return_val_if_fail(G_IS_DATA_OUTPUT_STREAM(stream), FALSE);
	GFilterOutputStream *filter = G_FILTER_OUTPUT_STREAM(stream);
	if (!filter->base_stream) {
		if (error && !*error)
			g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_NOT_CONNECTED,
					    "Filter stream has no base stream");
		return FALSE;
	}
	return dtk_data_write_all(filter->base_stream, &data, 1, cancellable, error);
}

gboolean g_data_output_stream_put_int16(GDataOutputStream *stream, gint16 data,
					GCancellable *cancellable, GError **error)
{
	g_return_val_if_fail(G_IS_DATA_OUTPUT_STREAM(stream), FALSE);
	return dtk_data_output_put_uint(stream, (guint16)data, 2, cancellable, error);
}

gboolean g_data_output_stream_put_uint16(GDataOutputStream *stream, guint16 data,
					 GCancellable *cancellable, GError **error)
{
	g_return_val_if_fail(G_IS_DATA_OUTPUT_STREAM(stream), FALSE);
	return dtk_data_output_put_uint(stream, data, 2, cancellable, error);
}

gboolean g_data_output_stream_put_int32(GDataOutputStream *stream, gint32 data,
					GCancellable *cancellable, GError **error)
{
	g_return_val_if_fail(G_IS_DATA_OUTPUT_STREAM(stream), FALSE);
	return dtk_data_output_put_uint(stream, (guint32)data, 4, cancellable, error);
}

gboolean g_data_output_stream_put_uint32(GDataOutputStream *stream, guint32 data,
					 GCancellable *cancellable, GError **error)
{
	g_return_val_if_fail(G_IS_DATA_OUTPUT_STREAM(stream), FALSE);
	return dtk_data_output_put_uint(stream, data, 4, cancellable, error);
}

gboolean g_data_output_stream_put_int64(GDataOutputStream *stream, gint64 data,
					GCancellable *cancellable, GError **error)
{
	g_return_val_if_fail(G_IS_DATA_OUTPUT_STREAM(stream), FALSE);
	return dtk_data_output_put_uint(stream, (guint64)data, 8, cancellable, error);
}

gboolean g_data_output_stream_put_uint64(GDataOutputStream *stream, guint64 data,
					 GCancellable *cancellable, GError **error)
{
	g_return_val_if_fail(G_IS_DATA_OUTPUT_STREAM(stream), FALSE);
	return dtk_data_output_put_uint(stream, data, 8, cancellable, error);
}

gboolean g_data_output_stream_put_string(GDataOutputStream *stream, const char *str,
					 GCancellable *cancellable, GError **error)
{
	g_return_val_if_fail(G_IS_DATA_OUTPUT_STREAM(stream), FALSE);
	g_return_val_if_fail(str != NULL, FALSE);
	GFilterOutputStream *filter = G_FILTER_OUTPUT_STREAM(stream);
	if (!filter->base_stream) {
		if (error && !*error)
			g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_NOT_CONNECTED,
					    "Filter stream has no base stream");
		return FALSE;
	}
	return dtk_data_write_all(filter->base_stream, str, strlen(str), cancellable, error);
}
