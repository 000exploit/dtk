/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * AdwToggle, AdwToggleGroup and AdwCarousel.
 */
#include "adw-private.h"
#include "dtk-animation.h"

#include <math.h>
#include <string.h>

/* ================================================================== */
/* AdwToggle                                                          */
/* ================================================================== */

struct _AdwToggle {
	GObject parent_instance;
	AdwToggleGroup *group; /* borrowed */
	GtkWidget *button;     /* borrowed, owned by group */
	char *name;
	char *label;
	char *icon_name;
	char *tooltip;
	char *description;
	GtkWidget *child; /* owned */
	gboolean use_underline;
	gboolean enabled;
};

G_DEFINE_FINAL_TYPE(AdwToggle, adw_toggle, G_TYPE_OBJECT)

enum {
	TOGGLE_PROP_0 = 3000,
	TOGGLE_PROP_NAME,
	TOGGLE_PROP_LABEL,
	TOGGLE_PROP_USE_UNDERLINE,
	TOGGLE_PROP_ICON_NAME,
	TOGGLE_PROP_TOOLTIP,
	TOGGLE_PROP_DESCRIPTION,
	TOGGLE_PROP_CHILD,
	TOGGLE_PROP_ENABLED,
	N_TOGGLE_PROPS
};
static GParamSpec *toggle_props[N_TOGGLE_PROPS];

static void toggle_group_sync_toggle(AdwToggleGroup *group, guint index);

static void adw_toggle_get_property(GObject *object, guint prop_id, GValue *value,
				    GParamSpec *pspec)
{
	(void)pspec;
	AdwToggle *self = ADW_TOGGLE(object);
	switch (prop_id) {
	case TOGGLE_PROP_NAME:
		g_value_set_string(value, self->name);
		break;
	case TOGGLE_PROP_LABEL:
		g_value_set_string(value, self->label);
		break;
	case TOGGLE_PROP_USE_UNDERLINE:
		g_value_set_boolean(value, self->use_underline);
		break;
	case TOGGLE_PROP_ICON_NAME:
		g_value_set_string(value, self->icon_name);
		break;
	case TOGGLE_PROP_TOOLTIP:
		g_value_set_string(value, self->tooltip);
		break;
	case TOGGLE_PROP_DESCRIPTION:
		g_value_set_string(value, self->description);
		break;
	case TOGGLE_PROP_CHILD:
		g_value_set_object(value, self->child);
		break;
	case TOGGLE_PROP_ENABLED:
		g_value_set_boolean(value, self->enabled);
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
		break;
	}
}

static void adw_toggle_set_property(GObject *object, guint prop_id, const GValue *value,
				    GParamSpec *pspec)
{
	(void)pspec;
	AdwToggle *self = ADW_TOGGLE(object);
	switch (prop_id) {
	case TOGGLE_PROP_NAME:
		adw_toggle_set_name(self, g_value_get_string(value));
		break;
	case TOGGLE_PROP_LABEL:
		adw_toggle_set_label(self, g_value_get_string(value));
		break;
	case TOGGLE_PROP_USE_UNDERLINE:
		adw_toggle_set_use_underline(self, g_value_get_boolean(value));
		break;
	case TOGGLE_PROP_ICON_NAME:
		adw_toggle_set_icon_name(self, g_value_get_string(value));
		break;
	case TOGGLE_PROP_TOOLTIP:
		adw_toggle_set_tooltip(self, g_value_get_string(value));
		break;
	case TOGGLE_PROP_DESCRIPTION:
		adw_toggle_set_description(self, g_value_get_string(value));
		break;
	case TOGGLE_PROP_CHILD:
		adw_toggle_set_child(self, g_value_get_object(value));
		break;
	case TOGGLE_PROP_ENABLED:
		adw_toggle_set_enabled(self, g_value_get_boolean(value));
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
		break;
	}
}

static void adw_toggle_dispose(GObject *object)
{
	AdwToggle *self = ADW_TOGGLE(object);
	if (self->child) {
		if (gtk_widget_get_parent(self->child))
			gtk_widget_unparent(self->child);
		g_clear_object(&self->child);
	}
	g_clear_pointer(&self->name, g_free);
	g_clear_pointer(&self->label, g_free);
	g_clear_pointer(&self->icon_name, g_free);
	g_clear_pointer(&self->tooltip, g_free);
	g_clear_pointer(&self->description, g_free);
	G_OBJECT_CLASS(adw_toggle_parent_class)->dispose(object);
}

static void adw_toggle_class_init(AdwToggleClass *klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS(klass);
	object_class->get_property = adw_toggle_get_property;
	object_class->set_property = adw_toggle_set_property;
	object_class->dispose = adw_toggle_dispose;

	toggle_props[TOGGLE_PROP_NAME] =
		g_param_spec_string("name", "Name", "Toggle name", NULL, G_PARAM_READWRITE);
	toggle_props[TOGGLE_PROP_LABEL] =
		g_param_spec_string("label", "Label", "Toggle label", NULL, G_PARAM_READWRITE);
	toggle_props[TOGGLE_PROP_USE_UNDERLINE] =
		g_param_spec_boolean("use-underline", "Use underline", "Use underline", FALSE,
				     G_PARAM_READWRITE);
	toggle_props[TOGGLE_PROP_ICON_NAME] =
		g_param_spec_string("icon-name", "Icon name", "Icon name", NULL,
				    G_PARAM_READWRITE);
	toggle_props[TOGGLE_PROP_TOOLTIP] =
		g_param_spec_string("tooltip", "Tooltip", "Tooltip", "", G_PARAM_READWRITE);
	toggle_props[TOGGLE_PROP_DESCRIPTION] =
		g_param_spec_string("description", "Description", "Description", "",
				    G_PARAM_READWRITE);
	toggle_props[TOGGLE_PROP_CHILD] =
		g_param_spec_object("child", "Child", "Custom child", GTK_TYPE_WIDGET,
				    G_PARAM_READWRITE);
	toggle_props[TOGGLE_PROP_ENABLED] =
		g_param_spec_boolean("enabled", "Enabled", "Enabled", TRUE,
				     G_PARAM_READWRITE);
	g_object_class_install_properties(object_class, N_TOGGLE_PROPS, toggle_props);
}

static void adw_toggle_init(AdwToggle *self)
{
	self->group = NULL;
	self->button = NULL;
	self->name = NULL;
	self->label = NULL;
	self->icon_name = NULL;
	self->tooltip = g_strdup("");
	self->description = g_strdup("");
	self->child = NULL;
	self->use_underline = FALSE;
	self->enabled = TRUE;
}

AdwToggle *adw_toggle_new(void)
{
	return g_object_new(ADW_TYPE_TOGGLE, NULL);
}

static void toggle_changed(AdwToggle *self)
{
	if (!self->group)
		return;
	guint index = adw_toggle_get_index(self);
	if (index != G_MAXUINT) {
		toggle_group_sync_toggle(self->group, index);
		/* Name changes can affect active-name lookup/notify. */
		g_object_notify(G_OBJECT(self->group), "active-name");
	}
}

const char *adw_toggle_get_name(AdwToggle *self)
{
	g_return_val_if_fail(ADW_IS_TOGGLE(self), NULL);
	return self->name;
}

void adw_toggle_set_name(AdwToggle *self, const char *name)
{
	g_return_if_fail(ADW_IS_TOGGLE(self));
	if (g_strcmp0(self->name, name) == 0)
		return;
	g_free(self->name);
	self->name = g_strdup(name);
	g_object_notify_by_pspec(G_OBJECT(self), toggle_props[TOGGLE_PROP_NAME]);
	toggle_changed(self);
}

const char *adw_toggle_get_label(AdwToggle *self)
{
	g_return_val_if_fail(ADW_IS_TOGGLE(self), NULL);
	return self->label;
}

void adw_toggle_set_label(AdwToggle *self, const char *label)
{
	g_return_if_fail(ADW_IS_TOGGLE(self));
	if (g_strcmp0(self->label, label) == 0)
		return;
	g_free(self->label);
	self->label = g_strdup(label);
	g_object_notify_by_pspec(G_OBJECT(self), toggle_props[TOGGLE_PROP_LABEL]);
	toggle_changed(self);
}

gboolean adw_toggle_get_use_underline(AdwToggle *self)
{
	g_return_val_if_fail(ADW_IS_TOGGLE(self), FALSE);
	return self->use_underline;
}

void adw_toggle_set_use_underline(AdwToggle *self, gboolean use_underline)
{
	g_return_if_fail(ADW_IS_TOGGLE(self));
	use_underline = use_underline != FALSE;
	if (self->use_underline == use_underline)
		return;
	self->use_underline = use_underline;
	g_object_notify_by_pspec(G_OBJECT(self), toggle_props[TOGGLE_PROP_USE_UNDERLINE]);
	toggle_changed(self);
}

const char *adw_toggle_get_icon_name(AdwToggle *self)
{
	g_return_val_if_fail(ADW_IS_TOGGLE(self), NULL);
	return self->icon_name;
}

void adw_toggle_set_icon_name(AdwToggle *self, const char *icon_name)
{
	g_return_if_fail(ADW_IS_TOGGLE(self));
	if (g_strcmp0(self->icon_name, icon_name) == 0)
		return;
	g_free(self->icon_name);
	self->icon_name = g_strdup(icon_name);
	g_object_notify_by_pspec(G_OBJECT(self), toggle_props[TOGGLE_PROP_ICON_NAME]);
	toggle_changed(self);
}

const char *adw_toggle_get_tooltip(AdwToggle *self)
{
	g_return_val_if_fail(ADW_IS_TOGGLE(self), NULL);
	return self->tooltip;
}

void adw_toggle_set_tooltip(AdwToggle *self, const char *tooltip)
{
	g_return_if_fail(ADW_IS_TOGGLE(self));
	if (!tooltip)
		tooltip = "";
	if (g_strcmp0(self->tooltip, tooltip) == 0)
		return;
	g_free(self->tooltip);
	self->tooltip = g_strdup(tooltip);
	g_object_notify_by_pspec(G_OBJECT(self), toggle_props[TOGGLE_PROP_TOOLTIP]);
	toggle_changed(self);
}

const char *adw_toggle_get_description(AdwToggle *self)
{
	g_return_val_if_fail(ADW_IS_TOGGLE(self), NULL);
	return self->description;
}

void adw_toggle_set_description(AdwToggle *self, const char *description)
{
	g_return_if_fail(ADW_IS_TOGGLE(self));
	if (!description)
		description = "";
	if (g_strcmp0(self->description, description) == 0)
		return;
	g_free(self->description);
	self->description = g_strdup(description);
	g_object_notify_by_pspec(G_OBJECT(self), toggle_props[TOGGLE_PROP_DESCRIPTION]);
}

GtkWidget *adw_toggle_get_child(AdwToggle *self)
{
	g_return_val_if_fail(ADW_IS_TOGGLE(self), NULL);
	return self->child;
}

void adw_toggle_set_child(AdwToggle *self, GtkWidget *child)
{
	g_return_if_fail(ADW_IS_TOGGLE(self));
	g_return_if_fail(!child || GTK_IS_WIDGET(child));
	if (self->child == child)
		return;
	if (child && self->group) {
		g_warning("adw_toggle_set_child: cannot set a custom child on a toggle group child");
		return;
	}
	if (self->child) {
		if (gtk_widget_get_parent(self->child))
			gtk_widget_unparent(self->child);
		g_clear_object(&self->child);
	}
	if (child) {
		if (gtk_widget_get_parent(child) != NULL) {
			g_warning("adw_toggle_set_child: child already has a parent");
			return;
		}
		if (g_object_is_floating(child))
			g_object_ref_sink(child);
		else
			g_object_ref(child);
		self->child = child;
	}
	g_object_notify_by_pspec(G_OBJECT(self), toggle_props[TOGGLE_PROP_CHILD]);
	toggle_changed(self);
}

gboolean adw_toggle_get_enabled(AdwToggle *self)
{
	g_return_val_if_fail(ADW_IS_TOGGLE(self), TRUE);
	return self->enabled;
}

void adw_toggle_set_enabled(AdwToggle *self, gboolean enabled)
{
	g_return_if_fail(ADW_IS_TOGGLE(self));
	enabled = enabled != FALSE;
	if (self->enabled == enabled)
		return;
	self->enabled = enabled;
	g_object_notify_by_pspec(G_OBJECT(self), toggle_props[TOGGLE_PROP_ENABLED]);
	toggle_changed(self);
}

/* ================================================================== */
/* AdwToggleGroup                                                     */
/* ================================================================== */

struct _AdwToggleGroup {
	GtkWidget parent_instance;
};

typedef struct {
	GPtrArray *toggles; /* AdwToggle* owned (one ref each) */
	GtkWidget *box;
	guint active;
	gboolean homogeneous;
	gboolean can_shrink;
	GtkOrientation orientation;
} AdwToggleGroupPrivate;

G_DEFINE_FINAL_TYPE_WITH_PRIVATE(AdwToggleGroup, adw_toggle_group, GTK_TYPE_WIDGET)

enum {
	TG_PROP_0 = 3100,
	TG_PROP_N_TOGGLES,
	TG_PROP_ACTIVE,
	TG_PROP_ACTIVE_NAME,
	TG_PROP_HOMOGENEOUS,
	TG_PROP_CAN_SHRINK,
	TG_PROP_TOGGLES,
	TG_PROP_ORIENTATION,
	N_TG_PROPS
};
static GParamSpec *tg_props[N_TG_PROPS];

static AdwToggleGroupPrivate *tg_priv(AdwToggleGroup *self)
{
	return g_type_instance_get_private((GTypeInstance *)self, ADW_TYPE_TOGGLE_GROUP);
}

static guint toggle_group_index_of(AdwToggleGroup *group, AdwToggle *toggle)
{
	AdwToggleGroupPrivate *priv = tg_priv(group);
	if (!priv->toggles)
		return G_MAXUINT;
	for (guint i = 0; i < priv->toggles->len; i++) {
		if (g_ptr_array_index(priv->toggles, i) == toggle)
			return i;
	}
	return G_MAXUINT;
}

guint adw_toggle_get_index(AdwToggle *self)
{
	g_return_val_if_fail(ADW_IS_TOGGLE(self), G_MAXUINT);
	if (!self->group)
		return G_MAXUINT;
	return toggle_group_index_of(self->group, self);
}

static const char *toggle_group_active_name(AdwToggleGroup *group)
{
	AdwToggleGroupPrivate *priv = tg_priv(group);
	if (priv->active == G_MAXUINT || priv->active >= priv->toggles->len)
		return NULL;
	AdwToggle *toggle = g_ptr_array_index(priv->toggles, priv->active);
	return toggle->name;
}

static void toggle_group_sync_toggle(AdwToggleGroup *group, guint index)
{
	AdwToggleGroupPrivate *priv = tg_priv(group);
	if (!priv->toggles || index >= priv->toggles->len)
		return;
	AdwToggle *toggle = g_ptr_array_index(priv->toggles, index);
	GtkWidget *button = toggle->button;
	if (!button)
		return;
	gboolean is_active = priv->active == index;
	if (is_active)
		gtk_widget_set_state_flags(button, GTK_STATE_FLAG_CHECKED, FALSE);
	else
		gtk_widget_unset_state_flags(button, GTK_STATE_FLAG_CHECKED);

	/* Replace button content. */
	GtkWidget *old = gtk_button_get_child(GTK_BUTTON(button));
	if (old)
		gtk_button_set_child(GTK_BUTTON(button), NULL);

	gboolean has_icon = toggle->icon_name && *toggle->icon_name;
	gboolean has_label = toggle->label && *toggle->label;
	gtk_widget_remove_css_class(button, "image-button");
	gtk_widget_remove_css_class(button, "text-button");
	gtk_widget_remove_css_class(button, "image-text-button");

	if (toggle->child) {
		gtk_button_set_child(GTK_BUTTON(button), toggle->child);
		if (has_icon && has_label)
			gtk_widget_add_css_class(button, "image-text-button");
		else if (has_icon)
			gtk_widget_add_css_class(button, "image-button");
		else
			gtk_widget_add_css_class(button, "text-button");
	} else {
		GtkWidget *content = adw_button_content_new();
		if (has_icon)
			adw_button_content_set_icon_name(ADW_BUTTON_CONTENT(content),
							 toggle->icon_name);
		if (has_label)
			adw_button_content_set_label(ADW_BUTTON_CONTENT(content),
						     toggle->label);
		adw_button_content_set_use_underline(ADW_BUTTON_CONTENT(content),
						     toggle->use_underline);
		gtk_button_set_child(GTK_BUTTON(button), content);
		if (has_icon && has_label)
			gtk_widget_add_css_class(button, "image-text-button");
		else if (has_icon)
			gtk_widget_add_css_class(button, "image-button");
		else
			gtk_widget_add_css_class(button, "text-button");
	}

	const char *tooltip = toggle->tooltip && *toggle->tooltip ? toggle->tooltip : NULL;
	if (!tooltip && has_icon && has_label)
		tooltip = toggle->label;
	if (tooltip && *tooltip)
		gtk_widget_set_tooltip_text(button, tooltip);
	else
		gtk_widget_set_tooltip_text(button, NULL);
	gtk_widget_set_sensitive(button, toggle->enabled);
	gtk_widget_set_visible(button, TRUE);
}

static void toggle_group_set_active_internal(AdwToggleGroup *group, guint active,
					     gboolean notify)
{
	AdwToggleGroupPrivate *priv = tg_priv(group);
	guint n = priv->toggles ? priv->toggles->len : 0;
	if (active >= n)
		active = G_MAXUINT;
	if (priv->active == active)
		return;
	priv->active = active;
	for (guint i = 0; i < n; i++)
		toggle_group_sync_toggle(group, i);
	if (notify) {
		g_object_notify_by_pspec(G_OBJECT(group), tg_props[TG_PROP_ACTIVE]);
		g_object_notify_by_pspec(G_OBJECT(group), tg_props[TG_PROP_ACTIVE_NAME]);
	}
	dtk_adw_queue_update(GTK_WIDGET(group));
}

static void toggle_button_clicked(GtkButton *button, gpointer user_data)
{
	(void)button;
	AdwToggle *toggle = ADW_TOGGLE(user_data);
	if (!toggle->group)
		return;
	guint index = toggle_group_index_of(toggle->group, toggle);
	if (index != G_MAXUINT)
		toggle_group_set_active_internal(toggle->group, index, TRUE);
}

/* DTK boxes are horizontal for toggle groups; orientation is stored as
 * metadata (GtkOrientable is not implemented in DTK). */
static void adw_toggle_group_get_property(GObject *object, guint prop_id, GValue *value,
					  GParamSpec *pspec)
{
	(void)pspec;
	AdwToggleGroup *self = ADW_TOGGLE_GROUP(object);
	AdwToggleGroupPrivate *priv = tg_priv(self);
	switch (prop_id) {
	case TG_PROP_N_TOGGLES:
		g_value_set_uint(value, priv->toggles ? priv->toggles->len : 0);
		break;
	case TG_PROP_ACTIVE:
		g_value_set_uint(value, priv->active);
		break;
	case TG_PROP_ACTIVE_NAME:
		g_value_set_string(value, toggle_group_active_name(self));
		break;
	case TG_PROP_HOMOGENEOUS:
		g_value_set_boolean(value, priv->homogeneous);
		break;
	case TG_PROP_CAN_SHRINK:
		g_value_set_boolean(value, priv->can_shrink);
		break;
	case TG_PROP_TOGGLES:
		g_value_set_pointer(value, NULL);
		break;
	case TG_PROP_ORIENTATION:
		g_value_set_int(value, (int)priv->orientation);
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
		break;
	}
}

static void adw_toggle_group_set_property(GObject *object, guint prop_id,
					  const GValue *value, GParamSpec *pspec)
{
	(void)pspec;
	AdwToggleGroup *self = ADW_TOGGLE_GROUP(object);
	switch (prop_id) {
	case TG_PROP_ACTIVE:
		adw_toggle_group_set_active(self, g_value_get_uint(value));
		break;
	case TG_PROP_ACTIVE_NAME:
		adw_toggle_group_set_active_name(self, g_value_get_string(value));
		break;
	case TG_PROP_HOMOGENEOUS:
		adw_toggle_group_set_homogeneous(self, g_value_get_boolean(value));
		break;
	case TG_PROP_CAN_SHRINK:
		adw_toggle_group_set_can_shrink(self, g_value_get_boolean(value));
		break;
	case TG_PROP_ORIENTATION:
		tg_priv(self)->orientation = g_value_get_int(value) == GTK_ORIENTATION_VERTICAL ?
						     GTK_ORIENTATION_VERTICAL :
						     GTK_ORIENTATION_HORIZONTAL;
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
		break;
	}
}

static void adw_toggle_group_measure(GtkWidget *widget, GtkOrientation orientation,
				     int for_size, int *minimum, int *natural,
				     int *minimum_baseline, int *natural_baseline)
{
	AdwToggleGroup *self = ADW_TOGGLE_GROUP(widget);
	AdwToggleGroupPrivate *priv = tg_priv(self);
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

static void adw_toggle_group_size_allocate(GtkWidget *widget, int width, int height,
					   int baseline)
{
	AdwToggleGroup *self = ADW_TOGGLE_GROUP(widget);
	AdwToggleGroupPrivate *priv = tg_priv(self);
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

static void adw_toggle_group_snapshot(GtkWidget *widget, GtkSnapshot *snapshot)
{
	dtk_widget_paint_background(widget, snapshot, 9.0f);
	dtk_widget_snapshot_children(widget, snapshot);
}

static void adw_toggle_group_dispose(GObject *object)
{
	AdwToggleGroup *self = ADW_TOGGLE_GROUP(object);
	AdwToggleGroupPrivate *priv = tg_priv(self);
	priv->box = NULL;
	if (priv->toggles) {
		for (guint i = 0; i < priv->toggles->len; i++) {
			AdwToggle *toggle = g_ptr_array_index(priv->toggles, i);
			if (!toggle)
				continue;
			if (toggle->button) {
				GtkWidget *button = toggle->button;
				toggle->button = NULL;
				if (gtk_widget_get_parent(button))
					gtk_widget_unparent(button);
			}
			toggle->group = NULL;
			g_object_unref(toggle);
		}
		g_ptr_array_set_size(priv->toggles, 0);
	}
	G_OBJECT_CLASS(adw_toggle_group_parent_class)->dispose(object);
}

static void adw_toggle_group_finalize(GObject *object)
{
	AdwToggleGroup *self = ADW_TOGGLE_GROUP(object);
	AdwToggleGroupPrivate *priv = tg_priv(self);
	g_clear_pointer(&priv->toggles, g_ptr_array_unref);
	G_OBJECT_CLASS(adw_toggle_group_parent_class)->finalize(object);
}

static void adw_toggle_group_class_init(AdwToggleGroupClass *klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS(klass);
	GtkWidgetClass *widget_class = GTK_WIDGET_CLASS(klass);
	object_class->get_property = adw_toggle_group_get_property;
	object_class->set_property = adw_toggle_group_set_property;
	object_class->dispose = adw_toggle_group_dispose;
	object_class->finalize = adw_toggle_group_finalize;
	widget_class->measure = adw_toggle_group_measure;
	widget_class->size_allocate = adw_toggle_group_size_allocate;
	widget_class->snapshot = adw_toggle_group_snapshot;
	gtk_widget_class_set_css_name(widget_class, "toggle-group");

	tg_props[TG_PROP_N_TOGGLES] =
		g_param_spec_uint("n-toggles", "Number of toggles", "Number of toggles", 0,
				  G_MAXUINT, 0, G_PARAM_READABLE);
	tg_props[TG_PROP_ACTIVE] =
		g_param_spec_uint("active", "Active", "Active toggle index", 0, G_MAXUINT,
				  G_MAXUINT, G_PARAM_READWRITE);
	tg_props[TG_PROP_ACTIVE_NAME] =
		g_param_spec_string("active-name", "Active name", "Active toggle name", NULL,
				    G_PARAM_READWRITE);
	tg_props[TG_PROP_HOMOGENEOUS] =
		g_param_spec_boolean("homogeneous", "Homogeneous", "Equal toggle sizes",
				     FALSE, G_PARAM_READWRITE);
	tg_props[TG_PROP_CAN_SHRINK] =
		g_param_spec_boolean("can-shrink", "Can shrink", "Can shrink", TRUE,
				     G_PARAM_READWRITE);
	tg_props[TG_PROP_TOGGLES] =
		g_param_spec_pointer("toggles", "Toggles", "Selection model (DTK: NULL)",
				     G_PARAM_READABLE);
	tg_props[TG_PROP_ORIENTATION] =
		g_param_spec_int("orientation", "Orientation", "Orientation",
				 GTK_ORIENTATION_HORIZONTAL, GTK_ORIENTATION_VERTICAL,
				 GTK_ORIENTATION_HORIZONTAL, G_PARAM_READWRITE);
	g_object_class_install_properties(object_class, N_TG_PROPS, tg_props);
}

static void adw_toggle_group_init(AdwToggleGroup *self)
{
	AdwToggleGroupPrivate *priv = tg_priv(self);
	priv->toggles = g_ptr_array_new();
	priv->box = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 3);
	gtk_widget_add_css_class(priv->box, "toggle-group-box");
	gtk_widget_set_parent(priv->box, GTK_WIDGET(self));
	priv->active = G_MAXUINT;
	priv->homogeneous = FALSE;
	priv->can_shrink = TRUE;
	priv->orientation = GTK_ORIENTATION_HORIZONTAL;
}

GtkWidget *adw_toggle_group_new(void)
{
	return g_object_new(ADW_TYPE_TOGGLE_GROUP, NULL);
}

void adw_toggle_group_add(AdwToggleGroup *self, AdwToggle *toggle)
{
	g_return_if_fail(ADW_IS_TOGGLE_GROUP(self));
	g_return_if_fail(ADW_IS_TOGGLE(toggle));
	if (toggle->group) {
		g_warning("adw_toggle_group_add: toggle is already in a group");
		return;
	}
	AdwToggleGroupPrivate *priv = tg_priv(self);
	toggle->group = self;
	g_ptr_array_add(priv->toggles, toggle);
	guint index = priv->toggles->len - 1;

	GtkWidget *button = gtk_button_new();
	gtk_widget_add_css_class(button, "toggle");
	gtk_widget_add_css_class(button, "flat");
	gtk_widget_set_valign(button, GTK_ALIGN_CENTER);
	gtk_widget_set_hexpand(button, priv->homogeneous);
	toggle->button = button;
	g_signal_connect(button, "clicked", G_CALLBACK(toggle_button_clicked), toggle);
	gtk_box_append(GTK_BOX(priv->box), button);
	toggle_group_sync_toggle(self, index);
	g_object_notify_by_pspec(G_OBJECT(self), tg_props[TG_PROP_N_TOGGLES]);

	if (priv->active == G_MAXUINT && priv->toggles->len == 1)
		toggle_group_set_active_internal(self, 0, TRUE);
	else
		toggle_group_sync_toggle(self, index);
	dtk_adw_queue_update(GTK_WIDGET(self));
}

void adw_toggle_group_remove(AdwToggleGroup *self, AdwToggle *toggle)
{
	g_return_if_fail(ADW_IS_TOGGLE_GROUP(self));
	g_return_if_fail(ADW_IS_TOGGLE(toggle));
	AdwToggleGroupPrivate *priv = tg_priv(self);
	guint index = toggle_group_index_of(self, toggle);
	if (index == G_MAXUINT)
		return;
	guint old_active = priv->active;
	guint old_n = priv->toggles->len;

	/* Detach the button first so custom children return to the toggle. */
	GtkWidget *button = toggle->button;
	toggle->button = NULL;
	toggle->group = NULL;
	if (button) {
		if (gtk_widget_get_parent(button))
			gtk_widget_unparent(button);
	}
	g_ptr_array_remove_index(priv->toggles, index);
	/* Toggle owns the reference passed to add. */
	g_object_unref(toggle);

	if (priv->toggles->len == 0) {
		priv->active = G_MAXUINT;
	} else if (old_active == index) {
		priv->active = G_MAXUINT;
	} else if (old_active != G_MAXUINT && old_active > index) {
		priv->active = old_active - 1;
	}
	g_object_notify_by_pspec(G_OBJECT(self), tg_props[TG_PROP_N_TOGGLES]);
	if (priv->active != old_active || old_n != priv->toggles->len) {
		g_object_notify_by_pspec(G_OBJECT(self), tg_props[TG_PROP_ACTIVE]);
		g_object_notify_by_pspec(G_OBJECT(self), tg_props[TG_PROP_ACTIVE_NAME]);
	}
	for (guint i = 0; i < priv->toggles->len; i++)
		toggle_group_sync_toggle(self, i);
	dtk_adw_queue_update(GTK_WIDGET(self));
}

void adw_toggle_group_remove_all(AdwToggleGroup *self)
{
	g_return_if_fail(ADW_IS_TOGGLE_GROUP(self));
	AdwToggleGroupPrivate *priv = tg_priv(self);
	while (priv->toggles->len > 0) {
		AdwToggle *toggle = g_ptr_array_index(priv->toggles, priv->toggles->len - 1);
		adw_toggle_group_remove(self, toggle);
	}
}

AdwToggle *adw_toggle_group_get_toggle(AdwToggleGroup *self, guint index)
{
	g_return_val_if_fail(ADW_IS_TOGGLE_GROUP(self), NULL);
	AdwToggleGroupPrivate *priv = tg_priv(self);
	if (index >= priv->toggles->len)
		return NULL;
	return g_ptr_array_index(priv->toggles, index);
}

AdwToggle *adw_toggle_group_get_toggle_by_name(AdwToggleGroup *self, const char *name)
{
	g_return_val_if_fail(ADW_IS_TOGGLE_GROUP(self), NULL);
	if (!name)
		return NULL;
	AdwToggleGroupPrivate *priv = tg_priv(self);
	for (guint i = 0; i < priv->toggles->len; i++) {
		AdwToggle *toggle = g_ptr_array_index(priv->toggles, i);
		if (g_strcmp0(toggle->name, name) == 0)
			return toggle;
	}
	return NULL;
}

guint adw_toggle_group_get_n_toggles(AdwToggleGroup *self)
{
	g_return_val_if_fail(ADW_IS_TOGGLE_GROUP(self), 0);
	return tg_priv(self)->toggles->len;
}

guint adw_toggle_group_get_active(AdwToggleGroup *self)
{
	g_return_val_if_fail(ADW_IS_TOGGLE_GROUP(self), G_MAXUINT);
	return tg_priv(self)->active;
}

void adw_toggle_group_set_active(AdwToggleGroup *self, guint active)
{
	g_return_if_fail(ADW_IS_TOGGLE_GROUP(self));
	toggle_group_set_active_internal(self, active, TRUE);
}

const char *adw_toggle_group_get_active_name(AdwToggleGroup *self)
{
	g_return_val_if_fail(ADW_IS_TOGGLE_GROUP(self), NULL);
	return toggle_group_active_name(self);
}

void adw_toggle_group_set_active_name(AdwToggleGroup *self, const char *name)
{
	g_return_if_fail(ADW_IS_TOGGLE_GROUP(self));
	if (!name) {
		adw_toggle_group_set_active(self, G_MAXUINT);
		return;
	}
	AdwToggle *toggle = adw_toggle_group_get_toggle_by_name(self, name);
	if (!toggle) {
		adw_toggle_group_set_active(self, G_MAXUINT);
		return;
	}
	adw_toggle_group_set_active(self, toggle_group_index_of(self, toggle));
}

gboolean adw_toggle_group_get_homogeneous(AdwToggleGroup *self)
{
	g_return_val_if_fail(ADW_IS_TOGGLE_GROUP(self), FALSE);
	return tg_priv(self)->homogeneous;
}

void adw_toggle_group_set_homogeneous(AdwToggleGroup *self, gboolean homogeneous)
{
	g_return_if_fail(ADW_IS_TOGGLE_GROUP(self));
	AdwToggleGroupPrivate *priv = tg_priv(self);
	homogeneous = homogeneous != FALSE;
	if (priv->homogeneous == homogeneous)
		return;
	priv->homogeneous = homogeneous;
	gtk_box_set_homogeneous(GTK_BOX(priv->box), homogeneous);
	for (guint i = 0; i < priv->toggles->len; i++) {
		AdwToggle *toggle = g_ptr_array_index(priv->toggles, i);
		if (toggle->button)
			gtk_widget_set_hexpand(toggle->button, homogeneous);
	}
	g_object_notify_by_pspec(G_OBJECT(self), tg_props[TG_PROP_HOMOGENEOUS]);
	dtk_adw_queue_update(GTK_WIDGET(self));
}

gboolean adw_toggle_group_get_can_shrink(AdwToggleGroup *self)
{
	g_return_val_if_fail(ADW_IS_TOGGLE_GROUP(self), FALSE);
	return tg_priv(self)->can_shrink;
}

void adw_toggle_group_set_can_shrink(AdwToggleGroup *self, gboolean can_shrink)
{
	g_return_if_fail(ADW_IS_TOGGLE_GROUP(self));
	AdwToggleGroupPrivate *priv = tg_priv(self);
	can_shrink = can_shrink != FALSE;
	if (priv->can_shrink == can_shrink)
		return;
	priv->can_shrink = can_shrink;
	g_object_notify_by_pspec(G_OBJECT(self), tg_props[TG_PROP_CAN_SHRINK]);
}

GtkSelectionModel *adw_toggle_group_get_toggles(AdwToggleGroup *self)
{
	g_return_val_if_fail(ADW_IS_TOGGLE_GROUP(self), NULL);
	return NULL;
}

/* ================================================================== */
/* AdwCarousel                                                        */
/* ================================================================== */

struct _AdwCarousel {
	GtkWidget parent_instance;
};

typedef struct {
	GPtrArray *pages; /* GtkWidget* strong refs, parented to self */
	double position;
	gboolean interactive;
	gboolean allow_mouse_drag;
	gboolean allow_scroll_wheel;
	gboolean allow_long_swipes;
	guint spacing;
	guint reveal_duration;
	AdwSpringParams *scroll_params; /* owned */
	gboolean dragging;
	double drag_start_x;
	double drag_start_pos;
	int drag_start_index;
	DtkTimeline *timeline;
	GHashTable *page_layers; /* GtkWidget* -> DtkLayer* */
	double anim_from;
	double anim_to;
	gboolean animating;
} AdwCarouselPrivate;

G_DEFINE_FINAL_TYPE_WITH_PRIVATE(AdwCarousel, adw_carousel, GTK_TYPE_WIDGET)

enum {
	CAROUSEL_PROP_0 = 3200,
	CAROUSEL_PROP_N_PAGES,
	CAROUSEL_PROP_POSITION,
	CAROUSEL_PROP_INTERACTIVE,
	CAROUSEL_PROP_SPACING,
	CAROUSEL_PROP_SCROLL_PARAMS,
	CAROUSEL_PROP_ALLOW_MOUSE_DRAG,
	CAROUSEL_PROP_ALLOW_SCROLL_WHEEL,
	CAROUSEL_PROP_ALLOW_LONG_SWIPES,
	CAROUSEL_PROP_REVEAL_DURATION,
	N_CAROUSEL_PROPS
};
enum {
	CAROUSEL_SIG_PAGE_CHANGED,
	N_CAROUSEL_SIGNALS
};
static GParamSpec *carousel_props[N_CAROUSEL_PROPS];
static guint carousel_signals[N_CAROUSEL_SIGNALS];

static AdwCarouselPrivate *carousel_priv(AdwCarousel *self)
{
	return g_type_instance_get_private((GTypeInstance *)self, ADW_TYPE_CAROUSEL);
}

static int carousel_active_index(AdwCarousel *self)
{
	AdwCarouselPrivate *priv = carousel_priv(self);
	if (priv->pages->len == 0)
		return -1;
	int idx = (int)llround(priv->position);
	if (idx < 0)
		idx = 0;
	if (idx >= (int)priv->pages->len)
		idx = (int)priv->pages->len - 1;
	return idx;
}

static void carousel_set_position_internal(AdwCarousel *self, double position,
					   gboolean emit_signal)
{
	AdwCarouselPrivate *priv = carousel_priv(self);
	double max_pos = priv->pages->len > 1 ? (double)(priv->pages->len - 1) : 0.0;
	if (position < 0.0)
		position = 0.0;
	if (position > max_pos)
		position = max_pos;
	if (fabs(position - priv->position) < 1e-9)
		return;
	int old_idx = carousel_active_index(self);
	priv->position = position;
	int new_idx = carousel_active_index(self);
	g_object_notify_by_pspec(G_OBJECT(self), carousel_props[CAROUSEL_PROP_POSITION]);
	if (emit_signal && new_idx != old_idx && new_idx >= 0)
		g_signal_emit(self, carousel_signals[CAROUSEL_SIG_PAGE_CHANGED], 0,
			      (guint)new_idx);
	gtk_widget_queue_draw(GTK_WIDGET(self));
}

static void carousel_drop_layers(AdwCarousel *self)
{
	AdwCarouselPrivate *priv = carousel_priv(self);
	if (!priv->page_layers)
		return;
	GHashTableIter iter;
	gpointer value = NULL;
	g_hash_table_iter_init(&iter, priv->page_layers);
	while (g_hash_table_iter_next(&iter, NULL, &value))
		dtk_layer_drop_surface((DtkLayer *)value);
}

static DtkLayer *carousel_get_page_layer(AdwCarousel *self, GtkWidget *page, int w, int h)
{
	AdwCarouselPrivate *priv = carousel_priv(self);
	if (!priv->page_layers)
		priv->page_layers = g_hash_table_new_full(g_direct_hash, g_direct_equal, NULL,
							  (GDestroyNotify)dtk_layer_unref);
	DtkLayer *layer = g_hash_table_lookup(priv->page_layers, page);
	if (!layer) {
		layer = dtk_layer_new();
		g_hash_table_insert(priv->page_layers, page, layer);
	}
	DtkPaintSurface *surface = dtk_layer_get_surface(layer);
	if (!surface || surface->width != w || surface->height != h ||
	    !dtk_layer_capture_widget(layer, w, h, page, 0, 0))
		return NULL;
	return layer;
}

static void carousel_anim_progress_cb(double progress, double elapsed_ms, gpointer data);
static void carousel_anim_done_cb(gboolean completed, gpointer data);

static void carousel_ensure_timeline(AdwCarousel *self)
{
	AdwCarouselPrivate *priv = carousel_priv(self);
	if (priv->timeline)
		return;
	priv->timeline = dtk_timeline_new(GTK_WIDGET(self));
	dtk_timeline_set_progress_func(priv->timeline, carousel_anim_progress_cb, self);
	dtk_timeline_set_done_func(priv->timeline, carousel_anim_done_cb, self);
}

static void carousel_anim_progress_cb(double progress, double elapsed_ms, gpointer data)
{
	(void)elapsed_ms;
	AdwCarousel *self = data;
	AdwCarouselPrivate *priv = carousel_priv(self);
	if (!priv->animating)
		return;
	double pos = priv->anim_from + (priv->anim_to - priv->anim_from) * progress;
	carousel_set_position_internal(self, pos, TRUE);
}

static void carousel_anim_done_cb(gboolean completed, gpointer data)
{
	if (!completed)
		return;
	AdwCarousel *self = data;
	AdwCarouselPrivate *priv = carousel_priv(self);
	if (!priv->animating)
		return;
	priv->animating = FALSE;
	carousel_set_position_internal(self, priv->anim_to, TRUE);
	carousel_drop_layers(self);
	dtk_adw_queue_update(GTK_WIDGET(self));
}

static void carousel_start_snap(AdwCarousel *self, double target)
{
	AdwCarouselPrivate *priv = carousel_priv(self);
	double from = priv->position;
	if (fabs(target - from) < 1e-9) {
		if (priv->timeline)
			dtk_timeline_stop(priv->timeline);
		priv->animating = FALSE;
		carousel_drop_layers(self);
		dtk_adw_queue_update(GTK_WIDGET(self));
		return;
	}
	if (!dtk_animations_enabled() || !gtk_widget_get_mapped(GTK_WIDGET(self))) {
		if (priv->timeline)
			dtk_timeline_stop(priv->timeline);
		priv->animating = FALSE;
		carousel_drop_layers(self);
		carousel_set_position_internal(self, target, TRUE);
		dtk_adw_queue_update(GTK_WIDGET(self));
		return;
	}
	if (priv->timeline)
		dtk_timeline_stop(priv->timeline);
	carousel_drop_layers(self);
	priv->anim_from = from;
	priv->anim_to = target;
	priv->animating = TRUE;
	gtk_widget_queue_resize(GTK_WIDGET(self));
	carousel_ensure_timeline(self);
	guint duration = (guint)CLAMP(200.0 + fabs(target - from) * 160.0, 200.0, 520.0);
	if (!priv->timeline)
		return;
	dtk_timeline_start(priv->timeline, duration, 0.0, 1.0, dtk_ease_out_cubic);
	if (!dtk_timeline_is_active(priv->timeline)) {
		priv->animating = FALSE;
		carousel_set_position_internal(self, target, TRUE);
		carousel_drop_layers(self);
		dtk_adw_queue_update(GTK_WIDGET(self));
	}
}

static void adw_carousel_get_property(GObject *object, guint prop_id, GValue *value,
				      GParamSpec *pspec)
{
	(void)pspec;
	AdwCarousel *self = ADW_CAROUSEL(object);
	AdwCarouselPrivate *priv = carousel_priv(self);
	switch (prop_id) {
	case CAROUSEL_PROP_N_PAGES:
		g_value_set_uint(value, priv->pages->len);
		break;
	case CAROUSEL_PROP_POSITION:
		g_value_set_double(value, priv->position);
		break;
	case CAROUSEL_PROP_INTERACTIVE:
		g_value_set_boolean(value, priv->interactive);
		break;
	case CAROUSEL_PROP_SPACING:
		g_value_set_uint(value, priv->spacing);
		break;
	case CAROUSEL_PROP_SCROLL_PARAMS:
		g_value_set_boxed(value, priv->scroll_params);
		break;
	case CAROUSEL_PROP_ALLOW_MOUSE_DRAG:
		g_value_set_boolean(value, priv->allow_mouse_drag);
		break;
	case CAROUSEL_PROP_ALLOW_SCROLL_WHEEL:
		g_value_set_boolean(value, priv->allow_scroll_wheel);
		break;
	case CAROUSEL_PROP_ALLOW_LONG_SWIPES:
		g_value_set_boolean(value, priv->allow_long_swipes);
		break;
	case CAROUSEL_PROP_REVEAL_DURATION:
		g_value_set_uint(value, priv->reveal_duration);
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
		break;
	}
}

static void adw_carousel_set_property(GObject *object, guint prop_id, const GValue *value,
				      GParamSpec *pspec)
{
	(void)pspec;
	AdwCarousel *self = ADW_CAROUSEL(object);
	switch (prop_id) {
	case CAROUSEL_PROP_INTERACTIVE:
		adw_carousel_set_interactive(self, g_value_get_boolean(value));
		break;
	case CAROUSEL_PROP_SPACING:
		adw_carousel_set_spacing(self, g_value_get_uint(value));
		break;
	case CAROUSEL_PROP_SCROLL_PARAMS:
		adw_carousel_set_scroll_params(self, g_value_get_boxed(value));
		break;
	case CAROUSEL_PROP_ALLOW_MOUSE_DRAG:
		adw_carousel_set_allow_mouse_drag(self, g_value_get_boolean(value));
		break;
	case CAROUSEL_PROP_ALLOW_SCROLL_WHEEL:
		adw_carousel_set_allow_scroll_wheel(self, g_value_get_boolean(value));
		break;
	case CAROUSEL_PROP_ALLOW_LONG_SWIPES:
		adw_carousel_set_allow_long_swipes(self, g_value_get_boolean(value));
		break;
	case CAROUSEL_PROP_REVEAL_DURATION:
		adw_carousel_set_reveal_duration(self, g_value_get_uint(value));
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
		break;
	}
}

static void adw_carousel_measure(GtkWidget *widget, GtkOrientation orientation,
				 int for_size, int *minimum, int *natural,
				 int *minimum_baseline, int *natural_baseline)
{
	AdwCarousel *self = ADW_CAROUSEL(widget);
	AdwCarouselPrivate *priv = carousel_priv(self);
	int max_min = 0, max_nat = 0;
	for (guint i = 0; i < priv->pages->len; i++) {
		GtkWidget *page = g_ptr_array_index(priv->pages, i);
		if (!gtk_widget_should_layout(page))
			continue;
		int pmin = 0, pnat = 0;
		gtk_widget_measure(page, orientation, for_size, &pmin, &pnat, NULL, NULL);
		max_min = MAX(max_min, pmin);
		max_nat = MAX(max_nat, pnat);
	}
	const DtkCssStyle *css = dtk_widget_get_css_style(widget);
	int pad = orientation == GTK_ORIENTATION_HORIZONTAL ?
			  css->padding_left + css->padding_right :
			  css->padding_top + css->padding_bottom;
	int floor = orientation == GTK_ORIENTATION_HORIZONTAL ? css->min_width :
								       css->min_height;
	int min = max_min + pad;
	int nat = max_nat + pad;
	if (min < floor)
		min = floor;
	if (nat < min)
		nat = min;
	if (minimum)
		*minimum = min;
	if (natural)
		*natural = nat;
	if (minimum_baseline)
		*minimum_baseline = -1;
	if (natural_baseline)
		*natural_baseline = -1;
}

static void adw_carousel_size_allocate(GtkWidget *widget, int width, int height,
				       int baseline)
{
	AdwCarousel *self = ADW_CAROUSEL(widget);
	AdwCarouselPrivate *priv = carousel_priv(self);
	const DtkCssStyle *css = dtk_widget_get_css_style(widget);
	int inner_x = css->padding_left;
	int inner_y = css->padding_top;
	int inner_w = width - css->padding_left - css->padding_right;
	int inner_h = height - css->padding_top - css->padding_bottom;
	if (inner_w < 0)
		inner_w = 0;
	if (inner_h < 0)
		inner_h = 0;
	if (priv->pages->len == 0)
		return;
	double pos = priv->position;
	double rounded = (double)llround(pos);
	gboolean settled = !priv->dragging && !priv->animating &&
			   fabs(pos - rounded) < 1e-6;
	for (guint i = 0; i < priv->pages->len; i++) {
		GtkWidget *page = g_ptr_array_index(priv->pages, i);
		if (!gtk_widget_should_layout(page))
			continue;
		if (!settled || (int)i == (int)rounded) {
			/* Keep page allocations stable at the container origin while
			 * dragging/snapping; snapshot translates cached layers. */
			dtk_widget_layout_child(widget, page, inner_x, inner_y, inner_w,
						inner_h, baseline);
		} else {
			dtk_widget_layout_child(widget, page, inner_x, inner_y, 0, 0,
						baseline);
		}
	}
}

static void adw_carousel_snapshot(GtkWidget *widget, GtkSnapshot *snapshot)
{
	dtk_widget_paint_background(widget, snapshot, 0.0f);
	int w = gtk_widget_get_width(widget);
	int h = gtk_widget_get_height(widget);
	if (w <= 0 || h <= 0)
		return;
	graphene_rect_t bounds = GRAPHENE_RECT_INIT(0.0f, 0.0f, (float)w, (float)h);
	gtk_snapshot_push_clip(snapshot, &bounds);
	AdwCarousel *self = ADW_CAROUSEL(widget);
	AdwCarouselPrivate *priv = carousel_priv(self);
	const DtkCssStyle *css = dtk_widget_get_css_style(widget);
	int inner_x = css->padding_left;
	int inner_y = css->padding_top;
	int inner_w = w - css->padding_left - css->padding_right;
	int inner_h = h - css->padding_top - css->padding_bottom;
	if (inner_w <= 0 || inner_h <= 0) {
		gtk_snapshot_pop(snapshot);
		return;
	}
	gboolean moving = priv->dragging || priv->animating;
	for (guint i = 0; i < priv->pages->len; i++) {
		GtkWidget *page = g_ptr_array_index(priv->pages, i);
		if (!gtk_widget_should_layout(page))
			continue;
		if (!moving) {
			gtk_widget_snapshot_child(widget, page, snapshot);
			continue;
		}
		double offset = ((double)i - priv->position) *
				(double)(inner_w + (int)priv->spacing);
		float ox = (float)inner_x + (float)offset;
		if (ox >= (float)w || ox + (float)inner_w <= 0.0f)
			continue;
		DtkLayer *layer = carousel_get_page_layer(self, page, inner_w, inner_h);
		if (layer && dtk_layer_get_surface(layer)) {
			dtk_snapshot_append_layer(snapshot, layer, ox, (float)inner_y,
						  1.0f, 1.0f, 1.0f);
		} else {
			gtk_snapshot_save(snapshot);
			gtk_snapshot_translate(snapshot, &GRAPHENE_POINT_INIT(ox, (float)inner_y));
			dtk_widget_snapshot(page, snapshot);
			gtk_snapshot_restore(snapshot);
		}
	}
	gtk_snapshot_pop(snapshot);
}

static gboolean adw_carousel_pointer_press(GtkWidget *widget, double x, double y)
{
	AdwCarousel *self = ADW_CAROUSEL(widget);
	AdwCarouselPrivate *priv = carousel_priv(self);
	if (!gtk_widget_is_sensitive(widget) || !priv->interactive ||
	    !priv->allow_mouse_drag || priv->pages->len == 0)
		return FALSE;
	if (!gtk_widget_contains(widget, x, y))
		return FALSE;
	if (priv->timeline && priv->animating)
		dtk_timeline_stop(priv->timeline);
	priv->animating = FALSE;
	priv->dragging = TRUE;
	priv->drag_start_x = x;
	priv->drag_start_pos = priv->position;
	priv->drag_start_index = carousel_active_index(self);
	gtk_widget_queue_resize(widget);
	return TRUE;
}

static gboolean adw_carousel_pointer_motion(GtkWidget *widget, double x, double y)
{
	(void)y;
	AdwCarousel *self = ADW_CAROUSEL(widget);
	AdwCarouselPrivate *priv = carousel_priv(self);
	if (!priv->dragging)
		return FALSE;
	int w = gtk_widget_get_width(widget);
	if (w <= 0)
		w = 1;
	double dx = x - priv->drag_start_x;
	double new_pos = priv->drag_start_pos - dx / (double)w;
	if (!priv->allow_long_swipes) {
		double lo = priv->drag_start_index - 1;
		double hi = priv->drag_start_index + 1;
		if (new_pos < lo)
			new_pos = lo;
		if (new_pos > hi)
			new_pos = hi;
	}
	carousel_set_position_internal(self, new_pos, FALSE);
	return TRUE;
}

static void adw_carousel_pointer_cancel(GtkWidget *widget)
{
	AdwCarousel *self = ADW_CAROUSEL(widget);
	AdwCarouselPrivate *priv = carousel_priv(self);
	priv->dragging = FALSE;
	double target = (double)carousel_active_index(self);
	if (target < 0.0)
		target = 0.0;
	carousel_start_snap(self, target);
}

static gboolean adw_carousel_pointer_release(GtkWidget *widget, double x, double y)
{
	(void)y;
	AdwCarousel *self = ADW_CAROUSEL(widget);
	AdwCarouselPrivate *priv = carousel_priv(self);
	if (!priv->dragging)
		return FALSE;
	priv->dragging = FALSE;
	int target = (int)llround(priv->position);
	if (!priv->allow_long_swipes) {
		int lo = priv->drag_start_index - 1;
		int hi = priv->drag_start_index + 1;
		if (target < lo)
			target = lo;
		if (target > hi)
			target = hi;
	}
	if (fabs(x - priv->drag_start_x) < 4.0)
		target = priv->drag_start_index;
	if (target < 0)
		target = 0;
	if (target >= (int)priv->pages->len)
		target = (int)priv->pages->len - 1;
	int old_idx = priv->drag_start_index;
	priv->dragging = FALSE;
	double from = priv->position;
	if (dtk_animations_enabled() && gtk_widget_get_mapped(widget) &&
	    fabs((double)target - from) > 1e-6) {
		/* Snap start may already be past the 0.5 boundary from the drag;
		 * report the page change once for the completed gesture. */
		if (target != old_idx)
			g_signal_emit(self, carousel_signals[CAROUSEL_SIG_PAGE_CHANGED], 0,
				      (guint)target);
		priv->drag_start_index = target;
		carousel_start_snap(self, (double)target);
	} else {
		priv->position = (double)target;
		g_object_notify_by_pspec(G_OBJECT(self), carousel_props[CAROUSEL_PROP_POSITION]);
		if (target != old_idx)
			g_signal_emit(self, carousel_signals[CAROUSEL_SIG_PAGE_CHANGED], 0,
				      (guint)target);
		carousel_drop_layers(self);
		dtk_adw_queue_update(widget);
	}
	return TRUE;
}

static void adw_carousel_dispose(GObject *object)
{
	AdwCarousel *self = ADW_CAROUSEL(object);
	AdwCarouselPrivate *priv = carousel_priv(self);
	if (priv->timeline) {
		dtk_timeline_free(priv->timeline);
		priv->timeline = NULL;
	}
	if (priv->page_layers) {
		g_hash_table_destroy(priv->page_layers);
		priv->page_layers = NULL;
	}
	if (priv->pages) {
		for (guint i = 0; i < priv->pages->len; i++) {
			GtkWidget *page = g_ptr_array_index(priv->pages, i);
			if (!page)
				continue;
			if (gtk_widget_get_parent(page) == GTK_WIDGET(self))
				gtk_widget_unparent(page);
			g_object_unref(page);
		}
		g_ptr_array_set_size(priv->pages, 0);
	}
	if (priv->scroll_params) {
		adw_spring_params_unref(priv->scroll_params);
		priv->scroll_params = NULL;
	}
	G_OBJECT_CLASS(adw_carousel_parent_class)->dispose(object);
}

static void adw_carousel_finalize(GObject *object)
{
	AdwCarousel *self = ADW_CAROUSEL(object);
	g_clear_pointer(&carousel_priv(self)->pages, g_ptr_array_unref);
	G_OBJECT_CLASS(adw_carousel_parent_class)->finalize(object);
}

static void adw_carousel_class_init(AdwCarouselClass *klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS(klass);
	GtkWidgetClass *widget_class = GTK_WIDGET_CLASS(klass);
	object_class->get_property = adw_carousel_get_property;
	object_class->set_property = adw_carousel_set_property;
	object_class->dispose = adw_carousel_dispose;
	object_class->finalize = adw_carousel_finalize;
	widget_class->measure = adw_carousel_measure;
	widget_class->size_allocate = adw_carousel_size_allocate;
	widget_class->snapshot = adw_carousel_snapshot;
	widget_class->pointer_press = adw_carousel_pointer_press;
	widget_class->pointer_motion = adw_carousel_pointer_motion;
	widget_class->pointer_release = adw_carousel_pointer_release;
	widget_class->pointer_cancel = adw_carousel_pointer_cancel;
	gtk_widget_class_set_css_name(widget_class, "carousel");

	carousel_props[CAROUSEL_PROP_N_PAGES] =
		g_param_spec_uint("n-pages", "Number of pages", "Number of pages", 0, G_MAXUINT,
				  0, G_PARAM_READABLE);
	carousel_props[CAROUSEL_PROP_POSITION] =
		g_param_spec_double("position", "Position", "Scroll position", 0.0, 1e300,
				    0.0, G_PARAM_READABLE);
	carousel_props[CAROUSEL_PROP_INTERACTIVE] =
		g_param_spec_boolean("interactive", "Interactive", "Interactive", TRUE,
				     G_PARAM_READWRITE);
	carousel_props[CAROUSEL_PROP_SPACING] =
		g_param_spec_uint("spacing", "Spacing", "Spacing between pages", 0, 100000, 0,
				  G_PARAM_READWRITE);
	carousel_props[CAROUSEL_PROP_SCROLL_PARAMS] =
		g_param_spec_boxed("scroll-params", "Scroll params", "Scroll spring parameters",
				   ADW_TYPE_SPRING_PARAMS, G_PARAM_READWRITE);
	carousel_props[CAROUSEL_PROP_ALLOW_MOUSE_DRAG] =
		g_param_spec_boolean("allow-mouse-drag", "Allow mouse drag",
				     "Allow dragging with mouse", TRUE, G_PARAM_READWRITE);
	carousel_props[CAROUSEL_PROP_ALLOW_SCROLL_WHEEL] =
		g_param_spec_boolean("allow-scroll-wheel", "Allow scroll wheel",
				     "Allow scroll wheel", TRUE, G_PARAM_READWRITE);
	carousel_props[CAROUSEL_PROP_ALLOW_LONG_SWIPES] =
		g_param_spec_boolean("allow-long-swipes", "Allow long swipes",
				     "Allow long swipes", FALSE, G_PARAM_READWRITE);
	carousel_props[CAROUSEL_PROP_REVEAL_DURATION] =
		g_param_spec_uint("reveal-duration", "Reveal duration", "Reveal duration", 0,
				  100000, 0, G_PARAM_READWRITE);
	g_object_class_install_properties(object_class, N_CAROUSEL_PROPS, carousel_props);
	carousel_signals[CAROUSEL_SIG_PAGE_CHANGED] =
		g_signal_new("page-changed", ADW_TYPE_CAROUSEL, G_SIGNAL_RUN_LAST, 0, NULL,
			     NULL, NULL, G_TYPE_NONE, 1, G_TYPE_UINT);
}

static void adw_carousel_init(AdwCarousel *self)
{
	AdwCarouselPrivate *priv = carousel_priv(self);
	priv->pages = g_ptr_array_new();
	priv->position = 0.0;
	priv->interactive = TRUE;
	priv->allow_mouse_drag = TRUE;
	priv->allow_scroll_wheel = TRUE;
	priv->allow_long_swipes = FALSE;
	priv->spacing = 0;
	priv->reveal_duration = 0;
	priv->scroll_params = NULL;
	priv->dragging = FALSE;
	priv->timeline = NULL;
	priv->page_layers = NULL;
	priv->animating = FALSE;
	priv->anim_from = 0.0;
	priv->anim_to = 0.0;
}

GtkWidget *adw_carousel_new(void)
{
	return g_object_new(ADW_TYPE_CAROUSEL, NULL);
}

static guint carousel_find_page(AdwCarousel *self, GtkWidget *child)
{
	AdwCarouselPrivate *priv = carousel_priv(self);
	for (guint i = 0; i < priv->pages->len; i++) {
		if (g_ptr_array_index(priv->pages, i) == child)
			return i;
	}
	return G_MAXUINT;
}

static void carousel_insert_internal(AdwCarousel *self, GtkWidget *child, int position)
{
	g_return_if_fail(ADW_IS_CAROUSEL(self));
	g_return_if_fail(GTK_IS_WIDGET(child));
	AdwCarouselPrivate *priv = carousel_priv(self);
	if (carousel_find_page(self, child) != G_MAXUINT ||
	    gtk_widget_get_parent(child) != NULL) {
		g_warning("adw_carousel_insert: child already has a parent");
		return;
	}
	guint n = priv->pages->len;
	if (position < 0 || position > (int)n)
		position = (int)n;
	g_object_ref_sink(child);
	g_ptr_array_insert(priv->pages, position, child);
	gtk_widget_set_parent(child, GTK_WIDGET(self));
	g_object_notify_by_pspec(G_OBJECT(self), carousel_props[CAROUSEL_PROP_N_PAGES]);
	dtk_adw_queue_update(GTK_WIDGET(self));
}

void adw_carousel_prepend(AdwCarousel *self, GtkWidget *child)
{
	carousel_insert_internal(self, child, 0);
}

void adw_carousel_append(AdwCarousel *self, GtkWidget *child)
{
	g_return_if_fail(ADW_IS_CAROUSEL(self));
	carousel_insert_internal(self, child, (int)carousel_priv(self)->pages->len);
}

void adw_carousel_insert(AdwCarousel *self, GtkWidget *child, int position)
{
	carousel_insert_internal(self, child, position);
}

void adw_carousel_reorder(AdwCarousel *self, GtkWidget *child, int position)
{
	g_return_if_fail(ADW_IS_CAROUSEL(self));
	g_return_if_fail(GTK_IS_WIDGET(child));
	AdwCarouselPrivate *priv = carousel_priv(self);
	guint old_index = carousel_find_page(self, child);
	if (old_index == G_MAXUINT)
		return;
	g_ptr_array_remove_index(priv->pages, old_index);
	int n = (int)priv->pages->len;
	if (position < 0)
		position = 0;
	if (position > n)
		position = n;
	g_ptr_array_insert(priv->pages, position, child);
	dtk_adw_queue_update(GTK_WIDGET(self));
}

void adw_carousel_remove(AdwCarousel *self, GtkWidget *child)
{
	g_return_if_fail(ADW_IS_CAROUSEL(self));
	g_return_if_fail(GTK_IS_WIDGET(child));
	AdwCarouselPrivate *priv = carousel_priv(self);
	guint index = carousel_find_page(self, child);
	if (index == G_MAXUINT)
		return;
	double max_pos = (priv->pages->len > 1) ? (double)(priv->pages->len - 2) : 0.0;
	if (priv->animating) {
		if (priv->timeline)
			dtk_timeline_stop(priv->timeline);
		priv->animating = FALSE;
	}
	if (priv->page_layers)
		g_hash_table_remove(priv->page_layers, child);
	if (gtk_widget_get_parent(child) == GTK_WIDGET(self))
		gtk_widget_unparent(child);
	g_ptr_array_remove_index(priv->pages, index);
	g_object_unref(child);
	/* Clamp position after removal. */
	if (priv->position > max_pos) {
		double old = priv->position;
		priv->position = max_pos;
		if (fabs(old - max_pos) > 1e-9)
			g_object_notify_by_pspec(G_OBJECT(self),
						 carousel_props[CAROUSEL_PROP_POSITION]);
	}
	g_object_notify_by_pspec(G_OBJECT(self), carousel_props[CAROUSEL_PROP_N_PAGES]);
	dtk_adw_queue_update(GTK_WIDGET(self));
}

void adw_carousel_scroll_to(AdwCarousel *self, GtkWidget *widget, gboolean animate)
{
	g_return_if_fail(ADW_IS_CAROUSEL(self));
	guint index = carousel_find_page(self, widget);
	if (index == G_MAXUINT)
		return;
	AdwCarouselPrivate *priv = carousel_priv(self);
	if (animate && dtk_animations_enabled() && gtk_widget_get_mapped(GTK_WIDGET(self)) &&
	    fabs((double)index - priv->position) > 1e-9) {
		priv->dragging = FALSE;
		carousel_start_snap(self, (double)index);
		return;
	}
	if (priv->timeline)
		dtk_timeline_stop(priv->timeline);
	priv->animating = FALSE;
	carousel_drop_layers(self);
	carousel_set_position_internal(self, (double)index, TRUE);
	dtk_adw_queue_update(GTK_WIDGET(self));
}

GtkWidget *adw_carousel_get_nth_page(AdwCarousel *self, guint n)
{
	g_return_val_if_fail(ADW_IS_CAROUSEL(self), NULL);
	AdwCarouselPrivate *priv = carousel_priv(self);
	if (n >= priv->pages->len)
		return NULL;
	return g_ptr_array_index(priv->pages, n);
}

guint adw_carousel_get_n_pages(AdwCarousel *self)
{
	g_return_val_if_fail(ADW_IS_CAROUSEL(self), 0);
	return carousel_priv(self)->pages->len;
}

double adw_carousel_get_position(AdwCarousel *self)
{
	g_return_val_if_fail(ADW_IS_CAROUSEL(self), 0.0);
	return carousel_priv(self)->position;
}

gboolean adw_carousel_get_interactive(AdwCarousel *self)
{
	g_return_val_if_fail(ADW_IS_CAROUSEL(self), FALSE);
	return carousel_priv(self)->interactive;
}

void adw_carousel_set_interactive(AdwCarousel *self, gboolean interactive)
{
	g_return_if_fail(ADW_IS_CAROUSEL(self));
	AdwCarouselPrivate *priv = carousel_priv(self);
	interactive = interactive != FALSE;
	if (priv->interactive == interactive)
		return;
	priv->interactive = interactive;
	g_object_notify_by_pspec(G_OBJECT(self), carousel_props[CAROUSEL_PROP_INTERACTIVE]);
}

guint adw_carousel_get_spacing(AdwCarousel *self)
{
	g_return_val_if_fail(ADW_IS_CAROUSEL(self), 0);
	return carousel_priv(self)->spacing;
}

void adw_carousel_set_spacing(AdwCarousel *self, guint spacing)
{
	g_return_if_fail(ADW_IS_CAROUSEL(self));
	AdwCarouselPrivate *priv = carousel_priv(self);
	if (priv->spacing == spacing)
		return;
	priv->spacing = spacing;
	g_object_notify_by_pspec(G_OBJECT(self), carousel_props[CAROUSEL_PROP_SPACING]);
	dtk_adw_queue_update(GTK_WIDGET(self));
}

AdwSpringParams *adw_carousel_get_scroll_params(AdwCarousel *self)
{
	g_return_val_if_fail(ADW_IS_CAROUSEL(self), NULL);
	return carousel_priv(self)->scroll_params;
}

void adw_carousel_set_scroll_params(AdwCarousel *self, AdwSpringParams *params)
{
	g_return_if_fail(ADW_IS_CAROUSEL(self));
	AdwCarouselPrivate *priv = carousel_priv(self);
	AdwSpringParams *old = priv->scroll_params;
	priv->scroll_params = params ? adw_spring_params_ref(params) : NULL;
	if (old)
		adw_spring_params_unref(old);
	g_object_notify_by_pspec(G_OBJECT(self), carousel_props[CAROUSEL_PROP_SCROLL_PARAMS]);
}

gboolean adw_carousel_get_allow_mouse_drag(AdwCarousel *self)
{
	g_return_val_if_fail(ADW_IS_CAROUSEL(self), FALSE);
	return carousel_priv(self)->allow_mouse_drag;
}

void adw_carousel_set_allow_mouse_drag(AdwCarousel *self, gboolean allow_mouse_drag)
{
	g_return_if_fail(ADW_IS_CAROUSEL(self));
	AdwCarouselPrivate *priv = carousel_priv(self);
	allow_mouse_drag = allow_mouse_drag != FALSE;
	if (priv->allow_mouse_drag == allow_mouse_drag)
		return;
	priv->allow_mouse_drag = allow_mouse_drag;
	g_object_notify_by_pspec(G_OBJECT(self),
				 carousel_props[CAROUSEL_PROP_ALLOW_MOUSE_DRAG]);
}

gboolean adw_carousel_get_allow_scroll_wheel(AdwCarousel *self)
{
	g_return_val_if_fail(ADW_IS_CAROUSEL(self), FALSE);
	return carousel_priv(self)->allow_scroll_wheel;
}

void adw_carousel_set_allow_scroll_wheel(AdwCarousel *self, gboolean allow_scroll_wheel)
{
	g_return_if_fail(ADW_IS_CAROUSEL(self));
	AdwCarouselPrivate *priv = carousel_priv(self);
	allow_scroll_wheel = allow_scroll_wheel != FALSE;
	if (priv->allow_scroll_wheel == allow_scroll_wheel)
		return;
	priv->allow_scroll_wheel = allow_scroll_wheel;
	g_object_notify_by_pspec(G_OBJECT(self),
				 carousel_props[CAROUSEL_PROP_ALLOW_SCROLL_WHEEL]);
}

gboolean adw_carousel_get_allow_long_swipes(AdwCarousel *self)
{
	g_return_val_if_fail(ADW_IS_CAROUSEL(self), FALSE);
	return carousel_priv(self)->allow_long_swipes;
}

void adw_carousel_set_allow_long_swipes(AdwCarousel *self, gboolean allow_long_swipes)
{
	g_return_if_fail(ADW_IS_CAROUSEL(self));
	AdwCarouselPrivate *priv = carousel_priv(self);
	allow_long_swipes = allow_long_swipes != FALSE;
	if (priv->allow_long_swipes == allow_long_swipes)
		return;
	priv->allow_long_swipes = allow_long_swipes;
	g_object_notify_by_pspec(G_OBJECT(self),
				 carousel_props[CAROUSEL_PROP_ALLOW_LONG_SWIPES]);
}

guint adw_carousel_get_reveal_duration(AdwCarousel *self)
{
	g_return_val_if_fail(ADW_IS_CAROUSEL(self), 0);
	return carousel_priv(self)->reveal_duration;
}

void adw_carousel_set_reveal_duration(AdwCarousel *self, guint reveal_duration)
{
	g_return_if_fail(ADW_IS_CAROUSEL(self));
	AdwCarouselPrivate *priv = carousel_priv(self);
	if (priv->reveal_duration == reveal_duration)
		return;
	priv->reveal_duration = reveal_duration;
	g_object_notify_by_pspec(G_OBJECT(self), carousel_props[CAROUSEL_PROP_REVEAL_DURATION]);
}
