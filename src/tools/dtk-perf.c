/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * dtk-perf — microbenchmark and damage-rendering harness for DTK graphics.
 *
 * Modes:
 *   paint      solid opaque + uniform-alpha rect tiles covering the surface
 *   roundrect  grid of anti-aliased rounded rectangles
 *   text       bitmap text lines covering the surface
 *   scroll     simulated list scroll (fills + text, clipped partial rows)
 *   present    direct vs copied presentation of dirty rects across double buffers
 *   widgets    full GtkWindow repaint through snapshot + GSK + headless present
 *   damage     incremental button state change through the damage path
 *
 * All timings use g_get_monotonic_time() (microseconds) and are designed to
 * be deterministic on the headless backend.  Run under `perf stat` or
 * `perf record -e cpu-clock` for profiling (see PERF.md).
 */
#include "paint-private.h"

#include <adwaita.h>
#include <gtk/gtk.h>
#include "gdk-private.h"
#include "dtk-animation.h"
#include <gdk/gdkheadless.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Optional runtime scalar toggle added with the optimized kernels.  Kept as
 * a weak reference so this harness also builds against older trees. */
extern void dtk_paint_set_scalar_mode(gboolean scalar) __attribute__((weak));

typedef struct {
	const char *mode;
	int frames;
	int warmup;
	int width;
	int height;
	gboolean scalar;
} PerfOptions;

static gboolean parse_int(const char *s, int *out)
{
	char *end = NULL;
	long v = strtol(s, &end, 10);
	if (!end || *end != '\0' || v <= 0 || v > 1000000)
		return FALSE;
	*out = (int)v;
	return TRUE;
}

static void usage(const char *argv0)
{
	fprintf(stderr,
		"usage: %s [--mode paint|roundrect|text|scroll|present|present-copy|present-direct|widgets|damage|anim|layer|all]\n"
		"          [--frames N] [--warmup N] [--width W] [--height H] [--scalar]\n",
		argv0);
}

static void report(const char *mode, const PerfOptions *opt, gint64 total_us,
		   double extra_metric, const char *extra_name)
{
	double ms = (double)total_us / 1000.0;
	double ms_frame = ms / opt->frames;
	double ns_pixel = (double)total_us * 1000.0 /
			  ((double)opt->width * (double)opt->height * opt->frames);
	printf("%-9s frames=%d size=%dx%d scalar=%d total_ms=%.3f ms_per_frame=%.4f "
	       "ns_per_pixel=%.3f",
	       mode, opt->frames, opt->width, opt->height, opt->scalar ? 1 : 0, ms,
	       ms_frame, ns_pixel);
	if (extra_name)
		printf(" %s=%.3f", extra_name, extra_metric);
	printf("\n");
}

/* ------------------------------------------------------------------ */
/* Direct paint benchmarks                                             */
/* ------------------------------------------------------------------ */

static void paint_frame(DtkPaintSurface *s, DtkPaintCanvas *canvas)
{
	dtk_paint_surface_clear(s, 0xff202020u);
	dtk_canvas_init(canvas, s);
	const int tile = 32;
	int row = 0;
	for (int y = 0; y < s->height; y += tile, row++) {
		int col = 0;
		for (int x = 0; x < s->width; x += tile, col++) {
			guint32 color;
			if (((row + col) & 1) == 0)
				color = 0xff000000u | (((guint32)(col * 37) & 0xffu) << 16) |
					(((guint32)(row * 53) & 0xffu) << 8) | 0x80u;
			else
				color = 0x80ff8000u | (((guint32)(col * 19) & 0x7fu) << 8);
			dtk_canvas_fill_rect(canvas, (float)x, (float)y, (float)tile,
					     (float)tile, color);
		}
	}
}

static void bench_paint(const PerfOptions *opt)
{
	DtkPaintSurface *s = dtk_paint_surface_new(opt->width, opt->height,
						  DTK_PAINT_ARGB8888);
	DtkPaintCanvas canvas;
	for (int i = 0; i < opt->warmup; i++)
		paint_frame(s, &canvas);
	gint64 t0 = g_get_monotonic_time();
	for (int i = 0; i < opt->frames; i++)
		paint_frame(s, &canvas);
	gint64 dt = g_get_monotonic_time() - t0;
	report("paint", opt, dt, 0.0, NULL);
	dtk_paint_surface_free(s);
}

static void roundrect_frame(DtkPaintSurface *s, DtkPaintCanvas *canvas)
{
	dtk_paint_surface_clear(s, 0xff181818u);
	dtk_canvas_init(canvas, s);
	const int cw = 48, ch = 40;
	int row = 0;
	for (int y = 2; y + 32 <= s->height; y += ch, row++) {
		int col = 0;
		for (int x = 2; x + 40 <= s->width; x += cw, col++) {
			guint32 color = ((row + col) & 1) ? 0xff3584e4u : 0xff303030u;
			dtk_canvas_fill_rounded_rect(canvas, (float)x, (float)y, 40.0f,
						     32.0f, 8.0f, color);
		}
	}
}

static void bench_roundrect(const PerfOptions *opt)
{
	DtkPaintSurface *s = dtk_paint_surface_new(opt->width, opt->height,
						  DTK_PAINT_ARGB8888);
	DtkPaintCanvas canvas;
	for (int i = 0; i < opt->warmup; i++)
		roundrect_frame(s, &canvas);
	gint64 t0 = g_get_monotonic_time();
	for (int i = 0; i < opt->frames; i++)
		roundrect_frame(s, &canvas);
	gint64 dt = g_get_monotonic_time() - t0;
	report("roundrect", opt, dt, 0.0, NULL);
	dtk_paint_surface_free(s);
}

static void text_line_build(char *buf, gsize size, int cols, int salt)
{
	static const char *pattern =
		"The quick brown fox jumps over the lazy dog 0123456789 ABCDEFGHIJKLMNOPQRSTUVWXYZ";
	gsize plen = strlen(pattern);
	if (cols < 1)
		cols = 1;
	if ((gsize)cols >= size)
		cols = (int)size - 1;
	for (int i = 0; i < cols; i++)
		buf[i] = pattern[(i + salt) % (int)plen];
	buf[cols] = '\0';
}

static void text_frame(DtkPaintSurface *s, DtkPaintCanvas *canvas)
{
	dtk_paint_surface_clear(s, 0xff242424u);
	dtk_canvas_init(canvas, s);
	int cols = s->width / DTK_FONT_ADVANCE - 1;
	if (cols > 90)
		cols = 90;
	char line[128];
	text_line_build(line, sizeof(line), cols, 0);
	for (int y = 0; y + DTK_FONT_LINE_HEIGHT <= s->height; y += DTK_FONT_LINE_HEIGHT)
		dtk_canvas_draw_text(canvas, line, 4.0f, (float)y, 0xffffffffu);
}

static void bench_text(const PerfOptions *opt)
{
	DtkPaintSurface *s = dtk_paint_surface_new(opt->width, opt->height,
						  DTK_PAINT_ARGB8888);
	DtkPaintCanvas canvas;
	for (int i = 0; i < opt->warmup; i++)
		text_frame(s, &canvas);
	gint64 t0 = g_get_monotonic_time();
	for (int i = 0; i < opt->frames; i++)
		text_frame(s, &canvas);
	gint64 dt = g_get_monotonic_time() - t0;
	report("text", opt, dt, 0.0, NULL);
	dtk_paint_surface_free(s);
}

static void scroll_frame(DtkPaintSurface *s, DtkPaintCanvas *canvas, int offset)
{
	dtk_paint_surface_clear(s, 0xff242424u);
	dtk_canvas_init(canvas, s);
	const int row_h = 20;
	const int total_rows = 200;
	int total_h = total_rows * row_h;
	for (int i = 0; i < total_rows; i++) {
		int y = i * row_h - offset;
		if (y + row_h <= 0)
			continue;
		if (y >= s->height)
			break;
		guint32 bg = (i & 1) ? 0xff2d2d2du : 0xff303030u;
		dtk_canvas_fill_rect(canvas, 0.0f, (float)y, (float)s->width,
				     (float)row_h, bg);
		char line[64];
		snprintf(line, sizeof(line), "Row %03d: list content %d", i, i * 7);
		dtk_canvas_draw_text(canvas, line, 8.0f, (float)(y + 2), 0xffeeeeeeu);
	}
	if (total_h <= 0)
		(void)offset;
}

static void bench_scroll(const PerfOptions *opt)
{
	DtkPaintSurface *s = dtk_paint_surface_new(opt->width, opt->height,
						  DTK_PAINT_ARGB8888);
	DtkPaintCanvas canvas;
	const int row_h = 20;
	const int total_rows = 200;
	int span = total_rows * row_h;
	for (int i = 0; i < opt->warmup; i++)
		scroll_frame(s, &canvas, (i * 4) % span);
	gint64 t0 = g_get_monotonic_time();
	for (int i = 0; i < opt->frames; i++)
		scroll_frame(s, &canvas, ((opt->warmup + i) * 4) % span);
	gint64 dt = g_get_monotonic_time() - t0;
	report("scroll", opt, dt, 0.0, NULL);
	dtk_paint_surface_free(s);
}

/* ------------------------------------------------------------------ */
/* Presentation benchmark: full copy vs direct double-buffered target   */
/* ------------------------------------------------------------------ */

static void present_dirty_frame(DtkPaintSurface *surface, int frame, const DtkRect *dirty)
{
	dtk_paint_surface_clear_rect(surface, dirty, 0xff202020u);
	DtkPaintCanvas canvas;
	dtk_canvas_init_with_clip(&canvas, surface, dirty);
	guint32 color = 0xff000000u | (((guint32)(frame * 53) & 0xffu) << 16) |
			(((guint32)(frame * 29) & 0xffu) << 8) | 0x60u;
	dtk_canvas_fill_rect(&canvas, (float)(dirty->x + 4), (float)(dirty->y + 4),
			     (float)(dirty->width - 8), (float)(dirty->height - 8), color);
}

static void report_present(const char *name, const PerfOptions *opt, gint64 total_us,
			   gdouble copy_px)
{
	double ms = (double)total_us / 1000.0;
	double ms_frame = ms / opt->frames;
	double ns_pixel = (double)total_us * 1000.0 /
			  ((double)opt->width * (double)opt->height * opt->frames);
	printf("%-14s frames=%d size=%dx%d scalar=%d total_ms=%.3f ms_per_frame=%.4f "
	       "ns_per_pixel=%.3f copy_px_per_frame=%.0f\n",
	       name, opt->frames, opt->width, opt->height, opt->scalar ? 1 : 0, ms,
	       ms_frame, ns_pixel, copy_px);
}

static void bench_present(const PerfOptions *opt, gboolean do_copy, gboolean do_direct)
{
	DtkPaintSurface *target = dtk_paint_surface_new(opt->width, opt->height,
							DTK_PAINT_ARGB8888);
	DtkPaintSurface *buf[2] = {
		dtk_paint_surface_new(opt->width, opt->height, DTK_PAINT_ARGB8888),
		dtk_paint_surface_new(opt->width, opt->height, DTK_PAINT_ARGB8888),
	};
	dtk_paint_surface_clear(target, 0xff202020u);
	dtk_paint_surface_clear(buf[0], 0xff202020u);
	dtk_paint_surface_clear(buf[1], 0xff202020u);
	const int dirty_w = 160, dirty_h = 96;
	DtkRect dirty = { (opt->width - dirty_w) / 2, (opt->height - dirty_h) / 2,
			  dirty_w, dirty_h };
	/* Copy path: render partial damage into a persistent target, then copy
	 * the full target into the alternating front buffer (old Wayland). */
	if (do_copy) {
		for (int i = 0; i < opt->warmup; i++) {
			int f = i;
			present_dirty_frame(target, f, &dirty);
			dtk_paint_surface_copy(buf[f & 1], target, NULL);
		}
		gint64 t0 = g_get_monotonic_time();
		for (int i = 0; i < opt->frames; i++) {
			int f = opt->warmup + i;
			present_dirty_frame(target, f, &dirty);
			dtk_paint_surface_copy(buf[f & 1], target, NULL);
		}
		gint64 dt_copy = g_get_monotonic_time() - t0;
		report_present("present-copy", opt, dt_copy,
			       (double)opt->width * (double)opt->height);
	}

	/* Direct path: synchronize the previous frame's dirty rect from the
	 * latest complete buffer into the alternating stale buffer, then render
	 * the new dirty rect directly into that buffer (new Wayland strategy). */
	if (do_direct) {
		for (int i = 0; i < opt->warmup; i++) {
			int f = i;
			int back = f & 1;
			dtk_paint_surface_copy(buf[back], buf[1 - back], &dirty);
			present_dirty_frame(buf[back], f, &dirty);
		}
		gint64 t0 = g_get_monotonic_time();
		for (int i = 0; i < opt->frames; i++) {
			int f = opt->warmup + i;
			int back = f & 1;
			dtk_paint_surface_copy(buf[back], buf[1 - back], &dirty);
			present_dirty_frame(buf[back], f, &dirty);
		}
		gint64 dt_direct = g_get_monotonic_time() - t0;
		report_present("present-direct", opt, dt_direct,
			       (double)dirty.width * (double)dirty.height);
	}

	dtk_paint_surface_free(target);
	dtk_paint_surface_free(buf[0]);
	dtk_paint_surface_free(buf[1]);
}

/* ------------------------------------------------------------------ */
/* Widget tree benchmarks (headless GDK + GTK + GSK)                   */
/* ------------------------------------------------------------------ */

static GtkWidget *build_widget_tree(int width, int height, GtkWidget **out_button)
{
	GtkWidget *window = gtk_window_new();
	gtk_window_set_title(GTK_WINDOW(window), "dtk-perf");
	gtk_window_set_default_size(GTK_WINDOW(window), width, height);

	GtkWidget *vbox = gtk_box_new(GTK_ORIENTATION_VERTICAL, 8);
	gtk_widget_set_hexpand(vbox, TRUE);
	gtk_widget_set_vexpand(vbox, TRUE);
	GtkWidget *title = gtk_label_new("DTK perf widget tree");
	gtk_box_append(GTK_BOX(vbox), title);

	const int ncols = 4, nrows = 6;
	for (int r = 0; r < nrows; r++) {
		GtkWidget *row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
		gtk_widget_set_hexpand(row, TRUE);
		for (int c = 0; c < ncols; c++) {
			GtkWidget *cell = gtk_box_new(GTK_ORIENTATION_VERTICAL, 4);
			gtk_widget_set_hexpand(cell, TRUE);
			char text[64];
			snprintf(text, sizeof(text), "Cell %d,%d", r, c);
			GtkWidget *label = gtk_label_new(text);
			gtk_box_append(GTK_BOX(cell), label);
			snprintf(text, sizeof(text), "Button %d,%d", r, c);
			GtkWidget *button = gtk_button_new_with_label(text);
			gtk_box_append(GTK_BOX(cell), button);
			if (r == 0 && c == 0 && out_button)
				*out_button = button;
			gtk_box_append(GTK_BOX(row), cell);
		}
		gtk_box_append(GTK_BOX(vbox), row);
	}
	gtk_window_set_child(GTK_WINDOW(window), vbox);
	return window;
}

static void bench_widgets(const PerfOptions *opt)
{
	GtkWidget *window = build_widget_tree(opt->width, opt->height, NULL);
	gtk_window_present(GTK_WINDOW(window));
	GdkSurface *surface = gtk_window_get_surface(GTK_WINDOW(window));
	GdkDisplay *display = gdk_surface_get_display(surface);
	gdk_display_sync(display);
	for (int i = 0; i < opt->warmup; i++) {
		gtk_widget_queue_draw(window);
		gdk_display_sync(display);
	}
	gint64 t0 = g_get_monotonic_time();
	for (int i = 0; i < opt->frames; i++) {
		gtk_widget_queue_draw(window);
		gdk_display_sync(display);
	}
	gint64 dt = g_get_monotonic_time() - t0;
	report("widgets", opt, dt, 0.0, NULL);
	gtk_window_destroy(GTK_WINDOW(window));
}

static void bench_damage(const PerfOptions *opt)
{
	GtkWidget *button = NULL;
	GtkWidget *window = build_widget_tree(opt->width, opt->height, &button);
	gtk_window_present(GTK_WINDOW(window));
	GdkSurface *surface = gtk_window_get_surface(GTK_WINDOW(window));
	GdkDisplay *display = gdk_surface_get_display(surface);
	gdk_display_sync(display);
	for (int i = 0; i < opt->warmup; i++) {
		gtk_widget_set_state_flags(button, GTK_STATE_FLAG_PRELIGHT, (i & 1) != 0);
		gdk_display_sync(display);
	}
	gint64 total_damage_px = 0;
	guint damage_frames = 0;
	gint64 t0 = g_get_monotonic_time();
	for (int i = 0; i < opt->frames; i++) {
		gtk_widget_set_state_flags(button, GTK_STATE_FLAG_PRELIGHT, (i & 1) != 0);
		gdk_display_sync(display);
		GdkRectangle dmg;
		if (gdk_headless_surface_get_last_damage(surface, &dmg)) {
			total_damage_px += (gint64)dmg.width * (gint64)dmg.height;
			damage_frames++;
		}
	}
	gint64 dt = g_get_monotonic_time() - t0;
	double avg_px = damage_frames ? (double)total_damage_px / damage_frames : 0.0;
	double ns_damage_px = total_damage_px > 0 ?
				      (double)dt * 1000.0 / (double)total_damage_px : 0.0;
	gint64 full_px = (gint64)opt->width * opt->height;
	printf("%-9s frames=%d size=%dx%d scalar=%d total_ms=%.3f ms_per_frame=%.4f "
	       "ns_per_damage_pixel=%.3f avg_damage_px=%.1f damage_frac=%.4f\n",
	       "damage", opt->frames, opt->width, opt->height, opt->scalar ? 1 : 0,
	       (double)dt / 1000.0, (double)dt / 1000.0 / opt->frames, ns_damage_px,
	       avg_px, full_px > 0 ? avg_px / (double)full_px : 0.0);
	gtk_window_destroy(GTK_WINDOW(window));
}

/* ------------------------------------------------------------------ */
/* Animation/compositor scenarios                                      */
/* ------------------------------------------------------------------ */

static GtkWidget *perf_solid_new(guint32 argb, int w, int h)
{
	/* Use a plain GtkBox with CSS background for scenario pages. */
	GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
	gtk_widget_set_size_request(box, w, h);
	gtk_widget_set_hexpand(box, TRUE);
	gtk_widget_set_vexpand(box, TRUE);
	char css[96];
	snprintf(css, sizeof(css), "box { background-color: #%06x; }", argb & 0xffffffu);
	GtkCssProvider *provider = gtk_css_provider_new();
	gtk_css_provider_load_from_data(provider, css, -1);
	gtk_style_context_add_provider(gtk_widget_get_style_context(box),
				       GTK_STYLE_PROVIDER(provider),
				       GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
	g_object_unref(provider);
	return box;
}

static void anim_report(const char *name, const PerfOptions *opt, gint64 total_us,
			gint64 total_damage_px, guint damage_frames)
{
	double ms_frame = (double)total_us / 1000.0 / (double)opt->frames;
	double avg_damage = damage_frames ? (double)total_damage_px / damage_frames : 0.0;
	double full_px = (double)opt->width * (double)opt->height;
	double ns_damage = total_damage_px > 0 ?
				   (double)total_us * 1000.0 / (double)total_damage_px : 0.0;
	printf("%-13s frames=%d size=%dx%d scalar=%d total_ms=%.3f ms_per_frame=%.4f "
	       "avg_damage_px=%.1f damage_frac=%.4f ns_per_damage_pixel=%.3f\n",
	       name, opt->frames, opt->width, opt->height, opt->scalar ? 1 : 0,
	       (double)total_us / 1000.0, ms_frame, avg_damage, full_px > 0 ? avg_damage / full_px : 0.0,
	       ns_damage);
}

typedef void (*AnimSetupFunc)(GtkWidget **out_window, gpointer *state);
typedef void (*AnimStepFunc)(GtkWidget *window, GdkSurface *surface, gpointer state, int frame);
typedef void (*AnimCleanupFunc)(GtkWidget *window, gpointer state);

static void run_anim_scenario(const char *name, const PerfOptions *opt,
			      AnimSetupFunc setup, AnimStepFunc step,
			      AnimCleanupFunc cleanup)
{
	GtkWidget *window = NULL;
	gpointer state = NULL;
	setup(&window, &state);
	gtk_window_set_default_size(GTK_WINDOW(window), opt->width, opt->height);
	gtk_window_present(GTK_WINDOW(window));
	GdkSurface *surface = gtk_window_get_surface(GTK_WINDOW(window));
	GdkDisplay *display = gdk_surface_get_display(surface);
	gdk_display_sync(display);
	GdkFrameClock *clock = gdk_surface_get_frame_clock(surface);
	dtk_frame_clock_set_time(clock, 1000000);
	gint64 total_us = 0, total_damage_px = 0;
	guint damage_frames = 0;
	for (int i = 0; i < opt->warmup; i++) {
		step(window, surface, state, -1 - i);
		dtk_frame_clock_advance_by(clock, 16667);
	}
	for (int i = 0; i < opt->frames; i++) {
		step(window, surface, state, i);
		gint64 t0 = g_get_monotonic_time();
		dtk_frame_clock_advance_by(clock, 16667);
		total_us += g_get_monotonic_time() - t0;
		GdkRectangle dmg;
		if (gdk_headless_surface_get_last_damage(surface, &dmg)) {
			total_damage_px += (gint64)dmg.width * (gint64)dmg.height;
			damage_frames++;
		}
	}
	anim_report(name, opt, total_us, total_damage_px, damage_frames);
	cleanup(window, state);
	gtk_window_destroy(GTK_WINDOW(window));
	gdk_display_sync(display);
}

/* --- stack crossfade / slide --- */
typedef struct {
	GtkWidget *stack;
	GtkWidget *a;
	GtkWidget *b;
	int mode; /* 0 crossfade, 1 slide */
} AnimStackState;

static void anim_stack_setup(GtkWidget **out_window, gpointer *out_state)
{
	AnimStackState *st = g_new0(AnimStackState, 1);
	st->stack = gtk_stack_new();
	gtk_widget_set_size_request(st->stack, 320, 240);
	gtk_widget_set_halign(st->stack, GTK_ALIGN_START);
	gtk_widget_set_valign(st->stack, GTK_ALIGN_START);
	st->a = perf_solid_new(0xff0000u, 320, 240);
	st->b = perf_solid_new(0xff00ff00u, 320, 240);
	gtk_stack_add_named(GTK_STACK(st->stack), st->a, "a");
	gtk_stack_add_named(GTK_STACK(st->stack), st->b, "b");
	gtk_stack_set_transition_duration(GTK_STACK(st->stack), 200);
	GtkWidget *host = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
	gtk_box_append(GTK_BOX(host), st->stack);
	*out_window = gtk_window_new();
	gtk_window_set_child(GTK_WINDOW(*out_window), host);
	*out_state = st;
}

static void anim_stack_slide_setup(GtkWidget **out_window, gpointer *out_state)
{
	anim_stack_setup(out_window, out_state);
	((AnimStackState *)*out_state)->mode = 1;
}

static void anim_stack_step(GtkWidget *window, GdkSurface *surface, gpointer data, int frame)
{
	(void)window;
	(void)frame;
	AnimStackState *st = data;
	(void)surface;
	/* Toggle every 14 frames, or whenever idle for warmup negative. */
	int idx = frame < 0 ? (-frame) : frame;
	GtkStackTransitionType type = st->mode ? GTK_STACK_TRANSITION_TYPE_SLIDE_LEFT :
						 GTK_STACK_TRANSITION_TYPE_CROSSFADE;
	gtk_stack_set_transition_type(GTK_STACK(st->stack), type);
	if (idx % 14 == 0) {
		const char *next = g_strcmp0(gtk_stack_get_visible_child_name(
						     GTK_STACK(st->stack)), "a") == 0 ?
					   "b" : "a";
		gtk_stack_set_visible_child_name(GTK_STACK(st->stack), next);
	}
}

static void anim_stack_cleanup(GtkWidget *window, gpointer data)
{
	(void)window;
	g_free(data);
}

/* --- navigation slide --- */
typedef struct {
	AdwNavigationView *nav;
	AdwNavigationPage *p1;
	AdwNavigationPage *p2;
	gboolean pushed;
	int cycle;
} AnimNavState;

static void anim_nav_setup(GtkWidget **out_window, gpointer *out_state)
{
	AnimNavState *st = g_new0(AnimNavState, 1);
	st->nav = ADW_NAVIGATION_VIEW(adw_navigation_view_new());
	st->p1 = adw_navigation_page_new(perf_solid_new(0xff0000u, 100, 80), "One");
	st->p2 = adw_navigation_page_new(perf_solid_new(0xff00ff00u, 100, 80), "Two");
	adw_navigation_view_add(st->nav, st->p1);
	adw_navigation_view_add(st->nav, st->p2);
	*out_window = gtk_window_new();
	gtk_window_set_child(GTK_WINDOW(*out_window), GTK_WIDGET(st->nav));
	*out_state = st;
}

static void anim_nav_step(GtkWidget *window, GdkSurface *surface, gpointer data, int frame)
{
	(void)window;
	(void)surface;
	AnimNavState *st = data;
	int idx = frame < 0 ? -frame : frame;
	if (idx % 16 == 0) {
		if (st->pushed)
			adw_navigation_view_pop(st->nav);
		else
			adw_navigation_view_push(st->nav, st->p2);
		st->pushed = !st->pushed;
	}
}

static void anim_nav_cleanup(GtkWidget *window, gpointer data)
{
	(void)window;
	g_free(data);
}

/* --- dialog fade/scale --- */
typedef struct {
	AdwDialog *dialog;
	GtkWidget *parent;
	gboolean open;
} AnimDialogState;

static void anim_dialog_setup(GtkWidget **out_window, gpointer *out_state)
{
	AnimDialogState *st = g_new0(AnimDialogState, 1);
	GtkWidget *window = gtk_window_new();
	GtkWidget *bg = perf_solid_new(0xff202020u, 100, 80);
	gtk_window_set_child(GTK_WINDOW(window), bg);
	st->parent = bg;
	st->dialog = adw_dialog_new();
	adw_dialog_set_child(st->dialog, perf_solid_new(0xff2266eeu, 80, 50));
	adw_dialog_set_content_width(st->dialog, 120);
	adw_dialog_set_content_height(st->dialog, 70);
	g_object_ref_sink(st->dialog);
	*out_window = window;
	*out_state = st;
}

static void anim_dialog_step(GtkWidget *window, GdkSurface *surface, gpointer data, int frame)
{
	(void)window;
	(void)surface;
	AnimDialogState *st = data;
	int idx = frame < 0 ? -frame : frame;
	if (idx % 18 == 0) {
		if (st->open) {
			adw_dialog_force_close(st->dialog);
			st->open = FALSE;
		} else {
			adw_dialog_present(st->dialog, st->parent);
			st->open = TRUE;
		}
	}
}

static void anim_dialog_cleanup(GtkWidget *window, gpointer data)
{
	(void)window;
	AnimDialogState *st = data;
	if (st->open)
		adw_dialog_force_close(st->dialog);
	g_object_unref(st->dialog);
	g_free(st);
}

/* --- toast slide --- */
typedef struct {
	GtkWidget *overlay;
	AdwToast *toast; /* owned ref while active */
	int last_cycle;
} AnimToastState;

static void anim_toast_setup(GtkWidget **out_window, gpointer *out_state)
{
	AnimToastState *st = g_new0(AnimToastState, 1);
	st->overlay = adw_toast_overlay_new();
	adw_toast_overlay_set_child(ADW_TOAST_OVERLAY(st->overlay),
				    perf_solid_new(0xff333333u, 100, 80));
	*out_window = gtk_window_new();
	gtk_window_set_child(GTK_WINDOW(*out_window), st->overlay);
	*out_state = st;
}

static void anim_toast_step(GtkWidget *window, GdkSurface *surface, gpointer data, int frame)
{
	(void)window;
	(void)surface;
	AnimToastState *st = data;
	int idx = frame < 0 ? -frame : frame;
	if (idx / 16 != st->last_cycle || frame < 0) {
		st->last_cycle = idx / 16;
		if (st->toast) {
			adw_toast_dismiss(st->toast);
			g_object_unref(st->toast);
			st->toast = NULL;
		}
		AdwToast *t = adw_toast_new("Toast benchmark");
		adw_toast_set_timeout(t, 0);
		g_object_ref(t);
		adw_toast_overlay_add_toast(ADW_TOAST_OVERLAY(st->overlay), t);
		st->toast = t;
	}
}

static void anim_toast_cleanup(GtkWidget *window, gpointer data)
{
	(void)window;
	AnimToastState *st = data;
	adw_toast_overlay_dismiss_all(ADW_TOAST_OVERLAY(st->overlay));
	g_clear_object(&st->toast);
	g_free(st);
}

/* --- popover fade/scale --- */
typedef struct {
	GtkWidget *anchor;
	GtkWidget *popover;
	gboolean open;
} AnimPopoverState;

static void anim_popover_setup(GtkWidget **out_window, gpointer *out_state)
{
	AnimPopoverState *st = g_new0(AnimPopoverState, 1);
	GtkWidget *window = gtk_window_new();
	GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
	st->anchor = gtk_button_new_with_label("Anchor");
	gtk_widget_set_halign(st->anchor, GTK_ALIGN_START);
	gtk_widget_set_valign(st->anchor, GTK_ALIGN_START);
	gtk_box_append(GTK_BOX(box), st->anchor);
	gtk_window_set_child(GTK_WINDOW(window), box);
	st->popover = gtk_popover_new();
	gtk_popover_set_child(GTK_POPOVER(st->popover), gtk_label_new("Popover"));
	g_object_ref_sink(st->popover);
	gtk_widget_set_parent(st->popover, st->anchor);
	*out_window = window;
	*out_state = st;
}

static void anim_popover_step(GtkWidget *window, GdkSurface *surface, gpointer data,
			      int frame)
{
	(void)window;
	(void)surface;
	AnimPopoverState *st = data;
	int idx = frame < 0 ? -frame : frame;
	if (idx % 12 == 0) {
		if (st->open) {
			gtk_popover_popdown(GTK_POPOVER(st->popover));
			st->open = FALSE;
		} else {
			gtk_popover_popup(GTK_POPOVER(st->popover));
			st->open = TRUE;
		}
	}
}

static void anim_popover_cleanup(GtkWidget *window, gpointer data)
{
	(void)window;
	AnimPopoverState *st = data;
	g_object_unref(st->popover);
	g_free(st);
}

/* --- carousel snap --- */
typedef struct {
	AdwCarousel *carousel;
	GtkWidget *pages[3];
	int current;
	int last_cycle;
} AnimCarouselState;

static void anim_carousel_setup(GtkWidget **out_window, gpointer *out_state)
{
	AnimCarouselState *st = g_new0(AnimCarouselState, 1);
	st->carousel = ADW_CAROUSEL(adw_carousel_new());
	guint32 colors[3] = { 0xff0000u, 0xff00ff00u, 0xff0000ffu };
	for (int i = 0; i < 3; i++) {
		st->pages[i] = perf_solid_new(colors[i], 100, 80);
		adw_carousel_append(st->carousel, st->pages[i]);
	}
	*out_window = gtk_window_new();
	gtk_window_set_child(GTK_WINDOW(*out_window), GTK_WIDGET(st->carousel));
	*out_state = st;
}

static void anim_carousel_step(GtkWidget *window, GdkSurface *surface, gpointer data,
			       int frame)
{
	(void)window;
	(void)surface;
	AnimCarouselState *st = data;
	int idx = frame < 0 ? -frame : frame;
	if (idx / 24 != st->last_cycle) {
		st->last_cycle = idx / 24;
		st->current = (st->current + 1) % 3;
		adw_carousel_scroll_to(st->carousel, st->pages[st->current], TRUE);
	}
}

static void anim_carousel_cleanup(GtkWidget *window, gpointer data)
{
	(void)window;
	g_free(data);
}

/* --- CSS transition --- */
typedef struct {
	GtkWidget *button;
	GtkCssProvider *provider;
} AnimCssState;

static void anim_css_setup(GtkWidget **out_window, gpointer *out_state)
{
	AnimCssState *st = g_new0(AnimCssState, 1);
	st->button = gtk_button_new_with_label("CSS");
	gtk_widget_set_halign(st->button, GTK_ALIGN_CENTER);
	gtk_widget_set_valign(st->button, GTK_ALIGN_CENTER);
	st->provider = gtk_css_provider_new();
	gtk_css_provider_load_from_data(st->provider,
		"button { background-color: #113355; color: #ffffff; border-width: 0;"
		" transition: background-color 180ms linear, color 180ms ease, opacity 180ms linear; }"
		"button:hover { background-color: #ff8800; color: #001122; opacity: 0.6; }",
		-1);
	gtk_style_context_add_provider(gtk_widget_get_style_context(st->button),
				       GTK_STYLE_PROVIDER(st->provider),
				       GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
	gtk_widget_set_size_request(st->button, 120, 40);
	GtkWidget *host = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
	gtk_widget_set_halign(st->button, GTK_ALIGN_CENTER);
	gtk_widget_set_valign(st->button, GTK_ALIGN_CENTER);
	gtk_box_append(GTK_BOX(host), st->button);
	*out_window = gtk_window_new();
	gtk_window_set_child(GTK_WINDOW(*out_window), host);
	*out_state = st;
}

static void anim_css_step(GtkWidget *window, GdkSurface *surface, gpointer data, int frame)
{
	(void)window;
	(void)surface;
	AnimCssState *st = data;
	int idx = frame < 0 ? -frame : frame;
	if (idx % 12 == 0)
		gtk_widget_set_state_flags(st->button, GTK_STATE_FLAG_PRELIGHT,
					   (idx / 12) % 2 == 0);
}

static void anim_css_cleanup(GtkWidget *window, gpointer data)
{
	(void)window;
	AnimCssState *st = data;
	g_object_unref(st->provider);
	g_free(st);
}

static void bench_anim(const PerfOptions *opt)
{
	run_anim_scenario("anim-stack", opt, anim_stack_setup, anim_stack_step,
			  anim_stack_cleanup);
	run_anim_scenario("anim-stack-slide", opt, anim_stack_slide_setup, anim_stack_step,
			  anim_stack_cleanup);
	run_anim_scenario("anim-nav", opt, anim_nav_setup, anim_nav_step, anim_nav_cleanup);
	run_anim_scenario("anim-dialog", opt, anim_dialog_setup, anim_dialog_step,
			  anim_dialog_cleanup);
	run_anim_scenario("anim-toast", opt, anim_toast_setup, anim_toast_step,
			  anim_toast_cleanup);
	run_anim_scenario("anim-popover", opt, anim_popover_setup, anim_popover_step,
			  anim_popover_cleanup);
	run_anim_scenario("anim-carousel", opt, anim_carousel_setup, anim_carousel_step,
			  anim_carousel_cleanup);
	run_anim_scenario("anim-css", opt, anim_css_setup, anim_css_step, anim_css_cleanup);
}

/* --- cached layer composite kernel microbench --- */
static void bench_layer(const PerfOptions *opt)
{
	int lw = opt->width * 2 / 3, lh = opt->height * 2 / 3;
	if (lw < 8)
		lw = 8;
	if (lh < 8)
		lh = 8;
	DtkPaintSurface *layer = dtk_paint_surface_new(lw, lh, DTK_PAINT_ARGB8888);
	DtkPaintSurface *target = dtk_paint_surface_new(opt->width, opt->height,
							DTK_PAINT_ARGB8888);
	dtk_paint_surface_clear(layer, 0);
	DtkPaintCanvas lc;
	dtk_canvas_init(&lc, layer);
	for (int y = 0; y < lh; y += 16)
		dtk_canvas_fill_rect(&lc, 0, (float)y, (float)lw, 16.0f,
				     (y / 16 & 1) ? 0xff4488ccu : 0xcc224466u);
	dtk_paint_surface_clear(target, 0xff202020u);
	const int frames = opt->frames;
	gint64 t0 = g_get_monotonic_time();
	for (int i = 0; i < frames; i++) {
		DtkPaintCanvas canvas;
		dtk_canvas_init(&canvas, target);
		float t = (float)(i % 16) / 16.0f;
		float dx = 16.0f + t * 40.0f;
		float dy = 12.0f + t * 20.0f;
		dtk_canvas_draw_surface_scaled(&canvas, layer, dx + 0.5f, dy + 0.5f,
					       (float)lw, (float)lh, 0.85f);
	}
	gint64 dt = g_get_monotonic_time() - t0;
	anim_report("layer-translate", opt, dt, 0, 0);
	t0 = g_get_monotonic_time();
	for (int i = 0; i < frames; i++) {
		DtkPaintCanvas canvas;
		dtk_canvas_init(&canvas, target);
		float t = (float)(i % 16) / 16.0f;
		float scale = 0.85f + 0.15f * t;
		float dw = (float)lw * scale;
		float dh = (float)lh * scale;
		dtk_canvas_draw_surface_scaled(&canvas, layer,
					       ((float)opt->width - dw) * 0.5f,
					       ((float)opt->height - dh) * 0.5f, dw, dh,
					       1.0f - 0.35f * t);
	}
	dt = g_get_monotonic_time() - t0;
	anim_report("layer-scale", opt, dt, 0, 0);
	dtk_paint_surface_free(layer);
	dtk_paint_surface_free(target);
}

int main(int argc, char **argv)
{
	PerfOptions opt = {
		.mode = "all",
		.frames = 120,
		.warmup = 10,
		.width = 640,
		.height = 480,
		.scalar = FALSE,
	};
	for (int i = 1; i < argc; i++) {
		if (strcmp(argv[i], "--mode") == 0 && i + 1 < argc) {
			opt.mode = argv[++i];
		} else if (strcmp(argv[i], "--frames") == 0 && i + 1 < argc) {
			if (!parse_int(argv[++i], &opt.frames)) {
				usage(argv[0]);
				return 2;
			}
		} else if (strcmp(argv[i], "--warmup") == 0 && i + 1 < argc) {
			if (!parse_int(argv[++i], &opt.warmup)) {
				usage(argv[0]);
				return 2;
			}
		} else if (strcmp(argv[i], "--width") == 0 && i + 1 < argc) {
			if (!parse_int(argv[++i], &opt.width)) {
				usage(argv[0]);
				return 2;
			}
		} else if (strcmp(argv[i], "--height") == 0 && i + 1 < argc) {
			if (!parse_int(argv[++i], &opt.height)) {
				usage(argv[0]);
				return 2;
			}
		} else if (strcmp(argv[i], "--scalar") == 0) {
			opt.scalar = TRUE;
		} else if (strcmp(argv[i], "--help") == 0 ||
			   strcmp(argv[i], "-h") == 0) {
			usage(argv[0]);
			return 0;
		} else {
			fprintf(stderr, "dtk-perf: unknown argument '%s'\n", argv[i]);
			usage(argv[0]);
			return 2;
		}
	}
	if (opt.scalar) {
		if (dtk_paint_set_scalar_mode)
			dtk_paint_set_scalar_mode(TRUE);
		else
			fprintf(stderr,
				"dtk-perf: --scalar unavailable in this build (compile-time "
				"scalar or runtime toggle missing)\n");
	}
	gboolean all = strcmp(opt.mode, "all") == 0;
	if (!all && strcmp(opt.mode, "paint") != 0 && strcmp(opt.mode, "roundrect") != 0 &&
	    strcmp(opt.mode, "text") != 0 && strcmp(opt.mode, "scroll") != 0 &&
	    strcmp(opt.mode, "present") != 0 && strcmp(opt.mode, "present-copy") != 0 &&
	    strcmp(opt.mode, "present-direct") != 0 && strcmp(opt.mode, "widgets") != 0 &&
	    strcmp(opt.mode, "damage") != 0 && strcmp(opt.mode, "anim") != 0 &&
	    strcmp(opt.mode, "layer") != 0) {
		fprintf(stderr, "dtk-perf: unknown mode '%s'\n", opt.mode);
		usage(argv[0]);
		return 2;
	}
	if (all || strcmp(opt.mode, "paint") == 0)
		bench_paint(&opt);
	if (all || strcmp(opt.mode, "roundrect") == 0)
		bench_roundrect(&opt);
	if (all || strcmp(opt.mode, "text") == 0)
		bench_text(&opt);
	if (all || strcmp(opt.mode, "scroll") == 0)
		bench_scroll(&opt);
	if (all || strcmp(opt.mode, "present") == 0 ||
	    strcmp(opt.mode, "present-copy") == 0 ||
	    strcmp(opt.mode, "present-direct") == 0) {
		gboolean copy_mode = strcmp(opt.mode, "present-direct") != 0;
		gboolean direct_mode = strcmp(opt.mode, "present-copy") != 0;
		bench_present(&opt, copy_mode, direct_mode);
	}
	if (all || strcmp(opt.mode, "widgets") == 0 || strcmp(opt.mode, "damage") == 0 ||
	    strcmp(opt.mode, "anim") == 0) {
		if (!gtk_init_check()) {
			fprintf(stderr, "dtk-perf: gtk_init_check failed (set "
					"GDK_BACKEND=headless)\n");
			return 1;
		}
		adw_init();
		if (all || strcmp(opt.mode, "widgets") == 0)
			bench_widgets(&opt);
		if (all || strcmp(opt.mode, "damage") == 0)
			bench_damage(&opt);
		if (all || strcmp(opt.mode, "anim") == 0)
			bench_anim(&opt);
	}
	if (all || strcmp(opt.mode, "layer") == 0)
		bench_layer(&opt);
	return 0;
}
