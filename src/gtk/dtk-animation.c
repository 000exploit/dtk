/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * Unified animation timeline driver and cached-layer helpers.
 *
 * Every mapped widget animation registers a DtkTimeline with one shared
 * driver per GdkFrameClock (one "update" handler per clock) instead of
 * per-widget GLib timeouts.  Timelines pause (without ticking or requesting
 * frames) while their widget is unmapped and resume on map.  Animations on
 * widgets without a root/window (AdwAnimation tests, detached widgets) may
 * opt into a single shared 16 ms fallback source so all animations still use
 * one timer.  Frame times come from gdk_frame_clock_get_frame_time() and are
 * deterministic under dtk_frame_clock_advance()/gdk_display_sync().
 */
#include "dtk-animation.h"
#include "gtk-private.h"
#include "gtk-widgets-private.h"

#include <math.h>
#include <string.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

/* ================================================================== */
/* Animation enabled switch / easing                                   */
/* ================================================================== */

#ifndef DTK_DISABLE_ANIMATIONS
gboolean dtk_animations_enabled(void)
{
	const char *disable = g_getenv("DTK_DISABLE_ANIMATIONS");
	if (disable && *disable && strcmp(disable, "0") != 0)
		return FALSE;
	const char *gtk = g_getenv("GTK_ENABLE_ANIMATIONS");
	if (gtk && strcmp(gtk, "0") == 0)
		return FALSE;
	return TRUE;
}
#endif

double dtk_ease_linear(double t)
{
	return t;
}

double dtk_ease_cubic_bezier(double x1, double y1, double x2, double y2, double x)
{
	if (x <= 0.0)
		return 0.0;
	if (x >= 1.0)
		return 1.0;
	double lo = 0.0, hi = 1.0, t = x;
	for (int i = 0; i < 28; i++) {
		t = (lo + hi) * 0.5;
		double mt = 1.0 - t;
		double bx = 3.0 * mt * mt * t * x1 + 3.0 * mt * t * t * x2 + t * t * t;
		if (bx < x)
			lo = t;
		else
			hi = t;
	}
	t = (lo + hi) * 0.5;
	double mt = 1.0 - t;
	return 3.0 * mt * mt * t * y1 + 3.0 * mt * t * t * y2 + t * t * t;
}

double dtk_ease_ease(double t)
{
	return dtk_ease_cubic_bezier(0.25, 0.1, 0.25, 1.0, t);
}

double dtk_ease_in(double t)
{
	return dtk_ease_cubic_bezier(0.42, 0.0, 1.0, 1.0, t);
}

double dtk_ease_out(double t)
{
	return dtk_ease_cubic_bezier(0.0, 0.0, 0.58, 1.0, t);
}

double dtk_ease_in_out(double t)
{
	return dtk_ease_cubic_bezier(0.42, 0.0, 0.58, 1.0, t);
}

double dtk_ease_out_cubic(double t)
{
	double u = 1.0 - t;
	return 1.0 - u * u * u;
}

double dtk_ease_out_quint(double t)
{
	double u = 1.0 - t;
	return 1.0 - u * u * u * u * u;
}

double dtk_ease_in_out_cubic(double t)
{
	if (t < 0.5)
		return 4.0 * t * t * t;
	double u = -2.0 * t + 2.0;
	return 1.0 - u * u * u / 2.0;
}

/* ================================================================== */
/* Timeline and per-clock / fallback drivers                           */
/* ================================================================== */

typedef struct _DtkClockDriver DtkClockDriver;

struct _DtkTimeline {
	gint ref_count;
	GtkWidget *widget; /* borrowed, weak-referenced */
	gboolean widget_weak;
	gulong map_handler;
	gulong unmap_handler;

	DtkTimelineProgressFunc progress_cb;
	gpointer progress_data;
	DtkTimelineDoneFunc done_cb;
	gpointer done_data;

	DtkClockDriver *driver; /* borrowed while attached */
	GdkFrameClock *clock;   /* owned while attached to clock driver */
	gboolean fallback_attached;

	gboolean active;
	gboolean periodic;
	gboolean paused_by_user;
	gboolean paused_unmapped;
	gboolean fallback_unmapped;
	gboolean stop_requested;
	guint run_id;

	gint64 elapsed_us;
	gint64 delay_us;
	gint64 duration_us;
	gint64 last_time_us;
	double from;
	double to;
	double current;
	DtkEaseFunc ease;
};

struct _DtkClockDriver {
	gint ref_count;
	GdkFrameClock *clock; /* owned */
	gulong update_handler;
	GPtrArray *timelines; /* borrowed DtkTimeline* */
	GPtrArray *snapshot;  /* owned refs during dispatch */
	gint dispatching;
	gboolean removed;
};

static GHashTable *clock_drivers; /* GdkFrameClock* -> DtkClockDriver* */
static GPtrArray *fallback_timelines;
static GPtrArray *fallback_snapshot;
static guint fallback_source_id;
static gboolean fallback_dispatching;

static gboolean fallback_tick_cb(gpointer data);

static gint64 timeline_source_now(DtkTimeline *tl, gboolean *has_source)
{
	if (tl->driver && tl->clock) {
		if (has_source)
			*has_source = TRUE;
		return gdk_frame_clock_get_frame_time(tl->clock);
	}
	if (tl->fallback_attached) {
		if (has_source)
			*has_source = TRUE;
		return g_get_monotonic_time();
	}
	if (has_source)
		*has_source = FALSE;
	return 0;
}

static void timeline_sync_elapsed(DtkTimeline *tl)
{
	gboolean has = FALSE;
	gint64 now = timeline_source_now(tl, &has);
	if (!has)
		return;
	if (now > tl->last_time_us)
		tl->elapsed_us += now - tl->last_time_us;
	tl->last_time_us = now;
}

static void clock_driver_unref(DtkClockDriver *driver);

static void clock_driver_detach_timeline(DtkClockDriver *driver, DtkTimeline *tl);

static void timeline_detach_source(DtkTimeline *tl)
{
	if (tl->driver) {
		DtkClockDriver *driver = tl->driver;
		tl->driver = NULL;
		clock_driver_detach_timeline(driver, tl);
	}
	if (tl->clock) {
		g_clear_object(&tl->clock);
	}
	if (tl->fallback_attached) {
		tl->fallback_attached = FALSE;
		if (fallback_timelines)
			g_ptr_array_remove(fallback_timelines, tl);
		if (fallback_timelines && fallback_timelines->len == 0 &&
		    fallback_source_id && !fallback_dispatching) {
			guint id = fallback_source_id;
			fallback_source_id = 0;
			g_source_remove(id);
		}
	}
}

static void clock_driver_update_cb(GdkFrameClock *clock, gpointer data);

static DtkClockDriver *clock_driver_get(GdkFrameClock *clock)
{
	if (!clock_drivers)
		clock_drivers = g_hash_table_new_full(g_direct_hash, g_direct_equal, NULL,
						      (GDestroyNotify)clock_driver_unref);
	DtkClockDriver *driver = g_hash_table_lookup(clock_drivers, clock);
	if (driver)
		return driver;
	driver = g_new0(DtkClockDriver, 1);
	driver->ref_count = 1;
	driver->clock = g_object_ref(clock);
	driver->timelines = g_ptr_array_new();
	driver->snapshot = g_ptr_array_new();
	driver->update_handler = g_signal_connect(clock, "update",
						  G_CALLBACK(clock_driver_update_cb), driver);
	g_hash_table_insert(clock_drivers, clock, driver);
	return driver;
}

static void clock_driver_destroy(DtkClockDriver *driver)
{
	if (!driver)
		return;
	if (driver->update_handler && driver->clock) {
		g_signal_handler_disconnect(driver->clock, driver->update_handler);
		driver->update_handler = 0;
	}
	g_clear_object(&driver->clock);
	if (driver->timelines)
		g_ptr_array_free(driver->timelines, TRUE);
	if (driver->snapshot)
		g_ptr_array_free(driver->snapshot, TRUE);
	g_free(driver);
}

static void clock_driver_unref(DtkClockDriver *driver)
{
	if (!driver)
		return;
	if (--driver->ref_count <= 0)
		clock_driver_destroy(driver);
}

static void clock_driver_detach_timeline(DtkClockDriver *driver, DtkTimeline *tl)
{
	if (!driver)
		return;
	if (driver->timelines)
		g_ptr_array_remove(driver->timelines, tl);
	if (driver->timelines->len == 0 && clock_drivers &&
	    g_hash_table_lookup(clock_drivers, driver->clock) == driver) {
		driver->removed = TRUE;
		g_hash_table_remove(clock_drivers, driver->clock);
	}
}

static gboolean timeline_attach_desired(DtkTimeline *tl)
{
	if (!tl->active || tl->paused_by_user)
		return FALSE;
	GdkFrameClock *clock = NULL;
	if (tl->widget && gtk_widget_get_mapped(tl->widget))
		clock = gtk_widget_get_frame_clock(tl->widget);
	if (clock && tl->driver && tl->driver->clock == clock)
		return TRUE;
	if (clock) {
		timeline_detach_source(tl);
		DtkClockDriver *driver = clock_driver_get(clock);
		tl->driver = driver;
		tl->clock = g_object_ref(clock);
		tl->last_time_us = gdk_frame_clock_get_frame_time(clock);
		g_ptr_array_add(driver->timelines, tl);
		gdk_frame_clock_request_phase(clock, GDK_FRAME_CLOCK_PHASE_UPDATE);
		return TRUE;
	}
	gboolean allow_fallback = tl->fallback_unmapped &&
				  (!tl->widget || gtk_widget_get_root(tl->widget) == NULL);
	if (allow_fallback) {
		if (tl->fallback_attached)
			return TRUE;
		timeline_detach_source(tl);
		if (!fallback_timelines) {
			fallback_timelines = g_ptr_array_new();
			fallback_snapshot = g_ptr_array_new();
		}
		tl->fallback_attached = TRUE;
		tl->last_time_us = g_get_monotonic_time();
		g_ptr_array_add(fallback_timelines, tl);
		if (!fallback_source_id)
			fallback_source_id = g_timeout_add(16, fallback_tick_cb, NULL);
		return TRUE;
	}
	return FALSE;
}

static void timeline_weak_notify(gpointer data, GObject *where)
{
	(void)where;
	DtkTimeline *tl = data;
	if (!tl)
		return;
	tl->widget_weak = FALSE;
	tl->map_handler = 0;
	tl->unmap_handler = 0;
	tl->widget = NULL;
	if (tl->active && (tl->driver || tl->fallback_attached)) {
		timeline_sync_elapsed(tl);
		timeline_detach_source(tl);
		tl->paused_unmapped = TRUE;
	}
}

static void timeline_on_map(GtkWidget *widget, gpointer data)
{
	(void)widget;
	DtkTimeline *tl = data;
	if (!tl || !tl->active || !tl->paused_unmapped)
		return;
	tl->paused_unmapped = FALSE;
	timeline_attach_desired(tl);
}

static void timeline_on_unmap(GtkWidget *widget, gpointer data)
{
	(void)widget;
	DtkTimeline *tl = data;
	if (!tl || !tl->active)
		return;
	if (tl->driver || tl->fallback_attached) {
		timeline_sync_elapsed(tl);
		timeline_detach_source(tl);
	}
	tl->paused_unmapped = TRUE;
}

DtkTimeline *dtk_timeline_new(GtkWidget *widget)
{
	DtkTimeline *tl = g_new0(DtkTimeline, 1);
	tl->ref_count = 1;
	tl->ease = dtk_ease_linear;
	tl->from = 0.0;
	tl->to = 1.0;
	tl->current = 0.0;
	tl->widget = widget;
	if (widget) {
		g_object_weak_ref(G_OBJECT(widget), timeline_weak_notify, tl);
		tl->widget_weak = TRUE;
		tl->map_handler = g_signal_connect(widget, "map",
						   G_CALLBACK(timeline_on_map), tl);
		tl->unmap_handler = g_signal_connect(widget, "unmap",
						     G_CALLBACK(timeline_on_unmap), tl);
	}
	return tl;
}

static void timeline_unref(DtkTimeline *tl)
{
	if (!tl)
		return;
	if (--tl->ref_count > 0)
		return;
	timeline_detach_source(tl);
	if (tl->widget && tl->widget_weak) {
		if (tl->map_handler)
			g_signal_handler_disconnect(tl->widget, tl->map_handler);
		if (tl->unmap_handler)
			g_signal_handler_disconnect(tl->widget, tl->unmap_handler);
		tl->map_handler = 0;
		tl->unmap_handler = 0;
		g_object_weak_unref(G_OBJECT(tl->widget), timeline_weak_notify, tl);
	}
	g_free(tl);
}

void dtk_timeline_free(DtkTimeline *tl)
{
	if (!tl)
		return;
	dtk_timeline_stop(tl);
	tl->progress_cb = NULL;
	tl->progress_data = NULL;
	tl->done_cb = NULL;
	tl->done_data = NULL;
	timeline_unref(tl);
}

void dtk_timeline_set_progress_func(DtkTimeline *tl, DtkTimelineProgressFunc func,
				    gpointer user_data)
{
	if (!tl)
		return;
	tl->progress_cb = func;
	tl->progress_data = user_data;
}

void dtk_timeline_set_done_func(DtkTimeline *tl, DtkTimelineDoneFunc func,
				gpointer user_data)
{
	if (!tl)
		return;
	tl->done_cb = func;
	tl->done_data = user_data;
}

void dtk_timeline_set_fallback_unmapped(DtkTimeline *tl, gboolean fallback)
{
	if (tl)
		tl->fallback_unmapped = fallback != FALSE;
}

static void timeline_begin(DtkTimeline *tl)
{
	tl->run_id++;
	tl->active = TRUE;
	tl->periodic = FALSE;
	tl->paused_by_user = FALSE;
	tl->paused_unmapped = FALSE;
	tl->stop_requested = FALSE;
	tl->elapsed_us = 0;
	tl->last_time_us = 0;
	timeline_detach_source(tl);
}

void dtk_timeline_start_with_delay(DtkTimeline *tl, guint duration_ms, guint delay_ms,
				   double from, double to, DtkEaseFunc ease)
{
	if (!tl)
		return;
	timeline_begin(tl);
	tl->from = from;
	tl->to = to;
	tl->current = from;
	tl->ease = ease ? ease : dtk_ease_linear;
	tl->duration_us = (gint64)duration_ms * 1000;
	tl->delay_us = (gint64)delay_ms * 1000;
	guint run_id = tl->run_id;
	if (!dtk_animations_enabled() ||
	    (duration_ms == 0 && delay_ms == 0)) {
		tl->current = to;
		tl->active = FALSE;
		tl->ref_count++;
		if (tl->progress_cb) {
			DtkTimelineProgressFunc cb = tl->progress_cb;
			cb(to, (double)duration_ms, tl->progress_data);
		}
		if (tl->done_cb && tl->run_id == run_id) {
			DtkTimelineDoneFunc done = tl->done_cb;
			done(TRUE, tl->done_data);
		}
		timeline_unref(tl);
		return;
	}
	if (!timeline_attach_desired(tl)) {
		/* Widget currently unmapped (e.g. hidden window): remains paused
		 * until mapped; do not schedule frames while hidden. */
		tl->paused_unmapped = TRUE;
	}
}

void dtk_timeline_start(DtkTimeline *tl, guint duration_ms, double from, double to,
			DtkEaseFunc ease)
{
	dtk_timeline_start_with_delay(tl, duration_ms, 0, from, to, ease);
}

void dtk_timeline_start_periodic(DtkTimeline *tl, guint duration_hint_ms, double from,
				 double to, DtkEaseFunc ease)
{
	if (!tl)
		return;
	timeline_begin(tl);
	tl->periodic = TRUE;
	tl->from = from;
	tl->to = to;
	tl->current = from;
	tl->ease = ease ? ease : dtk_ease_linear;
	tl->duration_us = (gint64)duration_hint_ms * 1000;
	tl->delay_us = 0;
	if (!timeline_attach_desired(tl))
		tl->paused_unmapped = TRUE;
}

void dtk_timeline_stop(DtkTimeline *tl)
{
	if (!tl)
		return;
	tl->run_id++;
	tl->active = FALSE;
	tl->stop_requested = TRUE;
	timeline_detach_source(tl);
}

void dtk_timeline_pause(DtkTimeline *tl)
{
	if (!tl || !tl->active || tl->paused_by_user)
		return;
	timeline_sync_elapsed(tl);
	timeline_detach_source(tl);
	tl->paused_by_user = TRUE;
}

void dtk_timeline_resume(DtkTimeline *tl)
{
	if (!tl || !tl->active || !tl->paused_by_user)
		return;
	tl->paused_by_user = FALSE;
	if (!tl->paused_unmapped)
		timeline_attach_desired(tl);
}

gboolean dtk_timeline_is_active(const DtkTimeline *tl)
{
	return tl && tl->active;
}

double dtk_timeline_get_progress(const DtkTimeline *tl)
{
	return tl ? tl->current : 0.0;
}

double dtk_timeline_get_elapsed_ms(const DtkTimeline *tl)
{
	return tl ? (double)tl->elapsed_us / 1000.0 : 0.0;
}

/* Advance one timeline at absolute source time @now.  Returns TRUE if the
 * timeline is still active and wants another frame. */
static gboolean timeline_tick(DtkTimeline *tl, gint64 now)
{
	if (!tl->active || tl->paused_by_user || tl->paused_unmapped)
		return FALSE;
	if (now > tl->last_time_us)
		tl->elapsed_us += now - tl->last_time_us;
	tl->last_time_us = now;
	if (tl->elapsed_us < tl->delay_us)
		return TRUE;
	guint run_id = tl->run_id;
	double active_ms = (double)(tl->elapsed_us - tl->delay_us) / 1000.0;
	if (tl->periodic) {
		if (tl->progress_cb) {
			DtkTimelineProgressFunc cb = tl->progress_cb;
			gpointer data = tl->progress_data;
			cb(0.0, active_ms, data);
		}
		return tl->active && tl->run_id == run_id;
	}
	double t = tl->duration_us > 0 ? (double)(tl->elapsed_us - tl->delay_us) /
						(double)tl->duration_us : 1.0;
	if (t < 0.0)
		t = 0.0;
	if (t > 1.0)
		t = 1.0;
	double eased = tl->ease ? tl->ease(t) : t;
	double progress = tl->from + (tl->to - tl->from) * eased;
	if (t >= 1.0)
		progress = tl->to;
	tl->current = progress;
	if (tl->progress_cb) {
		DtkTimelineProgressFunc cb = tl->progress_cb;
		gpointer data = tl->progress_data;
		cb(progress, active_ms, data);
	}
	if (!tl->active || tl->run_id != run_id)
		return tl->active;
	if (t >= 1.0) {
		timeline_detach_source(tl);
		tl->active = FALSE;
		if (tl->done_cb) {
			DtkTimelineDoneFunc done = tl->done_cb;
			gpointer data = tl->done_data;
			done(TRUE, data);
		}
		return FALSE;
	}
	return TRUE;
}

static void clock_driver_update_cb(GdkFrameClock *clock, gpointer data)
{
	(void)clock;
	DtkClockDriver *driver = data;
	if (!driver || driver->dispatching > 0)
		return;
	driver->dispatching++;
	driver->ref_count++; /* keep driver alive while callbacks detach/free */
	g_ptr_array_set_size(driver->snapshot, 0);
	for (guint i = 0; i < driver->timelines->len; i++) {
		DtkTimeline *tl = g_ptr_array_index(driver->timelines, i);
		if (tl) {
			tl->ref_count++;
			g_ptr_array_add(driver->snapshot, tl);
		}
	}
	gint64 now = gdk_frame_clock_get_frame_time(driver->clock);
	gboolean want_next = FALSE;
	for (guint i = 0; i < driver->snapshot->len; i++) {
		DtkTimeline *tl = g_ptr_array_index(driver->snapshot, i);
		if (tl->driver == driver) {
			if (timeline_tick(tl, now))
				want_next = TRUE;
		}
	}
	for (guint i = 0; i < driver->snapshot->len; i++) {
		DtkTimeline *tl = g_ptr_array_index(driver->snapshot, i);
		timeline_unref(tl);
	}
	g_ptr_array_set_size(driver->snapshot, 0);
	driver->dispatching--;
	if (want_next && !driver->removed && driver->timelines->len > 0)
		gdk_frame_clock_request_phase(driver->clock,
					      GDK_FRAME_CLOCK_PHASE_UPDATE);
	clock_driver_unref(driver);
}

static gboolean fallback_tick_cb(gpointer data)
{
	(void)data;
	if (!fallback_timelines || fallback_timelines->len == 0) {
		fallback_source_id = 0;
		return G_SOURCE_REMOVE;
	}
	fallback_dispatching = TRUE;
	fallback_snapshot = fallback_snapshot ? fallback_snapshot : g_ptr_array_new();
	g_ptr_array_set_size(fallback_snapshot, 0);
	for (guint i = 0; i < fallback_timelines->len; i++) {
		DtkTimeline *tl = g_ptr_array_index(fallback_timelines, i);
		if (tl) {
			tl->ref_count++;
			g_ptr_array_add(fallback_snapshot, tl);
		}
	}
	gint64 now = g_get_monotonic_time();
	for (guint i = 0; i < fallback_snapshot->len; i++) {
		DtkTimeline *tl = g_ptr_array_index(fallback_snapshot, i);
		if (tl->fallback_attached)
			timeline_tick(tl, now);
	}
	for (guint i = 0; i < fallback_snapshot->len; i++) {
		DtkTimeline *tl = g_ptr_array_index(fallback_snapshot, i);
		timeline_unref(tl);
	}
	g_ptr_array_set_size(fallback_snapshot, 0);
	fallback_dispatching = FALSE;
	gboolean more = fallback_timelines->len > 0;
	if (!more) {
		fallback_source_id = 0;
		return G_SOURCE_REMOVE;
	}
	return G_SOURCE_CONTINUE;
}

/* ================================================================== */
/* Cached layer capture/composite helpers                              */
/* ================================================================== */

/* Provided by gtkwidget.c: temporarily bypass damage culling while
 * rasterizing cached offscreen layers. */
const DtkRegion *dtk_widget_get_snapshot_damage(void);

gboolean dtk_layer_capture_with(DtkLayer *layer, int width, int height,
				DtkLayerPaintFunc paint, gpointer data)
{
	if (!layer || !paint || width <= 0 || height <= 0)
		return FALSE;
	DtkPaintSurface *surface = dtk_layer_begin_write(layer, width, height);
	if (!surface)
		return FALSE;
	GtkSnapshot *snapshot = gtk_snapshot_new();
	gtk_snapshot_save(snapshot);
	gtk_snapshot_push_clip(snapshot, &GRAPHENE_RECT_INIT(0.0f, 0.0f, (float)width,
							     (float)height));
	const DtkRegion *old_damage = dtk_widget_get_snapshot_damage();
	dtk_widget_set_snapshot_damage(NULL);
	paint(snapshot, data);
	dtk_widget_set_snapshot_damage(old_damage);
	gtk_snapshot_pop(snapshot);
	gtk_snapshot_restore(snapshot);
	GskRenderNode *node = gtk_snapshot_free_to_node(snapshot);
	if (!node) {
		dtk_layer_drop_surface(layer);
		return FALSE;
	}
	dtk_paint_surface_clear(surface, 0);
	DtkPaintCanvas canvas;
	DtkRect clip = { 0, 0, width, height };
	dtk_canvas_init_with_clip(&canvas, surface, &clip);
	dtk_gsk_render_node_draw(node, &canvas);
	gsk_render_node_unref(node);
	return TRUE;
}

typedef struct {
	GtkWidget *widget;
	int tx;
	int ty;
} CaptureWidgetData;

static void capture_widget_paint(GtkSnapshot *snapshot, gpointer data)
{
	CaptureWidgetData *d = data;
	if (d->tx || d->ty)
		gtk_snapshot_translate(snapshot,
				       &GRAPHENE_POINT_INIT((float)d->tx, (float)d->ty));
	dtk_widget_snapshot(d->widget, snapshot);
}

gboolean dtk_layer_capture_widget(DtkLayer *layer, int width, int height, GtkWidget *widget,
				  int tx, int ty)
{
	if (!layer || !widget || width <= 0 || height <= 0)
		return FALSE;
	CaptureWidgetData data = { widget, tx, ty };
	return dtk_layer_capture_with(layer, width, height, capture_widget_paint, &data);
}

typedef struct {
	GtkWidget *parent;
	GtkWidget *child;
	int width;
	int height;
} CaptureChildData;

static void capture_child_paint(GtkSnapshot *snapshot, gpointer data)
{
	CaptureChildData *d = data;
	/* Pages/stacks are often transparent and rely on the window or view
	 * background.  Fill the layer with the resolved opaque background first
	 * so outgoing and incoming layers never expose unrelated pages beneath. */
	guint32 bg = dtk_wx_effective_background(d->child);
	GdkRGBA color = dtk_rgba_from_argb(bg);
	gtk_snapshot_append_color(snapshot, &color,
				  &GRAPHENE_RECT_INIT(0.0f, 0.0f, (float)d->width,
						      (float)d->height));
	gtk_widget_snapshot_child(d->parent, d->child, snapshot);
}

gboolean dtk_layer_capture_child(DtkLayer *layer, GtkWidget *parent, GtkWidget *child,
				 int width, int height)
{
	if (!layer || !parent || !child || width <= 0 || height <= 0)
		return FALSE;
	CaptureChildData data = { parent, child, width, height };
	return dtk_layer_capture_with(layer, width, height, capture_child_paint, &data);
}

void dtk_snapshot_append_layer(GtkSnapshot *snapshot, DtkLayer *layer, float x, float y,
			       float sx, float sy, float opacity)
{
	if (!snapshot || !layer)
		return;
	dtk_snapshot_append_layer_internal(snapshot, layer, x, y, sx, sy, opacity);
}

void dtk_widget_queue_damage_rect(GtkWidget *widget, int x, int y, int width, int height)
{
	if (!widget || width <= 0 || height <= 0)
		return;
	GtkWindow *window = dtk_widget_get_window(widget);
	if (!window)
		return;
	GtkWindowPrivate *wp = dtk_window_get_priv(window);
	if (!wp->surface || wp->destroyed || gdk_surface_is_destroyed(wp->surface))
		return;
	GdkRectangle rect = GDK_RECTANGLE_INIT(x, y, width, height);
	dtk_gdk_surface_add_damage(wp->surface, &rect);
	wp->needs_paint = TRUE;
	gdk_surface_queue_render(wp->surface);
}
