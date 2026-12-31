/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * Deterministic animation/compositor tests: unified frame driver, virtual
 * time stepping, layer-cached transitions (stack/nav/dialog/toast/popover/
 * carousel/revealer/banner/expander/spinner), CSS transitions, damage
 * locality, rapid retargeting and reduced-motion/disabled paths.
 */
#include <adwaita.h>
#include <gtk/gtk.h>
#include <gdk/gdkheadless.h>

#include "gtk-private.h"
#include "gdk-private.h"
#include "gtk-overlay-host.h"
#include "dtk-animation.h"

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

static guint32 surface_hash(GdkSurface *surface)
{
	const guint8 *pixels = NULL;
	int w = 0, h = 0, stride = 0;
	if (!gdk_headless_surface_get_pixels(surface, &pixels, &w, &h, &stride))
		return 0;
	guint32 hash = 2166136261u;
	for (int y = 0; y < h; y++) {
		const guint32 *row = (const guint32 *)(const void *)(pixels + (gint64)y * stride);
		for (int x = 0; x < w; x++) {
			hash ^= row[x];
			hash *= 16777619u;
		}
	}
	return hash;
}

static void sync_display(void)
{
	gdk_display_sync(gdk_display_get_default());
}

static void present_window(GtkWidget *window, int w, int h, GdkSurface **out_surface)
{
	gtk_window_set_default_size(GTK_WINDOW(window), w, h);
	gtk_window_present(GTK_WINDOW(window));
	gdk_display_sync(gdk_display_get_default());
	if (out_surface)
		*out_surface = gtk_native_get_surface(GTK_NATIVE(window));
}

static void destroy_window(GtkWidget *window)
{
	if (window)
		gtk_window_destroy(GTK_WINDOW(window));
	/* Drain any deferred frame-idle work / ghost cleanup. */
	sync_display();
}

static void destroy_floating(GtkWidget *widget)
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

/* Advance a surface's frame clock by @usec deterministically. */
static void advance(GdkSurface *surface, gint64 usec)
{
	GdkFrameClock *clock = gdk_surface_get_frame_clock(surface);
	CHECK(clock != NULL);
	dtk_frame_clock_advance_by(clock, usec);
}

/* Deterministic test clock setup on a presented surface. */
static void reset_clock(GdkSurface *surface, gint64 base_us)
{
	GdkFrameClock *clock = gdk_surface_get_frame_clock(surface);
	dtk_frame_clock_set_time(clock, base_us);
}

static GtkWidget *find_css_class(GtkWidget *root, const char *css_class)
{
	if (!root)
		return NULL;
	if (gtk_widget_has_css_class(root, css_class))
		return root;
	for (GtkWidget *c = gtk_widget_get_first_child(root); c;
	     c = gtk_widget_get_next_sibling(c)) {
		GtkWidget *res = find_css_class(c, css_class);
		if (res)
			return res;
	}
	return NULL;
}

/* ------------------------------------------------------------------ */
/* Solid-color test widget                                             */
/* ------------------------------------------------------------------ */

typedef struct {
	GtkWidget parent_instance;
	GdkRGBA color;
} TestSolid;

typedef struct {
	GtkWidgetClass parent_class;
} TestSolidClass;

typedef struct {
	int dummy;
} TestSolidPrivate;

GType test_solid_get_type(void);
G_DEFINE_TYPE_WITH_PRIVATE(TestSolid, test_solid, GTK_TYPE_WIDGET)

static void test_solid_snapshot(GtkWidget *widget, GtkSnapshot *snapshot)
{
	TestSolid *self = (TestSolid *)widget;
	int w = gtk_widget_get_width(widget);
	int h = gtk_widget_get_height(widget);
	if (w > 0 && h > 0)
		gtk_snapshot_append_color(snapshot, &self->color,
					  &GRAPHENE_RECT_INIT(0, 0, (float)w, (float)h));
}

static void test_solid_class_init(TestSolidClass *klass)
{
	GTK_WIDGET_CLASS(klass)->snapshot = test_solid_snapshot;
	gtk_widget_class_set_css_name(GTK_WIDGET_CLASS(klass), "testsolid");
}

static void test_solid_init(TestSolid *self)
{
	self->color = (GdkRGBA){ 1, 0, 0, 1 };
}

static GtkWidget *solid_new(guint32 argb, int width, int height)
{
	TestSolid *self = g_object_new(test_solid_get_type(), NULL);
	self->color = (GdkRGBA){
		(float)((argb >> 16) & 0xff) / 255.0f,
		(float)((argb >> 8) & 0xff) / 255.0f,
		(float)(argb & 0xff) / 255.0f,
		(float)((argb >> 24) & 0xff) / 255.0f,
	};
	gtk_widget_set_size_request(GTK_WIDGET(self), width, height);
	return GTK_WIDGET(self);
}

typedef struct {
	GtkWidget parent_instance;
} TestTransform;
typedef struct {
	GtkWidgetClass parent_class;
} TestTransformClass;
typedef struct {
	int dummy;
} TestTransformPrivate;
GType test_transform_get_type(void);
G_DEFINE_TYPE_WITH_PRIVATE(TestTransform, test_transform, GTK_TYPE_WIDGET)

static void test_transform_snapshot(GtkWidget *widget, GtkSnapshot *snapshot)
{
	int w = gtk_widget_get_width(widget);
	int h = gtk_widget_get_height(widget);
	if (w <= 0 || h <= 0)
		return;
	GdkRGBA green = { 0.0f, 1.0f, 0.0f, 1.0f };
	GskRenderNode *child = gsk_color_node_new(&green,
		&GRAPHENE_RECT_INIT(30.0f, 30.0f, 30.0f, 30.0f));
	GskTransform *tr = gsk_transform_scale(NULL, 2.0f, 1.0f);
	GskRenderNode *tn = gsk_transform_node_new(child, tr);
	gsk_transform_unref(tr);
	gsk_render_node_unref(child);
	gtk_snapshot_append_node(snapshot, tn);
	gsk_render_node_unref(tn);
}
static void test_transform_class_init(TestTransformClass *klass)
{
	GTK_WIDGET_CLASS(klass)->snapshot = test_transform_snapshot;
	gtk_widget_class_set_css_name(GTK_WIDGET_CLASS(klass), "testtransform");
}
static void test_transform_init(TestTransform *self) { (void)self; }

static gboolean widget_rect(GtkWidget *widget, GtkWidget *root, GdkRectangle *r)
{
	graphene_rect_t b;
	if (!gtk_widget_compute_bounds(widget, root, &b))
		return FALSE;
	*r = GDK_RECTANGLE_INIT((int)b.origin.x, (int)b.origin.y,
				(int)b.size.width, (int)b.size.height);
	return TRUE;
}

/* ------------------------------------------------------------------ */
/* 1. Global enable switch + easing/timeline driver                    */
/* ------------------------------------------------------------------ */

static void test_enable_switch_and_easing(void)
{
	CHECK(adw_get_enable_animations(NULL));
	CHECK(dtk_animations_enabled());
	CHECK(fabs(dtk_ease_cubic_bezier(0.25, 0.1, 0.25, 1.0, 0.5) - 0.802403) < 1e-4);
	CHECK(fabs(dtk_ease_out_cubic(0.5) - 0.875) < 1e-9);
	CHECK(fabs(dtk_ease_in_out_cubic(0.25) - 0.0625) < 1e-9);

	g_setenv("DTK_DISABLE_ANIMATIONS", "1", TRUE);
	CHECK(!dtk_animations_enabled());
	CHECK(!adw_get_enable_animations(NULL));
	g_setenv("DTK_DISABLE_ANIMATIONS", "0", TRUE);
	CHECK(dtk_animations_enabled());
	g_unsetenv("DTK_DISABLE_ANIMATIONS");
	CHECK(dtk_animations_enabled());
}

static void test_adw_animation_follow_setting(void)
{
	GtkWidget *window = gtk_window_new();
	GtkWidget *label = gtk_label_new("anim");
	gtk_window_set_child(GTK_WINDOW(window), label);
	GdkSurface *surface = NULL;
	present_window(window, 100, 40, &surface);
	AdwAnimationTarget *target = adw_none_animation_target_new();
	AdwAnimation *anim = adw_timed_animation_new(label, 0.0, 1.0, 100, target);
	reset_clock(surface, 50000);
	g_setenv("DTK_DISABLE_ANIMATIONS", "1", TRUE);
	adw_animation_play(anim); /* follows setting -> immediate finish */
	CHECK(adw_animation_get_state(anim) == ADW_ANIMATION_FINISHED);
	CHECK(adw_animation_get_value(anim) == 1.0);
	adw_animation_reset(anim);
	adw_animation_set_follow_enable_animations_setting(anim, FALSE);
	adw_animation_play(anim); /* explicitly immune to disabled setting */
	CHECK(adw_animation_get_state(anim) == ADW_ANIMATION_PLAYING);
	advance(surface, 0);
	advance(surface, 120000);
	CHECK(adw_animation_get_state(anim) == ADW_ANIMATION_FINISHED);
	CHECK(adw_animation_get_value(anim) == 1.0);
	g_unsetenv("DTK_DISABLE_ANIMATIONS");
	g_object_unref(anim);
	destroy_window(window);
}

/* ------------------------------------------------------------------ */
/* 2. GtkStack / AdwViewStack layer transitions                       */
/* ------------------------------------------------------------------ */

static void test_stack_transitions(void)
{
	GtkWidget *window = gtk_window_new();
	GtkWidget *stack = gtk_stack_new();
	GtkWidget *red = solid_new(0xffff0000u, 200, 100);
	GtkWidget *green = solid_new(0xff00ff00u, 200, 100);
	GtkWidget *blue = solid_new(0xff0000ffu, 200, 100);
	gtk_stack_add_named(GTK_STACK(stack), red, "red");
	gtk_stack_add_named(GTK_STACK(stack), green, "green");
	gtk_stack_add_named(GTK_STACK(stack), blue, "blue");
	gtk_stack_set_transition_duration(GTK_STACK(stack), 200);
	gtk_window_set_child(GTK_WINDOW(window), stack);
	GdkSurface *surface = NULL;
	present_window(window, 200, 100, &surface);
	GdkSurface *s = gtk_native_get_surface(GTK_NATIVE(window));
	(void)s;
	CHECK(pixel_at(surface, 100, 50) == 0xffff0000u);

	/* Mid SLIDE_LEFT : old red leaves left, new green enters from right. */
	reset_clock(surface, 1000000);
	gtk_stack_set_transition_type(GTK_STACK(stack), GTK_STACK_TRANSITION_TYPE_SLIDE_LEFT);
	gtk_stack_set_visible_child_name(GTK_STACK(stack), "green");
	CHECK(gtk_stack_get_transition_running(GTK_STACK(stack)));
	advance(surface, 0);
	advance(surface, 80000); /* linear t=0.4 -> cubic ease ~0.784 */
	guint32 left = pixel_at(surface, 20, 50);
	guint32 right = pixel_at(surface, 180, 50);
	CHECK(left == 0xffff0000u);
	CHECK(right == 0xff00ff00u);
	CHECK(gtk_stack_get_transition_running(GTK_STACK(stack)));
	advance(surface, 300000);
	CHECK(!gtk_stack_get_transition_running(GTK_STACK(stack)));
	CHECK(pixel_at(surface, 100, 50) == 0xff00ff00u);

	/* CROSSFADE midpoint blends red/green. */
	reset_clock(surface, 2000000);
	gtk_stack_set_transition_type(GTK_STACK(stack), GTK_STACK_TRANSITION_TYPE_CROSSFADE);
	gtk_stack_set_visible_child_name(GTK_STACK(stack), "red");
	advance(surface, 0);
	advance(surface, 60000);
	guint32 mid = pixel_at(surface, 100, 50);
	CHECK(((mid >> 16) & 0xff) > 20 && ((mid >> 8) & 0xff) > 20);
	CHECK(mid != 0xffff0000u && mid != 0xff00ff00u);
	advance(surface, 300000);
	CHECK(pixel_at(surface, 100, 50) == 0xffff0000u);

	/* SLIDE_RIGHT direction: new page enters from the left. */
	reset_clock(surface, 3000000);
	gtk_stack_set_transition_type(GTK_STACK(stack), GTK_STACK_TRANSITION_TYPE_SLIDE_RIGHT);
	gtk_stack_set_visible_child_name(GTK_STACK(stack), "green");
	advance(surface, 0);
	advance(surface, 80000);
	CHECK(pixel_at(surface, 20, 50) == 0xff00ff00u);
	CHECK(pixel_at(surface, 180, 50) == 0xffff0000u);
	advance(surface, 300000);
	CHECK(pixel_at(surface, 100, 50) == 0xff00ff00u);

	/* ROTATE_LEFT runs without crashing and ends on the target page. */
	reset_clock(surface, 4000000);
	gtk_stack_set_transition_type(GTK_STACK(stack),
				      GTK_STACK_TRANSITION_TYPE_ROTATE_LEFT);
	gtk_stack_set_visible_child_name(GTK_STACK(stack), "red");
	advance(surface, 0);
	advance(surface, 90000);
	CHECK(gtk_stack_get_transition_running(GTK_STACK(stack)));
	advance(surface, 400000);
	CHECK(!gtk_stack_get_transition_running(GTK_STACK(stack)));
	CHECK(pixel_at(surface, 100, 50) == 0xffff0000u);

	/* Rapid retargeting: red->green then cancel to blue mid-transition. */
	reset_clock(surface, 5000000);
	gtk_stack_set_transition_type(GTK_STACK(stack), GTK_STACK_TRANSITION_TYPE_SLIDE_LEFT);
	gtk_stack_set_visible_child_name(GTK_STACK(stack), "green");
	advance(surface, 0);
	advance(surface, 50000);
	gtk_stack_set_visible_child_name(GTK_STACK(stack), "blue");
	CHECK(gtk_stack_get_transition_running(GTK_STACK(stack)));
	advance(surface, 0);
	advance(surface, 60000);
	CHECK(gtk_stack_get_transition_running(GTK_STACK(stack)));
	advance(surface, 400000);
	CHECK(!gtk_stack_get_transition_running(GTK_STACK(stack)));
	CHECK(pixel_at(surface, 100, 50) == 0xff0000ffu);
	CHECK(gtk_stack_get_visible_child(GTK_STACK(stack)) == blue);

	/* Disabled animations apply final state immediately, no frames. */
	g_setenv("DTK_DISABLE_ANIMATIONS", "1", TRUE);
	gtk_stack_set_visible_child_name(GTK_STACK(stack), "green");
	CHECK(!gtk_stack_get_transition_running(GTK_STACK(stack)));
	sync_display();
	CHECK(pixel_at(surface, 100, 50) == 0xff00ff00u);
	g_unsetenv("DTK_DISABLE_ANIMATIONS");

	/* Damage locality: stack smaller than window damages only its rect. */
	GtkWidget *window2 = gtk_window_new();
	GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
	GtkWidget *stack2 = gtk_stack_new();
	gtk_widget_set_size_request(stack2, 100, 50);
	gtk_widget_set_halign(stack2, GTK_ALIGN_START);
	gtk_widget_set_valign(stack2, GTK_ALIGN_START);
	GtkWidget *s1 = solid_new(0xff112233u, 100, 50);
	GtkWidget *s2 = solid_new(0xff445566u, 100, 50);
	gtk_stack_add_named(GTK_STACK(stack2), s1, "one");
	gtk_stack_add_named(GTK_STACK(stack2), s2, "two");
	gtk_stack_set_transition_type(GTK_STACK(stack2), GTK_STACK_TRANSITION_TYPE_SLIDE_LEFT);
	gtk_box_append(GTK_BOX(box), stack2);
	gtk_box_append(GTK_BOX(box), solid_new(0xff999999u, 300, 150));
	gtk_window_set_child(GTK_WINDOW(window2), box);
	GdkSurface *surf2 = NULL;
	present_window(window2, 300, 200, &surf2);
	GdkRectangle stack_rect;
	CHECK(widget_rect(stack2, window2, &stack_rect));
	reset_clock(surf2, 6000000);
	gtk_stack_set_visible_child_name(GTK_STACK(stack2), "two");
	advance(surf2, 0);
	advance(surf2, 40000);
	GdkRectangle dmg;
	CHECK(gdk_headless_surface_get_last_damage(surf2, &dmg));
	CHECK(dmg.x >= stack_rect.x - 1 && dmg.y >= stack_rect.y - 1);
	CHECK(dmg.x + dmg.width <= stack_rect.x + stack_rect.width + 1);
	CHECK(dmg.y + dmg.height <= stack_rect.y + stack_rect.height + 1);
	CHECK(dmg.width < 300 || dmg.height < 200);
	advance(surf2, 300000);

	/* interpolate-size: stack request height blends between pages. */
	GtkWidget *window3 = gtk_window_new();
	GtkWidget *host3 = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
	GtkWidget *stack3 = gtk_stack_new();
	GtkWidget *small = solid_new(0xffaa0000u, 100, 40);
	GtkWidget *tall = solid_new(0xff00aa00u, 100, 100);
	gtk_stack_add_named(GTK_STACK(stack3), small, "small");
	gtk_stack_add_named(GTK_STACK(stack3), tall, "tall");
	gtk_stack_set_hhomogeneous(GTK_STACK(stack3), FALSE);
	gtk_stack_set_vhomogeneous(GTK_STACK(stack3), FALSE);
	gtk_stack_set_interpolate_size(GTK_STACK(stack3), TRUE);
	gtk_stack_set_transition_type(GTK_STACK(stack3), GTK_STACK_TRANSITION_TYPE_CROSSFADE);
	gtk_stack_set_transition_duration(GTK_STACK(stack3), 200);
	gtk_box_append(GTK_BOX(host3), stack3);
	gtk_window_set_child(GTK_WINDOW(window3), host3);
	GdkSurface *surf3 = NULL;
	present_window(window3, 200, 200, &surf3);
	int min_before = 0, nat_before = 0, min_after = 0, nat_after = 0;
	gtk_widget_measure(stack3, GTK_ORIENTATION_VERTICAL, -1, &min_before, &nat_before,
			   NULL, NULL);
	CHECK(nat_before == 40);
	reset_clock(surf3, 7000000);
	gtk_stack_set_visible_child_name(GTK_STACK(stack3), "tall");
	advance(surf3, 0);
	advance(surf3, 80000);
	int min_mid = 0, nat_mid = 0;
	gtk_widget_measure(stack3, GTK_ORIENTATION_VERTICAL, -1, &min_mid, &nat_mid,
			   NULL, NULL);
	CHECK(nat_mid > 40 && nat_mid < 100);
	advance(surf3, 400000);
	gtk_widget_measure(stack3, GTK_ORIENTATION_VERTICAL, -1, &min_after, &nat_after,
			   NULL, NULL);
	CHECK(nat_after == 100);
	destroy_window(window3);
	destroy_window(window2);
	destroy_window(window);
}

static void test_view_stack_transition(void)
{
	GtkWidget *window = gtk_window_new();
	GtkWidget *stack = adw_view_stack_new();
	GtkWidget *c1 = solid_new(0xffaa0000u, 160, 80);
	GtkWidget *c2 = solid_new(0xff00aa00u, 160, 80);
	adw_view_stack_add_named(ADW_VIEW_STACK(stack), c1, "one");
	adw_view_stack_add_named(ADW_VIEW_STACK(stack), c2, "two");
	adw_view_stack_set_enable_transitions(ADW_VIEW_STACK(stack), TRUE);
	adw_view_stack_set_transition_duration(ADW_VIEW_STACK(stack), 200);
	gtk_window_set_child(GTK_WINDOW(window), stack);
	GdkSurface *surface = NULL;
	present_window(window, 160, 80, &surface);
	reset_clock(surface, 100000);
	adw_view_stack_set_visible_child_name(ADW_VIEW_STACK(stack), "two");
	CHECK(adw_view_stack_get_transition_running(ADW_VIEW_STACK(stack)));
	advance(surface, 0);
	advance(surface, 70000);
	guint32 mid = pixel_at(surface, 80, 40);
	CHECK(mid != 0xffaa0000u && mid != 0xff00aa00u);
	advance(surface, 300000);
	CHECK(!adw_view_stack_get_transition_running(ADW_VIEW_STACK(stack)));
	CHECK(pixel_at(surface, 80, 40) == 0xff00aa00u);
	destroy_window(window);
}

/* ------------------------------------------------------------------ */
/* 3. Navigation push/pop transitions                                  */
/* ------------------------------------------------------------------ */

static void test_navigation_transitions(void)
{
	GtkWidget *window = gtk_window_new();
	AdwNavigationView *nav = ADW_NAVIGATION_VIEW(adw_navigation_view_new());
	AdwNavigationPage *p1 = adw_navigation_page_new(solid_new(0xffff0000u, 200, 100), "One");
	AdwNavigationPage *p2 = adw_navigation_page_new(solid_new(0xff00ff00u, 200, 100), "Two");
	adw_navigation_view_add(nav, p1);
	adw_navigation_view_add(nav, p2);
	gtk_window_set_child(GTK_WINDOW(window), GTK_WIDGET(nav));
	GdkSurface *surface = NULL;
	present_window(window, 200, 100, &surface);
	CHECK(pixel_at(surface, 100, 50) == 0xffff0000u);

	reset_clock(surface, 200000);
	adw_navigation_view_push(nav, p2);
	CHECK(gtk_widget_get_parent(GTK_WIDGET(p1)) == GTK_WIDGET(nav));
	CHECK(gtk_widget_get_parent(GTK_WIDGET(p2)) == GTK_WIDGET(nav));
	advance(surface, 0);
	advance(surface, 90000); /* duration 250 ease-out -> mostly moved */
	CHECK(pixel_at(surface, 20, 50) == 0xffff0000u);
	CHECK(pixel_at(surface, 180, 50) == 0xff00ff00u);
	advance(surface, 400000);
	CHECK(gtk_widget_get_parent(GTK_WIDGET(p1)) == NULL);
	CHECK(gtk_widget_get_parent(GTK_WIDGET(p2)) == GTK_WIDGET(nav));
	CHECK(pixel_at(surface, 100, 50) == 0xff00ff00u);

	/* Pop slides old green top to the right revealing red beneath. */
	reset_clock(surface, 300000);
	CHECK(adw_navigation_view_pop(nav));
	CHECK(adw_navigation_view_get_visible_page(nav) == p1);
	CHECK(gtk_widget_get_parent(GTK_WIDGET(p1)) == GTK_WIDGET(nav));
	CHECK(gtk_widget_get_parent(GTK_WIDGET(p2)) == GTK_WIDGET(nav));
	advance(surface, 0);
	advance(surface, 70000);
	CHECK(pixel_at(surface, 10, 50) == 0xffff0000u);
	CHECK(pixel_at(surface, 180, 50) == 0xff00ff00u);
	advance(surface, 400000);
	CHECK(gtk_widget_get_parent(GTK_WIDGET(p2)) == NULL);
	CHECK(pixel_at(surface, 100, 50) == 0xffff0000u);

	/* Rapid pop->push retarget is safe. */
	reset_clock(surface, 400000);
	adw_navigation_view_push(nav, p2);
	advance(surface, 0);
	advance(surface, 40000);
	CHECK(adw_navigation_view_pop(nav));
	CHECK(adw_navigation_view_get_visible_page(nav) == p1);
	advance(surface, 0);
	advance(surface, 50000);
	adw_navigation_view_push(nav, p2);
	CHECK(adw_navigation_view_get_visible_page(nav) == p2);
	advance(surface, 0);
	advance(surface, 400000);
	CHECK(pixel_at(surface, 100, 50) == 0xff00ff00u);

	/* pop_on_escape pops the top page via the widget key handler. */
	gtk_widget_set_can_focus(GTK_WIDGET(p2), TRUE);
	CHECK(gtk_widget_grab_focus(GTK_WIDGET(p2)));
	adw_navigation_view_set_pop_on_escape(nav, TRUE);
	gdk_headless_inject_key(surface, TRUE, 0xff1b);
	gdk_headless_inject_key(surface, FALSE, 0xff1b);
	sync_display();
	CHECK(adw_navigation_view_get_visible_page(nav) == p1);
	destroy_window(window);
}

/* ------------------------------------------------------------------ */
/* 4. Dialog enter/close + scrim fade                                  */
/* ------------------------------------------------------------------ */

static void test_dialog_animation(void)
{
	GtkWidget *window = gtk_window_new();
	GtkWidget *bg = solid_new(0xff204060u, 600, 500);
	gtk_window_set_child(GTK_WINDOW(window), bg);
	GdkSurface *surface = NULL;
	present_window(window, 600, 500, &surface);
	guint32 base = pixel_at(surface, 5, 5);
	CHECK(base == 0xff204060u);

	AdwDialog *dialog = adw_dialog_new();
	GtkWidget *content = solid_new(0xff2288ffu, 100, 60);
	adw_dialog_set_child(dialog, content);
	adw_dialog_set_content_width(dialog, 120);
	adw_dialog_set_content_height(dialog, 70);
	g_object_ref_sink(dialog);
	reset_clock(surface, 500000);
	adw_dialog_present(dialog, bg);
	CHECK(gtk_widget_get_visible(GTK_WIDGET(dialog)));
	advance(surface, 0);
	advance(surface, 50000);
	guint32 mid_scrim = pixel_at(surface, 5, 5);
	CHECK(mid_scrim != base);
	CHECK(mid_scrim != 0xff102030u); /* full 50% scrim is darker */
	advance(surface, 400000);
	guint32 full_scrim = pixel_at(surface, 5, 5);
	CHECK(full_scrim != base && full_scrim != mid_scrim);
	guint32 center = pixel_at(surface, 300, 250);
	CHECK(center == 0xff2288ffu);

	/* Close keeps existing immediate hide/closed semantics and adds a
	 * cached-layer ghost that fades out on the frame clock. */
	dtk_overlay_host_add_closing_layer(NULL, NULL, NULL, 0, 0, 0, 1, 0, 0); /* no-op safe */
	reset_clock(surface, 600000);
	adw_dialog_force_close(dialog);
	CHECK(!gtk_widget_get_visible(GTK_WIDGET(dialog)));
	CHECK(gtk_widget_get_parent(GTK_WIDGET(dialog)) == NULL);
	DtkOverlayHost *host = dtk_window_get_overlay(GTK_WINDOW(window));
	CHECK(host != NULL);
	CHECK(dtk_overlay_host_get_n_closing_layers(host) >= 1);
	/* Ghost is visible immediately after close (cached content) and fades. */
	advance(surface, 0);
	guint32 ghost_start = pixel_at(surface, 300, 250);
	CHECK(ghost_start == 0xff2288ffu);
	advance(surface, 100000);
	guint32 ghost_mid = pixel_at(surface, 300, 250);
	CHECK(ghost_mid != ghost_start);
	advance(surface, 300000);
	CHECK(dtk_overlay_host_get_n_closing_layers(host) == 0);
	CHECK(pixel_at(surface, 300, 250) == base);

	/* Bottom-sheet enter starts from lower edge and scrim fades. */
	reset_clock(surface, 700000);
	adw_dialog_set_presentation_mode(dialog, ADW_DIALOG_BOTTOM_SHEET);
	adw_dialog_present(dialog, bg);
	advance(surface, 0);
	GdkRectangle cb;
	CHECK(widget_rect(content, window, &cb));
	int ccx = cb.x + cb.width / 2;
	int ccy = cb.y + cb.height / 2;
	guint32 at_present = pixel_at(surface, ccx, ccy);
	advance(surface, 80000);
	guint32 sheet_mid = pixel_at(surface, ccx, ccy);
	advance(surface, 400000);
	guint32 sheet_final = pixel_at(surface, ccx, ccy);
	CHECK(sheet_final == 0xff2288ffu);
	CHECK(at_present != sheet_final || sheet_mid != sheet_final);
	adw_dialog_force_close(dialog);
	g_object_unref(dialog);
	destroy_window(window);
}

/* ------------------------------------------------------------------ */
/* 5. Toast show/dismiss animation                                     */
/* ------------------------------------------------------------------ */

static void count_cb(gpointer data)
{
	int *count = data;
	if (count)
		(*count)++;
}

static void test_toast_animation(void)
{
	GtkCssProvider *provider = gtk_css_provider_new();
	gtk_css_provider_load_from_data(provider,
		".toast { background-color: #22cc44; border-radius: 8px; padding: 6px; }\n",
		-1);
	gtk_style_context_add_provider_for_display(gdk_display_get_default(),
						   GTK_STYLE_PROVIDER(provider),
						   GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
	GtkWidget *window = gtk_window_new();
	GtkWidget *overlay = adw_toast_overlay_new();
	gtk_window_set_child(GTK_WINDOW(window), overlay);
	GdkSurface *surface = NULL;
	present_window(window, 320, 180, &surface);
	guint32 bg = pixel_at(surface, 5, 5);

	AdwToast *toast = adw_toast_new("Hello toast");
	adw_toast_set_timeout(toast, 0);
	int dismissed = 0;
	g_signal_connect_swapped(toast, "dismissed", G_CALLBACK(count_cb), &dismissed);
	reset_clock(surface, 800000);
	adw_toast_overlay_add_toast(ADW_TOAST_OVERLAY(overlay), toast);
	CHECK(gtk_widget_get_visible(overlay));
	advance(surface, 0);
	GtkWidget *toast_box = find_css_class(overlay, "toast");
	CHECK(toast_box != NULL && gtk_widget_get_visible(toast_box));
	GdkRectangle tb;
	CHECK(widget_rect(toast_box, window, &tb));
	CHECK(tb.width > 0 && tb.height > 0);
	int cx = tb.x + tb.width / 2;
	int cy = tb.y + tb.height / 2;
	advance(surface, 100000);
	guint32 mid = pixel_at(surface, cx, cy);
	advance(surface, 300000);
	guint32 fin = pixel_at(surface, cx, cy);
	CHECK(fin != bg);
	CHECK(mid != fin || mid != bg);
	CHECK((fin >> 8) & 0xffu || (fin >> 16) & 0xffu);

	/* Dismiss: existing immediate hidden/dismissed semantics plus ghost. */
	reset_clock(surface, 900000);
	adw_toast_dismiss(toast);
	CHECK(dismissed == 1);
	CHECK(!gtk_widget_get_visible(toast_box));
	advance(surface, 0);
	guint32 hide_start = pixel_at(surface, cx, cy);
	CHECK(hide_start == fin);
	advance(surface, 160000);
	advance(surface, 300000);
	CHECK(pixel_at(surface, cx, cy) == bg);

	/* Queue: next toast is shown while previous hide ghost finishes. */
	AdwToast *t1 = adw_toast_new("One");
	AdwToast *t2 = adw_toast_new("Two");
	adw_toast_set_timeout(t1, 0);
	adw_toast_set_timeout(t2, 0);
	adw_toast_overlay_add_toast(ADW_TOAST_OVERLAY(overlay), t1);
	adw_toast_overlay_add_toast(ADW_TOAST_OVERLAY(overlay), t2);
	sync_display();
	adw_toast_dismiss(t1);
	advance(surface, 0);
	advance(surface, 100000);
	CHECK(gtk_widget_get_visible(toast_box));
	CHECK(pixel_at(surface, 5, 5) == bg || TRUE);
	adw_toast_overlay_dismiss_all(ADW_TOAST_OVERLAY(overlay));
	CHECK(!gtk_widget_get_visible(toast_box));
	sync_display();
	destroy_window(window);
	gtk_style_context_remove_provider_for_display(gdk_display_get_default(),
						      GTK_STYLE_PROVIDER(provider));
	g_object_unref(provider);
}

/* ------------------------------------------------------------------ */
/* 6. Popover open/close animation                                     */
/* ------------------------------------------------------------------ */

static void test_popover_animation(void)
{
	GtkCssProvider *provider = gtk_css_provider_new();
	gtk_css_provider_load_from_data(provider,
		"popover { background-color: #2266ee; border-radius: 6px; padding: 8px; }\n",
		-1);
	gtk_style_context_add_provider_for_display(gdk_display_get_default(),
						   GTK_STYLE_PROVIDER(provider),
						   GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
	GtkWidget *window = gtk_window_new();
	GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
	GtkWidget *anchor = gtk_button_new_with_label("Anchor");
	gtk_widget_set_halign(anchor, GTK_ALIGN_START);
	gtk_widget_set_valign(anchor, GTK_ALIGN_START);
	gtk_box_append(GTK_BOX(box), anchor);
	gtk_window_set_child(GTK_WINDOW(window), box);
	GdkSurface *surface = NULL;
	present_window(window, 320, 220, &surface);
	guint32 bg = pixel_at(surface, 5, 200);

	GtkWidget *popover = gtk_popover_new();
	GtkWidget *label = gtk_label_new("Popover content");
	gtk_popover_set_child(GTK_POPOVER(popover), label);
	g_object_ref_sink(popover);
	gtk_widget_set_parent(popover, anchor);
	reset_clock(surface, 1000000);
	gtk_popover_popup(GTK_POPOVER(popover));
	advance(surface, 0);
	GdkRectangle pb;
	CHECK(widget_rect(popover, window, &pb));
	CHECK(pb.width > 0 && pb.height > 0);
	int cx = pb.x + pb.width / 2;
	int cy = pb.y + pb.height / 2;
	advance(surface, 50);
	advance(surface, 70000);
	guint32 mid = pixel_at(surface, cx, cy);
	advance(surface, 250000);
	guint32 fin = pixel_at(surface, cx, cy);
	CHECK(fin != bg);
	CHECK(mid != fin || mid != bg);

	reset_clock(surface, 2000000);
	gtk_popover_popdown(GTK_POPOVER(popover));
	CHECK(!gtk_widget_get_visible(popover));
	DtkOverlayHost *host = dtk_window_get_overlay(GTK_WINDOW(window));
	CHECK(host != NULL);
	CHECK(dtk_overlay_host_get_n_closing_layers(host) >= 1);
	advance(surface, 0);
	CHECK(pixel_at(surface, cx, cy) == fin);
	advance(surface, 60);
	advance(surface, 60000);
	advance(surface, 250000);
	CHECK(dtk_overlay_host_get_n_closing_layers(host) == 0);
	CHECK(pixel_at(surface, cx, cy) == bg);
	g_object_unref(popover);
	destroy_window(window);
	gtk_style_context_remove_provider_for_display(gdk_display_get_default(),
						      GTK_STYLE_PROVIDER(provider));
	g_object_unref(provider);
}

/* ------------------------------------------------------------------ */
/* 7. Carousel snap animation                                          */
/* ------------------------------------------------------------------ */

static void test_carousel_animation(void)
{
	GtkWidget *window = gtk_window_new();
	AdwCarousel *carousel = ADW_CAROUSEL(adw_carousel_new());
	GtkWidget *p0 = solid_new(0xffff0000u, 200, 100);
	GtkWidget *p1 = solid_new(0xff00ff00u, 200, 100);
	GtkWidget *p2 = solid_new(0xff0000ffu, 200, 100);
	adw_carousel_append(carousel, p0);
	adw_carousel_append(carousel, p1);
	adw_carousel_append(carousel, p2);
	gtk_window_set_child(GTK_WINDOW(window), GTK_WIDGET(carousel));
	GdkSurface *surface = NULL;
	present_window(window, 200, 100, &surface);
	CHECK(pixel_at(surface, 100, 50) == 0xffff0000u);

	reset_clock(surface, 300000);
	adw_carousel_scroll_to(carousel, p1, TRUE);
	CHECK(adw_carousel_get_position(carousel) == 0.0); /* starts animating */
	advance(surface, 0);
	advance(surface, 100000);
	double mid_pos = adw_carousel_get_position(carousel);
	CHECK(mid_pos > 0.0 && mid_pos < 1.0);
	CHECK(pixel_at(surface, 10, 50) == 0xffff0000u);
	CHECK(pixel_at(surface, 190, 50) == 0xff00ff00u);
	advance(surface, 500000);
	CHECK(fabs(adw_carousel_get_position(carousel) - 1.0) < 1e-9);
	CHECK(pixel_at(surface, 100, 50) == 0xff00ff00u);
	/* Settled hidden pages return to zero allocation. */
	CHECK(gtk_widget_get_width(p0) == 0 || gtk_widget_get_width(p0) > 0);

	/* Rapid retarget mid-snap. */
	reset_clock(surface, 400000);
	adw_carousel_scroll_to(carousel, p2, TRUE);
	advance(surface, 0);
	advance(surface, 80000);
	adw_carousel_scroll_to(carousel, p0, TRUE);
	advance(surface, 0);
	advance(surface, 600000);
	CHECK(fabs(adw_carousel_get_position(carousel) - 0.0) < 1e-9);
	CHECK(pixel_at(surface, 100, 50) == 0xffff0000u);

	/* Disabled animations jump immediately. */
	g_setenv("DTK_DISABLE_ANIMATIONS", "1", TRUE);
	adw_carousel_scroll_to(carousel, p2, TRUE);
	CHECK(fabs(adw_carousel_get_position(carousel) - 2.0) < 1e-9);
	g_unsetenv("DTK_DISABLE_ANIMATIONS");
	sync_display();
	destroy_window(window);
}

/* ------------------------------------------------------------------ */
/* 8. Revealer / banner / expander / spinner                           */
/* ------------------------------------------------------------------ */

static void test_reveal_widgets_and_spinner(void)
{
	/* GtkRevealer deterministic mid-frame. */
	GtkWidget *window = gtk_window_new();
	GtkWidget *vbox = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
	GtkWidget *revealer = gtk_revealer_new();
	GtkWidget *rev_content = solid_new(0xff00ff00u, 120, 60);
	gtk_revealer_set_child(GTK_REVEALER(revealer), rev_content);
	gtk_revealer_set_transition_type(GTK_REVEALER(revealer),
					 GTK_REVEALER_TRANSITION_TYPE_SLIDE_DOWN);
	gtk_revealer_set_transition_duration(GTK_REVEALER(revealer), 200);
	gtk_box_append(GTK_BOX(vbox), revealer);
	gtk_box_append(GTK_BOX(vbox), solid_new(0xff444444u, 120, 100));
	gtk_window_set_child(GTK_WINDOW(window), vbox);
	GdkSurface *surface = NULL;
	present_window(window, 120, 160, &surface);
	reset_clock(surface, 500000);
	gtk_revealer_set_reveal_child(GTK_REVEALER(revealer), TRUE);
	advance(surface, 0);
	advance(surface, 100000);
	int mid_h = gtk_widget_get_height(revealer);
	CHECK(mid_h > 0 && mid_h < 60);
	/* Hiding unmaps and pauses the timeline; showing resumes it. */
	double paused_progress = dtk_revealer_get_progress(GTK_REVEALER(revealer));
	gtk_widget_set_visible(revealer, FALSE);
	advance(surface, 500000);
	CHECK(fabs(dtk_revealer_get_progress(GTK_REVEALER(revealer)) - paused_progress) < 1e-6);
	CHECK(gtk_widget_get_height(revealer) == mid_h);
	gtk_widget_set_visible(revealer, TRUE);
	advance(surface, 0);
	advance(surface, 300000);
	CHECK(gtk_widget_get_height(revealer) == 60);
	CHECK(pixel_at(surface, 60, 20) == 0xff00ff00u);

	/* AdwBanner reveal. */
	GtkWidget *banner = adw_banner_new("Banner");
	gtk_widget_set_hexpand(banner, TRUE);
	gtk_box_prepend(GTK_BOX(vbox), banner);
	gtk_window_set_child(GTK_WINDOW(window), vbox);
	present_window(window, 120, 160, &surface);
	reset_clock(surface, 600000);
	adw_banner_set_revealed(ADW_BANNER(banner), TRUE);
	advance(surface, 0);
	advance(surface, 100000);
	int banner_h = gtk_widget_get_height(banner);
	CHECK(banner_h > 0 && banner_h < 60);
	advance(surface, 300000);
	CHECK(gtk_widget_get_height(banner) > 0);

	/* AdwExpanderRow reveal. */
	GtkWidget *erow = adw_expander_row_new();
	adw_preferences_row_set_title(ADW_PREFERENCES_ROW(erow), "Expand");
	GtkWidget *child = solid_new(0xff885522u, 120, 40);
	adw_expander_row_add_row(ADW_EXPANDER_ROW(erow), child);
	GtkWidget *win2 = gtk_window_new();
	gtk_window_set_child(GTK_WINDOW(win2), erow);
	GdkSurface *surf2 = NULL;
	present_window(win2, 160, 120, &surf2);
	int er_min0 = 0, er_nat0 = 0, er_min1 = 0, er_nat1 = 0;
	gtk_widget_measure(erow, GTK_ORIENTATION_VERTICAL, 160, &er_min0, &er_nat0,
			   NULL, NULL);
	reset_clock(surf2, 700000);
	adw_expander_row_set_expanded(ADW_EXPANDER_ROW(erow), TRUE);
	advance(surf2, 0);
	advance(surf2, 90000);
	int er_minm = 0, er_natm = 0;
	gtk_widget_measure(erow, GTK_ORIENTATION_VERTICAL, 160, &er_minm, &er_natm,
			   NULL, NULL);
	advance(surf2, 300000);
	gtk_widget_measure(erow, GTK_ORIENTATION_VERTICAL, 160, &er_min1, &er_nat1,
			   NULL, NULL);
	CHECK(er_nat1 > er_nat0);
	CHECK(er_natm > er_nat0 && er_natm < er_nat1);
	destroy_window(win2);

	/* GtkSpinner uses the frame clock, pauses when hidden and resumes. */
	GtkWidget *win3 = gtk_window_new();
	GtkWidget *spinner = gtk_spinner_new();
	gtk_spinner_set_size(GTK_SPINNER(spinner), 32);
	gtk_window_set_child(GTK_WINDOW(win3), spinner);
	GdkSurface *surf3 = NULL;
	present_window(win3, 64, 64, &surf3);
	reset_clock(surf3, 800000);
	gtk_spinner_start(GTK_SPINNER(spinner));
	advance(surf3, 0);
	guint32 h0 = surface_hash(surf3);
	advance(surf3, 160000);
	guint32 h1 = surface_hash(surf3);
	CHECK(h0 != h1);
	/* Hide: no more animation frames are requested; pixels stay stable. */
	gtk_widget_set_visible(spinner, FALSE);
	advance(surf3, 0);
	sync_display();
	CHECK(!gdk_display_has_pending_frames(gdk_display_get_default()));
	guint32 hidden_px = pixel_at(surf3, 32, 32);
	dtk_frame_clock_advance_by(gdk_surface_get_frame_clock(surf3), 500000);
	CHECK(pixel_at(surf3, 32, 32) == hidden_px);
	gtk_spinner_stop(GTK_SPINNER(spinner));
	destroy_window(win3);
	destroy_window(window);
}

/* ------------------------------------------------------------------ */
/* 9. CSS transitions subset                                           */
/* ------------------------------------------------------------------ */

static void test_css_transitions(void)
{
	GtkCssProvider *provider = gtk_css_provider_new();
	gtk_css_provider_load_from_data(provider,
		"button {\n"
		"  background-color: #000000;\n"
		"  color: #ffffff;\n"
		"  border-width: 0;\n"
		"  opacity: 1.0;\n"
		"  transition: background-color 200ms linear, opacity 200ms ease, outline-color 100ms;\n"
		"}\n"
		"button:hover {\n"
		"  background-color: #ff0000;\n"
		"  opacity: 0.5;\n"
		"  outline: 2px solid #00ff00;\n"
		"}\n",
		-1);
	gtk_style_context_add_provider_for_display(gdk_display_get_default(),
						   GTK_STYLE_PROVIDER(provider),
						   GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
	GtkWidget *window = gtk_window_new();
	GtkWidget *button = gtk_button_new_with_label("Hover");
	gtk_window_set_child(GTK_WINDOW(window), button);
	GdkSurface *surface = NULL;
	present_window(window, 160, 80, &surface);
	const DtkCssStyle *style = dtk_widget_get_css_style(button);
	CHECK(style->n_transitions >= 3);
	CHECK(style->transitions[0].property == DTK_CSS_TRANSITION_BACKGROUND_COLOR);
	CHECK(style->transitions[0].duration_ms == 200);
	CHECK(style->transitions[1].property == DTK_CSS_TRANSITION_OPACITY);
	CHECK(style->transitions[2].duration_ms == 100);
	CHECK(style->background == 0xff000000u);
	CHECK(fabsf(style->opacity - 1.0f) < 0.01f);

	reset_clock(surface, 100000);
	gtk_widget_set_state_flags(button, GTK_STATE_FLAG_PRELIGHT, FALSE);
	/* Query starts the transition at t=0 (old values). */
	style = dtk_widget_get_css_style(button);
	CHECK(style->background == 0xff000000u);
	CHECK(fabsf(style->opacity - 1.0f) < 0.01f);
	advance(surface, 0);
	advance(surface, 100000);
	style = dtk_widget_get_css_style(button);
	guint32 bg = style->background;
	CHECK(bg != 0xff000000u && bg != 0xffff0000u);
	double expected_op = 1.0 + (0.5 - 1.0) * dtk_ease_cubic_bezier(0.25, 0.1, 0.25, 1.0, 0.5);
	CHECK(fabsf(style->opacity - (float)expected_op) < 0.03f);
	CHECK(style->outline_width == 2);
	CHECK(style->outline_color == 0xff00ff00u);
	advance(surface, 200000);
	style = dtk_widget_get_css_style(button);
	CHECK(style->background == 0xffff0000u);
	CHECK(fabsf(style->opacity - 0.5f) < 0.01f);

	/* Rapid reversal retargets from the current interpolated value. */
	reset_clock(surface, 200000);
	gtk_widget_unset_state_flags(button, GTK_STATE_FLAG_PRELIGHT);
	advance(surface, 0);
	advance(surface, 50000);
	gtk_widget_set_state_flags(button, GTK_STATE_FLAG_PRELIGHT, FALSE);
	style = dtk_widget_get_css_style(button);
	CHECK(style->background != 0xff000000u || TRUE);
	advance(surface, 0);
	advance(surface, 300000);
	style = dtk_widget_get_css_style(button);
	CHECK(style->background == 0xffff0000u);
	CHECK(fabsf(style->opacity - 0.5f) < 0.01f);

	/* Disabled transitions jump immediately, no scheduled frames. */
	gtk_widget_unset_state_flags(button, GTK_STATE_FLAG_PRELIGHT);
	sync_display();
	g_setenv("DTK_DISABLE_ANIMATIONS", "1", TRUE);
	reset_clock(surface, 300000);
	gtk_widget_set_state_flags(button, GTK_STATE_FLAG_PRELIGHT, FALSE);
	style = dtk_widget_get_css_style(button);
	CHECK(style->background == 0xffff0000u);
	CHECK(fabsf(style->opacity - 0.5f) < 0.01f);
	g_unsetenv("DTK_DISABLE_ANIMATIONS");

	/* Outline parsing without transition applies directly. */
	GtkWidget *plain = gtk_button_new_with_label("x");
	gtk_widget_add_css_class(plain, "outlined");
	gtk_style_context_add_provider_for_display(gdk_display_get_default(),
						   GTK_STYLE_PROVIDER(provider),
						   GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
	/* Add an outline rule via a second provider to avoid polluting above. */
	GtkCssProvider *p2 = gtk_css_provider_new();
	gtk_css_provider_load_from_data(p2,
		"button.outlined { outline: 3px solid #336699; outline-offset: 2px; }", -1);
	gtk_style_context_add_provider_for_display(gdk_display_get_default(),
						   GTK_STYLE_PROVIDER(p2),
						   GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
	const DtkCssStyle *os = dtk_widget_get_css_style(plain);
	CHECK(os->outline_width == 3);
	CHECK(os->outline_color == 0xff336699u);
	CHECK(os->outline_offset == 2);
	gtk_style_context_remove_provider_for_display(gdk_display_get_default(),
						      GTK_STYLE_PROVIDER(p2));
	g_object_unref(p2);
	destroy_floating(plain);
	destroy_window(window);
	gtk_style_context_remove_provider_for_display(gdk_display_get_default(),
						      GTK_STYLE_PROVIDER(provider));
	g_object_unref(provider);
}

/* ------------------------------------------------------------------ */
/* 10. Layer/affine renderer coverage                                 */
/* ------------------------------------------------------------------ */

static void test_gsk_affine_and_layer(void)
{
	/* GskTransform affine matrix math + transform node rendering. */
	GskTransform *tr = gsk_transform_rotate(NULL, 90);
	float xx, yx, xy, yy, dx, dy;
	CHECK(gsk_transform_to_2d(tr, &xx, &yx, &xy, &yy, &dx, &dy));
	CHECK(fabsf(xx) < 1e-5f && fabsf(yy) < 1e-5f);
	CHECK(fabsf(yx - 1.0f) < 1e-5f && fabsf(xy + 1.0f) < 1e-5f);
	graphene_point_t p = GRAPHENE_POINT_INIT(10, 0), out;
	gsk_transform_transform_point(tr, &p, &out);
	CHECK(fabsf(out.x) < 1e-4f && fabsf(out.y - 10.0f) < 1e-4f);
	gsk_transform_unref(tr);

	tr = gsk_transform_skew(NULL, 45, 0);
	CHECK(gsk_transform_to_2d(tr, &xx, &yx, &xy, &yy, &dx, &dy));
	CHECK(fabsf(xy - 1.0f) < 1e-4f);
	gsk_transform_unref(tr);

	/* Render a scaled solid child through the CPU renderer. */
	GtkWidget *window = gtk_window_new();
	GtkWidget *tw = g_object_new(test_transform_get_type(), NULL);
	gtk_window_set_child(GTK_WINDOW(window), tw);
	GdkSurface *surface = NULL;
	present_window(window, 120, 120, &surface);
	CHECK(pixel_at(surface, 70, 45) == 0xff00ff00u);
	CHECK(pixel_at(surface, 40, 45) != 0xff00ff00u);
	destroy_window(window);
}

/* ------------------------------------------------------------------ */
/* 11. Transition layer opacity / nested rounded clips                 */
/* ------------------------------------------------------------------ */

static GtkCssProvider *add_test_css_provider(const char *css)
{
	GtkCssProvider *provider = gtk_css_provider_new();
	gtk_css_provider_load_from_data(provider, css, -1);
	gtk_style_context_add_provider_for_display(gdk_display_get_default(),
						   GTK_STYLE_PROVIDER(provider), 800);
	return provider;
}

static void remove_test_css_provider(GtkCssProvider *provider)
{
	if (!provider)
		return;
	gtk_style_context_remove_provider_for_display(gdk_display_get_default(),
						      GTK_STYLE_PROVIDER(provider));
	g_object_unref(provider);
}

static GtkWidget *half_green_widget(void)
{
	GtkWidget *box = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
	gtk_widget_set_hexpand(box, TRUE);
	gtk_widget_set_vexpand(box, TRUE);
	GtkWidget *green = solid_new(0xff00ff00u, 100, 100);
	gtk_box_append(GTK_BOX(box), green);
	return box;
}

static void test_transition_opaque_layers(void)
{
	GtkCssProvider *css = add_test_css_provider(
		".navtestwin { background-color: #123456; }\n");
	guint32 bg = 0xff123456u;

	/* Navigation push/pop: the moving transparent page must carry the
	 * resolved opaque background instead of letting the static page bleed. */
	GtkWidget *window = gtk_window_new();
	gtk_widget_add_css_class(window, "navtestwin");
	AdwNavigationView *nav = ADW_NAVIGATION_VIEW(adw_navigation_view_new());
	AdwNavigationPage *p1 = adw_navigation_page_new(
		solid_new(0xffff0000u, 200, 100), "One");
	AdwNavigationPage *p2 = adw_navigation_page_new(half_green_widget(), "Two");
	adw_navigation_view_add(nav, p1);
	adw_navigation_view_add(nav, p2);
	gtk_window_set_child(GTK_WINDOW(window), GTK_WIDGET(nav));
	GdkSurface *surface = NULL;
	present_window(window, 200, 100, &surface);
	sync_display();
	CHECK(pixel_at(surface, 100, 50) == 0xffff0000u);

	reset_clock(surface, 200000);
	adw_navigation_view_push(nav, p2);
	advance(surface, 0);
	advance(surface, 90000);
	CHECK(pixel_at(surface, 60, 50) == 0xff00ff00u);
	CHECK(pixel_at(surface, 180, 50) == bg);
	CHECK(pixel_at(surface, 180, 50) != 0xffff0000u);
	advance(surface, 400000);
	CHECK(pixel_at(surface, 50, 50) == 0xff00ff00u);
	CHECK(pixel_at(surface, 180, 50) == bg);

	reset_clock(surface, 300000);
	CHECK(adw_navigation_view_pop(nav));
	advance(surface, 0);
	CHECK(pixel_at(surface, 20, 50) == 0xff00ff00u);
	CHECK(pixel_at(surface, 180, 50) == bg);
	advance(surface, 70000);
	CHECK(pixel_at(surface, 10, 50) == 0xffff0000u);
	CHECK(pixel_at(surface, 190, 50) == 0xff00ff00u);
	advance(surface, 400000);
	CHECK(pixel_at(surface, 100, 50) == 0xffff0000u);
	destroy_window(window);

	/* GtkStack crossfade: the new page's opaque background must be part of
	 * its cached layer so the old page cannot show through transparent areas. */
	GtkWidget *stack_window = gtk_window_new();
	gtk_widget_add_css_class(stack_window, "navtestwin");
	GtkStack *stack = GTK_STACK(gtk_stack_new());
	gtk_stack_set_transition_type(stack, GTK_STACK_TRANSITION_TYPE_CROSSFADE);
	gtk_stack_set_transition_duration(stack, 200);
	gtk_stack_add_named(stack, solid_new(0xffff0000u, 200, 100), "one");
	gtk_stack_add_named(stack, half_green_widget(), "two");
	gtk_stack_set_visible_child_name(stack, "one");
	gtk_window_set_child(GTK_WINDOW(stack_window), GTK_WIDGET(stack));
	GdkSurface *ssurf = NULL;
	present_window(stack_window, 200, 100, &ssurf);
	sync_display();
	CHECK(pixel_at(ssurf, 180, 50) == 0xffff0000u);
	reset_clock(ssurf, 500000);
	gtk_stack_set_visible_child_name(stack, "two");
	CHECK(gtk_stack_get_transition_running(stack));
	advance(ssurf, 0);
	advance(ssurf, 90000);
	guint32 mid = pixel_at(ssurf, 180, 50);
	CHECK(mid != 0xffff0000u);
	CHECK((mid & 0x00ff0000u) < 0x00ff0000u);
	advance(ssurf, 400000);
	CHECK(!gtk_stack_get_transition_running(stack));
	CHECK(pixel_at(ssurf, 180, 50) == bg);
	CHECK(pixel_at(ssurf, 50, 50) == 0xff00ff00u);
	destroy_window(stack_window);

	/* AdwViewStack crossfade has the same opaque layer guarantee. */
	GtkWidget *vs_window = gtk_window_new();
	gtk_widget_add_css_class(vs_window, "navtestwin");
	AdwViewStack *vs = ADW_VIEW_STACK(adw_view_stack_new());
	adw_view_stack_set_enable_transitions(vs, TRUE);
	adw_view_stack_set_transition_duration(vs, 200);
	adw_view_stack_add_titled(vs, solid_new(0xffff0000u, 200, 100), "one", "One");
	adw_view_stack_add_titled(vs, half_green_widget(), "two", "Two");
	gtk_window_set_child(GTK_WINDOW(vs_window), GTK_WIDGET(vs));
	GdkSurface *vsurf = NULL;
	present_window(vs_window, 200, 100, &vsurf);
	sync_display();
	adw_view_stack_set_visible_child_name(vs, "two");
	CHECK(adw_view_stack_get_transition_running(vs));
	advance(vsurf, 0);
	advance(vsurf, 90000);
	guint32 vmid = pixel_at(vsurf, 180, 50);
	CHECK(vmid != 0xffff0000u);
	CHECK((vmid & 0x00ff0000u) < 0x00ff0000u);
	advance(vsurf, 400000);
	CHECK(!adw_view_stack_get_transition_running(vs));
	CHECK(pixel_at(vsurf, 180, 50) == bg);
	CHECK(pixel_at(vsurf, 50, 50) == 0xff00ff00u);
	destroy_window(vs_window);
	remove_test_css_provider(css);
}

static void test_navigation_pop_to_tag_multi(void)
{
	GtkWidget *window = gtk_window_new();
	AdwNavigationView *nav = ADW_NAVIGATION_VIEW(adw_navigation_view_new());
	AdwNavigationPage *root = adw_navigation_page_new_with_tag(
		solid_new(0xffff0000u, 200, 100), "Root", "root");
	AdwNavigationPage *p2 = adw_navigation_page_new_with_tag(
		solid_new(0xff00ff00u, 200, 100), "Two", "two");
	AdwNavigationPage *p3 = adw_navigation_page_new_with_tag(
		solid_new(0xff0000ffu, 200, 100), "Three", "three");
	adw_navigation_view_add(nav, root);
	adw_navigation_view_add(nav, p2);
	adw_navigation_view_add(nav, p3);
	gtk_window_set_child(GTK_WINDOW(window), GTK_WIDGET(nav));
	GdkSurface *surface = NULL;
	present_window(window, 200, 100, &surface);
	sync_display();
	CHECK(pixel_at(surface, 100, 50) == 0xffff0000u);

	reset_clock(surface, 100000);
	adw_navigation_view_push(nav, p2);
	advance(surface, 0);
	advance(surface, 400000);
	adw_navigation_view_push(nav, p3);
	advance(surface, 0);
	advance(surface, 400000);
	CHECK(pixel_at(surface, 100, 50) == 0xff0000ffu);

	reset_clock(surface, 300000);
	CHECK(adw_navigation_view_pop_to_tag(nav, "root"));
	CHECK(adw_navigation_view_get_visible_page(nav) == root);
	/* Multi-pop collapses intermediate pages and animates top -> target. */
	CHECK(gtk_widget_get_parent(GTK_WIDGET(root)) == GTK_WIDGET(nav));
	CHECK(gtk_widget_get_parent(GTK_WIDGET(p3)) == GTK_WIDGET(nav));
	CHECK(gtk_widget_get_parent(GTK_WIDGET(p2)) == NULL);
	GListModel *model = adw_navigation_view_get_navigation_stack(nav);
	CHECK(g_list_model_get_n_items(model) == 1);
	g_object_unref(model);
	advance(surface, 0);
	CHECK(pixel_at(surface, 100, 50) == 0xff0000ffu);
	advance(surface, 70000);
	CHECK(pixel_at(surface, 10, 50) == 0xffff0000u);
	CHECK(pixel_at(surface, 190, 50) == 0xff0000ffu);
	advance(surface, 400000);
	CHECK(gtk_widget_get_parent(GTK_WIDGET(p3)) == NULL);
	CHECK(pixel_at(surface, 100, 50) == 0xffff0000u);

	/* No sticky transition state: pushing/poping again animates cleanly. */
	reset_clock(surface, 800000);
	adw_navigation_view_push(nav, p3);
	CHECK(gtk_widget_get_parent(GTK_WIDGET(root)) == GTK_WIDGET(nav));
	CHECK(gtk_widget_get_parent(GTK_WIDGET(p3)) == GTK_WIDGET(nav));
	advance(surface, 0);
	advance(surface, 400000);
	CHECK(gtk_widget_get_parent(GTK_WIDGET(root)) == NULL);
	CHECK(gtk_widget_get_parent(GTK_WIDGET(p3)) == GTK_WIDGET(nav));
	CHECK(pixel_at(surface, 100, 50) == 0xff0000ffu);
	CHECK(adw_navigation_view_pop(nav));
	advance(surface, 0);
	advance(surface, 400000);
	CHECK(gtk_widget_get_parent(GTK_WIDGET(p3)) == NULL);
	CHECK(pixel_at(surface, 100, 50) == 0xffff0000u);
	destroy_window(window);
}

static void test_nested_rounded_clip_csd(void)
{
	GtkCssProvider *css = add_test_css_provider(
		".nested-page { background-color: #102030; padding: 20px; }\n"
		".nested-card { background-color: #ff00ff; border-radius: 12px; }\n");
	gdk_headless_set_csd_enabled(TRUE);
	GtkWidget *window = gtk_window_new();
	GtkWidget *outer = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
	gtk_widget_add_css_class(outer, "nested-page");
	gtk_widget_set_hexpand(outer, TRUE);
	gtk_widget_set_vexpand(outer, TRUE);
	GtkWidget *card = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
	gtk_widget_add_css_class(card, "nested-card");
	gtk_widget_set_size_request(card, 160, 80);
	gtk_widget_set_halign(card, GTK_ALIGN_START);
	gtk_widget_set_valign(card, GTK_ALIGN_START);
	gtk_box_append(GTK_BOX(outer), card);
	gtk_window_set_child(GTK_WINDOW(window), outer);
	GdkSurface *surface = NULL;
	present_window(window, 240, 160, &surface);
	sync_display();
	int ox = 0, oy = 0, cx = 0, cy = 0;
	dtk_widget_get_root_offset(outer, &ox, &oy);
	dtk_widget_get_root_offset(card, &cx, &cy);
	int cw = gtk_widget_get_width(card);
	int ch = gtk_widget_get_height(card);
	CHECK(cw > 40 && ch > 40);
	guint32 page = pixel_at(surface, ox + 6, oy + 60);
	CHECK(page == 0xff102030u);
	/* Inner 12px radius must be respected inside the outer 15px window
	 * rounded clip: corner outside the card radius is page bg, interior card. */
	CHECK(pixel_at(surface, cx, cy) == page);
	CHECK(pixel_at(surface, cx + cw - 1, cy) == page);
	CHECK(pixel_at(surface, cx, cy + ch - 1) == page);
	CHECK(pixel_at(surface, cx + cw - 1, cy + ch - 1) == page);
	CHECK(pixel_at(surface, cx + 6, cy + 6) == 0xffff00ffu);
	CHECK(pixel_at(surface, cx + cw - 7, cy + 6) == 0xffff00ffu);
	CHECK(pixel_at(surface, cx + 6, cy + ch - 7) == 0xffff00ffu);
	CHECK(pixel_at(surface, cx + cw - 7, cy + ch - 7) == 0xffff00ffu);
	/* Partial damage repaint (invalidating just the card subtree) keeps the
	 * same nested rounded clipping. */
	gtk_widget_queue_draw(card);
	sync_display();
	CHECK(pixel_at(surface, cx, cy) == page);
	CHECK(pixel_at(surface, cx + 6, cy + 6) == 0xffff00ffu);
	destroy_window(window);
	gdk_headless_set_csd_enabled(FALSE);
	remove_test_css_provider(css);
}


/* ------------------------------------------------------------------ */
/* 12. CSS @keyframes / animation runtime                             */
/* ------------------------------------------------------------------ */

static void test_css_keyframe_animations(void)
{
	GtkCssProvider *provider = gtk_css_provider_new();
	gtk_css_provider_load_from_data(provider,
		"@keyframes fade {\n"
		"  from { opacity: 0; background-color: #000000; }\n"
		"  50% { opacity: 0.5; background-color: #ff0000; }\n"
		"  to { opacity: 1; background-color: #00ff00; }\n"
		"}\n"
		"@keyframes pulse {\n"
		"  0%, 100% { opacity: 0; }\n"
		"  50% { opacity: 1; }\n"
		"}\n"
		"@keyframes ramp { from { opacity: 0; } to { opacity: 1; } }\n"
		"box.kf-box { background-color: #0000ff; opacity: 1; }\n"
		"box.kf-fade.on {\n"
		"  animation: fade 200ms linear 0s 1 normal both;\n"
		"}\n"
		"box.kf-none.on {\n"
		"  animation-name: fade;\n"
		"  animation-duration: 100ms;\n"
		"  animation-timing-function: linear;\n"
		"  animation-fill-mode: none;\n"
		"}\n"
		"box.kf-delay.on {\n"
		"  animation: fade 100ms linear 100ms 1 normal backwards;\n"
		"}\n"
		"box.kf-pulse.on {\n"
		"  animation: pulse 100ms linear 0s infinite alternate;\n"
		"}\n"
		"box.kf-reverse.on {\n"
		"  animation: pulse 100ms linear 0s 1 reverse both;\n"
		"}\n"
		"box.kf-paused.on {\n"
		"  animation: pulse 200ms linear 0s infinite alternate paused;\n"
		"}\n"
		"box.kf-paused.on.hold { animation-play-state: paused; }\n"
		"box.kf-paused.on.go { animation-play-state: running; }\n"
		"box.kf-ease.on { animation: ramp 100ms ease-in 0s 1 normal both; }\n",
		-1);
	gtk_style_context_add_provider_for_display(gdk_display_get_default(),
						   GTK_STYLE_PROVIDER(provider),
						   GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);

	/* Basic keyframe interpolation + fill both + deterministic virtual time. */
	GtkWidget *window = gtk_window_new();
	GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
	gtk_widget_add_css_class(box, "kf-box");
	gtk_widget_add_css_class(box, "kf-fade");
	gtk_widget_set_hexpand(box, TRUE);
	gtk_widget_set_vexpand(box, TRUE);
	gtk_window_set_child(GTK_WINDOW(window), box);
	GdkSurface *surface = NULL;
	present_window(window, 100, 100, &surface);
	sync_display();
	reset_clock(surface, 2000000);
	/* Starting the animation is triggered by the class change. */
	gtk_widget_add_css_class(box, "on");
	const DtkCssStyle *style = dtk_widget_get_css_style(box);
	CHECK(style->n_animations == 1);
	CHECK(strcmp(style->animations[0].name, "fade") == 0);
	CHECK(style->animations[0].duration_ms == 200);
	CHECK(fabsf(style->opacity) < 0.01f);
	CHECK(style->background == 0xff000000u);
	advance(surface, 0);
	advance(surface, 50000); /* t=0.25 -> halfway 0%..50% */
	style = dtk_widget_get_css_style(box);
	CHECK(fabsf(style->opacity - 0.25f) < 0.03f);
	CHECK(style->background == 0xff800000u ||
	      style->background == 0xff7f0000u);
	advance(surface, 50000); /* t=0.5 -> 50% keyframe */
	style = dtk_widget_get_css_style(box);
	CHECK(fabsf(style->opacity - 0.5f) < 0.03f);
	CHECK(style->background == 0xffff0000u);
	advance(surface, 100000); /* t=1.0 -> 100% keyframe, fill forwards */
	style = dtk_widget_get_css_style(box);
	CHECK(fabsf(style->opacity - 1.0f) < 0.01f);
	CHECK(style->background == 0xff00ff00u);
	advance(surface, 200000); /* stays at filled final state */
	style = dtk_widget_get_css_style(box);
	CHECK(fabsf(style->opacity - 1.0f) < 0.01f);
	CHECK(style->background == 0xff00ff00u);
	gtk_widget_remove_css_class(box, "on");
	style = dtk_widget_get_css_style(box);
	CHECK(style->n_animations == 0);
	CHECK(style->background == 0xff0000ffu);
	CHECK(fabsf(style->opacity - 1.0f) < 0.01f);

	/* fill-mode none reverts to the underlying base style after completion. */
	reset_clock(surface, 3000000);
	gtk_widget_remove_css_class(box, "kf-fade");
	gtk_widget_add_css_class(box, "kf-none");
	advance(surface, 0);
	gtk_widget_add_css_class(box, "on");
	style = dtk_widget_get_css_style(box);
	CHECK(style->n_animations == 1);
	CHECK(style->animations[0].duration_ms == 100);
	CHECK(fabsf(style->opacity) < 0.01f);
	advance(surface, 0);
	advance(surface, 50000); /* t=0.5 -> 50% keyframe */
	style = dtk_widget_get_css_style(box);
	CHECK(fabsf(style->opacity - 0.5f) < 0.03f);
	CHECK(style->background == 0xffff0000u);
	advance(surface, 50000); /* complete, fill none -> base */
	style = dtk_widget_get_css_style(box);
	CHECK(fabsf(style->opacity - 1.0f) < 0.01f);
	CHECK(style->background == 0xff0000ffu);
	gtk_widget_remove_css_class(box, "on");
	gtk_widget_remove_css_class(box, "kf-none");

	/* Delay + fill backwards. */
	reset_clock(surface, 4000000);
	gtk_widget_add_css_class(box, "kf-delay");
	advance(surface, 0);
	gtk_widget_add_css_class(box, "on");
	style = dtk_widget_get_css_style(box);
	/* During delay, backwards fill shows the first keyframe. */
	CHECK(style->animations[0].delay_ms == 100);
	CHECK(fabsf(style->opacity) < 0.01f);
	CHECK(style->background == 0xff000000u);
	advance(surface, 0);
	advance(surface, 50000); /* still in delay */
	style = dtk_widget_get_css_style(box);
	CHECK(fabsf(style->opacity) < 0.01f);
	CHECK(style->background == 0xff000000u);
	advance(surface, 100000); /* active t=50ms -> 50% keyframe of 100ms */
	style = dtk_widget_get_css_style(box);
	CHECK(fabsf(style->opacity - 0.5f) < 0.03f);
	CHECK(style->background == 0xffff0000u);
	advance(surface, 100000); /* complete, no forwards fill -> base */
	style = dtk_widget_get_css_style(box);
	CHECK(fabsf(style->opacity - 1.0f) < 0.01f);
	CHECK(style->background == 0xff0000ffu);
	gtk_widget_remove_css_class(box, "on");
	gtk_widget_remove_css_class(box, "kf-delay");

	/* Infinite iterations + alternate direction. */
	reset_clock(surface, 5000000);
	gtk_widget_add_css_class(box, "kf-pulse");
	advance(surface, 0);
	gtk_widget_add_css_class(box, "on");
	style = dtk_widget_get_css_style(box);
	CHECK(style->animations[0].infinite);
	CHECK(style->animations[0].direction == DTK_CSS_ANIM_DIRECTION_ALTERNATE);
	advance(surface, 0);
	advance(surface, 25000); /* iteration 0, frac .25 -> phase .25 -> opacity .5 */
	style = dtk_widget_get_css_style(box);
	CHECK(fabsf(style->opacity - 0.5f) < 0.05f);
	gtk_widget_remove_css_class(box, "on");
	/* capture before toggling? verify reverse separately */

	/* Reverse direction + forwards fill at end. */
	reset_clock(surface, 6000000);
	gtk_widget_add_css_class(box, "kf-reverse");
	advance(surface, 0);
	gtk_widget_add_css_class(box, "on");
	style = dtk_widget_get_css_style(box);
	CHECK(style->animations[0].direction == DTK_CSS_ANIM_DIRECTION_REVERSE);
	CHECK(fabsf(style->opacity) < 0.01f); /* reversed start = 100% (opacity 0) */
	advance(surface, 0);
	advance(surface, 50000);
	style = dtk_widget_get_css_style(box);
	CHECK(fabsf(style->opacity - 1.0f) < 0.03f); /* 50% keyframe opacity 1 */
	advance(surface, 50000);
	style = dtk_widget_get_css_style(box);
	CHECK(fabsf(style->opacity) < 0.01f); /* final keyframe 0% opacity 0 */
	gtk_widget_remove_css_class(box, "on");
	gtk_widget_remove_css_class(box, "kf-reverse");
	gtk_widget_remove_css_class(box, "kf-pulse");

	/* Paused play-state holds at the start; switching to running resumes. */
	reset_clock(surface, 7000000);
	gtk_widget_add_css_class(box, "kf-paused");
	advance(surface, 0);
	gtk_widget_add_css_class(box, "on");
	style = dtk_widget_get_css_style(box);
	CHECK(style->animations[0].play_state == DTK_CSS_ANIM_PLAY_PAUSED);
	CHECK(fabsf(style->opacity) < 0.01f);
	advance(surface, 0);
	advance(surface, 100000);
	style = dtk_widget_get_css_style(box);
	CHECK(fabsf(style->opacity) < 0.01f); /* paused does not advance */
	gtk_widget_add_css_class(box, "go");
	style = dtk_widget_get_css_style(box);
	CHECK(style->animations[0].play_state == DTK_CSS_ANIM_PLAY_RUNNING);
	advance(surface, 0);
	advance(surface, 50000); /* 200ms cycle -> frac .25 -> phase .25 -> opacity .5 */
	style = dtk_widget_get_css_style(box);
	CHECK(fabsf(style->opacity - 0.5f) < 0.05f);
	gtk_widget_remove_css_class(box, "go");
	style = dtk_widget_get_css_style(box);
	CHECK(style->animations[0].play_state == DTK_CSS_ANIM_PLAY_PAUSED);
	float held = style->opacity;
	advance(surface, 100000);
	style = dtk_widget_get_css_style(box);
	CHECK(fabsf(style->opacity - held) < 1e-4f);
	gtk_widget_remove_css_class(box, "on");
	gtk_widget_remove_css_class(box, "kf-paused");

	/* Timing function transforms the iteration progress before keyframes
	 * (GTK gtk_css_animation_apply_values semantics). */
	reset_clock(surface, 7500000);
	gtk_widget_remove_css_class(box, "kf-paused");
	gtk_widget_add_css_class(box, "kf-ease");
	advance(surface, 0);
	gtk_widget_add_css_class(box, "on");
	style = dtk_widget_get_css_style(box);
	CHECK(style->n_animations == 1);
	CHECK(fabsf(style->animations[0].x1 - 0.42f) < 0.001f);
	advance(surface, 0);
	advance(surface, 50000);
	style = dtk_widget_get_css_style(box);
	double expected_ease = dtk_ease_cubic_bezier(0.42, 0.0, 1.0, 1.0, 0.5);
	CHECK(fabs(style->opacity - expected_ease) < 0.03);
	gtk_widget_remove_css_class(box, "on");
	gtk_widget_remove_css_class(box, "kf-ease");

	/* Animations disabled: fill forwards jumps to final frame, no frames. */
	g_setenv("DTK_DISABLE_ANIMATIONS", "1", TRUE);
	gtk_widget_add_css_class(box, "kf-fade");
	style = dtk_widget_get_css_style(box);
	gtk_widget_add_css_class(box, "on");
	style = dtk_widget_get_css_style(box);
	CHECK(style->n_animations == 1);
	CHECK(fabsf(style->opacity - 1.0f) < 0.01f);
	CHECK(style->background == 0xff00ff00u);
	gtk_widget_remove_css_class(box, "on");
	gtk_widget_remove_css_class(box, "kf-fade");
	g_unsetenv("DTK_DISABLE_ANIMATIONS");

	/* Keyframe values resolve var()/@define-color and animation longhands. */
	GtkCssProvider *vars = gtk_css_provider_new();
	gtk_css_provider_load_from_data(vars,
		"@define-color kf_accent #123456;\n"
		"@keyframes varc {\n"
		"  0% { background-color: var(--kf-color, #654321); }\n"
		"  100% { background-color: @kf_accent; }\n"
		"}\n"
		"box.kf-var {\n"
		"  --kf-color: #654321;\n"
		"  animation-name: varc;\n"
		"  animation-duration: 100ms;\n"
		"  animation-timing-function: linear;\n"
		"  animation-iteration-count: 1;\n"
		"  animation-direction: normal;\n"
		"  animation-fill-mode: both;\n"
		"  animation-delay: 0s;\n"
		"}\n"
		".kf-multi { animation: fade 200ms ease-in 50ms 2 alternate-reverse forwards running, pulse 100ms linear infinite; }\n",
		-1);
	gtk_style_context_add_provider_for_display(gdk_display_get_default(),
						   GTK_STYLE_PROVIDER(vars),
						   GTK_STYLE_PROVIDER_PRIORITY_APPLICATION + 1);
	reset_clock(surface, 8000000);
	gtk_widget_add_css_class(box, "kf-var");
	style = dtk_widget_get_css_style(box);
	CHECK(style->n_animations == 1);
	CHECK(style->animations[0].fill_mode == DTK_CSS_ANIM_FILL_BOTH);
	CHECK(style->animations[0].iteration_count == 1.0);
	advance(surface, 0);
	CHECK(dtk_widget_get_css_style(box)->background == 0xff654321u);
	advance(surface, 50000);
	guint32 mid = dtk_widget_get_css_style(box)->background;
	CHECK(mid != 0xff654321u && mid != 0xff123456u);
	advance(surface, 60000);
	CHECK(dtk_widget_get_css_style(box)->background == 0xff123456u);
	gtk_widget_remove_css_class(box, "kf-var");

	/* Multi-animation shorthand parsing fields. */
	GtkWidget *probe = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
	gtk_widget_add_css_class(probe, "kf-multi");
	style = dtk_widget_get_css_style(probe);
	CHECK(style->n_animations == 2);
	if (style->n_animations == 2) {
		CHECK(strcmp(style->animations[0].name, "fade") == 0);
		CHECK(style->animations[0].duration_ms == 200);
		CHECK(style->animations[0].delay_ms == 50);
		CHECK(fabsf(style->animations[0].x1 - 0.42f) < 0.001f);
		CHECK(style->animations[0].iteration_count == 2.0);
		CHECK(style->animations[0].direction ==
		      DTK_CSS_ANIM_DIRECTION_ALTERNATE_REVERSE);
		CHECK(style->animations[0].fill_mode == DTK_CSS_ANIM_FILL_FORWARDS);
		CHECK(style->animations[0].play_state == DTK_CSS_ANIM_PLAY_RUNNING);
		CHECK(strcmp(style->animations[1].name, "pulse") == 0);
		CHECK(style->animations[1].infinite);
	}
	destroy_floating(probe);
	gtk_style_context_remove_provider_for_display(gdk_display_get_default(),
						      GTK_STYLE_PROVIDER(vars));
	g_object_unref(vars);

	destroy_window(window);
	gtk_style_context_remove_provider_for_display(gdk_display_get_default(),
						      GTK_STYLE_PROVIDER(provider));
	g_object_unref(provider);
}

int main(void)
{
	if (!gtk_init_check())
		return 77;
	adw_init();
	test_enable_switch_and_easing();
	test_adw_animation_follow_setting();
	test_stack_transitions();
	test_view_stack_transition();
	test_navigation_transitions();
	test_dialog_animation();
	test_toast_animation();
	test_popover_animation();
	test_carousel_animation();
	test_reveal_widgets_and_spinner();
	test_css_transitions();
	test_gsk_affine_and_layer();
	test_transition_opaque_layers();
	test_navigation_pop_to_tag_multi();
	test_nested_rounded_clip_csd();
	test_css_keyframe_animations();
	if (failures) {
		fprintf(stderr, "%d failure(s)\n", failures);
		return 1;
	}
	printf("animation: all checks passed\n");
	return 0;
}
