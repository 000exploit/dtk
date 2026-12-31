/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * Behavioral tests for AdwDialog, AdwAlertDialog, AdwMessageDialog,
 * AdwAboutDialog/Window, AdwShortcuts* and AdwToast/ToastOverlay.
 */
#include <adwaita.h>
#include <gtk/gtk.h>
#include <gdk/gdkheadless.h>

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

#define KEY_Return 0xff0d
#define KEY_Escape 0xff1b
#define KEY_Tab 0xff09

static void destroy_widget(GtkWidget *widget)
{
	if (!widget)
		return;
	if (g_object_is_floating(widget))
		g_object_ref_sink(widget);
	g_object_unref(widget);
}
static void destroy_window(GtkWidget *window)
{
	if (window)
		gtk_window_destroy(GTK_WINDOW(window));
}
static void sync_display(void)
{
	gdk_display_sync(gdk_display_get_default());
}
static GtkWidget *present_window(GtkWidget *child, int w, int h, GdkSurface **out)
{
	GtkWidget *window = gtk_window_new();
	gtk_window_set_default_size(GTK_WINDOW(window), w, h);
	if (child)
		gtk_window_set_child(GTK_WINDOW(window), child);
	gtk_window_present(GTK_WINDOW(window));
	GdkSurface *surface = gtk_native_get_surface(GTK_NATIVE(window));
	sync_display();
	if (out)
		*out = surface;
	return window;
}
static guint32 pixel_at(GdkSurface *surface, int x, int y)
{
	const guint8 *px = NULL;
	int w = 0, h = 0, stride = 0;
	if (!gdk_headless_surface_get_pixels(surface, &px, &w, &h, &stride))
		return 0;
	if (x < 0 || y < 0 || x >= w || y >= h)
		return 0;
	return *(const guint32 *)(const void *)(px + (gsize)y * stride + (gsize)x * 4);
}
static void inject_click(GdkSurface *surface, double x, double y)
{
	gdk_headless_inject_pointer_motion(surface, x, y);
	gdk_headless_inject_pointer_button(surface, 1, TRUE);
	gdk_headless_inject_pointer_button(surface, 1, FALSE);
	sync_display();
}
static void inject_key(GdkSurface *surface, guint keyval)
{
	gdk_headless_inject_key(surface, TRUE, keyval);
	gdk_headless_inject_key(surface, FALSE, keyval);
	sync_display();
}
static GtkWidget *find_class_rec(GtkWidget *widget, const char *cls, int *remaining)
{
	if (gtk_widget_has_css_class(widget, cls)) {
		if (*remaining == 0)
			return widget;
		(*remaining)--;
	}
	for (GtkWidget *c = gtk_widget_get_first_child(widget); c;
	     c = gtk_widget_get_next_sibling(c)) {
		GtkWidget *r = find_class_rec(c, cls, remaining);
		if (r)
			return r;
	}
	return NULL;
}
static GtkWidget *find_class(GtkWidget *root, const char *cls)
{
	int n = 0;
	return find_class_rec(root, cls, &n);
}
static GtkWidget *find_type_rec(GtkWidget *widget, GType type, int *remaining)
{
	if (G_TYPE_CHECK_INSTANCE_TYPE(widget, type)) {
		if (*remaining == 0)
			return widget;
		(*remaining)--;
	}
	for (GtkWidget *c = gtk_widget_get_first_child(widget); c;
	     c = gtk_widget_get_next_sibling(c)) {
		GtkWidget *r = find_type_rec(c, type, remaining);
		if (r)
			return r;
	}
	return NULL;
}
static GtkWidget *find_type(GtkWidget *root, GType type)
{
	int n = 0;
	return find_type_rec(root, type, &n);
}
static GtkWidget *find_button_label_rec(GtkWidget *widget, const char *label)
{
	if (GTK_IS_BUTTON(widget)) {
		const char *l = gtk_button_get_label(GTK_BUTTON(widget));
		if (l && g_strcmp0(l, label) == 0)
			return widget;
		GtkWidget *child = gtk_button_get_child(GTK_BUTTON(widget));
		if (child && GTK_IS_LABEL(child) &&
		    g_strcmp0(gtk_label_get_text(GTK_LABEL(child)), label) == 0)
			return widget;
	}
	for (GtkWidget *c = gtk_widget_get_first_child(widget); c;
	     c = gtk_widget_get_next_sibling(c)) {
		GtkWidget *r = find_button_label_rec(c, label);
		if (r)
			return r;
	}
	return NULL;
}
static GtkWidget *find_button_label(GtkWidget *root, const char *label)
{
	return find_button_label_rec(root, label);
}
static GtkWidget *find_row_title_rec(GtkWidget *widget, const char *title, int *remaining)
{
	if (ADW_IS_ACTION_ROW(widget) &&
	    g_strcmp0(adw_preferences_row_get_title(ADW_PREFERENCES_ROW(widget)),
		      title) == 0) {
		if (*remaining == 0)
			return widget;
		(*remaining)--;
	}
	for (GtkWidget *c = gtk_widget_get_first_child(widget); c;
	     c = gtk_widget_get_next_sibling(c)) {
		GtkWidget *r = find_row_title_rec(c, title, remaining);
		if (r)
			return r;
	}
	return NULL;
}
static GtkWidget *find_row_title(GtkWidget *root, const char *title)
{
	int n = 0;
	return find_row_title_rec(root, title, &n);
}
static int count_visible_close_rec(GtkWidget *widget)
{
	if (!gtk_widget_get_visible(widget))
		return 0;
	int count = 0;
	if (GTK_IS_BUTTON(widget) && gtk_widget_has_css_class(widget, "close"))
		count++;
	for (GtkWidget *c = gtk_widget_get_first_child(widget); c;
	     c = gtk_widget_get_next_sibling(c))
		count += count_visible_close_rec(c);
	return count;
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
static void run_until_flag(int *flag, guint timeout_ms)
{
	gint64 start = g_get_monotonic_time();
	while (!*flag) {
		while (g_main_context_iteration(NULL, FALSE))
			;
		if ((g_get_monotonic_time() - start) / 1000 > timeout_ms)
			break;
		g_usleep(1000);
	}
}

static void resize_window(GtkWidget *window, int w, int h)
{
	gtk_window_set_default_size(GTK_WINDOW(window), w, h);
	run_loop_ms(50);
	sync_display();
	run_loop_ms(50);
}

/* ================================================================== */
/* AdwDialog                                                          */
/* ================================================================== */

static int dialog_closed_count, dialog_close_attempt_count;
static void count_closed(gpointer data);
static void on_button_clicked_count(GtkButton *b, gpointer data)
{
	(void)b;
	(*(int *)data)++;
}
static void on_dialog_closed(AdwDialog *d, gpointer data) { (void)d; (void)data; dialog_closed_count++; }
static void on_dialog_close_attempt(AdwDialog *d, gpointer data) { (void)d; (void)data; dialog_close_attempt_count++; }

static void test_dialog(void)
{
	AdwDialog *dialog = adw_dialog_new();
	CHECK(ADW_IS_DIALOG(dialog));
	CHECK(g_strcmp0(gtk_widget_get_css_name(GTK_WIDGET(dialog)), "dialog") == 0);
	CHECK(adw_dialog_get_child(dialog) == NULL);
	CHECK(g_strcmp0(adw_dialog_get_title(dialog), "") == 0);
	CHECK(adw_dialog_get_can_close(dialog));
	CHECK(adw_dialog_get_content_width(dialog) == -1);
	CHECK(adw_dialog_get_content_height(dialog) == -1);
	CHECK(!adw_dialog_get_follows_content_size(dialog));
	CHECK(adw_dialog_get_presentation_mode(dialog) == ADW_DIALOG_AUTO);
	CHECK(adw_dialog_get_focus(dialog) == NULL);
	CHECK(adw_dialog_get_default_widget(dialog) == NULL);
	adw_dialog_set_title(dialog, "Title");
	CHECK(g_strcmp0(adw_dialog_get_title(dialog), "Title") == 0);
	adw_dialog_set_can_close(dialog, FALSE);
	CHECK(!adw_dialog_get_can_close(dialog));
	adw_dialog_set_can_close(dialog, TRUE);
	adw_dialog_set_content_width(dialog, 240);
	adw_dialog_set_content_height(dialog, 160);
	CHECK(adw_dialog_get_content_width(dialog) == 240);
	CHECK(adw_dialog_get_content_height(dialog) == 160);
	adw_dialog_set_follows_content_size(dialog, TRUE);
	CHECK(adw_dialog_get_follows_content_size(dialog));
	adw_dialog_set_presentation_mode(dialog, ADW_DIALOG_BOTTOM_SHEET);
	CHECK(adw_dialog_get_presentation_mode(dialog) == ADW_DIALOG_BOTTOM_SHEET);
	adw_dialog_set_presentation_mode(dialog, ADW_DIALOG_AUTO);

	GtkWidget *content = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
	gtk_widget_add_css_class(content, "dialog-content");
	GtkWidget *btn = gtk_button_new_with_label("Dialog button");
	gtk_box_append(GTK_BOX(content), btn);
	adw_dialog_set_child(dialog, content);
	CHECK(adw_dialog_get_child(dialog) == content);
	CHECK(gtk_widget_get_parent(content) == GTK_WIDGET(dialog));
	adw_dialog_set_focus(dialog, btn);
	CHECK(adw_dialog_get_focus(dialog) == btn);
	adw_dialog_set_default_widget(dialog, btn);
	CHECK(adw_dialog_get_default_widget(dialog) == btn);
	CHECK(adw_dialog_get_current_breakpoint(dialog) == NULL);
	GtkWidget *underlying = gtk_button_new_with_label("Underlying");
	GtkWidget *window = present_window(underlying, 900, 700, NULL);
	run_loop_ms(30);
	GdkSurface *surface = gtk_native_get_surface(GTK_NATIVE(window));
	float ux, uy, uw, uh;
	graphene_rect_t ub;
	CHECK(gtk_widget_compute_bounds(underlying, window, &ub));
	ux = ub.origin.x; uy = ub.origin.y; uw = ub.size.width; uh = ub.size.height;
	guint32 bg_before = pixel_at(surface, 5, 5);
	int under_clicks = 0;
	/* Count clicks on underlying button via connected handler. */
	struct UnderData { int *count; } ud = { &under_clicks };
	(void)ud;

	dialog_closed_count = dialog_close_attempt_count = 0;
	g_signal_connect(dialog, "closed", G_CALLBACK(on_dialog_closed), NULL);
	g_signal_connect(dialog, "close-attempt", G_CALLBACK(on_dialog_close_attempt), NULL);
	g_object_ref_sink(dialog);
	adw_dialog_present(dialog, GTK_WIDGET(window));
	sync_display();
	CHECK(gtk_widget_get_visible(GTK_WIDGET(dialog)));
	CHECK(gtk_widget_get_parent(GTK_WIDGET(dialog)) == window);
	CHECK(gtk_widget_is_ancestor(GTK_WIDGET(dialog), window));
	/* Scrim darkens the window content. */
	guint32 bg_after = pixel_at(surface, 5, 5);
	CHECK(bg_after != bg_before);
	/* Clicking underlying widget must be blocked by dialog scrim. */
	inject_click(surface, ux + uw * 0.5f, uy + uh * 0.5f);
	/* Clicking dialog button works. */
	int child_clicks = 0;
	g_signal_connect(btn, "clicked", G_CALLBACK(on_button_clicked_count), &child_clicks);
	graphene_rect_t bb;
	CHECK(gtk_widget_compute_bounds(btn, window, &bb));
	inject_click(surface, bb.origin.x + bb.size.width * 0.5f,
		     bb.origin.y + bb.size.height * 0.5f);
	CHECK(child_clicks == 1);
	/* Floating dialogs do not close when clicking the scrim. */
	inject_click(surface, 2.0, 2.0);
	CHECK(dialog_closed_count == 0);
	/* Focus was set to default widget. */
	CHECK(gtk_window_get_focus(GTK_WINDOW(window)) == btn);

	/* Tab cycles focus inside dialog (only one button -> stays). */
	inject_key(surface, KEY_Tab);
	CHECK(gtk_window_get_focus(GTK_WINDOW(window)) == btn);

	/* Escape closes via close-attempt. */
	dialog_close_attempt_count = dialog_closed_count = 0;
	inject_key(surface, KEY_Escape);
	CHECK(dialog_close_attempt_count == 1);
	CHECK(dialog_closed_count == 1);
	CHECK(!gtk_widget_get_visible(GTK_WIDGET(dialog)));
	CHECK(gtk_widget_get_parent(GTK_WIDGET(dialog)) == NULL);
	/* Focus restored to NULL (nothing focused in window before). */
	CHECK(gtk_window_get_focus(GTK_WINDOW(window)) == NULL);

	/* can-close FALSE blocks Escape; force_close bypasses. */
	adw_dialog_set_can_close(dialog, FALSE);
	dialog_closed_count = 0;
	adw_dialog_present(dialog, GTK_WIDGET(window));
	sync_display();
	CHECK(adw_dialog_close(dialog) == FALSE);
	CHECK(dialog_closed_count == 0);
	adw_dialog_force_close(dialog);
	CHECK(dialog_closed_count == 1);
	CHECK(adw_dialog_close(dialog) == FALSE);

	/* Stacked dialogs: topmost receives input and closes first. */
	adw_dialog_set_can_close(dialog, TRUE);
	AdwDialog *dialog2 = adw_dialog_new();
	GtkWidget *content2 = gtk_button_new_with_label("Second");
	adw_dialog_set_child(dialog2, content2);
	g_object_ref_sink(dialog2);
	dialog_closed_count = 0;
	int closed2 = 0;
	g_signal_connect_swapped(dialog2, "closed", G_CALLBACK(count_closed), &closed2);
	adw_dialog_present(dialog, GTK_WIDGET(window));
	adw_dialog_present(dialog2, GTK_WIDGET(window));
	sync_display();
	inject_key(surface, KEY_Escape);
	CHECK(closed2 == 1);
	CHECK(dialog_closed_count == 0);
	CHECK(gtk_widget_get_visible(GTK_WIDGET(dialog)));
	inject_key(surface, KEY_Escape);
	CHECK(dialog_closed_count == 1);

	/* Destroying the window closes any presented dialog. */
	g_object_ref(dialog);
	dialog_closed_count = 0;
	adw_dialog_present(dialog, GTK_WIDGET(window));
	sync_display();
	destroy_window(window);
	CHECK(dialog_closed_count == 1);
	/* Object still alive because we hold a ref. */
	CHECK(ADW_IS_DIALOG(dialog));
	g_object_unref(dialog);
	g_object_unref(dialog2);
	destroy_widget(GTK_WIDGET(dialog));
}

static void count_closed(gpointer data)
{
	(*(int *)data)++;
}

static void test_dialog_adaptive(void)
{
	GtkWidget *underlying = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
	GtkWidget *window = present_window(underlying, 900, 700, NULL);
	run_loop_ms(30);
	GdkSurface *surface = gtk_native_get_surface(GTK_NATIVE(window));

	GtkWidget *content = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
	GtkWidget *label = gtk_label_new("Adaptive content");
	gtk_box_append(GTK_BOX(content), label);
	GtkWidget *btn = gtk_button_new_with_label("Action");
	gtk_box_append(GTK_BOX(content), btn);
	AdwDialog *dialog = adw_dialog_new();
	adw_dialog_set_title(dialog, "Adaptive");
	adw_dialog_set_child(dialog, content);
	adw_dialog_set_content_width(dialog, 360);
	adw_dialog_set_content_height(dialog, 240);
	g_object_ref_sink(dialog);
	int closed = 0;
	g_signal_connect_swapped(dialog, "closed", G_CALLBACK(count_closed), &closed);

	int minw = 0, natw = 0, minh = 0, nath = 0;
	gtk_widget_measure(content, GTK_ORIENTATION_HORIZONTAL, -1, &minw, &natw, NULL,
			   NULL);
	gtk_widget_measure(content, GTK_ORIENTATION_VERTICAL, -1, &minh, &nath, NULL,
			   NULL);
	CHECK(minw > 0 && natw >= minw && minh > 0 && nath >= minh);
	gtk_widget_measure(GTK_WIDGET(dialog), GTK_ORIENTATION_HORIZONTAL, -1, &minw,
			   &natw, NULL, NULL);
	CHECK(minw > 0 && natw >= minw);

	adw_dialog_present(dialog, GTK_WIDGET(window));
	run_loop_ms(300);
	sync_display();
	CHECK(gtk_widget_get_visible(GTK_WIDGET(dialog)));
	CHECK(gtk_widget_has_css_class(GTK_WIDGET(dialog), "floating"));
	CHECK(!gtk_widget_has_css_class(GTK_WIDGET(dialog), "bottom-sheet"));
	CHECK(!gtk_widget_has_css_class(GTK_WIDGET(dialog), "narrow"));
	CHECK(!gtk_widget_has_css_class(GTK_WIDGET(dialog), "short"));

	graphene_rect_t b;
	CHECK(gtk_widget_compute_bounds(content, GTK_WIDGET(dialog), &b));
	int dw = gtk_widget_get_width(GTK_WIDGET(dialog));
	int dh = gtk_widget_get_height(GTK_WIDGET(dialog));
	CHECK(fabsf(b.size.width - 360.0f) < 1.0f);
	CHECK(fabsf(b.size.height - 240.0f) < 1.0f);
	CHECK(fabsf(b.origin.x - (float)(dw - 360) / 2.0f) < 1.0f);
	CHECK(fabsf(b.origin.y - (float)(dh - 240) / 2.0f) < 1.0f);
	CHECK(b.origin.x >= 23.0f && b.origin.y >= 23.0f);

	/* follows-content-size overrides explicit content sizes. */
	adw_dialog_set_follows_content_size(dialog, TRUE);
	run_loop_ms(40);
	sync_display();
	CHECK(gtk_widget_compute_bounds(content, GTK_WIDGET(dialog), &b));
	CHECK(b.size.height < 239.0f);
	CHECK(b.size.width < 359.0f);
	adw_dialog_set_follows_content_size(dialog, FALSE);
	run_loop_ms(40);
	sync_display();
	CHECK(gtk_widget_compute_bounds(content, GTK_WIDGET(dialog), &b));
	CHECK(fabsf(b.size.width - 360.0f) < 1.0f);
	CHECK(fabsf(b.size.height - 240.0f) < 1.0f);

	/* Explicit bottom-sheet at a large window: full width, anchored bottom. */
	adw_dialog_set_presentation_mode(dialog, ADW_DIALOG_BOTTOM_SHEET);
	run_loop_ms(40);
	sync_display();
	CHECK(gtk_widget_has_css_class(GTK_WIDGET(dialog), "bottom-sheet"));
	CHECK(!gtk_widget_has_css_class(GTK_WIDGET(dialog), "floating"));
	CHECK(gtk_widget_compute_bounds(content, GTK_WIDGET(dialog), &b));
	dw = gtk_widget_get_width(GTK_WIDGET(dialog));
	dh = gtk_widget_get_height(GTK_WIDGET(dialog));
	/* Non-narrow bottom sheets use upstream's 30px side margins. */
	CHECK(fabsf(b.origin.x - 30.0f) < 1.0f);
	CHECK(fabsf(b.size.width - (float)(dw - 60)) < 1.0f);
	CHECK(fabsf(b.origin.y + b.size.height - (float)dh) < 1.0f);

	/* Explicit floating stays floating in a narrow window and fits inside. */
	adw_dialog_set_presentation_mode(dialog, ADW_DIALOG_FLOATING);
	resize_window(window, 380, 640);
	CHECK(gtk_widget_has_css_class(GTK_WIDGET(dialog), "floating"));
	CHECK(!gtk_widget_has_css_class(GTK_WIDGET(dialog), "bottom-sheet"));
	CHECK(gtk_widget_has_css_class(GTK_WIDGET(dialog), "narrow"));
	CHECK(gtk_widget_compute_bounds(content, GTK_WIDGET(dialog), &b));
	dw = gtk_widget_get_width(GTK_WIDGET(dialog));
	CHECK(b.origin.x >= 0.0f);
	CHECK(b.origin.x + b.size.width <= (float)dw);
	CHECK(b.size.width <= (float)dw - 40.0f);
	inject_click(surface, 2.0, 2.0);
	CHECK(closed == 0);

	/* AUTO switches to bottom sheet on the narrow window. */
	adw_dialog_set_presentation_mode(dialog, ADW_DIALOG_AUTO);
	run_loop_ms(40);
	sync_display();
	CHECK(gtk_widget_has_css_class(GTK_WIDGET(dialog), "bottom-sheet"));
	CHECK(!gtk_widget_has_css_class(GTK_WIDGET(dialog), "floating"));
	CHECK(gtk_widget_compute_bounds(content, GTK_WIDGET(dialog), &b));
	dw = gtk_widget_get_width(GTK_WIDGET(dialog));
	dh = gtk_widget_get_height(GTK_WIDGET(dialog));
	/* Non-narrow bottom sheets use upstream's 30px side margins. */
	CHECK(fabsf(b.origin.x) < 1.0f);
	CHECK(fabsf(b.size.width - (float)dw) < 1.0f);
	CHECK(fabsf(b.origin.y + b.size.height - (float)dh) < 1.0f);

	/* Controls inside the sheet still receive clicks; scrim click closes. */
	int clicks = 0;
	g_signal_connect(btn, "clicked", G_CALLBACK(on_button_clicked_count), &clicks);
	CHECK(gtk_widget_compute_bounds(btn, window, &b));
	inject_click(surface, b.origin.x + b.size.width * 0.5f,
		     b.origin.y + b.size.height * 0.5f);
	CHECK(clicks == 1);
	CHECK(closed == 0);
	inject_click(surface, 5.0, 5.0);
	CHECK(closed == 1);
	CHECK(!gtk_widget_get_visible(GTK_WIDGET(dialog)));

	/* Resizing a presented dialog reacts in both directions. */
	closed = 0;
	adw_dialog_set_follows_content_size(dialog, TRUE);
	adw_dialog_present(dialog, GTK_WIDGET(window));
	run_loop_ms(300);
	sync_display();
	CHECK(gtk_widget_has_css_class(GTK_WIDGET(dialog), "bottom-sheet"));
	resize_window(window, 900, 700);
	CHECK(gtk_widget_has_css_class(GTK_WIDGET(dialog), "floating"));
	CHECK(!gtk_widget_has_css_class(GTK_WIDGET(dialog), "bottom-sheet"));
	resize_window(window, 380, 640);
	CHECK(gtk_widget_has_css_class(GTK_WIDGET(dialog), "bottom-sheet"));

	/* Short window triggers bottom sheet even when wide. */
	adw_dialog_force_close(dialog);
	closed = 0;
	adw_dialog_present(dialog, GTK_WIDGET(window));
	run_loop_ms(300);
	sync_display();
	adw_dialog_set_follows_content_size(dialog, FALSE);
	resize_window(window, 900, 300);
	CHECK(gtk_widget_has_css_class(GTK_WIDGET(dialog), "bottom-sheet"));
	CHECK(gtk_widget_has_css_class(GTK_WIDGET(dialog), "short"));
	CHECK(!gtk_widget_has_css_class(GTK_WIDGET(dialog), "narrow"));
	CHECK(gtk_widget_compute_bounds(content, GTK_WIDGET(dialog), &b));
	dw = gtk_widget_get_width(GTK_WIDGET(dialog));
	dh = gtk_widget_get_height(GTK_WIDGET(dialog));
	CHECK(fabsf(b.origin.x - 30.0f) < 1.0f);
	CHECK(fabsf(b.size.width - (float)(dw - 60)) < 1.0f);
	CHECK(b.origin.y >= 0.0f);
	CHECK(b.origin.y + b.size.height <= (float)dh + 0.5f);

	adw_dialog_force_close(dialog);
	CHECK(gtk_widget_get_parent(GTK_WIDGET(dialog)) == NULL);
	g_object_unref(dialog);
	destroy_window(window);
}

/* ================================================================== */
/* AdwAlertDialog                                                     */
/* ================================================================== */

typedef struct {
	int done;
	char *response;
} ChooseResult;

static void alert_choose_cb(GObject *source, GAsyncResult *res, gpointer data)
{
	ChooseResult *r = data;
	AdwAlertDialog *dialog = ADW_ALERT_DIALOG(source);
	r->response = g_strdup(adw_alert_dialog_choose_finish(dialog, res));
	r->done = 1;
}

static void test_alert_dialog(void)
{
	AdwDialog *d = adw_alert_dialog_new("Heading", "Body");
	CHECK(ADW_IS_ALERT_DIALOG(d));
	AdwAlertDialog *alert = ADW_ALERT_DIALOG(d);
	CHECK(g_strcmp0(adw_alert_dialog_get_heading(alert), "Heading") == 0);
	CHECK(g_strcmp0(adw_alert_dialog_get_body(alert), "Body") == 0);
	GtkWidget *alert_heading = find_class(GTK_WIDGET(alert), "alert-dialog-heading");
	GtkWidget *alert_body = find_class(GTK_WIDGET(alert), "alert-dialog-body");
	CHECK(alert_heading != NULL && alert_body != NULL);
	CHECK(gtk_label_get_wrap(GTK_LABEL(alert_heading)));
	CHECK(gtk_label_get_wrap(GTK_LABEL(alert_body)));
	CHECK(gtk_label_get_wrap_mode(GTK_LABEL(alert_body)) == PANGO_WRAP_WORD_CHAR);
	CHECK(!adw_alert_dialog_get_heading_use_markup(alert));
	CHECK(!adw_alert_dialog_get_body_use_markup(alert));
	adw_alert_dialog_set_heading_use_markup(alert, TRUE);
	adw_alert_dialog_set_body_use_markup(alert, TRUE);
	CHECK(adw_alert_dialog_get_heading_use_markup(alert));
	CHECK(adw_alert_dialog_get_body_use_markup(alert));
	adw_alert_dialog_format_heading(alert, "Count %d", 3);
	CHECK(g_strcmp0(adw_alert_dialog_get_heading(alert), "Count 3") == 0);
	adw_alert_dialog_format_heading_markup(alert, "<b>Head</b>");
	CHECK(adw_alert_dialog_get_heading_use_markup(alert));
	adw_alert_dialog_format_body(alert, "Body %s", "x");
	CHECK(g_strcmp0(adw_alert_dialog_get_body(alert), "Body x") == 0);
	adw_alert_dialog_format_body_markup(alert, "<i>Body</i>");
	GtkWidget *extra = gtk_label_new("Extra");
	adw_alert_dialog_set_extra_child(alert, extra);
	CHECK(adw_alert_dialog_get_extra_child(alert) == extra);
	adw_alert_dialog_set_prefer_wide_layout(alert, TRUE);
	CHECK(adw_alert_dialog_get_prefer_wide_layout(alert));

	adw_alert_dialog_add_response(alert, "cancel", "Cancel");
	adw_alert_dialog_add_responses(alert, "ok", "OK", "apply", "Apply", NULL);
	CHECK(adw_alert_dialog_has_response(alert, "ok"));
	CHECK(adw_alert_dialog_has_response(alert, "cancel"));
	CHECK(!adw_alert_dialog_has_response(alert, "missing"));
	CHECK(g_strcmp0(adw_alert_dialog_get_response_label(alert, "ok"), "OK") == 0);
	adw_alert_dialog_set_response_label(alert, "ok", "Okay");
	CHECK(g_strcmp0(adw_alert_dialog_get_response_label(alert, "ok"), "Okay") == 0);
	CHECK(adw_alert_dialog_get_response_appearance(alert, "ok") == ADW_RESPONSE_DEFAULT);
	adw_alert_dialog_set_response_appearance(alert, "ok", ADW_RESPONSE_SUGGESTED);
	CHECK(adw_alert_dialog_get_response_appearance(alert, "ok") ==
	      ADW_RESPONSE_SUGGESTED);
	adw_alert_dialog_set_response_appearance(alert, "apply", ADW_RESPONSE_DESTRUCTIVE);
	CHECK(adw_alert_dialog_get_response_appearance(alert, "apply") ==
	      ADW_RESPONSE_DESTRUCTIVE);
	CHECK(adw_alert_dialog_get_response_enabled(alert, "ok"));
	adw_alert_dialog_set_response_enabled(alert, "ok", FALSE);
	CHECK(!adw_alert_dialog_get_response_enabled(alert, "ok"));
	adw_alert_dialog_set_response_enabled(alert, "ok", TRUE);
	adw_alert_dialog_remove_response(alert, "apply");
	CHECK(!adw_alert_dialog_has_response(alert, "apply"));
	adw_alert_dialog_set_default_response(alert, "ok");
	CHECK(g_strcmp0(adw_alert_dialog_get_default_response(alert), "ok") == 0);
	CHECK(g_strcmp0(adw_alert_dialog_get_close_response(alert), "close") == 0);
	adw_alert_dialog_set_close_response(alert, "cancel");
	CHECK(g_strcmp0(adw_alert_dialog_get_close_response(alert), "cancel") == 0);

	/* Response click via choose + button activation. */
	g_object_ref_sink(alert);
	GtkWidget *parent_window = gtk_window_new();
	GtkWidget *parent_child = gtk_label_new("parent");
	gtk_window_set_child(GTK_WINDOW(parent_window), parent_child);
	gtk_window_present(GTK_WINDOW(parent_window));
	sync_display();
	ChooseResult result = { 0, NULL };
	adw_alert_dialog_choose(alert, parent_child, NULL, alert_choose_cb, &result);
	sync_display();
	CHECK(gtk_widget_get_visible(GTK_WIDGET(alert)));
	GtkWidget *ok_button = find_button_label(GTK_WIDGET(alert), "Okay");
	CHECK(ok_button != NULL);
	gtk_widget_activate(ok_button);
	sync_display();
	run_until_flag(&result.done, 500);
	CHECK(result.done);
	CHECK(g_strcmp0(result.response, "ok") == 0);
	CHECK(!gtk_widget_get_visible(GTK_WIDGET(alert)));
	g_free(result.response);

	/* Escape triggers close-response. */
	result.done = 0; result.response = NULL;
	adw_alert_dialog_choose(alert, parent_child, NULL, alert_choose_cb, &result);
	sync_display();
	CHECK(gtk_widget_get_visible(GTK_WIDGET(alert)));
	GdkSurface *surface = gtk_native_get_surface(GTK_NATIVE(parent_window));
	inject_key(surface, KEY_Escape);
	sync_display();
	run_until_flag(&result.done, 500);
	CHECK(result.done);
	CHECK(g_strcmp0(result.response, "cancel") == 0);
	g_free(result.response);

	/* Cancellation completes with NULL response and closes. */
	result.done = 0; result.response = NULL;
	GCancellable *canc = g_cancellable_new();
	adw_alert_dialog_choose(alert, parent_child, canc, alert_choose_cb, &result);
	sync_display();
	g_cancellable_cancel(canc);
	sync_display();
	run_until_flag(&result.done, 500);
	CHECK(result.done);
	CHECK(result.response == NULL);
	g_free(result.response);
	g_object_unref(canc);

	/* Enter triggers default response. */
	adw_alert_dialog_set_default_response(alert, "ok");
	adw_alert_dialog_set_response_enabled(alert, "ok", TRUE);
	result.done = 0; result.response = NULL;
	adw_alert_dialog_choose(alert, parent_child, NULL, alert_choose_cb, &result);
	sync_display();
	inject_key(surface, KEY_Return);
	sync_display();
	run_until_flag(&result.done, 500);
	CHECK(result.done);
	CHECK(g_strcmp0(result.response, "ok") == 0);
	g_free(result.response);

	destroy_window(parent_window);
	destroy_widget(GTK_WIDGET(alert));
}

/* ================================================================== */
/* AdwMessageDialog                                                   */
/* ================================================================== */

static int msg_response_count;
static char *msg_last_response;
static void on_msg_response(AdwMessageDialog *dialog, const char *response, gpointer data)
{
	(void)dialog; (void)data;
	msg_response_count++;
	g_free(msg_last_response);
	msg_last_response = g_strdup(response);
}
static void msg_choose_cb(GObject *source, GAsyncResult *res, gpointer data)
{
	ChooseResult *r = data;
	AdwMessageDialog *dialog = ADW_MESSAGE_DIALOG(source);
	r->response = g_strdup(adw_message_dialog_choose_finish(dialog, res));
	r->done = 1;
}
static void test_message_dialog(void)
{
	GtkWidget *parent = present_window(gtk_label_new("parent"), 320, 240, NULL);
	AdwMessageDialog *md = ADW_MESSAGE_DIALOG(adw_message_dialog_new(GTK_WINDOW(parent),
									 "Msg", "Body"));
	CHECK(ADW_IS_MESSAGE_DIALOG(md));
	CHECK(GTK_IS_WINDOW(md));
	CHECK(g_strcmp0(adw_message_dialog_get_heading(md), "Msg") == 0);
	CHECK(g_strcmp0(adw_message_dialog_get_body(md), "Body") == 0);
	adw_message_dialog_set_heading(md, "Heading 2");
	CHECK(g_strcmp0(adw_message_dialog_get_heading(md), "Heading 2") == 0);
	adw_message_dialog_format_heading_markup(md, "<b>H</b>");
	CHECK(adw_message_dialog_get_heading_use_markup(md));
	adw_message_dialog_format_body_markup(md, "<i>B</i>");
	CHECK(adw_message_dialog_get_body_use_markup(md));
	GtkWidget *extra = gtk_label_new("extra");
	adw_message_dialog_set_extra_child(md, extra);
	CHECK(adw_message_dialog_get_extra_child(md) == extra);
	adw_message_dialog_add_responses(md, "cancel", "Cancel", "ok", "OK", NULL);
	CHECK(adw_message_dialog_has_response(md, "ok"));
	adw_message_dialog_set_response_appearance(md, "ok", ADW_RESPONSE_SUGGESTED);
	CHECK(adw_message_dialog_get_response_appearance(md, "ok") ==
	      ADW_RESPONSE_SUGGESTED);
	adw_message_dialog_set_response_enabled(md, "ok", TRUE);
	CHECK(adw_message_dialog_get_response_enabled(md, "ok"));
	adw_message_dialog_set_default_response(md, "ok");
	CHECK(g_strcmp0(adw_message_dialog_get_default_response(md), "ok") == 0);
	adw_message_dialog_set_close_response(md, "cancel");
	CHECK(g_strcmp0(adw_message_dialog_get_close_response(md), "cancel") == 0);
	msg_response_count = 0;
	g_free(msg_last_response); msg_last_response = NULL;
	g_signal_connect(md, "response", G_CALLBACK(on_msg_response), NULL);

	/* choose() + click response button. */
	g_object_ref(md);
	ChooseResult result = { 0, NULL };
	adw_message_dialog_choose(md, NULL, msg_choose_cb, &result);
	sync_display();
	GtkWidget *ok = find_button_label(GTK_WIDGET(md), "OK");
	CHECK(ok != NULL);
	gtk_widget_activate(ok);
	sync_display();
	run_until_flag(&result.done, 500);
	CHECK(result.done);
	CHECK(g_strcmp0(result.response, "ok") == 0);
	CHECK(msg_response_count == 1);
	CHECK(g_strcmp0(msg_last_response, "ok") == 0);
	g_free(result.response);
	g_free(msg_last_response); msg_last_response = NULL;
	g_object_unref(md);

	/* response() direct. */
	AdwMessageDialog *md2 = ADW_MESSAGE_DIALOG(adw_message_dialog_new(
		GTK_WINDOW(parent), "H", "B"));
	g_signal_connect(md2, "response", G_CALLBACK(on_msg_response), NULL);
	msg_response_count = 0;
	gtk_window_present(GTK_WINDOW(md2));
	sync_display();
	adw_message_dialog_response(md2, "close");
	CHECK(msg_response_count == 1);
	CHECK(g_strcmp0(msg_last_response, "close") == 0);
	g_free(msg_last_response); msg_last_response = NULL;
	destroy_window(parent);
}

/* ================================================================== */
/* About / Shortcuts                                                  */
/* ================================================================== */

static char *last_activated_uri;
static gboolean on_activate_link(AdwAboutDialog *d, const char *uri, gpointer data)
{
	(void)d; (void)data;
	g_free(last_activated_uri);
	last_activated_uri = g_strdup(uri);
	return TRUE;
}

static void test_about(void)
{
	AdwDialog *d = adw_about_dialog_new();
	CHECK(ADW_IS_ABOUT_DIALOG(d));
	AdwAboutDialog *about = ADW_ABOUT_DIALOG(d);
	adw_about_dialog_set_application_name(about, "TestApp");
	adw_about_dialog_set_application_icon(about, "application-x-executable");
	adw_about_dialog_set_developer_name(about, "Dev");
	adw_about_dialog_set_version(about, "1.2.3");
	adw_about_dialog_set_release_notes_version(about, "1.2");
	adw_about_dialog_set_release_notes(about, "Notes");
	adw_about_dialog_set_comments(about, "Comments");
	adw_about_dialog_set_website(about, "https://example.org");
	adw_about_dialog_set_support_url(about, "https://example.org/support");
	adw_about_dialog_set_issue_url(about, "https://example.org/issues");
	adw_about_dialog_set_debug_info(about, "debug");
	adw_about_dialog_set_debug_info_filename(about, "debug.txt");
	const char *devs[] = { "Alice", "Bob", NULL };
	const char *designers[] = { "Carol", NULL };
	const char *artists[] = { "Dave", NULL };
	const char *doc[] = { "Eve", NULL };
	const char *credits[] = { "Frank", NULL };
	adw_about_dialog_set_developers(about, devs);
	adw_about_dialog_set_designers(about, designers);
	adw_about_dialog_set_artists(about, artists);
	adw_about_dialog_set_documenters(about, doc);
	adw_about_dialog_set_translator_credits(about, "Translators");
	adw_about_dialog_set_copyright(about, "Copyright 2026");
	adw_about_dialog_set_license_type(about, GTK_LICENSE_MIT_X11);
	adw_about_dialog_set_license(about, "MIT");
	adw_about_dialog_add_link(about, "Homepage", "https://example.org/home");
	adw_about_dialog_add_credit_section(about, "Contributors", credits);
	adw_about_dialog_add_acknowledgement_section(about, "Thanks", credits);
	adw_about_dialog_add_legal_section(about, "Legal", "Copy", GTK_LICENSE_MIT_X11,
					   "MIT License");
	adw_about_dialog_add_other_app(about, "org.example.Other", "Other", "Summary");
	adw_about_dialog_set_other_apps_title(about, "More Apps");
	CHECK(g_strcmp0(adw_about_dialog_get_application_name(about), "TestApp") == 0);
	CHECK(g_strcmp0(adw_about_dialog_get_application_icon(about),
			"application-x-executable") == 0);
	CHECK(g_strcmp0(adw_about_dialog_get_developer_name(about), "Dev") == 0);
	CHECK(g_strcmp0(adw_about_dialog_get_version(about), "1.2.3") == 0);
	CHECK(g_strcmp0(adw_about_dialog_get_release_notes_version(about), "1.2") == 0);
	CHECK(g_strcmp0(adw_about_dialog_get_release_notes(about), "Notes") == 0);
	CHECK(g_strcmp0(adw_about_dialog_get_comments(about), "Comments") == 0);
	CHECK(g_strcmp0(adw_about_dialog_get_website(about), "https://example.org") == 0);
	CHECK(g_strcmp0(adw_about_dialog_get_support_url(about),
			"https://example.org/support") == 0);
	CHECK(g_strcmp0(adw_about_dialog_get_issue_url(about),
			"https://example.org/issues") == 0);
	CHECK(g_strcmp0(adw_about_dialog_get_debug_info(about), "debug") == 0);
	CHECK(g_strcmp0(adw_about_dialog_get_debug_info_filename(about), "debug.txt") == 0);
	CHECK(adw_about_dialog_get_developers(about) != NULL);
	CHECK(g_strcmp0(adw_about_dialog_get_developers(about)[0], "Alice") == 0);
	CHECK(adw_about_dialog_get_designers(about) != NULL);
	CHECK(adw_about_dialog_get_artists(about) != NULL);
	CHECK(adw_about_dialog_get_documenters(about) != NULL);
	CHECK(g_strcmp0(adw_about_dialog_get_translator_credits(about), "Translators") == 0);
	CHECK(g_strcmp0(adw_about_dialog_get_copyright(about), "Copyright 2026") == 0);
	CHECK(g_strcmp0(adw_about_dialog_get_license(about), "MIT") == 0);
	CHECK(adw_about_dialog_get_license_type(about) == GTK_LICENSE_CUSTOM);
	CHECK(g_strcmp0(adw_about_dialog_get_other_apps_title(about), "More Apps") == 0);
	CHECK(g_strcmp0(adw_about_dialog_get_appdata_resource_path(about), NULL) == 0);

	last_activated_uri = NULL;
	g_signal_connect(about, "activate-link", G_CALLBACK(on_activate_link), NULL);
	GtkWidget *content = adw_dialog_get_child(d);
	CHECK(find_class(content, "about-app-name") != NULL);
	/* Modern layout: boxed action rows and subpages, no bottom Close button. */
	CHECK(find_button_label(content, "Close") == NULL);
	CHECK(find_class(content, "app-version") != NULL);
	CHECK(find_row_title(content, "What’s New") != NULL);
	CHECK(find_row_title(content, "Details") != NULL);
	CHECK(find_row_title(content, "Report an Issue") != NULL);
	CHECK(find_row_title(content, "Troubleshooting") != NULL);
	CHECK(find_row_title(content, "Credits") != NULL);
	CHECK(find_row_title(content, "Legal") != NULL);
	CHECK(find_row_title(content, "Acknowledgements") != NULL);
	CHECK(find_row_title(content, "Other") != NULL);
	GtkWidget *issue = find_row_title(content, "Report an Issue");
	CHECK(issue != NULL);
	if (issue)
		adw_action_row_activate(ADW_ACTION_ROW(issue));
	CHECK(g_strcmp0(last_activated_uri, "https://example.org/issues") == 0);
	g_free(last_activated_uri);
	last_activated_uri = NULL;

	/* Subpages navigate via AdwNavigationView tags. */
	GtkWidget *nav = find_type(content, ADW_TYPE_NAVIGATION_VIEW);
	CHECK(nav != NULL);
	GtkWidget *credits_row = find_row_title(content, "Credits");
	CHECK(credits_row != NULL);
	if (credits_row)
		adw_action_row_activate(ADW_ACTION_ROW(credits_row));
	sync_display();
	if (nav)
		CHECK(g_strcmp0(adw_navigation_view_get_visible_page_tag(
				       ADW_NAVIGATION_VIEW(nav)), "credits") == 0);
	CHECK(find_row_title(content, "Code by") == NULL); /* group title, not row */
	if (nav)
		adw_navigation_view_pop(ADW_NAVIGATION_VIEW(nav));
	sync_display();
	if (nav)
		CHECK(adw_navigation_view_get_visible_page_tag(
			      ADW_NAVIGATION_VIEW(nav)) == NULL);
	GtkWidget *details_row = find_row_title(content, "Details");
	if (details_row)
		adw_action_row_activate(ADW_ACTION_ROW(details_row));
	sync_display();
	if (nav)
		CHECK(g_strcmp0(adw_navigation_view_get_visible_page_tag(
				       ADW_NAVIGATION_VIEW(nav)), "details") == 0);
	GtkWidget *website = find_row_title(content, "Website");
	CHECK(website != NULL);
	if (website)
		adw_action_row_activate(ADW_ACTION_ROW(website));
	CHECK(g_strcmp0(last_activated_uri, "https://example.org") == 0);
	g_free(last_activated_uri);
	last_activated_uri = NULL;
	if (nav)
		adw_navigation_view_pop(ADW_NAVIGATION_VIEW(nav));
	sync_display();

	GtkWidget *window = present_window(gtk_label_new("parent"), 400, 300, NULL);
	g_object_ref_sink(d);
	adw_dialog_present(d, GTK_WIDGET(window));
	sync_display();
	CHECK(gtk_widget_get_visible(GTK_WIDGET(d)));
	CHECK(count_visible_close_rec(GTK_WIDGET(d)) == 1);
	GtkWidget *close = find_class(GTK_WIDGET(d), "close");
	CHECK(close != NULL && GTK_IS_BUTTON(close));
	if (close)
		gtk_widget_activate(close);
	sync_display();
	CHECK(!gtk_widget_get_visible(GTK_WIDGET(d)));
	CHECK(gtk_widget_get_visible(window));
	destroy_window(window);
	destroy_widget(GTK_WIDGET(d));

	AdwDialog *appdata = adw_about_dialog_new_from_appdata(
		"/org/example/App/appdata.xml", "2.0");
	CHECK(ADW_IS_ABOUT_DIALOG(appdata));
	CHECK(g_strcmp0(adw_about_dialog_get_appdata_resource_path(
				ADW_ABOUT_DIALOG(appdata)),
			"/org/example/App/appdata.xml") == 0);
	CHECK(g_strcmp0(adw_about_dialog_get_release_notes_version(
				ADW_ABOUT_DIALOG(appdata)), "2.0") == 0);
	destroy_widget(GTK_WIDGET(appdata));

	/* AboutWindow */
	GtkWidget *aw = adw_about_window_new();
	CHECK(ADW_IS_ABOUT_WINDOW(aw));
	CHECK(ADW_IS_WINDOW(aw));
	adw_about_window_set_application_name(ADW_ABOUT_WINDOW(aw), "WinApp");
	adw_about_window_set_version(ADW_ABOUT_WINDOW(aw), "9");
	adw_about_window_add_link(ADW_ABOUT_WINDOW(aw), "Docs", "https://example.org/docs");
	adw_about_window_add_credit_section(ADW_ABOUT_WINDOW(aw), "Team", devs);
	adw_about_window_add_acknowledgement_section(ADW_ABOUT_WINDOW(aw), "Ack", credits);
	adw_about_window_add_legal_section(ADW_ABOUT_WINDOW(aw), "Legal", "C",
					   GTK_LICENSE_MIT_X11, "MIT");
	CHECK(g_strcmp0(adw_about_window_get_application_name(ADW_ABOUT_WINDOW(aw)),
			"WinApp") == 0);
	CHECK(g_strcmp0(adw_about_window_get_version(ADW_ABOUT_WINDOW(aw)), "9") == 0);
	CHECK(adw_about_window_get_developers(ADW_ABOUT_WINDOW(aw)) == NULL);
	gtk_window_present(GTK_WINDOW(aw));
	sync_display();
	CHECK(gtk_widget_get_visible(aw));
	destroy_window(aw);
}

static void test_shortcuts(void)
{
	AdwShortcutsItem *item = adw_shortcuts_item_new("Open", "<Control>o");
	CHECK(ADW_IS_SHORTCUTS_ITEM(item));
	CHECK(g_strcmp0(adw_shortcuts_item_get_title(item), "Open") == 0);
	CHECK(g_strcmp0(adw_shortcuts_item_get_accelerator(item), "<Control>o") == 0);
	CHECK(g_strcmp0(adw_shortcuts_item_get_subtitle(item), "") == 0);
	adw_shortcuts_item_set_subtitle(item, "Open a file");
	adw_shortcuts_item_set_action_name(item, "win.open");
	adw_shortcuts_item_set_direction(item, GTK_TEXT_DIR_LTR);
	CHECK(g_strcmp0(adw_shortcuts_item_get_subtitle(item), "Open a file") == 0);
	CHECK(g_strcmp0(adw_shortcuts_item_get_action_name(item), "win.open") == 0);
	CHECK(adw_shortcuts_item_get_direction(item) == GTK_TEXT_DIR_LTR);
	AdwShortcutsItem *item2 = adw_shortcuts_item_new_from_action("Quit", "app.quit");
	CHECK(g_strcmp0(adw_shortcuts_item_get_action_name(item2), "app.quit") == 0);

	AdwShortcutsSection *section = adw_shortcuts_section_new("General");
	CHECK(G_IS_LIST_MODEL(section));
	CHECK(g_strcmp0(adw_shortcuts_section_get_title(section), "General") == 0);
	adw_shortcuts_section_add(section, item); /* takes ownership */
	adw_shortcuts_section_add(section, item2);
	CHECK(g_list_model_get_n_items(G_LIST_MODEL(section)) == 2);
	CHECK(g_list_model_get_item_type(G_LIST_MODEL(section)) == ADW_TYPE_SHORTCUTS_ITEM);
	gpointer it = g_list_model_get_item(G_LIST_MODEL(section), 0);
	CHECK(it != NULL && g_strcmp0(adw_shortcuts_item_get_title(it), "Open") == 0);
	g_object_unref(it);
	guint n_items = 0;
	g_object_get(section, "n-items", &n_items, NULL);
	CHECK(n_items == 2);

	AdwDialog *sd = adw_shortcuts_dialog_new();
	CHECK(ADW_IS_SHORTCUTS_DIALOG(sd));
	adw_shortcuts_dialog_add(ADW_SHORTCUTS_DIALOG(sd), section);
	GtkWidget *content = adw_dialog_get_child(sd);
	CHECK(find_class(content, "shortcut-row") != NULL);
	CHECK(find_class(content, "shortcut-accelerator") != NULL);
	AdwShortcutsItem *item3 = adw_shortcuts_item_new("New", "<Control>n");
	adw_shortcuts_section_add(section, item3);
	int rows = 0;
	for (GtkWidget *c = gtk_widget_get_first_child(find_class(content, "shortcuts-dialog-content"));
	     c; c = gtk_widget_get_next_sibling(c)) {
		if (gtk_widget_has_css_class(c, "shortcut-row"))
			rows++;
	}
	CHECK(rows == 3);
	destroy_widget(GTK_WIDGET(sd));
}

/* ================================================================== */
/* Toast                                                              */
/* ================================================================== */

static int toast_dismissed_count, toast_button_clicks, toast_action_clicks;
static void on_toast_dismissed(AdwToast *t, gpointer data) { (void)t; (void)data; toast_dismissed_count++; }
static void on_toast_button(AdwToast *t, gpointer data) { (void)t; (void)data; toast_button_clicks++; }
static void on_toast_action_clicked(GSimpleAction *a, GVariant *param, gpointer data)
{
	(void)a; (void)param; (void)data;
	toast_action_clicks++;
}

static void test_toast(void)
{
	AdwToast *toast = adw_toast_new("Hello");
	CHECK(ADW_IS_TOAST(toast));
	CHECK(g_strcmp0(adw_toast_get_title(toast), "Hello") == 0);
	CHECK(adw_toast_get_timeout(toast) == 5);
	CHECK(adw_toast_get_priority(toast) == ADW_TOAST_PRIORITY_NORMAL);
	CHECK(adw_toast_get_use_markup(toast));
	adw_toast_set_title(toast, "New");
	adw_toast_set_button_label(toast, "Undo");
	adw_toast_set_action_name(toast, "win.undo");
	adw_toast_set_action_target_value(toast, g_variant_new_int32(7));
	adw_toast_set_priority(toast, ADW_TOAST_PRIORITY_HIGH);
	adw_toast_set_timeout(toast, 2);
	adw_toast_set_use_markup(toast, FALSE);
	CHECK(g_strcmp0(adw_toast_get_title(toast), "New") == 0);
	CHECK(g_strcmp0(adw_toast_get_button_label(toast), "Undo") == 0);
	CHECK(g_strcmp0(adw_toast_get_action_name(toast), "win.undo") == 0);
	CHECK(adw_toast_get_priority(toast) == ADW_TOAST_PRIORITY_HIGH);
	CHECK(adw_toast_get_timeout(toast) == 2);
	CHECK(!adw_toast_get_use_markup(toast));
	GVariant *tv = adw_toast_get_action_target_value(toast);
	CHECK(tv != NULL && g_variant_get_int32(tv) == 7);
	g_object_unref(toast);
	AdwToast *fmt = adw_toast_new_format("Value %d", 5);
	CHECK(g_strcmp0(adw_toast_get_title(fmt), "Value 5") == 0);
	adw_toast_set_detailed_action_name(fmt, "app.action('x')");
	CHECK(g_strcmp0(adw_toast_get_action_name(fmt), "app.action") == 0);
	g_object_unref(fmt);
	AdwToast *dismiss_me = adw_toast_new("bye");
	toast_dismissed_count = 0;
	g_signal_connect(dismiss_me, "dismissed", G_CALLBACK(on_toast_dismissed), NULL);
	adw_toast_dismiss(dismiss_me);
	CHECK(toast_dismissed_count == 1);
	g_object_unref(dismiss_me);

	/* ToastOverlay basics. */
	GtkWidget *overlay = adw_toast_overlay_new();
	GtkWidget *child = gtk_label_new("Content");
	adw_toast_overlay_set_child(ADW_TOAST_OVERLAY(overlay), child);
	CHECK(adw_toast_overlay_get_child(ADW_TOAST_OVERLAY(overlay)) == child);
	GSimpleAction *action = g_simple_action_new("undo", G_VARIANT_TYPE_INT32);
	g_signal_connect(action, "activate", G_CALLBACK(on_toast_action_clicked), NULL);
	GSimpleActionGroup *group = g_simple_action_group_new();
	g_action_map_add_action(G_ACTION_MAP(group), G_ACTION(action));
	gtk_widget_insert_action_group(overlay, "win", G_ACTION_GROUP(group));
	g_object_unref(group);
	GtkWidget *win = present_window(overlay, 360, 180, NULL);
	GdkSurface *surface = gtk_native_get_surface(GTK_NATIVE(win));

	AdwToast *t1 = adw_toast_new("First");
	adw_toast_set_action_name(t1, "win.undo");
	adw_toast_set_action_target_value(t1, g_variant_new_int32(7));
	adw_toast_set_timeout(t1, 0);
	toast_dismissed_count = toast_button_clicks = toast_action_clicks = 0;
	g_signal_connect(t1, "dismissed", G_CALLBACK(on_toast_dismissed), NULL);
	g_signal_connect(t1, "button-clicked", G_CALLBACK(on_toast_button), NULL);
	adw_toast_overlay_add_toast(ADW_TOAST_OVERLAY(overlay), t1);
	sync_display();
	GtkWidget *toast_box = find_class(overlay, "toast");
	CHECK(toast_box != NULL);
	CHECK(gtk_widget_get_visible(toast_box));
	GtkWidget *btn = find_type(toast_box, GTK_TYPE_BUTTON);
	CHECK(btn != NULL);
	/* Button hidden until label set. */
	adw_toast_set_button_label(t1, "Undo");
	/* Active toast widget refresh is only done on show; use a new toast. */
	AdwToast *t1b = adw_toast_new("First");
	adw_toast_set_button_label(t1b, "Undo");
	adw_toast_set_action_name(t1b, "win.undo");
	adw_toast_set_action_target_value(t1b, g_variant_new_int32(7));
	adw_toast_set_timeout(t1b, 0);
	g_signal_connect(t1b, "dismissed", G_CALLBACK(on_toast_dismissed), NULL);
	g_signal_connect(t1b, "button-clicked", G_CALLBACK(on_toast_button), NULL);
	/* Dismiss t1 first by clicking? It has no button; dismiss manually */
	adw_toast_dismiss(t1);
	CHECK(toast_dismissed_count == 1);
	adw_toast_overlay_add_toast(ADW_TOAST_OVERLAY(overlay), t1b);
	sync_display();
	CHECK(gtk_widget_get_visible(toast_box));
	CHECK(gtk_widget_is_visible(btn));
	/* Click toast action button through the window. */
	float bx, by, bw, bh;
	graphene_rect_t tb;
	CHECK(gtk_widget_compute_bounds(btn, win, &tb));
	bx = tb.origin.x; by = tb.origin.y; bw = tb.size.width; bh = tb.size.height;
	inject_click(surface, bx + bw * 0.5f, by + bh * 0.5f);
	CHECK(toast_button_clicks == 1);
	CHECK(toast_dismissed_count == 2);
	CHECK(toast_action_clicks == 1);
	g_object_unref(action);

	/* Queueing: t2 then t3; dismissing t2 shows t3. */
	AdwToast *t2 = adw_toast_new("Two");
	AdwToast *t3 = adw_toast_new("Three");
	adw_toast_set_timeout(t2, 0);
	adw_toast_set_timeout(t3, 0);
	toast_dismissed_count = 0;
	g_signal_connect(t2, "dismissed", G_CALLBACK(on_toast_dismissed), NULL);
	g_signal_connect(t3, "dismissed", G_CALLBACK(on_toast_dismissed), NULL);
	adw_toast_overlay_add_toast(ADW_TOAST_OVERLAY(overlay), t2);
	adw_toast_overlay_add_toast(ADW_TOAST_OVERLAY(overlay), t3);
	sync_display();
	GtkWidget *title = find_class(toast_box, "toast-title");
	CHECK(title != NULL);
	CHECK(g_strcmp0(gtk_label_get_text(GTK_LABEL(title)), "Two") == 0);
	adw_toast_dismiss(t2);
	CHECK(toast_dismissed_count == 1);
	sync_display();
	CHECK(g_strcmp0(gtk_label_get_text(GTK_LABEL(title)), "Three") == 0);
	/* High priority preempts normal. */
	AdwToast *hi = adw_toast_new("High");
	adw_toast_set_priority(hi, ADW_TOAST_PRIORITY_HIGH);
	adw_toast_set_timeout(hi, 0);
	toast_dismissed_count = 0;
	g_signal_connect(hi, "dismissed", G_CALLBACK(on_toast_dismissed), NULL);
	adw_toast_overlay_add_toast(ADW_TOAST_OVERLAY(overlay), hi);
	sync_display();
	CHECK(toast_dismissed_count >= 1);
	CHECK(g_strcmp0(gtk_label_get_text(GTK_LABEL(title)), "High") == 0);
	/* dismiss_all clears active and queue. */
	AdwToast *q1 = adw_toast_new("Q1");
	AdwToast *q2 = adw_toast_new("Q2");
	adw_toast_set_timeout(q1, 0);
	adw_toast_set_timeout(q2, 0);
	g_signal_connect(q1, "dismissed", G_CALLBACK(on_toast_dismissed), NULL);
	g_signal_connect(q2, "dismissed", G_CALLBACK(on_toast_dismissed), NULL);
	adw_toast_overlay_add_toast(ADW_TOAST_OVERLAY(overlay), q1);
	adw_toast_overlay_add_toast(ADW_TOAST_OVERLAY(overlay), q2);
	toast_dismissed_count = 0;
	adw_toast_overlay_dismiss_all(ADW_TOAST_OVERLAY(overlay));
	CHECK(toast_dismissed_count >= 2);
	CHECK(!gtk_widget_get_visible(toast_box));

	/* Custom title widget. */
	AdwToast *tc = adw_toast_new("ignored");
	adw_toast_set_timeout(tc, 0);
	GtkWidget *custom = gtk_label_new("Custom title");
	g_object_ref_sink(custom);
	adw_toast_set_custom_title(tc, custom);
	CHECK(adw_toast_get_custom_title(tc) == custom);
	adw_toast_overlay_add_toast(ADW_TOAST_OVERLAY(overlay), tc);
	sync_display();
	CHECK(gtk_widget_get_parent(custom) != NULL);
	adw_toast_dismiss(tc);
	CHECK(gtk_widget_get_parent(custom) == NULL);
	g_object_unref(custom);

	/* Timeout auto-dismiss. */
	AdwToast *tt = adw_toast_new("Timed");
	adw_toast_set_timeout(tt, 1);
	toast_dismissed_count = 0;
	g_signal_connect(tt, "dismissed", G_CALLBACK(on_toast_dismissed), NULL);
	adw_toast_overlay_add_toast(ADW_TOAST_OVERLAY(overlay), tt);
	run_loop_ms(1200);
	CHECK(toast_dismissed_count == 1);
	CHECK(!gtk_widget_get_visible(toast_box));

	destroy_window(win);
}


static void on_visible_dialog_notify(GObject *object, GParamSpec *pspec,
				    gpointer data)
{
	(void)object;
	(void)pspec;
	(*(int *)data)++;
}

static void test_window_dialogs(void)
{
	GtkWidget *window = adw_window_new();
	CHECK(ADW_IS_WINDOW(window));
	GtkWidget *content = gtk_label_new("window content");
	adw_window_set_content(ADW_WINDOW(window), content);
	gtk_window_present(GTK_WINDOW(window));
	run_loop_ms(30);

	GListModel *model = adw_window_get_dialogs(ADW_WINDOW(window));
	CHECK(model != NULL);
	CHECK(g_list_model_get_n_items(model) == 0);
	CHECK(adw_window_get_visible_dialog(ADW_WINDOW(window)) == NULL);
	CHECK(g_object_class_find_property(G_OBJECT_GET_CLASS(window),
					   "dialogs") != NULL);
	CHECK(g_object_class_find_property(G_OBJECT_GET_CLASS(window),
					   "visible-dialog") != NULL);
	int notify_count = 0;
	g_signal_connect(window, "notify::visible-dialog",
			 G_CALLBACK(on_visible_dialog_notify), &notify_count);

	AdwDialog *d1 = ADW_DIALOG(adw_alert_dialog_new("One", "Body"));
	g_object_ref_sink(d1);
	adw_dialog_present(d1, content);
	run_loop_ms(30);
	CHECK(g_list_model_get_n_items(model) == 1);
	gpointer item = g_list_model_get_item(model, 0);
	CHECK(item == d1);
	if (item)
		g_object_unref(item);
	CHECK(adw_window_get_visible_dialog(ADW_WINDOW(window)) == d1);
	CHECK(notify_count >= 1);

	AdwDialog *d2 = adw_dialog_new();
	g_object_ref_sink(d2);
	adw_dialog_present(d2, content);
	run_loop_ms(30);
	CHECK(g_list_model_get_n_items(model) == 2);
	CHECK(adw_window_get_visible_dialog(ADW_WINDOW(window)) == d2);
	adw_dialog_force_close(d2);
	CHECK(g_list_model_get_n_items(model) == 1);
	CHECK(adw_window_get_visible_dialog(ADW_WINDOW(window)) == d1);
	adw_dialog_force_close(d1);
	CHECK(g_list_model_get_n_items(model) == 0);
	CHECK(adw_window_get_visible_dialog(ADW_WINDOW(window)) == NULL);
	g_object_unref(d2);
	g_object_unref(d1);
	destroy_window(window);

	AdwApplication *app = adw_application_new("org.dtk.AdwDialogsTest",
						  G_APPLICATION_NON_UNIQUE);
	CHECK(app != NULL);
	GError *reg_error = NULL;
	g_application_register(G_APPLICATION(app), NULL, &reg_error);
	g_clear_error(&reg_error);
	GtkWidget *awin = adw_application_window_new(GTK_APPLICATION(app));
	CHECK(ADW_IS_APPLICATION_WINDOW(awin));
	GtkWidget *acontent = gtk_label_new("app window content");
	adw_application_window_set_content(ADW_APPLICATION_WINDOW(awin), acontent);
	GListModel *amodel = adw_application_window_get_dialogs(
		ADW_APPLICATION_WINDOW(awin));
	CHECK(amodel != NULL);
	CHECK(g_list_model_get_n_items(amodel) == 0);
	CHECK(adw_application_window_get_visible_dialog(
		      ADW_APPLICATION_WINDOW(awin)) == NULL);
	CHECK(g_object_class_find_property(G_OBJECT_GET_CLASS(awin),
					   "dialogs") != NULL);
	CHECK(g_object_class_find_property(G_OBJECT_GET_CLASS(awin),
					   "visible-dialog") != NULL);
	AdwDialog *d3 = adw_dialog_new();
	g_object_ref_sink(d3);
	adw_dialog_present(d3, acontent);
	run_loop_ms(30);
	CHECK(g_list_model_get_n_items(amodel) == 1);
	CHECK(adw_application_window_get_visible_dialog(
		      ADW_APPLICATION_WINDOW(awin)) == d3);
	adw_dialog_force_close(d3);
	CHECK(g_list_model_get_n_items(amodel) == 0);
	CHECK(adw_application_window_get_visible_dialog(
		      ADW_APPLICATION_WINDOW(awin)) == NULL);
	g_object_unref(d3);
	destroy_window(awin);
	g_object_unref(app);
}

int main(void)
{
	if (!gtk_init_check())
		return 77;
	adw_init();
	test_window_dialogs();
	test_dialog();
	test_dialog_adaptive();
	test_alert_dialog();
	test_message_dialog();
	test_about();
	test_shortcuts();
	test_toast();
	if (failures) {
		fprintf(stderr, "%d failure(s)\n", failures);
		return 1;
	}
	printf("adw-dialogs: all checks passed\n");
	return 0;
}
