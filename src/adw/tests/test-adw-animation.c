/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * Behavioral tests for AdwEasing, AdwAnimation, AdwTimedAnimation,
 * AdwSpringAnimation and animation targets.
 */
#include <adwaita.h>
#include <gtk/gtk.h>

#include <math.h>
#include <stdio.h>
#include <string.h>

static int failures;
#define CHECK(cond) \
	do { \
		if (!(cond)) { \
			fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
			failures++; \
		} \
	} while (0)
#define CHECK_NEAR(a, b, eps) \
	do { \
		double _a = (a), _b = (b); \
		if (fabs(_a - _b) > (eps)) { \
			fprintf(stderr, "FAIL %s:%d: %g != %g (eps %g)\n", __FILE__, \
				__LINE__, _a, _b, (double)(eps)); \
			failures++; \
		} \
	} while (0)

static void sync_display(void)
{
	gdk_display_sync(gdk_display_get_default());
}
static gboolean quit_cb(gpointer data)
{
	g_main_loop_quit(data);
	return G_SOURCE_REMOVE;
}
static void run_loop_ms(guint ms)
{
	GMainLoop *loop = g_main_loop_new(NULL, FALSE);
	g_timeout_add(ms, quit_cb, loop);
	g_main_loop_run(loop);
	g_main_loop_unref(loop);
}
static void run_until_finished(AdwAnimation *anim, guint timeout_ms)
{
	gint64 start = g_get_monotonic_time();
	while (adw_animation_get_state(anim) != ADW_ANIMATION_FINISHED) {
		while (g_main_context_iteration(NULL, FALSE))
			;
		if ((g_get_monotonic_time() - start) / 1000 > timeout_ms)
			break;
		g_usleep(1000);
	}
}

static double cb_last_value;
static int cb_calls;
static void on_anim_value(double value, gpointer data)
{
	(void)data;
	cb_last_value = value;
	cb_calls++;
}
static void on_anim_destroy(gpointer data)
{
	int *count = data;
	if (count)
		(*count)++;
}

static int done_count;
static void on_done(AdwAnimation *anim, gpointer data)
{
	(void)anim; (void)data;
	done_count++;
}

static void test_easing(void)
{
	CHECK(adw_easing_get_type() != 0);
	for (int i = 0; i <= 34; i++) {
		CHECK_NEAR(adw_easing_ease((AdwEasing)i, 0.0), 0.0, 1e-9);
		CHECK_NEAR(adw_easing_ease((AdwEasing)i, 1.0), 1.0, 1e-9);
	}
	CHECK_NEAR(adw_easing_ease(ADW_LINEAR, 0.25), 0.25, 1e-9);
	CHECK_NEAR(adw_easing_ease(ADW_EASE_IN_QUAD, 0.25), 0.0625, 1e-9);
	CHECK_NEAR(adw_easing_ease(ADW_EASE_OUT_QUAD, 0.25), 0.4375, 1e-9);
	CHECK_NEAR(adw_easing_ease(ADW_EASE_IN_OUT_QUAD, 0.25), 0.125, 1e-9);
	CHECK_NEAR(adw_easing_ease(ADW_EASE_IN_CUBIC, 0.25), 0.015625, 1e-9);
	CHECK_NEAR(adw_easing_ease(ADW_EASE_OUT_CUBIC, 0.25), 0.578125, 1e-9);
	CHECK_NEAR(adw_easing_ease(ADW_EASE_IN_OUT_CUBIC, 0.25), 0.0625, 1e-9);
	CHECK_NEAR(adw_easing_ease(ADW_EASE_OUT_CUBIC, 0.5), 0.875, 1e-9);
	CHECK_NEAR(adw_easing_ease(ADW_EASE_OUT_SINE, 0.5), 0.70710678, 1e-5);
	CHECK_NEAR(adw_easing_ease(ADW_EASE_IN_BOUNCE, 0.25), 0.0273438, 1e-5);
	CHECK_NEAR(adw_easing_ease(ADW_EASE_OUT_BOUNCE, 0.25), 0.47265625, 1e-5);
	CHECK_NEAR(adw_easing_ease(ADW_EASE_IN_OUT_BOUNCE, 0.25), 0.1171875, 1e-5);
	CHECK_NEAR(adw_easing_ease(ADW_EASE, 0.25), 0.408511, 1e-4);
	CHECK_NEAR(adw_easing_ease(ADW_EASE, 0.5), 0.802403, 1e-4);
	CHECK_NEAR(adw_easing_ease(ADW_EASE_IN, 0.25), 0.093465, 1e-4);
	CHECK_NEAR(adw_easing_ease(ADW_EASE_OUT, 0.25), 0.378138, 1e-4);
	CHECK_NEAR(adw_easing_ease(ADW_EASE_IN_OUT, 0.25), 0.129162, 1e-4);
	CHECK_NEAR(adw_lerp(10.0, 20.0, 0.25), 12.5, 1e-9);
	CHECK(adw_get_enable_animations(NULL));
}

static void test_targets(void)
{
	cb_calls = 0;
	cb_last_value = 0.0;
	int destroyed = 0;
	AdwAnimationTarget *cb = adw_callback_animation_target_new(
		on_anim_value, &destroyed, on_anim_destroy);
	CHECK(cb != NULL);
	CHECK(ADW_IS_ANIMATION_TARGET(cb));
	/* Use an animation to drive the callback target. */
	GtkWidget *label = gtk_label_new("x");
	AdwAnimation *anim = adw_timed_animation_new(label, 1.0, 5.0, 0, cb);
	adw_animation_skip(anim);
	CHECK(cb_last_value == 5.0);
	CHECK(cb_calls >= 1);
	g_object_unref(anim);
	CHECK(destroyed == 1);

	/* Property target animates GtkAdjustment:value. */
	GtkAdjustment *adj = gtk_adjustment_new(0.0, 0.0, 100.0, 1.0, 10.0, 0.0);
	AdwAnimationTarget *pt = adw_property_animation_target_new(G_OBJECT(adj),
								   "value");
	CHECK(ADW_IS_PROPERTY_ANIMATION_TARGET(pt));
	CHECK(adw_property_animation_target_get_object(
		      ADW_PROPERTY_ANIMATION_TARGET(pt)) == G_OBJECT(adj));
	CHECK(adw_property_animation_target_get_pspec(
		      ADW_PROPERTY_ANIMATION_TARGET(pt)) != NULL);
	AdwAnimation *panim = adw_timed_animation_new(NULL, 0.0, 50.0, 0, pt);
	adw_animation_skip(panim);
	CHECK_NEAR(gtk_adjustment_get_value(adj), 50.0, 1e-6);
	adw_animation_reset(panim);
	CHECK_NEAR(gtk_adjustment_get_value(adj), 0.0, 1e-6);
	g_object_unref(panim);
	g_object_unref(adj);

	/* None target discards values. */
	AdwAnimationTarget *nt = adw_none_animation_target_new();
	CHECK(ADW_IS_NONE_ANIMATION_TARGET(nt));
	AdwAnimation *nanim = adw_timed_animation_new(NULL, 0.0, 1.0, 0, nt);
	adw_animation_skip(nanim);
	CHECK(adw_animation_get_value(nanim) == 1.0);
	g_object_unref(nanim);
}

static void test_timed_animation(void)
{
	GtkWidget *label = gtk_label_new("anim");
	cb_calls = 0;
	cb_last_value = 0.0;
	AdwAnimationTarget *target = adw_callback_animation_target_new(
		on_anim_value, NULL, NULL);
	AdwTimedAnimation *ta = ADW_TIMED_ANIMATION(adw_timed_animation_new(
		label, 10.0, 20.0, 100, target));
	CHECK(ADW_IS_TIMED_ANIMATION(ta));
	CHECK(ADW_IS_ANIMATION(ta));
	CHECK(adw_animation_get_widget(ADW_ANIMATION(ta)) == label);
	CHECK(adw_animation_get_target(ADW_ANIMATION(ta)) == target);
	CHECK(adw_timed_animation_get_value_from(ta) == 10.0);
	CHECK(adw_timed_animation_get_value_to(ta) == 20.0);
	CHECK(adw_timed_animation_get_duration(ta) == 100);
	CHECK(adw_timed_animation_get_easing(ta) == ADW_EASE_OUT_CUBIC);
	CHECK(adw_timed_animation_get_repeat_count(ta) == 1);
	CHECK(!adw_timed_animation_get_reverse(ta));
	CHECK(!adw_timed_animation_get_alternate(ta));
	CHECK(adw_animation_get_value(ADW_ANIMATION(ta)) == 10.0);
	CHECK(adw_animation_get_state(ADW_ANIMATION(ta)) == ADW_ANIMATION_IDLE);
	CHECK(adw_animation_get_follow_enable_animations_setting(ADW_ANIMATION(ta)));
	adw_animation_set_follow_enable_animations_setting(ADW_ANIMATION(ta), FALSE);
	CHECK(!adw_animation_get_follow_enable_animations_setting(ADW_ANIMATION(ta)));

	adw_timed_animation_set_value_from(ta, 1.0);
	adw_timed_animation_set_value_to(ta, 2.0);
	adw_timed_animation_set_duration(ta, 200);
	adw_timed_animation_set_easing(ta, ADW_LINEAR);
	adw_timed_animation_set_repeat_count(ta, 2);
	adw_timed_animation_set_reverse(ta, TRUE);
	adw_timed_animation_set_alternate(ta, TRUE);
	CHECK(adw_timed_animation_get_value_from(ta) == 1.0);
	CHECK(adw_timed_animation_get_value_to(ta) == 2.0);
	CHECK(adw_timed_animation_get_duration(ta) == 200);
	CHECK(adw_timed_animation_get_easing(ta) == ADW_LINEAR);
	CHECK(adw_timed_animation_get_repeat_count(ta) == 2);
	CHECK(adw_timed_animation_get_reverse(ta));
	CHECK(adw_timed_animation_get_alternate(ta));
	adw_timed_animation_set_reverse(ta, FALSE);
	adw_timed_animation_set_alternate(ta, FALSE);
	adw_timed_animation_set_repeat_count(ta, 1);
	adw_timed_animation_set_duration(ta, 100);
	adw_timed_animation_set_value_from(ta, 10.0);
	adw_timed_animation_set_value_to(ta, 20.0);

	done_count = 0;
	cb_calls = 0;
	g_signal_connect(ta, "done", G_CALLBACK(on_done), NULL);
	adw_animation_skip(ADW_ANIMATION(ta));
	CHECK(adw_animation_get_value(ADW_ANIMATION(ta)) == 20.0);
	CHECK(adw_animation_get_state(ADW_ANIMATION(ta)) == ADW_ANIMATION_FINISHED);
	CHECK(done_count == 1);
	CHECK(cb_calls >= 1);
	CHECK(cb_last_value == 20.0);
	/* Skipping again is a no-op. */
	adw_animation_skip(ADW_ANIMATION(ta));
	CHECK(done_count == 1);
	/* Reset returns to value-from and idle. */
	adw_animation_reset(ADW_ANIMATION(ta));
	CHECK(adw_animation_get_value(ADW_ANIMATION(ta)) == 10.0);
	CHECK(adw_animation_get_state(ADW_ANIMATION(ta)) == ADW_ANIMATION_IDLE);

	/* Duration 0 finishes immediately on play. */
	done_count = 0;
	adw_timed_animation_set_duration(ta, 0);
	adw_animation_play(ADW_ANIMATION(ta));
	CHECK(adw_animation_get_value(ADW_ANIMATION(ta)) == 20.0);
	CHECK(adw_animation_get_state(ADW_ANIMATION(ta)) == ADW_ANIMATION_FINISHED);
	CHECK(done_count == 1);

	/* Reverse: final value is value-from. */
	adw_animation_reset(ADW_ANIMATION(ta));
	adw_timed_animation_set_duration(ta, 100);
	adw_timed_animation_set_reverse(ta, TRUE);
	adw_animation_skip(ADW_ANIMATION(ta));
	CHECK(adw_animation_get_value(ADW_ANIMATION(ta)) == 10.0);
	adw_timed_animation_set_reverse(ta, FALSE);

	/* Pause/resume with timer-driven animation. */
	adw_animation_reset(ADW_ANIMATION(ta));
	adw_timed_animation_set_easing(ta, ADW_LINEAR);
	adw_timed_animation_set_duration(ta, 120);
	done_count = 0;
	adw_animation_play(ADW_ANIMATION(ta));
	CHECK(adw_animation_get_state(ADW_ANIMATION(ta)) == ADW_ANIMATION_PLAYING);
	run_loop_ms(30);
	adw_animation_pause(ADW_ANIMATION(ta));
	CHECK(adw_animation_get_state(ADW_ANIMATION(ta)) == ADW_ANIMATION_PAUSED);
	double paused_val = adw_animation_get_value(ADW_ANIMATION(ta));
	CHECK(paused_val > 10.0 && paused_val < 20.0);
	run_loop_ms(60);
	CHECK_NEAR(adw_animation_get_value(ADW_ANIMATION(ta)), paused_val, 1e-9);
	adw_animation_resume(ADW_ANIMATION(ta));
	CHECK(adw_animation_get_state(ADW_ANIMATION(ta)) == ADW_ANIMATION_PLAYING);
	run_until_finished(ADW_ANIMATION(ta), 1000);
	CHECK(adw_animation_get_state(ADW_ANIMATION(ta)) == ADW_ANIMATION_FINISHED);
	CHECK(adw_animation_get_value(ADW_ANIMATION(ta)) == 20.0);
	CHECK(done_count == 1);

	/* Alternate + repeat: 2 repeats ending back at value-from. */
	adw_animation_reset(ADW_ANIMATION(ta));
	adw_timed_animation_set_duration(ta, 30);
	adw_timed_animation_set_repeat_count(ta, 2);
	adw_timed_animation_set_alternate(ta, TRUE);
	adw_animation_play(ADW_ANIMATION(ta));
	run_until_finished(ADW_ANIMATION(ta), 500);
	CHECK(adw_animation_get_state(ADW_ANIMATION(ta)) == ADW_ANIMATION_FINISHED);
	CHECK(adw_animation_get_value(ADW_ANIMATION(ta)) == 10.0);
	adw_timed_animation_set_alternate(ta, FALSE);
	adw_timed_animation_set_repeat_count(ta, 1);

	/* Widget in a presented window uses tick callbacks. */
	GtkWidget *window = gtk_window_new();
	gtk_window_set_default_size(GTK_WINDOW(window), 100, 60);
	gtk_window_set_child(GTK_WINDOW(window), label);
	gtk_window_present(GTK_WINDOW(window));
	sync_display();
	adw_animation_reset(ADW_ANIMATION(ta));
	adw_timed_animation_set_duration(ta, 40);
	adw_animation_play(ADW_ANIMATION(ta));
	run_until_finished(ADW_ANIMATION(ta), 1000);
	CHECK(adw_animation_get_state(ADW_ANIMATION(ta)) == ADW_ANIMATION_FINISHED);
	gtk_window_destroy(GTK_WINDOW(window));

	/* Dispose while playing: callback destroy runs, no use after free. */
	adw_animation_reset(ADW_ANIMATION(ta));
	adw_timed_animation_set_duration(ta, 2000);
	adw_animation_play(ADW_ANIMATION(ta));
	CHECK(adw_animation_get_state(ADW_ANIMATION(ta)) == ADW_ANIMATION_PLAYING);
	g_object_unref(ta);
	run_loop_ms(30);

	/* Property target animation through timed skip. */
	GtkAdjustment *adj = gtk_adjustment_new(0.0, 0.0, 10.0, 1.0, 5.0, 0.0);
	AdwAnimationTarget *pt = adw_property_animation_target_new(G_OBJECT(adj),
								   "value");
	AdwAnimation *pa = adw_timed_animation_new(NULL, 0.0, 8.0, 100, pt);
	adw_animation_skip(pa);
	CHECK_NEAR(gtk_adjustment_get_value(adj), 8.0, 1e-6);
	g_object_unref(pa);
	g_object_unref(adj);
}

static void test_spring_animation(void)
{
	AdwSpringParams *params = adw_spring_params_new(0.5, 1.0, 100.0);
	CHECK(params != NULL);
	CHECK_NEAR(adw_spring_params_get_damping(params), 10.0, 1e-6);
	CHECK_NEAR(adw_spring_params_get_mass(params), 1.0, 1e-6);
	CHECK_NEAR(adw_spring_params_get_stiffness(params), 100.0, 1e-6);
	CHECK_NEAR(adw_spring_params_get_damping_ratio(params), 0.5, 1e-6);

	GtkWidget *label = gtk_label_new("spring");
	AdwAnimationTarget *target = adw_callback_animation_target_new(
		on_anim_value, NULL, NULL);
	AdwSpringAnimation *sa = ADW_SPRING_ANIMATION(adw_spring_animation_new(
		label, 0.0, 100.0, params, target));
	CHECK(ADW_IS_SPRING_ANIMATION(sa));
	CHECK(ADW_IS_ANIMATION(sa));
	CHECK(adw_spring_animation_get_value_from(sa) == 0.0);
	CHECK(adw_spring_animation_get_value_to(sa) == 100.0);
	CHECK(adw_spring_animation_get_spring_params(sa) == params);
	CHECK(adw_spring_animation_get_initial_velocity(sa) == 0.0);
	CHECK_NEAR(adw_spring_animation_get_epsilon(sa), 0.001, 1e-9);
	CHECK(!adw_spring_animation_get_clamp(sa));
	CHECK(adw_spring_animation_get_velocity(sa) == 0.0);
	CHECK(adw_animation_get_value(ADW_ANIMATION(sa)) == 0.0);
	CHECK(adw_animation_get_state(ADW_ANIMATION(sa)) == ADW_ANIMATION_IDLE);

	CHECK_NEAR(adw_spring_animation_calculate_value(sa, 0), 0.0, 1e-6);
	CHECK_NEAR(adw_spring_animation_calculate_value(sa, 100), 34.03, 0.1);
	CHECK_NEAR(adw_spring_animation_calculate_value(sa, 300), 112.435, 0.2);
	CHECK_NEAR(adw_spring_animation_calculate_value(sa, 1000), 100.217, 0.2);
	CHECK_NEAR(adw_spring_animation_calculate_value(sa, 5000), 100.0, 0.01);
	CHECK_NEAR(adw_spring_animation_calculate_velocity(sa, 0), 0.0, 1e-6);
	CHECK_NEAR(adw_spring_animation_calculate_velocity(sa, 100), 533.5, 2.0);
	guint est = adw_spring_animation_get_estimated_duration(sa);
	CHECK(est >= 1380 && est <= 1383);

	/* Clamp is stored (calculate_value exposes the raw spring curve). */
	adw_spring_animation_set_clamp(sa, TRUE);
	CHECK(adw_spring_animation_get_clamp(sa));
	CHECK_NEAR(adw_spring_animation_calculate_value(sa, 300), 112.435, 0.2);
	CHECK(adw_spring_animation_calculate_value(sa, 0) == 0.0);
	adw_spring_animation_set_clamp(sa, FALSE);

	adw_spring_animation_set_epsilon(sa, 0.01);
	guint est2 = adw_spring_animation_get_estimated_duration(sa);
	CHECK(est2 < est && est2 > 500);
	adw_spring_animation_set_initial_velocity(sa, 500.0);
	CHECK(adw_spring_animation_get_initial_velocity(sa) == 500.0);
	CHECK(adw_spring_animation_calculate_value(sa, 100) > 34.03);
	adw_spring_animation_set_initial_velocity(sa, 0.0);

	AdwSpringParams *params2 = adw_spring_params_new(0.8, 1.0, 200.0);
	adw_spring_animation_set_spring_params(sa, params2);
	CHECK(adw_spring_animation_get_spring_params(sa) == params2);
	adw_spring_params_unref(params2);

	adw_spring_animation_set_value_from(sa, 5.0);
	adw_spring_animation_set_value_to(sa, 25.0);
	CHECK(adw_spring_animation_get_value_from(sa) == 5.0);
	CHECK(adw_spring_animation_get_value_to(sa) == 25.0);

	done_count = 0;
	g_signal_connect(sa, "done", G_CALLBACK(on_done), NULL);
	adw_animation_skip(ADW_ANIMATION(sa));
	CHECK(adw_animation_get_value(ADW_ANIMATION(sa)) == 25.0);
	CHECK(adw_animation_get_state(ADW_ANIMATION(sa)) == ADW_ANIMATION_FINISHED);
	CHECK(done_count == 1);
	CHECK(adw_spring_animation_get_velocity(sa) == 0.0);
	adw_animation_reset(ADW_ANIMATION(sa));
	CHECK(adw_animation_get_value(ADW_ANIMATION(sa)) == 5.0);
	CHECK(adw_animation_get_state(ADW_ANIMATION(sa)) == ADW_ANIMATION_IDLE);

	/* Quick spring driven by physics (short settle with high stiffness). */
	AdwSpringParams *fast = adw_spring_params_new(1.0, 1.0, 40000.0);
	adw_spring_animation_set_spring_params(sa, fast);
	adw_spring_animation_set_epsilon(sa, 0.05);
	adw_spring_animation_set_value_from(sa, 0.0);
	adw_spring_animation_set_value_to(sa, 10.0);
	adw_spring_params_unref(fast);
	done_count = 0;
	adw_animation_play(ADW_ANIMATION(sa));
	run_until_finished(ADW_ANIMATION(sa), 1000);
	CHECK(adw_animation_get_state(ADW_ANIMATION(sa)) == ADW_ANIMATION_FINISHED);
	CHECK(adw_animation_get_value(ADW_ANIMATION(sa)) == 10.0);
	CHECK(done_count == 1);

	/* Dispose while playing cleans source. */
	adw_animation_reset(ADW_ANIMATION(sa));
	AdwSpringParams *slow = adw_spring_params_new(0.2, 1.0, 50.0);
	adw_spring_animation_set_spring_params(sa, slow);
	adw_spring_params_unref(slow);
	adw_animation_play(ADW_ANIMATION(sa));
	g_object_unref(sa);
	run_loop_ms(20);
}

int main(void)
{
	if (!gtk_init_check())
		return 77;
	adw_init();
	test_easing();
	test_targets();
	test_timed_animation();
	test_spring_animation();
	if (failures) {
		fprintf(stderr, "%d failure(s)\n", failures);
		return 1;
	}
	printf("adw-animation: all checks passed\n");
	return 0;
}
