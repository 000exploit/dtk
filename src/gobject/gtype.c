/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK GType registry: fundamental type ids 1..21 match upstream numbering,
 * derived type ids are pointers to DTKTypeNode.  Classes are initialised
 * lazily, copied from the parent class and cached for the process lifetime.
 */
#include "gobject-private.h"

#include <limits.h>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>

#ifdef PTHREAD_RECURSIVE_MUTEX_INITIALIZER_NP
static pthread_mutex_t dtk_type_mutex = PTHREAD_RECURSIVE_MUTEX_INITIALIZER_NP;
static inline void dtk_type_mutex_lock(void) { pthread_mutex_lock(&dtk_type_mutex); }
static inline void dtk_type_mutex_unlock(void) { pthread_mutex_unlock(&dtk_type_mutex); }
#else
static pthread_mutex_t dtk_type_mutex = PTHREAD_MUTEX_INITIALIZER;
static pthread_once_t dtk_type_once = PTHREAD_ONCE_INIT;
static void dtk_type_mutex_init(void)
{
	pthread_mutexattr_t attr;
	pthread_mutexattr_init(&attr);
	pthread_mutexattr_settype(&attr, PTHREAD_MUTEX_RECURSIVE);
	pthread_mutex_init(&dtk_type_mutex, &attr);
	pthread_mutexattr_destroy(&attr);
}
static inline void dtk_type_mutex_lock(void)
{
	pthread_once(&dtk_type_once, dtk_type_mutex_init);
	pthread_mutex_lock(&dtk_type_mutex);
}
static inline void dtk_type_mutex_unlock(void)
{
	pthread_mutex_unlock(&dtk_type_mutex);
}
#endif
static pthread_once_t dtk_fund_once = PTHREAD_ONCE_INIT;
static DTKTypeNode dtk_fund_nodes[256];
static guint dtk_next_fundamental = G_TYPE_RESERVED_USER_FIRST;

static DTKTypeNode **dtk_derived_nodes;
static guint dtk_n_derived, dtk_alloc_derived;

/* Lock-free read-mostly hash table of derived types. Nodes are immutable
 * once published for lookup purposes, so readers only need acquire loads. */
#define DTK_TYPE_BUCKETS 2048u
static DTKTypeNode *dtk_type_buckets[DTK_TYPE_BUCKETS];

static inline guint dtk_type_hash(GType type)
{
	guintptr v = (guintptr)type;
	v >>= 4;
	v *= 0x9e3779b97f4a7c15ull;
	return (guint)(v ^ (v >> 32)) & (DTK_TYPE_BUCKETS - 1);
}

void dtk_type_lock(void)
{
	dtk_type_mutex_lock();
}

void dtk_type_unlock(void)
{
	dtk_type_mutex_unlock();
}

static void dtk_fund_init(void)
{
	static const struct {
		guint idx;
		const char *name;
		guint flags;
	} table[] = {
		{ 1, "void", 0 },
		{ 2, "GInterface", G_TYPE_FLAG_DERIVABLE },
		{ 3, "gchar", G_TYPE_FLAG_DERIVABLE },
		{ 4, "guchar", G_TYPE_FLAG_DERIVABLE },
		{ 5, "gboolean", G_TYPE_FLAG_DERIVABLE },
		{ 6, "gint", G_TYPE_FLAG_DERIVABLE },
		{ 7, "guint", G_TYPE_FLAG_DERIVABLE },
		{ 8, "glong", G_TYPE_FLAG_DERIVABLE },
		{ 9, "gulong", G_TYPE_FLAG_DERIVABLE },
		{ 10, "gint64", G_TYPE_FLAG_DERIVABLE },
		{ 11, "guint64", G_TYPE_FLAG_DERIVABLE },
		{ 12, "GEnum", G_TYPE_FLAG_CLASSED | G_TYPE_FLAG_DERIVABLE |
				    G_TYPE_FLAG_ABSTRACT | G_TYPE_FLAG_VALUE_ABSTRACT },
		{ 13, "GFlags", G_TYPE_FLAG_CLASSED | G_TYPE_FLAG_DERIVABLE |
				     G_TYPE_FLAG_ABSTRACT | G_TYPE_FLAG_VALUE_ABSTRACT },
		{ 14, "gfloat", G_TYPE_FLAG_DERIVABLE },
		{ 15, "gdouble", G_TYPE_FLAG_DERIVABLE },
		{ 16, "gchararray", G_TYPE_FLAG_DERIVABLE },
		{ 17, "gpointer", G_TYPE_FLAG_DERIVABLE },
		{ 18, "GBoxed", G_TYPE_FLAG_DERIVABLE | G_TYPE_FLAG_ABSTRACT |
				    G_TYPE_FLAG_VALUE_ABSTRACT },
		{ 19, "GParam", G_TYPE_FLAG_CLASSED | G_TYPE_FLAG_INSTANTIATABLE |
				    G_TYPE_FLAG_DERIVABLE | G_TYPE_FLAG_DEEP_DERIVABLE |
				    G_TYPE_FLAG_ABSTRACT },
		{ 20, "GObject", G_TYPE_FLAG_CLASSED | G_TYPE_FLAG_INSTANTIATABLE |
				     G_TYPE_FLAG_DERIVABLE | G_TYPE_FLAG_DEEP_DERIVABLE },
		{ 21, "GVariant", G_TYPE_FLAG_DERIVABLE },
	};
	for (gsize i = 0; i < G_N_ELEMENTS(table); i++) {
		DTKTypeNode *n = &dtk_fund_nodes[table[i].idx];
		n->magic = DTK_TYPE_MAGIC;
		n->name = g_intern_static_string(table[i].name);
		n->type = G_TYPE_MAKE_FUNDAMENTAL(table[i].idx);
		n->parent = 0;
		n->fundamental = n->type;
		n->flags = table[i].flags;
		n->instance_size = table[i].idx == 20 ? sizeof(GObject) : 0;
		if (table[i].idx == 20)
			n->class_size = sizeof(GObjectClass);
		else if (table[i].idx == 19)
			n->class_size = sizeof(GParamSpecClass);
		else if (table[i].idx == 2)
			n->class_size = sizeof(GTypeInterface);
		else
			n->class_size = 0;
		n->private_offset = 0;
	}
}

static DTKTypeNode *dtk_find_derived_by_type_locked(GType type)
{
	if (type == 0)
		return NULL;
	DTKTypeNode *n = __atomic_load_n(&dtk_type_buckets[dtk_type_hash(type)],
					 __ATOMIC_ACQUIRE);
	while (n) {
		if (n->type == type)
			return n;
		n = __atomic_load_n(&n->hash_next, __ATOMIC_ACQUIRE);
	}
	return NULL;
}

DTKTypeNode *dtk_type_node(GType type)
{
	if (type == 0)
		return NULL;
	if (type <= G_TYPE_FUNDAMENTAL_MAX) {
		pthread_once(&dtk_fund_once, dtk_fund_init);
		guint idx = (guint)(type >> G_TYPE_FUNDAMENTAL_SHIFT);
		if (idx == 0 || idx >= G_N_ELEMENTS(dtk_fund_nodes))
			return NULL;
		if (dtk_fund_nodes[idx].magic != DTK_TYPE_MAGIC)
			return NULL;
		return &dtk_fund_nodes[idx];
	}
	/* Only dereference pointers that are actually in the registry; this
	 * turns bogus/corrupted GType values into a safe NULL lookup. */
	DTKTypeNode *node = dtk_find_derived_by_type_locked(type);
	if (!node || node->magic != DTK_TYPE_MAGIC)
		return NULL;
	return node;
}

guint dtk_type_total_private(GType type)
{
	DTKTypeNode *node = dtk_type_node(type);
	return node ? node->private_total : 0;
}

static DTKTypeNode *dtk_find_derived_by_name_locked(const gchar *name)
{
	for (guint i = 0; i < dtk_n_derived; i++)
		if (strcmp(dtk_derived_nodes[i]->name, name) == 0)
			return dtk_derived_nodes[i];
	return NULL;
}

static GType dtk_register_node(GType parent_type, const gchar *type_name, guint class_size,
			       GClassInitFunc class_init, gpointer class_data, guint instance_size,
			       GInstanceInitFunc instance_init, GTypeFlags flags)
{
	if (!type_name || !*type_name)
		return 0;
	pthread_once(&dtk_fund_once, dtk_fund_init);
	dtk_type_lock();
	DTKTypeNode *existing = dtk_find_derived_by_name_locked(type_name);
	if (existing) {
		dtk_type_unlock();
		return existing->type;
	}
	DTKTypeNode *pnode = dtk_type_node(parent_type);
	if (!pnode) {
		g_warning("g_type_register_static: invalid parent type %zu", (gsize)parent_type);
		dtk_type_unlock();
		return 0;
	}
	DTKTypeNode *node = g_malloc0(sizeof(*node));
	node->magic = DTK_TYPE_MAGIC;
	node->name = g_intern_string(type_name);
	node->parent = parent_type;
	node->class_init = class_init;
	node->class_data = class_data;
	node->instance_init = instance_init;
	if (pnode->fundamental != pnode->type) {
		/* parent is itself derived */
		node->fundamental = pnode->fundamental;
		node->flags = (pnode->flags & (G_TYPE_FLAG_CLASSED | G_TYPE_FLAG_INSTANTIATABLE |
					       G_TYPE_FLAG_DERIVABLE | G_TYPE_FLAG_DEEP_DERIVABLE)) |
			      ((guint)flags & (G_TYPE_FLAG_ABSTRACT | G_TYPE_FLAG_VALUE_ABSTRACT |
					       G_TYPE_FLAG_FINAL));
		if (instance_size < pnode->instance_size)
			instance_size = pnode->instance_size;
		if (class_size < pnode->class_size)
			class_size = pnode->class_size;
	} else if (pnode->type == G_TYPE_OBJECT) {
		node->fundamental = G_TYPE_OBJECT;
		node->flags = (pnode->flags & (G_TYPE_FLAG_CLASSED | G_TYPE_FLAG_INSTANTIATABLE |
					       G_TYPE_FLAG_DERIVABLE | G_TYPE_FLAG_DEEP_DERIVABLE)) |
			      ((guint)flags & (G_TYPE_FLAG_ABSTRACT | G_TYPE_FLAG_VALUE_ABSTRACT |
					       G_TYPE_FLAG_FINAL));
		if (instance_size < sizeof(GObject))
			instance_size = sizeof(GObject);
		if (class_size < sizeof(GObjectClass))
			class_size = sizeof(GObjectClass);
	} else {
		/* boxed/pointer/enum/flags/interface-like derived types:
		 * inherit structural flags from the parent, but not its
		 * abstract-ish type flags. */
		node->fundamental = pnode->type;
		node->flags = (pnode->flags & (G_TYPE_FLAG_CLASSED | G_TYPE_FLAG_INSTANTIATABLE |
					       G_TYPE_FLAG_DERIVABLE | G_TYPE_FLAG_DEEP_DERIVABLE)) |
			      ((guint)flags & (G_TYPE_FLAG_ABSTRACT | G_TYPE_FLAG_VALUE_ABSTRACT |
					       G_TYPE_FLAG_FINAL));
	}
	if (node->fundamental == G_TYPE_OBJECT) {
		node->flags |= G_TYPE_FLAG_CLASSED | G_TYPE_FLAG_INSTANTIATABLE |
			       G_TYPE_FLAG_DERIVABLE | G_TYPE_FLAG_DEEP_DERIVABLE;
		/* Object instances reserve space for every ancestor's private
		 * data. A derived type without G_ADD_PRIVATE must still inherit
		 * the parent's private_total so instance allocation offsets and
		 * g_type_instance_get_private(parent_type) stay correct. */
		if (pnode->fundamental == G_TYPE_OBJECT)
			node->private_total = pnode->private_total;
	}
	if (node->fundamental == G_TYPE_INTERFACE && class_size < sizeof(GTypeInterface))
		class_size = sizeof(GTypeInterface);
	node->class_size = class_size;
	node->instance_size = instance_size;
	node->type = (GType)(guintptr)node;
	if (dtk_n_derived == dtk_alloc_derived) {
		if (dtk_alloc_derived > G_MAXUINT / 2 || dtk_alloc_derived == 0) {
			if (dtk_alloc_derived > G_MAXUINT / 2) {
				g_free(node);
				dtk_type_unlock();
				g_warning("g_type_register_static: too many types");
				return 0;
			}
			dtk_alloc_derived = 32;
		} else {
			dtk_alloc_derived *= 2;
		}
		dtk_derived_nodes = g_realloc(dtk_derived_nodes,
					      (gsize)dtk_alloc_derived * sizeof(dtk_derived_nodes[0]));
	}
	dtk_derived_nodes[dtk_n_derived++] = node;
	guint h = dtk_type_hash(node->type);
	node->hash_next = __atomic_load_n(&dtk_type_buckets[h], __ATOMIC_RELAXED);
	__atomic_store_n(&dtk_type_buckets[h], node, __ATOMIC_RELEASE);
	GType result = node->type;
	dtk_type_unlock();
	return result;
}

GType g_type_register_dynamic(GType parent_type, const gchar *type_name,
			      GTypePlugin *plugin, GTypeFlags flags)
{
	if (!type_name || !plugin)
		return 0;
	GType existing = g_type_from_name(type_name);
	if (existing)
		return existing;
	GType type = dtk_register_node(parent_type, type_name, 0, NULL, NULL, 0, NULL, flags);
	if (!type)
		return 0;
	DTKTypeNode *node = (DTKTypeNode *)(guintptr)type;
	GTypeInfo info;
	GTypeValueTable vt;
	memset(&info, 0, sizeof(info));
	memset(&vt, 0, sizeof(vt));
	g_type_plugin_complete_type_info(plugin, type, &info, &vt);
	node->class_size = info.class_size;
	node->instance_size = info.instance_size;
	node->class_init = info.class_init;
	node->class_data = (gpointer)info.class_data;
	node->instance_init = info.instance_init;
	node->value_table = info.value_table;
	node->plugin = plugin;
	return type;
}

GType g_type_register_static_simple(GType parent_type, const gchar *type_name, guint class_size,
				    GClassInitFunc class_init, guint instance_size,
				    GInstanceInitFunc instance_init, GTypeFlags flags)
{
	return dtk_register_node(parent_type, type_name, class_size, class_init, NULL,
				 instance_size, instance_init, flags);
}

GType g_type_register_static(GType parent_type, const gchar *type_name, const GTypeInfo *info,
			     GTypeFlags flags)
{
	if (!info)
		return 0;
	GType type = dtk_register_node(parent_type, type_name, info->class_size, info->class_init,
				       (gpointer)info->class_data, info->instance_size,
				       info->instance_init, flags);
	if (type) {
		DTKTypeNode *node = (DTKTypeNode *)(guintptr)type;
		if (info->value_table)
			node->value_table = info->value_table;
	}
	return type;
}

GType g_type_register_fundamental(GType type_id, const gchar *type_name,
				  const GTypeInfo *info, const GTypeFundamentalInfo *finfo,
				  GTypeFlags flags)
{
	if (!type_name || !*type_name || !info || !finfo)
		return 0;
	pthread_once(&dtk_fund_once, dtk_fund_init);
	guint idx = (guint)(type_id >> G_TYPE_FUNDAMENTAL_SHIFT);
	if (idx == 0 || idx >= G_N_ELEMENTS(dtk_fund_nodes) ||
	    (type_id & ((1u << G_TYPE_FUNDAMENTAL_SHIFT) - 1)) != 0)
		return 0;
	dtk_type_lock();
	DTKTypeNode *n = &dtk_fund_nodes[idx];
	if (n->magic == DTK_TYPE_MAGIC) {
		gboolean same = n->name && strcmp(n->name, type_name) == 0;
		GType existing = n->type;
		dtk_type_unlock();
		return same ? existing : 0;
	}
	if (idx < G_TYPE_RESERVED_USER_FIRST) {
		dtk_type_unlock();
		return 0;
	}
	memset(n, 0, sizeof(*n));
	n->magic = DTK_TYPE_MAGIC;
	n->name = g_intern_string(type_name);
	n->type = type_id;
	n->parent = 0;
	n->fundamental = type_id;
	n->flags = (finfo->type_flags & (G_TYPE_FLAG_CLASSED | G_TYPE_FLAG_INSTANTIATABLE |
					 G_TYPE_FLAG_DERIVABLE | G_TYPE_FLAG_DEEP_DERIVABLE)) |
		   ((guint)flags & (G_TYPE_FLAG_ABSTRACT | G_TYPE_FLAG_VALUE_ABSTRACT |
				    G_TYPE_FLAG_FINAL));
	n->class_size = info->class_size;
	n->instance_size = info->instance_size;
	n->class_init = info->class_init;
	n->class_data = (gpointer)info->class_data;
	n->instance_init = info->instance_init;
	n->value_table = info->value_table;
	if (n->flags & G_TYPE_FLAG_CLASSED) {
		if (n->class_size < sizeof(GTypeClass))
			n->class_size = sizeof(GTypeClass);
	}
	if (n->flags & G_TYPE_FLAG_INSTANTIATABLE) {
		if (n->instance_size < sizeof(GTypeInstance))
			n->instance_size = sizeof(GTypeInstance);
	}
	dtk_type_unlock();
	return type_id;
}

GType g_type_fundamental_next(void)
{
	dtk_type_lock();
	guint idx = dtk_next_fundamental;
	while (idx < G_N_ELEMENTS(dtk_fund_nodes) && dtk_fund_nodes[idx].magic == DTK_TYPE_MAGIC)
		idx++;
	if (idx >= G_N_ELEMENTS(dtk_fund_nodes)) {
		dtk_type_unlock();
		return 0;
	}
	dtk_next_fundamental = idx + 1;
	dtk_type_unlock();
	return G_TYPE_MAKE_FUNDAMENTAL(idx);
}

gpointer g_type_get_qdata(GType type, GQuark quark)
{
	DTKTypeNode *node = dtk_type_node(type);
	if (!node)
		return NULL;
	dtk_type_lock();
	gpointer result = NULL;
	for (DTKTypeQData *q = node->qdata; q; q = q->next)
		if (q->quark == quark) {
			result = q->data;
			break;
		}
	dtk_type_unlock();
	return result;
}

void g_type_set_qdata(GType type, GQuark quark, gpointer data)
{
	DTKTypeNode *node = dtk_type_node(type);
	if (!node)
		return;
	dtk_type_lock();
	for (DTKTypeQData *q = node->qdata; q; q = q->next)
		if (q->quark == quark) {
			q->data = data;
			dtk_type_unlock();
			return;
		}
	DTKTypeQData *q = g_new0(DTKTypeQData, 1);
	q->quark = quark;
	q->data = data;
	q->next = node->qdata;
	node->qdata = q;
	dtk_type_unlock();
}

void dtk_type_set_plugin(GType type, GTypePlugin *plugin)
{
	DTKTypeNode *node = dtk_type_node(type);
	if (node)
		node->plugin = plugin;
}

void dtk_interface_set_plugin(GType instance_type, GType interface_type, GTypePlugin *plugin)
{
	DTKTypeNode *node = dtk_type_node(instance_type);
	if (!node)
		return;
	dtk_type_lock();
	for (DTKInterfaceInfo *ii = node->interfaces; ii; ii = ii->next)
		if (ii->iface_type == interface_type) {
			ii->plugin = plugin;
			break;
		}
	dtk_type_unlock();
}

GTypePlugin *g_type_get_plugin(GType type)
{
	DTKTypeNode *node = dtk_type_node(type);
	return node ? node->plugin : NULL;
}

GTypePlugin *g_type_interface_get_plugin(GType instance_type, GType interface_type)
{
	DTKTypeNode *node = dtk_type_node(instance_type);
	if (!node)
		return NULL;
	dtk_type_lock();
	GTypePlugin *result = NULL;
	for (DTKInterfaceInfo *ii = node->interfaces; ii; ii = ii->next)
		if (ii->iface_type == interface_type) {
			result = ii->plugin;
			break;
		}
	dtk_type_unlock();
	return result;
}

GType g_boxed_type_register_static(const gchar *name, GBoxedCopyFunc copy_func,
				   GBoxedFreeFunc free_func)
{
	GType type = dtk_register_node(G_TYPE_BOXED, name, 0, NULL, NULL, 0, NULL, 0);
	if (type) {
		dtk_type_lock();
		DTKTypeNode *node = (DTKTypeNode *)(guintptr)type;
		node->boxed_copy = copy_func;
		node->boxed_free = free_func;
		dtk_type_unlock();
	}
	return type;
}

GType g_pointer_type_register_static(const gchar *name)
{
	return dtk_register_node(G_TYPE_POINTER, name, 0, NULL, NULL, 0, NULL, 0);
}

gpointer g_boxed_copy(GType boxed_type, gconstpointer src_boxed)
{
	if (!src_boxed)
		return NULL;
	DTKTypeNode *node = dtk_type_node(boxed_type);
	if (!node || g_type_fundamental(boxed_type) != G_TYPE_BOXED || !node->boxed_copy) {
		g_warning("g_boxed_copy: type '%s' is not a copyable boxed type",
			  g_type_name(boxed_type) ? g_type_name(boxed_type) : "<invalid>");
		return NULL;
	}
	return node->boxed_copy((gpointer)src_boxed);
}

void g_boxed_free(GType boxed_type, gpointer boxed)
{
	if (!boxed)
		return;
	DTKTypeNode *node = dtk_type_node(boxed_type);
	if (!node || g_type_fundamental(boxed_type) != G_TYPE_BOXED || !node->boxed_free) {
		g_warning("g_boxed_free: type '%s' is not a freeable boxed type",
			  g_type_name(boxed_type) ? g_type_name(boxed_type) : "<invalid>");
		return;
	}
	node->boxed_free(boxed);
}

GType g_gtype_get_type(void)
{
	static gsize type_id = 0;
	if (g_once_init_enter_pointer((gpointer *)&type_id)) {
		GType t = g_pointer_type_register_static("GType");
		g_once_init_leave_pointer((gpointer *)&type_id, (gpointer)t);
	}
	return (GType)type_id;
}

static gpointer dtk_class_ensure_locked(GType type);

static DTKClassIface *dtk_class_iface_find(DTKTypeNode *node, GType iface_type)
{
	if (!node)
		return NULL;
	for (DTKClassIface *ci = node->class_ifaces; ci; ci = ci->next)
		if (ci->iface_type == iface_type)
			return ci;
	return NULL;
}

static void dtk_apply_interface_locked(DTKTypeNode *node, DTKInterfaceInfo *info, gpointer klass)
{
	GType iface_type = info->iface_type;
	DTKTypeNode *inode = dtk_type_node(iface_type);
	if (!inode)
		return;
	gpointer parent_vtable = NULL;
	if (node->parent && G_TYPE_IS_DERIVED(node->parent)) {
		DTKTypeNode *pnode = dtk_type_node(node->parent);
		DTKClassIface *pci = dtk_class_iface_find(pnode, iface_type);
		if (pci)
			parent_vtable = pci->vtable;
	}
	gpointer template_vtable = dtk_class_ensure_locked(iface_type);
	guint vsize = inode->class_size ? inode->class_size : sizeof(GTypeInterface);
	gpointer vtable = g_malloc0(vsize);
	if (parent_vtable)
		memcpy(vtable, parent_vtable, vsize);
	else if (template_vtable)
		memcpy(vtable, template_vtable, vsize);
	GTypeInterface *iface = vtable;
	iface->g_type = iface_type;
	iface->g_instance_type = node->type;
	if (info->init)
		info->init(vtable, info->data);
	/* Prepend so overrides are found first; inherited entries stay copied
	 * in the parent's list below. */
	DTKClassIface *ci = g_malloc0(sizeof(*ci));
	ci->iface_type = iface_type;
	ci->vtable = vtable;
	ci->next = node->class_ifaces;
	node->class_ifaces = ci;
	(void)klass;
}

static gpointer dtk_class_ensure_locked(GType type)
{
	DTKTypeNode *node = dtk_type_node(type);
	if (!node)
		return NULL;
	if (!(node->flags & G_TYPE_FLAG_CLASSED) && node->fundamental != G_TYPE_INTERFACE)
		return NULL;
	if (node->class_ptr)
		return node->class_ptr;
	if (type == G_TYPE_OBJECT) {
		gpointer klass = g_malloc0(node->class_size ? node->class_size :
					   sizeof(GObjectClass));
		((GTypeClass *)klass)->g_type = type;
		node->class_ptr = klass;
		dtk_gobject_class_init_base((GObjectClass *)klass);
		return klass;
	}
	if (type == G_TYPE_INTERFACE) {
		gpointer klass = g_malloc0(sizeof(GTypeInterface));
		((GTypeClass *)klass)->g_type = type;
		node->class_ptr = klass;
		return klass;
	}
	gpointer parent_class = NULL;
	if (node->parent && node->parent != G_TYPE_INTERFACE)
		parent_class = dtk_class_ensure_locked(node->parent);
	guint size = node->class_size;
	if (!size)
		size = node->fundamental == G_TYPE_INTERFACE ? sizeof(GTypeInterface) :
		       sizeof(GTypeClass);
	gpointer klass = g_malloc0(size);
	if (parent_class) {
		DTKTypeNode *pnode = dtk_type_node(node->parent);
		guint copy = size;
		if (pnode && pnode->class_size < copy)
			copy = pnode->class_size;
		memcpy(klass, parent_class, copy);
	}
	((GTypeClass *)klass)->g_type = type;
	node->class_ptr = klass;
	if (node->fundamental == G_TYPE_INTERFACE) {
		/* Interface template vtable. */
		GTypeInterface *iface = klass;
		iface->g_type = type;
		iface->g_instance_type = 0;
		if (node->class_init)
			node->class_init(klass, node->class_data);
		return klass;
	}
	if (node->class_init)
		node->class_init(klass, node->class_data);
	/* Inherit copies of parent's interface vtables so chain-up works. */
	if (parent_class) {
		DTKTypeNode *pnode = dtk_type_node(node->parent);
		if (pnode) {
			for (DTKClassIface *pci = pnode->class_ifaces; pci; pci = pci->next) {
				DTKTypeNode *inode = dtk_type_node(pci->iface_type);
				guint vsize = inode && inode->class_size ? inode->class_size :
					       sizeof(GTypeInterface);
				gpointer vtable = g_malloc0(vsize);
				memcpy(vtable, pci->vtable, vsize);
				((GTypeInterface *)vtable)->g_instance_type = type;
				DTKClassIface *ci = g_malloc0(sizeof(*ci));
				ci->iface_type = pci->iface_type;
				ci->vtable = vtable;
				ci->next = node->class_ifaces;
				node->class_ifaces = ci;
			}
		}
	}
	for (DTKInterfaceInfo *info = node->interfaces; info; info = info->next)
		dtk_apply_interface_locked(node, info, klass);
	return klass;
}

gpointer g_type_class_ref(GType type)
{
	dtk_type_lock();
	DTKTypeNode *node = dtk_type_node(type);
	if (!node || (!(node->flags & G_TYPE_FLAG_CLASSED) &&
		      node->fundamental != G_TYPE_INTERFACE)) {
		dtk_type_unlock();
		return NULL;
	}
	gpointer klass = dtk_class_ensure_locked(type);
	if (klass) {
		if (node->class_ref_count >= G_MAXINT) {
			g_warning("g_type_class_ref: class ref_count overflow");
		} else {
			node->class_ref_count++;
		}
	}
	dtk_type_unlock();
	return klass;
}

void g_type_ensure(GType type)
{
	/* Upstream GLib 2.90 treats this as a no-op: evaluating the GType
	 * getter argument already registered the type, and class_init runs
	 * lazily on first class/instance use (eagerly initializing classes
	 * here breaks libraries whose class_init assumes all _get_type()
	 * functions were already called). */
	if (!type || type == G_TYPE_INVALID || type == G_TYPE_NONE)
		return;
}

void g_type_class_unref(gpointer g_class)
{
	if (!g_class)
		return;
	dtk_type_lock();
	GType type = ((GTypeClass *)g_class)->g_type;
	DTKTypeNode *node = dtk_type_node(type);
	if (node && node->class_ptr == g_class && node->class_ref_count > 0)
		node->class_ref_count--;
	dtk_type_unlock();
}

gpointer g_type_class_peek(GType type)
{
	DTKTypeNode *node = dtk_type_node(type);
	return node ? node->class_ptr : NULL;
}

gpointer g_type_class_peek_static(GType type)
{
	return g_type_class_peek(type);
}

gpointer g_type_class_peek_parent(gpointer g_class)
{
	if (!g_class)
		return NULL;
	DTKTypeNode *node = dtk_type_node(((GTypeClass *)g_class)->g_type);
	if (!node || !node->parent)
		return NULL;
	DTKTypeNode *pnode = dtk_type_node(node->parent);
	return pnode ? pnode->class_ptr : NULL;
}

gint g_type_add_instance_private(GType class_type, gsize instance_size)
{
	dtk_type_lock();
	DTKTypeNode *node = dtk_type_node(class_type);
	if (!node) {
		dtk_type_unlock();
		return 0;
	}
	gsize align = G_ALIGNOF(max_align_t);
	if (align < G_ALIGNOF(gpointer))
		align = G_ALIGNOF(gpointer);
	if (instance_size > G_MAXSIZE - (align - 1)) {
		dtk_type_unlock();
		g_warning("g_type_add_instance_private: size overflow");
		return 0;
	}
	gsize aligned = (instance_size + align - 1) & ~(align - 1);
	gsize parent_total = 0;
	if (node->parent && G_TYPE_IS_DERIVED(node->parent)) {
		DTKTypeNode *pnode = dtk_type_node(node->parent);
		if (pnode)
			parent_total = pnode->private_total;
	}
	if (aligned > G_MAXINT || parent_total > (gsize)G_MAXINT - aligned) {
		dtk_type_unlock();
		g_warning("g_type_add_instance_private: private data size overflow");
		return 0;
	}
	node->private_size = (guint)aligned;
	node->private_total = (guint)(parent_total + aligned);
	node->private_offset = -(gint)node->private_total;
	dtk_type_unlock();
	/* Upstream returns the aligned private size (positive); the class
	 * adjustment callback converts it to the negative total offset. */
	return (gint)aligned;
}

void g_type_class_adjust_private_offset(gpointer g_class, gint *private_offset)
{
	if (!g_class || !private_offset || *private_offset == 0)
		return;
	dtk_type_lock();
	DTKTypeNode *node = dtk_type_node(((GTypeClass *)g_class)->g_type);
	if (node && node->private_total)
		*private_offset = node->private_offset;
	dtk_type_unlock();
}

static guint dtk_legacy_private_sum(GType type)
{
	guint total = 0;
	for (GType t = type; t && G_TYPE_IS_DERIVED(t); t = g_type_parent(t)) {
		DTKTypeNode *n = dtk_type_node(t);
		if (n)
			total += n->legacy_private_size;
	}
	return total;
}

void g_type_class_add_private(gpointer g_class, gsize private_size)
{
	if (!g_class || private_size == 0)
		return;
	GType type = G_TYPE_FROM_CLASS((GTypeClass *)g_class);
	DTKTypeNode *node = dtk_type_node(type);
	if (!node)
		return;
	gsize align = G_ALIGNOF(max_align_t);
	if (align < G_ALIGNOF(gpointer))
		align = G_ALIGNOF(gpointer);
	gsize aligned = (private_size + align - 1) & ~(align - 1);
	node->legacy_private_size = (guint)aligned;
}

gpointer g_type_instance_get_private(GTypeInstance *instance, GType private_type)
{
	if (!instance)
		return NULL;
	DTKTypeNode *node = dtk_type_node(private_type);
	if (!node)
		return NULL;
	DTKTypeNode *inode = dtk_type_node(G_TYPE_FROM_INSTANCE(instance));
	if (node->legacy_private_size > 0) {
		guint modern = inode ? inode->private_total : 0;
		guint legacy = dtk_legacy_private_sum(private_type);
		return (guchar *)instance - modern - legacy;
	}
	if (node->private_offset == 0)
		return NULL;
	return (guchar *)instance + node->private_offset;
}

GTypeInstance *g_type_create_instance(GType type)
{
	dtk_type_lock();
	DTKTypeNode *node = dtk_type_node(type);
	if (!node || !(node->flags & G_TYPE_FLAG_INSTANTIATABLE) || node->instance_size == 0) {
		g_warning("g_type_create_instance: type '%s' is not instantiatable",
			  node ? node->name : "<invalid>");
		dtk_type_unlock();
		return NULL;
	}
	gpointer klass = dtk_class_ensure_locked(type);
	if (!klass) {
		dtk_type_unlock();
		g_warning("g_type_create_instance: failed to initialize class");
		return NULL;
	}
	guint priv = node->private_total + dtk_legacy_private_sum(type);
	guint size = node->instance_size;
	gsize total;
	if (__builtin_add_overflow((gsize)priv, (gsize)size, &total)) {
		dtk_type_unlock();
		g_warning("g_type_create_instance: instance size overflow");
		return NULL;
	}
	guchar *base = g_malloc0(total);
	GTypeInstance *instance = (GTypeInstance *)(base + priv);
	instance->g_class = (GTypeClass *)klass;
	if (node->fundamental == G_TYPE_OBJECT)
		dtk_gobject_instance_init_base((GObject *)instance);
	DTKTypeNode *stack[64];
	guint depth = 0;
	for (DTKTypeNode *n = node; n; n = n->parent ? dtk_type_node(n->parent) : NULL) {
		if (depth < G_N_ELEMENTS(stack))
			stack[depth++] = n;
		if (n->parent == 0)
			break;
	}
	for (guint i = depth; i > 0; i--) {
		DTKTypeNode *n = stack[i - 1];
		if (n->instance_init)
			n->instance_init(instance, klass);
	}
	dtk_type_unlock();
	return instance;
}

void g_type_free_instance(GTypeInstance *instance)
{
	if (!instance)
		return;
	DTKTypeNode *node = dtk_type_node(G_TYPE_FROM_INSTANCE(instance));
	guint priv = node ? node->private_total + dtk_legacy_private_sum(G_TYPE_FROM_INSTANCE(instance)) : 0;
	if (priv)
		g_free((guchar *)instance - priv);
	else
		g_free(instance);
}

void g_type_init(void)
{
}

const gchar *g_type_name(GType type)
{
	DTKTypeNode *node = dtk_type_node(type);
	return node ? node->name : NULL;
}

GQuark g_type_qname(GType type)
{
	const gchar *name = g_type_name(type);
	return name ? g_quark_from_string(name) : 0;
}

GType g_type_from_name(const gchar *name)
{
	if (!name)
		return 0;
	pthread_once(&dtk_fund_once, dtk_fund_init);
	if (strcmp(name, "GType") == 0)
		(void)g_gtype_get_type();
	dtk_type_lock();
	for (guint i = 1; i < G_N_ELEMENTS(dtk_fund_nodes); i++) {
		if (dtk_fund_nodes[i].magic == DTK_TYPE_MAGIC &&
		    dtk_fund_nodes[i].name && strcmp(dtk_fund_nodes[i].name, name) == 0) {
			GType t = dtk_fund_nodes[i].type;
			dtk_type_unlock();
			return t;
		}
	}
	DTKTypeNode *n = dtk_find_derived_by_name_locked(name);
	GType t = n ? n->type : 0;
	dtk_type_unlock();
	return t;
}

GType g_type_parent(GType type)
{
	DTKTypeNode *node = dtk_type_node(type);
	return node ? node->parent : 0;
}

guint g_type_depth(GType type)
{
	if (!type)
		return 0;
	guint depth = 1;
	while (type && G_TYPE_IS_DERIVED(type)) {
		DTKTypeNode *node = dtk_type_node(type);
		if (!node)
			break;
		type = node->parent;
		if (!type)
			break;
		depth++;
	}
	return depth;
}

static gboolean dtk_type_is_a_depth(GType type, GType is_a_type, guint depth)
{
	if (type == is_a_type)
		return TRUE;
	if (!type || !is_a_type || depth > 64)
		return FALSE;
	if (!G_TYPE_IS_DERIVED(type))
		return FALSE;
	DTKTypeNode *node = dtk_type_node(type);
	if (!node)
		return FALSE;
	if (node->fundamental == G_TYPE_INTERFACE) {
		if (is_a_type == G_TYPE_INTERFACE)
			return TRUE;
		for (DTKPrereq *p = node->prereqs; p; p = p->next)
			if (dtk_type_is_a_depth(p->type, is_a_type, depth + 1))
				return TRUE;
		return FALSE;
	}
	for (GType t = type; t; t = G_TYPE_IS_DERIVED(t) ? g_type_parent(t) : 0) {
		if (t == is_a_type)
			return TRUE;
		if (!G_TYPE_IS_DERIVED(t))
			break;
		DTKTypeNode *n = dtk_type_node(t);
		if (!n)
			break;
		for (DTKInterfaceInfo *ii = n->interfaces; ii; ii = ii->next) {
			if (ii->iface_type == is_a_type)
				return TRUE;
			if (dtk_type_is_a_depth(ii->iface_type, is_a_type, depth + 1))
				return TRUE;
		}
	}
	return FALSE;
}

gboolean g_type_is_a(GType type, GType is_a_type)
{
	return dtk_type_is_a_depth(type, is_a_type, 0);
}

GType g_type_fundamental(GType type_id)
{
	DTKTypeNode *node = dtk_type_node(type_id);
	return node ? node->fundamental : 0;
}

gboolean g_type_test_flags(GType type, guint flags)
{
	DTKTypeNode *node = dtk_type_node(type);
	if (!node)
		return FALSE;
	return (node->flags & flags) == flags;
}

gboolean g_type_check_is_value_type(GType type)
{
	if (!type || type == G_TYPE_INVALID || type == G_TYPE_NONE || type == G_TYPE_INTERFACE)
		return FALSE;
	DTKTypeNode *node = dtk_type_node(type);
	if (!node)
		return FALSE;
	return !(node->flags & G_TYPE_FLAG_VALUE_ABSTRACT);
}

gboolean g_type_check_instance_is_a(GTypeInstance *instance, GType iface_type)
{
	if (!instance || !instance->g_class)
		return FALSE;
	return g_type_is_a(instance->g_class->g_type, iface_type);
}

gboolean g_type_check_instance_is_fundamentally_a(GTypeInstance *instance,
						  GType fundamental_type)
{
	if (!instance || !instance->g_class)
		return FALSE;
	return g_type_fundamental(instance->g_class->g_type) == fundamental_type;
}

GTypeInstance *g_type_check_instance_cast(GTypeInstance *instance, GType iface_type)
{
	if (!instance)
		return NULL;
	GType t = G_TYPE_FROM_INSTANCE(instance);
	if (t != iface_type && !g_type_is_a(t, iface_type))
		g_warning("invalid cast from '%s' to '%s'", g_type_name(t) ? g_type_name(t) : "?",
			  g_type_name(iface_type) ? g_type_name(iface_type) : "?");
	return instance;
}

gboolean g_type_check_class_is_a(GTypeClass *g_class, GType is_a_type)
{
	return g_class && g_type_is_a(g_class->g_type, is_a_type);
}

GTypeClass *g_type_check_class_cast(GTypeClass *g_class, GType is_a_type)
{
	if (!g_class)
		return NULL;
	if (g_class->g_type != is_a_type && !g_type_is_a(g_class->g_type, is_a_type))
		g_warning("invalid class cast from '%s' to '%s'",
			  g_type_name(g_class->g_type) ? g_type_name(g_class->g_type) : "?",
			  g_type_name(is_a_type) ? g_type_name(is_a_type) : "?");
	return g_class;
}

gboolean g_type_check_value(const GValue *value)
{
	return value && value->g_type != 0;
}

gboolean g_type_check_value_holds(const GValue *value, GType type)
{
	if (!value || !value->g_type || !type)
		return FALSE;
	if (value->g_type == type)
		return TRUE;
	return g_type_is_a(value->g_type, type);
}

void g_type_query(GType type, GTypeQuery *query)
{
	if (!query)
		return;
	memset(query, 0, sizeof(*query));
	/* Upstream GLib 2.90 only reports class/instance sizes for classed
	 * types; non-classed (scalar/boxed/pointer/interface) queries leave
	 * the query untouched apart from type being cleared. */
	if (!type || !G_TYPE_IS_CLASSED(type))
		return;
	DTKTypeNode *node = dtk_type_node(type);
	if (!node || node->magic != DTK_TYPE_MAGIC)
		return;
	query->type = type;
	query->type_name = node->name;
	query->class_size = node->class_size;
	query->instance_size = node->instance_size;
}


/* ------------------------------------------------------------------ */
/* Interfaces                                                          */
/* ------------------------------------------------------------------ */

void g_type_add_interface_static(GType instance_type, GType interface_type,
				 const GInterfaceInfo *info)
{
	if (!info)
		return;
	dtk_type_lock();
	DTKTypeNode *node = dtk_type_node(instance_type);
	DTKTypeNode *inode = dtk_type_node(interface_type);
	if (!node || !inode || node->fundamental != G_TYPE_OBJECT ||
	    inode->fundamental != G_TYPE_INTERFACE) {
		g_warning("g_type_add_interface_static: invalid types %zu/%zu",
			  (gsize)instance_type, (gsize)interface_type);
		dtk_type_unlock();
		return;
	}
	DTKInterfaceInfo *ii = g_malloc0(sizeof(*ii));
	ii->iface_type = interface_type;
	ii->init = info->interface_init;
	ii->finalize = info->interface_finalize;
	ii->data = info->interface_data;
	DTKInterfaceInfo **pp = &node->interfaces;
	while (*pp)
		pp = &(*pp)->next;
	*pp = ii;
	if (node->class_ptr)
		dtk_apply_interface_locked(node, ii, node->class_ptr);
	dtk_type_unlock();
}

void g_type_add_interface_dynamic(GType instance_type, GType interface_type, GTypePlugin *plugin)
{
	if (!plugin) {
		g_warning("g_type_add_interface_dynamic: plugin is NULL");
		return;
	}
	GInterfaceInfo info;
	memset(&info, 0, sizeof(info));
	g_type_plugin_complete_interface_info(plugin, instance_type, interface_type, &info);
	g_type_add_interface_static(instance_type, interface_type, &info);
	dtk_interface_set_plugin(instance_type, interface_type, plugin);
}

void g_type_interface_add_prerequisite(GType interface_type, GType prerequisite_type)
{
	dtk_type_lock();
	DTKTypeNode *node = dtk_type_node(interface_type);
	if (!node || node->fundamental != G_TYPE_INTERFACE || prerequisite_type == 0 ||
	    prerequisite_type == G_TYPE_INVALID) {
		dtk_type_unlock();
		return;
	}
	/* Avoid duplicate prerequisites. */
	for (DTKPrereq *p = node->prereqs; p; p = p->next) {
		if (p->type == prerequisite_type) {
			dtk_type_unlock();
			return;
		}
	}
	DTKPrereq *pr = g_malloc0(sizeof(*pr));
	pr->type = prerequisite_type;
	DTKPrereq **pp = &node->prereqs;
	while (*pp)
		pp = &(*pp)->next;
	*pp = pr;
	dtk_type_unlock();
}

GType *g_type_interface_prerequisites(GType interface_type, guint *n_prerequisites)
{
	dtk_type_lock();
	DTKTypeNode *node = dtk_type_node(interface_type);
	guint count = 0;
	if (node && node->fundamental == G_TYPE_INTERFACE)
		for (DTKPrereq *p = node->prereqs; p; p = p->next)
			count++;
	GType *out = count ? g_new(GType, count) : NULL;
	guint i = 0;
	if (node && node->fundamental == G_TYPE_INTERFACE)
		for (DTKPrereq *p = node->prereqs; p; p = p->next)
			out[i++] = p->type;
	dtk_type_unlock();
	if (n_prerequisites)
		*n_prerequisites = count;
	return out;
}

gpointer g_type_interface_peek(gpointer instance_class, GType iface_type)
{
	if (!instance_class || !iface_type)
		return NULL;
	GType class_type = ((GTypeClass *)instance_class)->g_type;
	DTKTypeNode *node = dtk_type_node(class_type);
	dtk_type_lock();
	DTKClassIface *ci = dtk_class_iface_find(node, iface_type);
	gpointer result = ci ? ci->vtable : NULL;
	dtk_type_unlock();
	return result;
}

gpointer g_type_interface_peek_parent(gpointer g_iface)
{
	if (!g_iface)
		return NULL;
	GTypeInterface *iface = g_iface;
	GType owner = iface->g_instance_type;
	if (!owner)
		return NULL;
	GType parent = g_type_parent(owner);
	if (!parent)
		return NULL;
	dtk_type_lock();
	gpointer pclass = dtk_class_ensure_locked(parent);
	DTKTypeNode *pnode = dtk_type_node(parent);
	DTKClassIface *pci = dtk_class_iface_find(pnode, iface->g_type);
	gpointer result = pci ? pci->vtable : NULL;
	dtk_type_unlock();
	(void)pclass;
	return result;
}

gpointer g_type_default_interface_ref(GType g_type)
{
	dtk_type_lock();
	DTKTypeNode *node = dtk_type_node(g_type);
	if (!node || node->fundamental != G_TYPE_INTERFACE) {
		dtk_type_unlock();
		return NULL;
	}
	gpointer iface = dtk_class_ensure_locked(g_type);
	dtk_type_unlock();
	return iface;
}

gpointer g_type_default_interface_peek(GType g_type)
{
	DTKTypeNode *node = dtk_type_node(g_type);
	if (!node || node->fundamental != G_TYPE_INTERFACE)
		return NULL;
	return node->class_ptr;
}

void g_type_default_interface_unref(gpointer g_iface)
{
	(void)g_iface;
}

gpointer g_type_class_get(GType type)
{
	return g_type_class_ref(type);
}

GType *g_type_interfaces(GType type, guint *n_interfaces)
{
	dtk_type_lock();
	GPtrArray *list = g_ptr_array_new();
	if (G_TYPE_IS_DERIVED(type)) {
		for (GType t = type; t && G_TYPE_IS_DERIVED(t); t = g_type_parent(t)) {
			DTKTypeNode *node = dtk_type_node(t);
			if (!node)
				break;
			for (DTKInterfaceInfo *ii = node->interfaces; ii; ii = ii->next) {
				gboolean found = FALSE;
				for (guint i = 0; i < list->len; i++)
					if ((GType)(guintptr)list->pdata[i] == ii->iface_type)
						found = TRUE;
				if (!found)
					g_ptr_array_add(list, (gpointer)(guintptr)ii->iface_type);
			}
		}
	}
	guint count = list->len;
	GType *out = count ? g_new(GType, count) : NULL;
	for (guint i = 0; i < count; i++)
		out[i] = (GType)(guintptr)list->pdata[i];
	g_ptr_array_free(list, TRUE);
	dtk_type_unlock();
	if (n_interfaces)
		*n_interfaces = count;
	return out;
}

GType *g_type_children(GType type, guint *n_children)
{
	dtk_type_lock();
	guint count = 0;
	for (guint i = 0; i < dtk_n_derived; i++)
		if (dtk_derived_nodes[i]->parent == type)
			count++;
	GType *out = count ? g_new(GType, count) : NULL;
	guint idx = 0;
	for (guint i = 0; i < dtk_n_derived; i++)
		if (dtk_derived_nodes[i]->parent == type)
			out[idx++] = dtk_derived_nodes[i]->type;
	dtk_type_unlock();
	if (n_children)
		*n_children = count;
	return out;
}
