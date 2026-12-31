/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK GtkLayoutManager / GtkLayoutChild / GtkGridLayout / GtkGridLayoutChild. */
#include "gtk-private.h"

#include <gtk/gtklayoutmanager.h>
#include <gtk/gtkgrid.h>

typedef struct {
	GtkLayoutManager *manager; /* borrowed */
	GtkWidget *child; /* borrowed */
} GtkLayoutChildPrivate;

static GtkLayoutChildPrivate *lc_priv(GtkLayoutChild *self)
{
	return g_type_instance_get_private((GTypeInstance *)self, GTK_TYPE_LAYOUT_CHILD);
}

G_DEFINE_TYPE_WITH_PRIVATE(GtkLayoutChild, gtk_layout_child, G_TYPE_OBJECT)

static void gtk_layout_child_class_init(GtkLayoutChildClass *klass)
{
	(void)klass;
}

static void gtk_layout_child_init(GtkLayoutChild *self)
{
	(void)self;
}

GtkLayoutManager *gtk_layout_child_get_layout_manager(GtkLayoutChild *child)
{
	g_return_val_if_fail(GTK_IS_LAYOUT_CHILD(child), NULL);
	return lc_priv(child)->manager;
}

GtkWidget *gtk_layout_child_get_child_widget(GtkLayoutChild *child)
{
	g_return_val_if_fail(GTK_IS_LAYOUT_CHILD(child), NULL);
	return lc_priv(child)->child;
}

typedef struct {
	GtkWidget *widget; /* borrowed */
	GHashTable *children; /* child -> GtkLayoutChild* (owned) */
} GtkLayoutManagerPrivate;

static GtkLayoutManagerPrivate *lm_priv(GtkLayoutManager *self)
{
	return g_type_instance_get_private((GTypeInstance *)self, GTK_TYPE_LAYOUT_MANAGER);
}

G_DEFINE_TYPE_WITH_PRIVATE(GtkLayoutManager, gtk_layout_manager, G_TYPE_OBJECT)

static void gtk_layout_manager_dispose(GObject *object)
{
	GtkLayoutManager *self = GTK_LAYOUT_MANAGER(object);
	GtkLayoutManagerPrivate *priv = lm_priv(self);
	if (priv->children) {
		g_hash_table_destroy(priv->children);
		priv->children = NULL;
	}
	priv->widget = NULL;
	G_OBJECT_CLASS(gtk_layout_manager_parent_class)->dispose(object);
}

static void gtk_layout_manager_get_property(GObject *object, guint prop_id, GValue *value,
					    GParamSpec *pspec)
{
	GtkLayoutManager *self = GTK_LAYOUT_MANAGER(object);
	GtkLayoutManagerPrivate *priv = lm_priv(self);
	(void)pspec;
	if (prop_id == 1)
		g_value_set_object(value, priv->widget);
	else
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
}

static void gtk_layout_manager_set_property(GObject *object, guint prop_id, const GValue *value,
					    GParamSpec *pspec)
{
	GtkLayoutManager *self = GTK_LAYOUT_MANAGER(object);
	GtkLayoutManagerPrivate *priv = lm_priv(self);
	(void)pspec;
	if (prop_id == 1)
		priv->widget = g_value_get_object(value);
	else
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
}

static void gtk_layout_manager_class_init(GtkLayoutManagerClass *klass)
{
	G_OBJECT_CLASS(klass)->dispose = gtk_layout_manager_dispose;
	G_OBJECT_CLASS(klass)->get_property = gtk_layout_manager_get_property;
	G_OBJECT_CLASS(klass)->set_property = gtk_layout_manager_set_property;
	g_object_class_install_property(G_OBJECT_CLASS(klass), 1,
		g_param_spec_object("widget", "Widget", "Widget", GTK_TYPE_WIDGET,
				    G_PARAM_READWRITE));
}

static void gtk_layout_manager_init(GtkLayoutManager *self)
{
	GtkLayoutManagerPrivate *priv = lm_priv(self);
	priv->children = g_hash_table_new_full(g_direct_hash, g_direct_equal, NULL,
					       g_object_unref);
}

GtkWidget *gtk_layout_manager_get_widget(GtkLayoutManager *manager)
{
	g_return_val_if_fail(GTK_IS_LAYOUT_MANAGER(manager), NULL);
	return lm_priv(manager)->widget;
}

GtkLayoutChild *gtk_layout_manager_get_layout_child(GtkLayoutManager *manager, GtkWidget *child)
{
	g_return_val_if_fail(GTK_IS_LAYOUT_MANAGER(manager), NULL);
	g_return_val_if_fail(GTK_IS_WIDGET(child), NULL);
	GtkLayoutManagerPrivate *priv = lm_priv(manager);
	GtkLayoutChild *layout_child = g_hash_table_lookup(priv->children, child);
	if (layout_child)
		return layout_child;
	GtkLayoutManagerClass *klass = GTK_LAYOUT_MANAGER_GET_CLASS(manager);
	if (!klass || !klass->create_layout_child)
		return NULL;
	layout_child = klass->create_layout_child(manager, priv->widget ? priv->widget : child,
						  child);
	if (!layout_child)
		return NULL;
	GtkLayoutChildPrivate *lcpriv = g_type_instance_get_private((GTypeInstance *)layout_child,
								    gtk_layout_child_get_type());
	lcpriv->manager = manager;
	lcpriv->child = child;
	g_hash_table_insert(priv->children, child, layout_child);
	return layout_child;
}


void gtk_layout_manager_measure(GtkLayoutManager *manager, GtkWidget *widget,
				GtkOrientation orientation, int for_size, int *minimum,
				int *natural, int *minimum_baseline, int *natural_baseline)
{
	g_return_if_fail(GTK_IS_LAYOUT_MANAGER(manager));
	g_return_if_fail(GTK_IS_WIDGET(widget));
	GtkLayoutManagerClass *klass = GTK_LAYOUT_MANAGER_GET_CLASS(manager);
	int min = 0, nat = 0, minb = -1, natb = -1;
	if (klass && klass->measure)
		klass->measure(manager, widget, orientation, for_size, &min, &nat, &minb, &natb);
	if (minimum)
		*minimum = min;
	if (natural)
		*natural = nat;
	if (minimum_baseline)
		*minimum_baseline = minb;
	if (natural_baseline)
		*natural_baseline = natb;
}

void gtk_layout_manager_allocate(GtkLayoutManager *manager, GtkWidget *widget,
				 int width, int height, int baseline)
{
	g_return_if_fail(GTK_IS_LAYOUT_MANAGER(manager));
	g_return_if_fail(GTK_IS_WIDGET(widget));
	GtkLayoutManagerClass *klass = GTK_LAYOUT_MANAGER_GET_CLASS(manager);
	if (klass && klass->allocate)
		klass->allocate(manager, widget, width, height, baseline);
}

GtkSizeRequestMode gtk_layout_manager_get_request_mode(GtkLayoutManager *manager)
{
	g_return_val_if_fail(GTK_IS_LAYOUT_MANAGER(manager), GTK_SIZE_REQUEST_CONSTANT_SIZE);
	GtkLayoutManagerClass *klass = GTK_LAYOUT_MANAGER_GET_CLASS(manager);
	GtkWidget *widget = gtk_layout_manager_get_widget(manager);
	if (klass && klass->get_request_mode && widget)
		return klass->get_request_mode(manager, widget);
	return GTK_SIZE_REQUEST_CONSTANT_SIZE;
}

void gtk_layout_manager_layout_changed(GtkLayoutManager *manager)
{
	g_return_if_fail(GTK_IS_LAYOUT_MANAGER(manager));
	GtkWidget *widget = gtk_layout_manager_get_widget(manager);
	if (widget)
		gtk_widget_queue_resize(widget);
}

/* ------------------------------------------------------------------ */
/* GtkGridLayout / GtkGridLayoutChild                                  */
/* ------------------------------------------------------------------ */

struct _GtkGridLayout {
	GtkLayoutManager parent_instance;
};

G_DEFINE_FINAL_TYPE(GtkGridLayout, gtk_grid_layout, GTK_TYPE_LAYOUT_MANAGER)

static GtkLayoutChild *grid_layout_create_layout_child(GtkLayoutManager *manager, GtkWidget *widget,
						       GtkWidget *for_child)
{
	GtkGridLayoutChild *child = g_object_new(GTK_TYPE_GRID_LAYOUT_CHILD, NULL);
	if (widget && GTK_IS_GRID(widget) && for_child) {
		int left = 0, top = 0, width = 1, height = 1;
		if (dtk_grid_query_child_position(GTK_GRID(widget), for_child, &left, &top,
						  &width, &height)) {
			g_object_set(child, "column", left, "row", top, "column-span", width,
				     "row-span", height, NULL);
		}
	}
	(void)manager;
	return GTK_LAYOUT_CHILD(child);
}

static void gtk_grid_layout_class_init(GtkGridLayoutClass *klass)
{
	GTK_LAYOUT_MANAGER_CLASS(klass)->create_layout_child = grid_layout_create_layout_child;
}

static void gtk_grid_layout_init(GtkGridLayout *self)
{
	(void)self;
}

GtkLayoutManager *gtk_grid_layout_new(void)
{
	return g_object_new(GTK_TYPE_GRID_LAYOUT, NULL);
}

struct _GtkGridLayoutChild {
	GtkLayoutChild parent_instance;
};

typedef struct {
	int row;
	int column;
	int row_span;
	int column_span;
} GtkGridLayoutChildPrivate;

static GtkGridLayoutChildPrivate *glc_priv(GtkGridLayoutChild *self)
{
	return g_type_instance_get_private((GTypeInstance *)self, GTK_TYPE_GRID_LAYOUT_CHILD);
}

G_DEFINE_FINAL_TYPE_WITH_PRIVATE(GtkGridLayoutChild, gtk_grid_layout_child,
				 GTK_TYPE_LAYOUT_CHILD)

static void grid_layout_child_sync(GtkGridLayoutChild *self)
{
	GtkGridLayoutChildPrivate *priv = glc_priv(self);
	GtkLayoutManager *manager = gtk_layout_child_get_layout_manager(GTK_LAYOUT_CHILD(self));
	GtkWidget *widget = gtk_layout_child_get_child_widget(GTK_LAYOUT_CHILD(self));
	GtkWidget *grid = manager ? gtk_layout_manager_get_widget(manager) : NULL;
	if (grid && GTK_IS_GRID(grid) && widget)
		dtk_grid_update_child_position(GTK_GRID(grid), widget, priv->column, priv->row);
}

static void gtk_grid_layout_child_get_property(GObject *object, guint prop_id, GValue *value,
					       GParamSpec *pspec)
{
	GtkGridLayoutChildPrivate *priv = glc_priv(GTK_GRID_LAYOUT_CHILD(object));
	(void)pspec;
	switch (prop_id) {
	case 1: g_value_set_int(value, priv->column); break;
	case 2: g_value_set_int(value, priv->row); break;
	case 3: g_value_set_int(value, priv->column_span); break;
	case 4: g_value_set_int(value, priv->row_span); break;
	default: G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec); break;
	}
}

static void gtk_grid_layout_child_set_property(GObject *object, guint prop_id,
					       const GValue *value, GParamSpec *pspec)
{
	GtkGridLayoutChildPrivate *priv = glc_priv(GTK_GRID_LAYOUT_CHILD(object));
	(void)pspec;
	switch (prop_id) {
	case 1: priv->column = g_value_get_int(value); break;
	case 2: priv->row = g_value_get_int(value); break;
	case 3: priv->column_span = g_value_get_int(value); break;
	case 4: priv->row_span = g_value_get_int(value); break;
	default: G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec); return;
	}
	grid_layout_child_sync(GTK_GRID_LAYOUT_CHILD(object));
}

static void gtk_grid_layout_child_class_init(GtkGridLayoutChildClass *klass)
{
	G_OBJECT_CLASS(klass)->get_property = gtk_grid_layout_child_get_property;
	G_OBJECT_CLASS(klass)->set_property = gtk_grid_layout_child_set_property;
	g_object_class_install_property(G_OBJECT_CLASS(klass), 1,
		g_param_spec_int("column", "Column", "Column", -1000, 1000, 0, G_PARAM_READWRITE));
	g_object_class_install_property(G_OBJECT_CLASS(klass), 2,
		g_param_spec_int("row", "Row", "Row", -1000, 1000, 0, G_PARAM_READWRITE));
	g_object_class_install_property(G_OBJECT_CLASS(klass), 3,
		g_param_spec_int("column-span", "Column span", "Column span", 1, 1000, 1,
				 G_PARAM_READWRITE));
	g_object_class_install_property(G_OBJECT_CLASS(klass), 4,
		g_param_spec_int("row-span", "Row span", "Row span", 1, 1000, 1,
				 G_PARAM_READWRITE));
}

static void gtk_grid_layout_child_init(GtkGridLayoutChild *self)
{
	GtkGridLayoutChildPrivate *priv = glc_priv(self);
	priv->row = 0;
	priv->column = 0;
	priv->row_span = 1;
	priv->column_span = 1;
}

int gtk_grid_layout_child_get_row(GtkGridLayoutChild *child)
{
	g_return_val_if_fail(GTK_IS_GRID_LAYOUT_CHILD(child), 0);
	return glc_priv(child)->row;
}

void gtk_grid_layout_child_set_row(GtkGridLayoutChild *child, int row)
{
	g_return_if_fail(GTK_IS_GRID_LAYOUT_CHILD(child));
glc_priv(child)->row = row;
	grid_layout_child_sync(child);
}

int gtk_grid_layout_child_get_column(GtkGridLayoutChild *child)
{
	g_return_val_if_fail(GTK_IS_GRID_LAYOUT_CHILD(child), 0);
	return glc_priv(child)->column;
}

void gtk_grid_layout_child_set_column(GtkGridLayoutChild *child, int column)
{
	g_return_if_fail(GTK_IS_GRID_LAYOUT_CHILD(child));
glc_priv(child)->column = column;
	grid_layout_child_sync(child);
}

int gtk_grid_layout_child_get_row_span(GtkGridLayoutChild *child)
{
	g_return_val_if_fail(GTK_IS_GRID_LAYOUT_CHILD(child), 1);
	return glc_priv(child)->row_span;
}

void gtk_grid_layout_child_set_row_span(GtkGridLayoutChild *child, int span)
{
	g_return_if_fail(GTK_IS_GRID_LAYOUT_CHILD(child));
glc_priv(child)->row_span = span;
}

int gtk_grid_layout_child_get_column_span(GtkGridLayoutChild *child)
{
	g_return_val_if_fail(GTK_IS_GRID_LAYOUT_CHILD(child), 1);
	return glc_priv(child)->column_span;
}

void gtk_grid_layout_child_set_column_span(GtkGridLayoutChild *child, int span)
{
	g_return_if_fail(GTK_IS_GRID_LAYOUT_CHILD(child));
glc_priv(child)->column_span = span;
}
