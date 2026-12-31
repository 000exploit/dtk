/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK GtkBitset / GtkBitsetIter — sorted inclusive ranges of unsigned
 * integers used by GtkSelectionModel for selection masks.
 */
#include "gtk-private.h"

#include <gtk/gtkbitset.h>

#include <string.h>

typedef struct {
	guint64 start;
	guint64 end;
} DtkBitRange;

struct _GtkBitset {
	gint ref_count;
	GArray *ranges; /* DtkBitRange, sorted, non-adjacent, inclusive */
};

static GtkBitset *bitset_alloc(void)
{
	GtkBitset *self = g_new0(GtkBitset, 1);
	self->ref_count = 1;
	self->ranges = g_array_new(FALSE, FALSE, sizeof(DtkBitRange));
	return self;
}

static gboolean bitset_get_type_init(gpointer data)
{
	(void)data;
	return TRUE;
}

GType gtk_bitset_get_type(void)
{
	static gsize id;
	if (g_once_init_enter(&id)) {
		GType t = g_boxed_type_register_static(
			"GtkBitset", (GBoxedCopyFunc)gtk_bitset_copy,
			(GBoxedFreeFunc)gtk_bitset_unref);
		(void)bitset_get_type_init;
		g_once_init_leave(&id, t);
	}
	return (GType)id;
}

static gpointer bitset_iter_boxed_copy(gpointer value)
{
	if (!value)
		return NULL;
	GtkBitsetIter *copy = g_new0(GtkBitsetIter, 1);
	*copy = *(GtkBitsetIter *)value;
	return copy;
}

GType gtk_bitset_iter_get_type(void)
{
	static gsize id;
	if (g_once_init_enter(&id)) {
		GType t = g_boxed_type_register_static("GtkBitsetIter",
						       bitset_iter_boxed_copy, g_free);
		g_once_init_leave(&id, t);
	}
	return (GType)id;
}

GtkBitset *gtk_bitset_ref(GtkBitset *self)
{
	g_return_val_if_fail(self != NULL, NULL);
	self->ref_count++;
	return self;
}

void gtk_bitset_unref(GtkBitset *self)
{
	if (!self)
		return;
	if (--self->ref_count > 0)
		return;
	if (self->ranges)
		g_array_unref(self->ranges);
	g_free(self);
}

GtkBitset *gtk_bitset_new_empty(void)
{
	return bitset_alloc();
}

GtkBitset *gtk_bitset_copy(const GtkBitset *self)
{
	g_return_val_if_fail(self != NULL, NULL);
	GtkBitset *copy = bitset_alloc();
	if (self->ranges->len > 0) {
		g_array_append_vals(copy->ranges, self->ranges->data, self->ranges->len);
	}
	return copy;
}

static DtkBitRange *ranges_ptr(GtkBitset *self)
{
	return (DtkBitRange *)(void *)self->ranges->data;
}

static const DtkBitRange *ranges_cptr(const GtkBitset *self)
{
	return (const DtkBitRange *)(const void *)self->ranges->data;
}

static void bitset_add_range64(GtkBitset *self, guint64 start, guint64 end)
{
	if (start > end || start > G_MAXUINT)
		return;
	if (end > G_MAXUINT)
		end = G_MAXUINT;
	guint len = self->ranges->len;
	DtkBitRange *r = ranges_ptr(self);
	guint i = 0;
	while (i < len && r[i].end + 1 < start)
		i++;
	guint j = i;
	guint64 ns = start, ne = end;
	while (j < len && r[j].start <= ne + 1) {
		if (r[j].start < ns)
			ns = r[j].start;
		if (r[j].end > ne)
			ne = r[j].end;
		j++;
	}
	if (j > i) {
		g_array_remove_range(self->ranges, i, j - i);
	}
	DtkBitRange nr = { ns, ne };
	g_array_insert_vals(self->ranges, i, &nr, 1);
}

static void bitset_remove_range64(GtkBitset *self, guint64 start, guint64 end)
{
	if (start > end || start > G_MAXUINT)
		return;
	if (end > G_MAXUINT)
		end = G_MAXUINT;
	guint len = self->ranges->len;
	if (len == 0)
		return;
	const DtkBitRange *r = ranges_cptr(self);
	GArray *out = g_array_new(FALSE, FALSE, sizeof(DtkBitRange));
	for (guint i = 0; i < len; i++) {
		guint64 rs = r[i].start, re = r[i].end;
		if (re < start || rs > end) {
			g_array_append_vals(out, &r[i], 1);
			continue;
		}
		if (rs < start) {
			DtkBitRange left = { rs, start - 1 };
			g_array_append_vals(out, &left, 1);
		}
		if (re > end) {
			DtkBitRange right = { end + 1, re };
			g_array_append_vals(out, &right, 1);
		}
	}
	g_array_unref(self->ranges);
	self->ranges = out;
}

void gtk_bitset_remove_all(GtkBitset *self)
{
	g_return_if_fail(self != NULL);
	g_array_set_size(self->ranges, 0);
}

gboolean gtk_bitset_is_empty(const GtkBitset *self)
{
	g_return_val_if_fail(self != NULL, TRUE);
	return self->ranges->len == 0;
}

gboolean gtk_bitset_contains(const GtkBitset *self, guint value)
{
	g_return_val_if_fail(self != NULL, FALSE);
	const DtkBitRange *r = ranges_cptr(self);
	guint lo = 0, hi = self->ranges->len;
	while (lo < hi) {
		guint mid = lo + (hi - lo) / 2;
		if (value < r[mid].start)
			hi = mid;
		else if (value > r[mid].end)
			lo = mid + 1;
		else
			return TRUE;
	}
	return FALSE;
}

gboolean gtk_bitset_equals(const GtkBitset *self, const GtkBitset *other)
{
	g_return_val_if_fail(self != NULL, FALSE);
	g_return_val_if_fail(other != NULL, FALSE);
	if (self->ranges->len != other->ranges->len)
		return FALSE;
	if (self->ranges->len == 0)
		return TRUE;
	return memcmp(self->ranges->data, other->ranges->data,
		      (gsize)self->ranges->len * sizeof(DtkBitRange)) == 0;
}

guint64 gtk_bitset_get_size(const GtkBitset *self)
{
	g_return_val_if_fail(self != NULL, 0);
	const DtkBitRange *r = ranges_cptr(self);
	guint64 total = 0;
	for (guint i = 0; i < self->ranges->len; i++)
		total += r[i].end - r[i].start + 1;
	return total;
}

guint64 gtk_bitset_get_size_in_range(const GtkBitset *self, guint first, guint last)
{
	g_return_val_if_fail(self != NULL, 0);
	if (first > last)
		return 0;
	const DtkBitRange *r = ranges_cptr(self);
	guint64 total = 0;
	for (guint i = 0; i < self->ranges->len; i++) {
		guint64 rs = r[i].start, re = r[i].end;
		if (re < first)
			continue;
		if (rs > last)
			break;
		if (rs < first)
			rs = first;
		if (re > last)
			re = last;
		if (rs <= re)
			total += re - rs + 1;
	}
	return total;
}

guint gtk_bitset_get_nth(const GtkBitset *self, guint nth)
{
	g_return_val_if_fail(self != NULL, 0);
	const DtkBitRange *r = ranges_cptr(self);
	guint64 remaining = nth;
	for (guint i = 0; i < self->ranges->len; i++) {
		guint64 count = r[i].end - r[i].start + 1;
		if (remaining < count)
			return (guint)(r[i].start + remaining);
		remaining -= count;
	}
	return 0;
}

guint gtk_bitset_get_minimum(const GtkBitset *self)
{
	g_return_val_if_fail(self != NULL, G_MAXUINT);
	if (self->ranges->len == 0)
		return G_MAXUINT;
	return (guint)ranges_cptr(self)[0].start;
}

guint gtk_bitset_get_maximum(const GtkBitset *self)
{
	g_return_val_if_fail(self != NULL, G_MAXUINT);
	if (self->ranges->len == 0)
		return G_MAXUINT;
	return (guint)ranges_cptr(self)[self->ranges->len - 1].end;
}

GtkBitset *gtk_bitset_new_range(guint start, guint n_items)
{
	GtkBitset *self = bitset_alloc();
	if (n_items > 0) {
		guint64 end = (guint64)start + n_items - 1;
		bitset_add_range64(self, start, end);
	}
	return self;
}

gboolean gtk_bitset_add(GtkBitset *self, guint value)
{
	g_return_val_if_fail(self != NULL, FALSE);
	if (gtk_bitset_contains(self, value))
		return FALSE;
	bitset_add_range64(self, value, value);
	return TRUE;
}

gboolean gtk_bitset_remove(GtkBitset *self, guint value)
{
	g_return_val_if_fail(self != NULL, FALSE);
	if (!gtk_bitset_contains(self, value))
		return FALSE;
	bitset_remove_range64(self, value, value);
	return TRUE;
}

void gtk_bitset_add_range(GtkBitset *self, guint start, guint n_items)
{
	g_return_if_fail(self != NULL);
	if (n_items == 0)
		return;
	bitset_add_range64(self, start, (guint64)start + n_items - 1);
}

void gtk_bitset_remove_range(GtkBitset *self, guint start, guint n_items)
{
	g_return_if_fail(self != NULL);
	if (n_items == 0)
		return;
	bitset_remove_range64(self, start, (guint64)start + n_items - 1);
}

void gtk_bitset_add_range_closed(GtkBitset *self, guint first, guint last)
{
	g_return_if_fail(self != NULL);
	bitset_add_range64(self, first, last);
}

void gtk_bitset_remove_range_closed(GtkBitset *self, guint first, guint last)
{
	g_return_if_fail(self != NULL);
	bitset_remove_range64(self, first, last);
}

void gtk_bitset_add_rectangle(GtkBitset *self, guint start, guint width, guint height,
			      guint stride)
{
	g_return_if_fail(self != NULL);
	if (width == 0 || height == 0)
		return;
	for (guint row = 0; row < height; row++) {
		guint64 row_start = (guint64)start + (guint64)row * stride;
		if (row_start > G_MAXUINT)
			break;
		bitset_add_range64(self, row_start, row_start + width - 1);
	}
}

void gtk_bitset_remove_rectangle(GtkBitset *self, guint start, guint width, guint height,
				 guint stride)
{
	g_return_if_fail(self != NULL);
	if (width == 0 || height == 0)
		return;
	for (guint row = 0; row < height; row++) {
		guint64 row_start = (guint64)start + (guint64)row * stride;
		if (row_start > G_MAXUINT)
			break;
		bitset_remove_range64(self, row_start, row_start + width - 1);
	}
}

void gtk_bitset_union(GtkBitset *self, const GtkBitset *other)
{
	g_return_if_fail(self != NULL);
	g_return_if_fail(other != NULL);
	if (self == other)
		return;
	const DtkBitRange *r = ranges_cptr(other);
	guint n = other->ranges->len;
	for (guint i = 0; i < n; i++)
		bitset_add_range64(self, r[i].start, r[i].end);
}

void gtk_bitset_intersect(GtkBitset *self, const GtkBitset *other)
{
	g_return_if_fail(self != NULL);
	g_return_if_fail(other != NULL);
	if (self == other)
		return;
	GtkBitset *out = bitset_alloc();
	const DtkBitRange *a = ranges_cptr(self);
	const DtkBitRange *b = ranges_cptr(other);
	guint i = 0, j = 0;
	while (i < self->ranges->len && j < other->ranges->len) {
		guint64 start = a[i].start > b[j].start ? a[i].start : b[j].start;
		guint64 end = a[i].end < b[j].end ? a[i].end : b[j].end;
		if (start <= end)
			bitset_add_range64(out, start, end);
		if (a[i].end < b[j].end)
			i++;
		else
			j++;
	}
	g_array_unref(self->ranges);
	self->ranges = out->ranges;
	out->ranges = NULL;
	gtk_bitset_unref(out);
}

void gtk_bitset_subtract(GtkBitset *self, const GtkBitset *other)
{
	g_return_if_fail(self != NULL);
	g_return_if_fail(other != NULL);
	if (self == other) {
		gtk_bitset_remove_all(self);
		return;
	}
	const DtkBitRange *r = ranges_cptr(other);
	guint n = other->ranges->len;
	for (guint i = 0; i < n; i++)
		bitset_remove_range64(self, r[i].start, r[i].end);
}

void gtk_bitset_difference(GtkBitset *self, const GtkBitset *other)
{
	g_return_if_fail(self != NULL);
	g_return_if_fail(other != NULL);
	if (self == other) {
		gtk_bitset_remove_all(self);
		return;
	}
	GtkBitset *a = gtk_bitset_copy(self);
	GtkBitset *b = gtk_bitset_copy(other);
	gtk_bitset_subtract(a, b);
	gtk_bitset_subtract(b, self);
	gtk_bitset_union(a, b);
	g_array_unref(self->ranges);
	self->ranges = a->ranges;
	a->ranges = NULL;
	gtk_bitset_unref(a);
	gtk_bitset_unref(b);
}

void gtk_bitset_shift_left(GtkBitset *self, guint amount)
{
	g_return_if_fail(self != NULL);
	if (amount == 0 || self->ranges->len == 0)
		return;
	GtkBitset *out = bitset_alloc();
	const DtkBitRange *r = ranges_cptr(self);
	for (guint i = 0; i < self->ranges->len; i++) {
		/* Shift left moves bits towards lower indices (value - amount),
		 * dropping values below 0. */
		if (r[i].end < amount)
			continue;
		guint64 ns = r[i].start > amount ? r[i].start - amount : 0;
		guint64 ne = r[i].end - amount;
		bitset_add_range64(out, ns, ne);
	}
	g_array_unref(self->ranges);
	self->ranges = out->ranges;
	out->ranges = NULL;
	gtk_bitset_unref(out);
}

void gtk_bitset_shift_right(GtkBitset *self, guint amount)
{
	g_return_if_fail(self != NULL);
	if (amount == 0 || self->ranges->len == 0)
		return;
	GtkBitset *out = bitset_alloc();
	const DtkBitRange *r = ranges_cptr(self);
	for (guint i = 0; i < self->ranges->len; i++) {
		/* Shift right moves bits towards higher indices (value + amount),
		 * clipping values that exceed G_MAXUINT. */
		guint64 ns = r[i].start + amount;
		if (ns > G_MAXUINT)
			continue;
		guint64 ne = r[i].end + amount;
		if (ne > G_MAXUINT)
			ne = G_MAXUINT;
		bitset_add_range64(out, ns, ne);
	}
	g_array_unref(self->ranges);
	self->ranges = out->ranges;
	out->ranges = NULL;
	gtk_bitset_unref(out);
}

void gtk_bitset_splice(GtkBitset *self, guint position, guint removed, guint added)
{
	g_return_if_fail(self != NULL);
	if (self->ranges->len == 0)
		return;
	gint64 delta = (gint64)added - (gint64)removed;
	GtkBitset *out = bitset_alloc();
	const DtkBitRange *r = ranges_cptr(self);
	guint64 pos = position;
	guint64 rem_end = pos + removed; /* exclusive */
	for (guint i = 0; i < self->ranges->len; i++) {
		guint64 rs = r[i].start, re = r[i].end;
		if (re < pos) {
			bitset_add_range64(out, rs, re);
			continue;
		}
		if (rs < pos) {
			bitset_add_range64(out, rs, pos - 1);
			rs = pos;
		}
		if (rs < rem_end) {
			if (re < rem_end)
				continue;
			rs = rem_end;
		}
		gint64 ns = (gint64)rs + delta;
		gint64 ne = (gint64)re + delta;
		if (ne < 0)
			continue;
		if (ns < 0)
			ns = 0;
		if (ns > G_MAXUINT)
			continue;
		if (ne > G_MAXUINT)
			ne = G_MAXUINT;
		bitset_add_range64(out, (guint64)ns, (guint64)ne);
	}
	g_array_unref(self->ranges);
	self->ranges = out->ranges;
	out->ranges = NULL;
	gtk_bitset_unref(out);
}

/* ------------------------------------------------------------------ */
/* GtkBitsetIter                                                       */
/* ------------------------------------------------------------------ */

typedef struct {
	const GtkBitset *set;
	guint range;
	guint value;
	gboolean valid;
} DtkBitsetIterData;

static DtkBitsetIterData *iter_data(GtkBitsetIter *iter)
{
	return (DtkBitsetIterData *)(void *)iter->private_data;
}

static gboolean iter_set_value(GtkBitsetIter *iter, guint *value)
{
	DtkBitsetIterData *d = iter_data(iter);
	if (!d->valid)
		return FALSE;
	if (value)
		*value = d->value;
	return TRUE;
}

gboolean gtk_bitset_iter_init_first(GtkBitsetIter *iter, const GtkBitset *set, guint *value)
{
	g_return_val_if_fail(iter != NULL, FALSE);
	g_return_val_if_fail(set != NULL, FALSE);
	memset(iter, 0, sizeof(*iter));
	DtkBitsetIterData *d = iter_data(iter);
	d->set = set;
	if (set->ranges->len == 0)
		return FALSE;
	const DtkBitRange *r = ranges_cptr(set);
	d->range = 0;
	d->value = (guint)r[0].start;
	d->valid = TRUE;
	return iter_set_value(iter, value);
}

gboolean gtk_bitset_iter_init_last(GtkBitsetIter *iter, const GtkBitset *set, guint *value)
{
	g_return_val_if_fail(iter != NULL, FALSE);
	g_return_val_if_fail(set != NULL, FALSE);
	memset(iter, 0, sizeof(*iter));
	DtkBitsetIterData *d = iter_data(iter);
	d->set = set;
	if (set->ranges->len == 0)
		return FALSE;
	const DtkBitRange *r = ranges_cptr(set);
	d->range = set->ranges->len - 1;
	d->value = (guint)r[d->range].end;
	d->valid = TRUE;
	return iter_set_value(iter, value);
}

gboolean gtk_bitset_iter_init_at(GtkBitsetIter *iter, const GtkBitset *set, guint target,
				 guint *value)
{
	g_return_val_if_fail(iter != NULL, FALSE);
	g_return_val_if_fail(set != NULL, FALSE);
	memset(iter, 0, sizeof(*iter));
	DtkBitsetIterData *d = iter_data(iter);
	d->set = set;
	const DtkBitRange *r = ranges_cptr(set);
	for (guint i = 0; i < set->ranges->len; i++) {
		if (r[i].end < target)
			continue;
		d->range = i;
		d->value = (guint)(r[i].start > target ? r[i].start : target);
		d->valid = TRUE;
		return iter_set_value(iter, value);
	}
	return FALSE;
}

gboolean gtk_bitset_iter_next(GtkBitsetIter *iter, guint *value)
{
	g_return_val_if_fail(iter != NULL, FALSE);
	DtkBitsetIterData *d = iter_data(iter);
	if (!d->set || !d->valid)
		return FALSE;
	const DtkBitRange *r = ranges_cptr(d->set);
	if ((guint64)d->value < r[d->range].end) {
		d->value++;
		return iter_set_value(iter, value);
	}
	if (d->range + 1 >= d->set->ranges->len) {
		d->valid = FALSE;
		return FALSE;
	}
	d->range++;
	d->value = (guint)r[d->range].start;
	return iter_set_value(iter, value);
}

gboolean gtk_bitset_iter_previous(GtkBitsetIter *iter, guint *value)
{
	g_return_val_if_fail(iter != NULL, FALSE);
	DtkBitsetIterData *d = iter_data(iter);
	if (!d->set || !d->valid)
		return FALSE;
	const DtkBitRange *r = ranges_cptr(d->set);
	if ((guint64)d->value > r[d->range].start) {
		d->value--;
		return iter_set_value(iter, value);
	}
	if (d->range == 0) {
		d->valid = FALSE;
		return FALSE;
	}
	d->range--;
	d->value = (guint)r[d->range].end;
	return iter_set_value(iter, value);
}

guint gtk_bitset_iter_get_value(const GtkBitsetIter *iter)
{
	g_return_val_if_fail(iter != NULL, 0);
	const DtkBitsetIterData *d = (const DtkBitsetIterData *)(const void *)iter->private_data;
	return d->valid ? d->value : 0;
}

gboolean gtk_bitset_iter_is_valid(const GtkBitsetIter *iter)
{
	g_return_val_if_fail(iter != NULL, FALSE);
	const DtkBitsetIterData *d = (const DtkBitsetIterData *)(const void *)iter->private_data;
	return d->valid;
}
