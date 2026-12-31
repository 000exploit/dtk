/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK GClosure and GCClosure helpers. */
#include <glib-object.h>
#include "gobject-private.h"

GClosure *g_cclosure_new(GCallback callback_func, gpointer user_data, GClosureNotify destroy_data)
{
	GCClosure *cc = g_new0(GCClosure, 1);
	cc->closure.ref_count = 1;
	cc->closure.marshal = g_cclosure_marshal_generic;
	cc->closure.data = user_data;
	cc->closure.derivable = TRUE;
	cc->callback = (gpointer)callback_func;
	if (destroy_data)
		g_closure_add_finalize_notifier(&cc->closure, user_data, destroy_data);
	return &cc->closure;
}

GClosure *g_cclosure_new_swap(GCallback callback_func, gpointer user_data, GClosureNotify destroy_data)
{
	GClosure *closure = g_cclosure_new(callback_func, user_data, destroy_data);
	((GCClosure *)closure)->closure.derivable = TRUE;
	return closure;
}

GClosure *g_closure_new_simple(guint sizeof_closure, gpointer data)
{
	if (sizeof_closure < sizeof(GClosure))
		sizeof_closure = sizeof(GClosure);
	GClosure *closure = g_malloc0(sizeof_closure);
	closure->ref_count = 1;
	closure->floating = TRUE;
	closure->data = data;
	return closure;
}

static void dtk_closure_object_destroy(gpointer data, GClosure *closure)
{
	(void)closure;
	if (data)
		g_object_unref(data);
}

GClosure *g_cclosure_new_object(GCallback callback_func, GObject *object)
{
	g_return_val_if_fail(object != NULL, NULL);
	GClosure *closure = g_cclosure_new(callback_func, g_object_ref(object),
					  dtk_closure_object_destroy);
	return closure;
}

GClosure *g_cclosure_new_object_swap(GCallback callback_func, GObject *object)
{
	g_return_val_if_fail(object != NULL, NULL);
	GClosure *closure = g_cclosure_new_swap(callback_func, g_object_ref(object),
					       dtk_closure_object_destroy);
	return closure;
}

GClosure *g_closure_new_object(guint sizeof_closure, GObject *object)
{
	g_return_val_if_fail(object != NULL, NULL);
	GClosure *closure = g_closure_new_simple(sizeof_closure, g_object_ref(object));
	g_closure_add_finalize_notifier(closure, object, dtk_closure_object_destroy);
	return closure;
}

GClosure *g_signal_type_cclosure_new(GType itype, guint class_offset)
{
	(void)itype;
	(void)class_offset;
	return g_closure_new_simple(sizeof(GCClosure), NULL);
}

GClosure *g_closure_ref(GClosure *closure)
{
	if (!closure)
		return NULL;
	__atomic_add_fetch(&closure->ref_count, 1, __ATOMIC_RELAXED);
	return closure;
}

void g_closure_unref(GClosure *closure)
{
	if (!closure)
		return;
	if (__atomic_sub_fetch(&closure->ref_count, 1, __ATOMIC_RELAXED) != 0)
		return;
	if (closure->notifiers) {
		guint n = closure->n_fnotifiers + closure->n_inotifiers;
		for (guint i = 0; i < n; i++)
			if (closure->notifiers[i].notify)
				closure->notifiers[i].notify(closure->notifiers[i].data, closure);
		g_free(closure->notifiers);
	}
	g_free(closure);
}

void g_closure_sink(GClosure *closure)
{
	if (closure)
		closure->floating = FALSE;
}

void g_closure_set_marshal(GClosure *closure, GClosureMarshal marshal)
{
	if (closure)
		closure->marshal = marshal;
}

void g_closure_set_meta_marshal(GClosure *closure, gpointer marshal_data, GClosureMarshal meta_marshal)
{
	if (!closure)
		return;
	closure->meta_marshal = (gpointer)meta_marshal;
	closure->meta_marshal_data = marshal_data;
}

void g_closure_add_finalize_notifier(GClosure *closure, gpointer notify_data, GClosureNotify notify_func)
{
	if (!closure || !notify_func)
		return;
	guint n = closure->n_fnotifiers + closure->n_inotifiers;
	closure->notifiers = g_renew(GClosureNotifyData, closure->notifiers, n + 1);
	closure->notifiers[n].data = notify_data;
	closure->notifiers[n].notify = notify_func;
	closure->n_fnotifiers++;
}

void g_closure_remove_finalize_notifier(GClosure *closure, gpointer notify_data, GClosureNotify notify_func)
{
	if (!closure || !closure->notifiers)
		return;
	guint n = closure->n_fnotifiers + closure->n_inotifiers;
	for (guint i = 0; i < closure->n_fnotifiers; i++) {
		if (closure->notifiers[i].data == notify_data && closure->notifiers[i].notify == notify_func) {
			closure->notifiers[i] = closure->notifiers[n - 1];
			closure->n_fnotifiers--;
			return;
		}
	}
}

void g_closure_add_invalidate_notifier(GClosure *closure, gpointer notify_data, GClosureNotify notify_func)
{
	if (!closure || !notify_func)
		return;
	guint n = closure->n_fnotifiers + closure->n_inotifiers;
	closure->notifiers = g_renew(GClosureNotifyData, closure->notifiers, n + 1);
	closure->notifiers[n].data = notify_data;
	closure->notifiers[n].notify = notify_func;
	closure->n_inotifiers++;
}

void g_closure_remove_invalidate_notifier(GClosure *closure, gpointer notify_data, GClosureNotify notify_func)
{
	if (!closure || !closure->notifiers)
		return;
	guint n = closure->n_fnotifiers + closure->n_inotifiers;
	for (guint i = closure->n_fnotifiers; i < n; i++) {
		if (closure->notifiers[i].data == notify_data && closure->notifiers[i].notify == notify_func) {
			closure->notifiers[i] = closure->notifiers[n - 1];
			closure->n_inotifiers--;
			return;
		}
	}
}

void g_closure_invalidate(GClosure *closure)
{
	if (!closure || closure->is_invalid)
		return;
	closure->is_invalid = TRUE;
	if (closure->notifiers) {
		guint n = closure->n_fnotifiers + closure->n_inotifiers;
		for (guint i = closure->n_fnotifiers; i < n; i++) {
			if (closure->notifiers[i].notify)
				closure->notifiers[i].notify(closure->notifiers[i].data, closure);
		}
		closure->n_inotifiers = 0;
	}
}

void g_closure_add_marshal_guards(GClosure *closure, gpointer pre_marshal_data,
				  GClosureNotify pre_marshal_notify,
				  gpointer post_marshal_data,
				  GClosureNotify post_marshal_notify)
{
	(void)closure; (void)pre_marshal_data; (void)pre_marshal_notify;
	(void)post_marshal_data; (void)post_marshal_notify;
}

void g_cclosure_marshal_generic(GClosure *closure, GValue *return_value, guint n_param_values,
				const GValue *param_values, gpointer invocation_hint,
				gpointer marshal_data)
{
	(void)invocation_hint;
	if (!closure)
		return;
	GCClosure *cc = (GCClosure *)closure;
	gpointer callback = marshal_data ? marshal_data : cc->callback;
	if (!callback)
		return;
	gpointer user_data = closure->data;
	gpointer p[8] = { NULL };
	for (guint i = 0; i < n_param_values && i < 8; i++) {
		GType ft = g_type_fundamental(param_values[i].g_type);
		if (ft == G_TYPE_OBJECT || ft == G_TYPE_INTERFACE)
			p[i] = g_value_get_object(&param_values[i]);
		else if (ft == G_TYPE_BOXED)
			p[i] = g_value_get_boxed(&param_values[i]);
		else if (ft == G_TYPE_STRING)
			p[i] = (gpointer)g_value_get_string(&param_values[i]);
		else if (ft == G_TYPE_POINTER)
			p[i] = g_value_get_pointer(&param_values[i]);
		else if (ft == G_TYPE_INT || ft == G_TYPE_ENUM)
			p[i] = GINT_TO_POINTER(g_value_get_int(&param_values[i]));
		else if (ft == G_TYPE_UINT || ft == G_TYPE_FLAGS)
			p[i] = GUINT_TO_POINTER(g_value_get_uint(&param_values[i]));
		else if (ft == G_TYPE_INT64)
			p[i] = GSIZE_TO_POINTER((gsize)g_value_get_int64(&param_values[i]));
		else if (ft == G_TYPE_UINT64)
			p[i] = GSIZE_TO_POINTER((gsize)g_value_get_uint64(&param_values[i]));
		else if (ft == G_TYPE_BOOLEAN)
			p[i] = GINT_TO_POINTER(g_value_get_boolean(&param_values[i]));
	}
	/* Common C callback shapes: () / (gpointer) / (gpointer, gpointer) / ... */
	switch (n_param_values) {
	case 0: {
		gboolean (*fn)(gpointer) = callback;
		gboolean r = fn(user_data);
		if (return_value)
			g_value_set_boolean(return_value, r);
		break;
	}
	case 1: {
		typedef void (*fn2_t)(gpointer, gpointer);
		fn2_t fn = (fn2_t)callback;
		fn(p[0], user_data);
		break;
	}
	case 2: {
		typedef void (*fn3_t)(gpointer, gpointer, gpointer);
		fn3_t fn = (fn3_t)callback;
		fn(p[0], p[1], user_data);
		break;
	}
	case 3: {
		typedef void (*fn4_t)(gpointer, gpointer, gpointer, gpointer);
		fn4_t fn = (fn4_t)callback;
		fn(p[0], p[1], p[2], user_data);
		break;
	}
	case 4: {
		typedef void (*fn5_t)(gpointer, gpointer, gpointer, gpointer, gpointer);
		fn5_t fn = (fn5_t)callback;
		fn(p[0], p[1], p[2], p[3], user_data);
		break;
	}
	default:
		break;
	}
}

void g_closure_invoke(GClosure *closure, GValue *return_value, guint n_param_values,
		      const GValue *param_values, gpointer invocation_hint)
{
	if (!closure || closure->is_invalid)
		return;
	if (closure->meta_marshal) {
		GClosureMarshal meta = (GClosureMarshal)(void (*)(void))closure->meta_marshal;
		meta(closure, return_value, n_param_values, param_values, invocation_hint,
		     closure->meta_marshal_data);
		return;
	}
	if (closure->marshal) {
		closure->marshal(closure, return_value, n_param_values, param_values,
				 invocation_hint, NULL);
		return;
	}
	g_cclosure_marshal_generic(closure, return_value, n_param_values, param_values,
				   invocation_hint, NULL);
}

typedef struct {
	GClosure *closure;
	GCallback original;
} DTKClosureTrampoline;

static void dtk_closure_trampoline_free(gpointer data, GClosure *closure)
{
	DTKClosureTrampoline *tr = data;
	(void)closure;
	if (tr) {
		g_closure_unref(tr->closure);
		g_free(tr);
	}
}

typedef void (*DTKTrampolineFunc)(void);

static void dtk_closure_trampoline_0(gpointer instance, gpointer data)
{
	(void)instance;
	DTKClosureTrampoline *tr = data;
	GClosure *c = tr->closure;
	GValue ret = G_VALUE_INIT;
	GValue p[2] = { G_VALUE_INIT, G_VALUE_INIT };
	g_value_init(&p[0], G_TYPE_OBJECT);
	g_value_set_object(&p[0], instance);
	g_closure_invoke(c, &ret, 1, p, NULL);
	g_value_unset(&p[0]);
}

gulong g_signal_connect_closure(gpointer instance, const gchar *detailed_signal, GClosure *closure,
				gboolean after)
{
	if (!instance || !detailed_signal || !closure)
		return 0;
	if (closure->meta_marshal) {
		/* Meta-marshalled closures are attached through a lightweight
		 * trampoline that carries the closure.  The trampoline cannot know
		 * the signal parameter signature generically, so connect a
		 * one-argument callback; libsoup's header/status handlers use the
		 * meta marshal to filter on message state. */
		DTKClosureTrampoline *tr = g_new0(DTKClosureTrampoline, 1);
		tr->closure = g_closure_ref(closure);
		/* The meta marshal needs all signal parameters; use generic
		 * trampoline registered through signal data not available here.
		 * We fall back to invoking with a pointer to user data. */
		gulong id = g_signal_connect_data(instance, detailed_signal,
			(GCallback)(DTKTrampolineFunc)dtk_closure_trampoline_0, tr,
			(GClosureNotify)dtk_closure_trampoline_free,
			after ? G_CONNECT_AFTER : 0);
		return id;
	}
	GCClosure *cc = (GCClosure *)closure;
	GCallback cb = (GCallback)cc->callback;
	gulong id = g_signal_connect_data(instance, detailed_signal, cb, closure->data,
		NULL, after ? G_CONNECT_AFTER : 0);
	if (id) {
		/* Keep the closure alive with its handler; g_signal.c releases it
		 * when the handler is disconnected. */
		dtk_signal_attach_closure(id, instance, closure);
	}
	return id;
}

/* Standard generated marshaller symbols (delegate to the generic marshaller). */
void g_cclosure_marshal_VOID__VOID(GClosure *closure, GValue *return_value, guint n_param_values, const GValue *param_values, gpointer invocation_hint, gpointer marshal_data)
{
	g_cclosure_marshal_generic(closure, return_value, n_param_values, param_values, invocation_hint, marshal_data);
}
void g_cclosure_marshal_VOID__BOOLEAN(GClosure *closure, GValue *return_value, guint n_param_values, const GValue *param_values, gpointer invocation_hint, gpointer marshal_data)
{
	g_cclosure_marshal_generic(closure, return_value, n_param_values, param_values, invocation_hint, marshal_data);
}
void g_cclosure_marshal_VOID__CHAR(GClosure *closure, GValue *return_value, guint n_param_values, const GValue *param_values, gpointer invocation_hint, gpointer marshal_data)
{
	g_cclosure_marshal_generic(closure, return_value, n_param_values, param_values, invocation_hint, marshal_data);
}
void g_cclosure_marshal_VOID__UCHAR(GClosure *closure, GValue *return_value, guint n_param_values, const GValue *param_values, gpointer invocation_hint, gpointer marshal_data)
{
	g_cclosure_marshal_generic(closure, return_value, n_param_values, param_values, invocation_hint, marshal_data);
}
void g_cclosure_marshal_VOID__INT(GClosure *closure, GValue *return_value, guint n_param_values, const GValue *param_values, gpointer invocation_hint, gpointer marshal_data)
{
	g_cclosure_marshal_generic(closure, return_value, n_param_values, param_values, invocation_hint, marshal_data);
}
void g_cclosure_marshal_VOID__UINT(GClosure *closure, GValue *return_value, guint n_param_values, const GValue *param_values, gpointer invocation_hint, gpointer marshal_data)
{
	g_cclosure_marshal_generic(closure, return_value, n_param_values, param_values, invocation_hint, marshal_data);
}
void g_cclosure_marshal_VOID__LONG(GClosure *closure, GValue *return_value, guint n_param_values, const GValue *param_values, gpointer invocation_hint, gpointer marshal_data)
{
	g_cclosure_marshal_generic(closure, return_value, n_param_values, param_values, invocation_hint, marshal_data);
}
void g_cclosure_marshal_VOID__ULONG(GClosure *closure, GValue *return_value, guint n_param_values, const GValue *param_values, gpointer invocation_hint, gpointer marshal_data)
{
	g_cclosure_marshal_generic(closure, return_value, n_param_values, param_values, invocation_hint, marshal_data);
}
void g_cclosure_marshal_VOID__ENUM(GClosure *closure, GValue *return_value, guint n_param_values, const GValue *param_values, gpointer invocation_hint, gpointer marshal_data)
{
	g_cclosure_marshal_generic(closure, return_value, n_param_values, param_values, invocation_hint, marshal_data);
}
void g_cclosure_marshal_VOID__FLAGS(GClosure *closure, GValue *return_value, guint n_param_values, const GValue *param_values, gpointer invocation_hint, gpointer marshal_data)
{
	g_cclosure_marshal_generic(closure, return_value, n_param_values, param_values, invocation_hint, marshal_data);
}
void g_cclosure_marshal_VOID__FLOAT(GClosure *closure, GValue *return_value, guint n_param_values, const GValue *param_values, gpointer invocation_hint, gpointer marshal_data)
{
	g_cclosure_marshal_generic(closure, return_value, n_param_values, param_values, invocation_hint, marshal_data);
}
void g_cclosure_marshal_VOID__DOUBLE(GClosure *closure, GValue *return_value, guint n_param_values, const GValue *param_values, gpointer invocation_hint, gpointer marshal_data)
{
	g_cclosure_marshal_generic(closure, return_value, n_param_values, param_values, invocation_hint, marshal_data);
}
void g_cclosure_marshal_VOID__STRING(GClosure *closure, GValue *return_value, guint n_param_values, const GValue *param_values, gpointer invocation_hint, gpointer marshal_data)
{
	g_cclosure_marshal_generic(closure, return_value, n_param_values, param_values, invocation_hint, marshal_data);
}
void g_cclosure_marshal_VOID__PARAM(GClosure *closure, GValue *return_value, guint n_param_values, const GValue *param_values, gpointer invocation_hint, gpointer marshal_data)
{
	g_cclosure_marshal_generic(closure, return_value, n_param_values, param_values, invocation_hint, marshal_data);
}
void g_cclosure_marshal_VOID__BOXED(GClosure *closure, GValue *return_value, guint n_param_values, const GValue *param_values, gpointer invocation_hint, gpointer marshal_data)
{
	g_cclosure_marshal_generic(closure, return_value, n_param_values, param_values, invocation_hint, marshal_data);
}
void g_cclosure_marshal_VOID__POINTER(GClosure *closure, GValue *return_value, guint n_param_values, const GValue *param_values, gpointer invocation_hint, gpointer marshal_data)
{
	g_cclosure_marshal_generic(closure, return_value, n_param_values, param_values, invocation_hint, marshal_data);
}
void g_cclosure_marshal_VOID__OBJECT(GClosure *closure, GValue *return_value, guint n_param_values, const GValue *param_values, gpointer invocation_hint, gpointer marshal_data)
{
	g_cclosure_marshal_generic(closure, return_value, n_param_values, param_values, invocation_hint, marshal_data);
}
void g_cclosure_marshal_VOID__VARIANT(GClosure *closure, GValue *return_value, guint n_param_values, const GValue *param_values, gpointer invocation_hint, gpointer marshal_data)
{
	g_cclosure_marshal_generic(closure, return_value, n_param_values, param_values, invocation_hint, marshal_data);
}
void g_cclosure_marshal_VOID__UINT_POINTER(GClosure *closure, GValue *return_value, guint n_param_values, const GValue *param_values, gpointer invocation_hint, gpointer marshal_data)
{
	g_cclosure_marshal_generic(closure, return_value, n_param_values, param_values, invocation_hint, marshal_data);
}
void g_cclosure_marshal_BOOLEAN__FLAGS(GClosure *closure, GValue *return_value, guint n_param_values, const GValue *param_values, gpointer invocation_hint, gpointer marshal_data)
{
	g_cclosure_marshal_generic(closure, return_value, n_param_values, param_values, invocation_hint, marshal_data);
}
void g_cclosure_marshal_STRING__OBJECT_POINTER(GClosure *closure, GValue *return_value, guint n_param_values, const GValue *param_values, gpointer invocation_hint, gpointer marshal_data)
{
	g_cclosure_marshal_generic(closure, return_value, n_param_values, param_values, invocation_hint, marshal_data);
}
void g_cclosure_marshal_BOOLEAN__BOXED_BOXED(GClosure *closure, GValue *return_value, guint n_param_values, const GValue *param_values, gpointer invocation_hint, gpointer marshal_data)
{
	g_cclosure_marshal_generic(closure, return_value, n_param_values, param_values, invocation_hint, marshal_data);
}

void g_cclosure_marshal_generic_va(GClosure *closure, GValue *return_value,
				   gpointer instance, va_list args,
				   gpointer marshal_data, int n_params,
				   GType *param_types)
{
	(void)args; (void)marshal_data; (void)n_params; (void)param_types;
	if (!closure)
		return;
	gpointer p[1] = { instance };
	GValue values[1] = { G_VALUE_INIT };
	if (instance) {
		g_value_init(&values[0], G_TYPE_OBJECT);
		g_value_set_object(&values[0], instance);
	}
	GCClosure *cc = (GCClosure *)closure;
	GCallback cb = (GCallback)cc->callback;
	if (!cb)
		return;
	if (instance) {
		typedef void (*fn2_t)(gpointer, gpointer);
		((fn2_t)cb)(instance, closure->data);
		g_value_unset(&values[0]);
	} else {
		gboolean (*fn)(gpointer) = (gboolean (*)(gpointer))cb;
		if (fn(closure->data) && return_value)
			g_value_set_boolean(return_value, TRUE);
	}
	(void)p;
}

#define DTK_DEFINE_VA_MARSHALLER(name) \
void g_cclosure_marshal_##name##v(GClosure *closure, GValue *return_value, gpointer instance, \
				  va_list args, gpointer marshal_data, int n_params, \
				  GType *param_types) \
{ \
	g_cclosure_marshal_generic_va(closure, return_value, instance, args, marshal_data, \
				      n_params, param_types); \
}
DTK_DEFINE_VA_MARSHALLER(VOID__VOID)
DTK_DEFINE_VA_MARSHALLER(VOID__BOOLEAN)
DTK_DEFINE_VA_MARSHALLER(VOID__CHAR)
DTK_DEFINE_VA_MARSHALLER(VOID__UCHAR)
DTK_DEFINE_VA_MARSHALLER(VOID__INT)
DTK_DEFINE_VA_MARSHALLER(VOID__UINT)
DTK_DEFINE_VA_MARSHALLER(VOID__LONG)
DTK_DEFINE_VA_MARSHALLER(VOID__ULONG)
DTK_DEFINE_VA_MARSHALLER(VOID__ENUM)
DTK_DEFINE_VA_MARSHALLER(VOID__FLAGS)
DTK_DEFINE_VA_MARSHALLER(VOID__FLOAT)
DTK_DEFINE_VA_MARSHALLER(VOID__DOUBLE)
DTK_DEFINE_VA_MARSHALLER(VOID__STRING)
DTK_DEFINE_VA_MARSHALLER(VOID__PARAM)
DTK_DEFINE_VA_MARSHALLER(VOID__BOXED)
DTK_DEFINE_VA_MARSHALLER(VOID__POINTER)
DTK_DEFINE_VA_MARSHALLER(VOID__OBJECT)
DTK_DEFINE_VA_MARSHALLER(VOID__VARIANT)
DTK_DEFINE_VA_MARSHALLER(VOID__UINT_POINTER)
DTK_DEFINE_VA_MARSHALLER(BOOLEAN__FLAGS)
DTK_DEFINE_VA_MARSHALLER(STRING__OBJECT_POINTER)
DTK_DEFINE_VA_MARSHALLER(BOOLEAN__BOXED_BOXED)
