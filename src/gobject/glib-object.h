/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK GObject — minimal GType/GObject/GValue/GSignal implementation.
 *
 * Source-compatible with the commonly used subset of GLib's GObject API.
 * The type ids, fundamental type numbering and GObject layout intentionally
 * follow upstream conventions, while class/instance internals are compact.
 */
#ifndef __DTK_GLOBJECT_H__
#define __DTK_GLOBJECT_H__

#include <glib.h>

G_BEGIN_DECLS

#define GOBJECT_AVAILABLE_IN_ALL
#define GOBJECT_AVAILABLE_IN_2_0
#define GOBJECT_AVAILABLE_IN_2_44
#define GOBJECT_AVAILABLE_IN_2_54
#define GOBJECT_AVAILABLE_IN_2_70
#define GOBJECT_AVAILABLE_IN_2_74
#define GOBJECT_AVAILABLE_IN_2_80
#define GOBJECT_DEPRECATED_IN_2_0
#define GOBJECT_DEPRECATED_IN_2_36
#define GOBJECT_DEPRECATED_IN_2_54_FOR(f)
#define GOBJECT_DEPRECATED_IN_2_58_FOR(f)
#define GOBJECT_DEPRECATED_IN_2_62_FOR(f)
#define GOBJECT_DEPRECATED_IN_2_68_FOR(f)
#define GOBJECT_DEPRECATED_IN_2_70_FOR(f)
#define GOBJECT_DEPRECATED_TYPE_IN_2_36
#define GOBJECT_DEPRECATED_TYPE_IN_2_54
#define GOBJECT_DEPRECATED_MACRO_IN_2_58_FOR(f)
#define GOBJECT_AVAILABLE_MACRO_IN_2_70
#define GOBJECT_AVAILABLE_ENUMERATOR_IN_2_74
#define GOBJECT_AVAILABLE_MACRO_IN_2_80
#define G_GNUC_FLAG_ENUM
/**
 * G_PARAM_STATIC_STRINGS:
 *
 * Combines flags indicating static name, nick and blurb strings.
 */
#define G_PARAM_STATIC_STRINGS (G_PARAM_STATIC_NAME | G_PARAM_STATIC_NICK | G_PARAM_STATIC_BLURB)

/**
 * SECTION:glib-object
 * @title: GObject
 * @short_description: GType, GObject, GValue, GParamSpec and signals
 *
 * DTK implements a compact, source-compatible subset of GObject 2.90: runtime type registration, interfaces, boxed types, GValue, properties and GParamSpec, reference-counted GObject instances with floating references, weak references, qdata, property bindings and signals with up to 32 typed parameters, generic return-value marshalling, class closures and accumulators. Type IDs and fundamental type numbering follow upstream conventions. Not implemented: dynamic type modules, signal emission hooks, closure APIs, property overrides and closure-based bindings.
 */
/**
 * SECTION:gobject-types
 * @title: Type System
 * @short_description: GType registration and runtime type information
 *
 * The GType system provides runtime type registration, class and interface vtables, casting helpers and type-checking macros. Type IDs and fundamental type numbering follow upstream GLib conventions; classes and vtables are cached for process lifetime.
 */
/* --- GType identifiers --- */
/**
 * GType:
 *
 * An opaque numeric identifier for a registered runtime type.
 */
typedef gsize GType;

/**
 * G_TYPE_FUNDAMENTAL_SHIFT:
 *
 * Bit shift used to encode fundamental type IDs.
 */
#define G_TYPE_FUNDAMENTAL_SHIFT 2
/**
 * G_TYPE_MAKE_FUNDAMENTAL:
 * @x: the value.
 *
 * Constructs a fundamental #GType from index @x.
 */
#define G_TYPE_MAKE_FUNDAMENTAL(x) ((GType)((x) << G_TYPE_FUNDAMENTAL_SHIFT))
#define G_TYPE_FUNDAMENTAL_MAX (255 << G_TYPE_FUNDAMENTAL_SHIFT)
#define G_TYPE_RESERVED_GLIB_FIRST 22
#define G_TYPE_RESERVED_GLIB_LAST 31
#define G_TYPE_RESERVED_BSE_FIRST 32
#define G_TYPE_RESERVED_BSE_LAST 48
#define G_TYPE_RESERVED_USER_FIRST 49
/**
 * G_TYPE_FLAG_RESERVED_ID_BIT:
 *
 * A bit in a type number that is reserved for internal flags.
 */
#define G_TYPE_FLAG_RESERVED_ID_BIT ((GType)(1 << 0))
/**
 * GTYPE_TO_POINTER:
 * @t: a #GType.
 *
 * Converts a #GType to a pointer-sized value.
 *
 * Returns: the pointer representation of @t.
 */
#define GTYPE_TO_POINTER(t) ((gpointer)(guintptr)(t))
/**
 * GPOINTER_TO_TYPE:
 * @p: a pointer-sized value.
 *
 * Converts a pointer-sized value to a #GType.
 *
 * Returns: the #GType encoded in @p.
 */
#define GPOINTER_TO_TYPE(p) ((GType)(guintptr)(p))

/**
 * G_TYPE_INVALID:
 *
 * An invalid #GType value.
 */
#define G_TYPE_INVALID G_TYPE_MAKE_FUNDAMENTAL(0)
/**
 * G_TYPE_NONE:
 *
 * The fundamental #GType for no value.
 */
#define G_TYPE_NONE G_TYPE_MAKE_FUNDAMENTAL(1)
/**
 * G_TYPE_INTERFACE:
 *
 * The fundamental #GType for interfaces.
 */
#define G_TYPE_INTERFACE G_TYPE_MAKE_FUNDAMENTAL(2)
/**
 * G_TYPE_CHAR:
 *
 * The fundamental #GType for #gchar values.
 */
#define G_TYPE_CHAR G_TYPE_MAKE_FUNDAMENTAL(3)
/**
 * G_TYPE_UCHAR:
 *
 * The fundamental #GType for #guchar values.
 */
#define G_TYPE_UCHAR G_TYPE_MAKE_FUNDAMENTAL(4)
/**
 * G_TYPE_BOOLEAN:
 *
 * The fundamental #GType for #gboolean values.
 */
#define G_TYPE_BOOLEAN G_TYPE_MAKE_FUNDAMENTAL(5)
/**
 * G_TYPE_INT:
 *
 * The fundamental #GType for #gint values.
 */
#define G_TYPE_INT G_TYPE_MAKE_FUNDAMENTAL(6)
/**
 * G_TYPE_UINT:
 *
 * The fundamental #GType for #guint values.
 */
#define G_TYPE_UINT G_TYPE_MAKE_FUNDAMENTAL(7)
/**
 * G_TYPE_LONG:
 *
 * The fundamental #GType for #glong values.
 */
#define G_TYPE_LONG G_TYPE_MAKE_FUNDAMENTAL(8)
/**
 * G_TYPE_ULONG:
 *
 * The fundamental #GType for #gulong values.
 */
#define G_TYPE_ULONG G_TYPE_MAKE_FUNDAMENTAL(9)
/**
 * G_TYPE_INT64:
 *
 * The fundamental #GType for #gint64 values.
 */
#define G_TYPE_INT64 G_TYPE_MAKE_FUNDAMENTAL(10)
/**
 * G_TYPE_UINT64:
 *
 * The fundamental #GType for #guint64 values.
 */
#define G_TYPE_UINT64 G_TYPE_MAKE_FUNDAMENTAL(11)
/**
 * G_TYPE_ENUM:
 *
 * The fundamental #GType for enumeration values.
 */
#define G_TYPE_ENUM G_TYPE_MAKE_FUNDAMENTAL(12)
/**
 * G_TYPE_IS_ENUM:
 * @type: a #GType.
 *
 * Checks whether @type is an enum type.
 */
#define G_TYPE_IS_ENUM(type) (G_TYPE_FUNDAMENTAL(type) == G_TYPE_ENUM)
/**
 * G_TYPE_FLAGS:
 *
 * The fundamental #GType for flag values.
 */
#define G_TYPE_FLAGS G_TYPE_MAKE_FUNDAMENTAL(13)
/**
 * G_TYPE_IS_FLAGS:
 * @type: a #GType.
 *
 * Checks whether @type is a flags type.
 */
#define G_TYPE_IS_FLAGS(type) (G_TYPE_FUNDAMENTAL(type) == G_TYPE_FLAGS)
/**
 * G_TYPE_FLOAT:
 *
 * The fundamental #GType for #gfloat values.
 */
#define G_TYPE_FLOAT G_TYPE_MAKE_FUNDAMENTAL(14)
/**
 * G_TYPE_DOUBLE:
 *
 * The fundamental #GType for #gdouble values.
 */
#define G_TYPE_DOUBLE G_TYPE_MAKE_FUNDAMENTAL(15)
/**
 * G_TYPE_STRING:
 *
 * The fundamental #GType for strings.
 */
#define G_TYPE_STRING G_TYPE_MAKE_FUNDAMENTAL(16)
/**
 * G_TYPE_POINTER:
 *
 * The fundamental #GType for pointers.
 */
#define G_TYPE_POINTER G_TYPE_MAKE_FUNDAMENTAL(17)
/**
 * G_TYPE_BOXED:
 *
 * The fundamental #GType for boxed values.
 */
#define G_TYPE_BOXED G_TYPE_MAKE_FUNDAMENTAL(18)
/**
 * G_TYPE_IS_BOXED:
 * @type: a #GType.
 *
 * Checks whether @type is a boxed type.
 */
#define G_TYPE_IS_BOXED(type) (G_TYPE_FUNDAMENTAL(type) == G_TYPE_BOXED)
/**
 * G_TYPE_PARAM:
 *
 * The fundamental #GType for parameter specifications.
 */
#define G_TYPE_PARAM G_TYPE_MAKE_FUNDAMENTAL(19)
/**
 * G_TYPE_OBJECT:
 *
 * The fundamental #GType for objects.
 */
#define G_TYPE_OBJECT G_TYPE_MAKE_FUNDAMENTAL(20)
/**
 * G_TYPE_VARIANT:
 *
 * The fundamental #GType for variants.
 */
#define G_TYPE_VARIANT G_TYPE_MAKE_FUNDAMENTAL(21)
/**
 * G_TYPE_GTYPE:
 *
 * The #GType for #GType values. Like upstream GLib this is a registered
 * pointer-derived type named "GType", not a fundamental type.
 */
#define G_TYPE_GTYPE (g_gtype_get_type())
/**
 * g_gtype_get_type:
 *
 * Returns the #GType used to hold #GType values in #GValue.
 *
 * Returns: the #GType for #GType values.
 */
_GLIB_EXTERN GType g_gtype_get_type(void);

/**
 * G_TYPE_IS_FUNDAMENTAL:
 * @type: a #GType.
 *
 * Checks whether @type is a fundamental type.
 */
#define G_TYPE_IS_FUNDAMENTAL(type) ((type) <= G_TYPE_FUNDAMENTAL_MAX)
/**
 * G_TYPE_IS_DERIVED:
 * @type: a #GType.
 *
 * Checks whether @type is a derived type.
 */
#define G_TYPE_IS_DERIVED(type) ((type) > G_TYPE_FUNDAMENTAL_MAX)
/**
 * G_TYPE_IS_INTERFACE:
 * @type: a #GType.
 *
 * Checks whether @type is an interface.
 */
#define G_TYPE_IS_INTERFACE(type) (G_TYPE_FUNDAMENTAL(type) == G_TYPE_INTERFACE)
/**
 * G_TYPE_FUNDAMENTAL:
 * @type: a #GType.
 *
 * Returns the fundamental #GType of @type.
 */
#define G_TYPE_FUNDAMENTAL(type) (g_type_fundamental(type))
/**
 * G_TYPE_IS_CLASSED:
 * @type: a #GType.
 *
 * Checks whether @type is a classed type.
 */
#define G_TYPE_IS_CLASSED(type) (g_type_test_flags((type), G_TYPE_FLAG_CLASSED))
/**
 * G_TYPE_IS_INSTANTIATABLE:
 * @type: a #GType.
 *
 * Checks whether @type is instantiable.
 */
#define G_TYPE_IS_INSTANTIATABLE(type) (g_type_test_flags((type), G_TYPE_FLAG_INSTANTIATABLE))
/**
 * G_TYPE_IS_DERIVABLE:
 * @type: a #GType.
 *
 * Checks whether @type can be subclassed.
 */
#define G_TYPE_IS_DERIVABLE(type) (g_type_test_flags((type), G_TYPE_FLAG_DERIVABLE))
/**
 * G_TYPE_IS_DEEP_DERIVABLE:
 * @type: a #GType.
 *
 * Checks whether @type supports deep derivation.
 */
#define G_TYPE_IS_DEEP_DERIVABLE(type) (g_type_test_flags((type), G_TYPE_FLAG_DEEP_DERIVABLE))
/**
 * G_TYPE_IS_ABSTRACT:
 * @type: a #GType.
 *
 * Checks whether @type is abstract.
 */
#define G_TYPE_IS_ABSTRACT(type) (g_type_test_flags((type), G_TYPE_FLAG_ABSTRACT))
/**
 * G_TYPE_IS_VALUE_ABSTRACT:
 * @type: a #GType.
 *
 * Checks whether @type is abstract as a value type.
 */
#define G_TYPE_IS_VALUE_ABSTRACT(type) (g_type_test_flags((type), G_TYPE_FLAG_VALUE_ABSTRACT))
/**
 * G_TYPE_IS_VALUE_TYPE:
 * @type: a #GType.
 *
 * Checks whether @type can be used as a #GValue type.
 */
#define G_TYPE_IS_VALUE_TYPE(type) (g_type_check_is_value_type((type)))
#define G_TYPE_IS_OBJECT(type) (G_TYPE_FUNDAMENTAL(type) == G_TYPE_OBJECT)
#define G_TYPE_IS_PARAM(type) (G_TYPE_FUNDAMENTAL(type) == G_TYPE_PARAM)
/**
 * G_TYPE_IS_FINAL:
 * @type: a #GType.
 *
 * Checks whether @type is final.
 */
#define G_TYPE_IS_FINAL(type) (g_type_test_flags((type), G_TYPE_FLAG_FINAL))

/**
 * GTypeCValue:
 * @v_long: a long value
 * @v_int: an int value
 * @v_pointer: a pointer value
 *
 * The #GTypeCValue union holds one C value passed to a #GTypeValueTable.
 */
typedef union _GTypeCValue {
	glong v_long;
	gint v_int;
	gint64 v_int64;
	gdouble v_double;
	gpointer v_pointer;
} GTypeCValue;

/**
 * GTypePlugin:
 *
 * A plugin interface for dynamic types (not implemented in DTK).
 */
typedef struct _GTypePlugin GTypePlugin;
typedef struct _GTypePluginClass GTypePluginClass;
typedef struct _GTypeInterface GTypeInterface;
typedef struct _GTypeClass GTypeClass;
typedef struct _GTypeInterface GTypeInterface;
typedef struct _GTypeInstance GTypeInstance;
typedef struct _GTypeInfo GTypeInfo;
typedef struct _GTypeFundamentalInfo GTypeFundamentalInfo;
typedef struct _GInterfaceInfo GInterfaceInfo;
/**
 * GTypeValueTable:
 *
 * A table of functions for handling values of a fundamental type.
 */
typedef struct _GTypeValueTable GTypeValueTable;
typedef struct _GTypeQuery GTypeQuery;
typedef struct _GParamSpec GParamSpec;
/**
 * GTypeFundamentalFlags:
 *
 * A bitmask of fundamental type flags.
 */
typedef guint GTypeFundamentalFlags;
/**
 * GBoxedCopyFunc:
 * @boxed: the boxed value.
 *
 * Specifies the type of a copy function for a boxed type.
 *
 * Returns: the callback result.
 */
typedef gpointer (*GBoxedCopyFunc)(gpointer boxed);
/**
 * GBoxedFreeFunc:
 * @boxed: the boxed value.
 *
 * Specifies the type of a free function for a boxed type.
 */
typedef void (*GBoxedFreeFunc)(gpointer boxed);

/**
 * GBaseInitFunc:
 * @g_class: the class structure.
 *
 * Specifies the type of a base initialization function for a class.
 */
typedef void (*GBaseInitFunc)(gpointer g_class);
/**
 * GBaseFinalizeFunc:
 * @g_class: the class structure.
 *
 * Specifies the type of a base finalization function for a class.
 */
typedef void (*GBaseFinalizeFunc)(gpointer g_class);
/**
 * GClassInitFunc:
 * @g_class: the class structure.
 * @class_data: user data passed at registration.
 *
 * Specifies the type of a class initialization function.
 */
typedef void (*GClassInitFunc)(gpointer g_class, gpointer class_data);
/**
 * GClassFinalizeFunc:
 * @g_class: the class structure.
 * @class_data: user data passed at registration.
 *
 * Specifies the type of a class finalization function.
 */
typedef void (*GClassFinalizeFunc)(gpointer g_class, gpointer class_data);
/**
 * GInstanceInitFunc:
 * @instance: the instance.
 * @g_class: the class structure.
 *
 * Specifies the type of an instance initialization function.
 */
typedef void (*GInstanceInitFunc)(GTypeInstance *instance, gpointer g_class);
/**
 * GInterfaceInitFunc:
 * @g_iface: the interface structure.
 * @iface_data: user data passed at interface registration.
 *
 * Specifies the type of an interface initialization function.
 */
typedef void (*GInterfaceInitFunc)(gpointer g_iface, gpointer iface_data);
/**
 * GInterfaceFinalizeFunc:
 * @g_iface: the interface structure.
 * @iface_data: user data passed at interface registration.
 *
 * Specifies the type of an interface finalization function.
 */
typedef void (*GInterfaceFinalizeFunc)(gpointer g_iface, gpointer iface_data);

/**
 * GTypeClass:
 * @g_type: the #GType identifier
 *
 * The #GTypeClass structure is the base class structure for all types.
 */
struct _GTypeClass {
	GType g_type;
};

/**
 * GTypeInstance:
 * @g_class: pointer to the instance class structure
 *
 * The #GTypeInstance structure is the base of all instantiable objects.
 */
struct _GTypeInstance {
	GTypeClass *g_class;
};

/**
 * GTypeInterface:
 * @g_type: the #GType identifier
 * @g_instance_type: the instance #GType this interface belongs to
 *
 * The #GTypeInterface structure is the base of all interface vtables.
 */
struct _GTypeInterface {
	GType g_type;
	GType g_instance_type;
};
/**
 * G_TYPE_FROM_INTERFACE:
 * @g_iface: an interface vtable.
 *
 * Returns the #GType of a #GTypeInterface.
 */
#define G_TYPE_FROM_INTERFACE(g_iface) (((GTypeInterface *)(g_iface))->g_type)

/**
 * GTypeInfo:
 * @class_size: the size of the class structure in bytes
 * @base_init: base initialization function
 * @base_finalize: base finalization function
 * @class_init: class initialization function
 * @class_finalize: class finalization function
 * @class_data: user data passed to class initialization
 * @instance_size: the size of the instance structure in bytes
 * @n_preallocs: unused preallocation hint kept for compatibility
 * @instance_init: instance initialization function
 * @value_table: the #GTypeValueTable for the type
 *
 * The #GTypeInfo structure describes a static type registration.
 */
struct _GTypeInfo {
	guint16 class_size;
	GBaseInitFunc base_init;
	GBaseFinalizeFunc base_finalize;
	GClassInitFunc class_init;
	GClassFinalizeFunc class_finalize;
	gconstpointer class_data;
	guint16 instance_size;
	guint16 n_preallocs;
	GInstanceInitFunc instance_init;
	const GTypeValueTable *value_table;
};

/**
 * GTypeFundamentalInfo:
 * @type_flags: a bitmask of #GTypeFundamentalFlags
 *
 * The #GTypeFundamentalInfo structure describes flags of a fundamental type.
 */
struct _GTypeFundamentalInfo {
	GTypeFundamentalFlags type_flags;
};

/**
 * GInterfaceInfo:
 * @interface_init: interface initialization function
 * @interface_finalize: interface finalization function
 * @interface_data: user data passed to interface initialization
 *
 * The #GInterfaceInfo structure describes an interface implementation.
 */
struct _GInterfaceInfo {
	GInterfaceInitFunc interface_init;
	GInterfaceFinalizeFunc interface_finalize;
	gpointer interface_data;
};
typedef void (*GTypePluginUse)(GTypePlugin *plugin);
typedef void (*GTypePluginUnuse)(GTypePlugin *plugin);
typedef void (*GTypePluginCompleteTypeInfo)(GTypePlugin *plugin, GType g_type,
					    GTypeInfo *info, GTypeValueTable *value_table);
typedef void (*GTypePluginCompleteInterfaceInfo)(GTypePlugin *plugin,
						 GType instance_type, GType interface_type,
						 GInterfaceInfo *info);
struct _GTypePluginClass {
	GTypeInterface base_iface;
	GTypePluginUse use_plugin;
	GTypePluginUnuse unuse_plugin;
	GTypePluginCompleteTypeInfo complete_type_info;
	GTypePluginCompleteInterfaceInfo complete_interface_info;
};

/**
 * GTypeQuery:
 * @type: the #GType
 * @type_name: the type name
 * @class_size: the size of the class structure in bytes
 * @instance_size: the size of the instance structure in bytes
 *
 * The #GTypeQuery structure receives information about a registered type.
 */
struct _GTypeQuery {
	GType type;
	const gchar *type_name;
	guint class_size;
	guint instance_size;
};

/**
 * GEnumValue:
 * @value: the enum value
 * @value_name: the name of the value
 * @value_nick: the nickname of the value
 *
 * A structure which contains a single enum value and its name and nick.
 */
typedef struct _GEnumClass GEnumClass;
typedef struct _GFlagsClass GFlagsClass;
typedef struct _GEnumValue GEnumValue;
typedef struct _GFlagsValue GFlagsValue;
struct _GEnumValue {
	gint value;
	const gchar *value_name;
	const gchar *value_nick;
};
struct _GFlagsValue {
	guint value;
	const gchar *value_name;
	const gchar *value_nick;
};
struct _GEnumClass {
	GTypeClass g_type_class;
	gint minimum;
	gint maximum;
	guint n_values;
	GEnumValue *values;
};
struct _GFlagsClass {
	GTypeClass g_type_class;
	guint mask;
	guint n_values;
	GFlagsValue *values;
};
_GLIB_EXTERN GType g_enum_register_static(const gchar *name,
					  const GEnumValue *const_static_values);
_GLIB_EXTERN GType g_flags_register_static(const gchar *name,
					   const GFlagsValue *const_static_values);
_GLIB_EXTERN GEnumValue *g_enum_get_value(GEnumClass *enum_class, gint value);
_GLIB_EXTERN GEnumValue *g_enum_get_value_by_name(GEnumClass *enum_class, const gchar *name);
_GLIB_EXTERN GEnumValue *g_enum_get_value_by_nick(GEnumClass *enum_class, const gchar *nick);
_GLIB_EXTERN GFlagsValue *g_flags_get_first_value(GFlagsClass *flags_class, guint value);
_GLIB_EXTERN GFlagsValue *g_flags_get_value_by_name(GFlagsClass *flags_class, const gchar *name);
_GLIB_EXTERN GFlagsValue *g_flags_get_value_by_nick(GFlagsClass *flags_class, const gchar *nick);
_GLIB_EXTERN const gchar *g_type_name_from_instance(GTypeInstance *instance);
_GLIB_EXTERN const gchar *g_type_name_from_class(GTypeClass *g_class);
#define G_ENUM_CLASS(class) ((GEnumClass *)(class))
#define G_ENUM_CLASS_TYPE(c) (G_TYPE_FROM_CLASS(c))
#define G_ENUM_CLASS_TYPE_NAME(c) (g_type_name(G_ENUM_CLASS_TYPE(c)))
#define G_FLAGS_CLASS_TYPE(c) (G_TYPE_FROM_CLASS(c))
#define G_FLAGS_CLASS_TYPE_NAME(c) (g_type_name(G_FLAGS_CLASS_TYPE(c)))
#define G_FLAGS_CLASS(class) ((GFlagsClass *)(class))

/* GLib boxed types (GObject-owned GType accessors). */
_GLIB_EXTERN GType g_uri_get_type(void);
_GLIB_EXTERN GType g_bytes_get_type(void);
_GLIB_EXTERN GType g_error_get_type(void);
_GLIB_EXTERN GType g_hash_table_get_type(void);
_GLIB_EXTERN GType g_strv_get_type(void);
_GLIB_EXTERN GType g_date_time_get_type(void);
#define G_TYPE_URI (g_uri_get_type())
#define G_TYPE_BYTES (g_bytes_get_type())
#define G_TYPE_ERROR (g_error_get_type())
#define G_TYPE_HASH_TABLE (g_hash_table_get_type())
#define G_TYPE_STRV (g_strv_get_type())
/**
 * G_TYPE_VALUE:
 *
 * The #GType for #GValue boxed values.
 */
#define G_TYPE_VALUE (g_value_get_type())
#define G_TYPE_DATE_TIME (g_date_time_get_type())

/**
 * GTypeFlags:
 * @G_TYPE_FLAG_CLASSED: The type has a class structure.
 * @G_TYPE_FLAG_INSTANTIATABLE: The type can be instantiated.
 * @G_TYPE_FLAG_DERIVABLE: The type can be subclassed.
 * @G_TYPE_FLAG_DEEP_DERIVABLE: The type can be subclassed deeply.
 * @G_TYPE_FLAG_NONE: No flags are set.
 * @G_TYPE_FLAG_ABSTRACT: The type is abstract.
 * @G_TYPE_FLAG_VALUE_ABSTRACT: The type cannot be used directly in a #GValue.
 * @G_TYPE_FLAG_FINAL: The type cannot be subclassed.
 *
 * Flags passed when registering a #GType.
 */
typedef enum {
	G_TYPE_FLAG_CLASSED = (1 << 0),
	G_TYPE_FLAG_INSTANTIATABLE = (1 << 1),
	G_TYPE_FLAG_DERIVABLE = (1 << 2),
	G_TYPE_FLAG_DEEP_DERIVABLE = (1 << 3),
	G_TYPE_FLAG_NONE = 0,
	G_TYPE_FLAG_ABSTRACT = (1 << 4),
	G_TYPE_FLAG_VALUE_ABSTRACT = (1 << 5),
	G_TYPE_FLAG_FINAL = (1 << 6)
} GTypeFlags;

/**
 * GTypeDebugFlags:
 * @G_TYPE_DEBUG_NONE: No type debugging.
 * @G_TYPE_DEBUG_OBJECTS: Debug object creation and destruction.
 * @G_TYPE_DEBUG_SIGNALS: Debug signal registration and emission.
 * @G_TYPE_DEBUG_MASK: Mask of all available debug flags.
 *
 * Debug flags for the type system.
 */
typedef enum {
	G_TYPE_DEBUG_NONE = 0,
	G_TYPE_DEBUG_OBJECTS = 1 << 0,
	G_TYPE_DEBUG_SIGNALS = 1 << 1,
	G_TYPE_DEBUG_MASK = 0x03
} GTypeDebugFlags;

/* Type checking/casting macros (fast paths mirror upstream GLib). */
/**
 * g_type_check_instance_cast:
 * @instance: a #GTypeInstance.
 * @iface_type: the #GType to check for.
 *
 * Checks and casts @instance to @iface_type.
 *
 * Returns: (transfer none): a #GTypeInstance.
 */
_GLIB_EXTERN GTypeInstance *g_type_check_instance_cast(GTypeInstance *instance, GType iface_type);
/**
 * g_type_check_instance_is_a:
 * @instance: a #GTypeInstance.
 * @iface_type: a #GType.
 *
 * Checks whether @instance is of or derived from @iface_type.
 *
 * Returns: `TRUE` if the condition holds, `FALSE` otherwise.
 */
_GLIB_EXTERN gboolean g_type_check_instance_is_a(GTypeInstance *instance, GType iface_type) G_GNUC_PURE;
/**
 * g_type_check_instance_is_fundamentally_a:
 * @instance: a #GTypeInstance.
 * @fundamental_type: a #GType.
 *
 * Checks the fundamental type of @instance.
 *
 * Returns: `TRUE` if the condition holds, `FALSE` otherwise.
 */
_GLIB_EXTERN gboolean g_type_check_instance_is_fundamentally_a(GTypeInstance *instance,
							       GType fundamental_type) G_GNUC_PURE;
/**
 * g_type_check_class_cast:
 * @g_class: a #GTypeClass.
 * @is_a_type: the #GType to check for.
 *
 * Checks and casts @g_class to @is_a_type.
 *
 * Returns: (transfer none): a #GTypeClass.
 */
_GLIB_EXTERN GTypeClass *g_type_check_class_cast(GTypeClass *g_class, GType is_a_type);
/**
 * g_type_check_class_is_a:
 * @g_class: a #GTypeClass.
 * @is_a_type: a #GType.
 *
 * Checks whether @g_class is of or derived from @is_a_type.
 *
 * Returns: `TRUE` if the condition holds, `FALSE` otherwise.
 */
_GLIB_EXTERN gboolean g_type_check_class_is_a(GTypeClass *g_class, GType is_a_type) G_GNUC_PURE;
/**
 * g_type_check_is_value_type:
 * @type: a #GType.
 *
 * Checks whether @type can be stored in a #GValue.
 *
 * Returns: `TRUE` if the condition holds, `FALSE` otherwise.
 */
_GLIB_EXTERN gboolean g_type_check_is_value_type(GType type) G_GNUC_PURE;
/**
 * g_type_test_flags:
 * @type: a #GType.
 * @flags: a set of flags.
 *
 * Tests @type against @flags.
 *
 * Returns: `TRUE` on success, `FALSE` otherwise.
 */
_GLIB_EXTERN gboolean g_type_test_flags(GType type, guint flags) G_GNUC_PURE;

#define _G_TYPE_CIC(ip, gt, ct) ((ct *)g_type_check_instance_cast((GTypeInstance *)(ip), (gt)))
#define _G_TYPE_IGC(ip, gt, ct) ((ct *)((GTypeInstance *)(ip))->g_class)
#define _G_TYPE_CIFT(ip, ft) (g_type_check_instance_is_fundamentally_a((GTypeInstance *)(ip), (ft)))
#define _G_TYPE_CCC(cp, gt, ct) ((ct *)g_type_check_class_cast((GTypeClass *)(cp), (gt)))
#define _G_TYPE_CIT(ip, gt) \
	G_GNUC_EXTENSION({ \
		GTypeInstance *_inst = (GTypeInstance *)(ip); \
		GType _t = (gt); \
		gboolean _r; \
		if (!_inst) \
			_r = FALSE; \
		else if (_inst->g_class && _inst->g_class->g_type == _t) \
			_r = TRUE; \
		else \
			_r = g_type_check_instance_is_a(_inst, _t); \
		_r; \
	})
#define _G_TYPE_CCT(cp, gt) \
	G_GNUC_EXTENSION({ \
		GTypeClass *_class = (GTypeClass *)(cp); \
		GType _t = (gt); \
		gboolean _r; \
		if (!_class) \
			_r = FALSE; \
		else if (_class->g_type == _t) \
			_r = TRUE; \
		else \
			_r = g_type_check_class_is_a(_class, _t); \
		_r; \
	})

/**
 * G_TYPE_CHECK_INSTANCE:
 * @instance: the instance pointer.
 *
 * Checks whether @instance is a valid type instance.
 */
#define G_TYPE_CHECK_INSTANCE(instance) \
	((instance) != NULL && ((GTypeInstance *)(instance))->g_class != NULL)
/**
 * G_TYPE_CHECK_INSTANCE_CAST:
 * @instance: the instance pointer.
 * @g_type: the #GType to check.
 * @c_type: the C type.
 *
 * Checks and casts a pointer to a GObject type, aborting on type mismatch.
 */
#define G_TYPE_CHECK_INSTANCE_CAST(instance, g_type, c_type) \
	(_G_TYPE_CIC((instance), (g_type), c_type))
/**
 * G_TYPE_CHECK_INSTANCE_TYPE:
 * @instance: the instance pointer.
 * @g_type: the #GType to check.
 *
 * Checks whether an instance is of the given GObject #GType.
 */
#define G_TYPE_CHECK_INSTANCE_TYPE(instance, g_type) (_G_TYPE_CIT((instance), (g_type)))
/**
 * G_TYPE_CHECK_INSTANCE_FUNDAMENTAL_TYPE:
 * @instance: the instance pointer.
 * @g_type: the #GType to check.
 *
 * Checks the fundamental type of @instance.
 */
#define G_TYPE_CHECK_INSTANCE_FUNDAMENTAL_TYPE(instance, g_type) (_G_TYPE_CIFT((instance), (g_type)))
/**
 * G_TYPE_INSTANCE_GET_CLASS:
 * @instance: the instance pointer.
 * @g_type: the #GType to check.
 * @c_type: the C type.
 *
 * Returns the class structure of @instance as @c_type.
 */
#define G_TYPE_INSTANCE_GET_CLASS(instance, g_type, c_type) (_G_TYPE_IGC((instance), (g_type), c_type))
#define _G_TYPE_IGI(ip, gt, ct) ((ct *)g_type_interface_peek((((GTypeInstance *)(ip))->g_class), (gt)))
/**
 * G_TYPE_INSTANCE_GET_INTERFACE:
 * @instance: the instance pointer.
 * @g_type: the #GType to check.
 * @c_type: the C type.
 *
 * Returns the interface structure of @instance as @c_type.
 */
#define G_TYPE_INSTANCE_GET_INTERFACE(instance, g_type, c_type) \
	(_G_TYPE_IGI((instance), (g_type), c_type))
/**
 * G_TYPE_CHECK_CLASS_CAST:
 * @g_class: the class pointer.
 * @g_type: the #GType to check.
 * @c_type: the C type.
 *
 * Checks and casts a pointer to a GObject type, aborting on type mismatch.
 */
#define G_TYPE_CHECK_CLASS_CAST(g_class, g_type, c_type) (_G_TYPE_CCC((g_class), (g_type), c_type))
/**
 * G_TYPE_CHECK_CLASS_TYPE:
 * @g_class: the class pointer.
 * @g_type: the #GType to check.
 *
 * Checks whether @g_class is of type @g_type.
 */
#define G_TYPE_CHECK_CLASS_TYPE(g_class, g_type) (_G_TYPE_CCT((g_class), (g_type)))
/**
 * G_TYPE_FROM_INSTANCE:
 * @instance: the instance pointer.
 *
 * Returns the #GType of @instance.
 */
#define G_TYPE_FROM_INSTANCE(instance) (G_TYPE_FROM_CLASS(((GTypeInstance *)(instance))->g_class))
/**
 * G_TYPE_FROM_CLASS:
 * @g_class: the class pointer.
 *
 * Returns the #GType of @g_class.
 */
#define G_TYPE_FROM_CLASS(g_class) (((GTypeClass *)(g_class))->g_type)
/**
 * G_TYPE_FROM_INTERFACE:
 * @g_iface: the interface pointer.
 *
 * Returns the #GType of @g_iface.
 */
#define G_TYPE_FROM_INTERFACE(g_iface) (((GTypeInterface *)(g_iface))->g_type)

/* --- type system API --- */
/**
 * g_type_init:
 *
 * Initializes the type system; retained for compatibility and not required in DTK.
 *
 * Deprecated: 2.36: Use of g_type_init() is no longer required.
 */
_GLIB_EXTERN void g_type_init(void) G_GNUC_DEPRECATED;
/**
 * g_type_name:
 * @type: a #GType.
 *
 * Returns the name of @type.
 *
 * Returns: (transfer none nullable): a string, or %NULL.
 */
_GLIB_EXTERN const gchar *g_type_name(GType type) G_GNUC_PURE;
/**
 * g_type_qname:
 * @type: a #GType.
 *
 * Returns the #GQuark name of @type.
 *
 * Returns: the #GQuark.
 */
_GLIB_EXTERN GQuark g_type_qname(GType type) G_GNUC_PURE;
/**
 * g_type_from_name:
 * @name: a name.
 *
 * Looks up a registered #GType by @name.
 *
 * Returns: the #GType.
 */
_GLIB_EXTERN GType g_type_from_name(const gchar *name);
/**
 * g_type_ensure:
 * @type: a #GType.
 *
 * Ensures that the type is registered and its class initialized.
 */
_GLIB_EXTERN void g_type_ensure(GType type);
/**
 * g_type_parent:
 * @type: a #GType.
 *
 * Returns the parent #GType of @type.
 *
 * Returns: the #GType.
 */
_GLIB_EXTERN GType g_type_parent(GType type) G_GNUC_PURE;
/**
 * g_type_depth:
 * @type: a #GType.
 *
 * Returns the inheritance depth of @type.
 *
 * Returns: the inheritance depth of @type.
 */
_GLIB_EXTERN guint g_type_depth(GType type) G_GNUC_PURE;
/**
 * g_type_is_a:
 * @type: a #GType.
 * @is_a_type: a #GType.
 *
 * Checks whether @type is @is_a_type or derived from it.
 *
 * Returns: `TRUE` if the condition holds, `FALSE` otherwise.
 */
_GLIB_EXTERN gboolean g_type_is_a(GType type, GType is_a_type) G_GNUC_PURE;
/**
 * g_type_fundamental:
 * @type_id: a #GType.
 *
 * Returns the fundamental #GType of @type_id.
 *
 * Returns: the #GType.
 */
_GLIB_EXTERN GType g_type_fundamental(GType type_id);
/**
 * g_type_query:
 * @type: a #GType.
 * @query: (out) (transfer none): return location for the type query.
 *
 * Queries class and instance sizes for @type.
 */
_GLIB_EXTERN void g_type_query(GType type, GTypeQuery *query);
_GLIB_EXTERN GType g_type_register_fundamental(GType type_id, const gchar *type_name,
					       const GTypeInfo *info,
					       const GTypeFundamentalInfo *finfo,
					       GTypeFlags flags);
_GLIB_EXTERN GType g_type_fundamental_next(void);
_GLIB_EXTERN gpointer g_type_get_qdata(GType type, GQuark quark);
_GLIB_EXTERN void g_type_set_qdata(GType type, GQuark quark, gpointer data);
_GLIB_EXTERN GType g_type_register_dynamic(GType parent_type, const gchar *type_name,
					   GTypePlugin *plugin, GTypeFlags flags);
_GLIB_EXTERN GTypeValueTable *g_type_value_table_peek(GType type);
_GLIB_EXTERN GTypePlugin *g_type_get_plugin(GType type);
_GLIB_EXTERN GTypePlugin *g_type_interface_get_plugin(GType instance_type, GType interface_type);
/**
 * g_type_add_interface_static:
 * @instance_type: the instance #GType.
 * @interface_type: the interface #GType.
 * @info: the #GInterfaceInfo structure.
 *
 * Registers interface @interface_type on @instance_type.
 */
_GLIB_EXTERN void g_type_add_interface_static(GType instance_type, GType interface_type,
					      const GInterfaceInfo *info);
/**
 * g_type_add_interface_dynamic:
 * @instance_type: the instance #GType.
 * @interface_type: the interface #GType.
 * @plugin: a #GTypePlugin.
 *
 * Registers a dynamic interface on @instance_type.
 */
_GLIB_EXTERN void g_type_add_interface_dynamic(GType instance_type, GType interface_type,
					       GTypePlugin *plugin);
/**
 * g_type_interface_add_prerequisite:
 * @interface_type: the interface #GType.
 * @prerequisite_type: a #GType.
 *
 * Adds @prerequisite_type to @interface_type.
 */
_GLIB_EXTERN void g_type_interface_add_prerequisite(GType interface_type,
						    GType prerequisite_type);
/**
 * g_type_interface_prerequisites:
 * @interface_type: the interface #GType.
 * @n_prerequisites: (out) (optional) (nullable) (transfer full): return location for the number of prerequisites, or %NULL.
 *
 * Returns the prerequisites of @interface_type.
 *
 * Returns: (transfer full): a newly allocated array of prerequisite #GType values.
 *
 * Since: 2.2
 */
_GLIB_EXTERN GType *g_type_interface_prerequisites(GType interface_type,
						   guint *n_prerequisites);
/**
 * g_type_interface_peek:
 * @instance_class: the instance class.
 * @iface_type: a #GType.
 *
 * Peeks the interface vtable of @iface_type on an instance class.
 *
 * Returns: the requested pointer, or %NULL.
 */
_GLIB_EXTERN gpointer g_type_interface_peek(gpointer instance_class, GType iface_type);
/**
 * g_type_interface_peek_parent:
 * @g_iface: the g iface.
 *
 * Returns the parent interface vtable of @g_iface.
 *
 * Returns: the requested pointer, or %NULL.
 */
_GLIB_EXTERN gpointer g_type_interface_peek_parent(gpointer g_iface);
/**
 * g_type_default_interface_ref:
 * @g_type: a #GType.
 *
 * Returns a referenced default interface vtable for @g_type.
 *
 * Returns: the requested pointer, or %NULL.
 *
 * Since: 2.4
 */
_GLIB_EXTERN gpointer g_type_default_interface_ref(GType g_type);
/**
 * g_type_default_interface_peek:
 * @g_type: a #GType.
 *
 * Returns the default interface vtable for @g_type without referencing it.
 *
 * Returns: the requested pointer, or %NULL.
 *
 * Since: 2.4
 */
_GLIB_EXTERN gpointer g_type_default_interface_peek(GType g_type);
/**
 * g_type_default_interface_unref:
 * @g_iface: the g iface.
 *
 * Releases a reference to a default interface vtable.
 *
 * Since: 2.4
 */
_GLIB_EXTERN void g_type_default_interface_unref(gpointer g_iface);
/**
 * g_type_class_get:
 * @type: a #GType.
 *
 * Returns the class structure for @type.
 *
 * Returns: the requested pointer, or %NULL.
 *
 * Since: 2.84
 */
_GLIB_EXTERN gpointer g_type_class_get(GType type);
/**
 * g_type_interfaces:
 * @type: a #GType.
 * @n_interfaces: (out) (optional) (nullable) (transfer full): return location for the number of interfaces, or %NULL.
 *
 * Returns the interface types implemented by @type.
 *
 * Returns: (transfer full): a newly allocated array of interface #GType values.
 */
_GLIB_EXTERN GType *g_type_interfaces(GType type, guint *n_interfaces);
/**
 * g_type_children:
 * @type: a #GType.
 * @n_children: (out) (optional) (nullable) (transfer full): the number of children.
 *
 * Returns the child types of @type.
 *
 * Returns: (transfer full): a newly allocated array of child #GType values.
 */
_GLIB_EXTERN GType *g_type_children(GType type, guint *n_children);

/**
 * g_type_class_ref:
 * @type: a #GType.
 *
 * Returns a referenced class structure for @type.
 *
 * Returns: the requested pointer, or %NULL.
 */
_GLIB_EXTERN gpointer g_type_class_ref(GType type);
/**
 * g_type_class_peek:
 * @type: a #GType.
 *
 * Peeks the class structure for @type.
 *
 * Returns: the requested pointer, or %NULL.
 */
_GLIB_EXTERN gpointer g_type_class_peek(GType type);
/**
 * g_type_class_peek_static:
 * @type: a #GType.
 *
 * Peeks the class structure for @type without initializing dynamic types.
 *
 * Returns: the requested pointer, or %NULL.
 *
 * Since: 2.4
 */
_GLIB_EXTERN gpointer g_type_class_peek_static(GType type);
/**
 * g_type_class_unref:
 * @g_class: a #GTypeClass.
 *
 * Unreferences a class structure.
 */
_GLIB_EXTERN void g_type_class_unref(gpointer g_class);
/**
 * g_type_class_peek_parent:
 * @g_class: a #GTypeClass.
 *
 * Returns the parent class structure of @g_class.
 *
 * Returns: the requested pointer, or %NULL.
 */
_GLIB_EXTERN gpointer g_type_class_peek_parent(gpointer g_class);
/**
 * g_type_register_static_simple:
 * @parent_type: the parent #GType.
 * @type_name: the type name.
 * @class_size: the size of the class structure.
 * @class_init: the class initialization function, or %NULL.
 * @instance_size: the size of the instance structure.
 * @instance_init: the instance initialization function, or %NULL.
 * @flags: a set of flags.
 *
 * Registers a new static type with separate class and instance sizes.
 *
 * Returns: the #GType.
 *
 * Since: 2.12
 */
_GLIB_EXTERN GType g_type_register_static_simple(GType parent_type, const gchar *type_name,
						 guint class_size, GClassInitFunc class_init,
						 guint instance_size,
						 GInstanceInitFunc instance_init,
						 GTypeFlags flags);
/**
 * g_type_register_static:
 * @parent_type: the parent #GType.
 * @type_name: the type name.
 * @info: the #GTypeInfo structure.
 * @flags: a set of flags.
 *
 * Registers a new static type described by @info.
 *
 * Returns: the #GType.
 */
_GLIB_EXTERN GType g_type_register_static(GType parent_type, const gchar *type_name,
					  const GTypeInfo *info, GTypeFlags flags);
/**
 * g_type_add_instance_private:
 * @class_type: the class #GType.
 * @instance_size: the size of the private data structure.
 *
 * Allocates private instance data for @class_type.
 *
 * Returns: the private data offset.
 */
_GLIB_EXTERN gint g_type_add_instance_private(GType class_type, gsize instance_size);
/**
 * g_type_class_adjust_private_offset:
 * @g_class: (nullable): a #GTypeClass.
 * @private_offset: pointer to the private offset.
 *
 * Adjusts the private data offset on @g_class.
 */
_GLIB_EXTERN void g_type_class_adjust_private_offset(gpointer g_class, gint *private_offset);
/**
 * g_type_instance_get_private:
 * @instance: a #GTypeInstance.
 * @private_type: the private #GType.
 *
 * Returns the private data pointer for @instance.
 *
 * Returns: the requested pointer, or %NULL.
 */
_GLIB_EXTERN gpointer g_type_instance_get_private(GTypeInstance *instance, GType private_type);
_GLIB_EXTERN void g_type_class_add_private(gpointer g_class, gsize private_size);
#define G_TYPE_INSTANCE_GET_PRIVATE(instance, g_type, c_type) \
	((c_type *)g_type_instance_get_private((GTypeInstance *)(instance), (g_type)))
/**
 * g_type_create_instance:
 * @type: the #GType to instantiate.
 *
 * Creates and initializes an instance of @type.
 *
 * Returns: (transfer none): a #GTypeInstance.
 */
_GLIB_EXTERN GTypeInstance *g_type_create_instance(GType type);
/**
 * g_type_free_instance:
 * @instance: a #GTypeInstance.
 *
 * Frees an instance created with g_type_create_instance().
 */
_GLIB_EXTERN void g_type_free_instance(GTypeInstance *instance);
/**
 * g_boxed_type_register_static:
 * @name: the type name.
 * @copy_func: the copy function.
 * @free_func: the free function.
 *
 * Registers a new boxed #GType with copy and free functions.
 *
 * Returns: the #GType.
 */
_GLIB_EXTERN GType g_boxed_type_register_static(const gchar *name, GBoxedCopyFunc copy_func,
						GBoxedFreeFunc free_func);
/**
 * g_boxed_copy:
 * @boxed_type: a boxed #GType.
 * @src_boxed: the boxed value to copy.
 *
 * Copies a boxed value.
 *
 * Returns: (transfer full): the copied boxed value.
 */
_GLIB_EXTERN gpointer g_boxed_copy(GType boxed_type, gconstpointer src_boxed);
/**
 * g_boxed_free:
 * @boxed_type: a boxed #GType.
 * @boxed: the boxed value to free.
 *
 * Frees a boxed value.
 */
_GLIB_EXTERN void g_boxed_free(GType boxed_type, gpointer boxed);
/**
 * g_pointer_type_register_static:
 * @name: the type name.
 *
 * Registers a new pointer #GType.
 *
 * Returns: the #GType.
 */
_GLIB_EXTERN GType g_pointer_type_register_static(const gchar *name);

#define G_DEFINE_BOXED_TYPE_WITH_CODE(TypeName, type_name, copy_func, free_func, _C_) \
	GType type_name##_get_type(void) \
	{ \
		static gsize static_g_define_type_id = 0; \
		if (g_once_init_enter(&static_g_define_type_id)) { \
			GType g_define_type_id = g_boxed_type_register_static( \
				#TypeName, (GBoxedCopyFunc)(copy_func), (GBoxedFreeFunc)(free_func)); \
			{ _C_; } \
			g_once_init_leave(&static_g_define_type_id, g_define_type_id); \
		} \
		return (GType)static_g_define_type_id; \
	}
#define G_DEFINE_BOXED_TYPE(TypeName, type_name, copy_func, free_func) \
	G_DEFINE_BOXED_TYPE_WITH_CODE(TypeName, type_name, copy_func, free_func, ;)

#define G_DEFINE_POINTER_TYPE_WITH_CODE(TypeName, type_name, _C_) \
	GType type_name##_get_type(void) \
	{ \
		static gsize static_g_define_type_id = 0; \
		if (g_once_init_enter(&static_g_define_type_id)) { \
			GType g_define_type_id = g_pointer_type_register_static(#TypeName); \
			{ _C_; } \
			g_once_init_leave(&static_g_define_type_id, g_define_type_id); \
		} \
		return (GType)static_g_define_type_id; \
	}
#define G_DEFINE_POINTER_TYPE(TypeName, type_name) \
	G_DEFINE_POINTER_TYPE_WITH_CODE(TypeName, type_name, ;)

/* --- G_DECLARE / G_DEFINE macros --- */
/**
 * G_DECLARE_FINAL_TYPE:
 * @ModuleObjName: the type name.
 * @module_obj_name: the lowercase type prefix.
 * @MODULE: the uppercase module prefix.
 * @OBJ_NAME: the uppercase object name.
 * @ParentName: the parent type name.
 *
 * Declares a final GObject type with standard cast and type-check helpers.
 */
#define G_DECLARE_FINAL_TYPE(ModuleObjName, module_obj_name, MODULE, OBJ_NAME, ParentName) \
	GType module_obj_name##_get_type(void); \
	typedef struct _##ModuleObjName ModuleObjName; \
	typedef struct { ParentName##Class parent_class; } ModuleObjName##Class; \
	_GLIB_DEFINE_AUTOPTR_CHAINUP(ModuleObjName, ParentName) \
	G_DEFINE_AUTOPTR_CLEANUP_FUNC(ModuleObjName##Class, g_type_class_unref) \
	G_GNUC_UNUSED static inline ModuleObjName *MODULE##_##OBJ_NAME(gpointer ptr) \
	{ return G_TYPE_CHECK_INSTANCE_CAST(ptr, module_obj_name##_get_type(), ModuleObjName); } \
	G_GNUC_UNUSED static inline gboolean MODULE##_IS_##OBJ_NAME(gpointer ptr) \
	{ return G_TYPE_CHECK_INSTANCE_TYPE(ptr, module_obj_name##_get_type()); }

/**
 * G_DECLARE_DERIVABLE_TYPE:
 * @ModuleObjName: the type name.
 * @module_obj_name: the lowercase type prefix.
 * @MODULE: the uppercase module prefix.
 * @OBJ_NAME: the uppercase object name.
 * @ParentName: the parent type name.
 *
 * Declares a derivable GObject type with standard helpers and an instance structure.
 */
#define G_DECLARE_DERIVABLE_TYPE(ModuleObjName, module_obj_name, MODULE, OBJ_NAME, ParentName) \
	GType module_obj_name##_get_type(void); \
	typedef struct _##ModuleObjName ModuleObjName; \
	typedef struct _##ModuleObjName##Class ModuleObjName##Class; \
	struct _##ModuleObjName { ParentName parent_instance; }; \
	_GLIB_DEFINE_AUTOPTR_CHAINUP(ModuleObjName, ParentName) \
	G_DEFINE_AUTOPTR_CLEANUP_FUNC(ModuleObjName##Class, g_type_class_unref) \
	G_GNUC_UNUSED static inline ModuleObjName *MODULE##_##OBJ_NAME(gpointer ptr) \
	{ return G_TYPE_CHECK_INSTANCE_CAST(ptr, module_obj_name##_get_type(), ModuleObjName); } \
	G_GNUC_UNUSED static inline ModuleObjName##Class *MODULE##_##OBJ_NAME##_CLASS(gpointer ptr) \
	{ return G_TYPE_CHECK_CLASS_CAST(ptr, module_obj_name##_get_type(), ModuleObjName##Class); } \
	G_GNUC_UNUSED static inline gboolean MODULE##_IS_##OBJ_NAME(gpointer ptr) \
	{ return G_TYPE_CHECK_INSTANCE_TYPE(ptr, module_obj_name##_get_type()); } \
	G_GNUC_UNUSED static inline gboolean MODULE##_IS_##OBJ_NAME##_CLASS(gpointer ptr) \
	{ return G_TYPE_CHECK_CLASS_TYPE(ptr, module_obj_name##_get_type()); } \
	G_GNUC_UNUSED static inline ModuleObjName##Class *MODULE##_##OBJ_NAME##_GET_CLASS(gpointer ptr) \
	{ return G_TYPE_INSTANCE_GET_CLASS(ptr, module_obj_name##_get_type(), ModuleObjName##Class); }

/**
 * G_ADD_PRIVATE:
 * @TypeName: the type name.
 *
 * Registers private instance data for a type inside a definition macro.
 */
#define G_ADD_PRIVATE(TypeName) { \
	TypeName##_private_offset = \
		g_type_add_instance_private(g_define_type_id, sizeof(TypeName##Private)); \
}
/**
 * G_PRIVATE_OFFSET:
 * @TypeName: the type name.
 * @field: the private field name.
 *
 * Computes the private data offset of @field for @TypeName.
 */
#define G_PRIVATE_OFFSET(TypeName, field) \
	(TypeName##_private_offset + (gint)G_STRUCT_OFFSET(TypeName##Private, field))
/**
 * G_PRIVATE_FIELD_P:
 * @TypeName: the type name.
 * @inst: the instance pointer.
 * @field_name: the private field name.
 *
 * Returns a pointer to private field @field_name of @inst.
 */
#define G_PRIVATE_FIELD_P(TypeName, inst, field_name) \
	G_STRUCT_MEMBER_P((inst), G_PRIVATE_OFFSET(TypeName, field_name))
/**
 * G_PRIVATE_FIELD:
 * @TypeName: the type name.
 * @inst: the instance pointer.
 * @field_type: the field type.
 * @field_name: the private field name.
 *
 * Accesses private field @field_name of @inst.
 */
#define G_PRIVATE_FIELD(TypeName, inst, field_type, field_name) \
	G_STRUCT_MEMBER(field_type, (inst), G_PRIVATE_OFFSET(TypeName, field_name))
/**
 * G_IMPLEMENT_INTERFACE:
 * @TYPE_IFACE: the interface #GType.
 * @iface_init: the interface initialization function.
 *
 * Registers an interface implementation inside a type definition macro.
 */
#define G_IMPLEMENT_INTERFACE(TYPE_IFACE, iface_init) { \
	const GInterfaceInfo g_implement_interface_info = { \
		(GInterfaceInitFunc)(void (*)(void))(iface_init), NULL, NULL \
	}; \
	g_type_add_interface_static(g_define_type_id, TYPE_IFACE, \
				    &g_implement_interface_info); \
}

#define _G_DEFINE_TYPE_EXTENDED_BEGIN(TypeName, type_name, TYPE_PARENT, flags) \
	static void type_name##_init(TypeName *self); \
	static void type_name##_class_init(TypeName##Class *klass); \
	static GType type_name##_get_type_once(void); \
	G_GNUC_UNUSED static gpointer type_name##_parent_class = NULL; \
	static gint TypeName##_private_offset; \
	static void type_name##_class_intern_init(gpointer klass) \
	{ \
		type_name##_parent_class = g_type_class_peek_parent(klass); \
		if (TypeName##_private_offset != 0) \
			g_type_class_adjust_private_offset(klass, &TypeName##_private_offset); \
		type_name##_class_init((TypeName##Class *)klass); \
	} \
	G_GNUC_UNUSED static inline gpointer type_name##_get_instance_private(TypeName *self) \
	{ \
		return G_STRUCT_MEMBER_P(self, TypeName##_private_offset); \
	} \
	GType type_name##_get_type(void) \
	{ \
		static gsize static_g_define_type_id = 0; \
		if (g_once_init_enter_pointer((gpointer *)&static_g_define_type_id)) { \
			GType g_define_type_id = type_name##_get_type_once(); \
			g_once_init_leave_pointer((gpointer *)&static_g_define_type_id, \
						  (gpointer)g_define_type_id); \
		} \
		return (GType)static_g_define_type_id; \
	} \
	G_GNUC_NO_INLINE static GType type_name##_get_type_once(void) \
	{ \
		GType g_define_type_id = \
			g_type_register_static_simple(TYPE_PARENT, \
						      g_intern_static_string(#TypeName), \
						      sizeof(TypeName##Class), \
						      (GClassInitFunc)(void (*)(void))type_name##_class_intern_init, \
						      sizeof(TypeName), \
						      (GInstanceInitFunc)(void (*)(void))type_name##_init, \
						      (GTypeFlags)(flags)); \
		{ /* custom code follows */

#define _G_DEFINE_TYPE_EXTENDED_END() \
		} \
		return g_define_type_id; \
	}

/**
 * G_DEFINE_TYPE_EXTENDED:
 * @TN: the type name.
 * @t_n: the lowercase function prefix.
 * @T_P: the parent type name.
 * @_f_: the #GTypeFlags.
 * @_C_: the additional code block.
 *
 * Defines a GObject type with custom flags and code.
 */
#define G_DEFINE_TYPE_EXTENDED(TN, t_n, T_P, _f_, _C_) \
	_G_DEFINE_TYPE_EXTENDED_BEGIN(TN, t_n, T_P, _f_) { _C_; } _G_DEFINE_TYPE_EXTENDED_END()
/**
 * G_DEFINE_TYPE:
 * @TN: the type name.
 * @t_n: the lowercase function prefix.
 * @T_P: the parent type name.
 *
 * Defines a GObject type with class and instance initializers.
 */
#define G_DEFINE_TYPE(TN, t_n, T_P) G_DEFINE_TYPE_EXTENDED(TN, t_n, T_P, 0, {})
/**
 * G_DEFINE_TYPE_WITH_CODE:
 * @TN: the type name.
 * @t_n: the lowercase function prefix.
 * @T_P: the parent type name.
 * @_C_: the additional code block.
 *
 * Defines a GObject type with additional registration code.
 */
#define G_DEFINE_TYPE_WITH_CODE(TN, t_n, T_P, _C_) \
	_G_DEFINE_TYPE_EXTENDED_BEGIN(TN, t_n, T_P, 0) { _C_; } _G_DEFINE_TYPE_EXTENDED_END()
/**
 * G_DEFINE_TYPE_WITH_PRIVATE:
 * @TN: the type name.
 * @t_n: the lowercase function prefix.
 * @T_P: the parent type name.
 *
 * Defines a GObject type with private instance data.
 */
#define G_DEFINE_TYPE_WITH_PRIVATE(TN, t_n, T_P) \
	G_DEFINE_TYPE_EXTENDED(TN, t_n, T_P, 0, G_ADD_PRIVATE(TN))
/**
 * G_DEFINE_ABSTRACT_TYPE:
 * @TN: the type name.
 * @t_n: the lowercase function prefix.
 * @T_P: the parent type name.
 *
 * Defines an abstract GObject type.
 */
#define G_DEFINE_ABSTRACT_TYPE(TN, t_n, T_P) \
	G_DEFINE_TYPE_EXTENDED(TN, t_n, T_P, G_TYPE_FLAG_ABSTRACT, {})
/**
 * G_DEFINE_ABSTRACT_TYPE_WITH_CODE:
 * @TN: the type name.
 * @t_n: the lowercase function prefix.
 * @T_P: the parent type name.
 * @_C_: the additional code block.
 *
 * Defines an abstract GObject type with registration code.
 */
#define G_DEFINE_ABSTRACT_TYPE_WITH_CODE(TN, t_n, T_P, _C_) \
	_G_DEFINE_TYPE_EXTENDED_BEGIN(TN, t_n, T_P, G_TYPE_FLAG_ABSTRACT) { _C_; } _G_DEFINE_TYPE_EXTENDED_END()
/**
 * G_DEFINE_ABSTRACT_TYPE_WITH_PRIVATE:
 * @TN: the type name.
 * @t_n: the lowercase function prefix.
 * @T_P: the parent type name.
 *
 * Defines an abstract GObject type with private data.
 */
#define G_DEFINE_ABSTRACT_TYPE_WITH_PRIVATE(TN, t_n, T_P) \
	G_DEFINE_TYPE_EXTENDED(TN, t_n, T_P, G_TYPE_FLAG_ABSTRACT, G_ADD_PRIVATE(TN))
/**
 * G_DEFINE_FINAL_TYPE:
 * @TN: the type name.
 * @t_n: the lowercase function prefix.
 * @T_P: the parent type name.
 *
 * Defines a final GObject type.
 */
#define G_DEFINE_FINAL_TYPE(TN, t_n, T_P) \
	G_DEFINE_TYPE_EXTENDED(TN, t_n, T_P, G_TYPE_FLAG_FINAL, {})
/**
 * G_DEFINE_FINAL_TYPE_WITH_CODE:
 * @TN: the type name.
 * @t_n: the lowercase function prefix.
 * @T_P: the parent type name.
 * @_C_: the additional code block.
 *
 * Defines a final GObject type with registration code.
 */
#define G_DEFINE_FINAL_TYPE_WITH_CODE(TN, t_n, T_P, _C_) \
	_G_DEFINE_TYPE_EXTENDED_BEGIN(TN, t_n, T_P, G_TYPE_FLAG_FINAL) { _C_; } _G_DEFINE_TYPE_EXTENDED_END()
/**
 * G_DEFINE_FINAL_TYPE_WITH_PRIVATE:
 * @TN: the type name.
 * @t_n: the lowercase function prefix.
 * @T_P: the parent type name.
 *
 * Defines a final GObject type with private data.
 */
#define G_DEFINE_FINAL_TYPE_WITH_PRIVATE(TN, t_n, T_P) \
	G_DEFINE_TYPE_EXTENDED(TN, t_n, T_P, G_TYPE_FLAG_FINAL, G_ADD_PRIVATE(TN))

/**
 * G_DEFINE_ENUM_VALUE:
 * @EnumValue: an enumeration value
 * @EnumNick: a short string representing the enumeration value
 *
 * Defines an enumeration value for %G_DEFINE_ENUM_TYPE or
 * %G_DEFINE_FLAGS_TYPE.
 */
#define G_DEFINE_ENUM_VALUE(EnumValue, EnumNick) \
	{ EnumValue, #EnumValue, EnumNick }
/**
 * G_DEFINE_ENUM_TYPE:
 * @TypeName: the enumeration type name.
 * @type_name: the lowercase function prefix.
 *
 * Defines a complete enumeration GType with %G_DEFINE_ENUM_VALUE entries.
 */
#define G_DEFINE_ENUM_TYPE(TypeName, type_name, ...) \
	GType type_name##_get_type(void) { \
		static gsize static_g_define_type_id = 0; \
		if (g_once_init_enter_pointer((gpointer *)&static_g_define_type_id)) { \
			static const GEnumValue enum_values[] = { \
				__VA_ARGS__, { 0, NULL, NULL } \
			}; \
			GType g_define_type_id = g_enum_register_static(g_intern_static_string(#TypeName), enum_values); \
			g_once_init_leave_pointer((gpointer *)&static_g_define_type_id, (gpointer)g_define_type_id); \
		} \
		return (GType)static_g_define_type_id; \
	}
/**
 * G_DEFINE_FLAGS_TYPE:
 * @TypeName: the flags type name.
 * @type_name: the lowercase function prefix.
 *
 * Defines a complete flags GType with %G_DEFINE_ENUM_VALUE entries.
 */
#define G_DEFINE_FLAGS_TYPE(TypeName, type_name, ...) \
	GType type_name##_get_type(void) { \
		static gsize static_g_define_type_id = 0; \
		if (g_once_init_enter_pointer((gpointer *)&static_g_define_type_id)) { \
			static const GFlagsValue flags_values[] = { \
				__VA_ARGS__, { 0, NULL, NULL } \
			}; \
			GType g_define_type_id = g_flags_register_static(g_intern_static_string(#TypeName), flags_values); \
			g_once_init_leave_pointer((gpointer *)&static_g_define_type_id, (gpointer)g_define_type_id); \
		} \
		return (GType)static_g_define_type_id; \
	}

/**
 * G_DECLARE_INTERFACE:
 * @ModuleObjName: the type name.
 * @module_obj_name: the lowercase type prefix.
 * @MODULE: the uppercase module prefix.
 * @OBJ_NAME: the uppercase object name.
 * @PrerequisiteName: the prerequisite type name.
 *
 * Declares a GObject interface type with standard helpers.
 */
#define G_DECLARE_INTERFACE(ModuleObjName, module_obj_name, MODULE, OBJ_NAME, PrerequisiteName) \
	GType module_obj_name##_get_type(void); \
	typedef struct _##ModuleObjName ModuleObjName; \
	typedef struct _##ModuleObjName##Interface ModuleObjName##Interface; \
	_GLIB_DEFINE_AUTOPTR_CHAINUP(ModuleObjName, PrerequisiteName) \
	G_GNUC_UNUSED static inline ModuleObjName *MODULE##_##OBJ_NAME(gpointer ptr) \
	{ return G_TYPE_CHECK_INSTANCE_CAST(ptr, module_obj_name##_get_type(), ModuleObjName); } \
	G_GNUC_UNUSED static inline gboolean MODULE##_IS_##OBJ_NAME(gpointer ptr) \
	{ return G_TYPE_CHECK_INSTANCE_TYPE(ptr, module_obj_name##_get_type()); } \
	G_GNUC_UNUSED static inline ModuleObjName##Interface *MODULE##_##OBJ_NAME##_GET_IFACE(gpointer ptr) \
	{ return G_TYPE_INSTANCE_GET_INTERFACE(ptr, module_obj_name##_get_type(), ModuleObjName##Interface); }

#define _G_DEFINE_INTERFACE_EXTENDED_BEGIN(TypeName, type_name, TYPE_PREREQ) \
	static void type_name##_default_init(TypeName##Interface *klass); \
	static GType type_name##_get_type_once(void); \
	GType type_name##_get_type(void) \
	{ \
		static gsize static_g_define_type_id = 0; \
		if (g_once_init_enter_pointer((gpointer *)&static_g_define_type_id)) { \
			GType g_define_type_id = type_name##_get_type_once(); \
			g_once_init_leave_pointer((gpointer *)&static_g_define_type_id, \
						  (gpointer)g_define_type_id); \
		} \
		return (GType)static_g_define_type_id; \
	} \
	G_GNUC_NO_INLINE static GType type_name##_get_type_once(void) \
	{ \
		GType g_define_type_id = \
			g_type_register_static_simple(G_TYPE_INTERFACE, \
						      g_intern_static_string(#TypeName), \
						      sizeof(TypeName##Interface), \
						      (GClassInitFunc)(void (*)(void))type_name##_default_init, \
						      0, NULL, 0); \
		if ((TYPE_PREREQ) != G_TYPE_INVALID) \
			g_type_interface_add_prerequisite(g_define_type_id, (TYPE_PREREQ)); \
		{ /* custom code follows */

#define _G_DEFINE_INTERFACE_EXTENDED_END() \
		} \
		return g_define_type_id; \
	}

/**
 * G_DEFINE_INTERFACE:
 * @TN: the type name.
 * @t_n: the lowercase function prefix.
 * @T_P: the parent type name.
 *
 * Defines a GObject interface type with a default init function.
 */
#define G_DEFINE_INTERFACE(TN, t_n, T_P) G_DEFINE_INTERFACE_WITH_CODE(TN, t_n, T_P, ;)
/**
 * G_DEFINE_INTERFACE_WITH_CODE:
 * @TN: the type name.
 * @t_n: the lowercase function prefix.
 * @T_P: the parent type name.
 * @_C_: the additional code block.
 *
 * Defines a GObject interface type with additional registration code.
 */
#define G_DEFINE_INTERFACE_WITH_CODE(TN, t_n, T_P, _C_) \
	_G_DEFINE_INTERFACE_EXTENDED_BEGIN(TN, t_n, T_P) { _C_; } _G_DEFINE_INTERFACE_EXTENDED_END()

/* Forward declarations needed by G_DECLARE_FINAL_TYPE users. */
typedef struct _GObject GObject;
typedef struct _GObjectClass GObjectClass;
typedef struct _GInitiallyUnowned GInitiallyUnowned;
typedef struct _GInitiallyUnownedClass GInitiallyUnownedClass;

/**
 * SECTION:gobject-values
 * @title: GValue
 * @short_description: Generic typed value container
 *
 * GValue holds a value of a registered GType and is used for GObject properties and signal arguments. DTK supports the basic GLib value types and transformations.
 */
/* --- GValue --- */
typedef struct _GValue GValue;
/**
 * GValue:
 * @g_type: the #GType identifier
 *
 * The #GValue structure is a typed value container used by GObject properties and signals.
 */
struct _GValue {
	GType g_type;
	union {
		gint v_int;
		guint v_uint;
		glong v_long;
		gulong v_ulong;
		gint64 v_int64;
		guint64 v_uint64;
		gfloat v_float;
		gdouble v_double;
		gpointer v_pointer;
	} data[2];
};
typedef void (*GTypeValueInitFunc)(GValue *value);
typedef void (*GTypeValueFreeFunc)(GValue *value);
typedef void (*GTypeValueCopyFunc)(const GValue *src_value, GValue *dest_value);
typedef gpointer (*GTypeValuePeekPointerFunc)(const GValue *value);
typedef gchar *(*GTypeValueCollectFunc)(GValue *value, guint n_collect_values,
					GTypeCValue *collect_values, guint collect_flags);
typedef gchar *(*GTypeValueLCopyFunc)(const GValue *value, guint n_collect_values,
				      GTypeCValue *collect_values, guint collect_flags);
/**
 * GTypeValueTable:
 * @value_init: value initialization callback
 * @value_free: value finalization callback
 * @value_copy: value copy callback
 * @value_peek_pointer: pointer peek callback
 * @collect_format: varargs collection format
 * @collect_value: varargs collection callback
 * @lcopy_format: varargs lcopy format
 * @lcopy_value: varargs lcopy callback
 *
 * Defines the value handling callbacks for a #GType.
 */
struct _GTypeValueTable {
	GTypeValueInitFunc value_init;
	GTypeValueFreeFunc value_free;
	GTypeValueCopyFunc value_copy;
	GTypeValuePeekPointerFunc value_peek_pointer;
	const gchar *collect_format;
	GTypeValueCollectFunc collect_value;
	const gchar *lcopy_format;
	GTypeValueLCopyFunc lcopy_value;
};

/**
 * G_VALUE_INIT:
 *
 * Static initializer for a #GValue.
 */
#define G_VALUE_NOCOPY_CONTENTS (1 << 27)
#define G_VALUE_INTERNED_STRING (1 << 28)
#define G_VALUE_INIT { 0, { { 0 }, { 0 } } }
/* GValue varargs collection constants/macros (gvaluecollector.h API is
 * re-exported from glib-object.h in DTK). */
enum {
	G_VALUE_COLLECT_INT = 'i',
	G_VALUE_COLLECT_LONG = 'l',
	G_VALUE_COLLECT_INT64 = 'q',
	G_VALUE_COLLECT_DOUBLE = 'd',
	G_VALUE_COLLECT_POINTER = 'p'
};
#define G_VALUE_COLLECT_FORMAT_MAX_LENGTH 8
#define G_VALUE_COLLECT_INIT2(value, g_vci_vtab, _value_type, var_args, flags, _error) \
G_STMT_START { \
	GValue *g_vci_val = (value); \
	guint g_vci_flags = (flags); \
	const gchar *g_vci_collect_format; \
	GTypeCValue g_vci_cvalues[G_VALUE_COLLECT_FORMAT_MAX_LENGTH] = { { 0, }, }; \
	guint g_vci_n_values = 0; \
	g_vci_vtab = g_type_value_table_peek(_value_type); \
	g_vci_val->g_type = (_value_type); \
	g_vci_collect_format = g_vci_vtab ? g_vci_vtab->collect_format : NULL; \
	if (!g_vci_vtab || !g_vci_vtab->collect_value) { \
		*(_error) = g_strdup_printf("Unsupported value type '%s'", g_type_name(_value_type)); \
	} else { \
		while (*g_vci_collect_format) { \
			GTypeCValue *g_vci_cvalue = g_vci_cvalues + g_vci_n_values++; \
			switch (*g_vci_collect_format++) { \
			case G_VALUE_COLLECT_INT: g_vci_cvalue->v_int = va_arg((var_args), gint); break; \
			case G_VALUE_COLLECT_LONG: g_vci_cvalue->v_long = va_arg((var_args), glong); break; \
			case G_VALUE_COLLECT_INT64: g_vci_cvalue->v_int64 = va_arg((var_args), gint64); break; \
			case G_VALUE_COLLECT_DOUBLE: g_vci_cvalue->v_double = va_arg((var_args), gdouble); break; \
			case G_VALUE_COLLECT_POINTER: g_vci_cvalue->v_pointer = va_arg((var_args), gpointer); break; \
			default: break; \
			} \
		} \
		*(_error) = g_vci_vtab->collect_value(g_vci_val, g_vci_n_values, g_vci_cvalues, g_vci_flags); \
	} \
} G_STMT_END
#define G_VALUE_COLLECT_INIT(value, _value_type, var_args, flags, _error) \
G_STMT_START { \
	GTypeValueTable *g_vci_vtab; \
	G_VALUE_COLLECT_INIT2(value, g_vci_vtab, _value_type, var_args, flags, _error); \
} G_STMT_END
#define G_VALUE_COLLECT(value, var_args, flags, _error) \
G_STMT_START { \
	GValue *g_vc_value = (value); \
	GType g_vc_value_type = G_VALUE_TYPE(g_vc_value); \
	GTypeValueTable *g_vc_vtable = g_type_value_table_peek(g_vc_value_type); \
	if (g_vc_vtable && g_vc_vtable->value_free) { \
		g_vc_vtable->value_free(g_vc_value); \
		memset(g_vc_value->data, 0, sizeof(g_vc_value->data)); \
	} \
	G_VALUE_COLLECT_INIT(value, g_vc_value_type, var_args, flags, _error); \
} G_STMT_END
#define G_VALUE_COLLECT_SKIP(_value_type, var_args) \
G_STMT_START { \
	GTypeValueTable *g_vcs_vtable = g_type_value_table_peek(_value_type); \
	const gchar *g_vcs_collect_format = g_vcs_vtable ? g_vcs_vtable->collect_format : NULL; \
	while (g_vcs_collect_format && *g_vcs_collect_format) { \
		switch (*g_vcs_collect_format++) { \
		case G_VALUE_COLLECT_INT: (void)va_arg((var_args), gint); break; \
		case G_VALUE_COLLECT_LONG: (void)va_arg((var_args), glong); break; \
		case G_VALUE_COLLECT_INT64: (void)va_arg((var_args), gint64); break; \
		case G_VALUE_COLLECT_DOUBLE: (void)va_arg((var_args), gdouble); break; \
		case G_VALUE_COLLECT_POINTER: (void)va_arg((var_args), gpointer); break; \
		default: break; \
		} \
	} \
} G_STMT_END
#define G_VALUE_LCOPY(value, var_args, flags, _error) \
G_STMT_START { \
	const GValue *g_vl_value = (value); \
	guint g_vl_flags = (flags); \
	GType g_vl_value_type = G_VALUE_TYPE(g_vl_value); \
	GTypeValueTable *g_vl_vtable = g_type_value_table_peek(g_vl_value_type); \
	const gchar *g_vl_lcopy_format = g_vl_vtable ? g_vl_vtable->lcopy_format : NULL; \
	GTypeCValue g_vl_cvalues[G_VALUE_COLLECT_FORMAT_MAX_LENGTH] = { { 0, }, }; \
	guint g_vl_n_values = 0; \
	if (!g_vl_vtable || !g_vl_vtable->lcopy_value) { \
		*(_error) = g_strdup_printf("Unsupported value type '%s'", g_type_name(g_vl_value_type)); \
	} else { \
		while (*g_vl_lcopy_format) { \
			GTypeCValue *g_vl_cvalue = g_vl_cvalues + g_vl_n_values++; \
			switch (*g_vl_lcopy_format++) { \
			case G_VALUE_COLLECT_INT: g_vl_cvalue->v_int = va_arg((var_args), gint); break; \
			case G_VALUE_COLLECT_LONG: g_vl_cvalue->v_long = va_arg((var_args), glong); break; \
			case G_VALUE_COLLECT_INT64: g_vl_cvalue->v_int64 = va_arg((var_args), gint64); break; \
			case G_VALUE_COLLECT_DOUBLE: g_vl_cvalue->v_double = va_arg((var_args), gdouble); break; \
			case G_VALUE_COLLECT_POINTER: g_vl_cvalue->v_pointer = va_arg((var_args), gpointer); break; \
			default: break; \
			} \
		} \
		*(_error) = g_vl_vtable->lcopy_value(g_vl_value, g_vl_n_values, g_vl_cvalues, g_vl_flags); \
	} \
} G_STMT_END
/**
 * g_value_get_type:
 *
 * Returns the #GType of #GValue.
 *
 * Returns: the #GType of #GValue.
 *
 * Since: 2.90
 */
_GLIB_EXTERN GType g_value_get_type(void);
/**
 * g_value_init:
 * @value: a #GValue.
 * @g_type: a #GType.
 *
 * Initializes @value to hold values of @g_type.
 *
 * Returns: (transfer none): a #GValue.
 */
_GLIB_EXTERN GValue *g_value_init(GValue *value, GType g_type);
/**
 * g_value_init_from_instance:
 * @value: a #GValue.
 * @instance: the object instance.
 *
 * Initializes @value from the type of @instance.
 *
 * Returns: (transfer none): a #GValue.
 *
 * Since: 2.42
 */
_GLIB_EXTERN GValue *g_value_init_from_instance(GValue *value, gpointer instance);
/**
 * g_value_unset:
 * @value: a #GValue.
 *
 * Clears @value and releases any memory it owns.
 */
_GLIB_EXTERN void g_value_unset(GValue *value);
/**
 * g_value_reset:
 * @value: a #GValue.
 *
 * Resets @value to a default value without changing its type.
 */
_GLIB_EXTERN void g_value_reset(GValue *value);
/**
 * g_value_copy:
 * @src_value: a #GValue.
 * @dest_value: a #GValue.
 *
 * Copies @src_value into @dest_value.
 *
 * Returns: (transfer none): a #GValue.
 */
_GLIB_EXTERN GValue *g_value_copy(const GValue *src_value, GValue *dest_value);
/**
 * g_value_dup:
 * @value: a #GValue.
 *
 * Returns a newly allocated copy of @value.
 *
 * Returns: (transfer full): a newly allocated copy of @value.
 *
 * Since: 2.90
 */
_GLIB_EXTERN GValue *g_value_dup(const GValue *value);
/**
 * g_value_free:
 * @value: a #GValue.
 *
 * Frees a #GValue allocated on the heap.
 *
 * Since: 2.90
 */
_GLIB_EXTERN void g_value_free(GValue *value);
/**
 * g_value_type_compatible:
 * @src_type: a #GType.
 * @dest_type: a #GType.
 *
 * Checks whether values of @src_type can be copied to @dest_type.
 *
 * Returns: `TRUE` on success, `FALSE` otherwise.
 */
_GLIB_EXTERN gboolean g_value_type_compatible(GType src_type, GType dest_type);
/**
 * g_value_type_transformable:
 * @src_type: a #GType.
 * @dest_type: a #GType.
 *
 * Checks whether @src_type can be transformed to @dest_type.
 *
 * Returns: `TRUE` on success, `FALSE` otherwise.
 */
_GLIB_EXTERN gboolean g_value_type_transformable(GType src_type, GType dest_type);
/**
 * g_value_transform:
 * @src_value: a #GValue.
 * @dest_value: a #GValue.
 *
 * Transforms @src_value into @dest_value.
 *
 * Returns: `TRUE` on success, `FALSE` otherwise.
 */
_GLIB_EXTERN gboolean g_value_transform(const GValue *src_value, GValue *dest_value);
/**
 * g_type_check_value:
 * @value: a value.
 *
 * Checks whether @value is a valid #GValue.
 *
 * Returns: `TRUE` if the condition holds, `FALSE` otherwise.
 */
_GLIB_EXTERN gboolean g_type_check_value(const GValue *value) G_GNUC_PURE;
/**
 * g_type_check_value_holds:
 * @value: a value.
 * @type: a #GType.
 *
 * Checks whether @value holds a value of @type.
 *
 * Returns: `TRUE` if the condition holds, `FALSE` otherwise.
 */
_GLIB_EXTERN gboolean g_type_check_value_holds(const GValue *value, GType type) G_GNUC_PURE;
/**
 * G_VALUE_TYPE:
 * @value: a #GValue.
 *
 * Returns the #GType held by a #GValue.
 */
#define G_VALUE_TYPE(value) ((value)->g_type)
/**
 * G_VALUE_TYPE_NAME:
 * @value: a #GValue.
 *
 * Returns the type name of a #GValue.
 */
#define G_VALUE_TYPE_NAME(value) (g_type_name(G_VALUE_TYPE(value)))
/**
 * G_IS_VALUE:
 * @value: a #GValue.
 *
 * Checks whether @value is a valid #GValue.
 */
#define G_IS_VALUE(value) G_TYPE_CHECK_VALUE(value)
/**
 * G_TYPE_CHECK_VALUE:
 * @value: a #GValue.
 *
 * Checks whether @value is a valid #GValue.
 */
#define G_TYPE_CHECK_VALUE(value) (g_type_check_value((const GValue *)(value)))
/**
 * G_TYPE_CHECK_VALUE_TYPE:
 * @value: a #GValue.
 * @type: a #GType.
 *
 * Checks whether @value holds a value of @type.
 */
#define G_TYPE_CHECK_VALUE_TYPE(value, type) (g_type_check_value_holds((const GValue *)(value), (type)))
/**
 * G_VALUE_HOLDS:
 * @value: a #GValue.
 * @type: a #GType.
 *
 * Checks whether @value holds a value of @type.
 */
#define G_VALUE_HOLDS(value, type) G_TYPE_CHECK_VALUE_TYPE((value), (type))
/**
 * G_VALUE_HOLDS_BOOLEAN:
 * @value: a #GValue.
 *
 * Checks whether @value holds a boolean.
 */
#define G_VALUE_HOLDS_BOOLEAN(value) G_VALUE_HOLDS((value), G_TYPE_BOOLEAN)
/**
 * G_VALUE_HOLDS_CHAR:
 * @value: a #GValue.
 *
 * Checks whether @value holds a #gchar.
 */
#define G_VALUE_HOLDS_CHAR(value) G_VALUE_HOLDS((value), G_TYPE_CHAR)
/**
 * G_VALUE_HOLDS_UCHAR:
 * @value: a #GValue.
 *
 * Checks whether @value holds a #guchar.
 */
#define G_VALUE_HOLDS_UCHAR(value) G_VALUE_HOLDS((value), G_TYPE_UCHAR)
/**
 * G_VALUE_HOLDS_ENUM:
 * @value: a #GValue.
 *
 * Checks whether @value holds an enum.
 */
#define G_VALUE_HOLDS_ENUM(value) G_VALUE_HOLDS((value), G_TYPE_ENUM)
/**
 * G_VALUE_HOLDS_FLAGS:
 * @value: a #GValue.
 *
 * Checks whether @value holds flags.
 */
#define G_VALUE_HOLDS_FLAGS(value) G_VALUE_HOLDS((value), G_TYPE_FLAGS)
/**
 * G_VALUE_HOLDS_INT:
 * @value: a #GValue.
 *
 * Checks whether @value holds a #gint.
 */
#define G_VALUE_HOLDS_INT(value) G_VALUE_HOLDS((value), G_TYPE_INT)
/**
 * G_VALUE_HOLDS_UINT:
 * @value: a #GValue.
 *
 * Checks whether @value holds a #guint.
 */
#define G_VALUE_HOLDS_UINT(value) G_VALUE_HOLDS((value), G_TYPE_UINT)
/**
 * G_VALUE_HOLDS_LONG:
 * @value: a #GValue.
 *
 * Checks whether @value holds a #glong.
 */
#define G_VALUE_HOLDS_LONG(value) G_VALUE_HOLDS((value), G_TYPE_LONG)
/**
 * G_VALUE_HOLDS_ULONG:
 * @value: a #GValue.
 *
 * Checks whether @value holds a #gulong.
 */
#define G_VALUE_HOLDS_ULONG(value) G_VALUE_HOLDS((value), G_TYPE_ULONG)
/**
 * G_VALUE_HOLDS_INT64:
 * @value: a #GValue.
 *
 * Checks whether @value holds a #gint64.
 */
#define G_VALUE_HOLDS_INT64(value) G_VALUE_HOLDS((value), G_TYPE_INT64)
/**
 * G_VALUE_HOLDS_UINT64:
 * @value: a #GValue.
 *
 * Checks whether @value holds a #guint64.
 */
#define G_VALUE_HOLDS_UINT64(value) G_VALUE_HOLDS((value), G_TYPE_UINT64)
/**
 * G_VALUE_HOLDS_FLOAT:
 * @value: a #GValue.
 *
 * Checks whether @value holds a #gfloat.
 */
#define G_VALUE_HOLDS_FLOAT(value) G_VALUE_HOLDS((value), G_TYPE_FLOAT)
/**
 * G_VALUE_HOLDS_DOUBLE:
 * @value: a #GValue.
 *
 * Checks whether @value holds a #gdouble.
 */
#define G_VALUE_HOLDS_DOUBLE(value) G_VALUE_HOLDS((value), G_TYPE_DOUBLE)
/**
 * G_VALUE_HOLDS_STRING:
 * @value: a #GValue.
 *
 * Checks whether @value holds a string.
 */
#define G_VALUE_HOLDS_STRING(value) G_VALUE_HOLDS((value), G_TYPE_STRING)
/**
 * G_VALUE_HOLDS_POINTER:
 * @value: a #GValue.
 *
 * Checks whether @value holds a pointer.
 */
#define G_VALUE_HOLDS_POINTER(value) G_VALUE_HOLDS((value), G_TYPE_POINTER)
/**
 * G_VALUE_HOLDS_GTYPE:
 * @value: a #GValue.
 *
 * Checks whether @value holds a #GType value.
 */
#define G_VALUE_HOLDS_GTYPE(value) G_VALUE_HOLDS((value), G_TYPE_GTYPE)
/**
 * G_VALUE_HOLDS_VARIANT:
 * @value: a #GValue.
 *
 * Checks whether @value holds a #GVariant.
 */
#define G_VALUE_HOLDS_VARIANT(value) G_VALUE_HOLDS((value), G_TYPE_VARIANT)
/**
 * G_VALUE_HOLDS_OBJECT:
 * @value: a #GValue.
 *
 * Checks whether @value holds a #GObject.
 */
#define G_VALUE_HOLDS_OBJECT(value) (G_TYPE_CHECK_VALUE(value) && \
	g_type_is_a((value)->g_type, G_TYPE_OBJECT))
/**
 * G_VALUE_HOLDS_PARAM:
 * @value: a #GValue.
 *
 * Checks whether @value holds a #GParamSpec.
 */
#define G_VALUE_HOLDS_PARAM(value) G_VALUE_HOLDS((value), G_TYPE_PARAM)
/**
 * G_VALUE_HOLDS_BOXED:
 * @value: a #GValue.
 *
 * Checks whether @value holds a boxed value.
 */
#define G_VALUE_HOLDS_BOXED(value) G_VALUE_HOLDS((value), G_TYPE_BOXED)

/**
 * g_value_set_boolean:
 * @value: a #GValue.
 * @v_boolean: the boolean value to store.
 *
 * Stores the boolean value @v_boolean in @value.
 */
_GLIB_EXTERN void g_value_set_boolean(GValue *value, gboolean v_boolean);
/**
 * g_value_get_boolean:
 * @value: a #GValue.
 *
 * Returns the boolean value stored in @value.
 *
 * Returns: the stored boolean value.
 */
_GLIB_EXTERN gboolean g_value_get_boolean(const GValue *value);
/**
 * g_value_set_char:
 * @value: a #GValue.
 * @v_char: the character to store.
 *
 * Stores the character @v_char in @value.
 */
_GLIB_EXTERN void g_value_set_char(GValue *value, gchar v_char);
/**
 * g_value_get_char:
 * @value: a #GValue.
 *
 * Returns the character stored in @value.
 *
 * Returns: the stored character.
 */
_GLIB_EXTERN gchar g_value_get_char(const GValue *value);
/**
 * g_value_set_uchar:
 * @value: a #GValue.
 * @v_uchar: the unsigned character to store.
 *
 * Stores the unsigned character @v_uchar in @value.
 */
_GLIB_EXTERN void g_value_set_uchar(GValue *value, guchar v_uchar);
/**
 * g_value_get_uchar:
 * @value: a #GValue.
 *
 * Returns the unsigned character stored in @value.
 *
 * Returns: the stored unsigned character.
 */
_GLIB_EXTERN guchar g_value_get_uchar(const GValue *value);
/**
 * g_value_set_int:
 * @value: a #GValue.
 * @v_int: the integer to store.
 *
 * Stores the integer @v_int in @value.
 */
_GLIB_EXTERN void g_value_set_int(GValue *value, gint v_int);
/**
 * g_value_get_int:
 * @value: a #GValue.
 *
 * Returns the integer stored in @value.
 *
 * Returns: the stored integer.
 */
_GLIB_EXTERN gint g_value_get_int(const GValue *value);
/**
 * g_value_set_uint:
 * @value: a #GValue.
 * @v_uint: the unsigned integer to store.
 *
 * Stores the unsigned integer @v_uint in @value.
 */
_GLIB_EXTERN void g_value_set_uint(GValue *value, guint v_uint);
/**
 * g_value_get_uint:
 * @value: a #GValue.
 *
 * Returns the unsigned integer stored in @value.
 *
 * Returns: the stored unsigned integer.
 */
_GLIB_EXTERN guint g_value_get_uint(const GValue *value);
/**
 * g_value_set_enum:
 * @value: a #GValue holding an enum.
 * @v_enum: the enum value to store.
 *
 * Stores @v_enum in @value.
 */
_GLIB_EXTERN void g_value_set_enum(GValue *value, gint v_enum);
/**
 * g_value_get_enum:
 * @value: a #GValue holding an enum.
 *
 * Returns the enum value stored in @value.
 *
 * Returns: the stored enum value.
 */
_GLIB_EXTERN gint g_value_get_enum(const GValue *value);
/**
 * g_value_set_flags:
 * @value: a #GValue holding flags.
 * @v_flags: the flags value to store.
 *
 * Stores @v_flags in @value.
 */
_GLIB_EXTERN void g_value_set_flags(GValue *value, guint v_flags);
/**
 * g_value_get_flags:
 * @value: a #GValue holding flags.
 *
 * Returns the flags value stored in @value.
 *
 * Returns: the stored flags value.
 */
_GLIB_EXTERN guint g_value_get_flags(const GValue *value);
/**
 * g_value_set_long:
 * @value: a #GValue.
 * @v_long: the long integer to store.
 *
 * Stores the long integer @v_long in @value.
 */
_GLIB_EXTERN void g_value_set_long(GValue *value, glong v_long);
/**
 * g_value_get_long:
 * @value: a #GValue.
 *
 * Returns the long integer stored in @value.
 *
 * Returns: the stored long integer.
 */
_GLIB_EXTERN glong g_value_get_long(const GValue *value);
/**
 * g_value_set_ulong:
 * @value: a #GValue.
 * @v_ulong: the unsigned long integer to store.
 *
 * Stores the unsigned long integer @v_ulong in @value.
 */
_GLIB_EXTERN void g_value_set_ulong(GValue *value, gulong v_ulong);
/**
 * g_value_get_ulong:
 * @value: a #GValue.
 *
 * Returns the unsigned long integer stored in @value.
 *
 * Returns: the stored unsigned long integer.
 */
_GLIB_EXTERN gulong g_value_get_ulong(const GValue *value);
/**
 * g_value_set_int64:
 * @value: a #GValue.
 * @v_int64: the 64-bit integer to store.
 *
 * Stores the 64-bit integer @v_int64 in @value.
 */
_GLIB_EXTERN void g_value_set_int64(GValue *value, gint64 v_int64);
/**
 * g_value_get_int64:
 * @value: a #GValue.
 *
 * Returns the 64-bit integer stored in @value.
 *
 * Returns: the stored 64-bit integer.
 */
_GLIB_EXTERN gint64 g_value_get_int64(const GValue *value);
/**
 * g_value_set_uint64:
 * @value: a #GValue.
 * @v_uint64: the 64-bit unsigned integer to store.
 *
 * Stores the 64-bit unsigned integer @v_uint64 in @value.
 */
_GLIB_EXTERN void g_value_set_uint64(GValue *value, guint64 v_uint64);
/**
 * g_value_get_uint64:
 * @value: a #GValue.
 *
 * Returns the 64-bit unsigned integer stored in @value.
 *
 * Returns: the stored 64-bit unsigned integer.
 */
_GLIB_EXTERN guint64 g_value_get_uint64(const GValue *value);
/**
 * g_value_set_float:
 * @value: a #GValue.
 * @v_float: the float to store.
 *
 * Stores the float @v_float in @value.
 */
_GLIB_EXTERN void g_value_set_float(GValue *value, gfloat v_float);
/**
 * g_value_get_float:
 * @value: a #GValue.
 *
 * Returns the float stored in @value.
 *
 * Returns: the stored float.
 */
_GLIB_EXTERN gfloat g_value_get_float(const GValue *value);
/**
 * g_value_set_double:
 * @value: a #GValue.
 * @v_double: the double to store.
 *
 * Stores the double @v_double in @value.
 */
_GLIB_EXTERN void g_value_set_double(GValue *value, gdouble v_double);
/**
 * g_value_get_double:
 * @value: a #GValue.
 *
 * Returns the double stored in @value.
 *
 * Returns: the stored double.
 */
_GLIB_EXTERN gdouble g_value_get_double(const GValue *value);
/**
 * g_value_set_string:
 * @value: a #GValue.
 * @v_string: (nullable): the string to store.
 *
 * Copies @v_string into @value and stores it.
 */
_GLIB_EXTERN void g_value_set_string(GValue *value, const gchar *v_string);
/**
 * g_value_set_static_string:
 * @value: a #GValue.
 * @v_string: (nullable): the string to store.
 *
 * Stores the static string @v_string in @value without copying it.
 */
_GLIB_EXTERN void g_value_set_static_string(GValue *value, const gchar *v_string);
/**
 * g_value_take_string:
 * @value: a #GValue.
 * @v_string: (nullable) (transfer full): the string to store.
 *
 * Takes ownership of @v_string and stores it in @value.
 *
 * Since: 2.4
 */
_GLIB_EXTERN void g_value_take_string(GValue *value, gchar *v_string);
/**
 * g_value_get_string:
 * @value: a #GValue.
 *
 * Returns the string stored in @value without copying it.
 *
 * Returns: (transfer none nullable): the stored string, or %NULL.
 */
_GLIB_EXTERN const gchar *g_value_get_string(const GValue *value);
/**
 * g_value_dup_string:
 * @value: a #GValue.
 *
 * Returns a newly allocated copy of the string stored in @value.
 *
 * Returns: (transfer full nullable): a newly allocated copy of the string, or %NULL.
 */
_GLIB_EXTERN gchar *g_value_dup_string(const GValue *value);
/**
 * g_value_set_pointer:
 * @value: a #GValue.
 * @v_pointer: (nullable): the raw pointer to store.
 *
 * Stores the raw pointer @v_pointer in @value.
 */
_GLIB_EXTERN void g_value_set_pointer(GValue *value, gpointer v_pointer);
/**
 * g_value_get_pointer:
 * @value: a #GValue.
 *
 * Returns the raw pointer stored in @value.
 *
 * Returns: the stored pointer.
 */
_GLIB_EXTERN gpointer g_value_get_pointer(const GValue *value);
/**
 * g_value_fits_pointer:
 * @value: a #GValue.
 *
 * Checks whether @value can be retrieved with g_value_peek_pointer().
 *
 * Returns: %TRUE if the value fits a pointer.
 */
_GLIB_EXTERN gboolean g_value_fits_pointer(const GValue *value);
/**
 * g_value_peek_pointer:
 * @value: a #GValue.
 *
 * Returns the pointer-like payload of @value without copying.
 *
 * Returns: the pointer value, or %NULL.
 */
_GLIB_EXTERN gpointer g_value_peek_pointer(const GValue *value);
/**
 * g_value_set_schar:
 * @value: a #GValue.
 * @v_char: the signed character to store.
 *
 * Stores a signed char in @value.
 */
_GLIB_EXTERN void g_value_set_schar(GValue *value, gint8 v_char);
/**
 * g_value_get_schar:
 * @value: a #GValue.
 *
 * Returns the signed character stored in @value.
 *
 * Returns: the stored signed character.
 */
_GLIB_EXTERN gint8 g_value_get_schar(const GValue *value);
/**
 * g_strdup_value_contents:
 * @value: a #GValue.
 *
 * Returns a newly allocated textual representation of @value.
 *
 * Returns: (transfer full): the string representation.
 */
_GLIB_EXTERN gchar *g_strdup_value_contents(const GValue *value);
/**
 * g_value_set_gtype:
 * @value: a #GValue holding a #GType.
 * @v_gtype: the #GType to store.
 *
 * Stores @v_gtype in @value.
 */
_GLIB_EXTERN void g_value_set_gtype(GValue *value, GType v_gtype);
/**
 * g_value_get_gtype:
 * @value: a #GValue holding a #GType.
 *
 * Returns the #GType stored in @value.
 *
 * Returns: the stored #GType.
 */
_GLIB_EXTERN GType g_value_get_gtype(const GValue *value);
/**
 * g_value_set_variant:
 * @value: a #GValue holding a #GVariant.
 * @variant: (nullable): the variant to store, consuming a floating reference.
 *
 * Stores @variant in @value.
 */
_GLIB_EXTERN void g_value_set_variant(GValue *value, GVariant *variant);
/**
 * g_value_take_variant:
 * @value: a #GValue holding a #GVariant.
 * @variant: (nullable) (transfer full): the variant to store.
 *
 * Stores @variant in @value, taking ownership of the caller reference.
 */
_GLIB_EXTERN void g_value_take_variant(GValue *value, GVariant *variant);
/**
 * g_value_get_variant:
 * @value: a #GValue holding a #GVariant.
 *
 * Returns the #GVariant stored in @value without transferring ownership.
 *
 * Returns: (transfer none nullable): the stored variant.
 */
_GLIB_EXTERN GVariant *g_value_get_variant(const GValue *value);
/**
 * g_value_dup_variant:
 * @value: a #GValue holding a #GVariant.
 *
 * Returns a new reference to the #GVariant stored in @value.
 *
 * Returns: (transfer full nullable): a new reference to the stored variant.
 */
_GLIB_EXTERN GVariant *g_value_dup_variant(const GValue *value);
/**
 * g_value_set_object:
 * @value: a #GValue.
 * @v_object: (nullable): the #GObject to store.
 *
 * Stores @v_object in @value, taking a reference if non-NULL.
 */
_GLIB_EXTERN void g_value_set_object(GValue *value, gpointer v_object);
/**
 * g_value_take_object:
 * @value: a #GValue.
 * @v_object: (nullable): the #GObject to store.
 *
 * Stores @v_object in @value, taking ownership of the caller reference.
 *
 * Since: 2.4
 */
_GLIB_EXTERN void g_value_take_object(GValue *value, gpointer v_object);
/**
 * g_value_set_object_take_ownership:
 * @value: a #GValue.
 * @v_object: (nullable): the #GObject to store.
 *
 * Stores @v_object in @value, taking ownership of the caller reference.
 */
_GLIB_EXTERN void g_value_set_object_take_ownership(GValue *value, gpointer v_object);
/**
 * g_value_get_object:
 * @value: a #GValue.
 *
 * Returns the #GObject stored in @value without transferring ownership.
 *
 * Returns: the stored #GObject, or %NULL.
 */
_GLIB_EXTERN gpointer g_value_get_object(const GValue *value);
/**
 * g_value_dup_object:
 * @value: a #GValue.
 *
 * Returns a new reference to the #GObject stored in @value, or %NULL.
 *
 * Returns: a new reference to the stored #GObject, or %NULL.
 */
_GLIB_EXTERN gpointer g_value_dup_object(const GValue *value);
/**
 * g_value_set_boxed:
 * @value: a #GValue.
 * @v_boxed: (nullable): the boxed value to store.
 *
 * Stores a copy of @v_boxed in @value.
 */
_GLIB_EXTERN void g_value_set_boxed(GValue *value, gconstpointer v_boxed);
/**
 * g_value_set_static_boxed:
 * @value: a #GValue.
 * @v_boxed: (nullable): the boxed value to store.
 *
 * Stores the static boxed value @v_boxed in @value without copying it.
 */
_GLIB_EXTERN void g_value_set_static_boxed(GValue *value, gconstpointer v_boxed);
/**
 * g_value_take_boxed:
 * @value: a #GValue.
 * @v_boxed: (nullable): the boxed value to store.
 *
 * Takes ownership of @v_boxed and stores it in @value.
 *
 * Since: 2.4
 */
_GLIB_EXTERN void g_value_take_boxed(GValue *value, gconstpointer v_boxed);
/**
 * g_value_set_boxed_take_ownership:
 * @value: a #GValue.
 * @v_boxed: (nullable): the boxed value to store.
 *
 * Takes ownership of @v_boxed and stores it in @value.
 */
_GLIB_EXTERN void g_value_set_boxed_take_ownership(GValue *value, gconstpointer v_boxed);
/**
 * g_value_get_boxed:
 * @value: a #GValue.
 *
 * Returns the boxed value stored in @value without copying it.
 *
 * Returns: the stored boxed value, or %NULL.
 */
_GLIB_EXTERN gpointer g_value_get_boxed(const GValue *value);
/**
 * g_value_dup_boxed:
 * @value: a #GValue.
 *
 * Returns a newly allocated copy of the boxed value stored in @value, or %NULL.
 *
 * Returns: a newly allocated copy of the boxed value, or %NULL.
 */
_GLIB_EXTERN gpointer g_value_dup_boxed(const GValue *value);
/**
 * g_value_set_param:
 * @value: a #GValue.
 * @param: (nullable): the #GParamSpec to store.
 *
 * Stores @param in @value, taking a reference.
 */
_GLIB_EXTERN void g_value_set_param(GValue *value, GParamSpec *param);
/**
 * g_value_take_param:
 * @value: a #GValue.
 * @param: (nullable): the #GParamSpec to store.
 *
 * Stores @param in @value, taking ownership of the caller reference.
 *
 * Since: 2.4
 */
_GLIB_EXTERN void g_value_take_param(GValue *value, GParamSpec *param);
/**
 * g_value_get_param:
 * @value: a #GValue.
 *
 * Returns the #GParamSpec stored in @value without transferring ownership.
 *
 * Returns: (transfer none): the stored #GParamSpec.
 */
_GLIB_EXTERN GParamSpec *g_value_get_param(const GValue *value);
/**
 * g_value_dup_param:
 * @value: a #GValue.
 *
 * Returns a new reference to the #GParamSpec stored in @value.
 *
 * Returns: (transfer full): a new reference to the stored #GParamSpec.
 */
_GLIB_EXTERN GParamSpec *g_value_dup_param(const GValue *value);

/**
 * SECTION:gobject-param-spec
 * @title: GParamSpec
 * @short_description: Property and parameter specifications
 *
 * GParamSpec describes a property name, type, constraints, flags and default value. Property overrides on derived classes are not implemented.
 */
/* --- GParamSpec --- */
typedef struct _GParamSpecClass GParamSpecClass;
/**
 * GParamFlags:
 * @G_PARAM_READABLE: The property can be read.
 * @G_PARAM_WRITABLE: The property can be written.
 * @G_PARAM_READWRITE: The property can be read and written.
 * @G_PARAM_CONSTRUCT: The property is set during object construction.
 * @G_PARAM_CONSTRUCT_ONLY: The property can only be set during construction.
 * @G_PARAM_LAX_VALIDATION: Use lax value validation.
 * @G_PARAM_STATIC_NAME: The name string is static.
 * @G_PARAM_STATIC_NICK: The nick string is static.
 * @G_PARAM_STATIC_BLURB: The blurb string is static.
 * @G_PARAM_EXPLICIT_NOTIFY: Notify changes only through explicit notification.
 * @G_PARAM_DEPRECATED: The property is deprecated.
 *
 * Flags describing the behavior of a #GParamSpec.
 */
typedef enum {
	G_PARAM_READABLE = 1 << 0,
	G_PARAM_WRITABLE = 1 << 1,
	G_PARAM_READWRITE = (3 << 0),
	G_PARAM_CONSTRUCT = 1 << 2,
	G_PARAM_CONSTRUCT_ONLY = 1 << 3,
	G_PARAM_LAX_VALIDATION = 1 << 4,
	G_PARAM_STATIC_NAME = 1 << 5,
	G_PARAM_STATIC_NICK = 1 << 6,
	G_PARAM_STATIC_BLURB = 1 << 7,
	G_PARAM_EXPLICIT_NOTIFY = 1 << 30,
	G_PARAM_DEPRECATED = (gint)(1u << 31)
} GParamFlags;

/**
 * GParamSpec:
 * @g_type_instance: the parent instance structure
 * @name: the name
 * @flags: the parameter or property flags
 * @value_type: the #GType of values described by the parameter
 * @owner_type: the #GType owning the parameter
 * @param_id: the numeric parameter ID
 * @_nick: internal display nickname string
 * @_blurb: internal description string
 * @_default_value: internal default #GValue pointer
 * @_ref_count: internal reference count
 * @_floating: whether the parameter has a floating reference
 * @_installed: whether the parameter is installed on a class
 *
 * The #GParamSpec structure describes a property parameter and its constraints.
 */
struct _GParamSpec {
	GTypeInstance g_type_instance;
	const gchar *name;
	GParamFlags flags;
	GType value_type;
	GType owner_type;
	guint param_id;
	gchar *_nick;
	gchar *_blurb;
	gpointer _default_value; /* GValue* for defaults */
	gint _ref_count;
	gboolean _floating;
	gboolean _installed;
	gpointer _qdata;
};

/**
 * GParamSpecClass:
 * @g_type_class: the parent class structure
 * @value_type: the #GType of values described by the parameter
 * @finalize: virtual finalize method
 *
 * The #GParamSpecClass class structure is the base for parameter specification classes.
 */
struct _GParamSpecClass {
	GTypeClass g_type_class;
	GType value_type;
	void (*finalize)(GParamSpec *pspec);
	void (*value_set_default)(GParamSpec *pspec, GValue *value);
	gboolean (*value_validate)(GParamSpec *pspec, GValue *value);
	gint (*values_cmp)(GParamSpec *pspec, const GValue *value1, const GValue *value2);
	gboolean (*value_is_valid)(GParamSpec *pspec, const GValue *value);
	gpointer dummy[3];
};

typedef struct _GParamSpecBoolean GParamSpecBoolean;
typedef struct _GParamSpecInt GParamSpecInt;
typedef struct _GParamSpecUInt GParamSpecUInt;
typedef struct _GParamSpecUnichar GParamSpecUnichar;
typedef struct _GParamSpecLong GParamSpecLong;
typedef struct _GParamSpecULong GParamSpecULong;
typedef struct _GParamSpecInt64 GParamSpecInt64;
typedef struct _GParamSpecUInt64 GParamSpecUInt64;
typedef struct _GParamSpecFloat GParamSpecFloat;
typedef struct _GParamSpecDouble GParamSpecDouble;
typedef struct _GParamSpecString GParamSpecString;
typedef struct _GParamSpecObject GParamSpecObject;
typedef struct _GParamSpecBoxed GParamSpecBoxed;
typedef struct _GParamSpecPointer GParamSpecPointer;
typedef struct _GParamSpecParam GParamSpecParam;
typedef struct _GParamSpecGType GParamSpecGType;

/**
 * GParamSpecBoolean:
 * @parent_instance: the parent instance structure
 * @default_value: the default value
 *
 * A #GParamSpec subclass for boolean properties.
 */
struct _GParamSpecBoolean { GParamSpec parent_instance; gboolean default_value; };
/**
 * GParamSpecInt:
 *
 * A #GParamSpec subclass for signed integer properties.
 */
struct _GParamSpecInt { GParamSpec parent_instance; gint minimum, maximum, default_value; };
/**
 * GParamSpecUInt:
 *
 * A #GParamSpec subclass for unsigned integer properties.
 */
struct _GParamSpecUInt { GParamSpec parent_instance; guint minimum, maximum, default_value; };
/**
 * GParamSpecUnichar:
 * @parent_instance: private #GParamSpec portion
 * @default_value: default unichar value
 *
 * A #GParamSpec subclass for unichar properties (value type #G_TYPE_UINT).
 */
struct _GParamSpecUnichar { GParamSpec parent_instance; gunichar default_value; };
/**
 * GParamSpecLong:
 *
 * A #GParamSpec subclass for signed long properties.
 */
struct _GParamSpecLong { GParamSpec parent_instance; glong minimum, maximum, default_value; };
/**
 * GParamSpecULong:
 *
 * A #GParamSpec subclass for unsigned long properties.
 */
struct _GParamSpecULong { GParamSpec parent_instance; gulong minimum, maximum, default_value; };
/**
 * GParamSpecInt64:
 *
 * A #GParamSpec subclass for 64-bit signed integer properties.
 */
struct _GParamSpecInt64 { GParamSpec parent_instance; gint64 minimum, maximum, default_value; };
/**
 * GParamSpecUInt64:
 *
 * A #GParamSpec subclass for 64-bit unsigned integer properties.
 */
struct _GParamSpecUInt64 { GParamSpec parent_instance; guint64 minimum, maximum, default_value; };
/**
 * GParamSpecFloat:
 *
 * A #GParamSpec subclass for single-precision float properties.
 */
struct _GParamSpecFloat { GParamSpec parent_instance; gfloat minimum, maximum, default_value, epsilon; };
/**
 * GParamSpecDouble:
 *
 * A #GParamSpec subclass for double-precision float properties.
 */
struct _GParamSpecDouble { GParamSpec parent_instance; gdouble minimum, maximum, default_value, epsilon; };
/**
 * GParamSpecString:
 *
 * A #GParamSpec subclass for string properties.
 */
struct _GParamSpecString { GParamSpec parent_instance; gchar *default_value; gchar *cset_first, *cset_nth; gchar substitutor; };
/**
 * GParamSpecObject:
 * @parent_instance: the parent instance structure
 *
 * A #GParamSpec subclass for object properties.
 */
struct _GParamSpecObject { GParamSpec parent_instance; GType object_type; };
/**
 * GParamSpecBoxed:
 * @parent_instance: the parent instance structure
 *
 * A #GParamSpec subclass for boxed-type properties.
 */
struct _GParamSpecBoxed { GParamSpec parent_instance; };
/**
 * GParamSpecPointer:
 * @parent_instance: the parent instance structure
 *
 * A #GParamSpec subclass for raw pointer properties.
 */
struct _GParamSpecPointer { GParamSpec parent_instance; };
/**
 * GParamSpecParam:
 * @parent_instance: the parent instance structure
 *
 * A #GParamSpec subclass describing #GParamSpec properties.
 */
struct _GParamSpecParam { GParamSpec parent_instance; };
/**
 * GParamSpecGType:
 * @parent_instance: the parent instance structure.
 *
 * A #GParamSpec subclass for #GType properties.
 */
struct _GParamSpecGType { GParamSpec parent_instance; GType is_a_type; };
typedef struct _GParamSpecVariant GParamSpecVariant;
struct _GParamSpecVariant {
	GParamSpec parent_instance;
	GVariantType *type;
	GVariant *default_value;
};
typedef struct _GParamSpecEnum GParamSpecEnum;
typedef struct _GParamSpecFlags GParamSpecFlags;
struct _GParamSpecEnum {
	GParamSpec parent_instance;
	GEnumClass *enum_class;
	gint default_value;
};
struct _GParamSpecFlags {
	GParamSpec parent_instance;
	GFlagsClass *flags_class;
	guint default_value;
};

/**
 * G_PARAM_SPEC:
 * @pspec: a #GParamSpec.
 *
 * Casts @pspec to #GParamSpec.
 */
_GLIB_EXTERN GType *g_param_spec_types;
#define G_TYPE_PARAM_CHAR (g_param_spec_types[0])
#define G_TYPE_PARAM_UCHAR (g_param_spec_types[1])
#define G_TYPE_PARAM_BOOLEAN (g_param_spec_types[2])
#define G_TYPE_PARAM_INT (g_param_spec_types[3])
#define G_TYPE_PARAM_UINT (g_param_spec_types[4])
#define G_TYPE_PARAM_LONG (g_param_spec_types[5])
#define G_TYPE_PARAM_ULONG (g_param_spec_types[6])
#define G_TYPE_PARAM_INT64 (g_param_spec_types[7])
#define G_TYPE_PARAM_UINT64 (g_param_spec_types[8])
#define G_TYPE_PARAM_UNICHAR (g_param_spec_types[9])
#define G_TYPE_PARAM_ENUM (g_param_spec_types[10])
#define G_TYPE_PARAM_FLAGS (g_param_spec_types[11])
#define G_TYPE_PARAM_FLOAT (g_param_spec_types[12])
#define G_TYPE_PARAM_DOUBLE (g_param_spec_types[13])
#define G_TYPE_PARAM_STRING (g_param_spec_types[14])
#define G_TYPE_PARAM_PARAM (g_param_spec_types[15])
#define G_TYPE_PARAM_BOXED (g_param_spec_types[16])
#define G_TYPE_PARAM_POINTER (g_param_spec_types[17])
#define G_TYPE_PARAM_VALUE_ARRAY (g_param_spec_types[18])
#define G_TYPE_PARAM_OBJECT (g_param_spec_types[19])
#define G_TYPE_PARAM_OVERRIDE (g_param_spec_types[20])
#define G_TYPE_PARAM_GTYPE (g_param_spec_types[21])
#define G_TYPE_PARAM_VARIANT (g_param_spec_types[22])
#define G_PARAM_SPEC(pspec) ((GParamSpec *)(pspec))
/**
 * G_IS_PARAM_SPEC:
 * @pspec: a #GParamSpec.
 *
 * Checks whether @pspec is a valid #GParamSpec.
 */
#define G_IS_PARAM_SPEC(pspec) ((pspec) != NULL && ((GParamSpec *)(pspec))->name != NULL)
/**
 * G_PARAM_SPEC_VALUE_TYPE:
 * @pspec: a #GParamSpec.
 *
 * Returns the value type of a #GParamSpec.
 */
#define G_PARAM_SPEC_VALUE_TYPE(pspec) (G_PARAM_SPEC(pspec)->value_type)
/**
 * G_PARAM_SPEC_BOOLEAN:
 * @pspec: a #GParamSpec.
 *
 * Casts @pspec to the corresponding #GParamSpec subtype.
 */
#define G_PARAM_SPEC_BOOLEAN(pspec) ((GParamSpecBoolean *)(pspec))
/**
 * G_PARAM_SPEC_INT:
 * @pspec: a #GParamSpec.
 *
 * Casts @pspec to the corresponding #GParamSpec subtype.
 */
#define G_PARAM_SPEC_INT(pspec) ((GParamSpecInt *)(pspec))
/**
 * G_PARAM_SPEC_UINT:
 * @pspec: a #GParamSpec.
 *
 * Casts @pspec to the corresponding #GParamSpec subtype.
 */
#define G_PARAM_SPEC_UINT(pspec) ((GParamSpecUInt *)(pspec))
/**
 * G_PARAM_SPEC_UNICHAR:
 * @pspec: a #GParamSpec
 *
 * Casts @pspec to #GParamSpecUnichar.
 */
#define G_PARAM_SPEC_UNICHAR(pspec) ((GParamSpecUnichar *)(pspec))
/**
 * G_PARAM_SPEC_LONG:
 * @pspec: a #GParamSpec.
 *
 * Casts @pspec to the corresponding #GParamSpec subtype.
 */
#define G_PARAM_SPEC_LONG(pspec) ((GParamSpecLong *)(pspec))
/**
 * G_PARAM_SPEC_ULONG:
 * @pspec: a #GParamSpec.
 *
 * Casts @pspec to the corresponding #GParamSpec subtype.
 */
#define G_PARAM_SPEC_ULONG(pspec) ((GParamSpecULong *)(pspec))
/**
 * G_PARAM_SPEC_INT64:
 * @pspec: a #GParamSpec.
 *
 * Casts @pspec to the corresponding #GParamSpec subtype.
 */
#define G_PARAM_SPEC_INT64(pspec) ((GParamSpecInt64 *)(pspec))
/**
 * G_PARAM_SPEC_UINT64:
 * @pspec: a #GParamSpec.
 *
 * Casts @pspec to the corresponding #GParamSpec subtype.
 */
#define G_PARAM_SPEC_UINT64(pspec) ((GParamSpecUInt64 *)(pspec))
/**
 * G_PARAM_SPEC_FLOAT:
 * @pspec: a #GParamSpec.
 *
 * Casts @pspec to the corresponding #GParamSpec subtype.
 */
#define G_PARAM_SPEC_FLOAT(pspec) ((GParamSpecFloat *)(pspec))
/**
 * G_PARAM_SPEC_DOUBLE:
 * @pspec: a #GParamSpec.
 *
 * Casts @pspec to the corresponding #GParamSpec subtype.
 */
#define G_PARAM_SPEC_DOUBLE(pspec) ((GParamSpecDouble *)(pspec))
/**
 * G_PARAM_SPEC_STRING:
 * @pspec: a #GParamSpec.
 *
 * Casts @pspec to the corresponding #GParamSpec subtype.
 */
#define G_PARAM_SPEC_STRING(pspec) ((GParamSpecString *)(pspec))
/**
 * G_PARAM_SPEC_OBJECT:
 * @pspec: a #GParamSpec.
 *
 * Casts @pspec to the corresponding #GParamSpec subtype.
 */
#define G_PARAM_SPEC_OBJECT(pspec) ((GParamSpecObject *)(pspec))
/**
 * G_PARAM_SPEC_BOXED:
 * @pspec: a #GParamSpec.
 *
 * Casts @pspec to the corresponding #GParamSpec subtype.
 */
#define G_PARAM_SPEC_BOXED(pspec) ((GParamSpecBoxed *)(pspec))
/**
 * G_PARAM_SPEC_POINTER:
 * @pspec: a #GParamSpec.
 *
 * Casts @pspec to the corresponding #GParamSpec subtype.
 */
#define G_PARAM_SPEC_POINTER(pspec) ((GParamSpecPointer *)(pspec))
/**
 * G_PARAM_SPEC_PARAM:
 * @pspec: a #GParamSpec.
 *
 * Casts @pspec to the corresponding #GParamSpec subtype.
 */
#define G_PARAM_SPEC_PARAM(pspec) ((GParamSpecParam *)(pspec))
/**
 * G_PARAM_SPEC_GTYPE:
 * @pspec: a #GParamSpec.
 *
 * Casts @pspec to #GParamSpecGType.
 */
#define G_PARAM_SPEC_GTYPE(pspec) ((GParamSpecGType *)(pspec))
/**
 * G_IS_PARAM_SPEC_BOOLEAN:
 * @pspec: a #GParamSpec.
 *
 * Checks whether the given pointer is a #GParamSpecBoolean instance.
 */
#define G_IS_PARAM_SPEC_BOOLEAN(pspec) (G_PARAM_SPEC_VALUE_TYPE(pspec) == G_TYPE_BOOLEAN)
/**
 * G_IS_PARAM_SPEC_INT:
 * @pspec: a #GParamSpec.
 *
 * Checks whether the given pointer is a #GParamSpecInt instance.
 */
#define G_IS_PARAM_SPEC_INT(pspec) (G_PARAM_SPEC_VALUE_TYPE(pspec) == G_TYPE_INT)
/**
 * G_IS_PARAM_SPEC_UINT:
 * @pspec: a #GParamSpec.
 *
 * Checks whether the given pointer is a #GParamSpecUint instance.
 */
#define G_IS_PARAM_SPEC_UINT(pspec) (G_PARAM_SPEC_VALUE_TYPE(pspec) == G_TYPE_UINT)
/**
 * G_IS_PARAM_SPEC_UNICHAR:
 * @pspec: a #GParamSpec
 *
 * Checks whether @pspec is a unichar property spec. DTK stores unichar
 * specs with #G_TYPE_UINT and cannot distinguish them from uint specs via
 * the type id alone, so this macro checks the value type.
 */
#define G_IS_PARAM_SPEC_UNICHAR(pspec) (G_PARAM_SPEC_VALUE_TYPE(pspec) == G_TYPE_UINT)
/**
 * G_IS_PARAM_SPEC_DOUBLE:
 * @pspec: a #GParamSpec.
 *
 * Checks whether the given pointer is a #GParamSpecDouble instance.
 */
#define G_IS_PARAM_SPEC_DOUBLE(pspec) (G_PARAM_SPEC_VALUE_TYPE(pspec) == G_TYPE_DOUBLE)
/**
 * G_IS_PARAM_SPEC_STRING:
 * @pspec: a #GParamSpec.
 *
 * Checks whether the given pointer is a #GParamSpecString instance.
 */
#define G_IS_PARAM_SPEC_STRING(pspec) (G_PARAM_SPEC_VALUE_TYPE(pspec) == G_TYPE_STRING)
/**
 * G_IS_PARAM_SPEC_OBJECT:
 * @pspec: a #GParamSpec.
 *
 * Checks whether the given pointer is a #GParamSpecObject instance.
 */
#define G_IS_PARAM_SPEC_OBJECT(pspec) (G_PARAM_SPEC_VALUE_TYPE(pspec) == G_TYPE_OBJECT)
/**
 * G_IS_PARAM_SPEC_GTYPE:
 * @pspec: a #GParamSpec.
 *
 * Checks whether @pspec is a #GParamSpecGType.
 */
#define G_IS_PARAM_SPEC_GTYPE(pspec) (G_PARAM_SPEC_VALUE_TYPE(pspec) == G_TYPE_GTYPE)
#define G_PARAM_SPEC_VARIANT(pspec) ((GParamSpecVariant *)(pspec))
#define G_IS_PARAM_SPEC_VARIANT(pspec) (G_PARAM_SPEC_VALUE_TYPE(pspec) == G_TYPE_VARIANT)
#define G_PARAM_SPEC_ENUM(pspec) ((GParamSpecEnum *)(pspec))
#define G_IS_PARAM_SPEC_ENUM(pspec) (G_PARAM_SPEC_VALUE_TYPE(pspec) != 0 && \
	G_TYPE_FUNDAMENTAL(G_PARAM_SPEC_VALUE_TYPE(pspec)) == G_TYPE_ENUM)
#define G_PARAM_SPEC_FLAGS(pspec) ((GParamSpecFlags *)(pspec))
#define G_IS_PARAM_SPEC_FLAGS(pspec) (G_PARAM_SPEC_VALUE_TYPE(pspec) != 0 && \
	G_TYPE_FUNDAMENTAL(G_PARAM_SPEC_VALUE_TYPE(pspec)) == G_TYPE_FLAGS)

/**
 * g_param_spec_ref:
 * @pspec: a #GParamSpec.
 *
 * Increments the reference count of @pspec.
 *
 * Returns: (transfer full): the same #GParamSpec with an increased reference count.
 */
_GLIB_EXTERN GParamSpec *g_param_spec_ref(GParamSpec *pspec);
/**
 * g_param_spec_unref:
 * @pspec: a #GParamSpec.
 *
 * Decrements the reference count of @pspec and frees it at zero.
 */
_GLIB_EXTERN void g_param_spec_unref(GParamSpec *pspec);
/**
 * g_param_spec_sink:
 * @pspec: a #GParamSpec.
 *
 * Removes the floating reference from @pspec.
 */
_GLIB_EXTERN void g_param_spec_sink(GParamSpec *pspec);
/**
 * g_param_spec_ref_sink:
 * @pspec: a #GParamSpec.
 *
 * Takes ownership of a floating @pspec or increments its reference count.
 *
 * Returns: (transfer full): the same #GParamSpec with a sink reference.
 *
 * Since: 2.10
 */
_GLIB_EXTERN GParamSpec *g_param_spec_ref_sink(GParamSpec *pspec);
/**
 * g_param_spec_get_name:
 * @pspec: a #GParamSpec.
 *
 * Returns the name of @pspec.
 *
 * Returns: (transfer none): a string.
 */
_GLIB_EXTERN const gchar *g_param_spec_get_name(GParamSpec *pspec);
/**
 * g_param_spec_get_nick:
 * @pspec: a #GParamSpec.
 *
 * Returns the display nickname of @pspec.
 *
 * Returns: (transfer none): a string.
 */
_GLIB_EXTERN const gchar *g_param_spec_get_nick(GParamSpec *pspec);
/**
 * g_param_spec_get_blurb:
 * @pspec: a #GParamSpec.
 *
 * Returns the description of @pspec.
 *
 * Returns: (transfer none nullable): a string, or %NULL.
 */
_GLIB_EXTERN const gchar *g_param_spec_get_blurb(GParamSpec *pspec);
/**
 * g_param_spec_get_flags:
 * @pspec: a #GParamSpec.
 *
 * Returns the #GParamFlags of @pspec.
 *
 * Returns: a #GParamFlags value.
 *
 * Since: 2.90
 */
_GLIB_EXTERN GParamFlags g_param_spec_get_flags(GParamSpec *pspec);
/**
 * g_param_spec_get_value_type:
 * @pspec: a #GParamSpec.
 *
 * Returns the value type of @pspec.
 *
 * Returns: the #GType.
 *
 * Since: 2.90
 */
_GLIB_EXTERN GType g_param_spec_get_value_type(GParamSpec *pspec);
/**
 * g_param_spec_get_owner_type:
 * @pspec: a #GParamSpec.
 *
 * Returns the owner #GType of @pspec.
 *
 * Returns: the #GType.
 *
 * Since: 2.90
 */
_GLIB_EXTERN GType g_param_spec_get_owner_type(GParamSpec *pspec);
/**
 * g_param_spec_get_default_value:
 * @pspec: a #GParamSpec.
 *
 * Returns the default value of @pspec.
 *
 * Returns: (transfer none): a #GValue.
 *
 * Since: 2.38
 */
_GLIB_EXTERN const GValue *g_param_spec_get_default_value(GParamSpec *pspec);
/**
 * g_param_value_defaults:
 * @pspec: a #GParamSpec.
 * @value: a value.
 *
 * Checks whether @value equals the default value of @pspec.
 *
 * Returns: `TRUE` on success, `FALSE` otherwise.
 */
_GLIB_EXTERN gboolean g_param_value_defaults(GParamSpec *pspec, const GValue *value);
/**
 * g_param_value_validate:
 * @pspec: a #GParamSpec.
 * @value: a value.
 *
 * Validates @value against the constraints of @pspec.
 *
 * Returns: `TRUE` on success, `FALSE` otherwise.
 */
_GLIB_EXTERN gboolean g_param_value_validate(GParamSpec *pspec, GValue *value);
_GLIB_EXTERN gboolean g_param_value_is_valid(GParamSpec *pspec, const GValue *value);
_GLIB_EXTERN gboolean g_param_value_convert(GParamSpec *pspec, const GValue *src_value,
					    GValue *dest_value, gboolean strict_validation);
_GLIB_EXTERN gint g_param_values_cmp(GParamSpec *pspec, const GValue *value1,
				     const GValue *value2);
_GLIB_EXTERN void g_param_value_set_default(GParamSpec *pspec, GValue *value);
/**
 * g_param_spec_is_valid_name:
 * @name: the canonical name of the property
 *
 * Validates a property name for a #GParamSpec.
 *
 * Returns: %TRUE if @name is valid
 */
_GLIB_EXTERN gboolean g_param_spec_is_valid_name(const gchar *name);
_GLIB_EXTERN gpointer g_param_spec_internal(GType param_type, const gchar *name,
					    const gchar *nick, const gchar *blurb,
					    GParamFlags flags);
typedef struct _GParamSpecTypeInfo GParamSpecTypeInfo;
struct _GParamSpecTypeInfo {
	guint16 instance_size;
	guint16 n_preallocs;
	void (*instance_init)(GParamSpec *pspec);
	GType value_type;
	void (*finalize)(GParamSpec *pspec);
	void (*value_set_default)(GParamSpec *pspec, GValue *value);
	gboolean (*value_validate)(GParamSpec *pspec, GValue *value);
	gint (*values_cmp)(GParamSpec *pspec, const GValue *value1, const GValue *value2);
};
_GLIB_EXTERN GType g_param_type_register_static(const gchar *name,
						const GParamSpecTypeInfo *pspec_info);
_GLIB_EXTERN gpointer g_param_spec_get_qdata(GParamSpec *pspec, GQuark quark);
_GLIB_EXTERN void g_param_spec_set_qdata(GParamSpec *pspec, GQuark quark, gpointer data);
_GLIB_EXTERN void g_param_spec_set_qdata_full(GParamSpec *pspec, GQuark quark,
					      gpointer data, GDestroyNotify destroy);
_GLIB_EXTERN gpointer g_param_spec_steal_qdata(GParamSpec *pspec, GQuark quark);

/**
 * g_param_spec_boolean:
 * @name: a name.
 * @nick: (nullable): a string.
 * @blurb: (nullable): a string.
 * @default_value: the default value.
 * @flags: a set of flags.
 *
 * Creates a new #GParamSpec for boolean values.
 *
 * Returns: (transfer full): a newly allocated #GParamSpec.
 */
_GLIB_EXTERN GParamSpec *g_param_spec_boolean(const gchar *name, const gchar *nick,
					      const gchar *blurb, gboolean default_value,
					      GParamFlags flags);
/**
 * g_param_spec_char:
 * @name: a name.
 * @nick: (nullable): a string.
 * @blurb: (nullable): a string.
 * @minimum: the minimum allowed value.
 * @maximum: the maximum allowed value.
 * @default_value: the default value.
 * @flags: a set of flags.
 *
 * Creates a new #GParamSpec for char values.
 *
 * Returns: (transfer full): a newly allocated #GParamSpec.
 */
_GLIB_EXTERN GParamSpec *g_param_spec_char(const gchar *name, const gchar *nick,
					   const gchar *blurb, gint8 minimum, gint8 maximum,
					   gint8 default_value, GParamFlags flags);
/**
 * g_param_spec_uchar:
 * @name: a name.
 * @nick: (nullable): a string.
 * @blurb: (nullable): a string.
 * @minimum: the minimum allowed value.
 * @maximum: the maximum allowed value.
 * @default_value: the default value.
 * @flags: a set of flags.
 *
 * Creates a new #GParamSpec for unsigned char values.
 *
 * Returns: (transfer full): a newly allocated #GParamSpec.
 */
_GLIB_EXTERN GParamSpec *g_param_spec_uchar(const gchar *name, const gchar *nick,
					    const gchar *blurb, guint8 minimum, guint8 maximum,
					    guint8 default_value, GParamFlags flags);
_GLIB_EXTERN GParamSpec *g_param_spec_unichar(const gchar *name, const gchar *nick,
					      const gchar *blurb, gunichar default_value,
					      GParamFlags flags);
/**
 * g_param_spec_int:
 * @name: a name.
 * @nick: (nullable): a string.
 * @blurb: (nullable): a string.
 * @minimum: the minimum allowed value.
 * @maximum: the maximum allowed value.
 * @default_value: the default value.
 * @flags: a set of flags.
 *
 * Creates a new #GParamSpec for int values.
 *
 * Returns: (transfer full): a newly allocated #GParamSpec.
 */
_GLIB_EXTERN GParamSpec *g_param_spec_int(const gchar *name, const gchar *nick,
					  const gchar *blurb, gint minimum, gint maximum,
					  gint default_value, GParamFlags flags);
/**
 * g_param_spec_uint:
 * @name: a name.
 * @nick: (nullable): a string.
 * @blurb: (nullable): a string.
 * @minimum: the minimum allowed value.
 * @maximum: the maximum allowed value.
 * @default_value: the default value.
 * @flags: a set of flags.
 *
 * Creates a new #GParamSpec for unsigned int values.
 *
 * Returns: (transfer full): a newly allocated #GParamSpec.
 */
_GLIB_EXTERN GParamSpec *g_param_spec_uint(const gchar *name, const gchar *nick,
					   const gchar *blurb, guint minimum, guint maximum,
					   guint default_value, GParamFlags flags);
/**
 * g_param_spec_long:
 * @name: a name.
 * @nick: (nullable): a string.
 * @blurb: (nullable): a string.
 * @minimum: the minimum allowed value.
 * @maximum: the maximum allowed value.
 * @default_value: the default value.
 * @flags: a set of flags.
 *
 * Creates a new #GParamSpec for long values.
 *
 * Returns: (transfer full): a newly allocated #GParamSpec.
 */
_GLIB_EXTERN GParamSpec *g_param_spec_long(const gchar *name, const gchar *nick,
					   const gchar *blurb, glong minimum, glong maximum,
					   glong default_value, GParamFlags flags);
/**
 * g_param_spec_ulong:
 * @name: a name.
 * @nick: (nullable): a string.
 * @blurb: (nullable): a string.
 * @minimum: the minimum allowed value.
 * @maximum: the maximum allowed value.
 * @default_value: the default value.
 * @flags: a set of flags.
 *
 * Creates a new #GParamSpec for unsigned long values.
 *
 * Returns: (transfer full): a newly allocated #GParamSpec.
 */
_GLIB_EXTERN GParamSpec *g_param_spec_ulong(const gchar *name, const gchar *nick,
					    const gchar *blurb, gulong minimum, gulong maximum,
					    gulong default_value, GParamFlags flags);
/**
 * g_param_spec_int64:
 * @name: a name.
 * @nick: (nullable): a string.
 * @blurb: (nullable): a string.
 * @minimum: the minimum allowed value.
 * @maximum: the maximum allowed value.
 * @default_value: the default value.
 * @flags: a set of flags.
 *
 * Creates a new #GParamSpec for 64-bit signed integer values.
 *
 * Returns: (transfer full): a newly allocated #GParamSpec.
 */
_GLIB_EXTERN GParamSpec *g_param_spec_int64(const gchar *name, const gchar *nick,
					    const gchar *blurb, gint64 minimum, gint64 maximum,
					    gint64 default_value, GParamFlags flags);
/**
 * g_param_spec_uint64:
 * @name: a name.
 * @nick: (nullable): a string.
 * @blurb: (nullable): a string.
 * @minimum: the minimum allowed value.
 * @maximum: the maximum allowed value.
 * @default_value: the default value.
 * @flags: a set of flags.
 *
 * Creates a new #GParamSpec for 64-bit unsigned integer values.
 *
 * Returns: (transfer full): a newly allocated #GParamSpec.
 */
_GLIB_EXTERN GParamSpec *g_param_spec_uint64(const gchar *name, const gchar *nick,
					     const gchar *blurb, guint64 minimum, guint64 maximum,
					     guint64 default_value, GParamFlags flags);
/**
 * g_param_spec_float:
 * @name: a name.
 * @nick: (nullable): a string.
 * @blurb: (nullable): a string.
 * @minimum: the minimum allowed value.
 * @maximum: the maximum allowed value.
 * @default_value: the default value.
 * @flags: a set of flags.
 *
 * Creates a new #GParamSpec for float values.
 *
 * Returns: (transfer full): a newly allocated #GParamSpec.
 */
_GLIB_EXTERN GParamSpec *g_param_spec_float(const gchar *name, const gchar *nick,
					    const gchar *blurb, gfloat minimum, gfloat maximum,
					    gfloat default_value, GParamFlags flags);
/**
 * g_param_spec_double:
 * @name: a name.
 * @nick: (nullable): a string.
 * @blurb: (nullable): a string.
 * @minimum: the minimum allowed value.
 * @maximum: the maximum allowed value.
 * @default_value: the default value.
 * @flags: a set of flags.
 *
 * Creates a new #GParamSpec for double values.
 *
 * Returns: (transfer full): a newly allocated #GParamSpec.
 */
_GLIB_EXTERN GParamSpec *g_param_spec_double(const gchar *name, const gchar *nick,
					     const gchar *blurb, gdouble minimum, gdouble maximum,
					     gdouble default_value, GParamFlags flags);
/**
 * g_param_spec_string:
 * @name: a name.
 * @nick: (nullable): a string.
 * @blurb: (nullable): a string.
 * @default_value: (nullable): the default value.
 * @flags: a set of flags.
 *
 * Creates a new #GParamSpec for string values.
 *
 * Returns: (transfer full): a newly allocated #GParamSpec.
 */
_GLIB_EXTERN GParamSpec *g_param_spec_string(const gchar *name, const gchar *nick,
					     const gchar *blurb, const gchar *default_value,
					     GParamFlags flags);
/**
 * g_param_spec_object:
 * @name: a name.
 * @nick: (nullable): a string.
 * @blurb: (nullable): a string.
 * @object_type: the object #GType.
 * @flags: a set of flags.
 *
 * Creates a new #GParamSpec for object values.
 *
 * Returns: (transfer full): a newly allocated #GParamSpec.
 */
_GLIB_EXTERN GParamSpec *g_param_spec_object(const gchar *name, const gchar *nick,
					     const gchar *blurb, GType object_type,
					     GParamFlags flags);
/**
 * g_param_spec_pointer:
 * @name: a name.
 * @nick: (nullable): a string.
 * @blurb: (nullable): a string.
 * @flags: a set of flags.
 *
 * Creates a new #GParamSpec for pointer values.
 *
 * Returns: (transfer full): a newly allocated #GParamSpec.
 */
_GLIB_EXTERN GParamSpec *g_param_spec_pointer(const gchar *name, const gchar *nick,
					      const gchar *blurb, GParamFlags flags);
/**
 * g_param_spec_boxed:
 * @name: a name.
 * @nick: (nullable): a string.
 * @blurb: (nullable): a string.
 * @boxed_type: the boxed #GType.
 * @flags: a set of flags.
 *
 * Creates a new #GParamSpec for boxed values.
 *
 * Returns: (transfer full): a newly allocated #GParamSpec.
 */
_GLIB_EXTERN GParamSpec *g_param_spec_boxed(const gchar *name, const gchar *nick,
					    const gchar *blurb, GType boxed_type,
					    GParamFlags flags);
/**
 * g_param_spec_param:
 * @name: a name.
 * @nick: (nullable): a string.
 * @blurb: (nullable): a string.
 * @param_type: the #GParamSpec #GType.
 * @flags: a set of flags.
 *
 * Creates a new #GParamSpec for param spec values.
 *
 * Returns: (transfer full): a newly allocated #GParamSpec.
 */
_GLIB_EXTERN GParamSpec *g_param_spec_param(const gchar *name, const gchar *nick,
					    const gchar *blurb, GType param_type,
					    GParamFlags flags);
/**
 * g_param_spec_gtype:
 * @name: a canonical property name.
 * @nick: (nullable): a display nickname.
 * @blurb: (nullable): a description.
 * @is_a_type: a #GType whose subtypes are allowed, or %G_TYPE_NONE for any type.
 * @flags: a set of #GParamFlags.
 *
 * Creates a new #GParamSpecGType for #GType values.
 *
 * Returns: (transfer full): a newly allocated #GParamSpec.
 */
_GLIB_EXTERN GParamSpec *g_param_spec_gtype(const gchar *name, const gchar *nick,
					    const gchar *blurb, GType is_a_type,
					    GParamFlags flags);
_GLIB_EXTERN GParamSpec *g_param_spec_enum(const gchar *name, const gchar *nick,
					   const gchar *blurb, GType enum_type,
					   gint default_value, GParamFlags flags);
_GLIB_EXTERN GParamSpec *g_param_spec_flags(const gchar *name, const gchar *nick,
					    const gchar *blurb, GType flags_type,
					    guint default_value, GParamFlags flags);
_GLIB_EXTERN GParamSpec *g_param_spec_variant(const gchar *name, const gchar *nick,
					      const gchar *blurb, const GVariantType *type,
					      GVariant *default_value, GParamFlags flags);

/**
 * SECTION:gobject-objects
 * @title: GObject
 * @short_description: Reference-counted objects and properties
 *
 * GObject is the base class for reference-counted objects with properties, signals and notified data. DTK implements the common subset of upstream GObject, including floating references, weak refs, qdata, notify freezing and property bindings.
 */
/* --- GObject --- */
/**
 * GObjectNotify:
 * @object: the object.
 * @pspec: the property specification.
 *
 * Specifies the type of a callback invoked when a property changes.
 */
typedef void (*GObjectNotify)(GObject *object, GParamSpec *pspec);

/**
 * GObject:
 * @g_type_instance: the parent instance structure
 * @ref_count: the reference count
 * @qdata: internal quark-tagged data list
 *
 * The #GObject structure is the base instance type for all GObject classes.
 */
struct _GObject {
	GTypeInstance g_type_instance;
	guint ref_count; /* high bit: floating flag */
	gpointer qdata;  /* internal list of quark-tagged data */
};

/**
 * GObjectClass:
 * @g_type_class: the parent class structure
 * @construct_properties: list of properties set during construction
 * @constructor: virtual constructor function
 * @set_property: virtual property setter
 * @get_property: virtual property getter
 * @dispose: virtual dispose method
 * @finalize: virtual finalize method
 * @dispatch_properties_changed: virtual notification dispatcher
 * @notify: destroy notifier for thread-local data
 * @constructed: virtual constructed method
 * @flags: the parameter or property flags
 *
 * The #GObjectClass structure is the base class structure with virtual methods and property hooks.
 */
struct _GObjectClass {
	GTypeClass g_type_class;
	GSList *construct_properties;
	GObject *(*constructor)(GType type, guint n_construct_properties,
				gpointer construct_properties);
	void (*set_property)(GObject *object, guint property_id, const GValue *value,
			     GParamSpec *pspec);
	void (*get_property)(GObject *object, guint property_id, GValue *value,
			     GParamSpec *pspec);
	void (*dispose)(GObject *object);
	void (*finalize)(GObject *object);
	void (*dispatch_properties_changed)(GObject *object, guint n_pspecs,
					    GParamSpec **pspecs);
	void (*notify)(GObject *object, GParamSpec *pspec);
	void (*constructed)(GObject *object);
	gsize flags;
};

/**
 * GInitiallyUnowned:
 * @parent_instance: the parent instance structure
 *
 * The #GInitiallyUnowned structure is a #GObject whose instances start with a floating reference.
 */
struct _GInitiallyUnowned {
	GObject parent_instance;
};
/**
 * GInitiallyUnownedClass:
 * @parent_class: the parent class structure
 *
 * The #GInitiallyUnownedClass structure is the class structure for #GInitiallyUnowned.
 */
struct _GInitiallyUnownedClass {
	GObjectClass parent_class;
};

/**
 * G_TYPE_INITIALLY_UNOWNED:
 *
 * Returns the #GType of #GInitiallyUnowned.
 */
#define G_TYPE_INITIALLY_UNOWNED (g_initially_unowned_get_type())
/**
 * G_OBJECT:
 * @object: a #GObject.
 *
 * Casts @object to #GObject with runtime checking.
 */
#define G_OBJECT(object) (G_TYPE_CHECK_INSTANCE_CAST((object), G_TYPE_OBJECT, GObject))
/**
 * G_OBJECT_CLASS:
 * @class_: the class pointer.
 *
 * Casts @class_ to #GObjectClass with runtime checking.
 */
#define G_OBJECT_CLASS(class_) (G_TYPE_CHECK_CLASS_CAST((class_), G_TYPE_OBJECT, GObjectClass))
/**
 * G_IS_OBJECT:
 * @object: a #GObject.
 *
 * Checks whether @object is a #GObject.
 */
#define G_IS_OBJECT(object) G_TYPE_CHECK_INSTANCE_TYPE((object), G_TYPE_OBJECT)
/**
 * G_IS_OBJECT_CLASS:
 * @class_: the class pointer.
 *
 * Checks whether @class_ is a #GObjectClass.
 */
#define G_IS_OBJECT_CLASS(class_) G_TYPE_CHECK_CLASS_TYPE((class_), G_TYPE_OBJECT)
/**
 * G_OBJECT_GET_CLASS:
 * @object: a #GObject.
 *
 * Returns the #GObjectClass of @object.
 */
#define G_OBJECT_GET_CLASS(object) (G_TYPE_INSTANCE_GET_CLASS((object), G_TYPE_OBJECT, GObjectClass))
/**
 * G_OBJECT_TYPE:
 * @object: a #GObject.
 *
 * Returns the #GType of @object.
 */
#define G_OBJECT_TYPE(object) (G_TYPE_FROM_INSTANCE(object))
/**
 * G_OBJECT_TYPE_NAME:
 * @object: a #GObject.
 *
 * Returns the type name of @object.
 */
#define G_OBJECT_TYPE_NAME(object) (g_type_name(G_OBJECT_TYPE(object)))
/**
 * G_OBJECT_CLASS_TYPE:
 * @class_: the class pointer.
 *
 * Returns the #GType of @class_.
 */
#define G_OBJECT_CLASS_TYPE(class_) (G_TYPE_FROM_CLASS(class_))
/**
 * G_OBJECT_CLASS_NAME:
 * @class_: the class pointer.
 *
 * Returns the type name of @class_.
 */
#define G_OBJECT_CLASS_NAME(class_) (g_type_name(G_OBJECT_CLASS_TYPE(class_)))
/**
 * G_INITIALLY_UNOWNED:
 * @object: a #GObject.
 *
 * Casts @object to #GInitiallyUnowned.
 */
#define G_INITIALLY_UNOWNED(object) \
	(G_TYPE_CHECK_INSTANCE_CAST((object), G_TYPE_INITIALLY_UNOWNED, GInitiallyUnowned))
/**
 * G_INITIALLY_UNOWNED_CLASS:
 * @class_: the class pointer.
 *
 * Casts @class_ to #GInitiallyUnownedClass.
 */
#define G_INITIALLY_UNOWNED_CLASS(class_) \
	(G_TYPE_CHECK_CLASS_CAST((class_), G_TYPE_INITIALLY_UNOWNED, GInitiallyUnownedClass))
/**
 * G_IS_INITIALLY_UNOWNED:
 * @object: a #GObject.
 *
 * Checks whether @object is #GInitiallyUnowned.
 */
#define G_IS_INITIALLY_UNOWNED(object) G_TYPE_CHECK_INSTANCE_TYPE((object), G_TYPE_INITIALLY_UNOWNED)
/**
 * G_IS_INITIALLY_UNOWNED_CLASS:
 * @class_: the class pointer.
 *
 * Checks whether @class_ is #GInitiallyUnownedClass.
 */
#define G_IS_INITIALLY_UNOWNED_CLASS(class_) \
	G_TYPE_CHECK_CLASS_TYPE((class_), G_TYPE_INITIALLY_UNOWNED)
/**
 * G_INITIALLY_UNOWNED_GET_CLASS:
 * @object: a #GObject.
 *
 * Returns the #GInitiallyUnownedClass of @object.
 */
#define G_INITIALLY_UNOWNED_GET_CLASS(object) \
	(G_TYPE_INSTANCE_GET_CLASS((object), G_TYPE_INITIALLY_UNOWNED, GInitiallyUnownedClass))

/* --- GTypePlugin and GTypeModule --- */
#define G_TYPE_TYPE_PLUGIN (g_type_plugin_get_type())
#define G_TYPE_PLUGIN(inst) (G_TYPE_CHECK_INSTANCE_CAST((inst), G_TYPE_TYPE_PLUGIN, GTypePlugin))
#define G_IS_TYPE_PLUGIN(inst) (G_TYPE_CHECK_INSTANCE_TYPE((inst), G_TYPE_TYPE_PLUGIN))
#define G_TYPE_PLUGIN_GET_CLASS(inst) (G_TYPE_INSTANCE_GET_INTERFACE((inst), G_TYPE_TYPE_PLUGIN, GTypePluginClass))
_GLIB_EXTERN GType g_type_plugin_get_type(void);
_GLIB_EXTERN void g_type_plugin_use(GTypePlugin *plugin);
_GLIB_EXTERN void g_type_plugin_unuse(GTypePlugin *plugin);
_GLIB_EXTERN void g_type_plugin_complete_type_info(GTypePlugin *plugin, GType g_type,
						   GTypeInfo *info, GTypeValueTable *value_table);
_GLIB_EXTERN void g_type_plugin_complete_interface_info(GTypePlugin *plugin,
							GType instance_type,
							GType interface_type,
							GInterfaceInfo *info);
typedef struct _GTypeModule GTypeModule;
typedef struct _GTypeModuleClass GTypeModuleClass;
#define G_TYPE_TYPE_MODULE (g_type_module_get_type())
#define G_TYPE_MODULE(module) (G_TYPE_CHECK_INSTANCE_CAST((module), G_TYPE_TYPE_MODULE, GTypeModule))
#define G_TYPE_MODULE_CLASS(class_) (G_TYPE_CHECK_CLASS_CAST((class_), G_TYPE_TYPE_MODULE, GTypeModuleClass))
#define G_IS_TYPE_MODULE(module) (G_TYPE_CHECK_INSTANCE_TYPE((module), G_TYPE_TYPE_MODULE))
#define G_IS_TYPE_MODULE_CLASS(class_) (G_TYPE_CHECK_CLASS_TYPE((class_), G_TYPE_TYPE_MODULE))
#define G_TYPE_MODULE_GET_CLASS(module) (G_TYPE_INSTANCE_GET_CLASS((module), G_TYPE_TYPE_MODULE, GTypeModuleClass))
struct _GTypeModule {
	GObject parent_instance;
	guint use_count;
	GSList *type_infos;
	GSList *interface_infos;
	gchar *name;
	gpointer priv;
};
struct _GTypeModuleClass {
	GObjectClass parent_class;
	gboolean (*load)(GTypeModule *module);
	void (*unload)(GTypeModule *module);
	void (*reserved1)(void);
	void (*reserved2)(void);
	void (*reserved3)(void);
	void (*reserved4)(void);
};
_GLIB_EXTERN GType g_type_module_get_type(void);
_GLIB_EXTERN gboolean g_type_module_use(GTypeModule *module);
_GLIB_EXTERN void g_type_module_unuse(GTypeModule *module);
_GLIB_EXTERN void g_type_module_set_name(GTypeModule *module, const gchar *name);
_GLIB_EXTERN GType g_type_module_register_type(GTypeModule *module, GType parent_type,
					       const gchar *type_name,
					       const GTypeInfo *type_info, GTypeFlags flags);
_GLIB_EXTERN void g_type_module_add_interface(GTypeModule *module, GType instance_type,
					      GType interface_type,
					      const GInterfaceInfo *interface_info);
_GLIB_EXTERN GType g_type_module_register_enum(GTypeModule *module, const gchar *name,
					       const GEnumValue *const_static_values);
_GLIB_EXTERN GType g_type_module_register_flags(GTypeModule *module, const gchar *name,
						const GFlagsValue *const_static_values);
#define G_IMPLEMENT_INTERFACE_DYNAMIC(TYPE_IFACE, iface_init) { \
	const GInterfaceInfo g_implement_interface_info = { \
		(GInterfaceInitFunc)(void (*)(void))(iface_init), NULL, NULL \
	}; \
	g_type_module_add_interface(type_module, g_define_type_id, TYPE_IFACE, \
				    &g_implement_interface_info); \
}
#define G_ADD_PRIVATE_DYNAMIC(TypeName) { \
	TypeName##_private_offset = sizeof(TypeName##Private); \
}
#define G_DEFINE_DYNAMIC_TYPE_EXTENDED(TypeName, type_name, TYPE_PARENT, flags, CODE) \
	static void type_name##_init(TypeName *self); \
	static void type_name##_class_init(TypeName##Class *klass); \
	static void type_name##_class_finalize(TypeName##Class *klass); \
	static gpointer type_name##_parent_class = NULL; \
	static GType type_name##_type_id = 0; \
	static gint TypeName##_private_offset; \
	static void type_name##_class_intern_init(gpointer klass) \
	{ \
		type_name##_parent_class = g_type_class_peek_parent(klass); \
		if (TypeName##_private_offset != 0) \
			g_type_class_adjust_private_offset(klass, &TypeName##_private_offset); \
		type_name##_class_init((TypeName##Class *)klass); \
	} \
	G_GNUC_UNUSED static inline gpointer type_name##_get_instance_private(TypeName *self) \
	{ return G_STRUCT_MEMBER_P(self, TypeName##_private_offset); } \
	GType type_name##_get_type(void) { return type_name##_type_id; } \
	static void type_name##_register_type(GTypeModule *type_module) { \
		GType g_define_type_id G_GNUC_UNUSED; \
		const GTypeInfo g_define_type_info = { \
			sizeof(TypeName##Class), NULL, NULL, \
			(GClassInitFunc)(void (*)(void))type_name##_class_intern_init, \
			(GClassFinalizeFunc)(void (*)(void))type_name##_class_finalize, \
			NULL, sizeof(TypeName), 0, \
			(GInstanceInitFunc)(void (*)(void))type_name##_init, NULL \
		}; \
		type_name##_type_id = g_type_module_register_type(type_module, TYPE_PARENT, \
			#TypeName, &g_define_type_info, (GTypeFlags)(flags)); \
		g_define_type_id = type_name##_type_id; \
		{ CODE ; } \
	}
#define G_DEFINE_DYNAMIC_TYPE(TN, t_n, T_P) G_DEFINE_DYNAMIC_TYPE_EXTENDED(TN, t_n, T_P, 0, {})
/**
 * G_OBJECT_WARN_INVALID_PROPERTY_ID:
 * @object: a #GObject.
 * @property_id: the property ID.
 * @pspec: a #GParamSpec.
 *
 * Logs a warning about an invalid property ID on @object.
 */
#define G_OBJECT_WARN_INVALID_PROPERTY_ID(object, property_id, pspec) \
	g_warning("%s: invalid property id %u for '%s' of type '%s'", G_STRFUNC, \
		  (guint)(property_id), #pspec, G_OBJECT_TYPE_NAME(object))
/**
 * G_OBJECT_WARN_INVALID_PSPEC:
 * @object: a #GObject.
 * @pname: the property name.
 * @property_id: the property ID.
 * @pspec: a #GParamSpec.
 *
 * Logs a warning about an invalid #GParamSpec on @object.
 */
#define G_OBJECT_WARN_INVALID_PSPEC(object, pname, property_id, pspec) \
	g_warning("%s: invalid pspec for property '%s' of type '%s'", G_STRFUNC, (pname), \
		  G_OBJECT_TYPE_NAME(object))

typedef struct _GObjectConstructParam GObjectConstructParam;
/**
 * GObjectConstructParam:
 * @pspec: the property specification
 * @value: the current hash table value
 *
 * The #GObjectConstructParam structure pairs a property specification with a value during construction.
 */
struct _GObjectConstructParam {
	GParamSpec *pspec;
	GValue *value;
};
typedef struct _GParameter GParameter;
/**
 * GParameter:
 * @name: the name
 * @value: the current hash table value
 *
 * The #GParameter structure holds a property name and #GValue pair.
 */
struct _GParameter {
	const gchar *name;
	GValue value;
};

/**
 * g_object_get_type:
 *
 * Returns the #GType of #GObject.
 *
 * Returns: the #GType of #GObject.
 *
 * Since: 2.90
 */
_GLIB_EXTERN GType g_object_get_type(void) G_GNUC_CONST;
/**
 * g_initially_unowned_get_type:
 *
 * Returns the #GType of #GInitiallyUnowned.
 *
 * Returns: the #GType of #GInitiallyUnowned.
 *
 * Since: 2.90
 */
_GLIB_EXTERN GType g_initially_unowned_get_type(void);
/**
 * g_object_new:
 * @object_type: the object #GType.
 * @first_property_name: a string.
 * @...: additional property name/value pairs terminated by %NULL.
 *
 * Creates a new instance of @object_type with the given properties.
 *
 * Returns: a newly allocated instance of @object_type.
 */
_GLIB_EXTERN gpointer g_object_new(GType object_type, const gchar *first_property_name, ...)
	G_GNUC_NULL_TERMINATED;
/**
 * g_object_new_with_properties:
 * @object_type: the object #GType to instantiate.
 * @n_properties: the number of properties.
 * @names: (array length=n_properties): an array of property names.
 * @values: (array length=n_properties): an array of property values.
 *
 * Creates a new instance of @object_type with an array of properties.
 *
 * Returns: (transfer full): a newly allocated #GObject.
 *
 * Since: 2.54
 */
_GLIB_EXTERN gpointer g_object_newv(GType object_type, guint n_parameters,
				    GParameter *parameters);
_GLIB_EXTERN GObject *g_object_new_with_properties(GType object_type, guint n_properties,
						   const char *names[],
						   const GValue values[]);
/**
 * g_object_new_valist:
 * @object_type: the object #GType.
 * @first_property_name: a string.
 * @var_args: the var args.
 *
 * Creates a new instance of @object_type from a #va_list of properties.
 *
 * Returns: (transfer full): a newly allocated #GObject.
 */
_GLIB_EXTERN GObject *g_object_new_valist(GType object_type, const gchar *first_property_name,
					  va_list var_args);
/**
 * g_object_set:
 * @object: a #GObject.
 * @first_property_name: a string.
 * @...: additional property name/value pairs terminated by %NULL.
 *
 * Sets one or more properties on @object.
 */
_GLIB_EXTERN void g_object_set(gpointer object, const gchar *first_property_name, ...)
	G_GNUC_NULL_TERMINATED;
/**
 * g_object_get:
 * @object: a #GObject.
 * @first_property_name: a string.
 * @...: additional property name/location pairs terminated by %NULL.
 *
 * Gets one or more properties from @object.
 */
_GLIB_EXTERN void g_object_get(gpointer object, const gchar *first_property_name, ...)
	G_GNUC_NULL_TERMINATED;
/**
 * g_object_set_valist:
 * @object: a #GObject.
 * @first_property_name: a string.
 * @var_args: the var args.
 *
 * Sets properties on @object from a #va_list.
 */
_GLIB_EXTERN void g_object_set_valist(GObject *object, const gchar *first_property_name,
				      va_list var_args);
/**
 * g_object_get_valist:
 * @object: a #GObject.
 * @first_property_name: a string.
 * @var_args: the var args.
 *
 * Gets properties from @object into a #va_list.
 */
_GLIB_EXTERN void g_object_get_valist(GObject *object, const gchar *first_property_name,
				      va_list var_args);
/**
 * g_object_set_property:
 * @object: a #GObject.
 * @property_name: the property name.
 * @value: a value.
 *
 * Sets a single property on @object.
 */
_GLIB_EXTERN void g_object_set_property(GObject *object, const gchar *property_name,
					const GValue *value);
/**
 * g_object_get_property:
 * @object: a #GObject.
 * @property_name: the property name.
 * @value: a value.
 *
 * Gets a single property from @object.
 */
_GLIB_EXTERN void g_object_get_property(GObject *object, const gchar *property_name,
					GValue *value);
/**
 * g_object_notify:
 * @object: a #GObject.
 * @property_name: the property name.
 *
 * Emits the ::notify signal for @property_name.
 */
_GLIB_EXTERN void g_object_notify(GObject *object, const gchar *property_name);
/**
 * g_object_notify_by_pspec:
 * @object: a #GObject.
 * @pspec: a #GParamSpec.
 *
 * Emits the ::notify signal for @pspec.
 *
 * Since: 2.26
 */
_GLIB_EXTERN void g_object_notify_by_pspec(GObject *object, GParamSpec *pspec);
/**
 * g_object_freeze_notify:
 * @object: a #GObject.
 *
 * Suspends property change notifications on @object.
 */
_GLIB_EXTERN void g_object_freeze_notify(GObject *object);
/**
 * g_object_thaw_notify:
 * @object: a #GObject.
 *
 * Resumes property change notifications and emits queued notifications.
 */
_GLIB_EXTERN void g_object_thaw_notify(GObject *object);
/**
 * g_object_ref:
 * @object: a #GObject.
 *
 * Increments the reference count of @object.
 *
 * Returns: the same #GObject with an increased reference count.
 */
_GLIB_EXTERN gpointer g_object_ref(gpointer object);
/**
 * g_set_object:
 * @object_ptr: pointer to a #GObject reference.
 * @new_object: (nullable): new object or %NULL.
 *
 * Replaces the object reference at @object_ptr.
 *
 * Returns: %TRUE if @object_ptr was changed.
 */
_GLIB_EXTERN gboolean g_set_object(GObject **object_ptr, GObject *new_object);
#define g_set_object(object_ptr, new_object) \
	(g_set_object)((GObject **)(object_ptr), (GObject *)(new_object))
/**
 * g_object_ref_sink:
 * @object: a #GObject.
 *
 * Takes ownership of a floating @object reference or increments its reference count.
 *
 * Returns: the same #GObject with a sink reference.
 *
 * Since: 2.10
 */
_GLIB_EXTERN gpointer g_object_ref_sink(gpointer object);
/**
 * g_object_take_ref:
 * @object: a #GObject.
 *
 * Takes an existing reference to @object.
 *
 * Returns: the same #GObject.
 *
 * Since: 2.70
 */
_GLIB_EXTERN gpointer g_object_take_ref(gpointer object);
/**
 * g_object_unref:
 * @object: (transfer full): a #GObject.
 *
 * Decrements the reference count of @object and disposes it at zero.
 */
_GLIB_EXTERN void g_object_unref(gpointer object);
/**
 * g_object_is_floating:
 * @object: a #GObject.
 *
 * Checks whether @object has a floating reference.
 *
 * Returns: `TRUE` if @object has a floating reference.
 *
 * Since: 2.10
 */
_GLIB_EXTERN gboolean g_object_is_floating(gpointer object);
/**
 * g_object_force_floating:
 * @object: a #GObject.
 *
 * Marks @object as having a floating reference.
 *
 * Since: 2.10
 */
_GLIB_EXTERN void g_object_force_floating(GObject *object);
/**
 * g_object_run_dispose:
 * @object: a #GObject.
 *
 * Invokes the dispose handler of @object.
 */
_GLIB_EXTERN void g_object_run_dispose(GObject *object);
/**
 * g_object_connect:
 * @object: a #GObject.
 * @signal_spec: the signal specification string.
 * @...: additional signal specifiers terminated by %NULL.
 *
 * Connects @object to a %NULL-terminated list of signal handlers.
 *
 * Returns: @object.
 */
_GLIB_EXTERN gpointer g_object_connect(gpointer object, const gchar *signal_spec, ...)
	G_GNUC_NULL_TERMINATED;
/**
 * g_object_disconnect:
 * @object: a #GObject.
 * @signal_spec: the signal specification string.
 * @...: additional signal specifiers terminated by %NULL.
 *
 * Disconnects signal handlers from @object.
 */
_GLIB_EXTERN void g_object_disconnect(gpointer object, const gchar *signal_spec, ...)
	G_GNUC_NULL_TERMINATED;

/**
 * g_object_class_install_property:
 * @oclass: a #GObjectClass.
 * @property_id: the property ID.
 * @pspec: a #GParamSpec.
 *
 * Installs a property on @oclass.
 */
_GLIB_EXTERN void g_object_class_install_property(GObjectClass *oclass, guint property_id,
						  GParamSpec *pspec);
/**
 * g_object_class_install_properties:
 * @oclass: a #GObjectClass.
 * @n_pspecs: the number of property specifications.
 * @pspecs: (array length=n_pspecs): a #GParamSpec.
 *
 * Installs an array of properties on @oclass.
 *
 * Since: 2.26
 */
_GLIB_EXTERN void g_object_class_install_properties(GObjectClass *oclass, guint n_pspecs,
						    GParamSpec **pspecs);
/**
 * g_object_interface_install_property:
 * @g_iface: an interface vtable.
 * @pspec: the #GParamSpec to install.
 *
 * Installs a property on an interface.
 */
_GLIB_EXTERN void g_object_interface_install_property(gpointer g_iface, GParamSpec *pspec);
/**
 * g_object_interface_find_property:
 * @g_iface: an interface vtable.
 * @property_name: the property name.
 *
 * Finds a property installed on an interface.
 *
 * Returns: (transfer none nullable): the #GParamSpec, or %NULL.
 */
_GLIB_EXTERN GParamSpec *g_object_interface_find_property(gpointer g_iface,
							  const gchar *property_name);
/**
 * g_object_class_find_property:
 * @oclass: a #GObjectClass.
 * @property_name: the property name.
 *
 * Finds a property on @oclass by name.
 *
 * Returns: (transfer none): a #GParamSpec.
 */
_GLIB_EXTERN GParamSpec *g_object_class_find_property(GObjectClass *oclass,
						      const gchar *property_name);
/**
 * g_object_class_list_properties:
 * @oclass: a #GObjectClass.
 * @n_properties: (out) (transfer full): the number of properties.
 *
 * Returns all properties of @oclass.
 *
 * Returns: (transfer container): an array of #GParamSpec pointers.
 */
_GLIB_EXTERN GParamSpec **g_object_class_list_properties(GObjectClass *oclass,
							 guint *n_properties);
/**
 * g_object_class_override_property:
 * @oclass: a #GObjectClass.
 * @property_id: the property ID.
 * @name: a name.
 *
 * Overrides an inherited property on @oclass.
 *
 * Since: 2.4
 */
_GLIB_EXTERN void g_object_class_override_property(GObjectClass *oclass, guint property_id,
						   const gchar *name);

/**
 * GWeakNotify:
 * @data: the data pointer.
 * @where_the_object_was: the finalized object (must not be dereferenced).
 *
 * Specifies the type of a callback invoked when an object with a weak reference is finalized.
 */
typedef void (*GWeakNotify)(gpointer data, GObject *where_the_object_was);
typedef struct _GWeakRef GWeakRef;
/**
 * GWeakRef:
 * @_priv: internal weak reference storage
 *
 * The #GWeakRef structure holds a thread-safe weak reference to a #GObject.
 */
struct _GWeakRef {
	gpointer _priv[2];
};
/**
 * g_object_weak_ref:
 * @object: a #GObject.
 * @notify: a #GDestroyNotify called when the data is no longer needed, or %NULL.
 * @data: (nullable): data passed to the callback.
 *
 * Adds a weak reference callback to @object.
 */
_GLIB_EXTERN void g_object_weak_ref(GObject *object, GWeakNotify notify, gpointer data);
/**
 * g_object_weak_unref:
 * @object: a #GObject.
 * @notify: a #GDestroyNotify called when the data is no longer needed, or %NULL.
 * @data: (nullable): data passed to the callback.
 *
 * Removes a weak reference callback from @object.
 */
_GLIB_EXTERN void g_object_weak_unref(GObject *object, GWeakNotify notify, gpointer data);
/**
 * g_object_add_weak_pointer:
 * @object: a #GObject.
 * @weak_pointer_location: (transfer full): a pointer.
 *
 * Registers @weak_pointer_location to be cleared when @object is finalized.
 */
_GLIB_EXTERN void g_object_add_weak_pointer(GObject *object, gpointer *weak_pointer_location);
/**
 * g_object_remove_weak_pointer:
 * @object: a #GObject.
 * @weak_pointer_location: (transfer full): a pointer.
 *
 * Removes a weak pointer registration from @object.
 */
_GLIB_EXTERN void g_object_remove_weak_pointer(GObject *object, gpointer *weak_pointer_location);

_GLIB_EXTERN void (g_clear_weak_pointer)(gpointer *weak_pointer_location);
_GLIB_EXTERN gboolean (g_set_weak_pointer)(gpointer *weak_pointer_location,
					   gpointer new_object);
#define g_clear_weak_pointer(weak_pointer_location) \
	(g_clear_weak_pointer)((gpointer *)(weak_pointer_location))
#define g_set_weak_pointer(weak_pointer_location, new_object) \
	(g_set_weak_pointer)((gpointer *)(weak_pointer_location), (gpointer)(new_object))
/**
 * g_weak_ref_init:
 * @weak_ref: a #GWeakRef.
 * @object: (nullable): a #GObject.
 *
 * Initializes a #GWeakRef to point to @object.
 *
 * Since: 2.32
 */
_GLIB_EXTERN void g_weak_ref_init(GWeakRef *weak_ref, gpointer object);
/**
 * g_weak_ref_clear:
 * @weak_ref: a #GWeakRef.
 *
 * Clears a #GWeakRef without accessing the referenced object.
 *
 * Since: 2.32
 */
_GLIB_EXTERN void g_weak_ref_clear(GWeakRef *weak_ref);
/**
 * g_weak_ref_get:
 * @weak_ref: a #GWeakRef.
 *
 * Returns a strong reference to the object in @weak_ref, or %NULL.
 *
 * Returns: a new strong reference to the object, or %NULL.
 *
 * Since: 2.32
 */
_GLIB_EXTERN gpointer g_weak_ref_get(GWeakRef *weak_ref);
/**
 * g_weak_ref_set:
 * @weak_ref: a #GWeakRef.
 * @object: (nullable): a #GObject.
 *
 * Sets @weak_ref to point to @object.
 *
 * Since: 2.32
 */
_GLIB_EXTERN void g_weak_ref_set(GWeakRef *weak_ref, gpointer object);

/**
 * g_object_get_qdata:
 * @object: a #GObject.
 * @quark: a #GQuark.
 *
 * Looks up user data stored on @object under @quark.
 *
 * Returns: the stored data pointer, or %NULL.
 */
_GLIB_EXTERN gpointer g_object_get_qdata(GObject *object, GQuark quark);
/**
 * g_object_set_qdata:
 * @object: a #GObject.
 * @quark: a #GQuark.
 * @data: (nullable): the data pointer.
 *
 * Stores @data on @object under @quark.
 */
_GLIB_EXTERN void g_object_set_qdata(GObject *object, GQuark quark, gpointer data);
/**
 * g_object_set_qdata_full:
 * @object: a #GObject.
 * @quark: a #GQuark.
 * @data: (nullable): data passed to the callback.
 * @destroy: (nullable): a #GDestroyNotify called when the data is no longer needed, or %NULL.
 *
 * Stores @data on @object with a destroy notifier.
 */
_GLIB_EXTERN void g_object_set_qdata_full(GObject *object, GQuark quark, gpointer data,
					  GDestroyNotify destroy);
/**
 * g_object_steal_qdata:
 * @object: a #GObject.
 * @quark: a #GQuark.
 *
 * Removes and returns user data stored under @quark.
 *
 * Returns: the stolen data pointer, or %NULL.
 */
_GLIB_EXTERN gpointer g_object_steal_qdata(GObject *object, GQuark quark);
/**
 * g_object_get_data:
 * @object: a #GObject.
 * @key: a key.
 *
 * Looks up user data stored on @object under string @key.
 *
 * Returns: the stored data pointer, or %NULL.
 */
_GLIB_EXTERN gpointer g_object_get_data(GObject *object, const gchar *key);
/**
 * g_object_set_data:
 * @object: a #GObject.
 * @key: a key.
 * @data: (nullable): the data pointer.
 *
 * Stores @data on @object under string @key.
 */
_GLIB_EXTERN void g_object_set_data(GObject *object, const gchar *key, gpointer data);
/**
 * g_object_set_data_full:
 * @object: a #GObject.
 * @key: a key.
 * @data: (nullable): data passed to the callback.
 * @destroy: (nullable): a #GDestroyNotify called when the data is no longer needed, or %NULL.
 *
 * Stores @data on @object with a destroy notifier.
 */
_GLIB_EXTERN void g_object_set_data_full(GObject *object, const gchar *key, gpointer data,
					 GDestroyNotify destroy);
/**
 * g_object_steal_data:
 * @object: a #GObject.
 * @key: a key.
 *
 * Removes and returns user data stored under string @key.
 *
 * Returns: the stolen data pointer, or %NULL.
 */
_GLIB_EXTERN gpointer g_object_steal_data(GObject *object, const gchar *key);
/**
 * g_object_clear_weak_pointer:
 * @weak_pointer_location: a pointer.
 *
 * Clears a weak pointer registration for the pointer at @weak_pointer_location.
 *
 * Since: 2.90
 */
_GLIB_EXTERN void g_object_clear_weak_pointer(gpointer *weak_pointer_location);
/**
 * g_clear_object:
 * @object_ptr: pointer to the object variable.
 *
 * Clears an object pointer and calls g_object_unref() on the old value.
 */
#define g_clear_object(object_ptr) \
	G_STMT_START { \
		glib_typeof(*(object_ptr)) *_objp = (object_ptr); \
		if (*_objp) { \
			glib_typeof(*_objp) _obj = *_objp; \
			*_objp = NULL; \
			g_object_unref(_obj); \
		} \
	} G_STMT_END

/**
 * SECTION:gobject-binding
 * @title: GBinding
 * @short_description: Property bindings
 *
 * GBinding keeps two object properties synchronized. One-way, bidirectional, sync-create, invert-boolean and custom transform callbacks are supported; closure-based bindings are not.
 */
/* --- GBinding --- */
/**
 * GBinding:
 *
 * A binding between two object properties.
 */
typedef struct _GBinding GBinding;
/**
 * GBindingClass:
 *
 * The class structure for #GBinding.
 */
typedef struct _GBindingClass GBindingClass;
/**
 * GBindingFlags:
 * @G_BINDING_DEFAULT: The binding is one-way from source to target.
 * @G_BINDING_BIDIRECTIONAL: The binding synchronizes both directions.
 * @G_BINDING_SYNC_CREATE: Synchronize the target immediately when binding.
 * @G_BINDING_INVERT_BOOLEAN: Invert boolean values when transforming.
 *
 * Flags controlling a #GBinding between two properties.
 */
typedef enum {
	G_BINDING_DEFAULT = 0,
	G_BINDING_BIDIRECTIONAL = 1 << 0,
	G_BINDING_SYNC_CREATE = 1 << 1,
	G_BINDING_INVERT_BOOLEAN = 1 << 2
} GBindingFlags;
/**
 * GBindingTransformFunc:
 * @binding: the #GBinding.
 * @from_value: the source #GValue.
 * @to_value: the destination #GValue.
 * @user_data: user data passed to the function.
 *
 * Specifies the type of a property transform function used by #GBinding.
 *
 * Returns: the result of the callback.
 */
typedef gboolean (*GBindingTransformFunc)(GBinding *binding, const GValue *from_value,
					  GValue *to_value, gpointer user_data);
/**
 * G_TYPE_BINDING:
 *
 * Returns the #GType of #GBinding.
 */
#define G_TYPE_BINDING (g_binding_get_type())
/**
 * G_TYPE_BINDING_FLAGS:
 *
 * Returns the #GType of #GBindingFlags.
 */
#define G_TYPE_BINDING_FLAGS (g_binding_flags_get_type())
/**
 * G_BINDING:
 * @obj: the object pointer.
 *
 * Casts @obj to #GBinding.
 */
#define G_BINDING(obj) (G_TYPE_CHECK_INSTANCE_CAST((obj), G_TYPE_BINDING, GBinding))
/**
 * G_IS_BINDING:
 * @obj: the object pointer.
 *
 * Checks whether @obj is a #GBinding.
 */
#define G_IS_BINDING(obj) G_TYPE_CHECK_INSTANCE_TYPE((obj), G_TYPE_BINDING)
/**
 * g_binding_get_type:
 *
 * Returns the #GType of #GBinding.
 *
 * Returns: the #GType of #GBinding.
 *
 * Since: 2.90
 */
_GLIB_EXTERN GType g_binding_get_type(void);
/**
 * g_binding_flags_get_type:
 *
 * Returns the #GType of #GBindingFlags.
 *
 * Returns: the #GType of #GBindingFlags.
 *
 * Since: 2.90
 */
_GLIB_EXTERN GType g_binding_flags_get_type(void);
/**
 * g_binding_get_flags:
 * @binding: a #GBinding.
 *
 * Returns the flags of @binding.
 *
 * Returns: the #GBindingFlags of @binding.
 *
 * Since: 2.26
 */
_GLIB_EXTERN GBindingFlags g_binding_get_flags(GBinding *binding);
/**
 * g_binding_get_source:
 * @binding: a #GBinding.
 *
 * Returns the source object of @binding.
 *
 * Returns: (transfer none nullable): a #GObject, or %NULL.
 *
 * Since: 2.26
 */
_GLIB_EXTERN GObject *g_binding_get_source(GBinding *binding);
/**
 * g_binding_dup_source:
 * @binding: a #GBinding.
 *
 * Returns a strong reference to the source object of @binding.
 *
 * Returns: (transfer full nullable): a new reference to the source #GObject, or %NULL.
 *
 * Since: 2.68
 */
_GLIB_EXTERN GObject *g_binding_dup_source(GBinding *binding);
/**
 * g_binding_get_target:
 * @binding: a #GBinding.
 *
 * Returns the target object of @binding.
 *
 * Returns: (transfer none nullable): a #GObject, or %NULL.
 *
 * Since: 2.26
 */
_GLIB_EXTERN GObject *g_binding_get_target(GBinding *binding);
/**
 * g_binding_dup_target:
 * @binding: a #GBinding.
 *
 * Returns a strong reference to the target object of @binding.
 *
 * Returns: (transfer full nullable): a new reference to the target #GObject, or %NULL.
 *
 * Since: 2.68
 */
_GLIB_EXTERN GObject *g_binding_dup_target(GBinding *binding);
/**
 * g_binding_get_source_property:
 * @binding: a #GBinding.
 *
 * Returns the source property name of @binding.
 *
 * Returns: (transfer none): a string.
 *
 * Since: 2.26
 */
_GLIB_EXTERN const gchar *g_binding_get_source_property(GBinding *binding);
/**
 * g_binding_get_target_property:
 * @binding: a #GBinding.
 *
 * Returns the target property name of @binding.
 *
 * Returns: (transfer none): a string.
 *
 * Since: 2.26
 */
_GLIB_EXTERN const gchar *g_binding_get_target_property(GBinding *binding);
/**
 * g_binding_unbind:
 * @binding: a #GBinding.
 *
 * Disconnects @binding and removes its property synchronization.
 *
 * Since: 2.38
 */
_GLIB_EXTERN void g_binding_unbind(GBinding *binding);
/**
 * g_object_bind_property:
 * @source: the source.
 * @source_property: a string.
 * @target: the target.
 * @target_property: a string.
 * @flags: a set of flags.
 *
 * Binds two object properties together.
 *
 * Returns: (transfer none): a #GBinding.
 *
 * Since: 2.26
 */
_GLIB_EXTERN GBinding *g_object_bind_property(gpointer source, const gchar *source_property,
					      gpointer target, const gchar *target_property,
					      GBindingFlags flags);
/**
 * g_object_bind_property_full:
 * @source: the source.
 * @source_property: a string.
 * @target: the target.
 * @target_property: a string.
 * @flags: a set of flags.
 * @transform_to: (nullable): a #GBindingTransformFunc.
 * @transform_from: (nullable): a #GBindingTransformFunc.
 * @user_data: (nullable): user data passed to the callback.
 * @notify: (nullable): a #GDestroyNotify called when the data is no longer needed, or %NULL.
 *
 * Binds two properties with custom transform functions.
 *
 * Returns: (transfer none): a #GBinding.
 *
 * Since: 2.26
 */
_GLIB_EXTERN GBinding *g_object_bind_property_full(gpointer source,
						   const gchar *source_property,
						   gpointer target,
						   const gchar *target_property,
						   GBindingFlags flags,
						   GBindingTransformFunc transform_to,
						   GBindingTransformFunc transform_from,
						   gpointer user_data,
						   GDestroyNotify notify);

typedef struct _GBindingGroup GBindingGroup;
typedef struct _GBindingGroupClass GBindingGroupClass;
struct _GBindingGroup { GObject parent_instance; gpointer priv; };
struct _GBindingGroupClass { GObjectClass parent_class; };
#define G_TYPE_BINDING_GROUP (g_binding_group_get_type())
#define G_BINDING_GROUP(o) (G_TYPE_CHECK_INSTANCE_CAST((o), G_TYPE_BINDING_GROUP, GBindingGroup))
#define G_IS_BINDING_GROUP(o) G_TYPE_CHECK_INSTANCE_TYPE((o), G_TYPE_BINDING_GROUP)
#define G_BINDING_GROUP_CLASS(k) (G_TYPE_CHECK_CLASS_CAST((k), G_TYPE_BINDING_GROUP, GBindingGroupClass))
#define G_BINDING_GROUP_GET_CLASS(o) (G_TYPE_INSTANCE_GET_CLASS((o), G_TYPE_BINDING_GROUP, GBindingGroupClass))
_GLIB_EXTERN GType g_binding_group_get_type(void);
_GLIB_EXTERN GBindingGroup *g_binding_group_new(void);
_GLIB_EXTERN GBinding *g_binding_group_bind(GBindingGroup *self, const gchar *source_property,
					    gpointer target, const gchar *target_property,
					    GBindingFlags flags);
_GLIB_EXTERN GBinding *g_binding_group_bind_full(
	GBindingGroup *self, const gchar *source_property, gpointer target,
	const gchar *target_property, GBindingFlags flags,
	GBindingTransformFunc transform_to, GBindingTransformFunc transform_from,
	gpointer user_data, GDestroyNotify user_data_destroy);
_GLIB_EXTERN void g_binding_group_set_source(GBindingGroup *self, gpointer source);
_GLIB_EXTERN gpointer g_binding_group_dup_source(GBindingGroup *self);
G_DEFINE_AUTOPTR_CLEANUP_FUNC(GBindingGroup, g_object_unref)

/**
 * SECTION:gobject-signals
 * @title: Signals
 * @short_description: Signal registration, emission and handlers
 *
 * Signals use GQuark-based detailed names and support up to 32 parameters of all core GObject value kinds, generic varargs and GValue marshalling, class closures, accumulators, handler blocking and matched handler operations. Emission hooks and closure objects are not implemented.
 */
/* --- signals --- */
/**
 * GCallback:
 *
 * The common type for all signal callback function pointers.
 */
typedef void (*GCallback)(void);
/**
 * GClosure:
 *
 * A closure representing a signal handler.
 */
typedef struct _GClosure GClosure;
/**
 * GClosureNotify:
 * @data: the data pointer.
 * @closure: the #GClosure.
 *
 * Specifies the type of a callback invoked when a #GClosure is destroyed.
 */
typedef void (*GClosureNotify)(gpointer data, GClosure *closure);
/**
 * GSignalCMarshaller:
 *
 * The type of a C signal marshaller function.
 *
 * Returns: the callback result.
 */
typedef void (*GClosureMarshal)(GClosure *closure, GValue *return_value,
				guint n_param_values, const GValue *param_values,
				gpointer invocation_hint, gpointer marshal_data);
typedef GClosureMarshal GSignalCMarshaller;
/**
 * GSignalCVaMarshaller:
 *
 * The type of a variadic C signal marshaller function.
 */
typedef void (*GSignalCVaMarshaller)(GClosure *closure, GValue *return_value,
				     gpointer instance, va_list args,
				     gpointer marshal_data, int n_params,
				     GType *param_types);

typedef struct _GClosureNotifyData {
	gpointer data;
	GClosureNotify notify;
} GClosureNotifyData;
#define G_CLOSURE_NEEDS_MARSHAL(closure) (((GClosure *) (closure))->marshal == NULL)
struct _GClosure {
	volatile gint ref_count;
	guint meta_marshal_nouse : 1;
	guint n_guards : 1;
	guint n_fnotifiers : 8;
	guint n_inotifiers : 8;
	guint in_inotify : 1;
	guint floating : 1;
	guint derivable : 1;
	guint in_marshal : 1;
	guint is_invalid : 1;
	GClosureMarshal marshal;
	gpointer data;
	GClosureNotifyData *notifiers;
	gpointer meta_marshal;
	gpointer meta_marshal_data;
};
typedef struct _GCClosure {
	GClosure closure;
	gpointer callback;
} GCClosure;
/**
 * G_CCLOSURE_SWAP_DATA:
 * @cclosure: a #GClosure.
 *
 * Returns whether the closure swaps its user data.
 */
#define G_CCLOSURE_SWAP_DATA(cclosure) (((GClosure *)(cclosure))->derivable)
_GLIB_EXTERN GClosure *g_cclosure_new(GCallback callback_func, gpointer user_data,
				      GClosureNotify destroy_data);
_GLIB_EXTERN GClosure *g_cclosure_new_swap(GCallback callback_func, gpointer user_data,
					   GClosureNotify destroy_data);
_GLIB_EXTERN GClosure *g_cclosure_new_object(GCallback callback_func, GObject *object);
_GLIB_EXTERN GClosure *g_cclosure_new_object_swap(GCallback callback_func, GObject *object);
_GLIB_EXTERN GClosure *g_closure_new_object(guint sizeof_closure, GObject *object);
_GLIB_EXTERN GClosure *g_closure_new_simple(guint sizeof_closure, gpointer data);
_GLIB_EXTERN GClosure *g_signal_type_cclosure_new(GType itype, guint class_offset);
_GLIB_EXTERN void g_closure_set_marshal(GClosure *closure, GClosureMarshal marshal);
_GLIB_EXTERN void g_closure_invalidate(GClosure *closure);
_GLIB_EXTERN void g_closure_add_invalidate_notifier(GClosure *closure, gpointer notify_data,
						     GClosureNotify notify_func);
_GLIB_EXTERN void g_closure_remove_invalidate_notifier(GClosure *closure, gpointer notify_data,
							GClosureNotify notify_func);
_GLIB_EXTERN void g_closure_add_marshal_guards(GClosure *closure, gpointer pre_marshal_data,
					       GClosureNotify pre_marshal_notify,
					       gpointer post_marshal_data,
					       GClosureNotify post_marshal_notify);
_GLIB_EXTERN void g_cclosure_marshal_generic_va(GClosure *closure, GValue *return_value,
						gpointer instance, va_list args,
						gpointer marshal_data, int n_params,
						GType *param_types);
_GLIB_EXTERN GClosure *g_closure_ref(GClosure *closure);
_GLIB_EXTERN void g_closure_unref(GClosure *closure);
_GLIB_EXTERN void g_closure_sink(GClosure *closure);
_GLIB_EXTERN void g_closure_invoke(GClosure *closure, GValue *return_value,
				   guint n_param_values, const GValue *param_values,
				   gpointer invocation_hint);
_GLIB_EXTERN void g_closure_set_meta_marshal(GClosure *closure, gpointer marshal_data,
					     GClosureMarshal meta_marshal);
_GLIB_EXTERN void g_closure_add_finalize_notifier(GClosure *closure, gpointer notify_data,
						  GClosureNotify notify_func);
_GLIB_EXTERN void g_closure_remove_finalize_notifier(GClosure *closure, gpointer notify_data,
						     GClosureNotify notify_func);
_GLIB_EXTERN void g_cclosure_marshal_generic(GClosure *closure, GValue *return_value,
					     guint n_param_values,
					     const GValue *param_values,
					     gpointer invocation_hint, gpointer marshal_data);
_GLIB_EXTERN void g_cclosure_marshal_VOID__VOID(GClosure *closure, GValue *return_value,
					   guint n_param_values, const GValue *param_values,
					   gpointer invocation_hint, gpointer marshal_data);
_GLIB_EXTERN void g_cclosure_marshal_VOID__BOOLEAN(GClosure *closure, GValue *return_value,
					   guint n_param_values, const GValue *param_values,
					   gpointer invocation_hint, gpointer marshal_data);
_GLIB_EXTERN void g_cclosure_marshal_VOID__CHAR(GClosure *closure, GValue *return_value,
					   guint n_param_values, const GValue *param_values,
					   gpointer invocation_hint, gpointer marshal_data);
_GLIB_EXTERN void g_cclosure_marshal_VOID__UCHAR(GClosure *closure, GValue *return_value,
					   guint n_param_values, const GValue *param_values,
					   gpointer invocation_hint, gpointer marshal_data);
_GLIB_EXTERN void g_cclosure_marshal_VOID__INT(GClosure *closure, GValue *return_value,
					   guint n_param_values, const GValue *param_values,
					   gpointer invocation_hint, gpointer marshal_data);
_GLIB_EXTERN void g_cclosure_marshal_VOID__UINT(GClosure *closure, GValue *return_value,
					   guint n_param_values, const GValue *param_values,
					   gpointer invocation_hint, gpointer marshal_data);
_GLIB_EXTERN void g_cclosure_marshal_VOID__LONG(GClosure *closure, GValue *return_value,
					   guint n_param_values, const GValue *param_values,
					   gpointer invocation_hint, gpointer marshal_data);
_GLIB_EXTERN void g_cclosure_marshal_VOID__ULONG(GClosure *closure, GValue *return_value,
					   guint n_param_values, const GValue *param_values,
					   gpointer invocation_hint, gpointer marshal_data);
_GLIB_EXTERN void g_cclosure_marshal_VOID__ENUM(GClosure *closure, GValue *return_value,
					   guint n_param_values, const GValue *param_values,
					   gpointer invocation_hint, gpointer marshal_data);
_GLIB_EXTERN void g_cclosure_marshal_VOID__FLAGS(GClosure *closure, GValue *return_value,
					   guint n_param_values, const GValue *param_values,
					   gpointer invocation_hint, gpointer marshal_data);
_GLIB_EXTERN void g_cclosure_marshal_VOID__FLOAT(GClosure *closure, GValue *return_value,
					   guint n_param_values, const GValue *param_values,
					   gpointer invocation_hint, gpointer marshal_data);
_GLIB_EXTERN void g_cclosure_marshal_VOID__DOUBLE(GClosure *closure, GValue *return_value,
					   guint n_param_values, const GValue *param_values,
					   gpointer invocation_hint, gpointer marshal_data);
_GLIB_EXTERN void g_cclosure_marshal_VOID__STRING(GClosure *closure, GValue *return_value,
					   guint n_param_values, const GValue *param_values,
					   gpointer invocation_hint, gpointer marshal_data);
_GLIB_EXTERN void g_cclosure_marshal_VOID__PARAM(GClosure *closure, GValue *return_value,
					   guint n_param_values, const GValue *param_values,
					   gpointer invocation_hint, gpointer marshal_data);
_GLIB_EXTERN void g_cclosure_marshal_VOID__BOXED(GClosure *closure, GValue *return_value,
					   guint n_param_values, const GValue *param_values,
					   gpointer invocation_hint, gpointer marshal_data);
_GLIB_EXTERN void g_cclosure_marshal_VOID__POINTER(GClosure *closure, GValue *return_value,
					   guint n_param_values, const GValue *param_values,
					   gpointer invocation_hint, gpointer marshal_data);
_GLIB_EXTERN void g_cclosure_marshal_VOID__OBJECT(GClosure *closure, GValue *return_value,
					   guint n_param_values, const GValue *param_values,
					   gpointer invocation_hint, gpointer marshal_data);
_GLIB_EXTERN void g_cclosure_marshal_VOID__VARIANT(GClosure *closure, GValue *return_value,
					   guint n_param_values, const GValue *param_values,
					   gpointer invocation_hint, gpointer marshal_data);
_GLIB_EXTERN void g_cclosure_marshal_VOID__UINT_POINTER(GClosure *closure, GValue *return_value,
					   guint n_param_values, const GValue *param_values,
					   gpointer invocation_hint, gpointer marshal_data);
_GLIB_EXTERN void g_cclosure_marshal_BOOLEAN__FLAGS(GClosure *closure, GValue *return_value,
					   guint n_param_values, const GValue *param_values,
					   gpointer invocation_hint, gpointer marshal_data);
_GLIB_EXTERN void g_cclosure_marshal_STRING__OBJECT_POINTER(GClosure *closure, GValue *return_value,
					   guint n_param_values, const GValue *param_values,
					   gpointer invocation_hint, gpointer marshal_data);
_GLIB_EXTERN void g_cclosure_marshal_BOOLEAN__BOXED_BOXED(GClosure *closure, GValue *return_value,
					   guint n_param_values, const GValue *param_values,
					   gpointer invocation_hint, gpointer marshal_data);
#define g_cclosure_marshal_BOOL__FLAGS g_cclosure_marshal_BOOLEAN__FLAGS
#define g_cclosure_marshal_BOOL__BOXED_BOXED g_cclosure_marshal_BOOLEAN__BOXED_BOXED
/**
 * g_signal_connect_closure_by_id:
 * @instance: the instance to connect to
 * @signal_id: the signal ID
 * @detail: the detail quark
 * @closure: the closure
 * @after: whether to invoke after the default handler
 *
 * Connects a closure to a signal identified by ID/detail.
 *
 * Returns: the handler ID
 */
_GLIB_EXTERN gulong g_signal_connect_closure_by_id(gpointer instance, guint signal_id,
						   GQuark detail, GClosure *closure,
						   gboolean after);
_GLIB_EXTERN gulong g_signal_connect_closure(gpointer instance,
					     const gchar *detailed_signal,
					     GClosure *closure, gboolean after);

/**
 * GSignalFlags:
 * @G_SIGNAL_RUN_FIRST: Run the default handler before user handlers.
 * @G_SIGNAL_RUN_LAST: Run the default handler after user handlers.
 * @G_SIGNAL_RUN_CLEANUP: Run the default handler during cleanup.
 * @G_SIGNAL_NO_RECURSE: Prevent recursive emission.
 * @G_SIGNAL_DETAILED: The signal supports detail quarks.
 * @G_SIGNAL_ACTION: The signal is an action signal.
 * @G_SIGNAL_NO_HOOKS: Do not allow emission hooks.
 * @G_SIGNAL_MUST_COLLECT: Emission must collect return values.
 * @G_SIGNAL_DEPRECATED: The signal is deprecated.
 * @G_SIGNAL_ACCUMULATOR_FIRST_RUN: First call to the signal accumulator.
 *
 * Flags describing how a signal is emitted.
 */
typedef enum {
	G_SIGNAL_RUN_FIRST = 1 << 0,
	G_SIGNAL_RUN_LAST = 1 << 1,
	G_SIGNAL_RUN_CLEANUP = 1 << 2,
	G_SIGNAL_NO_RECURSE = 1 << 3,
	G_SIGNAL_DETAILED = 1 << 4,
	G_SIGNAL_ACTION = 1 << 5,
	G_SIGNAL_NO_HOOKS = 1 << 6,
	G_SIGNAL_MUST_COLLECT = 1 << 7,
	G_SIGNAL_DEPRECATED = 1 << 8,
	G_SIGNAL_ACCUMULATOR_FIRST_RUN = 1 << 17
} GSignalFlags;
/**
 * G_SIGNAL_FLAGS_MASK:
 *
 * Mask of all valid #GSignalFlags bits.
 */
#define G_SIGNAL_FLAGS_MASK 0x1ff

/**
 * GConnectFlags:
 * @G_CONNECT_DEFAULT: Connect normally.
 * @G_CONNECT_AFTER: Invoke the handler after the default handler.
 * @G_CONNECT_SWAPPED: Swap the instance and user data in the callback.
 *
 * Flags controlling how a signal handler is connected.
 */
typedef enum {
	G_CONNECT_DEFAULT = 0,
	G_CONNECT_AFTER = 1 << 0,
	G_CONNECT_SWAPPED = 1 << 1
} GConnectFlags;

/**
 * GSignalMatchType:
 * @G_SIGNAL_MATCH_ID: Match by signal ID.
 * @G_SIGNAL_MATCH_DETAIL: Match by detail quark.
 * @G_SIGNAL_MATCH_CLOSURE: Match by closure.
 * @G_SIGNAL_MATCH_FUNC: Match by handler function.
 * @G_SIGNAL_MATCH_DATA: Match by user data.
 * @G_SIGNAL_MATCH_UNBLOCKED: Match only unblocked handlers.
 *
 * Flags selecting which signal handlers match in handler lookup functions.
 */
typedef enum {
	G_SIGNAL_MATCH_ID = 1 << 0,
	G_SIGNAL_MATCH_DETAIL = 1 << 1,
	G_SIGNAL_MATCH_CLOSURE = 1 << 2,
	G_SIGNAL_MATCH_FUNC = 1 << 3,
	G_SIGNAL_MATCH_DATA = 1 << 4,
	G_SIGNAL_MATCH_UNBLOCKED = 1 << 5
} GSignalMatchType;
/**
 * G_SIGNAL_MATCH_MASK:
 *
 * Mask of valid #GSignalMatchType bits.
 */
#define G_SIGNAL_MATCH_MASK 0x3f
/**
 * G_SIGNAL_TYPE_STATIC_SCOPE:
 *
 * Signal flag indicating static scope.
 */
#define G_SIGNAL_TYPE_STATIC_SCOPE (G_TYPE_FLAG_RESERVED_ID_BIT)

typedef struct _GSignalInvocationHint GSignalInvocationHint;
/**
 * GSignalInvocationHint:
 * @signal_id: the signal ID
 * @detail: the detail quark
 * @run_type: the signal emission flags
 *
 * The #GSignalInvocationHint structure passes emission context to a signal accumulator.
 */
struct _GSignalInvocationHint {
	guint signal_id;
	GQuark detail;
	GSignalFlags run_type;
};
/**
 * GSignalAccumulator:
 * @ihint: the signal invocation hint.
 * @return_accu: the accumulated return value.
 * @handler_return: the return value from the last handler.
 * @data: the data pointer.
 *
 * Specifies the type of a function collecting return values during signal emission.
 *
 * Returns: the result of the callback.
 */
typedef gboolean (*GSignalAccumulator)(GSignalInvocationHint *ihint, GValue *return_accu,
				       const GValue *handler_return, gpointer data);
typedef struct _GSignalQuery GSignalQuery;
/**
 * GSignalQuery:
 * @signal_id: the signal ID
 * @signal_name: the signal name
 * @itype: the instance #GType
 * @signal_flags: the #GSignalFlags of the signal
 * @return_type: the #GType of the signal return value
 * @n_params: the number of parameter types
 * @param_types: array of parameter #GType values
 *
 * The #GSignalQuery structure receives metadata about a registered signal.
 */
struct _GSignalQuery {
	guint signal_id;
	const gchar *signal_name;
	GType itype;
	GSignalFlags signal_flags;
	GType return_type;
	guint n_params;
	const GType *param_types;
};

_GLIB_EXTERN void g_cclosure_marshal_VOID__VOIDv(GClosure *closure, GValue *return_value, gpointer instance, va_list args, gpointer marshal_data, int n_params, GType *param_types);
_GLIB_EXTERN void g_cclosure_marshal_VOID__BOOLEANv(GClosure *closure, GValue *return_value, gpointer instance, va_list args, gpointer marshal_data, int n_params, GType *param_types);
_GLIB_EXTERN void g_cclosure_marshal_VOID__CHARv(GClosure *closure, GValue *return_value, gpointer instance, va_list args, gpointer marshal_data, int n_params, GType *param_types);
_GLIB_EXTERN void g_cclosure_marshal_VOID__UCHARv(GClosure *closure, GValue *return_value, gpointer instance, va_list args, gpointer marshal_data, int n_params, GType *param_types);
_GLIB_EXTERN void g_cclosure_marshal_VOID__INTv(GClosure *closure, GValue *return_value, gpointer instance, va_list args, gpointer marshal_data, int n_params, GType *param_types);
_GLIB_EXTERN void g_cclosure_marshal_VOID__UINTv(GClosure *closure, GValue *return_value, gpointer instance, va_list args, gpointer marshal_data, int n_params, GType *param_types);
_GLIB_EXTERN void g_cclosure_marshal_VOID__LONGv(GClosure *closure, GValue *return_value, gpointer instance, va_list args, gpointer marshal_data, int n_params, GType *param_types);
_GLIB_EXTERN void g_cclosure_marshal_VOID__ULONGv(GClosure *closure, GValue *return_value, gpointer instance, va_list args, gpointer marshal_data, int n_params, GType *param_types);
_GLIB_EXTERN void g_cclosure_marshal_VOID__ENUMv(GClosure *closure, GValue *return_value, gpointer instance, va_list args, gpointer marshal_data, int n_params, GType *param_types);
_GLIB_EXTERN void g_cclosure_marshal_VOID__FLAGSv(GClosure *closure, GValue *return_value, gpointer instance, va_list args, gpointer marshal_data, int n_params, GType *param_types);
_GLIB_EXTERN void g_cclosure_marshal_VOID__FLOATv(GClosure *closure, GValue *return_value, gpointer instance, va_list args, gpointer marshal_data, int n_params, GType *param_types);
_GLIB_EXTERN void g_cclosure_marshal_VOID__DOUBLEv(GClosure *closure, GValue *return_value, gpointer instance, va_list args, gpointer marshal_data, int n_params, GType *param_types);
_GLIB_EXTERN void g_cclosure_marshal_VOID__STRINGv(GClosure *closure, GValue *return_value, gpointer instance, va_list args, gpointer marshal_data, int n_params, GType *param_types);
_GLIB_EXTERN void g_cclosure_marshal_VOID__PARAMv(GClosure *closure, GValue *return_value, gpointer instance, va_list args, gpointer marshal_data, int n_params, GType *param_types);
_GLIB_EXTERN void g_cclosure_marshal_VOID__BOXEDv(GClosure *closure, GValue *return_value, gpointer instance, va_list args, gpointer marshal_data, int n_params, GType *param_types);
_GLIB_EXTERN void g_cclosure_marshal_VOID__POINTERv(GClosure *closure, GValue *return_value, gpointer instance, va_list args, gpointer marshal_data, int n_params, GType *param_types);
_GLIB_EXTERN void g_cclosure_marshal_VOID__OBJECTv(GClosure *closure, GValue *return_value, gpointer instance, va_list args, gpointer marshal_data, int n_params, GType *param_types);
_GLIB_EXTERN void g_cclosure_marshal_VOID__VARIANTv(GClosure *closure, GValue *return_value, gpointer instance, va_list args, gpointer marshal_data, int n_params, GType *param_types);
_GLIB_EXTERN void g_cclosure_marshal_VOID__UINT_POINTERv(GClosure *closure, GValue *return_value, gpointer instance, va_list args, gpointer marshal_data, int n_params, GType *param_types);
_GLIB_EXTERN void g_cclosure_marshal_BOOLEAN__FLAGSv(GClosure *closure, GValue *return_value, gpointer instance, va_list args, gpointer marshal_data, int n_params, GType *param_types);
_GLIB_EXTERN void g_cclosure_marshal_STRING__OBJECT_POINTERv(GClosure *closure, GValue *return_value, gpointer instance, va_list args, gpointer marshal_data, int n_params, GType *param_types);
_GLIB_EXTERN void g_cclosure_marshal_BOOLEAN__BOXED_BOXEDv(GClosure *closure, GValue *return_value, gpointer instance, va_list args, gpointer marshal_data, int n_params, GType *param_types);
/**
 * G_CALLBACK:
 * @f: the f value.
 *
 * Casts a function pointer to #GCallback.
 */
#define G_CALLBACK(f) ((GCallback)(f))
/**
 * g_signal_new:
 * @signal_name: a string.
 * @itype: a #GType.
 * @signal_flags: a #GSignalFlags.
 * @class_offset: byte offset of the class closure, or 0.
 * @accumulator: (nullable): a #GSignalAccumulator, or %NULL.
 * @accu_data: (nullable): user data for @accumulator.
 * @c_marshaller: (nullable): a marshaller, or %NULL.
 * @return_type: a #GType.
 * @n_params: the number of parameter types that follow.
 * @...: additional parameter #GType values.
 *
 * Registers a new signal on @itype.
 *
 * Returns: the new signal ID.
 */
_GLIB_EXTERN guint g_signal_new(const gchar *signal_name, GType itype, GSignalFlags signal_flags,
				guint class_offset, GSignalAccumulator accumulator,
				gpointer accu_data, GSignalCMarshaller c_marshaller,
				GType return_type, guint n_params, ...);
/**
 * g_signal_new_class_handler:
 * @signal_name: a string.
 * @itype: a #GType.
 * @signal_flags: a #GSignalFlags.
 * @class_handler: (nullable): the default class handler, or %NULL.
 * @accumulator: (nullable): a #GSignalAccumulator, or %NULL.
 * @accu_data: (nullable): user data for @accumulator.
 * @c_marshaller: (nullable): a marshaller, or %NULL.
 * @return_type: a #GType.
 * @n_params: the number of parameter types that follow.
 * @...: additional parameter #GType values.
 *
 * Registers a new signal with a class handler.
 *
 * Returns: the new signal ID.
 *
 * Since: 2.18
 */
_GLIB_EXTERN guint g_signal_new_class_handler(const gchar *signal_name, GType itype,
					      GSignalFlags signal_flags,
					      GCallback class_handler,
					      GSignalAccumulator accumulator, gpointer accu_data,
					      GSignalCMarshaller c_marshaller, GType return_type,
					      guint n_params, ...);
/**
 * g_signal_override_class_handler:
 * @signal_name: the name of the signal
 * @itype: the type on which the signal handler is overridden
 * @class_handler: (nullable): the overriding class handler
 *
 * Overrides the class handler for an inherited signal on @itype.
 *
 * Since: 2.18
 */
_GLIB_EXTERN void g_signal_override_class_handler(const gchar *signal_name,
						  GType itype,
						  GCallback class_handler);
/**
 * g_signal_lookup:
 * @name: a name.
 * @itype: a #GType.
 *
 * Looks up the signal ID for @name on @itype.
 *
 * Returns: the signal ID, or 0 if the signal is not found.
 */
_GLIB_EXTERN void g_signal_set_va_marshaller(guint signal_id, GType instance_type,
					     GSignalCVaMarshaller va_marshaller);
_GLIB_EXTERN void g_signal_handlers_destroy(gpointer instance);
_GLIB_EXTERN guint g_signal_lookup(const gchar *name, GType itype);
/**
 * g_signal_name:
 * @signal_id: the signal ID.
 *
 * Returns the name of signal @signal_id.
 *
 * Returns: (transfer none nullable): a string, or %NULL.
 */
_GLIB_EXTERN const gchar *g_signal_name(guint signal_id);
/**
 * g_signal_query:
 * @signal_id: the signal ID.
 * @query: (out) (transfer none): return location for the type query.
 *
 * Queries information about signal @signal_id.
 */
_GLIB_EXTERN void g_signal_query(guint signal_id, GSignalQuery *query);
/**
 * g_signal_list_ids:
 * @itype: a #GType.
 * @n_ids: (out) (transfer full): return location for the number of IDs, or %NULL.
 *
 * Returns the signal IDs registered for @itype.
 *
 * Returns: (transfer full): a newly allocated array of signal IDs, or %NULL.
 */
_GLIB_EXTERN guint *g_signal_list_ids(GType itype, guint *n_ids);
/**
 * g_signal_parse_name:
 * @detailed_signal: the detailed signal name.
 * @itype: a #GType.
 * @signal_id_p: (out) (transfer full): a numeric value.
 * @detail_p: (out) (transfer full): a #GQuark.
 * @force_detail_quark: a boolean flag.
 *
 * Parses a detailed signal name into signal ID and detail quark.
 *
 * Returns: `TRUE` if @detailed_signal was parsed.
 */
_GLIB_EXTERN gboolean g_signal_parse_name(const gchar *detailed_signal, GType itype,
					  guint *signal_id_p, GQuark *detail_p,
					  gboolean force_detail_quark);
/**
 * g_signal_is_valid_name:
 * @name: a name.
 *
 * Checks whether @name is a valid signal name.
 *
 * Returns: `TRUE` if @name is a valid signal name.
 *
 * Since: 2.66
 */
_GLIB_EXTERN gboolean g_signal_is_valid_name(const gchar *name) G_GNUC_PURE;

/**
 * g_signal_emit:
 * @instance: the object instance.
 * @signal_id: the signal ID.
 * @detail: the detail quark.
 * @...: additional signal parameters matching the signal signature.
 *
 * Emits signal @signal_id on @instance.
 */
_GLIB_EXTERN void g_signal_emit(gpointer instance, guint signal_id, GQuark detail, ...);
/**
 * g_signal_emit_by_name:
 * @instance: the object instance.
 * @detailed_signal: the detailed signal name.
 * @...: additional signal parameters matching the signal signature.
 *
 * Emits the named signal on @instance.
 */
_GLIB_EXTERN void g_signal_emit_by_name(gpointer instance, const gchar *detailed_signal, ...);
/**
 * g_signal_emit_valist:
 * @instance: the object instance.
 * @signal_id: the signal ID.
 * @detail: the detail quark.
 * @var_args: the var args.
 *
 * Emits a signal using a #va_list of arguments.
 */
_GLIB_EXTERN void g_signal_emit_valist(gpointer instance, guint signal_id, GQuark detail,
				       va_list var_args);
/**
 * g_signal_emitv:
 * @instance_and_params: array of #GValue arguments with the instance first.
 * @signal_id: the signal ID.
 * @detail: the detail quark.
 * @return_value: (transfer full): return location for the signal return value, or %NULL.
 *
 * Emits a signal using an array of #GValue arguments.
 */
_GLIB_EXTERN void g_signal_emitv(const GValue *instance_and_params, guint signal_id,
				 GQuark detail, GValue *return_value);
/**
 * g_signal_accumulator_true_handled:
 * @ihint: standard #GSignalAccumulator parameter.
 * @return_accu: the accumulated return value.
 * @handler_return: the return value of the handler.
 * @dummy: unused.
 *
 * A predefined #GSignalAccumulator for boolean signals where %TRUE stops
 * emission.
 *
 * Returns: %TRUE to continue emission, %FALSE to stop.
 */
_GLIB_EXTERN gboolean g_signal_accumulator_true_handled(GSignalInvocationHint *ihint,
							GValue *return_accu,
							const GValue *handler_return,
							gpointer dummy);
/**
 * g_signal_accumulator_first_wins:
 * @ihint: standard #GSignalAccumulator parameter.
 * @return_accu: the accumulated return value.
 * @handler_return: the return value of the handler.
 * @dummy: unused.
 *
 * A predefined #GSignalAccumulator which keeps the first handler return value
 * and stops emission.
 *
 * Returns: always %FALSE.
 */
_GLIB_EXTERN gboolean g_signal_accumulator_first_wins(GSignalInvocationHint *ihint,
						      GValue *return_accu,
						      const GValue *handler_return,
						      gpointer dummy);
/* DTK extension: emit an integer-returning signal and return the default
 * class handler / last handler result.  Used by GApplication. */
/**
 * dtk_signal_emit_int_by_name:
 * @instance: the object instance.
 * @detailed_signal: the detailed signal name.
 * @...: additional signal parameters matching the signal signature.
 *
 * Emits an integer-returning signal by name and returns its result.
 *
 * Returns: the signal handler return value.
 *
 * Since: 2.90
 */
_GLIB_EXTERN gint dtk_signal_emit_int_by_name(gpointer instance,
					      const gchar *detailed_signal, ...);
/**
 * g_signal_stop_emission:
 * @instance: the object instance.
 * @signal_id: the signal ID.
 * @detail: the detail quark.
 *
 * Stops the current emission of signal @signal_id.
 */
_GLIB_EXTERN void g_signal_stop_emission(gpointer instance, guint signal_id, GQuark detail);
/**
 * g_signal_stop_emission_by_name:
 * @instance: the object instance.
 * @detailed_signal: the detailed signal name.
 *
 * Stops the current emission of the named signal.
 */
_GLIB_EXTERN void g_signal_stop_emission_by_name(gpointer instance,
						 const gchar *detailed_signal);
/**
 * g_signal_connect_data:
 * @instance: the object instance.
 * @detailed_signal: the detailed signal name.
 * @c_handler: a #GCallback.
 * @data: (nullable): the data pointer.
 * @destroy_data: (nullable): a #GClosureNotify called when the closure is destroyed, or %NULL.
 * @connect_flags: a set of #GConnectFlags.
 *
 * Connects a signal handler with a destroy notifier and flags.
 *
 * Returns: the handler ID.
 */
_GLIB_EXTERN gulong g_signal_connect_data(gpointer instance, const gchar *detailed_signal,
					  GCallback c_handler, gpointer data,
					  GClosureNotify destroy_data, GConnectFlags connect_flags);
/**
 * g_signal_connect_object:
 * @instance: the object instance.
 * @detailed_signal: the detailed signal name.
 * @c_handler: a #GCallback.
 * @gobject: (nullable): the object to weakly track, or %NULL.
 * @connect_flags: a set of #GConnectFlags.
 *
 * Connects a signal handler to another object with weak tracking.
 *
 * Returns: the handler ID.
 */
_GLIB_EXTERN gulong g_signal_connect_object(gpointer instance, const gchar *detailed_signal,
					    GCallback c_handler, gpointer gobject,
					    GConnectFlags connect_flags);
/**
 * g_signal_handler_block:
 * @instance: the object instance.
 * @handler_id: the handler ID.
 *
 * Blocks a connected signal handler.
 */
_GLIB_EXTERN void g_signal_handler_block(gpointer instance, gulong handler_id);
/**
 * g_signal_handler_unblock:
 * @instance: the object instance.
 * @handler_id: the handler ID.
 *
 * Unblocks a connected signal handler.
 */
_GLIB_EXTERN void g_signal_handler_unblock(gpointer instance, gulong handler_id);
/**
 * g_signal_handler_disconnect:
 * @instance: the object instance.
 * @handler_id: the handler ID.
 *
 * Disconnects a signal handler.
 */
_GLIB_EXTERN void g_signal_handler_disconnect(gpointer instance, gulong handler_id);
static inline void g_clear_signal_handler(gulong *handler_id_ptr, gpointer instance)
{
	if (handler_id_ptr && *handler_id_ptr) {
		gulong id = *handler_id_ptr;
		*handler_id_ptr = 0;
		if (instance)
			g_signal_handler_disconnect(instance, id);
	}
}
/**
 * g_signal_handler_is_connected:
 * @instance: the object instance.
 * @handler_id: the handler ID.
 *
 * Checks whether a signal handler is still connected.
 *
 * Returns: `TRUE` if the handler is connected.
 */
_GLIB_EXTERN gboolean g_signal_handler_is_connected(gpointer instance, gulong handler_id);
/**
 * g_signal_handler_find:
 * @instance: the object instance.
 * @mask: a #GSignalMatchType.
 * @signal_id: the signal ID.
 * @detail: the detail quark.
 * @closure: (nullable): a #GClosure.
 * @func: (nullable): the function to call.
 * @data: (nullable): data passed to the callback.
 *
 * Finds a signal handler matching the given criteria.
 *
 * Returns: the handler ID, or 0 if no handler matched.
 */
_GLIB_EXTERN gulong g_signal_handler_find(gpointer instance, GSignalMatchType mask,
					  guint signal_id, GQuark detail, GClosure *closure,
					  gpointer func, gpointer data);
/**
 * g_signal_handlers_block_matched:
 * @instance: the object instance.
 * @mask: a #GSignalMatchType.
 * @signal_id: the signal ID.
 * @detail: the detail quark.
 * @closure: (nullable): a #GClosure.
 * @func: (nullable): the function to call.
 * @data: (nullable): data passed to the callback.
 *
 * Blocks all signal handlers matching the given criteria.
 *
 * Returns: the number of handlers blocked.
 */
_GLIB_EXTERN guint g_signal_handlers_block_matched(gpointer instance, GSignalMatchType mask,
						   guint signal_id, GQuark detail,
						   GClosure *closure, gpointer func,
						   gpointer data);
/**
 * g_signal_handlers_unblock_matched:
 * @instance: the object instance.
 * @mask: a #GSignalMatchType.
 * @signal_id: the signal ID.
 * @detail: the detail quark.
 * @closure: (nullable): a #GClosure.
 * @func: (nullable): the function to call.
 * @data: (nullable): data passed to the callback.
 *
 * Unblocks all signal handlers matching the given criteria.
 *
 * Returns: the number of handlers unblocked.
 */
_GLIB_EXTERN guint g_signal_handlers_unblock_matched(gpointer instance, GSignalMatchType mask,
						     guint signal_id, GQuark detail,
						     GClosure *closure, gpointer func,
						     gpointer data);
/**
 * g_signal_handlers_disconnect_matched:
 * @instance: the object instance.
 * @mask: a #GSignalMatchType.
 * @signal_id: the signal ID.
 * @detail: the detail quark.
 * @closure: (nullable): a #GClosure.
 * @func: (nullable): the function to call.
 * @data: (nullable): data passed to the callback.
 *
 * Disconnects all signal handlers matching the given criteria.
 *
 * Returns: the number of handlers disconnected.
 */
_GLIB_EXTERN guint g_signal_handlers_disconnect_matched(gpointer instance,
							GSignalMatchType mask,
							guint signal_id, GQuark detail,
							GClosure *closure, gpointer func,
							gpointer data);
/**
 * g_signal_has_handler_pending:
 * @instance: the object instance.
 * @signal_id: the signal ID.
 * @detail: the detail quark.
 * @may_be_blocked: a boolean flag.
 *
 * Checks whether a signal handler is pending.
 *
 * Returns: `TRUE` if a matching handler is pending.
 */
_GLIB_EXTERN gboolean g_signal_has_handler_pending(gpointer instance, guint signal_id,
						   GQuark detail, gboolean may_be_blocked);

/**
 * g_signal_connect:
 * @instance: the instance pointer.
 * @detailed_signal: the detailed signal name.
 * @c_handler: the callback function.
 * @data: user data passed to the callback.
 *
 * Connects a callback to a signal by name.
 */
#define g_signal_connect(instance, detailed_signal, c_handler, data) \
	g_signal_connect_data((instance), (detailed_signal), (c_handler), (data), NULL, \
			      (GConnectFlags)0)
/**
 * g_signal_connect_after:
 * @instance: the instance pointer.
 * @detailed_signal: the detailed signal name.
 * @c_handler: the callback function.
 * @data: user data passed to the callback.
 *
 * Connects a callback to run after the default handler.
 */
#define g_signal_connect_after(instance, detailed_signal, c_handler, data) \
	g_signal_connect_data((instance), (detailed_signal), (c_handler), (data), NULL, \
			      G_CONNECT_AFTER)
/**
 * g_signal_connect_swapped:
 * @instance: the instance pointer.
 * @detailed_signal: the detailed signal name.
 * @c_handler: the callback function.
 * @data: user data passed to the callback.
 *
 * Connects a callback with instance and data arguments swapped.
 */
#define g_signal_connect_swapped(instance, detailed_signal, c_handler, data) \
	g_signal_connect_data((instance), (detailed_signal), (c_handler), (data), NULL, \
			      G_CONNECT_SWAPPED)
/**
 * g_signal_handlers_disconnect_by_func:
 * @instance: the instance pointer.
 * @func: the callback or cleanup function.
 * @data: user data passed to the callback.
 *
 * Disconnects handlers matching a function and user data.
 */
#define g_signal_handlers_disconnect_by_func(instance, func, data) \
	g_signal_handlers_disconnect_matched((instance), \
		(GSignalMatchType)(G_SIGNAL_MATCH_FUNC | G_SIGNAL_MATCH_DATA), 0, 0, NULL, \
		(gpointer)(func), (data))
/**
 * g_signal_handlers_disconnect_by_data:
 * @instance: the instance pointer.
 * @data: user data passed to the callback.
 *
 * Disconnects handlers matching user data.
 */
#define g_signal_handlers_disconnect_by_data(instance, data) \
	g_signal_handlers_disconnect_matched((instance), G_SIGNAL_MATCH_DATA, 0, 0, NULL, NULL, \
					     (data))
/**
 * g_signal_handlers_block_by_func:
 * @instance: the instance pointer.
 * @func: the callback or cleanup function.
 * @data: user data passed to the callback.
 *
 * Blocks handlers matching a function and user data.
 */
#define g_signal_handlers_block_by_func(instance, func, data) \
	g_signal_handlers_block_matched((instance), \
		(GSignalMatchType)(G_SIGNAL_MATCH_FUNC | G_SIGNAL_MATCH_DATA), 0, 0, NULL, \
		(gpointer)(func), (data))
/**
 * g_signal_handlers_unblock_by_func:
 * @instance: the instance pointer.
 * @func: the callback or cleanup function.
 * @data: user data passed to the callback.
 *
 * Unblocks handlers matching a function and user data.
 */
#define g_signal_handlers_unblock_by_func(instance, func, data) \
	g_signal_handlers_unblock_matched((instance), \
		(GSignalMatchType)(G_SIGNAL_MATCH_FUNC | G_SIGNAL_MATCH_DATA), 0, 0, NULL, \
		(gpointer)(func), (data))

/* Autoptr support for GObject hierarchy. */
G_DEFINE_AUTOPTR_CLEANUP_FUNC(GObject, g_object_unref)
G_DEFINE_AUTOPTR_CLEANUP_FUNC(GInitiallyUnowned, g_object_unref)
G_DEFINE_AUTOPTR_CLEANUP_FUNC(GTypeModule, g_object_unref)

G_END_DECLS


/* --- GSignalGroup --- */
#define G_TYPE_SIGNAL_GROUP (g_signal_group_get_type())
#define G_SIGNAL_GROUP(obj) (G_TYPE_CHECK_INSTANCE_CAST((obj), G_TYPE_SIGNAL_GROUP, GSignalGroup))
#define G_IS_SIGNAL_GROUP(obj) (G_TYPE_CHECK_INSTANCE_TYPE((obj), G_TYPE_SIGNAL_GROUP))
typedef struct _GSignalGroup GSignalGroup;
typedef struct _GSignalGroupClass GSignalGroupClass;
_GLIB_EXTERN GType g_signal_group_get_type(void);
_GLIB_EXTERN GSignalGroup *g_signal_group_new(GType target_type);
_GLIB_EXTERN void g_signal_group_set_target(GSignalGroup *self, gpointer target);
_GLIB_EXTERN gpointer g_signal_group_dup_target(GSignalGroup *self);
_GLIB_EXTERN void g_signal_group_block(GSignalGroup *self);
_GLIB_EXTERN void g_signal_group_unblock(GSignalGroup *self);
_GLIB_EXTERN void g_signal_group_connect_closure(GSignalGroup *self,
						 const gchar *detailed_signal,
						 GClosure *closure, gboolean after);
_GLIB_EXTERN void g_signal_group_connect_object(GSignalGroup *self,
						const gchar *detailed_signal,
						GCallback c_handler, gpointer object,
						GConnectFlags flags);
_GLIB_EXTERN void g_signal_group_connect_data(GSignalGroup *self,
					      const gchar *detailed_signal,
					      GCallback c_handler, gpointer data,
					      GClosureNotify notify, GConnectFlags flags);
_GLIB_EXTERN void g_signal_group_connect(GSignalGroup *self, const gchar *detailed_signal,
					 GCallback c_handler, gpointer data);
_GLIB_EXTERN void g_signal_group_connect_after(GSignalGroup *self,
					       const gchar *detailed_signal,
					       GCallback c_handler, gpointer data);
_GLIB_EXTERN void g_signal_group_connect_swapped(GSignalGroup *self,
						 const gchar *detailed_signal,
						 GCallback c_handler, gpointer data);

#endif /* __DTK_GLOBJECT_H__ */
