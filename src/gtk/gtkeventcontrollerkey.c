/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK GtkEventControllerKey. */
#include "gtkeventcontroller-private.h"
#include <gtk/gtkeventcontrollerkey.h>
#include "gtk-keyboard-private.h"

typedef struct {
	GtkIMContext *im_context; /* minimal pointer storage */
	GHashTable *pressed_keys;
	GdkModifierType state;
} GtkEventControllerKeyPrivate;

enum {
	SIG_KEY_PRESSED,
	SIG_KEY_RELEASED,
	SIG_MODIFIERS,
	N_SIGNALS
};

static guint key_signals[N_SIGNALS];

G_DEFINE_TYPE_WITH_PRIVATE(GtkEventControllerKey, gtk_event_controller_key,
			   GTK_TYPE_EVENT_CONTROLLER)

static GtkEventControllerKeyPrivate *key_priv(GtkEventControllerKey *self)
{
	return g_type_instance_get_private((GTypeInstance *)self, GTK_TYPE_EVENT_CONTROLLER_KEY);
}

static void gtk_event_controller_key_finalize(GObject *object)
{
	GtkEventControllerKeyPrivate *priv = key_priv(GTK_EVENT_CONTROLLER_KEY(object));
	g_clear_pointer(&priv->pressed_keys, g_hash_table_destroy);
	priv->im_context = NULL;
	G_OBJECT_CLASS(gtk_event_controller_key_parent_class)->finalize(object);
}

static void gtk_event_controller_key_reset(GtkEventController *controller)
{
	GtkEventControllerKeyPrivate *priv = key_priv(GTK_EVENT_CONTROLLER_KEY(controller));
	if (priv->pressed_keys)
		g_hash_table_remove_all(priv->pressed_keys);
	priv->state = 0;
	GTK_EVENT_CONTROLLER_CLASS(gtk_event_controller_key_parent_class)->reset(controller);
}

static gboolean gtk_event_controller_key_handle_event(GtkEventController *controller,
						      GdkEvent *event, double x, double y)
{
	(void)x;
	(void)y;
	GdkEventType type = gdk_event_get_event_type(event);
	if (type != GDK_KEY_PRESS && type != GDK_KEY_RELEASE)
		return FALSE;
	GtkEventControllerKey *key = GTK_EVENT_CONTROLLER_KEY(controller);
	GtkEventControllerKeyPrivate *priv = key_priv(key);
	GdkModifierType state = gdk_event_get_modifier_state(event);
	guint keycode = gdk_key_event_get_keycode(event);
	guint keyval = gdk_key_event_get_keyval(event);
	gboolean handled = FALSE;
	if (priv->state != state) {
		priv->state = state;
		gboolean unused = FALSE;
		g_signal_emit(key, key_signals[SIG_MODIFIERS], 0, (guint)state, &unused);
	}
	if (type == GDK_KEY_PRESS) {
		g_signal_emit(key, key_signals[SIG_KEY_PRESSED], 0, keyval, keycode,
			      (guint)state, &handled);
		if (handled)
			g_hash_table_add(priv->pressed_keys, GUINT_TO_POINTER(keyval));
	} else {
		g_signal_emit(key, key_signals[SIG_KEY_RELEASED], 0, keyval, keycode,
			      (guint)state);
		handled = g_hash_table_lookup(priv->pressed_keys, GUINT_TO_POINTER(keyval)) != NULL;
		g_hash_table_remove(priv->pressed_keys, GUINT_TO_POINTER(keyval));
	}
	return handled;
}

static void gtk_event_controller_key_class_init(GtkEventControllerKeyClass *klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS(klass);
	GtkEventControllerClass *controller_class = GTK_EVENT_CONTROLLER_CLASS(klass);
	object_class->finalize = gtk_event_controller_key_finalize;
	controller_class->handle_event = gtk_event_controller_key_handle_event;
	controller_class->reset = gtk_event_controller_key_reset;

	key_signals[SIG_KEY_PRESSED] =
		g_signal_new("key-pressed", GTK_TYPE_EVENT_CONTROLLER_KEY,
			     G_SIGNAL_RUN_LAST, 0, g_signal_accumulator_true_handled, NULL,
			     NULL, G_TYPE_BOOLEAN, 3, G_TYPE_UINT, G_TYPE_UINT,
			     G_TYPE_UINT);
	key_signals[SIG_KEY_RELEASED] =
		g_signal_new("key-released", GTK_TYPE_EVENT_CONTROLLER_KEY,
			     G_SIGNAL_RUN_LAST, 0, NULL, NULL, NULL, G_TYPE_NONE, 3,
			     G_TYPE_UINT, G_TYPE_UINT, G_TYPE_UINT);
	key_signals[SIG_MODIFIERS] =
		g_signal_new("modifiers", GTK_TYPE_EVENT_CONTROLLER_KEY, G_SIGNAL_RUN_LAST,
			     0, NULL, NULL, NULL, G_TYPE_BOOLEAN, 1, G_TYPE_UINT);
}

static void gtk_event_controller_key_init(GtkEventControllerKey *controller)
{
	GtkEventControllerKeyPrivate *priv = key_priv(controller);
	priv->pressed_keys = g_hash_table_new(g_direct_hash, g_direct_equal);
	priv->state = 0;
	priv->im_context = NULL;
}

GtkEventController *gtk_event_controller_key_new(void)
{
	return g_object_new(GTK_TYPE_EVENT_CONTROLLER_KEY, NULL);
}

void gtk_event_controller_key_set_im_context(GtkEventControllerKey *controller,
					     GtkIMContext *im_context)
{
	g_return_if_fail(GTK_IS_EVENT_CONTROLLER_KEY(controller));
	GtkEventControllerKeyPrivate *priv = key_priv(controller);
	priv->im_context = im_context;
}

GtkIMContext *gtk_event_controller_key_get_im_context(GtkEventControllerKey *controller)
{
	g_return_val_if_fail(GTK_IS_EVENT_CONTROLLER_KEY(controller), NULL);
	return key_priv(controller)->im_context;
}

gboolean gtk_event_controller_key_forward(GtkEventControllerKey *controller, GtkWidget *widget)
{
	g_return_val_if_fail(GTK_IS_EVENT_CONTROLLER_KEY(controller), FALSE);
	g_return_val_if_fail(GTK_IS_WIDGET(widget), FALSE);
	GdkEvent *event = gtk_event_controller_get_current_event(GTK_EVENT_CONTROLLER(controller));
	if (!event)
		return FALSE;
	if (dtk_widget_run_controllers_key(widget, event))
		return TRUE;
	return dtk_widget_handle_key(widget, event);
}

guint gtk_event_controller_key_get_group(GtkEventControllerKey *controller)
{
	g_return_val_if_fail(GTK_IS_EVENT_CONTROLLER_KEY(controller), 0);
	GdkEvent *event = gtk_event_controller_get_current_event(GTK_EVENT_CONTROLLER(controller));
	if (!event)
		return 0;
	return gdk_key_event_get_layout(event);
}
