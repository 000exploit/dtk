/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * Canonical GTK4 GtkApplication sample: compiles unchanged against upstream
 * GTK 4.24 as well as DTK's source-compatible subset. In DTK headless test
 * builds (DTK_HEADLESS_HOOKS) it injects a click on the button and checks
 * that the GtkApplication::activate callback created an application window.
 */
#include <gtk/gtk.h>

#include <stdio.h>

#ifdef DTK_HEADLESS_HOOKS
#include <gdk/gdkheadless.h>
#endif

static int clicked_count;
static int activate_count;
#ifdef DTK_HEADLESS_HOOKS
static GtkWidget *sample_window;
static GtkWidget *sample_label;
static GtkWidget *sample_button;
#endif

static void on_clicked(GtkButton *button, gpointer user_data)
{
	(void)button;
	clicked_count++;
	gtk_label_set_text(GTK_LABEL(user_data), "Clicked");
}

static gboolean quit_cb(gpointer data)
{
	g_application_quit(G_APPLICATION(data));
	return G_SOURCE_REMOVE;
}

#ifdef DTK_HEADLESS_HOOKS
static gboolean inject_click_cb(gpointer data)
{
	(void)data;
	GdkSurface *surface = gtk_native_get_surface(GTK_NATIVE(sample_window));
	GdkDisplay *display = gdk_surface_get_display(surface);
	gdk_display_sync(display);

	GtkWidget *button = sample_button;
	graphene_rect_t bounds;
	if (button && gtk_widget_compute_bounds(button, sample_window, &bounds)) {
		double cx = bounds.origin.x + bounds.size.width / 2.0;
		double cy = bounds.origin.y + bounds.size.height / 2.0;
		gdk_headless_inject_pointer_motion(surface, cx, cy);
		gdk_headless_inject_pointer_button(surface, GDK_BUTTON_PRIMARY, TRUE);
		gdk_display_sync(display);
		gdk_headless_inject_pointer_button(surface, GDK_BUTTON_PRIMARY, FALSE);
		gdk_display_sync(display);
	}
	return G_SOURCE_REMOVE;
}
#endif

static void on_activate(GtkApplication *app, gpointer user_data)
{
	(void)user_data;
	activate_count++;
	GtkWidget *window = gtk_application_window_new(app);
	gtk_window_set_title(GTK_WINDOW(window), "DTK");
	gtk_window_set_default_size(GTK_WINDOW(window), 320, 240);

	GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 12);
	GtkWidget *label = gtk_label_new("Hello");
	GtkWidget *button = gtk_button_new_with_label("Click");
	gtk_box_append(GTK_BOX(box), label);
	gtk_box_append(GTK_BOX(box), button);
	gtk_window_set_child(GTK_WINDOW(window), box);
	g_signal_connect(button, "clicked", G_CALLBACK(on_clicked), label);
#ifdef DTK_HEADLESS_HOOKS
	sample_window = window;
	sample_label = label;
	sample_button = button;
#endif
	gtk_window_present(GTK_WINDOW(window));
#ifdef DTK_HEADLESS_HOOKS
	g_timeout_add(30, inject_click_cb, app);
	g_timeout_add(250, quit_cb, app);
#else
	g_timeout_add(150, quit_cb, app);
#endif
}

int main(int argc, char **argv)
{
	GtkApplication *app = gtk_application_new("org.example.DtkTest",
						  G_APPLICATION_DEFAULT_FLAGS);
	g_signal_connect(app, "activate", G_CALLBACK(on_activate), NULL);
	int status = g_application_run(G_APPLICATION(app), argc, argv);
#ifdef DTK_HEADLESS_HOOKS
	if (activate_count != 1 || clicked_count != 1 ||
	    g_strcmp0(gtk_label_get_text(GTK_LABEL(sample_label)), "Clicked") != 0) {
		fprintf(stderr, "sample-gtk-application: activate=%d clicked=%d label=%s\n",
			activate_count, clicked_count,
			sample_label ? gtk_label_get_text(GTK_LABEL(sample_label)) : "(null)");
		status = 10;
	}
	if (sample_window)
		gtk_window_destroy(GTK_WINDOW(sample_window));
#else
	if (status == 0 && activate_count >= 1)
		printf("sample-gtk-application: ran activate=%d clicked=%d\n",
		       activate_count, clicked_count);
#endif
	g_object_unref(app);
	return status;
}
