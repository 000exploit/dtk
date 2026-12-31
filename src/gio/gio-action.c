/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK GIO actions: GAction/GActionGroup/GActionMap interfaces,
 * GSimpleAction and GSimpleActionGroup.
 */
#include "gio-private.h"

#include <stdlib.h>
#include <string.h>

/* ------------------------------------------------------------------ */
/* GAction interface                                                   */
/* ------------------------------------------------------------------ */

GType g_action_get_type(void)
{
	static gsize type_id = 0;
	if (g_once_init_enter(&type_id)) {
		GType t = g_type_register_static_simple(G_TYPE_INTERFACE, "GAction",
						       sizeof(GActionInterface),
						       NULL, 0, NULL, 0);
		if (t)
			g_type_interface_add_prerequisite(t, G_TYPE_OBJECT);
		g_once_init_leave(&type_id, (gsize)(t));
	}
	return (GType)type_id;
}

const gchar *g_action_get_name(GAction *action)
{
	if (!action)
		return NULL;
	GActionInterface *iface = G_ACTION_GET_IFACE(action);
	return iface && iface->get_name ? iface->get_name(action) : NULL;
}

const GVariantType *g_action_get_parameter_type(GAction *action)
{
	if (!action)
		return NULL;
	GActionInterface *iface = G_ACTION_GET_IFACE(action);
	return iface && iface->get_parameter_type ? iface->get_parameter_type(action) : NULL;
}

const GVariantType *g_action_get_state_type(GAction *action)
{
	if (!action)
		return NULL;
	GActionInterface *iface = G_ACTION_GET_IFACE(action);
	return iface && iface->get_state_type ? iface->get_state_type(action) : NULL;
}

GVariant *g_action_get_state_hint(GAction *action)
{
	if (!action)
		return NULL;
	GActionInterface *iface = G_ACTION_GET_IFACE(action);
	return iface && iface->get_state_hint ? iface->get_state_hint(action) : NULL;
}

gboolean g_action_get_enabled(GAction *action)
{
	if (!action)
		return FALSE;
	GActionInterface *iface = G_ACTION_GET_IFACE(action);
	return iface && iface->get_enabled ? iface->get_enabled(action) : FALSE;
}

GVariant *g_action_get_state(GAction *action)
{
	if (!action)
		return NULL;
	GActionInterface *iface = G_ACTION_GET_IFACE(action);
	return iface && iface->get_state ? iface->get_state(action) : NULL;
}

void g_action_change_state(GAction *action, GVariant *value)
{
	if (!action)
		return;
	GActionInterface *iface = G_ACTION_GET_IFACE(action);
	if (iface && iface->change_state)
		iface->change_state(action, value);
}

void g_action_activate(GAction *action, GVariant *parameter)
{
	if (!action)
		return;
	GActionInterface *iface = G_ACTION_GET_IFACE(action);
	if (iface && iface->activate)
		iface->activate(action, parameter);
}

gboolean g_action_name_is_valid(const gchar *action_name)
{
	if (!action_name || !*action_name)
		return FALSE;
	/* Upstream DTK/GLib action names accept ASCII alnum, '-' and '.' and
	 * reject empty names, whitespace, '/', ':' and '_' (see GLib 2.90). */
	for (const gchar *p = action_name; *p; p++) {
		guchar c = (guchar)*p;
		if (!(g_ascii_isalnum((gchar)c) || c == '-' || c == '.'))
			return FALSE;
	}
	return TRUE;
}

gboolean g_action_parse_detailed_name(const gchar *detailed_name, gchar **action_name,
				      GVariant **target_value, GError **error)
{
	if (action_name)
		*action_name = NULL;
	if (target_value)
		*target_value = NULL;
	if (!detailed_name) {
		if (error && !*error)
			g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT,
					    "Detailed action name must not be NULL");
		return FALSE;
	}
	const gchar *paren = strchr(detailed_name, '(');
	const gchar *legacy = strstr(detailed_name, "::");
	gsize name_len;
	if (paren) {
		name_len = (gsize)(paren - detailed_name);
	} else if (legacy) {
		name_len = (gsize)(legacy - detailed_name);
	} else {
		name_len = strlen(detailed_name);
	}
	gchar *name = g_strndup(detailed_name, name_len);
	if (!g_action_name_is_valid(name)) {
		if (error && !*error)
			g_set_error(error, G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT,
				    "Invalid action name '%s'", name);
		g_free(name);
		return FALSE;
	}
	GVariant *target = NULL;
	if (paren) {
		/* Modern syntax: action(target). */
		gsize len = strlen(detailed_name);
		if (detailed_name[len - 1] != ')') {
			if (error && !*error)
				g_set_error_literal(error, G_IO_ERROR,
						    G_IO_ERROR_INVALID_ARGUMENT,
						    "Unterminated detailed action target");
			g_free(name);
			return FALSE;
		}
		gchar *inner = g_strndup(paren + 1, len - (gsize)(paren - detailed_name) - 2);
		const gchar *end = NULL;
		GError *local = NULL;
		target = g_variant_parse(NULL, inner, NULL, &end, &local);
		if (!target || (end && *end)) {
			if (error && !*error)
				g_set_error(error, G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT,
					    "Invalid target value: %s",
					    local ? local->message : "trailing data");
			g_clear_error(&local);
			g_variant_unref(target);
			g_free(inner);
			g_free(name);
			return FALSE;
		}
		g_free(inner);
	} else if (legacy) {
		/* Legacy syntax: action::target-string. */
		target = g_variant_ref_sink(
			g_variant_new_string(legacy + 2));
	}
	if (action_name)
		*action_name = name;
	else
		g_free(name);
	if (target_value)
		*target_value = target;
	else if (target)
		g_variant_unref(target);
	return TRUE;
}

gchar *g_action_print_detailed_name(const gchar *action_name, GVariant *target_value)
{
	if (!action_name)
		return NULL;
	if (!target_value)
		return g_strdup(action_name);
	if (g_variant_is_of_type(target_value, G_VARIANT_TYPE_STRING))
		return g_strdup_printf("%s::%s", action_name,
				       g_variant_get_string(target_value, NULL));
	gchar *printed = g_variant_print(target_value, FALSE);
	gchar *res = g_strdup_printf("%s(%s)", action_name, printed);
	g_free(printed);
	return res;
}

/* ------------------------------------------------------------------ */
/* GActionGroup / GActionMap interfaces                                */
/* ------------------------------------------------------------------ */

GType g_action_group_get_type(void)
{
	static gsize type_id = 0;
	if (g_once_init_enter(&type_id)) {
		GType t = g_type_register_static_simple(G_TYPE_INTERFACE, "GActionGroup",
						       sizeof(GActionGroupInterface),
						       NULL, 0, NULL, 0);
		if (t)
			g_type_interface_add_prerequisite(t, G_TYPE_OBJECT);
		g_once_init_leave(&type_id, (gsize)(t));
	}
	return (GType)type_id;
}

GType g_action_map_get_type(void)
{
	static gsize type_id = 0;
	if (g_once_init_enter(&type_id)) {
		GType t = g_type_register_static_simple(G_TYPE_INTERFACE, "GActionMap",
						       sizeof(GActionMapInterface),
						       NULL, 0, NULL, 0);
		if (t)
			g_type_interface_add_prerequisite(t, G_TYPE_OBJECT);
		g_once_init_leave(&type_id, (gsize)(t));
	}
	return (GType)type_id;
}

static GActionGroupInterface *dtk_action_group_iface(gpointer obj)
{
	return obj ? G_ACTION_GROUP_GET_IFACE(obj) : NULL;
}

gboolean g_action_group_has_action(GActionGroup *action_group, const gchar *action_name)
{
	GActionGroupInterface *iface = dtk_action_group_iface(action_group);
	return iface && iface->has_action ? iface->has_action(action_group, action_name) : FALSE;
}

gchar **g_action_group_list_actions(GActionGroup *action_group)
{
	GActionGroupInterface *iface = dtk_action_group_iface(action_group);
	if (iface && iface->list_actions)
		return iface->list_actions(action_group);
	return g_new0(gchar *, 1);
}

const GVariantType *g_action_group_get_action_parameter_type(GActionGroup *action_group,
							     const gchar *action_name)
{
	GActionGroupInterface *iface = dtk_action_group_iface(action_group);
	return iface && iface->get_action_parameter_type ?
		       iface->get_action_parameter_type(action_group, action_name) :
		       NULL;
}

const GVariantType *g_action_group_get_action_state_type(GActionGroup *action_group,
							 const gchar *action_name)
{
	GActionGroupInterface *iface = dtk_action_group_iface(action_group);
	return iface && iface->get_action_state_type ?
		       iface->get_action_state_type(action_group, action_name) :
		       NULL;
}

GVariant *g_action_group_get_action_state_hint(GActionGroup *action_group,
					       const gchar *action_name)
{
	GActionGroupInterface *iface = dtk_action_group_iface(action_group);
	return iface && iface->get_action_state_hint ?
		       iface->get_action_state_hint(action_group, action_name) :
		       NULL;
}

gboolean g_action_group_get_action_enabled(GActionGroup *action_group, const gchar *action_name)
{
	GActionGroupInterface *iface = dtk_action_group_iface(action_group);
	return iface && iface->get_action_enabled ?
		       iface->get_action_enabled(action_group, action_name) :
		       FALSE;
}

GVariant *g_action_group_get_action_state(GActionGroup *action_group, const gchar *action_name)
{
	GActionGroupInterface *iface = dtk_action_group_iface(action_group);
	return iface && iface->get_action_state ?
		       iface->get_action_state(action_group, action_name) :
		       NULL;
}

void g_action_group_change_action_state(GActionGroup *action_group, const gchar *action_name,
					GVariant *value)
{
	GActionGroupInterface *iface = dtk_action_group_iface(action_group);
	if (iface && iface->change_action_state)
		iface->change_action_state(action_group, action_name, value);
}

void g_action_group_activate_action(GActionGroup *action_group, const gchar *action_name,
				    GVariant *parameter)
{
	GActionGroupInterface *iface = dtk_action_group_iface(action_group);
	if (iface && iface->activate_action)
		iface->activate_action(action_group, action_name, parameter);
}

void g_action_group_action_added(GActionGroup *action_group, const gchar *action_name)
{
	if (action_group)
		g_signal_emit_by_name(action_group, "action-added", action_name);
}

void g_action_group_action_removed(GActionGroup *action_group, const gchar *action_name)
{
	if (action_group)
		g_signal_emit_by_name(action_group, "action-removed", action_name);
}

void g_action_group_action_enabled_changed(GActionGroup *action_group, const gchar *action_name,
					   gboolean enabled)
{
	if (action_group)
		g_signal_emit_by_name(action_group, "action-enabled-changed", action_name,
				      enabled);
}

void g_action_group_action_state_changed(GActionGroup *action_group, const gchar *action_name,
					 GVariant *state)
{
	if (action_group)
		g_signal_emit_by_name(action_group, "action-state-changed", action_name, state);
}

gboolean g_action_group_query_action(GActionGroup *action_group, const gchar *action_name,
				     gboolean *enabled, const GVariantType **parameter_type,
				     const GVariantType **state_type, GVariant **state_hint,
				     GVariant **state)
{
	if (!action_group || !action_name)
		return FALSE;
	GActionGroupInterface *iface = dtk_action_group_iface(action_group);
	if (iface && iface->query_action)
		return iface->query_action(action_group, action_name, enabled, parameter_type,
					   state_type, state_hint, state);
	if (!g_action_group_has_action(action_group, action_name))
		return FALSE;
	if (enabled)
		*enabled = g_action_group_get_action_enabled(action_group, action_name);
	if (parameter_type)
		*parameter_type = g_action_group_get_action_parameter_type(action_group,
									  action_name);
	if (state_type)
		*state_type = g_action_group_get_action_state_type(action_group, action_name);
	if (state_hint)
		*state_hint = g_action_group_get_action_state_hint(action_group, action_name);
	if (state)
		*state = g_action_group_get_action_state(action_group, action_name);
	return TRUE;
}

GAction *g_action_map_lookup_action(GActionMap *action_map, const gchar *action_name)
{
	if (!action_map || !action_name)
		return NULL;
	GActionMapInterface *iface = G_ACTION_MAP_GET_IFACE(action_map);
	return iface && iface->lookup_action ? iface->lookup_action(action_map, action_name) :
					       NULL;
}

void g_action_map_add_action(GActionMap *action_map, GAction *action)
{
	if (!action_map || !action)
		return;
	GActionMapInterface *iface = G_ACTION_MAP_GET_IFACE(action_map);
	if (iface && iface->add_action)
		iface->add_action(action_map, action);
}

void g_action_map_remove_action(GActionMap *action_map, const gchar *action_name)
{
	if (!action_map || !action_name)
		return;
	GActionMapInterface *iface = G_ACTION_MAP_GET_IFACE(action_map);
	if (iface && iface->remove_action)
		iface->remove_action(action_map, action_name);
}

typedef struct {
	const GActionEntry *entry;
	gpointer user_data;
} DTKActionEntryData;

static void dtk_action_entry_activate(GSimpleAction *action, GVariant *parameter,
				      gpointer user_data)
{
	DTKActionEntryData *data = user_data;
	if (data && data->entry && data->entry->activate)
		data->entry->activate(action, parameter, data->user_data);
}

static void dtk_action_entry_change_state(GSimpleAction *action, GVariant *value,
					  gpointer user_data)
{
	DTKActionEntryData *data = user_data;
	if (data && data->entry && data->entry->change_state)
		data->entry->change_state(action, value, data->user_data);
}

void g_action_map_add_action_entries(GActionMap *action_map, const GActionEntry *entries,
				     gint n_entries, gpointer user_data)
{
	if (!action_map || !entries || n_entries <= 0)
		return;
	for (gint i = 0; i < n_entries; i++) {
		const GActionEntry *entry = &entries[i];
		if (!entry->name)
			continue;
		if (g_action_map_lookup_action(action_map, entry->name)) {
			g_warning("Action '%s' is already added to the group", entry->name);
			continue;
		}
		gchar *param_type = entry->parameter_type ?
					    g_strdup(entry->parameter_type) : NULL;
		GSimpleAction *action = NULL;
		if (entry->state) {
			GError *error = NULL;
			GVariant *state = g_variant_parse(NULL, entry->state, NULL, NULL,
							  &error);
			if (!state) {
				g_warning("Invalid state '%s' for action '%s': %s",
					  entry->state, entry->name,
					  error ? error->message : "parse error");
				g_clear_error(&error);
			}
			action = g_simple_action_new_stateful(
				entry->name, param_type ? (const GVariantType *)param_type : NULL,
				state);
			if (state)
				g_variant_unref(state);
		} else {
			action = g_simple_action_new(
				entry->name, param_type ? (const GVariantType *)param_type : NULL);
		}
		g_free(param_type);
		if (!action)
			continue;
		DTKActionEntryData *data = g_new0(DTKActionEntryData, 1);
		data->entry = entry;
		data->user_data = user_data;
		g_object_set_qdata_full(G_OBJECT(action),
					g_quark_from_static_string("dtk-action-entry"),
					data, g_free);
		if (entry->activate)
			g_signal_connect(action, "activate", G_CALLBACK(dtk_action_entry_activate),
					 data);
		if (entry->change_state)
			g_signal_connect(action, "change-state",
					 G_CALLBACK(dtk_action_entry_change_state), data);
		g_action_map_add_action(action_map, G_ACTION(action));
		g_object_unref(action);
	}
}

void g_action_map_remove_action_entries(GActionMap *action_map, const GActionEntry *entries,
					gint n_entries)
{
	if (!action_map || !entries)
		return;
	for (gint i = 0; i < n_entries; i++)
		if (entries[i].name)
			g_action_map_remove_action(action_map, entries[i].name);
}

/* ------------------------------------------------------------------ */
/* GSimpleAction                                                       */
/* ------------------------------------------------------------------ */

typedef struct _GSimpleActionClass GSimpleActionClass;
struct _GSimpleAction {
	GObject parent_instance;
	gchar *name;
	gchar *parameter_type;
	gboolean enabled;
	gboolean stateful;
	GVariant *state;
	GVariant *state_hint;
};
struct _GSimpleActionClass {
	GObjectClass parent_class;
	void (*change_state)(GSimpleAction *action, GVariant *value);
	void (*activate)(GSimpleAction *action, GVariant *parameter);
};

enum {
	SIMPLE_ACTION_PROP_0,
	SIMPLE_ACTION_PROP_ENABLED,
	SIMPLE_ACTION_PROP_NAME,
	SIMPLE_ACTION_PROP_STATE,
	SIMPLE_ACTION_PROP_STATE_HINT
};

static void g_simple_action_action_iface_init(GActionInterface *iface);

G_DEFINE_TYPE_WITH_CODE(GSimpleAction, g_simple_action, G_TYPE_OBJECT,
			G_IMPLEMENT_INTERFACE(G_TYPE_ACTION, g_simple_action_action_iface_init))

static void g_simple_action_set_property(GObject *object, guint prop_id, const GValue *value,
					 GParamSpec *pspec)
{
	(void)pspec;
	GSimpleAction *self = (GSimpleAction *)object;
	switch (prop_id) {
	case SIMPLE_ACTION_PROP_ENABLED:
		g_simple_action_set_enabled(self, g_value_get_boolean(value));
		break;
	default:
		break;
	}
}

static void g_simple_action_get_property(GObject *object, guint prop_id, GValue *value,
					 GParamSpec *pspec)
{
	(void)pspec;
	GSimpleAction *self = (GSimpleAction *)object;
	switch (prop_id) {
	case SIMPLE_ACTION_PROP_ENABLED:
		g_value_set_boolean(value, self->enabled);
		break;
	case SIMPLE_ACTION_PROP_NAME:
		g_value_set_string(value, self->name);
		break;
	case SIMPLE_ACTION_PROP_STATE:
		g_value_set_boxed(value, self->state);
		break;
	case SIMPLE_ACTION_PROP_STATE_HINT:
		g_value_set_boxed(value, self->state_hint);
		break;
	default:
		break;
	}
}

static void g_simple_action_finalize(GObject *object)
{
	GSimpleAction *self = (GSimpleAction *)object;
	g_free(self->name);
	g_free(self->parameter_type);
	if (self->state)
		g_variant_unref(self->state);
	if (self->state_hint)
		g_variant_unref(self->state_hint);
	G_OBJECT_CLASS(g_simple_action_parent_class)->finalize(object);
}

static void g_simple_action_real_change_state(GSimpleAction *self, GVariant *value)
{
	g_simple_action_set_state(self, value);
}

static void g_simple_action_class_init(GSimpleActionClass *klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS(klass);
	object_class->set_property = g_simple_action_set_property;
	object_class->get_property = g_simple_action_get_property;
	object_class->finalize = g_simple_action_finalize;
	klass->change_state = g_simple_action_real_change_state;
	g_signal_new("activate", G_TYPE_SIMPLE_ACTION,
		     G_SIGNAL_RUN_LAST | G_SIGNAL_NO_RECURSE | G_SIGNAL_NO_HOOKS, 0, NULL, NULL,
		     NULL, G_TYPE_NONE, 1, G_TYPE_VARIANT);
	g_signal_new("change-state", G_TYPE_SIMPLE_ACTION,
		     G_SIGNAL_RUN_LAST | G_SIGNAL_NO_RECURSE | G_SIGNAL_NO_HOOKS,
		     G_STRUCT_OFFSET(GSimpleActionClass, change_state), NULL, NULL, NULL,
		     G_TYPE_NONE, 1, G_TYPE_VARIANT);
	g_object_class_install_property(
		object_class, SIMPLE_ACTION_PROP_ENABLED,
		g_param_spec_boolean("enabled", "Enabled", "Whether the action is enabled", TRUE,
				     G_PARAM_READWRITE | G_PARAM_STATIC_STRINGS));
	g_object_class_install_property(
		object_class, SIMPLE_ACTION_PROP_NAME,
		g_param_spec_string("name", "Name", "The name of the action", NULL,
				    G_PARAM_READABLE | G_PARAM_STATIC_STRINGS));
	g_object_class_install_property(
		object_class, SIMPLE_ACTION_PROP_STATE,
		g_param_spec_variant("state", "State", "The state of the action",
				     G_VARIANT_TYPE_ANY, NULL, G_PARAM_READABLE | G_PARAM_STATIC_STRINGS));
	g_object_class_install_property(
		object_class, SIMPLE_ACTION_PROP_STATE_HINT,
		g_param_spec_variant("state-hint", "State hint", "Hint for the state",
				     G_VARIANT_TYPE_ANY, NULL, G_PARAM_READABLE | G_PARAM_STATIC_STRINGS));
}

static void g_simple_action_init(GSimpleAction *self)
{
	self->enabled = TRUE;
}

GSimpleAction *g_simple_action_new(const gchar *name, const GVariantType *parameter_type)
{
	if (!g_action_name_is_valid(name)) {
		g_warning("g_simple_action_new: invalid action name '%s'",
			  name ? name : "(null)");
		return NULL;
	}
	GSimpleAction *self = g_object_new(G_TYPE_SIMPLE_ACTION, NULL);
	self->name = g_strdup(name);
	self->parameter_type = parameter_type ? g_strdup((const gchar *)parameter_type) : NULL;
	self->enabled = TRUE;
	return self;
}

GSimpleAction *g_simple_action_new_stateful(const gchar *name, const GVariantType *parameter_type,
					    GVariant *state)
{
	GSimpleAction *self = g_simple_action_new(name, parameter_type);
	if (!self)
		return NULL;
	self->stateful = TRUE;
	self->state = state ? g_variant_ref_sink(state) : g_variant_ref_sink(
		g_variant_new_boolean(FALSE));
	return self;
}

void g_simple_action_set_enabled(GSimpleAction *simple, gboolean enabled)
{
	if (!simple)
		return;
	enabled = enabled ? TRUE : FALSE;
	if (simple->enabled == enabled)
		return;
	simple->enabled = enabled;
	g_object_notify(G_OBJECT(simple), "enabled");
}

void g_simple_action_set_state(GSimpleAction *simple, GVariant *value)
{
	if (!simple || !value)
		return;
	if (!simple->stateful) {
		g_warning("g_simple_action_set_state: action '%s' is not stateful", simple->name);
		return;
	}
	if (simple->state && !g_variant_is_of_type(value, g_variant_get_type(simple->state))) {
		g_warning("g_simple_action_set_state: state type mismatch for action '%s'",
			  simple->name);
		return;
	}
	g_variant_ref_sink(value);
	if (simple->state)
		g_variant_unref(simple->state);
	simple->state = value;
	g_object_notify(G_OBJECT(simple), "state");
}

void g_simple_action_set_state_hint(GSimpleAction *simple, GVariant *state_hint)
{
	if (!simple)
		return;
	GVariant *new_hint = state_hint ? g_variant_ref_sink(state_hint) : NULL;
	if (simple->state_hint)
		g_variant_unref(simple->state_hint);
	simple->state_hint = new_hint;
	g_object_notify(G_OBJECT(simple), "state-hint");
}

static const gchar *simple_action_get_name(GAction *action)
{
	return ((GSimpleAction *)action)->name;
}

static const GVariantType *simple_action_get_parameter_type(GAction *action)
{
	GSimpleAction *self = (GSimpleAction *)action;
	return self->parameter_type ? (const GVariantType *)self->parameter_type : NULL;
}

static const GVariantType *simple_action_get_state_type(GAction *action)
{
	GSimpleAction *self = (GSimpleAction *)action;
	return self->state && self->stateful ? g_variant_get_type(self->state) : NULL;
}

static GVariant *simple_action_get_state_hint(GAction *action)
{
	GSimpleAction *self = (GSimpleAction *)action;
	return self->state_hint ? g_variant_ref(self->state_hint) : NULL;
}

static gboolean simple_action_get_enabled(GAction *action)
{
	return ((GSimpleAction *)action)->enabled;
}

static GVariant *simple_action_get_state(GAction *action)
{
	GSimpleAction *self = (GSimpleAction *)action;
	return self->stateful && self->state ? g_variant_ref(self->state) : NULL;
}

static void simple_action_change_state(GAction *action, GVariant *value)
{
	GSimpleAction *self = (GSimpleAction *)action;
	if (!self->stateful) {
		g_warning("g_action_change_state: action '%s' is not stateful", self->name);
		return;
	}
	if (!value || (self->state &&
		       !g_variant_is_of_type(value, g_variant_get_type(self->state)))) {
		g_warning("g_action_change_state: value type mismatch for action '%s'",
			  self->name);
		return;
	}
	g_signal_emit_by_name(action, "change-state", value);
}

static void simple_action_activate(GAction *action, GVariant *parameter)
{
	GSimpleAction *self = (GSimpleAction *)action;
	if (!self->enabled)
		return;
	if (self->parameter_type) {
		if (!parameter ||
		    !g_variant_is_of_type(parameter, (const GVariantType *)self->parameter_type)) {
			g_warning("g_action_activate: parameter type mismatch for action '%s'",
				  self->name);
			return;
		}
	} else if (parameter) {
		g_warning("g_action_activate: action '%s' takes no parameters", self->name);
		return;
	}
	g_signal_emit_by_name(action, "activate", parameter);
}

static void g_simple_action_action_iface_init(GActionInterface *iface)
{
	iface->get_name = simple_action_get_name;
	iface->get_parameter_type = simple_action_get_parameter_type;
	iface->get_state_type = simple_action_get_state_type;
	iface->get_state_hint = simple_action_get_state_hint;
	iface->get_enabled = simple_action_get_enabled;
	iface->get_state = simple_action_get_state;
	iface->change_state = simple_action_change_state;
	iface->activate = simple_action_activate;
}

/* ------------------------------------------------------------------ */
/* GSimpleActionGroup                                                  */
/* ------------------------------------------------------------------ */

typedef struct {
	GHashTable *actions; /* name -> GAction* (ref) */
} DTKSimpleActionGroupPriv;

static void dtk_sag_action_enabled_notify(GObject *object, GParamSpec *pspec, gpointer user_data)
{
	(void)pspec;
	GActionGroup *group = user_data;
	const gchar *name = g_action_get_name((GAction *)object);
	if (name)
		g_action_group_action_enabled_changed(group, name, g_action_get_enabled((GAction *)object));
}

static void dtk_sag_action_state_notify(GObject *object, GParamSpec *pspec, gpointer user_data)
{
	(void)pspec;
	GActionGroup *group = user_data;
	const gchar *name = g_action_get_name((GAction *)object);
	if (!name)
		return;
	GVariant *state = g_action_get_state((GAction *)object);
	g_action_group_action_state_changed(group, name, state);
	if (state)
		g_variant_unref(state);
}

static void g_simple_action_group_action_group_iface_init(GActionGroupInterface *iface);
static void g_simple_action_group_action_map_iface_init(GActionMapInterface *iface);

G_DEFINE_TYPE_WITH_CODE(GSimpleActionGroup, g_simple_action_group, G_TYPE_OBJECT,
			G_IMPLEMENT_INTERFACE(G_TYPE_ACTION_GROUP,
					      g_simple_action_group_action_group_iface_init)
			G_IMPLEMENT_INTERFACE(G_TYPE_ACTION_MAP,
					      g_simple_action_group_action_map_iface_init))

static void g_simple_action_group_finalize(GObject *object)
{
	GSimpleActionGroup *self = (GSimpleActionGroup *)object;
	DTKSimpleActionGroupPriv *priv = self->priv;
	if (priv) {
		if (priv->actions)
			g_hash_table_destroy(priv->actions);
		g_free(priv);
	}
	G_OBJECT_CLASS(g_simple_action_group_parent_class)->finalize(object);
}

static void g_simple_action_group_class_init(GSimpleActionGroupClass *klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS(klass);
	object_class->finalize = g_simple_action_group_finalize;
	g_signal_new("action-added", G_TYPE_SIMPLE_ACTION_GROUP,
		     G_SIGNAL_RUN_LAST | G_SIGNAL_NO_RECURSE | G_SIGNAL_NO_HOOKS, 0, NULL, NULL,
		     NULL, G_TYPE_NONE, 1, G_TYPE_STRING);
	g_signal_new("action-removed", G_TYPE_SIMPLE_ACTION_GROUP,
		     G_SIGNAL_RUN_LAST | G_SIGNAL_NO_RECURSE | G_SIGNAL_NO_HOOKS, 0, NULL, NULL,
		     NULL, G_TYPE_NONE, 1, G_TYPE_STRING);
	g_signal_new("action-enabled-changed", G_TYPE_SIMPLE_ACTION_GROUP,
		     G_SIGNAL_RUN_LAST | G_SIGNAL_NO_RECURSE | G_SIGNAL_NO_HOOKS, 0, NULL, NULL,
		     NULL, G_TYPE_NONE, 2, G_TYPE_STRING, G_TYPE_BOOLEAN);
	g_signal_new("action-state-changed", G_TYPE_SIMPLE_ACTION_GROUP,
		     G_SIGNAL_RUN_LAST | G_SIGNAL_NO_RECURSE | G_SIGNAL_NO_HOOKS, 0, NULL, NULL,
		     NULL, G_TYPE_NONE, 2, G_TYPE_STRING, G_TYPE_VARIANT);
}

static void g_simple_action_group_init(GSimpleActionGroup *self)
{
	DTKSimpleActionGroupPriv *priv = g_new0(DTKSimpleActionGroupPriv, 1);
	priv->actions = g_hash_table_new_full(g_str_hash, g_str_equal, g_free,
					      (GDestroyNotify)g_object_unref);
	self->priv = priv;
}

GSimpleActionGroup *g_simple_action_group_new(void)
{
	return g_object_new(G_TYPE_SIMPLE_ACTION_GROUP, NULL);
}

static GAction *dtk_sag_lookup(GActionMap *map, const gchar *name)
{
	GSimpleActionGroup *self = (GSimpleActionGroup *)map;
	DTKSimpleActionGroupPriv *priv = self->priv;
	if (!priv || !priv->actions || !name)
		return NULL;
	return g_hash_table_lookup(priv->actions, name);
}

static void dtk_sag_add(GActionMap *map, GAction *action)
{
	GSimpleActionGroup *self = (GSimpleActionGroup *)map;
	DTKSimpleActionGroupPriv *priv = self->priv;
	const gchar *name = g_action_get_name(action);
	if (!name || !*name) {
		g_warning("g_action_map_add_action: action has no name");
		return;
	}
	if (g_hash_table_contains(priv->actions, name)) {
		g_warning("g_action_map_add_action: action '%s' already exists", name);
		return;
	}
	g_hash_table_insert(priv->actions, g_strdup(name), g_object_ref(action));
	g_signal_connect_object(action, "notify::enabled",
				G_CALLBACK(dtk_sag_action_enabled_notify), self, 0);
	g_signal_connect_object(action, "notify::state",
				G_CALLBACK(dtk_sag_action_state_notify), self, 0);
	g_action_group_action_added(G_ACTION_GROUP(self), name);
}

static void dtk_sag_remove(GActionMap *map, const gchar *name)
{
	GSimpleActionGroup *self = (GSimpleActionGroup *)map;
	DTKSimpleActionGroupPriv *priv = self->priv;
	if (!name || !g_hash_table_contains(priv->actions, name))
		return;
	GAction *action = g_hash_table_lookup(priv->actions, name);
	g_signal_handlers_disconnect_by_func(action, G_CALLBACK(dtk_sag_action_enabled_notify),
					     self);
	g_signal_handlers_disconnect_by_func(action, G_CALLBACK(dtk_sag_action_state_notify),
					     self);
	g_hash_table_remove(priv->actions, name);
	g_action_group_action_removed(G_ACTION_GROUP(self), name);
}

static gboolean dtk_sag_has_action(GActionGroup *group, const gchar *name)
{
	return dtk_sag_lookup((GActionMap *)group, name) != NULL;
}

static gchar **dtk_sag_list_actions(GActionGroup *group)
{
	GSimpleActionGroup *self = (GSimpleActionGroup *)group;
	DTKSimpleActionGroupPriv *priv = self->priv;
	GList *keys = g_hash_table_get_keys(priv->actions);
	keys = g_list_sort(keys, (GCompareFunc)g_strcmp0);
	guint n = g_list_length(keys);
	gchar **out = g_new0(gchar *, n + 1);
	guint i = 0;
	for (GList *l = keys; l; l = l->next)
		out[i++] = g_strdup(l->data);
	g_list_free(keys);
	return out;
}

static gboolean dtk_sag_get_enabled(GActionGroup *group, const gchar *name)
{
	GAction *action = dtk_sag_lookup((GActionMap *)group, name);
	return action ? g_action_get_enabled(action) : FALSE;
}

static const GVariantType *dtk_sag_get_param_type(GActionGroup *group, const gchar *name)
{
	GAction *action = dtk_sag_lookup((GActionMap *)group, name);
	return action ? g_action_get_parameter_type(action) : NULL;
}

static const GVariantType *dtk_sag_get_state_type(GActionGroup *group, const gchar *name)
{
	GAction *action = dtk_sag_lookup((GActionMap *)group, name);
	return action ? g_action_get_state_type(action) : NULL;
}

static GVariant *dtk_sag_get_state_hint(GActionGroup *group, const gchar *name)
{
	GAction *action = dtk_sag_lookup((GActionMap *)group, name);
	return action ? g_action_get_state_hint(action) : NULL;
}

static GVariant *dtk_sag_get_state(GActionGroup *group, const gchar *name)
{
	GAction *action = dtk_sag_lookup((GActionMap *)group, name);
	return action ? g_action_get_state(action) : NULL;
}

static void dtk_sag_change_state(GActionGroup *group, const gchar *name, GVariant *value)
{
	GAction *action = dtk_sag_lookup((GActionMap *)group, name);
	if (!action) {
		g_warning("g_action_group_change_action_state: action '%s' not found", name);
		return;
	}
	g_action_change_state(action, value);
}

static void dtk_sag_activate(GActionGroup *group, const gchar *name, GVariant *parameter)
{
	GAction *action = dtk_sag_lookup((GActionMap *)group, name);
	if (!action) {
		g_warning("g_action_group_activate_action: action '%s' not found", name);
		return;
	}
	g_action_activate(action, parameter);
}

static gboolean dtk_sag_query_action(GActionGroup *group, const gchar *name, gboolean *enabled,
				     const GVariantType **parameter_type,
				     const GVariantType **state_type, GVariant **state_hint,
				     GVariant **state)
{
	GAction *action = dtk_sag_lookup((GActionMap *)group, name);
	if (!action)
		return FALSE;
	if (enabled)
		*enabled = g_action_get_enabled(action);
	if (parameter_type)
		*parameter_type = g_action_get_parameter_type(action);
	if (state_type)
		*state_type = g_action_get_state_type(action);
	if (state_hint)
		*state_hint = g_action_get_state_hint(action);
	if (state)
		*state = g_action_get_state(action);
	return TRUE;
}

static void g_simple_action_group_action_group_iface_init(GActionGroupInterface *iface)
{
	iface->has_action = dtk_sag_has_action;
	iface->list_actions = dtk_sag_list_actions;
	iface->get_action_enabled = dtk_sag_get_enabled;
	iface->get_action_parameter_type = dtk_sag_get_param_type;
	iface->get_action_state_type = dtk_sag_get_state_type;
	iface->get_action_state_hint = dtk_sag_get_state_hint;
	iface->get_action_state = dtk_sag_get_state;
	iface->change_action_state = dtk_sag_change_state;
	iface->activate_action = dtk_sag_activate;
	iface->query_action = dtk_sag_query_action;
}

static void g_simple_action_group_action_map_iface_init(GActionMapInterface *iface)
{
	iface->lookup_action = dtk_sag_lookup;
	iface->add_action = dtk_sag_add;
	iface->remove_action = dtk_sag_remove;
}

/* Deprecated compatibility API */
GAction *g_simple_action_group_lookup(GSimpleActionGroup *simple, const gchar *action_name)
{
	return dtk_sag_lookup(G_ACTION_MAP(simple), action_name);
}

void g_simple_action_group_insert(GSimpleActionGroup *simple, GAction *action)
{
	dtk_sag_add(G_ACTION_MAP(simple), action);
}

void g_simple_action_group_remove(GSimpleActionGroup *simple, const gchar *action_name)
{
	dtk_sag_remove(G_ACTION_MAP(simple), action_name);
}

void g_simple_action_group_add_entries(GSimpleActionGroup *simple, const GActionEntry *entries,
				       gint n_entries, gpointer user_data)
{
	g_action_map_add_action_entries(G_ACTION_MAP(simple), entries, n_entries, user_data);
}
