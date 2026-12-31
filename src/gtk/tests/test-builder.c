/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* Headless tests for GtkBuilder XML, widget templates and related APIs. */
#include <gtk/gtk.h>
#include <adwaita.h>

#include "gtk-private.h"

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

/* ---- Template widget ------------------------------------------------ */

static const char template_xml[] =
	"<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
	"<interface>\n"
	"  <template class=\"BuilderTestWidget\" parent=\"GtkBox\">\n"
	"    <property name=\"orientation\">vertical</property>\n"
	"    <property name=\"spacing\">5</property>\n"
	"    <child>\n"
	"      <object class=\"GtkLabel\" id=\"title_label\">\n"
	"        <property name=\"label\" bind-source=\"BuilderTestWidget\" bind-property=\"title\" bind-flags=\"sync-create\"/>\n"
	"      </object>\n"
	"    </child>\n"
	"    <child>\n"
	"      <object class=\"GtkButton\" id=\"action_button\">\n"
	"        <property name=\"label\">Press</property>\n"
	"        <signal name=\"clicked\" handler=\"on_action_clicked\"/>\n"
	"      </object>\n"
	"    </child>\n"
	"  </template>\n"
	"</interface>\n";

typedef struct {
	GtkBox parent_instance;
	GtkWidget *title_label;
	GtkWidget *action_button;
	char *title;
	int clicks;
	int title_notified;
} BuilderTestWidget;

typedef struct {
	GtkBoxClass parent_class;
} BuilderTestWidgetClass;

static void builder_test_widget_class_init(BuilderTestWidgetClass *klass);
static void builder_test_widget_init(BuilderTestWidget *self);
static void builder_test_widget_get_property(GObject *object, guint prop_id, GValue *value,
					     GParamSpec *pspec);
static void builder_test_widget_set_property(GObject *object, guint prop_id,
					     const GValue *value, GParamSpec *pspec);
static void builder_test_widget_finalize(GObject *object);
G_DEFINE_TYPE(BuilderTestWidget, builder_test_widget, GTK_TYPE_BOX)

enum {
	TPL_PROP_0,
	TPL_PROP_TITLE,
	N_TPL_PROPS
};
static GParamSpec *tpl_props[N_TPL_PROPS];

static void template_on_action_clicked(GtkButton *button, gpointer user_data)
{
	(void)button;
	BuilderTestWidget *self = user_data;
	self->clicks++;
}

static void template_on_title_notify(GObject *object, GParamSpec *pspec, gpointer user_data)
{
	(void)object;
	(void)pspec;
	BuilderTestWidget *self = user_data;
	self->title_notified++;
}

static void builder_test_widget_get_property(GObject *object, guint prop_id, GValue *value,
					     GParamSpec *pspec)
{
	BuilderTestWidget *self = (BuilderTestWidget *)object;
	(void)pspec;
	if (prop_id == TPL_PROP_TITLE)
		g_value_set_string(value, self->title);
	else
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
}

static void builder_test_widget_set_property(GObject *object, guint prop_id,
					     const GValue *value, GParamSpec *pspec)
{
	BuilderTestWidget *self = (BuilderTestWidget *)object;
	(void)pspec;
	if (prop_id == TPL_PROP_TITLE) {
		const char *title = g_value_get_string(value);
		if (g_strcmp0(self->title, title) == 0)
			return;
		g_free(self->title);
		self->title = g_strdup(title);
		g_object_notify_by_pspec(object, tpl_props[TPL_PROP_TITLE]);
	} else {
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
	}
}

static void builder_test_widget_finalize(GObject *object)
{
	BuilderTestWidget *self = (BuilderTestWidget *)object;
	g_free(self->title);
	G_OBJECT_CLASS(builder_test_widget_parent_class)->finalize(object);
}

static void builder_test_widget_class_init(BuilderTestWidgetClass *klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS(klass);
	object_class->get_property = builder_test_widget_get_property;
	object_class->set_property = builder_test_widget_set_property;
	object_class->finalize = builder_test_widget_finalize;
	tpl_props[TPL_PROP_TITLE] =
		g_param_spec_string("title", "Title", "Template binding title", "Initial",
				    G_PARAM_READWRITE);
	g_object_class_install_properties(object_class, N_TPL_PROPS, tpl_props);

	GBytes *bytes = g_bytes_new_static(template_xml, sizeof(template_xml) - 1);
	gtk_widget_class_set_template(GTK_WIDGET_CLASS(klass), bytes);
	g_bytes_unref(bytes);
	gtk_widget_class_bind_template_child_full(GTK_WIDGET_CLASS(klass), "title_label",
						  FALSE,
						  G_STRUCT_OFFSET(BuilderTestWidget,
								  title_label));
	gtk_widget_class_bind_template_child_full(GTK_WIDGET_CLASS(klass), "action_button",
						  FALSE,
						  G_STRUCT_OFFSET(BuilderTestWidget,
								  action_button));
	gtk_widget_class_bind_template_callback_full(GTK_WIDGET_CLASS(klass),
						     "on_action_clicked",
						     G_CALLBACK(template_on_action_clicked));
}

static void builder_test_widget_init(BuilderTestWidget *self)
{
	self->title_label = NULL;
	self->action_button = NULL;
	self->title = g_strdup("Initial");
	self->clicks = 0;
	self->title_notified = 0;
	gtk_widget_init_template(GTK_WIDGET(self));
	g_signal_connect(self, "notify::title", G_CALLBACK(template_on_title_notify), self);
}

static void test_template_widget(void)
{
	BuilderTestWidget *widget = g_object_new(builder_test_widget_get_type(), NULL);
	CHECK(widget->title_label != NULL);
	CHECK(widget->action_button != NULL);
	CHECK(GTK_IS_LABEL(widget->title_label));
	CHECK(GTK_IS_BUTTON(widget->action_button));
	CHECK(gtk_widget_get_template_child(GTK_WIDGET(widget),
					    builder_test_widget_get_type(),
					    "title_label") == widget->title_label);
	CHECK(gtk_widget_get_parent(widget->title_label) == GTK_WIDGET(widget));
	CHECK(gtk_widget_get_parent(widget->action_button) == GTK_WIDGET(widget));
	int orientation = -1;
	g_object_get(widget, "orientation", &orientation, NULL);
	CHECK(orientation == GTK_ORIENTATION_VERTICAL);
	CHECK(gtk_box_get_spacing(GTK_BOX(widget)) == 5);
	CHECK(strcmp(gtk_label_get_text(GTK_LABEL(widget->title_label)), "Initial") == 0);
	while (g_main_context_iteration(NULL, FALSE))
		;
	CHECK(widget->title_notified == 1);
	g_object_set(widget, "title", "Updated", NULL);
	CHECK(widget->title_notified >= 2);
	CHECK(strcmp(gtk_label_get_text(GTK_LABEL(widget->title_label)), "Updated") == 0);
	g_signal_emit_by_name(widget->action_button, "clicked");
	CHECK(widget->clicks == 1);
	destroy_widget(GTK_WIDGET(widget));
}

/* ---- Standalone GtkBuilder document -------------------------------- */

static int builder_clicked;
static void builder_on_clicked(GtkButton *button, gpointer user_data)
{
	(void)button;
	(void)user_data;
	builder_clicked++;
}

static const char builder_xml[] =
	"<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
	"<interface>\n"
	"  <object class=\"GtkStringList\" id=\"strings\">\n"
	"    <items>\n"
	"      <item>Alpha</item>\n"
	"      <item>Beta</item>\n"
	"    </items>\n"
	"  </object>\n"
	"  <object class=\"GtkTextBuffer\" id=\"buffer\">\n"
	"    <property name=\"text\">12+3</property>\n"
	"  </object>\n"
	"  <object class=\"GtkToggleButton\" id=\"toggle\">\n"
	"    <property name=\"active\">true</property>\n"
	"  </object>\n"
	"  <object class=\"GtkBox\" id=\"box\">\n"
	"    <property name=\"orientation\">vertical</property>\n"
	"    <property name=\"spacing\">7</property>\n"
	"    <child>\n"
	"      <object class=\"GtkLabel\" id=\"label\">\n"
	"        <property name=\"name\">displayitem</property>\n"
	"        <property name=\"label\">Hello</property>\n"
	"        <property name=\"use-markup\">true</property>\n"
	"        <property name=\"visible\" bind-source=\"toggle\" bind-property=\"active\" bind-flags=\"sync-create\"/>\n"
	"      </object>\n"
	"    </child>\n"
	"    <child>\n"
	"      <object class=\"GtkButton\" id=\"button\">\n"
	"        <property name=\"label\">Click</property>\n"
	"        <property name=\"focus-on-click\">false</property>\n"
	"        <property name=\"use-underline\">true</property>\n"
	"        <property name=\"receives-default\">true</property>\n"
	"        <signal name=\"clicked\" handler=\"on_builder_clicked\" swapped=\"no\"/>\n"
	"      </object>\n"
	"    </child>\n"
	"    <child>\n"
	"      <object class=\"GtkScrolledWindow\" id=\"scrolled\">\n"
	"        <property name=\"max-content-height\">120</property>\n"
	"        <property name=\"propagate-natural-height\">true</property>\n"
	"        <child>\n"
	"          <object class=\"GtkTextView\" id=\"view\">\n"
	"            <property name=\"buffer\">buffer</property>\n"
	"          </object>\n"
	"        </child>\n"
	"      </object>\n"
	"    </child>\n"
	"    <child>\n"
	"      <object class=\"GtkShortcutController\" id=\"shortcuts\">\n"
	"        <property name=\"scope\">local</property>\n"
	"        <child>\n"
	"          <object class=\"GtkShortcut\" id=\"shortcut\">\n"
	"            <property name=\"trigger\">&lt;Control&gt;a</property>\n"
	"            <property name=\"action\">activate</property>\n"
	"          </object>\n"
	"        </child>\n"
	"      </object>\n"
	"    </child>\n"
	"  </object>\n"
	"  <object class=\"GtkMenuButton\" id=\"menu_button\">\n"
	"    <property name=\"focus-on-click\">false</property>\n"
	"    <property name=\"receives-default\">false</property>\n"
	"  </object>\n"
	"  <menu id=\"menu\">\n"
	"    <item>\n"
	"      <attribute name=\"label\">Open</attribute>\n"
	"      <attribute name=\"action\">app.open</attribute>\n"
	"    </item>\n"
	"  </menu>\n"
	"</interface>\n";

static void test_builder_standalone(void)
{
	GtkBuilder *builder = gtk_builder_new();
	CHECK(builder != NULL);
	GError *error = NULL;
	gtk_builder_add_callback_symbol(builder, "on_builder_clicked",
					G_CALLBACK(builder_on_clicked));
	CHECK(gtk_builder_add_from_string(builder, builder_xml, -1, &error));
	CHECK(error == NULL);
	CHECK(gtk_builder_connect_signals(builder, NULL));

	GtkStringList *strings = gtk_builder_get_object(builder, "strings") ?
		GTK_STRING_LIST(gtk_builder_get_object(builder, "strings")) : NULL;
	CHECK(strings != NULL);
	CHECK(g_list_model_get_n_items(G_LIST_MODEL(strings)) == 2);
	CHECK(strcmp(gtk_string_list_get_string(strings, 1), "Beta") == 0);

	GtkTextBuffer *buffer = gtk_builder_get_object(builder, "buffer") ?
		GTK_TEXT_BUFFER(gtk_builder_get_object(builder, "buffer")) : NULL;
	CHECK(buffer != NULL);
	char *buf_text = NULL;
	g_object_get(buffer, "text", &buf_text, NULL);
	CHECK(buf_text && strcmp(buf_text, "12+3") == 0);
	g_free(buf_text);
	GtkTextIter start, end;
	gtk_text_buffer_get_bounds(buffer, &start, &end);
	buf_text = gtk_text_buffer_get_text(buffer, &start, &end, FALSE);
	CHECK(strcmp(buf_text, "12+3") == 0);
	g_free(buf_text);

	GtkWidget *box = GTK_WIDGET(gtk_builder_get_object(builder, "box"));
	CHECK(box != NULL && GTK_IS_BOX(box));
	int box_orientation = -1;
	g_object_get(box, "orientation", &box_orientation, NULL);
	CHECK(box_orientation == GTK_ORIENTATION_VERTICAL);
	CHECK(gtk_box_get_spacing(GTK_BOX(box)) == 7);

	GtkWidget *label = GTK_WIDGET(gtk_builder_get_object(builder, "label"));
	CHECK(label != NULL && GTK_IS_LABEL(label));
	CHECK(strcmp(gtk_widget_get_name(label), "displayitem") == 0);
	CHECK(strcmp(gtk_label_get_text(GTK_LABEL(label)), "Hello") == 0);
	CHECK(gtk_label_get_use_markup(GTK_LABEL(label)));
	CHECK(gtk_widget_get_visible(label));
	gboolean has_focus = TRUE;
	g_object_get(label, "has-focus", &has_focus, NULL);
	CHECK(!has_focus);
	g_object_set(gtk_builder_get_object(builder, "toggle"), "active", FALSE, NULL);
	CHECK(!gtk_widget_get_visible(label));

	GtkWidget *button = GTK_WIDGET(gtk_builder_get_object(builder, "button"));
	CHECK(button != NULL && GTK_IS_BUTTON(button));
	gboolean focus_on_click = TRUE, use_underline = FALSE, receives_default = FALSE;
	g_object_get(button, "focus-on-click", &focus_on_click, "use-underline", &use_underline,
		     "receives-default", &receives_default, NULL);
	CHECK(!focus_on_click);
	CHECK(use_underline);
	CHECK(receives_default);
	builder_clicked = 0;
	g_signal_emit_by_name(button, "clicked");
	CHECK(builder_clicked == 1);

	GtkWidget *scrolled = GTK_WIDGET(gtk_builder_get_object(builder, "scrolled"));
	CHECK(scrolled != NULL && GTK_IS_SCROLLED_WINDOW(scrolled));
	CHECK(gtk_scrolled_window_get_max_content_height(GTK_SCROLLED_WINDOW(scrolled)) == 120);
	CHECK(gtk_scrolled_window_get_propagate_natural_height(GTK_SCROLLED_WINDOW(scrolled)));
	GtkWidget *view = GTK_WIDGET(gtk_builder_get_object(builder, "view"));
	CHECK(view != NULL && GTK_IS_TEXT_VIEW(view));
	CHECK(gtk_text_view_get_buffer(GTK_TEXT_VIEW(view)) == buffer);

	GtkEventController *sc = GTK_EVENT_CONTROLLER(gtk_builder_get_object(builder, "shortcuts"));
	CHECK(sc != NULL && GTK_IS_SHORTCUT_CONTROLLER(sc));
	CHECK(gtk_shortcut_controller_get_scope(GTK_SHORTCUT_CONTROLLER(sc)) ==
	      GTK_SHORTCUT_SCOPE_LOCAL);
	GtkShortcut *shortcut = GTK_SHORTCUT(gtk_builder_get_object(builder, "shortcut"));
	CHECK(shortcut != NULL && GTK_IS_SHORTCUT(shortcut));
	GtkShortcutTrigger *trigger = gtk_shortcut_get_trigger(shortcut);
	GtkShortcutAction *action = gtk_shortcut_get_action(shortcut);
	CHECK(trigger != NULL && action != NULL);
	char *ts = gtk_shortcut_trigger_to_string(trigger);
	char *as = gtk_shortcut_action_to_string(action);
	CHECK(strcmp(ts, "<Control>a") == 0);
	CHECK(strcmp(as, "activate") == 0);
	g_free(ts);
	g_free(as);

	GtkWidget *mb = GTK_WIDGET(gtk_builder_get_object(builder, "menu_button"));
	CHECK(mb != NULL && GTK_IS_MENU_BUTTON(mb));
	gboolean mb_focus = TRUE, mb_default = TRUE;
	g_object_get(mb, "focus-on-click", &mb_focus, "receives-default", &mb_default, NULL);
	CHECK(!mb_focus);
	CHECK(!mb_default);

	GMenuModel *menu = G_MENU_MODEL(gtk_builder_get_object(builder, "menu"));
	CHECK(menu != NULL);
	CHECK(g_menu_model_get_n_items(menu) == 1);
	GVariant *menu_label = g_menu_model_get_item_attribute_value(
		menu, 0, G_MENU_ATTRIBUTE_LABEL, G_VARIANT_TYPE_STRING);
	CHECK(menu_label != NULL);
	if (menu_label)
		CHECK(strcmp(g_variant_get_string(menu_label, NULL), "Open") == 0);
	if (menu_label)
		g_variant_unref(menu_label);

	/* Unknown property and malformed XML are reported as errors. */
	GError *bad_error = NULL;
	CHECK(!gtk_builder_add_from_string(builder, "<not-interface/>", -1, &bad_error));
	CHECK(bad_error != NULL);
	g_clear_error(&bad_error);

	g_object_unref(builder);
}

/* ---- Shortcut controller and property APIs ------------------------- */

static gboolean action_activated;
static void test_action_activate(GSimpleAction *action, GVariant *parameter, gpointer data)
{
	(void)action;
	(void)parameter;
	(void)data;
	action_activated = TRUE;
}

static void test_shortcuts_properties_and_stack(void)
{
	GtkShortcutTrigger *trig = gtk_shortcut_trigger_parse_string("<Primary>b");
	CHECK(trig != NULL);
	char *text = gtk_shortcut_trigger_to_string(trig);
	CHECK(strcmp(text, "<Primary>b") == 0);
	g_free(text);
	text = gtk_shortcut_trigger_to_label(trig, NULL);
	CHECK(text != NULL);
	g_free(text);
	GtkShortcutAction *act = gtk_shortcut_action_parse_string("activate");
	CHECK(act != NULL);
	GtkShortcut *shortcut = gtk_shortcut_new(trig, act);
	CHECK(shortcut != NULL);
	GVariant *args = g_variant_ref_sink(g_variant_new_string("x"));
	gtk_shortcut_set_arguments(shortcut, args);
	CHECK(gtk_shortcut_get_arguments(shortcut) == args);
	g_variant_unref(args);
	GtkShortcutController *controller =
		GTK_SHORTCUT_CONTROLLER(gtk_shortcut_controller_new());
	CHECK(controller != NULL);
	CHECK(gtk_shortcut_controller_get_scope(controller) == GTK_SHORTCUT_SCOPE_LOCAL);
	gtk_shortcut_controller_set_scope(controller, GTK_SHORTCUT_SCOPE_GLOBAL);
	CHECK(gtk_shortcut_controller_get_scope(controller) == GTK_SHORTCUT_SCOPE_GLOBAL);
	gtk_shortcut_controller_add_shortcut(controller, shortcut);
	gtk_shortcut_controller_remove_shortcut(controller, shortcut);
	g_object_unref(controller);
	g_object_unref(shortcut);
	g_object_unref(trig);
	g_object_unref(act);

	GtkWidget *stack = gtk_stack_new();
	GtkWidget *one = gtk_label_new("one");
	GtkWidget *two = gtk_label_new("two");
	gtk_stack_add_child(GTK_STACK(stack), one);
	gtk_stack_add_child(GTK_STACK(stack), two);
	GtkSelectionModel *pages = gtk_stack_get_pages(GTK_STACK(stack));
	CHECK(pages != NULL);
	CHECK(g_list_model_get_n_items(G_LIST_MODEL(pages)) == 2);
	CHECK(gtk_stack_get_visible_child(GTK_STACK(stack)) == one);
	CHECK(gtk_selection_model_is_selected(pages, 0));
	CHECK(!gtk_selection_model_is_selected(pages, 1));
	CHECK(gtk_selection_model_select_item(pages, 1, TRUE));
	CHECK(gtk_stack_get_visible_child(GTK_STACK(stack)) == two);
	CHECK(gtk_selection_model_is_selected(pages, 1));
	CHECK(!gtk_selection_model_is_selected(pages, 0));
	g_object_unref(pages);
	destroy_widget(stack);

	GtkWidget *lb = gtk_list_box_new();
	g_object_set(lb, "tab-behavior", 1, NULL);
	int tab_behavior = 0;
	g_object_get(lb, "tab-behavior", &tab_behavior, NULL);
	CHECK(tab_behavior == 1);
	destroy_widget(lb);

	GtkWidget *entry = gtk_entry_new();
	g_object_set(entry, "input-hints", 0x400, NULL);
	int hints = 0;
	g_object_get(entry, "input-hints", &hints, NULL);
	CHECK(hints == 0x400);
	destroy_widget(entry);
}

static void test_application_window_actions(void)
{
	GtkWidget *window = g_object_new(GTK_TYPE_APPLICATION_WINDOW, NULL);
	CHECK(window != NULL && G_IS_ACTION_MAP(window));
	CHECK(G_IS_ACTION_GROUP(window));
	GSimpleAction *action = g_simple_action_new("test", NULL);
	action_activated = FALSE;
	g_signal_connect(action, "activate", G_CALLBACK(test_action_activate), NULL);
	g_action_map_add_action(G_ACTION_MAP(window), G_ACTION(action));
	CHECK(g_action_map_lookup_action(G_ACTION_MAP(window), "test") == G_ACTION(action));
	CHECK(g_action_group_has_action(G_ACTION_GROUP(window), "test"));
	GtkWidget *child = gtk_label_new("child");
	gtk_window_set_child(GTK_WINDOW(window), child);
	CHECK(gtk_widget_activate_action_variant(child, "win.test", NULL));
	CHECK(action_activated);
	g_action_map_remove_action(G_ACTION_MAP(window), "test");
	CHECK(g_action_map_lookup_action(G_ACTION_MAP(window), "test") == NULL);
	CHECK(!gtk_widget_activate_action_variant(child, "win.test", NULL));
	g_object_unref(action);
	g_object_ref_sink(window);
	g_object_unref(window);
}

static void test_application_window_registration(void)
{
	GtkApplication *app = gtk_application_new("org.dtk.test.builder", G_APPLICATION_NON_UNIQUE);
	GError *error = NULL;
	CHECK(g_application_register(G_APPLICATION(app), NULL, &error));
	CHECK(error == NULL);
	GtkWidget *window = g_object_new(GTK_TYPE_APPLICATION_WINDOW, "application", app, NULL);
	CHECK(gtk_window_get_application(GTK_WINDOW(window)) == app);
	GList *windows = gtk_application_get_windows(app);
	CHECK(g_list_find(windows, window) != NULL);
	g_list_free(windows);
	gtk_window_set_application(GTK_WINDOW(window), NULL);
	windows = gtk_application_get_windows(app);
	CHECK(g_list_find(windows, window) == NULL);
	g_list_free(windows);
	CHECK(gtk_window_get_application(GTK_WINDOW(window)) == NULL);
	g_object_ref_sink(window);
	g_object_unref(window);
	g_object_unref(app);
}

static void test_carousel_indicator_dots(void)
{
	AdwCarousel *carousel = ADW_CAROUSEL(adw_carousel_new());
	CHECK(carousel != NULL);
	adw_carousel_append(carousel, gtk_label_new("one"));
	adw_carousel_append(carousel, gtk_label_new("two"));
	AdwCarouselIndicatorDots *dots = ADW_CAROUSEL_INDICATOR_DOTS(
		adw_carousel_indicator_dots_new());
	CHECK(dots != NULL);
	CHECK(adw_carousel_indicator_dots_get_carousel(dots) == NULL);
	adw_carousel_indicator_dots_set_carousel(dots, carousel);
	CHECK(adw_carousel_indicator_dots_get_carousel(dots) == carousel);
	int min_width = 0, nat_width = 0;
	gtk_widget_measure(GTK_WIDGET(dots), GTK_ORIENTATION_HORIZONTAL, -1,
			   &min_width, &nat_width, NULL, NULL);
	CHECK(min_width > 0);
	CHECK(nat_width >= min_width);
	g_object_ref_sink(GTK_WIDGET(dots));
	g_object_unref(dots);
	g_object_ref_sink(GTK_WIDGET(carousel));
	g_object_unref(carousel);
}


static void test_builder_visibility_binding(void)
{
	const char *xml =
		"<interface>"
		"<object class=\"GtkBox\" id=\"root\">"
		"<child><object class=\"GtkLabel\" id=\"src\"><property name=\"visible\">true</property></object></child>"
		"<child><object class=\"GtkLabel\" id=\"dst\">"
		"<property name=\"visible\" bind-source=\"src\" bind-property=\"visible\" bind-flags=\"sync-create|invert-boolean\"/>"
		"</object></child>"
		"</object></interface>";
	GtkBuilder *builder = gtk_builder_new_from_string(xml, -1);
	CHECK(builder != NULL);
	GtkWidget *root = GTK_WIDGET(gtk_builder_get_object(builder, "root"));
	GtkWidget *src = GTK_WIDGET(gtk_builder_get_object(builder, "src"));
	GtkWidget *dst = GTK_WIDGET(gtk_builder_get_object(builder, "dst"));
	CHECK(root && src && dst);
	CHECK(gtk_widget_get_visible(src));
	CHECK(!gtk_widget_get_visible(dst));
	gtk_widget_set_visible(src, FALSE);
	CHECK(gtk_widget_get_visible(dst));
	gtk_widget_set_visible(src, TRUE);
	CHECK(!gtk_widget_get_visible(dst));
	g_object_ref_sink(root);
	g_object_unref(root);
	g_object_unref(builder);
}

static void test_center_box_child_types(void)
{
	const char *xml =
		"<interface>"
		"<object class=\"GtkCenterBox\" id=\"root\">"
		"<child type=\"start\"><object class=\"GtkLabel\" id=\"start\">"
		"<property name=\"label\">start</property></object></child>"
		"<child type=\"center\"><object class=\"GtkLabel\" id=\"center\">"
		"<property name=\"label\">center</property></object></child>"
		"<child type=\"end\"><object class=\"GtkLabel\" id=\"end\">"
		"<property name=\"label\">end</property></object></child>"
		"</object></interface>";
	GtkBuilder *builder = gtk_builder_new_from_string(xml, -1);
	CHECK(builder != NULL);
	GtkWidget *root = GTK_WIDGET(gtk_builder_get_object(builder, "root"));
	GtkWidget *start = GTK_WIDGET(gtk_builder_get_object(builder, "start"));
	GtkWidget *center = GTK_WIDGET(gtk_builder_get_object(builder, "center"));
	GtkWidget *end = GTK_WIDGET(gtk_builder_get_object(builder, "end"));
	CHECK(root && start && center && end);
	CHECK(GTK_IS_CENTER_BOX(root));
	CHECK(gtk_center_box_get_start_widget(GTK_CENTER_BOX(root)) == start);
	CHECK(gtk_center_box_get_center_widget(GTK_CENTER_BOX(root)) == center);
	CHECK(gtk_center_box_get_end_widget(GTK_CENTER_BOX(root)) == end);
	CHECK(gtk_widget_get_parent(start) == root);
	CHECK(gtk_widget_get_parent(center) == root);
	CHECK(gtk_widget_get_parent(end) == root);
	g_object_ref_sink(root);
	g_object_unref(root);
	g_object_unref(builder);
}


static void test_i18n_accessibility_and_responses(void)
{
	const char *xml =
		"<interface>"
		"<object class=\"AdwAlertDialog\" id=\"alert\">"
		"<property name=\"heading\" translatable=\"yes\" context=\"test\">Are you sure?</property>"
		"<property name=\"default-response\">accept</property>"
		"<property name=\"close-response\">cancel</property>"
		"<responses>"
		"<response id=\"cancel\" translatable=\"yes\">Cancel</response>"
		"<response id=\"accept\" translatable=\"yes\" appearance=\"suggested\">OK</response>"
		"</responses>"
		"</object>"
		"<object class=\"GtkButton\" id=\"button\">"
		"<property name=\"label\" translatable=\"yes\" comments=\"button label\">Click</property>"
		"<accessibility>"
		"<property name=\"description\" translatable=\"yes\">A button</property>"
		"<relation name=\"labelled-by\">button</relation>"
		"<state name=\"checked\">true</state>"
		"</accessibility>"
		"</object>"
		"</interface>";
	GtkBuilder *builder = gtk_builder_new_from_string(xml, -1);
	CHECK(builder != NULL);
	AdwAlertDialog *alert = ADW_ALERT_DIALOG(gtk_builder_get_object(builder, "alert"));
	CHECK(alert != NULL);
	if (alert) {
		CHECK(g_strcmp0(adw_alert_dialog_get_heading(alert), "Are you sure?") == 0);
		CHECK(g_strcmp0(adw_alert_dialog_get_response_label(alert, "cancel"),
				"Cancel") == 0);
		CHECK(g_strcmp0(adw_alert_dialog_get_response_label(alert, "accept"),
				"OK") == 0);
		CHECK(adw_alert_dialog_get_response_appearance(alert, "accept") ==
		      ADW_RESPONSE_SUGGESTED);
		CHECK(adw_alert_dialog_get_response_appearance(alert, "cancel") ==
		      ADW_RESPONSE_DEFAULT);
		CHECK(g_strcmp0(adw_alert_dialog_get_default_response(alert), "accept") == 0);
	}
	GtkWidget *button = GTK_WIDGET(gtk_builder_get_object(builder, "button"));
	CHECK(button != NULL);
	if (button)
		CHECK(g_strcmp0(gtk_button_get_label(GTK_BUTTON(button)), "Click") == 0);
	g_object_unref(builder);
}

static void test_builder_widgets_and_attributes(void)
{
	const char *xml =
		"<interface>"
		"<object class=\"GtkBox\" id=\"box\">"
		"  <child><object class=\"GtkLabel\" id=\"title\">"
		"    <property name=\"label\">Bold title</property>"
		"    <attributes><attribute name=\"weight\" value=\"bold\"/>"
		"    <attribute name=\"style\" value=\"italic\"/></attributes>"
		"  </object></child>"
		"  <child><object class=\"GtkButton\" id=\"b1\"/></child>"
		"  <child><object class=\"GtkButton\" id=\"b2\"/></child>"
		"</object>"
		"<object class=\"GtkSizeGroup\" id=\"group\">"
		"  <property name=\"mode\">both</property>"
		"  <widgets><widget name=\"b1\"/><widget name=\"b2\"/></widgets>"
		"</object>"
		"</interface>";
	GtkBuilder *builder = gtk_builder_new_from_string(xml, -1);
	CHECK(builder != NULL);
	GtkWidget *label = GTK_WIDGET(gtk_builder_get_object(builder, "title"));
	CHECK(label != NULL && GTK_IS_LABEL(label));
	if (label) {
		GtkWidgetPrivate *priv = dtk_widget_get_priv(label);
		CHECK(priv->has_font_weight_override &&
		      priv->font_weight_override == 700);
		CHECK(priv->has_font_italic_override && priv->font_italic_override);
	}
	GtkSizeGroup *group = GTK_SIZE_GROUP(gtk_builder_get_object(builder, "group"));
	CHECK(group != NULL && GTK_IS_SIZE_GROUP(group));
	GtkWidget *b1 = GTK_WIDGET(gtk_builder_get_object(builder, "b1"));
	GtkWidget *b2 = GTK_WIDGET(gtk_builder_get_object(builder, "b2"));
	if (group) {
		GSList *widgets = gtk_size_group_get_widgets(group);
		CHECK(g_slist_length(widgets) == 2);
		CHECK(g_slist_find(widgets, b1) != NULL);
		CHECK(g_slist_find(widgets, b2) != NULL);
	}
	g_object_unref(builder);
}

static void test_widget_dispose_template(void)
{
	BuilderTestWidget *widget = g_object_new(builder_test_widget_get_type(), NULL);
	CHECK(gtk_widget_get_first_child(GTK_WIDGET(widget)) != NULL);
	CHECK(gtk_widget_get_template_child(GTK_WIDGET(widget), builder_test_widget_get_type(),
					    "title_label") != NULL);
	gtk_widget_dispose_template(GTK_WIDGET(widget), builder_test_widget_get_type());
	CHECK(gtk_widget_get_first_child(GTK_WIDGET(widget)) == NULL);
	CHECK(gtk_widget_get_template_child(GTK_WIDGET(widget), builder_test_widget_get_type(),
					    "title_label") == NULL);
	g_object_unref(widget);
}

int main(void)
{
	test_template_widget();
	test_widget_dispose_template();
	test_builder_widgets_and_attributes();
	test_center_box_child_types();
	test_builder_standalone();
	test_shortcuts_properties_and_stack();
	test_application_window_actions();
	test_application_window_registration();
	test_carousel_indicator_dots();
	test_builder_visibility_binding();
	test_i18n_accessibility_and_responses();
	if (failures) {
		fprintf(stderr, "%d failures\n", failures);
		return 1;
	}
	printf("builder OK\n");
	return 0;
}
