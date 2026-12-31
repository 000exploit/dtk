/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK GtkToggleButton — GtkButton subclass with an "active" state.
 *
 * Clicking toggles the active state (via the inherited ::clicked class
 * handler) and synchronizes GTK_STATE_FLAG_CHECKED; ::toggled is emitted on
 * every state change. Rendering and input keep using GtkButton's machinery,
 * so CSS classes/states apply through the inherited button node.
 */
#include "gtk-private.h"
#include "gtk-action-private.h"

typedef struct {
	gboolean active;
} GtkToggleButtonPrivate;

G_DEFINE_TYPE_WITH_PRIVATE(GtkToggleButton, gtk_toggle_button, GTK_TYPE_BUTTON)

typedef enum {
	PROP_TOGGLE_0 = 600,
	PROP_TOGGLE_ACTIVE,
	N_TOGGLE_PROPS
} ToggleProp;

enum {
	SIG_TOGGLED,
	N_TOGGLE_SIGNALS
};

static GParamSpec *toggle_props[N_TOGGLE_PROPS];
static guint toggle_signals[N_TOGGLE_SIGNALS];

static GtkToggleButtonPrivate *toggle_priv(GtkToggleButton *self)
{
	return g_type_instance_get_private((GTypeInstance *)self, GTK_TYPE_TOGGLE_BUTTON);
}

static void gtk_toggle_button_set_property(GObject *object, guint prop_id, const GValue *value,
					   GParamSpec *pspec)
{
	GtkToggleButton *button = GTK_TOGGLE_BUTTON(object);
	switch (prop_id) {
	case PROP_TOGGLE_ACTIVE:
		gtk_toggle_button_set_active(button, g_value_get_boolean(value));
		break;
	default:
		G_OBJECT_CLASS(gtk_toggle_button_parent_class)->set_property(object, prop_id, value,
									     pspec);
		break;
	}
}

static void gtk_toggle_button_get_property(GObject *object, guint prop_id, GValue *value,
					   GParamSpec *pspec)
{
	GtkToggleButton *button = GTK_TOGGLE_BUTTON(object);
	switch (prop_id) {
	case PROP_TOGGLE_ACTIVE:
		g_value_set_boolean(value, gtk_toggle_button_get_active(button));
		break;
	default:
		G_OBJECT_CLASS(gtk_toggle_button_parent_class)->get_property(object, prop_id, value,
									     pspec);
		break;
	}
}

static void gtk_toggle_button_clicked_class(GtkButton *button)
{
	GtkButtonPrivate *bpriv = dtk_button_get_priv(button);
	if (bpriv->action_helper) {
		dtk_action_helper_activate(bpriv->action_helper);
		return;
	}
	GtkToggleButton *toggle = GTK_TOGGLE_BUTTON(button);
	gtk_toggle_button_set_active(toggle, !gtk_toggle_button_get_active(toggle));
}

static void gtk_toggle_button_class_init(GtkToggleButtonClass *klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS(klass);
	GtkButtonClass *button_class = GTK_BUTTON_CLASS(klass);
	object_class->set_property = gtk_toggle_button_set_property;
	object_class->get_property = gtk_toggle_button_get_property;
	/* Inherit GtkButton rendering/input; hook the ::clicked default class
	 * handler so pointer clicks, gtk_button_clicked() and keyboard
	 * activation all toggle the state. */
	button_class->clicked = gtk_toggle_button_clicked_class;

	toggle_props[PROP_TOGGLE_ACTIVE] =
		g_param_spec_boolean("active", "Active", "Whether the toggle button is active",
				     FALSE, G_PARAM_READWRITE);
	g_object_class_install_properties(object_class, N_TOGGLE_PROPS, toggle_props);

	toggle_signals[SIG_TOGGLED] =
		g_signal_new("toggled", GTK_TYPE_TOGGLE_BUTTON,
			     G_SIGNAL_RUN_FIRST | G_SIGNAL_ACTION,
			     (guint)G_STRUCT_OFFSET(GtkToggleButtonClass, toggled), NULL, NULL,
			     NULL, G_TYPE_NONE, 0);
}

static void gtk_toggle_button_init(GtkToggleButton *self)
{
	toggle_priv(self)->active = FALSE;
}

GtkWidget *gtk_toggle_button_new(void)
{
	return g_object_new(GTK_TYPE_TOGGLE_BUTTON, NULL);
}

GtkWidget *gtk_toggle_button_new_with_label(const char *label)
{
	GtkWidget *widget = g_object_new(GTK_TYPE_TOGGLE_BUTTON, NULL);
	if (label)
		gtk_button_set_label(GTK_BUTTON(widget), label);
	return widget;
}

GtkWidget *gtk_toggle_button_new_with_mnemonic(const char *label)
{
	return gtk_toggle_button_new_with_label(label);
}

void gtk_toggle_button_set_active(GtkToggleButton *toggle_button, gboolean is_active)
{
	g_return_if_fail(GTK_IS_TOGGLE_BUTTON(toggle_button));
	GtkToggleButtonPrivate *priv = toggle_priv(toggle_button);
	gboolean active = is_active != FALSE;
	if (priv->active == active)
		return;
	priv->active = active;
	GtkWidget *widget = GTK_WIDGET(toggle_button);
	gtk_widget_set_state_flags(widget, GTK_STATE_FLAG_CHECKED, !active);
	g_object_notify_by_pspec(G_OBJECT(toggle_button), toggle_props[PROP_TOGGLE_ACTIVE]);
	g_signal_emit(toggle_button, toggle_signals[SIG_TOGGLED], 0);
	gtk_widget_queue_draw(widget);
}

gboolean gtk_toggle_button_get_active(GtkToggleButton *toggle_button)
{
	g_return_val_if_fail(GTK_IS_TOGGLE_BUTTON(toggle_button), FALSE);
	return toggle_priv(toggle_button)->active;
}

void gtk_toggle_button_toggled(GtkToggleButton *toggle_button)
{
	g_return_if_fail(GTK_IS_TOGGLE_BUTTON(toggle_button));
	g_signal_emit(toggle_button, toggle_signals[SIG_TOGGLED], 0);
}

void gtk_toggle_button_set_group(GtkToggleButton *toggle_button, GtkToggleButton *group)
{
	(void)group;
	g_return_if_fail(GTK_IS_TOGGLE_BUTTON(toggle_button));
}
