/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * Shared source-compatibility/runtime probe for the interaction/menu batch.
 * Compiled both against DTK public libgtk-4 (headless) and against real
 * upstream GTK 4.24 (host display; skips with exit 77 when unavailable).
 * Only upstream GTK 4.24 API is used unguarded; DTK-only extensions or
 * behaviours are guarded with #ifdef DTK_WIDGETS_COMPAT_DTK.
 */
#include <gtk/gtk.h>

#include <stdio.h>
#include <string.h>

static int failures;

#define CHECK(cond) \
	do { \
		if (!(cond)) { \
			fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
			failures++; \
		} \
	} while (0)

/* ------------------------------------------------------------------ */
/* Custom widget with class + property actions                         */
/* ------------------------------------------------------------------ */

typedef struct {
	GtkWidget parent_instance;
	int count;
	gboolean flag;
} TestActionWidget;

typedef struct {
	GtkWidgetClass parent_class;
} TestActionWidgetClass;

typedef struct {
	int dummy;
} TestActionWidgetPrivate;

GType test_action_widget_get_type(void);
G_DEFINE_TYPE_WITH_PRIVATE(TestActionWidget, test_action_widget, GTK_TYPE_WIDGET)

static int action_widget_last_count = -1;
static char *action_widget_last_param;

static void test_action_widget_activate(GtkWidget *widget, const char *action_name,
					GVariant *parameter)
{
	TestActionWidget *self = (TestActionWidget *)widget;
	(void)action_name;
	if (parameter && g_variant_is_of_type(parameter, G_VARIANT_TYPE_STRING)) {
		g_free(action_widget_last_param);
		action_widget_last_param = g_strdup(g_variant_get_string(parameter, NULL));
	}
	self->count += 10;
	action_widget_last_count = self->count;
}

static void test_action_widget_set_property(GObject *object, guint prop_id, const GValue *value,
					    GParamSpec *pspec)
{
	(void)pspec;
	TestActionWidget *self = (TestActionWidget *)object;
	if (prop_id == 1)
		self->count = g_value_get_int(value);
	else if (prop_id == 2)
		self->flag = g_value_get_boolean(value);
}

static void test_action_widget_get_property(GObject *object, guint prop_id, GValue *value,
					    GParamSpec *pspec)
{
	(void)pspec;
	TestActionWidget *self = (TestActionWidget *)object;
	if (prop_id == 1)
		g_value_set_int(value, self->count);
	else if (prop_id == 2)
		g_value_set_boolean(value, self->flag);
}

static void test_action_widget_class_init(TestActionWidgetClass *klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS(klass);
	GtkWidgetClass *widget_class = GTK_WIDGET_CLASS(klass);
	object_class->set_property = test_action_widget_set_property;
	object_class->get_property = test_action_widget_get_property;
	g_object_class_install_property(
		object_class, 1,
		g_param_spec_int("count", "Count", "Count", -1000, 1000, 0, G_PARAM_READWRITE));
	g_object_class_install_property(
		object_class, 2,
		g_param_spec_boolean("flag", "Flag", "Flag", FALSE, G_PARAM_READWRITE));
	gtk_widget_class_install_action(widget_class, "test.action", "s",
					test_action_widget_activate);
	gtk_widget_class_install_property_action(widget_class, "test.flag", "flag");
	gtk_widget_class_install_property_action(widget_class, "test.count", "count");
}

static void test_action_widget_init(TestActionWidget *self)
{
	self->count = 0;
	self->flag = FALSE;
}

/* ------------------------------------------------------------------ */
/* Event loop helper                                                   */
/* ------------------------------------------------------------------ */

static gboolean quit_loop_cb(gpointer data)
{
	g_main_loop_quit((GMainLoop *)data);
	return G_SOURCE_REMOVE;
}

static void run_main_loop_ms(guint ms)
{
	GMainLoop *loop = g_main_loop_new(NULL, FALSE);
	g_timeout_add(ms, quit_loop_cb, loop);
	g_main_loop_run(loop);
	g_main_loop_unref(loop);
}

/* ------------------------------------------------------------------ */
/* Widget helper APIs                                                  */
/* ------------------------------------------------------------------ */

static void test_widget_helpers(void)
{
	GtkWidget *box = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
	GtkWidget *a = gtk_label_new("aa");
	GtkWidget *b = gtk_label_new("bb");
	GtkWidget *c = gtk_label_new("cc");
	gtk_box_append(GTK_BOX(box), a);
	gtk_box_append(GTK_BOX(box), b);
	gtk_box_append(GTK_BOX(box), c);
	CHECK(gtk_widget_get_first_child(box) == a);
	CHECK(gtk_widget_get_last_child(box) == c);
	CHECK(gtk_widget_get_next_sibling(a) == b);
	CHECK(gtk_widget_get_prev_sibling(c) == b);
	CHECK(gtk_widget_get_next_sibling(c) == NULL);
	CHECK(gtk_widget_get_prev_sibling(a) == NULL);
	GtkWidget *d = gtk_label_new("dd");
	gtk_widget_insert_before(d, box, b);
	CHECK(gtk_widget_get_prev_sibling(b) == d);
	CHECK(gtk_widget_get_next_sibling(d) == b);
	CHECK(gtk_widget_get_parent(d) == box);
	gtk_widget_insert_after(d, box, c);
	CHECK(gtk_widget_get_last_child(box) == d);
	CHECK(gtk_widget_get_prev_sibling(d) == c);
	GtkWidget *e = gtk_label_new("ee");
	gtk_widget_insert_before(e, box, NULL);
	CHECK(gtk_widget_get_last_child(box) == e);
	gtk_widget_insert_after(e, box, NULL);
	CHECK(gtk_widget_get_first_child(box) == e);
	gtk_box_remove(GTK_BOX(box), d);
	gtk_box_remove(GTK_BOX(box), e);

	CHECK(gtk_widget_get_ancestor(a, GTK_TYPE_BOX) == box);
	CHECK(gtk_widget_get_ancestor(a, GTK_TYPE_WINDOW) == NULL);
	CHECK(gtk_widget_is_ancestor(a, box));
	CHECK(!gtk_widget_is_ancestor(box, a));
	CHECK(!gtk_widget_is_ancestor(a, a));

	/* child-visible API and independent visible flag. */
	CHECK(gtk_widget_get_child_visible(a));
	gtk_widget_set_child_visible(b, FALSE);
	CHECK(gtk_widget_get_visible(b));
	CHECK(!gtk_widget_get_child_visible(b));
	gtk_widget_set_child_visible(b, TRUE);
	CHECK(gtk_widget_get_child_visible(b));
#ifdef DTK_WIDGETS_COMPAT_DTK
	/* DTK additionally skips child_visible=FALSE in layout/measure. */
	int min_w = 0, nat_w = 0;
	gtk_widget_measure(box, GTK_ORIENTATION_HORIZONTAL, -1, &min_w, &nat_w, NULL, NULL);
	CHECK(nat_w == 52);
	gtk_widget_set_child_visible(b, FALSE);
	CHECK(!gtk_widget_should_layout(b));
	gtk_widget_measure(box, GTK_ORIENTATION_HORIZONTAL, -1, &min_w, &nat_w, NULL, NULL);
	CHECK(nat_w == 34);
	gtk_widget_set_child_visible(b, TRUE);
	g_object_set(b, "child-visible", TRUE, NULL);
	CHECK(gtk_widget_get_child_visible(b));
#endif

	CHECK(gtk_widget_get_overflow(a) == GTK_OVERFLOW_VISIBLE);
	gtk_widget_set_overflow(a, GTK_OVERFLOW_HIDDEN);
	CHECK(gtk_widget_get_overflow(a) == GTK_OVERFLOW_HIDDEN);
	gtk_widget_set_overflow(a, GTK_OVERFLOW_VISIBLE);

	gtk_widget_add_css_class(a, "one");
	gtk_widget_add_css_class(a, "two");
	char **classes = gtk_widget_get_css_classes(a);
	CHECK(classes != NULL && g_strv_length(classes) == 2);
	CHECK(g_strcmp0(classes[0], "one") == 0 && g_strcmp0(classes[1], "two") == 0);
	g_strfreev(classes);
	const char *new_classes[] = { "three", "four", NULL };
	gtk_widget_set_css_classes(a, new_classes);
	classes = gtk_widget_get_css_classes(a);
	CHECK(classes != NULL && g_strv_length(classes) == 2);
	CHECK(gtk_widget_has_css_class(a, "three"));
	CHECK(!gtk_widget_has_css_class(a, "one"));
	g_strfreev(classes);

	/* Direction: explicit and global default. */
	CHECK(gtk_widget_get_direction(box) == GTK_TEXT_DIR_LTR);
	gtk_widget_set_direction(box, GTK_TEXT_DIR_RTL);
	CHECK(gtk_widget_get_direction(box) == GTK_TEXT_DIR_RTL);
	gtk_widget_set_direction(box, GTK_TEXT_DIR_LTR);
	CHECK(gtk_widget_get_direction(box) == GTK_TEXT_DIR_LTR);

	/* Tooltips. */
	CHECK(!gtk_widget_get_has_tooltip(a));
	gtk_widget_set_tooltip_text(a, "Hello <world>");
	CHECK(gtk_widget_get_has_tooltip(a));
	CHECK(g_strcmp0(gtk_widget_get_tooltip_text(a), "Hello <world>") == 0);
	CHECK(gtk_widget_get_tooltip_markup(a) != NULL);
	CHECK(strstr(gtk_widget_get_tooltip_markup(a), "&lt;world&gt;") != NULL);
	gtk_widget_set_tooltip_markup(a, "<b>Bold</b>");
	CHECK(g_strcmp0(gtk_widget_get_tooltip_markup(a), "<b>Bold</b>") == 0);
	CHECK(g_strcmp0(gtk_widget_get_tooltip_text(a), "Bold") == 0);
	gtk_widget_set_has_tooltip(a, FALSE);
	CHECK(!gtk_widget_get_has_tooltip(a));
	gtk_widget_set_tooltip_text(a, NULL);
	CHECK(gtk_widget_get_tooltip_text(a) == NULL);
	CHECK(gtk_widget_get_tooltip_markup(a) == NULL);
	g_object_set(a, "tooltip-text", "Prop tip", NULL);
	CHECK(g_strcmp0(gtk_widget_get_tooltip_text(a), "Prop tip") == 0);
	CHECK(gtk_widget_get_has_tooltip(a));

	/* Cursor. */
	CHECK(gtk_widget_get_cursor(a) == NULL);
	gtk_widget_set_cursor_from_name(a, "pointer");
	GdkCursor *cursor = gtk_widget_get_cursor(a);
	CHECK(cursor != NULL);
	CHECK(g_strcmp0(gdk_cursor_get_name(cursor), "pointer") == 0);
	gtk_widget_set_cursor(a, NULL);
	CHECK(gtk_widget_get_cursor(a) == NULL);

	CHECK(gtk_widget_get_clipboard(a) != NULL);
	CHECK(gtk_widget_get_scale_factor(a) >= 1);

	/* Window + visibility + focus. */
	GtkWidget *window = gtk_window_new();
	gtk_window_set_default_size(GTK_WINDOW(window), 220, 140);
	GtkWidget *vbox = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
	GtkWidget *btn1 = gtk_button_new_with_label("One");
	GtkWidget *btn2 = gtk_button_new_with_label("Two");
	gtk_box_append(GTK_BOX(vbox), btn1);
	gtk_box_append(GTK_BOX(vbox), btn2);
	gtk_window_set_child(GTK_WINDOW(window), vbox);
	CHECK(gtk_widget_get_ancestor(btn1, GTK_TYPE_WINDOW) == window);
	CHECK(gtk_widget_is_ancestor(btn1, window));
	gtk_window_present(GTK_WINDOW(window));
	run_main_loop_ms(80);
	CHECK(gtk_widget_get_clipboard(btn1) != NULL);
	CHECK(gtk_widget_get_scale_factor(btn1) >= 1);
	CHECK(gtk_widget_get_visible(btn1));
	CHECK(gtk_widget_is_visible(btn1));
	gtk_widget_grab_focus(btn1);
	run_main_loop_ms(20);
	CHECK(gtk_widget_is_focus(btn1));
	CHECK(gtk_window_get_focus(GTK_WINDOW(window)) == btn1);
	CHECK(gtk_widget_get_focus_child(vbox) == btn1);
	CHECK(gtk_widget_is_focus(btn1));
	gtk_widget_grab_focus(btn2);
	CHECK(gtk_widget_is_focus(btn2));
	gtk_widget_set_visible(vbox, FALSE);
	CHECK(!gtk_widget_is_visible(btn1));
	gtk_widget_set_visible(vbox, TRUE);
	CHECK(gtk_widget_is_visible(btn1));
	gtk_window_destroy(GTK_WINDOW(window));

	/* Global default direction propagates into toplevel trees. */
	GtkWidget *win2 = gtk_window_new();
	GtkWidget *label2 = gtk_label_new("dir");
	gtk_window_set_child(GTK_WINDOW(win2), label2);
	gtk_widget_set_default_direction(GTK_TEXT_DIR_RTL);
	CHECK(gtk_widget_get_default_direction() == GTK_TEXT_DIR_RTL);
	CHECK(gtk_widget_get_direction(label2) == GTK_TEXT_DIR_RTL);
	CHECK((gtk_widget_get_state_flags(label2) & GTK_STATE_FLAG_DIR_RTL) != 0);
	gtk_widget_set_default_direction(GTK_TEXT_DIR_LTR);
	CHECK(gtk_widget_get_direction(label2) == GTK_TEXT_DIR_LTR);
	gtk_window_destroy(GTK_WINDOW(win2));

	(void)box;
}

/* ------------------------------------------------------------------ */
/* Tick callbacks                                                      */
/* ------------------------------------------------------------------ */

static int tick_calls;
static int tick_notify;
static gboolean tick_cb(GtkWidget *widget, GdkFrameClock *clock, gpointer data)
{
	(void)widget;
	(void)data;
	CHECK(clock != NULL);
	tick_calls++;
	return tick_calls < 2 ? G_SOURCE_CONTINUE : G_SOURCE_REMOVE;
}
static void tick_destroy_notify(gpointer data)
{
	(*(int *)data)++;
}

static void test_tick_callbacks(void)
{
	tick_calls = 0;
	tick_notify = 0;
	GtkWidget *window = gtk_window_new();
	gtk_window_set_default_size(GTK_WINDOW(window), 180, 100);
	GtkWidget *label = gtk_label_new("tick");
	gtk_window_set_child(GTK_WINDOW(window), label);
	guint id = gtk_widget_add_tick_callback(label, tick_cb, &tick_notify,
						tick_destroy_notify);
	CHECK(id != 0);
	gtk_window_present(GTK_WINDOW(window));
	run_main_loop_ms(120);
	CHECK(tick_calls >= 2);
	CHECK(tick_notify == 1);
	/* Removing an active callback calls its destroy notify immediately. */
	int remove_notify = 0;
	guint id2 = gtk_widget_add_tick_callback(label, tick_cb, &remove_notify,
						 tick_destroy_notify);
	CHECK(id2 != 0);
	gtk_widget_remove_tick_callback(label, id2);
	CHECK(remove_notify == 1);
	gtk_window_destroy(GTK_WINDOW(window));
}

/* ------------------------------------------------------------------ */
/* Actions                                                             */
/* ------------------------------------------------------------------ */

static int ping_count;
static void on_ping_activate(GSimpleAction *action, GVariant *parameter, gpointer data)
{
	(void)parameter;
	(void)data;
	ping_count++;
	g_simple_action_set_enabled(action, FALSE);
}

static char pick_state[16] = "a";
static void on_pick_activate(GSimpleAction *action, GVariant *parameter, gpointer data)
{
	(void)data;
	if (parameter) {
		g_simple_action_set_state(action, parameter);
		g_strlcpy(pick_state, g_variant_get_string(parameter, NULL), sizeof(pick_state));
	}
}

static int flag_count;
static void on_flag_activate(GSimpleAction *action, GVariant *parameter, gpointer data)
{
	(void)parameter;
	(void)data;
	flag_count++;
	GVariant *st = g_action_get_state(G_ACTION(action));
	gboolean v = st && g_variant_get_boolean(st);
	if (st)
		g_variant_unref(st);
	g_simple_action_set_state(action, g_variant_new_boolean(!v));
}

static void test_actions(void)
{
	ping_count = 0;
	flag_count = 0;
	g_strlcpy(pick_state, "a", sizeof(pick_state));
	g_free(action_widget_last_param);
	action_widget_last_param = NULL;
	action_widget_last_count = -1;

	GSimpleActionGroup *group = g_simple_action_group_new();
	GSimpleAction *ping = g_simple_action_new("ping", NULL);
	g_signal_connect(ping, "activate", G_CALLBACK(on_ping_activate), NULL);
	g_action_map_add_action(G_ACTION_MAP(group), G_ACTION(ping));
	GSimpleAction *pick = g_simple_action_new_stateful("pick", G_VARIANT_TYPE_STRING,
							   g_variant_new_string("a"));
	g_signal_connect(pick, "activate", G_CALLBACK(on_pick_activate), NULL);
	g_action_map_add_action(G_ACTION_MAP(group), G_ACTION(pick));
	g_object_unref(pick);
	GSimpleAction *flag = g_simple_action_new_stateful("flag", NULL,
							   g_variant_new_boolean(FALSE));
	g_signal_connect(flag, "activate", G_CALLBACK(on_flag_activate), NULL);
	g_action_map_add_action(G_ACTION_MAP(group), G_ACTION(flag));

	GtkWidget *window = gtk_window_new();
	gtk_window_set_default_size(GTK_WINDOW(window), 240, 220);
	GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
	gtk_window_set_child(GTK_WINDOW(window), box);
	gtk_widget_insert_action_group(box, "test", G_ACTION_GROUP(group));
	gtk_window_present(GTK_WINDOW(window));
	run_main_loop_ms(80);

	CHECK(gtk_widget_activate_action(box, "test.ping", NULL));
	CHECK(ping_count == 1);
	CHECK(!gtk_widget_activate_action(box, "test.missing", NULL));
	GAction *looked = g_action_map_lookup_action(G_ACTION_MAP(group), "ping");
	CHECK(looked != NULL);
	g_simple_action_set_enabled(G_SIMPLE_ACTION(looked), TRUE);

	GtkWidget *btn = gtk_button_new_with_label("Ping");
	gtk_box_append(GTK_BOX(box), btn);
	gtk_actionable_set_action_name(GTK_ACTIONABLE(btn), "test.ping");
	CHECK(g_strcmp0(gtk_actionable_get_action_name(GTK_ACTIONABLE(btn)), "test.ping") == 0);
	CHECK(gtk_widget_is_sensitive(btn));
	g_signal_emit_by_name(btn, "clicked");
	CHECK(ping_count == 2);
	CHECK(!gtk_widget_is_sensitive(btn));
	g_simple_action_set_enabled(G_SIMPLE_ACTION(looked), TRUE);
	CHECK(gtk_widget_is_sensitive(btn));
	g_signal_emit_by_name(btn, "clicked");
	CHECK(ping_count == 3);
	g_simple_action_set_enabled(G_SIMPLE_ACTION(looked), TRUE);

	GtkWidget *check_a = gtk_check_button_new_with_label("A");
	GtkWidget *check_b = gtk_check_button_new_with_label("B");
	gtk_box_append(GTK_BOX(box), check_a);
	gtk_box_append(GTK_BOX(box), check_b);
	gtk_actionable_set_action_target(GTK_ACTIONABLE(check_a), "s", "a");
	gtk_actionable_set_action_name(GTK_ACTIONABLE(check_a), "test.pick");
	gtk_actionable_set_action_target(GTK_ACTIONABLE(check_b), "s", "b");
	gtk_actionable_set_action_name(GTK_ACTIONABLE(check_b), "test.pick");
	CHECK(gtk_check_button_get_active(GTK_CHECK_BUTTON(check_a)));
	CHECK(!gtk_check_button_get_active(GTK_CHECK_BUTTON(check_b)));
	GVariant *target = gtk_actionable_get_action_target_value(GTK_ACTIONABLE(check_b));
	CHECK(target != NULL && g_variant_is_of_type(target, G_VARIANT_TYPE_STRING));
	CHECK(g_strcmp0(g_variant_get_string(target, NULL), "b") == 0);
	CHECK(gtk_widget_activate(check_b));
	CHECK(g_strcmp0(pick_state, "b") == 0);
	CHECK(!gtk_check_button_get_active(GTK_CHECK_BUTTON(check_a)));
	CHECK(gtk_check_button_get_active(GTK_CHECK_BUTTON(check_b)));
	gtk_actionable_set_detailed_action_name(GTK_ACTIONABLE(check_a), "test.pick('a')");
	target = gtk_actionable_get_action_target_value(GTK_ACTIONABLE(check_a));
	CHECK(target != NULL && g_strcmp0(g_variant_get_string(target, NULL), "a") == 0);
	CHECK(gtk_widget_activate(check_a));
	CHECK(g_strcmp0(pick_state, "a") == 0);
	CHECK(gtk_check_button_get_active(GTK_CHECK_BUTTON(check_a)));

	GtkWidget *toggle = gtk_toggle_button_new_with_label("Flag");
	gtk_box_append(GTK_BOX(box), toggle);
	gtk_actionable_set_action_name(GTK_ACTIONABLE(toggle), "test.flag");
	CHECK(!gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(toggle)));
	g_signal_emit_by_name(toggle, "clicked");
	CHECK(flag_count == 1);
	CHECK(gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(toggle)));
	g_signal_emit_by_name(toggle, "clicked");
	CHECK(flag_count == 2);
	CHECK(!gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(toggle)));

	/* Class and property actions. */
	TestActionWidget *custom = g_object_new(test_action_widget_get_type(), NULL);
	gtk_widget_set_parent(GTK_WIDGET(custom), box);
	GtkWidgetClass *test_klass =
		GTK_WIDGET_CLASS(g_type_class_ref(test_action_widget_get_type()));
	GType owner = 0;
	const char *aname = NULL;
	const GVariantType *ptype = NULL;
	const char *prop = NULL;
	gboolean found_action = FALSE, found_flag = FALSE, found_count = FALSE;
	for (guint i = 0; i < 16; i++) {
		if (!gtk_widget_class_query_action(test_klass, i, &owner, &aname, &ptype,
						   &prop))
			break;
		CHECK(owner == test_action_widget_get_type());
		if (g_strcmp0(aname, "test.action") == 0) {
			found_action = TRUE;
			CHECK(ptype != NULL &&
			      g_variant_type_equal(ptype, G_VARIANT_TYPE_STRING));
			CHECK(prop == NULL);
		} else if (g_strcmp0(aname, "test.flag") == 0) {
			found_flag = TRUE;
			CHECK(g_strcmp0(prop, "flag") == 0);
			CHECK(ptype == NULL);
		} else if (g_strcmp0(aname, "test.count") == 0) {
			found_count = TRUE;
			CHECK(g_strcmp0(prop, "count") == 0);
		}
	}
	CHECK(found_action && found_flag && found_count);
	CHECK(gtk_widget_activate_action(GTK_WIDGET(custom), "test.action", "s", "hello"));
	CHECK(action_widget_last_count == 10);
	CHECK(g_strcmp0(action_widget_last_param, "hello") == 0);
	CHECK(gtk_widget_activate_action(GTK_WIDGET(custom), "test.flag", NULL));
	gboolean fv = FALSE;
	g_object_get(custom, "flag", &fv, NULL);
	CHECK(fv);
	CHECK(gtk_widget_activate_action(GTK_WIDGET(custom), "test.flag", NULL));
	g_object_get(custom, "flag", &fv, NULL);
	CHECK(!fv);
	CHECK(gtk_widget_activate_action(GTK_WIDGET(custom), "test.count", "i", 7));
	int cv = 0;
	g_object_get(custom, "count", &cv, NULL);
	CHECK(cv == 7);
	gtk_widget_action_set_enabled(GTK_WIDGET(custom), "test.action", FALSE);
	CHECK(gtk_widget_activate_action(GTK_WIDGET(custom), "test.action", "s", "blocked"));
	CHECK(custom->count == 7);
	gtk_widget_action_set_enabled(GTK_WIDGET(custom), "test.action", TRUE);
	CHECK(gtk_widget_activate_action(GTK_WIDGET(custom), "test.action", "s", "again"));
	CHECK(custom->count == 17);

	GtkWidget *class_btn = gtk_button_new_with_label("Class");
	gtk_widget_set_parent(class_btn, GTK_WIDGET(custom));
	gtk_actionable_set_action_target(GTK_ACTIONABLE(class_btn), "s", "via-button");
	gtk_actionable_set_action_name(GTK_ACTIONABLE(class_btn), "test.action");
	CHECK(gtk_widget_is_sensitive(class_btn));
	g_signal_emit_by_name(class_btn, "clicked");
	CHECK(action_widget_last_param &&
	      strncmp(action_widget_last_param, "via-button", 10) == 0);
	gtk_widget_action_set_enabled(GTK_WIDGET(custom), "test.action", FALSE);
	CHECK(!gtk_widget_is_sensitive(class_btn));
	gtk_widget_action_set_enabled(GTK_WIDGET(custom), "test.action", TRUE);
	CHECK(gtk_widget_is_sensitive(class_btn));
	gtk_widget_unparent(class_btn);

	CHECK(gtk_widget_activate_action(box, "test.pick", "s", "b"));
	CHECK(g_strcmp0(pick_state, "b") == 0);

	gtk_window_destroy(GTK_WINDOW(window));
	g_object_unref(ping);
	g_object_unref(flag);
	g_object_unref(group);
}

/* ------------------------------------------------------------------ */
/* Popover / PopoverMenu / MenuButton / PopoverBin                     */
/* ------------------------------------------------------------------ */

static int popover_closed_count;
static void on_popover_closed(GtkPopover *popover, gpointer data)
{
	(void)popover;
	(void)data;
	popover_closed_count++;
}

static GtkWidget *find_model_button(GtkWidget *root, const char *text)
{
	if (!root || !gtk_widget_get_visible(root))
		return NULL;
	if (g_strcmp0(G_OBJECT_TYPE_NAME(root), "GtkModelButton") == 0) {
		char *t = NULL;
		g_object_get(root, "text", &t, NULL);
		gboolean match = g_strcmp0(t, text) == 0;
		g_free(t);
		if (match)
			return root;
	}
	for (GtkWidget *child = gtk_widget_get_first_child(root); child;
	     child = gtk_widget_get_next_sibling(child)) {
		GtkWidget *res = find_model_button(child, text);
		if (res)
			return res;
	}
	return NULL;
}

static GtkWidget *compat_find_label_text(GtkWidget *root, const char *text)
{
	if (!root)
		return NULL;
	if (GTK_IS_LABEL(root) &&
	    g_strcmp0(gtk_label_get_text(GTK_LABEL(root)), text) == 0)
		return root;
	for (GtkWidget *child = gtk_widget_get_first_child(root); child;
	     child = gtk_widget_get_next_sibling(child)) {
		GtkWidget *res = compat_find_label_text(child, text);
		if (res)
			return res;
	}
	return NULL;
}

static void collect_by_css_name(GtkWidget *root, const char *css_name, GPtrArray *out)
{
	if (!root)
		return;
	if (g_strcmp0(gtk_widget_get_css_name(root), css_name) == 0)
		g_ptr_array_add(out, root);
	for (GtkWidget *child = gtk_widget_get_first_child(root); child;
	     child = gtk_widget_get_next_sibling(child))
		collect_by_css_name(child, css_name, out);
}

static int menu_ping_count;
static void on_menu_ping(GSimpleAction *action, GVariant *parameter, gpointer data)
{
	(void)action;
	(void)parameter;
	(void)data;
	menu_ping_count++;
}
static void test_popover_and_menu(void)
{
	popover_closed_count = 0;
	menu_ping_count = 0;

	GSimpleActionGroup *group = g_simple_action_group_new();
	GSimpleAction *ping = g_simple_action_new("ping", NULL);
	g_signal_connect(ping, "activate", G_CALLBACK(on_menu_ping), NULL);
	g_action_map_add_action(G_ACTION_MAP(group), G_ACTION(ping));
	GSimpleAction *flag = g_simple_action_new_stateful("flag", NULL,
							   g_variant_new_boolean(FALSE));
	g_action_map_add_action(G_ACTION_MAP(group), G_ACTION(flag));
	g_object_unref(flag);
	GSimpleAction *pick = g_simple_action_new_stateful("pick", G_VARIANT_TYPE_STRING,
							   g_variant_new_string("a"));
	g_action_map_add_action(G_ACTION_MAP(group), G_ACTION(pick));
	g_object_unref(pick);
	GSimpleAction *disabled = g_simple_action_new("disabled", NULL);
	g_simple_action_set_enabled(disabled, FALSE);
	g_action_map_add_action(G_ACTION_MAP(group), G_ACTION(disabled));
	g_object_unref(disabled);

	GtkWidget *window = gtk_window_new();
	gtk_window_set_default_size(GTK_WINDOW(window), 320, 420);
	GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
	gtk_window_set_child(GTK_WINDOW(window), box);
	gtk_widget_insert_action_group(box, "test", G_ACTION_GROUP(group));
	GtkWidget *anchor = gtk_button_new_with_label("Anchor");
	gtk_box_append(GTK_BOX(box), anchor);
	gtk_window_present(GTK_WINDOW(window));
	run_main_loop_ms(80);

	/* Plain popover lifecycle/properties. */
	GtkWidget *popover = gtk_popover_new();
	GtkWidget *content = gtk_box_new(GTK_ORIENTATION_VERTICAL, 2);
	GtkWidget *inside = gtk_button_new_with_label("Inside");
	gtk_box_append(GTK_BOX(content), inside);
	gtk_popover_set_child(GTK_POPOVER(popover), content);
	CHECK(gtk_popover_get_child(GTK_POPOVER(popover)) == content);
	g_signal_connect(popover, "closed", G_CALLBACK(on_popover_closed), NULL);
	GdkRectangle rect = { 1, 2, 40, 20 };
	gtk_popover_set_pointing_to(GTK_POPOVER(popover), &rect);
	GdkRectangle out = { 0 };
	CHECK(gtk_popover_get_pointing_to(GTK_POPOVER(popover), &out));
	CHECK(out.x == 1 && out.y == 2 && out.width == 40 && out.height == 20);
	gtk_popover_set_pointing_to(GTK_POPOVER(popover), NULL);
	CHECK(!gtk_popover_get_pointing_to(GTK_POPOVER(popover), &out));
	gtk_popover_set_position(GTK_POPOVER(popover), GTK_POS_TOP);
	CHECK(gtk_popover_get_position(GTK_POPOVER(popover)) == GTK_POS_TOP);
	gtk_popover_set_position(GTK_POPOVER(popover), GTK_POS_BOTTOM);
	gtk_popover_set_autohide(GTK_POPOVER(popover), TRUE);
	CHECK(gtk_popover_get_autohide(GTK_POPOVER(popover)));
	gtk_popover_set_has_arrow(GTK_POPOVER(popover), FALSE);
	CHECK(!gtk_popover_get_has_arrow(GTK_POPOVER(popover)));
	gtk_popover_set_mnemonics_visible(GTK_POPOVER(popover), TRUE);
	CHECK(gtk_popover_get_mnemonics_visible(GTK_POPOVER(popover)));
	gtk_popover_set_offset(GTK_POPOVER(popover), 2, 3);
	int ox = 0, oy = 0;
	gtk_popover_get_offset(GTK_POPOVER(popover), &ox, &oy);
	CHECK(ox == 2 && oy == 3);
	gtk_popover_set_offset(GTK_POPOVER(popover), 0, 0);
	gtk_popover_set_cascade_popdown(GTK_POPOVER(popover), TRUE);
	CHECK(gtk_popover_get_cascade_popdown(GTK_POPOVER(popover)));
	gtk_popover_set_cascade_popdown(GTK_POPOVER(popover), FALSE);
	gtk_popover_set_default_widget(GTK_POPOVER(popover), inside);

	g_object_ref_sink(popover);
	gtk_widget_set_parent(popover, anchor);
	CHECK(gtk_widget_get_parent(popover) == anchor);
	CHECK(gtk_widget_get_first_child(anchor) != popover);
	gtk_popover_popup(GTK_POPOVER(popover));
	run_main_loop_ms(80);
	CHECK(gtk_widget_get_visible(popover));
#ifdef DTK_WIDGETS_COMPAT_DTK
	graphene_rect_t pb;
	CHECK(gtk_widget_compute_bounds(popover, window, &pb));
	CHECK(pb.size.width > 0 && pb.size.height > 0);
#endif
	gtk_popover_popdown(GTK_POPOVER(popover));
	CHECK(!gtk_widget_get_visible(popover));
	CHECK(popover_closed_count == 1);
	gtk_popover_set_autohide(GTK_POPOVER(popover), FALSE);
	CHECK(!gtk_popover_get_autohide(GTK_POPOVER(popover)));
	gtk_popover_popup(GTK_POPOVER(popover));
	run_main_loop_ms(40);
	CHECK(gtk_widget_get_visible(popover));
	gtk_popover_popdown(GTK_POPOVER(popover));
	CHECK(popover_closed_count == 2);
	gtk_widget_unparent(popover);
	g_object_unref(popover);

	/* Menu model. */
	GMenu *menu = g_menu_new();
	GMenu *s1 = g_menu_new();
	GMenuItem *it = g_menu_item_new("Ping", "test.ping");
	g_menu_append_item(s1, it);
	g_object_unref(it);
	GMenuItem *fit = g_menu_item_new("Flag", NULL);
	g_menu_item_set_action_and_target_value(fit, "test.flag", NULL);
	g_menu_item_set_attribute(fit, "accel", "s", "Ctrl+F");
	g_menu_append_item(s1, fit);
	g_object_unref(fit);
	g_menu_append_section(menu, NULL, G_MENU_MODEL(s1));
	g_object_unref(s1);
	GMenu *s2 = g_menu_new();
	GMenuItem *pa = g_menu_item_new("Pick A", NULL);
	g_menu_item_set_action_and_target_value(pa, "test.pick", g_variant_new_string("a"));
	g_menu_append_item(s2, pa);
	g_object_unref(pa);
	GMenuItem *pb_item = g_menu_item_new("Pick B", NULL);
	g_menu_item_set_action_and_target_value(pb_item, "test.pick", g_variant_new_string("b"));
	g_menu_append_item(s2, pb_item);
	g_object_unref(pb_item);
	GMenuItem *hid = g_menu_item_new("Hidden Disabled", NULL);
	g_menu_item_set_action_and_target_value(hid, "test.disabled", NULL);
	g_menu_item_set_attribute(hid, "hidden-when", "s", "action-disabled");
	g_menu_append_item(s2, hid);
	g_object_unref(hid);
	GMenuItem *miss = g_menu_item_new("Hidden Missing", NULL);
	g_menu_item_set_action_and_target_value(miss, "test.missing", NULL);
	g_menu_item_set_attribute(miss, "hidden-when", "s", "action-missing");
	g_menu_append_item(s2, miss);
	g_object_unref(miss);
	g_menu_append_section(menu, NULL, G_MENU_MODEL(s2));
	g_object_unref(s2);
	GtkWidget *menubutton = gtk_menu_button_new();
	CHECK(g_strcmp0(gtk_widget_get_css_name(menubutton), "menubutton") == 0);
	gtk_menu_button_set_label(GTK_MENU_BUTTON(menubutton), "Menu");
	CHECK(g_strcmp0(gtk_menu_button_get_label(GTK_MENU_BUTTON(menubutton)), "Menu") == 0);
	gtk_menu_button_set_icon_name(GTK_MENU_BUTTON(menubutton), "open-menu-symbolic");
	CHECK(g_strcmp0(gtk_menu_button_get_icon_name(GTK_MENU_BUTTON(menubutton)),
			"open-menu-symbolic") == 0);
	CHECK(gtk_menu_button_get_label(GTK_MENU_BUTTON(menubutton)) == NULL);
	gtk_menu_button_set_direction(GTK_MENU_BUTTON(menubutton), GTK_ARROW_UP);
	CHECK(gtk_menu_button_get_direction(GTK_MENU_BUTTON(menubutton)) == GTK_ARROW_UP);
	gtk_menu_button_set_direction(GTK_MENU_BUTTON(menubutton), GTK_ARROW_DOWN);
	gtk_menu_button_set_always_show_arrow(GTK_MENU_BUTTON(menubutton), TRUE);
	CHECK(gtk_menu_button_get_always_show_arrow(GTK_MENU_BUTTON(menubutton)));
	gtk_menu_button_set_use_underline(GTK_MENU_BUTTON(menubutton), TRUE);
	CHECK(gtk_menu_button_get_use_underline(GTK_MENU_BUTTON(menubutton)));
	gtk_menu_button_set_has_frame(GTK_MENU_BUTTON(menubutton), FALSE);
	CHECK(!gtk_menu_button_get_has_frame(GTK_MENU_BUTTON(menubutton)));
	gtk_menu_button_set_has_frame(GTK_MENU_BUTTON(menubutton), TRUE);
	gtk_menu_button_set_primary(GTK_MENU_BUTTON(menubutton), TRUE);
	CHECK(gtk_menu_button_get_primary(GTK_MENU_BUTTON(menubutton)));
	gtk_menu_button_set_primary(GTK_MENU_BUTTON(menubutton), FALSE);
	gtk_menu_button_set_can_shrink(GTK_MENU_BUTTON(menubutton), TRUE);
	CHECK(gtk_menu_button_get_can_shrink(GTK_MENU_BUTTON(menubutton)));
	gtk_menu_button_set_can_shrink(GTK_MENU_BUTTON(menubutton), FALSE);
	GtkWidget *custom_child = gtk_label_new("Custom");
	gtk_menu_button_set_child(GTK_MENU_BUTTON(menubutton), custom_child);
	CHECK(gtk_menu_button_get_child(GTK_MENU_BUTTON(menubutton)) == custom_child);
	gtk_menu_button_set_child(GTK_MENU_BUTTON(menubutton), NULL);
	gtk_menu_button_set_label(GTK_MENU_BUTTON(menubutton), "Menu");
	gtk_box_append(GTK_BOX(box), menubutton);
	gtk_menu_button_set_menu_model(GTK_MENU_BUTTON(menubutton), G_MENU_MODEL(menu));
	CHECK(gtk_menu_button_get_menu_model(GTK_MENU_BUTTON(menubutton)) == G_MENU_MODEL(menu));
	GtkPopover *mpop = gtk_menu_button_get_popover(GTK_MENU_BUTTON(menubutton));
	CHECK(mpop != NULL && GTK_IS_POPOVER_MENU(mpop));
	GtkWidget *popover_widget = GTK_WIDGET(mpop);

	gtk_menu_button_popup(GTK_MENU_BUTTON(menubutton));
	run_main_loop_ms(100);
	CHECK(gtk_widget_get_visible(popover_widget));
	CHECK(gtk_menu_button_get_active(GTK_MENU_BUTTON(menubutton)));
	GPtrArray *seps = g_ptr_array_new();
	collect_by_css_name(popover_widget, "separator", seps);
	CHECK(seps->len >= 1);
	g_ptr_array_free(seps, TRUE);
	CHECK(find_model_button(popover_widget, "Hidden Disabled") == NULL);
	CHECK(find_model_button(popover_widget, "Hidden Missing") == NULL);
	GtkWidget *flag_btn = find_model_button(popover_widget, "Flag");
	CHECK(flag_btn != NULL);
	int role = -1;
	gboolean active = FALSE;
	g_object_get(flag_btn, "role", &role, "active", &active, NULL);
	CHECK(role == 1 && !active);
	char *accel = NULL;
	g_object_get(flag_btn, "accel", &accel, NULL);
	CHECK(g_strcmp0(accel, "Ctrl+F") == 0);
	g_free(accel);
	g_simple_action_set_state(flag, g_variant_new_boolean(TRUE));
	g_object_get(flag_btn, "active", &active, NULL);
	CHECK(active);
	GtkWidget *pick_a = find_model_button(popover_widget, "Pick A");
	GtkWidget *pick_b = find_model_button(popover_widget, "Pick B");
	CHECK(pick_a && pick_b);
	gboolean active_a = FALSE, active_b = FALSE;
	g_object_get(pick_a, "role", &role, "active", &active_a, NULL);
	CHECK(role == 2 && active_a);
	g_object_get(pick_b, "role", &role, "active", &active_b, NULL);
	CHECK(role == 2 && !active_b);
	g_simple_action_set_state(pick, g_variant_new_string("b"));
	g_object_get(pick_b, "active", &active_b, NULL);
	CHECK(active_b);
	GtkWidget *ping_btn = find_model_button(popover_widget, "Ping");
	CHECK(ping_btn != NULL);
	g_signal_emit_by_name(ping_btn, "clicked");
	run_main_loop_ms(40);
	CHECK(menu_ping_count == 1);
	CHECK(!gtk_widget_get_visible(popover_widget));
	CHECK(!gtk_menu_button_get_active(GTK_MENU_BUTTON(menubutton)));

	/* Model items-changed content rebuild. */
	gtk_menu_button_popdown(GTK_MENU_BUTTON(menubutton));
	gtk_menu_button_popup(GTK_MENU_BUTTON(menubutton));
	run_main_loop_ms(60);
	CHECK(gtk_widget_get_visible(popover_widget));
	GMenuItem *late = g_menu_item_new("Late", "test.ping");
	g_menu_append_item(s1, late);
	g_object_unref(late);
	run_main_loop_ms(80);
	CHECK(find_model_button(popover_widget, "Late") != NULL);
	gtk_menu_button_popdown(GTK_MENU_BUTTON(menubutton));

	/* PopoverBin API. */
	GtkWidget *bin = gtk_popover_bin_new();
	CHECK(g_strcmp0(gtk_widget_get_css_name(bin), "popoverbin") == 0);
	GtkWidget *binchild = gtk_label_new("bin");
	gtk_popover_bin_set_child(GTK_POPOVER_BIN(bin), binchild);
	CHECK(gtk_popover_bin_get_child(GTK_POPOVER_BIN(bin)) == binchild);
	gtk_popover_bin_set_handle_input(GTK_POPOVER_BIN(bin), TRUE);
	CHECK(gtk_popover_bin_get_handle_input(GTK_POPOVER_BIN(bin)));
	GtkWidget *custom_pop = gtk_popover_new();
	gtk_popover_bin_set_popover(GTK_POPOVER_BIN(bin), custom_pop);
	CHECK(gtk_popover_bin_get_popover(GTK_POPOVER_BIN(bin)) == custom_pop);
	gtk_box_append(GTK_BOX(box), bin);
	run_main_loop_ms(40);
	gtk_popover_bin_popup(GTK_POPOVER_BIN(bin));
	run_main_loop_ms(60);
	CHECK(gtk_widget_get_visible(custom_pop));
	gtk_popover_bin_popdown(GTK_POPOVER_BIN(bin));
	CHECK(!gtk_widget_get_visible(custom_pop));

	/* Explicit NESTED flags and builder custom children. */
	GtkWidget *nested = gtk_popover_menu_new_from_model_full(G_MENU_MODEL(menu),
								 GTK_POPOVER_MENU_NESTED);
	CHECK(nested != NULL && GTK_IS_POPOVER_MENU(nested));
	CHECK(gtk_popover_menu_get_flags(GTK_POPOVER_MENU(nested)) == GTK_POPOVER_MENU_NESTED);
	if (g_object_is_floating(nested))
		g_object_ref_sink(nested);
	gtk_widget_set_visible(nested, FALSE);
	g_object_unref(nested);
	const char *xml =
		"<interface>"
		"  <menu id=\"cm\">"
		"    <section><item><attribute name=\"custom\">slot</attribute></item></section>"
		"    <section><item><attribute name=\"label\">Regular</attribute>"
		"      <attribute name=\"action\">test.ping</attribute></item></section>"
		"  </menu>"
		"  <object class=\"GtkPopoverMenu\" id=\"pm\">"
		"    <property name=\"menu-model\">cm</property>"
		"    <child type=\"slot\">"
		"      <object class=\"GtkLabel\" id=\"cl\">"
		"        <property name=\"label\">custom-label</property>"
		"      </object>"
		"    </child>"
		"  </object>"
		"</interface>";
	GtkBuilder *builder = gtk_builder_new();
	GError *error = NULL;
	CHECK(gtk_builder_add_from_string(builder, xml, -1, &error));
	if (error)
		g_clear_error(&error);
	else {
		GtkWidget *pm = GTK_WIDGET(gtk_builder_get_object(builder, "pm"));
		GtkWidget *cl = GTK_WIDGET(gtk_builder_get_object(builder, "cl"));
		CHECK(pm != NULL && cl != NULL);
		if (pm) {
			gtk_widget_set_visible(pm, TRUE);
			CHECK(find_model_button(pm, "Regular") != NULL);
			CHECK(compat_find_label_text(pm, "custom-label") == cl);
			gtk_widget_set_visible(pm, FALSE);
		}
	}
	g_object_unref(builder);

	gtk_menu_button_set_menu_model(GTK_MENU_BUTTON(menubutton), NULL);
	CHECK(gtk_menu_button_get_menu_model(GTK_MENU_BUTTON(menubutton)) == NULL);
	CHECK(gtk_menu_button_get_popover(GTK_MENU_BUTTON(menubutton)) == NULL);
	gtk_window_destroy(GTK_WINDOW(window));
	g_object_unref(menu);
	g_object_unref(ping);
	g_object_unref(group);
}

int main(void)
{
	if (!gtk_init_check())
		return 77; /* no display: meson reports SKIP */
	test_widget_helpers();
	test_tick_callbacks();
	test_actions();
	test_popover_and_menu();
	if (failures) {
		fprintf(stderr, "compat-popover-actions: %d failure(s)\n", failures);
		return 1;
	}
	printf("compat-popover-actions: all checks passed\n");
	return 0;
}
