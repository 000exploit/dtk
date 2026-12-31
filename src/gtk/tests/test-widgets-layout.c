/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * Unit tests for the first foundational layout/widget batch:
 * GtkGrid, GtkStack/StackPage, GtkOverlay, GtkRevealer, GtkCenterBox,
 * GtkFrame, GtkViewport (+ GtkScrolledWindow coordination), GtkSizeGroup,
 * GdkPaintable/GdkTexture/PNG decoder, GskTextureNode and GtkImage.
 */
#include <gtk/gtk.h>
#include <gdk/gdkheadless.h>
#include "gdk-private.h"
#include "gtk-private.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

/* Legacy layout/CSS expectations use the un-compacted default density even
 * for tiny test surfaces; opt these windows out of automatic compact mode. */
static GtkWidget *dtk_test_window_new(void)
{
	GtkWidget *window = gtk_window_new();
	dtk_window_set_auto_compact_enabled(GTK_WINDOW(window), FALSE);
	return window;
}
#define gtk_window_new() dtk_test_window_new()

static int failures;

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

#define CHECK(cond) \
	do { \
		if (!(cond)) { \
			fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
			failures++; \
		} \
	} while (0)

/* ------------------------------------------------------------------ */
/* Test helpers                                                        */
/* ------------------------------------------------------------------ */

static GdkDisplay *present_window(GtkWidget *window, GdkSurface **out_surface)
{
	gtk_window_present(GTK_WINDOW(window));
	GdkSurface *surface = gtk_native_get_surface(GTK_NATIVE(window));
	GdkDisplay *display = gdk_surface_get_display(surface);
	gdk_display_sync(display);
	if (out_surface)
		*out_surface = surface;
	return display;
}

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

static void check_bounds(GtkWidget *widget, GtkWidget *target, float x, float y, float w, float h)
{
	graphene_rect_t b;
	if (!gtk_widget_compute_bounds(widget, target, &b)) {
		fprintf(stderr, "FAIL compute_bounds failed for %s\n", G_OBJECT_TYPE_NAME(widget));
		failures++;
		return;
	}
	if (fabsf(b.origin.x - x) > 0.5f || fabsf(b.origin.y - y) > 0.5f ||
	    fabsf(b.size.width - w) > 0.5f || fabsf(b.size.height - h) > 0.5f) {
		fprintf(stderr,
			"FAIL bounds %s: got (%.1f,%.1f %.1fx%.1f) expected (%.1f,%.1f %.1fx%.1f)\n",
			G_OBJECT_TYPE_NAME(widget), b.origin.x, b.origin.y, b.size.width,
			b.size.height, x, y, w, h);
		failures++;
	}
}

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

/* Solid-color custom widget used for painting/picking/clipping checks. */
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

static GtkWidget *test_solid_new(guint32 argb, int width, int height)
{
	TestSolid *self = g_object_new(test_solid_get_type(), NULL);
	self->color = (GdkRGBA){
		(float)((argb >> 16) & 0xff) / 255.0f,
		(float)((argb >> 8) & 0xff) / 255.0f,
		(float)(argb & 0xff) / 255.0f,
		(float)((argb >> 24) & 0xff) / 255.0f
	};
	gtk_widget_set_size_request(GTK_WIDGET(self), width, height);
	return GTK_WIDGET(self);
}

static GdkTexture *solid_texture(guint8 r, guint8 g, guint8 b, guint8 a)
{
	guint8 px[4] = { r, g, b, a };
	return gdk_texture_new_from_data(1, 1, 4, GDK_MEMORY_R8G8B8A8_PREMULTIPLIED, px);
}

/* ------------------------------------------------------------------ */
/* Grid                                                                */
/* ------------------------------------------------------------------ */

static void test_grid(void)
{
	GtkWidget *grid = gtk_grid_new();
	CHECK(g_object_is_floating(grid));
	CHECK(g_strcmp0(gtk_widget_get_css_name(grid), "grid") == 0);

	GtkWidget *a = gtk_label_new("aa");       /* 18x20 */
	GtkWidget *b = gtk_label_new("bbbb");     /* 36x20 */
	GtkWidget *c = gtk_label_new("cccccc");   /* 54x20, spans 2 cols */
	gtk_grid_attach(GTK_GRID(grid), a, 0, 0, 1, 1);
	gtk_grid_attach(GTK_GRID(grid), b, 1, 0, 1, 1);
	gtk_grid_attach(GTK_GRID(grid), c, 0, 1, 2, 1);
	CHECK(gtk_grid_get_child_at(GTK_GRID(grid), 0, 0) == a);
	CHECK(gtk_grid_get_child_at(GTK_GRID(grid), 1, 0) == b);
	CHECK(gtk_grid_get_child_at(GTK_GRID(grid), 0, 1) == c);
	CHECK(gtk_grid_get_child_at(GTK_GRID(grid), 1, 1) == c);
	CHECK(gtk_grid_get_child_at(GTK_GRID(grid), 2, 0) == NULL);

	int col = 0, row = 0, width = 0, height = 0;
	gtk_grid_query_child(GTK_GRID(grid), c, &col, &row, &width, &height);
	CHECK(col == 0 && row == 1 && width == 2 && height == 1);

	gtk_grid_set_row_spacing(GTK_GRID(grid), 4);
	gtk_grid_set_column_spacing(GTK_GRID(grid), 8);
	CHECK(gtk_grid_get_row_spacing(GTK_GRID(grid)) == 4);
	CHECK(gtk_grid_get_column_spacing(GTK_GRID(grid)) == 8);

	int min_w = 0, nat_w = 0, min_h = 0, nat_h = 0;
	gtk_widget_measure(grid, GTK_ORIENTATION_HORIZONTAL, -1, &min_w, &nat_w, NULL, NULL);
	gtk_widget_measure(grid, GTK_ORIENTATION_VERTICAL, -1, &min_h, &nat_h, NULL, NULL);
	CHECK(min_w == 60 && nat_w == 60);
	CHECK(min_h == 40 && nat_h == 40);
	/* Height-for-width vertical measurement through for_size. */
	int min_hw = 0, nat_hw = 0;
	gtk_widget_measure(grid, GTK_ORIENTATION_VERTICAL, 56, &min_hw, &nat_hw, NULL, NULL);
	CHECK(min_hw == 40 && nat_hw == 40);

	/* Hidden children are skipped. */
	GtkWidget *hidden = gtk_label_new("hidden-long-label");
	gtk_grid_attach(GTK_GRID(grid), hidden, 2, 0, 1, 1);
	gtk_widget_set_visible(hidden, FALSE);
	gtk_widget_measure(grid, GTK_ORIENTATION_HORIZONTAL, -1, &min_w, &nat_w, NULL, NULL);
	CHECK(min_w == 60 && nat_w == 60);
	gtk_grid_remove(GTK_GRID(grid), hidden);

	/* Properties must drive the same state as setters. */
	guint sp = 0;
	gboolean hom = TRUE;
	g_object_set(grid, "row-spacing", 5u, "column-spacing", 3u, "row-homogeneous",
		     FALSE, "column-homogeneous", FALSE, NULL);
	g_object_get(grid, "row-spacing", &sp, "column-homogeneous", &hom, NULL);
	CHECK(sp == 5 && !hom);
	CHECK(gtk_grid_get_row_spacing(GTK_GRID(grid)) == 5);
	CHECK(gtk_grid_get_column_spacing(GTK_GRID(grid)) == 3);
	gtk_grid_set_row_spacing(GTK_GRID(grid), 4);
	gtk_grid_set_column_spacing(GTK_GRID(grid), 8);

	gtk_grid_set_baseline_row(GTK_GRID(grid), 1);
	CHECK(gtk_grid_get_baseline_row(GTK_GRID(grid)) == 1);
	CHECK(gtk_grid_get_row_baseline_position(GTK_GRID(grid), 1) ==
	      GTK_BASELINE_POSITION_CENTER);
	gtk_grid_set_row_baseline_position(GTK_GRID(grid), 1, GTK_BASELINE_POSITION_BOTTOM);
	CHECK(gtk_grid_get_row_baseline_position(GTK_GRID(grid), 1) ==
	      GTK_BASELINE_POSITION_BOTTOM);

	/* Allocation. */
	GtkWidget *window = gtk_window_new();
	gtk_window_set_default_size(GTK_WINDOW(window), 200, 100);
	gtk_window_set_child(GTK_WINDOW(window), grid);
	present_window(window, NULL);
	check_bounds(a, window, 0, 0, 16, 18);
	check_bounds(b, window, 24, 0, 36, 18);
	check_bounds(c, window, 0, 22, 60, 18);

	/* Expand distribution: extra width goes to columns containing an
	 * expanding child. */
	gtk_widget_set_hexpand(b, TRUE);
	gtk_widget_queue_resize(grid);
	gdk_display_sync(gtk_widget_get_display(grid));
	CHECK(gtk_widget_get_width(b) == 176);
	check_bounds(a, window, 0, 0, 16, 18);
	check_bounds(b, window, 24, 0, 176, 18);
	check_bounds(c, window, 0, 22, 200, 18);

	/* Homogeneous columns share the width equally. */
	gtk_widget_set_hexpand(b, FALSE);
	gtk_grid_set_column_homogeneous(GTK_GRID(grid), TRUE);
	gtk_grid_set_row_homogeneous(GTK_GRID(grid), TRUE);
	gtk_widget_queue_resize(grid);
	gdk_display_sync(gtk_widget_get_display(grid));
	CHECK(gtk_grid_get_column_homogeneous(GTK_GRID(grid)));
	CHECK(gtk_grid_get_row_homogeneous(GTK_GRID(grid)));
	gtk_widget_measure(grid, GTK_ORIENTATION_HORIZONTAL, -1, &min_w, &nat_w, NULL, NULL);
	CHECK(min_w == 80 && nat_w == 80); /* 36 + 8 + 36 */
	/* 200 width with 8 spacing: columns (200-8)/2 = 96 each; rows (100-4)/2=48. */
	check_bounds(a, window, 0, 0, 96, 48);
	check_bounds(b, window, 104, 0, 96, 48);
	check_bounds(c, window, 0, 52, 200, 48);
	gtk_grid_set_column_homogeneous(GTK_GRID(grid), FALSE);
	gtk_grid_set_row_homogeneous(GTK_GRID(grid), FALSE);

	/* attach_next_to including negative positions. */
	GtkWidget *g2 = gtk_grid_new();
	GtkWidget *p1 = gtk_label_new("1");
	GtkWidget *p2 = gtk_label_new("2");
	GtkWidget *p3 = gtk_label_new("3");
	GtkWidget *p4 = gtk_label_new("4");
	gtk_grid_attach(GTK_GRID(g2), p1, 0, 0, 1, 1);
	gtk_grid_attach_next_to(GTK_GRID(g2), p2, p1, GTK_POS_RIGHT, 1, 1);
	gtk_grid_attach_next_to(GTK_GRID(g2), p3, p2, GTK_POS_BOTTOM, 1, 1);
	gtk_grid_attach_next_to(GTK_GRID(g2), p4, p1, GTK_POS_LEFT, 1, 1);
	CHECK(gtk_grid_get_child_at(GTK_GRID(g2), 1, 0) == p2);
	CHECK(gtk_grid_get_child_at(GTK_GRID(g2), 1, 1) == p3);
	CHECK(gtk_grid_get_child_at(GTK_GRID(g2), -1, 0) == p4);
	gtk_grid_query_child(GTK_GRID(g2), p4, &col, &row, NULL, NULL);
	CHECK(col == -1 && row == 0);
	gtk_widget_measure(g2, GTK_ORIENTATION_HORIZONTAL, -1, &min_w, &nat_w, NULL, NULL);
	CHECK(min_w == 23); /* 9 + 5 + 9 */
	gtk_widget_measure(g2, GTK_ORIENTATION_VERTICAL, -1, &min_h, &nat_h, NULL, NULL);
	CHECK(min_h == 36);

	/* Removal and external unparenting must not leave stale records. */
	g_object_ref(p2);
	gtk_grid_remove(GTK_GRID(g2), p2);
	CHECK(gtk_grid_get_child_at(GTK_GRID(g2), 1, 0) == NULL);
	gtk_grid_query_child(GTK_GRID(g2), p2, &col, &row, &width, &height);
	CHECK(col == -1 && row == -1 && width == 0 && height == 0);
	gtk_grid_attach(GTK_GRID(g2), p2, 2, 2, 1, 1);
	CHECK(gtk_grid_get_child_at(GTK_GRID(g2), 2, 2) == p2);
	g_object_unref(p2);
	g_object_ref(p3);
	gtk_widget_unparent(p3);
	CHECK(gtk_grid_get_child_at(GTK_GRID(g2), 1, 1) == NULL);
	g_object_unref(p3);
	gtk_window_destroy(GTK_WINDOW(window));
	destroy_floating(g2);

	/* Child margins participate in grid cell sizing. */
	GtkWidget *g3 = gtk_grid_new();
	GtkWidget *m1 = gtk_label_new("aa");
	gtk_widget_set_margin_start(m1, 4);
	gtk_widget_set_margin_end(m1, 4);
	gtk_grid_attach(GTK_GRID(g3), m1, 0, 0, 1, 1);
	gtk_widget_measure(g3, GTK_ORIENTATION_HORIZONTAL, -1, &min_w, &nat_w, NULL, NULL);
	CHECK(min_w == 24 && nat_w == 24);
	destroy_floating(g3);
}

/* ------------------------------------------------------------------ */
/* Stack                                                               */
/* ------------------------------------------------------------------ */

static int stack_visible_notifies;
static int stack_name_notifies;
static void on_stack_visible_notify(GObject *obj, GParamSpec *pspec, gpointer data)
{
	(void)obj;
	(void)pspec;
	(void)data;
	stack_visible_notifies++;
}
static void on_stack_name_notify(GObject *obj, GParamSpec *pspec, gpointer data)
{
	(void)obj;
	(void)pspec;
	(void)data;
	stack_name_notifies++;
}

static void test_stack(void)
{
	GtkWidget *stack = gtk_stack_new();
	CHECK(g_strcmp0(gtk_widget_get_css_name(stack), "stack") == 0);
	CHECK(gtk_stack_get_hhomogeneous(GTK_STACK(stack)));
	CHECK(gtk_stack_get_vhomogeneous(GTK_STACK(stack)));
	CHECK(gtk_stack_get_transition_type(GTK_STACK(stack)) ==
	      GTK_STACK_TRANSITION_TYPE_NONE);
	CHECK(gtk_stack_get_transition_duration(GTK_STACK(stack)) == 200);
	CHECK(!gtk_stack_get_transition_running(GTK_STACK(stack)));
	CHECK(gtk_stack_get_visible_child(GTK_STACK(stack)) == NULL);
	CHECK(gtk_stack_get_visible_child_name(GTK_STACK(stack)) == NULL);

	GtkWidget *one = gtk_label_new("one");             /* 28x20 */
	GtkWidget *two = gtk_label_new("secondlong");      /* 86x20 */
	GtkStackPage *page_one = gtk_stack_add_named(GTK_STACK(stack), one, "one");
	CHECK(page_one != NULL);
	CHECK(gtk_stack_get_page(GTK_STACK(stack), one) == page_one);
	CHECK(gtk_stack_page_get_child(page_one) == one);
	CHECK(g_strcmp0(gtk_stack_page_get_name(page_one), "one") == 0);
	CHECK(gtk_stack_get_visible_child(GTK_STACK(stack)) == one);
	CHECK(g_strcmp0(gtk_stack_get_visible_child_name(GTK_STACK(stack)), "one") == 0);
	CHECK(gtk_stack_page_get_visible(page_one));
	GtkStackPage *page_two = gtk_stack_add_titled(GTK_STACK(stack), two, "two", "Second");
	CHECK(page_two != NULL);
	CHECK(g_strcmp0(gtk_stack_page_get_title(page_two), "Second") == 0);
	CHECK(g_strcmp0(gtk_stack_get_visible_child_name(GTK_STACK(stack)), "one") == 0);
	CHECK(gtk_stack_get_child_by_name(GTK_STACK(stack), "two") == two);

	GTK_WIDGET(stack);
	gtk_stack_page_set_icon_name(page_two, "document-open-symbolic");
	CHECK(g_strcmp0(gtk_stack_page_get_icon_name(page_two), "document-open-symbolic") == 0);
	gtk_stack_page_set_needs_attention(page_two, TRUE);
	CHECK(gtk_stack_page_get_needs_attention(page_two));
	gtk_stack_page_set_use_underline(page_two, TRUE);
	CHECK(gtk_stack_page_get_use_underline(page_two));
	gtk_stack_page_set_title(page_two, "Second Page");
	CHECK(g_strcmp0(gtk_stack_page_get_title(page_two), "Second Page") == 0);

	int min_w = 0, nat_w = 0;
	gtk_widget_measure(stack, GTK_ORIENTATION_HORIZONTAL, -1, &min_w, &nat_w, NULL, NULL);
	CHECK(min_w == 82 && nat_w == 82);
	gtk_stack_set_hhomogeneous(GTK_STACK(stack), FALSE);
	CHECK(!gtk_stack_get_hhomogeneous(GTK_STACK(stack)));
	gtk_widget_measure(stack, GTK_ORIENTATION_HORIZONTAL, -1, &min_w, &nat_w, NULL, NULL);
	CHECK(min_w == 26 && nat_w == 26);
	gtk_stack_set_hhomogeneous(GTK_STACK(stack), TRUE);

	stack_visible_notifies = 0;
	stack_name_notifies = 0;
	g_signal_connect(stack, "notify::visible-child", G_CALLBACK(on_stack_visible_notify),
			 NULL);
	g_signal_connect(stack, "notify::visible-child-name", G_CALLBACK(on_stack_name_notify),
			 NULL);
	gtk_stack_set_visible_child_name(GTK_STACK(stack), "two");
	CHECK(gtk_stack_get_visible_child(GTK_STACK(stack)) == two);
	CHECK(g_strcmp0(gtk_stack_get_visible_child_name(GTK_STACK(stack)), "two") == 0);
	CHECK(stack_visible_notifies >= 1);
	CHECK(stack_name_notifies >= 1);
	CHECK(gtk_stack_page_get_visible(page_one));
	CHECK(gtk_stack_page_get_visible(page_two));
	stack_visible_notifies = 0;
	stack_name_notifies = 0;
	gtk_stack_set_visible_child(GTK_STACK(stack), one);
	CHECK(gtk_stack_get_visible_child(GTK_STACK(stack)) == one);
	CHECK(stack_visible_notifies >= 1);
	CHECK(stack_name_notifies >= 1);

	/* g_object_set visible-child-name property. */
	stack_name_notifies = 0;
	g_object_set(stack, "visible-child-name", "two", NULL);
	CHECK(gtk_stack_get_visible_child(GTK_STACK(stack)) == two);
	CHECK(stack_name_notifies >= 1);
	GtkWidget *vis = NULL;
	g_object_get(stack, "visible-child", &vis, NULL);
	CHECK(vis == two);
	g_object_unref(vis);

	/* Layout: only visible page allocated the full area. */
	GtkWidget *window = gtk_window_new();
	gtk_window_set_default_size(GTK_WINDOW(window), 200, 80);
	gtk_window_set_child(GTK_WINDOW(window), stack);
	present_window(window, NULL);
	check_bounds(two, window, 0, 0, 200, 80);
	CHECK(gtk_widget_get_width(one) == 0 && gtk_widget_get_height(one) == 0);
	gtk_stack_set_visible_child(GTK_STACK(stack), one);
	present_window(window, NULL);
	check_bounds(one, window, 0, 0, 200, 80);
	CHECK(gtk_widget_get_width(two) == 0 && gtk_widget_get_height(two) == 0);

	/* Transition API is safe and stores values. */
	gtk_stack_set_transition_type(GTK_STACK(stack), GTK_STACK_TRANSITION_TYPE_CROSSFADE);
	CHECK(gtk_stack_get_transition_type(GTK_STACK(stack)) ==
	      GTK_STACK_TRANSITION_TYPE_CROSSFADE);
	gtk_stack_set_transition_duration(GTK_STACK(stack), 120);
	CHECK(gtk_stack_get_transition_duration(GTK_STACK(stack)) == 120);
	gtk_stack_set_interpolate_size(GTK_STACK(stack), TRUE);
	CHECK(gtk_stack_get_interpolate_size(GTK_STACK(stack)));
	gtk_stack_set_interpolate_size(GTK_STACK(stack), FALSE);
	gtk_stack_set_visible_child_full(GTK_STACK(stack), "two",
					 GTK_STACK_TRANSITION_TYPE_SLIDE_LEFT);
	CHECK(gtk_stack_get_visible_child(GTK_STACK(stack)) == two);
	/* Real layer-cached slide transition runs on the frame clock. */
	CHECK(gtk_stack_get_transition_running(GTK_STACK(stack)));
	gdk_display_sync(gtk_widget_get_display(window));
	CHECK(!gtk_stack_get_transition_running(GTK_STACK(stack)));
	GtkSelectionModel *pages = gtk_stack_get_pages(GTK_STACK(stack));
	CHECK(pages != NULL);
	CHECK(g_list_model_get_n_items(G_LIST_MODEL(pages)) == 2);
	CHECK(!gtk_selection_model_is_selected(pages, 0));
	CHECK(gtk_selection_model_is_selected(pages, 1));
	CHECK(gtk_selection_model_select_item(pages, 0, TRUE));
	CHECK(gtk_stack_get_visible_child(GTK_STACK(stack)) == one);
	CHECK(gtk_selection_model_select_item(pages, 1, TRUE));
	CHECK(gtk_stack_get_visible_child(GTK_STACK(stack)) == two);
	g_object_unref(pages);

	/* Hide a page through the page object; visible selection updates. */
	gtk_stack_page_set_visible(page_two, FALSE);
	CHECK(!gtk_stack_page_get_visible(page_two));
	CHECK(gtk_stack_get_visible_child(GTK_STACK(stack)) == one);
	/* Cannot select an invisible page. */
	gtk_stack_set_visible_child(GTK_STACK(stack), two);
	CHECK(gtk_stack_get_visible_child(GTK_STACK(stack)) == one);
	gtk_stack_page_set_visible(page_two, TRUE);

	/* Remove visible page -> falls back to remaining page. */
	gtk_stack_set_visible_child(GTK_STACK(stack), two);
	gtk_stack_remove(GTK_STACK(stack), two);
	CHECK(gtk_stack_get_child_by_name(GTK_STACK(stack), "two") == NULL);
	CHECK(gtk_stack_get_visible_child(GTK_STACK(stack)) == one);
	CHECK(g_strcmp0(gtk_stack_get_visible_child_name(GTK_STACK(stack)), "one") == 0);
	gtk_stack_remove(GTK_STACK(stack), one);
	CHECK(gtk_stack_get_visible_child(GTK_STACK(stack)) == NULL);
	gtk_window_destroy(GTK_WINDOW(window));

	/* Standalone GtkStackPage constructor and set_child. */
	GtkWidget *sc1 = gtk_label_new("page child 1");
	GtkStackPage *page = gtk_stack_page_new(sc1);
	CHECK(page != NULL);
	CHECK(gtk_stack_page_get_child(page) == sc1);
	CHECK(gtk_stack_page_get_visible(page));
	gboolean pvis = FALSE;
	g_object_get(page, "visible", &pvis, NULL);
	CHECK(pvis);
	GtkWidget *sc2 = gtk_label_new("page child 2");
	gtk_stack_page_set_child(page, sc2);
	CHECK(gtk_stack_page_get_child(page) == sc2);
	g_object_unref(page);

	/* Stack disposal with multiple pages. */
	GtkWidget *s2 = gtk_stack_new();
	gtk_stack_add_child(GTK_STACK(s2), gtk_label_new("a"));
	gtk_stack_add_named(GTK_STACK(s2), gtk_label_new("b"), NULL);
	CHECK(gtk_stack_get_child_by_name(GTK_STACK(s2), "page1") == NULL);
	CHECK(gtk_stack_get_visible_child_name(GTK_STACK(s2)) == NULL);
	destroy_floating(s2);
}

/* ------------------------------------------------------------------ */
/* Overlay                                                             */
/* ------------------------------------------------------------------ */

static void test_overlay(void)
{
	GtkWidget *overlay = gtk_overlay_new();
	CHECK(g_strcmp0(gtk_widget_get_css_name(overlay), "overlay") == 0);
	GtkWidget *main_w = test_solid_new(0xffff0000u, 0, 0); /* red */
	GtkWidget *ov1 = test_solid_new(0xff0000ffu, 40, 40);  /* blue */
	GtkWidget *ov2 = test_solid_new(0xff00ff00u, 20, 20);  /* green */
	gtk_overlay_set_child(GTK_OVERLAY(overlay), main_w);
	CHECK(gtk_overlay_get_child(GTK_OVERLAY(overlay)) == main_w);
	gtk_overlay_add_overlay(GTK_OVERLAY(overlay), ov1);
	gtk_overlay_add_overlay(GTK_OVERLAY(overlay), ov2);
	gtk_widget_set_halign(ov1, GTK_ALIGN_CENTER);
	gtk_widget_set_valign(ov1, GTK_ALIGN_CENTER);
	gtk_widget_set_halign(ov2, GTK_ALIGN_CENTER);
	gtk_widget_set_valign(ov2, GTK_ALIGN_CENTER);
	CHECK(!gtk_overlay_get_measure_overlay(GTK_OVERLAY(overlay), ov1));
	CHECK(!gtk_overlay_get_clip_overlay(GTK_OVERLAY(overlay), ov1));
	gtk_overlay_set_clip_overlay(GTK_OVERLAY(overlay), ov1, TRUE);
	CHECK(gtk_overlay_get_clip_overlay(GTK_OVERLAY(overlay), ov1));
	gtk_overlay_set_clip_overlay(GTK_OVERLAY(overlay), ov1, FALSE);

	int min_w = 0, nat_w = 0, min_h = 0, nat_h = 0;
	gtk_widget_measure(overlay, GTK_ORIENTATION_HORIZONTAL, -1, &min_w, &nat_w, NULL, NULL);
	gtk_widget_measure(overlay, GTK_ORIENTATION_VERTICAL, -1, &min_h, &nat_h, NULL, NULL);
	CHECK(min_w == 0 && nat_w == 0 && min_h == 0 && nat_h == 0);
	gtk_overlay_set_measure_overlay(GTK_OVERLAY(overlay), ov1, TRUE);
	CHECK(gtk_overlay_get_measure_overlay(GTK_OVERLAY(overlay), ov1));
	gtk_widget_measure(overlay, GTK_ORIENTATION_HORIZONTAL, -1, &min_w, &nat_w, NULL, NULL);
	CHECK(min_w == 40 && nat_w == 40);
	gtk_overlay_set_measure_overlay(GTK_OVERLAY(overlay), ov1, FALSE);

	GtkWidget *window = gtk_window_new();
	gtk_window_set_default_size(GTK_WINDOW(window), 100, 80);
	gtk_window_set_child(GTK_WINDOW(window), overlay);
	GdkSurface *surface = NULL;
	present_window(window, &surface);

	/* Main fills; overlays centered with their natural size. */
	check_bounds(main_w, window, 0, 0, 100, 80);
	check_bounds(ov1, window, 30, 20, 40, 40);
	check_bounds(ov2, window, 40, 30, 20, 20);

	/* Draw order: green (last overlay) over blue over red. */
	CHECK(pixel_at(surface, 50, 40) == 0xff00ff00u);
	CHECK(pixel_at(surface, 35, 25) == 0xff0000ffu);
	CHECK(pixel_at(surface, 5, 5) == 0xffff0000u);

	/* Picking hits topmost overlay first. */
	CHECK(gtk_widget_pick(window, 50, 40, GTK_PICK_DEFAULT) == ov2);
	CHECK(gtk_widget_pick(window, 35, 25, GTK_PICK_DEFAULT) == ov1);
	CHECK(gtk_widget_pick(window, 5, 5, GTK_PICK_DEFAULT) == main_w);

	/* Non-fill alignment: start and end placements. */
	gtk_widget_set_halign(ov1, GTK_ALIGN_START);
	gtk_widget_set_valign(ov1, GTK_ALIGN_START);
	gtk_widget_set_margin_start(ov1, 4);
	gtk_widget_set_margin_top(ov1, 6);
	gtk_widget_set_halign(ov2, GTK_ALIGN_END);
	gtk_widget_set_valign(ov2, GTK_ALIGN_END);
	gtk_widget_set_margin_end(ov2, 5);
	gtk_widget_set_margin_bottom(ov2, 7);
	gtk_widget_queue_resize(overlay);
	gdk_display_sync(gtk_widget_get_display(overlay));
	check_bounds(ov1, window, 4, 6, 40, 40);
	check_bounds(ov2, window, 75, 53, 20, 20);

	g_object_ref_sink(ov1);
	g_object_ref_sink(ov2);
	g_object_ref_sink(main_w);
	gtk_overlay_remove_overlay(GTK_OVERLAY(overlay), ov2);
	CHECK(gtk_widget_get_parent(ov2) == NULL);
	gtk_overlay_remove_overlay(GTK_OVERLAY(overlay), ov1);
	CHECK(gtk_widget_get_parent(ov1) == NULL);

	/* Replacing the main child after overlays exist keeps pick order correct. */
	GtkWidget *new_main = test_solid_new(0xffffff00u, 0, 0);
	gtk_overlay_set_child(GTK_OVERLAY(overlay), new_main);
	CHECK(gtk_widget_get_parent(main_w) == NULL);
	gtk_overlay_add_overlay(GTK_OVERLAY(overlay), ov1);
	gtk_widget_set_halign(ov1, GTK_ALIGN_CENTER);
	gtk_widget_set_valign(ov1, GTK_ALIGN_CENTER);
	gtk_widget_set_margin_start(ov1, 0);
	gtk_widget_set_margin_top(ov1, 0);
	gtk_widget_queue_resize(overlay);
	gdk_display_sync(gtk_widget_get_display(overlay));
	CHECK(gtk_widget_pick(window, 50, 40, GTK_PICK_DEFAULT) == ov1);
	gtk_overlay_remove_overlay(GTK_OVERLAY(overlay), ov1);
	gtk_window_destroy(GTK_WINDOW(window));
	g_object_unref(ov1);
	g_object_unref(ov2);
	g_object_unref(main_w);
}

/* ------------------------------------------------------------------ */
/* Revealer                                                            */
/* ------------------------------------------------------------------ */

static int revealer_revealed_notifies;
static void on_revealer_revealed_notify(GObject *obj, GParamSpec *pspec, gpointer data)
{
	(void)obj;
	(void)pspec;
	(void)data;
	revealer_revealed_notifies++;
}

static void test_revealer(void)
{
	GtkWidget *revealer = gtk_revealer_new();
	CHECK(g_strcmp0(gtk_widget_get_css_name(revealer), "revealer") == 0);
	CHECK(!gtk_revealer_get_reveal_child(GTK_REVEALER(revealer)));
	CHECK(!gtk_revealer_get_child_revealed(GTK_REVEALER(revealer)));
	CHECK(gtk_revealer_get_transition_type(GTK_REVEALER(revealer)) ==
	      GTK_REVEALER_TRANSITION_TYPE_SLIDE_DOWN);
	CHECK(gtk_revealer_get_transition_duration(GTK_REVEALER(revealer)) == 250);
	CHECK(gtk_revealer_get_child(GTK_REVEALER(revealer)) == NULL);

	GtkWidget *content = test_solid_new(0xff00ff00u, 48, 24);
	gtk_revealer_set_child(GTK_REVEALER(revealer), content);
	CHECK(gtk_revealer_get_child(GTK_REVEALER(revealer)) == content);

	/* Hidden collapse: width full for SLIDE_DOWN, height 0. */
	int min_w = 0, nat_w = 0, min_h = 0, nat_h = 0;
	gtk_widget_measure(revealer, GTK_ORIENTATION_HORIZONTAL, -1, &min_w, &nat_w, NULL, NULL);
	gtk_widget_measure(revealer, GTK_ORIENTATION_VERTICAL, -1, &min_h, &nat_h, NULL, NULL);
	CHECK(min_w == 48 && nat_w == 48);
	CHECK(min_h == 0 && nat_h == 0);

	gtk_revealer_set_transition_type(GTK_REVEALER(revealer), GTK_REVEALER_TRANSITION_TYPE_NONE);
	CHECK(gtk_revealer_get_transition_type(GTK_REVEALER(revealer)) ==
	      GTK_REVEALER_TRANSITION_TYPE_NONE);
	gtk_revealer_set_transition_duration(GTK_REVEALER(revealer), 0);
	CHECK(gtk_revealer_get_transition_duration(GTK_REVEALER(revealer)) == 0);

	revealer_revealed_notifies = 0;
	g_signal_connect(revealer, "notify::child-revealed",
			 G_CALLBACK(on_revealer_revealed_notify), NULL);
	gtk_revealer_set_reveal_child(GTK_REVEALER(revealer), TRUE);
	CHECK(gtk_revealer_get_reveal_child(GTK_REVEALER(revealer)));
	CHECK(gtk_revealer_get_child_revealed(GTK_REVEALER(revealer)));
	CHECK(revealer_revealed_notifies == 1);
	gtk_widget_measure(revealer, GTK_ORIENTATION_HORIZONTAL, -1, &min_w, &nat_w, NULL, NULL);
	gtk_widget_measure(revealer, GTK_ORIENTATION_VERTICAL, -1, &min_h, &nat_h, NULL, NULL);
	CHECK(min_w == 48 && min_h == 24);

	gtk_revealer_set_reveal_child(GTK_REVEALER(revealer), FALSE);
	CHECK(!gtk_revealer_get_reveal_child(GTK_REVEALER(revealer)));
	CHECK(!gtk_revealer_get_child_revealed(GTK_REVEALER(revealer)));
	CHECK(revealer_revealed_notifies == 2);

	/* Immediate reveal in a presented window: child drawn at full size and
	 * hidden (zero allocation) when concealed. */
	gtk_revealer_set_reveal_child(GTK_REVEALER(revealer), TRUE);
	g_object_ref_sink(revealer);
	GtkWidget *window = gtk_window_new();
	gtk_window_set_default_size(GTK_WINDOW(window), 120, 60);
	gtk_window_set_child(GTK_WINDOW(window), revealer);
	GdkSurface *surface = NULL;
	present_window(window, &surface);
	check_bounds(content, window, 0, 0, 120, 60);
	CHECK(pixel_at(surface, 60, 30) == 0xff00ff00u);
	CHECK(gtk_widget_get_visible(revealer));
	gtk_revealer_set_reveal_child(GTK_REVEALER(revealer), FALSE);
	gdk_display_sync(gtk_widget_get_display(window));
	CHECK(gtk_widget_get_width(content) == 0 && gtk_widget_get_height(content) == 0);
	CHECK(gtk_widget_get_visible(revealer));
	CHECK(pixel_at(surface, 60, 30) == 0xff353535u);
	gtk_window_destroy(GTK_WINDOW(window));

	/* All transition types and property access are safe on an unmapped widget. */
	for (int t = GTK_REVEALER_TRANSITION_TYPE_NONE;
	     t <= GTK_REVEALER_TRANSITION_TYPE_FADE_SLIDE_DOWN; t++) {
		gtk_revealer_set_transition_type(GTK_REVEALER(revealer),
						 (GtkRevealerTransitionType)t);
		CHECK((int)gtk_revealer_get_transition_type(GTK_REVEALER(revealer)) == t);
	}
	g_object_set(revealer, "transition-type", (int)GTK_REVEALER_TRANSITION_TYPE_SLIDE_LEFT,
		     "transition-duration", 0u, "reveal-child", TRUE, NULL);
	CHECK(gtk_revealer_get_reveal_child(GTK_REVEALER(revealer)));
	gtk_revealer_set_reveal_child(GTK_REVEALER(revealer), FALSE);
	gtk_revealer_set_child(GTK_REVEALER(revealer), NULL);
	CHECK(gtk_revealer_get_child(GTK_REVEALER(revealer)) == NULL);
	g_object_unref(revealer);

	/* Fade/slide transitions with animation on a mapped revealer. */
	GtkWidget *anim = gtk_revealer_new();
	GtkWidget *anim_child = test_solid_new(0xff0000ffu, 40, 20);
	gtk_revealer_set_child(GTK_REVEALER(anim), anim_child);
	gtk_revealer_set_transition_type(GTK_REVEALER(anim),
					 GTK_REVEALER_TRANSITION_TYPE_CROSSFADE);
	gtk_revealer_set_transition_duration(GTK_REVEALER(anim), 60);
	GtkWidget *win2 = gtk_window_new();
	gtk_window_set_default_size(GTK_WINDOW(win2), 80, 40);
	gtk_window_set_child(GTK_WINDOW(win2), anim);
	present_window(win2, NULL);
	revealer_revealed_notifies = 0;
	g_signal_connect(anim, "notify::child-revealed",
			 G_CALLBACK(on_revealer_revealed_notify), NULL);
	gtk_revealer_set_reveal_child(GTK_REVEALER(anim), TRUE);
	CHECK(gtk_revealer_get_reveal_child(GTK_REVEALER(anim)));
	CHECK(!gtk_revealer_get_child_revealed(GTK_REVEALER(anim)));
	run_main_loop_ms(180);
	CHECK(gtk_revealer_get_child_revealed(GTK_REVEALER(anim)));
	CHECK(revealer_revealed_notifies >= 1);
	CHECK(gtk_widget_get_width(anim_child) > 0);

	/* Reverse and destroy while animating: timeout must be cancelled cleanly. */
	gtk_revealer_set_reveal_child(GTK_REVEALER(anim), FALSE);
	CHECK(!gtk_revealer_get_reveal_child(GTK_REVEALER(anim)));
	CHECK(gtk_revealer_get_child_revealed(GTK_REVEALER(anim)));
	gtk_window_destroy(GTK_WINDOW(win2));
	run_main_loop_ms(80);
}

/* ------------------------------------------------------------------ */
/* CenterBox                                                           */
/* ------------------------------------------------------------------ */

static void test_center_box(void)
{
	GtkWidget *box = gtk_center_box_new();
	CHECK(g_strcmp0(gtk_widget_get_css_name(box), "centerbox") == 0);
	GtkWidget *start = gtk_label_new("aa");   /* 18 */
	GtkWidget *center = gtk_label_new("cc");  /* 18 */
	GtkWidget *end = gtk_label_new("ee");     /* 18 */
	gtk_center_box_set_start_widget(GTK_CENTER_BOX(box), start);
	gtk_center_box_set_center_widget(GTK_CENTER_BOX(box), center);
	gtk_center_box_set_end_widget(GTK_CENTER_BOX(box), end);
	CHECK(gtk_center_box_get_start_widget(GTK_CENTER_BOX(box)) == start);
	CHECK(gtk_center_box_get_center_widget(GTK_CENTER_BOX(box)) == center);
	CHECK(gtk_center_box_get_end_widget(GTK_CENTER_BOX(box)) == end);
	CHECK(gtk_center_box_get_baseline_position(GTK_CENTER_BOX(box)) ==
	      GTK_BASELINE_POSITION_CENTER);
	CHECK(gtk_center_box_get_shrink_center_last(GTK_CENTER_BOX(box)));

	int min_w = 0, nat_w = 0, min_h = 0, nat_h = 0;
	gtk_widget_measure(box, GTK_ORIENTATION_HORIZONTAL, -1, &min_w, &nat_w, NULL, NULL);
	gtk_widget_measure(box, GTK_ORIENTATION_VERTICAL, -1, &min_h, &nat_h, NULL, NULL);
	CHECK(min_w == 52 && nat_w == 54);
	CHECK(min_h == 18 && nat_h == 18);

	gtk_center_box_set_baseline_position(GTK_CENTER_BOX(box), GTK_BASELINE_POSITION_TOP);
	CHECK(gtk_center_box_get_baseline_position(GTK_CENTER_BOX(box)) ==
	      GTK_BASELINE_POSITION_TOP);
	gtk_center_box_set_shrink_center_last(GTK_CENTER_BOX(box), FALSE);
	CHECK(!gtk_center_box_get_shrink_center_last(GTK_CENTER_BOX(box)));

	GtkWidget *window = gtk_window_new();
	gtk_window_set_default_size(GTK_WINDOW(window), 200, 40);
	gtk_window_set_child(GTK_WINDOW(window), box);
	present_window(window, NULL);
	check_bounds(start, window, 0, 0, 16, 40);
	check_bounds(center, window, 91, 0, 18, 40);
	check_bounds(end, window, 182, 0, 18, 40);

	gtk_label_set_text(GTK_LABEL(center), "cccccc"); /* 48 */
	gtk_widget_queue_resize(box);
	gdk_display_sync(gtk_widget_get_display(box));
	gtk_widget_measure(box, GTK_ORIENTATION_HORIZONTAL, -1, &min_w, &nat_w, NULL, NULL);
	CHECK(min_w == 88 && nat_w == 90);
	check_bounds(start, window, 0, 0, 16, 40);
	check_bounds(center, window, 73, 0, 54, 40);
	check_bounds(end, window, 182, 0, 18, 40);

	/* Remove / replace widgets. */
	g_object_ref_sink(start);
	g_object_ref_sink(center);
	g_object_ref_sink(end);
	gtk_center_box_set_center_widget(GTK_CENTER_BOX(box), NULL);
	CHECK(gtk_center_box_get_center_widget(GTK_CENTER_BOX(box)) == NULL);
	CHECK(gtk_widget_get_parent(center) == NULL);
	g_object_unref(center);
	gtk_center_box_set_start_widget(GTK_CENTER_BOX(box), NULL);
	CHECK(gtk_widget_get_parent(start) == NULL);
	g_object_unref(start);
	gtk_center_box_set_end_widget(GTK_CENTER_BOX(box), NULL);
	CHECK(gtk_widget_get_parent(end) == NULL);
	g_object_unref(end);

	/* Vertical orientation. Take an extra reference to box so it survives
	 * the first window teardown. */
	g_object_ref_sink(box);
	GtkWidget *top = gtk_label_new("tt");
	GtkWidget *mid = gtk_label_new("mm");
	GtkWidget *bot = gtk_label_new("bb");
	gtk_center_box_set_start_widget(GTK_CENTER_BOX(box), top);
	gtk_center_box_set_center_widget(GTK_CENTER_BOX(box), mid);
	gtk_center_box_set_end_widget(GTK_CENTER_BOX(box), bot);
	gtk_center_box_set_orientation(GTK_CENTER_BOX(box), GTK_ORIENTATION_VERTICAL);
	CHECK(gtk_center_box_get_orientation(GTK_CENTER_BOX(box)) == GTK_ORIENTATION_VERTICAL);
	gtk_window_destroy(GTK_WINDOW(window));
	GtkWidget *win2 = gtk_window_new();
	gtk_window_set_default_size(GTK_WINDOW(win2), 60, 100);
	gtk_window_set_child(GTK_WINDOW(win2), box);
	present_window(win2, NULL);
	check_bounds(top, win2, 0, 0, 60, 18);
	check_bounds(mid, win2, 0, 41, 60, 18);
	check_bounds(bot, win2, 0, 82, 60, 18);

	/* Properties. */
	g_object_set(box, "shrink-center-last", TRUE, "baseline-position",
		     (int)GTK_BASELINE_POSITION_BOTTOM, NULL);
	CHECK(gtk_center_box_get_shrink_center_last(GTK_CENTER_BOX(box)));
	CHECK(gtk_center_box_get_baseline_position(GTK_CENTER_BOX(box)) ==
	      GTK_BASELINE_POSITION_BOTTOM);
	gtk_window_destroy(GTK_WINDOW(win2));
	g_object_unref(box);
}

/* ------------------------------------------------------------------ */
/* Frame                                                               */
/* ------------------------------------------------------------------ */

static void test_frame(void)
{
	GtkWidget *frame = gtk_frame_new("Title");
	CHECK(g_strcmp0(gtk_widget_get_css_name(frame), "frame") == 0);
	CHECK(g_strcmp0(gtk_frame_get_label(GTK_FRAME(frame)), "Title") == 0);
	GtkWidget *label_widget = gtk_frame_get_label_widget(GTK_FRAME(frame));
	CHECK(label_widget != NULL && GTK_IS_LABEL(label_widget));
	CHECK(gtk_frame_get_child(GTK_FRAME(frame)) == NULL);

	GtkWidget *child = gtk_label_new("Body");
	gtk_frame_set_child(GTK_FRAME(frame), child);
	CHECK(gtk_frame_get_child(GTK_FRAME(frame)) == child);

	/* Default theme: padding 5, label 31x18, gap 8, child 36x18. */
	int min_w = 0, nat_w = 0, min_h = 0, nat_h = 0;
	gtk_widget_measure(frame, GTK_ORIENTATION_HORIZONTAL, -1, &min_w, &nat_w, NULL, NULL);
	gtk_widget_measure(frame, GTK_ORIENTATION_VERTICAL, -1, &min_h, &nat_h, NULL, NULL);
	CHECK(min_w == 46 && nat_w == 46);
	CHECK(min_h == 54 && nat_h == 54);

	CHECK(gtk_frame_get_label_xalign(GTK_FRAME(frame)) == 0.0f);
	CHECK(gtk_frame_get_label_yalign(GTK_FRAME(frame)) == 0.0f);
	gtk_frame_set_label_xalign(GTK_FRAME(frame), 1.0f);
	CHECK(gtk_frame_get_label_xalign(GTK_FRAME(frame)) == 1.0f);
	gtk_frame_set_label_yalign(GTK_FRAME(frame), 0.5f);
	CHECK(gtk_frame_get_label_yalign(GTK_FRAME(frame)) == 0.5f);
	gtk_frame_set_label_align(GTK_FRAME(frame), 0.0f);
	CHECK(gtk_frame_get_label_align(GTK_FRAME(frame)) == 0.0f);

	GtkWidget *window = gtk_window_new();
	gtk_window_set_default_size(GTK_WINDOW(window), 200, 100);
	gtk_window_set_child(GTK_WINDOW(window), frame);
	GdkSurface *surface = NULL;
	present_window(window, &surface);
	check_bounds(label_widget, window, 5, 5, 31, 18);
	check_bounds(child, window, 5, 31, 190, 64);

	/* Frame box painted via CSS: border #1b1b1b, transparent interior. */
	CHECK(pixel_at(surface, 100, 0) == 0xff1b1b1bu);
	CHECK(pixel_at(surface, 100, 10) == 0xff353535u);
	CHECK(pixel_at(surface, 8, 50) == 0xff353535u);

	/* Label alignment moves the label inside the frame width. */
	gtk_frame_set_label_xalign(GTK_FRAME(frame), 1.0f);
	gtk_widget_queue_resize(frame);
	gdk_display_sync(gtk_widget_get_display(frame));
	check_bounds(label_widget, window, 164, 5, 31, 18);

	/* Explicit label widget and clearing. */
	GtkWidget *custom_label = gtk_label_new("Custom");
	gtk_frame_set_label_widget(GTK_FRAME(frame), custom_label);
	CHECK(gtk_frame_get_label_widget(GTK_FRAME(frame)) == custom_label);
	CHECK(g_strcmp0(gtk_frame_get_label(GTK_FRAME(frame)), "Custom") == 0);
	gtk_frame_set_label(GTK_FRAME(frame), "Replaced");
	CHECK(g_strcmp0(gtk_frame_get_label(GTK_FRAME(frame)), "Replaced") == 0);
	gtk_frame_set_label(GTK_FRAME(frame), NULL);
	CHECK(gtk_frame_get_label_widget(GTK_FRAME(frame)) == NULL);
	CHECK(gtk_frame_get_label(GTK_FRAME(frame)) == NULL);
	gtk_widget_measure(frame, GTK_ORIENTATION_VERTICAL, -1, &min_h, &nat_h, NULL, NULL);
	CHECK(min_h == 28 && nat_h == 28); /* padding 5*2 + child 18 */

	/* Property access. */
	g_object_set(frame, "label", "PropLabel", "label-xalign", 0.5f, "label-yalign", 1.0f,
		     NULL);
	CHECK(g_strcmp0(gtk_frame_get_label(GTK_FRAME(frame)), "PropLabel") == 0);
	CHECK(gtk_frame_get_label_xalign(GTK_FRAME(frame)) == 0.5f);
	CHECK(gtk_frame_get_label_yalign(GTK_FRAME(frame)) == 1.0f);
	gtk_window_destroy(GTK_WINDOW(window));
}

/* ------------------------------------------------------------------ */
/* Viewport + ScrolledWindow coordination                              */
/* ------------------------------------------------------------------ */

static void test_viewport(void)
{
	GtkWidget *view = gtk_viewport_new(NULL, NULL);
	CHECK(g_strcmp0(gtk_widget_get_css_name(view), "viewport") == 0);
	CHECK(gtk_viewport_get_hadjustment(GTK_VIEWPORT(view)) != NULL);
	CHECK(gtk_viewport_get_vadjustment(GTK_VIEWPORT(view)) != NULL);
	CHECK(gtk_viewport_get_scroll_to_focus(GTK_VIEWPORT(view)));
	gtk_viewport_set_scroll_to_focus(GTK_VIEWPORT(view), FALSE);
	CHECK(!gtk_viewport_get_scroll_to_focus(GTK_VIEWPORT(view)));
	gtk_viewport_set_scroll_to_focus(GTK_VIEWPORT(view), TRUE);

	/* Custom adjustments supplied to the constructor are used. */
	GtkAdjustment *adj_h = gtk_adjustment_new(12, 0, 100, 5, 20, 40);
	GtkAdjustment *adj_v = gtk_adjustment_new(0, 0, 100, 5, 20, 40);
	GtkWidget *view2 = gtk_viewport_new(adj_h, adj_v);
	CHECK(gtk_viewport_get_hadjustment(GTK_VIEWPORT(view2)) == adj_h);
	CHECK(gtk_viewport_get_vadjustment(GTK_VIEWPORT(view2)) == adj_v);
	destroy_floating(view2);
	g_object_unref(adj_h);
	g_object_unref(adj_v);

	/* Clipping: two 50x40 color blocks in a 100x40 box inside a 40x40
	 * viewport centered in a 100x100 window over a blue background. */
	GtkWidget *content_box = gtk_grid_new();
	GtkWidget *green = test_solid_new(0xff00ff00u, 50, 40);
	GtkWidget *red = test_solid_new(0xffff0000u, 50, 40);
	gtk_grid_attach(GTK_GRID(content_box), green, 0, 0, 1, 1);
	gtk_grid_attach(GTK_GRID(content_box), red, 1, 0, 1, 1);
	gtk_viewport_set_child(GTK_VIEWPORT(view), content_box);
	CHECK(gtk_viewport_get_child(GTK_VIEWPORT(view)) == content_box);

	GtkWidget *overlay = gtk_overlay_new();
	GtkWidget *bg = test_solid_new(0xff0000ffu, 0, 0);
	gtk_overlay_set_child(GTK_OVERLAY(overlay), bg);
	gtk_overlay_add_overlay(GTK_OVERLAY(overlay), view);
	/* The overlay fills the viewport cell with 30px margins, constraining
	 * it to a 40x40 area inside the 100x100 window. */
	gtk_widget_set_margin_start(view, 30);
	gtk_widget_set_margin_end(view, 30);
	gtk_widget_set_margin_top(view, 30);
	gtk_widget_set_margin_bottom(view, 30);
	GtkWidget *window = gtk_window_new();
	gtk_window_set_default_size(GTK_WINDOW(window), 100, 100);
	gtk_window_set_child(GTK_WINDOW(window), overlay);
	GdkSurface *surface = NULL;
	present_window(window, &surface);

	CHECK(gtk_widget_get_width(view) == 40 && gtk_widget_get_height(view) == 40);
	CHECK(gtk_viewport_get_hadjustment(GTK_VIEWPORT(view)) != NULL);
	GtkAdjustment *vh = gtk_viewport_get_hadjustment(GTK_VIEWPORT(view));
	GtkAdjustment *vv = gtk_viewport_get_vadjustment(GTK_VIEWPORT(view));
	CHECK(gtk_adjustment_get_upper(vh) == 100.0);
	CHECK(gtk_adjustment_get_page_size(vh) == 40.0);
	CHECK(gtk_adjustment_get_upper(vv) == 40.0);

	/* Content clipped to viewport bounds: outside remains background blue. */
	CHECK(pixel_at(surface, 35, 35) == 0xff00ff00u);
	CHECK(pixel_at(surface, 65, 50) == 0xff00ff00u);
	CHECK(pixel_at(surface, 80, 50) == 0xff0000ffu);
	CHECK(pixel_at(surface, 10, 10) == 0xff0000ffu);
	CHECK(pixel_at(surface, 85, 85) == 0xff0000ffu);

	/* Scrolling translates the child allocation and updates pixels. */
	gtk_adjustment_set_value(vh, 30);
	gdk_display_sync(gtk_widget_get_display(window));
	graphene_rect_t bounds;
	CHECK(gtk_widget_compute_bounds(content_box, view, &bounds));
	CHECK((int)roundf(bounds.origin.x) == -30);
	CHECK(pixel_at(surface, 35, 40) == 0xff00ff00u); /* local x=5 -> green */
	CHECK(pixel_at(surface, 55, 40) == 0xffff0000u); /* local x=25 -> red */
	CHECK(pixel_at(surface, 85, 40) == 0xff0000ffu); /* outside viewport */
	gtk_adjustment_set_value(vh, 0);

	/* Scroll-to-focus property and hidden child. */
	gtk_widget_set_visible(content_box, FALSE);
	gtk_widget_queue_resize(view);
	gdk_display_sync(gtk_widget_get_display(window));
	CHECK(gtk_adjustment_get_upper(vh) == 40.0);
	CHECK(pixel_at(surface, 35, 35) == 0xff0000ffu);
	gtk_widget_set_visible(content_box, TRUE);
	gtk_window_destroy(GTK_WINDOW(window));

	/* Standalone viewport with custom adjustments. */
	GtkAdjustment *my_h = gtk_adjustment_new(0, 0, 100, 5, 20, 30);
	GtkAdjustment *my_v = gtk_adjustment_new(0, 0, 100, 5, 20, 30);
	GtkWidget *vp3 = gtk_viewport_new(my_h, my_v);
	CHECK(gtk_viewport_get_hadjustment(GTK_VIEWPORT(vp3)) == my_h);
	gtk_widget_set_size_request(vp3, 40, 30);
	GtkWidget *block = test_solid_new(0xff00ffffu, 80, 60);
	gtk_viewport_set_child(GTK_VIEWPORT(vp3), block);
	GtkWidget *win3 = gtk_window_new();
	gtk_window_set_default_size(GTK_WINDOW(win3), 40, 30);
	gtk_window_set_child(GTK_WINDOW(win3), vp3);
	present_window(win3, NULL);
	CHECK(gtk_adjustment_get_upper(my_h) == 80.0);
	CHECK(gtk_adjustment_get_page_size(my_h) == 40.0);
	gtk_adjustment_set_value(my_h, 25);
	gdk_display_sync(gtk_widget_get_display(win3));
	CHECK(gtk_widget_compute_bounds(block, vp3, &bounds));
	CHECK((int)roundf(bounds.origin.x) == -25);
	gtk_adjustment_set_value(my_h, 1000); /* clamped to upper-page=40 */
	CHECK(gtk_adjustment_get_value(my_h) == 40.0);
	gtk_window_destroy(GTK_WINDOW(win3));
	g_object_unref(my_h);
	g_object_unref(my_v);

	/* GtkScrolledWindow wrapping a GtkViewport: the viewport owns scrolling
	 * and the scrolled window mirrors its adjustments without double scroll. */
	GtkWidget *sw = gtk_scrolled_window_new();
	GtkWidget *vp4 = gtk_viewport_new(NULL, NULL);
	GtkWidget *box4 = gtk_grid_new();
	GtkWidget *g4 = test_solid_new(0xff00ff00u, 50, 40);
	GtkWidget *r4 = test_solid_new(0xffff0000u, 50, 40);
	gtk_grid_attach(GTK_GRID(box4), g4, 0, 0, 1, 1);
	gtk_grid_attach(GTK_GRID(box4), r4, 1, 0, 1, 1);
	gtk_viewport_set_child(GTK_VIEWPORT(vp4), box4);
	gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(sw), vp4);
	gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(sw), GTK_POLICY_AUTOMATIC,
				       GTK_POLICY_AUTOMATIC);
	GtkWidget *win4 = gtk_window_new();
	gtk_window_set_default_size(GTK_WINDOW(win4), 40, 40);
	gtk_window_set_child(GTK_WINDOW(win4), sw);
	GdkSurface *surf4 = NULL;
	present_window(win4, &surf4);
	GtkAdjustment *sw_h = gtk_scrolled_window_get_hadjustment(GTK_SCROLLED_WINDOW(sw));
	CHECK(gtk_adjustment_get_upper(sw_h) == 100.0);
	CHECK(gtk_adjustment_get_page_size(sw_h) == 40.0);
	gtk_adjustment_set_value(sw_h, 30);
	gdk_display_sync(gtk_widget_get_display(win4));
	CHECK(gtk_adjustment_get_value(gtk_viewport_get_hadjustment(GTK_VIEWPORT(vp4))) == 30.0);
	CHECK(gtk_widget_compute_bounds(box4, vp4, &bounds));
	CHECK((int)roundf(bounds.origin.x) == -30);
	CHECK(pixel_at(surf4, 5, 10) == 0xff00ff00u);
	CHECK(pixel_at(surf4, 25, 10) == 0xffff0000u);

	/* Changing the viewport adjustment directly is mirrored back. */
	gtk_adjustment_set_value(gtk_viewport_get_hadjustment(GTK_VIEWPORT(vp4)), 15);
	gdk_display_sync(gtk_widget_get_display(win4));
	CHECK(gtk_adjustment_get_value(sw_h) == 15.0);
	gtk_window_destroy(GTK_WINDOW(win4));

	/* Shared adjustment object between ScrolledWindow and Viewport must not
	 * scroll twice. */
	GtkWidget *sw2 = gtk_scrolled_window_new();
	GtkAdjustment *shared = gtk_adjustment_new(0, 0, 0, 24, 48, 0);
	gtk_scrolled_window_set_hadjustment(GTK_SCROLLED_WINDOW(sw2), shared);
	GtkWidget *vp5 = gtk_viewport_new(shared, NULL);
	GtkWidget *box5 = gtk_grid_new();
	gtk_grid_attach(GTK_GRID(box5), test_solid_new(0xff00ff00u, 50, 40), 0, 0, 1, 1);
	gtk_grid_attach(GTK_GRID(box5), test_solid_new(0xffff0000u, 50, 40), 1, 0, 1, 1);
	gtk_viewport_set_child(GTK_VIEWPORT(vp5), box5);
	gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(sw2), vp5);
	GtkWidget *win5 = gtk_window_new();
	gtk_window_set_default_size(GTK_WINDOW(win5), 40, 40);
	gtk_window_set_child(GTK_WINDOW(win5), sw2);
	present_window(win5, NULL);
	gtk_adjustment_set_value(shared, 30);
	gdk_display_sync(gtk_widget_get_display(win5));
	CHECK(gtk_widget_compute_bounds(box5, vp5, &bounds));
	CHECK((int)roundf(bounds.origin.x) == -30);
	gtk_window_destroy(GTK_WINDOW(win5));
	g_object_unref(shared);
}

/* ------------------------------------------------------------------ */
/* SizeGroup                                                           */
/* ------------------------------------------------------------------ */

static void test_size_group(void)
{
	GtkSizeGroup *group = gtk_size_group_new(GTK_SIZE_GROUP_HORIZONTAL);
	CHECK(!g_object_is_floating(group));
	CHECK(gtk_size_group_get_mode(group) == GTK_SIZE_GROUP_HORIZONTAL);

	GtkWidget *l1 = gtk_label_new("a");         /* 9x20 */
	GtkWidget *l2 = gtk_label_new("abcdefgh");  /* 69x20 */
	gtk_size_group_add_widget(group, l1);
	gtk_size_group_add_widget(group, l2);
	GSList *widgets = gtk_size_group_get_widgets(group);
	CHECK(widgets != NULL && g_slist_length(widgets) == 2);

	int min1 = 0, nat1 = 0, min2 = 0, nat2 = 0;
	gtk_widget_measure(l1, GTK_ORIENTATION_HORIZONTAL, -1, &min1, &nat1, NULL, NULL);
	gtk_widget_measure(l2, GTK_ORIENTATION_HORIZONTAL, -1, &min2, &nat2, NULL, NULL);
	CHECK(min1 == 67 && nat1 == 67);
	CHECK(min2 == 67 && nat2 == 67);
	/* Vertical sizes are not synchronized in HORIZONTAL mode. */
	gtk_widget_set_size_request(l2, -1, 40);
	gtk_widget_measure(l1, GTK_ORIENTATION_VERTICAL, -1, &min1, &nat1, NULL, NULL);
	CHECK(nat1 == 18);
	gtk_widget_set_size_request(l2, -1, -1);

	gtk_size_group_set_mode(group, GTK_SIZE_GROUP_BOTH);
	CHECK(gtk_size_group_get_mode(group) == GTK_SIZE_GROUP_BOTH);
	gtk_widget_set_size_request(l2, -1, 40);
	gtk_widget_measure(l1, GTK_ORIENTATION_VERTICAL, -1, &min1, &nat1, NULL, NULL);
	CHECK(nat1 >= 40);
	gtk_widget_set_size_request(l2, -1, -1);

	gtk_size_group_set_mode(group, GTK_SIZE_GROUP_NONE);
	gtk_widget_measure(l1, GTK_ORIENTATION_HORIZONTAL, -1, &min1, &nat1, NULL, NULL);
	CHECK(min1 == 8 && nat1 == 8);
	gtk_size_group_set_mode(group, GTK_SIZE_GROUP_HORIZONTAL);

	/* Real allocation in a box: both buttons get the same width. */
	GtkWidget *b1 = gtk_button_new_with_label("A");
	GtkWidget *b2 = gtk_button_new_with_label("Long label");
	GtkWidget *box = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 4);
	gtk_box_append(GTK_BOX(box), b1);
	gtk_box_append(GTK_BOX(box), b2);
	int b1_min = 0, b1_nat = 0, b2_min = 0, b2_nat = 0;
	gtk_widget_measure(b1, GTK_ORIENTATION_HORIZONTAL, -1, &b1_min, &b1_nat, NULL, NULL);
	gtk_widget_measure(b2, GTK_ORIENTATION_HORIZONTAL, -1, &b2_min, &b2_nat, NULL, NULL);
	CHECK(b1_nat < b2_nat);
	gtk_size_group_add_widget(group, b1);
	gtk_size_group_add_widget(group, b2);
	gtk_widget_measure(b1, GTK_ORIENTATION_HORIZONTAL, -1, &b1_min, &b1_nat, NULL, NULL);
	gtk_widget_measure(b2, GTK_ORIENTATION_HORIZONTAL, -1, &b2_min, &b2_nat, NULL, NULL);
	CHECK(b1_nat == b2_nat);
	GtkWidget *window = gtk_window_new();
	gtk_window_set_default_size(GTK_WINDOW(window), 400, 60);
	gtk_window_set_child(GTK_WINDOW(window), box);
	present_window(window, NULL);
	CHECK(gtk_widget_get_width(b1) == gtk_widget_get_width(b2));
	CHECK(gtk_widget_get_width(b1) >= b1_nat);

	/* Removing a widget restores independent measurements. */
	gtk_size_group_remove_widget(group, b2);
	gtk_widget_measure(b1, GTK_ORIENTATION_HORIZONTAL, -1, &b1_min, &b1_nat, NULL, NULL);
	CHECK(b1_nat < b2_nat);
	gtk_window_destroy(GTK_WINDOW(window));
	gtk_size_group_remove_widget(group, l1);
	gtk_size_group_remove_widget(group, l2);
	destroy_floating(l1);
	destroy_floating(l2);
	widgets = gtk_size_group_get_widgets(group);
	CHECK(widgets == NULL);

	/* Widget finalization automatically detaches from its groups. */
	GtkWidget *temp = gtk_label_new("temporary");
	gtk_size_group_add_widget(group, temp);
	g_object_ref_sink(temp);
	g_object_unref(temp); /* finalize while in group */
	widgets = gtk_size_group_get_widgets(group);
	CHECK(widgets == NULL);

	/* Group destruction while widgets remain alive leaves no dangling refs. */
	GtkSizeGroup *group2 = gtk_size_group_new(GTK_SIZE_GROUP_BOTH);
	GtkWidget *t1 = gtk_label_new("x");
	GtkWidget *t2 = gtk_label_new("yyyy");
	gtk_size_group_add_widget(group2, t1);
	gtk_size_group_add_widget(group2, t2);
	g_object_unref(group2);
	gtk_widget_measure(t1, GTK_ORIENTATION_HORIZONTAL, -1, &min1, &nat1, NULL, NULL);
	CHECK(min1 == 8 && nat1 == 8);
	g_object_set(group, "mode", (int)GTK_SIZE_GROUP_NONE, NULL);
	CHECK(gtk_size_group_get_mode(group) == GTK_SIZE_GROUP_NONE);
	g_object_unref(group);
	destroy_floating(t1);
	destroy_floating(t2);
}
static const guint8 png_rgba_filters[] = {
	0x89, 0x50, 0x4e, 0x47, 0x0d, 0x0a, 0x1a, 0x0a, 0x00, 0x00, 0x00, 0x0d,
	0x49, 0x48, 0x44, 0x52, 0x00, 0x00, 0x00, 0x04, 0x00, 0x00, 0x00, 0x05,
	0x08, 0x06, 0x00, 0x00, 0x00, 0x62, 0xad, 0x4d, 0xdb, 0x00, 0x00, 0x00,
	0x56, 0x49, 0x44, 0x41, 0x54, 0x78, 0xda, 0x63, 0xf8, 0xcf, 0xc0, 0xf0,
	0x1f, 0x0c, 0x19, 0xfe, 0x83, 0x01, 0x23, 0x90, 0xd5, 0x00, 0x24, 0x0e,
	0x30, 0x30, 0xfe, 0x7f, 0x70, 0x22, 0xc5, 0x78, 0x05, 0x13, 0xb7, 0x88,
	0x5c, 0xbd, 0x86, 0xb1, 0xcd, 0x7e, 0xb7, 0x80, 0xe8, 0xfb, 0x73, 0xb8,
	0xdc, 0xcc, 0x99, 0x19, 0x7e, 0x7f, 0x6b, 0x7b, 0x72, 0xff, 0x56, 0xc5,
	0x83, 0xdb, 0xd7, 0x5a, 0xfa, 0x3a, 0x5b, 0x1c, 0x59, 0x7e, 0x55, 0x5b,
	0xff, 0x72, 0x6c, 0x63, 0x65, 0xb8, 0xb8, 0x68, 0x73, 0xbd, 0x4b, 0x68,
	0x5a, 0x3d, 0x00, 0xb6, 0x32, 0x28, 0x42, 0xc4, 0x4e, 0xdb, 0x7b, 0x00,
	0x00, 0x00, 0x00, 0x49, 0x45, 0x4e, 0x44, 0xae, 0x42, 0x60, 0x82,
};

static const guint32 png_rgba_filters_expected[20] = {
	0xffff0000u, 0xff00ff00u, 0xff0000ffu, 0xffffffffu, 0x80800000u, 0x40004000u, 0x20000020u, 0xc89d4e27u, 0xff0a141eu, 0xff28323cu, 0xff46505au, 0xff646e78u, 0x05000000u, 0xfaf5f5f5u, 0x80404040u, 0x00000000u, 0xffff8040u, 0xff4080ffu, 0xff112233u, 0xff445566u
};

static const guint8 png_rgb_dynamic[] = {
	0x89, 0x50, 0x4e, 0x47, 0x0d, 0x0a, 0x1a, 0x0a, 0x00, 0x00, 0x00, 0x0d,
	0x49, 0x48, 0x44, 0x52, 0x00, 0x00, 0x00, 0x04, 0x00, 0x00, 0x00, 0x04,
	0x08, 0x02, 0x00, 0x00, 0x00, 0x26, 0x93, 0x09, 0x29, 0x00, 0x00, 0x00,
	0x32, 0x49, 0x44, 0x41, 0x54, 0x78, 0x01, 0x05, 0xc1, 0x41, 0x01, 0x00,
	0x30, 0x0c, 0x02, 0xb1, 0x53, 0x32, 0x11, 0x7d, 0xa3, 0xa4, 0xef, 0x8a,
	0x40, 0x09, 0x4a, 0x10, 0xb8, 0x04, 0x40, 0x3c, 0xa3, 0xb2, 0x30, 0x4f,
	0x23, 0xcf, 0x76, 0x0c, 0x27, 0xdd, 0xfa, 0xdc, 0x0b, 0x64, 0x15, 0x3b,
	0x69, 0xfa, 0x01, 0x38, 0x4b, 0x0f, 0xf1, 0x65, 0x80, 0x21, 0x85, 0x00,
	0x00, 0x00, 0x00, 0x49, 0x45, 0x4e, 0x44, 0xae, 0x42, 0x60, 0x82,
};

static const guint32 png_rgb_dynamic_expected[16] = {
	0xff000000u, 0xff3c001eu, 0xff78003cu, 0xffb4005au, 0xff00321eu, 0xff3c323cu, 0xff78325au, 0xffb43278u, 0xff00643cu, 0xff3c645au, 0xff786478u, 0xffb46496u, 0xff00965au, 0xff3c9678u, 0xff789696u, 0xffb496b4u
};

static const guint8 png_rgba_dynamic[] = {
	0x89, 0x50, 0x4e, 0x47, 0x0d, 0x0a, 0x1a, 0x0a, 0x00, 0x00, 0x00, 0x0d,
	0x49, 0x48, 0x44, 0x52, 0x00, 0x00, 0x00, 0x10, 0x00, 0x00, 0x00, 0x0c,
	0x08, 0x06, 0x00, 0x00, 0x00, 0x6b, 0xe7, 0x3d, 0x81, 0x00, 0x00, 0x02,
	0xd3, 0x49, 0x44, 0x41, 0x54, 0x78, 0xda, 0x05, 0xc1, 0x07, 0x30, 0x90,
	0x01, 0x00, 0x80, 0xd1, 0xff, 0x52, 0x4a, 0x2a, 0x97, 0x94, 0x52, 0x3a,
	0xa5, 0xa1, 0x68, 0x50, 0x11, 0x29, 0x64, 0x24, 0xa2, 0x44, 0x22, 0x22,
	0x32, 0x22, 0x2b, 0x92, 0x51, 0xb6, 0x50, 0x48, 0x44, 0x46, 0x89, 0x48,
	0x19, 0x11, 0x29, 0x15, 0x4a, 0xa2, 0x12, 0x95, 0x55, 0xe2, 0x8c, 0xa3,
	0xe5, 0xda, 0xe3, 0xda, 0x5d, 0xbe, 0xde, 0x13, 0x04, 0x41, 0x60, 0xf2,
	0x18, 0x71, 0xe6, 0x8e, 0x9f, 0xc6, 0x0a, 0x89, 0x39, 0xe8, 0x49, 0x29,
	0xb1, 0x6d, 0x86, 0x1a, 0x2e, 0xb3, 0xd7, 0x13, 0x20, 0x6f, 0x42, 0x9c,
	0x82, 0x15, 0x99, 0x4b, 0x76, 0x53, 0xac, 0xe2, 0x45, 0x8d, 0x5a, 0x10,
	0x0f, 0x35, 0xa3, 0xe9, 0xd7, 0x49, 0xe2, 0xa3, 0x41, 0x16, 0x18, 0x17,
	0x20, 0x88, 0x4c, 0x19, 0x8b, 0xd4, 0x74, 0x49, 0xe6, 0xcb, 0xca, 0xa2,
	0x3a, 0x57, 0x81, 0x0d, 0x0b, 0x57, 0x60, 0xa5, 0xb4, 0x0e, 0x37, 0xe5,
	0x8d, 0x04, 0xab, 0x5a, 0x10, 0xbf, 0xc6, 0x9e, 0xd3, 0xda, 0xee, 0x94,
	0xea, 0xfb, 0x73, 0xcb, 0x28, 0x9c, 0xd6, 0xcd, 0xf1, 0x0c, 0x5a, 0x9c,
	0xe4, 0x8b, 0xf5, 0x59, 0x46, 0xd9, 0x5d, 0x44, 0x10, 0x5d, 0x30, 0x09,
	0x69, 0xc5, 0x19, 0x28, 0x2c, 0x9f, 0x87, 0xfa, 0xaa, 0x65, 0x18, 0x69,
	0x68, 0x60, 0xa3, 0xa5, 0x8f, 0x87, 0xde, 0x16, 0x42, 0x36, 0xda, 0x70,
	0xcc, 0xd4, 0x85, 0x1c, 0xf3, 0x7d, 0x94, 0x5b, 0x1d, 0xa2, 0x7e, 0x67,
	0x2c, 0x1d, 0x8e, 0x29, 0xbc, 0x70, 0xcd, 0xe6, 0x9b, 0x47, 0x21, 0x63,
	0xf6, 0x55, 0x22, 0x88, 0xa9, 0x4f, 0x45, 0x66, 0x9d, 0x1c, 0x8a, 0xba,
	0x8a, 0x68, 0x1a, 0xaa, 0x62, 0x62, 0xa2, 0x83, 0xdd, 0xd6, 0x4d, 0x78,
	0x6f, 0xdf, 0x4e, 0xb8, 0xad, 0x23, 0xc9, 0x0e, 0x9e, 0xe4, 0xb9, 0x04,
	0x52, 0xb9, 0x37, 0x8a, 0x46, 0x9f, 0x63, 0x3c, 0xf5, 0xcf, 0xe4, 0x75,
	0xf0, 0x39, 0x7e, 0x86, 0x5d, 0x62, 0x5c, 0x74, 0x35, 0xc2, 0x84, 0x4d,
	0xb3, 0x90, 0x35, 0x5b, 0xc8, 0x52, 0x4b, 0x15, 0xb4, 0x6c, 0xd6, 0xb2,
	0x65, 0x97, 0x21, 0x0e, 0xce, 0xe6, 0xf8, 0xba, 0xdb, 0x11, 0xe5, 0xed,
	0x46, 0xea, 0xfe, 0xfd, 0x14, 0x04, 0x85, 0x51, 0x15, 0x7a, 0x94, 0xfb,
	0x51, 0x69, 0x74, 0xc7, 0xe5, 0xf2, 0x26, 0xb1, 0x84, 0x3f, 0x29, 0x55,
	0x88, 0xa7, 0xd7, 0x23, 0x48, 0xd8, 0xcb, 0x23, 0xe7, 0xb4, 0x14, 0x65,
	0x37, 0x75, 0xd6, 0x7b, 0xe9, 0x61, 0xee, 0xb7, 0x19, 0xa7, 0xc0, 0x1d,
	0xf8, 0x87, 0x38, 0x13, 0x13, 0xe9, 0x43, 0x7a, 0xec, 0x41, 0x0a, 0x13,
	0x62, 0xb8, 0x91, 0x9c, 0x4c, 0xf3, 0xc9, 0xd3, 0xf4, 0x9e, 0xba, 0xc0,
	0xfb, 0xdc, 0xcb, 0xfc, 0x2b, 0xb8, 0xc9, 0xa4, 0xe2, 0x26, 0x04, 0x49,
	0xdf, 0xc5, 0xc8, 0x07, 0xac, 0x62, 0xe5, 0x21, 0x6d, 0xf4, 0x23, 0x8c,
	0xb1, 0x8c, 0xb1, 0xc4, 0x35, 0xde, 0x81, 0xc0, 0xe3, 0x1e, 0x1c, 0x49,
	0x0b, 0x20, 0x2b, 0x2b, 0x92, 0x92, 0x9c, 0x44, 0x6a, 0xcf, 0x65, 0xf0,
	0xa8, 0x28, 0x9f, 0x81, 0xb2, 0x32, 0x3e, 0x55, 0xde, 0x40, 0xb8, 0xde,
	0xc8, 0xe4, 0x9b, 0xad, 0x08, 0x53, 0x0f, 0x2b, 0xb3, 0xe0, 0xa8, 0x26,
	0x6a, 0x49, 0x1b, 0x30, 0x4c, 0xdd, 0x8a, 0x75, 0xe6, 0x4e, 0xdc, 0xcf,
	0xec, 0xe1, 0x60, 0xbe, 0x1f, 0x09, 0x85, 0xa1, 0x64, 0x97, 0x1e, 0xa1,
	0xec, 0x72, 0x2a, 0x75, 0xd7, 0x72, 0x68, 0xab, 0x2d, 0x66, 0xa8, 0xfe,
	0x2a, 0x5f, 0xef, 0xdd, 0x46, 0xa4, 0xa5, 0x05, 0xa9, 0xb6, 0x2e, 0x84,
	0xe9, 0x19, 0xab, 0x59, 0x94, 0xad, 0x8b, 0x46, 0x9e, 0x29, 0xc6, 0x17,
	0xac, 0xb1, 0xbd, 0xe8, 0x84, 0x67, 0x85, 0x37, 0xa1, 0x55, 0xc1, 0x24,
	0xd5, 0x1c, 0x26, 0xf7, 0xf6, 0x71, 0x2a, 0xee, 0x9e, 0xe2, 0x4e, 0xf3,
	0x79, 0x3a, 0x5b, 0x2b, 0x78, 0xf9, 0xa4, 0x96, 0xef, 0x3d, 0xf7, 0x11,
	0x1d, 0xe8, 0x40, 0xfa, 0x45, 0x3f, 0xc2, 0xcc, 0x12, 0x2d, 0x94, 0xca,
	0x8d, 0x58, 0x7b, 0x75, 0x1b, 0xa6, 0xd5, 0xbb, 0xb0, 0xaf, 0xdb, 0x8b,
	0x4f, 0xe3, 0x01, 0x22, 0x1e, 0x44, 0x90, 0xf2, 0x38, 0x81, 0xfc, 0xce,
	0x74, 0xae, 0x74, 0xe7, 0x71, 0xb7, 0xbf, 0x94, 0xae, 0xe7, 0xd7, 0x19,
	0x1e, 0x6e, 0xe0, 0xd7, 0xfb, 0xc7, 0x88, 0x7d, 0xe9, 0x41, 0xe6, 0xc7,
	0x4b, 0x84, 0xd9, 0xb7, 0x0c, 0x58, 0xd6, 0x60, 0x86, 0x76, 0x93, 0x2d,
	0x66, 0x8f, 0x5c, 0x71, 0xec, 0xf0, 0xc5, 0xef, 0x59, 0x08, 0xd1, 0x7d,
	0x71, 0xa4, 0x0d, 0x9d, 0xe0, 0xfc, 0xeb, 0x33, 0x5c, 0x7b, 0x57, 0x44,
	0xd3, 0xe7, 0x2b, 0xf4, 0x7c, 0xaf, 0xe3, 0xed, 0x9f, 0x66, 0xfe, 0xf2,
	0x94, 0x09, 0xa3, 0x07, 0x91, 0x15, 0x7b, 0x87, 0x30, 0xa7, 0xdd, 0x04,
	0x95, 0x2e, 0x2b, 0x74, 0x7b, 0x77, 0x63, 0x31, 0xe8, 0x85, 0xf3, 0xab,
	0x20, 0x0e, 0xbc, 0x8d, 0x26, 0xf6, 0x53, 0x12, 0x19, 0xdf, 0xb2, 0x28,
	0xfa, 0x5d, 0x40, 0xf5, 0x48, 0x39, 0x2d, 0x22, 0x35, 0xf4, 0x8d, 0xbb,
	0xc7, 0x87, 0x89, 0xed, 0x8c, 0x48, 0xf6, 0x21, 0x21, 0x3d, 0x8c, 0xdc,
	0xac, 0xaf, 0xfc, 0x07, 0x14, 0xf5, 0xd7, 0x90, 0x74, 0x80, 0x7e, 0x6a,
	0x00, 0x00, 0x00, 0x00, 0x49, 0x45, 0x4e, 0x44, 0xae, 0x42, 0x60, 0x82,
};

static const guint32 png_rgba_dynamic_expected[192] = {
	0xff000000u, 0xff11050bu, 0xff220a16u, 0xff330f21u, 0xff44142cu, 0xff551937u, 0xff661e42u, 0xff77234du, 0xff882858u, 0xff992d63u, 0xffaa326eu, 0xffbb3779u, 0xffcc3c84u, 0xffdd418fu, 0xffee469au, 0xffff4ba5u, 0xff031307u, 0xff141812u, 0xff251d1du, 0xff362228u, 0xff472733u, 0xff582c3eu, 0xff693149u, 0xff7a3654u, 0xff8b3b5fu, 0xff9c406au, 0xffad4575u, 0xffbe4a80u, 0xffcf4f8bu, 0xffe05496u, 0xfff159a1u, 0xff025eacu, 0xff06260eu, 0xff172b19u, 0xff283024u, 0xff39352fu, 0xff4a3a3au, 0xff5b3f45u, 0xff6c4450u, 0xff7d495bu, 0xff8e4e66u, 0xff9f5371u, 0xffb0587cu, 0xffc15d87u, 0xffd26292u, 0xffe3679du, 0xfff46ca8u, 0xff0571b3u, 0xff093915u, 0xff1a3e20u, 0xff2b432bu, 0xff3c4836u, 0xff4d4d41u, 0xff5e524cu, 0xff6f5757u, 0xff805c62u, 0xff91616du, 0xffa26678u, 0xffb36b83u, 0xffc4708eu, 0xffd57599u, 0xffe67aa4u, 0xfff77fafu, 0xff0884bau, 0xff0c4c1cu, 0xff1d5127u, 0xff2e5632u, 0xff3f5b3du, 0xff506048u, 0xff616553u, 0xff726a5eu, 0xff836f69u, 0xff947474u, 0xffa5797fu, 0xffb67e8au, 0xffc78395u, 0xffd888a0u, 0xffe98dabu, 0xfffa92b6u, 0xff0b97c1u, 0xff0f5f23u, 0xff20642eu, 0xff316939u, 0xff426e44u, 0xff53734fu, 0xff64785au, 0xff757d65u, 0xff868270u, 0xff97877bu, 0xffa88c86u, 0xffb99191u, 0xffca969cu, 0xffdb9ba7u, 0xffeca0b2u, 0xfffda5bdu, 0xff0eaac8u, 0xff12722au, 0xff237735u, 0xff347c40u, 0xff45814bu, 0xff568656u, 0xff678b61u, 0xff78906cu, 0xff899577u, 0xff9a9a82u, 0xffab9f8du, 0xffbca498u, 0xffcda9a3u, 0xffdeaeaeu, 0xffefb3b9u, 0xff00b8c4u, 0xff11bdcfu, 0xff158531u, 0xff268a3cu, 0xff378f47u, 0xff489452u, 0xff59995du, 0xff6a9e68u, 0xff7ba373u, 0xff8ca87eu, 0xff9dad89u, 0xffaeb294u, 0xffbfb79fu, 0xffd0bcaau, 0xffe1c1b5u, 0xfff2c6c0u, 0xff03cbcbu, 0xff14d0d6u, 0xff189838u, 0xff299d43u, 0xff3aa24eu, 0xff4ba759u, 0xff5cac64u, 0xff6db16fu, 0xff7eb67au, 0xff8fbb85u, 0xffa0c090u, 0xffb1c59bu, 0xffc2caa6u, 0xffd3cfb1u, 0xffe4d4bcu, 0xfff5d9c7u, 0xff06ded2u, 0xff17e3ddu, 0xff1bab3fu, 0xff2cb04au, 0xff3db555u, 0xff4eba60u, 0xff5fbf6bu, 0xff70c476u, 0xff81c981u, 0xff92ce8cu, 0xffa3d397u, 0xffb4d8a2u, 0xffc5ddadu, 0xffd6e2b8u, 0xffe7e7c3u, 0xfff8ecceu, 0xff09f1d9u, 0xff1af6e4u, 0xff1ebe46u, 0xff2fc351u, 0xff40c85cu, 0xff51cd67u, 0xff62d272u, 0xff73d77du, 0xff84dc88u, 0xff95e193u, 0xffa6e69eu, 0xffb7eba9u, 0xffc8f0b4u, 0xffd9f5bfu, 0xffeafacau, 0xfffbffd5u, 0xff0c04e0u, 0xff1d09ebu, 0xff21d14du, 0xff32d658u, 0xff43db63u, 0xff54e06eu, 0xff65e579u, 0xff76ea84u, 0xff87ef8fu, 0xff98f49au, 0xffa9f9a5u, 0xffbafeb0u, 0xffcb03bbu, 0xffdc08c6u, 0xffed0dd1u, 0xfffe12dcu, 0xff0f17e7u, 0xff201cf2u
};

static const guint8 png_palette4[] = {
	0x89, 0x50, 0x4e, 0x47, 0x0d, 0x0a, 0x1a, 0x0a, 0x00, 0x00, 0x00, 0x0d,
	0x49, 0x48, 0x44, 0x52, 0x00, 0x00, 0x00, 0x05, 0x00, 0x00, 0x00, 0x02,
	0x04, 0x03, 0x00, 0x00, 0x00, 0x62, 0x44, 0x0b, 0x6e, 0x00, 0x00, 0x00,
	0x0c, 0x50, 0x4c, 0x54, 0x45, 0xff, 0x00, 0x00, 0x00, 0xff, 0x00, 0x00,
	0x00, 0xff, 0xff, 0xff, 0xff, 0xfb, 0x00, 0x60, 0xf6, 0x00, 0x00, 0x00,
	0x04, 0x74, 0x52, 0x4e, 0x53, 0xff, 0x80, 0x00, 0xff, 0xa1, 0xa1, 0x94,
	0x66, 0x00, 0x00, 0x00, 0x10, 0x49, 0x44, 0x41, 0x54, 0x78, 0x9c, 0x63,
	0x60, 0x54, 0x66, 0x60, 0x34, 0xba, 0xc7, 0x00, 0x00, 0x03, 0x37, 0x01,
	0x36, 0x99, 0x81, 0x8b, 0x67, 0x00, 0x00, 0x00, 0x00, 0x49, 0x45, 0x4e,
	0x44, 0xae, 0x42, 0x60, 0x82,
};

static const guint32 png_palette4_expected[10] = {
	0xffff0000u, 0x80008000u, 0x00000000u, 0xffffffffu, 0xffff0000u, 0xffffffffu, 0x00000000u, 0x80008000u, 0xffff0000u, 0x80008000u
};

static const guint8 png_gray1[] = {
	0x89, 0x50, 0x4e, 0x47, 0x0d, 0x0a, 0x1a, 0x0a, 0x00, 0x00, 0x00, 0x0d,
	0x49, 0x48, 0x44, 0x52, 0x00, 0x00, 0x00, 0x08, 0x00, 0x00, 0x00, 0x02,
	0x01, 0x00, 0x00, 0x00, 0x00, 0x4d, 0xef, 0xa0, 0x40, 0x00, 0x00, 0x00,
	0x02, 0x74, 0x52, 0x4e, 0x53, 0x00, 0x00, 0x76, 0x93, 0xcd, 0x38, 0x00,
	0x00, 0x00, 0x0c, 0x49, 0x44, 0x41, 0x54, 0x78, 0x9c, 0x63, 0x88, 0x61,
	0xca, 0x03, 0x00, 0x01, 0x8a, 0x00, 0xcd, 0x1f, 0xd9, 0x3a, 0xc2, 0x00,
	0x00, 0x00, 0x00, 0x49, 0x45, 0x4e, 0x44, 0xae, 0x42, 0x60, 0x82,
};

static const guint32 png_gray1_expected[16] = {
	0x00000000u, 0xffffffffu, 0x00000000u, 0xffffffffu, 0xffffffffu, 0xffffffffu, 0x00000000u, 0x00000000u, 0xffffffffu, 0xffffffffu, 0x00000000u, 0x00000000u, 0xffffffffu, 0x00000000u, 0xffffffffu, 0x00000000u
};

static const guint8 png_rgba_split[] = {
	0x89, 0x50, 0x4e, 0x47, 0x0d, 0x0a, 0x1a, 0x0a, 0x00, 0x00, 0x00, 0x0d,
	0x49, 0x48, 0x44, 0x52, 0x00, 0x00, 0x00, 0x02, 0x00, 0x00, 0x00, 0x02,
	0x08, 0x06, 0x00, 0x00, 0x00, 0x72, 0xb6, 0x0d, 0x24, 0x00, 0x00, 0x00,
	0x07, 0x49, 0x44, 0x41, 0x54, 0x78, 0x9c, 0x63, 0xe0, 0x12, 0x91, 0xd3,
	0x9c, 0xba, 0x90, 0xde, 0x00, 0x00, 0x00, 0x07, 0x49, 0x44, 0x41, 0x54,
	0x38, 0x91, 0x62, 0xf4, 0x9f, 0xf9, 0xcf, 0xd6, 0xfc, 0x2a, 0x32, 0x00,
	0x00, 0x00, 0x07, 0x49, 0x44, 0x41, 0x54, 0x8f, 0x2f, 0x6f, 0x66, 0x9f,
	0x79, 0xc6, 0xbe, 0x68, 0xe4, 0x68, 0x00, 0x00, 0x00, 0x06, 0x49, 0x44,
	0x41, 0x54, 0x08, 0x00, 0x40, 0x96, 0x08, 0xe7, 0x48, 0x98, 0xfa, 0x01,
	0x00, 0x00, 0x00, 0x00, 0x49, 0x45, 0x4e, 0x44, 0xae, 0x42, 0x60, 0x82,
};

static const guint32 png_rgba_split_expected[4] = {
	0x28020305u, 0xffc86432u, 0x00000000u, 0x80808000u
};

static const guint8 png_rgb_trns[] = {
	0x89, 0x50, 0x4e, 0x47, 0x0d, 0x0a, 0x1a, 0x0a, 0x00, 0x00, 0x00, 0x0d,
	0x49, 0x48, 0x44, 0x52, 0x00, 0x00, 0x00, 0x02, 0x00, 0x00, 0x00, 0x02,
	0x08, 0x02, 0x00, 0x00, 0x00, 0xfd, 0xd4, 0x9a, 0x73, 0x00, 0x00, 0x00,
	0x06, 0x74, 0x52, 0x4e, 0x53, 0x00, 0x04, 0x00, 0x05, 0x00, 0x06, 0x74,
	0x8e, 0xc6, 0x8f, 0x00, 0x00, 0x00, 0x16, 0x49, 0x44, 0x41, 0x54, 0x78,
	0x9c, 0x63, 0x60, 0x64, 0x62, 0x66, 0x61, 0x65, 0x63, 0x61, 0x63, 0x63,
	0x63, 0x66, 0x66, 0x06, 0x00, 0x01, 0x61, 0x00, 0x35, 0x06, 0x21, 0x4c,
	0xa9, 0x00, 0x00, 0x00, 0x00, 0x49, 0x45, 0x4e, 0x44, 0xae, 0x42, 0x60,
	0x82,
};

static const guint32 png_rgb_trns_expected[4] = {
	0xff010203u, 0x00000000u, 0xff070809u, 0xff0a0b0cu
};

static const guint8 png_gray_alpha[] = {
	0x89, 0x50, 0x4e, 0x47, 0x0d, 0x0a, 0x1a, 0x0a, 0x00, 0x00, 0x00, 0x0d,
	0x49, 0x48, 0x44, 0x52, 0x00, 0x00, 0x00, 0x02, 0x00, 0x00, 0x00, 0x02,
	0x08, 0x04, 0x00, 0x00, 0x00, 0xd8, 0xbf, 0xc5, 0xaf, 0x00, 0x00, 0x00,
	0x12, 0x49, 0x44, 0x41, 0x54, 0x78, 0x9c, 0x63, 0x30, 0xfa, 0x7f, 0xa2,
	0x81, 0x91, 0x81, 0xe1, 0xbf, 0x03, 0x00, 0x14, 0x7f, 0x03, 0xba, 0x33,
	0xad, 0xd6, 0x7b, 0x00, 0x00, 0x00, 0x00, 0x49, 0x45, 0x4e, 0x44, 0xae,
	0x42, 0x60, 0x82,
};

static const guint32 png_gray_alpha_expected[4] = {
	0xff323232u, 0x80646464u, 0x00000000u, 0x40404040u
};
/* ------------------------------------------------------------------ */
/* PNG decoder + GdkPaintable / GdkTexture                             */
/* ------------------------------------------------------------------ */

static const guint32 *surface_pixel_ptr(DtkPaintSurface *surface, int x, int y)
{
	return (const guint32 *)(const void *)(surface->pixels + (gsize)y * surface->stride) + x;
}

static void check_decoded(const guint8 *data, gsize len, int width, int height,
			  const guint32 *expected, const char *name)
{
	GError *error = NULL;
	DtkPaintSurface *surface = dtk_paint_surface_decode_png(data, len, &error);
	if (!surface) {
		fprintf(stderr, "FAIL decode %s: %s\n", name,
			error ? error->message : "(no error)");
		failures++;
		if (error)
			g_error_free(error);
		return;
	}
	if (error) {
		fprintf(stderr, "FAIL decode %s set error on success\n", name);
		failures++;
		g_error_free(error);
	}
	CHECK(surface->width == width);
	CHECK(surface->height == height);
	if (surface->width != width || surface->height != height) {
		dtk_paint_surface_free(surface);
		return;
	}
	int mismatches = 0;
	for (int y = 0; y < height; y++) {
		for (int x = 0; x < width; x++) {
			guint32 got = *surface_pixel_ptr(surface, x, y);
			guint32 want = expected[y * width + x];
			if (got != want) {
				if (mismatches < 4)
					fprintf(stderr,
						"FAIL %s pixel (%d,%d): got %08x want %08x\n",
						name, x, y, got, want);
				mismatches++;
			}
		}
	}
	CHECK(mismatches == 0);
	dtk_paint_surface_free(surface);
}

static void test_png_decode(void)
{
	check_decoded(png_rgba_filters, sizeof(png_rgba_filters), 4, 5,
		      png_rgba_filters_expected, "rgba_filters_fixed_huffman");
	check_decoded(png_rgb_dynamic, sizeof(png_rgb_dynamic), 4, 4,
		      png_rgb_dynamic_expected, "rgb_dynamic_huffman");
	check_decoded(png_rgba_dynamic, sizeof(png_rgba_dynamic), 16, 12,
		      png_rgba_dynamic_expected, "rgba_dynamic_huffman");
	check_decoded(png_palette4, sizeof(png_palette4), 5, 2, png_palette4_expected,
		      "palette_4bit_trns");
	check_decoded(png_gray1, sizeof(png_gray1), 8, 2, png_gray1_expected,
		      "gray_1bit_trns");
	check_decoded(png_rgba_split, sizeof(png_rgba_split), 2, 2, png_rgba_split_expected,
		      "rgba_split_idat_avg_filter");
	check_decoded(png_rgb_trns, sizeof(png_rgb_trns), 2, 2, png_rgb_trns_expected,
		      "rgb_trns_paeth_filter");
	check_decoded(png_gray_alpha, sizeof(png_gray_alpha), 2, 2,
		      png_gray_alpha_expected, "gray_alpha_sub_filter");

	/* Encoder (stored DEFLATE) -> decoder round trip. */
	DtkPaintSurface *src = dtk_paint_surface_new(3, 2, DTK_PAINT_ARGB8888);
	guint32 vals[6] = { 0xffff0000u, 0xff00ff00u, 0xff0000ffu,
			    0x00000000u, 0x80402010u, 0xffffffffu };
	for (int y = 0; y < 2; y++) {
		guint32 *row = (guint32 *)(void *)(src->pixels + y * src->stride);
		for (int x = 0; x < 3; x++)
			row[x] = vals[y * 3 + x];
	}
	GBytes *encoded = dtk_paint_surface_encode_png(src);
	CHECK(encoded != NULL);
	gsize enc_len = 0;
	const guint8 *enc_data = g_bytes_get_data(encoded, &enc_len);
	GError *error = NULL;
	DtkPaintSurface *decoded = dtk_paint_surface_decode_png(enc_data, enc_len, &error);
	CHECK(decoded != NULL);
	if (decoded) {
		CHECK(decoded->width == 3 && decoded->height == 2);
		for (int y = 0; y < 2; y++) {
			for (int x = 0; x < 3; x++) {
				guint32 got = *surface_pixel_ptr(decoded, x, y);
				guint32 want = vals[y * 3 + x];
				if (want == 0x80402010u || want == 0x00000000u) {
					/* Rounding through un-premultiplication may be +/-1. */
					int da = abs((int)(got >> 24) - (int)(want >> 24));
					int dr = abs((int)((got >> 16) & 0xff) -
						     (int)((want >> 16) & 0xff));
					int dg = abs((int)((got >> 8) & 0xff) -
						     (int)((want >> 8) & 0xff));
					int db = abs((int)(got & 0xff) - (int)(want & 0xff));
					CHECK(da == 0 && dr <= 1 && dg <= 1 && db <= 1);
				} else {
					CHECK(got == want);
				}
			}
		}
		dtk_paint_surface_free(decoded);
	}
	if (error)
		g_error_free(error);
	g_bytes_unref(encoded);
	dtk_paint_surface_free(src);

	/* Malformed inputs fail cleanly with an error. */
	GError *err = NULL;
	CHECK(dtk_paint_surface_decode_png(NULL, 0, &err) == NULL);
	CHECK(err != NULL);
	if (err) {
		g_error_free(err);
		err = NULL;
	}
	guint8 bad[32];
	memset(bad, 0, sizeof(bad));
	CHECK(dtk_paint_surface_decode_png(bad, sizeof(bad), &err) == NULL);
	CHECK(err != NULL);
	if (err) {
		g_error_free(err);
		err = NULL;
	}

	/* Truncated stream. */
	CHECK(dtk_paint_surface_decode_png(png_rgba_split, sizeof(png_rgba_split) - 8, &err) ==
	      NULL);
	CHECK(err != NULL);
	if (err) {
		g_error_free(err);
		err = NULL;
	}

	/* Interlaced flag is rejected. */
	guint8 mutated[sizeof(png_rgba_split)];
	memcpy(mutated, png_rgba_split, sizeof(mutated));
	mutated[28] = 1;
	CHECK(dtk_paint_surface_decode_png(mutated, sizeof(mutated), &err) == NULL);
	CHECK(err != NULL);
	if (err) {
		g_error_free(err);
		err = NULL;
	}

	/* Oversized dimensions rejected without overflow. */
	memcpy(mutated, png_rgba_split, sizeof(mutated));
	mutated[16] = 0x7f;
	mutated[17] = 0xff;
	mutated[18] = 0xff;
	mutated[19] = 0xff;
	CHECK(dtk_paint_surface_decode_png(mutated, sizeof(mutated), &err) == NULL);
	CHECK(err != NULL);
	if (err) {
		g_error_free(err);
		err = NULL;
	}

	/* Corrupt zlib checksum is rejected. Locate the IDAT chunk. */
	memcpy(mutated, png_rgba_split, sizeof(mutated));
	gsize idat_off = 0;
	for (gsize i = 8; i + 8 <= sizeof(mutated); i++) {
		if (memcmp(mutated + i, "IDAT", 4) == 0) {
			idat_off = i;
			break;
		}
	}
	CHECK(idat_off != 0);
	if (idat_off != 0) {
		guint32 idat_len = ((guint32)mutated[idat_off - 4] << 24) |
				   ((guint32)mutated[idat_off - 3] << 16) |
				   ((guint32)mutated[idat_off - 2] << 8) |
				   (guint32)mutated[idat_off - 1];
		gsize csum_off = idat_off + 4 + idat_len - 1;
		CHECK(csum_off < sizeof(mutated));
		mutated[csum_off] ^= 0xff;
		CHECK(dtk_paint_surface_decode_png(mutated, sizeof(mutated), &err) == NULL);
		CHECK(err != NULL);
		if (err) {
			g_error_free(err);
			err = NULL;
		}
	}
}

static void test_texture_paintable(void)
{
	GBytes *bytes = g_bytes_new_static(png_rgba_filters, sizeof(png_rgba_filters));
	GError *error = NULL;
	GdkTexture *texture = gdk_texture_new_from_bytes(bytes, &error);
	CHECK(texture != NULL);
	CHECK(error == NULL);
	CHECK(GDK_IS_PAINTABLE(texture));
	CHECK(g_type_is_a(GDK_TYPE_TEXTURE, GDK_TYPE_PAINTABLE));
	CHECK(gdk_texture_get_width(texture) == 4);
	CHECK(gdk_texture_get_height(texture) == 5);
	CHECK(gdk_texture_get_format(texture) == GDK_MEMORY_B8G8R8A8_PREMULTIPLIED);
	CHECK(gdk_paintable_get_intrinsic_width(GDK_PAINTABLE(texture)) == 4);
	CHECK(gdk_paintable_get_intrinsic_height(GDK_PAINTABLE(texture)) == 5);
	double ratio = gdk_paintable_get_intrinsic_aspect_ratio(GDK_PAINTABLE(texture));
	CHECK(fabs(ratio - 0.8) < 0.001);
	CHECK((gdk_paintable_get_flags(GDK_PAINTABLE(texture)) &
	       (GDK_PAINTABLE_STATIC_SIZE | GDK_PAINTABLE_STATIC_CONTENTS)) ==
	      (GDK_PAINTABLE_STATIC_SIZE | GDK_PAINTABLE_STATIC_CONTENTS));
	GdkPaintable *cur = gdk_paintable_get_current_image(GDK_PAINTABLE(texture));
	CHECK(cur == GDK_PAINTABLE(texture));
	g_object_unref(cur);

	double cw = 0, ch = 0;
	gdk_paintable_compute_concrete_size(GDK_PAINTABLE(texture), 80, 0, 10, 10, &cw, &ch);
	CHECK(fabs(cw - 80.0) < 0.01 && fabs(ch - 100.0) < 0.01);
	gdk_paintable_compute_concrete_size(GDK_PAINTABLE(texture), 0, 0, 10, 10, &cw, &ch);
	CHECK(fabs(cw - 4.0) < 0.01 && fabs(ch - 5.0) < 0.01);

	/* invalidate functions are safe no-ops without listeners. */
	gdk_paintable_invalidate_contents(GDK_PAINTABLE(texture));
	gdk_paintable_invalidate_size(GDK_PAINTABLE(texture));
	g_object_unref(texture);
	g_bytes_unref(bytes);

	/* Unsupported / corrupt public texture errors. */
	error = NULL;
	guint8 junk[16] = { 1, 2, 3, 4 };
	bytes = g_bytes_new_static(junk, sizeof(junk));
	texture = gdk_texture_new_from_bytes(bytes, &error);
	CHECK(texture == NULL);
	CHECK(error != NULL);
	if (error && error->domain == GDK_TEXTURE_ERROR) {
		CHECK(error->code == GDK_TEXTURE_ERROR_UNSUPPORTED_FORMAT ||
		      error->code == GDK_TEXTURE_ERROR_CORRUPT_IMAGE);
	}
	if (error)
		g_error_free(error);
	g_bytes_unref(bytes);

	error = NULL;
	bytes = g_bytes_new_static(png_rgba_split, sizeof(png_rgba_split) - 12);
	texture = gdk_texture_new_from_bytes(bytes, &error);
	CHECK(texture == NULL && error != NULL);
	if (error)
		g_error_free(error);
	g_bytes_unref(bytes);

	/* Empty paintable. */
	GdkPaintable *empty = gdk_paintable_new_empty(24, 12);
	CHECK(empty != NULL);
	CHECK(gdk_paintable_get_intrinsic_width(empty) == 24);
	CHECK(gdk_paintable_get_intrinsic_height(empty) == 12);
	CHECK(gdk_paintable_get_flags(empty) ==
	      (GDK_PAINTABLE_STATIC_SIZE | GDK_PAINTABLE_STATIC_CONTENTS));
	g_object_unref(empty);
	empty = gdk_paintable_new_empty(0, 0);
	CHECK(empty != NULL);
	g_object_unref(empty);

	/* Memory texture conversions. */
	guint8 rgba[4] = { 10, 20, 30, 255 };
	texture = gdk_texture_new_from_data(1, 1, 4, GDK_MEMORY_R8G8B8A8_PREMULTIPLIED, rgba);
	CHECK(texture != NULL);
	CHECK(gdk_texture_get_width(texture) == 1);
	CHECK(gdk_texture_get_height(texture) == 1);
	DtkPaintSurface *ts = dtk_texture_get_surface(texture);
	CHECK(ts != NULL && *surface_pixel_ptr(ts, 0, 0) == 0xff0a141eu);
	g_object_unref(texture);

	guint8 bgra[4] = { 30, 20, 10, 128 }; /* straight B,G,R,A */
	error = NULL;
	texture = gdk_texture_new_from_data(1, 1, 4, GDK_MEMORY_B8G8R8A8, bgra);
	CHECK(texture != NULL);
	ts = dtk_texture_get_surface(texture);
	/* premult: r=10*128/255=5, g=20*128/255=10, b=30*128/255=15 */
	CHECK(ts != NULL && *surface_pixel_ptr(ts, 0, 0) == 0x80050a0fu);
	g_object_unref(texture);

	guint8 bgr[3] = { 30, 20, 10 }; /* B,G,R opaque */
	GBytes *raw = g_bytes_new_static(bgr, sizeof(bgr));
	texture = gdk_memory_texture_new(1, 1, GDK_MEMORY_B8G8R8, raw, 3);
	CHECK(texture != NULL);
	ts = dtk_texture_get_surface(texture);
	CHECK(ts != NULL && *surface_pixel_ptr(ts, 0, 0) == 0xff0a141eu);
	g_object_unref(texture);
	g_bytes_unref(raw);

	/* Invalid memory texture parameters. */
	GBytes *tiny = g_bytes_new_static(bgr, sizeof(bgr));
	CHECK(gdk_memory_texture_new(0, 1, GDK_MEMORY_B8G8R8, tiny, 3) == NULL);
	CHECK(gdk_memory_texture_new(1, 1, GDK_MEMORY_B8G8R8, tiny, 2) == NULL);
	CHECK(gdk_memory_texture_new(2, 1, GDK_MEMORY_B8G8R8, tiny, 6) == NULL);
	CHECK(gdk_memory_texture_new(1, 1, GDK_MEMORY_N_FORMATS, tiny, 3) == NULL);
	g_bytes_unref(tiny);

	/* File / filename loading. */
	char path[256];
	snprintf(path, sizeof(path), "/tmp/dtk-widgets-test-%d.png", (int)getpid());
	error = NULL;
	CHECK(g_file_set_contents(path, (const char *)png_rgba_split, sizeof(png_rgba_split),
				  &error));
	if (error)
		g_error_free(error);
	error = NULL;
	texture = gdk_texture_new_from_filename(path, &error);
	CHECK(texture != NULL && error == NULL);
	if (texture) {
		CHECK(gdk_texture_get_width(texture) == 2 && gdk_texture_get_height(texture) == 2);
		g_object_unref(texture);
	}
	error = NULL;
	GFile *file = g_file_new_for_path(path);
	texture = gdk_texture_new_from_file(file, &error);
	CHECK(texture != NULL && error == NULL);
	if (texture)
		g_object_unref(texture);
	g_object_unref(file);
	error = NULL;
	texture = gdk_texture_new_from_filename("/nonexistent/dtk-nope.png", &error);
	CHECK(texture == NULL && error != NULL);
	if (error)
		g_error_free(error);
	remove(path);

	/* GskTextureNode basic API. */
	guint8 white[4] = { 255, 255, 255, 255 };
	GdkTexture *white_tex =
		gdk_texture_new_from_data(1, 1, 4, GDK_MEMORY_R8G8B8A8_PREMULTIPLIED, white);
	graphene_rect_t bounds = GRAPHENE_RECT_INIT(1, 2, 30, 40);
	GskRenderNode *node = gsk_texture_node_new(white_tex, &bounds);
	CHECK(node != NULL);
	CHECK(gsk_render_node_get_node_type(node) == GSK_TEXTURE_NODE);
	CHECK(gsk_texture_node_get_texture(node) == white_tex);
	graphene_rect_t out;
	gsk_render_node_get_bounds(node, &out);
	CHECK(out.origin.x == 1 && out.origin.y == 2 && out.size.width == 30 &&
	      out.size.height == 40);
	gsk_render_node_unref(node);
	g_object_unref(white_tex);
}

/* ------------------------------------------------------------------ */
/* GtkImage                                                            */
/* ------------------------------------------------------------------ */

static void test_image(void)
{
	GtkWidget *empty = gtk_image_new();
	CHECK(g_strcmp0(gtk_widget_get_css_name(empty), "image") == 0);
	CHECK(gtk_image_get_storage_type(GTK_IMAGE(empty)) == GTK_IMAGE_EMPTY);
	CHECK(gtk_image_get_paintable(GTK_IMAGE(empty)) == NULL);
	CHECK(gtk_image_get_pixel_size(GTK_IMAGE(empty)) == -1);
	CHECK(gtk_image_get_icon_size(GTK_IMAGE(empty)) == GTK_ICON_SIZE_INHERIT);
	int min_w = 0, nat_w = 0, min_h = 0, nat_h = 0;
	gtk_widget_measure(empty, GTK_ORIENTATION_HORIZONTAL, -1, &min_w, &nat_w, NULL, NULL);
	gtk_widget_measure(empty, GTK_ORIENTATION_VERTICAL, -1, &min_h, &nat_h, NULL, NULL);
	CHECK(min_w == 0 && nat_w == 0 && min_h == 0 && nat_h == 0);

	GdkTexture *tex = solid_texture(255, 0, 0, 255);
	GtkWidget *image = gtk_image_new_from_paintable(GDK_PAINTABLE(tex));
	CHECK(gtk_image_get_storage_type(GTK_IMAGE(image)) == GTK_IMAGE_PAINTABLE);
	CHECK(gtk_image_get_paintable(GTK_IMAGE(image)) == GDK_PAINTABLE(tex));
	gtk_widget_measure(image, GTK_ORIENTATION_HORIZONTAL, -1, &min_w, &nat_w, NULL, NULL);
	gtk_widget_measure(image, GTK_ORIENTATION_VERTICAL, -1, &min_h, &nat_h, NULL, NULL);
	CHECK(min_w == 1 && nat_w == 1 && min_h == 1 && nat_h == 1);
	gtk_image_set_pixel_size(GTK_IMAGE(image), 32);
	CHECK(gtk_image_get_pixel_size(GTK_IMAGE(image)) == 32);
	gtk_widget_measure(image, GTK_ORIENTATION_HORIZONTAL, -1, &min_w, &nat_w, NULL, NULL);
	gtk_widget_measure(image, GTK_ORIENTATION_VERTICAL, -1, &min_h, &nat_h, NULL, NULL);
	CHECK(min_w == 32 && nat_w == 32 && min_h == 32 && nat_h == 32);
	gtk_image_set_pixel_size(GTK_IMAGE(image), -1);
	gtk_widget_measure(image, GTK_ORIENTATION_HORIZONTAL, -1, &min_w, &nat_w, NULL, NULL);
	CHECK(min_w == 1 && nat_w == 1);

	/* Icon name placeholder is explicit and sized by pixel/icon size. */
	GtkWidget *icon = gtk_image_new_from_icon_name("folder-symbolic");
	CHECK(gtk_image_get_storage_type(GTK_IMAGE(icon)) == GTK_IMAGE_ICON_NAME);
	CHECK(g_strcmp0(gtk_image_get_icon_name(GTK_IMAGE(icon)), "folder-symbolic") == 0);
	GdkPaintable *placeholder = gtk_image_get_paintable(GTK_IMAGE(icon));
	CHECK(placeholder != NULL);
	CHECK(gdk_paintable_get_intrinsic_width(placeholder) == 16);
	gtk_widget_measure(icon, GTK_ORIENTATION_HORIZONTAL, -1, &min_w, &nat_w, NULL, NULL);
	gtk_widget_measure(icon, GTK_ORIENTATION_VERTICAL, -1, &min_h, &nat_h, NULL, NULL);
	CHECK(nat_w == 16 && nat_h == 16);
	gtk_image_set_pixel_size(GTK_IMAGE(icon), 24);
	placeholder = gtk_image_get_paintable(GTK_IMAGE(icon));
	CHECK(gdk_paintable_get_intrinsic_width(placeholder) == 24);
	gtk_image_set_icon_size(GTK_IMAGE(icon), GTK_ICON_SIZE_LARGE);
	CHECK(gtk_image_get_icon_size(GTK_IMAGE(icon)) == GTK_ICON_SIZE_LARGE);
	CHECK(gtk_widget_has_css_class(icon, "large-icons"));
	CHECK(gdk_paintable_get_intrinsic_width(gtk_image_get_paintable(GTK_IMAGE(icon))) == 24);
	gtk_image_set_pixel_size(GTK_IMAGE(icon), -1);
	CHECK(gdk_paintable_get_intrinsic_width(gtk_image_get_paintable(GTK_IMAGE(icon))) == 32);
	gtk_widget_measure(icon, GTK_ORIENTATION_HORIZONTAL, -1, &min_w, &nat_w, NULL, NULL);
	CHECK(nat_w == 32);
	gtk_image_clear(GTK_IMAGE(icon));
	CHECK(gtk_image_get_storage_type(GTK_IMAGE(icon)) == GTK_IMAGE_EMPTY);
	CHECK(gtk_image_get_icon_name(GTK_IMAGE(icon)) == NULL);

	/* Loading from file and failing cleanly. */
	char path[256];
	snprintf(path, sizeof(path), "/tmp/dtk-widgets-img-%d.png", (int)getpid());
	GError *error = NULL;
	g_file_set_contents(path, (const char *)png_rgba_split, sizeof(png_rgba_split), &error);
	if (error)
		g_error_free(error);
	GtkWidget *from_file = gtk_image_new_from_file(path);
	CHECK(gtk_image_get_storage_type(GTK_IMAGE(from_file)) == GTK_IMAGE_PAINTABLE);
	CHECK(gtk_image_get_paintable(GTK_IMAGE(from_file)) != NULL);
	gtk_image_set_from_file(GTK_IMAGE(from_file), "/nonexistent/dtk-nope.png");
	CHECK(gtk_image_get_storage_type(GTK_IMAGE(from_file)) == GTK_IMAGE_EMPTY);
	remove(path);

	/* Aspect-preserving contain snapshot of a 1x1 texture in 100x50:
	 * draws a centered 50x50 square, leaving the sides window background. */
	GtkWidget *window = gtk_window_new();
	gtk_window_set_default_size(GTK_WINDOW(window), 100, 50);
	gtk_window_set_child(GTK_WINDOW(window), image);
	GdkSurface *surface = NULL;
	present_window(window, &surface);
	/* solid_texture(255,0,0,255) -> red. */
	CHECK(pixel_at(surface, 50, 25) == 0xffff0000u);
	CHECK(pixel_at(surface, 30, 10) == 0xffff0000u);
	CHECK(pixel_at(surface, 74, 40) == 0xffff0000u);
	CHECK(pixel_at(surface, 10, 25) == 0xff353535u);
	CHECK(pixel_at(surface, 90, 25) == 0xff353535u);
	gtk_window_destroy(GTK_WINDOW(window));

	/* Real PNG file loading into GtkImage. */
	snprintf(path, sizeof(path), "/tmp/dtk-widgets-img2-%d.png", (int)getpid());
	error = NULL;
	g_file_set_contents(path, (const char *)png_rgba_filters, sizeof(png_rgba_filters),
			    &error);
	if (error)
		g_error_free(error);
	GtkWidget *png_image = gtk_image_new_from_file(path);
	CHECK(gtk_image_get_storage_type(GTK_IMAGE(png_image)) == GTK_IMAGE_PAINTABLE);
	CHECK(gtk_image_get_paintable(GTK_IMAGE(png_image)) != NULL);
	remove(path);
	destroy_floating(png_image);

	/* Icon-name snapshot: 16 px icon centered inside a 60x60 window.
	 * The actual glyph depends on the host icon theme (or the built-in
	 * missing icon), so only assert that icon pixels are drawn in the
	 * centered 16x16 square and the surrounding area stays background. */
	GtkWidget *icon_win = gtk_window_new();
	gtk_window_set_default_size(GTK_WINDOW(icon_win), 60, 60);
	GtkWidget *icon2 = gtk_image_new_from_icon_name("folder-symbolic");
	gtk_window_set_child(GTK_WINDOW(icon_win), icon2);
	GdkSurface *icon_surface = NULL;
	present_window(icon_win, &icon_surface);
	int icon_pixels = 0;
	for (int iy = 22; iy < 38; iy++)
		for (int ix = 22; ix < 38; ix++)
			if (pixel_at(icon_surface, ix, iy) != 0xff353535u)
				icon_pixels++;
	CHECK(icon_pixels > 0);
	CHECK(pixel_at(icon_surface, 2, 2) == 0xff353535u);
	CHECK(pixel_at(icon_surface, 30, 2) == 0xff353535u);
	gtk_window_destroy(GTK_WINDOW(icon_win));

	/* Properties on GtkImage. */
	g_object_set(empty, "pixel-size", 20, "icon-size", (int)GTK_ICON_SIZE_NORMAL, NULL);
	CHECK(gtk_image_get_pixel_size(GTK_IMAGE(empty)) == 20);
	CHECK(gtk_image_get_icon_size(GTK_IMAGE(empty)) == GTK_ICON_SIZE_NORMAL);
	g_object_set(empty, "paintable", GDK_PAINTABLE(tex), NULL);
	CHECK(gtk_image_get_storage_type(GTK_IMAGE(empty)) == GTK_IMAGE_PAINTABLE);
	g_object_set(empty, "icon-name", "test-icon", NULL);
	CHECK(gtk_image_get_storage_type(GTK_IMAGE(empty)) == GTK_IMAGE_ICON_NAME);
	CHECK(g_strcmp0(gtk_image_get_icon_name(GTK_IMAGE(empty)), "test-icon") == 0);

	destroy_floating(icon);
	destroy_floating(empty);
	destroy_floating(from_file);
	g_object_unref(tex);
}

int main(void)
{
	test_grid();
	test_stack();
	test_overlay();
	test_revealer();
	test_center_box();
	test_frame();
	test_viewport();
	test_size_group();
	test_png_decode();
	test_texture_paintable();
	test_image();
	if (failures) {
		fprintf(stderr, "test-widgets-layout: %d failure(s)\n", failures);
		return 1;
	}
	printf("test-widgets-layout: all checks passed\n");
	return 0;
}
