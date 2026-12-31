/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* Minimal refcounted AdwSpringParams container. */
#include "adw-private.h"

#include <math.h>

struct _AdwSpringParams {
	gint ref_count;
	double damping;
	double mass;
	double stiffness;
};

static AdwSpringParams *spring_params_copy(AdwSpringParams *self)
{
	return adw_spring_params_ref(self);
}

GType adw_spring_params_get_type(void)
{
	static gsize id;
	if (g_once_init_enter_pointer((gpointer *)&id)) {
		GType t = g_boxed_type_register_static(
			"AdwSpringParams", (GBoxedCopyFunc)spring_params_copy,
			(GBoxedFreeFunc)adw_spring_params_unref);
		g_once_init_leave_pointer((gpointer *)&id, (gpointer)t);
	}
	return (GType)id;
}

AdwSpringParams *adw_spring_params_new(double damping_ratio, double mass, double stiffness)
{
	double damping = 0.0;
	if (mass > 0.0 && stiffness > 0.0)
		damping = 2.0 * damping_ratio * sqrt(mass * stiffness);
	return adw_spring_params_new_full(damping, mass, stiffness);
}

AdwSpringParams *adw_spring_params_new_full(double damping, double mass, double stiffness)
{
	AdwSpringParams *self = g_new0(AdwSpringParams, 1);
	self->ref_count = 1;
	self->damping = damping;
	self->mass = mass;
	self->stiffness = stiffness;
	return self;
}

AdwSpringParams *adw_spring_params_ref(AdwSpringParams *self)
{
	g_return_val_if_fail(self != NULL, NULL);
	g_atomic_int_inc(&self->ref_count);
	return self;
}

void adw_spring_params_unref(AdwSpringParams *self)
{
	g_return_if_fail(self != NULL);
	if (g_atomic_int_dec_and_test(&self->ref_count))
		g_free(self);
}

double adw_spring_params_get_damping(AdwSpringParams *self)
{
	g_return_val_if_fail(self != NULL, 0.0);
	return self->damping;
}

double adw_spring_params_get_damping_ratio(AdwSpringParams *self)
{
	g_return_val_if_fail(self != NULL, 0.0);
	double denom = 2.0 * sqrt(self->mass * self->stiffness);
	if (denom <= 0.0)
		return 0.0;
	return self->damping / denom;
}

double adw_spring_params_get_mass(AdwSpringParams *self)
{
	g_return_val_if_fail(self != NULL, 0.0);
	return self->mass;
}

double adw_spring_params_get_stiffness(AdwSpringParams *self)
{
	g_return_val_if_fail(self != NULL, 0.0);
	return self->stiffness;
}
