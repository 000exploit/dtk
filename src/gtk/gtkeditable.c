/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK GtkEditable interface. Public entry points dispatch through the
 * interface vtable; GtkEntry installs the concrete implementation.
 */
#include "gtk-private.h"
#include <gtk/gtkeditable.h>
#include <gtk/gtkentry.h>

#include <string.h>

G_DEFINE_INTERFACE(GtkEditable, gtk_editable, G_TYPE_OBJECT)

static void gtk_editable_default_init(GtkEditableInterface *iface)
{
	gpointer g_iface = (gpointer)iface;
	g_object_interface_install_property(g_iface,
		g_param_spec_string("text", NULL, NULL, "", G_PARAM_READWRITE));
	g_object_interface_install_property(g_iface,
		g_param_spec_int("cursor-position", NULL, NULL, 0, G_MAXINT, 0, G_PARAM_READABLE));
	g_object_interface_install_property(g_iface,
		g_param_spec_int("selection-bound", NULL, NULL, 0, G_MAXINT, 0, G_PARAM_READABLE));
	g_object_interface_install_property(g_iface,
		g_param_spec_boolean("editable", NULL, NULL, TRUE, G_PARAM_READWRITE));
	g_object_interface_install_property(g_iface,
		g_param_spec_int("width-chars", NULL, NULL, -1, G_MAXINT, -1, G_PARAM_READWRITE));
	g_object_interface_install_property(g_iface,
		g_param_spec_int("max-width-chars", NULL, NULL, -1, G_MAXINT, -1, G_PARAM_READWRITE));
	g_object_interface_install_property(g_iface,
		g_param_spec_float("xalign", NULL, NULL, 0.0f, 1.0f, 0.0f, G_PARAM_READWRITE));
	g_object_interface_install_property(g_iface,
		g_param_spec_boolean("enable-undo", NULL, NULL, FALSE, G_PARAM_READWRITE));
	g_object_interface_install_property(g_iface,
		g_param_spec_string("complete-text", NULL, NULL, "", G_PARAM_READABLE));
	g_object_interface_install_property(g_iface,
		g_param_spec_object("input-interceptor", NULL, NULL, GTK_TYPE_WIDGET, G_PARAM_READWRITE));
}

static GtkEditableInterface *editable_iface(GtkEditable *editable)
{
	g_return_val_if_fail(GTK_IS_EDITABLE(editable), NULL);
	return GTK_EDITABLE_GET_IFACE(editable);
}

const char *gtk_editable_get_text(GtkEditable *editable)
{
	GtkEditableInterface *iface = editable_iface(editable);
	if (iface && iface->get_text)
		return iface->get_text(editable);
	if (GTK_IS_ENTRY(editable))
		return gtk_entry_get_text(GTK_ENTRY(editable));
	return "";
}

GtkEditable *gtk_editable_get_delegate(GtkEditable *editable)
{
	GtkEditableInterface *iface = editable_iface(editable);
	if (iface && iface->get_delegate)
		return iface->get_delegate(editable);
	return editable;
}

void gtk_editable_set_text(GtkEditable *editable, const char *text)
{
	g_return_if_fail(GTK_IS_EDITABLE(editable));
	if (!text)
		text = "";
	if (GTK_IS_ENTRY(editable)) {
		gtk_entry_set_text(GTK_ENTRY(editable), text);
		return;
	}
	gtk_editable_delete_text(editable, 0, -1);
	int pos = 0;
	gtk_editable_insert_text(editable, text, -1, &pos);
}

char *gtk_editable_get_complete_text(GtkEditable *editable)
{
	GtkEditableInterface *iface = editable_iface(editable);
	if (iface && iface->get_complete_text)
		return iface->get_complete_text(editable);
	const char *text = gtk_editable_get_text(editable);
	return g_strdup(text ? text : "");
}

char *gtk_editable_get_chars(GtkEditable *editable, int start_pos, int end_pos)
{
	g_return_val_if_fail(GTK_IS_EDITABLE(editable), NULL);
	const char *text = gtk_editable_get_text(editable);
	if (!text)
		text = "";
	int len = (int)strlen(text);
	if (start_pos < 0)
		start_pos = 0;
	if (start_pos > len)
		start_pos = len;
	if (end_pos < 0 || end_pos > len)
		end_pos = len;
	if (end_pos < start_pos)
		end_pos = start_pos;
	gchar *out = g_strndup(text + start_pos, (gsize)(end_pos - start_pos));
	return out;
}

void gtk_editable_insert_text(GtkEditable *editable, const char *text, int length, int *position)
{
	GtkEditableInterface *iface = editable_iface(editable);
	if (!iface || !text)
		return;
	if (iface->do_insert_text) {
		iface->do_insert_text(editable, text, length, position);
		return;
	}
	if (iface->insert_text)
		iface->insert_text(editable, text, length, position);
}

void gtk_editable_delete_text(GtkEditable *editable, int start_pos, int end_pos)
{
	GtkEditableInterface *iface = editable_iface(editable);
	if (!iface)
		return;
	if (iface->do_delete_text) {
		iface->do_delete_text(editable, start_pos, end_pos);
		return;
	}
	if (iface->delete_text)
		iface->delete_text(editable, start_pos, end_pos);
}

gboolean gtk_editable_get_selection_bounds(GtkEditable *editable, int *start_pos, int *end_pos)
{
	GtkEditableInterface *iface = editable_iface(editable);
	if (iface && iface->get_selection_bounds)
		return iface->get_selection_bounds(editable, start_pos, end_pos);
	if (start_pos)
		*start_pos = 0;
	if (end_pos)
		*end_pos = 0;
	return FALSE;
}

void gtk_editable_delete_selection(GtkEditable *editable)
{
	g_return_if_fail(GTK_IS_EDITABLE(editable));
	int start = 0, end = 0;
	if (gtk_editable_get_selection_bounds(editable, &start, &end))
		gtk_editable_delete_text(editable, start, end);
}

void gtk_editable_select_region(GtkEditable *editable, int start_pos, int end_pos)
{
	g_return_if_fail(GTK_IS_EDITABLE(editable));
	GtkEditableInterface *iface = editable_iface(editable);
	if (iface && iface->set_selection_bounds)
		iface->set_selection_bounds(editable, start_pos, end_pos);
}

void gtk_editable_set_position(GtkEditable *editable, int position)
{
	g_return_if_fail(GTK_IS_EDITABLE(editable));
	GtkEditableInterface *iface = editable_iface(editable);
	if (iface && iface->set_selection_bounds)
		iface->set_selection_bounds(editable, position, position);
}

int gtk_editable_get_position(GtkEditable *editable)
{
	g_return_val_if_fail(GTK_IS_EDITABLE(editable), 0);
	int start = 0, end = 0;
	gtk_editable_get_selection_bounds(editable, &start, &end);
	return end;
}

gboolean gtk_editable_get_editable(GtkEditable *editable)
{
	g_return_val_if_fail(GTK_IS_EDITABLE(editable), FALSE);
	if (GTK_IS_ENTRY(editable))
		return gtk_entry_get_editable(GTK_ENTRY(editable));
	GParamSpec *pspec =
		g_object_class_find_property(G_OBJECT_GET_CLASS(editable), "editable");
	if (pspec && (pspec->flags & G_PARAM_READABLE) &&
	    pspec->value_type == G_TYPE_BOOLEAN) {
		GValue value = G_VALUE_INIT;
		g_value_init(&value, G_TYPE_BOOLEAN);
		g_object_get_property(G_OBJECT(editable), "editable", &value);
		gboolean result = g_value_get_boolean(&value);
		g_value_unset(&value);
		return result;
	}
	return TRUE;
}

void gtk_editable_set_editable(GtkEditable *editable, gboolean is_editable)
{
	g_return_if_fail(GTK_IS_EDITABLE(editable));
	if (GTK_IS_ENTRY(editable)) {
		gtk_entry_set_editable(GTK_ENTRY(editable), is_editable);
		return;
	}
	GParamSpec *pspec =
		g_object_class_find_property(G_OBJECT_GET_CLASS(editable), "editable");
	if (pspec && (pspec->flags & G_PARAM_WRITABLE) &&
	    pspec->value_type == G_TYPE_BOOLEAN) {
		GValue value = G_VALUE_INIT;
		g_value_init(&value, G_TYPE_BOOLEAN);
		g_value_set_boolean(&value, is_editable);
		g_object_set_property(G_OBJECT(editable), "editable", &value);
		g_value_unset(&value);
	}
}

static gboolean editable_get_value(GtkEditable *editable, const char *name, GType type,
				   GValue *value)
{
	if (!editable || !name)
		return FALSE;
	GParamSpec *pspec =
		g_object_class_find_property(G_OBJECT_GET_CLASS(editable), name);
	if (!pspec || !(pspec->flags & G_PARAM_READABLE))
		return FALSE;
	if (pspec->value_type != type && !g_type_is_a(pspec->value_type, type))
		return FALSE;
	g_value_init(value, pspec->value_type);
	g_object_get_property(G_OBJECT(editable), name, value);
	return TRUE;
}

static gboolean editable_set_value(GtkEditable *editable, const char *name, GType type,
				   const GValue *value)
{
	if (!editable || !name)
		return FALSE;
	GParamSpec *pspec =
		g_object_class_find_property(G_OBJECT_GET_CLASS(editable), name);
	if (!pspec || !(pspec->flags & G_PARAM_WRITABLE))
		return FALSE;
	if (pspec->value_type != type && !g_type_is_a(pspec->value_type, type))
		return FALSE;
	g_object_set_property(G_OBJECT(editable), name, value);
	return TRUE;
}

float gtk_editable_get_alignment(GtkEditable *editable)
{
	g_return_val_if_fail(GTK_IS_EDITABLE(editable), 0.0f);
	GValue value = G_VALUE_INIT;
	if (editable_get_value(editable, "xalign", G_TYPE_FLOAT, &value)) {
		float result = g_value_get_float(&value);
		g_value_unset(&value);
		return result;
	}
	return 0.0f;
}

void gtk_editable_set_alignment(GtkEditable *editable, float xalign)
{
	g_return_if_fail(GTK_IS_EDITABLE(editable));
	GValue value = G_VALUE_INIT;
	g_value_init(&value, G_TYPE_FLOAT);
	g_value_set_float(&value, xalign);
	if (!editable_set_value(editable, "xalign", G_TYPE_FLOAT, &value) &&
	    GTK_IS_ENTRY(editable))
		gtk_entry_set_alignment(GTK_ENTRY(editable), xalign);
	g_value_unset(&value);
}

int gtk_editable_get_width_chars(GtkEditable *editable)
{
	g_return_val_if_fail(GTK_IS_EDITABLE(editable), -1);
	GValue value = G_VALUE_INIT;
	if (editable_get_value(editable, "width-chars", G_TYPE_INT, &value)) {
		int result = g_value_get_int(&value);
		g_value_unset(&value);
		return result;
	}
	return -1;
}

void gtk_editable_set_width_chars(GtkEditable *editable, int n_chars)
{
	g_return_if_fail(GTK_IS_EDITABLE(editable));
	GValue value = G_VALUE_INIT;
	g_value_init(&value, G_TYPE_INT);
	g_value_set_int(&value, n_chars);
	editable_set_value(editable, "width-chars", G_TYPE_INT, &value);
	g_value_unset(&value);
}

int gtk_editable_get_max_width_chars(GtkEditable *editable)
{
	g_return_val_if_fail(GTK_IS_EDITABLE(editable), -1);
	GValue value = G_VALUE_INIT;
	if (editable_get_value(editable, "max-width-chars", G_TYPE_INT, &value)) {
		int result = g_value_get_int(&value);
		g_value_unset(&value);
		return result;
	}
	return -1;
}

void gtk_editable_set_max_width_chars(GtkEditable *editable, int n_chars)
{
	g_return_if_fail(GTK_IS_EDITABLE(editable));
	GValue value = G_VALUE_INIT;
	g_value_init(&value, G_TYPE_INT);
	g_value_set_int(&value, n_chars);
	editable_set_value(editable, "max-width-chars", G_TYPE_INT, &value);
	g_value_unset(&value);
}

void gtk_editable_set_enable_undo(GtkEditable *editable, gboolean enable_undo)
{
	g_return_if_fail(GTK_IS_EDITABLE(editable));
	GValue value = G_VALUE_INIT;
	g_value_init(&value, G_TYPE_BOOLEAN);
	g_value_set_boolean(&value, enable_undo != FALSE);
	editable_set_value(editable, "enable-undo", G_TYPE_BOOLEAN, &value);
	g_value_unset(&value);
}

gboolean gtk_editable_get_enable_undo(GtkEditable *editable)
{
	g_return_val_if_fail(GTK_IS_EDITABLE(editable), FALSE);
	GValue value = G_VALUE_INIT;
	if (editable_get_value(editable, "enable-undo", G_TYPE_BOOLEAN, &value)) {
		gboolean result = g_value_get_boolean(&value);
		g_value_unset(&value);
		return result;
	}
	return FALSE;
}

/* --- GtkEditable delegate helpers --- */

static GQuark editable_first_prop_quark(void)
{
	static GQuark q;
	if (!q)
		q = g_quark_from_static_string("dtk-editable-first-prop");
	return q;
}

static guint editable_first_prop_for(GType type)
{
	for (GType t = type; t; t = g_type_parent(t)) {
		guint v = GPOINTER_TO_UINT(g_type_get_qdata(t, editable_first_prop_quark()));
		if (v)
			return v;
	}
	return 0;
}

guint gtk_editable_install_properties(GObjectClass *object_class, guint first_prop)
{
	g_return_val_if_fail(object_class != NULL, 0);
	GType type = G_TYPE_FROM_CLASS(object_class);
	g_type_set_qdata(type, editable_first_prop_quark(), GUINT_TO_POINTER(first_prop));
	static const char *names[GTK_EDITABLE_NUM_PROPERTIES] = {
		"text", "cursor-position", "selection-bound", "editable", "width-chars",
		"max-width-chars", "xalign", "enable-undo", "complete-text", "input-interceptor"
	};
	for (guint i = 0; i < GTK_EDITABLE_NUM_PROPERTIES; i++)
		g_object_class_override_property(object_class, first_prop + i, names[i]);
	return GTK_EDITABLE_NUM_PROPERTIES;
}

static GtkEditable *editable_delegate_for(GtkEditable *editable)
{
	GtkEditableInterface *iface = editable_iface(editable);
	if (iface && iface->get_delegate)
		return iface->get_delegate(editable);
	return editable;
}

static void delegate_notify(GObject *delegate, GParamSpec *pspec, gpointer data)
{
	(void)delegate;
	if (pspec && data)
		g_object_notify(G_OBJECT(data), pspec->name);
}

static void delegate_changed(GtkEditable *delegate, gpointer data)
{
	(void)delegate;
	if (data)
		g_signal_emit_by_name(data, "changed");
}

void gtk_editable_init_delegate(GtkEditable *editable)
{
	g_return_if_fail(GTK_IS_EDITABLE(editable));
	GtkEditable *delegate = editable_delegate_for(editable);
	if (!delegate || delegate == editable)
		return;
	g_signal_connect(delegate, "notify", G_CALLBACK(delegate_notify), editable);
	if (g_signal_lookup("changed", G_OBJECT_TYPE(delegate)))
		g_signal_connect(delegate, "changed", G_CALLBACK(delegate_changed), editable);
}

void gtk_editable_finish_delegate(GtkEditable *editable)
{
	g_return_if_fail(GTK_IS_EDITABLE(editable));
	GtkEditable *delegate = editable_delegate_for(editable);
	if (!delegate || delegate == editable)
		return;
	g_signal_handlers_disconnect_by_func(delegate, delegate_notify, editable);
	g_signal_handlers_disconnect_by_func(delegate, delegate_changed, editable);
}

gboolean gtk_editable_delegate_set_property(GObject *object, guint prop_id, const GValue *value,
					    GParamSpec *pspec)
{
	(void)pspec;
	if (!object || !GTK_IS_EDITABLE(object))
		return FALSE;
	guint first = editable_first_prop_for(G_TYPE_FROM_INSTANCE(object));
	if (!first || prop_id < first)
		return FALSE;
	guint idx = prop_id - first;
	if (idx >= GTK_EDITABLE_NUM_PROPERTIES)
		return FALSE;
	GtkEditable *delegate = editable_delegate_for(GTK_EDITABLE(object));
	switch (idx) {
	case GTK_EDITABLE_PROP_TEXT:
		gtk_editable_set_text(delegate, g_value_get_string(value));
		break;
	case GTK_EDITABLE_PROP_EDITABLE:
		gtk_editable_set_editable(delegate, g_value_get_boolean(value));
		break;
	case GTK_EDITABLE_PROP_WIDTH_CHARS:
		gtk_editable_set_width_chars(delegate, g_value_get_int(value));
		break;
	case GTK_EDITABLE_PROP_MAX_WIDTH_CHARS:
		gtk_editable_set_max_width_chars(delegate, g_value_get_int(value));
		break;
	case GTK_EDITABLE_PROP_XALIGN:
		gtk_editable_set_alignment(delegate, g_value_get_float(value));
		break;
	case GTK_EDITABLE_PROP_ENABLE_UNDO:
		gtk_editable_set_enable_undo(delegate, g_value_get_boolean(value));
		break;
	case GTK_EDITABLE_PROP_INPUT_INTERCEPTOR:
		gtk_editable_set_input_interceptor(delegate, g_value_get_object(value));
		break;
	default:
		break;
	}
	return TRUE;
}

gboolean gtk_editable_delegate_get_property(GObject *object, guint prop_id, GValue *value,
					    GParamSpec *pspec)
{
	(void)pspec;
	if (!object || !GTK_IS_EDITABLE(object))
		return FALSE;
	guint first = editable_first_prop_for(G_TYPE_FROM_INSTANCE(object));
	if (!first || prop_id < first)
		return FALSE;
	guint idx = prop_id - first;
	if (idx >= GTK_EDITABLE_NUM_PROPERTIES)
		return FALSE;
	GtkEditable *delegate = editable_delegate_for(GTK_EDITABLE(object));
	switch (idx) {
	case GTK_EDITABLE_PROP_TEXT:
		g_value_set_string(value, gtk_editable_get_text(delegate));
		break;
	case GTK_EDITABLE_PROP_CURSOR_POSITION: {
		int start = 0, end = 0;
		gtk_editable_get_selection_bounds(delegate, &start, &end);
		g_value_set_int(value, start);
		break;
	}
	case GTK_EDITABLE_PROP_SELECTION_BOUND: {
		int start = 0, end = 0;
		gtk_editable_get_selection_bounds(delegate, &start, &end);
		g_value_set_int(value, end);
		break;
	}
	case GTK_EDITABLE_PROP_EDITABLE:
		g_value_set_boolean(value, gtk_editable_get_editable(delegate));
		break;
	case GTK_EDITABLE_PROP_WIDTH_CHARS:
		g_value_set_int(value, gtk_editable_get_width_chars(delegate));
		break;
	case GTK_EDITABLE_PROP_MAX_WIDTH_CHARS:
		g_value_set_int(value, gtk_editable_get_max_width_chars(delegate));
		break;
	case GTK_EDITABLE_PROP_XALIGN:
		g_value_set_float(value, gtk_editable_get_alignment(delegate));
		break;
	case GTK_EDITABLE_PROP_ENABLE_UNDO:
		g_value_set_boolean(value, gtk_editable_get_enable_undo(delegate));
		break;
	case GTK_EDITABLE_PROP_COMPLETE_TEXT: {
		char *txt = gtk_editable_get_complete_text(delegate);
		g_value_take_string(value, txt);
		break;
	}
	case GTK_EDITABLE_PROP_INPUT_INTERCEPTOR:
		g_value_set_object(value, gtk_editable_get_input_interceptor(delegate));
		break;
	default:
		break;
	}
	return TRUE;
}

gboolean gtk_editable_delegate_get_accessible_platform_state(GtkEditable *editable,
							     GtkAccessiblePlatformState state)
{
	if (!editable || !GTK_IS_EDITABLE(editable))
		return FALSE;
	GtkEditable *delegate = editable_delegate_for(editable);
	return gtk_accessible_get_platform_state(GTK_ACCESSIBLE(delegate), state);
}

void gtk_editable_set_input_interceptor(GtkEditable *editable, GtkWidget *interceptor)
{
	g_return_if_fail(GTK_IS_EDITABLE(editable));
	GValue value = G_VALUE_INIT;
	g_value_init(&value, GTK_TYPE_WIDGET);
	g_value_set_object(&value, interceptor);
	if (!editable_set_value(editable, "input-interceptor", GTK_TYPE_WIDGET, &value))
		g_object_set_data(G_OBJECT(editable), DTK_EDITABLE_INPUT_INTERCEPTOR_KEY,
				  interceptor);
	g_value_unset(&value);
}

GtkWidget *gtk_editable_get_input_interceptor(GtkEditable *editable)
{
	g_return_val_if_fail(GTK_IS_EDITABLE(editable), NULL);
	GValue value = G_VALUE_INIT;
	if (editable_get_value(editable, "input-interceptor", GTK_TYPE_WIDGET, &value)) {
		GtkWidget *result = g_value_get_object(&value);
		g_value_unset(&value);
		return result;
	}
	return g_object_get_data(G_OBJECT(editable), DTK_EDITABLE_INPUT_INTERCEPTOR_KEY);
}
