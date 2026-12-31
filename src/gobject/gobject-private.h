/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* Internal DTK GObject type/object helpers shared between translation units. */
#ifndef DTK_GOBJECT_PRIVATE_H
#define DTK_GOBJECT_PRIVATE_H

#include <glib-object.h>
#include <pthread.h>

#define DTK_TYPE_MAGIC 0x47545950u /* 'GTYP' */
#define DTK_TYPE_FLAG_MASK (G_TYPE_FLAG_CLASSED | G_TYPE_FLAG_INSTANTIATABLE | \
			    G_TYPE_FLAG_DERIVABLE | G_TYPE_FLAG_DEEP_DERIVABLE | \
			    G_TYPE_FLAG_ABSTRACT | G_TYPE_FLAG_VALUE_ABSTRACT | \
			    G_TYPE_FLAG_FINAL)

typedef struct DTKProperty {
	guint id;
	GParamSpec *pspec;
	struct DTKProperty *next;
} DTKProperty;

typedef struct DTKInterfaceInfo {
	GType iface_type;
	GInterfaceInitFunc init;
	GInterfaceFinalizeFunc finalize;
	gpointer data;
	GTypePlugin *plugin;
	struct DTKInterfaceInfo *next;
} DTKInterfaceInfo;

typedef struct DTKTypeQData {
	GQuark quark;
	gpointer data;
	struct DTKTypeQData *next;
} DTKTypeQData;

typedef struct DTKClassIface {
	GType iface_type;
	gpointer vtable;
	struct DTKClassIface *next;
} DTKClassIface;

typedef struct DTKPrereq {
	GType type;
	struct DTKPrereq *next;
} DTKPrereq;

typedef struct DTKTypeNode {
	guint32 magic;
	const gchar *name;
	GType type;
	GType parent;
	GType fundamental;
	guint instance_size;
	guint class_size;
	guint private_size;
	guint private_total;
	guint legacy_private_size;
	gint private_offset;
	guint flags;
	GClassInitFunc class_init;
	GInstanceInitFunc instance_init;
	gpointer class_ptr;
	gpointer class_data;
	gint class_ref_count;
	/* boxed copy/free for G_TYPE_BOXED derivatives */
	GBoxedCopyFunc boxed_copy;
	GBoxedFreeFunc boxed_free;
	const GTypeValueTable *value_table;
	GTypePlugin *plugin;
	DTKTypeQData *qdata;
	DTKProperty *properties;
	DTKInterfaceInfo *interfaces;
	DTKClassIface *class_ifaces;
	DTKPrereq *prereqs;
	struct DTKTypeNode *hash_next;
} DTKTypeNode;

G_GNUC_INTERNAL DTKTypeNode *dtk_type_node(GType type);
G_GNUC_INTERNAL void dtk_type_lock(void);
G_GNUC_INTERNAL void dtk_type_unlock(void);
G_GNUC_INTERNAL guint dtk_type_total_private(GType type);
G_GNUC_INTERNAL void dtk_type_set_plugin(GType type, GTypePlugin *plugin);
G_GNUC_INTERNAL void dtk_interface_set_plugin(GType instance_type, GType interface_type,
					      GTypePlugin *plugin);

/* Implemented in gobject.c, called from gtype.c. */
G_GNUC_INTERNAL void dtk_gobject_class_init_base(GObjectClass *klass);
G_GNUC_INTERNAL void dtk_gobject_instance_init_base(GObject *object);

/* Implemented in gobject.c, called from gtype.c on object finalization. */
G_GNUC_INTERNAL void dtk_gobject_clear_weak_refs(GObject *object);

/* Implemented in gsignal.c. */
G_GNUC_INTERNAL void dtk_signal_handlers_destroy(gpointer instance);
G_GNUC_INTERNAL void dtk_signal_ensure_builtin_notify(void);
G_GNUC_INTERNAL void dtk_signal_attach_closure(gulong id, gpointer instance, GClosure *closure);

#endif
