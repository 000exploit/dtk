/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK GObject: GObject base/initially-unowned, properties, reference
 * counting, weak references, qdata and construction.
 */
#include "gobject-private.h"

#include <stdlib.h>
#include <string.h>

#define DTK_REF_FLOATING (1u << 31)
#define DTK_REF_COUNT_MASK (~DTK_REF_FLOATING)

/* ------------------------------------------------------------------ */
/* Base class / InitiallyUnowned                                       */
/* ------------------------------------------------------------------ */

static void dtk_gobject_set_property_default(GObject *object, guint property_id,
					     const GValue *value, GParamSpec *pspec)
{
	(void)object;
	(void)property_id;
	(void)value;
	(void)pspec;
}

static void dtk_gobject_get_property_default(GObject *object, guint property_id, GValue *value,
					     GParamSpec *pspec)
{
	(void)object;
	(void)property_id;
	(void)value;
	(void)pspec;
}

static void dtk_gobject_dispose_default(GObject *object)
{
	(void)object;
}

static void dtk_gobject_finalize_default(GObject *object)
{
	(void)object;
}

static void dtk_gobject_notify_default(GObject *object, GParamSpec *pspec)
{
	(void)object;
	(void)pspec;
}

static void dtk_gobject_constructed_default(GObject *object)
{
	(void)object;
}

void dtk_gobject_class_init_base(GObjectClass *klass)
{
	klass->set_property = dtk_gobject_set_property_default;
	klass->get_property = dtk_gobject_get_property_default;
	klass->dispose = dtk_gobject_dispose_default;
	klass->finalize = dtk_gobject_finalize_default;
	klass->notify = dtk_gobject_notify_default;
	klass->constructed = dtk_gobject_constructed_default;
	dtk_signal_ensure_builtin_notify();
}

void dtk_gobject_instance_init_base(GObject *object)
{
	__atomic_store_n(&object->ref_count, 1, __ATOMIC_RELAXED);
	object->qdata = NULL;
}

static void dtk_initially_unowned_instance_init(GTypeInstance *instance, gpointer klass)
{
	(void)klass;
	GObject *object = (GObject *)instance;
	__atomic_or_fetch(&object->ref_count, DTK_REF_FLOATING, __ATOMIC_RELAXED);
}

GType g_initially_unowned_get_type(void)
{
	static gsize type_id = 0;
	if (g_once_init_enter_pointer((gpointer *)&type_id)) {
		GType t = g_type_register_static_simple(G_TYPE_OBJECT, "GInitiallyUnowned",
						       sizeof(GInitiallyUnownedClass), NULL,
						       sizeof(GInitiallyUnowned),
						       dtk_initially_unowned_instance_init, 0);
		g_once_init_leave_pointer((gpointer *)&type_id, (gpointer)t);
	}
	return (GType)type_id;
}

GType g_object_get_type(void)
{
	return G_TYPE_OBJECT;
}

/* ------------------------------------------------------------------ */
/* Weak references                                                     */
/* ------------------------------------------------------------------ */

typedef enum { DTK_WEAK_NOTIFY, DTK_WEAK_POINTER, DTK_WEAK_REF } DTKWeakKind;
typedef struct DTKWeak {
	GObject *object;
	DTKWeakKind kind;
	GWeakNotify notify;
	gpointer data;
	gpointer *pointer_loc;
	GWeakRef *weakref;
	struct DTKWeak *next;
} DTKWeak;

#ifdef PTHREAD_RECURSIVE_MUTEX_INITIALIZER_NP
static pthread_mutex_t dtk_weak_mutex = PTHREAD_RECURSIVE_MUTEX_INITIALIZER_NP;
static inline void dtk_weak_lock(void) { pthread_mutex_lock(&dtk_weak_mutex); }
static inline void dtk_weak_unlock(void) { pthread_mutex_unlock(&dtk_weak_mutex); }
#else
static pthread_mutex_t dtk_weak_mutex = PTHREAD_MUTEX_INITIALIZER;
static pthread_once_t dtk_weak_once = PTHREAD_ONCE_INIT;
static void dtk_weak_mutex_init(void)
{
	pthread_mutexattr_t attr;
	pthread_mutexattr_init(&attr);
	pthread_mutexattr_settype(&attr, PTHREAD_MUTEX_RECURSIVE);
	pthread_mutex_init(&dtk_weak_mutex, &attr);
	pthread_mutexattr_destroy(&attr);
}
static inline void dtk_weak_lock(void)
{
	pthread_once(&dtk_weak_once, dtk_weak_mutex_init);
	pthread_mutex_lock(&dtk_weak_mutex);
}
static inline void dtk_weak_unlock(void)
{
	pthread_mutex_unlock(&dtk_weak_mutex);
}
#endif
static DTKWeak *dtk_weaks;

static void dtk_weak_remove(GObject *object, DTKWeakKind kind, gpointer match)
{
	dtk_weak_lock();
	DTKWeak **pp = &dtk_weaks;
	while (*pp) {
		DTKWeak *w = *pp;
		if (w->object == object && w->kind == kind &&
		    (match == NULL ||
		     (kind == DTK_WEAK_POINTER && (gpointer)w->pointer_loc == match) ||
		     (kind == DTK_WEAK_REF && (gpointer)w->weakref == match) ||
		     (kind == DTK_WEAK_NOTIFY && ((gpointer)w->notify == match || w->data == match)))) {
			*pp = w->next;
			g_free(w);
		} else {
			pp = &w->next;
		}
	}
	dtk_weak_unlock();
}

void g_object_weak_ref(GObject *object, GWeakNotify notify, gpointer data)
{
	if (!object || !notify)
		return;
	DTKWeak *w = g_malloc0(sizeof(*w));
	w->object = object;
	w->kind = DTK_WEAK_NOTIFY;
	w->notify = notify;
	w->data = data;
	dtk_weak_lock();
	w->next = dtk_weaks;
	dtk_weaks = w;
	dtk_weak_unlock();
}

void g_object_weak_unref(GObject *object, GWeakNotify notify, gpointer data)
{
	if (!object || !notify)
		return;
	dtk_weak_lock();
	DTKWeak **pp = &dtk_weaks;
	while (*pp) {
		DTKWeak *w = *pp;
		if (w->object == object && w->kind == DTK_WEAK_NOTIFY && w->notify == notify &&
		    w->data == data) {
			*pp = w->next;
			g_free(w);
			break;
		}
		pp = &w->next;
	}
	dtk_weak_unlock();
}

void g_object_add_weak_pointer(GObject *object, gpointer *weak_pointer_location)
{
	if (!object || !weak_pointer_location)
		return;
	DTKWeak *w = g_malloc0(sizeof(*w));
	w->object = object;
	w->kind = DTK_WEAK_POINTER;
	w->pointer_loc = weak_pointer_location;
	dtk_weak_lock();
	w->next = dtk_weaks;
	dtk_weaks = w;
	dtk_weak_unlock();
}

void g_object_remove_weak_pointer(GObject *object, gpointer *weak_pointer_location)
{
	if (!object || !weak_pointer_location)
		return;
	dtk_weak_remove(object, DTK_WEAK_POINTER, weak_pointer_location);
}

void g_object_clear_weak_pointer(gpointer *weak_pointer_location)
{
	(void)weak_pointer_location;
}

void (g_clear_weak_pointer)(gpointer *weak_pointer_location)
{
	if (!weak_pointer_location || !*weak_pointer_location)
		return;
	GObject *object = G_OBJECT(*weak_pointer_location);
	g_object_remove_weak_pointer(object, weak_pointer_location);
	*weak_pointer_location = NULL;
}

gboolean (g_set_weak_pointer)(gpointer *weak_pointer_location, gpointer new_object)
{
	if (!weak_pointer_location)
		return FALSE;
	gpointer old = *weak_pointer_location;
	if (old == new_object)
		return FALSE;
	if (old)
		g_object_remove_weak_pointer(G_OBJECT(old), weak_pointer_location);
	*weak_pointer_location = new_object;
	if (new_object)
		g_object_add_weak_pointer(G_OBJECT(new_object), weak_pointer_location);
	return TRUE;
}

void g_weak_ref_set(GWeakRef *weak_ref, gpointer object)
{
	if (!weak_ref)
		return;
	if (object && !G_IS_OBJECT(object)) {
		g_warning("g_weak_ref_set: object is not a GObject");
		return;
	}
	if (weak_ref->_priv[0])
		dtk_weak_remove((GObject *)weak_ref->_priv[0], DTK_WEAK_REF, weak_ref);
	weak_ref->_priv[0] = NULL;
	if (!object)
		return;
	DTKWeak *w = g_malloc0(sizeof(*w));
	w->object = object;
	w->kind = DTK_WEAK_REF;
	w->weakref = weak_ref;
	weak_ref->_priv[0] = object;
	dtk_weak_lock();
	w->next = dtk_weaks;
	dtk_weaks = w;
	dtk_weak_unlock();
}

void g_weak_ref_init(GWeakRef *weak_ref, gpointer object)
{
	if (!weak_ref)
		return;
	weak_ref->_priv[0] = NULL;
	weak_ref->_priv[1] = NULL;
	if (object)
		g_weak_ref_set(weak_ref, object);
}

void g_weak_ref_clear(GWeakRef *weak_ref)
{
	if (!weak_ref)
		return;
	g_weak_ref_set(weak_ref, NULL);
}

/* Atomically take a strong reference only if the object is still alive
 * with a non-zero, non-overflowing strong count. */
static gboolean dtk_object_ref_internal(GObject *obj)
{
	guint old = __atomic_load_n(&obj->ref_count, __ATOMIC_RELAXED);
	for (;;) {
		guint strong = old & DTK_REF_COUNT_MASK;
		if (strong == 0 || strong >= DTK_REF_COUNT_MASK)
			return FALSE;
		guint next = (old & DTK_REF_FLOATING) | (strong + 1);
		if (__atomic_compare_exchange_n(&obj->ref_count, &old, next, FALSE,
						__ATOMIC_RELAXED, __ATOMIC_RELAXED))
			return TRUE;
	}
}

gpointer g_weak_ref_get(GWeakRef *weak_ref)
{
	if (!weak_ref)
		return NULL;
	dtk_weak_lock();
	GObject *object = weak_ref->_priv[0];
	if (object && !dtk_object_ref_internal(object)) {
		/* Object is being finalized; don't resurrect a zero count. */
		weak_ref->_priv[0] = NULL;
		object = NULL;
	}
	dtk_weak_unlock();
	return object;
}

void dtk_gobject_clear_weak_refs(GObject *object)
{
	DTKWeak *callbacks = NULL;
	dtk_weak_lock();
	DTKWeak **pp = &dtk_weaks;
	while (*pp) {
		DTKWeak *w = *pp;
		if (w->object != object) {
			pp = &w->next;
			continue;
		}
		*pp = w->next;
		w->next = NULL;
		if (w->kind == DTK_WEAK_POINTER && w->pointer_loc) {
			*w->pointer_loc = NULL;
			g_free(w);
		} else if (w->kind == DTK_WEAK_REF && w->weakref) {
			w->weakref->_priv[0] = NULL;
			g_free(w);
		} else if (w->kind == DTK_WEAK_NOTIFY && w->notify) {
			w->next = callbacks;
			callbacks = w;
		} else {
			g_free(w);
		}
	}
	dtk_weak_unlock();
	while (callbacks) {
		DTKWeak *w = callbacks;
		callbacks = w->next;
		w->notify(w->data, object);
		g_free(w);
	}
}

/* ------------------------------------------------------------------ */
/* qdata                                                               */
/* ------------------------------------------------------------------ */

typedef struct DTKQData {
	GQuark quark;
	gpointer data;
	GDestroyNotify destroy;
	struct DTKQData *next;
} DTKQData;

gpointer g_object_get_qdata(GObject *object, GQuark quark)
{
	if (!object)
		return NULL;
	for (DTKQData *d = object->qdata; d; d = d->next)
		if (d->quark == quark)
			return d->data;
	return NULL;
}

void g_object_set_qdata_full(GObject *object, GQuark quark, gpointer data, GDestroyNotify destroy)
{
	if (!object)
		return;
	DTKQData **pp = (DTKQData **)&object->qdata;
	while (*pp) {
		if ((*pp)->quark == quark) {
			DTKQData *d = *pp;
			if (d->data == data && data != NULL) {
				/* Same pointer: do not destroy the live value. */
				d->destroy = destroy;
				return;
			}
			gpointer old_data = d->data;
			GDestroyNotify old_destroy = d->destroy;
			if (!data) {
				*pp = d->next;
				g_free(d);
			} else {
				d->data = data;
				d->destroy = destroy;
			}
			if (old_destroy)
				old_destroy(old_data);
			return;
		}
		pp = &(*pp)->next;
	}
	if (!data)
		return;
	DTKQData *d = g_malloc0(sizeof(*d));
	d->quark = quark;
	d->data = data;
	d->destroy = destroy;
	d->next = object->qdata;
	object->qdata = d;
}

void g_object_set_qdata(GObject *object, GQuark quark, gpointer data)
{
	g_object_set_qdata_full(object, quark, data, NULL);
}

gpointer g_object_steal_qdata(GObject *object, GQuark quark)
{
	if (!object)
		return NULL;
	DTKQData **pp = (DTKQData **)&object->qdata;
	while (*pp) {
		if ((*pp)->quark == quark) {
			DTKQData *d = *pp;
			gpointer data = d->data;
			*pp = d->next;
			g_free(d);
			return data;
		}
		pp = &(*pp)->next;
	}
	return NULL;
}

gpointer g_object_get_data(GObject *object, const gchar *key)
{
	return object && key ? g_object_get_qdata(object, g_quark_from_string(key)) : NULL;
}

void g_object_set_data_full(GObject *object, const gchar *key, gpointer data,
			    GDestroyNotify destroy)
{
	if (object && key)
		g_object_set_qdata_full(object, g_quark_from_string(key), data, destroy);
}

void g_object_set_data(GObject *object, const gchar *key, gpointer data)
{
	g_object_set_data_full(object, key, data, NULL);
}

gpointer g_object_steal_data(GObject *object, const gchar *key)
{
	return object && key ? g_object_steal_qdata(object, g_quark_from_string(key)) : NULL;
}

static void dtk_object_clear_qdata(GObject *object)
{
	DTKQData *d = object->qdata;
	object->qdata = NULL;
	while (d) {
		DTKQData *next = d->next;
		if (d->destroy)
			d->destroy(d->data);
		g_free(d);
		d = next;
	}
}

/* ------------------------------------------------------------------ */
/* Reference counting                                                  */
/* ------------------------------------------------------------------ */

gboolean (g_set_object)(GObject **object_ptr, GObject *new_object)
{
	GObject *old_object;
	if (object_ptr == NULL) {
		g_warning("g_set_object: assertion 'object_ptr != NULL' failed");
		return FALSE;
	}
	old_object = *object_ptr;
	if (old_object == new_object)
		return FALSE;
	if (new_object)
		g_object_ref(new_object);
	*object_ptr = new_object;
	if (old_object)
		g_object_unref(old_object);
	return TRUE;
}

gpointer g_object_ref(gpointer object)
{
	if (!object) {
		g_warning("g_object_ref: assertion 'object != NULL' failed");
		return NULL;
	}
	GObject *obj = object;
	guint old = __atomic_load_n(&obj->ref_count, __ATOMIC_RELAXED);
	for (;;) {
		guint strong = old & DTK_REF_COUNT_MASK;
		if (strong == 0) {
			g_warning("g_object_ref: ref_count == 0");
			return object;
		}
		if (strong >= DTK_REF_COUNT_MASK) {
			g_warning("g_object_ref: ref_count overflow");
			return object;
		}
		guint next = (old & DTK_REF_FLOATING) | (strong + 1);
		if (__atomic_compare_exchange_n(&obj->ref_count, &old, next, FALSE,
						__ATOMIC_RELAXED, __ATOMIC_RELAXED))
			return object;
	}
}

gpointer g_object_ref_sink(gpointer object)
{
	if (!object) {
		g_warning("g_object_ref_sink: assertion 'object != NULL' failed");
		return NULL;
	}
	GObject *obj = object;
	guint old = __atomic_load_n(&obj->ref_count, __ATOMIC_ACQUIRE);
	for (;;) {
		guint strong = old & DTK_REF_COUNT_MASK;
		if (strong == 0) {
			g_warning("g_object_ref_sink: ref_count == 0");
			return object;
		}
		guint next;
		if (old & DTK_REF_FLOATING) {
			next = strong;
		} else {
			if (strong >= DTK_REF_COUNT_MASK) {
				g_warning("g_object_ref_sink: ref_count overflow");
				return object;
			}
			next = strong + 1;
		}
		if (__atomic_compare_exchange_n(&obj->ref_count, &old, next, FALSE,
						__ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE))
			break;
	}
	return object;
}

gpointer g_object_take_ref(gpointer object)
{
	return g_object_ref_sink(object);
}

gboolean g_object_is_floating(gpointer object)
{
	if (!object)
		return FALSE;
	GObject *obj = object;
	return (__atomic_load_n(&obj->ref_count, __ATOMIC_ACQUIRE) & DTK_REF_FLOATING) != 0;
}

void g_object_force_floating(GObject *object)
{
	if (!object)
		return;
	guint old = __atomic_load_n(&object->ref_count, __ATOMIC_RELAXED);
	for (;;) {
		if ((old & DTK_REF_COUNT_MASK) == 0) {
			g_warning("g_object_force_floating: ref_count == 0");
			return;
		}
		guint next = old | DTK_REF_FLOATING;
		if (next == old)
			return;
		if (__atomic_compare_exchange_n(&object->ref_count, &old, next, FALSE,
						__ATOMIC_RELAXED, __ATOMIC_RELAXED))
			return;
	}
}

void g_object_unref(gpointer object)
{
	if (!object) {
		g_warning("g_object_unref: assertion 'object != NULL' failed");
		return;
	}
	GObject *obj = object;
	for (;;) {
		guint old = __atomic_load_n(&obj->ref_count, __ATOMIC_ACQUIRE);
		guint strong = old & DTK_REF_COUNT_MASK;
		if (strong == 0) {
			g_warning("g_object_unref: ref_count == 0 for type '%s'",
				  G_OBJECT_TYPE_NAME(object));
			return;
		}
		if (strong == 1) {
			if (__atomic_compare_exchange_n(&obj->ref_count, &old, 0, FALSE,
							__ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE))
				break;
		} else {
			guint next = old - 1;
			if (__atomic_compare_exchange_n(&obj->ref_count, &old, next, FALSE,
							__ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE))
				return;
		}
	}
	GObjectClass *klass = G_OBJECT_GET_CLASS(obj);
	if (klass->dispose)
		klass->dispose(obj);
	if (klass->finalize)
		klass->finalize(obj);
	dtk_signal_handlers_destroy(obj);
	dtk_gobject_clear_weak_refs(obj);
	dtk_object_clear_qdata(obj);
	g_type_free_instance((GTypeInstance *)obj);
}

void g_object_run_dispose(GObject *object)
{
	if (!object)
		return;
	GObjectClass *klass = G_OBJECT_GET_CLASS(object);
	if (klass->dispose)
		klass->dispose(object);
}

/* ------------------------------------------------------------------ */
/* Properties                                                          */
/* ------------------------------------------------------------------ */

static DTKProperty *dtk_lookup_property(GType type, const gchar *name, GType *owner_type)
{
	if (!name)
		return NULL;
	for (GType t = type; t; t = g_type_parent(t)) {
		DTKTypeNode *node = dtk_type_node(t);
		if (!node)
			continue;
		for (DTKProperty *p = node->properties; p; p = p->next)
			if (strcmp(p->pspec->name, name) == 0) {
				if (owner_type)
					*owner_type = t;
				return p;
			}
	}
	for (GType t = type; t; t = g_type_parent(t)) {
		guint n_ifaces = 0;
		GType *ifaces = g_type_interfaces(t, &n_ifaces);
		if (!ifaces)
			continue;
		for (guint i = 0; i < n_ifaces; i++) {
			gpointer iface = g_type_default_interface_ref(ifaces[i]);
			if (iface)
				g_type_default_interface_unref(iface);
			DTKTypeNode *inode = dtk_type_node(ifaces[i]);
			if (!inode)
				continue;
			for (DTKProperty *p = inode->properties; p; p = p->next)
				if (strcmp(p->pspec->name, name) == 0) {
					if (owner_type)
						*owner_type = ifaces[i];
					g_free(ifaces);
					return p;
				}
		}
		g_free(ifaces);
	}
	return NULL;
}

static GParamSpec *dtk_find_property(GType type, const gchar *name)
{
	DTKProperty *p = dtk_lookup_property(type, name, NULL);
	return p ? p->pspec : NULL;
}

static void dtk_install_property_on_type(GType type, guint property_id, GParamSpec *pspec)
{
	DTKTypeNode *node = dtk_type_node(type);
	if (!node || !pspec)
		return;
	/* Sink floating pspecs; non-floating pspecs gain a class reference. */
	g_param_spec_ref_sink(pspec);
	if (!pspec->_installed) {
		pspec->owner_type = type;
		pspec->param_id = property_id;
	}
	pspec->_installed = TRUE;
	DTKProperty *prop = g_malloc0(sizeof(*prop));
	prop->id = property_id;
	prop->pspec = pspec;
	DTKProperty **pp = &node->properties;
	while (*pp)
		pp = &(*pp)->next;
	*pp = prop;
}

void g_object_class_install_property(GObjectClass *oclass, guint property_id, GParamSpec *pspec)
{
	if (!oclass || !pspec)
		return;
	dtk_install_property_on_type(G_TYPE_FROM_CLASS((GTypeClass *)oclass), property_id, pspec);
}

void g_object_interface_install_property(gpointer g_iface, GParamSpec *pspec)
{
	if (!g_iface || !pspec)
		return;
	GType type = G_TYPE_FROM_INTERFACE(g_iface);
	if (!G_TYPE_IS_INTERFACE(type)) {
		g_warning("g_object_interface_install_property: not an interface");
		return;
	}
	dtk_install_property_on_type(type, 0, pspec);
}

GParamSpec *g_object_interface_find_property(gpointer g_iface, const gchar *property_name)
{
	if (!g_iface || !property_name)
		return NULL;
	GType type = G_TYPE_FROM_INTERFACE(g_iface);
	if (!G_TYPE_IS_INTERFACE(type))
		return NULL;
	DTKTypeNode *node = dtk_type_node(type);
	if (!node)
		return NULL;
	for (DTKProperty *p = node->properties; p; p = p->next)
		if (strcmp(p->pspec->name, property_name) == 0)
			return p->pspec;
	return NULL;
}

void g_object_class_install_properties(GObjectClass *oclass, guint n_pspecs, GParamSpec **pspecs)
{
	if (!oclass || !pspecs)
		return;
	for (guint i = 1; i < n_pspecs; i++)
		if (pspecs[i])
			g_object_class_install_property(oclass, i, pspecs[i]);
}

GParamSpec *g_object_class_find_property(GObjectClass *oclass, const gchar *property_name)
{
	if (!oclass)
		return NULL;
	return dtk_find_property(G_TYPE_FROM_CLASS((GTypeClass *)oclass), property_name);
}

GParamSpec **g_object_class_list_properties(GObjectClass *oclass, guint *n_properties)
{
	guint count = 0;
	if (oclass) {
		for (GType t = G_TYPE_FROM_CLASS((GTypeClass *)oclass); t; t = g_type_parent(t)) {
			DTKTypeNode *node = dtk_type_node(t);
			if (!node)
				continue;
			for (DTKProperty *p = node->properties; p; p = p->next)
				count++;
		}
	}
	if (n_properties)
		*n_properties = count;
	if (!count)
		return NULL;
	GParamSpec **result = g_new(GParamSpec *, count);
	guint i = 0;
	for (GType t = G_TYPE_FROM_CLASS((GTypeClass *)oclass); t; t = g_type_parent(t)) {
		DTKTypeNode *node = dtk_type_node(t);
		if (!node)
			continue;
		for (DTKProperty *p = node->properties; p; p = p->next)
			result[i++] = p->pspec;
	}
	return result;
}

void g_object_class_override_property(GObjectClass *oclass, guint property_id, const gchar *name)
{
	if (!oclass || !name)
		return;
	GType type = G_TYPE_FROM_CLASS((GTypeClass *)oclass);
	GParamSpec *pspec = NULL;
	GType parent = g_type_parent(type);
	for (GType t = parent; t && !pspec; t = g_type_parent(t))
		pspec = dtk_find_property(t, name);
	if (!pspec) {
		/* Search implemented interfaces as well. */
		guint n_ifaces = 0;
		GType *ifaces = g_type_interfaces(type, &n_ifaces);
		for (guint i = 0; i < n_ifaces && !pspec; i++) {
			gpointer iface = g_type_default_interface_ref(ifaces[i]);
			if (iface)
				g_type_default_interface_unref(iface);
			DTKTypeNode *inode = dtk_type_node(ifaces[i]);
			if (!inode)
				continue;
			for (DTKProperty *p = inode->properties; p; p = p->next)
				if (strcmp(p->pspec->name, name) == 0) {
					pspec = p->pspec;
					break;
				}
		}
		g_free(ifaces);
	}
	if (!pspec) {
		g_warning("g_object_class_override_property: no property '%s' on parent type '%s'",
			  name, g_type_name(parent) ? g_type_name(parent) : "?");
		return;
	}
	dtk_install_property_on_type(type, property_id, pspec);
}

void g_object_set_property(GObject *object, const gchar *property_name, const GValue *value)
{
	if (!object || !property_name || !value)
		return;
	GType type = G_OBJECT_TYPE(object);
	GType owner = 0;
	DTKProperty *prop = dtk_lookup_property(type, property_name, &owner);
	GParamSpec *pspec = prop ? prop->pspec : NULL;
	if (!pspec) {
		g_warning("g_object_set_property: object type '%s' has no property '%s'",
			  g_type_name(type), property_name);
		return;
	}
	if (!(pspec->flags & G_PARAM_WRITABLE)) {
		g_warning("property '%s' of type '%s' is not writable", property_name,
			  g_type_name(type));
		return;
	}
	if (!value->g_type || !g_value_type_compatible(value->g_type, pspec->value_type)) {
		g_warning("g_object_set_property: value type mismatch for property '%s'",
			  property_name);
		return;
	}
	GObjectClass *klass = G_TYPE_IS_INTERFACE(owner) ? NULL : g_type_class_peek(owner);
	if (!klass)
		klass = G_OBJECT_GET_CLASS(object);
	if (klass->set_property)
		klass->set_property(object, prop->id, value, pspec);
	if (!(pspec->flags & G_PARAM_EXPLICIT_NOTIFY))
		g_object_notify_by_pspec(object, pspec);
}

void g_object_get_property(GObject *object, const gchar *property_name, GValue *value)
{
	if (!object || !property_name || !value)
		return;
	GType type = G_OBJECT_TYPE(object);
	GType owner = 0;
	DTKProperty *prop = dtk_lookup_property(type, property_name, &owner);
	GParamSpec *pspec = prop ? prop->pspec : NULL;
	if (!pspec) {
		g_warning("g_object_get_property: object type '%s' has no property '%s'",
			  g_type_name(type), property_name);
		return;
	}
	if (value->g_type == 0)
		g_value_init(value, pspec->value_type);
	else if (!g_value_type_compatible(pspec->value_type, value->g_type) &&
		 !g_value_type_compatible(value->g_type, pspec->value_type)) {
		g_warning("g_object_get_property: value type mismatch for property '%s'",
			  property_name);
		return;
	}
	GObjectClass *klass = G_TYPE_IS_INTERFACE(owner) ? NULL : g_type_class_peek(owner);
	if (!klass)
		klass = G_OBJECT_GET_CLASS(object);
	if (klass->get_property)
		klass->get_property(object, prop->id, value, pspec);
}

typedef struct DTKNotifyQueue {
	gint freeze_count;
	GPtrArray *pending; /* borrowed GParamSpec pointers */
} DTKNotifyQueue;

static GQuark dtk_notify_quark(void)
{
	static GQuark quark;
	if (G_UNLIKELY(quark == 0))
		quark = g_quark_from_static_string("dtk-gobject-notify-queue");
	return quark;
}

static void dtk_notify_queue_free(gpointer data)
{
	DTKNotifyQueue *q = data;
	if (!q)
		return;
	if (q->pending)
		g_ptr_array_unref(q->pending);
	g_free(q);
}

static DTKNotifyQueue *dtk_notify_queue_get(GObject *object, gboolean create)
{
	DTKNotifyQueue *q = g_object_get_qdata(object, dtk_notify_quark());
	if (!q && create) {
		q = g_new0(DTKNotifyQueue, 1);
		q->pending = g_ptr_array_new();
		g_object_set_qdata_full(object, dtk_notify_quark(), q, dtk_notify_queue_free);
	}
	return q;
}

static void dtk_emit_notify_pspec(GObject *object, GParamSpec *pspec)
{
	dtk_signal_ensure_builtin_notify();
	guint signal_id = g_signal_lookup("notify", G_TYPE_OBJECT);
	if (!signal_id)
		return;
	GQuark detail = g_quark_from_string(pspec->name);
	g_signal_emit(object, signal_id, detail, pspec);
}

static void dtk_notify_queue_flush(GObject *object)
{
	DTKNotifyQueue *q = dtk_notify_queue_get(object, FALSE);
	if (!q)
		return;
	g_object_ref(object);
	while (q->freeze_count == 0 && q->pending && q->pending->len > 0) {
		GParamSpec *pspec = q->pending->pdata[0];
		g_ptr_array_remove_index(q->pending, 0);
		dtk_emit_notify_pspec(object, pspec);
	}
	g_object_unref(object);
}

void g_object_notify_by_pspec(GObject *object, GParamSpec *pspec)
{
	if (!object || !pspec)
		return;
	DTKNotifyQueue *q = dtk_notify_queue_get(object, FALSE);
	if (q && q->freeze_count > 0) {
		for (guint i = 0; i < q->pending->len; i++)
			if (q->pending->pdata[i] == pspec)
				return;
		g_ptr_array_add(q->pending, pspec);
		return;
	}
	dtk_emit_notify_pspec(object, pspec);
}

void g_object_notify(GObject *object, const gchar *property_name)
{
	if (!object || !property_name)
		return;
	GParamSpec *pspec = dtk_find_property(G_OBJECT_TYPE(object), property_name);
	if (!pspec) {
		g_warning("g_object_notify: object type '%s' has no property '%s'",
			  G_OBJECT_TYPE_NAME(object), property_name);
		return;
	}
	g_object_notify_by_pspec(object, pspec);
}

void g_object_freeze_notify(GObject *object)
{
	if (!object)
		return;
	DTKNotifyQueue *q = dtk_notify_queue_get(object, TRUE);
	if (q->freeze_count == G_MAXINT) {
		g_warning("g_object_freeze_notify: freeze count overflow");
		return;
	}
	q->freeze_count++;
}

void g_object_thaw_notify(GObject *object)
{
	if (!object)
		return;
	DTKNotifyQueue *q = dtk_notify_queue_get(object, FALSE);
	if (!q)
		return;
	if (q->freeze_count > 0)
		q->freeze_count--;
	if (q->freeze_count == 0)
		dtk_notify_queue_flush(object);
}

/* ------------------------------------------------------------------ */
/* Getting and setting properties from varargs                         */
/* ------------------------------------------------------------------ */

static gboolean dtk_value_read_varargs(GType type, va_list *ap, GValue *value)
{
	g_value_init(value, type);
	switch (g_type_fundamental(type)) {
	case G_TYPE_BOOLEAN:
		g_value_set_boolean(value, va_arg(*ap, gboolean));
		break;
	case G_TYPE_CHAR:
		g_value_set_char(value, (gchar)va_arg(*ap, gint));
		break;
	case G_TYPE_UCHAR:
		g_value_set_uchar(value, (guchar)va_arg(*ap, guint));
		break;
	case G_TYPE_INT:
	case G_TYPE_ENUM:
		g_value_set_int(value, va_arg(*ap, gint));
		break;
	case G_TYPE_UINT:
	case G_TYPE_FLAGS:
		g_value_set_uint(value, va_arg(*ap, guint));
		break;
	case G_TYPE_LONG:
		g_value_set_long(value, va_arg(*ap, glong));
		break;
	case G_TYPE_ULONG:
		g_value_set_ulong(value, va_arg(*ap, gulong));
		break;
	case G_TYPE_INT64:
		g_value_set_int64(value, va_arg(*ap, gint64));
		break;
	case G_TYPE_UINT64:
		g_value_set_uint64(value, va_arg(*ap, guint64));
		break;
	case G_TYPE_FLOAT:
		g_value_set_float(value, (gfloat)va_arg(*ap, gdouble));
		break;
	case G_TYPE_DOUBLE:
		g_value_set_double(value, va_arg(*ap, gdouble));
		break;
	case G_TYPE_STRING:
		g_value_set_string(value, va_arg(*ap, const gchar *));
		break;
	case G_TYPE_POINTER:
		g_value_set_pointer(value, va_arg(*ap, gpointer));
		break;
	case G_TYPE_BOXED:
		g_value_set_boxed(value, va_arg(*ap, gconstpointer));
		break;
	case G_TYPE_OBJECT:
	case G_TYPE_INTERFACE:
		g_value_set_object(value, va_arg(*ap, gpointer));
		break;
	case G_TYPE_PARAM:
		g_value_set_param(value, va_arg(*ap, GParamSpec *));
		break;
	case G_TYPE_VARIANT:
		g_value_set_variant(value, va_arg(*ap, GVariant *));
		break;
	default:
		g_value_unset(value);
		return FALSE;
	}
	return TRUE;
}

static gboolean dtk_value_write_varargs(const GValue *value, va_list *ap)
{
	switch (g_type_fundamental(value->g_type)) {
	case G_TYPE_BOOLEAN: {
		gboolean *out = va_arg(*ap, gboolean *);
		if (out)
			*out = g_value_get_boolean(value);
		break;
	}
	case G_TYPE_CHAR: {
		gchar *out = va_arg(*ap, gchar *);
		if (out)
			*out = g_value_get_char(value);
		break;
	}
	case G_TYPE_UCHAR: {
		guchar *out = va_arg(*ap, guchar *);
		if (out)
			*out = g_value_get_uchar(value);
		break;
	}
	case G_TYPE_INT:
	case G_TYPE_ENUM: {
		gint *out = va_arg(*ap, gint *);
		if (out)
			*out = g_value_get_int(value);
		break;
	}
	case G_TYPE_UINT:
	case G_TYPE_FLAGS: {
		guint *out = va_arg(*ap, guint *);
		if (out)
			*out = g_value_get_uint(value);
		break;
	}
	case G_TYPE_LONG: {
		glong *out = va_arg(*ap, glong *);
		if (out)
			*out = g_value_get_long(value);
		break;
	}
	case G_TYPE_ULONG: {
		gulong *out = va_arg(*ap, gulong *);
		if (out)
			*out = g_value_get_ulong(value);
		break;
	}
	case G_TYPE_INT64: {
		gint64 *out = va_arg(*ap, gint64 *);
		if (out)
			*out = g_value_get_int64(value);
		break;
	}
	case G_TYPE_UINT64: {
		guint64 *out = va_arg(*ap, guint64 *);
		if (out)
			*out = g_value_get_uint64(value);
		break;
	}
	case G_TYPE_FLOAT: {
		gfloat *out = va_arg(*ap, gfloat *);
		if (out)
			*out = g_value_get_float(value);
		break;
	}
	case G_TYPE_DOUBLE: {
		gdouble *out = va_arg(*ap, gdouble *);
		if (out)
			*out = g_value_get_double(value);
		break;
	}
	case G_TYPE_STRING: {
		gchar **out = va_arg(*ap, gchar **);
		if (out)
			*out = g_value_dup_string(value);
		break;
	}
	case G_TYPE_POINTER: {
		gpointer *out = va_arg(*ap, gpointer *);
		if (out)
			*out = g_value_get_pointer(value);
		break;
	}
	case G_TYPE_BOXED: {
		gpointer *out = va_arg(*ap, gpointer *);
		if (out)
			*out = g_value_dup_boxed(value);
		break;
	}
	case G_TYPE_VARIANT: {
		GVariant **out = va_arg(*ap, GVariant **);
		if (out)
			*out = g_value_dup_variant(value);
		break;
	}
	case G_TYPE_OBJECT:
	case G_TYPE_INTERFACE: {
		gpointer *out = va_arg(*ap, gpointer *);
		if (out)
			*out = g_value_dup_object(value);
		break;
	}
	case G_TYPE_PARAM: {
		GParamSpec **out = va_arg(*ap, GParamSpec **);
		if (out)
			*out = g_value_dup_param(value);
		break;
	}
	default:
		return FALSE;
	}
	return TRUE;
}

void g_object_set_valist(GObject *object, const gchar *first_property_name, va_list var_args)
{
	if (!object)
		return;
	va_list ap;
	va_copy(ap, var_args);
	const gchar *name = first_property_name;
	while (name) {
		GParamSpec *pspec = dtk_find_property(G_OBJECT_TYPE(object), name);
		if (!pspec) {
			g_warning("g_object_set: object type '%s' has no property '%s'",
				  G_OBJECT_TYPE_NAME(object), name);
			break;
		}
		GValue value = G_VALUE_INIT;
		if (!dtk_value_read_varargs(pspec->value_type, &ap, &value)) {
			g_warning("g_object_set: unsupported property type '%s'",
				  g_type_name(pspec->value_type));
			break;
		}
		g_object_set_property(object, name, &value);
		g_value_unset(&value);
		name = va_arg(ap, const gchar *);
	}
	va_end(ap);
}

void g_object_get_valist(GObject *object, const gchar *first_property_name, va_list var_args)
{
	if (!object)
		return;
	va_list ap;
	va_copy(ap, var_args);
	const gchar *name = first_property_name;
	while (name) {
		GParamSpec *pspec = dtk_find_property(G_OBJECT_TYPE(object), name);
		if (!pspec) {
			g_warning("g_object_get: object type '%s' has no property '%s'",
				  G_OBJECT_TYPE_NAME(object), name);
			break;
		}
		GValue value = G_VALUE_INIT;
		g_value_init(&value, pspec->value_type);
		g_object_get_property(object, name, &value);
		dtk_value_write_varargs(&value, &ap);
		g_value_unset(&value);
		name = va_arg(ap, const gchar *);
	}
	va_end(ap);
}

void g_object_set(gpointer object, const gchar *first_property_name, ...)
{
	va_list ap;
	va_start(ap, first_property_name);
	g_object_set_valist(object, first_property_name, ap);
	va_end(ap);
}

void g_object_get(gpointer object, const gchar *first_property_name, ...)
{
	va_list ap;
	va_start(ap, first_property_name);
	g_object_get_valist(object, first_property_name, ap);
	va_end(ap);
}

/* ------------------------------------------------------------------ */
/* Construction                                                        */
/* ------------------------------------------------------------------ */

static GObject *dtk_object_new_internal(GType type, GObjectClass *klass, guint n,
					const gchar **names, const GValue *values)
{
	if (!g_type_test_flags(type, G_TYPE_FLAG_INSTANTIATABLE)) {
		g_warning("g_object_new: type '%s' is not instantiatable", g_type_name(type));
		return NULL;
	}
	if (g_type_test_flags(type, G_TYPE_FLAG_ABSTRACT)) {
		g_warning("g_object_new: cannot instantiate abstract type '%s'", g_type_name(type));
		return NULL;
	}
	if (n > 0 && (!names || !values)) {
		g_warning("g_object_new: invalid property arrays");
		return NULL;
	}
	GObject *object = (GObject *)g_type_create_instance(type);
	if (!object)
		return NULL;
	GType chain[64];
	guint depth = 0;
	for (GType t = type; t && depth < G_N_ELEMENTS(chain); t = g_type_parent(t))
		chain[depth++] = t;
	gboolean *used = g_new0(gboolean, n ? n : 1);
	/* Construct properties of ancestors first (construct-only included). */
	for (guint ci = depth; ci > 0; ci--) {
		DTKTypeNode *node = dtk_type_node(chain[ci - 1]);
		if (!node)
			continue;
		for (DTKProperty *p = node->properties; p; p = p->next) {
			GParamSpec *pspec = p->pspec;
			if (!(pspec->flags & (G_PARAM_CONSTRUCT | G_PARAM_CONSTRUCT_ONLY)))
				continue;
			const GValue *provided = NULL;
			for (guint i = 0; i < n; i++) {
				if (names[i] && strcmp(names[i], pspec->name) == 0) {
					provided = &values[i];
					used[i] = TRUE;
					break;
				}
			}
			if (!provided) {
				GValue def = G_VALUE_INIT;
				g_value_init(&def, pspec->value_type);
				g_value_copy(g_param_spec_get_default_value(pspec), &def);
				g_object_set_property(object, pspec->name, &def);
				g_value_unset(&def);
			} else {
				g_object_set_property(object, pspec->name, provided);
			}
		}
	}
	if (klass->constructed)
		klass->constructed(object);
	for (guint i = 0; i < n; i++) {
		if (!used[i] && names[i] && values[i].g_type)
			g_object_set_property(object, names[i], &values[i]);
	}
	g_free(used);
	return object;
}

GObject *g_object_new_valist(GType object_type, const gchar *first_property_name, va_list var_args)
{
	GObjectClass *klass = g_type_class_ref(object_type);
	if (!klass)
		return NULL;
	va_list ap;
	va_copy(ap, var_args);
	guint cap = 8, n = 0;
	const gchar **names = g_new(const gchar *, cap);
	GValue *values = g_new0(GValue, cap);
	const gchar *name = first_property_name;
	while (name) {
		GParamSpec *pspec = g_object_class_find_property(klass, name);
		if (!pspec) {
			g_warning("g_object_new: object type '%s' has no property '%s'",
				  g_type_name(object_type), name);
			break;
		}
		if (n == cap) {
			if (cap > G_MAXUINT / 2) {
				g_warning("g_object_new: too many properties");
				break;
			}
			guint old_cap = cap;
			cap *= 2;
			names = g_renew(const gchar *, names, cap);
			values = g_renew(GValue, values, cap);
			memset(values + old_cap, 0, (cap - old_cap) * sizeof(GValue));
		}
		if (!dtk_value_read_varargs(pspec->value_type, &ap, &values[n])) {
			g_warning("g_object_new: unsupported property type '%s'",
				  g_type_name(pspec->value_type));
			break;
		}
		names[n++] = name;
		name = va_arg(ap, const gchar *);
	}
	va_end(ap);
	GObject *object = dtk_object_new_internal(object_type, klass, n, names, values);
	for (guint i = 0; i < n; i++)
		g_value_unset(&values[i]);
	g_free(values);
	g_free(names);
	g_type_class_unref(klass);
	return object;
}

gpointer g_object_new(GType object_type, const gchar *first_property_name, ...)
{
	va_list ap;
	va_start(ap, first_property_name);
	GObject *object = g_object_new_valist(object_type, first_property_name, ap);
	va_end(ap);
	return object;
}

gpointer g_object_newv(GType object_type, guint n_parameters, GParameter *parameters)
{
	if (n_parameters > 0 && !parameters) {
		g_warning("g_object_newv: invalid parameters");
		return NULL;
	}
	const gchar **names = g_new0(const gchar *, n_parameters ? n_parameters : 1);
	GValue *values = g_new0(GValue, n_parameters ? n_parameters : 1);
	for (guint i = 0; i < n_parameters; i++) {
		names[i] = parameters[i].name;
		values[i] = parameters[i].value;
	}
	GObject *obj = g_object_new_with_properties(object_type, n_parameters, names, values);
	g_free(names);
	g_free(values);
	return obj;
}

GObject *g_object_new_with_properties(GType object_type, guint n_properties,
				      const char *names[], const GValue values[])
{
	if (n_properties > 0 && (!names || !values)) {
		g_warning("g_object_new_with_properties: invalid property arrays");
		return NULL;
	}
	GObjectClass *klass = g_type_class_ref(object_type);
	if (!klass)
		return NULL;
	GObject *object = dtk_object_new_internal(object_type, klass, n_properties,
						  (const gchar **)names, values);
	g_type_class_unref(klass);
	return object;
}

gpointer g_object_connect(gpointer object, const gchar *signal_spec, ...)
{
	if (!object)
		return NULL;
	va_list ap;
	va_start(ap, signal_spec);
	const gchar *spec = signal_spec;
	while (spec) {
		GConnectFlags flags = 0;
		const gchar *name = spec;
		if (g_str_has_prefix(spec, "signal-after::")) {
			flags = G_CONNECT_AFTER;
			name = spec + strlen("signal-after::");
		} else if (g_str_has_prefix(spec, "signal-swapped-after::")) {
			flags = G_CONNECT_AFTER | G_CONNECT_SWAPPED;
			name = spec + strlen("signal-swapped-after::");
		} else if (g_str_has_prefix(spec, "signal-swapped::")) {
			flags = G_CONNECT_SWAPPED;
			name = spec + strlen("signal-swapped::");
		} else if (g_str_has_prefix(spec, "signal::")) {
			name = spec + strlen("signal::");
		}
		GCallback cb = va_arg(ap, GCallback);
		gpointer data = va_arg(ap, gpointer);
		g_signal_connect_data(object, name, cb, data, NULL, flags);
		spec = va_arg(ap, const gchar *);
	}
	va_end(ap);
	return object;
}

void g_object_disconnect(gpointer object, const gchar *signal_spec, ...)
{
	(void)object;
	(void)signal_spec;
}
