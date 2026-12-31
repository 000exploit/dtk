/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK GLib core: memory, strings, errors/quarks, containers, bytes, hash.
 * Clean-room compact implementation following upstream GLib semantics.
 */
#include <glib.h>

#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <pthread.h>
#include <poll.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <signal.h>
#include <time.h>
#include <unistd.h>

/* ------------------------------------------------------------------ */
/* Logging and memory                                                  */
/* ------------------------------------------------------------------ */

static void dtk_vlog(const char *prefix, const char *format, va_list args) G_GNUC_PRINTF(2, 0);

static void dtk_vlog(const char *prefix, const char *format, va_list args)
{
	fputs(prefix, stderr);
	vfprintf(stderr, format, args);
	fputc('\n', stderr);
}

G_GNUC_COLD G_GNUC_NORETURN void g_error(const gchar *format, ...)
{
	va_list ap;
	va_start(ap, format);
	dtk_vlog("** ERROR **: ", format, ap);
	va_end(ap);
	abort();
}

G_GNUC_COLD void g_warning(const gchar *format, ...)
{
	va_list ap;
	va_start(ap, format);
	g_logv(G_LOG_DOMAIN, G_LOG_LEVEL_WARNING, format, ap);
	va_end(ap);
}

G_GNUC_COLD void g_critical(const gchar *format, ...)
{
	va_list ap;
	va_start(ap, format);
	g_logv(G_LOG_DOMAIN, G_LOG_LEVEL_CRITICAL, format, ap);
	va_end(ap);
}

void g_message(const gchar *format, ...)
{
	va_list ap;
	va_start(ap, format);
	g_logv(G_LOG_DOMAIN, G_LOG_LEVEL_MESSAGE, format, ap);
	va_end(ap);
}

void g_debug(const gchar *format, ...)
{
	va_list ap;
	va_start(ap, format);
	g_logv(G_LOG_DOMAIN, G_LOG_LEVEL_DEBUG, format, ap);
	va_end(ap);
}

void g_print(const gchar *format, ...)
{
	va_list ap;
	va_start(ap, format);
	vfprintf(stdout, format, ap);
	va_end(ap);
}

void g_printerr(const gchar *format, ...)
{
	va_list ap;
	va_start(ap, format);
	vfprintf(stderr, format, ap);
	va_end(ap);
}

void g_return_if_fail_warning(const gchar *log_domain, const gchar *pretty_function, const gchar *expression)
{
	if (log_domain && *log_domain)
		fprintf(stderr, "%s-CRITICAL **: %s: assertion '%s' failed\n",
			log_domain, pretty_function ? pretty_function : "",
			expression ? expression : "");
	else
		fprintf(stderr, "** CRITICAL **: %s: assertion '%s' failed\n",
			pretty_function ? pretty_function : "", expression ? expression : "");
}

void g_assertion_message(const gchar *domain, const gchar *file, gint line,
			 const gchar *func, const gchar *message)
{
	fprintf(stderr, "%s-CRITICAL **: %s:%d:%s: %s\n",
		domain ? domain : "**", file ? file : "", line, func ? func : "",
		message ? message : "(assertion failed)");
	abort();
}

void g_assertion_message_cmpstr(const gchar *domain, const gchar *file, gint line,
				const gchar *func, const gchar *expr, const gchar *arg1,
				const gchar *cmp, const gchar *arg2)
{
	gchar *msg = g_strdup_printf("assertion failed (%s): (%s) %s (%s)", expr ? expr : "",
				     arg1 ? arg1 : "(null)", cmp ? cmp : "",
				     arg2 ? arg2 : "(null)");
	g_assertion_message(domain, file, line, func, msg);
}

void g_assertion_message_cmpstrv(const gchar *domain, const gchar *file, gint line,
				 const gchar *func, const gchar *expr,
				 const gchar *const *arg1, const gchar *const *arg2,
				 gsize first_wrong_idx)
{
	gchar *msg = g_strdup_printf("assertion failed (%s): strv differs at %zu",
				     expr ? expr : "", (size_t)first_wrong_idx);
	(void)arg1; (void)arg2;
	g_assertion_message(domain, file, line, func, msg);
}

void g_assertion_message_cmpint(const gchar *domain, const gchar *file, gint line,
				const gchar *func, const gchar *expr, guint64 arg1,
				const gchar *cmp, guint64 arg2, gchar numtype)
{
	gchar *msg = g_strdup_printf("assertion failed (%s): %" G_GUINT64_FORMAT " %s %" G_GUINT64_FORMAT " (%c)",
				     expr ? expr : "", arg1, cmp ? cmp : "", arg2, numtype);
	g_assertion_message(domain, file, line, func, msg);
}

void g_assertion_message_cmpnum(const gchar *domain, const gchar *file, gint line,
				const gchar *func, const gchar *expr, long double arg1,
				const gchar *cmp, long double arg2, gchar numtype)
{
	gchar *msg = g_strdup_printf("assertion failed (%s): %.17Lg %s %.17Lg (%c)",
				     expr ? expr : "", arg1, cmp ? cmp : "", arg2, numtype);
	g_assertion_message(domain, file, line, func, msg);
}

void g_assertion_message_error(const gchar *domain, const gchar *file, gint line,
			       const gchar *func, const gchar *expr, const GError *error,
			       GQuark error_domain, gint error_code)
{
	gchar *msg = g_strdup_printf("assertion failed (%s): error=%s",
				     expr ? expr : "", error ? error->message : "none");
	(void)error_domain; (void)error_code;
	g_assertion_message(domain, file, line, func, msg);
}

void g_test_set_nonfatal_assertions(void) {}
void g_test_disable_crash_reporting(void) {}


gint g_vprintf(const gchar *format, va_list args)
{
	return vprintf(format, args);
}



gchar *g_find_program_in_path(const gchar *program)
{
	if (!program || !*program)
		return NULL;
	if (strchr(program, '/'))
		return g_file_test(program, G_FILE_TEST_IS_EXECUTABLE) ? g_strdup(program) : NULL;
	const gchar *path = g_getenv("PATH");
	if (!path)
		return NULL;
	gchar **dirs = g_strsplit(path, G_SEARCHPATH_SEPARATOR_S, -1);
	gchar *found = NULL;
	for (guint i = 0; dirs && dirs[i]; i++) {
		if (!*dirs[i])
			continue;
		gchar *candidate = g_build_filename(dirs[i], program, NULL);
		if (g_file_test(candidate, G_FILE_TEST_IS_EXECUTABLE) &&
		    !g_file_test(candidate, G_FILE_TEST_IS_DIR)) {
			found = candidate;
			break;
		}
		g_free(candidate);
	}
	g_strfreev(dirs);
	return found;
}

void g_assertion_message_expr(const gchar *domain, const gchar *file, gint line,
			      const gchar *func, const gchar *expr)
{
	g_log(domain, G_LOG_LEVEL_ERROR, "assertion failed: (%s) at %s:%d in %s",
	      expr ? expr : "", file ? file : "", line, func ? func : "");
	abort();
}

typedef struct DTKLogHandler {
	guint id;
	gchar *domain;
	GLogLevelFlags levels;
	GLogFunc func;
	gpointer user_data;
	GDestroyNotify destroy;
	struct DTKLogHandler *next;
} DTKLogHandler;

static pthread_mutex_t dtk_log_lock = PTHREAD_MUTEX_INITIALIZER;
static DTKLogHandler *dtk_log_handlers;
static guint dtk_next_log_handler = 1;
static GLogFunc dtk_default_log_func;
static gpointer dtk_default_log_data;
static GLogLevelFlags dtk_always_fatal = G_LOG_LEVEL_ERROR;
static __thread gint dtk_log_depth;

static const gchar *dtk_log_level_prefix(GLogLevelFlags level)
{
	if (level & G_LOG_LEVEL_ERROR)
		return "ERROR";
	if (level & G_LOG_LEVEL_CRITICAL)
		return "CRITICAL";
	if (level & G_LOG_LEVEL_WARNING)
		return "WARNING";
	if (level & G_LOG_LEVEL_MESSAGE)
		return "Message";
	if (level & G_LOG_LEVEL_INFO)
		return "INFO";
	if (level & G_LOG_LEVEL_DEBUG)
		return "DEBUG";
	return "LOG";
}

static void dtk_log_default_handler(const gchar *log_domain, GLogLevelFlags log_level,
				    const gchar *message, gpointer user_data)
{
	(void)user_data;
	const gchar *prefix = dtk_log_level_prefix(log_level);
	if (log_domain && *log_domain)
		fprintf(stderr, "%s-%s **: %s\n", log_domain, prefix, message ? message : "");
	else
		fprintf(stderr, "** (%s) **: %s\n", prefix, message ? message : "");
}

guint g_log_set_handler_full(const gchar *log_domain, GLogLevelFlags log_levels,
			     GLogFunc log_func, gpointer user_data, GDestroyNotify destroy)
{
	if (!log_func)
		return 0;
	DTKLogHandler *h = g_malloc0(sizeof(*h));
	h->domain = log_domain ? g_strdup(log_domain) : NULL;
	h->levels = log_levels;
	h->func = log_func;
	h->user_data = user_data;
	h->destroy = destroy;
	pthread_mutex_lock(&dtk_log_lock);
	h->id = dtk_next_log_handler++;
	if (dtk_next_log_handler == 0)
		dtk_next_log_handler = 1;
	h->next = dtk_log_handlers;
	dtk_log_handlers = h;
	pthread_mutex_unlock(&dtk_log_lock);
	return h->id;
}

guint g_log_set_handler(const gchar *log_domain, GLogLevelFlags log_levels,
			GLogFunc log_func, gpointer user_data)
{
	return g_log_set_handler_full(log_domain, log_levels, log_func, user_data, NULL);
}

void g_log_remove_handler(const gchar *log_domain, guint handler_id)
{
	if (!handler_id)
		return;
	DTKLogHandler **pp;
	pthread_mutex_lock(&dtk_log_lock);
	pp = &dtk_log_handlers;
	while (*pp) {
		if ((*pp)->id == handler_id &&
		    g_strcmp0((*pp)->domain, log_domain) == 0) {
			DTKLogHandler *h = *pp;
			*pp = h->next;
			pthread_mutex_unlock(&dtk_log_lock);
			if (h->destroy)
				h->destroy(h->user_data);
			g_free(h->domain);
			g_free(h);
			return;
		}
		pp = &(*pp)->next;
	}
	pthread_mutex_unlock(&dtk_log_lock);
}

GLogFunc g_log_set_default_handler(GLogFunc log_func, gpointer user_data)
{
	pthread_mutex_lock(&dtk_log_lock);
	GLogFunc old = dtk_default_log_func;
	dtk_default_log_func = log_func;
	dtk_default_log_data = user_data;
	pthread_mutex_unlock(&dtk_log_lock);
	return old ? old : dtk_log_default_handler;
}

GLogLevelFlags g_log_set_always_fatal(GLogLevelFlags fatal_mask)
{
	pthread_mutex_lock(&dtk_log_lock);
	GLogLevelFlags old = dtk_always_fatal;
	dtk_always_fatal = fatal_mask;
	pthread_mutex_unlock(&dtk_log_lock);
	return old;
}

GLogLevelFlags g_log_set_fatal_mask(const gchar *log_domain, GLogLevelFlags fatal_mask)
{
	(void)log_domain;
	return g_log_set_always_fatal(fatal_mask);
}

void g_logv(const gchar *log_domain, GLogLevelFlags log_level, const gchar *format, va_list args)
{
	gchar *message = g_strdup_vprintf(format ? format : "", args);
	if (dtk_log_depth > 0) {
		fprintf(stderr, "%s%s\n", log_domain ? log_domain : "", message);
		g_free(message);
		return;
	}
	dtk_log_depth++;
	/* Snapshot matching handlers by value so callbacks may safely
	 * install/remove handlers while a message is being dispatched. */
	typedef struct { GLogFunc func; gpointer data; } DTKLogSnapshot;
	GArray *snapshot = g_array_new(FALSE, FALSE, sizeof(DTKLogSnapshot));
	pthread_mutex_lock(&dtk_log_lock);
	for (DTKLogHandler *h = dtk_log_handlers; h; h = h->next) {
		if ((h->levels & log_level) == 0)
			continue;
		if (h->domain && g_strcmp0(h->domain, log_domain) != 0)
			continue;
		DTKLogSnapshot snap = { h->func, h->user_data };
		g_array_append_val(snapshot, snap);
	}
	GLogFunc default_func = dtk_default_log_func;
	gpointer default_data = dtk_default_log_data;
	GLogLevelFlags fatal = dtk_always_fatal;
	pthread_mutex_unlock(&dtk_log_lock);
	if (snapshot->len == 0) {
		if (default_func)
			default_func(log_domain, log_level, message, default_data);
		else
			dtk_log_default_handler(log_domain, log_level, message, NULL);
	} else {
		for (guint i = 0; i < snapshot->len; i++) {
			DTKLogSnapshot *snap = &g_array_index(snapshot, DTKLogSnapshot, i);
			snap->func(log_domain, log_level, message, snap->data);
		}
	}
	g_array_free(snapshot, TRUE);
	dtk_log_depth--;
	gboolean is_fatal = (log_level & G_LOG_LEVEL_ERROR) != 0 ||
			    (log_level & fatal) != 0;
	if (is_fatal) {
		g_free(message);
		abort();
	}
	g_free(message);
}

void g_logv_error(const gchar *log_domain, GLogLevelFlags log_level, const gchar *format,
		  va_list args)
{
	g_logv(log_domain, log_level | G_LOG_LEVEL_ERROR, format, args);
}

void g_log(const gchar *log_domain, gint log_level, const gchar *format, ...)
{
	va_list ap;
	va_start(ap, format);
	g_logv(log_domain, (GLogLevelFlags)log_level, format, ap);
	va_end(ap);
}

G_GNUC_COLD G_GNUC_NORETURN static void dtk_oom(void)
{
	fputs("** (process): ERROR **: out of memory\n", stderr);
	abort();
}

static inline gboolean dtk_add_size(gsize a, gsize b, gsize *out)
{
	return __builtin_add_overflow(a, b, out);
}

static inline gboolean dtk_mul_size(gsize a, gsize b, gsize *out)
{
	return __builtin_mul_overflow(a, b, out);
}

static gsize dtk_size_add_or_die(gsize a, gsize b)
{
	gsize out;
	if (G_UNLIKELY(dtk_add_size(a, b, &out)))
		dtk_oom();
	return out;
}

static gsize dtk_size_mul_or_die(gsize a, gsize b)
{
	gsize out;
	if (G_UNLIKELY(dtk_mul_size(a, b, &out)))
		dtk_oom();
	return out;
}

gpointer g_malloc(gsize n_bytes)
{
	if (G_UNLIKELY(n_bytes == 0))
		return NULL;
	gpointer p = malloc(n_bytes);
	if (G_UNLIKELY(!p))
		dtk_oom();
	return p;
}

gpointer g_malloc0(gsize n_bytes)
{
	if (n_bytes == 0)
		return NULL;
	gpointer p = calloc(1, n_bytes);
	if (G_UNLIKELY(!p))
		dtk_oom();
	return p;
}

gpointer g_try_malloc(gsize n_bytes)
{
	return n_bytes ? malloc(n_bytes) : NULL;
}

gpointer g_try_malloc0(gsize n_bytes)
{
	return n_bytes ? calloc(1, n_bytes) : NULL;
}

gpointer g_realloc(gpointer mem, gsize n_bytes)
{
	if (n_bytes == 0) {
		free(mem);
		return NULL;
	}
	gpointer p = realloc(mem, n_bytes);
	if (G_UNLIKELY(!p))
		dtk_oom();
	return p;
}

gpointer g_try_realloc(gpointer mem, gsize n_bytes)
{
	if (n_bytes == 0) {
		free(mem);
		return NULL;
	}
	return realloc(mem, n_bytes);
}

gpointer g_realloc_n(gpointer mem, gsize n_blocks, gsize n_block_bytes)
{
	gsize total;
	if (G_UNLIKELY(__builtin_mul_overflow(n_blocks, n_block_bytes, &total)))
		dtk_oom();
	return g_realloc(mem, total);
}

void g_free(gpointer mem)
{
	free(mem);
}

void g_free_sized(gpointer mem, size_t size)
{
	(void)size;
	g_free(mem);
}

gpointer g_malloc_n(gsize n_blocks, gsize n_block_bytes)
{
	gsize total;
	if (G_UNLIKELY(__builtin_mul_overflow(n_blocks, n_block_bytes, &total)))
		dtk_oom();
	return g_malloc(total);
}

gpointer g_malloc0_n(gsize n_blocks, gsize n_block_bytes)
{
	gsize total;
	if (G_UNLIKELY(__builtin_mul_overflow(n_blocks, n_block_bytes, &total)))
		dtk_oom();
	return g_malloc0(total);
}

gpointer g_try_malloc_n(gsize n_blocks, gsize n_block_bytes)
{
	gsize total;
	if (__builtin_mul_overflow(n_blocks, n_block_bytes, &total))
		return NULL;
	return g_try_malloc(total);
}

gpointer g_try_malloc0_n(gsize n_blocks, gsize n_block_bytes)
{
	gsize total;
	if (__builtin_mul_overflow(n_blocks, n_block_bytes, &total))
		return NULL;
	return g_try_malloc0(total);
}

gpointer g_memdup2(gconstpointer mem, gsize byte_size)
{
	if (mem == NULL || byte_size == 0)
		return NULL;
	gpointer copy = g_malloc(byte_size);
	return memcpy(copy, mem, byte_size);
}

gpointer g_memdup(gconstpointer mem, guint byte_size)
{
	return g_memdup2(mem, byte_size);
}

void g_mem_set_vtable(void *vtable)
{
	(void)vtable;
}

gpointer (g_steal_pointer)(gpointer pp)
{
	gpointer *ptr = (gpointer *)pp;
	gpointer ref = *ptr;
	*ptr = NULL;
	return ref;
}

/* ------------------------------------------------------------------ */
/* Once initialisation                                                 */
/* ------------------------------------------------------------------ */

static pthread_mutex_t dtk_once_lock = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t dtk_once_cond = PTHREAD_COND_INITIALIZER;
static char dtk_once_busy_sentinel;
#define DTK_ONCE_BUSY ((gpointer)&dtk_once_busy_sentinel)

gboolean g_once_init_enter_pointer(gpointer location)
{
	gpointer *loc = (gpointer *)location;
	pthread_mutex_lock(&dtk_once_lock);
	for (;;) {
		gpointer v = __atomic_load_n(loc, __ATOMIC_ACQUIRE);
		if (v == NULL) {
			__atomic_store_n(loc, DTK_ONCE_BUSY, __ATOMIC_RELEASE);
			pthread_mutex_unlock(&dtk_once_lock);
			return TRUE;
		}
		if (v == DTK_ONCE_BUSY) {
			pthread_cond_wait(&dtk_once_cond, &dtk_once_lock);
			continue;
		}
		pthread_mutex_unlock(&dtk_once_lock);
		return FALSE;
	}
}

void g_once_init_leave_pointer(gpointer location, gpointer result)
{
	gpointer *loc = (gpointer *)location;
	pthread_mutex_lock(&dtk_once_lock);
	__atomic_store_n(loc, result, __ATOMIC_RELEASE);
	pthread_cond_broadcast(&dtk_once_cond);
	pthread_mutex_unlock(&dtk_once_lock);
}

gboolean g_once_init_enter(volatile gsize *location)
{
	G_STATIC_ASSERT(sizeof(gsize) == sizeof(gpointer));
	return g_once_init_enter_pointer((gpointer *)location);
}

void g_once_init_leave(volatile gsize *location, gsize result)
{
	g_once_init_leave_pointer((gpointer *)location, (gpointer)result);
}

/* ------------------------------------------------------------------ */
/* Quarks / interned strings                                           */
/* ------------------------------------------------------------------ */

typedef struct {
	GQuark id;
	guint32 hash;
	const gchar *str;
	gboolean owned;
} DTKQuarkEntry;

static pthread_mutex_t dtk_quark_lock = PTHREAD_MUTEX_INITIALIZER;
static DTKQuarkEntry *dtk_quarks;
static guint dtk_n_quarks, dtk_quarks_alloc;

static guint32 dtk_string_hash(const gchar *s) G_GNUC_PURE;

static guint32 dtk_string_hash(const gchar *s)
{
	guint32 h = 5381;
	for (const guchar *p = (const guchar *)s; *p; p++)
		h = (h << 5) + h + *p;
	return h;
}

static GQuark dtk_quark_intern(const gchar *string, gboolean is_static)
{
	if (!string)
		return 0;
	guint32 h = dtk_string_hash(string);
	pthread_mutex_lock(&dtk_quark_lock);
	for (guint i = 0; i < dtk_n_quarks; i++) {
		if (dtk_quarks[i].hash == h && strcmp(dtk_quarks[i].str, string) == 0) {
			GQuark q = dtk_quarks[i].id;
			pthread_mutex_unlock(&dtk_quark_lock);
			return q;
		}
	}
	if (dtk_n_quarks == dtk_quarks_alloc) {
		guint n;
		if (dtk_quarks_alloc == 0) {
			n = 64;
		} else {
			if (dtk_quarks_alloc > G_MAXUINT / 2) {
				pthread_mutex_unlock(&dtk_quark_lock);
				dtk_oom();
			}
			n = dtk_quarks_alloc * 2;
		}
		gsize bytes;
		if (dtk_mul_size(n, sizeof(*dtk_quarks), &bytes)) {
			pthread_mutex_unlock(&dtk_quark_lock);
			dtk_oom();
		}
		DTKQuarkEntry *ne = g_realloc(dtk_quarks, bytes);
		dtk_quarks = ne;
		dtk_quarks_alloc = n;
	}
	DTKQuarkEntry *e = &dtk_quarks[dtk_n_quarks++];
	e->id = G_MAXUINT; /* replaced below */
	e->hash = h;
	if (is_static) {
		e->str = string;
		e->owned = FALSE;
	} else {
		e->str = g_strdup(string);
		e->owned = TRUE;
	}
	/* ids are stable and never reused */
	static GQuark next_id = 1;
	for (guint i = 0; i < dtk_n_quarks; i++) {
		if (dtk_quarks[i].id == G_MAXUINT)
			dtk_quarks[i].id = next_id++;
	}
	GQuark q = e->id;
	pthread_mutex_unlock(&dtk_quark_lock);
	return q;
}

GQuark g_quark_from_string(const gchar *string)
{
	return string ? dtk_quark_intern(string, FALSE) : 0;
}

GQuark g_quark_from_static_string(const gchar *string)
{
	return string ? dtk_quark_intern(string, TRUE) : 0;
}

static const gchar *dtk_quark_lookup(GQuark quark)
{
	if (quark == 0)
		return NULL;
	pthread_mutex_lock(&dtk_quark_lock);
	for (guint i = 0; i < dtk_n_quarks; i++) {
		if (dtk_quarks[i].id == quark) {
			const gchar *s = dtk_quarks[i].str;
			pthread_mutex_unlock(&dtk_quark_lock);
			return s;
		}
	}
	pthread_mutex_unlock(&dtk_quark_lock);
	return NULL;
}

const gchar *g_quark_to_string(GQuark quark)
{
	const gchar *s = dtk_quark_lookup(quark);
	return s ? s : "unknown";
}

GQuark g_quark_try_string(const gchar *string)
{
	if (!string)
		return 0;
	guint32 h = dtk_string_hash(string);
	pthread_mutex_lock(&dtk_quark_lock);
	for (guint i = 0; i < dtk_n_quarks; i++) {
		if (dtk_quarks[i].hash == h && strcmp(dtk_quarks[i].str, string) == 0) {
			GQuark q = dtk_quarks[i].id;
			pthread_mutex_unlock(&dtk_quark_lock);
			return q;
		}
	}
	pthread_mutex_unlock(&dtk_quark_lock);
	return 0;
}

const gchar *g_intern_string(const gchar *string)
{
	if (!string)
		return NULL;
	GQuark q = g_quark_from_string(string);
	return dtk_quark_lookup(q);
}

const gchar *g_intern_static_string(const gchar *string)
{
	if (!string)
		return NULL;
	GQuark q = g_quark_from_static_string(string);
	return dtk_quark_lookup(q);
}

/* ------------------------------------------------------------------ */
/* GError                                                              */
/* ------------------------------------------------------------------ */

GError *g_error_new_valist(GQuark domain, gint code, const gchar *format, va_list args)
{
	GError *error = g_malloc0(sizeof(*error));
	error->domain = domain;
	error->code = code;
	error->message = g_strdup_vprintf(format, args);
	return error;
}

GError *g_error_new(GQuark domain, gint code, const gchar *format, ...)
{
	va_list ap;
	va_start(ap, format);
	GError *e = g_error_new_valist(domain, code, format, ap);
	va_end(ap);
	return e;
}

GError *g_error_new_literal(GQuark domain, gint code, const gchar *message)
{
	GError *error = g_malloc0(sizeof(*error));
	error->domain = domain;
	error->code = code;
	error->message = g_strdup(message ? message : "");
	return error;
}

void g_error_free(GError *error)
{
	if (!error)
		return;
	g_free(error->message);
	g_free(error);
}

GError *g_error_copy(const GError *error)
{
	if (!error)
		return NULL;
	return g_error_new_literal(error->domain, error->code, error->message);
}

gboolean g_error_matches(const GError *error, GQuark domain, gint code)
{
	return error && error->domain == domain && error->code == code;
}

void g_set_error_literal(GError **err, GQuark domain, gint code, const gchar *message)
{
	if (err == NULL) {
		g_warning("%s: assertion 'err != NULL' failed", G_STRFUNC);
		return;
	}
	if (*err) {
		g_warning("%s: assertion '*err == NULL' failed", G_STRFUNC);
		return;
	}
	*err = g_error_new_literal(domain, code, message);
}

void g_set_error(GError **err, GQuark domain, gint code, const gchar *format, ...)
{
	if (err == NULL) {
		g_warning("%s: assertion 'err != NULL' failed", G_STRFUNC);
		return;
	}
	if (*err) {
		g_warning("%s: assertion '*err == NULL' failed", G_STRFUNC);
		return;
	}
	va_list ap;
	va_start(ap, format);
	*err = g_error_new_valist(domain, code, format, ap);
	va_end(ap);
}

void g_propagate_error(GError **dest, GError *src)
{
	if (dest == NULL) {
		if (src)
			g_error_free(src);
		return;
	}
	if (*dest != NULL) {
		g_warning("%s: assertion '*dest == NULL' failed", G_STRFUNC);
		g_error_free(src);
		return;
	}
	*dest = src;
}

void g_clear_error(GError **err)
{
	if (err && *err) {
		g_error_free(*err);
		*err = NULL;
	}
}

void g_prefix_error(GError **err, const gchar *format, ...)
{
	if (err == NULL || *err == NULL)
		return;
	va_list ap;
	va_start(ap, format);
	gchar *prefix = g_strdup_vprintf(format, ap);
	va_end(ap);
	gchar *msg = g_strconcat(prefix, (*err)->message, NULL);
	g_free(prefix);
	g_free((*err)->message);
	(*err)->message = msg;
}

const gchar *g_dngettext(const gchar *domain, const gchar *msgid,
			 const gchar *msgid_plural, gulong n)
{
	(void)domain;
	if (n == 1 || msgid_plural == NULL)
		return msgid;
	return msgid_plural;
}

void g_propagate_prefixed_error(GError **dest, GError *src, const gchar *format, ...)
{
	if (dest == NULL) {
		if (src)
			g_error_free(src);
		return;
	}
	if (*dest != NULL) {
		g_warning("%s: assertion '*dest == NULL' failed", G_STRFUNC);
		if (src)
			g_error_free(src);
		return;
	}
	if (src == NULL)
		return;
	va_list ap;
	va_start(ap, format);
	gchar *prefix = g_strdup_vprintf(format, ap);
	va_end(ap);
	gchar *msg = g_strconcat(prefix, src->message ? src->message : "", NULL);
	g_free(prefix);
	g_free(src->message);
	src->message = msg;
	*dest = src;
}

/* ------------------------------------------------------------------ */
/* Strings                                                             */
/* ------------------------------------------------------------------ */

gchar *g_strdup(const gchar *str)
{
	if (!str)
		return NULL;
	return (gchar *)g_memdup2(str, strlen(str) + 1);
}

gboolean g_set_str(gchar **str_pointer, const gchar *new_str)
{
	if (*str_pointer == new_str ||
	    (*str_pointer && new_str && strcmp(*str_pointer, new_str) == 0))
		return FALSE;
	gchar *copy = g_strdup(new_str);
	g_free(*str_pointer);
	*str_pointer = copy;
	return TRUE;
}

gchar *g_strndup(const gchar *str, gsize n)
{
	if (!str)
		return NULL;
	gsize len = strnlen(str, n);
	gchar *out = g_malloc(dtk_size_add_or_die(len, 1));
	memcpy(out, str, len);
	out[len] = '\0';
	return out;
}

gchar *g_strdup_vprintf(const gchar *format, va_list args)
{
	if (!format)
		return g_strdup("");
	va_list ap;
	va_copy(ap, args);
	int n = vsnprintf(NULL, 0, format, ap);
	va_end(ap);
	if (n < 0)
		return g_strdup("");
	gchar *out = g_malloc((gsize)n + 1);
	va_copy(ap, args);
	vsnprintf(out, (gsize)n + 1, format, ap);
	va_end(ap);
	return out;
}

gchar *g_strdup_printf(const gchar *format, ...)
{
	va_list ap;
	va_start(ap, format);
	gchar *out = g_strdup_vprintf(format, ap);
	va_end(ap);
	return out;
}

gchar *g_strconcat(const gchar *string1, ...)
{
	gsize total = string1 ? strlen(string1) : 0;
	va_list ap;
	va_start(ap, string1);
	for (;;) {
		const gchar *s = va_arg(ap, const gchar *);
		if (!s)
			break;
		total = dtk_size_add_or_die(total, strlen(s));
	}
	va_end(ap);
	gchar *out = g_malloc(dtk_size_add_or_die(total, 1));
	gsize pos = 0;
	if (string1) {
		memcpy(out, string1, strlen(string1));
		pos = strlen(string1);
	}
	va_start(ap, string1);
	for (;;) {
		const gchar *s = va_arg(ap, const gchar *);
		if (!s)
			break;
		gsize l = strlen(s);
		memcpy(out + pos, s, l);
		pos += l;
	}
	va_end(ap);
	out[pos] = '\0';
	return out;
}

gchar *g_strjoin(const gchar *separator, ...)
{
	gsize sep_len = separator ? strlen(separator) : 0;
	gsize total = 0;
	guint count = 0;
	va_list ap;
	va_start(ap, separator);
	for (;;) {
		const gchar *s = va_arg(ap, const gchar *);
		if (!s)
			break;
		total = dtk_size_add_or_die(total, strlen(s));
		count++;
	}
	va_end(ap);
	if (count == 0)
		return g_strdup("");
	if (count > 1) {
		gsize sep_total = dtk_size_mul_or_die(sep_len, (gsize)(count - 1));
		total = dtk_size_add_or_die(total, sep_total);
	}
	gchar *out = g_malloc(dtk_size_add_or_die(total, 1));
	gsize pos = 0;
	va_start(ap, separator);
	for (guint i = 0; i < count; i++) {
		const gchar *s = va_arg(ap, const gchar *);
		if (i > 0 && sep_len) {
			memcpy(out + pos, separator, sep_len);
			pos += sep_len;
		}
		gsize l = strlen(s);
		memcpy(out + pos, s, l);
		pos += l;
	}
	va_end(ap);
	out[pos] = '\0';
	return out;
}

gchar *g_strjoinv(const gchar *separator, gchar **str_array)
{
	if (!str_array)
		return g_strdup("");
	gsize sep_len = separator ? strlen(separator) : 0;
	gsize total = 0;
	for (guint i = 0; str_array[i]; i++) {
		total = dtk_size_add_or_die(total, strlen(str_array[i]));
		if (i && sep_len)
			total = dtk_size_add_or_die(total, sep_len);
	}
	gchar *out = g_malloc(dtk_size_add_or_die(total, 1));
	gsize pos = 0;
	for (guint i = 0; str_array[i]; i++) {
		if (i && sep_len) {
			memcpy(out + pos, separator, sep_len);
			pos += sep_len;
		}
		gsize l = strlen(str_array[i]);
		memcpy(out + pos, str_array[i], l);
		pos += l;
	}
	out[pos] = '\0';
	return out;
}

static gchar **dtk_strsplit_internal(const gchar *string, const gchar *delimiter,
				     gint max_tokens, gboolean set_mode)
{
	if (!string)
		return NULL;
	gsize dlen = delimiter ? strlen(delimiter) : 0;
	if (dlen == 0) {
		/* Upstream splits into single characters for an empty delimiter. */
		gsize len = strlen(string);
		GPtrArray *arr = g_ptr_array_new_with_free_func(g_free);
		gsize pos = 0;
		while (pos < len) {
			if (max_tokens > 0 && arr->len + 1 == (guint)max_tokens) {
				g_ptr_array_add(arr, g_strdup(string + pos));
				pos = len;
				break;
			}
			g_ptr_array_add(arr, g_strndup(string + pos, 1));
			pos++;
		}
		if (arr->len == 0)
			g_ptr_array_add(arr, g_strdup(""));
		g_ptr_array_add(arr, NULL);
		return (gchar **)g_ptr_array_free(arr, FALSE);
	}
	guint cap = 8, n = 0;
	gchar **out = g_malloc(cap * sizeof(*out));
	const gchar *p = string;
	for (;;) {
		if (max_tokens > 0 && n + 1 == (guint)max_tokens) {
			if (n == cap) {
				if (cap > G_MAXUINT / 2) {
					g_free(out);
					dtk_oom();
				}
				cap *= 2;
				out = g_realloc(out, dtk_size_mul_or_die(cap, sizeof(*out)));
			}
			out[n++] = g_strdup(p);
			break;
		}
		const gchar *match = NULL;
		if (set_mode) {
			const gchar *q = p;
			while (*q && !strchr(delimiter, *q))
				q++;
			match = *q ? q : NULL;
		} else {
			match = strstr(p, delimiter);
		}
		if (n >= cap - 1) {
			if (cap > G_MAXUINT / 2) {
				g_free(out);
				dtk_oom();
			}
			cap *= 2;
			out = g_realloc(out, dtk_size_mul_or_die(cap, sizeof(*out)));
		}
		if (!match) {
			out[n++] = g_strdup(p);
			break;
		}
		out[n++] = g_strndup(p, (gsize)(match - p));
		p = match + (set_mode ? 1 : dlen);
	}
	if (n + 1 > cap)
		out = g_realloc(out, dtk_size_mul_or_die((gsize)n + 1, sizeof(*out)));
	out[n] = NULL;
	return out;
}

gchar **g_strsplit(const gchar *string, const gchar *delimiter, gint max_tokens)
{
	return dtk_strsplit_internal(string, delimiter, max_tokens, FALSE);
}

gchar **g_strsplit_set(const gchar *string, const gchar *delimiters, gint max_tokens)
{
	return dtk_strsplit_internal(string, delimiters, max_tokens, TRUE);
}

void g_strfreev(gchar **str_array)
{
	if (!str_array)
		return;
	for (guint i = 0; str_array[i]; i++)
		g_free(str_array[i]);
	g_free(str_array);
}

guint g_strv_length(gchar **str_array)
{
	guint n = 0;
	if (str_array)
		while (str_array[n])
			n++;
	return n;
}

gsize g_strlcpy(gchar *dest, const gchar *src, gsize dest_size)
{
	gsize len = strlen(src);
	if (dest_size > 0) {
		gsize copy = len >= dest_size ? dest_size - 1 : len;
		memcpy(dest, src, copy);
		dest[copy] = '\0';
	}
	return len;
}

gchar *g_stpcpy(gchar *dest, const gchar *src)
{
	gsize len = strlen(src);
	memcpy(dest, src, len + 1);
	return dest + len;
}

gsize g_strlcat(gchar *dest, const gchar *src, gsize dest_size)
{
	gsize dlen = strnlen(dest, dest_size);
	gsize slen = strlen(src);
	if (dlen == dest_size)
		return dest_size + slen;
	gsize avail = dest_size - dlen - 1;
	gsize copy = slen < avail ? slen : avail;
	memcpy(dest + dlen, src, copy);
	dest[dlen + copy] = '\0';
	return dlen + slen;
}

G_GNUC_PURE gint g_strcmp0(const gchar *str1, const gchar *str2)
{
	if (str1 == str2)
		return 0;
	if (!str1)
		return -1;
	if (!str2)
		return 1;
	return strcmp(str1, str2);
}

G_GNUC_PURE gboolean g_str_equal(gconstpointer v1, gconstpointer v2)
{
	if (v1 == v2)
		return TRUE;
	if (!v1 || !v2)
		return FALSE;
	return strcmp((const gchar *)v1, (const gchar *)v2) == 0;
}

G_GNUC_PURE guint g_str_hash(gconstpointer v)
{
	const guchar *p = v;
	guint h = 5381;
	if (!p)
		return 0;
	while (*p)
		h = (h << 5) + h + *p++;
	return h;
}

gchar *g_strchomp(gchar *string)
{
	if (!string)
		return NULL;
	gsize len = strlen(string);
	while (len > 0 && g_ascii_isspace(string[len - 1]))
		string[--len] = '\0';
	return string;
}

gchar *g_strchug(gchar *string)
{
	if (!string)
		return NULL;
	gsize i = 0;
	while (string[i] && g_ascii_isspace(string[i]))
		i++;
	if (i)
		memmove(string, string + i, strlen(string + i) + 1);
	return string;
}

gchar *g_strstrip(gchar *string)
{
	return g_strchomp(g_strchug(string));
}

G_GNUC_PURE gboolean g_str_has_prefix(const gchar *str, const gchar *prefix)
{
	if (!str || !prefix)
		return FALSE;
	gsize n = strlen(prefix);
	return strncmp(str, prefix, n) == 0;
}

G_GNUC_PURE gboolean g_str_has_suffix(const gchar *str, const gchar *suffix)
{
	if (!str || !suffix)
		return FALSE;
	gsize slen = strlen(str), plen = strlen(suffix);
	return plen <= slen && memcmp(str + slen - plen, suffix, plen) == 0;
}

gchar *g_strreverse(gchar *string)
{
	if (!string)
		return NULL;
	gsize n = strlen(string);
	for (gsize i = 0; i < n / 2; i++) {
		gchar t = string[i];
		string[i] = string[n - 1 - i];
		string[n - 1 - i] = t;
	}
	return string;
}

const gchar *g_strerror(gint errnum)
{
	static __thread char buf[256];
	const char *msg = NULL;
#if defined(__GLIBC__) && defined(_GNU_SOURCE)
	msg = strerror_r(errnum, buf, sizeof(buf));
#else
	if (strerror_r(errnum, buf, sizeof(buf)) == 0)
		msg = buf;
#endif
	if (!msg) {
		snprintf(buf, sizeof(buf), "Unknown error %d", errnum);
		msg = buf;
	}
	return msg;
}

const gchar *g_strsignal(gint signum)
{
	(void)signum;
	return "Signal";
}

/* ASCII helpers */
#define DTK_IS_UPPER(c) ((guchar)(c) >= 'A' && (guchar)(c) <= 'Z')
#define DTK_IS_LOWER(c) ((guchar)(c) >= 'a' && (guchar)(c) <= 'z')
#define DTK_IS_DIGIT(c) ((guchar)(c) >= '0' && (guchar)(c) <= '9')

G_GNUC_CONST gchar g_ascii_tolower(gchar c)
{
	return DTK_IS_UPPER(c) ? (gchar)(c + ('a' - 'A')) : c;
}

G_GNUC_CONST gchar g_ascii_toupper(gchar c)
{
	return DTK_IS_LOWER(c) ? (gchar)(c - ('a' - 'A')) : c;
}

G_GNUC_CONST gint g_ascii_digit_value(gchar c)
{
	return DTK_IS_DIGIT(c) ? (gint)(c - '0') : -1;
}

G_GNUC_CONST gint g_ascii_xdigit_value(gchar c)
{
	if (DTK_IS_DIGIT(c))
		return c - '0';
	if (c >= 'a' && c <= 'f')
		return c - 'a' + 10;
	if (c >= 'A' && c <= 'F')
		return c - 'A' + 10;
	return -1;
}

static const guint16 dtk_ascii_table[256] = {
	0x004,0x004,0x004,0x004,0x004,0x004,0x004,0x004,
	0x004,0x104,0x104,0x104,0x104,0x104,0x004,0x004,
	0x004,0x004,0x004,0x004,0x004,0x004,0x004,0x004,
	0x004,0x004,0x004,0x004,0x004,0x004,0x004,0x004,
	0x140,0x0d0,0x0d0,0x0d0,0x0d0,0x0d0,0x0d0,0x0d0,
	0x0d0,0x0d0,0x0d0,0x0d0,0x0d0,0x0d0,0x0d0,0x0d0,
	0x459,0x459,0x459,0x459,0x459,0x459,0x459,0x459,
	0x459,0x459,0x0d0,0x0d0,0x0d0,0x0d0,0x0d0,0x0d0,
	0x0d0,0x653,0x653,0x653,0x653,0x653,0x653,0x253,
	0x253,0x253,0x253,0x253,0x253,0x253,0x253,0x253,
	0x253,0x253,0x253,0x253,0x253,0x253,0x253,0x253,
	0x253,0x253,0x253,0x0d0,0x0d0,0x0d0,0x0d0,0x0d0,
	0x0d0,0x473,0x473,0x473,0x473,0x473,0x473,0x073,
	0x073,0x073,0x073,0x073,0x073,0x073,0x073,0x073,
	0x073,0x073,0x073,0x073,0x073,0x073,0x073,0x073,
	0x073,0x073,0x073,0x0d0,0x0d0,0x0d0,0x0d0,0x004,
	0x000,0x000,0x000,0x000,0x000,0x000,0x000,0x000,
	0x000,0x000,0x000,0x000,0x000,0x000,0x000,0x000,
	0x000,0x000,0x000,0x000,0x000,0x000,0x000,0x000,
	0x000,0x000,0x000,0x000,0x000,0x000,0x000,0x000,
	0x000,0x000,0x000,0x000,0x000,0x000,0x000,0x000,
	0x000,0x000,0x000,0x000,0x000,0x000,0x000,0x000,
	0x000,0x000,0x000,0x000,0x000,0x000,0x000,0x000,
	0x000,0x000,0x000,0x000,0x000,0x000,0x000,0x000,
	0x000,0x000,0x000,0x000,0x000,0x000,0x000,0x000,
	0x000,0x000,0x000,0x000,0x000,0x000,0x000,0x000,
	0x000,0x000,0x000,0x000,0x000,0x000,0x000,0x000,
	0x000,0x000,0x000,0x000,0x000,0x000,0x000,0x000,
	0x000,0x000,0x000,0x000,0x000,0x000,0x000,0x000,
	0x000,0x000,0x000,0x000,0x000,0x000,0x000,0x000,
	0x000,0x000,0x000,0x000,0x000,0x000,0x000,0x000,
	0x000,0x000,0x000,0x000,0x000,0x000,0x000,0x000,
};

const guint16 * const g_ascii_table = dtk_ascii_table;

G_GNUC_CONST gboolean g_ascii_isalnum(gchar c)
{
	return DTK_IS_DIGIT(c) || DTK_IS_UPPER(c) || DTK_IS_LOWER(c);
}

G_GNUC_CONST gboolean g_ascii_isalpha(gchar c)
{
	return DTK_IS_UPPER(c) || DTK_IS_LOWER(c);
}

G_GNUC_CONST gboolean g_ascii_isdigit(gchar c) { return DTK_IS_DIGIT(c); }
G_GNUC_CONST gboolean g_ascii_islower(gchar c) { return DTK_IS_LOWER(c); }
G_GNUC_CONST gboolean g_ascii_isupper(gchar c) { return DTK_IS_UPPER(c); }

G_GNUC_CONST gboolean g_ascii_isspace(gchar c)
{
	return c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == '\f' || c == '\v';
}

G_GNUC_CONST gboolean g_ascii_isxdigit(gchar c) { return g_ascii_xdigit_value(c) >= 0; }
G_GNUC_CONST gboolean g_ascii_iscntrl(gchar c) { return (guchar)c < 0x20 || (guchar)c == 0x7f; }
G_GNUC_CONST gboolean g_ascii_isprint(gchar c) { return (guchar)c >= 0x20 && (guchar)c < 0x7f; }
G_GNUC_CONST gboolean g_ascii_isgraph(gchar c) { return (guchar)c > 0x20 && (guchar)c < 0x7f; }
G_GNUC_CONST gboolean g_ascii_ispunct(gchar c) { return g_ascii_isgraph(c) && !g_ascii_isalnum(c); }

G_GNUC_PURE gint g_ascii_strcasecmp(const gchar *s1, const gchar *s2)
{
	const guchar *p1 = (const guchar *)s1, *p2 = (const guchar *)s2;
	gint c1, c2;
	do {
		c1 = g_ascii_tolower((gchar)*p1);
		c2 = g_ascii_tolower((gchar)*p2);
		if (c1 != c2)
			return c1 - c2;
		p1++;
		p2++;
	} while (c1);
	return 0;
}

G_GNUC_PURE gint g_ascii_strncasecmp(const gchar *s1, const gchar *s2, gsize n)
{
	const guchar *p1 = (const guchar *)s1, *p2 = (const guchar *)s2;
	while (n--) {
		gint c1 = g_ascii_tolower((gchar)*p1);
		gint c2 = g_ascii_tolower((gchar)*p2);
		if (c1 != c2)
			return c1 - c2;
		if (c1 == 0)
			return 0;
		p1++;
		p2++;
	}
	return 0;
}

gchar *g_ascii_strdown(const gchar *str, gssize len)
{
	if (!str)
		return NULL;
	gsize n = len < 0 ? strlen(str) : (gsize)len;
	n = strnlen(str, n);
	gchar *out = g_malloc(n + 1);
	for (gsize i = 0; i < n; i++)
		out[i] = g_ascii_tolower(str[i]);
	out[n] = '\0';
	return out;
}

gchar *g_ascii_strup(const gchar *str, gssize len)
{
	if (!str)
		return NULL;
	gsize n = len < 0 ? strlen(str) : (gsize)len;
	n = strnlen(str, n);
	gchar *out = g_malloc(n + 1);
	for (gsize i = 0; i < n; i++)
		out[i] = g_ascii_toupper(str[i]);
	out[n] = '\0';
	return out;
}

gint64 g_ascii_strtoll(const gchar *nptr, gchar **endptr, guint base)
{
	return (gint64)strtoll(nptr, endptr, (int)base);
}

guint64 g_ascii_strtoull(const gchar *nptr, gchar **endptr, guint base)
{
	return (guint64)strtoull(nptr, endptr, (int)base);
}

gdouble g_ascii_strtod(const gchar *nptr, gchar **endptr)
{
	return strtod(nptr, endptr);
}

/* UTF-8 */
static gsize dtk_utf8_char_len(guchar c)
{
	if (c < 0x80)
		return 1;
	if ((c & 0xe0) == 0xc0)
		return 2;
	if ((c & 0xf0) == 0xe0)
		return 3;
	if ((c & 0xf8) == 0xf0)
		return 4;
	return 0;
}

gunichar g_utf8_get_char(const gchar *p)
{
	const guchar *s = (const guchar *)p;
	if (s[0] < 0x80)
		return s[0];
	if ((s[0] & 0xe0) == 0xc0 && s[1])
		return ((gunichar)(s[0] & 0x1f) << 6) | (s[1] & 0x3f);
	if ((s[0] & 0xf0) == 0xe0 && s[1] && s[2])
		return ((gunichar)(s[0] & 0x0f) << 12) | ((gunichar)(s[1] & 0x3f) << 6) |
		       (s[2] & 0x3f);
	if ((s[0] & 0xf8) == 0xf0 && s[1] && s[2] && s[3])
		return ((gunichar)(s[0] & 0x07) << 18) | ((gunichar)(s[1] & 0x3f) << 12) |
		       ((gunichar)(s[2] & 0x3f) << 6) | (s[3] & 0x3f);
	return (gunichar)-1;
}

gint g_utf8_strlen(const gchar *p, gssize max)
{
	if (!p)
		return 0;
	if (max < 0)
		max = (gssize)strlen(p);
	gint len = 0;
	const gchar *end = p + max;
	while (p < end && *p) {
		gsize n = dtk_utf8_char_len((guchar)*p);
		if (n == 0 || p + n > end)
			break;
		p += n;
		len++;
	}
	return len;
}

gboolean g_utf8_validate(const gchar *str, gssize max_len, const gchar **end)
{
	if (!str) {
		if (end)
			*end = NULL;
		return FALSE;
	}
	if (max_len < 0)
		max_len = (gssize)strlen(str);
	const guchar *p = (const guchar *)str, *limit = p + max_len;
	while (p < limit) {
		if (*p == '\0') {
			if (end)
				*end = (const gchar *)p;
			return FALSE;
		}
		gsize n = dtk_utf8_char_len(*p);
		if (n == 0 || p + n > limit) {
			if (end)
				*end = (const gchar *)p;
			return FALSE;
		}
		for (gsize i = 1; i < n; i++) {
			if ((p[i] & 0xc0) != 0x80) {
				if (end)
					*end = (const gchar *)p;
				return FALSE;
			}
		}
		/* reject overlong encodings and surrogates */
		gunichar c = 0;
		if (n == 2)
			c = ((gunichar)(p[0] & 0x1f) << 6) | (p[1] & 0x3f);
		else if (n == 3)
			c = ((gunichar)(p[0] & 0x0f) << 12) | ((gunichar)(p[1] & 0x3f) << 6) |
			    (p[2] & 0x3f);
		else if (n == 4)
			c = ((gunichar)(p[0] & 0x07) << 18) | ((gunichar)(p[1] & 0x3f) << 12) |
			    ((gunichar)(p[2] & 0x3f) << 6) | (p[3] & 0x3f);
		if ((n == 2 && c < 0x80) || (n == 3 && c < 0x800) || (n == 4 && c < 0x10000) ||
		    c > 0x10ffff || (c >= 0xd800 && c <= 0xdfff)) {
			if (end)
				*end = (const gchar *)p;
			return FALSE;
		}
		p += n;
	}
	if (end)
		*end = (const gchar *)p;
	return TRUE;
}

gunichar g_utf8_get_char_validated(const gchar *p, gssize max_len)
{
	if (!p)
		return (gunichar)-1;
	gsize n = dtk_utf8_char_len((guchar)*p);
	if (n == 0)
		return (gunichar)-1;
	if (max_len >= 0 && (gsize)max_len < n)
		return (gunichar)-2;
	for (gsize i = 1; i < n; i++)
		if ((p[i] & 0xc0) != 0x80)
			return (gunichar)-1;
	return g_utf8_get_char(p);
}

gchar *g_utf8_prev_char(gchar *p)
{
	if (!p)
		return NULL;
	do {
		p--;
	} while (((guchar)*p & 0xc0) == 0x80);
	return p;
}

/* ------------------------------------------------------------------ */
/* Time / path helpers                                                 */
/* ------------------------------------------------------------------ */

gint64 g_get_monotonic_time(void)
{
	struct timespec ts;
	clock_gettime(CLOCK_MONOTONIC, &ts);
	return (gint64)ts.tv_sec * 1000000 + ts.tv_nsec / 1000;
}

gint64 g_get_real_time(void)
{
	struct timespec ts;
	clock_gettime(CLOCK_REALTIME, &ts);
	return (gint64)ts.tv_sec * 1000000 + ts.tv_nsec / 1000;
}

void g_usleep(gulong microseconds)
{
	struct timespec req = { .tv_sec = (time_t)(microseconds / 1000000),
				.tv_nsec = (long)((microseconds % 1000000) * 1000) };
	while (nanosleep(&req, &req) == -1 && errno == EINTR)
		;
}

G_GNUC_PURE gboolean g_path_is_absolute(const gchar *file_name)
{
	return file_name && file_name[0] == '/';
}

gchar *g_path_get_basename(const gchar *file_name)
{
	if (!file_name)
		return NULL;
	gsize len = strlen(file_name);
	while (len > 1 && file_name[len - 1] == '/')
		len--;
	if (len == 1 && file_name[0] == '/')
		return g_strdup("/");
	gsize start = len;
	while (start > 0 && file_name[start - 1] != '/')
		start--;
	return g_strndup(file_name + start, len - start);
}

gchar *g_path_get_dirname(const gchar *file_name)
{
	if (!file_name)
		return NULL;
	gsize len = strlen(file_name);
	while (len > 1 && file_name[len - 1] == '/')
		len--;
	gsize end = len;
	while (end > 0 && file_name[end - 1] != '/')
		end--;
	while (end > 1 && file_name[end - 1] == '/')
		end--;
	if (end == 0)
		return g_strdup(".");
	return g_strndup(file_name, end);
}

gchar *g_get_current_dir(void)
{
	char buf[PATH_MAX];
	if (getcwd(buf, sizeof(buf)))
		return g_strdup(buf);
	return g_strdup(".");
}

gchar *g_build_filename(const gchar *first_element, ...)
{
	if (!first_element)
		return NULL;
	gsize cap = dtk_size_add_or_die(strlen(first_element), 16), len = 0;
	gchar *out = g_malloc(cap);
	va_list ap;
	va_start(ap, first_element);
	const gchar *part = first_element;
	gboolean first = TRUE;
	while (part) {
		gsize plen = strlen(part);
		if (plen > 0) {
			gsize need = dtk_size_add_or_die(dtk_size_add_or_die(len, plen), 2);
			if (need > cap) {
				while (cap < need) {
					if (cap > G_MAXSIZE / 2) {
						cap = need;
						break;
					}
					cap *= 2;
				}
				out = g_realloc(out, cap);
			}
			if (!first && (len == 0 || out[len - 1] != '/') && part[0] != '/')
				out[len++] = '/';
			else if (len > 0 && out[len - 1] == '/' && part[0] == '/')
				part++;
			plen = strlen(part);
			memcpy(out + len, part, plen);
			len += plen;
			first = FALSE;
		}
		part = va_arg(ap, const gchar *);
	}
	va_end(ap);
	if (len == 0)
		out[len++] = '.';
	out[len] = '\0';
	return out;
}

gboolean g_file_test(const gchar *filename, gint test)
{
	struct stat st;
	if (!filename)
		return FALSE;
	if (test & G_FILE_TEST_EXISTS) {
		if (lstat(filename, &st) == 0)
			return TRUE;
	}
	if (test & (G_FILE_TEST_IS_REGULAR | G_FILE_TEST_IS_DIR | G_FILE_TEST_IS_SYMLINK)) {
		if (lstat(filename, &st) != 0)
			return FALSE;
		if ((test & G_FILE_TEST_IS_SYMLINK) && S_ISLNK(st.st_mode))
			return TRUE;
		if ((test & G_FILE_TEST_IS_REGULAR) && S_ISREG(st.st_mode))
			return TRUE;
		if ((test & G_FILE_TEST_IS_DIR) && S_ISDIR(st.st_mode))
			return TRUE;
	}
	if (test & G_FILE_TEST_IS_EXECUTABLE)
		return access(filename, X_OK) == 0;
	return FALSE;
}

/* ------------------------------------------------------------------ */
/* GList / GSList / GQueue                                             */
/* ------------------------------------------------------------------ */

GList *g_list_alloc(void)
{
	return g_malloc0(sizeof(GList));
}

static GList *dtk_list_find_last(GList *list)
{
	if (!list)
		return NULL;
	while (list->next)
		list = list->next;
	return list;
}

GList *g_list_append(GList *list, gpointer data)
{
	GList *node = g_malloc0(sizeof(GList));
	node->data = data;
	if (!list)
		return node;
	GList *last = dtk_list_find_last(list);
	last->next = node;
	node->prev = last;
	return list;
}

GList *g_list_prepend(GList *list, gpointer data)
{
	GList *node = g_malloc0(sizeof(GList));
	node->data = data;
	node->next = list;
	if (list)
		list->prev = node;
	return node;
}

GList *g_list_insert(GList *list, gpointer data, gint position)
{
	if (position < 0)
		return g_list_append(list, data);
	if (position == 0)
		return g_list_prepend(list, data);
	GList *prev = g_list_nth(list, (guint)position - 1);
	if (!prev)
		return g_list_append(list, data);
	GList *node = g_malloc0(sizeof(GList));
	node->data = data;
	node->next = prev->next;
	node->prev = prev;
	if (prev->next)
		prev->next->prev = node;
	prev->next = node;
	return list;
}

GList *g_list_insert_sorted(GList *list, gpointer data, GCompareFunc func)
{
	if (!func)
		return list;
	GList *node = g_malloc0(sizeof(GList));
	node->data = data;
	if (!list)
		return node;
	GList *cur = list;
	while (cur && func(cur->data, data) <= 0)
		cur = cur->next;
	if (!cur) {
		GList *last = dtk_list_find_last(list);
		last->next = node;
		node->prev = last;
		return list;
	}
	node->next = cur;
	node->prev = cur->prev;
	if (cur->prev)
		cur->prev->next = node;
	else
		list = node;
	cur->prev = node;
	return list;
}

GList *g_list_remove_link(GList *list, GList *llink)
{
	if (!llink)
		return list;
	if (llink->prev)
		llink->prev->next = llink->next;
	else
		list = llink->next;
	if (llink->next)
		llink->next->prev = llink->prev;
	llink->next = llink->prev = NULL;
	return list;
}

GList *g_list_insert_before_link(GList *list, GList *sibling, GList *link_)
{
	g_return_val_if_fail(link_ != NULL, list);
	if (!sibling) {
		if (!list) {
			link_->prev = NULL;
			link_->next = NULL;
			return link_;
		}
		GList *last = dtk_list_find_last(list);
		last->next = link_;
		link_->prev = last;
		link_->next = NULL;
		return list;
	}
	link_->next = sibling;
	link_->prev = sibling->prev;
	if (sibling->prev)
		sibling->prev->next = link_;
	else
		list = link_;
	sibling->prev = link_;
	return list;
}

GList *g_list_insert_before(GList *list, GList *sibling, gpointer data)
{
	GList *link = g_malloc0(sizeof(GList));
	link->data = data;
	return g_list_insert_before_link(list, sibling, link);
}

GList *g_list_delete_link(GList *list, GList *link_)
{
	list = g_list_remove_link(list, link_);
	g_free(link_);
	return list;
}

GList *g_list_remove(GList *list, gconstpointer data)
{
	GList *cur = g_list_find(list, data);
	if (!cur)
		return list;
	return g_list_delete_link(list, cur);
}

GList *g_list_remove_all(GList *list, gconstpointer data)
{
	GList *cur = list;
	while (cur) {
		GList *next = cur->next;
		if (cur->data == data)
			list = g_list_delete_link(list, cur);
		cur = next;
	}
	return list;
}

void g_list_free(GList *list)
{
	while (list) {
		GList *next = list->next;
		g_free(list);
		list = next;
	}
}

void g_list_free_1(GList *list)
{
	g_free(list);
}

void g_clear_list(GList **list_ptr, GDestroyNotify destroy)
{
	GList *list;
	if (!list_ptr)
		return;
	list = *list_ptr;
	if (!list)
		return;
	*list_ptr = NULL;
	if (destroy)
		g_list_free_full(list, destroy);
	else
		g_list_free(list);
}

void g_clear_slist(GSList **list_ptr, GDestroyNotify destroy)
{
	GSList *list;
	if (!list_ptr)
		return;
	list = *list_ptr;
	if (!list)
		return;
	*list_ptr = NULL;
	if (destroy)
		g_slist_free_full(list, destroy);
	else
		g_slist_free(list);
}

void g_list_free_full(GList *list, GDestroyNotify free_func)
{
	while (list) {
		GList *next = list->next;
		if (free_func)
			free_func(list->data);
		g_free(list);
		list = next;
	}
}

GList *g_list_find(GList *list, gconstpointer data)
{
	for (GList *l = list; l; l = l->next)
		if (l->data == data)
			return l;
	return NULL;
}

GList *g_list_find_custom(GList *list, gconstpointer data, GCompareFunc func)
{
	if (!func)
		return NULL;
	for (GList *l = list; l; l = l->next)
		if (func(l->data, data) == 0)
			return l;
	return NULL;
}

GList *g_list_nth(GList *list, guint n)
{
	for (GList *l = list; l; l = l->next, n--)
		if (n == 0)
			return l;
	return NULL;
}

gpointer g_list_nth_data(GList *list, guint n)
{
	GList *l = g_list_nth(list, n);
	return l ? l->data : NULL;
}

GList *g_list_last(GList *list) { return dtk_list_find_last(list); }

GList *g_list_first(GList *list)
{
	if (!list)
		return NULL;
	while (list->prev)
		list = list->prev;
	return list;
}

guint g_list_length(GList *list)
{
	guint n = 0;
	for (; list; list = list->next)
		n++;
	return n;
}

gint g_list_index(GList *list, gconstpointer data)
{
	gint i = 0;
	for (; list; list = list->next, i++)
		if (list->data == data)
			return i;
	return -1;
}

gint g_list_position(GList *list, GList *llink)
{
	gint i = 0;
	for (; list; list = list->next, i++)
		if (list == llink)
			return i;
	return -1;
}

GList *g_list_copy(GList *list)
{
	GList *head = NULL, *tail = NULL;
	for (; list; list = list->next) {
		GList *n = g_malloc0(sizeof(GList));
		n->data = list->data;
		if (tail)
			tail->next = n, n->prev = tail;
		else
			head = n;
		tail = n;
	}
	return head;
}

GList *g_list_reverse(GList *list)
{
	GList *prev = NULL;
	while (list) {
		GList *next = list->next;
		list->next = prev;
		list->prev = next;
		prev = list;
		list = next;
	}
	return prev;
}

GList *g_list_concat(GList *list1, GList *list2)
{
	if (!list1)
		return list2;
	if (!list2)
		return list1;
	if (list1 == list2)
		return list1;
	GList *last = dtk_list_find_last(list1);
	last->next = list2;
	list2->prev = last;
	return list1;
}

void g_list_foreach(GList *list, GFunc func, gpointer user_data)
{
	if (!func)
		return;
	while (list) {
		GList *next = list->next;
		func(list->data, user_data);
		list = next;
	}
}

static GList *dtk_list_merge(GList *a, GList *b, GCompareFunc cmp)
{
	GList *head = NULL, *tail = NULL;
	while (a && b) {
		GList *pick;
		if (cmp(a->data, b->data) <= 0) {
			pick = a;
			a = a->next;
		} else {
			pick = b;
			b = b->next;
		}
		pick->prev = tail;
		pick->next = NULL;
		if (tail)
			tail->next = pick;
		else
			head = pick;
		tail = pick;
	}
	GList *rest = a ? a : b;
	if (tail) {
		tail->next = rest;
		if (rest)
			rest->prev = tail;
		return head;
	}
	if (rest)
		rest->prev = NULL;
	return rest;
}

GList *g_list_sort(GList *list, GCompareFunc compare_func)
{
	if (!list || !list->next || !compare_func)
		return list;
	GList *slow = list, *fast = list->next;
	while (fast && fast->next) {
		slow = slow->next;
		fast = fast->next->next;
	}
	GList *right = slow->next;
	slow->next = NULL;
	if (right)
		right->prev = NULL;
	GList *left = g_list_sort(list, compare_func);
	right = g_list_sort(right, compare_func);
	return dtk_list_merge(left, right, compare_func);
}

/* Singly linked list */
GSList *g_slist_append(GSList *list, gpointer data)
{
	GSList *node = g_malloc0(sizeof(GSList));
	node->data = data;
	if (!list)
		return node;
	GSList *last = list;
	while (last->next)
		last = last->next;
	last->next = node;
	return list;
}

GSList *g_slist_prepend(GSList *list, gpointer data)
{
	GSList *node = g_malloc0(sizeof(GSList));
	node->data = data;
	node->next = list;
	return node;
}

GSList *g_slist_insert(GSList *list, gpointer data, gint position)
{
	if (position < 0)
		return g_slist_append(list, data);
	if (position == 0)
		return g_slist_prepend(list, data);
	GSList *prev = g_slist_nth(list, (guint)position - 1);
	if (!prev)
		return g_slist_append(list, data);
	GSList *node = g_malloc0(sizeof(GSList));
	node->data = data;
	node->next = prev->next;
	prev->next = node;
	return list;
}

GSList *g_slist_insert_sorted(GSList *list, gpointer data, GCompareFunc func)
{
	if (!func)
		return list;
	GSList *node = g_malloc0(sizeof(GSList));
	node->data = data;
	GSList **pp = &list;
	while (*pp && func((*pp)->data, data) <= 0)
		pp = &(*pp)->next;
	node->next = *pp;
	*pp = node;
	return list;
}

GSList *g_slist_remove_link(GSList *list, GSList *link_)
{
	GSList **pp = &list;
	while (*pp) {
		if (*pp == link_)
			break;
		pp = &(*pp)->next;
	}
	if (*pp) {
		*pp = link_->next;
		link_->next = NULL;
	}
	return list;
}

GSList *g_slist_delete_link(GSList *list, GSList *link_)
{
	list = g_slist_remove_link(list, link_);
	g_free(link_);
	return list;
}

GSList *g_slist_remove(GSList *list, gconstpointer data)
{
	GSList *link = g_slist_find(list, data);
	return link ? g_slist_delete_link(list, link) : list;
}

GSList *g_slist_remove_all(GSList *list, gconstpointer data)
{
	GSList **pp = &list;
	while (*pp) {
		if ((*pp)->data == data) {
			GSList *dead = *pp;
			*pp = dead->next;
			g_free(dead);
		} else {
			pp = &(*pp)->next;
		}
	}
	return list;
}

void g_slist_free(GSList *list)
{
	while (list) {
		GSList *next = list->next;
		g_free(list);
		list = next;
	}
}

void g_slist_free_1(GSList *list) { g_free(list); }

void g_slist_free_full(GSList *list, GDestroyNotify free_func)
{
	while (list) {
		GSList *next = list->next;
		if (free_func)
			free_func(list->data);
		g_free(list);
		list = next;
	}
}

GSList *g_slist_find(GSList *list, gconstpointer data)
{
	for (; list; list = list->next)
		if (list->data == data)
			return list;
	return NULL;
}

GSList *g_slist_find_custom(GSList *list, gconstpointer data, GCompareFunc func)
{
	if (!func)
		return NULL;
	for (; list; list = list->next)
		if (func(list->data, data) == 0)
			return list;
	return NULL;
}

GSList *g_slist_nth(GSList *list, guint n)
{
	for (; list; list = list->next, n--)
		if (n == 0)
			return list;
	return NULL;
}

gpointer g_slist_nth_data(GSList *list, guint n)
{
	GSList *l = g_slist_nth(list, n);
	return l ? l->data : NULL;
}

GSList *g_slist_last(GSList *list)
{
	if (!list)
		return NULL;
	while (list->next)
		list = list->next;
	return list;
}

guint g_slist_length(GSList *list)
{
	guint n = 0;
	for (; list; list = list->next)
		n++;
	return n;
}

gint g_slist_index(GSList *list, gconstpointer data)
{
	gint i = 0;
	for (; list; list = list->next, i++)
		if (list->data == data)
			return i;
	return -1;
}

GSList *g_slist_copy(GSList *list)
{
	GSList *head = NULL, *tail = NULL;
	for (; list; list = list->next) {
		GSList *n = g_malloc0(sizeof(GSList));
		n->data = list->data;
		if (tail)
			tail->next = n;
		else
			head = n;
		tail = n;
	}
	return head;
}

GSList *g_slist_reverse(GSList *list)
{
	GSList *prev = NULL;
	while (list) {
		GSList *next = list->next;
		list->next = prev;
		prev = list;
		list = next;
	}
	return prev;
}

GSList *g_slist_concat(GSList *list1, GSList *list2)
{
	if (!list1)
		return list2;
	if (!list2)
		return list1;
	if (list1 == list2)
		return list1;
	GSList *last = list1;
	while (last->next)
		last = last->next;
	last->next = list2;
	return list1;
}

void g_slist_foreach(GSList *list, GFunc func, gpointer user_data)
{
	if (!func)
		return;
	while (list) {
		GSList *next = list->next;
		func(list->data, user_data);
		list = next;
	}
}

static GSList *dtk_slist_merge(GSList *a, GSList *b, GCompareFunc cmp)
{
	GSList *head = NULL, **pp = &head;
	while (a && b) {
		if (cmp(a->data, b->data) <= 0) {
			*pp = a;
			a = a->next;
		} else {
			*pp = b;
			b = b->next;
		}
		pp = &(*pp)->next;
	}
	*pp = a ? a : b;
	return head;
}

GSList *g_slist_sort(GSList *list, GCompareFunc compare_func)
{
	if (!list || !list->next || !compare_func)
		return list;
	GSList *slow = list, *fast = list->next;
	while (fast && fast->next) {
		slow = slow->next;
		fast = fast->next->next;
	}
	GSList *right = slow->next;
	slow->next = NULL;
	return dtk_slist_merge(g_slist_sort(list, compare_func),
			       g_slist_sort(right, compare_func), compare_func);
}

/* GQueue */
GQueue *g_queue_new(void) { return g_malloc0(sizeof(GQueue)); }

void g_queue_clear(GQueue *queue)
{
	if (!queue)
		return;
	g_list_free(queue->head);
	queue->head = queue->tail = NULL;
	queue->length = 0;
}

void g_queue_free(GQueue *queue)
{
	if (!queue)
		return;
	g_queue_clear(queue);
	g_free(queue);
}

void g_queue_free_full(GQueue *queue, GDestroyNotify free_func)
{
	if (!queue)
		return;
	if (free_func) {
		for (GList *l = queue->head; l; l = l->next)
			free_func(l->data);
	}
	g_queue_free(queue);
}

G_GNUC_PURE gboolean g_queue_is_empty(GQueue *queue) { return !queue || queue->length == 0; }
G_GNUC_PURE guint g_queue_get_length(GQueue *queue) { return queue ? queue->length : 0; }

void g_queue_push_head(GQueue *queue, gpointer data)
{
	if (!queue)
		return;
	if (G_UNLIKELY(queue->length == G_MAXUINT)) {
		g_warning("%s: queue length overflow", G_STRFUNC);
		return;
	}
	queue->head = g_list_prepend(queue->head, data);
	if (!queue->tail)
		queue->tail = queue->head;
	queue->length++;
}

void g_queue_push_tail(GQueue *queue, gpointer data)
{
	if (!queue)
		return;
	if (G_UNLIKELY(queue->length == G_MAXUINT)) {
		g_warning("%s: queue length overflow", G_STRFUNC);
		return;
	}
	GList *node = g_malloc0(sizeof(GList));
	node->data = data;
	node->prev = queue->tail;
	if (queue->tail)
		queue->tail->next = node;
	else
		queue->head = node;
	queue->tail = node;
	queue->length++;
}

gpointer g_queue_pop_head(GQueue *queue)
{
	if (!queue || !queue->head)
		return NULL;
	GList *node = queue->head;
	gpointer data = node->data;
	queue->head = node->next;
	if (queue->head)
		queue->head->prev = NULL;
	else
		queue->tail = NULL;
	g_free(node);
	if (queue->length > 0)
		queue->length--;
	return data;
}

gpointer g_queue_pop_tail(GQueue *queue)
{
	if (!queue || !queue->tail)
		return NULL;
	GList *node = queue->tail;
	gpointer data = node->data;
	queue->tail = node->prev;
	if (queue->tail)
		queue->tail->next = NULL;
	else
		queue->head = NULL;
	g_free(node);
	if (queue->length > 0)
		queue->length--;
	return data;
}

G_GNUC_PURE gpointer g_queue_peek_head(GQueue *queue)
{
	return queue && queue->head ? queue->head->data : NULL;
}

G_GNUC_PURE gpointer g_queue_peek_tail(GQueue *queue)
{
	return queue && queue->tail ? queue->tail->data : NULL;
}

G_GNUC_PURE gpointer g_queue_peek_nth(GQueue *queue, guint n)
{
	return queue ? g_list_nth_data(queue->head, n) : NULL;
}

GList *g_queue_find(GQueue *queue, gconstpointer data)
{
	return queue ? g_list_find(queue->head, data) : NULL;
}

void g_queue_foreach(GQueue *queue, GFunc func, gpointer user_data)
{
	if (queue && func)
		g_list_foreach(queue->head, func, user_data);
}

void g_queue_reverse(GQueue *queue)
{
	if (!queue)
		return;
	queue->head = g_list_reverse(queue->head);
	queue->tail = queue->head;
	while (queue->tail && queue->tail->next)
		queue->tail = queue->tail->next;
}

/* ------------------------------------------------------------------ */
/* GArray / GPtrArray / GByteArray                                     */
/* ------------------------------------------------------------------ */

typedef struct {
	GArray array;
	guint alloc;
	guint elt_size;
	gint ref_count;
	guint zero_terminated : 1;
	GDestroyNotify clear_func;
} GRealArray;

typedef struct {
	GPtrArray array;
	guint alloc;
	gint ref_count;
	GDestroyNotify element_free_func;
	guint null_terminated : 1;
} GRealPtrArray;

typedef struct {
	GByteArray array;
	guint alloc;
	gint ref_count;
} GRealByteArray;

/* Refcount helpers: return TRUE when a reference was successfully taken. */
static gboolean dtk_rc_inc(gint *rc)
{
	gint old = __atomic_load_n(rc, __ATOMIC_RELAXED);
	for (;;) {
		if (old <= 0) {
			g_warning("%s: ref_count <= 0", G_STRFUNC);
			return FALSE;
		}
		if (old == G_MAXINT) {
			g_warning("%s: ref_count overflow", G_STRFUNC);
			return FALSE;
		}
		if (__atomic_compare_exchange_n(rc, &old, old + 1, FALSE,
						__ATOMIC_RELAXED, __ATOMIC_RELAXED))
			return TRUE;
	}
}

/* Returns 1 if this dropped the last reference, 0 if still referenced,
 * -1 for an invalid refcount. */
static gint dtk_rc_dec(gint *rc)
{
	gint old = __atomic_load_n(rc, __ATOMIC_ACQUIRE);
	for (;;) {
		if (old <= 0) {
			g_warning("%s: ref_count <= 0", G_STRFUNC);
			return -1;
		}
		if (__atomic_compare_exchange_n(rc, &old, old - 1, FALSE,
						__ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE))
			return old == 1 ? 1 : 0;
	}
}

/* Generic merge sort used by arrays; compare receives pointers to elements. */
static void dtk_merge_sort(gchar *base, gchar *tmp, guint n, guint elt_size,
			   GCompareDataFunc cmp, gpointer user_data)
{
	if (n < 2)
		return;
	guint mid = n / 2;
	dtk_merge_sort(base, tmp, mid, elt_size, cmp, user_data);
	dtk_merge_sort(base + (gsize)mid * elt_size, tmp, n - mid, elt_size, cmp, user_data);
	guint i = 0, j = mid, k = 0;
	while (i < mid && j < n) {
		gchar *a = base + (gsize)i * elt_size;
		gchar *b = base + (gsize)j * elt_size;
		if (cmp(a, b, user_data) <= 0) {
			memcpy(tmp + (gsize)k * elt_size, a, elt_size);
			i++;
		} else {
			memcpy(tmp + (gsize)k * elt_size, b, elt_size);
			j++;
		}
		k++;
	}
	while (i < mid) {
		memcpy(tmp + (gsize)k * elt_size, base + (gsize)i * elt_size, elt_size);
		i++;
		k++;
	}
	while (j < n) {
		memcpy(tmp + (gsize)k * elt_size, base + (gsize)j * elt_size, elt_size);
		j++;
		k++;
	}
	memcpy(base, tmp, (gsize)n * elt_size);
}

static GRealArray *dtk_array_real(GArray *array)
{
	return (GRealArray *)array;
}

static void dtk_array_clear_element(GRealArray *real, guint index_)
{
	if (real && real->clear_func && real->array.data && index_ < real->array.len)
		real->clear_func(real->array.data + (gsize)index_ * real->elt_size);
}

static void dtk_array_clear_all(GRealArray *real)
{
	if (!real || !real->clear_func || !real->array.data)
		return;
	for (guint i = 0; i < real->array.len; i++)
		real->clear_func(real->array.data + (gsize)i * real->elt_size);
}

/* Returns FALSE if the requested capacity cannot be represented safely. */
static gboolean dtk_array_ensure(GRealArray *real, guint need)
{
	guint extra = real->zero_terminated ? 1 : 0;
	if (need > G_MAXUINT - extra)
		return FALSE;
	guint target = need + extra;
	if (target == 0)
		return TRUE;
	if (real->array.data && real->alloc >= target)
		return TRUE;
	guint n = real->alloc ? real->alloc : 16;
	if (n < target) {
		while (n < target) {
			if (n > G_MAXUINT / 2) {
				n = target;
				break;
			}
			n *= 2;
		}
	}
	if (n < target)
		return FALSE;
	gsize bytes = dtk_size_mul_or_die(n, real->elt_size);
	gchar *data = g_realloc(real->array.data, bytes);
	/* zero newly allocated region (including trailing terminator slot) */
	gsize old_bytes = (gsize)real->alloc * real->elt_size;
	memset(data + old_bytes, 0, bytes - old_bytes);
	real->array.data = data;
	real->alloc = n;
	return TRUE;
}

static void dtk_array_terminate(GRealArray *real)
{
	if (real->zero_terminated && real->array.data)
		memset(real->array.data + (gsize)real->array.len * real->elt_size, 0,
		       real->elt_size);
}

GArray *g_array_sized_new(gboolean zero_terminated, gboolean clear_, guint element_size,
			  guint reserved_size)
{
	g_return_val_if_fail(element_size > 0, NULL);
	GRealArray *real = g_malloc0(sizeof(*real));
	real->elt_size = element_size;
	real->ref_count = 1;
	real->zero_terminated = zero_terminated ? 1 : 0;
	real->array.len = 0;
	real->array.data = NULL;
	real->alloc = 0;
	(void)clear_;
	if (reserved_size && !dtk_array_ensure(real, reserved_size)) {
		g_warning("g_array_sized_new: requested size is too large");
		g_free(real);
		return NULL;
	}
	dtk_array_terminate(real);
	return &real->array;
}

GArray *g_array_new(gboolean zero_terminated, gboolean clear_, guint element_size)
{
	return g_array_sized_new(zero_terminated, clear_, element_size, 0);
}

GArray *g_array_ref(GArray *array)
{
	if (!array)
		return NULL;
	GRealArray *real = dtk_array_real(array);
	if (!dtk_rc_inc(&real->ref_count))
		return array;
	return array;
}

void g_array_unref(GArray *array)
{
	if (!array)
		return;
	GRealArray *real = dtk_array_real(array);
	if (dtk_rc_dec(&real->ref_count) == 1) {
		dtk_array_clear_all(real);
		g_free(real->array.data);
		g_free(real);
	}
}

gchar *g_array_free(GArray *array, gboolean free_segment)
{
	if (!array)
		return NULL;
	GRealArray *real = dtk_array_real(array);
	gint last = dtk_rc_dec(&real->ref_count);
	if (last < 0)
		return NULL;
	if (last == 1) {
		gchar *data = NULL;
		if (free_segment) {
			dtk_array_clear_all(real);
			g_free(real->array.data);
		} else {
			data = real->array.data;
		}
		g_free(real);
		return data;
	}
	if (free_segment)
		return NULL;
	gsize n = (gsize)real->array.len + (real->zero_terminated ? 1 : 0);
	gsize bytes = dtk_size_mul_or_die(n, real->elt_size);
	if (!real->array.data || bytes == 0)
		return NULL;
	return g_memdup2(real->array.data, bytes);
}

GArray *g_array_append_vals(GArray *array, gconstpointer data, guint len)
{
	g_return_val_if_fail(array != NULL, NULL);
	g_return_val_if_fail(data != NULL || len == 0, array);
	if (len == 0)
		return array;
	GRealArray *real = dtk_array_real(array);
	if (len > G_MAXUINT - real->array.len) {
		g_warning("g_array_append_vals: array length overflow");
		return array;
	}
	if (!dtk_array_ensure(real, real->array.len + len)) {
		g_warning("g_array_append_vals: array size overflow");
		return array;
	}
	memcpy(real->array.data + (gsize)real->array.len * real->elt_size, data,
	       (gsize)len * real->elt_size);
	real->array.len += len;
	dtk_array_terminate(real);
	return array;
}

GArray *g_array_prepend_vals(GArray *array, gconstpointer data, guint len)
{
	return g_array_insert_vals(array, 0, data, len);
}

GArray *g_array_insert_vals(GArray *array, guint index_, gconstpointer data, guint len)
{
	g_return_val_if_fail(array != NULL && index_ <= array->len, array);
	g_return_val_if_fail(data != NULL || len == 0, array);
	if (len == 0)
		return array;
	GRealArray *real = dtk_array_real(array);
	if (len > G_MAXUINT - real->array.len) {
		g_warning("g_array_insert_vals: array length overflow");
		return array;
	}
	if (!dtk_array_ensure(real, real->array.len + len)) {
		g_warning("g_array_insert_vals: array size overflow");
		return array;
	}
	gsize off = (gsize)index_ * real->elt_size;
	gsize tail = (gsize)(real->array.len - index_) * real->elt_size;
	memmove(real->array.data + off + (gsize)len * real->elt_size,
		real->array.data + off, tail);
	memcpy(real->array.data + off, data, (gsize)len * real->elt_size);
	real->array.len += len;
	dtk_array_terminate(real);
	return array;
}

GArray *g_array_set_size(GArray *array, guint length)
{
	g_return_val_if_fail(array != NULL, NULL);
	GRealArray *real = dtk_array_real(array);
	if (length < real->array.len && real->clear_func) {
		for (guint i = length; i < real->array.len; i++)
			dtk_array_clear_element(real, i);
	}
	if (length > real->array.len) {
		if (!dtk_array_ensure(real, length)) {
			g_warning("g_array_set_size: array size overflow");
			return array;
		}
		memset(real->array.data + (gsize)real->array.len * real->elt_size, 0,
		       (gsize)(length - real->array.len) * real->elt_size);
	}
	real->array.len = length;
	dtk_array_terminate(real);
	return array;
}

GArray *g_array_remove_index(GArray *array, guint index_)
{
	g_return_val_if_fail(array != NULL && index_ < array->len, array);
	GRealArray *real = dtk_array_real(array);
	dtk_array_clear_element(real, index_);
	gsize off = (gsize)index_ * real->elt_size;
	memmove(real->array.data + off, real->array.data + off + real->elt_size,
		(gsize)(real->array.len - index_ - 1) * real->elt_size);
	real->array.len--;
	dtk_array_terminate(real);
	return array;
}

GArray *g_array_remove_index_fast(GArray *array, guint index_)
{
	g_return_val_if_fail(array != NULL && index_ < array->len, array);
	GRealArray *real = dtk_array_real(array);
	dtk_array_clear_element(real, index_);
	if (index_ != real->array.len - 1)
		memcpy(real->array.data + (gsize)index_ * real->elt_size,
		       real->array.data + (gsize)(real->array.len - 1) * real->elt_size,
		       real->elt_size);
	real->array.len--;
	dtk_array_terminate(real);
	return array;
}

GArray *g_array_remove_range(GArray *array, guint index_, guint length)
{
	g_return_val_if_fail(array != NULL && index_ <= array->len, array);
	if (length == 0 || index_ == array->len)
		return array;
	GRealArray *real = dtk_array_real(array);
	if (length > real->array.len - index_)
		length = real->array.len - index_;
	if (real->clear_func) {
		for (guint i = 0; i < length; i++)
			dtk_array_clear_element(real, index_ + i);
	}
	gsize off = (gsize)index_ * real->elt_size;
	memmove(real->array.data + off, real->array.data + off + (gsize)length * real->elt_size,
		(gsize)(real->array.len - index_ - length) * real->elt_size);
	real->array.len -= length;
	dtk_array_terminate(real);
	return array;
}

void g_array_sort_with_data(GArray *array, GCompareDataFunc compare_func, gpointer user_data)
{
	if (!array || array->len < 2 || !compare_func || !array->data)
		return;
	GRealArray *real = dtk_array_real(array);
	gsize bytes = dtk_size_mul_or_die((gsize)array->len, real->elt_size);
	gchar *tmp = g_malloc(bytes);
	dtk_merge_sort(array->data, tmp, array->len, real->elt_size, compare_func, user_data);
	g_free(tmp);
}

static gint dtk_cmp_no_data(gconstpointer a, gconstpointer b, gpointer user_data)
{
	GCompareFunc f = (GCompareFunc)(void (*)(void))user_data;
	return f(a, b);
}

void g_array_sort(GArray *array, GCompareFunc compare_func)
{
	if (!compare_func)
		return;
	g_array_sort_with_data(array,
			       (GCompareDataFunc)(void (*)(void))dtk_cmp_no_data,
			       (gpointer)(void (*)(void))compare_func);
}

/* GPtrArray */
static GRealPtrArray *dtk_ptr_real(GPtrArray *array)
{
	return (GRealPtrArray *)array;
}

static gboolean dtk_ptr_ensure(GRealPtrArray *real, guint need)
{
	if (need <= real->alloc && (real->array.pdata || need == 0))
		return TRUE;
	guint n = real->alloc ? real->alloc : 16;
	if (n < need) {
		while (n < need) {
			if (n > G_MAXUINT / 2) {
				n = need;
				break;
			}
			n *= 2;
		}
	}
	if (n < need)
		return FALSE;
	gsize bytes = dtk_size_mul_or_die(n, sizeof(gpointer));
	real->array.pdata = g_realloc(real->array.pdata, bytes);
	real->alloc = n;
	return TRUE;
}

GPtrArray *g_ptr_array_new_full(guint reserved_size, GDestroyNotify element_free_func)
{
	GRealPtrArray *real = g_malloc0(sizeof(*real));
	real->ref_count = 1;
	real->element_free_func = element_free_func;
	if (reserved_size && !dtk_ptr_ensure(real, reserved_size)) {
		g_warning("g_ptr_array_new_full: requested size is too large");
		g_free(real);
		return NULL;
	}
	return &real->array;
}

GPtrArray *g_ptr_array_new_with_free_func(GDestroyNotify element_free_func)
{
	return g_ptr_array_new_full(0, element_free_func);
}

GPtrArray *g_ptr_array_new_null_terminated(guint reserved_size, GDestroyNotify element_free_func,
					   gboolean null_terminated)
{
	GPtrArray *array = g_ptr_array_new_full(reserved_size + (null_terminated ? 1 : 0),
						element_free_func);
	if (array && null_terminated) {
		GRealPtrArray *real = dtk_ptr_real(array);
		real->null_terminated = TRUE;
		if (dtk_ptr_ensure(real, 1))
			real->array.pdata[0] = NULL;
	}
	return array;
}

void g_ptr_array_set_free_func(GPtrArray *array, GDestroyNotify element_free_func)
{
	if (!array)
		return;
	GRealPtrArray *real = dtk_ptr_real(array);
	real->element_free_func = element_free_func;
}

void g_array_set_clear_func(GArray *array, GDestroyNotify clear_func)
{
	if (!array)
		return;
	GRealArray *real = dtk_array_real(array);
	real->clear_func = clear_func;
}

GPtrArray *g_ptr_array_sized_new(guint reserved_size)
{
	return g_ptr_array_new_full(reserved_size, NULL);
}

GPtrArray *g_ptr_array_new(void)
{
	return g_ptr_array_new_full(0, NULL);
}

GPtrArray *g_ptr_array_ref(GPtrArray *array)
{
	if (!array)
		return NULL;
	GRealPtrArray *real = dtk_ptr_real(array);
	(void)dtk_rc_inc(&real->ref_count);
	return array;
}

void g_ptr_array_unref(GPtrArray *array)
{
	if (!array)
		return;
	GRealPtrArray *real = dtk_ptr_real(array);
	if (dtk_rc_dec(&real->ref_count) == 1) {
		if (real->element_free_func)
			for (guint i = 0; i < real->array.len; i++)
				real->element_free_func(real->array.pdata[i]);
		g_free(real->array.pdata);
		g_free(real);
	}
}

gpointer *g_ptr_array_free(GPtrArray *array, gboolean free_segment)
{
	if (!array)
		return NULL;
	GRealPtrArray *real = dtk_ptr_real(array);
	gint last = dtk_rc_dec(&real->ref_count);
	if (last < 0)
		return NULL;
	if (last == 1) {
		gpointer *data = NULL;
		if (free_segment) {
			if (real->element_free_func)
				for (guint i = 0; i < real->array.len; i++)
					real->element_free_func(real->array.pdata[i]);
			g_free(real->array.pdata);
		} else {
			data = real->array.pdata;
		}
		g_free(real);
		return data;
	}
	if (free_segment)
		return NULL;
	if (!real->array.pdata || real->array.len == 0)
		return NULL;
	return g_memdup2(real->array.pdata, dtk_size_mul_or_die(real->array.len, sizeof(gpointer)));
}

void g_ptr_array_add(GPtrArray *array, gpointer data)
{
	g_return_if_fail(array != NULL);
	GRealPtrArray *real = dtk_ptr_real(array);
	guint need = real->array.len + (real->null_terminated ? 2 : 1);
	if (G_UNLIKELY(real->array.len > G_MAXUINT - need)) {
		g_warning("g_ptr_array_add: array length overflow");
		return;
	}
	if (!dtk_ptr_ensure(real, need)) {
		g_warning("g_ptr_array_add: array size overflow");
		return;
	}
	real->array.pdata[real->array.len++] = data;
	if (real->null_terminated)
		real->array.pdata[real->array.len] = NULL;
}

void g_ptr_array_insert(GPtrArray *array, gint index_, gpointer data)
{
	g_return_if_fail(array != NULL);
	GRealPtrArray *real = dtk_ptr_real(array);
	if (G_UNLIKELY(real->array.len == G_MAXUINT)) {
		g_warning("g_ptr_array_insert: array length overflow");
		return;
	}
	if (index_ < 0 || (guint)index_ > real->array.len)
		index_ = (gint)real->array.len;
	if (!dtk_ptr_ensure(real, real->array.len + 1)) {
		g_warning("g_ptr_array_insert: array size overflow");
		return;
	}
	guint idx = (guint)index_;
	gsize tail = (gsize)(real->array.len - idx) * sizeof(gpointer);
	if (tail)
		memmove(real->array.pdata + idx + 1, real->array.pdata + idx, tail);
	real->array.pdata[idx] = data;
	real->array.len++;
}

gpointer g_ptr_array_remove_index(GPtrArray *array, guint index_)
{
	g_return_val_if_fail(array != NULL && index_ < array->len, NULL);
	GRealPtrArray *real = dtk_ptr_real(array);
	gpointer data = real->array.pdata[index_];
	if (real->element_free_func)
		real->element_free_func(data);
	gsize tail = (gsize)(real->array.len - index_ - 1) * sizeof(gpointer);
	if (tail)
		memmove(real->array.pdata + index_, real->array.pdata + index_ + 1, tail);
	real->array.len--;
	real->array.pdata[real->array.len] = NULL;
	return data;
}

gpointer g_ptr_array_remove_index_fast(GPtrArray *array, guint index_)
{
	g_return_val_if_fail(array != NULL && index_ < array->len, NULL);
	GRealPtrArray *real = dtk_ptr_real(array);
	gpointer data = real->array.pdata[index_];
	if (real->element_free_func)
		real->element_free_func(data);
	guint last = real->array.len - 1;
	if (index_ != last)
		real->array.pdata[index_] = real->array.pdata[last];
	real->array.pdata[last] = NULL;
	real->array.len--;
	return data;
}

void g_ptr_array_remove_range(GPtrArray *array, guint index_, guint length)
{
	g_return_if_fail(array != NULL && index_ <= array->len);
	if (length == 0 || index_ == array->len)
		return;
	GRealPtrArray *real = dtk_ptr_real(array);
	if (length > real->array.len - index_)
		length = real->array.len - index_;
	if (real->element_free_func)
		for (guint i = 0; i < length; i++)
			real->element_free_func(real->array.pdata[index_ + i]);
	gsize tail = (gsize)(real->array.len - index_ - length) * sizeof(gpointer);
	if (tail)
		memmove(real->array.pdata + index_, real->array.pdata + index_ + length, tail);
	real->array.len -= length;
	memset(real->array.pdata + real->array.len, 0,
	       (gsize)length * sizeof(gpointer));
}

gboolean g_ptr_array_remove(GPtrArray *array, gpointer data)
{
	guint idx;
	if (!array)
		return FALSE;
	if (!g_ptr_array_find(array, data, &idx))
		return FALSE;
	g_ptr_array_remove_index(array, idx);
	return TRUE;
}

void g_ptr_array_set_size(GPtrArray *array, gint length)
{
	g_return_if_fail(array != NULL && length >= 0);
	GRealPtrArray *real = dtk_ptr_real(array);
	if ((guint)length < real->array.len) {
		if (real->element_free_func)
			for (guint i = (guint)length; i < real->array.len; i++)
				real->element_free_func(real->array.pdata[i]);
		memset(real->array.pdata + (guint)length, 0,
		       (gsize)(real->array.len - (guint)length) * sizeof(gpointer));
		real->array.len = (guint)length;
	} else if ((guint)length > real->array.len) {
		guint old = real->array.len;
		if (!dtk_ptr_ensure(real, (guint)length)) {
			g_warning("g_ptr_array_set_size: array size overflow");
			return;
		}
		memset(real->array.pdata + old, 0,
		       (gsize)((guint)length - old) * sizeof(gpointer));
		real->array.len = (guint)length;
	}
}

void g_ptr_array_extend(GPtrArray *array_to_extend, GPtrArray *array,
			GDestroyNotify copy_func, gpointer user_data)
{
	g_return_if_fail(array_to_extend != NULL && array != NULL);
	(void)copy_func;
	(void)user_data;
	guint n = array->len;
	for (guint i = 0; i < n; i++)
		g_ptr_array_add(array_to_extend, array->pdata[i]);
}

void g_ptr_array_foreach(GPtrArray *array, GFunc func, gpointer user_data)
{
	if (!array || !func)
		return;
	for (guint i = 0; i < array->len; i++)
		func(array->pdata[i], user_data);
}

gboolean g_ptr_array_find(GPtrArray *haystack, gconstpointer needle, guint *index_)
{
	if (!haystack)
		return FALSE;
	for (guint i = 0; i < haystack->len; i++) {
		if (haystack->pdata[i] == needle) {
			if (index_)
				*index_ = i;
			return TRUE;
		}
	}
	return FALSE;
}

void g_ptr_array_sort_with_data(GPtrArray *array, GCompareDataFunc compare_func,
				gpointer user_data)
{
	if (!array || array->len < 2 || !compare_func)
		return;
	gpointer *tmp = g_malloc(dtk_size_mul_or_die((gsize)array->len, sizeof(gpointer)));
	dtk_merge_sort((gchar *)array->pdata, (gchar *)tmp, array->len, sizeof(gpointer),
		       compare_func, user_data);
	g_free(tmp);
}

static gint dtk_fake_cmp_data(gconstpointer a, gconstpointer b, gpointer user_data)
{
	GCompareFunc f = (GCompareFunc)(void (*)(void))user_data;
	return f(a, b);
}

void g_ptr_array_sort(GPtrArray *array, GCompareFunc compare_func)
{
	if (!compare_func)
		return;
	g_ptr_array_sort_with_data(array,
				   (GCompareDataFunc)(void (*)(void))dtk_fake_cmp_data,
				   (gpointer)(void (*)(void))compare_func);
}

static gint dtk_sort_values_cmp(gconstpointer a, gconstpointer b, gpointer user_data)
{
	gconstpointer aa = *(gconstpointer const *)a;
	gconstpointer bb = *(gconstpointer const *)b;
	GCompareFunc cmp = (GCompareFunc)(void (*)(void))user_data;
	return cmp(aa, bb);
}

void g_ptr_array_sort_values(GPtrArray *array, GCompareFunc compare_func)
{
	if (!array || array->len < 2 || !compare_func)
		return;
	g_ptr_array_sort_with_data(array, dtk_sort_values_cmp,
				   (gpointer)(void (*)(void))compare_func);
}

/* GByteArray */
GByteArray *g_byte_array_sized_new(guint reserved_size)
{
	GRealByteArray *real = g_malloc0(sizeof(*real));
	real->ref_count = 1;
	if (reserved_size) {
		real->alloc = reserved_size;
		real->array.data = g_malloc0(reserved_size);
	}
	return &real->array;
}

GByteArray *g_byte_array_new(void) { return g_byte_array_sized_new(0); }

GByteArray *g_byte_array_ref(GByteArray *array)
{
	if (!array)
		return NULL;
	GRealByteArray *real = (GRealByteArray *)array;
	(void)dtk_rc_inc(&real->ref_count);
	return array;
}

void g_byte_array_unref(GByteArray *array)
{
	if (!array)
		return;
	GRealByteArray *real = (GRealByteArray *)array;
	if (dtk_rc_dec(&real->ref_count) == 1) {
		g_free(real->array.data);
		g_free(real);
	}
}

guint8 *g_byte_array_free(GByteArray *array, gboolean free_segment)
{
	if (!array)
		return NULL;
	GRealByteArray *real = (GRealByteArray *)array;
	gint last = dtk_rc_dec(&real->ref_count);
	if (last < 0)
		return NULL;
	if (last == 1) {
		guint8 *data = NULL;
		if (!free_segment)
			data = real->array.data;
		else
			g_free(real->array.data);
		g_free(real);
		return data;
	}
	if (free_segment)
		return NULL;
	if (!real->array.data || real->array.len == 0)
		return NULL;
	return g_memdup2(real->array.data, real->array.len);
}

static gboolean dtk_byte_ensure(GRealByteArray *real, guint need)
{
	if (need <= real->alloc && (real->array.data || need == 0))
		return TRUE;
	guint n = real->alloc ? real->alloc : 32;
	if (n < need) {
		while (n < need) {
			if (n > G_MAXUINT / 2) {
				n = need;
				break;
			}
			n *= 2;
		}
	}
	if (n < need)
		return FALSE;
	real->array.data = g_realloc(real->array.data, n);
	real->alloc = n;
	return TRUE;
}

GByteArray *g_byte_array_append(GByteArray *array, const guint8 *data, guint len)
{
	g_return_val_if_fail(array != NULL, NULL);
	g_return_val_if_fail(data != NULL || len == 0, array);
	GRealByteArray *real = (GRealByteArray *)array;
	if (len == 0)
		return array;
	if (len > G_MAXUINT - real->array.len) {
		g_warning("g_byte_array_append: array length overflow");
		return array;
	}
	if (!dtk_byte_ensure(real, real->array.len + len)) {
		g_warning("g_byte_array_append: array size overflow");
		return array;
	}
	memcpy(real->array.data + real->array.len, data, len);
	real->array.len += len;
	return array;
}

GByteArray *g_byte_array_prepend(GByteArray *array, const guint8 *data, guint len)
{
	g_return_val_if_fail(array != NULL, NULL);
	g_return_val_if_fail(data != NULL || len == 0, array);
	if (len == 0)
		return array;
	GRealByteArray *real = (GRealByteArray *)array;
	if (len > G_MAXUINT - real->array.len) {
		g_warning("g_byte_array_prepend: array length overflow");
		return array;
	}
	if (!dtk_byte_ensure(real, real->array.len + len)) {
		g_warning("g_byte_array_prepend: array size overflow");
		return array;
	}
	if (real->array.len)
		memmove(real->array.data + len, real->array.data, real->array.len);
	memcpy(real->array.data, data, len);
	real->array.len += len;
	return array;
}

GByteArray *g_byte_array_set_size(GByteArray *array, guint length)
{
	g_return_val_if_fail(array != NULL, NULL);
	GRealByteArray *real = (GRealByteArray *)array;
	if (length > real->array.len) {
		if (!dtk_byte_ensure(real, length)) {
			g_warning("g_byte_array_set_size: array size overflow");
			return array;
		}
		memset(real->array.data + real->array.len, 0, length - real->array.len);
	}
	real->array.len = length;
	return array;
}

GByteArray *g_byte_array_remove_index(GByteArray *array, guint index_)
{
	g_return_val_if_fail(array != NULL && index_ < array->len, array);
	gsize tail = (gsize)(array->len - index_ - 1);
	if (tail)
		memmove(array->data + index_, array->data + index_ + 1, tail);
	array->len--;
	return array;
}

GByteArray *g_byte_array_remove_range(GByteArray *array, guint index_, guint length)
{
	g_return_val_if_fail(array != NULL && index_ <= array->len, array);
	if (length == 0 || index_ == array->len)
		return array;
	if (length > array->len - index_)
		length = array->len - index_;
	gsize tail = (gsize)(array->len - index_ - length);
	if (tail)
		memmove(array->data + index_, array->data + index_ + length, tail);
	array->len -= length;
	return array;
}

/* ------------------------------------------------------------------ */
/* GString                                                             */
/* ------------------------------------------------------------------ */

GString *g_string_sized_new(gsize dfl_size)
{
	GString *s = g_malloc0(sizeof(*s));
	gsize alloc = dfl_size ? dfl_size : 2;
	if (alloc < 2)
		alloc = 2;
	s->allocated_len = alloc;
	s->str = g_malloc(alloc);
	s->str[0] = '\0';
	s->len = 0;
	return s;
}

GString *g_string_new(const gchar *init)
{
	gsize n = init ? strlen(init) : 0;
	GString *s = g_string_sized_new(dtk_size_add_or_die(n, 1));
	if (init && n)
		g_string_append_len(s, init, (gssize)n);
	return s;
}

GString *g_string_new_take(gchar *init)
{
	if (!init)
		return g_string_sized_new(0);
	GString *s = g_malloc0(sizeof(*s));
	s->str = init;
	s->len = strlen(init);
	s->allocated_len = s->len + 1;
	return s;
}

GString *g_string_new_len(const gchar *init, gssize len)
{
	gsize n;
	if (len < 0)
		n = init ? strlen(init) : 0;
	else if (!init)
		n = 0;
	else
		n = (gsize)len;
	GString *s = g_string_sized_new(dtk_size_add_or_die(n, 1));
	if (init && n) {
		memcpy(s->str, init, n);
		s->len = n;
		s->str[n] = '\0';
	}
	return s;
}

gchar *g_string_free(GString *string, gboolean free_segment)
{
	if (!string)
		return NULL;
	gchar *str = NULL;
	if (!free_segment) {
		str = string->str;
	} else {
		g_free(string->str);
	}
	g_free(string);
	return str;
}

gchar *g_string_free_and_steal(GString *string)
{
	return g_string_free(string, FALSE);
}

/* Ensure allocated_len > need (room for caller's trailing NUL at need). */
static void dtk_string_ensure(GString *string, gsize need)
{
	if (!string)
		return;
	if (string->allocated_len > need && string->str)
		return;
	if (need == G_MAXSIZE)
		dtk_oom();
	gsize target = need + 1;
	if (target < 2)
		target = 2;
	gsize n = string->allocated_len ? string->allocated_len : 2;
	if (n < 2)
		n = 2;
	while (n < target) {
		if (n > G_MAXSIZE / 2) {
			n = target;
			break;
		}
		n *= 2;
	}
	string->str = g_realloc(string->str, n);
	string->allocated_len = n;
}

void g_string_assign(GString *string, const gchar *rval)
{
	if (!string)
		return;
	if (!rval) {
		string->str[0] = '\0';
		string->len = 0;
		return;
	}
	gsize n = strlen(rval);
	gboolean alias = string->str &&
		(uintptr_t)rval >= (uintptr_t)string->str &&
		(uintptr_t)rval < (uintptr_t)string->str + string->allocated_len;
	gsize offset = alias ? (gsize)(rval - string->str) : 0;
	dtk_string_ensure(string, n);
	if (alias)
		rval = string->str + offset;
	if (n && rval)
		memmove(string->str, rval, n);
	string->str[n] = '\0';
	string->len = n;
}

GString *g_string_append_len(GString *string, const gchar *val, gssize len)
{
	if (!string || !val)
		return string;
	gsize n;
	if (len < 0)
		n = strlen(val);
	else
		n = (gsize)len;
	if (n == 0)
		return string;
	if (n > G_MAXSIZE - string->len) {
		g_warning("%s: string length overflow", G_STRFUNC);
		return string;
	}
	gsize oldlen = string->len;
	gboolean alias = string->str &&
		(uintptr_t)val >= (uintptr_t)string->str &&
		(uintptr_t)val < (uintptr_t)string->str + string->allocated_len;
	gsize offset = alias ? (gsize)(val - string->str) : 0;
	dtk_string_ensure(string, oldlen + n);
	if (alias)
		val = string->str + offset;
	memmove(string->str + oldlen, val, n);
	string->len = oldlen + n;
	string->str[string->len] = '\0';
	return string;
}

GString *g_string_append(GString *string, const gchar *val)
{
	return g_string_append_len(string, val, -1);
}

GString *g_string_append_c(GString *string, gchar c)
{
	if (!string)
		return string;
	if (string->len == G_MAXSIZE) {
		g_warning("%s: string length overflow", G_STRFUNC);
		return string;
	}
	dtk_string_ensure(string, string->len + 1);
	string->str[string->len++] = c;
	string->str[string->len] = '\0';
	return string;
}

GString *g_string_append_unichar(GString *string, gunichar wc)
{
	if (!string)
		return string;
	gchar buf[6];
	gint len = 0;
	if (wc < 0x80) {
		buf[len++] = (gchar)wc;
	} else if (wc < 0x800) {
		buf[len++] = (gchar)(0xc0 | (wc >> 6));
		buf[len++] = (gchar)(0x80 | (wc & 0x3f));
	} else if (wc < 0x10000) {
		buf[len++] = (gchar)(0xe0 | (wc >> 12));
		buf[len++] = (gchar)(0x80 | ((wc >> 6) & 0x3f));
		buf[len++] = (gchar)(0x80 | (wc & 0x3f));
	} else if (wc <= 0x10ffff) {
		buf[len++] = (gchar)(0xf0 | (wc >> 18));
		buf[len++] = (gchar)(0x80 | ((wc >> 12) & 0x3f));
		buf[len++] = (gchar)(0x80 | ((wc >> 6) & 0x3f));
		buf[len++] = (gchar)(0x80 | (wc & 0x3f));
	} else {
		return string;
	}
	return g_string_append_len(string, buf, len);
}

GString *g_string_append_vprintf(GString *string, const gchar *format, va_list args)
{
	if (!string || !format)
		return string;
	gchar *tmp = g_strdup_vprintf(format, args);
	g_string_append(string, tmp);
	g_free(tmp);
	return string;
}

GString *g_string_append_printf(GString *string, const gchar *format, ...)
{
	va_list ap;
	va_start(ap, format);
	g_string_append_vprintf(string, format, ap);
	va_end(ap);
	return string;
}

GString *g_string_printf(GString *string, const gchar *format, ...)
{
	if (!string || !format)
		return string;
	va_list ap;
	va_start(ap, format);
	gchar *tmp = g_strdup_vprintf(format, ap);
	va_end(ap);
	g_string_assign(string, tmp);
	g_free(tmp);
	return string;
}

GString *g_string_prepend(GString *string, const gchar *val)
{
	return g_string_insert(string, 0, val);
}

GString *g_string_prepend_c(GString *string, gchar c)
{
	if (!string)
		return string;
	if (string->len == G_MAXSIZE) {
		g_warning("%s: string length overflow", G_STRFUNC);
		return string;
	}
	dtk_string_ensure(string, string->len + 1);
	memmove(string->str + 1, string->str, string->len + 1);
	string->str[0] = c;
	string->len++;
	return string;
}

GString *g_string_insert(GString *string, gssize pos, const gchar *val)
{
	if (!string || !val)
		return string;
	if (pos < 0 || (gsize)pos > string->len)
		pos = (gssize)string->len;
	gsize p = (gsize)pos;
	gsize n = strlen(val);
	if (n == 0)
		return string;
	if (n > G_MAXSIZE - string->len) {
		g_warning("%s: string length overflow", G_STRFUNC);
		return string;
	}
	gchar *tmp = NULL;
	gboolean alias = string->str &&
		(uintptr_t)val >= (uintptr_t)string->str &&
		(uintptr_t)val < (uintptr_t)string->str + string->allocated_len;
	if (alias) {
		tmp = g_malloc(n);
		memcpy(tmp, val, n);
		val = tmp;
	}
	dtk_string_ensure(string, string->len + n);
	memmove(string->str + p + n, string->str + p, string->len - p + 1);
	memmove(string->str + p, val, n);
	g_free(tmp);
	string->len += n;
	return string;
}

GString *g_string_insert_len(GString *string, gssize pos, const gchar *val, gssize len)
{
	if (!string || !val)
		return string;
	if (pos < 0 || (gsize)pos > string->len)
		pos = (gssize)string->len;
	gsize p = (gsize)pos;
	gsize n = len < 0 ? strlen(val) : (gsize)len;
	if (n == 0)
		return string;
	if (n > G_MAXSIZE - string->len) {
		g_warning("%s: string length overflow", G_STRFUNC);
		return string;
	}
	gchar *tmp = NULL;
	gboolean alias = string->str &&
		(uintptr_t)val >= (uintptr_t)string->str &&
		(uintptr_t)val < (uintptr_t)string->str + string->allocated_len;
	if (alias) {
		tmp = g_malloc(n);
		memcpy(tmp, val, n);
		val = tmp;
	}
	dtk_string_ensure(string, string->len + n);
	memmove(string->str + p + n, string->str + p, string->len - p + 1);
	memmove(string->str + p, val, n);
	g_free(tmp);
	string->len += n;
	return string;
}

GString *g_string_insert_c(GString *string, gssize pos, gchar c)
{
	return g_string_insert_len(string, pos, &c, 1);
}

GString *g_string_replace(GString *string, const gchar *find, const gchar *replace, guint limit)
{
	if (!string || !find || !replace)
		return string;
	gsize flen = strlen(find);
	gsize rlen = strlen(replace);
	if (flen == 0)
		return string;
	if (limit == 0)
		limit = G_MAXUINT;
	gchar *find_copy = g_strdup(find);
	gchar *replace_copy = g_strdup(replace);
	gsize pos = 0, count = 0;
	gsize scan = 0;
	while (scan + flen <= string->len && count < limit) {
		const gchar *cur = string->str + scan;
		const gchar *hit = strstr(cur, find_copy);
		if (!hit)
			break;
		gsize at = (gsize)(hit - string->str);
		if (rlen == flen) {
			memcpy(string->str + at, replace_copy, rlen);
			scan = at + rlen;
		} else {
			g_string_erase(string, (gssize)at, (gssize)flen);
			g_string_insert_len(string, (gssize)at, replace_copy, (gssize)rlen);
			scan = at + rlen;
		}
		count++;
		pos = scan;
	}
	(void)pos;
	g_free(find_copy);
	g_free(replace_copy);
	return string;
}

GString *g_string_erase(GString *string, gssize pos, gssize len)
{
	if (!string)
		return string;
	if (pos < 0 || (gsize)pos > string->len)
		return string;
	gsize p = (gsize)pos;
	gsize n;
	if (len < 0)
		n = string->len - p;
	else
		n = (gsize)len;
	if (n > string->len - p)
		n = string->len - p;
	if (n) {
		memmove(string->str + p, string->str + p + n, string->len - p - n + 1);
		string->len -= n;
	}
	return string;
}

GString *g_string_truncate(GString *string, gsize len)
{
	if (!string)
		return string;
	if (len < string->len) {
		string->len = len;
		string->str[len] = '\0';
	}
	return string;
}

GString *g_string_set_size(GString *string, gsize len)
{
	if (!string)
		return string;
	if (len == G_MAXSIZE) {
		g_warning("%s: string size overflow", G_STRFUNC);
		return string;
	}
	dtk_string_ensure(string, len);
	gsize oldlen = string->len;
	if (len > oldlen)
		memset(string->str + oldlen, 0, len - oldlen);
	string->len = len;
	string->str[len] = '\0';
	return string;
}

GString *g_string_ascii_up(GString *string)
{
	if (!string)
		return string;
	for (gsize i = 0; i < string->len; i++)
		string->str[i] = g_ascii_toupper(string->str[i]);
	return string;
}

GString *g_string_ascii_down(GString *string)
{
	if (!string)
		return string;
	for (gsize i = 0; i < string->len; i++)
		string->str[i] = g_ascii_tolower(string->str[i]);
	return string;
}

/* ------------------------------------------------------------------ */
/* GBytes                                                              */
/* ------------------------------------------------------------------ */

struct _GBytes {
	gint ref_count;
	gconstpointer data;
	gsize size;
	GDestroyNotify free_func;
	gpointer user_data;
};

GBytes *g_bytes_new(gconstpointer data, gsize size)
{
	if (!data && size > 0) {
		g_warning("g_bytes_new: NULL data with non-zero size");
		return NULL;
	}
	gpointer copy = NULL;
	if (data && size) {
		copy = g_malloc(size);
		memcpy(copy, data, size);
	}
	GBytes *b = g_malloc0(sizeof(*b));
	b->ref_count = 1;
	b->data = copy;
	b->size = size;
	b->free_func = NULL;
	return b;
}

GBytes *g_bytes_new_take(gpointer data, gsize size)
{
	if (!data && size > 0) {
		g_warning("g_bytes_new_take: NULL data with non-zero size");
		return NULL;
	}
	GBytes *b = g_malloc0(sizeof(*b));
	b->ref_count = 1;
	b->data = data;
	b->size = size;
	return b;
}

GBytes *g_bytes_new_static(gconstpointer data, gsize size)
{
	if (!data && size > 0) {
		g_warning("g_bytes_new_static: NULL data with non-zero size");
		return NULL;
	}
	GBytes *b = g_malloc0(sizeof(*b));
	b->ref_count = 1;
	b->data = data;
	b->size = size;
	b->free_func = (GDestroyNotify)0; /* no-op below */
	b->user_data = (gpointer)1;
	return b;
}

GBytes *g_bytes_new_with_free_func(gconstpointer data, gsize size, GDestroyNotify free_func,
				   gpointer user_data)
{
	if (!data && size > 0) {
		g_warning("g_bytes_new_with_free_func: NULL data with non-zero size");
		return NULL;
	}
	GBytes *b = g_malloc0(sizeof(*b));
	b->ref_count = 1;
	b->data = data;
	b->size = size;
	b->free_func = free_func;
	b->user_data = user_data;
	return b;
}

GBytes *g_bytes_ref(GBytes *bytes)
{
	if (!bytes)
		return NULL;
	gint old = __atomic_load_n(&bytes->ref_count, __ATOMIC_RELAXED);
	for (;;) {
		if (old <= 0) {
			g_warning("g_bytes_ref: ref_count <= 0");
			return bytes;
		}
		if (old == G_MAXINT) {
			g_warning("g_bytes_ref: ref_count overflow");
			return bytes;
		}
		if (__atomic_compare_exchange_n(&bytes->ref_count, &old, old + 1, FALSE,
						__ATOMIC_RELAXED, __ATOMIC_RELAXED))
			break;
	}
	return bytes;
}

void g_bytes_unref(GBytes *bytes)
{
	if (!bytes)
		return;
	gint old = __atomic_load_n(&bytes->ref_count, __ATOMIC_ACQUIRE);
	for (;;) {
		if (old <= 0) {
			g_warning("g_bytes_unref: ref_count <= 0");
			return;
		}
		if (__atomic_compare_exchange_n(&bytes->ref_count, &old, old - 1, FALSE,
						__ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE)) {
			if (old == 1) {
				if (bytes->free_func)
					bytes->free_func(bytes->user_data);
				else if (bytes->user_data != (gpointer)1)
					g_free((gpointer)bytes->data);
				g_free(bytes);
			}
			return;
		}
	}
}

gconstpointer g_bytes_get_data(GBytes *bytes, gsize *size)
{
	if (!bytes) {
		if (size)
			*size = 0;
		return NULL;
	}
	if (size)
		*size = bytes->size;
	return bytes->data;
}

gsize g_bytes_get_size(GBytes *bytes)
{
	return bytes ? bytes->size : 0;
}

GBytes *g_bytes_new_from_bytes(GBytes *bytes, gsize offset, gsize length)
{
	if (!bytes || offset > bytes->size) {
		if (bytes)
			g_warning("g_bytes_new_from_bytes: offset out of range");
		return g_bytes_new(NULL, 0);
	}
	gsize avail = bytes->size - offset;
	if (length > avail)
		length = avail;
	GBytes *parent = g_bytes_ref(bytes);
	const guint8 *ptr = bytes->data ? (const guint8 *)bytes->data + offset : NULL;
	return g_bytes_new_with_free_func(length ? ptr : NULL, length,
					  (GDestroyNotify)g_bytes_unref, parent);
}

G_GNUC_PURE gboolean g_bytes_equal(gconstpointer bytes1, gconstpointer bytes2)
{
	const GBytes *b1 = bytes1, *b2 = bytes2;
	if (b1 == b2)
		return TRUE;
	if (!b1 || !b2 || b1->size != b2->size)
		return FALSE;
	if (b1->size == 0)
		return TRUE;
	if (!b1->data || !b2->data)
		return FALSE;
	return b1->data == b2->data || memcmp(b1->data, b2->data, b1->size) == 0;
}

G_GNUC_PURE guint g_bytes_hash(gconstpointer bytes)
{
	const GBytes *b = bytes;
	if (!b)
		return 0;
	const guint8 *p = b->data;
	guint h = 5381u ^ (guint)b->size;
	if (!p)
		return h;
	for (gsize i = 0; i < b->size; i++)
		h = (h << 5) + h + p[i];
	return h;
}

G_GNUC_PURE gint g_bytes_compare(gconstpointer bytes1, gconstpointer bytes2)
{
	const GBytes *b1 = bytes1, *b2 = bytes2;
	if (!b1 || !b2)
		return b1 == b2 ? 0 : (b1 ? 1 : -1);
	gsize min = b1->size < b2->size ? b1->size : b2->size;
	int r = 0;
	if (min && b1->data && b2->data)
		r = memcmp(b1->data, b2->data, min);
	else if (min)
		r = b1->data ? 1 : -1;
	if (r)
		return r;
	return b1->size < b2->size ? -1 : (b1->size > b2->size ? 1 : 0);
}

/* ------------------------------------------------------------------ */
/* GHashTable                                                          */
/* ------------------------------------------------------------------ */

typedef struct {
	gpointer key;
	gpointer value;
	guint hash;
	guint8 state; /* 0 empty, 1 occupied, 2 tombstone */
} GHashEntry;

struct _GHashTable {
	GHashEntry *entries;
	guint mod;
	guint version;
	guint occupied;
	guint tombstones;
	guint nnodes; /* occupied + tombstones */
	GHashFunc hash_func;
	GEqualFunc equal_func;
	GDestroyNotify key_destroy;
	GDestroyNotify value_destroy;
	gint ref_count;
};

static guint dtk_hash_key(GHashTable *ht, gconstpointer key)
{
	return ht->hash_func ? ht->hash_func(key) : g_direct_hash(key);
}

static gboolean dtk_hash_equal(GHashTable *ht, gconstpointer a, gconstpointer b)
{
	if (a == b)
		return TRUE;
	if (ht->equal_func)
		return ht->equal_func(a, b);
	return g_direct_equal(a, b);
}

GHashTable *g_hash_table_new_full(GHashFunc hash_func, GEqualFunc key_equal_func,
				  GDestroyNotify key_destroy_func,
				  GDestroyNotify value_destroy_func)
{
	GHashTable *ht = g_malloc0(sizeof(*ht));
	ht->hash_func = hash_func;
	ht->equal_func = key_equal_func;
	ht->key_destroy = key_destroy_func;
	ht->value_destroy = value_destroy_func;
	ht->ref_count = 1;
	ht->mod = 16;
	ht->version = 1;
	ht->entries = g_malloc0_n(ht->mod, sizeof(GHashEntry));
	return ht;
}

GHashTable *g_hash_table_new(GHashFunc hash_func, GEqualFunc key_equal_func)
{
	return g_hash_table_new_full(hash_func, key_equal_func, NULL, NULL);
}

GHashTable *g_hash_table_ref(GHashTable *hash_table)
{
	if (!hash_table)
		return NULL;
	gint old = __atomic_load_n(&hash_table->ref_count, __ATOMIC_RELAXED);
	for (;;) {
		if (old <= 0) {
			g_warning("g_hash_table_ref: ref_count <= 0");
			return hash_table;
		}
		if (old == G_MAXINT) {
			g_warning("g_hash_table_ref: ref_count overflow");
			return hash_table;
		}
		if (__atomic_compare_exchange_n(&hash_table->ref_count, &old, old + 1, FALSE,
						__ATOMIC_RELAXED, __ATOMIC_RELAXED))
			return hash_table;
	}
}

/* Detach all entries and invoke destroy callbacks after the table state is
 * consistent so callbacks may safely inspect/modify the table. */
static void dtk_hash_clear_entries(GHashTable *ht, gboolean free_table)
{
	if (!ht)
		return;
	GHashEntry *entries = ht->entries;
	guint mod = ht->mod;
	guint occupied = ht->occupied;
	ht->entries = NULL;
	ht->mod = free_table ? 0 : 16;
	ht->occupied = ht->tombstones = ht->nnodes = 0;
	ht->version++;
	if (occupied > 0 && entries) {
		gpointer *kv = g_new(gpointer, (gsize)occupied * 2);
		guint n = 0;
		for (guint i = 0; i < mod; i++) {
			if (entries[i].state == 1) {
				kv[n++] = entries[i].key;
				kv[n++] = entries[i].value;
			}
			entries[i].state = 0;
			entries[i].key = entries[i].value = NULL;
		}
		for (guint i = 0; i + 1 < n; i += 2) {
			if (ht->key_destroy)
				ht->key_destroy(kv[i]);
			if (ht->value_destroy)
				ht->value_destroy(kv[i + 1]);
		}
		g_free(kv);
	}
	g_free(entries);
	if (free_table)
		g_free(ht);
}

void g_hash_table_unref(GHashTable *hash_table)
{
	if (!hash_table)
		return;
	gint old = __atomic_load_n(&hash_table->ref_count, __ATOMIC_ACQUIRE);
	for (;;) {
		if (old <= 0) {
			g_warning("g_hash_table_unref: ref_count <= 0");
			return;
		}
		if (__atomic_compare_exchange_n(&hash_table->ref_count, &old, old - 1, FALSE,
						__ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE)) {
			if (old == 1)
				dtk_hash_clear_entries(hash_table, TRUE);
			return;
		}
	}
}

void g_hash_table_destroy(GHashTable *hash_table)
{
	if (!hash_table)
		return;
	if (__atomic_load_n(&hash_table->ref_count, __ATOMIC_ACQUIRE) != 1) {
		g_warning("g_hash_table_destroy: hash table has multiple references");
		g_hash_table_unref(hash_table);
		return;
	}
	dtk_hash_clear_entries(hash_table, TRUE);
}

static void dtk_hash_resize(GHashTable *ht, guint new_mod)
{
	if (!ht || new_mod == 0 || (new_mod & (new_mod - 1)) != 0) {
		g_warning("g_hash_table: invalid table modulus");
		return;
	}
	GHashEntry *old = ht->entries;
	guint old_mod = ht->mod;
	GHashEntry *ne = g_malloc0_n(new_mod, sizeof(GHashEntry));
	ht->entries = ne;
	ht->mod = new_mod;
	ht->occupied = 0;
	ht->tombstones = 0;
	ht->nnodes = 0;
	guint mask = new_mod - 1;
	for (guint i = 0; i < old_mod; i++) {
		if (old[i].state != 1)
			continue;
		guint idx = old[i].hash & mask;
		while (ne[idx].state == 1)
			idx = (idx + 1) & mask;
		ne[idx] = old[i];
		ht->occupied++;
		ht->nnodes++;
	}
	g_free(old);
	ht->version++;
}

static GHashEntry *dtk_hash_lookup_slot(GHashTable *ht, gconstpointer key, guint hash,
					gboolean *found, guint *pos_out)
{
	*found = FALSE;
	if (!ht || !ht->entries || ht->mod == 0 || (ht->mod & (ht->mod - 1)) != 0)
		return NULL;
	guint mask = ht->mod - 1;
	guint idx = hash & mask;
	guint first_tomb = G_MAXUINT;
	for (guint probe = 0; probe < ht->mod; probe++) {
		GHashEntry *e = &ht->entries[idx];
		if (e->state == 0) {
			if (pos_out)
				*pos_out = first_tomb != G_MAXUINT ? first_tomb : idx;
			return first_tomb != G_MAXUINT ? &ht->entries[first_tomb] : e;
		}
		if (e->state == 2) {
			if (first_tomb == G_MAXUINT)
				first_tomb = idx;
		} else if (e->hash == hash && dtk_hash_equal(ht, e->key, key)) {
			*found = TRUE;
			if (pos_out)
				*pos_out = idx;
			return e;
		}
		idx = (idx + 1) & mask;
	}
	if (pos_out)
		*pos_out = first_tomb;
	return first_tomb != G_MAXUINT ? &ht->entries[first_tomb] : NULL;
}

static gboolean dtk_hash_insert_internal(GHashTable *ht, gpointer key, gpointer value,
					 gboolean replace_key)
{
	if (!ht || !ht->entries || ht->mod == 0) {
		g_warning("g_hash_table_insert: invalid hash table");
		return FALSE;
	}
	guint hash = dtk_hash_key(ht, key);
	gsize nodes = (gsize)ht->occupied + ht->tombstones + 1;
	if (nodes * 4 >= (gsize)ht->mod * 3) {
		guint new_mod = ht->mod;
		if (((gsize)ht->occupied + 1) * 4 >= (gsize)ht->mod * 3) {
			if (ht->mod > G_MAXUINT / 2) {
				g_warning("g_hash_table_insert: table growth overflow");
				return FALSE;
			}
			new_mod = ht->mod * 2;
		}
		dtk_hash_resize(ht, new_mod);
		if (!ht->entries)
			return FALSE;
	}
	gboolean found = FALSE;
	guint pos = 0;
	GHashEntry *e = dtk_hash_lookup_slot(ht, key, hash, &found, &pos);
	if (!e) {
		g_warning("g_hash_table_insert: hash table is full");
		return FALSE;
	}
	if (found) {
		gpointer old_key = e->key;
		gpointer old_value = e->value;
		if (replace_key)
			e->key = key;
		e->value = value;
		ht->version++;
		/* Invoke destroy callbacks after the table points at the new
		 * entry, so reentrant callbacks see a consistent table. */
		if (ht->key_destroy && old_key != key) {
			if (replace_key)
				ht->key_destroy(old_key);
			else
				ht->key_destroy(key);
		}
		if (ht->value_destroy && old_value != value)
			ht->value_destroy(old_value);
		return FALSE;
	}
	if (e->state == 2) {
		if (ht->tombstones > 0)
			ht->tombstones--;
		if (ht->nnodes > 0)
			ht->nnodes--;
	}
	e->key = key;
	e->value = value;
	e->hash = hash;
	e->state = 1;
	ht->occupied++;
	ht->nnodes++;
	ht->version++;
	return TRUE;
}

gboolean g_hash_table_insert(GHashTable *hash_table, gpointer key, gpointer value)
{
	return dtk_hash_insert_internal(hash_table, key, value, FALSE);
}

gboolean g_hash_table_replace(GHashTable *hash_table, gpointer key, gpointer value)
{
	return dtk_hash_insert_internal(hash_table, key, value, TRUE);
}

gpointer g_hash_table_lookup(GHashTable *hash_table, gconstpointer key)
{
	if (!hash_table || !hash_table->entries)
		return NULL;
	guint hash = dtk_hash_key(hash_table, key);
	gboolean found = FALSE;
	GHashEntry *e = dtk_hash_lookup_slot(hash_table, key, hash, &found, NULL);
	return found && e ? e->value : NULL;
}

gboolean g_hash_table_contains(GHashTable *hash_table, gconstpointer key)
{
	return g_hash_table_lookup_extended(hash_table, key, NULL, NULL);
}

gboolean g_hash_table_lookup_extended(GHashTable *hash_table, gconstpointer lookup_key,
				      gpointer *orig_key, gpointer *value)
{
	if (!hash_table || !hash_table->entries)
		return FALSE;
	guint hash = dtk_hash_key(hash_table, lookup_key);
	gboolean found = FALSE;
	GHashEntry *e = dtk_hash_lookup_slot(hash_table, lookup_key, hash, &found, NULL);
	if (!found || !e)
		return FALSE;
	if (orig_key)
		*orig_key = e->key;
	if (value)
		*value = e->value;
	return TRUE;
}

static gboolean dtk_hash_remove_internal(GHashTable *ht, gconstpointer key,
					 gboolean destroy, gpointer *stolen)
{
	if (!ht || !ht->entries)
		return FALSE;
	guint hash = dtk_hash_key(ht, key);
	gboolean found = FALSE;
	GHashEntry *e = dtk_hash_lookup_slot(ht, key, hash, &found, NULL);
	if (!found || !e)
		return FALSE;
	gpointer old_key = e->key;
	gpointer old_value = e->value;
	e->key = NULL;
	e->value = NULL;
	e->state = 2;
	if (ht->occupied > 0)
		ht->occupied--;
	ht->tombstones++;
	ht->version++;
	if (destroy) {
		if (ht->key_destroy)
			ht->key_destroy(old_key);
		if (ht->value_destroy)
			ht->value_destroy(old_value);
	} else if (stolen) {
		*stolen = old_value;
	}
	return TRUE;
}

gboolean g_hash_table_remove(GHashTable *hash_table, gconstpointer key)
{
	return dtk_hash_remove_internal(hash_table, key, TRUE, NULL);
}

gboolean g_hash_table_steal(GHashTable *hash_table, gconstpointer key)
{
	return dtk_hash_remove_internal(hash_table, key, FALSE, NULL);
}

void g_hash_table_remove_all(GHashTable *hash_table)
{
	if (!hash_table || !hash_table->entries)
		return;
	guint mod = hash_table->mod;
	guint occupied = hash_table->occupied;
	GHashEntry *entries = hash_table->entries;
	gpointer *kv = NULL;
	guint n = 0;
	if (occupied > 0) {
		kv = g_new(gpointer, (gsize)occupied * 2);
		for (guint i = 0; i < mod; i++) {
			GHashEntry *e = &entries[i];
			if (e->state == 1) {
				kv[n++] = e->key;
				kv[n++] = e->value;
			}
			e->state = 0;
			e->key = e->value = NULL;
			e->hash = 0;
		}
	} else {
		for (guint i = 0; i < mod; i++) {
			entries[i].state = 0;
			entries[i].key = entries[i].value = NULL;
			entries[i].hash = 0;
		}
	}
	hash_table->occupied = hash_table->tombstones = hash_table->nnodes = 0;
	hash_table->version++;
	for (guint i = 0; i + 1 < n; i += 2) {
		if (hash_table->key_destroy)
			hash_table->key_destroy(kv[i]);
		if (hash_table->value_destroy)
			hash_table->value_destroy(kv[i + 1]);
	}
	g_free(kv);
}

guint g_hash_table_size(GHashTable *hash_table)
{
	return hash_table ? hash_table->occupied : 0;
}

void g_hash_table_foreach(GHashTable *hash_table, GHFunc func, gpointer user_data)
{
	if (!hash_table || !func)
		return;
	if (!hash_table->entries)
		return;
	/* Live iteration: read key/value before the callback and never touch
	 * them afterwards, so callbacks may remove the current entry safely. */
	guint i = 0;
	while (hash_table->entries && i < hash_table->mod) {
		GHashEntry *e = &hash_table->entries[i++];
		if (e->state != 1)
			continue;
		gpointer key = e->key;
		gpointer value = e->value;
		func(key, value, user_data);
	}
}

guint g_hash_table_foreach_remove(GHashTable *hash_table, GHRFunc func, gpointer user_data)
{
	if (!hash_table || !func || !hash_table->entries)
		return 0;
	guint removed = 0;
	guint i = 0;
	while (hash_table->entries && i < hash_table->mod) {
		guint idx = i++;
		if (idx >= hash_table->mod)
			break;
		GHashEntry *e = &hash_table->entries[idx];
		if (e->state != 1)
			continue;
		gpointer k = e->key;
		gpointer v = e->value;
		guint h = e->hash;
		if (!func(k, v, user_data))
			continue;
		/* Locate the entry again in case the callback modified the table. */
		GHashEntry *target = NULL;
		for (guint j = 0; hash_table->entries && j < hash_table->mod; j++) {
			GHashEntry *c = &hash_table->entries[j];
			if (c->state == 1 && c->key == k && c->value == v && c->hash == h) {
				target = c;
				break;
			}
		}
		if (target) {
			target->key = NULL;
			target->value = NULL;
			target->state = 2;
			if (hash_table->occupied > 0)
				hash_table->occupied--;
			hash_table->tombstones++;
			hash_table->version++;
			if (hash_table->key_destroy)
				hash_table->key_destroy(k);
			if (hash_table->value_destroy)
				hash_table->value_destroy(v);
			removed++;
		}
	}
	return removed;
}

GList *g_hash_table_get_keys(GHashTable *hash_table)
{
	GList *list = NULL;
	if (!hash_table || !hash_table->entries)
		return NULL;
	for (guint i = 0; i < hash_table->mod; i++)
		if (hash_table->entries[i].state == 1)
			list = g_list_prepend(list, hash_table->entries[i].key);
	return g_list_reverse(list);
}

GPtrArray *g_hash_table_get_keys_as_ptr_array(GHashTable *hash_table)
{
	GPtrArray *array = g_ptr_array_new();
	if (!hash_table)
		return array;
	GHashTableIter iter;
	gpointer key;
	g_hash_table_iter_init(&iter, hash_table);
	while (g_hash_table_iter_next(&iter, &key, NULL))
		g_ptr_array_add(array, key);
	return array;
}

GPtrArray *g_hash_table_get_values_as_ptr_array(GHashTable *hash_table)
{
	GPtrArray *array = g_ptr_array_new();
	if (!hash_table || !hash_table->entries)
		return array;
	for (guint i = 0; i < hash_table->mod; i++) {
		if (hash_table->entries[i].state == 1)
			g_ptr_array_add(array, hash_table->entries[i].value);
	}
	return array;
}

GPtrArray *g_hash_table_steal_all_keys(GHashTable *hash_table)
{
	g_return_val_if_fail(hash_table != NULL, NULL);
	GPtrArray *array = g_hash_table_get_keys_as_ptr_array(hash_table);
	GDestroyNotify key_destroy = hash_table->key_destroy;
	hash_table->key_destroy = NULL;
	g_hash_table_remove_all(hash_table);
	hash_table->key_destroy = key_destroy;
	if (key_destroy)
		g_ptr_array_set_free_func(array, key_destroy);
	return array;
}

GPtrArray *g_hash_table_steal_all_values(GHashTable *hash_table)
{
	g_return_val_if_fail(hash_table != NULL, NULL);
	GPtrArray *array = g_hash_table_get_values_as_ptr_array(hash_table);
	GDestroyNotify value_destroy = hash_table->value_destroy;
	hash_table->value_destroy = NULL;
	g_hash_table_remove_all(hash_table);
	hash_table->value_destroy = value_destroy;
	if (value_destroy)
		g_ptr_array_set_free_func(array, value_destroy);
	return array;
}

GList *g_hash_table_get_values(GHashTable *hash_table)
{
	GList *list = NULL;
	if (!hash_table || !hash_table->entries)
		return NULL;
	for (guint i = 0; i < hash_table->mod; i++)
		if (hash_table->entries[i].state == 1)
			list = g_list_prepend(list, hash_table->entries[i].value);
	return g_list_reverse(list);
}

G_GNUC_CONST guint g_direct_hash(gconstpointer v)
{
	return (guint)(guintptr)v;
}

G_GNUC_CONST gboolean g_direct_equal(gconstpointer v1, gconstpointer v2)
{
	return v1 == v2;
}

guint g_int_hash(gconstpointer v)
{
	if (!v)
		return 0;
	return (guint) * (const gint *)v;
}

gboolean g_int_equal(gconstpointer v1, gconstpointer v2)
{
	if (v1 == v2)
		return TRUE;
	if (!v1 || !v2)
		return FALSE;
	return *(const gint *)v1 == *(const gint *)v2;
}

guint g_int64_hash(gconstpointer v)
{
	if (!v)
		return 0;
	guint64 x = (guint64) * (const gint64 *)v;
	return (guint)(x ^ (x >> 32));
}

gboolean g_int64_equal(gconstpointer v1, gconstpointer v2)
{
	if (v1 == v2)
		return TRUE;
	if (!v1 || !v2)
		return FALSE;
	return *(const gint64 *)v1 == *(const gint64 *)v2;
}


/* --- GHashTableIter --- */
void g_hash_table_iter_init(GHashTableIter *iter, GHashTable *hash_table)
{
	if (!iter)
		return;
	memset(iter, 0, sizeof(*iter));
	if (!hash_table) {
		g_warning("g_hash_table_iter_init: hash_table is NULL");
		return;
	}
	iter->dummy1 = hash_table;
	iter->dummy2 = (gpointer)(guintptr)hash_table->version;
	iter->dummy3 = NULL; /* has current entry */
	iter->dummy4 = 0;    /* scan index */
	iter->dummy6 = NULL; /* current slot index */
}

gboolean g_hash_table_iter_next(GHashTableIter *iter, gpointer *key, gpointer *value)
{
	if (!iter || !iter->dummy1)
		return FALSE;
	GHashTable *ht = iter->dummy1;
	if ((guintptr)iter->dummy2 != (guintptr)ht->version) {
		g_warning("g_hash_table_iter_next: hash table modified during iteration");
		iter->dummy3 = NULL;
		return FALSE;
	}
	if (!ht->entries) {
		iter->dummy3 = NULL;
		return FALSE;
	}
	while ((guint)iter->dummy4 < ht->mod) {
		guint idx = (guint)iter->dummy4++;
		GHashEntry *e = &ht->entries[idx];
		if (e->state != 1)
			continue;
		iter->dummy3 = (gpointer)(guintptr)1;
		iter->dummy6 = (gpointer)(guintptr)idx;
		if (key)
			*key = e->key;
		if (value)
			*value = e->value;
		return TRUE;
	}
	iter->dummy3 = NULL;
	return FALSE;
}

GHashTable *g_hash_table_iter_get_hash_table(GHashTableIter *iter)
{
	return iter ? iter->dummy1 : NULL;
}

void g_hash_table_iter_remove(GHashTableIter *iter)
{
	if (!iter || !iter->dummy1)
		return;
	GHashTable *ht = iter->dummy1;
	if ((guintptr)iter->dummy2 != (guintptr)ht->version) {
		g_warning("g_hash_table_iter_remove: hash table modified during iteration");
		iter->dummy3 = NULL;
		return;
	}
	if (!iter->dummy3)
		return;
	guint idx = (guint)(guintptr)iter->dummy6;
	iter->dummy3 = NULL;
	if (!ht->entries || idx >= ht->mod)
		return;
	GHashEntry *e = &ht->entries[idx];
	if (e->state != 1)
		return;
	gpointer k = e->key;
	gpointer v = e->value;
	e->key = NULL;
	e->value = NULL;
	e->state = 2;
	if (ht->occupied > 0)
		ht->occupied--;
	ht->tombstones++;
	ht->version++;
	iter->dummy2 = (gpointer)(guintptr)ht->version;
	if (ht->key_destroy)
		ht->key_destroy(k);
	if (ht->value_destroy)
		ht->value_destroy(v);
}

void g_hash_table_iter_steal(GHashTableIter *iter)
{
	if (!iter || !iter->dummy1)
		return;
	GHashTable *ht = iter->dummy1;
	if ((guintptr)iter->dummy2 != (guintptr)ht->version) {
		g_warning("g_hash_table_iter_steal: hash table modified during iteration");
		iter->dummy3 = NULL;
		return;
	}
	if (!iter->dummy3)
		return;
	guint idx = (guint)(guintptr)iter->dummy6;
	iter->dummy3 = NULL;
	if (!ht->entries || idx >= ht->mod)
		return;
	GHashEntry *e = &ht->entries[idx];
	if (e->state != 1)
		return;
	e->key = NULL;
	e->value = NULL;
	e->state = 2;
	if (ht->occupied > 0)
		ht->occupied--;
	ht->tombstones++;
	ht->version++;
	iter->dummy2 = (gpointer)(guintptr)ht->version;
}

gchar **g_strdupv(gchar **str_array)
{
	if (!str_array)
		return NULL;
	guint n = g_strv_length(str_array);
	gchar **copy = g_new0(gchar *, n + 1);
	for (guint i = 0; i < n; i++)
		copy[i] = g_strdup(str_array[i]);
	return copy;
}


/* ------------------------------------------------------------------ */
/* GNOME-stack library compatibility APIs                              */
/* ------------------------------------------------------------------ */

guint g_parse_debug_string(const gchar *string, const GDebugKey *keys, guint nkeys)
{
	guint result = 0;
	if (!string || !keys || nkeys == 0)
		return 0;
	if (strcmp(string, "all") == 0) {
		for (guint i = 0; i < nkeys; i++)
			result |= keys[i].value;
		return result;
	}
	const gchar *p = string;
	while (*p) {
		while (*p == ' ' || *p == ',' || *p == ';' || *p == '\t' || *p == '\n')
			p++;
		const gchar *start = p;
		while (*p && *p != ' ' && *p != ',' && *p != ';' && *p != '\t' && *p != '\n')
			p++;
		gsize len = (gsize)(p - start);
		if (len == 0)
			continue;
		gchar *token = g_strndup(start, len);
		if (strcmp(token, "help") == 0) {
			fprintf(stderr, "Supported debug values:");
			for (guint i = 0; i < nkeys; i++)
				fprintf(stderr, " %s", keys[i].key);
			fprintf(stderr, " all help\n");
		} else if (strcmp(token, "all") == 0) {
			for (guint i = 0; i < nkeys; i++)
				result |= keys[i].value;
		} else {
			for (guint i = 0; i < nkeys; i++) {
				if (keys[i].key && strcmp(token, keys[i].key) == 0) {
					result |= keys[i].value;
					break;
				}
			}
		}
		g_free(token);
	}
	return result;
}

gchar *g_ascii_formatd(gchar *buffer, gint buf_len, const gchar *format, gdouble d)
{
	if (!buffer || buf_len <= 0)
		return buffer;
	if (!format || !*format) {
		buffer[0] = '\0';
		return buffer;
	}
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wformat-nonliteral"
	gint n = snprintf(buffer, (gsize)buf_len, format, d);
#pragma GCC diagnostic pop
	if (n < 0) {
		buffer[0] = '\0';
		return buffer;
	}
	/* Keep the decimal separator locale-independent. */
	for (gint i = 0; buffer[i] && i < buf_len; i++) {
		if (buffer[i] == ',')
			buffer[i] = '.';
	}
	return buffer;
}

gchar *g_ascii_dtostr(gchar *buffer, gint buf_len, gdouble d)
{
	return g_ascii_formatd(buffer, buf_len, "%.17g", d);
}

GList *g_list_copy_deep(GList *list, GCopyFunc func, gpointer user_data)
{
	GList *copy = NULL;
	GList **tail = &copy;
	for (GList *l = list; l; l = l->next) {
		gpointer data = l->data;
		if (func)
			data = func(l->data, user_data);
		GList *node = g_malloc0(sizeof(GList));
		node->data = data;
		node->prev = *tail;
		if (*tail)
			(*tail)->next = node;
		*tail = node;
		tail = &node->next;
	}
	return copy;
}

gboolean g_unichar_isprint(gunichar c)
{
	if (c < 0x20 || c == 0x7f)
		return FALSE;
	if (c >= 0x80 && c <= 0x9f)
		return FALSE;
	if (c >= 0xd800 && c <= 0xdfff)
		return FALSE;
	if (c > 0x10ffff)
		return FALSE;
	return TRUE;
}

void g_ref_count_init(grefcount *rc)
{
	g_return_if_fail(rc != NULL);
	*rc = -1;
}

void g_ref_count_inc(grefcount *rc)
{
	g_return_if_fail(rc != NULL);
	if (*rc != G_MININT)
		(*rc)--;
	else
		g_warning("g_ref_count_inc: ref count overflow");
}

gboolean g_ref_count_dec(grefcount *rc)
{
	g_return_val_if_fail(rc != NULL, TRUE);
	grefcount r = *rc;
	r++;
	if (r != 0)
		*rc = r;
	return r == 0;
}

gboolean g_ref_count_compare(grefcount *rc, gint val)
{
	g_return_val_if_fail(rc != NULL, FALSE);
	return *rc == -val;
}

void g_atomic_ref_count_init(gatomicrefcount *arc)
{
	g_return_if_fail(arc != NULL);
	*arc = 1;
}

void g_atomic_ref_count_inc(gatomicrefcount *arc)
{
	g_return_if_fail(arc != NULL);
	gint old = __atomic_load_n(arc, __ATOMIC_RELAXED);
	for (;;) {
		if (old == G_MAXINT) {
			g_warning("g_atomic_ref_count_inc: ref count overflow");
			return;
		}
		if (__atomic_compare_exchange_n(arc, &old, old + 1, FALSE,
						__ATOMIC_RELAXED, __ATOMIC_RELAXED))
			return;
	}
}

gboolean g_atomic_ref_count_dec(gatomicrefcount *arc)
{
	g_return_val_if_fail(arc != NULL, TRUE);
	gint old = __atomic_load_n(arc, __ATOMIC_RELAXED);
	for (;;) {
		if (old == G_MININT) {
			g_warning("g_atomic_ref_count_dec: ref count underflow");
			return TRUE;
		}
		if (__atomic_compare_exchange_n(arc, &old, old - 1, FALSE,
						__ATOMIC_RELAXED, __ATOMIC_RELAXED))
			return old == 1;
	}
}

gboolean g_atomic_ref_count_compare(gatomicrefcount *arc, gint val)
{
	g_return_val_if_fail(arc != NULL, FALSE);
	return __atomic_load_n(arc, __ATOMIC_RELAXED) == val;
}

void g_queue_push_head_link(GQueue *queue, GList *link_)
{
	if (!queue || !link_)
		return;
	link_->prev = NULL;
	link_->next = queue->head;
	if (queue->head)
		queue->head->prev = link_;
	else
		queue->tail = link_;
	queue->head = link_;
	queue->length++;
}

void g_queue_push_tail_link(GQueue *queue, GList *link_)
{
	if (!queue || !link_)
		return;
	link_->next = NULL;
	link_->prev = queue->tail;
	if (queue->tail)
		queue->tail->next = link_;
	else
		queue->head = link_;
	queue->tail = link_;
	queue->length++;
}

GList *g_queue_pop_head_link(GQueue *queue)
{
	if (!queue || !queue->head)
		return NULL;
	GList *link_ = queue->head;
	queue->head = link_->next;
	if (queue->head)
		queue->head->prev = NULL;
	else
		queue->tail = NULL;
	link_->next = NULL;
	link_->prev = NULL;
	if (queue->length > 0)
		queue->length--;
	return link_;
}

GList *g_queue_pop_tail_link(GQueue *queue)
{
	if (!queue || !queue->tail)
		return NULL;
	GList *link_ = queue->tail;
	queue->tail = link_->prev;
	if (queue->tail)
		queue->tail->next = NULL;
	else
		queue->head = NULL;
	link_->next = NULL;
	link_->prev = NULL;
	if (queue->length > 0)
		queue->length--;
	return link_;
}

void g_queue_unlink(GQueue *queue, GList *link_)
{
	if (!queue || !link_)
		return;
	if (link_ == queue->head) {
		queue->head = link_->next;
		if (queue->head)
			queue->head->prev = NULL;
		else
			queue->tail = NULL;
	} else if (link_ == queue->tail) {
		queue->tail = link_->prev;
		if (queue->tail)
			queue->tail->next = NULL;
		else
			queue->head = NULL;
	} else {
		if (!link_->prev || !link_->next)
			return;
		link_->prev->next = link_->next;
		link_->next->prev = link_->prev;
	}
	link_->next = NULL;
	link_->prev = NULL;
	if (queue->length > 0)
		queue->length--;
}

/* Minimal GLib test framework compatible with g_test_add_func() users. */
typedef struct {
	gchar *path;
	GTestFunc func;
	GTestDataFunc data_func;
	gpointer data;
	GDestroyNotify destroy;
	gsize fixture_size;
	GTestFixtureFunc setup;
	GTestFixtureFunc fixture_test;
	GTestFixtureFunc teardown;
} DTKTestEntry;

static DTKTestEntry *dtk_test_entries;
static guint dtk_test_count;
static guint dtk_test_alloc;
static gboolean dtk_test_failed;
static gboolean dtk_test_tap;
static const gchar *dtk_test_current_path;
static void dtk_test_run_root(void);

static void dtk_test_add(const gchar *path, GTestFunc func, GTestDataFunc data_func,
			 gpointer data, GDestroyNotify destroy)
{
	if (!path || (!func && !data_func))
		return;
	if (dtk_test_count == dtk_test_alloc) {
		dtk_test_alloc = dtk_test_alloc ? dtk_test_alloc * 2 : 16;
		dtk_test_entries = g_renew(DTKTestEntry, dtk_test_entries, dtk_test_alloc);
	}
	DTKTestEntry *e = &dtk_test_entries[dtk_test_count++];
	memset(e, 0, sizeof(*e));
	e->path = g_strdup(path);
	e->func = func;
	e->data_func = data_func;
	e->data = data;
	e->destroy = destroy;
}

void g_test_add_vtable(const gchar *testpath, gsize data_size, gconstpointer test_data,
		       GTestFixtureFunc data_setup, GTestFixtureFunc data_test,
		       GTestFixtureFunc data_teardown)
{
	dtk_test_add(testpath, NULL, NULL, NULL, NULL);
	DTKTestEntry *e = &dtk_test_entries[dtk_test_count - 1];
	e->fixture_size = data_size;
	e->data = (gpointer)test_data;
	e->setup = data_setup;
	e->fixture_test = data_test;
	e->teardown = data_teardown;
}

void g_test_init(gint *argc, gchar ***argv, ...)
{
	if (!argc || !argv || !*argv)
		return;
	gint out = 0;
	for (gint i = 0; i < *argc; i++) {
		const gchar *arg = (*argv)[i];
		gboolean drop = FALSE;
		if (i > 0) {
			if (strcmp(arg, "--tap") == 0)
				dtk_test_tap = TRUE;
			if (strcmp(arg, "--tap") == 0 || strcmp(arg, "-k") == 0 ||
			    strcmp(arg, "--keep-going") == 0 || strcmp(arg, "--verbose") == 0 ||
			    strcmp(arg, "-v") == 0 || strcmp(arg, "--quiet") == 0 ||
			    strcmp(arg, "-q") == 0 || strcmp(arg, "--no-undefined") == 0 ||
			    strncmp(arg, "--GTest", 7) == 0)
				drop = TRUE;
		}
		if (!drop)
			(*argv)[out++] = (*argv)[i];
	}
	(*argv)[out] = NULL;
	*argc = out;
}

void g_test_bug_base(const gchar *uri_pattern)
{
	(void)uri_pattern;
}

void g_test_add_func(const gchar *testpath, GTestFunc test_func)
{
	dtk_test_add(testpath, test_func, NULL, NULL, NULL);
}

void g_test_add_data_func(const gchar *testpath, gconstpointer test_data,
			  GTestDataFunc test_func)
{
	dtk_test_add(testpath, NULL, test_func, (gpointer)test_data, NULL);
}

void g_test_add_data_func_full(const gchar *testpath, gpointer test_data,
			       GTestDataFunc test_func, GDestroyNotify data_free_func)
{
	dtk_test_add(testpath, NULL, test_func, test_data, data_free_func);
}

gint g_test_run(void)
{
	dtk_test_failed = FALSE;
	if (dtk_test_tap)
		printf("1..%u\n", dtk_test_count);
	for (guint i = 0; i < dtk_test_count; i++) {
		DTKTestEntry *e = &dtk_test_entries[i];
		dtk_test_current_path = e->path;
		gboolean before_failed = dtk_test_failed;
		if (e->func)
			e->func();
		else if (e->data_func)
			e->data_func(e->data);
		else if (e->fixture_test) {
			gpointer fixture = e->fixture_size ? g_malloc0(e->fixture_size) : NULL;
			if (e->setup)
				e->setup(fixture, e->data);
			e->fixture_test(fixture, e->data);
			if (e->teardown)
				e->teardown(fixture, e->data);
			g_free(fixture);
		}
		if (dtk_test_tap)
			printf("%s %u - %s\n", dtk_test_failed && !before_failed ? "not ok" : "ok",
			       i + 1, e->path);
		fflush(stdout);
	}
	dtk_test_current_path = NULL;
	dtk_test_run_root();
	return dtk_test_failed ? 1 : 0;
}

void g_test_fail(void)
{
	dtk_test_failed = TRUE;
}

gboolean g_test_failed(void)
{
	return dtk_test_failed;
}

void g_test_skip(const gchar *msg)
{
	(void)msg;
}

const gchar *g_test_get_path(void)
{
	return dtk_test_current_path;
}

void g_test_bug(const gchar *bug_uri_snippet)
{
	(void)bug_uri_snippet;
}

struct GTestCase {
	gchar *name;
	gsize fixture_size;
	gpointer test_data;
	GTestFixtureFunc setup;
	GTestFixtureFunc test;
	GTestFixtureFunc teardown;
};

struct GTestSuite {
	gchar *name;
	GSList *cases;
	GSList *suites;
};

static GTestSuite *dtk_test_root;

GTestSuite *g_test_get_root(void)
{
	if (!dtk_test_root) {
		dtk_test_root = g_new0(GTestSuite, 1);
		dtk_test_root->name = g_strdup("");
	}
	return dtk_test_root;
}

GTestSuite *g_test_create_suite(const char *suite_name)
{
	if (!suite_name)
		return NULL;
	GTestSuite *suite = g_new0(GTestSuite, 1);
	suite->name = g_strdup(suite_name);
	return suite;
}

GTestCase *g_test_create_case(const char *test_name, gsize data_size,
			      gconstpointer test_data, GTestFixtureFunc data_setup,
			      GTestFixtureFunc data_test, GTestFixtureFunc data_teardown)
{
	if (!test_name || !data_test)
		return NULL;
	GTestCase *tc = g_new0(GTestCase, 1);
	tc->name = g_strdup(test_name);
	tc->fixture_size = data_size;
	tc->test_data = (gpointer)test_data;
	tc->setup = data_setup;
	tc->test = data_test;
	tc->teardown = data_teardown;
	return tc;
}

void g_test_suite_add(GTestSuite *suite, GTestCase *test_case)
{
	if (suite && test_case)
		suite->cases = g_slist_append(suite->cases, test_case);
}

void g_test_suite_add_suite(GTestSuite *suite, GTestSuite *nestedsuite)
{
	if (suite && nestedsuite)
		suite->suites = g_slist_append(suite->suites, nestedsuite);
}

void g_test_case_free(GTestCase *test_case)
{
	if (!test_case)
		return;
	g_free(test_case->name);
	g_free(test_case);
}

void g_test_suite_free(GTestSuite *suite)
{
	if (!suite)
		return;
	for (GSList *l = suite->cases; l; l = l->next)
		g_test_case_free(l->data);
	g_slist_free(suite->cases);
	for (GSList *l = suite->suites; l; l = l->next)
		g_test_suite_free(l->data);
	g_slist_free(suite->suites);
	g_free(suite->name);
	g_free(suite);
}

static int dtk_test_run_suite_internal(GTestSuite *suite)
{
	int failures = 0;
	if (!suite)
		return 0;
	for (GSList *l = suite->cases; l; l = l->next) {
		GTestCase *tc = l->data;
		gboolean before = dtk_test_failed;
		gpointer fixture = tc->fixture_size ? g_malloc0(tc->fixture_size) : NULL;
		if (tc->setup)
			tc->setup(fixture, tc->test_data);
		if (tc->test)
			tc->test(fixture, tc->test_data);
		if (tc->teardown)
			tc->teardown(fixture, tc->test_data);
		g_free(fixture);
		if (dtk_test_failed && !before)
			failures++;
	}
	for (GSList *l = suite->suites; l; l = l->next)
		failures += dtk_test_run_suite_internal(l->data);
	return failures;
}

int g_test_run_suite(GTestSuite *suite)
{
	dtk_test_failed = FALSE;
	int failures = dtk_test_run_suite_internal(suite);
	return failures ? 1 : 0;
}

static void dtk_test_run_root(void)
{
	if (dtk_test_root && (dtk_test_root->cases || dtk_test_root->suites))
		dtk_test_run_suite_internal(dtk_test_root);
}

static gboolean dtk_test_trap_failed;
static gchar *dtk_test_trap_stderr_buf;
static gchar *dtk_test_trap_stdout_buf;

static gchar *dtk_test_read_fd_all(int fd)
{
	GString *out = g_string_new(NULL);
	char buf[1024];
	for (;;) {
		ssize_t n = read(fd, buf, sizeof buf);
		if (n > 0) {
			g_string_append_len(out, buf, n);
			continue;
		}
		if (n < 0 && errno == EINTR)
			continue;
		break;
	}
	return g_string_free(out, FALSE);
}

gboolean g_test_trap_fork(guint64 usec_timeout, GTestTrapFlags test_trap_flags)
{
	(void)usec_timeout;
	int out_pipe[2] = { -1, -1 }, err_pipe[2] = { -1, -1 };
	gboolean capture_out = (test_trap_flags & G_TEST_TRAP_SILENCE_STDOUT) != 0;
	gboolean capture_err = (test_trap_flags & G_TEST_TRAP_SILENCE_STDERR) != 0;
	if (capture_out && pipe(out_pipe) != 0)
		return FALSE;
	if (capture_err && pipe(err_pipe) != 0) {
		if (out_pipe[0] >= 0) { close(out_pipe[0]); close(out_pipe[1]); }
		return FALSE;
	}
	fflush(NULL);
	pid_t pid = fork();
	if (pid == 0) {
		if (out_pipe[0] >= 0) { close(out_pipe[0]); dup2(out_pipe[1], STDOUT_FILENO); close(out_pipe[1]); }
		if (err_pipe[0] >= 0) { close(err_pipe[0]); dup2(err_pipe[1], STDERR_FILENO); close(err_pipe[1]); }
		return TRUE;
	}
	if (pid < 0) {
		if (out_pipe[0] >= 0) { close(out_pipe[0]); close(out_pipe[1]); }
		if (err_pipe[0] >= 0) { close(err_pipe[0]); close(err_pipe[1]); }
		return FALSE;
	}
	if (out_pipe[1] >= 0) close(out_pipe[1]);
	if (err_pipe[1] >= 0) close(err_pipe[1]);
	g_free(dtk_test_trap_stdout_buf);
	g_free(dtk_test_trap_stderr_buf);
	dtk_test_trap_stdout_buf = out_pipe[0] >= 0 ? dtk_test_read_fd_all(out_pipe[0]) : g_strdup("");
	dtk_test_trap_stderr_buf = err_pipe[0] >= 0 ? dtk_test_read_fd_all(err_pipe[0]) : g_strdup("");
	if (out_pipe[0] >= 0) close(out_pipe[0]);
	if (err_pipe[0] >= 0) close(err_pipe[0]);
	int status = 0;
	while (waitpid(pid, &status, 0) < 0 && errno == EINTR)
		;
	dtk_test_trap_failed = WIFSIGNALED(status) ||
		(WIFEXITED(status) && WEXITSTATUS(status) != 0);
	return FALSE;
}

static GRand *dtk_test_rand_state;
static GRand *dtk_test_rand(void)
{
	if (!dtk_test_rand_state)
		dtk_test_rand_state = g_rand_new_with_seed(0x1234);
	return dtk_test_rand_state;
}
guint32 g_test_rand_int(void) { return g_rand_int(dtk_test_rand()); }
gint32 g_test_rand_int_range(gint32 begin, gint32 end)
{
	return g_rand_int_range(dtk_test_rand(), begin, end);
}
double g_test_rand_double(void) { return g_rand_double(dtk_test_rand()); }
double g_test_rand_double_range(double range_start, double range_end)
{
	return g_rand_double_range(dtk_test_rand(), range_start, range_end);
}

gboolean g_test_trap_has_passed(void) { return !dtk_test_trap_failed; }
gboolean g_test_trap_has_skipped(void) { return FALSE; }
gboolean g_test_trap_reached_timeout(void) { return FALSE; }

static gboolean dtk_test_in_subprocess;

gboolean g_test_subprocess(void)
{
	return dtk_test_in_subprocess;
}

void g_test_trap_subprocess(const gchar *test_path, guint64 usec_timeout,
			    GTestSubprocessFlags test_flags)
{
	(void)usec_timeout;
	if (dtk_test_in_subprocess)
		return;
	const gchar *path = test_path ? test_path : dtk_test_current_path;
	DTKTestEntry *entry = NULL;
	for (guint i = 0; i < dtk_test_count; i++) {
		if (path && strcmp(dtk_test_entries[i].path, path) == 0) {
			entry = &dtk_test_entries[i];
			break;
		}
	}
	g_free(dtk_test_trap_stderr_buf);
	g_free(dtk_test_trap_stdout_buf);
	dtk_test_trap_stderr_buf = g_strdup("");
	dtk_test_trap_stdout_buf = g_strdup("");
	dtk_test_trap_failed = FALSE;
	if (!entry) {
		dtk_test_trap_failed = FALSE;
		return;
	}
	int out_pipe[2] = { -1, -1 }, err_pipe[2] = { -1, -1 };
	if (!(test_flags & G_TEST_SUBPROCESS_INHERIT_STDOUT) && pipe(out_pipe) != 0)
		return;
	if (!(test_flags & G_TEST_SUBPROCESS_INHERIT_STDERR) && pipe(err_pipe) != 0) {
		if (out_pipe[0] >= 0) { close(out_pipe[0]); close(out_pipe[1]); }
		return;
	}
	pid_t pid = fork();
	if (pid == 0) {
		if (out_pipe[0] >= 0) { close(out_pipe[0]); dup2(out_pipe[1], STDOUT_FILENO); close(out_pipe[1]); }
		if (err_pipe[0] >= 0) { close(err_pipe[0]); dup2(err_pipe[1], STDERR_FILENO); close(err_pipe[1]); }
		dtk_test_in_subprocess = TRUE;
		dtk_test_current_path = entry->path;
		if (entry->func)
			entry->func();
		else if (entry->data_func)
			entry->data_func(entry->data);
		else if (entry->fixture_test) {
			gpointer fixture = entry->fixture_size ? g_malloc0(entry->fixture_size) : NULL;
			if (entry->setup)
				entry->setup(fixture, entry->data);
			entry->fixture_test(fixture, entry->data);
			if (entry->teardown)
				entry->teardown(fixture, entry->data);
			g_free(fixture);
		}
		fflush(NULL);
		_exit(0);
	}
	if (pid < 0) {
		if (out_pipe[0] >= 0) { close(out_pipe[0]); close(out_pipe[1]); }
		if (err_pipe[0] >= 0) { close(err_pipe[0]); close(err_pipe[1]); }
		return;
	}
	if (out_pipe[1] >= 0) close(out_pipe[1]);
	if (err_pipe[1] >= 0) close(err_pipe[1]);
	g_free(dtk_test_trap_stdout_buf);
	g_free(dtk_test_trap_stderr_buf);
	dtk_test_trap_stdout_buf = out_pipe[0] >= 0 ? dtk_test_read_fd_all(out_pipe[0]) : g_strdup("");
	dtk_test_trap_stderr_buf = err_pipe[0] >= 0 ? dtk_test_read_fd_all(err_pipe[0]) : g_strdup("");
	if (out_pipe[0] >= 0) close(out_pipe[0]);
	if (err_pipe[0] >= 0) close(err_pipe[0]);
	int status = 0;
	while (waitpid(pid, &status, 0) < 0 && errno == EINTR)
		;
	dtk_test_trap_failed = WIFSIGNALED(status) ||
		(WIFEXITED(status) && WEXITSTATUS(status) != 0);
}

void g_test_trap_assert_failed(void)
{
	if (!dtk_test_trap_failed) {
		dtk_test_failed = TRUE;
		g_assertion_message_expr(G_LOG_DOMAIN, __FILE__, __LINE__, G_STRFUNC,
					 "subprocess did not fail");
	}
}

static gboolean dtk_test_glob_match(const gchar *pattern, const gchar *string)
{
	const gchar *p = pattern, *s = string;
	const gchar *star = NULL, *match = NULL;
	while (*s) {
		if (*p == '*') {
			star = p++;
			match = s;
		} else if (*p == '?' || *p == *s) {
			p++;
			s++;
		} else if (star) {
			p = star + 1;
			s = ++match;
		} else {
			return FALSE;
		}
	}
	while (*p == '*')
		p++;
	return *p == '\0';
}

void g_test_trap_assert_stderr(const gchar *serrpattern)
{
	if (!serrpattern || !dtk_test_glob_match(serrpattern, dtk_test_trap_stderr_buf ? dtk_test_trap_stderr_buf : "")) {
		dtk_test_failed = TRUE;
		g_assertion_message_expr(G_LOG_DOMAIN, __FILE__, __LINE__, G_STRFUNC,
					 "stderr did not match pattern");
	}
}

void g_test_trap_assert_stdout(const gchar *soutpattern)
{
	if (!soutpattern || !dtk_test_glob_match(soutpattern, dtk_test_trap_stdout_buf ? dtk_test_trap_stdout_buf : "")) {
		dtk_test_failed = TRUE;
		g_assertion_message_expr(G_LOG_DOMAIN, __FILE__, __LINE__, G_STRFUNC,
					 "stdout did not match pattern");
	}
}

void g_test_trap_assert_stderr_unmatched(const gchar *serrpattern)
{
	if (serrpattern && dtk_test_glob_match(serrpattern, dtk_test_trap_stderr_buf ? dtk_test_trap_stderr_buf : "")) {
		dtk_test_failed = TRUE;
		g_assertion_message_expr(G_LOG_DOMAIN, __FILE__, __LINE__, G_STRFUNC,
					 "stderr unexpectedly matched pattern");
	}
}

void g_test_trap_assert_stdout_unmatched(const gchar *soutpattern)
{
	if (soutpattern && dtk_test_glob_match(soutpattern, dtk_test_trap_stdout_buf ? dtk_test_trap_stdout_buf : "")) {
		dtk_test_failed = TRUE;
		g_assertion_message_expr(G_LOG_DOMAIN, __FILE__, __LINE__, G_STRFUNC,
					 "stdout unexpectedly matched pattern");
	}
}

gchar *g_strescape(const gchar *source, const gchar *exceptions)
{
	if (!source)
		return NULL;
	GString *out = g_string_new(NULL);
	for (const guchar *p = (const guchar *)source; *p; p++) {
		guchar c = *p;
		if (exceptions && strchr(exceptions, (gchar)c) && c != '\\' && c != '"') {
			g_string_append_c(out, (gchar)c);
			continue;
		}
		switch (c) {
		case '\\': g_string_append(out, "\\\\"); break;
		case '"': g_string_append(out, "\\\""); break;
		case '\n': g_string_append(out, "\\n"); break;
		case '\r': g_string_append(out, "\\r"); break;
		case '\t': g_string_append(out, "\\t"); break;
		case '\b': g_string_append(out, "\\b"); break;
		case '\f': g_string_append(out, "\\f"); break;
		case '\v': g_string_append(out, "\\v"); break;
		default:
			if (c < 0x20 || c == 0x7f) {
				gchar buf[8];
				g_snprintf(buf, sizeof buf, "\\%03o", c);
				g_string_append(out, buf);
			} else {
				g_string_append_c(out, (gchar)c);
			}
			break;
		}
	}
	return g_string_free(out, FALSE);
}

/* GNode subset */
GNode *g_node_new(gpointer data)
{
	GNode *node = g_new0(GNode, 1);
	node->data = data;
	return node;
}

static void dtk_node_free_tree(GNode *node)
{
	if (!node)
		return;
	GNode *child = node->children;
	while (child) {
		GNode *next = child->next;
		dtk_node_free_tree(child);
		child = next;
	}
	g_free(node);
}

void g_node_destroy(GNode *root)
{
	if (!root)
		return;
	if (root->parent) {
		GNode *parent = root->parent;
		if (root->prev)
			root->prev->next = root->next;
		else
			parent->children = root->next;
		if (root->next)
			root->next->prev = root->prev;
		root->parent = NULL;
	}
	dtk_node_free_tree(root);
}

GNode *g_node_insert_data(GNode *parent, gint position, gpointer data)
{
	if (!parent)
		return NULL;
	GNode *node = g_node_new(data);
	node->parent = parent;
	if (position < 0) {
		GNode *last = parent->children;
		if (!last) {
			parent->children = node;
		} else {
			while (last->next)
				last = last->next;
			last->next = node;
			node->prev = last;
		}
		return node;
	}
	if (position == 0 || !parent->children) {
		node->next = parent->children;
		if (parent->children)
			parent->children->prev = node;
		parent->children = node;
		return node;
	}
	GNode *prev = parent->children;
	for (gint i = 0; i < position - 1 && prev->next; i++)
		prev = prev->next;
	node->next = prev->next;
	if (prev->next)
		prev->next->prev = node;
	node->prev = prev;
	prev->next = node;
	return node;
}

GNode *g_node_first_child(GNode *node) { return node ? node->children : NULL; }
GNode *g_node_next_sibling(GNode *node) { return node ? node->next : NULL; }
GNode *g_node_prev_sibling(GNode *node) { return node ? node->prev : NULL; }

guint g_node_n_children(GNode *node)
{
	guint n = 0;
	for (GNode *c = node ? node->children : NULL; c; c = c->next)
		n++;
	return n;
}

static gboolean dtk_node_traverse(GNode *node, GTraverseType order, GTraverseFlags flags,
				  gint depth, gint max_depth, GNodeTraverseFunc func,
				  gpointer data)
{
	if (!node)
		return FALSE;
	if (max_depth >= 0 && depth > max_depth)
		return FALSE;
	gboolean is_leaf = node->children == NULL;
	if (order == G_PRE_ORDER) {
		if (((is_leaf && (flags & G_TRAVERSE_LEAVES)) ||
		     (!is_leaf && (flags & G_TRAVERSE_NON_LEAVES))) && func(node, data))
			return TRUE;
	} else if (order == G_IN_ORDER) {
		if (func && node->children) {
			/* visit first child subtree first for in-order approximation */
		}
		if (((is_leaf && (flags & G_TRAVERSE_LEAVES)) ||
		     (!is_leaf && (flags & G_TRAVERSE_NON_LEAVES))) && func(node, data))
			return TRUE;
	}
	for (GNode *c = node->children; c; c = c->next) {
		if (dtk_node_traverse(c, order, flags, depth + 1, max_depth, func, data))
			return TRUE;
	}
	if (order == G_POST_ORDER &&
	    ((is_leaf && (flags & G_TRAVERSE_LEAVES)) ||
	     (!is_leaf && (flags & G_TRAVERSE_NON_LEAVES))) && func(node, data))
		return TRUE;
	return FALSE;
}

void g_node_traverse(GNode *root, GTraverseType order, GTraverseFlags flags,
		     gint max_depth, GNodeTraverseFunc func, gpointer data)
{
	if (!root || !func)
		return;
	if (order != G_LEVEL_ORDER) {
		dtk_node_traverse(root, order, flags, 0, max_depth, func, data);
		return;
	}
	GNode **queue = g_new(GNode *, 64);
	guint head = 0, tail = 0, alloc = 64;
	queue[tail++] = root;
	while (head < tail) {
		GNode *node = queue[head++];
		gboolean is_leaf = node->children == NULL;
		if ((is_leaf && (flags & G_TRAVERSE_LEAVES)) ||
		    (!is_leaf && (flags & G_TRAVERSE_NON_LEAVES))) {
			if (func(node, data))
				break;
		}
		for (GNode *c = node->children; c; c = c->next) {
			if (tail == alloc) {
				alloc *= 2;
				queue = g_renew(GNode *, queue, alloc);
			}
			queue[tail++] = c;
		}
	}
	g_free(queue);
}

void g_node_children_foreach(GNode *node, GTraverseFlags flags, GNodeForeachFunc func,
			     gpointer data)
{
	if (!node || !func)
		return;
	for (GNode *c = node->children; c; c = c->next) {
		gboolean is_leaf = c->children == NULL;
		if ((is_leaf && (flags & G_TRAVERSE_LEAVES)) ||
		    (!is_leaf && (flags & G_TRAVERSE_NON_LEAVES)))
			func(c, data);
	}
}

gchar *g_strstr_len(const gchar *haystack, gssize haystack_len, const gchar *needle)
{
	if (!haystack || !needle)
		return NULL;
	gsize actual = strlen(haystack);
	gsize hlen = haystack_len < 0 ? actual : (gsize)haystack_len;
	if (hlen > actual)
		hlen = actual;
	gsize nlen = strlen(needle);
	if (nlen == 0)
		return (gchar *)haystack;
	if (nlen > hlen)
		return NULL;
	for (gsize i = 0; i + nlen <= hlen; i++)
		if (haystack[i] == needle[0] && memcmp(haystack + i, needle, nlen) == 0)
			return (gchar *)(haystack + i);
	return NULL;
}

static gboolean dtk_is_ascii_digit(gunichar c) { return c >= '0' && c <= '9'; }
static gboolean dtk_is_ascii_upper(gunichar c) { return c >= 'A' && c <= 'Z'; }
static gboolean dtk_is_ascii_lower(gunichar c) { return c >= 'a' && c <= 'z'; }

gboolean g_unichar_isalnum(gunichar c)
{
	return dtk_is_ascii_digit(c) || g_unichar_isalpha(c);
}

gboolean g_unichar_isalpha(gunichar c)
{
	if (dtk_is_ascii_upper(c) || dtk_is_ascii_lower(c))
		return TRUE;
	if (c >= 0xc0 && c <= 0xff && c != 0xd7 && c != 0xf7)
		return TRUE;
	return FALSE;
}

gboolean g_unichar_isdigit(gunichar c)
{
	return dtk_is_ascii_digit(c);
}

gboolean g_unichar_isspace(gunichar c)
{
	return c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == '\f' || c == '\v' ||
	       c == 0x85 || c == 0xa0;
}

gboolean g_unichar_isupper(gunichar c)
{
	return dtk_is_ascii_upper(c) || (c >= 0xc0 && c <= 0xde && c != 0xd7);
}

gboolean g_unichar_islower(gunichar c)
{
	return dtk_is_ascii_lower(c) || (c >= 0xe0 && c <= 0xfe && c != 0xf7);
}

gunichar g_unichar_toupper(gunichar c)
{
	if (dtk_is_ascii_lower(c))
		return c - 'a' + 'A';
	if (g_unichar_islower(c)) {
		if (c == 0xff)
			return 0x178;
		if (c >= 0xe0 && c <= 0xfe && c != 0xf7)
			return c - 0x20;
	}
	return c;
}

gunichar g_unichar_tolower(gunichar c)
{
	if (dtk_is_ascii_upper(c))
		return c - 'A' + 'a';
	if (g_unichar_isupper(c) && c != 0xd7)
		return c + 0x20;
	return c;
}

gchar *g_utf8_normalize(const gchar *str, gssize len, GNormalizeMode mode)
{
	(void)mode;
	if (!str)
		return NULL;
	gsize n = len < 0 ? strlen(str) : (gsize)len;
	if (g_utf8_validate(str, (gssize)n, NULL))
		return g_strndup(str, n);
	GString *out = g_string_new(NULL);
	for (gsize i = 0; i < n; ) {
		gsize valid_bytes = 0;
		if (g_utf8_validate(str + i, (gssize)(n - i), NULL)) {
			g_string_append_len(out, str + i, n - i);
			break;
		}
		guchar c = (guchar)str[i];
		if (c < 0x80) {
			g_string_append_c(out, (gchar)c);
			i++;
		} else {
			/* find length of validated prefix by checking char */
			g_string_append(out, "\xef\xbf\xbd");
			gsize step = dtk_utf8_char_len(c);
			if (step == 0)
				step = 1;
			i += step;
		}
		(void)valid_bytes;
	}
	return g_string_free(out, FALSE);
}

gchar *g_utf8_casefold(const gchar *str, gssize len)
{
	if (!str)
		return NULL;
	gsize n = len < 0 ? strlen(str) : (gsize)len;
	GString *out = g_string_new(NULL);
	for (gsize i = 0; i < n; ) {
		gunichar ch = g_utf8_get_char(str + i);
		if (ch == (gunichar)-1) {
			g_string_append_c(out, str[i]);
			i++;
			continue;
		}
		const gchar *next = g_utf8_next_char(str + i);
		gsize step = (gsize)(next - (str + i));
		if (i + step > n)
			step = n - i;
		g_string_append_unichar(out, g_unichar_tolower(ch));
		i += step;
	}
	return g_string_free(out, FALSE);
}

gchar *g_utf8_strreverse(const gchar *str, gssize len)
{
	if (!str)
		return NULL;
	gsize n = len < 0 ? strlen(str) : (gsize)len;
	GArray *offsets = g_array_new(FALSE, FALSE, sizeof(gsize));
	for (gsize i = 0; i < n; ) {
		g_array_append_val(offsets, i);
		gunichar ch = g_utf8_get_char(str + i);
		gsize step = ch == (gunichar)-1 ? 1 : (gsize)(g_utf8_next_char(str + i) - (str + i));
		if (i + step > n)
			step = n - i;
		i += step;
	}
	g_array_append_val(offsets, n);
	GString *out = g_string_new(NULL);
	for (guint idx = offsets->len - 1; idx > 0; idx--) {
		gsize start = g_array_index(offsets, gsize, idx - 1);
		gsize end = g_array_index(offsets, gsize, idx);
		g_string_append_len(out, str + start, end - start);
	}
	g_array_unref(offsets);
	return g_string_free(out, FALSE);
}

gchar *g_dir_make_tmp(const gchar *tmpl, GError **error)
{
	gchar *path;
	if (!tmpl)
		path = g_build_filename(g_get_tmp_dir(), "XXXXXX", NULL);
	else if (strchr(tmpl, '/'))
		path = g_strdup(tmpl);
	else
		path = g_build_filename(g_get_tmp_dir(), tmpl, NULL);
	gchar *res = g_mkdtemp(path);
	if (!res) {
		if (error && !*error)
			g_set_error_literal(error, G_FILE_ERROR, G_FILE_ERROR_FAILED,
					    "Failed to create temporary directory");
		g_free(path);
		return NULL;
	}
	return res;
}

guint g_spaced_primes_closest(guint num)
{
	static const guint primes[] = {
		11, 19, 37, 73, 109, 163, 251, 367, 557, 823, 1237, 1861, 2777,
		4177, 6247, 9371, 14057, 21089, 31627, 47417, 71129, 106681,
		160001, 240007, 360011, 540013, 810047, 1215079, 1822619,
		2733931, 4100897
	};
	for (gsize i = 0; i < G_N_ELEMENTS(primes); i++)
		if (num <= primes[i])
			return primes[i];
	return primes[G_N_ELEMENTS(primes) - 1];
}

gchar *g_test_build_filename(GTestFileType file_type, const gchar *first_path, ...)
{
	GString *out = g_string_new(NULL);
	const gchar *base = g_test_get_dir(file_type);
	if (base && *base) {
		g_string_append(out, base);
		if (out->len && out->str[out->len - 1] != '/')
			g_string_append_c(out, '/');
	}
	va_list ap;
	va_start(ap, first_path);
	const gchar *part = first_path;
	while (part) {
		if (out->len && out->str[out->len - 1] != '/' && part[0] != '/')
			g_string_append_c(out, '/');
		g_string_append(out, part);
		part = va_arg(ap, const gchar *);
	}
	va_end(ap);
	return g_string_free(out, FALSE);
}

const gchar *g_test_get_dir(GTestFileType file_type)
{
	const gchar *env = file_type == G_TEST_DIST ? g_getenv("G_TEST_SRCDIR") : g_getenv("G_TEST_BUILDDIR");
	if (env && *env)
		return env;
	const gchar *cwd = g_get_current_dir();
	return cwd ? cwd : ".";
}

void g_test_message(const gchar *format, ...)
{
	va_list ap;
	va_start(ap, format);
	dtk_vlog("# ", format, ap);
	va_end(ap);
}

GUnicodeType g_unichar_type(gunichar c)
{
	if (c < 0x20 || (c >= 0x7f && c <= 0x9f))
		return G_UNICODE_CONTROL;
	if (c >= 0xd800 && c <= 0xdfff)
		return G_UNICODE_SURROGATE;
	if (c == ' ' || c == 0xa0 || c == 0x2000 || c == 0x3000)
		return G_UNICODE_SPACE_SEPARATOR;
	if (c >= 'a' && c <= 'z')
		return G_UNICODE_LOWERCASE_LETTER;
	if (c >= 'A' && c <= 'Z')
		return G_UNICODE_UPPERCASE_LETTER;
	if (c >= '0' && c <= '9')
		return G_UNICODE_DECIMAL_NUMBER;
	if ((c >= 0xc0 && c <= 0xd6) || (c >= 0xd8 && c <= 0xde))
		return G_UNICODE_UPPERCASE_LETTER;
	if ((c >= 0xdf && c <= 0xf6) || (c >= 0xf8 && c <= 0xff))
		return G_UNICODE_LOWERCASE_LETTER;
	if (g_unichar_isprint(c))
		return G_UNICODE_OTHER_LETTER;
	return G_UNICODE_UNASSIGNED;
}

gboolean g_unichar_validate(gunichar ch)
{
	return ch <= 0x10ffff && !(ch >= 0xd800 && ch <= 0xdfff);
}

gint g_unichar_to_utf8(gunichar c, gchar *outbuf)
{
	if (c < 0x80) {
		if (outbuf) outbuf[0] = (gchar)c;
		return 1;
	}
	if (c < 0x800) {
		if (outbuf) {
			outbuf[0] = (gchar)(0xc0 | (c >> 6));
			outbuf[1] = (gchar)(0x80 | (c & 0x3f));
		}
		return 2;
	}
	if (c < 0x10000) {
		if (outbuf) {
			outbuf[0] = (gchar)(0xe0 | (c >> 12));
			outbuf[1] = (gchar)(0x80 | ((c >> 6) & 0x3f));
			outbuf[2] = (gchar)(0x80 | (c & 0x3f));
		}
		return 3;
	}
	if (c <= 0x10ffff) {
		if (outbuf) {
			outbuf[0] = (gchar)(0xf0 | (c >> 18));
			outbuf[1] = (gchar)(0x80 | ((c >> 12) & 0x3f));
			outbuf[2] = (gchar)(0x80 | ((c >> 6) & 0x3f));
			outbuf[3] = (gchar)(0x80 | (c & 0x3f));
		}
		return 4;
	}
	return 0;
}

guint g_double_hash(gconstpointer v)
{
	double d = *(const double *)v;
	if (d == 0.0)
		d = 0.0;
	guint64 bits;
	memcpy(&bits, &d, sizeof(bits));
	return (guint)(bits ^ (bits >> 32));
}

gboolean g_close(gint fd, GError **error)
{
	int rc = close(fd);
	if (rc != 0) {
		if (error && !*error)
			g_set_error_literal(error, G_FILE_ERROR, G_FILE_ERROR_FAILED,
					    "Failed to close file descriptor");
		return FALSE;
	}
	return TRUE;
}

/* Minimal GIOChannel + GIO watch source */
struct _GIOChannel {
	gint fd;
	gint ref_count;
	gboolean close_on_unref;
	GIOFlags flags;
	gchar *encoding;
	gboolean buffered;
};

static GIOChannel *dtk_io_channel_alloc(gint fd)
{
	GIOChannel *channel = g_new0(GIOChannel, 1);
	int fl;

	channel->fd = fd;
	channel->ref_count = 1;
	channel->close_on_unref = TRUE;
	channel->buffered = TRUE;

	fl = fcntl(fd, F_GETFL);
	if (fl >= 0) {
		int acc = fl & O_ACCMODE;
		if (acc == O_RDONLY || acc == O_RDWR)
			channel->flags |= G_IO_FLAG_IS_READABLE;
		if (acc == O_WRONLY || acc == O_RDWR)
			channel->flags |= G_IO_FLAG_IS_WRITEABLE;
		if (fl & O_NONBLOCK)
			channel->flags |= G_IO_FLAG_NONBLOCK;
		if (fl & O_APPEND)
			channel->flags |= G_IO_FLAG_APPEND;
	}
	if (lseek(fd, 0, SEEK_CUR) >= 0)
		channel->flags |= G_IO_FLAG_IS_SEEKABLE;

	return channel;
}

GIOChannel *g_io_channel_unix_new(gint fd)
{
	if (fd < 0)
		return NULL;
	return dtk_io_channel_alloc(fd);
}

GIOChannel *g_io_channel_ref(GIOChannel *channel)
{
	if (!channel)
		return NULL;
	__atomic_add_fetch(&channel->ref_count, 1, __ATOMIC_RELAXED);
	return channel;
}

void g_io_channel_unref(GIOChannel *channel)
{
	if (!channel)
		return;
	if (__atomic_sub_fetch(&channel->ref_count, 1, __ATOMIC_ACQ_REL) == 0) {
		if (channel->close_on_unref && channel->fd >= 0)
			close(channel->fd);
		g_free(channel->encoding);
		g_free(channel);
	}
}

void g_io_channel_set_close_on_unref(GIOChannel *channel, gboolean do_close)
{
	if (channel)
		channel->close_on_unref = do_close;
}

gint g_io_channel_unix_get_fd(GIOChannel *channel)
{
	return channel ? channel->fd : -1;
}

GIOStatus g_io_channel_set_flags(GIOChannel *channel, GIOFlags flags, GError **error)
{
	int fl;

	if (!channel || channel->fd < 0) {
		g_set_error_literal(error, G_FILE_ERROR, G_FILE_ERROR_FAILED,
				    "Channel is not open");
		return G_IO_STATUS_ERROR;
	}

	fl = fcntl(channel->fd, F_GETFL);
	if (fl < 0) {
		g_set_error_literal(error, G_FILE_ERROR, g_file_error_from_errno(errno),
				    g_strerror(errno));
		return G_IO_STATUS_ERROR;
	}

	if (flags & G_IO_FLAG_NONBLOCK)
		fl |= O_NONBLOCK;
	else
		fl &= ~O_NONBLOCK;
	if (flags & G_IO_FLAG_APPEND)
		fl |= O_APPEND;
	else
		fl &= ~O_APPEND;

	if (fcntl(channel->fd, F_SETFL, fl) < 0) {
		g_set_error_literal(error, G_FILE_ERROR, g_file_error_from_errno(errno),
				    g_strerror(errno));
		return G_IO_STATUS_ERROR;
	}

	channel->flags &= ~G_IO_FLAG_SET_MASK;
	channel->flags |= flags & G_IO_FLAG_SET_MASK;
	return G_IO_STATUS_NORMAL;
}

GIOFlags g_io_channel_get_flags(GIOChannel *channel)
{
	return channel ? channel->flags : 0;
}

GIOStatus g_io_channel_set_encoding(GIOChannel *channel, const gchar *encoding,
				    GError **error)
{
	gchar *copy = NULL;

	if (!channel) {
		g_set_error_literal(error, G_FILE_ERROR, G_FILE_ERROR_FAILED,
				    "Invalid channel");
		return G_IO_STATUS_ERROR;
	}
	if (encoding && strcmp(encoding, "UTF-8") != 0 &&
	    strcmp(encoding, "ASCII") != 0) {
		g_set_error_literal(error, G_CONVERT_ERROR,
				    G_CONVERT_ERROR_NO_CONVERSION,
				    "Conversion from character set is not supported");
		return G_IO_STATUS_ERROR;
	}
	if (encoding)
		copy = g_strdup(encoding);
	g_free(channel->encoding);
	channel->encoding = copy;
	return G_IO_STATUS_NORMAL;
}

const gchar *g_io_channel_get_encoding(GIOChannel *channel)
{
	return channel ? channel->encoding : NULL;
}

void g_io_channel_set_buffered(GIOChannel *channel, gboolean buffered)
{
	if (channel)
		channel->buffered = buffered;
}

gboolean g_io_channel_get_buffered(GIOChannel *channel)
{
	return channel ? channel->buffered : FALSE;
}

GIOStatus g_io_channel_flush(GIOChannel *channel, GError **error)
{
	(void)channel;
	(void)error;
	return G_IO_STATUS_NORMAL;
}

GIOStatus g_io_channel_shutdown(GIOChannel *channel, gboolean flush, GError **error)
{
	GIOStatus status;

	if (!channel)
		return G_IO_STATUS_ERROR;
	if (flush) {
		status = g_io_channel_flush(channel, error);
		if (status != G_IO_STATUS_NORMAL)
			return status;
	}
	if (channel->fd >= 0) {
		if (close(channel->fd) < 0 && errno != EBADF) {
			g_set_error_literal(error, G_FILE_ERROR,
					    g_file_error_from_errno(errno),
					    g_strerror(errno));
			return G_IO_STATUS_ERROR;
		}
		channel->fd = -1;
	}
	return G_IO_STATUS_NORMAL;
}

GIOStatus g_io_channel_read_chars(GIOChannel *channel, gchar *buf, gsize count,
				  gsize *bytes_read, GError **error)
{
	ssize_t ret;

	if (bytes_read)
		*bytes_read = 0;
	if (!channel || channel->fd < 0) {
		g_set_error_literal(error, G_FILE_ERROR, G_FILE_ERROR_FAILED,
				    "Channel is not open");
		return G_IO_STATUS_ERROR;
	}
	if (count == 0)
		return G_IO_STATUS_NORMAL;

	do {
		ret = read(channel->fd, buf, count);
	} while (ret < 0 && errno == EINTR);

	if (ret < 0) {
		if (errno == EAGAIN || errno == EWOULDBLOCK)
			return G_IO_STATUS_AGAIN;
		g_set_error_literal(error, G_FILE_ERROR, g_file_error_from_errno(errno),
				    g_strerror(errno));
		return G_IO_STATUS_ERROR;
	}
	if (ret == 0)
		return G_IO_STATUS_EOF;
	if (bytes_read)
		*bytes_read = (gsize)ret;
	return G_IO_STATUS_NORMAL;
}

GIOStatus g_io_channel_write_chars(GIOChannel *channel, const gchar *buf, gssize count,
				   gsize *bytes_written, GError **error)
{
	ssize_t ret;

	if (bytes_written)
		*bytes_written = 0;
	if (!channel || channel->fd < 0) {
		g_set_error_literal(error, G_FILE_ERROR, G_FILE_ERROR_FAILED,
				    "Channel is not open");
		return G_IO_STATUS_ERROR;
	}
	if (count < 0)
		count = buf ? (gssize)strlen(buf) : 0;
	if (count == 0)
		return G_IO_STATUS_NORMAL;

	do {
		ret = write(channel->fd, buf, (gsize)count);
	} while (ret < 0 && errno == EINTR);

	if (ret < 0) {
		if (errno == EAGAIN || errno == EWOULDBLOCK)
			return G_IO_STATUS_AGAIN;
		g_set_error_literal(error, G_FILE_ERROR, g_file_error_from_errno(errno),
				    g_strerror(errno));
		return G_IO_STATUS_ERROR;
	}
	if (bytes_written)
		*bytes_written = (gsize)ret;
	return G_IO_STATUS_NORMAL;
}

typedef struct {
	GSource source;
	GIOChannel *channel;
	GIOCondition condition;
	GPollFD pollfd;
} DTKIOWatch;

static gboolean dtk_io_watch_prepare(GSource *source, gint *timeout_)
{
	(void)source;
	*timeout_ = -1;
	return FALSE;
}

static gboolean dtk_io_watch_check(GSource *source)
{
	DTKIOWatch *watch = (DTKIOWatch *)source;
	return (watch->pollfd.revents & (watch->pollfd.events | POLLERR | POLLHUP | POLLNVAL)) != 0;
}

static gboolean dtk_io_watch_dispatch(GSource *source, GSourceFunc callback, gpointer user_data)
{
	DTKIOWatch *watch = (DTKIOWatch *)source;
	GIOCondition cond = 0;
	GIOFunc func;
	if (watch->pollfd.revents & POLLIN) cond |= G_IO_IN;
	if (watch->pollfd.revents & POLLPRI) cond |= G_IO_PRI;
	if (watch->pollfd.revents & POLLOUT) cond |= G_IO_OUT;
	if (watch->pollfd.revents & POLLERR) cond |= G_IO_ERR;
	if (watch->pollfd.revents & POLLHUP) cond |= G_IO_HUP;
	if (watch->pollfd.revents & POLLNVAL) cond |= G_IO_NVAL;
	watch->pollfd.revents = 0;
	func = (GIOFunc)(void (*)(void))callback;
	if (!func)
		return G_SOURCE_REMOVE;
	(void)user_data;
	return func(watch->channel, cond, source->callback_user_data) ? G_SOURCE_CONTINUE : G_SOURCE_REMOVE;
}

static void dtk_io_watch_finalize(GSource *source)
{
	DTKIOWatch *watch = (DTKIOWatch *)source;
	if (watch->channel) {
		g_io_channel_unref(watch->channel);
		watch->channel = NULL;
	}
}

static GSourceFuncs dtk_io_watch_funcs = {
	.prepare = dtk_io_watch_prepare,
	.check = dtk_io_watch_check,
	.dispatch = dtk_io_watch_dispatch,
	.finalize = dtk_io_watch_finalize,
};

GSource *g_io_create_watch(GIOChannel *channel, GIOCondition condition)
{
	if (!channel)
		return NULL;
	DTKIOWatch *watch = (DTKIOWatch *)g_source_new(&dtk_io_watch_funcs, sizeof(DTKIOWatch));
	watch->channel = g_io_channel_ref(channel);
	watch->condition = condition;
	watch->pollfd.fd = channel->fd;
	watch->pollfd.events = 0;
	if (condition & G_IO_IN) watch->pollfd.events |= POLLIN;
	if (condition & G_IO_PRI) watch->pollfd.events |= POLLPRI;
	if (condition & G_IO_OUT) watch->pollfd.events |= POLLOUT;
	watch->pollfd.events |= POLLERR | POLLHUP | POLLNVAL;
	g_source_add_poll((GSource *)watch, &watch->pollfd);
	return (GSource *)watch;
}

guint g_io_add_watch_full(GIOChannel *channel, gint priority,
			  GIOCondition condition, GIOFunc func,
			  gpointer user_data, GDestroyNotify notify)
{
	GSource *source;
	guint id;

	if (!channel || !func)
		return 0;
	source = g_io_create_watch(channel, condition);
	if (!source)
		return 0;
	g_source_set_priority(source, priority);
	g_source_set_callback(source, (GSourceFunc)(void (*)(void))func,
			      user_data, notify);
	id = g_source_attach(source, NULL);
	g_source_unref(source);
	return id;
}

guint g_io_add_watch(GIOChannel *channel, GIOCondition condition,
		     GIOFunc func, gpointer user_data)
{
	return g_io_add_watch_full(channel, G_PRIORITY_DEFAULT, condition,
				   func, user_data, NULL);
}

const gchar *g_test_get_filename(GTestFileType file_type, const gchar *first_path, ...)
{
	static GPtrArray *cache;
	if (!cache)
		cache = g_ptr_array_new();
	GString *out = g_string_new(NULL);
	const gchar *base = g_test_get_dir(file_type);
	if (base && *base) {
		g_string_append(out, base);
		if (out->len && out->str[out->len - 1] != '/')
			g_string_append_c(out, '/');
	}
	va_list ap;
	va_start(ap, first_path);
	const gchar *part = first_path;
	while (part) {
		if (out->len && out->str[out->len - 1] != '/' && part[0] != '/')
			g_string_append_c(out, '/');
		g_string_append(out, part);
		part = va_arg(ap, const gchar *);
	}
	va_end(ap);
	gchar *res = g_string_free(out, FALSE);
	g_ptr_array_add(cache, res);
	return res;
}

void g_test_expect_message(const gchar *log_domain, GLogLevelFlags log_level,
			   const gchar *pattern)
{
	(void)log_domain;
	(void)log_level;
	(void)pattern;
}

void g_test_assert_expected_messages_internal(const gchar *domain, const gchar *file,
					      gint line, const gchar *func)
{
	(void)domain;
	(void)file;
	(void)line;
	(void)func;
}

typedef struct {
	GSource source;
	GPid pid;
	GChildWatchFunc func;
	gpointer data;
} DTKChildWatch;

static gboolean dtk_child_watch_prepare(GSource *source, gint *timeout_)
{
	(void)source;
	*timeout_ = 10;
	return FALSE;
}

static gboolean dtk_child_watch_check(GSource *source)
{
	DTKChildWatch *watch = (DTKChildWatch *)source;
	int status = 0;
	pid_t r = waitpid(watch->pid, &status, WNOHANG);
	if (r == watch->pid) {
		watch->source.__reserved[0] = (gpointer)(gintptr)status;
		return TRUE;
	}
	if (r < 0 && errno == ECHILD)
		return TRUE;
	return FALSE;
}

static gboolean dtk_child_watch_dispatch(GSource *source, GSourceFunc callback, gpointer user_data)
{
	DTKChildWatch *watch = (DTKChildWatch *)source;
	(void)callback;
	(void)user_data;
	int status = (int)(gintptr)source->__reserved[0];
	if (watch->func)
		watch->func(watch->pid, status, watch->data);
	return G_SOURCE_REMOVE;
}

static GSourceFuncs dtk_child_watch_funcs = {
	.prepare = dtk_child_watch_prepare,
	.check = dtk_child_watch_check,
	.dispatch = dtk_child_watch_dispatch,
	.finalize = NULL,
};

guint g_child_watch_add_full(gint priority, GPid pid, GChildWatchFunc function,
			     gpointer data, GDestroyNotify notify)
{
	DTKChildWatch *watch = (DTKChildWatch *)g_source_new(&dtk_child_watch_funcs,
							    sizeof(DTKChildWatch));
	watch->pid = pid;
	watch->func = function;
	watch->data = data;
	watch->source.priority = priority;
	if (notify)
		g_source_set_callback((GSource *)watch, NULL, data, notify);
	guint id = g_source_attach((GSource *)watch, g_main_context_default());
	g_source_unref((GSource *)watch);
	return id;
}

guint g_child_watch_add(GPid pid, GChildWatchFunc function, gpointer data)
{
	return g_child_watch_add_full(G_PRIORITY_DEFAULT, pid, function, data, NULL);
}

gchar *g_strnfill(gsize length, gchar fill_char)
{
	gchar *res = g_malloc(length + 1);
	if (length)
		memset(res, (guchar)fill_char, length);
	res[length] = '\0';
	return res;
}

gboolean g_test_slow(void) { return FALSE; }
gboolean g_test_thorough(void) { return FALSE; }
gboolean g_test_quick(void) { return TRUE; }
gboolean g_test_perf(void) { return FALSE; }
gboolean g_test_verbose(void) { return FALSE; }
gboolean g_test_quiet(void) { return FALSE; }
gboolean g_test_undefined(void) { return FALSE; }

/* Minimal g_unix_signal source support. */
static volatile sig_atomic_t dtk_unix_signal_flags[NSIG];

static void dtk_unix_signal_handler(int signum)
{
	if (signum > 0 && signum < NSIG)
		dtk_unix_signal_flags[signum] = 1;
}

typedef struct {
	GSource source;
	gint signum;
} DTKUnixSignalSource;

static gboolean dtk_unix_signal_prepare(GSource *source, gint *timeout_)
{
	DTKUnixSignalSource *sig = (DTKUnixSignalSource *)source;
	*timeout_ = -1;
	if (sig->signum > 0 && sig->signum < NSIG && dtk_unix_signal_flags[sig->signum]) {
		dtk_unix_signal_flags[sig->signum] = 0;
		return TRUE;
	}
	return FALSE;
}

static gboolean dtk_unix_signal_check(GSource *source)
{
	(void)source;
	return FALSE;
}

static gboolean dtk_unix_signal_dispatch(GSource *source, GSourceFunc callback, gpointer user_data)
{
	(void)source;
	if (!callback)
		return G_SOURCE_REMOVE;
	return callback(user_data);
}

static GSourceFuncs dtk_unix_signal_funcs = {
	.prepare = dtk_unix_signal_prepare,
	.check = dtk_unix_signal_check,
	.dispatch = dtk_unix_signal_dispatch,
	.finalize = NULL,
};

GSource *g_unix_signal_source_new(gint signum)
{
	if (signum <= 0 || signum >= NSIG)
		return NULL;
	struct sigaction sa;
	memset(&sa, 0, sizeof sa);
	sa.sa_handler = dtk_unix_signal_handler;
	sigemptyset(&sa.sa_mask);
	sa.sa_flags = SA_RESTART;
	sigaction(signum, &sa, NULL);
	DTKUnixSignalSource *src = (DTKUnixSignalSource *)g_source_new(&dtk_unix_signal_funcs,
								      sizeof(DTKUnixSignalSource));
	src->signum = signum;
	return (GSource *)src;
}

guint g_unix_signal_add_full(gint priority, gint signum, GSourceFunc function,
			     gpointer user_data, GDestroyNotify notify)
{
	GSource *source = g_unix_signal_source_new(signum);
	if (!source)
		return 0;
	if (notify)
		g_source_set_callback(source, function, user_data, notify);
	else
		g_source_set_callback(source, function, user_data, NULL);
	g_source_set_priority(source, priority);
	guint id = g_source_attach(source, NULL);
	g_source_unref(source);
	return id;
}

guint g_unix_signal_add(gint signum, GSourceFunc function, gpointer user_data)
{
	return g_unix_signal_add_full(G_PRIORITY_DEFAULT, signum, function, user_data, NULL);
}

void g_warn_message(const char *domain, const char *file, int line,
		    const char *func, const char *warnexpr)
{
	fprintf(stderr, "%s-WARNING **: %s:%d:%s: %s\n",
		domain ? domain : "", file ? file : "", line, func ? func : "",
		warnexpr ? warnexpr : "");
}


void g_string_append_uri_escaped(GString *string, const gchar *unescaped,
				 const gchar *reserved_chars_allowed,
				 gboolean allow_utf8)
{
	static const gchar hex[] = "0123456789ABCDEF";
	if (!string || !unescaped)
		return;
	for (const guchar *p = (const guchar *)unescaped; *p; p++) {
		guchar c = *p;
		gboolean safe = g_ascii_isalnum(c) || c == '-' || c == '_' ||
				c == '.' || c == '~';
		if (!safe && reserved_chars_allowed && strchr(reserved_chars_allowed, (gchar)c))
			safe = TRUE;
		if (!safe && allow_utf8 && c >= 0x80)
			safe = TRUE;
		if (safe) {
			g_string_append_c(string, (gchar)c);
		} else {
			g_string_append_c(string, '%');
			g_string_append_c(string, hex[(c >> 4) & 0xf]);
			g_string_append_c(string, hex[c & 0xf]);
		}
	}
}

/* GTimer */
struct _GTimer {
	gint64 start_us;
	gint64 elapsed_us;
	gboolean active;
};

GTimer *g_timer_new(void)
{
	GTimer *timer = g_new0(GTimer, 1);
	g_timer_start(timer);
	return timer;
}

void g_timer_destroy(GTimer *timer)
{
	g_free(timer);
}

void g_timer_start(GTimer *timer)
{
	if (!timer)
		return;
	timer->start_us = g_get_monotonic_time();
	timer->elapsed_us = 0;
	timer->active = TRUE;
}

void g_timer_stop(GTimer *timer)
{
	if (!timer || !timer->active)
		return;
	timer->elapsed_us += g_get_monotonic_time() - timer->start_us;
	timer->start_us = 0;
	timer->active = FALSE;
}

void g_timer_continue(GTimer *timer)
{
	if (!timer || timer->active)
		return;
	timer->start_us = g_get_monotonic_time();
	timer->active = TRUE;
}

gdouble g_timer_elapsed(GTimer *timer, gulong *microseconds)
{
	gint64 total;

	if (!timer)
		return 0.0;
	total = timer->elapsed_us;
	if (timer->active)
		total += g_get_monotonic_time() - timer->start_us;
	if (microseconds)
		*microseconds = (gulong)total;
	return (gdouble)total / (gdouble)G_USEC_PER_SEC;
}

void g_timer_reset(GTimer *timer)
{
	if (!timer)
		return;
	timer->start_us = g_get_monotonic_time();
	timer->elapsed_us = 0;
}

gboolean g_timer_is_active(GTimer *timer)
{
	return timer ? timer->active : FALSE;
}

/* g_pattern_match_simple */
gboolean g_pattern_match_simple(const gchar *pattern, const gchar *string)
{
	const gchar *p = pattern, *str = string;
	const gchar *star = NULL, *match = NULL;

	if (!pattern || !string)
		return FALSE;
	while (*str) {
		if (*p == '*') {
			star = p++;
			match = str;
		} else if (*p == '?' || *p == *str) {
			p++;
			str++;
		} else if (star) {
			p = star + 1;
			str = ++match;
		} else {
			return FALSE;
		}
	}
	while (*p == '*')
		p++;
	return *p == '\0';
}

/* g_strcanon */
gchar *g_strcanon(gchar *string, const gchar *valid_chars, gchar substitutor)
{
	gchar *p;

	if (!string)
		return NULL;
	if (!valid_chars)
		return string;
	for (p = string; *p; p++) {
		if (!strchr(valid_chars, *p))
			*p = substitutor;
	}
	return string;
}

/* g_queue_pop_nth */
gpointer g_queue_pop_nth(GQueue *queue, guint n)
{
	GList *node;
	gpointer data;

	if (!queue || n >= queue->length)
		return NULL;
	node = g_list_nth(queue->head, n);
	if (!node)
		return NULL;
	data = node->data;
	if (node->prev)
		node->prev->next = node->next;
	else
		queue->head = node->next;
	if (node->next)
		node->next->prev = node->prev;
	else
		queue->tail = node->prev;
	g_free(node);
	queue->length--;
	return data;
}

/* UTF-8 <-> UTF-16 conversion */
gunichar2 *g_utf8_to_utf16(const gchar *str, glong len, glong *items_read,
			   glong *items_written, GError **error)
{
	const guchar *p;
	gsize bytes;
	gsize units = 0;
	gunichar2 *out;
	glong read_bytes = 0;

	if (items_read)
		*items_read = 0;
	if (items_written)
		*items_written = 0;
	if (!str) {
		g_set_error_literal(error, G_CONVERT_ERROR,
				    G_CONVERT_ERROR_ILLEGAL_SEQUENCE,
				    "Invalid UTF-8 string");
		return NULL;
	}
	if (len < 0)
		bytes = strlen(str);
	else
		bytes = (gsize)len;
	if (!g_utf8_validate(str, (gssize)bytes, NULL)) {
		g_set_error_literal(error, G_CONVERT_ERROR,
				    G_CONVERT_ERROR_ILLEGAL_SEQUENCE,
				    "Invalid UTF-8 string");
		return NULL;
	}

	out = g_new0(gunichar2, bytes + 1);
	p = (const guchar *)str;
	while ((gsize)(p - (const guchar *)str) < bytes) {
		gunichar c = g_utf8_get_char((const gchar *)p);
		gsize n = dtk_utf8_char_len(*p);
		if (c < 0x10000) {
			out[units++] = (gunichar2)c;
		} else {
			gunichar v = c - 0x10000;
			out[units++] = (gunichar2)(0xd800 + (v >> 10));
			out[units++] = (gunichar2)(0xdc00 + (v & 0x3ff));
		}
		p += n;
		read_bytes += (glong)n;
	}
	/* NUL-terminate; items_written excludes the terminator. */
	out[units] = 0;
	if (items_read)
		*items_read = read_bytes;
	if (items_written)
		*items_written = (glong)units;
	return out;
}

gchar *g_utf16_to_utf8(const gunichar2 *str, glong len, glong *items_read,
		       glong *items_written, GError **error)
{
	gsize units = 0;
	gsize i;
	gsize out_len = 0;
	gchar *out;
	gchar *q;

	if (items_read)
		*items_read = 0;
	if (items_written)
		*items_written = 0;
	if (!str) {
		g_set_error_literal(error, G_CONVERT_ERROR,
				    G_CONVERT_ERROR_ILLEGAL_SEQUENCE,
				    "Invalid UTF-16 string");
		return NULL;
	}
	if (len < 0) {
		while (str[units])
			units++;
	} else {
		units = (gsize)len;
	}

	out = g_malloc(units * 4 + 1);
	q = out;
	for (i = 0; i < units; i++) {
		gunichar2 u = str[i];
		gunichar c;

		if (u >= 0xd800 && u <= 0xdbff) {
			gunichar2 lo;
			if (i + 1 >= units) {
				g_free(out);
				g_set_error_literal(error, G_CONVERT_ERROR,
						    G_CONVERT_ERROR_PARTIAL_INPUT,
						    "Partial UTF-16 character");
				return NULL;
			}
			lo = str[++i];
			if (lo < 0xdc00 || lo > 0xdfff) {
				g_free(out);
				g_set_error_literal(error, G_CONVERT_ERROR,
						    G_CONVERT_ERROR_ILLEGAL_SEQUENCE,
						    "Invalid UTF-16 surrogate pair");
				return NULL;
			}
			c = 0x10000 + (((gunichar)(u - 0xd800) << 10) |
				       (gunichar)(lo - 0xdc00));
		} else if (u >= 0xdc00 && u <= 0xdfff) {
			g_free(out);
			g_set_error_literal(error, G_CONVERT_ERROR,
					    G_CONVERT_ERROR_ILLEGAL_SEQUENCE,
					    "Invalid UTF-16 low surrogate");
			return NULL;
		} else {
			c = u;
		}

		if (c < 0x80) {
			*q++ = (gchar)c;
		} else if (c < 0x800) {
			*q++ = (gchar)(0xc0 | (c >> 6));
			*q++ = (gchar)(0x80 | (c & 0x3f));
		} else if (c < 0x10000) {
			*q++ = (gchar)(0xe0 | (c >> 12));
			*q++ = (gchar)(0x80 | ((c >> 6) & 0x3f));
			*q++ = (gchar)(0x80 | (c & 0x3f));
		} else {
			*q++ = (gchar)(0xf0 | (c >> 18));
			*q++ = (gchar)(0x80 | ((c >> 12) & 0x3f));
			*q++ = (gchar)(0x80 | ((c >> 6) & 0x3f));
			*q++ = (gchar)(0x80 | (c & 0x3f));
		}
	}
	*q = '\0';
	out_len = (gsize)(q - out);
	if (items_read)
		*items_read = (glong)(len < 0 ? units : (gsize)len);
	if (items_written)
		*items_written = (glong)out_len;
	return out;
}
