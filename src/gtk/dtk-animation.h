/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* Shared animation timeline, easing and cached-layer helpers. */
#ifndef DTK_ANIMATION_H
#define DTK_ANIMATION_H

#include <gtk/gtk.h>
#include "gdk-private.h"
#include "gsk-private.h"

G_BEGIN_DECLS

#ifndef DTK_PUBLIC
#define DTK_PUBLIC __attribute__((__visibility__("default")))
#endif

/* Global animation-enabled switch (compile-time DTK_DISABLE_ANIMATIONS and
 * runtime DTK_DISABLE_ANIMATIONS / GTK_ENABLE_ANIMATIONS=0).  The compile-time
 * disabled build exposes a constant-false inline so transition branches are
 * eliminated in each translation unit. */
#ifdef DTK_DISABLE_ANIMATIONS
static inline gboolean dtk_animations_enabled(void) { return FALSE; }
#else
DTK_PUBLIC gboolean dtk_animations_enabled(void);
#endif

/* Shared timing helpers. */
typedef double (*DtkEaseFunc)(double t);
DTK_PUBLIC double dtk_ease_linear(double t);
DTK_PUBLIC double dtk_ease_ease(double t);
DTK_PUBLIC double dtk_ease_in(double t);
DTK_PUBLIC double dtk_ease_out(double t);
DTK_PUBLIC double dtk_ease_in_out(double t);
DTK_PUBLIC double dtk_ease_out_cubic(double t);
DTK_PUBLIC double dtk_ease_out_quint(double t);
DTK_PUBLIC double dtk_ease_in_out_cubic(double t);
DTK_PUBLIC double dtk_ease_cubic_bezier(double x1, double y1, double x2, double y2, double x);

typedef struct _DtkTimeline DtkTimeline;
/* @progress is the eased value (from..to), @elapsed_ms the active time since
 * start excluding delay and paused/unmapped intervals. */
typedef void (*DtkTimelineProgressFunc)(double progress, double elapsed_ms,
					gpointer user_data);
typedef void (*DtkTimelineDoneFunc)(gboolean completed, gpointer user_data);

DTK_PUBLIC DtkTimeline *dtk_timeline_new(GtkWidget *widget);
DTK_PUBLIC void dtk_timeline_free(DtkTimeline *timeline);
DTK_PUBLIC void dtk_timeline_set_progress_func(DtkTimeline *timeline,
				    DtkTimelineProgressFunc func, gpointer user_data);
DTK_PUBLIC void dtk_timeline_set_done_func(DtkTimeline *timeline, DtkTimelineDoneFunc func,
				gpointer user_data);
/* Start a finite transition.  Animations disabled (or duration 0) jump to
 * @to and invoke progress/done synchronously without scheduling frames. */
DTK_PUBLIC void dtk_timeline_start(DtkTimeline *timeline, guint duration_ms, double from,
			double to, DtkEaseFunc ease);
/* Start an unbounded periodic tick (AdwAnimation / spinner).  The callback
 * receives progress=0 and elapsed_ms since start/pause-resume. */
DTK_PUBLIC void dtk_timeline_start_periodic(DtkTimeline *timeline, guint duration_hint_ms,
				 double from, double to, DtkEaseFunc ease);
DTK_PUBLIC void dtk_timeline_start_with_delay(DtkTimeline *timeline, guint duration_ms, guint delay_ms,
				   double from, double to, DtkEaseFunc ease);
DTK_PUBLIC void dtk_timeline_stop(DtkTimeline *timeline);
DTK_PUBLIC void dtk_timeline_pause(DtkTimeline *timeline);
DTK_PUBLIC void dtk_timeline_resume(DtkTimeline *timeline);
DTK_PUBLIC gboolean dtk_timeline_is_active(const DtkTimeline *timeline);
DTK_PUBLIC double dtk_timeline_get_progress(const DtkTimeline *timeline);
DTK_PUBLIC double dtk_timeline_get_elapsed_ms(const DtkTimeline *timeline);
/* If TRUE, a timeline on a widget without a root/window (never mapped) falls
 * back to the shared monotonic GLib timeout instead of staying paused. */
DTK_PUBLIC void dtk_timeline_set_fallback_unmapped(DtkTimeline *timeline, gboolean fallback);

/* Render a widget subtree into a cached layer surface once.  Called once a
 * transition/container is allocated; the layer can then be composited per
 * frame via dtk_snapshot_append_layer()/DtkLayer nodes. */
DTK_PUBLIC gboolean dtk_layer_capture_widget(DtkLayer *layer, int width, int height,
				  GtkWidget *widget, int tx, int ty);
typedef void (*DtkLayerPaintFunc)(GtkSnapshot *snapshot, gpointer data);
DTK_PUBLIC gboolean dtk_layer_capture_with(DtkLayer *layer, int width, int height,
				   DtkLayerPaintFunc paint, gpointer data);
DTK_PUBLIC gboolean dtk_layer_capture_child(DtkLayer *layer, GtkWidget *parent,
				    GtkWidget *child, int width, int height);
/* Append a cached layer to a snapshot at local (x,y) scaled by (sx,sy). */
DTK_PUBLIC void dtk_snapshot_append_layer(GtkSnapshot *snapshot, DtkLayer *layer, float x,
			       float y, float sx, float sy, float opacity);

/* Add damage for a root-space rectangle to the window owning @widget
 * without forcing layout; used for animated layers whose bounds move. */
DTK_PUBLIC void dtk_widget_queue_damage_rect(GtkWidget *widget, int x, int y, int width, int height);

G_END_DECLS

#endif /* DTK_ANIMATION_H */
