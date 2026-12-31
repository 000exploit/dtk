/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK GDK frame clock. */
#ifndef __GDK_FRAME_CLOCK_H__
#define __GDK_FRAME_CLOCK_H__

#include <gdk/gdktypes.h>

/**
 * SECTION:gdkframeclock
 * @title: Frame Clock
 * @short_description: Frame phases and timing information
 *
 * Frame phases and timing information
 */

G_BEGIN_DECLS

#ifndef DTK_PUBLIC
#define DTK_PUBLIC __attribute__((__visibility__("default")))
#endif

/**
 * GDK_TYPE_FRAME_CLOCK:
 *
 * Gets the #GType of #GdkFrameClock.
 *
 * Since: 4.0
 */
#define GDK_TYPE_FRAME_CLOCK (gdk_frame_clock_get_type())
/**
 * gdk_frame_clock_get_type:
 *
 * Returns the #GType identifier for #GdkFrameClock.
 *
 * Since: 4.0
 */
DTK_PUBLIC GType gdk_frame_clock_get_type(void);
/**
 * GdkFrameClock:
 *
 * Drives frame phases and frame timing for surfaces.
 *
 * Since: 4.0
 */
G_DECLARE_FINAL_TYPE(GdkFrameClock, gdk_frame_clock, GDK, FRAME_CLOCK, GObject)

/**
 * gdk_frame_clock_get_frame_time:
 * @self: the instance
 *
 * Returns the current frame time of @self.
 *
 * Returns: the frame time
 *
 * Since: 4.0
 */
DTK_PUBLIC gint64 gdk_frame_clock_get_frame_time(GdkFrameClock *self);
/**
 * gdk_frame_clock_request_phase:
 * @self: the instance
 * @phase: the requested #GdkFrameClockPhase
 *
 * Requests @phase to run on the next frame of @self.
 *
 * Requests schedule a GLib idle source on the main context.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gdk_frame_clock_request_phase(GdkFrameClock *self, GdkFrameClockPhase phase);
/**
 * gdk_frame_clock_begin_updating:
 * @self: the instance
 *
 * Begins an update cycle on @self.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gdk_frame_clock_begin_updating(GdkFrameClock *self);
/**
 * gdk_frame_clock_end_updating:
 * @self: the instance
 *
 * Ends an update cycle on @self.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gdk_frame_clock_end_updating(GdkFrameClock *self);
/**
 * gdk_frame_clock_get_frame_counter:
 * @frame_clock: a #GdkFrameClock
 *
 * Returns the number of frames processed by @frame_clock.
 *
 * Returns: the frame counter
 *
 * Since: 4.0
 */
DTK_PUBLIC gint64 gdk_frame_clock_get_frame_counter(GdkFrameClock *frame_clock);
/**
 * gdk_frame_clock_get_history_start:
 * @frame_clock: a #GdkFrameClock
 *
 * Returns the frame counter at which frame history starts.
 *
 * Returns: the history start
 *
 * Since: 4.0
 */
DTK_PUBLIC gint64 gdk_frame_clock_get_history_start(GdkFrameClock *frame_clock);
/**
 * gdk_frame_clock_get_timings:
 * @frame_clock: a #GdkFrameClock
 * @frame_counter: the frame counter
 *
 * Returns frame timing information for @frame_counter.
 *
 * DTK keeps no frame history and always returns %NULL.
 *
 * Returns: (transfer none) (nullable) always %NULL
 *
 * Since: 4.0
 */
DTK_PUBLIC GdkFrameTimings *gdk_frame_clock_get_timings(GdkFrameClock *frame_clock,
							gint64 frame_counter);
/**
 * gdk_frame_clock_get_current_timings:
 * @frame_clock: a #GdkFrameClock
 *
 * Returns timing information for the current frame.
 *
 * DTK keeps no frame history and always returns %NULL.
 *
 * Returns: (transfer none) (nullable) always %NULL
 *
 * Since: 4.0
 */
DTK_PUBLIC GdkFrameTimings *gdk_frame_clock_get_current_timings(GdkFrameClock *frame_clock);
/**
 * gdk_frame_clock_get_refresh_info:
 * @frame_clock: a #GdkFrameClock
 * @base_time: the base frame time
 * @refresh_interval_return: (out) (nullable) return location for the refresh interval
 * @presentation_time_return: (out) (nullable) return location for the presentation time
 *
 * Returns refresh interval information for @base_time.
 *
 * DTK reports a fixed 60 Hz refresh interval of 16667 microseconds.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gdk_frame_clock_get_refresh_info(GdkFrameClock *frame_clock, gint64 base_time,
						 gint64 *refresh_interval_return,
						 gint64 *presentation_time_return);
/**
 * gdk_frame_clock_get_fps:
 * @frame_clock: a #GdkFrameClock
 *
 * Returns the estimated frames per second of @frame_clock.
 *
 * DTK reports 60.0.
 *
 * Returns: the estimated frame rate (60.0 in DTK)
 *
 * Since: 4.0
 */
DTK_PUBLIC double gdk_frame_clock_get_fps(GdkFrameClock *frame_clock);

G_END_DECLS

#endif /* __GDK_FRAME_CLOCK_H__ */
