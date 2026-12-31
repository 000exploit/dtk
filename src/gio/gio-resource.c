/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK GIO — GResource compiled resource bundles.
 *
 * Reads the GVDB hash table format used by glib-compile-resources and
 * supports uncompressed and zlib-compressed entries, directory enumeration,
 * the process-global registry and lazily registered GStaticResource bundles.
 */
#include <gio/gio.h>
#include <string.h>
#include "third_party/libdeflate/libdeflate.h"

typedef struct {
	const guint8 *data;
	gsize size;
} DTKResFile;

typedef struct {
	const DTKResFile *file;
	const guint8 *buckets;
	guint32 n_buckets;
	const guint8 *items;
	guint32 n_items;
} DTKResTable;

typedef struct {
	guint32 size;
	guint32 flags;
	const guint8 *data;
	gsize data_size;
} DTKResEntry;

struct _GResource {
	gint ref_count;
	GBytes *bytes;
	DTKResFile file;
	DTKResTable root;
};

static inline guint16 dtk_res_le16(const guint8 *p)
{
	return (guint16)(p[0] | ((guint16)p[1] << 8));
}

static inline guint32 dtk_res_le32(const guint8 *p)
{
	return (guint32)p[0] | ((guint32)p[1] << 8) |
	       ((guint32)p[2] << 16) | ((guint32)p[3] << 24);
}

static gboolean dtk_res_table_init(DTKResTable *t, const DTKResFile *file,
				   guint32 start, guint32 end)
{
	if (!t || !file || start > end || (gsize)end > file->size ||
	    (start & 3u) || end - start < 8)
		return FALSE;
	const guint8 *hdr = file->data + start;
	gsize size = (gsize)(end - start) - 8;
	guint32 raw_nbloom = dtk_res_le32(hdr);
	guint32 nbloom = raw_nbloom & 0x07ffffffu;
	guint32 nbuckets = dtk_res_le32(hdr + 4);
	if ((gsize)nbloom > size / 4)
		return FALSE;
	const guint8 *bloom = hdr + 8;
	size -= (gsize)nbloom * 4;
	if ((gsize)nbuckets > size / 4)
		return FALSE;
	const guint8 *buckets = bloom + (gsize)nbloom * 4;
	size -= (gsize)nbuckets * 4;
	if (size % 24 != 0)
		return FALSE;
	t->file = file;
	t->buckets = buckets;
	t->n_buckets = nbuckets;
	t->items = buckets + (gsize)nbuckets * 4;
	t->n_items = (guint32)(size / 24);
	return TRUE;
}

static gboolean dtk_res_table_check_name(const DTKResTable *t, const guint8 *item,
					 const gchar *key, gsize keylen, gint depth)
{
	if (depth > 64)
		return FALSE;
	guint32 ks = dtk_res_le32(item + 8);
	guint16 kl = dtk_res_le16(item + 12);
	if ((gsize)ks > t->file->size || (gsize)ks + kl > t->file->size ||
	    kl > keylen)
		return FALSE;
	keylen -= kl;
	if (memcmp(t->file->data + ks, key + keylen, kl) != 0)
		return FALSE;
	guint32 parent = dtk_res_le32(item + 4);
	if (keylen == 0 && parent == 0xffffffffu)
		return TRUE;
	if (parent < t->n_items && kl > 0)
		return dtk_res_table_check_name(t, t->items + (gsize)parent * 24,
						key, keylen, depth + 1);
	return FALSE;
}

static const guint8 *dtk_res_table_lookup(const DTKResTable *t, const gchar *key,
					   gchar type)
{
	if (!t || !key || !t->n_buckets || !t->n_items)
		return NULL;
	guint32 hash = 5381;
	gsize keylen = 0;
	for (; key[keylen]; keylen++)
		hash = hash * 33u + (guint32)(gint8)key[keylen];
	guint32 bucket = hash % t->n_buckets;
	guint32 itemno = dtk_res_le32(t->buckets + (gsize)bucket * 4);
	guint32 lastno;
	if (bucket == t->n_buckets - 1)
		lastno = t->n_items;
	else {
		lastno = dtk_res_le32(t->buckets + (gsize)(bucket + 1) * 4);
		if (lastno > t->n_items)
			lastno = t->n_items;
	}
	for (; itemno < lastno; itemno++) {
		const guint8 *item = t->items + (gsize)itemno * 24;
		if (dtk_res_le32(item) == hash && item[14] == (guint8)type &&
		    dtk_res_table_check_name(t, item, key, keylen, 0))
			return item;
	}
	return NULL;
}

static gboolean dtk_res_table_deref(const DTKResTable *t, const guint8 *item,
				    const guint8 **ptr, gsize *size)
{
	guint32 start = dtk_res_le32(item + 16);
	guint32 end = dtk_res_le32(item + 20);
	if (start > end || (gsize)end > t->file->size || (start & 3u))
		return FALSE;
	if (ptr)
		*ptr = t->file->data + start;
	if (size)
		*size = (gsize)(end - start);
	return TRUE;
}

static gchar **dtk_res_table_list(const DTKResTable *t, const gchar *key)
{
	const guint8 *item = dtk_res_table_lookup(t, key, 'L');
	if (!item)
		return NULL;
	const guint8 *listp = NULL;
	gsize size = 0;
	if (!dtk_res_table_deref(t, item, &listp, &size) || (size % 4) != 0)
		return NULL;
	gsize n = size / 4;
	gchar **out = g_new0(gchar *, n + 1);
	for (gsize i = 0; i < n; i++) {
		guint32 idx = dtk_res_le32(listp + i * 4);
		if (idx < t->n_items) {
			const guint8 *ci = t->items + (gsize)idx * 24;
			guint32 ks = dtk_res_le32(ci + 8);
			guint16 kl = dtk_res_le16(ci + 12);
			if ((gsize)ks + kl <= t->file->size)
				out[i] = g_strndup((const gchar *)t->file->data + ks, kl);
		}
		if (!out[i])
			out[i] = g_strdup("");
	}
	out[n] = NULL;
	return out;
}

static gboolean dtk_res_table_parse_value(const DTKResTable *t, const guint8 *item,
					  DTKResEntry *out)
{
	const guint8 *v = NULL;
	gsize len = 0;
	if (!dtk_res_table_deref(t, item, &v, &len))
		return FALSE;
	/* GVariant serialization of type 'v' wrapping "(uuay)". */
	if (len < 8 + 1 + 6)
		return FALSE;
	if (memcmp(v + len - 6, "(uuay)", 6) != 0)
		return FALSE;
	gsize child_len = len - 7;
	if (child_len < 8 || v[child_len] != 0)
		return FALSE;
	guint32 sz = dtk_res_le32(v);
	guint32 fl = dtk_res_le32(v + 4);
	gsize array_len = child_len - 8;
	const guint8 *arr = v + 8;
	out->size = sz;
	out->flags = fl;
	if (fl & G_RESOURCE_FLAGS_COMPRESSED) {
		out->data = arr;
		out->data_size = array_len;
	} else if (array_len == 0) {
		static const guint8 empty = 0;
		out->data = &empty;
		out->data_size = 0;
	} else {
		/* Uncompressed entries carry a trailing NUL byte. */
		out->data = arr;
		out->data_size = array_len - 1;
	}
	return TRUE;
}

static void dtk_res_set_not_found(GError **error, const gchar *path)
{
	if (error && !*error)
		g_set_error(error, G_RESOURCE_ERROR, G_RESOURCE_ERROR_NOT_FOUND,
			    "The resource at '%s' does not exist", path);
}

static void dtk_res_set_internal(GError **error, const gchar *message)
{
	if (error && !*error)
		g_set_error_literal(error, G_RESOURCE_ERROR, G_RESOURCE_ERROR_INTERNAL,
				    message);
}

static gboolean dtk_resource_lookup_entry(GResource *resource, const gchar *path,
					  DTKResEntry *entry, GError **error)
{
	if (!resource || !path) {
		dtk_res_set_not_found(error, path ? path : "");
		return FALSE;
	}
	gsize path_len = strlen(path);
	gchar *free_path = NULL;
	const gchar *lookup_path = path;
	if (path_len >= 1 && path[path_len - 1] == '/') {
		free_path = g_strdup(path);
		free_path[path_len - 1] = 0;
		lookup_path = free_path;
	}
	const guint8 *item = dtk_res_table_lookup(&resource->root, lookup_path, 'v');
	gboolean res = FALSE;
	if (!item) {
		dtk_res_set_not_found(error, path);
	} else if (!dtk_res_table_parse_value(&resource->root, item, entry)) {
		dtk_res_set_internal(error, "Corrupt resource entry");
	} else {
		res = TRUE;
	}
	g_free(free_path);
	return res;
}

G_DEFINE_QUARK(g-resource-error-quark, g_resource_error)

GType g_resource_get_type(void)
{
	static gsize id = 0;
	if (g_once_init_enter(&id)) {
		GType t = g_boxed_type_register_static("GResource",
						      (GBoxedCopyFunc)g_resource_ref,
						      (GBoxedFreeFunc)g_resource_unref);
		g_once_init_leave(&id, (gsize)t);
	}
	return (GType)id;
}

GResource *g_resource_ref(GResource *resource)
{
	if (!resource)
		return NULL;
	g_atomic_int_inc(&resource->ref_count);
	return resource;
}

void g_resource_unref(GResource *resource)
{
	if (!resource)
		return;
	if (g_atomic_int_dec_and_test(&resource->ref_count)) {
		if (resource->bytes)
			g_bytes_unref(resource->bytes);
		g_free(resource);
	}
}

GResource *g_resource_new_from_data(GBytes *data, GError **error)
{
	if (!data) {
		dtk_res_set_internal(error, "Resource data is empty or corrupt");
		return NULL;
	}
	gsize size = 0;
	const guint8 *ptr = g_bytes_get_data(data, &size);
	if (!ptr || size < 24 || memcmp(ptr, "GVariant", 8) != 0 ||
	    dtk_res_le32(ptr + 8) != 0) {
		dtk_res_set_internal(error, "Invalid resource data");
		return NULL;
	}
	GResource *resource = g_new0(GResource, 1);
	resource->ref_count = 1;
	resource->bytes = g_bytes_ref(data);
	resource->file.data = ptr;
	resource->file.size = size;
	guint32 root_start = dtk_res_le32(ptr + 16);
	guint32 root_end = dtk_res_le32(ptr + 20);
	if (!dtk_res_table_init(&resource->root, &resource->file, root_start, root_end)) {
		resource->bytes = NULL;
		g_bytes_unref(data);
		g_free(resource);
		dtk_res_set_internal(error, "Invalid resource table");
		return NULL;
	}
	return resource;
}

GResource *g_resource_load(const gchar *filename, GError **error)
{
	gchar *contents = NULL;
	gsize size = 0;
	if (!g_file_get_contents(filename, &contents, &size, error))
		return NULL;
	GBytes *bytes = g_bytes_new_take(contents, size);
	GResource *resource = g_resource_new_from_data(bytes, error);
	g_bytes_unref(bytes);
	return resource;
}

static GBytes *dtk_resource_empty_bytes(GResource *resource)
{
	static const guint8 empty = 0;
	return g_bytes_new_with_free_func(&empty, 0, (GDestroyNotify)g_resource_unref,
					  g_resource_ref(resource));
}

static GBytes *dtk_resource_to_bytes(GResource *resource, const gchar *path,
				     const DTKResEntry *entry, GError **error)
{
	if (entry->size == 0)
		return dtk_resource_empty_bytes(resource);
	if (entry->flags & G_RESOURCE_FLAGS_COMPRESSED) {
		if (entry->size > G_MAXUINT || entry->data_size > G_MAXUINT) {
			dtk_res_set_internal(error, "Compressed resource is too large");
			return NULL;
		}
		guint8 *out = g_try_malloc((gsize)entry->size + 1);
		if (!out) {
			dtk_res_set_internal(error, "Out of memory decompressing resource");
			return NULL;
		}
		struct libdeflate_decompressor *d = libdeflate_alloc_decompressor();
		if (!d) {
			g_free(out);
			dtk_res_set_internal(error, "zlib initialization failed");
			return NULL;
		}
		size_t produced = 0;
		enum libdeflate_result rc = libdeflate_zlib_decompress(
			d, entry->data, entry->data_size, out, entry->size,
			&produced);
		libdeflate_free_decompressor(d);
		if (rc != LIBDEFLATE_SUCCESS || produced != entry->size) {
			g_free(out);
			if (error && !*error)
				g_set_error(error, G_RESOURCE_ERROR,
					    G_RESOURCE_ERROR_INTERNAL,
					    "The resource at '%s' failed to decompress",
					    path);
			return NULL;
		}
		out[entry->size] = 0;
		return g_bytes_new_take(out, entry->size);
	}
	return g_bytes_new_with_free_func(entry->data, entry->data_size,
					  (GDestroyNotify)g_resource_unref,
					  g_resource_ref(resource));
}

GBytes *g_resource_lookup_data(GResource *resource, const char *path,
			       GResourceLookupFlags lookup_flags, GError **error)
{
	(void)lookup_flags;
	DTKResEntry entry;
	if (!dtk_resource_lookup_entry(resource, path, &entry, error))
		return NULL;
	return dtk_resource_to_bytes(resource, path, &entry, error);
}

GInputStream *g_resource_open_stream(GResource *resource, const char *path,
				     GResourceLookupFlags lookup_flags, GError **error)
{
	GBytes *bytes = g_resource_lookup_data(resource, path, lookup_flags, error);
	if (!bytes)
		return NULL;
	GInputStream *stream = g_memory_input_stream_new_from_bytes(bytes);
	g_bytes_unref(bytes);
	return stream;
}

gboolean g_resource_get_info(GResource *resource, const char *path,
			     GResourceLookupFlags lookup_flags, gsize *size,
			     guint32 *flags, GError **error)
{
	(void)lookup_flags;
	DTKResEntry entry;
	if (!dtk_resource_lookup_entry(resource, path, &entry, error))
		return FALSE;
	if (size)
		*size = entry.size;
	if (flags)
		*flags = entry.flags;
	return TRUE;
}

gchar **g_resource_enumerate_children(GResource *resource, const char *path,
				      GResourceLookupFlags lookup_flags, GError **error)
{
	(void)lookup_flags;
	if (!resource || !path || *path == 0) {
		dtk_res_set_not_found(error, path ? path : "");
		return NULL;
	}
	gsize path_len = strlen(path);
	gchar *slash_path = NULL;
	const gchar *with_slash = path;
	if (path[path_len - 1] != '/') {
		slash_path = g_strconcat(path, "/", NULL);
		with_slash = slash_path;
	}
	gchar **children = dtk_res_table_list(&resource->root, with_slash);
	g_free(slash_path);
	if (!children) {
		dtk_res_set_not_found(error, path);
		return NULL;
	}
	return children;
}

gboolean g_resource_has_children(GResource *resource, const char *path)
{
	if (!resource || !path || *path == 0)
		return FALSE;
	gsize path_len = strlen(path);
	gchar *slash_path = NULL;
	const gchar *with_slash = path;
	if (path[path_len - 1] != '/') {
		slash_path = g_strconcat(path, "/", NULL);
		with_slash = slash_path;
	}
	const guint8 *item = dtk_res_table_lookup(&resource->root, with_slash, 'L');
	gsize size = 0;
	gboolean has = item && dtk_res_table_deref(&resource->root, item, NULL, &size) &&
		       size >= 4;
	g_free(slash_path);
	return has;
}

/* ------------------------------------------------------------------ */
/* Global resource registry                                            */
/* ------------------------------------------------------------------ */

static GRWLock resources_lock = { 0 };
static GList *registered_resources;
static GStaticResource *lazy_register_resources;

static void dtk_resources_register_unlocked(GResource *resource);
static void dtk_resources_unregister_unlocked(GResource *resource);

static void register_lazy_static_resources_unlocked(void)
{
	for (;;) {
		GStaticResource *list = g_atomic_pointer_get(&lazy_register_resources);
		if (!list)
			break;
		if (!g_atomic_pointer_compare_and_exchange((gpointer *)&lazy_register_resources,
							   list, NULL))
			continue;
		while (list) {
			GStaticResource *next = list->next;
			GBytes *bytes = g_bytes_new_static(list->data, list->data_len);
			GResource *resource = g_resource_new_from_data(bytes, NULL);
			g_bytes_unref(bytes);
			if (resource) {
				dtk_resources_register_unlocked(resource);
				g_atomic_pointer_set(&list->resource, resource);
			}
			list = next;
		}
	}
}

static void register_lazy_static_resources(void)
{
	if (g_atomic_pointer_get(&lazy_register_resources) == NULL)
		return;
	g_rw_lock_writer_lock(&resources_lock);
	register_lazy_static_resources_unlocked();
	g_rw_lock_writer_unlock(&resources_lock);
}

static void dtk_resources_register_unlocked(GResource *resource)
{
	registered_resources = g_list_prepend(registered_resources,
					      g_resource_ref(resource));
}

static void dtk_resources_unregister_unlocked(GResource *resource)
{
	GList *link = g_list_find(registered_resources, resource);
	if (!link) {
		g_warning("Tried to remove not registered resource");
		return;
	}
	registered_resources = g_list_delete_link(registered_resources, link);
	g_resource_unref(resource);
}

void g_resources_register(GResource *resource)
{
	if (!resource)
		return;
	g_rw_lock_writer_lock(&resources_lock);
	dtk_resources_register_unlocked(resource);
	g_rw_lock_writer_unlock(&resources_lock);
}

void g_resources_unregister(GResource *resource)
{
	if (!resource)
		return;
	g_rw_lock_writer_lock(&resources_lock);
	dtk_resources_unregister_unlocked(resource);
	g_rw_lock_writer_unlock(&resources_lock);
}

GBytes *g_resources_lookup_data(const char *path, GResourceLookupFlags lookup_flags,
				GError **error)
{
	(void)lookup_flags;
	register_lazy_static_resources();
	GBytes *res = NULL;
	g_rw_lock_reader_lock(&resources_lock);
	GList *l;
	for (l = registered_resources; l; l = l->next) {
		GResource *r = l->data;
		DTKResEntry entry;
		if (dtk_resource_lookup_entry(r, path, &entry, NULL)) {
			res = dtk_resource_to_bytes(r, path, &entry, error);
			break;
		}
	}
	if (!l && !res)
		dtk_res_set_not_found(error, path ? path : "");
	g_rw_lock_reader_unlock(&resources_lock);
	return res;
}

GInputStream *g_resources_open_stream(const char *path, GResourceLookupFlags lookup_flags,
				      GError **error)
{
	register_lazy_static_resources();
	GInputStream *res = NULL;
	GError *local = NULL;
	g_rw_lock_reader_lock(&resources_lock);
	GList *l;
	for (l = registered_resources; l; l = l->next) {
		GResource *r = l->data;
		res = g_resource_open_stream(r, path, lookup_flags, &local);
		if (res)
			break;
		if (local && !g_error_matches(local, G_RESOURCE_ERROR,
					      G_RESOURCE_ERROR_NOT_FOUND)) {
			g_propagate_error(error, local);
			g_rw_lock_reader_unlock(&resources_lock);
			return NULL;
		}
		g_clear_error(&local);
	}
	if (!res)
		dtk_res_set_not_found(error, path ? path : "");
	g_rw_lock_reader_unlock(&resources_lock);
	return res;
}

gboolean g_resources_get_info(const char *path, GResourceLookupFlags lookup_flags,
			      gsize *size, guint32 *flags, GError **error)
{
	register_lazy_static_resources();
	gboolean res = FALSE;
	g_rw_lock_reader_lock(&resources_lock);
	for (GList *l = registered_resources; l; l = l->next) {
		if (g_resource_get_info(l->data, path, lookup_flags, size, flags, NULL)) {
			res = TRUE;
			break;
		}
	}
	if (!res)
		dtk_res_set_not_found(error, path ? path : "");
	g_rw_lock_reader_unlock(&resources_lock);
	return res;
}

gchar **g_resources_enumerate_children(const char *path, GResourceLookupFlags lookup_flags,
				       GError **error)
{
	register_lazy_static_resources();
	gchar **result = NULL;
	GHashTable *seen = NULL;
	gboolean found = FALSE;
	g_rw_lock_reader_lock(&resources_lock);
	for (GList *l = registered_resources; l; l = l->next) {
		gchar **children = g_resource_enumerate_children(l->data, path,
								 lookup_flags, NULL);
		if (!children)
			continue;
		found = TRUE;
		if (!seen)
			seen = g_hash_table_new_full(g_str_hash, g_str_equal, g_free, NULL);
		for (gsize i = 0; children[i]; i++) {
			if (!g_hash_table_contains(seen, children[i]))
				g_hash_table_insert(seen, g_strdup(children[i]),
						    GINT_TO_POINTER(1));
		}
		g_strfreev(children);
	}
	g_rw_lock_reader_unlock(&resources_lock);
	if (!found) {
		dtk_res_set_not_found(error, path ? path : "");
		return NULL;
	}
	GList *keys = g_hash_table_get_keys(seen);
	gsize n = g_list_length(keys);
	result = g_new0(gchar *, n + 1);
	gsize i = 0;
	for (GList *k = keys; k; k = k->next)
		result[i++] = g_strdup(k->data);
	g_list_free(keys);
	g_hash_table_unref(seen);
	return result;
}

gboolean g_resources_has_children(const char *path)
{
	register_lazy_static_resources();
	gboolean res = FALSE;
	g_rw_lock_reader_lock(&resources_lock);
	for (GList *l = registered_resources; l; l = l->next) {
		if (g_resource_has_children(l->data, path)) {
			res = TRUE;
			break;
		}
	}
	g_rw_lock_reader_unlock(&resources_lock);
	return res;
}

/* ------------------------------------------------------------------ */
/* GStaticResource                                                     */
/* ------------------------------------------------------------------ */

void g_static_resource_init(GStaticResource *static_resource)
{
	g_return_if_fail(static_resource != NULL);
	g_return_if_fail(static_resource->next == NULL);
	GStaticResource *next;
	do {
		next = g_atomic_pointer_get(&lazy_register_resources);
		static_resource->next = next;
	} while (!g_atomic_pointer_compare_and_exchange((gpointer *)&lazy_register_resources,
							next, static_resource));
}

void g_static_resource_fini(GStaticResource *static_resource)
{
	if (!static_resource)
		return;
	g_rw_lock_writer_lock(&resources_lock);
	register_lazy_static_resources_unlocked();
	GResource *resource = g_atomic_pointer_get(&static_resource->resource);
	if (resource) {
		g_atomic_pointer_set(&static_resource->resource, NULL);
		dtk_resources_unregister_unlocked(resource);
		g_resource_unref(resource);
	}
	g_rw_lock_writer_unlock(&resources_lock);
}

GResource *g_static_resource_get_resource(GStaticResource *static_resource)
{
	if (!static_resource)
		return NULL;
	register_lazy_static_resources();
	return g_atomic_pointer_get(&static_resource->resource);
}
