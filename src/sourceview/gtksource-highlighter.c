/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* Incremental context-based syntax highlighting engine for DTK GtkSourceBuffer. */
#include "gtksource-private.h"

#include <string.h>

#define MAX_ITER_PER_LINE 200000

typedef struct _SvLineSpan SvLineSpan;
typedef struct _SvContext SvContext;
typedef struct _SvStackCtx SvStackCtx;
typedef struct _SvLineCache SvLineCache;

struct _SvLineSpan {
	int start;
	int end;
	int priority;
	const char *style;
	GSList *classes;
};

struct _SvContext {
	SvContextDefinition *def;
	SvContext *parent;
	const char *style;
	gboolean ignore_children_style;
	gboolean all_ancestors_extend;
	SvRegex *end;
	SvRegex *reg_all;
	GSList *once_seen; /* SvContextDefinition* borrowed */
	int depth;
	int reg_all_owned;
	SvLineSpan *cur_span;
	SvContextDefinition *last_zero_def;
	int last_zero_pos;
};

struct _SvStackCtx {
	SvContextDefinition *def;
	const char *style;
	gboolean ignore_children_style;
	gboolean all_ancestors_extend;
	SvRegex *end;
	GPtrArray *once_seen;
	int depth;
	int reg_all_owned;
};

struct _SvLineCache {
	guint text_hash;
	gboolean valid;
	GPtrArray *start_ctx; /* SvStackCtx* */
};

struct _SvHighlighter {
	GtkSourceBuffer *buffer;
	GtkSourceLanguage *language;
	GtkSourceStyleScheme *scheme;
	gboolean syntax_enabled;
	SvContextData *ctx_data;
	SvContextDefinition *root_def;
	GPtrArray *stack; /* active SvContext* bottom (root) to top */
	GPtrArray *cache; /* SvLineCache*, indexed by line */
	int dirty_from;
	gboolean updating;
	GHashTable *style_tags; /* char* style_id -> GtkTextTag* borrowed */
	GHashTable *class_tags; /* char* class name -> GtkTextTag* borrowed */
	GHashTable *tag_set;    /* tag -> tag */
	int updated_start;
	int updated_end;
	gboolean updated_valid;
};

/* ------------------------------------------------------------------ */
/* Small helpers                                                       */
/* ------------------------------------------------------------------ */

static void line_span_free(gpointer p)
{
	SvLineSpan *s = p;
	g_free(s);
}

static void line_span_array_clear(GPtrArray *spans)
{
	if (spans)
		g_ptr_array_set_size(spans, 0);
}

static void context_destroy(SvContext *ctx)
{
	if (!ctx)
		return;
	if (ctx->end)
		sv_regex_unref(ctx->end);
	if (ctx->reg_all)
		sv_regex_unref(ctx->reg_all);
	g_slist_free(ctx->once_seen);
	g_free(ctx);
}

static void stack_clear(GPtrArray *stack)
{
	if (!stack)
		return;
	for (guint i = 0; i < stack->len; i++) {
		SvContext *c = g_ptr_array_index(stack, i);
		context_destroy(c);
	}
	g_ptr_array_set_size(stack, 0);
}

static void stack_ctx_free(gpointer p)
{
	SvStackCtx *s = p;
	if (!s)
		return;
	if (s->end)
		sv_regex_unref(s->end);
	if (s->once_seen)
		g_ptr_array_free(s->once_seen, TRUE);
	g_free(s);
}

static void line_cache_free(gpointer p)
{
	SvLineCache *c = p;
	if (!c)
		return;
	if (c->start_ctx)
		g_ptr_array_free(c->start_ctx, TRUE);
	g_free(c);
}

static gboolean context_extends_parent(SvContext *c)
{
	if (!c->parent || !c->parent->parent)
		return TRUE;
	return (c->def->flags & SV_CONTEXT_EXTEND_PARENT) != 0;
}

static gboolean context_can_end_by_ancestor(SvContext *c)
{
	if (!c->parent || !c->parent->parent)
		return FALSE;
	if ((c->def->flags & SV_CONTEXT_EXTEND_PARENT) && c->all_ancestors_extend)
		return FALSE;
	return TRUE;
}

static gboolean context_ends_parent(SvContext *c)
{
	if (!c->parent || !c->parent->parent)
		return FALSE;
	return (c->def->flags & SV_CONTEXT_END_PARENT) != 0;
}

static gboolean context_end_at_line_end(SvContext *c)
{
	return c->parent && (c->def->flags & SV_CONTEXT_END_AT_LINE_END);
}

static int byte_to_char(const char *text, int byte_pos)
{
	return (int)g_utf8_strlen(text, byte_pos);
}

static int next_utf8_byte(const char *text, int pos, int byte_len)
{
	if (pos >= byte_len)
		return byte_len + 1;
	const char *next = g_utf8_next_char(text + pos);
	int np = (int)(next - text);
	if (np <= pos || np > byte_len)
		np = byte_len;
	return np;
}

static guint hash_text(const char *text, int byte_len)
{
	guint h = 2166136261u;
	for (int i = 0; i < byte_len; i++) {
		h ^= (guint8)text[i];
		h *= 16777619u;
	}
	return h;
}

/* ------------------------------------------------------------------ */
/* Tags                                                                */
/* ------------------------------------------------------------------ */

static void set_tag_style(SvHighlighter *h, GtkTextTag *tag, const char *style_id);

static GtkTextTag *get_style_tag(SvHighlighter *h, const char *style_id)
{
	if (!style_id)
		return NULL;
	GtkTextTag *tag = g_hash_table_lookup(h->style_tags, style_id);
	if (tag)
		return tag;
	tag = gtk_text_buffer_create_tag(GTK_TEXT_BUFFER(h->buffer), NULL, NULL);
	if (!tag)
		return NULL;
	g_hash_table_insert(h->style_tags, g_strdup(style_id), tag);
	g_hash_table_insert(h->tag_set, tag, tag);
	set_tag_style(h, tag, style_id);
	return tag;
}

static GtkTextTag *get_class_tag(SvHighlighter *h, const char *class_name)
{
	if (!class_name)
		return NULL;
	GtkTextTag *tag = g_hash_table_lookup(h->class_tags, class_name);
	if (tag)
		return tag;
	char *tag_name = g_strdup_printf("gtksourceview:context-classes:%s", class_name);
	tag = gtk_text_buffer_create_tag(GTK_TEXT_BUFFER(h->buffer), tag_name, NULL);
	g_free(tag_name);
	if (!tag)
		return NULL;
	g_hash_table_insert(h->class_tags, g_strdup(class_name), tag);
	g_hash_table_insert(h->tag_set, tag, tag);
	return tag;
}

static void set_tag_style(SvHighlighter *h, GtkTextTag *tag, const char *style_id)
{
	gtk_source_style_apply(NULL, tag);
	if (!h->scheme || !h->language || !style_id)
		return;
	const char *current = style_id;
	GtkSourceStyle *style = gtk_source_style_scheme_get_style(h->scheme, current);
	int guard = 0;
	while (!style && guard++ < 50) {
		const char *fallback = gtk_source_language_get_style_fallback(h->language, current);
		if (!fallback || strcmp(fallback, current) == 0)
			break;
		current = fallback;
		style = gtk_source_style_scheme_get_style(h->scheme, current);
	}
	if (style)
		gtk_source_style_apply(style, tag);
}

static void refresh_all_tag_styles(SvHighlighter *h)
{
	GHashTableIter it;
	gpointer k, v;
	g_hash_table_iter_init(&it, h->style_tags);
	while (g_hash_table_iter_next(&it, &k, &v))
		set_tag_style(h, (GtkTextTag *)v, (const char *)k);
}

/* ------------------------------------------------------------------ */
/* Context stack snapshots                                             */
/* ------------------------------------------------------------------ */

static GPtrArray *snapshot_stack(SvHighlighter *h)
{
	GPtrArray *arr = g_ptr_array_new_with_free_func(stack_ctx_free);
	for (guint i = 0; i < h->stack->len; i++) {
		SvContext *c = g_ptr_array_index(h->stack, i);
		SvStackCtx *s = g_new0(SvStackCtx, 1);
		s->def = c->def;
		s->style = c->style;
		s->ignore_children_style = c->ignore_children_style;
		s->all_ancestors_extend = c->all_ancestors_extend;
		s->end = c->end ? sv_regex_ref(c->end) : NULL;
		s->depth = c->depth;
		s->reg_all_owned = c->reg_all_owned;
		s->once_seen = g_ptr_array_new();
		for (GSList *l = c->once_seen; l; l = l->next)
			g_ptr_array_add(s->once_seen, l->data);
		g_ptr_array_add(arr, s);
	}
	return arr;
}

static gboolean style_equal(const char *a, const char *b)
{
	if (a == b)
		return TRUE;
	if (!a || !b)
		return FALSE;
	return strcmp(a, b) == 0;
}

static gboolean stack_matches_snapshot(GPtrArray *stack, GPtrArray *snap)
{
	if (!snap || stack->len != snap->len)
		return FALSE;
	for (guint i = 0; i < stack->len; i++) {
		SvContext *c = g_ptr_array_index(stack, i);
		SvStackCtx *s = g_ptr_array_index(snap, i);
		if (c->def != s->def)
			return FALSE;
		if (!style_equal(c->style, s->style))
			return FALSE;
		if (c->ignore_children_style != s->ignore_children_style ||
		    c->all_ancestors_extend != s->all_ancestors_extend ||
		    c->depth != s->depth)
			return FALSE;
		const char *pe = c->end ? sv_regex_get_pattern(c->end) : NULL;
		const char *se = s->end ? sv_regex_get_pattern(s->end) : NULL;
		if (!style_equal(pe, se))
			return FALSE;
		guint n_once = 0;
		for (GSList *l = c->once_seen; l; l = l->next)
			n_once++;
		if (n_once != (s->once_seen ? s->once_seen->len : 0))
			return FALSE;
		guint idx = 0;
		for (GSList *l = c->once_seen; l; l = l->next, idx++) {
			if (g_ptr_array_index(s->once_seen, idx) != l->data)
				return FALSE;
		}
	}
	return TRUE;
}

static SvRegex *create_reg_all(SvHighlighter *h, SvContext *context, SvContextDefinition *def);

static SvContext *context_new(SvHighlighter *h, SvContext *parent, SvContextDefinition *def,
			      const char *style, gboolean ignore_children, const char *line_text)
{
	SvContext *c = g_new0(SvContext, 1);
	c->def = def;
	c->parent = parent;
	c->style = style;
	c->ignore_children_style = ignore_children;
	if (parent && parent->ignore_children_style) {
		c->style = NULL;
		c->ignore_children_style = TRUE;
	}
	if (!parent || (parent->all_ancestors_extend && context_extends_parent(parent)))
		c->all_ancestors_extend = TRUE;
	c->depth = parent ? parent->depth + 1 : 0;
	if (line_text && def->type == SV_CONTEXT_TYPE_CONTAINER && def->end) {
		if (sv_regex_is_resolved(def->end))
			c->end = sv_regex_ref(def->end);
		else
			c->end = sv_regex_resolve(def->end, def->start, line_text);
	}
	if (context_can_end_by_ancestor(c) ||
	    (def->type == SV_CONTEXT_TYPE_CONTAINER && def->end && !sv_regex_is_resolved(def->end))) {
		c->reg_all = create_reg_all(h, c, NULL);
		c->reg_all_owned = 1;
	} else {
		if (!def->reg_all)
			def->reg_all = create_reg_all(h, NULL, def);
		c->reg_all = def->reg_all ? sv_regex_ref(def->reg_all) : NULL;
		c->reg_all_owned = 0;
	}
	(void)h;
	return c;
}

typedef struct {
	GSList *stack; /* GSList of GSList* child lists */
	int guard;
} SvDefIter;

static void def_iter_init(SvDefIter *it, SvContextDefinition *def)
{
	it->guard = 0;
	it->stack = g_slist_prepend(NULL, def->children);
}

static SvDefinitionChild *def_iter_next(SvDefIter *it)
{
	while (it->stack) {
		GSList *list = it->stack->data;
		if (!list) {
			GSList *link = it->stack;
			it->stack = g_slist_next(it->stack);
			g_slist_free_1(link);
			continue;
		}
		SvDefinitionChild *ch = list->data;
		it->stack->data = g_slist_next(list);
		if (!ch)
			continue;
		if (ch->is_ref_all && ch->u.def) {
			if (++it->guard > 10000)
				continue;
			it->stack = g_slist_prepend(it->stack, ch->u.def->children);
			continue;
		}
		if (!ch->resolved || !ch->u.def)
			continue;
		return ch;
	}
	return NULL;
}

static void def_iter_destroy(SvDefIter *it)
{
	if (it->stack) {
		g_slist_free(it->stack);
		it->stack = NULL;
	}
}

static SvRegex *create_reg_all(SvHighlighter *h, SvContext *context, SvContextDefinition *def)
{
	if (def == NULL)
		def = context->def;
	GString *all = g_string_new("(");
	gboolean any = FALSE;
	if (def->type == SV_CONTEXT_TYPE_CONTAINER && def->end) {
		SvRegex *end = sv_regex_is_resolved(def->end) ? def->end :
			(context ? context->end : NULL);
		if (end) {
			g_string_append(all, sv_regex_get_pattern(end));
			g_string_append_c(all, '|');
			any = TRUE;
		}
	}
	if (context) {
		SvContext *tmp = context;
		while (context_can_end_by_ancestor(tmp)) {
			if (!context_extends_parent(tmp)) {
				SvContext *p = tmp->parent;
				if (p->end) {
					g_string_append(all, sv_regex_get_pattern(p->end));
					g_string_append_c(all, '|');
					any = TRUE;
				} else if (context_end_at_line_end(p)) {
					g_string_append(all, "$|");
					any = TRUE;
				}
			}
			tmp = tmp->parent;
		}
	}
	SvDefIter it;
	def_iter_init(&it, def);
	SvDefinitionChild *ch;
	while ((ch = def_iter_next(&it)) != NULL) {
		if (!ch->u.def)
			continue;
		SvRegex *r = ch->u.def->type == SV_CONTEXT_TYPE_CONTAINER ?
			ch->u.def->start : ch->u.def->match;
		if (r && sv_regex_is_resolved(r)) {
			g_string_append(all, sv_regex_get_pattern(r));
			g_string_append_c(all, '|');
			any = TRUE;
		}
	}
	def_iter_destroy(&it);
	if (any && all->len > 0 && all->str[all->len - 1] == '|')
		g_string_truncate(all, all->len - 1);
	else {
		/* Nothing can happen in this context. */
		g_string_append(all, "(?!)");
	}
	g_string_append_c(all, ')');
	SvRegex *re = sv_regex_new(all->str, 0, FALSE, NULL);
	g_string_free(all, TRUE);
	if (!re && h)
		g_warning("failed to compile combined context regex");
	return re;
}

/* ------------------------------------------------------------------ */
/* Line scanning                                                       */
/* ------------------------------------------------------------------ */

static const char *effective_style(SvContext *ctx, const SvDefinitionChild *ch,
				   SvContextDefinition *def)
{
	if (ch) {
		if (ch->override_style)
			return ch->style;
		return def->default_style;
	}
	return ctx ? ctx->style : def->default_style;
}

static SvLineSpan *span_add(GPtrArray *spans, int start, int end, int priority,
			    const char *style, GSList *classes)
{
	if (end < start)
		end = start;
	SvLineSpan *s = g_new0(SvLineSpan, 1);
	s->start = start;
	s->end = end;
	s->priority = priority;
	s->style = style;
	s->classes = classes;
	g_ptr_array_add(spans, s);
	return s;
}

static void apply_sub_patterns_spans(SvHighlighter *h, GPtrArray *spans, SvContext *ctx,
				     SvContextDefinition *def, SvRegex *regex,
				     const char *line_text, SvSubPatternWhere where,
				     int priority)
{
	(void)h;
	for (GSList *l = def->sub_patterns; l; l = l->next) {
		SvSubPatternDef *sp = l->data;
		if (sp->where != where)
			continue;
		int start = -1, end = -1;
		if (sp->is_named)
			sv_regex_fetch_named_pos(regex, line_text, sp->name, &start, &end);
		else
			sv_regex_fetch_pos(regex, line_text, sp->num, &start, &end);
		if (start >= 0 && end > start)
			span_add(spans, start, end, priority, sp->style, sp->classes);
	}
	(void)ctx;
}

static gboolean add_once_seen(SvContext *ctx, SvContextDefinition *def)
{
	for (GSList *l = ctx->once_seen; l; l = l->next)
		if (l->data == def)
			return TRUE;
	ctx->once_seen = g_slist_prepend(ctx->once_seen, def);
	return FALSE;
}

static gboolean once_seen(SvContext *ctx, SvContextDefinition *def)
{
	for (GSList *l = ctx->once_seen; l; l = l->next)
		if (l->data == def)
			return TRUE;
	return FALSE;
}

static SvContext *ancestor_context_ends_here(SvContext *state, const char *text,
					     int byte_len, int pos)
{
	GPtrArray *check = g_ptr_array_new();
	SvContext *current = state;
	while (context_can_end_by_ancestor(current)) {
		if (!context_extends_parent(current))
			g_ptr_array_add(check, current->parent);
		current = current->parent;
	}
	SvContext *terminating = NULL;
	/* Check shallowest (highest ancestor) first, matching upstream order. */
	for (gint i = (gint)check->len - 1; i >= 0; i--) {
		SvContext *c = g_ptr_array_index(check, i);
		if (c->end && sv_regex_is_resolved(c->end) &&
		    sv_regex_match(c->end, text, byte_len, pos)) {
			terminating = c;
			break;
		}
	}
	g_ptr_array_free(check, TRUE);
	return terminating;
}

static void close_top_context(SvHighlighter *h, GPtrArray *spans, GPtrArray *stack,
			      int char_end)
{
	(void)h;
	(void)spans;
	if (!stack || stack->len <= 1)
		return;
	SvContext *c = g_ptr_array_index(stack, stack->len - 1);
	if (c->cur_span && char_end < c->cur_span->end)
		c->cur_span->end = char_end;
	g_ptr_array_set_size(stack, stack->len - 1);
	context_destroy(c);
}

static void pop_context_chain(GPtrArray *stack, int char_end)
{
	/* Pop the top context. If the popped context has END_PARENT (and is not
	 * a direct child of the root), keep popping ancestors while their own
	 * definitions request END_PARENT as well. */
	if (stack->len <= 1)
		return;
	SvContext *c = g_ptr_array_index(stack, stack->len - 1);
	gboolean ep = context_ends_parent(c);
	if (c->cur_span && char_end < c->cur_span->end)
		c->cur_span->end = char_end;
	g_ptr_array_set_size(stack, stack->len - 1);
	context_destroy(c);
	while (ep && stack->len > 1) {
		c = g_ptr_array_index(stack, stack->len - 1);
		ep = context_ends_parent(c);
		if (c->cur_span && char_end < c->cur_span->end)
			c->cur_span->end = char_end;
		g_ptr_array_set_size(stack, stack->len - 1);
		context_destroy(c);
	}
}

static void scan_line(SvHighlighter *h, GPtrArray *stack, GPtrArray *spans,
		      const char *text, int byte_len, int char_len,
		      gboolean first_line, int line_index)
{
	int pos = 0;
	int iterations = 0;
	while (pos <= byte_len) {
		if (++iterations > MAX_ITER_PER_LINE)
			break;
		SvContext *state = g_ptr_array_index(stack, stack->len - 1);
		if (state->reg_all) {
			if (!sv_regex_match(state->reg_all, text, byte_len, pos))
				break;
			int mstart = -1, mend = -1;
			sv_regex_fetch_pos_bytes(state->reg_all, 0, &mstart, &mend);
			if (mstart < pos || mstart < 0)
				break;
			pos = mstart;
		}
		if (context_can_end_by_ancestor(state)) {
			SvContext *term = ancestor_context_ends_here(state, text, byte_len, pos);
			if (term) {
				int term_char = byte_to_char(text, pos);
				while (stack->len > 1) {
					SvContext *top = g_ptr_array_index(stack, stack->len - 1);
					if (top == term)
						break;
					close_top_context(h, spans, stack, term_char);
				}
				continue;
			}
		}
		gboolean context_end_found = FALSE;
		if (state->def->type == SV_CONTEXT_TYPE_CONTAINER && state->def->end &&
		    state->end && sv_regex_is_resolved(state->end))
			context_end_found = sv_regex_match(state->end, text, byte_len, pos);

		gboolean started = FALSE;
		SvDefIter it;
		def_iter_init(&it, state->def);
		SvDefinitionChild *ch;
		while ((ch = def_iter_next(&it)) != NULL) {
			SvContextDefinition *cd = ch->u.def;
			if (!cd)
				continue;
			if (!(cd->flags & SV_CONTEXT_EXTEND_PARENT) && context_end_found)
				continue;
			if ((cd->flags & SV_CONTEXT_FIRST_LINE_ONLY) && !first_line)
				continue;
			if ((cd->flags & SV_CONTEXT_ONCE_ONLY) && once_seen(state, cd))
				continue;

			if (cd->type == SV_CONTEXT_TYPE_SIMPLE) {
				if (!cd->match)
					continue;
				if (!sv_regex_match(cd->match, text, byte_len, pos))
					continue;
				int ms = -1, me = -1;
				sv_regex_fetch_pos_bytes(cd->match, 0, &ms, &me);
				if (me <= ms) {
					if (!(cd->flags & SV_CONTEXT_END_PARENT))
						continue;
					if (byte_to_char(text, ms) == 0 && state->parent == NULL)
						continue;
				}
				int msc = byte_to_char(text, ms);
				int mec = byte_to_char(text, me);
				if (me > ms) {
					const char *style = effective_style(state, ch, cd);
					int prio = (state->depth + 1) * 2;
					span_add(spans, msc, mec, prio, style, cd->classes);
					apply_sub_patterns_spans(h, spans, state, cd, cd->match,
								 text, SV_SUBPATTERN_DEFAULT,
								 prio + 1);
				}
				if (cd->flags & SV_CONTEXT_ONCE_ONLY)
					add_once_seen(state, cd);
				pos = me > ms ? me : next_utf8_byte(text, pos, byte_len);
				if (state->parent && state->parent->parent &&
				    (cd->flags & SV_CONTEXT_END_PARENT)) {
					int pc = byte_to_char(text, pos);
					pop_context_chain(stack, pc);
				}
				started = TRUE;
				break;
			} else {
				if (!cd->start)
					continue;
				if (!sv_regex_match(cd->start, text, byte_len, pos))
					continue;
				int ms = -1, me = -1;
				sv_regex_fetch_pos_bytes(cd->start, 0, &ms, &me);
				int msc = byte_to_char(text, ms);
				int mec = byte_to_char(text, me);
				if (me == pos) {
					if (state->last_zero_def == cd && state->last_zero_pos == pos)
						continue;
					state->last_zero_def = cd;
					state->last_zero_pos = pos;
				}
				const char *style = effective_style(state, ch, cd);
				gboolean ignore_children = ch->override_style ?
					ch->override_style_deep : FALSE;
				SvContext *nc = context_new(h, state, cd, style,
							    ignore_children, text);
				int span_start = msc;
				if ((cd->flags & SV_CONTEXT_STYLE_INSIDE) && mec > msc)
					span_start = mec;
				SvLineSpan *sp = span_add(spans, span_start, char_len,
							  nc->depth * 2, nc->style,
							  cd->classes);
				nc->cur_span = sp;
				apply_sub_patterns_spans(h, spans, nc, cd, cd->start, text,
							 SV_SUBPATTERN_START,
							 nc->depth * 2 + 1);
				if (cd->flags & SV_CONTEXT_ONCE_ONLY)
					add_once_seen(state, cd);
				g_ptr_array_add(stack, nc);
				pos = me;
				started = TRUE;
				break;
			}
		}
		def_iter_destroy(&it);
		if (started)
			continue;
		if (context_end_found) {
			/* Re-match end (a child start match may have overwritten
			 * only its own regex, but be safe). */
			if (!sv_regex_match(state->end, text, byte_len, pos))
				goto advance;
			int ms = -1, me = -1;
			sv_regex_fetch_pos_bytes(state->end, 0, &ms, &me);
			int msc = byte_to_char(text, ms);
			int mec = byte_to_char(text, me);
			if (state->cur_span) {
				if (state->def->flags & SV_CONTEXT_STYLE_INSIDE)
					state->cur_span->end = msc;
				else
					state->cur_span->end = mec;
				if (state->cur_span->end < state->cur_span->start)
					state->cur_span->end = state->cur_span->start;
			}
			apply_sub_patterns_spans(h, spans, state, state->def, state->end,
						 text, SV_SUBPATTERN_END,
						 state->depth * 2 + 1);
			if (stack->len > 1) {
				pop_context_chain(stack, byte_to_char(text, me));
				pos = me;
			} else {
				pos = next_utf8_byte(text, pos, byte_len);
			}
			continue;
		}
advance:
		pos = next_utf8_byte(text, pos, byte_len);
	}
	(void)line_index;
}

/* ------------------------------------------------------------------ */
/* Apply effective styles/classes to buffer line                       */
/* ------------------------------------------------------------------ */

typedef struct {
	int start, end;
	const char *style;
} SvTagInterval;

static int int_cmp(const void *a, const void *b)
{
	int ia = *(const int *)a, ib = *(const int *)b;
	return ia < ib ? -1 : (ia > ib ? 1 : 0);
}

static void apply_line_spans(SvHighlighter *h, GPtrArray *spans, int line_start_char,
			     int line_char_len)
{
	GtkTextBuffer *buffer = GTK_TEXT_BUFFER(h->buffer);
	if (line_char_len <= 0)
		return;
	dtk_text_buffer_remove_tags_in_range(buffer, h->tag_set, line_start_char,
					     line_start_char + line_char_len);
	if (spans->len == 0)
		return;
	GArray *bounds = g_array_new(FALSE, FALSE, sizeof(int));
	int zero = 0;
	g_array_append_val(bounds, zero);
	g_array_append_val(bounds, line_char_len);
	for (guint i = 0; i < spans->len; i++) {
		SvLineSpan *s = g_ptr_array_index(spans, i);
		if (s->start > 0 && s->start < line_char_len)
			g_array_append_val(bounds, s->start);
		if (s->end > 0 && s->end < line_char_len)
			g_array_append_val(bounds, s->end);
	}
	g_array_sort(bounds, int_cmp);
	guint w = 1;
	for (guint i = 1; i < bounds->len; i++) {
		int v = g_array_index(bounds, int, i);
		if (v != g_array_index(bounds, int, w - 1))
			g_array_index(bounds, int, w++) = v;
	}
	g_array_set_size(bounds, w);
	if (w < 2) {
		g_array_free(bounds, TRUE);
		return;
	}
	/* Gather class names seen in any span. */
	GPtrArray *class_names = g_ptr_array_new_with_free_func(g_free);
	for (guint i = 0; i < spans->len; i++) {
		SvLineSpan *s = g_ptr_array_index(spans, i);
		for (GSList *l = s->classes; l; l = l->next) {
			SvContextClass *cc = l->data;
			if (!cc || !cc->name)
				continue;
			gboolean found = FALSE;
			for (guint j = 0; j < class_names->len; j++)
				if (strcmp(g_ptr_array_index(class_names, j), cc->name) == 0) {
					found = TRUE;
					break;
				}
			if (!found)
				g_ptr_array_add(class_names, g_strdup(cc->name));
		}
	}
	for (guint bi = 0; bi + 1 < bounds->len; bi++) {
		int a = g_array_index(bounds, int, bi);
		int b = g_array_index(bounds, int, bi + 1);
		if (b <= a)
			continue;
		const char *best_style = NULL;
		int best_prio = -1;
		for (guint i = 0; i < spans->len; i++) {
			SvLineSpan *s = g_ptr_array_index(spans, i);
			if (s->end <= a || s->start >= b)
				continue;
			if (s->style && s->priority > best_prio) {
				best_prio = s->priority;
				best_style = s->style;
			}
		}
		if (best_style) {
			GtkTextTag *tag = get_style_tag(h, best_style);
			if (tag) {
				GtkTextIter si, ei;
				gtk_text_buffer_get_iter_at_offset(buffer, &si, line_start_char + a);
				gtk_text_buffer_get_iter_at_offset(buffer, &ei, line_start_char + b);
				gtk_text_buffer_apply_tag(buffer, tag, &si, &ei);
			}
		}
		for (guint ci = 0; ci < class_names->len; ci++) {
			const char *cn = g_ptr_array_index(class_names, ci);
			int best = -1;
			gboolean enabled = FALSE;
			for (guint i = 0; i < spans->len; i++) {
				SvLineSpan *s = g_ptr_array_index(spans, i);
				if (s->end <= a || s->start >= b)
					continue;
				for (GSList *l = s->classes; l; l = l->next) {
					SvContextClass *cc = l->data;
					if (!cc || !cc->name || strcmp(cc->name, cn) != 0)
						continue;
					if (s->priority >= best) {
						best = s->priority;
						enabled = cc->enabled;
					}
				}
			}
			if (enabled) {
				GtkTextTag *ctag = get_class_tag(h, cn);
				if (ctag) {
					GtkTextIter si, ei;
					gtk_text_buffer_get_iter_at_offset(buffer, &si,
									   line_start_char + a);
					gtk_text_buffer_get_iter_at_offset(buffer, &ei,
									   line_start_char + b);
					gtk_text_buffer_apply_tag(buffer, ctag, &si, &ei);
				}
			}
		}
	}
	g_ptr_array_free(class_names, TRUE);
	g_array_free(bounds, TRUE);
}

/* ------------------------------------------------------------------ */
/* Highlight update                                                    */
/* ------------------------------------------------------------------ */

static GPtrArray *stack_from_snapshot(SvHighlighter *h, GPtrArray *snap)
{
	GPtrArray *stack = g_ptr_array_new();
	if (!snap || snap->len == 0) {
		if (h->root_def) {
			SvContext *root = context_new(h, NULL, h->root_def, NULL, FALSE, NULL);
			g_ptr_array_add(stack, root);
		}
		return stack;
	}
	for (guint i = 0; i < snap->len; i++) {
		SvStackCtx *s = g_ptr_array_index(snap, i);
		SvContext *c = g_new0(SvContext, 1);
		c->def = s->def;
		c->parent = stack->len ? g_ptr_array_index(stack, stack->len - 1) : NULL;
		c->style = s->style;
		c->ignore_children_style = s->ignore_children_style;
		c->all_ancestors_extend = s->all_ancestors_extend;
		c->end = s->end ? sv_regex_ref(s->end) : NULL;
		c->depth = s->depth;
		if (s->once_seen) {
			for (guint j = 0; j < s->once_seen->len; j++)
				c->once_seen = g_slist_append(c->once_seen,
							      g_ptr_array_index(s->once_seen, j));
		}
		if (context_can_end_by_ancestor(c) ||
		    (c->def->type == SV_CONTEXT_TYPE_CONTAINER && c->def->end &&
		     !sv_regex_is_resolved(c->def->end))) {
			c->reg_all = create_reg_all(h, c, NULL);
			c->reg_all_owned = 1;
		} else {
			if (!c->def->reg_all)
				c->def->reg_all = create_reg_all(h, NULL, c->def);
			c->reg_all = c->def->reg_all ? sv_regex_ref(c->def->reg_all) : NULL;
			c->reg_all_owned = 0;
		}
		g_ptr_array_add(stack, c);
	}
	return stack;
}

static void migrate_stack(GPtrArray *dst, GPtrArray *src)
{
	/* Move context objects from src to dst (clearing src without freeing). */
	g_ptr_array_set_size(dst, 0);
	for (guint i = 0; i < src->len; i++)
		g_ptr_array_add(dst, g_ptr_array_index(src, i));
	g_ptr_array_set_size(src, 0);
}

static void clear_cache(SvHighlighter *h)
{
	if (!h->cache)
		return;
	g_ptr_array_set_size(h->cache, 0);
}

static void update_highlight(SvHighlighter *h)
{
	if (h->updating)
		return;
	if (!h->buffer)
		return;
	GtkTextBuffer *buffer = GTK_TEXT_BUFFER(h->buffer);
	if (!h->syntax_enabled || !h->language || !h->ctx_data || !h->root_def) {
		if (h->tag_set)
			dtk_text_buffer_remove_tags_in_range(buffer, h->tag_set, 0,
							     gtk_text_buffer_get_char_count(buffer));
		stack_clear(h->stack);
		clear_cache(h);
		h->dirty_from = -1;
		return;
	}
	if (h->dirty_from < 0)
		return;
	int dirty_line = h->dirty_from;
	h->dirty_from = -1;
	h->updating = TRUE;
	h->updated_valid = FALSE;
	int full_len = 0, full_chars = 0;
	const char *full = dtk_text_buffer_peek_text(buffer, &full_len, &full_chars);
	if (!full) {
		full = "";
		full_len = 0;
	}
	int total_lines = 1;
	for (int i = 0; i < full_len; i++)
		if (full[i] == '\n') total_lines++;
	while (h->cache->len > (guint)total_lines)
		g_ptr_array_remove_index(h->cache, h->cache->len - 1);
	while (h->cache->len < (guint)total_lines)
		g_ptr_array_add(h->cache, NULL);
	if (dirty_line >= total_lines)
		dirty_line = total_lines - 1;
	if (dirty_line < 0)
		dirty_line = 0;

	/* Find byte offset and char offset of dirty line start. */
	int line_idx = 0;
	int line_start_byte = 0;
	int line_start_char = 0;
	for (int i = 0; i < full_len && line_idx < dirty_line; i++) {
		if (full[i] == '\n') {
			line_idx++;
			line_start_byte = i + 1;
			line_start_char++;
		} else if (((unsigned char)full[i] & 0xc0) != 0x80) {
			line_start_char++;
		}
	}

	/* Resume stack for dirty line from its preserved start snapshot. */
	SvLineCache *dirty_cache = h->cache->len > (guint)dirty_line ?
		g_ptr_array_index(h->cache, dirty_line) : NULL;
	GPtrArray *resume_snap = dirty_cache ? dirty_cache->start_ctx : NULL;
	stack_clear(h->stack);
	if (resume_snap && resume_snap->len > 0) {
		GPtrArray *tmp = stack_from_snapshot(h, resume_snap);
		migrate_stack(h->stack, tmp);
		g_ptr_array_free(tmp, TRUE);
	} else if (h->root_def) {
		SvContext *root = context_new(h, NULL, h->root_def, NULL, FALSE, NULL);
		g_ptr_array_add(h->stack, root);
	}

	GPtrArray *spans = g_ptr_array_new_with_free_func(line_span_free);
	int byte_pos = line_start_byte;
	int char_pos = line_start_char;
	gboolean stopped = FALSE;
	for (int li = dirty_line; li < total_lines && byte_pos <= full_len; li++) {
		int line_end = byte_pos;
		while (line_end < full_len && full[line_end] != '\n')
			line_end++;
		int raw_len = line_end - byte_pos;
		/* Strip a trailing CR from the logical line text. */
		int view_len = raw_len;
		if (view_len > 0 && full[byte_pos + view_len - 1] == '\r')
			view_len--;
		char *line_text = g_strndup(full + byte_pos, (gsize)view_len);
		int char_len = (int)g_utf8_strlen(line_text, -1);
		guint th = hash_text(line_text, view_len);
		SvLineCache *entry = h->cache->len > (guint)li ?
			g_ptr_array_index(h->cache, li) : NULL;
		if (li != dirty_line && entry && entry->valid &&
		    entry->text_hash == th && entry->start_ctx &&
		    stack_matches_snapshot(h->stack, entry->start_ctx)) {
			g_free(line_text);
			stopped = TRUE;
			break;
		}
		if (!entry) {
			entry = g_new0(SvLineCache, 1);
			g_ptr_array_index(h->cache, li) = entry;
		}
		if (entry->start_ctx)
			g_ptr_array_free(entry->start_ctx, TRUE);
		entry->start_ctx = snapshot_stack(h);
		entry->text_hash = th;
		entry->valid = TRUE;
		line_span_array_clear(spans);
		/* Create spans for currently active contexts (including root). */
		for (guint i = 0; i < h->stack->len; i++) {
			SvContext *ctx = g_ptr_array_index(h->stack, i);
			SvLineSpan *sp = span_add(spans, 0, char_len, ctx->depth * 2,
						  ctx->style, ctx->def->classes);
			ctx->cur_span = sp;
		}
		/* Reset per-line zero-length tracking on active contexts. */
		for (guint i = 0; i < h->stack->len; i++) {
			SvContext *ctx = g_ptr_array_index(h->stack, i);
			ctx->last_zero_pos = -1;
			ctx->last_zero_def = NULL;
		}
		scan_line(h, h->stack, spans, line_text, view_len, char_len,
			  li == 0, li);
		for (guint i = 0; i < h->stack->len; i++) {
			SvContext *ctx = g_ptr_array_index(h->stack, i);
			if (ctx->cur_span && ctx->cur_span->end > char_len)
				ctx->cur_span->end = char_len;
		}
		/* End-of-line context closure (end-at-line-end and non-extending). */
		SvContext *cur = g_ptr_array_index(h->stack, h->stack->len - 1);
		SvContext *terminating = NULL;
		while (cur) {
			if (context_end_at_line_end(cur))
				terminating = cur;
			else if (!context_can_end_by_ancestor(cur))
				break;
			cur = cur->parent;
		}
		if (terminating) {
			while (h->stack->len > 1) {
				SvContext *top = g_ptr_array_index(h->stack, h->stack->len - 1);
				if (top == terminating)
					break;
				close_top_context(h, spans, h->stack, char_len);
			}
			if (h->stack->len > 1) {
				/* close terminating context itself */
				SvContext *top = g_ptr_array_index(h->stack, h->stack->len - 1);
				if (top->cur_span && top->cur_span->end > char_len)
					top->cur_span->end = char_len;
				g_ptr_array_set_size(h->stack, h->stack->len - 1);
				context_destroy(top);
			}
		}
		apply_line_spans(h, spans, char_pos, char_len);
		if (!h->updated_valid) {
			h->updated_start = char_pos;
			h->updated_valid = TRUE;
		}
		h->updated_end = char_pos + char_len;
		g_free(line_text);
		if (line_end >= full_len) {
			byte_pos = full_len + 1;
			break;
		}
		int eol_chars = 1;
		if (line_end > byte_pos && full[line_end - 1] == '\r')
			eol_chars = 2;
		char_pos += char_len + eol_chars;
		byte_pos = line_end + 1;
	}
	g_ptr_array_free(spans, TRUE);
	(void)stopped;
	h->updating = FALSE;
}

/* ------------------------------------------------------------------ */
/* Public highlighter API used by GtkSourceBuffer                      */
/* ------------------------------------------------------------------ */

SvHighlighter *sv_highlighter_new(GtkSourceBuffer *buffer)
{
	SvHighlighter *h = g_new0(SvHighlighter, 1);
	h->buffer = buffer;
	h->syntax_enabled = TRUE;
	h->dirty_from = 0;
	h->stack = g_ptr_array_new();
	h->cache = g_ptr_array_new_with_free_func(line_cache_free);
	h->style_tags = g_hash_table_new_full(g_str_hash, g_str_equal, g_free, NULL);
	h->class_tags = g_hash_table_new_full(g_str_hash, g_str_equal, g_free, NULL);
	h->tag_set = g_hash_table_new(g_direct_hash, g_direct_equal);
	return h;
}

static void rebuild_ctx_defs(SvHighlighter *h)
{
	if (h->ctx_data) {
		sv_context_data_unref(h->ctx_data);
		h->ctx_data = NULL;
	}
	h->root_def = NULL;
	if (!h->language)
		return;
	h->ctx_data = sv_language_get_context_data(h->language);
	if (!h->ctx_data)
		return;
	char *root_id = g_strdup_printf("%s:%s", h->language->id, h->language->id);
	h->root_def = g_hash_table_lookup(h->ctx_data->definitions, root_id);
	g_free(root_id);
}

void sv_highlighter_free(SvHighlighter *h)
{
	if (!h)
		return;
	stack_clear(h->stack);
	g_ptr_array_free(h->stack, TRUE);
	g_ptr_array_free(h->cache, TRUE);
	if (h->ctx_data)
		sv_context_data_unref(h->ctx_data);
	if (h->language)
		g_object_unref(h->language);
	if (h->scheme)
		g_object_unref(h->scheme);
	g_hash_table_destroy(h->style_tags);
	g_hash_table_destroy(h->class_tags);
	g_hash_table_destroy(h->tag_set);
	g_free(h);
}

static void clear_engine_tags(SvHighlighter *h)
{
	if (!h->buffer)
		return;
	dtk_text_buffer_remove_tags_in_range(GTK_TEXT_BUFFER(h->buffer), h->tag_set, 0,
					     gtk_text_buffer_get_char_count(GTK_TEXT_BUFFER(h->buffer)));
}

void sv_highlighter_set_language(SvHighlighter *h, GtkSourceLanguage *language)
{
	if (h->language == language)
		return;
	clear_engine_tags(h);
	stack_clear(h->stack);
	clear_cache(h);
	if (h->language)
		g_object_unref(h->language);
	h->language = language ? g_object_ref(language) : NULL;
	rebuild_ctx_defs(h);
	refresh_all_tag_styles(h);
	h->dirty_from = 0;
}

void sv_highlighter_set_style_scheme(SvHighlighter *h, GtkSourceStyleScheme *scheme)
{
	if (h->scheme == scheme)
		return;
	if (h->scheme)
		g_object_unref(h->scheme);
	h->scheme = scheme ? g_object_ref(scheme) : NULL;
	refresh_all_tag_styles(h);
}

void sv_highlighter_set_syntax_enabled(SvHighlighter *h, gboolean enabled)
{
	enabled = enabled != FALSE;
	if (h->syntax_enabled == enabled)
		return;
	h->syntax_enabled = enabled;
	if (!enabled) {
		clear_engine_tags(h);
		stack_clear(h->stack);
		clear_cache(h);
		h->dirty_from = -1;
	} else {
		h->dirty_from = 0;
	}
}

void sv_highlighter_notify_full_change(SvHighlighter *h)
{
	clear_engine_tags(h);
	clear_cache(h);
	stack_clear(h->stack);
	h->dirty_from = 0;
}

void sv_highlighter_notify_change(SvHighlighter *h, int start_offset, int removed_chars,
				  int added_chars, int removed_newlines, int added_newlines)
{
	(void)removed_chars;
	(void)added_chars;
	if (!h->buffer)
		return;
	GtkTextBuffer *buffer = GTK_TEXT_BUFFER(h->buffer);
	int full_len = 0;
	const char *full = dtk_text_buffer_peek_text(buffer, &full_len, NULL);
	if (!full) {
		full = "";
		full_len = 0;
	}
	int line_count = 1;
	int L = 0;
	int cur_char = 0;
	int cur_line = 0;
	for (int i = 0; i < full_len;) {
		unsigned char c = (unsigned char)full[i];
		if ((c & 0xc0) != 0x80) {
			if (cur_char >= start_offset && cur_char == start_offset)
				L = cur_line;
			cur_char++;
		}
		if (c == '\n') {
			cur_line++;
			line_count++;
		}
		i++;
	}
	int old_count = (int)h->cache->len;
	if (line_count > old_count)
		for (int i = old_count; i < line_count; i++)
			g_ptr_array_add(h->cache, NULL);
	if (L >= 0 && (guint)L < h->cache->len) {
		SvLineCache *entry = g_ptr_array_index(h->cache, L);
		if (entry) {
			entry->valid = FALSE;
			entry->text_hash = 0;
		}
	}
	if (removed_newlines > 0) {
		for (int k = 0; k < removed_newlines && L + 1 < (int)h->cache->len; k++)
			g_ptr_array_remove_index(h->cache, L + 1);
	}
	if (added_newlines > 0) {
		int insert_at = L + 1;
		if (insert_at > (int)h->cache->len)
			insert_at = (int)h->cache->len;
		for (int k = 0; k < added_newlines; k++)
			g_ptr_array_insert(h->cache, insert_at + k, NULL);
	}
	while ((int)h->cache->len > line_count)
		g_ptr_array_remove_index(h->cache, h->cache->len - 1);
	while ((int)h->cache->len < line_count)
		g_ptr_array_add(h->cache, NULL);
	if (L < 0) L = 0;
	if (L >= line_count) L = line_count - 1;
	if (h->dirty_from < 0 || L < h->dirty_from)
		h->dirty_from = L;
}

void sv_highlighter_update(SvHighlighter *h)
{
	update_highlight(h);
}

void sv_highlighter_ensure(SvHighlighter *h)
{
	if (h->dirty_from >= 0)
		update_highlight(h);
}

char **sv_highlighter_get_classes_at_iter(SvHighlighter *h, const GtkTextIter *iter)
{
	if (!h || !iter)
		return NULL;
	GPtrArray *out = g_ptr_array_new();
	GHashTableIter it;
	gpointer k, v;
	g_hash_table_iter_init(&it, h->class_tags);
	while (g_hash_table_iter_next(&it, &k, &v)) {
		GtkTextTag *tag = v;
		if (gtk_text_iter_has_tag(iter, tag))
			g_ptr_array_add(out, g_strdup((const char *)k));
	}
	if (out->len == 0) {
		g_ptr_array_free(out, TRUE);
		return NULL;
	}
	g_ptr_array_add(out, NULL);
	return (char **)g_ptr_array_free(out, FALSE);
}

gboolean sv_highlighter_take_updated_range(SvHighlighter *h, int *start_char, int *end_char)
{
	if (!h || !h->updated_valid)
		return FALSE;
	if (start_char)
		*start_char = h->updated_start;
	if (end_char)
		*end_char = h->updated_end;
	h->updated_valid = FALSE;
	return TRUE;
}
