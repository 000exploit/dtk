/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * Shared CSS font source-compat/runtime probe.
 * Compiled unchanged against DTK libgtk-4 and upstream GTK 4.24: uses only
 * standard CSS font properties and GtkLabel measurement/rendering.
 */
#include <gtk/gtk.h>

#include <stdio.h>

static int failures;

#define CHECK(cond) \
	do { \
		if (!(cond)) { \
			fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
			failures++; \
		} \
	} while (0)

static void measure_label(GtkWidget *label, int *w, int *h)
{
	int minw = 0, natw = 0, minh = 0, nath = 0;
	gtk_widget_measure(label, GTK_ORIENTATION_HORIZONTAL, -1, &minw, &natw, NULL, NULL);
	gtk_widget_measure(label, GTK_ORIENTATION_VERTICAL, -1, &minh, &nath, NULL, NULL);
	if (w)
		*w = natw;
	if (h)
		*h = nath;
}

int main(void)
{
	if (!gtk_init_check())
		return 77;
	GtkWidget *window = gtk_window_new();
	gtk_window_set_default_size(GTK_WINDOW(window), 420, 320);
	GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 4);
	GtkWidget *normal = gtk_label_new("Hello");
	GtkWidget *big = gtk_label_new("Hello");
	gtk_widget_add_css_class(big, "font-big");
	GtkWidget *mono_i = gtk_label_new("iiii");
	gtk_widget_add_css_class(mono_i, "font-mono");
	GtkWidget *mono_w = gtk_label_new("WWWW");
	gtk_widget_add_css_class(mono_w, "font-mono");
	GtkWidget *parent = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
	gtk_widget_add_css_class(parent, "font-parent");
	GtkWidget *inherited = gtk_label_new("Hello");
	gtk_box_append(GTK_BOX(parent), inherited);
	gtk_box_append(GTK_BOX(box), normal);
	gtk_box_append(GTK_BOX(box), big);
	gtk_box_append(GTK_BOX(box), mono_i);
	gtk_box_append(GTK_BOX(box), mono_w);
	gtk_box_append(GTK_BOX(box), parent);
	gtk_window_set_child(GTK_WINDOW(window), box);

	GtkCssProvider *provider = gtk_css_provider_new();
	gtk_css_provider_load_from_string(
		provider,
		".font-big { font-size: 24px; font-weight: 700; }\n"
		".font-mono { font-family: monospace; }\n"
		".font-parent { font-size: 20px; font-style: italic; }\n");
	gtk_style_context_add_provider_for_display(gdk_display_get_default(),
						   GTK_STYLE_PROVIDER(provider),
						   GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
	gtk_window_present(GTK_WINDOW(window));
	gdk_display_sync(gdk_display_get_default());

	int nw = 0, nh = 0, bw = 0, bh = 0, iw = 0, wh = 0;
	int inh_w = 0, inh_h = 0;
	measure_label(normal, &nw, &nh);
	measure_label(big, &bw, &bh);
	measure_label(mono_i, &iw, NULL);
	measure_label(mono_w, &wh, NULL);
	measure_label(inherited, &inh_w, &inh_h);
	CHECK(nw > 0 && nh > 0);
	CHECK(bw > nw && bh > nh);
	CHECK(iw == wh && iw > 0);
	CHECK(inh_h > nh && inh_w > 0);

	gtk_window_destroy(GTK_WINDOW(window));
	gtk_style_context_remove_provider_for_display(gdk_display_get_default(),
						       GTK_STYLE_PROVIDER(provider));
	g_object_unref(provider);
	if (failures) {
		fprintf(stderr, "compat-font: %d failure(s)\n", failures);
		return 1;
	}
	printf("compat-font: all checks passed\n");
	return 0;
}
