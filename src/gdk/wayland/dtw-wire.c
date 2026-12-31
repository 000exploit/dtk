/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK Wayland transport: wire-format marshalling and the AF_UNIX connection.
 *
 * Wire layout implemented here follows the public Wayland protocol
 * specification (MIT):
 *   message header: u32 object id, u32 (size_bytes << 16) | opcode
 *   arguments: u32/int/fixed (4 bytes), string (u32 length incl. NUL +
 *   padded bytes), array (u32 byte length + padded bytes), new_id/object
 *   (u32), fd (no bytes; passed out-of-band via SCM_RIGHTS).
 * Messages are padded to 4 bytes, not 8; file descriptors form a FIFO that
 * matches the order of the messages that carried them.
 */
#include "dtw-wire.h"

#include <errno.h>
#include <fcntl.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

#define DTW_MAX_MSG_SIZE 0xffffu
#define DTW_MAX_RECV_FDS 64
#define DTW_MAX_FDS_PER_SEND 253
#define DTW_MAX_IN_BUFFER (1u << 20)

struct DtwConnection {
	int fd;
	bool broken;
	char error[192];

	uint8_t *in_data;
	size_t in_len;
	size_t in_cap;
	int *in_fds;
	size_t in_fd_start;
	size_t in_fd_count;
	size_t in_fd_cap;

	DtwEvent *events;
	size_t ev_head;
	size_t ev_count;
	size_t ev_cap;

	uint8_t *out_data;
	size_t out_start;
	size_t out_len;
	size_t out_cap;
	int *out_fds;
	size_t out_fd_start;
	size_t out_fd_count;
	size_t out_fd_cap;
};

static inline void put_le32(uint8_t *p, uint32_t v)
{
	p[0] = (uint8_t)(v & 0xffu);
	p[1] = (uint8_t)((v >> 8) & 0xffu);
	p[2] = (uint8_t)((v >> 16) & 0xffu);
	p[3] = (uint8_t)((v >> 24) & 0xffu);
}

static inline uint32_t get_le32(const uint8_t *p)
{
	return (uint32_t)p[0] | ((uint32_t)p[1] << 8) |
	       ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

/* ------------------------------------------------------------------ */
/* Outgoing message builder                                            */
/* ------------------------------------------------------------------ */

void dtw_wire_buf_init(DtwWireBuf *buf)
{
	if (!buf)
		return;
	memset(buf, 0, sizeof(*buf));
}

void dtw_wire_buf_clear(DtwWireBuf *buf)
{
	size_t i;

	if (!buf)
		return;
	for (i = 0; i < buf->nfds; i++)
		close(buf->fds[i]);
	buf->len = 0;
	buf->nfds = 0;
	buf->msg_start = 0;
	buf->msg_opcode = 0;
	buf->in_message = false;
}

void dtw_wire_buf_destroy(DtwWireBuf *buf)
{
	if (!buf)
		return;
	dtw_wire_buf_clear(buf);
	free(buf->data);
	free(buf->fds);
	memset(buf, 0, sizeof(*buf));
}

static int wire_reserve(DtwWireBuf *buf, size_t extra)
{
	size_t need, ncap;
	uint8_t *p;

	if (extra > SIZE_MAX - buf->len) {
		errno = EOVERFLOW;
		return -1;
	}
	need = buf->len + extra;
	if (need <= buf->cap)
		return 0;
	ncap = buf->cap ? buf->cap : 128;
	while (ncap < need) {
		if (ncap > SIZE_MAX / 2) {
			ncap = need;
			break;
		}
		ncap *= 2;
	}
	p = realloc(buf->data, ncap);
	if (!p) {
		errno = ENOMEM;
		return -1;
	}
	buf->data = p;
	buf->cap = ncap;
	return 0;
}

int dtw_wire_begin(DtwWireBuf *buf, uint32_t object_id, uint16_t opcode)
{
	size_t start;

	if (!buf || buf->in_message) {
		errno = EINVAL;
		return -1;
	}
	if (wire_reserve(buf, 8) < 0)
		return -1;
	start = buf->len;
	put_le32(buf->data + buf->len, object_id);
	buf->len += 4;
	/* Size is filled in by dtw_wire_end(). */
	put_le32(buf->data + buf->len, (uint32_t)opcode);
	buf->len += 4;
	buf->msg_start = start;
	buf->msg_opcode = opcode;
	buf->in_message = true;
	return 0;
}

int dtw_wire_end(DtwWireBuf *buf)
{
	size_t size, pad;

	if (!buf || !buf->in_message) {
		errno = EINVAL;
		return -1;
	}
	size = buf->len - buf->msg_start;
	pad = (4 - (size & 3)) & 3;
	if (size + pad > DTW_MAX_MSG_SIZE) {
		buf->len = buf->msg_start;
		buf->in_message = false;
		errno = EMSGSIZE;
		return -1;
	}
	if (pad) {
		if (wire_reserve(buf, pad) < 0)
			return -1;
		memset(buf->data + buf->len, 0, pad);
		buf->len += pad;
	}
	size = buf->len - buf->msg_start;
	put_le32(buf->data + buf->msg_start + 4,
		 ((uint32_t)size << 16) | (uint32_t)buf->msg_opcode);
	buf->in_message = false;
	return 0;
}

int dtw_wire_put_uint32(DtwWireBuf *buf, uint32_t value)
{
	if (!buf || wire_reserve(buf, 4) < 0)
		return -1;
	put_le32(buf->data + buf->len, value);
	buf->len += 4;
	return 0;
}

int dtw_wire_put_int32(DtwWireBuf *buf, int32_t value)
{
	return dtw_wire_put_uint32(buf, (uint32_t)value);
}

int dtw_wire_put_string(DtwWireBuf *buf, const char *str)
{
	size_t slen, words, bytes;

	if (!buf) {
		errno = EINVAL;
		return -1;
	}
	if (!str)
		return dtw_wire_put_uint32(buf, 0);
	slen = strlen(str) + 1;
	if (slen > UINT32_MAX) {
		errno = EOVERFLOW;
		return -1;
	}
	words = (slen + 3) / 4;
	bytes = words * 4;
	if (4 + bytes > DTW_MAX_MSG_SIZE) {
		errno = EMSGSIZE;
		return -1;
	}
	if (wire_reserve(buf, 4 + bytes) < 0)
		return -1;
	put_le32(buf->data + buf->len, (uint32_t)slen);
	buf->len += 4;
	memcpy(buf->data + buf->len, str, slen);
	if (bytes > slen)
		memset(buf->data + buf->len + slen, 0, bytes - slen);
	buf->len += bytes;
	return 0;
}

int dtw_wire_put_array(DtwWireBuf *buf, const void *data, size_t size)
{
	size_t words, padded;

	if (!buf) {
		errno = EINVAL;
		return -1;
	}
	if (size > 0 && !data) {
		errno = EINVAL;
		return -1;
	}
	if (size > UINT32_MAX) {
		errno = EOVERFLOW;
		return -1;
	}
	words = (size + 3) / 4;
	if (words > (SIZE_MAX - 4) / 4) {
		errno = EOVERFLOW;
		return -1;
	}
	padded = words * 4;
	if (4 + padded > DTW_MAX_MSG_SIZE) {
		errno = EMSGSIZE;
		return -1;
	}
	if (wire_reserve(buf, 4 + padded) < 0)
		return -1;
	put_le32(buf->data + buf->len, (uint32_t)size);
	buf->len += 4;
	if (size)
		memcpy(buf->data + buf->len, data, size);
	if (padded > size)
		memset(buf->data + buf->len + size, 0, padded - size);
	buf->len += padded;
	return 0;
}

int dtw_wire_put_fd(DtwWireBuf *buf, int fd)
{
	int dupfd;

	if (!buf) {
		errno = EINVAL;
		return -1;
	}
	if (fd < 0) {
		errno = EBADF;
		return -1;
	}
	dupfd = fcntl(fd, F_DUPFD_CLOEXEC, 0);
	if (dupfd < 0)
		return -1;
	if (buf->nfds == buf->fds_cap) {
		size_t ncap = buf->fds_cap ? buf->fds_cap * 2 : 4;
		int *p = realloc(buf->fds, ncap * sizeof(int));
		if (!p) {
			close(dupfd);
			errno = ENOMEM;
			return -1;
		}
		buf->fds = p;
		buf->fds_cap = ncap;
	}
	buf->fds[buf->nfds++] = dupfd;
	return 0;
}

/* ------------------------------------------------------------------ */
/* Incoming argument decoder                                           */
/* ------------------------------------------------------------------ */

void dtw_reader_init(DtwWireReader *reader, const uint32_t *words, size_t nwords)
{
	if (!reader)
		return;
	reader->words = words;
	reader->nwords = nwords;
	reader->index = 0;
	reader->error = false;
}

uint32_t dtw_reader_uint(DtwWireReader *reader)
{
	if (!reader || reader->error || reader->index >= reader->nwords) {
		if (reader)
			reader->error = true;
		return 0;
	}
	/* Event bodies keep their raw little-endian wire bytes so that string
	 * and array readers can return byte pointers directly; numeric fields
	 * are decoded here rather than relying on host byte order. */
	return get_le32((const uint8_t *)(reader->words + reader->index++));
}

int32_t dtw_reader_int(DtwWireReader *reader)
{
	return (int32_t)dtw_reader_uint(reader);
}

const char *dtw_reader_string(DtwWireReader *reader)
{
	uint32_t len;
	size_t words;
	const char *s;

	if (!reader || reader->error)
		return NULL;
	len = dtw_reader_uint(reader);
	if (reader->error)
		return NULL;
	if (len == 0)
		return NULL;
	words = ((size_t)len + 3) / 4;
	if (words > reader->nwords - reader->index) {
		reader->error = true;
		return NULL;
	}
	s = (const char *)(reader->words + reader->index);
	if (s[len - 1] != '\0') {
		reader->error = true;
		return NULL;
	}
	reader->index += words;
	return s;
}

const void *dtw_reader_array(DtwWireReader *reader, size_t *size)
{
	uint32_t len;
	size_t words;
	const void *p;

	if (size)
		*size = 0;
	if (!reader || reader->error)
		return NULL;
	len = dtw_reader_uint(reader);
	if (reader->error)
		return NULL;
	words = ((size_t)len + 3) / 4;
	if (words > reader->nwords - reader->index) {
		reader->error = true;
		return NULL;
	}
	p = words ? (const void *)(reader->words + reader->index) : NULL;
	reader->index += words;
	if (size)
		*size = len;
	return p;
}

bool dtw_reader_ok(const DtwWireReader *reader)
{
	return reader && !reader->error;
}

size_t dtw_reader_remaining(const DtwWireReader *reader)
{
	if (!reader || reader->error || reader->index > reader->nwords)
		return 0;
	return reader->nwords - reader->index;
}

void dtw_reader_skip(DtwWireReader *reader, size_t words)
{
	if (!reader || reader->error)
		return;
	if (words > reader->nwords - reader->index) {
		reader->error = true;
		reader->index = reader->nwords;
		return;
	}
	reader->index += words;
}

/* ------------------------------------------------------------------ */
/* Connection                                                          */
/* ------------------------------------------------------------------ */

static void conn_fail(DtwConnection *conn, const char *fmt, ...)
	__attribute__((format(printf, 2, 3)));

static void conn_fail(DtwConnection *conn, const char *fmt, ...)
{
	va_list ap;

	if (conn->broken)
		return;
	conn->broken = true;
	va_start(ap, fmt);
	vsnprintf(conn->error, sizeof(conn->error), fmt, ap);
	va_end(ap);
}

static int set_cloexec_nonblock(int fd)
{
	int flags, fdflags;

	flags = fcntl(fd, F_GETFL);
	if (flags < 0)
		return -1;
	if (fcntl(fd, F_SETFL, flags | O_NONBLOCK) < 0)
		return -1;
	fdflags = fcntl(fd, F_GETFD);
	if (fdflags < 0)
		return -1;
	if (fcntl(fd, F_SETFD, fdflags | FD_CLOEXEC) < 0)
		return -1;
	return 0;
}

DtwConnection *dtw_connection_new_from_fd(int fd, char *errbuf, size_t errlen)
{
	DtwConnection *conn;

	if (fd < 0) {
		if (errbuf && errlen)
			snprintf(errbuf, errlen, "invalid file descriptor");
		errno = EBADF;
		return NULL;
	}
	if (set_cloexec_nonblock(fd) < 0) {
		int saved = errno;
		if (errbuf && errlen)
			snprintf(errbuf, errlen, "cannot configure socket: %s", strerror(saved));
		errno = saved;
		return NULL;
	}
	conn = calloc(1, sizeof(*conn));
	if (!conn) {
		if (errbuf && errlen)
			snprintf(errbuf, errlen, "out of memory");
		errno = ENOMEM;
		return NULL;
	}
	conn->fd = fd;
	return conn;
}

static void fd_queue_close_pending(int *fds, size_t start, size_t count)
{
	size_t i;

	for (i = start; i < count; i++)
		if (fds[i] >= 0)
			close(fds[i]);
}

void dtw_connection_destroy(DtwConnection *conn)
{
	size_t i;

	if (!conn)
		return;
	if (conn->fd >= 0)
		close(conn->fd);
	free(conn->in_data);
	fd_queue_close_pending(conn->in_fds, conn->in_fd_start, conn->in_fd_count);
	free(conn->in_fds);
	for (i = 0; i < conn->ev_count; i++) {
		DtwEvent *ev = &conn->events[conn->ev_head + i];
		free(ev->args);
	}
	free(conn->events);
	free(conn->out_data);
	fd_queue_close_pending(conn->out_fds, conn->out_fd_start, conn->out_fd_count);
	free(conn->out_fds);
	free(conn);
}

int dtw_connection_get_fd(const DtwConnection *conn)
{
	return conn ? conn->fd : -1;
}

const char *dtw_connection_get_error(const DtwConnection *conn)
{
	return conn && conn->broken ? conn->error : NULL;
}

/* Reserve space in the outgoing buffers so queueing is atomic. */
static int out_reserve(DtwConnection *conn, size_t add_bytes, size_t add_fds)
{
	size_t live_bytes, live_fds, need, ncap;

	if (conn->out_start == conn->out_len)
		conn->out_start = conn->out_len = 0;
	if (conn->out_fd_start == conn->out_fd_count)
		conn->out_fd_start = conn->out_fd_count = 0;

	live_bytes = conn->out_len - conn->out_start;
	live_fds = conn->out_fd_count - conn->out_fd_start;
	if (add_bytes > SIZE_MAX - live_bytes || add_fds > SIZE_MAX - live_fds) {
		errno = EOVERFLOW;
		return -1;
	}

	if (conn->out_start > 0 && live_bytes + add_bytes > conn->out_cap) {
		memmove(conn->out_data, conn->out_data + conn->out_start, live_bytes);
		conn->out_len = live_bytes;
		conn->out_start = 0;
	}
	need = conn->out_len + add_bytes;
	if (need > conn->out_cap) {
		ncap = conn->out_cap ? conn->out_cap : 256;
		while (ncap < need) {
			if (ncap > SIZE_MAX / 2) {
				ncap = need;
				break;
			}
			ncap *= 2;
		}
		uint8_t *p = realloc(conn->out_data, ncap);
		if (!p) {
			errno = ENOMEM;
			return -1;
		}
		conn->out_data = p;
		conn->out_cap = ncap;
	}

	if (conn->out_fd_start > 0 && live_fds + add_fds > conn->out_fd_cap) {
		memmove(conn->out_fds, conn->out_fds + conn->out_fd_start,
			live_fds * sizeof(int));
		conn->out_fd_count = live_fds;
		conn->out_fd_start = 0;
	}
	need = conn->out_fd_count + add_fds;
	if (need > conn->out_fd_cap) {
		ncap = conn->out_fd_cap ? conn->out_fd_cap : 8;
		while (ncap < need)
			ncap *= 2;
		int *p = realloc(conn->out_fds, ncap * sizeof(int));
		if (!p) {
			errno = ENOMEM;
			return -1;
		}
		conn->out_fds = p;
		conn->out_fd_cap = ncap;
	}
	return 0;
}

int dtw_connection_queue(DtwConnection *conn, DtwWireBuf *buf)
{
	if (!conn || !buf) {
		errno = EINVAL;
		return -1;
	}
	if (conn->broken) {
		errno = EIO;
		return -1;
	}
	if (buf->in_message) {
		errno = EINVAL;
		return -1;
	}
	if (buf->len == 0 && buf->nfds == 0)
		return 0;
	if (out_reserve(conn, buf->len, buf->nfds) < 0)
		return -1;
	if (buf->len) {
		memcpy(conn->out_data + conn->out_len, buf->data, buf->len);
		conn->out_len += buf->len;
	}
	if (buf->nfds) {
		memcpy(conn->out_fds + conn->out_fd_count, buf->fds,
		       buf->nfds * sizeof(int));
		conn->out_fd_count += buf->nfds;
	}
	/* Descriptors were moved to the connection; do not close them. */
	buf->len = 0;
	buf->nfds = 0;
	buf->msg_start = 0;
	buf->msg_opcode = 0;
	buf->in_message = false;
	return 0;
}

int dtw_connection_flush(DtwConnection *conn)
{
	if (!conn) {
		errno = EINVAL;
		return -1;
	}
	if (conn->broken) {
		errno = EIO;
		return -1;
	}
	while (conn->out_start < conn->out_len) {
		struct iovec iov;
		struct msghdr msg;
		char cbuf[CMSG_SPACE(sizeof(int) * DTW_MAX_FDS_PER_SEND)];
		size_t nfds = 0;
		ssize_t n;
		bool sent_fds = false;

		memset(&msg, 0, sizeof(msg));
		iov.iov_base = conn->out_data + conn->out_start;
		iov.iov_len = conn->out_len - conn->out_start;
		msg.msg_iov = &iov;
		msg.msg_iovlen = 1;

		if (conn->out_fd_start < conn->out_fd_count) {
			struct cmsghdr *cmsg;

			nfds = conn->out_fd_count - conn->out_fd_start;
			if (nfds > DTW_MAX_FDS_PER_SEND)
				nfds = DTW_MAX_FDS_PER_SEND;
			memset(cbuf, 0, sizeof(cbuf));
			msg.msg_control = cbuf;
			msg.msg_controllen = CMSG_SPACE(sizeof(int) * nfds);
			cmsg = CMSG_FIRSTHDR(&msg);
			cmsg->cmsg_level = SOL_SOCKET;
			cmsg->cmsg_type = SCM_RIGHTS;
			cmsg->cmsg_len = CMSG_LEN(sizeof(int) * nfds);
			memcpy(CMSG_DATA(cmsg), conn->out_fds + conn->out_fd_start,
			       sizeof(int) * nfds);
			sent_fds = true;
		}

		do {
			n = sendmsg(conn->fd, &msg, MSG_NOSIGNAL);
		} while (n < 0 && errno == EINTR);

		if (n < 0) {
			if (errno == EAGAIN || errno == EWOULDBLOCK)
				return 1;
			conn_fail(conn, "Wayland write failed: %s", strerror(errno));
			return -1;
		}
		if (n == 0) {
			conn_fail(conn, "Wayland write returned zero");
			errno = EPIPE;
			return -1;
		}
		conn->out_start += (size_t)n;
		if (sent_fds) {
			size_t i;

			/* On Linux the whole control message is sent with the
			 * first positive byte count. */
			for (i = 0; i < nfds; i++)
				close(conn->out_fds[conn->out_fd_start + i]);
			conn->out_fd_start += nfds;
		}
	}

	if (conn->out_fd_start < conn->out_fd_count) {
		conn_fail(conn, "Wayland write queued descriptors without data");
		errno = EIO;
		return -1;
	}
	conn->out_start = 0;
	conn->out_len = 0;
	conn->out_fd_start = 0;
	conn->out_fd_count = 0;
	return 0;
}

static int in_fd_reserve(DtwConnection *conn, size_t add)
{
	size_t live, need, ncap;

	if (conn->in_fd_start == conn->in_fd_count)
		conn->in_fd_start = conn->in_fd_count = 0;
	live = conn->in_fd_count - conn->in_fd_start;
	if (add > SIZE_MAX - live) {
		errno = EOVERFLOW;
		return -1;
	}
	if (conn->in_fd_start > 0 && live + add > conn->in_fd_cap) {
		memmove(conn->in_fds, conn->in_fds + conn->in_fd_start,
			live * sizeof(int));
		conn->in_fd_count = live;
		conn->in_fd_start = 0;
	}
	need = conn->in_fd_count + add;
	if (need > conn->in_fd_cap) {
		ncap = conn->in_fd_cap ? conn->in_fd_cap : 8;
		while (ncap < need)
			ncap *= 2;
		int *p = realloc(conn->in_fds, ncap * sizeof(int));
		if (!p) {
			errno = ENOMEM;
			return -1;
		}
		conn->in_fds = p;
		conn->in_fd_cap = ncap;
	}
	return 0;
}

static int in_reserve(DtwConnection *conn, size_t add)
{
	size_t need, ncap;
	uint8_t *p;

	if (add > DTW_MAX_IN_BUFFER - conn->in_len ||
	    conn->in_len + add > DTW_MAX_IN_BUFFER) {
		errno = ENOSPC;
		return -1;
	}
	need = conn->in_len + add;
	if (need <= conn->in_cap)
		return 0;
	ncap = conn->in_cap ? conn->in_cap : 512;
	while (ncap < need) {
		if (ncap > SIZE_MAX / 2) {
			ncap = need;
			break;
		}
		ncap *= 2;
	}
	p = realloc(conn->in_data, ncap);
	if (!p) {
		errno = ENOMEM;
		return -1;
	}
	conn->in_data = p;
	conn->in_cap = ncap;
	return 0;
}

static int parse_events(DtwConnection *conn)
{
	size_t offset = 0;

	while (conn->in_len - offset >= 8) {
		const uint8_t *p = conn->in_data + offset;
		uint32_t object_id = get_le32(p);
		uint32_t header = get_le32(p + 4);
		uint32_t size = header >> 16;
		uint16_t opcode = (uint16_t)(header & 0xffffu);
		size_t nwords;
		uint32_t *args = NULL;
		DtwEvent *ev;

		if (size < 8 || (size & 3u) != 0) {
			conn_fail(conn, "malformed Wayland event header (size %u)", size);
			errno = EPROTO;
			return -1;
		}
		if (size > conn->in_len - offset)
			break;
		nwords = (size - 8) / 4;
		if (nwords) {
			args = malloc(nwords * sizeof(uint32_t));
			if (!args) {
				conn_fail(conn, "out of memory parsing event");
				errno = ENOMEM;
				return -1;
			}
			memcpy(args, p + 8, nwords * sizeof(uint32_t));
		}
		if (conn->ev_count && conn->ev_head + conn->ev_count == conn->ev_cap &&
		    conn->ev_head > 0) {
			memmove(conn->events, conn->events + conn->ev_head,
				conn->ev_count * sizeof(DtwEvent));
			conn->ev_head = 0;
		}
		if (conn->ev_head + conn->ev_count == conn->ev_cap) {
			size_t ncap = conn->ev_cap ? conn->ev_cap * 2 : 16;
			DtwEvent *ne;
			if (conn->ev_head > 0) {
				memmove(conn->events, conn->events + conn->ev_head,
					conn->ev_count * sizeof(DtwEvent));
				conn->ev_head = 0;
			}
			ne = realloc(conn->events, ncap * sizeof(DtwEvent));
			if (!ne) {
				free(args);
				conn_fail(conn, "out of memory growing event queue");
				errno = ENOMEM;
				return -1;
			}
			conn->events = ne;
			conn->ev_cap = ncap;
		}
		ev = &conn->events[conn->ev_head + conn->ev_count];
		ev->object_id = object_id;
		ev->opcode = opcode;
		ev->size = (uint16_t)size;
		ev->args = args;
		ev->nwords = nwords;
		conn->ev_count++;
		offset += size;
	}
	if (offset) {
		memmove(conn->in_data, conn->in_data + offset, conn->in_len - offset);
		conn->in_len -= offset;
	}
	return 0;
}

int dtw_connection_read(DtwConnection *conn)
{
	uint8_t buf[4096];
	char cbuf[CMSG_SPACE(sizeof(int) * DTW_MAX_RECV_FDS)];
	int received[DTW_MAX_RECV_FDS];
	size_t nreceived = 0, i;
	ssize_t n;
	struct iovec iov;
	struct msghdr msg;
	struct cmsghdr *cmsg;

	if (!conn) {
		errno = EINVAL;
		return -1;
	}
	if (conn->broken) {
		errno = EIO;
		return -1;
	}

	for (;;) {
		memset(&msg, 0, sizeof(msg));
		iov.iov_base = buf;
		iov.iov_len = sizeof(buf);
		msg.msg_iov = &iov;
		msg.msg_iovlen = 1;
		msg.msg_control = cbuf;
		msg.msg_controllen = sizeof(cbuf);
		n = recvmsg(conn->fd, &msg, MSG_CMSG_CLOEXEC);
		if (n < 0 && errno == EINTR)
			continue;
		break;
	}
	if (n < 0) {
		if (errno == EAGAIN || errno == EWOULDBLOCK)
			return 0;
		conn_fail(conn, "Wayland read failed: %s", strerror(errno));
		return -1;
	}
	if (n == 0) {
		conn_fail(conn, "Wayland connection closed by peer");
		errno = EPIPE;
		return -1;
	}

	for (cmsg = CMSG_FIRSTHDR(&msg); cmsg; cmsg = CMSG_NXTHDR(&msg, cmsg)) {
		size_t payload, nfds;

		if (cmsg->cmsg_level != SOL_SOCKET || cmsg->cmsg_type != SCM_RIGHTS)
			continue;
		if (cmsg->cmsg_len < CMSG_LEN(0)) {
			conn_fail(conn, "malformed SCM_RIGHTS control message");
			errno = EPROTO;
			goto fail_close_received;
		}
		payload = (size_t)cmsg->cmsg_len - CMSG_LEN(0);
		nfds = payload / sizeof(int);
		if (nfds == 0 || payload % sizeof(int) != 0 ||
		    nfds > DTW_MAX_RECV_FDS - nreceived) {
			conn_fail(conn, "invalid or excess SCM_RIGHTS descriptors");
			errno = EPROTO;
			goto fail_close_received;
		}
		for (i = 0; i < nfds; i++)
			memcpy(&received[nreceived + i],
			       (const uint8_t *)CMSG_DATA(cmsg) + i * sizeof(int),
			       sizeof(int));
		nreceived += nfds;
	}
	if (msg.msg_flags & MSG_CTRUNC) {
		conn_fail(conn, "truncated SCM_RIGHTS control message");
		errno = E2BIG;
		goto fail_close_received;
	}

	if (in_reserve(conn, (size_t)n) < 0 ||
	    (nreceived && in_fd_reserve(conn, nreceived) < 0)) {
		int saved = errno;
		conn_fail(conn, "out of memory buffering Wayland input: %s", strerror(saved));
		errno = saved;
		goto fail_close_received;
	}
	memcpy(conn->in_data + conn->in_len, buf, (size_t)n);
	conn->in_len += (size_t)n;
	for (i = 0; i < nreceived; i++)
		conn->in_fds[conn->in_fd_count++] = received[i];

	if (parse_events(conn) < 0)
		return -1;
	return 1;

fail_close_received:
	for (i = 0; i < nreceived; i++)
		close(received[i]);
	return -1;
}

bool dtw_connection_has_event(const DtwConnection *conn)
{
	return conn && conn->ev_count > 0;
}

size_t dtw_connection_pending_events(const DtwConnection *conn)
{
	return conn ? conn->ev_count : 0;
}

int dtw_connection_poll_event(DtwConnection *conn, DtwEvent *event)
{
	if (!conn || !event) {
		errno = EINVAL;
		return -1;
	}
	if (conn->ev_count == 0)
		return 0;
	*event = conn->events[conn->ev_head];
	conn->events[conn->ev_head].args = NULL;
	conn->events[conn->ev_head].nwords = 0;
	conn->ev_head++;
	conn->ev_count--;
	if (conn->ev_count == 0)
		conn->ev_head = 0;
	return 1;
}

void dtw_event_destroy(DtwEvent *event)
{
	if (!event)
		return;
	free(event->args);
	memset(event, 0, sizeof(*event));
}

int dtw_connection_pop_fd(DtwConnection *conn)
{
	int fd;

	if (!conn || conn->in_fd_start >= conn->in_fd_count)
		return -1;
	fd = conn->in_fds[conn->in_fd_start++];
	if (conn->in_fd_start == conn->in_fd_count)
		conn->in_fd_start = conn->in_fd_count = 0;
	return fd;
}

size_t dtw_connection_pending_fds(const DtwConnection *conn)
{
	if (!conn || conn->in_fd_start >= conn->in_fd_count)
		return 0;
	return conn->in_fd_count - conn->in_fd_start;
}
