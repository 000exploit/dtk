/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK GtkFilter, GtkStringFilter and GtkFilterListModel. */
#include "gtk-private.h"

#include <gtk/gtkstringfilter.h>
#include <gtk/gtkstringlist.h>

#include <string.h>

GType gtk_string_filter_match_mode_get_type(void)
{
	static const GEnumValue values[] = {
		{ GTK_STRING_FILTER_MATCH_MODE_EXACT, "GTK_STRING_FILTER_MATCH_MODE_EXACT", "exact" },
		{ GTK_STRING_FILTER_MATCH_MODE_SUBSTRING, "GTK_STRING_FILTER_MATCH_MODE_SUBSTRING", "substring" },
		{ GTK_STRING_FILTER_MATCH_MODE_PREFIX, "GTK_STRING_FILTER_MATCH_MODE_PREFIX", "prefix" },
		{ 0, NULL, NULL }
	};
	static GType type = 0;
	if (!type)
		type = g_enum_register_static("GtkStringFilterMatchMode", values);
	return type;
}

GType gtk_filter_match_get_type(void)
{
	static const GEnumValue values[] = {
		{ GTK_FILTER_MATCH_SOME, "GTK_FILTER_MATCH_SOME", "some" },
		{ GTK_FILTER_MATCH_NONE, "GTK_FILTER_MATCH_NONE", "none" },
		{ GTK_FILTER_MATCH_ALL, "GTK_FILTER_MATCH_ALL", "all" },
		{ 0, NULL, NULL }
	};
	static GType type = 0;
	if (!type)
		type = g_enum_register_static("GtkFilterMatch", values);
	return type;
}

GType gtk_filter_change_get_type(void)
{
	static const GEnumValue values[] = {
		{ GTK_FILTER_CHANGE_DIFFERENT, "GTK_FILTER_CHANGE_DIFFERENT", "different" },
		{ GTK_FILTER_CHANGE_LESS_STRICT, "GTK_FILTER_CHANGE_LESS_STRICT", "less-strict" },
		{ GTK_FILTER_CHANGE_MORE_STRICT, "GTK_FILTER_CHANGE_MORE_STRICT", "more-strict" },
		{ GTK_FILTER_CHANGE_DIFFERENT_REWATCH, "GTK_FILTER_CHANGE_DIFFERENT_REWATCH", "different-rewatch" },
		{ GTK_FILTER_CHANGE_LESS_STRICT_REWATCH, "GTK_FILTER_CHANGE_LESS_STRICT_REWATCH", "less-strict-rewatch" },
		{ GTK_FILTER_CHANGE_MORE_STRICT_REWATCH, "GTK_FILTER_CHANGE_MORE_STRICT_REWATCH", "more-strict-rewatch" },
		{ 0, NULL, NULL }
	};
	static GType type = 0;
	if (!type)
		type = g_enum_register_static("GtkFilterChange", values);
	return type;
}

/* ------------------------------------------------------------------ */
/* GtkFilter                                                           */
/* ------------------------------------------------------------------ */

static guint filter_changed_signal = 0;

G_DEFINE_TYPE(GtkFilter, gtk_filter, G_TYPE_OBJECT)

static gboolean gtk_filter_real_match(GtkFilter *self, gpointer item)
{
	(void)self;
	(void)item;
	return TRUE;
}

static GtkFilterMatch gtk_filter_real_get_strictness(GtkFilter *self)
{
	(void)self;
	return GTK_FILTER_MATCH_SOME;
}

static void gtk_filter_class_init(GtkFilterClass *klass)
{
	klass->match = gtk_filter_real_match;
	klass->get_strictness = gtk_filter_real_get_strictness;
	filter_changed_signal = g_signal_new("changed", GTK_TYPE_FILTER, G_SIGNAL_RUN_LAST, 0,
					     NULL, NULL, NULL, G_TYPE_NONE, 1, G_TYPE_INT);
}

static void gtk_filter_init(GtkFilter *self)
{
	(void)self;
}

gboolean gtk_filter_match(GtkFilter *self, gpointer item)
{
	g_return_val_if_fail(GTK_IS_FILTER(self), FALSE);
	GtkFilterClass *klass = GTK_FILTER_GET_CLASS(self);
	if (klass && klass->match)
		return klass->match(self, item);
	return TRUE;
}

GtkFilterMatch gtk_filter_get_strictness(GtkFilter *self)
{
	g_return_val_if_fail(GTK_IS_FILTER(self), GTK_FILTER_MATCH_SOME);
	GtkFilterClass *klass = GTK_FILTER_GET_CLASS(self);
	if (klass && klass->get_strictness)
		return klass->get_strictness(self);
	return GTK_FILTER_MATCH_SOME;
}

void gtk_filter_changed(GtkFilter *self, GtkFilterChange change)
{
	g_return_if_fail(GTK_IS_FILTER(self));
	if (!filter_changed_signal)
		gtk_filter_get_type();
	g_signal_emit(self, filter_changed_signal, 0, change);
}

/* ------------------------------------------------------------------ */
/* GtkStringFilter                                                     */
/* ------------------------------------------------------------------ */

struct _GtkStringFilter {
	GtkFilter parent_instance;
	GtkExpression *expression;
	char *search;
	gboolean ignore_case;
	GtkStringFilterMatchMode match_mode;
};

G_DEFINE_FINAL_TYPE(GtkStringFilter, gtk_string_filter, GTK_TYPE_FILTER)

enum {
	SF_PROP_0,
	SF_PROP_EXPRESSION,
	SF_PROP_SEARCH,
	SF_PROP_IGNORE_CASE,
	SF_PROP_MATCH_MODE,
	N_SF_PROPS
};
static GParamSpec *sf_props[N_SF_PROPS];

static void gtk_string_filter_finalize(GObject *object)
{
	GtkStringFilter *self = GTK_STRING_FILTER(object);
	if (self->expression) {
		gtk_expression_unref(self->expression);
		self->expression = NULL;
	}
	g_free(self->search);
	self->search = NULL;
	G_OBJECT_CLASS(gtk_string_filter_parent_class)->finalize(object);
}

static char *string_filter_item_text(GtkStringFilter *self, gpointer item)
{
	if (self->expression) {
		GValue value = G_VALUE_INIT;
		if (!gtk_expression_evaluate(self->expression, item, &value))
			return NULL;
		char *text = NULL;
		if (G_VALUE_HOLDS_STRING(&value))
			text = g_strdup(g_value_get_string(&value));
		else if (G_VALUE_HOLDS_OBJECT(&value)) {
			GObject *obj = g_value_get_object(&value);
			if (obj && GTK_IS_STRING_OBJECT(obj))
				text = g_strdup(gtk_string_object_get_string(GTK_STRING_OBJECT(obj)));
		}
		g_value_unset(&value);
		return text;
	}
	if (item && G_IS_OBJECT(item) && GTK_IS_STRING_OBJECT(item))
		return g_strdup(gtk_string_object_get_string(GTK_STRING_OBJECT(item)));
	if (item && G_IS_OBJECT(item)) {
		char *s = NULL;
		g_object_get(item, "string", &s, NULL);
		if (!s)
			g_object_get(item, "label", &s, NULL);
		return s;
	}
	return NULL;
}

static gboolean gtk_string_filter_match_impl(GtkFilter *filter, gpointer item)
{
	GtkStringFilter *self = GTK_STRING_FILTER(filter);
	if (!self->search || !*self->search)
		return TRUE;
	char *text = string_filter_item_text(self, item);
	if (!text)
		return FALSE;
	char *hay = self->ignore_case ? g_ascii_strdown(text, -1) : g_strdup(text);
	char *needle = self->ignore_case ? g_ascii_strdown(self->search, -1) :
					  g_strdup(self->search);
	gboolean match = FALSE;
	switch (self->match_mode) {
	case GTK_STRING_FILTER_MATCH_MODE_EXACT:
		match = strcmp(hay, needle) == 0;
		break;
	case GTK_STRING_FILTER_MATCH_MODE_PREFIX:
		match = strncmp(hay, needle, strlen(needle)) == 0;
		break;
	case GTK_STRING_FILTER_MATCH_MODE_SUBSTRING:
	default:
		match = strstr(hay, needle) != NULL;
		break;
	}
	g_free(hay);
	g_free(needle);
	g_free(text);
	return match;
}

static GtkFilterMatch gtk_string_filter_strictness(GtkFilter *filter)
{
	GtkStringFilter *self = GTK_STRING_FILTER(filter);
	return (self->search && *self->search) ? GTK_FILTER_MATCH_SOME : GTK_FILTER_MATCH_ALL;
}

static void gtk_string_filter_get_property(GObject *object, guint prop_id, GValue *value,
					   GParamSpec *pspec)
{
	GtkStringFilter *self = GTK_STRING_FILTER(object);
	(void)pspec;
	switch (prop_id) {
	case SF_PROP_EXPRESSION:
		g_value_set_object(value, self->expression);
		break;
	case SF_PROP_SEARCH:
		g_value_set_string(value, self->search ? self->search : "");
		break;
	case SF_PROP_IGNORE_CASE:
		g_value_set_boolean(value, self->ignore_case);
		break;
	case SF_PROP_MATCH_MODE:
		g_value_set_enum(value, (int)self->match_mode);
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
		break;
	}
}

static void gtk_string_filter_set_property(GObject *object, guint prop_id, const GValue *value,
					   GParamSpec *pspec)
{
	GtkStringFilter *self = GTK_STRING_FILTER(object);
	(void)pspec;
	switch (prop_id) {
	case SF_PROP_EXPRESSION:
		gtk_string_filter_set_expression(self, g_value_get_object(value));
		break;
	case SF_PROP_SEARCH:
		gtk_string_filter_set_search(self, g_value_get_string(value));
		break;
	case SF_PROP_IGNORE_CASE:
		gtk_string_filter_set_ignore_case(self, g_value_get_boolean(value));
		break;
	case SF_PROP_MATCH_MODE:
		gtk_string_filter_set_match_mode(self, (GtkStringFilterMatchMode)g_value_get_enum(value));
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
		break;
	}
}

static void gtk_string_filter_class_init(GtkStringFilterClass *klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS(klass);
	object_class->finalize = gtk_string_filter_finalize;
	object_class->get_property = gtk_string_filter_get_property;
	object_class->set_property = gtk_string_filter_set_property;
	GTK_FILTER_CLASS(klass)->match = gtk_string_filter_match_impl;
	GTK_FILTER_CLASS(klass)->get_strictness = gtk_string_filter_strictness;

	sf_props[SF_PROP_EXPRESSION] =
		g_param_spec_object("expression", "Expression", "Expression",
				    GTK_TYPE_EXPRESSION, G_PARAM_READWRITE);
	sf_props[SF_PROP_SEARCH] =
		g_param_spec_string("search", "Search", "Search", "", G_PARAM_READWRITE);
	sf_props[SF_PROP_IGNORE_CASE] =
		g_param_spec_boolean("ignore-case", "Ignore case", "Ignore case", TRUE,
				     G_PARAM_READWRITE);
	sf_props[SF_PROP_MATCH_MODE] =
		g_param_spec_enum("match-mode", "Match mode", "Match mode",
				  GTK_TYPE_STRING_FILTER_MATCH_MODE,
				  GTK_STRING_FILTER_MATCH_MODE_SUBSTRING, G_PARAM_READWRITE);
	g_object_class_install_properties(object_class, N_SF_PROPS, sf_props);
}

static void gtk_string_filter_init(GtkStringFilter *self)
{
	self->ignore_case = TRUE;
	self->match_mode = GTK_STRING_FILTER_MATCH_MODE_SUBSTRING;
}

GtkStringFilter *gtk_string_filter_new(GtkExpression *expression)
{
	GtkStringFilter *self = g_object_new(GTK_TYPE_STRING_FILTER, NULL);
	if (expression) {
		self->expression = gtk_expression_ref(expression);
		/* consume floating-ish Vala owned reference: new() takes ownership */
		gtk_expression_unref(expression);
	}
	return self;
}

GtkExpression *gtk_string_filter_get_expression(GtkStringFilter *self)
{
	g_return_val_if_fail(GTK_IS_STRING_FILTER(self), NULL);
	return self->expression;
}

void gtk_string_filter_set_expression(GtkStringFilter *self, GtkExpression *expression)
{
	g_return_if_fail(GTK_IS_STRING_FILTER(self));
	if (self->expression == expression)
		return;
	if (self->expression)
		gtk_expression_unref(self->expression);
	self->expression = expression ? gtk_expression_ref(expression) : NULL;
	gtk_filter_changed(GTK_FILTER(self), GTK_FILTER_CHANGE_DIFFERENT);
}

const char *gtk_string_filter_get_search(GtkStringFilter *self)
{
	g_return_val_if_fail(GTK_IS_STRING_FILTER(self), NULL);
	return self->search;
}

void gtk_string_filter_set_search(GtkStringFilter *self, const char *search)
{
	g_return_if_fail(GTK_IS_STRING_FILTER(self));
	if (g_strcmp0(self->search, search) == 0)
		return;
	g_free(self->search);
	self->search = g_strdup(search);
	gtk_filter_changed(GTK_FILTER(self), GTK_FILTER_CHANGE_DIFFERENT);
}

gboolean gtk_string_filter_get_ignore_case(GtkStringFilter *self)
{
	g_return_val_if_fail(GTK_IS_STRING_FILTER(self), FALSE);
	return self->ignore_case;
}

void gtk_string_filter_set_ignore_case(GtkStringFilter *self, gboolean ignore_case)
{
	g_return_if_fail(GTK_IS_STRING_FILTER(self));
	ignore_case = ignore_case != FALSE;
	if (self->ignore_case == ignore_case)
		return;
	self->ignore_case = ignore_case;
	gtk_filter_changed(GTK_FILTER(self), GTK_FILTER_CHANGE_DIFFERENT);
}

GtkStringFilterMatchMode gtk_string_filter_get_match_mode(GtkStringFilter *self)
{
	g_return_val_if_fail(GTK_IS_STRING_FILTER(self), GTK_STRING_FILTER_MATCH_MODE_SUBSTRING);
	return self->match_mode;
}

void gtk_string_filter_set_match_mode(GtkStringFilter *self, GtkStringFilterMatchMode mode)
{
	g_return_if_fail(GTK_IS_STRING_FILTER(self));
	if (self->match_mode == mode)
		return;
	self->match_mode = mode;
	gtk_filter_changed(GTK_FILTER(self), GTK_FILTER_CHANGE_DIFFERENT);
}

/* ------------------------------------------------------------------ */
/* GtkFilterListModel                                                  */
/* ------------------------------------------------------------------ */

#define FLM_INCREMENTAL_CHUNK 64u

struct _GtkFilterListModel {
	GObject parent_instance;
};

enum {
	FLM_PROP_0,
	FLM_PROP_MODEL,
	FLM_PROP_FILTER,
	FLM_PROP_INCREMENTAL,
	FLM_PROP_PENDING,
	FLM_PROP_WATCH_ITEMS,
	FLM_PROP_ITEM_TYPE,
	FLM_PROP_N_ITEMS,
	N_FLM_PROPS
};

typedef struct {
	GListModel *model; /* owned */
	gulong model_handler;
	GtkFilter *filter; /* owned */
	gulong filter_handler;
	GArray *items; /* matching GObject refs in model order */
	GArray *source_positions; /* guint source model position per item */
	gboolean incremental;
	gboolean watch_items;
	guint scan_pos;     /* next model index to evaluate */
	guint pending;      /* model items not yet evaluated */
	guint idle_id;
} GtkFilterListModelPrivate;

static GParamSpec *flm_props[N_FLM_PROPS];

static void filter_list_model_iface_init(GListModelInterface *iface);
static void filter_section_model_iface_init(GtkSectionModelInterface *iface);
static guint flm_items_changed_signal = 0;

G_DEFINE_FINAL_TYPE_WITH_CODE(GtkFilterListModel, gtk_filter_list_model, G_TYPE_OBJECT,
	G_ADD_PRIVATE(GtkFilterListModel)
	G_IMPLEMENT_INTERFACE(G_TYPE_LIST_MODEL, filter_list_model_iface_init)
	G_IMPLEMENT_INTERFACE(GTK_TYPE_SECTION_MODEL, filter_section_model_iface_init))

static GtkFilterListModelPrivate *flm_priv(GtkFilterListModel *self)
{
	return g_type_instance_get_private((GTypeInstance *)self, GTK_TYPE_FILTER_LIST_MODEL);
}

static void flm_item_unref(gpointer item)
{
	if (item && G_IS_OBJECT(item))
		g_object_unref(item);
}

static void flm_set_pending(GtkFilterListModel *self, guint pending)
{
	GtkFilterListModelPrivate *priv = flm_priv(self);
	if (priv->pending == pending)
		return;
	priv->pending = pending;
	g_object_notify_by_pspec(G_OBJECT(self), flm_props[FLM_PROP_PENDING]);
}

static guint flm_model_n(GtkFilterListModel *self)
{
	GtkFilterListModelPrivate *priv = flm_priv(self);
	return priv->model ? g_list_model_get_n_items(priv->model) : 0;
}

static void flm_clear_items(GtkFilterListModel *self, gboolean emit)
{
	GtkFilterListModelPrivate *priv = flm_priv(self);
	guint old_n = priv->items ? priv->items->len : 0;
	if (priv->items) {
		for (guint i = 0; i < old_n; i++)
			flm_item_unref(g_array_index(priv->items, gpointer, i));
		g_array_set_size(priv->items, 0);
	}
	if (priv->source_positions)
		g_array_set_size(priv->source_positions, 0);
	if (emit && old_n > 0) {
		if (!flm_items_changed_signal)
			gtk_filter_list_model_get_type();
		g_list_model_items_changed(G_LIST_MODEL(self), 0, old_n, 0);
		g_object_notify_by_pspec(G_OBJECT(self), flm_props[FLM_PROP_N_ITEMS]);
	}
}

static gboolean flm_idle_cb(gpointer data);

static gboolean flm_schedule_idle(GtkFilterListModel *self)
{
	GtkFilterListModelPrivate *priv = flm_priv(self);
	if (priv->idle_id)
		return TRUE;
	priv->idle_id = g_idle_add(flm_idle_cb, self);
	return priv->idle_id != 0;
}

static void flm_stop_scan(GtkFilterListModel *self)
{
	GtkFilterListModelPrivate *priv = flm_priv(self);
	if (priv->idle_id) {
		g_source_remove(priv->idle_id);
		priv->idle_id = 0;
	}
	priv->scan_pos = 0;
	flm_set_pending(self, 0);
}

static void flm_sync_rebuild(GtkFilterListModel *self)
{
	GtkFilterListModelPrivate *priv = flm_priv(self);
	GArray *new_items = g_array_new(FALSE, FALSE, sizeof(gpointer));
	GArray *new_pos = g_array_new(FALSE, FALSE, sizeof(guint));
	guint n = flm_model_n(self);
	if (priv->model && priv->filter) {
		for (guint i = 0; i < n; i++) {
			gpointer item = g_list_model_get_item(priv->model, i);
			if (gtk_filter_match(priv->filter, item)) {
				g_array_append_val(new_items, item);
				g_array_append_val(new_pos, i);
			} else if (item && G_IS_OBJECT(item))
				g_object_unref(item);
		}
	} else if (priv->model) {
		for (guint i = 0; i < n; i++) {
			gpointer item = g_list_model_get_item(priv->model, i);
			g_array_append_val(new_items, item);
			g_array_append_val(new_pos, i);
		}
	}
	guint old_n = priv->items ? priv->items->len : 0;
	if (priv->items) {
		for (guint i = 0; i < old_n; i++)
			flm_item_unref(g_array_index(priv->items, gpointer, i));
		g_array_unref(priv->items);
	}
	if (priv->source_positions)
		g_array_unref(priv->source_positions);
	priv->items = new_items;
	priv->source_positions = new_pos;
	guint new_n = new_items->len;
	if (!flm_items_changed_signal)
		gtk_filter_list_model_get_type();
	if (old_n != new_n)
		g_list_model_items_changed(G_LIST_MODEL(self), 0, old_n, new_n);
	priv->pending = 0;
	priv->scan_pos = 0;
	if (old_n != new_n)
		g_object_notify_by_pspec(G_OBJECT(self), flm_props[FLM_PROP_N_ITEMS]);
}

static void flm_restart(GtkFilterListModel *self)
{
	GtkFilterListModelPrivate *priv = flm_priv(self);
	if (priv->idle_id) {
		g_source_remove(priv->idle_id);
		priv->idle_id = 0;
	}
	guint n = flm_model_n(self);
	if (!priv->model || !priv->filter || !priv->incremental) {
		/* Synchronous path (also clears pending and emits the diff). */
		if (priv->pending != 0)
			flm_set_pending(self, 0);
		flm_sync_rebuild(self);
		return;
	}
	/* Incremental: drop old matches, then evaluate in idle chunks. */
	flm_clear_items(self, TRUE);
	priv->scan_pos = 0;
	if (n == 0) {
		flm_set_pending(self, 0);
		return;
	}
	flm_set_pending(self, n);
	flm_schedule_idle(self);
}

static gboolean flm_idle_cb(gpointer data)
{
	GtkFilterListModel *self = GTK_FILTER_LIST_MODEL(data);
	GtkFilterListModelPrivate *priv = flm_priv(self);
	priv->idle_id = 0;
	if (!priv->model || !priv->filter) {
		flm_set_pending(self, 0);
		return G_SOURCE_REMOVE;
	}
	guint n = flm_model_n(self);
	if (priv->scan_pos > n)
		priv->scan_pos = 0;
	guint start = priv->items->len;
	guint end = priv->scan_pos + FLM_INCREMENTAL_CHUNK;
	if (end > n)
		end = n;
	for (; priv->scan_pos < end; priv->scan_pos++) {
		gpointer item = g_list_model_get_item(priv->model, priv->scan_pos);
		if (gtk_filter_match(priv->filter, item)) {
			g_array_append_val(priv->items, item);
			guint pos_val = priv->scan_pos;
			g_array_append_val(priv->source_positions, pos_val);
		} else if (item && G_IS_OBJECT(item))
			g_object_unref(item);
	}
	guint added = priv->items->len - start;
	if (added > 0) {
		if (!flm_items_changed_signal)
			gtk_filter_list_model_get_type();
		g_list_model_items_changed(G_LIST_MODEL(self), start, 0, added);
		g_object_notify_by_pspec(G_OBJECT(self), flm_props[FLM_PROP_N_ITEMS]);
	}
	if (priv->scan_pos >= n) {
		priv->scan_pos = 0;
		flm_set_pending(self, 0);
		return G_SOURCE_REMOVE;
	}
	flm_set_pending(self, n - priv->scan_pos);
	return G_SOURCE_CONTINUE;
}

static void flm_model_items_changed(GListModel *model, guint position, guint removed,
				    guint added, gpointer user_data)
{
	(void)model;
	(void)position;
	(void)removed;
	(void)added;
	GtkFilterListModel *self = GTK_FILTER_LIST_MODEL(user_data);
	flm_restart(self);
}

static void flm_filter_changed(GtkFilter *filter, GtkFilterChange change, gpointer user_data)
{
	(void)filter;
	(void)change;
	GtkFilterListModel *self = GTK_FILTER_LIST_MODEL(user_data);
	flm_restart(self);
}

static void gtk_filter_list_model_dispose(GObject *object)
{
	GtkFilterListModel *self = GTK_FILTER_LIST_MODEL(object);
	GtkFilterListModelPrivate *priv = flm_priv(self);
	if (priv->idle_id) {
		g_source_remove(priv->idle_id);
		priv->idle_id = 0;
	}
	if (priv->model) {
		if (priv->model_handler)
			g_signal_handler_disconnect(priv->model, priv->model_handler);
		priv->model_handler = 0;
		g_object_unref(priv->model);
		priv->model = NULL;
	}
	if (priv->filter) {
		if (priv->filter_handler)
			g_signal_handler_disconnect(priv->filter, priv->filter_handler);
		priv->filter_handler = 0;
		g_object_unref(priv->filter);
		priv->filter = NULL;
	}
	G_OBJECT_CLASS(gtk_filter_list_model_parent_class)->dispose(object);
}

static void gtk_filter_list_model_finalize(GObject *object)
{
	GtkFilterListModel *self = GTK_FILTER_LIST_MODEL(object);
	GtkFilterListModelPrivate *priv = flm_priv(self);
	if (priv->items) {
		for (guint i = 0; i < priv->items->len; i++)
			flm_item_unref(g_array_index(priv->items, gpointer, i));
		g_array_free(priv->items, TRUE);
		priv->items = NULL;
	}
	if (priv->source_positions) {
		g_array_free(priv->source_positions, TRUE);
		priv->source_positions = NULL;
	}
	G_OBJECT_CLASS(gtk_filter_list_model_parent_class)->finalize(object);
}

static void gtk_filter_list_model_get_property(GObject *object, guint prop_id, GValue *value,
					       GParamSpec *pspec)
{
	GtkFilterListModel *self = GTK_FILTER_LIST_MODEL(object);
	GtkFilterListModelPrivate *priv = flm_priv(self);
	(void)pspec;
	switch (prop_id) {
	case FLM_PROP_MODEL:
		g_value_set_object(value, priv->model);
		break;
	case FLM_PROP_FILTER:
		g_value_set_object(value, priv->filter);
		break;
	case FLM_PROP_INCREMENTAL:
		g_value_set_boolean(value, priv->incremental);
		break;
	case FLM_PROP_PENDING:
		g_value_set_uint(value, priv->pending);
		break;
	case FLM_PROP_WATCH_ITEMS:
		g_value_set_boolean(value, priv->watch_items);
		break;
	case FLM_PROP_ITEM_TYPE:
		g_value_set_gtype(value, priv->model ? g_list_model_get_item_type(priv->model) :
							G_TYPE_OBJECT);
		break;
	case FLM_PROP_N_ITEMS:
		g_value_set_uint(value, priv->items ? priv->items->len : 0);
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
		break;
	}
}

static void gtk_filter_list_model_set_property(GObject *object, guint prop_id,
					       const GValue *value, GParamSpec *pspec)
{
	GtkFilterListModel *self = GTK_FILTER_LIST_MODEL(object);
	(void)pspec;
	switch (prop_id) {
	case FLM_PROP_MODEL:
		gtk_filter_list_model_set_model(self, g_value_get_object(value));
		break;
	case FLM_PROP_FILTER:
		gtk_filter_list_model_set_filter(self, g_value_get_object(value));
		break;
	case FLM_PROP_INCREMENTAL:
		gtk_filter_list_model_set_incremental(self, g_value_get_boolean(value));
		break;
	case FLM_PROP_WATCH_ITEMS:
		gtk_filter_list_model_set_watch_items(self, g_value_get_boolean(value));
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
		break;
	}
}

static void gtk_filter_list_model_class_init(GtkFilterListModelClass *klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS(klass);
	object_class->dispose = gtk_filter_list_model_dispose;
	object_class->finalize = gtk_filter_list_model_finalize;
	object_class->get_property = gtk_filter_list_model_get_property;
	object_class->set_property = gtk_filter_list_model_set_property;

	flm_props[FLM_PROP_MODEL] = g_param_spec_object("model", "Model", "Model",
							G_TYPE_LIST_MODEL, G_PARAM_READWRITE);
	flm_props[FLM_PROP_FILTER] = g_param_spec_object("filter", "Filter", "Filter",
							 GTK_TYPE_FILTER, G_PARAM_READWRITE);
	flm_props[FLM_PROP_INCREMENTAL] = g_param_spec_boolean("incremental", "Incremental",
							       "Incremental", FALSE,
							       G_PARAM_READWRITE);
	flm_props[FLM_PROP_PENDING] = g_param_spec_uint("pending", "Pending", "Pending", 0,
							G_MAXUINT, 0, G_PARAM_READABLE);
	flm_props[FLM_PROP_WATCH_ITEMS] = g_param_spec_boolean("watch-items", "Watch items",
							       "Watch items", FALSE,
							       G_PARAM_READWRITE);
	flm_props[FLM_PROP_ITEM_TYPE] = g_param_spec_gtype("item-type", "Item type", "Item type",
							   G_TYPE_OBJECT, G_PARAM_READABLE);
	flm_props[FLM_PROP_N_ITEMS] = g_param_spec_uint("n-items", "N items", "N items", 0,
							G_MAXUINT, 0, G_PARAM_READABLE);
	g_object_class_install_properties(object_class, N_FLM_PROPS, flm_props);
}

static void gtk_filter_list_model_init(GtkFilterListModel *self)
{
	GtkFilterListModelPrivate *priv = flm_priv(self);
	priv->items = g_array_new(FALSE, FALSE, sizeof(gpointer));
	priv->source_positions = g_array_new(FALSE, FALSE, sizeof(guint));
}

static void flm_sections_changed(GtkSectionModel *inner, guint position, guint n_items,
				 gpointer data)
{
	(void)inner;
	(void)position;
	(void)n_items;
	GtkFilterListModel *self = GTK_FILTER_LIST_MODEL(data);
	gtk_section_model_sections_changed(GTK_SECTION_MODEL(self), 0,
		flm_priv(self)->items ? flm_priv(self)->items->len : 0);
}

static void flm_get_section(GtkSectionModel *model, guint position, guint *out_start,
			    guint *out_end)
{
	GtkFilterListModel *self = GTK_FILTER_LIST_MODEL(model);
	GtkFilterListModelPrivate *priv = flm_priv(self);
	guint n = priv->items ? priv->items->len : 0;
	if (position >= n) {
		*out_start = n;
		*out_end = G_MAXUINT;
		return;
	}
	if (priv->model &&
	    G_TYPE_CHECK_INSTANCE_TYPE(priv->model, GTK_TYPE_SECTION_MODEL) &&
	    priv->source_positions &&
	    position < priv->source_positions->len) {
		guint src_pos = g_array_index(priv->source_positions, guint, position);
		guint src_start = 0, src_end = G_MAXUINT;
		gtk_section_model_get_section(GTK_SECTION_MODEL(priv->model), src_pos,
					      &src_start, &src_end);
		guint start = position;
		while (start > 0) {
			guint prev = g_array_index(priv->source_positions, guint,
						   start - 1);
			if (prev < src_start)
				break;
			start--;
		}
		guint end = position + 1;
		while (end < priv->source_positions->len) {
			guint next = g_array_index(priv->source_positions, guint, end);
			if (next >= src_end)
				break;
			end++;
		}
		*out_start = start;
		*out_end = end;
		return;
	}
	*out_start = 0;
	*out_end = n;
}

static void filter_section_model_iface_init(GtkSectionModelInterface *iface)
{
	iface->get_section = flm_get_section;
}

GtkFilterListModel *gtk_filter_list_model_new(GListModel *model, GtkFilter *filter)
{
	GtkFilterListModel *self = g_object_new(GTK_TYPE_FILTER_LIST_MODEL, NULL);
	gtk_filter_list_model_set_model(self, model);
	gtk_filter_list_model_set_filter(self, filter);
	/* new() takes ownership of model and filter per upstream */
	if (model)
		g_object_unref(model);
	if (filter)
		g_object_unref(filter);
	return self;
}

GListModel *gtk_filter_list_model_get_model(GtkFilterListModel *self)
{
	g_return_val_if_fail(GTK_IS_FILTER_LIST_MODEL(self), NULL);
	return flm_priv(self)->model;
}

void gtk_filter_list_model_set_model(GtkFilterListModel *self, GListModel *model)
{
	g_return_if_fail(GTK_IS_FILTER_LIST_MODEL(self));
	GtkFilterListModelPrivate *priv = flm_priv(self);
	if (priv->model == model)
		return;
	flm_stop_scan(self);
	if (priv->model) {
		if (priv->model_handler)
			g_signal_handler_disconnect(priv->model, priv->model_handler);
		priv->model_handler = 0;
		g_object_unref(priv->model);
	}
	priv->model = model ? g_object_ref(model) : NULL;
	if (priv->model) {
		priv->model_handler = g_signal_connect(priv->model, "items-changed",
						      G_CALLBACK(flm_model_items_changed), self);
		if (G_TYPE_CHECK_INSTANCE_TYPE(priv->model, GTK_TYPE_SECTION_MODEL))
			g_signal_connect_object(priv->model, "sections-changed",
				G_CALLBACK(flm_sections_changed), self, 0);
	}
	g_object_notify_by_pspec(G_OBJECT(self), flm_props[FLM_PROP_MODEL]);
	flm_restart(self);
}

GtkFilter *gtk_filter_list_model_get_filter(GtkFilterListModel *self)
{
	g_return_val_if_fail(GTK_IS_FILTER_LIST_MODEL(self), NULL);
	return flm_priv(self)->filter;
}

void gtk_filter_list_model_set_filter(GtkFilterListModel *self, GtkFilter *filter)
{
	g_return_if_fail(GTK_IS_FILTER_LIST_MODEL(self));
	GtkFilterListModelPrivate *priv = flm_priv(self);
	if (priv->filter == filter)
		return;
	flm_stop_scan(self);
	if (priv->filter) {
		if (priv->filter_handler)
			g_signal_handler_disconnect(priv->filter, priv->filter_handler);
		priv->filter_handler = 0;
		g_object_unref(priv->filter);
	}
	priv->filter = filter ? g_object_ref(filter) : NULL;
	if (priv->filter)
		priv->filter_handler = g_signal_connect(priv->filter, "changed",
							G_CALLBACK(flm_filter_changed), self);
	g_object_notify_by_pspec(G_OBJECT(self), flm_props[FLM_PROP_FILTER]);
	flm_restart(self);
}

gboolean gtk_filter_list_model_get_incremental(GtkFilterListModel *self)
{
	g_return_val_if_fail(GTK_IS_FILTER_LIST_MODEL(self), FALSE);
	return flm_priv(self)->incremental;
}

void gtk_filter_list_model_set_incremental(GtkFilterListModel *self, gboolean incremental)
{
	g_return_if_fail(GTK_IS_FILTER_LIST_MODEL(self));
	GtkFilterListModelPrivate *priv = flm_priv(self);
	incremental = incremental != FALSE;
	if (priv->incremental == incremental)
		return;
	priv->incremental = incremental;
	g_object_notify_by_pspec(G_OBJECT(self), flm_props[FLM_PROP_INCREMENTAL]);
	flm_restart(self);
}

guint gtk_filter_list_model_get_pending(GtkFilterListModel *self)
{
	g_return_val_if_fail(GTK_IS_FILTER_LIST_MODEL(self), 0);
	return flm_priv(self)->pending;
}

gboolean gtk_filter_list_model_get_watch_items(GtkFilterListModel *self)
{
	g_return_val_if_fail(GTK_IS_FILTER_LIST_MODEL(self), FALSE);
	return flm_priv(self)->watch_items;
}

void gtk_filter_list_model_set_watch_items(GtkFilterListModel *self, gboolean watch_items)
{
	g_return_if_fail(GTK_IS_FILTER_LIST_MODEL(self));
	GtkFilterListModelPrivate *priv = flm_priv(self);
	watch_items = watch_items != FALSE;
	if (priv->watch_items == watch_items)
		return;
	priv->watch_items = watch_items;
	g_object_notify_by_pspec(G_OBJECT(self), flm_props[FLM_PROP_WATCH_ITEMS]);
}

static GType flm_get_item_type(GListModel *list)
{
	GtkFilterListModel *self = GTK_FILTER_LIST_MODEL(list);
	GtkFilterListModelPrivate *priv = flm_priv(self);
	return priv->model ? g_list_model_get_item_type(priv->model) : G_TYPE_OBJECT;
}

static guint flm_get_n_items(GListModel *list)
{
	GtkFilterListModel *self = GTK_FILTER_LIST_MODEL(list);
	GtkFilterListModelPrivate *priv = flm_priv(self);
	return priv->items ? priv->items->len : 0;
}

static gpointer flm_get_item(GListModel *list, guint position)
{
	GtkFilterListModel *self = GTK_FILTER_LIST_MODEL(list);
	GtkFilterListModelPrivate *priv = flm_priv(self);
	if (!priv->items || position >= priv->items->len)
		return NULL;
	gpointer item = g_array_index(priv->items, gpointer, position);
	if (item && G_IS_OBJECT(item))
		return g_object_ref(item);
	return item;
}

static void filter_list_model_iface_init(GListModelInterface *iface)
{
	iface->get_item_type = flm_get_item_type;
	iface->get_n_items = flm_get_n_items;
	iface->get_item = flm_get_item;
}
