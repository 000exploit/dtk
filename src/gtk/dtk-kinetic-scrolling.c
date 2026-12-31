/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * Kinetic scrolling physics adapted from GTK 4.24
 * gtk/gtkkineticscrolling.c, Copyright (C) 2014 Lieven van der Heide.
 *
 * Deceleration solves y'' = -m y'; overshoot is a critically damped spring
 * (k = m^2 / 4) returning to the nearest scroll bound.
 */
#include "dtk-kinetic-scrolling.h"

#include <math.h>

typedef enum {
	DTK_KINETIC_DECELERATING,
	DTK_KINETIC_OVERSHOOTING,
	DTK_KINETIC_FINISHED,
} DtkKineticPhase;

struct _DtkKineticScrolling {
	DtkKineticPhase phase;
	double lower;
	double upper;
	double overshoot_width;
	double decel_friction;
	double overshoot_friction;
	double c1;
	double c2;
	double equilibrium_position;
	gint64 t;
	double position;
	double velocity;
};

static void kinetic_init_overshoot(DtkKineticScrolling *data, gint64 frame_time,
				   double equilibrium_position, double initial_position,
				   double initial_velocity)
{
	data->phase = DTK_KINETIC_OVERSHOOTING;
	data->equilibrium_position = equilibrium_position;
	data->c1 = initial_position - equilibrium_position;
	data->c2 = initial_velocity + data->overshoot_friction / 2.0 * data->c1;
	data->t = frame_time;
}

DtkKineticScrolling *dtk_kinetic_scrolling_new(gint64 frame_time, double lower, double upper,
					       double overshoot_width, double decel_friction,
					       double overshoot_friction,
					       double initial_position,
					       double initial_velocity)
{
	DtkKineticScrolling *data = g_new0(DtkKineticScrolling, 1);
	data->lower = lower;
	data->upper = upper;
	data->decel_friction = decel_friction;
	data->overshoot_friction = overshoot_friction;
	data->overshoot_width = overshoot_width;
	if (initial_position < lower) {
		kinetic_init_overshoot(data, frame_time, lower, initial_position,
				       initial_velocity);
	} else if (initial_position > upper) {
		kinetic_init_overshoot(data, frame_time, upper, initial_position,
				       initial_velocity);
	} else {
		data->phase = DTK_KINETIC_DECELERATING;
		data->c1 = initial_velocity / decel_friction + initial_position;
		data->c2 = -initial_velocity / decel_friction;
		data->position = initial_position;
		data->velocity = initial_velocity;
		data->t = frame_time;
	}
	return data;
}

void dtk_kinetic_scrolling_free(DtkKineticScrolling *data)
{
	g_free(data);
}

void dtk_kinetic_scrolling_stop(DtkKineticScrolling *data)
{
	if (!data)
		return;
	if (data->phase == DTK_KINETIC_DECELERATING) {
		data->phase = DTK_KINETIC_FINISHED;
		data->position = round(data->position);
	}
}

gboolean dtk_kinetic_scrolling_is_finished(const DtkKineticScrolling *data)
{
	return !data || data->phase == DTK_KINETIC_FINISHED;
}

gboolean dtk_kinetic_scrolling_tick(DtkKineticScrolling *data, gint64 frame_time,
				    double *position, double *velocity)
{
	if (!data)
		return FALSE;
	double t = (double)(frame_time - data->t) / (double)G_USEC_PER_SEC;
	switch (data->phase) {
	case DTK_KINETIC_DECELERATING: {
		double exp_part = exp(-data->decel_friction * t);
		data->position = data->c1 + data->c2 * exp_part;
		data->velocity = -data->decel_friction * data->c2 * exp_part;
		if (data->position < data->lower) {
			kinetic_init_overshoot(data, frame_time, data->lower, data->position,
					       data->velocity);
		} else if (data->position > data->upper) {
			kinetic_init_overshoot(data, frame_time, data->upper, data->position,
					       data->velocity);
		} else if (fabs(data->velocity) < 0.1) {
			dtk_kinetic_scrolling_stop(data);
		}
		break;
	}
	case DTK_KINETIC_OVERSHOOTING: {
		double half_overshoot_width = data->overshoot_width / 2.0;
		double exp_part = exp(-data->overshoot_friction / 2.0 * t);
		double pos = exp_part * (data->c1 + data->c2 * t);
		if (pos < data->lower - half_overshoot_width ||
		    pos > data->upper + half_overshoot_width) {
			if (pos < data->lower - half_overshoot_width)
				pos = data->lower - half_overshoot_width;
			else
				pos = data->upper + half_overshoot_width;
			kinetic_init_overshoot(data, frame_time, data->equilibrium_position,
					       pos, 0);
		} else {
			data->velocity = data->c2 * exp_part -
					 data->overshoot_friction / 2.0 * pos;
		}
		data->position = pos + data->equilibrium_position;
		if (fabs(pos) < 0.1) {
			data->phase = DTK_KINETIC_FINISHED;
			data->position = data->equilibrium_position;
			data->velocity = 0;
		}
		break;
	}
	case DTK_KINETIC_FINISHED:
	default:
		break;
	}
	if (position)
		*position = data->position;
	if (velocity)
		*velocity = data->velocity;
	return data->phase != DTK_KINETIC_FINISHED;
}
