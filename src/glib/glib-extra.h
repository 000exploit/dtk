/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* Additional GLib APIs (libsoup/GIO compatibility surface). Included from glib.h. */
#ifndef __DTK_GLIB_EXTRA_H__
#define __DTK_GLIB_EXTRA_H__

#include <glib.h>
#include <inttypes.h>
#include <limits.h>
#include <float.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <signal.h>
#include <fcntl.h>
#include <errno.h>
#include <locale.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <time.h>

#if defined(__unix__) || defined(__linux__) || defined(__APPLE__)
#ifndef G_OS_UNIX
#define G_OS_UNIX 1
#endif
#endif
#ifndef G_HAVE_ISO_VARARGS
#define G_HAVE_ISO_VARARGS 1
#endif
#ifndef G_HAVE_GNUC_VARARGS
#define G_HAVE_GNUC_VARARGS 1
#endif
#ifndef G_GNUC_FALLTHROUGH
#define G_GNUC_FALLTHROUGH __attribute__((__fallthrough__))
#endif
#ifndef G_GNUC_FORMAT
#define G_GNUC_FORMAT(fmt) __attribute__((__format_arg__(fmt)))
#endif
#undef g_atomic_int_compare_and_exchange
#define g_atomic_int_compare_and_exchange(atomic, oldval, newval) \
	({ gint _dtk_oldval = (gint)(oldval); \
	   __atomic_compare_exchange_n((atomic), &_dtk_oldval, (gint)(newval), FALSE, \
				       __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST); })
#undef g_atomic_pointer_compare_and_exchange
#define g_atomic_pointer_compare_and_exchange(atomic, oldval, newval) \
	({ gpointer _dtk_oldval = (gpointer)(oldval); \
	   __atomic_compare_exchange_n((atomic), &_dtk_oldval, (gpointer)(newval), FALSE, \
				       __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST); })

G_BEGIN_DECLS

/* --- additional format and limit macros --- */
#define G_STRLOC __FILE__ ":" G_STRINGIFY(__LINE__)
#define G_USEC_PER_SEC 1000000
#ifndef G_SOURCE_FUNC
/**
 * G_SOURCE_FUNC:
 * @f: a function pointer
 *
 * Casts a function pointer to #GSourceFunc without a compiler warning.
 */
#define G_SOURCE_FUNC(f) ((GSourceFunc) (void (*)(void)) (f))
#endif
#define G_DIR_SEPARATOR '/'
#define G_DIR_SEPARATOR_S "/"
#define G_SEARCHPATH_SEPARATOR ':'
#define G_SEARCHPATH_SEPARATOR_S ":"
#define G_IS_DIR_SEPARATOR(c) ((c) == G_DIR_SEPARATOR || (c) == '/')
#ifndef G_LITTLE_ENDIAN
#define G_LITTLE_ENDIAN 1234
#define G_BIG_ENDIAN 4321
#if defined(__BYTE_ORDER__) && __BYTE_ORDER__ == __ORDER_BIG_ENDIAN__
#define G_BYTE_ORDER G_BIG_ENDIAN
#else
#define G_BYTE_ORDER G_LITTLE_ENDIAN
#endif
#endif
#if G_BYTE_ORDER == G_LITTLE_ENDIAN
#define GUINT16_TO_LE(val) ((guint16)(val))
#define GUINT16_FROM_LE(val) ((guint16)(val))
#define GUINT16_TO_BE(val) ((guint16)__builtin_bswap16((guint16)(val)))
#define GUINT16_FROM_BE(val) ((guint16)__builtin_bswap16((guint16)(val)))
#define GUINT32_TO_LE(val) ((guint32)(val))
#define GUINT32_FROM_LE(val) ((guint32)(val))
#define GUINT32_TO_BE(val) ((guint32)__builtin_bswap32((guint32)(val)))
#define GUINT32_FROM_BE(val) ((guint32)__builtin_bswap32((guint32)(val)))
#define GUINT64_TO_LE(val) ((guint64)(val))
#define GUINT64_FROM_LE(val) ((guint64)(val))
#define GUINT64_TO_BE(val) ((guint64)__builtin_bswap64((guint64)(val)))
#define GUINT64_FROM_BE(val) ((guint64)__builtin_bswap64((guint64)(val)))
#define GUINT_TO_LE(val) ((guint)(val))
#define GUINT_FROM_LE(val) ((guint)(val))
#define GUINT_TO_BE(val) ((guint)__builtin_bswap32((guint)(val)))
#define GUINT_FROM_BE(val) ((guint)__builtin_bswap32((guint)(val)))
#define GINT64_TO_LE(val) ((gint64)(val))
#define GINT64_FROM_LE(val) ((gint64)(val))
#define GINT64_TO_BE(val) ((gint64)__builtin_bswap64((guint64)(val)))
#define GINT64_FROM_BE(val) ((gint64)__builtin_bswap64((guint64)(val)))
#define GINT_TO_LE(val) ((gint)(val))
#define GINT_FROM_LE(val) ((gint)(val))
#else
#define GUINT16_TO_LE(val) ((guint16)__builtin_bswap16((guint16)(val)))
#define GUINT16_FROM_LE(val) ((guint16)__builtin_bswap16((guint16)(val)))
#define GUINT16_TO_BE(val) ((guint16)(val))
#define GUINT16_FROM_BE(val) ((guint16)(val))
#define GUINT32_TO_LE(val) ((guint32)__builtin_bswap32((guint32)(val)))
#define GUINT32_FROM_LE(val) ((guint32)__builtin_bswap32((guint32)(val)))
#define GUINT32_TO_BE(val) ((guint32)(val))
#define GUINT32_FROM_BE(val) ((guint32)(val))
#define GUINT64_TO_LE(val) ((guint64)__builtin_bswap64((guint64)(val)))
#define GUINT64_FROM_LE(val) ((guint64)__builtin_bswap64((guint64)(val)))
#define GUINT64_TO_BE(val) ((guint64)(val))
#define GUINT64_FROM_BE(val) ((guint64)(val))
#define GUINT_TO_LE(val) ((guint)__builtin_bswap32((guint)(val)))
#define GUINT_FROM_LE(val) ((guint)__builtin_bswap32((guint)(val)))
#define GUINT_TO_BE(val) ((guint)(val))
#define GUINT_FROM_BE(val) ((guint)(val))
#define GINT64_TO_LE(val) ((gint64)__builtin_bswap64((guint64)(val)))
#define GINT64_FROM_LE(val) ((gint64)__builtin_bswap64((guint64)(val)))
#define GINT64_TO_BE(val) ((gint64)(val))
#define GINT64_FROM_BE(val) ((gint64)(val))
#define GINT_TO_LE(val) ((gint)(val))
#define GINT_FROM_LE(val) ((gint)(val))
#endif
#define GUINT16_SWAP_LE_BE(val) ((guint16)__builtin_bswap16((guint16)(val)))
#define GUINT32_SWAP_LE_BE(val) ((guint32)__builtin_bswap32((guint32)(val)))
#define GUINT64_SWAP_LE_BE(val) ((guint64)__builtin_bswap64((guint64)(val)))
#ifndef g_ntohs
#define g_ntohs(val) (GUINT16_FROM_BE(val))
#define g_htons(val) (GUINT16_TO_BE(val))
#define g_ntohl(val) (GUINT32_FROM_BE(val))
#define g_htonl(val) (GUINT32_TO_BE(val))
#endif
#ifndef MIN
#define MIN(a, b) (((a) < (b)) ? (a) : (b))
#endif
#ifndef MAX
#define MAX(a, b) (((a) > (b)) ? (a) : (b))
#endif
#ifndef ABS
#define ABS(x) (((x) < 0) ? -(x) : (x))
#endif
#ifndef CLAMP
#define CLAMP(x, low, high) (((x) > (high)) ? (high) : (((x) < (low)) ? (low) : (x)))
#endif

#ifndef G_MAXUINT8
#define G_MAXUINT8 ((guint8)0xff)
#endif
#ifndef G_MAXUINT16
#define G_MAXUINT16 ((guint16)0xffff)
#endif
#ifndef G_MAXUINT32
#define G_MAXUINT32 ((guint32)0xffffffffu)
#endif
#ifndef G_MAXINT8
#define G_MAXINT8 ((gint8)0x7f)
#endif
#ifndef G_MININT8
#define G_MININT8 ((gint8)(-128))
#endif
#ifndef G_MAXINT16
#define G_MAXINT16 ((gint16)0x7fff)
#endif
#ifndef G_MININT16
#define G_MININT16 ((gint16)(-32768))
#endif
#ifndef G_MAXINT32
#define G_MAXINT32 INT32_MAX
#endif
#ifndef G_MININT32
#define G_MININT32 INT32_MIN
#endif
#ifndef G_MAXUINT64
#define G_MAXUINT64 UINT64_MAX
#endif

#ifndef G_GINT64_FORMAT
#define G_GINT64_FORMAT PRId64
#endif
#ifndef G_GUINT64_FORMAT
#define G_GUINT64_FORMAT PRIu64
#endif
#ifndef G_GINT32_FORMAT
#define G_GINT32_FORMAT PRId32
#endif
#ifndef G_GUINT32_FORMAT
#define G_GUINT32_FORMAT PRIu32
#endif
#ifndef G_GINT16_FORMAT
#define G_GINT16_FORMAT "d"
#endif
#ifndef G_GUINT16_FORMAT
#define G_GUINT16_FORMAT "u"
#endif
#ifndef G_GOFFSET_FORMAT
#define G_GOFFSET_FORMAT PRId64
#endif
#ifndef G_GSSIZE_FORMAT
#define G_GSSIZE_FORMAT "zd"
#endif
#ifndef G_GSIZE_FORMAT
#define G_GSIZE_FORMAT "zu"
#endif
#ifndef G_GINT64_MODIFIER
#define G_GINT64_MODIFIER "l"
#endif
#ifndef G_GUINT64_MODIFIER
#define G_GUINT64_MODIFIER "l"
#endif
#ifndef G_GSIZE_MODIFIER
#define G_GSIZE_MODIFIER "z"
#endif

#ifndef G_ENCODE_VERSION
#define G_ENCODE_VERSION(major, minor) (((major) << 16) | ((minor) << 8))
#endif
#ifndef GLIB_MAJOR_VERSION
#define GLIB_MAJOR_VERSION 2
#define GLIB_MINOR_VERSION 90
#define GLIB_MICRO_VERSION 0
#endif
#ifndef GLIB_CHECK_VERSION
#define GLIB_CHECK_VERSION(major, minor, micro) \
	(G_ENCODE_VERSION(GLIB_MAJOR_VERSION, GLIB_MINOR_VERSION) >= \
	 G_ENCODE_VERSION((major), (minor)))
#endif
#ifndef GLIB_VERSION_2_2
#define GLIB_VERSION_2_2 G_ENCODE_VERSION(2, 2)
#endif
#ifndef GLIB_VERSION_2_4
#define GLIB_VERSION_2_4 G_ENCODE_VERSION(2, 4)
#endif
#ifndef GLIB_VERSION_2_6
#define GLIB_VERSION_2_6 G_ENCODE_VERSION(2, 6)
#endif
#ifndef GLIB_VERSION_2_8
#define GLIB_VERSION_2_8 G_ENCODE_VERSION(2, 8)
#endif
#ifndef GLIB_VERSION_2_10
#define GLIB_VERSION_2_10 G_ENCODE_VERSION(2, 10)
#endif
#ifndef GLIB_VERSION_2_12
#define GLIB_VERSION_2_12 G_ENCODE_VERSION(2, 12)
#endif
#ifndef GLIB_VERSION_2_14
#define GLIB_VERSION_2_14 G_ENCODE_VERSION(2, 14)
#endif
#ifndef GLIB_VERSION_2_16
#define GLIB_VERSION_2_16 G_ENCODE_VERSION(2, 16)
#endif
#ifndef GLIB_VERSION_2_18
#define GLIB_VERSION_2_18 G_ENCODE_VERSION(2, 18)
#endif
#ifndef GLIB_VERSION_2_20
#define GLIB_VERSION_2_20 G_ENCODE_VERSION(2, 20)
#endif
#ifndef GLIB_VERSION_2_22
#define GLIB_VERSION_2_22 G_ENCODE_VERSION(2, 22)
#endif
#ifndef GLIB_VERSION_2_24
#define GLIB_VERSION_2_24 G_ENCODE_VERSION(2, 24)
#endif
#ifndef GLIB_VERSION_2_26
#define GLIB_VERSION_2_26 G_ENCODE_VERSION(2, 26)
#endif
#ifndef GLIB_VERSION_2_28
#define GLIB_VERSION_2_28 G_ENCODE_VERSION(2, 28)
#endif
#ifndef GLIB_VERSION_2_30
#define GLIB_VERSION_2_30 G_ENCODE_VERSION(2, 30)
#endif
#ifndef GLIB_VERSION_2_32
#define GLIB_VERSION_2_32 G_ENCODE_VERSION(2, 32)
#endif
#ifndef GLIB_VERSION_2_34
#define GLIB_VERSION_2_34 G_ENCODE_VERSION(2, 34)
#endif
#ifndef GLIB_VERSION_2_36
#define GLIB_VERSION_2_36 G_ENCODE_VERSION(2, 36)
#endif
#ifndef GLIB_VERSION_2_38
#define GLIB_VERSION_2_38 G_ENCODE_VERSION(2, 38)
#endif
#ifndef GLIB_VERSION_2_40
#define GLIB_VERSION_2_40 G_ENCODE_VERSION(2, 40)
#endif
#ifndef GLIB_VERSION_2_42
#define GLIB_VERSION_2_42 G_ENCODE_VERSION(2, 42)
#endif
#ifndef GLIB_VERSION_2_44
#define GLIB_VERSION_2_44 G_ENCODE_VERSION(2, 44)
#endif
#ifndef GLIB_VERSION_2_46
#define GLIB_VERSION_2_46 G_ENCODE_VERSION(2, 46)
#endif
#ifndef GLIB_VERSION_2_48
#define GLIB_VERSION_2_48 G_ENCODE_VERSION(2, 48)
#endif
#ifndef GLIB_VERSION_2_50
#define GLIB_VERSION_2_50 G_ENCODE_VERSION(2, 50)
#endif
#ifndef GLIB_VERSION_2_52
#define GLIB_VERSION_2_52 G_ENCODE_VERSION(2, 52)
#endif
#ifndef GLIB_VERSION_2_54
#define GLIB_VERSION_2_54 G_ENCODE_VERSION(2, 54)
#endif
#ifndef GLIB_VERSION_2_56
#define GLIB_VERSION_2_56 G_ENCODE_VERSION(2, 56)
#endif
#ifndef GLIB_VERSION_2_58
#define GLIB_VERSION_2_58 G_ENCODE_VERSION(2, 58)
#endif
#ifndef GLIB_VERSION_2_60
#define GLIB_VERSION_2_60 G_ENCODE_VERSION(2, 60)
#endif
#ifndef GLIB_VERSION_2_62
#define GLIB_VERSION_2_62 G_ENCODE_VERSION(2, 62)
#endif
#ifndef GLIB_VERSION_2_64
#define GLIB_VERSION_2_64 G_ENCODE_VERSION(2, 64)
#endif
#ifndef GLIB_VERSION_2_66
#define GLIB_VERSION_2_66 G_ENCODE_VERSION(2, 66)
#endif
#ifndef GLIB_VERSION_2_68
#define GLIB_VERSION_2_68 G_ENCODE_VERSION(2, 68)
#endif
#ifndef GLIB_VERSION_2_70
#define GLIB_VERSION_2_70 G_ENCODE_VERSION(2, 70)
#endif
#ifndef GLIB_VERSION_2_72
#define GLIB_VERSION_2_72 G_ENCODE_VERSION(2, 72)
#endif
#ifndef GLIB_VERSION_2_74
#define GLIB_VERSION_2_74 G_ENCODE_VERSION(2, 74)
#endif
#ifndef GLIB_VERSION_2_76
#define GLIB_VERSION_2_76 G_ENCODE_VERSION(2, 76)
#endif
#ifndef GLIB_VERSION_2_78
#define GLIB_VERSION_2_78 G_ENCODE_VERSION(2, 78)
#endif
#ifndef GLIB_VERSION_2_80
#define GLIB_VERSION_2_80 G_ENCODE_VERSION(2, 80)
#endif
#ifndef GLIB_VERSION_2_82
#define GLIB_VERSION_2_82 G_ENCODE_VERSION(2, 82)
#endif
#ifndef GLIB_VERSION_2_84
#define GLIB_VERSION_2_84 G_ENCODE_VERSION(2, 84)
#endif
#ifndef GLIB_VERSION_2_86
#define GLIB_VERSION_2_86 G_ENCODE_VERSION(2, 86)
#endif
#ifndef GLIB_VERSION_2_88
#define GLIB_VERSION_2_88 G_ENCODE_VERSION(2, 88)
#endif
#ifndef GLIB_VERSION_2_90
#define GLIB_VERSION_2_90 G_ENCODE_VERSION(2, 90)
#endif
#ifndef GLIB_VERSION_CUR_STABLE
#define GLIB_VERSION_CUR_STABLE GLIB_VERSION_2_90
#endif
#ifndef GLIB_VERSION_PREV_STABLE
#define GLIB_VERSION_PREV_STABLE GLIB_VERSION_2_88
#endif
#ifndef GLIB_VERSION_OLD_STABLE
#define GLIB_VERSION_OLD_STABLE GLIB_VERSION_2_86
#endif
#ifndef GLIB_VERSION_MIN_REQUIRED
#define GLIB_VERSION_MIN_REQUIRED GLIB_VERSION_2_0
#endif
#ifndef GLIB_VERSION_MAX_ALLOWED
#define GLIB_VERSION_MAX_ALLOWED GLIB_VERSION_CUR_STABLE
#endif
#ifndef GLIB_VERSION_2_0
#define GLIB_VERSION_2_0 G_ENCODE_VERSION(2, 0)
#endif
#ifndef GLIB_SIZEOF_VOID_P
#if defined(__SIZEOF_POINTER__)
#define GLIB_SIZEOF_VOID_P __SIZEOF_POINTER__
#else
#define GLIB_SIZEOF_VOID_P 8
#endif
#endif
#ifndef GLIB_SIZEOF_SIZE_T
#if defined(__SIZEOF_SIZE_T__)
#define GLIB_SIZEOF_SIZE_T __SIZEOF_SIZE_T__
#else
#define GLIB_SIZEOF_SIZE_T 8
#endif
#endif
#ifndef GLIB_SIZEOF_LONG
#if defined(__SIZEOF_LONG__)
#define GLIB_SIZEOF_LONG __SIZEOF_LONG__
#else
#define GLIB_SIZEOF_LONG 8
#endif
#endif
#ifndef G_MAXDOUBLE
#define G_MAXDOUBLE ((gdouble)__DBL_MAX__)
#endif
#ifndef G_MINDOUBLE
#define G_MINDOUBLE ((gdouble)__DBL_MIN__)
#endif
#ifndef G_ASCII_DTOSTR_BUF_SIZE
#define G_ASCII_DTOSTR_BUF_SIZE (29 + 10)
#endif

#ifndef G_GINT64_CONSTANT
#define G_GINT64_CONSTANT(val) ((gint64)(val##LL))
#endif
#ifndef G_GUINT64_CONSTANT
#define G_GUINT64_CONSTANT(val) ((guint64)(val##ULL))
#endif
#ifndef G_GINT16_MODIFIER
#define G_GINT16_MODIFIER "h"
#endif
#ifndef G_GUINT16_MODIFIER
#define G_GUINT16_MODIFIER "hu"
#endif
#ifndef G_GINT32_MODIFIER
#define G_GINT32_MODIFIER ""
#endif
#ifndef G_GUINT32_MODIFIER
#define G_GUINT32_MODIFIER ""
#endif

typedef gchar **GStrv;

/* --- assertion and return helpers missing from the core header --- */
#ifndef g_return_if_reached
#define g_return_if_reached() \
	G_STMT_START { \
		g_warning("%s:%d: should not be reached in %s()", __FILE__, __LINE__, G_STRFUNC); \
		return; \
	} G_STMT_END
#endif
#ifndef g_return_val_if_reached
#define g_return_val_if_reached(val) \
	G_STMT_START { \
		g_warning("%s:%d: should not be reached in %s()", __FILE__, __LINE__, G_STRFUNC); \
		return (val); \
	} G_STMT_END
#endif
#ifndef g_warn_if_reached
#define g_warn_if_reached() \
	G_STMT_START { \
		g_warning("%s:%d: should not be reached in %s()", __FILE__, __LINE__, G_STRFUNC); \
	} G_STMT_END
#endif
#ifndef g_warn_if_fail
#define g_warn_if_fail(expr) \
	G_STMT_START { \
		if (G_UNLIKELY(!(expr))) \
			g_warning("%s:%d: warning: '%s' failed in %s()", __FILE__, __LINE__, \
				  #expr, G_STRFUNC); \
	} G_STMT_END
#endif
#undef G_LOG_LEVEL_ERROR
#undef G_LOG_LEVEL_CRITICAL
#undef G_LOG_LEVEL_WARNING
#undef G_LOG_LEVEL_MESSAGE
#undef G_LOG_LEVEL_INFO
#undef G_LOG_LEVEL_DEBUG
typedef enum {
	G_LOG_FLAG_RECURSION = 1 << 0,
	G_LOG_FLAG_FATAL = 1 << 1,
	G_LOG_LEVEL_ERROR = 1 << 2,
	G_LOG_LEVEL_CRITICAL = 1 << 3,
	G_LOG_LEVEL_WARNING = 1 << 4,
	G_LOG_LEVEL_MESSAGE = 1 << 5,
	G_LOG_LEVEL_INFO = 1 << 6,
	G_LOG_LEVEL_DEBUG = 1 << 7,
	G_LOG_LEVEL_MASK = ~(G_LOG_FLAG_RECURSION | G_LOG_FLAG_FATAL)
} GLogLevelFlags;
_GLIB_EXTERN void g_abort(void) G_GNUC_NORETURN;
_GLIB_EXTERN void g_source_add_child_source(GSource *source, GSource *child_source);
_GLIB_EXTERN void g_source_remove_child_source(GSource *source, GSource *child_source);
_GLIB_EXTERN void g_source_set_dummy_callback(GSource *source);
_GLIB_EXTERN void g_source_set_static_name(GSource *source, const gchar *name);
typedef void (*GLogFunc)(const gchar *log_domain, GLogLevelFlags log_level,
			 const gchar *message, gpointer user_data);
_GLIB_EXTERN guint g_log_set_handler(const gchar *log_domain, GLogLevelFlags log_levels,
				     GLogFunc log_func, gpointer user_data);
_GLIB_EXTERN guint g_log_set_handler_full(const gchar *log_domain, GLogLevelFlags log_levels,
					  GLogFunc log_func, gpointer user_data,
					  GDestroyNotify destroy);
_GLIB_EXTERN void g_log_remove_handler(const gchar *log_domain, guint handler_id);
_GLIB_EXTERN GLogLevelFlags g_log_set_always_fatal(GLogLevelFlags fatal_mask);
_GLIB_EXTERN GLogLevelFlags g_log_set_fatal_mask(const gchar *log_domain,
						 GLogLevelFlags fatal_mask);
_GLIB_EXTERN GLogFunc g_log_set_default_handler(GLogFunc log_func, gpointer user_data);
_GLIB_EXTERN void g_logv(const gchar *log_domain, GLogLevelFlags log_level,
			 const gchar *format, va_list args);
_GLIB_EXTERN void g_logv_error(const gchar *log_domain, GLogLevelFlags log_level,
			       const gchar *format, va_list args);
_GLIB_EXTERN gboolean g_log_writer_default_would_drop(GLogLevelFlags log_level, const gchar *log_domain);

/* --- slice allocator compatibility (plain heap backed) --- */
#define g_slice_alloc(size) g_malloc(size)
#define g_slice_alloc0(size) g_malloc0(size)
#define g_slice_free1(size, mem) g_free(mem)
#define g_slice_free_chain_with_offset(type, mem_chain, next_offset) \
	G_STMT_START { \
		type *_cur = (mem_chain); \
		while (_cur) { \
			type *_next = (type *)G_STRUCT_MEMBER_P(_cur, next_offset); \
			g_free(_cur); \
			_cur = _next; \
		} \
	} G_STMT_END
#define g_slice_new(type) ((type *)g_malloc(sizeof(type)))
#define g_slice_new0(type) ((type *)g_malloc0(sizeof(type)))
#define g_slice_free(type, mem) g_free(mem)

/* --- refcounted slice-like allocation --- */
_GLIB_EXTERN gpointer g_rc_box_alloc(gsize block_size) G_GNUC_MALLOC;
_GLIB_EXTERN gpointer g_rc_box_alloc0(gsize block_size) G_GNUC_MALLOC;
_GLIB_EXTERN gpointer g_rc_box_dup(gsize block_size, gconstpointer mem_block) G_GNUC_MALLOC;
_GLIB_EXTERN gpointer g_rc_box_acquire(gpointer mem_block);
_GLIB_EXTERN void g_rc_box_release(gpointer mem_block);
_GLIB_EXTERN void g_rc_box_release_full(gpointer mem_block, GDestroyNotify clear_func);
_GLIB_EXTERN gsize g_rc_box_get_size(gpointer mem_block);
_GLIB_EXTERN gpointer g_atomic_rc_box_alloc(gsize block_size) G_GNUC_MALLOC;
_GLIB_EXTERN gpointer g_atomic_rc_box_alloc0(gsize block_size) G_GNUC_MALLOC;
_GLIB_EXTERN gpointer g_atomic_rc_box_dup(gsize block_size, gconstpointer mem_block) G_GNUC_MALLOC;
_GLIB_EXTERN gpointer g_atomic_rc_box_acquire(gpointer mem_block);
_GLIB_EXTERN void g_atomic_rc_box_release(gpointer mem_block);
_GLIB_EXTERN void g_atomic_rc_box_release_full(gpointer mem_block, GDestroyNotify clear_func);
_GLIB_EXTERN gsize g_atomic_rc_box_get_size(gpointer mem_block);
#define g_rc_box_new(type) ((type *)g_rc_box_alloc(sizeof(type)))
#define g_rc_box_new0(type) ((type *)g_rc_box_alloc0(sizeof(type)))
#define g_atomic_rc_box_new(type) ((type *)g_atomic_rc_box_alloc(sizeof(type)))
#define g_atomic_rc_box_new0(type) ((type *)g_atomic_rc_box_alloc0(sizeof(type)))
#define g_rc_box_acquire(mem_block) ((glib_typeof(mem_block))(g_rc_box_acquire)(mem_block))
#define g_atomic_rc_box_acquire(mem_block) \
	((glib_typeof(mem_block))(g_atomic_rc_box_acquire)(mem_block))
#define g_rc_box_dup(block_size, mem_block) \
	((glib_typeof(mem_block))(g_rc_box_dup)((block_size), (mem_block)))
#define g_atomic_rc_box_dup(block_size, mem_block) \
	((glib_typeof(mem_block))(g_atomic_rc_box_dup)((block_size), (mem_block)))

/* --- dataset / datalist --- */
typedef struct _GData GData;
typedef void (*GDataForeachFunc)(GQuark key_id, gpointer data, gpointer user_data);
_GLIB_EXTERN void g_datalist_init(GData **datalist);
_GLIB_EXTERN void g_datalist_clear(GData **datalist);
_GLIB_EXTERN gpointer g_datalist_id_get_data(GData **datalist, GQuark key_id);
_GLIB_EXTERN void g_datalist_id_set_data_full(GData **datalist, GQuark key_id,
					     gpointer data, GDestroyNotify destroy_func);
_GLIB_EXTERN gpointer g_datalist_id_remove_no_notify(GData **datalist, GQuark key_id);
_GLIB_EXTERN void g_datalist_foreach(GData **datalist, GDataForeachFunc func, gpointer user_data);
_GLIB_EXTERN void g_dataset_destroy(gconstpointer dataset_location);
_GLIB_EXTERN gpointer g_dataset_id_get_data(gconstpointer dataset_location, GQuark key_id);
_GLIB_EXTERN void g_dataset_id_set_data_full(gconstpointer dataset_location, GQuark key_id,
					     gpointer data, GDestroyNotify destroy_func);
_GLIB_EXTERN gpointer g_dataset_id_remove_no_notify(gconstpointer dataset_location, GQuark key_id);
_GLIB_EXTERN void g_dataset_foreach(gconstpointer dataset_location, GDataForeachFunc func,
				    gpointer user_data);
#define g_datalist_id_set_data(dl, q, d) g_datalist_id_set_data_full((dl), (q), (d), NULL)
#define g_datalist_id_remove_data(dl, q) g_datalist_id_set_data_full((dl), (q), NULL, NULL)
#define g_datalist_set_data_full(dl, k, d, f) \
	g_datalist_id_set_data_full((dl), g_quark_from_string(k), (d), (f))
#define g_datalist_set_data(dl, k, d) g_datalist_id_set_data_full((dl), g_quark_from_string(k), (d), NULL)
#define g_datalist_get_data(dl, k) g_datalist_id_get_data((dl), g_quark_try_string(k))
#define g_datalist_remove_data(dl, k) g_datalist_id_remove_no_notify((dl), g_quark_try_string(k))
#define g_dataset_id_set_data(l, k, d) g_dataset_id_set_data_full((l), (k), (d), NULL)
#define g_dataset_id_remove_data(l, k) g_dataset_id_set_data_full((l), (k), NULL, NULL)
#define g_dataset_get_data(l, k) g_dataset_id_get_data((l), g_quark_try_string(k))
#define g_dataset_set_data_full(l, k, d, f) \
	g_dataset_id_set_data_full((l), g_quark_from_string(k), (d), (f))
#define g_dataset_set_data(l, k, d) g_dataset_id_set_data_full((l), g_quark_from_string(k), (d), NULL)
#define g_dataset_remove_data(l, k) g_dataset_id_remove_no_notify((l), g_quark_try_string(k))

/* --- lists / queues / arrays / hash / bytes helpers --- */
#define g_list_next(list) ((list) ? (list)->next : NULL)
#define g_list_previous(list) ((list) ? (list)->prev : NULL)
#define g_slist_next(slist) ((slist) ? (slist)->next : NULL)
_GLIB_EXTERN GSList *g_slist_sort_with_data(GSList *list, GCompareDataFunc compare_func,
					   gpointer user_data);
_GLIB_EXTERN gboolean g_ptr_array_find_with_equal_func(GPtrArray *haystack, gconstpointer needle,
						       GEqualFunc equal_func, guint *index_);
_GLIB_EXTERN gboolean g_hash_table_add(GHashTable *hash_table, gpointer key);
_GLIB_EXTERN gboolean g_hash_table_steal_extended(GHashTable *hash_table, gconstpointer lookup_key,
						  gpointer *stolen_key, gpointer *stolen_value);
_GLIB_EXTERN GBytes *g_string_free_to_bytes(GString *string);
_GLIB_EXTERN GBytes *g_byte_array_free_to_bytes(GByteArray *array);
_GLIB_EXTERN GByteArray *g_bytes_unref_to_array(GBytes *bytes);
_GLIB_EXTERN void g_queue_init(GQueue *queue);
_GLIB_EXTERN void g_queue_delete_link(GQueue *queue, GList *link_);
_GLIB_EXTERN GList *g_queue_find_custom(GQueue *queue, gconstpointer data, GCompareFunc func);
_GLIB_EXTERN void g_queue_insert_before(GQueue *queue, GList *sibling, gpointer data);
_GLIB_EXTERN void g_queue_insert_sorted(GQueue *queue, gpointer data, GCompareDataFunc func,
					gpointer user_data);
_GLIB_EXTERN GList *g_queue_peek_head_link(GQueue *queue);
_GLIB_EXTERN gboolean g_queue_remove(GQueue *queue, gconstpointer data);
_GLIB_EXTERN void g_queue_sort(GQueue *queue, GCompareDataFunc compare_func, gpointer user_data);
_GLIB_EXTERN void g_queue_clear_full(GQueue *queue, GDestroyNotify free_func);
_GLIB_EXTERN gint g_queue_link_index(GQueue *queue, GList *link_);
_GLIB_EXTERN void g_queue_insert_after(GQueue *queue, GList *sibling, gpointer data);
_GLIB_EXTERN GList *g_queue_find_link(GQueue *queue, gconstpointer data);


/* --- strings, conversion and random --- */
_GLIB_EXTERN gint g_snprintf(gchar *string, gulong n, const gchar *format, ...)
	G_GNUC_PRINTF(3, 4);
_GLIB_EXTERN gint g_vsnprintf(gchar *string, gulong n, const gchar *format, va_list args)
	G_GNUC_PRINTF(3, 0);
_GLIB_EXTERN gint g_printf(const gchar *format, ...) G_GNUC_PRINTF(1, 2);
_GLIB_EXTERN gint g_fprintf(FILE *file, const gchar *format, ...) G_GNUC_PRINTF(2, 3);
_GLIB_EXTERN gint g_sprintf(gchar *string, const gchar *format, ...) G_GNUC_PRINTF(2, 3);
_GLIB_EXTERN gchar *g_strrstr(const gchar *haystack, const gchar *needle);
_GLIB_EXTERN gchar *g_strdelimit(gchar *string, const gchar *delimiters, gchar new_delimiter);
_GLIB_EXTERN gchar *g_utf8_strup(const gchar *str, gssize len) G_GNUC_MALLOC;
_GLIB_EXTERN gchar *g_utf8_strdown(const gchar *str, gssize len) G_GNUC_MALLOC;
/**
 * g_utf8_strrchr:
 * @p: a UTF-8 string
 * @len: maximum bytes to inspect, or -1
 * @c: a Unicode character
 *
 * Finds the last occurrence of @c in @p.
 *
 * Returns: (transfer none) (nullable): pointer to the found character
 */
_GLIB_EXTERN gchar *g_utf8_strrchr(const gchar *p, gssize len, gunichar c);
_GLIB_EXTERN gchar *g_utf8_make_valid(const gchar *str, gssize len) G_GNUC_MALLOC;
_GLIB_EXTERN const gchar *const *g_get_language_names(void);
_GLIB_EXTERN guint32 g_random_int(void);
_GLIB_EXTERN gdouble g_random_double(void);
_GLIB_EXTERN gboolean g_random_boolean(void);
_GLIB_EXTERN guint32 g_random_int_range(gint32 begin, gint32 end);
typedef struct _GRand GRand;
_GLIB_EXTERN GRand *g_rand_new_with_seed(guint32 seed);
_GLIB_EXTERN GRand *g_rand_new_with_seed_array(const guint32 *seed, guint seed_length);
_GLIB_EXTERN GRand *g_rand_new(void);
_GLIB_EXTERN void g_rand_free(GRand *rand_);
_GLIB_EXTERN GRand *g_rand_copy(GRand *rand_);
_GLIB_EXTERN void g_rand_set_seed(GRand *rand_, guint32 seed);
_GLIB_EXTERN void g_rand_set_seed_array(GRand *rand_, const guint32 *seed, guint seed_length);
_GLIB_EXTERN guint32 g_rand_int(GRand *rand_);
_GLIB_EXTERN gint32 g_rand_int_range(GRand *rand_, gint32 begin, gint32 end);
_GLIB_EXTERN gdouble g_rand_double(GRand *rand_);
_GLIB_EXTERN gdouble g_rand_double_range(GRand *rand_, gdouble begin, gdouble end);
#define g_rand_boolean(rand_) ((g_rand_int(rand_) & (1 << 15)) != 0)
_GLIB_EXTERN void g_random_set_seed(guint32 seed);
_GLIB_EXTERN gdouble g_random_double_range(gdouble begin, gdouble end);
_GLIB_EXTERN const gchar *g_dgettext(const gchar *domain, const gchar *msgid) G_GNUC_FORMAT(2);
_GLIB_EXTERN const gchar *g_dpgettext(const gchar *domain, const gchar *msgctxtid,
				      gsize msgctxtid_len) G_GNUC_FORMAT(2);

typedef enum {
	G_CONVERT_ERROR_NO_CONVERSION,
	G_CONVERT_ERROR_ILLEGAL_SEQUENCE,
	G_CONVERT_ERROR_FAILED,
	G_CONVERT_ERROR_PARTIAL_INPUT,
	G_CONVERT_ERROR_BAD_URI,
	G_CONVERT_ERROR_NOT_ABSOLUTE_PATH,
	G_CONVERT_ERROR_NO_MEMORY,
	G_CONVERT_ERROR_EMBEDDED_NUL
} GConvertError;
#define G_CONVERT_ERROR (g_convert_error_quark())
_GLIB_EXTERN GQuark g_convert_error_quark(void);
typedef struct _GIConv *GIConv;
_GLIB_EXTERN GIConv g_iconv_open(const gchar *to_codeset, const gchar *from_codeset);
_GLIB_EXTERN gsize g_iconv(GIConv converter, gchar **inbuf, gsize *inbytes_left,
			   gchar **outbuf, gsize *outbytes_left);
_GLIB_EXTERN gint g_iconv_close(GIConv converter);
_GLIB_EXTERN gchar *g_convert(const gchar *str, gssize len, const gchar *to_codeset,
			      const gchar *from_codeset, gsize *bytes_read,
			      gsize *bytes_written, GError **error) G_GNUC_MALLOC;
_GLIB_EXTERN gchar *g_convert_with_fallback(const gchar *str, gssize len,
					    const gchar *to_codeset, const gchar *from_codeset,
					    const gchar *fallback, gsize *bytes_read,
					    gsize *bytes_written, GError **error)
	G_GNUC_MALLOC;

/* --- base64 incremental and HMAC --- */
_GLIB_EXTERN gsize g_base64_encode_step(const guchar *in, gsize len, gboolean break_lines,
					gchar *out, gint *state, gint *save);
_GLIB_EXTERN gsize g_base64_encode_close(gboolean break_lines, gchar *out, gint *state,
					 gint *save);
_GLIB_EXTERN gsize g_base64_decode_step(const gchar *in, gsize len, guchar *out, gint *state,
					guint *save);
typedef struct _GHmac GHmac;
_GLIB_EXTERN GHmac *g_hmac_new(GChecksumType digest_type, const guchar *key, gsize key_len);
_GLIB_EXTERN GHmac *g_hmac_copy(const GHmac *hmac);
_GLIB_EXTERN GHmac *g_hmac_ref(GHmac *hmac);
_GLIB_EXTERN void g_hmac_unref(GHmac *hmac);
_GLIB_EXTERN void g_hmac_update(GHmac *hmac, const guchar *data, gssize length);
_GLIB_EXTERN const gchar *g_hmac_get_string(GHmac *hmac);
_GLIB_EXTERN void g_hmac_get_digest(GHmac *hmac, guint8 *buffer, gsize *digest_len);
_GLIB_EXTERN gchar *g_compute_hmac_for_data(GChecksumType digest_type, const guchar *key,
					    gsize key_len, const guchar *data, gsize length)
	G_GNUC_MALLOC;
_GLIB_EXTERN gchar *g_compute_hmac_for_string(GChecksumType digest_type, const guchar *key,
					      gsize key_len, const gchar *str, gssize length)
	G_GNUC_MALLOC;
_GLIB_EXTERN gchar *g_compute_hmac_for_bytes(GChecksumType digest_type, GBytes *key,
					     GBytes *data) G_GNUC_MALLOC;

/* --- hostname / IDNA subset --- */
_GLIB_EXTERN gboolean g_hostname_is_non_ascii(const gchar *hostname);
_GLIB_EXTERN gboolean g_hostname_is_ascii_encoded(const gchar *hostname);
_GLIB_EXTERN gboolean g_hostname_is_ip_address(const gchar *hostname);
_GLIB_EXTERN gchar *g_hostname_to_ascii(const gchar *hostname) G_GNUC_MALLOC;
_GLIB_EXTERN gchar *g_hostname_to_unicode(const gchar *hostname) G_GNUC_MALLOC;

/* --- GUri (GLib 2.66 compatible) --- */
typedef struct _GUri GUri;
#define G_URI_RESERVED_CHARS_GENERIC_DELIMITERS ":/?#[]@"
#define G_URI_RESERVED_CHARS_SUBCOMPONENT_DELIMITERS "!$&'()*+,;="
#define G_URI_RESERVED_CHARS_ALLOWED_IN_PATH_ELEMENT G_URI_RESERVED_CHARS_SUBCOMPONENT_DELIMITERS ":@"
#define G_URI_RESERVED_CHARS_ALLOWED_IN_PATH G_URI_RESERVED_CHARS_ALLOWED_IN_PATH_ELEMENT "/"
#define G_URI_RESERVED_CHARS_ALLOWED_IN_USERINFO G_URI_RESERVED_CHARS_SUBCOMPONENT_DELIMITERS ":"
typedef enum {
	G_URI_FLAGS_NONE = 0,
	G_URI_FLAGS_PARSE_RELAXED = 1 << 0,
	G_URI_FLAGS_HAS_PASSWORD = 1 << 1,
	G_URI_FLAGS_HAS_AUTH_PARAMS = 1 << 2,
	G_URI_FLAGS_ENCODED = 1 << 3,
	G_URI_FLAGS_NON_DNS = 1 << 4,
	G_URI_FLAGS_ENCODED_QUERY = 1 << 5,
	G_URI_FLAGS_ENCODED_PATH = 1 << 6,
	G_URI_FLAGS_ENCODED_FRAGMENT = 1 << 7,
	G_URI_FLAGS_SCHEME_NORMALIZE = 1 << 8
} GUriFlags;
typedef enum {
	G_URI_HIDE_NONE = 0,
	G_URI_HIDE_USERINFO = 1 << 0,
	G_URI_HIDE_PASSWORD = 1 << 1,
	G_URI_HIDE_AUTH_PARAMS = 1 << 2,
	G_URI_HIDE_QUERY = 1 << 3,
	G_URI_HIDE_FRAGMENT = 1 << 4
} GUriHideFlags;
typedef enum {
	G_URI_PARAMS_NONE = 0,
	G_URI_PARAMS_CASE_INSENSITIVE = 1 << 0,
	G_URI_PARAMS_WWW_FORM = 1 << 1,
	G_URI_PARAMS_PARSE_RELAXED = 1 << 2
} GUriParamsFlags;
typedef enum {
	G_URI_ERROR_FAILED,
	G_URI_ERROR_BAD_SCHEME,
	G_URI_ERROR_BAD_USER,
	G_URI_ERROR_BAD_PASSWORD,
	G_URI_ERROR_BAD_AUTH_PARAMS,
	G_URI_ERROR_BAD_HOST,
	G_URI_ERROR_BAD_PORT,
	G_URI_ERROR_BAD_PATH,
	G_URI_ERROR_BAD_QUERY,
	G_URI_ERROR_BAD_FRAGMENT
} GUriError;
#define G_URI_ERROR (g_uri_error_quark())
_GLIB_EXTERN GQuark g_uri_error_quark(void);
_GLIB_EXTERN GUri *g_uri_ref(GUri *uri);
_GLIB_EXTERN void g_uri_unref(GUri *uri);
_GLIB_EXTERN gboolean g_uri_split(const gchar *uri_ref, GUriFlags flags, gchar **scheme,
				  gchar **userinfo, gchar **host, gint *port, gchar **path,
				  gchar **query, gchar **fragment, GError **error);
_GLIB_EXTERN gboolean g_uri_split_with_user(const gchar *uri_ref, GUriFlags flags,
					    gchar **scheme, gchar **user, gchar **password,
					    gchar **auth_params, gchar **host, gint *port,
					    gchar **path, gchar **query, gchar **fragment,
					    GError **error);
_GLIB_EXTERN gboolean g_uri_split_network(const gchar *uri_string, GUriFlags flags,
					  gchar **scheme, gchar **host, gint *port,
					  GError **error);
_GLIB_EXTERN gboolean g_uri_is_valid(const gchar *uri_string, GUriFlags flags, GError **error);
_GLIB_EXTERN gchar *g_uri_join(GUriFlags flags, const gchar *scheme, const gchar *userinfo,
			       const gchar *host, gint port, const gchar *path,
			       const gchar *query, const gchar *fragment) G_GNUC_MALLOC;
_GLIB_EXTERN gchar *g_uri_join_with_user(GUriFlags flags, const gchar *scheme, const gchar *user,
					 const gchar *password, const gchar *auth_params,
					 const gchar *host, gint port, const gchar *path,
					 const gchar *query, const gchar *fragment)
	G_GNUC_MALLOC;
_GLIB_EXTERN GUri *g_uri_parse(const gchar *uri_string, GUriFlags flags, GError **error)
	G_GNUC_MALLOC;
_GLIB_EXTERN GUri *g_uri_parse_relative(GUri *base_uri, const gchar *uri_ref,
					GUriFlags flags, GError **error) G_GNUC_MALLOC;
_GLIB_EXTERN gchar *g_uri_resolve_relative(const gchar *base_uri_string, const gchar *uri_ref,
					   GUriFlags flags, GError **error) G_GNUC_MALLOC;
_GLIB_EXTERN GUri *g_uri_build(GUriFlags flags, const gchar *scheme, const gchar *userinfo,
			       const gchar *host, gint port, const gchar *path,
			       const gchar *query, const gchar *fragment) G_GNUC_MALLOC;
_GLIB_EXTERN GUri *g_uri_build_with_user(GUriFlags flags, const gchar *scheme, const gchar *user,
					 const gchar *password, const gchar *auth_params,
					 const gchar *host, gint port, const gchar *path,
					 const gchar *query, const gchar *fragment)
	G_GNUC_MALLOC;
_GLIB_EXTERN char *g_uri_to_string(GUri *uri) G_GNUC_MALLOC;
_GLIB_EXTERN char *g_uri_to_string_partial(GUri *uri, GUriHideFlags flags) G_GNUC_MALLOC;
_GLIB_EXTERN const gchar *g_uri_get_scheme(GUri *uri);
_GLIB_EXTERN const gchar *g_uri_get_userinfo(GUri *uri);
_GLIB_EXTERN const gchar *g_uri_get_user(GUri *uri);
_GLIB_EXTERN const gchar *g_uri_get_password(GUri *uri);
_GLIB_EXTERN const gchar *g_uri_get_auth_params(GUri *uri);
_GLIB_EXTERN const gchar *g_uri_get_host(GUri *uri);
_GLIB_EXTERN gint g_uri_get_port(GUri *uri);
_GLIB_EXTERN const gchar *g_uri_get_path(GUri *uri);
_GLIB_EXTERN const gchar *g_uri_get_query(GUri *uri);
_GLIB_EXTERN const gchar *g_uri_get_fragment(GUri *uri);
_GLIB_EXTERN GUriFlags g_uri_get_flags(GUri *uri);
_GLIB_EXTERN gchar *g_uri_escape_string(const gchar *unescaped,
					const gchar *reserved_chars_allowed,
					gboolean allow_utf8) G_GNUC_MALLOC;
_GLIB_EXTERN gchar *g_uri_unescape_string(const gchar *escaped_string,
					  const gchar *illegal_characters) G_GNUC_MALLOC;
_GLIB_EXTERN gchar *g_uri_unescape_segment(const gchar *escaped_string,
					   const gchar *escaped_string_end,
					   const gchar *illegal_characters) G_GNUC_MALLOC;
_GLIB_EXTERN GBytes *g_uri_unescape_bytes(const gchar *escaped_string, gssize length,
					  const gchar *illegal_characters, GError **error)
	G_GNUC_MALLOC;
_GLIB_EXTERN gchar *g_uri_parse_scheme(const gchar *uri) G_GNUC_MALLOC;
_GLIB_EXTERN const gchar *g_uri_peek_scheme(const gchar *uri);
typedef struct _GUriParamsIter GUriParamsIter;
struct _GUriParamsIter {
	gint dummy0;
	gpointer dummy1;
	gpointer dummy2;
	guint8 dummy3[256];
};
_GLIB_EXTERN GHashTable *g_uri_parse_params(const gchar *params, gssize length,
					    const gchar *separators, GUriParamsFlags flags,
					    GError **error) G_GNUC_MALLOC;
_GLIB_EXTERN void g_uri_params_iter_init(GUriParamsIter *iter, const gchar *params,
					 gssize length, const gchar *separators,
					 GUriParamsFlags flags);
_GLIB_EXTERN gboolean g_uri_params_iter_next(GUriParamsIter *iter, gchar **attribute,
					     gchar **value, GError **error);

/* --- minimal GTimeZone (UTC/fixed offset) --- */
_GLIB_EXTERN GTimeZone *g_time_zone_new_utc(void);
_GLIB_EXTERN GTimeZone *g_time_zone_new_local(void);
_GLIB_EXTERN GTimeZone *g_time_zone_new_offset(gint32 seconds);
_GLIB_EXTERN GTimeZone *g_time_zone_new(const gchar *identifier);
_GLIB_EXTERN GTimeZone *g_time_zone_ref(GTimeZone *tz);
_GLIB_EXTERN void g_time_zone_unref(GTimeZone *tz);
_GLIB_EXTERN gint32 g_time_zone_get_offset(GTimeZone *tz, gint interval);
_GLIB_EXTERN GDateTime *g_date_time_new(GTimeZone *tz, gint year, gint month, gint day,
					gint hour, gint minute, gdouble seconds);

typedef struct _GMappedFile GMappedFile;
_GLIB_EXTERN GMappedFile *g_mapped_file_new(const gchar *filename, gboolean writable, GError **error);
_GLIB_EXTERN GMappedFile *g_mapped_file_new_from_fd(gint fd, gboolean writable, GError **error);
_GLIB_EXTERN gsize g_mapped_file_get_length(GMappedFile *file);
_GLIB_EXTERN gchar *g_mapped_file_get_contents(GMappedFile *file);
_GLIB_EXTERN GBytes *g_mapped_file_get_bytes(GMappedFile *file);
_GLIB_EXTERN GMappedFile *g_mapped_file_ref(GMappedFile *file);
_GLIB_EXTERN void g_mapped_file_unref(GMappedFile *file);
_GLIB_EXTERN void g_mapped_file_free(GMappedFile *file);

_GLIB_EXTERN gboolean g_once_init_enter_compat(volatile void *location);
_GLIB_EXTERN void g_once_init_leave_compat(volatile void *location, gsize result);
#ifndef GLIB_COMPILATION
#define g_once_init_enter(location) g_once_init_enter_compat((volatile void *)(location))
#define g_once_init_leave(location, result) \
	g_once_init_leave_compat((volatile void *)(location), (gsize)(guintptr)(result))
#endif


/* --- GNOME-stack library compatibility additions --- */
/**
 * GDebugKey:
 * @key: the string key
 * @value: the flag value
 *
 * Associates a string with a bit flag for g_parse_debug_string().
 */
typedef struct _GDebugKey GDebugKey;
struct _GDebugKey {
	const gchar *key;
	guint value;
};
_GLIB_EXTERN guint g_parse_debug_string(const gchar *string, const GDebugKey *keys,
					guint nkeys);
_GLIB_EXTERN gchar *g_strescape(const gchar *source, const gchar *exceptions);
_GLIB_EXTERN gchar *g_strnfill(gsize length, gchar fill_char) G_GNUC_MALLOC;
_GLIB_EXTERN gchar *g_ascii_dtostr(gchar *buffer, gint buf_len, gdouble d);
_GLIB_EXTERN gchar *g_ascii_formatd(gchar *buffer, gint buf_len, const gchar *format,
				    gdouble d);

/**
 * GCopyFunc:
 * @src: the source pointer.
 * @data: user data.
 *
 * Copies a value for deep container copies.
 *
 * Returns: the copied value.
 */
typedef gpointer (*GCopyFunc)(gconstpointer src, gpointer data);
_GLIB_EXTERN GList *g_list_copy_deep(GList *list, GCopyFunc func, gpointer user_data);
_GLIB_EXTERN gboolean g_unichar_isprint(gunichar c) G_GNUC_CONST;
/**
 * g_unichar_isgraph:
 * @c: a Unicode character
 *
 * Determines whether @c is a printable character other than space.
 *
 * Returns: %TRUE if @c is graphic
 */
_GLIB_EXTERN gboolean g_unichar_isgraph(gunichar c) G_GNUC_CONST;

typedef gint grefcount;
typedef gint gatomicrefcount;
_GLIB_EXTERN void g_ref_count_init(grefcount *rc);
_GLIB_EXTERN void g_ref_count_inc(grefcount *rc);
_GLIB_EXTERN gboolean g_ref_count_dec(grefcount *rc);
_GLIB_EXTERN gboolean g_ref_count_compare(grefcount *rc, gint val);
_GLIB_EXTERN void g_atomic_ref_count_init(gatomicrefcount *arc);
_GLIB_EXTERN void g_atomic_ref_count_inc(gatomicrefcount *arc);
_GLIB_EXTERN gboolean g_atomic_ref_count_dec(gatomicrefcount *arc);
_GLIB_EXTERN gboolean g_atomic_ref_count_compare(gatomicrefcount *arc, gint val);
#ifndef G_REF_COUNT_INIT
#define G_REF_COUNT_INIT -1
#endif
#ifndef G_ATOMIC_REF_COUNT_INIT
#define G_ATOMIC_REF_COUNT_INIT 1
#endif

_GLIB_EXTERN void g_array_set_clear_func(GArray *array, GDestroyNotify clear_func);
_GLIB_EXTERN void g_ptr_array_set_free_func(GPtrArray *array,
					    GDestroyNotify element_free_func);

#ifndef G_QUEUE_INIT
#define G_QUEUE_INIT { NULL, NULL, 0 }
#endif
_GLIB_EXTERN void g_queue_push_head_link(GQueue *queue, GList *link_);
_GLIB_EXTERN void g_queue_push_tail_link(GQueue *queue, GList *link_);
_GLIB_EXTERN GList *g_queue_pop_head_link(GQueue *queue);
_GLIB_EXTERN GList *g_queue_pop_tail_link(GQueue *queue);
_GLIB_EXTERN void g_queue_unlink(GQueue *queue, GList *link_);

_GLIB_EXTERN GTimeZone *g_time_zone_new_identifier(const gchar *identifier);
_GLIB_EXTERN const gchar *g_time_zone_get_identifier(GTimeZone *tz);
_GLIB_EXTERN GDateTime *g_date_time_add_full(GDateTime *datetime, gint years,
					     gint months, gint days, gint hours,
					     gint minutes, gdouble seconds);
_GLIB_EXTERN gsize g_variant_type_get_string_length(const GVariantType *type)
	G_GNUC_PURE;

static inline gint g_steal_fd(gint *fd_ptr)
{
	gint fd = *fd_ptr;
	*fd_ptr = -1;
	return fd;
}

/* GLib test helper subset */
typedef void (*GTestFunc)(void);
typedef void (*GTestDataFunc)(gconstpointer user_data);
_GLIB_EXTERN void g_test_init(gint *argc, gchar ***argv, ...) G_GNUC_NULL_TERMINATED;
_GLIB_EXTERN void g_test_bug_base(const gchar *uri_pattern);
_GLIB_EXTERN void g_test_add_func(const gchar *testpath, GTestFunc test_func);
_GLIB_EXTERN void g_test_add_data_func(const gchar *testpath, gconstpointer test_data,
				       GTestDataFunc test_func);
_GLIB_EXTERN void g_test_add_data_func_full(const gchar *testpath, gpointer test_data,
					    GTestDataFunc test_func,
					    GDestroyNotify data_free_func);
_GLIB_EXTERN gint g_test_run(void);
_GLIB_EXTERN void g_test_fail(void);
_GLIB_EXTERN gboolean g_test_failed(void);
_GLIB_EXTERN void g_test_skip(const gchar *msg);
_GLIB_EXTERN const gchar *g_test_get_path(void);
_GLIB_EXTERN void g_test_bug(const gchar *bug_uri_snippet);
_GLIB_EXTERN void g_assertion_message(const gchar *domain, const gchar *file, gint line,
				      const gchar *func, const gchar *message)
	G_GNUC_NORETURN;
_GLIB_EXTERN void g_assertion_message_cmpstr(const gchar *domain, const gchar *file,
					     gint line, const gchar *func, const gchar *expr,
					     const gchar *arg1, const gchar *cmp,
					     const gchar *arg2) G_GNUC_NORETURN;
_GLIB_EXTERN void g_assertion_message_cmpstrv(const gchar *domain, const gchar *file,
					      gint line, const gchar *func, const gchar *expr,
					      const gchar *const *arg1,
					      const gchar *const *arg2,
					      gsize first_wrong_idx) G_GNUC_NORETURN;
_GLIB_EXTERN void g_assertion_message_cmpint(const gchar *domain, const gchar *file,
					     gint line, const gchar *func, const gchar *expr,
					     guint64 arg1, const gchar *cmp, guint64 arg2,
					     gchar numtype) G_GNUC_NORETURN;
_GLIB_EXTERN void g_assertion_message_cmpnum(const gchar *domain, const gchar *file,
					     gint line, const gchar *func, const gchar *expr,
					     long double arg1, const gchar *cmp,
					     long double arg2, gchar numtype) G_GNUC_NORETURN;
_GLIB_EXTERN void g_assertion_message_error(const gchar *domain, const gchar *file,
					    gint line, const gchar *func, const gchar *expr,
					    const GError *error, GQuark error_domain,
					    gint error_code) G_GNUC_NORETURN;
_GLIB_EXTERN void g_test_set_nonfatal_assertions(void);
_GLIB_EXTERN gboolean g_test_slow(void);
_GLIB_EXTERN gboolean g_test_thorough(void);
_GLIB_EXTERN gboolean g_test_quick(void);
_GLIB_EXTERN gboolean g_test_perf(void);
_GLIB_EXTERN gboolean g_test_verbose(void);
_GLIB_EXTERN gboolean g_test_quiet(void);
_GLIB_EXTERN gboolean g_test_undefined(void);
_GLIB_EXTERN void g_test_disable_crash_reporting(void);
typedef gint GPid;
_GLIB_EXTERN GSource *g_unix_signal_source_new(gint signum);
_GLIB_EXTERN guint g_unix_signal_add_full(gint priority, gint signum, GSourceFunc function, gpointer user_data, GDestroyNotify notify);
_GLIB_EXTERN guint g_unix_signal_add(gint signum, GSourceFunc function, gpointer user_data);
typedef void (*GChildWatchFunc)(GPid pid, gint wait_status, gpointer user_data);
_GLIB_EXTERN guint g_child_watch_add(GPid pid, GChildWatchFunc function, gpointer data);
_GLIB_EXTERN guint g_child_watch_add_full(gint priority, GPid pid, GChildWatchFunc function,
					  gpointer data, GDestroyNotify notify);
typedef void (*GTestFixtureFunc)(gpointer fixture, gconstpointer user_data);
_GLIB_EXTERN void g_test_add_vtable(const gchar *testpath, gsize data_size,
				    gconstpointer test_data,
				    GTestFixtureFunc data_setup,
				    GTestFixtureFunc data_test,
				    GTestFixtureFunc data_teardown);
typedef struct GTestCase GTestCase;
typedef struct GTestSuite GTestSuite;
typedef enum {
	G_TEST_TRAP_DEFAULT = 0,
	G_TEST_TRAP_SILENCE_STDOUT = 1 << 7,
	G_TEST_TRAP_SILENCE_STDERR = 1 << 8,
	G_TEST_TRAP_INHERIT_STDIN = 1 << 9
} GTestTrapFlags;
_GLIB_EXTERN GTestCase *g_test_create_case(const char *test_name, gsize data_size,
					   gconstpointer test_data,
					   GTestFixtureFunc data_setup,
					   GTestFixtureFunc data_test,
					   GTestFixtureFunc data_teardown);
_GLIB_EXTERN GTestSuite *g_test_create_suite(const char *suite_name);
_GLIB_EXTERN GTestSuite *g_test_get_root(void);
_GLIB_EXTERN void g_test_suite_add(GTestSuite *suite, GTestCase *test_case);
_GLIB_EXTERN void g_test_suite_add_suite(GTestSuite *suite, GTestSuite *nestedsuite);
_GLIB_EXTERN int g_test_run_suite(GTestSuite *suite);
_GLIB_EXTERN void g_test_case_free(GTestCase *test_case);
_GLIB_EXTERN void g_test_suite_free(GTestSuite *suite);
_GLIB_EXTERN gboolean g_test_trap_fork(guint64 usec_timeout, GTestTrapFlags test_trap_flags);
_GLIB_EXTERN gboolean g_test_trap_has_passed(void);
_GLIB_EXTERN gboolean g_test_trap_has_skipped(void);
_GLIB_EXTERN gboolean g_test_trap_reached_timeout(void);
_GLIB_EXTERN guint32 g_test_rand_int(void);
_GLIB_EXTERN gint32 g_test_rand_int_range(gint32 begin, gint32 end);
_GLIB_EXTERN double g_test_rand_double(void);
_GLIB_EXTERN double g_test_rand_double_range(double range_start, double range_end);

_GLIB_EXTERN gint g_vprintf(const gchar *format, va_list args) G_GNUC_PRINTF(1, 0);
/**
 * g_vfprintf:
 * @file: the stream to write to
 * @format: a printf-style format string
 * @args: arguments for @format
 *
 * Prints formatted output to a file stream from a va_list.
 *
 * Returns: number of bytes written
 */
_GLIB_EXTERN gint g_vfprintf(FILE *file, const gchar *format, va_list args) G_GNUC_PRINTF(2, 0);
_GLIB_EXTERN gchar *g_find_program_in_path(const gchar *program) G_GNUC_MALLOC;
#define g_test_add(testpath, Fixture, tdata, fsetup, ftest, fteardown) \
	G_STMT_START { \
		g_test_add_vtable((testpath), sizeof(Fixture), (tdata), \
				  (GTestFixtureFunc)(fsetup), \
				  (GTestFixtureFunc)(ftest), \
				  (GTestFixtureFunc)(fteardown)); \
	} G_STMT_END
_GLIB_EXTERN void g_return_if_fail_warning(const gchar *log_domain, const gchar *pretty_function, const gchar *expression);
_GLIB_EXTERN gboolean g_test_subprocess(void);
typedef enum {
	G_TEST_SUBPROCESS_DEFAULT = 0,
	G_TEST_SUBPROCESS_INHERIT_STDOUT = 1 << 0,
	G_TEST_SUBPROCESS_INHERIT_STDERR = 1 << 1
} GTestSubprocessFlags;
_GLIB_EXTERN void g_test_trap_subprocess(const gchar *test_path, guint64 usec_timeout,
					 GTestSubprocessFlags test_flags);
_GLIB_EXTERN void g_test_trap_assert_failed(void);
_GLIB_EXTERN void g_test_trap_assert_stderr(const gchar *serrpattern);
_GLIB_EXTERN void g_test_trap_assert_stdout(const gchar *soutpattern);
_GLIB_EXTERN void g_test_trap_assert_stderr_unmatched(const gchar *serrpattern);
_GLIB_EXTERN void g_test_trap_assert_stdout_unmatched(const gchar *soutpattern);

#undef g_assert_cmpstr
#define g_assert_cmpstr(s1, cmp, s2) \
	G_STMT_START { \
		const gchar *_dtk_s1 = (s1), *_dtk_s2 = (s2); \
		if (!(g_strcmp0(_dtk_s1, _dtk_s2) cmp 0)) \
			g_assertion_message_expr(G_LOG_DOMAIN, __FILE__, __LINE__, G_STRFUNC, \
						 #s1 " " #cmp " " #s2); \
	} G_STMT_END
#undef g_assert_cmpint
#define g_assert_cmpint(n1, cmp, n2) \
	G_STMT_START { \
		gint64 _dtk_n1 = (gint64)(n1), _dtk_n2 = (gint64)(n2); \
		if (!(_dtk_n1 cmp _dtk_n2)) \
			g_assertion_message_cmpint(G_LOG_DOMAIN, __FILE__, __LINE__, G_STRFUNC, \
						   #n1 " " #cmp " " #n2, \
						   (guint64)_dtk_n1, #cmp, \
						   (guint64)_dtk_n2, 'i'); \
	} G_STMT_END
#undef g_assert_cmpuint
#define g_assert_cmpuint(n1, cmp, n2) \
	G_STMT_START { \
		guint64 _dtk_n1 = (guint64)(n1), _dtk_n2 = (guint64)(n2); \
		if (!(_dtk_n1 cmp _dtk_n2)) \
			g_assertion_message_cmpint(G_LOG_DOMAIN, __FILE__, __LINE__, G_STRFUNC, \
						   #n1 " " #cmp " " #n2, \
						   _dtk_n1, #cmp, _dtk_n2, 'u'); \
	} G_STMT_END
#ifndef g_assert_cmphex
#define g_assert_cmphex(n1, cmp, n2) \
	G_STMT_START { \
		guint64 _dtk_n1 = (guint64)(n1), _dtk_n2 = (guint64)(n2); \
		if (!(_dtk_n1 cmp _dtk_n2)) \
			g_assertion_message_cmpint(G_LOG_DOMAIN, __FILE__, __LINE__, G_STRFUNC, \
						   #n1 " " #cmp " " #n2, \
						   _dtk_n1, #cmp, _dtk_n2, 'x'); \
	} G_STMT_END
#endif
#ifndef g_assert_cmpfloat
#define g_assert_cmpfloat(n1, cmp, n2) \
	G_STMT_START { \
		long double _dtk_n1 = (long double)(n1), _dtk_n2 = (long double)(n2); \
		if (!(_dtk_n1 cmp _dtk_n2)) \
			g_assertion_message_expr(G_LOG_DOMAIN, __FILE__, __LINE__, G_STRFUNC, \
						 #n1 " " #cmp " " #n2); \
	} G_STMT_END
#endif
#ifndef g_assert_cmpfloat_with_epsilon
#define g_assert_cmpfloat_with_epsilon(n1, n2, eps) \
	G_STMT_START { \
		double _dtk_n1 = (n1), _dtk_n2 = (n2), _dtk_e = (eps); \
		double _dtk_d = _dtk_n1 - _dtk_n2; \
		if (_dtk_d < 0) _dtk_d = -_dtk_d; \
		if (!(_dtk_d <= _dtk_e)) \
			g_assertion_message_expr(G_LOG_DOMAIN, __FILE__, __LINE__, G_STRFUNC, \
						 #n1 " == " #n2 " (+/- " #eps ")"); \
	} G_STMT_END
#endif

G_DEFINE_AUTOPTR_CLEANUP_FUNC(GMappedFile, g_mapped_file_unref)
G_DEFINE_AUTOPTR_CLEANUP_FUNC(GTimeZone, g_time_zone_unref)


/* --- GNode --- */
typedef struct _GNode GNode;
struct _GNode {
	gpointer data;
	GNode *next;
	GNode *prev;
	GNode *parent;
	GNode *children;
};
typedef enum {
	G_TRAVERSE_LEAVES = 1 << 0,
	G_TRAVERSE_NON_LEAVES = 1 << 1,
	G_TRAVERSE_ALL = G_TRAVERSE_LEAVES | G_TRAVERSE_NON_LEAVES,
	G_TRAVERSE_MASK = 0x03,
	G_TRAVERSE_LEAFS = G_TRAVERSE_LEAVES,
	G_TRAVERSE_NON_LEAFS = G_TRAVERSE_NON_LEAVES
} GTraverseFlags;
typedef enum {
	G_IN_ORDER,
	G_PRE_ORDER,
	G_POST_ORDER,
	G_LEVEL_ORDER
} GTraverseType;
typedef gboolean (*GNodeTraverseFunc)(GNode *node, gpointer data);
typedef void (*GNodeForeachFunc)(GNode *node, gpointer data);
_GLIB_EXTERN GNode *g_node_new(gpointer data);
_GLIB_EXTERN void g_node_destroy(GNode *root);
_GLIB_EXTERN GNode *g_node_insert_data(GNode *parent, gint position, gpointer data);
_GLIB_EXTERN GNode *g_node_first_child(GNode *node) G_GNUC_PURE;
_GLIB_EXTERN GNode *g_node_next_sibling(GNode *node) G_GNUC_PURE;
_GLIB_EXTERN GNode *g_node_prev_sibling(GNode *node) G_GNUC_PURE;
_GLIB_EXTERN guint g_node_n_children(GNode *node) G_GNUC_PURE;
_GLIB_EXTERN void g_node_traverse(GNode *root, GTraverseType order, GTraverseFlags flags,
				  gint max_depth, GNodeTraverseFunc func, gpointer data);
_GLIB_EXTERN void g_node_children_foreach(GNode *node, GTraverseFlags flags,
					  GNodeForeachFunc func, gpointer data);

_GLIB_EXTERN gchar *g_strstr_len(const gchar *haystack, gssize haystack_len,
				 const gchar *needle) G_GNUC_PURE;
_GLIB_EXTERN gboolean g_unichar_isalnum(gunichar c) G_GNUC_CONST;
_GLIB_EXTERN gboolean g_unichar_isalpha(gunichar c) G_GNUC_CONST;
_GLIB_EXTERN gboolean g_unichar_isdigit(gunichar c) G_GNUC_CONST;
_GLIB_EXTERN gboolean g_unichar_isspace(gunichar c) G_GNUC_CONST;
_GLIB_EXTERN gboolean g_unichar_isupper(gunichar c) G_GNUC_CONST;
_GLIB_EXTERN gboolean g_unichar_islower(gunichar c) G_GNUC_CONST;
_GLIB_EXTERN gunichar g_unichar_toupper(gunichar c) G_GNUC_CONST;
_GLIB_EXTERN gunichar g_unichar_tolower(gunichar c) G_GNUC_CONST;

typedef enum {
	G_NORMALIZE_DEFAULT,
	G_NORMALIZE_NFD = G_NORMALIZE_DEFAULT,
	G_NORMALIZE_DEFAULT_COMPOSE,
	G_NORMALIZE_NFC = G_NORMALIZE_DEFAULT_COMPOSE,
	G_NORMALIZE_ALL,
	G_NORMALIZE_NFKD = G_NORMALIZE_ALL,
	G_NORMALIZE_ALL_COMPOSE,
	G_NORMALIZE_NFKC = G_NORMALIZE_ALL_COMPOSE
} GNormalizeMode;
_GLIB_EXTERN gchar *g_utf8_normalize(const gchar *str, gssize len, GNormalizeMode mode)
	G_GNUC_MALLOC;
_GLIB_EXTERN gchar *g_utf8_casefold(const gchar *str, gssize len) G_GNUC_MALLOC;
_GLIB_EXTERN gchar *g_utf8_strreverse(const gchar *str, gssize len) G_GNUC_MALLOC;

_GLIB_EXTERN const gchar *g_dpgettext2(const gchar *domain, const gchar *context,
				       const gchar *msgid);
_GLIB_EXTERN gchar *g_dir_make_tmp(const gchar *tmpl, GError **error) G_GNUC_MALLOC;
_GLIB_EXTERN gboolean g_close(gint fd, GError **error);
_GLIB_EXTERN guint g_spaced_primes_closest(guint num) G_GNUC_CONST;
_GLIB_EXTERN gchar *g_match_info_fetch_named(const GMatchInfo *match_info,
					     const gchar *name) G_GNUC_MALLOC;

typedef enum {
	G_TEST_DIST,
	G_TEST_BUILT
} GTestFileType;
_GLIB_EXTERN gchar *g_test_build_filename(GTestFileType file_type, const gchar *first_path,
					  ...) G_GNUC_NULL_TERMINATED;
_GLIB_EXTERN const gchar *g_test_get_dir(GTestFileType file_type);
_GLIB_EXTERN const gchar *g_test_get_filename(GTestFileType file_type, const gchar *first_path, ...) G_GNUC_NULL_TERMINATED;
_GLIB_EXTERN void g_test_expect_message(const gchar *log_domain, GLogLevelFlags log_level, const gchar *pattern);
_GLIB_EXTERN void g_test_assert_expected_messages_internal(const gchar *domain, const gchar *file, gint line, const gchar *func);
#define g_test_assert_expected_messages() g_test_assert_expected_messages_internal(G_LOG_DOMAIN, __FILE__, __LINE__, G_STRFUNC)
_GLIB_EXTERN void g_test_message(const gchar *format, ...) G_GNUC_PRINTF(1, 2);

#define g_assert_no_error(err) \
	G_STMT_START { \
		if ((err) != NULL) \
			g_assertion_message_expr(G_LOG_DOMAIN, __FILE__, __LINE__, G_STRFUNC, #err); \
	} G_STMT_END
#define g_assert_error(err, dom, c) \
	G_STMT_START { \
		if (!(err) || (err)->domain != (dom) || (err)->code != (c)) \
			g_assertion_message_expr(G_LOG_DOMAIN, __FILE__, __LINE__, G_STRFUNC, #err); \
	} G_STMT_END
#define g_assert_no_errno(expr) \
	G_STMT_START { \
		int _dtk_noerrno_ret = (expr); \
		int _dtk_noerrno_err = errno; \
		if (_dtk_noerrno_ret < 0) { \
			gchar *_dtk_noerrno_msg = g_strdup_printf( \
				"assertion failed (" #expr " >= 0): errno %i: %s", \
				_dtk_noerrno_err, g_strerror(_dtk_noerrno_err)); \
			g_assertion_message_expr(G_LOG_DOMAIN, __FILE__, __LINE__, G_STRFUNC, \
						 _dtk_noerrno_msg); \
			g_free(_dtk_noerrno_msg); \
		} \
	} G_STMT_END


#ifndef G_NODE_IS_ROOT
#define G_NODE_IS_ROOT(node) (((GNode *)(node))->parent == NULL && \
			      ((GNode *)(node))->prev == NULL && \
			      ((GNode *)(node))->next == NULL)
#endif
#ifndef G_NODE_IS_LEAF
#define G_NODE_IS_LEAF(node) (((GNode *)(node))->children == NULL)
#endif
#ifndef G_CSET_a_2_z
#define G_CSET_a_2_z "abcdefghijklmnopqrstuvwxyz"
#define G_CSET_A_2_Z "ABCDEFGHIJKLMNOPQRSTUVWXYZ"
#define G_CSET_DIGITS "0123456789"
#define G_CSET_LATINC "\300\301\302\303\304\305\306\307\310\311\312\313\314\315\316\317\320\321\322\323\324\325\326\330\331\332\333\334\335\336"
#define G_CSET_LATINS "\337\340\341\342\343\344\345\346\347\350\351\352\353\354\355\356\357\360\361\362\363\364\365\366\370\371\372\373\374\375\376\377"
#endif
#ifndef G_GNUC_FALLTHROUGH
#define G_GNUC_FALLTHROUGH __attribute__((__fallthrough__))
#endif
#ifndef G_VALUE_NOCOPY_CONTENTS
#define G_VALUE_NOCOPY_CONTENTS (1 << 27)
#endif
typedef enum {
	G_UNICODE_CONTROL,
	G_UNICODE_FORMAT,
	G_UNICODE_UNASSIGNED,
	G_UNICODE_PRIVATE_USE,
	G_UNICODE_SURROGATE,
	G_UNICODE_LOWERCASE_LETTER,
	G_UNICODE_MODIFIER_LETTER,
	G_UNICODE_OTHER_LETTER,
	G_UNICODE_TITLECASE_LETTER,
	G_UNICODE_UPPERCASE_LETTER,
	G_UNICODE_SPACING_MARK,
	G_UNICODE_ENCLOSING_MARK,
	G_UNICODE_NON_SPACING_MARK,
	G_UNICODE_DECIMAL_NUMBER,
	G_UNICODE_LETTER_NUMBER,
	G_UNICODE_OTHER_NUMBER,
	G_UNICODE_CONNECT_PUNCTUATION,
	G_UNICODE_DASH_PUNCTUATION,
	G_UNICODE_CLOSE_PUNCTUATION,
	G_UNICODE_FINAL_PUNCTUATION,
	G_UNICODE_INITIAL_PUNCTUATION,
	G_UNICODE_OTHER_PUNCTUATION,
	G_UNICODE_OPEN_PUNCTUATION,
	G_UNICODE_CURRENCY_SYMBOL,
	G_UNICODE_MODIFIER_SYMBOL,
	G_UNICODE_MATH_SYMBOL,
	G_UNICODE_OTHER_SYMBOL,
	G_UNICODE_LINE_SEPARATOR,
	G_UNICODE_PARAGRAPH_SEPARATOR,
	G_UNICODE_SPACE_SEPARATOR
} GUnicodeType;
_GLIB_EXTERN GUnicodeType g_unichar_type(gunichar c) G_GNUC_CONST;
_GLIB_EXTERN gboolean g_unichar_validate(gunichar ch) G_GNUC_CONST;
_GLIB_EXTERN gint g_unichar_to_utf8(gunichar c, gchar *outbuf);
_GLIB_EXTERN guint g_double_hash(gconstpointer v) G_GNUC_PURE;


/* Minimal GIOChannel implementation (Unix fd + watch source). */
typedef struct _GIOChannel GIOChannel;
typedef gboolean (*GIOFunc)(GIOChannel *source, GIOCondition condition, gpointer data);
_GLIB_EXTERN GIOChannel *g_io_channel_unix_new(gint fd);
_GLIB_EXTERN GIOChannel *g_io_channel_ref(GIOChannel *channel);
_GLIB_EXTERN void g_io_channel_unref(GIOChannel *channel);
_GLIB_EXTERN void g_io_channel_set_close_on_unref(GIOChannel *channel, gboolean do_close);
_GLIB_EXTERN gint g_io_channel_unix_get_fd(GIOChannel *channel);
_GLIB_EXTERN GIOStatus g_io_channel_set_flags(GIOChannel *channel, GIOFlags flags, GError **error);
_GLIB_EXTERN GIOFlags g_io_channel_get_flags(GIOChannel *channel);
_GLIB_EXTERN GIOStatus g_io_channel_set_encoding(GIOChannel *channel,
						 const gchar *encoding,
						 GError **error);
_GLIB_EXTERN const gchar *g_io_channel_get_encoding(GIOChannel *channel);
_GLIB_EXTERN void g_io_channel_set_buffered(GIOChannel *channel, gboolean buffered);
_GLIB_EXTERN gboolean g_io_channel_get_buffered(GIOChannel *channel);
_GLIB_EXTERN GIOStatus g_io_channel_shutdown(GIOChannel *channel, gboolean flush,
					     GError **error);
_GLIB_EXTERN GIOStatus g_io_channel_flush(GIOChannel *channel, GError **error);
_GLIB_EXTERN GIOStatus g_io_channel_read_chars(GIOChannel *channel, gchar *buf,
					       gsize count, gsize *bytes_read,
					       GError **error);
_GLIB_EXTERN GIOStatus g_io_channel_write_chars(GIOChannel *channel, const gchar *buf,
						gssize count, gsize *bytes_written,
						GError **error);
_GLIB_EXTERN GSource *g_io_create_watch(GIOChannel *channel, GIOCondition condition);
_GLIB_EXTERN guint g_io_add_watch_full(GIOChannel *channel, gint priority,
				       GIOCondition condition, GIOFunc func,
				       gpointer user_data, GDestroyNotify notify);
_GLIB_EXTERN guint g_io_add_watch(GIOChannel *channel, GIOCondition condition,
				  GIOFunc func, gpointer user_data);

/* GTimer (monotonic timers). */
typedef struct _GTimer GTimer;
_GLIB_EXTERN GTimer *g_timer_new(void);
_GLIB_EXTERN void g_timer_destroy(GTimer *timer);
_GLIB_EXTERN void g_timer_start(GTimer *timer);
_GLIB_EXTERN void g_timer_stop(GTimer *timer);
_GLIB_EXTERN void g_timer_continue(GTimer *timer);
_GLIB_EXTERN gdouble g_timer_elapsed(GTimer *timer, gulong *microseconds);
_GLIB_EXTERN void g_timer_reset(GTimer *timer);
_GLIB_EXTERN gboolean g_timer_is_active(GTimer *timer);

/* Pattern glob matching (GPatternSpec subset). */
_GLIB_EXTERN gboolean g_pattern_match_simple(const gchar *pattern, const gchar *string);
/* Additional string/queue/UTF-16 helpers. */
_GLIB_EXTERN gchar *g_strcanon(gchar *string, const gchar *valid_chars, gchar substitutor);
_GLIB_EXTERN gpointer g_queue_pop_nth(GQueue *queue, guint n);
_GLIB_EXTERN gunichar2 *g_utf8_to_utf16(const gchar *str, glong len, glong *items_read,
					glong *items_written, GError **error);
_GLIB_EXTERN gchar *g_utf16_to_utf8(const gunichar2 *str, glong len, glong *items_read,
				    glong *items_written, GError **error);


/* Minimal GDate compatibility (used by libgweather helper tools). */
typedef struct _GDate GDate;
struct _GDate {
	guint julian_days : 32;
	guint julian : 1;
	guint dmy : 1;
	guint day : 6;
	guint month : 4;
	guint year : 16;
};
typedef enum {
	G_DATE_BAD_MONTH = 0,
	G_DATE_JANUARY = 1, G_DATE_FEBRUARY, G_DATE_MARCH, G_DATE_APRIL,
	G_DATE_MAY, G_DATE_JUNE, G_DATE_JULY, G_DATE_AUGUST,
	G_DATE_SEPTEMBER, G_DATE_OCTOBER, G_DATE_NOVEMBER, G_DATE_DECEMBER
} GDateMonth;
typedef guint8 GDateDay;
typedef guint16 GDateYear;
_GLIB_EXTERN GDate *g_date_new(void);
_GLIB_EXTERN GDate *g_date_new_dmy(GDateDay day, GDateMonth month, GDateYear year);
_GLIB_EXTERN void g_date_free(GDate *date);
_GLIB_EXTERN void g_date_clear(GDate *date, guint n_dates);
_GLIB_EXTERN gboolean g_date_valid(const GDate *date);
_GLIB_EXTERN void g_date_set_parse(GDate *date, const gchar *str);
_GLIB_EXTERN void g_date_to_struct_tm(const GDate *date, struct tm *tm);
_GLIB_EXTERN GDateYear g_date_get_year(const GDate *date);
_GLIB_EXTERN GDateMonth g_date_get_month(const GDate *date);
_GLIB_EXTERN GDateDay g_date_get_day(const GDate *date);

#ifndef g_assert_cmpmem
#define g_assert_cmpmem(m1, l1, m2, l2) \
	G_STMT_START { \
		gconstpointer _dtk_m1 = (m1), _dtk_m2 = (m2); \
		gsize _dtk_l1 = (gsize)(l1), _dtk_l2 = (gsize)(l2); \
		if (_dtk_l1 != 0 && _dtk_m1 == NULL) \
			g_assertion_message(G_LOG_DOMAIN, __FILE__, __LINE__, G_STRFUNC, \
					    "assertion failed (" #l1 " == 0 || " #m1 " != NULL)"); \
		else if (_dtk_l2 != 0 && _dtk_m2 == NULL) \
			g_assertion_message(G_LOG_DOMAIN, __FILE__, __LINE__, G_STRFUNC, \
					    "assertion failed (" #l2 " == 0 || " #m2 " != NULL)"); \
		else if (_dtk_l1 != _dtk_l2) \
			g_assertion_message_cmpnum(G_LOG_DOMAIN, __FILE__, __LINE__, G_STRFUNC, \
						   #l1 " (len(" #m1 ")) == " #l2 " (len(" #m2 "))", \
						   (long double)_dtk_l1, "==", (long double)_dtk_l2, 'i'); \
		else if (_dtk_l1 != 0 && memcmp(_dtk_m1, _dtk_m2, _dtk_l1) != 0) \
			g_assertion_message(G_LOG_DOMAIN, __FILE__, __LINE__, G_STRFUNC, \
					    "assertion failed (" #m1 " == " #m2 ")"); \
	} G_STMT_END
#endif

G_END_DECLS

#endif /* __DTK_GLIB_EXTRA_H__ */

_GLIB_EXTERN gint g_bit_nth_lsf(gulong mask, gint nth_bit);
_GLIB_EXTERN gint g_bit_nth_msf(gulong mask, gint nth_bit);
_GLIB_EXTERN guint g_bit_storage(gulong number);
typedef struct _GHook GHook;
typedef struct _GHookList GHookList;
typedef void (*GHookFunc)(gpointer data);
typedef gboolean (*GHookCheckFunc)(gpointer data);
typedef void (*GHookFinalizeFunc)(GHookList *hook_list, GHook *hook);
struct _GHookList {
	gulong seq_id;
	guint hook_size;
	guint is_setup;
	GHook *hooks;
	gpointer dummy3;
	GHookFinalizeFunc finalize_hook;
	gpointer dummy[2];
};
struct _GHook {
	gpointer data;
	GHook *next;
	GHook *prev;
	guint ref_count;
	gulong hook_id;
	guint flags;
	gpointer func;
	GDestroyNotify destroy;
};
_GLIB_EXTERN gpointer g_aligned_alloc(gsize n_blocks, gsize n_block_bytes, gsize alignment);
_GLIB_EXTERN gpointer g_aligned_alloc0(gsize n_blocks, gsize n_block_bytes, gsize alignment);
_GLIB_EXTERN void g_aligned_free(gpointer mem);
_GLIB_EXTERN void g_aligned_free_sized(gpointer mem, gsize alignment, gsize size);
_GLIB_EXTERN void g_qsort_with_data(gconstpointer pbase, gint total_elems, gsize size, GCompareDataFunc compare_func, gpointer user_data);


#ifndef g_size_checked_add
#define g_uint_checked_add(dest, a, b) (!__builtin_add_overflow((a), (b), (dest)))
#define g_uint_checked_mul(dest, a, b) (!__builtin_mul_overflow((a), (b), (dest)))
#define g_size_checked_add(dest, a, b) (!__builtin_add_overflow((a), (b), (dest)))
#define g_size_checked_mul(dest, a, b) (!__builtin_mul_overflow((a), (b), (dest)))
#endif
