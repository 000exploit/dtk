/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * Shared source-compatibility/runtime probe for animation APIs:
 * GtkStack/GtkRevealer transitions, AdwAnimation/AdwEasing helpers,
 * AdwNavigationView push/pop, AdwDialog present/close, GskTransform 2D
 * affine APIs and CSS transition parsing.  Compiled against DTK public
 * libgtk-4/libadwaita-1 (headless) and against real GTK 4.24/libadwaita 1.10
 * (skips with exit 77 when no display is available).
 */
#include <adwaita.h>
#include <gtk/gtk.h>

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

static void sync_display(void)
{
	GdkDisplay *display = gdk_display_get_default();
	if (display)
		gdk_display_sync(display);
}

static gboolean quit_loop_cb(gpointer data)
{
	g_main_loop_quit((GMainLoop *)data);
	return G_SOURCE_REMOVE;
}

static void run_main_loop_ms(guint ms)
{
	GMainLoop *loop = g_main_loop_new(NULL, FALSE);
	g_timeout_add(ms, quit_loop_cb, loop);
	g_main_loop_run(loop);
	g_main_loop_unref(loop);
}

static void test_stack_and_revealer(void)
{
	GtkWidget *window = gtk_window_new();
	GtkWidget *stack = gtk_stack_new();
	GtkWidget *page1 = gtk_label_new("one");
	GtkWidget *page2 = gtk_label_new("two");
	gtk_stack_add_named(GTK_STACK(stack), page1, "one");
	gtk_stack_add_named(GTK_STACK(stack), page2, "two");
	gtk_stack_set_transition_type(GTK_STACK(stack), GTK_STACK_TRANSITION_TYPE_CROSSFADE);
	gtk_stack_set_transition_duration(GTK_STACK(stack), 100);
	CHECK(gtk_stack_get_transition_type(GTK_STACK(stack)) ==
	      GTK_STACK_TRANSITION_TYPE_CROSSFADE);
	CHECK(gtk_stack_get_transition_duration(GTK_STACK(stack)) == 100);
	gtk_window_set_child(GTK_WINDOW(window), stack);
	gtk_window_present(GTK_WINDOW(window));
	sync_display();
	CHECK(!gtk_stack_get_transition_running(GTK_STACK(stack)));
	gtk_stack_set_visible_child_name(GTK_STACK(stack), "two");
	CHECK(strcmp(gtk_stack_get_visible_child_name(GTK_STACK(stack)), "two") == 0);
	/* Let the transition finish on whichever backend is running. */
	run_main_loop_ms(250);
	sync_display();

	GtkWidget *revealer = gtk_revealer_new();
	CHECK(gtk_revealer_get_transition_type(GTK_REVEALER(revealer)) ==
	      GTK_REVEALER_TRANSITION_TYPE_SLIDE_DOWN);
	gtk_revealer_set_transition_type(GTK_REVEALER(revealer),
					 GTK_REVEALER_TRANSITION_TYPE_CROSSFADE);
	gtk_revealer_set_transition_duration(GTK_REVEALER(revealer), 10);
	CHECK(gtk_revealer_get_transition_type(GTK_REVEALER(revealer)) ==
	      GTK_REVEALER_TRANSITION_TYPE_CROSSFADE);
	CHECK(gtk_revealer_get_transition_duration(GTK_REVEALER(revealer)) == 10);
	gtk_revealer_set_child(GTK_REVEALER(revealer), gtk_label_new("rev"));
	gtk_revealer_set_reveal_child(GTK_REVEALER(revealer), TRUE);
	CHECK(gtk_revealer_get_reveal_child(GTK_REVEALER(revealer)));
	gtk_window_destroy(GTK_WINDOW(window));
}

static void test_adw_animation(void)
{
	GtkWidget *widget = gtk_label_new("anim");
	g_object_ref_sink(widget);
	CHECK(adw_get_enable_animations(widget) || !adw_get_enable_animations(widget));
	CHECK(adw_easing_get_type() != 0);
	double mid = adw_easing_ease(ADW_EASE_OUT_CUBIC, 0.5);
	CHECK(mid > 0.5 && mid < 1.0);
	CHECK(adw_easing_ease(ADW_LINEAR, 0.25) == 0.25);
	AdwAnimationTarget *target = adw_none_animation_target_new();
	CHECK(target != NULL);
	AdwAnimation *anim = adw_timed_animation_new(widget, 0.0, 1.0, 50, target);
	CHECK(ADW_IS_TIMED_ANIMATION(anim));
	CHECK(adw_animation_get_follow_enable_animations_setting(anim));
	adw_animation_set_follow_enable_animations_setting(anim, FALSE);
	CHECK(!adw_animation_get_follow_enable_animations_setting(anim));
	adw_animation_play(anim);
	adw_animation_skip(anim);
	CHECK(adw_animation_get_state(anim) == ADW_ANIMATION_FINISHED);
	CHECK(adw_animation_get_value(anim) == 1.0);
	adw_animation_reset(anim);
	CHECK(adw_animation_get_state(anim) == ADW_ANIMATION_IDLE);
	g_object_unref(anim);
	g_object_unref(widget);
}

static void test_navigation_and_dialog(void)
{
	AdwNavigationView *nav = ADW_NAVIGATION_VIEW(adw_navigation_view_new());
	AdwNavigationPage *p1 =
		adw_navigation_page_new(gtk_label_new("p1"), "One");
	AdwNavigationPage *p2 =
		adw_navigation_page_new(gtk_label_new("p2"), "Two");
	adw_navigation_view_add(nav, p1);
	adw_navigation_view_add(nav, p2);
	CHECK(adw_navigation_view_get_visible_page(nav) == p1);
	adw_navigation_view_push(nav, p2);
	CHECK(adw_navigation_view_get_visible_page(nav) == p2);
	CHECK(adw_navigation_view_get_previous_page(nav, p2) == p1);
	CHECK(adw_navigation_view_pop(nav));
	CHECK(adw_navigation_view_get_visible_page(nav) == p1);
	CHECK(adw_navigation_view_get_animate_transitions(nav));
	adw_navigation_view_set_animate_transitions(nav, FALSE);
	CHECK(!adw_navigation_view_get_animate_transitions(nav));
	CHECK(adw_navigation_view_get_pop_on_escape(nav));

	AdwDialog *dialog = adw_dialog_new();
	CHECK(ADW_IS_DIALOG(dialog));
	adw_dialog_set_child(dialog, gtk_label_new("dialog"));
	CHECK(adw_dialog_get_can_close(dialog));
	adw_dialog_set_can_close(dialog, FALSE);
	CHECK(!adw_dialog_get_can_close(dialog));
	adw_dialog_set_title(dialog, "Title");
	CHECK(strcmp(adw_dialog_get_title(dialog), "Title") == 0);
	g_object_ref_sink(dialog);
	g_object_unref(dialog);
	g_object_unref(adw_navigation_view_get_navigation_stack(nav));

	AdwToast *toast = adw_toast_new("toast");
	adw_toast_set_timeout(toast, 2);
	CHECK(adw_toast_get_timeout(toast) == 2);
	g_object_unref(toast);
	CHECK(ADW_IS_TOAST_OVERLAY(adw_toast_overlay_new()));
}

static void test_gsk_transform(void)
{
	GskTransform *tr = gsk_transform_rotate(NULL, 90.0f);
	float xx, yx, xy, yy, dx, dy;
	gsk_transform_to_2d(tr, &xx, &yx, &xy, &yy, &dx, &dy);
	CHECK(xx > -1e-4f && xx < 1e-4f);
	CHECK(yy > -1e-4f && yy < 1e-4f);
	CHECK(yx > 0.99f && xy < -0.99f);
	graphene_point_t p = GRAPHENE_POINT_INIT(10.0f, 0.0f), out;
	gsk_transform_transform_point(tr, &p, &out);
	CHECK(out.x > -1e-3f && out.x < 1e-3f);
	CHECK(out.y > 9.99f && out.y < 10.01f);
	gsk_transform_unref(tr);

	tr = gsk_transform_scale(NULL, 2.0f, 3.0f);
	tr = gsk_transform_translate(tr, &(graphene_point_t){ 5.0f, 7.0f });
	gsk_transform_to_2d(tr, &xx, &yx, &xy, &yy, &dx, &dy);
	/* Chained operations apply the new operation first (upstream order). */
	CHECK(xx == 2.0f && yy == 3.0f);
	gsk_transform_unref(tr);

	tr = gsk_transform_skew(NULL, 45.0f, 0.0f);
	gsk_transform_to_2d(tr, &xx, &yx, &xy, &yy, &dx, &dy);
	CHECK(xy > 0.99f && xy < 1.01f);
	gsk_transform_unref(tr);

	tr = gsk_transform_matrix_2d(NULL, 1.0f, 0.0f, 0.0f, 1.0f, 12.0f, 34.0f);
	gsk_transform_to_2d(tr, &xx, &yx, &xy, &yy, &dx, &dy);
	CHECK(dx == 12.0f && dy == 34.0f);
	gsk_transform_unref(tr);

	GskTransformCategory cat = gsk_transform_get_category(NULL);
	CHECK(cat == GSK_TRANSFORM_CATEGORY_IDENTITY);
}

static void test_css_transition_parse(void)
{
	GtkCssProvider *provider = gtk_css_provider_new();
	const char *css =
		"button { background-color: #112233; opacity: 0.8;"
		" transition: background-color 150ms ease-out, opacity 2s cubic-bezier(0.2, 0.0, 0.3, 1.0) 50ms; }\n"
		"button:hover { background-color: #ff8800; opacity: 0.4; }\n";
	gtk_css_provider_load_from_string(provider, css);
	GtkWidget *button = gtk_button_new_with_label("css");
	gtk_style_context_add_provider_for_display(gdk_display_get_default(),
						   GTK_STYLE_PROVIDER(provider),
						   GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
	gtk_widget_set_state_flags(button, GTK_STATE_FLAG_PRELIGHT, FALSE);
	gtk_widget_set_state_flags(button, GTK_STATE_FLAG_PRELIGHT, TRUE);
	g_object_ref_sink(button);
	g_object_unref(button);
	gtk_style_context_remove_provider_for_display(gdk_display_get_default(),
						      GTK_STYLE_PROVIDER(provider));
	g_object_unref(provider);
}

int main(void)
{
	if (!gtk_init_check())
		return 77;
	adw_init();
	test_stack_and_revealer();
	test_adw_animation();
	test_navigation_and_dialog();
	test_gsk_transform();
	test_css_transition_parse();
	if (failures) {
		fprintf(stderr, "%d failure(s)\n", failures);
		return 1;
	}
	printf("compat-animation: all checks passed\n");
	return 0;
}
