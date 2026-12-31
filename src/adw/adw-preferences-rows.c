/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * AdwActionRow, AdwEntryRow, AdwPasswordEntryRow, AdwSwitchRow,
 * AdwSpinRow, AdwComboRow and AdwExpanderRow.
 */
#include "adw-private.h"

#include <float.h>
#include <string.h>

/* ================================================================== */
/* Shared helpers                                                     */
/* ================================================================== */

static GtkWidget *row_inscription_new(const char *css_class, const char *text)
{
	GtkWidget *label = gtk_inscription_new(text ? text : "");
	gtk_inscription_set_text_overflow(GTK_INSCRIPTION(label),
					  GTK_INSCRIPTION_OVERFLOW_ELLIPSIZE_END);
	gtk_inscription_set_min_chars(GTK_INSCRIPTION(label), 0);
	gtk_inscription_set_nat_chars(GTK_INSCRIPTION(label), 0);
	gtk_inscription_set_min_lines(GTK_INSCRIPTION(label), 1);
	gtk_inscription_set_nat_lines(GTK_INSCRIPTION(label), 1);
	gtk_inscription_set_xalign(GTK_INSCRIPTION(label), 0.0f);
	if (css_class)
		gtk_widget_add_css_class(label, css_class);
	gtk_widget_set_can_target(label, FALSE);
	gtk_widget_set_hexpand(label, TRUE);
	gtk_widget_set_halign(label, GTK_ALIGN_FILL);
	return label;
}

static void row_set_label_text(GtkWidget *label, const char *text, gboolean use_markup)
{
	if (!label)
		return;
	if (use_markup) {
		char *stripped = dtk_adw_strip_markup(text && *text ? text : "");
		gtk_inscription_set_text(GTK_INSCRIPTION(label), stripped);
		g_free(stripped);
	} else {
		gtk_inscription_set_text(GTK_INSCRIPTION(label), text ? text : "");
	}
	gtk_widget_set_visible(label, text && *text);
}

static void action_free_fields(char **action_name, GVariant **action_target)
{
	if (action_name) {
		g_free(*action_name);
		*action_name = NULL;
	}
	if (action_target && *action_target) {
		g_variant_unref(*action_target);
		*action_target = NULL;
	}
}

static gboolean action_activate_field(GtkWidget *widget, const char *action_name,
				      GVariant *action_target)
{
	if (!action_name || !*action_name)
		return FALSE;
	if (action_target)
		return gtk_widget_activate_action_variant(widget, action_name,
							  action_target);
	return gtk_widget_activate_action(widget, action_name, NULL);
}

/* ================================================================== */
/* AdwActionRow                                                       */
/* ================================================================== */

typedef struct {
	GtkWidget *box;
	GtkWidget *prefix_box;
	GtkWidget *suffix_box;
	GtkWidget *content_box;
	GtkWidget *title_label;
	GtkWidget *subtitle_label;
	GtkWidget *icon_image;
	char *subtitle;
	char *icon_name;
	int title_lines;
	int subtitle_lines;
	gboolean subtitle_selectable;
	GtkWidget *activatable_widget;
	char *action_name;
	GVariant *action_target;
} AdwActionRowPrivate;

static void ar_actionable_init(GtkActionableInterface *iface);

G_DEFINE_TYPE_WITH_CODE(AdwActionRow, adw_action_row, ADW_TYPE_PREFERENCES_ROW,
			G_ADD_PRIVATE(AdwActionRow)
			G_IMPLEMENT_INTERFACE(GTK_TYPE_ACTIONABLE, ar_actionable_init))

enum {
	AR_PROP_0 = 4200,
	AR_PROP_SUBTITLE,
	AR_PROP_ICON_NAME,
	AR_PROP_ACTIVATABLE_WIDGET,
	AR_PROP_TITLE_LINES,
	AR_PROP_SUBTITLE_LINES,
	AR_PROP_SUBTITLE_SELECTABLE,
	AR_PROP_ACTION_NAME,
	AR_PROP_ACTION_TARGET,
	N_AR_PROPS
};
enum {
	AR_SIG_ACTIVATED,
	N_AR_SIGNALS
};
static GParamSpec *ar_props[N_AR_PROPS];
static guint ar_signals[N_AR_SIGNALS];

static AdwActionRowPrivate *ar_priv(AdwActionRow *self)
{
	return g_type_instance_get_private((GTypeInstance *)self, ADW_TYPE_ACTION_ROW);
}

static void action_row_update_title(AdwActionRow *self)
{
	AdwActionRowPrivate *priv = ar_priv(self);
	const char *title = adw_preferences_row_get_title(ADW_PREFERENCES_ROW(self));
	gboolean markup = adw_preferences_row_get_use_markup(ADW_PREFERENCES_ROW(self));
	gboolean underline = adw_preferences_row_get_use_underline(ADW_PREFERENCES_ROW(self));
	if (priv->title_label && GTK_IS_INSCRIPTION(priv->title_label))
		gtk_inscription_set_use_underline(GTK_INSCRIPTION(priv->title_label), underline);
	row_set_label_text(priv->title_label, title, markup);
	dtk_adw_queue_update(GTK_WIDGET(self));
}

static void action_row_update_subtitle(AdwActionRow *self)
{
	AdwActionRowPrivate *priv = ar_priv(self);
	gboolean markup = adw_preferences_row_get_use_markup(ADW_PREFERENCES_ROW(self));
	row_set_label_text(priv->subtitle_label, priv->subtitle, markup);
	dtk_adw_queue_update(GTK_WIDGET(self));
}

static void action_row_notify_title(GObject *object, GParamSpec *pspec, gpointer data)
{
	(void)pspec;
	(void)data;
	action_row_update_title(ADW_ACTION_ROW(object));
}

static void action_row_notify_markup(GObject *object, GParamSpec *pspec, gpointer data)
{
	(void)pspec;
	(void)data;
	AdwActionRow *self = ADW_ACTION_ROW(object);
	action_row_update_title(self);
	action_row_update_subtitle(self);
}

static void action_row_default_activate(AdwActionRow *self)
{
	AdwActionRowPrivate *priv = ar_priv(self);
	action_activate_field(GTK_WIDGET(self), priv->action_name, priv->action_target);
	GtkWidget *widget = priv->activatable_widget;
	if (!widget)
		return;
	if (GTK_IS_SWITCH(widget)) {
		gtk_switch_set_active(GTK_SWITCH(widget),
				      !gtk_switch_get_active(GTK_SWITCH(widget)));
	} else if (GTK_IS_EDITABLE(widget)) {
		gtk_widget_grab_focus(widget);
	} else {
		gtk_widget_activate(widget);
	}
}

static gboolean action_row_key_handler(GtkWidget *widget, GdkEvent *event, gpointer data)
{
	(void)data;
	GdkEventType type = gdk_event_get_event_type(event);
	if (type == GDK_KEY_RELEASE)
		return TRUE;
	if (type != GDK_KEY_PRESS)
		return FALSE;
	guint keyval = gdk_key_event_get_keyval(event);
	if (keyval != GDK_KEY_Return && keyval != GDK_KEY_KP_Enter &&
	    keyval != GDK_KEY_space)
		return FALSE;
	if (!gtk_widget_is_sensitive(widget) || !gtk_widget_is_focus(widget))
		return FALSE;
	adw_action_row_activate(ADW_ACTION_ROW(widget));
	return TRUE;
}

static gboolean action_row_pointer_press(GtkWidget *widget, double x, double y)
{
	if (!gtk_widget_is_sensitive(widget))
		return FALSE;
	if (!gtk_widget_contains(widget, x, y))
		return FALSE;
	gtk_widget_set_state_flags(widget, GTK_STATE_FLAG_ACTIVE, FALSE);
	return TRUE;
}

static gboolean action_row_pointer_release(GtkWidget *widget, double x, double y)
{
	gtk_widget_unset_state_flags(widget, GTK_STATE_FLAG_ACTIVE);
	if (!gtk_widget_is_sensitive(widget))
		return FALSE;
	if (!gtk_widget_contains(widget, x, y))
		return FALSE;
	adw_action_row_activate(ADW_ACTION_ROW(widget));
	return TRUE;
}

static void adw_action_row_get_property(GObject *object, guint prop_id, GValue *value,
					GParamSpec *pspec)
{
	(void)pspec;
	AdwActionRow *self = ADW_ACTION_ROW(object);
	AdwActionRowPrivate *priv = ar_priv(self);
	switch (prop_id) {
	case AR_PROP_SUBTITLE: g_value_set_string(value, priv->subtitle); break;
	case AR_PROP_ICON_NAME: g_value_set_string(value, priv->icon_name); break;
	case AR_PROP_ACTIVATABLE_WIDGET:
		g_value_set_object(value, priv->activatable_widget); break;
	case AR_PROP_TITLE_LINES: g_value_set_int(value, priv->title_lines); break;
	case AR_PROP_SUBTITLE_LINES: g_value_set_int(value, priv->subtitle_lines); break;
	case AR_PROP_SUBTITLE_SELECTABLE:
		g_value_set_boolean(value, priv->subtitle_selectable); break;
	case AR_PROP_ACTION_NAME: g_value_set_string(value, priv->action_name); break;
	case AR_PROP_ACTION_TARGET: g_value_set_boxed(value, priv->action_target); break;
	default: G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec); break;
	}
}

static void adw_action_row_set_property(GObject *object, guint prop_id,
					const GValue *value, GParamSpec *pspec)
{
	(void)pspec;
	AdwActionRow *self = ADW_ACTION_ROW(object);
	AdwActionRowPrivate *priv = ar_priv(self);
	switch (prop_id) {
	case AR_PROP_SUBTITLE:
		adw_action_row_set_subtitle(self, g_value_get_string(value)); break;
	case AR_PROP_ICON_NAME:
		adw_action_row_set_icon_name(self, g_value_get_string(value)); break;
	case AR_PROP_ACTIVATABLE_WIDGET:
		adw_action_row_set_activatable_widget(self, g_value_get_object(value)); break;
	case AR_PROP_TITLE_LINES:
		adw_action_row_set_title_lines(self, g_value_get_int(value)); break;
	case AR_PROP_SUBTITLE_LINES:
		adw_action_row_set_subtitle_lines(self, g_value_get_int(value)); break;
	case AR_PROP_SUBTITLE_SELECTABLE:
		adw_action_row_set_subtitle_selectable(self,
						       g_value_get_boolean(value)); break;
	case AR_PROP_ACTION_NAME: {
		const char *name = g_value_get_string(value);
		if (g_strcmp0(priv->action_name, name) == 0)
			break;
		g_free(priv->action_name);
		priv->action_name = g_strdup(name);
		g_object_notify_by_pspec(object, ar_props[AR_PROP_ACTION_NAME]);
		break;
	}
	case AR_PROP_ACTION_TARGET: {
		GVariant *v = g_value_get_boxed(value);
		if (priv->action_target == v)
			break;
		if (v)
			g_variant_ref_sink(v);
		if (priv->action_target)
			g_variant_unref(priv->action_target);
		priv->action_target = v;
		g_object_notify_by_pspec(object, ar_props[AR_PROP_ACTION_TARGET]);
		break;
	}
	default: G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec); break;
	}
}

static void adw_action_row_dispose(GObject *object)
{
	AdwActionRow *self = ADW_ACTION_ROW(object);
	AdwActionRowPrivate *priv = ar_priv(self);
	dtk_adw_clear_weak_ptr(&priv->activatable_widget);
	g_clear_pointer(&priv->subtitle, g_free);
	g_clear_pointer(&priv->icon_name, g_free);
	action_free_fields(&priv->action_name, &priv->action_target);
	priv->box = NULL;
	priv->prefix_box = NULL;
	priv->suffix_box = NULL;
	priv->content_box = NULL;
	priv->title_label = NULL;
	priv->subtitle_label = NULL;
	priv->icon_image = NULL;
	G_OBJECT_CLASS(adw_action_row_parent_class)->dispose(object);
}

/* GtkActionable on ActionRow */
static const char *ar_get_action_name(GtkActionable *actionable)
{
	return ar_priv(ADW_ACTION_ROW(actionable))->action_name;
}
static void ar_set_action_name_common(AdwActionRow *self, const char *name)
{
	AdwActionRowPrivate *priv = ar_priv(self);
	if (g_strcmp0(priv->action_name, name) == 0)
		return;
	g_free(priv->action_name);
	priv->action_name = g_strdup(name);
	g_object_notify_by_pspec(G_OBJECT(self), ar_props[AR_PROP_ACTION_NAME]);
}
static void ar_set_action_name(GtkActionable *actionable, const char *name)
{
	ar_set_action_name_common(ADW_ACTION_ROW(actionable), name);
}
static GVariant *ar_get_action_target(GtkActionable *actionable)
{
	return ar_priv(ADW_ACTION_ROW(actionable))->action_target;
}
static void ar_set_action_target(GtkActionable *actionable, GVariant *target)
{
	AdwActionRow *self = ADW_ACTION_ROW(actionable);
	AdwActionRowPrivate *priv = ar_priv(self);
	if (priv->action_target == target)
		return;
	if (target)
		g_variant_ref_sink(target);
	if (priv->action_target)
		g_variant_unref(priv->action_target);
	priv->action_target = target;
	g_object_notify_by_pspec(G_OBJECT(self), ar_props[AR_PROP_ACTION_TARGET]);
}
static void ar_actionable_init(GtkActionableInterface *iface)
{
	iface->get_action_name = ar_get_action_name;
	iface->set_action_name = ar_set_action_name;
	iface->get_action_target_value = ar_get_action_target;
	iface->set_action_target_value = ar_set_action_target;
}

static void adw_action_row_class_init(AdwActionRowClass *klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS(klass);
	GtkWidgetClass *widget_class = GTK_WIDGET_CLASS(klass);
	object_class->get_property = adw_action_row_get_property;
	object_class->set_property = adw_action_row_set_property;
	object_class->dispose = adw_action_row_dispose;
	widget_class->pointer_press = action_row_pointer_press;
	widget_class->pointer_release = action_row_pointer_release;
	klass->activate = action_row_default_activate;

	ar_props[AR_PROP_SUBTITLE] = g_param_spec_string(
		"subtitle", "Subtitle", "Subtitle", "", G_PARAM_READWRITE);
	ar_props[AR_PROP_ICON_NAME] = g_param_spec_string(
		"icon-name", "Icon name", "Icon name", "", G_PARAM_READWRITE);
	ar_props[AR_PROP_ACTIVATABLE_WIDGET] = g_param_spec_object(
		"activatable-widget", "Activatable widget", "Activatable widget",
		GTK_TYPE_WIDGET, G_PARAM_READWRITE);
	ar_props[AR_PROP_TITLE_LINES] = g_param_spec_int(
		"title-lines", "Title lines", "Title lines", 0, 100, 0, G_PARAM_READWRITE);
	ar_props[AR_PROP_SUBTITLE_LINES] = g_param_spec_int(
		"subtitle-lines", "Subtitle lines", "Subtitle lines", 0, 100, 0,
		G_PARAM_READWRITE);
	ar_props[AR_PROP_SUBTITLE_SELECTABLE] = g_param_spec_boolean(
		"subtitle-selectable", "Subtitle selectable", "Subtitle selectable",
		FALSE, G_PARAM_READWRITE);
	ar_props[AR_PROP_ACTION_NAME] = g_param_spec_string(
		"action-name", "Action name", "Action name", NULL, G_PARAM_READWRITE);
	ar_props[AR_PROP_ACTION_TARGET] = g_param_spec_boxed(
		"action-target", "Action target", "Action target",
		dtk_variant_boxed_get_type(), G_PARAM_READWRITE);
	g_object_class_install_properties(object_class, N_AR_PROPS, ar_props);

	ar_signals[AR_SIG_ACTIVATED] = g_signal_new(
		"activated", ADW_TYPE_ACTION_ROW, G_SIGNAL_RUN_LAST,
		G_STRUCT_OFFSET(AdwActionRowClass, activate), NULL, NULL, NULL,
		G_TYPE_NONE, 0);

}

static void adw_action_row_init(AdwActionRow *self)
{
	AdwActionRowPrivate *priv = ar_priv(self);
	gtk_widget_add_css_class(GTK_WIDGET(self), "action-row");
	gtk_widget_set_can_focus(GTK_WIDGET(self), TRUE);
	gtk_list_box_row_set_selectable(GTK_LIST_BOX_ROW(self), FALSE);
	gtk_list_box_row_set_activatable(GTK_LIST_BOX_ROW(self), TRUE);

	priv->subtitle = g_strdup("");
	priv->icon_name = g_strdup("");

	priv->box = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
	gtk_widget_add_css_class(priv->box, "action-row-box");
	gtk_widget_set_valign(priv->box, GTK_ALIGN_CENTER);

	priv->prefix_box = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
	gtk_widget_add_css_class(priv->prefix_box, "prefixes");
	gtk_widget_set_visible(priv->prefix_box, FALSE);
	gtk_box_append(GTK_BOX(priv->box), priv->prefix_box);

	priv->content_box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 3);
	gtk_widget_add_css_class(priv->content_box, "row-content");
	gtk_widget_set_hexpand(priv->content_box, TRUE);
	gtk_widget_set_valign(priv->content_box, GTK_ALIGN_CENTER);
	gtk_box_append(GTK_BOX(priv->box), priv->content_box);

	priv->title_label = row_inscription_new("title", "");
	gtk_box_append(GTK_BOX(priv->content_box), priv->title_label);

	priv->subtitle_label = row_inscription_new("subtitle", "");
	gtk_widget_set_visible(priv->subtitle_label, FALSE);
	gtk_box_append(GTK_BOX(priv->content_box), priv->subtitle_label);

	priv->suffix_box = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
	gtk_widget_add_css_class(priv->suffix_box, "suffixes");
	gtk_widget_set_visible(priv->suffix_box, FALSE);
	gtk_box_append(GTK_BOX(priv->box), priv->suffix_box);

	gtk_list_box_row_set_child(GTK_LIST_BOX_ROW(self), priv->box);
	g_signal_connect(self, "notify::title", G_CALLBACK(action_row_notify_title), NULL);
	g_signal_connect(self, "notify::use-markup",
			 G_CALLBACK(action_row_notify_markup), NULL);
	g_signal_connect(self, "notify::use-underline",
			 G_CALLBACK(action_row_notify_markup), NULL);
	dtk_widget_set_key_handler(GTK_WIDGET(self), action_row_key_handler, NULL);
	action_row_update_title(self);
	action_row_update_subtitle(self);
}

GtkWidget *adw_action_row_new(void)
{
	return g_object_new(ADW_TYPE_ACTION_ROW, NULL);
}

void adw_action_row_add_prefix(AdwActionRow *self, GtkWidget *widget)
{
	g_return_if_fail(ADW_IS_ACTION_ROW(self));
	g_return_if_fail(GTK_IS_WIDGET(widget));
	AdwActionRowPrivate *priv = ar_priv(self);
	if (gtk_widget_get_parent(widget))
		return;
	gtk_box_append(GTK_BOX(priv->prefix_box), widget);
	gtk_widget_set_visible(priv->prefix_box, TRUE);
	dtk_adw_queue_update(GTK_WIDGET(self));
}

void adw_action_row_add_suffix(AdwActionRow *self, GtkWidget *widget)
{
	g_return_if_fail(ADW_IS_ACTION_ROW(self));
	g_return_if_fail(GTK_IS_WIDGET(widget));
	AdwActionRowPrivate *priv = ar_priv(self);
	if (gtk_widget_get_parent(widget))
		return;
	gtk_box_append(GTK_BOX(priv->suffix_box), widget);
	gtk_widget_set_visible(priv->suffix_box, TRUE);
	dtk_adw_queue_update(GTK_WIDGET(self));
}

void adw_action_row_remove(AdwActionRow *self, GtkWidget *widget)
{
	g_return_if_fail(ADW_IS_ACTION_ROW(self));
	g_return_if_fail(GTK_IS_WIDGET(widget));
	GtkWidget *parent = gtk_widget_get_parent(widget);
	if (parent && GTK_IS_BOX(parent))
		gtk_box_remove(GTK_BOX(parent), widget);
}

const char *adw_action_row_get_subtitle(AdwActionRow *self)
{
	g_return_val_if_fail(ADW_IS_ACTION_ROW(self), NULL);
	return ar_priv(self)->subtitle;
}

void adw_action_row_set_subtitle(AdwActionRow *self, const char *subtitle)
{
	g_return_if_fail(ADW_IS_ACTION_ROW(self));
	AdwActionRowPrivate *priv = ar_priv(self);
	if (!subtitle)
		subtitle = "";
	if (g_strcmp0(priv->subtitle, subtitle) == 0)
		return;
	g_free(priv->subtitle);
	priv->subtitle = g_strdup(subtitle);
	action_row_update_subtitle(self);
	g_object_notify_by_pspec(G_OBJECT(self), ar_props[AR_PROP_SUBTITLE]);
}

const char *adw_action_row_get_icon_name(AdwActionRow *self)
{
	g_return_val_if_fail(ADW_IS_ACTION_ROW(self), NULL);
	return ar_priv(self)->icon_name;
}

void adw_action_row_set_icon_name(AdwActionRow *self, const char *icon_name)
{
	g_return_if_fail(ADW_IS_ACTION_ROW(self));
	AdwActionRowPrivate *priv = ar_priv(self);
	if (!icon_name)
		icon_name = "";
	if (g_strcmp0(priv->icon_name, icon_name) == 0)
		return;
	g_free(priv->icon_name);
	priv->icon_name = g_strdup(icon_name);
	gboolean has_icon = icon_name[0] != '\0';
	if (has_icon && !priv->icon_image) {
		priv->icon_image = gtk_image_new_from_icon_name(icon_name);
		gtk_image_set_pixel_size(GTK_IMAGE(priv->icon_image), 16);
		gtk_widget_set_can_target(priv->icon_image, FALSE);
		gtk_widget_add_css_class(priv->icon_image, "row-icon");
		gtk_box_prepend(GTK_BOX(priv->prefix_box), priv->icon_image);
	} else if (priv->icon_image) {
		gtk_image_set_from_icon_name(GTK_IMAGE(priv->icon_image), icon_name);
		gtk_widget_set_visible(priv->icon_image, has_icon);
	}
	dtk_adw_queue_update(GTK_WIDGET(self));
	g_object_notify_by_pspec(G_OBJECT(self), ar_props[AR_PROP_ICON_NAME]);
}

GtkWidget *adw_action_row_get_activatable_widget(AdwActionRow *self)
{
	g_return_val_if_fail(ADW_IS_ACTION_ROW(self), NULL);
	return ar_priv(self)->activatable_widget;
}

void adw_action_row_set_activatable_widget(AdwActionRow *self, GtkWidget *widget)
{
	g_return_if_fail(ADW_IS_ACTION_ROW(self));
	g_return_if_fail(!widget || GTK_IS_WIDGET(widget));
	AdwActionRowPrivate *priv = ar_priv(self);
	if (priv->activatable_widget == widget)
		return;
	dtk_adw_clear_weak_ptr(&priv->activatable_widget);
	priv->activatable_widget = widget;
	if (widget)
		g_object_add_weak_pointer(G_OBJECT(widget),
					  (gpointer *)&priv->activatable_widget);
	g_object_notify_by_pspec(G_OBJECT(self), ar_props[AR_PROP_ACTIVATABLE_WIDGET]);
}

int adw_action_row_get_title_lines(AdwActionRow *self)
{
	g_return_val_if_fail(ADW_IS_ACTION_ROW(self), 0);
	return ar_priv(self)->title_lines;
}

void adw_action_row_set_title_lines(AdwActionRow *self, int title_lines)
{
	g_return_if_fail(ADW_IS_ACTION_ROW(self));
	if (title_lines < 0)
		title_lines = 0;
	AdwActionRowPrivate *priv = ar_priv(self);
	if (priv->title_lines == title_lines)
		return;
	priv->title_lines = title_lines;
	g_object_notify_by_pspec(G_OBJECT(self), ar_props[AR_PROP_TITLE_LINES]);
	dtk_adw_queue_update(GTK_WIDGET(self));
}

int adw_action_row_get_subtitle_lines(AdwActionRow *self)
{
	g_return_val_if_fail(ADW_IS_ACTION_ROW(self), 0);
	return ar_priv(self)->subtitle_lines;
}

void adw_action_row_set_subtitle_lines(AdwActionRow *self, int subtitle_lines)
{
	g_return_if_fail(ADW_IS_ACTION_ROW(self));
	if (subtitle_lines < 0)
		subtitle_lines = 0;
	AdwActionRowPrivate *priv = ar_priv(self);
	if (priv->subtitle_lines == subtitle_lines)
		return;
	priv->subtitle_lines = subtitle_lines;
	g_object_notify_by_pspec(G_OBJECT(self), ar_props[AR_PROP_SUBTITLE_LINES]);
	dtk_adw_queue_update(GTK_WIDGET(self));
}

gboolean adw_action_row_get_subtitle_selectable(AdwActionRow *self)
{
	g_return_val_if_fail(ADW_IS_ACTION_ROW(self), FALSE);
	return ar_priv(self)->subtitle_selectable;
}

void adw_action_row_set_subtitle_selectable(AdwActionRow *self,
					    gboolean subtitle_selectable)
{
	g_return_if_fail(ADW_IS_ACTION_ROW(self));
	AdwActionRowPrivate *priv = ar_priv(self);
	subtitle_selectable = subtitle_selectable != FALSE;
	if (priv->subtitle_selectable == subtitle_selectable)
		return;
	priv->subtitle_selectable = subtitle_selectable;
	g_object_notify_by_pspec(G_OBJECT(self), ar_props[AR_PROP_SUBTITLE_SELECTABLE]);
}

void adw_action_row_activate(AdwActionRow *self)
{
	g_return_if_fail(ADW_IS_ACTION_ROW(self));
	if (!gtk_widget_is_sensitive(GTK_WIDGET(self)))
		return;
	g_signal_emit(self, ar_signals[AR_SIG_ACTIVATED], 0);
}

/* ================================================================== */
/* Editable row helper (shared by AdwEntryRow and AdwSpinRow)        */
/* ================================================================== */

static GtkWidget *editable_row_inner(GtkWidget *row)
{
	if (ADW_IS_ENTRY_ROW(row))
		return dtk_adw_entry_row_get_entry(ADW_ENTRY_ROW(row));
	if (ADW_IS_SPIN_ROW(row)) {
		GtkWidget *spin =
			g_object_get_data(G_OBJECT(row), "dtk-adw-spin-button");
		return spin;
	}
	return NULL;
}

static const char *editable_row_get_text_iface(GtkEditable *editable)
{
	GtkWidget *inner = editable_row_inner(GTK_WIDGET(editable));
	return inner ? gtk_editable_get_text(GTK_EDITABLE(inner)) : "";
}

static void editable_row_do_insert_text(GtkEditable *editable, const char *text, int length,
					int *position)
{
	GtkWidget *inner = editable_row_inner(GTK_WIDGET(editable));
	if (inner)
		gtk_editable_insert_text(GTK_EDITABLE(inner), text, length, position);
}

static void editable_row_do_delete_text(GtkEditable *editable, int start_pos, int end_pos)
{
	GtkWidget *inner = editable_row_inner(GTK_WIDGET(editable));
	if (inner)
		gtk_editable_delete_text(GTK_EDITABLE(inner), start_pos, end_pos);
}

static gboolean editable_row_get_selection_bounds(GtkEditable *editable, int *start_pos,
						  int *end_pos)
{
	GtkWidget *inner = editable_row_inner(GTK_WIDGET(editable));
	if (inner)
		return gtk_editable_get_selection_bounds(GTK_EDITABLE(inner), start_pos,
							 end_pos);
	return FALSE;
}

static void editable_row_set_selection_bounds(GtkEditable *editable, int start_pos,
					      int end_pos)
{
	GtkWidget *inner = editable_row_inner(GTK_WIDGET(editable));
	if (inner)
		gtk_editable_select_region(GTK_EDITABLE(inner), start_pos, end_pos);
}

static char *editable_row_get_complete_text(GtkEditable *editable)
{
	GtkWidget *inner = editable_row_inner(GTK_WIDGET(editable));
	if (inner)
		return gtk_editable_get_complete_text(GTK_EDITABLE(inner));
	return g_strdup("");
}

static void editable_row_iface_init(GtkEditableInterface *iface)
{
	iface->get_text = editable_row_get_text_iface;
	iface->do_insert_text = editable_row_do_insert_text;
	iface->do_delete_text = editable_row_do_delete_text;
	iface->get_selection_bounds = editable_row_get_selection_bounds;
	iface->set_selection_bounds = editable_row_set_selection_bounds;
	iface->get_complete_text = editable_row_get_complete_text;
}

/* ================================================================== */
/* AdwEntryRow                                                        */
/* ================================================================== */

typedef struct {
	GtkWidget *root_box;
	GtkWidget *title_label;
	GtkWidget *row_box;
	GtkWidget *prefix_box;
	GtkWidget *suffix_box;
	GtkWidget *entry;
	GtkWidget *apply_button;
	char *action_name;
	GVariant *action_target;
	gboolean show_apply_button;
	GtkInputHints input_hints;
	GtkInputPurpose input_purpose;
	gboolean enable_emoji_completion;
	PangoAttrList *attributes;
	gboolean activates_default;
	int max_length;
	gboolean updating;
} AdwEntryRowPrivate;

static void entry_row_actionable_init(GtkActionableInterface *iface);

G_DEFINE_TYPE_WITH_CODE(AdwEntryRow, adw_entry_row, ADW_TYPE_PREFERENCES_ROW,
			G_ADD_PRIVATE(AdwEntryRow)
			G_IMPLEMENT_INTERFACE(GTK_TYPE_EDITABLE,
					      editable_row_iface_init)
			G_IMPLEMENT_INTERFACE(GTK_TYPE_ACTIONABLE,
					      entry_row_actionable_init))

enum {
	ER_PROP_0 = 4400,
	ER_PROP_SHOW_APPLY_BUTTON,
	ER_PROP_INPUT_HINTS,
	ER_PROP_INPUT_PURPOSE,
	ER_PROP_ENABLE_EMOJI_COMPLETION,
	ER_PROP_ATTRIBUTES,
	ER_PROP_ACTIVATES_DEFAULT,
	ER_PROP_MAX_LENGTH,
	ER_PROP_TEXT_LENGTH,
	ER_PROP_TEXT,
	ER_PROP_EDITABLE,
	ER_PROP_WIDTH_CHARS,
	ER_PROP_MAX_WIDTH_CHARS,
	ER_PROP_XALIGN,
	ER_PROP_CURSOR_POSITION,
	ER_PROP_SELECTION_BOUND,
	ER_PROP_COMPLETE_TEXT,
	ER_PROP_ACTION_NAME,
	ER_PROP_ACTION_TARGET,
	ER_PROP_ENABLE_UNDO,
	ER_PROP_INPUT_INTERCEPTOR,
	N_ER_PROPS
};
enum {
	ER_SIG_APPLY,
	ER_SIG_ENTRY_ACTIVATED,
	ER_SIG_CHANGED,
	N_ER_SIGNALS
};
static GParamSpec *er_props[N_ER_PROPS];
static guint er_signals[N_ER_SIGNALS];

static AdwEntryRowPrivate *er_priv(AdwEntryRow *self)
{
	return g_type_instance_get_private((GTypeInstance *)self, ADW_TYPE_ENTRY_ROW);
}

GtkWidget *dtk_adw_entry_row_get_entry(AdwEntryRow *self)
{
	g_return_val_if_fail(ADW_IS_ENTRY_ROW(self), NULL);
	return er_priv(self)->entry;
}

static void entry_row_update_title(AdwEntryRow *self)
{
	AdwEntryRowPrivate *priv = er_priv(self);
	const char *title = adw_preferences_row_get_title(ADW_PREFERENCES_ROW(self));
	char *display = adw_preferences_row_get_use_markup(ADW_PREFERENCES_ROW(self)) ?
				dtk_adw_strip_markup(title && *title ? title : "") :
				g_strdup(title ? title : "");
	gtk_label_set_text(GTK_LABEL(priv->title_label), display ? display : "");
	g_free(display);
	gtk_widget_set_visible(priv->title_label, title && *title);
	dtk_adw_queue_update(GTK_WIDGET(self));
}

static void entry_row_update_apply(AdwEntryRow *self)
{
	AdwEntryRowPrivate *priv = er_priv(self);
	if (!priv->apply_button)
		return;
	const char *text = gtk_editable_get_text(GTK_EDITABLE(priv->entry));
	gboolean has_text = text && *text;
	gboolean show = priv->show_apply_button && has_text;
	gtk_widget_set_visible(priv->apply_button, show);
	gtk_widget_set_sensitive(priv->apply_button, show &&
						     gtk_widget_is_sensitive(GTK_WIDGET(self)));
	dtk_adw_queue_update(GTK_WIDGET(self));
}

static void entry_row_notify_position(GObject *obj, GParamSpec *pspec, gpointer data)
{
	(void)obj;
	GObject *self = G_OBJECT(data);
	if (!pspec)
		return;
	if (g_strcmp0(pspec->name, "cursor-position") == 0)
		g_object_notify_by_pspec(self, er_props[ER_PROP_CURSOR_POSITION]);
	else if (g_strcmp0(pspec->name, "selection-bound") == 0)
		g_object_notify_by_pspec(self, er_props[ER_PROP_SELECTION_BOUND]);
	else if (g_strcmp0(pspec->name, "complete-text") == 0)
		g_object_notify_by_pspec(self, er_props[ER_PROP_COMPLETE_TEXT]);
}

static void entry_row_changed_cb(GtkEditable *entry, gpointer data)
{
	(void)entry;
	AdwEntryRow *self = ADW_ENTRY_ROW(data);
	entry_row_update_apply(self);
	g_object_notify_by_pspec(G_OBJECT(self), er_props[ER_PROP_TEXT_LENGTH]);
	g_object_notify_by_pspec(G_OBJECT(self), er_props[ER_PROP_TEXT]);
	g_object_notify_by_pspec(G_OBJECT(self), er_props[ER_PROP_CURSOR_POSITION]);
	g_object_notify_by_pspec(G_OBJECT(self), er_props[ER_PROP_SELECTION_BOUND]);
	g_object_notify_by_pspec(G_OBJECT(self), er_props[ER_PROP_COMPLETE_TEXT]);
	g_signal_emit(self, er_signals[ER_SIG_CHANGED], 0);
}

static void entry_row_emit_apply(AdwEntryRow *self)
{
	g_signal_emit(self, er_signals[ER_SIG_APPLY], 0);
}

static void entry_row_apply_clicked(GtkButton *button, gpointer data)
{
	(void)button;
	entry_row_emit_apply(ADW_ENTRY_ROW(data));
}

static void entry_row_entry_activate(GtkEntry *entry, gpointer data)
{
	(void)entry;
	AdwEntryRow *self = ADW_ENTRY_ROW(data);
	AdwEntryRowPrivate *priv = er_priv(self);
	const char *text = gtk_editable_get_text(GTK_EDITABLE(priv->entry));
	if (priv->show_apply_button && text && *text)
		entry_row_emit_apply(self);
	else
		g_signal_emit(self, er_signals[ER_SIG_ENTRY_ACTIVATED], 0);
	if (priv->activates_default)
		gtk_widget_activate_default(GTK_WIDGET(self));
}

static void entry_row_notify_title(GObject *object, GParamSpec *pspec, gpointer data)
{
	(void)pspec; (void)data;
	entry_row_update_title(ADW_ENTRY_ROW(object));
}

static gboolean entry_row_pointer_press(GtkWidget *widget, double x, double y)
{
	if (!gtk_widget_is_sensitive(widget) || !gtk_widget_contains(widget, x, y))
		return FALSE;
	AdwEntryRowPrivate *priv = er_priv(ADW_ENTRY_ROW(widget));
	gtk_widget_grab_focus(priv->entry);
	return TRUE;
}
static gboolean entry_row_pointer_release(GtkWidget *widget, double x, double y)
{
	(void)widget; (void)x; (void)y;
	return TRUE;
}

static const char *entry_row_action_get_name(GtkActionable *a)
{
	return er_priv(ADW_ENTRY_ROW(a))->action_name;
}
static void entry_row_set_action_name_common(AdwEntryRow *self, const char *name)
{
	AdwEntryRowPrivate *priv = er_priv(self);
	if (g_strcmp0(priv->action_name, name) == 0)
		return;
	g_free(priv->action_name);
	priv->action_name = g_strdup(name);
	g_object_notify_by_pspec(G_OBJECT(self), er_props[ER_PROP_ACTION_NAME]);
}
static void entry_row_action_set_name(GtkActionable *a, const char *name)
{
	entry_row_set_action_name_common(ADW_ENTRY_ROW(a), name);
}
static GVariant *entry_row_action_get_target(GtkActionable *a)
{
	return er_priv(ADW_ENTRY_ROW(a))->action_target;
}
static void entry_row_action_set_target(GtkActionable *a, GVariant *target)
{
	AdwEntryRow *self = ADW_ENTRY_ROW(a);
	AdwEntryRowPrivate *priv = er_priv(self);
	if (priv->action_target == target)
		return;
	if (target)
		g_variant_ref_sink(target);
	if (priv->action_target)
		g_variant_unref(priv->action_target);
	priv->action_target = target;
	g_object_notify_by_pspec(G_OBJECT(self), er_props[ER_PROP_ACTION_TARGET]);
}
static void entry_row_actionable_init(GtkActionableInterface *iface)
{
	iface->get_action_name = entry_row_action_get_name;
	iface->set_action_name = entry_row_action_set_name;
	iface->get_action_target_value = entry_row_action_get_target;
	iface->set_action_target_value = entry_row_action_set_target;
}

static void adw_entry_row_get_property(GObject *object, guint prop_id, GValue *value,
				       GParamSpec *pspec)
{
	(void)pspec;
	AdwEntryRow *self = ADW_ENTRY_ROW(object);
	AdwEntryRowPrivate *priv = er_priv(self);
	GtkEditable *editable = GTK_EDITABLE(priv->entry);
	switch (prop_id) {
	case ER_PROP_SHOW_APPLY_BUTTON:
		g_value_set_boolean(value, priv->show_apply_button); break;
	case ER_PROP_INPUT_HINTS: g_value_set_int(value, (int)priv->input_hints); break;
	case ER_PROP_INPUT_PURPOSE: g_value_set_int(value, (int)priv->input_purpose); break;
	case ER_PROP_ENABLE_EMOJI_COMPLETION:
		g_value_set_boolean(value, priv->enable_emoji_completion); break;
	case ER_PROP_ATTRIBUTES: g_value_set_pointer(value, priv->attributes); break;
	case ER_PROP_ACTIVATES_DEFAULT:
		g_value_set_boolean(value, priv->activates_default); break;
	case ER_PROP_MAX_LENGTH: g_value_set_int(value, priv->max_length); break;
	case ER_PROP_TEXT_LENGTH: {
		const char *t = gtk_editable_get_text(editable);
		g_value_set_uint(value, t ? (guint)strlen(t) : 0);
		break;
	}
	case ER_PROP_TEXT: g_value_set_string(value, gtk_editable_get_text(editable)); break;
	case ER_PROP_EDITABLE: g_value_set_boolean(value, gtk_editable_get_editable(editable)); break;
	case ER_PROP_WIDTH_CHARS:
		g_value_set_int(value, gtk_editable_get_width_chars(editable)); break;
	case ER_PROP_MAX_WIDTH_CHARS:
		g_value_set_int(value, gtk_editable_get_max_width_chars(editable)); break;
	case ER_PROP_XALIGN: g_value_set_float(value, gtk_editable_get_alignment(editable)); break;
	case ER_PROP_CURSOR_POSITION: {
		int start = 0, end = 0;
		gtk_editable_get_selection_bounds(editable, &start, &end);
		g_value_set_int(value, end);
		break;
	}
	case ER_PROP_SELECTION_BOUND: {
		int start = 0, end = 0;
		gtk_editable_get_selection_bounds(editable, &start, &end);
		g_value_set_int(value, start);
		break;
	}
	case ER_PROP_COMPLETE_TEXT: {
		char *t = gtk_editable_get_complete_text(editable);
		g_value_take_string(value, t);
		break;
	}
	case ER_PROP_ENABLE_UNDO:
		g_value_set_boolean(value, gtk_editable_get_enable_undo(editable)); break;
	case ER_PROP_INPUT_INTERCEPTOR:
		g_value_set_object(value, gtk_editable_get_input_interceptor(editable)); break;
	case ER_PROP_ACTION_NAME: g_value_set_string(value, priv->action_name); break;
	case ER_PROP_ACTION_TARGET: g_value_set_boxed(value, priv->action_target); break;
	default: G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec); break;
	}
}

static void adw_entry_row_set_property(GObject *object, guint prop_id, const GValue *value,
				       GParamSpec *pspec)
{
	(void)pspec;
	AdwEntryRow *self = ADW_ENTRY_ROW(object);
	AdwEntryRowPrivate *priv = er_priv(self);
	switch (prop_id) {
	case ER_PROP_SHOW_APPLY_BUTTON:
		adw_entry_row_set_show_apply_button(self, g_value_get_boolean(value)); break;
	case ER_PROP_INPUT_HINTS:
		adw_entry_row_set_input_hints(self, g_value_get_int(value)); break;
	case ER_PROP_INPUT_PURPOSE:
		adw_entry_row_set_input_purpose(self, g_value_get_int(value)); break;
	case ER_PROP_ENABLE_EMOJI_COMPLETION:
		adw_entry_row_set_enable_emoji_completion(self,
							  g_value_get_boolean(value));
		break;
	case ER_PROP_ATTRIBUTES:
		adw_entry_row_set_attributes(self, g_value_get_pointer(value)); break;
	case ER_PROP_ACTIVATES_DEFAULT:
		adw_entry_row_set_activates_default(self, g_value_get_boolean(value)); break;
	case ER_PROP_MAX_LENGTH:
		adw_entry_row_set_max_length(self, g_value_get_int(value)); break;
	case ER_PROP_TEXT:
		gtk_editable_set_text(GTK_EDITABLE(priv->entry),
				      g_value_get_string(value)); break;
	case ER_PROP_EDITABLE:
		gtk_editable_set_editable(GTK_EDITABLE(priv->entry),
					  g_value_get_boolean(value)); break;
	case ER_PROP_WIDTH_CHARS:
		gtk_editable_set_width_chars(GTK_EDITABLE(priv->entry),
					     g_value_get_int(value)); break;
	case ER_PROP_MAX_WIDTH_CHARS:
		gtk_editable_set_max_width_chars(GTK_EDITABLE(priv->entry),
						  g_value_get_int(value)); break;
	case ER_PROP_XALIGN:
		gtk_editable_set_alignment(GTK_EDITABLE(priv->entry),
					   g_value_get_float(value)); break;
	case ER_PROP_ENABLE_UNDO:
		gtk_editable_set_enable_undo(GTK_EDITABLE(priv->entry),
					     g_value_get_boolean(value)); break;
	case ER_PROP_INPUT_INTERCEPTOR:
		gtk_editable_set_input_interceptor(GTK_EDITABLE(priv->entry),
						   g_value_get_object(value)); break;
	case ER_PROP_ACTION_NAME:
		entry_row_set_action_name_common(self, g_value_get_string(value)); break;
	case ER_PROP_ACTION_TARGET: {
		GVariant *v = g_value_get_boxed(value);
		if (priv->action_target == v)
			break;
		if (v)
			g_variant_ref_sink(v);
		if (priv->action_target)
			g_variant_unref(priv->action_target);
		priv->action_target = v;
		g_object_notify_by_pspec(object, er_props[ER_PROP_ACTION_TARGET]);
		break;
	}
	default: G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec); break;
	}
}

static void adw_entry_row_dispose(GObject *object)
{
	AdwEntryRow *self = ADW_ENTRY_ROW(object);
	AdwEntryRowPrivate *priv = er_priv(self);
	action_free_fields(&priv->action_name, &priv->action_target);
	priv->root_box = NULL;
	priv->title_label = NULL;
	priv->row_box = NULL;
	priv->prefix_box = NULL;
	priv->suffix_box = NULL;
	priv->entry = NULL;
	priv->apply_button = NULL;
	G_OBJECT_CLASS(adw_entry_row_parent_class)->dispose(object);
}

static void adw_entry_row_class_init(AdwEntryRowClass *klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS(klass);
	GtkWidgetClass *widget_class = GTK_WIDGET_CLASS(klass);
	object_class->get_property = adw_entry_row_get_property;
	object_class->set_property = adw_entry_row_set_property;
	object_class->dispose = adw_entry_row_dispose;
	widget_class->pointer_press = entry_row_pointer_press;
	widget_class->pointer_release = entry_row_pointer_release;

	er_props[ER_PROP_SHOW_APPLY_BUTTON] = g_param_spec_boolean(
		"show-apply-button", "Show apply button", "Show apply button", FALSE,
		G_PARAM_READWRITE);
	er_props[ER_PROP_INPUT_HINTS] = g_param_spec_int(
		"input-hints", "Input hints", "Input hints", 0, G_MAXINT,
		GTK_INPUT_HINT_NONE, G_PARAM_READWRITE);
	er_props[ER_PROP_INPUT_PURPOSE] = g_param_spec_int(
		"input-purpose", "Input purpose", "Input purpose", 0, G_MAXINT,
		GTK_INPUT_PURPOSE_FREE_FORM, G_PARAM_READWRITE);
	er_props[ER_PROP_ENABLE_EMOJI_COMPLETION] = g_param_spec_boolean(
		"enable-emoji-completion", "Enable emoji completion",
		"Enable emoji completion", FALSE, G_PARAM_READWRITE);
	er_props[ER_PROP_ATTRIBUTES] = g_param_spec_pointer(
		"attributes", "Attributes", "Pango attributes", G_PARAM_READWRITE);
	er_props[ER_PROP_ACTIVATES_DEFAULT] = g_param_spec_boolean(
		"activates-default", "Activates default", "Activates default", FALSE,
		G_PARAM_READWRITE);
	er_props[ER_PROP_MAX_LENGTH] = g_param_spec_int(
		"max-length", "Max length", "Max length", 0, G_MAXINT, 0,
		G_PARAM_READWRITE);
	er_props[ER_PROP_TEXT_LENGTH] = g_param_spec_uint(
		"text-length", "Text length", "Text length", 0, G_MAXUINT, 0,
		G_PARAM_READABLE);
	er_props[ER_PROP_TEXT] = g_param_spec_string(
		"text", "Text", "Text", "", G_PARAM_READWRITE);
	er_props[ER_PROP_EDITABLE] = g_param_spec_boolean(
		"editable", "Editable", "Editable", TRUE, G_PARAM_READWRITE);
	er_props[ER_PROP_WIDTH_CHARS] = g_param_spec_int(
		"width-chars", "Width chars", "Width chars", -1, 1000, -1,
		G_PARAM_READWRITE);
	er_props[ER_PROP_MAX_WIDTH_CHARS] = g_param_spec_int(
		"max-width-chars", "Max width chars", "Max width chars", -1, 1000, -1,
		G_PARAM_READWRITE);
	er_props[ER_PROP_XALIGN] = g_param_spec_float(
		"xalign", "X align", "X align", 0.0f, 1.0f, 0.0f, G_PARAM_READWRITE);
	er_props[ER_PROP_CURSOR_POSITION] = g_param_spec_int(
		"cursor-position", "Cursor position", "Cursor position", 0, G_MAXINT, 0,
		G_PARAM_READABLE);
	er_props[ER_PROP_SELECTION_BOUND] = g_param_spec_int(
		"selection-bound", "Selection bound", "Selection bound", 0, G_MAXINT, 0,
		G_PARAM_READABLE);
	er_props[ER_PROP_COMPLETE_TEXT] = g_param_spec_string(
		"complete-text", "Complete text", "Complete text", "", G_PARAM_READABLE);
	er_props[ER_PROP_ENABLE_UNDO] = g_param_spec_boolean(
		"enable-undo", "Enable undo", "Enable undo", FALSE, G_PARAM_READWRITE);
	er_props[ER_PROP_INPUT_INTERCEPTOR] = g_param_spec_object(
		"input-interceptor", "Input interceptor", "Input interceptor",
		GTK_TYPE_WIDGET, G_PARAM_READWRITE);
	er_props[ER_PROP_ACTION_NAME] = g_param_spec_string(
		"action-name", "Action name", "Action name", NULL, G_PARAM_READWRITE);
	er_props[ER_PROP_ACTION_TARGET] = g_param_spec_boxed(
		"action-target", "Action target", "Action target",
		dtk_variant_boxed_get_type(), G_PARAM_READWRITE);
	g_object_class_install_properties(object_class, N_ER_PROPS, er_props);

	er_signals[ER_SIG_APPLY] = g_signal_new(
		"apply", ADW_TYPE_ENTRY_ROW, G_SIGNAL_RUN_LAST, 0, NULL, NULL, NULL,
		G_TYPE_NONE, 0);
	er_signals[ER_SIG_ENTRY_ACTIVATED] = g_signal_new(
		"entry-activated", ADW_TYPE_ENTRY_ROW, G_SIGNAL_RUN_LAST, 0, NULL, NULL,
		NULL, G_TYPE_NONE, 0);
	er_signals[ER_SIG_CHANGED] = g_signal_new(
		"changed", ADW_TYPE_ENTRY_ROW, G_SIGNAL_RUN_LAST, 0, NULL, NULL, NULL,
		G_TYPE_NONE, 0);
	/* Register actionable interface via G_IMPLEMENT_INTERFACE-like hook. */
}

static void adw_entry_row_init(AdwEntryRow *self)
{
	AdwEntryRowPrivate *priv = er_priv(self);
	gtk_widget_add_css_class(GTK_WIDGET(self), "entry-row");
	gtk_widget_set_can_focus(GTK_WIDGET(self), FALSE);
	gtk_list_box_row_set_selectable(GTK_LIST_BOX_ROW(self), FALSE);
	gtk_list_box_row_set_activatable(GTK_LIST_BOX_ROW(self), FALSE);

	priv->root_box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 2);
	gtk_widget_add_css_class(priv->root_box, "entry-row-box");
	gtk_widget_set_valign(priv->root_box, GTK_ALIGN_CENTER);

	priv->title_label = dtk_adw_label_new("", "entry-row-title");
	gtk_label_set_xalign(GTK_LABEL(priv->title_label), 0.0f);
	gtk_widget_set_visible(priv->title_label, FALSE);
	gtk_box_append(GTK_BOX(priv->root_box), priv->title_label);

	priv->row_box = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
	gtk_widget_set_valign(priv->row_box, GTK_ALIGN_CENTER);
	gtk_box_append(GTK_BOX(priv->root_box), priv->row_box);

	priv->prefix_box = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
	gtk_widget_set_valign(priv->prefix_box, GTK_ALIGN_CENTER);
	gtk_widget_set_visible(priv->prefix_box, FALSE);
	gtk_box_append(GTK_BOX(priv->row_box), priv->prefix_box);

	priv->entry = gtk_entry_new();
	gtk_entry_set_has_frame(GTK_ENTRY(priv->entry), FALSE);
	gtk_widget_set_hexpand(priv->entry, TRUE);
	gtk_widget_set_valign(priv->entry, GTK_ALIGN_CENTER);
	gtk_widget_add_css_class(priv->entry, "entry-row-entry");
	gtk_box_append(GTK_BOX(priv->row_box), priv->entry);

	priv->suffix_box = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
	gtk_widget_set_valign(priv->suffix_box, GTK_ALIGN_CENTER);
	gtk_widget_set_visible(priv->suffix_box, FALSE);
	gtk_box_append(GTK_BOX(priv->row_box), priv->suffix_box);

	priv->apply_button = gtk_button_new_with_label("Apply");
	gtk_widget_add_css_class(priv->apply_button, "flat");
	gtk_widget_add_css_class(priv->apply_button, "apply-button");
	gtk_widget_set_valign(priv->apply_button, GTK_ALIGN_CENTER);
	gtk_widget_set_visible(priv->apply_button, FALSE);
	gtk_box_append(GTK_BOX(priv->row_box), priv->apply_button);
	g_signal_connect(priv->apply_button, "clicked",
			 G_CALLBACK(entry_row_apply_clicked), self);

	gtk_list_box_row_set_child(GTK_LIST_BOX_ROW(self), priv->root_box);
	g_signal_connect(self, "notify::title", G_CALLBACK(entry_row_notify_title), NULL);
	g_signal_connect(self, "notify::use-markup",
			 G_CALLBACK(entry_row_notify_title), NULL);
	g_signal_connect(priv->entry, "changed", G_CALLBACK(entry_row_changed_cb), self);
	g_signal_connect(priv->entry, "notify::cursor-position",
			 G_CALLBACK(entry_row_notify_position), self);
	g_signal_connect(priv->entry, "notify::selection-bound",
			 G_CALLBACK(entry_row_notify_position), self);
	g_signal_connect(priv->entry, "notify::complete-text",
			 G_CALLBACK(entry_row_notify_position), self);
	g_signal_connect(priv->entry, "activate",
			 G_CALLBACK(entry_row_entry_activate), self);
	entry_row_update_title(self);
}

GtkWidget *adw_entry_row_new(void)
{
	return g_object_new(ADW_TYPE_ENTRY_ROW, NULL);
}

void adw_entry_row_add_prefix(AdwEntryRow *self, GtkWidget *widget)
{
	g_return_if_fail(ADW_IS_ENTRY_ROW(self));
	g_return_if_fail(GTK_IS_WIDGET(widget));
	if (gtk_widget_get_parent(widget))
		return;
	gtk_widget_set_valign(widget, GTK_ALIGN_CENTER);
	gtk_box_append(GTK_BOX(er_priv(self)->prefix_box), widget);
	gtk_widget_set_visible(er_priv(self)->prefix_box, TRUE);
	dtk_adw_queue_update(GTK_WIDGET(self));
}

void adw_entry_row_add_suffix(AdwEntryRow *self, GtkWidget *widget)
{
	g_return_if_fail(ADW_IS_ENTRY_ROW(self));
	g_return_if_fail(GTK_IS_WIDGET(widget));
	if (gtk_widget_get_parent(widget))
		return;
	gtk_widget_set_valign(widget, GTK_ALIGN_CENTER);
	gtk_box_append(GTK_BOX(er_priv(self)->suffix_box), widget);
	gtk_widget_set_visible(er_priv(self)->suffix_box, TRUE);
	dtk_adw_queue_update(GTK_WIDGET(self));
}

void adw_entry_row_remove(AdwEntryRow *self, GtkWidget *widget)
{
	g_return_if_fail(ADW_IS_ENTRY_ROW(self));
	g_return_if_fail(GTK_IS_WIDGET(widget));
	GtkWidget *parent = gtk_widget_get_parent(widget);
	if (parent && GTK_IS_BOX(parent))
		gtk_box_remove(GTK_BOX(parent), widget);
}

gboolean adw_entry_row_get_show_apply_button(AdwEntryRow *self)
{
	g_return_val_if_fail(ADW_IS_ENTRY_ROW(self), FALSE);
	return er_priv(self)->show_apply_button;
}
void adw_entry_row_set_show_apply_button(AdwEntryRow *self, gboolean show)
{
	g_return_if_fail(ADW_IS_ENTRY_ROW(self));
	AdwEntryRowPrivate *priv = er_priv(self);
	show = show != FALSE;
	if (priv->show_apply_button == show)
		return;
	priv->show_apply_button = show;
	entry_row_update_apply(self);
	g_object_notify_by_pspec(G_OBJECT(self), er_props[ER_PROP_SHOW_APPLY_BUTTON]);
}
GtkInputHints adw_entry_row_get_input_hints(AdwEntryRow *self)
{
	g_return_val_if_fail(ADW_IS_ENTRY_ROW(self), GTK_INPUT_HINT_NONE);
	return er_priv(self)->input_hints;
}
void adw_entry_row_set_input_hints(AdwEntryRow *self, GtkInputHints hints)
{
	g_return_if_fail(ADW_IS_ENTRY_ROW(self));
	AdwEntryRowPrivate *priv = er_priv(self);
	if (priv->input_hints == hints)
		return;
	priv->input_hints = hints;
	g_object_notify_by_pspec(G_OBJECT(self), er_props[ER_PROP_INPUT_HINTS]);
}
GtkInputPurpose adw_entry_row_get_input_purpose(AdwEntryRow *self)
{
	g_return_val_if_fail(ADW_IS_ENTRY_ROW(self), GTK_INPUT_PURPOSE_FREE_FORM);
	return er_priv(self)->input_purpose;
}
void adw_entry_row_set_input_purpose(AdwEntryRow *self, GtkInputPurpose purpose)
{
	g_return_if_fail(ADW_IS_ENTRY_ROW(self));
	AdwEntryRowPrivate *priv = er_priv(self);
	if (priv->input_purpose == purpose)
		return;
	priv->input_purpose = purpose;
	g_object_notify_by_pspec(G_OBJECT(self), er_props[ER_PROP_INPUT_PURPOSE]);
}
gboolean adw_entry_row_get_enable_emoji_completion(AdwEntryRow *self)
{
	g_return_val_if_fail(ADW_IS_ENTRY_ROW(self), FALSE);
	return er_priv(self)->enable_emoji_completion;
}
void adw_entry_row_set_enable_emoji_completion(AdwEntryRow *self, gboolean enable)
{
	g_return_if_fail(ADW_IS_ENTRY_ROW(self));
	AdwEntryRowPrivate *priv = er_priv(self);
	enable = enable != FALSE;
	if (priv->enable_emoji_completion == enable)
		return;
	priv->enable_emoji_completion = enable;
	g_object_notify_by_pspec(G_OBJECT(self), er_props[ER_PROP_ENABLE_EMOJI_COMPLETION]);
}
PangoAttrList *adw_entry_row_get_attributes(AdwEntryRow *self)
{
	g_return_val_if_fail(ADW_IS_ENTRY_ROW(self), NULL);
	return er_priv(self)->attributes;
}
void adw_entry_row_set_attributes(AdwEntryRow *self, PangoAttrList *attributes)
{
	g_return_if_fail(ADW_IS_ENTRY_ROW(self));
	AdwEntryRowPrivate *priv = er_priv(self);
	if (priv->attributes == attributes)
		return;
	priv->attributes = attributes;
	g_object_notify_by_pspec(G_OBJECT(self), er_props[ER_PROP_ATTRIBUTES]);
}
gboolean adw_entry_row_get_activates_default(AdwEntryRow *self)
{
	g_return_val_if_fail(ADW_IS_ENTRY_ROW(self), FALSE);
	return er_priv(self)->activates_default;
}
void adw_entry_row_set_activates_default(AdwEntryRow *self, gboolean activates)
{
	g_return_if_fail(ADW_IS_ENTRY_ROW(self));
	AdwEntryRowPrivate *priv = er_priv(self);
	activates = activates != FALSE;
	if (priv->activates_default == activates)
		return;
	priv->activates_default = activates;
	g_object_notify_by_pspec(G_OBJECT(self), er_props[ER_PROP_ACTIVATES_DEFAULT]);
}
guint adw_entry_row_get_text_length(AdwEntryRow *self)
{
	g_return_val_if_fail(ADW_IS_ENTRY_ROW(self), 0);
	const char *text = gtk_editable_get_text(GTK_EDITABLE(er_priv(self)->entry));
	return text ? (guint)strlen(text) : 0;
}
int adw_entry_row_get_max_length(AdwEntryRow *self)
{
	g_return_val_if_fail(ADW_IS_ENTRY_ROW(self), 0);
	return er_priv(self)->max_length;
}
void adw_entry_row_set_max_length(AdwEntryRow *self, int max_length)
{
	g_return_if_fail(ADW_IS_ENTRY_ROW(self));
	if (max_length < 0)
		max_length = 0;
	AdwEntryRowPrivate *priv = er_priv(self);
	if (priv->max_length == max_length)
		return;
	priv->max_length = max_length;
	gtk_entry_set_max_length(GTK_ENTRY(priv->entry), max_length);
	g_object_notify_by_pspec(G_OBJECT(self), er_props[ER_PROP_MAX_LENGTH]);
}
gboolean adw_entry_row_grab_focus_without_selecting(AdwEntryRow *self)
{
	g_return_val_if_fail(ADW_IS_ENTRY_ROW(self), FALSE);
	AdwEntryRowPrivate *priv = er_priv(self);
	if (!gtk_widget_is_sensitive(GTK_WIDGET(self)) ||
	    !gtk_widget_get_visible(GTK_WIDGET(self)))
		return FALSE;
	gboolean res = gtk_widget_grab_focus(priv->entry);
	const char *text = gtk_editable_get_text(GTK_EDITABLE(priv->entry));
	gtk_editable_select_region(GTK_EDITABLE(priv->entry),
				   text ? (int)strlen(text) : 0,
				   text ? (int)strlen(text) : 0);
	return res;
}

/* ================================================================== */
/* AdwPasswordEntryRow                                                */
/* ================================================================== */

typedef struct {
	GtkWidget *visibility_button;
	gboolean visible_text;
} AdwPasswordEntryRowPrivate;

struct _AdwPasswordEntryRow {
	AdwEntryRow parent_instance;
};

G_DEFINE_FINAL_TYPE_WITH_PRIVATE(AdwPasswordEntryRow, adw_password_entry_row,
				 ADW_TYPE_ENTRY_ROW)

static void password_toggle_clicked(GtkButton *button, gpointer data)
{
	(void)button;
	AdwPasswordEntryRow *self = ADW_PASSWORD_ENTRY_ROW(data);
	AdwPasswordEntryRowPrivate *priv =
		g_type_instance_get_private((GTypeInstance *)self,
					    ADW_TYPE_PASSWORD_ENTRY_ROW);
	GtkWidget *entry = dtk_adw_entry_row_get_entry(ADW_ENTRY_ROW(self));
	priv->visible_text = !priv->visible_text;
	if (entry)
		gtk_entry_set_visibility(GTK_ENTRY(entry), priv->visible_text);
	gtk_button_set_label(button, priv->visible_text ? "Hide" : "Show");
}

static void adw_password_entry_row_class_init(AdwPasswordEntryRowClass *klass)
{
	(void)klass;
}

static void adw_password_entry_row_init(AdwPasswordEntryRow *self)
{
	AdwPasswordEntryRowPrivate *priv =
		g_type_instance_get_private((GTypeInstance *)self,
					    ADW_TYPE_PASSWORD_ENTRY_ROW);
	gtk_widget_add_css_class(GTK_WIDGET(self), "password-entry-row");
	GtkWidget *entry = dtk_adw_entry_row_get_entry(ADW_ENTRY_ROW(self));
	if (entry) {
		gtk_entry_set_visibility(GTK_ENTRY(entry), FALSE);
	}
	priv->visibility_button = gtk_button_new_with_label("Show");
	gtk_widget_add_css_class(priv->visibility_button, "flat");
	gtk_widget_add_css_class(priv->visibility_button, "password-visibility-button");
	adw_entry_row_set_input_purpose(ADW_ENTRY_ROW(self), GTK_INPUT_PURPOSE_PASSWORD);
	adw_entry_row_add_suffix(ADW_ENTRY_ROW(self), priv->visibility_button);
	g_signal_connect(priv->visibility_button, "clicked",
			 G_CALLBACK(password_toggle_clicked), self);
}

GtkWidget *adw_password_entry_row_new(void)
{
	return g_object_new(ADW_TYPE_PASSWORD_ENTRY_ROW, NULL);
}

/* ================================================================== */
/* AdwSwitchRow                                                       */
/* ================================================================== */

typedef struct {
	GtkWidget *switch_widget;
} AdwSwitchRowPrivate;

struct _AdwSwitchRow {
	AdwActionRow parent_instance;
};

G_DEFINE_FINAL_TYPE_WITH_PRIVATE(AdwSwitchRow, adw_switch_row, ADW_TYPE_ACTION_ROW)

enum {
	SR_PROP_0 = 4600,
	SR_PROP_ACTIVE,
	N_SR_PROPS
};
static GParamSpec *sr_props[N_SR_PROPS];

static AdwSwitchRowPrivate *sr_priv(AdwSwitchRow *self)
{
	return g_type_instance_get_private((GTypeInstance *)self, ADW_TYPE_SWITCH_ROW);
}

static void switch_row_notify_active(GObject *sw, GParamSpec *pspec, gpointer data)
{
	(void)pspec;
	AdwSwitchRow *self = ADW_SWITCH_ROW(data);
	g_object_notify_by_pspec(G_OBJECT(self), sr_props[SR_PROP_ACTIVE]);
	(void)sw;
}

static void adw_switch_row_get_property(GObject *object, guint prop_id, GValue *value,
					GParamSpec *pspec)
{
	(void)pspec;
	AdwSwitchRow *self = ADW_SWITCH_ROW(object);
	if (prop_id == SR_PROP_ACTIVE)
		g_value_set_boolean(value, adw_switch_row_get_active(self));
	else
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
}
static void adw_switch_row_set_property(GObject *object, guint prop_id, const GValue *value,
					GParamSpec *pspec)
{
	(void)pspec;
	(void)pspec;
	AdwSwitchRow *self = ADW_SWITCH_ROW(object);
	if (prop_id == SR_PROP_ACTIVE)
		adw_switch_row_set_active(self, g_value_get_boolean(value));
	else
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
}
static void adw_switch_row_class_init(AdwSwitchRowClass *klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS(klass);
	object_class->get_property = adw_switch_row_get_property;
	object_class->set_property = adw_switch_row_set_property;
	sr_props[SR_PROP_ACTIVE] = g_param_spec_boolean(
		"active", "Active", "Whether the switch is active", FALSE,
		G_PARAM_READWRITE);
	g_object_class_install_properties(object_class, N_SR_PROPS, sr_props);
}
static void adw_switch_row_init(AdwSwitchRow *self)
{
	AdwSwitchRowPrivate *priv = sr_priv(self);
	gtk_widget_add_css_class(GTK_WIDGET(self), "switch-row");
	priv->switch_widget = gtk_switch_new();
	gtk_widget_add_css_class(priv->switch_widget, "switch-row-switch");
	gtk_widget_set_valign(priv->switch_widget, GTK_ALIGN_CENTER);
	adw_action_row_add_suffix(ADW_ACTION_ROW(self), priv->switch_widget);
	adw_action_row_set_activatable_widget(ADW_ACTION_ROW(self), priv->switch_widget);
	g_signal_connect(priv->switch_widget, "notify::active",
			 G_CALLBACK(switch_row_notify_active), self);
}

GtkWidget *adw_switch_row_new(void)
{
	return g_object_new(ADW_TYPE_SWITCH_ROW, NULL);
}
gboolean adw_switch_row_get_active(AdwSwitchRow *self)
{
	g_return_val_if_fail(ADW_IS_SWITCH_ROW(self), FALSE);
	return gtk_switch_get_active(GTK_SWITCH(sr_priv(self)->switch_widget));
}
void adw_switch_row_set_active(AdwSwitchRow *self, gboolean is_active)
{
	g_return_if_fail(ADW_IS_SWITCH_ROW(self));
	gtk_switch_set_active(GTK_SWITCH(sr_priv(self)->switch_widget),
			      is_active != FALSE);
}

/* ================================================================== */
/* AdwSpinRow                                                         */
/* ================================================================== */

typedef struct {
	GtkWidget *spin_button;
} AdwSpinRowPrivate;

struct _AdwSpinRow {
	AdwActionRow parent_instance;
};

G_DEFINE_FINAL_TYPE_WITH_CODE(AdwSpinRow, adw_spin_row, ADW_TYPE_ACTION_ROW,
			      G_ADD_PRIVATE(AdwSpinRow)
			      G_IMPLEMENT_INTERFACE(GTK_TYPE_EDITABLE,
						    editable_row_iface_init))

enum {
	SPINR_PROP_0 = 4800,
	SPINR_PROP_ADJUSTMENT,
	SPINR_PROP_CLIMB_RATE,
	SPINR_PROP_DIGITS,
	SPINR_PROP_NUMERIC,
	SPINR_PROP_SNAP_TO_TICKS,
	SPINR_PROP_UPDATE_POLICY,
	SPINR_PROP_VALUE,
	SPINR_PROP_WRAP,
	SPINR_PROP_TEXT,
	SPINR_PROP_EDITABLE,
	SPINR_PROP_WIDTH_CHARS,
	SPINR_PROP_MAX_WIDTH_CHARS,
	SPINR_PROP_XALIGN,
	SPINR_PROP_ENABLE_UNDO,
	SPINR_PROP_INPUT_INTERCEPTOR,
	SPINR_PROP_CURSOR_POSITION,
	SPINR_PROP_SELECTION_BOUND,
	SPINR_PROP_COMPLETE_TEXT,
	N_SPINR_PROPS
};
enum {
	SPINR_SIG_INPUT,
	SPINR_SIG_OUTPUT,
	SPINR_SIG_WRAPPED,
	N_SPINR_SIGNALS
};
static GParamSpec *spinr_props[N_SPINR_PROPS];
static guint spinr_signals[N_SPINR_SIGNALS];

static AdwSpinRowPrivate *spinr_priv(AdwSpinRow *self)
{
	return g_type_instance_get_private((GTypeInstance *)self, ADW_TYPE_SPIN_ROW);
}

static GtkSpinButton *spinr_button(AdwSpinRow *self)
{
	return GTK_SPIN_BUTTON(spinr_priv(self)->spin_button);
}

static void spin_row_notify_value(GObject *obj, GParamSpec *pspec, gpointer data)
{
	(void)obj; (void)pspec;
	g_object_notify_by_pspec(G_OBJECT(data), spinr_props[SPINR_PROP_VALUE]);
}
static void spin_row_notify_text(GObject *obj, GParamSpec *pspec, gpointer data)
{
	(void)obj; (void)pspec;
	g_object_notify_by_pspec(G_OBJECT(data), spinr_props[SPINR_PROP_TEXT]);
}
static void spin_row_notify_position(GObject *obj, GParamSpec *pspec, gpointer data)
{
	(void)obj;
	GObject *self = G_OBJECT(data);
	if (!pspec)
		return;
	if (g_strcmp0(pspec->name, "cursor-position") == 0)
		g_object_notify_by_pspec(self, spinr_props[SPINR_PROP_CURSOR_POSITION]);
	else if (g_strcmp0(pspec->name, "selection-bound") == 0)
		g_object_notify_by_pspec(self, spinr_props[SPINR_PROP_SELECTION_BOUND]);
	else if (g_strcmp0(pspec->name, "complete-text") == 0)
		g_object_notify_by_pspec(self, spinr_props[SPINR_PROP_COMPLETE_TEXT]);
}

static gint spin_row_input_forward(GtkSpinButton *spin, gpointer new_value, gpointer data)
{
	(void)spin;
	AdwSpinRow *self = ADW_SPIN_ROW(data);
	gint ret = FALSE;
	if (g_signal_has_handler_pending(self, spinr_signals[SPINR_SIG_INPUT], 0, TRUE))
		g_signal_emit(self, spinr_signals[SPINR_SIG_INPUT], 0, new_value, &ret);
	return ret;
}
static gboolean spin_row_output_forward(GtkSpinButton *spin, gpointer data)
{
	(void)spin;
	AdwSpinRow *self = ADW_SPIN_ROW(data);
	gboolean ret = FALSE;
	if (g_signal_has_handler_pending(self, spinr_signals[SPINR_SIG_OUTPUT], 0, TRUE))
		g_signal_emit(self, spinr_signals[SPINR_SIG_OUTPUT], 0, &ret);
	return ret;
}
static void spin_row_wrapped_forward(GtkSpinButton *spin, gpointer data)
{
	(void)spin;
	g_signal_emit(data, spinr_signals[SPINR_SIG_WRAPPED], 0);
}

static void adw_spin_row_get_property(GObject *object, guint prop_id, GValue *value,
				      GParamSpec *pspec)
{
	(void)pspec;
	AdwSpinRow *self = ADW_SPIN_ROW(object);
	GtkSpinButton *spin = spinr_button(self);
	switch (prop_id) {
	case SPINR_PROP_ADJUSTMENT:
		g_value_set_object(value, gtk_spin_button_get_adjustment(spin)); break;
	case SPINR_PROP_CLIMB_RATE:
		g_value_set_double(value, gtk_spin_button_get_climb_rate(spin)); break;
	case SPINR_PROP_DIGITS:
		g_value_set_uint(value, gtk_spin_button_get_digits(spin)); break;
	case SPINR_PROP_NUMERIC:
		g_value_set_boolean(value, gtk_spin_button_get_numeric(spin)); break;
	case SPINR_PROP_SNAP_TO_TICKS:
		g_value_set_boolean(value, gtk_spin_button_get_snap_to_ticks(spin)); break;
	case SPINR_PROP_UPDATE_POLICY:
		g_value_set_int(value, (int)gtk_spin_button_get_update_policy(spin)); break;
	case SPINR_PROP_VALUE:
		g_value_set_double(value, gtk_spin_button_get_value(spin)); break;
	case SPINR_PROP_WRAP:
		g_value_set_boolean(value, gtk_spin_button_get_wrap(spin)); break;
	case SPINR_PROP_TEXT:
		g_value_set_string(value, gtk_editable_get_text(GTK_EDITABLE(spin))); break;
	case SPINR_PROP_EDITABLE:
		g_value_set_boolean(value, gtk_editable_get_editable(GTK_EDITABLE(spin))); break;
	case SPINR_PROP_WIDTH_CHARS:
		g_value_set_int(value, gtk_editable_get_width_chars(GTK_EDITABLE(spin))); break;
	case SPINR_PROP_MAX_WIDTH_CHARS:
		g_value_set_int(value,
				gtk_editable_get_max_width_chars(GTK_EDITABLE(spin))); break;
	case SPINR_PROP_XALIGN:
		g_value_set_float(value, gtk_editable_get_alignment(GTK_EDITABLE(spin))); break;
	case SPINR_PROP_ENABLE_UNDO:
		g_value_set_boolean(value, gtk_editable_get_enable_undo(GTK_EDITABLE(spin))); break;
	case SPINR_PROP_INPUT_INTERCEPTOR:
		g_value_set_object(value, gtk_editable_get_input_interceptor(GTK_EDITABLE(spin))); break;
	case SPINR_PROP_CURSOR_POSITION: {
		int start = 0, end = 0;
		gtk_editable_get_selection_bounds(GTK_EDITABLE(spin), &start, &end);
		g_value_set_int(value, end);
		break;
	}
	case SPINR_PROP_SELECTION_BOUND: {
		int start = 0, end = 0;
		gtk_editable_get_selection_bounds(GTK_EDITABLE(spin), &start, &end);
		g_value_set_int(value, start);
		break;
	}
	case SPINR_PROP_COMPLETE_TEXT: {
		char *t = gtk_editable_get_complete_text(GTK_EDITABLE(spin));
		g_value_take_string(value, t);
		break;
	}
	default: G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec); break;
	}
}

static void adw_spin_row_set_property(GObject *object, guint prop_id, const GValue *value,
				      GParamSpec *pspec)
{
	(void)pspec;
	AdwSpinRow *self = ADW_SPIN_ROW(object);
	GtkSpinButton *spin = spinr_button(self);
	switch (prop_id) {
	case SPINR_PROP_ADJUSTMENT:
		adw_spin_row_set_adjustment(self, g_value_get_object(value)); break;
	case SPINR_PROP_CLIMB_RATE:
		adw_spin_row_set_climb_rate(self, g_value_get_double(value)); break;
	case SPINR_PROP_DIGITS:
		adw_spin_row_set_digits(self, g_value_get_uint(value)); break;
	case SPINR_PROP_NUMERIC:
		adw_spin_row_set_numeric(self, g_value_get_boolean(value)); break;
	case SPINR_PROP_SNAP_TO_TICKS:
		adw_spin_row_set_snap_to_ticks(self, g_value_get_boolean(value)); break;
	case SPINR_PROP_UPDATE_POLICY:
		adw_spin_row_set_update_policy(self, g_value_get_int(value)); break;
	case SPINR_PROP_VALUE:
		adw_spin_row_set_value(self, g_value_get_double(value)); break;
	case SPINR_PROP_WRAP:
		adw_spin_row_set_wrap(self, g_value_get_boolean(value)); break;
	case SPINR_PROP_TEXT:
		gtk_editable_set_text(GTK_EDITABLE(spin), g_value_get_string(value)); break;
	case SPINR_PROP_EDITABLE:
		gtk_editable_set_editable(GTK_EDITABLE(spin), g_value_get_boolean(value)); break;
	case SPINR_PROP_WIDTH_CHARS:
		gtk_editable_set_width_chars(GTK_EDITABLE(spin), g_value_get_int(value)); break;
	case SPINR_PROP_MAX_WIDTH_CHARS:
		gtk_editable_set_max_width_chars(GTK_EDITABLE(spin),
						 g_value_get_int(value)); break;
	case SPINR_PROP_XALIGN:
		gtk_editable_set_alignment(GTK_EDITABLE(spin), g_value_get_float(value)); break;
	case SPINR_PROP_ENABLE_UNDO:
		gtk_editable_set_enable_undo(GTK_EDITABLE(spin),
					     g_value_get_boolean(value)); break;
	case SPINR_PROP_INPUT_INTERCEPTOR:
		gtk_editable_set_input_interceptor(GTK_EDITABLE(spin),
						   g_value_get_object(value)); break;
	default: G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec); break;
	}
}

static void adw_spin_row_dispose(GObject *object)
{
	AdwSpinRow *self = ADW_SPIN_ROW(object);
	spinr_priv(self)->spin_button = NULL;
	G_OBJECT_CLASS(adw_spin_row_parent_class)->dispose(object);
}

static void adw_spin_row_class_init(AdwSpinRowClass *klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS(klass);
	object_class->get_property = adw_spin_row_get_property;
	object_class->set_property = adw_spin_row_set_property;
	object_class->dispose = adw_spin_row_dispose;

	spinr_props[SPINR_PROP_ADJUSTMENT] = g_param_spec_object(
		"adjustment", "Adjustment", "Adjustment", GTK_TYPE_ADJUSTMENT,
		G_PARAM_READWRITE);
	spinr_props[SPINR_PROP_CLIMB_RATE] = g_param_spec_double(
		"climb-rate", "Climb rate", "Climb rate", 0.0, DBL_MAX, 0.0,
		G_PARAM_READWRITE);
	spinr_props[SPINR_PROP_DIGITS] = g_param_spec_uint(
		"digits", "Digits", "Digits", 0, 20, 0, G_PARAM_READWRITE);
	spinr_props[SPINR_PROP_NUMERIC] = g_param_spec_boolean(
		"numeric", "Numeric", "Numeric", FALSE, G_PARAM_READWRITE);
	spinr_props[SPINR_PROP_SNAP_TO_TICKS] = g_param_spec_boolean(
		"snap-to-ticks", "Snap to ticks", "Snap to ticks", FALSE,
		G_PARAM_READWRITE);
	spinr_props[SPINR_PROP_UPDATE_POLICY] = g_param_spec_int(
		"update-policy", "Update policy", "Update policy",
		GTK_UPDATE_ALWAYS, GTK_UPDATE_IF_VALID, GTK_UPDATE_ALWAYS,
		G_PARAM_READWRITE);
	spinr_props[SPINR_PROP_VALUE] = g_param_spec_double(
		"value", "Value", "Value", -DBL_MAX, DBL_MAX, 0.0,
		G_PARAM_READWRITE);
	spinr_props[SPINR_PROP_WRAP] = g_param_spec_boolean(
		"wrap", "Wrap", "Wrap", FALSE, G_PARAM_READWRITE);
	spinr_props[SPINR_PROP_TEXT] = g_param_spec_string(
		"text", "Text", "Text", "", G_PARAM_READWRITE);
	spinr_props[SPINR_PROP_EDITABLE] = g_param_spec_boolean(
		"editable", "Editable", "Editable", TRUE, G_PARAM_READWRITE);
	spinr_props[SPINR_PROP_WIDTH_CHARS] = g_param_spec_int(
		"width-chars", "Width chars", "Width chars", -1, 1000, -1,
		G_PARAM_READWRITE);
	spinr_props[SPINR_PROP_MAX_WIDTH_CHARS] = g_param_spec_int(
		"max-width-chars", "Max width chars", "Max width chars", -1, 1000, -1,
		G_PARAM_READWRITE);
	spinr_props[SPINR_PROP_XALIGN] = g_param_spec_float(
		"xalign", "X align", "X align", 0.0f, 1.0f, 0.0f, G_PARAM_READWRITE);
	spinr_props[SPINR_PROP_ENABLE_UNDO] = g_param_spec_boolean(
		"enable-undo", "Enable undo", "Enable undo", FALSE, G_PARAM_READWRITE);
	spinr_props[SPINR_PROP_INPUT_INTERCEPTOR] = g_param_spec_object(
		"input-interceptor", "Input interceptor", "Input interceptor",
		GTK_TYPE_WIDGET, G_PARAM_READWRITE);
	spinr_props[SPINR_PROP_CURSOR_POSITION] = g_param_spec_int(
		"cursor-position", "Cursor position", "Cursor position", 0, G_MAXINT, 0,
		G_PARAM_READABLE);
	spinr_props[SPINR_PROP_SELECTION_BOUND] = g_param_spec_int(
		"selection-bound", "Selection bound", "Selection bound", 0, G_MAXINT, 0,
		G_PARAM_READABLE);
	spinr_props[SPINR_PROP_COMPLETE_TEXT] = g_param_spec_string(
		"complete-text", "Complete text", "Complete text", "", G_PARAM_READABLE);
	g_object_class_install_properties(object_class, N_SPINR_PROPS, spinr_props);

	spinr_signals[SPINR_SIG_INPUT] = g_signal_new(
		"input", ADW_TYPE_SPIN_ROW, G_SIGNAL_RUN_LAST, 0, NULL, NULL, NULL,
		G_TYPE_INT, 1, G_TYPE_POINTER);
	spinr_signals[SPINR_SIG_OUTPUT] = g_signal_new(
		"output", ADW_TYPE_SPIN_ROW, G_SIGNAL_RUN_LAST, 0, NULL, NULL, NULL,
		G_TYPE_BOOLEAN, 0);
	spinr_signals[SPINR_SIG_WRAPPED] = g_signal_new(
		"wrapped", ADW_TYPE_SPIN_ROW, G_SIGNAL_RUN_LAST, 0, NULL, NULL, NULL,
		G_TYPE_NONE, 0);
}

static void adw_spin_row_init(AdwSpinRow *self)
{
	AdwSpinRowPrivate *priv = spinr_priv(self);
	gtk_widget_add_css_class(GTK_WIDGET(self), "spin-row");
	priv->spin_button = gtk_spin_button_new(NULL, 0.0, 0);
	gtk_widget_add_css_class(priv->spin_button, "spin-row-spin");
	gtk_widget_set_hexpand(priv->spin_button, TRUE);
	gtk_editable_set_width_chars(GTK_EDITABLE(priv->spin_button), 6);
	g_object_set_data(G_OBJECT(self), "dtk-adw-spin-button", priv->spin_button);
	adw_action_row_add_suffix(ADW_ACTION_ROW(self), priv->spin_button);
	g_signal_connect(priv->spin_button, "notify::value",
			 G_CALLBACK(spin_row_notify_value), self);
	g_signal_connect(priv->spin_button, "notify::text",
			 G_CALLBACK(spin_row_notify_text), self);
	g_signal_connect(priv->spin_button, "notify::cursor-position",
			 G_CALLBACK(spin_row_notify_position), self);
	g_signal_connect(priv->spin_button, "notify::selection-bound",
			 G_CALLBACK(spin_row_notify_position), self);
	g_signal_connect(priv->spin_button, "notify::complete-text",
			 G_CALLBACK(spin_row_notify_position), self);
	g_signal_connect(priv->spin_button, "input",
			 G_CALLBACK(spin_row_input_forward), self);
	g_signal_connect(priv->spin_button, "output",
			 G_CALLBACK(spin_row_output_forward), self);
	g_signal_connect(priv->spin_button, "wrapped",
			 G_CALLBACK(spin_row_wrapped_forward), self);
}

GtkWidget *adw_spin_row_new(GtkAdjustment *adjustment, double climb_rate, guint digits)
{
	AdwSpinRow *self = g_object_new(ADW_TYPE_SPIN_ROW, NULL);
	adw_spin_row_configure(self, adjustment, climb_rate, digits);
	return GTK_WIDGET(self);
}

GtkWidget *adw_spin_row_new_with_range(double min, double max, double step)
{
	GtkAdjustment *adj = gtk_adjustment_new(min, min, max, step, step * 10.0, 0.0);
	GtkWidget *row = adw_spin_row_new(adj, 0.0, 0);
	/* spin button keeps its own reference to the adjustment */
	g_object_unref(adj);
	return row;
}

void adw_spin_row_configure(AdwSpinRow *self, GtkAdjustment *adjustment,
			    double climb_rate, guint digits)
{
	g_return_if_fail(ADW_IS_SPIN_ROW(self));
	GtkSpinButton *spin = spinr_button(self);
	gtk_spin_button_configure(spin, adjustment, climb_rate, digits);
	g_object_notify_by_pspec(G_OBJECT(self), spinr_props[SPINR_PROP_ADJUSTMENT]);
	g_object_notify_by_pspec(G_OBJECT(self), spinr_props[SPINR_PROP_CLIMB_RATE]);
	g_object_notify_by_pspec(G_OBJECT(self), spinr_props[SPINR_PROP_DIGITS]);
	g_object_notify_by_pspec(G_OBJECT(self), spinr_props[SPINR_PROP_VALUE]);
}

GtkAdjustment *adw_spin_row_get_adjustment(AdwSpinRow *self)
{
	g_return_val_if_fail(ADW_IS_SPIN_ROW(self), NULL);
	return gtk_spin_button_get_adjustment(spinr_button(self));
}
void adw_spin_row_set_adjustment(AdwSpinRow *self, GtkAdjustment *adjustment)
{
	g_return_if_fail(ADW_IS_SPIN_ROW(self));
	gtk_spin_button_set_adjustment(spinr_button(self), adjustment);
	g_object_notify_by_pspec(G_OBJECT(self), spinr_props[SPINR_PROP_ADJUSTMENT]);
	g_object_notify_by_pspec(G_OBJECT(self), spinr_props[SPINR_PROP_VALUE]);
}
double adw_spin_row_get_climb_rate(AdwSpinRow *self)
{
	g_return_val_if_fail(ADW_IS_SPIN_ROW(self), 0.0);
	return gtk_spin_button_get_climb_rate(spinr_button(self));
}
void adw_spin_row_set_climb_rate(AdwSpinRow *self, double climb_rate)
{
	g_return_if_fail(ADW_IS_SPIN_ROW(self));
	gtk_spin_button_set_climb_rate(spinr_button(self), climb_rate);
	g_object_notify_by_pspec(G_OBJECT(self), spinr_props[SPINR_PROP_CLIMB_RATE]);
}
guint adw_spin_row_get_digits(AdwSpinRow *self)
{
	g_return_val_if_fail(ADW_IS_SPIN_ROW(self), 0);
	return gtk_spin_button_get_digits(spinr_button(self));
}
void adw_spin_row_set_digits(AdwSpinRow *self, guint digits)
{
	g_return_if_fail(ADW_IS_SPIN_ROW(self));
	gtk_spin_button_set_digits(spinr_button(self), digits);
	g_object_notify_by_pspec(G_OBJECT(self), spinr_props[SPINR_PROP_DIGITS]);
}
gboolean adw_spin_row_get_numeric(AdwSpinRow *self)
{
	g_return_val_if_fail(ADW_IS_SPIN_ROW(self), FALSE);
	return gtk_spin_button_get_numeric(spinr_button(self));
}
void adw_spin_row_set_numeric(AdwSpinRow *self, gboolean numeric)
{
	g_return_if_fail(ADW_IS_SPIN_ROW(self));
	gtk_spin_button_set_numeric(spinr_button(self), numeric);
	g_object_notify_by_pspec(G_OBJECT(self), spinr_props[SPINR_PROP_NUMERIC]);
}
gboolean adw_spin_row_get_snap_to_ticks(AdwSpinRow *self)
{
	g_return_val_if_fail(ADW_IS_SPIN_ROW(self), FALSE);
	return gtk_spin_button_get_snap_to_ticks(spinr_button(self));
}
void adw_spin_row_set_snap_to_ticks(AdwSpinRow *self, gboolean snap)
{
	g_return_if_fail(ADW_IS_SPIN_ROW(self));
	gtk_spin_button_set_snap_to_ticks(spinr_button(self), snap);
	g_object_notify_by_pspec(G_OBJECT(self), spinr_props[SPINR_PROP_SNAP_TO_TICKS]);
}
GtkSpinButtonUpdatePolicy adw_spin_row_get_update_policy(AdwSpinRow *self)
{
	g_return_val_if_fail(ADW_IS_SPIN_ROW(self), GTK_UPDATE_ALWAYS);
	return gtk_spin_button_get_update_policy(spinr_button(self));
}
void adw_spin_row_set_update_policy(AdwSpinRow *self, GtkSpinButtonUpdatePolicy policy)
{
	g_return_if_fail(ADW_IS_SPIN_ROW(self));
	gtk_spin_button_set_update_policy(spinr_button(self), policy);
	g_object_notify_by_pspec(G_OBJECT(self), spinr_props[SPINR_PROP_UPDATE_POLICY]);
}
double adw_spin_row_get_value(AdwSpinRow *self)
{
	g_return_val_if_fail(ADW_IS_SPIN_ROW(self), 0.0);
	return gtk_spin_button_get_value(spinr_button(self));
}
void adw_spin_row_set_value(AdwSpinRow *self, double value)
{
	g_return_if_fail(ADW_IS_SPIN_ROW(self));
	gtk_spin_button_set_value(spinr_button(self), value);
}
gboolean adw_spin_row_get_wrap(AdwSpinRow *self)
{
	g_return_val_if_fail(ADW_IS_SPIN_ROW(self), FALSE);
	return gtk_spin_button_get_wrap(spinr_button(self));
}
void adw_spin_row_set_wrap(AdwSpinRow *self, gboolean wrap)
{
	g_return_if_fail(ADW_IS_SPIN_ROW(self));
	gtk_spin_button_set_wrap(spinr_button(self), wrap);
	g_object_notify_by_pspec(G_OBJECT(self), spinr_props[SPINR_PROP_WRAP]);
}
void adw_spin_row_update(AdwSpinRow *self)
{
	g_return_if_fail(ADW_IS_SPIN_ROW(self));
	gtk_spin_button_update(spinr_button(self));
}
void adw_spin_row_set_range(AdwSpinRow *self, double min, double max)
{
	g_return_if_fail(ADW_IS_SPIN_ROW(self));
	gtk_spin_button_set_range(spinr_button(self), min, max);
	dtk_adw_queue_update(GTK_WIDGET(self));
}

/* ================================================================== */
/* AdwComboRow                                                        */
/* ================================================================== */

typedef struct {
	GtkWidget *dropdown;
	gboolean use_subtitle;
} AdwComboRowPrivate;

G_DEFINE_TYPE_WITH_PRIVATE(AdwComboRow, adw_combo_row, ADW_TYPE_ACTION_ROW)

enum {
	CR_PROP_0 = 5000,
	CR_PROP_MODEL,
	CR_PROP_SELECTED,
	CR_PROP_SELECTED_ITEM,
	CR_PROP_FACTORY,
	CR_PROP_HEADER_FACTORY,
	CR_PROP_LIST_FACTORY,
	CR_PROP_EXPRESSION,
	CR_PROP_USE_SUBTITLE,
	CR_PROP_ENABLE_SEARCH,
	CR_PROP_SEARCH_MATCH_MODE,
	N_CR_PROPS
};
static GParamSpec *cr_props[N_CR_PROPS];

static AdwComboRowPrivate *cr_priv(AdwComboRow *self)
{
	return g_type_instance_get_private((GTypeInstance *)self, ADW_TYPE_COMBO_ROW);
}

static void combo_row_notify_dropdown(GObject *obj, GParamSpec *pspec, gpointer data)
{
	(void)obj;
	AdwComboRow *self = ADW_COMBO_ROW(data);
	if (!pspec)
		return;
	if (g_strcmp0(pspec->name, "selected") == 0 ||
	    g_strcmp0(pspec->name, "selected-item") == 0 ||
	    g_strcmp0(pspec->name, "model") == 0) {
		g_object_notify_by_pspec(G_OBJECT(self), cr_props[CR_PROP_SELECTED]);
		g_object_notify_by_pspec(G_OBJECT(self),
					 cr_props[CR_PROP_SELECTED_ITEM]);
	}
}

static void adw_combo_row_get_property(GObject *object, guint prop_id, GValue *value,
				       GParamSpec *pspec)
{
	(void)pspec;
	AdwComboRow *self = ADW_COMBO_ROW(object);
	AdwComboRowPrivate *priv = cr_priv(self);
	GtkDropDown *dd = GTK_DROP_DOWN(priv->dropdown);
	switch (prop_id) {
	case CR_PROP_MODEL: g_value_set_object(value, gtk_drop_down_get_model(dd)); break;
	case CR_PROP_SELECTED: g_value_set_uint(value, gtk_drop_down_get_selected(dd)); break;
	case CR_PROP_SELECTED_ITEM:
		g_value_set_object(value, gtk_drop_down_get_selected_item(dd)); break;
	case CR_PROP_FACTORY:
		g_value_set_object(value, gtk_drop_down_get_factory(dd)); break;
	case CR_PROP_HEADER_FACTORY:
		g_value_set_object(value, gtk_drop_down_get_header_factory(dd)); break;
	case CR_PROP_LIST_FACTORY:
		g_value_set_object(value, gtk_drop_down_get_list_factory(dd)); break;
	case CR_PROP_EXPRESSION:
		g_value_set_boxed(value, gtk_drop_down_get_expression(dd)); break;
	case CR_PROP_USE_SUBTITLE:
		g_value_set_boolean(value, priv->use_subtitle); break;
	case CR_PROP_ENABLE_SEARCH:
		g_value_set_boolean(value, gtk_drop_down_get_enable_search(dd)); break;
	case CR_PROP_SEARCH_MATCH_MODE:
		g_value_set_int(value, (int)gtk_drop_down_get_search_match_mode(dd));
		break;
	default: G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec); break;
	}
}

static void adw_combo_row_set_property(GObject *object, guint prop_id, const GValue *value,
				       GParamSpec *pspec)
{
	(void)pspec;
	AdwComboRow *self = ADW_COMBO_ROW(object);
	switch (prop_id) {
	case CR_PROP_MODEL: adw_combo_row_set_model(self, g_value_get_object(value)); break;
	case CR_PROP_SELECTED: adw_combo_row_set_selected(self, g_value_get_uint(value)); break;
	case CR_PROP_FACTORY:
		adw_combo_row_set_factory(self, g_value_get_object(value)); break;
	case CR_PROP_HEADER_FACTORY:
		adw_combo_row_set_header_factory(self, g_value_get_object(value)); break;
	case CR_PROP_LIST_FACTORY:
		adw_combo_row_set_list_factory(self, g_value_get_object(value)); break;
	case CR_PROP_EXPRESSION:
		adw_combo_row_set_expression(self, g_value_get_boxed(value)); break;
	case CR_PROP_USE_SUBTITLE:
		adw_combo_row_set_use_subtitle(self, g_value_get_boolean(value)); break;
	case CR_PROP_ENABLE_SEARCH:
		adw_combo_row_set_enable_search(self, g_value_get_boolean(value)); break;
	case CR_PROP_SEARCH_MATCH_MODE:
		adw_combo_row_set_search_match_mode(self, g_value_get_int(value)); break;
	default: G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec); break;
	}
}

static void adw_combo_row_dispose(GObject *object)
{
	cr_priv(ADW_COMBO_ROW(object))->dropdown = NULL;
	G_OBJECT_CLASS(adw_combo_row_parent_class)->dispose(object);
}

static void adw_combo_row_class_init(AdwComboRowClass *klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS(klass);
	object_class->get_property = adw_combo_row_get_property;
	object_class->set_property = adw_combo_row_set_property;
	object_class->dispose = adw_combo_row_dispose;

	cr_props[CR_PROP_MODEL] = g_param_spec_object(
		"model", "Model", "Model", G_TYPE_LIST_MODEL, G_PARAM_READWRITE);
	cr_props[CR_PROP_SELECTED] = g_param_spec_uint(
		"selected", "Selected", "Selected position", 0, G_MAXUINT,
		GTK_INVALID_LIST_POSITION, G_PARAM_READWRITE);
	cr_props[CR_PROP_SELECTED_ITEM] = g_param_spec_object(
		"selected-item", "Selected item", "Selected item", G_TYPE_OBJECT,
		G_PARAM_READABLE);
	cr_props[CR_PROP_FACTORY] = g_param_spec_object(
		"factory", "Factory", "Factory", GTK_TYPE_LIST_ITEM_FACTORY,
		G_PARAM_READWRITE);
	cr_props[CR_PROP_HEADER_FACTORY] = g_param_spec_object(
		"header-factory", "Header factory", "Header factory",
		GTK_TYPE_LIST_ITEM_FACTORY, G_PARAM_READWRITE);
	cr_props[CR_PROP_LIST_FACTORY] = g_param_spec_object(
		"list-factory", "List factory", "List factory",
		GTK_TYPE_LIST_ITEM_FACTORY, G_PARAM_READWRITE);
	cr_props[CR_PROP_EXPRESSION] = g_param_spec_object(
		"expression", "Expression", "Expression", gtk_expression_get_type(),
		G_PARAM_READWRITE);
	cr_props[CR_PROP_USE_SUBTITLE] = g_param_spec_boolean(
		"use-subtitle", "Use subtitle", "Use subtitle", FALSE,
		G_PARAM_READWRITE);
	cr_props[CR_PROP_ENABLE_SEARCH] = g_param_spec_boolean(
		"enable-search", "Enable search", "Enable search", FALSE,
		G_PARAM_READWRITE);
	cr_props[CR_PROP_SEARCH_MATCH_MODE] = g_param_spec_int(
		"search-match-mode", "Search match mode", "Search match mode",
		GTK_STRING_FILTER_MATCH_MODE_EXACT,
		GTK_STRING_FILTER_MATCH_MODE_PREFIX,
		GTK_STRING_FILTER_MATCH_MODE_PREFIX, G_PARAM_READWRITE);
	g_object_class_install_properties(object_class, N_CR_PROPS, cr_props);
}

static void adw_combo_row_init(AdwComboRow *self)
{
	AdwComboRowPrivate *priv = cr_priv(self);
	gtk_widget_add_css_class(GTK_WIDGET(self), "combo-row");
	priv->dropdown = gtk_drop_down_new(NULL, NULL);
	gtk_widget_add_css_class(priv->dropdown, "combo-row-dropdown");
	gtk_widget_set_valign(priv->dropdown, GTK_ALIGN_CENTER);
	adw_action_row_add_suffix(ADW_ACTION_ROW(self), priv->dropdown);
	g_signal_connect(priv->dropdown, "notify::selected",
			 G_CALLBACK(combo_row_notify_dropdown), self);
	g_signal_connect(priv->dropdown, "notify::selected-item",
			 G_CALLBACK(combo_row_notify_dropdown), self);
	g_signal_connect(priv->dropdown, "notify::model",
			 G_CALLBACK(combo_row_notify_dropdown), self);
}

GtkWidget *adw_combo_row_new(void)
{
	return g_object_new(ADW_TYPE_COMBO_ROW, NULL);
}
GListModel *adw_combo_row_get_model(AdwComboRow *self)
{
	g_return_val_if_fail(ADW_IS_COMBO_ROW(self), NULL);
	return gtk_drop_down_get_model(GTK_DROP_DOWN(cr_priv(self)->dropdown));
}
void adw_combo_row_set_model(AdwComboRow *self, GListModel *model)
{
	g_return_if_fail(ADW_IS_COMBO_ROW(self));
	gtk_drop_down_set_model(GTK_DROP_DOWN(cr_priv(self)->dropdown), model);
}
guint adw_combo_row_get_selected(AdwComboRow *self)
{
	g_return_val_if_fail(ADW_IS_COMBO_ROW(self), GTK_INVALID_LIST_POSITION);
	return gtk_drop_down_get_selected(GTK_DROP_DOWN(cr_priv(self)->dropdown));
}
void adw_combo_row_set_selected(AdwComboRow *self, guint position)
{
	g_return_if_fail(ADW_IS_COMBO_ROW(self));
	gtk_drop_down_set_selected(GTK_DROP_DOWN(cr_priv(self)->dropdown), position);
}
gpointer adw_combo_row_get_selected_item(AdwComboRow *self)
{
	g_return_val_if_fail(ADW_IS_COMBO_ROW(self), NULL);
	return gtk_drop_down_get_selected_item(GTK_DROP_DOWN(cr_priv(self)->dropdown));
}
GtkListItemFactory *adw_combo_row_get_factory(AdwComboRow *self)
{
	g_return_val_if_fail(ADW_IS_COMBO_ROW(self), NULL);
	return gtk_drop_down_get_factory(GTK_DROP_DOWN(cr_priv(self)->dropdown));
}
void adw_combo_row_set_factory(AdwComboRow *self, GtkListItemFactory *factory)
{
	g_return_if_fail(ADW_IS_COMBO_ROW(self));
	gtk_drop_down_set_factory(GTK_DROP_DOWN(cr_priv(self)->dropdown), factory);
}
GtkListItemFactory *adw_combo_row_get_header_factory(AdwComboRow *self)
{
	g_return_val_if_fail(ADW_IS_COMBO_ROW(self), NULL);
	return gtk_drop_down_get_header_factory(GTK_DROP_DOWN(cr_priv(self)->dropdown));
}
void adw_combo_row_set_header_factory(AdwComboRow *self, GtkListItemFactory *factory)
{
	g_return_if_fail(ADW_IS_COMBO_ROW(self));
	gtk_drop_down_set_header_factory(GTK_DROP_DOWN(cr_priv(self)->dropdown), factory);
}
GtkListItemFactory *adw_combo_row_get_list_factory(AdwComboRow *self)
{
	g_return_val_if_fail(ADW_IS_COMBO_ROW(self), NULL);
	return gtk_drop_down_get_list_factory(GTK_DROP_DOWN(cr_priv(self)->dropdown));
}
void adw_combo_row_set_list_factory(AdwComboRow *self, GtkListItemFactory *factory)
{
	g_return_if_fail(ADW_IS_COMBO_ROW(self));
	gtk_drop_down_set_list_factory(GTK_DROP_DOWN(cr_priv(self)->dropdown), factory);
}
GtkExpression *adw_combo_row_get_expression(AdwComboRow *self)
{
	g_return_val_if_fail(ADW_IS_COMBO_ROW(self), NULL);
	return gtk_drop_down_get_expression(GTK_DROP_DOWN(cr_priv(self)->dropdown));
}
void adw_combo_row_set_expression(AdwComboRow *self, GtkExpression *expression)
{
	g_return_if_fail(ADW_IS_COMBO_ROW(self));
	gtk_drop_down_set_expression(GTK_DROP_DOWN(cr_priv(self)->dropdown), expression);
}
gboolean adw_combo_row_get_use_subtitle(AdwComboRow *self)
{
	g_return_val_if_fail(ADW_IS_COMBO_ROW(self), FALSE);
	return cr_priv(self)->use_subtitle;
}
void adw_combo_row_set_use_subtitle(AdwComboRow *self, gboolean use_subtitle)
{
	g_return_if_fail(ADW_IS_COMBO_ROW(self));
	AdwComboRowPrivate *priv = cr_priv(self);
	use_subtitle = use_subtitle != FALSE;
	if (priv->use_subtitle == use_subtitle)
		return;
	priv->use_subtitle = use_subtitle;
	g_object_notify_by_pspec(G_OBJECT(self), cr_props[CR_PROP_USE_SUBTITLE]);
}
gboolean adw_combo_row_get_enable_search(AdwComboRow *self)
{
	g_return_val_if_fail(ADW_IS_COMBO_ROW(self), FALSE);
	return gtk_drop_down_get_enable_search(GTK_DROP_DOWN(cr_priv(self)->dropdown));
}
void adw_combo_row_set_enable_search(AdwComboRow *self, gboolean enable_search)
{
	g_return_if_fail(ADW_IS_COMBO_ROW(self));
	gtk_drop_down_set_enable_search(GTK_DROP_DOWN(cr_priv(self)->dropdown),
					enable_search);
}
void adw_combo_row_set_search_match_mode(AdwComboRow *self,
					 GtkStringFilterMatchMode mode)
{
	g_return_if_fail(ADW_IS_COMBO_ROW(self));
	gtk_drop_down_set_search_match_mode(GTK_DROP_DOWN(cr_priv(self)->dropdown), mode);
}
GtkStringFilterMatchMode adw_combo_row_get_search_match_mode(AdwComboRow *self)
{
	g_return_val_if_fail(ADW_IS_COMBO_ROW(self),
			     GTK_STRING_FILTER_MATCH_MODE_PREFIX);
	return gtk_drop_down_get_search_match_mode(
		GTK_DROP_DOWN(cr_priv(self)->dropdown));
}

/* ================================================================== */
/* AdwExpanderRow                                                     */
/* ================================================================== */

typedef struct {
	GtkWidget *root_box;
	GtkWidget *header_box;
	GtkWidget *revealer;
	GtkWidget *expanded_box;
	GtkWidget *divider;
	GtkWidget *prefix_box;
	GtkWidget *suffix_box;
	GtkWidget *content_box;
	GtkWidget *title_label;
	GtkWidget *subtitle_label;
	GtkWidget *arrow_button;
	GtkWidget *enable_switch;
	GtkWidget *list_box;
	GtkWidget *icon_image;
	char *subtitle;
	char *icon_name;
	gboolean expanded;
	gboolean enable_expansion;
	gboolean show_enable_switch;
	int title_lines;
	int subtitle_lines;
	char *action_name;
	GVariant *action_target;
	gboolean syncing;
} AdwExpanderRowPrivate;

static void ex_actionable_init(GtkActionableInterface *iface);

G_DEFINE_TYPE_WITH_CODE(AdwExpanderRow, adw_expander_row, ADW_TYPE_PREFERENCES_ROW,
			G_ADD_PRIVATE(AdwExpanderRow)
			G_IMPLEMENT_INTERFACE(GTK_TYPE_ACTIONABLE, ex_actionable_init))

enum {
	EX_PROP_0 = 5200,
	EX_PROP_SUBTITLE,
	EX_PROP_ICON_NAME,
	EX_PROP_EXPANDED,
	EX_PROP_ENABLE_EXPANSION,
	EX_PROP_SHOW_ENABLE_SWITCH,
	EX_PROP_TITLE_LINES,
	EX_PROP_SUBTITLE_LINES,
	EX_PROP_ACTION_NAME,
	EX_PROP_ACTION_TARGET,
	N_EX_PROPS
};
static GParamSpec *ex_props[N_EX_PROPS];

static AdwExpanderRowPrivate *ex_priv(AdwExpanderRow *self)
{
	return g_type_instance_get_private((GTypeInstance *)self,
					   ADW_TYPE_EXPANDER_ROW);
}

static void expander_row_update_title(AdwExpanderRow *self)
{
	AdwExpanderRowPrivate *priv = ex_priv(self);
	const char *title = adw_preferences_row_get_title(ADW_PREFERENCES_ROW(self));
	gboolean markup = adw_preferences_row_get_use_markup(ADW_PREFERENCES_ROW(self));
	row_set_label_text(priv->title_label, title, markup);
	row_set_label_text(priv->subtitle_label, priv->subtitle, markup);
	dtk_adw_queue_update(GTK_WIDGET(self));
}

static void expander_row_update_expanded(AdwExpanderRow *self)
{
	AdwExpanderRowPrivate *priv = ex_priv(self);
	if (priv->revealer)
		gtk_revealer_set_reveal_child(GTK_REVEALER(priv->revealer), priv->expanded);
	if (priv->arrow_button) {
		gtk_button_set_label(GTK_BUTTON(priv->arrow_button),
				     priv->expanded ? "^" : "v");
		gtk_widget_set_sensitive(priv->arrow_button, priv->enable_expansion);
	}
	dtk_adw_set_css_class(GTK_WIDGET(self), "expanded", priv->expanded);
	dtk_adw_queue_update(GTK_WIDGET(self));
}

static void expander_row_notify_title(GObject *object, GParamSpec *pspec, gpointer data)
{
	(void)pspec; (void)data;
	expander_row_update_title(ADW_EXPANDER_ROW(object));
}

static void expander_row_arrow_clicked(GtkButton *button, gpointer data)
{
	(void)button;
	AdwExpanderRow *self = ADW_EXPANDER_ROW(data);
	AdwExpanderRowPrivate *priv = ex_priv(self);
	if (!priv->enable_expansion)
		return;
	adw_expander_row_set_expanded(self, !priv->expanded);
}

static void expander_row_enable_switch_changed(GObject *sw, GParamSpec *pspec,
					       gpointer data)
{
	(void)pspec;
	AdwExpanderRow *self = ADW_EXPANDER_ROW(data);
	AdwExpanderRowPrivate *priv = ex_priv(self);
	if (priv->syncing)
		return;
	adw_expander_row_set_enable_expansion(
		self, gtk_switch_get_active(GTK_SWITCH(sw)));
}

static gboolean expander_row_pointer_press(GtkWidget *widget, double x, double y)
{
	if (!gtk_widget_is_sensitive(widget) || !gtk_widget_contains(widget, x, y))
		return FALSE;
	AdwExpanderRowPrivate *priv = ex_priv(ADW_EXPANDER_ROW(widget));
	if (priv->header_box) {
		GtkAllocation a;
		gtk_widget_get_allocation(priv->header_box, &a);
		/* Allocation is relative to the row. */
		if (y > (double)(a.y + a.height))
			return FALSE;
	}
	gtk_widget_set_state_flags(widget, GTK_STATE_FLAG_ACTIVE, FALSE);
	return TRUE;
}

static gboolean expander_row_pointer_release(GtkWidget *widget, double x, double y)
{
	gtk_widget_unset_state_flags(widget, GTK_STATE_FLAG_ACTIVE);
	if (!gtk_widget_is_sensitive(widget) || !gtk_widget_contains(widget, x, y))
		return FALSE;
	AdwExpanderRow *self = ADW_EXPANDER_ROW(widget);
	AdwExpanderRowPrivate *priv = ex_priv(self);
	if (priv->header_box) {
		GtkAllocation a;
		gtk_widget_get_allocation(priv->header_box, &a);
		if (y > (double)(a.y + a.height))
			return FALSE;
	}
	action_activate_field(widget, priv->action_name, priv->action_target);
	if (priv->enable_expansion)
		adw_expander_row_set_expanded(self, !priv->expanded);
	return TRUE;
}

static gboolean expander_row_key_handler(GtkWidget *widget, GdkEvent *event, gpointer data)
{
	(void)data;
	GdkEventType type = gdk_event_get_event_type(event);
	if (type == GDK_KEY_RELEASE)
		return TRUE;
	if (type != GDK_KEY_PRESS)
		return FALSE;
	guint keyval = gdk_key_event_get_keyval(event);
	if (keyval != GDK_KEY_Return && keyval != GDK_KEY_KP_Enter &&
	    keyval != GDK_KEY_space)
		return FALSE;
	if (!gtk_widget_is_sensitive(widget) || !gtk_widget_is_focus(widget))
		return FALSE;
	AdwExpanderRow *self = ADW_EXPANDER_ROW(widget);
	AdwExpanderRowPrivate *priv = ex_priv(self);
	action_activate_field(widget, priv->action_name, priv->action_target);
	if (priv->enable_expansion)
		adw_expander_row_set_expanded(self, !priv->expanded);
	return TRUE;
}

static const char *ex_get_action_name(GtkActionable *a)
{
	return ex_priv(ADW_EXPANDER_ROW(a))->action_name;
}
static void ex_set_action_name_common(AdwExpanderRow *self, const char *name)
{
	AdwExpanderRowPrivate *priv = ex_priv(self);
	if (g_strcmp0(priv->action_name, name) == 0)
		return;
	g_free(priv->action_name);
	priv->action_name = g_strdup(name);
	g_object_notify_by_pspec(G_OBJECT(self), ex_props[EX_PROP_ACTION_NAME]);
}
static void ex_set_action_name(GtkActionable *a, const char *name)
{
	ex_set_action_name_common(ADW_EXPANDER_ROW(a), name);
}
static GVariant *ex_get_action_target(GtkActionable *a)
{
	return ex_priv(ADW_EXPANDER_ROW(a))->action_target;
}
static void ex_set_action_target(GtkActionable *a, GVariant *target)
{
	AdwExpanderRow *self = ADW_EXPANDER_ROW(a);
	AdwExpanderRowPrivate *priv = ex_priv(self);
	if (priv->action_target == target)
		return;
	if (target)
		g_variant_ref_sink(target);
	if (priv->action_target)
		g_variant_unref(priv->action_target);
	priv->action_target = target;
	g_object_notify_by_pspec(G_OBJECT(self), ex_props[EX_PROP_ACTION_TARGET]);
}
static void ex_actionable_init(GtkActionableInterface *iface)
{
	iface->get_action_name = ex_get_action_name;
	iface->set_action_name = ex_set_action_name;
	iface->get_action_target_value = ex_get_action_target;
	iface->set_action_target_value = ex_set_action_target;
}

static void adw_expander_row_get_property(GObject *object, guint prop_id, GValue *value,
					  GParamSpec *pspec)
{
	(void)pspec;
	AdwExpanderRow *self = ADW_EXPANDER_ROW(object);
	AdwExpanderRowPrivate *priv = ex_priv(self);
	switch (prop_id) {
	case EX_PROP_SUBTITLE: g_value_set_string(value, priv->subtitle); break;
	case EX_PROP_ICON_NAME: g_value_set_string(value, priv->icon_name); break;
	case EX_PROP_EXPANDED: g_value_set_boolean(value, priv->expanded); break;
	case EX_PROP_ENABLE_EXPANSION:
		g_value_set_boolean(value, priv->enable_expansion); break;
	case EX_PROP_SHOW_ENABLE_SWITCH:
		g_value_set_boolean(value, priv->show_enable_switch); break;
	case EX_PROP_TITLE_LINES: g_value_set_int(value, priv->title_lines); break;
	case EX_PROP_SUBTITLE_LINES: g_value_set_int(value, priv->subtitle_lines); break;
	case EX_PROP_ACTION_NAME: g_value_set_string(value, priv->action_name); break;
	case EX_PROP_ACTION_TARGET: g_value_set_boxed(value, priv->action_target); break;
	default: G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec); break;
	}
}

static void adw_expander_row_set_property(GObject *object, guint prop_id,
					  const GValue *value, GParamSpec *pspec)
{
	(void)pspec;
	AdwExpanderRow *self = ADW_EXPANDER_ROW(object);
	AdwExpanderRowPrivate *priv = ex_priv(self);
	switch (prop_id) {
	case EX_PROP_SUBTITLE:
		adw_expander_row_set_subtitle(self, g_value_get_string(value)); break;
	case EX_PROP_ICON_NAME:
		adw_expander_row_set_icon_name(self, g_value_get_string(value)); break;
	case EX_PROP_EXPANDED:
		adw_expander_row_set_expanded(self, g_value_get_boolean(value)); break;
	case EX_PROP_ENABLE_EXPANSION:
		adw_expander_row_set_enable_expansion(self,
						      g_value_get_boolean(value)); break;
	case EX_PROP_SHOW_ENABLE_SWITCH:
		adw_expander_row_set_show_enable_switch(
			self, g_value_get_boolean(value)); break;
	case EX_PROP_TITLE_LINES:
		adw_expander_row_set_title_lines(self, g_value_get_int(value)); break;
	case EX_PROP_SUBTITLE_LINES:
		adw_expander_row_set_subtitle_lines(self, g_value_get_int(value)); break;
	case EX_PROP_ACTION_NAME:
		ex_set_action_name_common(self, g_value_get_string(value)); break;
	case EX_PROP_ACTION_TARGET: {
		GVariant *v = g_value_get_boxed(value);
		if (priv->action_target == v)
			break;
		if (v)
			g_variant_ref_sink(v);
		if (priv->action_target)
			g_variant_unref(priv->action_target);
		priv->action_target = v;
		g_object_notify_by_pspec(object, ex_props[EX_PROP_ACTION_TARGET]);
		break;
	}
	default: G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec); break;
	}
}

static void adw_expander_row_dispose(GObject *object)
{
	AdwExpanderRow *self = ADW_EXPANDER_ROW(object);
	AdwExpanderRowPrivate *priv = ex_priv(self);
	g_clear_pointer(&priv->subtitle, g_free);
	g_clear_pointer(&priv->icon_name, g_free);
	action_free_fields(&priv->action_name, &priv->action_target);
	priv->root_box = NULL;
	priv->header_box = NULL;
	priv->revealer = NULL;
	priv->expanded_box = NULL;
	priv->prefix_box = NULL;
	priv->suffix_box = NULL;
	priv->content_box = NULL;
	priv->title_label = NULL;
	priv->subtitle_label = NULL;
	priv->arrow_button = NULL;
	priv->enable_switch = NULL;
	priv->list_box = NULL;
	priv->icon_image = NULL;
	G_OBJECT_CLASS(adw_expander_row_parent_class)->dispose(object);
}

static void adw_expander_row_class_init(AdwExpanderRowClass *klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS(klass);
	GtkWidgetClass *widget_class = GTK_WIDGET_CLASS(klass);
	object_class->get_property = adw_expander_row_get_property;
	object_class->set_property = adw_expander_row_set_property;
	object_class->dispose = adw_expander_row_dispose;
	widget_class->pointer_press = expander_row_pointer_press;
	widget_class->pointer_release = expander_row_pointer_release;

	ex_props[EX_PROP_SUBTITLE] = g_param_spec_string(
		"subtitle", "Subtitle", "Subtitle", "", G_PARAM_READWRITE);
	ex_props[EX_PROP_ICON_NAME] = g_param_spec_string(
		"icon-name", "Icon name", "Icon name", "", G_PARAM_READWRITE);
	ex_props[EX_PROP_EXPANDED] = g_param_spec_boolean(
		"expanded", "Expanded", "Expanded", FALSE, G_PARAM_READWRITE);
	ex_props[EX_PROP_ENABLE_EXPANSION] = g_param_spec_boolean(
		"enable-expansion", "Enable expansion", "Enable expansion", TRUE,
		G_PARAM_READWRITE);
	ex_props[EX_PROP_SHOW_ENABLE_SWITCH] = g_param_spec_boolean(
		"show-enable-switch", "Show enable switch", "Show enable switch", FALSE,
		G_PARAM_READWRITE);
	ex_props[EX_PROP_TITLE_LINES] = g_param_spec_int(
		"title-lines", "Title lines", "Title lines", 0, 100, 0, G_PARAM_READWRITE);
	ex_props[EX_PROP_SUBTITLE_LINES] = g_param_spec_int(
		"subtitle-lines", "Subtitle lines", "Subtitle lines", 0, 100, 0,
		G_PARAM_READWRITE);
	ex_props[EX_PROP_ACTION_NAME] = g_param_spec_string(
		"action-name", "Action name", "Action name", NULL, G_PARAM_READWRITE);
	ex_props[EX_PROP_ACTION_TARGET] = g_param_spec_boxed(
		"action-target", "Action target", "Action target",
		dtk_variant_boxed_get_type(), G_PARAM_READWRITE);
	g_object_class_install_properties(object_class, N_EX_PROPS, ex_props);
}

static void adw_expander_row_init(AdwExpanderRow *self)
{
	AdwExpanderRowPrivate *priv = ex_priv(self);
	gtk_widget_add_css_class(GTK_WIDGET(self), "expander-row");
	gtk_widget_set_can_focus(GTK_WIDGET(self), TRUE);
	gtk_list_box_row_set_selectable(GTK_LIST_BOX_ROW(self), FALSE);
	gtk_list_box_row_set_activatable(GTK_LIST_BOX_ROW(self), TRUE);

	priv->subtitle = g_strdup("");
	priv->icon_name = g_strdup("");
	priv->enable_expansion = TRUE;

	priv->root_box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
	gtk_widget_add_css_class(priv->root_box, "expander-row-box");

	priv->header_box = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
	gtk_widget_add_css_class(priv->header_box, "expander-row-header");
	gtk_widget_set_valign(priv->header_box, GTK_ALIGN_CENTER);
	gtk_box_append(GTK_BOX(priv->root_box), priv->header_box);

	priv->prefix_box = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
	gtk_widget_set_valign(priv->prefix_box, GTK_ALIGN_CENTER);
	gtk_widget_set_visible(priv->prefix_box, FALSE);
	gtk_box_append(GTK_BOX(priv->header_box), priv->prefix_box);

	priv->content_box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 3);
	gtk_widget_set_hexpand(priv->content_box, TRUE);
	gtk_widget_set_valign(priv->content_box, GTK_ALIGN_CENTER);
	gtk_box_append(GTK_BOX(priv->header_box), priv->content_box);

	priv->title_label = row_inscription_new("title", "");
	gtk_box_append(GTK_BOX(priv->content_box), priv->title_label);
	priv->subtitle_label = row_inscription_new("subtitle", "");
	gtk_widget_set_visible(priv->subtitle_label, FALSE);
	gtk_box_append(GTK_BOX(priv->content_box), priv->subtitle_label);

	priv->suffix_box = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
	gtk_widget_set_valign(priv->suffix_box, GTK_ALIGN_CENTER);
	gtk_widget_set_visible(priv->suffix_box, FALSE);
	gtk_box_append(GTK_BOX(priv->header_box), priv->suffix_box);

	priv->enable_switch = gtk_switch_new();
	gtk_widget_add_css_class(priv->enable_switch, "expander-row-switch");
	gtk_widget_set_valign(priv->enable_switch, GTK_ALIGN_CENTER);
	gtk_widget_set_visible(priv->enable_switch, FALSE);
	gtk_box_append(GTK_BOX(priv->header_box), priv->enable_switch);
	g_signal_connect(priv->enable_switch, "notify::active",
			 G_CALLBACK(expander_row_enable_switch_changed), self);

	priv->arrow_button = gtk_button_new_with_label(">");
	gtk_widget_add_css_class(priv->arrow_button, "flat");
	gtk_widget_add_css_class(priv->arrow_button, "expander-row-arrow");
	gtk_widget_set_valign(priv->arrow_button, GTK_ALIGN_CENTER);
	gtk_box_append(GTK_BOX(priv->header_box), priv->arrow_button);
	g_signal_connect(priv->arrow_button, "clicked",
			 G_CALLBACK(expander_row_arrow_clicked), self);

	priv->revealer = gtk_revealer_new();
	gtk_revealer_set_transition_type(GTK_REVEALER(priv->revealer),
					 GTK_REVEALER_TRANSITION_TYPE_SLIDE_DOWN);
	gtk_revealer_set_transition_duration(GTK_REVEALER(priv->revealer), 200);
	priv->expanded_box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
	gtk_box_append(GTK_BOX(priv->root_box), priv->revealer);

	priv->divider = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
	gtk_widget_add_css_class(priv->divider, "expander-row-divider");
	gtk_box_append(GTK_BOX(priv->expanded_box), priv->divider);

	priv->list_box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
	gtk_widget_add_css_class(priv->list_box, "expander-row-list");
	gtk_box_append(GTK_BOX(priv->expanded_box), priv->list_box);
	gtk_revealer_set_child(GTK_REVEALER(priv->revealer), priv->expanded_box);

	gtk_list_box_row_set_child(GTK_LIST_BOX_ROW(self), priv->root_box);
	g_signal_connect(self, "notify::title", G_CALLBACK(expander_row_notify_title), NULL);
	g_signal_connect(self, "notify::use-markup",
			 G_CALLBACK(expander_row_notify_title), NULL);
	dtk_widget_set_key_handler(GTK_WIDGET(self), expander_row_key_handler, NULL);
	expander_row_update_title(self);
	expander_row_update_expanded(self);
}

GtkWidget *adw_expander_row_new(void)
{
	return g_object_new(ADW_TYPE_EXPANDER_ROW, NULL);
}

void adw_expander_row_add_action(AdwExpanderRow *self, GtkWidget *widget)
{
	adw_expander_row_add_suffix(self, widget);
}
void adw_expander_row_add_prefix(AdwExpanderRow *self, GtkWidget *widget)
{
	g_return_if_fail(ADW_IS_EXPANDER_ROW(self));
	g_return_if_fail(GTK_IS_WIDGET(widget));
	if (gtk_widget_get_parent(widget))
		return;
	gtk_widget_set_valign(widget, GTK_ALIGN_CENTER);
	gtk_box_append(GTK_BOX(ex_priv(self)->prefix_box), widget);
	gtk_widget_set_visible(ex_priv(self)->prefix_box, TRUE);
	dtk_adw_queue_update(GTK_WIDGET(self));
}
void adw_expander_row_add_suffix(AdwExpanderRow *self, GtkWidget *widget)
{
	g_return_if_fail(ADW_IS_EXPANDER_ROW(self));
	g_return_if_fail(GTK_IS_WIDGET(widget));
	if (gtk_widget_get_parent(widget))
		return;
	gtk_widget_set_valign(widget, GTK_ALIGN_CENTER);
	gtk_box_append(GTK_BOX(ex_priv(self)->suffix_box), widget);
	gtk_widget_set_visible(ex_priv(self)->suffix_box, TRUE);
	dtk_adw_queue_update(GTK_WIDGET(self));
}
void adw_expander_row_add_row(AdwExpanderRow *self, GtkWidget *child)
{
	g_return_if_fail(ADW_IS_EXPANDER_ROW(self));
	g_return_if_fail(GTK_IS_WIDGET(child));
	if (gtk_widget_get_parent(child))
		return;
	gtk_widget_add_css_class(child, "expander-row-child");
	gtk_box_append(GTK_BOX(ex_priv(self)->list_box), child);
	dtk_adw_queue_update(GTK_WIDGET(self));
}
void adw_expander_row_remove(AdwExpanderRow *self, GtkWidget *child)
{
	g_return_if_fail(ADW_IS_EXPANDER_ROW(self));
	g_return_if_fail(GTK_IS_WIDGET(child));
	GtkWidget *parent = gtk_widget_get_parent(child);
	if (parent && GTK_IS_BOX(parent))
		gtk_box_remove(GTK_BOX(parent), child);
}

const char *adw_expander_row_get_subtitle(AdwExpanderRow *self)
{
	g_return_val_if_fail(ADW_IS_EXPANDER_ROW(self), NULL);
	return ex_priv(self)->subtitle;
}
void adw_expander_row_set_subtitle(AdwExpanderRow *self, const char *subtitle)
{
	g_return_if_fail(ADW_IS_EXPANDER_ROW(self));
	AdwExpanderRowPrivate *priv = ex_priv(self);
	if (!subtitle)
		subtitle = "";
	if (g_strcmp0(priv->subtitle, subtitle) == 0)
		return;
	g_free(priv->subtitle);
	priv->subtitle = g_strdup(subtitle);
	expander_row_update_title(self);
	g_object_notify_by_pspec(G_OBJECT(self), ex_props[EX_PROP_SUBTITLE]);
}
const char *adw_expander_row_get_icon_name(AdwExpanderRow *self)
{
	g_return_val_if_fail(ADW_IS_EXPANDER_ROW(self), NULL);
	return ex_priv(self)->icon_name;
}
void adw_expander_row_set_icon_name(AdwExpanderRow *self, const char *icon_name)
{
	g_return_if_fail(ADW_IS_EXPANDER_ROW(self));
	AdwExpanderRowPrivate *priv = ex_priv(self);
	if (!icon_name)
		icon_name = "";
	if (g_strcmp0(priv->icon_name, icon_name) == 0)
		return;
	g_free(priv->icon_name);
	priv->icon_name = g_strdup(icon_name);
	gboolean has_icon = icon_name[0] != '\0';
	if (has_icon && !priv->icon_image) {
		priv->icon_image = gtk_image_new_from_icon_name(icon_name);
		gtk_image_set_pixel_size(GTK_IMAGE(priv->icon_image), 16);
		gtk_widget_set_can_target(priv->icon_image, FALSE);
		gtk_box_prepend(GTK_BOX(priv->prefix_box), priv->icon_image);
	} else if (priv->icon_image) {
		gtk_image_set_from_icon_name(GTK_IMAGE(priv->icon_image), icon_name);
		gtk_widget_set_visible(priv->icon_image, has_icon);
	}
	dtk_adw_queue_update(GTK_WIDGET(self));
	g_object_notify_by_pspec(G_OBJECT(self), ex_props[EX_PROP_ICON_NAME]);
}
gboolean adw_expander_row_get_expanded(AdwExpanderRow *self)
{
	g_return_val_if_fail(ADW_IS_EXPANDER_ROW(self), FALSE);
	return ex_priv(self)->expanded;
}
void adw_expander_row_set_expanded(AdwExpanderRow *self, gboolean expanded)
{
	g_return_if_fail(ADW_IS_EXPANDER_ROW(self));
	AdwExpanderRowPrivate *priv = ex_priv(self);
	expanded = expanded != FALSE;
	if (priv->expanded == expanded)
		return;
	priv->expanded = expanded;
	expander_row_update_expanded(self);
	g_object_notify_by_pspec(G_OBJECT(self), ex_props[EX_PROP_EXPANDED]);
}
gboolean adw_expander_row_get_enable_expansion(AdwExpanderRow *self)
{
	g_return_val_if_fail(ADW_IS_EXPANDER_ROW(self), FALSE);
	return ex_priv(self)->enable_expansion;
}
void adw_expander_row_set_enable_expansion(AdwExpanderRow *self, gboolean enable)
{
	g_return_if_fail(ADW_IS_EXPANDER_ROW(self));
	AdwExpanderRowPrivate *priv = ex_priv(self);
	enable = enable != FALSE;
	if (priv->enable_expansion == enable)
		return;
	priv->enable_expansion = enable;
	priv->syncing = TRUE;
	if (priv->enable_switch)
		gtk_switch_set_active(GTK_SWITCH(priv->enable_switch), enable);
	priv->syncing = FALSE;
	if (!enable && priv->expanded)
		adw_expander_row_set_expanded(self, FALSE);
	expander_row_update_expanded(self);
	g_object_notify_by_pspec(G_OBJECT(self), ex_props[EX_PROP_ENABLE_EXPANSION]);
}
gboolean adw_expander_row_get_show_enable_switch(AdwExpanderRow *self)
{
	g_return_val_if_fail(ADW_IS_EXPANDER_ROW(self), FALSE);
	return ex_priv(self)->show_enable_switch;
}
void adw_expander_row_set_show_enable_switch(AdwExpanderRow *self, gboolean show)
{
	g_return_if_fail(ADW_IS_EXPANDER_ROW(self));
	AdwExpanderRowPrivate *priv = ex_priv(self);
	show = show != FALSE;
	if (priv->show_enable_switch == show)
		return;
	priv->show_enable_switch = show;
	if (priv->enable_switch) {
		priv->syncing = TRUE;
		gtk_switch_set_active(GTK_SWITCH(priv->enable_switch),
				      priv->enable_expansion);
		priv->syncing = FALSE;
		gtk_widget_set_visible(priv->enable_switch, show);
	}
	dtk_adw_queue_update(GTK_WIDGET(self));
	g_object_notify_by_pspec(G_OBJECT(self), ex_props[EX_PROP_SHOW_ENABLE_SWITCH]);
}
int adw_expander_row_get_title_lines(AdwExpanderRow *self)
{
	g_return_val_if_fail(ADW_IS_EXPANDER_ROW(self), 0);
	return ex_priv(self)->title_lines;
}
void adw_expander_row_set_title_lines(AdwExpanderRow *self, int title_lines)
{
	g_return_if_fail(ADW_IS_EXPANDER_ROW(self));
	if (title_lines < 0)
		title_lines = 0;
	AdwExpanderRowPrivate *priv = ex_priv(self);
	if (priv->title_lines == title_lines)
		return;
	priv->title_lines = title_lines;
	g_object_notify_by_pspec(G_OBJECT(self), ex_props[EX_PROP_TITLE_LINES]);
	dtk_adw_queue_update(GTK_WIDGET(self));
}
int adw_expander_row_get_subtitle_lines(AdwExpanderRow *self)
{
	g_return_val_if_fail(ADW_IS_EXPANDER_ROW(self), 0);
	return ex_priv(self)->subtitle_lines;
}
void adw_expander_row_set_subtitle_lines(AdwExpanderRow *self, int subtitle_lines)
{
	g_return_if_fail(ADW_IS_EXPANDER_ROW(self));
	if (subtitle_lines < 0)
		subtitle_lines = 0;
	AdwExpanderRowPrivate *priv = ex_priv(self);
	if (priv->subtitle_lines == subtitle_lines)
		return;
	priv->subtitle_lines = subtitle_lines;
	g_object_notify_by_pspec(G_OBJECT(self), ex_props[EX_PROP_SUBTITLE_LINES]);
	dtk_adw_queue_update(GTK_WIDGET(self));
}
