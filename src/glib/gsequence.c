/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* Minimal doubly-linked GSequence implementation for GNOME stack clients. */
#include <glib.h>

typedef struct _GSequenceNode GSequenceNode;

struct _GSequenceNode {
	GSequence *seq;
	struct _GSequenceNode *prev;
	struct _GSequenceNode *next;
	gpointer data;
	gboolean is_end;
};

struct _GSequence {
	GSequenceNode *head;
	GSequenceNode *tail;
	GSequenceNode end;
	gint length;
	GDestroyNotify data_destroy;
};

GSequence *g_sequence_new(GDestroyNotify data_destroy)
{
	GSequence *seq = g_new0(GSequence, 1);
	seq->data_destroy = data_destroy;
	seq->end.seq = seq;
	seq->end.is_end = TRUE;
	seq->head = &seq->end;
	seq->tail = &seq->end;
	return seq;
}

void g_sequence_free(GSequence *seq)
{
	if (!seq)
		return;
	GSequenceNode *node = seq->head;
	while (node && !node->is_end) {
		GSequenceNode *next = node->next;
		if (seq->data_destroy && node->data)
			seq->data_destroy(node->data);
		g_free(node);
		node = next;
	}
	g_free(seq);
}

gint g_sequence_get_length(GSequence *seq)
{
	return seq ? seq->length : 0;
}

static GSequenceNode *seq_node_at(GSequence *seq, gint pos)
{
	if (!seq)
		return NULL;
	if (pos < 0 || pos >= seq->length)
		return &seq->end;
	GSequenceNode *n = seq->head;
	for (gint i = 0; i < pos && !n->is_end; i++)
		n = n->next;
	return n;
}

GSequenceIter *g_sequence_get_iter_at_pos(GSequence *seq, gint pos)
{
	return seq ? seq_node_at(seq, pos) : NULL;
}

gboolean g_sequence_iter_is_end(GSequenceIter *iter)
{
	return !iter || iter->is_end;
}

gpointer g_sequence_get(GSequenceIter *iter)
{
	if (!iter || iter->is_end)
		return NULL;
	return iter->data;
}

gint g_sequence_iter_get_position(GSequenceIter *iter)
{
	if (!iter || !iter->seq)
		return -1;
	gint pos = 0;
	for (GSequenceNode *n = iter->seq->head; n && n != iter && !n->is_end; n = n->next)
		pos++;
	return pos;
}

GSequenceIter *g_sequence_lookup(GSequence *seq, gpointer data, GCompareDataFunc cmp_func,
				gpointer user_data)
{
	if (!seq)
		return NULL;
	if (!cmp_func) {
		for (GSequenceNode *n = seq->head; !n->is_end; n = n->next)
			if (n->data == data)
				return n;
		return &seq->end;
	}
	for (GSequenceNode *n = seq->head; !n->is_end; n = n->next) {
		gint c = cmp_func(n->data, data, user_data);
		if (c == 0)
			return n;
	}
	return &seq->end;
}

GSequenceIter *g_sequence_insert_sorted(GSequence *seq, gpointer data, GCompareDataFunc cmp_func,
					gpointer user_data)
{
	if (!seq)
		return NULL;
	GSequenceNode *node = g_new0(GSequenceNode, 1);
	node->seq = seq;
	node->data = data;
	GSequenceNode *where = seq->head;
	if (cmp_func) {
		while (!where->is_end && cmp_func(where->data, data, user_data) <= 0)
			where = where->next;
	}
	node->next = where;
	node->prev = where->prev;
	if (where->prev)
		where->prev->next = node;
	else
		seq->head = node;
	where->prev = node;
	if (where == &seq->end)
		seq->tail = node;
	seq->length++;
	return node;
}

void g_sequence_remove(GSequenceIter *iter)
{
	if (!iter || iter->is_end || !iter->seq)
		return;
	GSequence *seq = iter->seq;
	if (iter->prev)
		iter->prev->next = iter->next;
	else
		seq->head = iter->next;
	if (iter->next)
		iter->next->prev = iter->prev;
	else
		seq->tail = iter->prev;
	if (seq->head == &seq->end)
		seq->head = &seq->end;
	if (seq->tail && seq->tail->is_end)
		seq->tail = seq->tail->prev ? seq->tail->prev : &seq->end;
	seq->length--;
	if (seq->data_destroy && iter->data)
		seq->data_destroy(iter->data);
	g_free(iter);
}
