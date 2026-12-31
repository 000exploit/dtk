/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK Wayland transport: wire-format marshalling and the AF_UNIX connection.
 *
 * Protocol message names, opcodes and signatures follow the public Wayland
 * core protocol and xdg-shell specifications (MIT licensed).  This file is an
 * independent implementation written for DTK and does not link libwayland.
 */
#ifndef DTK_WAYLAND_WIRE_H
#define DTK_WAYLAND_WIRE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#ifndef DTW_API
#define DTW_API __attribute__((visibility("default")))
#endif

/*
 * Outgoing message builder.  The buffer may hold one or more consecutive
 * messages; dtw_wire_put_fd() duplicates its argument so the caller keeps
 * ownership of the original descriptor.  File descriptors queued in the
 * buffer are closed by dtw_wire_buf_clear()/destroy() or transferred to the
 * connection by dtw_connection_queue().
 */
typedef struct DtwWireBuf {
	uint8_t *data;
	size_t len;
	size_t cap;
	int *fds;
	size_t nfds;
	size_t fds_cap;
	size_t msg_start;
	uint16_t msg_opcode;
	bool in_message;
} DtwWireBuf;

/* Incoming argument decoder over raw little-endian event body words. */
typedef struct DtwWireReader {
	const uint32_t *words;
	size_t nwords;
	size_t index;
	bool error;
} DtwWireReader;

typedef struct DtwEvent {
	uint32_t object_id;
	uint16_t opcode;
	uint16_t size;
	uint32_t *args;
	size_t nwords;
} DtwEvent;

typedef struct DtwConnection DtwConnection;

/* --- outgoing message builder --- */
DTW_API void dtw_wire_buf_init(DtwWireBuf *buf);
DTW_API void dtw_wire_buf_clear(DtwWireBuf *buf);
DTW_API void dtw_wire_buf_destroy(DtwWireBuf *buf);
DTW_API int dtw_wire_begin(DtwWireBuf *buf, uint32_t object_id, uint16_t opcode);
DTW_API int dtw_wire_end(DtwWireBuf *buf);
DTW_API int dtw_wire_put_uint32(DtwWireBuf *buf, uint32_t value);
DTW_API int dtw_wire_put_int32(DtwWireBuf *buf, int32_t value);
DTW_API int dtw_wire_put_string(DtwWireBuf *buf, const char *str);
DTW_API int dtw_wire_put_array(DtwWireBuf *buf, const void *data, size_t size);
DTW_API int dtw_wire_put_fd(DtwWireBuf *buf, int fd);

/* --- incoming argument decoder --- */
DTW_API void dtw_reader_init(DtwWireReader *reader, const uint32_t *words, size_t nwords);
DTW_API uint32_t dtw_reader_uint(DtwWireReader *reader);
DTW_API int32_t dtw_reader_int(DtwWireReader *reader);
DTW_API const char *dtw_reader_string(DtwWireReader *reader);
DTW_API const void *dtw_reader_array(DtwWireReader *reader, size_t *size);
DTW_API bool dtw_reader_ok(const DtwWireReader *reader);
DTW_API size_t dtw_reader_remaining(const DtwWireReader *reader);
DTW_API void dtw_reader_skip(DtwWireReader *reader, size_t words);

/* --- AF_UNIX connection --- */
/* Adopts fd on success (sets O_NONBLOCK and FD_CLOEXEC).  On failure the
 * caller still owns fd. */
DTW_API DtwConnection *dtw_connection_new_from_fd(int fd, char *errbuf, size_t errlen);
DTW_API void dtw_connection_destroy(DtwConnection *conn);
DTW_API int dtw_connection_get_fd(const DtwConnection *conn);
/* Moves the buffer's bytes and descriptors into the outgoing queue and
 * clears the buffer.  Returns 0 or -1 (errno). */
DTW_API int dtw_connection_queue(DtwConnection *conn, DtwWireBuf *buf);
/* 0 = everything written, 1 = would block (caller waits for POLLOUT),
 * -1 = fatal error (connection marked broken). */
DTW_API int dtw_connection_flush(DtwConnection *conn);
/* Nonblocking recvmsg + parse.  1 = data/events read, 0 = EAGAIN, -1 = error
 * (including EOF). */
DTW_API int dtw_connection_read(DtwConnection *conn);
DTW_API bool dtw_connection_has_event(const DtwConnection *conn);
DTW_API size_t dtw_connection_pending_events(const DtwConnection *conn);
/* Pops the oldest parsed event.  Returns 1 with *event filled (release with
 * dtw_event_destroy()), 0 if the queue is empty, -1 on error. */
DTW_API int dtw_connection_poll_event(DtwConnection *conn, DtwEvent *event);
DTW_API void dtw_event_destroy(DtwEvent *event);
/* Pops the next received file descriptor (caller closes it), or -1 when the
 * received-fd queue is empty.  Descriptors are queued in wire order. */
DTW_API int dtw_connection_pop_fd(DtwConnection *conn);
DTW_API size_t dtw_connection_pending_fds(const DtwConnection *conn);
/* Human readable fatal connection error, or NULL. */
DTW_API const char *dtw_connection_get_error(const DtwConnection *conn);

#ifdef __cplusplus
}
#endif

#endif /* DTK_WAYLAND_WIRE_H */
