/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK GtkButton — push button with rounded style, hover/pressed/disabled
 * states and "clicked"/"activate" signals.
 *
 * A button created with a label owns an internal GtkLabel child (marked
 * can-target=FALSE so hit testing picks the button itself). Releasing a
 * primary button / touch inside the button emits "activate" and "clicked".
 */
#include "gtk-private.h"
#include "gtk-action-private.h"
#include "gtk-keyboard-private.h"

#include <string.h>

static void gtk_button_actionable_iface_init(GtkActionableInterface *iface);
G_DEFINE_TYPE_WITH_CODE(GtkButton, gtk_button, GTK_TYPE_WIDGET,
			G_ADD_PRIVATE(GtkButton)
			G_IMPLEMENT_INTERFACE(GTK_TYPE_ACTIONABLE,
					      gtk_button_actionable_iface_init))

typedef enum {
	PROP_BUTTON_0 = 400,
	PROP_BUTTON_LABEL,
	PROP_BUTTON_HAS_FRAME,
	PROP_BUTTON_ACTION_NAME,
	PROP_BUTTON_ACTION_TARGET,
	PROP_BUTTON_ICON_NAME,
	PROP_BUTTON_CHILD,
	PROP_BUTTON_CAN_SHRINK
} ButtonProp;

typedef enum {
	SIG_CLICKED,
	SIG_ACTIVATE,
	N_SIGNALS
} ButtonSignal;

static GParamSpec *button_props[PROP_BUTTON_CAN_SHRINK + 1];
static guint button_signals[N_SIGNALS];

static void button_clear_icon_name(GtkButton *button, gboolean notify)
{
	GtkButtonPrivate *priv = dtk_button_get_priv(button);
	if (!priv->icon_name)
		return;
	g_free(priv->icon_name);
	priv->icon_name = NULL;
	gtk_widget_remove_css_class(GTK_WIDGET(button), "image-button");
	if (notify && button_props[PROP_BUTTON_ICON_NAME])
		g_object_notify_by_pspec(G_OBJECT(button), button_props[PROP_BUTTON_ICON_NAME]);
}

void dtk_button_sync_use_underline(GtkButton *button)
{
	GtkButtonPrivate *priv = dtk_button_get_priv(button);
	if (priv->child && priv->internal_label && GTK_IS_LABEL(priv->child))
		gtk_label_set_use_underline(GTK_LABEL(priv->child),
					    dtk_widget_get_priv(GTK_WIDGET(button))->use_underline);
}

static GtkWidget *button_ensure_label_child(GtkButton *button)
{
	GtkButtonPrivate *priv = dtk_button_get_priv(button);
	if (priv->child && priv->internal_label)
		return priv->child;
	if (priv->child) {
		GtkWidget *old = priv->child;
		priv->child = NULL;
		priv->internal_label = FALSE;
		priv->internal_icon = FALSE;
		gtk_widget_unparent(old);
	}
	GtkWidget *label = gtk_label_new("");
	gtk_widget_set_can_target(label, FALSE);
	priv->child = label;
	priv->internal_label = TRUE;
	priv->internal_icon = FALSE;
	gtk_widget_set_parent(label, GTK_WIDGET(button));
	gtk_widget_add_css_class(GTK_WIDGET(button), "text-button");
	dtk_button_sync_use_underline(button);
	return label;
}

static GtkWidget *button_ensure_icon_child(GtkButton *button)
{
	GtkButtonPrivate *priv = dtk_button_get_priv(button);
	if (priv->child && priv->internal_icon && GTK_IS_IMAGE(priv->child))
		return priv->child;
	if (priv->child) {
		GtkWidget *old = priv->child;
		priv->child = NULL;
		priv->internal_label = FALSE;
		priv->internal_icon = FALSE;
		gtk_widget_unparent(old);
	}
	GtkWidget *image = gtk_image_new();
	gtk_widget_set_can_target(image, FALSE);
	gtk_widget_set_valign(image, GTK_ALIGN_CENTER);
	priv->child = image;
	priv->internal_label = FALSE;
	priv->internal_icon = TRUE;
	gtk_widget_set_parent(image, GTK_WIDGET(button));
	gtk_widget_remove_css_class(GTK_WIDGET(button), "text-button");
	gtk_widget_add_css_class(GTK_WIDGET(button), "image-button");
	return image;
}

static void gtk_button_set_property(GObject *object, guint prop_id, const GValue *value,
				    GParamSpec *pspec)
{
	GtkButton *button = GTK_BUTTON(object);
	switch (prop_id) {
	case PROP_BUTTON_LABEL:
		gtk_button_set_label(button, g_value_get_string(value));
		break;
	case PROP_BUTTON_HAS_FRAME:
		gtk_button_set_has_frame(button, g_value_get_boolean(value));
		break;
	case PROP_BUTTON_ACTION_NAME:
		gtk_actionable_set_action_name(GTK_ACTIONABLE(button),
					       g_value_get_string(value));
		break;
	case PROP_BUTTON_ACTION_TARGET:
		gtk_actionable_set_action_target_value(GTK_ACTIONABLE(button),
						       g_value_get_boxed(value));
		break;
	case PROP_BUTTON_ICON_NAME:
		gtk_button_set_icon_name(button, g_value_get_string(value));
		break;
	case PROP_BUTTON_CHILD:
		gtk_button_set_child(button, g_value_get_object(value));
		break;
	case PROP_BUTTON_CAN_SHRINK:
		gtk_button_set_can_shrink(button, g_value_get_boolean(value));
		break;
	default:
		G_OBJECT_CLASS(gtk_button_parent_class)->set_property(object, prop_id, value, pspec);
		break;
	}
}

static void gtk_button_get_property(GObject *object, guint prop_id, GValue *value,
				    GParamSpec *pspec)
{
	GtkButton *button = GTK_BUTTON(object);
	switch (prop_id) {
	case PROP_BUTTON_LABEL:
		g_value_set_string(value, gtk_button_get_label(button));
		break;
	case PROP_BUTTON_HAS_FRAME:
		g_value_set_boolean(value, gtk_button_get_has_frame(button));
		break;
	case PROP_BUTTON_ACTION_NAME:
		g_value_set_string(value, gtk_actionable_get_action_name(GTK_ACTIONABLE(button)));
		break;
	case PROP_BUTTON_ACTION_TARGET:
		g_value_set_boxed(value,
				  gtk_actionable_get_action_target_value(GTK_ACTIONABLE(button)));
		break;
	case PROP_BUTTON_ICON_NAME:
		g_value_set_string(value, gtk_button_get_icon_name(button));
		break;
	case PROP_BUTTON_CHILD:
		g_value_set_object(value, gtk_button_get_child(button));
		break;
	case PROP_BUTTON_CAN_SHRINK:
		g_value_set_boolean(value, gtk_button_get_can_shrink(button));
		break;
	default:
		G_OBJECT_CLASS(gtk_button_parent_class)->get_property(object, prop_id, value, pspec);
		break;
	}
}

static void gtk_button_measure(GtkWidget *widget, GtkOrientation orientation, int for_size,
			       int *minimum, int *natural, int *minimum_baseline,
			       int *natural_baseline)
{
	(void)for_size;
	GtkButton *button = GTK_BUTTON(widget);
	GtkButtonPrivate *priv = dtk_button_get_priv(button);
	int cmin = 0, cnat = 0;
	if (priv->child && gtk_widget_should_layout(priv->child))
		gtk_widget_measure(priv->child, orientation, -1, &cmin, &cnat, NULL, NULL);
	const DtkCssStyle *style = dtk_widget_get_css_style(widget);
	int pad, floor_size;
	if (orientation == GTK_ORIENTATION_HORIZONTAL) {
		pad = style->padding_left + style->padding_right;
		floor_size = style->min_width;
	} else {
		pad = style->padding_top + style->padding_bottom;
		floor_size = style->min_height;
	}
	int min = cmin + pad;
	int nat = cnat + pad;
	/* CSS min-width/min-height apply to the content box in GTK4; padding
	 * is added on top (e.g. default button 24px + 5px top/bottom = 34px,
	 * while zero-padding bit toggle buttons stay 24px tall). */
	if (min < floor_size + pad)
		min = floor_size + pad;
	if (nat < min)
		nat = min;
	*minimum = min;
	*natural = nat;
	if (minimum_baseline)
		*minimum_baseline = -1;
	if (natural_baseline)
		*natural_baseline = -1;
}

static void gtk_button_size_allocate(GtkWidget *widget, int width, int height, int baseline)
{
	(void)baseline;
	GtkButton *button = GTK_BUTTON(widget);
	GtkButtonPrivate *priv = dtk_button_get_priv(button);
	if (!priv->child || !gtk_widget_should_layout(priv->child))
		return;
	const DtkCssStyle *style = dtk_widget_get_css_style(widget);
	int cw = width - style->padding_left - style->padding_right;
	int ch = height - style->padding_top - style->padding_bottom;
	if (cw < 0)
		cw = 0;
	if (ch < 0)
		ch = 0;
	dtk_widget_layout_child(widget, priv->child, style->padding_left, style->padding_top,
				cw, ch, -1);
}

static void gtk_button_snapshot(GtkWidget *widget, GtkSnapshot *snapshot)
{
	dtk_widget_paint_background(widget, snapshot, 8.0f);
	dtk_widget_snapshot_children(widget, snapshot);
}

static gboolean gtk_button_pointer_press(GtkWidget *widget, double x, double y)
{
	if (!gtk_widget_is_sensitive(widget))
		return FALSE;
	return gtk_widget_contains(widget, x, y);
}

static gboolean gtk_button_pointer_release(GtkWidget *widget, double x, double y)
{
	if (!gtk_widget_is_sensitive(widget))
		return FALSE;
	if (!gtk_widget_contains(widget, x, y))
		return FALSE;
	GtkButton *button = GTK_BUTTON(widget);
	g_signal_emit(button, button_signals[SIG_ACTIVATE], 0);
	gtk_button_clicked(button);
	return TRUE;
}

static gboolean gtk_button_pointer_motion(GtkWidget *widget, double x, double y)
{
	(void)x;
	(void)y;
	return gtk_widget_is_sensitive(widget);
}

static void gtk_button_clicked_class(GtkButton *button)
{
	GtkButtonPrivate *priv = dtk_button_get_priv(button);
	if (priv->action_helper)
		dtk_action_helper_activate(priv->action_helper);
}

static const char *gtk_button_get_action_name(GtkActionable *actionable)
{
	GtkButtonPrivate *priv = dtk_button_get_priv(GTK_BUTTON(actionable));
	return dtk_action_helper_get_action_name(priv->action_helper);
}

static GVariant *gtk_button_get_action_target_value(GtkActionable *actionable)
{
	GtkButtonPrivate *priv = dtk_button_get_priv(GTK_BUTTON(actionable));
	return dtk_action_helper_get_target_value(priv->action_helper);
}

static void gtk_button_set_action_name(GtkActionable *actionable, const char *action_name)
{
	GtkButtonPrivate *priv = dtk_button_get_priv(GTK_BUTTON(actionable));
	if (!priv->action_helper)
		priv->action_helper = dtk_action_helper_new(GTK_WIDGET(actionable));
	dtk_action_helper_set_action_name(priv->action_helper, action_name);
}

static void gtk_button_set_action_target_value(GtkActionable *actionable, GVariant *target_value)
{
	GtkButtonPrivate *priv = dtk_button_get_priv(GTK_BUTTON(actionable));
	if (!priv->action_helper)
		priv->action_helper = dtk_action_helper_new(GTK_WIDGET(actionable));
	dtk_action_helper_set_target_value(priv->action_helper, target_value);
}

static void gtk_button_actionable_iface_init(GtkActionableInterface *iface)
{
	iface->get_action_name = gtk_button_get_action_name;
	iface->set_action_name = gtk_button_set_action_name;
	iface->get_action_target_value = gtk_button_get_action_target_value;
	iface->set_action_target_value = gtk_button_set_action_target_value;
}

static void gtk_button_dispose(GObject *object)
{
	GtkButtonPrivate *priv = dtk_button_get_priv(GTK_BUTTON(object));
	if (priv->action_helper) {
		DtkActionHelper *helper = priv->action_helper;
		priv->action_helper = NULL;
		dtk_action_helper_free(helper);
	}
	G_OBJECT_CLASS(gtk_button_parent_class)->dispose(object);
}

static void gtk_button_finalize(GObject *object)
{
	GtkButtonPrivate *priv = dtk_button_get_priv(GTK_BUTTON(object));
	g_free(priv->label);
	g_free(priv->icon_name);
	G_OBJECT_CLASS(gtk_button_parent_class)->finalize(object);
}

static void gtk_button_class_init(GtkButtonClass *klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS(klass);
	GtkWidgetClass *widget_class = GTK_WIDGET_CLASS(klass);
	object_class->set_property = gtk_button_set_property;
	object_class->get_property = gtk_button_get_property;
	object_class->dispose = gtk_button_dispose;
	object_class->finalize = gtk_button_finalize;
	klass->clicked = gtk_button_clicked_class;
	widget_class->measure = gtk_button_measure;
	widget_class->size_allocate = gtk_button_size_allocate;
	widget_class->snapshot = gtk_button_snapshot;
	widget_class->pointer_press = gtk_button_pointer_press;
	widget_class->pointer_release = gtk_button_pointer_release;
	widget_class->pointer_motion = gtk_button_pointer_motion;
	gtk_widget_class_set_css_name(widget_class, "button");

	button_props[PROP_BUTTON_LABEL] = g_param_spec_string("label", "Label", "Label text", NULL,
							      G_PARAM_READWRITE);
	button_props[PROP_BUTTON_HAS_FRAME] = g_param_spec_boolean("has-frame", "Has frame",
								   "Draw button frame", TRUE,
								   G_PARAM_READWRITE);
	button_props[PROP_BUTTON_ACTION_NAME] =
		g_param_spec_string("action-name", "Action name", "Action name", NULL,
				    G_PARAM_READWRITE);
	button_props[PROP_BUTTON_ACTION_TARGET] =
		g_param_spec_boxed("action-target", "Action target", "Action target",
				   dtk_variant_boxed_get_type(), G_PARAM_READWRITE);
	button_props[PROP_BUTTON_ICON_NAME] =
		g_param_spec_string("icon-name", "Icon name", "Icon name", NULL,
				    G_PARAM_READWRITE);
	button_props[PROP_BUTTON_CHILD] =
		g_param_spec_object("child", "Child", "Child widget", GTK_TYPE_WIDGET,
				    G_PARAM_READWRITE);
	button_props[PROP_BUTTON_CAN_SHRINK] =
		g_param_spec_boolean("can-shrink", "Can shrink", "Allow ellipsizing",
				     FALSE, G_PARAM_READWRITE);
	g_object_class_install_properties(object_class, G_N_ELEMENTS(button_props), button_props);

	button_signals[SIG_CLICKED] =
		g_signal_new("clicked", GTK_TYPE_BUTTON, G_SIGNAL_RUN_FIRST | G_SIGNAL_ACTION,
			     (guint)G_STRUCT_OFFSET(GtkButtonClass, clicked), NULL, NULL, NULL,
			     G_TYPE_NONE, 0);
	button_signals[SIG_ACTIVATE] =
		g_signal_new("activate", GTK_TYPE_BUTTON,
			     G_SIGNAL_RUN_FIRST | G_SIGNAL_ACTION | G_SIGNAL_NO_RECURSE,
			     (guint)G_STRUCT_OFFSET(GtkButtonClass, activate), NULL, NULL, NULL,
			     G_TYPE_NONE, 0);
}

static void gtk_button_init(GtkButton *self)
{
	GtkButtonPrivate *priv = dtk_button_get_priv(self);
	priv->has_frame = TRUE;
	priv->internal_label = FALSE;
	priv->internal_icon = FALSE;
}

GtkWidget *gtk_button_new(void)
{
	return g_object_new(GTK_TYPE_BUTTON, NULL);
}

GtkWidget *gtk_button_new_with_label(const char *label)
{
	GtkWidget *widget = g_object_new(GTK_TYPE_BUTTON, NULL);
	if (label)
		gtk_button_set_label(GTK_BUTTON(widget), label);
	return widget;
}

GtkWidget *gtk_button_new_from_icon_name(const char *icon_name)
{
	return g_object_new(GTK_TYPE_BUTTON, "icon-name", icon_name, NULL);
}

void gtk_button_set_icon_name(GtkButton *button, const char *icon_name)
{
	g_return_if_fail(GTK_IS_BUTTON(button));
	GtkButtonPrivate *priv = dtk_button_get_priv(button);
	if (!icon_name || !*icon_name) {
		if (priv->internal_icon && priv->child) {
			GtkWidget *old = priv->child;
			priv->child = NULL;
			priv->internal_icon = FALSE;
			gtk_widget_unparent(old);
		}
		button_clear_icon_name(button, TRUE);
		gtk_widget_queue_resize(GTK_WIDGET(button));
		return;
	}
	if (priv->icon_name && g_strcmp0(priv->icon_name, icon_name) == 0 &&
	    priv->internal_icon && priv->child && GTK_IS_IMAGE(priv->child)) {
		gtk_image_set_from_icon_name(GTK_IMAGE(priv->child), icon_name);
		return;
	}
	if (priv->label) {
		g_free(priv->label);
		priv->label = NULL;
		if (button_props[PROP_BUTTON_LABEL])
			g_object_notify_by_pspec(G_OBJECT(button),
						 button_props[PROP_BUTTON_LABEL]);
	}
	GtkWidget *image = button_ensure_icon_child(button);
	gtk_image_set_from_icon_name(GTK_IMAGE(image), icon_name);
	g_free(priv->icon_name);
	priv->icon_name = g_strdup(icon_name);
	gtk_widget_add_css_class(GTK_WIDGET(button), "image-button");
	if (button_props[PROP_BUTTON_ICON_NAME])
		g_object_notify_by_pspec(G_OBJECT(button), button_props[PROP_BUTTON_ICON_NAME]);
	gtk_widget_queue_resize(GTK_WIDGET(button));
	gtk_widget_queue_draw(GTK_WIDGET(button));
}

const char *gtk_button_get_icon_name(GtkButton *button)
{
	g_return_val_if_fail(GTK_IS_BUTTON(button), NULL);
	return dtk_button_get_priv(button)->icon_name;
}

void gtk_button_set_label(GtkButton *button, const char *label)
{
	g_return_if_fail(GTK_IS_BUTTON(button));
	GtkButtonPrivate *priv = dtk_button_get_priv(button);
	if (!label)
		label = "";
	char *old_icon = priv->icon_name;
	priv->icon_name = NULL;
	if (old_icon) {
		gtk_widget_remove_css_class(GTK_WIDGET(button), "image-button");
		if (button_props[PROP_BUTTON_ICON_NAME])
			g_object_notify_by_pspec(G_OBJECT(button),
						 button_props[PROP_BUTTON_ICON_NAME]);
	}
	GtkWidget *label_widget = button_ensure_label_child(button);
	if (g_strcmp0(priv->label, label) == 0) {
		/* Ensure internal label text is in sync even on first call. */
		if (GTK_IS_LABEL(label_widget))
			gtk_label_set_text(GTK_LABEL(label_widget), label);
		dtk_button_sync_use_underline(button);
		g_free(old_icon);
		return;
	}
	g_free(priv->label);
	priv->label = g_strdup(label);
	if (GTK_IS_LABEL(label_widget))
		gtk_label_set_text(GTK_LABEL(label_widget), label);
	dtk_button_sync_use_underline(button);
	g_free(old_icon);
	gtk_widget_queue_resize(GTK_WIDGET(button));
}

const char *gtk_button_get_label(GtkButton *button)
{
	g_return_val_if_fail(GTK_IS_BUTTON(button), NULL);
	GtkButtonPrivate *priv = dtk_button_get_priv(button);
	if (priv->label)
		return priv->label;
	if (priv->child && priv->internal_label && GTK_IS_LABEL(priv->child))
		return gtk_label_get_text(GTK_LABEL(priv->child));
	return NULL;
}

void gtk_button_set_child(GtkButton *button, GtkWidget *child)
{
	g_return_if_fail(GTK_IS_BUTTON(button));
	GtkButtonPrivate *priv = dtk_button_get_priv(button);
	if (priv->child == child && child != NULL)
		return;
	if (priv->child) {
		GtkWidget *old = priv->child;
		priv->child = NULL;
		priv->internal_label = FALSE;
		priv->internal_icon = FALSE;
		gtk_widget_unparent(old);
	}
	gtk_widget_remove_css_class(GTK_WIDGET(button), "text-button");
	button_clear_icon_name(button, TRUE);
	if (priv->label) {
		g_free(priv->label);
		priv->label = NULL;
		if (button_props[PROP_BUTTON_LABEL])
			g_object_notify_by_pspec(G_OBJECT(button),
						 button_props[PROP_BUTTON_LABEL]);
	}
	if (child) {
		gtk_widget_set_parent(child, GTK_WIDGET(button));
		priv->child = child;
	}
	gtk_widget_queue_resize(GTK_WIDGET(button));
	gtk_widget_queue_draw(GTK_WIDGET(button));
}

GtkWidget *gtk_button_get_child(GtkButton *button)
{
	g_return_val_if_fail(GTK_IS_BUTTON(button), NULL);
	return dtk_button_get_priv(button)->child;
}

void gtk_button_set_can_shrink(GtkButton *button, gboolean can_shrink)
{
	g_return_if_fail(GTK_IS_BUTTON(button));
	GtkButtonPrivate *priv = dtk_button_get_priv(button);
	can_shrink = can_shrink != FALSE;
	if (priv->can_shrink == can_shrink)
		return;
	priv->can_shrink = can_shrink;
	if (priv->child && priv->internal_label && GTK_IS_LABEL(priv->child)) {
		gtk_label_set_ellipsize(GTK_LABEL(priv->child),
					can_shrink ? PANGO_ELLIPSIZE_END :
						       PANGO_ELLIPSIZE_NONE);
	}
	gtk_widget_queue_resize(GTK_WIDGET(button));
	if (button_props[PROP_BUTTON_CAN_SHRINK])
		g_object_notify_by_pspec(G_OBJECT(button),
					 button_props[PROP_BUTTON_CAN_SHRINK]);
}

gboolean gtk_button_get_can_shrink(GtkButton *button)
{
	g_return_val_if_fail(GTK_IS_BUTTON(button), FALSE);
	return dtk_button_get_priv(button)->can_shrink;
}

void gtk_button_set_has_frame(GtkButton *button, gboolean has_frame)
{
	g_return_if_fail(GTK_IS_BUTTON(button));
	if (gtk_button_get_has_frame(button) == (has_frame != FALSE))
		return;
	/* Upstream GTK4 maps has-frame directly to the ".flat" CSS class. */
	if (has_frame)
		gtk_widget_remove_css_class(GTK_WIDGET(button), "flat");
	else
		gtk_widget_add_css_class(GTK_WIDGET(button), "flat");
	gtk_widget_queue_draw(GTK_WIDGET(button));
}

gboolean gtk_button_get_has_frame(GtkButton *button)
{
	g_return_val_if_fail(GTK_IS_BUTTON(button), TRUE);
	return !gtk_widget_has_css_class(GTK_WIDGET(button), "flat");
}

void gtk_button_clicked(GtkButton *button)
{
	g_return_if_fail(GTK_IS_BUTTON(button));
	g_signal_emit(button, button_signals[SIG_CLICKED], 0);
}
