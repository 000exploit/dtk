/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * Minimal GtkShortcut / GtkShortcutTrigger / GtkShortcutAction /
 * GtkShortcutController for Blueprint/GtkBuilder UI definitions. Trigger and
 * action objects preserve their textual form; controller activation is not
 * implemented.
 */
#include "gtk-private.h"
#include "gtk-action-private.h"
#include "gtk-keyboard-private.h"
#include <stdarg.h>

#include <gtk/gtkshortcut.h>
#include <gtk/gtkshortcutmanager.h>

/* ------------------------------------------------------------------ */
/* GtkShortcutTrigger                                                  */
/* ------------------------------------------------------------------ */

struct _GtkShortcutTrigger {
	GObject parent_instance;
	char *text;
	guint keyval;
	GdkModifierType mods;
	gboolean parsed;
	GtkShortcutTrigger *first;
	GtkShortcutTrigger *second;
};

GType gtk_shortcut_scope_get_type(void)
{
	static gsize id;
	if (g_once_init_enter_pointer((gpointer *)&id)) {
		static const GEnumValue values[] = {
			{ GTK_SHORTCUT_SCOPE_LOCAL, "GTK_SHORTCUT_SCOPE_LOCAL", "local" },
			{ GTK_SHORTCUT_SCOPE_MANAGED, "GTK_SHORTCUT_SCOPE_MANAGED", "managed" },
			{ GTK_SHORTCUT_SCOPE_GLOBAL, "GTK_SHORTCUT_SCOPE_GLOBAL", "global" },
			{ 0, NULL, NULL }
		};
		GType t = g_enum_register_static("GtkShortcutScope", values);
		g_once_init_leave_pointer((gpointer *)&id, (gpointer)t);
	}
	return (GType)id;
}

G_DEFINE_FINAL_TYPE(GtkShortcutTrigger, gtk_shortcut_trigger, G_TYPE_OBJECT)

static void gtk_shortcut_trigger_finalize(GObject *object)
{
	GtkShortcutTrigger *self = GTK_SHORTCUT_TRIGGER(object);
	g_free(self->text);
	self->text = NULL;
	g_clear_object(&self->first);
	g_clear_object(&self->second);
	G_OBJECT_CLASS(gtk_shortcut_trigger_parent_class)->finalize(object);
}

static void gtk_shortcut_trigger_class_init(GtkShortcutTriggerClass *klass)
{
	G_OBJECT_CLASS(klass)->finalize = gtk_shortcut_trigger_finalize;
}

static void gtk_shortcut_trigger_init(GtkShortcutTrigger *self)
{
	self->text = NULL;
	self->keyval = 0;
	self->mods = 0;
	self->parsed = FALSE;
}

GtkShortcutTrigger *gtk_shortcut_trigger_parse_string(const char *str)
{
	if (!str || !*str)
		return NULL;
	GtkShortcutTrigger *self = g_object_new(GTK_TYPE_SHORTCUT_TRIGGER, NULL);
	self->text = g_strdup(str);
	self->parsed = dtk_accel_parse(str, &self->keyval, &self->mods);
	return self;
}

GtkShortcutTrigger *gtk_keyval_trigger_new(guint keyval, GdkModifierType modifiers)
{
	GtkShortcutTrigger *self = g_object_new(GTK_TYPE_SHORTCUT_TRIGGER, NULL);
	self->keyval = keyval;
	self->mods = modifiers;
	self->parsed = TRUE;
	self->text = g_strdup_printf("%u %u", keyval, (guint)modifiers);
	return self;
}

GtkShortcutTrigger *gtk_alternative_trigger_new(GtkShortcutTrigger *first,
						GtkShortcutTrigger *second)
{
	GtkShortcutTrigger *self = g_object_new(GTK_TYPE_SHORTCUT_TRIGGER, NULL);
	self->first = first ? g_object_ref(first) : NULL;
	self->second = second ? g_object_ref(second) : NULL;
	if (first && first->parsed) {
		self->keyval = first->keyval;
		self->mods = first->mods;
		self->parsed = TRUE;
	}
	return self;
}

char *gtk_shortcut_trigger_to_string(GtkShortcutTrigger *self)
{
	g_return_val_if_fail(GTK_IS_SHORTCUT_TRIGGER(self), NULL);
	return g_strdup(self->text ? self->text : "");
}

char *gtk_shortcut_trigger_to_label(GtkShortcutTrigger *self, GdkDisplay *display)
{
	(void)display;
	return gtk_shortcut_trigger_to_string(self);
}

/* ------------------------------------------------------------------ */
/* GtkShortcutAction                                                   */
/* ------------------------------------------------------------------ */

struct _GtkShortcutAction {
	GObject parent_instance;
	char *name;
	GtkShortcutFunc callback;
	gpointer user_data;
	GDestroyNotify destroy;
};

G_DEFINE_FINAL_TYPE(GtkShortcutAction, gtk_shortcut_action, G_TYPE_OBJECT)

static void gtk_shortcut_action_finalize(GObject *object)
{
	GtkShortcutAction *self = GTK_SHORTCUT_ACTION(object);
	g_free(self->name);
	self->name = NULL;
	if (self->destroy) {
		self->destroy(self->user_data);
		self->destroy = NULL;
	}
	G_OBJECT_CLASS(gtk_shortcut_action_parent_class)->finalize(object);
}

static void gtk_shortcut_action_class_init(GtkShortcutActionClass *klass)
{
	G_OBJECT_CLASS(klass)->finalize = gtk_shortcut_action_finalize;
}

static void gtk_shortcut_action_init(GtkShortcutAction *self)
{
	self->name = NULL;
}

GtkShortcutAction *gtk_callback_action_new(GtkShortcutFunc callback, gpointer data,
					   GDestroyNotify destroy)
{
	GtkShortcutAction *self = g_object_new(GTK_TYPE_SHORTCUT_ACTION, NULL);
	self->callback = callback;
	self->user_data = data;
	self->destroy = destroy;
	self->name = g_strdup("callback");
	return self;
}

GtkShortcutAction *gtk_signal_action_new(const char *signal_name)
{
	GtkShortcutAction *self = g_object_new(GTK_TYPE_SHORTCUT_ACTION, NULL);
	self->name = g_strdup_printf("signal(%s)", signal_name ? signal_name : "");
	return self;
}

GtkShortcutAction *gtk_shortcut_action_parse_string(const char *str)
{
	if (!str || !*str)
		return NULL;
	GtkShortcutAction *self = g_object_new(GTK_TYPE_SHORTCUT_ACTION, NULL);
	self->name = g_strdup(str);
	return self;
}

char *gtk_shortcut_action_to_string(GtkShortcutAction *self)
{
	g_return_val_if_fail(GTK_IS_SHORTCUT_ACTION(self), NULL);
	return g_strdup(self->name ? self->name : "");
}

/* ------------------------------------------------------------------ */
/* GtkShortcut                                                         */
/* ------------------------------------------------------------------ */

struct _GtkShortcut {
	GObject parent_instance;
	GtkShortcutTrigger *trigger;
	GtkShortcutAction *action;
	GVariant *arguments;
};

G_DEFINE_FINAL_TYPE(GtkShortcut, gtk_shortcut, G_TYPE_OBJECT)

static void gtk_shortcut_dispose(GObject *object)
{
	GtkShortcut *self = GTK_SHORTCUT(object);
	g_clear_object(&self->trigger);
	g_clear_object(&self->action);
	g_clear_pointer(&self->arguments, g_variant_unref);
	G_OBJECT_CLASS(gtk_shortcut_parent_class)->dispose(object);
}

static void gtk_shortcut_get_property(GObject *object, guint prop_id, GValue *value,
				      GParamSpec *pspec)
{
	GtkShortcut *self = GTK_SHORTCUT(object);
	(void)pspec;
	switch (prop_id) {
	case 1: g_value_set_object(value, self->trigger); break;
	case 2: g_value_set_object(value, self->action); break;
	case 3: g_value_set_variant(value, self->arguments); break;
	default: G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec); break;
	}
}

static void gtk_shortcut_set_property(GObject *object, guint prop_id, const GValue *value,
				      GParamSpec *pspec)
{
	GtkShortcut *self = GTK_SHORTCUT(object);
	(void)pspec;
	switch (prop_id) {
	case 1: gtk_shortcut_set_trigger(self, g_value_get_object(value)); break;
	case 2: gtk_shortcut_set_action(self, g_value_get_object(value)); break;
	case 3: gtk_shortcut_set_arguments(self, g_value_get_variant(value)); break;
	default: G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec); break;
	}
}

static void gtk_shortcut_class_init(GtkShortcutClass *klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS(klass);
	object_class->dispose = gtk_shortcut_dispose;
	object_class->get_property = gtk_shortcut_get_property;
	object_class->set_property = gtk_shortcut_set_property;
	g_object_class_install_property(object_class, 1,
		g_param_spec_object("trigger", "Trigger", "Trigger",
				    GTK_TYPE_SHORTCUT_TRIGGER, G_PARAM_READWRITE));
	g_object_class_install_property(object_class, 2,
		g_param_spec_object("action", "Action", "Action",
				    GTK_TYPE_SHORTCUT_ACTION, G_PARAM_READWRITE));
	g_object_class_install_property(object_class, 3,
		g_param_spec_variant("arguments", "Arguments", "Arguments",
				     G_VARIANT_TYPE_ANY, NULL, G_PARAM_READWRITE));
}

static void gtk_shortcut_init(GtkShortcut *self)
{
	self->trigger = NULL;
	self->action = NULL;
	self->arguments = NULL;
}

GtkShortcut *gtk_shortcut_new(GtkShortcutTrigger *trigger, GtkShortcutAction *action)
{
	GtkShortcut *self = g_object_new(GTK_TYPE_SHORTCUT, NULL);
	if (trigger)
		self->trigger = g_object_ref(trigger);
	if (action)
		self->action = g_object_ref(action);
	return self;
}

GtkShortcut *gtk_shortcut_new_with_arguments(GtkShortcutTrigger *trigger,
					     GtkShortcutAction *action,
					     const char *format_string, ...)
{
	GtkShortcut *self = gtk_shortcut_new(trigger, action);
	if (format_string) {
		va_list ap;
		va_start(ap, format_string);
		GVariant *args = g_variant_new_va(format_string, NULL, &ap);
		va_end(ap);
		if (args)
			gtk_shortcut_set_arguments(self, args);
	}
	return self;
}

GtkShortcutTrigger *gtk_shortcut_get_trigger(GtkShortcut *self)
{
	g_return_val_if_fail(GTK_IS_SHORTCUT(self), NULL);
	return self->trigger;
}

void gtk_shortcut_set_trigger(GtkShortcut *self, GtkShortcutTrigger *trigger)
{
	g_return_if_fail(GTK_IS_SHORTCUT(self));
	if (self->trigger == trigger)
		return;
	if (self->trigger)
		g_object_unref(self->trigger);
	self->trigger = trigger ? g_object_ref(trigger) : NULL;
}

GtkShortcutAction *gtk_shortcut_get_action(GtkShortcut *self)
{
	g_return_val_if_fail(GTK_IS_SHORTCUT(self), NULL);
	return self->action;
}

void gtk_shortcut_set_action(GtkShortcut *self, GtkShortcutAction *action)
{
	g_return_if_fail(GTK_IS_SHORTCUT(self));
	if (self->action == action)
		return;
	if (self->action)
		g_object_unref(self->action);
	self->action = action ? g_object_ref(action) : NULL;
}

GVariant *gtk_shortcut_get_arguments(GtkShortcut *self)
{
	g_return_val_if_fail(GTK_IS_SHORTCUT(self), NULL);
	return self->arguments;
}

void gtk_shortcut_set_arguments(GtkShortcut *self, GVariant *args)
{
	g_return_if_fail(GTK_IS_SHORTCUT(self));
	if (self->arguments == args)
		return;
	if (self->arguments)
		g_variant_unref(self->arguments);
	self->arguments = args ? g_variant_ref(args) : NULL;
}

/* ------------------------------------------------------------------ */
/* GtkShortcutController                                               */
/* ------------------------------------------------------------------ */

struct _GtkShortcutController {
	GtkEventController parent_instance;
	GPtrArray *shortcuts;
	GtkShortcutScope scope;
};

G_DEFINE_FINAL_TYPE(GtkShortcutController, gtk_shortcut_controller,
		    GTK_TYPE_EVENT_CONTROLLER)

static void gtk_shortcut_controller_dispose(GObject *object)
{
	GtkShortcutController *self = GTK_SHORTCUT_CONTROLLER(object);
	if (self->shortcuts) {
		g_ptr_array_free(self->shortcuts, TRUE);
		self->shortcuts = NULL;
	}
	G_OBJECT_CLASS(gtk_shortcut_controller_parent_class)->dispose(object);
}

static void gtk_shortcut_controller_get_property(GObject *object, guint prop_id, GValue *value,
						 GParamSpec *pspec)
{
	GtkShortcutController *self = GTK_SHORTCUT_CONTROLLER(object);
	(void)pspec;
	if (prop_id == 1)
		g_value_set_enum(value, (int)self->scope);
	else
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
}

static void gtk_shortcut_controller_set_property(GObject *object, guint prop_id,
						 const GValue *value, GParamSpec *pspec)
{
	GtkShortcutController *self = GTK_SHORTCUT_CONTROLLER(object);
	(void)pspec;
	if (prop_id == 1)
		self->scope = (GtkShortcutScope)g_value_get_enum(value);
	else
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
}

static gboolean shortcut_action_activate(GtkShortcut *shortcut, GtkWidget *widget)
{
	GtkShortcutAction *action = shortcut->action;
	if (!action)
		return FALSE;
	if (action->callback)
		return action->callback(widget, shortcut->arguments, action->user_data);
	if (!action->name)
		return FALSE;
	const char *text = action->name;
	if (g_str_has_prefix(text, "action(") && text[strlen(text) - 1] == ')') {
		char *name = g_strndup(text + 7, strlen(text) - 8);
		char *trimmed = g_strstrip(name);
		gboolean ok = gtk_widget_activate_action_variant(widget, trimmed,
							 shortcut->arguments);
		g_free(name);
		return ok;
	}
	if (g_str_has_prefix(text, "signal(") && text[strlen(text) - 1] == ')') {
		char *name = g_strndup(text + 7, strlen(text) - 8);
		char *trimmed = g_strstrip(name);
		guint sig = g_signal_lookup(trimmed, G_OBJECT_TYPE(widget));
		gboolean ok = sig != 0;
		if (ok) {
			GVariant *args = shortcut->arguments;
			if (args && g_variant_is_container(args)) {
				gsize n = g_variant_n_children(args);
				if (n == 1 && g_variant_is_of_type(args, G_VARIANT_TYPE_TUPLE) &&
				    g_variant_n_children(args) == 1) {
					GVariant *child = g_variant_get_child_value(args, 0);
					if (g_variant_is_of_type(child, G_VARIANT_TYPE_INT32))
						g_signal_emit(widget, sig, 0, g_variant_get_int32(child));
					else if (g_variant_is_of_type(child, G_VARIANT_TYPE_UINT32))
						g_signal_emit(widget, sig, 0, g_variant_get_uint32(child));
					else if (g_variant_is_of_type(child, G_VARIANT_TYPE_BOOLEAN))
						g_signal_emit(widget, sig, 0, g_variant_get_boolean(child));
					else if (g_variant_is_of_type(child, G_VARIANT_TYPE_STRING))
						g_signal_emit(widget, sig, 0,
							      g_variant_get_string(child, NULL));
					else
						g_signal_emit(widget, sig, 0);
					g_variant_unref(child);
				} else {
					g_signal_emit(widget, sig, 0);
				}
			} else {
				g_signal_emit(widget, sig, 0);
			}
		}
		g_free(name);
		return ok;
	}
	if (strcmp(text, "mnemonic-activate") == 0)
		return gtk_widget_activate(widget);
	if (strcmp(text, "nothing") == 0)
		return TRUE;
	return FALSE;
}

static gboolean gtk_shortcut_controller_handle_event(GtkEventController *controller,
						     GdkEvent *event, double x, double y)
{
	(void)x;
	(void)y;
	if (!event || gdk_event_get_event_type(event) != GDK_KEY_PRESS)
		return FALSE;
	GtkShortcutController *self = GTK_SHORTCUT_CONTROLLER(controller);
	GtkWidget *widget = gtk_event_controller_get_widget(controller);
	if (!widget || !self->shortcuts)
		return FALSE;
	for (guint i = 0; i < self->shortcuts->len; i++) {
		GtkShortcut *shortcut = g_ptr_array_index(self->shortcuts, i);
		if (!shortcut || !shortcut->trigger)
			continue;
		GtkShortcutTrigger *tr = shortcut->trigger;
		gboolean matched = FALSE;
		if (tr->first) {
			GtkShortcutTrigger *cands[2] = { tr->first, tr->second };
			for (guint j = 0; j < 2 && !matched; j++) {
				if (cands[j] && cands[j]->parsed)
					matched = dtk_key_event_matches_accel(event,
						cands[j]->keyval, cands[j]->mods);
			}
		} else if (tr->parsed) {
			matched = dtk_key_event_matches_accel(event, tr->keyval, tr->mods);
		}
		if (!matched)
			continue;
		if (shortcut_action_activate(shortcut, widget))
			return TRUE;
	}
	return FALSE;
}

static void gtk_shortcut_controller_class_init(GtkShortcutControllerClass *klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS(klass);
	GtkEventControllerClass *ec = GTK_EVENT_CONTROLLER_CLASS(klass);
	object_class->dispose = gtk_shortcut_controller_dispose;
	object_class->get_property = gtk_shortcut_controller_get_property;
	object_class->set_property = gtk_shortcut_controller_set_property;
	ec->handle_event = gtk_shortcut_controller_handle_event;
	g_object_class_install_property(object_class, 1,
		g_param_spec_enum("scope", "Scope", "Scope", gtk_shortcut_scope_get_type(),
				  GTK_SHORTCUT_SCOPE_LOCAL, G_PARAM_READWRITE));
}

static void gtk_shortcut_controller_init(GtkShortcutController *self)
{
	self->shortcuts = g_ptr_array_new_with_free_func((GDestroyNotify)g_object_unref);
	self->scope = GTK_SHORTCUT_SCOPE_LOCAL;
}

GtkEventController *gtk_shortcut_controller_new(void)
{
	return g_object_new(GTK_TYPE_SHORTCUT_CONTROLLER, NULL);
}

void gtk_shortcut_controller_add_shortcut(GtkShortcutController *self, GtkShortcut *shortcut)
{
	g_return_if_fail(GTK_IS_SHORTCUT_CONTROLLER(self));
	g_return_if_fail(GTK_IS_SHORTCUT(shortcut));
	for (guint i = 0; i < self->shortcuts->len; i++) {
		if (g_ptr_array_index(self->shortcuts, i) == shortcut)
			return;
	}
	g_ptr_array_add(self->shortcuts, g_object_ref(shortcut));
}

void gtk_shortcut_controller_remove_shortcut(GtkShortcutController *self, GtkShortcut *shortcut)
{
	g_return_if_fail(GTK_IS_SHORTCUT_CONTROLLER(self));
	g_return_if_fail(GTK_IS_SHORTCUT(shortcut));
	for (guint i = 0; i < self->shortcuts->len; i++) {
		if (g_ptr_array_index(self->shortcuts, i) == shortcut) {
			g_ptr_array_remove_index(self->shortcuts, i);
			return;
		}
	}
}

GtkShortcutScope gtk_shortcut_controller_get_scope(GtkShortcutController *self)
{
	g_return_val_if_fail(GTK_IS_SHORTCUT_CONTROLLER(self), GTK_SHORTCUT_SCOPE_LOCAL);
	return self->scope;
}

void gtk_shortcut_controller_set_scope(GtkShortcutController *self, GtkShortcutScope scope)
{
	g_return_if_fail(GTK_IS_SHORTCUT_CONTROLLER(self));
	self->scope = scope;
}

/* --- Class shortcuts (gtk_widget_class_add_shortcut) --- */

typedef struct DtkClassShortcut {
	GtkShortcut *shortcut;
	struct DtkClassShortcut *next;
} DtkClassShortcut;

static GHashTable *class_shortcuts;

void gtk_widget_class_add_shortcut(GtkWidgetClass *widget_class, GtkShortcut *shortcut)
{
	g_return_if_fail(widget_class != NULL);
	g_return_if_fail(GTK_IS_SHORTCUT(shortcut));
	if (!class_shortcuts)
		class_shortcuts = g_hash_table_new(g_direct_hash, g_direct_equal);
	DtkClassShortcut *cs = g_new0(DtkClassShortcut, 1);
	cs->shortcut = g_object_ref(shortcut);
	cs->next = g_hash_table_lookup(class_shortcuts, widget_class);
	g_hash_table_replace(class_shortcuts, widget_class, cs);
}

gboolean dtk_class_shortcut_activate(GtkWidget *widget, guint keyval, GdkModifierType modifiers)
{
	if (!class_shortcuts || !widget)
		return FALSE;
	for (GType t = G_OBJECT_TYPE(widget); t; t = g_type_parent(t)) {
		GtkWidgetClass *c = g_type_class_peek(t);
		if (!c)
			continue;
		for (DtkClassShortcut *cs = g_hash_table_lookup(class_shortcuts, c); cs;
		     cs = cs->next) {
			GtkShortcut *sh = cs->shortcut;
			if (!sh || !sh->trigger)
				continue;
			GtkShortcutTrigger *tr = sh->trigger;
			gboolean matched = FALSE;
			if (tr->first) {
				GtkShortcutTrigger *cands[2] = { tr->first, tr->second };
				for (guint j = 0; j < 2 && !matched; j++)
					if (cands[j] && cands[j]->parsed &&
					    cands[j]->keyval == keyval &&
					    (cands[j]->mods & modifiers) == cands[j]->mods)
						matched = TRUE;
			} else if (tr->parsed && tr->keyval == keyval &&
				   (tr->mods & modifiers) == tr->mods) {
				matched = TRUE;
			}
			if (matched && shortcut_action_activate(sh, widget))
				return TRUE;
		}
	}
	return FALSE;
}

/* --- GtkShortcutManager interface --- */
G_DEFINE_INTERFACE(GtkShortcutManager, gtk_shortcut_manager, GTK_TYPE_WIDGET)
static void gtk_shortcut_manager_default_init(GtkShortcutManagerInterface *iface) { (void)iface; }
