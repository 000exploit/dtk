/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK GIO extra streams: GIOStream, filter streams, converters,
 * GZlibCompressor/Decompressor, pollable stream helpers and seekable.
 */
#include "gio-private.h"

#include <poll.h>
#include <stdlib.h>
#include <string.h>
#include "third_party/miniz/miniz.h"
#include "third_party/libdeflate/libdeflate.h"

/* ------------------------------------------------------------------ */
/* GIOStream                                                           */
/* ------------------------------------------------------------------ */

typedef struct {
	gboolean closed;
	gboolean pending;
	gboolean pending_cleared;
} DTKIOStreamState;

static GQuark dtk_io_stream_state_quark(void)
{
	static GQuark q;
	if (!q)
		q = g_quark_from_static_string("dtk-io-stream-state");
	return q;
}

static DTKIOStreamState *dtk_io_stream_state(GIOStream *stream, gboolean create)
{
	DTKIOStreamState *st = g_object_get_qdata(G_OBJECT(stream), dtk_io_stream_state_quark());
	if (!st && create) {
		st = g_new0(DTKIOStreamState, 1);
		g_object_set_qdata_full(G_OBJECT(stream), dtk_io_stream_state_quark(), st, g_free);
	}
	return st;
}

G_DEFINE_TYPE(GIOStream, g_io_stream, G_TYPE_OBJECT)

static void g_io_stream_class_init(GIOStreamClass *klass)
{
	(void)klass;
}

static void g_io_stream_init(GIOStream *self)
{
	(void)self;
}

GInputStream *g_io_stream_get_input_stream(GIOStream *stream)
{
	if (!stream)
		return NULL;
	GIOStreamClass *klass = G_IO_STREAM_GET_CLASS(stream);
	return klass && klass->get_input_stream ? klass->get_input_stream(stream) : NULL;
}

GOutputStream *g_io_stream_get_output_stream(GIOStream *stream)
{
	if (!stream)
		return NULL;
	GIOStreamClass *klass = G_IO_STREAM_GET_CLASS(stream);
	return klass && klass->get_output_stream ? klass->get_output_stream(stream) : NULL;
}

gboolean g_io_stream_is_closed(GIOStream *stream)
{
	if (!stream)
		return TRUE;
	DTKIOStreamState *st = dtk_io_stream_state(stream, FALSE);
	if (st && st->closed)
		return TRUE;
	GInputStream *in = g_io_stream_get_input_stream(stream);
	GOutputStream *out = g_io_stream_get_output_stream(stream);
	if (!in && !out)
		return FALSE;
	if (in && !g_input_stream_is_closed(in))
		return FALSE;
	if (out && !g_output_stream_is_closed(out))
		return FALSE;
	return TRUE;
}

gboolean g_io_stream_has_pending(GIOStream *stream)
{
	if (!stream)
		return FALSE;
	DTKIOStreamState *st = dtk_io_stream_state(stream, FALSE);
	return st ? st->pending : FALSE;
}

gboolean g_io_stream_set_pending(GIOStream *stream, GError **error)
{
	if (!stream)
		return FALSE;
	DTKIOStreamState *st = dtk_io_stream_state(stream, TRUE);
	if (st->pending) {
		if (error && !*error)
			g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_PENDING,
					    "Stream already has a pending operation");
		return FALSE;
	}
	st->pending = TRUE;
	return TRUE;
}

void g_io_stream_clear_pending(GIOStream *stream)
{
	if (!stream)
		return;
	DTKIOStreamState *st = dtk_io_stream_state(stream, TRUE);
	st->pending = FALSE;
}

static gboolean dtk_io_stream_default_close(GIOStream *stream, GCancellable *cancellable,
					    GError **error)
{
	GInputStream *in = g_io_stream_get_input_stream(stream);
	GOutputStream *out = g_io_stream_get_output_stream(stream);
	gboolean ok = TRUE;
	GError *local = NULL;
	if (in && !g_input_stream_close(in, cancellable, &local)) {
		ok = FALSE;
		if (error && !*error)
			g_propagate_error(error, local);
		else
			g_clear_error(&local);
	}
	if (out && !g_output_stream_close(out, cancellable, &local)) {
		ok = FALSE;
		if (error && !*error)
			g_propagate_error(error, local);
		else
			g_clear_error(&local);
	}
	if (ok) {
		DTKIOStreamState *st = dtk_io_stream_state(stream, TRUE);
		st->closed = TRUE;
	}
	return ok;
}

gboolean g_io_stream_close(GIOStream *stream, GCancellable *cancellable, GError **error)
{
	if (!stream) {
		if (error && !*error)
			g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT,
					    "stream is NULL");
		return FALSE;
	}
	if (g_cancellable_set_error_if_cancelled(cancellable, error))
		return FALSE;
	DTKIOStreamState *st = dtk_io_stream_state(stream, TRUE);
	if (st->closed)
		return TRUE;
	GIOStreamClass *klass = G_IO_STREAM_GET_CLASS(stream);
	gboolean ok;
	if (klass && klass->close_fn)
		ok = klass->close_fn(stream, cancellable, error);
	else
		ok = dtk_io_stream_default_close(stream, cancellable, error);
	if (ok)
		st->closed = TRUE;
	return ok;
}

typedef struct {
	GIOStream *stream;
} DTKIOStreamCloseData;

static void dtk_io_stream_close_worker(GTask *task, gpointer source, gpointer data,
				       GCancellable *cancellable)
{
	(void)source; (void)data;
	GError *error = NULL;
	if (g_io_stream_close(G_IO_STREAM(task ? g_task_get_source_object(task) : NULL),
			      cancellable, &error))
		g_task_return_boolean(task, TRUE);
	else
		g_task_return_error(task, error);
}

void g_io_stream_close_async(GIOStream *stream, int io_priority, GCancellable *cancellable,
			     GAsyncReadyCallback callback, gpointer user_data)
{
	if (!stream) {
		g_task_report_new_error(NULL, callback, user_data, g_io_stream_close_async,
					G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT, "stream is NULL");
		return;
	}
	DTKIOStreamState *st = dtk_io_stream_state(stream, TRUE);
	if (st->closed) {
		GTask *task = g_task_new(stream, cancellable, callback, user_data);
		g_task_set_source_tag(task, (gpointer)g_io_stream_close_async);
		g_task_return_boolean(task, TRUE);
		g_object_unref(task);
		return;
	}
	GIOStreamClass *klass = G_IO_STREAM_GET_CLASS(stream);
	if (klass && klass->close_async) {
		klass->close_async(stream, io_priority, cancellable, callback, user_data);
		return;
	}
	GTask *task = g_task_new(stream, cancellable, callback, user_data);
	g_task_set_priority(task, io_priority);
	g_task_set_source_tag(task, (gpointer)g_io_stream_close_async);
	g_task_run_in_thread(task, dtk_io_stream_close_worker);
	g_object_unref(task);
}

gboolean g_io_stream_close_finish(GIOStream *stream, GAsyncResult *result, GError **error)
{
	if (!stream || !result) {
		if (error && !*error)
			g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT,
					    "Invalid arguments");
		return FALSE;
	}
	GIOStreamClass *klass = G_IO_STREAM_GET_CLASS(stream);
	if (klass && klass->close_finish)
		return klass->close_finish(stream, result, error);
	if (!g_task_is_valid(result, stream)) {
		if (error && !*error)
			g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT,
					    "Invalid async result");
		return FALSE;
	}
	return g_task_propagate_boolean((GTask *)result, error);
}

typedef struct {
	GIOStream *s1;
	GIOStream *s2;
	GIOStreamSpliceFlags flags;
} DTKIOStreamSpliceData;

static void dtk_io_stream_splice_free(gpointer p)
{
	DTKIOStreamSpliceData *d = p;
	g_clear_object(&d->s1);
	g_clear_object(&d->s2);
	g_free(d);
}

static void dtk_io_stream_splice_worker(GTask *task, gpointer source, gpointer data,
					GCancellable *cancellable)
{
	(void)source;
	DTKIOStreamSpliceData *d = data;
	GInputStream *in1 = g_io_stream_get_input_stream(d->s1);
	GOutputStream *out2 = g_io_stream_get_output_stream(d->s2);
	GInputStream *in2 = g_io_stream_get_input_stream(d->s2);
	GOutputStream *out1 = g_io_stream_get_output_stream(d->s1);
	GError *error = NULL;
	gssize total = 0;
	if (in1 && out2) {
		gssize n = g_output_stream_splice(out2, in1, (GOutputStreamSpliceFlags)d->flags, cancellable, &error);
		if (n < 0) { g_task_return_error(task, error); return; }
		total += n;
	}
	if (in2 && out1) {
		gssize n = g_output_stream_splice(out1, in2, (GOutputStreamSpliceFlags)d->flags, cancellable, &error);
		if (n < 0) { g_task_return_error(task, error); return; }
		total += n;
	}
	g_task_return_int(task, total);
}

void g_io_stream_splice_async(GIOStream *stream1, GIOStream *stream2, GIOStreamSpliceFlags flags,
			      int io_priority, GCancellable *cancellable,
			      GAsyncReadyCallback callback, gpointer user_data)
{
	if (!stream1 || !stream2) {
		g_task_report_new_error(NULL, callback, user_data, g_io_stream_splice_async,
					G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT,
					"stream is NULL");
		return;
	}
	GTask *task = g_task_new(stream1, cancellable, callback, user_data);
	g_task_set_priority(task, io_priority);
	g_task_set_source_tag(task, (gpointer)g_io_stream_splice_async);
	DTKIOStreamSpliceData *d = g_new0(DTKIOStreamSpliceData, 1);
	d->s1 = g_object_ref(stream1);
	d->s2 = g_object_ref(stream2);
	d->flags = flags;
	g_task_set_task_data(task, d, dtk_io_stream_splice_free);
	g_task_run_in_thread(task, dtk_io_stream_splice_worker);
	g_object_unref(task);
}

gboolean g_io_stream_splice_finish(GAsyncResult *result, GError **error)
{
	if (!result || !g_task_is_valid(result, NULL)) {
		if (error && !*error)
			g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT,
					    "Invalid result");
		return FALSE;
	}
	gssize n = g_task_propagate_int((GTask *)result, error);
	return n >= 0;
}

/* ------------------------------------------------------------------ */
/* Pending state for GInputStream/GOutputStream                         */
/* ------------------------------------------------------------------ */

static GQuark dtk_stream_pending_quark(void)
{
	static GQuark q;
	if (!q)
		q = g_quark_from_static_string("dtk-stream-pending");
	return q;
}

static gboolean dtk_stream_set_pending(gpointer stream, GError **error)
{
	if (g_object_get_qdata(G_OBJECT(stream), dtk_stream_pending_quark()) != NULL) {
		if (error && !*error)
			g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_PENDING,
					    "Stream operation already pending");
		return FALSE;
	}
	g_object_set_qdata(G_OBJECT(stream), dtk_stream_pending_quark(), GINT_TO_POINTER(1));
	return TRUE;
}

static void dtk_stream_clear_pending(gpointer stream)
{
	g_object_set_qdata(G_OBJECT(stream), dtk_stream_pending_quark(), NULL);
}

gboolean g_input_stream_set_pending(GInputStream *stream, GError **error)
{
	if (!stream)
		return FALSE;
	return dtk_stream_set_pending(stream, error);
}
void g_input_stream_clear_pending(GInputStream *stream)
{
	if (stream)
		dtk_stream_clear_pending(stream);
}
gboolean g_input_stream_has_pending(GInputStream *stream)
{
	if (!stream)
		return FALSE;
	return g_object_get_qdata(G_OBJECT(stream), dtk_stream_pending_quark()) != NULL;
}
gboolean g_output_stream_set_pending(GOutputStream *stream, GError **error)
{
	if (!stream)
		return FALSE;
	return dtk_stream_set_pending(stream, error);
}
void g_output_stream_clear_pending(GOutputStream *stream)
{
	if (stream)
		dtk_stream_clear_pending(stream);
}

/* ------------------------------------------------------------------ */
/* Filter streams                                                       */
/* ------------------------------------------------------------------ */

G_DEFINE_TYPE(GFilterInputStream, g_filter_input_stream, G_TYPE_INPUT_STREAM)

static gssize dtk_filter_input_read(GInputStream *stream, void *buffer, gsize count,
				    GCancellable *cancellable, GError **error)
{
	GFilterInputStream *self = G_FILTER_INPUT_STREAM(stream);
	if (!self->base_stream) {
		g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_NOT_CONNECTED,
				    "Filter stream has no base stream");
		return -1;
	}
	return g_input_stream_read(self->base_stream, buffer, count, cancellable, error);
}

static gssize dtk_filter_input_skip(GInputStream *stream, gsize count, GCancellable *cancellable,
				    GError **error)
{
	GFilterInputStream *self = G_FILTER_INPUT_STREAM(stream);
	if (!self->base_stream)
		return -1;
	return g_input_stream_skip(self->base_stream, count, cancellable, error);
}

static gboolean dtk_filter_input_close(GInputStream *stream, GCancellable *cancellable,
				       GError **error)
{
	GFilterInputStream *self = G_FILTER_INPUT_STREAM(stream);
	if (!self->base_stream || !self->close_base_stream)
		return TRUE;
	return g_input_stream_close(self->base_stream, cancellable, error);
}

static void g_filter_input_stream_set_property(GObject *object, guint id, const GValue *value,
					       GParamSpec *pspec)
{
	(void)pspec;
	GFilterInputStream *self = G_FILTER_INPUT_STREAM(object);
	switch (id) {
	case 1: {
		GInputStream *base = g_value_get_object(value);
		if (base) g_object_ref(base);
		g_clear_object(&self->base_stream);
		self->base_stream = base;
		break;
	}
	case 2: self->close_base_stream = g_value_get_boolean(value); break;
	default: G_OBJECT_WARN_INVALID_PROPERTY_ID(object, id, pspec); break;
	}
}

static void g_filter_input_stream_get_property(GObject *object, guint id, GValue *value,
					       GParamSpec *pspec)
{
	(void)pspec;
	GFilterInputStream *self = G_FILTER_INPUT_STREAM(object);
	switch (id) {
	case 1: g_value_set_object(value, self->base_stream); break;
	case 2: g_value_set_boolean(value, self->close_base_stream); break;
	default: G_OBJECT_WARN_INVALID_PROPERTY_ID(object, id, pspec); break;
	}
}

static void g_filter_input_stream_finalize(GObject *object)
{
	GFilterInputStream *self = G_FILTER_INPUT_STREAM(object);
	g_clear_object(&self->base_stream);
	G_OBJECT_CLASS(g_filter_input_stream_parent_class)->finalize(object);
}

static void g_filter_input_stream_class_init(GFilterInputStreamClass *klass)
{
	GObjectClass *oc = G_OBJECT_CLASS(klass);
	GInputStreamClass *ic = G_INPUT_STREAM_CLASS(klass);
	oc->set_property = g_filter_input_stream_set_property;
	oc->get_property = g_filter_input_stream_get_property;
	oc->finalize = g_filter_input_stream_finalize;
	ic->read_fn = dtk_filter_input_read;
	ic->skip_fn = dtk_filter_input_skip;
	ic->close_fn = dtk_filter_input_close;
	g_object_class_install_property(oc, 1, g_param_spec_object("base-stream", "Base stream",
		"The underlying base stream", G_TYPE_INPUT_STREAM,
		G_PARAM_READWRITE | G_PARAM_CONSTRUCT_ONLY | G_PARAM_STATIC_STRINGS));
	g_object_class_install_property(oc, 2, g_param_spec_boolean("close-base-stream",
		"Close base stream", "Whether to close the base stream when closing",
		TRUE, G_PARAM_READWRITE | G_PARAM_CONSTRUCT_ONLY | G_PARAM_STATIC_STRINGS));
}

static void g_filter_input_stream_init(GFilterInputStream *self)
{
	self->base_stream = NULL;
	self->close_base_stream = TRUE;
}

GInputStream *g_filter_input_stream_get_base_stream(GFilterInputStream *stream)
{
	return stream ? stream->base_stream : NULL;
}
gboolean g_filter_input_stream_get_close_base_stream(GFilterInputStream *stream)
{
	return stream ? stream->close_base_stream : FALSE;
}
void g_filter_input_stream_set_close_base_stream(GFilterInputStream *stream, gboolean close_base)
{
	if (stream)
		stream->close_base_stream = close_base;
}

G_DEFINE_TYPE(GFilterOutputStream, g_filter_output_stream, G_TYPE_OUTPUT_STREAM)

static gssize dtk_filter_output_write(GOutputStream *stream, const void *buffer, gsize count,
				      GCancellable *cancellable, GError **error)
{
	GFilterOutputStream *self = G_FILTER_OUTPUT_STREAM(stream);
	if (!self->base_stream) {
		g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_NOT_CONNECTED,
				    "Filter stream has no base stream");
		return -1;
	}
	return g_output_stream_write(self->base_stream, buffer, count, cancellable, error);
}

static gboolean dtk_filter_output_flush(GOutputStream *stream, GCancellable *cancellable,
					GError **error)
{
	GFilterOutputStream *self = G_FILTER_OUTPUT_STREAM(stream);
	if (!self->base_stream)
		return TRUE;
	return g_output_stream_flush(self->base_stream, cancellable, error);
}

static gboolean dtk_filter_output_close(GOutputStream *stream, GCancellable *cancellable,
					GError **error)
{
	GFilterOutputStream *self = G_FILTER_OUTPUT_STREAM(stream);
	if (!self->base_stream || !self->close_base_stream)
		return TRUE;
	return g_output_stream_close(self->base_stream, cancellable, error);
}

static void g_filter_output_stream_set_property(GObject *object, guint id, const GValue *value,
						GParamSpec *pspec)
{
	(void)pspec;
	GFilterOutputStream *self = G_FILTER_OUTPUT_STREAM(object);
	switch (id) {
	case 1: {
		GOutputStream *base = g_value_get_object(value);
		if (base) g_object_ref(base);
		g_clear_object(&self->base_stream);
		self->base_stream = base;
		break;
	}
	case 2: self->close_base_stream = g_value_get_boolean(value); break;
	default: G_OBJECT_WARN_INVALID_PROPERTY_ID(object, id, pspec); break;
	}
}

static void g_filter_output_stream_get_property(GObject *object, guint id, GValue *value,
						GParamSpec *pspec)
{
	(void)pspec;
	GFilterOutputStream *self = G_FILTER_OUTPUT_STREAM(object);
	switch (id) {
	case 1: g_value_set_object(value, self->base_stream); break;
	case 2: g_value_set_boolean(value, self->close_base_stream); break;
	default: G_OBJECT_WARN_INVALID_PROPERTY_ID(object, id, pspec); break;
	}
}

static void g_filter_output_stream_finalize(GObject *object)
{
	GFilterOutputStream *self = G_FILTER_OUTPUT_STREAM(object);
	g_clear_object(&self->base_stream);
	G_OBJECT_CLASS(g_filter_output_stream_parent_class)->finalize(object);
}

static void g_filter_output_stream_class_init(GFilterOutputStreamClass *klass)
{
	GObjectClass *oc = G_OBJECT_CLASS(klass);
	GOutputStreamClass *out = G_OUTPUT_STREAM_CLASS(klass);
	oc->set_property = g_filter_output_stream_set_property;
	oc->get_property = g_filter_output_stream_get_property;
	oc->finalize = g_filter_output_stream_finalize;
	out->write_fn = dtk_filter_output_write;
	out->flush = dtk_filter_output_flush;
	out->close_fn = dtk_filter_output_close;
	g_object_class_install_property(oc, 1, g_param_spec_object("base-stream", "Base stream",
		"The underlying base stream", G_TYPE_OUTPUT_STREAM,
		G_PARAM_READWRITE | G_PARAM_CONSTRUCT_ONLY | G_PARAM_STATIC_STRINGS));
	g_object_class_install_property(oc, 2, g_param_spec_boolean("close-base-stream",
		"Close base stream", "Whether to close the base stream when closing",
		TRUE, G_PARAM_READWRITE | G_PARAM_CONSTRUCT_ONLY | G_PARAM_STATIC_STRINGS));
}

static void g_filter_output_stream_init(GFilterOutputStream *self)
{
	self->base_stream = NULL;
	self->close_base_stream = TRUE;
}

GOutputStream *g_filter_output_stream_get_base_stream(GFilterOutputStream *stream)
{
	return stream ? stream->base_stream : NULL;
}
gboolean g_filter_output_stream_get_close_base_stream(GFilterOutputStream *stream)
{
	return stream ? stream->close_base_stream : FALSE;
}
void g_filter_output_stream_set_close_base_stream(GFilterOutputStream *stream, gboolean close_base)
{
	if (stream)
		stream->close_base_stream = close_base;
}

/* ------------------------------------------------------------------ */
/* GConverter interface and streams                                     */
/* ------------------------------------------------------------------ */

static void g_converter_default_init(GConverterInterface *iface)
{
	(void)iface;
}
G_DEFINE_INTERFACE(GConverter, g_converter, G_TYPE_OBJECT)

GConverterResult g_converter_convert(GConverter *converter, const void *inbuf, gsize inbuf_size,
				     void *outbuf, gsize outbuf_size, GConverterFlags flags,
				     gsize *bytes_read, gsize *bytes_written, GError **error)
{
	if (bytes_read) *bytes_read = 0;
	if (bytes_written) *bytes_written = 0;
	if (!converter) {
		if (error && !*error)
			g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT,
					    "converter is NULL");
		return G_CONVERTER_ERROR;
	}
	GConverterIface *iface = G_CONVERTER_GET_IFACE(converter);
	if (!iface || !iface->convert) {
		if (error && !*error)
			g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_NOT_SUPPORTED,
					    "Converter does not implement convert");
		return G_CONVERTER_ERROR;
	}
	return iface->convert(converter, inbuf, inbuf_size, outbuf, outbuf_size, flags,
			      bytes_read, bytes_written, error);
}

void g_converter_reset(GConverter *converter)
{
	if (!converter)
		return;
	GConverterIface *iface = G_CONVERTER_GET_IFACE(converter);
	if (iface && iface->reset)
		iface->reset(converter);
}

GBytes *g_converter_convert_bytes(GConverter *converter, GBytes *bytes, GError **error)
{
	if (!converter || !bytes) {
		if (error && !*error)
			g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT,
					    "Invalid arguments");
		return NULL;
	}
	gsize in_size = 0;
	const guint8 *in_data = g_bytes_get_data(bytes, &in_size);
	GByteArray *out = g_byte_array_new();
	gsize consumed_total = 0;
	guint8 *outbuf = g_malloc(4096);
	for (;;) {
		gsize consumed = 0, produced = 0;
		GConverterFlags flags = consumed_total >= in_size ? G_CONVERTER_INPUT_AT_END : 0;
		GConverterResult r = g_converter_convert(converter, in_data + consumed_total,
							 in_size - consumed_total, outbuf,
							 4096, flags, &consumed, &produced,
							 error);
		if (r == G_CONVERTER_ERROR) {
			g_free(outbuf);
			g_byte_array_unref(out);
			return NULL;
		}
		if (produced)
			g_byte_array_append(out, outbuf, (guint)produced);
		consumed_total += consumed;
		if (r == G_CONVERTER_FINISHED || r == G_CONVERTER_FLUSHED)
			break;
		if (consumed == 0 && produced == 0) {
			if (consumed_total >= in_size)
				break;
			break;
		}
	}
	g_free(outbuf);
	gsize len = out->len;
	guint8 *data = g_byte_array_free(out, FALSE);
	return g_bytes_new_take(data, len);
}

/* --- GConverterInputStream --- */
typedef struct {
	GConverter *converter;
	guint8 *inbuf;
	gsize inlen;
	gsize incap;
	gboolean eof;
	gboolean finished;
	gboolean closed;
} DTKConverterInputStreamPriv;

G_DEFINE_TYPE(GConverterInputStream, g_converter_input_stream, G_TYPE_FILTER_INPUT_STREAM)

static void g_converter_input_stream_finalize(GObject *object)
{
	GConverterInputStream *self = (GConverterInputStream *)object;
	DTKConverterInputStreamPriv *priv = self->priv;
	if (priv) {
		g_clear_object(&priv->converter);
		g_free(priv->inbuf);
		g_free(priv);
		self->priv = NULL;
	}
	G_OBJECT_CLASS(g_converter_input_stream_parent_class)->finalize(object);
}

static gssize dtk_converter_input_skip(GInputStream *stream, gsize count, GCancellable *cancellable,
					GError **error);

static gssize dtk_converter_input_read(GInputStream *stream, void *buffer, gsize count,
				       GCancellable *cancellable, GError **error)
{
	GConverterInputStream *self = G_CONVERTER_INPUT_STREAM(stream);
	DTKConverterInputStreamPriv *priv = self->priv;
	if (!priv || !priv->converter) {
		g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_NOT_CONNECTED,
				    "Converter input stream has no converter");
		return -1;
	}
	if (priv->closed) {
		g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_CLOSED, "Stream is closed");
		return -1;
	}
	if (count == 0)
		return 0;
	if (g_cancellable_set_error_if_cancelled(cancellable, error))
		return -1;
	for (guint guard = 0; guard < 1024; guard++) {
		if (priv->finished) {
			if (priv->inlen == 0)
				return 0;
		}
		if (priv->inlen == 0 && !priv->eof) {
			if (priv->incap < 4096) {
				priv->incap = 4096;
				priv->inbuf = g_realloc(priv->inbuf, priv->incap);
			}
			gssize n = g_input_stream_read(self->parent_instance.base_stream, priv->inbuf,
						       4096, cancellable, error);
			if (n < 0)
				return -1;
			if (n == 0)
				priv->eof = TRUE;
			else
				priv->inlen = (gsize)n;
		}
		GConverterFlags flags = 0;
		if (priv->eof && priv->inlen == 0)
			flags |= G_CONVERTER_INPUT_AT_END;
		gsize consumed = 0, produced = 0;
		GConverterResult r = g_converter_convert(priv->converter, priv->inbuf, priv->inlen,
							 buffer, count, flags, &consumed,
							 &produced, error);
		if (r == G_CONVERTER_ERROR)
			return -1;
		if (consumed > priv->inlen) {
			g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_INVALID_DATA,
					    "Converter reported consuming too much input");
			return -1;
		}
		if (produced > count) {
			g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_INVALID_DATA,
					    "Converter reported writing too much output");
			return -1;
		}
		if (consumed > 0) {
			priv->inlen -= consumed;
			if (priv->inlen > 0)
				memmove(priv->inbuf, priv->inbuf + consumed, priv->inlen);
		}
		if (r == G_CONVERTER_FINISHED)
			priv->finished = TRUE;
		if (produced > 0)
			return (gssize)produced;
		if (r == G_CONVERTER_FINISHED) {
			if (priv->inlen == 0 && priv->eof)
				return 0;
			continue;
		}
		if (priv->eof && priv->inlen == 0 && consumed == 0)
			return 0;
		if (consumed == 0 && !priv->eof)
			continue;
		if (consumed == 0 && priv->inlen > 0 && priv->eof) {
			g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_PARTIAL_INPUT,
					    "Truncated input for converter");
			return -1;
		}
	}
	if (error && !*error)
		g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_FAILED,
				    "Converter made no progress");
	return -1;
}

static gssize dtk_converter_input_skip(GInputStream *stream, gsize count, GCancellable *cancellable,
				       GError **error)
{
	guint8 tmp[4096];
	gsize done = 0;
	while (done < count) {
		gsize want = count - done < sizeof(tmp) ? count - done : sizeof(tmp);
		gssize n = g_input_stream_read(stream, tmp, want, cancellable, error);
		if (n < 0)
			return done > 0 ? (gssize)done : -1;
		if (n == 0)
			break;
		done += (gsize)n;
	}
	return (gssize)done;
}

static gboolean dtk_converter_input_close(GInputStream *stream, GCancellable *cancellable,
					  GError **error)
{
	GConverterInputStream *self = G_CONVERTER_INPUT_STREAM(stream);
	DTKConverterInputStreamPriv *priv = self->priv;
	if (priv)
		priv->closed = TRUE;
	if (self->parent_instance.base_stream && self->parent_instance.close_base_stream)
		return g_input_stream_close(self->parent_instance.base_stream, cancellable, error);
	return TRUE;
}

static void g_converter_input_stream_set_property(GObject *object, guint id, const GValue *value,
						  GParamSpec *pspec)
{
	(void)pspec;
	GConverterInputStream *self = G_CONVERTER_INPUT_STREAM(object);
	DTKConverterInputStreamPriv *priv = self->priv;
	if (id == 100) {
		GConverter *c = g_value_get_object(value);
		if (c) g_object_ref(c);
		g_clear_object(&priv->converter);
		priv->converter = c;
	} else {
		G_OBJECT_CLASS(g_converter_input_stream_parent_class)->set_property(object, id, value, pspec);
	}
}

static void g_converter_input_stream_get_property(GObject *object, guint id, GValue *value,
						  GParamSpec *pspec)
{
	(void)pspec;
	GConverterInputStream *self = G_CONVERTER_INPUT_STREAM(object);
	DTKConverterInputStreamPriv *priv = self->priv;
	if (id == 100)
		g_value_set_object(value, priv->converter);
	else
		G_OBJECT_CLASS(g_converter_input_stream_parent_class)->get_property(object, id, value, pspec);
}

static void g_converter_input_stream_class_init(GConverterInputStreamClass *klass)
{
	GObjectClass *oc = G_OBJECT_CLASS(klass);
	GInputStreamClass *ic = G_INPUT_STREAM_CLASS(klass);
	oc->finalize = g_converter_input_stream_finalize;
	oc->set_property = g_converter_input_stream_set_property;
	oc->get_property = g_converter_input_stream_get_property;
	ic->read_fn = dtk_converter_input_read;
	ic->skip_fn = dtk_converter_input_skip;
	ic->close_fn = dtk_converter_input_close;
	g_object_class_install_property(oc, 100, g_param_spec_object("converter", "Converter",
		"The converter", G_TYPE_CONVERTER,
		G_PARAM_READWRITE | G_PARAM_CONSTRUCT_ONLY | G_PARAM_STATIC_STRINGS));
}

static void g_converter_input_stream_init(GConverterInputStream *self)
{
	self->priv = g_new0(DTKConverterInputStreamPriv, 1);
}

GInputStream *g_converter_input_stream_new(GInputStream *base_stream, GConverter *converter)
{
	if (!base_stream || !converter) {
		g_warning("g_converter_input_stream_new: invalid arguments");
		return NULL;
	}
	return g_object_new(G_TYPE_CONVERTER_INPUT_STREAM, "base-stream", base_stream,
			    "converter", converter, NULL);
}

GConverter *g_converter_input_stream_get_converter(GConverterInputStream *stream)
{
	if (!stream || !stream->priv)
		return NULL;
	return ((DTKConverterInputStreamPriv *)stream->priv)->converter;
}

/* --- GConverterOutputStream --- */
typedef struct {
	GConverter *converter;
	gboolean closed;
} DTKConverterOutputStreamPriv;

G_DEFINE_TYPE(GConverterOutputStream, g_converter_output_stream, G_TYPE_FILTER_OUTPUT_STREAM)

static void g_converter_output_stream_finalize(GObject *object)
{
	GConverterOutputStream *self = (GConverterOutputStream *)object;
	DTKConverterOutputStreamPriv *priv = self->priv;
	if (priv) {
		g_clear_object(&priv->converter);
		g_free(priv);
		self->priv = NULL;
	}
	G_OBJECT_CLASS(g_converter_output_stream_parent_class)->finalize(object);
}

static gssize dtk_converter_output_write(GOutputStream *stream, const void *buffer, gsize count,
					 GCancellable *cancellable, GError **error)
{
	GConverterOutputStream *self = G_CONVERTER_OUTPUT_STREAM(stream);
	DTKConverterOutputStreamPriv *priv = self->priv;
	if (!priv || !priv->converter || !self->parent_instance.base_stream) {
		g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_NOT_CONNECTED,
				    "Converter output stream is not connected");
		return -1;
	}
	if (priv->closed) {
		g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_CLOSED, "Stream is closed");
		return -1;
	}
	if (count == 0)
		return 0;
	gsize consumed_total = 0;
	guint8 outbuf[4096];
	const guint8 *in = buffer;
	for (guint guard = 0; guard < 100000 && consumed_total < count; guard++) {
		gsize consumed = 0, produced = 0;
		GConverterResult r = g_converter_convert(priv->converter, in + consumed_total,
							 count - consumed_total, outbuf,
							 sizeof(outbuf), 0, &consumed,
							 &produced, error);
		if (r == G_CONVERTER_ERROR)
			return -1;
		if (consumed > count - consumed_total) {
			g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_INVALID_DATA,
					    "Converter consumed too much input");
			return -1;
		}
		consumed_total += consumed;
		if (produced > 0) {
			gsize written = 0;
			if (!g_output_stream_write_all(self->parent_instance.base_stream, outbuf,
						       produced, &written, cancellable, error))
				return -1;
		}
		if (consumed == 0 && produced == 0) {
			g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_FAILED,
					    "Converter made no progress");
			return -1;
		}
	}
	return (gssize)consumed_total;
}

static gboolean dtk_converter_output_flush(GOutputStream *stream, GCancellable *cancellable,
					   GError **error)
{
	GConverterOutputStream *self = G_CONVERTER_OUTPUT_STREAM(stream);
	DTKConverterOutputStreamPriv *priv = self->priv;
	if (!priv || !priv->converter || !self->parent_instance.base_stream)
		return TRUE;
	guint8 outbuf[4096];
	for (guint guard = 0; guard < 1024; guard++) {
		gsize consumed = 0, produced = 0;
		GConverterResult r = g_converter_convert(priv->converter, NULL, 0, outbuf,
							 sizeof(outbuf), G_CONVERTER_FLUSH,
							 &consumed, &produced, error);
		if (r == G_CONVERTER_ERROR)
			return FALSE;
		if (produced > 0) {
			gsize written = 0;
			if (!g_output_stream_write_all(self->parent_instance.base_stream, outbuf,
						       produced, &written, cancellable, error))
				return FALSE;
		}
		if (r == G_CONVERTER_FLUSHED || (produced == 0 && consumed == 0))
			break;
	}
	return g_output_stream_flush(self->parent_instance.base_stream, cancellable, error);
}

static gboolean dtk_converter_output_close(GOutputStream *stream, GCancellable *cancellable,
					   GError **error)
{
	GConverterOutputStream *self = G_CONVERTER_OUTPUT_STREAM(stream);
	DTKConverterOutputStreamPriv *priv = self->priv;
	if (priv && !priv->closed && priv->converter &&
	    self->parent_instance.base_stream) {
		guint8 outbuf[4096];
		for (guint guard = 0; guard < 1024; guard++) {
			gsize consumed = 0, produced = 0;
			GConverterResult r = g_converter_convert(
				priv->converter, NULL, 0, outbuf, sizeof(outbuf),
				G_CONVERTER_INPUT_AT_END, &consumed, &produced, error);
			if (r == G_CONVERTER_ERROR)
				return FALSE;
			if (produced > 0) {
				gsize written = 0;
				if (!g_output_stream_write_all(self->parent_instance.base_stream,
							       outbuf, produced, &written,
							       cancellable, error))
					return FALSE;
			}
			if (r == G_CONVERTER_FINISHED ||
			    (consumed == 0 && produced == 0))
				break;
		}
	}
	if (priv)
		priv->closed = TRUE;
	if (self->parent_instance.base_stream && self->parent_instance.close_base_stream)
		return g_output_stream_close(self->parent_instance.base_stream, cancellable, error);
	return TRUE;
}

static void g_converter_output_stream_set_property(GObject *object, guint id, const GValue *value,
						   GParamSpec *pspec)
{
	(void)pspec;
	GConverterOutputStream *self = G_CONVERTER_OUTPUT_STREAM(object);
	DTKConverterOutputStreamPriv *priv = self->priv;
	if (id == 100) {
		GConverter *c = g_value_get_object(value);
		if (c) g_object_ref(c);
		g_clear_object(&priv->converter);
		priv->converter = c;
	} else {
		G_OBJECT_CLASS(g_converter_output_stream_parent_class)->set_property(object, id, value, pspec);
	}
}

static void g_converter_output_stream_get_property(GObject *object, guint id, GValue *value,
						   GParamSpec *pspec)
{
	(void)pspec;
	GConverterOutputStream *self = G_CONVERTER_OUTPUT_STREAM(object);
	DTKConverterOutputStreamPriv *priv = self->priv;
	if (id == 100)
		g_value_set_object(value, priv->converter);
	else
		G_OBJECT_CLASS(g_converter_output_stream_parent_class)->get_property(object, id, value, pspec);
}

static void g_converter_output_stream_class_init(GConverterOutputStreamClass *klass)
{
	GObjectClass *oc = G_OBJECT_CLASS(klass);
	GOutputStreamClass *out = G_OUTPUT_STREAM_CLASS(klass);
	oc->finalize = g_converter_output_stream_finalize;
	oc->set_property = g_converter_output_stream_set_property;
	oc->get_property = g_converter_output_stream_get_property;
	out->write_fn = dtk_converter_output_write;
	out->flush = dtk_converter_output_flush;
	out->close_fn = dtk_converter_output_close;
	g_object_class_install_property(oc, 100, g_param_spec_object("converter", "Converter",
		"The converter", G_TYPE_CONVERTER,
		G_PARAM_READWRITE | G_PARAM_CONSTRUCT_ONLY | G_PARAM_STATIC_STRINGS));
}

static void g_converter_output_stream_init(GConverterOutputStream *self)
{
	self->priv = g_new0(DTKConverterOutputStreamPriv, 1);
}

GOutputStream *g_converter_output_stream_new(GOutputStream *base_stream, GConverter *converter)
{
	if (!base_stream || !converter) {
		g_warning("g_converter_output_stream_new: invalid arguments");
		return NULL;
	}
	return g_object_new(G_TYPE_CONVERTER_OUTPUT_STREAM, "base-stream", base_stream,
			    "converter", converter, NULL);
}

GConverter *g_converter_output_stream_get_converter(GConverterOutputStream *stream)
{
	if (!stream || !stream->priv)
		return NULL;
	return ((DTKConverterOutputStreamPriv *)stream->priv)->converter;
}

/* ------------------------------------------------------------------ */
/* GZlibCompressor / GZlibDecompressor                                  */
/* ------------------------------------------------------------------ */

typedef struct {
	GZlibCompressorFormat format;
	mz_stream z;
	gboolean initialized;
	gboolean finished;
	GFileInfo *file_info;
	int level;
	int os;
	/* Gzip wrapper state around a raw deflate stream. */
	guint8 *gzip_header;
	gsize gzip_header_len;
	gsize gzip_header_pos;
	guint8 gzip_trailer[8];
	gsize gzip_trailer_len;
	gsize gzip_trailer_pos;
	gboolean deflate_finished;
	gboolean finish_requested;
	guint32 crc;
	guint32 isize;
} DTKZlibCompressPriv;

enum {
	DTK_GZ_FIXED = 0,
	DTK_GZ_EXTRA_LEN,
	DTK_GZ_EXTRA,
	DTK_GZ_NAME,
	DTK_GZ_COMMENT,
	DTK_GZ_HCRC,
	DTK_GZ_DEFLATE,
	DTK_GZ_TRAILER,
	DTK_GZ_DONE
};

typedef struct {
	GZlibCompressorFormat format;
	mz_stream z;
	gboolean initialized;
	gboolean finished;
	GFileInfo *file_info;
	/* Gzip header/trailer parser state. */
	int gz_state;
	guint8 gz_fixed[10];
	gsize gz_fixed_len;
	guint8 gz_flags;
	guint8 gz_pending_flags;
	guint8 gz_field[2];
	gsize gz_field_len;
	guint16 gz_extra_len;
	guint16 gz_extra_read;
	guint32 gz_mtime;
	guint32 gz_header_crc;
	char gz_name[256];
	gsize gz_name_len;
	guint8 gz_trailer[8];
	gsize gz_trailer_len;
	guint32 gz_crc;
	guint32 gz_isize;
	gboolean inflate_called;
} DTKZlibDecompressPriv;

static guint32 dtk_zlib_le32(const guint8 *p)
{
	return (guint32)p[0] | ((guint32)p[1] << 8) |
	       ((guint32)p[2] << 16) | ((guint32)p[3] << 24);
}

static void dtk_zlib_put_le32(guint8 *p, guint32 v)
{
	p[0] = (guint8)(v & 0xff);
	p[1] = (guint8)((v >> 8) & 0xff);
	p[2] = (guint8)((v >> 16) & 0xff);
	p[3] = (guint8)((v >> 24) & 0xff);
}

/* -- GZlibCompressor -- */
static void dtk_zlib_compressor_iface_init(GConverterIface *iface);
G_DEFINE_TYPE_WITH_CODE(GZlibCompressor, g_zlib_compressor, G_TYPE_OBJECT,
			G_IMPLEMENT_INTERFACE(G_TYPE_CONVERTER, dtk_zlib_compressor_iface_init))

static void dtk_zlib_compressor_finalize(GObject *object)
{
	GZlibCompressor *self = (GZlibCompressor *)object;
	DTKZlibCompressPriv *priv = self->priv;
	if (priv) {
		if (priv->initialized)
			mz_deflateEnd(&priv->z);
		g_free(priv->gzip_header);
		g_clear_object(&priv->file_info);
		g_free(priv);
		self->priv = NULL;
	}
	G_OBJECT_CLASS(g_zlib_compressor_parent_class)->finalize(object);
}

static gboolean dtk_zlib_comp_build_header(DTKZlibCompressPriv *priv, GError **error)
{
	const gchar *name = NULL;
	gsize name_len = 0;
	guint32 mtime = 0;
	int level = priv->level < 0 ? MZ_DEFAULT_LEVEL : priv->level;
	if (priv->file_info) {
		name = g_file_info_get_name(priv->file_info);
		if (name)
			name_len = strlen(name);
		mtime = (guint32)g_file_info_get_attribute_uint64(priv->file_info,
								 "time::modified");
	}
	gsize len = 10 + (name_len ? name_len + 1 : 0);
	guint8 *h = g_try_malloc(len);
	if (!h) {
		if (error && !*error)
			g_set_error(error, G_IO_ERROR, G_IO_ERROR_FAILED,
				    "zlib deflate initialization failed (%d)", MZ_MEM_ERROR);
		return FALSE;
	}
	h[0] = 0x1f;
	h[1] = 0x8b;
	h[2] = 8;
	h[3] = name_len ? 0x08 : 0;
	dtk_zlib_put_le32(h + 4, mtime);
	h[8] = level == 9 ? 2 : (level == 1 ? 4 : 0);
	h[9] = (priv->os >= 0 && priv->os <= 255) ? (guint8)priv->os : 0x03;
	if (name_len) {
		memcpy(h + 10, name, name_len);
		h[10 + name_len] = 0;
	}
	g_free(priv->gzip_header);
	priv->gzip_header = h;
	priv->gzip_header_len = len;
	priv->gzip_header_pos = 0;
	return TRUE;
}

static gboolean dtk_zlib_comp_init_stream(DTKZlibCompressPriv *priv, GError **error)
{
	if (priv->initialized)
		return TRUE;
	memset(&priv->z, 0, sizeof(priv->z));
	/* Miniz's zlib-style API only wraps raw DEFLATE or the zlib format.
	 * The gzip header and trailer are emitted by hand around a raw stream. */
	int window_bits = (priv->format == G_ZLIB_COMPRESSOR_FORMAT_ZLIB) ? 15 : -15;
	int level = priv->level < 0 ? MZ_DEFAULT_LEVEL : priv->level;
	int rc = mz_deflateInit2(&priv->z, level, MZ_DEFLATED, window_bits, 8,
				 MZ_DEFAULT_STRATEGY);
	if (rc != MZ_OK) {
		if (error && !*error)
			g_set_error(error, G_IO_ERROR, G_IO_ERROR_FAILED,
				    "zlib deflate initialization failed (%d)", rc);
		return FALSE;
	}
	priv->initialized = TRUE;
	priv->deflate_finished = FALSE;
	priv->finish_requested = FALSE;
	priv->gzip_trailer_len = 0;
	priv->gzip_trailer_pos = 0;
	priv->crc = 0;
	priv->isize = 0;
	if (priv->format == G_ZLIB_COMPRESSOR_FORMAT_GZIP) {
		if (!dtk_zlib_comp_build_header(priv, error)) {
			mz_deflateEnd(&priv->z);
			priv->initialized = FALSE;
			return FALSE;
		}
	} else {
		g_clear_pointer(&priv->gzip_header, g_free);
		priv->gzip_header_len = 0;
		priv->gzip_header_pos = 0;
	}
	return TRUE;
}

static GConverterResult dtk_zlib_comp_convert(GConverter *converter, const void *inbuf,
					      gsize inbuf_size, void *outbuf, gsize outbuf_size,
					      GConverterFlags flags, gsize *bytes_read,
					      gsize *bytes_written, GError **error)
{
	GZlibCompressor *self = G_ZLIB_COMPRESSOR(converter);
	DTKZlibCompressPriv *priv = self->priv;
	if (bytes_read) *bytes_read = 0;
	if (bytes_written) *bytes_written = 0;
	if (!priv)
		return G_CONVERTER_ERROR;
	if (priv->finished)
		return G_CONVERTER_FINISHED;
	if (!dtk_zlib_comp_init_stream(priv, error))
		return G_CONVERTER_ERROR;

	gsize in_limit = inbuf_size > G_MAXUINT ? G_MAXUINT : inbuf_size;
	gsize out_limit = outbuf_size > G_MAXUINT ? G_MAXUINT : outbuf_size;
	const guint8 *in = inbuf ? inbuf : (const guint8 *)"";
	guint8 dummy_out = 0;
	guint8 *outp = outbuf ? outbuf : &dummy_out;
	gsize out_cap = outbuf ? out_limit : 0;
	gsize written = 0;
	gsize consumed = 0;

	/* Emit any pending gzip header bytes before feeding DEFLATE data. */
	if (priv->format == G_ZLIB_COMPRESSOR_FORMAT_GZIP &&
	    priv->gzip_header_pos < priv->gzip_header_len) {
		gsize avail = out_cap > written ? out_cap - written : 0;
		gsize rem = priv->gzip_header_len - priv->gzip_header_pos;
		gsize n = avail < rem ? avail : rem;
		if (n) {
			memcpy(outp + written, priv->gzip_header + priv->gzip_header_pos, n);
			written += n;
			priv->gzip_header_pos += n;
		}
		if (priv->gzip_header_pos < priv->gzip_header_len) {
			if (bytes_written) *bytes_written = written;
			return G_CONVERTER_CONVERTED;
		}
	}

	if (priv->format == G_ZLIB_COMPRESSOR_FORMAT_GZIP && priv->deflate_finished) {
		if (priv->gzip_trailer_len == 0) {
			dtk_zlib_put_le32(priv->gzip_trailer, priv->crc);
			dtk_zlib_put_le32(priv->gzip_trailer + 4, priv->isize);
			priv->gzip_trailer_len = 8;
			priv->gzip_trailer_pos = 0;
		}
		gsize avail = out_cap > written ? out_cap - written : 0;
		gsize rem = priv->gzip_trailer_len - priv->gzip_trailer_pos;
		gsize n = avail < rem ? avail : rem;
		if (n) {
			memcpy(outp + written, priv->gzip_trailer + priv->gzip_trailer_pos, n);
			written += n;
			priv->gzip_trailer_pos += n;
		}
		if (priv->gzip_trailer_pos < priv->gzip_trailer_len) {
			if (bytes_written) *bytes_written = written;
			return G_CONVERTER_CONVERTED;
		}
		priv->finished = TRUE;
		if (bytes_written) *bytes_written = written;
		return G_CONVERTER_FINISHED;
	}

	if (flags & G_CONVERTER_INPUT_AT_END)
		priv->finish_requested = TRUE;
	gsize avail_out = out_cap > written ? out_cap - written : 0;
	if (avail_out == 0 && (in_limit > 0 || priv->finish_requested || (flags & G_CONVERTER_FLUSH))) {
		/* No output space to advance the compressor; let the caller retry. */
		if (bytes_written) *bytes_written = written;
		return (flags & G_CONVERTER_FLUSH) && !priv->finish_requested ?
			G_CONVERTER_FLUSHED : G_CONVERTER_CONVERTED;
	}
	int flush = MZ_NO_FLUSH;
	if (priv->finish_requested)
		flush = MZ_FINISH;
	else if (flags & G_CONVERTER_FLUSH)
		flush = MZ_SYNC_FLUSH;
	priv->z.next_in = (const unsigned char *)(guintptr)in;
	priv->z.avail_in = (unsigned int)in_limit;
	priv->z.next_out = outbuf ? outp + written : &dummy_out;
	priv->z.avail_out = (unsigned int)avail_out;
	int rc = mz_deflate(&priv->z, flush);
	consumed = in_limit - priv->z.avail_in;
	gsize deflated = avail_out - priv->z.avail_out;
	written += deflated;
	if (priv->format == G_ZLIB_COMPRESSOR_FORMAT_GZIP && consumed) {
		priv->crc = (guint32)mz_crc32(priv->crc, in, consumed);
		priv->isize += (guint32)consumed;
	}
	if (bytes_read) *bytes_read = consumed;
	if (bytes_written) *bytes_written = written;
	if (rc == MZ_STREAM_END) {
		if (priv->format == G_ZLIB_COMPRESSOR_FORMAT_GZIP) {
			priv->deflate_finished = TRUE;
			dtk_zlib_put_le32(priv->gzip_trailer, priv->crc);
			dtk_zlib_put_le32(priv->gzip_trailer + 4, priv->isize);
			priv->gzip_trailer_len = 8;
			priv->gzip_trailer_pos = 0;
			gsize avail = out_cap > written ? out_cap - written : 0;
			gsize n = avail < 8 ? avail : 8;
			if (n) {
				memcpy(outp + written, priv->gzip_trailer, n);
				written += n;
				priv->gzip_trailer_pos = n;
			}
			if (bytes_written) *bytes_written = written;
			if (priv->gzip_trailer_pos < 8)
				return G_CONVERTER_CONVERTED;
			priv->finished = TRUE;
			return G_CONVERTER_FINISHED;
		}
		priv->finished = TRUE;
		return G_CONVERTER_FINISHED;
	}
	if (rc == MZ_BUF_ERROR) {
		if (deflated > 0 || consumed > 0)
			return G_CONVERTER_CONVERTED;
		if (flags & G_CONVERTER_FLUSH)
			return G_CONVERTER_FLUSHED;
		return G_CONVERTER_CONVERTED;
	}
	if (rc != MZ_OK) {
		if (error && !*error)
			g_set_error(error, G_IO_ERROR, G_IO_ERROR_FAILED,
				    "zlib deflate failed (%d)", rc);
		return G_CONVERTER_ERROR;
	}
	if ((flags & G_CONVERTER_FLUSH) && !priv->finish_requested &&
	    priv->z.avail_out > 0)
		return G_CONVERTER_FLUSHED;
	return G_CONVERTER_CONVERTED;
}

static void dtk_zlib_comp_reset(GConverter *converter)
{
	GZlibCompressor *self = G_ZLIB_COMPRESSOR(converter);
	DTKZlibCompressPriv *priv = self->priv;
	if (!priv)
		return;
	if (priv->initialized) {
		mz_deflateEnd(&priv->z);
		priv->initialized = FALSE;
	}
	priv->finished = FALSE;
	priv->deflate_finished = FALSE;
	priv->finish_requested = FALSE;
	priv->gzip_trailer_len = 0;
	priv->gzip_trailer_pos = 0;
	priv->gzip_header_pos = 0;
	priv->crc = 0;
	priv->isize = 0;
}

static void dtk_zlib_compressor_iface_init(GConverterIface *iface)
{
	iface->convert = dtk_zlib_comp_convert;
	iface->reset = dtk_zlib_comp_reset;
}

static void dtk_zlib_compressor_set_property(GObject *object, guint id, const GValue *value,
					     GParamSpec *pspec)
{
	(void)pspec;
	GZlibCompressor *self = G_ZLIB_COMPRESSOR(object);
	DTKZlibCompressPriv *priv = self->priv;
	if (id == 1) priv->format = g_value_get_enum(value);
	else if (id == 2) priv->level = g_value_get_int(value);
	else if (id == 3) priv->os = g_value_get_int(value);
	else if (id == 4) g_zlib_compressor_set_file_info(self, g_value_get_object(value));
	else G_OBJECT_WARN_INVALID_PROPERTY_ID(object, id, pspec);
}

static void dtk_zlib_compressor_get_property(GObject *object, guint id, GValue *value,
					     GParamSpec *pspec)
{
	(void)pspec;
	GZlibCompressor *self = G_ZLIB_COMPRESSOR(object);
	DTKZlibCompressPriv *priv = self->priv;
	if (id == 1) g_value_set_enum(value, priv->format);
	else if (id == 2) g_value_set_int(value, priv->level);
	else if (id == 3) g_value_set_int(value, priv->os);
	else if (id == 4) g_value_set_object(value, priv->file_info);
	else G_OBJECT_WARN_INVALID_PROPERTY_ID(object, id, pspec);
}

static void g_zlib_compressor_class_init(GZlibCompressorClass *klass)
{
	GObjectClass *oc = G_OBJECT_CLASS(klass);
	oc->finalize = dtk_zlib_compressor_finalize;
	oc->set_property = dtk_zlib_compressor_set_property;
	oc->get_property = dtk_zlib_compressor_get_property;
	g_object_class_install_property(oc, 1, g_param_spec_enum("format", "Format", "Compression format",
		G_TYPE_ZLIB_COMPRESSOR_FORMAT, G_ZLIB_COMPRESSOR_FORMAT_ZLIB,
		G_PARAM_READWRITE | G_PARAM_CONSTRUCT_ONLY | G_PARAM_STATIC_STRINGS));
	g_object_class_install_property(oc, 2, g_param_spec_int("level", "Level", "Compression level",
		-1, 9, -1, G_PARAM_READWRITE | G_PARAM_STATIC_STRINGS));
	g_object_class_install_property(oc, 3, g_param_spec_int("os", "OS", "Operating system",
		-1, 255, -1, G_PARAM_READWRITE | G_PARAM_STATIC_STRINGS));
	g_object_class_install_property(oc, 4, g_param_spec_object("file-info", "File info", "Gzip file info",
		G_TYPE_FILE_INFO, G_PARAM_READWRITE | G_PARAM_STATIC_STRINGS));
}

static void g_zlib_compressor_init(GZlibCompressor *self)
{
	self->priv = g_new0(DTKZlibCompressPriv, 1);
	DTKZlibCompressPriv *priv = self->priv;
	priv->format = G_ZLIB_COMPRESSOR_FORMAT_ZLIB;
	priv->level = -1;
	priv->os = -1;
}

GZlibCompressor *g_zlib_compressor_new(GZlibCompressorFormat format, int level)
{
	return g_object_new(G_TYPE_ZLIB_COMPRESSOR, "format", format, "level", level, NULL);
}
GFileInfo *g_zlib_compressor_get_file_info(GZlibCompressor *compressor)
{
	return compressor && compressor->priv ? ((DTKZlibCompressPriv *)compressor->priv)->file_info : NULL;
}
void g_zlib_compressor_set_file_info(GZlibCompressor *compressor, GFileInfo *file_info)
{
	if (!compressor || !compressor->priv)
		return;
	DTKZlibCompressPriv *priv = compressor->priv;
	if (file_info) g_object_ref(file_info);
	g_clear_object(&priv->file_info);
	priv->file_info = file_info;
	if (!priv->initialized) {
		g_free(priv->gzip_header);
		priv->gzip_header = NULL;
		priv->gzip_header_len = 0;
		priv->gzip_header_pos = 0;
	}
}
int g_zlib_compressor_get_os(GZlibCompressor *compressor)
{
	return compressor && compressor->priv ? ((DTKZlibCompressPriv *)compressor->priv)->os : -1;
}
void g_zlib_compressor_set_os(GZlibCompressor *compressor, int os)
{
	if (!compressor || !compressor->priv)
		return;
	if (os < -1 || os > 255)
		return;
	DTKZlibCompressPriv *priv = compressor->priv;
	priv->os = os;
	if (!priv->initialized) {
		g_free(priv->gzip_header);
		priv->gzip_header = NULL;
		priv->gzip_header_len = 0;
		priv->gzip_header_pos = 0;
	}
}

/* -- GZlibDecompressor -- */
static void dtk_zlib_decompressor_iface_init(GConverterIface *iface);
G_DEFINE_TYPE_WITH_CODE(GZlibDecompressor, g_zlib_decompressor, G_TYPE_OBJECT,
			G_IMPLEMENT_INTERFACE(G_TYPE_CONVERTER, dtk_zlib_decompressor_iface_init))

static void dtk_zlib_decompressor_finalize(GObject *object)
{
	GZlibDecompressor *self = (GZlibDecompressor *)object;
	DTKZlibDecompressPriv *priv = self->priv;
	if (priv) {
		if (priv->initialized)
			mz_inflateEnd(&priv->z);
		g_clear_object(&priv->file_info);
		g_free(priv);
		self->priv = NULL;
	}
	G_OBJECT_CLASS(g_zlib_decompressor_parent_class)->finalize(object);
}

static int dtk_zlib_gz_next_state(guint8 flags)
{
	if (flags & 0x04)
		return DTK_GZ_EXTRA_LEN;
	if (flags & 0x08)
		return DTK_GZ_NAME;
	if (flags & 0x10)
		return DTK_GZ_COMMENT;
	if (flags & 0x02)
		return DTK_GZ_HCRC;
	return DTK_GZ_DEFLATE;
}

static void dtk_zlib_decomp_set_file_info(DTKZlibDecompressPriv *priv)
{
	if (priv->file_info || priv->format != G_ZLIB_COMPRESSOR_FORMAT_GZIP)
		return;
	GFileInfo *fi = g_file_info_new();
	g_file_info_set_attribute_uint64(fi, "time::modified", priv->gz_mtime);
	if (priv->gz_name_len)
		g_file_info_set_attribute_string(fi, G_FILE_ATTRIBUTE_STANDARD_NAME,
						 priv->gz_name);
	priv->file_info = fi;
}

static gboolean dtk_zlib_decomp_gz_header_byte(DTKZlibDecompressPriv *priv, guint8 b)
{
	gboolean is_hcrc = (priv->gz_state == DTK_GZ_HCRC);
	if (!is_hcrc)
		priv->gz_header_crc = (guint32)mz_crc32(priv->gz_header_crc, &b, 1);
	switch (priv->gz_state) {
	case DTK_GZ_FIXED:
		priv->gz_fixed[priv->gz_fixed_len++] = b;
		if (priv->gz_fixed_len == 10) {
			const guint8 *h = priv->gz_fixed;
			if (h[0] != 0x1f || h[1] != 0x8b || h[2] != 8)
				return FALSE;
			if (h[3] & 0xe0)
				return FALSE;
			priv->gz_flags = h[3];
			priv->gz_pending_flags = h[3] & 0x1e;
			priv->gz_mtime = dtk_zlib_le32(h + 4);
			priv->gz_state = dtk_zlib_gz_next_state(priv->gz_pending_flags);
		}
		return TRUE;
	case DTK_GZ_EXTRA_LEN:
		priv->gz_field[priv->gz_field_len++] = b;
		if (priv->gz_field_len == 2) {
			priv->gz_extra_len = (guint16)(priv->gz_field[0] |
						       ((guint16)priv->gz_field[1] << 8));
			priv->gz_pending_flags &= ~0x04;
			priv->gz_field_len = 0;
			priv->gz_extra_read = 0;
			if (priv->gz_extra_len == 0)
				priv->gz_state = dtk_zlib_gz_next_state(priv->gz_pending_flags);
			else
				priv->gz_state = DTK_GZ_EXTRA;
		}
		return TRUE;
	case DTK_GZ_EXTRA:
		if (++priv->gz_extra_read == priv->gz_extra_len)
			priv->gz_state = dtk_zlib_gz_next_state(priv->gz_pending_flags);
		return TRUE;
	case DTK_GZ_NAME:
		if (b == 0) {
			priv->gz_pending_flags &= ~0x08;
			priv->gz_state = dtk_zlib_gz_next_state(priv->gz_pending_flags);
		} else if (priv->gz_name_len < sizeof(priv->gz_name) - 1) {
			priv->gz_name[priv->gz_name_len++] = (char)b;
			priv->gz_name[priv->gz_name_len] = 0;
		}
		return TRUE;
	case DTK_GZ_COMMENT:
		if (b == 0) {
			priv->gz_pending_flags &= ~0x10;
			priv->gz_state = dtk_zlib_gz_next_state(priv->gz_pending_flags);
		}
		return TRUE;
	case DTK_GZ_HCRC:
		priv->gz_field[priv->gz_field_len++] = b;
		if (priv->gz_field_len == 2) {
			guint16 expected = (guint16)(priv->gz_header_crc & 0xffff);
			guint16 got = (guint16)(priv->gz_field[0] |
						((guint16)priv->gz_field[1] << 8));
			if (got != expected)
				return FALSE;
			priv->gz_pending_flags &= ~0x02;
			priv->gz_field_len = 0;
			priv->gz_state = dtk_zlib_gz_next_state(priv->gz_pending_flags);
		}
		return TRUE;
	default:
		return FALSE;
	}
}

static gboolean dtk_zlib_decomp_init_stream(DTKZlibDecompressPriv *priv, GError **error)
{
	if (priv->initialized)
		return TRUE;
	memset(&priv->z, 0, sizeof(priv->z));
	int window_bits = (priv->format == G_ZLIB_COMPRESSOR_FORMAT_ZLIB) ? 15 : -15;
	int rc = mz_inflateInit2(&priv->z, window_bits);
	if (rc != MZ_OK) {
		if (error && !*error)
			g_set_error(error, G_IO_ERROR, G_IO_ERROR_FAILED,
				    "zlib inflate initialization failed (%d)", rc);
		return FALSE;
	}
	priv->initialized = TRUE;
	priv->inflate_called = FALSE;
	priv->gz_state = DTK_GZ_FIXED;
	priv->gz_fixed_len = 0;
	priv->gz_flags = 0;
	priv->gz_pending_flags = 0;
	priv->gz_field_len = 0;
	priv->gz_extra_len = 0;
	priv->gz_extra_read = 0;
	priv->gz_mtime = 0;
	priv->gz_header_crc = 0;
	priv->gz_name_len = 0;
	priv->gz_name[0] = 0;
	priv->gz_trailer_len = 0;
	priv->gz_crc = 0;
	priv->gz_isize = 0;
	return TRUE;
}

static void dtk_zlib_decomp_reset(GConverter *converter);

static gboolean dtk_zlib_scan_gzip_header(const guint8 *data, gsize len,
					  guint32 *mtime, char *name, gsize *name_len)
{
	DTKZlibDecompressPriv tmp;
	memset(&tmp, 0, sizeof(tmp));
	tmp.gz_state = DTK_GZ_FIXED;
	gsize i = 0;
	while (i < len && tmp.gz_state >= DTK_GZ_FIXED &&
	       tmp.gz_state <= DTK_GZ_HCRC) {
		if (!dtk_zlib_decomp_gz_header_byte(&tmp, data[i++]))
			return FALSE;
		if (tmp.gz_state == DTK_GZ_DEFLATE)
			break;
	}
	if (tmp.gz_state != DTK_GZ_DEFLATE)
		return FALSE;
	*mtime = tmp.gz_mtime;
	*name_len = tmp.gz_name_len;
	if (tmp.gz_name_len)
		memcpy(name, tmp.gz_name, tmp.gz_name_len);
	name[tmp.gz_name_len] = 0;
	return TRUE;
}

static GConverterResult dtk_zlib_decomp_convert(GConverter *converter, const void *inbuf,
						gsize inbuf_size, void *outbuf, gsize outbuf_size,
						GConverterFlags flags, gsize *bytes_read,
						gsize *bytes_written, GError **error)
{
	GZlibDecompressor *self = G_ZLIB_DECOMPRESSOR(converter);
	DTKZlibDecompressPriv *priv = self->priv;
	if (bytes_read) *bytes_read = 0;
	if (bytes_written) *bytes_written = 0;
	if (!priv)
		return G_CONVERTER_ERROR;
	if (outbuf_size == 0 && inbuf_size == 0 &&
	    !(flags & (G_CONVERTER_INPUT_AT_END | G_CONVERTER_FLUSH)))
		return G_CONVERTER_CONVERTED;
	if (!dtk_zlib_decomp_init_stream(priv, error))
		return G_CONVERTER_ERROR;
	if (priv->finished)
		return G_CONVERTER_FINISHED;

	gsize in_limit = inbuf_size > G_MAXUINT ? G_MAXUINT : inbuf_size;
	gsize out_limit = outbuf_size > G_MAXUINT ? G_MAXUINT : outbuf_size;

	/* Fast path: a complete stream provided in one final call can use the
	 * one-shot libdeflate decompressor.  Fall back to the incremental miniz
	 * path for chunked calls, small output buffers, or malformed input so
	 * all streaming/error semantics stay identical. */
	if ((flags & G_CONVERTER_INPUT_AT_END) && !priv->inflate_called &&
	    inbuf && outbuf && in_limit > 0 && out_limit > 0 &&
	    inbuf_size <= G_MAXUINT && outbuf_size <= G_MAXUINT) {
		struct libdeflate_decompressor *ld = libdeflate_alloc_decompressor();
		if (ld) {
			size_t actual_in = 0, actual_out = 0;
			enum libdeflate_result lr;
			if (priv->format == G_ZLIB_COMPRESSOR_FORMAT_ZLIB)
				lr = libdeflate_zlib_decompress_ex(ld, inbuf, in_limit,
								   outbuf, out_limit,
								   &actual_in, &actual_out);
			else if (priv->format == G_ZLIB_COMPRESSOR_FORMAT_GZIP)
				lr = libdeflate_gzip_decompress_ex(ld, inbuf, in_limit,
								   outbuf, out_limit,
								   &actual_in, &actual_out);
			else
				lr = libdeflate_deflate_decompress_ex(ld, inbuf, in_limit,
								      outbuf, out_limit,
								      &actual_in, &actual_out);
			libdeflate_free_decompressor(ld);
			if (lr == LIBDEFLATE_SUCCESS && actual_in <= in_limit &&
			    actual_out <= out_limit) {
				if (priv->format != G_ZLIB_COMPRESSOR_FORMAT_GZIP) {
					priv->finished = TRUE;
					if (bytes_read) *bytes_read = actual_in;
					if (bytes_written) *bytes_written = actual_out;
					return G_CONVERTER_FINISHED;
				}
				guint32 mtime = 0;
				char name[256];
				gsize nlen = 0;
				if (dtk_zlib_scan_gzip_header(inbuf, in_limit,
							      &mtime, name, &nlen)) {
					priv->gz_mtime = mtime;
					priv->gz_name_len = nlen;
					memcpy(priv->gz_name, name, nlen + 1);
					dtk_zlib_decomp_set_file_info(priv);
					priv->finished = TRUE;
					priv->gz_state = DTK_GZ_DONE;
					if (bytes_read) *bytes_read = actual_in;
					if (bytes_written) *bytes_written = actual_out;
					return G_CONVERTER_FINISHED;
				}
			}
		}
	}

	const guint8 *in = inbuf ? inbuf : (const guint8 *)"";
	gsize in_rem = in_limit;
	gsize in_done = 0;
	guint8 dummy_out = 0;
	gboolean discard_out = (outbuf == NULL);
	guint8 *outp = outbuf ? outbuf : &dummy_out;
	gsize out_cap = outbuf ? out_limit : 1;
	gsize out_done = 0;
	GConverterResult result = G_CONVERTER_CONVERTED;
	gboolean failed = FALSE;

	for (guint guard = 0; guard < 64; guard++) {
		if (priv->format == G_ZLIB_COMPRESSOR_FORMAT_GZIP) {
			/* Consume as much gzip header as is available. */
			while (in_rem > 0 && priv->gz_state >= DTK_GZ_FIXED &&
			       priv->gz_state <= DTK_GZ_HCRC) {
				guint8 b = *in++;
				in_rem--;
				in_done++;
				if (!dtk_zlib_decomp_gz_header_byte(priv, b)) {
					if (error && !*error)
						g_set_error(error, G_IO_ERROR,
							    G_IO_ERROR_INVALID_DATA,
							    "zlib inflate failed (%d)", MZ_DATA_ERROR);
					failed = TRUE;
					goto done;
				}
				if (priv->gz_state == DTK_GZ_DEFLATE) {
					dtk_zlib_decomp_set_file_info(priv);
					break;
				}
			}
			if (priv->gz_state >= DTK_GZ_FIXED &&
			    priv->gz_state <= DTK_GZ_HCRC) {
				if (flags & G_CONVERTER_INPUT_AT_END) {
					if (error && !*error)
						g_set_error(error, G_IO_ERROR,
							    G_IO_ERROR_INVALID_DATA,
							    "zlib inflate failed (%d)", MZ_DATA_ERROR);
					failed = TRUE;
				}
				goto done;
			}
			if (priv->gz_state == DTK_GZ_TRAILER) {
				while (in_rem > 0 && priv->gz_trailer_len < 8) {
					priv->gz_trailer[priv->gz_trailer_len++] = *in++;
					in_rem--;
					in_done++;
				}
				if (priv->gz_trailer_len < 8) {
					if (flags & G_CONVERTER_INPUT_AT_END) {
						if (error && !*error)
							g_set_error(error, G_IO_ERROR,
								    G_IO_ERROR_INVALID_DATA,
								    "zlib inflate failed (%d)", MZ_DATA_ERROR);
						failed = TRUE;
					}
					goto done;
				}
				guint32 expect_crc = dtk_zlib_le32(priv->gz_trailer);
				guint32 expect_isize = dtk_zlib_le32(priv->gz_trailer + 4);
				if (expect_crc != priv->gz_crc ||
				    expect_isize != priv->gz_isize) {
					if (error && !*error)
						g_set_error(error, G_IO_ERROR,
							    G_IO_ERROR_INVALID_DATA,
							    "zlib inflate failed (%d)", MZ_DATA_ERROR);
					failed = TRUE;
					goto done;
				}
				priv->finished = TRUE;
				result = G_CONVERTER_FINISHED;
				goto done;
			}
			if (priv->gz_state == DTK_GZ_DONE) {
				result = G_CONVERTER_FINISHED;
				goto done;
			}
		}

		gsize phys_cap = discard_out ? (out_done < 1 ? 1 - out_done : 0) :
					       (out_cap > out_done ? out_cap - out_done : 0);
		if (phys_cap == 0)
			break;
		int flush;
		if (in_rem > 0) {
			flush = MZ_NO_FLUSH;
		} else {
			if (!(flags & G_CONVERTER_INPUT_AT_END))
				break;
			if (!priv->inflate_called) {
				if (error && !*error)
					g_set_error(error, G_IO_ERROR,
						    G_IO_ERROR_INVALID_DATA,
						    "zlib inflate failed (%d)", MZ_DATA_ERROR);
				failed = TRUE;
				goto done;
			}
			flush = MZ_FINISH;
		}
		priv->z.next_in = (const unsigned char *)(guintptr)in;
		priv->z.avail_in = (unsigned int)in_rem;
		guint8 *out_seg = outp + (discard_out ? 0 : out_done);
		priv->z.next_out = out_seg;
		priv->z.avail_out = (unsigned int)phys_cap;
		int rc = mz_inflate(&priv->z, flush);
		priv->inflate_called = TRUE;
		gsize d_in = in_rem - priv->z.avail_in;
		gsize d_out = phys_cap - priv->z.avail_out;
		if (priv->format == G_ZLIB_COMPRESSOR_FORMAT_GZIP && d_out && !discard_out) {
			priv->gz_crc = (guint32)mz_crc32(priv->gz_crc, out_seg, d_out);
			priv->gz_isize += (guint32)d_out;
		}
		in += d_in;
		in_rem -= d_in;
		in_done += d_in;
		if (!discard_out)
			out_done += d_out;
		else if (d_out)
			out_done = 1;
		if (rc == MZ_STREAM_END) {
			if (priv->format == G_ZLIB_COMPRESSOR_FORMAT_GZIP) {
				priv->gz_state = DTK_GZ_TRAILER;
				priv->gz_trailer_len = 0;
				continue;
			}
			priv->finished = TRUE;
			result = G_CONVERTER_FINISHED;
			break;
		}
		if (rc == MZ_DATA_ERROR || rc == MZ_NEED_DICT ||
		    rc == MZ_MEM_ERROR || rc == MZ_STREAM_ERROR ||
		    rc == MZ_PARAM_ERROR) {
			if (error && !*error)
				g_set_error(error, G_IO_ERROR, G_IO_ERROR_INVALID_DATA,
					    "zlib inflate failed (%d)", rc);
			failed = TRUE;
			goto done;
		}
		if (rc == MZ_BUF_ERROR) {
			if (d_in || d_out) {
				if (out_cap <= out_done && !discard_out)
					break;
				continue;
			}
			if (flush == MZ_FINISH) {
				if (error && !*error)
					g_set_error(error, G_IO_ERROR,
						    G_IO_ERROR_INVALID_DATA,
						    "zlib inflate failed (%d)", MZ_DATA_ERROR);
				failed = TRUE;
			}
			goto done;
		}
		if (rc == MZ_OK) {
			if (in_rem == 0 && !(flags & G_CONVERTER_INPUT_AT_END))
				break;
			if (out_cap <= out_done && !discard_out)
				break;
			if (in_rem == 0 && (flags & G_CONVERTER_INPUT_AT_END)) {
				if (d_in || d_out)
					continue;
				if (error && !*error)
					g_set_error(error, G_IO_ERROR,
						    G_IO_ERROR_INVALID_DATA,
						    "zlib inflate failed (%d)", MZ_DATA_ERROR);
				failed = TRUE;
				goto done;
			}
			continue;
		}
	}

done:
	if (bytes_read) *bytes_read = in_done;
	if (bytes_written) *bytes_written = discard_out ? 0 : out_done;
	if (failed)
		return G_CONVERTER_ERROR;
	if (result == G_CONVERTER_FINISHED)
		return result;
	if (flags & G_CONVERTER_FLUSH) {
		gsize rem_out = discard_out ? (out_done < 1 ? 1 : 0) :
					      (out_cap > out_done ? out_cap - out_done : 0);
		return (rem_out > 0 || out_done > 0) ? G_CONVERTER_FLUSHED :
						       G_CONVERTER_CONVERTED;
	}
	return G_CONVERTER_CONVERTED;
}

static void dtk_zlib_decomp_reset(GConverter *converter)
{
	GZlibDecompressor *self = G_ZLIB_DECOMPRESSOR(converter);
	DTKZlibDecompressPriv *priv = self->priv;
	if (!priv)
		return;
	if (priv->initialized) {
		mz_inflateEnd(&priv->z);
		priv->initialized = FALSE;
	}
	priv->finished = FALSE;
	priv->inflate_called = FALSE;
	g_clear_object(&priv->file_info);
	priv->gz_state = DTK_GZ_FIXED;
	priv->gz_fixed_len = 0;
	priv->gz_field_len = 0;
	priv->gz_extra_len = 0;
	priv->gz_extra_read = 0;
	priv->gz_mtime = 0;
	priv->gz_header_crc = 0;
	priv->gz_name_len = 0;
	priv->gz_name[0] = 0;
	priv->gz_trailer_len = 0;
	priv->gz_crc = 0;
	priv->gz_isize = 0;
}

static void dtk_zlib_decompressor_iface_init(GConverterIface *iface)
{
	iface->convert = dtk_zlib_decomp_convert;
	iface->reset = dtk_zlib_decomp_reset;
}

static void dtk_zlib_decompressor_set_property(GObject *object, guint id, const GValue *value,
					       GParamSpec *pspec)
{
	(void)pspec;
	GZlibDecompressor *self = G_ZLIB_DECOMPRESSOR(object);
	if (id == 1) {
		DTKZlibDecompressPriv *priv = self->priv;
		priv->format = g_value_get_enum(value);
	} else {
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, id, pspec);
	}
}

static void dtk_zlib_decompressor_get_property(GObject *object, guint id, GValue *value,
					       GParamSpec *pspec)
{
	(void)pspec;
	GZlibDecompressor *self = G_ZLIB_DECOMPRESSOR(object);
	DTKZlibDecompressPriv *priv = self->priv;
	if (id == 1) g_value_set_enum(value, priv->format);
	else if (id == 2) g_value_set_object(value, priv->file_info);
	else G_OBJECT_WARN_INVALID_PROPERTY_ID(object, id, pspec);
}

static void g_zlib_decompressor_class_init(GZlibDecompressorClass *klass)
{
	GObjectClass *oc = G_OBJECT_CLASS(klass);
	oc->finalize = dtk_zlib_decompressor_finalize;
	oc->set_property = dtk_zlib_decompressor_set_property;
	oc->get_property = dtk_zlib_decompressor_get_property;
	g_object_class_install_property(oc, 1, g_param_spec_enum("format", "Format", "Compression format",
		G_TYPE_ZLIB_COMPRESSOR_FORMAT, G_ZLIB_COMPRESSOR_FORMAT_ZLIB,
		G_PARAM_READWRITE | G_PARAM_CONSTRUCT_ONLY | G_PARAM_STATIC_STRINGS));
	g_object_class_install_property(oc, 2, g_param_spec_object("file-info", "File info", "Gzip file info",
		G_TYPE_FILE_INFO, G_PARAM_READABLE | G_PARAM_STATIC_STRINGS));
}

static void g_zlib_decompressor_init(GZlibDecompressor *self)
{
	self->priv = g_new0(DTKZlibDecompressPriv, 1);
	DTKZlibDecompressPriv *priv = self->priv;
	priv->format = G_ZLIB_COMPRESSOR_FORMAT_ZLIB;
	priv->gz_state = DTK_GZ_FIXED;
}

GZlibDecompressor *g_zlib_decompressor_new(GZlibCompressorFormat format)
{
	return g_object_new(G_TYPE_ZLIB_DECOMPRESSOR, "format", format, NULL);
}
GFileInfo *g_zlib_decompressor_get_file_info(GZlibDecompressor *decompressor)
{
	return decompressor && decompressor->priv ?
		((DTKZlibDecompressPriv *)decompressor->priv)->file_info : NULL;
}

/* ------------------------------------------------------------------ */
/* GPollable streams                                                    */
/* ------------------------------------------------------------------ */

static void g_pollable_input_stream_default_init(GPollableInputStreamInterface *iface) { (void)iface; }
G_DEFINE_INTERFACE(GPollableInputStream, g_pollable_input_stream, G_TYPE_OBJECT)

gboolean g_pollable_input_stream_can_poll(GPollableInputStream *stream)
{
	if (!stream)
		return FALSE;
	GPollableInputStreamInterface *iface = G_POLLABLE_INPUT_STREAM_GET_INTERFACE(stream);
	return iface && iface->can_poll ? iface->can_poll(stream) : FALSE;
}

gboolean g_pollable_input_stream_is_readable(GPollableInputStream *stream)
{
	if (!stream)
		return FALSE;
	GPollableInputStreamInterface *iface = G_POLLABLE_INPUT_STREAM_GET_INTERFACE(stream);
	return iface && iface->is_readable ? iface->is_readable(stream) : FALSE;
}

GSource *g_pollable_input_stream_create_source(GPollableInputStream *stream,
					       GCancellable *cancellable)
{
	if (!stream)
		return NULL;
	GPollableInputStreamInterface *iface = G_POLLABLE_INPUT_STREAM_GET_INTERFACE(stream);
	if (iface && iface->create_source)
		return iface->create_source(stream, cancellable);
	return NULL;
}

gssize g_pollable_input_stream_read_nonblocking(GPollableInputStream *stream, void *buffer,
						gsize count, GCancellable *cancellable,
						GError **error)
{
	if (!stream) {
		if (error && !*error)
			g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT,
					    "stream is NULL");
		return -1;
	}
	if (g_cancellable_set_error_if_cancelled(cancellable, error))
		return -1;
	GPollableInputStreamInterface *iface = G_POLLABLE_INPUT_STREAM_GET_INTERFACE(stream);
	if (!iface || !iface->read_nonblocking) {
		if (error && !*error)
			g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_NOT_SUPPORTED,
					    "Stream does not support non-blocking reads");
		return -1;
	}
	return iface->read_nonblocking(stream, buffer, count, error);
}

static void g_pollable_output_stream_default_init(GPollableOutputStreamInterface *iface) { (void)iface; }
G_DEFINE_INTERFACE(GPollableOutputStream, g_pollable_output_stream, G_TYPE_OBJECT)

gboolean g_pollable_output_stream_can_poll(GPollableOutputStream *stream)
{
	if (!stream)
		return FALSE;
	GPollableOutputStreamInterface *iface = G_POLLABLE_OUTPUT_STREAM_GET_INTERFACE(stream);
	return iface && iface->can_poll ? iface->can_poll(stream) : FALSE;
}
gboolean g_pollable_output_stream_is_writable(GPollableOutputStream *stream)
{
	if (!stream)
		return FALSE;
	GPollableOutputStreamInterface *iface = G_POLLABLE_OUTPUT_STREAM_GET_INTERFACE(stream);
	return iface && iface->is_writable ? iface->is_writable(stream) : FALSE;
}
GSource *g_pollable_output_stream_create_source(GPollableOutputStream *stream,
						GCancellable *cancellable)
{
	if (!stream)
		return NULL;
	GPollableOutputStreamInterface *iface = G_POLLABLE_OUTPUT_STREAM_GET_INTERFACE(stream);
	if (iface && iface->create_source)
		return iface->create_source(stream, cancellable);
	return NULL;
}
gssize g_pollable_output_stream_write_nonblocking(GPollableOutputStream *stream,
						  const void *buffer, gsize count,
						  GCancellable *cancellable, GError **error)
{
	if (!stream) {
		if (error && !*error)
			g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT,
					    "stream is NULL");
		return -1;
	}
	if (g_cancellable_set_error_if_cancelled(cancellable, error))
		return -1;
	GPollableOutputStreamInterface *iface = G_POLLABLE_OUTPUT_STREAM_GET_INTERFACE(stream);
	if (!iface || !iface->write_nonblocking) {
		if (error && !*error)
			g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_NOT_SUPPORTED,
					    "Stream does not support non-blocking writes");
		return -1;
	}
	return iface->write_nonblocking(stream, buffer, count, error);
}
GPollableReturn g_pollable_output_stream_writev_nonblocking(GPollableOutputStream *stream,
							    const GOutputVector *vectors,
							    gsize n_vectors,
							    gsize *bytes_written,
							    GCancellable *cancellable,
							    GError **error)
{
	if (bytes_written) *bytes_written = 0;
	if (!stream || !vectors) {
		if (error && !*error)
			g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT,
					    "Invalid arguments");
		return G_POLLABLE_RETURN_FAILED;
	}
	GPollableOutputStreamInterface *iface = G_POLLABLE_OUTPUT_STREAM_GET_INTERFACE(stream);
	if (iface && iface->writev_nonblocking)
		return iface->writev_nonblocking(stream, vectors, n_vectors, bytes_written, error);
	gsize total = 0;
	for (gsize i = 0; i < n_vectors; i++) {
		if (vectors[i].size == 0)
			continue;
		gssize n = g_pollable_output_stream_write_nonblocking(stream, vectors[i].buffer,
								      vectors[i].size,
								      cancellable, error);
		if (n < 0) {
			if (bytes_written) *bytes_written = total;
			if (error && g_error_matches(*error, G_IO_ERROR, G_IO_ERROR_WOULD_BLOCK) && total > 0)
				return G_POLLABLE_RETURN_OK;
			return G_POLLABLE_RETURN_FAILED;
		}
		total += (gsize)n;
		if ((gsize)n < vectors[i].size)
			break;
	}
	if (bytes_written) *bytes_written = total;
	return G_POLLABLE_RETURN_OK;
}

/* Generic pollable wrapper source.  Readiness is delegated to a child
 * source when present, otherwise to the pollable stream's create_source fd. */
typedef struct {
	GSource source;
	gpointer pollable;
	GPollFD pfd;
	gboolean has_pfd;
} DTKPollableSource;

static gboolean dtk_pollable_source_prepare(GSource *source, gint *timeout)
{
	*timeout = -1;
	DTKPollableSource *ps = (DTKPollableSource *)source;
	if (!ps->has_pfd)
		return FALSE;
	ps->pfd.revents = 0;
	return FALSE;
}

static gboolean dtk_pollable_source_check(GSource *source)
{
	DTKPollableSource *ps = (DTKPollableSource *)source;
	if (!ps->has_pfd)
		return FALSE;
	if (ps->pfd.revents)
		return TRUE;
	if (G_IS_POLLABLE_INPUT_STREAM(ps->pollable) &&
	    g_pollable_input_stream_can_poll(G_POLLABLE_INPUT_STREAM(ps->pollable)))
		return g_pollable_input_stream_is_readable(G_POLLABLE_INPUT_STREAM(ps->pollable));
	if (G_IS_POLLABLE_OUTPUT_STREAM(ps->pollable) &&
	    g_pollable_output_stream_can_poll(G_POLLABLE_OUTPUT_STREAM(ps->pollable)))
		return g_pollable_output_stream_is_writable(G_POLLABLE_OUTPUT_STREAM(ps->pollable));
	return FALSE;
}

static gboolean dtk_pollable_source_dispatch(GSource *source, GSourceFunc callback,
					     gpointer user_data)
{
	(void)source;
	return callback ? callback(user_data) : G_SOURCE_REMOVE;
}

static GSourceFuncs dtk_pollable_source_funcs = {
	.prepare = dtk_pollable_source_prepare,
	.check = dtk_pollable_source_check,
	.dispatch = dtk_pollable_source_dispatch,
	.finalize = NULL,
};

GSource *g_pollable_source_new(gpointer pollable_stream)
{
	if (!pollable_stream)
		return NULL;
	DTKPollableSource *ps = (DTKPollableSource *)g_source_new(&dtk_pollable_source_funcs,
								 sizeof(DTKPollableSource));
	ps->pollable = pollable_stream;
	if (G_IS_OBJECT(pollable_stream))
		g_object_ref(pollable_stream);
	ps->has_pfd = FALSE;
	return &ps->source;
}


GSource *g_pollable_source_new_full(gpointer pollable_stream, GSource *child_source,
				    GCancellable *cancellable)
{
	GSource *source = g_pollable_source_new(pollable_stream);
	if (!source)
		return NULL;
	if (child_source) {
		g_source_set_dummy_callback(child_source);
		g_source_add_child_source(source, child_source);
	}
	if (cancellable) {
		GSource *cancel_source = g_cancellable_source_new(cancellable);
		if (cancel_source) {
			g_source_set_dummy_callback(cancel_source);
			g_source_add_child_source(source, cancel_source);
			g_source_unref(cancel_source);
		}
	}
	return source;
}

gssize g_pollable_stream_read(GInputStream *stream, void *buffer, gsize count, gboolean blocking,
			      GCancellable *cancellable, GError **error)
{
	if (!stream) {
		if (error && !*error)
			g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT,
					    "stream is NULL");
		return -1;
	}
	if (G_IS_POLLABLE_INPUT_STREAM(stream) &&
	    g_pollable_input_stream_can_poll(G_POLLABLE_INPUT_STREAM(stream))) {
		GPollableInputStream *pstream = G_POLLABLE_INPUT_STREAM(stream);
		if (!blocking) {
			gssize n = g_pollable_input_stream_read_nonblocking(pstream, buffer, count,
									    cancellable, error);
			return n;
		}
		gssize n = g_pollable_input_stream_read_nonblocking(pstream, buffer, count,
								    cancellable, error);
		if (n >= 0)
			return n;
		if (!g_error_matches(error ? *error : NULL, G_IO_ERROR, G_IO_ERROR_WOULD_BLOCK)) {
			if (error && g_error_matches(*error, G_IO_ERROR, G_IO_ERROR_WOULD_BLOCK))
				g_clear_error(error);
			else
				return -1;
		} else {
			g_clear_error(error);
		}
		for (;;) {
			if (g_cancellable_set_error_if_cancelled(cancellable, error))
				return -1;
			GSource *source = g_pollable_input_stream_create_source(pstream, cancellable);
			if (!source) {
				g_source_unref(source);
				return -1;
			}
			g_source_set_dummy_callback(source);
			GPollFD pfd = { .fd = -1, .events = G_IO_IN, .revents = 0 };
			/* Use main context iteration for sources with pollfds. */
			g_source_attach(source, g_main_context_default());
			while (!g_source_is_destroyed(source)) {
				if (g_cancellable_set_error_if_cancelled(cancellable, error)) {
					g_source_destroy(source);
					g_source_unref(source);
					return -1;
				}
				/* Pump context once to drive source polling. */
				g_main_context_iteration(g_main_context_default(), FALSE);
				if (g_source_is_destroyed(source))
					break;
				if (g_pollable_input_stream_is_readable(pstream)) {
					break;
				}
				/* Short sleep to avoid busy spin when waiting on blocking fd. */
				g_usleep(1000);
			}
			g_source_destroy(source);
			g_source_unref(source);
			(void)pfd;
			n = g_pollable_input_stream_read_nonblocking(pstream, buffer, count,
								    cancellable, error);
			if (n >= 0)
				return n;
			if (error && g_error_matches(*error, G_IO_ERROR, G_IO_ERROR_WOULD_BLOCK)) {
				g_clear_error(error);
				continue;
			}
			return -1;
		}
	}
	return g_input_stream_read(stream, buffer, count, cancellable, error);
}

gssize g_pollable_stream_write(GOutputStream *stream, const void *buffer, gsize count,
			       gboolean blocking, GCancellable *cancellable, GError **error)
{
	if (!stream) {
		if (error && !*error)
			g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT,
					    "stream is NULL");
		return -1;
	}
	if (G_IS_POLLABLE_OUTPUT_STREAM(stream) &&
	    g_pollable_output_stream_can_poll(G_POLLABLE_OUTPUT_STREAM(stream))) {
		GPollableOutputStream *pstream = G_POLLABLE_OUTPUT_STREAM(stream);
		for (;;) {
			gssize n = g_pollable_output_stream_write_nonblocking(pstream, buffer, count,
									     cancellable, error);
			if (n >= 0)
				return n;
			if (!error || !*error || !g_error_matches(*error, G_IO_ERROR, G_IO_ERROR_WOULD_BLOCK))
				return -1;
			g_clear_error(error);
			if (!blocking) {
				g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_WOULD_BLOCK,
						    "Resource temporarily unavailable");
				return -1;
			}
			if (g_cancellable_set_error_if_cancelled(cancellable, error))
				return -1;
			for (int tries = 0; tries < 1000; tries++) {
				if (g_pollable_output_stream_is_writable(pstream))
					break;
				g_usleep(1000);
			}
		}
	}
	return g_output_stream_write(stream, buffer, count, cancellable, error);
}

gboolean g_pollable_stream_write_all(GOutputStream *stream, const void *buffer, gsize count,
				     gboolean blocking, gsize *bytes_written,
				     GCancellable *cancellable, GError **error)
{
	if (bytes_written) *bytes_written = 0;
	gsize done = 0;
	while (done < count) {
		gssize n = g_pollable_stream_write(stream, (const guint8 *)buffer + done, count - done,
						   blocking, cancellable, error);
		if (n < 0)
			return FALSE;
		if (n == 0)
			return FALSE;
		done += (gsize)n;
	}
	if (bytes_written) *bytes_written = done;
	return TRUE;
}

/* ------------------------------------------------------------------ */
/* GSeekable                                                            */
/* ------------------------------------------------------------------ */

static void g_seekable_default_init(GSeekableInterface *iface) { (void)iface; }
G_DEFINE_INTERFACE(GSeekable, g_seekable, G_TYPE_OBJECT)

goffset g_seekable_tell(GSeekable *seekable)
{
	if (!seekable)
		return 0;
	GSeekableIface *iface = G_SEEKABLE_GET_IFACE(seekable);
	return iface && iface->tell ? iface->tell(seekable) : 0;
}
gboolean g_seekable_can_seek(GSeekable *seekable)
{
	if (!seekable)
		return FALSE;
	GSeekableIface *iface = G_SEEKABLE_GET_IFACE(seekable);
	return iface && iface->can_seek ? iface->can_seek(seekable) : FALSE;
}
gboolean g_seekable_seek(GSeekable *seekable, goffset offset, GSeekType type,
			 GCancellable *cancellable, GError **error)
{
	if (!seekable) {
		if (error && !*error)
			g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT,
					    "seekable is NULL");
		return FALSE;
	}
	GSeekableIface *iface = G_SEEKABLE_GET_IFACE(seekable);
	if (!iface || !iface->seek) {
		if (error && !*error)
			g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_NOT_SUPPORTED,
					    "Seek is not supported");
		return FALSE;
	}
	return iface->seek(seekable, offset, type, cancellable, error);
}
gboolean g_seekable_can_truncate(GSeekable *seekable)
{
	if (!seekable)
		return FALSE;
	GSeekableIface *iface = G_SEEKABLE_GET_IFACE(seekable);
	return iface && iface->can_truncate ? iface->can_truncate(seekable) : FALSE;
}
gboolean g_seekable_truncate(GSeekable *seekable, goffset offset, GCancellable *cancellable,
			     GError **error)
{
	if (!seekable) {
		if (error && !*error)
			g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT,
					    "seekable is NULL");
		return FALSE;
	}
	GSeekableIface *iface = G_SEEKABLE_GET_IFACE(seekable);
	if (!iface || !iface->truncate_fn) {
		if (error && !*error)
			g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_NOT_SUPPORTED,
					    "Truncate is not supported");
		return FALSE;
	}
	return iface->truncate_fn(seekable, offset, cancellable, error);
}

/* ------------------------------------------------------------------ */
/* Output stream splice and async all                                   */
/* ------------------------------------------------------------------ */

gssize g_output_stream_splice(GOutputStream *stream, GInputStream *source,
			      GOutputStreamSpliceFlags flags, GCancellable *cancellable,
			      GError **error)
{
	if (!stream || !source) {
		if (error && !*error)
			g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT,
					    "Invalid arguments");
		return -1;
	}
	if (g_cancellable_set_error_if_cancelled(cancellable, error))
		return -1;
	GOutputStreamClass *klass = G_OUTPUT_STREAM_GET_CLASS(stream);
	if (klass && klass->splice)
		return klass->splice(stream, source, flags, cancellable, error);
	guint8 buf[8192];
	gsize total = 0;
	for (;;) {
		gssize n = g_input_stream_read(source, buf, sizeof(buf), cancellable, error);
		if (n < 0)
			return -1;
		if (n == 0)
			break;
		gsize written = 0;
		if (!g_output_stream_write_all(stream, buf, (gsize)n, &written, cancellable, error))
			return -1;
		total += written;
	}
	if (flags & G_OUTPUT_STREAM_SPLICE_CLOSE_SOURCE) {
		if (!g_input_stream_close(source, cancellable, error))
			return -1;
	}
	if (flags & G_OUTPUT_STREAM_SPLICE_CLOSE_TARGET) {
		if (!g_output_stream_close(stream, cancellable, error))
			return -1;
	}
	return (gssize)total;
}

typedef struct {
	GOutputStream *stream;
	GInputStream *source;
	GOutputStreamSpliceFlags flags;
} DTKSpliceData;

static void dtk_splice_data_free(gpointer p)
{
	DTKSpliceData *d = p;
	g_clear_object(&d->stream);
	g_clear_object(&d->source);
	g_free(d);
}

static void dtk_splice_worker(GTask *task, gpointer source, gpointer data, GCancellable *cancellable)
{
	(void)source;
	DTKSpliceData *d = data;
	GError *error = NULL;
	gssize n = g_output_stream_splice(d->stream, d->source, d->flags, cancellable, &error);
	if (n < 0)
		g_task_return_error(task, error);
	else
		g_task_return_int(task, n);
}

void g_output_stream_splice_async(GOutputStream *stream, GInputStream *source,
				  GOutputStreamSpliceFlags flags, int io_priority,
				  GCancellable *cancellable, GAsyncReadyCallback callback,
				  gpointer user_data)
{
	if (!stream || !source) {
		g_task_report_new_error(NULL, callback, user_data, g_output_stream_splice_async,
					G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT,
					"Invalid arguments");
		return;
	}
	GTask *task = g_task_new(stream, cancellable, callback, user_data);
	g_task_set_priority(task, io_priority);
	g_task_set_source_tag(task, (gpointer)g_output_stream_splice_async);
	DTKSpliceData *d = g_new0(DTKSpliceData, 1);
	d->stream = g_object_ref(stream);
	d->source = g_object_ref(source);
	d->flags = flags;
	g_task_set_task_data(task, d, dtk_splice_data_free);
	g_task_run_in_thread(task, dtk_splice_worker);
	g_object_unref(task);
}

gssize g_output_stream_splice_finish(GOutputStream *stream, GAsyncResult *result, GError **error)
{
	if (!g_task_is_valid(result, stream)) {
		if (error && !*error)
			g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT,
					    "Invalid async result");
		return -1;
	}
	return g_task_propagate_int((GTask *)result, error);
}

/* ------------------------------------------------------------------ */
/* GCancellable source                                                  */
/* ------------------------------------------------------------------ */

typedef struct {
	GSource source;
	GCancellable *cancellable;
	gboolean cancelled;
} DTKCancelSource;

static gboolean dtk_cancel_source_prepare(GSource *source, gint *timeout)
{
	DTKCancelSource *cs = (DTKCancelSource *)source;
	*timeout = -1;
	return g_cancellable_is_cancelled(cs->cancellable);
}
static gboolean dtk_cancel_source_check(GSource *source)
{
	DTKCancelSource *cs = (DTKCancelSource *)source;
	return g_cancellable_is_cancelled(cs->cancellable);
}
static gboolean dtk_cancel_source_dispatch(GSource *source, GSourceFunc callback, gpointer user_data)
{
	(void)source;
	return callback ? callback(user_data) : G_SOURCE_REMOVE;
}
static void dtk_cancel_source_finalize(GSource *source)
{
	DTKCancelSource *cs = (DTKCancelSource *)source;
	g_clear_object(&cs->cancellable);
}
static GSourceFuncs dtk_cancel_source_funcs = {
	.prepare = dtk_cancel_source_prepare,
	.check = dtk_cancel_source_check,
	.dispatch = dtk_cancel_source_dispatch,
	.finalize = dtk_cancel_source_finalize,
};

GSource *g_cancellable_source_new(GCancellable *cancellable)
{
	DTKCancelSource *cs = (DTKCancelSource *)g_source_new(&dtk_cancel_source_funcs,
							      sizeof(DTKCancelSource));
	cs->cancellable = cancellable ? g_object_ref(cancellable) : NULL;
	return &cs->source;
}
