/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * Behavioral tests for the GTK interaction/menu foundation:
 * GtkWidget helpers (children/siblings/child-visible/tooltips/cursor/
 * direction/scale/clipboard/tick callbacks/focus), GtkActionable, widget
 * actions, class/property actions, GtkPopover, GtkPopoverMenu,
 * GtkModelButton roles, GtkMenuButton and GtkPopoverBin.
 */
#include <gtk/gtk.h>
#include <gdk/gdkheadless.h>
#include "gdk-private.h"

#include <math.h>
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

#define KEY_Escape 0xff1b
#define KEY_Return 0xff0d
#define KEY_Tab 0xff09
#define KEY_Up 0xff52
#define KEY_Down 0xff54
#define KEY_space 0x020

static guint32 pixel_at(GdkSurface *surface, int x, int y)
{
	const guint8 *pixels = NULL;
	int w = 0, h = 0, stride = 0;
	if (!gdk_headless_surface_get_pixels(surface, &pixels, &w, &h, &stride))
		return 0;
	if (x < 0 || y < 0 || x >= w || y >= h)
		return 0;
	return *(const guint32 *)(const void *)(pixels + (gsize)y * stride + (gsize)x * 4);
}

static void present_window(GtkWidget *window, GdkSurface **out_surface)
{
	gtk_window_present(GTK_WINDOW(window));
	GdkSurface *surface = gtk_native_get_surface(GTK_NATIVE(window));
	GdkDisplay *display = gdk_surface_get_display(surface);
	gdk_display_sync(display);
	if (out_surface)
		*out_surface = surface;
}

static void click_at(GtkWidget *window, GdkSurface *surface, double x, double y)
{
	(void)window;
	gdk_headless_inject_pointer_motion(surface, x, y);
	gdk_headless_inject_pointer_button(surface, GDK_BUTTON_PRIMARY, TRUE);
	gdk_headless_inject_pointer_button(surface, GDK_BUTTON_PRIMARY, FALSE);
	gdk_display_sync(gdk_surface_get_display(surface));
}

static gboolean bounds_center(GtkWidget *widget, GtkWidget *target, double *x, double *y)
{
	graphene_rect_t b;
	if (!gtk_widget_compute_bounds(widget, target, &b))
		return FALSE;
	if (x)
		*x = b.origin.x + b.size.width * 0.5;
	if (y)
		*y = b.origin.y + b.size.height * 0.5;
	return TRUE;
}

static void destroy_widget(GtkWidget *widget)
{
	if (!widget)
		return;
	if (g_object_is_floating(widget)) {
		g_object_ref_sink(widget);
		g_object_unref(widget);
	} else {
		g_object_unref(widget);
	}
}

/* ------------------------------------------------------------------ */
/* Custom widget with class/property actions (also used by compat)     */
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
	switch (prop_id) {
	case 1:
		self->count = g_value_get_int(value);
		break;
	case 2:
		self->flag = g_value_get_boolean(value);
		break;
	default:
		break;
	}
}

static void test_action_widget_get_property(GObject *object, guint prop_id, GValue *value,
					    GParamSpec *pspec)
{
	(void)pspec;
	TestActionWidget *self = (TestActionWidget *)object;
	switch (prop_id) {
	case 1:
		g_value_set_int(value, self->count);
		break;
	case 2:
		g_value_set_boolean(value, self->flag);
		break;
	default:
		break;
	}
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
/* Widget helpers                                                      */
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
	CHECK(gtk_widget_get_next_sibling(box) == NULL);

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
	CHECK(gtk_widget_get_prev_sibling(e) == d);
	gtk_widget_insert_after(e, box, NULL);
	CHECK(gtk_widget_get_first_child(box) == e);
	CHECK(gtk_widget_get_next_sibling(e) == a);
	gtk_box_remove(GTK_BOX(box), d);
	gtk_box_remove(GTK_BOX(box), e);

	CHECK(gtk_widget_get_ancestor(a, GTK_TYPE_BOX) == box);
	CHECK(gtk_widget_get_ancestor(a, GTK_TYPE_WINDOW) == NULL);
	CHECK(gtk_widget_is_ancestor(a, box));
	CHECK(!gtk_widget_is_ancestor(box, a));
	CHECK(!gtk_widget_is_ancestor(a, a));

	/* child-visible skips layout/measure/pick without changing visible. */
	int min_w = 0, nat_w = 0;
	gtk_widget_measure(box, GTK_ORIENTATION_HORIZONTAL, -1, &min_w, &nat_w, NULL, NULL);
	CHECK(nat_w == 52);
	gtk_widget_set_child_visible(b, FALSE);
	CHECK(gtk_widget_get_visible(b));
	CHECK(!gtk_widget_get_child_visible(b));
	CHECK(!gtk_widget_should_layout(b));
	CHECK(gtk_widget_get_visible(b));
	gtk_widget_measure(box, GTK_ORIENTATION_HORIZONTAL, -1, &min_w, &nat_w, NULL, NULL);
	CHECK(nat_w == 34);
	g_object_set(b, "child-visible", TRUE, NULL);
	CHECK(gtk_widget_get_child_visible(b));
	gtk_widget_measure(box, GTK_ORIENTATION_HORIZONTAL, -1, &min_w, &nat_w, NULL, NULL);
	CHECK(nat_w == 52);

	/* Grid also respects child-visible. */
	GtkWidget *grid = gtk_grid_new();
	GtkWidget *g1 = gtk_label_new("aa");
	GtkWidget *g2 = gtk_label_new("bb");
	gtk_grid_attach(GTK_GRID(grid), g1, 0, 0, 1, 1);
	gtk_grid_attach(GTK_GRID(grid), g2, 1, 0, 1, 1);
	gtk_widget_set_child_visible(g2, FALSE);
	gtk_widget_measure(grid, GTK_ORIENTATION_HORIZONTAL, -1, &min_w, &nat_w, NULL, NULL);
	CHECK(nat_w == 16);
	destroy_widget(grid);

	/* Property/API coverage. */
	GtkOverflow ov = GTK_OVERFLOW_HIDDEN;
	CHECK(gtk_widget_get_overflow(a) == GTK_OVERFLOW_VISIBLE);
	gtk_widget_set_overflow(a, ov);
	CHECK(gtk_widget_get_overflow(a) == GTK_OVERFLOW_HIDDEN);
	g_object_get(a, "overflow", &ov, NULL);
	CHECK(ov == GTK_OVERFLOW_HIDDEN);
	g_object_set(a, "overflow", (int)GTK_OVERFLOW_VISIBLE, NULL);
	CHECK(gtk_widget_get_overflow(a) == GTK_OVERFLOW_VISIBLE);

	gtk_widget_add_css_class(a, "one");
	gtk_widget_add_css_class(a, "two");
	char **classes = gtk_widget_get_css_classes(a);
	CHECK(classes != NULL);
	CHECK(g_strv_length(classes) == 2);
	CHECK(g_strcmp0(classes[0], "one") == 0 && g_strcmp0(classes[1], "two") == 0);
	g_strfreev(classes);
	const char *new_classes[] = { "three", "four", "five", NULL };
	gtk_widget_set_css_classes(a, new_classes);
	classes = gtk_widget_get_css_classes(a);
	CHECK(g_strv_length(classes) == 3);
	CHECK(gtk_widget_has_css_class(a, "three"));
	CHECK(!gtk_widget_has_css_class(a, "one"));
	g_strfreev(classes);

	/* Direction inheritance + state flags. */
	CHECK(gtk_widget_get_direction(box) == GTK_TEXT_DIR_LTR);
	CHECK((gtk_widget_get_state_flags(a) & GTK_STATE_FLAG_DIR_LTR) != 0);
	gtk_widget_set_direction(box, GTK_TEXT_DIR_RTL);
	CHECK(gtk_widget_get_direction(box) == GTK_TEXT_DIR_RTL);
	CHECK(gtk_widget_get_direction(a) == GTK_TEXT_DIR_RTL);
	CHECK((gtk_widget_get_state_flags(a) & GTK_STATE_FLAG_DIR_RTL) != 0);
	CHECK((gtk_widget_get_state_flags(a) & GTK_STATE_FLAG_DIR_LTR) == 0);
	gtk_widget_set_direction(a, GTK_TEXT_DIR_LTR);
	CHECK(gtk_widget_get_direction(a) == GTK_TEXT_DIR_LTR);
	CHECK(gtk_widget_get_direction(b) == GTK_TEXT_DIR_RTL);
	gtk_widget_set_direction(box, GTK_TEXT_DIR_NONE);
	gtk_widget_set_direction(a, GTK_TEXT_DIR_NONE);
	CHECK(gtk_widget_get_direction(a) == GTK_TEXT_DIR_LTR);
	gtk_widget_set_default_direction(GTK_TEXT_DIR_RTL);
	CHECK(gtk_widget_get_default_direction() == GTK_TEXT_DIR_RTL);
	CHECK(gtk_widget_get_direction(a) == GTK_TEXT_DIR_RTL);
	gtk_widget_set_default_direction(GTK_TEXT_DIR_LTR);
	CHECK(gtk_widget_get_direction(a) == GTK_TEXT_DIR_LTR);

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
	CHECK(g_strcmp0(gtk_widget_get_tooltip_text(a), "Bold") == 0);
	gtk_widget_set_tooltip_text(a, NULL);
	CHECK(!gtk_widget_get_has_tooltip(a));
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

	CHECK(gtk_widget_get_scale_factor(a) == 1);
	CHECK(gtk_widget_get_clipboard(a) != NULL);

	/* Window + focus + visibility + pick. */
	GtkWidget *window = gtk_window_new();
	gtk_window_set_default_size(GTK_WINDOW(window), 200, 120);
	GtkWidget *vbox = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
	GtkWidget *btn1 = gtk_button_new_with_label("One");
	GtkWidget *btn2 = gtk_button_new_with_label("Two");
	gtk_box_append(GTK_BOX(vbox), btn1);
	gtk_box_append(GTK_BOX(vbox), btn2);
	gtk_window_set_child(GTK_WINDOW(window), vbox);
	CHECK(gtk_widget_get_ancestor(btn1, GTK_TYPE_WINDOW) == window);
	CHECK(gtk_widget_is_ancestor(btn1, window));
	GdkSurface *surface = NULL;
	present_window(window, &surface);
	CHECK(gtk_widget_get_scale_factor(btn1) == 1);
	CHECK(gtk_widget_get_clipboard(btn1) != NULL);
	CHECK(gtk_widget_grab_focus(btn1));
	CHECK(gtk_widget_is_focus(btn1));
	CHECK(gtk_widget_has_focus(btn1));
	CHECK(gtk_window_get_focus(GTK_WINDOW(window)) == btn1);
	CHECK(gtk_widget_get_focus_child(vbox) == btn1);
	CHECK(gtk_widget_get_focus_child(window) == vbox);
	CHECK(gtk_widget_child_focus(vbox, GTK_DIR_TAB_FORWARD));
	CHECK(gtk_widget_is_focus(btn2));
	CHECK(gtk_widget_child_focus(vbox, GTK_DIR_TAB_FORWARD));
	CHECK(gtk_widget_is_focus(btn1));
	CHECK(gtk_widget_child_focus(vbox, GTK_DIR_TAB_BACKWARD));
	CHECK(gtk_widget_is_focus(btn2));
	CHECK(gtk_widget_is_visible(btn1));
	CHECK(gtk_widget_grab_focus(btn1));

	/* child-visible false skips painting/picking but keeps visible flag. */
	gtk_widget_set_child_visible(btn2, FALSE);
	CHECK(gtk_widget_get_visible(btn2));
	CHECK(!gtk_widget_should_layout(btn2));
	double bx = 0, by = 0;
	if (bounds_center(btn2, window, &bx, &by)) {
		GtkWidget *picked = gtk_widget_pick(window, bx, by, GTK_PICK_DEFAULT);
		CHECK(picked != btn2);
	}
	gtk_widget_set_child_visible(btn2, TRUE);
	gtk_widget_set_visible(vbox, FALSE);
	CHECK(!gtk_widget_is_visible(btn1));
	gtk_widget_set_visible(vbox, TRUE);
	CHECK(gtk_widget_is_visible(btn1));

	/* Popover pick layer over window widgets is tested separately. */
	gtk_window_destroy(GTK_WINDOW(window));
}

/* ------------------------------------------------------------------ */
/* Tick callbacks                                                      */
/* ------------------------------------------------------------------ */

static int tick_calls;
static int tick_notify;
static int tick_second_calls;
static int tick_second_notify;

static gboolean tick_cb(GtkWidget *widget, GdkFrameClock *clock, gpointer data)
{
	(void)widget;
	(void)data;
	CHECK(clock != NULL);
	tick_calls++;
	return tick_calls < 3 ? G_SOURCE_CONTINUE : G_SOURCE_REMOVE;
}


static void tick_destroy_notify(gpointer data)
{
	int *counter = data;
	(*counter)++;
}

static gboolean tick_second_cb(GtkWidget *widget, GdkFrameClock *clock, gpointer data)
{
	(void)widget;
	(void)clock;
	(void)data;
	tick_second_calls++;
	return G_SOURCE_CONTINUE;
}

static void test_tick_callbacks(void)
{
	tick_calls = 0;
	tick_notify = 0;
	tick_second_calls = 0;
	tick_second_notify = 0;

	GtkWidget *window = gtk_window_new();
	gtk_window_set_default_size(GTK_WINDOW(window), 200, 120);
	GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
	gtk_window_set_child(GTK_WINDOW(window), box);
	GtkWidget *child = gtk_label_new("tick");
	gtk_box_append(GTK_BOX(box), child);

	guint id1 = gtk_widget_add_tick_callback(child, tick_cb, &tick_notify, tick_destroy_notify);
	CHECK(id1 != 0);
	guint id2 = gtk_widget_add_tick_callback(child, tick_second_cb, NULL, NULL);
	CHECK(id2 != 0 && id2 != id1);
	guint id3 = gtk_widget_add_tick_callback(child, tick_second_cb, &tick_second_notify,
						 tick_destroy_notify);
	CHECK(id3 != 0 && id3 != id2);
	gtk_widget_remove_tick_callback(child, id2);
	gtk_widget_remove_tick_callback(child, id3);
	CHECK(tick_second_notify == 1);
	CHECK(tick_second_calls == 0);

	present_window(window, NULL);
	GtkWidget *quit_label = gtk_label_new("quit");
	gtk_box_append(GTK_BOX(box), quit_label);
	/* Tick callback returns REMOVE after 3 calls, and the update phase
	 * keeps requesting frames while callbacks remain. Drive frames
	 * synchronously a few times. */
	GdkSurface *surface = gtk_native_get_surface(GTK_NATIVE(window));
	GdkDisplay *display = gdk_surface_get_display(surface);
	for (int i = 0; i < 10 && tick_calls < 3; i++)
		gdk_display_sync(display);
	CHECK(tick_calls >= 3);
	/* Destroy notify was called once when the callback returned REMOVE. */
	CHECK(tick_notify == 1);

	/* Remove callback with destroy notify. */
	int remove_notified = 0;
	guint id4 = gtk_widget_add_tick_callback(child, tick_second_cb, &tick_notify,
						 tick_destroy_notify);
	gtk_widget_remove_tick_callback(child, id4);
	CHECK(tick_notify == 2);
	int calls_before = tick_second_calls;
	gdk_display_sync(display);
	CHECK(tick_second_calls == calls_before);

	/* Unrealize cancels callbacks and invokes destroy notify. */
	guint id5 = gtk_widget_add_tick_callback(child, tick_second_cb, &remove_notified,
						 tick_destroy_notify);
	CHECK(id5 != 0);
	gtk_widget_unrealize(window);
	CHECK(remove_notified == 1);
	int calls_after = tick_second_calls;
	gdk_display_sync(display);
	CHECK(tick_second_calls == calls_after);
	/* Removing an already-cancelled callback is harmless. */
	gtk_widget_remove_tick_callback(child, id5);

	/* Callback added before mapping starts once window is mapped again. */
	guint id6 = gtk_widget_add_tick_callback(child, tick_cb, NULL, NULL);
	CHECK(id6 != 0);
	gtk_widget_realize(window);
	gtk_widget_map(window);
	for (int i = 0; i < 5; i++)
		gdk_display_sync(display);
	CHECK(tick_calls >= 4);
	gtk_window_destroy(GTK_WINDOW(window));
}

/* ------------------------------------------------------------------ */
/* Actions                                                             */
/* ------------------------------------------------------------------ */

static int ping_count;
static void on_ping_activate(GSimpleAction *action, GVariant *parameter, gpointer data)
{
	(void)data;
	(void)parameter;
	ping_count++;
	g_simple_action_set_enabled(action, FALSE);
}

static char pick_state[16] = "a";
static void on_pick_activate(GSimpleAction *action, GVariant *parameter, gpointer data)
{
	(void)data;
	if (parameter) {
		g_simple_action_set_state(action, parameter);
		const char *s = g_variant_get_string(parameter, NULL);
		g_strlcpy(pick_state, s, sizeof(pick_state));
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
	action_widget_last_count = -1;
	g_free(action_widget_last_param);
	action_widget_last_param = NULL;
	g_strlcpy(pick_state, "a", sizeof(pick_state));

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
	g_object_unref(flag);

	GtkWidget *window = gtk_window_new();
	gtk_window_set_default_size(GTK_WINDOW(window), 240, 180);
	GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
	gtk_window_set_child(GTK_WINDOW(window), box);
	gtk_widget_insert_action_group(box, "test", G_ACTION_GROUP(group));
	GdkSurface *surface = NULL;
	present_window(window, &surface);

	/* Direct activation through the widget API. */
	CHECK(gtk_widget_activate_action(box, "test.ping", NULL));
	CHECK(ping_count == 1);
	/* First ping handler disabled the action; direct activate_action on the
	 * widget still resolves the action and the GSimpleAction ignores it. */
	CHECK(gtk_widget_activate_action(box, "test.ping", NULL));
	CHECK(ping_count == 1);
	/* Re-enable and check enabled-changed propagation to a Button helper. */
	GSimpleAction *ping_action = g_simple_action_new("ping", NULL);
	g_signal_connect(ping_action, "activate", G_CALLBACK(on_ping_activate), NULL);
	g_object_unref(ping_action);
	/* Re-enable the original action through the group lookup. */
	GAction *looked = g_action_map_lookup_action(G_ACTION_MAP(group), "ping");
	CHECK(looked != NULL);
	g_simple_action_set_enabled(G_SIMPLE_ACTION(looked), TRUE);

	GtkWidget *btn = gtk_button_new_with_label("Ping");
	gtk_widget_set_parent(btn, box);
	gtk_actionable_set_action_name(GTK_ACTIONABLE(btn), "test.ping");
	CHECK(g_strcmp0(gtk_actionable_get_action_name(GTK_ACTIONABLE(btn)), "test.ping") == 0);

	/* Pointer click triggers the action and the helper updates sensitivity. */
	present_window(window, &surface);
	double bx = 0, by = 0;
	CHECK(bounds_center(btn, window, &bx, &by));
	click_at(window, surface, bx, by);
	CHECK(ping_count == 2);
	CHECK(!gtk_widget_is_sensitive(btn));
	g_simple_action_set_enabled(G_SIMPLE_ACTION(looked), TRUE);
	CHECK(gtk_widget_is_sensitive(btn));
	gtk_button_clicked(GTK_BUTTON(btn));
	CHECK(ping_count == 3);
	g_simple_action_set_enabled(G_SIMPLE_ACTION(looked), TRUE);

	/* Target variants and radio-like check buttons. */
	GtkWidget *check_a = gtk_check_button_new_with_label("A");
	GtkWidget *check_b = gtk_check_button_new_with_label("B");
	gtk_box_append(GTK_BOX(box), check_a);
	gtk_box_append(GTK_BOX(box), check_b);
	gtk_actionable_set_action_name(GTK_ACTIONABLE(check_a), "test.pick");
	gtk_actionable_set_action_target(GTK_ACTIONABLE(check_a), "s", "a");
	gtk_actionable_set_action_name(GTK_ACTIONABLE(check_b), "test.pick");
	gtk_actionable_set_action_target(GTK_ACTIONABLE(check_b), "s", "b");
	CHECK(gtk_check_button_get_active(GTK_CHECK_BUTTON(check_a)));
	CHECK(!gtk_check_button_get_active(GTK_CHECK_BUTTON(check_b)));
	GVariant *target = gtk_actionable_get_action_target_value(GTK_ACTIONABLE(check_b));
	CHECK(target != NULL && g_variant_is_of_type(target, G_VARIANT_TYPE_STRING));
	CHECK(g_strcmp0(g_variant_get_string(target, NULL), "b") == 0);
	gtk_widget_activate(check_b);
	CHECK(g_strcmp0(pick_state, "b") == 0);
	CHECK(!gtk_check_button_get_active(GTK_CHECK_BUTTON(check_a)));
	CHECK(gtk_check_button_get_active(GTK_CHECK_BUTTON(check_b)));
	/* Detailed action name sets name + target. */
	gtk_actionable_set_detailed_action_name(GTK_ACTIONABLE(check_a), "test.pick('a')");
	target = gtk_actionable_get_action_target_value(GTK_ACTIONABLE(check_a));
	CHECK(target != NULL && g_strcmp0(g_variant_get_string(target, NULL), "a") == 0);
	gtk_widget_activate(check_a);
	CHECK(g_strcmp0(pick_state, "a") == 0);
	CHECK(gtk_check_button_get_active(GTK_CHECK_BUTTON(check_a)));
	CHECK(!gtk_check_button_get_active(GTK_CHECK_BUTTON(check_b)));

	/* ToggleButton bound to boolean stateful action. */
	GtkWidget *toggle = gtk_toggle_button_new_with_label("Flag");
	gtk_box_append(GTK_BOX(box), toggle);
	gtk_actionable_set_action_name(GTK_ACTIONABLE(toggle), "test.flag");
	CHECK(!gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(toggle)));
	gtk_button_clicked(GTK_BUTTON(toggle));
	CHECK(flag_count == 1);
	CHECK(gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(toggle)));
	gtk_button_clicked(GTK_BUTTON(toggle));
	CHECK(flag_count == 2);
	CHECK(!gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(toggle)));
	/* Activating the action state externally updates the toggle. */
	g_simple_action_set_state(G_SIMPLE_ACTION(
					  g_action_map_lookup_action(G_ACTION_MAP(group), "flag")),
				  g_variant_new_boolean(TRUE));
	CHECK(gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(toggle)));
	g_simple_action_set_state(G_SIMPLE_ACTION(
					  g_action_map_lookup_action(G_ACTION_MAP(group), "flag")),
				  g_variant_new_boolean(FALSE));

	/* Property/class actions on a custom widget. */
	TestActionWidget *custom = g_object_new(test_action_widget_get_type(), NULL);
	gtk_widget_set_parent(GTK_WIDGET(custom), box);
	GtkWidgetClass *test_klass =
		GTK_WIDGET_CLASS(g_type_class_ref(test_action_widget_get_type()));
	gtk_widget_class_query_action(test_klass, 0, NULL, NULL, NULL, NULL);
	GType owner = 0;
	const char *aname = NULL;
	const GVariantType *ptype = NULL;
	const char *prop = NULL;
	gboolean found_action = FALSE, found_flag = FALSE, found_count = FALSE;
	for (guint i = 0; i < 16; i++) {
		owner = 0;
		aname = NULL;
		ptype = NULL;
		prop = NULL;
		if (!gtk_widget_class_query_action(test_klass, i, &owner, &aname, &ptype, &prop))
			break;
		CHECK(owner == test_action_widget_get_type());
		if (g_strcmp0(aname, "test.action") == 0) {
			found_action = TRUE;
			CHECK(ptype && g_variant_type_equal(ptype, G_VARIANT_TYPE_STRING));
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
	int before_count = custom->count;
	CHECK(gtk_widget_activate_action(GTK_WIDGET(custom), "test.action", "s", "blocked"));
	CHECK(custom->count == before_count);
	gtk_widget_action_set_enabled(GTK_WIDGET(custom), "test.action", TRUE);
	CHECK(gtk_widget_activate_action(GTK_WIDGET(custom), "test.action", "s", "again"));
	CHECK(custom->count == before_count + 10);

	/* Descendant Button bound to ancestor class action. */
	GtkWidget *class_btn = gtk_button_new_with_label("Class");
	gtk_widget_set_parent(class_btn, GTK_WIDGET(custom));
	gtk_actionable_set_action_name(GTK_ACTIONABLE(class_btn), "test.action");
	gtk_actionable_set_action_target(GTK_ACTIONABLE(class_btn), "s", "via-button");
	CHECK(gtk_widget_is_sensitive(class_btn));
	gtk_button_clicked(GTK_BUTTON(class_btn));
	CHECK(action_widget_last_param && strncmp(action_widget_last_param, "via-button", 10) == 0);
	gtk_widget_action_set_enabled(GTK_WIDGET(custom), "test.action", FALSE);
	CHECK(!gtk_widget_is_sensitive(class_btn));
	gtk_widget_action_set_enabled(GTK_WIDGET(custom), "test.action", TRUE);
	CHECK(gtk_widget_is_sensitive(class_btn));

	/* gtk_widget_activate_action format targets. */
	CHECK(gtk_widget_activate_action(box, "test.pick", "s", "b"));
	CHECK(g_strcmp0(pick_state, "b") == 0);
	gtk_widget_unparent(class_btn);

	gtk_window_destroy(GTK_WINDOW(window));
	g_object_unref(group);
}

/* ------------------------------------------------------------------ */
/* Popover                                                             */
/* ------------------------------------------------------------------ */

static int popover_closed_count;
static void on_popover_closed(GtkPopover *popover, gpointer data)
{
	(void)popover;
	(void)data;
	popover_closed_count++;
}

static int popover_inside_clicks;
static void on_inside_clicked(GtkButton *button, gpointer data)
{
	(void)button;
	(void)data;
	popover_inside_clicks++;
}

static void test_popover(void)
{
	popover_closed_count = 0;
	popover_inside_clicks = 0;
	GtkWidget *window = gtk_window_new();
	gtk_window_set_default_size(GTK_WINDOW(window), 320, 240);
	GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
	gtk_window_set_child(GTK_WINDOW(window), box);
	GtkWidget *anchor = gtk_button_new_with_label("Anchor");
	gtk_widget_set_margin_start(anchor, 20);
	gtk_widget_set_margin_top(anchor, 90);
	gtk_widget_set_halign(anchor, GTK_ALIGN_START);
	gtk_box_append(GTK_BOX(box), anchor);
	GdkSurface *surface = NULL;
	present_window(window, &surface);

	GtkWidget *popover = gtk_popover_new();
	CHECK(g_strcmp0(gtk_widget_get_css_name(popover), "popover") == 0);
	GtkWidget *content = gtk_box_new(GTK_ORIENTATION_VERTICAL, 4);
	GtkWidget *label = gtk_label_new("Popover body");
	GtkWidget *inside = gtk_button_new_with_label("Inside");
	g_signal_connect(inside, "clicked", G_CALLBACK(on_inside_clicked), NULL);
	gtk_box_append(GTK_BOX(content), label);
	gtk_box_append(GTK_BOX(content), inside);
	gtk_popover_set_child(GTK_POPOVER(popover), content);
	CHECK(gtk_popover_get_child(GTK_POPOVER(popover)) == content);
	g_signal_connect(popover, "closed", G_CALLBACK(on_popover_closed), NULL);

	/* Properties. */
	GdkRectangle rect = GDK_RECTANGLE_INIT(0, 0, 40, 20);
	gtk_popover_set_pointing_to(GTK_POPOVER(popover), &rect);
	GdkRectangle out = { 0 };
	CHECK(gtk_popover_get_pointing_to(GTK_POPOVER(popover), &out));
	CHECK(out.x == 0 && out.y == 0 && out.width == 40 && out.height == 20);
	gtk_popover_set_pointing_to(GTK_POPOVER(popover), NULL);
	CHECK(!gtk_popover_get_pointing_to(GTK_POPOVER(popover), &out));
	CHECK(out.width == 0);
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

	/* Parent popover to anchor, pop up, check layout/paint/input. */
	g_object_ref_sink(popover);
	gtk_widget_set_parent(popover, anchor);
	CHECK(gtk_widget_get_parent(popover) == anchor);
	CHECK(gtk_widget_get_first_child(anchor) != popover);
	CHECK(gtk_widget_get_last_child(anchor) != popover);
	CHECK(!gtk_popover_get_pointing_to(GTK_POPOVER(popover), &out));
	CHECK(out.width == gtk_widget_get_width(anchor));
	graphene_rect_t ab;
	CHECK(gtk_widget_compute_bounds(anchor, window, &ab));
	gtk_popover_popup(GTK_POPOVER(popover));
	gdk_display_sync(gdk_surface_get_display(surface));
	CHECK(gtk_widget_get_visible(popover));
	graphene_rect_t pb;
	CHECK(gtk_widget_compute_bounds(popover, window, &pb));
	CHECK(pb.size.width > 0 && pb.size.height > 0);
	CHECK(pb.origin.y >= ab.origin.y + ab.size.height - 0.5f);
	CHECK(pb.origin.y <= ab.origin.y + ab.size.height + 0.5f);
	CHECK(pb.origin.x >= 0 && pb.origin.y >= 0);
	CHECK(pb.origin.x + pb.size.width <= 320.5f);
	CHECK(pb.origin.y + pb.size.height <= 240.5f);
	/* Focus moved into the popover default widget. */
	CHECK(gtk_widget_is_focus(inside));
	/* Painted popover region differs from window background. */
	int pcx = (int)(pb.origin.x + pb.size.width / 2);
	int pcy = (int)(pb.origin.y + pb.size.height / 2);
	guint32 inside_pixel = pixel_at(surface, pcx, pcy);
	CHECK(inside_pixel != 0 && inside_pixel != pixel_at(surface, 2, 2));

	/* Clicking inside activates the child and keeps the popover open. */
	double ix = 0, iy = 0;
	CHECK(bounds_center(inside, window, &ix, &iy));
	click_at(window, surface, ix, iy);
	CHECK(popover_inside_clicks == 1);
	CHECK(gtk_widget_get_visible(popover));
	CHECK(popover_closed_count == 0);

	/* Outside click dismisses autohide popovers and emits closed. */
	click_at(window, surface, 4, 230);
	CHECK(!gtk_widget_get_visible(popover));
	CHECK(popover_closed_count == 1);
	/* Focus returned to the anchor or at least out of the popover. */
	CHECK(!gtk_widget_is_focus(inside));

	/* Escape closes. */
	gtk_popover_popup(GTK_POPOVER(popover));
	gdk_display_sync(gdk_surface_get_display(surface));
	CHECK(gtk_widget_get_visible(popover));
	gdk_headless_inject_key(surface, TRUE, KEY_Escape);
	gdk_headless_inject_key(surface, FALSE, KEY_Escape);
	gdk_display_sync(gdk_surface_get_display(surface));
	CHECK(!gtk_widget_get_visible(popover));
	CHECK(popover_closed_count == 2);

	/* Non-autohide popover survives outside clicks and pass-through. */
	gtk_popover_set_autohide(GTK_POPOVER(popover), FALSE);
	gtk_popover_popup(GTK_POPOVER(popover));
	gdk_display_sync(gdk_surface_get_display(surface));
	CHECK(gtk_widget_get_visible(popover));
	click_at(window, surface, 4, 230);
	CHECK(gtk_widget_get_visible(popover));
	gtk_popover_popdown(GTK_POPOVER(popover));
	CHECK(!gtk_widget_get_visible(popover));
	CHECK(popover_closed_count == 3);
	gtk_popover_set_autohide(GTK_POPOVER(popover), TRUE);

	/* Pointing-to + TOP/BOTTOM positioning and offset. */
	gtk_popover_set_pointing_to(GTK_POPOVER(popover), &(GdkRectangle){ 0, 0, 40, 20 });
	gtk_popover_set_position(GTK_POPOVER(popover), GTK_POS_TOP);
	gtk_popover_set_offset(GTK_POPOVER(popover), 4, 6);
	gtk_popover_popup(GTK_POPOVER(popover));
	gdk_display_sync(gdk_surface_get_display(surface));
	CHECK(gtk_widget_compute_bounds(popover, window, &pb));
	float anchor_y = ab.origin.y;
	CHECK(pb.origin.y + pb.size.height <= anchor_y + 6.0f + 1.0f);
	CHECK(pb.origin.y + pb.size.height >= anchor_y);
	gtk_popover_set_position(GTK_POPOVER(popover), GTK_POS_BOTTOM);
	gtk_popover_set_offset(GTK_POPOVER(popover), 0, 0);
	gtk_widget_queue_resize(window);
	gdk_display_sync(gdk_surface_get_display(surface));
	CHECK(gtk_widget_compute_bounds(popover, window, &pb));
	CHECK(pb.origin.y >= anchor_y + 20.0f - 0.5f);
	CHECK(pb.origin.x >= 0 && pb.origin.x + pb.size.width <= 320.5f);

	/* Hiding the parent closes the popover safely. */
	gtk_widget_set_visible(anchor, FALSE);
	gtk_widget_queue_resize(window);
	gdk_display_sync(gdk_surface_get_display(surface));
	CHECK(!gtk_widget_get_visible(popover));
	gtk_widget_set_visible(anchor, TRUE);
	gdk_display_sync(gdk_surface_get_display(surface));

	/* Unparenting closes without leaks; weak pointer cleared on destroy. */
	gtk_popover_popup(GTK_POPOVER(popover));
	gdk_display_sync(gdk_surface_get_display(surface));
	CHECK(gtk_widget_get_visible(popover));
	gtk_popover_set_child(GTK_POPOVER(popover), NULL);
	CHECK(gtk_popover_get_child(GTK_POPOVER(popover)) == NULL);
	gtk_widget_unparent(popover);
	CHECK(!gtk_widget_get_visible(popover));
	CHECK(gtk_widget_get_parent(popover) == NULL);
	gpointer weak = popover;
	g_object_add_weak_pointer(G_OBJECT(popover), &weak);
	g_object_unref(popover);
	CHECK(weak == NULL);

	/* Unparented parent destroy does not crash with an attached popover. */
	GtkWidget *p2 = gtk_popover_new();
	GtkWidget *a2 = gtk_button_new_with_label("A2");
	gtk_box_append(GTK_BOX(box), a2);
	gtk_popover_set_child(GTK_POPOVER(p2), gtk_label_new("second"));
	gtk_widget_set_parent(p2, a2);
	gtk_popover_popup(GTK_POPOVER(p2));
	gdk_display_sync(gdk_surface_get_display(surface));
	CHECK(gtk_widget_get_visible(p2));
	gpointer weak2 = p2;
	g_object_add_weak_pointer(G_OBJECT(p2), &weak2);
	gtk_window_destroy(GTK_WINDOW(window));
	CHECK(weak2 == NULL);
}

/* ------------------------------------------------------------------ */
/* PopoverMenu / ModelButton                                           */
/* ------------------------------------------------------------------ */

static GtkWidget *find_child_by_css_name(GtkWidget *root, const char *css_name)
{
	if (!root)
		return NULL;
	if (g_strcmp0(gtk_widget_get_css_name(root), css_name) == 0)
		return root;
	for (GtkWidget *child = gtk_widget_get_first_child(root); child;
	     child = gtk_widget_get_next_sibling(child)) {
		GtkWidget *res = find_child_by_css_name(child, css_name);
		if (res)
			return res;
	}
	return NULL;
}

static GtkWidget *find_model_button(GtkWidget *root, const char *text)
{
	if (!root || !gtk_widget_get_visible(root))
		return NULL;
	if (g_strcmp0(gtk_widget_get_css_name(root), "modelbutton") == 0) {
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
static int menu_sub_count;
static int menu_flag_state_changes;
static void on_menu_ping(GSimpleAction *action, GVariant *parameter, gpointer data)
{
	(void)action;
	(void)parameter;
	(void)data;
	menu_ping_count++;
}
static void on_menu_sub(GSimpleAction *action, GVariant *parameter, gpointer data)
{
	(void)action;
	(void)parameter;
	(void)data;
	menu_sub_count++;
}
static void on_menu_flag_changed(GObject *object, GParamSpec *pspec, gpointer data)
{
	(void)object;
	(void)pspec;
	(void)data;
	menu_flag_state_changes++;
}

static void test_popover_menu_and_modelbutton(void)
{
	menu_ping_count = 0;
	menu_sub_count = 0;
	menu_flag_state_changes = 0;
	GSimpleActionGroup *group = g_simple_action_group_new();
	GSimpleAction *ping = g_simple_action_new("ping", NULL);
	g_signal_connect(ping, "activate", G_CALLBACK(on_menu_ping), NULL);
	g_action_map_add_action(G_ACTION_MAP(group), G_ACTION(ping));

	GSimpleAction *sub = g_simple_action_new("sub", NULL);
	g_signal_connect(sub, "activate", G_CALLBACK(on_menu_sub), NULL);
	g_action_map_add_action(G_ACTION_MAP(group), G_ACTION(sub));

	GSimpleAction *flag = g_simple_action_new_stateful("flag", NULL,
							   g_variant_new_boolean(FALSE));
	g_signal_connect(flag, "notify::state", G_CALLBACK(on_menu_flag_changed), NULL);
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

	GMenu *menu = g_menu_new();
	GMenu *section1 = g_menu_new();
	GMenuItem *item = g_menu_item_new("Ping", "test.ping");
	g_menu_append_item(section1, item);
	g_object_unref(item);
	GMenuItem *flag_item = g_menu_item_new("Flag", NULL);
	g_menu_item_set_action_and_target_value(flag_item, "test.flag", NULL);
	g_menu_item_set_attribute(flag_item, "accel", "s", "Ctrl+F");
	g_menu_append_item(section1, flag_item);
	g_object_unref(flag_item);
	g_menu_append_section(menu, NULL, G_MENU_MODEL(section1));
	g_object_unref(section1);

	GMenu *section2 = g_menu_new();
	GMenuItem *pa = g_menu_item_new("Pick A", NULL);
	g_menu_item_set_action_and_target_value(pa, "test.pick", g_variant_new_string("a"));
	g_menu_append_item(section2, pa);
	g_object_unref(pa);
	GMenuItem *pb = g_menu_item_new("Pick B", NULL);
	g_menu_item_set_action_and_target_value(pb, "test.pick", g_variant_new_string("b"));
	g_menu_append_item(section2, pb);
	g_object_unref(pb);
	GMenuItem *disabled_item = g_menu_item_new("Hidden Disabled", NULL);
	g_menu_item_set_action_and_target_value(disabled_item, "test.disabled", NULL);
	g_menu_item_set_attribute(disabled_item, "hidden-when", "s", "action-disabled");
	g_menu_append_item(section2, disabled_item);
	g_object_unref(disabled_item);
	GMenuItem *missing_item = g_menu_item_new("Hidden Missing", NULL);
	g_menu_item_set_action_and_target_value(missing_item, "test.missing", NULL);
	g_menu_item_set_attribute(missing_item, "hidden-when", "s", "action-missing");
	g_menu_append_item(section2, missing_item);
	g_object_unref(missing_item);
	g_menu_append_section(menu, NULL, G_MENU_MODEL(section2));
	g_object_unref(section2);

	GMenu *section3 = g_menu_new();
	GMenuItem *icon_item = g_menu_item_new("Icon Item", "test.ping");
	g_menu_item_set_attribute(icon_item, "icon", "s", "document-open-symbolic");
	/* submenu item */
	GMenu *submenu = g_menu_new();
	GMenuItem *sitem = g_menu_item_new("Sub Ping", "test.sub");
	g_menu_append_item(submenu, sitem);
	g_object_unref(sitem);
	GMenuItem *more = g_menu_item_new("More", NULL);
	g_menu_item_set_submenu(more, G_MENU_MODEL(submenu));
	g_menu_append_item(section3, more);
	g_object_unref(more);
	g_object_unref(submenu);
	g_menu_append_item(section3, icon_item);
	g_object_unref(icon_item);
	g_menu_append_section(menu, NULL, G_MENU_MODEL(section3));
	g_object_unref(section3);

	GtkWidget *window = gtk_window_new();
	gtk_window_set_default_size(GTK_WINDOW(window), 320, 420);
	GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
	gtk_window_set_child(GTK_WINDOW(window), box);
	gtk_widget_insert_action_group(box, "test", G_ACTION_GROUP(group));
	GtkWidget *menubutton = gtk_menu_button_new();
	gtk_menu_button_set_label(GTK_MENU_BUTTON(menubutton), "Menu");
	gtk_menu_button_set_menu_model(GTK_MENU_BUTTON(menubutton), G_MENU_MODEL(menu));
	CHECK(gtk_menu_button_get_menu_model(GTK_MENU_BUTTON(menubutton)) == G_MENU_MODEL(menu));
	CHECK(GTK_IS_POPOVER_MENU(gtk_menu_button_get_popover(GTK_MENU_BUTTON(menubutton))));
	GtkWidget *popover = GTK_WIDGET(gtk_menu_button_get_popover(GTK_MENU_BUTTON(menubutton)));
	CHECK(g_strcmp0(gtk_widget_get_css_name(popover), "popover") == 0);
	CHECK(gtk_widget_has_css_class(popover, "menu"));
	gtk_box_append(GTK_BOX(box), menubutton);
	GdkSurface *surface = NULL;
	present_window(window, &surface);

	/* Open the menu by clicking the MenuButton. */
	double mbx = 0, mby = 0;
	CHECK(bounds_center(menubutton, window, &mbx, &mby));
	click_at(window, surface, mbx, mby);
	CHECK(gtk_menu_button_get_active(GTK_MENU_BUTTON(menubutton)));
	CHECK(gtk_widget_get_visible(popover));
	gdk_display_sync(gdk_surface_get_display(surface));
	CHECK(gtk_widget_get_width(popover) > 0);
	CHECK(gtk_widget_get_height(popover) > 0);

	/* Sections produce separators; hidden-when items are omitted. */
	GPtrArray *seps = g_ptr_array_new();
	collect_by_css_name(popover, "separator", seps);
	CHECK(seps->len >= 2);
	g_ptr_array_free(seps, TRUE);
	CHECK(find_model_button(popover, "Hidden Missing") == NULL);
	CHECK(find_model_button(popover, "Hidden Disabled") == NULL);
	CHECK(gtk_popover_get_cascade_popdown(GTK_POPOVER(popover)));
	/* Enabling the action makes the hidden-when action-disabled item appear. */
	GAction *disabled_action =
		g_action_map_lookup_action(G_ACTION_MAP(group), "disabled");
	CHECK(disabled_action != NULL);
	g_simple_action_set_enabled(G_SIMPLE_ACTION(disabled_action), TRUE);
	CHECK(find_model_button(popover, "Hidden Disabled") != NULL);
	g_simple_action_set_enabled(G_SIMPLE_ACTION(disabled_action), FALSE);
	CHECK(find_model_button(popover, "Hidden Disabled") == NULL);

	/* ModelButton roles/states from action state. */
	GtkWidget *flag_btn = find_model_button(popover, "Flag");
	CHECK(flag_btn != NULL);
	CHECK(g_strcmp0(G_OBJECT_TYPE_NAME(flag_btn), "GtkModelButton") == 0);
	int role = -1;
	gboolean active = FALSE;
	g_object_get(flag_btn, "role", &role, "active", &active, NULL);
	CHECK(role == 1); /* check */
	CHECK(!active);
	char *accel = NULL;
	g_object_get(flag_btn, "accel", &accel, NULL);
	CHECK(g_strcmp0(accel, "Ctrl+F") == 0);
	g_free(accel);
	g_simple_action_set_state(flag, g_variant_new_boolean(TRUE));
	g_object_get(flag_btn, "active", &active, NULL);
	CHECK(active);
	CHECK(menu_flag_state_changes == 1);

	GtkWidget *pick_a = find_model_button(popover, "Pick A");
	GtkWidget *pick_b = find_model_button(popover, "Pick B");
	CHECK(pick_a && pick_b);
	gboolean active_a = FALSE, active_b = FALSE;
	g_object_get(pick_a, "role", &role, "active", &active_a, NULL);
	CHECK(role == 2 && active_a);
	g_object_get(pick_b, "role", &role, "active", &active_b, NULL);
	CHECK(role == 2 && !active_b);
	g_simple_action_set_state(pick, g_variant_new_string("b"));
	g_object_get(pick_a, "active", &active_a, NULL);
	g_object_get(pick_b, "active", &active_b, NULL);
	CHECK(!active_a && active_b);

	GtkWidget *icon_btn = find_model_button(popover, "Icon Item");
	CHECK(icon_btn != NULL);
	char *icon_name = NULL;
	g_object_get(icon_btn, "icon-name", &icon_name, NULL);
	CHECK(g_strcmp0(icon_name, "document-open-symbolic") == 0);
	g_free(icon_name);

	/* Click an item: action runs and the menu closes. */
	GtkWidget *ping_btn = find_model_button(popover, "Ping");
	CHECK(ping_btn != NULL);
	double px = 0, py = 0;
	CHECK(bounds_center(ping_btn, window, &px, &py));
	click_at(window, surface, px, py);
	CHECK(menu_ping_count == 1);
	CHECK(!gtk_widget_get_visible(popover));
	CHECK(!gtk_menu_button_get_active(GTK_MENU_BUTTON(menubutton)));

	/* Sliding submenu: clicking opens a stack page inside the same popover. */
	gtk_menu_button_popup(GTK_MENU_BUTTON(menubutton));
	gdk_display_sync(gdk_surface_get_display(surface));
	CHECK(gtk_widget_get_visible(popover));
	GtkWidget *more_btn = find_model_button(popover, "More");
	CHECK(more_btn != NULL);
	double mx = 0, my = 0;
	CHECK(bounds_center(more_btn, window, &mx, &my));
	click_at(window, surface, mx, my);
	gdk_display_sync(gdk_surface_get_display(surface));
	char *subname = NULL;
	g_object_get(popover, "visible-submenu", &subname, NULL);
	CHECK(g_strcmp0(subname, "More") == 0);
	g_free(subname);
	CHECK(gtk_widget_get_visible(popover));
	GtkWidget *sub_btn = find_model_button(popover, "Sub Ping");
	CHECK(sub_btn != NULL);
	CHECK(gtk_widget_get_width(sub_btn) > 0);
	double sx = 0, sy = 0;
	CHECK(bounds_center(sub_btn, window, &sx, &sy));
	click_at(window, surface, sx, sy);
	CHECK(menu_sub_count == 1);
	CHECK(!gtk_widget_get_visible(popover));
	CHECK(!gtk_menu_button_get_active(GTK_MENU_BUTTON(menubutton)));
	gtk_menu_button_popdown(GTK_MENU_BUTTON(menubutton));

	/* Keyboard navigation: Up/Down moves focus, Return activates, Escape closes. */
	gtk_menu_button_popup(GTK_MENU_BUTTON(menubutton));
	gdk_display_sync(gdk_surface_get_display(surface));
	CHECK(gtk_widget_get_visible(popover));
	GtkWidget *focus = gtk_window_get_focus(GTK_WINDOW(window));
	CHECK(focus != NULL);
	GtkWidget *first_focus = focus;
	gdk_headless_inject_key(surface, TRUE, KEY_Down);
	gdk_headless_inject_key(surface, FALSE, KEY_Down);
	CHECK(gtk_window_get_focus(GTK_WINDOW(window)) != first_focus);
	gdk_headless_inject_key(surface, TRUE, KEY_Up);
	gdk_headless_inject_key(surface, FALSE, KEY_Up);
	CHECK(gtk_window_get_focus(GTK_WINDOW(window)) == first_focus);
	int before_ping = menu_ping_count;
	if (g_strcmp0(G_OBJECT_TYPE_NAME(first_focus), "GtkModelButton") == 0) {
		char *ft = NULL;
		g_object_get(first_focus, "text", &ft, NULL);
		if (g_strcmp0(ft, "Ping") == 0) {
			gdk_headless_inject_key(surface, TRUE, KEY_Return);
			gdk_headless_inject_key(surface, FALSE, KEY_Return);
			CHECK(menu_ping_count == before_ping + 1);
			CHECK(!gtk_widget_get_visible(popover));
		}
		g_free(ft);
	}
	if (gtk_widget_get_visible(popover)) {
		gdk_headless_inject_key(surface, TRUE, KEY_Escape);
		gdk_headless_inject_key(surface, FALSE, KEY_Escape);
		gdk_display_sync(gdk_surface_get_display(surface));
		CHECK(!gtk_widget_get_visible(popover));
	}

	/* Model items-changed rebuild. */
	GMenuItem *late = g_menu_item_new("Late", "test.ping");
	g_menu_append_item(section1, late);
	g_object_unref(late);
	/* section1 was unreffed but GMenu holds ref; append should trigger items-changed. */
	gtk_menu_button_popup(GTK_MENU_BUTTON(menubutton));
	gdk_display_sync(gdk_surface_get_display(surface));
	CHECK(find_model_button(popover, "Late") != NULL);
	gtk_menu_button_popdown(GTK_MENU_BUTTON(menubutton));

	/* Custom child in menu model. */
	GMenu *cmenu = g_menu_new();
	GMenuItem *citem = g_menu_item_new(NULL, NULL);
	g_menu_item_set_attribute(citem, "custom", "s", "spin");
	g_menu_append_item(cmenu, citem);
	g_object_unref(citem);
	GtkWidget *cpop = gtk_popover_menu_new_from_model(G_MENU_MODEL(cmenu));
	GtkWidget *custom_child = gtk_label_new("custom-widget");
	g_object_ref_sink(custom_child);
	CHECK(gtk_popover_menu_add_child(GTK_POPOVER_MENU(cpop), custom_child, "spin"));
	CHECK(!gtk_popover_menu_add_child(GTK_POPOVER_MENU(cpop), custom_child, "missing"));
	CHECK(find_child_by_css_name(cpop, "label") == custom_child);
	CHECK(gtk_popover_menu_remove_child(GTK_POPOVER_MENU(cpop), custom_child));
	CHECK(!gtk_popover_menu_remove_child(GTK_POPOVER_MENU(cpop), custom_child));
	g_object_unref(custom_child);
	gtk_popover_menu_set_menu_model(GTK_POPOVER_MENU(cpop), NULL);
	CHECK(gtk_popover_menu_get_menu_model(GTK_POPOVER_MENU(cpop)) == NULL);
	destroy_widget(cpop);
	g_object_unref(cmenu);

	gtk_menu_button_set_menu_model(GTK_MENU_BUTTON(menubutton), NULL);
	CHECK(gtk_menu_button_get_menu_model(GTK_MENU_BUTTON(menubutton)) == NULL);
	CHECK(gtk_menu_button_get_popover(GTK_MENU_BUTTON(menubutton)) == NULL);
	CHECK(!gtk_widget_is_sensitive(menubutton));

	g_object_unref(menu);
	gtk_window_destroy(GTK_WINDOW(window));
	g_object_unref(ping);
	g_object_unref(sub);
	g_object_unref(group);
}

/* ------------------------------------------------------------------ */
/* Full popover geometry / scrolling / CSS arrow                       */
/* ------------------------------------------------------------------ */

static int count_visible_by_css(GtkWidget *root, const char *css_name)
{
	if (!root || !gtk_widget_get_visible(root))
		return 0;
	int n = 0;
	if (g_strcmp0(gtk_widget_get_css_name(root), css_name) == 0)
		n++;
	for (GtkWidget *child = gtk_widget_get_first_child(root); child;
	     child = gtk_widget_get_next_sibling(child))
		n += count_visible_by_css(child, css_name);
	return n;
}

static void test_popover_geometry_and_scrolling(void)
{
	GtkWidget *window = gtk_window_new();
	gtk_window_set_default_size(GTK_WINDOW(window), 220, 180);
	GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
	gtk_window_set_child(GTK_WINDOW(window), box);
	GtkWidget *anchor = gtk_button_new_with_label("Corner");
	gtk_widget_set_halign(anchor, GTK_ALIGN_END);
	gtk_widget_set_valign(anchor, GTK_ALIGN_END);
	gtk_widget_set_margin_end(anchor, 6);
	gtk_widget_set_margin_bottom(anchor, 6);
	gtk_box_append(GTK_BOX(box), anchor);
	GdkSurface *surface = NULL;
	present_window(window, &surface);

	GtkWidget *popover = gtk_popover_new();
	GtkWidget *content = gtk_box_new(GTK_ORIENTATION_VERTICAL, 2);
	for (int i = 0; i < 14; i++) {
		char buf[32];
		snprintf(buf, sizeof(buf), "Tall row %d", i);
		gtk_box_append(GTK_BOX(content), gtk_label_new(buf));
	}
	gtk_popover_set_child(GTK_POPOVER(popover), content);
	gtk_popover_set_position(GTK_POPOVER(popover), GTK_POS_BOTTOM);
	g_object_ref_sink(popover);
	gtk_widget_set_parent(popover, anchor);
	CHECK(gtk_widget_has_css_class(popover, "background"));

	/* CSS arrow node exists and is visible while has-arrow is true. */
	GtkWidget *arrow = find_child_by_css_name(popover, "arrow");
	CHECK(arrow != NULL);
	CHECK(gtk_widget_get_parent(arrow) == popover);

	gtk_popover_popup(GTK_POPOVER(popover));
	gdk_display_sync(gdk_surface_get_display(surface));
	CHECK(gtk_widget_get_visible(popover));
	graphene_rect_t pb;
	CHECK(gtk_widget_compute_bounds(popover, window, &pb));
	/* Tall contents are clamped inside the window and flipped above anchor. */
	CHECK(pb.origin.x >= -0.5f && pb.origin.y >= -0.5f);
	CHECK(pb.origin.x + pb.size.width <= 220.5f);
	CHECK(pb.origin.y + pb.size.height <= 180.5f);
	CHECK(gtk_widget_get_height(popover) <= 180);
	CHECK(gtk_widget_get_visible(arrow));
	GtkWidget *scroller = find_child_by_css_name(popover, "scrolledwindow");
	CHECK(scroller != NULL);
	GtkAdjustment *vadj = gtk_scrolled_window_get_vadjustment(GTK_SCROLLED_WINDOW(scroller));
	CHECK(vadj != NULL);
	CHECK(gtk_adjustment_get_upper(vadj) > gtk_adjustment_get_page_size(vadj));
	/* Scrolling over the popover changes the vertical adjustment. */
	double cx = pb.origin.x + pb.size.width / 2;
	double cy = pb.origin.y + pb.size.height / 2;
	gdk_headless_inject_scroll_ex(surface, cx, cy, 0.0, 2.0, GDK_SCROLL_DOWN,
				      GDK_SCROLL_UNIT_WHEEL, FALSE);
	gdk_display_sync(gdk_surface_get_display(surface));
	CHECK(gtk_adjustment_get_value(vadj) > 0.0);

	/* has-arrow FALSE hides the arrow node and shrinks the tail reserve. */
	gtk_popover_popdown(GTK_POPOVER(popover));
	gtk_popover_set_has_arrow(GTK_POPOVER(popover), FALSE);
	gtk_popover_popup(GTK_POPOVER(popover));
	gdk_display_sync(gdk_surface_get_display(surface));
	CHECK(!gtk_widget_get_visible(arrow));

	/* Pointing-to and offsets keep the popover inside a tiny window. */
	gtk_popover_popdown(GTK_POPOVER(popover));
	gtk_window_set_default_size(GTK_WINDOW(window), 140, 120);
	gtk_widget_set_halign(anchor, GTK_ALIGN_START);
	gtk_widget_set_valign(anchor, GTK_ALIGN_START);
	gtk_widget_set_margin_start(anchor, 4);
	gtk_widget_set_margin_top(anchor, 4);
	gdk_display_sync(gdk_surface_get_display(surface));
	GdkRectangle pt = { 0, 0, 20, 10 };
	gtk_popover_set_pointing_to(GTK_POPOVER(popover), &pt);
	gtk_popover_set_position(GTK_POPOVER(popover), GTK_POS_RIGHT);
	gtk_popover_set_has_arrow(GTK_POPOVER(popover), TRUE);
	gtk_popover_set_offset(GTK_POPOVER(popover), 0, 0);
	gtk_popover_popup(GTK_POPOVER(popover));
	gdk_display_sync(gdk_surface_get_display(surface));
	CHECK(gtk_widget_compute_bounds(popover, window, &pb));
	CHECK(pb.origin.x >= 0.0f && pb.origin.y >= 0.0f);
	CHECK(pb.origin.x + pb.size.width <= 140.5f);
	CHECK(pb.origin.y + pb.size.height <= 120.5f);

	gtk_popover_popdown(GTK_POPOVER(popover));
	gtk_widget_unparent(popover);
	g_object_unref(popover);
	gtk_window_destroy(GTK_WINDOW(window));
}

/* ------------------------------------------------------------------ */
/* Full GtkPopoverMenu: sections, markup, icons, accel, state, update  */
/* ------------------------------------------------------------------ */

static int full_ping_count;
static int full_sub_count;
static int full_check_count;
static int full_choice_count;
static char full_choice_target[32];
static int full_target_count;
static char full_target_value[32];

static void full_on_ping(GSimpleAction *a, GVariant *p, gpointer d)
{
	(void)a; (void)p; (void)d; full_ping_count++;
}
static void full_on_sub(GSimpleAction *a, GVariant *p, gpointer d)
{
	(void)a; (void)p; (void)d; full_sub_count++;
}
static void full_on_check(GSimpleAction *a, GVariant *p, gpointer d)
{
	(void)a; (void)p; (void)d; full_check_count++;
}
static void full_on_choice(GSimpleAction *a, GVariant *p, gpointer d)
{
	(void)d;
	if (p && g_variant_is_of_type(p, G_VARIANT_TYPE_STRING)) {
		g_strlcpy(full_choice_target, g_variant_get_string(p, NULL),
			  sizeof(full_choice_target));
		g_simple_action_set_state(a, p);
	}
	full_choice_count++;
}
static void full_on_target(GSimpleAction *a, GVariant *p, gpointer d)
{
	(void)a; (void)d;
	full_target_count++;
	if (p && g_variant_is_of_type(p, G_VARIANT_TYPE_STRING))
		g_strlcpy(full_target_value, g_variant_get_string(p, NULL),
			  sizeof(full_target_value));
}

static GtkWidget *find_label_by_text(GtkWidget *root, const char *text)
{
	if (!root)
		return NULL;
	if (GTK_IS_LABEL(root) && g_strcmp0(gtk_label_get_text(GTK_LABEL(root)), text) == 0)
		return root;
	for (GtkWidget *c = gtk_widget_get_first_child(root); c;
	     c = gtk_widget_get_next_sibling(c)) {
		GtkWidget *r = find_label_by_text(c, text);
		if (r)
			return r;
	}
	return NULL;
}

static GtkWidget *find_descendant_by_css(GtkWidget *root, const char *css_name)
{
	if (!root)
		return NULL;
	if (g_strcmp0(gtk_widget_get_css_name(root), css_name) == 0)
		return root;
	for (GtkWidget *c = gtk_widget_get_first_child(root); c;
	     c = gtk_widget_get_next_sibling(c)) {
		GtkWidget *r = find_descendant_by_css(c, css_name);
		if (r)
			return r;
	}
	return NULL;
}

static void test_popover_menu_full(void)
{
	full_ping_count = full_sub_count = full_check_count = full_choice_count = 0;
	full_target_count = 0;
	full_choice_target[0] = full_target_value[0] = '\0';
	gboolean check_enabled = TRUE;
	GSimpleActionGroup *group = g_simple_action_group_new();
	GSimpleAction *ping = g_simple_action_new("ping", NULL);
	g_signal_connect(ping, "activate", G_CALLBACK(full_on_ping), NULL);
	g_action_map_add_action(G_ACTION_MAP(group), G_ACTION(ping));
	GSimpleAction *sub = g_simple_action_new("sub", NULL);
	g_signal_connect(sub, "activate", G_CALLBACK(full_on_sub), NULL);
	g_action_map_add_action(G_ACTION_MAP(group), G_ACTION(sub));
	GSimpleAction *check = g_simple_action_new_stateful("check", NULL,
							    g_variant_new_boolean(FALSE));
	g_signal_connect(check, "activate", G_CALLBACK(full_on_check), NULL);
	g_action_map_add_action(G_ACTION_MAP(group), G_ACTION(check));
	GSimpleAction *choice = g_simple_action_new_stateful("choice", G_VARIANT_TYPE_STRING,
							      g_variant_new_string("a"));
	g_signal_connect(choice, "activate", G_CALLBACK(full_on_choice), NULL);
	g_action_map_add_action(G_ACTION_MAP(group), G_ACTION(choice));
	GSimpleAction *target = g_simple_action_new("target", G_VARIANT_TYPE_STRING);
	g_signal_connect(target, "activate", G_CALLBACK(full_on_target), NULL);
	g_action_map_add_action(G_ACTION_MAP(group), G_ACTION(target));
	GSimpleAction *disabled = g_simple_action_new("disabled", NULL);
	g_simple_action_set_enabled(disabled, FALSE);
	g_action_map_add_action(G_ACTION_MAP(group), G_ACTION(disabled));

	GMenu *menu = g_menu_new();
	GMenu *s1 = g_menu_new();
	GMenuItem *ping_item = g_menu_item_new("_Ping", "test.ping");
	g_menu_item_set_attribute(ping_item, "icon", "s", "document-open-symbolic");
	g_menu_item_set_attribute(ping_item, "accel", "s", "Ctrl+F");
	g_menu_append_item(s1, ping_item);
	g_object_unref(ping_item);
	GMenuItem *disabled_item = g_menu_item_new("Disabled", "test.disabled");
	g_menu_append_item(s1, disabled_item);
	g_object_unref(disabled_item);
	GMenuItem *markup_item = g_menu_item_new("<b>Bold</b>", "test.ping");
	g_menu_item_set_attribute(markup_item, "use-markup", "b", TRUE);
	g_menu_append_item(s1, markup_item);
	g_object_unref(markup_item);
	g_menu_append_section(menu, NULL, G_MENU_MODEL(s1));

	GMenu *s2 = g_menu_new();
	GMenuItem *check_item = g_menu_item_new("Check", "test.check");
	g_menu_append_item(s2, check_item);
	g_object_unref(check_item);
	GMenuItem *ca = g_menu_item_new("Choice A", NULL);
	g_menu_item_set_action_and_target_value(ca, "test.choice", g_variant_new_string("a"));
	g_menu_append_item(s2, ca);
	g_object_unref(ca);
	GMenuItem *cb = g_menu_item_new("Choice B", NULL);
	g_menu_item_set_action_and_target_value(cb, "test.choice", g_variant_new_string("b"));
	g_menu_append_item(s2, cb);
	g_object_unref(cb);
	GMenuItem *tg = g_menu_item_new("Target", NULL);
	g_menu_item_set_action_and_target_value(tg, "test.target", g_variant_new_string("payload"));
	g_menu_append_item(s2, tg);
	g_object_unref(tg);
	GMenuItem *hidden = g_menu_item_new("Missing Action", "test.missing");
	g_menu_item_set_attribute(hidden, "hidden-when", "s", "action-missing");
	g_menu_append_item(s2, hidden);
	g_object_unref(hidden);
	g_menu_append_section(menu, "Second Group", G_MENU_MODEL(s2));

	GMenu *s3 = g_menu_new();
	GMenu *submenu = g_menu_new();
	GMenuItem *sp = g_menu_item_new("Sub Ping", "test.sub");
	g_menu_append_item(submenu, sp);
	g_object_unref(sp);
	GMenuItem *sub_entry = g_menu_item_new("Submenu", NULL);
	g_menu_item_set_submenu(sub_entry, G_MENU_MODEL(submenu));
	g_menu_append_item(s3, sub_entry);
	g_object_unref(sub_entry);
	g_object_unref(submenu);
	g_menu_append_section(menu, NULL, G_MENU_MODEL(s3));

	GMenu *custom_menu = g_menu_new();
	GMenuItem *custom_item = g_menu_item_new(NULL, NULL);
	g_menu_item_set_attribute(custom_item, "custom", "s", "slot");
	g_menu_append_item(custom_menu, custom_item);
	g_object_unref(custom_item);
	g_menu_append_section(menu, NULL, G_MENU_MODEL(custom_menu));
	g_object_unref(custom_menu);
	g_object_unref(s1);
	g_object_unref(s2);
	g_object_unref(s3);

	GtkWidget *window = gtk_window_new();
	gtk_window_set_default_size(GTK_WINDOW(window), 360, 460);
	GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
	gtk_window_set_child(GTK_WINDOW(window), box);
	gtk_widget_insert_action_group(box, "test", G_ACTION_GROUP(group));
	GtkWidget *menubutton = gtk_menu_button_new();
	gtk_menu_button_set_label(GTK_MENU_BUTTON(menubutton), "Menu");
	gtk_menu_button_set_menu_model(GTK_MENU_BUTTON(menubutton), G_MENU_MODEL(menu));
	gtk_box_append(GTK_BOX(box), menubutton);
	GtkWidget *popover = GTK_WIDGET(gtk_menu_button_get_popover(GTK_MENU_BUTTON(menubutton)));
	GtkWidget *custom = gtk_label_new("custom-content");
	g_object_ref_sink(custom);
	CHECK(gtk_popover_menu_add_child(GTK_POPOVER_MENU(popover), custom, "slot"));
	GdkSurface *surface = NULL;
	present_window(window, &surface);
	gtk_menu_button_popup(GTK_MENU_BUTTON(menubutton));
	gdk_display_sync(gdk_surface_get_display(surface));
	CHECK(gtk_widget_get_visible(popover));

	/* Custom child is mixed into the generated menu. */
	CHECK(find_child_by_css_name(popover, "label") != NULL);
	CHECK(find_label_by_text(popover, "custom-content") == custom);

	/* Section labels and visible separators: separators exist only between
	 * visible sections. */
	GtkWidget *title = find_label_by_text(popover, "Second Group");
	CHECK(title != NULL);
	CHECK(gtk_widget_get_visible(title));
	GtkWidget *missing = find_model_button(popover, "Missing Action");
	CHECK(missing == NULL || !gtk_widget_get_visible(missing));
	int vis_seps = count_visible_by_css(popover, "separator");
	CHECK(vis_seps >= 2);

	/* Mnemonic stripping, markup, icon and accelerator children. */
	GtkWidget *ping_btn = find_model_button(popover, "_Ping");
	CHECK(ping_btn != NULL);
	char *icon = NULL;
	g_object_get(ping_btn, "icon-name", &icon, NULL);
	CHECK(g_strcmp0(icon, "document-open-symbolic") == 0);
	g_free(icon);
	GtkWidget *accel_label = find_descendant_by_css(ping_btn, "accelerator");
	CHECK(accel_label != NULL && GTK_IS_LABEL(accel_label));
	CHECK(g_strcmp0(gtk_label_get_text(GTK_LABEL(accel_label)), "Ctrl+F") == 0);
	GtkWidget *bold = find_model_button(popover, "<b>Bold</b>");
	CHECK(bold != NULL);
	gboolean use_markup = FALSE;
	g_object_get(bold, "use-markup", &use_markup, NULL);
	CHECK(use_markup);

	/* Disabled item is insensitive and does not activate. */
	GtkWidget *disabled_btn = find_model_button(popover, "Disabled");
	CHECK(disabled_btn != NULL);
	CHECK(!gtk_widget_is_sensitive(disabled_btn));
	int before_ping = full_ping_count;
	double dx = 0, dy = 0;
	CHECK(bounds_center(disabled_btn, window, &dx, &dy));
	click_at(window, surface, dx, dy);
	CHECK(full_ping_count == before_ping);
	CHECK(gtk_widget_get_visible(popover));

	/* Action target variants and stateful check/radio roles. */
	GtkWidget *check_btn = find_model_button(popover, "Check");
	GtkWidget *choice_a = find_model_button(popover, "Choice A");
	GtkWidget *choice_b = find_model_button(popover, "Choice B");
	GtkWidget *target_btn = find_model_button(popover, "Target");
	CHECK(check_btn && choice_a && choice_b && target_btn);
	int role = -1;
	gboolean active = FALSE;
	g_object_get(check_btn, "role", &role, "active", &active, NULL);
	CHECK(role == 1 && !active);
	g_object_get(choice_a, "role", &role, "active", &active, NULL);
	CHECK(role == 2 && active);
	g_object_get(choice_b, "role", &role, "active", &active, NULL);
	CHECK(role == 2 && !active);
	g_object_get(check_btn, "active", &active, NULL);
	(void)check_enabled;
	CHECK(gtk_widget_get_accessible_role(check_btn) ==
	      GTK_ACCESSIBLE_ROLE_MENU_ITEM_CHECKBOX);

	/* Choice B expects stateful action with target parameter. */
	double bx = 0, by = 0;
	CHECK(bounds_center(choice_b, window, &bx, &by));
	click_at(window, surface, bx, by);
	CHECK(full_choice_count == 1);
	CHECK(g_strcmp0(full_choice_target, "b") == 0);
	CHECK(!gtk_widget_get_visible(popover));

	/* Reopen; target action with target parameter activates payload. */
	gtk_menu_button_popup(GTK_MENU_BUTTON(menubutton));
	gdk_display_sync(gdk_surface_get_display(surface));
	target_btn = find_model_button(popover, "Target");
	CHECK(target_btn != NULL);
	double tx = 0, ty = 0;
	CHECK(bounds_center(target_btn, window, &tx, &ty));
	click_at(window, surface, tx, ty);
	CHECK(full_target_count == 1);
	CHECK(g_strcmp0(full_target_value, "payload") == 0);
	CHECK(!gtk_widget_get_visible(popover));

	/* Keyboard: Space on a check item keeps the menu open and activates it. */
	gtk_menu_button_popup(GTK_MENU_BUTTON(menubutton));
	gdk_display_sync(gdk_surface_get_display(surface));
	check_btn = find_model_button(popover, "Check");
	CHECK(check_btn != NULL);
	gtk_widget_grab_focus(check_btn);
	int before_check = full_check_count;
	gdk_headless_inject_key(surface, TRUE, KEY_space);
	gdk_headless_inject_key(surface, FALSE, KEY_space);
	CHECK(full_check_count == before_check + 1);
	CHECK(gtk_widget_get_visible(popover));

	/* Accelerator label triggers the corresponding item. */
	before_ping = full_ping_count;
	gdk_headless_inject_key_full(surface, TRUE, 'f', GDK_CONTROL_MASK);
	gdk_headless_inject_key_full(surface, FALSE, 'f', GDK_CONTROL_MASK);
	CHECK(full_ping_count == before_ping + 1);
	CHECK(!gtk_widget_get_visible(popover));

	/* Dynamic items-changed updates rebuild the open menu. */
	{
		GMenuItem *late = g_menu_item_new("Late", "test.ping");
		g_menu_append_item(s1, late);
		g_object_unref(late);
	}
	gtk_menu_button_popup(GTK_MENU_BUTTON(menubutton));
	gdk_display_sync(gdk_surface_get_display(surface));
	CHECK(find_model_button(popover, "Late") != NULL);
	CHECK(find_model_button(popover, "Disabled") != NULL);

	/* Sliding submenu: open with Right, go back with Left, Escape closes. */
	GtkWidget *sub_btn = find_model_button(popover, "Submenu");
	CHECK(sub_btn != NULL);
	gtk_widget_grab_focus(sub_btn);
	gdk_headless_inject_key(surface, TRUE, GDK_KEY_Right);
	gdk_headless_inject_key(surface, FALSE, GDK_KEY_Right);
	gdk_display_sync(gdk_surface_get_display(surface));
	char *subname = NULL;
	g_object_get(popover, "visible-submenu", &subname, NULL);
	CHECK(g_strcmp0(subname, "Submenu") == 0);
	g_free(subname);
	GtkWidget *sub_ping = find_model_button(popover, "Sub Ping");
	CHECK(sub_ping != NULL && gtk_widget_get_width(sub_ping) > 0);
	gdk_headless_inject_key(surface, TRUE, GDK_KEY_Left);
	gdk_headless_inject_key(surface, FALSE, GDK_KEY_Left);
	gdk_display_sync(gdk_surface_get_display(surface));
	g_object_get(popover, "visible-submenu", &subname, NULL);
	CHECK(g_strcmp0(subname, "main") == 0);
	g_free(subname);
	CHECK(gtk_window_get_focus(GTK_WINDOW(window)) == sub_btn);
	gdk_headless_inject_key(surface, TRUE, KEY_Escape);
	gdk_headless_inject_key(surface, FALSE, KEY_Escape);
	gdk_display_sync(gdk_surface_get_display(surface));
	CHECK(!gtk_widget_get_visible(popover));
	CHECK(!gtk_widget_is_focus(sub_btn));

	/* Dynamic update while a submenu page is open preserves that page. */
	{
		GMenuItem *second = g_menu_item_new("Second", "test.ping");
		g_menu_append_item(s3, second);
		g_object_unref(second);
	}
	gtk_menu_button_popup(GTK_MENU_BUTTON(menubutton));
	gdk_display_sync(gdk_surface_get_display(surface));
	GtkWidget *sub_btn2 = find_model_button(popover, "Submenu");
	CHECK(sub_btn2 != NULL);
	gtk_widget_grab_focus(sub_btn2);
	gdk_headless_inject_key(surface, TRUE, GDK_KEY_Right);
	gdk_headless_inject_key(surface, FALSE, GDK_KEY_Right);
	gdk_display_sync(gdk_surface_get_display(surface));
	{
		GMenuItem *third = g_menu_item_new("Third", "test.ping");
		g_menu_append_item(s3, third);
		g_object_unref(third);
	}
	gdk_display_sync(gdk_surface_get_display(surface));
	g_object_get(popover, "visible-submenu", &subname, NULL);
	CHECK(g_strcmp0(subname, "Submenu") == 0);
	g_free(subname);
	CHECK(find_model_button(popover, "Third") != NULL);
	gtk_menu_button_popdown(GTK_MENU_BUTTON(menubutton));

	gtk_widget_unparent(custom);
	g_object_unref(custom);
	g_object_unref(menu);
	gtk_window_destroy(GTK_WINDOW(window));
	g_object_unref(ping);
	g_object_unref(sub);
	g_object_unref(check);
	g_object_unref(choice);
	g_object_unref(target);
	g_object_unref(disabled);
	g_object_unref(group);
}

/* ------------------------------------------------------------------ */
/* Nested popover menus + hover + builder custom children              */
/* ------------------------------------------------------------------ */

static void test_popover_menu_nested_and_builder(void)
{
	GSimpleActionGroup *group = g_simple_action_group_new();
	GSimpleAction *sub = g_simple_action_new("sub", NULL);
	g_signal_connect(sub, "activate", G_CALLBACK(full_on_sub), NULL);
	g_action_map_add_action(G_ACTION_MAP(group), G_ACTION(sub));
	GMenu *menu = g_menu_new();
	GMenu *submenu = g_menu_new();
	{
		GMenuItem *np = g_menu_item_new("Nested Ping", "test.sub");
		g_menu_append_item(submenu, np);
		g_object_unref(np);
	}
	GMenuItem *more = g_menu_item_new("More", NULL);
	g_menu_item_set_submenu(more, G_MENU_MODEL(submenu));
	g_menu_append_item(menu, more);
	g_object_unref(more);
	g_object_unref(submenu);
	{
		GMenuItem *leaf = g_menu_item_new("Leaf", "test.sub");
		g_menu_append_item(menu, leaf);
		g_object_unref(leaf);
	}

	GtkWidget *window = gtk_window_new();
	gtk_window_set_default_size(GTK_WINDOW(window), 420, 300);
	GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
	gtk_window_set_child(GTK_WINDOW(window), box);
	gtk_widget_insert_action_group(box, "test", G_ACTION_GROUP(group));
	GtkWidget *anchor = gtk_button_new_with_label("Anchor");
	gtk_box_append(GTK_BOX(box), anchor);
	GtkWidget *nested = gtk_popover_menu_new_from_model_full(G_MENU_MODEL(menu),
								 GTK_POPOVER_MENU_NESTED);
	CHECK(gtk_popover_menu_get_flags(GTK_POPOVER_MENU(nested)) == GTK_POPOVER_MENU_NESTED);
	g_object_ref_sink(nested);
	gtk_widget_set_parent(nested, anchor);
	GdkSurface *surface = NULL;
	present_window(window, &surface);
	int before_sub = full_sub_count;
	gtk_popover_popup(GTK_POPOVER(nested));
	gdk_display_sync(gdk_surface_get_display(surface));
	CHECK(gtk_widget_get_visible(nested));
	GtkWidget *more_btn = find_model_button(nested, "More");
	CHECK(more_btn != NULL);
	GtkPopover *child = NULL;
	g_object_get(more_btn, "popover", &child, NULL);
	CHECK(child != NULL);
	CHECK(!gtk_widget_get_visible(GTK_WIDGET(child)));

	/* Hovering opens the nested submenu without closing the parent menu. */
	graphene_rect_t mb;
	CHECK(gtk_widget_compute_bounds(more_btn, window, &mb));
	gdk_headless_inject_pointer_motion(surface, mb.origin.x + mb.size.width / 2.0f,
					   mb.origin.y + mb.size.height / 2.0f);
	gdk_display_sync(gdk_surface_get_display(surface));
	CHECK(gtk_widget_get_visible(GTK_WIDGET(child)));
	CHECK(gtk_widget_get_visible(nested));

	/* Escape pops the topmost popover; cascade-popdown closes the parent chain. */
	gdk_headless_inject_key(surface, TRUE, KEY_Escape);
	gdk_headless_inject_key(surface, FALSE, KEY_Escape);
	gdk_display_sync(gdk_surface_get_display(surface));
	CHECK(!gtk_widget_get_visible(GTK_WIDGET(child)));
	CHECK(!gtk_widget_get_visible(nested));

	/* Reopen; Right opens child, Left closes only the child back to parent. */
	gtk_popover_popup(GTK_POPOVER(nested));
	gdk_display_sync(gdk_surface_get_display(surface));
	CHECK(gtk_widget_get_visible(nested));
	more_btn = find_model_button(nested, "More");
	CHECK(more_btn != NULL);
	gtk_widget_grab_focus(more_btn);
	gdk_headless_inject_key(surface, TRUE, GDK_KEY_Right);
	gdk_headless_inject_key(surface, FALSE, GDK_KEY_Right);
	gdk_display_sync(gdk_surface_get_display(surface));
	CHECK(gtk_widget_get_visible(GTK_WIDGET(child)));
	gdk_headless_inject_key(surface, TRUE, GDK_KEY_Left);
	gdk_headless_inject_key(surface, FALSE, GDK_KEY_Left);
	gdk_display_sync(gdk_surface_get_display(surface));
	CHECK(!gtk_widget_get_visible(GTK_WIDGET(child)));
	CHECK(gtk_widget_get_visible(nested));
	CHECK(gtk_window_get_focus(GTK_WINDOW(window)) == more_btn);

	/* Activating a leaf inside the nested submenu cascades the whole chain. */
	gtk_widget_grab_focus(more_btn);
	gdk_headless_inject_key(surface, TRUE, GDK_KEY_Right);
	gdk_headless_inject_key(surface, FALSE, GDK_KEY_Right);
	gdk_display_sync(gdk_surface_get_display(surface));
	CHECK(gtk_widget_get_visible(GTK_WIDGET(child)));
	GtkWidget *np = find_model_button(GTK_WIDGET(child), "Nested Ping");
	CHECK(np != NULL);
	double nx = 0, ny = 0;
	CHECK(bounds_center(np, window, &nx, &ny));
	click_at(window, surface, nx, ny);
	CHECK(full_sub_count == before_sub + 1);
	CHECK(!gtk_widget_get_visible(GTK_WIDGET(child)));
	CHECK(!gtk_widget_get_visible(nested));
	g_clear_object(&child);
	gtk_widget_unparent(nested);
	g_object_unref(nested);

	/* Builder <child type="id"> attaches custom children to PopoverMenu. */
	const char *xml =
		"<interface>"
		"  <menu id=\"m\">"
		"    <section><item><attribute name=\"custom\">custom-row</attribute></item></section>"
		"    <section><item><attribute name=\"label\">Builder Item</attribute>"
		"      <attribute name=\"action\">test.sub</attribute></item></section>"
		"  </menu>"
		"  <object class=\"GtkPopoverMenu\" id=\"pm\">"
		"    <property name=\"menu-model\">m</property>"
		"    <child type=\"custom-row\">"
		"      <object class=\"GtkLabel\" id=\"custom-label\">"
		"        <property name=\"label\">builder-custom</property>"
		"      </object>"
		"    </child>"
		"  </object>"
		"</interface>";
	GtkBuilder *builder = gtk_builder_new();
	GError *error = NULL;
	CHECK(gtk_builder_add_from_string(builder, xml, -1, &error));
	if (error) {
		g_warning("builder error: %s", error->message);
		g_clear_error(&error);
	}
	GtkWidget *pm = GTK_WIDGET(gtk_builder_get_object(builder, "pm"));
	GtkWidget *custom_label = GTK_WIDGET(gtk_builder_get_object(builder, "custom-label"));
	CHECK(pm != NULL && custom_label != NULL);
	if (pm) {
		gtk_widget_set_parent(pm, anchor);
		gtk_popover_popup(GTK_POPOVER(pm));
		gdk_display_sync(gdk_surface_get_display(surface));
		CHECK(find_model_button(pm, "Builder Item") != NULL);
		CHECK(find_label_by_text(pm, "builder-custom") == custom_label);
		gtk_popover_popdown(GTK_POPOVER(pm));
		gtk_widget_unparent(pm);
	}
	g_object_unref(builder);
	g_object_unref(menu);
	gtk_window_destroy(GTK_WINDOW(window));
	g_object_unref(sub);
	g_object_unref(group);
}

/* ------------------------------------------------------------------ */
/* MenuButton extra + PopoverBin                                       */
/* ------------------------------------------------------------------ */

static int create_popup_calls;
static void create_popup_cb(GtkMenuButton *button, gpointer data)
{
	(void)data;
	create_popup_calls++;
	GtkWidget *pop = gtk_popover_new();
	gtk_popover_set_child(GTK_POPOVER(pop), gtk_label_new("created"));
	gtk_menu_button_set_popover(button, pop);
}

static void test_menu_button_and_popover_bin(void)
{
	create_popup_calls = 0;
	GtkWidget *window = gtk_window_new();
	gtk_window_set_default_size(GTK_WINDOW(window), 300, 220);
	GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
	gtk_window_set_child(GTK_WINDOW(window), box);
	GdkSurface *surface = NULL;
	present_window(window, &surface);

	GtkWidget *mb = gtk_menu_button_new();
	CHECK(g_strcmp0(gtk_widget_get_css_name(mb), "menubutton") == 0);
	CHECK(gtk_menu_button_get_direction(GTK_MENU_BUTTON(mb)) == GTK_ARROW_DOWN);
	CHECK(!gtk_widget_is_sensitive(mb)); /* disabled without popover */
	gtk_menu_button_set_label(GTK_MENU_BUTTON(mb), "Open");
	CHECK(g_strcmp0(gtk_menu_button_get_label(GTK_MENU_BUTTON(mb)), "Open") == 0);
	gtk_menu_button_set_icon_name(GTK_MENU_BUTTON(mb), "open-menu-symbolic");
	CHECK(g_strcmp0(gtk_menu_button_get_icon_name(GTK_MENU_BUTTON(mb)),
			"open-menu-symbolic") == 0);
	CHECK(gtk_menu_button_get_label(GTK_MENU_BUTTON(mb)) == NULL);
	gtk_menu_button_set_direction(GTK_MENU_BUTTON(mb), GTK_ARROW_UP);
	CHECK(gtk_menu_button_get_direction(GTK_MENU_BUTTON(mb)) == GTK_ARROW_UP);
	gtk_menu_button_set_always_show_arrow(GTK_MENU_BUTTON(mb), TRUE);
	CHECK(gtk_menu_button_get_always_show_arrow(GTK_MENU_BUTTON(mb)));
	gtk_menu_button_set_use_underline(GTK_MENU_BUTTON(mb), TRUE);
	CHECK(gtk_menu_button_get_use_underline(GTK_MENU_BUTTON(mb)));
	gtk_menu_button_set_has_frame(GTK_MENU_BUTTON(mb), FALSE);
	CHECK(!gtk_menu_button_get_has_frame(GTK_MENU_BUTTON(mb)));
	gtk_menu_button_set_primary(GTK_MENU_BUTTON(mb), TRUE);
	CHECK(gtk_menu_button_get_primary(GTK_MENU_BUTTON(mb)));
	gtk_menu_button_set_can_shrink(GTK_MENU_BUTTON(mb), TRUE);
	CHECK(gtk_menu_button_get_can_shrink(GTK_MENU_BUTTON(mb)));
	gtk_menu_button_set_can_shrink(GTK_MENU_BUTTON(mb), FALSE);
	gtk_menu_button_set_primary(GTK_MENU_BUTTON(mb), FALSE);
	gtk_menu_button_set_has_frame(GTK_MENU_BUTTON(mb), TRUE);
	gtk_menu_button_set_direction(GTK_MENU_BUTTON(mb), GTK_ARROW_DOWN);

	GtkWidget *custom = gtk_label_new("Custom");
	gtk_menu_button_set_child(GTK_MENU_BUTTON(mb), custom);
	CHECK(gtk_menu_button_get_child(GTK_MENU_BUTTON(mb)) == custom);
	CHECK(gtk_menu_button_get_label(GTK_MENU_BUTTON(mb)) == NULL);
	CHECK(gtk_menu_button_get_icon_name(GTK_MENU_BUTTON(mb)) == NULL);
	gtk_menu_button_set_child(GTK_MENU_BUTTON(mb), NULL);
	CHECK(gtk_menu_button_get_child(GTK_MENU_BUTTON(mb)) == NULL);

	gtk_menu_button_set_create_popup_func(GTK_MENU_BUTTON(mb), create_popup_cb, NULL, NULL);
	CHECK(gtk_widget_is_sensitive(mb));
	gtk_box_append(GTK_BOX(box), mb);
	present_window(window, &surface);
	double x = 0, y = 0;
	CHECK(bounds_center(mb, window, &x, &y));
	click_at(window, surface, x, y);
	CHECK(create_popup_calls == 1);
	CHECK(gtk_menu_button_get_popover(GTK_MENU_BUTTON(mb)) != NULL);
	CHECK(gtk_menu_button_get_active(GTK_MENU_BUTTON(mb)));
	CHECK(gtk_widget_get_visible(GTK_WIDGET(gtk_menu_button_get_popover(
		GTK_MENU_BUTTON(mb)))));
	gtk_menu_button_popdown(GTK_MENU_BUTTON(mb));
	CHECK(!gtk_menu_button_get_active(GTK_MENU_BUTTON(mb)));
	/* Activate action toggles again using the existing popover. */
	CHECK(gtk_widget_activate(mb));
	CHECK(gtk_menu_button_get_active(GTK_MENU_BUTTON(mb)));
	CHECK(gtk_widget_activate(mb));
	CHECK(!gtk_menu_button_get_active(GTK_MENU_BUTTON(mb)));
	/* Without a popover or create_popup_func the button is insensitive. */
	gtk_menu_button_set_popover(GTK_MENU_BUTTON(mb), NULL);
	CHECK(gtk_widget_is_sensitive(mb)); /* create_popup_func still set */
	gtk_menu_button_set_create_popup_func(GTK_MENU_BUTTON(mb), NULL, NULL, NULL);
	CHECK(!gtk_widget_is_sensitive(mb));
	/* Explicit set_active / get_active. */
	GtkWidget *pop = gtk_popover_new();
	gtk_menu_button_set_popover(GTK_MENU_BUTTON(mb), pop);
	CHECK(gtk_menu_button_get_popover(GTK_MENU_BUTTON(mb)) == GTK_POPOVER(pop));
	CHECK(gtk_widget_is_sensitive(mb));
	gtk_menu_button_set_active(GTK_MENU_BUTTON(mb), TRUE);
	CHECK(gtk_menu_button_get_active(GTK_MENU_BUTTON(mb)));
	CHECK(gtk_widget_get_visible(pop));
	gtk_menu_button_set_active(GTK_MENU_BUTTON(mb), FALSE);
	CHECK(!gtk_menu_button_get_active(GTK_MENU_BUTTON(mb)));

	/* PopoverBin. */
	GtkWidget *bin = gtk_popover_bin_new();
	CHECK(g_strcmp0(gtk_widget_get_css_name(bin), "popoverbin") == 0);
	GtkWidget *binchild = gtk_label_new("bin child");
	gtk_popover_bin_set_child(GTK_POPOVER_BIN(bin), binchild);
	CHECK(gtk_popover_bin_get_child(GTK_POPOVER_BIN(bin)) == binchild);
	CHECK(!gtk_popover_bin_get_handle_input(GTK_POPOVER_BIN(bin)));
	gtk_popover_bin_set_handle_input(GTK_POPOVER_BIN(bin), TRUE);
	CHECK(gtk_popover_bin_get_handle_input(GTK_POPOVER_BIN(bin)));
	GMenu *bmenu = g_menu_new();
	GMenuItem *bitem = g_menu_item_new("Bin Item", "test.ping");
	g_menu_append_item(bmenu, bitem);
	g_object_unref(bitem);
	gtk_popover_bin_set_menu_model(GTK_POPOVER_BIN(bin), G_MENU_MODEL(bmenu));
	CHECK(gtk_popover_bin_get_menu_model(GTK_POPOVER_BIN(bin)) == G_MENU_MODEL(bmenu));
	GtkWidget *binpop = gtk_popover_bin_get_popover(GTK_POPOVER_BIN(bin));
	CHECK(binpop != NULL && GTK_IS_POPOVER_MENU(binpop));
	gtk_box_append(GTK_BOX(box), bin);
	present_window(window, &surface);
	CHECK(gtk_widget_activate_action(bin, "menu.popup", NULL));
	gdk_display_sync(gdk_surface_get_display(surface));
	CHECK(gtk_widget_get_visible(binpop));
	CHECK(gtk_widget_has_css_class(binchild, "has-open-popup"));
	gtk_popover_bin_popdown(GTK_POPOVER_BIN(bin));
	CHECK(!gtk_widget_get_visible(binpop));
	CHECK(!gtk_widget_has_css_class(binchild, "has-open-popup"));
	GtkWidget *custompop = gtk_popover_new();
	gtk_popover_bin_set_popover(GTK_POPOVER_BIN(bin), custompop);
	CHECK(gtk_popover_bin_get_popover(GTK_POPOVER_BIN(bin)) == custompop);
	CHECK(gtk_popover_bin_get_menu_model(GTK_POPOVER_BIN(bin)) == NULL);
	gtk_popover_bin_popup(GTK_POPOVER_BIN(bin));
	gdk_display_sync(gdk_surface_get_display(surface));
	CHECK(gtk_widget_get_visible(custompop));
	gtk_popover_bin_popdown(GTK_POPOVER_BIN(bin));
	CHECK(!gtk_widget_get_visible(custompop));
	g_object_unref(bmenu);

	gtk_window_destroy(GTK_WINDOW(window));
}

int main(void)
{
	if (!gtk_init_check())
		return 77;
	test_widget_helpers();
	test_tick_callbacks();
	test_actions();
	test_popover();
	test_popover_menu_and_modelbutton();
	test_popover_geometry_and_scrolling();
	test_popover_menu_full();
	test_popover_menu_nested_and_builder();
	test_menu_button_and_popover_bin();
	if (failures) {
		fprintf(stderr, "test-popover-actions: %d failure(s)\n", failures);
		return 1;
	}
	printf("test-popover-actions: all checks passed\n");
	return 0;
}
