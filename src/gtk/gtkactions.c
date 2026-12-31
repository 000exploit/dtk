/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK GTK actions integration: GtkActionable interface, action helpers,
 * widget class actions/property actions and ancestor action resolution.
 */
#include "gtk-private.h"
#include "gtk-action-private.h"
#include "gtk-modelbutton-private.h"
#include "gtk-keyboard-private.h"

#include <stdarg.h>
#include <string.h>

/* ------------------------------------------------------------------ */
/* Variant boxed type for action-target properties                     */
/* ------------------------------------------------------------------ */

static gpointer dtk_variant_boxed_copy(gpointer value)
{
	return value ? g_variant_ref((GVariant *)value) : NULL;
}

static void dtk_variant_boxed_free(gpointer value)
{
	if (value)
		g_variant_unref((GVariant *)value);
}

GType dtk_variant_boxed_get_type(void)
{
	static gsize type_id = 0;
	if (g_once_init_enter_pointer((gpointer *)&type_id)) {
		GType id = g_boxed_type_register_static("DtkVariant", dtk_variant_boxed_copy,
							dtk_variant_boxed_free);
		g_once_init_leave_pointer((gpointer *)&type_id, (gpointer)id);
	}
	return (GType)type_id;
}

/* ------------------------------------------------------------------ */
/* GtkActionable interface                                             */
/* ------------------------------------------------------------------ */

G_DEFINE_INTERFACE(GtkActionable, gtk_actionable, GTK_TYPE_WIDGET)

static void gtk_actionable_default_init(GtkActionableInterface *iface)
{
	g_object_interface_install_property(iface,
		g_param_spec_string("action-name", "Action name", "Action name", NULL,
				    G_PARAM_READWRITE | G_PARAM_STATIC_NAME));
	g_object_interface_install_property(iface,
		g_param_spec_variant("action-target", "Action target", "Action target",
				     G_VARIANT_TYPE_ANY, NULL,
				     G_PARAM_READWRITE | G_PARAM_STATIC_NAME));
}

const char *gtk_actionable_get_action_name(GtkActionable *actionable)
{
	g_return_val_if_fail(GTK_IS_ACTIONABLE(actionable), NULL);
	GtkActionableInterface *iface = GTK_ACTIONABLE_GET_IFACE(actionable);
	return iface && iface->get_action_name ? iface->get_action_name(actionable) : NULL;
}

void gtk_actionable_set_action_name(GtkActionable *actionable, const char *action_name)
{
	g_return_if_fail(GTK_IS_ACTIONABLE(actionable));
	GtkActionableInterface *iface = GTK_ACTIONABLE_GET_IFACE(actionable);
	if (iface && iface->set_action_name)
		iface->set_action_name(actionable, action_name);
}

GVariant *gtk_actionable_get_action_target_value(GtkActionable *actionable)
{
	g_return_val_if_fail(GTK_IS_ACTIONABLE(actionable), NULL);
	GtkActionableInterface *iface = GTK_ACTIONABLE_GET_IFACE(actionable);
	return iface && iface->get_action_target_value ?
		       iface->get_action_target_value(actionable) :
		       NULL;
}

void gtk_actionable_set_action_target_value(GtkActionable *actionable, GVariant *target_value)
{
	g_return_if_fail(GTK_IS_ACTIONABLE(actionable));
	GtkActionableInterface *iface = GTK_ACTIONABLE_GET_IFACE(actionable);
	if (iface && iface->set_action_target_value)
		iface->set_action_target_value(actionable, target_value);
}

void gtk_actionable_set_action_target(GtkActionable *actionable, const char *format_string, ...)
{
	g_return_if_fail(GTK_IS_ACTIONABLE(actionable));
	GVariant *target = NULL;
	if (format_string) {
		va_list ap;
		va_start(ap, format_string);
		target = g_variant_new_va(format_string, NULL, &ap);
		va_end(ap);
	}
	gtk_actionable_set_action_target_value(actionable, target);
}

void gtk_actionable_set_detailed_action_name(GtkActionable *actionable,
					     const char *detailed_action_name)
{
	g_return_if_fail(GTK_IS_ACTIONABLE(actionable));
	if (!detailed_action_name) {
		gtk_actionable_set_action_name(actionable, NULL);
		gtk_actionable_set_action_target_value(actionable, NULL);
		return;
	}
	gchar *name = NULL;
	GVariant *target = NULL;
	GError *error = NULL;
	if (!g_action_parse_detailed_name(detailed_action_name, &name, &target, &error)) {
		g_warning("gtk_actionable_set_detailed_action_name: %s",
			  error ? error->message : "invalid action name");
		g_clear_error(&error);
		return;
	}
	gtk_actionable_set_action_name(actionable, name);
	gtk_actionable_set_action_target_value(actionable, target);
	g_free(name);
	if (target)
		g_variant_unref(target);
}

/* ------------------------------------------------------------------ */
/* Widget class actions                                                */
/* ------------------------------------------------------------------ */

typedef struct DtkWidgetAction {
	GType owner;
	char *name;
	const GVariantType *parameter_type; /* owned for installed actions */
	const GVariantType *state_type;
	GtkWidgetActionActivateFunc activate;
	GParamSpec *pspec;
	char *property_name;
	struct DtkWidgetAction *next;
} DtkWidgetAction;

static GHashTable *class_actions; /* GtkWidgetClass* -> DtkWidgetAction* head */

static DtkWidgetAction *class_action_find(GtkWidgetClass *klass, const char *name,
					  GtkWidgetClass **owner_class)
{
	if (!class_actions || !klass || !name)
		return NULL;
	for (GType t = G_TYPE_FROM_CLASS(klass); t; t = g_type_parent(t)) {
		GtkWidgetClass *c = g_type_class_peek(t);
		if (!c)
			continue;
		for (DtkWidgetAction *a = g_hash_table_lookup(class_actions, c); a; a = a->next) {
			if (strcmp(a->name, name) == 0) {
				if (owner_class)
					*owner_class = c;
				return a;
			}
		}
	}
	return NULL;
}


/* Widget class key bindings (gtk_widget_class_add_binding_action). */
typedef struct DtkClassBinding {
	guint keyval;
	GdkModifierType modifiers;
	char *action_name;
	GVariant *args;
	int kind; /* 0 action, 1 callback, 2 signal */
	GtkShortcutFunc callback;
	gpointer user_data;
	char *signal_name;
	struct DtkClassBinding *next;
} DtkClassBinding;

static GHashTable *class_bindings; /* GtkWidgetClass* -> DtkClassBinding* */

static GdkModifierType binding_modifier_mask(GdkModifierType mods)
{
	return mods & (GDK_SHIFT_MASK | GDK_CONTROL_MASK | GDK_ALT_MASK | GDK_SUPER_MASK |
		       GDK_META_MASK | GDK_HYPER_MASK);
}

void gtk_widget_class_add_binding_action(GtkWidgetClass *widget_class, guint keyval,
					 GdkModifierType mods, const char *action_name,
					 const char *format_string, ...)
{
	g_return_if_fail(widget_class != NULL);
	g_return_if_fail(action_name != NULL);
	DtkClassBinding *binding = g_new0(DtkClassBinding, 1);
	binding->keyval = keyval;
	binding->modifiers = binding_modifier_mask(mods);
	binding->action_name = g_strdup(action_name);
	if (format_string) {
		va_list args;
		va_start(args, format_string);
		binding->args = g_variant_ref_sink(g_variant_new_va(format_string, NULL, &args));
		va_end(args);
	}
	if (!class_bindings)
		class_bindings = g_hash_table_new(g_direct_hash, g_direct_equal);
	binding->next = g_hash_table_lookup(class_bindings, widget_class);
	g_hash_table_replace(class_bindings, widget_class, binding);
}

static void class_binding_add(GtkWidgetClass *widget_class, DtkClassBinding *binding)
{
	if (!class_bindings)
		class_bindings = g_hash_table_new(g_direct_hash, g_direct_equal);
	binding->next = g_hash_table_lookup(class_bindings, widget_class);
	g_hash_table_replace(class_bindings, widget_class, binding);
}

void gtk_widget_class_add_binding(GtkWidgetClass *widget_class, guint keyval,
				  GdkModifierType mods, GtkShortcutFunc callback,
				  const char *format_string, ...)
{
	g_return_if_fail(widget_class != NULL);
	DtkClassBinding *binding = g_new0(DtkClassBinding, 1);
	binding->keyval = keyval;
	binding->modifiers = binding_modifier_mask(mods);
	binding->kind = 1;
	binding->callback = callback;
	if (format_string) {
		va_list args;
		va_start(args, format_string);
		binding->args = g_variant_ref_sink(g_variant_new_va(format_string, NULL, &args));
		va_end(args);
	}
	class_binding_add(widget_class, binding);
}

void gtk_widget_class_add_binding_signal(GtkWidgetClass *widget_class, guint keyval,
					 GdkModifierType mods, const char *signal,
					 const char *format_string, ...)
{
	g_return_if_fail(widget_class != NULL);
	g_return_if_fail(signal != NULL);
	DtkClassBinding *binding = g_new0(DtkClassBinding, 1);
	binding->keyval = keyval;
	binding->modifiers = binding_modifier_mask(mods);
	binding->kind = 2;
	binding->signal_name = g_strdup(signal);
	if (format_string) {
		va_list args;
		va_start(args, format_string);
		binding->args = g_variant_ref_sink(g_variant_new_va(format_string, NULL, &args));
		va_end(args);
	}
	class_binding_add(widget_class, binding);
}

gboolean dtk_widget_class_activate_binding(GtkWidget *widget, guint keyval,
					   GdkModifierType modifiers)
{
	if (!widget || !keyval)
		return FALSE;
	if (dtk_class_shortcut_activate(widget, keyval, modifiers))
		return TRUE;
	if (!class_bindings)
		return FALSE;
	modifiers = binding_modifier_mask(modifiers);
	for (GType t = G_OBJECT_TYPE(widget); t; t = g_type_parent(t)) {
		GtkWidgetClass *c = g_type_class_peek(t);
		if (!c)
			continue;
		for (DtkClassBinding *b = g_hash_table_lookup(class_bindings, c); b; b = b->next) {
			if (b->keyval != keyval || b->modifiers != modifiers)
				continue;
			if (b->kind == 1)
				return b->callback ? b->callback(widget, b->args, b->user_data) : FALSE;
			if (b->kind == 2) {
				guint sig = g_signal_lookup(b->signal_name, G_OBJECT_TYPE(widget));
				if (!sig)
					return FALSE;
				GVariant *args = b->args;
				if (args && g_variant_is_of_type(args, G_VARIANT_TYPE_TUPLE) &&
				    g_variant_n_children(args) == 1) {
					GVariant *child = g_variant_get_child_value(args, 0);
					if (g_variant_is_of_type(child, G_VARIANT_TYPE_INT32))
						g_signal_emit(widget, sig, 0, g_variant_get_int32(child));
					else
						g_signal_emit(widget, sig, 0);
					g_variant_unref(child);
				} else {
					g_signal_emit(widget, sig, 0);
				}
				return TRUE;
			}
			return dtk_widget_activate_action_internal(widget, b->action_name, b->args);
		}
	}
	return FALSE;
}

static void class_action_add(GtkWidgetClass *widget_class, DtkWidgetAction *action)
{
	if (!class_actions)
		class_actions = g_hash_table_new(g_direct_hash, g_direct_equal);
	DtkWidgetAction *head = g_hash_table_lookup(class_actions, widget_class);
	action->next = head;
	g_hash_table_replace(class_actions, widget_class, action);
}

void gtk_widget_class_install_action(GtkWidgetClass *widget_class, const char *action_name,
				     const char *parameter_type,
				     GtkWidgetActionActivateFunc activate)
{
	g_return_if_fail(widget_class != NULL);
	g_return_if_fail(action_name != NULL);
	DtkWidgetAction *action = g_new0(DtkWidgetAction, 1);
	action->owner = G_TYPE_FROM_CLASS(widget_class);
	action->name = g_strdup(action_name);
	if (parameter_type)
		action->parameter_type = g_variant_type_new(parameter_type);
	action->activate = activate;
	class_action_add(widget_class, action);
}

static const GVariantType *property_action_state_type(GParamSpec *pspec)
{
	if (!pspec)
		return NULL;
	GType t = pspec->value_type;
	if ((g_type_fundamental(t) == G_TYPE_ENUM))
		return G_VARIANT_TYPE_STRING;
	switch (t) {
	case G_TYPE_BOOLEAN: return G_VARIANT_TYPE_BOOLEAN;
	case G_TYPE_INT: return G_VARIANT_TYPE_INT32;
	case G_TYPE_UINT: return G_VARIANT_TYPE_UINT32;
	case G_TYPE_FLOAT:
	case G_TYPE_DOUBLE: return G_VARIANT_TYPE_DOUBLE;
	case G_TYPE_STRING: return G_VARIANT_TYPE_STRING;
	default: return NULL;
	}
}

void gtk_widget_class_install_property_action(GtkWidgetClass *widget_class, const char *action_name,
					      const char *property_name)
{
	g_return_if_fail(widget_class != NULL);
	g_return_if_fail(action_name != NULL);
	g_return_if_fail(property_name != NULL);
	GParamSpec *pspec = g_object_class_find_property(G_OBJECT_CLASS(widget_class),
							 property_name);
	if (!pspec) {
		g_critical("gtk_widget_class_install_property_action: no property '%s:%s'",
			   g_type_name(G_TYPE_FROM_CLASS(widget_class)), property_name);
		return;
	}
	if (!(pspec->flags & G_PARAM_READABLE) || !(pspec->flags & G_PARAM_WRITABLE) ||
	    (pspec->flags & G_PARAM_CONSTRUCT_ONLY)) {
		g_critical("gtk_widget_class_install_property_action: property '%s:%s' must be "
			   "readable and writable",
			   g_type_name(G_TYPE_FROM_CLASS(widget_class)), property_name);
		return;
	}
	const GVariantType *state_type = property_action_state_type(pspec);
	if (!state_type) {
		g_critical("gtk_widget_class_install_property_action: unsupported property type "
			   "for '%s:%s'",
			   g_type_name(G_TYPE_FROM_CLASS(widget_class)), property_name);
		return;
	}
	DtkWidgetAction *action = g_new0(DtkWidgetAction, 1);
	action->owner = G_TYPE_FROM_CLASS(widget_class);
	action->name = g_strdup(action_name);
	action->pspec = pspec;
	action->state_type = state_type;
	action->parameter_type = pspec->value_type == G_TYPE_BOOLEAN ? NULL : state_type;
	action->property_name = g_strdup(property_name);
	class_action_add(widget_class, action);
}

gboolean gtk_widget_class_query_action(GtkWidgetClass *widget_class, guint index_, GType *owner,
				       const char **action_name,
				       const GVariantType **parameter_type,
				       const char **property_name)
{
	g_return_val_if_fail(widget_class != NULL, FALSE);
	if (!class_actions)
		return FALSE;
	guint remaining = index_;
	for (GType t = G_TYPE_FROM_CLASS(widget_class); t; t = g_type_parent(t)) {
		GtkWidgetClass *c = g_type_class_peek(t);
		if (!c)
			continue;
		for (DtkWidgetAction *a = g_hash_table_lookup(class_actions, c); a; a = a->next) {
			if (remaining == 0) {
				if (owner)
					*owner = a->owner;
				if (action_name)
					*action_name = a->name;
				if (parameter_type)
					*parameter_type = a->parameter_type;
				if (property_name)
					*property_name = a->property_name;
				return TRUE;
			}
			remaining--;
		}
	}
	return FALSE;
}

/* ------------------------------------------------------------------ */
/* Property action state and activation                                */
/* ------------------------------------------------------------------ */

static GVariant *prop_action_get_state(GtkWidget *widget, DtkWidgetAction *action)
{
	if (!action->pspec)
		return NULL;
	GValue value = G_VALUE_INIT;
	g_value_init(&value, action->pspec->value_type);
	g_object_get_property(G_OBJECT(widget), action->pspec->name, &value);
	GVariant *result = NULL;
	GType t = action->pspec->value_type;
	if (t == G_TYPE_BOOLEAN)
		result = g_variant_new_boolean(g_value_get_boolean(&value));
	else if ((g_type_fundamental(t) == G_TYPE_ENUM)) {
		const char *nick = NULL;
		GEnumValue *ev = g_enum_get_value(g_type_class_ref(t), g_value_get_int(&value));
		if (ev)
			nick = ev->value_nick;
		result = g_variant_new_string(nick ? nick : "");
	} else if (t == G_TYPE_INT)
		result = g_variant_new_int32(g_value_get_int(&value));
	else if (t == G_TYPE_UINT)
		result = g_variant_new_uint32(g_value_get_uint(&value));
	else if (t == G_TYPE_FLOAT)
		result = g_variant_new_double(g_value_get_float(&value));
	else if (t == G_TYPE_DOUBLE)
		result = g_variant_new_double(g_value_get_double(&value));
	else if (t == G_TYPE_STRING)
		result = g_variant_new_string(g_value_get_string(&value));
	g_value_unset(&value);
	return result ? g_variant_ref_sink(result) : NULL;
}

static void prop_action_activate(GtkWidget *widget, DtkWidgetAction *action, GVariant *parameter)
{
	GParamSpec *pspec = action->pspec;
	GType t = pspec->value_type;
	if (t == G_TYPE_BOOLEAN) {
		if (parameter)
			return;
		gboolean current = FALSE;
		g_object_get(widget, pspec->name, &current, NULL);
		g_object_set(widget, pspec->name, !current, NULL);
		return;
	}
	if (!parameter)
		return;
	GValue value = G_VALUE_INIT;
	g_value_init(&value, t);
	if ((g_type_fundamental(t) == G_TYPE_ENUM)) {
		if (!g_variant_is_of_type(parameter, G_VARIANT_TYPE_STRING)) {
			g_value_unset(&value);
			return;
		}
		GEnumValue *ev = g_enum_get_value_by_nick(g_type_class_ref(t),
							  g_variant_get_string(parameter, NULL));
		if (!ev) {
			g_value_unset(&value);
			return;
		}
		g_value_set_enum(&value, ev->value);
	} else if (t == G_TYPE_INT) {
		if (!g_variant_is_of_type(parameter, G_VARIANT_TYPE_INT32)) {
			g_value_unset(&value);
			return;
		}
		g_value_set_int(&value, g_variant_get_int32(parameter));
	} else if (t == G_TYPE_UINT) {
		if (!g_variant_is_of_type(parameter, G_VARIANT_TYPE_UINT32)) {
			g_value_unset(&value);
			return;
		}
		g_value_set_uint(&value, g_variant_get_uint32(parameter));
	} else if (t == G_TYPE_DOUBLE || t == G_TYPE_FLOAT) {
		if (!g_variant_is_of_type(parameter, G_VARIANT_TYPE_DOUBLE)) {
			g_value_unset(&value);
			return;
		}
		if (t == G_TYPE_FLOAT)
			g_value_set_float(&value, (float)g_variant_get_double(parameter));
		else
			g_value_set_double(&value, g_variant_get_double(parameter));
	} else if (t == G_TYPE_STRING) {
		if (!g_variant_is_of_type(parameter, G_VARIANT_TYPE_STRING)) {
			g_value_unset(&value);
			return;
		}
		g_value_set_string(&value, g_variant_get_string(parameter, NULL));
	}
	g_object_set_property(G_OBJECT(widget), pspec->name, &value);
	g_value_unset(&value);
}

/* ------------------------------------------------------------------ */
/* Action resolution across widget ancestors                           */
/* ------------------------------------------------------------------ */

typedef struct {
	int kind;
	GtkWidget *class_widget;
	DtkWidgetAction *class_action;
	GActionGroup *group;
	const char *unprefixed;
	char *prefix_alloc; /* unused placeholder */
} DtkResolvedAction;

static gboolean resolve_action(GtkWidget *widget, const char *name, DtkResolvedAction *out)
{
	memset(out, 0, sizeof(*out));
	if (!widget || !name)
		return FALSE;
	for (GtkWidget *w = widget; w; w = dtk_widget_get_priv(w)->parent) {
		GtkWidgetClass *owner = NULL;
		DtkWidgetAction *ca = class_action_find(GTK_WIDGET_GET_CLASS(w), name, &owner);
		if (ca) {
			out->kind = 1;
			out->class_widget = w;
			out->class_action = ca;
			return TRUE;
		}
		GtkWidgetPrivate *priv = dtk_widget_get_priv(w);
		const char *dot = strchr(name, '.');
		if (dot && priv->action_groups) {
			char *prefix = g_strndup(name, (gsize)(dot - name));
			GActionGroup *group = g_hash_table_lookup(priv->action_groups, prefix);
			g_free(prefix);
			const char *rest = dot + 1;
			if (group && *rest && g_action_group_has_action(group, rest)) {
				out->kind = 2;
				out->group = group;
				out->unprefixed = rest;
				return TRUE;
			}
		}
		if (dot && GTK_IS_WINDOW(w) && strncmp(name, "app.", 4) == 0) {
			GtkApplication *app = gtk_window_get_application(GTK_WINDOW(w));
			if (app) {
				GActionGroup *group = G_ACTION_GROUP(app);
				if (g_action_group_has_action(group, name + 4)) {
					out->kind = 2;
					out->group = group;
					out->unprefixed = name + 4;
					return TRUE;
				}
			}
		}
	}
	return FALSE;
}

gboolean dtk_widget_query_action(GtkWidget *widget, const char *name, gboolean *enabled,
				 const GVariantType **parameter_type,
				 const GVariantType **state_type, GVariant **state)
{
	if (enabled)
		*enabled = FALSE;
	if (parameter_type)
		*parameter_type = NULL;
	if (state_type)
		*state_type = NULL;
	if (state)
		*state = NULL;
	g_return_val_if_fail(GTK_IS_WIDGET(widget), FALSE);
	DtkResolvedAction res;
	if (!resolve_action(widget, name, &res))
		return FALSE;
	if (res.kind == 1) {
		DtkWidgetAction *a = res.class_action;
		if (enabled)
			*enabled = !dtk_widget_has_disabled_action(res.class_widget, name);
		if (parameter_type)
			*parameter_type = a->parameter_type;
		if (state_type)
			*state_type = a->state_type;
		if (state && a->pspec)
			*state = prop_action_get_state(res.class_widget, a);
		return TRUE;
	}
	const GVariantType *st = NULL;
	GVariant *stv = NULL;
	gboolean ok = g_action_group_query_action(res.group, res.unprefixed, enabled,
						  parameter_type, &st, NULL, &stv);
	if (state_type)
		*state_type = st;
	if (state)
		*state = stv;
	else if (stv)
		g_variant_unref(stv);
	return ok;
}

gboolean dtk_widget_activate_action_internal(GtkWidget *widget, const char *name,
					     GVariant *parameter)
{
	g_return_val_if_fail(GTK_IS_WIDGET(widget), FALSE);
	g_return_val_if_fail(name != NULL, FALSE);
	DtkResolvedAction res;
	if (!resolve_action(widget, name, &res))
		return FALSE;
	if (res.kind == 1) {
		if (dtk_widget_has_disabled_action(res.class_widget, name))
			return TRUE;
		DtkWidgetAction *a = res.class_action;
		if (a->pspec)
			prop_action_activate(res.class_widget, a, parameter);
		else if (a->activate)
			a->activate(res.class_widget, a->name, parameter);
		return TRUE;
	}
	g_action_group_activate_action(res.group, res.unprefixed, parameter);
	return TRUE;
}

/* ------------------------------------------------------------------ */
/* DtkActionHelper                                                     */
/* ------------------------------------------------------------------ */

struct DtkActionHelper {
	GtkWidget *widget; /* borrowed */
	char *action_name;
	GVariant *target;
	gboolean enabled;
	gboolean active;
	gboolean can_activate;
	gboolean present;
	int role; /* GtkButtonRole numeric; 0 normal, 1 check, 2 radio */
	gboolean reporting;
	gboolean refreshing;
	/* Watched group for state/enabled changes. */
	GActionGroup *watch_group; /* owned */
	char *watch_action;
	gulong handler_ids[4];
};

enum { WATCH_ADDED, WATCH_REMOVED, WATCH_ENABLED, WATCH_STATE, N_WATCH };

static void helper_disconnect_watch(DtkActionHelper *helper)
{
	if (helper->watch_group) {
		for (guint i = 0; i < N_WATCH; i++) {
			if (helper->handler_ids[i]) {
				g_signal_handler_disconnect(helper->watch_group,
							    helper->handler_ids[i]);
				helper->handler_ids[i] = 0;
			}
		}
		g_clear_object(&helper->watch_group);
	}
	g_free(helper->watch_action);
	helper->watch_action = NULL;
}

static void helper_on_group_removed(GActionGroup *group, const char *name, gpointer data)
{
	(void)group;
	DtkActionHelper *helper = data;
	if (!helper->watch_action || g_strcmp0(name, helper->watch_action) == 0)
		dtk_action_helper_refresh(helper);
}

static void helper_on_group_enabled(GActionGroup *group, const char *name, gboolean enabled,
				    gpointer data)
{
	(void)group;
	(void)enabled;
	DtkActionHelper *helper = data;
	if (!helper->watch_action || g_strcmp0(name, helper->watch_action) == 0)
		dtk_action_helper_refresh(helper);
}

static void helper_on_group_state(GActionGroup *group, const char *name, GVariant *state,
				  gpointer data)
{
	(void)group;
	(void)state;
	DtkActionHelper *helper = data;
	if (!helper->watch_action || g_strcmp0(name, helper->watch_action) == 0)
		dtk_action_helper_refresh(helper);
}

static void helper_watch_group(DtkActionHelper *helper, GActionGroup *group,
			       const char *unprefixed)
{
	helper_disconnect_watch(helper);
	if (!group || !unprefixed)
		return;
	GObject *watch_obj = G_OBJECT(group);
	GObject *inner = NULL;
	GParamSpec *ag_pspec = G_IS_APPLICATION(group) ?
		g_object_class_find_property(G_OBJECT_GET_CLASS(group), "action-group") : NULL;
	if (ag_pspec && (ag_pspec->flags & G_PARAM_READABLE)) {
		/* DTK's GApplication forwards action signals through its
		 * internal simple action group; connect there when present. */
		g_object_get(group, "action-group", &inner, NULL);
		if (inner && G_IS_ACTION_GROUP(inner))
			watch_obj = inner;
		else
			g_clear_object(&inner);
		g_object_ref(watch_obj);
	} else {
		g_object_ref(watch_obj);
	}
	helper->watch_group = G_ACTION_GROUP(watch_obj);
	helper->watch_action = g_strdup(unprefixed);
	GType type = G_OBJECT_TYPE(watch_obj);
	if (g_signal_lookup("action-added", type))
		helper->handler_ids[WATCH_ADDED] =
			g_signal_connect(watch_obj, "action-added",
					 G_CALLBACK(helper_on_group_removed), helper);
	if (g_signal_lookup("action-removed", type))
		helper->handler_ids[WATCH_REMOVED] =
			g_signal_connect(watch_obj, "action-removed",
					 G_CALLBACK(helper_on_group_removed), helper);
	if (g_signal_lookup("action-enabled-changed", type))
		helper->handler_ids[WATCH_ENABLED] =
			g_signal_connect(watch_obj, "action-enabled-changed",
					 G_CALLBACK(helper_on_group_enabled), helper);
	if (g_signal_lookup("action-state-changed", type))
		helper->handler_ids[WATCH_STATE] =
			g_signal_connect(watch_obj, "action-state-changed",
					 G_CALLBACK(helper_on_group_state), helper);
}

static void helper_report(DtkActionHelper *helper, gboolean old_enabled, gboolean old_active,
			  int old_role)
{
	if (helper->reporting)
		return;
	helper->reporting = TRUE;
	GtkWidget *widget = helper->widget;
	if (helper->action_name) {
		if (helper->enabled != old_enabled)
			gtk_widget_set_sensitive(widget, helper->enabled);
		if (helper->active != old_active || helper->role != old_role) {
			GParamSpec *pspec = g_object_class_find_property(G_OBJECT_GET_CLASS(widget),
									 "active");
			if (pspec && pspec->value_type == G_TYPE_BOOLEAN)
				g_object_set(widget, "active", helper->active, NULL);
			pspec = g_object_class_find_property(G_OBJECT_GET_CLASS(widget), "role");
			if (pspec && (pspec->value_type == G_TYPE_INT ||
				      g_type_fundamental(pspec->value_type) == G_TYPE_ENUM))
				g_object_set(widget, "role", helper->role, NULL);
		}
	}
	gtk_widget_queue_draw(widget);
	helper->reporting = FALSE;
	dtk_model_button_refresh_hidden_when(widget);
}

void dtk_action_helper_refresh(DtkActionHelper *helper)
{
	if (!helper || helper->refreshing)
		return;
	helper->refreshing = TRUE;
	gboolean old_enabled = helper->enabled;
	gboolean old_active = helper->active;
	int old_role = helper->role;
	gboolean old_present = helper->present;

	if (!helper->action_name) {
		helper_disconnect_watch(helper);
		helper->active = FALSE;
		helper->can_activate = FALSE;
		helper->present = FALSE;
		helper->role = 0;
		helper->refreshing = FALSE;
		/* Removing a previously bound action leaves the widget
		 * insensitive like GtkActionHelper::action_removed. */
		if (old_present && old_enabled) {
			helper->enabled = FALSE;
			gtk_widget_set_sensitive(helper->widget, FALSE);
		}
		if (old_active || old_role) {
			GParamSpec *aps = g_object_class_find_property(
				G_OBJECT_GET_CLASS(helper->widget), "active");
			if (aps && aps->value_type == G_TYPE_BOOLEAN)
				g_object_set(helper->widget, "active", FALSE, NULL);
		}
		return;
	}
	DtkResolvedAction res;
	const GVariantType *param_type = NULL;
	GVariant *state = NULL;
	gboolean present = FALSE;
	gboolean action_enabled = FALSE;
	if (resolve_action(helper->widget, helper->action_name, &res)) {
		present = TRUE;
		if (res.kind == 1) {
			DtkWidgetAction *a = res.class_action;
			action_enabled =
				!dtk_widget_has_disabled_action(res.class_widget,
								helper->action_name);
			param_type = a->parameter_type;
			state = prop_action_get_state(res.class_widget, a);
			helper_disconnect_watch(helper);
		} else {
			GVariant *state_hint = NULL;
			const GVariantType *state_type = NULL;
			if (g_action_group_query_action(res.group, res.unprefixed, &action_enabled,
							&param_type, &state_type, &state_hint,
							&state)) {
				if (state_hint)
					g_variant_unref(state_hint);
			} else {
				present = FALSE;
			}
			if (present)
				helper_watch_group(helper, res.group, res.unprefixed);
		}
	} else {
		helper_disconnect_watch(helper);
	}
	helper->refreshing = FALSE;
	helper->present = present;
	helper->can_activate = present &&
		((helper->target == NULL && param_type == NULL) ||
		 (helper->target != NULL && param_type != NULL &&
		  g_variant_is_of_type(helper->target, param_type)));
	helper->enabled = present && action_enabled && helper->can_activate;
	if (helper->target != NULL && state != NULL) {
		helper->active = g_variant_equal(state, helper->target);
		helper->role = 2; /* radio */
	} else if (state != NULL && g_variant_is_of_type(state, G_VARIANT_TYPE_BOOLEAN)) {
		helper->active = g_variant_get_boolean(state);
		helper->role = 1; /* check */
	} else {
		helper->active = FALSE;
		helper->role = 0; /* normal */
	}
	if (state)
		g_variant_unref(state);
	helper_report(helper, old_enabled, old_active, old_role);
	(void)old_present;
}

DtkActionHelper *dtk_action_helper_new(GtkWidget *widget)
{
	g_return_val_if_fail(GTK_IS_WIDGET(widget), NULL);
	DtkActionHelper *helper = g_new0(DtkActionHelper, 1);
	helper->widget = widget;
	helper->enabled = gtk_widget_get_sensitive(widget);
	GtkWidgetPrivate *priv = dtk_widget_get_priv(widget);
	priv->action_helpers = g_slist_append(priv->action_helpers, helper);
	return helper;
}

void dtk_action_helper_free(DtkActionHelper *helper)
{
	if (!helper)
		return;
	GtkWidget *widget = helper->widget;
	if (widget && GTK_IS_WIDGET(widget)) {
		GtkWidgetPrivate *priv = dtk_widget_get_priv(widget);
		priv->action_helpers = g_slist_remove(priv->action_helpers, helper);
	}
	helper_disconnect_watch(helper);
	g_free(helper->action_name);
	if (helper->target)
		g_variant_unref(helper->target);
	g_free(helper);
}

void dtk_action_helper_set_action_name(DtkActionHelper *helper, const char *action_name)
{
	g_return_if_fail(helper != NULL);
	if (g_strcmp0(helper->action_name, action_name) == 0)
		return;
	g_free(helper->action_name);
	helper->action_name = g_strdup(action_name);
	dtk_action_helper_refresh(helper);
	if (helper->widget &&
	    g_object_class_find_property(G_OBJECT_GET_CLASS(helper->widget), "action-name"))
		g_object_notify(G_OBJECT(helper->widget), "action-name");
}

const char *dtk_action_helper_get_action_name(DtkActionHelper *helper)
{
	return helper ? helper->action_name : NULL;
}

void dtk_action_helper_set_target_value(DtkActionHelper *helper, GVariant *target_value)
{
	g_return_if_fail(helper != NULL);
	if (target_value == helper->target)
		return;
	if (target_value && helper->target && g_variant_equal(target_value, helper->target)) {
		g_variant_unref(g_variant_ref_sink(target_value));
		return;
	}
	if (helper->target)
		g_variant_unref(helper->target);
	helper->target = target_value ? g_variant_ref_sink(target_value) : NULL;
	dtk_action_helper_refresh(helper);
	if (helper->widget &&
	    g_object_class_find_property(G_OBJECT_GET_CLASS(helper->widget), "action-target"))
		g_object_notify(G_OBJECT(helper->widget), "action-target");
}

GVariant *dtk_action_helper_get_target_value(DtkActionHelper *helper)
{
	return helper ? helper->target : NULL;
}

gboolean dtk_action_helper_activate(DtkActionHelper *helper)
{
	g_return_val_if_fail(helper != NULL, FALSE);
	if (!helper || !helper->action_name || !helper->can_activate || helper->reporting)
		return FALSE;
	gboolean ok = dtk_widget_activate_action_internal(helper->widget, helper->action_name,
							  helper->target);
	if (ok)
		dtk_action_helper_refresh(helper);
	return ok;
}

gboolean dtk_action_helper_get_enabled(DtkActionHelper *helper)
{
	return helper ? helper->enabled : FALSE;
}

gboolean dtk_action_helper_get_active(DtkActionHelper *helper)
{
	return helper ? helper->active : FALSE;
}

gboolean dtk_action_helper_get_present(DtkActionHelper *helper)
{
	return helper ? helper->present : FALSE;
}

int dtk_action_helper_get_role(DtkActionHelper *helper)
{
	return helper ? helper->role : 0;
}

static void context_changed_rec(GtkWidget *widget)
{
	GtkWidgetPrivate *priv = dtk_widget_get_priv(widget);
	for (GSList *l = priv->action_helpers; l; l = l->next)
		dtk_action_helper_refresh(l->data);
	for (GList *l = priv->children; l; l = l->next)
		context_changed_rec(l->data);
	for (GList *l = priv->overlays; l; l = l->next)
		context_changed_rec(l->data);
	dtk_model_button_refresh_hidden_when(widget);
}

void dtk_action_helper_action_context_changed(GtkWidget *widget)
{
	if (!widget || !GTK_IS_WIDGET(widget))
		return;
	context_changed_rec(widget);
}

void dtk_widget_action_context_changed(GtkWidget *widget)
{
	dtk_action_helper_action_context_changed(widget);
}

/* --- Widget class activate signal --- */
static GHashTable *class_activate_signals;

void gtk_widget_class_set_activate_signal(GtkWidgetClass *widget_class, guint signal_id)
{
	g_return_if_fail(widget_class != NULL);
	if (!class_activate_signals)
		class_activate_signals = g_hash_table_new(g_direct_hash, g_direct_equal);
	g_hash_table_replace(class_activate_signals, widget_class, GUINT_TO_POINTER(signal_id));
}

void gtk_widget_class_set_activate_signal_from_name(GtkWidgetClass *widget_class,
						    const char *signal_name)
{
	g_return_if_fail(widget_class != NULL);
	guint id = signal_name ? g_signal_lookup(signal_name, G_TYPE_FROM_CLASS(widget_class)) : 0;
	gtk_widget_class_set_activate_signal(widget_class, id);
}

guint gtk_widget_class_get_activate_signal(GtkWidgetClass *widget_class)
{
	if (!class_activate_signals || !widget_class)
		return 0;
	gpointer val = g_hash_table_lookup(class_activate_signals, widget_class);
	if (val)
		return GPOINTER_TO_UINT(val);
	GType t = G_TYPE_FROM_CLASS(widget_class);
	for (t = g_type_parent(t); t; t = g_type_parent(t)) {
		GtkWidgetClass *c = g_type_class_peek(t);
		if (!c) continue;
		val = g_hash_table_lookup(class_activate_signals, c);
		if (val) return GPOINTER_TO_UINT(val);
	}
	return 0;
}

guint dtk_widget_class_get_activate_signal(GtkWidget *widget)
{
	if (!widget)
		return 0;
	for (GType t = G_OBJECT_TYPE(widget); t; t = g_type_parent(t)) {
		GtkWidgetClass *c = g_type_class_peek(t);
		if (!c) continue;
		guint id = gtk_widget_class_get_activate_signal(c);
		if (id) return id;
	}
	return 0;
}
