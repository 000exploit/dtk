/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK GtkSignalListItemFactory — list item factory emitting setup, bind,
 * unbind and teardown signals.
 */
#include "gtk-private.h"

#include <gtk/gtksignallistitemfactory.h>

struct _GtkSignalListItemFactory {
	GtkListItemFactory parent_instance;
};

enum { SIG_SETUP, SIG_BIND, SIG_UNBIND, SIG_TEARDOWN, N_SIGNALS };
static guint signal_factory_signals[N_SIGNALS];

G_DEFINE_FINAL_TYPE(GtkSignalListItemFactory, gtk_signal_list_item_factory,
		    GTK_TYPE_LIST_ITEM_FACTORY)

static void signal_factory_setup(GtkListItemFactory *factory, GObject *list_item)
{
	g_signal_emit(factory, signal_factory_signals[SIG_SETUP], 0, list_item);
}

static void signal_factory_bind(GtkListItemFactory *factory, GObject *list_item)
{
	g_signal_emit(factory, signal_factory_signals[SIG_BIND], 0, list_item);
}

static void signal_factory_unbind(GtkListItemFactory *factory, GObject *list_item)
{
	g_signal_emit(factory, signal_factory_signals[SIG_UNBIND], 0, list_item);
}

static void signal_factory_teardown(GtkListItemFactory *factory, GObject *list_item)
{
	g_signal_emit(factory, signal_factory_signals[SIG_TEARDOWN], 0, list_item);
}

static void gtk_signal_list_item_factory_class_init(GtkSignalListItemFactoryClass *klass)
{
	GtkListItemFactoryClass *factory_class = GTK_LIST_ITEM_FACTORY_CLASS(klass);
	factory_class->setup = signal_factory_setup;
	factory_class->bind = signal_factory_bind;
	factory_class->unbind = signal_factory_unbind;
	factory_class->teardown = signal_factory_teardown;

	signal_factory_signals[SIG_SETUP] =
		g_signal_new("setup", GTK_TYPE_SIGNAL_LIST_ITEM_FACTORY, G_SIGNAL_RUN_LAST, 0,
			     NULL, NULL, NULL, G_TYPE_NONE, 1, G_TYPE_OBJECT);
	signal_factory_signals[SIG_BIND] =
		g_signal_new("bind", GTK_TYPE_SIGNAL_LIST_ITEM_FACTORY, G_SIGNAL_RUN_LAST, 0,
			     NULL, NULL, NULL, G_TYPE_NONE, 1, G_TYPE_OBJECT);
	signal_factory_signals[SIG_UNBIND] =
		g_signal_new("unbind", GTK_TYPE_SIGNAL_LIST_ITEM_FACTORY, G_SIGNAL_RUN_LAST, 0,
			     NULL, NULL, NULL, G_TYPE_NONE, 1, G_TYPE_OBJECT);
	signal_factory_signals[SIG_TEARDOWN] =
		g_signal_new("teardown", GTK_TYPE_SIGNAL_LIST_ITEM_FACTORY, G_SIGNAL_RUN_LAST,
			     0, NULL, NULL, NULL, G_TYPE_NONE, 1, G_TYPE_OBJECT);
}

static void gtk_signal_list_item_factory_init(GtkSignalListItemFactory *self)
{
	(void)self;
}

GtkListItemFactory *gtk_signal_list_item_factory_new(void)
{
	return GTK_LIST_ITEM_FACTORY(g_object_new(GTK_TYPE_SIGNAL_LIST_ITEM_FACTORY, NULL));
}
