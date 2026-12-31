/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * Terminal properties (termprops): per-terminal values, change notification
 * and public getters/resetters. The registry of names/types lives in
 * vteglobals.c.
 */
#include "vte-private.h"

static void termprop_value_clear(VteTermpropValue *v)
{
	if (!v)
		return;
	g_free(v->string);
	v->string = NULL;
	if (v->bytes) {
		g_bytes_unref(v->bytes);
		v->bytes = NULL;
	}
	if (v->uri) {
		g_uri_unref(v->uri);
		v->uri = NULL;
	}
	v->set = FALSE;
}

void vte_priv_init_termprops(VteTerminalPrivate *p)
{
	if (!p)
		return;
	if (!p->termprop_values)
		p->termprop_values = g_hash_table_new_full(g_direct_hash, g_direct_equal, NULL,
							    g_free);
	if (!p->pending_termprops)
		p->pending_termprops = g_array_new(FALSE, FALSE, sizeof(int));
}

void vte_priv_free_termprops(VteTerminalPrivate *p)
{
	if (!p)
		return;
	if (p->termprop_values) {
		GHashTableIter iter;
		gpointer key, val;
		g_hash_table_iter_init(&iter, p->termprop_values);
		while (g_hash_table_iter_next(&iter, &key, &val))
			termprop_value_clear(val);
		g_hash_table_destroy(p->termprop_values);
		p->termprop_values = NULL;
	}
	if (p->pending_termprops) {
		g_array_free(p->pending_termprops, TRUE);
		p->pending_termprops = NULL;
	}
}

static VteTermpropValue *value_lookup(VteTerminalPrivate *p, int id, gboolean create)
{
	if (!p->termprop_values)
		return NULL;
	VteTermpropValue *v = g_hash_table_lookup(p->termprop_values, GINT_TO_POINTER(id + 1));
	if (!v && create) {
		VtePropertyType type = VTE_PROPERTY_INVALID;
		if (!vte_priv_termprop_info_by_id(id, &type, NULL))
			return NULL;
		v = g_new0(VteTermpropValue, 1);
		v->type = type;
		g_hash_table_insert(p->termprop_values, GINT_TO_POINTER(id + 1), v);
	}
	return v;
}

void vte_priv_emit_termprop_changed(VteTerminalPrivate *p, int id)
{
	if (!p || !p->term || p->disposed)
		return;
	VtePropertyFlags flags = VTE_PROPERTY_FLAG_NONE;
	char *name = NULL;
	if (!vte_priv_termprop_info_by_id(id, NULL, &flags))
		return;
	if (flags & VTE_PROPERTY_FLAG_EPHEMERAL)
		return;
	const char *prop_name = NULL;
	if (!vte_query_termprop_by_id(id, &prop_name, NULL, NULL))
		return;
	name = g_strdup(prop_name ? prop_name : "");
	int ids[1] = { id };
	gboolean handled = FALSE;
	g_signal_emit_by_name(p->term, "termprops-changed", ids, 1, &handled);
	g_free(name);
}

/* Default class handler for termprops-changed: emit detailed
 * termprop-changed::name for every changed property. */
gboolean vte_terminal_real_termprops_changed(VteTerminal *terminal, const int *props, int n_props)
{
	if (!terminal || !props)
		return FALSE;
	for (int i = 0; i < n_props; i++) {
		const char *name = NULL;
		if (!vte_query_termprop_by_id(props[i], &name, NULL, NULL) || !name)
			continue;
		char *detailed = g_strdup_printf("termprop-changed::%s", name);
		g_signal_emit_by_name(terminal, detailed, name);
		g_free(detailed);
	}
	return FALSE;
}

void vte_priv_set_termprop_string(VteTerminalPrivate *p, int id, const char *value)
{
	if (!p || p->disposed)
		return;
	VtePropertyType type = VTE_PROPERTY_INVALID;
	VtePropertyFlags flags = VTE_PROPERTY_FLAG_NONE;
	if (!vte_priv_termprop_info_by_id(id, &type, &flags))
		return;
	if (type != VTE_PROPERTY_STRING)
		return;
	VteTermpropValue *v = value_lookup(p, id, TRUE);
	if (!v)
		return;
	const char *newval = value ? value : "";
	if (v->set && v->string && strcmp(v->string, newval) == 0)
		return;
	g_free(v->string);
	v->string = g_strdup(newval);
	v->set = TRUE;
	vte_priv_emit_termprop_changed(p, id);
}

void vte_priv_set_termprop_uri(VteTerminalPrivate *p, int id, const char *value)
{
	if (!p || p->disposed)
		return;
	VtePropertyType type = VTE_PROPERTY_INVALID;
	VtePropertyFlags flags = VTE_PROPERTY_FLAG_NONE;
	if (!vte_priv_termprop_info_by_id(id, &type, &flags))
		return;
	if (type != VTE_PROPERTY_URI)
		return;
	VteTermpropValue *v = value_lookup(p, id, TRUE);
	if (!v)
		return;
	if (!value || !*value) {
		if (!v->set)
			return;
		termprop_value_clear(v);
		v->type = type;
		vte_priv_emit_termprop_changed(p, id);
		return;
	}
	GUri *uri = g_uri_parse(value, G_URI_FLAGS_NONE, NULL);
	if (!uri)
		return;
	if (v->set && v->uri) {
		char *old = g_uri_to_string(v->uri);
		gboolean equal = old && strcmp(old, value) == 0;
		g_free(old);
		if (equal) {
			g_uri_unref(uri);
			return;
		}
	}
	if (v->uri)
		g_uri_unref(v->uri);
	if (v->string) {
		g_free(v->string);
		v->string = NULL;
	}
	v->uri = uri;
	v->string = g_strdup(value);
	v->set = TRUE;
	vte_priv_emit_termprop_changed(p, id);
}

static const char *string_for_value(VteTermpropValue *v, size_t *size)
{
	if (!v || !v->set)
		return NULL;
	if (v->type == VTE_PROPERTY_STRING || v->type == VTE_PROPERTY_URI) {
		if (size)
			*size = v->string ? strlen(v->string) : 0;
		return v->string ? v->string : "";
	}
	return NULL;
}

const char *vte_terminal_get_termprop_string_by_id(VteTerminal *terminal, int prop, size_t *size)
{
	g_return_val_if_fail(VTE_IS_TERMINAL(terminal), NULL);
	VteTerminalPrivate *p = vte_tp(terminal);
	VteTermpropValue *v = value_lookup(p, prop, FALSE);
	return string_for_value(v, size);
}

const char *vte_terminal_get_termprop_string(VteTerminal *terminal, const char *prop, size_t *size)
{
	g_return_val_if_fail(VTE_IS_TERMINAL(terminal), NULL);
	g_return_val_if_fail(prop != NULL, NULL);
	int id = vte_priv_termprop_lookup_id(prop);
	if (id < 0)
		return NULL;
	return vte_terminal_get_termprop_string_by_id(terminal, id, size);
}

char *vte_terminal_dup_termprop_string_by_id(VteTerminal *terminal, int prop, size_t *size)
{
	const char *s = vte_terminal_get_termprop_string_by_id(terminal, prop, size);
	return s ? g_strdup(s) : NULL;
}

char *vte_terminal_dup_termprop_string(VteTerminal *terminal, const char *prop, size_t *size)
{
	const char *s = vte_terminal_get_termprop_string(terminal, prop, size);
	return s ? g_strdup(s) : NULL;
}

GUri *vte_terminal_ref_termprop_uri_by_id(VteTerminal *terminal, int prop)
{
	g_return_val_if_fail(VTE_IS_TERMINAL(terminal), NULL);
	VteTerminalPrivate *p = vte_tp(terminal);
	VteTermpropValue *v = value_lookup(p, prop, FALSE);
	if (!v || !v->set || v->type != VTE_PROPERTY_URI || !v->uri)
		return NULL;
	return g_uri_ref(v->uri);
}

GUri *vte_terminal_ref_termprop_uri(VteTerminal *terminal, const char *prop)
{
	g_return_val_if_fail(VTE_IS_TERMINAL(terminal), NULL);
	g_return_val_if_fail(prop != NULL, NULL);
	int id = vte_priv_termprop_lookup_id(prop);
	if (id < 0)
		return NULL;
	return vte_terminal_ref_termprop_uri_by_id(terminal, id);
}

const guint8 *vte_terminal_get_termprop_data_by_id(VteTerminal *terminal, int prop, size_t *size)
{
	g_return_val_if_fail(VTE_IS_TERMINAL(terminal), NULL);
	g_return_val_if_fail(size != NULL, NULL);
	VteTermpropValue *v = value_lookup(vte_tp(terminal), prop, FALSE);
	if (!v || !v->set || v->type != VTE_PROPERTY_DATA || !v->bytes) {
		*size = 0;
		return NULL;
	}
	gsize n = 0;
	const guint8 *data = g_bytes_get_data(v->bytes, &n);
	*size = n;
	return data;
}

const guint8 *vte_terminal_get_termprop_data(VteTerminal *terminal, const char *prop, size_t *size)
{
	g_return_val_if_fail(VTE_IS_TERMINAL(terminal), NULL);
	g_return_val_if_fail(prop != NULL, NULL);
	g_return_val_if_fail(size != NULL, NULL);
	int id = vte_priv_termprop_lookup_id(prop);
	if (id < 0) {
		*size = 0;
		return NULL;
	}
	return vte_terminal_get_termprop_data_by_id(terminal, id, size);
}

GBytes *vte_terminal_ref_termprop_data_bytes_by_id(VteTerminal *terminal, int prop)
{
	g_return_val_if_fail(VTE_IS_TERMINAL(terminal), NULL);
	VteTermpropValue *v = value_lookup(vte_tp(terminal), prop, FALSE);
	if (!v || !v->set || v->type != VTE_PROPERTY_DATA || !v->bytes)
		return NULL;
	return g_bytes_ref(v->bytes);
}

GBytes *vte_terminal_ref_termprop_data_bytes(VteTerminal *terminal, const char *prop)
{
	g_return_val_if_fail(VTE_IS_TERMINAL(terminal), NULL);
	g_return_val_if_fail(prop != NULL, NULL);
	int id = vte_priv_termprop_lookup_id(prop);
	if (id < 0)
		return NULL;
	return vte_terminal_ref_termprop_data_bytes_by_id(terminal, id);
}

GdkTexture *vte_terminal_ref_termprop_image_texture_by_id(VteTerminal *terminal, int prop)
{
	(void)prop;
	g_return_val_if_fail(VTE_IS_TERMINAL(terminal), NULL);
	return NULL;
}

GdkTexture *vte_terminal_ref_termprop_image_texture(VteTerminal *terminal, const char *prop)
{
	(void)prop;
	g_return_val_if_fail(VTE_IS_TERMINAL(terminal), NULL);
	return NULL;
}

/* Hand-written getters instead of the macro above for clarity. */
gboolean vte_terminal_get_termprop_bool_by_id(VteTerminal *terminal, int prop, gboolean *value)
{
	g_return_val_if_fail(VTE_IS_TERMINAL(terminal), FALSE);
	VteTermpropValue *v = value_lookup(vte_tp(terminal), prop, FALSE);
	if (value)
		*value = FALSE;
	if (!v || !v->set || v->type != VTE_PROPERTY_BOOL)
		return FALSE;
	if (value)
		*value = v->bool_value;
	return TRUE;
}

gboolean vte_terminal_get_termprop_bool(VteTerminal *terminal, const char *prop, gboolean *value)
{
	g_return_val_if_fail(VTE_IS_TERMINAL(terminal), FALSE);
	int id = prop ? vte_priv_termprop_lookup_id(prop) : -1;
	if (id < 0) {
		if (value)
			*value = FALSE;
		return FALSE;
	}
	return vte_terminal_get_termprop_bool_by_id(terminal, id, value);
}

gboolean vte_terminal_get_termprop_int_by_id(VteTerminal *terminal, int prop, gint64 *value)
{
	g_return_val_if_fail(VTE_IS_TERMINAL(terminal), FALSE);
	VteTermpropValue *v = value_lookup(vte_tp(terminal), prop, FALSE);
	if (value)
		*value = 0;
	if (!v || !v->set || v->type != VTE_PROPERTY_INT)
		return FALSE;
	if (value)
		*value = v->int_value;
	return TRUE;
}

gboolean vte_terminal_get_termprop_int(VteTerminal *terminal, const char *prop, gint64 *value)
{
	g_return_val_if_fail(VTE_IS_TERMINAL(terminal), FALSE);
	int id = prop ? vte_priv_termprop_lookup_id(prop) : -1;
	if (id < 0) {
		if (value)
			*value = 0;
		return FALSE;
	}
	return vte_terminal_get_termprop_int_by_id(terminal, id, value);
}

gboolean vte_terminal_get_termprop_uint_by_id(VteTerminal *terminal, int prop, guint64 *value)
{
	g_return_val_if_fail(VTE_IS_TERMINAL(terminal), FALSE);
	VteTermpropValue *v = value_lookup(vte_tp(terminal), prop, FALSE);
	if (value)
		*value = 0;
	if (!v || !v->set || v->type != VTE_PROPERTY_UINT)
		return FALSE;
	if (value)
		*value = v->uint_value;
	return TRUE;
}

gboolean vte_terminal_get_termprop_uint(VteTerminal *terminal, const char *prop, guint64 *value)
{
	g_return_val_if_fail(VTE_IS_TERMINAL(terminal), FALSE);
	int id = prop ? vte_priv_termprop_lookup_id(prop) : -1;
	if (id < 0) {
		if (value)
			*value = 0;
		return FALSE;
	}
	return vte_terminal_get_termprop_uint_by_id(terminal, id, value);
}

gboolean vte_terminal_get_termprop_double_by_id(VteTerminal *terminal, int prop, double *value)
{
	g_return_val_if_fail(VTE_IS_TERMINAL(terminal), FALSE);
	VteTermpropValue *v = value_lookup(vte_tp(terminal), prop, FALSE);
	if (value)
		*value = 0.0;
	if (!v || !v->set || v->type != VTE_PROPERTY_DOUBLE)
		return FALSE;
	if (value)
		*value = v->double_value;
	return TRUE;
}

gboolean vte_terminal_get_termprop_double(VteTerminal *terminal, const char *prop, double *value)
{
	g_return_val_if_fail(VTE_IS_TERMINAL(terminal), FALSE);
	int id = prop ? vte_priv_termprop_lookup_id(prop) : -1;
	if (id < 0) {
		if (value)
			*value = 0.0;
		return FALSE;
	}
	return vte_terminal_get_termprop_double_by_id(terminal, id, value);
}

gboolean vte_terminal_get_termprop_rgba_by_id(VteTerminal *terminal, int prop, GdkRGBA *color)
{
	g_return_val_if_fail(VTE_IS_TERMINAL(terminal), FALSE);
	VteTermpropValue *v = value_lookup(vte_tp(terminal), prop, FALSE);
	if (color)
		memset(color, 0, sizeof(*color));
	if (!v || !v->set ||
	    (v->type != VTE_PROPERTY_RGB && v->type != VTE_PROPERTY_RGBA))
		return FALSE;
	if (color)
		*color = v->rgba;
	return TRUE;
}

gboolean vte_terminal_get_termprop_rgba(VteTerminal *terminal, const char *prop, GdkRGBA *color)
{
	g_return_val_if_fail(VTE_IS_TERMINAL(terminal), FALSE);
	int id = prop ? vte_priv_termprop_lookup_id(prop) : -1;
	if (id < 0) {
		if (color)
			memset(color, 0, sizeof(*color));
		return FALSE;
	}
	return vte_terminal_get_termprop_rgba_by_id(terminal, id, color);
}

gboolean vte_terminal_get_termprop_value_by_id(VteTerminal *terminal, int prop, GValue *value)
{
	g_return_val_if_fail(VTE_IS_TERMINAL(terminal), FALSE);
	g_return_val_if_fail(value != NULL, FALSE);
	VteTermpropValue *v = value_lookup(vte_tp(terminal), prop, FALSE);
	if (!v || !v->set)
		return FALSE;
	memset(value, 0, sizeof(*value));
	switch (v->type) {
	case VTE_PROPERTY_BOOL:
		g_value_init(value, G_TYPE_BOOLEAN);
		g_value_set_boolean(value, v->bool_value);
		break;
	case VTE_PROPERTY_INT:
		g_value_init(value, G_TYPE_INT64);
		g_value_set_int64(value, v->int_value);
		break;
	case VTE_PROPERTY_UINT:
		g_value_init(value, G_TYPE_UINT64);
		g_value_set_uint64(value, v->uint_value);
		break;
	case VTE_PROPERTY_DOUBLE:
		g_value_init(value, G_TYPE_DOUBLE);
		g_value_set_double(value, v->double_value);
		break;
	case VTE_PROPERTY_STRING:
	case VTE_PROPERTY_URI:
		g_value_init(value, G_TYPE_STRING);
		g_value_set_string(value, v->string ? v->string : "");
		break;
	case VTE_PROPERTY_RGB:
	case VTE_PROPERTY_RGBA:
		g_value_init(value, gdk_rgba_get_type());
		g_value_set_boxed(value, &v->rgba);
		break;
	default:
		return FALSE;
	}
	return TRUE;
}

gboolean vte_terminal_get_termprop_value(VteTerminal *terminal, const char *prop, GValue *value)
{
	g_return_val_if_fail(VTE_IS_TERMINAL(terminal), FALSE);
	int id = prop ? vte_priv_termprop_lookup_id(prop) : -1;
	if (id < 0)
		return FALSE;
	return vte_terminal_get_termprop_value_by_id(terminal, id, value);
}

GVariant *vte_terminal_ref_termprop_variant_by_id(VteTerminal *terminal, int prop)
{
	g_return_val_if_fail(VTE_IS_TERMINAL(terminal), NULL);
	VteTermpropValue *v = value_lookup(vte_tp(terminal), prop, FALSE);
	if (!v || !v->set)
		return NULL;
	switch (v->type) {
	case VTE_PROPERTY_BOOL:
		return g_variant_ref_sink(g_variant_new_boolean(v->bool_value));
	case VTE_PROPERTY_INT:
		return g_variant_ref_sink(g_variant_new_int64(v->int_value));
	case VTE_PROPERTY_UINT:
		return g_variant_ref_sink(g_variant_new_uint64(v->uint_value));
	case VTE_PROPERTY_DOUBLE:
		return g_variant_ref_sink(g_variant_new_double(v->double_value));
	case VTE_PROPERTY_STRING:
	case VTE_PROPERTY_URI:
		return g_variant_ref_sink(g_variant_new_string(v->string ? v->string : ""));
	default:
		return NULL;
	}
}

GVariant *vte_terminal_ref_termprop_variant(VteTerminal *terminal, const char *prop)
{
	g_return_val_if_fail(VTE_IS_TERMINAL(terminal), NULL);
	int id = prop ? vte_priv_termprop_lookup_id(prop) : -1;
	if (id < 0)
		return NULL;
	return vte_terminal_ref_termprop_variant_by_id(terminal, id);
}

void vte_terminal_reset_termprop_by_id(VteTerminal *terminal, int prop)
{
	g_return_if_fail(VTE_IS_TERMINAL(terminal));
	VteTerminalPrivate *p = vte_tp(terminal);
	VteTermpropValue *v = value_lookup(p, prop, FALSE);
	if (!v || !v->set)
		return;
	VtePropertyType type = v->type;
	termprop_value_clear(v);
	v->type = type;
	vte_priv_emit_termprop_changed(p, prop);
}

void vte_terminal_reset_termprop(VteTerminal *terminal, const char *prop)
{
	g_return_if_fail(VTE_IS_TERMINAL(terminal));
	g_return_if_fail(prop != NULL);
	int id = vte_priv_termprop_lookup_id(prop);
	if (id >= 0)
		vte_terminal_reset_termprop_by_id(terminal, id);
}
