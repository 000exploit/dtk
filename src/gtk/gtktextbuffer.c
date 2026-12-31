/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK GtkTextBuffer, GtkTextMark, GtkTextTagTable and GtkTextIter.
 *
 * Text is stored as a single UTF-8 string; iterators hold character offsets
 * relative to the buffer. Marks, insert/selection marks, selection bounds and
 * modified state are maintained on edits, emitting changed,
 * modified-changed, mark-set and mark-deleted signals.
 */
#include "gtk-private.h"

#include <gtk/gtktextbuffer.h>

#include <stdarg.h>
#include <string.h>

/* ------------------------------------------------------------------ */
/* Internal structures                                                 */
/* ------------------------------------------------------------------ */

struct _GtkTextMark {
	GObject parent_instance;
	GtkTextBuffer *buffer; /* borrowed */
	int offset;            /* character offset */
	char *name;
	gboolean left_gravity;
	gboolean visible;
	gboolean deleted;
};

struct _GtkTextTagTable {
	GObject parent_instance;
	GPtrArray *tags; /* strong refs to GtkTextTag */
};

struct _GtkTextTag {
	GObject parent_instance;
	char *name;
	int priority;
	int weight;
	gboolean weight_set;
	int style;
	gboolean style_set;
	int underline;
	gboolean underline_set;
	gboolean strikethrough;
	gboolean strikethrough_set;
	double scale;
	gboolean scale_set;
	int size;
	gboolean size_set;
	char *family;
	char *foreground;
	gboolean foreground_set;
	GdkRGBA foreground_rgba;
	char *background;
	gboolean background_set;
	GdkRGBA background_rgba;
	char *paragraph_background;
	gboolean paragraph_background_set;
	GdkRGBA paragraph_background_rgba;
	GdkRGBA underline_rgba;
	gboolean underline_rgba_set;
};

typedef struct {
	GtkTextTag *tag;
	int start;
	int end;
} DtkTagRange;

typedef struct {
	char *text;
	gsize byte_len;
	int char_len;
	GtkTextTagTable *tag_table;
	GPtrArray *marks; /* strong refs to GtkTextMark */
	GPtrArray *tag_ranges; /* DtkTagRange*, sorted by start */
	guint *tag_prefix_max;
	guint tag_prefix_len;
	guint tag_ranges_version;
	guint tag_prefix_version;
	GtkTextMark *insert_mark;
	GtkTextMark *selection_mark;
	gboolean modified;
	gboolean enable_undo;
	int user_action_depth;
} GtkTextBufferPrivate;

static GtkTextBufferPrivate *buf_priv(GtkTextBuffer *self)
{
	return g_type_instance_get_private((GTypeInstance *)self, GTK_TYPE_TEXT_BUFFER);
}

#define BUF(b) buf_priv(b)

static void tag_range_free(gpointer data)
{
	DtkTagRange *r = data;
	if (!r)
		return;
	if (r->tag)
		g_object_unref(r->tag);
	g_free(r);
}

static void buffer_clear_tag_ranges(GtkTextBuffer *buffer)
{
	GtkTextBufferPrivate *priv = BUF(buffer);
	if (!priv->tag_ranges)
		return;
	g_ptr_array_free(priv->tag_ranges, TRUE);
	priv->tag_ranges = g_ptr_array_new_with_free_func(tag_range_free);
	priv->tag_ranges_version++;
}

static void buffer_ensure_prefix(GtkTextBuffer *buffer)
{
	GtkTextBufferPrivate *priv = BUF(buffer);
	guint n = priv->tag_ranges ? priv->tag_ranges->len : 0;
	if (priv->tag_prefix_version == priv->tag_ranges_version &&
	    priv->tag_prefix_len == n)
		return;
	if (n > priv->tag_prefix_len) {
		g_free(priv->tag_prefix_max);
		priv->tag_prefix_max = g_new(guint, n);
		priv->tag_prefix_len = n;
	}
	guint max_end = 0;
	for (guint i = 0; i < n; i++) {
		DtkTagRange *r = g_ptr_array_index(priv->tag_ranges, i);
		if ((guint)r->end > max_end)
			max_end = (guint)r->end;
		priv->tag_prefix_max[i] = max_end;
	}
	priv->tag_prefix_version = priv->tag_ranges_version;
}

/* First index whose prefix max end > offset (ranges possibly overlapping). */
static guint buffer_first_overlap_index(GtkTextBuffer *buffer, int offset)
{
	GtkTextBufferPrivate *priv = BUF(buffer);
	guint n = priv->tag_ranges ? priv->tag_ranges->len : 0;
	if (n == 0)
		return 0;
	buffer_ensure_prefix(buffer);
	guint lo = 0, hi = n;
	while (lo < hi) {
		guint mid = (lo + hi) / 2;
		if ((int)priv->tag_prefix_max[mid] <= offset)
			lo = mid + 1;
		else
			hi = mid;
	}
	return lo;
}

static void tag_range_add(GtkTextBuffer *buffer, GtkTextTag *tag, int start, int end)
{
	if (!tag || !GTK_IS_TEXT_TAG(tag) || end <= start)
		return;
	GtkTextBufferPrivate *priv = BUF(buffer);
	if (!priv->tag_ranges)
		priv->tag_ranges = g_ptr_array_new_with_free_func(tag_range_free);
	if (start < 0)
		start = 0;
	if (end > priv->char_len)
		end = priv->char_len;
	if (end <= start)
		return;
	guint n = priv->tag_ranges->len;
	/* Fast path: sequential append / merge with previous same tag. */
	if (n == 0 || start >= ((DtkTagRange *)g_ptr_array_index(priv->tag_ranges, n - 1))->start) {
		if (n > 0) {
			DtkTagRange *last = g_ptr_array_index(priv->tag_ranges, n - 1);
			if (last->tag == tag && last->start <= end && last->end >= start) {
				if (start < last->start)
					last->start = start;
				if (end > last->end)
					last->end = end;
				priv->tag_ranges_version++;
				return;
			}
		}
		DtkTagRange *r = g_new0(DtkTagRange, 1);
		r->tag = g_object_ref(tag);
		r->start = start;
		r->end = end;
		g_ptr_array_add(priv->tag_ranges, r);
		priv->tag_ranges_version++;
		return;
	}
	/* General sorted insertion with local merge. */
	guint idx = 0;
	{
		guint lo = 0, hi = n;
		while (lo < hi) {
			guint mid = (lo + hi) / 2;
			DtkTagRange *m = g_ptr_array_index(priv->tag_ranges, mid);
			if (m->start <= start)
				lo = mid + 1;
			else
				hi = mid;
		}
		idx = lo;
	}
	if (idx > 0) {
		DtkTagRange *prev = g_ptr_array_index(priv->tag_ranges, idx - 1);
		if (prev->tag == tag && prev->end >= start && prev->start <= end) {
			if (start < prev->start)
				prev->start = start;
			if (end > prev->end)
				prev->end = end;
			priv->tag_ranges_version++;
			return;
		}
	}
	DtkTagRange *r = g_new0(DtkTagRange, 1);
	r->tag = g_object_ref(tag);
	r->start = start;
	r->end = end;
	g_ptr_array_insert(priv->tag_ranges, (gint)idx, r);
	priv->tag_ranges_version++;
}

static void tag_range_remove(GtkTextBuffer *buffer, GtkTextTag *tag, int start, int end)
{
	GtkTextBufferPrivate *priv = BUF(buffer);
	if (!tag || !priv->tag_ranges || end <= start)
		return;
	guint i = buffer_first_overlap_index(buffer, start);
	while (i < priv->tag_ranges->len) {
		DtkTagRange *r = g_ptr_array_index(priv->tag_ranges, i);
		if (r->start >= end)
			break;
		if (r->tag != tag || r->end <= start) {
			i++;
			continue;
		}
		if (r->start < start && r->end > end) {
			DtkTagRange *tail = g_new0(DtkTagRange, 1);
			tail->tag = g_object_ref(tag);
			tail->start = end;
			tail->end = r->end;
			r->end = start;
			g_ptr_array_insert(priv->tag_ranges, (gint)(i + 1), tail);
			i += 2;
			continue;
		}
		if (r->start < start) {
			r->end = start;
			i++;
			continue;
		}
		if (r->end > end) {
			r->start = end;
			i++;
			continue;
		}
		g_ptr_array_remove_index(priv->tag_ranges, i);
	}
	priv->tag_ranges_version++;
}

DTK_PUBLIC void dtk_text_buffer_remove_tags_in_range(GtkTextBuffer *buffer, GHashTable *tag_set,
					  int start, int end)
{
	if (!buffer || !GTK_IS_TEXT_BUFFER(buffer) || !tag_set || end <= start)
		return;
	GtkTextBufferPrivate *priv = BUF(buffer);
	if (!priv->tag_ranges || priv->tag_ranges->len == 0)
		return;
	guint i = buffer_first_overlap_index(buffer, start);
	while (i < priv->tag_ranges->len) {
		DtkTagRange *r = g_ptr_array_index(priv->tag_ranges, i);
		if (r->start >= end)
			break;
		if (r->end <= start || !g_hash_table_contains(tag_set, r->tag)) {
			i++;
			continue;
		}
		if (r->start < start && r->end > end) {
			DtkTagRange *tail = g_new0(DtkTagRange, 1);
			tail->tag = g_object_ref(r->tag);
			tail->start = end;
			tail->end = r->end;
			r->end = start;
			g_ptr_array_insert(priv->tag_ranges, (gint)(i + 1), tail);
			i += 2;
			continue;
		}
		if (r->start < start) {
			r->end = start;
			i++;
			continue;
		}
		if (r->end > end) {
			r->start = end;
			i++;
			continue;
		}
		g_ptr_array_remove_index(priv->tag_ranges, i);
	}
	priv->tag_ranges_version++;
}

static void buffer_adjust_tag_ranges_insert(GtkTextBuffer *buffer, int pos, int added)
{
	if (added <= 0)
		return;
	GtkTextBufferPrivate *priv = BUF(buffer);
	if (!priv->tag_ranges)
		return;
	for (guint i = 0; i < priv->tag_ranges->len; i++) {
		DtkTagRange *r = g_ptr_array_index(priv->tag_ranges, i);
		if (r->start >= pos) {
			r->start += added;
			r->end += added;
		} else if (r->end > pos) {
			r->end += added;
		}
	}
	priv->tag_ranges_version++;
}

static void buffer_adjust_tag_ranges_delete(GtkTextBuffer *buffer, int start, int end)
{
	if (end <= start)
		return;
	GtkTextBufferPrivate *priv = BUF(buffer);
	if (!priv->tag_ranges)
		return;
	int removed = end - start;
	for (guint i = 0; i < priv->tag_ranges->len;) {
		DtkTagRange *r = g_ptr_array_index(priv->tag_ranges, i);
		if (r->end <= start) {
			i++;
			continue;
		}
		if (r->start >= end) {
			r->start -= removed;
			r->end -= removed;
			i++;
			continue;
		}
		if (r->start >= start && r->end <= end) {
			g_ptr_array_remove_index(priv->tag_ranges, i);
			continue;
		}
		if (r->start < start && r->end > end) {
			r->end -= removed;
			i++;
			continue;
		}
		if (r->start < start) {
			r->end = start;
			i++;
			continue;
		}
		/* r->start < end && r->end > end */
		r->start = start;
		r->end -= removed;
		i++;
	}
	priv->tag_ranges_version++;
}

G_DEFINE_FINAL_TYPE(GtkTextMark, gtk_text_mark, G_TYPE_OBJECT)
G_DEFINE_FINAL_TYPE(GtkTextTag, gtk_text_tag, G_TYPE_OBJECT)
G_DEFINE_FINAL_TYPE(GtkTextTagTable, gtk_text_tag_table, G_TYPE_OBJECT)
G_DEFINE_TYPE_WITH_PRIVATE(GtkTextBuffer, gtk_text_buffer, G_TYPE_OBJECT)

static void gtk_text_buffer_real_insert_text(GtkTextBuffer *buffer, GtkTextIter *iter,
					     char *text, int len);
static void gtk_text_buffer_real_delete_range(GtkTextBuffer *buffer, GtkTextIter *start,
					      GtkTextIter *end);

enum {
	BUF_SIG_CHANGED,
	BUF_SIG_MODIFIED_CHANGED,
	BUF_SIG_MARK_SET,
	BUF_SIG_MARK_DELETED,
	N_BUF_SIGNALS
};
static guint buf_signals[N_BUF_SIGNALS];

/* ------------------------------------------------------------------ */
/* UTF-8 helpers                                                       */
/* ------------------------------------------------------------------ */

static gsize utf8_next_byte(const char *s, gsize pos, gsize len)
{
	if (pos >= len)
		return len;
	unsigned char c = (unsigned char)s[pos];
	gsize next = pos + 1;
	if (c < 0x80)
		return next;
	while (next < len && ((unsigned char)s[next] & 0xc0) == 0x80)
		next++;
	return next;
}

static int count_chars_bytes(const char *s, gsize len)
{
	int count = 0;
	gsize pos = 0;
	while (pos < len) {
		pos = utf8_next_byte(s, pos, len);
		count++;
	}
	return count;
}

static gsize buffer_char_to_byte(GtkTextBuffer *buffer, int char_offset)
{
	if (!buffer || !BUF(buffer)->text)
		return 0;
	if (char_offset <= 0)
		return 0;
	if (BUF(buffer)->byte_len == (gsize)BUF(buffer)->char_len)
		return (gsize)char_offset < BUF(buffer)->byte_len ? (gsize)char_offset :
		       BUF(buffer)->byte_len;
	gsize pos = 0;
	int c = 0;
	while (pos < BUF(buffer)->byte_len && c < char_offset) {
		pos = utf8_next_byte(BUF(buffer)->text, pos, BUF(buffer)->byte_len);
		c++;
	}
	return pos;
}

/* ------------------------------------------------------------------ */
/* GtkTextMark                                                         */
/* ------------------------------------------------------------------ */

static void gtk_text_mark_finalize(GObject *object)
{
	GtkTextMark *mark = GTK_TEXT_MARK(object);
	g_free(mark->name);
	mark->name = NULL;
	G_OBJECT_CLASS(gtk_text_mark_parent_class)->finalize(object);
}

static void gtk_text_mark_class_init(GtkTextMarkClass *klass)
{
	G_OBJECT_CLASS(klass)->finalize = gtk_text_mark_finalize;
}

static void gtk_text_mark_init(GtkTextMark *self)
{
	self->buffer = NULL;
	self->offset = 0;
	self->name = NULL;
	self->left_gravity = FALSE;
	self->visible = TRUE;
	self->deleted = TRUE;
}

GtkTextMark *gtk_text_mark_new(const char *name, gboolean left_gravity)
{
	GtkTextMark *mark = g_object_new(GTK_TYPE_TEXT_MARK, NULL);
	mark->name = name ? g_strdup(name) : NULL;
	mark->left_gravity = left_gravity != FALSE;
	mark->deleted = TRUE;
	return mark;
}

void gtk_text_mark_set_visible(GtkTextMark *mark, gboolean setting)
{
	g_return_if_fail(GTK_IS_TEXT_MARK(mark));
	mark->visible = setting != FALSE;
}

gboolean gtk_text_mark_get_visible(GtkTextMark *mark)
{
	g_return_val_if_fail(GTK_IS_TEXT_MARK(mark), FALSE);
	return mark->visible;
}

const char *gtk_text_mark_get_name(GtkTextMark *mark)
{
	g_return_val_if_fail(GTK_IS_TEXT_MARK(mark), NULL);
	return mark->name;
}

gboolean gtk_text_mark_get_deleted(GtkTextMark *mark)
{
	g_return_val_if_fail(GTK_IS_TEXT_MARK(mark), TRUE);
	return mark->deleted;
}

GtkTextBuffer *gtk_text_mark_get_buffer(GtkTextMark *mark)
{
	g_return_val_if_fail(GTK_IS_TEXT_MARK(mark), NULL);
	return mark->buffer;
}

gboolean gtk_text_mark_get_left_gravity(GtkTextMark *mark)
{
	g_return_val_if_fail(GTK_IS_TEXT_MARK(mark), FALSE);
	return mark->left_gravity;
}

/* ------------------------------------------------------------------ */
/* GtkTextTagTable                                                     */
/* ------------------------------------------------------------------ */

static void gtk_text_tag_finalize(GObject *object)
{
	GtkTextTag *tag = GTK_TEXT_TAG(object);
	g_free(tag->name);
	g_free(tag->family);
	g_free(tag->foreground);
	g_free(tag->background);
	g_free(tag->paragraph_background);
	G_OBJECT_CLASS(gtk_text_tag_parent_class)->finalize(object);
}

enum {
	TAG_PROP_0 = 100,
	TAG_PROP_FOREGROUND,
	TAG_PROP_BACKGROUND,
	TAG_PROP_FOREGROUND_RGBA,
	TAG_PROP_BACKGROUND_RGBA,
	TAG_PROP_FOREGROUND_SET,
	TAG_PROP_BACKGROUND_SET,
	TAG_PROP_WEIGHT,
	TAG_PROP_WEIGHT_SET,
	TAG_PROP_STYLE,
	TAG_PROP_STYLE_SET,
	TAG_PROP_UNDERLINE,
	TAG_PROP_UNDERLINE_SET,
	TAG_PROP_STRIKETHROUGH,
	TAG_PROP_STRIKETHROUGH_SET,
	TAG_PROP_SCALE,
	TAG_PROP_SCALE_SET,
	TAG_PROP_SIZE,
	TAG_PROP_SIZE_SET,
	TAG_PROP_FAMILY,
	TAG_PROP_PARAGRAPH_BACKGROUND,
	TAG_PROP_PARAGRAPH_BACKGROUND_SET,
	TAG_PROP_UNDERLINE_RGBA,
	TAG_PROP_UNDERLINE_RGBA_SET
};

static void tag_set_foreground(GtkTextTag *tag, const char *value)
{
	g_free(tag->foreground);
	tag->foreground = value ? g_strdup(value) : NULL;
	tag->foreground_set = value != NULL;
	if (value)
		gdk_rgba_parse(&tag->foreground_rgba, value);
}

static void tag_set_background(GtkTextTag *tag, const char *value)
{
	g_free(tag->background);
	tag->background = value ? g_strdup(value) : NULL;
	tag->background_set = value != NULL;
	if (value)
		gdk_rgba_parse(&tag->background_rgba, value);
}

static void tag_set_paragraph_background(GtkTextTag *tag, const char *value)
{
	g_free(tag->paragraph_background);
	tag->paragraph_background = value ? g_strdup(value) : NULL;
	tag->paragraph_background_set = value != NULL;
	if (value)
		gdk_rgba_parse(&tag->paragraph_background_rgba, value);
}

static void gtk_text_tag_set_property(GObject *object, guint prop_id, const GValue *value,
				      GParamSpec *pspec)
{
	GtkTextTag *tag = GTK_TEXT_TAG(object);
	(void)pspec;
	switch (prop_id) {
	case TAG_PROP_FOREGROUND:
		tag_set_foreground(tag, g_value_get_string(value));
		break;
	case TAG_PROP_BACKGROUND:
		tag_set_background(tag, g_value_get_string(value));
		break;
	case TAG_PROP_FOREGROUND_RGBA: {
		const GdkRGBA *rgba = g_value_get_boxed(value);
		if (rgba) {
			tag->foreground_rgba = *rgba;
			tag->foreground_set = TRUE;
			char *str = gdk_rgba_to_string(rgba);
			g_free(tag->foreground);
			tag->foreground = str;
		} else {
			tag->foreground_set = FALSE;
		}
		break;
	}
	case TAG_PROP_BACKGROUND_RGBA: {
		const GdkRGBA *rgba = g_value_get_boxed(value);
		if (rgba) {
			tag->background_rgba = *rgba;
			tag->background_set = TRUE;
			char *str = gdk_rgba_to_string(rgba);
			g_free(tag->background);
			tag->background = str;
		} else {
			tag->background_set = FALSE;
		}
		break;
	}
	case TAG_PROP_FOREGROUND_SET:
		tag->foreground_set = g_value_get_boolean(value);
		break;
	case TAG_PROP_BACKGROUND_SET:
		tag->background_set = g_value_get_boolean(value);
		break;
	case TAG_PROP_WEIGHT:
		tag->weight = g_value_get_int(value);
		tag->weight_set = TRUE;
		break;
	case TAG_PROP_WEIGHT_SET:
		tag->weight_set = g_value_get_boolean(value);
		break;
	case TAG_PROP_STYLE:
		tag->style = g_value_get_int(value);
		tag->style_set = TRUE;
		break;
	case TAG_PROP_STYLE_SET:
		tag->style_set = g_value_get_boolean(value);
		break;
	case TAG_PROP_UNDERLINE:
		tag->underline = g_value_get_int(value);
		tag->underline_set = TRUE;
		break;
	case TAG_PROP_UNDERLINE_SET:
		tag->underline_set = g_value_get_boolean(value);
		break;
	case TAG_PROP_STRIKETHROUGH:
		tag->strikethrough = g_value_get_boolean(value);
		tag->strikethrough_set = TRUE;
		break;
	case TAG_PROP_STRIKETHROUGH_SET:
		tag->strikethrough_set = g_value_get_boolean(value);
		break;
	case TAG_PROP_SCALE:
		tag->scale = g_value_get_double(value);
		tag->scale_set = TRUE;
		break;
	case TAG_PROP_SCALE_SET:
		tag->scale_set = g_value_get_boolean(value);
		break;
	case TAG_PROP_SIZE:
		tag->size = g_value_get_int(value);
		tag->size_set = TRUE;
		break;
	case TAG_PROP_SIZE_SET:
		tag->size_set = g_value_get_boolean(value);
		break;
	case TAG_PROP_FAMILY:
		g_free(tag->family);
		tag->family = g_value_dup_string(value);
		break;
	case TAG_PROP_PARAGRAPH_BACKGROUND:
		tag_set_paragraph_background(tag, g_value_get_string(value));
		break;
	case TAG_PROP_PARAGRAPH_BACKGROUND_SET:
		tag->paragraph_background_set = g_value_get_boolean(value);
		break;
	case TAG_PROP_UNDERLINE_RGBA: {
		const GdkRGBA *rgba = g_value_get_boxed(value);
		if (rgba) {
			tag->underline_rgba = *rgba;
			tag->underline_rgba_set = TRUE;
		} else {
			tag->underline_rgba_set = FALSE;
		}
		break;
	}
	case TAG_PROP_UNDERLINE_RGBA_SET:
		tag->underline_rgba_set = g_value_get_boolean(value);
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
		break;
	}
}

static void gtk_text_tag_get_property(GObject *object, guint prop_id, GValue *value,
				      GParamSpec *pspec)
{
	GtkTextTag *tag = GTK_TEXT_TAG(object);
	(void)pspec;
	switch (prop_id) {
	case TAG_PROP_FOREGROUND:
		g_value_set_string(value, tag->foreground);
		break;
	case TAG_PROP_BACKGROUND:
		g_value_set_string(value, tag->background);
		break;
	case TAG_PROP_FOREGROUND_RGBA:
		if (tag->foreground_set)
			g_value_set_boxed(value, &tag->foreground_rgba);
		break;
	case TAG_PROP_BACKGROUND_RGBA:
		if (tag->background_set)
			g_value_set_boxed(value, &tag->background_rgba);
		break;
	case TAG_PROP_FOREGROUND_SET:
		g_value_set_boolean(value, tag->foreground_set);
		break;
	case TAG_PROP_BACKGROUND_SET:
		g_value_set_boolean(value, tag->background_set);
		break;
	case TAG_PROP_WEIGHT:
		g_value_set_int(value, tag->weight);
		break;
	case TAG_PROP_WEIGHT_SET:
		g_value_set_boolean(value, tag->weight_set);
		break;
	case TAG_PROP_STYLE:
		g_value_set_int(value, tag->style);
		break;
	case TAG_PROP_STYLE_SET:
		g_value_set_boolean(value, tag->style_set);
		break;
	case TAG_PROP_UNDERLINE:
		g_value_set_int(value, tag->underline);
		break;
	case TAG_PROP_UNDERLINE_SET:
		g_value_set_boolean(value, tag->underline_set);
		break;
	case TAG_PROP_STRIKETHROUGH:
		g_value_set_boolean(value, tag->strikethrough);
		break;
	case TAG_PROP_STRIKETHROUGH_SET:
		g_value_set_boolean(value, tag->strikethrough_set);
		break;
	case TAG_PROP_SCALE:
		g_value_set_double(value, tag->scale);
		break;
	case TAG_PROP_SCALE_SET:
		g_value_set_boolean(value, tag->scale_set);
		break;
	case TAG_PROP_SIZE:
		g_value_set_int(value, tag->size);
		break;
	case TAG_PROP_SIZE_SET:
		g_value_set_boolean(value, tag->size_set);
		break;
	case TAG_PROP_FAMILY:
		g_value_set_string(value, tag->family);
		break;
	case TAG_PROP_PARAGRAPH_BACKGROUND:
		g_value_set_string(value, tag->paragraph_background);
		break;
	case TAG_PROP_PARAGRAPH_BACKGROUND_SET:
		g_value_set_boolean(value, tag->paragraph_background_set);
		break;
	case TAG_PROP_UNDERLINE_RGBA:
		if (tag->underline_rgba_set)
			g_value_set_boxed(value, &tag->underline_rgba);
		break;
	case TAG_PROP_UNDERLINE_RGBA_SET:
		g_value_set_boolean(value, tag->underline_rgba_set);
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
		break;
	}
}

static void gtk_text_tag_class_init(GtkTextTagClass *klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS(klass);
	object_class->finalize = gtk_text_tag_finalize;
	object_class->set_property = gtk_text_tag_set_property;
	object_class->get_property = gtk_text_tag_get_property;
	GObjectClass *oc = G_OBJECT_CLASS(klass);
	g_object_class_install_property(oc, TAG_PROP_FOREGROUND,
		g_param_spec_string("foreground", "Foreground", "Foreground color", NULL,
				    G_PARAM_READWRITE));
	g_object_class_install_property(oc, TAG_PROP_BACKGROUND,
		g_param_spec_string("background", "Background", "Background color", NULL,
				    G_PARAM_READWRITE));
	g_object_class_install_property(oc, TAG_PROP_FOREGROUND_RGBA,
		g_param_spec_boxed("foreground-rgba", "Foreground RGBA", "Foreground RGBA",
				   gdk_rgba_get_type(), G_PARAM_READWRITE));
	g_object_class_install_property(oc, TAG_PROP_BACKGROUND_RGBA,
		g_param_spec_boxed("background-rgba", "Background RGBA", "Background RGBA",
				   gdk_rgba_get_type(), G_PARAM_READWRITE));
	g_object_class_install_property(oc, TAG_PROP_FOREGROUND_SET,
		g_param_spec_boolean("foreground-set", "Foreground set", "Foreground set",
				     FALSE, G_PARAM_READWRITE));
	g_object_class_install_property(oc, TAG_PROP_BACKGROUND_SET,
		g_param_spec_boolean("background-set", "Background set", "Background set",
				     FALSE, G_PARAM_READWRITE));
	g_object_class_install_property(oc, TAG_PROP_WEIGHT,
		g_param_spec_int("weight", "Weight", "Font weight", 0, 2000, 400,
				 G_PARAM_READWRITE));
	g_object_class_install_property(oc, TAG_PROP_WEIGHT_SET,
		g_param_spec_boolean("weight-set", "Weight set", "Weight set", FALSE,
				     G_PARAM_READWRITE));
	g_object_class_install_property(oc, TAG_PROP_STYLE,
		g_param_spec_int("style", "Style", "Font style", 0, 2, 0,
				 G_PARAM_READWRITE));
	g_object_class_install_property(oc, TAG_PROP_STYLE_SET,
		g_param_spec_boolean("style-set", "Style set", "Style set", FALSE,
				     G_PARAM_READWRITE));
	g_object_class_install_property(oc, TAG_PROP_UNDERLINE,
		g_param_spec_int("underline", "Underline", "Underline style", 0, 3, 0,
				 G_PARAM_READWRITE));
	g_object_class_install_property(oc, TAG_PROP_UNDERLINE_SET,
		g_param_spec_boolean("underline-set", "Underline set", "Underline set", FALSE,
				     G_PARAM_READWRITE));
	g_object_class_install_property(oc, TAG_PROP_STRIKETHROUGH,
		g_param_spec_boolean("strikethrough", "Strikethrough", "Strikethrough", FALSE,
				     G_PARAM_READWRITE));
	g_object_class_install_property(oc, TAG_PROP_STRIKETHROUGH_SET,
		g_param_spec_boolean("strikethrough-set", "Strikethrough set",
				     "Strikethrough set", FALSE, G_PARAM_READWRITE));
	g_object_class_install_property(oc, TAG_PROP_SCALE,
		g_param_spec_double("scale", "Scale", "Text scale", 0.0, 100.0, 1.0,
				    G_PARAM_READWRITE));
	g_object_class_install_property(oc, TAG_PROP_SCALE_SET,
		g_param_spec_boolean("scale-set", "Scale set", "Scale set", FALSE,
				     G_PARAM_READWRITE));
	g_object_class_install_property(oc, TAG_PROP_SIZE,
		g_param_spec_int("size", "Size", "Font size", 0, 1000, 0, G_PARAM_READWRITE));
	g_object_class_install_property(oc, TAG_PROP_SIZE_SET,
		g_param_spec_boolean("size-set", "Size set", "Size set", FALSE,
				     G_PARAM_READWRITE));
	g_object_class_install_property(oc, TAG_PROP_FAMILY,
		g_param_spec_string("family", "Family", "Font family", NULL,
				    G_PARAM_READWRITE));
	g_object_class_install_property(oc, TAG_PROP_PARAGRAPH_BACKGROUND,
		g_param_spec_string("paragraph-background", "Paragraph background",
				    "Paragraph background", NULL, G_PARAM_READWRITE));
	g_object_class_install_property(oc, TAG_PROP_PARAGRAPH_BACKGROUND_SET,
		g_param_spec_boolean("paragraph-background-set", "Paragraph background set",
				     "Paragraph background set", FALSE, G_PARAM_READWRITE));
	g_object_class_install_property(oc, TAG_PROP_UNDERLINE_RGBA,
		g_param_spec_boxed("underline-rgba", "Underline RGBA", "Underline RGBA",
				   gdk_rgba_get_type(), G_PARAM_READWRITE));
	g_object_class_install_property(oc, TAG_PROP_UNDERLINE_RGBA_SET,
		g_param_spec_boolean("underline-rgba-set", "Underline RGBA set",
				     "Underline RGBA set", FALSE, G_PARAM_READWRITE));
}

static void gtk_text_tag_init(GtkTextTag *self)
{
	self->name = NULL;
	self->priority = 0;
	self->weight = 400;
	self->weight_set = FALSE;
	self->style = 0;
	self->style_set = FALSE;
	self->underline = 0;
	self->underline_set = FALSE;
	self->strikethrough = FALSE;
	self->strikethrough_set = FALSE;
	self->scale = 1.0;
	self->scale_set = FALSE;
	self->size = 0;
	self->size_set = FALSE;
	self->family = NULL;
	self->foreground = NULL;
	self->foreground_set = FALSE;
	self->foreground_rgba = (GdkRGBA){0.0f, 0.0f, 0.0f, 1.0f};
	self->background = NULL;
	self->background_set = FALSE;
	self->background_rgba = (GdkRGBA){0.0f, 0.0f, 0.0f, 1.0f};
	self->paragraph_background = NULL;
	self->paragraph_background_set = FALSE;
	self->underline_rgba = (GdkRGBA){0.0f, 0.0f, 0.0f, 1.0f};
	self->underline_rgba_set = FALSE;
}

GtkTextTag *gtk_text_tag_new(const char *name)
{
	GtkTextTag *tag = g_object_new(GTK_TYPE_TEXT_TAG, NULL);
	tag->name = name ? g_strdup(name) : NULL;
	return tag;
}

const char *gtk_text_tag_get_name(GtkTextTag *tag)
{
	g_return_val_if_fail(GTK_IS_TEXT_TAG(tag), NULL);
	return tag->name;
}

void gtk_text_tag_set_priority(GtkTextTag *tag, int priority)
{
	g_return_if_fail(GTK_IS_TEXT_TAG(tag));
	tag->priority = priority;
}

int gtk_text_tag_get_priority(GtkTextTag *tag)
{
	g_return_val_if_fail(GTK_IS_TEXT_TAG(tag), -1);
	return tag->priority;
}

DTK_PUBLIC void dtk_text_tag_get_attrs(GtkTextTag *tag, DtkTextTagAttrs *attrs)
{
	memset(attrs, 0, sizeof(*attrs));
	if (!tag || !GTK_IS_TEXT_TAG(tag))
		return;
	attrs->foreground_set = tag->foreground_set;
	attrs->foreground = tag->foreground_rgba;
	attrs->background_set = tag->background_set;
	attrs->background = tag->background_rgba;
	attrs->weight_set = tag->weight_set;
	attrs->weight = tag->weight;
	attrs->style_set = tag->style_set;
	attrs->style = tag->style;
	attrs->underline_set = tag->underline_set;
	attrs->underline = tag->underline;
	attrs->strikethrough_set = tag->strikethrough_set;
	attrs->strikethrough = tag->strikethrough;
	attrs->scale_set = tag->scale_set;
	attrs->scale = tag->scale;
	attrs->size_set = tag->size_set;
	attrs->size = tag->size;
	attrs->family_set = tag->family != NULL;
	attrs->family = tag->family;
	attrs->paragraph_background_set = tag->paragraph_background_set;
	attrs->paragraph_background = tag->paragraph_background_rgba;
}

static void gtk_text_tag_table_finalize(GObject *object)
{
	GtkTextTagTable *table = GTK_TEXT_TAG_TABLE(object);
	if (table->tags) {
		g_ptr_array_free(table->tags, TRUE);
		table->tags = NULL;
	}
	G_OBJECT_CLASS(gtk_text_tag_table_parent_class)->finalize(object);
}

static void gtk_text_tag_table_class_init(GtkTextTagTableClass *klass)
{
	G_OBJECT_CLASS(klass)->finalize = gtk_text_tag_table_finalize;
}

static void gtk_text_tag_table_init(GtkTextTagTable *self)
{
	self->tags = g_ptr_array_new_with_free_func((GDestroyNotify)g_object_unref);
}

GtkTextTagTable *gtk_text_tag_table_new(void)
{
	return g_object_new(GTK_TYPE_TEXT_TAG_TABLE, NULL);
}

static void gtk_text_tag_table_add_internal(GtkTextTagTable *table, GtkTextTag *tag)
{
	if (!table || !tag)
		return;
	if (table->tags)
		g_ptr_array_add(table->tags, g_object_ref(tag));
}

GtkTextTag *gtk_text_tag_table_lookup(GtkTextTagTable *table, const char *name)
{
	g_return_val_if_fail(GTK_IS_TEXT_TAG_TABLE(table), NULL);
	if (!name || !table->tags)
		return NULL;
	for (guint i = 0; i < table->tags->len; i++) {
		GtkTextTag *tag = g_ptr_array_index(table->tags, i);
		if (tag && tag->name && strcmp(tag->name, name) == 0)
			return tag;
	}
	return NULL;
}

guint gtk_text_tag_table_get_size(GtkTextTagTable *table)
{
	g_return_val_if_fail(GTK_IS_TEXT_TAG_TABLE(table), 0);
	return table->tags ? table->tags->len : 0;
}

/* ------------------------------------------------------------------ */
/* Iterators                                                           */
/* ------------------------------------------------------------------ */

static void iter_set(GtkTextIter *iter, GtkTextBuffer *buffer, int offset)
{
	if (!iter)
		return;
	int len = buffer ? BUF(buffer)->char_len : 0;
	if (offset < 0)
		offset = 0;
	if (offset > len)
		offset = len;
	memset(iter, 0, sizeof(*iter));
	iter->dummy1 = buffer;
	iter->dummy3 = offset;
}

static GtkTextBuffer *iter_buffer(const GtkTextIter *iter)
{
	if (!iter)
		return NULL;
	GtkTextBuffer *buffer = iter->dummy1;
	if (!buffer || !GTK_IS_TEXT_BUFFER(buffer))
		return NULL;
	return buffer;
}

static int iter_offset(const GtkTextIter *iter)
{
	GtkTextBuffer *buffer = iter_buffer(iter);
	if (!buffer)
		return 0;
	int offset = iter->dummy3;
	if (offset < 0)
		offset = 0;
	if (offset > BUF(buffer)->char_len)
		offset = BUF(buffer)->char_len;
	return offset;
}

/* Find line number and start offset containing character @offset. */
static void buffer_find_line(GtkTextBuffer *buffer, int offset, int *out_line,
			     int *out_line_start)
{
	if (!buffer)
		return;
	if (offset < 0)
		offset = 0;
	if (offset > BUF(buffer)->char_len)
		offset = BUF(buffer)->char_len;
	int line = 0;
	int line_start = 0;
	gsize pos = 0;
	int c = 0;
	while (c < offset && pos < BUF(buffer)->byte_len) {
		unsigned char ch = (unsigned char)BUF(buffer)->text[pos];
		if (ch == '\n') {
			line++;
			line_start = c + 1;
		}
		pos = utf8_next_byte(BUF(buffer)->text, pos, BUF(buffer)->byte_len);
		c++;
	}
	if (out_line)
		*out_line = line;
	if (out_line_start)
		*out_line_start = line_start;
}

static int buffer_line_start(GtkTextBuffer *buffer, int line)
{
	if (!buffer)
		return 0;
	if (line <= 0)
		return 0;
	int line_count = gtk_text_buffer_get_line_count(buffer);
	if (line >= line_count)
		return BUF(buffer)->char_len;
	int cur_line = 0;
	int cur_start = 0;
	gsize pos = 0;
	int c = 0;
	while (pos < BUF(buffer)->byte_len) {
		unsigned char ch = (unsigned char)BUF(buffer)->text[pos];
		if (ch == '\n') {
			cur_line++;
			cur_start = c + 1;
			if (cur_line == line)
				return cur_start;
		}
		pos = utf8_next_byte(BUF(buffer)->text, pos, BUF(buffer)->byte_len);
		c++;
	}
	return cur_start;
}

static int buffer_line_end(GtkTextBuffer *buffer, int line)
{
	if (!buffer)
		return 0;
	int start = buffer_line_start(buffer, line);
	gsize pos = buffer_char_to_byte(buffer, start);
	int c = start;
	while (pos < BUF(buffer)->byte_len) {
		if (BUF(buffer)->text[pos] == '\n')
			return c;
		pos = utf8_next_byte(BUF(buffer)->text, pos, BUF(buffer)->byte_len);
		c++;
	}
	return BUF(buffer)->char_len;
}

GtkTextBuffer *gtk_text_iter_get_buffer(const GtkTextIter *iter)
{
	return iter_buffer(iter);
}

GtkTextIter *gtk_text_iter_copy(const GtkTextIter *iter)
{
	g_return_val_if_fail(iter != NULL, NULL);
	GtkTextIter *copy = g_new0(GtkTextIter, 1);
	*copy = *iter;
	return copy;
}

void gtk_text_iter_free(GtkTextIter *iter)
{
	g_free(iter);
}

void gtk_text_iter_assign(GtkTextIter *iter, const GtkTextIter *other)
{
	g_return_if_fail(iter != NULL);
	g_return_if_fail(other != NULL);
	*iter = *other;
}

int gtk_text_iter_get_offset(const GtkTextIter *iter)
{
	return iter_offset(iter);
}

int gtk_text_iter_get_line(const GtkTextIter *iter)
{
	GtkTextBuffer *buffer = iter_buffer(iter);
	if (!buffer)
		return 0;
	int line = 0;
	buffer_find_line(buffer, iter_offset(iter), &line, NULL);
	return line;
}

int gtk_text_iter_get_line_offset(const GtkTextIter *iter)
{
	GtkTextBuffer *buffer = iter_buffer(iter);
	if (!buffer)
		return 0;
	int offset = iter_offset(iter);
	int line_start = 0;
	buffer_find_line(buffer, offset, NULL, &line_start);
	return offset - line_start;
}

int gtk_text_iter_get_line_index(const GtkTextIter *iter)
{
	GtkTextBuffer *buffer = iter_buffer(iter);
	if (!buffer)
		return 0;
	int offset = iter_offset(iter);
	int line_start = 0;
	buffer_find_line(buffer, offset, NULL, &line_start);
	gsize b0 = buffer_char_to_byte(buffer, line_start);
	gsize b1 = buffer_char_to_byte(buffer, offset);
	return (int)(b1 - b0);
}

gunichar gtk_text_iter_get_char(const GtkTextIter *iter)
{
	GtkTextBuffer *buffer = iter_buffer(iter);
	if (!buffer)
		return 0;
	int offset = iter_offset(iter);
	if (offset >= BUF(buffer)->char_len)
		return 0;
	gsize byte = buffer_char_to_byte(buffer, offset);
	if (byte >= BUF(buffer)->byte_len)
		return 0;
	return g_utf8_get_char(BUF(buffer)->text + byte);
}

char *gtk_text_iter_get_slice(const GtkTextIter *start, const GtkTextIter *end)
{
	GtkTextBuffer *buffer = iter_buffer(start);
	if (!buffer)
		return g_strdup("");
	int s = iter_offset(start);
	int e = end ? iter_offset(end) : BUF(buffer)->char_len;
	if (e < s) {
		int tmp = s;
		s = e;
		e = tmp;
	}
	gsize bs = buffer_char_to_byte(buffer, s);
	gsize be = buffer_char_to_byte(buffer, e);
	return g_strndup(BUF(buffer)->text + bs, be - bs);
}

char *gtk_text_iter_get_text(const GtkTextIter *start, const GtkTextIter *end)
{
	return gtk_text_iter_get_slice(start, end);
}

int gtk_text_iter_get_chars_in_line(const GtkTextIter *iter)
{
	GtkTextBuffer *buffer = iter_buffer(iter);
	if (!buffer)
		return 0;
	int line = gtk_text_iter_get_line(iter);
	int start = buffer_line_start(buffer, line);
	int end = buffer_line_end(buffer, line);
	if (end < BUF(buffer)->char_len)
		end++; /* include terminating newline */
	return end - start;
}

int gtk_text_iter_get_bytes_in_line(const GtkTextIter *iter)
{
	GtkTextBuffer *buffer = iter_buffer(iter);
	if (!buffer)
		return 0;
	int line = gtk_text_iter_get_line(iter);
	int start = buffer_line_start(buffer, line);
	int end = buffer_line_end(buffer, line);
	if (end < BUF(buffer)->char_len)
		end++;
	gsize bs = buffer_char_to_byte(buffer, start);
	gsize be = buffer_char_to_byte(buffer, end);
	return (int)(be - bs);
}

gboolean gtk_text_iter_starts_line(const GtkTextIter *iter)
{
	GtkTextBuffer *buffer = iter_buffer(iter);
	if (!buffer)
		return FALSE;
	int line_start = 0;
	buffer_find_line(buffer, iter_offset(iter), NULL, &line_start);
	return iter_offset(iter) == line_start;
}

gboolean gtk_text_iter_ends_line(const GtkTextIter *iter)
{
	GtkTextBuffer *buffer = iter_buffer(iter);
	if (!buffer)
		return TRUE;
	int offset = iter_offset(iter);
	int line = gtk_text_iter_get_line(iter);
	int end = buffer_line_end(buffer, line);
	return offset == end;
}

gboolean gtk_text_iter_is_start(const GtkTextIter *iter)
{
	return iter_offset(iter) == 0;
}

gboolean gtk_text_iter_is_end(const GtkTextIter *iter)
{
	GtkTextBuffer *buffer = iter_buffer(iter);
	if (!buffer)
		return TRUE;
	return iter_offset(iter) >= BUF(buffer)->char_len;
}

gboolean gtk_text_iter_forward_char(GtkTextIter *iter)
{
	GtkTextBuffer *buffer = iter_buffer(iter);
	if (!buffer)
		return FALSE;
	int offset = iter_offset(iter);
	if (offset >= BUF(buffer)->char_len)
		return FALSE;
	iter->dummy3 = offset + 1;
	return TRUE;
}

gboolean gtk_text_iter_backward_char(GtkTextIter *iter)
{
	GtkTextBuffer *buffer = iter_buffer(iter);
	if (!buffer)
		return FALSE;
	int offset = iter_offset(iter);
	if (offset <= 0)
		return FALSE;
	iter->dummy3 = offset - 1;
	return TRUE;
}

gboolean gtk_text_iter_forward_chars(GtkTextIter *iter, int count)
{
	gboolean moved = FALSE;
	if (count < 0)
		return gtk_text_iter_backward_chars(iter, -count);
	for (int i = 0; i < count; i++) {
		if (!gtk_text_iter_forward_char(iter))
			break;
		moved = TRUE;
	}
	return moved;
}

gboolean gtk_text_iter_backward_chars(GtkTextIter *iter, int count)
{
	gboolean moved = FALSE;
	if (count < 0)
		return gtk_text_iter_forward_chars(iter, -count);
	for (int i = 0; i < count; i++) {
		if (!gtk_text_iter_backward_char(iter))
			break;
		moved = TRUE;
	}
	return moved;
}

gboolean gtk_text_iter_forward_line(GtkTextIter *iter)
{
	GtkTextBuffer *buffer = iter_buffer(iter);
	if (!buffer)
		return FALSE;
	int offset = iter_offset(iter);
	int line = gtk_text_iter_get_line(iter);
	int end = buffer_line_end(buffer, line);
	if (offset == end && end >= BUF(buffer)->char_len)
		return FALSE;
	int target = end < BUF(buffer)->char_len ? end + 1 : BUF(buffer)->char_len;
	if (target == offset)
		return FALSE;
	iter->dummy3 = target;
	return TRUE;
}

gboolean gtk_text_iter_backward_line(GtkTextIter *iter)
{
	GtkTextBuffer *buffer = iter_buffer(iter);
	if (!buffer)
		return FALSE;
	int offset = iter_offset(iter);
	int line = gtk_text_iter_get_line(iter);
	int target = line > 0 ? buffer_line_start(buffer, line - 1) : 0;
	if (target == offset)
		return FALSE;
	iter->dummy3 = target;
	return TRUE;
}

gboolean gtk_text_iter_forward_to_line_end(GtkTextIter *iter)
{
	GtkTextBuffer *buffer = iter_buffer(iter);
	if (!buffer)
		return FALSE;
	int line = gtk_text_iter_get_line(iter);
	int end = buffer_line_end(buffer, line);
	if (iter_offset(iter) == end)
		return FALSE;
	iter->dummy3 = end;
	return TRUE;
}

void gtk_text_iter_forward_to_end(GtkTextIter *iter)
{
	GtkTextBuffer *buffer = iter_buffer(iter);
	if (!buffer)
		return;
	iter->dummy3 = BUF(buffer)->char_len;
}

gboolean gtk_text_iter_forward_search(const GtkTextIter *iter, const char *str,
				      GtkTextSearchFlags flags, GtkTextIter *match_start,
				      GtkTextIter *match_end, const GtkTextIter *limit)
{
	(void)flags;
	if (!iter || !str || !*str)
		return FALSE;
	GtkTextBuffer *buffer = iter_buffer(iter);
	if (!buffer)
		return FALSE;
	int start_off = iter_offset(iter);
	int limit_off = limit ? iter_offset(limit) : BUF(buffer)->char_len;
	if (limit_off < start_off)
		return FALSE;
	gsize sb = buffer_char_to_byte(buffer, start_off);
	gsize lb = buffer_char_to_byte(buffer, limit_off);
	const char *hay = BUF(buffer)->text + sb;
	gsize hay_len = lb - sb;
	gsize needle_len = strlen(str);
	const char *needle = NULL;
	for (gsize i = 0; i + needle_len <= hay_len; i++) {
		if (memcmp(hay + i, str, needle_len) == 0) {
			needle = hay + i;
			break;
		}
	}
	if (!needle)
		return FALSE;
	int match_char = start_off + count_chars_bytes(hay, (gsize)(needle - hay));
	int match_len = count_chars_bytes(str, strlen(str));
	if (match_start)
		iter_set(match_start, buffer, match_char);
	if (match_end)
		iter_set(match_end, buffer, match_char + match_len);
	return TRUE;
}

void gtk_text_iter_set_offset(GtkTextIter *iter, int char_offset)
{
	GtkTextBuffer *buffer = iter_buffer(iter);
	if (!buffer)
		return;
	iter_set(iter, buffer, char_offset);
}

void gtk_text_iter_set_line(GtkTextIter *iter, int line_number)
{
	GtkTextBuffer *buffer = iter_buffer(iter);
	if (!buffer)
		return;
	iter->dummy3 = buffer_line_start(buffer, line_number);
}

void gtk_text_iter_set_line_offset(GtkTextIter *iter, int char_on_line)
{
	GtkTextBuffer *buffer = iter_buffer(iter);
	if (!buffer)
		return;
	int line_start = 0;
	buffer_find_line(buffer, iter_offset(iter), NULL, &line_start);
	if (char_on_line < 0)
		char_on_line = 0;
	int max_end = buffer_line_end(buffer, gtk_text_iter_get_line(iter));
	int target = line_start + char_on_line;
	if (target > max_end)
		target = max_end;
	iter->dummy3 = target;
}

gboolean gtk_text_iter_equal(const GtkTextIter *lhs, const GtkTextIter *rhs)
{
	return iter_offset(lhs) == iter_offset(rhs) &&
	       iter_buffer(lhs) == iter_buffer(rhs);
}

int gtk_text_iter_compare(const GtkTextIter *lhs, const GtkTextIter *rhs)
{
	int a = iter_offset(lhs), b = iter_offset(rhs);
	return a < b ? -1 : (a > b ? 1 : 0);
}

void gtk_text_iter_order(GtkTextIter *first, GtkTextIter *second)
{
	g_return_if_fail(first != NULL);
	g_return_if_fail(second != NULL);
	if (gtk_text_iter_compare(first, second) > 0) {
		GtkTextIter tmp = *first;
		*first = *second;
		*second = tmp;
	}
}

/* ------------------------------------------------------------------ */
/* Buffer helpers                                                      */
/* ------------------------------------------------------------------ */

static void buffer_emit_changed(GtkTextBuffer *buffer)
{
	g_signal_emit(buffer, buf_signals[BUF_SIG_CHANGED], 0);
}

static void buffer_emit_mark_set(GtkTextBuffer *buffer, GtkTextMark *mark)
{
	GtkTextIter iter;
	iter_set(&iter, buffer, mark->offset);
	g_signal_emit(buffer, buf_signals[BUF_SIG_MARK_SET], 0, &iter, mark);
}

static void buffer_mark_set_offset(GtkTextBuffer *buffer, GtkTextMark *mark, int offset,
				   gboolean emit_signal)
{
	if (!mark || mark->deleted)
		return;
	if (offset < 0)
		offset = 0;
	if (offset > BUF(buffer)->char_len)
		offset = BUF(buffer)->char_len;
	mark->offset = offset;
	if (emit_signal)
		buffer_emit_mark_set(buffer, mark);
}

static void buffer_adjust_marks_insert(GtkTextBuffer *buffer, int position, int added)
{
	if (added <= 0 || !BUF(buffer)->marks)
		return;
	for (guint i = 0; i < BUF(buffer)->marks->len; i++) {
		GtkTextMark *mark = g_ptr_array_index(BUF(buffer)->marks, i);
		if (!mark || mark->deleted)
			continue;
		if (mark->left_gravity) {
			if (mark->offset > position)
				mark->offset += added;
		} else if (mark->offset >= position) {
			mark->offset += added;
		}
	}
}

static void buffer_adjust_marks_delete(GtkTextBuffer *buffer, int start, int end)
{
	if (!BUF(buffer)->marks || end <= start)
		return;
	int removed = end - start;
	for (guint i = 0; i < BUF(buffer)->marks->len; i++) {
		GtkTextMark *mark = g_ptr_array_index(BUF(buffer)->marks, i);
		if (!mark || mark->deleted)
			continue;
		if (mark->offset >= end)
			mark->offset -= removed;
		else if (mark->offset > start)
			mark->offset = start;
	}
}

static void buffer_attach_mark_internal(GtkTextBuffer *buffer, GtkTextMark *mark, int offset)
{
	if (!BUF(buffer)->marks)
		BUF(buffer)->marks = g_ptr_array_new();
	mark->buffer = buffer;
	mark->deleted = FALSE;
	mark->offset = offset;
	if (mark->offset < 0)
		mark->offset = 0;
	if (mark->offset > BUF(buffer)->char_len)
		mark->offset = BUF(buffer)->char_len;
	g_ptr_array_add(BUF(buffer)->marks, g_object_ref(mark));
}

static void buffer_detach_mark_internal(GtkTextBuffer *buffer, GtkTextMark *mark)
{
	if (!mark || mark->buffer != buffer)
		return;
	g_object_ref(mark); /* keep alive through the signal */
	if (BUF(buffer)->marks)
		g_ptr_array_remove(BUF(buffer)->marks, mark);
	mark->buffer = NULL;
	mark->deleted = TRUE;
	g_signal_emit(buffer, buf_signals[BUF_SIG_MARK_DELETED], 0, mark);
	g_object_unref(mark); /* drop the array's stored reference */
	g_object_unref(mark); /* drop the temporary reference */
}

static int buffer_insert_internal(GtkTextBuffer *buffer, int char_pos, const char *text,
				  int len)
{
	if (!text || len == 0)
		return char_pos;
	if (len < 0)
		len = (int)strlen(text);
	if (len > (int)strlen(text))
		len = (int)strlen(text);
	if (len <= 0)
		return char_pos;
	if (char_pos < 0)
		char_pos = 0;
	if (char_pos > BUF(buffer)->char_len)
		char_pos = BUF(buffer)->char_len;
	gsize byte_pos = buffer_char_to_byte(buffer, char_pos);
	int added_chars = count_chars_bytes(text, (gsize)len);
	char *new_text = g_malloc(BUF(buffer)->byte_len + (gsize)len + 1);
	memcpy(new_text, BUF(buffer)->text, byte_pos);
	memcpy(new_text + byte_pos, text, (gsize)len);
	memcpy(new_text + byte_pos + len, BUF(buffer)->text + byte_pos,
	       BUF(buffer)->byte_len - byte_pos);
	new_text[BUF(buffer)->byte_len + len] = '\0';
	g_free(BUF(buffer)->text);
	BUF(buffer)->text = new_text;
	BUF(buffer)->byte_len += (gsize)len;
	BUF(buffer)->char_len += added_chars;
	buffer_adjust_marks_insert(buffer, char_pos, added_chars);
	buffer_adjust_tag_ranges_insert(buffer, char_pos, added_chars);
	return char_pos + added_chars;
}

static void buffer_delete_internal(GtkTextBuffer *buffer, int start_char, int end_char)
{
	if (start_char < 0)
		start_char = 0;
	if (end_char > BUF(buffer)->char_len)
		end_char = BUF(buffer)->char_len;
	if (end_char <= start_char)
		return;
	gsize bstart = buffer_char_to_byte(buffer, start_char);
	gsize bend = buffer_char_to_byte(buffer, end_char);
	gsize removed_bytes = bend - bstart;
	memmove(BUF(buffer)->text + bstart, BUF(buffer)->text + bend, BUF(buffer)->byte_len - bend);
	BUF(buffer)->byte_len -= removed_bytes;
	BUF(buffer)->char_len -= (end_char - start_char);
	BUF(buffer)->text[BUF(buffer)->byte_len] = '\0';
	buffer_adjust_marks_delete(buffer, start_char, end_char);
	buffer_adjust_tag_ranges_delete(buffer, start_char, end_char);
}

static void buffer_recount(GtkTextBuffer *buffer)
{
	BUF(buffer)->byte_len = BUF(buffer)->text ? strlen(BUF(buffer)->text) : 0;
	BUF(buffer)->char_len = BUF(buffer)->text ? count_chars_bytes(BUF(buffer)->text, BUF(buffer)->byte_len) : 0;
}

/* ------------------------------------------------------------------ */
/* GtkTextBuffer lifecycle and signals                                 */
/* ------------------------------------------------------------------ */

static void gtk_text_buffer_dispose(GObject *object)
{
	GtkTextBuffer *buffer = GTK_TEXT_BUFFER(object);
	if (BUF(buffer)->marks) {
		for (guint i = 0; i < BUF(buffer)->marks->len; i++) {
			GtkTextMark *mark = g_ptr_array_index(BUF(buffer)->marks, i);
			if (mark) {
				mark->buffer = NULL;
				mark->deleted = TRUE;
			}
		}
		for (guint i = 0; i < BUF(buffer)->marks->len; i++) {
			GtkTextMark *mark = g_ptr_array_index(BUF(buffer)->marks, i);
			if (mark)
				g_object_unref(mark);
		}
		g_ptr_array_free(BUF(buffer)->marks, TRUE);
		BUF(buffer)->marks = NULL;
	}
	BUF(buffer)->insert_mark = NULL;
	BUF(buffer)->selection_mark = NULL;
	if (BUF(buffer)->tag_table) {
		g_object_unref(BUF(buffer)->tag_table);
		BUF(buffer)->tag_table = NULL;
	}
	if (BUF(buffer)->tag_ranges) {
		g_ptr_array_free(BUF(buffer)->tag_ranges, TRUE);
		BUF(buffer)->tag_ranges = NULL;
	}
	g_free(BUF(buffer)->tag_prefix_max);
	BUF(buffer)->tag_prefix_max = NULL;
	g_free(BUF(buffer)->text);
	BUF(buffer)->text = NULL;
	BUF(buffer)->byte_len = 0;
	BUF(buffer)->char_len = 0;
	G_OBJECT_CLASS(gtk_text_buffer_parent_class)->dispose(object);
}

static void gtk_text_buffer_set_property(GObject *object, guint prop_id, const GValue *value,
					 GParamSpec *pspec)
{
	GtkTextBuffer *buffer = GTK_TEXT_BUFFER(object);
	(void)pspec;
	if (prop_id == 3) {
		const char *text = g_value_get_string(value);
		gtk_text_buffer_set_text(buffer, text ? text : "", -1);
	} else if (prop_id == 4) {
		BUF(buffer)->enable_undo = g_value_get_boolean(value);
	} else {
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
	}
}

static void gtk_text_buffer_get_property(GObject *object, guint prop_id, GValue *value,
					 GParamSpec *pspec)
{
	GtkTextBuffer *buffer = GTK_TEXT_BUFFER(object);
	(void)pspec;
	switch (prop_id) {
	case 1: /* cursor-position */
		g_value_set_int(value, BUF(buffer)->insert_mark ?
				       BUF(buffer)->insert_mark->offset : 0);
		break;
	case 2: /* has-selection */
		g_value_set_boolean(value, gtk_text_buffer_get_has_selection(buffer));
		break;
	case 3: /* text */
		g_value_set_string(value, BUF(buffer)->text ? BUF(buffer)->text : "");
		break;
	case 4: /* enable-undo */
		g_value_set_boolean(value, BUF(buffer)->enable_undo);
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
		break;
	}
}

static void gtk_text_buffer_class_init(GtkTextBufferClass *klass)
{
	G_OBJECT_CLASS(klass)->dispose = gtk_text_buffer_dispose;
	G_OBJECT_CLASS(klass)->get_property = gtk_text_buffer_get_property;
	G_OBJECT_CLASS(klass)->set_property = gtk_text_buffer_set_property;
	klass->insert_text = gtk_text_buffer_real_insert_text;
	klass->delete_range = gtk_text_buffer_real_delete_range;
	g_object_class_install_property(G_OBJECT_CLASS(klass), 1,
		g_param_spec_int("cursor-position", "Cursor position", "Cursor position", 0,
				 G_MAXINT, 0, G_PARAM_READABLE));
	g_object_class_install_property(G_OBJECT_CLASS(klass), 2,
		g_param_spec_boolean("has-selection", "Has selection", "Has selection", FALSE,
				     G_PARAM_READABLE));
	g_object_class_install_property(G_OBJECT_CLASS(klass), 3,
		g_param_spec_string("text", "Text", "Buffer text", "", G_PARAM_READWRITE));
	g_object_class_install_property(G_OBJECT_CLASS(klass), 4,
		g_param_spec_boolean("enable-undo", "Enable undo",
				     "Whether undo support is enabled", TRUE,
				     G_PARAM_READWRITE | G_PARAM_STATIC_NAME |
				     G_PARAM_EXPLICIT_NOTIFY));
	buf_signals[BUF_SIG_CHANGED] =
		g_signal_new("changed", GTK_TYPE_TEXT_BUFFER, G_SIGNAL_RUN_LAST, 0, NULL, NULL, NULL,
			     G_TYPE_NONE, 0);
	buf_signals[BUF_SIG_MODIFIED_CHANGED] =
		g_signal_new("modified-changed", GTK_TYPE_TEXT_BUFFER, G_SIGNAL_RUN_LAST, 0, NULL,
			     NULL, NULL, G_TYPE_NONE, 0);
	buf_signals[BUF_SIG_MARK_SET] =
		g_signal_new("mark-set", GTK_TYPE_TEXT_BUFFER, G_SIGNAL_RUN_LAST, 0, NULL, NULL, NULL,
			     G_TYPE_NONE, 2, G_TYPE_POINTER, G_TYPE_OBJECT);
	buf_signals[BUF_SIG_MARK_DELETED] =
		g_signal_new("mark-deleted", GTK_TYPE_TEXT_BUFFER, G_SIGNAL_RUN_LAST, 0, NULL, NULL,
			     NULL, G_TYPE_NONE, 1, G_TYPE_OBJECT);
}

static void gtk_text_buffer_init(GtkTextBuffer *self)
{
	GtkTextBufferPrivate *priv = buf_priv(self);
	priv->text = g_strdup("");
	priv->byte_len = 0;
	priv->char_len = 0;
	priv->modified = FALSE;
	priv->enable_undo = TRUE;
	priv->tag_table = gtk_text_tag_table_new();
	priv->tag_ranges = g_ptr_array_new_with_free_func(tag_range_free);
	priv->tag_ranges_version = 0;
	priv->marks = g_ptr_array_new();
	GtkTextMark *insert = gtk_text_mark_new("insert", FALSE);
	buffer_attach_mark_internal(self, insert, 0);
	priv->insert_mark = insert;
	g_object_unref(insert);
	GtkTextMark *bound = gtk_text_mark_new("selection_bound", FALSE);
	buffer_attach_mark_internal(self, bound, 0);
	priv->selection_mark = bound;
	g_object_unref(bound);
}

GtkTextBuffer *gtk_text_buffer_new(GtkTextTagTable *table)
{
	GtkTextBuffer *buffer = g_object_new(GTK_TYPE_TEXT_BUFFER, NULL);
	if (table) {
		g_object_unref(BUF(buffer)->tag_table);
		BUF(buffer)->tag_table = g_object_ref(table);
	}
	return buffer;
}

GtkTextTagTable *gtk_text_buffer_get_tag_table(GtkTextBuffer *buffer)
{
	g_return_val_if_fail(GTK_IS_TEXT_BUFFER(buffer), NULL);
	return BUF(buffer)->tag_table;
}

int gtk_text_buffer_get_char_count(GtkTextBuffer *buffer)
{
	g_return_val_if_fail(GTK_IS_TEXT_BUFFER(buffer), 0);
	return BUF(buffer)->char_len;
}

int gtk_text_buffer_get_line_count(GtkTextBuffer *buffer)
{
	g_return_val_if_fail(GTK_IS_TEXT_BUFFER(buffer), 0);
	int lines = 1;
	for (gsize i = 0; i < BUF(buffer)->byte_len; i++)
		if (BUF(buffer)->text[i] == '\n')
			lines++;
	return lines;
}

void gtk_text_buffer_get_start_iter(GtkTextBuffer *buffer, GtkTextIter *iter)
{
	g_return_if_fail(GTK_IS_TEXT_BUFFER(buffer));
	iter_set(iter, buffer, 0);
}

void gtk_text_buffer_get_end_iter(GtkTextBuffer *buffer, GtkTextIter *iter)
{
	g_return_if_fail(GTK_IS_TEXT_BUFFER(buffer));
	iter_set(iter, buffer, BUF(buffer)->char_len);
}

void gtk_text_buffer_get_bounds(GtkTextBuffer *buffer, GtkTextIter *start, GtkTextIter *end)
{
	gtk_text_buffer_get_start_iter(buffer, start);
	gtk_text_buffer_get_end_iter(buffer, end);
}

void gtk_text_buffer_get_iter_at_offset(GtkTextBuffer *buffer, GtkTextIter *iter, int char_offset)
{
	g_return_if_fail(GTK_IS_TEXT_BUFFER(buffer));
	iter_set(iter, buffer, char_offset);
}

gboolean gtk_text_buffer_get_iter_at_line(GtkTextBuffer *buffer, GtkTextIter *iter,
					  int line_number)
{
	g_return_val_if_fail(GTK_IS_TEXT_BUFFER(buffer), FALSE);
	int lines = gtk_text_buffer_get_line_count(buffer);
	if (line_number < 0 || line_number >= lines) {
		iter_set(iter, buffer, BUF(buffer)->char_len);
		return FALSE;
	}
	iter_set(iter, buffer, buffer_line_start(buffer, line_number));
	return TRUE;
}

gboolean gtk_text_buffer_get_iter_at_line_offset(GtkTextBuffer *buffer, GtkTextIter *iter,
						 int line_number, int char_offset)
{
	g_return_val_if_fail(GTK_IS_TEXT_BUFFER(buffer), FALSE);
	int lines = gtk_text_buffer_get_line_count(buffer);
	if (line_number < 0 || line_number >= lines) {
		iter_set(iter, buffer, BUF(buffer)->char_len);
		return FALSE;
	}
	int start = buffer_line_start(buffer, line_number);
	int end = buffer_line_end(buffer, line_number);
	int max_offset = end - start;
	if (char_offset < 0)
		char_offset = 0;
	if (char_offset > max_offset) {
		iter_set(iter, buffer, end);
		return FALSE;
	}
	iter_set(iter, buffer, start + char_offset);
	return TRUE;
}

gboolean gtk_text_buffer_get_iter_at_line_index(GtkTextBuffer *buffer, GtkTextIter *iter,
						int line_number, int byte_index)
{
	g_return_val_if_fail(GTK_IS_TEXT_BUFFER(buffer), FALSE);
	int lines = gtk_text_buffer_get_line_count(buffer);
	if (line_number < 0 || line_number >= lines) {
		iter_set(iter, buffer, BUF(buffer)->char_len);
		return FALSE;
	}
	int start = buffer_line_start(buffer, line_number);
	int end = buffer_line_end(buffer, line_number);
	gsize bstart = buffer_char_to_byte(buffer, start);
	gsize bend = buffer_char_to_byte(buffer, end);
	if (byte_index < 0)
		byte_index = 0;
	if ((gsize)byte_index > bend - bstart) {
		iter_set(iter, buffer, end);
		return FALSE;
	}
	gsize target = bstart + (gsize)byte_index;
	/* Convert byte offset back to character offset. */
	int chars = 0;
	gsize pos = bstart;
	while (pos < target && pos < BUF(buffer)->byte_len) {
		pos = utf8_next_byte(BUF(buffer)->text, pos, BUF(buffer)->byte_len);
		chars++;
	}
	iter_set(iter, buffer, start + chars);
	return pos == target;
}

void gtk_text_buffer_get_iter_at_mark(GtkTextBuffer *buffer, GtkTextIter *iter, GtkTextMark *mark)
{
	g_return_if_fail(GTK_IS_TEXT_BUFFER(buffer));
	if (!mark) {
		iter_set(iter, buffer, 0);
		return;
	}
	iter_set(iter, buffer, mark->offset);
}

char *gtk_text_buffer_get_text(GtkTextBuffer *buffer, const GtkTextIter *start,
			       const GtkTextIter *end, gboolean include_hidden_chars)
{
	(void)include_hidden_chars;
	g_return_val_if_fail(GTK_IS_TEXT_BUFFER(buffer), NULL);
	int s = start ? iter_offset(start) : 0;
	int e = end ? iter_offset(end) : BUF(buffer)->char_len;
	if (e < s) {
		int tmp = s;
		s = e;
		e = tmp;
	}
	gsize bs = buffer_char_to_byte(buffer, s);
	gsize be = buffer_char_to_byte(buffer, e);
	return g_strndup(BUF(buffer)->text + bs, be - bs);
}

char *gtk_text_buffer_get_slice(GtkTextBuffer *buffer, const GtkTextIter *start,
				const GtkTextIter *end, gboolean include_hidden_chars)
{
	return gtk_text_buffer_get_text(buffer, start, end, include_hidden_chars);
}

void gtk_text_buffer_set_text(GtkTextBuffer *buffer, const char *text, int len)
{
	g_return_if_fail(GTK_IS_TEXT_BUFFER(buffer));
	if (!text)
		text = "";
	if (len < 0)
		len = (int)strlen(text);
	if (len > (int)strlen(text))
		len = (int)strlen(text);
	char *new_text = g_strndup(text, (gsize)len);
	g_free(BUF(buffer)->text);
	BUF(buffer)->text = new_text;
	buffer_recount(buffer);
	buffer_clear_tag_ranges(buffer);
	if (BUF(buffer)->insert_mark) {
		BUF(buffer)->insert_mark->offset = BUF(buffer)->char_len;
		buffer_emit_mark_set(buffer, BUF(buffer)->insert_mark);
	}
	if (BUF(buffer)->selection_mark) {
		BUF(buffer)->selection_mark->offset = BUF(buffer)->char_len;
		buffer_emit_mark_set(buffer, BUF(buffer)->selection_mark);
	}
	gtk_text_buffer_set_modified(buffer, TRUE);
	buffer_emit_changed(buffer);
}

static void gtk_text_buffer_real_insert_text(GtkTextBuffer *buffer, GtkTextIter *iter,
					     char *text, int len)
{
	if (!text)
		return;
	if (len < 0)
		len = (int)strlen(text);
	int pos = iter ? iter_offset(iter) :
			 (BUF(buffer)->insert_mark ? BUF(buffer)->insert_mark->offset : 0);
	int new_end = buffer_insert_internal(buffer, pos, text, len);
	if (iter)
		iter_set(iter, buffer, new_end);
	gtk_text_buffer_set_modified(buffer, TRUE);
	buffer_emit_changed(buffer);
}

void gtk_text_buffer_insert(GtkTextBuffer *buffer, GtkTextIter *iter, const char *text, int len)
{
	g_return_if_fail(GTK_IS_TEXT_BUFFER(buffer));
	GtkTextBufferClass *klass = GTK_TEXT_BUFFER_GET_CLASS(buffer);
	if (klass && klass->insert_text)
		klass->insert_text(buffer, iter, (char *)text, len);
}

GtkTextTag *gtk_text_buffer_create_tag(GtkTextBuffer *buffer, const char *tag_name,
				       const char *first_property_name, ...)
{
	g_return_val_if_fail(GTK_IS_TEXT_BUFFER(buffer), NULL);
	GtkTextTag *tag = gtk_text_tag_new(tag_name);
	va_list args;
	va_start(args, first_property_name);
	const char *prop = first_property_name;
	while (prop) {
		if (strcmp(prop, "weight") == 0) {
			tag->weight = va_arg(args, int);
			tag->weight_set = TRUE;
		} else if (strcmp(prop, "style") == 0) {
			tag->style = va_arg(args, int);
			tag->style_set = TRUE;
		} else if (strcmp(prop, "underline") == 0) {
			tag->underline = va_arg(args, int);
			tag->underline_set = TRUE;
		} else if (strcmp(prop, "strikethrough") == 0) {
			tag->strikethrough = va_arg(args, int) != 0;
			tag->strikethrough_set = TRUE;
		} else if (strcmp(prop, "size") == 0) {
			tag->size = va_arg(args, int);
			tag->size_set = TRUE;
		} else if (strcmp(prop, "scale") == 0) {
			tag->scale = va_arg(args, double);
			tag->scale_set = TRUE;
		} else if (strcmp(prop, "foreground") == 0) {
			tag_set_foreground(tag, va_arg(args, const char *));
		} else if (strcmp(prop, "background") == 0) {
			tag_set_background(tag, va_arg(args, const char *));
		} else if (strcmp(prop, "family") == 0) {
			g_free(tag->family);
			tag->family = g_strdup(va_arg(args, const char *));
		} else if (strcmp(prop, "foreground-set") == 0) {
			tag->foreground_set = va_arg(args, int) != 0;
		} else if (strcmp(prop, "background-set") == 0) {
			tag->background_set = va_arg(args, int) != 0;
		} else if (strcmp(prop, "weight-set") == 0) {
			tag->weight_set = va_arg(args, int) != 0;
		} else if (strcmp(prop, "style-set") == 0) {
			tag->style_set = va_arg(args, int) != 0;
		} else if (strcmp(prop, "underline-set") == 0) {
			tag->underline_set = va_arg(args, int) != 0;
		} else if (strcmp(prop, "strikethrough-set") == 0) {
			tag->strikethrough_set = va_arg(args, int) != 0;
		} else if (strcmp(prop, "scale-set") == 0) {
			tag->scale_set = va_arg(args, int) != 0;
		} else if (strcmp(prop, "size-set") == 0) {
			tag->size_set = va_arg(args, int) != 0;
		} else {
			break;
		}
		prop = va_arg(args, const char *);
	}
	va_end(args);
	gtk_text_tag_table_add_internal(BUF(buffer)->tag_table, tag);
	/* The tag table owns the reference; create_tag returns transfer none. */
	g_object_unref(tag);
	return tag;
}

void gtk_text_buffer_apply_tag(GtkTextBuffer *buffer, GtkTextTag *tag,
			       const GtkTextIter *start, const GtkTextIter *end)
{
	g_return_if_fail(GTK_IS_TEXT_BUFFER(buffer));
	g_return_if_fail(tag == NULL || GTK_IS_TEXT_TAG(tag));
	if (!tag || !start || !end)
		return;
	int s = iter_offset(start);
	int e = iter_offset(end);
	if (e < s) {
		int t = s;
		s = e;
		e = t;
	}
	tag_range_add(buffer, tag, s, e);
}

void gtk_text_buffer_apply_tag_by_name(GtkTextBuffer *buffer, const char *name,
				       const GtkTextIter *start, const GtkTextIter *end)
{
	g_return_if_fail(GTK_IS_TEXT_BUFFER(buffer));
	GtkTextTagTable *table = gtk_text_buffer_get_tag_table(buffer);
	GtkTextTag *tag = gtk_text_tag_table_lookup(table, name);
	if (tag)
		gtk_text_buffer_apply_tag(buffer, tag, start, end);
}

void gtk_text_buffer_remove_tag(GtkTextBuffer *buffer, GtkTextTag *tag,
				const GtkTextIter *start, const GtkTextIter *end)
{
	g_return_if_fail(GTK_IS_TEXT_BUFFER(buffer));
	g_return_if_fail(tag == NULL || GTK_IS_TEXT_TAG(tag));
	if (!tag || !start || !end)
		return;
	int s = iter_offset(start);
	int e = iter_offset(end);
	if (e < s) {
		int t = s;
		s = e;
		e = t;
	}
	tag_range_remove(buffer, tag, s, e);
}

void gtk_text_buffer_remove_tag_by_name(GtkTextBuffer *buffer, const char *name,
					const GtkTextIter *start, const GtkTextIter *end)
{
	g_return_if_fail(GTK_IS_TEXT_BUFFER(buffer));
	GtkTextTagTable *table = gtk_text_buffer_get_tag_table(buffer);
	GtkTextTag *tag = gtk_text_tag_table_lookup(table, name);
	if (tag)
		gtk_text_buffer_remove_tag(buffer, tag, start, end);
}

void gtk_text_buffer_remove_all_tags(GtkTextBuffer *buffer, const GtkTextIter *start,
				     const GtkTextIter *end)
{
	g_return_if_fail(GTK_IS_TEXT_BUFFER(buffer));
	GtkTextBufferPrivate *priv = BUF(buffer);
	if (!priv->tag_ranges || !start || !end)
		return;
	int s = iter_offset(start);
	int e = iter_offset(end);
	if (e < s) {
		int t = s;
		s = e;
		e = t;
	}
	if (e <= s)
		return;
	for (guint i = 0; i < priv->tag_ranges->len;) {
		DtkTagRange *r = g_ptr_array_index(priv->tag_ranges, i);
		if (r->end <= s || r->start >= e) {
			i++;
			continue;
		}
		if (r->start < s && r->end > e) {
			DtkTagRange *tail = g_new0(DtkTagRange, 1);
			tail->tag = g_object_ref(r->tag);
			tail->start = e;
			tail->end = r->end;
			r->end = s;
			g_ptr_array_add(priv->tag_ranges, tail);
			i++;
			continue;
		}
		if (r->start < s) {
			r->end = s;
			i++;
			continue;
		}
		if (r->end > e) {
			r->start = e;
			i++;
			continue;
		}
		g_ptr_array_remove_index(priv->tag_ranges, i);
	}
	priv->tag_ranges_version++;
}

DTK_PUBLIC const char *dtk_text_buffer_peek_text(GtkTextBuffer *buffer, int *byte_len,
						  int *char_len)
{
	if (!buffer || !GTK_IS_TEXT_BUFFER(buffer))
		return NULL;
	GtkTextBufferPrivate *priv = BUF(buffer);
	if (byte_len) *byte_len = (int)priv->byte_len;
	if (char_len) *char_len = priv->char_len;
	return priv->text ? priv->text : "";
}

DTK_PUBLIC guint dtk_text_buffer_collect_tag_ranges(GtkTextBuffer *buffer, int start, int end,
					 GPtrArray *out)
{
	if (!buffer || !GTK_IS_TEXT_BUFFER(buffer) || !out)
		return 0;
	GtkTextBufferPrivate *priv = BUF(buffer);
	if (!priv->tag_ranges || priv->tag_ranges->len == 0 || end <= start)
		return 0;
	guint count = 0;
	guint i = buffer_first_overlap_index(buffer, start);
	while (i < priv->tag_ranges->len) {
		DtkTagRange *r = g_ptr_array_index(priv->tag_ranges, i);
		if (r->start >= end)
			break;
		if (r->end > start) {
			g_ptr_array_add(out, r);
			count++;
		}
		i++;
	}
	return count;
}

gboolean gtk_text_iter_has_tag(const GtkTextIter *iter, GtkTextTag *tag)
{
	if (!iter || !tag || !GTK_IS_TEXT_TAG(tag))
		return FALSE;
	GtkTextBuffer *buffer = iter_buffer(iter);
	if (!buffer)
		return FALSE;
	GtkTextBufferPrivate *priv = BUF(buffer);
	if (!priv->tag_ranges)
		return FALSE;
	int offset = iter_offset(iter);
	guint i = buffer_first_overlap_index(buffer, offset);
	while (i < priv->tag_ranges->len) {
		DtkTagRange *r = g_ptr_array_index(priv->tag_ranges, i);
		if (r->start > offset)
			break;
		if (r->tag == tag && r->start <= offset && offset < r->end)
			return TRUE;
		i++;
	}
	return FALSE;
}

GSList *gtk_text_iter_get_tags(const GtkTextIter *iter)
{
	GSList *list = NULL;
	if (!iter)
		return NULL;
	GtkTextBuffer *buffer = iter_buffer(iter);
	if (!buffer)
		return NULL;
	GtkTextBufferPrivate *priv = BUF(buffer);
	if (!priv->tag_ranges)
		return NULL;
	int offset = iter_offset(iter);
	guint i = buffer_first_overlap_index(buffer, offset);
	while (i < priv->tag_ranges->len) {
		DtkTagRange *r = g_ptr_array_index(priv->tag_ranges, i);
		if (r->start > offset)
			break;
		if (r->start <= offset && offset < r->end) {
			GSList *found = g_slist_find(list, r->tag);
			if (!found)
				list = g_slist_prepend(list, r->tag);
		}
		i++;
	}
	return list;
}

void gtk_text_buffer_insert_with_tags(GtkTextBuffer *buffer, GtkTextIter *iter,
				      const char *text, int len, GtkTextTag *first_tag, ...)
{
	g_return_if_fail(GTK_IS_TEXT_BUFFER(buffer));
	GtkTextIter start;
	int start_off = iter ? iter_offset(iter) : (BUF(buffer)->insert_mark ?
						     BUF(buffer)->insert_mark->offset : 0);
	gtk_text_buffer_insert(buffer, iter, text, len);
	int end_off = iter ? iter_offset(iter) : start_off;
	iter_set(&start, buffer, start_off);
	GtkTextIter end;
	iter_set(&end, buffer, end_off);
	va_list args;
	va_start(args, first_tag);
	GtkTextTag *tag = first_tag;
	while (tag) {
		gtk_text_buffer_apply_tag(buffer, tag, &start, &end);
		tag = va_arg(args, GtkTextTag *);
	}
	va_end(args);
}

void gtk_text_buffer_begin_user_action(GtkTextBuffer *buffer)
{
	g_return_if_fail(GTK_IS_TEXT_BUFFER(buffer));
	BUF(buffer)->user_action_depth++;
}

void gtk_text_buffer_end_user_action(GtkTextBuffer *buffer)
{
	g_return_if_fail(GTK_IS_TEXT_BUFFER(buffer));
	if (BUF(buffer)->user_action_depth > 0)
		BUF(buffer)->user_action_depth--;
}

gboolean gtk_text_buffer_delete_selection(GtkTextBuffer *buffer, gboolean interactive,
					  gboolean default_editable)
{
	g_return_val_if_fail(GTK_IS_TEXT_BUFFER(buffer), FALSE);
	if (!gtk_text_buffer_get_has_selection(buffer))
		return FALSE;
	if (interactive && !default_editable)
		return FALSE;
	int a = BUF(buffer)->insert_mark->offset;
	int b = BUF(buffer)->selection_mark->offset;
	int start = a < b ? a : b;
	int end = a < b ? b : a;
	buffer_delete_internal(buffer, start, end);
	if (BUF(buffer)->insert_mark)
		BUF(buffer)->insert_mark->offset = start;
	if (BUF(buffer)->selection_mark)
		BUF(buffer)->selection_mark->offset = start;
	gtk_text_buffer_set_modified(buffer, TRUE);
	buffer_emit_changed(buffer);
	return TRUE;
}

void gtk_text_buffer_insert_at_cursor(GtkTextBuffer *buffer, const char *text, int len)
{
	g_return_if_fail(GTK_IS_TEXT_BUFFER(buffer));
	if (!text)
		return;
	int pos = BUF(buffer)->insert_mark ? BUF(buffer)->insert_mark->offset : 0;
	GtkTextIter iter;
	iter_set(&iter, buffer, pos);
	gtk_text_buffer_insert(buffer, &iter, text, len);
}

gboolean gtk_text_buffer_insert_interactive(GtkTextBuffer *buffer, GtkTextIter *iter,
					    const char *text, int len,
					    gboolean default_editable)
{
	g_return_val_if_fail(GTK_IS_TEXT_BUFFER(buffer), FALSE);
	if (!default_editable)
		return FALSE;
	gtk_text_buffer_insert(buffer, iter, text, len);
	return TRUE;
}

gboolean gtk_text_buffer_insert_interactive_at_cursor(GtkTextBuffer *buffer, const char *text,
						      int len, gboolean default_editable)
{
	g_return_val_if_fail(GTK_IS_TEXT_BUFFER(buffer), FALSE);
	if (!default_editable)
		return FALSE;
	gtk_text_buffer_insert_at_cursor(buffer, text, len);
	return TRUE;
}

static void gtk_text_buffer_real_delete_range(GtkTextBuffer *buffer, GtkTextIter *start,
					      GtkTextIter *end)
{
	int s = start ? iter_offset(start) :
			(BUF(buffer)->insert_mark ? BUF(buffer)->insert_mark->offset : 0);
	int e = end ? iter_offset(end) : s;
	if (e < s) {
		int tmp = s;
		s = e;
		e = tmp;
	}
	if (e <= s)
		return;
	buffer_delete_internal(buffer, s, e);
	if (start)
		iter_set(start, buffer, s);
	if (end)
		iter_set(end, buffer, s);
	if (BUF(buffer)->insert_mark)
		BUF(buffer)->insert_mark->offset =
			BUF(buffer)->insert_mark->offset > BUF(buffer)->char_len ? BUF(buffer)->char_len :
									       BUF(buffer)->insert_mark->offset;
	if (BUF(buffer)->selection_mark)
		BUF(buffer)->selection_mark->offset = BUF(buffer)->selection_mark->offset > BUF(buffer)->char_len ?
							 BUF(buffer)->char_len :
							 BUF(buffer)->selection_mark->offset;
	gtk_text_buffer_set_modified(buffer, TRUE);
	buffer_emit_changed(buffer);
}

void gtk_text_buffer_delete(GtkTextBuffer *buffer, GtkTextIter *start, GtkTextIter *end)
{
	g_return_if_fail(GTK_IS_TEXT_BUFFER(buffer));
	GtkTextBufferClass *klass = GTK_TEXT_BUFFER_GET_CLASS(buffer);
	if (klass && klass->delete_range)
		klass->delete_range(buffer, start, end);
}

gboolean gtk_text_buffer_delete_interactive(GtkTextBuffer *buffer, GtkTextIter *start_iter,
					    GtkTextIter *end_iter, gboolean default_editable)
{
	g_return_val_if_fail(GTK_IS_TEXT_BUFFER(buffer), FALSE);
	if (!default_editable)
		return FALSE;
	if (!start_iter || !end_iter)
		return FALSE;
	int s = iter_offset(start_iter);
	int e = iter_offset(end_iter);
	if (s == e)
		return FALSE;
	gtk_text_buffer_delete(buffer, start_iter, end_iter);
	return TRUE;
}

gboolean gtk_text_buffer_backspace(GtkTextBuffer *buffer, GtkTextIter *iter, gboolean interactive,
				   gboolean default_editable)
{
	g_return_val_if_fail(GTK_IS_TEXT_BUFFER(buffer), FALSE);
	if (!iter)
		return FALSE;
	if (interactive && !default_editable)
		return FALSE;
	int offset = iter_offset(iter);
	if (offset <= 0)
		return FALSE;
	GtkTextIter start, end;
	iter_set(&start, buffer, offset - 1);
	iter_set(&end, buffer, offset);
	gtk_text_buffer_delete(buffer, &start, &end);
	iter_set(iter, buffer, offset - 1);
	return TRUE;
}

GtkTextMark *gtk_text_buffer_create_mark(GtkTextBuffer *buffer, const char *mark_name,
					 const GtkTextIter *where, gboolean left_gravity)
{
	g_return_val_if_fail(GTK_IS_TEXT_BUFFER(buffer), NULL);
	GtkTextMark *mark = g_object_new(GTK_TYPE_TEXT_MARK, NULL);
	mark->name = mark_name ? g_strdup(mark_name) : NULL;
	mark->left_gravity = left_gravity != FALSE;
	mark->visible = TRUE;
	int offset = where ? iter_offset(where) :
			     (BUF(buffer)->insert_mark ? BUF(buffer)->insert_mark->offset : 0);
	buffer_attach_mark_internal(buffer, mark, offset);
	g_object_unref(mark); /* buffer owns the reference */
	buffer_emit_mark_set(buffer, mark);
	return mark;
}

void gtk_text_buffer_add_mark(GtkTextBuffer *buffer, GtkTextMark *mark, const GtkTextIter *where)
{
	g_return_if_fail(GTK_IS_TEXT_BUFFER(buffer));
	g_return_if_fail(GTK_IS_TEXT_MARK(mark));
	if (mark->buffer)
		return;
	int offset = where ? iter_offset(where) :
			     (BUF(buffer)->insert_mark ? BUF(buffer)->insert_mark->offset : 0);
	buffer_attach_mark_internal(buffer, mark, offset);
	buffer_emit_mark_set(buffer, mark);
}

GtkTextMark *gtk_text_buffer_get_mark(GtkTextBuffer *buffer, const char *name)
{
	g_return_val_if_fail(GTK_IS_TEXT_BUFFER(buffer), NULL);
	if (!name || !BUF(buffer)->marks)
		return NULL;
	for (guint i = 0; i < BUF(buffer)->marks->len; i++) {
		GtkTextMark *mark = g_ptr_array_index(BUF(buffer)->marks, i);
		if (mark && !mark->deleted && mark->name && strcmp(mark->name, name) == 0)
			return mark;
	}
	return NULL;
}

GtkTextMark *gtk_text_buffer_get_insert(GtkTextBuffer *buffer)
{
	g_return_val_if_fail(GTK_IS_TEXT_BUFFER(buffer), NULL);
	return BUF(buffer)->insert_mark;
}

GtkTextMark *gtk_text_buffer_get_selection_bound(GtkTextBuffer *buffer)
{
	g_return_val_if_fail(GTK_IS_TEXT_BUFFER(buffer), NULL);
	return BUF(buffer)->selection_mark;
}

void gtk_text_buffer_move_mark(GtkTextBuffer *buffer, GtkTextMark *mark, const GtkTextIter *where)
{
	g_return_if_fail(GTK_IS_TEXT_BUFFER(buffer));
	g_return_if_fail(GTK_IS_TEXT_MARK(mark));
	if (mark->buffer != buffer || mark->deleted)
		return;
	buffer_mark_set_offset(buffer, mark, where ? iter_offset(where) : 0, TRUE);
}

void gtk_text_buffer_delete_mark(GtkTextBuffer *buffer, GtkTextMark *mark)
{
	g_return_if_fail(GTK_IS_TEXT_BUFFER(buffer));
	if (!mark)
		return;
	if (mark->buffer != buffer)
		return;
	if (mark == BUF(buffer)->insert_mark || mark == BUF(buffer)->selection_mark)
		return;
	buffer_detach_mark_internal(buffer, mark);
}

void gtk_text_buffer_move_mark_by_name(GtkTextBuffer *buffer, const char *name,
				       const GtkTextIter *where)
{
	GtkTextMark *mark = gtk_text_buffer_get_mark(buffer, name);
	if (mark)
		gtk_text_buffer_move_mark(buffer, mark, where);
}

void gtk_text_buffer_delete_mark_by_name(GtkTextBuffer *buffer, const char *name)
{
	GtkTextMark *mark = gtk_text_buffer_get_mark(buffer, name);
	if (mark)
		gtk_text_buffer_delete_mark(buffer, mark);
}

gboolean gtk_text_buffer_get_modified(GtkTextBuffer *buffer)
{
	g_return_val_if_fail(GTK_IS_TEXT_BUFFER(buffer), FALSE);
	return BUF(buffer)->modified;
}

void gtk_text_buffer_set_modified(GtkTextBuffer *buffer, gboolean setting)
{
	g_return_if_fail(GTK_IS_TEXT_BUFFER(buffer));
	setting = setting != FALSE;
	if (BUF(buffer)->modified == setting)
		return;
	BUF(buffer)->modified = setting;
	g_signal_emit(buffer, buf_signals[BUF_SIG_MODIFIED_CHANGED], 0);
}

gboolean gtk_text_buffer_get_has_selection(GtkTextBuffer *buffer)
{
	g_return_val_if_fail(GTK_IS_TEXT_BUFFER(buffer), FALSE);
	if (!BUF(buffer)->insert_mark || !BUF(buffer)->selection_mark)
		return FALSE;
	return BUF(buffer)->insert_mark->offset != BUF(buffer)->selection_mark->offset;
}

gboolean gtk_text_buffer_get_selection_bounds(GtkTextBuffer *buffer, GtkTextIter *start,
					      GtkTextIter *end)
{
	g_return_val_if_fail(GTK_IS_TEXT_BUFFER(buffer), FALSE);
	int ins = BUF(buffer)->insert_mark ? BUF(buffer)->insert_mark->offset : 0;
	int bound = BUF(buffer)->selection_mark ? BUF(buffer)->selection_mark->offset : ins;
	if (ins == bound) {
		iter_set(start, buffer, ins);
		iter_set(end, buffer, ins);
		return FALSE;
	}
	int s = ins < bound ? ins : bound;
	int e = ins < bound ? bound : ins;
	iter_set(start, buffer, s);
	iter_set(end, buffer, e);
	return TRUE;
}

void gtk_text_buffer_select_range(GtkTextBuffer *buffer, const GtkTextIter *ins,
				  const GtkTextIter *bound)
{
	g_return_if_fail(GTK_IS_TEXT_BUFFER(buffer));
	int i = ins ? iter_offset(ins) : 0;
	int b = bound ? iter_offset(bound) : i;
	buffer_mark_set_offset(buffer, BUF(buffer)->insert_mark, i, TRUE);
	buffer_mark_set_offset(buffer, BUF(buffer)->selection_mark, b, TRUE);
}

void gtk_text_buffer_place_cursor(GtkTextBuffer *buffer, const GtkTextIter *where)
{
	g_return_if_fail(GTK_IS_TEXT_BUFFER(buffer));
	gtk_text_buffer_select_range(buffer, where, where);
}
