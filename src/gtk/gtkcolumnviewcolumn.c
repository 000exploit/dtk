/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK GtkColumnViewColumn — column description for GtkColumnView.
 */
#include "dtk-listbase-private.h"

#include <gtk/gtkcolumnview.h>
#include <gtk/gtkcolumnviewcolumn.h>

#include <string.h>

struct _GtkColumnViewColumn {
	GObject parent_instance;
};

typedef struct {
	char *title;
	GtkListItemFactory *factory; /* owned */
	GtkSorter *sorter; /* owned */
	gboolean visible;
	GMenuModel *header_menu; /* owned */
	int fixed_width;
	gboolean resizable;
	gboolean expand;
	char *id;
	GtkColumnView *view; /* borrowed, weak-referenced */
	gboolean view_weak;
	int measured_width;
} GtkColumnViewColumnPrivate;

enum {
	PROP_CVC_0 = 0,
	PROP_CVC_TITLE,
	PROP_CVC_FACTORY,
	PROP_CVC_SORTER,
	PROP_CVC_VISIBLE,
	PROP_CVC_HEADER_MENU,
	PROP_CVC_FIXED_WIDTH,
	PROP_CVC_RESIZABLE,
	PROP_CVC_EXPAND,
	PROP_CVC_ID,
	PROP_CVC_COLUMN_VIEW,
	N_CVC_PROPS
};

static GParamSpec *cvc_props[N_CVC_PROPS];

G_DEFINE_FINAL_TYPE_WITH_PRIVATE(GtkColumnViewColumn, gtk_column_view_column, G_TYPE_OBJECT)

static GtkColumnViewColumnPrivate *cvc_priv(GtkColumnViewColumn *self)
{
	return g_type_instance_get_private((GTypeInstance *)self,
					   GTK_TYPE_COLUMN_VIEW_COLUMN);
}

static void cvc_view_weak_notify(gpointer data, GObject *where)
{
	(void)where;
	GtkColumnViewColumn *self = GTK_COLUMN_VIEW_COLUMN(data);
	if (!self)
		return;
	GtkColumnViewColumnPrivate *priv = cvc_priv(self);
	priv->view = NULL;
	priv->view_weak = FALSE;
}

void dtk_column_view_column_set_view_internal(GtkColumnViewColumn *self, GtkColumnView *view)
{
	g_return_if_fail(GTK_IS_COLUMN_VIEW_COLUMN(self));
	GtkColumnViewColumnPrivate *priv = cvc_priv(self);
	if (priv->view == view)
		return;
	if (priv->view && priv->view_weak) {
		g_object_weak_unref(G_OBJECT(priv->view), cvc_view_weak_notify, self);
		priv->view_weak = FALSE;
	}
	priv->view = view;
	if (view) {
		g_object_weak_ref(G_OBJECT(view), cvc_view_weak_notify, self);
		priv->view_weak = TRUE;
	}
	g_object_notify_by_pspec(G_OBJECT(self), cvc_props[PROP_CVC_COLUMN_VIEW]);
}

int dtk_column_view_column_get_measured_width(GtkColumnViewColumn *self)
{
	g_return_val_if_fail(GTK_IS_COLUMN_VIEW_COLUMN(self), 0);
	return cvc_priv(self)->measured_width;
}

void dtk_column_view_column_set_measured_width(GtkColumnViewColumn *self, int width)
{
	g_return_if_fail(GTK_IS_COLUMN_VIEW_COLUMN(self));
	if (width < 0)
		width = 0;
	cvc_priv(self)->measured_width = width;
}

GtkListItemFactory *
dtk_column_view_column_get_factory_internal(GtkColumnViewColumn *self)
{
	g_return_val_if_fail(GTK_IS_COLUMN_VIEW_COLUMN(self), NULL);
	return cvc_priv(self)->factory;
}

static void gtk_column_view_column_set_property(GObject *object, guint prop_id,
						const GValue *value, GParamSpec *pspec)
{
	(void)pspec;
	GtkColumnViewColumn *self = GTK_COLUMN_VIEW_COLUMN(object);
	switch (prop_id) {
	case PROP_CVC_TITLE:
		gtk_column_view_column_set_title(self, g_value_get_string(value));
		break;
	case PROP_CVC_FACTORY:
		gtk_column_view_column_set_factory(self, g_value_get_object(value));
		break;
	case PROP_CVC_SORTER:
		gtk_column_view_column_set_sorter(self, g_value_get_object(value));
		break;
	case PROP_CVC_VISIBLE:
		gtk_column_view_column_set_visible(self, g_value_get_boolean(value));
		break;
	case PROP_CVC_HEADER_MENU:
		gtk_column_view_column_set_header_menu(self, g_value_get_object(value));
		break;
	case PROP_CVC_FIXED_WIDTH:
		gtk_column_view_column_set_fixed_width(self, g_value_get_int(value));
		break;
	case PROP_CVC_RESIZABLE:
		gtk_column_view_column_set_resizable(self, g_value_get_boolean(value));
		break;
	case PROP_CVC_EXPAND:
		gtk_column_view_column_set_expand(self, g_value_get_boolean(value));
		break;
	case PROP_CVC_ID:
		gtk_column_view_column_set_id(self, g_value_get_string(value));
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
		break;
	}
}

static void gtk_column_view_column_get_property(GObject *object, guint prop_id,
						GValue *value, GParamSpec *pspec)
{
	(void)pspec;
	GtkColumnViewColumn *self = GTK_COLUMN_VIEW_COLUMN(object);
	GtkColumnViewColumnPrivate *priv = cvc_priv(self);
	switch (prop_id) {
	case PROP_CVC_TITLE:
		g_value_set_string(value, priv->title);
		break;
	case PROP_CVC_FACTORY:
		g_value_set_object(value, priv->factory);
		break;
	case PROP_CVC_SORTER:
		g_value_set_object(value, priv->sorter);
		break;
	case PROP_CVC_VISIBLE:
		g_value_set_boolean(value, priv->visible);
		break;
	case PROP_CVC_HEADER_MENU:
		g_value_set_object(value, priv->header_menu);
		break;
	case PROP_CVC_FIXED_WIDTH:
		g_value_set_int(value, priv->fixed_width);
		break;
	case PROP_CVC_RESIZABLE:
		g_value_set_boolean(value, priv->resizable);
		break;
	case PROP_CVC_EXPAND:
		g_value_set_boolean(value, priv->expand);
		break;
	case PROP_CVC_ID:
		g_value_set_string(value, priv->id);
		break;
	case PROP_CVC_COLUMN_VIEW:
		g_value_set_object(value, priv->view);
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
		break;
	}
}

static void gtk_column_view_column_dispose(GObject *object)
{
	GtkColumnViewColumn *self = GTK_COLUMN_VIEW_COLUMN(object);
	GtkColumnViewColumnPrivate *priv = cvc_priv(self);
	if (priv->view && priv->view_weak) {
		g_object_weak_unref(G_OBJECT(priv->view), cvc_view_weak_notify, self);
		priv->view_weak = FALSE;
	}
	priv->view = NULL;
	if (priv->factory) {
		g_object_unref(priv->factory);
		priv->factory = NULL;
	}
	if (priv->sorter) {
		g_object_unref(priv->sorter);
		priv->sorter = NULL;
	}
	if (priv->header_menu) {
		g_object_unref(priv->header_menu);
		priv->header_menu = NULL;
	}
	G_OBJECT_CLASS(gtk_column_view_column_parent_class)->dispose(object);
}

static void gtk_column_view_column_finalize(GObject *object)
{
	GtkColumnViewColumnPrivate *priv = cvc_priv(GTK_COLUMN_VIEW_COLUMN(object));
	g_free(priv->title);
	g_free(priv->id);
	priv->title = NULL;
	priv->id = NULL;
	G_OBJECT_CLASS(gtk_column_view_column_parent_class)->finalize(object);
}

static void gtk_column_view_column_class_init(GtkColumnViewColumnClass *klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS(klass);
	object_class->set_property = gtk_column_view_column_set_property;
	object_class->get_property = gtk_column_view_column_get_property;
	object_class->dispose = gtk_column_view_column_dispose;
	object_class->finalize = gtk_column_view_column_finalize;

	cvc_props[PROP_CVC_TITLE] =
		g_param_spec_string("title", "Title", "Column title", NULL, G_PARAM_READWRITE);
	cvc_props[PROP_CVC_FACTORY] =
		g_param_spec_object("factory", "Factory", "Cell factory",
				    GTK_TYPE_LIST_ITEM_FACTORY, G_PARAM_READWRITE);
	cvc_props[PROP_CVC_SORTER] =
		g_param_spec_object("sorter", "Sorter", "Column sorter", GTK_TYPE_SORTER,
				    G_PARAM_READWRITE);
	cvc_props[PROP_CVC_VISIBLE] =
		g_param_spec_boolean("visible", "Visible", "Column visibility", TRUE,
				     G_PARAM_READWRITE);
	cvc_props[PROP_CVC_HEADER_MENU] =
		g_param_spec_object("header-menu", "Header menu", "Header menu model",
				    G_TYPE_MENU_MODEL, G_PARAM_READWRITE);
	cvc_props[PROP_CVC_FIXED_WIDTH] =
		g_param_spec_int("fixed-width", "Fixed width", "Fixed column width", -1,
				 G_MAXINT, -1, G_PARAM_READWRITE);
	cvc_props[PROP_CVC_RESIZABLE] =
		g_param_spec_boolean("resizable", "Resizable", "Column is resizable", FALSE,
				     G_PARAM_READWRITE);
	cvc_props[PROP_CVC_EXPAND] =
		g_param_spec_boolean("expand", "Expand", "Column expands", FALSE,
				     G_PARAM_READWRITE);
	cvc_props[PROP_CVC_ID] =
		g_param_spec_string("id", "Id", "Column identifier", NULL, G_PARAM_READWRITE);
	cvc_props[PROP_CVC_COLUMN_VIEW] =
		g_param_spec_object("column-view", "Column view", "The column view",
				    GTK_TYPE_COLUMN_VIEW, G_PARAM_READABLE);
	g_object_class_install_properties(object_class, N_CVC_PROPS, cvc_props);
}

static void gtk_column_view_column_init(GtkColumnViewColumn *self)
{
	GtkColumnViewColumnPrivate *priv = cvc_priv(self);
	priv->title = NULL;
	priv->factory = NULL;
	priv->sorter = NULL;
	priv->visible = TRUE;
	priv->header_menu = NULL;
	priv->fixed_width = -1;
	priv->resizable = FALSE;
	priv->expand = FALSE;
	priv->id = NULL;
	priv->view = NULL;
	priv->view_weak = FALSE;
	priv->measured_width = 0;
}

GtkColumnViewColumn *gtk_column_view_column_new(const char *title,
						 GtkListItemFactory *factory)
{
	GtkColumnViewColumn *self = g_object_new(GTK_TYPE_COLUMN_VIEW_COLUMN, NULL);
	gtk_column_view_column_set_title(self, title);
	if (factory) {
		gtk_column_view_column_set_factory(self, factory);
		/* The constructor consumes the caller's factory reference. */
		g_object_unref(factory);
	}
	return self;
}

GtkColumnView *gtk_column_view_column_get_column_view(GtkColumnViewColumn *self)
{
	g_return_val_if_fail(GTK_IS_COLUMN_VIEW_COLUMN(self), NULL);
	return cvc_priv(self)->view;
}

void gtk_column_view_column_set_factory(GtkColumnViewColumn *self,
					GtkListItemFactory *factory)
{
	g_return_if_fail(GTK_IS_COLUMN_VIEW_COLUMN(self));
	GtkColumnViewColumnPrivate *priv = cvc_priv(self);
	if (priv->factory == factory)
		return;
	if (priv->factory)
		g_object_unref(priv->factory);
	priv->factory = factory ? g_object_ref(factory) : NULL;
	g_object_notify_by_pspec(G_OBJECT(self), cvc_props[PROP_CVC_FACTORY]);
	dtk_column_view_column_changed(self, 2);
}

GtkListItemFactory *gtk_column_view_column_get_factory(GtkColumnViewColumn *self)
{
	g_return_val_if_fail(GTK_IS_COLUMN_VIEW_COLUMN(self), NULL);
	return cvc_priv(self)->factory;
}

void gtk_column_view_column_set_title(GtkColumnViewColumn *self, const char *title)
{
	g_return_if_fail(GTK_IS_COLUMN_VIEW_COLUMN(self));
	GtkColumnViewColumnPrivate *priv = cvc_priv(self);
	if (g_strcmp0(priv->title, title) == 0)
		return;
	g_free(priv->title);
	priv->title = g_strdup(title);
	g_object_notify_by_pspec(G_OBJECT(self), cvc_props[PROP_CVC_TITLE]);
	dtk_column_view_column_changed(self, 1);
}

const char *gtk_column_view_column_get_title(GtkColumnViewColumn *self)
{
	g_return_val_if_fail(GTK_IS_COLUMN_VIEW_COLUMN(self), NULL);
	return cvc_priv(self)->title;
}

void gtk_column_view_column_set_sorter(GtkColumnViewColumn *self, GtkSorter *sorter)
{
	g_return_if_fail(GTK_IS_COLUMN_VIEW_COLUMN(self));
	GtkColumnViewColumnPrivate *priv = cvc_priv(self);
	if (priv->sorter == sorter)
		return;
	if (priv->sorter)
		g_object_unref(priv->sorter);
	priv->sorter = sorter ? g_object_ref(sorter) : NULL;
	g_object_notify_by_pspec(G_OBJECT(self), cvc_props[PROP_CVC_SORTER]);
	dtk_column_view_column_changed(self, 0);
}

GtkSorter *gtk_column_view_column_get_sorter(GtkColumnViewColumn *self)
{
	g_return_val_if_fail(GTK_IS_COLUMN_VIEW_COLUMN(self), NULL);
	return cvc_priv(self)->sorter;
}

void gtk_column_view_column_set_visible(GtkColumnViewColumn *self, gboolean visible)
{
	g_return_if_fail(GTK_IS_COLUMN_VIEW_COLUMN(self));
	GtkColumnViewColumnPrivate *priv = cvc_priv(self);
	visible = visible != FALSE;
	if (priv->visible == visible)
		return;
	priv->visible = visible;
	g_object_notify_by_pspec(G_OBJECT(self), cvc_props[PROP_CVC_VISIBLE]);
	dtk_column_view_column_changed(self, 2);
}

gboolean gtk_column_view_column_get_visible(GtkColumnViewColumn *self)
{
	g_return_val_if_fail(GTK_IS_COLUMN_VIEW_COLUMN(self), TRUE);
	return cvc_priv(self)->visible;
}

void gtk_column_view_column_set_header_menu(GtkColumnViewColumn *self, GMenuModel *menu)
{
	g_return_if_fail(GTK_IS_COLUMN_VIEW_COLUMN(self));
	GtkColumnViewColumnPrivate *priv = cvc_priv(self);
	if (priv->header_menu == menu)
		return;
	if (priv->header_menu)
		g_object_unref(priv->header_menu);
	priv->header_menu = menu ? g_object_ref(menu) : NULL;
	g_object_notify_by_pspec(G_OBJECT(self), cvc_props[PROP_CVC_HEADER_MENU]);
}

GMenuModel *gtk_column_view_column_get_header_menu(GtkColumnViewColumn *self)
{
	g_return_val_if_fail(GTK_IS_COLUMN_VIEW_COLUMN(self), NULL);
	return cvc_priv(self)->header_menu;
}

void gtk_column_view_column_set_fixed_width(GtkColumnViewColumn *self, int fixed_width)
{
	g_return_if_fail(GTK_IS_COLUMN_VIEW_COLUMN(self));
	GtkColumnViewColumnPrivate *priv = cvc_priv(self);
	if (fixed_width < -1)
		fixed_width = -1;
	if (priv->fixed_width == fixed_width)
		return;
	priv->fixed_width = fixed_width;
	g_object_notify_by_pspec(G_OBJECT(self), cvc_props[PROP_CVC_FIXED_WIDTH]);
	dtk_column_view_column_changed(self, 1);
}

int gtk_column_view_column_get_fixed_width(GtkColumnViewColumn *self)
{
	g_return_val_if_fail(GTK_IS_COLUMN_VIEW_COLUMN(self), -1);
	return cvc_priv(self)->fixed_width;
}

void gtk_column_view_column_set_resizable(GtkColumnViewColumn *self, gboolean resizable)
{
	g_return_if_fail(GTK_IS_COLUMN_VIEW_COLUMN(self));
	GtkColumnViewColumnPrivate *priv = cvc_priv(self);
	resizable = resizable != FALSE;
	if (priv->resizable == resizable)
		return;
	priv->resizable = resizable;
	g_object_notify_by_pspec(G_OBJECT(self), cvc_props[PROP_CVC_RESIZABLE]);
}

gboolean gtk_column_view_column_get_resizable(GtkColumnViewColumn *self)
{
	g_return_val_if_fail(GTK_IS_COLUMN_VIEW_COLUMN(self), FALSE);
	return cvc_priv(self)->resizable;
}

void gtk_column_view_column_set_expand(GtkColumnViewColumn *self, gboolean expand)
{
	g_return_if_fail(GTK_IS_COLUMN_VIEW_COLUMN(self));
	GtkColumnViewColumnPrivate *priv = cvc_priv(self);
	expand = expand != FALSE;
	if (priv->expand == expand)
		return;
	priv->expand = expand;
	g_object_notify_by_pspec(G_OBJECT(self), cvc_props[PROP_CVC_EXPAND]);
	dtk_column_view_column_changed(self, 1);
}

gboolean gtk_column_view_column_get_expand(GtkColumnViewColumn *self)
{
	g_return_val_if_fail(GTK_IS_COLUMN_VIEW_COLUMN(self), FALSE);
	return cvc_priv(self)->expand;
}

void gtk_column_view_column_set_id(GtkColumnViewColumn *self, const char *id)
{
	g_return_if_fail(GTK_IS_COLUMN_VIEW_COLUMN(self));
	GtkColumnViewColumnPrivate *priv = cvc_priv(self);
	if (g_strcmp0(priv->id, id) == 0)
		return;
	g_free(priv->id);
	priv->id = g_strdup(id);
	g_object_notify_by_pspec(G_OBJECT(self), cvc_props[PROP_CVC_ID]);
}

const char *gtk_column_view_column_get_id(GtkColumnViewColumn *self)
{
	g_return_val_if_fail(GTK_IS_COLUMN_VIEW_COLUMN(self), NULL);
	return cvc_priv(self)->id;
}
