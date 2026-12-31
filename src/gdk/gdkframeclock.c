/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK GDK frame clock.
 *
 * Phase requests are accumulated in a bitmask. A GLib idle source on the
 * display's default main context advances pending clocks; tests can drive
 * frames deterministically with gdk_display_sync(). Each frame emits
 * flush-events, before-paint, update, layout, paint, resume-events and
 * after-paint in that order, mirroring upstream GdkFrameClock.
 */
#include "gdk-private.h"
#include "dtk-profiler.h"

G_DEFINE_TYPE(GdkFrameClock, gdk_frame_clock, G_TYPE_OBJECT)

DTK_PROFILER_COUNTER_DECL(dtk_gdk_frame_advances_counter);

static void gdk_frame_clock_class_init(GdkFrameClockClass *klass)
{
	(void)klass;
	static const char *signals[] = {
		"flush-events", "before-paint", "update", "layout",
		"paint",        "resume-events", "after-paint",
	};
	for (gsize i = 0; i < G_N_ELEMENTS(signals); i++)
		g_signal_new(signals[i], GDK_TYPE_FRAME_CLOCK, G_SIGNAL_RUN_LAST, 0, NULL, NULL,
			     NULL, G_TYPE_NONE, 0);
}

static void gdk_frame_clock_init(GdkFrameClock *self)
{
	(void)self;
}

GdkFrameClock *dtk_gdk_frame_clock_new(GdkSurface *surface)
{
	GdkFrameClock *clock = g_object_new(GDK_TYPE_FRAME_CLOCK, NULL);
	clock->display = surface ? surface->display : NULL;
	clock->surface = surface;
	clock->requested_phases = 0;
	clock->frame_counter = 0;
	clock->frame_time = g_get_monotonic_time();
	clock->updating = FALSE;
	return clock;
}

gint64 gdk_frame_clock_get_frame_time(GdkFrameClock *self)
{
	g_return_val_if_fail(GDK_IS_FRAME_CLOCK(self), 0);
	/* Real displays use wall-clock frame time so timers started while the
	 * clock is idle never see a stale timestamp from a previous frame.
	 * Deterministic tests opt into virtual time via advance_by()/set_time(). */
	if (!self->virtual_time && self->advance_step_us == 0)
		return g_get_monotonic_time();
	return self->frame_time;
}

void gdk_frame_clock_request_phase(GdkFrameClock *self, GdkFrameClockPhase phase)
{
	g_return_if_fail(GDK_IS_FRAME_CLOCK(self));
	if (phase == GDK_FRAME_CLOCK_PHASE_NONE)
		return;
	/* Match upstream GdkFrameClock: requesting any paint-related phase
	 * pulls in before-paint/update so widget ticks and animations run too. */
	if (phase & (GDK_FRAME_CLOCK_PHASE_BEFORE_PAINT | GDK_FRAME_CLOCK_PHASE_UPDATE |
		     GDK_FRAME_CLOCK_PHASE_LAYOUT | GDK_FRAME_CLOCK_PHASE_PAINT))
		self->requested_phases |= GDK_FRAME_CLOCK_PHASE_BEFORE_PAINT |
					   GDK_FRAME_CLOCK_PHASE_UPDATE;
	if (phase & GDK_FRAME_CLOCK_PHASE_UPDATE)
		self->explicit_update = TRUE;
	self->requested_phases |= (guint)phase;
	if (self->display)
		dtk_gdk_display_schedule_frames(self->display);
}

void gdk_frame_clock_begin_updating(GdkFrameClock *self)
{
	g_return_if_fail(GDK_IS_FRAME_CLOCK(self));
	self->updating = TRUE;
}

void gdk_frame_clock_end_updating(GdkFrameClock *self)
{
	g_return_if_fail(GDK_IS_FRAME_CLOCK(self));
	self->updating = FALSE;
}

gint64 gdk_frame_clock_get_frame_counter(GdkFrameClock *frame_clock)
{
	g_return_val_if_fail(GDK_IS_FRAME_CLOCK(frame_clock), 0);
	return frame_clock->frame_counter;
}

gint64 gdk_frame_clock_get_history_start(GdkFrameClock *frame_clock)
{
	g_return_val_if_fail(GDK_IS_FRAME_CLOCK(frame_clock), 0);
	return frame_clock->frame_counter;
}

GdkFrameTimings *gdk_frame_clock_get_timings(GdkFrameClock *frame_clock, gint64 frame_counter)
{
	(void)frame_clock;
	(void)frame_counter;
	return NULL;
}

GdkFrameTimings *gdk_frame_clock_get_current_timings(GdkFrameClock *frame_clock)
{
	(void)frame_clock;
	return NULL;
}

void gdk_frame_clock_get_refresh_info(GdkFrameClock *frame_clock, gint64 base_time,
				      gint64 *refresh_interval_return,
				      gint64 *presentation_time_return)
{
	(void)frame_clock;
	if (refresh_interval_return)
		*refresh_interval_return = 16667;
	if (presentation_time_return)
		*presentation_time_return = base_time + 16667;
}

double gdk_frame_clock_get_fps(GdkFrameClock *frame_clock)
{
	(void)frame_clock;
	return 60.0;
}

guint dtk_frame_clock_get_requested(GdkFrameClock *clock)
{
	return clock ? clock->requested_phases : 0;
}

void dtk_frame_clock_clear_requested(GdkFrameClock *clock)
{
	if (clock)
		clock->requested_phases = 0;
}

static const struct {
	const char *name;
	const char *mark;
	guint phase;
} frame_clock_phases[] = {
	{ "flush-events", "frame.phase.flush_events", GDK_FRAME_CLOCK_PHASE_FLUSH_EVENTS },
	{ "before-paint", "frame.phase.before_paint", GDK_FRAME_CLOCK_PHASE_BEFORE_PAINT },
	{ "update", "frame.phase.update", GDK_FRAME_CLOCK_PHASE_UPDATE },
	{ "layout", "frame.phase.layout", GDK_FRAME_CLOCK_PHASE_LAYOUT },
	{ "paint", "frame.phase.paint", GDK_FRAME_CLOCK_PHASE_PAINT },
	{ "resume-events", "frame.phase.resume_events", GDK_FRAME_CLOCK_PHASE_RESUME_EVENTS },
	{ "after-paint", "frame.phase.after_paint", GDK_FRAME_CLOCK_PHASE_AFTER_PAINT },
};

static void frame_clock_emit_phases(GdkFrameClock *clock, guint phases_mask)
{
	DTK_PROFILER_SCOPE_DECL(phase_scope) = { 0 };

	clock->updating = TRUE;
	for (gsize i = 0; i < G_N_ELEMENTS(frame_clock_phases); i++) {
		if ((phases_mask & frame_clock_phases[i].phase) == 0)
			continue;
		DTK_PROFILER_SCOPE_BEGINF(phase_scope, "GDK", frame_clock_phases[i].mark,
					  "phase=%s frame=%" G_GINT64_FORMAT
					  " time_us=%" G_GINT64_FORMAT,
					  frame_clock_phases[i].name,
					  clock->frame_counter, clock->frame_time);
		/* Handlers may request another frame; that goes to the next one. */
		g_signal_emit_by_name(clock, frame_clock_phases[i].name);
		DTK_PROFILER_SCOPE_END(phase_scope);
	}
	clock->updating = FALSE;
}

void dtk_frame_clock_advance(GdkFrameClock *clock)
{
	if (!clock || clock->requested_phases == 0)
		return;
	DTK_PROFILER_SCOPE("GDK", "frame.clock", "advance frame phases");
	guint phases = clock->requested_phases;
	clock->requested_phases = 0;
	clock->explicit_update = FALSE;
	clock->frame_counter++;
	if (clock->advance_step_us > 0) {
		clock->frame_time += clock->advance_step_us;
	} else if (clock->virtual_time) {
		clock->frame_time = g_get_monotonic_time();
	} else {
		clock->frame_time = g_get_monotonic_time();
	}
	DTK_PROFILER_COUNTER_ENSURE(dtk_gdk_frame_advances_counter, "GDK",
				    "frame_advances", "cumulative frame clock advances");
	DTK_PROFILER_COUNTER_ADD(dtk_gdk_frame_advances_counter, 1);
	DTK_PROFILER_MARKF("GDK", "frame.advance",
			   "frame=%" G_GINT64_FORMAT " phases=0x%x time_us=%" G_GINT64_FORMAT,
			   clock->frame_counter, phases, clock->frame_time);
	frame_clock_emit_phases(clock, phases);
}

void dtk_frame_clock_advance_by(GdkFrameClock *clock, gint64 delta_us)
{
	if (!clock)
		return;
	/* Deterministic test driver: advance by an exact delta and emit every
	 * phase so tests can pump timers/animations without a main loop. */
	clock->requested_phases = 0;
	clock->explicit_update = FALSE;
	clock->frame_counter++;
	clock->frame_time += delta_us;
	clock->virtual_time = TRUE;
	frame_clock_emit_phases(clock, (GDK_FRAME_CLOCK_PHASE_FLUSH_EVENTS | GDK_FRAME_CLOCK_PHASE_BEFORE_PAINT | GDK_FRAME_CLOCK_PHASE_UPDATE | GDK_FRAME_CLOCK_PHASE_LAYOUT | GDK_FRAME_CLOCK_PHASE_PAINT | GDK_FRAME_CLOCK_PHASE_RESUME_EVENTS | GDK_FRAME_CLOCK_PHASE_AFTER_PAINT));
}

void dtk_frame_clock_set_test_timestep(GdkFrameClock *clock, gint64 step_us)
{
	if (!clock)
		return;
	clock->advance_step_us = step_us > 0 ? step_us : 0;
	if (clock->advance_step_us > 0)
		clock->virtual_time = TRUE;
}

void dtk_frame_clock_set_time(GdkFrameClock *clock, gint64 time_us)
{
	if (!clock)
		return;
	clock->frame_time = time_us;
	clock->virtual_time = TRUE;
}
