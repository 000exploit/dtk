/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK GSignalGroup — groups signal connections and re-targets them when the
 * target object changes. Compatible with the GLib 2.72 API subset.
 */
#include "glib-object.h"

typedef struct {
	char *detailed_signal;
	GCallback handler;
	gpointer data;
	GClosureNotify notify;
	GConnectFlags flags;
	gboolean is_object;
	gpointer object;
	GClosure *closure;
	gulong handler_id;
} DtkSignalGroupConn;

struct _GSignalGroup {
	GObject parent_instance;
	GType target_type;
	gpointer target; /* weak reference */
	GArray *conns;
	gboolean blocked;
};

struct _GSignalGroupClass { GObjectClass parent_class; };

G_DEFINE_FINAL_TYPE(GSignalGroup, g_signal_group, G_TYPE_OBJECT)

static void dtk_signal_group_weak_notify(gpointer data, GObject *where_the_object_was)
{
	GSignalGroup *self = data;
	(void)where_the_object_was;
	if (self->target) {
		/* All handlers owned by the destroyed target are gone. */
		for (guint i = 0; i < self->conns->len; i++) {
			DtkSignalGroupConn *c = &g_array_index(self->conns,
							      DtkSignalGroupConn, i);
			c->handler_id = 0;
		}
		self->target = NULL;
	}
}

static void dtk_signal_group_disconnect_all(GSignalGroup *self)
{
	if (!self->conns)
		return;
	for (guint i = 0; i < self->conns->len; i++) {
		DtkSignalGroupConn *c = &g_array_index(self->conns,
						      DtkSignalGroupConn, i);
		if (c->handler_id && self->target)
			g_signal_handler_disconnect(self->target, c->handler_id);
		c->handler_id = 0;
		if (c->closure) {
			g_closure_unref(c->closure);
			c->closure = NULL;
		}
	}
}

static void dtk_signal_group_connect_one(GSignalGroup *self, DtkSignalGroupConn *c)
{
	if (!self->target || c->handler_id || !c->detailed_signal)
		return;
	if (c->closure) {
		c->handler_id = g_signal_connect_closure(self->target, c->detailed_signal,
							 c->closure, (c->flags & G_CONNECT_AFTER) != 0);
	} else if (c->is_object && c->object) {
		c->handler_id = g_signal_connect_object(self->target, c->detailed_signal,
							c->handler, c->object, c->flags);
	} else {
		c->handler_id = g_signal_connect_data(self->target, c->detailed_signal,
						      c->handler, c->data, NULL, c->flags);
	}
	if (c->handler_id && self->blocked)
		g_signal_handler_block(self->target, c->handler_id);
}

static void g_signal_group_dispose(GObject *object)
{
	GSignalGroup *self = G_SIGNAL_GROUP(object);
	dtk_signal_group_disconnect_all(self);
	if (self->target) {
		g_object_weak_unref(G_OBJECT(self->target), dtk_signal_group_weak_notify, self);
		self->target = NULL;
	}
	if (self->conns) {
		for (guint i = 0; i < self->conns->len; i++) {
			DtkSignalGroupConn *c = &g_array_index(self->conns,
							      DtkSignalGroupConn, i);
			g_free(c->detailed_signal);
			if (c->notify && c->data && !c->is_object) {
				c->notify(c->data, NULL);
				c->data = NULL;
			}
		}
		g_array_free(self->conns, TRUE);
		self->conns = NULL;
	}
	G_OBJECT_CLASS(g_signal_group_parent_class)->dispose(object);
}

static void g_signal_group_class_init(GSignalGroupClass *klass)
{
	G_OBJECT_CLASS(klass)->dispose = g_signal_group_dispose;
}

static void g_signal_group_init(GSignalGroup *self)
{
	self->conns = g_array_new(FALSE, TRUE, sizeof(DtkSignalGroupConn));
}

GSignalGroup *g_signal_group_new(GType target_type)
{
	GSignalGroup *self = g_object_new(G_TYPE_SIGNAL_GROUP, NULL);
	self->target_type = target_type;
	return self;
}

void g_signal_group_set_target(GSignalGroup *self, gpointer target)
{
	g_return_if_fail(G_IS_SIGNAL_GROUP(self));
	if (self->target == target)
		return;
	dtk_signal_group_disconnect_all(self);
	if (self->target) {
		g_object_weak_unref(G_OBJECT(self->target), dtk_signal_group_weak_notify, self);
		self->target = NULL;
	}
	if (!target)
		return;
	if (self->target_type && !G_TYPE_CHECK_INSTANCE_TYPE(target, self->target_type)) {
		g_warning("g_signal_group_set_target: target of type '%s' is not a '%s'",
			  G_OBJECT_TYPE_NAME(target), g_type_name(self->target_type));
		return;
	}
	self->target = target;
	g_object_weak_ref(G_OBJECT(target), dtk_signal_group_weak_notify, self);
	if (self->conns) {
		for (guint i = 0; i < self->conns->len; i++)
			dtk_signal_group_connect_one(self,
				&g_array_index(self->conns, DtkSignalGroupConn, i));
	}
}

gpointer g_signal_group_dup_target(GSignalGroup *self)
{
	g_return_val_if_fail(G_IS_SIGNAL_GROUP(self), NULL);
	if (!self->target)
		return NULL;
	return g_object_ref(self->target);
}

void g_signal_group_block(GSignalGroup *self)
{
	g_return_if_fail(G_IS_SIGNAL_GROUP(self));
	self->blocked = TRUE;
	if (!self->target || !self->conns)
		return;
	for (guint i = 0; i < self->conns->len; i++) {
		DtkSignalGroupConn *c = &g_array_index(self->conns, DtkSignalGroupConn, i);
		if (c->handler_id)
			g_signal_handler_block(self->target, c->handler_id);
	}
}

void g_signal_group_unblock(GSignalGroup *self)
{
	g_return_if_fail(G_IS_SIGNAL_GROUP(self));
	self->blocked = FALSE;
	if (!self->target || !self->conns)
		return;
	for (guint i = 0; i < self->conns->len; i++) {
		DtkSignalGroupConn *c = &g_array_index(self->conns, DtkSignalGroupConn, i);
		if (c->handler_id)
			g_signal_handler_unblock(self->target, c->handler_id);
	}
}

void g_signal_group_connect_closure(GSignalGroup *self, const gchar *detailed_signal,
				    GClosure *closure, gboolean after)
{
	g_return_if_fail(G_IS_SIGNAL_GROUP(self));
	g_return_if_fail(detailed_signal != NULL);
	g_return_if_fail(closure != NULL);
	DtkSignalGroupConn c = { 0 };
	c.detailed_signal = g_strdup(detailed_signal);
	c.closure = g_closure_ref(closure);
	g_closure_sink(c.closure);
	c.flags = after ? G_CONNECT_AFTER : 0;
	g_array_append_val(self->conns, c);
	dtk_signal_group_connect_one(self, &g_array_index(self->conns,
							  DtkSignalGroupConn,
							  self->conns->len - 1));
}

void g_signal_group_connect_object(GSignalGroup *self, const gchar *detailed_signal,
				   GCallback c_handler, gpointer object, GConnectFlags flags)
{
	g_return_if_fail(G_IS_SIGNAL_GROUP(self));
	g_return_if_fail(detailed_signal != NULL);
	g_return_if_fail(c_handler != NULL);
	g_return_if_fail(object != NULL);
	DtkSignalGroupConn c = { 0 };
	c.detailed_signal = g_strdup(detailed_signal);
	c.handler = c_handler;
	c.object = object;
	c.is_object = TRUE;
	c.flags = flags;
	g_array_append_val(self->conns, c);
	dtk_signal_group_connect_one(self, &g_array_index(self->conns,
							  DtkSignalGroupConn,
							  self->conns->len - 1));
}

void g_signal_group_connect_data(GSignalGroup *self, const gchar *detailed_signal,
				 GCallback c_handler, gpointer data,
				 GClosureNotify notify, GConnectFlags flags)
{
	g_return_if_fail(G_IS_SIGNAL_GROUP(self));
	g_return_if_fail(detailed_signal != NULL);
	g_return_if_fail(c_handler != NULL);
	DtkSignalGroupConn c = { 0 };
	c.detailed_signal = g_strdup(detailed_signal);
	c.handler = c_handler;
	c.data = data;
	c.notify = notify;
	c.flags = flags;
	g_array_append_val(self->conns, c);
	dtk_signal_group_connect_one(self, &g_array_index(self->conns,
							  DtkSignalGroupConn,
							  self->conns->len - 1));
}

void g_signal_group_connect(GSignalGroup *self, const gchar *detailed_signal,
			    GCallback c_handler, gpointer data)
{
	g_signal_group_connect_data(self, detailed_signal, c_handler, data, NULL, 0);
}

void g_signal_group_connect_after(GSignalGroup *self, const gchar *detailed_signal,
				  GCallback c_handler, gpointer data)
{
	g_signal_group_connect_data(self, detailed_signal, c_handler, data, NULL,
				    G_CONNECT_AFTER);
}

void g_signal_group_connect_swapped(GSignalGroup *self, const gchar *detailed_signal,
				    GCallback c_handler, gpointer data)
{
	g_signal_group_connect_data(self, detailed_signal, c_handler, data, NULL,
				    G_CONNECT_SWAPPED);
}
