/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK GtkPopoverBin: single-child container with an attached popover
 * (source-compatible subset of GTK 4.22).
 */
#include "gtk-private.h"
#include <gtk/gtkpopovermenu.h>

#include <string.h>

struct _GtkPopoverBin {
	GtkWidget parent_instance;
};

typedef struct {
	GtkWidget *child;
	GtkWidget *popover;
	GMenuModel *menu_model; /* owned */
	gboolean handle_input;
	gulong popover_map_handler;
	gulong popover_unmap_handler;
} GtkPopoverBinPrivate;

G_DEFINE_FINAL_TYPE_WITH_PRIVATE(GtkPopoverBin, gtk_popover_bin, GTK_TYPE_WIDGET)

typedef enum {
	PB_PROP_0 = 1,
	PB_PROP_CHILD,
	PB_PROP_POPOVER,
	PB_PROP_MENU_MODEL,
	PB_PROP_HANDLE_INPUT,
	N_PB_PROPS
} PopoverBinProp;

static GParamSpec *pb_props[N_PB_PROPS];

static GtkPopoverBinPrivate *pb_priv(GtkPopoverBin *self)
{
	return g_type_instance_get_private((GTypeInstance *)self, GTK_TYPE_POPOVER_BIN);
}

static void on_popover_map(GtkWidget *popover, gpointer data)
{
	(void)popover;
	GtkPopoverBin *self = data;
	GtkPopoverBinPrivate *priv = pb_priv(self);
	if (priv->child)
		gtk_widget_add_css_class(priv->child, "has-open-popup");
}

static void on_popover_unmap(GtkWidget *popover, gpointer data)
{
	(void)popover;
	GtkPopoverBin *self = data;
	GtkPopoverBinPrivate *priv = pb_priv(self);
	if (priv->child)
		gtk_widget_remove_css_class(priv->child, "has-open-popup");
}

static void popup_action(GtkWidget *widget, const char *action_name, GVariant *parameters)
{
	(void)action_name;
	(void)parameters;
	gtk_popover_bin_popup(GTK_POPOVER_BIN(widget));
}

static void gtk_popover_bin_set_property(GObject *object, guint prop_id, const GValue *value,
					 GParamSpec *pspec)
{
	(void)pspec;
	GtkPopoverBin *self = GTK_POPOVER_BIN(object);
	switch (prop_id) {
	case PB_PROP_CHILD:
		gtk_popover_bin_set_child(self, g_value_get_object(value));
		break;
	case PB_PROP_POPOVER:
		gtk_popover_bin_set_popover(self, g_value_get_object(value));
		break;
	case PB_PROP_MENU_MODEL:
		gtk_popover_bin_set_menu_model(self, g_value_get_object(value));
		break;
	case PB_PROP_HANDLE_INPUT:
		gtk_popover_bin_set_handle_input(self, g_value_get_boolean(value));
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
		break;
	}
}

static void gtk_popover_bin_get_property(GObject *object, guint prop_id, GValue *value,
					 GParamSpec *pspec)
{
	(void)pspec;
	GtkPopoverBin *self = GTK_POPOVER_BIN(object);
	GtkPopoverBinPrivate *priv = pb_priv(self);
	switch (prop_id) {
	case PB_PROP_CHILD:
		g_value_set_object(value, priv->child);
		break;
	case PB_PROP_POPOVER:
		g_value_set_object(value, priv->popover);
		break;
	case PB_PROP_MENU_MODEL:
		g_value_set_object(value, priv->menu_model);
		break;
	case PB_PROP_HANDLE_INPUT:
		g_value_set_boolean(value, priv->handle_input);
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
		break;
	}
}

static void pb_measure(GtkWidget *widget, GtkOrientation orientation, int for_size, int *minimum,
		       int *natural, int *minimum_baseline, int *natural_baseline)
{
	GtkPopoverBin *self = GTK_POPOVER_BIN(widget);
	GtkPopoverBinPrivate *priv = pb_priv(self);
	int min = 0, nat = 0;
	if (priv->child && gtk_widget_get_visible(priv->child) &&
	    gtk_widget_get_child_visible(priv->child))
		gtk_widget_measure(priv->child, orientation, for_size, &min, &nat, NULL, NULL);
	*minimum = min;
	*natural = nat;
	if (minimum_baseline)
		*minimum_baseline = -1;
	if (natural_baseline)
		*natural_baseline = -1;
}

static void pb_size_allocate(GtkWidget *widget, int width, int height, int baseline)
{
	GtkPopoverBin *self = GTK_POPOVER_BIN(widget);
	GtkPopoverBinPrivate *priv = pb_priv(self);
	if (!priv->child || !gtk_widget_get_visible(priv->child) ||
	    !gtk_widget_get_child_visible(priv->child))
		return;
	dtk_widget_layout_child(widget, priv->child, 0, 0, width, height, baseline);
}

static void pb_compute_expand(GtkWidget *widget, gboolean *hexpand_p, gboolean *vexpand_p)
{
	GtkPopoverBin *self = GTK_POPOVER_BIN(widget);
	GtkPopoverBinPrivate *priv = pb_priv(self);
	*hexpand_p = priv->child ? dtk_widget_compute_expand(priv->child,
							    GTK_ORIENTATION_HORIZONTAL) :
				   FALSE;
	*vexpand_p = priv->child ? dtk_widget_compute_expand(priv->child,
							    GTK_ORIENTATION_VERTICAL) :
				   FALSE;
}

static void gtk_popover_bin_dispose(GObject *object)
{
	GtkPopoverBin *self = GTK_POPOVER_BIN(object);
	GtkPopoverBinPrivate *priv = pb_priv(self);
	if (priv->popover) {
		GtkWidget *popover = priv->popover;
		priv->popover = NULL;
		if (priv->popover_map_handler)
			g_signal_handler_disconnect(popover, priv->popover_map_handler);
		if (priv->popover_unmap_handler)
			g_signal_handler_disconnect(popover, priv->popover_unmap_handler);
		priv->popover_map_handler = priv->popover_unmap_handler = 0;
		if (gtk_widget_get_parent(popover))
			gtk_widget_unparent(popover);
	}
	if (priv->child) {
		GtkWidget *child = priv->child;
		priv->child = NULL;
		if (gtk_widget_get_parent(child))
			gtk_widget_unparent(child);
	}
	if (priv->menu_model) {
		g_object_unref(priv->menu_model);
		priv->menu_model = NULL;
	}
	G_OBJECT_CLASS(gtk_popover_bin_parent_class)->dispose(object);
}

static void gtk_popover_bin_class_init(GtkPopoverBinClass *klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS(klass);
	GtkWidgetClass *widget_class = GTK_WIDGET_CLASS(klass);
	object_class->set_property = gtk_popover_bin_set_property;
	object_class->get_property = gtk_popover_bin_get_property;
	object_class->dispose = gtk_popover_bin_dispose;
	widget_class->measure = pb_measure;
	widget_class->size_allocate = pb_size_allocate;
	widget_class->compute_expand = pb_compute_expand;
	gtk_widget_class_set_css_name(widget_class, "popoverbin");

	pb_props[PB_PROP_CHILD] =
		g_param_spec_object("child", "Child", "Child widget", GTK_TYPE_WIDGET,
				    G_PARAM_READWRITE);
	pb_props[PB_PROP_POPOVER] =
		g_param_spec_object("popover", "Popover", "Popover widget", GTK_TYPE_POPOVER,
				    G_PARAM_READWRITE);
	pb_props[PB_PROP_MENU_MODEL] =
		g_param_spec_object("menu-model", "Menu model", "Menu model", G_TYPE_MENU_MODEL,
				    G_PARAM_READWRITE);
	pb_props[PB_PROP_HANDLE_INPUT] =
		g_param_spec_boolean("handle-input", "Handle input", "Handle context input",
				     FALSE, G_PARAM_READWRITE);
	g_object_class_install_properties(object_class, N_PB_PROPS, pb_props);
	gtk_widget_class_install_action(widget_class, "menu.popup", NULL, popup_action);
}

static void gtk_popover_bin_init(GtkPopoverBin *self)
{
	(void)self;
}

GtkWidget *gtk_popover_bin_new(void)
{
	return g_object_new(GTK_TYPE_POPOVER_BIN, NULL);
}

void gtk_popover_bin_set_child(GtkPopoverBin *self, GtkWidget *child)
{
	g_return_if_fail(GTK_IS_POPOVER_BIN(self));
	g_return_if_fail(child == NULL || GTK_IS_WIDGET(child));
	GtkPopoverBinPrivate *priv = pb_priv(self);
	if (priv->child == child)
		return;
	if (priv->child) {
		GtkWidget *old = priv->child;
		priv->child = NULL;
		gtk_widget_unparent(old);
	}
	if (child) {
		priv->child = child;
		gtk_widget_set_parent(child, GTK_WIDGET(self));
	}
	if (pb_props[PB_PROP_CHILD])
		g_object_notify_by_pspec(G_OBJECT(self), pb_props[PB_PROP_CHILD]);
	gtk_widget_queue_resize(GTK_WIDGET(self));
	gtk_widget_queue_draw(GTK_WIDGET(self));
}

GtkWidget *gtk_popover_bin_get_child(GtkPopoverBin *self)
{
	g_return_val_if_fail(GTK_IS_POPOVER_BIN(self), NULL);
	return pb_priv(self)->child;
}

void gtk_popover_bin_set_menu_model(GtkPopoverBin *self, GMenuModel *model)
{
	g_return_if_fail(GTK_IS_POPOVER_BIN(self));
	g_return_if_fail(model == NULL || G_IS_MENU_MODEL(model));
	GtkPopoverBinPrivate *priv = pb_priv(self);
	if (priv->menu_model == model)
		return;
	g_object_freeze_notify(G_OBJECT(self));
	if (model) {
		GMenuModel *ref = g_object_ref(model);
		GtkWidget *popover = gtk_popover_menu_new_from_model(ref);
		gtk_popover_set_position(GTK_POPOVER(popover), GTK_POS_BOTTOM);
		gtk_popover_bin_set_popover(self, popover);
		priv->menu_model = ref;
	} else {
		gtk_popover_bin_set_popover(self, NULL);
	}
	if (pb_props[PB_PROP_MENU_MODEL])
		g_object_notify_by_pspec(G_OBJECT(self), pb_props[PB_PROP_MENU_MODEL]);
	g_object_thaw_notify(G_OBJECT(self));
}

GMenuModel *gtk_popover_bin_get_menu_model(GtkPopoverBin *self)
{
	g_return_val_if_fail(GTK_IS_POPOVER_BIN(self), NULL);
	return pb_priv(self)->menu_model;
}

void gtk_popover_bin_set_popover(GtkPopoverBin *self, GtkWidget *popover)
{
	g_return_if_fail(GTK_IS_POPOVER_BIN(self));
	g_return_if_fail(popover == NULL || GTK_IS_POPOVER(popover));
	GtkPopoverBinPrivate *priv = pb_priv(self);
	if (priv->popover == popover)
		return;
	g_object_freeze_notify(G_OBJECT(self));
	if (priv->menu_model) {
		g_object_unref(priv->menu_model);
		priv->menu_model = NULL;
	}
	if (priv->popover) {
		GtkWidget *old = priv->popover;
		priv->popover = NULL;
		if (priv->popover_map_handler)
			g_signal_handler_disconnect(old, priv->popover_map_handler);
		if (priv->popover_unmap_handler)
			g_signal_handler_disconnect(old, priv->popover_unmap_handler);
		priv->popover_map_handler = priv->popover_unmap_handler = 0;
		if (gtk_widget_get_visible(old))
			gtk_widget_set_visible(old, FALSE);
		if (gtk_widget_get_parent(old))
			gtk_widget_unparent(old);
	}
	if (popover) {
		priv->popover = popover;
		gtk_widget_set_parent(popover, GTK_WIDGET(self));
		priv->popover_map_handler = g_signal_connect(popover, "map",
							     G_CALLBACK(on_popover_map), self);
		priv->popover_unmap_handler = g_signal_connect(popover, "unmap",
							       G_CALLBACK(on_popover_unmap), self);
	}
	if (pb_props[PB_PROP_POPOVER])
		g_object_notify_by_pspec(G_OBJECT(self), pb_props[PB_PROP_POPOVER]);
	if (pb_props[PB_PROP_MENU_MODEL])
		g_object_notify_by_pspec(G_OBJECT(self), pb_props[PB_PROP_MENU_MODEL]);
	g_object_thaw_notify(G_OBJECT(self));
}

GtkWidget *gtk_popover_bin_get_popover(GtkPopoverBin *self)
{
	g_return_val_if_fail(GTK_IS_POPOVER_BIN(self), NULL);
	return pb_priv(self)->popover;
}

void gtk_popover_bin_popup(GtkPopoverBin *self)
{
	g_return_if_fail(GTK_IS_POPOVER_BIN(self));
	GtkPopoverBinPrivate *priv = pb_priv(self);
	if (!priv->popover)
		return;
	gtk_popover_set_pointing_to(GTK_POPOVER(priv->popover), NULL);
	gtk_popover_popup(GTK_POPOVER(priv->popover));
}

void gtk_popover_bin_popdown(GtkPopoverBin *self)
{
	g_return_if_fail(GTK_IS_POPOVER_BIN(self));
	GtkPopoverBinPrivate *priv = pb_priv(self);
	if (priv->popover)
		gtk_popover_popdown(GTK_POPOVER(priv->popover));
}

void gtk_popover_bin_set_handle_input(GtkPopoverBin *self, gboolean handle_input)
{
	g_return_if_fail(GTK_IS_POPOVER_BIN(self));
	GtkPopoverBinPrivate *priv = pb_priv(self);
	handle_input = handle_input != FALSE;
	if (priv->handle_input == handle_input)
		return;
	priv->handle_input = handle_input;
	if (handle_input) {
		/* Context-menu gestures are not implemented; clicking the child
		 * with handle-input set opens the popover. */
		gtk_widget_add_css_class(GTK_WIDGET(self), "handle-input");
	}
	if (pb_props[PB_PROP_HANDLE_INPUT])
		g_object_notify_by_pspec(G_OBJECT(self), pb_props[PB_PROP_HANDLE_INPUT]);
}

gboolean gtk_popover_bin_get_handle_input(GtkPopoverBin *self)
{
	g_return_val_if_fail(GTK_IS_POPOVER_BIN(self), FALSE);
	return pb_priv(self)->handle_input;
}
