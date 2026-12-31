/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK GIO streams: GInputStream/GOutputStream and local file streams.
 */
#include "gio-private.h"

#include <fcntl.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

/* ------------------------------------------------------------------ */
/* GInputStream                                                        */
/* ------------------------------------------------------------------ */

G_DEFINE_TYPE(GInputStream, g_input_stream, G_TYPE_OBJECT)

static void g_input_stream_init(GInputStream *self) { (void)self; }
static void g_input_stream_class_init(GInputStreamClass *klass) { (void)klass; }

static gssize dtk_input_default_read(GInputStream *stream, void *buffer, gsize count,
				     GCancellable *cancellable, GError **error)
{
	(void)stream;
	(void)buffer;
	(void)count;
	if (g_cancellable_set_error_if_cancelled(cancellable, error))
		return -1;
	g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_NOT_SUPPORTED,
			    "Stream does not support reading");
	return -1;
}

gssize g_input_stream_read(GInputStream *stream, void *buffer, gsize count,
			   GCancellable *cancellable, GError **error)
{
	if (!stream || (!buffer && count > 0)) {
		g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT,
				    "Invalid argument");
		return -1;
	}
	if (count > G_MAXSSIZE)
		count = G_MAXSSIZE;
	if (count == 0)
		return 0;
	GInputStreamClass *klass = G_INPUT_STREAM_GET_CLASS(stream);
	if (klass && klass->read_fn)
		return klass->read_fn(stream, buffer, count, cancellable, error);
	return dtk_input_default_read(stream, buffer, count, cancellable, error);
}

gboolean g_input_stream_read_all(GInputStream *stream, void *buffer, gsize count,
				 gsize *bytes_read, GCancellable *cancellable, GError **error)
{
	if (bytes_read)
		*bytes_read = 0;
	if (!stream || (!buffer && count > 0)) {
		g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT,
				    "Invalid argument");
		return FALSE;
	}
	gsize total = 0;
	while (total < count) {
		gssize n = g_input_stream_read(stream, (guint8 *)buffer + total, count - total,
					       cancellable, error);
		if (n < 0) {
			if (bytes_read)
				*bytes_read = total;
			return FALSE;
		}
		if (n == 0)
			break;
		if ((gsize)n > count - total) {
			g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_FAILED,
					    "Stream returned more bytes than requested");
			if (bytes_read)
				*bytes_read = total;
			return FALSE;
		}
		total += (gsize)n;
	}
	if (bytes_read)
		*bytes_read = total;
	return TRUE;
}

gssize g_input_stream_skip(GInputStream *stream, gsize count, GCancellable *cancellable,
			   GError **error)
{
	if (!stream) {
		g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT,
				    "Invalid stream");
		return -1;
	}
	GInputStreamClass *klass = G_INPUT_STREAM_GET_CLASS(stream);
	if (klass && klass->skip_fn)
		return klass->skip_fn(stream, count, cancellable, error);
	/* default: read and discard */
	gsize total = 0;
	guint8 buf[4096];
	while (total < count) {
		gsize want = count - total < sizeof(buf) ? count - total : sizeof(buf);
		gssize n = g_input_stream_read(stream, buf, want, cancellable, error);
		if (n < 0)
			return total > 0 ? (gssize)total : -1;
		if (n == 0)
			break;
		total += (gsize)n;
	}
	return (gssize)total;
}

GBytes *g_input_stream_read_bytes(GInputStream *stream, gsize count, GCancellable *cancellable,
				  GError **error)
{
	if (!stream) {
		g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT,
				    "Invalid stream");
		return NULL;
	}
	if (count == 0)
		return g_bytes_new(NULL, 0);
	guint8 *buf = g_malloc(count);
	gsize got = 0;
	if (!g_input_stream_read_all(stream, buf, count, &got, cancellable, error)) {
		g_free(buf);
		return NULL;
	}
	GBytes *bytes = g_bytes_new_take(buf, got);
	return bytes;
}

gboolean g_input_stream_close(GInputStream *stream, GCancellable *cancellable, GError **error)
{
	if (!stream) {
		g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT,
				    "Invalid stream");
		return FALSE;
	}
	GInputStreamClass *klass = G_INPUT_STREAM_GET_CLASS(stream);
	if (klass && klass->close_fn)
		return klass->close_fn(stream, cancellable, error);
	return TRUE;
}

gboolean g_input_stream_is_closed(GInputStream *stream)
{
	if (!stream)
		return FALSE;
	if (G_IS_FILE_INPUT_STREAM(stream))
		return ((GFileInputStream *)stream)->closed;
	if (G_IS_MEMORY_INPUT_STREAM(stream))
		return dtk_memory_input_stream_is_closed(stream);
	return FALSE;
}

/* GFileInputStream */
G_DEFINE_TYPE(GFileInputStream, g_file_input_stream, G_TYPE_INPUT_STREAM)

static void g_file_input_stream_init(GFileInputStream *self)
{
	self->fd = -1;
	self->closed = FALSE;
}

static gssize dtk_file_input_read(GInputStream *stream, void *buffer, gsize count,
				  GCancellable *cancellable, GError **error)
{
	GFileInputStream *self = G_FILE_INPUT_STREAM(stream);
	if (self->closed) {
		g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_CLOSED, "Stream is closed");
		return -1;
	}
	if (g_cancellable_set_error_if_cancelled(cancellable, error))
		return -1;
	if (count == 0)
		return 0;
	if (count > G_MAXSSIZE)
		count = G_MAXSSIZE;
	for (;;) {
		ssize_t n = read(self->fd, buffer, count);
		if (n < 0) {
			if (errno == EINTR) {
				if (g_cancellable_set_error_if_cancelled(cancellable, error))
					return -1;
				continue;
			}
			dtk_io_set_error(error, errno, "Error reading from file");
			return -1;
		}
		return (gssize)n;
	}
}

static gssize dtk_file_input_skip(GInputStream *stream, gsize count, GCancellable *cancellable,
				  GError **error)
{
	GFileInputStream *self = G_FILE_INPUT_STREAM(stream);
	if (self->closed) {
		g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_CLOSED, "Stream is closed");
		return -1;
	}
	if (g_cancellable_set_error_if_cancelled(cancellable, error))
		return -1;
	if (count == 0)
		return 0;
	off_t cur = lseek(self->fd, 0, SEEK_CUR);
	if (cur >= 0 && count <= (gsize)G_MAXSSIZE) {
		off_t target = lseek(self->fd, (off_t)count, SEEK_CUR);
		if (target >= 0 && target >= cur) {
			off_t diff = target - cur;
			if (diff <= (off_t)G_MAXSSIZE)
				return (gssize)diff;
		}
	}
	/* fallback: read and discard */
	guint8 buf[4096];
	gsize total = 0;
	while (total < count) {
		gsize want = count - total < sizeof(buf) ? count - total : sizeof(buf);
		gssize n = read(self->fd, buf, want);
		if (n < 0) {
			if (errno == EINTR)
				continue;
			dtk_io_set_error(error, errno, "Error skipping in file");
			return total > 0 ? (gssize)total : -1;
		}
		if (n == 0)
			break;
		total += (gsize)n;
	}
	return (gssize)total;
}

static gboolean dtk_file_input_close(GInputStream *stream, GCancellable *cancellable,
				     GError **error)
{
	GFileInputStream *self = G_FILE_INPUT_STREAM(stream);
	(void)cancellable;
	if (self->closed)
		return TRUE;
	self->closed = TRUE;
	gint fd = self->fd;
	self->fd = -1;
	if (fd >= 0 && close(fd) != 0) {
		dtk_io_set_error(error, errno, "Error closing file");
		return FALSE;
	}
	return TRUE;
}

static void g_file_input_stream_finalize(GObject *object)
{
	GFileInputStream *self = (GFileInputStream *)object;
	if (!self->closed && self->fd >= 0) {
		close(self->fd);
		self->fd = -1;
		self->closed = TRUE;
	}
	G_OBJECT_CLASS(g_file_input_stream_parent_class)->finalize(object);
}

static void g_file_input_stream_class_init(GFileInputStreamClass *klass)
{
	GInputStreamClass *in_class = G_INPUT_STREAM_CLASS(klass);
	in_class->read_fn = dtk_file_input_read;
	in_class->skip_fn = dtk_file_input_skip;
	in_class->close_fn = dtk_file_input_close;
	G_OBJECT_CLASS(klass)->finalize = g_file_input_stream_finalize;
}

GFileInputStream *dtk_file_input_stream_new(gint fd)
{
	GFileInputStream *stream = g_object_new(G_TYPE_FILE_INPUT_STREAM, NULL);
	stream->fd = fd;
	return stream;
}

/* ------------------------------------------------------------------ */
/* GOutputStream                                                       */
/* ------------------------------------------------------------------ */

G_DEFINE_TYPE(GOutputStream, g_output_stream, G_TYPE_OBJECT)

static void g_output_stream_init(GOutputStream *self) { (void)self; }
static void g_output_stream_class_init(GOutputStreamClass *klass) { (void)klass; }

gssize g_output_stream_write(GOutputStream *stream, const void *buffer, gsize count,
			     GCancellable *cancellable, GError **error)
{
	if (!stream || (!buffer && count > 0)) {
		g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT,
				    "Invalid argument");
		return -1;
	}
	if (count > G_MAXSSIZE)
		count = G_MAXSSIZE;
	if (count == 0)
		return 0;
	GOutputStreamClass *klass = G_OUTPUT_STREAM_GET_CLASS(stream);
	if (klass && klass->write_fn)
		return klass->write_fn(stream, buffer, count, cancellable, error);
	g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_NOT_SUPPORTED,
			    "Stream does not support writing");
	return -1;
}

gboolean g_output_stream_write_all(GOutputStream *stream, const void *buffer, gsize count,
				   gsize *bytes_written, GCancellable *cancellable,
				   GError **error)
{
	if (bytes_written)
		*bytes_written = 0;
	if (!stream || (!buffer && count > 0)) {
		g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT,
				    "Invalid argument");
		return FALSE;
	}
	gsize total = 0;
	while (total < count) {
		gssize n = g_output_stream_write(stream, (const guint8 *)buffer + total,
						 count - total, cancellable, error);
		if (n < 0) {
			if (bytes_written)
				*bytes_written = total;
			return FALSE;
		}
		if (n == 0) {
			if (bytes_written)
				*bytes_written = total;
			return FALSE;
		}
		if ((gsize)n > count - total) {
			g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_FAILED,
					    "Stream wrote more bytes than requested");
			if (bytes_written)
				*bytes_written = total;
			return FALSE;
		}
		total += (gsize)n;
	}
	if (bytes_written)
		*bytes_written = total;
	return TRUE;
}

gssize g_output_stream_write_bytes(GOutputStream *stream, GBytes *bytes, GCancellable *cancellable,
				   GError **error)
{
	if (!stream || !bytes) {
		g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT,
				    "Invalid argument");
		return -1;
	}
	gsize size = 0;
	gconstpointer data = g_bytes_get_data(bytes, &size);
	gsize written = 0;
	if (!g_output_stream_write_all(stream, data, size, &written, cancellable, error))
		return -1;
	return (gssize)written;
}

gboolean g_output_stream_flush(GOutputStream *stream, GCancellable *cancellable, GError **error)
{
	if (!stream) {
		g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT,
				    "Invalid stream");
		return FALSE;
	}
	GOutputStreamClass *klass = G_OUTPUT_STREAM_GET_CLASS(stream);
	if (klass && klass->flush_fn)
		return klass->flush_fn(stream, cancellable, error);
	(void)cancellable;
	return TRUE;
}

gboolean g_output_stream_close(GOutputStream *stream, GCancellable *cancellable, GError **error)
{
	if (!stream) {
		g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT,
				    "Invalid stream");
		return FALSE;
	}
	GOutputStreamClass *klass = G_OUTPUT_STREAM_GET_CLASS(stream);
	if (klass && klass->close_fn)
		return klass->close_fn(stream, cancellable, error);
	return TRUE;
}

gboolean g_output_stream_is_closed(GOutputStream *stream)
{
	if (!stream)
		return FALSE;
	if (G_IS_FILE_OUTPUT_STREAM(stream))
		return ((GFileOutputStream *)stream)->closed;
	if (G_IS_MEMORY_OUTPUT_STREAM(stream))
		return dtk_memory_output_stream_is_closed(stream);
	return FALSE;
}

gboolean g_output_stream_has_pending(GOutputStream *stream)
{
	(void)stream;
	return FALSE;
}

/* GFileOutputStream */
G_DEFINE_TYPE(GFileOutputStream, g_file_output_stream, G_TYPE_OUTPUT_STREAM)

static void g_file_output_stream_init(GFileOutputStream *self)
{
	self->fd = -1;
	self->closed = FALSE;
}

static gssize dtk_file_output_write(GOutputStream *stream, const void *buffer, gsize count,
				    GCancellable *cancellable, GError **error)
{
	GFileOutputStream *self = G_FILE_OUTPUT_STREAM(stream);
	if (self->closed) {
		g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_CLOSED, "Stream is closed");
		return -1;
	}
	if (g_cancellable_set_error_if_cancelled(cancellable, error))
		return -1;
	if (count == 0)
		return 0;
	if (count > G_MAXSSIZE)
		count = G_MAXSSIZE;
	for (;;) {
		ssize_t n = write(self->fd, buffer, count);
		if (n < 0) {
			if (errno == EINTR) {
				if (g_cancellable_set_error_if_cancelled(cancellable, error))
					return -1;
				continue;
			}
			dtk_io_set_error(error, errno, "Error writing to file");
			return -1;
		}
		return (gssize)n;
	}
}

static gboolean dtk_file_output_flush(GOutputStream *stream, GCancellable *cancellable,
				      GError **error)
{
	GFileOutputStream *self = G_FILE_OUTPUT_STREAM(stream);
	if (self->closed) {
		g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_CLOSED, "Stream is closed");
		return FALSE;
	}
	if (g_cancellable_set_error_if_cancelled(cancellable, error))
		return FALSE;
	if (fsync(self->fd) != 0) {
		dtk_io_set_error(error, errno, "Error flushing file");
		return FALSE;
	}
	return TRUE;
}

static gboolean dtk_file_output_close(GOutputStream *stream, GCancellable *cancellable,
				      GError **error)
{
	GFileOutputStream *self = G_FILE_OUTPUT_STREAM(stream);
	(void)cancellable;
	if (self->closed)
		return TRUE;
	self->closed = TRUE;
	gint fd = self->fd;
	self->fd = -1;
	if (fd >= 0 && close(fd) != 0) {
		dtk_io_set_error(error, errno, "Error closing file");
		return FALSE;
	}
	return TRUE;
}

static void g_file_output_stream_finalize(GObject *object)
{
	GFileOutputStream *self = (GFileOutputStream *)object;
	if (!self->closed && self->fd >= 0) {
		close(self->fd);
		self->fd = -1;
		self->closed = TRUE;
	}
	G_OBJECT_CLASS(g_file_output_stream_parent_class)->finalize(object);
}

static void g_file_output_stream_class_init(GFileOutputStreamClass *klass)
{
	GOutputStreamClass *out_class = G_OUTPUT_STREAM_CLASS(klass);
	out_class->write_fn = dtk_file_output_write;
	out_class->flush_fn = dtk_file_output_flush;
	out_class->close_fn = dtk_file_output_close;
	G_OBJECT_CLASS(klass)->finalize = g_file_output_stream_finalize;
}

GFileOutputStream *dtk_file_output_stream_new(gint fd)
{
	GFileOutputStream *stream = g_object_new(G_TYPE_FILE_OUTPUT_STREAM, NULL);
	stream->fd = fd;
	return stream;
}
