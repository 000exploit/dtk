/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK GLib — compact, source-compatible subset of GLib 2.90.
 *
 * This header intentionally follows the names and signatures of upstream
 * GLib so applications can switch between DTK and real GLib via the include
 * path and pkg-config, without mixing both libraries in one process.
 */
#ifndef __DTK_GLIB_H__
#define __DTK_GLIB_H__

#ifndef G_HAVE_GROWING_STACK
#define G_HAVE_GROWING_STACK 0
#endif

#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include <sys/types.h>
#include <pthread.h>

#ifdef __cplusplus
#define G_BEGIN_DECLS extern "C" {
#define G_END_DECLS }
#else
#define G_BEGIN_DECLS
#define G_END_DECLS
#endif

/**
 * SECTION:glib
 * @title: GLib
 * @short_description: Core GLib-compatible utility library
 *
 * DTK provides a compact, source-compatible subset of GLib 2.90 covering memory allocation, logging, errors and quarks, strings and UTF-8 helpers, containers, the GMarkup XML-like parser and escaping helpers, the main loop, threading, files, paths, environment, process spawning, a GVariant subset, GOptionContext, GKeyFile, checksums, GDateTime and GRegex. APIs follow upstream GLib names and signatures so applications can switch between DTK and real GLib via include paths and pkg-config. Known gaps include POSIX ERE-only regular expressions, partial GDateTime time zone support, no custom memory vtables and no Unicode collation/locales.
 */
/* --- GNU toolchain macros (hard dependency by design, see DTK_PLAN) --- */
#define G_GNUC_CONST __attribute__((__const__))
#define G_GNUC_PURE __attribute__((__pure__))
#define G_GNUC_MALLOC __attribute__((__malloc__))
#define G_GNUC_HOT __attribute__((__hot__))
#define G_GNUC_COLD __attribute__((__cold__))
#define G_GNUC_UNUSED __attribute__((__unused__))
#define G_GNUC_NORETURN __attribute__((__noreturn__))
#define G_GNUC_NO_INLINE __attribute__((__noinline__))
#define G_GNUC_ALWAYS_INLINE __attribute__((__always_inline__)) inline
#define G_GNUC_PRINTF(fmt, args) __attribute__((__format__(__printf__, fmt, args)))
#define G_GNUC_NULL_TERMINATED
#define G_GNUC_WARN_UNUSED_RESULT __attribute__((__warn_unused_result__))
#define G_GNUC_ALLOC_SIZE(x) __attribute__((__alloc_size__(x)))
#define G_GNUC_DEPRECATED __attribute__((__deprecated__))
#define G_GNUC_DEPRECATED_FOR(f) __attribute__((__deprecated__))
#ifndef G_GNUC_FLAG_ENUM
#define G_GNUC_FLAG_ENUM
#endif
#define G_GNUC_INTERNAL __attribute__((__visibility__("hidden")))
#define G_GNUC_EXTENSION __extension__
#define G_GNUC_BEGIN_IGNORE_DEPRECATIONS \
	_Pragma("GCC diagnostic push") \
	_Pragma("GCC diagnostic ignored \"-Wdeprecated-declarations\"")
#define G_GNUC_END_IGNORE_DEPRECATIONS _Pragma("GCC diagnostic pop")
#define G_DEPRECATED __attribute__((__deprecated__))
#define G_DEPRECATED_FOR(f) __attribute__((__deprecated__))
#define G_UNAVAILABLE(maj, min) __attribute__((__deprecated__))

#define GLIB_AVAILABLE_IN_ALL
#define GLIB_AVAILABLE_IN_2_0
#define GLIB_AVAILABLE_IN_2_26
#define GLIB_AVAILABLE_IN_2_30
#define GLIB_AVAILABLE_IN_2_32
#define GLIB_AVAILABLE_IN_2_34
#define GLIB_AVAILABLE_IN_2_36
#define GLIB_AVAILABLE_IN_2_38
#define GLIB_AVAILABLE_IN_2_40
#define GLIB_AVAILABLE_IN_2_44
#define GLIB_AVAILABLE_IN_2_50
#define GLIB_AVAILABLE_IN_2_54
#define GLIB_AVAILABLE_IN_2_58
#define GLIB_AVAILABLE_IN_2_60
#define GLIB_AVAILABLE_IN_2_64
#define GLIB_AVAILABLE_IN_2_68
#define GLIB_AVAILABLE_IN_2_70
#define GLIB_AVAILABLE_IN_2_74
#define GLIB_AVAILABLE_IN_2_76
#define GLIB_AVAILABLE_IN_2_80
#define GLIB_AVAILABLE_IN_2_88
#define GLIB_AVAILABLE_IN_2_90
#define GLIB_AVAILABLE_ENUMERATOR_IN_2_74
#define GLIB_DEPRECATED_IN_2_0
#define GLIB_DEPRECATED_IN_2_58_FOR(f)
#define GLIB_DEPRECATED_IN_2_62_FOR(f)
#define GLIB_DEPRECATED_IN_2_68_FOR(f)
#define GLIB_DEPRECATED_IN_2_70_FOR(f)

/* Public symbols are default-visible even with -fvisibility=hidden. */
#define _GLIB_EXTERN extern __attribute__((__visibility__("default")))

/**
 * G_STRINGIFY:
 * @macro_or_string: the macro or string to stringify.
 *
 * Converts a macro argument to a string literal.
 */
#define G_STRINGIFY(macro_or_string) G_STRINGIFY_ARG(macro_or_string)
/**
 * G_STRINGIFY_ARG:
 * @contents: the token to stringify.
 *
 * Helper macro that stringifies its argument.
 */
#define G_STRINGIFY_ARG(contents) #contents
/**
 * G_PASTE_ARGS:
 * @identifier1: first token.
 * @identifier2: second token.
 *
 * Token-pasting helper.
 */
#define G_PASTE_ARGS(identifier1, identifier2) identifier1 ## identifier2
/**
 * G_PASTE:
 * @identifier1: first token.
 * @identifier2: second token.
 *
 * Concatenates two tokens after macro expansion.
 */
#define G_PASTE(identifier1, identifier2) G_PASTE_ARGS(identifier1, identifier2)

/**
 * G_LIKELY:
 * @expr: the expression to evaluate.
 *
 * Hints to the compiler that @expr is likely true.
 */
#define G_LIKELY(expr) (__builtin_expect(!!(expr), 1))
/**
 * G_UNLIKELY:
 * @expr: the expression to evaluate.
 *
 * Hints to the compiler that @expr is likely false.
 */
#define G_UNLIKELY(expr) (__builtin_expect(!!(expr), 0))
/**
 * G_STMT_START:
 *
 * Starts a statement macro; paired with %G_STMT_END.
 */
#define G_STMT_START do
/**
 * G_STMT_END:
 *
 * Ends a statement macro; paired with %G_STMT_START.
 */
#define G_STMT_END while (0)
#ifndef G_LOG_DOMAIN
/**
 * G_LOG_DOMAIN:
 *
 * Default log domain used by the logging convenience macros.
 */
#define G_LOG_DOMAIN ((gchar *) 0)
#endif
/**
 * G_N_ELEMENTS:
 * @arr: the array.
 *
 * Returns the number of elements in a statically allocated array.
 */
#define G_N_ELEMENTS(arr) (sizeof(arr) / sizeof((arr)[0]))
/**
 * G_STRUCT_OFFSET:
 * @struct_type: the structure type.
 * @member: the member name.
 *
 * Returns the byte offset of @member within @struct_type.
 */
#define G_STRUCT_OFFSET(struct_type, member) ((glong)offsetof(struct_type, member))
/**
 * G_STRUCT_MEMBER_P:
 * @struct_p: pointer to the structure.
 * @struct_offset: the byte offset.
 *
 * Returns a pointer to a struct member at @struct_offset.
 */
#define G_STRUCT_MEMBER_P(struct_p, struct_offset) \
	((gpointer)((guint8 *)(struct_p) + (glong)(struct_offset)))
/**
 * G_STRUCT_MEMBER:
 * @member_type: the member type.
 * @struct_p: pointer to the structure.
 * @struct_offset: the byte offset.
 *
 * Reads or writes a struct member of @member_type at @struct_offset.
 */
#define G_STRUCT_MEMBER(member_type, struct_p, struct_offset) \
	(*(member_type *)G_STRUCT_MEMBER_P((struct_p), (struct_offset)))
/**
 * G_ALIGNOF:
 * @type: a #GType.
 *
 * Returns the alignment requirement of @type in bytes.
 */
#define G_ALIGNOF(type) __alignof__(type)
/**
 * G_SIZEOF_MEMBER:
 * @struct_type: the structure type.
 * @member: the member name.
 *
 * Returns the size in bytes of @member within @struct_type.
 */
#define G_SIZEOF_MEMBER(struct_type, member) sizeof(((struct_type *)0)->member)
/**
 * G_STATIC_ASSERT:
 * @expr: the expression to evaluate.
 *
 * Performs a compile-time static assertion on @expr.
 */
#define G_STATIC_ASSERT(expr) _Static_assert(expr, "Static assertion failed: " #expr)
/**
 * G_STATIC_ASSERT_EXPR:
 * @expr: the expression to evaluate.
 *
 * Emits a compile-time assertion and evaluates to void.
 */
#define G_STATIC_ASSERT_EXPR(expr) ((void)sizeof(char[1 - 2 * !(expr)]))
/**
 * G_BREAKPOINT:
 *
 * Triggers a debugger breakpoint or traps.
 */
#define G_BREAKPOINT() __builtin_trap()
/**
 * G_STRFUNC:
 *
 * Expands to the current function name string.
 */
#define G_STRFUNC ((const char *)(__extension__ __PRETTY_FUNCTION__))
/**
 * G_GOFFSET_CONSTANT:
 * @val: the value to use.
 *
 * Defines an integer constant of type #goffset.
 */
#define G_GOFFSET_CONSTANT(val) ((goffset)(val))
#define G_GNUC_CHECK_VERSION(major, minor) \
	((__GNUC__ > (major)) || (__GNUC__ == (major) && __GNUC_MINOR__ >= (minor)))

/**
 * glib_typeof:
 * @x: the value.
 *
 * Expands to the type of @x.
 */
#define glib_typeof(x) __typeof__(x)
/**
 * g_has_typeof:
 * @x: the value.
 *
 * Indicates whether typeof support is available (always 1 in DTK).
 */
#define g_has_typeof(x) 1

/* --- basic types --- */
typedef int8_t gint8;
typedef uint8_t guint8;
typedef int16_t gint16;
typedef uint16_t guint16;
typedef int32_t gint32;
typedef uint32_t guint32;
typedef int64_t gint64;
typedef uint64_t guint64;
typedef char gchar;
typedef unsigned char guchar;
typedef signed short gshort;
typedef unsigned short gushort;
typedef signed int gint;
typedef unsigned int guint;
typedef signed long glong;
typedef unsigned long gulong;
typedef size_t gsize;
typedef ssize_t gssize;
typedef intptr_t gintptr;
typedef uintptr_t guintptr;
typedef float gfloat;
typedef double gdouble;
typedef int gboolean;
typedef void *gpointer;
typedef const void *gconstpointer;
typedef gint64 goffset;
/**
 * GQuark:
 *
 * An integer identifier for an interned string.
 */
typedef guint32 GQuark;

#ifndef TRUE
/**
 * TRUE:
 *
 * Boolean true value (1).
 */
#define TRUE 1
#endif
#ifndef FALSE
/**
 * FALSE:
 *
 * Boolean false value (0).
 */
#define FALSE 0
#endif
/**
 * G_MAXINT:
 *
 * Maximum value of a signed #gint.
 */
#define G_MAXINT INT32_MAX
/**
 * G_MININT:
 *
 * Minimum value of a signed #gint.
 */
#define G_MININT INT32_MIN
/**
 * G_MAXUINT:
 *
 * Maximum value of an unsigned #guint.
 */
#define G_MAXUINT UINT32_MAX
/**
 * G_MAXINT64:
 *
 * Maximum value of a signed #gint64.
 */
#define G_MAXINT64 INT64_MAX
/**
 * G_MININT64:
 *
 * Minimum value of a signed #gint64.
 */
#define G_MININT64 INT64_MIN
/**
 * G_MAXUINT64:
 *
 * Maximum value of an unsigned #guint64.
 */
#define G_MAXUINT64 UINT64_MAX
/**
 * G_MAXSIZE:
 *
 * Maximum value of a #gsize.
 */
#define G_MAXSIZE SIZE_MAX
/**
 * G_MAXSSIZE:
 *
 * Maximum value of a #gssize.
 */
#define G_MAXSSIZE ((gssize)(SIZE_MAX >> 1))
/**
 * G_MAXLONG:
 *
 * Maximum value of a #glong.
 */
#define G_MAXLONG LONG_MAX
/**
 * G_MINLONG:
 *
 * Minimum value of a #glong.
 */
#define G_MINLONG LONG_MIN
/**
 * G_MAXULONG:
 *
 * Maximum value of a #gulong.
 */
#define G_MAXULONG ULONG_MAX
/**
 * G_PI:
 *
 * The value of pi as a double-precision constant.
 */
#define G_PI 3.14159265358979323846
/**
 * G_PI_2:
 *
 * The value of pi divided by two as a double-precision constant.
 */
#define G_PI_2 1.5707963267948966192313216916397514420985846996876

/**
 * GPOINTER_TO_INT:
 * @p: the pointer.
 *
 * Casts a pointer to a signed #gint.
 */
#define GPOINTER_TO_INT(p) ((gint)(glong)(p))
/**
 * GPOINTER_TO_UINT:
 * @p: the pointer.
 *
 * Casts a pointer to an unsigned #guint.
 */
#define GPOINTER_TO_UINT(p) ((guint)(gulong)(p))
/**
 * GINT_TO_POINTER:
 * @i: the integer value.
 *
 * Casts a signed #gint to a pointer.
 */
#define GINT_TO_POINTER(i) ((gpointer)(glong)(i))
/**
 * GUINT_TO_POINTER:
 * @u: the unsigned integer.
 *
 * Casts an unsigned #guint to a pointer.
 */
#define GUINT_TO_POINTER(u) ((gpointer)(gulong)(u))
/**
 * GSIZE_TO_POINTER:
 * @s: the size value.
 *
 * Casts a #gsize to a pointer.
 */
#define GSIZE_TO_POINTER(s) ((gpointer)(gsize)(s))
/**
 * GPOINTER_TO_SIZE:
 * @p: the pointer.
 *
 * Casts a pointer to a #gsize.
 */
#define GPOINTER_TO_SIZE(p) ((gsize)(p))

#define G_GNUC_FORMAT(fmt) __attribute__((__format_arg__(fmt)))

/* --- atomic operations (GCC/Clang builtins) --- */
/**
 * g_atomic_int_get:
 * @atomic: pointer to the atomic integer.
 *
 * Atomically reads an integer value.
 */
#define g_atomic_int_get(atomic) ((gint)__atomic_load_n((atomic), __ATOMIC_SEQ_CST))
/**
 * g_atomic_int_set:
 * @atomic: pointer to the atomic integer.
 * @newval: the new value.
 *
 * Atomically replaces an integer value.
 */
#define g_atomic_int_set(atomic, newval) __atomic_store_n((atomic), (newval), __ATOMIC_SEQ_CST)
/**
 * g_atomic_int_inc:
 * @atomic: pointer to the atomic integer.
 *
 * Atomically increments an integer value.
 */
#define g_atomic_int_inc(atomic) ((void)__atomic_add_fetch((atomic), 1, __ATOMIC_SEQ_CST))
/**
 * g_atomic_int_dec_and_test:
 * @atomic: pointer to the atomic integer.
 *
 * Atomically decrements an integer and returns %TRUE if it became zero.
 */
#define g_atomic_int_dec_and_test(atomic) \
	(__atomic_sub_fetch((atomic), 1, __ATOMIC_SEQ_CST) == 0)
/**
 * g_atomic_int_add:
 * @atomic: pointer to the atomic integer.
 * @val: the value to use.
 *
 * Atomically adds a value to an integer.
 */
#define g_atomic_int_add(atomic, val) __atomic_add_fetch((atomic), (val), __ATOMIC_SEQ_CST)
#define g_atomic_int_and(atomic, val) __atomic_and_fetch((atomic), (val), __ATOMIC_SEQ_CST)
#define g_atomic_int_or(atomic, val) __atomic_or_fetch((atomic), (val), __ATOMIC_SEQ_CST)
/**
 * g_atomic_int_compare_and_exchange:
 * @atomic: pointer to the atomic integer.
 * @oldval: the expected old value.
 * @newval: the new value.
 *
 * Atomically replaces an integer if it equals the expected value.
 */
#define g_atomic_int_compare_and_exchange(atomic, oldval, newval) \
	__atomic_compare_exchange_n((atomic), &(oldval), (newval), FALSE, \
				    __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST)
/**
 * g_atomic_pointer_get:
 * @atomic: pointer to the atomic integer.
 *
 * Atomically reads a pointer value.
 */
#define g_atomic_pointer_get(atomic) __atomic_load_n((atomic), __ATOMIC_SEQ_CST)
/**
 * g_atomic_pointer_set:
 * @atomic: pointer to the atomic integer.
 * @newval: the new value.
 *
 * Atomically replaces a pointer value.
 */
#define g_atomic_pointer_set(atomic, newval) __atomic_store_n((atomic), (newval), __ATOMIC_SEQ_CST)
/**
 * g_atomic_pointer_compare_and_exchange:
 * @atomic: pointer to the atomic integer.
 * @oldval: the expected old value.
 * @newval: the new value.
 *
 * Atomically replaces a pointer if it equals the expected value.
 */
#define g_atomic_pointer_compare_and_exchange(atomic, oldval, newval) \
	__atomic_compare_exchange_n((atomic), &(oldval), (newval), FALSE, \
				    __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST)

/**
 * SECTION:glib-memory
 * @title: Memory Allocation
 * @short_description: Heap allocation and logging helpers
 *
 * DTK provides source-compatible replacements for the core GLib memory allocation and diagnostic logging functions. Allocation failures in the non-try variants abort the process, matching upstream GLib.
 */
/* --- memory --- */
/**
 * g_malloc:
 * @n_bytes: the number of bytes.
 *
 * Allocates @n_bytes bytes of memory, aborting on failure.
 *
 * Returns: a pointer to the allocated memory.
 */
_GLIB_EXTERN gpointer g_malloc(gsize n_bytes) G_GNUC_MALLOC G_GNUC_ALLOC_SIZE(1);
/**
 * g_malloc0:
 * @n_bytes: the number of bytes.
 *
 * Allocates @n_bytes bytes of zero-initialized memory, aborting on failure.
 *
 * Returns: a pointer to the zero-initialized memory.
 */
_GLIB_EXTERN gpointer g_malloc0(gsize n_bytes) G_GNUC_MALLOC G_GNUC_ALLOC_SIZE(1);
/**
 * g_try_malloc:
 * @n_bytes: the number of bytes.
 *
 * Allocates @n_bytes bytes of memory, returning %NULL on failure.
 *
 * Returns: a pointer to the allocated memory, or %NULL.
 */
_GLIB_EXTERN gpointer g_try_malloc(gsize n_bytes) G_GNUC_MALLOC G_GNUC_ALLOC_SIZE(1);
/**
 * g_try_malloc0:
 * @n_bytes: the number of bytes.
 *
 * Allocates @n_bytes bytes of zero-initialized memory, returning %NULL on failure.
 *
 * Returns: a pointer to the zero-initialized memory, or %NULL.
 *
 * Since: 2.8
 */
_GLIB_EXTERN gpointer g_try_malloc0(gsize n_bytes) G_GNUC_MALLOC G_GNUC_ALLOC_SIZE(1);
/**
 * g_realloc:
 * @mem: (nullable): the memory block, or %NULL.
 * @n_bytes: the number of bytes.
 *
 * Changes the size of the memory block at @mem to @n_bytes.
 *
 * Returns: a pointer to the resized memory block.
 */
_GLIB_EXTERN gpointer g_realloc(gpointer mem, gsize n_bytes) G_GNUC_ALLOC_SIZE(2);
/**
 * g_try_realloc:
 * @mem: (nullable): the memory block, or %NULL.
 * @n_bytes: the number of bytes.
 *
 * Changes the size of the memory block at @mem, returning %NULL on failure.
 *
 * Returns: a pointer to the resized memory block, or %NULL.
 */
_GLIB_EXTERN gpointer g_try_realloc(gpointer mem, gsize n_bytes);
/**
 * g_realloc_n:
 * @mem: (nullable): the memory block, or %NULL.
 * @n_blocks: the number of blocks.
 * @n_block_bytes: the size of each block in bytes.
 *
 * Changes the size of @mem to hold @n_blocks blocks of @n_block_bytes bytes.
 *
 * Returns: a pointer to the resized memory block.
 *
 * Since: 2.24
 */
_GLIB_EXTERN gpointer g_realloc_n(gpointer mem, gsize n_blocks, gsize n_block_bytes);
/**
 * g_free:
 * @mem: (nullable): the memory block, or %NULL.
 *
 * Frees the memory block at @mem; %NULL is ignored.
 */
_GLIB_EXTERN void g_free(gpointer mem);
_GLIB_EXTERN void g_free_sized(gpointer mem, size_t size);
/**
 * g_memdup:
 * @mem: (nullable): the memory block, or %NULL.
 * @byte_size: the number of bytes to copy.
 *
 * Copies @byte_size bytes from @mem into a newly allocated buffer.
 *
 * Returns: a newly allocated copy of @mem.
 */
_GLIB_EXTERN gpointer g_memdup(gconstpointer mem, guint byte_size) G_GNUC_MALLOC;
/**
 * g_memdup2:
 * @mem: (nullable): the memory block, or %NULL.
 * @byte_size: the number of bytes to copy.
 *
 * Copies @byte_size bytes from @mem into a newly allocated buffer.
 *
 * Returns: a newly allocated copy of @mem.
 *
 * Since: 2.68
 */
_GLIB_EXTERN gpointer g_memdup2(gconstpointer mem, gsize byte_size) G_GNUC_MALLOC;
/**
 * g_mem_set_vtable:
 * @vtable: the custom memory vtable (ignored by DTK).
 *
 * Installs a custom memory allocation vtable; retained for compatibility and not used by DTK.
 */
_GLIB_EXTERN void g_mem_set_vtable(void *vtable);
/**
 * g_error:
 * @format: a printf-style format string.
 * @...: additional arguments according to @format.
 *
 * Prints a fatal error message and aborts the program.
 *
 * Since: 2.90
 */
_GLIB_EXTERN void g_error(const gchar *format, ...) G_GNUC_PRINTF(1, 2) G_GNUC_NORETURN;
/**
 * g_warning:
 * @format: a printf-style format string.
 * @...: additional arguments according to @format.
 *
 * Prints a warning message to stderr.
 *
 * Since: 2.90
 */
_GLIB_EXTERN void g_warning(const gchar *format, ...) G_GNUC_PRINTF(1, 2);
/**
 * g_critical:
 * @format: a printf-style format string.
 * @...: additional arguments according to @format.
 *
 * Prints a critical warning message to stderr.
 *
 * Since: 2.90
 */
_GLIB_EXTERN void g_critical(const gchar *format, ...) G_GNUC_PRINTF(1, 2);
/**
 * g_message:
 * @format: a printf-style format string.
 * @...: additional arguments according to @format.
 *
 * Prints an informational message to stderr.
 *
 * Since: 2.90
 */
_GLIB_EXTERN void g_message(const gchar *format, ...) G_GNUC_PRINTF(1, 2);
/**
 * g_debug:
 * @format: a printf-style format string.
 * @...: additional arguments according to @format.
 *
 * Prints a debug message to stderr.
 *
 * Since: 2.90
 */
_GLIB_EXTERN void g_debug(const gchar *format, ...) G_GNUC_PRINTF(1, 2);
/**
 * g_print:
 * @format: a printf-style format string.
 * @...: additional arguments according to @format.
 *
 * Prints formatted output to stdout.
 */
_GLIB_EXTERN void g_print(const gchar *format, ...) G_GNUC_PRINTF(1, 2);
/**
 * g_printerr:
 * @format: a printf-style format string.
 * @...: additional arguments according to @format.
 *
 * Prints formatted output to stderr.
 */
_GLIB_EXTERN void g_printerr(const gchar *format, ...) G_GNUC_PRINTF(1, 2);

/**
 * g_new:
 * @struct_type: the structure type.
 * @n_structs: the number of structures.
 *
 * Allocates memory for @n_structs instances of @struct_type.
 */
#define g_new(struct_type, n_structs) \
	((struct_type *)g_malloc_n((n_structs), sizeof(struct_type)))
/**
 * g_new0:
 * @struct_type: the structure type.
 * @n_structs: the number of structures.
 *
 * Allocates zero-initialized memory for @n_structs instances of @struct_type.
 */
#define g_new0(struct_type, n_structs) \
	((struct_type *)g_malloc0_n((n_structs), sizeof(struct_type)))
/**
 * g_try_new:
 * @struct_type: the structure type.
 * @n_structs: the number of structures.
 *
 * Try-allocates memory for @n_structs instances of @struct_type.
 */
#define g_try_new(struct_type, n_structs) \
	((struct_type *)g_try_malloc_n((n_structs), sizeof(struct_type)))
/**
 * g_try_new0:
 * @struct_type: the structure type.
 * @n_structs: the number of structures.
 *
 * Try-allocates zero-initialized memory for @n_structs instances of @struct_type.
 */
#define g_try_new0(struct_type, n_structs) \
	((struct_type *)g_try_malloc0_n((n_structs), sizeof(struct_type)))
/**
 * g_renew:
 * @struct_type: the structure type.
 * @mem: the memory block.
 * @n_structs: the number of structures.
 *
 * Resizes a memory block for @n_structs instances of @struct_type.
 */
#define g_renew(struct_type, mem, n_structs) \
	((struct_type *)g_realloc_n((mem), (n_structs), sizeof(struct_type)))
/**
 * g_malloc_n:
 * @n_blocks: the number of blocks.
 * @n_block_bytes: the size of each block in bytes.
 *
 * Allocates memory for @n_blocks blocks of @n_block_bytes bytes.
 *
 * Returns: a pointer to the allocated memory.
 *
 * Since: 2.24
 */
_GLIB_EXTERN gpointer g_malloc_n(gsize n_blocks, gsize n_block_bytes) G_GNUC_MALLOC;
/**
 * g_malloc0_n:
 * @n_blocks: the number of blocks.
 * @n_block_bytes: the size of each block in bytes.
 *
 * Allocates zero-initialized memory for @n_blocks blocks of @n_block_bytes bytes.
 *
 * Returns: a pointer to the zero-initialized memory.
 *
 * Since: 2.24
 */
_GLIB_EXTERN gpointer g_malloc0_n(gsize n_blocks, gsize n_block_bytes) G_GNUC_MALLOC;
/**
 * g_try_malloc_n:
 * @n_blocks: the number of blocks.
 * @n_block_bytes: the size of each block in bytes.
 *
 * Try-allocates memory for @n_blocks blocks of @n_block_bytes bytes.
 *
 * Returns: a pointer to the allocated memory, or %NULL.
 *
 * Since: 2.24
 */
_GLIB_EXTERN gpointer g_try_malloc_n(gsize n_blocks, gsize n_block_bytes) G_GNUC_MALLOC;
/**
 * g_try_malloc0_n:
 * @n_blocks: the number of blocks.
 * @n_block_bytes: the size of each block in bytes.
 *
 * Try-allocates zero-initialized memory for @n_blocks blocks of @n_block_bytes bytes.
 *
 * Returns: a pointer to the zero-initialized memory, or %NULL.
 *
 * Since: 2.24
 */
_GLIB_EXTERN gpointer g_try_malloc0_n(gsize n_blocks, gsize n_block_bytes) G_GNUC_MALLOC;

_GLIB_EXTERN gpointer (g_steal_pointer)(gpointer pp);
/**
 * g_steal_pointer:
 * @pp: pointer to the pointer variable.
 *
 * Sets a pointer variable to %NULL and returns its old value.
 */
#define g_steal_pointer(pp) ((glib_typeof(*(pp)))(g_steal_pointer)(pp))

/**
 * g_clear_pointer:
 * @pp: pointer to the pointer variable.
 * @destroy: the destroy function.
 *
 * Clears a pointer variable and calls @destroy on the old value.
 */
#define g_clear_pointer(pp, destroy) \
	G_STMT_START { \
		glib_typeof(*(pp)) *_clearp = (pp); \
		if (*_clearp) { \
			glib_typeof(*_clearp) _clearv = *_clearp; \
			*_clearp = NULL; \
			(destroy)(_clearv); \
		} \
	} G_STMT_END

/* --- autocleanup helpers (GCC cleanup attribute) --- */
#define _GLIB_CLEANUP(func) __attribute__((cleanup(func)))
#define _GLIB_AUTOPTR_FUNC_NAME(TypeName) glib_autoptr_cleanup_##TypeName
#define _GLIB_AUTOPTR_CLEAR_FUNC_NAME(TypeName) glib_autoptr_clear_##TypeName
#define _GLIB_AUTOPTR_TYPENAME(TypeName) TypeName##_autoptr
#define _GLIB_AUTO_FUNC_NAME(TypeName) glib_auto_cleanup_##TypeName
/**
 * G_DEFINE_AUTOPTR_CLEANUP_FUNC:
 * @TypeName: the type name.
 * @func: the callback or cleanup function.
 *
 * Defines cleanup helpers for automatic pointer cleanup of the given type.
 */
#define G_DEFINE_AUTOPTR_CLEANUP_FUNC(TypeName, func) \
	static G_GNUC_UNUSED inline void _GLIB_AUTOPTR_CLEAR_FUNC_NAME(TypeName)(TypeName *_ptr) \
	{ if (_ptr) (func)(_ptr); } \
	static G_GNUC_UNUSED inline void _GLIB_AUTOPTR_FUNC_NAME(TypeName)(TypeName **_ptr) \
	{ _GLIB_AUTOPTR_CLEAR_FUNC_NAME(TypeName)(*_ptr); } \
	typedef TypeName *_GLIB_AUTOPTR_TYPENAME(TypeName);
#define _GLIB_DEFINE_AUTOPTR_CHAINUP(ModuleObjName, ParentName) \
	static G_GNUC_UNUSED inline void _GLIB_AUTOPTR_CLEAR_FUNC_NAME(ModuleObjName)(ModuleObjName *_ptr) \
	{ _GLIB_AUTOPTR_CLEAR_FUNC_NAME(ParentName)((ParentName *)_ptr); } \
	static G_GNUC_UNUSED inline void _GLIB_AUTOPTR_FUNC_NAME(ModuleObjName)(ModuleObjName **_ptr) \
	{ _GLIB_AUTOPTR_CLEAR_FUNC_NAME(ModuleObjName)(*_ptr); } \
	typedef ModuleObjName *_GLIB_AUTOPTR_TYPENAME(ModuleObjName);
/**
 * G_DEFINE_AUTO_CLEANUP_CLEAR_FUNC:
 * @TypeName: the type name.
 * @func: the callback or cleanup function.
 *
 * Defines a cleanup helper calling a clear function for automatic variables of the given type.
 */
#define G_DEFINE_AUTO_CLEANUP_CLEAR_FUNC(TypeName, func) \
	static G_GNUC_UNUSED inline void _GLIB_AUTO_FUNC_NAME(TypeName)(TypeName *_ptr) \
	{ (func)(_ptr); }
/**
 * G_DEFINE_AUTO_CLEANUP_FREE_FUNC:
 * @TypeName: the type name.
 * @func: the callback or cleanup function.
 * @none: the empty value.
 *
 * Defines a cleanup helper calling a free function for automatic variables of the given type.
 */
#define G_DEFINE_AUTO_CLEANUP_FREE_FUNC(TypeName, func, none) \
	static G_GNUC_UNUSED inline void _GLIB_AUTO_FUNC_NAME(TypeName)(TypeName *_ptr) \
	{ if (*_ptr != none) (func)(*_ptr); }
/**
 * g_autoptr:
 * @TypeName: the type name.
 *
 * Declares an automatic variable with pointer cleanup for the given type.
 */
#define g_autoptr(TypeName) _GLIB_CLEANUP(_GLIB_AUTOPTR_FUNC_NAME(TypeName)) _GLIB_AUTOPTR_TYPENAME(TypeName)
/**
 * g_auto:
 * @TypeName: the type name.
 *
 * Declares an automatic variable with cleanup for the given type.
 */
#define g_auto(TypeName) _GLIB_CLEANUP(_GLIB_AUTO_FUNC_NAME(TypeName)) TypeName
static G_GNUC_UNUSED inline void g_autoptr_cleanup_generic_gfree(void *pp)
{
	gpointer p = *(gpointer *)pp;
	g_free(p);
}
/**
 * g_autofree:
 *
 * Declares an automatic pointer variable freed with g_free().
 */
#define g_autofree _GLIB_CLEANUP(g_autoptr_cleanup_generic_gfree)

/* --- once initialisation --- */
/**
 * g_once_init_enter:
 * @location: (transfer full): a location holding the value.
 *
 * Begins one-time initialization of @location, returning %TRUE for the initializing thread.
 *
 * Returns: %TRUE if the caller should perform initialization.
 *
 * Since: 2.14
 */
_GLIB_EXTERN gboolean g_once_init_enter(volatile gsize *location);
/**
 * g_once_init_enter_pointer:
 * @location: a location holding the value.
 *
 * Begins one-time pointer initialization of @location.
 *
 * Returns: %TRUE if the caller should perform initialization.
 *
 * Since: 2.80
 */
_GLIB_EXTERN gboolean g_once_init_enter_pointer(gpointer location);
/**
 * g_once_init_leave:
 * @location: (transfer full): a location holding the value.
 * @result: the result.
 *
 * Completes one-time initialization of @location with @result.
 *
 * Since: 2.14
 */
_GLIB_EXTERN void g_once_init_leave(volatile gsize *location, gsize result);
/**
 * g_once_init_leave_pointer:
 * @location: a location holding the value.
 * @result: (nullable): the result.
 *
 * Completes one-time pointer initialization of @location with @result.
 *
 * Since: 2.80
 */
_GLIB_EXTERN void g_once_init_leave_pointer(gpointer location, gpointer result);

/**
 * SECTION:glib-errors
 * @title: Errors and Quarks
 * @short_description: Error objects and string interning
 *
 * GError is the standard container for recoverable errors, identified by a GQuark domain and integer code. Quarks are interned strings represented as unique unsigned integers.
 */
/* --- errors and quarks --- */
/**
 * GError:
 * @domain: the #GQuark error domain
 * @code: the numeric error code
 * @message: the human-readable error message
 *
 * The #GError structure represents a recoverable error with a domain, code and message.
 */
struct _GError {
	GQuark domain;
	gint code;
	gchar *message;
};
typedef struct _GError GError;

/**
 * G_DEFINE_QUARK:
 * @QN: the quark name.
 * @q_n: the quark function prefix.
 *
 * Defines a quark getter function named @q_n for the domain name @QN.
 */
#define G_DEFINE_QUARK(QN, q_n) \
	GQuark q_n##_quark(void); \
	GQuark q_n##_quark(void) \
	{ \
		static GQuark q; \
		if (G_UNLIKELY(q == 0)) \
			q = g_quark_from_static_string(#QN); \
		return q; \
	}

/**
 * g_quark_from_string:
 * @string: (nullable): a string, or %NULL.
 *
 * Returns the #GQuark for @string, creating it if needed.
 *
 * Returns: the #GQuark for @string.
 */
_GLIB_EXTERN GQuark g_quark_from_string(const gchar *string);
/**
 * g_quark_from_static_string:
 * @string: (nullable): a string, or %NULL.
 *
 * Returns the #GQuark for a static @string, creating it if needed.
 *
 * Returns: the #GQuark for @string.
 */
_GLIB_EXTERN GQuark g_quark_from_static_string(const gchar *string);
/**
 * g_quark_to_string:
 * @quark: a #GQuark.
 *
 * Returns the string associated with @quark.
 *
 * Returns: (transfer none): the string for @quark, or %NULL.
 */
_GLIB_EXTERN const gchar *g_quark_to_string(GQuark quark) G_GNUC_PURE;
/**
 * g_quark_try_string:
 * @string: (nullable): a string, or %NULL.
 *
 * Returns the existing #GQuark for @string, or 0 if none exists.
 *
 * Returns: the #GQuark, or 0.
 */
_GLIB_EXTERN GQuark g_quark_try_string(const gchar *string);
/**
 * g_intern_string:
 * @string: (nullable): a string.
 *
 * Returns a canonical, interned copy of @string.
 *
 * Returns: (transfer none): the canonical interned string.
 *
 * Since: 2.10
 */
_GLIB_EXTERN const gchar *g_intern_string(const gchar *string);
/**
 * g_intern_static_string:
 * @string: (nullable): a string.
 *
 * Returns a canonical, interned copy of a static @string.
 *
 * Returns: (transfer none): the canonical interned string.
 *
 * Since: 2.10
 */
_GLIB_EXTERN const gchar *g_intern_static_string(const gchar *string);

/**
 * g_error_new:
 * @domain: a #GQuark error domain.
 * @code: an error code.
 * @format: a printf-style format string.
 * @...: additional arguments according to @format.
 *
 * Creates a new #GError from a format string.
 *
 * Returns: (transfer full): a newly allocated #GError.
 */
_GLIB_EXTERN GError *g_error_new(GQuark domain, gint code, const gchar *format, ...)
	G_GNUC_PRINTF(3, 4) G_GNUC_MALLOC;
/**
 * g_error_new_literal:
 * @domain: a #GQuark error domain.
 * @code: an error code.
 * @message: an error message.
 *
 * Creates a new #GError with a literal message.
 *
 * Returns: (transfer full): a newly allocated #GError.
 */
_GLIB_EXTERN GError *g_error_new_literal(GQuark domain, gint code, const gchar *message)
	G_GNUC_MALLOC;
/**
 * g_error_new_valist:
 * @domain: a #GQuark error domain.
 * @code: an error code.
 * @format: a printf-style format string.
 * @args: a #va_list of arguments.
 *
 * Creates a new #GError from a #va_list format string.
 *
 * Returns: (transfer full): a newly allocated #GError.
 *
 * Since: 2.22
 */
_GLIB_EXTERN GError *g_error_new_valist(GQuark domain, gint code, const gchar *format,
					va_list args) G_GNUC_MALLOC;
/**
 * g_error_free:
 * @error: a #GError, or %NULL.
 *
 * Frees a #GError and its message.
 */
_GLIB_EXTERN void g_error_free(GError *error);
/**
 * g_error_copy:
 * @error: a #GError, or %NULL.
 *
 * Returns a newly allocated copy of @error.
 *
 * Returns: (transfer full): a newly allocated copy of @error.
 */
_GLIB_EXTERN GError *g_error_copy(const GError *error) G_GNUC_MALLOC;
/**
 * g_error_matches:
 * @error: (nullable): a #GError, or %NULL.
 * @domain: a #GQuark error domain.
 * @code: an error code.
 *
 * Checks whether @error matches the given @domain and @code.
 *
 * Returns: whether the error matches @domain and @code.
 */
_GLIB_EXTERN gboolean g_error_matches(const GError *error, GQuark domain, gint code) G_GNUC_PURE;
/**
 * g_set_error:
 * @err: (out) (nullable): return location for a #GError, or %NULL.
 * @domain: a #GQuark error domain.
 * @code: an error code.
 * @format: a printf-style format string.
 * @...: additional arguments according to @format.
 *
 * Sets a #GError if @err is non-NULL and not already set.
 */
_GLIB_EXTERN void g_set_error(GError **err, GQuark domain, gint code, const gchar *format, ...)
	G_GNUC_PRINTF(4, 5);
/**
 * g_set_error_literal:
 * @err: (out) (nullable): return location for a #GError, or %NULL.
 * @domain: a #GQuark error domain.
 * @code: an error code.
 * @message: an error message.
 *
 * Sets a #GError with a literal message.
 *
 * Since: 2.18
 */
_GLIB_EXTERN void g_set_error_literal(GError **err, GQuark domain, gint code,
				      const gchar *message);
/**
 * g_propagate_error:
 * @dest: (out) (optional) (nullable) (transfer full): return location for the destination error, or %NULL.
 * @src: (transfer full): the error to move, or %NULL.
 *
 * Moves @src into @dest, clearing any existing error in @dest.
 */
_GLIB_EXTERN void g_propagate_error(GError **dest, GError *src);
/**
 * g_clear_error:
 * @err: (out) (nullable): return location for a #GError, or %NULL.
 *
 * Clears a #GError at @err and frees it if set.
 */
_GLIB_EXTERN void g_clear_error(GError **err);
/**
 * g_prefix_error:
 * @err: (out) (nullable): return location for the #GError to prefix, or %NULL.
 * @format: a printf-style format string.
 * @...: additional arguments according to @format.
 *
 * Adds a formatted prefix to the message of an existing #GError.
 *
 * Since: 2.16
 */
_GLIB_EXTERN void g_prefix_error(GError **err, const gchar *format, ...) G_GNUC_PRINTF(2, 3);
_GLIB_EXTERN const gchar *g_dngettext(const gchar *domain, const gchar *msgid, const gchar *msgid_plural, gulong n) G_GNUC_FORMAT(2);
/**
 * g_propagate_prefixed_error:
 * @dest: (out) (optional) (nullable) (transfer full): return location for the destination error, or %NULL.
 * @src: (transfer full): the error to move, or %NULL.
 * @format: a printf-style format string.
 * @...: additional arguments according to @format.
 *
 * Moves @src into @dest, adding a formatted prefix to its message.
 */
_GLIB_EXTERN void g_propagate_prefixed_error(GError **dest, GError *src,
					     const gchar *format, ...) G_GNUC_PRINTF(3, 4);
_GLIB_EXTERN gboolean g_set_str(gchar **str_pointer, const gchar *new_str);
static inline guint g_steal_handle_id(guint *handle_pointer)
{
	guint handle = *handle_pointer;
	*handle_pointer = 0;
	return handle;
}
/**
 * g_clear_handle_id:
 * @tag_ptr: pointer to a handle ID
 * @clear_func: function called with the previous handle ID
 *
 * Clears a source/handler ID by stealing it and invoking @clear_func when it
 * was non-zero.
 */
#define g_clear_handle_id(tag_ptr, clear_func) G_STMT_START { \
	guint _dtk_handle_id = g_steal_handle_id(tag_ptr); \
	if (_dtk_handle_id != 0) \
		clear_func(_dtk_handle_id); \
} G_STMT_END

/**
 * SECTION:glib-strings
 * @title: Strings and UTF-8 Helpers
 * @short_description: String allocation, manipulation and UTF-8 utilities
 *
 * String helpers allocate new strings unless documented otherwise. The UTF-8 support is a compact subset covering validation, decoding and iteration; ASCII helpers operate on bytes without locale dependence.
 */
/* --- strings and ASCII/UTF-8 helpers --- */
/**
 * g_strdup:
 * @str: (nullable): a string, or %NULL.
 *
 * Returns a newly allocated copy of @str.
 *
 * Returns: (transfer full): a newly allocated copy of @str, or %NULL.
 */
_GLIB_EXTERN gchar *g_strdup(const gchar *str) G_GNUC_MALLOC;
/**
 * g_strndup:
 * @str: (nullable): a string, or %NULL.
 * @n: a length or count.
 *
 * Returns a newly allocated copy of the first @n characters of @str.
 *
 * Returns: (transfer full nullable): a newly allocated copy of @str, or %NULL.
 */
_GLIB_EXTERN gchar *g_strndup(const gchar *str, gsize n) G_GNUC_MALLOC;
/**
 * g_strdup_printf:
 * @format: a printf-style format string.
 * @...: additional arguments according to @format.
 *
 * Formats a string according to @format and returns a newly allocated result.
 *
 * Returns: (transfer full nullable): a newly allocated formatted string.
 */
_GLIB_EXTERN gchar *g_strdup_printf(const gchar *format, ...)
	G_GNUC_PRINTF(1, 2) G_GNUC_MALLOC;
/**
 * g_strdup_vprintf:
 * @format: a printf-style format string.
 * @args: a #va_list of arguments.
 *
 * Formats a string from a #va_list and returns a newly allocated result.
 *
 * Returns: (transfer full nullable): a newly allocated formatted string.
 */
_GLIB_EXTERN gchar *g_strdup_vprintf(const gchar *format, va_list args) G_GNUC_MALLOC;
/**
 * g_strconcat:
 * @string1: the first string.
 * @...: additional strings terminated by %NULL.
 *
 * Concatenates the given %NULL-terminated list of strings into a newly allocated string.
 *
 * Returns: (transfer full): a newly allocated concatenated string.
 */
_GLIB_EXTERN gchar *g_strconcat(const gchar *string1, ...) G_GNUC_MALLOC G_GNUC_NULL_TERMINATED;
/**
 * g_strjoin:
 * @separator: (nullable): the separator string, or %NULL.
 * @...: additional strings terminated by %NULL.
 *
 * Joins the given %NULL-terminated list of strings with @separator.
 *
 * Returns: (transfer full): a newly allocated joined string.
 */
_GLIB_EXTERN gchar *g_strjoin(const gchar *separator, ...) G_GNUC_MALLOC G_GNUC_NULL_TERMINATED;
/**
 * g_strjoinv:
 * @separator: (nullable): the separator string, or %NULL.
 * @str_array: a %NULL-terminated string array.
 *
 * Joins the strings in @str_array with @separator.
 *
 * Returns: (transfer full): a newly allocated joined string.
 */
_GLIB_EXTERN gchar *g_strjoinv(const gchar *separator, gchar **str_array) G_GNUC_MALLOC;
/**
 * g_strdupv:
 * @str_array: (nullable): a %NULL-terminated string array.
 *
 * Returns a newly allocated deep copy of @str_array.
 *
 * Returns: (transfer full nullable): a newly allocated copy of @str_array.
 */
_GLIB_EXTERN gchar **g_strdupv(gchar **str_array) G_GNUC_MALLOC;
/**
 * g_strsplit:
 * @string: a string.
 * @delimiter: the delimiter string.
 * @max_tokens: the maximum number of tokens to split into, or -1 for no limit.
 *
 * Splits @string at every occurrence of @delimiter.
 *
 * Returns: (transfer full): a newly allocated %NULL-terminated array of strings.
 */
_GLIB_EXTERN gchar **g_strsplit(const gchar *string, const gchar *delimiter,
				gint max_tokens) G_GNUC_MALLOC;
/**
 * g_strsplit_set:
 * @string: a string.
 * @delimiters: a string containing delimiter characters.
 * @max_tokens: the maximum number of tokens to split into, or -1 for no limit.
 *
 * Splits @string at any character in @delimiters.
 *
 * Returns: (transfer full): a newly allocated %NULL-terminated array of strings.
 *
 * Since: 2.4
 */
_GLIB_EXTERN gchar **g_strsplit_set(const gchar *string, const gchar *delimiters,
				    gint max_tokens) G_GNUC_MALLOC;
/**
 * g_strfreev:
 * @str_array: (nullable) (transfer full): a %NULL-terminated string array.
 *
 * Frees a %NULL-terminated string array and each of its strings.
 */
_GLIB_EXTERN void g_strfreev(gchar **str_array);
/**
 * g_strv_length:
 * @str_array: a %NULL-terminated string array.
 *
 * Returns the number of strings in @str_array.
 *
 * Returns: the number of non-%NULL strings.
 *
 * Since: 2.6
 */
_GLIB_EXTERN guint g_strv_length(gchar **str_array);
/**
 * g_strlcpy:
 * @dest: a string.
 * @src: a string.
 * @dest_size: the dest size.
 *
 * Copies @src into @dest, truncating to @dest_size and returning the length of @src.
 *
 * Returns: the length of @src in bytes.
 */
_GLIB_EXTERN gsize g_strlcpy(gchar *dest, const gchar *src, gsize dest_size);
/**
 * g_stpcpy:
 * @dest: destination buffer.
 * @src: source string.
 *
 * Copies @src to @dest and returns a pointer to the terminating nul byte.
 *
 * Returns: a pointer to the end of @dest.
 */
_GLIB_EXTERN gchar *g_stpcpy(gchar *dest, const gchar *src);
/**
 * g_strlcat:
 * @dest: a string.
 * @src: a string.
 * @dest_size: the dest size.
 *
 * Appends @src to @dest, truncating to @dest_size and returning the total length attempted.
 *
 * Returns: the length of the string that would have been created.
 */
_GLIB_EXTERN gsize g_strlcat(gchar *dest, const gchar *src, gsize dest_size);
/**
 * g_strcmp0:
 * @str1: (nullable): a string.
 * @str2: (nullable): a string.
 *
 * Compares @str1 and @str2, treating %NULL as an empty string.
 *
 * Returns: a negative, zero or positive comparison result.
 *
 * Since: 2.16
 */
_GLIB_EXTERN gint g_strcmp0(const gchar *str1, const gchar *str2) G_GNUC_PURE;
/**
 * g_str_equal:
 * @v1: the v1.
 * @v2: the v2.
 *
 * Compares two strings for byte-wise equality.
 *
 * Returns: %TRUE if the strings are equal.
 */
_GLIB_EXTERN gboolean g_str_equal(gconstpointer v1, gconstpointer v2) G_GNUC_PURE;
/**
 * g_str_hash:
 * @v: a pointer value.
 *
 * Computes the string hash used by #GHashTable.
 *
 * Returns: the hash value.
 */
_GLIB_EXTERN guint g_str_hash(gconstpointer v) G_GNUC_PURE;
/**
 * g_strstrip:
 * @string: a string.
 *
 * Removes leading and trailing whitespace from @string in place.
 *
 * Returns: @string.
 *
 * Since: 2.90
 */
_GLIB_EXTERN gchar *g_strstrip(gchar *string);
/**
 * g_strchomp:
 * @string: a string.
 *
 * Removes trailing whitespace from @string in place.
 *
 * Returns: (transfer full): @string.
 */
_GLIB_EXTERN gchar *g_strchomp(gchar *string);
/**
 * g_strchug:
 * @string: a string.
 *
 * Removes leading whitespace from @string in place.
 *
 * Returns: (transfer full): @string.
 */
_GLIB_EXTERN gchar *g_strchug(gchar *string);
/**
 * g_str_has_prefix:
 * @str: a string, or %NULL.
 * @prefix: the prefix to check for.
 *
 * Checks whether @str starts with @prefix.
 *
 * Returns: `TRUE` if @str starts with @prefix.
 *
 * Since: 2.2
 */
_GLIB_EXTERN gboolean g_str_has_prefix(const gchar *str, const gchar *prefix) G_GNUC_PURE;
/**
 * g_str_has_suffix:
 * @str: a string, or %NULL.
 * @suffix: the suffix to check for.
 *
 * Checks whether @str ends with @suffix.
 *
 * Returns: `TRUE` if @str ends with @suffix.
 *
 * Since: 2.2
 */
_GLIB_EXTERN gboolean g_str_has_suffix(const gchar *str, const gchar *suffix) G_GNUC_PURE;
/**
 * g_strreverse:
 * @string: a string.
 *
 * Reverses @string in place and returns it.
 *
 * Returns: (transfer full): @string.
 */
_GLIB_EXTERN gchar *g_strreverse(gchar *string);
/**
 * g_strerror:
 * @errnum: the errnum.
 *
 * Returns a string describing the system error number @errnum.
 *
 * Returns: (transfer none): a string describing the error, owned by GLib.
 */
_GLIB_EXTERN const gchar *g_strerror(gint errnum);
/**
 * g_strsignal:
 * @signum: the signum.
 *
 * Returns a string describing the signal number @signum.
 *
 * Returns: (transfer none): a string describing the signal, owned by GLib.
 */
_GLIB_EXTERN const gchar *g_strsignal(gint signum);
/**
 * g_ascii_strdown:
 * @str: a string, or %NULL.
 * @len: the length in bytes or elements.
 *
 * Converts ASCII letters in @str to lowercase.
 *
 * Returns: (transfer full): a newly allocated lowercase string.
 */
_GLIB_EXTERN gchar *g_ascii_strdown(const gchar *str, gssize len) G_GNUC_MALLOC;
/**
 * g_ascii_strup:
 * @str: a string, or %NULL.
 * @len: the length in bytes or elements.
 *
 * Converts ASCII letters in @str to uppercase.
 *
 * Returns: (transfer full): a newly allocated uppercase string.
 */
_GLIB_EXTERN gchar *g_ascii_strup(const gchar *str, gssize len) G_GNUC_MALLOC;
/**
 * g_ascii_strcasecmp:
 * @s1: a string.
 * @s2: a string.
 *
 * Compares two strings case-insensitively using ASCII rules.
 *
 * Returns: a negative, zero or positive comparison result.
 */
_GLIB_EXTERN gint g_ascii_strcasecmp(const gchar *s1, const gchar *s2) G_GNUC_PURE;
/**
 * g_ascii_strncasecmp:
 * @s1: a string.
 * @s2: a string.
 * @n: a length or count.
 *
 * Compares the first @n characters of two strings case-insensitively using ASCII rules.
 *
 * Returns: a negative, zero or positive comparison result.
 */
_GLIB_EXTERN gint g_ascii_strncasecmp(const gchar *s1, const gchar *s2, gsize n) G_GNUC_PURE;
/**
 * g_ascii_tolower:
 * @c: a character.
 *
 * Converts an ASCII uppercase character to lowercase.
 *
 * Returns: the converted lowercase character.
 */
_GLIB_EXTERN gchar g_ascii_tolower(gchar c) G_GNUC_CONST;
/**
 * g_ascii_toupper:
 * @c: a character.
 *
 * Converts an ASCII lowercase character to uppercase.
 *
 * Returns: the converted uppercase character.
 */
_GLIB_EXTERN gchar g_ascii_toupper(gchar c) G_GNUC_CONST;
/**
 * g_ascii_digit_value:
 * @c: a character.
 *
 * Returns the numeric value of an ASCII decimal digit, or -1.
 *
 * Returns: the numeric digit value, or -1 if @c is not a decimal digit.
 */
_GLIB_EXTERN gint g_ascii_digit_value(gchar c) G_GNUC_CONST;
/**
 * g_ascii_xdigit_value:
 * @c: a character.
 *
 * Returns the numeric value of an ASCII hexadecimal digit, or -1.
 *
 * Returns: the numeric digit value, or -1 if @c is not a hexadecimal digit.
 */
_GLIB_EXTERN gint g_ascii_xdigit_value(gchar c) G_GNUC_CONST;
#define G_ASCII_ALNUM  (1 << 0)
#define G_ASCII_ALPHA  (1 << 1)
#define G_ASCII_CNTRL  (1 << 2)
#define G_ASCII_DIGIT  (1 << 3)
#define G_ASCII_GRAPH  (1 << 4)
#define G_ASCII_LOWER  (1 << 5)
#define G_ASCII_PRINT  (1 << 6)
#define G_ASCII_PUNCT  (1 << 7)
#define G_ASCII_SPACE  (1 << 8)
#define G_ASCII_UPPER  (1 << 9)
#define G_ASCII_XDIGIT (1 << 10)
_GLIB_EXTERN const guint16 * const g_ascii_table;

/**
 * g_ascii_isalnum:
 * @c: a character.
 *
 * Checks whether @c is an ASCII alphanumeric character.
 *
 * Returns: `TRUE` on success, `FALSE` otherwise.
 *
 * Since: 2.90
 */
_GLIB_EXTERN gboolean g_ascii_isalnum(gchar c) G_GNUC_CONST;
/**
 * g_ascii_isalpha:
 * @c: a character.
 *
 * Checks whether @c is an ASCII alphabetic character.
 *
 * Returns: `TRUE` on success, `FALSE` otherwise.
 *
 * Since: 2.90
 */
_GLIB_EXTERN gboolean g_ascii_isalpha(gchar c) G_GNUC_CONST;
/**
 * g_ascii_isdigit:
 * @c: a character.
 *
 * Checks whether @c is an ASCII digit character.
 *
 * Returns: `TRUE` on success, `FALSE` otherwise.
 *
 * Since: 2.90
 */
_GLIB_EXTERN gboolean g_ascii_isdigit(gchar c) G_GNUC_CONST;
/**
 * g_ascii_islower:
 * @c: a character.
 *
 * Checks whether @c is an ASCII lowercase character.
 *
 * Returns: `TRUE` on success, `FALSE` otherwise.
 *
 * Since: 2.90
 */
_GLIB_EXTERN gboolean g_ascii_islower(gchar c) G_GNUC_CONST;
/**
 * g_ascii_isupper:
 * @c: a character.
 *
 * Checks whether @c is an ASCII uppercase character.
 *
 * Returns: `TRUE` on success, `FALSE` otherwise.
 *
 * Since: 2.90
 */
_GLIB_EXTERN gboolean g_ascii_isupper(gchar c) G_GNUC_CONST;
/**
 * g_ascii_isspace:
 * @c: a character.
 *
 * Checks whether @c is an ASCII whitespace character.
 *
 * Returns: `TRUE` on success, `FALSE` otherwise.
 *
 * Since: 2.90
 */
_GLIB_EXTERN gboolean g_ascii_isspace(gchar c) G_GNUC_CONST;
/**
 * g_ascii_isxdigit:
 * @c: a character.
 *
 * Checks whether @c is an ASCII hexadecimal character.
 *
 * Returns: `TRUE` on success, `FALSE` otherwise.
 *
 * Since: 2.90
 */
_GLIB_EXTERN gboolean g_ascii_isxdigit(gchar c) G_GNUC_CONST;
/**
 * g_ascii_isprint:
 * @c: a character.
 *
 * Checks whether @c is an ASCII printable character.
 *
 * Returns: `TRUE` on success, `FALSE` otherwise.
 *
 * Since: 2.90
 */
_GLIB_EXTERN gboolean g_ascii_isprint(gchar c) G_GNUC_CONST;
/**
 * g_ascii_ispunct:
 * @c: a character.
 *
 * Checks whether @c is an ASCII punctuation character.
 *
 * Returns: `TRUE` on success, `FALSE` otherwise.
 *
 * Since: 2.90
 */
_GLIB_EXTERN gboolean g_ascii_ispunct(gchar c) G_GNUC_CONST;
/**
 * g_ascii_iscntrl:
 * @c: a character.
 *
 * Checks whether @c is an ASCII control character.
 *
 * Returns: `TRUE` on success, `FALSE` otherwise.
 *
 * Since: 2.90
 */
_GLIB_EXTERN gboolean g_ascii_iscntrl(gchar c) G_GNUC_CONST;
/**
 * g_ascii_isgraph:
 * @c: a character.
 *
 * Checks whether @c is an ASCII graphical character.
 *
 * Returns: `TRUE` on success, `FALSE` otherwise.
 *
 * Since: 2.90
 */
_GLIB_EXTERN gboolean g_ascii_isgraph(gchar c) G_GNUC_CONST;
/**
 * g_ascii_strtoll:
 * @nptr: a string.
 * @endptr: (out) (optional) (nullable) (transfer none): return location for the end pointer, or %NULL.
 * @base: the base.
 *
 * Parses a signed 64-bit integer from @nptr in the given @base.
 *
 * Returns: the parsed signed 64-bit integer.
 *
 * Since: 2.12
 */
_GLIB_EXTERN gint64 g_ascii_strtoll(const gchar *nptr, gchar **endptr, guint base);
/**
 * g_ascii_strtoull:
 * @nptr: a string.
 * @endptr: (out) (optional) (nullable) (transfer none): return location for the end pointer, or %NULL.
 * @base: the base.
 *
 * Parses an unsigned 64-bit integer from @nptr in the given @base.
 *
 * Returns: the parsed unsigned 64-bit integer.
 *
 * Since: 2.2
 */
_GLIB_EXTERN guint64 g_ascii_strtoull(const gchar *nptr, gchar **endptr, guint base);
/**
 * g_ascii_strtod:
 * @nptr: a string.
 * @endptr: (out) (optional) (nullable) (transfer none): return location for the end pointer, or %NULL.
 *
 * Parses a floating-point number from @nptr.
 *
 * Returns: the parsed double value.
 */
_GLIB_EXTERN gdouble g_ascii_strtod(const gchar *nptr, gchar **endptr);

/* UTF-8 subset */
typedef guint32 gunichar;
typedef guint16 gunichar2;
/**
 * g_utf8_strlen:
 * @p: a character pointer.
 * @max: the maximum value.
 *
 * Counts the UTF-8 characters in @p, up to @max bytes.
 *
 * Returns: the number of UTF-8 characters.
 */
_GLIB_EXTERN gint g_utf8_strlen(const gchar *p, gssize max);
/**
 * g_utf8_validate:
 * @str: (array length=max_len): a string, or %NULL.
 * @max_len: the max len.
 * @end: (out) (optional) (nullable) (transfer none): return location for the end pointer, or %NULL.
 *
 * Validates @str as UTF-8 text, optionally up to @max_len bytes.
 *
 * Returns: `TRUE` if the string is valid UTF-8.
 */
_GLIB_EXTERN gboolean g_utf8_validate(const gchar *str, gssize max_len, const gchar **end);
_GLIB_EXTERN gchar *g_utf8_offset_to_pointer(const gchar *str, glong offset) G_GNUC_PURE;
_GLIB_EXTERN gchar *g_utf8_substring(const gchar *str, glong start_pos, glong end_pos) G_GNUC_MALLOC;
_GLIB_EXTERN gchar *g_utf8_collate_key_for_filename(const gchar *str, gssize len) G_GNUC_MALLOC;
/**
 * g_utf8_get_char:
 * @p: a character pointer.
 *
 * Decodes the first UTF-8 character in @p.
 *
 * Returns: the decoded Unicode character.
 */
_GLIB_EXTERN gunichar g_utf8_get_char(const gchar *p) G_GNUC_PURE;
/**
 * g_utf8_get_char_validated:
 * @p: a character pointer.
 * @max_len: the max len.
 *
 * Decodes and validates the first UTF-8 character in @p.
 *
 * Returns: the decoded character, or -1/-2 on error.
 */
_GLIB_EXTERN gunichar g_utf8_get_char_validated(const gchar *p, gssize max_len);
/**
 * g_utf8_prev_char:
 * @p: a character pointer.
 *
 * Returns a pointer to the previous UTF-8 character before @p.
 *
 * Returns: (transfer none): a pointer to the previous UTF-8 character.
 */
_GLIB_EXTERN gchar *g_utf8_prev_char(gchar *p) G_GNUC_PURE;
static inline const gchar *dtk_utf8_next_char(const gchar *p)
{
	gunichar c = (gunichar)(guchar)*p;
	gsize n;
	if (c < 0x80)
		return p + 1;
	n = (c >> 5) == 0x6 ? 2 : (c >> 4) == 0xe ? 3 :
	    (c >> 3) == 0x1e ? 4 : 1;
	return p + n;
}
/**
 * g_utf8_next_char:
 * @p: the pointer.
 *
 * Returns a pointer to the next UTF-8 character after @p.
 */
#define g_utf8_next_char(p) ((gchar *)dtk_utf8_next_char((const gchar *)(p)))

/* --- time / misc --- */
/**
 * g_get_monotonic_time:
 *
 * Returns the current monotonic time in microseconds.
 *
 * Returns: the monotonic time in microseconds.
 *
 * Since: 2.28
 */
_GLIB_EXTERN gint64 g_get_monotonic_time(void);
/**
 * g_get_real_time:
 *
 * Returns the current wall-clock time in microseconds since the Unix epoch.
 *
 * Returns: the current Unix time in microseconds.
 *
 * Since: 2.28
 */
_GLIB_EXTERN gint64 g_get_real_time(void);
/**
 * g_usleep:
 * @microseconds: the number of microseconds.
 *
 * Suspends the calling thread for @microseconds microseconds.
 */
_GLIB_EXTERN void g_usleep(gulong microseconds);
/**
 * g_path_is_absolute:
 * @file_name: a filesystem path.
 *
 * Checks whether @file_name is an absolute path.
 *
 * Returns: %TRUE if @file_name is absolute.
 */
_GLIB_EXTERN gboolean g_path_is_absolute(const gchar *file_name) G_GNUC_PURE;
/**
 * g_path_get_basename:
 * @file_name: a filesystem path.
 *
 * Returns the basename component of @file_name.
 *
 * Returns: (transfer full): a newly allocated basename string.
 */
_GLIB_EXTERN gchar *g_path_get_basename(const gchar *file_name) G_GNUC_MALLOC;
/**
 * g_path_get_dirname:
 * @file_name: a filesystem path.
 *
 * Returns the directory component of @file_name.
 *
 * Returns: (transfer full): a newly allocated directory name string.
 */
_GLIB_EXTERN gchar *g_path_get_dirname(const gchar *file_name) G_GNUC_MALLOC;
/**
 * g_get_current_dir:
 *
 * Returns the current working directory.
 *
 * Returns: (transfer full): a newly allocated absolute path string.
 */
_GLIB_EXTERN gchar *g_get_current_dir(void) G_GNUC_MALLOC;
/**
 * g_build_filename:
 * @first_element: the first path element.
 * @...: additional path elements terminated by %NULL.
 *
 * Builds a path from the given %NULL-terminated list of path elements.
 *
 * Returns: (transfer full): a newly allocated path string.
 */
_GLIB_EXTERN gchar *g_build_filename(const gchar *first_element, ...)
	G_GNUC_MALLOC G_GNUC_NULL_TERMINATED;
/**
 * g_file_test:
 * @filename: a filesystem path.
 * @test: a bitmask of #GFileTest flags.
 *
 * Tests @filename for the properties specified by @test.
 *
 * Returns: %TRUE if @test conditions hold.
 */
_GLIB_EXTERN gboolean g_file_test(const gchar *filename, gint test);

/**
 * SECTION:glib-containers
 * @title: Lists, Queues and Arrays
 * @short_description: Linked lists, queues, arrays and string buffers
 *
 * DTK implements the standard GLib container APIs: GList, GSList, GQueue, GArray, GPtrArray, GByteArray, GString, GBytes and GHashTable. Containers are not thread-safe unless stated otherwise.
 */
/* --- singly/doubly linked lists --- */
/**
 * GDestroyNotify:
 * @data: the data pointer.
 *
 * Specifies the type of a function called to free data when it is no longer needed.
 */
typedef void (*GDestroyNotify)(gpointer data);
/**
 * GHFunc:
 * @key: the key.
 * @value: the value.
 * @user_data: user data passed to the function.
 *
 * Specifies the type of a function called for each key/value pair during hash table iteration.
 */
typedef void (*GHFunc)(gpointer key, gpointer value, gpointer user_data);
/**
 * GHRFunc:
 * @key: the key.
 * @value: the value.
 * @user_data: user data passed to the function.
 *
 * Specifies the type of a predicate called for each hash table entry, returning %TRUE to remove it.
 *
 * Returns: the result of the callback.
 */
typedef gboolean (*GHRFunc)(gpointer key, gpointer value, gpointer user_data);
/**
 * GFunc:
 * @data: the data pointer.
 * @user_data: user data passed to the function.
 *
 * Specifies the type of a function called for each element during iteration.
 */
typedef void (*GFunc)(gpointer data, gpointer user_data);
/**
 * GCompareFunc:
 * @a: the first value.
 * @b: the second value.
 *
 * Specifies the type of a two-argument comparison function.
 *
 * Returns: the callback result.
 */
typedef gint (*GCompareFunc)(gconstpointer a, gconstpointer b);
/**
 * GCompareDataFunc:
 * @a: the first value.
 * @b: the second value.
 * @user_data: user data passed to the function.
 *
 * Specifies the type of a comparison function with an additional user data pointer.
 *
 * Returns: the callback result.
 */
typedef gint (*GCompareDataFunc)(gconstpointer a, gconstpointer b, gpointer user_data);
/**
 * GEqualFunc:
 * @a: the first value.
 * @b: the second value.
 *
 * Specifies the type of a two-argument equality predicate.
 *
 * Returns: the result of the callback.
 */
typedef gboolean (*GEqualFunc)(gconstpointer a, gconstpointer b);
/**
 * GHashFunc:
 * @key: the key.
 *
 * Specifies the type of a hash function.
 *
 * Returns: the callback result.
 */
typedef guint (*GHashFunc)(gconstpointer key);

/**
 * GList:
 * @data: a pointer to the element or data
 * @next: the next node or element
 * @prev: the previous node
 *
 * The #GList structure is a doubly-linked list node with public fields.
 */
struct _GList {
	gpointer data;
	struct _GList *next;
	struct _GList *prev;
};
typedef struct _GList GList;

/**
 * GSList:
 * @data: a pointer to the element or data
 * @next: the next node or element
 *
 * The #GSList structure is a singly-linked list node with public fields.
 */
struct _GSList {
	gpointer data;
	struct _GSList *next;
};
typedef struct _GSList GSList;

/**
 * g_list_append:
 * @list: (nullable): a #GList.
 * @data: (nullable): the data pointer.
 *
 * Adds a new node containing @data at the end of @list.
 *
 * Returns: (transfer none): @list.
 */
_GLIB_EXTERN GList *g_list_append(GList *list, gpointer data);
/**
 * g_list_prepend:
 * @list: (nullable): a #GList.
 * @data: (nullable): the data pointer.
 *
 * Adds a new node containing @data at the start of @list.
 *
 * Returns: (transfer none): @list.
 */
_GLIB_EXTERN GList *g_list_prepend(GList *list, gpointer data);
/**
 * g_list_insert:
 * @list: (nullable): a #GList.
 * @data: (nullable): the data pointer.
 * @position: the position.
 *
 * Inserts a new node containing @data at @position in @list.
 *
 * Returns: (transfer none): @list.
 */
_GLIB_EXTERN GList *g_list_insert(GList *list, gpointer data, gint position);
/**
 * g_list_insert_sorted:
 * @list: a #GList.
 * @data: (nullable): data passed to the callback.
 * @func: the function to call.
 *
 * Inserts @data into @list, keeping it sorted using @func.
 *
 * Returns: (transfer none): @list.
 */
_GLIB_EXTERN GList *g_list_insert_sorted(GList *list, gpointer data, GCompareFunc func);
/**
 * g_list_remove:
 * @list: a #GList.
 * @data: (nullable): the data pointer.
 *
 * Removes the first node containing @data from @list.
 *
 * Returns: (transfer none): the new head of the list.
 */
_GLIB_EXTERN GList *g_list_remove(GList *list, gconstpointer data);
/**
 * g_list_remove_link:
 * @list: a #GList.
 * @llink: a #GList.
 *
 * Removes @llink from @list without freeing it.
 *
 * Returns: (transfer none): the new head of the list.
 */
_GLIB_EXTERN GList *g_list_remove_link(GList *list, GList *llink);
/**
 * g_list_delete_link:
 * @list: a #GList.
 * @link_: a #GList.
 *
 * Removes and frees @link_ from @list.
 *
 * Returns: (transfer none): the new head of the list.
 */
_GLIB_EXTERN GList *g_list_delete_link(GList *list, GList *link_);
_GLIB_EXTERN GList *g_list_insert_before(GList *list, GList *sibling, gpointer data);
_GLIB_EXTERN GList *g_list_insert_before_link(GList *list, GList *sibling, GList *link_);
_GLIB_EXTERN void g_clear_list(GList **list_ptr, GDestroyNotify destroy);
_GLIB_EXTERN void g_clear_slist(GSList **list_ptr, GDestroyNotify destroy);
/**
 * g_list_remove_all:
 * @list: a #GList.
 * @data: (nullable): the data pointer.
 *
 * Removes all nodes containing @data from @list.
 *
 * Returns: (transfer none): the new head of the list.
 */
_GLIB_EXTERN GList *g_list_remove_all(GList *list, gconstpointer data);
/**
 * g_list_free:
 * @list: a #GList.
 *
 * Frees all nodes of @list, but not the element data.
 */
_GLIB_EXTERN void g_list_free(GList *list);
/**
 * g_list_free_full:
 * @list: a #GList.
 * @free_func: a #GDestroyNotify used to free each element, or %NULL.
 *
 * Frees all nodes of @list and each element with @free_func.
 *
 * Since: 2.28
 */
_GLIB_EXTERN void g_list_free_full(GList *list, GDestroyNotify free_func);
/**
 * g_list_free_1:
 * @list: a #GList.
 *
 * Frees the single node @list.
 */
_GLIB_EXTERN void g_list_free_1(GList *list);
/**
 * g_list_alloc:
 *
 * Allocates an empty #GList node.
 *
 * Returns: (transfer none): a newly allocated #GList node.
 */
_GLIB_EXTERN GList *g_list_alloc(void);
/**
 * g_list_find:
 * @list: a #GList.
 * @data: (nullable): the data pointer.
 *
 * Finds the first node in @list containing @data.
 *
 * Returns: (transfer none): the found node, or %NULL.
 */
_GLIB_EXTERN GList *g_list_find(GList *list, gconstpointer data);
/**
 * g_list_find_custom:
 * @list: a #GList.
 * @data: (nullable): data passed to the callback.
 * @func: the function to call.
 *
 * Finds the first node in @list matching @data using @func.
 *
 * Returns: (transfer none): the found node, or %NULL.
 */
_GLIB_EXTERN GList *g_list_find_custom(GList *list, gconstpointer data, GCompareFunc func);
/**
 * g_list_nth:
 * @list: a #GList.
 * @n: a length or count.
 *
 * Returns the node at @n in @list.
 *
 * Returns: (transfer none): the node, or %NULL.
 */
_GLIB_EXTERN GList *g_list_nth(GList *list, guint n);
/**
 * g_list_nth_data:
 * @list: a #GList.
 * @n: a length or count.
 *
 * Returns the data of the node at @n in @list.
 *
 * Returns: the node data, or %NULL.
 */
_GLIB_EXTERN gpointer g_list_nth_data(GList *list, guint n);
/**
 * g_list_last:
 * @list: a #GList.
 *
 * Returns the last node in @list.
 *
 * Returns: (transfer none): the last node, or %NULL.
 */
_GLIB_EXTERN GList *g_list_last(GList *list);
/**
 * g_list_first:
 * @list: a #GList.
 *
 * Returns the first node in @list.
 *
 * Returns: (transfer none): the first node, or %NULL.
 */
_GLIB_EXTERN GList *g_list_first(GList *list);
/**
 * g_list_length:
 * @list: a #GList.
 *
 * Counts the nodes in @list.
 *
 * Returns: the number of nodes.
 */
_GLIB_EXTERN guint g_list_length(GList *list);
/**
 * g_list_index:
 * @list: a #GList.
 * @data: (nullable): the data pointer.
 *
 * Returns the position of the first node containing @data, or -1.
 *
 * Returns: the index of the node, or -1.
 */
_GLIB_EXTERN gint g_list_index(GList *list, gconstpointer data);
/**
 * g_list_position:
 * @list: a #GList.
 * @llink: a #GList.
 *
 * Returns the position of @llink in @list, or -1.
 *
 * Returns: the position of the node, or -1.
 */
_GLIB_EXTERN gint g_list_position(GList *list, GList *llink);
/**
 * g_list_copy:
 * @list: a #GList.
 *
 * Returns a shallow copy of @list.
 *
 * Returns: (transfer none): a newly allocated copy of @list.
 */
_GLIB_EXTERN GList *g_list_copy(GList *list);
/**
 * g_list_reverse:
 * @list: a #GList.
 *
 * Reverses @list in place and returns the new head.
 *
 * Returns: (transfer none): @list.
 */
_GLIB_EXTERN GList *g_list_reverse(GList *list);
/**
 * g_list_concat:
 * @list1: a #GList.
 * @list2: a #GList.
 *
 * Joins @list2 onto the end of @list1.
 *
 * Returns: (transfer none): @list1.
 */
_GLIB_EXTERN GList *g_list_concat(GList *list1, GList *list2);
/**
 * g_list_sort:
 * @list: a #GList.
 * @compare_func: the comparison function.
 *
 * Sorts @list using @compare_func.
 *
 * Returns: (transfer none): @list.
 */
_GLIB_EXTERN GList *g_list_sort(GList *list, GCompareFunc compare_func);
/**
 * g_list_foreach:
 * @list: a #GList.
 * @func: the function to call.
 * @user_data: (nullable): user data passed to the callback.
 *
 * Calls @func for each node in @list.
 */
_GLIB_EXTERN void g_list_foreach(GList *list, GFunc func, gpointer user_data);

/**
 * g_slist_append:
 * @list: (nullable): a #GSList.
 * @data: (nullable): the data pointer.
 *
 * Adds a new node containing @data at the end of @list.
 *
 * Returns: (transfer none): @list.
 */
_GLIB_EXTERN GSList *g_slist_append(GSList *list, gpointer data);
/**
 * g_slist_prepend:
 * @list: (nullable): a #GSList.
 * @data: (nullable): the data pointer.
 *
 * Adds a new node containing @data at the start of @list.
 *
 * Returns: (transfer none): @list.
 */
_GLIB_EXTERN GSList *g_slist_prepend(GSList *list, gpointer data);
/**
 * g_slist_insert:
 * @list: (nullable): a #GSList.
 * @data: (nullable): the data pointer.
 * @position: the position.
 *
 * Inserts a new node containing @data at @position in @list.
 *
 * Returns: (transfer none): @list.
 */
_GLIB_EXTERN GSList *g_slist_insert(GSList *list, gpointer data, gint position);
/**
 * g_slist_insert_sorted:
 * @list: a #GSList.
 * @data: (nullable): data passed to the callback.
 * @func: the function to call.
 *
 * Inserts @data into @list, keeping it sorted using @func.
 *
 * Returns: (transfer none): @list.
 */
_GLIB_EXTERN GSList *g_slist_insert_sorted(GSList *list, gpointer data, GCompareFunc func);
/**
 * g_slist_remove:
 * @list: a #GSList.
 * @data: (nullable): the data pointer.
 *
 * Removes the first node containing @data from @list.
 *
 * Returns: (transfer none): the new head of the list.
 */
_GLIB_EXTERN GSList *g_slist_remove(GSList *list, gconstpointer data);
/**
 * g_slist_remove_link:
 * @list: a #GSList.
 * @link_: a #GSList.
 *
 * Removes @link_ from @list without freeing it.
 *
 * Returns: (transfer none): the new head of the list.
 */
_GLIB_EXTERN GSList *g_slist_remove_link(GSList *list, GSList *link_);
/**
 * g_slist_delete_link:
 * @list: a #GSList.
 * @link_: a #GSList.
 *
 * Removes and frees @link_ from @list.
 *
 * Returns: (transfer none): the new head of the list.
 */
_GLIB_EXTERN GSList *g_slist_delete_link(GSList *list, GSList *link_);
/**
 * g_slist_remove_all:
 * @list: a #GSList.
 * @data: (nullable): the data pointer.
 *
 * Removes all nodes containing @data from @list.
 *
 * Returns: (transfer none): the new head of the list.
 */
_GLIB_EXTERN GSList *g_slist_remove_all(GSList *list, gconstpointer data);
/**
 * g_slist_free:
 * @list: a #GSList.
 *
 * Frees all nodes of @list, but not the element data.
 */
_GLIB_EXTERN void g_slist_free(GSList *list);
/**
 * g_slist_free_full:
 * @list: a #GSList.
 * @free_func: a #GDestroyNotify used to free each element, or %NULL.
 *
 * Frees all nodes of @list and each element with @free_func.
 *
 * Since: 2.28
 */
_GLIB_EXTERN void g_slist_free_full(GSList *list, GDestroyNotify free_func);
/**
 * g_slist_free_1:
 * @list: a #GSList.
 *
 * Frees the single node @list.
 */
_GLIB_EXTERN void g_slist_free_1(GSList *list);
/**
 * g_slist_find:
 * @list: a #GSList.
 * @data: (nullable): the data pointer.
 *
 * Finds the first node in @list containing @data.
 *
 * Returns: (transfer none): the found node, or %NULL.
 */
_GLIB_EXTERN GSList *g_slist_find(GSList *list, gconstpointer data);
/**
 * g_slist_find_custom:
 * @list: a #GSList.
 * @data: (nullable): data passed to the callback.
 * @func: the function to call.
 *
 * Finds the first node in @list matching @data using @func.
 *
 * Returns: (transfer none): the found node, or %NULL.
 */
_GLIB_EXTERN GSList *g_slist_find_custom(GSList *list, gconstpointer data, GCompareFunc func);
/**
 * g_slist_nth:
 * @list: a #GSList.
 * @n: a length or count.
 *
 * Returns the node at @n in @list.
 *
 * Returns: (transfer none): the node, or %NULL.
 */
_GLIB_EXTERN GSList *g_slist_nth(GSList *list, guint n);
/**
 * g_slist_nth_data:
 * @list: a #GSList.
 * @n: a length or count.
 *
 * Returns the data of the node at @n in @list.
 *
 * Returns: the node data, or %NULL.
 */
_GLIB_EXTERN gpointer g_slist_nth_data(GSList *list, guint n);
/**
 * g_slist_last:
 * @list: a #GSList.
 *
 * Returns the last node in @list.
 *
 * Returns: (transfer none): the last node, or %NULL.
 */
_GLIB_EXTERN GSList *g_slist_last(GSList *list);
/**
 * g_slist_length:
 * @list: a #GSList.
 *
 * Counts the nodes in @list.
 *
 * Returns: the number of nodes.
 */
_GLIB_EXTERN guint g_slist_length(GSList *list);
/**
 * g_slist_index:
 * @list: a #GSList.
 * @data: (nullable): the data pointer.
 *
 * Returns the position of the first node containing @data, or -1.
 *
 * Returns: the index of the node, or -1.
 */
_GLIB_EXTERN gint g_slist_index(GSList *list, gconstpointer data);
/**
 * g_slist_copy:
 * @list: a #GSList.
 *
 * Returns a shallow copy of @list.
 *
 * Returns: (transfer none): a newly allocated copy of @list.
 */
_GLIB_EXTERN GSList *g_slist_copy(GSList *list);
/**
 * g_slist_reverse:
 * @list: a #GSList.
 *
 * Reverses @list in place and returns the new head.
 *
 * Returns: (transfer none): @list.
 */
_GLIB_EXTERN GSList *g_slist_reverse(GSList *list);
/**
 * g_slist_concat:
 * @list1: a #GSList.
 * @list2: a #GSList.
 *
 * Joins @list2 onto the end of @list1.
 *
 * Returns: (transfer none): @list1.
 */
_GLIB_EXTERN GSList *g_slist_concat(GSList *list1, GSList *list2);
/**
 * g_slist_sort:
 * @list: a #GSList.
 * @compare_func: the comparison function.
 *
 * Sorts @list using @compare_func.
 *
 * Returns: (transfer none): @list.
 */
_GLIB_EXTERN GSList *g_slist_sort(GSList *list, GCompareFunc compare_func);
/**
 * g_slist_foreach:
 * @list: a #GSList.
 * @func: the function to call.
 * @user_data: (nullable): user data passed to the callback.
 *
 * Calls @func for each node in @list.
 */
_GLIB_EXTERN void g_slist_foreach(GSList *list, GFunc func, gpointer user_data);

/**
 * GQueue:
 * @head: the first node in the queue
 * @tail: the last node in the queue
 * @length: the number of elements
 *
 * The #GQueue structure is a double-ended queue backed by a #GList.
 */
struct _GQueue {
	GList *head;
	GList *tail;
	guint length;
};
typedef struct _GQueue GQueue;
/**
 * g_queue_new:
 *
 * Creates a new empty #GQueue.
 *
 * Returns: (transfer none): a newly allocated #GQueue.
 */
_GLIB_EXTERN GQueue *g_queue_new(void);
/**
 * g_queue_free:
 * @queue: a #GQueue.
 *
 * Frees @queue without freeing its elements.
 */
_GLIB_EXTERN void g_queue_free(GQueue *queue);
/**
 * g_queue_free_full:
 * @queue: a #GQueue.
 * @free_func: a #GDestroyNotify used to free each element, or %NULL.
 *
 * Frees @queue and its elements using @free_func.
 *
 * Since: 2.32
 */
_GLIB_EXTERN void g_queue_free_full(GQueue *queue, GDestroyNotify free_func);
/**
 * g_queue_clear:
 * @queue: a #GQueue.
 *
 * Removes all elements from @queue.
 *
 * Since: 2.14
 */
_GLIB_EXTERN void g_queue_clear(GQueue *queue);
/**
 * g_queue_is_empty:
 * @queue: a #GQueue.
 *
 * Checks whether @queue contains no elements.
 *
 * Returns: `TRUE` if the condition holds, `FALSE` otherwise.
 */
_GLIB_EXTERN gboolean g_queue_is_empty(GQueue *queue) G_GNUC_PURE;
/**
 * g_queue_get_length:
 * @queue: a #GQueue.
 *
 * Returns the number of elements in @queue.
 *
 * Returns: the number of elements.
 *
 * Since: 2.4
 */
_GLIB_EXTERN guint g_queue_get_length(GQueue *queue) G_GNUC_PURE;
/**
 * g_queue_push_head:
 * @queue: a #GQueue.
 * @data: (nullable): the data pointer.
 *
 * Adds @data to the front of @queue.
 */
_GLIB_EXTERN void g_queue_push_head(GQueue *queue, gpointer data);
/**
 * g_queue_push_tail:
 * @queue: a #GQueue.
 * @data: (nullable): the data pointer.
 *
 * Adds @data to the back of @queue.
 */
_GLIB_EXTERN void g_queue_push_tail(GQueue *queue, gpointer data);
/**
 * g_queue_pop_head:
 * @queue: a #GQueue.
 *
 * Removes and returns the element at the front of @queue.
 *
 * Returns: the data at the front of the queue, or %NULL.
 */
_GLIB_EXTERN gpointer g_queue_pop_head(GQueue *queue);
/**
 * g_queue_pop_tail:
 * @queue: a #GQueue.
 *
 * Removes and returns the element at the back of @queue.
 *
 * Returns: the data at the back of the queue, or %NULL.
 */
_GLIB_EXTERN gpointer g_queue_pop_tail(GQueue *queue);
/**
 * g_queue_peek_head:
 * @queue: a #GQueue.
 *
 * Returns the element at the front of @queue without removing it.
 *
 * Returns: the data at the front of the queue, or %NULL.
 */
_GLIB_EXTERN gpointer g_queue_peek_head(GQueue *queue) G_GNUC_PURE;
/**
 * g_queue_peek_tail:
 * @queue: a #GQueue.
 *
 * Returns the element at the back of @queue without removing it.
 *
 * Returns: the data at the back of the queue, or %NULL.
 */
_GLIB_EXTERN gpointer g_queue_peek_tail(GQueue *queue) G_GNUC_PURE;
_GLIB_EXTERN GList *g_queue_peek_nth_link(GQueue *queue, guint index_);
/**
 * g_queue_peek_nth:
 * @queue: a #GQueue.
 * @n: a length or count.
 *
 * Returns the element at position @n in @queue without removing it.
 *
 * Returns: the data at position @n, or %NULL.
 *
 * Since: 2.4
 */
_GLIB_EXTERN gpointer g_queue_peek_nth(GQueue *queue, guint n) G_GNUC_PURE;
/**
 * g_queue_find:
 * @queue: a #GQueue.
 * @data: (nullable): the data pointer.
 *
 * Finds the first list node in @queue containing @data.
 *
 * Returns: (transfer none): the found #GList node, or %NULL.
 *
 * Since: 2.4
 */
_GLIB_EXTERN GList *g_queue_find(GQueue *queue, gconstpointer data);
/**
 * g_queue_foreach:
 * @queue: a #GQueue.
 * @func: the function to call.
 * @user_data: (nullable): user data passed to the callback.
 *
 * Calls @func for each element in @queue.
 *
 * Since: 2.4
 */
_GLIB_EXTERN void g_queue_foreach(GQueue *queue, GFunc func, gpointer user_data);
/**
 * g_queue_reverse:
 * @queue: a #GQueue.
 *
 * Reverses the order of elements in @queue.
 *
 * Since: 2.4
 */
_GLIB_EXTERN void g_queue_reverse(GQueue *queue);

/* --- arrays --- */
/**
 * GArray:
 * @data: a pointer to the element or data
 * @len: the length in elements or bytes
 *
 * The #GArray structure contains a contiguous array of fixed-size elements.
 */
struct _GArray {
	gchar *data;
	guint len;
};
typedef struct _GArray GArray;
/**
 * GPtrArray:
 * @pdata: the array of pointers
 * @len: the length in elements or bytes
 *
 * The #GPtrArray structure contains a contiguous array of pointers.
 */
struct _GPtrArray {
	gpointer *pdata;
	guint len;
};
typedef struct _GPtrArray GPtrArray;
/**
 * GByteArray:
 * @data: a pointer to the element or data
 * @len: the length in elements or bytes
 *
 * The #GByteArray structure contains a contiguous array of bytes.
 */
struct _GByteArray {
	guint8 *data;
	guint len;
};
typedef struct _GByteArray GByteArray;

/**
 * g_array_new:
 * @zero_terminated: whether to add a zero terminator.
 * @clear_: whether to clear allocated memory.
 * @element_size: the element size.
 *
 * Creates a new #GArray with the given element size.
 *
 * Returns: (transfer full): a newly allocated #GArray.
 */
_GLIB_EXTERN GArray *g_array_new(gboolean zero_terminated, gboolean clear_,
				 guint element_size);
/**
 * g_array_sized_new:
 * @zero_terminated: whether to add a zero terminator.
 * @clear_: whether to clear allocated memory.
 * @element_size: the element size.
 * @reserved_size: the number of elements to preallocate.
 *
 * Creates a new #GArray preallocated for @reserved_size elements.
 *
 * Returns: (transfer full): a newly allocated #GArray.
 */
_GLIB_EXTERN GArray *g_array_sized_new(gboolean zero_terminated, gboolean clear_,
				       guint element_size, guint reserved_size);
/**
 * g_array_ref:
 * @array: an array.
 *
 * Increments the reference count of @array.
 *
 * Returns: (transfer full): @array.
 *
 * Since: 2.22
 */
_GLIB_EXTERN GArray *g_array_ref(GArray *array);
/**
 * g_array_unref:
 * @array: (transfer full): an array.
 *
 * Decrements the reference count of @array and frees it at zero.
 *
 * Since: 2.22
 */
_GLIB_EXTERN void g_array_unref(GArray *array);
/**
 * g_array_free:
 * @array: (transfer full): an array.
 * @free_segment: a boolean flag.
 *
 * Frees @array, optionally freeing its data segment.
 *
 * Returns: (transfer full): the data segment if @free_segment is %FALSE, otherwise %NULL.
 */
_GLIB_EXTERN gchar *g_array_free(GArray *array, gboolean free_segment);
/**
 * g_array_append_vals:
 * @array: an array.
 * @data: (nullable): a pointer to the data.
 * @len: the length in bytes or elements.
 *
 * Appends @len elements from @data to @array.
 *
 * Returns: (transfer none): @array.
 */
_GLIB_EXTERN GArray *g_array_append_vals(GArray *array, gconstpointer data, guint len);
/**
 * g_array_prepend_vals:
 * @array: an array.
 * @data: (nullable): a pointer to the data.
 * @len: the length in bytes or elements.
 *
 * Prepends @len elements from @data to @array.
 *
 * Returns: (transfer none): @array.
 */
_GLIB_EXTERN GArray *g_array_prepend_vals(GArray *array, gconstpointer data, guint len);
/**
 * g_array_insert_vals:
 * @array: an array.
 * @index_: the index.
 * @data: (nullable): a pointer to the data.
 * @len: the length in bytes or elements.
 *
 * Inserts @len elements from @data at @index_ in @array.
 *
 * Returns: (transfer none): @array.
 */
_GLIB_EXTERN GArray *g_array_insert_vals(GArray *array, guint index_, gconstpointer data,
					 guint len);
/**
 * g_array_set_size:
 * @array: an array.
 * @length: the length in bytes or elements.
 *
 * Sets the length of @array to @length.
 *
 * Returns: (transfer none): @array.
 */
_GLIB_EXTERN GArray *g_array_set_size(GArray *array, guint length);
/**
 * g_array_remove_index:
 * @array: an array.
 * @index_: the index.
 *
 * Removes the element at @index_, preserving order.
 *
 * Returns: (transfer none): @array.
 */
_GLIB_EXTERN GArray *g_array_remove_index(GArray *array, guint index_);
/**
 * g_array_remove_index_fast:
 * @array: an array.
 * @index_: the index.
 *
 * Removes the element at @index_ by moving the last element into its place.
 *
 * Returns: (transfer none): @array.
 */
_GLIB_EXTERN GArray *g_array_remove_index_fast(GArray *array, guint index_);
/**
 * g_array_remove_range:
 * @array: an array.
 * @index_: the index.
 * @length: the length in bytes or elements.
 *
 * Removes @length elements starting at @index_ from @array.
 *
 * Returns: (transfer none): @array.
 *
 * Since: 2.4
 */
_GLIB_EXTERN GArray *g_array_remove_range(GArray *array, guint index_, guint length);
/**
 * g_array_sort:
 * @array: an array.
 * @compare_func: the comparison function.
 *
 * Sorts @array using @compare_func.
 */
_GLIB_EXTERN void g_array_sort(GArray *array, GCompareFunc compare_func);
/**
 * g_array_sort_with_data:
 * @array: an array.
 * @compare_func: the comparison function.
 * @user_data: (nullable): user data passed to the callback.
 *
 * Sorts @array using @compare_func with additional @user_data.
 */
_GLIB_EXTERN void g_array_sort_with_data(GArray *array, GCompareDataFunc compare_func,
					 gpointer user_data);
/**
 * g_array_index:
 * @a: the first value or array.
 * @t: the element type.
 * @i: the integer value.
 *
 * Accesses element @i of type @t in a #GArray.
 */
#define g_array_index(a, t, i) (((t *)(void *)(a)->data)[(i)])
/**
 * g_array_append_val:
 * @a: the first value or array.
 * @v: the value.
 *
 * Appends one element @v to a #GArray.
 */
#define g_array_append_val(a, v) g_array_append_vals((a), &(v), 1)
/**
 * g_array_prepend_val:
 * @a: the first value or array.
 * @v: the value.
 *
 * Prepends one element @v to a #GArray.
 */
#define g_array_prepend_val(a, v) g_array_prepend_vals((a), &(v), 1)
/**
 * g_array_insert_val:
 * @a: the first value or array.
 * @i: the integer value.
 * @v: the value.
 *
 * Inserts one element @v at index @i in a #GArray.
 */
#define g_array_insert_val(a, i, v) g_array_insert_vals((a), (i), &(v), 1)

/**
 * g_ptr_array_new:
 *
 * Creates a new #GPtrArray.
 *
 * Returns: (transfer full): a newly allocated #GPtrArray.
 */
_GLIB_EXTERN GPtrArray *g_ptr_array_new(void);
/**
 * g_ptr_array_new_with_free_func:
 * @element_free_func: (nullable): a #GDestroyNotify for elements, or %NULL.
 *
 * Creates a new #GPtrArray with an element free function.
 *
 * Returns: (transfer full): a newly allocated #GPtrArray.
 *
 * Since: 2.22
 */
_GLIB_EXTERN GPtrArray *g_ptr_array_new_with_free_func(GDestroyNotify element_free_func);
/**
 * g_ptr_array_sized_new:
 * @reserved_size: the number of elements to preallocate.
 *
 * Creates a new #GPtrArray preallocated for @reserved_size pointers.
 *
 * Returns: (transfer full): a newly allocated #GPtrArray.
 */
_GLIB_EXTERN GPtrArray *g_ptr_array_sized_new(guint reserved_size);
_GLIB_EXTERN GPtrArray *g_ptr_array_new_null_terminated(guint reserved_size,
							 GDestroyNotify element_free_func,
							 gboolean null_terminated);
/**
 * g_ptr_array_new_full:
 * @reserved_size: the number of elements to preallocate.
 * @element_free_func: (nullable): a #GDestroyNotify for elements, or %NULL.
 *
 * Creates a new #GPtrArray with reserved space and an element free function.
 *
 * Returns: (transfer full): a newly allocated #GPtrArray.
 *
 * Since: 2.30
 */
_GLIB_EXTERN GPtrArray *g_ptr_array_new_full(guint reserved_size,
					     GDestroyNotify element_free_func);
/**
 * g_ptr_array_ref:
 * @array: a #GPtrArray.
 *
 * Increments the reference count of @array.
 *
 * Returns: (transfer full): @array.
 *
 * Since: 2.22
 */
_GLIB_EXTERN GPtrArray *g_ptr_array_ref(GPtrArray *array);
/**
 * g_ptr_array_unref:
 * @array: (transfer full): a #GPtrArray.
 *
 * Decrements the reference count of @array and frees it at zero.
 *
 * Since: 2.22
 */
_GLIB_EXTERN void g_ptr_array_unref(GPtrArray *array);
/**
 * g_ptr_array_free:
 * @array: (transfer full): a #GPtrArray.
 * @free_segment: a boolean flag.
 *
 * Frees @array, optionally freeing its pointer array.
 *
 * Returns: (transfer full nullable): the pointer array if @free_segment is %FALSE, otherwise %NULL.
 */
_GLIB_EXTERN gpointer *g_ptr_array_free(GPtrArray *array, gboolean free_segment);
/**
 * g_ptr_array_add:
 * @array: a #GPtrArray.
 * @data: (nullable): the data pointer.
 *
 * Adds @data to the end of @array.
 */
_GLIB_EXTERN void g_ptr_array_add(GPtrArray *array, gpointer data);
/**
 * g_ptr_array_insert:
 * @array: a #GPtrArray.
 * @index_: the index.
 * @data: (nullable): the data pointer.
 *
 * Inserts @data at @index_ in @array.
 *
 * Since: 2.40
 */
_GLIB_EXTERN void g_ptr_array_insert(GPtrArray *array, gint index_, gpointer data);
/**
 * g_ptr_array_remove:
 * @array: a #GPtrArray.
 * @data: (nullable): the data pointer.
 *
 * Removes the first occurrence of @data from @array.
 *
 * Returns: whether @data was found and removed.
 */
_GLIB_EXTERN gboolean g_ptr_array_remove(GPtrArray *array, gpointer data);
/**
 * g_ptr_array_remove_index:
 * @array: a #GPtrArray.
 * @index_: the index.
 *
 * Removes the pointer at @index_, preserving order.
 *
 * Returns: the removed pointer.
 */
_GLIB_EXTERN gpointer g_ptr_array_remove_index(GPtrArray *array, guint index_);
/**
 * g_ptr_array_remove_index_fast:
 * @array: a #GPtrArray.
 * @index_: the index.
 *
 * Removes the pointer at @index_ by moving the last pointer into its place.
 *
 * Returns: the removed pointer.
 */
_GLIB_EXTERN gpointer g_ptr_array_remove_index_fast(GPtrArray *array, guint index_);
/**
 * g_ptr_array_remove_range:
 * @array: a #GPtrArray.
 * @index_: the index.
 * @length: the length in bytes or elements.
 *
 * Removes @length pointers starting at @index_ from @array.
 *
 * Since: 2.4
 */
_GLIB_EXTERN void g_ptr_array_remove_range(GPtrArray *array, guint index_, guint length);
/**
 * g_ptr_array_set_size:
 * @array: a #GPtrArray.
 * @length: the length in bytes or elements.
 *
 * Sets the length of @array to @length.
 */
_GLIB_EXTERN void g_ptr_array_set_size(GPtrArray *array, gint length);
/**
 * g_ptr_array_extend:
 * @array_to_extend: a #GPtrArray.
 * @array: a #GPtrArray.
 * @copy_func: (nullable): a copy function for elements, or %NULL.
 * @user_data: (nullable): user data passed to the callback.
 *
 * Appends all pointers from @array to @array_to_extend.
 *
 * Since: 2.62
 */
_GLIB_EXTERN void g_ptr_array_extend(GPtrArray *array_to_extend, GPtrArray *array,
				     GDestroyNotify copy_func, gpointer user_data);
/**
 * g_ptr_array_foreach:
 * @array: a #GPtrArray.
 * @func: the function to call.
 * @user_data: (nullable): user data passed to the callback.
 *
 * Calls @func for each pointer in @array.
 *
 * Since: 2.4
 */
_GLIB_EXTERN void g_ptr_array_foreach(GPtrArray *array, GFunc func, gpointer user_data);
/**
 * g_ptr_array_find:
 * @haystack: a #GPtrArray.
 * @needle: (nullable): the needle.
 * @index_: (out) (optional) (nullable) (transfer full): the index.
 *
 * Finds @needle in @haystack, optionally storing its index.
 *
 * Returns: whether @needle was found.
 *
 * Since: 2.54
 */
_GLIB_EXTERN gboolean g_ptr_array_find(GPtrArray *haystack, gconstpointer needle,
				       guint *index_);
/**
 * g_ptr_array_sort:
 * @array: a #GPtrArray.
 * @compare_func: the comparison function.
 *
 * Sorts @array using @compare_func.
 */
_GLIB_EXTERN void g_ptr_array_sort(GPtrArray *array, GCompareFunc compare_func);
_GLIB_EXTERN void g_ptr_array_sort_values(GPtrArray *array, GCompareFunc compare_func);
/**
 * g_ptr_array_sort_with_data:
 * @array: a #GPtrArray.
 * @compare_func: the comparison function.
 * @user_data: (nullable): user data passed to the callback.
 *
 * Sorts @array using @compare_func with additional @user_data.
 */
_GLIB_EXTERN void g_ptr_array_sort_with_data(GPtrArray *array, GCompareDataFunc compare_func,
					     gpointer user_data);
/**
 * g_ptr_array_index:
 * @array: a #GPtrArray.
 * @index_: the index.
 *
 * Returns the pointer at index @index_ in a #GPtrArray.
 */
#define g_ptr_array_index(array, index_) ((array)->pdata[(index_)])
/**
 * g_ptr_array_len:
 * @array: a #GPtrArray.
 *
 * Returns the number of pointers in a #GPtrArray.
 */
#define g_ptr_array_len(array) ((array)->len)

/**
 * g_byte_array_new:
 *
 * Creates a new #GByteArray.
 *
 * Returns: (transfer full): a newly allocated #GByteArray.
 */
_GLIB_EXTERN GByteArray *g_byte_array_new(void);
/**
 * g_byte_array_sized_new:
 * @reserved_size: the number of elements to preallocate.
 *
 * Creates a new #GByteArray preallocated for @reserved_size bytes.
 *
 * Returns: (transfer full): a newly allocated #GByteArray.
 */
_GLIB_EXTERN GByteArray *g_byte_array_sized_new(guint reserved_size);
/**
 * g_byte_array_ref:
 * @array: a #GByteArray.
 *
 * Increments the reference count of @array.
 *
 * Returns: (transfer full): @array.
 *
 * Since: 2.22
 */
_GLIB_EXTERN GByteArray *g_byte_array_ref(GByteArray *array);
/**
 * g_byte_array_unref:
 * @array: (transfer full): a #GByteArray.
 *
 * Decrements the reference count of @array and frees it at zero.
 *
 * Since: 2.22
 */
_GLIB_EXTERN void g_byte_array_unref(GByteArray *array);
/**
 * g_byte_array_free:
 * @array: (transfer full): a #GByteArray.
 * @free_segment: a boolean flag.
 *
 * Frees @array, optionally freeing its byte segment.
 *
 * Returns: (transfer full nullable): the byte data if @free_segment is %FALSE, otherwise %NULL.
 */
_GLIB_EXTERN guint8 *g_byte_array_free(GByteArray *array, gboolean free_segment);
/**
 * g_byte_array_append:
 * @array: a #GByteArray.
 * @data: (array length=len): a pointer to the data.
 * @len: the length in bytes or elements.
 *
 * Appends @len bytes from @data to @array.
 *
 * Returns: (transfer none): @array.
 */
_GLIB_EXTERN GByteArray *g_byte_array_append(GByteArray *array, const guint8 *data,
					     guint len);
/**
 * g_byte_array_prepend:
 * @array: a #GByteArray.
 * @data: (array length=len): a pointer to the data.
 * @len: the length in bytes or elements.
 *
 * Prepends @len bytes from @data to @array.
 *
 * Returns: (transfer none): @array.
 */
_GLIB_EXTERN GByteArray *g_byte_array_prepend(GByteArray *array, const guint8 *data,
					      guint len);
/**
 * g_byte_array_set_size:
 * @array: a #GByteArray.
 * @length: the length in bytes or elements.
 *
 * Sets the length of @array to @length.
 *
 * Returns: (transfer none): @array.
 */
_GLIB_EXTERN GByteArray *g_byte_array_set_size(GByteArray *array, guint length);
/**
 * g_byte_array_remove_index:
 * @array: a #GByteArray.
 * @index_: the index.
 *
 * Removes the byte at @index_, preserving order.
 *
 * Returns: (transfer none): @array.
 */
_GLIB_EXTERN GByteArray *g_byte_array_remove_index(GByteArray *array, guint index_);
/**
 * g_byte_array_remove_range:
 * @array: a #GByteArray.
 * @index_: the index.
 * @length: the length in bytes or elements.
 *
 * Removes @length bytes starting at @index_ from @array.
 *
 * Returns: (transfer none): @array.
 *
 * Since: 2.4
 */
_GLIB_EXTERN GByteArray *g_byte_array_remove_range(GByteArray *array, guint index_,
						   guint length);

/* --- GString --- */
/**
 * GString:
 * @str: the NUL-terminated character data
 * @len: the length in elements or bytes
 * @allocated_len: the allocated buffer size in bytes
 *
 * The #GString structure is a growable string buffer with explicit length.
 */
struct _GString {
	gchar *str;
	gsize len;
	gsize allocated_len;
};
typedef struct _GString GString;
/**
 * g_string_new:
 * @init: (nullable): a string.
 *
 * Creates a new #GString initialized with @init.
 *
 * Returns: (transfer full): a newly allocated #GString.
 */
_GLIB_EXTERN GString *g_string_new(const gchar *init) G_GNUC_MALLOC;
/**
 * g_string_new_len:
 * @init: a string.
 * @len: the length in bytes or elements.
 *
 * Creates a new #GString initialized with @len bytes from @init.
 *
 * Returns: (transfer full): a newly allocated #GString.
 */
_GLIB_EXTERN GString *g_string_new_len(const gchar *init, gssize len) G_GNUC_MALLOC;
_GLIB_EXTERN GString *g_string_new_take(gchar *init) G_GNUC_MALLOC;
/**
 * g_string_sized_new:
 * @dfl_size: the initial buffer size in bytes.
 *
 * Creates a new #GString preallocated for @dfl_size bytes.
 *
 * Returns: (transfer full): a newly allocated #GString.
 */
_GLIB_EXTERN GString *g_string_sized_new(gsize dfl_size) G_GNUC_MALLOC;
/**
 * g_string_free:
 * @string: (transfer full): a #GString.
 * @free_segment: a boolean flag.
 *
 * Frees @string, optionally freeing its character data.
 *
 * Returns: (transfer full nullable): the character data if @free_segment is %FALSE, otherwise %NULL.
 */
_GLIB_EXTERN gchar *g_string_free(GString *string, gboolean free_segment);
/**
 * g_string_free_and_steal:
 * @string: (transfer full): a #GString.
 *
 * Frees @string and returns its character data without copying.
 *
 * Returns: (transfer full): the character data of @string.
 *
 * Since: 2.76
 */
_GLIB_EXTERN gchar *g_string_free_and_steal(GString *string);
/**
 * g_string_append:
 * @string: a #GString.
 * @val: a string.
 *
 * Appends @val to @string.
 *
 * Returns: (transfer none): @string.
 */
_GLIB_EXTERN GString *g_string_append(GString *string, const gchar *val);
/**
 * g_string_append_c:
 * @string: a #GString.
 * @c: a character.
 *
 * Appends character @c to @string.
 *
 * Returns: (transfer none): @string.
 */
_GLIB_EXTERN GString *g_string_append_c(GString *string, gchar c);
/**
 * g_string_append_unichar:
 * @string: a #GString
 * @wc: a Unicode character
 *
 * Converts a Unicode character into UTF-8, and appends it to the string.
 *
 * Returns: (transfer none): @string
 */
_GLIB_EXTERN GString *g_string_append_unichar(GString *string, gunichar wc);
/**
 * g_string_append_len:
 * @string: a #GString.
 * @val: a string.
 * @len: the length in bytes or elements.
 *
 * Appends @len bytes from @val to @string.
 *
 * Returns: (transfer none): @string.
 */
_GLIB_EXTERN GString *g_string_append_len(GString *string, const gchar *val, gssize len);
/**
 * g_string_append_printf:
 * @string: a #GString.
 * @format: a printf-style format string.
 * @...: additional arguments according to @format.
 *
 * Appends formatted text to @string.
 *
 * Returns: (transfer none): @string.
 */
_GLIB_EXTERN GString *g_string_append_printf(GString *string, const gchar *format, ...)
	G_GNUC_PRINTF(2, 3);
_GLIB_EXTERN void g_string_append_uri_escaped(GString *string, const gchar *unescaped, const gchar *reserved_chars_allowed, gboolean allow_utf8);
/**
 * g_string_append_vprintf:
 * @string: a #GString.
 * @format: a printf-style format string.
 * @args: a #va_list of arguments.
 *
 * Appends formatted text from a #va_list to @string.
 *
 * Returns: (transfer none): @string.
 *
 * Since: 2.14
 */
_GLIB_EXTERN GString *g_string_append_vprintf(GString *string, const gchar *format,
					      va_list args);
/**
 * g_string_prepend:
 * @string: a #GString.
 * @val: a string.
 *
 * Prepends @val to @string.
 *
 * Returns: (transfer none): @string.
 */
_GLIB_EXTERN GString *g_string_prepend(GString *string, const gchar *val);
/**
 * g_string_prepend_c:
 * @string: a #GString.
 * @c: a character.
 *
 * Prepends character @c to @string.
 *
 * Returns: (transfer none): @string.
 */
_GLIB_EXTERN GString *g_string_prepend_c(GString *string, gchar c);
/**
 * g_string_insert:
 * @string: a #GString.
 * @pos: the position.
 * @val: a string.
 *
 * Inserts @val into @string at @pos.
 *
 * Returns: (transfer none): @string.
 */
_GLIB_EXTERN GString *g_string_insert(GString *string, gssize pos, const gchar *val);
_GLIB_EXTERN GString *g_string_insert_c(GString *string, gssize pos, gchar c);
_GLIB_EXTERN GString *g_string_insert_len(GString *string, gssize pos, const gchar *val, gssize len);
_GLIB_EXTERN GString *g_string_replace(GString *string, const gchar *find, const gchar *replace, guint limit);
/**
 * g_string_erase:
 * @string: a #GString.
 * @pos: the position.
 * @len: the length in bytes or elements.
 *
 * Erases @len bytes from @string starting at @pos.
 *
 * Returns: (transfer none): @string.
 */
_GLIB_EXTERN GString *g_string_erase(GString *string, gssize pos, gssize len);
/**
 * g_string_truncate:
 * @string: a #GString.
 * @len: the length in bytes or elements.
 *
 * Truncates @string to @len bytes.
 *
 * Returns: (transfer none): @string.
 */
_GLIB_EXTERN GString *g_string_truncate(GString *string, gsize len);
/**
 * g_string_set_size:
 * @string: a #GString.
 * @len: the length in bytes or elements.
 *
 * Sets the length of @string to @len, growing or truncating it.
 *
 * Returns: (transfer none): @string.
 */
_GLIB_EXTERN GString *g_string_set_size(GString *string, gsize len);
/**
 * g_string_assign:
 * @string: a #GString.
 * @rval: a string.
 *
 * Copies @rval into @string, replacing its contents.
 */
_GLIB_EXTERN void g_string_assign(GString *string, const gchar *rval);
/**
 * g_string_printf:
 * @string: a #GString.
 * @format: a printf-style format string.
 * @...: additional arguments according to @format.
 *
 * Replaces the contents of @string with formatted text.
 *
 * Returns: (transfer none): @string.
 */
_GLIB_EXTERN GString *g_string_printf(GString *string, const gchar *format, ...)
	G_GNUC_PRINTF(2, 3);
/**
 * g_string_ascii_up:
 * @string: a #GString.
 *
 * Converts ASCII letters in @string to uppercase.
 *
 * Returns: (transfer none): @string.
 */
_GLIB_EXTERN GString *g_string_ascii_up(GString *string);
/**
 * g_string_ascii_down:
 * @string: a #GString.
 *
 * Converts ASCII letters in @string to lowercase.
 *
 * Returns: (transfer none): @string.
 */
_GLIB_EXTERN GString *g_string_ascii_down(GString *string);

/* --- GBytes --- */
/**
 * GBytes:
 *
 * An immutable reference-counted byte buffer.
 */
typedef struct _GBytes GBytes;
/**
 * g_bytes_new:
 * @data: (array length=size) (nullable): the data pointer.
 * @size: the size in bytes.
 *
 * Creates a new #GBytes from @size bytes at @data.
 *
 * Returns: (transfer full): a newly allocated #GBytes.
 *
 * Since: 2.32
 */
_GLIB_EXTERN GBytes *g_bytes_new(gconstpointer data, gsize size) G_GNUC_MALLOC;
/**
 * g_bytes_new_take:
 * @data: (array length=size) (nullable) (transfer full): the data pointer.
 * @size: the size in bytes.
 *
 * Creates a new #GBytes taking ownership of @data.
 *
 * Returns: (transfer full): a newly allocated #GBytes.
 *
 * Since: 2.32
 */
_GLIB_EXTERN GBytes *g_bytes_new_take(gpointer data, gsize size) G_GNUC_MALLOC;
/**
 * g_bytes_new_static:
 * @data: (array length=size) (nullable) (transfer full): the data pointer.
 * @size: the size in bytes.
 *
 * Creates a new #GBytes referencing static @data.
 *
 * Returns: (transfer full): a newly allocated #GBytes.
 *
 * Since: 2.32
 */
_GLIB_EXTERN GBytes *g_bytes_new_static(gconstpointer data, gsize size) G_GNUC_MALLOC;
/**
 * g_bytes_new_with_free_func:
 * @data: (array length=size) (nullable): data passed to the callback.
 * @size: the size in bytes.
 * @free_func: a #GDestroyNotify used to free each element, or %NULL.
 * @user_data: (nullable): user data passed to the callback.
 *
 * Creates a new #GBytes with a custom free function for @data.
 *
 * Returns: (transfer full): a newly allocated #GBytes.
 *
 * Since: 2.32
 */
_GLIB_EXTERN GBytes *g_bytes_new_with_free_func(gconstpointer data, gsize size,
						GDestroyNotify free_func,
						gpointer user_data) G_GNUC_MALLOC;
/**
 * g_bytes_ref:
 * @bytes: a #GBytes.
 *
 * Increments the reference count of @bytes.
 *
 * Returns: (transfer full): @bytes.
 *
 * Since: 2.32
 */
_GLIB_EXTERN GBytes *g_bytes_ref(GBytes *bytes);
/**
 * g_bytes_unref:
 * @bytes: (nullable): a #GBytes.
 *
 * Decrements the reference count of @bytes and frees it at zero.
 *
 * Since: 2.32
 */
_GLIB_EXTERN void g_bytes_unref(GBytes *bytes);
/**
 * g_bytes_get_data:
 * @bytes: a #GBytes.
 * @size: (out) (optional) (nullable) (transfer full): the size in bytes.
 *
 * Returns a pointer to the data of @bytes and optionally its size.
 *
 * Returns: a pointer to the data of @bytes.
 *
 * Since: 2.32
 */
_GLIB_EXTERN gconstpointer g_bytes_get_data(GBytes *bytes, gsize *size);
/**
 * g_bytes_get_size:
 * @bytes: a #GBytes.
 *
 * Returns the size of @bytes in bytes.
 *
 * Returns: the size of @bytes.
 *
 * Since: 2.32
 */
_GLIB_EXTERN gsize g_bytes_get_size(GBytes *bytes) G_GNUC_PURE;
/**
 * g_bytes_new_from_bytes:
 * @bytes: a #GBytes.
 * @offset: the byte offset.
 * @length: the length in bytes or elements.
 *
 * Creates a new #GBytes referencing a subrange of @bytes.
 *
 * Returns: (transfer full): a newly allocated #GBytes.
 *
 * Since: 2.32
 */
_GLIB_EXTERN GBytes *g_bytes_new_from_bytes(GBytes *bytes, gsize offset, gsize length)
	G_GNUC_MALLOC;
/**
 * g_bytes_equal:
 * @bytes1: the bytes1.
 * @bytes2: the bytes2.
 *
 * Checks whether two #GBytes values are equal.
 *
 * Returns: whether the two values are equal.
 *
 * Since: 2.32
 */
_GLIB_EXTERN gboolean g_bytes_equal(gconstpointer bytes1, gconstpointer bytes2) G_GNUC_PURE;
/**
 * g_bytes_hash:
 * @bytes: a #GBytes.
 *
 * Computes a hash value for @bytes.
 *
 * Returns: the hash value.
 *
 * Since: 2.32
 */
_GLIB_EXTERN guint g_bytes_hash(gconstpointer bytes) G_GNUC_PURE;
/**
 * g_bytes_compare:
 * @bytes1: the bytes1.
 * @bytes2: the bytes2.
 *
 * Compares two #GBytes values.
 *
 * Returns: a negative, zero or positive comparison result.
 *
 * Since: 2.32
 */
_GLIB_EXTERN gint g_bytes_compare(gconstpointer bytes1, gconstpointer bytes2) G_GNUC_PURE;

/* --- GHashTable --- */
/**
 * GHashTable:
 *
 * A hash table mapping keys to values.
 */
typedef struct _GHashTable GHashTable;
typedef struct _GHashTableIter GHashTableIter;
/**
 * GHashTableIter:
 * @table: the #GHashTable being iterated
 * @index: the current bucket index
 * @key: the current hash table key or thread key
 * @value: the current hash table value
 * @dummy: reserved for internal use
 *
 * The #GHashTableIter structure holds iteration state for a #GHashTable.
 */
struct _GHashTableIter {
	gpointer dummy1;
	gpointer dummy2;
	gpointer dummy3;
	gint dummy4;
	gboolean dummy5;
	gpointer dummy6;
};
/**
 * g_hash_table_new:
 * @hash_func: the hash function.
 * @key_equal_func: the equality function for keys.
 *
 * Creates a new #GHashTable with the given hash and equality functions.
 *
 * Returns: (transfer full): a newly allocated #GHashTable.
 */
_GLIB_EXTERN GHashTable *g_hash_table_new(GHashFunc hash_func, GEqualFunc key_equal_func);
/**
 * g_hash_table_new_full:
 * @hash_func: the hash function.
 * @key_equal_func: the equality function for keys.
 * @key_destroy_func: (nullable): a #GDestroyNotify for keys, or %NULL.
 * @value_destroy_func: (nullable): a #GDestroyNotify for values, or %NULL.
 *
 * Creates a new #GHashTable with key and value destroy functions.
 *
 * Returns: (transfer full): a newly allocated #GHashTable.
 */
_GLIB_EXTERN GHashTable *g_hash_table_new_full(GHashFunc hash_func, GEqualFunc key_equal_func,
					       GDestroyNotify key_destroy_func,
					       GDestroyNotify value_destroy_func);
/**
 * g_hash_table_ref:
 * @hash_table: a #GHashTable.
 *
 * Increments the reference count of @hash_table.
 *
 * Returns: (transfer full): @hash_table.
 *
 * Since: 2.10
 */
_GLIB_EXTERN GHashTable *g_hash_table_ref(GHashTable *hash_table);
/**
 * g_hash_table_unref:
 * @hash_table: (transfer full): a #GHashTable.
 *
 * Decrements the reference count of @hash_table and frees it at zero.
 *
 * Since: 2.10
 */
_GLIB_EXTERN void g_hash_table_unref(GHashTable *hash_table);
/**
 * g_hash_table_destroy:
 * @hash_table: a #GHashTable.
 *
 * Destroys @hash_table and frees its keys and values as configured.
 */
_GLIB_EXTERN void g_hash_table_destroy(GHashTable *hash_table);
/**
 * g_hash_table_insert:
 * @hash_table: a #GHashTable.
 * @key: (nullable): a key.
 * @value: (nullable): a value.
 *
 * Inserts @key and @value into @hash_table.
 *
 * Returns: %TRUE if the key did not exist before.
 */
_GLIB_EXTERN gboolean g_hash_table_insert(GHashTable *hash_table, gpointer key, gpointer value);
/**
 * g_hash_table_replace:
 * @hash_table: a #GHashTable.
 * @key: (nullable): a key.
 * @value: (nullable): a value.
 *
 * Inserts @key and @value, replacing an existing key on collision.
 *
 * Returns: %TRUE if the key did not exist before.
 */
_GLIB_EXTERN gboolean g_hash_table_replace(GHashTable *hash_table, gpointer key, gpointer value);
/**
 * g_hash_table_remove:
 * @hash_table: a #GHashTable.
 * @key: (nullable): a key.
 *
 * Removes @key and its value from @hash_table.
 *
 * Returns: %TRUE if the key existed and was removed.
 */
_GLIB_EXTERN gboolean g_hash_table_remove(GHashTable *hash_table, gconstpointer key);
/**
 * g_hash_table_remove_all:
 * @hash_table: a #GHashTable.
 *
 * Removes all entries from @hash_table.
 *
 * Since: 2.12
 */
_GLIB_EXTERN void g_hash_table_remove_all(GHashTable *hash_table);
/**
 * g_hash_table_lookup:
 * @hash_table: a #GHashTable.
 * @key: (nullable): a key.
 *
 * Looks up @key in @hash_table.
 *
 * Returns: the value associated with @key, or %NULL.
 */
_GLIB_EXTERN gpointer g_hash_table_lookup(GHashTable *hash_table, gconstpointer key);
/**
 * g_hash_table_contains:
 * @hash_table: a #GHashTable.
 * @key: (nullable): a key.
 *
 * Checks whether @key exists in @hash_table.
 *
 * Returns: %TRUE if @key exists.
 *
 * Since: 2.32
 */
_GLIB_EXTERN gboolean g_hash_table_contains(GHashTable *hash_table, gconstpointer key);
/**
 * g_hash_table_lookup_extended:
 * @hash_table: a #GHashTable.
 * @lookup_key: (nullable): the lookup key.
 * @orig_key: (out) (optional) (nullable) (transfer full): a pointer.
 * @value: (out) (optional) (nullable) (transfer full): a value.
 *
 * Looks up @key and also returns the stored key and value.
 *
 * Returns: %TRUE if @key was found.
 */
_GLIB_EXTERN gboolean g_hash_table_lookup_extended(GHashTable *hash_table, gconstpointer lookup_key,
						   gpointer *orig_key, gpointer *value);
/**
 * g_hash_table_steal:
 * @hash_table: a #GHashTable.
 * @key: (nullable): a key.
 *
 * Removes @key from @hash_table without calling destroy functions.
 *
 * Returns: %TRUE if @key was found and stolen.
 */
_GLIB_EXTERN gboolean g_hash_table_steal(GHashTable *hash_table, gconstpointer key);
_GLIB_EXTERN GPtrArray *g_hash_table_steal_all_keys(GHashTable *hash_table);
_GLIB_EXTERN GPtrArray *g_hash_table_steal_all_values(GHashTable *hash_table);
_GLIB_EXTERN GPtrArray *g_hash_table_get_values_as_ptr_array(GHashTable *hash_table);
/**
 * g_hash_table_size:
 * @hash_table: a #GHashTable.
 *
 * Returns the number of entries in @hash_table.
 *
 * Returns: the number of entries.
 */
_GLIB_EXTERN guint g_hash_table_size(GHashTable *hash_table) G_GNUC_PURE;
/**
 * g_hash_table_foreach:
 * @hash_table: a #GHashTable.
 * @func: the function to call.
 * @user_data: (nullable): user data passed to the callback.
 *
 * Calls @func for each key/value pair in @hash_table.
 */
_GLIB_EXTERN void g_hash_table_foreach(GHashTable *hash_table, GHFunc func, gpointer user_data);
/**
 * g_hash_table_foreach_remove:
 * @hash_table: a #GHashTable.
 * @func: the function to call.
 * @user_data: (nullable): user data passed to the callback.
 *
 * Removes each entry for which @func returns %TRUE.
 *
 * Returns: the number of entries removed.
 */
_GLIB_EXTERN guint g_hash_table_foreach_remove(GHashTable *hash_table, GHRFunc func,
					       gpointer user_data);
/**
 * g_hash_table_get_keys:
 * @hash_table: a #GHashTable.
 *
 * Returns a #GList containing the keys of @hash_table.
 *
 * Returns: (transfer container): a newly allocated #GList of keys.
 *
 * Since: 2.14
 */
_GLIB_EXTERN GList *g_hash_table_get_keys(GHashTable *hash_table);
_GLIB_EXTERN GPtrArray *g_hash_table_get_keys_as_ptr_array(GHashTable *hash_table);
/**
 * g_hash_table_iter_init:
 * @iter: a #GHashTableIter.
 * @hash_table: a #GHashTable.
 *
 * Initializes @iter to iterate over @hash_table.
 *
 * Since: 2.16
 */
_GLIB_EXTERN void g_hash_table_iter_init(GHashTableIter *iter, GHashTable *hash_table);
/**
 * g_hash_table_iter_next:
 * @iter: a #GHashTableIter.
 * @key: (out) (optional) (nullable) (transfer full): a key.
 * @value: (out) (optional) (nullable) (transfer full): a value.
 *
 * Advances @iter and returns the next key and value.
 *
 * Returns: %TRUE if another entry was returned.
 *
 * Since: 2.16
 */
_GLIB_EXTERN gboolean g_hash_table_iter_next(GHashTableIter *iter, gpointer *key, gpointer *value);
/**
 * g_hash_table_iter_get_hash_table:
 * @iter: a #GHashTableIter.
 *
 * Returns the #GHashTable being iterated by @iter.
 *
 * Returns: (transfer none): the #GHashTable.
 *
 * Since: 2.16
 */
_GLIB_EXTERN GHashTable *g_hash_table_iter_get_hash_table(GHashTableIter *iter);
/**
 * g_hash_table_iter_remove:
 * @iter: a #GHashTableIter.
 *
 * Removes the current entry from the hash table during iteration.
 *
 * Since: 2.16
 */
_GLIB_EXTERN void g_hash_table_iter_remove(GHashTableIter *iter);
/**
 * g_hash_table_iter_steal:
 * @iter: a #GHashTableIter.
 *
 * Removes the current entry without destroying its key and value.
 *
 * Since: 2.16
 */
_GLIB_EXTERN void g_hash_table_iter_steal(GHashTableIter *iter);
/**
 * g_hash_table_get_values:
 * @hash_table: a #GHashTable.
 *
 * Returns a #GList containing the values of @hash_table.
 *
 * Returns: (transfer container): a newly allocated #GList of values.
 *
 * Since: 2.14
 */
_GLIB_EXTERN GList *g_hash_table_get_values(GHashTable *hash_table);
/**
 * g_direct_hash:
 * @v: (nullable): a pointer value.
 *
 * Hashes a pointer value directly.
 *
 * Returns: the hash value for @v.
 */
_GLIB_EXTERN guint g_direct_hash(gconstpointer v) G_GNUC_CONST;
/**
 * g_direct_equal:
 * @v1: (nullable): the v1.
 * @v2: (nullable): the v2.
 *
 * Compares two pointer values for equality.
 *
 * Returns: %TRUE if @v1 and @v2 are equal.
 */
_GLIB_EXTERN gboolean g_direct_equal(gconstpointer v1, gconstpointer v2) G_GNUC_CONST;
/**
 * g_int_hash:
 * @v: a pointer value.
 *
 * Hashes an integer stored at @v.
 *
 * Returns: the hash value.
 */
_GLIB_EXTERN guint g_int_hash(gconstpointer v) G_GNUC_PURE;
/**
 * g_int_equal:
 * @v1: the v1.
 * @v2: the v2.
 *
 * Compares two integers stored at @v1 and @v2.
 *
 * Returns: %TRUE if the integers are equal.
 */
_GLIB_EXTERN gboolean g_int_equal(gconstpointer v1, gconstpointer v2) G_GNUC_PURE;
/**
 * g_int64_hash:
 * @v: a pointer value.
 *
 * Hashes a 64-bit integer stored at @v.
 *
 * Returns: the hash value.
 *
 * Since: 2.22
 */
_GLIB_EXTERN guint g_int64_hash(gconstpointer v) G_GNUC_PURE;
/**
 * g_int64_equal:
 * @v1: the v1.
 * @v2: the v2.
 *
 * Compares two 64-bit integers stored at @v1 and @v2.
 *
 * Returns: %TRUE if the integers are equal.
 *
 * Since: 2.22
 */
_GLIB_EXTERN gboolean g_int64_equal(gconstpointer v1, gconstpointer v2) G_GNUC_PURE;

/**
 * SECTION:glib-main-loop
 * @title: Main Loop and Sources
 * @short_description: Event loops, contexts and sources
 *
 * GMainContext and GMainLoop provide an event loop with real ppoll() polling of GPollFD file descriptors, priorities, timeouts, wakeups and fd-based event loop integration helpers.
 */
/* --- main loop, contexts and sources --- */
/**
 * GMainContext:
 *
 * A set of event sources that can be iterated and dispatched.
 */
typedef struct _GMainContext GMainContext;
typedef struct _GMainLoop GMainLoop;
typedef struct _GSource GSource;
/**
 * GSourcePrivate:
 *
 * Internal private data for a #GSource.
 */
typedef struct _GSourcePrivate GSourcePrivate;
typedef struct _GSourceCallbackFuncs GSourceCallbackFuncs;
typedef struct _GSourceFuncs GSourceFuncs;
/**
 * GPollFD:
 * @fd: the file descriptor
 * @events: the events to poll for
 * @revents: the returned events
 *
 * The #GPollFD structure describes a file descriptor and events to poll.
 */
typedef struct _GPollFD {
	gint fd;
	gushort events;
	gushort revents;
} GPollFD;
/**
 * GIOCondition:
 * @G_IO_IN: Data is available for reading.
 * @G_IO_PRI: Priority data is available for reading.
 * @G_IO_OUT: The socket is ready for writing.
 * @G_IO_ERR: An error condition occurred on the socket.
 * @G_IO_HUP: The connection was closed by the peer.
 * @G_IO_NVAL: The file descriptor is invalid.
 *
 * A bitmask of conditions to watch for on a file descriptor.
 */
typedef enum {
	G_IO_IN = 1 << 0,
	G_IO_PRI = 1 << 1,
	G_IO_OUT = 1 << 2,
	G_IO_ERR = 1 << 3,
	G_IO_HUP = 1 << 4,
	G_IO_NVAL = 1 << 5
} GIOCondition;
/**
 * GIOStatus:
 * @G_IO_STATUS_ERROR: An error occurred.
 * @G_IO_STATUS_NORMAL: Success.
 * @G_IO_STATUS_EOF: End of file.
 * @G_IO_STATUS_AGAIN: Resource temporarily unavailable.
 *
 * Status returned from #GIOChannel operations.
 */
typedef enum {
	G_IO_STATUS_ERROR,
	G_IO_STATUS_NORMAL,
	G_IO_STATUS_EOF,
	G_IO_STATUS_AGAIN
} GIOStatus;
/**
 * GIOFlags:
 * @G_IO_FLAG_APPEND: Append mode.
 * @G_IO_FLAG_NONBLOCK: Non-blocking mode.
 * @G_IO_FLAG_IS_READABLE: Channel is readable.
 * @G_IO_FLAG_IS_WRITEABLE: Channel is writable.
 * @G_IO_FLAG_IS_SEEKABLE: Channel is seekable.
 * @G_IO_FLAG_MASK: Mask of all flags.
 * @G_IO_FLAG_GET_MASK: Mask for get_flags.
 * @G_IO_FLAG_SET_MASK: Mask for set_flags.
 *
 * Flags describing a #GIOChannel.
 */
typedef enum {
	G_IO_FLAG_APPEND = 1 << 0,
	G_IO_FLAG_NONBLOCK = 1 << 1,
	G_IO_FLAG_IS_READABLE = 1 << 2,
	G_IO_FLAG_IS_WRITEABLE = 1 << 3,
	G_IO_FLAG_IS_SEEKABLE = 1 << 4,
	G_IO_FLAG_MASK = (1 << 5) - 1,
	G_IO_FLAG_GET_MASK = G_IO_FLAG_MASK,
	G_IO_FLAG_SET_MASK = G_IO_FLAG_APPEND | G_IO_FLAG_NONBLOCK
} GIOFlags;
/**
 * GSourceFunc:
 * @user_data: user data passed to the function.
 *
 * Specifies the type of a callback invoked by a #GSource. Returning %FALSE removes the source.
 *
 * Returns: the result of the callback.
 */
typedef gboolean (*GSourceFunc)(gpointer user_data);
/**
 * GSourceOnceFunc:
 * @user_data: user data passed to the function.
 *
 * Specifies the type of a callback invoked once by a #GSource.
 */
typedef void (*GSourceOnceFunc)(gpointer user_data);
/**
 * GSourceDummyMarshal:
 *
 * Placeholder callback type for closure marshalling.
 */
typedef void (*GSourceDummyMarshal)(void);

/**
 * G_PRIORITY_HIGH:
 *
 * High priority for main loop sources (-100).
 */
#define G_PRIORITY_HIGH -100
/**
 * G_PRIORITY_DEFAULT:
 *
 * Default priority for main loop sources (0).
 */
#define G_PRIORITY_DEFAULT 0
/**
 * G_PRIORITY_HIGH_IDLE:
 *
 * Priority for high-priority idle sources (100).
 */
#define G_PRIORITY_HIGH_IDLE 100
/**
 * G_PRIORITY_DEFAULT_IDLE:
 *
 * Default priority for idle sources (200).
 */
#define G_PRIORITY_DEFAULT_IDLE 200
/**
 * G_PRIORITY_LOW:
 *
 * Low priority for main loop sources (300).
 */
#define G_PRIORITY_LOW 300

/**
 * G_SOURCE_REMOVE:
 *
 * Return value from a source callback that removes the source.
 */
#define G_SOURCE_REMOVE FALSE
/**
 * G_SOURCE_CONTINUE:
 *
 * Return value from a source callback that keeps the source.
 */
#define G_SOURCE_CONTINUE TRUE

/**
 * GSourceCallbackFuncs:
 * @ref: reference callback
 * @unref: unreference callback
 * @get: callback to fetch the current callback
 *
 * The #GSourceCallbackFuncs structure contains callbacks for managing a source callback.
 */
struct _GSourceCallbackFuncs {
	void (*ref)(gpointer cb_data);
	void (*unref)(gpointer cb_data);
	void (*get)(gpointer cb_data, GSource *source, GSourceFunc *func, gpointer *data);
};
/**
 * GSourceFuncs:
 * @prepare: virtual method that prepares the source for polling
 * @check: virtual method that checks whether the source is ready
 * @dispatch: virtual method that dispatches the source
 * @finalize: virtual finalize method
 * @closure_callback: unused closure callback field kept for layout compatibility
 * @closure_marshal: unused closure marshal field kept for layout compatibility
 *
 * The #GSourceFuncs structure contains virtual functions for a custom #GSource.
 */
struct _GSourceFuncs {
	gboolean (*prepare)(GSource *source, gint *timeout_);
	gboolean (*check)(GSource *source);
	gboolean (*dispatch)(GSource *source, GSourceFunc callback, gpointer user_data);
	void (*finalize)(GSource *source);
	GSourceFunc closure_callback;
	GSourceDummyMarshal closure_marshal;
};

/* Public GSource layout mirrors upstream GLib's leading fields; DTK
 * internal state follows at the end. */
/**
 * GSource:
 *
 * The #GSource structure represents an event source in a #GMainContext. Its leading fields mirror upstream GLib; DTK internal fields follow them.
 */
struct _GSource {
	/*< private >*/
	gpointer callback_data;
	GSourceCallbackFuncs *callback_funcs;
	const GSourceFuncs *source_funcs;
	guint ref_count;
	GMainContext *context;
	gint priority;
	guint flags;
	guint source_id;
	GSList *poll_fds;
	GSource *prev;
	GSource *next;
	char *name;
	GSourcePrivate *priv;
	/* DTK internal */
	GSourceFunc callback;
	gpointer callback_user_data;
	GDestroyNotify callback_destroy;
	gint64 ready_time; /* monotonic microseconds, -1 = none */
	gint64 interval_us;
	guint64 tag;
	gboolean in_context;
	gboolean destroyed;
	gboolean callback_destroyed;
	gboolean ready;
	gboolean can_recurse;
	gboolean dispatching;
	gboolean blocked;
	GSource *parent_source;

	void *__reserved[4];
};

typedef struct _GSourcePrivate GSourcePrivate;

/**
 * GMainLoop:
 * @context: the associated #GMainContext
 * @ref_count: the reference count
 * @is_running: whether the loop is running
 *
 * The #GMainLoop structure represents a main event loop running on a #GMainContext.
 */
struct _GMainLoop {
	GMainContext *context;
	gint ref_count;
	gboolean is_running;
};

/**
 * g_main_context_new:
 *
 * Creates a new #GMainContext.
 *
 * Returns: (transfer full): a newly allocated #GMainContext.
 */
_GLIB_EXTERN GMainContext *g_main_context_new(void);
/**
 * g_main_context_ref:
 * @context: a #GMainContext.
 *
 * Increments the reference count of @context.
 *
 * Returns: (transfer full): @context.
 */
_GLIB_EXTERN GMainContext *g_main_context_ref(GMainContext *context);
/**
 * g_main_context_unref:
 * @context: a #GMainContext.
 *
 * Decrements the reference count of @context and frees it at zero.
 */
_GLIB_EXTERN void g_main_context_unref(GMainContext *context);
/**
 * g_main_context_default:
 *
 * Returns the global default #GMainContext.
 *
 * Returns: (transfer none): the global default #GMainContext.
 */
_GLIB_EXTERN GMainContext *g_main_context_default(void);
/**
 * g_main_context_iteration:
 * @context: (nullable): a #GMainContext.
 * @may_block: a boolean flag.
 *
 * Runs a single iteration of @context, optionally blocking until an event is ready.
 *
 * Returns: %TRUE if an event was dispatched.
 */
_GLIB_EXTERN gboolean g_main_context_iteration(GMainContext *context, gboolean may_block);
/**
 * g_main_context_pending:
 * @context: (nullable): a #GMainContext.
 *
 * Checks whether @context has any ready sources or pending events.
 *
 * Returns: %TRUE if events are pending.
 */
_GLIB_EXTERN gboolean g_main_context_pending(GMainContext *context);
/**
 * g_main_context_prepare:
 * @context: (nullable): a #GMainContext.
 * @priority: (out) (optional) (nullable) (transfer full): the priority of the source.
 *
 * Prepares sources in @context for polling.
 *
 * Returns: %TRUE if sources are ready without polling.
 */
_GLIB_EXTERN gboolean g_main_context_prepare(GMainContext *context, gint *priority);
/**
 * g_main_context_query:
 * @context: (nullable): a #GMainContext.
 * @max_priority: the max priority.
 * @timeout_: (out) (transfer full): return location for the timeout, or %NULL.
 * @fds: (out) (array length=n_fds) (transfer none): a #GPollFD.
 * @n_fds: the number of file descriptors.
 *
 * Queries @context for file descriptors and a timeout to poll.
 *
 * Returns: the number of file descriptors stored in @fds.
 */
_GLIB_EXTERN gint g_main_context_query(GMainContext *context, gint max_priority,
				       gint *timeout_, GPollFD *fds, gint n_fds);
/**
 * g_main_context_check:
 * @context: (nullable): a #GMainContext.
 * @max_priority: the max priority.
 * @fds: (array length=n_fds): a #GPollFD.
 * @n_fds: the number of file descriptors.
 *
 * Updates @context after polling the given file descriptors.
 *
 * Returns: %TRUE if an event is ready to dispatch.
 */
_GLIB_EXTERN gboolean g_main_context_check(GMainContext *context, gint max_priority,
					   GPollFD *fds, gint n_fds);
/**
 * g_main_context_dispatch:
 * @context: (nullable): a #GMainContext.
 *
 * Dispatches ready events in @context.
 */
_GLIB_EXTERN void g_main_context_dispatch(GMainContext *context);
/**
 * g_main_context_wakeup:
 * @context: (nullable): a #GMainContext.
 *
 * Causes a blocked iteration of @context to wake up.
 */
_GLIB_EXTERN void g_main_context_wakeup(GMainContext *context);
/**
 * g_main_context_acquire:
 * @context: (nullable): a #GMainContext.
 *
 * Acquires ownership of @context for the calling thread.
 *
 * Returns: %TRUE if ownership was acquired.
 */
_GLIB_EXTERN gboolean g_main_context_acquire(GMainContext *context);
/**
 * g_main_context_is_owner:
 * @context: (nullable): a #GMainContext.
 *
 * Checks whether the calling thread owns @context.
 *
 * Returns: %TRUE if the calling thread owns @context.
 *
 * Since: 2.10
 */
_GLIB_EXTERN gboolean g_main_context_is_owner(GMainContext *context);
/**
 * g_main_context_release:
 * @context: (nullable): a #GMainContext.
 *
 * Releases ownership of @context.
 */
_GLIB_EXTERN void g_main_context_release(GMainContext *context);
/**
 * g_main_context_find_source_by_id:
 * @context: (nullable): a #GMainContext.
 * @source_id: the source ID.
 *
 * Finds a source in @context by its source ID.
 *
 * Returns: (transfer none): the #GSource, or %NULL.
 */
_GLIB_EXTERN GSource *g_main_context_find_source_by_id(GMainContext *context, guint source_id);
/**
 * g_main_context_find_source_by_user_data:
 * @context: (nullable): a #GMainContext.
 * @user_data: (nullable): user data passed to the callback.
 *
 * Finds a source in @context by its user data pointer.
 *
 * Returns: (transfer none nullable): the #GSource, or %NULL.
 */
_GLIB_EXTERN GSource *g_main_context_find_source_by_user_data(GMainContext *context,
							     gpointer user_data);
/**
 * g_main_context_find_source_by_funcs_user_data:
 * @context: (nullable): a #GMainContext.
 * @source_funcs: a #GSourceFuncs.
 * @user_data: (nullable): user data passed to the callback.
 *
 * Finds a source in @context by its #GSourceFuncs and user data.
 *
 * Returns: (transfer none nullable): the #GSource, or %NULL.
 */
_GLIB_EXTERN GSource *g_main_context_find_source_by_funcs_user_data(GMainContext *context,
								    GSourceFuncs *source_funcs,
								    gpointer user_data);
/**
 * g_main_context_invoke:
 * @context: (nullable): a #GMainContext.
 * @function: a #GSourceFunc.
 * @data: (nullable): the data pointer.
 *
 * Invokes @function in the thread owning @context.
 *
 * Since: 2.28
 */
_GLIB_EXTERN void g_main_context_invoke(GMainContext *context, GSourceFunc function,
					gpointer data);
/**
 * g_main_context_invoke_full:
 * @context: (nullable): a #GMainContext.
 * @priority: the priority of the source.
 * @function: a #GSourceFunc.
 * @data: (nullable): data passed to the callback.
 * @notify: (nullable): a #GDestroyNotify called when the data is no longer needed, or %NULL.
 *
 * Invokes @function with priority @priority in the thread owning @context.
 *
 * Since: 2.28
 */
_GLIB_EXTERN void g_main_context_invoke_full(GMainContext *context, gint priority,
					     GSourceFunc function, gpointer data,
					     GDestroyNotify notify);
/**
 * g_main_context_push_thread_default:
 * @context: (nullable): a #GMainContext.
 *
 * Pushes @context as the thread-default main context.
 *
 * Since: 2.22
 */
_GLIB_EXTERN void g_main_context_push_thread_default(GMainContext *context);
/**
 * g_main_context_pop_thread_default:
 * @context: (nullable): a #GMainContext.
 *
 * Pops @context from the thread-default main context stack.
 *
 * Since: 2.22
 */
_GLIB_EXTERN void g_main_context_pop_thread_default(GMainContext *context);
/**
 * g_main_context_get_thread_default:
 *
 * Returns the thread-default #GMainContext, or %NULL.
 *
 * Returns: (transfer none nullable): the thread-default #GMainContext, or %NULL.
 *
 * Since: 2.22
 */
_GLIB_EXTERN GMainContext *g_main_context_get_thread_default(void);
/**
 * g_main_context_ref_thread_default:
 *
 * Returns a reference to the thread-default #GMainContext.
 *
 * Returns: (transfer full): a referenced #GMainContext.
 *
 * Since: 2.32
 */
_GLIB_EXTERN GMainContext *g_main_context_ref_thread_default(void);

/* DTK convenience helpers for integrating with an external ppoll() loop. */
/**
 * g_main_context_poll_fd:
 * @context: a #GMainContext.
 *
 * Returns a file descriptor that becomes readable when @context needs attention.
 *
 * Returns: the pollable file descriptor.
 *
 * Since: 2.90
 */
_GLIB_EXTERN gint g_main_context_poll_fd(GMainContext *context);
/**
 * g_main_context_next_timeout_ms:
 * @context: a #GMainContext.
 *
 * Returns the milliseconds until the next timeout in @context, or %G_MAXUINT if none is pending.
 *
 * Returns: the timeout in milliseconds, or %G_MAXUINT if none is pending.
 *
 * Since: 2.90
 */
_GLIB_EXTERN guint32 g_main_context_next_timeout_ms(GMainContext *context);

/**
 * g_main_loop_new:
 * @context: (nullable): a #GMainContext, or %NULL for the global default context.
 * @is_running: a boolean flag.
 *
 * Creates a new #GMainLoop running on @context.
 *
 * Returns: (transfer full): a newly allocated #GMainLoop.
 */
_GLIB_EXTERN GMainLoop *g_main_loop_new(GMainContext *context, gboolean is_running);
/**
 * g_main_loop_run:
 * @loop: a #GMainLoop.
 *
 * Runs @loop until g_main_loop_quit() is called.
 */
_GLIB_EXTERN void g_main_loop_run(GMainLoop *loop);
/**
 * g_main_loop_quit:
 * @loop: a #GMainLoop.
 *
 * Stops @loop from running.
 */
_GLIB_EXTERN void g_main_loop_quit(GMainLoop *loop);
/**
 * g_main_loop_ref:
 * @loop: a #GMainLoop.
 *
 * Increments the reference count of @loop.
 *
 * Returns: (transfer full): @loop.
 */
_GLIB_EXTERN GMainLoop *g_main_loop_ref(GMainLoop *loop);
/**
 * g_main_loop_unref:
 * @loop: a #GMainLoop.
 *
 * Decrements the reference count of @loop and frees it at zero.
 */
_GLIB_EXTERN void g_main_loop_unref(GMainLoop *loop);
/**
 * g_main_loop_is_running:
 * @loop: a #GMainLoop.
 *
 * Checks whether @loop is currently running.
 *
 * Returns: %TRUE if @loop is running.
 */
_GLIB_EXTERN gboolean g_main_loop_is_running(GMainLoop *loop);
/**
 * g_main_loop_get_context:
 * @loop: a #GMainLoop.
 *
 * Returns the #GMainContext used by @loop.
 *
 * Returns: (transfer none): the #GMainContext of @loop.
 */
_GLIB_EXTERN GMainContext *g_main_loop_get_context(GMainLoop *loop);

/**
 * g_source_new:
 * @source_funcs: a #GSourceFuncs.
 * @struct_size: the struct size.
 *
 * Creates a new custom #GSource with @source_funcs and @struct_size bytes of storage.
 *
 * Returns: (transfer full): a newly allocated #GSource.
 */
_GLIB_EXTERN GSource *g_source_new(GSourceFuncs *source_funcs, guint struct_size);
/**
 * g_source_ref:
 * @source: a #GSource.
 *
 * Increments the reference count of @source.
 *
 * Returns: (transfer full): @source.
 */
_GLIB_EXTERN GSource *g_source_ref(GSource *source);
/**
 * g_source_unref:
 * @source: a #GSource.
 *
 * Decrements the reference count of @source and frees it at zero.
 */
_GLIB_EXTERN void g_source_unref(GSource *source);
/**
 * g_source_attach:
 * @source: a #GSource.
 * @context: (nullable): a #GMainContext, or %NULL for the global default context.
 *
 * Attaches @source to @context and returns its source ID.
 *
 * Returns: the source ID.
 */
_GLIB_EXTERN guint g_source_attach(GSource *source, GMainContext *context);
/**
 * g_source_destroy:
 * @source: a #GSource.
 *
 * Removes @source from its context and marks it destroyed.
 */
_GLIB_EXTERN void g_source_destroy(GSource *source);
/**
 * g_source_set_priority:
 * @source: a #GSource.
 * @priority: the priority of the source.
 *
 * Sets the priority of @source.
 */
_GLIB_EXTERN void g_source_set_priority(GSource *source, gint priority);
/**
 * g_source_get_priority:
 * @source: a #GSource.
 *
 * Returns the priority of @source.
 *
 * Returns: the priority of @source.
 */
_GLIB_EXTERN gint g_source_get_priority(GSource *source);
/**
 * g_source_set_can_recurse:
 * @source: a #GSource.
 * @can_recurse: a boolean flag.
 *
 * Sets whether @source can recurse into itself.
 */
_GLIB_EXTERN void g_source_set_can_recurse(GSource *source, gboolean can_recurse);
/**
 * g_source_get_can_recurse:
 * @source: a #GSource.
 *
 * Checks whether @source can recurse into itself.
 *
 * Returns: %TRUE if @source can recurse.
 */
_GLIB_EXTERN gboolean g_source_get_can_recurse(GSource *source);
/**
 * g_source_get_id:
 * @source: a #GSource.
 *
 * Returns the source ID of @source.
 *
 * Returns: the source ID.
 */
_GLIB_EXTERN guint g_source_get_id(GSource *source);
/**
 * g_source_get_context:
 * @source: a #GSource.
 *
 * Returns the #GMainContext @source is attached to.
 *
 * Returns: (transfer none nullable): the #GMainContext of @source.
 */
_GLIB_EXTERN GMainContext *g_source_get_context(GSource *source);
/**
 * g_source_set_callback:
 * @source: a #GSource.
 * @func: the function to call.
 * @data: (nullable): data passed to the callback.
 * @notify: (nullable): a #GDestroyNotify called when the data is no longer needed, or %NULL.
 *
 * Sets the callback function for @source.
 */
_GLIB_EXTERN void g_source_set_callback(GSource *source, GSourceFunc func,
					gpointer data, GDestroyNotify notify);
/**
 * g_source_is_destroyed:
 * @source: a #GSource.
 *
 * Checks whether @source has been destroyed.
 *
 * Returns: %TRUE if @source is destroyed.
 *
 * Since: 2.12
 */
_GLIB_EXTERN gboolean g_source_is_destroyed(GSource *source);
/**
 * g_source_set_name:
 * @source: a #GSource.
 * @name: a name.
 *
 * Sets the human-readable name of @source.
 *
 * Since: 2.26
 */
_GLIB_EXTERN void g_source_set_name(GSource *source, const gchar *name);
/**
 * g_source_get_name:
 * @source: a #GSource.
 *
 * Returns the name of @source.
 *
 * Returns: (transfer none nullable): the name of @source, or %NULL.
 *
 * Since: 2.26
 */
_GLIB_EXTERN const gchar *g_source_get_name(GSource *source);
/**
 * g_source_set_name_by_id:
 * @tag: a tag identifying the source.
 * @name: a name.
 *
 * Sets the name of the source identified by @tag.
 *
 * Since: 2.26
 */
_GLIB_EXTERN void g_source_set_name_by_id(guint tag, const gchar *name);
/**
 * g_source_set_ready_time:
 * @source: a #GSource.
 * @ready_time: the ready time.
 *
 * Sets the monotonic time at which @source becomes ready.
 *
 * Since: 2.36
 */
_GLIB_EXTERN void g_source_set_ready_time(GSource *source, gint64 ready_time);
/**
 * g_source_get_ready_time:
 * @source: a #GSource.
 *
 * Returns the ready time of @source.
 *
 * Returns: the ready time in microseconds, or -1.
 */
_GLIB_EXTERN gint64 g_source_get_ready_time(GSource *source);
_GLIB_EXTERN void g_source_set_ready_time_ns(GSource *source, guint64 ready_time_ns);
_GLIB_EXTERN void g_source_clear_ready_time(GSource *source);
_GLIB_EXTERN GMainContext *g_source_dup_context(GSource *source);
_GLIB_EXTERN guint64 g_source_get_time_ns(GSource *source);
/**
 * g_source_get_time:
 * @source: a #GSource.
 *
 * Returns the current monotonic time for @source context.
 *
 * Returns: the monotonic time in microseconds.
 *
 * Since: 2.28
 */
_GLIB_EXTERN gint64 g_source_get_time(GSource *source);
/**
 * g_source_remove:
 * @tag: a tag identifying the source.
 *
 * Removes the source with ID @tag from its context.
 *
 * Returns: %TRUE if a source was removed.
 */
_GLIB_EXTERN gboolean g_source_remove(guint tag);
/**
 * g_source_remove_by_user_data:
 * @user_data: (nullable): user data passed to the callback.
 *
 * Removes sources whose callback data equals @user_data.
 *
 * Returns: %TRUE if a source was removed.
 */
_GLIB_EXTERN gboolean g_source_remove_by_user_data(gpointer user_data);
/**
 * g_source_remove_by_funcs_user_data:
 * @funcs: a #GSourceFuncs.
 * @user_data: (nullable): user data passed to the callback.
 *
 * Removes sources matching @funcs and @user_data.
 *
 * Returns: %TRUE if a source was removed.
 */
_GLIB_EXTERN gboolean g_source_remove_by_funcs_user_data(GSourceFuncs *funcs, gpointer user_data);
/**
 * g_source_add_poll:
 * @source: a #GSource.
 * @fd: a file descriptor.
 *
 * Adds a #GPollFD to be polled by @source.
 */
_GLIB_EXTERN void g_source_add_poll(GSource *source, GPollFD *fd);
/**
 * g_source_remove_poll:
 * @source: a #GSource.
 * @fd: a file descriptor.
 *
 * Removes @fd from the polled file descriptors of @source.
 */
_GLIB_EXTERN void g_source_remove_poll(GSource *source, GPollFD *fd);
/**
 * g_source_add_unix_fd:
 * @source: a #GSource.
 * @fd: a file descriptor.
 * @events: a #GIOCondition.
 *
 * Adds a file descriptor to @source and returns an opaque tag.
 *
 * Returns: an opaque tag for the file descriptor.
 *
 * Since: 2.36
 */
_GLIB_EXTERN gpointer g_source_add_unix_fd(GSource *source, gint fd, GIOCondition events);
/**
 * g_source_remove_unix_fd:
 * @source: a #GSource.
 * @tag: a tag identifying the source.
 *
 * Removes a file descriptor added with g_source_add_unix_fd().
 *
 * Since: 2.36
 */
_GLIB_EXTERN void g_source_remove_unix_fd(GSource *source, gpointer tag);
/**
 * g_source_modify_unix_fd:
 * @source: a #GSource.
 * @tag: a tag identifying the source.
 * @new_events: a #GIOCondition.
 *
 * Changes the watched events for a unix fd tag of @source.
 *
 * Since: 2.36
 */
_GLIB_EXTERN void g_source_modify_unix_fd(GSource *source, gpointer tag, GIOCondition new_events);
/**
 * g_source_query_unix_fd:
 * @source: a #GSource.
 * @tag: a tag identifying the source.
 *
 * Returns the occurred events for a unix fd tag of @source.
 *
 * Returns: the events that occurred.
 *
 * Since: 2.36
 */
_GLIB_EXTERN GIOCondition g_source_query_unix_fd(GSource *source, gpointer tag);

/**
 * g_idle_source_new:
 *
 * Creates a new idle #GSource.
 *
 * Returns: (transfer full): a newly allocated idle #GSource.
 */
_GLIB_EXTERN GSource *g_idle_source_new(void);
/**
 * g_timeout_source_new:
 * @interval: the interval in milliseconds.
 *
 * Creates a new timeout #GSource with @interval milliseconds.
 *
 * Returns: (transfer full): a newly allocated timeout #GSource.
 */
_GLIB_EXTERN GSource *g_timeout_source_new(guint interval);
/**
 * g_timeout_source_new_seconds:
 * @interval: the interval in milliseconds.
 *
 * Creates a new timeout #GSource with @interval seconds.
 *
 * Returns: (transfer full): a newly allocated timeout #GSource.
 *
 * Since: 2.14
 */
_GLIB_EXTERN GSource *g_timeout_source_new_seconds(guint interval);
/**
 * g_timeout_source_new_ns:
 * @interval: the interval in milliseconds.
 *
 * Creates a new timeout #GSource with @interval nanoseconds.
 *
 * Returns: (transfer full): a newly allocated timeout #GSource.
 *
 * Since: 2.90
 */
_GLIB_EXTERN GSource *g_timeout_source_new_ns(guint64 interval);

/**
 * g_idle_add:
 * @function: a #GSourceFunc.
 * @data: (nullable): the data pointer.
 *
 * Schedules @function to be called from the main loop when idle.
 *
 * Returns: the source ID.
 */
_GLIB_EXTERN guint g_idle_add(GSourceFunc function, gpointer data);
/**
 * g_idle_add_full:
 * @priority: the priority of the source.
 * @function: a #GSourceFunc.
 * @data: (nullable): data passed to the callback.
 * @notify: (nullable): a #GDestroyNotify called when the data is no longer needed, or %NULL.
 *
 * Schedules @function at @priority to be called when idle.
 *
 * Returns: the source ID.
 */
_GLIB_EXTERN guint g_idle_add_full(gint priority, GSourceFunc function, gpointer data,
				   GDestroyNotify notify);
/**
 * g_idle_add_once:
 * @function: a #GSourceOnceFunc.
 * @data: (nullable): the data pointer.
 *
 * Schedules @function to run once when idle.
 *
 * Returns: the source ID.
 *
 * Since: 2.74
 */
_GLIB_EXTERN guint g_idle_add_once(GSourceOnceFunc function, gpointer data);
/**
 * g_idle_remove_by_data:
 * @data: (nullable): the data pointer.
 *
 * Removes idle sources with callback data equal to @data.
 *
 * Returns: %TRUE if an idle source was removed.
 */
_GLIB_EXTERN gboolean g_idle_remove_by_data(gpointer data);
/**
 * g_timeout_add:
 * @interval: the interval in milliseconds.
 * @function: a #GSourceFunc.
 * @data: (nullable): the data pointer.
 *
 * Schedules @function to be called every @interval milliseconds.
 *
 * Returns: the source ID.
 */
_GLIB_EXTERN guint g_timeout_add(guint interval, GSourceFunc function, gpointer data);
/**
 * g_timeout_add_full:
 * @priority: the priority of the source.
 * @interval: the interval in milliseconds.
 * @function: a #GSourceFunc.
 * @data: (nullable): data passed to the callback.
 * @notify: (nullable): a #GDestroyNotify called when the data is no longer needed, or %NULL.
 *
 * Schedules @function at @priority every @interval milliseconds.
 *
 * Returns: the source ID.
 */
_GLIB_EXTERN guint g_timeout_add_full(gint priority, guint interval, GSourceFunc function,
				      gpointer data, GDestroyNotify notify);
/**
 * g_timeout_add_seconds:
 * @interval: the interval in milliseconds.
 * @function: a #GSourceFunc.
 * @data: (nullable): the data pointer.
 *
 * Schedules @function to be called every @interval seconds.
 *
 * Returns: the source ID.
 *
 * Since: 2.14
 */
_GLIB_EXTERN guint g_timeout_add_seconds(guint interval, GSourceFunc function, gpointer data);
/**
 * g_timeout_add_seconds_full:
 * @priority: the priority of the source.
 * @interval: the interval in milliseconds.
 * @function: a #GSourceFunc.
 * @data: (nullable): data passed to the callback.
 * @notify: (nullable): a #GDestroyNotify called when the data is no longer needed, or %NULL.
 *
 * Schedules @function at @priority every @interval seconds.
 *
 * Returns: the source ID.
 *
 * Since: 2.14
 */
_GLIB_EXTERN guint g_timeout_add_seconds_full(gint priority, guint interval,
					      GSourceFunc function, gpointer data,
					      GDestroyNotify notify);
/**
 * g_timeout_add_once:
 * @interval: the interval in milliseconds.
 * @function: a #GSourceOnceFunc.
 * @data: (nullable): the data pointer.
 *
 * Schedules @function to run once after @interval milliseconds.
 *
 * Returns: the source ID.
 *
 * Since: 2.74
 */
_GLIB_EXTERN guint g_timeout_add_once(guint interval, GSourceOnceFunc function, gpointer data);

/* --- logging/assertion helpers --- */
/**
 * g_log:
 * @log_domain: (nullable): a string.
 * @log_level: the log level.
 * @format: a printf-style format string.
 * @...: additional arguments according to @format.
 *
 * Logs a message in @log_domain at @log_level.
 */
_GLIB_EXTERN void g_log(const gchar *log_domain, gint log_level, const gchar *format, ...)
	G_GNUC_PRINTF(3, 4);
/**
 * G_LOG_LEVEL_ERROR:
 *
 * Log level bit for fatal errors.
 */
#define G_LOG_LEVEL_ERROR (1 << 0)
/**
 * G_LOG_LEVEL_CRITICAL:
 *
 * Log level bit for critical warnings.
 */
#define G_LOG_LEVEL_CRITICAL (1 << 1)
/**
 * G_LOG_LEVEL_WARNING:
 *
 * Log level bit for warnings.
 */
#define G_LOG_LEVEL_WARNING (1 << 2)
/**
 * G_LOG_LEVEL_MESSAGE:
 *
 * Log level bit for informational messages.
 */
#define G_LOG_LEVEL_MESSAGE (1 << 3)
/**
 * G_LOG_LEVEL_INFO:
 *
 * Log level bit for informational debug messages.
 */
#define G_LOG_LEVEL_INFO (1 << 4)
/**
 * G_LOG_LEVEL_DEBUG:
 *
 * Log level bit for debug messages.
 */
#define G_LOG_LEVEL_DEBUG (1 << 5)

/**
 * g_return_if_fail:
 * @expr: the expression to evaluate.
 *
 * Logs a warning and returns from the current function if @expr is false.
 */
#define g_return_if_fail(expr) \
	G_STMT_START { \
		if (G_UNLIKELY(!(expr))) { \
			g_return_if_fail_warning(G_LOG_DOMAIN, G_STRFUNC, #expr); \
			return; \
		} \
	} G_STMT_END
/**
 * g_return_val_if_fail:
 * @expr: the expression to evaluate.
 * @val: the value to use.
 *
 * Logs a warning and returns @val from the current function if @expr is false.
 */
#define g_return_val_if_fail(expr, val) \
	G_STMT_START { \
		if (G_UNLIKELY(!(expr))) { \
			g_return_if_fail_warning(G_LOG_DOMAIN, G_STRFUNC, #expr); \
			return (val); \
		} \
	} G_STMT_END
/**
 * g_assert:
 * @expr: the expression to evaluate.
 *
 * Aborts the program if @expr is false.
 */
#define g_assert(expr) \
	G_STMT_START { \
		if (G_UNLIKELY(!(expr))) { \
			g_warning("%s:%d: assertion '%s' failed in %s()", __FILE__, __LINE__, \
				  #expr, G_STRFUNC); \
			__builtin_trap(); \
		} \
	} G_STMT_END
/**
 * g_assert_true:
 * @expr: the expression to evaluate.
 *
 * Aborts the program if @expr is not true.
 */
#define g_assert_true(expr) g_assert(expr)
/**
 * g_assert_false:
 * @expr: the expression to evaluate.
 *
 * Aborts the program if @expr is not false.
 */
#define g_assert_false(expr) g_assert(!(expr))
/**
 * g_assert_null:
 * @expr: the expression to evaluate.
 *
 * Aborts the program if @expr is not %NULL.
 */
#define g_assert_null(expr) g_assert((expr) == NULL)
/**
 * g_assert_nonnull:
 * @expr: the expression to evaluate.
 *
 * Aborts the program if @expr is %NULL.
 */
#define g_assert_nonnull(expr) g_assert((expr) != NULL)
/**
 * g_assert_cmpint:
 * @a: the first value or array.
 * @op: the comparison operator.
 * @b: the second value.
 *
 * Aborts the program if the integer comparison @a @op @b is false.
 */
#define g_assert_cmpint(a, op, b) g_assert((a) op (b))
/**
 * g_assert_cmpuint:
 * @a: the first value or array.
 * @op: the comparison operator.
 * @b: the second value.
 *
 * Aborts the program if the unsigned comparison @a @op @b is false.
 */
#define g_assert_cmpuint(a, op, b) g_assert((a) op (b))
/**
 * g_assert_cmpstr:
 * @a: the first value or array.
 * @b: the second value.
 *
 * Aborts the program if the two strings are not equal.
 */
#define g_assert_cmpstr(a, b) g_assert(g_strcmp0((a), (b)) == 0)
/**
 * g_assert_not_reached:
 *
 * Aborts the program when an unreachable code path is reached.
 */
#define g_assert_not_reached() \
	G_STMT_START { g_warning("%s:%d: should not be reached", __FILE__, __LINE__); __builtin_trap(); } G_STMT_END
/**
 * g_assertion_message_expr:
 * @domain: log domain.
 * @file: source file.
 * @line: source line.
 * @func: function name.
 * @expr: assertion expression.
 *
 * Reports a failed assertion and aborts the program.
 */
_GLIB_EXTERN void g_assertion_message_expr(const gchar *domain,
					   const gchar *file, gint line,
					   const gchar *func, const gchar *expr);

static inline void g_string_free_autoptr(GString *string)
{
	if (string)
		g_string_free(string, TRUE);
}

/* ================================================================== */
/**
 * SECTION:glib-threading
 * @title: Threading
 * @short_description: Threads, mutexes, conditions and thread-local data
 *
 * Threading primitives are built on POSIX pthreads. The private fields of GMutex, GRecMutex, GRWLock and GCond are pthread primitives and are not ABI-compatible with upstream GLib, only source-compatible.
 */
/* Threading, mutexes, conditions and private data                     */
/* ================================================================== */
/**
 * g_thread_error_quark:
 *
 * Returns the #GQuark for the thread error domain.
 *
 * Returns: the #GQuark for the thread error domain.
 */
_GLIB_EXTERN GQuark g_thread_error_quark(void);
/**
 * G_THREAD_ERROR:
 *
 * Returns the quark for the thread error domain.
 */
#define G_THREAD_ERROR (g_thread_error_quark())
/**
 * GThreadError:
 * @G_THREAD_ERROR_AGAIN: The thread could not be created due to resource limits.
 *
 * Error codes returned by thread creation functions.
 */
typedef enum {
	G_THREAD_ERROR_AGAIN
} GThreadError;

/**
 * GThreadFunc:
 * @data: the data pointer.
 *
 * Specifies the type of a function run in a new thread.
 *
 * Returns: the callback result.
 */
typedef gpointer (*GThreadFunc)(gpointer data);

/**
 * GThread:
 *
 * A reference-counted thread handle.
 */
typedef struct _GThread GThread;
typedef union _GMutex GMutex;
typedef struct _GRecMutex GRecMutex;
typedef struct _GRWLock GRWLock;
typedef struct _GCond GCond;
typedef struct _GPrivate GPrivate;
typedef struct _GOnce GOnce;

/* The private fields are a pthread primitive in DTK; this is not ABI
 * compatible with upstream, only source compatible. */
/**
 * GMutex:
 * @impl: the underlying pthread primitive
 *
 * The #GMutex structure represents a mutex lock backed by a pthread mutex in DTK.
 */
union _GMutex {
	pthread_mutex_t impl;
};
/**
 * GRecMutex:
 * @impl: the underlying pthread primitive
 *
 * The #GRecMutex structure represents a recursive mutex backed by a pthread recursive mutex in DTK.
 */
struct _GRecMutex {
	pthread_mutex_t impl;
};
/**
 * GRWLock:
 * @impl: the underlying pthread primitive
 *
 * The #GRWLock structure represents a reader-writer lock backed by a pthread rwlock in DTK.
 */
struct _GRWLock {
	pthread_rwlock_t impl;
};
/**
 * GCond:
 * @impl: the underlying pthread primitive
 *
 * The #GCond structure represents a condition variable backed by a pthread condition in DTK.
 */
struct _GCond {
	pthread_cond_t impl;
};
/**
 * G_MUTEX_INIT:
 *
 * Static initializer for a #GMutex.
 */
#define G_MUTEX_INIT { PTHREAD_MUTEX_INITIALIZER }
typedef struct _GStaticMutex { pthread_mutex_t impl; } GStaticMutex;
#define G_STATIC_MUTEX_INIT { PTHREAD_MUTEX_INITIALIZER }
_GLIB_EXTERN void g_static_mutex_lock(GStaticMutex *mutex);
_GLIB_EXTERN gboolean g_static_mutex_trylock(GStaticMutex *mutex);
_GLIB_EXTERN void g_static_mutex_unlock(GStaticMutex *mutex);
_GLIB_EXTERN void g_warn_message(const char *domain, const char *file, int line,
				 const char *func, const char *warnexpr);

/**
 * GOnceStatus:
 * @G_ONCE_STATUS_NOTCALLED: The initialization function has not been called yet.
 * @G_ONCE_STATUS_PROGRESS: The initialization function is currently running.
 * @G_ONCE_STATUS_READY: The initialization function completed and @retval is valid.
 *
 * The possible states of a #GOnce initializer.
 */
typedef enum {
	G_ONCE_STATUS_NOTCALLED,
	G_ONCE_STATUS_PROGRESS,
	G_ONCE_STATUS_READY
} GOnceStatus;
/**
 * G_ONCE_INIT:
 *
 * Static initializer for a #GOnce value.
 */
#define G_ONCE_INIT { G_ONCE_STATUS_NOTCALLED, NULL }
/**
 * GOnce:
 * @status: the initialization status
 * @retval: the stored result value
 *
 * The #GOnce structure supports one-time initialization of a pointer value.
 */
struct _GOnce {
	volatile GOnceStatus status;
	volatile gpointer retval;
};

/**
 * GPrivate:
 * @notify: destroy notifier for thread-local data
 * @key: the current hash table key or thread key
 * @initialized: whether the key has been initialized
 *
 * The #GPrivate structure represents thread-local storage keyed by a pthread key in DTK.
 */
struct _GPrivate {
	GDestroyNotify notify;
	pthread_key_t key;
	gint initialized;
};
/**
 * G_PRIVATE_INIT:
 * @notify: the destroy notifier.
 *
 * Initializer for a #GPrivate with a destroy notifier.
 */
#define G_PRIVATE_INIT(notify) { (notify), 0, 0 }
typedef struct _GStaticPrivate { GPrivate priv; } GStaticPrivate;
#define G_STATIC_PRIVATE_INIT { G_PRIVATE_INIT(NULL) }
_GLIB_EXTERN gpointer g_static_private_get(GStaticPrivate *private_key);
_GLIB_EXTERN void g_static_private_set(GStaticPrivate *private_key, gpointer data,
				       GDestroyNotify notify);
_GLIB_EXTERN void g_static_private_free(GStaticPrivate *private_key);

/**
 * g_thread_ref:
 * @thread: a #GThread.
 *
 * Increments the reference count of @thread.
 *
 * Returns: (transfer full): the same #GThread with an increased reference count.
 *
 * Since: 2.32
 */
_GLIB_EXTERN GThread *g_thread_ref(GThread *thread);
/**
 * g_thread_unref:
 * @thread: (transfer full): a #GThread.
 *
 * Decrements the reference count of @thread and frees it at zero.
 *
 * Since: 2.32
 */
_GLIB_EXTERN void g_thread_unref(GThread *thread);
/**
 * g_thread_new:
 * @name: (nullable): a name.
 * @func: the function to call.
 * @data: (nullable): data passed to the callback.
 *
 * Creates and starts a new thread named @name.
 *
 * Returns: (transfer full): a newly created #GThread.
 *
 * Since: 2.32
 */
_GLIB_EXTERN GThread *g_thread_new(const gchar *name, GThreadFunc func, gpointer data);
/**
 * g_thread_try_new:
 * @name: (nullable): a name.
 * @func: the function to call.
 * @data: (nullable): data passed to the callback.
 * @error: (out) (nullable): return location for a #GError, or %NULL.
 *
 * Tries to create and start a new thread named @name.
 *
 * Returns: (transfer full): a new #GThread, or %NULL on error.
 *
 * Since: 2.32
 */
_GLIB_EXTERN GThread *g_thread_try_new(const gchar *name, GThreadFunc func,
				       gpointer data, GError **error);
/**
 * g_thread_self:
 *
 * Returns the #GThread for the calling thread.
 *
 * Returns: (transfer none): the #GThread for the calling thread.
 */
_GLIB_EXTERN GThread *g_thread_self(void);
/**
 * g_thread_exit:
 * @retval: (nullable): the retval.
 *
 * Exits the calling thread with return value @retval.
 */
_GLIB_EXTERN void g_thread_exit(gpointer retval) G_GNUC_NORETURN;
/**
 * g_thread_join:
 * @thread: (transfer full): a #GThread.
 *
 * Waits for @thread to finish and returns its return value.
 *
 * Returns: the return value of the thread function.
 */
_GLIB_EXTERN gpointer g_thread_join(GThread *thread);
/**
 * g_thread_yield:
 *
 * Yields the processor to another thread.
 */
_GLIB_EXTERN void g_thread_yield(void);
/**
 * g_thread_get_name:
 * @thread: a #GThread.
 *
 * Returns the name of @thread.
 *
 * Returns: (transfer none): the thread name, or %NULL.
 *
 * Since: 2.84
 */
_GLIB_EXTERN const char *g_thread_get_name(GThread *thread);
typedef struct _GThreadPool GThreadPool;
struct _GThreadPool {
	GFunc func;
	gpointer user_data;
	gboolean exclusive;
	gpointer priv;
};
_GLIB_EXTERN GThreadPool *g_thread_pool_new(GFunc func, gpointer user_data, gint max_threads,
					    gboolean exclusive, GError **error);
_GLIB_EXTERN GThreadPool *g_thread_pool_new_full(GFunc func, gpointer user_data,
						 GDestroyNotify item_free, gint max_threads,
						 gboolean exclusive, GError **error);
_GLIB_EXTERN void g_thread_pool_free(GThreadPool *pool, gboolean immediate, gboolean wait_);
_GLIB_EXTERN gboolean g_thread_pool_push(GThreadPool *pool, gpointer data, GError **error);
_GLIB_EXTERN guint g_thread_pool_unprocessed(GThreadPool *pool);
_GLIB_EXTERN void g_thread_pool_set_sort_function(GThreadPool *pool, GCompareDataFunc func,
						  gpointer user_data);
_GLIB_EXTERN gboolean g_thread_pool_move_to_front(GThreadPool *pool, gpointer data);
_GLIB_EXTERN gboolean g_thread_pool_set_max_threads(GThreadPool *pool, gint max_threads,
						    GError **error);
_GLIB_EXTERN gint g_thread_pool_get_max_threads(GThreadPool *pool);
_GLIB_EXTERN guint g_thread_pool_get_num_threads(GThreadPool *pool);
_GLIB_EXTERN void g_thread_pool_set_max_unused_threads(gint max_threads);
_GLIB_EXTERN gint g_thread_pool_get_max_unused_threads(void);
_GLIB_EXTERN guint g_thread_pool_get_num_unused_threads(void);
_GLIB_EXTERN void g_thread_pool_stop_unused_threads(void);
_GLIB_EXTERN void g_thread_pool_set_max_idle_time(guint interval);
_GLIB_EXTERN guint g_thread_pool_get_max_idle_time(void);
_GLIB_EXTERN GPrivate *g_private_new(GDestroyNotify notify);
_GLIB_EXTERN guint g_get_num_processors(void);

/**
 * g_mutex_init:
 * @mutex: a #GMutex.
 *
 * Initializes @mutex.
 *
 * Since: 2.32
 */
_GLIB_EXTERN void g_mutex_init(GMutex *mutex);
/**
 * g_mutex_clear:
 * @mutex: a #GMutex.
 *
 * Clears an initialized @mutex.
 *
 * Since: 2.32
 */
_GLIB_EXTERN void g_mutex_clear(GMutex *mutex);
/**
 * g_mutex_lock:
 * @mutex: a #GMutex.
 *
 * Locks @mutex.
 */
_GLIB_EXTERN void g_mutex_lock(GMutex *mutex);
/**
 * g_mutex_trylock:
 * @mutex: a #GMutex.
 *
 * Tries to lock @mutex without blocking.
 *
 * Returns: %TRUE if the mutex was locked.
 */
_GLIB_EXTERN gboolean g_mutex_trylock(GMutex *mutex);
/**
 * g_mutex_unlock:
 * @mutex: a #GMutex.
 *
 * Unlocks @mutex.
 */
_GLIB_EXTERN void g_mutex_unlock(GMutex *mutex);

/**
 * g_rec_mutex_init:
 * @rec_mutex: a #GRecMutex.
 *
 * Initializes @rec_mutex.
 *
 * Since: 2.32
 */
_GLIB_EXTERN void g_rec_mutex_init(GRecMutex *rec_mutex);
/**
 * g_rec_mutex_clear:
 * @rec_mutex: a #GRecMutex.
 *
 * Clears an initialized @rec_mutex.
 *
 * Since: 2.32
 */
_GLIB_EXTERN void g_rec_mutex_clear(GRecMutex *rec_mutex);
/**
 * g_rec_mutex_lock:
 * @rec_mutex: a #GRecMutex.
 *
 * Locks @rec_mutex recursively.
 *
 * Since: 2.32
 */
_GLIB_EXTERN void g_rec_mutex_lock(GRecMutex *rec_mutex);
/**
 * g_rec_mutex_trylock:
 * @rec_mutex: a #GRecMutex.
 *
 * Tries to lock @rec_mutex recursively without blocking.
 *
 * Returns: %TRUE if the recursive mutex was locked.
 *
 * Since: 2.32
 */
_GLIB_EXTERN gboolean g_rec_mutex_trylock(GRecMutex *rec_mutex);
/**
 * g_rec_mutex_unlock:
 * @rec_mutex: a #GRecMutex.
 *
 * Unlocks @rec_mutex.
 *
 * Since: 2.32
 */
_GLIB_EXTERN void g_rec_mutex_unlock(GRecMutex *rec_mutex);

/**
 * g_rw_lock_init:
 * @rw_lock: a #GRWLock.
 *
 * Initializes @rw_lock.
 *
 * Since: 2.32
 */
_GLIB_EXTERN void g_rw_lock_init(GRWLock *rw_lock);
/**
 * g_rw_lock_clear:
 * @rw_lock: a #GRWLock.
 *
 * Clears an initialized @rw_lock.
 *
 * Since: 2.32
 */
_GLIB_EXTERN void g_rw_lock_clear(GRWLock *rw_lock);
/**
 * g_rw_lock_writer_lock:
 * @rw_lock: a #GRWLock.
 *
 * Acquires a write lock on @rw_lock.
 *
 * Since: 2.32
 */
_GLIB_EXTERN void g_rw_lock_writer_lock(GRWLock *rw_lock);
/**
 * g_rw_lock_writer_trylock:
 * @rw_lock: a #GRWLock.
 *
 * Tries to acquire a write lock on @rw_lock.
 *
 * Returns: %TRUE if the write lock was acquired.
 *
 * Since: 2.32
 */
_GLIB_EXTERN gboolean g_rw_lock_writer_trylock(GRWLock *rw_lock);
/**
 * g_rw_lock_writer_unlock:
 * @rw_lock: a #GRWLock.
 *
 * Releases a write lock on @rw_lock.
 *
 * Since: 2.32
 */
_GLIB_EXTERN void g_rw_lock_writer_unlock(GRWLock *rw_lock);
/**
 * g_rw_lock_reader_lock:
 * @rw_lock: a #GRWLock.
 *
 * Acquires a read lock on @rw_lock.
 *
 * Since: 2.32
 */
_GLIB_EXTERN void g_rw_lock_reader_lock(GRWLock *rw_lock);
/**
 * g_rw_lock_reader_trylock:
 * @rw_lock: a #GRWLock.
 *
 * Tries to acquire a read lock on @rw_lock.
 *
 * Returns: %TRUE if the read lock was acquired.
 *
 * Since: 2.32
 */
_GLIB_EXTERN gboolean g_rw_lock_reader_trylock(GRWLock *rw_lock);
/**
 * g_rw_lock_reader_unlock:
 * @rw_lock: a #GRWLock.
 *
 * Releases a read lock on @rw_lock.
 *
 * Since: 2.32
 */
_GLIB_EXTERN void g_rw_lock_reader_unlock(GRWLock *rw_lock);

/**
 * g_cond_init:
 * @cond: a #GCond.
 *
 * Initializes @cond.
 *
 * Since: 2.32
 */
_GLIB_EXTERN void g_cond_init(GCond *cond);
/**
 * g_cond_clear:
 * @cond: a #GCond.
 *
 * Clears an initialized @cond.
 *
 * Since: 2.32
 */
_GLIB_EXTERN void g_cond_clear(GCond *cond);
/**
 * g_cond_wait:
 * @cond: a #GCond.
 * @mutex: a #GMutex.
 *
 * Waits on @cond while releasing @mutex.
 */
_GLIB_EXTERN void g_cond_wait(GCond *cond, GMutex *mutex);
/**
 * g_cond_signal:
 * @cond: a #GCond.
 *
 * Wakes one thread waiting on @cond.
 */
_GLIB_EXTERN void g_cond_signal(GCond *cond);
/**
 * g_cond_broadcast:
 * @cond: a #GCond.
 *
 * Wakes all threads waiting on @cond.
 */
_GLIB_EXTERN void g_cond_broadcast(GCond *cond);
/**
 * g_cond_wait_until:
 * @cond: a #GCond.
 * @mutex: a #GMutex.
 * @end_time: the monotonic time in microseconds at which to stop waiting.
 *
 * Waits on @cond until the monotonic time @end_time.
 *
 * Returns: %TRUE if the condition was signalled, %FALSE on timeout.
 *
 * Since: 2.32
 */
_GLIB_EXTERN gboolean g_cond_wait_until(GCond *cond, GMutex *mutex, gint64 end_time);
/**
 * g_cond_wait_until_us:
 * @cond: a #GCond.
 * @mutex: a #GMutex.
 * @end_time_us: the monotonic end time in microseconds.
 *
 * Waits on @cond until the monotonic time @end_time_us.
 *
 * Since: 2.90
 */
_GLIB_EXTERN void g_cond_wait_until_us(GCond *cond, GMutex *mutex, gint64 end_time_us);

/**
 * g_private_get:
 * @key: a #GPrivate.
 *
 * Returns the value associated with @key for the calling thread.
 *
 * Returns: the value associated with @key.
 */
_GLIB_EXTERN gpointer g_private_get(GPrivate *key);
/**
 * g_private_set:
 * @key: a #GPrivate.
 * @value: (nullable): a value.
 *
 * Sets the value associated with @key for the calling thread.
 */
_GLIB_EXTERN void g_private_set(GPrivate *key, gpointer value);
/**
 * g_private_replace:
 * @key: a #GPrivate.
 * @value: (nullable): a value.
 *
 * Replaces the value associated with @key for the calling thread.
 *
 * Since: 2.32
 */
_GLIB_EXTERN void g_private_replace(GPrivate *key, gpointer value);

/**
 * g_once_impl:
 * @once: a #GOnce.
 * @func: the function to call.
 * @arg: (nullable): the argument.
 *
 * Calls @func once for @once and stores its result.
 *
 * Returns: the result of @func.
 */
_GLIB_EXTERN gpointer g_once_impl(GOnce *once, GThreadFunc func, gpointer arg);
/**
 * g_once:
 * @once: a #GOnce.
 * @func: the callback or cleanup function.
 * @arg: the argument to the function.
 *
 * Calls @func once for @once and returns its stored result.
 */
#define g_once(once, func, arg) \
	((__atomic_load_n(&(once)->status, __ATOMIC_ACQUIRE) == G_ONCE_STATUS_READY) ? \
	 (once)->retval : g_once_impl((once), (func), (arg)))

/**
 * G_LOCK_NAME:
 * @name: the lock name.
 *
 * Constructs the global mutex variable name for @name.
 */
#define G_LOCK_NAME(name) g__##name##_lock
/**
 * G_LOCK_DEFINE:
 * @name: the lock name.
 *
 * Defines a global #GMutex named after @name.
 */
#define G_LOCK_DEFINE(name) GMutex G_LOCK_NAME(name) = G_MUTEX_INIT
/**
 * G_LOCK_DEFINE_STATIC:
 * @name: the lock name.
 *
 * Defines a file-scope static #GMutex named after @name.
 */
#define G_LOCK_DEFINE_STATIC(name) static G_LOCK_DEFINE(name)
/**
 * G_LOCK_EXTERN:
 * @name: the lock name.
 *
 * Declares an external #GMutex defined with %G_LOCK_DEFINE.
 */
#define G_LOCK_EXTERN(name) extern GMutex G_LOCK_NAME(name)
/**
 * G_LOCK:
 * @name: the lock name.
 *
 * Locks the mutex defined for @name.
 */
#define G_LOCK(name) g_mutex_lock(&G_LOCK_NAME(name))
/**
 * G_UNLOCK:
 * @name: the lock name.
 *
 * Unlocks the mutex defined for @name.
 */
#define G_UNLOCK(name) g_mutex_unlock(&G_LOCK_NAME(name))
/**
 * G_TRYLOCK:
 * @name: the lock name.
 *
 * Tries to lock the mutex defined for @name.
 */
#define G_TRYLOCK(name) g_mutex_trylock(&G_LOCK_NAME(name))

/* GAsyncQueue */
/**
 * GAsyncQueue:
 *
 * A thread-safe queue for passing items between threads.
 */
typedef struct _GAsyncQueue GAsyncQueue;
typedef struct _GTimeVal { glong tv_sec; glong tv_usec; } GTimeVal;
/**
 * g_async_queue_new:
 *
 * Creates a new #GAsyncQueue.
 *
 * Returns: (transfer full): a newly allocated #GAsyncQueue.
 */
_GLIB_EXTERN GAsyncQueue *g_async_queue_new(void);
/**
 * g_async_queue_new_full:
 * @item_free_func: (nullable): a #GDestroyNotify.
 *
 * Creates a new #GAsyncQueue with an item free function.
 *
 * Returns: (transfer full): a newly allocated #GAsyncQueue.
 *
 * Since: 2.16
 */
_GLIB_EXTERN GAsyncQueue *g_async_queue_new_full(GDestroyNotify item_free_func);
/**
 * g_async_queue_ref:
 * @queue: a #GAsyncQueue.
 *
 * Increments the reference count of @queue.
 *
 * Returns: (transfer full): @queue.
 */
_GLIB_EXTERN GAsyncQueue *g_async_queue_ref(GAsyncQueue *queue);
/**
 * g_async_queue_unref:
 * @queue: (transfer full): a #GAsyncQueue.
 *
 * Decrements the reference count of @queue and frees it at zero.
 */
_GLIB_EXTERN void g_async_queue_unref(GAsyncQueue *queue);
/**
 * g_async_queue_lock:
 * @queue: a #GAsyncQueue.
 *
 * Acquires the internal lock of @queue.
 */
_GLIB_EXTERN void g_async_queue_lock(GAsyncQueue *queue);
/**
 * g_async_queue_unlock:
 * @queue: a #GAsyncQueue.
 *
 * Releases the internal lock of @queue.
 */
_GLIB_EXTERN void g_async_queue_unlock(GAsyncQueue *queue);
/**
 * g_async_queue_push:
 * @queue: a #GAsyncQueue.
 * @data: (transfer full): the data pointer.
 *
 * Pushes @data into @queue.
 */
_GLIB_EXTERN void g_async_queue_push(GAsyncQueue *queue, gpointer data);
/**
 * g_async_queue_push_unlocked:
 * @queue: a #GAsyncQueue.
 * @data: (transfer full): the data pointer.
 *
 * Pushes @data into @queue while its lock is held.
 */
_GLIB_EXTERN void g_async_queue_push_unlocked(GAsyncQueue *queue, gpointer data);
/**
 * g_async_queue_push_front:
 * @queue: a #GAsyncQueue.
 * @item: (transfer full): an item.
 *
 * Pushes @item to the front of @queue.
 *
 * Since: 2.46
 */
_GLIB_EXTERN void g_async_queue_push_front(GAsyncQueue *queue, gpointer item);
/**
 * g_async_queue_push_sorted:
 * @queue: a #GAsyncQueue.
 * @data: (transfer full): data passed to the callback.
 * @func: the function to call.
 * @user_data: (nullable): user data passed to the callback.
 *
 * Inserts @data into @queue in sorted order using @func.
 *
 * Since: 2.10
 */
_GLIB_EXTERN void g_async_queue_push_sorted(GAsyncQueue *queue, gpointer data,
					    GCompareDataFunc func, gpointer user_data);
/**
 * g_async_queue_pop:
 * @queue: a #GAsyncQueue.
 *
 * Blocks until an item is available in @queue and removes it.
 *
 * Returns: the popped item.
 */
_GLIB_EXTERN gpointer g_async_queue_pop(GAsyncQueue *queue);
/**
 * g_async_queue_pop_unlocked:
 * @queue: a #GAsyncQueue.
 *
 * Removes an item from @queue while its lock is held.
 *
 * Returns: the popped item.
 */
_GLIB_EXTERN gpointer g_async_queue_pop_unlocked(GAsyncQueue *queue);
/**
 * g_async_queue_try_pop:
 * @queue: a #GAsyncQueue.
 *
 * Tries to remove an item from @queue without blocking.
 *
 * Returns: the popped item, or %NULL.
 */
_GLIB_EXTERN gpointer g_async_queue_try_pop(GAsyncQueue *queue);
/**
 * g_async_queue_try_pop_unlocked:
 * @queue: a #GAsyncQueue.
 *
 * Tries to remove an item while the lock of @queue is held.
 *
 * Returns: the popped item, or %NULL.
 */
_GLIB_EXTERN gpointer g_async_queue_try_pop_unlocked(GAsyncQueue *queue);
/**
 * g_async_queue_timeout_pop:
 * @queue: a #GAsyncQueue.
 * @timeout_us: the timeout in microseconds.
 *
 * Waits up to @timeout_us microseconds for an item from @queue.
 *
 * Returns: the popped item, or %NULL on timeout.
 */
_GLIB_EXTERN gpointer g_async_queue_timeout_pop(GAsyncQueue *queue, guint64 timeout_us);
_GLIB_EXTERN gpointer g_async_queue_timeout_pop_unlocked(GAsyncQueue *queue, guint64 timeout_us);
_GLIB_EXTERN gpointer g_async_queue_timed_pop(GAsyncQueue *queue, GTimeVal *end_time);
_GLIB_EXTERN gpointer g_async_queue_timed_pop_unlocked(GAsyncQueue *queue, GTimeVal *end_time);
_GLIB_EXTERN void g_async_queue_push_front_unlocked(GAsyncQueue *queue, gpointer item);
_GLIB_EXTERN void g_async_queue_push_sorted_unlocked(GAsyncQueue *queue, gpointer data,
						     GCompareDataFunc func, gpointer user_data);
_GLIB_EXTERN void g_async_queue_sort_unlocked(GAsyncQueue *queue, GCompareDataFunc func,
					      gpointer user_data);
_GLIB_EXTERN gboolean g_async_queue_remove_unlocked(GAsyncQueue *queue, gpointer item);
/**
 * g_async_queue_length:
 * @queue: a #GAsyncQueue.
 *
 * Returns the number of items in @queue.
 *
 * Returns: the number of items.
 */
_GLIB_EXTERN gint g_async_queue_length(GAsyncQueue *queue);
/**
 * g_async_queue_length_unlocked:
 * @queue: a #GAsyncQueue.
 *
 * Returns the number of items in @queue while its lock is held.
 *
 * Returns: the number of items.
 */
_GLIB_EXTERN gint g_async_queue_length_unlocked(GAsyncQueue *queue);
/**
 * g_async_queue_sort:
 * @queue: a #GAsyncQueue.
 * @func: the function to call.
 * @user_data: (nullable): user data passed to the callback.
 *
 * Sorts @queue using @func.
 *
 * Since: 2.10
 */
_GLIB_EXTERN void g_async_queue_sort(GAsyncQueue *queue, GCompareDataFunc func,
				     gpointer user_data);
/**
 * g_async_queue_remove:
 * @queue: a #GAsyncQueue.
 * @item: an item.
 *
 * Removes @item from @queue.
 *
 * Returns: %TRUE if @item was found and removed.
 *
 * Since: 2.46
 */
_GLIB_EXTERN gboolean g_async_queue_remove(GAsyncQueue *queue, gpointer item);

/* ================================================================== */
/**
 * SECTION:glib-files
 * @title: Files, Paths and Environment
 * @short_description: File, directory, path and environment helpers
 *
 * These helpers operate on local POSIX paths and the process environment. They are not a sandboxed or virtual filesystem layer.
 */
/* File, path and environment utilities                                */
/* ================================================================== */
/**
 * G_FILE_ERROR:
 *
 * Returns the quark for the file error domain.
 */
#define G_FILE_ERROR (g_file_error_quark())
/**
 * GFileError:
 * @G_FILE_ERROR_EXIST: The file already exists (EEXIST).
 * @G_FILE_ERROR_ISDIR: The path is a directory (EISDIR).
 * @G_FILE_ERROR_ACCES: Permission was denied (EACCES).
 * @G_FILE_ERROR_NAMETOOLONG: The filename is too long (ENAMETOOLONG).
 * @G_FILE_ERROR_NOENT: No such file or directory (ENOENT).
 * @G_FILE_ERROR_NOTDIR: A path component is not a directory (ENOTDIR).
 * @G_FILE_ERROR_NXIO: No such device or address (ENXIO).
 * @G_FILE_ERROR_NODEV: No such device (ENODEV).
 * @G_FILE_ERROR_ROFS: The filesystem is read-only (EROFS).
 * @G_FILE_ERROR_TXTBSY: The file is busy (ETXTBSY).
 * @G_FILE_ERROR_FAULT: Bad address (EFAULT).
 * @G_FILE_ERROR_LOOP: Too many symbolic links (ELOOP).
 * @G_FILE_ERROR_NOSPC: No space left on device (ENOSPC).
 * @G_FILE_ERROR_NOMEM: Out of memory (ENOMEM).
 * @G_FILE_ERROR_MFILE: Too many open files in the process (EMFILE).
 * @G_FILE_ERROR_NFILE: Too many open files in the system (ENFILE).
 * @G_FILE_ERROR_BADF: Bad file descriptor (EBADF).
 * @G_FILE_ERROR_INVAL: Invalid argument (EINVAL).
 * @G_FILE_ERROR_PIPE: Broken pipe (EPIPE).
 * @G_FILE_ERROR_AGAIN: Resource temporarily unavailable (EAGAIN).
 * @G_FILE_ERROR_INTR: Interrupted system call (EINTR).
 * @G_FILE_ERROR_IO: I/O error (EIO).
 * @G_FILE_ERROR_PERM: Operation not permitted (EPERM).
 * @G_FILE_ERROR_NOSYS: Function not implemented (ENOSYS).
 * @G_FILE_ERROR_FAILED: A generic file error occurred.
 *
 * Error codes corresponding to POSIX errno values for file operations.
 */
typedef enum {
	G_FILE_ERROR_EXIST,
	G_FILE_ERROR_ISDIR,
	G_FILE_ERROR_ACCES,
	G_FILE_ERROR_NAMETOOLONG,
	G_FILE_ERROR_NOENT,
	G_FILE_ERROR_NOTDIR,
	G_FILE_ERROR_NXIO,
	G_FILE_ERROR_NODEV,
	G_FILE_ERROR_ROFS,
	G_FILE_ERROR_TXTBSY,
	G_FILE_ERROR_FAULT,
	G_FILE_ERROR_LOOP,
	G_FILE_ERROR_NOSPC,
	G_FILE_ERROR_NOMEM,
	G_FILE_ERROR_MFILE,
	G_FILE_ERROR_NFILE,
	G_FILE_ERROR_BADF,
	G_FILE_ERROR_INVAL,
	G_FILE_ERROR_PIPE,
	G_FILE_ERROR_AGAIN,
	G_FILE_ERROR_INTR,
	G_FILE_ERROR_IO,
	G_FILE_ERROR_PERM,
	G_FILE_ERROR_NOSYS,
	G_FILE_ERROR_FAILED
} GFileError;
/**
 * GFileTest:
 * @G_FILE_TEST_IS_REGULAR: The path is a regular file.
 * @G_FILE_TEST_IS_SYMLINK: The path is a symbolic link.
 * @G_FILE_TEST_IS_DIR: The path is a directory.
 * @G_FILE_TEST_IS_EXECUTABLE: The path is an executable file.
 * @G_FILE_TEST_EXISTS: The path exists.
 *
 * A bitmask of tests to perform with g_file_test().
 */
typedef enum {
	G_FILE_TEST_IS_REGULAR = 1 << 0,
	G_FILE_TEST_IS_SYMLINK = 1 << 1,
	G_FILE_TEST_IS_DIR = 1 << 2,
	G_FILE_TEST_IS_EXECUTABLE = 1 << 3,
	G_FILE_TEST_EXISTS = 1 << 4
} GFileTest;
/**
 * GFileSetContentsFlags:
 * @G_FILE_SET_CONTENTS_NONE: No special write guarantees.
 * @G_FILE_SET_CONTENTS_CONSISTENT: Write atomically using a temporary file where possible.
 * @G_FILE_SET_CONTENTS_DURABLE: Request that data be flushed to durable storage.
 * @G_FILE_SET_CONTENTS_ONLY_EXISTING: Only write if the file already exists.
 *
 * Flags controlling how g_file_set_contents_full() writes a file.
 */
typedef enum {
	G_FILE_SET_CONTENTS_NONE = 0,
	G_FILE_SET_CONTENTS_CONSISTENT = 1 << 0,
	G_FILE_SET_CONTENTS_DURABLE = 1 << 1,
	G_FILE_SET_CONTENTS_ONLY_EXISTING = 1 << 2
} GFileSetContentsFlags;

/**
 * g_file_error_quark:
 *
 * Returns the #GQuark for the file error domain.
 *
 * Returns: the #GQuark for the file error domain.
 */
_GLIB_EXTERN GQuark g_file_error_quark(void);
/**
 * g_file_error_from_errno:
 * @err_no: the err no.
 *
 * Maps an errno value to a #GFileError code.
 *
 * Returns: a #GFileError code.
 */
_GLIB_EXTERN GFileError g_file_error_from_errno(gint err_no);
/**
 * g_file_get_contents:
 * @filename: a filesystem path.
 * @contents: (out) (array length=length) (transfer full): return location for the newly allocated contents.
 * @length: (out) (nullable) (transfer full): return location for the length of the contents, or %NULL.
 * @error: (out) (nullable): return location for a #GError, or %NULL.
 *
 * Reads the entire contents of @filename into memory.
 *
 * Returns: %TRUE on success, %FALSE on error.
 */
_GLIB_EXTERN gboolean g_file_get_contents(const gchar *filename, gchar **contents,
					  gsize *length, GError **error);
/**
 * g_file_set_contents:
 * @filename: a filesystem path.
 * @contents: (array length=length): the data to write.
 * @length: the length of @contents, or -1 for a NUL-terminated string.
 * @error: (out) (nullable): return location for a #GError, or %NULL.
 *
 * Writes @contents to @filename, replacing its contents.
 *
 * Returns: %TRUE on success, %FALSE on error.
 *
 * Since: 2.8
 */
_GLIB_EXTERN gboolean g_file_set_contents(const gchar *filename, const gchar *contents,
					  gssize length, GError **error);
/**
 * g_file_set_contents_full:
 * @filename: a filesystem path.
 * @contents: (array length=length): the data to write.
 * @length: the length of @contents, or -1 for a NUL-terminated string.
 * @flags: a set of #GFileSetContentsFlags.
 * @mode: the file mode to use when creating the file.
 * @error: (out) (nullable): return location for a #GError, or %NULL.
 *
 * Writes @contents to @filename using the given flags and mode.
 *
 * Returns: %TRUE on success, %FALSE on error.
 *
 * Since: 2.66
 */
_GLIB_EXTERN gboolean g_file_set_contents_full(const gchar *filename, const gchar *contents,
					       gssize length, GFileSetContentsFlags flags,
					       gint mode, GError **error);
/**
 * g_file_read_link:
 * @filename: a filesystem path.
 * @error: (out) (nullable): return location for a #GError, or %NULL.
 *
 * Reads the target of the symbolic link at @filename.
 *
 * Returns: (transfer full): a newly allocated link target, or %NULL.
 *
 * Since: 2.4
 */
_GLIB_EXTERN gchar *g_file_read_link(const gchar *filename, GError **error);
/**
 * g_mkdtemp:
 * @tmpl: a writable template string ending in XXXXXX.
 *
 * Creates a unique temporary directory from template @tmpl.
 *
 * Returns: (transfer full nullable): the modified @tmpl string, or %NULL.
 *
 * Since: 2.30
 */
_GLIB_EXTERN gchar *g_mkdtemp(gchar *tmpl);
/**
 * g_mkstemp:
 * @tmpl: a writable template string ending in XXXXXX.
 *
 * Creates a unique temporary file from template @tmpl.
 *
 * Returns: an open file descriptor, or -1 on error.
 */
_GLIB_EXTERN gint g_mkstemp(gchar *tmpl);
/**
 * g_mkstemp_full:
 * @tmpl: a writable template string ending in XXXXXX.
 * @flags: a set of flags.
 * @mode: the file mode.
 *
 * Creates a unique temporary file with the given flags and mode.
 *
 * Returns: an open file descriptor, or -1 on error.
 *
 * Since: 2.22
 */
_GLIB_EXTERN gint g_mkstemp_full(gchar *tmpl, gint flags, gint mode);
/**
 * g_file_open_tmp:
 * @tmpl: (nullable): a template string, or %NULL.
 * @name_used: (out) (transfer full): return location for the created filename, or %NULL.
 * @error: (out) (nullable): return location for a #GError, or %NULL.
 *
 * Creates and opens a unique temporary file.
 *
 * Returns: an open file descriptor, or -1 on error.
 */
_GLIB_EXTERN gint g_file_open_tmp(const gchar *tmpl, gchar **name_used, GError **error);
/**
 * g_mkdir_with_parents:
 * @pathname: the directory path to create.
 * @mode: the file mode.
 *
 * Creates @pathname and any missing parent directories.
 *
 * Returns: 0 on success, -1 on error.
 *
 * Since: 2.8
 */
_GLIB_EXTERN gint g_mkdir_with_parents(const gchar *pathname, gint mode);
/**
 * g_mkdir:
 * @pathname: a filesystem path.
 * @mode: the file mode.
 *
 * Creates the directory @pathname with permissions @mode.
 *
 * Returns: 0 on success, -1 on error.
 *
 * Since: 2.6
 */
_GLIB_EXTERN gint g_mkdir(const gchar *pathname, gint mode);
/**
 * g_rmdir:
 * @filename: a filesystem path.
 *
 * Removes the empty directory @filename.
 *
 * Returns: 0 on success, -1 on error.
 *
 * Since: 2.6
 */
_GLIB_EXTERN gint g_rmdir(const gchar *filename);
/**
 * g_unlink:
 * @filename: a filesystem path.
 *
 * Removes the file @filename.
 *
 * Returns: 0 on success, -1 on error.
 *
 * Since: 2.6
 */
_GLIB_EXTERN gint g_unlink(const gchar *filename);
/**
 * g_chmod:
 * @filename: a filesystem path.
 * @mode: the file mode.
 *
 * Changes the permissions of @filename to @mode.
 *
 * Returns: 0 on success, -1 on error.
 *
 * Since: 2.8
 */
_GLIB_EXTERN gint g_chmod(const gchar *filename, gint mode);
/**
 * g_build_filenamev:
 * @args: a #va_list of arguments.
 *
 * Builds a path from the string array @args.
 *
 * Returns: (transfer full): a newly allocated path string.
 *
 * Since: 2.8
 */
_GLIB_EXTERN gchar *g_build_filenamev(gchar **args) G_GNUC_MALLOC;
/**
 * g_build_filename_valist:
 * @first_element: the first path element.
 * @args: a #va_list of arguments.
 *
 * Builds a path from a #va_list of path elements.
 *
 * Returns: (transfer full): a newly allocated path string.
 *
 * Since: 2.56
 */
_GLIB_EXTERN gchar *g_build_filename_valist(const gchar *first_element, va_list *args) G_GNUC_MALLOC;
/**
 * g_build_path:
 * @separator: the separator string, or %NULL.
 * @first_element: the first path element.
 * @...: additional path elements terminated by %NULL.
 *
 * Builds a path from elements separated by @separator.
 *
 * Returns: (transfer full): a newly allocated path string.
 */
_GLIB_EXTERN gchar *g_build_path(const gchar *separator, const gchar *first_element, ...)
	G_GNUC_MALLOC G_GNUC_NULL_TERMINATED;
/**
 * g_build_pathv:
 * @separator: the separator string, or %NULL.
 * @args: a #va_list of arguments.
 *
 * Builds a path from @args using @separator.
 *
 * Returns: (transfer full): a newly allocated path string.
 *
 * Since: 2.8
 */
_GLIB_EXTERN gchar *g_build_pathv(const gchar *separator, gchar **args) G_GNUC_MALLOC;
/**
 * g_canonicalize_filename:
 * @filename: a filesystem path.
 * @relative_to: (nullable): a string.
 *
 * Returns a canonical absolute path for @filename.
 *
 * Returns: (transfer full): a newly allocated canonical filename.
 *
 * Since: 2.58
 */
_GLIB_EXTERN gchar *g_canonicalize_filename(const gchar *filename,
					    const gchar *relative_to) G_GNUC_MALLOC;
/**
 * g_path_skip_root:
 * @file_name: a filesystem path.
 *
 * Returns a pointer past the root component of @file_name.
 *
 * Returns: (transfer none nullable): a pointer past the root, or %NULL.
 */
_GLIB_EXTERN const gchar *g_path_skip_root(const gchar *file_name) G_GNUC_PURE;
/**
 * g_get_home_dir:
 *
 * Returns the user home directory.
 *
 * Returns: (transfer none): the home directory.
 */
_GLIB_EXTERN const gchar *g_get_home_dir(void);
/**
 * g_get_tmp_dir:
 *
 * Returns the temporary directory path.
 *
 * Returns: (transfer none): the temporary directory.
 */
_GLIB_EXTERN const gchar *g_get_tmp_dir(void);
/**
 * g_get_user_name:
 *
 * Returns the current user name.
 *
 * Returns: (transfer none): the user name.
 */
_GLIB_EXTERN const gchar *g_get_user_name(void);
/**
 * g_get_real_name:
 *
 * Returns the real name of the current user.
 *
 * Returns: (transfer none): the real name.
 */
_GLIB_EXTERN const gchar *g_get_real_name(void);
/**
 * g_get_host_name:
 *
 * Returns the system host name.
 *
 * Returns: (transfer none): the host name.
 *
 * Since: 2.8
 */
_GLIB_EXTERN const gchar *g_get_host_name(void);
/**
 * g_get_user_runtime_dir:
 *
 * Returns the user runtime directory.
 *
 * Returns: (transfer none): the runtime directory.
 *
 * Since: 2.28
 */
_GLIB_EXTERN const gchar *g_get_user_runtime_dir(void);
/**
 * g_get_user_config_dir:
 *
 * Returns the user configuration directory.
 *
 * Returns: (transfer none): the configuration directory.
 *
 * Since: 2.6
 */
_GLIB_EXTERN const gchar *g_get_user_config_dir(void);
/**
 * g_get_user_data_dir:
 *
 * Returns the user data directory.
 *
 * Returns: (transfer none): the data directory.
 *
 * Since: 2.6
 */
_GLIB_EXTERN const gchar *g_get_user_data_dir(void);
/**
 * g_get_user_cache_dir:
 *
 * Returns the user cache directory.
 *
 * Returns: (transfer none): the cache directory.
 *
 * Since: 2.6
 */
_GLIB_EXTERN const gchar *g_get_user_cache_dir(void);
/**
 * g_get_system_data_dirs:
 *
 * Returns the system data directories.
 *
 * Returns: (transfer none): the list of system data directories.
 *
 * Since: 2.6
 */
_GLIB_EXTERN const gchar *const *g_get_system_data_dirs(void);
/**
 * g_get_system_config_dirs:
 *
 * Returns the system configuration directories.
 *
 * Returns: (transfer none): the list of system configuration directories.
 *
 * Since: 2.6
 */
_GLIB_EXTERN const gchar *const *g_get_system_config_dirs(void);
/**
 * g_get_prgname:
 *
 * Returns the program name.
 *
 * Returns: (transfer none nullable): the program name, or %NULL.
 */
_GLIB_EXTERN const gchar *g_get_prgname(void);
/**
 * g_set_prgname:
 * @prgname: a string.
 *
 * Sets the program name.
 */
_GLIB_EXTERN void g_set_prgname(const gchar *prgname);
/**
 * g_get_application_name:
 *
 * Returns the application name.
 *
 * Returns: (transfer none nullable): the application name, or %NULL.
 *
 * Since: 2.2
 */
_GLIB_EXTERN const gchar *g_get_application_name(void);
/**
 * g_set_application_name:
 * @application_name: a string.
 *
 * Sets the application name.
 *
 * Since: 2.2
 */
_GLIB_EXTERN void g_set_application_name(const gchar *application_name);
/**
 * g_getenv:
 * @variable: an environment variable name.
 *
 * Returns the value of environment variable @variable.
 *
 * Returns: (transfer none nullable): the value of @variable, or %NULL.
 */
_GLIB_EXTERN const gchar *g_getenv(const gchar *variable);
/**
 * g_setenv:
 * @variable: an environment variable name.
 * @value: a value.
 * @overwrite: whether to overwrite an existing variable.
 *
 * Sets environment variable @variable to @value.
 *
 * Returns: %TRUE on success.
 *
 * Since: 2.4
 */
_GLIB_EXTERN gboolean g_setenv(const gchar *variable, const gchar *value, gboolean overwrite);
/**
 * g_unsetenv:
 * @variable: an environment variable name.
 *
 * Removes environment variable @variable.
 *
 * Since: 2.4
 */
_GLIB_EXTERN void g_unsetenv(const gchar *variable);
/**
 * g_get_environ:
 *
 * Returns a copy of the process environment.
 *
 * Returns: (transfer full): a newly allocated environment array.
 *
 * Since: 2.28
 */
_GLIB_EXTERN gchar **g_get_environ(void);
/**
 * g_environ_setenv:
 * @envp: (nullable) (transfer full): an environment array, or %NULL.
 * @variable: an environment variable name.
 * @value: a value.
 * @overwrite: whether to overwrite an existing variable.
 *
 * Sets @variable in an environment array.
 *
 * Returns: (transfer full): the updated environment array.
 *
 * Since: 2.32
 */
_GLIB_EXTERN gchar **g_environ_setenv(gchar **envp, const gchar *variable, const gchar *value,
				      gboolean overwrite);
/**
 * g_environ_unsetenv:
 * @envp: (nullable) (transfer full): an environment array, or %NULL.
 * @variable: an environment variable name.
 *
 * Removes @variable from an environment array.
 *
 * Returns: (transfer full): the updated environment array.
 *
 * Since: 2.32
 */
_GLIB_EXTERN gchar **g_environ_unsetenv(gchar **envp, const gchar *variable);
/**
 * g_environ_getenv:
 * @envp: (nullable): an environment array, or %NULL.
 * @variable: an environment variable name.
 *
 * Returns the value of @variable in @envp.
 *
 * Returns: (transfer none nullable): the value of @variable, or %NULL.
 *
 * Since: 2.32
 */
_GLIB_EXTERN gchar *g_environ_getenv(gchar **envp, const gchar *variable);
/**
 * GUserDirectory:
 * @G_USER_DIRECTORY_DESKTOP: The user desktop directory.
 * @G_USER_DIRECTORY_DOCUMENTS: The user documents directory.
 * @G_USER_DIRECTORY_DOWNLOAD: The user download directory.
 * @G_USER_DIRECTORY_MUSIC: The user music directory.
 * @G_USER_DIRECTORY_PICTURES: The user pictures directory.
 * @G_USER_DIRECTORY_PUBLIC_SHARE: The user public share directory.
 * @G_USER_DIRECTORY_TEMPLATES: The user templates directory.
 * @G_USER_DIRECTORY_VIDEOS: The user videos directory.
 * @G_USER_N_DIRECTORIES: The number of user special directories.
 *
 * Identifiers for the user special directories returned by g_get_user_special_dir().
 */
typedef enum {
	G_USER_DIRECTORY_DESKTOP,
	G_USER_DIRECTORY_DOCUMENTS,
	G_USER_DIRECTORY_DOWNLOAD,
	G_USER_DIRECTORY_MUSIC,
	G_USER_DIRECTORY_PICTURES,
	G_USER_DIRECTORY_PUBLIC_SHARE,
	G_USER_DIRECTORY_TEMPLATES,
	G_USER_DIRECTORY_VIDEOS,
	G_USER_N_DIRECTORIES
} GUserDirectory;
/**
 * g_get_user_special_dir:
 * @directory: a directory name.
 *
 * Returns the user special directory for @directory.
 *
 * Returns: (transfer none nullable): the special directory path, or %NULL.
 *
 * Since: 2.14
 */
_GLIB_EXTERN const gchar *g_get_user_special_dir(GUserDirectory directory);

/* GDir */
/**
 * GDir:
 *
 * A directory handle for enumerating directory entries.
 */
typedef struct _GDir GDir;
/**
 * g_dir_open:
 * @path: a filesystem path.
 * @flags: reserved flags (ignored by DTK).
 * @error: (out) (nullable): return location for a #GError, or %NULL.
 *
 * Opens directory @path for reading its entries.
 *
 * DTK opens directories with POSIX opendir/readdir; flags are accepted and ignored.
 *
 * Returns: (transfer full): a #GDir handle, or %NULL on error.
 */
_GLIB_EXTERN GDir *g_dir_open(const gchar *path, guint flags, GError **error);
/**
 * g_dir_read_name:
 * @dir: a #GDir.
 *
 * Returns the next entry name from @dir.
 *
 * Returns: (transfer none): the next entry name, or %NULL.
 */
_GLIB_EXTERN const gchar *g_dir_read_name(GDir *dir);
/**
 * g_dir_rewind:
 * @dir: a #GDir.
 *
 * Rewinds @dir to the first entry.
 */
_GLIB_EXTERN void g_dir_rewind(GDir *dir);
/**
 * g_dir_close:
 * @dir: (transfer full): a #GDir.
 *
 * Closes @dir.
 */
_GLIB_EXTERN void g_dir_close(GDir *dir);

/**
 * G_SHELL_ERROR:
 *
 * Returns the quark for the shell error domain.
 */
#define G_SHELL_ERROR (g_shell_error_quark())
/**
 * GShellError:
 * @G_SHELL_ERROR_BAD_QUOTING: The shell string had invalid quoting.
 * @G_SHELL_ERROR_EMPTY_STRING: The shell string was empty.
 * @G_SHELL_ERROR_FAILED: A generic shell parsing error occurred.
 *
 * Error codes returned by shell quoting and parsing functions.
 */
typedef enum {
	G_SHELL_ERROR_BAD_QUOTING,
	G_SHELL_ERROR_EMPTY_STRING,
	G_SHELL_ERROR_FAILED
} GShellError;
/**
 * g_shell_error_quark:
 *
 * Returns the #GQuark for the shell error domain.
 *
 * Returns: the #GQuark for the shell error domain.
 */
_GLIB_EXTERN GQuark g_shell_error_quark(void);
/* Filename/URI conversion (Unix subset) */
/**
 * g_filename_to_uri:
 * @filename: a filesystem path.
 * @hostname: (nullable): an optional hostname, or %NULL.
 * @error: (out) (nullable): return location for a #GError, or %NULL.
 *
 * Converts a local filename to a file:// URI.
 *
 * Returns: (transfer full): a newly allocated URI string, or %NULL.
 */
_GLIB_EXTERN gchar *g_filename_to_uri(const gchar *filename, const gchar *hostname,
				      GError **error) G_GNUC_MALLOC;
/**
 * g_filename_from_uri:
 * @uri: a URI string.
 * @hostname: (out) (optional) (nullable) (transfer full): an optional hostname, or %NULL.
 * @error: (out) (nullable): return location for a #GError, or %NULL.
 *
 * Converts a file:// URI to a local filename.
 *
 * Returns: (transfer full): a newly allocated filename, or %NULL.
 */
_GLIB_EXTERN gchar *g_filename_from_uri(const gchar *uri, gchar **hostname,
					GError **error) G_GNUC_MALLOC;
/**
 * g_filename_display_name:
 * @filename: a filesystem path.
 *
 * Converts @filename to a displayable UTF-8 string.
 *
 * Returns: (transfer full): a newly allocated display string.
 *
 * Since: 2.6
 */
_GLIB_EXTERN gchar *g_filename_display_name(const gchar *filename) G_GNUC_MALLOC;
/**
 * g_filename_to_utf8:
 * @opsysstring: a string.
 * @len: the length in bytes or elements.
 * @bytes_read: (out) (optional) (nullable) (transfer full): return location for the number of bytes read, or %NULL.
 * @bytes_written: (out) (optional) (nullable) (transfer full): return location for the number of bytes written, or %NULL.
 * @error: (out) (nullable): return location for a #GError, or %NULL.
 *
 * Converts a filename from the filesystem encoding to UTF-8.
 *
 * Returns: (transfer full): a newly allocated UTF-8 string, or %NULL.
 */
_GLIB_EXTERN gchar *g_filename_to_utf8(const gchar *opsysstring, gssize len, gsize *bytes_read,
				       gsize *bytes_written, GError **error) G_GNUC_MALLOC;
/**
 * g_filename_from_utf8:
 * @utf8string: a string.
 * @len: the length in bytes or elements.
 * @bytes_read: (out) (optional) (nullable) (transfer full): return location for the number of bytes read, or %NULL.
 * @bytes_written: (out) (optional) (nullable) (transfer full): return location for the number of bytes written, or %NULL.
 * @error: (out) (nullable): return location for a #GError, or %NULL.
 *
 * Converts a UTF-8 string to the filesystem encoding.
 *
 * Returns: (transfer full): a newly allocated filename, or %NULL.
 */
_GLIB_EXTERN gchar *g_filename_from_utf8(const gchar *utf8string, gssize len,
					 gsize *bytes_read, gsize *bytes_written,
					 GError **error) G_GNUC_MALLOC;

/* Shell-like argument splitting and quoting */
/**
 * g_shell_parse_argv:
 * @command_line: a string.
 * @argcp: (out) (optional) (nullable) (transfer full): return location for the argument count, or %NULL.
 * @argvp: (out) (optional) (array length=argcp) (nullable) (transfer full): return location for the argument array.
 * @error: (out) (nullable): return location for a #GError, or %NULL.
 *
 * Splits a command line into arguments using shell quoting rules.
 *
 * Returns: %TRUE on success, %FALSE on error.
 */
_GLIB_EXTERN gboolean g_shell_parse_argv(const gchar *command_line, gint *argcp,
					 gchar ***argvp, GError **error);
/**
 * g_shell_quote:
 * @unquoted_string: a string.
 *
 * Quotes @unquoted_string for use in a shell command line.
 *
 * Returns: (transfer full): a newly allocated quoted string.
 */
_GLIB_EXTERN gchar *g_shell_quote(const gchar *unquoted_string) G_GNUC_MALLOC;
/**
 * g_shell_unquote:
 * @quoted_string: a string.
 * @error: (out) (nullable): return location for a #GError, or %NULL.
 *
 * Removes shell quoting from @quoted_string.
 *
 * Returns: (transfer full): a newly allocated unquoted string, or %NULL.
 */
_GLIB_EXTERN gchar *g_shell_unquote(const gchar *quoted_string, GError **error) G_GNUC_MALLOC;

/* Process spawning */
/**
 * G_SPAWN_ERROR:
 *
 * Returns the quark for the spawn error domain.
 */
#define G_SPAWN_ERROR (g_spawn_error_quark())
/**
 * GSpawnError:
 * @G_SPAWN_ERROR_FORK: The child process could not be forked.
 * @G_SPAWN_ERROR_READ: Reading from the child process failed.
 * @G_SPAWN_ERROR_CHDIR: Changing to the working directory failed.
 * @G_SPAWN_ERROR_ACCES: Permission was denied executing the program.
 * @G_SPAWN_ERROR_PERM: Operation not permitted.
 * @G_SPAWN_ERROR_TOO_BIG: The argument list was too large.
 * @G_SPAWN_ERROR_NOEXEC: The program is not an executable format.
 * @G_SPAWN_ERROR_NAMETOOLONG: The program name is too long.
 * @G_SPAWN_ERROR_NOENT: The program was not found.
 * @G_SPAWN_ERROR_NOMEM: Out of memory.
 * @G_SPAWN_ERROR_NOTDIR: A path component is not a directory.
 * @G_SPAWN_ERROR_LOOP: Too many symbolic links.
 * @G_SPAWN_ERROR_TXTBUSY: The program file is busy.
 * @G_SPAWN_ERROR_IO: An I/O error occurred.
 * @G_SPAWN_ERROR_NFILE: Too many open files in the system.
 * @G_SPAWN_ERROR_MFILE: Too many open files in the process.
 * @G_SPAWN_ERROR_INVAL: Invalid argument.
 * @G_SPAWN_ERROR_ISDIR: The program path is a directory.
 * @G_SPAWN_ERROR_LIBBAD: An executable library was corrupted.
 * @G_SPAWN_ERROR_FAILED: A generic spawn error occurred.
 *
 * Error codes returned by process spawning functions.
 */
typedef enum {
	G_SPAWN_ERROR_FORK,
	G_SPAWN_ERROR_READ,
	G_SPAWN_ERROR_CHDIR,
	G_SPAWN_ERROR_ACCES,
	G_SPAWN_ERROR_PERM,
	G_SPAWN_ERROR_TOO_BIG,
	G_SPAWN_ERROR_NOEXEC,
	G_SPAWN_ERROR_NAMETOOLONG,
	G_SPAWN_ERROR_NOENT,
	G_SPAWN_ERROR_NOMEM,
	G_SPAWN_ERROR_NOTDIR,
	G_SPAWN_ERROR_LOOP,
	G_SPAWN_ERROR_TXTBUSY,
	G_SPAWN_ERROR_IO,
	G_SPAWN_ERROR_NFILE,
	G_SPAWN_ERROR_MFILE,
	G_SPAWN_ERROR_INVAL,
	G_SPAWN_ERROR_ISDIR,
	G_SPAWN_ERROR_LIBBAD,
	G_SPAWN_ERROR_FAILED
} GSpawnError;
/**
 * G_SPAWN_EXIT_ERROR:
 *
 * Returns the quark for the spawn exit error domain.
 */
#define G_SPAWN_EXIT_ERROR (g_spawn_exit_error_quark())
/**
 * GSpawnFlags:
 * @G_SPAWN_DEFAULT: No flags are set.
 * @G_SPAWN_LEAVE_DESCRIPTORS_OPEN: Do not close inherited file descriptors in the child.
 * @G_SPAWN_DO_NOT_REAP_CHILD: Do not reap the child automatically.
 * @G_SPAWN_SEARCH_PATH: Search the PATH environment variable for the program.
 * @G_SPAWN_STDOUT_TO_DEV_NULL: Redirect standard output to /dev/null.
 * @G_SPAWN_STDERR_TO_DEV_NULL: Redirect standard error to /dev/null.
 * @G_SPAWN_CHILD_INHERITS_STDIN: Let the child inherit standard input.
 * @G_SPAWN_FILE_AND_ARGV_ZERO: Use the first argument as the program file.
 * @G_SPAWN_SEARCH_PATH_FROM_ENVP: Search the PATH from the supplied environment.
 * @G_SPAWN_CLOEXEC_PIPES: Create pipes with close-on-exec set.
 * @G_SPAWN_CHILD_INHERITS_STDOUT: Let the child inherit standard output.
 * @G_SPAWN_CHILD_INHERITS_STDERR: Let the child inherit standard error.
 * @G_SPAWN_STDIN_FROM_DEV_NULL: Redirect standard input from /dev/null.
 *
 * Flags controlling how g_spawn_sync() and g_spawn_async() spawn a child process.
 */
typedef enum {
	G_SPAWN_DEFAULT = 0,
	G_SPAWN_LEAVE_DESCRIPTORS_OPEN = 1 << 0,
	G_SPAWN_DO_NOT_REAP_CHILD = 1 << 1,
	G_SPAWN_SEARCH_PATH = 1 << 2,
	G_SPAWN_STDOUT_TO_DEV_NULL = 1 << 3,
	G_SPAWN_STDERR_TO_DEV_NULL = 1 << 4,
	G_SPAWN_CHILD_INHERITS_STDIN = 1 << 5,
	G_SPAWN_FILE_AND_ARGV_ZERO = 1 << 6,
	G_SPAWN_SEARCH_PATH_FROM_ENVP = 1 << 7,
	G_SPAWN_CLOEXEC_PIPES = 1 << 8,
	G_SPAWN_CHILD_INHERITS_STDOUT = 1 << 9,
	G_SPAWN_CHILD_INHERITS_STDERR = 1 << 10,
	G_SPAWN_STDIN_FROM_DEV_NULL = 1 << 11
} GSpawnFlags;
/**
 * GSpawnChildSetupFunc:
 * @user_data: user data passed to the function.
 *
 * Specifies the type of a callback run in a child process before exec.
 */
typedef void (*GSpawnChildSetupFunc)(gpointer user_data);
/**
 * g_spawn_error_quark:
 *
 * Returns the #GQuark for the spawn error domain.
 *
 * Returns: the #GQuark for the spawn error domain.
 */
_GLIB_EXTERN GQuark g_spawn_error_quark(void);
/**
 * g_spawn_exit_error_quark:
 *
 * Returns the #GQuark for the spawn exit status domain.
 *
 * Returns: the #GQuark for the spawn exit error domain.
 */
_GLIB_EXTERN GQuark g_spawn_exit_error_quark(void);
/**
 * g_spawn_sync:
 * @working_directory: (nullable): a string.
 * @argv: the argument vector.
 * @envp: (nullable): an environment array, or %NULL.
 * @flags: a set of #GSpawnFlags.
 * @child_setup: (nullable): a #GSpawnChildSetupFunc.
 * @user_data: (nullable): user data passed to the callback.
 * @standard_output: (out) (optional) (nullable) (transfer full): return location for stdout data, or %NULL.
 * @standard_error: (out) (optional) (nullable) (transfer full): return location for stderr data, or %NULL.
 * @wait_status: (out) (optional) (nullable) (transfer full): return location for the child wait status, or %NULL.
 * @error: (out) (nullable): return location for a #GError, or %NULL.
 *
 * Spawns a child process and waits for it to exit.
 *
 * DTK spawns processes with POSIX fork/exec and pipes.
 *
 * Returns: %TRUE on success, %FALSE on error.
 */
_GLIB_EXTERN gboolean g_spawn_sync(const gchar *working_directory, gchar **argv,
				   gchar **envp, GSpawnFlags flags,
				   GSpawnChildSetupFunc child_setup, gpointer user_data,
				   gchar **standard_output, gchar **standard_error,
				   gint *wait_status, GError **error);
/**
 * g_spawn_async:
 * @working_directory: (nullable): a string.
 * @argv: the argument vector.
 * @envp: (nullable): an environment array, or %NULL.
 * @flags: a set of #GSpawnFlags.
 * @child_setup: (nullable): a #GSpawnChildSetupFunc.
 * @user_data: (nullable): user data passed to the callback.
 * @child_pid: (out) (optional) (nullable) (transfer full): return location for the child PID, or %NULL.
 * @error: (out) (nullable): return location for a #GError, or %NULL.
 *
 * Spawns a child process asynchronously.
 *
 * Returns: %TRUE on success, %FALSE on error.
 */
_GLIB_EXTERN gboolean g_spawn_async(const gchar *working_directory, gchar **argv,
				    gchar **envp, GSpawnFlags flags,
				    GSpawnChildSetupFunc child_setup, gpointer user_data,
				    gint *child_pid, GError **error);
/**
 * g_spawn_async_with_pipes:
 * @working_directory: (nullable): a string.
 * @argv: the argument vector.
 * @envp: (nullable): an environment array, or %NULL.
 * @flags: a set of #GSpawnFlags.
 * @child_setup: (nullable): a #GSpawnChildSetupFunc.
 * @user_data: (nullable): user data passed to the callback.
 * @child_pid: (out) (optional) (nullable) (transfer full): return location for the child PID, or %NULL.
 * @standard_input: (out) (optional) (nullable) (transfer full): return location for the stdin fd, or %NULL.
 * @standard_output: (out) (optional) (nullable) (transfer full): return location for the stdout fd, or %NULL.
 * @standard_error: (out) (optional) (nullable) (transfer full): return location for the stderr fd, or %NULL.
 * @error: (out) (nullable): return location for a #GError, or %NULL.
 *
 * Spawns a child process asynchronously with optional pipes.
 *
 * DTK spawns processes with POSIX fork/exec and pipes; file descriptor remapping is not available.
 *
 * Returns: %TRUE on success, %FALSE on error.
 */
_GLIB_EXTERN gboolean g_spawn_async_with_pipes(const gchar *working_directory, gchar **argv,
					       gchar **envp, GSpawnFlags flags,
					       GSpawnChildSetupFunc child_setup, gpointer user_data,
					       gint *child_pid, gint *standard_input,
					       gint *standard_output, gint *standard_error,
					       GError **error);
/**
 * g_spawn_command_line_sync:
 * @command_line: a string.
 * @standard_output: (out) (optional) (nullable) (transfer full): return location for stdout data, or %NULL.
 * @standard_error: (out) (optional) (nullable) (transfer full): return location for stderr data, or %NULL.
 * @wait_status: (out) (optional) (nullable) (transfer full): return location for the child wait status, or %NULL.
 * @error: (out) (nullable): return location for a #GError, or %NULL.
 *
 * Runs a command line synchronously and waits for completion.
 *
 * Returns: %TRUE on success, %FALSE on error.
 */
_GLIB_EXTERN gboolean g_spawn_command_line_sync(const gchar *command_line,
						gchar **standard_output,
						gchar **standard_error,
						gint *wait_status, GError **error);
/**
 * g_spawn_command_line_async:
 * @command_line: a string.
 * @error: (out) (nullable): return location for a #GError, or %NULL.
 *
 * Runs a command line asynchronously.
 *
 * Returns: %TRUE on success, %FALSE on error.
 */
_GLIB_EXTERN gboolean g_spawn_command_line_async(const gchar *command_line, GError **error);
/**
 * g_spawn_check_wait_status:
 * @wait_status: the wait status.
 * @error: (out) (nullable): return location for a #GError, or %NULL.
 *
 * Checks a wait status returned by a spawned child.
 *
 * Returns: %TRUE if the child exited successfully.
 *
 * Since: 2.70
 */
_GLIB_EXTERN gboolean g_spawn_check_wait_status(gint wait_status, GError **error);
/**
 * g_spawn_check_exit_status:
 * @wait_status: the wait status.
 * @error: (out) (nullable): return location for a #GError, or %NULL.
 *
 * Checks an exit status returned by a spawned child.
 *
 * Returns: %TRUE if the child exited successfully.
 *
 * Since: 2.34
 */
_GLIB_EXTERN gboolean g_spawn_check_exit_status(gint wait_status, GError **error);
/**
 * g_spawn_close_pid:
 * @pid: the pid.
 *
 * Releases resources associated with a child PID.
 */
_GLIB_EXTERN void g_spawn_close_pid(gint pid);

/* ================================================================== */
/**
 * SECTION:glib-variant
 * @title: GVariant
 * @short_description: Typed variant values, builders, dictionaries and text format
 *
 * DTK implements the GLib GVariant model for basic types, strings, object paths, signatures, variants, maybe types, arrays, tuples, dictionary entries and dictionaries (including a{sv}). Values are immutable and reference counted with GLib floating-reference semantics. Builders, iterators, GVariantDict, format-string conversions (g_variant_new()/g_variant_get() and va variants), text parsing/printing, normal-form serialization, byteswap and from_data/from_bytes constructors are implemented. The serialized byte layout follows the GLib normal-form wire format for the supported types and is compatible with upstream GLib on matched-endian hosts.
 */
/* GVariant                                                             */
/* ================================================================== */
/**
 * GVariantType:
 *
 * An opaque pointer to a type string describing a #GVariant type.
 */
typedef struct _GVariantType GVariantType;
/**
 * GVariant:
 *
 * A reference-counted, immutable typed variant value.
 */
typedef struct _GVariant GVariant;
/**
 * GVariantDict:
 * @u: private storage
 *
 * A mutable dictionary of #GVariant values, convertible to and from a{sv}.
 */
typedef struct _GVariantDict GVariantDict;
/**
 * GVariantBuilder:
 * @u: private storage
 *
 * A builder for constructing #GVariant values incrementally.
 */
typedef struct _GVariantBuilder GVariantBuilder;
/**
 * GVariantIter:
 * @x: private storage
 *
 * An iterator over the children of a container #GVariant.
 */
typedef struct _GVariantIter GVariantIter;
/**
 * GVariantBuilder:
 * @u: private storage
 *
 * Public layout of #GVariantBuilder with room for stack allocation.
 */
struct _GVariantBuilder {
	/*< private >*/
	union {
		struct {
			gsize partial_magic;
			const GVariantType *type;
			guintptr y[14];
		} s;
		guintptr x[16];
	} u;
};
/**
 * GVariantDict:
 * @u: private storage
 *
 * Public layout of #GVariantDict with room for stack allocation.
 */
struct _GVariantDict {
	/*< private >*/
	union {
		struct {
			GVariant *asv;
			gsize partial_magic;
			guintptr y[14];
		} s;
		guintptr x[16];
	} u;
};
/**
 * GVariantIter:
 * @x: private storage
 *
 * Public layout of #GVariantIter with room for stack allocation.
 */
struct _GVariantIter {
	/*< private >*/
	guintptr x[16];
};

/**
 * G_VARIANT_BUILDER_INIT:
 * @variant_type: a static definite #GVariantType
 *
 * Initializes a stack-allocated #GVariantBuilder for use with g_auto().
 */
#define G_VARIANT_BUILDER_INIT(variant_type) \
	{ { { 2942751021u, variant_type, { 0, } } } }
/**
 * G_VARIANT_BUILDER_INIT_UNSET:
 *
 * Initializes a stack-allocated #GVariantBuilder to the unset state so it can
 * be initialized later with g_variant_builder_init().
 *
 * Since: 2.84
 */
#define G_VARIANT_BUILDER_INIT_UNSET() { 0, }
/**
 * G_VARIANT_DICT_INIT:
 * @asv: (nullable): a dictionary variant or %NULL
 *
 * Initializes a stack-allocated #GVariantDict for use with g_auto().
 */
#define G_VARIANT_DICT_INIT(asv) \
	{ { { asv, 3488698669u, { 0, } } } }

/**
 * GVariantClass:
 * @G_VARIANT_CLASS_BOOLEAN: A boolean value.
 * @G_VARIANT_CLASS_BYTE: An unsigned byte value.
 * @G_VARIANT_CLASS_INT16: A signed 16-bit integer.
 * @G_VARIANT_CLASS_UINT16: An unsigned 16-bit integer.
 * @G_VARIANT_CLASS_INT32: A signed 32-bit integer.
 * @G_VARIANT_CLASS_UINT32: An unsigned 32-bit integer.
 * @G_VARIANT_CLASS_INT64: A signed 64-bit integer.
 * @G_VARIANT_CLASS_UINT64: An unsigned 64-bit integer.
 * @G_VARIANT_CLASS_HANDLE: A D-Bus handle index.
 * @G_VARIANT_CLASS_DOUBLE: A double-precision floating point value.
 * @G_VARIANT_CLASS_STRING: A UTF-8 string.
 * @G_VARIANT_CLASS_OBJECT_PATH: A D-Bus object path.
 * @G_VARIANT_CLASS_SIGNATURE: A D-Bus type signature.
 * @G_VARIANT_CLASS_VARIANT: A variant container.
 * @G_VARIANT_CLASS_MAYBE: A maybe container.
 * @G_VARIANT_CLASS_ARRAY: An array container.
 * @G_VARIANT_CLASS_TUPLE: A tuple container.
 * @G_VARIANT_CLASS_DICT_ENTRY: A dictionary entry container.
 *
 * The type class of a #GVariant, identified by its type string character.
 */
typedef enum {
	G_VARIANT_CLASS_BOOLEAN = 'b',
	G_VARIANT_CLASS_BYTE = 'y',
	G_VARIANT_CLASS_INT16 = 'n',
	G_VARIANT_CLASS_UINT16 = 'q',
	G_VARIANT_CLASS_INT32 = 'i',
	G_VARIANT_CLASS_UINT32 = 'u',
	G_VARIANT_CLASS_INT64 = 'x',
	G_VARIANT_CLASS_UINT64 = 't',
	G_VARIANT_CLASS_HANDLE = 'h',
	G_VARIANT_CLASS_DOUBLE = 'd',
	G_VARIANT_CLASS_STRING = 's',
	G_VARIANT_CLASS_OBJECT_PATH = 'o',
	G_VARIANT_CLASS_SIGNATURE = 'g',
	G_VARIANT_CLASS_VARIANT = 'v',
	G_VARIANT_CLASS_MAYBE = 'm',
	G_VARIANT_CLASS_ARRAY = 'a',
	G_VARIANT_CLASS_TUPLE = '(',
	G_VARIANT_CLASS_DICT_ENTRY = '{'
} GVariantClass;

/**
 * G_VARIANT_TYPE:
 * @type_string: the type string.
 *
 * Casts a type string to a constant #GVariantType pointer.
 */
#define G_VARIANT_TYPE(type_string) ((const GVariantType *)(type_string))
/**
 * G_VARIANT_TYPE_BOOLEAN:
 *
 * GVariant type constant for BOOLEAN.
 */
#define G_VARIANT_TYPE_BOOLEAN ((const GVariantType *)"b")
/**
 * G_VARIANT_TYPE_BYTE:
 *
 * GVariant type constant for BYTE.
 */
#define G_VARIANT_TYPE_BYTE ((const GVariantType *)"y")
/**
 * G_VARIANT_TYPE_INT16:
 *
 * GVariant type constant for INT16.
 */
#define G_VARIANT_TYPE_INT16 ((const GVariantType *)"n")
/**
 * G_VARIANT_TYPE_UINT16:
 *
 * GVariant type constant for UINT16.
 */
#define G_VARIANT_TYPE_UINT16 ((const GVariantType *)"q")
/**
 * G_VARIANT_TYPE_INT32:
 *
 * GVariant type constant for INT32.
 */
#define G_VARIANT_TYPE_INT32 ((const GVariantType *)"i")
/**
 * G_VARIANT_TYPE_UINT32:
 *
 * GVariant type constant for UINT32.
 */
#define G_VARIANT_TYPE_UINT32 ((const GVariantType *)"u")
/**
 * G_VARIANT_TYPE_INT64:
 *
 * GVariant type constant for INT64.
 */
#define G_VARIANT_TYPE_INT64 ((const GVariantType *)"x")
/**
 * G_VARIANT_TYPE_UINT64:
 *
 * GVariant type constant for UINT64.
 */
#define G_VARIANT_TYPE_UINT64 ((const GVariantType *)"t")
/**
 * G_VARIANT_TYPE_HANDLE:
 *
 * GVariant type constant for HANDLE.
 */
#define G_VARIANT_TYPE_HANDLE ((const GVariantType *)"h")
/**
 * G_VARIANT_TYPE_DOUBLE:
 *
 * GVariant type constant for DOUBLE.
 */
#define G_VARIANT_TYPE_DOUBLE ((const GVariantType *)"d")
/**
 * G_VARIANT_TYPE_STRING:
 *
 * GVariant type constant for STRING.
 */
#define G_VARIANT_TYPE_STRING ((const GVariantType *)"s")
/**
 * G_VARIANT_TYPE_OBJECT_PATH:
 *
 * GVariant type constant for OBJECT PATH.
 */
#define G_VARIANT_TYPE_OBJECT_PATH ((const GVariantType *)"o")
/**
 * G_VARIANT_TYPE_SIGNATURE:
 *
 * GVariant type constant for SIGNATURE.
 */
#define G_VARIANT_TYPE_SIGNATURE ((const GVariantType *)"g")
/**
 * G_VARIANT_TYPE_VARIANT:
 *
 * GVariant type constant for VARIANT.
 */
#define G_VARIANT_TYPE_VARIANT ((const GVariantType *)"v")
/**
 * G_VARIANT_TYPE_ANY:
 *
 * GVariant type constant matching any type.
 */
#define G_VARIANT_TYPE_ANY ((const GVariantType *)"*")
/**
 * G_VARIANT_TYPE_BASIC:
 *
 * GVariant type constant matching any basic type.
 */
#define G_VARIANT_TYPE_BASIC ((const GVariantType *)"?")
/**
 * G_VARIANT_TYPE_MAYBE:
 *
 * GVariant type constant for maybe types.
 */
#define G_VARIANT_TYPE_MAYBE ((const GVariantType *)"m*")
/**
 * G_VARIANT_TYPE_ARRAY:
 *
 * GVariant type constant for array types.
 */
#define G_VARIANT_TYPE_ARRAY ((const GVariantType *)"a*")
/**
 * G_VARIANT_TYPE_TUPLE:
 *
 * GVariant type constant for tuple types.
 */
#define G_VARIANT_TYPE_TUPLE ((const GVariantType *)"r")
/**
 * G_VARIANT_TYPE_UNIT:
 *
 * GVariant type constant for the empty tuple type ().
 */
#define G_VARIANT_TYPE_UNIT ((const GVariantType *)"()")
/**
 * G_VARIANT_TYPE_DICT_ENTRY:
 *
 * GVariant type constant for dictionary entries.
 */
#define G_VARIANT_TYPE_DICT_ENTRY ((const GVariantType *)"{?*}")
/**
 * G_VARIANT_TYPE_DICTIONARY:
 *
 * GVariant type constant for dictionary arrays.
 */
#define G_VARIANT_TYPE_DICTIONARY ((const GVariantType *)"a{?*}")
/**
 * G_VARIANT_TYPE_STRING_ARRAY:
 *
 * GVariant type constant for STRING ARRAY.
 */
#define G_VARIANT_TYPE_STRING_ARRAY ((const GVariantType *)"as")
/**
 * G_VARIANT_TYPE_OBJECT_PATH_ARRAY:
 *
 * GVariant type constant for OBJECT PATH ARRAY.
 */
#define G_VARIANT_TYPE_OBJECT_PATH_ARRAY ((const GVariantType *)"ao")
/**
 * G_VARIANT_TYPE_BYTESTRING:
 *
 * GVariant type constant for BYTESTRING.
 */
#define G_VARIANT_TYPE_BYTESTRING ((const GVariantType *)"ay")
/**
 * G_VARIANT_TYPE_BYTESTRING_ARRAY:
 *
 * GVariant type constant for BYTESTRING ARRAY.
 */
#define G_VARIANT_TYPE_BYTESTRING_ARRAY ((const GVariantType *)"aay")
/**
 * G_VARIANT_TYPE_VARDICT:
 *
 * GVariant type constant for a{sv}.
 */
#define G_VARIANT_TYPE_VARDICT ((const GVariantType *)"a{sv}")

/**
 * g_variant_type_string_is_valid:
 * @type_string: a string.
 *
 * Checks whether @type_string is a syntactically valid GVariant type string.
 *
 * Returns: `TRUE` if @type_string is a valid type string.
 *
 * Since: 2.24
 */
_GLIB_EXTERN gboolean g_variant_type_string_is_valid(const gchar *type_string);
_GLIB_EXTERN gsize g_variant_type_string_get_depth_(const gchar *type_string);
/**
 * g_variant_type_string_scan:
 * @string: the type string to scan.
 * @limit: (nullable): pointer to the end of @string, or %NULL.
 * @end: (out) (optional) (nullable): return location for the end of the scanned type, or %NULL.
 *
 * Scans the first GVariant type string in @string.
 *
 * Returns: `TRUE` if a type string was found.
 *
 * Since: 2.24
 */
_GLIB_EXTERN gboolean g_variant_type_string_scan(const gchar *string, const gchar *limit,
						 const gchar **end);
/**
 * g_variant_type_new:
 * @type_string: a string.
 *
 * Creates a new #GVariantType from @type_string.
 *
 * Returns: (transfer full): a newly allocated #GVariantType.
 *
 * Since: 2.24
 */
_GLIB_EXTERN GVariantType *g_variant_type_new(const gchar *type_string) G_GNUC_MALLOC;
/**
 * g_variant_type_copy:
 * @type: a #GVariantType.
 *
 * Copies @type into a newly allocated #GVariantType.
 *
 * Returns: (transfer full): a newly allocated copy of @type.
 */
_GLIB_EXTERN GVariantType *g_variant_type_copy(const GVariantType *type) G_GNUC_MALLOC;
/**
 * g_variant_type_new_array:
 * @element: the element type.
 *
 * Creates a new array type from @element.
 *
 * Returns: (transfer full): a newly allocated #GVariantType.
 */
_GLIB_EXTERN GVariantType *g_variant_type_new_array(const GVariantType *element) G_GNUC_MALLOC;
/**
 * g_variant_type_new_maybe:
 * @element: the element type.
 *
 * Creates a new maybe type from @element.
 *
 * Returns: (transfer full): a newly allocated #GVariantType.
 */
_GLIB_EXTERN GVariantType *g_variant_type_new_maybe(const GVariantType *element) G_GNUC_MALLOC;
/**
 * g_variant_type_new_tuple:
 * @items: (array length=length): an array of member types.
 * @length: the number of member types.
 *
 * Creates a new tuple type from @items.
 *
 * Returns: (transfer full): a newly allocated #GVariantType.
 */
_GLIB_EXTERN GVariantType *g_variant_type_new_tuple(const GVariantType *const *items,
						    gint length) G_GNUC_MALLOC;
/**
 * g_variant_type_new_dict_entry:
 * @key: the basic key type.
 * @value: the value type.
 *
 * Creates a new dictionary entry type.
 *
 * Returns: (transfer full): a newly allocated #GVariantType.
 */
_GLIB_EXTERN GVariantType *g_variant_type_new_dict_entry(const GVariantType *key,
							 const GVariantType *value)
	G_GNUC_MALLOC;
/**
 * g_variant_type_free:
 * @type: (nullable): a #GVariantType.
 *
 * Frees a #GVariantType allocated by g_variant_type_new().
 */
_GLIB_EXTERN void g_variant_type_free(GVariantType *type);
/**
 * g_variant_type_dup_string:
 * @type: a #GVariantType.
 *
 * Returns a newly allocated string copy of @type.
 *
 * Returns: (transfer full): a newly allocated type string.
 */
_GLIB_EXTERN gchar *g_variant_type_dup_string(const GVariantType *type) G_GNUC_MALLOC;
/**
 * g_variant_type_peek_string:
 * @type: a #GVariantType.
 *
 * Returns the type string of @type without copying.
 *
 * Returns: (transfer none): the type string of @type.
 */
_GLIB_EXTERN const gchar *g_variant_type_peek_string(const GVariantType *type);
/**
 * g_variant_type_equal:
 * @type1: the type1.
 * @type2: the type2.
 *
 * Checks whether two #GVariantType values are equal.
 *
 * Returns: `TRUE` if the two types are equal.
 */
_GLIB_EXTERN gboolean g_variant_type_equal(gconstpointer type1, gconstpointer type2) G_GNUC_PURE;
/**
 * g_variant_type_hash:
 * @type: a #GVariantType.
 *
 * Computes a hash value for @type.
 *
 * Returns: the hash value.
 */
_GLIB_EXTERN guint g_variant_type_hash(gconstpointer type) G_GNUC_PURE;
/**
 * g_variant_type_is_basic:
 * @type: a #GVariantType.
 *
 * Checks whether @type is a basic type.
 *
 * Returns: `TRUE` if @type is a basic type.
 */
_GLIB_EXTERN gboolean g_variant_type_is_basic(const GVariantType *type) G_GNUC_PURE;
/**
 * g_variant_type_is_container:
 * @type: a #GVariantType.
 *
 * Checks whether @type is a container type.
 *
 * Returns: `TRUE` if @type is a container type.
 */
_GLIB_EXTERN gboolean g_variant_type_is_container(const GVariantType *type) G_GNUC_PURE;
/**
 * g_variant_type_is_array:
 * @type: a #GVariantType.
 *
 * Checks whether @type is an array type.
 *
 * Returns: `TRUE` if @type is an array type.
 */
_GLIB_EXTERN gboolean g_variant_type_is_array(const GVariantType *type) G_GNUC_PURE;
/**
 * g_variant_type_is_maybe:
 * @type: a #GVariantType.
 *
 * Checks whether @type is a maybe type.
 *
 * Returns: `TRUE` if @type is a maybe type.
 */
_GLIB_EXTERN gboolean g_variant_type_is_maybe(const GVariantType *type) G_GNUC_PURE;
/**
 * g_variant_type_is_tuple:
 * @type: a #GVariantType.
 *
 * Checks whether @type is a tuple type.
 *
 * Returns: `TRUE` if @type is a tuple type.
 */
_GLIB_EXTERN gboolean g_variant_type_is_tuple(const GVariantType *type) G_GNUC_PURE;
/**
 * g_variant_type_is_dict_entry:
 * @type: a #GVariantType.
 *
 * Checks whether @type is a dictionary entry type.
 *
 * Returns: `TRUE` if @type is a dict entry type.
 */
_GLIB_EXTERN gboolean g_variant_type_is_dict_entry(const GVariantType *type) G_GNUC_PURE;
/**
 * g_variant_type_is_variant:
 * @type: a #GVariantType.
 *
 * Checks whether @type is the variant type.
 *
 * Returns: `TRUE` if @type is a variant type.
 */
_GLIB_EXTERN gboolean g_variant_type_is_variant(const GVariantType *type) G_GNUC_PURE;
/**
 * g_variant_type_is_definite:
 * @type: a #GVariantType.
 *
 * Checks whether @type is a definite (non-indefinite) type.
 *
 * Returns: `TRUE` if @type is definite.
 */
_GLIB_EXTERN gboolean g_variant_type_is_definite(const GVariantType *type) G_GNUC_PURE;
/**
 * g_variant_type_is_subtype_of:
 * @type: a #GVariantType.
 * @supertype: a #GVariantType.
 *
 * Checks whether @type is a subtype of @supertype.
 *
 * Returns: `TRUE` if @type is a subtype of @supertype.
 *
 * Since: 2.24
 */
_GLIB_EXTERN gboolean g_variant_type_is_subtype_of(const GVariantType *type,
						   const GVariantType *supertype) G_GNUC_PURE;
/**
 * g_variant_type_element:
 * @type: a #GVariantType.
 *
 * Returns the element type of an array or maybe type @type.
 *
 * Returns: (transfer none): the element type, or %NULL.
 */
_GLIB_EXTERN const GVariantType *g_variant_type_element(const GVariantType *type) G_GNUC_PURE;
/**
 * g_variant_type_key:
 * @type: a #GVariantType.
 *
 * Returns the key type of a dictionary entry type @type.
 *
 * Returns: (transfer none): the key type, or %NULL.
 */
_GLIB_EXTERN const GVariantType *g_variant_type_key(const GVariantType *type) G_GNUC_PURE;
/**
 * g_variant_type_value:
 * @type: a #GVariantType.
 *
 * Returns the value type of a dictionary entry type @type.
 *
 * Returns: (transfer none): the value type, or %NULL.
 */
_GLIB_EXTERN const GVariantType *g_variant_type_value(const GVariantType *type) G_GNUC_PURE;
/**
 * g_variant_type_first:
 * @type: a #GVariantType.
 *
 * Returns the first member type of a tuple or dict entry type @type.
 *
 * Returns: (transfer none nullable): the first member type, or %NULL.
 */
_GLIB_EXTERN const GVariantType *g_variant_type_first(const GVariantType *type) G_GNUC_PURE;
/**
 * g_variant_type_next:
 * @type: a #GVariantType.
 *
 * Returns the type following @type in a tuple or dict entry.
 *
 * Returns: (transfer none nullable): the next member type, or %NULL.
 */
_GLIB_EXTERN const GVariantType *g_variant_type_next(const GVariantType *type) G_GNUC_PURE;
/**
 * g_variant_type_n_items:
 * @type: a #GVariantType.
 *
 * Returns the number of member types in @type.
 *
 * Returns: the number of member types.
 */
_GLIB_EXTERN gsize g_variant_type_n_items(const GVariantType *type) G_GNUC_PURE;

/**
 * g_variant_ref:
 * @value: a #GVariant.
 *
 * Increments the reference count of @value.
 *
 * Returns: (transfer full): the same #GVariant with an increased reference count.
 *
 * Since: 2.24
 */
_GLIB_EXTERN GVariant *g_variant_ref(GVariant *value);
/**
 * g_variant_ref_sink:
 * @value: a #GVariant.
 *
 * Increments the reference count of @value and sinks any floating reference.
 *
 * Returns: (transfer full): the same #GVariant with a sink reference.
 *
 * Since: 2.24
 */
_GLIB_EXTERN GVariant *g_variant_ref_sink(GVariant *value);
/**
 * g_variant_take_ref:
 * @value: a #GVariant.
 *
 * Takes a reference to @value, sinking a floating reference if present.
 *
 * Returns: (transfer full): the same #GVariant.
 */
_GLIB_EXTERN GVariant *g_variant_take_ref(GVariant *value);
/**
 * g_variant_unref:
 * @value: (nullable): a #GVariant.
 *
 * Decrements the reference count of @value and frees it at zero.
 *
 * Since: 2.24
 */
_GLIB_EXTERN void g_variant_unref(GVariant *value);
/**
 * g_variant_is_floating:
 * @value: a #GVariant.
 *
 * Checks whether @value is floating.
 *
 * Returns: `TRUE` if @value has a floating reference.
 *
 * Since: 2.26
 */
_GLIB_EXTERN gboolean g_variant_is_floating(GVariant *value);
/**
 * g_variant_get_type:
 * @value: a #GVariant.
 *
 * Returns the #GVariantType of @value.
 *
 * Returns: (transfer none): the #GVariantType of @value.
 *
 * Since: 2.24
 */
_GLIB_EXTERN const GVariantType *g_variant_get_type(GVariant *value);
/**
 * g_variant_get_type_string:
 * @value: a #GVariant.
 *
 * Returns the type string of @value.
 *
 * Returns: (transfer none): the type string of @value.
 *
 * Since: 2.24
 */
_GLIB_EXTERN const gchar *g_variant_get_type_string(GVariant *value);
/**
 * g_variant_is_of_type:
 * @value: a #GVariant.
 * @type: the #GVariantType to check for.
 *
 * Checks whether @value has type @type (possibly an indefinite type).
 *
 * Returns: `TRUE` if @value is of type @type.
 *
 * Since: 2.24
 */
_GLIB_EXTERN gboolean g_variant_is_of_type(GVariant *value, const GVariantType *type);
/**
 * g_variant_is_container:
 * @value: a #GVariant.
 *
 * Checks whether @value is a container variant.
 *
 * Returns: `TRUE` if @value is a container.
 *
 * Since: 2.24
 */
_GLIB_EXTERN gboolean g_variant_is_container(GVariant *value);
/**
 * g_variant_classify:
 * @value: a #GVariant.
 *
 * Returns the #GVariantClass of @value.
 *
 * Returns: the #GVariantClass of @value.
 *
 * Since: 2.24
 */
_GLIB_EXTERN GVariantClass g_variant_classify(GVariant *value);

/**
 * g_variant_new_boolean:
 * @value: a #GVariant.
 *
 * Creates a new #GVariant holding a boolean.
 *
 * Returns: (transfer none): a new floating #GVariant.
 *
 * Since: 2.24
 */
_GLIB_EXTERN GVariant *g_variant_new_boolean(gboolean value);
/**
 * g_variant_new_byte:
 * @value: a #GVariant.
 *
 * Creates a new #GVariant holding a byte.
 *
 * Returns: (transfer none): a new floating #GVariant.
 *
 * Since: 2.24
 */
_GLIB_EXTERN GVariant *g_variant_new_byte(guint8 value);
/**
 * g_variant_new_int16:
 * @value: a #GVariant.
 *
 * Creates a new #GVariant holding a signed 16-bit integer.
 *
 * Returns: (transfer none): a new floating #GVariant.
 *
 * Since: 2.24
 */
_GLIB_EXTERN GVariant *g_variant_new_int16(gint16 value);
/**
 * g_variant_new_uint16:
 * @value: a #GVariant.
 *
 * Creates a new #GVariant holding an unsigned 16-bit integer.
 *
 * Returns: (transfer none): a new floating #GVariant.
 *
 * Since: 2.24
 */
_GLIB_EXTERN GVariant *g_variant_new_uint16(guint16 value);
/**
 * g_variant_new_int32:
 * @value: a #GVariant.
 *
 * Creates a new #GVariant holding a signed 32-bit integer.
 *
 * Returns: (transfer none): a new floating #GVariant.
 *
 * Since: 2.24
 */
_GLIB_EXTERN GVariant *g_variant_new_int32(gint32 value);
/**
 * g_variant_new_uint32:
 * @value: a #GVariant.
 *
 * Creates a new #GVariant holding an unsigned 32-bit integer.
 *
 * Returns: (transfer none): a new floating #GVariant.
 *
 * Since: 2.24
 */
_GLIB_EXTERN GVariant *g_variant_new_uint32(guint32 value);
/**
 * g_variant_new_int64:
 * @value: a #GVariant.
 *
 * Creates a new #GVariant holding a signed 64-bit integer.
 *
 * Returns: (transfer none): a new floating #GVariant.
 *
 * Since: 2.24
 */
_GLIB_EXTERN GVariant *g_variant_new_int64(gint64 value);
/**
 * g_variant_new_uint64:
 * @value: a #GVariant.
 *
 * Creates a new #GVariant holding an unsigned 64-bit integer.
 *
 * Returns: (transfer none): a new floating #GVariant.
 *
 * Since: 2.24
 */
_GLIB_EXTERN GVariant *g_variant_new_uint64(guint64 value);
/**
 * g_variant_new_handle:
 * @value: a #GVariant.
 *
 * Creates a new #GVariant holding a handle.
 *
 * Returns: (transfer none): a new floating #GVariant.
 *
 * Since: 2.24
 */
_GLIB_EXTERN GVariant *g_variant_new_handle(gint32 value);
/**
 * g_variant_new_double:
 * @value: a #GVariant.
 *
 * Creates a new #GVariant holding a double.
 *
 * Returns: (transfer none): a new floating #GVariant.
 *
 * Since: 2.24
 */
_GLIB_EXTERN GVariant *g_variant_new_double(gdouble value);
/**
 * g_variant_new_string:
 * @string: a string.
 *
 * Creates a new #GVariant holding a string.
 *
 * Returns: (transfer none): a new floating #GVariant.
 *
 * Since: 2.24
 */
_GLIB_EXTERN GVariant *g_variant_new_string(const gchar *string);
/**
 * g_variant_new_take_string:
 * @string: a string.
 *
 * Creates a new #GVariant holding a string, taking ownership of @string.
 *
 * Returns: (transfer none): a new floating #GVariant.
 *
 * Since: 2.38
 */
_GLIB_EXTERN GVariant *g_variant_new_take_string(gchar *string);
/**
 * g_variant_new_printf:
 * @format_string: a printf-style format string.
 * @...: additional arguments according to @format_string.
 *
 * Creates a new #GVariant holding a string formatted from @format_string.
 *
 * Returns: (transfer none): a new floating #GVariant.
 *
 * Since: 2.38
 */
_GLIB_EXTERN GVariant *g_variant_new_printf(const gchar *format_string, ...)
	G_GNUC_PRINTF(1, 2);
/**
 * g_variant_new_object_path:
 * @object_path: a string.
 *
 * Creates a new #GVariant holding an object path.
 *
 * Returns: (transfer none): a new floating #GVariant.
 *
 * Since: 2.24
 */
_GLIB_EXTERN GVariant *g_variant_new_object_path(const gchar *object_path);
/**
 * g_variant_new_signature:
 * @signature: a string.
 *
 * Creates a new #GVariant holding a type signature.
 *
 * Returns: (transfer none): a new floating #GVariant.
 *
 * Since: 2.24
 */
_GLIB_EXTERN GVariant *g_variant_new_signature(const gchar *signature);
/**
 * g_variant_new_variant:
 * @value: a #GVariant.
 *
 * Creates a new #GVariant holding a variant.
 *
 * Returns: (transfer none): a new floating #GVariant.
 *
 * Since: 2.24
 */
_GLIB_EXTERN GVariant *g_variant_new_variant(GVariant *value);
/**
 * g_variant_new_strv:
 * @strv: (array length=length): a %NULL-terminated string array.
 * @length: the length of @strv, or -1 for %NULL-terminated.
 *
 * Creates a new #GVariant holding a string array.
 *
 * Returns: (transfer none): a new floating #GVariant.
 *
 * Since: 2.24
 */
_GLIB_EXTERN GVariant *g_variant_new_strv(const gchar *const *strv, gssize length);
/**
 * g_variant_new_objv:
 * @strv: (array length=length): a %NULL-terminated object path array.
 * @length: the length of @strv, or -1 for %NULL-terminated.
 *
 * Creates a new #GVariant holding an object path array.
 *
 * Returns: (transfer none): a new floating #GVariant.
 *
 * Since: 2.30
 */
_GLIB_EXTERN GVariant *g_variant_new_objv(const gchar *const *strv, gssize length);
/**
 * g_variant_new_bytestring:
 * @string: a string.
 *
 * Creates a new #GVariant holding a bytestring.
 *
 * Returns: (transfer none): a new floating #GVariant.
 *
 * Since: 2.26
 */
_GLIB_EXTERN GVariant *g_variant_new_bytestring(const gchar *string);
/**
 * g_variant_new_bytestring_array:
 * @strv: (array length=length): a %NULL-terminated bytestring array.
 * @length: the length of @strv, or -1 for %NULL-terminated.
 *
 * Creates a new #GVariant holding a bytestring array.
 *
 * Returns: (transfer none): a new floating #GVariant.
 *
 * Since: 2.26
 */
_GLIB_EXTERN GVariant *g_variant_new_bytestring_array(const gchar *const *strv,
						      gssize length);
/**
 * g_variant_new_fixed_array:
 * @element_type: the #GVariantType of the array elements.
 * @elements: (nullable): a pointer to the element array.
 * @n_elements: the number of elements.
 * @element_size: the size of each element in bytes.
 *
 * Creates a new #GVariant holding a fixed-size array.
 *
 * Returns: (transfer none): a new floating #GVariant.
 *
 * Since: 2.32
 */
_GLIB_EXTERN GVariant *g_variant_new_fixed_array(const GVariantType *element_type,
						 gconstpointer elements, gsize n_elements,
						 gsize element_size);

/**
 * g_variant_get_boolean:
 * @value: a #GVariant.
 *
 * Returns the boolean value stored in @value.
 *
 * Returns: the stored boolean value.
 *
 * Since: 2.24
 */
_GLIB_EXTERN gboolean g_variant_get_boolean(GVariant *value);
/**
 * g_variant_get_byte:
 * @value: a #GVariant.
 *
 * Returns the byte value stored in @value.
 *
 * Returns: the stored byte value.
 *
 * Since: 2.24
 */
_GLIB_EXTERN guint8 g_variant_get_byte(GVariant *value);
/**
 * g_variant_get_int16:
 * @value: a #GVariant.
 *
 * Returns the signed 16-bit integer stored in @value.
 *
 * Returns: the stored signed 16-bit integer.
 *
 * Since: 2.24
 */
_GLIB_EXTERN gint16 g_variant_get_int16(GVariant *value);
/**
 * g_variant_get_uint16:
 * @value: a #GVariant.
 *
 * Returns the unsigned 16-bit integer stored in @value.
 *
 * Returns: the stored unsigned 16-bit integer.
 *
 * Since: 2.24
 */
_GLIB_EXTERN guint16 g_variant_get_uint16(GVariant *value);
/**
 * g_variant_get_int32:
 * @value: a #GVariant.
 *
 * Returns the signed 32-bit integer stored in @value.
 *
 * Returns: the stored signed 32-bit integer.
 *
 * Since: 2.24
 */
_GLIB_EXTERN gint32 g_variant_get_int32(GVariant *value);
/**
 * g_variant_get_uint32:
 * @value: a #GVariant.
 *
 * Returns the unsigned 32-bit integer stored in @value.
 *
 * Returns: the stored unsigned 32-bit integer.
 *
 * Since: 2.24
 */
_GLIB_EXTERN guint32 g_variant_get_uint32(GVariant *value);
/**
 * g_variant_get_int64:
 * @value: a #GVariant.
 *
 * Returns the signed 64-bit integer stored in @value.
 *
 * Returns: the stored signed 64-bit integer.
 *
 * Since: 2.24
 */
_GLIB_EXTERN gint64 g_variant_get_int64(GVariant *value);
/**
 * g_variant_get_uint64:
 * @value: a #GVariant.
 *
 * Returns the unsigned 64-bit integer stored in @value.
 *
 * Returns: the stored unsigned 64-bit integer.
 *
 * Since: 2.24
 */
_GLIB_EXTERN guint64 g_variant_get_uint64(GVariant *value);
/**
 * g_variant_get_handle:
 * @value: a #GVariant.
 *
 * Returns the handle value stored in @value.
 *
 * Returns: the stored handle.
 *
 * Since: 2.24
 */
_GLIB_EXTERN gint32 g_variant_get_handle(GVariant *value);
/**
 * g_variant_get_double:
 * @value: a #GVariant.
 *
 * Returns the double value stored in @value.
 *
 * Returns: the stored double value.
 *
 * Since: 2.24
 */
_GLIB_EXTERN gdouble g_variant_get_double(GVariant *value);
/**
 * g_variant_get_variant:
 * @value: a #GVariant.
 *
 * Returns the inner variant value stored in @value.
 *
 * Returns: (transfer full): a newly referenced #GVariant containing the inner value.
 *
 * Since: 2.24
 */
_GLIB_EXTERN GVariant *g_variant_get_variant(GVariant *value);
/**
 * g_variant_get_string:
 * @value: a #GVariant.
 * @length: (out) (optional) (nullable): return location for the string length, or %NULL.
 *
 * Returns the string stored in @value.
 *
 * Returns: (transfer none): the stored string.
 *
 * Since: 2.24
 */
_GLIB_EXTERN const gchar *g_variant_get_string(GVariant *value, gsize *length);
/**
 * g_variant_dup_string:
 * @value: a #GVariant.
 * @length: (out) (optional) (nullable): return location for the string length, or %NULL.
 *
 * Returns a newly allocated copy of the string in @value.
 *
 * Returns: (transfer full): a newly allocated string.
 *
 * Since: 2.24
 */
_GLIB_EXTERN gchar *g_variant_dup_string(GVariant *value, gsize *length);
/**
 * g_variant_get_strv:
 * @value: a #GVariant.
 * @length: (out) (optional) (nullable): return location for the string array length, or %NULL.
 *
 * Returns the string array stored in @value.
 *
 * Returns: (transfer container): the stored string array.
 *
 * Since: 2.24
 */
_GLIB_EXTERN const gchar **g_variant_get_strv(GVariant *value, gsize *length);
/**
 * g_variant_dup_strv:
 * @value: a #GVariant.
 * @length: (out) (optional) (nullable): return location for the string array length, or %NULL.
 *
 * Returns a newly allocated copy of the string array stored in @value.
 *
 * Returns: (transfer full): a newly allocated string array.
 *
 * Since: 2.24
 */
_GLIB_EXTERN gchar **g_variant_dup_strv(GVariant *value, gsize *length);
/**
 * g_variant_get_objv:
 * @value: a #GVariant.
 * @length: (out) (optional) (nullable): return location for the array length, or %NULL.
 *
 * Returns the object path array stored in @value.
 *
 * Returns: (transfer container): the stored object path array.
 *
 * Since: 2.30
 */
_GLIB_EXTERN const gchar **g_variant_get_objv(GVariant *value, gsize *length);
/**
 * g_variant_dup_objv:
 * @value: a #GVariant.
 * @length: (out) (optional) (nullable): return location for the array length, or %NULL.
 *
 * Returns a newly allocated copy of the object path array stored in @value.
 *
 * Returns: (transfer full): a newly allocated object path array.
 *
 * Since: 2.30
 */
_GLIB_EXTERN gchar **g_variant_dup_objv(GVariant *value, gsize *length);
/**
 * g_variant_get_bytestring:
 * @value: a #GVariant.
 *
 * Returns the bytestring stored in @value.
 *
 * Returns: (transfer none): the stored bytestring.
 *
 * Since: 2.26
 */
_GLIB_EXTERN const gchar *g_variant_get_bytestring(GVariant *value);
/**
 * g_variant_dup_bytestring:
 * @value: a #GVariant.
 * @length: (out) (optional) (nullable): return location for the bytestring length, or %NULL.
 *
 * Returns a newly allocated copy of the bytestring in @value.
 *
 * Returns: (transfer full): a newly allocated bytestring.
 *
 * Since: 2.26
 */
_GLIB_EXTERN gchar *g_variant_dup_bytestring(GVariant *value, gsize *length);
/**
 * g_variant_get_bytestring_array:
 * @value: a #GVariant.
 * @length: (out) (optional) (nullable): return location for the array length, or %NULL.
 *
 * Returns the bytestring array stored in @value.
 *
 * Returns: (transfer container): the stored bytestring array.
 *
 * Since: 2.26
 */
_GLIB_EXTERN const gchar **g_variant_get_bytestring_array(GVariant *value, gsize *length);
/**
 * g_variant_dup_bytestring_array:
 * @value: a #GVariant.
 * @length: (out) (optional) (nullable): return location for the array length, or %NULL.
 *
 * Returns a newly allocated copy of the bytestring array stored in @value.
 *
 * Returns: (transfer full): a newly allocated bytestring array.
 *
 * Since: 2.26
 */
_GLIB_EXTERN gchar **g_variant_dup_bytestring_array(GVariant *value, gsize *length);
/**
 * g_variant_get_fixed_array:
 * @value: a #GVariant.
 * @n_elements: (out) (optional) (nullable): return location for the number of elements, or %NULL.
 * @element_size: the size of each element in bytes.
 *
 * Returns the fixed-size array elements stored in @value.
 *
 * Returns: (transfer none): a pointer to the array elements.
 *
 * Since: 2.24
 */
_GLIB_EXTERN gconstpointer g_variant_get_fixed_array(GVariant *value, gsize *n_elements,
						     gsize element_size);
/**
 * g_variant_new_maybe:
 * @child_type: (nullable): the element type, or %NULL.
 * @child: (nullable): the child value, or %NULL.
 *
 * Creates a new maybe variant.
 *
 * Returns: (transfer none): a new floating #GVariant.
 *
 * Since: 2.24
 */
_GLIB_EXTERN GVariant *g_variant_new_maybe(const GVariantType *child_type, GVariant *child);
/**
 * g_variant_new_array:
 * @child_type: (nullable): the element type, or %NULL.
 * @children: (nullable) (array length=n_children): an array of children.
 * @n_children: the number of children.
 *
 * Creates a new array variant, sinking child references.
 *
 * Returns: (transfer none): a new floating #GVariant.
 *
 * Since: 2.24
 */
_GLIB_EXTERN GVariant *g_variant_new_array(const GVariantType *child_type,
					   GVariant *const *children, gsize n_children);
/**
 * g_variant_new_tuple:
 * @children: (array length=n_children): an array of children.
 * @n_children: the number of children.
 *
 * Creates a new tuple variant, sinking child references.
 *
 * Returns: (transfer none): a new floating #GVariant.
 *
 * Since: 2.24
 */
_GLIB_EXTERN GVariant *g_variant_new_tuple(GVariant *const *children, gsize n_children);
/**
 * g_variant_new_dict_entry:
 * @key: the key.
 * @value: the value.
 *
 * Creates a new dictionary entry variant, sinking both references.
 *
 * Returns: (transfer none): a new floating #GVariant.
 *
 * Since: 2.24
 */
_GLIB_EXTERN GVariant *g_variant_new_dict_entry(GVariant *key, GVariant *value);
/**
 * g_variant_get_maybe:
 * @value: a #GVariant.
 *
 * Returns the child of a maybe variant, or %NULL if Nothing.
 *
 * Returns: (transfer full nullable): a new reference to the child, or %NULL.
 *
 * Since: 2.24
 */
_GLIB_EXTERN GVariant *g_variant_get_maybe(GVariant *value);
/**
 * g_variant_n_children:
 * @value: a #GVariant.
 *
 * Returns the number of child values in container @value.
 *
 * Returns: the number of child values.
 *
 * Since: 2.24
 */
_GLIB_EXTERN gsize g_variant_n_children(GVariant *value);
/**
 * g_variant_get_child_value:
 * @value: a #GVariant.
 * @index_: the index.
 *
 * Returns a reference to the child at @index_ in @value.
 *
 * Returns: (transfer full): a newly referenced #GVariant for the child.
 *
 * Since: 2.24
 */
_GLIB_EXTERN GVariant *g_variant_get_child_value(GVariant *value, gsize index_);
/**
 * g_variant_get_child:
 * @value: a #GVariant.
 * @index_: the index.
 * @format_string: a #GVariant format string.
 * @...: additional arguments according to @format_string.
 *
 * Deconstructs the child at @index_ using @format_string.
 *
 * Since: 2.24
 */
_GLIB_EXTERN void g_variant_get_child(GVariant *value, gsize index_,
				      const gchar *format_string, ...);
/**
 * g_variant_lookup:
 * @dictionary: a dictionary #GVariant.
 * @key: a key.
 * @format_string: a #GVariant format string.
 * @...: additional arguments according to @format_string.
 *
 * Looks up @key in @dictionary and unpacks its value using @format_string.
 *
 * Returns: `TRUE` if @key was found and unpacked.
 *
 * Since: 2.28
 */
_GLIB_EXTERN gboolean g_variant_lookup(GVariant *dictionary, const gchar *key,
				       const gchar *format_string, ...);
/**
 * g_variant_lookup_value:
 * @dictionary: a dictionary #GVariant.
 * @key: a key.
 * @expected_type: (nullable): a #GVariantType.
 *
 * Looks up @key in @dictionary and returns a reference to its value.
 *
 * Returns: (transfer full nullable): a newly referenced #GVariant, or %NULL.
 *
 * Since: 2.28
 */
_GLIB_EXTERN GVariant *g_variant_lookup_value(GVariant *dictionary, const gchar *key,
					      const GVariantType *expected_type);
/**
 * g_variant_hash:
 * @value: a #GVariant.
 *
 * Computes a hash value for @value.
 *
 * Returns: the hash value.
 *
 * Since: 2.24
 */
_GLIB_EXTERN guint g_variant_hash(gconstpointer value);
/**
 * g_variant_equal:
 * @one: the one.
 * @two: the two.
 *
 * Checks whether @one and @two are equal.
 *
 * Returns: `TRUE` if the two variants are equal.
 *
 * Since: 2.24
 */
_GLIB_EXTERN gboolean g_variant_equal(gconstpointer one, gconstpointer two);
/**
 * g_variant_compare:
 * @one: the one.
 * @two: the two.
 *
 * Compares @one and @two.
 *
 * Returns: a negative, zero or positive comparison result.
 *
 * Since: 2.26
 */
_GLIB_EXTERN gint g_variant_compare(gconstpointer one, gconstpointer two);
/**
 * g_variant_print:
 * @value: a #GVariant.
 * @type_annotate: whether to annotate the output with type information.
 *
 * Returns a newly allocated human-readable representation of @value.
 *
 * Returns: (transfer full): a newly allocated human-readable string.
 *
 * Since: 2.24
 */
_GLIB_EXTERN gchar *g_variant_print(GVariant *value, gboolean type_annotate) G_GNUC_MALLOC;
/**
 * g_variant_print_string:
 * @value: a #GVariant.
 * @string: (nullable): a #GString to append to, or %NULL.
 * @type_annotate: whether to annotate the output with type information.
 *
 * Appends a human-readable representation of @value to @string.
 *
 * Returns: (transfer none): @string.
 *
 * Since: 2.24
 */
_GLIB_EXTERN GString *g_variant_print_string(GVariant *value, GString *string,
					     gboolean type_annotate);
/**
 * g_variant_parse:
 * @type: (nullable): the expected #GVariantType, or %NULL.
 * @text: the input text.
 * @limit: (nullable): pointer to the end of the text to parse, or %NULL.
 * @endptr: (nullable): return location for the end of the parsed text, or %NULL.
 * @error: (out) (nullable): return location for a #GError, or %NULL.
 *
 * Parses @text as a #GVariant of the given @type.
 *
 * Returns: (transfer full): a newly allocated #GVariant, or %NULL on error.
 *
 * Since: 2.24
 */
_GLIB_EXTERN GVariant *g_variant_parse(const GVariantType *type, const gchar *text,
				       const gchar *limit, const gchar **endptr,
				       GError **error);
/**
 * g_variant_new_parsed:
 * @format: a GVariant text format string with optional %-placeholders.
 * @...: additional arguments according to @format.
 *
 * Parses a GVariant from a text format string and arguments.
 *
 * Returns: (transfer none): a new floating #GVariant.
 *
 * Since: 2.24
 */
_GLIB_EXTERN GVariant *g_variant_new_parsed(const gchar *format, ...);
/**
 * g_variant_new_parsed_va:
 * @format: a GVariant text format string with optional %-placeholders.
 * @app: a #va_list pointer.
 *
 * Parses a GVariant from a text format string and varargs.
 *
 * Returns: (transfer none): a new floating #GVariant.
 *
 * Since: 2.40
 */
_GLIB_EXTERN GVariant *g_variant_new_parsed_va(const gchar *format, va_list *app);
/**
 * g_variant_is_object_path:
 * @string: a string.
 *
 * Checks whether @string is a valid D-Bus object path.
 *
 * Returns: `TRUE` if @string is a valid object path.
 *
 * Since: 2.24
 */
_GLIB_EXTERN gboolean g_variant_is_object_path(const gchar *string);
/**
 * g_variant_is_signature:
 * @string: a string.
 *
 * Checks whether @string is a valid D-Bus type signature.
 *
 * Returns: `TRUE` if @string is a valid signature.
 *
 * Since: 2.24
 */
_GLIB_EXTERN gboolean g_variant_is_signature(const gchar *string);
/**
 * g_variant_get_normal_form:
 * @value: a #GVariant.
 *
 * Returns a reference to a normalized copy of @value.
 *
 * Returns: (transfer full): a normalized #GVariant.
 *
 * Since: 2.24
 */
_GLIB_EXTERN GVariant *g_variant_get_normal_form(GVariant *value);
/**
 * g_variant_is_normal_form:
 * @value: a #GVariant.
 *
 * Checks whether @value is in normal form.
 *
 * Returns: `TRUE` if @value is in normal form.
 *
 * Since: 2.24
 */
_GLIB_EXTERN gboolean g_variant_is_normal_form(GVariant *value);
/**
 * g_variant_byteswap:
 * @value: a #GVariant.
 *
 * Returns a new variant with numeric values byte-swapped.
 *
 * Returns: (transfer full): a newly referenced byte-swapped #GVariant.
 *
 * Since: 2.24
 */
_GLIB_EXTERN GVariant *g_variant_byteswap(GVariant *value);
/**
 * g_variant_get_size:
 * @value: a #GVariant.
 *
 * Returns the size in bytes of the serialized form of @value.
 *
 * Returns: the serialized size.
 *
 * Since: 2.24
 */
_GLIB_EXTERN gsize g_variant_get_size(GVariant *value);
/**
 * g_variant_get_data:
 * @value: a #GVariant.
 *
 * Returns a pointer to the serialized form of @value.
 *
 * Returns: (transfer none): a pointer to serialized data.
 *
 * Since: 2.24
 */
_GLIB_EXTERN gconstpointer g_variant_get_data(GVariant *value) G_GNUC_PURE;
/**
 * g_variant_get_data_as_bytes:
 * @value: a #GVariant.
 *
 * Returns the serialized form of @value as #GBytes.
 *
 * Returns: (transfer full): a newly allocated #GBytes.
 *
 * Since: 2.36
 */
_GLIB_EXTERN GBytes *g_variant_get_data_as_bytes(GVariant *value);
/**
 * g_variant_store:
 * @value: a #GVariant.
 * @data: (out): a buffer of at least g_variant_get_size() bytes.
 *
 * Stores the serialized form of @value into @data.
 *
 * Since: 2.24
 */
_GLIB_EXTERN void g_variant_store(GVariant *value, gpointer data);
/**
 * g_variant_new_from_bytes:
 * @type: the definite #GVariantType.
 * @bytes: a #GBytes containing serialized data.
 * @trusted: whether the data is known to be in normal form.
 *
 * Creates a variant from serialized data in @bytes.
 *
 * Returns: (transfer full): a newly referenced #GVariant, or %NULL.
 *
 * Since: 2.36
 */
_GLIB_EXTERN GVariant *g_variant_new_from_bytes(const GVariantType *type, GBytes *bytes,
						gboolean trusted);
/**
 * g_variant_new_from_data:
 * @type: the definite #GVariantType.
 * @data: (array length=size): serialized data.
 * @size: the size of @data.
 * @trusted: whether the data is known to be in normal form.
 * @notify: (nullable): a destroy notify called when the variant is freed.
 * @user_data: (nullable): user data for @notify.
 *
 * Creates a variant from serialized data at @data.
 *
 * Returns: (transfer full): a newly referenced #GVariant, or %NULL.
 *
 * Since: 2.24
 */
_GLIB_EXTERN GVariant *g_variant_new_from_data(const GVariantType *type, gconstpointer data,
					       gsize size, gboolean trusted,
					       GDestroyNotify notify, gpointer user_data);
/**
 * g_variant_new:
 * @format_string: a #GVariant format string.
 * @...: arguments according to @format_string.
 *
 * Creates a variant from @format_string and arguments.
 *
 * Returns: (transfer none): a new floating #GVariant.
 *
 * Since: 2.24
 */
_GLIB_EXTERN GVariant *g_variant_new(const gchar *format_string, ...);
/**
 * g_variant_new_va:
 * @format_string: a #GVariant format string.
 * @endptr: (nullable) (out): return location for the end of the format string.
 * @app: a #va_list pointer.
 *
 * Creates a variant from a format string and varargs.
 *
 * Returns: (transfer none): a new floating #GVariant.
 *
 * Since: 2.24
 */
_GLIB_EXTERN GVariant *g_variant_new_va(const gchar *format_string, const gchar **endptr,
					va_list *app);
/**
 * g_variant_get:
 * @value: a #GVariant.
 * @format_string: a #GVariant format string.
 * @...: arguments according to @format_string.
 *
 * Deconstructs @value according to @format_string.
 *
 * Since: 2.24
 */
_GLIB_EXTERN void g_variant_get(GVariant *value, const gchar *format_string, ...);
/**
 * g_variant_get_va:
 * @value: a #GVariant.
 * @format_string: a #GVariant format string.
 * @endptr: (nullable) (out): return location for the end of the format string.
 * @app: a #va_list pointer.
 *
 * Deconstructs @value according to a format string and varargs.
 *
 * Since: 2.24
 */
_GLIB_EXTERN void g_variant_get_va(GVariant *value, const gchar *format_string,
				   const gchar **endptr, va_list *app);
/**
 * g_variant_check_format_string:
 * @value: a #GVariant.
 * @format_string: a format string.
 * @copy_only: whether to only check for a valid copying format.
 *
 * Checks whether @format_string can be used with @value.
 *
 * Returns: `TRUE` if the format string matches.
 *
 * Since: 2.34
 */
_GLIB_EXTERN gboolean g_variant_check_format_string(GVariant *value,
						    const gchar *format_string,
						    gboolean copy_only);
/**
 * g_variant_parse_error_print_context:
 * @error: a #GError from g_variant_parse().
 * @source_str: the source string that failed to parse.
 *
 * Pretty-prints a parse error with source context.
 *
 * Returns: (transfer full): a newly allocated error string.
 *
 * Since: 2.40
 */
_GLIB_EXTERN gchar *g_variant_parse_error_print_context(GError *error,
							const gchar *source_str);

/**
 * g_variant_iter_new:
 * @value: a container #GVariant.
 *
 * Creates a heap-allocated iterator over @value.
 *
 * Returns: (transfer full): a new #GVariantIter.
 *
 * Since: 2.24
 */
_GLIB_EXTERN GVariantIter *g_variant_iter_new(GVariant *value);
/**
 * g_variant_iter_init:
 * @iter: a stack-allocated #GVariantIter.
 * @value: a container #GVariant.
 *
 * Initializes @iter for iterating @value.
 *
 * Returns: the number of children in @value.
 *
 * Since: 2.24
 */
_GLIB_EXTERN gsize g_variant_iter_init(GVariantIter *iter, GVariant *value);
/**
 * g_variant_iter_copy:
 * @iter: a #GVariantIter.
 *
 * Copies the iterator at its current position.
 *
 * Returns: (transfer full): a new #GVariantIter.
 *
 * Since: 2.24
 */
_GLIB_EXTERN GVariantIter *g_variant_iter_copy(GVariantIter *iter);
/**
 * g_variant_iter_n_children:
 * @iter: a #GVariantIter.
 *
 * Returns the number of remaining items in @iter.
 *
 * Returns: the number of remaining items.
 *
 * Since: 2.24
 */
_GLIB_EXTERN gsize g_variant_iter_n_children(GVariantIter *iter);
/**
 * g_variant_iter_free:
 * @iter: (nullable): a heap-allocated #GVariantIter.
 *
 * Frees @iter.
 *
 * Since: 2.24
 */
_GLIB_EXTERN void g_variant_iter_free(GVariantIter *iter);
/**
 * g_variant_iter_next_value:
 * @iter: a #GVariantIter.
 *
 * Returns the next child value.
 *
 * Returns: (transfer full nullable): the next child, or %NULL.
 *
 * Since: 2.24
 */
_GLIB_EXTERN GVariant *g_variant_iter_next_value(GVariantIter *iter);
/**
 * g_variant_iter_next:
 * @iter: a #GVariantIter.
 * @format_string: a #GVariant format string.
 * @...: arguments according to @format_string.
 *
 * Gets the next child and deconstructs it.
 *
 * Returns: `TRUE` if a child was returned.
 *
 * Since: 2.24
 */
_GLIB_EXTERN gboolean g_variant_iter_next(GVariantIter *iter, const gchar *format_string,
					  ...);
/**
 * g_variant_iter_loop:
 * @iter: a #GVariantIter.
 * @format_string: a #GVariant format string.
 * @...: arguments according to @format_string.
 *
 * Gets the next child and deconstructs it, reusing strings where possible.
 *
 * Returns: `TRUE` if a child was returned.
 *
 * Since: 2.24
 */
_GLIB_EXTERN gboolean g_variant_iter_loop(GVariantIter *iter, const gchar *format_string,
					  ...);

/**
 * g_variant_builder_new:
 * @type: a definite container #GVariantType.
 *
 * Creates a heap-allocated builder.
 *
 * Returns: (transfer full): a new #GVariantBuilder.
 *
 * Since: 2.24
 */
_GLIB_EXTERN GVariantBuilder *g_variant_builder_new(const GVariantType *type);
/**
 * g_variant_builder_unref:
 * @builder: (nullable): a #GVariantBuilder.
 *
 * Decrements the reference count of a heap-allocated builder.
 *
 * Since: 2.24
 */
_GLIB_EXTERN void g_variant_builder_unref(GVariantBuilder *builder);
/**
 * g_variant_builder_ref:
 * @builder: a #GVariantBuilder.
 *
 * Increments the reference count of a heap-allocated builder.
 *
 * Returns: (transfer full): @builder.
 *
 * Since: 2.24
 */
_GLIB_EXTERN GVariantBuilder *g_variant_builder_ref(GVariantBuilder *builder);
/**
 * g_variant_builder_init:
 * @builder: a #GVariantBuilder.
 * @type: a definite container #GVariantType.
 *
 * Initializes @builder for building values of @type.
 *
 * Since: 2.24
 */
_GLIB_EXTERN void g_variant_builder_init(GVariantBuilder *builder, const GVariantType *type);
/**
 * g_variant_builder_init_static:
 * @builder: a #GVariantBuilder.
 * @type: a static definite container #GVariantType.
 *
 * Initializes @builder like g_variant_builder_init(), allowing @type to be
 * a static type without copying.
 *
 * Since: 2.84
 */
_GLIB_EXTERN void g_variant_builder_init_static(GVariantBuilder *builder,
						const GVariantType *type);
/**
 * g_variant_builder_clear:
 * @builder: a #GVariantBuilder.
 *
 * Clears a builder and frees resources associated with it.
 *
 * Since: 2.24
 */
_GLIB_EXTERN void g_variant_builder_clear(GVariantBuilder *builder);
/**
 * g_variant_builder_end:
 * @builder: a #GVariantBuilder.
 *
 * Ends the builder and returns the constructed value.
 *
 * Returns: (transfer none): a new floating #GVariant.
 *
 * Since: 2.24
 */
_GLIB_EXTERN GVariant *g_variant_builder_end(GVariantBuilder *builder);
/**
 * g_variant_builder_open:
 * @builder: a #GVariantBuilder.
 * @type: the type of the child container to open.
 *
 * Opens a nested container in @builder.
 *
 * Since: 2.24
 */
_GLIB_EXTERN void g_variant_builder_open(GVariantBuilder *builder,
					 const GVariantType *type);
/**
 * g_variant_builder_close:
 * @builder: a #GVariantBuilder.
 *
 * Closes the most recently opened nested container.
 *
 * Since: 2.24
 */
_GLIB_EXTERN void g_variant_builder_close(GVariantBuilder *builder);
/**
 * g_variant_builder_add_value:
 * @builder: a #GVariantBuilder.
 * @value: a #GVariant.
 *
 * Adds @value to @builder, sinking its floating reference.
 *
 * Since: 2.24
 */
_GLIB_EXTERN void g_variant_builder_add_value(GVariantBuilder *builder, GVariant *value);
/**
 * g_variant_builder_add:
 * @builder: a #GVariantBuilder.
 * @format_string: a #GVariant format string.
 * @...: arguments according to @format_string.
 *
 * Builds and adds a value using a format string.
 *
 * Since: 2.24
 */
_GLIB_EXTERN void g_variant_builder_add(GVariantBuilder *builder,
					const gchar *format_string, ...);
/**
 * g_variant_builder_add_parsed:
 * @builder: a #GVariantBuilder.
 * @format: a GVariant text format string.
 * @...: arguments according to @format.
 *
 * Builds and adds a value parsed from text.
 *
 * Since: 2.24
 */
_GLIB_EXTERN void g_variant_builder_add_parsed(GVariantBuilder *builder,
					       const gchar *format, ...);

/**
 * g_variant_dict_new:
 * @from_asv: (nullable): a dictionary #GVariant, or %NULL.
 *
 * Creates a new #GVariantDict, optionally initialized from @from_asv.
 *
 * Returns: (transfer full): a newly allocated #GVariantDict.
 *
 * Since: 2.40
 */
_GLIB_EXTERN GVariantDict *g_variant_dict_new(GVariant *from_asv);
/**
 * g_variant_dict_init:
 * @dict: a #GVariantDict.
 * @from_asv: (nullable): a dictionary #GVariant, or %NULL.
 *
 * Initializes @dict, optionally from @from_asv.
 *
 * Since: 2.40
 */
_GLIB_EXTERN void g_variant_dict_init(GVariantDict *dict, GVariant *from_asv);
/**
 * g_variant_dict_lookup:
 * @dict: a #GVariantDict.
 * @key: a key.
 * @format_string: a #GVariant format string.
 * @...: arguments according to @format_string.
 *
 * Looks up @key in @dict and unpacks its value using @format_string.
 *
 * Returns: `TRUE` if @key was found and unpacked.
 *
 * Since: 2.40
 */
_GLIB_EXTERN gboolean g_variant_dict_lookup(GVariantDict *dict, const gchar *key,
					    const gchar *format_string, ...);
/**
 * g_variant_dict_lookup_value:
 * @dict: a #GVariantDict.
 * @key: a key.
 * @expected_type: (nullable): a #GVariantType.
 *
 * Looks up @key in @dict and returns its value.
 *
 * Returns: (transfer full nullable): a newly referenced #GVariant, or %NULL.
 *
 * Since: 2.40
 */
_GLIB_EXTERN GVariant *g_variant_dict_lookup_value(GVariantDict *dict, const gchar *key,
						   const GVariantType *expected_type);
/**
 * g_variant_dict_contains:
 * @dict: a #GVariantDict.
 * @key: a key.
 *
 * Checks whether @dict contains @key.
 *
 * Returns: `TRUE` if @dict contains @key.
 *
 * Since: 2.40
 */
_GLIB_EXTERN gboolean g_variant_dict_contains(GVariantDict *dict, const gchar *key);
/**
 * g_variant_dict_insert:
 * @dict: a #GVariantDict.
 * @key: a key.
 * @format_string: a #GVariant format string.
 * @...: arguments according to @format_string.
 *
 * Inserts @key with a value built from @format_string into @dict.
 *
 * Since: 2.40
 */
_GLIB_EXTERN void g_variant_dict_insert(GVariantDict *dict, const gchar *key,
					const gchar *format_string, ...);
/**
 * g_variant_dict_insert_value:
 * @dict: a #GVariantDict.
 * @key: a key.
 * @value: a value.
 *
 * Inserts @key with @value into @dict, sinking @value.
 *
 * Since: 2.40
 */
_GLIB_EXTERN void g_variant_dict_insert_value(GVariantDict *dict, const gchar *key,
					      GVariant *value);
/**
 * g_variant_dict_remove:
 * @dict: a #GVariantDict.
 * @key: a key.
 *
 * Removes @key from @dict.
 *
 * Returns: `TRUE` if @key was removed.
 *
 * Since: 2.40
 */
_GLIB_EXTERN gboolean g_variant_dict_remove(GVariantDict *dict, const gchar *key);
/**
 * g_variant_dict_clear:
 * @dict: a #GVariantDict.
 *
 * Removes all entries from @dict.
 *
 * Since: 2.40
 */
_GLIB_EXTERN void g_variant_dict_clear(GVariantDict *dict);
/**
 * g_variant_dict_end:
 * @dict: a #GVariantDict.
 *
 * Ends a dictionary build, clears @dict and returns its a{sv} value.
 *
 * Returns: (transfer none): a new floating a{sv} #GVariant.
 *
 * Since: 2.40
 */
_GLIB_EXTERN GVariant *g_variant_dict_end(GVariantDict *dict);
/**
 * g_variant_dict_ref:
 * @dict: a #GVariantDict.
 *
 * Increments the reference count of @dict.
 *
 * Returns: (transfer full): @dict.
 *
 * Since: 2.40
 */
_GLIB_EXTERN GVariantDict *g_variant_dict_ref(GVariantDict *dict);
/**
 * g_variant_dict_unref:
 * @dict: (nullable): a #GVariantDict.
 *
 * Decrements the reference count of @dict and frees it at zero.
 *
 * Since: 2.40
 */
_GLIB_EXTERN void g_variant_dict_unref(GVariantDict *dict);

/**
 * G_VARIANT_PARSE_ERROR:
 *
 * Error domain quark for GVariant text parsing errors.
 */
#define G_VARIANT_PARSE_ERROR (g_variant_parse_error_quark())
/**
 * GVariantParseError:
 * @G_VARIANT_PARSE_ERROR_FAILED: A generic parse error occurred.
 * @G_VARIANT_PARSE_ERROR_BASIC_TYPE_EXPECTED: A basic type was expected.
 * @G_VARIANT_PARSE_ERROR_CANNOT_INFER_TYPE: The type could not be inferred.
 * @G_VARIANT_PARSE_ERROR_DEFINITE_TYPE_EXPECTED: A definite type was expected.
 * @G_VARIANT_PARSE_ERROR_INPUT_NOT_AT_END: Trailing input remained after parsing.
 * @G_VARIANT_PARSE_ERROR_INVALID_CHARACTER: An invalid character was encountered.
 * @G_VARIANT_PARSE_ERROR_INVALID_FORMAT_STRING: The format string was invalid.
 * @G_VARIANT_PARSE_ERROR_INVALID_OBJECT_PATH: The object path was invalid.
 * @G_VARIANT_PARSE_ERROR_INVALID_SIGNATURE: The signature was invalid.
 * @G_VARIANT_PARSE_ERROR_INVALID_TYPE_STRING: The type string was invalid.
 * @G_VARIANT_PARSE_ERROR_NO_COMMON_TYPE: No common type could be determined.
 * @G_VARIANT_PARSE_ERROR_NUMBER_OUT_OF_RANGE: A numeric value was out of range.
 * @G_VARIANT_PARSE_ERROR_NUMBER_TOO_BIG: A numeric value was too large.
 * @G_VARIANT_PARSE_ERROR_TYPE_ERROR: A value did not match the expected type.
 * @G_VARIANT_PARSE_ERROR_UNEXPECTED_TOKEN: An unexpected token was encountered.
 * @G_VARIANT_PARSE_ERROR_UNKNOWN_KEYWORD: An unknown keyword was encountered.
 * @G_VARIANT_PARSE_ERROR_UNTERMINATED_STRING_CONSTANT: A string constant was not terminated.
 * @G_VARIANT_PARSE_ERROR_VALUE_EXPECTED: A value was expected.
 * @G_VARIANT_PARSE_ERROR_RECURSION: The parser exceeded its recursion limit.
 *
 * Error codes returned when parsing GVariant text.
 */
typedef enum {
	G_VARIANT_PARSE_ERROR_FAILED,
	G_VARIANT_PARSE_ERROR_BASIC_TYPE_EXPECTED,
	G_VARIANT_PARSE_ERROR_CANNOT_INFER_TYPE,
	G_VARIANT_PARSE_ERROR_DEFINITE_TYPE_EXPECTED,
	G_VARIANT_PARSE_ERROR_INPUT_NOT_AT_END,
	G_VARIANT_PARSE_ERROR_INVALID_CHARACTER,
	G_VARIANT_PARSE_ERROR_INVALID_FORMAT_STRING,
	G_VARIANT_PARSE_ERROR_INVALID_OBJECT_PATH,
	G_VARIANT_PARSE_ERROR_INVALID_SIGNATURE,
	G_VARIANT_PARSE_ERROR_INVALID_TYPE_STRING,
	G_VARIANT_PARSE_ERROR_NO_COMMON_TYPE,
	G_VARIANT_PARSE_ERROR_NUMBER_OUT_OF_RANGE,
	G_VARIANT_PARSE_ERROR_NUMBER_TOO_BIG,
	G_VARIANT_PARSE_ERROR_TYPE_ERROR,
	G_VARIANT_PARSE_ERROR_UNEXPECTED_TOKEN,
	G_VARIANT_PARSE_ERROR_UNKNOWN_KEYWORD,
	G_VARIANT_PARSE_ERROR_UNTERMINATED_STRING_CONSTANT,
	G_VARIANT_PARSE_ERROR_VALUE_EXPECTED,
	G_VARIANT_PARSE_ERROR_RECURSION
} GVariantParseError;
/**
 * g_variant_parse_error_quark:
 *
 * Returns the #GQuark for the GVariant parse error domain.
 *
 * Returns: the #GQuark for the GVariant parse error domain.
 */
_GLIB_EXTERN GQuark g_variant_parse_error_quark(void);

/* ================================================================== */
/**
 * SECTION:glib-option
 * @title: GOptionContext
 * @short_description: Command line option parsing
 *
 * DTK provides a compact GOptionContext implementation with main option entries, option groups and basic --help generation. Some callback nuances and full GLib help formatting differ slightly.
 */
/* GOptionContext subset                                               */
/* ================================================================== */
/**
 * GOptionContext:
 *
 * A context for parsing command line options.
 */
typedef struct _GOptionContext GOptionContext;
/**
 * GOptionGroup:
 *
 * A group of command line options.
 */
typedef struct _GOptionGroup GOptionGroup;
typedef struct _GOptionEntry GOptionEntry;
/**
 * GOptionFlags:
 * @G_OPTION_FLAG_NONE: No flags are set.
 * @G_OPTION_FLAG_HIDDEN: Hide this option from help output.
 * @G_OPTION_FLAG_IN_MAIN: Parse this option in the main group.
 * @G_OPTION_FLAG_REVERSE: Store %FALSE instead of %TRUE for a boolean option.
 * @G_OPTION_FLAG_NO_ARG: The callback option takes no argument.
 * @G_OPTION_FLAG_FILENAME: The string argument is a filename.
 * @G_OPTION_FLAG_OPTIONAL_ARG: The callback option argument is optional.
 * @G_OPTION_FLAG_NOALIAS: Do not use an alias for this option.
 * @G_OPTION_FLAG_DEPRECATED: Mark this option as deprecated in help output.
 *
 * Flags modifying the behavior of a #GOptionEntry.
 */
typedef enum {
	G_OPTION_FLAG_NONE = 0,
	G_OPTION_FLAG_HIDDEN = 1 << 0,
	G_OPTION_FLAG_IN_MAIN = 1 << 1,
	G_OPTION_FLAG_REVERSE = 1 << 2,
	G_OPTION_FLAG_NO_ARG = 1 << 3,
	G_OPTION_FLAG_FILENAME = 1 << 4,
	G_OPTION_FLAG_OPTIONAL_ARG = 1 << 5,
	G_OPTION_FLAG_NOALIAS = 1 << 6,
	G_OPTION_FLAG_DEPRECATED = 1 << 7
} GOptionFlags;
/**
 * GOptionArg:
 * @G_OPTION_ARG_NONE: No argument is expected.
 * @G_OPTION_ARG_STRING: A string argument.
 * @G_OPTION_ARG_INT: An integer argument.
 * @G_OPTION_ARG_CALLBACK: A callback handles the argument.
 * @G_OPTION_ARG_FILENAME: A filename argument.
 * @G_OPTION_ARG_STRING_ARRAY: A list of strings.
 * @G_OPTION_ARG_FILENAME_ARRAY: A list of filenames.
 * @G_OPTION_ARG_DOUBLE: A double-precision floating point argument.
 * @G_OPTION_ARG_INT64: A 64-bit integer argument.
 *
 * The type of argument expected by a #GOptionEntry.
 */
typedef enum {
	G_OPTION_ARG_NONE,
	G_OPTION_ARG_STRING,
	G_OPTION_ARG_INT,
	G_OPTION_ARG_CALLBACK,
	G_OPTION_ARG_FILENAME,
	G_OPTION_ARG_STRING_ARRAY,
	G_OPTION_ARG_FILENAME_ARRAY,
	G_OPTION_ARG_DOUBLE,
	G_OPTION_ARG_INT64
} GOptionArg;
/**
 * GOptionArgFunc:
 * @option_name: the option name.
 * @value: the value.
 * @data: the data pointer.
 * @error: return location for a #GError.
 *
 * Specifies the type of a callback parsing a command line option argument.
 *
 * Returns: the result of the callback.
 */
typedef gboolean (*GOptionArgFunc)(const gchar *option_name, const gchar *value,
				   gpointer data, GError **error);
/**
 * GOptionParseFunc:
 * @context: the #GOptionContext.
 * @group: the #GOptionGroup.
 * @data: the data pointer.
 * @error: return location for a #GError.
 *
 * Specifies the type of a callback run during option parsing.
 *
 * Returns: the result of the callback.
 */
typedef gboolean (*GOptionParseFunc)(GOptionContext *context, GOptionGroup *group,
				     gpointer data, GError **error);
/**
 * GOptionErrorFunc:
 * @context: the #GOptionContext.
 * @group: the #GOptionGroup.
 * @data: the data pointer.
 * @error: return location for a #GError.
 *
 * Specifies the type of a callback reporting an option parsing error.
 */
typedef void (*GOptionErrorFunc)(GOptionContext *context, GOptionGroup *group,
				 gpointer data, GError **error);
/**
 * G_OPTION_ERROR:
 *
 * Returns the quark for the option error domain.
 */
#define G_OPTION_ERROR (g_option_error_quark())
/**
 * GOptionError:
 * @G_OPTION_ERROR_UNKNOWN_OPTION: An unknown option was encountered.
 * @G_OPTION_ERROR_BAD_VALUE: A bad option value was supplied.
 * @G_OPTION_ERROR_FAILED: A generic option parsing error occurred.
 *
 * Error codes returned by #GOptionContext parsing.
 */
typedef enum {
	G_OPTION_ERROR_UNKNOWN_OPTION,
	G_OPTION_ERROR_BAD_VALUE,
	G_OPTION_ERROR_FAILED
} GOptionError;
/**
 * GOptionEntry:
 * @long_name: the long option name
 * @short_name: the short option character
 * @flags: the parameter or property flags
 * @arg: the #GOptionArg type
 * @arg_data: pointer to the storage for the parsed value
 * @description: the option description
 * @arg_description: the argument placeholder description
 *
 * The #GOptionEntry structure describes a single command line option.
 */
struct _GOptionEntry {
	const gchar *long_name;
	gchar short_name;
	gint flags;
	GOptionArg arg;
	gpointer arg_data;
	const gchar *description;
	const gchar *arg_description;
};
/**
 * G_OPTION_REMAINING:
 *
 * Long option name used to capture remaining positional arguments.
 */
#define G_OPTION_REMAINING ""
/**
 * g_option_error_quark:
 *
 * Returns the #GQuark for the option error domain.
 *
 * Returns: the #GQuark for the option error domain.
 */
_GLIB_EXTERN GQuark g_option_error_quark(void);
/**
 * g_option_context_new:
 * @parameter_string: (nullable): a string.
 *
 * Creates a new #GOptionContext.
 *
 * Returns: (transfer full): a newly allocated #GOptionContext.
 *
 * Since: 2.6
 */
_GLIB_EXTERN GOptionContext *g_option_context_new(const gchar *parameter_string);
/**
 * g_option_context_free:
 * @context: (transfer full): a #GOptionContext.
 *
 * Frees @context.
 *
 * Since: 2.6
 */
_GLIB_EXTERN void g_option_context_free(GOptionContext *context);
/**
 * g_option_context_add_main_entries:
 * @context: a #GOptionContext.
 * @entries: a #GOptionEntry.
 * @translation_domain: (nullable): a string.
 *
 * Adds @entries to the main option group of @context.
 *
 * Since: 2.6
 */
_GLIB_EXTERN void g_option_context_add_main_entries(GOptionContext *context,
						    const GOptionEntry *entries,
						    const gchar *translation_domain);
/**
 * g_option_context_parse:
 * @context: a #GOptionContext.
 * @argc: (transfer full): pointer to the argument count.
 * @argv: (array length=argc) (transfer full): pointer to the argument vector.
 * @error: (out) (nullable): return location for a #GError, or %NULL.
 *
 * Parses command line arguments using @context.
 *
 * DTK supports basic main option entries and a single option group model.
 *
 * Returns: %TRUE on success, %FALSE on error.
 *
 * Since: 2.6
 */
_GLIB_EXTERN gboolean g_option_context_parse(GOptionContext *context, gint *argc,
					     gchar ***argv, GError **error);
/**
 * g_option_context_set_help_enabled:
 * @context: a #GOptionContext.
 * @help_enabled: a boolean flag.
 *
 * Enables or disables automatic --help handling.
 *
 * Since: 2.6
 */
_GLIB_EXTERN void g_option_context_set_help_enabled(GOptionContext *context,
						    gboolean help_enabled);
/**
 * g_option_context_get_help_enabled:
 * @context: a #GOptionContext.
 *
 * Returns whether automatic --help handling is enabled.
 *
 * Returns: %TRUE if help is enabled.
 *
 * Since: 2.6
 */
_GLIB_EXTERN gboolean g_option_context_get_help_enabled(GOptionContext *context);
/**
 * g_option_context_set_ignore_unknown_options:
 * @context: a #GOptionContext.
 * @ignore_unknown: a boolean flag.
 *
 * Sets whether unknown options are ignored.
 *
 * Since: 2.6
 */
_GLIB_EXTERN void g_option_context_set_ignore_unknown_options(GOptionContext *context,
							      gboolean ignore_unknown);
/**
 * g_option_context_set_summary:
 * @context: a #GOptionContext.
 * @summary: (nullable): a string.
 *
 * Sets the summary shown in help output.
 *
 * Since: 2.12
 */
_GLIB_EXTERN void g_option_context_set_summary(GOptionContext *context, const gchar *summary);
/**
 * g_option_context_set_description:
 * @context: a #GOptionContext.
 * @description: (nullable): a string.
 *
 * Sets the description shown in help output.
 *
 * Since: 2.12
 */
_GLIB_EXTERN void g_option_context_set_description(GOptionContext *context,
						   const gchar *description);
/**
 * g_option_context_get_help:
 * @context: a #GOptionContext.
 * @main_help: whether to show main help.
 * @group: (nullable): a #GOptionGroup, or %NULL.
 *
 * Returns the generated help text for @context.
 *
 * Returns: (transfer full): a newly allocated help string.
 *
 * Since: 2.14
 */
_GLIB_EXTERN gchar *g_option_context_get_help(GOptionContext *context, gboolean main_help,
					      GOptionGroup *group) G_GNUC_MALLOC;
/**
 * g_option_group_new:
 * @name: a name.
 * @description: a string.
 * @help_description: a string.
 * @user_data: (nullable): user data passed to the callback.
 * @destroy: (nullable): a #GDestroyNotify called when the data is no longer needed, or %NULL.
 *
 * Creates a new #GOptionGroup.
 *
 * Returns: (transfer full): a newly allocated #GOptionGroup.
 *
 * Since: 2.6
 */
_GLIB_EXTERN GOptionGroup *g_option_group_new(const gchar *name, const gchar *description,
					      const gchar *help_description, gpointer user_data,
					      GDestroyNotify destroy);
/**
 * g_option_group_ref:
 * @group: a #GOptionGroup.
 *
 * Increments the reference count of @group.
 *
 * Returns: (transfer full): @group.
 *
 * Since: 2.44
 */
_GLIB_EXTERN GOptionGroup *g_option_group_ref(GOptionGroup *group);
/**
 * g_option_group_unref:
 * @group: a #GOptionGroup.
 *
 * Decrements the reference count of @group and frees it at zero.
 *
 * Since: 2.44
 */
_GLIB_EXTERN void g_option_group_unref(GOptionGroup *group);
/**
 * g_option_group_add_entries:
 * @group: a #GOptionGroup.
 * @entries: a #GOptionEntry.
 *
 * Adds @entries to @group.
 *
 * Since: 2.6
 */
_GLIB_EXTERN void g_option_group_add_entries(GOptionGroup *group,
					     const GOptionEntry *entries);
/**
 * g_option_context_add_group:
 * @context: a #GOptionContext.
 * @group: (transfer full): the option group.
 *
 * Adds @group to @context.
 *
 * Since: 2.6
 */
_GLIB_EXTERN void g_option_context_add_group(GOptionContext *context, GOptionGroup *group);

/* ================================================================== */
/**
 * SECTION:glib-key-file
 * @title: GKeyFile
 * @short_description: Key file parsing and writing
 *
 * GKeyFile parses and writes INI-style key files. Comments are not retained and locale lookup uses a simple fallback strategy.
 */
/* GKeyFile subset                                                     */
/* ================================================================== */
/**
 * GKeyFile:
 *
 * A parser and writer for key files.
 */
typedef struct _GKeyFile GKeyFile;
/**
 * GKeyFileError:
 * @G_KEY_FILE_ERROR_UNKNOWN_ENCODING: The file encoding is unknown.
 * @G_KEY_FILE_ERROR_PARSE: The file could not be parsed.
 * @G_KEY_FILE_ERROR_NOT_FOUND: The requested group or key was not found.
 * @G_KEY_FILE_ERROR_KEY_NOT_FOUND: The key was not found.
 * @G_KEY_FILE_ERROR_GROUP_NOT_FOUND: The group was not found.
 * @G_KEY_FILE_ERROR_INVALID_VALUE: The value has an invalid format.
 *
 * Error codes returned by #GKeyFile operations.
 */
typedef enum {
	G_KEY_FILE_ERROR_UNKNOWN_ENCODING,
	G_KEY_FILE_ERROR_PARSE,
	G_KEY_FILE_ERROR_NOT_FOUND,
	G_KEY_FILE_ERROR_KEY_NOT_FOUND,
	G_KEY_FILE_ERROR_GROUP_NOT_FOUND,
	G_KEY_FILE_ERROR_INVALID_VALUE
} GKeyFileError;
/**
 * G_KEY_FILE_ERROR:
 *
 * Returns the quark for the key file error domain.
 */
#define G_KEY_FILE_ERROR g_key_file_error_quark()
/**
 * GKeyFileFlags:
 * @G_KEY_FILE_NONE: No flags are set.
 * @G_KEY_FILE_KEEP_COMMENTS: Preserve comments when loading (not implemented in DTK).
 * @G_KEY_FILE_KEEP_TRANSLATIONS: Preserve translated values when loading (not implemented in DTK).
 *
 * Flags controlling how a #GKeyFile is loaded.
 */
typedef enum {
	G_KEY_FILE_NONE = 0,
	G_KEY_FILE_KEEP_COMMENTS = 1 << 0,
	G_KEY_FILE_KEEP_TRANSLATIONS = 1 << 1
} GKeyFileFlags;
/**
 * g_key_file_error_quark:
 *
 * Returns the #GQuark for the key file error domain.
 *
 * Returns: the #GQuark for the key file error domain.
 */
_GLIB_EXTERN GQuark g_key_file_error_quark(void);
/**
 * g_key_file_new:
 *
 * Creates a new empty #GKeyFile.
 *
 * Returns: (transfer full): a newly allocated #GKeyFile.
 *
 * Since: 2.6
 */
_GLIB_EXTERN GKeyFile *g_key_file_new(void);
/**
 * g_key_file_ref:
 * @key_file: a #GKeyFile.
 *
 * Increments the reference count of @key_file.
 *
 * Returns: (transfer full): @key_file.
 *
 * Since: 2.32
 */
_GLIB_EXTERN GKeyFile *g_key_file_ref(GKeyFile *key_file);
/**
 * g_key_file_unref:
 * @key_file: (transfer full): a #GKeyFile.
 *
 * Decrements the reference count of @key_file and frees it at zero.
 *
 * Since: 2.32
 */
_GLIB_EXTERN void g_key_file_unref(GKeyFile *key_file);
/**
 * g_key_file_free:
 * @key_file: (transfer full): a #GKeyFile.
 *
 * Frees @key_file.
 *
 * Since: 2.6
 */
_GLIB_EXTERN void g_key_file_free(GKeyFile *key_file);
/**
 * g_key_file_set_list_separator:
 * @key_file: a #GKeyFile.
 * @separator: the separator string, or %NULL.
 *
 * Sets the list separator character for @key_file.
 *
 * Since: 2.6
 */
_GLIB_EXTERN void g_key_file_set_list_separator(GKeyFile *key_file, gchar separator);
/**
 * g_key_file_load_from_file:
 * @key_file: a #GKeyFile.
 * @file: a filename or #GFile.
 * @flags: a set of flags.
 * @error: (out) (nullable): return location for a #GError, or %NULL.
 *
 * Loads @key_file from a file.
 *
 * DTK does not preserve comments when parsing key files.
 *
 * Returns: %TRUE on success, %FALSE on error.
 *
 * Since: 2.6
 */
_GLIB_EXTERN gboolean g_key_file_load_from_file(GKeyFile *key_file, const gchar *file,
						GKeyFileFlags flags, GError **error);
/**
 * g_key_file_load_from_data:
 * @key_file: a #GKeyFile.
 * @data: a pointer to the data.
 * @length: the length in bytes or elements.
 * @flags: a set of flags.
 * @error: (out) (nullable): return location for a #GError, or %NULL.
 *
 * Loads @key_file from a memory buffer.
 *
 * DTK does not preserve comments when parsing key files.
 *
 * Returns: %TRUE on success, %FALSE on error.
 *
 * Since: 2.6
 */
_GLIB_EXTERN gboolean g_key_file_load_from_data(GKeyFile *key_file, const gchar *data,
						gsize length, GKeyFileFlags flags,
						GError **error);
/**
 * g_key_file_load_from_data_dirs:
 * @key_file: a #GKeyFile.
 * @file: a filename or #GFile.
 * @full_path: (out) (optional) (nullable) (transfer full): return location for the full path, or %NULL.
 * @flags: a set of flags.
 * @error: (out) (nullable): return location for a #GError, or %NULL.
 *
 * Searches user data directories for @file and loads it.
 *
 * Returns: %TRUE on success, %FALSE on error.
 *
 * Since: 2.6
 */
_GLIB_EXTERN gboolean g_key_file_load_from_data_dirs(GKeyFile *key_file, const gchar *file,
						     gchar **full_path,
						     GKeyFileFlags flags, GError **error);
/**
 * g_key_file_load_from_dirs:
 * @key_file: a #GKeyFile.
 * @file: a filename or #GFile.
 * @search_dirs: a %NULL-terminated string array.
 * @full_path: (out) (optional) (nullable) (transfer full): return location for the full path, or %NULL.
 * @flags: a set of flags.
 * @error: (out) (nullable): return location for a #GError, or %NULL.
 *
 * Searches @search_dirs for @file and loads it.
 *
 * Returns: %TRUE on success, %FALSE on error.
 *
 * Since: 2.14
 */
_GLIB_EXTERN gboolean g_key_file_load_from_dirs(GKeyFile *key_file, const gchar *file,
						const gchar **search_dirs,
						gchar **full_path,
						GKeyFileFlags flags, GError **error);
/**
 * g_key_file_to_data:
 * @key_file: a #GKeyFile.
 * @length: (out) (optional) (nullable) (transfer full): the length in bytes or elements.
 * @error: (out) (nullable): return location for a #GError, or %NULL.
 *
 * Serializes @key_file to a newly allocated buffer.
 *
 * Returns: (transfer full): a newly allocated data buffer.
 *
 * Since: 2.6
 */
_GLIB_EXTERN gchar *g_key_file_to_data(GKeyFile *key_file, gsize *length, GError **error)
	G_GNUC_MALLOC;
/**
 * g_key_file_save_to_file:
 * @key_file: a #GKeyFile.
 * @filename: a filesystem path.
 * @error: (out) (nullable): return location for a #GError, or %NULL.
 *
 * Writes @key_file to @filename.
 *
 * Returns: %TRUE on success, %FALSE on error.
 *
 * Since: 2.40
 */
_GLIB_EXTERN gboolean g_key_file_save_to_file(GKeyFile *key_file, const gchar *filename,
					      GError **error);
/**
 * g_key_file_get_start_group:
 * @key_file: a #GKeyFile.
 *
 * Returns the name of the first group in @key_file.
 *
 * Returns: (transfer full nullable): a newly allocated group name, or %NULL.
 *
 * Since: 2.6
 */
_GLIB_EXTERN gchar *g_key_file_get_start_group(GKeyFile *key_file) G_GNUC_MALLOC;
/**
 * g_key_file_get_groups:
 * @key_file: a #GKeyFile.
 * @length: (out) (optional) (nullable) (transfer full): the length in bytes or elements.
 *
 * Returns the names of all groups in @key_file.
 *
 * Returns: (transfer full): a newly allocated string array of group names.
 *
 * Since: 2.6
 */
_GLIB_EXTERN gchar **g_key_file_get_groups(GKeyFile *key_file, gsize *length);
/**
 * g_key_file_get_keys:
 * @key_file: a #GKeyFile.
 * @group_name: the group name.
 * @length: (out) (optional) (nullable) (transfer full): the length in bytes or elements.
 * @error: (out) (nullable): return location for a #GError, or %NULL.
 *
 * Returns the keys in @group_name.
 *
 * Returns: (transfer full): a newly allocated string array of keys.
 *
 * Since: 2.6
 */
_GLIB_EXTERN gchar **g_key_file_get_keys(GKeyFile *key_file, const gchar *group_name,
					 gsize *length, GError **error);
/**
 * g_key_file_has_group:
 * @key_file: a #GKeyFile.
 * @group_name: the group name.
 *
 * Checks whether @key_file contains @group_name.
 *
 * Returns: %TRUE if the group exists.
 *
 * Since: 2.6
 */
_GLIB_EXTERN gboolean g_key_file_has_group(GKeyFile *key_file, const gchar *group_name);
/**
 * g_key_file_has_key:
 * @key_file: a #GKeyFile.
 * @group_name: the group name.
 * @key: a key.
 * @error: (out) (nullable): return location for a #GError, or %NULL.
 *
 * Checks whether @key exists in @group_name.
 *
 * Returns: %TRUE if the key exists.
 *
 * Since: 2.6
 */
_GLIB_EXTERN gboolean g_key_file_has_key(GKeyFile *key_file, const gchar *group_name,
					 const gchar *key, GError **error);
/**
 * g_key_file_get_value:
 * @key_file: a #GKeyFile.
 * @group_name: the group name.
 * @key: a key.
 * @error: (out) (nullable): return location for a #GError, or %NULL.
 *
 * Returns the raw value of @key.
 *
 * Returns: (transfer full): a newly allocated raw value string, or %NULL.
 *
 * Since: 2.6
 */
_GLIB_EXTERN gchar *g_key_file_get_value(GKeyFile *key_file, const gchar *group_name,
					 const gchar *key, GError **error) G_GNUC_MALLOC;
/**
 * g_key_file_set_value:
 * @key_file: a #GKeyFile.
 * @group_name: the group name.
 * @key: a key.
 * @value: a value.
 *
 * Sets the raw value of @key.
 *
 * Since: 2.6
 */
_GLIB_EXTERN void g_key_file_set_value(GKeyFile *key_file, const gchar *group_name,
				       const gchar *key, const gchar *value);
/**
 * g_key_file_get_string:
 * @key_file: a #GKeyFile.
 * @group_name: the group name.
 * @key: a key.
 * @error: (out) (nullable): return location for a #GError, or %NULL.
 *
 * Returns the string value of @key.
 *
 * Returns: (transfer full): a newly allocated string value, or %NULL.
 *
 * Since: 2.6
 */
_GLIB_EXTERN gchar *g_key_file_get_string(GKeyFile *key_file, const gchar *group_name,
					  const gchar *key, GError **error) G_GNUC_MALLOC;
/**
 * g_key_file_set_string:
 * @key_file: a #GKeyFile.
 * @group_name: the group name.
 * @key: a key.
 * @string: a string.
 *
 * Sets the string value of @key.
 *
 * Since: 2.6
 */
_GLIB_EXTERN void g_key_file_set_string(GKeyFile *key_file, const gchar *group_name,
					const gchar *key, const gchar *string);
/**
 * g_key_file_get_locale_string:
 * @key_file: a #GKeyFile.
 * @group_name: the group name.
 * @key: a key.
 * @locale: (nullable): the locale name, or %NULL.
 * @error: (out) (nullable): return location for a #GError, or %NULL.
 *
 * Returns the localized string value of @key.
 *
 * Returns: (transfer full): a newly allocated localized string, or %NULL.
 *
 * Since: 2.6
 */
_GLIB_EXTERN gchar *g_key_file_get_locale_string(GKeyFile *key_file, const gchar *group_name,
						 const gchar *key, const gchar *locale,
						 GError **error) G_GNUC_MALLOC;
/**
 * g_key_file_set_locale_string:
 * @key_file: a #GKeyFile.
 * @group_name: the group name.
 * @key: a key.
 * @locale: the locale name, or %NULL.
 * @string: a string.
 *
 * Sets a localized string value for @key.
 *
 * Since: 2.6
 */
_GLIB_EXTERN void g_key_file_set_locale_string(GKeyFile *key_file, const gchar *group_name,
					       const gchar *key, const gchar *locale,
					       const gchar *string);
/**
 * g_key_file_get_locale_string_list:
 * @key_file: a #GKeyFile.
 * @group_name: the group name.
 * @key: a key.
 * @locale: (nullable): the locale name, or %NULL.
 * @length: (out) (optional) (nullable) (transfer full): the length in bytes or elements.
 * @error: (out) (nullable): return location for a #GError, or %NULL.
 *
 * Returns the localized string list value of @key.
 *
 * Returns: (transfer full): a newly allocated string array, or %NULL.
 *
 * Since: 2.6
 */
_GLIB_EXTERN gchar **g_key_file_get_locale_string_list(GKeyFile *key_file, const gchar *group_name,
						       const gchar *key, const gchar *locale,
						       gsize *length, GError **error);
/**
 * g_key_file_set_locale_string_list:
 * @key_file: a #GKeyFile.
 * @group_name: the group name.
 * @key: a key.
 * @locale: the locale name, or %NULL.
 * @list: (array length=length): a #GList.
 * @length: the length in bytes or elements.
 *
 * Sets a localized string list value for @key.
 *
 * Since: 2.6
 */
_GLIB_EXTERN void g_key_file_set_locale_string_list(GKeyFile *key_file, const gchar *group_name,
						    const gchar *key, const gchar *locale,
						    const gchar *const list[], gsize length);
/**
 * g_key_file_get_boolean:
 * @key_file: a #GKeyFile.
 * @group_name: the group name.
 * @key: a key.
 * @error: (out) (nullable): return location for a #GError, or %NULL.
 *
 * Returns the boolean value of @key.
 *
 * Returns: the boolean value.
 *
 * Since: 2.6
 */
_GLIB_EXTERN gboolean g_key_file_get_boolean(GKeyFile *key_file, const gchar *group_name,
					     const gchar *key, GError **error);
/**
 * g_key_file_set_boolean:
 * @key_file: a #GKeyFile.
 * @group_name: the group name.
 * @key: a key.
 * @value: a value.
 *
 * Sets the boolean value of @key.
 *
 * Since: 2.6
 */
_GLIB_EXTERN void g_key_file_set_boolean(GKeyFile *key_file, const gchar *group_name,
					 const gchar *key, gboolean value);
/**
 * g_key_file_get_integer:
 * @key_file: a #GKeyFile.
 * @group_name: the group name.
 * @key: a key.
 * @error: (out) (nullable): return location for a #GError, or %NULL.
 *
 * Returns the integer value of @key.
 *
 * Returns: the integer value.
 *
 * Since: 2.6
 */
_GLIB_EXTERN gint g_key_file_get_integer(GKeyFile *key_file, const gchar *group_name,
					 const gchar *key, GError **error);
/**
 * g_key_file_set_integer:
 * @key_file: a #GKeyFile.
 * @group_name: the group name.
 * @key: a key.
 * @value: a value.
 *
 * Sets the integer value of @key.
 *
 * Since: 2.6
 */
_GLIB_EXTERN void g_key_file_set_integer(GKeyFile *key_file, const gchar *group_name,
					 const gchar *key, gint value);
/**
 * g_key_file_get_int64:
 * @key_file: a #GKeyFile.
 * @group_name: the group name.
 * @key: a key.
 * @error: (out) (nullable): return location for a #GError, or %NULL.
 *
 * Returns the 64-bit integer value of @key.
 *
 * Returns: the 64-bit integer value.
 *
 * Since: 2.26
 */
_GLIB_EXTERN gint64 g_key_file_get_int64(GKeyFile *key_file, const gchar *group_name,
					 const gchar *key, GError **error);
/**
 * g_key_file_set_int64:
 * @key_file: a #GKeyFile.
 * @group_name: the group name.
 * @key: a key.
 * @value: a value.
 *
 * Sets the 64-bit integer value of @key.
 *
 * Since: 2.26
 */
_GLIB_EXTERN void g_key_file_set_int64(GKeyFile *key_file, const gchar *group_name,
				       const gchar *key, gint64 value);
/**
 * g_key_file_get_uint64:
 * @key_file: a #GKeyFile.
 * @group_name: the group name.
 * @key: a key.
 * @error: (out) (nullable): return location for a #GError, or %NULL.
 *
 * Returns the unsigned 64-bit integer value of @key.
 *
 * Returns: the unsigned 64-bit integer value.
 *
 * Since: 2.26
 */
_GLIB_EXTERN guint64 g_key_file_get_uint64(GKeyFile *key_file, const gchar *group_name,
					   const gchar *key, GError **error);
/**
 * g_key_file_set_uint64:
 * @key_file: a #GKeyFile.
 * @group_name: the group name.
 * @key: a key.
 * @value: a value.
 *
 * Sets the unsigned 64-bit integer value of @key.
 *
 * Since: 2.26
 */
_GLIB_EXTERN void g_key_file_set_uint64(GKeyFile *key_file, const gchar *group_name,
					const gchar *key, guint64 value);
/**
 * g_key_file_get_double:
 * @key_file: a #GKeyFile.
 * @group_name: the group name.
 * @key: a key.
 * @error: (out) (nullable): return location for a #GError, or %NULL.
 *
 * Returns the double value of @key.
 *
 * Returns: the double value.
 *
 * Since: 2.12
 */
_GLIB_EXTERN gdouble g_key_file_get_double(GKeyFile *key_file, const gchar *group_name,
					   const gchar *key, GError **error);
/**
 * g_key_file_set_double:
 * @key_file: a #GKeyFile.
 * @group_name: the group name.
 * @key: a key.
 * @value: a value.
 *
 * Sets the double value of @key.
 *
 * Since: 2.12
 */
_GLIB_EXTERN void g_key_file_set_double(GKeyFile *key_file, const gchar *group_name,
					const gchar *key, gdouble value);
/**
 * g_key_file_get_string_list:
 * @key_file: a #GKeyFile.
 * @group_name: the group name.
 * @key: a key.
 * @length: (out) (optional) (nullable) (transfer full): the length in bytes or elements.
 * @error: (out) (nullable): return location for a #GError, or %NULL.
 *
 * Returns the string list value of @key.
 *
 * Returns: (transfer full): a newly allocated string array, or %NULL.
 *
 * Since: 2.6
 */
_GLIB_EXTERN gchar **g_key_file_get_string_list(GKeyFile *key_file, const gchar *group_name,
						const gchar *key, gsize *length,
						GError **error);
/**
 * g_key_file_set_string_list:
 * @key_file: a #GKeyFile.
 * @group_name: the group name.
 * @key: a key.
 * @list: (array length=length): a #GList.
 * @length: the length in bytes or elements.
 *
 * Sets the string list value of @key.
 *
 * Since: 2.6
 */
_GLIB_EXTERN void g_key_file_set_string_list(GKeyFile *key_file, const gchar *group_name,
					     const gchar *key, const gchar *const list[],
					     gsize length);
/**
 * g_key_file_get_integer_list:
 * @key_file: a #GKeyFile.
 * @group_name: the group name.
 * @key: a key.
 * @length: (out) (transfer full): the length in bytes or elements.
 * @error: (out) (nullable): return location for a #GError, or %NULL.
 *
 * Returns the integer list value of @key.
 *
 * Returns: (transfer container): a newly allocated integer array, or %NULL.
 *
 * Since: 2.6
 */
_GLIB_EXTERN gint *g_key_file_get_integer_list(GKeyFile *key_file, const gchar *group_name,
					       const gchar *key, gsize *length,
					       GError **error) G_GNUC_MALLOC;
/**
 * g_key_file_set_integer_list:
 * @key_file: a #GKeyFile.
 * @group_name: the group name.
 * @key: a key.
 * @list: (array length=length): a #GList.
 * @length: the length in bytes or elements.
 *
 * Sets the integer list value of @key.
 *
 * Since: 2.6
 */
_GLIB_EXTERN void g_key_file_set_integer_list(GKeyFile *key_file, const gchar *group_name,
					      const gchar *key, gint list[],
					      gsize length);
/**
 * g_key_file_get_boolean_list:
 * @key_file: a #GKeyFile.
 * @group_name: the group name.
 * @key: a key.
 * @length: (out) (transfer full): the length in bytes or elements.
 * @error: (out) (nullable): return location for a #GError, or %NULL.
 *
 * Returns the boolean list value of @key.
 *
 * Returns: (transfer container): a newly allocated boolean array, or %NULL.
 *
 * Since: 2.6
 */
_GLIB_EXTERN gboolean *g_key_file_get_boolean_list(GKeyFile *key_file, const gchar *group_name,
						   const gchar *key, gsize *length,
						   GError **error) G_GNUC_MALLOC;
/**
 * g_key_file_set_boolean_list:
 * @key_file: a #GKeyFile.
 * @group_name: the group name.
 * @key: a key.
 * @list: (array length=length): a #GList.
 * @length: the length in bytes or elements.
 *
 * Sets the boolean list value of @key.
 *
 * Since: 2.6
 */
_GLIB_EXTERN void g_key_file_set_boolean_list(GKeyFile *key_file, const gchar *group_name,
					      const gchar *key, gboolean list[],
					      gsize length);
/**
 * g_key_file_remove_group:
 * @key_file: a #GKeyFile.
 * @group_name: the group name.
 * @error: (out) (nullable): return location for a #GError, or %NULL.
 *
 * Removes @group_name from @key_file.
 *
 * Returns: %TRUE if the group was removed.
 *
 * Since: 2.6
 */
_GLIB_EXTERN gboolean g_key_file_remove_group(GKeyFile *key_file, const gchar *group_name,
					      GError **error);
/**
 * g_key_file_remove_key:
 * @key_file: a #GKeyFile.
 * @group_name: the group name.
 * @key: a key.
 * @error: (out) (nullable): return location for a #GError, or %NULL.
 *
 * Removes @key from @group_name.
 *
 * Returns: %TRUE if the key was removed.
 *
 * Since: 2.6
 */
_GLIB_EXTERN gboolean g_key_file_remove_key(GKeyFile *key_file, const gchar *group_name,
					    const gchar *key, GError **error);
/**
 * g_key_file_remove_comment:
 * @key_file: a #GKeyFile.
 * @group_name: (nullable): the group name.
 * @key: (nullable): a key.
 * @error: (out) (nullable): return location for a #GError, or %NULL.
 *
 * Removes the comment associated with @key.
 *
 * DTK does not retain comments, so there is no stored comment to remove.
 *
 * Returns: %TRUE if the comment was removed.
 *
 * Since: 2.6
 */
_GLIB_EXTERN gboolean g_key_file_remove_comment(GKeyFile *key_file, const gchar *group_name,
						const gchar *key, GError **error);

/* ================================================================== */
/**
 * SECTION:glib-checksum
 * @title: Checksums and Base64
 * @short_description: Cryptographic digests and Base64 encoding
 *
 * MD5, SHA-1 and SHA-256 checksums are implemented, along with Base64 encoding and decoding. SHA-384 and SHA-512 are not implemented.
 */
/* GChecksum / GBase64                                                 */
/* ================================================================== */
/**
 * GChecksumType:
 * @G_CHECKSUM_MD5: MD5 checksum.
 * @G_CHECKSUM_SHA1: SHA-1 checksum.
 * @G_CHECKSUM_SHA256: SHA-256 checksum.
 * @G_CHECKSUM_SHA512: SHA-512 checksum (not implemented in DTK).
 * @G_CHECKSUM_SHA384: SHA-384 checksum (not implemented in DTK).
 *
 * The supported checksum algorithms.
 */
typedef enum {
	G_CHECKSUM_MD5,
	G_CHECKSUM_SHA1,
	G_CHECKSUM_SHA256,
	G_CHECKSUM_SHA512,
	G_CHECKSUM_SHA384
} GChecksumType;
/**
 * GChecksum:
 *
 * An incremental checksum computation state.
 */
typedef struct _GChecksum GChecksum;
/**
 * g_checksum_type_get_length:
 * @checksum_type: a #GChecksumType.
 *
 * Returns the digest length in bytes for @checksum_type.
 *
 * Returns: the digest length in bytes, or -1 for invalid types.
 *
 * Since: 2.16
 */
_GLIB_EXTERN gssize g_checksum_type_get_length(GChecksumType checksum_type);
/**
 * g_checksum_new:
 * @checksum_type: a #GChecksumType.
 *
 * Creates a new #GChecksum for @checksum_type.
 *
 * Only %G_CHECKSUM_MD5, %G_CHECKSUM_SHA1 and %G_CHECKSUM_SHA256 are implemented; other types return %NULL.
 *
 * Returns: (transfer full nullable): a newly allocated #GChecksum, or %NULL for unsupported types.
 *
 * Since: 2.16
 */
_GLIB_EXTERN GChecksum *g_checksum_new(GChecksumType checksum_type);
/**
 * g_checksum_reset:
 * @checksum: a #GChecksum.
 *
 * Resets @checksum to its initial state.
 *
 * Since: 2.18
 */
_GLIB_EXTERN void g_checksum_reset(GChecksum *checksum);
/**
 * g_checksum_copy:
 * @checksum: a #GChecksum.
 *
 * Returns a copy of @checksum.
 *
 * Returns: (transfer full): a newly allocated copy of @checksum.
 *
 * Since: 2.16
 */
_GLIB_EXTERN GChecksum *g_checksum_copy(const GChecksum *checksum);
/**
 * g_checksum_free:
 * @checksum: a #GChecksum.
 *
 * Frees @checksum.
 *
 * Since: 2.16
 */
_GLIB_EXTERN void g_checksum_free(GChecksum *checksum);
/**
 * g_checksum_update:
 * @checksum: a #GChecksum.
 * @data: (array length=length): a pointer to the data.
 * @length: the length of @data, or -1 for NUL-terminated.
 *
 * Feeds @length bytes of @data into @checksum.
 *
 * Since: 2.16
 */
_GLIB_EXTERN void g_checksum_update(GChecksum *checksum, const guchar *data, gssize length);
/**
 * g_checksum_get_string:
 * @checksum: a #GChecksum.
 *
 * Returns the hex digest of @checksum.
 *
 * Returns: (transfer none): the hexadecimal digest string.
 *
 * Since: 2.16
 */
_GLIB_EXTERN const gchar *g_checksum_get_string(GChecksum *checksum);
/**
 * g_checksum_get_digest:
 * @checksum: a #GChecksum.
 * @buffer: (array length=digest_len): a buffer to store the data.
 * @digest_len: (transfer full): in/out digest buffer length.
 *
 * Writes the raw digest of @checksum into @buffer.
 *
 * Since: 2.16
 */
_GLIB_EXTERN void g_checksum_get_digest(GChecksum *checksum, guint8 *buffer, gsize *digest_len);
/**
 * g_compute_checksum_for_data:
 * @checksum_type: a #GChecksumType.
 * @data: (array length=length): a pointer to the data.
 * @length: the length of @data in bytes.
 *
 * Computes the hex checksum of @length bytes at @data.
 *
 * Only MD5, SHA-1 and SHA-256 are implemented.
 *
 * Returns: (transfer full nullable): a newly allocated hexadecimal checksum string.
 *
 * Since: 2.16
 */
_GLIB_EXTERN gchar *g_compute_checksum_for_data(GChecksumType checksum_type,
						const guchar *data, gsize length) G_GNUC_MALLOC;
/**
 * g_compute_checksum_for_string:
 * @checksum_type: a #GChecksumType.
 * @str: a string, or %NULL.
 * @length: the length of @str, or -1 for NUL-terminated.
 *
 * Computes the hex checksum of @str.
 *
 * Only MD5, SHA-1 and SHA-256 are implemented.
 *
 * Returns: (transfer full nullable): a newly allocated hexadecimal checksum string.
 *
 * Since: 2.16
 */
_GLIB_EXTERN gchar *g_compute_checksum_for_string(GChecksumType checksum_type,
						  const gchar *str, gssize length) G_GNUC_MALLOC;
/**
 * g_compute_checksum_for_bytes:
 * @checksum_type: a #GChecksumType.
 * @data: the data pointer.
 *
 * Computes the hex checksum of @data.
 *
 * Only MD5, SHA-1 and SHA-256 are implemented.
 *
 * Returns: (transfer full nullable): a newly allocated hexadecimal checksum string.
 *
 * Since: 2.34
 */
_GLIB_EXTERN gchar *g_compute_checksum_for_bytes(GChecksumType checksum_type, GBytes *data)
	G_GNUC_MALLOC;

/**
 * g_base64_encode:
 * @data: (array length=len) (nullable): a pointer to the data.
 * @len: the length of @data in bytes.
 *
 * Base64-encodes @len bytes from @data.
 *
 * Returns: (transfer full): a newly allocated Base64 string.
 *
 * Since: 2.12
 */
_GLIB_EXTERN gchar *g_base64_encode(const guchar *data, gsize len) G_GNUC_MALLOC;
/**
 * g_base64_decode:
 * @text: the input text.
 * @out_len: (out) (transfer full): return location for the decoded length, or %NULL.
 *
 * Decodes Base64-encoded @text.
 *
 * Returns: (transfer full): a newly allocated decoded buffer.
 *
 * Since: 2.12
 */
_GLIB_EXTERN guchar *g_base64_decode(const gchar *text, gsize *out_len) G_GNUC_MALLOC;
/**
 * g_base64_decode_inplace:
 * @text: (array length=out_len) (transfer full): the input text.
 * @out_len: return location for the decoded length, or %NULL.
 *
 * Decodes Base64-encoded @text in place.
 *
 * Returns: (transfer none): a pointer to the decoded data in @text.
 *
 * Since: 2.20
 */
_GLIB_EXTERN guchar *g_base64_decode_inplace(gchar *text, gsize *out_len);

/* ================================================================== */
/**
 * SECTION:glib-datetime
 * @title: Date and Time
 * @short_description: Date and time values and formatting
 *
 * GDateTime supports UTC and local constructors, ISO-8601 parsing, arithmetic, field accessors and strftime-style formatting. DTK has no full GTimeZone object model and day arithmetic uses fixed 24-hour spans without DST transition logic.
 */
/* GDateTime subset                                                    */
/* ================================================================== */
/**
 * GTimeSpan:
 *
 * A difference in time expressed in microseconds.
 */
typedef gint64 GTimeSpan;
/**
 * GDateTime:
 *
 * An immutable date and time value.
 */
typedef struct _GDateTime GDateTime;
/**
 * GTimeZone:
 *
 * A time zone representation (minimal in DTK).
 */
typedef struct _GTimeZone GTimeZone;
/**
 * G_TIME_SPAN_DAY:
 *
 * Number of microseconds in one day.
 */
#define G_TIME_SPAN_DAY ((gint64)86400000000LL)
/**
 * G_TIME_SPAN_HOUR:
 *
 * Number of microseconds in one hour.
 */
#define G_TIME_SPAN_HOUR ((gint64)3600000000LL)
/**
 * G_TIME_SPAN_MINUTE:
 *
 * Number of microseconds in one minute.
 */
#define G_TIME_SPAN_MINUTE ((gint64)60000000LL)
/**
 * G_TIME_SPAN_SECOND:
 *
 * Number of microseconds in one second.
 */
#define G_TIME_SPAN_SECOND ((gint64)1000000LL)
/**
 * G_TIME_SPAN_MILLISECOND:
 *
 * Number of microseconds in one millisecond.
 */
#define G_TIME_SPAN_MILLISECOND ((gint64)1000LL)
/**
 * g_date_time_unref:
 * @datetime: a #GDateTime.
 *
 * Decrements the reference count of @datetime.
 *
 * Since: 2.26
 */
_GLIB_EXTERN void g_date_time_unref(GDateTime *datetime);
/**
 * g_date_time_ref:
 * @datetime: a #GDateTime.
 *
 * Increments the reference count of @datetime.
 *
 * Returns: (transfer full): @datetime.
 *
 * Since: 2.26
 */
_GLIB_EXTERN GDateTime *g_date_time_ref(GDateTime *datetime);
/**
 * g_date_time_new_now_local:
 *
 * Creates a #GDateTime for the current local time.
 *
 * Returns: (transfer full nullable): a newly allocated #GDateTime.
 *
 * Since: 2.26
 */
_GLIB_EXTERN GDateTime *g_date_time_new_now_local(void);
/**
 * g_date_time_new_now_utc:
 *
 * Creates a #GDateTime for the current UTC time.
 *
 * Returns: (transfer full nullable): a newly allocated #GDateTime.
 *
 * Since: 2.26
 */
_GLIB_EXTERN GDateTime *g_date_time_new_now_utc(void);
/**
 * g_date_time_new_from_unix_local:
 * @t: the t.
 *
 * Creates a local #GDateTime from Unix time @t.
 *
 * Returns: (transfer full nullable): a newly allocated #GDateTime.
 *
 * Since: 2.26
 */
_GLIB_EXTERN GDateTime *g_date_time_new_from_unix_local(gint64 t);
/**
 * g_date_time_new_from_unix_utc:
 * @t: the t.
 *
 * Creates a UTC #GDateTime from Unix time @t.
 *
 * Returns: (transfer full nullable): a newly allocated #GDateTime.
 *
 * Since: 2.26
 */
_GLIB_EXTERN GDateTime *g_date_time_new_from_unix_utc(gint64 t);
/**
 * g_date_time_new_from_unix_local_usec:
 * @usecs: the usecs.
 *
 * Creates a local #GDateTime from Unix time in microseconds.
 *
 * Returns: (transfer full nullable): a newly allocated #GDateTime.
 *
 * Since: 2.80
 */
_GLIB_EXTERN GDateTime *g_date_time_new_from_unix_local_usec(gint64 usecs);
/**
 * g_date_time_new_from_unix_utc_usec:
 * @usecs: the usecs.
 *
 * Creates a UTC #GDateTime from Unix time in microseconds.
 *
 * Returns: (transfer full nullable): a newly allocated #GDateTime.
 *
 * Since: 2.80
 */
_GLIB_EXTERN GDateTime *g_date_time_new_from_unix_utc_usec(gint64 usecs);
/**
 * g_date_time_new_from_iso8601:
 * @text: the input text.
 * @default_tz: (nullable): a #GTimeZone to use when none is in @text, or %NULL.
 *
 * Parses an ISO-8601 date and time string.
 *
 * Returns: (transfer full nullable): a newly allocated #GDateTime, or %NULL.
 *
 * Since: 2.56
 */
_GLIB_EXTERN GDateTime *g_date_time_new_from_iso8601(const gchar *text, GTimeZone *default_tz);
/**
 * g_date_time_new_local:
 * @year: the year.
 * @month: the month.
 * @day: the day.
 * @hour: the hour.
 * @minute: the minute.
 * @seconds: the seconds including fractional part.
 *
 * Creates a #GDateTime from local date and time components.
 *
 * Returns: (transfer full nullable): a newly allocated #GDateTime, or %NULL.
 *
 * Since: 2.26
 */
_GLIB_EXTERN GDateTime *g_date_time_new_local(gint year, gint month, gint day, gint hour,
					      gint minute, gdouble seconds);
/**
 * g_date_time_new_utc:
 * @year: the year.
 * @month: the month.
 * @day: the day.
 * @hour: the hour.
 * @minute: the minute.
 * @seconds: the seconds including fractional part.
 *
 * Creates a #GDateTime from UTC date and time components.
 *
 * Returns: (transfer full nullable): a newly allocated #GDateTime, or %NULL.
 *
 * Since: 2.26
 */
_GLIB_EXTERN GDateTime *g_date_time_new_utc(gint year, gint month, gint day, gint hour,
					    gint minute, gdouble seconds);
/**
 * g_date_time_add:
 * @datetime: a #GDateTime.
 * @timespan: a #GTimeSpan.
 *
 * Returns a new #GDateTime offset by @timespan.
 *
 * Returns: (transfer full nullable): a newly allocated #GDateTime.
 *
 * Since: 2.26
 */
_GLIB_EXTERN GDateTime *g_date_time_add(GDateTime *datetime, GTimeSpan timespan);
/**
 * g_date_time_add_years:
 * @datetime: a #GDateTime.
 * @years: the number of years.
 *
 * Returns a new #GDateTime with @years added.
 *
 * DTK uses fixed calendar arithmetic without a full time zone object model.
 *
 * Returns: (transfer full nullable): a newly allocated #GDateTime.
 *
 * Since: 2.26
 */
_GLIB_EXTERN GDateTime *g_date_time_add_years(GDateTime *datetime, gint years);
/**
 * g_date_time_add_months:
 * @datetime: a #GDateTime.
 * @months: the number of months.
 *
 * Returns a new #GDateTime with @months added.
 *
 * DTK uses fixed calendar arithmetic without a full time zone object model.
 *
 * Returns: (transfer full nullable): a newly allocated #GDateTime.
 *
 * Since: 2.26
 */
_GLIB_EXTERN GDateTime *g_date_time_add_months(GDateTime *datetime, gint months);
/**
 * g_date_time_add_weeks:
 * @datetime: a #GDateTime.
 * @weeks: the number of weeks.
 *
 * Returns a new #GDateTime with @weeks added.
 *
 * Returns: (transfer full nullable): a newly allocated #GDateTime.
 *
 * Since: 2.26
 */
_GLIB_EXTERN GDateTime *g_date_time_add_weeks(GDateTime *datetime, gint weeks);
/**
 * g_date_time_add_days:
 * @datetime: a #GDateTime.
 * @days: the number of days.
 *
 * Returns a new #GDateTime with @days added.
 *
 * DTK uses fixed 24-hour day spans and does not model daylight saving transitions.
 *
 * Returns: (transfer full nullable): a newly allocated #GDateTime.
 *
 * Since: 2.26
 */
_GLIB_EXTERN GDateTime *g_date_time_add_days(GDateTime *datetime, gint days);
/**
 * g_date_time_add_hours:
 * @datetime: a #GDateTime.
 * @hours: the number of hours.
 *
 * Returns a new #GDateTime with @hours added.
 *
 * Returns: (transfer full nullable): a newly allocated #GDateTime.
 *
 * Since: 2.26
 */
_GLIB_EXTERN GDateTime *g_date_time_add_hours(GDateTime *datetime, gint hours);
/**
 * g_date_time_add_minutes:
 * @datetime: a #GDateTime.
 * @minutes: the number of minutes.
 *
 * Returns a new #GDateTime with @minutes added.
 *
 * Returns: (transfer full nullable): a newly allocated #GDateTime.
 *
 * Since: 2.26
 */
_GLIB_EXTERN GDateTime *g_date_time_add_minutes(GDateTime *datetime, gint minutes);
/**
 * g_date_time_add_seconds:
 * @datetime: a #GDateTime.
 * @seconds: the number of seconds to add.
 *
 * Returns a new #GDateTime with @seconds added.
 *
 * Returns: (transfer full nullable): a newly allocated #GDateTime.
 *
 * Since: 2.26
 */
_GLIB_EXTERN GDateTime *g_date_time_add_seconds(GDateTime *datetime, gdouble seconds);
/**
 * g_date_time_compare:
 * @dt1: the dt1.
 * @dt2: the dt2.
 *
 * Compares two #GDateTime values.
 *
 * Returns: a negative, zero or positive comparison result.
 *
 * Since: 2.26
 */
_GLIB_EXTERN gint g_date_time_compare(gconstpointer dt1, gconstpointer dt2);
/**
 * g_date_time_difference:
 * @end: return location for the end pointer, or %NULL.
 * @begin: a #GDateTime.
 *
 * Returns the time span from @begin to @end.
 *
 * Returns: the time span in microseconds.
 *
 * Since: 2.26
 */
_GLIB_EXTERN GTimeSpan g_date_time_difference(GDateTime *end, GDateTime *begin);
/**
 * g_date_time_hash:
 * @datetime: a #GDateTime.
 *
 * Hashes @datetime.
 *
 * Returns: the hash value.
 *
 * Since: 2.26
 */
_GLIB_EXTERN guint g_date_time_hash(gconstpointer datetime);
/**
 * g_date_time_equal:
 * @dt1: the dt1.
 * @dt2: the dt2.
 *
 * Checks whether two #GDateTime values represent the same instant.
 *
 * Returns: %TRUE if the values represent the same instant.
 *
 * Since: 2.26
 */
_GLIB_EXTERN gboolean g_date_time_equal(gconstpointer dt1, gconstpointer dt2);
/**
 * g_date_time_get_ymd:
 * @datetime: a #GDateTime.
 * @year: (out) (optional) (nullable) (transfer full): return location for the year, or %NULL.
 * @month: (out) (optional) (nullable) (transfer full): return location for the month, or %NULL.
 * @day: (out) (optional) (nullable) (transfer full): return location for the day, or %NULL.
 *
 * Retrieves the year, month and day of @datetime.
 *
 * Since: 2.26
 */
_GLIB_EXTERN void g_date_time_get_ymd(GDateTime *datetime, gint *year, gint *month, gint *day);
/**
 * g_date_time_get_year:
 * @datetime: a #GDateTime.
 *
 * Returns the year of @datetime.
 *
 * Returns: the year.
 *
 * Since: 2.26
 */
_GLIB_EXTERN gint g_date_time_get_year(GDateTime *datetime);
/**
 * g_date_time_get_month:
 * @datetime: a #GDateTime.
 *
 * Returns the month of @datetime (1-12).
 *
 * Returns: the month.
 *
 * Since: 2.26
 */
_GLIB_EXTERN gint g_date_time_get_month(GDateTime *datetime);
/**
 * g_date_time_get_day_of_month:
 * @datetime: a #GDateTime.
 *
 * Returns the day of the month of @datetime.
 *
 * Returns: the day of the month.
 *
 * Since: 2.26
 */
_GLIB_EXTERN gint g_date_time_get_day_of_month(GDateTime *datetime);
/**
 * g_date_time_get_week_of_year:
 * @datetime: a #GDateTime.
 *
 * Returns the ISO week number of @datetime.
 *
 * Returns: the week number.
 *
 * Since: 2.26
 */
_GLIB_EXTERN gint g_date_time_get_week_of_year(GDateTime *datetime);
/**
 * g_date_time_get_week_numbering_year:
 * @datetime: a #GDateTime.
 *
 * Returns the ISO week-numbering year of @datetime.
 *
 * Returns: the week-numbering year.
 *
 * Since: 2.26
 */
_GLIB_EXTERN gint g_date_time_get_week_numbering_year(GDateTime *datetime);
/**
 * g_date_time_get_day_of_week:
 * @datetime: a #GDateTime.
 *
 * Returns the day of the week of @datetime (1-7).
 *
 * Returns: the day of the week.
 *
 * Since: 2.26
 */
_GLIB_EXTERN gint g_date_time_get_day_of_week(GDateTime *datetime);
/**
 * g_date_time_get_day_of_year:
 * @datetime: a #GDateTime.
 *
 * Returns the day of the year of @datetime.
 *
 * Returns: the day of the year.
 *
 * Since: 2.26
 */
_GLIB_EXTERN gint g_date_time_get_day_of_year(GDateTime *datetime);
/**
 * g_date_time_get_hour:
 * @datetime: a #GDateTime.
 *
 * Returns the hour of @datetime.
 *
 * Returns: the hour.
 *
 * Since: 2.26
 */
_GLIB_EXTERN gint g_date_time_get_hour(GDateTime *datetime);
/**
 * g_date_time_get_minute:
 * @datetime: a #GDateTime.
 *
 * Returns the minute of @datetime.
 *
 * Returns: the minute.
 *
 * Since: 2.26
 */
_GLIB_EXTERN gint g_date_time_get_minute(GDateTime *datetime);
/**
 * g_date_time_get_second:
 * @datetime: a #GDateTime.
 *
 * Returns the second of @datetime.
 *
 * Returns: the second.
 *
 * Since: 2.26
 */
_GLIB_EXTERN gint g_date_time_get_second(GDateTime *datetime);
/**
 * g_date_time_get_microsecond:
 * @datetime: a #GDateTime.
 *
 * Returns the microsecond of @datetime.
 *
 * Returns: the microsecond.
 *
 * Since: 2.26
 */
_GLIB_EXTERN gint g_date_time_get_microsecond(GDateTime *datetime);
/**
 * g_date_time_get_seconds:
 * @datetime: a #GDateTime.
 *
 * Returns the seconds component of @datetime including fractions.
 *
 * Returns: the seconds including fractional part.
 *
 * Since: 2.26
 */
_GLIB_EXTERN gdouble g_date_time_get_seconds(GDateTime *datetime);
/**
 * g_date_time_to_unix:
 * @datetime: a #GDateTime.
 *
 * Returns @datetime as Unix time in seconds.
 *
 * Returns: the Unix timestamp in seconds.
 *
 * Since: 2.26
 */
_GLIB_EXTERN gint64 g_date_time_to_unix(GDateTime *datetime);
/**
 * g_date_time_to_unix_usec:
 * @datetime: a #GDateTime.
 *
 * Returns @datetime as Unix time in microseconds.
 *
 * Returns: the Unix timestamp in microseconds.
 *
 * Since: 2.80
 */
_GLIB_EXTERN gint64 g_date_time_to_unix_usec(GDateTime *datetime);
/**
 * g_date_time_get_utc_offset:
 * @datetime: a #GDateTime.
 *
 * Returns the UTC offset of @datetime.
 *
 * Returns: the UTC offset in microseconds.
 *
 * Since: 2.26
 */
_GLIB_EXTERN GTimeSpan g_date_time_get_utc_offset(GDateTime *datetime);
/**
 * g_date_time_get_timezone_abbreviation:
 * @datetime: a #GDateTime.
 *
 * Returns the time zone abbreviation of @datetime.
 *
 * Returns: (transfer none): the time zone abbreviation.
 *
 * Since: 2.26
 */
_GLIB_EXTERN const gchar *g_date_time_get_timezone_abbreviation(GDateTime *datetime);
/**
 * g_date_time_is_daylight_savings:
 * @datetime: a #GDateTime.
 *
 * Checks whether @datetime is in daylight saving time.
 *
 * Returns: %TRUE if daylight saving time is active.
 *
 * Since: 2.26
 */
_GLIB_EXTERN gboolean g_date_time_is_daylight_savings(GDateTime *datetime);
/**
 * g_date_time_to_local:
 * @datetime: a #GDateTime.
 *
 * Returns a copy of @datetime in the local time zone.
 *
 * Returns: (transfer full nullable): a newly allocated #GDateTime in local time.
 *
 * Since: 2.26
 */
_GLIB_EXTERN GDateTime *g_date_time_to_local(GDateTime *datetime);
/**
 * g_date_time_to_utc:
 * @datetime: a #GDateTime.
 *
 * Returns a copy of @datetime in UTC.
 *
 * Returns: (transfer full nullable): a newly allocated #GDateTime in UTC.
 *
 * Since: 2.26
 */
_GLIB_EXTERN GDateTime *g_date_time_to_utc(GDateTime *datetime);
/**
 * g_date_time_format:
 * @datetime: a #GDateTime.
 * @format: a printf-style format string.
 *
 * Formats @datetime according to @format.
 *
 * Returns: (transfer full nullable): a newly allocated formatted string.
 *
 * Since: 2.26
 */
_GLIB_EXTERN gchar *g_date_time_format(GDateTime *datetime, const gchar *format) G_GNUC_MALLOC;
/**
 * g_date_time_format_iso8601:
 * @datetime: a #GDateTime.
 *
 * Formats @datetime as an ISO-8601 string.
 *
 * Returns: (transfer full nullable): a newly allocated ISO-8601 string.
 *
 * Since: 2.62
 */
_GLIB_EXTERN gchar *g_date_time_format_iso8601(GDateTime *datetime) G_GNUC_MALLOC;

/* ================================================================== */
/**
 * SECTION:glib-regex
 * @title: Regular Expressions
 * @short_description: POSIX ERE regular expression matching
 *
 * GRegex is backed by POSIX extended regular expressions. PCRE-specific features such as lookaround, named groups and \p{} character classes are not supported.
 */
/* GRegex subset (POSIX ERE backed)                                    */
/* ================================================================== */
/**
 * GRegex:
 *
 * A compiled regular expression.
 */
typedef struct _GRegex GRegex;
/**
 * GMatchInfo:
 *
 * Match information for a regular expression match.
 */
typedef struct _GMatchInfo GMatchInfo;
/**
 * GRegexError:
 * @G_REGEX_ERROR_COMPILE: The regular expression failed to compile.
 * @G_REGEX_ERROR_OPTIMIZE: The regular expression failed to optimize.
 * @G_REGEX_ERROR_REPLACE: The replacement failed.
 * @G_REGEX_ERROR_MATCH: Matching failed.
 * @G_REGEX_ERROR_INTERNAL: An internal regex error occurred.
 *
 * Error codes returned by #GRegex operations.
 */
typedef enum {
	G_REGEX_ERROR_COMPILE = 0,
	G_REGEX_ERROR_OPTIMIZE,
	G_REGEX_ERROR_REPLACE,
	G_REGEX_ERROR_MATCH,
	G_REGEX_ERROR_INTERNAL
} GRegexError;
/**
 * G_REGEX_ERROR:
 *
 * Returns the quark for the regex error domain.
 */
#define G_REGEX_ERROR g_regex_error_quark()
/**
 * GRegexCompileFlags:
 * @G_REGEX_CASELESS: Match case-insensitively.
 * @G_REGEX_MULTILINE: Treat ^ and $ as matching at line boundaries.
 * @G_REGEX_DOTALL: Let . match newline characters.
 * @G_REGEX_EXTENDED: Ignore whitespace and comments in the pattern.
 * @G_REGEX_ANCHORED: Match only at the start of the string.
 * @G_REGEX_DOLLAR_ENDONLY: $ matches only at the end of the string.
 * @G_REGEX_UNGREEDY: Invert quantifier greediness.
 * @G_REGEX_RAW: Disable UTF-8 handling.
 * @G_REGEX_NO_AUTO_CAPTURE: Disable implicit capturing groups.
 * @G_REGEX_OPTIMIZE: Request pattern optimization.
 * @G_REGEX_FIRSTLINE: Restrict matching to the first line.
 * @G_REGEX_DUPNAMES: Allow duplicate group names.
 * @G_REGEX_NEWLINE_CR: Treat carriage return as a newline.
 * @G_REGEX_NEWLINE_LF: Treat line feed as a newline.
 * @G_REGEX_NEWLINE_CRLF: Treat CRLF as a newline.
 * @G_REGEX_NEWLINE_ANY: Treat any newline convention as a newline.
 * @G_REGEX_NEWLINE_ANYCRLF: Treat CR, LF or CRLF as a newline.
 *
 * Flags controlling compilation of a #GRegex.
 */
typedef enum {
	G_REGEX_CASELESS = 1 << 0,
	G_REGEX_MULTILINE = 1 << 1,
	G_REGEX_DOTALL = 1 << 2,
	G_REGEX_EXTENDED = 1 << 3,
	G_REGEX_ANCHORED = 1 << 4,
	G_REGEX_DOLLAR_ENDONLY = 1 << 5,
	G_REGEX_UNGREEDY = 1 << 9,
	G_REGEX_RAW = 1 << 11,
	G_REGEX_NO_AUTO_CAPTURE = 1 << 12,
	G_REGEX_OPTIMIZE = 1 << 13,
	G_REGEX_FIRSTLINE = 1 << 18,
	G_REGEX_DUPNAMES = 1 << 19,
	G_REGEX_NEWLINE_CR = 1 << 20,
	G_REGEX_NEWLINE_LF = 1 << 21,
	G_REGEX_NEWLINE_CRLF = G_REGEX_NEWLINE_CR | G_REGEX_NEWLINE_LF,
	G_REGEX_NEWLINE_ANY = 1 << 22,
	G_REGEX_NEWLINE_ANYCRLF = G_REGEX_NEWLINE_CR | G_REGEX_NEWLINE_ANY
} GRegexCompileFlags;
/**
 * GRegexMatchFlags:
 * @G_REGEX_MATCH_ANCHORED: Match only at the start position.
 * @G_REGEX_MATCH_NOTBOL: Do not treat the start of the string as beginning of line.
 * @G_REGEX_MATCH_NOTEOL: Do not treat the end of the string as end of line.
 * @G_REGEX_MATCH_NOTEMPTY: Do not match an empty string.
 * @G_REGEX_MATCH_PARTIAL: Allow partial matching.
 * @G_REGEX_MATCH_NEWLINE_CR: Treat carriage return as a newline.
 * @G_REGEX_MATCH_NEWLINE_LF: Treat line feed as a newline.
 * @G_REGEX_MATCH_NEWLINE_CRLF: Treat CRLF as a newline.
 * @G_REGEX_MATCH_NEWLINE_ANY: Treat any newline convention as a newline.
 * @G_REGEX_MATCH_NEWLINE_ANYCRLF: Treat CR, LF or CRLF as a newline.
 *
 * Flags controlling matching of a #GRegex.
 */
typedef enum {
	G_REGEX_MATCH_ANCHORED = 1 << 4,
	G_REGEX_MATCH_NOTBOL = 1 << 7,
	G_REGEX_MATCH_NOTEOL = 1 << 8,
	G_REGEX_MATCH_NOTEMPTY = 1 << 10,
	G_REGEX_MATCH_PARTIAL = 1 << 15,
	G_REGEX_MATCH_NEWLINE_CR = 1 << 20,
	G_REGEX_MATCH_NEWLINE_LF = 1 << 21,
	G_REGEX_MATCH_NEWLINE_CRLF = G_REGEX_MATCH_NEWLINE_CR | G_REGEX_MATCH_NEWLINE_LF,
	G_REGEX_MATCH_NEWLINE_ANY = 1 << 22,
	G_REGEX_MATCH_NEWLINE_ANYCRLF = G_REGEX_MATCH_NEWLINE_CR | G_REGEX_MATCH_NEWLINE_ANY
} GRegexMatchFlags;
/**
 * g_regex_error_quark:
 *
 * Returns the #GQuark for the regular expression error domain.
 *
 * Returns: the #GQuark for the regex error domain.
 */
_GLIB_EXTERN GQuark g_regex_error_quark(void);
/**
 * g_regex_new:
 * @pattern: the regular expression pattern.
 * @compile_options: a set of #GRegexCompileFlags.
 * @match_options: a set of #GRegexMatchFlags.
 * @error: (out) (nullable): return location for a #GError, or %NULL.
 *
 * Compiles a regular expression.
 *
 * DTK uses POSIX extended regular expressions; PCRE features such as lookaround, named groups and \p classes are not available.
 *
 * Returns: (transfer full nullable): a newly allocated #GRegex, or %NULL on error.
 *
 * Since: 2.14
 */
_GLIB_EXTERN GRegex *g_regex_new(const gchar *pattern, GRegexCompileFlags compile_options,
				 GRegexMatchFlags match_options, GError **error);
/**
 * g_regex_ref:
 * @regex: a #GRegex.
 *
 * Increments the reference count of @regex.
 *
 * Returns: (transfer full): @regex.
 *
 * Since: 2.14
 */
_GLIB_EXTERN GRegex *g_regex_ref(GRegex *regex);
/**
 * g_regex_unref:
 * @regex: a #GRegex.
 *
 * Decrements the reference count of @regex and frees it at zero.
 *
 * Since: 2.14
 */
_GLIB_EXTERN void g_regex_unref(GRegex *regex);
/**
 * g_regex_get_pattern:
 * @regex: a #GRegex.
 *
 * Returns the pattern string of @regex.
 *
 * Returns: (transfer none): the pattern string.
 *
 * Since: 2.14
 */
_GLIB_EXTERN const gchar *g_regex_get_pattern(const GRegex *regex);
/**
 * g_regex_get_capture_count:
 * @regex: a #GRegex.
 *
 * Returns the number of capturing groups in @regex.
 *
 * Returns: the number of capturing groups.
 *
 * Since: 2.14
 */
_GLIB_EXTERN gint g_regex_get_capture_count(const GRegex *regex);
/**
 * g_regex_escape_string:
 * @string: the string to escape.
 * @length: the length of @string, or -1 for NUL-terminated.
 *
 * Escapes special characters in @string for use in a pattern.
 *
 * Returns: (transfer full): a newly allocated escaped string.
 *
 * Since: 2.14
 */
_GLIB_EXTERN gchar *g_regex_escape_string(const gchar *string, gint length) G_GNUC_MALLOC;
/**
 * g_regex_escape_nul:
 * @string: the string to escape.
 * @length: the length of @string.
 *
 * Escapes a string that may contain NUL bytes for a pattern.
 *
 * Returns: (transfer full): a newly allocated escaped string.
 *
 * Since: 2.30
 */
_GLIB_EXTERN gchar *g_regex_escape_nul(const gchar *string, gint length) G_GNUC_MALLOC;
/**
 * g_regex_match_simple:
 * @pattern: the regular expression pattern.
 * @string: a string.
 * @compile_options: a set of #GRegexCompileFlags.
 * @match_options: a set of #GRegexMatchFlags.
 *
 * Checks whether @pattern matches @string.
 *
 * Returns: %TRUE if @pattern matches @string.
 *
 * Since: 2.14
 */
_GLIB_EXTERN gboolean g_regex_match_simple(const gchar *pattern, const gchar *string,
					   GRegexCompileFlags compile_options,
					   GRegexMatchFlags match_options);
/**
 * g_regex_match:
 * @regex: a #GRegex.
 * @string: the string to match.
 * @match_options: a set of #GRegexMatchFlags.
 * @match_info: (out) (optional) (nullable) (transfer full): return location for a #GMatchInfo, or %NULL.
 *
 * Matches @regex against @string.
 *
 * Returns: %TRUE if the match succeeded.
 *
 * Since: 2.14
 */
_GLIB_EXTERN gboolean g_regex_match(const GRegex *regex, const gchar *string,
				    GRegexMatchFlags match_options, GMatchInfo **match_info);
/**
 * g_regex_match_full:
 * @regex: a #GRegex.
 * @string: the string to match.
 * @string_len: the length of @string, or -1 for NUL-terminated.
 * @start_position: the byte offset at which to start matching.
 * @match_options: a #GRegexMatchFlags.
 * @match_info: (out) (optional) (nullable) (transfer full): return location for a #GMatchInfo, or %NULL.
 * @error: (out) (nullable): return location for a #GError, or %NULL.
 *
 * Matches @regex against a substring of @string.
 *
 * Returns: %TRUE if the match succeeded.
 *
 * Since: 2.14
 */
_GLIB_EXTERN gboolean g_regex_match_full(const GRegex *regex, const gchar *string,
					 gssize string_len, gint start_position,
					 GRegexMatchFlags match_options,
					 GMatchInfo **match_info, GError **error);
/**
 * g_regex_split_simple:
 * @pattern: the regular expression pattern.
 * @string: a string.
 * @compile_options: a set of #GRegexCompileFlags.
 * @match_options: a set of #GRegexMatchFlags.
 *
 * Splits @string at matches of @pattern.
 *
 * Returns: (transfer full): a newly allocated string array.
 *
 * Since: 2.14
 */
_GLIB_EXTERN gchar **g_regex_split_simple(const gchar *pattern, const gchar *string,
					  GRegexCompileFlags compile_options,
					  GRegexMatchFlags match_options);
/**
 * g_regex_split:
 * @regex: a #GRegex.
 * @string: the string to split.
 * @match_options: a set of #GRegexMatchFlags.
 *
 * Splits @string at matches of @regex.
 *
 * Returns: (transfer full): a newly allocated string array.
 *
 * Since: 2.14
 */
_GLIB_EXTERN gchar **g_regex_split(const GRegex *regex, const gchar *string,
				   GRegexMatchFlags match_options);
/**
 * g_regex_split_full:
 * @regex: a #GRegex.
 * @string: the string to split.
 * @string_len: the length of @string, or -1 for NUL-terminated.
 * @start_position: the byte offset at which to start splitting.
 * @match_options: a set of #GRegexMatchFlags.
 * @max_tokens: the maximum number of tokens to split into, or -1 for no limit.
 * @error: (out) (nullable): return location for a #GError, or %NULL.
 *
 * Splits @string at matches of @regex with limits.
 *
 * Returns: (transfer full): a newly allocated string array.
 *
 * Since: 2.14
 */
_GLIB_EXTERN gchar **g_regex_split_full(const GRegex *regex, const gchar *string,
					gssize string_len, gint start_position,
					GRegexMatchFlags match_options, gint max_tokens,
					GError **error);
/**
 * g_regex_replace:
 * @regex: a #GRegex.
 * @string: the string to replace in.
 * @string_len: the length of @string, or -1 for NUL-terminated.
 * @start_position: the byte offset at which to start replacing.
 * @replacement: a string.
 * @match_options: a set of #GRegexMatchFlags.
 * @error: (out) (nullable): return location for a #GError, or %NULL.
 *
 * Replaces matches of @regex in @string.
 *
 * Returns: (transfer full): a newly allocated replaced string, or %NULL.
 *
 * Since: 2.14
 */
_GLIB_EXTERN gchar *g_regex_replace(const GRegex *regex, const gchar *string,
				    gssize string_len, gint start_position,
				    const gchar *replacement, GRegexMatchFlags match_options,
				    GError **error) G_GNUC_MALLOC;
/**
 * g_regex_replace_literal:
 * @regex: a #GRegex.
 * @string: the string to replace in.
 * @string_len: the length of @string, or -1 for NUL-terminated.
 * @start_position: the byte offset at which to start replacing.
 * @replacement: a string.
 * @match_options: a set of #GRegexMatchFlags.
 * @error: (out) (nullable): return location for a #GError, or %NULL.
 *
 * Replaces matches of @regex in @string literally.
 *
 * Returns: (transfer full): a newly allocated replaced string, or %NULL.
 *
 * Since: 2.14
 */
_GLIB_EXTERN gchar *g_regex_replace_literal(const GRegex *regex, const gchar *string,
					    gssize string_len, gint start_position,
					    const gchar *replacement,
					    GRegexMatchFlags match_options,
					    GError **error) G_GNUC_MALLOC;
/**
 * g_match_info_get_regex:
 * @match_info: a #GMatchInfo.
 *
 * Returns the #GRegex associated with @match_info.
 *
 * Returns: (transfer none): the #GRegex.
 *
 * Since: 2.14
 */
_GLIB_EXTERN GRegex *g_match_info_get_regex(const GMatchInfo *match_info);
/**
 * g_match_info_get_string:
 * @match_info: a #GMatchInfo.
 *
 * Returns the string being matched.
 *
 * Returns: (transfer none): the matched string.
 *
 * Since: 2.14
 */
_GLIB_EXTERN const gchar *g_match_info_get_string(const GMatchInfo *match_info);
/**
 * g_match_info_ref:
 * @match_info: a #GMatchInfo.
 *
 * Increments the reference count of @match_info.
 *
 * Returns: (transfer full): @match_info.
 *
 * Since: 2.30
 */
_GLIB_EXTERN GMatchInfo *g_match_info_ref(GMatchInfo *match_info);
/**
 * g_match_info_unref:
 * @match_info: a #GMatchInfo.
 *
 * Decrements the reference count of @match_info and frees it at zero.
 *
 * Since: 2.30
 */
_GLIB_EXTERN void g_match_info_unref(GMatchInfo *match_info);
/**
 * g_match_info_free:
 * @match_info: (nullable): a #GMatchInfo.
 *
 * Frees @match_info.
 *
 * Since: 2.14
 */
_GLIB_EXTERN void g_match_info_free(GMatchInfo *match_info);
/**
 * g_match_info_next:
 * @match_info: a #GMatchInfo.
 * @error: (out) (nullable): return location for a #GError, or %NULL.
 *
 * Advances @match_info to the next match.
 *
 * Returns: %TRUE if there is another match.
 *
 * Since: 2.14
 */
_GLIB_EXTERN gboolean g_match_info_next(GMatchInfo *match_info, GError **error);
/**
 * g_match_info_matches:
 * @match_info: a #GMatchInfo.
 *
 * Checks whether @match_info represents a successful match.
 *
 * Returns: %TRUE if the match succeeded.
 *
 * Since: 2.14
 */
_GLIB_EXTERN gboolean g_match_info_matches(const GMatchInfo *match_info);
/**
 * g_match_info_get_match_count:
 * @match_info: a #GMatchInfo.
 *
 * Returns the number of matched substrings.
 *
 * Returns: the number of matched groups.
 *
 * Since: 2.14
 */
_GLIB_EXTERN gint g_match_info_get_match_count(const GMatchInfo *match_info);
/**
 * g_match_info_is_partial_match:
 * @match_info: a #GMatchInfo.
 *
 * Checks whether @match_info is a partial match.
 *
 * Returns: %TRUE if the match is partial.
 *
 * Since: 2.14
 */
_GLIB_EXTERN gboolean g_match_info_is_partial_match(const GMatchInfo *match_info);
/**
 * g_match_info_fetch:
 * @match_info: a #GMatchInfo.
 * @match_num: the match number of.
 *
 * Returns the text of capture group @match_num.
 *
 * Returns: (transfer full nullable): a newly allocated string, or %NULL.
 *
 * Since: 2.14
 */
_GLIB_EXTERN gchar *g_match_info_fetch(const GMatchInfo *match_info, gint match_num)
	G_GNUC_MALLOC;
/**
 * g_match_info_fetch_pos:
 * @match_info: a #GMatchInfo.
 * @match_num: the match number of.
 * @start_pos: (out) (optional) (nullable) (transfer full): return location for the start position, or %NULL.
 * @end_pos: (out) (optional) (nullable) (transfer full): return location for the end position, or %NULL.
 *
 * Returns the start and end positions of capture group @match_num.
 *
 * Returns: %TRUE if the group matched.
 *
 * Since: 2.14
 */
_GLIB_EXTERN gboolean g_match_info_fetch_pos(const GMatchInfo *match_info, gint match_num,
					     gint *start_pos, gint *end_pos);
/**
 * g_match_info_fetch_all:
 * @match_info: a #GMatchInfo.
 *
 * Returns all capture groups as a newly allocated string array.
 *
 * Returns: (transfer full): a newly allocated string array.
 *
 * Since: 2.14
 */
_GLIB_EXTERN gchar **g_match_info_fetch_all(const GMatchInfo *match_info);

/**
 * g_strv_contains:
 * @strv: a %NULL-terminated string array.
 * @str: a string, or %NULL.
 *
 * Checks whether @strv contains @str.
 *
 * Returns: `TRUE` if the condition holds, `FALSE` otherwise.
 *
 * Since: 2.44
 */
_GLIB_EXTERN gboolean g_strv_contains(const gchar *const *strv, const gchar *str);
/**
 * g_strv_equal:
 * @strv1: a %NULL-terminated string array.
 * @strv2: a %NULL-terminated string array.
 *
 * Checks whether two %NULL-terminated string arrays are equal.
 *
 * Returns: `TRUE` if the condition holds, `FALSE` otherwise.
 *
 * Since: 2.60
 */
_GLIB_EXTERN gboolean g_strv_equal(const gchar *const *strv1, const gchar *const *strv2);

/**
 * SECTION:glib-markup
 * @title: Simple XML-like Markup
 * @short_description: GMarkup parser, escaping and attribute collection
 *
 * DTK implements the GMarkup XML-like parser and its escaping and attribute
 * collection helpers. The parser supports elements, attributes, entity and
 * character references, comments, processing instructions, CDATA sections,
 * DOCTYPE declarations and incremental chunked input. It is an XML-like
 * parser intended for simple documents such as GtkBuilder templates and SVG
 * resources, not a validating XML processor.
 */
/**
 * GMarkupError:
 * @G_MARKUP_ERROR_BAD_UTF8: text being parsed was not valid UTF-8
 * @G_MARKUP_ERROR_EMPTY: document contained nothing, or only whitespace
 * @G_MARKUP_ERROR_PARSE: document was ill-formed
 * @G_MARKUP_ERROR_UNKNOWN_ELEMENT: error should be set by #GMarkupParser callbacks; element wasn't known
 * @G_MARKUP_ERROR_UNKNOWN_ATTRIBUTE: error should be set by #GMarkupParser callbacks; attribute wasn't known
 * @G_MARKUP_ERROR_INVALID_CONTENT: error should be set by #GMarkupParser callbacks; content was invalid
 * @G_MARKUP_ERROR_MISSING_ATTRIBUTE: error should be set by #GMarkupParser callbacks; a required attribute was missing
 *
 * Error codes returned by markup parsing.
 */
typedef enum {
	G_MARKUP_ERROR_BAD_UTF8,
	G_MARKUP_ERROR_EMPTY,
	G_MARKUP_ERROR_PARSE,
	G_MARKUP_ERROR_UNKNOWN_ELEMENT,
	G_MARKUP_ERROR_UNKNOWN_ATTRIBUTE,
	G_MARKUP_ERROR_INVALID_CONTENT,
	G_MARKUP_ERROR_MISSING_ATTRIBUTE
} GMarkupError;

/**
 * G_MARKUP_ERROR:
 *
 * Error domain for markup parsing. Errors in this domain are from
 * #GMarkupError.
 */
#define G_MARKUP_ERROR g_markup_error_quark()

/**
 * g_markup_error_quark:
 *
 * Returns the #GQuark used for #GMarkupError errors.
 *
 * Returns: the #GMarkupError error domain quark.
 */
_GLIB_EXTERN GQuark g_markup_error_quark(void);

/**
 * GMarkupParseFlags:
 * @G_MARKUP_DEFAULT_FLAGS: no special behaviour
 * @G_MARKUP_DO_NOT_USE_THIS_UNSUPPORTED_FLAG: flag that should not be used
 * @G_MARKUP_TREAT_CDATA_AS_TEXT: pass CDATA content to the text callback instead of passthrough
 * @G_MARKUP_PREFIX_ERROR_POSITION: prefix errors set by parser callbacks with position information
 * @G_MARKUP_IGNORE_QUALIFIED: ignore qualified (namespaced) tags and attributes and their contents
 *
 * Flags that affect the behaviour of #GMarkupParseContext.
 */
typedef enum {
	G_MARKUP_DEFAULT_FLAGS = 0,
	G_MARKUP_DO_NOT_USE_THIS_UNSUPPORTED_FLAG = 1 << 0,
	G_MARKUP_TREAT_CDATA_AS_TEXT = 1 << 1,
	G_MARKUP_PREFIX_ERROR_POSITION = 1 << 2,
	G_MARKUP_IGNORE_QUALIFIED = 1 << 3
} GMarkupParseFlags;

/**
 * GMarkupParseContext:
 *
 * A parse context used to parse a stream of markup bytes. See
 * g_markup_parse_context_new() and #GMarkupParser.
 */
typedef struct _GMarkupParseContext GMarkupParseContext;

/**
 * GMarkupParser:
 * @start_element: callback invoked when an opening element tag is seen
 * @end_element: callback invoked when a closing or empty-element tag is seen
 * @text: callback invoked for character data inside an element
 * @passthrough: callback invoked for comments, processing instructions, DOCTYPE declarations and CDATA sections
 * @error: callback invoked when a parse error occurs
 *
 * Callbacks used by #GMarkupParseContext. Any callback other than @error may
 * be %NULL, in which case it is ignored. Callback errors can be reported by
 * setting @error; parsing then stops and the error is propagated.
 */
typedef struct _GMarkupParser {
	void (*start_element)(GMarkupParseContext *context,
			      const gchar *element_name,
			      const gchar **attribute_names,
			      const gchar **attribute_values,
			      gpointer user_data,
			      GError **error);
	void (*end_element)(GMarkupParseContext *context,
			    const gchar *element_name,
			    gpointer user_data,
			    GError **error);
	void (*text)(GMarkupParseContext *context,
		     const gchar *text,
		     gsize text_len,
		     gpointer user_data,
		     GError **error);
	void (*passthrough)(GMarkupParseContext *context,
			    const gchar *passthrough_text,
			    gsize text_len,
			    gpointer user_data,
			    GError **error);
	void (*error)(GMarkupParseContext *context,
		      GError *error,
		      gpointer user_data);
} GMarkupParser;

/**
 * g_markup_parse_context_new:
 * @parser: a #GMarkupParser
 * @flags: one or more #GMarkupParseFlags
 * @user_data: user data passed to parser callbacks
 * @user_data_dnotify: destroy notifier for @user_data, or %NULL
 *
 * Creates a new parse context for incremental markup parsing.
 *
 * Returns: a new #GMarkupParseContext
 */
_GLIB_EXTERN GMarkupParseContext *g_markup_parse_context_new(const GMarkupParser *parser,
							     GMarkupParseFlags flags,
							     gpointer user_data,
							     GDestroyNotify user_data_dnotify);
/**
 * g_markup_parse_context_ref:
 * @context: a #GMarkupParseContext
 *
 * Increases the reference count of @context.
 *
 * Returns: the same @context
 *
 * Since: 2.36
 */
_GLIB_EXTERN GMarkupParseContext *g_markup_parse_context_ref(GMarkupParseContext *context);
/**
 * g_markup_parse_context_unref:
 * @context: a #GMarkupParseContext
 *
 * Decreases the reference count of @context and frees it when it reaches zero.
 *
 * Since: 2.36
 */
_GLIB_EXTERN void g_markup_parse_context_unref(GMarkupParseContext *context);
/**
 * g_markup_parse_context_free:
 * @context: a #GMarkupParseContext
 *
 * Frees a #GMarkupParseContext and its associated data.
 */
_GLIB_EXTERN void g_markup_parse_context_free(GMarkupParseContext *context);
/**
 * g_markup_parse_context_parse:
 * @context: a #GMarkupParseContext
 * @text: chunk of markup text
 * @text_len: length of @text in bytes, or -1 if nul-terminated
 * @error: return location for a #GError, or %NULL
 *
 * Feeds a chunk of markup data to the parser. Data may be split at arbitrary
 * byte boundaries across calls. Once an error occurs the context cannot be
 * used further.
 *
 * Returns: %TRUE on success, %FALSE if an error occurred
 */
_GLIB_EXTERN gboolean g_markup_parse_context_parse(GMarkupParseContext *context,
						    const gchar *text,
						    gssize text_len,
						    GError **error);
/**
 * g_markup_parse_context_push:
 * @context: a #GMarkupParseContext
 * @parser: a #GMarkupParser to redirect markup to
 * @user_data: user data for @parser callbacks
 *
 * Temporarily redirects markup parsing to a sub-parser. Must be called from a
 * start_element callback and matched with g_markup_parse_context_pop().
 *
 * Since: 2.18
 */
_GLIB_EXTERN void g_markup_parse_context_push(GMarkupParseContext *context,
					       const GMarkupParser *parser,
					       gpointer user_data);
/**
 * g_markup_parse_context_pop:
 * @context: a #GMarkupParseContext
 *
 * Completes a sub-parser redirection pushed with g_markup_parse_context_push().
 *
 * Returns: the user data passed to the matching push
 *
 * Since: 2.18
 */
_GLIB_EXTERN gpointer g_markup_parse_context_pop(GMarkupParseContext *context);
/**
 * g_markup_parse_context_end_parse:
 * @context: a #GMarkupParseContext
 * @error: return location for a #GError, or %NULL
 *
 * Signals that all markup data has been fed to the parser and validates that
 * the document is complete.
 *
 * Returns: %TRUE if the document is complete, %FALSE otherwise
 */
_GLIB_EXTERN gboolean g_markup_parse_context_end_parse(GMarkupParseContext *context,
							GError **error);
/**
 * g_markup_parse_context_get_element:
 * @context: a #GMarkupParseContext
 *
 * Returns the name of the currently open element.
 *
 * Returns: (nullable): the current element name, or %NULL
 *
 * Since: 2.2
 */
_GLIB_EXTERN const gchar *g_markup_parse_context_get_element(GMarkupParseContext *context);
/**
 * g_markup_parse_context_get_element_stack:
 * @context: a #GMarkupParseContext
 *
 * Returns the stack of currently open element names, most recent first.
 *
 * Returns: (element-type utf8) (transfer none): the element stack
 *
 * Since: 2.16
 */
_GLIB_EXTERN const GSList *g_markup_parse_context_get_element_stack(GMarkupParseContext *context);
/**
 * g_markup_parse_context_get_position:
 * @context: a #GMarkupParseContext
 * @line_number: (out) (optional): return location for the line number
 * @char_number: (out) (optional): return location for the character number
 *
 * Retrieves the current line and character position for error reporting.
 */
_GLIB_EXTERN void g_markup_parse_context_get_position(GMarkupParseContext *context,
						       gint *line_number,
						       gint *char_number);
/**
 * g_markup_parse_context_get_offset:
 * @context: a #GMarkupParseContext
 *
 * Retrieves the current byte offset from the start of the document.
 *
 * Returns: the byte offset
 *
 * Since: 2.88
 */
_GLIB_EXTERN gsize g_markup_parse_context_get_offset(GMarkupParseContext *context);
/**
 * g_markup_parse_context_get_tag_start:
 * @context: a #GMarkupParseContext
 * @line_number: (out): return location for the tag start line
 * @char_number: (out): return location for the tag start character
 * @offset: (out): return location for the tag start byte offset
 *
 * Retrieves the start position of the current start or end tag from within a
 * start_element or end_element callback.
 *
 * Since: 2.88
 */
_GLIB_EXTERN void g_markup_parse_context_get_tag_start(GMarkupParseContext *context,
							gsize *line_number,
							gsize *char_number,
							gsize *offset);
/**
 * g_markup_parse_context_get_attribute_position:
 * @context: a #GMarkupParseContext
 * @attr: index of the attribute assignment
 * @start_lines: (out) (optional): start line
 * @start_chars: (out) (optional): start character
 * @start_offset: (out) (optional): start byte offset
 * @end_lines: (out) (optional): end line
 * @end_chars: (out) (optional): end character
 * @end_offset: (out) (optional): end byte offset
 *
 * Retrieves the start and end positions of an attribute assignment from
 * within a start_element callback.
 *
 * Since: 2.90
 */
_GLIB_EXTERN void g_markup_parse_context_get_attribute_position(GMarkupParseContext *context,
								 unsigned int attr,
								 size_t *start_lines,
								 size_t *start_chars,
								 size_t *start_offset,
								 size_t *end_lines,
								 size_t *end_chars,
								 size_t *end_offset);
/**
 * g_markup_parse_context_get_user_data:
 * @context: a #GMarkupParseContext
 *
 * Returns the user data associated with @context.
 *
 * Returns: the current user data pointer
 *
 * Since: 2.18
 */
_GLIB_EXTERN gpointer g_markup_parse_context_get_user_data(GMarkupParseContext *context);
/**
 * g_markup_escape_text:
 * @text: some valid UTF-8 text
 * @length: length of @text in bytes, or -1 if nul-terminated
 *
 * Escapes text so the markup parser will parse it verbatim, replacing
 * markup characters with entities and escaping disallowed XML control
 * characters as hexadecimal character references.
 *
 * Returns: (transfer full) (nullable): a newly allocated escaped string
 */
_GLIB_EXTERN gchar *g_markup_escape_text(const gchar *text, gssize length) G_GNUC_MALLOC;
/**
 * g_markup_printf_escaped:
 * @format: a printf-style format string
 * @...: arguments for @format
 *
 * Formats arguments according to @format, escaping string and character
 * arguments like g_markup_escape_text().
 *
 * Returns: (transfer full): a newly allocated escaped string
 *
 * Since: 2.4
 */
_GLIB_EXTERN gchar *g_markup_printf_escaped(const char *format, ...) G_GNUC_PRINTF(1, 2) G_GNUC_MALLOC;
/**
 * g_markup_vprintf_escaped:
 * @format: a printf-style format string
 * @args: variable argument list for @format
 *
 * Formats arguments according to @format, escaping string and character
 * arguments like g_markup_escape_text().
 *
 * Returns: (transfer full): a newly allocated escaped string
 *
 * Since: 2.4
 */
_GLIB_EXTERN gchar *g_markup_vprintf_escaped(const char *format, va_list args) G_GNUC_PRINTF(1, 0) G_GNUC_MALLOC;
/**
 * GMarkupCollectType:
 * @G_MARKUP_COLLECT_INVALID: terminate the list of attributes
 * @G_MARKUP_COLLECT_STRING: store the const string pointer directly (const char **)
 * @G_MARKUP_COLLECT_STRDUP: store a newly allocated string copy (char **)
 * @G_MARKUP_COLLECT_BOOLEAN: parse and store a boolean (gboolean *)
 * @G_MARKUP_COLLECT_TRISTATE: parse a boolean, storing -1 when missing (gboolean *)
 * @G_MARKUP_COLLECT_OPTIONAL: allow the attribute to be absent
 *
 * A mixed enum and flags field describing how g_markup_collect_attributes()
 * should collect an attribute.
 */
typedef enum {
	G_MARKUP_COLLECT_INVALID,
	G_MARKUP_COLLECT_STRING,
	G_MARKUP_COLLECT_STRDUP,
	G_MARKUP_COLLECT_BOOLEAN,
	G_MARKUP_COLLECT_TRISTATE,
	G_MARKUP_COLLECT_OPTIONAL = (1 << 16)
} GMarkupCollectType;
/**
 * g_markup_collect_attributes:
 * @element_name: the current element name
 * @attribute_names: attribute names from start_element
 * @attribute_values: attribute values from start_element
 * @error: return location for a #GError, or %NULL
 * @first_type: type of the first attribute to collect
 * @first_attr: name of the first attribute to collect
 * @...: storage pointers and further type/name pairs ending with %G_MARKUP_COLLECT_INVALID
 *
 * Collects attributes of an element from a start_element callback, reporting
 * missing, unknown and duplicate attributes as well as invalid boolean values.
 *
 * Returns: %TRUE on success, %FALSE if an error was set
 *
 * Since: 2.16
 */
_GLIB_EXTERN gboolean g_markup_collect_attributes(const gchar *element_name,
						   const gchar **attribute_names,
						   const gchar **attribute_values,
						   GError **error,
						   GMarkupCollectType first_type,
						   const gchar *first_attr,
						   ...);

/* Autoptr for common GLib types (upstream glib-autocleanups.h subset). */
G_DEFINE_AUTOPTR_CLEANUP_FUNC(GError, g_error_free)
G_DEFINE_AUTOPTR_CLEANUP_FUNC(GString, g_string_free_autoptr)
G_DEFINE_AUTOPTR_CLEANUP_FUNC(GBytes, g_bytes_unref)
G_DEFINE_AUTOPTR_CLEANUP_FUNC(GArray, g_array_unref)
G_DEFINE_AUTOPTR_CLEANUP_FUNC(GPtrArray, g_ptr_array_unref)
G_DEFINE_AUTOPTR_CLEANUP_FUNC(GByteArray, g_byte_array_unref)
G_DEFINE_AUTOPTR_CLEANUP_FUNC(GHashTable, g_hash_table_unref)
G_DEFINE_AUTOPTR_CLEANUP_FUNC(GMainContext, g_main_context_unref)
G_DEFINE_AUTOPTR_CLEANUP_FUNC(GMainLoop, g_main_loop_unref)
G_DEFINE_AUTOPTR_CLEANUP_FUNC(GSource, g_source_unref)
G_DEFINE_AUTOPTR_CLEANUP_FUNC(GThread, g_thread_unref)
G_DEFINE_AUTOPTR_CLEANUP_FUNC(GMutex, g_mutex_clear)
G_DEFINE_AUTOPTR_CLEANUP_FUNC(GRecMutex, g_rec_mutex_clear)
G_DEFINE_AUTOPTR_CLEANUP_FUNC(GRWLock, g_rw_lock_clear)
G_DEFINE_AUTOPTR_CLEANUP_FUNC(GCond, g_cond_clear)
G_DEFINE_AUTOPTR_CLEANUP_FUNC(GAsyncQueue, g_async_queue_unref)
G_DEFINE_AUTOPTR_CLEANUP_FUNC(GVariant, g_variant_unref)
G_DEFINE_AUTOPTR_CLEANUP_FUNC(GVariantType, g_variant_type_free)
G_DEFINE_AUTOPTR_CLEANUP_FUNC(GVariantDict, g_variant_dict_unref)
G_DEFINE_AUTOPTR_CLEANUP_FUNC(GVariantIter, g_variant_iter_free)
G_DEFINE_AUTO_CLEANUP_CLEAR_FUNC(GVariantDict, g_variant_dict_clear)
G_DEFINE_AUTOPTR_CLEANUP_FUNC(GVariantBuilder, g_variant_builder_unref)
G_DEFINE_AUTO_CLEANUP_CLEAR_FUNC(GVariantBuilder, g_variant_builder_clear)
G_DEFINE_AUTOPTR_CLEANUP_FUNC(GDateTime, g_date_time_unref)
G_DEFINE_AUTOPTR_CLEANUP_FUNC(GRegex, g_regex_unref)
G_DEFINE_AUTOPTR_CLEANUP_FUNC(GMatchInfo, g_match_info_unref)
G_DEFINE_AUTOPTR_CLEANUP_FUNC(GKeyFile, g_key_file_unref)
G_DEFINE_AUTOPTR_CLEANUP_FUNC(GOptionContext, g_option_context_free)
G_DEFINE_AUTOPTR_CLEANUP_FUNC(GChecksum, g_checksum_free)
G_DEFINE_AUTOPTR_CLEANUP_FUNC(GDir, g_dir_close)
G_DEFINE_AUTOPTR_CLEANUP_FUNC(GMarkupParseContext, g_markup_parse_context_unref)

#ifndef G_MODULE_SUFFIX
#define G_MODULE_SUFFIX "so"
#endif
#ifndef g_newa
#define g_newa(struct_type, n_structs) \
	((struct_type *)__builtin_alloca(sizeof(struct_type) * (gsize)(n_structs)))
#endif

/* GSequence subset */
typedef struct _GSequence GSequence;
typedef struct _GSequenceNode GSequenceIter;
_GLIB_EXTERN GSequence *g_sequence_new(GDestroyNotify data_destroy);
_GLIB_EXTERN void g_sequence_free(GSequence *seq);
_GLIB_EXTERN gint g_sequence_get_length(GSequence *seq);
_GLIB_EXTERN GSequenceIter *g_sequence_get_iter_at_pos(GSequence *seq, gint pos);
_GLIB_EXTERN gboolean g_sequence_iter_is_end(GSequenceIter *iter);
_GLIB_EXTERN gpointer g_sequence_get(GSequenceIter *iter);
_GLIB_EXTERN gint g_sequence_iter_get_position(GSequenceIter *iter);
_GLIB_EXTERN GSequenceIter *g_sequence_lookup(GSequence *seq, gpointer data,
					      GCompareDataFunc cmp_func, gpointer user_data);
_GLIB_EXTERN GSequenceIter *g_sequence_insert_sorted(GSequence *seq, gpointer data,
						     GCompareDataFunc cmp_func,
						     gpointer user_data);
_GLIB_EXTERN void g_sequence_remove(GSequenceIter *iter);

#ifndef G_APPROX_VALUE
#define G_APPROX_VALUE(a, b, epsilon) \
	(((a) > (b) ? (a) - (b) : (b) - (a)) < (epsilon))
#endif

#include <glib-extra.h>

#endif /* __DTK_GLIB_H__ */

