/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK GtkEntry — single-line text entry implementing GtkEditable.
 *
 * Text editing is keyboard-driven (printable characters, Backspace, Delete,
 * cursor navigation, Ctrl+A selection, Enter activation). Pointer clicks
 * focus the widget. Painting uses the computed CSS box/padding contract and
 * falls back to the DtkStyle button tokens.
 */
#include "gtk-private.h"
#include "dtk-pango-private.h"
#include "gtk-keyboard-private.h"
#include "gtk-widgets-private.h"

#include <gtk/gtkentry.h>
#include <gtk/gtkentrybuffer.h>

#include <math.h>
#include <string.h>

typedef struct {
	char *text;
	char *placeholder;
	int max_length;
	int width_chars;
	int max_width_chars;
	gboolean visibility;
	gboolean editable;
	gboolean enable_undo;
	gboolean has_frame;
	gboolean activates_default;
	float alignment;
	int input_hints;
	int input_purpose;
	gboolean enable_emoji_completion;
	GMenuModel *extra_menu; /* owned */
	int cursor;    /* byte offset into text, always on a UTF-8 boundary */
	int sel_start; /* byte offset, -1 when no selection */
	int sel_end;
	GtkEntryBuffer *buffer; /* owned */
	gulong buffer_changed_handler;
	gboolean buffer_syncing;
	PangoAttrList *attributes; /* owned boxed copy */
} GtkEntryPrivate;

static void gtk_entry_editable_init(GtkEditableInterface *iface);

G_DEFINE_TYPE_WITH_CODE(GtkEntry, gtk_entry, GTK_TYPE_WIDGET,
			      G_ADD_PRIVATE(GtkEntry)
			      G_IMPLEMENT_INTERFACE(GTK_TYPE_EDITABLE,
						    gtk_entry_editable_init))

typedef enum {
	PROP_ENTRY_0 = 500,
	PROP_ENTRY_TEXT,
	PROP_ENTRY_PLACEHOLDER,
	PROP_ENTRY_MAX_LENGTH,
	PROP_ENTRY_VISIBILITY,
	PROP_ENTRY_EDITABLE,
	PROP_ENTRY_ALIGNMENT,
	PROP_ENTRY_HAS_FRAME,
	PROP_ENTRY_ACTIVATES_DEFAULT,
	PROP_ENTRY_WIDTH_CHARS,
	PROP_ENTRY_MAX_WIDTH_CHARS,
	PROP_ENTRY_INPUT_HINTS,
	PROP_ENTRY_BUFFER,
	PROP_ENTRY_ATTRIBUTES,
	PROP_ENTRY_INPUT_PURPOSE,
	PROP_ENTRY_EXTRA_MENU,
	PROP_ENTRY_ENABLE_EMOJI_COMPLETION,
	PROP_ENTRY_XALIGN,
	PROP_ENTRY_ENABLE_UNDO,
	PROP_ENTRY_INPUT_INTERCEPTOR,
	PROP_ENTRY_CURSOR_POSITION,
	PROP_ENTRY_SELECTION_BOUND,
	PROP_ENTRY_COMPLETE_TEXT,
	N_ENTRY_PROPS
} EntryProp;

enum {
	SIG_ENTRY_CHANGED,
	SIG_ENTRY_ACTIVATE,
	N_ENTRY_SIGNALS
};

static GParamSpec *entry_props[N_ENTRY_PROPS];
static guint entry_signals[N_ENTRY_SIGNALS];

static GtkEntryPrivate *entry_priv(GtkEntry *self)
{
	return g_type_instance_get_private((GTypeInstance *)self, GTK_TYPE_ENTRY);
}

/* ------------------------------------------------------------------ */
/* UTF-8 helpers                                                       */
/* ------------------------------------------------------------------ */

static gboolean utf8_is_cont(unsigned char c)
{
	return (c & 0xc0) == 0x80;
}

static int utf8_prev(const char *s, int pos)
{
	if (!s || pos <= 0)
		return 0;
	pos--;
	while (pos > 0 && utf8_is_cont((unsigned char)s[pos]))
		pos--;
	return pos;
}

static int utf8_next(const char *s, int len, int pos)
{
	if (!s || pos >= len)
		return len;
	pos++;
	while (pos < len && utf8_is_cont((unsigned char)s[pos]))
		pos++;
	return pos;
}

static int utf8_clamp_boundary(const char *s, int len, int pos, gboolean downward)
{
	if (pos <= 0)
		return 0;
	if (pos >= len)
		return len;
	if (!utf8_is_cont((unsigned char)s[pos]))
		return pos;
	if (downward) {
		while (pos > 0 && utf8_is_cont((unsigned char)s[pos]))
			pos--;
	} else {
		while (pos < len && utf8_is_cont((unsigned char)s[pos]))
			pos++;
	}
	return pos;
}

static int utf8_count_chars(const char *s, int len)
{
	int count = 0;
	int pos = 0;
	while (pos < len) {
		pos = utf8_next(s, len, pos);
		count++;
	}
	return count;
}

static int utf8_prefix_chars(const char *s, int byte_len)
{
	return utf8_count_chars(s, byte_len);
}

static int utf8_encode(gunichar ch, char out[5])
{
	if (ch < 0x80) {
		out[0] = (char)ch;
		return 1;
	}
	if (ch < 0x800) {
		out[0] = (char)(0xc0 | (ch >> 6));
		out[1] = (char)(0x80 | (ch & 0x3f));
		return 2;
	}
	if (ch < 0x10000) {
		out[0] = (char)(0xe0 | (ch >> 12));
		out[1] = (char)(0x80 | ((ch >> 6) & 0x3f));
		out[2] = (char)(0x80 | (ch & 0x3f));
		return 3;
	}
	if (ch <= 0x10ffff) {
		out[0] = (char)(0xf0 | (ch >> 18));
		out[1] = (char)(0x80 | ((ch >> 12) & 0x3f));
		out[2] = (char)(0x80 | ((ch >> 6) & 0x3f));
		out[3] = (char)(0x80 | (ch & 0x3f));
		return 4;
	}
	return 0;
}

static int utf8_limit_chars(const char *s, int len, int max_chars)
{
	int pos = 0;
	int chars = 0;
	while (pos < len && chars < max_chars) {
		pos = utf8_next(s, len, pos);
		chars++;
	}
	return pos;
}

/* ------------------------------------------------------------------ */
/* Text model                                                          */
/* ------------------------------------------------------------------ */

static gboolean entry_has_selection(GtkEntryPrivate *priv)
{
	return priv->sel_start >= 0 && priv->sel_end > priv->sel_start;
}

static void entry_clear_selection(GtkEntryPrivate *priv)
{
	priv->sel_start = -1;
	priv->sel_end = -1;
}

static void entry_notify_editable_position(GtkEntry *self)
{
	g_object_notify_by_pspec(G_OBJECT(self), entry_props[PROP_ENTRY_CURSOR_POSITION]);
	g_object_notify_by_pspec(G_OBJECT(self), entry_props[PROP_ENTRY_SELECTION_BOUND]);
	g_object_notify_by_pspec(G_OBJECT(self), entry_props[PROP_ENTRY_COMPLETE_TEXT]);
}

static void entry_notify_text_changed(GtkEntry *self)
{
	GtkEntryPrivate *priv = entry_priv(self);
	if (priv->buffer && !priv->buffer_syncing) {
		priv->buffer_syncing = TRUE;
		gtk_entry_buffer_set_text(priv->buffer, priv->text ? priv->text : "", -1);
		priv->buffer_syncing = FALSE;
	}
	g_object_notify_by_pspec(G_OBJECT(self), entry_props[PROP_ENTRY_TEXT]);
	g_signal_emit(self, entry_signals[SIG_ENTRY_CHANGED], 0);
	entry_notify_editable_position(self);
	gtk_widget_queue_resize(GTK_WIDGET(self));
	gtk_widget_queue_draw(GTK_WIDGET(self));
}

/* Replace byte range [start,end) with replacement bytes. Returns the end
 * offset of the inserted text. Clamps replacement to max_length. */
static int entry_replace_range(GtkEntry *self, int start, int end, const char *replacement,
			       int replacement_len, gboolean *changed)
{
	GtkEntryPrivate *priv = entry_priv(self);
	const char *old = priv->text ? priv->text : "";
	int old_len = (int)strlen(old);
	if (start < 0)
		start = 0;
	if (start > old_len)
		start = old_len;
	start = utf8_clamp_boundary(old, old_len, start, TRUE);
	if (end < 0 || end > old_len)
		end = old_len;
	if (end < start)
		end = start;
	end = utf8_clamp_boundary(old, old_len, end, TRUE);
	if (!replacement)
		replacement = "";
	if (replacement_len < 0)
		replacement_len = (int)strlen(replacement);
	if (priv->max_length > 0) {
		int removed_chars = utf8_count_chars(old + start, end - start);
		int current_chars = utf8_count_chars(old, old_len);
		int allowed_new = priv->max_length - (current_chars - removed_chars);
		if (allowed_new < 0)
			allowed_new = 0;
		replacement_len = utf8_limit_chars(replacement, replacement_len, allowed_new);
	}
	int prefix_len = start;
	int suffix_len = old_len - end;
	int new_len = prefix_len + replacement_len + suffix_len;
	char *new_text = g_malloc((gsize)new_len + 1);
	memcpy(new_text, old, (gsize)prefix_len);
	memcpy(new_text + prefix_len, replacement, (gsize)replacement_len);
	memcpy(new_text + prefix_len + replacement_len, old + end, (gsize)suffix_len);
	new_text[new_len] = '\0';
	gboolean did_change = strcmp(old, new_text) != 0 ||
			      (priv->text == NULL && new_len > 0);
	g_free(priv->text);
	priv->text = new_text;
	int new_end = prefix_len + replacement_len;
	priv->cursor = new_end;
	entry_clear_selection(priv);
	if (changed)
		*changed = did_change;
	if (did_change)
		entry_notify_text_changed(self);
	return new_end;
}

void gtk_entry_set_text(GtkEntry *entry, const char *text)
{
	g_return_if_fail(GTK_IS_ENTRY(entry));
	GtkEntryPrivate *priv = entry_priv(entry);
	if (!text)
		text = "";
	if (priv->text && strcmp(priv->text, text) == 0) {
		int old_cursor = priv->cursor;
		priv->cursor = (int)strlen(priv->text);
		entry_clear_selection(priv);
		if (old_cursor != priv->cursor)
			entry_notify_editable_position(entry);
		gtk_widget_queue_draw(GTK_WIDGET(entry));
		return;
	}
	int old_len = priv->text ? (int)strlen(priv->text) : 0;
	gboolean changed = FALSE;
	entry_replace_range(entry, 0, old_len, text, -1, &changed);
	if (!changed)
		gtk_widget_queue_draw(GTK_WIDGET(entry));
}

const char *gtk_entry_get_text(GtkEntry *entry)
{
	g_return_val_if_fail(GTK_IS_ENTRY(entry), NULL);
	GtkEntryPrivate *priv = entry_priv(entry);
	return priv->text ? priv->text : "";
}

void gtk_entry_set_placeholder_text(GtkEntry *entry, const char *text)
{
	g_return_if_fail(GTK_IS_ENTRY(entry));
	GtkEntryPrivate *priv = entry_priv(entry);
	if (g_strcmp0(priv->placeholder, text) == 0)
		return;
	g_free(priv->placeholder);
	priv->placeholder = g_strdup(text);
	gtk_widget_queue_resize(GTK_WIDGET(entry));
	gtk_widget_queue_draw(GTK_WIDGET(entry));
}

const char *gtk_entry_get_placeholder_text(GtkEntry *entry)
{
	g_return_val_if_fail(GTK_IS_ENTRY(entry), NULL);
	return entry_priv(entry)->placeholder;
}

void gtk_entry_set_max_length(GtkEntry *entry, int max)
{
	g_return_if_fail(GTK_IS_ENTRY(entry));
	GtkEntryPrivate *priv = entry_priv(entry);
	if (max < 0)
		max = 0;
	if (priv->max_length == max)
		return;
	priv->max_length = max;
	if (max > 0) {
		int len = priv->text ? (int)strlen(priv->text) : 0;
		int keep = utf8_limit_chars(priv->text ? priv->text : "", len, max);
		if (keep < len) {
			char *truncated = g_strndup(priv->text, (gsize)keep);
			gtk_entry_set_text(entry, truncated);
			g_free(truncated);
		}
	}
	g_object_notify_by_pspec(G_OBJECT(entry), entry_props[PROP_ENTRY_MAX_LENGTH]);
}

int gtk_entry_get_max_length(GtkEntry *entry)
{
	g_return_val_if_fail(GTK_IS_ENTRY(entry), 0);
	return entry_priv(entry)->max_length;
}

guint16 gtk_entry_get_text_length(GtkEntry *entry)
{
	g_return_val_if_fail(GTK_IS_ENTRY(entry), 0);
	GtkEntryPrivate *priv = entry_priv(entry);
	return (guint16)utf8_count_chars(priv->text ? priv->text : "",
					 priv->text ? (int)strlen(priv->text) : 0);
}

void gtk_entry_set_visibility(GtkEntry *entry, gboolean visible)
{
	g_return_if_fail(GTK_IS_ENTRY(entry));
	GtkEntryPrivate *priv = entry_priv(entry);
	if (priv->visibility == (visible != FALSE))
		return;
	priv->visibility = visible != FALSE;
	g_object_notify_by_pspec(G_OBJECT(entry), entry_props[PROP_ENTRY_VISIBILITY]);
	gtk_widget_queue_draw(GTK_WIDGET(entry));
}

gboolean gtk_entry_get_visibility(GtkEntry *entry)
{
	g_return_val_if_fail(GTK_IS_ENTRY(entry), FALSE);
	return entry_priv(entry)->visibility;
}

void gtk_entry_set_editable(GtkEntry *entry, gboolean editable)
{
	g_return_if_fail(GTK_IS_ENTRY(entry));
	GtkEntryPrivate *priv = entry_priv(entry);
	if (priv->editable == (editable != FALSE))
		return;
	priv->editable = editable != FALSE;
	g_object_notify_by_pspec(G_OBJECT(entry), entry_props[PROP_ENTRY_EDITABLE]);
	gtk_widget_queue_draw(GTK_WIDGET(entry));
}

gboolean gtk_entry_get_editable(GtkEntry *entry)
{
	g_return_val_if_fail(GTK_IS_ENTRY(entry), FALSE);
	return entry_priv(entry)->editable;
}

void gtk_entry_set_alignment(GtkEntry *entry, float xalign)
{
	g_return_if_fail(GTK_IS_ENTRY(entry));
	GtkEntryPrivate *priv = entry_priv(entry);
	if (xalign < 0.0f)
		xalign = 0.0f;
	if (xalign > 1.0f)
		xalign = 1.0f;
	if (priv->alignment == xalign)
		return;
	priv->alignment = xalign;
	g_object_notify_by_pspec(G_OBJECT(entry), entry_props[PROP_ENTRY_ALIGNMENT]);
	g_object_notify_by_pspec(G_OBJECT(entry), entry_props[PROP_ENTRY_XALIGN]);
	gtk_widget_queue_draw(GTK_WIDGET(entry));
}

float gtk_entry_get_alignment(GtkEntry *entry)
{
	g_return_val_if_fail(GTK_IS_ENTRY(entry), 0.0f);
	return entry_priv(entry)->alignment;
}

void gtk_entry_set_has_frame(GtkEntry *entry, gboolean setting)
{
	g_return_if_fail(GTK_IS_ENTRY(entry));
	GtkEntryPrivate *priv = entry_priv(entry);
	if (priv->has_frame == (setting != FALSE))
		return;
	priv->has_frame = setting != FALSE;
	g_object_notify_by_pspec(G_OBJECT(entry), entry_props[PROP_ENTRY_HAS_FRAME]);
	gtk_widget_queue_draw(GTK_WIDGET(entry));
}

gboolean gtk_entry_get_has_frame(GtkEntry *entry)
{
	g_return_val_if_fail(GTK_IS_ENTRY(entry), FALSE);
	return entry_priv(entry)->has_frame;
}

void gtk_entry_set_activates_default(GtkEntry *entry, gboolean setting)
{
	g_return_if_fail(GTK_IS_ENTRY(entry));
	GtkEntryPrivate *priv = entry_priv(entry);
	priv->activates_default = setting != FALSE;
	g_object_notify_by_pspec(G_OBJECT(entry), entry_props[PROP_ENTRY_ACTIVATES_DEFAULT]);
}

gboolean gtk_entry_get_activates_default(GtkEntry *entry)
{
	g_return_val_if_fail(GTK_IS_ENTRY(entry), FALSE);
	return entry_priv(entry)->activates_default;
}

void gtk_entry_set_width_chars(GtkEntry *entry, int n_chars)
{
	g_return_if_fail(GTK_IS_ENTRY(entry));
	GtkEntryPrivate *priv = entry_priv(entry);
	if (priv->width_chars == n_chars)
		return;
	priv->width_chars = n_chars;
	g_object_notify_by_pspec(G_OBJECT(entry), entry_props[PROP_ENTRY_WIDTH_CHARS]);
	gtk_widget_queue_resize(GTK_WIDGET(entry));
}

int gtk_entry_get_width_chars(GtkEntry *entry)
{
	g_return_val_if_fail(GTK_IS_ENTRY(entry), -1);
	return entry_priv(entry)->width_chars;
}

void gtk_entry_set_max_width_chars(GtkEntry *entry, int n_chars)
{
	g_return_if_fail(GTK_IS_ENTRY(entry));
	GtkEntryPrivate *priv = entry_priv(entry);
	if (priv->max_width_chars == n_chars)
		return;
	priv->max_width_chars = n_chars;
	g_object_notify_by_pspec(G_OBJECT(entry), entry_props[PROP_ENTRY_MAX_WIDTH_CHARS]);
	gtk_widget_queue_resize(GTK_WIDGET(entry));
}

int gtk_entry_get_max_width_chars(GtkEntry *entry)
{
	g_return_val_if_fail(GTK_IS_ENTRY(entry), -1);
	return entry_priv(entry)->max_width_chars;
}

/* ------------------------------------------------------------------ */
/* Properties                                                          */
/* ------------------------------------------------------------------ */

static void entry_buffer_changed(GtkEntryBuffer *buffer, gpointer data)
{
	GtkEntry *self = GTK_ENTRY(data);
	GtkEntryPrivate *priv = entry_priv(self);
	if (priv->buffer_syncing || priv->buffer != buffer)
		return;
	const char *text = gtk_entry_buffer_get_text(buffer);
	const char *old = priv->text ? priv->text : "";
	if (strcmp(old, text) == 0)
		return;
	priv->buffer_syncing = TRUE;
	gtk_entry_set_text(self, text);
	priv->buffer_syncing = FALSE;
}

static void entry_set_buffer(GtkEntry *self, GtkEntryBuffer *buffer)
{
	GtkEntryPrivate *priv = entry_priv(self);
	if (priv->buffer == buffer)
		return;
	g_clear_object(&priv->extra_menu);
	if (priv->buffer) {
		if (priv->buffer_changed_handler)
			g_signal_handler_disconnect(priv->buffer,
						    priv->buffer_changed_handler);
		priv->buffer_changed_handler = 0;
		g_clear_object(&priv->buffer);
	}
	priv->buffer = buffer ? g_object_ref(buffer) : NULL;
	if (priv->buffer) {
		priv->buffer_changed_handler = g_signal_connect(priv->buffer, "changed",
							       G_CALLBACK(entry_buffer_changed), self);
		priv->buffer_syncing = TRUE;
		gtk_entry_set_text(self, gtk_entry_buffer_get_text(priv->buffer));
		priv->buffer_syncing = FALSE;
	}
	g_object_notify_by_pspec(G_OBJECT(self), entry_props[PROP_ENTRY_BUFFER]);
}

static void gtk_entry_set_property(GObject *object, guint prop_id, const GValue *value,
				   GParamSpec *pspec)
{
	GtkEntry *entry = GTK_ENTRY(object);
	GtkEntryPrivate *priv = entry_priv(entry);
	switch (prop_id) {
	case PROP_ENTRY_TEXT:
		gtk_entry_set_text(entry, g_value_get_string(value));
		break;
	case PROP_ENTRY_PLACEHOLDER:
		gtk_entry_set_placeholder_text(entry, g_value_get_string(value));
		break;
	case PROP_ENTRY_MAX_LENGTH:
		gtk_entry_set_max_length(entry, g_value_get_int(value));
		break;
	case PROP_ENTRY_VISIBILITY:
		gtk_entry_set_visibility(entry, g_value_get_boolean(value));
		break;
	case PROP_ENTRY_EDITABLE:
		gtk_entry_set_editable(entry, g_value_get_boolean(value));
		break;
	case PROP_ENTRY_ALIGNMENT:
		gtk_entry_set_alignment(entry, g_value_get_float(value));
		break;
	case PROP_ENTRY_HAS_FRAME:
		gtk_entry_set_has_frame(entry, g_value_get_boolean(value));
		break;
	case PROP_ENTRY_ACTIVATES_DEFAULT:
		gtk_entry_set_activates_default(entry, g_value_get_boolean(value));
		break;
	case PROP_ENTRY_WIDTH_CHARS:
		gtk_entry_set_width_chars(entry, g_value_get_int(value));
		break;
	case PROP_ENTRY_MAX_WIDTH_CHARS:
		gtk_entry_set_max_width_chars(entry, g_value_get_int(value));
		break;
	case PROP_ENTRY_INPUT_HINTS:
		gtk_entry_set_input_hints(entry, g_value_get_flags(value));
		break;
	case PROP_ENTRY_INPUT_PURPOSE:
		gtk_entry_set_input_purpose(entry, g_value_get_enum(value));
		break;
	case PROP_ENTRY_EXTRA_MENU:
		gtk_entry_set_extra_menu(entry, g_value_get_object(value));
		break;
	case PROP_ENTRY_ENABLE_EMOJI_COMPLETION:
		gtk_entry_set_enable_emoji_completion(entry, g_value_get_boolean(value));
		break;
	case PROP_ENTRY_BUFFER:
		entry_set_buffer(entry, g_value_get_object(value));
		break;
	case PROP_ENTRY_ATTRIBUTES: {
		PangoAttrList *attrs = g_value_get_boxed(value);
		if (attrs) {
			PangoAttrList *copy = g_boxed_copy(G_VALUE_TYPE(value), attrs);
			gtk_entry_set_attributes(entry, copy);
			g_boxed_free(G_VALUE_TYPE(value), copy);
		} else {
			gtk_entry_set_attributes(entry, NULL);
		}
		break;
	}
	case PROP_ENTRY_XALIGN:
		gtk_entry_set_alignment(entry, g_value_get_float(value));
		break;
	case PROP_ENTRY_ENABLE_UNDO:
		priv->enable_undo = g_value_get_boolean(value) != FALSE;
		break;
	case PROP_ENTRY_INPUT_INTERCEPTOR:
		g_object_set_data(G_OBJECT(entry), DTK_EDITABLE_INPUT_INTERCEPTOR_KEY,
				  g_value_get_object(value));
		break;
	default:
		G_OBJECT_CLASS(gtk_entry_parent_class)->set_property(object, prop_id, value, pspec);
		break;
	}
}

static void gtk_entry_get_property(GObject *object, guint prop_id, GValue *value,
				   GParamSpec *pspec)
{
	GtkEntry *entry = GTK_ENTRY(object);
	GtkEntryPrivate *priv = entry_priv(entry);
	switch (prop_id) {
	case PROP_ENTRY_TEXT:
		g_value_set_string(value, priv->text ? priv->text : "");
		break;
	case PROP_ENTRY_PLACEHOLDER:
		g_value_set_string(value, priv->placeholder);
		break;
	case PROP_ENTRY_MAX_LENGTH:
		g_value_set_int(value, priv->max_length);
		break;
	case PROP_ENTRY_VISIBILITY:
		g_value_set_boolean(value, priv->visibility);
		break;
	case PROP_ENTRY_EDITABLE:
		g_value_set_boolean(value, priv->editable);
		break;
	case PROP_ENTRY_ALIGNMENT:
		g_value_set_float(value, priv->alignment);
		break;
	case PROP_ENTRY_HAS_FRAME:
		g_value_set_boolean(value, priv->has_frame);
		break;
	case PROP_ENTRY_ACTIVATES_DEFAULT:
		g_value_set_boolean(value, priv->activates_default);
		break;
	case PROP_ENTRY_WIDTH_CHARS:
		g_value_set_int(value, priv->width_chars);
		break;
	case PROP_ENTRY_MAX_WIDTH_CHARS:
		g_value_set_int(value, priv->max_width_chars);
		break;
	case PROP_ENTRY_INPUT_HINTS:
		g_value_set_flags(value, (GtkInputHints)priv->input_hints);
		break;
	case PROP_ENTRY_INPUT_PURPOSE:
		g_value_set_enum(value, priv->input_purpose);
		break;
	case PROP_ENTRY_EXTRA_MENU:
		g_value_set_object(value, priv->extra_menu);
		break;
	case PROP_ENTRY_ENABLE_EMOJI_COMPLETION:
		g_value_set_boolean(value, priv->enable_emoji_completion);
		break;
	case PROP_ENTRY_BUFFER:
		g_value_set_object(value, priv->buffer);
		break;
	case PROP_ENTRY_ATTRIBUTES:
		g_value_set_boxed(value, priv->attributes);
		break;
	case PROP_ENTRY_XALIGN:
		g_value_set_float(value, priv->alignment);
		break;
	case PROP_ENTRY_ENABLE_UNDO:
		g_value_set_boolean(value, priv->enable_undo);
		break;
	case PROP_ENTRY_INPUT_INTERCEPTOR:
		g_value_set_object(value,
				   g_object_get_data(G_OBJECT(entry),
						     DTK_EDITABLE_INPUT_INTERCEPTOR_KEY));
		break;
	case PROP_ENTRY_CURSOR_POSITION: {
		int start = 0, end = 0;
		gtk_editable_get_selection_bounds(GTK_EDITABLE(entry), &start, &end);
		g_value_set_int(value, end);
		break;
	}
	case PROP_ENTRY_SELECTION_BOUND: {
		int start = 0, end = 0;
		gtk_editable_get_selection_bounds(GTK_EDITABLE(entry), &start, &end);
		g_value_set_int(value, start);
		break;
	}
	case PROP_ENTRY_COMPLETE_TEXT: {
		char *text = gtk_editable_get_complete_text(GTK_EDITABLE(entry));
		g_value_take_string(value, text);
		break;
	}
	default:
		G_OBJECT_CLASS(gtk_entry_parent_class)->get_property(object, prop_id, value, pspec);
		break;
	}
}

/* ------------------------------------------------------------------ */
/* GtkEditable interface                                               */
/* ------------------------------------------------------------------ */

static const char *entry_editable_get_text(GtkEditable *editable)
{
	return gtk_entry_get_text(GTK_ENTRY(editable));
}

static void entry_editable_do_insert_text(GtkEditable *editable, const char *text, int length,
					  int *position)
{
	GtkEntry *entry = GTK_ENTRY(editable);
	GtkEntryPrivate *priv = entry_priv(entry);
	const char *old = priv->text ? priv->text : "";
	int old_len = (int)strlen(old);
	int pos = position ? *position : priv->cursor;
	if (pos < 0)
		pos = old_len;
	if (pos > old_len)
		pos = old_len;
	pos = utf8_clamp_boundary(old, old_len, pos, TRUE);
	if (!text)
		return;
	int text_len = length < 0 ? (int)strlen(text) : length;
	if (text_len > (int)strlen(text))
		text_len = (int)strlen(text);
	gboolean changed = FALSE;
	int new_end = entry_replace_range(entry, pos, pos, text, text_len, &changed);
	if (position)
		*position = new_end;
	if (!changed)
		gtk_widget_queue_draw(GTK_WIDGET(entry));
}

static void entry_editable_do_delete_text(GtkEditable *editable, int start_pos, int end_pos)
{
	GtkEntry *entry = GTK_ENTRY(editable);
	GtkEntryPrivate *priv = entry_priv(entry);
	const char *old = priv->text ? priv->text : "";
	int old_len = (int)strlen(old);
	if (start_pos < 0)
		start_pos = 0;
	if (start_pos > old_len)
		start_pos = old_len;
	if (end_pos < 0 || end_pos > old_len)
		end_pos = old_len;
	if (end_pos < start_pos)
		end_pos = start_pos;
	start_pos = utf8_clamp_boundary(old, old_len, start_pos, TRUE);
	end_pos = utf8_clamp_boundary(old, old_len, end_pos, TRUE);
	if (end_pos <= start_pos)
		return;
	gboolean changed = FALSE;
	entry_replace_range(entry, start_pos, end_pos, "", 0, &changed);
	if (priv->cursor > start_pos)
		priv->cursor = start_pos;
}

static gboolean entry_editable_get_selection_bounds(GtkEditable *editable, int *start_pos,
						    int *end_pos)
{
	GtkEntry *entry = GTK_ENTRY(editable);
	GtkEntryPrivate *priv = entry_priv(entry);
	if (entry_has_selection(priv)) {
		if (start_pos)
			*start_pos = priv->sel_start;
		if (end_pos)
			*end_pos = priv->sel_end;
		return TRUE;
	}
	if (start_pos)
		*start_pos = priv->cursor;
	if (end_pos)
		*end_pos = priv->cursor;
	return FALSE;
}

static void entry_editable_set_selection_bounds(GtkEditable *editable, int start_pos,
						int end_pos)
{
	GtkEntry *entry = GTK_ENTRY(editable);
	GtkEntryPrivate *priv = entry_priv(entry);
	int len = priv->text ? (int)strlen(priv->text) : 0;
	if (start_pos < 0)
		start_pos = 0;
	if (start_pos > len)
		start_pos = len;
	if (end_pos < 0 || end_pos > len)
		end_pos = len;
	start_pos = utf8_clamp_boundary(priv->text ? priv->text : "", len, start_pos, TRUE);
	end_pos = utf8_clamp_boundary(priv->text ? priv->text : "", len, end_pos, TRUE);
	if (start_pos == end_pos) {
		priv->cursor = start_pos;
		entry_clear_selection(priv);
	} else {
		if (start_pos < end_pos) {
			priv->sel_start = start_pos;
			priv->sel_end = end_pos;
			priv->cursor = end_pos;
		} else {
			priv->sel_start = end_pos;
			priv->sel_end = start_pos;
			priv->cursor = start_pos;
		}
	}
	entry_notify_editable_position(entry);
	gtk_widget_queue_draw(GTK_WIDGET(entry));
}

static GtkEditable *entry_editable_get_delegate(GtkEditable *editable)
{
	return editable;
}

static char *entry_editable_get_complete_text(GtkEditable *editable)
{
	return g_strdup(gtk_entry_get_text(GTK_ENTRY(editable)));
}

static void gtk_entry_editable_init(GtkEditableInterface *iface)
{
	iface->get_text = entry_editable_get_text;
	iface->do_insert_text = entry_editable_do_insert_text;
	iface->do_delete_text = entry_editable_do_delete_text;
	iface->get_selection_bounds = entry_editable_get_selection_bounds;
	iface->set_selection_bounds = entry_editable_set_selection_bounds;
	iface->get_delegate = entry_editable_get_delegate;
	iface->get_complete_text = entry_editable_get_complete_text;
}

/* ------------------------------------------------------------------ */
/* Layout and painting                                                 */
/* ------------------------------------------------------------------ */

static void entry_display_text(GtkEntryPrivate *priv, char **out, gboolean *out_placeholder)
{
	if (!priv->text || !*priv->text) {
		if (priv->placeholder && *priv->placeholder) {
			*out = g_strdup(priv->placeholder);
			*out_placeholder = TRUE;
			return;
		}
		*out = g_strdup("");
		*out_placeholder = FALSE;
		return;
	}
	if (priv->visibility) {
		*out = g_strdup(priv->text);
		*out_placeholder = FALSE;
		return;
	}
	int count = utf8_count_chars(priv->text, (int)strlen(priv->text));
	char *mask = g_malloc((gsize)count + 1);
	memset(mask, '*', (gsize)count);
	mask[count] = '\0';
	*out = mask;
	*out_placeholder = FALSE;
}

static void gtk_entry_measure(GtkWidget *widget, GtkOrientation orientation, int for_size,
			      int *minimum, int *natural, int *minimum_baseline,
			      int *natural_baseline)
{
	(void)for_size;
	GtkEntry *entry = GTK_ENTRY(widget);
	GtkEntryPrivate *priv = entry_priv(entry);
	int pl = 8, pr = 8, pt = 6, pb = 6;
	dtk_wx_padding(widget, 8, 8, 6, 6, &pl, &pr, &pt, &pb);
	int min_w_def = 60, min_h_def = 34;
	int min_w = min_w_def, min_h = min_h_def;
	dtk_wx_min_size(widget, 60, 34, &min_w, &min_h);
	int wc_char = 0;
	dtk_widget_measure_text(widget, "0", &wc_char, NULL);
	if (wc_char <= 0)
		wc_char = 8;
	if (priv->width_chars > 0) {
		int wc_min = priv->width_chars * wc_char + pl + pr;
		if (wc_min > min_w)
			min_w = wc_min;
	}
	char *display = NULL;
	gboolean placeholder = FALSE;
	entry_display_text(priv, &display, &placeholder);
	int tw = 0, th = 0;
	if (display && *display)
		dtk_widget_measure_text(widget, display, &tw, &th);
	g_free(display);
	int pad_x = pl + pr;
	int pad_y = pt + pb;
	int min, nat;
	if (orientation == GTK_ORIENTATION_HORIZONTAL) {
		min = min_w;
		/* GTK's GtkText natural width is a fixed 150px (NAT_ENTRY_WIDTH)
		 * unless max-width-chars is set; only the placeholder can enlarge it. */
		int nat_text = 150;
		if (priv->max_width_chars > 0)
			nat_text = priv->max_width_chars * wc_char;
		if (placeholder && tw > nat_text)
			nat_text = tw;
		nat = nat_text + pad_x;
		if (priv->width_chars > 0) {
			int wc_nat = priv->width_chars * wc_char + pad_x;
			if (wc_nat > nat)
				nat = wc_nat;
		}
		if (nat < min)
			nat = min;
	} else {
		int need_h = min_h > th + pad_y ? min_h : th + pad_y;
		min = need_h;
		nat = need_h;
	}
	*minimum = min;
	*natural = nat;
	if (minimum_baseline)
		*minimum_baseline = -1;
	if (natural_baseline)
		*natural_baseline = -1;
}

static void gtk_entry_snapshot(GtkWidget *widget, GtkSnapshot *snapshot)
{
	GtkEntry *entry = GTK_ENTRY(widget);
	GtkEntryPrivate *priv = entry_priv(entry);
	const DtkStyle *style = dtk_style_get();
	GtkStateFlags state = gtk_widget_get_state_flags(widget);
	gboolean insensitive = !gtk_widget_is_sensitive(widget) ||
			       (state & GTK_STATE_FLAG_INSENSITIVE) != 0;
	gboolean focused = (state & GTK_STATE_FLAG_FOCUSED) != 0;
	guint32 bg = insensitive ? style->button_disabled_bg : style->button_bg;
	guint32 border = insensitive ? style->button_disabled_border :
				      (focused ? style->accent : style->button_border);
	if (priv->has_frame) {
		dtk_wx_paint_box(widget, snapshot, (float)style->radius, bg, border);
	} else if (dtk_wx_has_box(dtk_widget_get_css_style(widget))) {
		dtk_widget_paint_background(widget, snapshot, (float)style->radius);
	}
	float w = (float)gtk_widget_get_width(widget);
	float h = (float)gtk_widget_get_height(widget);
	if (w <= 0.0f || h <= 0.0f)
		return;
	int pl = 8, pr = 8, pt = 6, pb = 6;
	dtk_wx_padding(widget, 8, 8, 6, 6, &pl, &pr, &pt, &pb);
	float inner_x = (float)pl;
	float inner_y = (float)pt;
	float inner_w = w - (float)(pl + pr);
	float inner_h = h - (float)(pt + pb);
	if (inner_w <= 0.0f || inner_h <= 0.0f)
		return;

	char *display = NULL;
	gboolean placeholder_mode = FALSE;
	entry_display_text(priv, &display, &placeholder_mode);
	if (!display)
		display = g_strdup("");
	int tw = 0, th = 0;
	if (*display)
		dtk_widget_measure_text(widget, display, &tw, &th);
	int display_len = (int)strlen(display);
	int cursor_display = 0;
	int sel_start_display = -1, sel_end_display = -1;
	if (!placeholder_mode) {
		if (priv->visibility) {
			cursor_display = priv->cursor;
			if (cursor_display > display_len)
				cursor_display = display_len;
			if (priv->sel_start >= 0 && priv->sel_end >= 0) {
				sel_start_display = priv->sel_start;
				sel_end_display = priv->sel_end;
			}
		} else {
			cursor_display = utf8_prefix_chars(priv->text ? priv->text : "",
							   priv->cursor);
			if (cursor_display > display_len)
				cursor_display = display_len;
			if (priv->sel_start >= 0 && priv->sel_end >= 0) {
				sel_start_display = utf8_prefix_chars(priv->text ? priv->text : "",
								      priv->sel_start);
				sel_end_display = utf8_prefix_chars(priv->text ? priv->text : "",
								    priv->sel_end);
			}
		}
		if (cursor_display < 0)
			cursor_display = 0;
		if (cursor_display > display_len)
			cursor_display = display_len;
	}

	int cursor_px = 0;
	if (*display && cursor_display > 0) {
		char *prefix = g_strndup(display, (gsize)cursor_display);
		int ph = 0;
		dtk_widget_measure_text(widget, prefix, &cursor_px, &ph);
		g_free(prefix);
	}
	float text_x = inner_x;
	if (*display) {
		if (tw <= (int)inner_w) {
			text_x = inner_x + roundf((inner_w - (float)tw) * priv->alignment);
		} else {
			float offset = 0.0f;
			if ((float)cursor_px > inner_w - 2.0f)
				offset = (float)cursor_px - (inner_w - 2.0f);
			if ((float)cursor_px - offset < 0.0f)
				offset = (float)cursor_px;
			float max_offset = (float)tw - inner_w;
			if (offset > max_offset)
				offset = max_offset;
			if (offset < 0.0f)
				offset = 0.0f;
			text_x = inner_x - offset;
		}
	}
	float text_y = inner_y + roundf((inner_h - (float)th) * 0.5f);
	if (text_y < inner_y)
		text_y = inner_y;

	graphene_rect_t clip = GRAPHENE_RECT_INIT(inner_x, inner_y, inner_w, inner_h);
	gtk_snapshot_push_clip(snapshot, &clip);
	if (*display) {
		if (sel_start_display >= 0 && sel_end_display > sel_start_display &&
		    !placeholder_mode) {
			char *pre = g_strndup(display, (gsize)sel_start_display);
			char *sel = g_strndup(display + sel_start_display,
					      (gsize)(sel_end_display - sel_start_display));
			int x0 = 0, x1 = 0, dummy = 0;
			dtk_widget_measure_text(widget, pre, &x0, &dummy);
			dtk_widget_measure_text(widget, sel, &x1, &dummy);
			g_free(pre);
			g_free(sel);
			GdkRGBA sc = dtk_wx_rgba(style->accent);
			sc.alpha = 0.40f;
			gtk_snapshot_append_color(snapshot, &sc,
						  &GRAPHENE_RECT_INIT(text_x + (float)x0,
								      text_y,
								      (float)(x1 - x0),
								      (float)th));
		}
		GdkRGBA color;
		gtk_widget_get_color(widget, &color);
		if (placeholder_mode) {
			color.alpha *= 0.55f;
			if (insensitive)
				color.alpha *= 0.6f;
		}
		dtk_widget_append_text(widget, snapshot, display, &color, text_x, text_y);
	}
	if (focused && priv->editable && !placeholder_mode) {
		GdkRGBA color;
		gtk_widget_get_color(widget, &color);
		float cx = text_x + (float)cursor_px;
		float ch = inner_h - 4.0f;
		if (ch < 8.0f)
			ch = inner_h;
		gtk_snapshot_append_color(snapshot, &color,
					  &GRAPHENE_RECT_INIT(cx, inner_y + 2.0f, 2.0f, ch));
	}
	gtk_snapshot_pop(snapshot);
	g_free(display);
}

/* ------------------------------------------------------------------ */
/* Input                                                               */
/* ------------------------------------------------------------------ */

static void entry_delete_selection_internal(GtkEntry *entry)
{
	GtkEntryPrivate *priv = entry_priv(entry);
	if (!entry_has_selection(priv))
		return;
	int start = priv->sel_start;
	int end = priv->sel_end;
	gboolean changed = FALSE;
	entry_replace_range(entry, start, end, "", 0, &changed);
	priv->cursor = start;
}

static gboolean gtk_entry_key_handler(GtkWidget *widget, GdkEvent *event, gpointer data)
{
	(void)data;
	GtkEntry *entry = GTK_ENTRY(widget);
	GtkEntryPrivate *priv = entry_priv(entry);
	GdkEventType type = gdk_event_get_event_type(event);
	if (type != GDK_KEY_PRESS && type != GDK_KEY_RELEASE)
		return FALSE;
	if (type == GDK_KEY_RELEASE)
		return FALSE;
	guint keyval = gdk_key_event_get_keyval(event);
	GdkModifierType modifiers = gdk_event_get_modifier_state(event);
	if (!gtk_widget_is_sensitive(widget))
		return FALSE;
	/* Leave Alt-modified keys (e.g. Alt+Left navigation) to ancestors. */
	if (modifiers & GDK_ALT_MASK)
		return FALSE;
	if (keyval == GDK_KEY_Return || keyval == GDK_KEY_KP_Enter) {
		g_signal_emit(entry, entry_signals[SIG_ENTRY_ACTIVATE], 0);
		return TRUE;
	}
	if (keyval == GDK_KEY_Tab || keyval == GDK_KEY_ISO_Left_Tab)
		return FALSE;
	const char *text = priv->text ? priv->text : "";
	int len = (int)strlen(text);
	if ((modifiers & GDK_CONTROL_MASK) && (keyval == 'a' || keyval == 'A')) {
		if (len > 0) {
			priv->sel_start = 0;
			priv->sel_end = len;
			priv->cursor = len;
		} else {
			priv->cursor = 0;
			entry_clear_selection(priv);
		}
		entry_notify_editable_position(entry);
		gtk_widget_queue_draw(widget);
		return TRUE;
	}
	switch (keyval) {
	case GDK_KEY_Left:
		if (entry_has_selection(priv) && priv->sel_start < priv->cursor) {
			priv->cursor = priv->sel_start;
		} else {
			priv->cursor = utf8_prev(text, priv->cursor);
		}
		entry_clear_selection(priv);
		entry_notify_editable_position(entry);
		gtk_widget_queue_draw(widget);
		return TRUE;
	case GDK_KEY_Right:
		if (entry_has_selection(priv) && priv->sel_end > priv->cursor) {
			priv->cursor = priv->sel_end;
		} else {
			priv->cursor = utf8_next(text, len, priv->cursor);
		}
		entry_clear_selection(priv);
		entry_notify_editable_position(entry);
		gtk_widget_queue_draw(widget);
		return TRUE;
	case GDK_KEY_Home:
		priv->cursor = 0;
		entry_clear_selection(priv);
		entry_notify_editable_position(entry);
		gtk_widget_queue_draw(widget);
		return TRUE;
	case GDK_KEY_End:
		priv->cursor = len;
		entry_clear_selection(priv);
		entry_notify_editable_position(entry);
		gtk_widget_queue_draw(widget);
		return TRUE;
	case GDK_KEY_BackSpace:
		if (!priv->editable)
			return TRUE;
		if (entry_has_selection(priv)) {
			entry_delete_selection_internal(entry);
		} else if (priv->cursor > 0) {
			int start = utf8_prev(text, priv->cursor);
			gboolean changed = FALSE;
			int cursor = priv->cursor;
			entry_replace_range(entry, start, cursor, "", 0, &changed);
			entry_priv(entry)->cursor = start;
			entry_notify_editable_position(entry);
			gtk_widget_queue_draw(widget);
		}
		return TRUE;
	case GDK_KEY_Delete:
		if (!priv->editable)
			return TRUE;
		if (entry_has_selection(priv)) {
			entry_delete_selection_internal(entry);
		} else if (priv->cursor < len) {
			int end = utf8_next(text, len, priv->cursor);
			gboolean changed = FALSE;
			int cursor = priv->cursor;
			entry_replace_range(entry, cursor, end, "", 0, &changed);
			entry_priv(entry)->cursor = cursor;
			entry_notify_editable_position(entry);
			gtk_widget_queue_draw(widget);
		}
		return TRUE;
	default:
		break;
	}
	if (keyval < 0x20 || keyval == 0x7f || keyval > 0x10ffff)
		return FALSE;
	/* Function keys (Escape, PageUp, Up/Down, ...) are not text input and
	 * must bubble to parent widgets such as GtkSearchEntry. */
	if (keyval >= 0xff00)
		return FALSE;
	if (modifiers & (GDK_CONTROL_MASK | GDK_ALT_MASK))
		return TRUE;
	if (!priv->editable)
		return TRUE;
	char encoded[5];
	int enc_len = utf8_encode((gunichar)keyval, encoded);
	if (enc_len <= 0)
		return FALSE;
	if (entry_has_selection(priv)) {
		int start = priv->sel_start;
		int end = priv->sel_end;
		gboolean changed = FALSE;
		entry_replace_range(entry, start, end, encoded, enc_len, &changed);
	} else {
		int cursor = priv->cursor;
		gboolean changed = FALSE;
		entry_replace_range(entry, cursor, cursor, encoded, enc_len, &changed);
	}
	gtk_widget_queue_draw(widget);
	return TRUE;
}

static gboolean gtk_entry_pointer_press(GtkWidget *widget, double x, double y)
{
	(void)x;
	(void)y;
	if (!gtk_widget_is_sensitive(widget))
		return FALSE;
	if (!gtk_widget_contains(widget, x, y))
		return FALSE;
	gtk_widget_grab_focus(widget);
	GtkEntry *entry = GTK_ENTRY(widget);
	GtkEntryPrivate *priv = entry_priv(entry);
	const char *text = priv->text ? priv->text : "";
	priv->cursor = (int)strlen(text);
	entry_clear_selection(priv);
	entry_notify_editable_position(entry);
	gtk_widget_queue_draw(widget);
	return TRUE;
}

static gboolean gtk_entry_pointer_release(GtkWidget *widget, double x, double y)
{
	if (!gtk_widget_is_sensitive(widget))
		return FALSE;
	return gtk_widget_contains(widget, x, y);
}

static gboolean gtk_entry_pointer_motion(GtkWidget *widget, double x, double y)
{
	(void)x;
	(void)y;
	return gtk_widget_is_sensitive(widget);
}

/* ------------------------------------------------------------------ */
/* GObject lifecycle                                                   */
/* ------------------------------------------------------------------ */

static void gtk_entry_finalize(GObject *object)
{
	GtkEntryPrivate *priv = entry_priv(GTK_ENTRY(object));
	g_free(priv->text);
	g_free(priv->placeholder);
	if (priv->attributes) {
		g_boxed_free(dtk_pango_attr_list_type(), priv->attributes);
		priv->attributes = NULL;
	}
	if (priv->buffer) {
		if (priv->buffer_changed_handler)
			g_signal_handler_disconnect(priv->buffer,
						    priv->buffer_changed_handler);
		priv->buffer_changed_handler = 0;
		g_object_unref(priv->buffer);
		priv->buffer = NULL;
	}
	G_OBJECT_CLASS(gtk_entry_parent_class)->finalize(object);
}

static void gtk_entry_class_init(GtkEntryClass *klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS(klass);
	GtkWidgetClass *widget_class = GTK_WIDGET_CLASS(klass);
	object_class->set_property = gtk_entry_set_property;
	object_class->get_property = gtk_entry_get_property;
	object_class->finalize = gtk_entry_finalize;
	widget_class->measure = gtk_entry_measure;
	widget_class->snapshot = gtk_entry_snapshot;
	widget_class->pointer_press = gtk_entry_pointer_press;
	widget_class->pointer_release = gtk_entry_pointer_release;
	widget_class->pointer_motion = gtk_entry_pointer_motion;
	gtk_widget_class_set_css_name(widget_class, "entry");

	entry_props[PROP_ENTRY_TEXT] =
		g_param_spec_string("text", "Text", "Entry text", "", G_PARAM_READWRITE);
	entry_props[PROP_ENTRY_PLACEHOLDER] =
		g_param_spec_string("placeholder-text", "Placeholder text",
				    "Text shown when the entry is empty", NULL,
				    G_PARAM_READWRITE);
	entry_props[PROP_ENTRY_MAX_LENGTH] =
		g_param_spec_int("max-length", "Max length", "Maximum text length", 0, 1000000, 0,
				 G_PARAM_READWRITE);
	entry_props[PROP_ENTRY_VISIBILITY] =
		g_param_spec_boolean("visibility", "Visibility", "Show text characters", TRUE,
				     G_PARAM_READWRITE);
	entry_props[PROP_ENTRY_EDITABLE] =
		g_param_spec_boolean("editable", "Editable", "Whether the user can edit text",
				     TRUE, G_PARAM_READWRITE);
	entry_props[PROP_ENTRY_ALIGNMENT] =
		g_param_spec_float("alignment", "Alignment", "Horizontal alignment", 0.0f, 1.0f,
				   0.0f, G_PARAM_READWRITE);
	entry_props[PROP_ENTRY_HAS_FRAME] =
		g_param_spec_boolean("has-frame", "Has frame", "Draw a frame", TRUE,
				     G_PARAM_READWRITE);
	entry_props[PROP_ENTRY_ACTIVATES_DEFAULT] =
		g_param_spec_boolean("activates-default", "Activates default",
				     "Activate the default widget on Enter", FALSE,
				     G_PARAM_READWRITE);
	entry_props[PROP_ENTRY_WIDTH_CHARS] =
		g_param_spec_int("width-chars", "Width chars", "Width in characters", -1, 10000,
				 -1, G_PARAM_READWRITE);
	entry_props[PROP_ENTRY_MAX_WIDTH_CHARS] =
		g_param_spec_int("max-width-chars", "Max width chars", "Maximum width in chars",
				 -1, 10000, -1, G_PARAM_READWRITE);
	entry_props[PROP_ENTRY_INPUT_HINTS] =
		g_param_spec_flags("input-hints", "Input hints", "Input hints",
				   GTK_TYPE_INPUT_HINTS, GTK_INPUT_HINT_NONE, G_PARAM_READWRITE);
	entry_props[PROP_ENTRY_INPUT_PURPOSE] =
		g_param_spec_enum("input-purpose", "Input purpose", "Input purpose",
				  GTK_TYPE_INPUT_PURPOSE, GTK_INPUT_PURPOSE_FREE_FORM,
				  G_PARAM_READWRITE);
	entry_props[PROP_ENTRY_EXTRA_MENU] =
		g_param_spec_object("extra-menu", "Extra menu", "Extra menu",
				    G_TYPE_MENU_MODEL, G_PARAM_READWRITE);
	entry_props[PROP_ENTRY_ENABLE_EMOJI_COMPLETION] =
		g_param_spec_boolean("enable-emoji-completion", "Enable emoji completion",
				     "Enable emoji completion", FALSE, G_PARAM_READWRITE);
	entry_props[PROP_ENTRY_BUFFER] =
		g_param_spec_object("buffer", "Buffer", "Entry text buffer",
				    GTK_TYPE_ENTRY_BUFFER, G_PARAM_READWRITE);
	entry_props[PROP_ENTRY_ATTRIBUTES] =
		g_param_spec_boxed("attributes", "Attributes", "Pango text attributes",
				   dtk_pango_attr_list_type(), G_PARAM_READWRITE);
	entry_props[PROP_ENTRY_XALIGN] =
		g_param_spec_float("xalign", "X align", "Horizontal alignment", 0.0f, 1.0f,
				   0.0f, G_PARAM_READWRITE | G_PARAM_EXPLICIT_NOTIFY);
	entry_props[PROP_ENTRY_ENABLE_UNDO] =
		g_param_spec_boolean("enable-undo", "Enable undo", "Enable undo", FALSE,
				     G_PARAM_READWRITE);
	entry_props[PROP_ENTRY_INPUT_INTERCEPTOR] =
		g_param_spec_object("input-interceptor", "Input interceptor",
				    "Input interceptor", GTK_TYPE_WIDGET, G_PARAM_READWRITE);
	entry_props[PROP_ENTRY_CURSOR_POSITION] =
		g_param_spec_int("cursor-position", "Cursor position", "Cursor position", 0,
				 G_MAXINT, 0, G_PARAM_READABLE);
	entry_props[PROP_ENTRY_SELECTION_BOUND] =
		g_param_spec_int("selection-bound", "Selection bound", "Selection bound", 0,
				 G_MAXINT, 0, G_PARAM_READABLE);
	entry_props[PROP_ENTRY_COMPLETE_TEXT] =
		g_param_spec_string("complete-text", "Complete text", "Complete text", "",
				    G_PARAM_READABLE);
	g_object_class_install_properties(object_class, N_ENTRY_PROPS, entry_props);

	entry_signals[SIG_ENTRY_CHANGED] =
		g_signal_new("changed", GTK_TYPE_ENTRY, G_SIGNAL_RUN_LAST, 0, NULL, NULL, NULL,
			     G_TYPE_NONE, 0);
	entry_signals[SIG_ENTRY_ACTIVATE] =
		g_signal_new("activate", GTK_TYPE_ENTRY,
			     G_SIGNAL_RUN_LAST | G_SIGNAL_ACTION, 0, NULL, NULL, NULL,
			     G_TYPE_NONE, 0);
}

static void gtk_entry_init(GtkEntry *self)
{
	GtkEntryPrivate *priv = entry_priv(self);
	priv->text = g_strdup("");
	priv->placeholder = NULL;
	priv->max_length = 0;
	priv->width_chars = -1;
	priv->max_width_chars = -1;
	priv->visibility = TRUE;
	priv->editable = TRUE;
	priv->has_frame = TRUE;
	priv->activates_default = FALSE;
	priv->alignment = 0.0f;
	priv->enable_undo = FALSE;
	priv->input_hints = 0;
	priv->input_purpose = GTK_INPUT_PURPOSE_FREE_FORM;
	priv->enable_emoji_completion = FALSE;
	priv->extra_menu = NULL;
	priv->cursor = 0;
	priv->sel_start = -1;
	priv->sel_end = -1;
	priv->buffer = gtk_entry_buffer_new("", 0);
	priv->buffer_changed_handler = g_signal_connect(priv->buffer, "changed",
							G_CALLBACK(entry_buffer_changed), self);
	gtk_widget_set_can_focus(GTK_WIDGET(self), TRUE);
	dtk_widget_set_key_handler(GTK_WIDGET(self), gtk_entry_key_handler, NULL);
}

void gtk_entry_set_attributes(GtkEntry *entry, PangoAttrList *attrs)
{
	g_return_if_fail(GTK_IS_ENTRY(entry));
	GtkEntryPrivate *priv = entry_priv(entry);
	if (priv->attributes == attrs)
		return;
	if (priv->attributes) {
		g_boxed_free(dtk_pango_attr_list_type(), priv->attributes);
		priv->attributes = NULL;
	}
	if (attrs)
		priv->attributes = g_boxed_copy(dtk_pango_attr_list_type(), attrs);
	dtk_widget_apply_font_attributes(GTK_WIDGET(entry), priv->attributes);
	gtk_widget_queue_resize(GTK_WIDGET(entry));
	gtk_widget_queue_draw(GTK_WIDGET(entry));
	g_object_notify_by_pspec(G_OBJECT(entry), entry_props[PROP_ENTRY_ATTRIBUTES]);
}

PangoAttrList *gtk_entry_get_attributes(GtkEntry *entry)
{
	g_return_val_if_fail(GTK_IS_ENTRY(entry), NULL);
	return entry_priv(entry)->attributes;
}

GtkEntryBuffer *gtk_entry_get_buffer(GtkEntry *entry)
{
	g_return_val_if_fail(GTK_IS_ENTRY(entry), NULL);
	return entry_priv(entry)->buffer;
}

void gtk_entry_set_buffer(GtkEntry *entry, GtkEntryBuffer *buffer)
{
	g_return_if_fail(GTK_IS_ENTRY(entry));
	g_return_if_fail(buffer == NULL || GTK_IS_ENTRY_BUFFER(buffer));
	entry_set_buffer(entry, buffer);
}

GtkWidget *gtk_entry_new(void)
{
	return g_object_new(GTK_TYPE_ENTRY, NULL);
}

void gtk_entry_set_input_purpose(GtkEntry *entry, GtkInputPurpose purpose)
{
	g_return_if_fail(GTK_IS_ENTRY(entry));
	GtkEntryPrivate *priv = entry_priv(entry);
	if (priv->input_purpose == (int)purpose)
		return;
	priv->input_purpose = purpose;
	g_object_notify_by_pspec(G_OBJECT(entry), entry_props[PROP_ENTRY_INPUT_PURPOSE]);
}

GtkInputPurpose gtk_entry_get_input_purpose(GtkEntry *entry)
{
	g_return_val_if_fail(GTK_IS_ENTRY(entry), GTK_INPUT_PURPOSE_FREE_FORM);
	return (GtkInputPurpose)entry_priv(entry)->input_purpose;
}

void gtk_entry_set_input_hints(GtkEntry *entry, GtkInputHints hints)
{
	g_return_if_fail(GTK_IS_ENTRY(entry));
	GtkEntryPrivate *priv = entry_priv(entry);
	if (priv->input_hints == (int)hints)
		return;
	priv->input_hints = (int)hints;
	g_object_notify_by_pspec(G_OBJECT(entry), entry_props[PROP_ENTRY_INPUT_HINTS]);
}

GtkInputHints gtk_entry_get_input_hints(GtkEntry *entry)
{
	g_return_val_if_fail(GTK_IS_ENTRY(entry), GTK_INPUT_HINT_NONE);
	return (GtkInputHints)entry_priv(entry)->input_hints;
}

void gtk_entry_set_extra_menu(GtkEntry *entry, GMenuModel *model)
{
	g_return_if_fail(GTK_IS_ENTRY(entry));
	GtkEntryPrivate *priv = entry_priv(entry);
	if (priv->extra_menu == model)
		return;
	g_clear_object(&priv->extra_menu);
	priv->extra_menu = model ? g_object_ref(model) : NULL;
	g_object_notify_by_pspec(G_OBJECT(entry), entry_props[PROP_ENTRY_EXTRA_MENU]);
}

GMenuModel *gtk_entry_get_extra_menu(GtkEntry *entry)
{
	g_return_val_if_fail(GTK_IS_ENTRY(entry), NULL);
	return entry_priv(entry)->extra_menu;
}

void gtk_entry_set_enable_emoji_completion(GtkEntry *entry, gboolean enable)
{
	g_return_if_fail(GTK_IS_ENTRY(entry));
	GtkEntryPrivate *priv = entry_priv(entry);
	if (priv->enable_emoji_completion == (enable != FALSE))
		return;
	priv->enable_emoji_completion = enable != FALSE;
	g_object_notify_by_pspec(G_OBJECT(entry), entry_props[PROP_ENTRY_ENABLE_EMOJI_COMPLETION]);
}

gboolean gtk_entry_get_enable_emoji_completion(GtkEntry *entry)
{
	g_return_val_if_fail(GTK_IS_ENTRY(entry), FALSE);
	return entry_priv(entry)->enable_emoji_completion;
}
