/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * AdwBanner, AdwAvatar, AdwButtonContent, AdwPreferencesRow, AdwButtonRow
 * and AdwWindowTitle.
 */
#include "adw-private.h"

#include <math.h>
#include <string.h>

/* ================================================================== */
/* AdwBanner                                                          */
/* ================================================================== */

struct _AdwBanner {
	GtkWidget parent_instance;
};

typedef struct {
	GtkWidget *revealer;
	GtkWidget *box;
	GtkWidget *title_label;
	GtkWidget *button;
	char *title;
	char *button_label;
	char *action_name;
	GVariant *action_target;
	gboolean revealed;
	gboolean use_markup;
	AdwBannerButtonStyle button_style;
} AdwBannerPrivate;

G_DEFINE_FINAL_TYPE_WITH_PRIVATE(AdwBanner, adw_banner, GTK_TYPE_WIDGET)

enum {
	BANNER_PROP_0 = 2400,
	BANNER_PROP_TITLE,
	BANNER_PROP_BUTTON_LABEL,
	BANNER_PROP_REVEALED,
	BANNER_PROP_USE_MARKUP,
	BANNER_PROP_BUTTON_STYLE,
	BANNER_PROP_ACTION_NAME,
	BANNER_PROP_ACTION_TARGET,
	N_BANNER_PROPS
};
enum {
	BANNER_SIG_BUTTON_CLICKED,
	N_BANNER_SIGNALS
};
static GParamSpec *banner_props[N_BANNER_PROPS];
static guint banner_signals[N_BANNER_SIGNALS];

static AdwBannerPrivate *banner_priv(AdwBanner *self)
{
	return g_type_instance_get_private((GTypeInstance *)self, ADW_TYPE_BANNER);
}

static void banner_update_title(AdwBanner *self)
{
	AdwBannerPrivate *priv = banner_priv(self);
	if (!priv->title_label)
		return;
	char *display = NULL;
	if (priv->use_markup)
		display = dtk_adw_strip_markup(priv->title);
	else
		display = g_strdup(priv->title ? priv->title : "");
	gtk_label_set_text(GTK_LABEL(priv->title_label), display ? display : "");
	g_free(display);
}

static void banner_update_button(AdwBanner *self)
{
	AdwBannerPrivate *priv = banner_priv(self);
	if (!priv->button)
		return;
	gboolean has_label = priv->button_label && *priv->button_label;
	gtk_widget_set_visible(priv->button, has_label);
	gtk_button_set_label(GTK_BUTTON(priv->button), has_label ? priv->button_label : "");
	gtk_widget_remove_css_class(priv->button, "suggested-action");
	gtk_widget_remove_css_class(priv->button, "flat");
	if (priv->button_style == ADW_BANNER_BUTTON_SUGGESTED)
		gtk_widget_add_css_class(priv->button, "suggested-action");
	else
		gtk_widget_add_css_class(priv->button, "flat");
}

static void banner_update_revealed(AdwBanner *self)
{
	AdwBannerPrivate *priv = banner_priv(self);
	if (priv->revealer)
		gtk_revealer_set_reveal_child(GTK_REVEALER(priv->revealer), priv->revealed);
	dtk_adw_queue_update(GTK_WIDGET(self));
}

static void banner_button_clicked(GtkButton *button, gpointer user_data)
{
	(void)button;
	AdwBanner *self = ADW_BANNER(user_data);
	AdwBannerPrivate *priv = banner_priv(self);
	if (priv->action_name && *priv->action_name)
		gtk_widget_activate_action_variant(GTK_WIDGET(self), priv->action_name,
						   priv->action_target);
	g_signal_emit(self, banner_signals[BANNER_SIG_BUTTON_CLICKED], 0);
}

static void adw_banner_get_property(GObject *object, guint prop_id, GValue *value,
				    GParamSpec *pspec)
{
	(void)pspec;
	AdwBanner *self = ADW_BANNER(object);
	AdwBannerPrivate *priv = banner_priv(self);
	switch (prop_id) {
	case BANNER_PROP_TITLE:
		g_value_set_string(value, priv->title);
		break;
	case BANNER_PROP_BUTTON_LABEL:
		g_value_set_string(value, priv->button_label);
		break;
	case BANNER_PROP_REVEALED:
		g_value_set_boolean(value, priv->revealed);
		break;
	case BANNER_PROP_USE_MARKUP:
		g_value_set_boolean(value, priv->use_markup);
		break;
	case BANNER_PROP_BUTTON_STYLE:
		g_value_set_int(value, (int)priv->button_style);
		break;
	case BANNER_PROP_ACTION_NAME:
		g_value_set_string(value, priv->action_name);
		break;
	case BANNER_PROP_ACTION_TARGET:
		g_value_set_boxed(value, priv->action_target);
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
		break;
	}
}

static void adw_banner_set_property(GObject *object, guint prop_id, const GValue *value,
				    GParamSpec *pspec)
{
	(void)pspec;
	AdwBanner *self = ADW_BANNER(object);
	AdwBannerPrivate *priv = banner_priv(self);
	switch (prop_id) {
	case BANNER_PROP_TITLE:
		adw_banner_set_title(self, g_value_get_string(value));
		break;
	case BANNER_PROP_BUTTON_LABEL:
		adw_banner_set_button_label(self, g_value_get_string(value));
		break;
	case BANNER_PROP_REVEALED:
		adw_banner_set_revealed(self, g_value_get_boolean(value));
		break;
	case BANNER_PROP_USE_MARKUP:
		adw_banner_set_use_markup(self, g_value_get_boolean(value));
		break;
	case BANNER_PROP_BUTTON_STYLE:
		adw_banner_set_button_style(self, g_value_get_int(value));
		break;
	case BANNER_PROP_ACTION_NAME: {
		const char *name = g_value_get_string(value);
		if (g_strcmp0(priv->action_name, name) == 0)
			break;
		g_free(priv->action_name);
		priv->action_name = g_strdup(name);
		g_object_notify_by_pspec(G_OBJECT(self), banner_props[BANNER_PROP_ACTION_NAME]);
		break;
	}
	case BANNER_PROP_ACTION_TARGET: {
		GVariant *v = g_value_get_boxed(value);
		GVariant *old = priv->action_target;
		priv->action_target = v ? g_variant_ref(v) : NULL;
		if (old)
			g_variant_unref(old);
		g_object_notify_by_pspec(G_OBJECT(self),
					 banner_props[BANNER_PROP_ACTION_TARGET]);
		break;
	}
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
		break;
	}
}

static void adw_banner_measure(GtkWidget *widget, GtkOrientation orientation, int for_size,
			       int *minimum, int *natural, int *minimum_baseline,
			       int *natural_baseline)
{
	AdwBanner *self = ADW_BANNER(widget);
	AdwBannerPrivate *priv = banner_priv(self);
	if (!priv->revealer || !gtk_widget_should_layout(priv->revealer) ||
	    dtk_revealer_get_progress(GTK_REVEALER(priv->revealer)) <= 0.0) {
		if (minimum)
			*minimum = 0;
		if (natural)
			*natural = 0;
		if (minimum_baseline)
			*minimum_baseline = -1;
		if (natural_baseline)
			*natural_baseline = -1;
		return;
	}
	int cmin = 0, cnat = 0, cminb = -1, cnatb = -1;
	if (priv->revealer && gtk_widget_should_layout(priv->revealer)) {
		const DtkCssStyle *css = dtk_widget_get_css_style(widget);
		int child_for = for_size;
		if (for_size >= 0) {
			int pad = orientation == GTK_ORIENTATION_HORIZONTAL ?
					  css->padding_left + css->padding_right :
					  css->padding_top + css->padding_bottom;
			child_for = for_size - pad;
			if (child_for < 0)
				child_for = 0;
		}
		gtk_widget_measure(priv->revealer, orientation, child_for, &cmin, &cnat,
				   &cminb, &cnatb);
	}
	const DtkCssStyle *css = dtk_widget_get_css_style(widget);
	int pad = orientation == GTK_ORIENTATION_HORIZONTAL ?
			  css->padding_left + css->padding_right :
			  css->padding_top + css->padding_bottom;
	int floor = orientation == GTK_ORIENTATION_HORIZONTAL ? css->min_width :
								       css->min_height;
	int min = cmin + pad;
	int nat = cnat + pad;
	if (min < floor)
		min = floor;
	if (nat < min)
		nat = min;
	if (minimum)
		*minimum = min;
	if (natural)
		*natural = nat;
	if (minimum_baseline)
		*minimum_baseline = cminb;
	if (natural_baseline)
		*natural_baseline = cnatb;
}

static void adw_banner_size_allocate(GtkWidget *widget, int width, int height, int baseline)
{
	AdwBanner *self = ADW_BANNER(widget);
	AdwBannerPrivate *priv = banner_priv(self);
	if (!priv->revealer || !gtk_widget_should_layout(priv->revealer))
		return;
	const DtkCssStyle *css = dtk_widget_get_css_style(widget);
	int cw = width - css->padding_left - css->padding_right;
	int ch = height - css->padding_top - css->padding_bottom;
	if (cw < 0)
		cw = 0;
	if (ch < 0)
		ch = 0;
	dtk_widget_layout_child(widget, priv->revealer, css->padding_left, css->padding_top,
				cw, ch, baseline);
}

static void adw_banner_snapshot(GtkWidget *widget, GtkSnapshot *snapshot)
{
	AdwBanner *self = ADW_BANNER(widget);
	AdwBannerPrivate *priv = banner_priv(self);
	if (gtk_widget_get_height(widget) <= 0)
		return;
	dtk_widget_paint_background(widget, snapshot, 12.0f);
	if (priv->revealer && gtk_widget_get_visible(priv->revealer))
		gtk_widget_snapshot_child(widget, priv->revealer, snapshot);
}

static void adw_banner_dispose(GObject *object)
{
	AdwBanner *self = ADW_BANNER(object);
	AdwBannerPrivate *priv = banner_priv(self);
	priv->revealer = NULL;
	priv->box = NULL;
	priv->title_label = NULL;
	priv->button = NULL;
	g_clear_pointer(&priv->title, g_free);
	g_clear_pointer(&priv->button_label, g_free);
	g_clear_pointer(&priv->action_name, g_free);
	if (priv->action_target) {
		g_variant_unref(priv->action_target);
		priv->action_target = NULL;
	}
	G_OBJECT_CLASS(adw_banner_parent_class)->dispose(object);
}

static void adw_banner_class_init(AdwBannerClass *klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS(klass);
	GtkWidgetClass *widget_class = GTK_WIDGET_CLASS(klass);
	object_class->get_property = adw_banner_get_property;
	object_class->set_property = adw_banner_set_property;
	object_class->dispose = adw_banner_dispose;
	widget_class->measure = adw_banner_measure;
	widget_class->size_allocate = adw_banner_size_allocate;
	widget_class->snapshot = adw_banner_snapshot;
	gtk_widget_class_set_css_name(widget_class, "banner");

	banner_props[BANNER_PROP_TITLE] =
		g_param_spec_string("title", "Title", "Banner title", "", G_PARAM_READWRITE);
	banner_props[BANNER_PROP_BUTTON_LABEL] =
		g_param_spec_string("button-label", "Button label", "Button label", NULL,
				    G_PARAM_READWRITE);
	banner_props[BANNER_PROP_REVEALED] =
		g_param_spec_boolean("revealed", "Revealed", "Whether revealed", FALSE,
				     G_PARAM_READWRITE);
	banner_props[BANNER_PROP_USE_MARKUP] =
		g_param_spec_boolean("use-markup", "Use markup", "Use markup", TRUE,
				     G_PARAM_READWRITE);
	banner_props[BANNER_PROP_BUTTON_STYLE] =
		g_param_spec_int("button-style", "Button style", "Button style",
				 ADW_BANNER_BUTTON_DEFAULT, ADW_BANNER_BUTTON_SUGGESTED,
				 ADW_BANNER_BUTTON_DEFAULT, G_PARAM_READWRITE);
	banner_props[BANNER_PROP_ACTION_NAME] =
		g_param_spec_string("action-name", "Action name", "Action name", NULL,
				    G_PARAM_READWRITE);
	banner_props[BANNER_PROP_ACTION_TARGET] =
		g_param_spec_boxed("action-target", "Action target", "Action target",
				   dtk_variant_boxed_get_type(), G_PARAM_READWRITE);
	g_object_class_install_properties(object_class, N_BANNER_PROPS, banner_props);

	banner_signals[BANNER_SIG_BUTTON_CLICKED] =
		g_signal_new("button-clicked", ADW_TYPE_BANNER, G_SIGNAL_RUN_LAST, 0, NULL,
			     NULL, NULL, G_TYPE_NONE, 0);
}

static void adw_banner_init(AdwBanner *self)
{
	AdwBannerPrivate *priv = banner_priv(self);
	priv->title = g_strdup("");
	priv->button_label = NULL;
	priv->action_name = NULL;
	priv->action_target = NULL;
	priv->revealed = FALSE;
	priv->use_markup = TRUE;
	priv->button_style = ADW_BANNER_BUTTON_DEFAULT;

	priv->revealer = gtk_revealer_new();
	gtk_revealer_set_transition_type(GTK_REVEALER(priv->revealer),
					 GTK_REVEALER_TRANSITION_TYPE_SLIDE_DOWN);
	gtk_revealer_set_transition_duration(GTK_REVEALER(priv->revealer), 200);
	gtk_widget_set_parent(priv->revealer, GTK_WIDGET(self));
	priv->box = gtk_overlay_new();
	gtk_widget_add_css_class(priv->box, "banner-content");
	gtk_revealer_set_child(GTK_REVEALER(priv->revealer), priv->box);

	priv->title_label = dtk_adw_label_new("", "banner-title");
	gtk_label_set_xalign(GTK_LABEL(priv->title_label), 0.5f);
	gtk_widget_set_hexpand(priv->title_label, TRUE);
	gtk_widget_set_halign(priv->title_label, GTK_ALIGN_FILL);
	gtk_overlay_set_child(GTK_OVERLAY(priv->box), priv->title_label);

	priv->button = gtk_button_new_with_label("");
	gtk_widget_add_css_class(priv->button, "flat");
	gtk_widget_set_halign(priv->button, GTK_ALIGN_END);
	gtk_widget_set_valign(priv->button, GTK_ALIGN_CENTER);
	gtk_widget_set_visible(priv->button, FALSE);
	g_signal_connect(priv->button, "clicked", G_CALLBACK(banner_button_clicked),
			 self);
	gtk_overlay_add_overlay(GTK_OVERLAY(priv->box), priv->button);
	gtk_overlay_set_measure_overlay(GTK_OVERLAY(priv->box), priv->button, TRUE);

	banner_update_title(self);
	banner_update_button(self);
	banner_update_revealed(self);
}

GtkWidget *adw_banner_new(const char *title)
{
	GtkWidget *widget = g_object_new(ADW_TYPE_BANNER, NULL);
	adw_banner_set_title(ADW_BANNER(widget), title);
	return widget;
}

const char *adw_banner_get_title(AdwBanner *self)
{
	g_return_val_if_fail(ADW_IS_BANNER(self), NULL);
	return banner_priv(self)->title;
}

void adw_banner_set_title(AdwBanner *self, const char *title)
{
	g_return_if_fail(ADW_IS_BANNER(self));
	AdwBannerPrivate *priv = banner_priv(self);
	if (!title)
		title = "";
	if (g_strcmp0(priv->title, title) == 0)
		return;
	g_free(priv->title);
	priv->title = g_strdup(title);
	banner_update_title(self);
	g_object_notify_by_pspec(G_OBJECT(self), banner_props[BANNER_PROP_TITLE]);
	dtk_adw_queue_update(GTK_WIDGET(self));
}

const char *adw_banner_get_button_label(AdwBanner *self)
{
	g_return_val_if_fail(ADW_IS_BANNER(self), NULL);
	return banner_priv(self)->button_label;
}

void adw_banner_set_button_label(AdwBanner *self, const char *label)
{
	g_return_if_fail(ADW_IS_BANNER(self));
	AdwBannerPrivate *priv = banner_priv(self);
	if (g_strcmp0(priv->button_label, label) == 0)
		return;
	g_free(priv->button_label);
	priv->button_label = g_strdup(label);
	banner_update_button(self);
	g_object_notify_by_pspec(G_OBJECT(self), banner_props[BANNER_PROP_BUTTON_LABEL]);
	dtk_adw_queue_update(GTK_WIDGET(self));
}

gboolean adw_banner_get_revealed(AdwBanner *self)
{
	g_return_val_if_fail(ADW_IS_BANNER(self), FALSE);
	return banner_priv(self)->revealed;
}

void adw_banner_set_revealed(AdwBanner *self, gboolean revealed)
{
	g_return_if_fail(ADW_IS_BANNER(self));
	AdwBannerPrivate *priv = banner_priv(self);
	revealed = revealed != FALSE;
	if (priv->revealed == revealed)
		return;
	priv->revealed = revealed;
	banner_update_revealed(self);
	g_object_notify_by_pspec(G_OBJECT(self), banner_props[BANNER_PROP_REVEALED]);
}

gboolean adw_banner_get_use_markup(AdwBanner *self)
{
	g_return_val_if_fail(ADW_IS_BANNER(self), FALSE);
	return banner_priv(self)->use_markup;
}

void adw_banner_set_use_markup(AdwBanner *self, gboolean use_markup)
{
	g_return_if_fail(ADW_IS_BANNER(self));
	AdwBannerPrivate *priv = banner_priv(self);
	use_markup = use_markup != FALSE;
	if (priv->use_markup == use_markup)
		return;
	priv->use_markup = use_markup;
	banner_update_title(self);
	g_object_notify_by_pspec(G_OBJECT(self), banner_props[BANNER_PROP_USE_MARKUP]);
	dtk_adw_queue_update(GTK_WIDGET(self));
}

AdwBannerButtonStyle adw_banner_get_button_style(AdwBanner *self)
{
	g_return_val_if_fail(ADW_IS_BANNER(self), ADW_BANNER_BUTTON_DEFAULT);
	return banner_priv(self)->button_style;
}

void adw_banner_set_button_style(AdwBanner *self, AdwBannerButtonStyle style)
{
	g_return_if_fail(ADW_IS_BANNER(self));
	AdwBannerPrivate *priv = banner_priv(self);
	if (style != ADW_BANNER_BUTTON_SUGGESTED)
		style = ADW_BANNER_BUTTON_DEFAULT;
	if (priv->button_style == style)
		return;
	priv->button_style = style;
	banner_update_button(self);
	g_object_notify_by_pspec(G_OBJECT(self), banner_props[BANNER_PROP_BUTTON_STYLE]);
}

/* ================================================================== */
/* AdwAvatar                                                          */
/* ================================================================== */

struct _AdwAvatar {
	GtkWidget parent_instance;
};

typedef struct {
	char *text;
	char *icon_name;
	gboolean show_initials;
	GdkPaintable *custom_image; /* owned */
	int size;
} AdwAvatarPrivate;

G_DEFINE_FINAL_TYPE_WITH_PRIVATE(AdwAvatar, adw_avatar, GTK_TYPE_WIDGET)

enum {
	AVATAR_PROP_0 = 2500,
	AVATAR_PROP_ICON_NAME,
	AVATAR_PROP_TEXT,
	AVATAR_PROP_SHOW_INITIALS,
	AVATAR_PROP_CUSTOM_IMAGE,
	AVATAR_PROP_SIZE,
	N_AVATAR_PROPS
};
static GParamSpec *avatar_props[N_AVATAR_PROPS];

static AdwAvatarPrivate *avatar_priv(AdwAvatar *self)
{
	return g_type_instance_get_private((GTypeInstance *)self, ADW_TYPE_AVATAR);
}

static int avatar_effective_size(AdwAvatar *self)
{
	int s = avatar_priv(self)->size;
	return s > 0 ? s : 32;
}

static void adw_avatar_get_property(GObject *object, guint prop_id, GValue *value,
				    GParamSpec *pspec)
{
	(void)pspec;
	AdwAvatar *self = ADW_AVATAR(object);
	AdwAvatarPrivate *priv = avatar_priv(self);
	switch (prop_id) {
	case AVATAR_PROP_ICON_NAME:
		g_value_set_string(value, priv->icon_name);
		break;
	case AVATAR_PROP_TEXT:
		g_value_set_string(value, priv->text);
		break;
	case AVATAR_PROP_SHOW_INITIALS:
		g_value_set_boolean(value, priv->show_initials);
		break;
	case AVATAR_PROP_CUSTOM_IMAGE:
		g_value_set_object(value, priv->custom_image);
		break;
	case AVATAR_PROP_SIZE:
		g_value_set_int(value, priv->size);
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
		break;
	}
}

static void adw_avatar_set_property(GObject *object, guint prop_id, const GValue *value,
				    GParamSpec *pspec)
{
	(void)pspec;
	AdwAvatar *self = ADW_AVATAR(object);
	switch (prop_id) {
	case AVATAR_PROP_ICON_NAME:
		adw_avatar_set_icon_name(self, g_value_get_string(value));
		break;
	case AVATAR_PROP_TEXT:
		adw_avatar_set_text(self, g_value_get_string(value));
		break;
	case AVATAR_PROP_SHOW_INITIALS:
		adw_avatar_set_show_initials(self, g_value_get_boolean(value));
		break;
	case AVATAR_PROP_CUSTOM_IMAGE:
		adw_avatar_set_custom_image(self, g_value_get_object(value));
		break;
	case AVATAR_PROP_SIZE:
		adw_avatar_set_size(self, g_value_get_int(value));
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
		break;
	}
}

static void adw_avatar_measure(GtkWidget *widget, GtkOrientation orientation, int for_size,
			       int *minimum, int *natural, int *minimum_baseline,
			       int *natural_baseline)
{
	(void)orientation;
	(void)for_size;
	AdwAvatar *self = ADW_AVATAR(widget);
	int s = avatar_effective_size(self);
	if (minimum)
		*minimum = s;
	if (natural)
		*natural = s;
	if (minimum_baseline)
		*minimum_baseline = -1;
	if (natural_baseline)
		*natural_baseline = -1;
}

static void adw_avatar_snapshot(GtkWidget *widget, GtkSnapshot *snapshot)
{
	AdwAvatar *self = ADW_AVATAR(widget);
	AdwAvatarPrivate *priv = avatar_priv(self);
	dtk_widget_paint_background(widget, snapshot, 0.0f);
	dtk_adw_paint_avatar(snapshot, gtk_widget_get_width(widget),
			     gtk_widget_get_height(widget), priv->text,
			     priv->show_initials, priv->custom_image, priv->icon_name);
}

static void adw_avatar_dispose(GObject *object)
{
	AdwAvatar *self = ADW_AVATAR(object);
	AdwAvatarPrivate *priv = avatar_priv(self);
	g_clear_pointer(&priv->text, g_free);
	g_clear_pointer(&priv->icon_name, g_free);
	g_clear_object(&priv->custom_image);
	G_OBJECT_CLASS(adw_avatar_parent_class)->dispose(object);
}

static void adw_avatar_class_init(AdwAvatarClass *klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS(klass);
	GtkWidgetClass *widget_class = GTK_WIDGET_CLASS(klass);
	object_class->get_property = adw_avatar_get_property;
	object_class->set_property = adw_avatar_set_property;
	object_class->dispose = adw_avatar_dispose;
	widget_class->measure = adw_avatar_measure;
	widget_class->snapshot = adw_avatar_snapshot;
	gtk_widget_class_set_css_name(widget_class, "avatar");

	avatar_props[AVATAR_PROP_ICON_NAME] =
		g_param_spec_string("icon-name", "Icon name", "Icon name", NULL,
				    G_PARAM_READWRITE);
	avatar_props[AVATAR_PROP_TEXT] =
		g_param_spec_string("text", "Text", "Text", "", G_PARAM_READWRITE);
	avatar_props[AVATAR_PROP_SHOW_INITIALS] =
		g_param_spec_boolean("show-initials", "Show initials", "Show initials", FALSE,
				     G_PARAM_READWRITE);
	avatar_props[AVATAR_PROP_CUSTOM_IMAGE] =
		g_param_spec_object("custom-image", "Custom image", "Custom image",
				    GDK_TYPE_PAINTABLE, G_PARAM_READWRITE);
	avatar_props[AVATAR_PROP_SIZE] =
		g_param_spec_int("size", "Size", "Size in pixels", -1, 100000, -1,
				 G_PARAM_READWRITE);
	g_object_class_install_properties(object_class, N_AVATAR_PROPS, avatar_props);
}

static void adw_avatar_init(AdwAvatar *self)
{
	AdwAvatarPrivate *priv = avatar_priv(self);
	priv->text = g_strdup("");
	priv->icon_name = NULL;
	priv->show_initials = FALSE;
	priv->custom_image = NULL;
	priv->size = -1;
}

GtkWidget *adw_avatar_new(int size, const char *text, gboolean show_initials)
{
	AdwAvatar *self = g_object_new(ADW_TYPE_AVATAR, NULL);
	AdwAvatarPrivate *priv = avatar_priv(self);
	priv->size = size;
	g_free(priv->text);
	priv->text = g_strdup(text ? text : "");
	priv->show_initials = show_initials != FALSE;
	return GTK_WIDGET(self);
}

const char *adw_avatar_get_icon_name(AdwAvatar *self)
{
	g_return_val_if_fail(ADW_IS_AVATAR(self), NULL);
	return avatar_priv(self)->icon_name;
}

void adw_avatar_set_icon_name(AdwAvatar *self, const char *icon_name)
{
	g_return_if_fail(ADW_IS_AVATAR(self));
	AdwAvatarPrivate *priv = avatar_priv(self);
	if (g_strcmp0(priv->icon_name, icon_name) == 0)
		return;
	g_free(priv->icon_name);
	priv->icon_name = g_strdup(icon_name);
	g_object_notify_by_pspec(G_OBJECT(self), avatar_props[AVATAR_PROP_ICON_NAME]);
	gtk_widget_queue_draw(GTK_WIDGET(self));
}

const char *adw_avatar_get_text(AdwAvatar *self)
{
	g_return_val_if_fail(ADW_IS_AVATAR(self), NULL);
	return avatar_priv(self)->text;
}

void adw_avatar_set_text(AdwAvatar *self, const char *text)
{
	g_return_if_fail(ADW_IS_AVATAR(self));
	AdwAvatarPrivate *priv = avatar_priv(self);
	if (!text)
		text = "";
	if (g_strcmp0(priv->text, text) == 0)
		return;
	g_free(priv->text);
	priv->text = g_strdup(text);
	g_object_notify_by_pspec(G_OBJECT(self), avatar_props[AVATAR_PROP_TEXT]);
	gtk_widget_queue_draw(GTK_WIDGET(self));
}

gboolean adw_avatar_get_show_initials(AdwAvatar *self)
{
	g_return_val_if_fail(ADW_IS_AVATAR(self), FALSE);
	return avatar_priv(self)->show_initials;
}

void adw_avatar_set_show_initials(AdwAvatar *self, gboolean show_initials)
{
	g_return_if_fail(ADW_IS_AVATAR(self));
	AdwAvatarPrivate *priv = avatar_priv(self);
	show_initials = show_initials != FALSE;
	if (priv->show_initials == show_initials)
		return;
	priv->show_initials = show_initials;
	g_object_notify_by_pspec(G_OBJECT(self), avatar_props[AVATAR_PROP_SHOW_INITIALS]);
	gtk_widget_queue_draw(GTK_WIDGET(self));
}

GdkPaintable *adw_avatar_get_custom_image(AdwAvatar *self)
{
	g_return_val_if_fail(ADW_IS_AVATAR(self), NULL);
	return avatar_priv(self)->custom_image;
}

void adw_avatar_set_custom_image(AdwAvatar *self, GdkPaintable *custom_image)
{
	g_return_if_fail(ADW_IS_AVATAR(self));
	AdwAvatarPrivate *priv = avatar_priv(self);
	if (priv->custom_image == custom_image)
		return;
	g_clear_object(&priv->custom_image);
	if (custom_image)
		priv->custom_image = g_object_ref(custom_image);
	g_object_notify_by_pspec(G_OBJECT(self), avatar_props[AVATAR_PROP_CUSTOM_IMAGE]);
	gtk_widget_queue_draw(GTK_WIDGET(self));
}

int adw_avatar_get_size(AdwAvatar *self)
{
	g_return_val_if_fail(ADW_IS_AVATAR(self), 0);
	return avatar_priv(self)->size;
}

void adw_avatar_set_size(AdwAvatar *self, int size)
{
	g_return_if_fail(ADW_IS_AVATAR(self));
	AdwAvatarPrivate *priv = avatar_priv(self);
	if (priv->size == size)
		return;
	priv->size = size;
	g_object_notify_by_pspec(G_OBJECT(self), avatar_props[AVATAR_PROP_SIZE]);
	dtk_adw_queue_update(GTK_WIDGET(self));
}

GdkTexture *adw_avatar_draw_to_texture(AdwAvatar *self, int scale_factor)
{
	g_return_val_if_fail(ADW_IS_AVATAR(self), NULL);
	if (scale_factor <= 0)
		scale_factor = 1;
	AdwAvatarPrivate *priv = avatar_priv(self);
	int size = avatar_effective_size(self);
	int px = size * scale_factor;
	if (px <= 0 || px > 4096)
		return NULL;
	GdkRGBA bg = dtk_adw_avatar_color(priv->text);
	guint8 br = (guint8)lroundf(bg.red * 255.0f);
	guint8 bgc = (guint8)lroundf(bg.green * 255.0f);
	guint8 bb = (guint8)lroundf(bg.blue * 255.0f);
	gsize len = (gsize)px * (gsize)px * 4;
	guint8 *data = g_malloc0(len);
	float center = (float)px * 0.5f;
	float radius = center - 0.5f;
	for (int y = 0; y < px; y++) {
		for (int x = 0; x < px; x++) {
			float dx = (float)x + 0.5f - center;
			float dy = (float)y + 0.5f - center;
			float dist = sqrtf(dx * dx + dy * dy);
			float cov = radius + 0.5f - dist;
			if (cov <= 0.0f)
				continue;
			if (cov > 1.0f)
				cov = 1.0f;
			guint8 a = (guint8)lroundf(cov * 255.0f);
			guint8 *p = data + ((gsize)y * (gsize)px + (gsize)x) * 4;
			/* Premultiplied B8G8R8A8 in memory. */
			p[0] = (guint8)((bb * a + 127) / 255);
			p[1] = (guint8)((bgc * a + 127) / 255);
			p[2] = (guint8)((br * a + 127) / 255);
			p[3] = a;
		}
	}
	GBytes *bytes = g_bytes_new_take(data, len);
	GdkTexture *texture = gdk_memory_texture_new(
		px, px, GDK_MEMORY_B8G8R8A8_PREMULTIPLIED, bytes, px * 4);
	g_bytes_unref(bytes);
	return texture;
}

/* ================================================================== */
/* AdwButtonContent                                                   */
/* ================================================================== */

struct _AdwButtonContent {
	GtkWidget parent_instance;
};

typedef struct {
	GtkWidget *box;
	GtkWidget *image;
	GtkWidget *label;
	char *label_text;
	char *icon_name;
	gboolean use_underline;
	gboolean can_shrink;
} AdwButtonContentPrivate;

G_DEFINE_FINAL_TYPE_WITH_PRIVATE(AdwButtonContent, adw_button_content, GTK_TYPE_WIDGET)

enum {
	BC_PROP_0 = 2600,
	BC_PROP_LABEL,
	BC_PROP_ICON_NAME,
	BC_PROP_USE_UNDERLINE,
	BC_PROP_CAN_SHRINK,
	N_BC_PROPS
};
static GParamSpec *bc_props[N_BC_PROPS];

static AdwButtonContentPrivate *bc_priv(AdwButtonContent *self)
{
	return g_type_instance_get_private((GTypeInstance *)self, ADW_TYPE_BUTTON_CONTENT);
}

static void bc_update_children(AdwButtonContent *self)
{
	AdwButtonContentPrivate *priv = bc_priv(self);
	gboolean has_icon = priv->icon_name && *priv->icon_name;
	gboolean has_label = priv->label_text && *priv->label_text;
	if (priv->image) {
		if (has_icon)
			gtk_image_set_from_icon_name(GTK_IMAGE(priv->image), priv->icon_name);
		gtk_widget_set_visible(priv->image, has_icon);
	}
	if (priv->label) {
		gtk_label_set_text(GTK_LABEL(priv->label), priv->label_text ? priv->label_text :
									"");
		gtk_label_set_use_underline(GTK_LABEL(priv->label), priv->use_underline);
		gtk_widget_set_visible(priv->label, has_label);
	}
	dtk_adw_queue_update(GTK_WIDGET(self));
}

static void adw_button_content_get_property(GObject *object, guint prop_id, GValue *value,
					    GParamSpec *pspec)
{
	(void)pspec;
	AdwButtonContent *self = ADW_BUTTON_CONTENT(object);
	AdwButtonContentPrivate *priv = bc_priv(self);
	switch (prop_id) {
	case BC_PROP_LABEL:
		g_value_set_string(value, priv->label_text);
		break;
	case BC_PROP_ICON_NAME:
		g_value_set_string(value, priv->icon_name);
		break;
	case BC_PROP_USE_UNDERLINE:
		g_value_set_boolean(value, priv->use_underline);
		break;
	case BC_PROP_CAN_SHRINK:
		g_value_set_boolean(value, priv->can_shrink);
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
		break;
	}
}

static void adw_button_content_set_property(GObject *object, guint prop_id,
					    const GValue *value, GParamSpec *pspec)
{
	(void)pspec;
	AdwButtonContent *self = ADW_BUTTON_CONTENT(object);
	switch (prop_id) {
	case BC_PROP_LABEL:
		adw_button_content_set_label(self, g_value_get_string(value));
		break;
	case BC_PROP_ICON_NAME:
		adw_button_content_set_icon_name(self, g_value_get_string(value));
		break;
	case BC_PROP_USE_UNDERLINE:
		adw_button_content_set_use_underline(self, g_value_get_boolean(value));
		break;
	case BC_PROP_CAN_SHRINK:
		adw_button_content_set_can_shrink(self, g_value_get_boolean(value));
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
		break;
	}
}

static void adw_button_content_measure(GtkWidget *widget, GtkOrientation orientation,
				       int for_size, int *minimum, int *natural,
				       int *minimum_baseline, int *natural_baseline)
{
	AdwButtonContent *self = ADW_BUTTON_CONTENT(widget);
	AdwButtonContentPrivate *priv = bc_priv(self);
	int cmin = 0, cnat = 0, cminb = -1, cnatb = -1;
	if (priv->box && gtk_widget_should_layout(priv->box)) {
		const DtkCssStyle *css = dtk_widget_get_css_style(widget);
		int child_for = for_size;
		if (for_size >= 0) {
			int pad = orientation == GTK_ORIENTATION_HORIZONTAL ?
					  css->padding_left + css->padding_right :
					  css->padding_top + css->padding_bottom;
			child_for = for_size - pad;
			if (child_for < 0)
				child_for = 0;
		}
		gtk_widget_measure(priv->box, orientation, child_for, &cmin, &cnat, &cminb,
				   &cnatb);
	}
	const DtkCssStyle *css = dtk_widget_get_css_style(widget);
	int pad = orientation == GTK_ORIENTATION_HORIZONTAL ?
			  css->padding_left + css->padding_right :
			  css->padding_top + css->padding_bottom;
	int floor = orientation == GTK_ORIENTATION_HORIZONTAL ? css->min_width :
								       css->min_height;
	int min = cmin + pad;
	int nat = cnat + pad;
	if (min < floor)
		min = floor;
	if (nat < min)
		nat = min;
	if (minimum)
		*minimum = min;
	if (natural)
		*natural = nat;
	if (minimum_baseline)
		*minimum_baseline = cminb;
	if (natural_baseline)
		*natural_baseline = cnatb;
}

static void adw_button_content_size_allocate(GtkWidget *widget, int width, int height,
					     int baseline)
{
	AdwButtonContent *self = ADW_BUTTON_CONTENT(widget);
	AdwButtonContentPrivate *priv = bc_priv(self);
	if (!priv->box || !gtk_widget_should_layout(priv->box))
		return;
	const DtkCssStyle *css = dtk_widget_get_css_style(widget);
	int cw = width - css->padding_left - css->padding_right;
	int ch = height - css->padding_top - css->padding_bottom;
	if (cw < 0)
		cw = 0;
	if (ch < 0)
		ch = 0;
	dtk_widget_layout_child(widget, priv->box, css->padding_left, css->padding_top, cw,
				ch, baseline);
}

static void adw_button_content_snapshot(GtkWidget *widget, GtkSnapshot *snapshot)
{
	dtk_widget_paint_background(widget, snapshot, 0.0f);
	dtk_widget_snapshot_children(widget, snapshot);
}

static void adw_button_content_dispose(GObject *object)
{
	AdwButtonContent *self = ADW_BUTTON_CONTENT(object);
	AdwButtonContentPrivate *priv = bc_priv(self);
	priv->box = NULL;
	priv->image = NULL;
	priv->label = NULL;
	g_clear_pointer(&priv->label_text, g_free);
	g_clear_pointer(&priv->icon_name, g_free);
	G_OBJECT_CLASS(adw_button_content_parent_class)->dispose(object);
}

static void adw_button_content_class_init(AdwButtonContentClass *klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS(klass);
	GtkWidgetClass *widget_class = GTK_WIDGET_CLASS(klass);
	object_class->get_property = adw_button_content_get_property;
	object_class->set_property = adw_button_content_set_property;
	object_class->dispose = adw_button_content_dispose;
	widget_class->measure = adw_button_content_measure;
	widget_class->size_allocate = adw_button_content_size_allocate;
	widget_class->snapshot = adw_button_content_snapshot;
	gtk_widget_class_set_css_name(widget_class, "buttoncontent");

	bc_props[BC_PROP_LABEL] =
		g_param_spec_string("label", "Label", "Label", "", G_PARAM_READWRITE);
	bc_props[BC_PROP_ICON_NAME] =
		g_param_spec_string("icon-name", "Icon name", "Icon name", "", G_PARAM_READWRITE);
	bc_props[BC_PROP_USE_UNDERLINE] =
		g_param_spec_boolean("use-underline", "Use underline", "Use underline", FALSE,
				     G_PARAM_READWRITE);
	bc_props[BC_PROP_CAN_SHRINK] =
		g_param_spec_boolean("can-shrink", "Can shrink", "Can shrink", FALSE,
				     G_PARAM_READWRITE);
	g_object_class_install_properties(object_class, N_BC_PROPS, bc_props);
}

static void adw_button_content_init(AdwButtonContent *self)
{
	AdwButtonContentPrivate *priv = bc_priv(self);
	priv->label_text = g_strdup("");
	priv->icon_name = g_strdup("");
	priv->use_underline = FALSE;
	priv->can_shrink = FALSE;

	priv->box = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
	gtk_widget_add_css_class(priv->box, "button-content-box");
	gtk_widget_set_parent(priv->box, GTK_WIDGET(self));

	priv->image = gtk_image_new_from_icon_name("");
	gtk_image_set_pixel_size(GTK_IMAGE(priv->image), 16);
	gtk_widget_set_valign(priv->image, GTK_ALIGN_CENTER);
	gtk_widget_set_visible(priv->image, FALSE);
	gtk_widget_set_can_target(priv->image, FALSE);
	gtk_box_append(GTK_BOX(priv->box), priv->image);

	priv->label = dtk_adw_label_new("", NULL);
	gtk_widget_set_valign(priv->label, GTK_ALIGN_CENTER);
	gtk_widget_set_visible(priv->label, FALSE);
	gtk_box_append(GTK_BOX(priv->box), priv->label);
}

GtkWidget *adw_button_content_new(void)
{
	return g_object_new(ADW_TYPE_BUTTON_CONTENT, NULL);
}

const char *adw_button_content_get_label(AdwButtonContent *self)
{
	g_return_val_if_fail(ADW_IS_BUTTON_CONTENT(self), NULL);
	return bc_priv(self)->label_text;
}

void adw_button_content_set_label(AdwButtonContent *self, const char *label)
{
	g_return_if_fail(ADW_IS_BUTTON_CONTENT(self));
	AdwButtonContentPrivate *priv = bc_priv(self);
	if (!label)
		label = "";
	if (g_strcmp0(priv->label_text, label) == 0)
		return;
	g_free(priv->label_text);
	priv->label_text = g_strdup(label);
	bc_update_children(self);
	g_object_notify_by_pspec(G_OBJECT(self), bc_props[BC_PROP_LABEL]);
}

const char *adw_button_content_get_icon_name(AdwButtonContent *self)
{
	g_return_val_if_fail(ADW_IS_BUTTON_CONTENT(self), NULL);
	return bc_priv(self)->icon_name;
}

void adw_button_content_set_icon_name(AdwButtonContent *self, const char *icon_name)
{
	g_return_if_fail(ADW_IS_BUTTON_CONTENT(self));
	AdwButtonContentPrivate *priv = bc_priv(self);
	if (!icon_name)
		icon_name = "";
	if (g_strcmp0(priv->icon_name, icon_name) == 0)
		return;
	g_free(priv->icon_name);
	priv->icon_name = g_strdup(icon_name);
	bc_update_children(self);
	g_object_notify_by_pspec(G_OBJECT(self), bc_props[BC_PROP_ICON_NAME]);
}

gboolean adw_button_content_get_use_underline(AdwButtonContent *self)
{
	g_return_val_if_fail(ADW_IS_BUTTON_CONTENT(self), FALSE);
	return bc_priv(self)->use_underline;
}

void adw_button_content_set_use_underline(AdwButtonContent *self, gboolean use_underline)
{
	g_return_if_fail(ADW_IS_BUTTON_CONTENT(self));
	AdwButtonContentPrivate *priv = bc_priv(self);
	use_underline = use_underline != FALSE;
	if (priv->use_underline == use_underline)
		return;
	priv->use_underline = use_underline;
	bc_update_children(self);
	g_object_notify_by_pspec(G_OBJECT(self), bc_props[BC_PROP_USE_UNDERLINE]);
}

gboolean adw_button_content_get_can_shrink(AdwButtonContent *self)
{
	g_return_val_if_fail(ADW_IS_BUTTON_CONTENT(self), FALSE);
	return bc_priv(self)->can_shrink;
}

void adw_button_content_set_can_shrink(AdwButtonContent *self, gboolean can_shrink)
{
	g_return_if_fail(ADW_IS_BUTTON_CONTENT(self));
	AdwButtonContentPrivate *priv = bc_priv(self);
	can_shrink = can_shrink != FALSE;
	if (priv->can_shrink == can_shrink)
		return;
	priv->can_shrink = can_shrink;
	g_object_notify_by_pspec(G_OBJECT(self), bc_props[BC_PROP_CAN_SHRINK]);
}

/* ================================================================== */
/* AdwPreferencesRow                                                  */
/* ================================================================== */

typedef struct {
	char *title;
	gboolean use_underline;
	gboolean title_selectable;
	gboolean use_markup;
} AdwPreferencesRowPrivate;

G_DEFINE_TYPE_WITH_PRIVATE(AdwPreferencesRow, adw_preferences_row, GTK_TYPE_LIST_BOX_ROW)

enum {
	PR_PROP_0 = 2700,
	PR_PROP_TITLE,
	PR_PROP_USE_UNDERLINE,
	PR_PROP_TITLE_SELECTABLE,
	PR_PROP_USE_MARKUP,
	N_PR_PROPS
};
static GParamSpec *pr_props[N_PR_PROPS];

static AdwPreferencesRowPrivate *pr_priv(AdwPreferencesRow *self)
{
	return g_type_instance_get_private((GTypeInstance *)self, ADW_TYPE_PREFERENCES_ROW);
}

static void adw_preferences_row_get_property(GObject *object, guint prop_id, GValue *value,
					     GParamSpec *pspec)
{
	(void)pspec;
	AdwPreferencesRow *self = ADW_PREFERENCES_ROW(object);
	AdwPreferencesRowPrivate *priv = pr_priv(self);
	switch (prop_id) {
	case PR_PROP_TITLE:
		g_value_set_string(value, priv->title);
		break;
	case PR_PROP_USE_UNDERLINE:
		g_value_set_boolean(value, priv->use_underline);
		break;
	case PR_PROP_TITLE_SELECTABLE:
		g_value_set_boolean(value, priv->title_selectable);
		break;
	case PR_PROP_USE_MARKUP:
		g_value_set_boolean(value, priv->use_markup);
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
		break;
	}
}

static void adw_preferences_row_set_property(GObject *object, guint prop_id,
					     const GValue *value, GParamSpec *pspec)
{
	(void)pspec;
	AdwPreferencesRow *self = ADW_PREFERENCES_ROW(object);
	switch (prop_id) {
	case PR_PROP_TITLE:
		adw_preferences_row_set_title(self, g_value_get_string(value));
		break;
	case PR_PROP_USE_UNDERLINE:
		adw_preferences_row_set_use_underline(self, g_value_get_boolean(value));
		break;
	case PR_PROP_TITLE_SELECTABLE:
		adw_preferences_row_set_title_selectable(self, g_value_get_boolean(value));
		break;
	case PR_PROP_USE_MARKUP:
		adw_preferences_row_set_use_markup(self, g_value_get_boolean(value));
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
		break;
	}
}

static void adw_preferences_row_dispose(GObject *object)
{
	AdwPreferencesRow *self = ADW_PREFERENCES_ROW(object);
	g_clear_pointer(&pr_priv(self)->title, g_free);
	G_OBJECT_CLASS(adw_preferences_row_parent_class)->dispose(object);
}

static void adw_preferences_row_class_init(AdwPreferencesRowClass *klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS(klass);
	object_class->get_property = adw_preferences_row_get_property;
	object_class->set_property = adw_preferences_row_set_property;
	object_class->dispose = adw_preferences_row_dispose;

	pr_props[PR_PROP_TITLE] =
		g_param_spec_string("title", "Title", "Title", "", G_PARAM_READWRITE);
	pr_props[PR_PROP_USE_UNDERLINE] =
		g_param_spec_boolean("use-underline", "Use underline", "Use underline", FALSE,
				     G_PARAM_READWRITE);
	pr_props[PR_PROP_TITLE_SELECTABLE] =
		g_param_spec_boolean("title-selectable", "Title selectable",
				     "Title selectable", FALSE, G_PARAM_READWRITE);
	pr_props[PR_PROP_USE_MARKUP] =
		g_param_spec_boolean("use-markup", "Use markup", "Use markup", TRUE,
				     G_PARAM_READWRITE);
	g_object_class_install_properties(object_class, N_PR_PROPS, pr_props);
}

static void adw_preferences_row_init(AdwPreferencesRow *self)
{
	AdwPreferencesRowPrivate *priv = pr_priv(self);
	priv->title = g_strdup("");
	priv->use_underline = FALSE;
	priv->title_selectable = FALSE;
	priv->use_markup = TRUE;
}

GtkWidget *adw_preferences_row_new(void)
{
	return g_object_new(ADW_TYPE_PREFERENCES_ROW, NULL);
}

const char *adw_preferences_row_get_title(AdwPreferencesRow *self)
{
	g_return_val_if_fail(ADW_IS_PREFERENCES_ROW(self), NULL);
	return pr_priv(self)->title;
}

void adw_preferences_row_set_title(AdwPreferencesRow *self, const char *title)
{
	g_return_if_fail(ADW_IS_PREFERENCES_ROW(self));
	AdwPreferencesRowPrivate *priv = pr_priv(self);
	if (!title)
		title = "";
	if (g_strcmp0(priv->title, title) == 0)
		return;
	g_free(priv->title);
	priv->title = g_strdup(title);
	g_object_notify_by_pspec(G_OBJECT(self), pr_props[PR_PROP_TITLE]);
}

gboolean adw_preferences_row_get_use_underline(AdwPreferencesRow *self)
{
	g_return_val_if_fail(ADW_IS_PREFERENCES_ROW(self), FALSE);
	return pr_priv(self)->use_underline;
}

void adw_preferences_row_set_use_underline(AdwPreferencesRow *self, gboolean use_underline)
{
	g_return_if_fail(ADW_IS_PREFERENCES_ROW(self));
	AdwPreferencesRowPrivate *priv = pr_priv(self);
	use_underline = use_underline != FALSE;
	if (priv->use_underline == use_underline)
		return;
	priv->use_underline = use_underline;
	g_object_notify_by_pspec(G_OBJECT(self), pr_props[PR_PROP_USE_UNDERLINE]);
}

gboolean adw_preferences_row_get_title_selectable(AdwPreferencesRow *self)
{
	g_return_val_if_fail(ADW_IS_PREFERENCES_ROW(self), FALSE);
	return pr_priv(self)->title_selectable;
}

void adw_preferences_row_set_title_selectable(AdwPreferencesRow *self,
					       gboolean title_selectable)
{
	g_return_if_fail(ADW_IS_PREFERENCES_ROW(self));
	AdwPreferencesRowPrivate *priv = pr_priv(self);
	title_selectable = title_selectable != FALSE;
	if (priv->title_selectable == title_selectable)
		return;
	priv->title_selectable = title_selectable;
	g_object_notify_by_pspec(G_OBJECT(self), pr_props[PR_PROP_TITLE_SELECTABLE]);
}

gboolean adw_preferences_row_get_use_markup(AdwPreferencesRow *self)
{
	g_return_val_if_fail(ADW_IS_PREFERENCES_ROW(self), FALSE);
	return pr_priv(self)->use_markup;
}

void adw_preferences_row_set_use_markup(AdwPreferencesRow *self, gboolean use_markup)
{
	g_return_if_fail(ADW_IS_PREFERENCES_ROW(self));
	AdwPreferencesRowPrivate *priv = pr_priv(self);
	use_markup = use_markup != FALSE;
	if (priv->use_markup == use_markup)
		return;
	priv->use_markup = use_markup;
	g_object_notify_by_pspec(G_OBJECT(self), pr_props[PR_PROP_USE_MARKUP]);
}

/* ================================================================== */
/* AdwButtonRow                                                       */
/* ================================================================== */

struct _AdwButtonRow {
	AdwPreferencesRow parent_instance;
};

typedef struct {
	GtkWidget *box;
	GtkWidget *start_image;
	GtkWidget *title_label;
	GtkWidget *end_image;
	char *start_icon_name;
	char *end_icon_name;
	char *action_name;
	GVariant *action_target;
} AdwButtonRowPrivate;

G_DEFINE_FINAL_TYPE_WITH_PRIVATE(AdwButtonRow, adw_button_row, ADW_TYPE_PREFERENCES_ROW)

enum {
	BR_PROP_0 = 2800,
	BR_PROP_START_ICON_NAME,
	BR_PROP_END_ICON_NAME,
	BR_PROP_ACTION_NAME,
	BR_PROP_ACTION_TARGET,
	N_BR_PROPS
};
enum {
	BR_SIG_ACTIVATED,
	N_BR_SIGNALS
};
static GParamSpec *br_props[N_BR_PROPS];
static guint br_signals[N_BR_SIGNALS];

static AdwButtonRowPrivate *br_priv(AdwButtonRow *self)
{
	return g_type_instance_get_private((GTypeInstance *)self, ADW_TYPE_BUTTON_ROW);
}

static void br_update_title(AdwButtonRow *self)
{
	AdwButtonRowPrivate *priv = br_priv(self);
	if (!priv->title_label)
		return;
	const char *title = adw_preferences_row_get_title(ADW_PREFERENCES_ROW(self));
	if (!title)
		title = "";
	char *display = adw_preferences_row_get_use_markup(ADW_PREFERENCES_ROW(self)) ?
				dtk_adw_strip_markup(title) :
				g_strdup(title);
	gtk_label_set_text(GTK_LABEL(priv->title_label), display ? display : "");
	g_free(display);
}

static void br_update_icons(AdwButtonRow *self)
{
	AdwButtonRowPrivate *priv = br_priv(self);
	gboolean has_start = priv->start_icon_name && *priv->start_icon_name;
	gboolean has_end = priv->end_icon_name && *priv->end_icon_name;
	if (priv->start_image) {
		if (has_start)
			gtk_image_set_from_icon_name(GTK_IMAGE(priv->start_image),
						     priv->start_icon_name);
		gtk_widget_set_visible(priv->start_image, has_start);
	}
	if (priv->end_image) {
		if (has_end)
			gtk_image_set_from_icon_name(GTK_IMAGE(priv->end_image),
						     priv->end_icon_name);
		gtk_widget_set_visible(priv->end_image, has_end);
	}
	dtk_adw_queue_update(GTK_WIDGET(self));
}

static void br_row_changed(GObject *object, GParamSpec *pspec, gpointer user_data)
{
	(void)pspec;
	(void)user_data;
	br_update_title(ADW_BUTTON_ROW(object));
}

static void br_activate(AdwButtonRow *self)
{
	AdwButtonRowPrivate *priv = br_priv(self);
	if (priv->action_name && *priv->action_name)
		gtk_widget_activate_action_variant(GTK_WIDGET(self), priv->action_name,
						   priv->action_target);
	g_signal_emit(self, br_signals[BR_SIG_ACTIVATED], 0);
}

static gboolean adw_button_row_pointer_press(GtkWidget *widget, double x, double y)
{
	if (!gtk_widget_is_sensitive(widget))
		return FALSE;
	if (!gtk_widget_contains(widget, x, y))
		return FALSE;
	gtk_widget_set_state_flags(widget, GTK_STATE_FLAG_ACTIVE, FALSE);
	return TRUE;
}

static gboolean adw_button_row_pointer_release(GtkWidget *widget, double x, double y)
{
	gtk_widget_unset_state_flags(widget, GTK_STATE_FLAG_ACTIVE);
	if (!gtk_widget_is_sensitive(widget))
		return FALSE;
	if (!gtk_widget_contains(widget, x, y))
		return FALSE;
	br_activate(ADW_BUTTON_ROW(widget));
	return TRUE;
}

static void adw_button_row_get_property(GObject *object, guint prop_id, GValue *value,
					GParamSpec *pspec)
{
	(void)pspec;
	AdwButtonRow *self = ADW_BUTTON_ROW(object);
	AdwButtonRowPrivate *priv = br_priv(self);
	switch (prop_id) {
	case BR_PROP_START_ICON_NAME:
		g_value_set_string(value, priv->start_icon_name);
		break;
	case BR_PROP_END_ICON_NAME:
		g_value_set_string(value, priv->end_icon_name);
		break;
	case BR_PROP_ACTION_NAME:
		g_value_set_string(value, priv->action_name);
		break;
	case BR_PROP_ACTION_TARGET:
		g_value_set_boxed(value, priv->action_target);
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
		break;
	}
}

static void adw_button_row_set_property(GObject *object, guint prop_id, const GValue *value,
					GParamSpec *pspec)
{
	(void)pspec;
	AdwButtonRow *self = ADW_BUTTON_ROW(object);
	AdwButtonRowPrivate *priv = br_priv(self);
	switch (prop_id) {
	case BR_PROP_START_ICON_NAME:
		adw_button_row_set_start_icon_name(self, g_value_get_string(value));
		break;
	case BR_PROP_END_ICON_NAME:
		adw_button_row_set_end_icon_name(self, g_value_get_string(value));
		break;
	case BR_PROP_ACTION_NAME: {
		const char *name = g_value_get_string(value);
		if (g_strcmp0(priv->action_name, name) == 0)
			break;
		g_free(priv->action_name);
		priv->action_name = g_strdup(name);
		g_object_notify_by_pspec(G_OBJECT(self), br_props[BR_PROP_ACTION_NAME]);
		break;
	}
	case BR_PROP_ACTION_TARGET: {
		GVariant *v = g_value_get_boxed(value);
		GVariant *old = priv->action_target;
		priv->action_target = v ? g_variant_ref(v) : NULL;
		if (old)
			g_variant_unref(old);
		g_object_notify_by_pspec(G_OBJECT(self), br_props[BR_PROP_ACTION_TARGET]);
		break;
	}
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
		break;
	}
}

static void adw_button_row_dispose(GObject *object)
{
	AdwButtonRow *self = ADW_BUTTON_ROW(object);
	AdwButtonRowPrivate *priv = br_priv(self);
	priv->box = NULL;
	priv->start_image = NULL;
	priv->title_label = NULL;
	priv->end_image = NULL;
	g_clear_pointer(&priv->start_icon_name, g_free);
	g_clear_pointer(&priv->end_icon_name, g_free);
	g_clear_pointer(&priv->action_name, g_free);
	if (priv->action_target) {
		g_variant_unref(priv->action_target);
		priv->action_target = NULL;
	}
	G_OBJECT_CLASS(adw_button_row_parent_class)->dispose(object);
}

static void adw_button_row_class_init(AdwButtonRowClass *klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS(klass);
	GtkWidgetClass *widget_class = GTK_WIDGET_CLASS(klass);
	object_class->get_property = adw_button_row_get_property;
	object_class->set_property = adw_button_row_set_property;
	object_class->dispose = adw_button_row_dispose;
	widget_class->pointer_press = adw_button_row_pointer_press;
	widget_class->pointer_release = adw_button_row_pointer_release;

	br_props[BR_PROP_START_ICON_NAME] =
		g_param_spec_string("start-icon-name", "Start icon name", "Start icon name", "",
				    G_PARAM_READWRITE);
	br_props[BR_PROP_END_ICON_NAME] =
		g_param_spec_string("end-icon-name", "End icon name", "End icon name", "",
				    G_PARAM_READWRITE);
	br_props[BR_PROP_ACTION_NAME] =
		g_param_spec_string("action-name", "Action name", "Action name", NULL,
				    G_PARAM_READWRITE);
	br_props[BR_PROP_ACTION_TARGET] =
		g_param_spec_boxed("action-target", "Action target", "Action target",
				   dtk_variant_boxed_get_type(), G_PARAM_READWRITE);
	g_object_class_install_properties(object_class, N_BR_PROPS, br_props);

	br_signals[BR_SIG_ACTIVATED] =
		g_signal_new("activated", ADW_TYPE_BUTTON_ROW, G_SIGNAL_RUN_LAST, 0, NULL,
			     NULL, NULL, G_TYPE_NONE, 0);
}

static void adw_button_row_init(AdwButtonRow *self)
{
	AdwButtonRowPrivate *priv = br_priv(self);
	priv->start_icon_name = g_strdup("");
	priv->end_icon_name = g_strdup("");
	priv->action_name = NULL;
	priv->action_target = NULL;

	gtk_widget_add_css_class(GTK_WIDGET(self), "button-row");
	gtk_widget_set_can_focus(GTK_WIDGET(self), TRUE);
	gtk_list_box_row_set_activatable(GTK_LIST_BOX_ROW(self), TRUE);

	priv->box = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 12);
	gtk_widget_add_css_class(priv->box, "button-row-box");
	gtk_widget_set_valign(priv->box, GTK_ALIGN_CENTER);

	priv->start_image = gtk_image_new_from_icon_name("");
	gtk_image_set_pixel_size(GTK_IMAGE(priv->start_image), 16);
	gtk_widget_set_valign(priv->start_image, GTK_ALIGN_CENTER);
	gtk_widget_set_visible(priv->start_image, FALSE);
	gtk_widget_set_can_target(priv->start_image, FALSE);
	gtk_widget_add_css_class(priv->start_image, "start-icon");
	gtk_box_append(GTK_BOX(priv->box), priv->start_image);

	priv->title_label = dtk_adw_label_new("", "title");
	gtk_label_set_xalign(GTK_LABEL(priv->title_label), 0.5f);
	gtk_widget_set_hexpand(priv->title_label, TRUE);
	gtk_widget_set_halign(priv->title_label, GTK_ALIGN_FILL);
	gtk_widget_set_valign(priv->title_label, GTK_ALIGN_CENTER);
	gtk_box_append(GTK_BOX(priv->box), priv->title_label);

	priv->end_image = gtk_image_new_from_icon_name("");
	gtk_image_set_pixel_size(GTK_IMAGE(priv->end_image), 16);
	gtk_widget_set_valign(priv->end_image, GTK_ALIGN_CENTER);
	gtk_widget_set_visible(priv->end_image, FALSE);
	gtk_widget_set_can_target(priv->end_image, FALSE);
	gtk_widget_add_css_class(priv->end_image, "end-icon");
	gtk_box_append(GTK_BOX(priv->box), priv->end_image);

	gtk_list_box_row_set_child(GTK_LIST_BOX_ROW(self), priv->box);
	g_signal_connect(self, "notify::title", G_CALLBACK(br_row_changed), NULL);
	g_signal_connect(self, "notify::use-markup", G_CALLBACK(br_row_changed), NULL);
	br_update_title(self);
	br_update_icons(self);
}

GtkWidget *adw_button_row_new(void)
{
	return g_object_new(ADW_TYPE_BUTTON_ROW, NULL);
}

const char *adw_button_row_get_start_icon_name(AdwButtonRow *self)
{
	g_return_val_if_fail(ADW_IS_BUTTON_ROW(self), NULL);
	return br_priv(self)->start_icon_name;
}

void adw_button_row_set_start_icon_name(AdwButtonRow *self, const char *icon_name)
{
	g_return_if_fail(ADW_IS_BUTTON_ROW(self));
	AdwButtonRowPrivate *priv = br_priv(self);
	if (!icon_name)
		icon_name = "";
	if (g_strcmp0(priv->start_icon_name, icon_name) == 0)
		return;
	g_free(priv->start_icon_name);
	priv->start_icon_name = g_strdup(icon_name);
	br_update_icons(self);
	g_object_notify_by_pspec(G_OBJECT(self), br_props[BR_PROP_START_ICON_NAME]);
}

const char *adw_button_row_get_end_icon_name(AdwButtonRow *self)
{
	g_return_val_if_fail(ADW_IS_BUTTON_ROW(self), NULL);
	return br_priv(self)->end_icon_name;
}

void adw_button_row_set_end_icon_name(AdwButtonRow *self, const char *icon_name)
{
	g_return_if_fail(ADW_IS_BUTTON_ROW(self));
	AdwButtonRowPrivate *priv = br_priv(self);
	if (!icon_name)
		icon_name = "";
	if (g_strcmp0(priv->end_icon_name, icon_name) == 0)
		return;
	g_free(priv->end_icon_name);
	priv->end_icon_name = g_strdup(icon_name);
	br_update_icons(self);
	g_object_notify_by_pspec(G_OBJECT(self), br_props[BR_PROP_END_ICON_NAME]);
}

/* ================================================================== */
/* AdwWindowTitle                                                     */
/* ================================================================== */

struct _AdwWindowTitle {
	GtkWidget parent_instance;
};

typedef struct {
	GtkWidget *box;
	GtkWidget *title_label;
	GtkWidget *subtitle_label;
	char *title;
	char *subtitle;
} AdwWindowTitlePrivate;

G_DEFINE_FINAL_TYPE_WITH_PRIVATE(AdwWindowTitle, adw_window_title, GTK_TYPE_WIDGET)

enum {
	WT_PROP_0 = 2900,
	WT_PROP_TITLE,
	WT_PROP_SUBTITLE,
	N_WT_PROPS
};
static GParamSpec *wt_props[N_WT_PROPS];

static AdwWindowTitlePrivate *wt_priv(AdwWindowTitle *self)
{
	return g_type_instance_get_private((GTypeInstance *)self, ADW_TYPE_WINDOW_TITLE);
}

static void wt_update(AdwWindowTitle *self)
{
	AdwWindowTitlePrivate *priv = wt_priv(self);
	if (!priv->box)
		return;
	gtk_label_set_text(GTK_LABEL(priv->title_label), priv->title ? priv->title : "");
	gtk_label_set_text(GTK_LABEL(priv->subtitle_label),
			   priv->subtitle ? priv->subtitle : "");
	gboolean has_sub = priv->subtitle && *priv->subtitle;
	gtk_widget_set_visible(priv->subtitle_label, has_sub);
	gtk_widget_set_visible(priv->title_label, priv->title && *priv->title);
	dtk_adw_queue_update(GTK_WIDGET(self));
}

static void adw_window_title_get_property(GObject *object, guint prop_id, GValue *value,
					  GParamSpec *pspec)
{
	(void)pspec;
	AdwWindowTitle *self = ADW_WINDOW_TITLE(object);
	AdwWindowTitlePrivate *priv = wt_priv(self);
	switch (prop_id) {
	case WT_PROP_TITLE:
		g_value_set_string(value, priv->title);
		break;
	case WT_PROP_SUBTITLE:
		g_value_set_string(value, priv->subtitle);
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
		break;
	}
}

static void adw_window_title_set_property(GObject *object, guint prop_id,
					  const GValue *value, GParamSpec *pspec)
{
	(void)pspec;
	AdwWindowTitle *self = ADW_WINDOW_TITLE(object);
	switch (prop_id) {
	case WT_PROP_TITLE:
		adw_window_title_set_title(self, g_value_get_string(value));
		break;
	case WT_PROP_SUBTITLE:
		adw_window_title_set_subtitle(self, g_value_get_string(value));
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
		break;
	}
}

static void adw_window_title_measure(GtkWidget *widget, GtkOrientation orientation,
				     int for_size, int *minimum, int *natural,
				     int *minimum_baseline, int *natural_baseline)
{
	AdwWindowTitle *self = ADW_WINDOW_TITLE(widget);
	AdwWindowTitlePrivate *priv = wt_priv(self);
	int cmin = 0, cnat = 0, cminb = -1, cnatb = -1;
	if (priv->box && gtk_widget_should_layout(priv->box)) {
		const DtkCssStyle *css = dtk_widget_get_css_style(widget);
		int child_for = for_size;
		if (for_size >= 0) {
			int pad = orientation == GTK_ORIENTATION_HORIZONTAL ?
					  css->padding_left + css->padding_right :
					  css->padding_top + css->padding_bottom;
			child_for = for_size - pad;
			if (child_for < 0)
				child_for = 0;
		}
		gtk_widget_measure(priv->box, orientation, child_for, &cmin, &cnat, &cminb,
				   &cnatb);
	}
	const DtkCssStyle *css = dtk_widget_get_css_style(widget);
	int pad = orientation == GTK_ORIENTATION_HORIZONTAL ?
			  css->padding_left + css->padding_right :
			  css->padding_top + css->padding_bottom;
	int floor = orientation == GTK_ORIENTATION_HORIZONTAL ? css->min_width :
								       css->min_height;
	int min = cmin + pad;
	int nat = cnat + pad;
	if (min < floor)
		min = floor;
	if (nat < min)
		nat = min;
	if (minimum)
		*minimum = min;
	if (natural)
		*natural = nat;
	if (minimum_baseline)
		*minimum_baseline = cminb;
	if (natural_baseline)
		*natural_baseline = cnatb;
}

static void adw_window_title_size_allocate(GtkWidget *widget, int width, int height,
					   int baseline)
{
	AdwWindowTitle *self = ADW_WINDOW_TITLE(widget);
	AdwWindowTitlePrivate *priv = wt_priv(self);
	if (!priv->box || !gtk_widget_should_layout(priv->box))
		return;
	const DtkCssStyle *css = dtk_widget_get_css_style(widget);
	int cw = width - css->padding_left - css->padding_right;
	int ch = height - css->padding_top - css->padding_bottom;
	if (cw < 0)
		cw = 0;
	if (ch < 0)
		ch = 0;
	dtk_widget_layout_child(widget, priv->box, css->padding_left, css->padding_top, cw,
				ch, baseline);
}

static void adw_window_title_snapshot(GtkWidget *widget, GtkSnapshot *snapshot)
{
	dtk_widget_paint_background(widget, snapshot, 0.0f);
	dtk_widget_snapshot_children(widget, snapshot);
}

static void adw_window_title_dispose(GObject *object)
{
	AdwWindowTitle *self = ADW_WINDOW_TITLE(object);
	AdwWindowTitlePrivate *priv = wt_priv(self);
	priv->box = NULL;
	priv->title_label = NULL;
	priv->subtitle_label = NULL;
	g_clear_pointer(&priv->title, g_free);
	g_clear_pointer(&priv->subtitle, g_free);
	G_OBJECT_CLASS(adw_window_title_parent_class)->dispose(object);
}

static void adw_window_title_class_init(AdwWindowTitleClass *klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS(klass);
	GtkWidgetClass *widget_class = GTK_WIDGET_CLASS(klass);
	object_class->get_property = adw_window_title_get_property;
	object_class->set_property = adw_window_title_set_property;
	object_class->dispose = adw_window_title_dispose;
	widget_class->measure = adw_window_title_measure;
	widget_class->size_allocate = adw_window_title_size_allocate;
	widget_class->snapshot = adw_window_title_snapshot;
	gtk_widget_class_set_css_name(widget_class, "windowtitle");

	wt_props[WT_PROP_TITLE] =
		g_param_spec_string("title", "Title", "Title", "", G_PARAM_READWRITE);
	wt_props[WT_PROP_SUBTITLE] =
		g_param_spec_string("subtitle", "Subtitle", "Subtitle", "",
				    G_PARAM_READWRITE);
	g_object_class_install_properties(object_class, N_WT_PROPS, wt_props);
}

static void adw_window_title_init(AdwWindowTitle *self)
{
	AdwWindowTitlePrivate *priv = wt_priv(self);
	priv->title = g_strdup("");
	priv->subtitle = g_strdup("");
	priv->box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
	gtk_widget_set_valign(priv->box, GTK_ALIGN_CENTER);
	gtk_widget_add_css_class(priv->box, "windowtitle-box");
	gtk_widget_set_parent(priv->box, GTK_WIDGET(self));

	priv->title_label = dtk_adw_label_new("", "title");
	gtk_label_set_xalign(GTK_LABEL(priv->title_label), 0.5f);
	gtk_label_set_ellipsize(GTK_LABEL(priv->title_label), PANGO_ELLIPSIZE_END);
	gtk_widget_set_visible(priv->title_label, FALSE);
	gtk_box_append(GTK_BOX(priv->box), priv->title_label);

	priv->subtitle_label = dtk_adw_label_new("", "subtitle");
	gtk_label_set_xalign(GTK_LABEL(priv->subtitle_label), 0.5f);
	gtk_label_set_ellipsize(GTK_LABEL(priv->subtitle_label), PANGO_ELLIPSIZE_END);
	gtk_widget_set_visible(priv->subtitle_label, FALSE);
	gtk_box_append(GTK_BOX(priv->box), priv->subtitle_label);
}

GtkWidget *adw_window_title_new(const char *title, const char *subtitle)
{
	GtkWidget *widget = g_object_new(ADW_TYPE_WINDOW_TITLE, NULL);
	adw_window_title_set_title(ADW_WINDOW_TITLE(widget), title);
	adw_window_title_set_subtitle(ADW_WINDOW_TITLE(widget), subtitle);
	return widget;
}

const char *adw_window_title_get_title(AdwWindowTitle *self)
{
	g_return_val_if_fail(ADW_IS_WINDOW_TITLE(self), NULL);
	return wt_priv(self)->title;
}

void adw_window_title_set_title(AdwWindowTitle *self, const char *title)
{
	g_return_if_fail(ADW_IS_WINDOW_TITLE(self));
	AdwWindowTitlePrivate *priv = wt_priv(self);
	if (!title)
		title = "";
	if (g_strcmp0(priv->title, title) == 0)
		return;
	g_free(priv->title);
	priv->title = g_strdup(title);
	wt_update(self);
	g_object_notify_by_pspec(G_OBJECT(self), wt_props[WT_PROP_TITLE]);
}

const char *adw_window_title_get_subtitle(AdwWindowTitle *self)
{
	g_return_val_if_fail(ADW_IS_WINDOW_TITLE(self), NULL);
	return wt_priv(self)->subtitle;
}

void adw_window_title_set_subtitle(AdwWindowTitle *self, const char *subtitle)
{
	g_return_if_fail(ADW_IS_WINDOW_TITLE(self));
	AdwWindowTitlePrivate *priv = wt_priv(self);
	if (!subtitle)
		subtitle = "";
	if (g_strcmp0(priv->subtitle, subtitle) == 0)
		return;
	g_free(priv->subtitle);
	priv->subtitle = g_strdup(subtitle);
	wt_update(self);
	g_object_notify_by_pspec(G_OBJECT(self), wt_props[WT_PROP_SUBTITLE]);
}
