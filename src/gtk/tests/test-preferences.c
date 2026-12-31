/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* Tests for Console preferences support widgets and list filtering. */
#include <gtk/gtk.h>

#include <stdio.h>
#include <string.h>

static int failures;

#define CHECK(cond)                                                                           \
	do {                                                                                  \
		if (!(cond)) {                                                                \
			fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);       \
			failures++;                                                           \
		}                                                                             \
	} while (0)

typedef struct {
	GObject parent_instance;
	char *name;
	gboolean mono;
} TestItem;

typedef struct {
	GObjectClass parent_class;
} TestItemClass;

#define TEST_TYPE_ITEM (test_item_get_type())
G_DEFINE_TYPE(TestItem, test_item, G_TYPE_OBJECT)

enum { TI_PROP_0, TI_PROP_NAME, TI_PROP_MONO, N_TI_PROPS };
static GParamSpec *ti_props[N_TI_PROPS];

static void test_item_get_property(GObject *obj, guint id, GValue *value, GParamSpec *pspec)
{
	(void)pspec;
	TestItem *self = (TestItem *)obj;
	switch (id) {
	case TI_PROP_NAME:
		g_value_set_string(value, self->name);
		break;
	case TI_PROP_MONO:
		g_value_set_boolean(value, self->mono);
		break;
	default:
		break;
	}
}

static void test_item_set_property(GObject *obj, guint id, const GValue *value, GParamSpec *pspec)
{
	(void)pspec;
	TestItem *self = (TestItem *)obj;
	switch (id) {
	case TI_PROP_NAME:
		g_free(self->name);
		self->name = g_value_dup_string(value);
		break;
	case TI_PROP_MONO:
		self->mono = g_value_get_boolean(value);
		break;
	default:
		break;
	}
}

static void test_item_finalize(GObject *obj)
{
	TestItem *self = (TestItem *)obj;
	g_free(self->name);
	G_OBJECT_CLASS(test_item_parent_class)->finalize(obj);
}

static void test_item_class_init(TestItemClass *klass)
{
	GObjectClass *oc = G_OBJECT_CLASS(klass);
	oc->get_property = test_item_get_property;
	oc->set_property = test_item_set_property;
	oc->finalize = test_item_finalize;
	ti_props[TI_PROP_NAME] = g_param_spec_string("name", "Name", "Name", "", G_PARAM_READWRITE);
	ti_props[TI_PROP_MONO] = g_param_spec_boolean("mono", "Mono", "Monospace", FALSE,
						      G_PARAM_READWRITE);
	g_object_class_install_properties(oc, N_TI_PROPS, ti_props);
}

static void test_item_init(TestItem *self)
{
	self->name = g_strdup("");
}

static TestItem *test_item_new(const char *name, gboolean mono)
{
	return g_object_new(TEST_TYPE_ITEM, "name", name, "mono", mono, NULL);
}

static void destroy_widget(GtkWidget *widget)
{
	if (!widget)
		return;
	if (g_object_is_floating(widget))
		g_object_ref_sink(widget);
	g_object_unref(widget);
}

static void pump_until_idle(void)
{
	for (int i = 0; i < 200; i++) {
		while (g_main_context_iteration(NULL, FALSE))
			;
		g_usleep(1000);
	}
}

static void count_notify_cb(GObject *object, GParamSpec *pspec, gpointer data)
{
	(void)object;
	(void)pspec;
	(*(int *)data)++;
}

static void test_entry_buffer_and_attributes(void)
{
	GtkWidget *entry = gtk_entry_new();
	GtkEntryBuffer *buffer = gtk_entry_get_buffer(GTK_ENTRY(entry));
	CHECK(buffer != NULL && GTK_IS_ENTRY_BUFFER(buffer));
	gtk_entry_buffer_set_text(buffer, "from buffer", -1);
	CHECK(g_strcmp0(gtk_entry_get_text(GTK_ENTRY(entry)), "from buffer") == 0);
	CHECK(g_strcmp0(gtk_entry_buffer_get_text(buffer), "from buffer") == 0);
	gtk_entry_set_text(GTK_ENTRY(entry), "from entry");
	CHECK(g_strcmp0(gtk_entry_buffer_get_text(buffer), "from entry") == 0);
	CHECK(gtk_entry_buffer_get_length(buffer) == 10);
	CHECK(gtk_entry_get_attributes(GTK_ENTRY(entry)) == NULL);
	gtk_entry_set_attributes(GTK_ENTRY(entry), NULL);
	GtkEntryBuffer *other = gtk_entry_buffer_new("other", 3);
	gtk_entry_set_buffer(GTK_ENTRY(entry), other);
	CHECK(g_strcmp0(gtk_entry_get_text(GTK_ENTRY(entry)), "oth") == 0);
	CHECK(gtk_entry_get_buffer(GTK_ENTRY(entry)) == other);
	g_object_unref(other);
	destroy_widget(entry);

	GtkWidget *label = gtk_label_new("label");
	CHECK(gtk_label_get_attributes(GTK_LABEL(label)) == NULL);
	gtk_label_set_attributes(GTK_LABEL(label), NULL);
	destroy_widget(label);

	GtkWidget *ins = gtk_inscription_new("_Mnemonic");
	CHECK(!gtk_inscription_get_use_underline(GTK_INSCRIPTION(ins)));
	gtk_inscription_set_use_underline(GTK_INSCRIPTION(ins), TRUE);
	CHECK(gtk_inscription_get_use_underline(GTK_INSCRIPTION(ins)));
	destroy_widget(ins);

	GtkWidget *search = gtk_search_entry_new();
	int count = 0;
	gulong id = g_signal_connect(search, "notify::text",
				     G_CALLBACK(count_notify_cb), &count);
	gtk_editable_set_text(GTK_EDITABLE(search), "DejaVu");
	CHECK(count >= 1);
	char *text = NULL;
	g_object_get(search, "text", &text, NULL);
	CHECK(g_strcmp0(text, "DejaVu") == 0);
	g_free(text);
	g_signal_handler_disconnect(search, id);
	destroy_widget(search);
}

static void test_filters_incremental(void)
{
	GListStore *store = g_list_store_new(TEST_TYPE_ITEM);
	TestItem *a = test_item_new("DejaVu Sans Mono", TRUE);
	TestItem *b = test_item_new("DejaVu Sans", FALSE);
	TestItem *c = test_item_new("Courier New", TRUE);
	TestItem *d = test_item_new("Noto Sans", FALSE);
	g_list_store_append(store, a);
	g_list_store_append(store, b);
	g_list_store_append(store, c);
	g_list_store_append(store, d);

	GtkExpression *name_expr = gtk_property_expression_new(TEST_TYPE_ITEM, NULL, "name");
	GtkStringFilter *sf = gtk_string_filter_new(name_expr);
	GtkExpression *mono_expr = gtk_property_expression_new(TEST_TYPE_ITEM, NULL, "mono");
	GtkBoolFilter *bf = gtk_bool_filter_new(mono_expr);
	GtkEveryFilter *every = gtk_every_filter_new();
	gtk_multi_filter_append(GTK_MULTI_FILTER(every), GTK_FILTER(g_object_ref(sf)));
	gtk_multi_filter_append(GTK_MULTI_FILTER(every), GTK_FILTER(g_object_ref(bf)));
	GtkAnyFilter *any = gtk_any_filter_new();
	gtk_multi_filter_append(GTK_MULTI_FILTER(any), GTK_FILTER(g_object_ref(sf)));

	CHECK(gtk_filter_match(GTK_FILTER(bf), a) == TRUE);
	CHECK(gtk_filter_match(GTK_FILTER(bf), b) == FALSE);
	CHECK(gtk_filter_get_strictness(GTK_FILTER(every)) == GTK_FILTER_MATCH_SOME);
	CHECK(gtk_filter_match(GTK_FILTER(any), b) == TRUE);
	gtk_filter_changed(GTK_FILTER(sf), GTK_FILTER_CHANGE_DIFFERENT);

	GtkFilterListModel *flm = gtk_filter_list_model_new(G_LIST_MODEL(g_object_ref(store)),
							    GTK_FILTER(g_object_ref(every)));
	gtk_filter_list_model_set_incremental(flm, TRUE);
	CHECK(gtk_filter_list_model_get_incremental(flm));
	int pending_notifies = 0;
	gulong pid = g_signal_connect(flm, "notify::pending",
				      G_CALLBACK(count_notify_cb), &pending_notifies);
	guint saw_nonzero = 0;
	for (int i = 0; i < 2000 && (gtk_filter_list_model_get_pending(flm) > 0 || i < 2); i++) {
		if (gtk_filter_list_model_get_pending(flm) > 0)
			saw_nonzero++;
		while (g_main_context_iteration(NULL, FALSE))
			;
		g_usleep(1000);
	}
	CHECK(saw_nonzero > 0);
	CHECK(gtk_filter_list_model_get_pending(flm) == 0);
	CHECK(pending_notifies > 0);
	CHECK(g_list_model_get_n_items(G_LIST_MODEL(flm)) == 2);
	GtkStringObject *dummy = NULL;
	(void)dummy;
	TestItem *first = g_list_model_get_item(G_LIST_MODEL(flm), 0);
	TestItem *second = g_list_model_get_item(G_LIST_MODEL(flm), 1);
	CHECK(g_strcmp0(first->name, "DejaVu Sans Mono") == 0);
	CHECK(g_strcmp0(second->name, "Courier New") == 0);
	g_object_unref(first);
	g_object_unref(second);

	gtk_string_filter_set_search(sf, "dejavu");
	for (int i = 0; i < 500 && gtk_filter_list_model_get_pending(flm) > 0; i++) {
		while (g_main_context_iteration(NULL, FALSE))
			;
		g_usleep(1000);
	}
	CHECK(gtk_filter_list_model_get_pending(flm) == 0);
	CHECK(g_list_model_get_n_items(G_LIST_MODEL(flm)) == 1);
	first = g_list_model_get_item(G_LIST_MODEL(flm), 0);
	CHECK(first && g_strcmp0(first->name, "DejaVu Sans Mono") == 0);
	g_object_unref(first);

	/* Filter-list models are also used after a search is cleared. */
	gtk_string_filter_set_search(sf, "");
	for (int i = 0; i < 500 && gtk_filter_list_model_get_pending(flm) > 0; i++) {
		while (g_main_context_iteration(NULL, FALSE))
			;
		g_usleep(1000);
	}
	CHECK(g_list_model_get_n_items(G_LIST_MODEL(flm)) == 2);

	g_signal_handler_disconnect(flm, pid);
	gtk_multi_filter_remove(GTK_MULTI_FILTER(every), 1);
	CHECK(g_list_model_get_n_items(G_LIST_MODEL(every)) == 1);
	CHECK(g_list_model_get_item_type(G_LIST_MODEL(every)) == GTK_TYPE_FILTER);

	g_object_unref(flm);
	g_object_unref(any);
	g_object_unref(every);
	g_object_unref(sf);
	g_object_unref(bf);
	g_object_unref(store);
	g_object_unref(a);
	g_object_unref(b);
	g_object_unref(c);
	g_object_unref(d);
}

static GtkWidget *find_widget_type(GtkWidget *widget, GType type)
{
	if (G_TYPE_CHECK_INSTANCE_TYPE(widget, type))
		return widget;
	for (GtkWidget *c = gtk_widget_get_first_child(widget); c;
	     c = gtk_widget_get_next_sibling(c)) {
		GtkWidget *r = find_widget_type(c, type);
		if (r)
			return r;
	}
	return NULL;
}

static void test_builder_list_item_factory(void)
{
	const char *template =
		"<interface>"
		"<template class=\"GtkListItem\">"
		"<property name=\"child\">"
		"<object class=\"GtkLabel\">"
		"<property name=\"xalign\">0.0</property>"
		"<binding name=\"label\">"
		"<lookup name=\"string\" type=\"GtkStringObject\">"
		"<lookup name=\"item\">GtkListItem</lookup>"
		"</lookup>"
		"</binding>"
		"</object>"
		"</property>"
		"</template>"
		"</interface>";
	char *ui = g_strdup_printf(
		"<interface><object class=\"GtkBuilderListItemFactory\" id=\"factory\">"
		"<property name=\"bytes\"><![CDATA[%s]]></property>"
		"</object></interface>",
		template);
	GError *error = NULL;
	GtkBuilder *builder = gtk_builder_new();
	CHECK(gtk_builder_add_from_string(builder, ui, -1, &error));
	CHECK(error == NULL);
	GtkListItemFactory *factory = GTK_LIST_ITEM_FACTORY(gtk_builder_get_object(builder, "factory"));
	CHECK(factory != NULL && GTK_IS_BUILDER_LIST_ITEM_FACTORY(factory));
	GBytes *bytes = gtk_builder_list_item_factory_get_bytes(
		GTK_BUILDER_LIST_ITEM_FACTORY(factory));
	CHECK(bytes != NULL && g_bytes_get_size(bytes) > 100);

	const char *strings[] = { "alpha", "beta", "gamma", NULL };
	GtkStringList *list = gtk_string_list_new(strings);
	GtkSingleSelection *sel = gtk_single_selection_new(G_LIST_MODEL(g_object_ref(list)));
	GtkWidget *listview = gtk_list_view_new(GTK_SELECTION_MODEL(g_object_ref(sel)),
						g_object_ref(factory));
	GtkWidget *window = gtk_window_new();
	gtk_window_set_default_size(GTK_WINDOW(window), 300, 200);
	gtk_window_set_child(GTK_WINDOW(window), listview);
	gtk_window_present(GTK_WINDOW(window));
	pump_until_idle();
	GtkWidget *label = find_widget_type(listview, GTK_TYPE_LABEL);
	CHECK(label != NULL);
	if (label) {
		const char *text = gtk_label_get_text(GTK_LABEL(label));
		CHECK(text && (*text == 'a' || *text == 'b' || *text == 'g'));
	}
	gtk_window_destroy(GTK_WINDOW(window));
	g_object_unref(sel);
	g_object_unref(list);
	g_object_unref(builder);
	g_free(ui);
}

int main(void)
{
	if (!gtk_init_check())
		return 77;
	test_entry_buffer_and_attributes();
	test_filters_incremental();
	test_builder_list_item_factory();
	if (failures) {
		fprintf(stderr, "%d failure(s)\n", failures);
		return 1;
	}
	printf("preferences: all checks passed\n");
	return 0;
}
