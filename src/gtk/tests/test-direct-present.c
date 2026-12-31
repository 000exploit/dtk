/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * Direct-presentation tests (internal APIs) using a mock double-buffered
 * GDK backend that behaves like wl_shm/DRM: each frame acquires the back
 * buffer, optionally synchronizes the previous frame's damage from the
 * latest complete buffer, renders directly into it, and commits without a
 * target->front copy.  Also exercises preserve=FALSE full-direct frames,
 * acquire failure/EAGAIN fallback with deferred present replay, bad target
 * geometry cancellation, commit failure fallback, and resize/reconfigure.
 *
 * The test lives in its own binary because it registers and selects the
 * "directtest" backend as the default GDK display instead of headless.
 */
#include "gtk-private.h"
#include "gdk-private.h"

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

typedef enum {
	MOCK_SYNC = 0, /* sync previous damage from latest complete buffer */
	MOCK_FULL_DIRECT, /* leave recycled buffer stale; caller must full render */
} MockMode;

typedef struct {
	GdkSurface *surface;
	DtkPaintSurface *buf[2];
	DtkPaintSurface bad_target; /* borrowed wrapper with wrong dimensions */
	int last; /* last presented buffer index, -1 if none */
	int acquired; /* active acquired buffer index */
	gboolean active;
	gboolean preserve;
	DtkRegion last_damage;
	DtkRegion pending_damage;
	gboolean pending_present;
	guint fallback_frames;
} MockSurface;

typedef struct {
	MockMode mode;
	gboolean acquire_fail;
	gboolean defer_present;
	gboolean bad_dims;
	gboolean fail_commit_next;
	gboolean hold_present; /* keep pending present until flush */
	guint acquire_calls;
	guint cancels;
	guint fallback_frames;
	guint deferred_replays;
	guint fail_commits;
	guint direct_frames;
	guint direct_preserve_frames;
	guint direct_full_frames;
	guint sync_copies;
	guint64 sync_pixels;
	guint resizes;
	guint last_damage_rects;
} MockStats;

static MockStats mock;

static void mock_reset(void)
{
	memset(&mock, 0, sizeof(mock));
	mock.mode = MOCK_SYNC;
}

static MockSurface *ms_from_surface(GdkSurface *surface)
{
	return surface ? surface->backend_data : NULL;
}

static int mock_next_index(MockSurface *ms)
{
	return ms->last == 0 ? 1 : 0;
}

static void mock_copy_region(DtkPaintSurface *dst, const DtkPaintSurface *src,
			     const DtkRegion *region)
{
	if (!dst || !src || !region)
		return;
	DtkRect bounds = { 0, 0, dtk_min_int(dst->width, src->width),
			   dtk_min_int(dst->height, src->height) };
	guint64 pixels = 0;

	for (guint i = 0; i < region->n_rects; i++) {
		DtkRect r;

		if (!dtk_rect_intersect(&region->rects[i], &bounds, &r))
			continue;
		dtk_paint_surface_copy(dst, src, &r);
		pixels += (guint64)r.width * (guint64)r.height;
	}
	if (region->n_rects > 0)
		mock.sync_copies++;
	mock.sync_pixels += pixels;
}

static void mock_set_last_damage(MockSurface *ms, const DtkRegion *damage,
				 int width, int height)
{
	dtk_region_clear(&ms->last_damage);
	mock.last_damage_rects = 0;
	if (width <= 0 || height <= 0)
		return;
	DtkRect bounds = { 0, 0, width, height };
	if (damage) {
		for (guint i = 0; i < damage->n_rects; i++) {
			DtkRect clipped;

			if (dtk_rect_intersect(&damage->rects[i], &bounds, &clipped))
				dtk_region_add(&ms->last_damage, &clipped);
		}
	}
	if (dtk_region_is_empty(&ms->last_damage))
		dtk_region_add(&ms->last_damage, &bounds);
	mock.last_damage_rects = ms->last_damage.n_rects;
}

static void mock_add_pending(MockSurface *ms, const DtkRegion *damage)
{
	if (!ms->surface)
		return;
	int w = ms->surface->width;
	int h = ms->surface->height;
	DtkRect bounds = { 0, 0, w, h };
	if (damage) {
		for (guint i = 0; i < damage->n_rects; i++) {
			DtkRect clipped;
			if (dtk_rect_intersect(&damage->rects[i], &bounds, &clipped))
				dtk_region_add(&ms->pending_damage, &clipped);
		}
	}
	if (dtk_region_is_empty(&ms->pending_damage) && w > 0 && h > 0)
		dtk_region_add(&ms->pending_damage, &bounds);
}

static gboolean mock_publish_fallback(MockSurface *ms, const DtkRegion *damage)
{
	if (!ms || !ms->surface)
		return FALSE;
	GskRenderer *renderer = dtk_gdk_surface_get_renderer(ms->surface);
	DtkPaintSurface *target = dtk_gsk_renderer_get_target(renderer);
	if (!target || !target->pixels)
		return FALSE;
	int idx = mock_next_index(ms);
	if (!ms->buf[idx])
		return FALSE;
	/* Fallback present copies the complete renderer target into the back
	 * buffer, like the old Wayland/DRM copy path. */
	dtk_paint_surface_copy(ms->buf[idx], target, NULL);
	ms->last = idx;
	mock_set_last_damage(ms, damage, ms->buf[idx]->width, ms->buf[idx]->height);
	ms->fallback_frames++;
	mock.fallback_frames++;
	return TRUE;
}

static void mock_replay_deferred(MockSurface *ms)
{
	if (!ms || !ms->pending_present)
		return;
	DtkRegion damage;
	dtk_region_init(&damage);
	dtk_region_union(&damage, &ms->pending_damage);
	if (mock_publish_fallback(ms, &damage)) {
		ms->pending_present = FALSE;
		dtk_region_clear(&ms->pending_damage);
		mock.deferred_replays++;
	}
	dtk_region_free(&damage);
}

static gboolean mock_probe(GError **error)
{
	(void)error;
	return TRUE;
}

static gboolean mock_display_open(GdkDisplay *display, const char *name, GError **error)
{
	(void)display;
	(void)name;
	(void)error;
	return TRUE;
}

static void mock_display_close(GdkDisplay *display)
{
	(void)display;
}

static void mock_flush_display(GdkDisplay *display)
{
	if (!display)
		return;
	for (GList *l = display->surfaces; l; l = l->next) {
		GdkSurface *surface = l->data;
		MockSurface *ms = ms_from_surface(surface);
		if (ms && ms->pending_present)
			mock_replay_deferred(ms);
	}
}

static gboolean mock_surface_create(GdkSurface *surface, GError **error)
{
	(void)error;
	MockSurface *ms = g_new0(MockSurface, 1);
	ms->surface = surface;
	ms->last = -1;
	ms->acquired = -1;
	dtk_region_init(&ms->last_damage);
	dtk_region_init(&ms->pending_damage);
	for (int i = 0; i < 2; i++) {
		ms->buf[i] = dtk_paint_surface_new(surface->width, surface->height,
						   DTK_PAINT_XRGB8888);
		dtk_paint_surface_clear(ms->buf[i], 0xff000000u);
	}
	surface->backend_data = ms;
	return TRUE;
}

static void mock_surface_destroy(GdkSurface *surface)
{
	MockSurface *ms = ms_from_surface(surface);
	if (!ms)
		return;
	for (int i = 0; i < 2; i++)
		dtk_paint_surface_free(ms->buf[i]);
	dtk_region_free(&ms->last_damage);
	dtk_region_free(&ms->pending_damage);
	surface->backend_data = NULL;
	g_free(ms);
}

static void mock_surface_show(GdkSurface *surface)
{
	(void)surface;
}

static void mock_surface_hide(GdkSurface *surface)
{
	(void)surface;
}

static gboolean mock_surface_resize(GdkSurface *surface, int width, int height)
{
	MockSurface *ms = ms_from_surface(surface);
	if (!ms)
		return FALSE;
	for (int i = 0; i < 2; i++) {
		dtk_paint_surface_free(ms->buf[i]);
		ms->buf[i] = dtk_paint_surface_new(width, height, DTK_PAINT_XRGB8888);
		dtk_paint_surface_clear(ms->buf[i], 0xff000000u);
	}
	ms->last = -1;
	ms->acquired = -1;
	ms->active = FALSE;
	ms->pending_present = FALSE;
	dtk_region_clear(&ms->last_damage);
	dtk_region_clear(&ms->pending_damage);
	mock.resizes++;
	return TRUE;
}

static void mock_surface_set_title(GdkSurface *surface, const char *title)
{
	(void)surface;
	(void)title;
}

static DtkPaintSurface *mock_surface_acquire_direct(GdkSurface *surface, int width,
						    int height, int scale,
						    gboolean *out_preserve)
{
	if (out_preserve)
		*out_preserve = FALSE;
	mock.acquire_calls++;
	MockSurface *ms = ms_from_surface(surface);
	if (!ms || mock.acquire_fail || scale != 1 || ms->active)
		return NULL;
	int idx = mock_next_index(ms);
	if (mock.bad_dims) {
		/* Borrowed wrapper whose dimensions do not match the viewport;
		 * GtkWindow must reject it, cancel, and fall back. */
		ms->bad_target.width = width > 1 ? width - 1 : 1;
		ms->bad_target.height = height;
		ms->bad_target.stride = ms->bad_target.width * 4;
		ms->bad_target.pixels = ms->buf[idx]->pixels;
		ms->bad_target.format = DTK_PAINT_XRGB8888;
		ms->active = TRUE;
		ms->acquired = idx;
		return &ms->bad_target;
	}
	if (!ms->buf[idx] || ms->buf[idx]->width != width ||
	    ms->buf[idx]->height != height)
		return NULL;
	gboolean preserve = FALSE;
	if (mock.mode == MOCK_SYNC && ms->last >= 0 && ms->buf[ms->last]) {
		if (ms->last == idx) {
			preserve = TRUE;
		} else {
			mock_copy_region(ms->buf[idx], ms->buf[ms->last],
					 &ms->last_damage);
			preserve = TRUE;
		}
	}
	ms->active = TRUE;
	ms->acquired = idx;
	ms->preserve = preserve;
	if (out_preserve)
		*out_preserve = preserve;
	return ms->buf[idx];
}

static gboolean mock_surface_commit_direct(GdkSurface *surface, const DtkRegion *damage)
{
	MockSurface *ms = ms_from_surface(surface);
	if (!ms || !ms->active || ms->acquired < 0 || ms->acquired > 1) {
		if (ms) {
			ms->active = FALSE;
			ms->acquired = -1;
		}
		return FALSE;
	}
	int idx = ms->acquired;
	ms->active = FALSE;
	ms->acquired = -1;
	if (mock.fail_commit_next) {
		mock.fail_commit_next = FALSE;
		mock.fail_commits++;
		ms->last = -1;
		dtk_region_clear(&ms->last_damage);
		return FALSE;
	}
	ms->last = idx;
	mock_set_last_damage(ms, damage, ms->buf[idx]->width, ms->buf[idx]->height);
	mock.direct_frames++;
	if (ms->preserve)
		mock.direct_preserve_frames++;
	else
		mock.direct_full_frames++;
	ms->preserve = FALSE;
	return TRUE;
}

static void mock_surface_cancel_direct(GdkSurface *surface)
{
	MockSurface *ms = ms_from_surface(surface);
	mock.cancels++;
	if (!ms)
		return;
	ms->active = FALSE;
	ms->acquired = -1;
	ms->preserve = FALSE;
}

static void mock_surface_present(GdkSurface *surface, const DtkRegion *damage)
{
	MockSurface *ms = ms_from_surface(surface);
	if (!ms)
		return;
	if (mock.defer_present || mock.hold_present) {
		mock_add_pending(ms, damage);
		ms->pending_present = TRUE;
		return;
	}
	if (!mock_publish_fallback(ms, damage))
		return;
	ms->pending_present = FALSE;
	dtk_region_clear(&ms->pending_damage);
}

static DtkPaintSurface *mock_surface_get_buffer(GdkSurface *surface)
{
	MockSurface *ms = ms_from_surface(surface);
	if (!ms || ms->last < 0)
		return NULL;
	return ms->buf[ms->last];
}

static int mock_surface_get_scale(GdkSurface *surface)
{
	(void)surface;
	return 1;
}

static const DtkGdkBackend mock_backend = {
	.name = "directtest",
	.probe = mock_probe,
	.display_open = mock_display_open,
	.display_close = mock_display_close,
	.display_flush = mock_flush_display,
	.display_sync = mock_flush_display,
	.surface_create = mock_surface_create,
	.surface_destroy = mock_surface_destroy,
	.surface_show = mock_surface_show,
	.surface_hide = mock_surface_hide,
	.surface_resize = mock_surface_resize,
	.surface_set_title = mock_surface_set_title,
	.surface_present = mock_surface_present,
	.surface_acquire_direct = mock_surface_acquire_direct,
	.surface_commit_direct = mock_surface_commit_direct,
	.surface_cancel_direct = mock_surface_cancel_direct,
	.surface_get_buffer = mock_surface_get_buffer,
	.surface_get_scale = mock_surface_get_scale,
};

typedef struct {
	int width;
	int height;
	int stride;
	guint8 *pixels;
} FrameSnap;

static guint32 snap_pixel(const FrameSnap *s, int x, int y)
{
	return *(const guint32 *)(const void *)(s->pixels + (gsize)y * s->stride +
						(gsize)x * 4);
}

static FrameSnap snap_mock(GdkSurface *surface)
{
	FrameSnap snap = { 0, 0, 0, NULL };
	MockSurface *ms = ms_from_surface(surface);
	if (!ms || ms->last < 0 || !ms->buf[ms->last])
		return snap;
	DtkPaintSurface *buf = ms->buf[ms->last];
	snap.width = buf->width;
	snap.height = buf->height;
	snap.stride = buf->stride;
	snap.pixels = g_malloc((gsize)buf->stride * buf->height);
	memcpy(snap.pixels, buf->pixels, (gsize)buf->stride * buf->height);
	return snap;
}

static void snap_free(FrameSnap *s)
{
	g_free(s->pixels);
	s->pixels = NULL;
}

static gboolean snapshots_equal(const FrameSnap *a, const FrameSnap *b)
{
	if (!a->pixels || !b->pixels || a->width != b->width || a->height != b->height ||
	    a->stride != b->stride)
		return FALSE;
	return memcmp(a->pixels, b->pixels, (gsize)a->stride * a->height) == 0;
}

static void check_snap_equal(const FrameSnap *got, const FrameSnap *want,
			     const char *what)
{
	if (snapshots_equal(got, want))
		return;
	int diffs = 0;
	if (got->width == want->width && got->height == want->height && got->pixels &&
	    want->pixels) {
		for (int y = 0; y < got->height; y++)
			for (int x = 0; x < got->width; x++)
				if (snap_pixel(got, x, y) != snap_pixel(want, x, y))
					diffs++;
	}
	fprintf(stderr, "FAIL %s: snapshots differ (%d pixels)\n", what, diffs);
	CHECK(FALSE);
}

static GtkWidget *build_window(GtkWidget **out_btn1, GtkWidget **out_btn2)
{
	GtkWidget *window = gtk_window_new();
	gtk_window_set_title(GTK_WINDOW(window), "DirectPresent");
	gtk_window_set_default_size(GTK_WINDOW(window), 360, 240);
	GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 12);
	GtkWidget *l1 = gtk_label_new("Direct");
	GtkWidget *l2 = gtk_label_new("Present");
	GtkWidget *b1 = gtk_button_new_with_label("Button A");
	GtkWidget *b2 = gtk_button_new_with_label("Button B");
	gtk_box_append(GTK_BOX(box), l1);
	gtk_box_append(GTK_BOX(box), l2);
	gtk_box_append(GTK_BOX(box), b1);
	gtk_box_append(GTK_BOX(box), b2);
	gtk_window_set_child(GTK_WINDOW(window), box);
	if (out_btn1)
		*out_btn1 = b1;
	if (out_btn2)
		*out_btn2 = b2;
	return window;
}

static void force_full_repaint(GtkWidget *window, GdkDisplay *display)
{
	gtk_widget_queue_draw(window);
	gdk_display_sync(display);
}

static void test_sync_alternating_buffers(void)
{
	mock_reset();
	GtkWidget *btn1 = NULL, *btn2 = NULL;
	GtkWidget *window = build_window(&btn1, &btn2);
	gtk_window_present(GTK_WINDOW(window));
	GdkSurface *surface = gtk_window_get_surface(GTK_WINDOW(window));
	GdkDisplay *display = gdk_surface_get_display(surface);
	gdk_display_sync(display);
	CHECK(mock.direct_frames >= 1);
	CHECK(mock.fallback_frames == 0);

	/* Full-repaint references for both button states. */
	force_full_repaint(window, display);
	FrameSnap ref_off = snap_mock(surface);
	gtk_widget_set_state_flags(btn1, GTK_STATE_FLAG_PRELIGHT, FALSE);
	force_full_repaint(window, display);
	FrameSnap ref_on = snap_mock(surface);
	CHECK(ref_off.pixels && ref_on.pixels && !snapshots_equal(&ref_off, &ref_on));

	/* Clear hover with a partial frame, then toggle many times: alternating
	 * buffers must never show stale pixels outside the dirty button. */
	gtk_widget_set_state_flags(btn1, GTK_STATE_FLAG_PRELIGHT, TRUE);
	gdk_display_sync(display);
	FrameSnap first = snap_mock(surface);
	check_snap_equal(&first, &ref_off, "partial off after full refs");
	snap_free(&first);

	guint direct_before = mock.direct_frames;
	for (int i = 0; i < 12; i++) {
		gboolean on = (i % 2) == 0;
		gtk_widget_set_state_flags(btn1, GTK_STATE_FLAG_PRELIGHT, !on);
		gdk_display_sync(display);
		FrameSnap got = snap_mock(surface);
		check_snap_equal(&got, on ? &ref_on : &ref_off,
				 on ? "alternating hover on" : "alternating hover off");
		snap_free(&got);
	}
	CHECK(mock.direct_frames >= direct_before + 12);
	CHECK(mock.sync_copies > 0 && mock.sync_pixels > 0);

	/* Ensure state is off, then dirty two disjoint widgets in one frame. */
	gtk_widget_set_state_flags(btn1, GTK_STATE_FLAG_PRELIGHT, TRUE);
	gdk_display_sync(display);
	gtk_widget_set_state_flags(btn1, GTK_STATE_FLAG_PRELIGHT, FALSE);
	gtk_widget_set_state_flags(btn2, GTK_STATE_FLAG_PRELIGHT, FALSE);
	gdk_display_sync(display);
	CHECK(mock.last_damage_rects == 2);
	FrameSnap disjoint = snap_mock(surface);
	force_full_repaint(window, display);
	FrameSnap full = snap_mock(surface);
	check_snap_equal(&disjoint, &full, "disjoint dirty rects == full repaint");
	snap_free(&disjoint);
	snap_free(&full);
	snap_free(&ref_off);
	snap_free(&ref_on);
	gtk_window_destroy(GTK_WINDOW(window));
}

static void test_full_direct_preserve_false(void)
{
	mock_reset();
	mock.mode = MOCK_FULL_DIRECT;
	GtkWidget *btn1 = NULL, *btn2 = NULL;
	GtkWidget *window = build_window(&btn1, &btn2);
	gtk_window_present(GTK_WINDOW(window));
	GdkSurface *surface = gtk_window_get_surface(GTK_WINDOW(window));
	GdkDisplay *display = gdk_surface_get_display(surface);
	gdk_display_sync(display);
	force_full_repaint(window, display);
	FrameSnap ref_off = snap_mock(surface);
	gtk_widget_set_state_flags(btn1, GTK_STATE_FLAG_PRELIGHT, FALSE);
	force_full_repaint(window, display);
	FrameSnap ref_on = snap_mock(surface);

	/* Start from the opposite state so each loop iteration queues a partial
	 * damage frame. */
	gtk_widget_set_state_flags(btn1, GTK_STATE_FLAG_PRELIGHT, TRUE);
	gdk_display_sync(display);
	FrameSnap off_check = snap_mock(surface);
	check_snap_equal(&off_check, &ref_off, "full-direct initial off");
	snap_free(&off_check);

	/* All direct targets report preserve=FALSE; GtkWindow must snapshot
	 * unculled and full-render into the recycled stale buffer. */
	guint full_before = mock.direct_full_frames;
	for (int i = 0; i < 8; i++) {
		gboolean on = (i % 2) == 0;
		gtk_widget_set_state_flags(btn1, GTK_STATE_FLAG_PRELIGHT, !on);
		gdk_display_sync(display);
		FrameSnap got = snap_mock(surface);
		check_snap_equal(&got, on ? &ref_on : &ref_off,
				 on ? "full-direct on" : "full-direct off");
		snap_free(&got);
	}
	CHECK(mock.sync_copies == 0);
	CHECK(mock.direct_full_frames >= full_before + 8);
	snap_free(&ref_off);
	snap_free(&ref_on);
	gtk_window_destroy(GTK_WINDOW(window));
}

static void test_fallback_deferred_present(void)
{
	mock_reset();
	GtkWidget *btn1 = NULL, *btn2 = NULL;
	GtkWidget *window = build_window(&btn1, &btn2);
	gtk_window_present(GTK_WINDOW(window));
	GdkSurface *surface = gtk_window_get_surface(GTK_WINDOW(window));
	GdkDisplay *display = gdk_surface_get_display(surface);
	gdk_display_sync(display);

	force_full_repaint(window, display);
	FrameSnap ref_off = snap_mock(surface);
	gtk_widget_set_state_flags(btn1, GTK_STATE_FLAG_PRELIGHT, FALSE);
	force_full_repaint(window, display);
	FrameSnap ref_on = snap_mock(surface);
	gtk_widget_set_state_flags(btn1, GTK_STATE_FLAG_PRELIGHT, TRUE);
	gdk_display_sync(display);
	FrameSnap cur = snap_mock(surface);
	check_snap_equal(&cur, &ref_off, "return to off before fallback");
	snap_free(&cur);

	/* Acquire fails (EAGAIN-like); present is deferred until flush. */
	mock.acquire_fail = TRUE;
	mock.defer_present = TRUE;
	guint fallback_before = mock.fallback_frames;
	gtk_widget_set_state_flags(btn1, GTK_STATE_FLAG_PRELIGHT, FALSE);
	gdk_display_sync(display);
	CHECK(mock.fallback_frames == fallback_before);
	CHECK(mock.acquire_calls > 0);
	FrameSnap stale = snap_mock(surface);
	check_snap_equal(&stale, &ref_off, "deferred present not yet published");
	snap_free(&stale);

	gdk_display_flush(display);
	CHECK(mock.deferred_replays == 1);
	CHECK(mock.fallback_frames == fallback_before + 1);
	FrameSnap after_replay = snap_mock(surface);
	check_snap_equal(&after_replay, &ref_on, "deferred replay pixels");
	snap_free(&after_replay);

	/* Direct path resumes and synchronizes from the fallback-presented
	 * buffer. */
	mock.acquire_fail = FALSE;
	mock.defer_present = FALSE;
	guint direct_before = mock.direct_frames;
	gtk_widget_set_state_flags(btn1, GTK_STATE_FLAG_PRELIGHT, TRUE);
	gdk_display_sync(display);
	FrameSnap resumed = snap_mock(surface);
	check_snap_equal(&resumed, &ref_off, "direct resumes after fallback");
	snap_free(&resumed);
	CHECK(mock.direct_frames >= direct_before + 1);

	snap_free(&ref_off);
	snap_free(&ref_on);
	gtk_window_destroy(GTK_WINDOW(window));
}

static void test_bad_target_and_commit_failure(void)
{
	mock_reset();
	GtkWidget *btn1 = NULL, *btn2 = NULL;
	GtkWidget *window = build_window(&btn1, &btn2);
	gtk_window_present(GTK_WINDOW(window));
	GdkSurface *surface = gtk_window_get_surface(GTK_WINDOW(window));
	GdkDisplay *display = gdk_surface_get_display(surface);
	gdk_display_sync(display);
	force_full_repaint(window, display);
	FrameSnap ref_off = snap_mock(surface);
	gtk_widget_set_state_flags(btn1, GTK_STATE_FLAG_PRELIGHT, FALSE);
	force_full_repaint(window, display);
	FrameSnap ref_on = snap_mock(surface);
	gtk_widget_set_state_flags(btn1, GTK_STATE_FLAG_PRELIGHT, TRUE);
	gdk_display_sync(display);
	FrameSnap cur = snap_mock(surface);
	check_snap_equal(&cur, &ref_off, "off before bad target");
	snap_free(&cur);

	/* Wrong target geometry: renderer rejects, GtkWindow cancels and
	 * falls back to a full internal render + copy present. */
	mock.bad_dims = TRUE;
	guint fallback_before = mock.fallback_frames;
	gtk_widget_set_state_flags(btn1, GTK_STATE_FLAG_PRELIGHT, FALSE);
	gdk_display_sync(display);
	mock.bad_dims = FALSE;
	CHECK(mock.cancels >= 1);
	CHECK(mock.fallback_frames == fallback_before + 1);
	FrameSnap after_bad = snap_mock(surface);
	check_snap_equal(&after_bad, &ref_on, "bad target fallback pixels");
	snap_free(&after_bad);

	/* Commit failure: GtkWindow detaches, re-snapshots full and presents
	 * via fallback so no stale pixels survive. */
	mock.fail_commit_next = TRUE;
	guint cancels_before = mock.cancels;
	gtk_widget_set_state_flags(btn1, GTK_STATE_FLAG_PRELIGHT, TRUE);
	gdk_display_sync(display);
	CHECK(mock.fail_commits == 1);
	CHECK(mock.cancels >= cancels_before + 1);
	CHECK(mock.fallback_frames == fallback_before + 2);
	FrameSnap after_fail = snap_mock(surface);
	check_snap_equal(&after_fail, &ref_off, "commit failure fallback pixels");
	snap_free(&after_fail);

	/* And direct presentation recovers afterwards. */
	gtk_widget_set_state_flags(btn1, GTK_STATE_FLAG_PRELIGHT, FALSE);
	gdk_display_sync(display);
	FrameSnap recovered = snap_mock(surface);
	check_snap_equal(&recovered, &ref_on, "recovered after commit failure");
	snap_free(&recovered);

	snap_free(&ref_off);
	snap_free(&ref_on);
	gtk_window_destroy(GTK_WINDOW(window));
}

static void test_resize_and_reconfigure(void)
{
	mock_reset();
	GtkWidget *btn1 = NULL, *btn2 = NULL;
	GtkWidget *window = build_window(&btn1, &btn2);
	gtk_window_present(GTK_WINDOW(window));
	GdkSurface *surface = gtk_window_get_surface(GTK_WINDOW(window));
	GdkDisplay *display = gdk_surface_get_display(surface);
	gdk_display_sync(display);
	FrameSnap old = snap_mock(surface);
	CHECK(old.width == 360 && old.height == 240);
	snap_free(&old);

	gtk_window_set_default_size(GTK_WINDOW(window), 420, 300);
	gdk_display_sync(display);
	CHECK(mock.resizes >= 1);
	CHECK(gdk_surface_get_width(surface) == 420);
	CHECK(gdk_surface_get_height(surface) == 300);
	MockSurface *ms = ms_from_surface(surface);
	CHECK(ms && ms->last >= 0 && ms->buf[ms->last]);
	if (ms && ms->last >= 0) {
		CHECK(ms->buf[ms->last]->width == 420 &&
		      ms->buf[ms->last]->height == 300);
		CHECK(ms->last_damage.n_rects == 1 &&
		      ms->last_damage.rects[0].width == 420 &&
		      ms->last_damage.rects[0].height == 300);
	}
	FrameSnap resized = snap_mock(surface);
	CHECK(snap_pixel(&resized, 5, 5) == 0xff353535u);
	CHECK(snap_pixel(&resized, 415, 295) == 0xff353535u);
	snap_free(&resized);

	/* Full references at the new size, then alternating partial frames. */
	force_full_repaint(window, display);
	FrameSnap ref_off = snap_mock(surface);
	gtk_widget_set_state_flags(btn1, GTK_STATE_FLAG_PRELIGHT, FALSE);
	force_full_repaint(window, display);
	FrameSnap ref_on = snap_mock(surface);
	CHECK(ref_off.width == 420 && ref_off.height == 300);
	for (int i = 0; i < 6; i++) {
		gboolean on = (i % 2) == 0;
		gtk_widget_set_state_flags(btn1, GTK_STATE_FLAG_PRELIGHT, !on);
		gdk_display_sync(display);
		FrameSnap got = snap_mock(surface);
		check_snap_equal(&got, on ? &ref_on : &ref_off,
				 on ? "resized alternate on" : "resized alternate off");
		snap_free(&got);
	}
	snap_free(&ref_off);
	snap_free(&ref_on);
	gtk_window_destroy(GTK_WINDOW(window));
}

int main(void)
{
	alarm(30);
	setenv("GDK_BACKEND", "directtest", 1);
	unsetenv("DTK_GDK_BACKEND");
	dtk_gdk_backend_register(&mock_backend);
	if (!gtk_init_check()) {
		fprintf(stderr, "test-direct-present: gtk_init_check failed\n");
		return 1;
	}
	GdkDisplay *display = gdk_display_get_default();
	CHECK(display && g_strcmp0(gdk_display_get_name(display), "directtest") == 0);
	test_sync_alternating_buffers();
	test_full_direct_preserve_false();
	test_fallback_deferred_present();
	test_bad_target_and_commit_failure();
	test_resize_and_reconfigure();
	if (failures) {
		fprintf(stderr, "test-direct-present: %d failure(s)\n", failures);
		return 1;
	}
	printf("test-direct-present: all checks passed\n");
	return 0;
}
