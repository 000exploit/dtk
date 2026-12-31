/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK GLib extra utilities needed by libsoup: refcounted boxes, GData/dataset,
 * collection helpers, string/UTF-8 helpers, language names, random numbers,
 * time zones, gettext shims and the GModule dynamic loader wrapper.
 */
#include <glib.h>
#include <gmodule.h>

#undef g_rc_box_acquire
#undef g_atomic_rc_box_acquire
#undef g_rc_box_dup
#undef g_atomic_rc_box_dup
#undef g_rc_box_new
#undef g_rc_box_new0
#undef g_atomic_rc_box_new
#undef g_atomic_rc_box_new0

#include <ctype.h>
#include <dlfcn.h>
#include <libintl.h>
#include <errno.h>
#include <limits.h>
#include <pthread.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/mman.h>
#include <sys/stat.h>

void g_abort(void)
{
	abort();
}

gboolean g_log_writer_default_would_drop(GLogLevelFlags log_level, const gchar *log_domain)
{
	(void)log_level;
	(void)log_domain;
	return FALSE;
}

/* ------------------------------------------------------------------ */
/* Refcounted boxes                                                    */
/* ------------------------------------------------------------------ */

typedef struct {
	gpointer raw;
	gsize ref_count;
	gsize size;
	gsize padding;
} DTKRcBoxHeader;

_Static_assert(sizeof(DTKRcBoxHeader) % 16 == 0,
	       "rc box header must preserve 16-byte alignment");

static DTKRcBoxHeader *dtk_rc_header(gpointer mem_block)
{
	return (DTKRcBoxHeader *)((guint8 *)mem_block - sizeof(DTKRcBoxHeader));
}

static gpointer dtk_rc_box_alloc_internal(gsize block_size, gboolean zero)
{
	if (block_size > G_MAXSIZE - sizeof(DTKRcBoxHeader) - 16)
		return NULL;
	gsize total = sizeof(DTKRcBoxHeader) + block_size + 16;
	guint8 *raw = zero ? g_malloc0(total) : g_malloc(total);
	if (!raw)
		return NULL;
	guintptr base = (guintptr)raw + sizeof(DTKRcBoxHeader);
	guintptr aligned = (base + 15u) & ~(guintptr)15u;
	DTKRcBoxHeader *hdr = dtk_rc_header((gpointer)aligned);
	hdr->raw = raw;
	hdr->ref_count = 1;
	hdr->size = block_size;
	return (gpointer)aligned;
}

static void dtk_rc_box_release_internal(gpointer mem_block, GDestroyNotify clear_func,
					gboolean atomic)
{
	if (!mem_block)
		return;
	DTKRcBoxHeader *hdr = dtk_rc_header(mem_block);
	gsize old;
	if (atomic) {
		old = __atomic_load_n(&hdr->ref_count, __ATOMIC_ACQUIRE);
		for (;;) {
			if (old == 0) {
				g_warning("rc_box_release: ref_count is zero");
				return;
			}
			if (__atomic_compare_exchange_n(&hdr->ref_count, &old, old - 1, FALSE,
							__ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE))
				break;
		}
	} else {
		old = hdr->ref_count;
		if (old == 0) {
			g_warning("rc_box_release: ref_count is zero");
			return;
		}
		hdr->ref_count = old - 1;
	}
	if (old != 1)
		return;
	gpointer raw = hdr->raw;
	if (clear_func)
		clear_func(mem_block);
	g_free(raw);
}

static gpointer dtk_rc_box_acquire_internal(gpointer mem_block, gboolean atomic)
{
	if (!mem_block)
		return NULL;
	DTKRcBoxHeader *hdr = dtk_rc_header(mem_block);
	if (atomic)
		__atomic_add_fetch(&hdr->ref_count, 1, __ATOMIC_ACQUIRE);
	else
		hdr->ref_count++;
	return mem_block;
}

static gpointer dtk_rc_box_dup_internal(gsize block_size, gconstpointer mem_block, gboolean atomic)
{
	if (!mem_block || block_size == 0)
		return NULL;
	gpointer res = dtk_rc_box_alloc_internal(block_size, FALSE);
	if (res)
		memcpy(res, mem_block, block_size);
	(void)atomic;
	return res;
}

gpointer g_rc_box_alloc(gsize block_size) { return dtk_rc_box_alloc_internal(block_size, FALSE); }
gpointer g_rc_box_alloc0(gsize block_size) { return dtk_rc_box_alloc_internal(block_size, TRUE); }
gpointer g_rc_box_dup(gsize s, gconstpointer m) { return dtk_rc_box_dup_internal(s, m, FALSE); }
gpointer g_rc_box_acquire(gpointer m) { return dtk_rc_box_acquire_internal(m, FALSE); }
void g_rc_box_release(gpointer m) { dtk_rc_box_release_internal(m, NULL, FALSE); }
void g_rc_box_release_full(gpointer m, GDestroyNotify c) { dtk_rc_box_release_internal(m, c, FALSE); }
gsize g_rc_box_get_size(gpointer m) { return m ? dtk_rc_header(m)->size : 0; }
gpointer g_atomic_rc_box_alloc(gsize block_size) { return dtk_rc_box_alloc_internal(block_size, FALSE); }
gpointer g_atomic_rc_box_alloc0(gsize block_size) { return dtk_rc_box_alloc_internal(block_size, TRUE); }
gpointer g_atomic_rc_box_dup(gsize s, gconstpointer m) { return dtk_rc_box_dup_internal(s, m, TRUE); }
gpointer g_atomic_rc_box_acquire(gpointer m) { return dtk_rc_box_acquire_internal(m, TRUE); }
void g_atomic_rc_box_release(gpointer m) { dtk_rc_box_release_internal(m, NULL, TRUE); }
void g_atomic_rc_box_release_full(gpointer m, GDestroyNotify c) { dtk_rc_box_release_internal(m, c, TRUE); }
gsize g_atomic_rc_box_get_size(gpointer m) { return m ? dtk_rc_header(m)->size : 0; }

/* ------------------------------------------------------------------ */
/* GData / dataset / datalist                                          */
/* ------------------------------------------------------------------ */

typedef struct DTKDataEntry {
	GQuark key;
	gpointer data;
	GDestroyNotify destroy;
	struct DTKDataEntry *next;
} DTKDataEntry;

struct _GData {
	guint flags;
	DTKDataEntry *entries;
};

static void dtk_datalist_destroy(GData *data)
{
	if (!data)
		return;
	DTKDataEntry *e = data->entries;
	while (e) {
		DTKDataEntry *next = e->next;
		if (e->destroy)
			e->destroy(e->data);
		g_free(e);
		e = next;
	}
	g_free(data);
}

void g_datalist_init(GData **datalist)
{
	if (datalist)
		*datalist = NULL;
}

void g_datalist_clear(GData **datalist)
{
	if (!datalist)
		return;
	dtk_datalist_destroy(*datalist);
	*datalist = NULL;
}

gpointer g_datalist_id_get_data(GData **datalist, GQuark key_id)
{
	if (!datalist || !*datalist || key_id == 0)
		return NULL;
	for (DTKDataEntry *e = (*datalist)->entries; e; e = e->next)
		if (e->key == key_id)
			return e->data;
	return NULL;
}

void g_datalist_id_set_data_full(GData **datalist, GQuark key_id, gpointer data,
				 GDestroyNotify destroy_func)
{
	if (!datalist || !key_id)
		return;
	if (!*datalist) {
		if (!data)
			return;
		*datalist = g_new0(GData, 1);
	}
	GData *dl = *datalist;
	DTKDataEntry **pp = &dl->entries;
	for (DTKDataEntry *e = dl->entries; e; pp = &e->next, e = e->next) {
		if (e->key == key_id) {
			gpointer old = e->data;
			GDestroyNotify old_destroy = e->destroy;
			if (!data) {
				*pp = e->next;
				g_free(e);
			} else {
				e->data = data;
				e->destroy = destroy_func;
			}
			if (old_destroy)
				old_destroy(old);
			return;
		}
	}
	if (!data)
		return;
	DTKDataEntry *ne = g_new0(DTKDataEntry, 1);
	ne->key = key_id;
	ne->data = data;
	ne->destroy = destroy_func;
	*pp = ne;
}

gpointer g_datalist_id_remove_no_notify(GData **datalist, GQuark key_id)
{
	if (!datalist || !*datalist || !key_id)
		return NULL;
	DTKDataEntry **pp = &(*datalist)->entries;
	for (DTKDataEntry *e = *pp; e; pp = &e->next, e = e->next) {
		if (e->key == key_id) {
			gpointer data = e->data;
			*pp = e->next;
			g_free(e);
			return data;
		}
	}
	return NULL;
}

void g_datalist_foreach(GData **datalist, GDataForeachFunc func, gpointer user_data)
{
	if (!datalist || !*datalist || !func)
		return;
	guint n = 0;
	for (DTKDataEntry *e = (*datalist)->entries; e; e = e->next)
		n++;
	GQuark *keys = n ? g_new(GQuark, n) : NULL;
	gpointer *vals = n ? g_new(gpointer, n) : NULL;
	guint i = 0;
	for (DTKDataEntry *e = (*datalist)->entries; e && i < n; e = e->next) {
		keys[i] = e->key;
		vals[i] = e->data;
		i++;
	}
	for (guint j = 0; j < i; j++)
		func(keys[j], vals[j], user_data);
	g_free(keys);
	g_free(vals);
}

static GData **dtk_dataset_location(gconstpointer loc)
{
	return (GData **)(guintptr)loc;
}

void g_dataset_destroy(gconstpointer dataset_location)
{
	if (!dataset_location)
		return;
	g_datalist_clear(dtk_dataset_location(dataset_location));
}

gpointer g_dataset_id_get_data(gconstpointer dataset_location, GQuark key_id)
{
	return g_datalist_id_get_data(dtk_dataset_location(dataset_location), key_id);
}

void g_dataset_id_set_data_full(gconstpointer dataset_location, GQuark key_id, gpointer data,
				GDestroyNotify destroy_func)
{
	g_datalist_id_set_data_full(dtk_dataset_location(dataset_location), key_id, data,
				    destroy_func);
}

gpointer g_dataset_id_remove_no_notify(gconstpointer dataset_location, GQuark key_id)
{
	return g_datalist_id_remove_no_notify(dtk_dataset_location(dataset_location), key_id);
}

void g_dataset_foreach(gconstpointer dataset_location, GDataForeachFunc func, gpointer user_data)
{
	g_datalist_foreach(dtk_dataset_location(dataset_location), func, user_data);
}

/* ------------------------------------------------------------------ */
/* Collections                                                         */
/* ------------------------------------------------------------------ */

static GSList *dtk_slist_merge(GSList *a, GSList *b, GCompareDataFunc cmp, gpointer user_data)
{
	GSList head = { NULL, NULL };
	GSList *tail = &head;
	while (a && b) {
		if (cmp(a->data, b->data, user_data) <= 0) {
			tail->next = a;
			a = a->next;
		} else {
			tail->next = b;
			b = b->next;
		}
		tail = tail->next;
	}
	tail->next = a ? a : b;
	return head.next;
}

static GSList *dtk_slist_mergesort(GSList *list, GCompareDataFunc cmp, gpointer user_data)
{
	if (!list || !list->next)
		return list;
	GSList *slow = list, *fast = list->next;
	while (fast && fast->next) {
		slow = slow->next;
		fast = fast->next->next;
	}
	GSList *right = slow->next;
	slow->next = NULL;
	return dtk_slist_merge(dtk_slist_mergesort(list, cmp, user_data),
			       dtk_slist_mergesort(right, cmp, user_data), cmp, user_data);
}

GSList *g_slist_sort_with_data(GSList *list, GCompareDataFunc compare_func, gpointer user_data)
{
	if (!list || !list->next || !compare_func)
		return list;
	return dtk_slist_mergesort(list, compare_func, user_data);
}

gboolean g_ptr_array_find_with_equal_func(GPtrArray *haystack, gconstpointer needle,
					  GEqualFunc equal_func, guint *index_)
{
	if (!haystack || !equal_func)
		return FALSE;
	for (guint i = 0; i < haystack->len; i++) {
		if (equal_func(haystack->pdata[i], needle)) {
			if (index_)
				*index_ = i;
			return TRUE;
		}
	}
	return FALSE;
}

gboolean g_hash_table_add(GHashTable *hash_table, gpointer key)
{
	if (!hash_table)
		return FALSE;
	return g_hash_table_insert(hash_table, key, key);
}

gboolean g_hash_table_steal_extended(GHashTable *hash_table, gconstpointer lookup_key,
				     gpointer *stolen_key, gpointer *stolen_value)
{
	gpointer orig_key = NULL, value = NULL;
	if (!g_hash_table_lookup_extended(hash_table, lookup_key, &orig_key, &value))
		return FALSE;
	if (!g_hash_table_steal(hash_table, lookup_key))
		return FALSE;
	if (stolen_key)
		*stolen_key = orig_key;
	if (stolen_value)
		*stolen_value = value;
	return TRUE;
}

GBytes *g_string_free_to_bytes(GString *string)
{
	if (!string)
		return NULL;
	gsize len = string->len;
	gchar *segment = g_string_free(string, FALSE);
	if (!segment)
		return g_bytes_new(NULL, 0);
	return g_bytes_new_take(segment, len);
}

GBytes *g_byte_array_free_to_bytes(GByteArray *array)
{
	if (!array)
		return NULL;
	guint len = array->len;
	guint8 *segment = g_byte_array_free(array, FALSE);
	if (!segment)
		return g_bytes_new(NULL, 0);
	return g_bytes_new_take(segment, len);
}

GByteArray *g_bytes_unref_to_array(GBytes *bytes)
{
	if (!bytes)
		return NULL;
	gsize size = 0;
	const guint8 *data = g_bytes_get_data(bytes, &size);
	if (size > G_MAXUINT) {
		g_bytes_unref(bytes);
		return NULL;
	}
	GByteArray *array = g_byte_array_sized_new((guint)size);
	if (size > 0 && data)
		g_byte_array_append(array, data, (guint)size);
	g_bytes_unref(bytes);
	return array;
}

void g_queue_init(GQueue *queue)
{
	if (!queue)
		return;
	queue->head = NULL;
	queue->tail = NULL;
	queue->length = 0;
}

GList *g_queue_peek_head_link(GQueue *queue)
{
	return queue ? queue->head : NULL;
}

GList *g_queue_peek_nth_link(GQueue *queue, guint index_)
{
	return queue ? g_list_nth(queue->head, index_) : NULL;
}

void g_queue_delete_link(GQueue *queue, GList *link_)
{
	if (!queue || !link_)
		return;
	if (link_->prev)
		link_->prev->next = link_->next;
	else
		queue->head = link_->next;
	if (link_->next)
		link_->next->prev = link_->prev;
	else
		queue->tail = link_->prev;
	if (queue->length > 0)
		queue->length--;
	link_->next = link_->prev = NULL;
	g_free(link_);
}

GList *g_queue_find_custom(GQueue *queue, gconstpointer data, GCompareFunc func)
{
	if (!queue || !func)
		return NULL;
	return g_list_find_custom(queue->head, data, func);
}

void g_queue_insert_before(GQueue *queue, GList *sibling, gpointer data)
{
	if (!queue || !sibling)
		return;
	if (!sibling->prev) {
		queue->head = g_list_prepend(queue->head, data);
		if (!queue->tail)
			queue->tail = queue->head;
	} else {
		sibling->prev->next = g_list_alloc();
		if (!sibling->prev->next)
			return;
		sibling->prev->next->data = data;
		sibling->prev->next->prev = sibling->prev;
		sibling->prev->next->next = sibling;
		sibling->prev = sibling->prev->next;
	}
	queue->length++;
}

void g_queue_insert_sorted(GQueue *queue, gpointer data, GCompareDataFunc func, gpointer user_data)
{
	if (!queue)
		return;
	if (!func || !queue->head) {
		if (queue->tail)
			g_queue_insert_before(queue, queue->tail->next, data);
		else
			g_queue_push_head(queue, data);
		return;
	}
	GList *link = queue->head;
	while (link && func(link->data, data, user_data) <= 0)
		link = link->next;
	if (!link)
		g_queue_push_tail(queue, data);
	else
		g_queue_insert_before(queue, link, data);
}

gboolean g_queue_remove(GQueue *queue, gconstpointer data)
{
	if (!queue)
		return FALSE;
	GList *link = g_list_find(queue->head, data);
	if (!link)
		return FALSE;
	g_queue_delete_link(queue, link);
	return TRUE;
}

static GList *dtk_list_insort(GList *sorted, GList *node, GCompareDataFunc cmp, gpointer user_data)
{
	node->next = node->prev = NULL;
	if (!sorted || cmp(node->data, sorted->data, user_data) < 0) {
		node->next = sorted;
		if (sorted)
			sorted->prev = node;
		return node;
	}
	GList *cur = sorted;
	while (cur->next && cmp(node->data, cur->next->data, user_data) >= 0)
		cur = cur->next;
	node->next = cur->next;
	if (cur->next)
		cur->next->prev = node;
	cur->next = node;
	node->prev = cur;
	return sorted;
}

void g_queue_sort(GQueue *queue, GCompareDataFunc compare_func, gpointer user_data)
{
	if (!queue || !compare_func)
		return;
	GList *sorted = NULL;
	GList *cur = queue->head;
	queue->head = queue->tail = NULL;
	queue->length = 0;
	while (cur) {
		GList *next = cur->next;
		sorted = dtk_list_insort(sorted, cur, compare_func, user_data);
		cur = next;
	}
	queue->head = sorted;
	GList *tail = sorted;
	guint len = 0;
	while (tail) {
		len++;
		if (!tail->next)
			break;
		tail = tail->next;
	}
	queue->tail = tail;
	queue->length = len;
}

/* ------------------------------------------------------------------ */
/* Strings / UTF-8 / locale                                            */
/* ------------------------------------------------------------------ */

gint g_snprintf(gchar *string, gulong n, const gchar *format, ...)
{
	va_list args;
	va_start(args, format);
	int ret = vsnprintf(string, n, format, args);
	va_end(args);
	return ret;
}

gint g_vsnprintf(gchar *string, gulong n, const gchar *format, va_list args)
{
	return vsnprintf(string, n, format, args);
}

gint g_printf(const gchar *format, ...)
{
	va_list args;
	va_start(args, format);
	int ret = vprintf(format, args);
	va_end(args);
	return ret;
}

gint g_fprintf(FILE *file, const gchar *format, ...)
{
	va_list args;
	va_start(args, format);
	int ret = vfprintf(file, format, args);
	va_end(args);
	return ret;
}

gint g_sprintf(gchar *string, const gchar *format, ...)
{
	va_list args;
	va_start(args, format);
	int ret = vsprintf(string, format, args);
	va_end(args);
	return ret;
}

gchar *g_strrstr(const gchar *haystack, const gchar *needle)
{
	if (!haystack || !needle)
		return NULL;
	if (!*needle)
		return (gchar *)haystack + strlen(haystack);
	gsize hlen = strlen(haystack), nlen = strlen(needle);
	if (nlen > hlen)
		return NULL;
	for (gsize i = hlen - nlen + 1; i > 0; i--) {
		if (memcmp(haystack + i - 1, needle, nlen) == 0)
			return (gchar *)haystack + i - 1;
	}
	return NULL;
}

gchar *g_strdelimit(gchar *string, const gchar *delimiters, gchar new_delimiter)
{
	if (!string)
		return NULL;
	if (!delimiters)
		delimiters = " \t\n\r\f\v";
	for (gchar *p = string; *p; p++) {
		if (strchr(delimiters, *p))
			*p = new_delimiter;
	}
	return string;
}

gchar *g_utf8_strup(const gchar *str, gssize len)
{
	if (!str)
		return NULL;
	if (len < 0)
		len = (gssize)strlen(str);
	gchar *res = g_strndup(str, (gsize)len);
	for (gchar *p = res; *p; p++) {
		if ((guchar)*p < 0x80)
			*p = (gchar)g_ascii_toupper((guchar)*p);
	}
	return res;
}

gchar *g_utf8_strdown(const gchar *str, gssize len)
{
	if (!str)
		return NULL;
	if (len < 0)
		len = (gssize)strlen(str);
	gchar *res = g_strndup(str, (gsize)len);
	for (gchar *p = res; *p; p++) {
		if ((guchar)*p < 0x80)
			*p = (gchar)g_ascii_tolower((guchar)*p);
	}
	return res;
}

static gboolean dtk_utf8_sequence_valid(const guchar *p, gsize remain, gsize *width)
{
	if (remain == 0)
		return FALSE;
	guint8 c = p[0];
	if (c < 0x80) { *width = 1; return TRUE; }
	gsize n;
	guint32 cp;
	if ((c & 0xe0) == 0xc0) { n = 2; cp = c & 0x1f; }
	else if ((c & 0xf0) == 0xe0) { n = 3; cp = c & 0x0f; }
	else if ((c & 0xf8) == 0xf0) { n = 4; cp = c & 0x07; }
	else return FALSE;
	if (n > remain)
		return FALSE;
	for (gsize i = 1; i < n; i++) {
		if ((p[i] & 0xc0) != 0x80)
			return FALSE;
		cp = (cp << 6) | (p[i] & 0x3f);
	}
	if ((n == 2 && cp < 0x80) || (n == 3 && cp < 0x800) || (n == 4 && cp < 0x10000) ||
	    cp > 0x10ffff || (cp >= 0xd800 && cp <= 0xdfff))
		return FALSE;
	*width = n;
	return TRUE;
}

gchar *g_utf8_make_valid(const gchar *str, gssize len)
{
	if (!str)
		return g_strdup("");
	if (len < 0)
		len = (gssize)strlen(str);
	GString *out = g_string_sized_new((gsize)len + 16);
	const guchar *p = (const guchar *)str;
	gsize remain = (gsize)len;
	while (remain > 0) {
		gsize width = 0;
		if (dtk_utf8_sequence_valid(p, remain, &width)) {
			g_string_append_len(out, (const gchar *)p, (gssize)width);
			p += width;
			remain -= width;
		} else {
			g_string_append(out, "\xef\xbf\xbd");
			p++;
			remain--;
		}
	}
	return g_string_free(out, FALSE);
}

static pthread_once_t dtk_lang_once = PTHREAD_ONCE_INIT;
static gchar *dtk_lang_storage[16];
static const gchar *dtk_lang_names[16];

static void dtk_lang_init(void)
{
	guint n = 0;
	const char *vars[] = { "LC_ALL", "LC_MESSAGES", "LANG" };
	dtk_lang_names[n++] = "C";
	for (gsize i = 0; i < G_N_ELEMENTS(vars) && n < 15; i++) {
		const char *val = getenv(vars[i]);
		if (!val || !*val)
			continue;
		gchar *copy = g_strdup(val);
		gchar *dot = strchr(copy, '.');
		gchar *base = dot ? g_strndup(copy, (gsize)(dot - copy)) : copy;
		gchar *at = strchr(base, '@');
		gboolean mod = FALSE;
		if (at) {
			*at = '\0';
			mod = TRUE;
		}
		gchar *s = g_strdup(base);
		gchar *u = strchr(s, '_');
		if (u) *u = '-';
		(void)u;
		if (!strcmp(s, "C") || !strcmp(s, "POSIX"))
			g_free(s);
		else {
			dtk_lang_names[n] = dtk_lang_storage[n] = s;
			n++;
		}
		if (mod && n < 15) {
			dtk_lang_names[n] = dtk_lang_storage[n] = g_strdup(base); n++;
		}
		if (dot) g_free(base); else if (base != copy) g_free(base);
		g_free(copy);
	}
	dtk_lang_names[n] = NULL;
}

const gchar *const *g_get_language_names(void)
{
	pthread_once(&dtk_lang_once, dtk_lang_init);
	return dtk_lang_names;
}

static gint dtk_rand_state = 0;

guint32 g_random_int(void)
{
	static const guint32 fallback = 0x9e3779b9u;
	gint old = __atomic_load_n(&dtk_rand_state, __ATOMIC_RELAXED);
	if (old == 0) {
		guint32 seed = (guint32)time(NULL) ^ ((guint32)getpid() << 16) ^ (guint32)(guintptr)&old;
		if (seed == 0)
			seed = fallback;
		__atomic_compare_exchange_n(&dtk_rand_state, &old, (gint)seed, FALSE,
					    __ATOMIC_RELAXED, __ATOMIC_RELAXED);
		old = __atomic_load_n(&dtk_rand_state, __ATOMIC_RELAXED);
		if (old == 0)
			old = (gint)fallback;
	}
	for (;;) {
		guint32 x = (guint32)old;
		x ^= x << 13;
		x ^= x >> 17;
		x ^= x << 5;
		if (__atomic_compare_exchange_n(&dtk_rand_state, &old, (gint)x, FALSE,
						__ATOMIC_RELAXED, __ATOMIC_RELAXED))
			return x;
	}
}

gdouble g_random_double(void)
{
	return (gdouble)g_random_int() / 4294967296.0;
}

gboolean g_random_boolean(void)
{
	return (g_random_int() & 1) != 0;
}

guint32 g_random_int_range(gint32 begin, gint32 end)
{
	if (end <= begin)
		return (guint32)begin;
	guint32 span = (guint32)((gint64)end - (gint64)begin);
	return (guint32)begin + g_random_int() % span;
}

const gchar *g_dgettext(const gchar *domain, const gchar *msgid)
{
	if (!msgid)
		return "";
	if (!domain)
		return gettext(msgid);
	const gchar *res = dgettext(domain, msgid);
	return res ? res : msgid;
}

const gchar *g_dpgettext2(const gchar *domain, const gchar *context, const gchar *msgid)
{
	if (!msgid)
		return "";
	if (!context || !*context)
		return g_dgettext(domain, msgid);
	/* GNU gettext catalogs store context strings as "context\004msgid". */
	gchar *key = g_strdup_printf("%s\004%s", context, msgid);
	const gchar *res = dgettext(domain, key);
	if (res && strcmp(res, key) != 0) {
		g_free(key);
		return res;
	}
	g_free(key);
	return g_dgettext(domain, msgid);
}

const gchar *g_dpgettext(const gchar *domain, const gchar *msgctxtid, gsize msgctxtid_len)
{
	if (!msgctxtid)
		return "";
	const gchar *sep = memchr(msgctxtid, '\004', msgctxtid_len);
	if (!sep)
		return g_dgettext(domain, msgctxtid);
	gsize clen = (gsize)(sep - msgctxtid);
	gchar *ctx = g_strndup(msgctxtid, clen);
	const gchar *res = g_dpgettext2(domain, ctx, sep + 1);
	g_free(ctx);
	return res;
}

/* ------------------------------------------------------------------ */
/* GTimeZone (UTC/fixed offset subset)                                 */
/* ------------------------------------------------------------------ */

struct _GTimeZone {
	guint magic;
	gint32 offset;
	gint ref_count;
	gchar *identifier;
};

#define DTK_TZ_MAGIC 0x545a6f6eu

static GTimeZone *dtk_tz_alloc_id(gint32 offset, const gchar *identifier)
{
	GTimeZone *tz = g_new0(GTimeZone, 1);
	tz->magic = DTK_TZ_MAGIC;
	tz->offset = offset;
	tz->ref_count = 1;
	tz->identifier = g_strdup(identifier ? identifier : "UTC");
	return tz;
}

GTimeZone *g_time_zone_new_utc(void) { return dtk_tz_alloc_id(0, "UTC"); }
GTimeZone *g_time_zone_new_local(void) { return dtk_tz_alloc_id(0, "local"); }
GTimeZone *g_time_zone_new_offset(gint32 seconds)
{
	gchar buf[64];
	gint sign = seconds < 0 ? -1 : 1;
	gint abs_s = seconds < 0 ? -seconds : seconds;
	g_snprintf(buf, sizeof buf, "UTC%c%02d:%02d", sign < 0 ? '-' : '+',
		   abs_s / 3600, (abs_s % 3600) / 60);
	return dtk_tz_alloc_id(seconds, buf);
}

GTimeZone *g_time_zone_new_identifier(const gchar *identifier)
{
	if (!identifier)
		return dtk_tz_alloc_id(0, "local");
	if (!*identifier)
		return NULL;
	if (!strcmp(identifier, "UTC") || !strcmp(identifier, "UTC+0") ||
	    !strcmp(identifier, "Z") || !strcmp(identifier, "GMT"))
		return dtk_tz_alloc_id(0, identifier);
	if (identifier[0] == '+' || identifier[0] == '-') {
		gint sign = identifier[0] == '-' ? -1 : 1;
		gint h = 0, m = 0;
		if (sscanf(identifier + 1, "%d:%d", &h, &m) >= 1)
			return dtk_tz_alloc_id(sign * (h * 3600 + m * 60), identifier);
	}
	/* DTK has no full tzdata model; accept the identifier with UTC offset 0. */
	return dtk_tz_alloc_id(0, identifier);
}

GTimeZone *g_time_zone_new(const gchar *identifier)
{
	GTimeZone *tz = g_time_zone_new_identifier(identifier);
	return tz ? tz : dtk_tz_alloc_id(0, "UTC");
}

const gchar *g_time_zone_get_identifier(GTimeZone *tz)
{
	if (!tz || tz->magic != DTK_TZ_MAGIC)
		return NULL;
	return tz->identifier ? tz->identifier : "UTC";
}

GTimeZone *g_time_zone_ref(GTimeZone *tz)
{
	if (!tz || tz->magic != DTK_TZ_MAGIC)
		return tz;
	__atomic_add_fetch(&tz->ref_count, 1, __ATOMIC_RELAXED);
	return tz;
}

void g_time_zone_unref(GTimeZone *tz)
{
	if (!tz || tz->magic != DTK_TZ_MAGIC)
		return;
	if (__atomic_sub_fetch(&tz->ref_count, 1, __ATOMIC_RELAXED) == 0) {
		tz->magic = 0;
		g_free(tz->identifier);
		g_free(tz);
	}
}

gint32 g_time_zone_get_offset(GTimeZone *tz, gint interval)
{
	(void)interval;
	if (!tz || tz->magic != DTK_TZ_MAGIC)
		return 0;
	return tz->offset;
}

GDateTime *g_date_time_new(GTimeZone *tz, gint year, gint month, gint day,
			   gint hour, gint minute, gdouble seconds)
{
	if (!tz || tz->magic != DTK_TZ_MAGIC || tz->offset == 0)
		return g_date_time_new_utc(year, month, day, hour, minute, seconds);
	return g_date_time_new_local(year, month, day, hour, minute, seconds);
}

/* ------------------------------------------------------------------ */
/* GModule                                                             */
/* ------------------------------------------------------------------ */

struct _GModule {
	gpointer handle;
	gchar *name;
	gboolean resident;
};

G_DEFINE_QUARK(g-module-error-quark, g_module_error)

static gchar *dtk_module_error;

static void dtk_module_set_error(const gchar *msg)
{
	g_free(dtk_module_error);
	dtk_module_error = g_strdup(msg ? msg : "unknown module error");
}

gboolean g_module_supported(void)
{
	return TRUE;
}

GModule *g_module_open(const gchar *file_name, GModuleFlags flags)
{
	int mode = RTLD_NOW;
	if (flags & G_MODULE_BIND_LAZY)
		mode = RTLD_LAZY;
	if (flags & G_MODULE_BIND_LOCAL)
		mode |= RTLD_LOCAL;
	else
		mode |= RTLD_GLOBAL;
	dlerror();
	void *handle = dlopen(file_name, mode);
	if (!handle) {
		dtk_module_set_error(dlerror());
		return NULL;
	}
	GModule *module = g_new0(GModule, 1);
	module->handle = handle;
	module->name = file_name ? g_strdup(file_name) : g_strdup("");
	return module;
}

GModule *g_module_open_full(const gchar *file_name, GModuleFlags flags, GError **error)
{
	GModule *module = g_module_open(file_name, flags);
	if (!module && error && !*error)
		g_set_error_literal(error, G_MODULE_ERROR, G_MODULE_ERROR_FAILED,
				    dtk_module_error ? dtk_module_error : "failed to open module");
	return module;
}

gboolean g_module_close(GModule *module)
{
	if (!module)
		return FALSE;
	if (!module->resident && module->handle) {
		if (dlclose(module->handle) != 0) {
			dtk_module_set_error(dlerror());
			return FALSE;
		}
	}
	g_free(module->name);
	g_free(module);
	return TRUE;
}

void g_module_make_resident(GModule *module)
{
	if (module)
		module->resident = TRUE;
}

const gchar *g_module_error(void)
{
	return dtk_module_error;
}

gboolean g_module_symbol(GModule *module, const gchar *symbol_name, gpointer *symbol)
{
	if (!symbol_name || !symbol)
		return FALSE;
	dlerror();
	void *sym = dlsym(module ? module->handle : RTLD_DEFAULT, symbol_name);
	if (!sym) {
		dtk_module_set_error(dlerror());
		return FALSE;
	}
	*symbol = sym;
	return TRUE;
}

const gchar *g_module_name(GModule *module)
{
	return module ? module->name : NULL;
}

gchar *g_module_build_path(const gchar *directory, const gchar *module_name)
{
	if (!module_name)
		return NULL;
	gchar *base = g_strdup_printf("lib%s.so", module_name);
	gchar *res = directory && *directory ? g_build_filename(directory, base, NULL) : g_strdup(base);
	g_free(base);
	return res;
}

gboolean g_once_init_enter_compat(volatile void *location)
{
	return (g_once_init_enter)((volatile gsize *)location);
}

void g_once_init_leave_compat(volatile void *location, gsize result)
{
	(g_once_init_leave)((volatile gsize *)location, result);
}

struct _GMappedFile {
	gint ref_count;
	gint fd;
	gsize length;
	gchar *contents;
	gboolean writable;
};

static GMappedFile *dtk_mapped_file_from_fd(gint fd, gboolean writable, gboolean close_fd,
					    GError **error)
{
	struct stat st;
	if (fstat(fd, &st) != 0) {
		if (error && !*error)
			g_set_error_literal(error, G_FILE_ERROR, g_file_error_from_errno(errno),
					    g_strerror(errno));
		if (close_fd) close(fd);
		return NULL;
	}
	if (!S_ISREG(st.st_mode) || st.st_size < 0) {
		if (error && !*error)
			g_set_error_literal(error, G_FILE_ERROR, G_FILE_ERROR_INVAL,
					    "File is not a regular file");
		if (close_fd) close(fd);
		return NULL;
	}
	gsize len = (gsize)st.st_size;
	if (len == 0) {
		GMappedFile *mf = g_new0(GMappedFile, 1);
		mf->ref_count = 1;
		mf->fd = close_fd ? -1 : fd;
		mf->length = 0;
		mf->contents = NULL;
		mf->writable = writable;
		if (close_fd) close(fd);
		return mf;
	}
	int prot = PROT_READ | (writable ? PROT_WRITE : 0);
	void *map = mmap(NULL, len, prot, MAP_SHARED, fd, 0);
	if (map == MAP_FAILED) {
		if (error && !*error)
			g_set_error_literal(error, G_FILE_ERROR, g_file_error_from_errno(errno),
					    g_strerror(errno));
		if (close_fd) close(fd);
		return NULL;
	}
	GMappedFile *mf = g_new0(GMappedFile, 1);
	mf->ref_count = 1;
	mf->fd = close_fd ? -1 : fd;
	mf->length = len;
	mf->contents = map;
	mf->writable = writable;
	if (close_fd) close(fd);
	return mf;
}

GMappedFile *g_mapped_file_new(const gchar *filename, gboolean writable, GError **error)
{
	if (!filename) {
		if (error && !*error)
			g_set_error_literal(error, G_FILE_ERROR, G_FILE_ERROR_INVAL, "filename is NULL");
		return NULL;
	}
	int flags = writable ? O_RDWR : O_RDONLY;
	int fd = open(filename, flags | O_CLOEXEC);
	if (fd < 0) {
		if (error && !*error)
			g_set_error_literal(error, G_FILE_ERROR, g_file_error_from_errno(errno),
					    g_strerror(errno));
		return NULL;
	}
	return dtk_mapped_file_from_fd(fd, writable, TRUE, error);
}

GMappedFile *g_mapped_file_new_from_fd(gint fd, gboolean writable, GError **error)
{
	if (fd < 0) {
		if (error && !*error)
			g_set_error_literal(error, G_FILE_ERROR, G_FILE_ERROR_INVAL, "invalid fd");
		return NULL;
	}
	return dtk_mapped_file_from_fd(fd, writable, FALSE, error);
}

gsize g_mapped_file_get_length(GMappedFile *file)
{
	return file ? file->length : 0;
}
gchar *g_mapped_file_get_contents(GMappedFile *file)
{
	return file ? file->contents : NULL;
}
GBytes *g_mapped_file_get_bytes(GMappedFile *file)
{
	if (!file)
		return NULL;
	return g_bytes_new_with_free_func(file->contents, file->length,
					   (GDestroyNotify)g_mapped_file_unref, g_mapped_file_ref(file));
}
GMappedFile *g_mapped_file_ref(GMappedFile *file)
{
	if (!file)
		return NULL;
	__atomic_add_fetch(&file->ref_count, 1, __ATOMIC_RELAXED);
	return file;
}
void g_mapped_file_unref(GMappedFile *file)
{
	if (!file)
		return;
	if (__atomic_sub_fetch(&file->ref_count, 1, __ATOMIC_RELAXED) != 0)
		return;
	if (file->contents && file->length > 0)
		munmap(file->contents, file->length);
	if (file->fd >= 0)
		close(file->fd);
	g_free(file);
}
void g_mapped_file_free(GMappedFile *file)
{
	g_mapped_file_unref(file);
}



/* Minimal GDate implementation */
GDate *g_date_new(void)
{
	GDate *d = g_new0(GDate, 1);
	return d;
}

GDate *g_date_new_dmy(GDateDay day, GDateMonth month, GDateYear year)
{
	GDate *d = g_date_new();
	d->dmy = 1;
	d->day = day;
	d->month = month;
	d->year = year;
	return d;
}

void g_date_free(GDate *date)
{
	g_free(date);
}

void g_date_clear(GDate *date, guint n_dates)
{
	if (date)
		memset(date, 0, sizeof(GDate) * n_dates);
}

gboolean g_date_valid(const GDate *date)
{
	if (!date || !date->dmy)
		return FALSE;
	return date->month >= 1 && date->month <= 12 && date->day >= 1 && date->day <= 31 &&
	       date->year >= 1;
}

void g_date_set_parse(GDate *date, const gchar *str)
{
	if (!date)
		return;
	memset(date, 0, sizeof(*date));
	if (!str)
		return;
	gint y = 0, m = 0, d = 0;
	if (sscanf(str, "%d-%d-%d", &y, &m, &d) == 3 ||
	    sscanf(str, "%d/%d/%d", &y, &m, &d) == 3) {
		date->dmy = 1;
		date->year = (guint16)y;
		date->month = (guint)m;
		date->day = (guint)d;
		return;
	}
	struct tm tm;
	memset(&tm, 0, sizeof tm);
	if (strptime(str, "%a %b %d %H:%M:%S %Y", &tm) ||
	    strptime(str, "%Y-%m-%d %H:%M:%S", &tm) ||
	    strptime(str, "%c", &tm)) {
		date->dmy = 1;
		date->year = (guint16)(tm.tm_year + 1900);
		date->month = (guint)(tm.tm_mon + 1);
		date->day = (guint)tm.tm_mday;
	}
}

void g_date_to_struct_tm(const GDate *date, struct tm *tm)
{
	if (!tm)
		return;
	memset(tm, 0, sizeof(*tm));
	if (!date || !date->dmy)
		return;
	tm->tm_year = (gint)date->year - 1900;
	tm->tm_mon = (gint)date->month - 1;
	tm->tm_mday = (gint)date->day;
	tm->tm_isdst = -1;
}

GDateYear g_date_get_year(const GDate *date) { return date && date->dmy ? date->year : 0; }
GDateMonth g_date_get_month(const GDate *date) { return date && date->dmy ? (GDateMonth)date->month : G_DATE_BAD_MONTH; }
GDateDay g_date_get_day(const GDate *date) { return date && date->dmy ? (GDateDay)date->day : 0; }

/* ------------------------------------------------------------------ */
/* Missing GQueue helpers                                              */
/* ------------------------------------------------------------------ */

void g_queue_clear_full(GQueue *queue, GDestroyNotify free_func)
{
	if (!queue)
		return;
	if (free_func) {
		for (GList *l = queue->head; l; l = l->next)
			free_func(l->data);
	}
	g_queue_clear(queue);
}

GList *g_queue_find_link(GQueue *queue, gconstpointer data)
{
	if (!queue)
		return NULL;
	return g_list_find(queue->head, data);
}

gint g_queue_link_index(GQueue *queue, GList *link_)
{
	if (!queue || !link_)
		return -1;
	gint idx = 0;
	for (GList *l = queue->head; l; l = l->next, idx++)
		if (l == link_)
			return idx;
	return -1;
}

void g_queue_insert_after(GQueue *queue, GList *sibling, gpointer data)
{
	if (!queue || !sibling)
		return;
	if (!sibling->next) {
		g_queue_push_tail(queue, data);
		return;
	}
	GList *node = g_list_alloc();
	node->data = data;
	node->prev = sibling;
	node->next = sibling->next;
	sibling->next->prev = node;
	sibling->next = node;
	queue->length++;
}

/* ------------------------------------------------------------------ */
/* Bit manipulation helpers                                            */
/* ------------------------------------------------------------------ */

gint g_bit_nth_lsf(gulong mask, gint nth_bit)
{
	if (nth_bit < -1)
		nth_bit = -1;
	if (nth_bit >= (gint)(sizeof(gulong) * 8))
		return -1;
	if (nth_bit >= 0)
		mask &= ~(((gulong)1 << (nth_bit + 1)) - 1);
	if (!mask)
		return -1;
	return __builtin_ctzl(mask);
}

gint g_bit_nth_msf(gulong mask, gint nth_bit)
{
	if (nth_bit < 0)
		nth_bit = (gint)(sizeof(gulong) * 8);
	if (nth_bit > (gint)(sizeof(gulong) * 8))
		nth_bit = (gint)(sizeof(gulong) * 8);
	if (nth_bit < (gint)(sizeof(gulong) * 8))
		mask &= (((gulong)1 << nth_bit) - 1);
	if (!mask)
		return -1;
	return (sizeof(gulong) * 8 - 1) - __builtin_clzl(mask);
}

guint g_bit_storage(gulong number)
{
	if (!number)
		return 0;
	return (guint)(sizeof(gulong) * 8 - __builtin_clzl(number));
}

/* ------------------------------------------------------------------ */
/* GRand (Mersenne Twister MT19937)                                    */
/* ------------------------------------------------------------------ */

#define DTK_MT_N 624
#define DTK_MT_M 397
#define DTK_MT_MATRIX_A 0x9908b0dfu
#define DTK_MT_UPPER_MASK 0x80000000u
#define DTK_MT_LOWER_MASK 0x7fffffffu

struct _GRand {
	guint32 state[DTK_MT_N];
	guint index;
};

static void dtk_mt_seed(GRand *r, const guint32 *seed, guint seed_len)
{
	guint32 s = 5489u;
	if (seed_len > 1) {
		for (guint i = 0; i < seed_len; i++)
			r->state[i % DTK_MT_N] = seed[i];
		for (guint i = seed_len; i < DTK_MT_N; i++) {
			guint32 prev = r->state[i - 1];
			r->state[i] = (1812433253u * (prev ^ (prev >> 30)) + i);
		}
		r->index = DTK_MT_N;
		return;
	}
	if (seed_len == 1)
		s = seed[0];
	r->state[0] = s;
	for (guint i = 1; i < DTK_MT_N; i++)
		r->state[i] = 1812433253u * (r->state[i - 1] ^ (r->state[i - 1] >> 30)) + i;
	r->index = DTK_MT_N;
}

static void dtk_mt_twist(GRand *r)
{
	for (guint i = 0; i < DTK_MT_N; i++) {
		guint32 y = (r->state[i] & DTK_MT_UPPER_MASK) |
			    (r->state[(i + 1) % DTK_MT_N] & DTK_MT_LOWER_MASK);
		guint32 mag = (y & 1u) ? DTK_MT_MATRIX_A : 0u;
		r->state[i] = r->state[(i + DTK_MT_M) % DTK_MT_N] ^ (y >> 1) ^ mag;
	}
	r->index = 0;
}

static guint32 dtk_mt_next(GRand *r)
{
	if (r->index >= DTK_MT_N)
		dtk_mt_twist(r);
	guint32 y = r->state[r->index++];
	y ^= (y >> 11);
	y ^= (y << 7) & 0x9d2c5680u;
	y ^= (y << 15) & 0xefc60000u;
	y ^= (y >> 18);
	return y;
}

GRand *g_rand_new_with_seed_array(const guint32 *seed, guint seed_length)
{
	if (!seed || seed_length == 0)
		return g_rand_new_with_seed(0);
	int n = seed_length > 4 ? 4 : (int)seed_length;
	guint32 buf[4] = { 0, 0, 0, 0 };
	for (int i = 0; i < n; i++)
		buf[i] = seed[i];
	GRand *r = g_malloc0(sizeof(*r));
	dtk_mt_seed(r, buf, (guint)n);
	return r;
}

GRand *g_rand_new_with_seed(guint32 seed)
{
	GRand *r = g_malloc0(sizeof(*r));
	dtk_mt_seed(r, &seed, 1);
	return r;
}

GRand *g_rand_new(void)
{
	guint32 seed[4];
	seed[0] = (guint32)time(NULL);
	seed[1] = (guint32)getpid();
	seed[2] = g_random_int();
	seed[3] = g_random_int();
	return g_rand_new_with_seed_array(seed, 4);
}

void g_rand_free(GRand *rand_)
{
	g_free(rand_);
}

GRand *g_rand_copy(GRand *rand_)
{
	if (!rand_)
		return NULL;
	GRand *copy = g_malloc(sizeof(*copy));
	memcpy(copy, rand_, sizeof(*copy));
	return copy;
}

void g_rand_set_seed(GRand *rand_, guint32 seed)
{
	if (rand_)
		dtk_mt_seed(rand_, &seed, 1);
}

void g_rand_set_seed_array(GRand *rand_, const guint32 *seed, guint seed_length)
{
	if (!rand_)
		return;
	dtk_mt_seed(rand_, seed, seed_length);
}

guint32 g_rand_int(GRand *rand_)
{
	if (!rand_)
		return 0;
	return dtk_mt_next(rand_);
}

gint32 g_rand_int_range(GRand *rand_, gint32 begin, gint32 end)
{
	if (end <= begin)
		return begin;
	guint64 span = (guint64)((gint64)end - (gint64)begin);
	guint64 val = ((guint64)g_rand_int(rand_) << 32) | g_rand_int(rand_);
	return (gint32)((gint64)begin + (gint64)(val % span));
}

gdouble g_rand_double(GRand *rand_)
{
	guint64 a = g_rand_int(rand_) >> 5;
	guint64 b = g_rand_int(rand_) >> 6;
	return (gdouble)(a * 67108864.0 + b) / 9007199254740992.0;
}

gdouble g_rand_double_range(GRand *rand_, gdouble begin, gdouble end)
{
	return begin + (end - begin) * g_rand_double(rand_);
}

void g_random_set_seed(guint32 seed)
{
	if (seed == 0)
		seed = 1;
	__atomic_store_n(&dtk_rand_state, (gint)seed, __ATOMIC_RELAXED);
}

gdouble g_random_double_range(gdouble begin, gdouble end)
{
	return begin + (end - begin) * g_random_double();
}

/* g_qsort_with_data using a portable insertion/merge sort wrapper. */
void g_qsort_with_data(gconstpointer pbase, gint total_elems, gsize size,
		       GCompareDataFunc compare_func, gpointer user_data)
{
	if (!pbase || total_elems <= 1 || !compare_func || size == 0)
		return;
	/* Simple stable merge sort with temporary buffer. */
	guint8 *base = (guint8 *)pbase;
	guint8 *tmp = g_malloc((gsize)total_elems * size);
	guint8 *src = base, *dst = tmp;
	gint width = 1;
	while (width < total_elems) {
		for (gint i = 0; i < total_elems; i += 2 * width) {
			gint left = i;
			gint mid = i + width < total_elems ? i + width : total_elems;
			gint right = i + 2 * width < total_elems ? i + 2 * width : total_elems;
			gint a = left, b = mid, out = left;
			while (a < mid && b < right) {
				guint8 *pa = src + (gsize)a * size;
				guint8 *pb = src + (gsize)b * size;
				if (compare_func(pa, pb, user_data) <= 0)
					memcpy(dst + (gsize)out++ * size, pa, size), a++;
				else
					memcpy(dst + (gsize)out++ * size, pb, size), b++;
			}
			while (a < mid)
				memcpy(dst + (gsize)out++ * size, src + (gsize)a++ * size, size);
			while (b < right)
				memcpy(dst + (gsize)out++ * size, src + (gsize)b++ * size, size);
		}
		guint8 *swap = src; src = dst; dst = swap;
		width *= 2;
	}
	if (src != base)
		memcpy(base, src, (gsize)total_elems * size);
	g_free(tmp);
}

/* Aligned allocation helpers (GLib 2.72+). */
gpointer g_aligned_alloc(gsize n_blocks, gsize n_block_bytes, gsize alignment)
{
	if (n_blocks == 0 || n_block_bytes == 0)
		return NULL;
	gsize total;
	if (__builtin_mul_overflow(n_blocks, n_block_bytes, &total))
		return NULL;
	if (alignment < sizeof(void *))
		alignment = sizeof(void *);
	if ((alignment & (alignment - 1)) != 0)
		return NULL;
	void *mem = NULL;
	if (posix_memalign(&mem, alignment, total) != 0)
		return NULL;
	return mem;
}

gpointer g_aligned_alloc0(gsize n_blocks, gsize n_block_bytes, gsize alignment)
{
	gsize total;
	if (__builtin_mul_overflow(n_blocks, n_block_bytes, &total))
		return NULL;
	gpointer mem = g_aligned_alloc(n_blocks, n_block_bytes, alignment);
	if (mem)
		memset(mem, 0, total);
	return mem;
}

void g_aligned_free(gpointer mem)
{
	free(mem);
}

void g_aligned_free_sized(gpointer mem, gsize alignment, gsize size)
{
	(void)alignment; (void)size;
	free(mem);
}

gchar *g_utf8_offset_to_pointer(const gchar *str, glong offset)
{
	if (!str)
		return NULL;
	const guchar *p = (const guchar *)str;
	if (offset >= 0) {
		while (offset > 0 && *p) {
			p++;
			while ((*p & 0xc0) == 0x80)
				p++;
			offset--;
		}
		return (gchar *)p;
	}
	/* Negative offsets count characters back from the end. */
	const guchar *end = p + strlen(str);
	while (offset < 0 && end > (const guchar *)str) {
		end--;
		while (end > (const guchar *)str && (*end & 0xc0) == 0x80)
			end--;
		offset++;
	}
	return (gchar *)end;
}

gchar *g_utf8_substring(const gchar *str, glong start_pos, glong end_pos)
{
	if (!str)
		return NULL;
	if (end_pos < start_pos)
		end_pos = start_pos;
	const gchar *start = g_utf8_offset_to_pointer(str, start_pos);
	const gchar *end = g_utf8_offset_to_pointer(str, end_pos);
	if (!start || !end || end < start)
		return g_strdup("");
	return g_strndup(start, (gsize)(end - start));
}

gchar *g_utf8_collate_key_for_filename(const gchar *str, gssize len)
{
	if (!str)
		return g_strdup("");
	gsize n = len < 0 ? strlen(str) : (gsize)len;
	return g_strndup(str, n);
}

gchar *g_utf8_strrchr(const gchar *p, gssize len, gunichar c)
{
	if (!p)
		return NULL;
	gsize bytes = len < 0 ? strlen(p) : (gsize)len;
	gsize off = bytes;
	gunichar encoded = g_utf8_get_char(g_utf8_offset_to_pointer("", 0));
	(void)encoded;
	while (off > 0) {
		gsize prev = off - 1;
		while (prev > 0 && (((const guchar *)p)[prev] & 0xc0) == 0x80)
			prev--;
		gunichar ch = g_utf8_get_char((const gchar *)p + prev);
		if (ch == c)
			return (gchar *)p + prev;
		off = prev;
	}
	return NULL;
}

gboolean g_unichar_isgraph(gunichar c)
{
	if (c == ' ')
		return FALSE;
	return g_unichar_isprint(c) && c >= 0x20;
}

gint g_vfprintf(FILE *file, const gchar *format, va_list args)
{
	if (!file)
		return -1;
	return vfprintf(file, format, args);
}
