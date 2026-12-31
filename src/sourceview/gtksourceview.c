/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * GtkSourceView 5 compatibility module built on DTK GtkTextView:
 * GtkSourceBuffer with syntax highlighting/context classes and GtkSourceView
 * with completion plumbing.
 */
#include "gtksource-private.h"

#include <string.h>

/* ------------------------------------------------------------------ */
/* GtkSourceBuffer                                                     */
/* ------------------------------------------------------------------ */

typedef struct {
	GtkSourceStyleScheme *style_scheme;
	GtkSourceLanguage *language;
	gboolean highlight_syntax;
	gboolean highlight_matching_brackets;
	gboolean loading;
	gboolean in_edit;
	gboolean passive_changed;
	SvHighlighter *hl;
} GtkSourceBufferPrivate;

G_DEFINE_TYPE_WITH_PRIVATE(GtkSourceBuffer, gtk_source_buffer, GTK_TYPE_TEXT_BUFFER)

static GtkSourceBufferPrivate *sb_priv(GtkSourceBuffer *self)
{
	return g_type_instance_get_private((GTypeInstance *)self, GTK_SOURCE_TYPE_BUFFER);
}

static gboolean count_newlines(const char *text, int len)
{
	int n = 0;
	if (!text) return 0;
	if (len < 0) len = (int)strlen(text);
	for (int i = 0; i < len; i++)
		if (text[i] == '\n') n++;
	return n;
}

static void sb_emit_highlight_updated(GtkSourceBuffer *buffer)
{
	GtkSourceBufferPrivate *priv = sb_priv(buffer);
	int start = 0, end = 0;
	if (!priv->hl || !sv_highlighter_take_updated_range(priv->hl, &start, &end))
		return;
	GtkTextBuffer *tb = GTK_TEXT_BUFFER(buffer);
	GtkTextIter si, ei;
	gtk_text_buffer_get_iter_at_offset(tb, &si, start);
	gtk_text_buffer_get_iter_at_offset(tb, &ei, end);
	g_signal_emit_by_name(buffer, "highlight-updated", &si, &ei);
}

static void sb_run_update(GtkSourceBuffer *buffer)
{
	GtkSourceBufferPrivate *priv = sb_priv(buffer);
	if (!priv->hl)
		return;
	sv_highlighter_update(priv->hl);
	sb_emit_highlight_updated(buffer);
}

static void sb_request_redraw(GtkSourceBuffer *buffer)
{
	GtkSourceBufferPrivate *priv = sb_priv(buffer);
	priv->passive_changed = TRUE;
	g_signal_emit_by_name(buffer, "changed");
	priv->passive_changed = FALSE;
}

static void gtk_source_buffer_changed(GtkTextBuffer *buffer, gpointer data)
{
	(void)data;
	GtkSourceBufferPrivate *priv = sb_priv(GTK_SOURCE_BUFFER(buffer));
	if (priv->in_edit || priv->passive_changed)
		return;
	sv_highlighter_notify_full_change(priv->hl);
	sb_run_update(GTK_SOURCE_BUFFER(buffer));
}

static void gtk_source_buffer_insert_text(GtkTextBuffer *buffer, GtkTextIter *iter,
					  char *text, int len)
{
	GtkSourceBufferPrivate *priv = sb_priv(GTK_SOURCE_BUFFER(buffer));
	int pos = 0;
	if (iter) {
		pos = gtk_text_iter_get_offset(iter);
	} else {
		GtkTextIter _it;
		gtk_text_buffer_get_iter_at_mark(buffer, &_it,
						 gtk_text_buffer_get_insert(buffer));
		pos = gtk_text_iter_get_offset(&_it);
	}
	if (len < 0)
		len = text ? (int)strlen(text) : 0;
	int added_chars = text ? (int)g_utf8_strlen(text, len) : 0;
	int added_nl = count_newlines(text, len);
	priv->in_edit = TRUE;
	GtkTextBufferClass *parent = GTK_TEXT_BUFFER_CLASS(gtk_source_buffer_parent_class);
	if (parent->insert_text)
		parent->insert_text(buffer, iter, text, len);
	else
		gtk_text_buffer_insert(buffer, iter, text, len);
	priv->in_edit = FALSE;
	if (priv->hl) {
		sv_highlighter_notify_change(priv->hl, pos, 0, added_chars, 0, added_nl);
		sb_run_update(GTK_SOURCE_BUFFER(buffer));
	}
}

static void gtk_source_buffer_delete_range(GtkTextBuffer *buffer, GtkTextIter *start,
					   GtkTextIter *end)
{
	GtkSourceBufferPrivate *priv = sb_priv(GTK_SOURCE_BUFFER(buffer));
	int s = start ? gtk_text_iter_get_offset(start) : 0;
	int e = end ? gtk_text_iter_get_offset(end) : s;
	if (e < s) { int t = s; s = e; e = t; }
	int removed_chars = e - s;
	int removed_nl = 0;
	if (start && end && e > s) {
		GtkTextIter a = *start, b = *end;
		gtk_text_iter_order(&a, &b);
		char *slice = gtk_text_buffer_get_slice(buffer, &a, &b, TRUE);
		removed_nl = count_newlines(slice, -1);
		g_free(slice);
	}
	priv->in_edit = TRUE;
	GtkTextBufferClass *parent = GTK_TEXT_BUFFER_CLASS(gtk_source_buffer_parent_class);
	if (parent->delete_range)
		parent->delete_range(buffer, start, end);
	else
		gtk_text_buffer_delete(buffer, start, end);
	priv->in_edit = FALSE;
	if (priv->hl) {
		sv_highlighter_notify_change(priv->hl, s, removed_chars, 0, removed_nl, 0);
		sb_run_update(GTK_SOURCE_BUFFER(buffer));
	}
}

enum {
	SB_PROP_0 = 1,
	SB_PROP_HIGHLIGHT_SYNTAX,
	SB_PROP_HIGHLIGHT_MATCHING_BRACKETS,
	SB_PROP_LANGUAGE,
	SB_PROP_STYLE_SCHEME,
	SB_PROP_LOADING
};

static void gtk_source_buffer_dispose(GObject *object)
{
	GtkSourceBuffer *self = GTK_SOURCE_BUFFER(object);
	GtkSourceBufferPrivate *priv = sb_priv(self);
	if (priv->hl) {
		sv_highlighter_free(priv->hl);
		priv->hl = NULL;
	}
	if (priv->style_scheme) {
		g_object_unref(priv->style_scheme);
		priv->style_scheme = NULL;
	}
	if (priv->language) {
		g_object_unref(priv->language);
		priv->language = NULL;
	}
	G_OBJECT_CLASS(gtk_source_buffer_parent_class)->dispose(object);
}

static void gtk_source_buffer_get_property(GObject *obj, guint id, GValue *value,
					   GParamSpec *pspec)
{
	GtkSourceBuffer *b = GTK_SOURCE_BUFFER(obj);
	GtkSourceBufferPrivate *priv = sb_priv(b);
	(void)pspec;
	switch (id) {
	case SB_PROP_HIGHLIGHT_SYNTAX: g_value_set_boolean(value, priv->highlight_syntax); break;
	case SB_PROP_HIGHLIGHT_MATCHING_BRACKETS: g_value_set_boolean(value, priv->highlight_matching_brackets); break;
	case SB_PROP_LANGUAGE: g_value_set_object(value, priv->language); break;
	case SB_PROP_STYLE_SCHEME: g_value_set_object(value, priv->style_scheme); break;
	case SB_PROP_LOADING: g_value_set_boolean(value, priv->loading); break;
	default: break;
	}
}

static void gtk_source_buffer_set_property(GObject *obj, guint id, const GValue *value,
					   GParamSpec *pspec)
{
	GtkSourceBuffer *b = GTK_SOURCE_BUFFER(obj);
	(void)pspec;
	switch (id) {
	case SB_PROP_HIGHLIGHT_SYNTAX:
		gtk_source_buffer_set_highlight_syntax(b, g_value_get_boolean(value));
		break;
	case SB_PROP_HIGHLIGHT_MATCHING_BRACKETS:
		gtk_source_buffer_set_highlight_matching_brackets(b, g_value_get_boolean(value));
		break;
	case SB_PROP_LANGUAGE:
		gtk_source_buffer_set_language(b, g_value_get_object(value));
		break;
	case SB_PROP_STYLE_SCHEME:
		gtk_source_buffer_set_style_scheme(b, g_value_get_object(value));
		break;
	case SB_PROP_LOADING: {
		GtkSourceBufferPrivate *priv = sb_priv(b);
		priv->loading = g_value_get_boolean(value);
		break;
	}
	default: break;
	}
}

static void gtk_source_buffer_class_init(GtkSourceBufferClass *klass)
{
	GObjectClass *oc = G_OBJECT_CLASS(klass);
	GtkTextBufferClass *tbc = GTK_TEXT_BUFFER_CLASS(klass);
	oc->dispose = gtk_source_buffer_dispose;
	oc->get_property = gtk_source_buffer_get_property;
	oc->set_property = gtk_source_buffer_set_property;
	tbc->insert_text = gtk_source_buffer_insert_text;
	tbc->delete_range = gtk_source_buffer_delete_range;
	g_object_class_install_property(oc, SB_PROP_HIGHLIGHT_SYNTAX,
		g_param_spec_boolean("highlight-syntax", "Highlight syntax", "Highlight syntax", TRUE,
				     G_PARAM_READWRITE));
	g_object_class_install_property(oc, SB_PROP_HIGHLIGHT_MATCHING_BRACKETS,
		g_param_spec_boolean("highlight-matching-brackets", "Highlight matching brackets",
				     "Highlight matching brackets", TRUE, G_PARAM_READWRITE));
	g_object_class_install_property(oc, SB_PROP_LANGUAGE,
		g_param_spec_object("language", "Language", "Language", GTK_SOURCE_TYPE_LANGUAGE,
				    G_PARAM_READWRITE));
	g_object_class_install_property(oc, SB_PROP_STYLE_SCHEME,
		g_param_spec_object("style-scheme", "Style scheme", "Style scheme",
				    GTK_SOURCE_TYPE_STYLE_SCHEME, G_PARAM_READWRITE));
	g_object_class_install_property(oc, SB_PROP_LOADING,
		g_param_spec_boolean("loading", "Loading", "Loading", FALSE, G_PARAM_READWRITE));
	g_signal_new("highlight-updated", GTK_SOURCE_TYPE_BUFFER, G_SIGNAL_RUN_LAST, 0,
		     NULL, NULL, NULL, G_TYPE_NONE, 2, G_TYPE_POINTER, G_TYPE_POINTER);
}

static void gtk_source_buffer_init(GtkSourceBuffer *self)
{
	GtkSourceBufferPrivate *priv = sb_priv(self);
	priv->style_scheme = NULL;
	priv->language = NULL;
	priv->highlight_syntax = TRUE;
	priv->highlight_matching_brackets = TRUE;
	priv->loading = FALSE;
	priv->in_edit = FALSE;
	priv->passive_changed = FALSE;
	priv->hl = sv_highlighter_new(self);
	GtkSourceStyleSchemeManager *mgr = gtk_source_style_scheme_manager_get_default();
	GtkSourceStyleScheme *classic = gtk_source_style_scheme_manager_get_scheme(mgr, "Classic");
	if (classic)
		priv->style_scheme = g_object_ref(classic);
	sv_highlighter_set_style_scheme(priv->hl, priv->style_scheme);
	g_signal_connect(self, "changed", G_CALLBACK(gtk_source_buffer_changed), NULL);
}

GtkSourceBuffer *gtk_source_buffer_new(GtkTextTagTable *table)
{
	GtkSourceBuffer *buffer = g_object_new(GTK_SOURCE_TYPE_BUFFER, NULL);
	if (table)
		gtk_text_buffer_set_text(GTK_TEXT_BUFFER(buffer), "", 0);
	return buffer;
}

GtkSourceBuffer *gtk_source_buffer_new_with_language(GtkSourceLanguage *language)
{
	GtkSourceBuffer *buffer = gtk_source_buffer_new(NULL);
	if (language)
		gtk_source_buffer_set_language(buffer, language);
	return buffer;
}

void gtk_source_buffer_set_style_scheme(GtkSourceBuffer *buffer, GtkSourceStyleScheme *scheme)
{
	g_return_if_fail(GTK_SOURCE_IS_BUFFER(buffer));
	GtkSourceBufferPrivate *priv = sb_priv(buffer);
	if (priv->style_scheme == scheme)
		return;
	if (priv->style_scheme)
		g_object_unref(priv->style_scheme);
	priv->style_scheme = scheme ? g_object_ref(scheme) : NULL;
	sv_highlighter_set_style_scheme(priv->hl, priv->style_scheme);
	sb_request_redraw(buffer);
}

GtkSourceStyleScheme *gtk_source_buffer_get_style_scheme(GtkSourceBuffer *buffer)
{
	g_return_val_if_fail(GTK_SOURCE_IS_BUFFER(buffer), NULL);
	return sb_priv(buffer)->style_scheme;
}

void gtk_source_buffer_set_highlight_syntax(GtkSourceBuffer *buffer, gboolean highlight)
{
	g_return_if_fail(GTK_SOURCE_IS_BUFFER(buffer));
	GtkSourceBufferPrivate *priv = sb_priv(buffer);
	highlight = highlight != FALSE;
	if (priv->highlight_syntax == highlight)
		return;
	priv->highlight_syntax = highlight;
	sv_highlighter_set_syntax_enabled(priv->hl, highlight);
	if (highlight && priv->hl)
		sb_run_update(buffer);
	sb_request_redraw(buffer);
}

gboolean gtk_source_buffer_get_highlight_syntax(GtkSourceBuffer *buffer)
{
	g_return_val_if_fail(GTK_SOURCE_IS_BUFFER(buffer), FALSE);
	return sb_priv(buffer)->highlight_syntax;
}

void gtk_source_buffer_set_highlight_matching_brackets(GtkSourceBuffer *buffer, gboolean highlight)
{
	g_return_if_fail(GTK_SOURCE_IS_BUFFER(buffer));
	sb_priv(buffer)->highlight_matching_brackets = highlight != FALSE;
}

gboolean gtk_source_buffer_get_highlight_matching_brackets(GtkSourceBuffer *buffer)
{
	g_return_val_if_fail(GTK_SOURCE_IS_BUFFER(buffer), FALSE);
	return sb_priv(buffer)->highlight_matching_brackets;
}

void gtk_source_buffer_set_language(GtkSourceBuffer *buffer, GtkSourceLanguage *language)
{
	g_return_if_fail(GTK_SOURCE_IS_BUFFER(buffer));
	g_return_if_fail(language == NULL || GTK_SOURCE_IS_LANGUAGE(language));
	GtkSourceBufferPrivate *priv = sb_priv(buffer);
	if (priv->language == language)
		return;
	if (priv->language)
		g_object_unref(priv->language);
	priv->language = language ? g_object_ref(language) : NULL;
	sv_highlighter_set_language(priv->hl, priv->language);
	if (priv->hl)
		sb_run_update(buffer);
	sb_request_redraw(buffer);
}

GtkSourceLanguage *gtk_source_buffer_get_language(GtkSourceBuffer *buffer)
{
	g_return_val_if_fail(GTK_SOURCE_IS_BUFFER(buffer), NULL);
	return sb_priv(buffer)->language;
}

gboolean gtk_source_buffer_get_loading(GtkSourceBuffer *buffer)
{
	g_return_val_if_fail(GTK_SOURCE_IS_BUFFER(buffer), FALSE);
	return sb_priv(buffer)->loading;
}

void gtk_source_buffer_ensure_highlight(GtkSourceBuffer *buffer, const GtkTextIter *start,
					const GtkTextIter *end)
{
	(void)start;
	(void)end;
	g_return_if_fail(GTK_SOURCE_IS_BUFFER(buffer));
	sv_highlighter_ensure(sb_priv(buffer)->hl);
}

gboolean gtk_source_buffer_iter_has_context_class(GtkSourceBuffer *buffer,
						  const GtkTextIter *iter,
						  const char *context_class)
{
	g_return_val_if_fail(GTK_SOURCE_IS_BUFFER(buffer), FALSE);
	g_return_val_if_fail(iter != NULL, FALSE);
	g_return_val_if_fail(context_class != NULL, FALSE);
	char *tag_name = g_strdup_printf("gtksourceview:context-classes:%s", context_class);
	GtkTextTagTable *table = gtk_text_buffer_get_tag_table(GTK_TEXT_BUFFER(buffer));
	GtkTextTag *tag = gtk_text_tag_table_lookup(table, tag_name);
	g_free(tag_name);
	if (!tag)
		return FALSE;
	return gtk_text_iter_has_tag(iter, tag);
}

char **gtk_source_buffer_get_context_classes_at_iter(GtkSourceBuffer *buffer,
						     const GtkTextIter *iter)
{
	g_return_val_if_fail(GTK_SOURCE_IS_BUFFER(buffer), NULL);
	g_return_val_if_fail(iter != NULL, NULL);
	GtkSourceBufferPrivate *priv = sb_priv(buffer);
	if (!priv->hl)
		return NULL;
	return sv_highlighter_get_classes_at_iter(priv->hl, iter);
}

void gtk_source_buffer_set_implicit_trailing_newline(GtkSourceBuffer *buffer, gboolean implicit)
{
	(void)buffer; (void)implicit;
}
gboolean gtk_source_buffer_get_implicit_trailing_newline(GtkSourceBuffer *buffer)
{
	(void)buffer;
	return TRUE;
}

/* ------------------------------------------------------------------ */
/* Completion interfaces                                               */
/* ------------------------------------------------------------------ */

G_DEFINE_INTERFACE(GtkSourceCompletionProposal, gtk_source_completion_proposal, G_TYPE_OBJECT)

static void gtk_source_completion_proposal_default_init(GtkSourceCompletionProposalInterface *iface)
{
	(void)iface;
}

G_DEFINE_INTERFACE(GtkSourceCompletionProvider, gtk_source_completion_provider, G_TYPE_OBJECT)

static char *provider_get_title_default(GtkSourceCompletionProvider *self)
{
	(void)self;
	return g_strdup("");
}

static int provider_get_priority_default(GtkSourceCompletionProvider *self,
					 GtkSourceCompletionContext *context)
{
	(void)self;
	(void)context;
	return 0;
}

static gboolean provider_is_trigger_default(GtkSourceCompletionProvider *self, GtkTextIter *iter,
					    gunichar ch)
{
	(void)self;
	(void)iter;
	(void)ch;
	return FALSE;
}

static gboolean provider_key_activates_default(GtkSourceCompletionProvider *self,
					       GtkSourceCompletionContext *context,
					       GtkSourceCompletionProposal *proposal,
					       guint keyval, GdkModifierType state)
{
	(void)self;
	(void)context;
	(void)proposal;
	(void)state;
	return keyval == GDK_KEY_Return || keyval == GDK_KEY_KP_Enter;
}

static void gtk_source_completion_provider_default_init(GtkSourceCompletionProviderInterface *iface)
{
	iface->get_title = provider_get_title_default;
	iface->get_priority = provider_get_priority_default;
	iface->is_trigger = provider_is_trigger_default;
	iface->key_activates = provider_key_activates_default;
}

/* ------------------------------------------------------------------ */
/* Completion context / cell / completion                              */
/* ------------------------------------------------------------------ */

struct _GtkSourceCompletionContext {
	GObject parent_instance;
	GtkSourceCompletion *completion; /* borrowed */
};

G_DEFINE_FINAL_TYPE(GtkSourceCompletionContext, gtk_source_completion_context, G_TYPE_OBJECT)

static void gtk_source_completion_context_class_init(GtkSourceCompletionContextClass *klass)
{
	(void)klass;
}

static void gtk_source_completion_context_init(GtkSourceCompletionContext *self)
{
	self->completion = NULL;
}

gboolean gtk_source_completion_context_get_bounds(GtkSourceCompletionContext *context,
						   GtkTextIter *begin, GtkTextIter *end)
{
	g_return_val_if_fail(GTK_SOURCE_IS_COMPLETION_CONTEXT(context), FALSE);
	GtkSourceBuffer *buffer = gtk_source_completion_context_get_buffer(context);
	if (!buffer)
		return FALSE;
	GtkTextBuffer *tb = GTK_TEXT_BUFFER(buffer);
	GtkTextIter cursor;
	gtk_text_buffer_get_iter_at_mark(tb, &cursor, gtk_text_buffer_get_insert(tb));
	int offset = gtk_text_iter_get_offset(&cursor);
	int start = offset;
	while (start > 0) {
		GtkTextIter prev = cursor;
		if (!gtk_text_iter_backward_char(&prev))
			break;
		gunichar ch = gtk_text_iter_get_char(&prev);
		if (ch >= 0x80 || g_ascii_isalnum((int)ch) || ch == '_')
			start = gtk_text_iter_get_offset(&prev);
		else
			break;
	}
	if (begin)
		gtk_text_buffer_get_iter_at_offset(tb, begin, start);
	if (end)
		gtk_text_buffer_get_iter_at_offset(tb, end, offset);
	return TRUE;
}

char *gtk_source_completion_context_get_word(GtkSourceCompletionContext *context)
{
	g_return_val_if_fail(GTK_SOURCE_IS_COMPLETION_CONTEXT(context), NULL);
	GtkTextIter start, end;
	if (!gtk_source_completion_context_get_bounds(context, &start, &end))
		return g_strdup("");
	return gtk_text_iter_get_slice(&start, &end);
}

GtkSourceCompletion *gtk_source_completion_context_get_completion(
	GtkSourceCompletionContext *context)
{
	g_return_val_if_fail(GTK_SOURCE_IS_COMPLETION_CONTEXT(context), NULL);
	return context->completion;
}

GtkSourceBuffer *gtk_source_completion_context_get_buffer(GtkSourceCompletionContext *context)
{
	g_return_val_if_fail(GTK_SOURCE_IS_COMPLETION_CONTEXT(context), NULL);
	if (!context->completion)
		return NULL;
	return gtk_source_completion_get_buffer(context->completion);
}

struct _GtkSourceCompletionCell {
	GObject parent_instance;
	GtkSourceCompletionColumn column;
	char *text;
};

G_DEFINE_FINAL_TYPE(GtkSourceCompletionCell, gtk_source_completion_cell, G_TYPE_OBJECT)

static void gtk_source_completion_cell_finalize(GObject *object)
{
	GtkSourceCompletionCell *self = GTK_SOURCE_COMPLETION_CELL(object);
	g_free(self->text);
	G_OBJECT_CLASS(gtk_source_completion_cell_parent_class)->finalize(object);
}

static void gtk_source_completion_cell_get_property(GObject *object, guint prop_id,
						    GValue *value, GParamSpec *pspec)
{
	GtkSourceCompletionCell *self = GTK_SOURCE_COMPLETION_CELL(object);
	(void)pspec;
	switch (prop_id) {
	case 1:
		g_value_set_string(value, self->text ? self->text : "");
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
		break;
	}
}

static void gtk_source_completion_cell_set_property(GObject *object, guint prop_id,
						    const GValue *value, GParamSpec *pspec)
{
	GtkSourceCompletionCell *self = GTK_SOURCE_COMPLETION_CELL(object);
	(void)pspec;
	switch (prop_id) {
	case 1:
		g_free(self->text);
		self->text = g_value_dup_string(value);
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
		break;
	}
}

static void gtk_source_completion_cell_class_init(GtkSourceCompletionCellClass *klass)
{
	G_OBJECT_CLASS(klass)->finalize = gtk_source_completion_cell_finalize;
	G_OBJECT_CLASS(klass)->get_property = gtk_source_completion_cell_get_property;
	G_OBJECT_CLASS(klass)->set_property = gtk_source_completion_cell_set_property;
	g_object_class_install_property(G_OBJECT_CLASS(klass), 1,
		g_param_spec_string("text", "Text", "Cell text", "", G_PARAM_READWRITE));
}

static void gtk_source_completion_cell_init(GtkSourceCompletionCell *self)
{
	self->column = GTK_SOURCE_COMPLETION_COLUMN_TYPED_TEXT;
	self->text = NULL;
}

GtkSourceCompletionColumn gtk_source_completion_cell_get_column(GtkSourceCompletionCell *cell)
{
	g_return_val_if_fail(GTK_SOURCE_IS_COMPLETION_CELL(cell),
			     GTK_SOURCE_COMPLETION_COLUMN_TYPED_TEXT);
	return cell->column;
}

void gtk_source_completion_cell_set_text(GtkSourceCompletionCell *cell, const char *text)
{
	g_return_if_fail(GTK_SOURCE_IS_COMPLETION_CELL(cell));
	g_free(cell->text);
	cell->text = g_strdup(text);
}

const char *gtk_source_completion_cell_get_text(GtkSourceCompletionCell *cell)
{
	g_return_val_if_fail(GTK_SOURCE_IS_COMPLETION_CELL(cell), NULL);
	return cell->text;
}

struct _GtkSourceCompletion {
	GObject parent_instance;
	GtkSourceView *view; /* borrowed */
	GtkSourceCompletionContext *context;
	GPtrArray *providers;
	gboolean blocked;
	gboolean select_on_show;
	gboolean show_icons;
	gboolean remember_info_visibility;
	guint page_size;
};

G_DEFINE_FINAL_TYPE(GtkSourceCompletion, gtk_source_completion, G_TYPE_OBJECT)

static void gtk_source_completion_finalize(GObject *object)
{
	GtkSourceCompletion *self = GTK_SOURCE_COMPLETION(object);
	if (self->providers) {
		for (guint i = 0; i < self->providers->len; i++) {
			gpointer provider = g_ptr_array_index(self->providers, i);
			if (provider)
				g_object_unref(provider);
		}
		g_ptr_array_free(self->providers, TRUE);
	}
	g_clear_object(&self->context);
	G_OBJECT_CLASS(gtk_source_completion_parent_class)->finalize(object);
}

static void gtk_source_completion_get_property(GObject *object, guint prop_id, GValue *value,
					       GParamSpec *pspec)
{
	GtkSourceCompletion *self = GTK_SOURCE_COMPLETION(object);
	(void)pspec;
	switch (prop_id) {
	case 1:
		g_value_set_boolean(value, self->select_on_show);
		break;
	case 2:
		g_value_set_boolean(value, self->show_icons);
		break;
	case 3:
		g_value_set_boolean(value, self->remember_info_visibility);
		break;
	case 4:
		g_value_set_uint(value, self->page_size);
		break;
	case 5:
		g_value_set_object(value, self->view);
		break;
	case 6:
		g_value_set_object(value, gtk_source_completion_get_buffer(self));
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
		break;
	}
}

static void gtk_source_completion_set_property(GObject *object, guint prop_id,
					       const GValue *value, GParamSpec *pspec)
{
	GtkSourceCompletion *self = GTK_SOURCE_COMPLETION(object);
	(void)pspec;
	switch (prop_id) {
	case 1:
		self->select_on_show = g_value_get_boolean(value);
		break;
	case 2:
		self->show_icons = g_value_get_boolean(value);
		break;
	case 3:
		self->remember_info_visibility = g_value_get_boolean(value);
		break;
	case 4:
		self->page_size = g_value_get_uint(value);
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
		break;
	}
}

static void gtk_source_completion_class_init(GtkSourceCompletionClass *klass)
{
	G_OBJECT_CLASS(klass)->finalize = gtk_source_completion_finalize;
	G_OBJECT_CLASS(klass)->get_property = gtk_source_completion_get_property;
	G_OBJECT_CLASS(klass)->set_property = gtk_source_completion_set_property;

	g_signal_new("show", GTK_SOURCE_TYPE_COMPLETION, G_SIGNAL_RUN_LAST | G_SIGNAL_ACTION, 0,
		     NULL, NULL, NULL, G_TYPE_NONE, 0);
	g_signal_new("hide", GTK_SOURCE_TYPE_COMPLETION, G_SIGNAL_RUN_LAST | G_SIGNAL_ACTION, 0,
		     NULL, NULL, NULL, G_TYPE_NONE, 0);
	g_signal_new("provider-added", GTK_SOURCE_TYPE_COMPLETION, G_SIGNAL_RUN_LAST, 0, NULL,
		     NULL, NULL, G_TYPE_NONE, 1, G_TYPE_OBJECT);
	g_signal_new("provider-removed", GTK_SOURCE_TYPE_COMPLETION, G_SIGNAL_RUN_LAST, 0, NULL,
		     NULL, NULL, G_TYPE_NONE, 1, G_TYPE_OBJECT);

	g_object_class_install_property(G_OBJECT_CLASS(klass), 1,
		g_param_spec_boolean("select-on-show", "Select on show", "Select on show", FALSE,
				     G_PARAM_READWRITE));
	g_object_class_install_property(G_OBJECT_CLASS(klass), 2,
		g_param_spec_boolean("show-icons", "Show icons", "Show icons", TRUE,
				     G_PARAM_READWRITE));
	g_object_class_install_property(G_OBJECT_CLASS(klass), 3,
		g_param_spec_boolean("remember-info-visibility", "Remember info visibility",
				     "Remember info visibility", FALSE, G_PARAM_READWRITE));
	g_object_class_install_property(G_OBJECT_CLASS(klass), 4,
		g_param_spec_uint("page-size", "Page size", "Page size", 0, G_MAXUINT, 5,
				  G_PARAM_READWRITE));
	g_object_class_install_property(G_OBJECT_CLASS(klass), 5,
		g_param_spec_object("view", "View", "View", GTK_TYPE_WIDGET,
				    G_PARAM_READABLE));
	g_object_class_install_property(G_OBJECT_CLASS(klass), 6,
		g_param_spec_object("buffer", "Buffer", "Buffer", GTK_TYPE_TEXT_BUFFER,
				    G_PARAM_READABLE));
}

static void gtk_source_completion_init(GtkSourceCompletion *self)
{
	self->providers = g_ptr_array_new();
	self->select_on_show = FALSE;
	self->show_icons = TRUE;
	self->remember_info_visibility = FALSE;
	self->page_size = 5;
	self->context = g_object_new(GTK_SOURCE_TYPE_COMPLETION_CONTEXT, NULL);
	self->context->completion = self;
}

void gtk_source_completion_add_provider(GtkSourceCompletion *completion,
					GtkSourceCompletionProvider *provider)
{
	g_return_if_fail(GTK_SOURCE_IS_COMPLETION(completion));
	g_return_if_fail(GTK_SOURCE_IS_COMPLETION_PROVIDER(provider));
	for (guint i = 0; i < completion->providers->len; i++) {
		if (g_ptr_array_index(completion->providers, i) == provider)
			return;
	}
	g_ptr_array_add(completion->providers, g_object_ref(provider));
}

void gtk_source_completion_remove_provider(GtkSourceCompletion *completion,
					   GtkSourceCompletionProvider *provider)
{
	g_return_if_fail(GTK_SOURCE_IS_COMPLETION(completion));
	g_return_if_fail(GTK_SOURCE_IS_COMPLETION_PROVIDER(provider));
	for (guint i = 0; i < completion->providers->len; i++) {
		if (g_ptr_array_index(completion->providers, i) == provider) {
			g_ptr_array_remove_index(completion->providers, i);
			g_object_unref(provider);
			return;
		}
	}
}

void gtk_source_completion_block_interactive(GtkSourceCompletion *completion)
{
	g_return_if_fail(GTK_SOURCE_IS_COMPLETION(completion));
	completion->blocked = TRUE;
}

void gtk_source_completion_unblock_interactive(GtkSourceCompletion *completion)
{
	g_return_if_fail(GTK_SOURCE_IS_COMPLETION(completion));
	completion->blocked = FALSE;
}

void gtk_source_completion_show(GtkSourceCompletion *completion)
{
	g_return_if_fail(GTK_SOURCE_IS_COMPLETION(completion));
	(void)completion;
}

void gtk_source_completion_hide(GtkSourceCompletion *completion)
{
	g_return_if_fail(GTK_SOURCE_IS_COMPLETION(completion));
	(void)completion;
}

GtkSourceView *gtk_source_completion_get_view(GtkSourceCompletion *completion)
{
	g_return_val_if_fail(GTK_SOURCE_IS_COMPLETION(completion), NULL);
	return completion->view;
}

GtkSourceBuffer *gtk_source_completion_get_buffer(GtkSourceCompletion *completion)
{
	g_return_val_if_fail(GTK_SOURCE_IS_COMPLETION(completion), NULL);
	if (!completion->view)
		return NULL;
	GtkTextBuffer *buffer = gtk_text_view_get_buffer(GTK_TEXT_VIEW(completion->view));
	if (!buffer || !GTK_SOURCE_IS_BUFFER(buffer))
		return NULL;
	return GTK_SOURCE_BUFFER(buffer);
}

guint gtk_source_completion_get_page_size(GtkSourceCompletion *completion)
{
	g_return_val_if_fail(GTK_SOURCE_IS_COMPLETION(completion), 0);
	return completion->page_size;
}

void gtk_source_completion_set_page_size(GtkSourceCompletion *completion, guint page_size)
{
	g_return_if_fail(GTK_SOURCE_IS_COMPLETION(completion));
	completion->page_size = page_size;
}

/* ------------------------------------------------------------------ */
/* GtkSourceView                                                       */
/* ------------------------------------------------------------------ */

typedef struct {
	GtkSourceCompletion *completion;
	gboolean show_line_numbers;
} GtkSourceViewPrivate;

G_DEFINE_TYPE_WITH_PRIVATE(GtkSourceView, gtk_source_view, GTK_TYPE_TEXT_VIEW)

static GtkSourceViewPrivate *sv_priv(GtkSourceView *self)
{
	return g_type_instance_get_private((GTypeInstance *)self, GTK_SOURCE_TYPE_VIEW);
}

static void gtk_source_view_dispose(GObject *object)
{
	GtkSourceView *self = GTK_SOURCE_VIEW(object);
	GtkSourceViewPrivate *priv = sv_priv(self);
	if (priv->completion) {
		priv->completion->view = NULL;
		g_clear_object(&priv->completion);
	}
	G_OBJECT_CLASS(gtk_source_view_parent_class)->dispose(object);
}

static void gtk_source_view_class_init(GtkSourceViewClass *klass)
{
	G_OBJECT_CLASS(klass)->dispose = gtk_source_view_dispose;
}

static void gtk_source_view_init(GtkSourceView *self)
{
	GtkSourceViewPrivate *priv = sv_priv(self);
	priv->completion = g_object_new(GTK_SOURCE_TYPE_COMPLETION, NULL);
	priv->completion->view = self;
	priv->show_line_numbers = FALSE;
}

GtkWidget *gtk_source_view_new(void)
{
	return g_object_new(GTK_SOURCE_TYPE_VIEW, NULL);
}

GtkWidget *gtk_source_view_new_with_buffer(GtkSourceBuffer *buffer)
{
	g_return_val_if_fail(buffer == NULL || GTK_SOURCE_IS_BUFFER(buffer), NULL);
	GtkWidget *view = g_object_new(GTK_SOURCE_TYPE_VIEW, NULL);
	if (buffer)
		gtk_text_view_set_buffer(GTK_TEXT_VIEW(view), GTK_TEXT_BUFFER(buffer));
	return view;
}

GtkSourceCompletion *gtk_source_view_get_completion(GtkSourceView *view)
{
	g_return_val_if_fail(GTK_SOURCE_IS_VIEW(view), NULL);
	return sv_priv(view)->completion;
}

void gtk_source_view_set_show_line_numbers(GtkSourceView *view, gboolean show)
{
	g_return_if_fail(GTK_SOURCE_IS_VIEW(view));
	sv_priv(view)->show_line_numbers = show != FALSE;
}

gboolean gtk_source_view_get_show_line_numbers(GtkSourceView *view)
{
	g_return_val_if_fail(GTK_SOURCE_IS_VIEW(view), FALSE);
	return sv_priv(view)->show_line_numbers;
}

GtkSourceCompletion *gtk_source_completion_get_for_view(GtkSourceView *view)
{
	return gtk_source_view_get_completion(view);
}

void gtk_source_init(void)
{
	gtk_source_buffer_get_type();
	gtk_source_view_get_type();
	gtk_source_completion_get_type();
	gtk_source_completion_context_get_type();
	gtk_source_completion_cell_get_type();
	gtk_source_style_scheme_get_type();
	gtk_source_style_scheme_manager_get_type();
	gtk_source_completion_proposal_get_type();
	gtk_source_completion_provider_get_type();
}
