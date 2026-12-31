/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* Headless tests for GTK/Adwaita APIs added for real-app compatibility. */
#include <gtk/gtk.h>
#include <adwaita.h>
#include <gdk/gdkheadless.h>
#include <graphene-gobject.h>
#include <cairo-gobject.h>

#include <math.h>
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

/* TextBuffer subclass with insert/delete vfuncs + template API smoke. */
#define TEST_TYPE_BUFFER (test_buffer_get_type())
typedef struct {
	GtkTextBuffer parent_instance;
} TestBuffer;
typedef struct {
	GtkTextBufferClass parent_class;
} TestBufferClass;
static int inserted_calls;
static int deleted_calls;
static void test_buffer_class_init(TestBufferClass *klass);
static void test_buffer_init(TestBuffer *self);
static void test_buffer_real_insert(GtkTextBuffer *buffer, GtkTextIter *location, char *text,
				    int len);
static void test_buffer_real_delete(GtkTextBuffer *buffer, GtkTextIter *start, GtkTextIter *end);
G_DEFINE_TYPE(TestBuffer, test_buffer, GTK_TYPE_TEXT_BUFFER)
static void test_buffer_real_insert(GtkTextBuffer *buffer, GtkTextIter *location, char *text,
				    int len)
{
	inserted_calls++;
	GTK_TEXT_BUFFER_CLASS(test_buffer_parent_class)->insert_text(buffer, location, text, len);
}
static void test_buffer_real_delete(GtkTextBuffer *buffer, GtkTextIter *start, GtkTextIter *end)
{
	deleted_calls++;
	GTK_TEXT_BUFFER_CLASS(test_buffer_parent_class)->delete_range(buffer, start, end);
}
static void test_buffer_class_init(TestBufferClass *klass)
{
	GTK_TEXT_BUFFER_CLASS(klass)->insert_text = test_buffer_real_insert;
	GTK_TEXT_BUFFER_CLASS(klass)->delete_range = test_buffer_real_delete;
}
static void test_buffer_init(TestBuffer *self)
{
	(void)self;
}

static void destroy_widget(GtkWidget *widget)
{
	if (!widget)
		return;
	if (gtk_widget_get_parent(widget))
		gtk_widget_unparent(widget);
	if (g_object_is_floating(widget)) {
		g_object_ref_sink(widget);
		g_object_unref(widget);
	} else {
		g_object_unref(widget);
	}
}

static void test_text_buffer_tags_and_vfunc(void)
{
	TestBuffer *buf = g_object_new(TEST_TYPE_BUFFER, NULL);
	GtkTextBuffer *tb = GTK_TEXT_BUFFER(buf);
	GtkTextIter start, end, match_s, match_e;
	gtk_text_buffer_get_bounds(tb, &start, &end);
	gtk_text_buffer_insert(tb, &start, "hello 42 world", -1);
	CHECK(inserted_calls == 1);
	char *text_all = gtk_text_buffer_get_text(tb, &start, &end, FALSE);
	CHECK(strcmp(text_all, "hello 42 world") == 0);
	g_free(text_all);
	CHECK(gtk_text_buffer_get_char_count(tb) == 14);
	int cursor = -1;
	g_object_get(tb, "cursor-position", &cursor, NULL);
	CHECK(cursor == 14);
	GtkTextIter i;
	gtk_text_buffer_get_start_iter(tb, &i);
	CHECK(gtk_text_iter_forward_search(&i, "42", GTK_TEXT_SEARCH_TEXT_ONLY, &match_s, &match_e,
					   NULL));
	CHECK(gtk_text_iter_get_offset(&match_s) == 6);
	CHECK(gtk_text_iter_get_offset(&match_e) == 8);
	CHECK(!gtk_text_iter_forward_search(&match_s, "missing", GTK_TEXT_SEARCH_TEXT_ONLY,
					    NULL, NULL, NULL));
	GtkTextTag *tag = gtk_text_buffer_create_tag(tb, "bold", "weight", 700, NULL);
	CHECK(tag != NULL);
	CHECK(strcmp(gtk_text_tag_get_name(tag), "bold") == 0);
	CHECK(gtk_text_tag_table_lookup(gtk_text_buffer_get_tag_table(tb), "bold") == tag);
	CHECK(gtk_text_tag_table_get_size(gtk_text_buffer_get_tag_table(tb)) == 1);
	gtk_text_buffer_begin_user_action(tb);
	gtk_text_buffer_get_end_iter(tb, &end);
	gtk_text_buffer_insert_with_tags(tb, &end, "!", -1, tag, NULL);
	gtk_text_buffer_end_user_action(tb);
	CHECK(gtk_text_buffer_get_char_count(tb) == 15);
	gtk_text_buffer_get_start_iter(tb, &start);
	gtk_text_buffer_apply_tag(tb, tag, &start, &end);
	gtk_text_buffer_remove_tag(tb, tag, &start, &end);
	gtk_text_buffer_get_bounds(tb, &start, &end);
	gtk_text_buffer_delete(tb, &start, &match_s);
	CHECK(deleted_calls == 1);
	CHECK(gtk_text_buffer_get_char_count(tb) < 15);
	g_object_unref(buf);
}

static void test_text_view_and_scrollable(void)
{
	GtkWidget *tv = gtk_text_view_new();
	CHECK(GTK_IS_SCROLLABLE(tv));
	GtkAdjustment *hadj = gtk_scrollable_get_hadjustment(GTK_SCROLLABLE(tv));
	GtkAdjustment *vadj = gtk_scrollable_get_vadjustment(GTK_SCROLLABLE(tv));
	CHECK(hadj != NULL && vadj != NULL);
	gtk_text_view_set_extra_menu(GTK_TEXT_VIEW(tv), NULL);
	CHECK(gtk_text_view_get_extra_menu(GTK_TEXT_VIEW(tv)) == NULL);
	GtkAdjustment *new_h = gtk_adjustment_new(1, 0, 10, 1, 1, 1);
	gtk_scrollable_set_hadjustment(GTK_SCROLLABLE(tv), new_h);
	CHECK(gtk_scrollable_get_hadjustment(GTK_SCROLLABLE(tv)) == new_h);
	g_object_unref(new_h);
	GtkAdjustment *new_h2 = gtk_adjustment_new(2, 0, 10, 1, 1, 1);
	g_object_set(tv, "hadjustment", new_h2, NULL);
	CHECK(gtk_scrollable_get_hadjustment(GTK_SCROLLABLE(tv)) == new_h2);
	g_object_unref(new_h2);
	destroy_widget(tv);
}

static guint row_clicks;
static void row_click_cb(void) { row_clicks++; }

static void test_filters_and_expressions(void)
{
	GListStore *store = g_list_store_new(GTK_TYPE_STRING_OBJECT);
	GtkStringObject *s1 = gtk_string_object_new("Alpha");
	GtkStringObject *s2 = gtk_string_object_new("Beta");
	GtkStringObject *s3 = gtk_string_object_new("Alpine");
	g_list_store_append(store, s1);
	g_list_store_append(store, s2);
	g_list_store_append(store, s3);
	g_object_unref(s1);
	g_object_unref(s2);
	g_object_unref(s3);
	GtkExpression *expr = gtk_property_expression_new(GTK_TYPE_STRING_OBJECT, NULL, "string");
	CHECK(expr != NULL);
	CHECK(gtk_property_expression_get_type() == gtk_expression_get_type());
	GtkStringFilter *filter = gtk_string_filter_new(expr);
	gtk_string_filter_set_match_mode(filter, GTK_STRING_FILTER_MATCH_MODE_PREFIX);
	gtk_string_filter_set_ignore_case(filter, TRUE);
	gtk_string_filter_set_search(filter, "al");
	CHECK(gtk_filter_get_strictness(GTK_FILTER(filter)) == GTK_FILTER_MATCH_SOME);
	GtkFilterListModel *flm = gtk_filter_list_model_new(G_LIST_MODEL(g_object_ref(store)),
							    GTK_FILTER(g_object_ref(filter)));
	CHECK(g_list_model_get_n_items(G_LIST_MODEL(flm)) == 2);
	GObject *item = g_list_model_get_item(G_LIST_MODEL(flm), 0);
	CHECK(item && GTK_IS_STRING_OBJECT(item));
	CHECK(strcmp(gtk_string_object_get_string(GTK_STRING_OBJECT(item)), "Alpha") == 0);
	g_object_unref(item);
	gtk_string_filter_set_search(filter, "bet");
	CHECK(g_list_model_get_n_items(G_LIST_MODEL(flm)) == 1);
	gtk_string_filter_set_search(filter, "");
	CHECK(g_list_model_get_n_items(G_LIST_MODEL(flm)) == 3);
	CHECK(gtk_filter_list_model_get_filter(flm) == GTK_FILTER(filter));
	CHECK(g_list_model_get_item_type(G_LIST_MODEL(flm)) == GTK_TYPE_STRING_OBJECT);
	g_object_unref(flm);

	/* CClosureExpression: callback receives the item, returns owned string. */
	row_clicks = 0;
	GtkExpression **params = g_new0(GtkExpression *, 1);
	GtkCClosureExpression *cexpr =
		(GtkCClosureExpression *)gtk_cclosure_expression_new(G_TYPE_STRING, NULL, 0, params,
								   NULL, NULL, NULL);
	CHECK(cexpr != NULL);
	CHECK(gtk_cclosure_expression_get_type() == gtk_expression_get_type());
	gtk_expression_unref((GtkExpression *)cexpr);
	g_object_unref(filter);
	g_object_unref(store);
	(void)row_clicks;
	(void)row_click_cb;
}

static void test_accessible_and_listbox_misc(void)
{
	GtkWidget *button = gtk_button_new();
	CHECK(GTK_IS_ACCESSIBLE(button));
	gtk_accessible_announce(GTK_ACCESSIBLE(button), "hello", GTK_ACCESSIBLE_ANNOUNCEMENT_PRIORITY_MEDIUM);
	GtkWidget *box = gtk_list_box_new();
	GtkAdjustment *adj = gtk_list_box_get_adjustment(GTK_LIST_BOX(box));
	CHECK(adj != NULL);
	GtkAdjustment *adj2 = gtk_list_box_get_adjustment(GTK_LIST_BOX(box));
	CHECK(adj == adj2);
	GtkWidget *sw = gtk_scrolled_window_new();
	gtk_scrolled_window_set_max_content_height(GTK_SCROLLED_WINDOW(sw), 320);
	gtk_scrolled_window_set_propagate_natural_height(GTK_SCROLLED_WINDOW(sw), TRUE);
	CHECK(gtk_scrolled_window_get_max_content_height(GTK_SCROLLED_WINDOW(sw)) == 320);
	CHECK(gtk_scrolled_window_get_propagate_natural_height(GTK_SCROLLED_WINDOW(sw)));
	GtkWidget *label = gtk_label_new("x");
	CHECK(!gtk_label_get_use_markup(GTK_LABEL(label)));
	gtk_label_set_use_markup(GTK_LABEL(label), TRUE);
	CHECK(gtk_label_get_use_markup(GTK_LABEL(label)));
	GtkWidget *grid = gtk_grid_new();
	GtkWidget *child = gtk_button_new();
	gtk_grid_attach(GTK_GRID(grid), child, 1, 2, 1, 1);
	GtkLayoutManager *lm = gtk_widget_get_layout_manager(grid);
	CHECK(lm != NULL);
	GtkLayoutChild *lc = gtk_layout_manager_get_layout_child(lm, child);
	CHECK(GTK_IS_GRID_LAYOUT_CHILD(lc));
	GtkGridLayoutChild *glc = GTK_GRID_LAYOUT_CHILD(lc);
	CHECK(gtk_grid_layout_child_get_column(glc) == 1);
	CHECK(gtk_grid_layout_child_get_row(glc) == 2);
	gtk_grid_layout_child_set_column(glc, 3);
	gtk_grid_layout_child_set_row(glc, 4);
	CHECK(gtk_grid_layout_child_get_column(glc) == 3);
	CHECK(gtk_grid_layout_child_get_row(glc) == 4);
	GtkUriLauncher *launcher = gtk_uri_launcher_new("https://example.invalid");
	gtk_uri_launcher_set_uri(launcher, "help:test");
	CHECK(strcmp(gtk_uri_launcher_get_uri(launcher), "help:test") == 0);
	CHECK(!gtk_uri_launcher_can_launch(launcher, NULL));
	CHECK(!gtk_show_uri(NULL, "help:test", 0));
	gtk_window_set_default_icon_name("test-icon");
	int w = -1, h = -1;
	gtk_widget_set_size_request(button, 77, 33);
	gtk_widget_get_size_request(button, &w, &h);
	CHECK(w == 77 && h == 33);
	gtk_widget_set_vexpand_set(button, TRUE);
	CHECK(gtk_widget_get_vexpand_set(button));
	CHECK(!gtk_widget_get_vexpand(button));
	gtk_widget_set_vexpand(button, TRUE);
	CHECK(gtk_widget_get_vexpand(button));
	CHECK(gtk_widget_get_vexpand_set(button));
	CHECK(!gtk_widget_keynav_failed(button, GTK_DIR_DOWN));
	g_object_unref(launcher);
	gtk_grid_remove(GTK_GRID(grid), child);
	destroy_widget(grid);
	GtkWidget *entry = gtk_entry_new();
	gtk_editable_set_enable_undo(GTK_EDITABLE(entry), FALSE);
	destroy_widget(entry);
	destroy_widget(label);
	destroy_widget(sw);
	destroy_widget(box);
	destroy_widget(button);
}

static char *async_result;
static gboolean async_done;
static void clipboard_read_cb(GObject *source, GAsyncResult *res, gpointer data)
{
	(void)data;
	GError *error = NULL;
	async_result = gdk_clipboard_read_text_finish(GDK_CLIPBOARD(source), res, &error);
	CHECK(error == NULL);
	async_done = TRUE;
}

static void test_clipboard_async(void)
{
	GdkDisplay *display = gdk_display_get_default();
	CHECK(display != NULL);
	GdkClipboard *clipboard = gdk_display_get_clipboard(display);
	CHECK(clipboard != NULL);
	gdk_clipboard_set_text(clipboard, "async text");
	GdkContentFormats *formats = gdk_clipboard_get_formats(clipboard);
	CHECK(gdk_content_formats_contain_gtype(formats, G_TYPE_STRING));
	CHECK(!gdk_content_formats_contain_gtype(formats, G_TYPE_INT));
	guint n = 0;
	const GType *types = gdk_content_formats_get_gtypes(formats, &n);
	CHECK(types != NULL && n == 1 && types[0] == G_TYPE_STRING);
	async_result = NULL;
	async_done = FALSE;
	gdk_clipboard_read_text_async(clipboard, NULL, clipboard_read_cb, NULL);
	for (int i = 0; i < 100 && !async_done; i++)
		g_main_context_iteration(NULL, FALSE);
	CHECK(async_done);
	CHECK(async_result && strcmp(async_result, "async text") == 0);
	g_free(async_result);
	async_result = NULL;
	/* Empty clipboard reports no string format. */
	gdk_clipboard_set_text(clipboard, "");
	formats = gdk_clipboard_get_formats(clipboard);
	CHECK(!gdk_content_formats_contain_gtype(formats, G_TYPE_STRING));
}

static void test_enum_list_model(void)
{
	AdwEnumListModel *model =
		adw_enum_list_model_new(gtk_string_filter_match_mode_get_type());
	CHECK(model != NULL);
	CHECK(g_list_model_get_n_items(G_LIST_MODEL(model)) == 3);
	GObject *item = g_list_model_get_item(G_LIST_MODEL(model), 1);
	CHECK(ADW_IS_ENUM_LIST_ITEM(item));
	CHECK(adw_enum_list_item_get_value(ADW_ENUM_LIST_ITEM(item)) ==
	      GTK_STRING_FILTER_MATCH_MODE_SUBSTRING);
	CHECK(strcmp(adw_enum_list_item_get_nick(ADW_ENUM_LIST_ITEM(item)), "substring") == 0);
	g_object_unref(item);
	CHECK(adw_enum_list_model_find_position(model,
						GTK_STRING_FILTER_MATCH_MODE_SUBSTRING) == 1);
	CHECK(adw_enum_list_model_find_position(model, 9999) == G_MAXUINT);
	g_object_unref(model);
}


static void test_listbox_wraps_non_rows(void)
{
	GtkWidget *box = gtk_list_box_new();
	GtkWidget *a = gtk_label_new("a");
	GtkWidget *b = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
	GtkWidget *c = gtk_label_new("c");
	gtk_list_box_append(GTK_LIST_BOX(box), a);
	gtk_list_box_insert(GTK_LIST_BOX(box), b, 1);
	gtk_list_box_prepend(GTK_LIST_BOX(box), c);
	GtkListBoxRow *r0 = gtk_list_box_get_row_at_index(GTK_LIST_BOX(box), 0);
	GtkListBoxRow *r1 = gtk_list_box_get_row_at_index(GTK_LIST_BOX(box), 1);
	GtkListBoxRow *r2 = gtk_list_box_get_row_at_index(GTK_LIST_BOX(box), 2);
	CHECK(r0 != NULL && r1 != NULL && r2 != NULL);
	CHECK(GTK_IS_LIST_BOX_ROW(r0) && GTK_IS_LIST_BOX_ROW(r1) && GTK_IS_LIST_BOX_ROW(r2));
	CHECK(gtk_list_box_row_get_child(r0) == c);
	CHECK(gtk_list_box_row_get_child(r1) == a);
	CHECK(gtk_list_box_row_get_child(r2) == b);
	/* Non-row children are wrapped, never rejected; remove by wrapped row. */
	gtk_list_box_remove(GTK_LIST_BOX(box), GTK_WIDGET(r1));
	CHECK(gtk_list_box_get_row_at_index(GTK_LIST_BOX(box), 0) == r0);
	CHECK(gtk_list_box_get_row_at_index(GTK_LIST_BOX(box), 1) == r2);
	CHECK(gtk_list_box_get_row_at_index(GTK_LIST_BOX(box), 2) == NULL);
	CHECK(gtk_list_box_row_get_child(r2) == b);
	destroy_widget(box);
}

static void test_label_markup_and_ignorables(void)
{
	GtkWidget *label = gtk_label_new(NULL);
	gtk_label_set_markup(GTK_LABEL(label), "<i>x</i>² <b>y</b><sup>2</sup> &amp; 1");
	CHECK(gtk_label_get_use_markup(GTK_LABEL(label)));
	CHECK(strcmp(gtk_label_get_text(GTK_LABEL(label)), "x² y2 & 1") == 0);
	CHECK(strcmp(gtk_label_get_label(GTK_LABEL(label)),
		     "<i>x</i>² <b>y</b><sup>2</sup> &amp; 1") == 0);
	int min_w = 0, nat_w = 0, min_h = 0, nat_h = 0;
	gtk_widget_measure(label, GTK_ORIENTATION_HORIZONTAL, -1, &min_w, &nat_w, NULL, NULL);
	gtk_widget_measure(label, GTK_ORIENTATION_VERTICAL, -1, &min_h, &nat_h, NULL, NULL);
	CHECK(nat_w > 0 && nat_h > 0);
	gtk_label_set_text(GTK_LABEL(label), "plain");
	CHECK(!gtk_label_get_use_markup(GTK_LABEL(label)));
	CHECK(strcmp(gtk_label_get_text(GTK_LABEL(label)), "plain") == 0);
	/* U+200E LRM is zero-width; U+2007 figure space is a real glyph. */
	GtkWidget *plain = gtk_label_new("( )");
	GtkWidget *lrm = gtk_label_new("\u200E( )");
	gtk_widget_measure(plain, GTK_ORIENTATION_HORIZONTAL, -1, &min_w, &nat_w, NULL, NULL);
	int lw = 0, lh = 0;
	gtk_widget_measure(lrm, GTK_ORIENTATION_HORIZONTAL, -1, &lw, &lh, NULL, NULL);
	CHECK(lw == nat_w);
	GtkWidget *fig = gtk_label_new("\u2007");
	gtk_widget_measure(fig, GTK_ORIENTATION_HORIZONTAL, -1, &min_w, &nat_w, NULL, NULL);
	CHECK(nat_w > 0);
	destroy_widget(label);
	destroy_widget(plain);
	destroy_widget(lrm);
	destroy_widget(fig);
}

static void test_button_child_and_action_helper(void)
{
	GtkWidget *button = gtk_button_new();
	GtkWidget *child = gtk_label_new("custom");
	g_object_set(button, "child", child, NULL);
	CHECK(gtk_button_get_child(GTK_BUTTON(button)) == child);
	CHECK(gtk_widget_get_parent(child) == button);
	CHECK(!gtk_button_get_can_shrink(GTK_BUTTON(button)));
	gtk_button_set_can_shrink(GTK_BUTTON(button), TRUE);
	CHECK(gtk_button_get_can_shrink(GTK_BUTTON(button)));
	destroy_widget(button);

	GtkApplication *app = gtk_application_new("org.dtk.test.appcompat.act",
						  G_APPLICATION_NON_UNIQUE);
	GError *error = NULL;
	CHECK(g_application_register(G_APPLICATION(app), NULL, &error));
	g_clear_error(&error);
	GtkWidget *window = gtk_application_window_new(app);
	GSimpleAction *action = g_simple_action_new("act", NULL);
	g_action_map_add_action(G_ACTION_MAP(window), G_ACTION(action));
	GtkWidget *actbox = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
	GtkWidget *actbtn = gtk_button_new_with_label("Action");
	gtk_box_append(GTK_BOX(actbox), actbtn);
	gtk_window_set_child(GTK_WINDOW(window), actbox);
	gtk_actionable_set_action_name(GTK_ACTIONABLE(actbtn), "win.act");
	CHECK(gtk_widget_get_sensitive(actbtn));
	gtk_actionable_set_action_name(GTK_ACTIONABLE(actbtn), NULL);
	CHECK(!gtk_widget_get_sensitive(actbtn));
	gtk_actionable_set_action_name(GTK_ACTIONABLE(actbtn), "win.act");
	CHECK(gtk_widget_get_sensitive(actbtn));
	g_object_unref(action);
	g_object_ref_sink(window);
	g_object_unref(window);
	g_object_unref(app);
}

static void test_visibility_binding(void)
{
	GtkWidget *src = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
	GtkWidget *dst = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
	GBinding *binding = g_object_bind_property(src, "visible", dst, "visible",
						   G_BINDING_SYNC_CREATE |
							   G_BINDING_INVERT_BOOLEAN);
	CHECK(dst != NULL && binding != NULL);
	CHECK(gtk_widget_get_visible(src));
	CHECK(!gtk_widget_get_visible(dst));
	gtk_widget_set_visible(src, FALSE);
	CHECK(gtk_widget_get_visible(dst));
	gtk_widget_set_visible(src, TRUE);
	CHECK(!gtk_widget_get_visible(dst));
	g_binding_unbind(binding);
	destroy_widget(src);
	destroy_widget(dst);
}


/* ---- Additional Clocks-compatibility API coverage ---- */

typedef struct {
	GtkBox parent_instance;
} BindingTestWidget;
typedef struct {
	GtkBoxClass parent_class;
} BindingTestWidgetClass;
static int binding_test_hits;
static char *binding_test_param;

static void binding_test_activate(GtkWidget *widget, const char *action_name,
				  GVariant *parameter)
{
	(void)widget;
	(void)action_name;
	binding_test_hits++;
	g_free(binding_test_param);
	binding_test_param = parameter ? g_variant_dup_string(parameter, NULL) : NULL;
}
static void binding_test_widget_class_init(BindingTestWidgetClass *klass)
{
	gtk_widget_class_install_action(GTK_WIDGET_CLASS(klass), "ping", "s",
					binding_test_activate);
	gtk_widget_class_add_binding_action(GTK_WIDGET_CLASS(klass), GDK_KEY_p,
					    GDK_CONTROL_MASK, "ping", "s", "bound");
}
static void binding_test_widget_init(BindingTestWidget *self)
{
	(void)self;
}
G_DEFINE_TYPE(BindingTestWidget, binding_test_widget, GTK_TYPE_BOX)

static void test_clocks_compat_apis(void)
{
	/* Accessible role enum type + widget properties. */
	GEnumClass *role_class = g_type_class_ref(GTK_TYPE_ACCESSIBLE_ROLE);
	CHECK(role_class != NULL);
	if (role_class) {
		CHECK(g_enum_get_value_by_nick(role_class, "presentation") != NULL);
		CHECK(g_enum_get_value_by_nick(role_class, "combo-box") != NULL);
		g_type_class_unref(role_class);
	}
	GtkWidget *label = gtk_label_new("_Open");
	gtk_label_set_use_underline(GTK_LABEL(label), TRUE);
	CHECK(gtk_label_get_use_underline(GTK_LABEL(label)));
	CHECK(strcmp(gtk_label_get_text(GTK_LABEL(label)), "Open") == 0);
	int min_w = 0, nat_w = 0, plain_w = 0, plain_h = 0;
	gtk_widget_measure(label, GTK_ORIENTATION_HORIZONTAL, -1, &min_w, &nat_w, NULL, NULL);
	GtkWidget *plain = gtk_label_new("Open");
	gtk_widget_measure(plain, GTK_ORIENTATION_HORIZONTAL, -1, &plain_w, &plain_h, NULL,
			   NULL);
	CHECK(nat_w == plain_w);
	destroy_widget(plain);
	gtk_label_set_use_underline(GTK_LABEL(label), FALSE);
	CHECK(strcmp(gtk_label_get_text(GTK_LABEL(label)), "_Open") == 0);
	destroy_widget(label);

	/* Button mnemonic propagation to the internal label. */
	GtkWidget *button = gtk_button_new_with_label("St_art");
	g_object_set(button, "use-underline", TRUE, NULL);
	GtkWidget *bl = gtk_button_get_child(GTK_BUTTON(button));
	CHECK(bl != NULL && GTK_IS_LABEL(bl));
	if (bl && GTK_IS_LABEL(bl)) {
		CHECK(gtk_label_get_use_underline(GTK_LABEL(bl)));
		CHECK(strcmp(gtk_label_get_text(GTK_LABEL(bl)), "Start") == 0);
	}
	gtk_button_set_label(GTK_BUTTON(button), "St_op");
	CHECK(strcmp(gtk_label_get_text(GTK_LABEL(bl)), "Stop") == 0);
	destroy_widget(button);

	GtkWidget *widget = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
	g_object_set(widget, "accessible-role", GTK_ACCESSIBLE_ROLE_PRESENTATION, NULL);
	GtkAccessibleRole role = GTK_ACCESSIBLE_ROLE_WIDGET;
	g_object_get(widget, "accessible-role", &role, NULL);
	CHECK(role == GTK_ACCESSIBLE_ROLE_PRESENTATION);
	const char *classes[] = { "one", "two", NULL };
	g_object_set(widget, "css-classes", classes, NULL);
	char **got_classes = NULL;
	g_object_get(widget, "css-classes", &got_classes, NULL);
	CHECK(got_classes && g_strv_length(got_classes) == 2);
	if (got_classes) {
		CHECK(strcmp(got_classes[0], "one") == 0);
		CHECK(strcmp(got_classes[1], "two") == 0);
	}
	g_strfreev(got_classes);
	destroy_widget(widget);

	/* Window deletable property. */
	GtkWidget *win = gtk_window_new();
	CHECK(gtk_window_get_deletable(GTK_WINDOW(win)));
	gtk_window_set_deletable(GTK_WINDOW(win), FALSE);
	CHECK(!gtk_window_get_deletable(GTK_WINDOW(win)));
	g_object_set(win, "deletable", TRUE, NULL);
	CHECK(gtk_window_get_deletable(GTK_WINDOW(win)));
	g_object_ref_sink(win);
	g_object_unref(win);

	/* Editable delegate. */
	GtkWidget *entry = gtk_entry_new();
	CHECK(GTK_EDITABLE(gtk_editable_get_delegate(GTK_EDITABLE(entry))) ==
	      GTK_EDITABLE(entry));
	destroy_widget(entry);
	GtkWidget *spin = gtk_spin_button_new_with_range(0, 10, 1);
	g_object_set(spin, "width-chars", 3, "xalign", 0.5f,
		     "orientation", GTK_ORIENTATION_VERTICAL, NULL);
	int width_chars = 0, orientation = 0;
	float xalign = 0;
	g_object_get(spin, "width-chars", &width_chars, "xalign", &xalign,
		     "orientation", &orientation, NULL);
	CHECK(width_chars == 3);
	CHECK(xalign > 0.49f && xalign < 0.51f);
	CHECK(orientation == GTK_ORIENTATION_VERTICAL);
	CHECK(GTK_EDITABLE(gtk_editable_get_delegate(GTK_EDITABLE(spin))) != NULL);
	destroy_widget(spin);

	/* Media stream/file state object. */
	GtkMediaStream *stream = gtk_media_file_new_for_filename("/tmp/dtk-no-sound.ogg");
	CHECK(stream != NULL && GTK_IS_MEDIA_FILE(stream) && GTK_IS_MEDIA_STREAM(stream));
	if (stream) {
		CHECK(gtk_media_stream_is_prepared(stream));
		CHECK(gtk_media_stream_has_audio(stream));
		CHECK(!gtk_media_stream_get_loop(stream));
		gtk_media_stream_set_loop(stream, TRUE);
		CHECK(gtk_media_stream_get_loop(stream));
		gtk_media_stream_play(stream);
		CHECK(gtk_media_stream_get_playing(stream));
		gtk_media_stream_set_playing(stream, FALSE);
		CHECK(!gtk_media_stream_get_playing(stream));
		gtk_media_file_clear(GTK_MEDIA_FILE(stream));
		CHECK(!gtk_media_stream_is_prepared(stream));
		g_object_unref(stream);
	}

	/* Class key binding action activation through real key dispatch. */
	binding_test_hits = 0;
	g_clear_pointer(&binding_test_param, g_free);
	GtkWidget *bw = g_object_new(binding_test_widget_get_type(), NULL);
	GtkWidget *bwin = gtk_window_new();
	gtk_window_set_child(GTK_WINDOW(bwin), bw);
	gtk_widget_set_can_focus(bw, TRUE);
	gtk_window_set_default_size(GTK_WINDOW(bwin), 120, 80);
	gtk_window_present(GTK_WINDOW(bwin));
	gdk_display_sync(gdk_display_get_default());
	gtk_widget_grab_focus(bw);
	GdkSurface *surface = gtk_native_get_surface(GTK_NATIVE(bwin));
	CHECK(surface != NULL);
	if (surface)
		gdk_headless_inject_key_full(surface, TRUE, GDK_KEY_p, GDK_CONTROL_MASK);
	CHECK(binding_test_hits == 1);
	CHECK(g_strcmp0(binding_test_param, "bound") == 0);
	g_clear_pointer(&binding_test_param, g_free);
	gtk_window_destroy(GTK_WINDOW(bwin));
}

static int nav_page_hidden_calls;
static void on_nav_page_hidden(AdwNavigationPage *page, gpointer data)
{
	(void)page;
	int *calls = data;
	(*calls)++;
	(void)nav_page_hidden_calls;
}

static void test_adw_builder_attachment(void)
{
	static const char xml[] =
		"<?xml version='1.0' encoding='UTF-8'?>\n"
		"<interface>\n"
		" <object class='AdwWindow' id='win'>\n"
		"  <child>\n"
		"   <object class='AdwToolbarView' id='tv'>\n"
		"    <child type='top'><object class='GtkLabel' id='top'><property name='label'>Top</property></object></child>\n"
		"    <child>\n"
		"     <object class='AdwViewStack' id='stack'>\n"
		"      <child><object class='GtkLabel' id='direct'><property name='label'>Direct</property></object></child>\n"
		"      <child><object class='AdwViewStackPage'>\n"
		"       <property name='name'>second</property>\n"
		"       <property name='title'>Second</property>\n"
		"       <property name='child'><object class='GtkLabel' id='pagechild'><property name='label'>Page</property></object></property>\n"
		"      </object></child>\n"
		"     </object>\n"
		"    </child>\n"
		"    <child type='bottom'><object class='GtkLabel' id='bottom'><property name='label'>Bottom</property></object></child>\n"
		"   </object>\n"
		"  </child>\n"
		" </object>\n"
		" <object class='AdwActionRow' id='row'>\n"
		"  <property name='title'>Row</property>\n"
		"  <child><object class='GtkButton' id='suffix'><property name='label'>Suffix</property></object></child>\n"
		" </object>\n"
		" <object class='AdwNavigationView' id='nav'>\n"
		"  <child><object class='AdwNavigationPage' id='page1'>\n"
		"   <property name='title'>One</property>\n"
		"   <property name='child'><object class='GtkLabel' id='p1child'><property name='label'>One</property></object></property>\n"
		"  </object></child>\n"
		"  <child><object class='AdwNavigationPage' id='page2'>\n"
		"   <property name='title'>Two</property>\n"
		"   <property name='child'><object class='GtkLabel' id='p2child'><property name='label'>Two</property></object></property>\n"
		"  </object></child>\n"
		" </object>\n"
		" <object class='GtkSizeGroup' id='group'><property name='mode'>both</property></object>\n"
		" <object class='GtkListBox' id='lb'><property name='selection-mode'>none</property></object>\n"
		"</interface>\n";
	GtkBuilder *builder = gtk_builder_new_from_string(xml, -1);
	CHECK(builder != NULL);
	AdwWindow *win = ADW_WINDOW(gtk_builder_get_object(builder, "win"));
	AdwToolbarView *tv = ADW_TOOLBAR_VIEW(gtk_builder_get_object(builder, "tv"));
	AdwViewStack *stack = ADW_VIEW_STACK(gtk_builder_get_object(builder, "stack"));
	AdwActionRow *row = ADW_ACTION_ROW(gtk_builder_get_object(builder, "row"));
	AdwNavigationView *nav =
		ADW_NAVIGATION_VIEW(gtk_builder_get_object(builder, "nav"));
	AdwNavigationPage *page1 =
		ADW_NAVIGATION_PAGE(gtk_builder_get_object(builder, "page1"));
	AdwNavigationPage *page2 =
		ADW_NAVIGATION_PAGE(gtk_builder_get_object(builder, "page2"));
	GtkWidget *suffix = GTK_WIDGET(gtk_builder_get_object(builder, "suffix"));
	GtkWidget *direct = GTK_WIDGET(gtk_builder_get_object(builder, "direct"));
	GtkWidget *pagechild = GTK_WIDGET(gtk_builder_get_object(builder, "pagechild"));
	GtkSizeGroup *group = GTK_SIZE_GROUP(gtk_builder_get_object(builder, "group"));
	GtkWidget *lb = GTK_WIDGET(gtk_builder_get_object(builder, "lb"));
	CHECK(win && tv && stack && row && nav && page1 && page2 && suffix && direct &&
	      pagechild && group && lb);
	if (win && tv && stack && row && nav && page1 && page2 && suffix && direct &&
	    pagechild && group && lb) {
		CHECK(adw_window_get_content(win) == GTK_WIDGET(tv));
		CHECK(adw_toolbar_view_get_content(tv) == GTK_WIDGET(stack));
		CHECK(gtk_widget_get_parent(GTK_WIDGET(direct)) == GTK_WIDGET(stack));
		CHECK(adw_view_stack_get_visible_child(stack) == direct);
		CHECK(adw_view_stack_get_child_by_name(stack, "second") == pagechild);
		CHECK(gtk_widget_get_parent(suffix) != NULL);
		CHECK(GTK_IS_BOX(gtk_widget_get_parent(suffix)));
		CHECK(adw_navigation_view_get_visible_page(nav) == page1);
		CHECK(gtk_widget_get_parent(GTK_WIDGET(page1)) == GTK_WIDGET(nav));
		nav_page_hidden_calls = 0;
		g_signal_connect(page1, "hidden", G_CALLBACK(on_nav_page_hidden),
				 &nav_page_hidden_calls);
		adw_navigation_view_push(nav, page2);
		CHECK(adw_navigation_view_get_visible_page(nav) == page2);
		CHECK(nav_page_hidden_calls == 1);
		CHECK(adw_navigation_view_pop(nav));
		CHECK(adw_navigation_view_get_visible_page(nav) == page1);
		CHECK(gtk_size_group_get_mode(group) == GTK_SIZE_GROUP_BOTH);
		CHECK(gtk_list_box_get_selection_mode(GTK_LIST_BOX(lb)) ==
		      GTK_SELECTION_NONE);
	}
	g_object_unref(builder);
}


static gboolean fd_called;
static gboolean fd_dismissed;
static void file_dialog_open_ready(GObject *source, GAsyncResult *res, gpointer data)
{
	(void)data;
	GError *error = NULL;
	GFile *file = gtk_file_dialog_open_finish(GTK_FILE_DIALOG(source), res, &error);
	CHECK(file == NULL);
	CHECK(error != NULL);
	if (error)
		fd_dismissed = g_error_matches(error, GTK_DIALOG_ERROR, GTK_DIALOG_ERROR_DISMISSED);
	g_clear_error(&error);
	fd_called = TRUE;
}

static int drawing_destroyed;
static void drawing_destroy(gpointer data)
{
	int *flag = data;
	*flag = 1;
}
static void drawing_draw(GtkDrawingArea *area, cairo_t *cr, int width, int height, gpointer data)
{
	(void)area; (void)width; (void)height; (void)data;
	cairo_set_source_rgba(cr, 1.0, 0.5, 0.25, 1.0);
	cairo_arc(cr, 10.0, 10.0, 6.0, 0.0, 6.283185307179586);
	cairo_fill(cr);
	cairo_move_to(cr, 0.0, 0.0);
	cairo_line_to(cr, 20.0, 20.0);
	cairo_stroke(cr);
}

static void test_opensprogskole_apis(void)
{
	/* Graphene boxed compatibility header, init helpers and boxed copy/free. */
	graphene_point_t p;
	CHECK(graphene_point_init(&p, 12.0f, 34.0f) == &p);
	CHECK(p.x == 12.0f && p.y == 34.0f);
	graphene_point_t *pc = g_boxed_copy(graphene_point_get_type(), &p);
	CHECK(pc != NULL && graphene_point_equal(pc, &p));
	g_boxed_free(graphene_point_get_type(), pc);
	graphene_rect_t r;
	CHECK(graphene_rect_init(&r, 1.0f, 2.0f, 30.0f, 40.0f) == &r);
	CHECK(graphene_rect_get_x(&r) == 1.0f && graphene_rect_get_y(&r) == 2.0f);
	CHECK(graphene_rect_get_width(&r) == 30.0f && graphene_rect_get_height(&r) == 40.0f);
	graphene_rect_t *rc = g_boxed_copy(graphene_rect_get_type(), &r);
	CHECK(rc != NULL && graphene_rect_equal(rc, &r));
	g_boxed_free(graphene_rect_get_type(), rc);
	CHECK(graphene_rect_contains_point(&r, &p));
	CHECK(graphene_size_get_type() != 0 && graphene_vec2_get_type() != 0 &&
	      graphene_vec4_get_type() != 0 && graphene_matrix_get_type() != 0);

	/* GtkLabel single-line mode property/accessors. */
	GtkWidget *label = gtk_label_new("A long single line label");
	gtk_label_set_wrap(GTK_LABEL(label), TRUE);
	gtk_label_set_single_line_mode(GTK_LABEL(label), TRUE);
	CHECK(gtk_label_get_single_line_mode(GTK_LABEL(label)));
	gboolean slm = FALSE;
	g_object_get(label, "single-line-mode", &slm, NULL);
	CHECK(slm);
	gtk_label_set_single_line_mode(GTK_LABEL(label), FALSE);
	CHECK(!gtk_label_get_single_line_mode(GTK_LABEL(label)));
	destroy_widget(label);

	/* GdkContentProvider value transfer + formats + content-changed. */
	GValue v = G_VALUE_INIT;
	g_value_init(&v, G_TYPE_STRING);
	g_value_set_string(&v, "dragged-row");
	GdkContentProvider *provider = gdk_content_provider_new_for_value(&v);
	CHECK(provider != NULL && GDK_IS_CONTENT_PROVIDER(provider));
	GdkContentFormats *formats = gdk_content_provider_ref_formats(provider);
	CHECK(formats != NULL && gdk_content_formats_contain_gtype(formats, G_TYPE_STRING));
	gdk_content_formats_unref(formats);
	GValue out = G_VALUE_INIT;
	g_value_init(&out, G_TYPE_STRING);
	CHECK(gdk_content_provider_get_value(provider, &out, NULL));
	CHECK(g_strcmp0(g_value_get_string(&out), "dragged-row") == 0);
	g_value_unset(&out);
	g_value_unset(&v);
	gdk_content_provider_content_changed(provider);

	/* Drag source and drop target control surface/signals. */
	GtkDragSource *source = gtk_drag_source_new();
	CHECK(GTK_IS_DRAG_SOURCE(source) && GTK_IS_GESTURE_SINGLE(source));
	gtk_drag_source_set_actions(source, GDK_ACTION_MOVE);
	CHECK(gtk_drag_source_get_actions(source) == GDK_ACTION_MOVE);
	gtk_drag_source_set_content(source, provider);
	CHECK(gtk_drag_source_get_content(source) == provider);
	g_object_unref(provider);
	GtkDropTarget *target = gtk_drop_target_new(G_TYPE_STRING, GDK_ACTION_MOVE);
	CHECK(GTK_IS_DROP_TARGET(target) && GTK_IS_EVENT_CONTROLLER(target));
	CHECK(gtk_drop_target_get_actions(target) == GDK_ACTION_MOVE);
	gsize n_types = 0;
	const GType *types = gtk_drop_target_get_gtypes(target, &n_types);
	CHECK(n_types == 1 && types && types[0] == G_TYPE_STRING);
	CHECK(gtk_drop_target_get_formats(target) != NULL);
	CHECK(g_signal_lookup("prepare", GTK_TYPE_DRAG_SOURCE) != 0);
	CHECK(g_signal_lookup("drag-begin", GTK_TYPE_DRAG_SOURCE) != 0);
	CHECK(g_signal_lookup("drag-end", GTK_TYPE_DRAG_SOURCE) != 0);
	CHECK(g_signal_lookup("drop", GTK_TYPE_DROP_TARGET) != 0);
	g_object_unref(source);
	g_object_unref(target);

	/* GtkWidgetPaintable. */
	GtkWidget *wl = gtk_label_new("paintable");
	GdkPaintable *wp = gtk_widget_paintable_new(wl);
	CHECK(GDK_IS_PAINTABLE(wp));
	CHECK(gtk_widget_paintable_get_widget(GTK_WIDGET_PAINTABLE(wp)) == wl);
	gtk_widget_paintable_set_widget(GTK_WIDGET_PAINTABLE(wp), NULL);
	CHECK(gtk_widget_paintable_get_widget(GTK_WIDGET_PAINTABLE(wp)) == NULL);
	g_object_unref(wp);
	destroy_widget(wl);

	/* GtkFlowBox and GtkFlowBoxChild properties + hierarchy. */
	GtkFlowBox *flow = GTK_FLOW_BOX(gtk_flow_box_new());
	CHECK(GTK_IS_FLOW_BOX(flow));
	gtk_flow_box_set_selection_mode(flow, GTK_SELECTION_NONE);
	gtk_flow_box_set_homogeneous(flow, FALSE);
	gtk_flow_box_set_column_spacing(flow, 6);
	gtk_flow_box_set_row_spacing(flow, 8);
	gtk_flow_box_set_max_children_per_line(flow, 100);
	CHECK(gtk_flow_box_get_selection_mode(flow) == GTK_SELECTION_NONE);
	CHECK(gtk_flow_box_get_column_spacing(flow) == 6);
	CHECK(gtk_flow_box_get_row_spacing(flow) == 8);
	CHECK(gtk_flow_box_get_max_children_per_line(flow) == 100);
	GtkWidget *chip = gtk_label_new("201");
	GtkWidget *fbc = gtk_flow_box_child_new();
	CHECK(GTK_IS_FLOW_BOX_CHILD(fbc));
	gtk_flow_box_child_set_child(GTK_FLOW_BOX_CHILD(fbc), chip);
	CHECK(gtk_flow_box_child_get_child(GTK_FLOW_BOX_CHILD(fbc)) == chip);
	gtk_flow_box_append(flow, fbc);
	CHECK(gtk_widget_get_parent(fbc) == GTK_WIDGET(flow));
	CHECK(gtk_flow_box_child_get_index(GTK_FLOW_BOX_CHILD(fbc)) == 0);
	int minw = 0, natw = 0;
	gtk_widget_measure(GTK_WIDGET(flow), GTK_ORIENTATION_HORIZONTAL, -1, &minw, &natw,
			   NULL, NULL);
	CHECK(minw > 0 && natw >= minw);
	g_object_ref(fbc);
	gtk_flow_box_remove(flow, fbc);
	destroy_widget(fbc);
	destroy_widget(GTK_WIDGET(flow));

	/* GtkDrawingArea + Cairo subset + GtkSnapshot.append_cairo. */
	GtkWidget *area = gtk_drawing_area_new();
	CHECK(GTK_IS_DRAWING_AREA(area));
	gtk_drawing_area_set_content_width(GTK_DRAWING_AREA(area), 140);
	gtk_drawing_area_set_content_height(GTK_DRAWING_AREA(area), 120);
	CHECK(gtk_drawing_area_get_content_width(GTK_DRAWING_AREA(area)) == 140);
	CHECK(gtk_drawing_area_get_content_height(GTK_DRAWING_AREA(area)) == 120);
	drawing_destroyed = 0;
	gtk_drawing_area_set_draw_func(GTK_DRAWING_AREA(area), drawing_draw, &drawing_destroyed,
				       drawing_destroy);
	GtkSnapshot *snap = gtk_snapshot_new();
	graphene_rect_t cbounds = GRAPHENE_RECT_INIT(0.0f, 0.0f, 32.0f, 32.0f);
	cairo_t *cr = gtk_snapshot_append_cairo(snap, &cbounds);
	CHECK(cr != NULL);
	if (cr) {
		cairo_set_source_rgba(cr, 0.2, 0.4, 0.8, 1.0);
		cairo_set_line_width(cr, 3.0);
		cairo_set_line_cap(cr, CAIRO_LINE_CAP_ROUND);
		cairo_arc(cr, 16.0, 16.0, 10.0, 0.0, 6.283185307179586);
		cairo_stroke(cr);
		cairo_move_to(cr, 2.0, 2.0);
		cairo_line_to(cr, 30.0, 2.0);
		cairo_line_to(cr, 30.0, 30.0);
		cairo_close_path(cr);
		cairo_fill(cr);
		cairo_destroy(cr);
	}
	GskRenderNode *node = gtk_snapshot_free_to_node(snap);
	CHECK(node != NULL);
	if (node)
		gsk_render_node_unref(node);
	CHECK(cairo_gobject_context_get_type() != 0);
	destroy_widget(area);
	CHECK(drawing_destroyed == 1);

	/* GtkFileFilter + GtkFileDialog async dismissed path. */
	GtkFileFilter *filter = gtk_file_filter_new();
	CHECK(GTK_IS_FILE_FILTER(filter));
	gtk_file_filter_set_name(filter, "Images");
	gtk_file_filter_add_pixbuf_formats(filter);
	CHECK(g_strcmp0(gtk_file_filter_get_name(filter), "Images") == 0);
	GtkFileDialog *dialog = gtk_file_dialog_new();
	gtk_file_dialog_set_title(dialog, "Choose");
	gtk_file_dialog_set_default_filter(dialog, filter);
	CHECK(gtk_file_dialog_get_default_filter(dialog) == filter);
	GListStore *filters = g_list_store_new(GTK_TYPE_FILE_FILTER);
	g_list_store_append(filters, filter);
	gtk_file_dialog_set_filters(dialog, G_LIST_MODEL(filters));
	CHECK(gtk_file_dialog_get_filters(dialog) == G_LIST_MODEL(filters));
	fd_called = FALSE;
	fd_dismissed = FALSE;
	gtk_file_dialog_open(dialog, NULL, NULL, file_dialog_open_ready, NULL);
	for (int i = 0; i < 100 && !fd_called; i++)
		g_main_context_iteration(NULL, FALSE);
	CHECK(fd_called);
	CHECK(fd_dismissed);
	g_object_unref(filters);
	g_object_unref(filter);
	g_object_unref(dialog);

	/* Children appended to an already mapped window are realized/mapped. */
	GtkWidget *win = gtk_window_new();
	GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
	gtk_window_set_child(GTK_WINDOW(win), box);
	gtk_window_set_default_size(GTK_WINDOW(win), 200, 120);
	gtk_window_present(GTK_WINDOW(win));
	gdk_display_sync(gdk_display_get_default());
	GtkWidget *late = gtk_label_new("late row");
	gtk_box_append(GTK_BOX(box), late);
	CHECK(gtk_widget_get_realized(late));
	CHECK(gtk_widget_get_mapped(late));
	gtk_window_destroy(GTK_WINDOW(win));
}

static int editable_notify_count;
static void editable_notify_cb(GObject *object, GParamSpec *pspec, gpointer data)
{
	(void)object; (void)pspec; (void)data;
	editable_notify_count++;
}

static void check_editable_object(gpointer obj, int expected_width, const char *default_text)
{
	GObject *o = G_OBJECT(obj);
	GObjectClass *klass = G_OBJECT_GET_CLASS(o);
	const char *names[] = {
		"text", "cursor-position", "selection-bound", "editable",
		"width-chars", "max-width-chars", "xalign", "enable-undo",
		"complete-text", "input-interceptor",
	};
	for (guint i = 0; i < G_N_ELEMENTS(names); i++)
		CHECK(g_object_class_find_property(klass, names[i]) != NULL);

	float xalign = -1.0f;
	int width = 0, max_width = 0, cursor = -1, bound = -1;
	gboolean enable_undo = TRUE;
	char *complete = NULL;
	GtkWidget *interceptor = NULL;
	g_object_get(o, "xalign", &xalign, "width-chars", &width,
		     "max-width-chars", &max_width, "enable-undo", &enable_undo,
		     "cursor-position", &cursor, "selection-bound", &bound,
		     "complete-text", &complete, "input-interceptor", &interceptor, NULL);
	int default_len = (int)strlen(default_text);
	CHECK(xalign == 0.0f && width == expected_width && max_width == -1);
	CHECK(enable_undo == FALSE && cursor == default_len && bound == default_len);
	CHECK(g_strcmp0(complete, default_text) == 0 && interceptor == NULL);
	g_free(complete);

	editable_notify_count = 0;
	g_signal_connect(o, "notify", G_CALLBACK(editable_notify_cb), NULL);
	g_object_set(o, "xalign", 0.75f, "width-chars", 12, "max-width-chars", 24,
		     "enable-undo", TRUE, NULL);
	CHECK(editable_notify_count >= 4);
	CHECK(fabs(gtk_editable_get_alignment(GTK_EDITABLE(o)) - 0.75f) < 0.001f);
	CHECK(gtk_editable_get_width_chars(GTK_EDITABLE(o)) == 12);
	CHECK(gtk_editable_get_max_width_chars(GTK_EDITABLE(o)) == 24);
	CHECK(gtk_editable_get_enable_undo(GTK_EDITABLE(o)) == TRUE);
	g_object_get(o, "xalign", &xalign, "enable-undo", &enable_undo, NULL);
	CHECK(fabs(xalign - 0.75f) < 0.001f && enable_undo == TRUE);

	GtkWidget *dummy = gtk_label_new("interceptor");
	g_object_set(o, "input-interceptor", dummy, NULL);
	g_object_get(o, "input-interceptor", &interceptor, NULL);
	CHECK(interceptor == dummy);
	CHECK(gtk_editable_get_input_interceptor(GTK_EDITABLE(o)) == dummy);
	g_clear_object(&interceptor);
	gtk_editable_set_input_interceptor(GTK_EDITABLE(o), NULL);
	CHECK(gtk_editable_get_input_interceptor(GTK_EDITABLE(o)) == NULL);

	g_object_set(o, "text", "hello", NULL);
	const char *text = NULL;
	g_object_get(o, "text", &text, "complete-text", &complete, NULL);
	CHECK(g_strcmp0(text, "hello") == 0 && g_strcmp0(complete, "hello") == 0);
	g_free(complete);
	g_object_get(o, "cursor-position", &cursor, "selection-bound", &bound, NULL);
	CHECK(cursor == 5 && bound == 5);
	editable_notify_count = 0;
	gtk_editable_select_region(GTK_EDITABLE(o), 1, 3);
	g_object_get(o, "cursor-position", &cursor, "selection-bound", &bound, NULL);
	CHECK(cursor == 3 && bound == 1);
	CHECK(editable_notify_count > 0);
	g_object_set(o, "editable", FALSE, NULL);
	CHECK(gtk_editable_get_editable(GTK_EDITABLE(o)) == FALSE);
	g_object_set(o, "editable", TRUE, NULL);

	gtk_widget_unparent(dummy);
	g_object_unref(dummy);
}

static void test_editable_interface_properties(void)
{
	GtkWidget *entry = gtk_entry_new();
	GtkWidget *spin = gtk_spin_button_new_with_range(0, 10, 1);
	GtkWidget *search = gtk_search_entry_new();
	GtkWidget *entry_row = adw_entry_row_new();
	GtkWidget *spin_row = adw_spin_row_new_with_range(0, 10, 1);
	check_editable_object(entry, -1, "");
	check_editable_object(spin, -1, "0");
	check_editable_object(search, -1, "");
	check_editable_object(entry_row, -1, "");
	check_editable_object(spin_row, 6, "0");
	destroy_widget(entry);
	destroy_widget(spin);
	destroy_widget(search);
	destroy_widget(entry_row);
	destroy_widget(spin_row);
}

int main(void)
{
	test_editable_interface_properties();
	test_text_buffer_tags_and_vfunc();
	test_text_view_and_scrollable();
	test_filters_and_expressions();
	test_accessible_and_listbox_misc();
	test_clipboard_async();
	test_enum_list_model();
	test_listbox_wraps_non_rows();
	test_label_markup_and_ignorables();
	test_button_child_and_action_helper();
	test_visibility_binding();
	test_clocks_compat_apis();
	test_adw_builder_attachment();
	test_opensprogskole_apis();
	if (failures) {
		fprintf(stderr, "%d failures\n", failures);
		return 1;
	}
	printf("app-compat OK\n");
	return 0;
}
