/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK GtkMenuButton: button that toggles a popover or GMenuModel.
 */
#include "gtk-private.h"
#include "gtk-icon-private.h"
#include <gtk/gtkpopovermenu.h>
#include "gtk-popover-private.h"

#include <string.h>

struct _GtkMenuButton {
	GtkWidget parent_instance;
};

typedef struct _GtkMenuButtonClass GtkMenuButtonClass;
struct _GtkMenuButtonClass {
	GtkWidgetClass parent_class;
	void (*activate)(GtkMenuButton *menu_button);
};


typedef struct {
	GtkWidget *button; /* internal GtkButton */
	GtkWidget *content; /* horizontal box inside button */
	GtkWidget *icon_image;
	GtkWidget *label_widget;
	GtkWidget *arrow_widget;
	GtkWidget *child; /* custom child, borrowed via parent */
	GtkWidget *popover; /* overlay child parented to self, borrowed */
	GMenuModel *model; /* owned */
	GtkArrowType direction;
	char *label;
	char *icon_name;
	gboolean use_underline;
	gboolean always_show_arrow;
	gboolean has_frame;
	gboolean primary;
	gboolean active;
	gboolean can_shrink;
	GtkMenuButtonCreatePopupFunc create_popup_func;
	gpointer create_popup_user_data;
	GDestroyNotify create_popup_destroy_notify;
	gulong popover_closed_handler;
} GtkMenuButtonPrivate;

G_DEFINE_TYPE_WITH_PRIVATE(GtkMenuButton, gtk_menu_button, GTK_TYPE_WIDGET)

/* Internal built-in arrow node (CSS name "arrow", direction classes
 * up/down/left/right). Mirrors GTK4's built-in arrow icon so application
 * stylesheets can target it (e.g. Calculator flips the direction: up arrow
 * with transform: scaleY(-1)). */
typedef struct {
	GtkWidget parent_instance;
	GtkArrowType direction;
} DtkArrowIcon;

typedef struct {
	GtkWidgetClass parent_class;
} DtkArrowIconClass;

#define DTK_TYPE_ARROW_ICON (dtk_arrow_icon_get_type())
GType dtk_arrow_icon_get_type(void);
G_DEFINE_TYPE(DtkArrowIcon, dtk_arrow_icon, GTK_TYPE_WIDGET)

static const char *dtk_arrow_icon_name(GtkArrowType direction)
{
	switch (direction) {
	case GTK_ARROW_UP:
		return "pan-up-symbolic";
	case GTK_ARROW_LEFT:
		return "pan-start-symbolic";
	case GTK_ARROW_RIGHT:
		return "pan-end-symbolic";
	case GTK_ARROW_DOWN:
	default:
		return "pan-down-symbolic";
	}
}

static void dtk_arrow_icon_measure(GtkWidget *widget, GtkOrientation orientation, int for_size,
				   int *minimum, int *natural, int *minimum_baseline,
				   int *natural_baseline)
{
	(void)widget;
	(void)orientation;
	(void)for_size;
	*minimum = *natural = 16;
	if (minimum_baseline)
		*minimum_baseline = -1;
	if (natural_baseline)
		*natural_baseline = -1;
}

static void dtk_arrow_icon_snapshot(GtkWidget *widget, GtkSnapshot *snapshot)
{
	DtkArrowIcon *self = (DtkArrowIcon *)widget;
	GtkArrowType direction = self->direction;
	int w = gtk_widget_get_width(widget);
	int h = gtk_widget_get_height(widget);
	int side = w < h ? w : h;
	const DtkCssStyle *css = dtk_widget_get_css_style(widget);
	int icon_size = css ? css->icon_size : 16;
	if (icon_size > 0 && icon_size < side)
		side = icon_size;
	if (side < 1)
		return;
	/* Apply the parsed CSS transform scale beyond the snapshot rasterizer's
	 * translate-only support: a negative axis flips the chevron direction. */
	if (css && css->transform_scale_y < 0.0f) {
		if (direction == GTK_ARROW_UP)
			direction = GTK_ARROW_DOWN;
		else if (direction == GTK_ARROW_DOWN)
			direction = GTK_ARROW_UP;
	}
	if (css && css->transform_scale_x < 0.0f) {
		if (direction == GTK_ARROW_LEFT)
			direction = GTK_ARROW_RIGHT;
		else if (direction == GTK_ARROW_RIGHT)
			direction = GTK_ARROW_LEFT;
	}
	float x = (float)(w - side) / 2.0f;
	float y = (float)(h - side) / 2.0f;
	dtk_icon_snapshot_named(widget, snapshot, dtk_arrow_icon_name(direction),
				x, y, (double)side, (double)side);
}

static void dtk_arrow_icon_class_init(DtkArrowIconClass *klass)
{
	GtkWidgetClass *widget_class = GTK_WIDGET_CLASS(klass);
	widget_class->measure = dtk_arrow_icon_measure;
	widget_class->snapshot = dtk_arrow_icon_snapshot;
	gtk_widget_class_set_css_name(widget_class, "arrow");
}

static void dtk_arrow_icon_init(DtkArrowIcon *self)
{
	self->direction = GTK_ARROW_DOWN;
	gtk_widget_add_css_class(GTK_WIDGET(self), "down");
}

static void dtk_arrow_icon_set_direction(GtkWidget *widget, GtkArrowType direction)
{
	DtkArrowIcon *self = (DtkArrowIcon *)widget;
	if (self->direction == direction)
		return;
	self->direction = direction;
	gtk_widget_remove_css_class(widget, "none");
	gtk_widget_remove_css_class(widget, "down");
	gtk_widget_remove_css_class(widget, "up");
	gtk_widget_remove_css_class(widget, "left");
	gtk_widget_remove_css_class(widget, "right");
	switch (direction) {
	case GTK_ARROW_NONE:
		gtk_widget_add_css_class(widget, "none");
		break;
	case GTK_ARROW_UP:
		gtk_widget_add_css_class(widget, "up");
		break;
	case GTK_ARROW_LEFT:
		gtk_widget_add_css_class(widget, "left");
		break;
	case GTK_ARROW_RIGHT:
		gtk_widget_add_css_class(widget, "right");
		break;
	case GTK_ARROW_DOWN:
	default:
		gtk_widget_add_css_class(widget, "down");
		break;
	}
	gtk_widget_queue_draw(widget);
}

typedef enum {
	PROP_MB_0 = 1,
	PROP_MB_MENU_MODEL,
	PROP_MB_DIRECTION,
	PROP_MB_POPOVER,
	PROP_MB_ICON_NAME,
	PROP_MB_ALWAYS_SHOW_ARROW,
	PROP_MB_LABEL,
	PROP_MB_USE_UNDERLINE,
	PROP_MB_HAS_FRAME,
	PROP_MB_PRIMARY,
	PROP_MB_CHILD,
	PROP_MB_ACTIVE,
	PROP_MB_CAN_SHRINK,
	N_MB_PROPS
} MenuButtonProp;

static GParamSpec *menu_button_props[N_MB_PROPS];

static GtkMenuButtonPrivate *mb_priv(GtkMenuButton *self)
{
	return g_type_instance_get_private((GTypeInstance *)self, GTK_TYPE_MENU_BUTTON);
}

/* ------------------------------------------------------------------ */
/* Visual state                                                        */
/* ------------------------------------------------------------------ */

static void menu_button_update_arrow(GtkMenuButton *self)
{
	GtkMenuButtonPrivate *priv = mb_priv(self);
	gboolean has_custom = priv->label != NULL || priv->icon_name != NULL || priv->child != NULL;
	gboolean has_only_arrow = !has_custom;
	gboolean is_text_button = priv->label != NULL;
	gboolean show_arrow = priv->direction != GTK_ARROW_NONE &&
			      (has_only_arrow || is_text_button || priv->always_show_arrow);
	if (priv->arrow_widget) {
		dtk_arrow_icon_set_direction(priv->arrow_widget, priv->direction);
		gtk_widget_set_visible(priv->arrow_widget, show_arrow);
	}
	if (priv->button) {
		GtkWidget *button = priv->button;
		if (priv->icon_name || (!has_custom && show_arrow))
			gtk_widget_add_css_class(button, "image-button");
		else
			gtk_widget_remove_css_class(button, "image-button");
		if (priv->label || priv->child)
			gtk_widget_add_css_class(button, "text-button");
		else
			gtk_widget_remove_css_class(button, "text-button");
		if (show_arrow && has_custom)
			gtk_widget_add_css_class(button, "arrow-button");
		else
			gtk_widget_remove_css_class(button, "arrow-button");
	}
	if (priv->popover && GTK_IS_POPOVER(priv->popover)) {
		GtkPositionType pos = GTK_POS_BOTTOM;
		switch (priv->direction) {
		case GTK_ARROW_UP: pos = GTK_POS_TOP; break;
		case GTK_ARROW_LEFT: pos = GTK_POS_LEFT; break;
		case GTK_ARROW_RIGHT: pos = GTK_POS_RIGHT; break;
		default: pos = GTK_POS_BOTTOM; break;
		}
		gtk_popover_set_position(GTK_POPOVER(priv->popover), pos);
	}
}

static void menu_button_update_sensitivity(GtkMenuButton *self)
{
	GtkMenuButtonPrivate *priv = mb_priv(self);
	gboolean sensitive = priv->popover != NULL || priv->create_popup_func != NULL;
	gtk_widget_set_sensitive(GTK_WIDGET(self), sensitive);
}

static void menu_button_clear_child_widgets(GtkMenuButton *self)
{
	GtkMenuButtonPrivate *priv = mb_priv(self);
	if (priv->child) {
		GtkWidget *child = priv->child;
		priv->child = NULL;
		if (gtk_widget_get_parent(child))
			gtk_widget_unparent(child);
	}
}

/* ------------------------------------------------------------------ */
/* Popup lifecycle                                                     */
/* ------------------------------------------------------------------ */

static void menu_button_set_active_internal(GtkMenuButton *self, gboolean active, gboolean notify);

static void on_popover_closed(GtkPopover *popover, gpointer data)
{
	(void)popover;
	GtkMenuButton *self = data;
	if (mb_priv(self)->active)
		menu_button_set_active_internal(self, FALSE, TRUE);
}

static void menu_button_set_active_internal(GtkMenuButton *self, gboolean active, gboolean notify)
{
	GtkMenuButtonPrivate *priv = mb_priv(self);
	active = active != FALSE;
	if (priv->active == active)
		return;
	priv->active = active;
	if (active) {
		if (!priv->popover && priv->create_popup_func)
			priv->create_popup_func(self, priv->create_popup_user_data);
		if (priv->popover && GTK_IS_POPOVER(priv->popover))
			gtk_popover_popup(GTK_POPOVER(priv->popover));
		if (priv->button)
			gtk_widget_set_state_flags(priv->button, GTK_STATE_FLAG_CHECKED, FALSE);
	} else {
		if (priv->popover && GTK_IS_POPOVER(priv->popover))
			gtk_popover_popdown(GTK_POPOVER(priv->popover));
		if (priv->button)
			gtk_widget_unset_state_flags(priv->button, GTK_STATE_FLAG_CHECKED);
	}
	gtk_widget_queue_draw(GTK_WIDGET(self));
	if (notify && menu_button_props[PROP_MB_ACTIVE])
		g_object_notify_by_pspec(G_OBJECT(self), menu_button_props[PROP_MB_ACTIVE]);
}

static void on_internal_button_clicked(GtkButton *button, gpointer data)
{
	(void)button;
	GtkMenuButton *self = data;
	GtkMenuButtonPrivate *priv = mb_priv(self);
	if (!gtk_widget_is_sensitive(GTK_WIDGET(self)))
		return;
	if (priv->active)
		gtk_menu_button_popdown(self);
	else
		gtk_menu_button_popup(self);
}

static void menu_button_set_popover_internal(GtkMenuButton *self, GtkWidget *popover,
					     gboolean clear_model)
{
	g_return_if_fail(GTK_IS_MENU_BUTTON(self));
	g_return_if_fail(popover == NULL || GTK_IS_POPOVER(popover));
	GtkMenuButtonPrivate *priv = mb_priv(self);
	if (priv->popover == popover && !clear_model)
		return;
	g_object_freeze_notify(G_OBJECT(self));
	if (clear_model && priv->model) {
		g_object_unref(priv->model);
		priv->model = NULL;
	}
	if (priv->popover) {
		GtkWidget *old = priv->popover;
		if (priv->active)
			menu_button_set_active_internal(self, FALSE, TRUE);
		if (priv->popover_closed_handler) {
			g_signal_handler_disconnect(old, priv->popover_closed_handler);
			priv->popover_closed_handler = 0;
		}
		if (gtk_widget_get_parent(old))
			gtk_widget_unparent(old);
		priv->popover = NULL;
	}
	if (popover) {
		priv->popover = popover;
		gtk_widget_set_parent(popover, GTK_WIDGET(self));
		priv->popover_closed_handler =
			g_signal_connect(popover, "closed", G_CALLBACK(on_popover_closed), self);
		menu_button_update_arrow(self);
	}
	menu_button_update_sensitivity(self);
	if (menu_button_props[PROP_MB_POPOVER])
		g_object_notify_by_pspec(G_OBJECT(self), menu_button_props[PROP_MB_POPOVER]);
	if (clear_model && menu_button_props[PROP_MB_MENU_MODEL])
		g_object_notify_by_pspec(G_OBJECT(self), menu_button_props[PROP_MB_MENU_MODEL]);
	g_object_thaw_notify(G_OBJECT(self));
}

/* ------------------------------------------------------------------ */
/* Properties                                                          */
/* ------------------------------------------------------------------ */

static void gtk_menu_button_set_property(GObject *object, guint prop_id, const GValue *value,
					 GParamSpec *pspec)
{
	(void)pspec;
	GtkMenuButton *self = GTK_MENU_BUTTON(object);
	switch (prop_id) {
	case PROP_MB_MENU_MODEL:
		gtk_menu_button_set_menu_model(self, g_value_get_object(value));
		break;
	case PROP_MB_DIRECTION:
		gtk_menu_button_set_direction(self, (GtkArrowType)g_value_get_int(value));
		break;
	case PROP_MB_POPOVER:
		gtk_menu_button_set_popover(self, g_value_get_object(value));
		break;
	case PROP_MB_ICON_NAME:
		gtk_menu_button_set_icon_name(self, g_value_get_string(value));
		break;
	case PROP_MB_ALWAYS_SHOW_ARROW:
		gtk_menu_button_set_always_show_arrow(self, g_value_get_boolean(value));
		break;
	case PROP_MB_LABEL:
		gtk_menu_button_set_label(self, g_value_get_string(value));
		break;
	case PROP_MB_USE_UNDERLINE:
		gtk_menu_button_set_use_underline(self, g_value_get_boolean(value));
		break;
	case PROP_MB_HAS_FRAME:
		gtk_menu_button_set_has_frame(self, g_value_get_boolean(value));
		break;
	case PROP_MB_PRIMARY:
		gtk_menu_button_set_primary(self, g_value_get_boolean(value));
		break;
	case PROP_MB_CHILD:
		gtk_menu_button_set_child(self, g_value_get_object(value));
		break;
	case PROP_MB_ACTIVE:
		gtk_menu_button_set_active(self, g_value_get_boolean(value));
		break;
	case PROP_MB_CAN_SHRINK:
		gtk_menu_button_set_can_shrink(self, g_value_get_boolean(value));
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
		break;
	}
}

static void gtk_menu_button_get_property(GObject *object, guint prop_id, GValue *value,
					 GParamSpec *pspec)
{
	(void)pspec;
	GtkMenuButton *self = GTK_MENU_BUTTON(object);
	GtkMenuButtonPrivate *priv = mb_priv(self);
	switch (prop_id) {
	case PROP_MB_MENU_MODEL:
		g_value_set_object(value, priv->model);
		break;
	case PROP_MB_DIRECTION:
		g_value_set_int(value, (int)priv->direction);
		break;
	case PROP_MB_POPOVER:
		g_value_set_object(value, priv->popover);
		break;
	case PROP_MB_ICON_NAME:
		g_value_set_string(value, priv->icon_name);
		break;
	case PROP_MB_ALWAYS_SHOW_ARROW:
		g_value_set_boolean(value, priv->always_show_arrow);
		break;
	case PROP_MB_LABEL:
		g_value_set_string(value, priv->label);
		break;
	case PROP_MB_USE_UNDERLINE:
		g_value_set_boolean(value, priv->use_underline);
		break;
	case PROP_MB_HAS_FRAME:
		g_value_set_boolean(value, priv->has_frame);
		break;
	case PROP_MB_PRIMARY:
		g_value_set_boolean(value, priv->primary);
		break;
	case PROP_MB_CHILD:
		g_value_set_object(value, priv->child);
		break;
	case PROP_MB_ACTIVE:
		g_value_set_boolean(value, priv->active);
		break;
	case PROP_MB_CAN_SHRINK:
		g_value_set_boolean(value, priv->can_shrink);
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
		break;
	}
}

/* ------------------------------------------------------------------ */
/* Layout                                                              */
/* ------------------------------------------------------------------ */

static void menu_button_measure(GtkWidget *widget, GtkOrientation orientation, int for_size,
				int *minimum, int *natural, int *minimum_baseline,
				int *natural_baseline)
{
	GtkMenuButton *self = GTK_MENU_BUTTON(widget);
	GtkMenuButtonPrivate *priv = mb_priv(self);
	if (priv->button)
		gtk_widget_measure(priv->button, orientation, for_size, minimum, natural,
				   minimum_baseline, natural_baseline);
	else {
		*minimum = *natural = 0;
		if (minimum_baseline)
			*minimum_baseline = -1;
		if (natural_baseline)
			*natural_baseline = -1;
	}
}

static void menu_button_size_allocate(GtkWidget *widget, int width, int height, int baseline)
{
	GtkMenuButton *self = GTK_MENU_BUTTON(widget);
	GtkMenuButtonPrivate *priv = mb_priv(self);
	if (!priv->button)
		return;
	GtkAllocation alloc = GDK_RECTANGLE_INIT(0, 0, width, height);
	gtk_widget_size_allocate(priv->button, &alloc, baseline);
}

static gboolean menu_button_focus(GtkWidget *widget, GtkDirectionType direction)
{
	GtkMenuButton *self = GTK_MENU_BUTTON(widget);
	GtkMenuButtonPrivate *priv = mb_priv(self);
	if (priv->popover && gtk_widget_get_visible(priv->popover))
		return gtk_widget_child_focus(priv->popover, direction);
	if (priv->button)
		return gtk_widget_child_focus(priv->button, direction);
	return FALSE;
}

static gboolean menu_button_grab_focus(GtkWidget *widget)
{
	GtkMenuButton *self = GTK_MENU_BUTTON(widget);
	GtkMenuButtonPrivate *priv = mb_priv(self);
	if (!priv->button)
		return FALSE;
	GtkWindow *window = dtk_widget_get_window(widget);
	if (!window || !gtk_widget_get_visible(priv->button) ||
	    !gtk_widget_is_sensitive(priv->button))
		return FALSE;
	gtk_window_set_focus(window, priv->button);
	return TRUE;
}

static void menu_button_activate_class(GtkMenuButton *self)
{
	GtkMenuButtonPrivate *priv = mb_priv(self);
	if (priv->active)
		gtk_menu_button_popdown(self);
	else
		gtk_menu_button_popup(self);
}

static void gtk_menu_button_dispose(GObject *object)
{
	GtkMenuButton *self = GTK_MENU_BUTTON(object);
	GtkMenuButtonPrivate *priv = mb_priv(self);
	if (priv->create_popup_destroy_notify) {
		GDestroyNotify notify = priv->create_popup_destroy_notify;
		priv->create_popup_destroy_notify = NULL;
		notify(priv->create_popup_user_data);
		priv->create_popup_user_data = NULL;
	}
	if (priv->popover) {
		GtkWidget *popover = priv->popover;
		priv->popover = NULL;
		if (priv->popover_closed_handler) {
			g_signal_handler_disconnect(popover, priv->popover_closed_handler);
			priv->popover_closed_handler = 0;
		}
		if (gtk_widget_get_parent(popover))
			gtk_widget_unparent(popover);
	}
	if (priv->model) {
		g_object_unref(priv->model);
		priv->model = NULL;
	}
	if (priv->button) {
		GtkWidget *button = priv->button;
		priv->button = NULL;
		priv->content = NULL;
		priv->icon_image = NULL;
		priv->label_widget = NULL;
		priv->arrow_widget = NULL;
		priv->child = NULL;
		if (gtk_widget_get_parent(button))
			gtk_widget_unparent(button);
	}
	g_free(priv->label);
	g_free(priv->icon_name);
	priv->label = NULL;
	priv->icon_name = NULL;
	G_OBJECT_CLASS(gtk_menu_button_parent_class)->dispose(object);
}

static void gtk_menu_button_class_init(GtkMenuButtonClass *klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS(klass);
	GtkWidgetClass *widget_class = GTK_WIDGET_CLASS(klass);
	object_class->set_property = gtk_menu_button_set_property;
	object_class->get_property = gtk_menu_button_get_property;
	object_class->dispose = gtk_menu_button_dispose;
	widget_class->measure = menu_button_measure;
	widget_class->size_allocate = menu_button_size_allocate;
	widget_class->focus = menu_button_focus;
	widget_class->grab_focus = menu_button_grab_focus;
	klass->activate = menu_button_activate_class;
	gtk_widget_class_set_css_name(widget_class, "menubutton");

	menu_button_props[PROP_MB_MENU_MODEL] =
		g_param_spec_object("menu-model", "Menu model", "Menu model", G_TYPE_MENU_MODEL,
				    G_PARAM_READWRITE);
	menu_button_props[PROP_MB_DIRECTION] =
		g_param_spec_int("direction", "Direction", "Popup direction", 0, 4,
				 GTK_ARROW_DOWN, G_PARAM_READWRITE);
	menu_button_props[PROP_MB_POPOVER] =
		g_param_spec_object("popover", "Popover", "Popover", GTK_TYPE_POPOVER,
				    G_PARAM_READWRITE);
	menu_button_props[PROP_MB_ICON_NAME] =
		g_param_spec_string("icon-name", "Icon name", "Icon name", NULL, G_PARAM_READWRITE);
	menu_button_props[PROP_MB_ALWAYS_SHOW_ARROW] =
		g_param_spec_boolean("always-show-arrow", "Always show arrow",
				     "Always show arrow", FALSE, G_PARAM_READWRITE);
	menu_button_props[PROP_MB_LABEL] =
		g_param_spec_string("label", "Label", "Label", NULL, G_PARAM_READWRITE);
	menu_button_props[PROP_MB_USE_UNDERLINE] =
		g_param_spec_boolean("use-underline", "Use underline", "Use underline", FALSE,
				     G_PARAM_READWRITE);
	menu_button_props[PROP_MB_HAS_FRAME] =
		g_param_spec_boolean("has-frame", "Has frame", "Has frame", TRUE, G_PARAM_READWRITE);
	menu_button_props[PROP_MB_PRIMARY] =
		g_param_spec_boolean("primary", "Primary", "Primary", FALSE, G_PARAM_READWRITE);
	menu_button_props[PROP_MB_CHILD] =
		g_param_spec_object("child", "Child", "Child widget", GTK_TYPE_WIDGET,
				    G_PARAM_READWRITE);
	menu_button_props[PROP_MB_ACTIVE] =
		g_param_spec_boolean("active", "Active", "Active", FALSE, G_PARAM_READWRITE);
	menu_button_props[PROP_MB_CAN_SHRINK] =
		g_param_spec_boolean("can-shrink", "Can shrink", "Can shrink", FALSE,
				     G_PARAM_READWRITE);
	g_object_class_install_properties(object_class, N_MB_PROPS, menu_button_props);

	g_signal_new("activate", GTK_TYPE_MENU_BUTTON, G_SIGNAL_RUN_FIRST | G_SIGNAL_ACTION,
		     (guint)G_STRUCT_OFFSET(GtkMenuButtonClass, activate), NULL, NULL, NULL,
		     G_TYPE_NONE, 0);
}

static void gtk_menu_button_init(GtkMenuButton *self)
{
	GtkMenuButtonPrivate *priv = mb_priv(self);
	priv->direction = GTK_ARROW_DOWN;
	priv->has_frame = TRUE;
	gtk_widget_add_css_class(GTK_WIDGET(self), "menu-button");
	priv->button = gtk_button_new();
	gtk_widget_set_parent(priv->button, GTK_WIDGET(self));
	g_signal_connect(priv->button, "clicked", G_CALLBACK(on_internal_button_clicked), self);
	/* Upstream GtkMenuButton content box has spacing 0; Adwaita CSS
	 * applies border-spacing to button > box. */
	priv->content = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
	gtk_button_set_child(GTK_BUTTON(priv->button), priv->content);
	priv->icon_image = gtk_image_new();
	gtk_widget_set_visible(priv->icon_image, FALSE);
	gtk_box_append(GTK_BOX(priv->content), priv->icon_image);
	priv->label_widget = gtk_label_new("");
	gtk_widget_set_hexpand(priv->label_widget, TRUE);
	gtk_widget_set_visible(priv->label_widget, FALSE);
	gtk_box_append(GTK_BOX(priv->content), priv->label_widget);
	priv->arrow_widget = g_object_new(DTK_TYPE_ARROW_ICON, NULL);
	gtk_box_append(GTK_BOX(priv->content), priv->arrow_widget);
	menu_button_update_arrow(self);
	menu_button_update_sensitivity(self);
}

/* ------------------------------------------------------------------ */
/* Public API                                                          */
/* ------------------------------------------------------------------ */

GtkWidget *gtk_menu_button_new(void)
{
	return g_object_new(GTK_TYPE_MENU_BUTTON, NULL);
}

void gtk_menu_button_set_popover(GtkMenuButton *menu_button, GtkWidget *popover)
{
	g_return_if_fail(GTK_IS_MENU_BUTTON(menu_button));
	g_return_if_fail(popover == NULL || GTK_IS_POPOVER(popover));
	menu_button_set_popover_internal(menu_button, popover, TRUE);
}

GtkPopover *gtk_menu_button_get_popover(GtkMenuButton *menu_button)
{
	g_return_val_if_fail(GTK_IS_MENU_BUTTON(menu_button), NULL);
	GtkWidget *popover = mb_priv(menu_button)->popover;
	return popover ? GTK_POPOVER(popover) : NULL;
}

void gtk_menu_button_set_direction(GtkMenuButton *menu_button, GtkArrowType direction)
{
	g_return_if_fail(GTK_IS_MENU_BUTTON(menu_button));
	GtkMenuButtonPrivate *priv = mb_priv(menu_button);
	if (direction < GTK_ARROW_UP || direction > GTK_ARROW_NONE)
		return;
	if (priv->direction == direction)
		return;
	priv->direction = direction;
	menu_button_update_arrow(menu_button);
	if (menu_button_props[PROP_MB_DIRECTION])
		g_object_notify_by_pspec(G_OBJECT(menu_button), menu_button_props[PROP_MB_DIRECTION]);
}

GtkArrowType gtk_menu_button_get_direction(GtkMenuButton *menu_button)
{
	g_return_val_if_fail(GTK_IS_MENU_BUTTON(menu_button), GTK_ARROW_DOWN);
	return mb_priv(menu_button)->direction;
}

void gtk_menu_button_set_menu_model(GtkMenuButton *menu_button, GMenuModel *menu_model)
{
	g_return_if_fail(GTK_IS_MENU_BUTTON(menu_button));
	g_return_if_fail(menu_model == NULL || G_IS_MENU_MODEL(menu_model));
	GtkMenuButtonPrivate *priv = mb_priv(menu_button);
	if (priv->model == menu_model)
		return;
	g_object_freeze_notify(G_OBJECT(menu_button));
	if (menu_model) {
		GMenuModel *ref = g_object_ref(menu_model);
		GtkWidget *popover = gtk_popover_menu_new_from_model(ref);
		menu_button_set_popover_internal(menu_button, popover, TRUE);
		priv->model = ref;
	} else {
		menu_button_set_popover_internal(menu_button, NULL, TRUE);
	}
	if (menu_button_props[PROP_MB_MENU_MODEL])
		g_object_notify_by_pspec(G_OBJECT(menu_button), menu_button_props[PROP_MB_MENU_MODEL]);
	g_object_thaw_notify(G_OBJECT(menu_button));
}

GMenuModel *gtk_menu_button_get_menu_model(GtkMenuButton *menu_button)
{
	g_return_val_if_fail(GTK_IS_MENU_BUTTON(menu_button), NULL);
	return mb_priv(menu_button)->model;
}

void gtk_menu_button_set_icon_name(GtkMenuButton *menu_button, const char *icon_name)
{
	g_return_if_fail(GTK_IS_MENU_BUTTON(menu_button));
	GtkMenuButtonPrivate *priv = mb_priv(menu_button);
	if (g_strcmp0(priv->icon_name, icon_name) == 0)
		return;
	g_object_freeze_notify(G_OBJECT(menu_button));
	if (icon_name) {
		menu_button_clear_child_widgets(menu_button);
		if (priv->label) {
			g_free(priv->label);
			priv->label = NULL;
			if (menu_button_props[PROP_MB_LABEL])
				g_object_notify_by_pspec(G_OBJECT(menu_button),
							 menu_button_props[PROP_MB_LABEL]);
			if (menu_button_props[PROP_MB_CHILD])
				g_object_notify_by_pspec(G_OBJECT(menu_button),
							 menu_button_props[PROP_MB_CHILD]);
		}
		gtk_widget_set_visible(priv->label_widget, FALSE);
		gtk_image_set_from_icon_name(GTK_IMAGE(priv->icon_image), icon_name);
		gtk_widget_set_visible(priv->icon_image, TRUE);
	} else {
		gtk_widget_set_visible(priv->icon_image, FALSE);
	}
	g_free(priv->icon_name);
	priv->icon_name = g_strdup(icon_name);
	menu_button_update_arrow(menu_button);
	if (menu_button_props[PROP_MB_ICON_NAME])
		g_object_notify_by_pspec(G_OBJECT(menu_button), menu_button_props[PROP_MB_ICON_NAME]);
	g_object_thaw_notify(G_OBJECT(menu_button));
}

const char *gtk_menu_button_get_icon_name(GtkMenuButton *menu_button)
{
	g_return_val_if_fail(GTK_IS_MENU_BUTTON(menu_button), NULL);
	return mb_priv(menu_button)->icon_name;
}

void gtk_menu_button_set_always_show_arrow(GtkMenuButton *menu_button, gboolean always_show_arrow)
{
	g_return_if_fail(GTK_IS_MENU_BUTTON(menu_button));
	GtkMenuButtonPrivate *priv = mb_priv(menu_button);
	if (priv->always_show_arrow == (always_show_arrow != FALSE))
		return;
	priv->always_show_arrow = always_show_arrow != FALSE;
	menu_button_update_arrow(menu_button);
	if (menu_button_props[PROP_MB_ALWAYS_SHOW_ARROW])
		g_object_notify_by_pspec(G_OBJECT(menu_button),
					 menu_button_props[PROP_MB_ALWAYS_SHOW_ARROW]);
}

gboolean gtk_menu_button_get_always_show_arrow(GtkMenuButton *menu_button)
{
	g_return_val_if_fail(GTK_IS_MENU_BUTTON(menu_button), FALSE);
	return mb_priv(menu_button)->always_show_arrow;
}

void gtk_menu_button_set_label(GtkMenuButton *menu_button, const char *label)
{
	g_return_if_fail(GTK_IS_MENU_BUTTON(menu_button));
	GtkMenuButtonPrivate *priv = mb_priv(menu_button);
	if (g_strcmp0(priv->label, label) == 0)
		return;
	g_object_freeze_notify(G_OBJECT(menu_button));
	if (label && *label) {
		menu_button_clear_child_widgets(menu_button);
		if (priv->icon_name) {
			g_free(priv->icon_name);
			priv->icon_name = NULL;
			if (menu_button_props[PROP_MB_CHILD])
				g_object_notify_by_pspec(G_OBJECT(menu_button),
							 menu_button_props[PROP_MB_CHILD]);
			if (menu_button_props[PROP_MB_ICON_NAME])
				g_object_notify_by_pspec(G_OBJECT(menu_button),
							 menu_button_props[PROP_MB_ICON_NAME]);
		}
		gtk_widget_set_visible(priv->icon_image, FALSE);
		gtk_label_set_use_underline(GTK_LABEL(priv->label_widget), priv->use_underline);
		gtk_label_set_ellipsize(GTK_LABEL(priv->label_widget),
					priv->can_shrink ? PANGO_ELLIPSIZE_END :
							   PANGO_ELLIPSIZE_NONE);
		gtk_label_set_text(GTK_LABEL(priv->label_widget), label);
		gtk_widget_set_visible(priv->label_widget, TRUE);
	} else {
		label = NULL;
		gtk_widget_set_visible(priv->label_widget, FALSE);
	}
	g_free(priv->label);
	priv->label = g_strdup(label);
	menu_button_update_arrow(menu_button);
	if (menu_button_props[PROP_MB_LABEL])
		g_object_notify_by_pspec(G_OBJECT(menu_button), menu_button_props[PROP_MB_LABEL]);
	g_object_thaw_notify(G_OBJECT(menu_button));
}

const char *gtk_menu_button_get_label(GtkMenuButton *menu_button)
{
	g_return_val_if_fail(GTK_IS_MENU_BUTTON(menu_button), NULL);
	return mb_priv(menu_button)->label;
}

void gtk_menu_button_set_use_underline(GtkMenuButton *menu_button, gboolean use_underline)
{
	g_return_if_fail(GTK_IS_MENU_BUTTON(menu_button));
	GtkMenuButtonPrivate *priv = mb_priv(menu_button);
	if (priv->use_underline == (use_underline != FALSE))
		return;
	priv->use_underline = use_underline != FALSE;
	if (priv->label_widget)
		gtk_label_set_use_underline(GTK_LABEL(priv->label_widget), priv->use_underline);
	if (menu_button_props[PROP_MB_USE_UNDERLINE])
		g_object_notify_by_pspec(G_OBJECT(menu_button),
					 menu_button_props[PROP_MB_USE_UNDERLINE]);
}

gboolean gtk_menu_button_get_use_underline(GtkMenuButton *menu_button)
{
	g_return_val_if_fail(GTK_IS_MENU_BUTTON(menu_button), FALSE);
	return mb_priv(menu_button)->use_underline;
}

void gtk_menu_button_set_has_frame(GtkMenuButton *menu_button, gboolean has_frame)
{
	g_return_if_fail(GTK_IS_MENU_BUTTON(menu_button));
	GtkMenuButtonPrivate *priv = mb_priv(menu_button);
	if (priv->has_frame == (has_frame != FALSE))
		return;
	priv->has_frame = has_frame != FALSE;
	if (priv->button)
		gtk_button_set_has_frame(GTK_BUTTON(priv->button), priv->has_frame);
	if (menu_button_props[PROP_MB_HAS_FRAME])
		g_object_notify_by_pspec(G_OBJECT(menu_button), menu_button_props[PROP_MB_HAS_FRAME]);
}

gboolean gtk_menu_button_get_has_frame(GtkMenuButton *menu_button)
{
	g_return_val_if_fail(GTK_IS_MENU_BUTTON(menu_button), TRUE);
	return mb_priv(menu_button)->has_frame;
}

void gtk_menu_button_popup(GtkMenuButton *menu_button)
{
	g_return_if_fail(GTK_IS_MENU_BUTTON(menu_button));
	GtkMenuButtonPrivate *priv = mb_priv(menu_button);
	if (priv->active && priv->popover && gtk_widget_get_visible(priv->popover))
		return;
	menu_button_set_active_internal(menu_button, TRUE, TRUE);
	if (!priv->popover) {
		/* create_popup_func did not create a popup; stay inactive. */
		priv->active = TRUE;
		menu_button_set_active_internal(menu_button, FALSE, TRUE);
	}
}

void gtk_menu_button_popdown(GtkMenuButton *menu_button)
{
	g_return_if_fail(GTK_IS_MENU_BUTTON(menu_button));
	GtkMenuButtonPrivate *priv = mb_priv(menu_button);
	if (!priv->active && !(priv->popover && gtk_widget_get_visible(priv->popover))) {
		if (priv->popover && GTK_IS_POPOVER(priv->popover))
			gtk_popover_popdown(GTK_POPOVER(priv->popover));
		return;
	}
	menu_button_set_active_internal(menu_button, FALSE, TRUE);
}

void gtk_menu_button_set_create_popup_func(GtkMenuButton *menu_button,
					   GtkMenuButtonCreatePopupFunc func, gpointer user_data,
					   GDestroyNotify destroy_notify)
{
	g_return_if_fail(GTK_IS_MENU_BUTTON(menu_button));
	GtkMenuButtonPrivate *priv = mb_priv(menu_button);
	if (priv->create_popup_destroy_notify) {
		GDestroyNotify notify = priv->create_popup_destroy_notify;
		priv->create_popup_destroy_notify = NULL;
		notify(priv->create_popup_user_data);
	}
	priv->create_popup_func = func;
	priv->create_popup_user_data = user_data;
	priv->create_popup_destroy_notify = destroy_notify;
	menu_button_update_sensitivity(menu_button);
}

void gtk_menu_button_set_primary(GtkMenuButton *menu_button, gboolean primary)
{
	g_return_if_fail(GTK_IS_MENU_BUTTON(menu_button));
	GtkMenuButtonPrivate *priv = mb_priv(menu_button);
	if (priv->primary == (primary != FALSE))
		return;
	priv->primary = primary != FALSE;
	if (menu_button_props[PROP_MB_PRIMARY])
		g_object_notify_by_pspec(G_OBJECT(menu_button), menu_button_props[PROP_MB_PRIMARY]);
}

gboolean gtk_menu_button_get_primary(GtkMenuButton *menu_button)
{
	g_return_val_if_fail(GTK_IS_MENU_BUTTON(menu_button), FALSE);
	return mb_priv(menu_button)->primary;
}

void gtk_menu_button_set_child(GtkMenuButton *menu_button, GtkWidget *child)
{
	g_return_if_fail(GTK_IS_MENU_BUTTON(menu_button));
	g_return_if_fail(child == NULL || GTK_IS_WIDGET(child));
	GtkMenuButtonPrivate *priv = mb_priv(menu_button);
	if (priv->child == child)
		return;
	g_return_if_fail(child == NULL || gtk_widget_get_parent(child) == NULL);
	g_object_freeze_notify(G_OBJECT(menu_button));
	if (priv->child) {
		GtkWidget *old = priv->child;
		priv->child = NULL;
		if (gtk_widget_get_parent(old))
			gtk_widget_unparent(old);
	}
	gboolean had_label = priv->label != NULL;
	gboolean had_icon = priv->icon_name != NULL;
	if (child) {
		if (priv->label) {
			g_free(priv->label);
			priv->label = NULL;
		}
		if (priv->icon_name) {
			g_free(priv->icon_name);
			priv->icon_name = NULL;
		}
		gtk_widget_set_visible(priv->label_widget, FALSE);
		gtk_widget_set_visible(priv->icon_image, FALSE);
		priv->child = child;
		if (priv->content) {
			if (priv->arrow_widget &&
			    gtk_widget_get_parent(priv->arrow_widget) == priv->content)
				gtk_widget_insert_before(child, priv->content,
							 priv->arrow_widget);
			else
				gtk_box_append(GTK_BOX(priv->content), child);
		}
	}
	menu_button_update_arrow(menu_button);
	if (menu_button_props[PROP_MB_CHILD])
		g_object_notify_by_pspec(G_OBJECT(menu_button), menu_button_props[PROP_MB_CHILD]);
	if (had_label && menu_button_props[PROP_MB_LABEL])
		g_object_notify_by_pspec(G_OBJECT(menu_button), menu_button_props[PROP_MB_LABEL]);
	if (had_icon && menu_button_props[PROP_MB_ICON_NAME])
		g_object_notify_by_pspec(G_OBJECT(menu_button), menu_button_props[PROP_MB_ICON_NAME]);
	g_object_thaw_notify(G_OBJECT(menu_button));
}

GtkWidget *gtk_menu_button_get_child(GtkMenuButton *menu_button)
{
	g_return_val_if_fail(GTK_IS_MENU_BUTTON(menu_button), NULL);
	return mb_priv(menu_button)->child;
}

void gtk_menu_button_set_active(GtkMenuButton *menu_button, gboolean active)
{
	g_return_if_fail(GTK_IS_MENU_BUTTON(menu_button));
	menu_button_set_active_internal(menu_button, active, TRUE);
}

gboolean gtk_menu_button_get_active(GtkMenuButton *menu_button)
{
	g_return_val_if_fail(GTK_IS_MENU_BUTTON(menu_button), FALSE);
	return mb_priv(menu_button)->active;
}

void gtk_menu_button_set_can_shrink(GtkMenuButton *menu_button, gboolean can_shrink)
{
	g_return_if_fail(GTK_IS_MENU_BUTTON(menu_button));
	GtkMenuButtonPrivate *priv = mb_priv(menu_button);
	if (priv->can_shrink == (can_shrink != FALSE))
		return;
	priv->can_shrink = can_shrink != FALSE;
	if (priv->label_widget)
		gtk_label_set_ellipsize(GTK_LABEL(priv->label_widget),
					priv->can_shrink ? PANGO_ELLIPSIZE_END :
							   PANGO_ELLIPSIZE_NONE);
	if (menu_button_props[PROP_MB_CAN_SHRINK])
		g_object_notify_by_pspec(G_OBJECT(menu_button),
					 menu_button_props[PROP_MB_CAN_SHRINK]);
}

gboolean gtk_menu_button_get_can_shrink(GtkMenuButton *menu_button)
{
	g_return_val_if_fail(GTK_IS_MENU_BUTTON(menu_button), FALSE);
	return mb_priv(menu_button)->can_shrink;
}

gboolean dtk_menu_button_activate(GtkMenuButton *menu_button)
{
	g_return_val_if_fail(GTK_IS_MENU_BUTTON(menu_button), FALSE);
	if (!gtk_widget_is_sensitive(GTK_WIDGET(menu_button)) ||
	    !gtk_widget_is_visible(GTK_WIDGET(menu_button)))
		return FALSE;
	g_signal_emit_by_name(menu_button, "activate");
	return TRUE;
}
