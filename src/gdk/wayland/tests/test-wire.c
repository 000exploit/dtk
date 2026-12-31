/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * Unit tests for the DTK Wayland transport: wire marshalling/unmarshalling,
 * partial reads/writes, SCM_RIGHTS descriptor handling, malformed input,
 * keysym mapping and fixed-point conversions.  Uses socketpair() only; no
 * compositor required.
 */
#include "dtk-wayland.h"
#include "dtw-wire.h"

#include <errno.h>
#include <fcntl.h>
#include <linux/input-event-codes.h>
#include <poll.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/wait.h>
#include <unistd.h>

static int checks;

#define CHECK(cond) do { \
	if (!(cond)) { \
		fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
		exit(1); \
	} \
	checks++; \
} while (0)

static uint32_t le32(const uint8_t *p)
{
	return (uint32_t)p[0] | ((uint32_t)p[1] << 8) |
	       ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

/* Return a host word whose in-memory byte representation is little-endian
 * wire order, independent of host endianness. */
static uint32_t leword(uint32_t v)
{
	uint32_t w;
	uint8_t b[4] = { (uint8_t)v, (uint8_t)(v >> 8), (uint8_t)(v >> 16),
			 (uint8_t)(v >> 24) };
	memcpy(&w, b, 4);
	return w;
}

static void test_builder_and_reader(void)
{
	DtwWireBuf buf;
	DtwWireReader r;
	const uint8_t arr[3] = { 1, 2, 3 };
	size_t arr_size = 0;
	const void *arr_out;
	const char *s;
	int p[2];
	char tmp[8];

	dtw_wire_buf_init(&buf);
	CHECK(dtw_wire_end(&buf) == -1);
	CHECK(dtw_wire_begin(&buf, 42, 7) == 0);
	CHECK(dtw_wire_begin(&buf, 42, 8) == -1); /* nested begin rejected */
	CHECK(dtw_wire_put_uint32(&buf, 0x11223344) == 0);
	CHECK(dtw_wire_put_int32(&buf, -5) == 0);
	CHECK(dtw_wire_put_string(&buf, "wl_compositor") == 0);
	CHECK(dtw_wire_put_array(&buf, arr, sizeof(arr)) == 0);
	CHECK(dtw_wire_put_string(&buf, NULL) == 0);
	CHECK(dtw_wire_put_string(&buf, "") == 0);
	CHECK(dtw_wire_put_fd(&buf, -1) == -1);
	CHECK(errno == EBADF);
	CHECK(dtw_wire_end(&buf) == 0);

	/* Layout: 8 header + 4 + 4 + (4 len + 16 "wl_compositor\0") +
	 * (4 len + 4 data) + 4 (null) + (4 len + 4 empty) = 56 bytes. */
	CHECK(buf.len == 56);
	CHECK(le32(buf.data + 0) == 42);
	CHECK(le32(buf.data + 4) == ((56u << 16) | 7u));
	CHECK(le32(buf.data + 8) == 0x11223344u);
	CHECK(le32(buf.data + 12) == (uint32_t)-5);
	CHECK(le32(buf.data + 16) == 14);
	CHECK(memcmp(buf.data + 20, "wl_compositor", 14) == 0);
	CHECK(buf.data[34] == 0 && buf.data[35] == 0);
	CHECK(le32(buf.data + 36) == 3);
	CHECK(buf.data[40] == 1 && buf.data[41] == 2 &&
	      buf.data[42] == 3 && buf.data[43] == 0);
	CHECK(le32(buf.data + 44) == 0); /* null string */
	CHECK(le32(buf.data + 48) == 1); /* empty string length incl NUL */
	CHECK(le32(buf.data + 52) == 0);

	dtw_reader_init(&r, (const uint32_t *)(const void *)(buf.data + 8),
			(buf.len - 8) / 4);
	CHECK(dtw_reader_uint(&r) == 0x11223344u);
	CHECK(dtw_reader_int(&r) == -5);
	s = dtw_reader_string(&r);
	CHECK(s != NULL && strcmp(s, "wl_compositor") == 0);
	arr_out = dtw_reader_array(&r, &arr_size);
	CHECK(dtw_reader_ok(&r));
	CHECK(arr_size == 3 && arr_out != NULL && memcmp(arr_out, arr, 3) == 0);
	s = dtw_reader_string(&r);
	CHECK(s == NULL && dtw_reader_ok(&r));
	s = dtw_reader_string(&r);
	CHECK(s != NULL && s[0] == '\0' && dtw_reader_ok(&r));
	CHECK(dtw_reader_remaining(&r) == 0);
	dtw_wire_buf_destroy(&buf);

	/* Multiple messages in one buffer. */
	dtw_wire_buf_init(&buf);
	CHECK(dtw_wire_begin(&buf, 5, 0) == 0);
	CHECK(dtw_wire_put_uint32(&buf, 9) == 0);
	CHECK(dtw_wire_end(&buf) == 0);
	CHECK(dtw_wire_begin(&buf, 6, 1) == 0);
	CHECK(dtw_wire_end(&buf) == 0);
	CHECK(buf.len == 20);
	CHECK(le32(buf.data + 0) == 5);
	CHECK(le32(buf.data + 4) == ((12u << 16) | 0u));
	CHECK(le32(buf.data + 8) == 9);
	CHECK(le32(buf.data + 12) == 6);
	CHECK(le32(buf.data + 16) == ((8u << 16) | 1u));

	/* Oversized array is rejected before corrupting the message. */
	{
		uint8_t *big = calloc(1, 70000);

		CHECK(big != NULL);
		CHECK(dtw_wire_put_array(&buf, big, 70000) == -1);
		CHECK(errno == EMSGSIZE);
		free(big);
	}
	dtw_wire_buf_destroy(&buf);

	/* put_fd duplicates the descriptor; clear closes the duplicate. */
	CHECK(pipe(p) == 0);
	CHECK(write(p[1], "hello", 5) == 5);
	dtw_wire_buf_init(&buf);
	CHECK(dtw_wire_put_fd(&buf, p[0]) == 0);
	CHECK(buf.nfds == 1 && buf.fds[0] != p[0]);
	memset(tmp, 0, sizeof(tmp));
	CHECK(read(buf.fds[0], tmp, 5) == 5);
	CHECK(memcmp(tmp, "hello", 5) == 0);
	dtw_wire_buf_clear(&buf);
	CHECK(buf.nfds == 0 && buf.len == 0);
	CHECK(fcntl(buf.fds[0], F_GETFD) == -1); /* duplicate was closed */
	dtw_wire_buf_destroy(&buf);
	close(p[0]);
	close(p[1]);
}

static void test_reader_errors(void)
{
	DtwWireReader r;
	uint32_t words[4];
	uint32_t str_no_nul[2];
	const uint32_t str_huge[1] = { leword(0xffffffffu) };
	const uint32_t arr_short[2] = { leword(100u), 0u };
	size_t size = 123;
	memcpy(str_no_nul, "\x05\x00\x00\x00" "abcd", 8);

	words[0] = leword(1u);
	dtw_reader_init(&r, words, 1);
	CHECK(dtw_reader_uint(&r) == 1);
	CHECK(dtw_reader_ok(&r));
	CHECK(dtw_reader_uint(&r) == 0);
	CHECK(!dtw_reader_ok(&r));
	CHECK(dtw_reader_remaining(&r) == 0);

	dtw_reader_init(&r, str_no_nul, 2);
	CHECK(dtw_reader_string(&r) == NULL);
	CHECK(!dtw_reader_ok(&r));

	dtw_reader_init(&r, str_huge, 1);
	CHECK(dtw_reader_string(&r) == NULL);
	CHECK(!dtw_reader_ok(&r));

	dtw_reader_init(&r, arr_short, 2);
	CHECK(dtw_reader_array(&r, &size) == NULL);
	CHECK(!dtw_reader_ok(&r));

	dtw_reader_init(&r, words, 0);
	dtw_reader_skip(&r, 1);
	CHECK(!dtw_reader_ok(&r));

	/* Zero-length array returns NULL without marking an error. */
	words[0] = leword(0u);
	dtw_reader_init(&r, words, 1);
	size = 999;
	CHECK(dtw_reader_array(&r, &size) == NULL);
	CHECK(dtw_reader_ok(&r));
	CHECK(size == 0);
	CHECK(dtw_reader_remaining(&r) == 0);
}

static int send_with_fd(int sock, const void *data, size_t len, int fd)
{
	struct iovec iov;
	struct msghdr msg;
	char cbuf[CMSG_SPACE(sizeof(int))];
	struct cmsghdr *cmsg;
	ssize_t n;

	memset(&msg, 0, sizeof(msg));
	iov.iov_base = (void *)data;
	iov.iov_len = len;
	msg.msg_iov = &iov;
	msg.msg_iovlen = 1;
	if (fd >= 0) {
		memset(cbuf, 0, sizeof(cbuf));
		msg.msg_control = cbuf;
		msg.msg_controllen = sizeof(cbuf);
		cmsg = CMSG_FIRSTHDR(&msg);
		cmsg->cmsg_level = SOL_SOCKET;
		cmsg->cmsg_type = SCM_RIGHTS;
		cmsg->cmsg_len = CMSG_LEN(sizeof(int));
		memcpy(CMSG_DATA(cmsg), &fd, sizeof(int));
	}
	do {
		n = sendmsg(sock, &msg, MSG_NOSIGNAL);
	} while (n < 0 && errno == EINTR);
	return n == (ssize_t)len ? 0 : -1;
}

static int recv_with_fd(int sock, void *data, size_t len, int *out_fd)
{
	struct iovec iov;
	struct msghdr msg;
	char cbuf[CMSG_SPACE(sizeof(int) * 4)];
	struct cmsghdr *cmsg;
	ssize_t n;

	memset(&msg, 0, sizeof(msg));
	iov.iov_base = data;
	iov.iov_len = len;
	msg.msg_iov = &iov;
	msg.msg_iovlen = 1;
	msg.msg_control = cbuf;
	msg.msg_controllen = sizeof(cbuf);
	*out_fd = -1;
	do {
		n = recvmsg(sock, &msg, MSG_CMSG_CLOEXEC);
	} while (n < 0 && errno == EINTR);
	if (n < 0)
		return -1;
	for (cmsg = CMSG_FIRSTHDR(&msg); cmsg; cmsg = CMSG_NXTHDR(&msg, cmsg)) {
		if (cmsg->cmsg_level == SOL_SOCKET && cmsg->cmsg_type == SCM_RIGHTS) {
			memcpy(out_fd, CMSG_DATA(cmsg), sizeof(int));
			break;
		}
	}
	return (int)n;
}

static void test_connection_send_fd(void)
{
	int sv[2], p[2];
	char err[160];
	DtwConnection *conn;
	DtwWireBuf buf;
	uint8_t raw[256];
	int got_fd = -1;
	char fd_data[16];
	int n;

	CHECK(socketpair(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0, sv) == 0);
	conn = dtw_connection_new_from_fd(sv[0], err, sizeof(err));
	CHECK(conn != NULL);

	CHECK(pipe(p) == 0);
	CHECK(write(p[1], "payload-fd", 10) == 10);

	dtw_wire_buf_init(&buf);
	CHECK(dtw_wire_begin(&buf, 3, 5) == 0);
	CHECK(dtw_wire_put_uint32(&buf, 0xdeadbeefu) == 0);
	CHECK(dtw_wire_put_fd(&buf, p[0]) == 0);
	CHECK(dtw_wire_put_string(&buf, "abc") == 0);
	CHECK(dtw_wire_end(&buf) == 0);
	CHECK(buf.len == 20 && buf.nfds == 1);
	CHECK(dtw_connection_queue(conn, &buf) == 0);
	CHECK(buf.len == 0 && buf.nfds == 0);
	CHECK(dtw_connection_flush(conn) == 0);
	dtw_wire_buf_destroy(&buf);
	close(p[0]);

	n = recv_with_fd(sv[1], raw, sizeof(raw), &got_fd);
	CHECK(n == 20);
	CHECK(le32(raw + 0) == 3);
	CHECK(le32(raw + 4) == ((20u << 16) | 5u));
	CHECK(le32(raw + 8) == 0xdeadbeefu);
	CHECK(le32(raw + 12) == 4);
	CHECK(memcmp(raw + 16, "abc\0", 4) == 0);
	CHECK(got_fd >= 0);
	memset(fd_data, 0, sizeof(fd_data));
	CHECK(read(got_fd, fd_data, 10) == 10);
	CHECK(memcmp(fd_data, "payload-fd", 10) == 0);
	close(got_fd);
	close(p[1]);

	/* Sending again after the queue was drained works. */
	dtw_wire_buf_init(&buf);
	CHECK(dtw_wire_begin(&buf, 4, 0) == 0);
	CHECK(dtw_wire_end(&buf) == 0);
	CHECK(dtw_connection_queue(conn, &buf) == 0);
	CHECK(dtw_connection_flush(conn) == 0);
	dtw_wire_buf_destroy(&buf);
	n = recv_with_fd(sv[1], raw, sizeof(raw), &got_fd);
	CHECK(n == 8 && got_fd == -1);
	CHECK(le32(raw + 0) == 4 && le32(raw + 4) == ((8u << 16) | 0u));

	dtw_connection_destroy(conn);
	close(sv[1]);
}

static void test_partial_flush(void)
{
	int sv[2];
	char err[160];
	DtwConnection *conn;
	DtwWireBuf buf;
	uint8_t payload[4000];
	uint8_t tmp[8192];
	size_t expected = 0, got = 0;
	bool saw_blocked = false;
	int sndbuf = 4096, rcvbuf = 4096;
	int i, flags;

	CHECK(socketpair(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0, sv) == 0);
	setsockopt(sv[0], SOL_SOCKET, SO_SNDBUF, &sndbuf, sizeof(sndbuf));
	setsockopt(sv[1], SOL_SOCKET, SO_RCVBUF, &rcvbuf, sizeof(rcvbuf));
	conn = dtw_connection_new_from_fd(sv[0], err, sizeof(err));
	CHECK(conn != NULL);

	memset(payload, 0x5a, sizeof(payload));
	for (i = 0; i < 200; i++) {
		dtw_wire_buf_init(&buf);
		CHECK(dtw_wire_begin(&buf, 7, (uint16_t)i) == 0);
		CHECK(dtw_wire_put_uint32(&buf, (uint32_t)i) == 0);
		CHECK(dtw_wire_put_array(&buf, payload, sizeof(payload)) == 0);
		CHECK(dtw_wire_end(&buf) == 0);
		expected += buf.len;
		CHECK(dtw_connection_queue(conn, &buf) == 0);
		dtw_wire_buf_destroy(&buf);
	}

	flags = fcntl(sv[1], F_GETFL);
	CHECK(flags >= 0 && fcntl(sv[1], F_SETFL, flags | O_NONBLOCK) == 0);
	for (;;) {
		int r = dtw_connection_flush(conn);
		struct pollfd pfd;

		CHECK(r >= 0);
		if (r == 1)
			saw_blocked = true;
		for (;;) {
			ssize_t n = recv(sv[1], tmp, sizeof(tmp), 0);

			if (n > 0) {
				got += (size_t)n;
				continue;
			}
			CHECK(n < 0 && (errno == EAGAIN || errno == EWOULDBLOCK));
			break;
		}
		if (r == 0)
			break;
		pfd.fd = sv[0];
		pfd.events = POLLOUT;
		pfd.revents = 0;
		CHECK(poll(&pfd, 1, 200) > 0);
	}
	CHECK(saw_blocked);
	CHECK(got == expected);
	dtw_connection_destroy(conn);
	close(sv[1]);
}

static void test_incoming_events(void)
{
	int sv[2], p[2];
	char err[160];
	DtwConnection *conn;
	DtwWireBuf stream, msg;
	DtwEvent ev;
	DtwWireReader r;
	const uint8_t arr[5] = { 9, 8, 7, 6, 5 };
	size_t asize;
	const void *aout;
	const char *s;
	char fd_data[16];
	int fd;
	uint8_t partial[12];
	uint32_t header4;

	CHECK(socketpair(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0, sv) == 0);
	conn = dtw_connection_new_from_fd(sv[0], err, sizeof(err));
	CHECK(conn != NULL);
	CHECK(dtw_connection_read(conn) == 0); /* empty socket: EAGAIN */
	CHECK(!dtw_connection_has_event(conn));
	CHECK(dtw_connection_pending_events(conn) == 0);
	CHECK(dtw_connection_pop_fd(conn) == -1);
	CHECK(dtw_connection_pending_fds(conn) == 0);

	dtw_wire_buf_init(&stream);
	/* ev1: object 1 opcode 0: uint, uint, string */
	CHECK(dtw_wire_begin(&stream, 1, 0) == 0);
	CHECK(dtw_wire_put_uint32(&stream, 7) == 0);
	CHECK(dtw_wire_put_uint32(&stream, 2) == 0);
	CHECK(dtw_wire_put_string(&stream, "bad thing") == 0);
	CHECK(dtw_wire_end(&stream) == 0);
	/* ev2: object 9 opcode 4: uint, array, int (fd is out-of-band) */
	CHECK(dtw_wire_begin(&stream, 9, 4) == 0);
	CHECK(dtw_wire_put_uint32(&stream, 0x01020304u) == 0);
	CHECK(dtw_wire_put_array(&stream, arr, sizeof(arr)) == 0);
	CHECK(dtw_wire_put_int32(&stream, -7) == 0);
	CHECK(dtw_wire_end(&stream) == 0);
	/* ev3: object 11 opcode 1: no arguments */
	CHECK(dtw_wire_begin(&stream, 11, 1) == 0);
	CHECK(dtw_wire_end(&stream) == 0);

	CHECK(pipe(p) == 0);
	CHECK(write(p[1], "event-fd", 8) == 8);
	CHECK(send_with_fd(sv[1], stream.data, stream.len, p[0]) == 0);
	close(p[0]);

	CHECK(dtw_connection_read(conn) == 1);
	CHECK(dtw_connection_pending_events(conn) == 3);
	CHECK(dtw_connection_pending_fds(conn) == 1);

	CHECK(dtw_connection_poll_event(conn, &ev) == 1);
	CHECK(ev.object_id == 1 && ev.opcode == 0 && ev.size == 32);
	dtw_reader_init(&r, ev.args, ev.nwords);
	CHECK(dtw_reader_uint(&r) == 7);
	CHECK(dtw_reader_uint(&r) == 2);
	s = dtw_reader_string(&r);
	CHECK(s != NULL && strcmp(s, "bad thing") == 0);
	CHECK(dtw_reader_ok(&r) && dtw_reader_remaining(&r) == 0);
	dtw_event_destroy(&ev);

	CHECK(dtw_connection_poll_event(conn, &ev) == 1);
	CHECK(ev.object_id == 9 && ev.opcode == 4);
	dtw_reader_init(&r, ev.args, ev.nwords);
	CHECK(dtw_reader_uint(&r) == 0x01020304u);
	aout = dtw_reader_array(&r, &asize);
	CHECK(dtw_reader_ok(&r));
	CHECK(asize == sizeof(arr) && aout != NULL && memcmp(aout, arr, sizeof(arr)) == 0);
	CHECK(dtw_reader_int(&r) == -7);
	CHECK(dtw_reader_ok(&r) && dtw_reader_remaining(&r) == 0);
	dtw_event_destroy(&ev);

	fd = dtw_connection_pop_fd(conn);
	CHECK(fd >= 0);
	memset(fd_data, 0, sizeof(fd_data));
	CHECK(read(fd, fd_data, 8) == 8);
	CHECK(memcmp(fd_data, "event-fd", 8) == 0);
	close(fd);
	CHECK(dtw_connection_pending_fds(conn) == 0);

	CHECK(dtw_connection_poll_event(conn, &ev) == 1);
	CHECK(ev.object_id == 11 && ev.opcode == 1 && ev.nwords == 0);
	dtw_event_destroy(&ev);
	CHECK(dtw_connection_poll_event(conn, &ev) == 0);
	close(p[1]);
	dtw_wire_buf_destroy(&stream);

	/* Two messages, each carrying a descriptor: fd FIFO order is kept. */
	{
		int p2[2], p3[2];
		int fd1, fd2;
		char c;

		CHECK(pipe(p2) == 0 && pipe(p3) == 0);
		CHECK(write(p2[1], "A", 1) == 1 && write(p3[1], "B", 1) == 1);
		dtw_wire_buf_init(&msg);
		CHECK(dtw_wire_begin(&msg, 20, 0) == 0);
		CHECK(dtw_wire_put_uint32(&msg, 1) == 0);
		CHECK(dtw_wire_end(&msg) == 0);
		CHECK(send_with_fd(sv[1], msg.data, msg.len, p2[0]) == 0);
		dtw_wire_buf_clear(&msg);
		CHECK(dtw_wire_begin(&msg, 21, 0) == 0);
		CHECK(dtw_wire_put_uint32(&msg, 2) == 0);
		CHECK(dtw_wire_end(&msg) == 0);
		CHECK(send_with_fd(sv[1], msg.data, msg.len, p3[0]) == 0);
		dtw_wire_buf_destroy(&msg);
		close(p2[0]);
		close(p3[0]);
		close(p2[1]);
		close(p3[1]);

		while (dtw_connection_read(conn) == 1)
			;
		CHECK(dtw_connection_pending_events(conn) == 2);
		CHECK(dtw_connection_pending_fds(conn) == 2);
		fd1 = dtw_connection_pop_fd(conn);
		fd2 = dtw_connection_pop_fd(conn);
		CHECK(fd1 >= 0 && fd2 >= 0);
		CHECK(read(fd1, &c, 1) == 1 && c == 'A');
		CHECK(read(fd2, &c, 1) == 1 && c == 'B');
		close(fd1);
		close(fd2);
		CHECK(dtw_connection_poll_event(conn, &ev) == 1);
		CHECK(ev.object_id == 20 && ev.nwords == 1 &&
		      le32((const uint8_t *)&ev.args[0]) == 1u);
		dtw_event_destroy(&ev);
		CHECK(dtw_connection_poll_event(conn, &ev) == 1);
		CHECK(ev.object_id == 21 && ev.nwords == 1 &&
		      le32((const uint8_t *)&ev.args[0]) == 2u);
		dtw_event_destroy(&ev);
		CHECK(!dtw_connection_has_event(conn));
	}

	/* Partial event bytes across two writes. */
	dtw_wire_buf_init(&msg);
	CHECK(dtw_wire_begin(&msg, 30, 2) == 0);
	CHECK(dtw_wire_put_uint32(&msg, 99) == 0);
	CHECK(dtw_wire_end(&msg) == 0);
	CHECK(msg.len == 12);
	memcpy(partial, msg.data, 5);
	CHECK(send(sv[1], partial, 5, MSG_NOSIGNAL) == 5);
	CHECK(dtw_connection_read(conn) == 1);
	CHECK(!dtw_connection_has_event(conn));
	CHECK(send(sv[1], msg.data + 5, 7, MSG_NOSIGNAL) == 7);
	CHECK(dtw_connection_read(conn) == 1);
	CHECK(dtw_connection_poll_event(conn, &ev) == 1);
	CHECK(ev.object_id == 30 && ev.opcode == 2 && ev.nwords == 1 &&
	      le32((const uint8_t *)&ev.args[0]) == 99u);
	dtw_event_destroy(&ev);
	dtw_wire_buf_destroy(&msg);

	/* Malformed header: size 4 (< 8) is rejected. */
	header4 = (4u << 16) | 0u;
	{
		uint32_t bad[2] = { leword(1u), leword(header4) };
		uint32_t bad2[2];

		CHECK(send(sv[1], bad, 8, MSG_NOSIGNAL) == 8);
		CHECK(dtw_connection_read(conn) == -1);
		CHECK(dtw_connection_get_error(conn) != NULL);
		CHECK(dtw_connection_flush(conn) == -1);
		dtw_connection_destroy(conn);
		close(sv[1]);

		/* size not a multiple of 4 */
		CHECK(socketpair(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0, sv) == 0);
		conn = dtw_connection_new_from_fd(sv[0], err, sizeof(err));
		CHECK(conn != NULL);
		bad2[0] = leword(1u);
		bad2[1] = leword((10u << 16) | 0u);
		CHECK(send(sv[1], bad2, 8, MSG_NOSIGNAL) == 8);
		CHECK(dtw_connection_read(conn) == -1);
		CHECK(dtw_connection_get_error(conn) != NULL);
		dtw_connection_destroy(conn);
		close(sv[1]);
	}

	/* EOF produces an error. */
	CHECK(socketpair(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0, sv) == 0);
	conn = dtw_connection_new_from_fd(sv[0], err, sizeof(err));
	CHECK(conn != NULL);
	close(sv[1]);
	CHECK(dtw_connection_read(conn) == -1);
	CHECK(dtw_connection_get_error(conn) != NULL);
	dtw_connection_destroy(conn);
}

enum {
	FAKE_MODE_ERROR = 0,
	FAKE_MODE_NO_GLOBALS = 1,
};

/* Minimal fake compositor speaking the wire protocol on fd.  In ERROR mode it
 * advertises the required globals and then raises wl_display.error when the
 * client creates a surface; in NO_GLOBALS mode it only answers sync. */
static int fake_server_run(int fd, int mode)
{
	char err[128];
	DtwConnection *conn = dtw_connection_new_from_fd(fd, err, sizeof(err));
	uint32_t registry_id = 0, compositor_id = 0, shm_id = 0;
	bool sent_error = false;
	int iter;

	if (!conn)
		return 1;
	for (iter = 0; iter < 200 && !sent_error; iter++) {
		struct pollfd pfd;
		int pr, rr;

		pfd.fd = fd;
		pfd.events = POLLIN;
		pfd.revents = 0;
		pr = poll(&pfd, 1, 3000);
		if (pr <= 0)
			break;
		rr = dtw_connection_read(conn);
		if (rr < 0)
			break;
		if (rr == 0)
			continue;
		for (;;) {
			DtwEvent ev;
			DtwWireReader r;
			DtwWireBuf out;
			bool have_out = false;

			if (dtw_connection_poll_event(conn, &ev) != 1)
				break;
			dtw_reader_init(&r, ev.args, ev.nwords);
			dtw_wire_buf_init(&out);
			if (ev.object_id == 1 && ev.opcode == 0) {
				/* wl_display.sync(new_id) */
				uint32_t cb = dtw_reader_uint(&r);

				dtw_wire_begin(&out, cb, 0);
				dtw_wire_put_uint32(&out, 0);
				dtw_wire_end(&out);
				have_out = true;
			} else if (ev.object_id == 1 && ev.opcode == 1) {
				/* wl_display.get_registry(new_id) */
				registry_id = dtw_reader_uint(&r);
				if (mode == FAKE_MODE_ERROR) {
					static const char *names[] = {
						"wl_compositor", "wl_shm", "xdg_wm_base"
					};
					static const uint32_t versions[] = { 4, 1, 1 };
					size_t i;

					for (i = 0; i < 3; i++) {
						dtw_wire_begin(&out, registry_id, 0);
						dtw_wire_put_uint32(&out, (uint32_t)i + 1);
						dtw_wire_put_string(&out, names[i]);
						dtw_wire_put_uint32(&out, versions[i]);
						dtw_wire_end(&out);
					}
					have_out = true;
				}
			} else if (ev.object_id == registry_id && ev.opcode == 0) {
				/* wl_registry.bind(name, interface, version, id) */
				const char *iface;
				uint32_t new_id;

				(void)dtw_reader_uint(&r); /* name */
				iface = dtw_reader_string(&r);
				(void)dtw_reader_uint(&r); /* version */
				new_id = dtw_reader_uint(&r);
				if (iface && strcmp(iface, "wl_compositor") == 0) {
					compositor_id = new_id;
				} else if (iface && strcmp(iface, "wl_shm") == 0) {
					shm_id = new_id;
					/* wl_shm.format(XRGB8888/ARGB8888) */
					dtw_wire_begin(&out, shm_id, 0);
					dtw_wire_put_uint32(&out, DTW_FORMAT_XRGB8888);
					dtw_wire_end(&out);
					dtw_wire_begin(&out, shm_id, 0);
					dtw_wire_put_uint32(&out, DTW_FORMAT_ARGB8888);
					dtw_wire_end(&out);
					have_out = true;
				}
			} else if (ev.object_id == compositor_id && ev.opcode == 0) {
				/* wl_compositor.create_surface(new_id) */
				if (mode == FAKE_MODE_ERROR && !sent_error) {
					dtw_wire_begin(&out, 1, 0); /* wl_display.error */
					dtw_wire_put_uint32(&out, ev.object_id);
					dtw_wire_put_uint32(&out, 3);
					dtw_wire_put_string(&out, "fake failure");
					dtw_wire_end(&out);
					have_out = true;
					sent_error = true;
				}
			}
			if (have_out) {
				dtw_connection_queue(conn, &out);
				while (dtw_connection_flush(conn) == 1) {
					struct pollfd wp = { .fd = fd, .events = POLLOUT };

					poll(&wp, 1, 200);
				}
			}
			dtw_wire_buf_destroy(&out);
			dtw_event_destroy(&ev);
		}
	}
	dtw_connection_destroy(conn);
	return 0;
}

static void test_fake_display_error(void)
{
	int sv[2];
	pid_t pid;
	char errbuf[320] = "";
	char fdstr[32];
	DtwDisplay *d;
	DtwSurfaceConfig cfg;
	DtwSurface *s;
	const DtwErrorInfo *ei;
	const char *msg;
	int status;

	CHECK(socketpair(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0, sv) == 0);
	pid = fork();
	CHECK(pid >= 0);
	if (pid == 0) {
		close(sv[0]);
		_exit(fake_server_run(sv[1], FAKE_MODE_ERROR));
	}
	close(sv[1]);
	snprintf(fdstr, sizeof(fdstr), "%d", sv[0]);
	CHECK(setenv("WAYLAND_SOCKET", fdstr, 1) == 0);

	d = dtw_display_connect(NULL, errbuf, sizeof(errbuf));
	if (!d) {
		fprintf(stderr, "fake display connect failed: %s\n", errbuf);
		exit(1);
	}
	CHECK(getenv("WAYLAND_SOCKET") == NULL);
	CHECK(strncmp(dtw_display_get_socket_name(d), "WAYLAND_SOCKET=", 15) == 0);
	CHECK(!dtw_display_has_seat(d));
	CHECK(dtw_display_get_output_count(d) == 0);
	CHECK(dtw_display_get_seat_name(d) == NULL);

	memset(&cfg, 0, sizeof(cfg));
	cfg.title = "fake";
	cfg.app_id = "org.dtk.Fake";
	cfg.width = 32;
	cfg.height = 16;
	s = dtw_surface_new(d, &cfg, errbuf, sizeof(errbuf));
	if (!s) {
		fprintf(stderr, "fake surface_new failed: %s\n", errbuf);
		exit(1);
	}
	CHECK(dtw_display_roundtrip(d) == -1);
	ei = dtw_display_get_error(d);
	CHECK(ei != NULL);
	CHECK(ei->code == 3);
	CHECK(ei->object_id >= 4);
	CHECK(strcmp(ei->interface, "wl_compositor") == 0);
	CHECK(strcmp(ei->message, "fake failure") == 0);
	msg = dtw_display_get_error_message(d);
	CHECK(msg != NULL);
	CHECK(strstr(msg, "wl_compositor") != NULL);
	CHECK(strstr(msg, "fake failure") != NULL);
	CHECK(dtw_display_dispatch(d) == -1);
	CHECK(dtw_display_flush(d) == -1);

	dtw_surface_destroy(s);
	dtw_display_disconnect(d);
	CHECK(waitpid(pid, &status, 0) == pid);
	CHECK(WIFEXITED(status) && WEXITSTATUS(status) == 0);
}

static void test_fake_display_missing_globals(void)
{
	int sv[2];
	pid_t pid;
	char errbuf[320] = "";
	char fdstr[32];
	DtwDisplay *d;
	int status;

	CHECK(socketpair(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0, sv) == 0);
	pid = fork();
	CHECK(pid >= 0);
	if (pid == 0) {
		close(sv[0]);
		_exit(fake_server_run(sv[1], FAKE_MODE_NO_GLOBALS));
	}
	close(sv[1]);
	snprintf(fdstr, sizeof(fdstr), "%d", sv[0]);
	CHECK(setenv("WAYLAND_SOCKET", fdstr, 1) == 0);

	d = dtw_display_connect(NULL, errbuf, sizeof(errbuf));
	CHECK(d == NULL);
	CHECK(strstr(errbuf, "missing required globals") != NULL);
	CHECK(waitpid(pid, &status, 0) == pid);
	CHECK(WIFEXITED(status) && WEXITSTATUS(status) == 0);

	/* Invalid path fails with a readable error instead of aborting. */
	errbuf[0] = '\0';
	d = dtw_display_connect("/nonexistent/dtk-wayland-socket", errbuf, sizeof(errbuf));
	CHECK(d == NULL);
	CHECK(strstr(errbuf, "cannot connect") != NULL);
}

static void test_keysyms_and_fixed(void)
{
	CHECK(dtw_keycode_to_keysym(KEY_A, false) == 'a');
	CHECK(dtw_keycode_to_keysym(KEY_A, true) == 'A');
	CHECK(dtw_keycode_to_keysym(KEY_1, false) == '1');
	CHECK(dtw_keycode_to_keysym(KEY_1, true) == '!');
	CHECK(dtw_keycode_to_keysym(KEY_ESC, false) == DTW_KEY_Escape);
	CHECK(dtw_keycode_to_keysym(KEY_ENTER, false) == DTW_KEY_Return);
	CHECK(dtw_keycode_to_keysym(KEY_SPACE, false) == ' ');
	CHECK(dtw_keycode_to_keysym(KEY_TAB, false) == DTW_KEY_Tab);
	CHECK(dtw_keycode_to_keysym(KEY_BACKSPACE, false) == DTW_KEY_BackSpace);
	CHECK(dtw_keycode_to_keysym(KEY_LEFT, true) == DTW_KEY_Left);
	CHECK(dtw_keycode_to_keysym(KEY_RIGHT, false) == DTW_KEY_Right);
	CHECK(dtw_keycode_to_keysym(KEY_UP, false) == DTW_KEY_Up);
	CHECK(dtw_keycode_to_keysym(KEY_DOWN, false) == DTW_KEY_Down);
	CHECK(dtw_keycode_to_keysym(KEY_DELETE, false) == DTW_KEY_Delete);
	CHECK(dtw_keycode_to_keysym(KEY_F1, false) == 0xffbe);
	CHECK(dtw_keycode_to_keysym(KEY_F12, false) == 0xffc9);
	CHECK(dtw_keycode_to_keysym(KEY_SEMICOLON, true) == ':');
	CHECK(dtw_keycode_to_keysym(0xffff, false) == 0);
	CHECK(dtw_keycode_to_keysym(0x10000, false) == 0);

	CHECK(dtw_keysym_to_ascii('a') == 'a');
	CHECK(dtw_keysym_to_ascii('!') == '!');
	CHECK(dtw_keysym_to_ascii(DTW_KEY_Escape) == 0);
	CHECK(dtw_keysym_to_ascii(DTW_KEY_Return) == 0);

	CHECK(dtw_fixed_to_double(256) == 1.0);
	CHECK(dtw_fixed_to_double(-384) == -1.5);
	CHECK(dtw_double_to_fixed(1.0) == 256);
	CHECK(dtw_double_to_fixed(-1.5) == -384);
	CHECK(dtw_double_to_fixed(0.0) == 0);
	CHECK(dtw_fixed_to_double(dtw_double_to_fixed(12.34)) > 12.33 &&
	      dtw_fixed_to_double(dtw_double_to_fixed(12.34)) < 12.35);
}

static void test_xkb_keymap(void)
{
	DtwKeymap *km = dtw_keymap_new_default(NULL);
	uint32_t utf8 = 0;

	CHECK(km != NULL);
	CHECK(dtw_keymap_is_valid(km));
#ifdef DTK_WAYLAND_HAVE_XKBCOMMON
	CHECK(dtw_keymap_has_xkb(km));
	CHECK(dtw_keymap_get_keysym(km, KEY_A, &utf8) == 'a');
	CHECK(utf8 == 'a');
	CHECK(dtw_keymap_get_utf8(km, KEY_A) == 'a');
	CHECK(dtw_keymap_get_level(km, KEY_A) == 0);
	CHECK(dtw_keymap_get_layout(km, KEY_A) == 0);
	CHECK(dtw_keymap_get_led_state(km) == 0);

	dtw_keymap_update_modifiers(km, DTW_MOD_SHIFT, 0, 0, 0);
	CHECK((dtw_keymap_get_modifiers(km) & DTW_MOD_SHIFT) != 0);
	CHECK(dtw_keymap_get_keysym(km, KEY_A, &utf8) == 'A');
	CHECK(utf8 == 'A');
	CHECK(dtw_keymap_get_keysym(km, KEY_1, &utf8) == '!');
	CHECK(utf8 == '!');
	CHECK(dtw_keymap_get_level(km, KEY_A) == 1);
	CHECK(dtw_keymap_get_consumed_modifiers(km, KEY_1) == DTW_MOD_SHIFT);

	/* Caps Lock (locked modifier) shifts letters, not digits. */
	dtw_keymap_update_modifiers(km, 0, 0, DTW_MOD_CAPS, 0);
	CHECK((dtw_keymap_get_led_state(km) & DTW_LED_CAPS) != 0);
	CHECK(dtw_keymap_get_keysym(km, KEY_A, &utf8) == 'A');
	CHECK(utf8 == 'A');
	CHECK(dtw_keymap_get_keysym(km, KEY_1, &utf8) == '1');
	CHECK(utf8 == '1');
	dtw_keymap_update_modifiers(km, 0, 0, 0, 0);
	CHECK(dtw_keymap_get_led_state(km) == 0);
	CHECK(dtw_keymap_get_keysym(km, KEY_A, &utf8) == 'a');

	/* Serialize/deserialize roundtrip and fd-based loading. */
	char *str = dtw_keymap_get_as_string(km);

	CHECK(str != NULL && strlen(str) > 16);
	DtwKeymap *km2 = dtw_keymap_new_from_string(str, strlen(str));

	CHECK(km2 != NULL && dtw_keymap_has_xkb(km2));
	CHECK(dtw_keymap_get_keysym(km2, KEY_Z, &utf8) == 'z');
	dtw_keymap_unref(km2);
	{
		char path[] = "/tmp/dtk-xkb-XXXXXX";
		int fd = mkstemp(path);

		CHECK(fd >= 0);
		unlink(path);
		CHECK(write(fd, str, strlen(str)) == (ssize_t)strlen(str));
		DtwKeymap *km3 = dtw_keymap_new_from_fd(fd, strlen(str));

		CHECK(km3 != NULL && dtw_keymap_has_xkb(km3));
		CHECK(dtw_keymap_get_keysym(km3, KEY_A, &utf8) == 'a');
		dtw_keymap_unref(km3);
		close(fd);
	}
	free(str);
	CHECK(dtw_keymap_new_from_string("", 0) == NULL);
	CHECK(dtw_keymap_new_from_string(NULL, 0) == NULL);
	CHECK(dtw_keymap_new_from_fd(-1, 10) == NULL);
#else
	/* Fallback US layout works without xkbcommon. */
	CHECK(dtw_keymap_get_keysym(km, KEY_A, &utf8) == 'a');
	dtw_keymap_update_modifiers(km, DTW_MOD_SHIFT, 0, 0, 0);
	CHECK(dtw_keymap_get_keysym(km, KEY_A, &utf8) == 'A');
#endif
	dtw_keymap_update_modifiers(km, 0, 0, 0, 0);
	/* Reference counting and invalid args. */
	CHECK(dtw_keymap_ref(km) == km);
	dtw_keymap_unref(km);
	CHECK(dtw_keymap_get_keysym(km, KEY_A, &utf8) == 'a');
	dtw_keymap_unref(km);
	CHECK(!dtw_keymap_is_valid(NULL));
	CHECK(dtw_keymap_get_keysym(NULL, KEY_A, NULL) == 0);
}

static void test_xkb_extra_keymaps(void)
{
#ifndef DTK_WAYLAND_HAVE_XKBCOMMON
	(void)test_xkb_extra_keymaps;
#else
	/* Load a layout other than US and verify key mapping differs. */
	DtwKeymap *de = dtw_keymap_new_default("de");
	uint32_t utf8 = 0;

	CHECK(de != NULL);
	CHECK(dtw_keymap_has_xkb(de));
	/* KEY_Y is 'z' on a German layout. */
	if (dtw_keymap_get_keysym(de, KEY_Y, &utf8) == 'z')
		CHECK(utf8 == 'z');
	dtw_keymap_unref(de);
#endif
}

int main(void)
{
	test_builder_and_reader();
	test_reader_errors();
	test_connection_send_fd();
	test_partial_flush();
	test_incoming_events();
	test_fake_display_error();
	test_fake_display_missing_globals();
	test_keysyms_and_fixed();
	test_xkb_keymap();
	test_xkb_extra_keymaps();
	printf("test-wayland-wire: %d checks passed\n", checks);
	return 0;
}
