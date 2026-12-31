/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * Destroy notifiers for a source destroyed from inside its own dispatch
 * callback must run after the callback returns; BlueZ relies on this when
 * removing a timeout from the timeout callback to keep its stream ref.
 */
#include <glib.h>

#include <assert.h>

static int destroyed;
static int inside_destroyed;

static gboolean self_destroy_cb(gpointer data)
{
	GSource *source = data;
	g_source_destroy(source);
	inside_destroyed = destroyed;
	return G_SOURCE_REMOVE;
}

static void self_destroy_notify(gpointer data)
{
	(void)data;
	destroyed++;
}

static void test_self_destroy_deferred_notify(void)
{
	destroyed = 0;
	inside_destroyed = -1;
	GSource *source = g_timeout_source_new(1);
	g_source_set_callback(source, self_destroy_cb, source,
			      self_destroy_notify);
	g_source_attach(source, NULL);
	for (int i = 0; i < 100 && destroyed == 0; i++)
		g_main_context_iteration(NULL, TRUE);
	assert(inside_destroyed == 0);
	assert(destroyed == 1);
	g_source_unref(source);
}

int main(void)
{
	test_self_destroy_deferred_notify();
	return 0;
}
