/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK GObject signals: static registration, per-instance handlers, varargs
 * emission and generic libffi-based marshalling for signals with up to
 * DTK_MAX_SIGNAL_PARAMS parameters of all core GObject value kinds.
 */
#include "gobject-private.h"

#include <ffi.h>
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>

#define DTK_MAX_SIGNAL_PARAMS 32

enum {
	DTK_SIGNAL_KIND_NONE = 0,
	DTK_SIGNAL_KIND_BOOLEAN,
	DTK_SIGNAL_KIND_CHAR,
	DTK_SIGNAL_KIND_UCHAR,
	DTK_SIGNAL_KIND_INT,
	DTK_SIGNAL_KIND_UINT,
	DTK_SIGNAL_KIND_LONG,
	DTK_SIGNAL_KIND_ULONG,
	DTK_SIGNAL_KIND_INT64,
	DTK_SIGNAL_KIND_UINT64,
	DTK_SIGNAL_KIND_FLOAT,
	DTK_SIGNAL_KIND_DOUBLE,
	DTK_SIGNAL_KIND_STRING,
	DTK_SIGNAL_KIND_POINTER,
	DTK_SIGNAL_KIND_BOXED,
	DTK_SIGNAL_KIND_PARAM,
	DTK_SIGNAL_KIND_OBJECT,
	DTK_SIGNAL_KIND_VARIANT
};

typedef struct DTKSignal {
	guint id;
	gchar *name;
	GType itype;
	GSignalFlags flags;
	guint class_offset;
	GCallback class_handler;
	GType return_type;
	guint n_params;
	GType param_types[DTK_MAX_SIGNAL_PARAMS];
	guint8 kinds[DTK_MAX_SIGNAL_PARAMS];
	GSignalAccumulator accumulator;
	gpointer accu_data;
	ffi_cif cif_data;
	ffi_cif cif_class;
	ffi_type **arg_types_data;
	ffi_type **arg_types_class;
	ffi_type *return_ffi_type;
	GSignalCVaMarshaller va_marshaller;
} DTKSignal;

#ifdef PTHREAD_RECURSIVE_MUTEX_INITIALIZER_NP
static pthread_mutex_t dtk_signal_mutex = PTHREAD_RECURSIVE_MUTEX_INITIALIZER_NP;
static inline void dtk_signal_lock(void) { pthread_mutex_lock(&dtk_signal_mutex); }
static inline void dtk_signal_unlock(void) { pthread_mutex_unlock(&dtk_signal_mutex); }
#else
static pthread_mutex_t dtk_signal_mutex = PTHREAD_MUTEX_INITIALIZER;
static pthread_once_t dtk_signal_once = PTHREAD_ONCE_INIT;
static void dtk_signal_mutex_init(void)
{
	pthread_mutexattr_t attr;
	pthread_mutexattr_init(&attr);
	pthread_mutexattr_settype(&attr, PTHREAD_MUTEX_RECURSIVE);
	pthread_mutex_init(&dtk_signal_mutex, &attr);
	pthread_mutexattr_destroy(&attr);
}
static inline void dtk_signal_lock(void)
{
	pthread_once(&dtk_signal_once, dtk_signal_mutex_init);
	pthread_mutex_lock(&dtk_signal_mutex);
}
static inline void dtk_signal_unlock(void)
{
	pthread_mutex_unlock(&dtk_signal_mutex);
}
#endif
static DTKSignal **dtk_signals;
static guint dtk_n_signals, dtk_alloc_signals;

typedef struct DTKSignalHandler {
	gulong id;
	gpointer instance;
	guint signal_id;
	GQuark detail;
	GCallback callback;
	gpointer data;
	GClosureNotify destroy_data;
	GClosure *closure;
	GConnectFlags flags;
	guint block_count;
	gboolean connected;
	struct DTKSignalHandler *watch;
	gboolean watching;
	gpointer watched_object;
	struct DTKSignalHandler *next;
} DTKSignalHandler;

static DTKSignalHandler *dtk_handlers;
static gulong dtk_next_handler_id = 1;

static GClosure dtk_dummy_closure;

static guint8 dtk_kind_for_type(GType type)
{
	if (type == G_TYPE_NONE || type == G_TYPE_INVALID)
		return DTK_SIGNAL_KIND_NONE;
	switch (g_type_fundamental(type)) {
	case G_TYPE_BOOLEAN: return DTK_SIGNAL_KIND_BOOLEAN;
	case G_TYPE_CHAR: return DTK_SIGNAL_KIND_CHAR;
	case G_TYPE_UCHAR: return DTK_SIGNAL_KIND_UCHAR;
	case G_TYPE_INT:
	case G_TYPE_ENUM: return DTK_SIGNAL_KIND_INT;
	case G_TYPE_UINT:
	case G_TYPE_FLAGS: return DTK_SIGNAL_KIND_UINT;
	case G_TYPE_LONG: return DTK_SIGNAL_KIND_LONG;
	case G_TYPE_ULONG: return DTK_SIGNAL_KIND_ULONG;
	case G_TYPE_INT64: return DTK_SIGNAL_KIND_INT64;
	case G_TYPE_UINT64: return DTK_SIGNAL_KIND_UINT64;
	case G_TYPE_FLOAT: return DTK_SIGNAL_KIND_FLOAT;
	case G_TYPE_DOUBLE: return DTK_SIGNAL_KIND_DOUBLE;
	case G_TYPE_STRING: return DTK_SIGNAL_KIND_STRING;
	case G_TYPE_POINTER: return DTK_SIGNAL_KIND_POINTER;
	case G_TYPE_BOXED: return DTK_SIGNAL_KIND_BOXED;
	case G_TYPE_PARAM: return DTK_SIGNAL_KIND_PARAM;
	case G_TYPE_OBJECT:
	case G_TYPE_INTERFACE: return DTK_SIGNAL_KIND_OBJECT;
	case G_TYPE_VARIANT: return DTK_SIGNAL_KIND_VARIANT;
	default:
		return DTK_SIGNAL_KIND_NONE;
	}
}

static ffi_type *dtk_ffi_type_for_kind(guint8 kind)
{
	switch (kind) {
	case DTK_SIGNAL_KIND_NONE: return &ffi_type_void;
	case DTK_SIGNAL_KIND_BOOLEAN:
	case DTK_SIGNAL_KIND_CHAR:
	case DTK_SIGNAL_KIND_INT: return &ffi_type_sint;
	case DTK_SIGNAL_KIND_UCHAR:
	case DTK_SIGNAL_KIND_UINT: return &ffi_type_uint;
	case DTK_SIGNAL_KIND_LONG: return &ffi_type_slong;
	case DTK_SIGNAL_KIND_ULONG: return &ffi_type_ulong;
	case DTK_SIGNAL_KIND_INT64: return &ffi_type_sint64;
	case DTK_SIGNAL_KIND_UINT64: return &ffi_type_uint64;
	case DTK_SIGNAL_KIND_FLOAT: return &ffi_type_float;
	case DTK_SIGNAL_KIND_DOUBLE: return &ffi_type_double;
	case DTK_SIGNAL_KIND_STRING:
	case DTK_SIGNAL_KIND_POINTER:
	case DTK_SIGNAL_KIND_BOXED:
	case DTK_SIGNAL_KIND_PARAM:
	case DTK_SIGNAL_KIND_OBJECT:
	case DTK_SIGNAL_KIND_VARIANT:
		return &ffi_type_pointer;
	default:
		return NULL;
	}
}

static gboolean dtk_signal_build_cifs(DTKSignal *sig)
{
	guint n = sig->n_params;
	sig->return_ffi_type = (sig->return_type == G_TYPE_NONE) ? &ffi_type_void :
		dtk_ffi_type_for_kind(dtk_kind_for_type(sig->return_type));
	if (!sig->return_ffi_type)
		return FALSE;
	sig->arg_types_data = g_new0(ffi_type *, n + 2);
	sig->arg_types_class = g_new0(ffi_type *, n + 1);
	sig->arg_types_data[0] = &ffi_type_pointer;
	sig->arg_types_class[0] = &ffi_type_pointer;
	for (guint i = 0; i < n; i++) {
		ffi_type *t = dtk_ffi_type_for_kind(sig->kinds[i]);
		if (!t)
			return FALSE;
		sig->arg_types_data[i + 1] = t;
		sig->arg_types_class[i + 1] = t;
	}
	sig->arg_types_data[n + 1] = &ffi_type_pointer;
	if (ffi_prep_cif(&sig->cif_data, FFI_DEFAULT_ABI, n + 2, sig->return_ffi_type,
			 sig->arg_types_data) != FFI_OK)
		return FALSE;
	if (ffi_prep_cif(&sig->cif_class, FFI_DEFAULT_ABI, n + 1, sig->return_ffi_type,
			 sig->arg_types_class) != FFI_OK)
		return FALSE;
	return TRUE;
}

static DTKSignal *dtk_signal_by_id_locked(guint id)
{
	if (id == 0 || id > dtk_n_signals)
		return NULL;
	return dtk_signals[id - 1];
}

static gboolean dtk_signal_name_equal(const gchar *a, const gchar *b)
{
	if (!a || !b)
		return FALSE;
	while (*a && *b) {
		gchar ca = (*a == '_') ? '-' : *a;
		gchar cb = (*b == '_') ? '-' : *b;
		if (ca != cb)
			return FALSE;
		a++;
		b++;
	}
	return *a == '\0' && *b == '\0';
}

static DTKSignal *dtk_signal_lookup_type_locked(const gchar *name, GType itype,
						guint depth)
{
	if (!itype || depth > 64)
		return NULL;
	for (guint i = 0; i < dtk_n_signals; i++) {
		DTKSignal *s = dtk_signals[i];
		if (s->itype == itype && dtk_signal_name_equal(s->name, name))
			return s;
	}
	DTKTypeNode *node = dtk_type_node(itype);
	if (!node)
		return NULL;
	if (node->fundamental == G_TYPE_INTERFACE) {
		/* Interfaces inherit signals from their prerequisites. */
		for (DTKPrereq *p = node->prereqs; p; p = p->next) {
			DTKSignal *s = dtk_signal_lookup_type_locked(name, p->type, depth + 1);
			if (s)
				return s;
		}
		return NULL;
	}
	/* Classes inherit signals from parent classes and implemented
	 * interfaces (including interface inheritance). */
	if (node->parent) {
		DTKSignal *s = dtk_signal_lookup_type_locked(name, node->parent, depth + 1);
		if (s)
			return s;
	}
	for (DTKInterfaceInfo *ii = node->interfaces; ii; ii = ii->next) {
		DTKSignal *s = dtk_signal_lookup_type_locked(name, ii->iface_type,
							     depth + 1);
		if (s)
			return s;
	}
	return NULL;
}

static DTKSignal *dtk_signal_lookup_locked(const gchar *name, GType itype)
{
	return dtk_signal_lookup_type_locked(name, itype, 0);
}

static guint dtk_signal_register_locked(const gchar *signal_name, GType itype,
					GSignalFlags signal_flags, guint class_offset,
					GCallback class_handler, GType return_type,
					guint n_params, const GType *param_types,
					GSignalAccumulator accumulator, gpointer accu_data)
{
	if (!signal_name || !*signal_name || !itype)
		return 0;
	DTKTypeNode *itype_node = dtk_type_node(itype);
	if (!itype_node) {
		g_warning("g_signal_new: invalid signal type %zu", (gsize)itype);
		return 0;
	}
	if (class_offset && (itype_node->class_size < sizeof(gpointer) ||
			     class_offset > itype_node->class_size - sizeof(gpointer))) {
		g_warning("g_signal_new: invalid class offset %u for signal '%s'",
			  class_offset, signal_name);
		return 0;
	}
	if (n_params && !param_types)
		return 0;
	if (return_type == G_TYPE_INVALID) {
		g_warning("g_signal_new: invalid return type in signal '%s'", signal_name);
		return 0;
	}
	if (return_type & G_SIGNAL_TYPE_STATIC_SCOPE) {
		g_warning("g_signal_new: return type of signal '%s' cannot use static scope",
			  signal_name);
		return 0;
	}
	if (return_type != G_TYPE_NONE && dtk_kind_for_type(return_type) == 0) {
		g_warning("g_signal_new: unsupported return type in signal '%s'", signal_name);
		return 0;
	}
	if (dtk_signal_lookup_locked(signal_name, itype))
		return 0;
	if (n_params > DTK_MAX_SIGNAL_PARAMS) {
		g_warning("g_signal_new: signal '%s' has %u parameters (DTK supports max %u)",
			  signal_name, n_params, DTK_MAX_SIGNAL_PARAMS);
		return 0;
	}
	DTKSignal *sig = g_malloc0(sizeof(*sig));
	sig->name = g_strdup(signal_name);
	sig->itype = itype;
	sig->flags = signal_flags;
	sig->class_offset = class_offset;
	sig->class_handler = class_handler;
	sig->return_type = return_type;
	sig->n_params = n_params;
	sig->accumulator = accumulator;
	sig->accu_data = accu_data;
	for (guint i = 0; i < n_params; i++) {
		GType base = param_types[i] & ~(GType)G_SIGNAL_TYPE_STATIC_SCOPE;
		sig->param_types[i] = param_types[i];
		sig->kinds[i] = dtk_kind_for_type(base);
		if (sig->kinds[i] == DTK_SIGNAL_KIND_NONE) {
			g_warning("g_signal_new: unsupported parameter type '%s' in signal '%s'",
				  g_type_name(base) ? g_type_name(base) : "?",
				  signal_name);
			g_free(sig->name);
			g_free(sig);
			return 0;
		}
	}
	if (!dtk_signal_build_cifs(sig)) {
		g_warning("g_signal_new: failed to prepare marshalling for signal '%s'",
			  signal_name);
		g_free(sig->arg_types_data);
		g_free(sig->arg_types_class);
		g_free(sig->name);
		g_free(sig);
		return 0;
	}
	if (dtk_n_signals == dtk_alloc_signals) {
		guint n;
		if (dtk_alloc_signals == 0) {
			n = 32;
		} else {
			if (dtk_alloc_signals > G_MAXUINT / 2) {
				g_free(sig->name);
				g_free(sig);
				g_warning("g_signal_new: too many signals");
				return 0;
			}
			n = dtk_alloc_signals * 2;
		}
		dtk_signals = g_realloc_n(dtk_signals, n, sizeof(dtk_signals[0]));
		dtk_alloc_signals = n;
	}
	if (dtk_n_signals >= G_MAXUINT) {
		g_free(sig->name);
		g_free(sig);
		return 0;
	}
	sig->id = dtk_n_signals + 1;
	dtk_signals[dtk_n_signals++] = sig;
	return sig->id;
}

guint g_signal_new(const gchar *signal_name, GType itype, GSignalFlags signal_flags,
		   guint class_offset, GSignalAccumulator accumulator, gpointer accu_data,
		   GSignalCMarshaller c_marshaller, GType return_type, guint n_params, ...)
{
	(void)c_marshaller;
	if (n_params > DTK_MAX_SIGNAL_PARAMS) {
		g_warning("g_signal_new: signal '%s' has %u parameters (DTK supports max %u)",
			  signal_name ? signal_name : "?", n_params, DTK_MAX_SIGNAL_PARAMS);
		return 0;
	}
	GType params[DTK_MAX_SIGNAL_PARAMS];
	va_list ap;
	va_start(ap, n_params);
	for (guint i = 0; i < n_params; i++)
		params[i] = va_arg(ap, GType);
	va_end(ap);
	dtk_signal_lock();
	guint id = dtk_signal_register_locked(signal_name, itype, signal_flags, class_offset,
					      NULL, return_type, n_params, params,
					      accumulator, accu_data);
	dtk_signal_unlock();
	return id;
}

guint g_signal_new_class_handler(const gchar *signal_name, GType itype, GSignalFlags signal_flags,
				 GCallback class_handler, GSignalAccumulator accumulator,
				 gpointer accu_data, GSignalCMarshaller c_marshaller,
				 GType return_type, guint n_params, ...)
{
	(void)c_marshaller;
	if (n_params > DTK_MAX_SIGNAL_PARAMS) {
		g_warning("g_signal_new_class_handler: signal '%s' has %u parameters (DTK supports max %u)",
			  signal_name ? signal_name : "?", n_params, DTK_MAX_SIGNAL_PARAMS);
		return 0;
	}
	GType params[DTK_MAX_SIGNAL_PARAMS];
	va_list ap;
	va_start(ap, n_params);
	for (guint i = 0; i < n_params; i++)
		params[i] = va_arg(ap, GType);
	va_end(ap);
	dtk_signal_lock();
	guint id = dtk_signal_register_locked(signal_name, itype, signal_flags, 0,
					      class_handler, return_type, n_params, params,
					      accumulator, accu_data);
	dtk_signal_unlock();
	return id;
}

void dtk_signal_ensure_builtin_notify(void)
{
	static gsize registered = 0;
	if (!g_once_init_enter_pointer((gpointer *)&registered)) {
		/* wait until other thread has finished */
		while (!__atomic_load_n(&registered, __ATOMIC_ACQUIRE))
			g_usleep(1);
		return;
	}
	GType params[1] = { G_TYPE_POINTER };
	dtk_signal_lock();
	dtk_signal_register_locked("notify", G_TYPE_OBJECT,
				   G_SIGNAL_RUN_FIRST | G_SIGNAL_NO_RECURSE | G_SIGNAL_DETAILED,
				   G_STRUCT_OFFSET(GObjectClass, notify), NULL, G_TYPE_NONE, 1,
				   params, NULL, NULL);
	dtk_signal_unlock();
	g_once_init_leave_pointer((gpointer *)&registered, (gpointer)1);
}

guint g_signal_lookup(const gchar *name, GType itype)
{
	if (!name || !itype)
		return 0;
	dtk_signal_lock();
	DTKSignal *sig = dtk_signal_lookup_locked(name, itype);
	guint id = sig ? sig->id : 0;
	dtk_signal_unlock();
	return id;
}

const gchar *g_signal_name(guint signal_id)
{
	dtk_signal_lock();
	DTKSignal *sig = dtk_signal_by_id_locked(signal_id);
	const gchar *name = sig ? sig->name : NULL;
	dtk_signal_unlock();
	return name;
}

void g_signal_query(guint signal_id, GSignalQuery *query)
{
	if (!query)
		return;
	memset(query, 0, sizeof(*query));
	dtk_signal_lock();
	DTKSignal *sig = dtk_signal_by_id_locked(signal_id);
	if (sig) {
		query->signal_id = sig->id;
		query->signal_name = sig->name;
		query->itype = sig->itype;
		query->signal_flags = sig->flags;
		query->return_type = sig->return_type;
		query->n_params = sig->n_params;
		query->param_types = sig->param_types;
	}
	dtk_signal_unlock();
}

void g_signal_set_va_marshaller(guint signal_id, GType instance_type, GSignalCVaMarshaller va_marshaller)
{
	(void)instance_type;
	dtk_signal_lock();
	DTKSignal *sig = dtk_signal_by_id_locked(signal_id);
	if (sig)
		sig->va_marshaller = va_marshaller;
	dtk_signal_unlock();
}

void g_signal_handlers_destroy(gpointer instance)
{
	if (instance)
		dtk_signal_handlers_destroy(instance);
}


guint *g_signal_list_ids(GType itype, guint *n_ids)
{
	dtk_signal_lock();
	guint count = 0;
	for (guint i = 0; i < dtk_n_signals; i++)
		if (dtk_signals[i]->itype == itype)
			count++;
	guint *ids = g_new(guint, count ? count : 1);
	guint idx = 0;
	for (guint i = 0; i < dtk_n_signals; i++)
		if (dtk_signals[i]->itype == itype)
			ids[idx++] = dtk_signals[i]->id;
	dtk_signal_unlock();
	if (n_ids)
		*n_ids = count;
	return ids;
}

gboolean g_signal_parse_name(const gchar *detailed_signal, GType itype, guint *signal_id_p,
			     GQuark *detail_p, gboolean force_detail_quark)
{
	if (!detailed_signal)
		return FALSE;
	const gchar *colon = strstr(detailed_signal, "::");
	gchar *base = colon ? g_strndup(detailed_signal, (gsize)(colon - detailed_signal)) :
			      g_strdup(detailed_signal);
	dtk_signal_lock();
	DTKSignal *sig = dtk_signal_lookup_locked(base, itype);
	guint id = sig ? sig->id : 0;
	dtk_signal_unlock();
	g_free(base);
	if (!id)
		return FALSE;
	GQuark detail = 0;
	if (colon && colon[2])
		detail = g_quark_from_string(colon + 2);
	else if (force_detail_quark)
		detail = 0;
	if (signal_id_p)
		*signal_id_p = id;
	if (detail_p)
		*detail_p = detail;
	return TRUE;
}

gboolean g_signal_is_valid_name(const gchar *name)
{
	if (!name || !*name)
		return FALSE;
	for (const gchar *p = name; *p; p++)
		if (!((*p >= 'a' && *p <= 'z') || (*p >= 'A' && *p <= 'Z') ||
		      (*p >= '0' && *p <= '9') || *p == '-' || *p == '_'))
			return FALSE;
	return TRUE;
}

/* ------------------------------------------------------------------ */
/* Handler management                                                  */
/* ------------------------------------------------------------------ */

static DTKSignalHandler *dtk_handler_find_locked(gpointer instance, gulong handler_id)
{
	for (DTKSignalHandler *h = dtk_handlers; h; h = h->next)
		if (h->connected && h->id == handler_id && h->instance == instance)
			return h;
	return NULL;
}

static void dtk_connect_object_weak_notify(gpointer data, GObject *where);

static gboolean dtk_handler_id_exists_locked(gulong id)
{
	for (DTKSignalHandler *h = dtk_handlers; h; h = h->next)
		if (h->id == id)
			return TRUE;
	return FALSE;
}

static gulong dtk_alloc_handler_id_locked(void)
{
	gulong start = dtk_next_handler_id ? dtk_next_handler_id : 1;
	gulong id = start;
	for (;;) {
		dtk_next_handler_id = id + 1;
		if (dtk_next_handler_id == 0)
			dtk_next_handler_id = 1;
		if (id != 0 && !dtk_handler_id_exists_locked(id))
			return id;
		id = dtk_next_handler_id;
		if (id == start) {
			g_warning("g_signal_connect_data: handler id space exhausted");
			return 0;
		}
	}
}

gulong g_signal_connect_data(gpointer instance, const gchar *detailed_signal,
			     GCallback c_handler, gpointer data, GClosureNotify destroy_data,
			     GConnectFlags connect_flags)
{
	if (!instance || !detailed_signal || !c_handler)
		return 0;
	if (!G_IS_OBJECT(instance)) {
		g_warning("g_signal_connect_data: instance is not a GObject");
		return 0;
	}
	GType itype = G_TYPE_FROM_INSTANCE((GTypeInstance *)instance);
	guint signal_id = 0;
	GQuark detail = 0;
	if (!g_signal_parse_name(detailed_signal, itype, &signal_id, &detail, FALSE)) {
		g_warning("g_signal_connect_data: signal '%s' not found on type '%s'",
			  detailed_signal, g_type_name(itype));
		return 0;
	}
	DTKSignalHandler *h = g_malloc0(sizeof(*h));
	h->instance = instance;
	h->signal_id = signal_id;
	h->detail = detail;
	h->callback = c_handler;
	h->data = data;
	h->destroy_data = destroy_data;
	h->flags = connect_flags;
	h->connected = TRUE;
	dtk_signal_lock();
	h->id = dtk_alloc_handler_id_locked();
	if (h->id == 0) {
		dtk_signal_unlock();
		g_free(h);
		return 0;
	}
	h->next = dtk_handlers;
	dtk_handlers = h;
	gulong id = h->id;
	dtk_signal_unlock();
	return id;
}

gulong g_signal_connect_object(gpointer instance, const gchar *detailed_signal,
			       GCallback c_handler, gpointer gobject, GConnectFlags connect_flags)
{
	if (!instance || !detailed_signal || !c_handler || !gobject)
		return 0;
	if (!G_IS_OBJECT(gobject)) {
		g_warning("g_signal_connect_object: gobject is not a GObject");
		return 0;
	}
	DTKSignalHandler *watch = g_malloc0(sizeof(*watch));
	watch->watched_object = gobject;
	watch->data = gobject;
	gulong id = g_signal_connect_data(instance, detailed_signal, c_handler, gobject, NULL,
					  connect_flags);
	if (!id) {
		g_free(watch);
		return 0;
	}
	watch->id = id;
	watch->instance = instance;
	/* Store the watch structure in the connected handler. */
	dtk_signal_lock();
	DTKSignalHandler *h = dtk_handler_find_locked(instance, id);
	if (h) {
		h->watch = watch;
		watch->signal_id = h->signal_id;
	}
	dtk_signal_unlock();
	g_object_weak_ref(gobject, dtk_connect_object_weak_notify, watch);
	return id;
}

static void dtk_connect_object_weak_notify(gpointer data, GObject *where_the_object_was)
{
	DTKSignalHandler *watch = data;
	watch->watched_object = NULL;
	(void)where_the_object_was;
	/* Disconnect the watched handler; its cleanup frees watch. */
	gulong id = watch->id;
	gpointer inst = watch->instance;
	if (inst) {
		/* Prevent recursive cleanup from touching the already-cleared weak ref. */
		watch->instance = NULL;
		dtk_signal_lock();
		DTKSignalHandler *h = dtk_handler_find_locked(inst, id);
		if (h) {
			h->connected = FALSE;
			/* unlink from handler list */
			DTKSignalHandler **pp = &dtk_handlers;
			while (*pp) {
				if (*pp == h) {
					*pp = h->next;
					break;
				}
				pp = &(*pp)->next;
			}
			h->watch = NULL;
			if (h->destroy_data)
				h->destroy_data(h->data, &dtk_dummy_closure);
			h->destroy_data = NULL;
			if (h->closure)
				g_closure_unref(h->closure);
			g_free(h);
		}
		dtk_signal_unlock();
	}
	watch->destroy_data = NULL;
	watch->data = NULL;
	g_free(watch);
}

static void dtk_handler_unlink_locked(DTKSignalHandler *h)
{
	h->connected = FALSE;
	DTKSignalHandler **pp = &dtk_handlers;
	while (*pp) {
		if (*pp == h) {
			*pp = h->next;
			break;
		}
		pp = &(*pp)->next;
	}
}

void g_signal_handler_disconnect(gpointer instance, gulong handler_id)
{
	if (!handler_id)
		return;
	dtk_signal_lock();
	DTKSignalHandler *h = dtk_handler_find_locked(instance, handler_id);
	if (!h) {
		dtk_signal_unlock();
		return;
	}
	dtk_handler_unlink_locked(h);
	dtk_signal_unlock();
	if (h->watch) {
		DTKSignalHandler *w = h->watch;
		h->watch = NULL;
		if (w->watched_object) {
			GObject *obj = w->watched_object;
			w->watched_object = NULL;
			g_object_weak_unref(obj, dtk_connect_object_weak_notify, w);
		}
		g_free(w);
	}
	if (h->destroy_data)
		h->destroy_data(h->data, &dtk_dummy_closure);
	if (h->closure)
		g_closure_unref(h->closure);
	g_free(h);
}

void g_signal_handler_block(gpointer instance, gulong handler_id)
{
	dtk_signal_lock();
	DTKSignalHandler *h = dtk_handler_find_locked(instance, handler_id);
	if (h)
		h->block_count++;
	dtk_signal_unlock();
}

void g_signal_handler_unblock(gpointer instance, gulong handler_id)
{
	dtk_signal_lock();
	DTKSignalHandler *h = dtk_handler_find_locked(instance, handler_id);
	if (h && h->block_count > 0)
		h->block_count--;
	dtk_signal_unlock();
}

gboolean g_signal_handler_is_connected(gpointer instance, gulong handler_id)
{
	dtk_signal_lock();
	gboolean ok = dtk_handler_find_locked(instance, handler_id) != NULL;
	dtk_signal_unlock();
	return ok;
}

static gboolean dtk_handler_matches(DTKSignalHandler *h, gpointer instance,
				    GSignalMatchType mask, guint signal_id, GQuark detail,
				    GClosure *closure, gpointer func, gpointer data)
{
	(void)closure;
	if (instance && h->instance != instance)
		return FALSE;
	if ((mask & G_SIGNAL_MATCH_ID) && h->signal_id != signal_id)
		return FALSE;
	if ((mask & G_SIGNAL_MATCH_DETAIL) && h->detail != detail)
		return FALSE;
	if (mask & G_SIGNAL_MATCH_CLOSURE)
		return FALSE;
	if ((mask & G_SIGNAL_MATCH_FUNC) && (gpointer)h->callback != func)
		return FALSE;
	if ((mask & G_SIGNAL_MATCH_DATA) && h->data != data)
		return FALSE;
	if ((mask & G_SIGNAL_MATCH_UNBLOCKED) && h->block_count != 0)
		return FALSE;
	return TRUE;
}

gulong g_signal_handler_find(gpointer instance, GSignalMatchType mask, guint signal_id,
			     GQuark detail, GClosure *closure, gpointer func, gpointer data)
{
	gulong id = 0;
	dtk_signal_lock();
	for (DTKSignalHandler *h = dtk_handlers; h; h = h->next) {
		if (h->connected &&
		    dtk_handler_matches(h, instance, mask, signal_id, detail, closure, func, data)) {
			id = h->id;
			break;
		}
	}
	dtk_signal_unlock();
	return id;
}

static guint dtk_handlers_matched(gpointer instance, GSignalMatchType mask, guint signal_id,
				  GQuark detail, GClosure *closure, gpointer func, gpointer data,
				  int action)
{
	GPtrArray *removed = action == 0 ? g_ptr_array_new() : NULL;
	guint count = 0;
	dtk_signal_lock();
	DTKSignalHandler **pp = &dtk_handlers;
	while (*pp) {
		DTKSignalHandler *h = *pp;
		if (h->connected &&
		    dtk_handler_matches(h, instance, mask, signal_id, detail, closure, func, data)) {
			if (action == 0) {
				*pp = h->next;
				h->connected = FALSE;
				g_ptr_array_add(removed, h);
				count++;
				continue;
			} else if (action == 1) {
				h->block_count++;
				count++;
			} else if (action == 2) {
				if (h->block_count > 0) {
					h->block_count--;
					count++;
				}
			}
		}
		pp = &(*pp)->next;
	}
	dtk_signal_unlock();
	if (removed) {
		for (guint i = 0; i < removed->len; i++) {
			DTKSignalHandler *h = removed->pdata[i];
			if (h->watch) {
				DTKSignalHandler *w = h->watch;
				h->watch = NULL;
				if (w->watched_object) {
					GObject *obj = w->watched_object;
					w->watched_object = NULL;
					g_object_weak_unref(obj, dtk_connect_object_weak_notify, w);
				}
				g_free(w);
			}
			if (h->destroy_data)
				h->destroy_data(h->data, &dtk_dummy_closure);
			if (h->closure)
				g_closure_unref(h->closure);
			g_free(h);
		}
		g_ptr_array_free(removed, TRUE);
	}
	return count;
}

guint g_signal_handlers_block_matched(gpointer instance, GSignalMatchType mask, guint signal_id,
				      GQuark detail, GClosure *closure, gpointer func, gpointer data)
{
	return dtk_handlers_matched(instance, mask, signal_id, detail, closure, func, data, 1);
}

guint g_signal_handlers_unblock_matched(gpointer instance, GSignalMatchType mask, guint signal_id,
					GQuark detail, GClosure *closure, gpointer func,
					gpointer data)
{
	return dtk_handlers_matched(instance, mask, signal_id, detail, closure, func, data, 2);
}

guint g_signal_handlers_disconnect_matched(gpointer instance, GSignalMatchType mask,
					   guint signal_id, GQuark detail, GClosure *closure,
					   gpointer func, gpointer data)
{
	return dtk_handlers_matched(instance, mask, signal_id, detail, closure, func, data, 0);
}

gboolean g_signal_has_handler_pending(gpointer instance, guint signal_id, GQuark detail,
				      gboolean may_be_blocked)
{
	gboolean found = FALSE;
	dtk_signal_lock();
	for (DTKSignalHandler *h = dtk_handlers; h; h = h->next) {
		if (!h->connected || h->instance != instance || h->signal_id != signal_id)
			continue;
		if (detail != 0 && h->detail != detail)
			continue;
		if (!may_be_blocked && h->block_count > 0)
			continue;
		found = TRUE;
		break;
	}
	dtk_signal_unlock();
	return found;
}

void dtk_signal_handlers_destroy(gpointer instance)
{
	dtk_handlers_matched(instance, 0, 0, 0, NULL, NULL, NULL, 0);
}

/* ------------------------------------------------------------------ */
/* Emission                                                            */
/* ------------------------------------------------------------------ */

typedef union DTKArg {
	gint i;
	guint u;
	glong l;
	gulong ul;
	gint64 i64;
	guint64 u64;
	gfloat f;
	gdouble d;
	gpointer p;
} DTKArg;

typedef struct DTKSignalEmission {
	GObject *instance;
	guint signal_id;
	GQuark detail;
	gboolean stopped;
	struct DTKSignalEmission *prev;
} DTKSignalEmission;

static __thread DTKSignalEmission *dtk_current_emission;

#define DTK_MODE_NORMAL 0
#define DTK_MODE_CLASS 1
#define DTK_MODE_SWAPPED 2


static gboolean dtk_param_is_static(GType type)
{
	return (type & G_SIGNAL_TYPE_STATIC_SCOPE) != 0;
}

static GType dtk_param_base_type(GType type)
{
	return type & ~(GType)G_SIGNAL_TYPE_STATIC_SCOPE;
}

static gboolean dtk_collect_param(DTKSignal *sig, guint i, va_list *app, GValue *value)
{
	GType raw = sig->param_types[i];
	GType base = dtk_param_base_type(raw);
	gboolean static_scope = dtk_param_is_static(raw);
	g_value_init(value, base);
	switch (sig->kinds[i]) {
	case DTK_SIGNAL_KIND_BOOLEAN:
		g_value_set_boolean(value, va_arg(*app, gint) ? TRUE : FALSE);
		break;
	case DTK_SIGNAL_KIND_CHAR:
		g_value_set_char(value, (gchar)va_arg(*app, gint));
		break;
	case DTK_SIGNAL_KIND_UCHAR:
		g_value_set_uchar(value, (guchar)va_arg(*app, gint));
		break;
	case DTK_SIGNAL_KIND_INT:
		g_value_set_int(value, va_arg(*app, gint));
		break;
	case DTK_SIGNAL_KIND_UINT:
		g_value_set_uint(value, va_arg(*app, guint));
		break;
	case DTK_SIGNAL_KIND_LONG:
		g_value_set_long(value, va_arg(*app, glong));
		break;
	case DTK_SIGNAL_KIND_ULONG:
		g_value_set_ulong(value, va_arg(*app, gulong));
		break;
	case DTK_SIGNAL_KIND_INT64:
		g_value_set_int64(value, va_arg(*app, gint64));
		break;
	case DTK_SIGNAL_KIND_UINT64:
		g_value_set_uint64(value, va_arg(*app, guint64));
		break;
	case DTK_SIGNAL_KIND_FLOAT:
		g_value_set_float(value, (gfloat)va_arg(*app, gdouble));
		break;
	case DTK_SIGNAL_KIND_DOUBLE:
		g_value_set_double(value, va_arg(*app, gdouble));
		break;
	case DTK_SIGNAL_KIND_STRING: {
		const gchar *str = va_arg(*app, gpointer);
		if (static_scope)
			g_value_set_static_string(value, str);
		else
			g_value_set_string(value, str);
		break;
	}
	case DTK_SIGNAL_KIND_POINTER:
		g_value_set_pointer(value, va_arg(*app, gpointer));
		break;
	case DTK_SIGNAL_KIND_BOXED: {
		gconstpointer boxed = va_arg(*app, gpointer);
		DTKTypeNode *node = dtk_type_node(base);
		if (static_scope || !node || !node->boxed_copy)
			g_value_set_static_boxed(value, boxed);
		else
			g_value_set_boxed(value, boxed);
		break;
	}
	case DTK_SIGNAL_KIND_PARAM:
		g_value_set_param(value, va_arg(*app, gpointer));
		break;
	case DTK_SIGNAL_KIND_OBJECT:
		g_value_set_object(value, va_arg(*app, gpointer));
		break;
	case DTK_SIGNAL_KIND_VARIANT: {
		GVariant *variant = va_arg(*app, gpointer);
		if (variant) {
			if (static_scope)
				g_value_set_static_boxed(value, variant);
			else
				g_value_take_boxed(value, g_variant_ref_sink(variant));
		}
		break;
	}
	default:
		g_value_unset(value);
		return FALSE;
	}
	return TRUE;
}

static void dtk_arg_from_gvalue(const GValue *value, guint8 kind, DTKArg *arg)
{
	memset(arg, 0, sizeof(*arg));
	switch (kind) {
	case DTK_SIGNAL_KIND_BOOLEAN:
		arg->i = g_value_get_boolean(value) ? 1 : 0;
		break;
	case DTK_SIGNAL_KIND_CHAR:
		arg->i = (gint)(gint8)g_value_get_char(value);
		break;
	case DTK_SIGNAL_KIND_UCHAR:
		arg->u = (guint)(guchar)g_value_get_uchar(value);
		break;
	case DTK_SIGNAL_KIND_INT:
		arg->i = g_value_get_int(value);
		break;
	case DTK_SIGNAL_KIND_UINT:
		arg->u = g_value_get_uint(value);
		break;
	case DTK_SIGNAL_KIND_LONG:
		arg->l = g_value_get_long(value);
		break;
	case DTK_SIGNAL_KIND_ULONG:
		arg->ul = g_value_get_ulong(value);
		break;
	case DTK_SIGNAL_KIND_INT64:
		arg->i64 = g_value_get_int64(value);
		break;
	case DTK_SIGNAL_KIND_UINT64:
		arg->u64 = g_value_get_uint64(value);
		break;
	case DTK_SIGNAL_KIND_FLOAT:
		arg->f = g_value_get_float(value);
		break;
	case DTK_SIGNAL_KIND_DOUBLE:
		arg->d = g_value_get_double(value);
		break;
	case DTK_SIGNAL_KIND_STRING:
		arg->p = (gpointer)g_value_get_string(value);
		break;
	case DTK_SIGNAL_KIND_POINTER:
		arg->p = g_value_get_pointer(value);
		break;
	case DTK_SIGNAL_KIND_BOXED:
		arg->p = g_value_get_boxed(value);
		break;
	case DTK_SIGNAL_KIND_PARAM:
		arg->p = g_value_get_param(value);
		break;
	case DTK_SIGNAL_KIND_OBJECT:
		arg->p = g_value_get_object(value);
		break;
	case DTK_SIGNAL_KIND_VARIANT:
		arg->p = g_value_get_variant(value);
		break;
	default:
		break;
	}
}

typedef union DTKReturnValue {
	ffi_arg i;
	gfloat f;
	gdouble d;
	gpointer p;
	guchar storage[16];
} DTKReturnValue;

static void dtk_signal_call_handler(DTKSignal *sig, gpointer fn, gboolean class_mode,
				    gboolean swapped, GObject *inst, gpointer data,
				    const DTKArg *args, GValue *return_value)
{
	if (!fn)
		return;
	gpointer inst_p = inst;
	gpointer data_p = data;
	gpointer values[DTK_MAX_SIGNAL_PARAMS + 2];
	guint n = sig->n_params;
	guint n_args;
	const ffi_cif *cif;
	if (class_mode) {
		values[0] = &inst_p;
		for (guint i = 0; i < n; i++)
			values[i + 1] = (gpointer)&args[i];
		n_args = n + 1;
		cif = &sig->cif_class;
	} else if (swapped) {
		values[0] = &data_p;
		for (guint i = 0; i < n; i++)
			values[i + 1] = (gpointer)&args[i];
		values[n + 1] = &inst_p;
		n_args = n + 2;
		cif = &sig->cif_data;
	} else {
		values[0] = &inst_p;
		for (guint i = 0; i < n; i++)
			values[i + 1] = (gpointer)&args[i];
		values[n + 1] = &data_p;
		n_args = n + 2;
		cif = &sig->cif_data;
	}
	(void)n_args;
	DTKReturnValue ret;
	memset(&ret, 0, sizeof(ret));
	ffi_call((ffi_cif *)cif, FFI_FN(fn), &ret, values);
	if (return_value && sig->return_type != G_TYPE_NONE) {
		switch (dtk_kind_for_type(sig->return_type)) {
		case DTK_SIGNAL_KIND_BOOLEAN:
			g_value_set_boolean(return_value, ((gint)ret.i) != 0);
			break;
		case DTK_SIGNAL_KIND_CHAR:
			g_value_set_char(return_value, (gchar)(gint8)(gint)ret.i);
			break;
		case DTK_SIGNAL_KIND_UCHAR:
			g_value_set_uchar(return_value, (guchar)ret.i);
			break;
		case DTK_SIGNAL_KIND_INT:
			g_value_set_int(return_value, (gint)ret.i);
			break;
		case DTK_SIGNAL_KIND_UINT:
			g_value_set_uint(return_value, (guint)ret.i);
			break;
		case DTK_SIGNAL_KIND_LONG:
			g_value_set_long(return_value, (glong)ret.i);
			break;
		case DTK_SIGNAL_KIND_ULONG:
			g_value_set_ulong(return_value, (gulong)ret.i);
			break;
		case DTK_SIGNAL_KIND_INT64:
			g_value_set_int64(return_value, (gint64)ret.i);
			break;
		case DTK_SIGNAL_KIND_UINT64:
			g_value_set_uint64(return_value, (guint64)ret.i);
			break;
		case DTK_SIGNAL_KIND_FLOAT:
			g_value_set_float(return_value, ret.f);
			break;
		case DTK_SIGNAL_KIND_DOUBLE:
			g_value_set_double(return_value, ret.d);
			break;
		case DTK_SIGNAL_KIND_STRING:
			g_value_take_string(return_value, (gchar *)ret.p);
			break;
		case DTK_SIGNAL_KIND_POINTER:
			g_value_set_pointer(return_value, ret.p);
			break;
		case DTK_SIGNAL_KIND_BOXED:
			g_value_take_boxed(return_value, ret.p);
			break;
		case DTK_SIGNAL_KIND_PARAM:
			g_value_take_param(return_value, ret.p);
			break;
		case DTK_SIGNAL_KIND_OBJECT:
			g_value_take_object(return_value, ret.p);
			break;
		case DTK_SIGNAL_KIND_VARIANT:
			g_value_take_variant(return_value, ret.p);
			break;
		default:
			break;
		}
	}
}

static void dtk_lcopy_return(const GValue *value, GType type, gpointer out)
{
	if (!out) {
		const gchar *name = g_type_name(type);
		g_warning("g_signal_emit: return value location for type '%s' passed as NULL",
			  name ? name : "?");
		return;
	}
	switch (dtk_kind_for_type(type)) {
	case DTK_SIGNAL_KIND_BOOLEAN:
		*(gboolean *)out = g_value_get_boolean(value);
		break;
	case DTK_SIGNAL_KIND_CHAR:
		*(gchar *)out = g_value_get_char(value);
		break;
	case DTK_SIGNAL_KIND_UCHAR:
		*(guchar *)out = g_value_get_uchar(value);
		break;
	case DTK_SIGNAL_KIND_INT:
		*(gint *)out = g_value_get_int(value);
		break;
	case DTK_SIGNAL_KIND_UINT:
		*(guint *)out = g_value_get_uint(value);
		break;
	case DTK_SIGNAL_KIND_LONG:
		*(glong *)out = g_value_get_long(value);
		break;
	case DTK_SIGNAL_KIND_ULONG:
		*(gulong *)out = g_value_get_ulong(value);
		break;
	case DTK_SIGNAL_KIND_INT64:
		*(gint64 *)out = g_value_get_int64(value);
		break;
	case DTK_SIGNAL_KIND_UINT64:
		*(guint64 *)out = g_value_get_uint64(value);
		break;
	case DTK_SIGNAL_KIND_FLOAT:
		*(gfloat *)out = g_value_get_float(value);
		break;
	case DTK_SIGNAL_KIND_DOUBLE:
		*(gdouble *)out = g_value_get_double(value);
		break;
	case DTK_SIGNAL_KIND_STRING:
		*(gchar **)out = g_value_dup_string(value);
		break;
	case DTK_SIGNAL_KIND_POINTER:
		*(gpointer *)out = g_value_get_pointer(value);
		break;
	case DTK_SIGNAL_KIND_BOXED:
		*(gpointer *)out = g_value_dup_boxed(value);
		break;
	case DTK_SIGNAL_KIND_PARAM:
		*(GParamSpec **)out = g_value_dup_param(value);
		break;
	case DTK_SIGNAL_KIND_OBJECT:
		*(gpointer *)out = g_value_dup_object(value);
		break;
	case DTK_SIGNAL_KIND_VARIANT:
		*(GVariant **)out = g_value_dup_variant(value);
		break;
	default:
		break;
	}
}

typedef struct DTKSignalOverride {
	GType itype;
	gchar *signal_name;
	GCallback handler;
	struct DTKSignalOverride *next;
} DTKSignalOverride;

static DTKSignalOverride *dtk_signal_overrides;

void g_signal_override_class_handler(const gchar *signal_name, GType itype,
				     GCallback class_handler)
{
	DTKSignalOverride *ov;
	if (!signal_name || !itype)
		return;
	dtk_signal_lock();
	for (ov = dtk_signal_overrides; ov; ov = ov->next) {
		if (ov->itype == itype && strcmp(ov->signal_name, signal_name) == 0) {
			ov->handler = class_handler;
			dtk_signal_unlock();
			return;
		}
	}
	ov = g_malloc0(sizeof(*ov));
	ov->itype = itype;
	ov->signal_name = g_strdup(signal_name);
	ov->handler = class_handler;
	ov->next = dtk_signal_overrides;
	dtk_signal_overrides = ov;
	dtk_signal_unlock();
}

static gpointer dtk_signal_class_fn(DTKSignal *sig, GObject *inst)
{
	GType itype = G_TYPE_FROM_INSTANCE((GTypeInstance *)inst);
	GCallback best_handler = NULL;
	GType best_type = 0;
	for (DTKSignalOverride *ov = dtk_signal_overrides; ov; ov = ov->next) {
		if (strcmp(ov->signal_name, sig->name) != 0)
			continue;
		if (!g_type_is_a(itype, ov->itype))
			continue;
		if (!best_handler || g_type_is_a(ov->itype, best_type)) {
			best_handler = ov->handler;
			best_type = ov->itype;
		}
	}
	if (best_handler)
		return (gpointer)best_handler;
	if (sig->class_handler)
		return (gpointer)sig->class_handler;
	if (!sig->class_offset)
		return NULL;
	GObjectClass *klass = G_OBJECT_GET_CLASS(inst);
	DTKTypeNode *snode = dtk_type_node(sig->itype);
	if (snode && snode->class_size >= sizeof(gpointer) &&
	    sig->class_offset <= snode->class_size - sizeof(gpointer))
		return *(gpointer *)((guchar *)klass + sig->class_offset);
	return NULL;
}

static void dtk_invoke_and_accumulate(DTKSignal *sig, gpointer fn, gboolean class_mode,
				      gboolean swapped, GObject *inst, gpointer data,
				      const DTKArg *args, GValue *target, GValue *accu,
				      GSignalInvocationHint *ihint, DTKSignalEmission *emission)
{
	if (!fn)
		return;
	gboolean has_ret = sig->return_type != G_TYPE_NONE && target != NULL;
	GValue *slot = has_ret ? (sig->accumulator ? accu : target) : NULL;
	dtk_signal_call_handler(sig, fn, class_mode, swapped, inst, data, args, slot);
	if (has_ret && sig->accumulator) {
		if (!sig->accumulator(ihint, target, accu, sig->accu_data))
			emission->stopped = TRUE;
		g_value_reset(accu);
		ihint->run_type &= ~G_SIGNAL_ACCUMULATOR_FIRST_RUN;
	}
}

static gboolean dtk_handler_eligible(DTKSignalHandler *h, GObject *inst, guint signal_id,
				     GQuark detail, gboolean after)
{
	if (!h || !h->connected)
		return FALSE;
	if (h->instance != inst || h->signal_id != signal_id)
		return FALSE;
	if (h->block_count != 0)
		return FALSE;
	if (h->detail != 0 && h->detail != detail)
		return FALSE;
	return ((h->flags & G_CONNECT_AFTER) != 0) == after;
}

static void dtk_emit_signal(DTKSignal *sig, GObject *inst, GQuark detail,
			    const DTKArg *args, GValue *return_value)
{
	if (!inst || !G_IS_OBJECT(inst)) {
		g_warning("g_signal_emit: instance is not a GObject");
		return;
	}
	GType itype = G_TYPE_FROM_INSTANCE((GTypeInstance *)inst);
	if (!g_type_is_a(itype, sig->itype)) {
		g_warning("g_signal_emit: instance of type '%s' is not a '%s'",
			  g_type_name(itype), g_type_name(sig->itype));
		return;
	}
	guint old_ref = __atomic_load_n(&inst->ref_count, __ATOMIC_ACQUIRE);
	if ((old_ref & 0x7fffffffu) == 0) {
		g_warning("g_signal_emit: instance ref_count == 0");
		return;
	}
	if (sig->flags & G_SIGNAL_NO_RECURSE) {
		for (DTKSignalEmission *e = dtk_current_emission; e; e = e->prev) {
			if (e->instance == inst && e->signal_id == sig->id &&
			    e->detail == detail)
				return;
		}
	}
	g_object_ref(inst);

	gboolean has_ret = sig->return_type != G_TYPE_NONE;
	GValue local_ret = G_VALUE_INIT;
	GValue *target = NULL;
	if (has_ret) {
		target = return_value ? return_value : &local_ret;
		if (target->g_type == 0)
			g_value_init(target, sig->return_type);
	}
	GValue accu = G_VALUE_INIT;
	if (has_ret && sig->accumulator)
		g_value_init(&accu, sig->return_type);
	GSignalInvocationHint ihint = {
		sig->id, detail, G_SIGNAL_RUN_FIRST | G_SIGNAL_ACCUMULATOR_FIRST_RUN
	};
	DTKSignalEmission emission = {
		inst, sig->id, detail, FALSE, dtk_current_emission
	};
	dtk_current_emission = &emission;

	dtk_signal_lock();
	guint total = 0;
	for (DTKSignalHandler *h = dtk_handlers; h; h = h->next) {
		if (h->connected && h->instance == inst && h->signal_id == sig->id &&
		    (h->detail == 0 || h->detail == detail))
			total++;
	}
	gulong *ids = g_new(gulong, total ? total : 1);
	guint idx = 0;
	for (DTKSignalHandler *h = dtk_handlers; h; h = h->next) {
		if (h->connected && h->instance == inst && h->signal_id == sig->id &&
		    (h->detail == 0 || h->detail == detail))
			ids[idx++] = h->id;
	}
	dtk_signal_unlock();

	gpointer class_fn = dtk_signal_class_fn(sig, inst);

	if ((sig->flags & G_SIGNAL_RUN_FIRST) && class_fn && !emission.stopped)
		dtk_invoke_and_accumulate(sig, class_fn, TRUE, FALSE, inst, NULL, args,
					  target, &accu, &ihint, &emission);

	/* Normal handlers in connection order (snapshot is newest-first). */
	for (gint pos = (gint)total - 1; pos >= 0 && !emission.stopped; pos--) {
		dtk_signal_lock();
		DTKSignalHandler *h = dtk_handler_find_locked(inst, ids[pos]);
		if (!dtk_handler_eligible(h, inst, sig->id, detail, FALSE)) {
			dtk_signal_unlock();
			continue;
		}
		GCallback cb = h->callback;
		gpointer data = h->data;
		GConnectFlags flags = h->flags;
		dtk_signal_unlock();
		dtk_invoke_and_accumulate(sig, (gpointer)cb, FALSE,
					  (flags & G_CONNECT_SWAPPED) != 0, inst, data,
					  args, target, &accu, &ihint, &emission);
	}

	ihint.run_type &= ~(guint)G_SIGNAL_RUN_FIRST;
	ihint.run_type |= G_SIGNAL_RUN_LAST;
	if ((sig->flags & G_SIGNAL_RUN_LAST) && class_fn && !emission.stopped)
		dtk_invoke_and_accumulate(sig, class_fn, TRUE, FALSE, inst, NULL, args,
					  target, &accu, &ihint, &emission);

	for (gint pos = (gint)total - 1; pos >= 0 && !emission.stopped; pos--) {
		dtk_signal_lock();
		DTKSignalHandler *h = dtk_handler_find_locked(inst, ids[pos]);
		if (!dtk_handler_eligible(h, inst, sig->id, detail, TRUE)) {
			dtk_signal_unlock();
			continue;
		}
		GCallback cb = h->callback;
		gpointer data = h->data;
		GConnectFlags flags = h->flags;
		dtk_signal_unlock();
		dtk_invoke_and_accumulate(sig, (gpointer)cb, FALSE,
					  (flags & G_CONNECT_SWAPPED) != 0, inst, data,
					  args, target, &accu, &ihint, &emission);
	}

	ihint.run_type &= ~(guint)G_SIGNAL_RUN_LAST;
	ihint.run_type |= G_SIGNAL_RUN_CLEANUP;
	if ((sig->flags & G_SIGNAL_RUN_CLEANUP) && class_fn) {
		if (has_ret && !sig->accumulator) {
			/* A cleanup class closure result is discarded without an
			 * accumulator, matching upstream emission semantics. */
			GValue cleanup_ret = G_VALUE_INIT;
			g_value_init(&cleanup_ret, sig->return_type);
			dtk_signal_call_handler(sig, class_fn, TRUE, FALSE, inst, NULL,
						args, &cleanup_ret);
			g_value_unset(&cleanup_ret);
		} else {
			dtk_invoke_and_accumulate(sig, class_fn, TRUE, FALSE, inst,
						  NULL, args, target, &accu, &ihint,
						  &emission);
		}
	}

	g_free(ids);
	if (has_ret && sig->accumulator)
		g_value_unset(&accu);
	if (has_ret && target == &local_ret)
		g_value_unset(&local_ret);
	dtk_current_emission = emission.prev;
	g_object_unref(inst);
}

static void dtk_emit_valist_real(gpointer instance, guint signal_id, GQuark detail,
				 va_list var_args)
{
	if (!instance || signal_id == 0)
		return;
	if (!G_IS_OBJECT(instance)) {
		g_warning("g_signal_emit: instance is not a GObject");
		return;
	}
	GType itype = G_TYPE_FROM_INSTANCE((GTypeInstance *)instance);
	dtk_signal_lock();
	DTKSignal *sig = dtk_signal_by_id_locked(signal_id);
	dtk_signal_unlock();
	if (!sig) {
		g_warning("g_signal_emit: invalid signal id %u", signal_id);
		return;
	}
	if (!g_type_is_a(itype, sig->itype)) {
		g_warning("g_signal_emit: instance of type '%s' is not a '%s'",
			  g_type_name(itype), g_type_name(sig->itype));
		return;
	}
	guint n = sig->n_params;
	GValue values[DTK_MAX_SIGNAL_PARAMS];
	memset(values, 0, sizeof(values));
	DTKArg args[DTK_MAX_SIGNAL_PARAMS];
	memset(args, 0, sizeof(args));
	va_list ap;
	va_copy(ap, var_args);
	/* Upstream GLib passes the return-value location as the last
	 * variadic argument when a signal has a return type, after params. */
	guint i;
	for (i = 0; i < n; i++) {
		if (!dtk_collect_param(sig, i, &ap, &values[i]))
			break;
		dtk_arg_from_gvalue(&values[i], sig->kinds[i], &args[i]);
	}
	if (i < n) {
		g_warning("g_signal_emit: invalid parameters for signal '%s'", sig->name);
		while (i > 0)
			g_value_unset(&values[--i]);
		va_end(ap);
		return;
	}
	gboolean has_ret = sig->return_type != G_TYPE_NONE;
	gpointer ret_loc = NULL;
	if (has_ret)
		ret_loc = va_arg(ap, gpointer);
	va_end(ap);
	GValue ret = G_VALUE_INIT;
	if (has_ret)
		g_value_init(&ret, sig->return_type);
	dtk_emit_signal(sig, (GObject *)instance, detail, args, has_ret ? &ret : NULL);
	if (has_ret) {
		dtk_lcopy_return(&ret, sig->return_type, ret_loc);
		g_value_unset(&ret);
	}
	for (i = 0; i < n; i++)
		g_value_unset(&values[i]);
}

void g_signal_emit_valist(gpointer instance, guint signal_id, GQuark detail, va_list var_args)
{
	dtk_emit_valist_real(instance, signal_id, detail, var_args);
}

void g_signal_emit(gpointer instance, guint signal_id, GQuark detail, ...)
{
	va_list ap;
	va_start(ap, detail);
	dtk_emit_valist_real(instance, signal_id, detail, ap);
	va_end(ap);
}

void g_signal_emit_by_name(gpointer instance, const gchar *detailed_signal, ...)
{
	if (!instance || !detailed_signal)
		return;
	if (!G_IS_OBJECT(instance)) {
		g_warning("g_signal_emit_by_name: instance is not a GObject");
		return;
	}
	GType itype = G_TYPE_FROM_INSTANCE((GTypeInstance *)instance);
	guint signal_id = 0;
	GQuark detail = 0;
	if (!g_signal_parse_name(detailed_signal, itype, &signal_id, &detail, TRUE)) {
		g_warning("g_signal_emit_by_name: signal '%s' not found", detailed_signal);
		return;
	}
	va_list ap;
	va_start(ap, detailed_signal);
	dtk_emit_valist_real(instance, signal_id, detail, ap);
	va_end(ap);
}

void g_signal_stop_emission(gpointer instance, guint signal_id, GQuark detail)
{
	if (!instance || signal_id == 0)
		return;
	for (DTKSignalEmission *e = dtk_current_emission; e; e = e->prev) {
		if (e->instance == (GObject *)instance && e->signal_id == signal_id &&
		    e->detail == detail) {
			e->stopped = TRUE;
			return;
		}
	}
}

void g_signal_stop_emission_by_name(gpointer instance, const gchar *detailed_signal)
{
	if (!instance || !detailed_signal)
		return;
	if (!G_IS_OBJECT(instance))
		return;
	GType itype = G_TYPE_FROM_INSTANCE((GTypeInstance *)instance);
	guint signal_id = 0;
	GQuark detail = 0;
	if (g_signal_parse_name(detailed_signal, itype, &signal_id, &detail, TRUE))
		g_signal_stop_emission(instance, signal_id, detail);
}

gint dtk_signal_emit_int_by_name(gpointer instance, const gchar *detailed_signal, ...)
{
	if (!instance || !detailed_signal)
		return 0;
	if (!G_IS_OBJECT(instance)) {
		g_warning("dtk_signal_emit_int_by_name: instance is not a GObject");
		return 0;
	}
	GType itype = G_TYPE_FROM_INSTANCE((GTypeInstance *)instance);
	guint signal_id = 0;
	GQuark detail = 0;
	if (!g_signal_parse_name(detailed_signal, itype, &signal_id, &detail, TRUE))
		return 0;
	dtk_signal_lock();
	DTKSignal *sig = dtk_signal_by_id_locked(signal_id);
	dtk_signal_unlock();
	if (!sig)
		return 0;
	guint n = sig->n_params;
	GValue values[DTK_MAX_SIGNAL_PARAMS];
	memset(values, 0, sizeof(values));
	DTKArg args[DTK_MAX_SIGNAL_PARAMS];
	memset(args, 0, sizeof(args));
	va_list ap;
	va_start(ap, detailed_signal);
	guint i;
	for (i = 0; i < n; i++) {
		if (!dtk_collect_param(sig, i, &ap, &values[i]))
			break;
		dtk_arg_from_gvalue(&values[i], sig->kinds[i], &args[i]);
	}
	va_end(ap);
	if (i < n) {
		while (i > 0)
			g_value_unset(&values[--i]);
		return 0;
	}
	GValue ret = G_VALUE_INIT;
	gboolean has_ret = sig->return_type != G_TYPE_NONE;
	if (has_ret)
		g_value_init(&ret, sig->return_type);
	dtk_emit_signal(sig, (GObject *)instance, detail, args, has_ret ? &ret : NULL);
	gint result = 0;
	if (has_ret) {
		switch (dtk_kind_for_type(sig->return_type)) {
		case DTK_SIGNAL_KIND_BOOLEAN: result = g_value_get_boolean(&ret) ? 1 : 0; break;
		case DTK_SIGNAL_KIND_CHAR: result = g_value_get_char(&ret); break;
		case DTK_SIGNAL_KIND_UCHAR: result = g_value_get_uchar(&ret); break;
		case DTK_SIGNAL_KIND_INT: result = g_value_get_int(&ret); break;
		case DTK_SIGNAL_KIND_UINT: result = (gint)g_value_get_uint(&ret); break;
		case DTK_SIGNAL_KIND_LONG: result = (gint)g_value_get_long(&ret); break;
		case DTK_SIGNAL_KIND_ULONG: result = (gint)g_value_get_ulong(&ret); break;
		case DTK_SIGNAL_KIND_INT64: result = (gint)g_value_get_int64(&ret); break;
		case DTK_SIGNAL_KIND_UINT64: result = (gint)g_value_get_uint64(&ret); break;
		case DTK_SIGNAL_KIND_FLOAT: result = (gint)g_value_get_float(&ret); break;
		case DTK_SIGNAL_KIND_DOUBLE: result = (gint)g_value_get_double(&ret); break;
		default: result = 0; break;
		}
		g_value_unset(&ret);
	}
	for (i = 0; i < n; i++)
		g_value_unset(&values[i]);
	return result;
}

void g_signal_emitv(const GValue *instance_and_params, guint signal_id, GQuark detail,
		    GValue *return_value)
{
	if (!instance_and_params) {
		g_warning("g_signal_emitv: instance_and_params is NULL");
		return;
	}
	const GValue *inst_value = &instance_and_params[0];
	gpointer instance = NULL;
	if (inst_value->g_type && (G_VALUE_HOLDS_OBJECT(inst_value) ||
				   g_type_fundamental(inst_value->g_type) == G_TYPE_INTERFACE))
		instance = g_value_get_object(inst_value);
	else if (inst_value->g_type &&
		 g_type_fundamental(inst_value->g_type) == G_TYPE_POINTER)
		instance = g_value_get_pointer(inst_value);
	if (!instance || !G_IS_OBJECT(instance)) {
		g_warning("g_signal_emitv: instance is not a GObject");
		return;
	}
	dtk_signal_lock();
	DTKSignal *sig = dtk_signal_by_id_locked(signal_id);
	dtk_signal_unlock();
	if (!sig) {
		g_warning("g_signal_emitv: invalid signal id %u", signal_id);
		return;
	}
	GType itype = G_TYPE_FROM_INSTANCE((GTypeInstance *)instance);
	if (!g_type_is_a(itype, sig->itype)) {
		g_warning("g_signal_emitv: instance of type '%s' is not a '%s'",
			  g_type_name(itype), g_type_name(sig->itype));
		return;
	}
	guint n = sig->n_params;
	DTKArg args[DTK_MAX_SIGNAL_PARAMS];
	memset(args, 0, sizeof(args));
	for (guint i = 0; i < n; i++) {
		const GValue *v = &instance_and_params[i + 1];
		GType base = dtk_param_base_type(sig->param_types[i]);
		if (!v->g_type || !g_type_check_value_holds(v, base)) {
			const gchar *vname = g_type_name(v->g_type);
			const gchar *bname = g_type_name(base);
			g_warning("g_signal_emitv: value for parameter %u of signal '%s' "
				  "has type '%s', expected '%s'", i, sig->name,
				  vname ? vname : "?",
				  bname ? bname : "?");
			return;
		}
		dtk_arg_from_gvalue(v, sig->kinds[i], &args[i]);
	}
	GType ret_type = sig->return_type;
	if (ret_type == G_TYPE_NONE) {
		dtk_emit_signal(sig, (GObject *)instance, detail, args, NULL);
		return;
	}
	if (!return_value) {
		g_warning("g_signal_emitv: return value for signal '%s' is NULL", sig->name);
		return;
	}
	if (return_value->g_type == 0) {
		g_value_init(return_value, ret_type);
	} else if (!(return_value->g_type == ret_type ||
		     g_type_is_a(return_value->g_type, ret_type))) {
		const gchar *rname = g_type_name(return_value->g_type);
		const gchar *tname = g_type_name(ret_type);
		g_warning("g_signal_emitv: return value for signal '%s' has type '%s', "
			  "expected '%s'", sig->name, rname ? rname : "?",
			  tname ? tname : "?");
		return;
	}
	dtk_emit_signal(sig, (GObject *)instance, detail, args, return_value);
}

gboolean g_signal_accumulator_true_handled(GSignalInvocationHint *ihint, GValue *return_accu,
					   const GValue *handler_return, gpointer dummy)
{
	(void)ihint;
	(void)dummy;
	gboolean handled = g_value_get_boolean(handler_return);
	g_value_set_boolean(return_accu, handled);
	return !handled;
}

gboolean g_signal_accumulator_first_wins(GSignalInvocationHint *ihint, GValue *return_accu,
					 const GValue *handler_return, gpointer dummy)
{
	(void)ihint;
	(void)dummy;
	g_value_copy(handler_return, return_accu);
	return FALSE;
}

gulong g_signal_connect_closure_by_id(gpointer instance, guint signal_id, GQuark detail,
				      GClosure *closure, gboolean after)
{
	if (!instance || !signal_id || !closure)
		return 0;
	GCClosure *cc = (GCClosure *)closure;
	/* Connect using the same closure data trampoline used by
	 * g_signal_connect_closure; if a detail quark is present, connect
	 * through the detailed signal name when possible. */
	dtk_signal_lock();
	DTKSignal *sig = dtk_signal_by_id_locked(signal_id);
	char *name = sig && sig->name ? g_strdup(sig->name) : NULL;
	dtk_signal_unlock();
	if (!name)
		return 0;
	(void)cc;
	g_free(name);
	/* Detailed signal id connect: find handler directly by signal_id. */
	/* Use g_signal_connect_closure with a signal name lookup when detail
	 * is zero; otherwise emulate detail matching by connecting to the
	 * detailed name. */
	/* Build detailed signal name from query. */
	dtk_signal_lock();
	sig = dtk_signal_by_id_locked(signal_id);
	char *full = NULL;
	if (sig) {
		if (detail) {
			const char *d = g_quark_to_string(detail);
			if (d)
				full = g_strdup_printf("%s::%s", sig->name, d);
		}
		if (!full)
			full = g_strdup(sig->name);
	}
	dtk_signal_unlock();
	if (!full)
		return 0;
	gulong id = g_signal_connect_closure(instance, full, closure, after);
	g_free(full);
	return id;
}

void dtk_signal_attach_closure(gulong id, gpointer instance, GClosure *closure)
{
	dtk_signal_lock();
	DTKSignalHandler *h = dtk_handler_find_locked(instance, id);
	if (h) {
		g_closure_ref(closure);
		closure->floating = FALSE;
		h->closure = closure;
	}
	dtk_signal_unlock();
}
