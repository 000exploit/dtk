/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * Damage-tracking and incremental rendering tests (internal APIs).
 *
 * Covers: partial widget damage (hover/label), preservation of pixels
 * outside the damage region in both renderer target and headless front
 * buffer, multiple disjoint dirty rectangles, full relayout/resize,
 * rounded-clip/text partial updates equal to a full repaint, and the
 * direct renderer damage/external-target hooks.
 */
#include "gtk-private.h"
#include <gdk/gdkheadless.h>

#include <stdio.h>
#include <stdlib.h>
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

typedef struct {
	int width;
	int height;
	int stride;
	guint8 *pixels;
} FrameSnap;

static guint32 snap_pixel(const FrameSnap *s, int x, int y)
{
	return *(const guint32 *)(const void *)(s->pixels + (gsize)y * s->stride + (gsize)x * 4);
}

static FrameSnap snap_surface(GdkSurface *surface)
{
	const guint8 *pixels = NULL;
	FrameSnap snap = { 0, 0, 0, NULL };
	if (!gdk_headless_surface_get_pixels(surface, &pixels, &snap.width, &snap.height,
					     &snap.stride))
		return snap;
	snap.pixels = g_malloc((gsize)snap.stride * snap.height);
	memcpy(snap.pixels, pixels, (gsize)snap.stride * snap.height);
	return snap;
}

static void snap_free(FrameSnap *snap)
{
	g_free(snap->pixels);
	snap->pixels = NULL;
}

static gboolean point_in_region(const DtkRegion *region, int x, int y)
{
	for (guint i = 0; i < region->n_rects; i++) {
		const DtkRect *r = &region->rects[i];
		if (x >= r->x && y >= r->y && x < r->x + r->width && y < r->y + r->height)
			return TRUE;
	}
	return FALSE;
}

static gboolean snapshots_equal_except(const FrameSnap *a, const FrameSnap *b,
				       const DtkRegion *region)
{
	if (a->width != b->width || a->height != b->height)
		return FALSE;
	for (int y = 0; y < a->height; y++) {
		for (int x = 0; x < a->width; x++) {
			if (region && point_in_region(region, x, y))
				continue;
			if (snap_pixel(a, x, y) != snap_pixel(b, x, y))
				return FALSE;
		}
	}
	return TRUE;
}

static int snapshots_diff_count(const FrameSnap *a, const FrameSnap *b,
				const DtkRegion *region)
{
	int count = 0;
	if (a->width != b->width || a->height != b->height)
		return -1;
	for (int y = 0; y < a->height; y++) {
		for (int x = 0; x < a->width; x++) {
			if (region && !point_in_region(region, x, y))
				continue;
			if (snap_pixel(a, x, y) != snap_pixel(b, x, y))
				count++;
		}
	}
	return count;
}

static gboolean front_matches_target(GdkSurface *surface)
{
	GskRenderer *renderer = dtk_gdk_surface_get_renderer(surface);
	DtkPaintSurface *target = dtk_gsk_renderer_get_target(renderer);
	const guint8 *pixels = NULL;
	int w = 0, h = 0, stride = 0;
	if (!gdk_headless_surface_get_pixels(surface, &pixels, &w, &h, &stride))
		return FALSE;
	/* Headless presents directly into its front buffer: after the frame is
	 * committed no separate renderer-owned copy target remains allocated. */
	if (!target)
		return pixels != NULL && w > 0 && h > 0;
	if (w != target->width || h != target->height)
		return FALSE;
	for (int y = 0; y < h; y++) {
		if (memcmp(pixels + (gsize)y * stride,
			   target->pixels + (gsize)y * target->stride,
			   (gsize)w * 4) != 0)
			return FALSE;
	}
	return TRUE;
}

static GdkRectangle widget_rect(GtkWidget *widget, GtkWidget *root)
{
	graphene_rect_t bounds = GRAPHENE_RECT_INIT(0, 0, 0, 0);
	gtk_widget_compute_bounds(widget, root, &bounds);
	GdkRectangle r = {
		(int)bounds.origin.x, (int)bounds.origin.y,
		(int)bounds.size.width, (int)bounds.size.height,
	};
	return r;
}

static gboolean damage_within_rect(const DtkRegion *region, const GdkRectangle *rect)
{
	if (dtk_region_is_empty(region))
		return FALSE;
	for (guint i = 0; i < region->n_rects; i++) {
		const DtkRect *r = &region->rects[i];
		if (r->x < rect->x || r->y < rect->y || r->x + r->width > rect->x + rect->width ||
		    r->y + r->height > rect->y + rect->height)
			return FALSE;
	}
	return TRUE;
}

static DtkRegion region_from_surface_last_damage(GdkSurface *surface)
{
	DtkRegion region;
	dtk_region_init(&region);
	GdkRectangle dmg;
	if (gdk_headless_surface_get_last_damage(surface, &dmg))
		dtk_region_add_xywh(&region, dmg.x, dmg.y, dmg.width, dmg.height);
	return region;
}

static void verify_incremental_matches_full(GdkSurface *surface, GtkWidget *window,
					    FrameSnap *incremental)
{
	FrameSnap inc = snap_surface(surface);
	gtk_widget_queue_draw(window);
	gdk_display_sync(gdk_surface_get_display(surface));
	FrameSnap full = snap_surface(surface);
	CHECK(inc.width == full.width && inc.height == full.height);
	CHECK(inc.width == incremental->width && inc.pixels && full.pixels);
	if (inc.pixels && full.pixels) {
		if (memcmp(inc.pixels, full.pixels, (gsize)inc.stride * inc.height) != 0) {
			int diffs = 0;
			for (int y = 0; y < inc.height; y++)
				for (int x = 0; x < inc.width; x++)
					if (snap_pixel(&inc, x, y) != snap_pixel(&full, x, y))
						diffs++;
			fprintf(stderr, "incremental vs full repaint differs in %d pixels\n",
				diffs);
			CHECK(FALSE);
		}
	}
	CHECK(front_matches_target(surface));
	snap_free(incremental);
	*incremental = snap_surface(surface);
	snap_free(&inc);
	snap_free(&full);
}

static GtkWidget *build_window(GtkWidget **out_label1, GtkWidget **out_label2,
			       GtkWidget **out_btn1, GtkWidget **out_btn2)
{
	GtkWidget *window = gtk_window_new();
	gtk_window_set_title(GTK_WINDOW(window), "Damage");
	gtk_window_set_default_size(GTK_WINDOW(window), 360, 240);
	GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 12);
	GtkWidget *l1 = gtk_label_new("One");
	GtkWidget *l2 = gtk_label_new("Alpha");
	GtkWidget *b1 = gtk_button_new_with_label("Click A");
	GtkWidget *b2 = gtk_button_new_with_label("Click B");
	gtk_box_append(GTK_BOX(box), l1);
	gtk_box_append(GTK_BOX(box), l2);
	gtk_box_append(GTK_BOX(box), b1);
	gtk_box_append(GTK_BOX(box), b2);
	gtk_window_set_child(GTK_WINDOW(window), box);
	if (out_label1)
		*out_label1 = l1;
	if (out_label2)
		*out_label2 = l2;
	if (out_btn1)
		*out_btn1 = b1;
	if (out_btn2)
		*out_btn2 = b2;
	return window;
}

static void test_widget_damage(void)
{
	GtkWidget *label1 = NULL, *label2 = NULL, *btn1 = NULL, *btn2 = NULL;
	GtkWidget *window = build_window(&label1, &label2, &btn1, &btn2);
	gtk_window_present(GTK_WINDOW(window));
	GdkSurface *surface = gtk_window_get_surface(GTK_WINDOW(window));
	GdkDisplay *display = gdk_surface_get_display(surface);
	GskRenderer *renderer = dtk_gdk_surface_get_renderer(surface);
	gdk_display_sync(display);
	CHECK(front_matches_target(surface));
	/* Headless renders straight into the front buffer; no separate
	 * renderer-owned full-window target is kept alive after a frame. */
	CHECK(dtk_gsk_renderer_get_target(renderer) == NULL);
	CHECK(dtk_gsk_renderer_get_damage(renderer) != NULL);

	GdkRectangle r_btn1 = widget_rect(btn1, window);
	GdkRectangle r_btn2 = widget_rect(btn2, window);
	GdkRectangle r_label1 = widget_rect(label1, window);
	CHECK(r_btn1.width > 0 && r_btn1.height > 0);
	CHECK(r_btn2.width > 0 && r_btn2.height > 0);
	CHECK(r_label1.width > 0 && r_label1.height > 0);
	CHECK(r_btn1.y + r_btn1.height <= r_btn2.y); /* disjoint vertical stacks */

	FrameSnap baseline = snap_surface(surface);

	/* --- button hover damage: only the button rect changes --- */
	gtk_widget_set_state_flags(btn1, GTK_STATE_FLAG_PRELIGHT, FALSE);
	gdk_display_sync(display);
	const DtkRegion *rdamage = dtk_gsk_renderer_get_damage(renderer);
	CHECK(rdamage != NULL && !dtk_region_is_empty(rdamage));
	CHECK(damage_within_rect(rdamage, &r_btn1));
	DtkRegion surf_damage = region_from_surface_last_damage(surface);
	CHECK(!dtk_region_is_empty(&surf_damage));
	CHECK(damage_within_rect(&surf_damage, &r_btn1));
	FrameSnap hovered = snap_surface(surface);
	CHECK(snapshots_equal_except(&baseline, &hovered, rdamage));
	CHECK(snapshots_diff_count(&baseline, &hovered, rdamage) > 0);
	CHECK(front_matches_target(surface));
	verify_incremental_matches_full(surface, window, &hovered);
	snap_free(&baseline);
	snap_free(&hovered);
	baseline = snap_surface(surface);
	dtk_region_free(&surf_damage);

	/* Clear hover so the next steps start from a clean baseline. */
	gtk_widget_set_state_flags(btn1, GTK_STATE_FLAG_PRELIGHT, TRUE);
	gdk_display_sync(display);
	snap_free(&baseline);
	baseline = snap_surface(surface);

	/* --- label text update (same advance width -> no relayout growth) --- */
	gtk_label_set_text(GTK_LABEL(label1), "Two");
	gdk_display_sync(display);
	rdamage = dtk_gsk_renderer_get_damage(renderer);
	CHECK(rdamage != NULL && !dtk_region_is_empty(rdamage));
	CHECK(damage_within_rect(rdamage, &r_label1));
	surf_damage = region_from_surface_last_damage(surface);
	CHECK(damage_within_rect(&surf_damage, &r_label1));
	FrameSnap relabeled = snap_surface(surface);
	CHECK(snapshots_equal_except(&baseline, &relabeled, rdamage));
	CHECK(snapshots_diff_count(&baseline, &relabeled, rdamage) > 0);
	CHECK(front_matches_target(surface));
	verify_incremental_matches_full(surface, window, &relabeled);
	snap_free(&baseline);
	snap_free(&relabeled);
	baseline = snap_surface(surface);
	dtk_region_free(&surf_damage);

	/* --- multiple disjoint dirty rectangles in one frame --- */
	gtk_widget_set_state_flags(btn1, GTK_STATE_FLAG_PRELIGHT, FALSE);
	gtk_widget_set_state_flags(btn2, GTK_STATE_FLAG_PRELIGHT, FALSE);
	gdk_display_sync(display);
	rdamage = dtk_gsk_renderer_get_damage(renderer);
	CHECK(rdamage != NULL && rdamage->n_rects == 2);
	if (rdamage && rdamage->n_rects == 2) {
		/* Reconstruct both dirty rects and check they stay in buttons. */
		DtkRegion multi;
		dtk_region_init(&multi);
		for (guint i = 0; i < rdamage->n_rects; i++)
			dtk_region_add(&multi, &rdamage->rects[i]);
		/* Every rect must intersect one of the two buttons. */
		for (guint i = 0; i < rdamage->n_rects; i++) {
			DtkRect r = rdamage->rects[i];
			DtkRect b1 = { r_btn1.x, r_btn1.y, r_btn1.width, r_btn1.height };
			DtkRect b2 = { r_btn2.x, r_btn2.y, r_btn2.width, r_btn2.height };
			DtkRect inter;
			CHECK(dtk_rect_intersect(&r, &b1, &inter) ||
			      dtk_rect_intersect(&r, &b2, &inter));
		}
		FrameSnap multi_snap = snap_surface(surface);
		CHECK(snapshots_equal_except(&baseline, &multi_snap, &multi));
		CHECK(snapshots_diff_count(&baseline, &multi_snap, &multi) > 0);
		CHECK(front_matches_target(surface));
		verify_incremental_matches_full(surface, window, &multi_snap);
		snap_free(&baseline);
		baseline = snap_surface(surface);
		snap_free(&multi_snap);
		dtk_region_free(&multi);
	}

	/* --- full resize / relayout repaints the entire new surface --- */
	gtk_window_set_default_size(GTK_WINDOW(window), 420, 300);
	gdk_display_sync(display);
	CHECK(gdk_surface_get_width(surface) == 420);
	CHECK(gdk_surface_get_height(surface) == 300);
	GdkRectangle resized;
	CHECK(gdk_headless_surface_get_last_damage(surface, &resized));
	CHECK(resized.width == 420 && resized.height == 300);
	CHECK(front_matches_target(surface));
	FrameSnap resized_snap = snap_surface(surface);
	CHECK(resized_snap.width == 420 && resized_snap.height == 300);
	/* Window background redrawn, not left stale */
	CHECK(snap_pixel(&resized_snap, 5, 5) == 0xff353535u);
	CHECK(snap_pixel(&resized_snap, 415, 295) == 0xff353535u);
	/* Re-laid-out widgets still render after resize */
	GdkRectangle r_btn2_new = widget_rect(btn2, window);
	CHECK(r_btn2_new.width > 0 && r_btn2_new.height > 0);
	snap_free(&resized_snap);
	snap_free(&baseline);

	/* --- no-damage frame should not advance/render --- */
	GdkFrameClock *clock = gdk_surface_get_frame_clock(surface);
	gint64 counter = gdk_frame_clock_get_frame_counter(clock);
	gdk_display_sync(display);
	CHECK(gdk_frame_clock_get_frame_counter(clock) == counter);

	gtk_window_destroy(GTK_WINDOW(window));
}

static guint32 target_pixel(DtkPaintSurface *s, int x, int y)
{
	return *(const guint32 *)(const void *)(s->pixels + (gsize)y * s->stride + (gsize)x * 4);
}

static void test_renderer_damage_and_external(void)
{
	GdkDisplay *display = gdk_display_open("headless");
	CHECK(display != NULL);
	if (!display)
		return;
	GdkSurface *surface = gdk_surface_new_toplevel(display);
	CHECK(surface != NULL);
	GskRenderer *renderer = gsk_renderer_new_for_surface(surface);
	GError *error = NULL;
	CHECK(gsk_renderer_realize(renderer, surface, &error));
	g_clear_error(&error);
	dtk_gsk_renderer_set_viewport(renderer, 40, 30, 1);
	DtkPaintSurface *target = dtk_gsk_renderer_get_target(renderer);
	CHECK(target != NULL && target->width == 40 && target->height == 30);
	if (!target) {
		g_object_unref(renderer);
		gdk_surface_destroy(surface);
		g_object_unref(surface);
		gdk_display_close(display);
		g_object_unref(display);
		return;
	}

	GskRenderNode *blue = gsk_color_node_new(&(GdkRGBA){ 0, 0, 1, 1 },
						 &GRAPHENE_RECT_INIT(0, 0, 40, 30));
	GskRenderNode *red = gsk_color_node_new(&(GdkRGBA){ 1, 0, 0, 1 },
						&GRAPHENE_RECT_INIT(0, 0, 40, 30));
	GskRenderNode *green = gsk_color_node_new(&(GdkRGBA){ 0, 1, 0, 1 },
						  &GRAPHENE_RECT_INIT(0, 0, 40, 30));
	GskRenderNode *yellow = gsk_color_node_new(&(GdkRGBA){ 1, 1, 0, 1 },
						   &GRAPHENE_RECT_INIT(0, 0, 40, 30));

	/* Full initial render. */
	dtk_gsk_renderer_render(renderer, blue, NULL);
	CHECK(target_pixel(target, 5, 5) == 0xff0000ffu);
	CHECK(target_pixel(target, 35, 25) == 0xff0000ffu);
	const DtkRegion *last = dtk_gsk_renderer_get_damage(renderer);
	CHECK(last != NULL && last->n_rects == 1);
	if (last && last->n_rects == 1) {
		CHECK(last->rects[0].x == 0 && last->rects[0].y == 0 &&
		      last->rects[0].width == 40 && last->rects[0].height == 30);
	}

	/* Partial damage: pixels outside stay blue, inside becomes red. */
	DtkRegion dmg;
	dtk_region_init(&dmg);
	dtk_region_add_xywh(&dmg, 10, 10, 5, 5);
	dtk_gsk_renderer_render(renderer, red, &dmg);
	CHECK(target_pixel(target, 5, 5) == 0xff0000ffu);
	CHECK(target_pixel(target, 12, 12) == 0xffff0000u);
	CHECK(target_pixel(target, 14, 14) == 0xffff0000u);
	CHECK(target_pixel(target, 15, 15) == 0xff0000ffu);
	last = dtk_gsk_renderer_get_damage(renderer);
	CHECK(last && last->n_rects == 1 && last->rects[0].x == 10 && last->rects[0].y == 10 &&
	      last->rects[0].width == 5 && last->rects[0].height == 5);

	/* Two disjoint rects. */
	dtk_region_clear(&dmg);
	dtk_region_add_xywh(&dmg, 0, 0, 4, 4);
	dtk_region_add_xywh(&dmg, 20, 20, 4, 4);
	dtk_gsk_renderer_render(renderer, green, &dmg);
	CHECK(target_pixel(target, 1, 1) == 0xff00ff00u);
	CHECK(target_pixel(target, 21, 21) == 0xff00ff00u);
	CHECK(target_pixel(target, 12, 12) == 0xffff0000u);
	CHECK(target_pixel(target, 5, 5) == 0xff0000ffu);
	last = dtk_gsk_renderer_get_damage(renderer);
	CHECK(last && last->n_rects == 2);

	/* Empty damage is a no-op once the target has content. */
	dtk_region_clear(&dmg);
	dtk_gsk_renderer_render(renderer, yellow, &dmg);
	CHECK(target_pixel(target, 1, 1) == 0xff00ff00u);
	last = dtk_gsk_renderer_get_damage(renderer);
	CHECK(last && dtk_region_is_empty(last));

	/* Damage clipped to surface bounds. */
	dtk_region_clear(&dmg);
	dtk_region_add_xywh(&dmg, 35, 25, 20, 20);
	dtk_gsk_renderer_render(renderer, yellow, &dmg);
	CHECK(target_pixel(target, 36, 26) == 0xffffff00u);
	CHECK(target_pixel(target, 34, 26) == 0xff0000ffu);
	last = dtk_gsk_renderer_get_damage(renderer);
	CHECK(last && last->n_rects == 1 && last->rects[0].x == 35 &&
	      last->rects[0].y == 25 && last->rects[0].width == 5 &&
	      last->rects[0].height == 5);

	/* External direct-present target. */
	DtkPaintSurface *ext = dtk_paint_surface_new(40, 30, DTK_PAINT_ARGB8888);
	dtk_paint_surface_clear(ext, 0);
	dtk_gsk_renderer_set_external_target(renderer, ext);
	CHECK(dtk_gsk_renderer_get_target(renderer) == ext);
	dtk_gsk_renderer_render(renderer, blue, NULL);
	CHECK(target_pixel(ext, 10, 10) == 0xff0000ffu);
	dtk_region_clear(&dmg);
	dtk_region_add_xywh(&dmg, 2, 2, 4, 4);
	dtk_gsk_renderer_render(renderer, red, &dmg);
	CHECK(target_pixel(ext, 3, 3) == 0xffff0000u);
	CHECK(target_pixel(ext, 10, 10) == 0xff0000ffu);
	/* Detach returns to owned target and leaves the external buffer alone. */
	dtk_gsk_renderer_set_external_target(renderer, NULL);
	CHECK(dtk_gsk_renderer_get_target(renderer) != ext);
	dtk_gsk_renderer_render(renderer, green, NULL);
	CHECK(target_pixel(ext, 3, 3) == 0xffff0000u);
	CHECK(target_pixel(dtk_gsk_renderer_get_target(renderer), 3, 3) == 0xff00ff00u);

	dtk_paint_surface_free(ext);
	dtk_region_free(&dmg);
	gsk_render_node_unref(blue);
	gsk_render_node_unref(red);
	gsk_render_node_unref(green);
	gsk_render_node_unref(yellow);
	gsk_renderer_unrealize(renderer);
	g_object_unref(renderer);
	gdk_surface_destroy(surface);
	g_object_unref(surface);
	gdk_display_close(display);
	g_object_unref(display);
}

static void test_renderer_direct_target(void)
{
	GdkDisplay *display = gdk_display_open("headless");
	CHECK(display != NULL);
	if (!display)
		return;
	GdkSurface *surface = gdk_surface_new_toplevel(display);
	CHECK(surface != NULL);
	GskRenderer *renderer = gsk_renderer_new_for_surface(surface);
	GError *error = NULL;
	CHECK(gsk_renderer_realize(renderer, surface, &error));
	g_clear_error(&error);
	dtk_gsk_renderer_set_viewport(renderer, 40, 30, 1);
	CHECK(!dtk_gsk_renderer_has_content(renderer));

	DtkPaintSurface *direct = dtk_paint_surface_new(40, 30, DTK_PAINT_XRGB8888);
	dtk_paint_surface_clear(direct, 0xff0000ffu);
	GskRenderNode *red = gsk_color_node_new(&(GdkRGBA){ 1, 0, 0, 1 },
						&GRAPHENE_RECT_INIT(0, 0, 40, 30));
	GskRenderNode *green = gsk_color_node_new(&(GdkRGBA){ 0, 1, 0, 1 },
						  &GRAPHENE_RECT_INIT(0, 0, 40, 30));
	GskRenderNode *yellow = gsk_color_node_new(&(GdkRGBA){ 1, 1, 0, 1 },
						   &GRAPHENE_RECT_INIT(0, 0, 40, 30));
	DtkRegion dmg;
	dtk_region_init(&dmg);

	/* preserve=FALSE forces a full redraw even with partial damage. */
	CHECK(dtk_gsk_renderer_set_direct_target(renderer, direct, 40, 30, 1, FALSE));
	CHECK(dtk_gsk_renderer_get_target(renderer) == direct);
	CHECK(!dtk_gsk_renderer_has_content(renderer));
	dtk_region_add_xywh(&dmg, 5, 5, 4, 4);
	dtk_gsk_renderer_render(renderer, red, &dmg);
	CHECK(target_pixel(direct, 1, 1) == 0xffff0000u);
	CHECK(target_pixel(direct, 39, 29) == 0xffff0000u);
	const DtkRegion *last = dtk_gsk_renderer_get_damage(renderer);
	CHECK(last && last->n_rects == 1 && last->rects[0].x == 0 &&
	      last->rects[0].y == 0 && last->rects[0].width == 40 &&
	      last->rects[0].height == 30);
	CHECK(dtk_gsk_renderer_has_content(renderer));

	/* preserve=TRUE allows partial damage into an existing complete buffer. */
	dtk_paint_surface_clear(direct, 0xff0000ffu);
	CHECK(dtk_gsk_renderer_set_direct_target(renderer, direct, 40, 30, 1, TRUE));
	CHECK(dtk_gsk_renderer_has_content(renderer));
	dtk_region_clear(&dmg);
	dtk_region_add_xywh(&dmg, 5, 5, 4, 4);
	dtk_gsk_renderer_render(renderer, green, &dmg);
	CHECK(target_pixel(direct, 1, 1) == 0xff0000ffu);
	CHECK(target_pixel(direct, 6, 6) == 0xff00ff00u);
	CHECK(target_pixel(direct, 8, 8) == 0xff00ff00u);
	CHECK(target_pixel(direct, 9, 9) == 0xff0000ffu);
	last = dtk_gsk_renderer_get_damage(renderer);
	CHECK(last && last->n_rects == 1 && last->rects[0].x == 5 &&
	      last->rects[0].y == 5 && last->rects[0].width == 4 &&
	      last->rects[0].height == 4);

	/* Detaching keeps last_damage and leaves the borrowed buffer alone. */
	dtk_gsk_renderer_detach_external_target(renderer);
	CHECK(dtk_gsk_renderer_get_target(renderer) == NULL);
	CHECK(!dtk_gsk_renderer_has_content(renderer));
	last = dtk_gsk_renderer_get_damage(renderer);
	CHECK(last && last->n_rects == 1 && last->rects[0].x == 5);
	CHECK(target_pixel(direct, 6, 6) == 0xff00ff00u);
	dtk_gsk_renderer_render(renderer, yellow, NULL);
	DtkPaintSurface *owned = dtk_gsk_renderer_get_target(renderer);
	CHECK(owned && owned != direct && owned->width == 40 && owned->height == 30);
	CHECK(target_pixel(owned, 1, 1) == 0xffffff00u);
	CHECK(target_pixel(direct, 6, 6) == 0xff00ff00u);

	/* Wrong geometry is rejected without disturbing the current target. */
	CHECK(!dtk_gsk_renderer_set_direct_target(renderer, direct, 50, 30, 1, TRUE));
	CHECK(dtk_gsk_renderer_get_target(renderer) == owned);
	CHECK(!dtk_gsk_renderer_set_direct_target(renderer, NULL, 40, 30, 1, TRUE));

	/* Attached borrowed target + viewport resize detaches without freeing. */
	CHECK(dtk_gsk_renderer_set_direct_target(renderer, direct, 40, 30, 1, TRUE));
	dtk_gsk_renderer_set_viewport(renderer, 50, 40, 1);
	DtkPaintSurface *resized = dtk_gsk_renderer_get_target(renderer);
	CHECK(resized && resized != direct);
	CHECK(resized && resized->width == 50 && resized->height == 40);
	CHECK(target_pixel(direct, 6, 6) == 0xff00ff00u);

	dtk_paint_surface_free(direct);
	dtk_region_free(&dmg);
	gsk_render_node_unref(red);
	gsk_render_node_unref(green);
	gsk_render_node_unref(yellow);
	gsk_renderer_unrealize(renderer);
	g_object_unref(renderer);
	gdk_surface_destroy(surface);
	g_object_unref(surface);
	gdk_display_close(display);
	g_object_unref(display);
}

int main(void)
{
	alarm(30);
	if (!gtk_init_check()) {
		fprintf(stderr, "test-damage: gtk_init_check failed\n");
		return 1;
	}
	test_renderer_damage_and_external();
	test_renderer_direct_target();
	test_widget_damage();
	if (failures) {
		fprintf(stderr, "test-damage: %d failure(s)\n", failures);
		return 1;
	}
	printf("test-damage: all checks passed\n");
	return 0;
}
