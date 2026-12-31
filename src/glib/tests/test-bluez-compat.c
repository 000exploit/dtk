/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * GLib APIs exercised by BlueZ 5.88: GIOChannel read/write/shutdown/watch,
 * GTimer, UTF-8/UTF-16 conversion, glob patterns, endian macros, g_strcanon,
 * g_queue_pop_nth.
 */
#include <glib.h>

#include <arpa/inet.h>
#include <assert.h>
#include <string.h>
#include <unistd.h>

static void test_endian(void)
{
	assert(g_htons(0x1234) == htons(0x1234));
	assert(g_ntohs(0x1234) == ntohs(0x1234));
	assert(g_htonl(0x12345678u) == htonl(0x12345678u));
	assert(g_ntohl(0x12345678u) == ntohl(0x12345678u));
	assert(g_ntohs(g_htons(0xabcd)) == 0xabcd);
	assert(g_ntohl(g_htonl(0xdeadbeefu)) == 0xdeadbeefu);
}

static void test_assertion_macros(void)
{
	g_assert_cmpint(-5, <, 3);
	g_assert_cmpuint(3u, ==, (guint)3);
	g_assert_cmphex(0x10u, ==, 16u);
}

static void test_utf16(void)
{
	glong read = -1, written = -1;
	GError *error = NULL;
	gunichar2 *u16;
	gchar *utf8;

	u16 = g_utf8_to_utf16("foo", -1, &read, &written, &error);
	assert(u16 != NULL && error == NULL);
	assert(read == 3 && written == 3);
	assert(u16[0] == 'f' && u16[1] == 'o' && u16[2] == 'o' && u16[3] == 0);
	utf8 = g_utf16_to_utf8(u16, -1, &read, &written, &error);
	assert(utf8 != NULL && error == NULL);
	assert(strcmp(utf8, "foo") == 0 && read == 3 && written == 3);
	g_free(utf8);
	g_free(u16);

	u16 = g_utf8_to_utf16("\xc3\xa5\xc3\xa4\xc3\xb6", -1, &read, &written, NULL);
	assert(u16 != NULL);
	assert(read == 6 && written == 3);
	utf8 = g_utf16_to_utf8(u16, -1, NULL, NULL, NULL);
	assert(utf8 != NULL && strcmp(utf8, "\xc3\xa5\xc3\xa4\xc3\xb6") == 0);
	g_free(utf8);
	g_free(u16);

	u16 = g_utf8_to_utf16("a\xf0\x9f\x98\x80", -1, &read, &written, NULL);
	assert(u16 != NULL);
	assert(read == 5 && written == 3);
	assert(u16[0] == 'a' && u16[1] == 0xd83d && u16[2] == 0xde00);
	utf8 = g_utf16_to_utf8(u16, -1, NULL, NULL, NULL);
	assert(utf8 != NULL && strcmp(utf8, "a\xf0\x9f\x98\x80") == 0);
	g_free(utf8);
	g_free(u16);

	{
		gchar bad[] = { (gchar)0xff, 0 };
		error = NULL;
		assert(g_utf8_to_utf16(bad, -1, NULL, NULL, &error) == NULL);
		assert(error != NULL);
		g_error_free(error);
	}
	{
		gunichar2 lone[] = { 0xd800, 0 };
		error = NULL;
		assert(g_utf16_to_utf8(lone, -1, NULL, NULL, &error) == NULL);
		assert(error != NULL);
		g_error_free(error);
	}
}

static void test_patterns(void)
{
	assert(g_pattern_match_simple("*.c", "bluez.c"));
	assert(!g_pattern_match_simple("*.c", "bluez.h"));
	assert(g_pattern_match_simple("a?c", "abc"));
	assert(!g_pattern_match_simple("a?c", "ac"));
	/* GLib supports only '*' and '?'; brackets and backslashes are literal. */
	assert(g_pattern_match_simple("[a-c]*", "[a-c]blue"));
	assert(!g_pattern_match_simple("[a-c]*", "blue"));
	assert(g_pattern_match_simple("\\*", "\\blue"));
	assert(!g_pattern_match_simple("\\*", "*"));
	assert(g_pattern_match_simple("?*", "x"));
	assert(g_pattern_match_simple("a**b", "ab"));
	assert(!g_pattern_match_simple("a**b", "ac"));
}

static void test_strcanon_and_queue(void)
{
	gchar buf[] = "foo-bar_baz.qux";
	GQueue queue = G_QUEUE_INIT;

	assert(g_strcanon(buf, "abcdefghijklmnopqrstuvwxyz_", '_') == buf);
	assert(strcmp(buf, "foo_bar_baz_qux") == 0);

	for (guint i = 0; i < 5; i++)
		g_queue_push_tail(&queue, GUINT_TO_POINTER(i + 10));
	assert(g_queue_pop_nth(&queue, 2) == GUINT_TO_POINTER(12));
	assert(g_queue_get_length(&queue) == 4);
	assert(g_queue_pop_nth(&queue, 0) == GUINT_TO_POINTER(10));
	assert(g_queue_pop_nth(&queue, 2) == GUINT_TO_POINTER(14));
	assert(g_queue_pop_nth(&queue, 99) == NULL);
	assert(g_queue_get_length(&queue) == 2);
	assert(g_queue_pop_nth(&queue, 0) == GUINT_TO_POINTER(11));
	assert(g_queue_pop_nth(&queue, 0) == GUINT_TO_POINTER(13));
	assert(queue.head == NULL && queue.tail == NULL);
}

static void test_timer(void)
{
	GTimer *timer = g_timer_new();
	gulong micros = 0;
	gdouble elapsed, stopped;

	assert(timer != NULL);
	assert(g_timer_is_active(timer));
	g_usleep(20000);
	elapsed = g_timer_elapsed(timer, &micros);
	assert(elapsed >= 0.01 && elapsed < 5.0);
	assert(micros >= 10000);
	g_timer_stop(timer);
	assert(!g_timer_is_active(timer));
	stopped = g_timer_elapsed(timer, NULL);
	g_usleep(10000);
	assert(g_timer_elapsed(timer, NULL) == stopped);
	g_timer_continue(timer);
	assert(g_timer_is_active(timer));
	g_usleep(10000);
	assert(g_timer_elapsed(timer, NULL) > stopped);
	g_timer_destroy(timer);
}

static void test_iochannel_io_and_flags(void)
{
	int p[2];
	gsize n = 0;
	char buf[32];

	assert(pipe(p) == 0);
	GIOChannel *w = g_io_channel_unix_new(p[1]);
	assert(w != NULL);
	assert((g_io_channel_get_flags(w) & G_IO_FLAG_IS_WRITEABLE) != 0);
	assert(g_io_channel_set_encoding(w, NULL, NULL) == G_IO_STATUS_NORMAL);
	assert(g_io_channel_get_encoding(w) == NULL);
	g_io_channel_set_buffered(w, FALSE);
	assert(!g_io_channel_get_buffered(w));
	assert(g_io_channel_write_chars(w, "hello", 5, &n, NULL) ==
	       G_IO_STATUS_NORMAL);
	assert(n == 5);
	assert(g_io_channel_write_chars(w, " world", -1, &n, NULL) ==
	       G_IO_STATUS_NORMAL);
	assert(n == 6);
	assert(g_io_channel_shutdown(w, TRUE, NULL) == G_IO_STATUS_NORMAL);
	g_io_channel_unref(w);

	GIOChannel *r = g_io_channel_unix_new(p[0]);
	memset(buf, 0, sizeof(buf));
	assert(g_io_channel_read_chars(r, buf, 32, &n, NULL) ==
	       G_IO_STATUS_NORMAL);
	assert(n == 11 && strcmp(buf, "hello world") == 0);
	assert(g_io_channel_read_chars(r, buf, 32, &n, NULL) == G_IO_STATUS_EOF);
	assert(n == 0);
	g_io_channel_unref(r);

	{
		GError *error = NULL;
		assert(pipe(p) == 0);
		GIOChannel *nb = g_io_channel_unix_new(p[0]);
		assert(g_io_channel_set_flags(nb, G_IO_FLAG_NONBLOCK, NULL) ==
		       G_IO_STATUS_NORMAL);
		assert((g_io_channel_get_flags(nb) & G_IO_FLAG_NONBLOCK) != 0);
		n = 99;
		assert(g_io_channel_read_chars(nb, buf, 4, &n, NULL) ==
		       G_IO_STATUS_AGAIN);
		assert(n == 0);
		assert(write(p[1], "abc", 3) == 3);
		assert(g_io_channel_read_chars(nb, buf, 4, &n, NULL) ==
		       G_IO_STATUS_NORMAL);
		assert(n == 3 && memcmp(buf, "abc", 3) == 0);
		assert(g_io_channel_set_encoding(nb, "UTF-8", NULL) ==
		       G_IO_STATUS_NORMAL);
		assert(strcmp(g_io_channel_get_encoding(nb), "UTF-8") == 0);
		assert(g_io_channel_set_encoding(nb, NULL, NULL) ==
		       G_IO_STATUS_NORMAL);
		assert(g_io_channel_get_encoding(nb) == NULL);
		assert(g_io_channel_set_encoding(nb, "no-such-encoding", &error) ==
		       G_IO_STATUS_ERROR);
		assert(error != NULL);
		g_error_free(error);
		g_io_channel_unref(nb);
		close(p[1]);
	}
}

typedef struct {
	int count;
	int saw_in;
} WatchData;

static gboolean watch_cb(GIOChannel *source, GIOCondition condition,
			 gpointer user_data)
{
	WatchData *data = user_data;
	(void)source;
	assert((condition & G_IO_IN) != 0);
	data->saw_in = 1;
	data->count++;
	return G_SOURCE_REMOVE;
}

static void test_io_add_watch(void)
{
	int p[2];
	assert(pipe(p) == 0);
	GIOChannel *ch = g_io_channel_unix_new(p[0]);
	WatchData data = { 0, 0 };
	guint id = g_io_add_watch(ch, G_IO_IN, watch_cb, &data);
	assert(id != 0);
	assert(write(p[1], "x", 1) == 1);
	for (int i = 0; i < 100 && data.count == 0; i++)
		g_main_context_iteration(NULL, TRUE);
	assert(data.count == 1 && data.saw_in == 1);
	g_io_channel_unref(ch);
	close(p[1]);
}

int main(void)
{
	test_endian();
	test_assertion_macros();
	test_utf16();
	test_patterns();
	test_strcanon_and_queue();
	test_timer();
	test_iochannel_io_and_flags();
	test_io_add_watch();
	return 0;
}
