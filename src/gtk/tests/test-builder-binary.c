/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * Tests for the compiled binary GtkBuilder representation (.dtkui):
 * runtime loading through GResource/string/file, template and expression
 * DAG support, XML/binary semantic equivalence, canonical serialization,
 * structural validation (mutation tests) and compile-time rejection of
 * unsupported constructs.
 */
#include <gtk/gtk.h>

#include "dtkuib.h"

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

static void destroy_widget(GtkWidget *widget)
{
	if (!widget)
		return;
	if (gtk_widget_get_parent(widget))
		gtk_widget_unparent(widget);
	if (g_object_is_floating(widget))
		g_object_ref_sink(widget);
	g_object_unref(widget);
}

/* ---- Standalone compiled resource fixture --------------------------- */

static int builder_clicked;
static void builder_on_clicked(GtkButton *button, gpointer user_data)
{
	(void)button;
	(void)user_data;
	builder_clicked++;
}

static void check_fixture(const char *resource_path)
{
	GtkBuilder *builder = gtk_builder_new();
	CHECK(builder != NULL);
	GError *error = NULL;
	gtk_builder_add_callback_symbol(builder, "on_builder_clicked",
					G_CALLBACK(builder_on_clicked));
	CHECK(gtk_builder_add_from_resource(builder, resource_path, &error));
	CHECK(error == NULL);
	g_clear_error(&error);
	CHECK(gtk_builder_connect_signals(builder, NULL));

	GtkStringList *strings = GTK_STRING_LIST(gtk_builder_get_object(builder, "strings"));
	CHECK(strings != NULL && GTK_IS_STRING_LIST(strings));
	CHECK(g_list_model_get_n_items(G_LIST_MODEL(strings)) == 2);
	CHECK(strcmp(gtk_string_list_get_string(strings, 1), "Beta") == 0);

	GtkTextBuffer *buffer = GTK_TEXT_BUFFER(gtk_builder_get_object(builder, "buffer"));
	CHECK(buffer != NULL && GTK_IS_TEXT_BUFFER(buffer));
	char *buf_text = NULL;
	g_object_get(buffer, "text", &buf_text, NULL);
	CHECK(buf_text && strcmp(buf_text, "12+3") == 0);
	g_free(buf_text);

	GtkTextTag *tag = GTK_TEXT_TAG(gtk_builder_get_object(builder, "tag"));
	CHECK(tag != NULL && GTK_IS_TEXT_TAG(tag));
	GdkRGBA *rgba = NULL;
	g_object_get(tag, "foreground-rgba", &rgba, NULL);
	CHECK(rgba != NULL);
	if (rgba) {
		CHECK(rgba->red > 0.19f && rgba->red < 0.21f);
		CHECK(rgba->green > 0.39f && rgba->green < 0.41f);
		CHECK(rgba->blue > 0.59f && rgba->blue < 0.61f);
		CHECK(rgba->alpha > 0.99f);
		g_boxed_free(gdk_rgba_get_type(), rgba);
	}

	GtkEntry *entry = GTK_ENTRY(gtk_builder_get_object(builder, "entry"));
	CHECK(entry != NULL && GTK_IS_ENTRY(entry));
	int hints = 0;
	char *placeholder = NULL;
	g_object_get(entry, "input-hints", &hints, "placeholder-text", &placeholder, NULL);
	CHECK(hints == ((1 << 0) | (1 << 2)));
	CHECK(placeholder && strcmp(placeholder, "Type here") == 0);
	g_free(placeholder);

	GtkWidget *box = GTK_WIDGET(gtk_builder_get_object(builder, "box"));
	CHECK(box != NULL && GTK_IS_BOX(box));
	int orientation = -1;
	double opacity = 0;
	int margin_top = -1;
	g_object_get(box, "orientation", &orientation, "opacity", &opacity,
		     "margin-top", &margin_top, NULL);
	CHECK(orientation == GTK_ORIENTATION_VERTICAL);
	CHECK(gtk_box_get_spacing(GTK_BOX(box)) == 7);
	CHECK(opacity > 0.49 && opacity < 0.51);
	CHECK(margin_top == 3);
	CHECK(gtk_widget_get_hexpand(box));

	GtkWidget *label = GTK_WIDGET(gtk_builder_get_object(builder, "label"));
	CHECK(label != NULL && GTK_IS_LABEL(label));
	CHECK(strcmp(gtk_widget_get_name(label), "displayitem") == 0);
	CHECK(strcmp(gtk_label_get_text(GTK_LABEL(label)), "Hello") == 0);
	CHECK(gtk_label_get_use_markup(GTK_LABEL(label)));
	CHECK(gtk_widget_has_css_class(label, "fixture-label"));
	CHECK(gtk_widget_has_css_class(label, "dim-label"));
	CHECK(gtk_widget_get_visible(label));
	g_object_set(gtk_builder_get_object(builder, "toggle"), "active", FALSE, NULL);
	CHECK(!gtk_widget_get_visible(label));

	GtkWidget *button = GTK_WIDGET(gtk_builder_get_object(builder, "button"));
	CHECK(button != NULL && GTK_IS_BUTTON(button));
	gboolean focus_on_click = TRUE, use_underline = FALSE, receives_default = FALSE;
	g_object_get(button, "focus-on-click", &focus_on_click, "use-underline",
		     &use_underline, "receives-default", &receives_default, NULL);
	CHECK(!focus_on_click);
	CHECK(use_underline);
	CHECK(receives_default);
	builder_clicked = 0;
	g_signal_emit_by_name(button, "clicked");
	CHECK(builder_clicked == 1);

	GtkWidget *scrolled = GTK_WIDGET(gtk_builder_get_object(builder, "scrolled"));
	CHECK(scrolled != NULL && GTK_IS_SCROLLED_WINDOW(scrolled));
	CHECK(gtk_scrolled_window_get_max_content_height(GTK_SCROLLED_WINDOW(scrolled)) == 120);
	CHECK(gtk_scrolled_window_get_propagate_natural_height(
		GTK_SCROLLED_WINDOW(scrolled)));
	GtkWidget *view = GTK_WIDGET(gtk_builder_get_object(builder, "view"));
	CHECK(view != NULL && GTK_IS_TEXT_VIEW(view));
	CHECK(gtk_text_view_get_buffer(GTK_TEXT_VIEW(view)) == buffer);

	GtkEventController *sc = GTK_EVENT_CONTROLLER(gtk_builder_get_object(builder, "shortcuts"));
	CHECK(sc != NULL && GTK_IS_SHORTCUT_CONTROLLER(sc));
	CHECK(gtk_shortcut_controller_get_scope(GTK_SHORTCUT_CONTROLLER(sc)) ==
	      GTK_SHORTCUT_SCOPE_LOCAL);
	GtkShortcut *shortcut = GTK_SHORTCUT(gtk_builder_get_object(builder, "shortcut"));
	CHECK(shortcut != NULL && GTK_IS_SHORTCUT(shortcut));
	char *ts = gtk_shortcut_trigger_to_string(gtk_shortcut_get_trigger(shortcut));
	char *as = gtk_shortcut_action_to_string(gtk_shortcut_get_action(shortcut));
	CHECK(strcmp(ts, "<Control>a") == 0);
	CHECK(strcmp(as, "activate") == 0);
	g_free(ts);
	g_free(as);

	GMenuModel *menu = G_MENU_MODEL(gtk_builder_get_object(builder, "menu"));
	CHECK(menu != NULL && G_IS_MENU_MODEL(menu));
	CHECK(g_menu_model_get_n_items(menu) == 3);
	GVariant *menu_label = g_menu_model_get_item_attribute_value(
		menu, 0, G_MENU_ATTRIBUTE_LABEL, G_VARIANT_TYPE_STRING);
	CHECK(menu_label != NULL);
	if (menu_label) {
		CHECK(strcmp(g_variant_get_string(menu_label, NULL), "Open") == 0);
		g_variant_unref(menu_label);
	}
	g_object_unref(builder);
}

static void test_public_resource_and_apis(void)
{
	check_fixture("/org/dtk/builder-test/builder-fixture-source.ui");
	check_fixture("/org/dtk/builder-test/builder-fixture.dtkui");

	/* new_from_resource() on the compiled resource. */
	GtkBuilder *b = gtk_builder_new_from_resource(
		"/org/dtk/builder-test/builder-fixture.dtkui");
	CHECK(b != NULL);
	if (b) {
		CHECK(gtk_builder_get_object(b, "box") != NULL);
		g_object_unref(b);
	}

	/* Binary bytes through the existing string/file APIs. */
	GBytes *bytes = g_resources_lookup_data(
		"/org/dtk/builder-test/builder-fixture.dtkui", 0, NULL);
	CHECK(bytes != NULL);
	if (!bytes)
		return;
	gsize len = 0;
	const char *data = g_bytes_get_data(bytes, &len);
	CHECK(len > DTK_UI_BINARY_HEADER_SIZE);
	GError *error = NULL;
	GtkBuilder *bstr = gtk_builder_new();
	CHECK(gtk_builder_add_from_string(bstr, data, (gssize)len, &error));
	CHECK(error == NULL);
	CHECK(gtk_builder_get_object(bstr, "box") != NULL);
	g_clear_error(&error);
	g_object_unref(bstr);

	char *tmpdir = g_dir_make_tmp("dtk-builder-bin-XXXXXX", &error);
	CHECK(tmpdir != NULL);
	CHECK(error == NULL);
	if (tmpdir) {
		char *path = g_build_filename(tmpdir, "fixture.dtkui", NULL);
		CHECK(g_file_set_contents(path, data, (gssize)len, &error));
		CHECK(error == NULL);
		GtkBuilder *bfile = gtk_builder_new_from_file(path);
		CHECK(bfile != NULL);
		if (bfile) {
			CHECK(gtk_builder_get_object(bfile, "label") != NULL);
			g_object_unref(bfile);
		}
		g_free(path);
		g_free(tmpdir);
	}
	g_bytes_unref(bytes);
}

/* ---- Compiled template fixture -------------------------------------- */

static char *builder_test_wrap(GObject *self, const char *text)
{
	(void)self;
	return g_strdup_printf("[%s]", text ? text : "");
}

typedef struct {
	GtkBox parent_instance;
	GtkWidget *title_label;
	GtkWidget *action_button;
	char *title;
	int clicks;
} BuilderResTestWidget;

typedef struct {
	GtkBoxClass parent_class;
} BuilderResTestWidgetClass;

static void builder_res_test_widget_class_init(BuilderResTestWidgetClass *klass);
static void builder_res_test_widget_init(BuilderResTestWidget *self);
static void builder_res_test_widget_get_property(GObject *object, guint prop_id, GValue *value,
						 GParamSpec *pspec);
static void builder_res_test_widget_set_property(GObject *object, guint prop_id,
						 const GValue *value, GParamSpec *pspec);
static void builder_res_test_widget_finalize(GObject *object);
G_DEFINE_TYPE(BuilderResTestWidget, builder_res_test_widget, GTK_TYPE_BOX)

enum { RTP_PROP_0, RTP_PROP_TITLE, N_RTP_PROPS };
static GParamSpec *rtp_props[N_RTP_PROPS];

static void template_on_action_clicked(GtkButton *button, gpointer user_data)
{
	(void)button;
	BuilderResTestWidget *self = user_data;
	self->clicks++;
}

static void builder_res_test_widget_get_property(GObject *object, guint prop_id, GValue *value,
						 GParamSpec *pspec)
{
	BuilderResTestWidget *self = (BuilderResTestWidget *)object;
	(void)pspec;
	if (prop_id == RTP_PROP_TITLE)
		g_value_set_string(value, self->title);
	else
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
}

static void builder_res_test_widget_set_property(GObject *object, guint prop_id,
						 const GValue *value, GParamSpec *pspec)
{
	BuilderResTestWidget *self = (BuilderResTestWidget *)object;
	(void)pspec;
	if (prop_id != RTP_PROP_TITLE) {
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
		return;
	}
	const char *title = g_value_get_string(value);
	if (g_strcmp0(self->title, title) == 0)
		return;
	g_free(self->title);
	self->title = g_strdup(title);
	g_object_notify_by_pspec(object, rtp_props[RTP_PROP_TITLE]);
}

static void builder_res_test_widget_finalize(GObject *object)
{
	BuilderResTestWidget *self = (BuilderResTestWidget *)object;
	g_free(self->title);
	G_OBJECT_CLASS(builder_res_test_widget_parent_class)->finalize(object);
}

static void builder_res_test_widget_class_init(BuilderResTestWidgetClass *klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS(klass);
	object_class->get_property = builder_res_test_widget_get_property;
	object_class->set_property = builder_res_test_widget_set_property;
	object_class->finalize = builder_res_test_widget_finalize;
	rtp_props[RTP_PROP_TITLE] =
		g_param_spec_string("title", "Title", "Template binding title", "Initial",
				    G_PARAM_READWRITE);
	g_object_class_install_properties(object_class, N_RTP_PROPS, rtp_props);

	gtk_widget_class_set_template_from_resource(
		GTK_WIDGET_CLASS(klass),
		"/org/dtk/builder-test/builder-template-fixture.dtkui");
	gtk_widget_class_bind_template_child_full(
		GTK_WIDGET_CLASS(klass), "title_label", FALSE,
		G_STRUCT_OFFSET(BuilderResTestWidget, title_label));
	gtk_widget_class_bind_template_child_full(
		GTK_WIDGET_CLASS(klass), "action_button", FALSE,
		G_STRUCT_OFFSET(BuilderResTestWidget, action_button));
	gtk_widget_class_bind_template_callback_full(
		GTK_WIDGET_CLASS(klass), "on_action_clicked",
		G_CALLBACK(template_on_action_clicked));
	gtk_widget_class_bind_template_callback_full(
		GTK_WIDGET_CLASS(klass), "builder_test_wrap",
		G_CALLBACK(builder_test_wrap));
}

static void builder_res_test_widget_init(BuilderResTestWidget *self)
{
	self->title_label = NULL;
	self->action_button = NULL;
	self->title = g_strdup("Initial");
	self->clicks = 0;
	gtk_widget_init_template(GTK_WIDGET(self));
}

static void test_compiled_template(void)
{
	BuilderResTestWidget *widget = g_object_new(builder_res_test_widget_get_type(), NULL);
	CHECK(widget != NULL);
	CHECK(widget->title_label != NULL && GTK_IS_LABEL(widget->title_label));
	CHECK(widget->action_button != NULL && GTK_IS_BUTTON(widget->action_button));
	CHECK(gtk_widget_get_parent(widget->title_label) == GTK_WIDGET(widget));
	CHECK(gtk_widget_get_parent(widget->action_button) == GTK_WIDGET(widget));
	int orientation = -1;
	g_object_get(widget, "orientation", &orientation, NULL);
	CHECK(orientation == GTK_ORIENTATION_VERTICAL);
	CHECK(gtk_box_get_spacing(GTK_BOX(widget)) == 5);
	/* Root <binding> expression evaluates the fixed-opcode DAG. */
	char *title = NULL;
	g_object_get(widget, "title", &title, NULL);
	CHECK(title && strcmp(title, "[init]") == 0);
	g_free(title);
	CHECK(strcmp(gtk_label_get_text(GTK_LABEL(widget->title_label)), "[init]") == 0);
	g_object_set(widget, "title", "Updated", NULL);
	CHECK(strcmp(gtk_label_get_text(GTK_LABEL(widget->title_label)), "Updated") == 0);
	g_signal_emit_by_name(widget->action_button, "clicked");
	CHECK(widget->clicks == 1);
	destroy_widget(GTK_WIDGET(widget));
}

static void test_compiled_expression_template(void)
{
	GBytes *bytes = g_resources_lookup_data(
		"/org/dtk/builder-test/builder-expression-fixture.dtkui", 0, NULL);
	CHECK(bytes != NULL);
	if (!bytes)
		return;
	gsize len = 0;
	const char *data = g_bytes_get_data(bytes, &len);
	GtkWidget *label = gtk_label_new("init");
	g_object_ref_sink(label);
	GtkBuilder *builder = gtk_builder_new();
	GtkBuilderScope *scope = gtk_builder_cscope_new();
	gtk_builder_set_scope(builder, scope);
	gtk_builder_cscope_add_callback_symbol(GTK_BUILDER_CSCOPE(scope), "builder_test_wrap",
					       G_CALLBACK(builder_test_wrap));
	gtk_builder_set_current_object(builder, G_OBJECT(label));
	GError *error = NULL;
	CHECK(gtk_builder_extend_with_template(builder, G_OBJECT(label), GTK_TYPE_LABEL, data,
					      (gssize)len, &error));
	CHECK(error == NULL);
	g_clear_error(&error);
	CHECK(g_strcmp0(gtk_label_get_text(GTK_LABEL(label)), "[init]") == 0);
	gtk_label_set_text(GTK_LABEL(label), "changed");
	CHECK(g_strcmp0(gtk_label_get_text(GTK_LABEL(label)), "[changed]") == 0);
	g_object_unref(label);
	g_object_unref(scope);
	g_object_unref(builder);
	g_bytes_unref(bytes);
}

/* ---- Internal format validation / roundtrip / mutation tests -------- */

static guint32 test_rd32(const guint8 *p)
{
	return (guint32)p[0] | ((guint32)p[1] << 8) | ((guint32)p[2] << 16) |
	       ((guint32)p[3] << 24);
}

static void test_wr32(guint8 *p, guint32 v)
{
	p[0] = (guint8)v;
	p[1] = (guint8)(v >> 8);
	p[2] = (guint8)(v >> 16);
	p[3] = (guint8)(v >> 24);
}

static guint32 test_crc32(const guint8 *data, gsize len)
{
	guint32 crc = 0xffffffffu;
	for (gsize i = 0; i < len; i++) {
		crc ^= data[i];
		for (int b = 0; b < 8; b++)
			crc = (crc >> 1) ^ (0xedb88320u & (guint32)-(gint32)(crc & 1u));
	}
	return ~crc;
}

static void fix_checksum(guint8 *data, gsize len)
{
	guint32 crc = test_crc32(data + DTK_UI_BINARY_HEADER_SIZE,
				 len - DTK_UI_BINARY_HEADER_SIZE);
	test_wr32(data + 20, crc);
}

static void check_binary_reject(GBytes *bytes, const char *what)
{
	GError *error = NULL;
	DtkUiBinary *bin = dtk_ui_binary_load(bytes, &error);
	if (bin || !error) {
		fprintf(stderr, "FAIL mutation not rejected: %s\n", what);
		failures++;
	}
	dtk_ui_binary_free(bin);
	g_clear_error(&error);
}

static void test_internal_format_and_roundtrip(void)
{
	GError *error = NULL;
	GBytes *bytes = g_resources_lookup_data(
		"/org/dtk/builder-test/builder-fixture.dtkui", 0, &error);
	CHECK(bytes != NULL && error == NULL);
	if (!bytes)
		return;
	gsize len = 0;
	const guint8 *data = g_bytes_get_data(bytes, &len);
	CHECK(len > DTK_UI_BINARY_HEADER_SIZE);
	CHECK(memcmp(data, DTK_UI_BINARY_MAGIC, 8) == 0);
	CHECK(test_rd32(data + 8) == DTK_UI_BINARY_VERSION);
	CHECK(test_rd32(data + 12) == DTK_UI_BINARY_HEADER_SIZE);
	CHECK(test_rd32(data + 24) == DTK_UI_BINARY_ENDIAN_TAG);
	CHECK(test_rd32(data + 16) == len);
	printf("test-builder-binary: fixture crc32=%08x len=%" G_GSIZE_FORMAT "\n",
	       test_crc32(data, len), len);

	DtkUiBinary *bin = dtk_ui_binary_load(bytes, &error);
	CHECK(bin != NULL && error == NULL);
	if (!bin) {
		g_clear_error(&error);
		g_bytes_unref(bytes);
		return;
	}
	CHECK(dtk_ui_binary_node_count(bin) > 20);
	CHECK(dtk_ui_binary_value_count(bin) > 20);
	guint32 kinds = 0;
	for (guint32 i = 0; i < dtk_ui_binary_value_count(bin); i++) {
		DtkUiValueInfo vi;
		CHECK(dtk_ui_binary_value_info(bin, i, &vi));
		if (vi.kind < DTK_UI_VALUE_KIND_COUNT)
			kinds |= 1u << vi.kind;
	}
	CHECK(kinds & (1u << DTK_UI_VALUE_STRING));
	CHECK(kinds & (1u << DTK_UI_VALUE_BOOL));
	CHECK(kinds & (1u << DTK_UI_VALUE_INT));
	CHECK(kinds & (1u << DTK_UI_VALUE_DOUBLE));
	CHECK(kinds & (1u << DTK_UI_VALUE_ENUM));
	CHECK(kinds & (1u << DTK_UI_VALUE_FLAGS));
	CHECK(kinds & (1u << DTK_UI_VALUE_OBJECT_REF));
	CHECK(kinds & (1u << DTK_UI_VALUE_BOXED_COLOR));

	char *xml = dtk_ui_binary_to_xml(bin);
	CHECK(xml != NULL);
	if (xml) {
		CHECK(strstr(xml, "<!--") == NULL);
		CHECK(strstr(xml, "<?xml version=\"1.0\"") == xml);
		CHECK(strstr(xml, "<interface>") != NULL);
		CHECK(strstr(xml, "<requires") == NULL);
		check_fixture("/org/dtk/builder-test/builder-fixture-source.ui");
		GBytes *rebuilt = dtk_ui_compile_xml(xml, strlen(xml), &error);
		CHECK(rebuilt != NULL && error == NULL);
		if (rebuilt) {
			gsize rlen = 0;
			const guint8 *rdata = g_bytes_get_data(rebuilt, &rlen);
			CHECK(rlen == len && memcmp(rdata, data, len) == 0);
			g_bytes_unref(rebuilt);
		}
		g_clear_error(&error);
		g_free(xml);
	}
	CHECK(dtk_ui_binary_expr_count(bin) == 0);
	dtk_ui_binary_free(bin);

	/* Expression DAG fixture roundtrip. */
	GBytes *ebytes = g_resources_lookup_data(
		"/org/dtk/builder-test/builder-expression-fixture.dtkui", 0, NULL);
	CHECK(ebytes != NULL);
	if (ebytes) {
		DtkUiBinary *ebin = dtk_ui_binary_load(ebytes, &error);
		CHECK(ebin != NULL && error == NULL);
		if (ebin) {
			CHECK(dtk_ui_binary_expr_count(ebin) >= 2);
			DtkUiExprInfo ei;
			guint32 ops = 0;
			for (guint32 i = 0; i < dtk_ui_binary_expr_count(ebin); i++) {
				CHECK(dtk_ui_binary_expr_info(ebin, i, &ei));
				ops |= 1u << ei.opcode;
			}
			CHECK(ops & (1u << DTK_UI_EXPR_LOOKUP));
			CHECK(ops & (1u << DTK_UI_EXPR_CLOSURE));
			char *exml = dtk_ui_binary_to_xml(ebin);
			CHECK(exml != NULL);
			if (exml) {
				CHECK(strstr(exml, "<!--") == NULL);
				CHECK(strstr(exml, "<closure") != NULL);
				CHECK(strstr(exml, "<lookup") != NULL);
				GBytes *rebuilt = dtk_ui_compile_xml(exml, strlen(exml), &error);
				CHECK(rebuilt != NULL && error == NULL);
				if (rebuilt) {
					gsize elen = 0;
					const guint8 *edata = g_bytes_get_data(ebytes, &elen);
					gsize rlen = 0;
					const guint8 *rdata = g_bytes_get_data(rebuilt, &rlen);
					CHECK(rlen == elen && memcmp(rdata, edata, elen) == 0);
					g_bytes_unref(rebuilt);
				}
				g_clear_error(&error);
				g_free(exml);
			}
		}
		dtk_ui_binary_free(ebin);
		g_bytes_unref(ebytes);
	}

	/* Truncation and checksum corruption are rejected. */
	guint8 *copy = g_memdup2(data, len);
	GBytes *bad = g_bytes_new(copy, len / 2);
	check_binary_reject(bad, "truncated");
	{
		GtkBuilder *b = gtk_builder_new();
		GError *berr = NULL;
		CHECK(!gtk_builder_add_from_string(b, (const char *)copy, (gssize)(len / 2),
						   &berr));
		CHECK(berr != NULL);
		g_clear_error(&berr);
		g_object_unref(b);
	}
	g_bytes_unref(bad);
	g_free(copy);

	copy = g_memdup2(data, len);
	copy[len - 1] ^= 0x5a;
	bad = g_bytes_new_take(copy, len);
	check_binary_reject(bad, "crc");
	g_bytes_unref(bad);

	/* Header mutations with recomputed valid checksums must still fail. */
	struct {
		guint32 offset;
		guint32 value;
		const char *what;
	} bad_fields[] = {
		{ 8, 99, "version" },
		{ 12, 64, "header size" },
		{ 16, 123, "total size" },
		{ 24, 0xdeadbeefu, "endian" },
		{ 28, 1, "flags" },
		{ 36, 0x7fffffffu, "string pool size" },
		{ 40, 0x7fffffffu, "nodes offset" },
		{ 44, 0x7fffffffu, "node count" },
		{ 48, 0x7fffffffu, "attrs offset" },
		{ 52, 0x7fffffffu, "attr count" },
		{ 56, 0x7fffffffu, "children offset" },
		{ 60, 0x7fffffffu, "child count" },
		{ 64, 0x7fffffffu, "values offset" },
		{ 68, 0x7fffffffu, "value count" },
		{ 72, 0x7fffffffu, "expr offset" },
		{ 76, 0x7fffffffu, "expr count" },
		{ 80, 0x7fffffffu, "expr args offset" },
		{ 84, 0x7fffffffu, "expr args count" },
		{ 88, 0x7fffffffu, "list offset" },
		{ 92, 0x7fffffffu, "list count" },
		{ 96, 0x7fffffffu, "root index" },
	};
	for (gsize i = 0; i < G_N_ELEMENTS(bad_fields); i++) {
		copy = g_memdup2(data, len);
		test_wr32(copy + bad_fields[i].offset, bad_fields[i].value);
		fix_checksum(copy, len);
		bad = g_bytes_new_take(copy, len);
		check_binary_reject(bad, bad_fields[i].what);
		g_bytes_unref(bad);
	}
	/* Structural mutations inside tables with a valid checksum. */
	guint32 nodes_off = test_rd32(data + 40);
	guint32 values_off = test_rd32(data + 64);
	guint32 attrs_off = test_rd32(data + 48);
	guint32 children_off = test_rd32(data + 56);
	guint32 strings_off = test_rd32(data + 32);
	guint32 expr_off = test_rd32(data + 72);
	struct {
		guint32 offset;
		guint32 value;
		const char *what;
	} table_mut[] = {
		{ nodes_off, 0, "bad root node tag" },
		{ nodes_off + 20, 0x7fffffffu, "bad root extra" },
		{ values_off, 0xfe, "bad value kind" },
		{ attrs_off, 0x7fffffffu, "bad attr name ref" },
		{ children_off, 0x7fffffffu, "bad child node index" },
		{ strings_off, 1, "bad string pool start" },
	};
	for (gsize i = 0; i < G_N_ELEMENTS(table_mut); i++) {
		copy = g_memdup2(data, len);
		if (strcmp(table_mut[i].what, "bad value kind") == 0) {
			copy[table_mut[i].offset] = (guint8)table_mut[i].value;
		} else {
			test_wr32(copy + table_mut[i].offset, table_mut[i].value);
		}
		fix_checksum(copy, len);
		bad = g_bytes_new_take(copy, len);
		check_binary_reject(bad, table_mut[i].what);
		g_bytes_unref(bad);
	}
	(void)expr_off;

	/* Bad expression opcode and argument index. */
	GBytes *ebytes2 = g_resources_lookup_data(
		"/org/dtk/builder-test/builder-expression-fixture.dtkui", 0, NULL);
	if (ebytes2) {
		gsize elen = 0;
		const guint8 *edata = g_bytes_get_data(ebytes2, &elen);
		guint32 eexpr = test_rd32(edata + 72);
		guint32 eargs = test_rd32(edata + 80);
		guint32 ecount = test_rd32(edata + 84);
		copy = g_memdup2(edata, elen);
		copy[eexpr] = 0xfe;
		fix_checksum(copy, elen);
		bad = g_bytes_new_take(copy, elen);
		check_binary_reject(bad, "bad expr opcode");
		g_bytes_unref(bad);
		if (ecount > 0) {
			copy = g_memdup2(edata, elen);
			test_wr32(copy + eargs, 0x7fffffffu);
			fix_checksum(copy, elen);
			bad = g_bytes_new_take(copy, elen);
			check_binary_reject(bad, "bad expr arg index");
			g_bytes_unref(bad);
		}
		g_bytes_unref(ebytes2);
	}
	GBytes *tbytes = g_resources_lookup_data(
		"/org/dtk/builder-test/builder-template-fixture.dtkui", 0, NULL);
	CHECK(tbytes != NULL);
	if (tbytes) {
		DtkUiBinary *tbin = dtk_ui_binary_load(tbytes, &error);
		CHECK(tbin != NULL && error == NULL);
		if (tbin) {
			CHECK(dtk_ui_binary_expr_count(tbin) == 2);
			DtkUiExprInfo ei;
			guint32 ops = 0;
			for (guint32 i = 0; i < dtk_ui_binary_expr_count(tbin); i++) {
				CHECK(dtk_ui_binary_expr_info(tbin, i, &ei));
				ops |= 1u << ei.opcode;
			}
			CHECK(ops & (1u << DTK_UI_EXPR_CONSTANT));
			CHECK(ops & (1u << DTK_UI_EXPR_CLOSURE));
		}
		dtk_ui_binary_free(tbin);
		g_clear_error(&error);
		g_bytes_unref(tbytes);
	}
	g_bytes_unref(bytes);
}

/* ---- Compile-time rejection of unsupported constructs --------------- */

static void check_compile_error(const char *xml, const char *needle)
{
	GError *error = NULL;
	GBytes *bytes = dtk_ui_compile_xml(xml, strlen(xml), &error);
	if (bytes || !error) {
		fprintf(stderr, "FAIL compile unexpectedly accepted: %s\n", xml);
		failures++;
	} else if (needle && !strstr(error->message, needle)) {
		fprintf(stderr, "FAIL compile error '%s' lacks '%s'\n", error->message, needle);
		failures++;
	}
	g_clear_pointer(&bytes, g_bytes_unref);
	g_clear_error(&error);
}

static void test_compile_i18n_accessibility_responses(void)
{
	const char *xml =
		"<interface>"
		"<object class=\"GtkBox\" id=\"box\">"
		"<attributes><attribute name=\"weight\" value=\"bold\"/></attributes>"
		"</object>"
		"<object class=\"GtkSizeGroup\" id=\"group\">"
		"<widgets><widget name=\"button\"/></widgets>"
		"</object>"
		"<object class=\"AdwAlertDialog\" id=\"alert\">"
		"<property name=\"heading\" translatable=\"yes\" context=\"test\">Sure?</property>"
		"<responses>"
		"<response id=\"cancel\" translatable=\"yes\">Cancel</response>"
		"<response id=\"ok\" appearance=\"suggested\">OK</response>"
		"</responses>"
		"</object>"
		"<object class=\"GtkButton\" id=\"button\">"
		"<property name=\"label\" translatable=\"yes\">Click</property>"
		"<accessibility><property name=\"description\">Desc</property>"
		"<relation name=\"labelled-by\">button</relation>"
		"<state name=\"checked\">true</state></accessibility>"
		"</object>"
		"<object class=\"GtkLabel\" id=\"localized\">"
		"<binding name=\"label\"><closure function=\"wrap\" type=\"gchararray\">"
		"<constant type=\"gchararray\" translatable=\"yes\">Hello</constant>"
		"</closure></binding>"
		"</object>"
		"</interface>";
	GError *error = NULL;
	GBytes *bytes = dtk_ui_compile_xml(xml, -1, &error);
	CHECK(bytes != NULL && error == NULL);
	g_clear_error(&error);
	if (!bytes)
		return;
	DtkUiBinary *bin = dtk_ui_binary_load(bytes, &error);
	CHECK(bin != NULL && error == NULL);
	g_clear_error(&error);
	if (bin) {
		char *out = dtk_ui_binary_to_xml(bin);
		CHECK(out != NULL);
		if (out) {
			CHECK(strstr(out, "translatable=\"yes\"") != NULL);
			CHECK(strstr(out, "<accessibility>") != NULL);
			CHECK(strstr(out, "<relation name=\"labelled-by\">button</relation>") != NULL);
			CHECK(strstr(out, "<widgets>") != NULL);
			CHECK(strstr(out, "<widget name=\"button\"/>") != NULL);
			CHECK(strstr(out, "<attribute name=\"weight\" value=\"bold\"/>") != NULL);
			CHECK(strstr(out, "<state name=\"checked\">true</state>") != NULL);
			CHECK(strstr(out, "<responses>") != NULL);
			CHECK(strstr(out, "<response id=\"cancel\" translatable=\"yes\">Cancel</response>") != NULL);
			CHECK(strstr(out, "appearance=\"suggested\"") != NULL);
			GBytes *again = dtk_ui_compile_xml(out, -1, &error);
			CHECK(again != NULL && error == NULL);
			g_clear_error(&error);
			if (again) {
				gsize l1 = 0, l2 = 0;
				const guint8 *d1 = g_bytes_get_data(bytes, &l1);
				const guint8 *d2 = g_bytes_get_data(again, &l2);
				CHECK(l1 == l2 && memcmp(d1, d2, l1) == 0);
				g_bytes_unref(again);
			}
			g_free(out);
		}
		dtk_ui_binary_free(bin);
	}
	g_bytes_unref(bytes);
	/* Invalid response without id is rejected at compile time. */
	check_compile_error(
		"<interface><object class=\"AdwAlertDialog\"><responses>"
		"<response>Missing</response></responses></object></interface>",
		"requires an id attribute");
	check_compile_error(
		"<interface><object class=\"GtkButton\"><accessibility>"
		"<class name=\"x\"/></accessibility></object></interface>",
		"is not allowed inside");
	check_compile_error(
		"<interface><object class=\"GtkButton\"><accessibility>"
		"<relation>label</relation></accessibility></object></interface>",
		"missing a name attribute");
	check_compile_error(
		"<interface><object class=\"GtkButton\"><accessibility>"
		"<relation name=\"labelled-by\"/></accessibility></object></interface>",
		"requires text content");
	check_compile_error(
		"<interface><object class=\"GtkButton\"><accessibility>"
		"<state name=\"checked\">true<foo/></state></accessibility></object></interface>",
		"cannot contain elements");
	check_compile_error(
		"<interface><object class=\"GtkSizeGroup\"><widgets>"
		"<widget/></widgets></object></interface>",
		"missing a name attribute");
	check_compile_error(
		"<interface><object class=\"GtkLabel\"><attributes>"
		"<attribute name=\"weight\"/></attributes></object></interface>",
		"requires a value attribute");
}

static void test_compile_rejections(void)
{
	check_compile_error("<interface><accelerator name=\"a\"/></interface>",
			    "unsupported GtkBuilder element");
	check_compile_error(
		"<interface><object class=\"GtkLabel\" bogus=\"1\"/></interface>",
		"unsupported attribute");
	check_compile_error(
		"<interface><object class=\"GtkLabel\"><lookup name=\"label\"/></object></interface>",
		"only allowed inside <property> or <binding>");
	check_compile_error(
		"<interface><object class=\"GtkLabel\"><binding name=\"label\"/></object></interface>",
		"requires exactly one expression");
	check_compile_error(
		"<interface><object class=\"GtkLabel\"><property name=\"label\">"
		"<closure function=\"f\"/></property></object></interface>",
		"requires a type attribute");
	check_compile_error("<interface><object/></interface>", "missing a class attribute");
	check_compile_error("<not-interface/>", "unsupported GtkBuilder element");
	GError *error = NULL;
	GBytes *ok = dtk_ui_compile_xml(
		"<interface><object class=\"GtkLabel\"><property name=\"label\">x</property>"
		"</object></interface>",
		-1, &error);
	if (!ok || error) {
		fprintf(stderr, "FAIL valid minimal XML rejected: %s\n",
			error ? error->message : "?");
		failures++;
	}
	g_clear_pointer(&ok, g_bytes_unref);
	g_clear_error(&error);
}

int main(void)
{
	test_public_resource_and_apis();
	test_compiled_template();
	test_compiled_expression_template();
	test_internal_format_and_roundtrip();
	test_compile_i18n_accessibility_responses();
	test_compile_rejections();
	if (failures) {
		fprintf(stderr, "%d failures\n", failures);
		return 1;
	}
	printf("builder-binary OK\n");
	return 0;
}
