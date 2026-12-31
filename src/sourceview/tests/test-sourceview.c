/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* Headless tests for the minimal DTK gtksourceview-5 compatibility module. */
#include <gtksourceview/gtksource.h>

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

#define TEST_TYPE_PROVIDER (test_provider_get_type())
typedef struct { GObject parent_instance; } TestProvider;
typedef struct { GObjectClass parent_class; } TestProviderClass;
static gboolean provider_displayed;
static GListModel *test_provider_populate_finish(GtkSourceCompletionProvider *self,
						 GAsyncResult *res, GError **error)
{
	(void)self; (void)res; (void)error;
	return NULL;
}
static void test_provider_display(GtkSourceCompletionProvider *self,
				  GtkSourceCompletionContext *context,
				  GtkSourceCompletionProposal *proposal,
				  GtkSourceCompletionCell *cell)
{
	(void)self; (void)context; (void)proposal;
	provider_displayed = TRUE;
	gtk_source_completion_cell_set_text(cell, "proposal");
}
static void test_provider_refilter(GtkSourceCompletionProvider *self,
				   GtkSourceCompletionContext *context, GListModel *model)
{
	(void)self; (void)context; (void)model;
}
static void test_provider_activate(GtkSourceCompletionProvider *self,
				   GtkSourceCompletionContext *context,
				   GtkSourceCompletionProposal *proposal)
{
	(void)self; (void)context; (void)proposal;
}
static void test_provider_iface_init(GtkSourceCompletionProviderInterface *iface)
{
	iface->populate_finish = test_provider_populate_finish;
	iface->display = test_provider_display;
	iface->refilter = test_provider_refilter;
	iface->activate = test_provider_activate;
}
G_DEFINE_TYPE_WITH_CODE(TestProvider, test_provider, G_TYPE_OBJECT,
	G_IMPLEMENT_INTERFACE(GTK_SOURCE_TYPE_COMPLETION_PROVIDER, test_provider_iface_init))
static void test_provider_class_init(TestProviderClass *klass) { (void)klass; }
static void test_provider_init(TestProvider *self) { (void)self; }

int main(void)
{
	gtk_source_init();
	GtkSourceStyleSchemeManager *manager = gtk_source_style_scheme_manager_get_default();
	CHECK(manager != NULL);
	CHECK(gtk_source_style_scheme_manager_get_default() == manager);
	GtkSourceStyleScheme *classic = gtk_source_style_scheme_manager_get_scheme(manager, "Classic");
	GtkSourceStyleScheme *dark = gtk_source_style_scheme_manager_get_scheme(manager, "Classic-dark");
	CHECK(classic != NULL && dark != NULL && classic != dark);
	CHECK(strcmp(gtk_source_style_scheme_get_id(classic), "Classic") == 0);
	CHECK(strcmp(gtk_source_style_scheme_get_name(dark), "Classic Dark") == 0);
	const char *const *ids = gtk_source_style_scheme_manager_get_scheme_ids(manager);
	gboolean has_classic = FALSE, has_dark = FALSE;
	for (guint i = 0; ids && ids[i]; i++) {
		if (strcmp(ids[i], "Classic") == 0)
			has_classic = TRUE;
		if (strcmp(ids[i], "Classic-dark") == 0)
			has_dark = TRUE;
	}
	CHECK(has_classic && has_dark);

	GtkSourceBuffer *buffer = gtk_source_buffer_new(NULL);
	CHECK(GTK_SOURCE_IS_BUFFER(buffer) && GTK_IS_TEXT_BUFFER(buffer));
	gtk_source_buffer_set_style_scheme(buffer, classic);
	CHECK(gtk_source_buffer_get_style_scheme(buffer) == classic);
	CHECK(gtk_source_buffer_get_highlight_syntax(buffer));
	gtk_source_buffer_set_highlight_syntax(buffer, FALSE);
	CHECK(!gtk_source_buffer_get_highlight_syntax(buffer));
	gtk_text_buffer_set_text(GTK_TEXT_BUFFER(buffer), "2+2", -1);

	GtkWidget *view = gtk_source_view_new_with_buffer(buffer);
	CHECK(GTK_SOURCE_IS_VIEW(view) && GTK_IS_TEXT_VIEW(view));
	CHECK(gtk_text_view_get_buffer(GTK_TEXT_VIEW(view)) == GTK_TEXT_BUFFER(buffer));
	GtkSourceCompletion *completion = gtk_source_view_get_completion(GTK_SOURCE_VIEW(view));
	CHECK(completion != NULL);
	CHECK(gtk_source_completion_get_view(completion) == GTK_SOURCE_VIEW(view));
	CHECK(gtk_source_completion_get_buffer(completion) == buffer);
	CHECK(gtk_source_completion_get_for_view(GTK_SOURCE_VIEW(view)) == completion);
	gtk_source_view_set_show_line_numbers(GTK_SOURCE_VIEW(view), TRUE);
	CHECK(gtk_source_view_get_show_line_numbers(GTK_SOURCE_VIEW(view)));
	g_object_set(completion, "select-on-show", TRUE, NULL);
	gboolean select = FALSE;
	g_object_get(completion, "select-on-show", &select, NULL);
	CHECK(select);
	CHECK(gtk_source_completion_get_page_size(completion) == 5);
	gtk_source_completion_set_page_size(completion, 8);
	CHECK(gtk_source_completion_get_page_size(completion) == 8);

	TestProvider *provider = g_object_new(TEST_TYPE_PROVIDER, NULL);
	CHECK(GTK_SOURCE_IS_COMPLETION_PROVIDER(provider));
	gtk_source_completion_add_provider(completion, GTK_SOURCE_COMPLETION_PROVIDER(provider));
	gtk_source_completion_add_provider(completion, GTK_SOURCE_COMPLETION_PROVIDER(provider));
	gtk_source_completion_block_interactive(completion);
	gtk_source_completion_unblock_interactive(completion);
	gtk_source_completion_show(completion);
	gtk_source_completion_hide(completion);
	gtk_source_completion_remove_provider(completion, GTK_SOURCE_COMPLETION_PROVIDER(provider));

	/* Completion cell is a GObject with a text property. */
	GtkSourceCompletionCell *cell = g_object_new(GTK_SOURCE_TYPE_COMPLETION_CELL, NULL);
	CHECK(gtk_source_completion_cell_get_column(cell) ==
	      GTK_SOURCE_COMPLETION_COLUMN_TYPED_TEXT);
	gtk_source_completion_cell_set_text(cell, "abc");
	CHECK(strcmp(gtk_source_completion_cell_get_text(cell), "abc") == 0);
	g_object_set(cell, "text", "xyz", NULL);
	char *text = NULL;
	g_object_get(cell, "text", &text, NULL);
	CHECK(text && strcmp(text, "xyz") == 0);
	g_free(text);
	g_object_unref(cell);
	(void)provider_displayed;
	g_object_unref(provider);
	g_object_unref(view);
	g_object_unref(buffer);
	if (failures) {
		fprintf(stderr, "%d failures\n", failures);
		return 1;
	}
	printf("sourceview OK\n");
	return 0;
}
