/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * Kinetic scrolling physics adapted from GTK 4.24
 * gtk/gtkkineticscrolling.c (Copyright (C) 2014 Lieven van der Heide).
 * Internal helper for DTK touch drag deceleration.
 */
#ifndef DTK_KINETIC_SCROLLING_H
#define DTK_KINETIC_SCROLLING_H

#include <glib.h>

G_BEGIN_DECLS

typedef struct _DtkKineticScrolling DtkKineticScrolling;

DtkKineticScrolling *dtk_kinetic_scrolling_new(gint64 frame_time, double lower, double upper,
					       double overshoot_width,
					       double decel_friction,
					       double overshoot_friction,
					       double initial_position,
					       double initial_velocity);
void dtk_kinetic_scrolling_free(DtkKineticScrolling *data);
gboolean dtk_kinetic_scrolling_tick(DtkKineticScrolling *data, gint64 frame_time,
				    double *position, double *velocity);
void dtk_kinetic_scrolling_stop(DtkKineticScrolling *data);
gboolean dtk_kinetic_scrolling_is_finished(const DtkKineticScrolling *data);

G_END_DECLS

#endif /* DTK_KINETIC_SCROLLING_H */
