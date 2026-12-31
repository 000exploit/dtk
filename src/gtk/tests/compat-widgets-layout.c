/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * Shared source-compatibility and runtime probe for the first foundational
 * layout/widget batch. Compiled and executed both against DTK (with
 * -DDTK_WIDGETS_COMPAT_DTK, linking public libgtk-4 with headless backend)
 * and against real upstream GTK 4.24 (pkg-config gtk4, skipping if no display
 * is available). Only upstream GTK 4.24 API is used unguarded; DTK-only
 * extensions are wrapped in #ifdef DTK_WIDGETS_COMPAT_DTK.
 */
#include <gtk/gtk.h>
#include <gdk/gdk.h>
#include <gsk/gsk.h>

#include <math.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

static int failures;

#define CHECK(cond) \
	do { \
		if (!(cond)) { \
			fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
			failures++; \
		} \
	} while (0)

static int round_nearest(float v)
{
	return (int)(v < 0.0f ? v - 0.5f : v + 0.5f);
}

static void destroy_widget(GtkWidget *widget)
{
	if (!widget)
		return;
	if (g_object_is_floating(widget))
		g_object_ref_sink(widget);
	g_object_unref(widget);
}

/* Tiny valid 2x2 RGBA PNG split over several IDAT chunks (shared fixture). */
static const guint8 compat_png[] = {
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

static void check_bounds(GtkWidget *widget, GtkWidget *target, float x, float y, float w,
			 float h, const char *label)
{
	graphene_rect_t b;
	if (!gtk_widget_compute_bounds(widget, target, &b)) {
		fprintf(stderr, "FAIL %s: compute_bounds failed\n", label);
		failures++;
		return;
	}
	if (fabsf(b.origin.x - x) > 0.6f || fabsf(b.origin.y - y) > 0.6f ||
	    fabsf(b.size.width - w) > 0.6f || fabsf(b.size.height - h) > 0.6f) {
		fprintf(stderr,
			"FAIL %s: bounds got (%.1f,%.1f %.1fx%.1f) expected (%.1f,%.1f %.1fx%.1f)\n",
			label, b.origin.x, b.origin.y, b.size.width, b.size.height, x, y, w,
			h);
		failures++;
	}
}

static void check_within(GtkWidget *widget, GtkWidget *target, float maxw, float maxh,
			 const char *label)
{
	graphene_rect_t b;
	if (!gtk_widget_compute_bounds(widget, target, &b)) {
		fprintf(stderr, "FAIL %s: compute_bounds failed\n", label);
		failures++;
		return;
	}
	if (b.origin.x < -0.6f || b.origin.y < -0.6f || b.origin.x + b.size.width > maxw + 0.6f ||
	    b.origin.y + b.size.height > maxh + 0.6f) {
		fprintf(stderr, "FAIL %s: bounds out of container (%.1f,%.1f %.1fx%.1f)\n",
			label, b.origin.x, b.origin.y, b.size.width, b.size.height);
		failures++;
	}
}

static GdkTexture *compat_texture(void)
{
	GBytes *bytes = g_bytes_new_static(compat_png, sizeof(compat_png));
	GError *error = NULL;
	GdkTexture *texture = gdk_texture_new_from_bytes(bytes, &error);
	g_bytes_unref(bytes);
	if (!texture) {
		fprintf(stderr, "FAIL texture decode: %s\n", error ? error->message : "?");
		failures++;
		if (error)
			g_error_free(error);
	}
	return texture;
}

/* Deterministic square widget: GtkImage from a paintable with pixel-size. */
static GtkWidget *fixed_square(GdkTexture *texture, int size)
{
	GtkWidget *image = gtk_image_new_from_paintable(GDK_PAINTABLE(texture));
	gtk_image_set_pixel_size(GTK_IMAGE(image), size);
	return image;
}

static void test_grid(GdkTexture *texture)
{
	GtkWidget *grid = gtk_grid_new();
	CHECK(g_strcmp0(gtk_widget_get_css_name(grid), "grid") == 0);
	GtkWidget *a = fixed_square(texture, 40);
	GtkWidget *b = fixed_square(texture, 60);
	GtkWidget *c = fixed_square(texture, 50);
	gtk_grid_attach(GTK_GRID(grid), a, 0, 0, 1, 1);
	gtk_grid_attach(GTK_GRID(grid), b, 1, 0, 1, 1);
	gtk_grid_attach(GTK_GRID(grid), c, 0, 1, 2, 1);
	CHECK(gtk_grid_get_child_at(GTK_GRID(grid), 0, 0) == a);
	CHECK(gtk_grid_get_child_at(GTK_GRID(grid), 1, 0) == b);
	CHECK(gtk_grid_get_child_at(GTK_GRID(grid), 1, 1) == c);
	int col = -1, row = -1, width = 0, height = 0;
	gtk_grid_query_child(GTK_GRID(grid), c, &col, &row, &width, &height);
	CHECK(col == 0 && row == 1 && width == 2 && height == 1);

	gtk_grid_set_row_spacing(GTK_GRID(grid), 7);
	gtk_grid_set_column_spacing(GTK_GRID(grid), 5);
	CHECK(gtk_grid_get_row_spacing(GTK_GRID(grid)) == 7);
	CHECK(gtk_grid_get_column_spacing(GTK_GRID(grid)) == 5);
	gtk_grid_set_row_homogeneous(GTK_GRID(grid), FALSE);
	gtk_grid_set_column_homogeneous(GTK_GRID(grid), TRUE);
	CHECK(!gtk_grid_get_row_homogeneous(GTK_GRID(grid)));
	CHECK(gtk_grid_get_column_homogeneous(GTK_GRID(grid)));
	gtk_grid_set_column_homogeneous(GTK_GRID(grid), FALSE);
	CHECK(!gtk_grid_get_column_homogeneous(GTK_GRID(grid)));
	gtk_grid_set_baseline_row(GTK_GRID(grid), 1);
	CHECK(gtk_grid_get_baseline_row(GTK_GRID(grid)) == 1);
	gtk_grid_set_row_baseline_position(GTK_GRID(grid), 1, GTK_BASELINE_POSITION_BOTTOM);
	CHECK(gtk_grid_get_row_baseline_position(GTK_GRID(grid), 1) ==
	      GTK_BASELINE_POSITION_BOTTOM);

	int min, nat;
	gtk_widget_measure(grid, GTK_ORIENTATION_HORIZONTAL, -1, &min, &nat, NULL, NULL);
	CHECK(min == 105 && nat == 105);
	gtk_widget_measure(grid, GTK_ORIENTATION_VERTICAL, -1, &min, &nat, NULL, NULL);
	CHECK(min == 117 && nat == 117);

	gtk_widget_allocate(grid, 105, 117, -1, NULL);
	check_bounds(a, grid, 0, 0, 40, 60, "grid a");
	check_bounds(b, grid, 45, 0, 60, 60, "grid b");
	check_bounds(c, grid, 0, 67, 105, 50, "grid c");

	/* Hidden children no longer contribute. */
	gtk_widget_set_visible(b, FALSE);
	gtk_widget_measure(grid, GTK_ORIENTATION_HORIZONTAL, -1, &min, &nat, NULL, NULL);
	CHECK(min == 50); /* spanning c still requires 50; column 1 is empty */
	gtk_widget_set_visible(b, TRUE);

	/* Properties. */
	int spacing = 0;
	gboolean hom = TRUE;
	g_object_set(grid, "row-spacing", 3, "column-spacing", 4, "row-homogeneous", TRUE,
		     "column-homogeneous", FALSE, NULL);
	g_object_get(grid, "row-spacing", &spacing, "row-homogeneous", &hom, NULL);
	CHECK(spacing == 3 && hom);
	CHECK(gtk_grid_get_column_spacing(GTK_GRID(grid)) == 4);

	gtk_grid_remove(GTK_GRID(grid), b);
	CHECK(gtk_grid_get_child_at(GTK_GRID(grid), 1, 0) == NULL);
	destroy_widget(grid);
}

static int stack_visible_notifies;
static int stack_name_notifies;
static void on_stack_visible(GObject *obj, GParamSpec *pspec, gpointer data)
{
	(void)obj;
	(void)pspec;
	(void)data;
	stack_visible_notifies++;
}
static void on_stack_name(GObject *obj, GParamSpec *pspec, gpointer data)
{
	(void)obj;
	(void)pspec;
	(void)data;
	stack_name_notifies++;
}

static void test_stack(GdkTexture *texture)
{
	GtkWidget *stack = gtk_stack_new();
	CHECK(g_strcmp0(gtk_widget_get_css_name(stack), "stack") == 0);
	GtkWidget *p1 = fixed_square(texture, 20);
	GtkWidget *p2 = fixed_square(texture, 40);
	GtkStackPage *page1 = gtk_stack_add_named(GTK_STACK(stack), p1, "one");
	GtkStackPage *page2 = gtk_stack_add_titled(GTK_STACK(stack), p2, "two", "Second");
	CHECK(page1 != NULL && page2 != NULL);
	CHECK(gtk_stack_get_page(GTK_STACK(stack), p1) == page1);
	CHECK(gtk_stack_page_get_child(page1) == p1);
	CHECK(g_strcmp0(gtk_stack_page_get_name(page1), "one") == 0);
	CHECK(g_strcmp0(gtk_stack_page_get_title(page2), "Second") == 0);
	CHECK(gtk_stack_get_child_by_name(GTK_STACK(stack), "two") == p2);
	CHECK(gtk_stack_get_visible_child(GTK_STACK(stack)) == p1);
	CHECK(g_strcmp0(gtk_stack_get_visible_child_name(GTK_STACK(stack)), "one") == 0);
	CHECK(gtk_stack_page_get_visible(page1));

	gtk_stack_page_set_icon_name(page2, "document-open-symbolic");
	gtk_stack_page_set_needs_attention(page2, TRUE);
	gtk_stack_page_set_use_underline(page2, TRUE);
	CHECK(g_strcmp0(gtk_stack_page_get_icon_name(page2), "document-open-symbolic") == 0);
	CHECK(gtk_stack_page_get_needs_attention(page2));
	CHECK(gtk_stack_page_get_use_underline(page2));
	CHECK(gtk_stack_get_hhomogeneous(GTK_STACK(stack)));
	CHECK(gtk_stack_get_vhomogeneous(GTK_STACK(stack)));

	int min, nat;
	gtk_widget_measure(stack, GTK_ORIENTATION_HORIZONTAL, -1, &min, &nat, NULL, NULL);
	CHECK(min == 40 && nat == 40);
	gtk_widget_measure(stack, GTK_ORIENTATION_VERTICAL, -1, &min, &nat, NULL, NULL);
	CHECK(min == 40 && nat == 40);
	gtk_stack_set_hhomogeneous(GTK_STACK(stack), FALSE);
	CHECK(!gtk_stack_get_hhomogeneous(GTK_STACK(stack)));
	gtk_widget_measure(stack, GTK_ORIENTATION_HORIZONTAL, -1, &min, &nat, NULL, NULL);
	CHECK(min == 20 && nat == 20);
	gtk_stack_set_hhomogeneous(GTK_STACK(stack), TRUE);

	stack_visible_notifies = 0;
	stack_name_notifies = 0;
	g_signal_connect(stack, "notify::visible-child", G_CALLBACK(on_stack_visible), NULL);
	g_signal_connect(stack, "notify::visible-child-name", G_CALLBACK(on_stack_name), NULL);
	gtk_stack_set_visible_child_name(GTK_STACK(stack), "two");
	CHECK(gtk_stack_get_visible_child(GTK_STACK(stack)) == p2);
	CHECK(g_strcmp0(gtk_stack_get_visible_child_name(GTK_STACK(stack)), "two") == 0);
	CHECK(stack_visible_notifies >= 1);
	CHECK(stack_name_notifies >= 1);
	gtk_widget_allocate(stack, 100, 80, -1, NULL);
	check_bounds(p2, stack, 0, 0, 100, 80, "stack page2");
	gtk_stack_set_visible_child(GTK_STACK(stack), p1);
	CHECK(gtk_stack_get_visible_child(GTK_STACK(stack)) == p1);
	gtk_widget_allocate(stack, 100, 80, -1, NULL);
	check_bounds(p1, stack, 0, 0, 100, 80, "stack page1");

	gtk_stack_set_transition_type(GTK_STACK(stack), GTK_STACK_TRANSITION_TYPE_CROSSFADE);
	CHECK(gtk_stack_get_transition_type(GTK_STACK(stack)) ==
	      GTK_STACK_TRANSITION_TYPE_CROSSFADE);
	gtk_stack_set_transition_duration(GTK_STACK(stack), 120);
	CHECK(gtk_stack_get_transition_duration(GTK_STACK(stack)) == 120);
	gtk_stack_set_interpolate_size(GTK_STACK(stack), TRUE);
	CHECK(gtk_stack_get_interpolate_size(GTK_STACK(stack)));
	CHECK(!gtk_stack_get_transition_running(GTK_STACK(stack)));

	gtk_stack_remove(GTK_STACK(stack), p2);
	CHECK(gtk_stack_get_child_by_name(GTK_STACK(stack), "two") == NULL);
	CHECK(gtk_stack_get_visible_child(GTK_STACK(stack)) == p1);
	destroy_widget(stack);

#ifdef DTK_WIDGETS_COMPAT_DTK
	/* DTK extensions not present in upstream GTK: standalone page + set_child. */
	GtkWidget *sc1 = fixed_square(texture, 16);
	GtkStackPage *page = gtk_stack_page_new(sc1);
	CHECK(page != NULL && gtk_stack_page_get_child(page) == sc1);
	GtkWidget *sc2 = fixed_square(texture, 16);
	gtk_stack_page_set_child(page, sc2);
	CHECK(gtk_stack_page_get_child(page) == sc2);
	g_object_unref(page);
#endif
}

static void test_overlay(GdkTexture *texture)
{
	GtkWidget *overlay = gtk_overlay_new();
	CHECK(g_strcmp0(gtk_widget_get_css_name(overlay), "overlay") == 0);
	GtkWidget *main_w = fixed_square(texture, 10);
	GtkWidget *ov = fixed_square(texture, 30);
	gtk_overlay_set_child(GTK_OVERLAY(overlay), main_w);
	CHECK(gtk_overlay_get_child(GTK_OVERLAY(overlay)) == main_w);
	gtk_overlay_add_overlay(GTK_OVERLAY(overlay), ov);
	gtk_widget_set_halign(ov, GTK_ALIGN_CENTER);
	gtk_widget_set_valign(ov, GTK_ALIGN_CENTER);
	CHECK(!gtk_overlay_get_measure_overlay(GTK_OVERLAY(overlay), ov));
	CHECK(!gtk_overlay_get_clip_overlay(GTK_OVERLAY(overlay), ov));
	int min, nat;
	gtk_widget_measure(overlay, GTK_ORIENTATION_HORIZONTAL, -1, &min, &nat, NULL, NULL);
	CHECK(min == 10 && nat == 10);
	gtk_overlay_set_measure_overlay(GTK_OVERLAY(overlay), ov, TRUE);
	CHECK(gtk_overlay_get_measure_overlay(GTK_OVERLAY(overlay), ov));
	gtk_widget_measure(overlay, GTK_ORIENTATION_HORIZONTAL, -1, &min, &nat, NULL, NULL);
	CHECK(min == 30 && nat == 30);
	gtk_overlay_set_clip_overlay(GTK_OVERLAY(overlay), ov, TRUE);
	CHECK(gtk_overlay_get_clip_overlay(GTK_OVERLAY(overlay), ov));
	gtk_widget_allocate(overlay, 100, 80, -1, NULL);
	check_bounds(main_w, overlay, 0, 0, 100, 80, "overlay main");
	check_bounds(ov, overlay, 35, 25, 30, 30, "overlay child");
	/* API call for export/link check; picking on unrooted widgets differs
	 * between toolkits, so the result is not asserted here. */
	(void)gtk_widget_pick(overlay, 50, 40, GTK_PICK_DEFAULT);

	g_object_ref_sink(ov);
	gtk_overlay_remove_overlay(GTK_OVERLAY(overlay), ov);
	CHECK(gtk_widget_get_parent(ov) == NULL);
	destroy_widget(ov);
	destroy_widget(overlay);
}

static void test_revealer(GdkTexture *texture)
{
	GtkWidget *revealer = gtk_revealer_new();
	CHECK(g_strcmp0(gtk_widget_get_css_name(revealer), "revealer") == 0);
	GtkWidget *child = fixed_square(texture, 20);
	gtk_revealer_set_child(GTK_REVEALER(revealer), child);
	CHECK(gtk_revealer_get_child(GTK_REVEALER(revealer)) == child);
	CHECK(!gtk_revealer_get_reveal_child(GTK_REVEALER(revealer)));
	CHECK(!gtk_revealer_get_child_revealed(GTK_REVEALER(revealer)));
	CHECK(gtk_revealer_get_transition_type(GTK_REVEALER(revealer)) ==
	      GTK_REVEALER_TRANSITION_TYPE_SLIDE_DOWN);
	CHECK(gtk_revealer_get_transition_duration(GTK_REVEALER(revealer)) == 250);
	int min, nat;
	gtk_widget_measure(revealer, GTK_ORIENTATION_HORIZONTAL, -1, &min, &nat, NULL, NULL);
	CHECK(min == 20 && nat == 20);
	gtk_widget_measure(revealer, GTK_ORIENTATION_VERTICAL, -1, &min, &nat, NULL, NULL);
	CHECK(min == 0 && nat == 0);

	gtk_revealer_set_transition_type(GTK_REVEALER(revealer), GTK_REVEALER_TRANSITION_TYPE_NONE);
	gtk_revealer_set_transition_duration(GTK_REVEALER(revealer), 0);
	CHECK(gtk_revealer_get_transition_type(GTK_REVEALER(revealer)) ==
	      GTK_REVEALER_TRANSITION_TYPE_NONE);
	CHECK(gtk_revealer_get_transition_duration(GTK_REVEALER(revealer)) == 0);
	gtk_revealer_set_reveal_child(GTK_REVEALER(revealer), TRUE);
	CHECK(gtk_revealer_get_reveal_child(GTK_REVEALER(revealer)));
	CHECK(gtk_revealer_get_child_revealed(GTK_REVEALER(revealer)));
	gtk_widget_allocate(revealer, 100, 50, -1, NULL);
	check_bounds(child, revealer, 0, 0, 100, 50, "revealer revealed");
	gtk_revealer_set_reveal_child(GTK_REVEALER(revealer), FALSE);
	CHECK(!gtk_revealer_get_reveal_child(GTK_REVEALER(revealer)));
	CHECK(!gtk_revealer_get_child_revealed(GTK_REVEALER(revealer)));

	for (int t = GTK_REVEALER_TRANSITION_TYPE_NONE;
	     t <= GTK_REVEALER_TRANSITION_TYPE_SLIDE_DOWN; t++) {
		gtk_revealer_set_transition_type(GTK_REVEALER(revealer),
						 (GtkRevealerTransitionType)t);
		CHECK((int)gtk_revealer_get_transition_type(GTK_REVEALER(revealer)) == t);
	}
	gtk_revealer_set_child(GTK_REVEALER(revealer), NULL);
	destroy_widget(revealer);
}

static void test_center_box(GdkTexture *texture)
{
	GtkWidget *box = gtk_center_box_new();
	CHECK(g_strcmp0(gtk_widget_get_css_name(box), "centerbox") == 0 ||
	      g_strcmp0(gtk_widget_get_css_name(box), "box") == 0);
	GtkWidget *start = fixed_square(texture, 20);
	GtkWidget *center = fixed_square(texture, 40);
	GtkWidget *end = fixed_square(texture, 20);
	gtk_center_box_set_start_widget(GTK_CENTER_BOX(box), start);
	gtk_center_box_set_center_widget(GTK_CENTER_BOX(box), center);
	gtk_center_box_set_end_widget(GTK_CENTER_BOX(box), end);
	CHECK(gtk_center_box_get_start_widget(GTK_CENTER_BOX(box)) == start);
	CHECK(gtk_center_box_get_center_widget(GTK_CENTER_BOX(box)) == center);
	CHECK(gtk_center_box_get_end_widget(GTK_CENTER_BOX(box)) == end);
	CHECK(gtk_center_box_get_baseline_position(GTK_CENTER_BOX(box)) ==
	      GTK_BASELINE_POSITION_CENTER);
	CHECK(gtk_center_box_get_shrink_center_last(GTK_CENTER_BOX(box)));
	gtk_center_box_set_baseline_position(GTK_CENTER_BOX(box), GTK_BASELINE_POSITION_TOP);
	CHECK(gtk_center_box_get_baseline_position(GTK_CENTER_BOX(box)) ==
	      GTK_BASELINE_POSITION_TOP);
	gtk_center_box_set_shrink_center_last(GTK_CENTER_BOX(box), FALSE);
	CHECK(!gtk_center_box_get_shrink_center_last(GTK_CENTER_BOX(box)));

	int min, nat;
	gtk_widget_measure(box, GTK_ORIENTATION_HORIZONTAL, -1, &min, &nat, NULL, NULL);
	CHECK(min == 80 && nat == 80);
	gtk_widget_measure(box, GTK_ORIENTATION_VERTICAL, -1, &min, &nat, NULL, NULL);
	CHECK(min == 40 && nat == 40);

	gtk_widget_allocate(box, 200, 40, -1, NULL);
	check_bounds(start, box, 0, 0, 20, 40, "cb start");
	check_bounds(center, box, 80, 0, 40, 40, "cb center");
	check_bounds(end, box, 180, 0, 20, 40, "cb end");

	g_object_set(box, "orientation", (int)GTK_ORIENTATION_VERTICAL, NULL);
	gtk_widget_measure(box, GTK_ORIENTATION_VERTICAL, -1, &min, &nat, NULL, NULL);
	CHECK(min == 80 && nat == 80);
	gtk_widget_allocate(box, 60, 100, -1, NULL);
	check_bounds(start, box, 0, 0, 60, 20, "cb vstart");
	check_bounds(center, box, 0, 30, 60, 40, "cb vcenter");
	check_bounds(end, box, 0, 80, 60, 20, "cb vend");

#ifdef DTK_WIDGETS_COMPAT_DTK
	CHECK(gtk_center_box_get_orientation(GTK_CENTER_BOX(box)) == GTK_ORIENTATION_VERTICAL);
	gtk_center_box_set_orientation(GTK_CENTER_BOX(box), GTK_ORIENTATION_HORIZONTAL);
	CHECK(gtk_center_box_get_orientation(GTK_CENTER_BOX(box)) == GTK_ORIENTATION_HORIZONTAL);
#endif
	gtk_center_box_set_start_widget(GTK_CENTER_BOX(box), NULL);
	gtk_center_box_set_center_widget(GTK_CENTER_BOX(box), NULL);
	gtk_center_box_set_end_widget(GTK_CENTER_BOX(box), NULL);
	destroy_widget(box);
}

static void test_frame(GdkTexture *texture)
{
	GtkWidget *frame = gtk_frame_new("FrameTitle");
	CHECK(g_strcmp0(gtk_widget_get_css_name(frame), "frame") == 0);
	CHECK(g_strcmp0(gtk_frame_get_label(GTK_FRAME(frame)), "FrameTitle") == 0);
	GtkWidget *label_widget = gtk_frame_get_label_widget(GTK_FRAME(frame));
	CHECK(label_widget != NULL && GTK_IS_LABEL(label_widget));
	GtkWidget *child = fixed_square(texture, 30);
	gtk_frame_set_child(GTK_FRAME(frame), child);
	CHECK(gtk_frame_get_child(GTK_FRAME(frame)) == child);

	int min_w, nat_w, min_h, nat_h;
	gtk_widget_measure(frame, GTK_ORIENTATION_HORIZONTAL, -1, &min_w, &nat_w, NULL, NULL);
	gtk_widget_measure(frame, GTK_ORIENTATION_VERTICAL, -1, &min_h, &nat_h, NULL, NULL);
	CHECK(min_w >= 30 && nat_w >= 30 && min_h >= 30 && nat_h >= 30);
	gtk_widget_allocate(frame, 200, 100, -1, NULL);
	check_within(child, frame, 200, 100, "frame child");
	check_within(label_widget, frame, 200, 100, "frame label");
	graphene_rect_t cb;
	CHECK(gtk_widget_compute_bounds(child, frame, &cb));
	CHECK(cb.size.width >= 30 && cb.size.height >= 30);

	gtk_frame_set_label_align(GTK_FRAME(frame), 0.5f);
	CHECK(fabsf(gtk_frame_get_label_align(GTK_FRAME(frame)) - 0.5f) < 0.001f);
	GtkWidget *custom = gtk_label_new("Custom");
	gtk_frame_set_label_widget(GTK_FRAME(frame), custom);
	CHECK(gtk_frame_get_label_widget(GTK_FRAME(frame)) == custom);
	CHECK(g_strcmp0(gtk_frame_get_label(GTK_FRAME(frame)), "Custom") == 0);
	gtk_frame_set_label(GTK_FRAME(frame), "Replaced");
	CHECK(g_strcmp0(gtk_frame_get_label(GTK_FRAME(frame)), "Replaced") == 0);
	gtk_frame_set_label(GTK_FRAME(frame), NULL);
	CHECK(gtk_frame_get_label(GTK_FRAME(frame)) == NULL);
	CHECK(gtk_frame_get_label_widget(GTK_FRAME(frame)) == NULL);

#ifdef DTK_WIDGETS_COMPAT_DTK
	gtk_frame_set_label_xalign(GTK_FRAME(frame), 0.25f);
	CHECK(fabsf(gtk_frame_get_label_xalign(GTK_FRAME(frame)) - 0.25f) < 0.001f);
	gtk_frame_set_label_yalign(GTK_FRAME(frame), 0.5f);
	CHECK(fabsf(gtk_frame_get_label_yalign(GTK_FRAME(frame)) - 0.5f) < 0.001f);
#endif
	gtk_frame_set_child(GTK_FRAME(frame), NULL);
	destroy_widget(frame);
}

static void test_viewport(GdkTexture *texture)
{
	GtkWidget *viewport = gtk_viewport_new(NULL, NULL);
	CHECK(g_strcmp0(gtk_widget_get_css_name(viewport), "viewport") == 0);
	GtkWidget *child = fixed_square(texture, 80);
	gtk_viewport_set_child(GTK_VIEWPORT(viewport), child);
	CHECK(gtk_viewport_get_child(GTK_VIEWPORT(viewport)) == child);
	CHECK(gtk_viewport_get_scroll_to_focus(GTK_VIEWPORT(viewport)));
	gtk_viewport_set_scroll_to_focus(GTK_VIEWPORT(viewport), FALSE);
	CHECK(!gtk_viewport_get_scroll_to_focus(GTK_VIEWPORT(viewport)));
	gtk_viewport_set_scroll_to_focus(GTK_VIEWPORT(viewport), TRUE);

	int min, nat;
	gtk_widget_measure(viewport, GTK_ORIENTATION_HORIZONTAL, -1, &min, &nat, NULL, NULL);
	CHECK(min == 80 && nat == 80);
	gtk_widget_measure(viewport, GTK_ORIENTATION_VERTICAL, -1, &min, &nat, NULL, NULL);
	CHECK(min == 80 && nat == 80);
	gtk_widget_allocate(viewport, 40, 30, -1, NULL);

	GtkAdjustment *hadj = NULL, *vadj = NULL;
	g_object_get(viewport, "hadjustment", &hadj, "vadjustment", &vadj, NULL);
	CHECK(hadj != NULL && vadj != NULL);
	if (hadj && vadj) {
		CHECK(gtk_adjustment_get_upper(hadj) >= 80.0);
		CHECK(gtk_adjustment_get_page_size(hadj) == 40.0);
		CHECK(gtk_adjustment_get_upper(vadj) >= 80.0);
		CHECK(gtk_adjustment_get_page_size(vadj) == 30.0);
	}
	graphene_rect_t cb;
	CHECK(gtk_widget_compute_bounds(child, viewport, &cb));
	CHECK(cb.size.width >= 80.0f && cb.size.height >= 80.0f);

	/* Scrolling: re-allocating applies the adjustment offset. */
	if (hadj) {
		gtk_adjustment_set_value(hadj, 10);
		gtk_widget_allocate(viewport, 40, 30, -1, NULL);
		CHECK(gtk_widget_compute_bounds(child, viewport, &cb));
		CHECK(round_nearest(cb.origin.x) == -10);
	}
	if (hadj)
		g_object_unref(hadj);
	if (vadj)
		g_object_unref(vadj);

#ifdef DTK_WIDGETS_COMPAT_DTK
	GtkAdjustment *vh = gtk_viewport_get_hadjustment(GTK_VIEWPORT(viewport));
	GtkAdjustment *vv = gtk_viewport_get_vadjustment(GTK_VIEWPORT(viewport));
	CHECK(vh != NULL && vv != NULL);
#endif
	gtk_viewport_set_child(GTK_VIEWPORT(viewport), NULL);
	destroy_widget(viewport);
}

static void test_size_group(GdkTexture *texture)
{
	GtkSizeGroup *group = gtk_size_group_new(GTK_SIZE_GROUP_HORIZONTAL);
	CHECK(gtk_size_group_get_mode(group) == GTK_SIZE_GROUP_HORIZONTAL);
	GtkWidget *a = fixed_square(texture, 20);
	GtkWidget *b = fixed_square(texture, 60);
	gtk_size_group_add_widget(group, a);
	gtk_size_group_add_widget(group, b);
	GSList *widgets = gtk_size_group_get_widgets(group);
	CHECK(widgets != NULL);
	CHECK(g_slist_length(widgets) == 2);
	/* The list is owned by the size group (transfer none), as upstream. */
	int min, nat;
	gtk_widget_measure(a, GTK_ORIENTATION_HORIZONTAL, -1, &min, &nat, NULL, NULL);
	CHECK(min == 60 && nat == 60);
	gtk_widget_measure(b, GTK_ORIENTATION_HORIZONTAL, -1, &min, &nat, NULL, NULL);
	CHECK(min == 60 && nat == 60);
	gtk_widget_measure(a, GTK_ORIENTATION_VERTICAL, -1, &min, &nat, NULL, NULL);
	CHECK(min == 20 && nat == 20);
	gtk_size_group_set_mode(group, GTK_SIZE_GROUP_BOTH);
	CHECK(gtk_size_group_get_mode(group) == GTK_SIZE_GROUP_BOTH);
	gtk_widget_measure(a, GTK_ORIENTATION_VERTICAL, -1, &min, &nat, NULL, NULL);
	CHECK(min == 60 && nat == 60);
	gtk_size_group_set_mode(group, GTK_SIZE_GROUP_NONE);
	gtk_widget_measure(a, GTK_ORIENTATION_HORIZONTAL, -1, &min, &nat, NULL, NULL);
	CHECK(min == 20 && nat == 20);
	gtk_size_group_remove_widget(group, a);
	gtk_size_group_remove_widget(group, b);
	widgets = gtk_size_group_get_widgets(group);
	CHECK(widgets == NULL);
	g_object_unref(group);
	/* a/b were never parented and remain owned by this test. */
	destroy_widget(a);
	destroy_widget(b);
}

static void test_texture_paintable_image(void)
{
	GdkTexture *texture = compat_texture();
	if (!texture)
		return;
	CHECK(GDK_IS_PAINTABLE(texture));
	CHECK(gdk_texture_get_width(texture) == 2);
	CHECK(gdk_texture_get_height(texture) == 2);
	CHECK(gdk_paintable_get_intrinsic_width(GDK_PAINTABLE(texture)) == 2);
	CHECK(gdk_paintable_get_intrinsic_height(GDK_PAINTABLE(texture)) == 2);
	double ratio = gdk_paintable_get_intrinsic_aspect_ratio(GDK_PAINTABLE(texture));
	CHECK(fabs(ratio - 1.0) < 0.001);
	CHECK((gdk_paintable_get_flags(GDK_PAINTABLE(texture)) &
	       (GDK_PAINTABLE_STATIC_SIZE | GDK_PAINTABLE_STATIC_CONTENTS)) ==
	      (GDK_PAINTABLE_STATIC_SIZE | GDK_PAINTABLE_STATIC_CONTENTS));
	GdkPaintable *current = gdk_paintable_get_current_image(GDK_PAINTABLE(texture));
	CHECK(current != NULL);
	if (current)
		g_object_unref(current);
	(void)gdk_texture_get_format(texture);

	guint8 px[4] = { 10, 20, 30, 255 };
	GBytes *raw = g_bytes_new_static(px, sizeof(px));
	GdkTexture *mem = gdk_memory_texture_new(1, 1, GDK_MEMORY_R8G8B8A8_PREMULTIPLIED, raw, 4);
	CHECK(mem != NULL);
	if (mem) {
		CHECK(gdk_texture_get_width(mem) == 1 && gdk_texture_get_height(mem) == 1);
		CHECK(gdk_texture_get_format(mem) < GDK_MEMORY_N_FORMATS);
		g_object_unref(mem);
	}
	g_bytes_unref(raw);

	GdkPaintable *empty = gdk_paintable_new_empty(24, 12);
	CHECK(empty != NULL);
	CHECK(gdk_paintable_get_intrinsic_width(empty) == 24);
	CHECK(gdk_paintable_get_intrinsic_height(empty) == 12);
	g_object_unref(empty);

	GtkWidget *image = gtk_image_new_from_paintable(GDK_PAINTABLE(texture));
	CHECK(gtk_image_get_storage_type(GTK_IMAGE(image)) == GTK_IMAGE_PAINTABLE);
	CHECK(gtk_image_get_paintable(GTK_IMAGE(image)) == GDK_PAINTABLE(texture));
	CHECK(gtk_image_get_pixel_size(GTK_IMAGE(image)) == -1);
	gtk_image_set_pixel_size(GTK_IMAGE(image), 32);
	CHECK(gtk_image_get_pixel_size(GTK_IMAGE(image)) == 32);
	int min, nat;
	gtk_widget_measure(image, GTK_ORIENTATION_HORIZONTAL, -1, &min, &nat, NULL, NULL);
	CHECK(min == 32 && nat == 32);
	gtk_widget_measure(image, GTK_ORIENTATION_VERTICAL, -1, &min, &nat, NULL, NULL);
	CHECK(min == 32 && nat == 32);
	gtk_image_set_pixel_size(GTK_IMAGE(image), -1);
	gtk_widget_measure(image, GTK_ORIENTATION_HORIZONTAL, -1, &min, &nat, NULL, NULL);
	CHECK(min > 0 && nat >= min);

	gtk_image_set_from_icon_name(GTK_IMAGE(image), "folder");
	CHECK(gtk_image_get_storage_type(GTK_IMAGE(image)) == GTK_IMAGE_ICON_NAME);
	CHECK(g_strcmp0(gtk_image_get_icon_name(GTK_IMAGE(image)), "folder") == 0);
	gtk_image_set_icon_size(GTK_IMAGE(image), GTK_ICON_SIZE_LARGE);
	CHECK(gtk_image_get_icon_size(GTK_IMAGE(image)) == GTK_ICON_SIZE_LARGE);
	gtk_image_set_from_paintable(GTK_IMAGE(image), GDK_PAINTABLE(texture));
	CHECK(gtk_image_get_storage_type(GTK_IMAGE(image)) == GTK_IMAGE_PAINTABLE);
	gtk_image_clear(GTK_IMAGE(image));
	CHECK(gtk_image_get_storage_type(GTK_IMAGE(image)) == GTK_IMAGE_EMPTY);
	destroy_widget(image);

	/* File loading APIs (valid PNG temp file). */
	char path[256];
	snprintf(path, sizeof(path), "/tmp/dtk-compat-img-%d.png", (int)getpid());
	GError *error = NULL;
	g_file_set_contents(path, (const char *)compat_png, sizeof(compat_png), &error);
	if (error)
		g_error_free(error);
	GtkWidget *from_file = gtk_image_new_from_file(path);
	CHECK(gtk_image_get_storage_type(GTK_IMAGE(from_file)) != GTK_IMAGE_EMPTY);
	CHECK(gtk_image_get_paintable(GTK_IMAGE(from_file)) != NULL);
	GtkWidget *from_icon = gtk_image_new_from_icon_name("folder");
	CHECK(gtk_image_get_storage_type(GTK_IMAGE(from_icon)) == GTK_IMAGE_ICON_NAME);
	gtk_image_set_from_file(GTK_IMAGE(from_icon), path);
	CHECK(gtk_image_get_storage_type(GTK_IMAGE(from_icon)) != GTK_IMAGE_EMPTY);
	remove(path);
	destroy_widget(from_file);
	destroy_widget(from_icon);

	/* GskTextureNode. */
	graphene_rect_t bounds = GRAPHENE_RECT_INIT(1, 2, 30, 40);
	GskRenderNode *node = gsk_texture_node_new(texture, &bounds);
	CHECK(node != NULL);
	if (node) {
		CHECK(gsk_render_node_get_node_type(node) == GSK_TEXTURE_NODE);
		CHECK(gsk_texture_node_get_texture(node) == texture);
		graphene_rect_t out;
		gsk_render_node_get_bounds(node, &out);
		CHECK(fabsf(out.origin.x - 1.0f) < 0.001f &&
		      fabsf(out.origin.y - 2.0f) < 0.001f &&
		      fabsf(out.size.width - 30.0f) < 0.001f &&
		      fabsf(out.size.height - 40.0f) < 0.001f);
		gsk_render_node_unref(node);
	}
	g_object_unref(texture);
}

static void test_label_wrap_ellipsize(void)
{
	/* GTK4 GtkLabel wrap/ellipsize/max-width-chars source + behavior probe. */
	GtkWidget *label = gtk_label_new("alpha beta gamma delta epsilon");
	CHECK(!gtk_label_get_wrap(GTK_LABEL(label)));
	CHECK(gtk_label_get_wrap_mode(GTK_LABEL(label)) == PANGO_WRAP_WORD_CHAR);
	CHECK(gtk_label_get_ellipsize(GTK_LABEL(label)) == PANGO_ELLIPSIZE_NONE);
	CHECK(gtk_label_get_max_width_chars(GTK_LABEL(label)) == -1);

	int min0 = 0, nat0 = 0;
	gtk_widget_measure(label, GTK_ORIENTATION_HORIZONTAL, -1, &min0, &nat0, NULL, NULL);
	CHECK(nat0 > 0);

	gtk_label_set_wrap(GTK_LABEL(label), TRUE);
	gtk_label_set_wrap_mode(GTK_LABEL(label), PANGO_WRAP_WORD_CHAR);
	CHECK(gtk_label_get_wrap(GTK_LABEL(label)));
	CHECK(gtk_label_get_wrap_mode(GTK_LABEL(label)) == PANGO_WRAP_WORD_CHAR);
	int min1 = 0, nat1 = 0;
	gtk_widget_measure(label, GTK_ORIENTATION_HORIZONTAL, -1, &min1, &nat1, NULL, NULL);
	CHECK(min1 < nat1);

	int minh_nat = 0, nath_nat = 0, minh_narrow = 0, nath_narrow = 0;
	gtk_widget_measure(label, GTK_ORIENTATION_VERTICAL, -1, &minh_nat, &nath_nat,
			   NULL, NULL);
	gtk_widget_measure(label, GTK_ORIENTATION_VERTICAL, 40, &minh_narrow,
			   &nath_narrow, NULL, NULL);
	CHECK(nath_narrow > nath_nat);

	gtk_label_set_max_width_chars(GTK_LABEL(label), 8);
	CHECK(gtk_label_get_max_width_chars(GTK_LABEL(label)) == 8);
	int min2 = 0, nat2 = 0;
	gtk_widget_measure(label, GTK_ORIENTATION_HORIZONTAL, -1, &min2, &nat2, NULL, NULL);
	CHECK(nat2 <= nat1);

	/* Properties round-trip. */
	gint wm = 0, em = 0;
	gboolean wrap = FALSE;
	g_object_set(label, "wrap-mode", (gint)PANGO_WRAP_WORD, "wrap", FALSE, NULL);
	g_object_get(label, "wrap-mode", &wm, "wrap", &wrap, NULL);
	CHECK(wm == PANGO_WRAP_WORD && !wrap);
	g_object_set(label, "wrap", TRUE, "ellipsize", (gint)PANGO_ELLIPSIZE_END, NULL);
	g_object_get(label, "ellipsize", &em, "wrap", &wrap, NULL);
	CHECK(em == PANGO_ELLIPSIZE_END && wrap);
	CHECK(gtk_label_get_ellipsize(GTK_LABEL(label)) == PANGO_ELLIPSIZE_END);
	gtk_label_set_ellipsize(GTK_LABEL(label), PANGO_ELLIPSIZE_START);
	CHECK(gtk_label_get_ellipsize(GTK_LABEL(label)) == PANGO_ELLIPSIZE_START);
	destroy_widget(label);

	GtkWidget *ell = gtk_label_new("a very long label that cannot fit in a narrow width");
	gtk_label_set_ellipsize(GTK_LABEL(ell), PANGO_ELLIPSIZE_END);
	int emin = 0, enat = 0;
	gtk_widget_measure(ell, GTK_ORIENTATION_HORIZONTAL, -1, &emin, &enat, NULL, NULL);
	CHECK(emin < enat);
	destroy_widget(ell);
}

int main(void)
{
	if (!gtk_init_check())
		return 77; /* no display: meson reports SKIP */
	GdkTexture *texture = compat_texture();
	if (!texture)
		return 1;
	test_grid(texture);
	test_stack(texture);
	test_overlay(texture);
	test_revealer(texture);
	test_center_box(texture);
	test_frame(texture);
	test_viewport(texture);
	test_size_group(texture);
	g_object_unref(texture);
	test_label_wrap_ellipsize();
	test_texture_paintable_image();
	if (failures) {
		fprintf(stderr, "compat-widgets-layout: %d failure(s)\n", failures);
		return 1;
	}
	printf("compat-widgets-layout: all checks passed\n");
	return 0;
}
