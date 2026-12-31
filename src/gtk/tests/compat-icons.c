/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * Shared icon theme source-compatibility and runtime probe.
 * Compiled and run unchanged against DTK public libgtk-4 (headless) and
 * real upstream GTK 4.24 (host display, exit 77 when unavailable).
 * Uses only GTK 4.24 public icon-theme, icon-paintable and widget APIs.
 */
#include <gtk/gtk.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static int failures;

#define CHECK(cond) \
	do { \
		if (!(cond)) { \
			fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
			failures++; \
		} \
	} while (0)

/* Valid 2x2 RGBA PNG (from the shared widget compat probe). */
static const guint8 compat_png[] = {
	0x89, 0x50, 0x4e, 0x47, 0x0d, 0x0a, 0x1a, 0x0a, 0x00, 0x00, 0x00, 0x0d,
	0x49, 0x48, 0x44, 0x52, 0x00, 0x00, 0x00, 0x02, 0x00, 0x00, 0x00, 0x02,
	0x08, 0x06, 0x00, 0x00, 0x00, 0x72, 0xb6, 0x0d, 0x24, 0x00, 0x00, 0x00,
	0x07, 0x49, 0x44, 0x41, 0x54, 0x78, 0x9c, 0x63, 0xe0, 0x12, 0x91, 0xd3,
	0x9c, 0xba, 0x90, 0xde, 0x00, 0x00, 0x00, 0x07, 0x49, 0x44, 0x41, 0x54,
	0x38, 0x91, 0x62, 0xf4, 0x9f, 0xf9, 0xcf, 0xd6, 0xfc, 0x2a, 0x32, 0x00,
	0x00, 0x00, 0x07, 0x49, 0x44, 0x41, 0x54, 0x8f, 0x2f, 0x6f, 0x66, 0x9f,
	0x79, 0xc6, 0xbe, 0x68, 0xe4, 0x68, 0x00, 0x00, 0x00, 0x06, 0x49, 0x44,
	0x41, 0x54, 0x08, 0x00, 0x40, 0x96, 0x08, 0xe7, 0x48, 0x98, 0xfa, 0x01,
	0x00, 0x00, 0x00, 0x00, 0x49, 0x45, 0x4e, 0x44, 0xae, 0x42, 0x60, 0x82,
};

static const char *svg_black =
	"<svg xmlns='http://www.w3.org/2000/svg' width='16' height='16' viewBox='0 0 16 16'>"
	"<rect width='16' height='16' fill='#2e3436'/></svg>";
static const char *svg_red =
	"<svg xmlns='http://www.w3.org/2000/svg' width='16' height='16' viewBox='0 0 16 16'>"
	"<rect width='16' height='16' fill='#ff0000'/></svg>";

static void make_dirs(const char *path)
{
	GFile *file = g_file_new_for_path(path);
	GError *error = NULL;
	if (!g_file_make_directory_with_parents(file, NULL, &error))
		g_clear_error(&error);
	g_object_unref(file);
}

static void write_file(const char *path, const void *data, gssize len)
{
	GError *error = NULL;
	if (!g_file_set_contents(path, data, len, &error)) {
		fprintf(stderr, "write %s failed: %s\n", path, error ? error->message : "?");
		g_clear_error(&error);
		failures++;
	}
}

static void snapshot_ok(GdkPaintable *paintable, int size)
{
	GtkSnapshot *snap = gtk_snapshot_new();
	gdk_paintable_snapshot(paintable, snap, (double)size, (double)size);
	GskRenderNode *node = gtk_snapshot_free_to_node(snap);
	CHECK(node != NULL);
	if (node)
		gsk_render_node_unref(node);
}

static void check_icon_file_suffix(GtkIconPaintable *icon, const char *suffix)
{
	GFile *file = gtk_icon_paintable_get_file(icon);
	CHECK(file != NULL);
	if (!file)
		return;
	char *path = g_file_get_path(file);
	CHECK(path != NULL && g_str_has_suffix(path, suffix));
	g_free(path);
	g_object_unref(file);
}

int main(void)
{
	if (!gtk_init_check()) {
		printf("compat-icons: no display, skipping\n");
		return 77;
	}
	char root[256];
	snprintf(root, sizeof(root), "/tmp/dtk-compat-icons-%d", (int)getpid());
	char cmd[300];
	snprintf(cmd, sizeof(cmd), "rm -rf '%s'", root);
	if (system(cmd) != 0) { /* ignore */ }
	char theme_dir[300], dir[360], path[420];
	snprintf(theme_dir, sizeof(theme_dir), "%s/compat-theme", root);
	snprintf(dir, sizeof(dir), "%s/scalable/actions", theme_dir);
	make_dirs(dir);
	snprintf(path, sizeof(path), "%s/foo-symbolic.svg", dir);
	write_file(path, svg_black, -1);
	snprintf(dir, sizeof(dir), "%s/scalable/apps", theme_dir);
	make_dirs(dir);
	snprintf(path, sizeof(path), "%s/foo.svg", dir);
	write_file(path, svg_red, -1);
	snprintf(dir, sizeof(dir), "%s/16x16/actions", theme_dir);
	make_dirs(dir);
	snprintf(path, sizeof(path), "%s/compat-png.png", dir);
	write_file(path, compat_png, sizeof(compat_png));
	snprintf(dir, sizeof(dir), "%s/24x24/actions", theme_dir);
	make_dirs(dir);
	snprintf(path, sizeof(path), "%s/compat-png.png", dir);
	write_file(path, compat_png, sizeof(compat_png));
	char *index_path = g_strdup_printf("%s/index.theme", theme_dir);
	write_file(index_path,
		   "[Icon Theme]\nName=Compat Icons\n"
		   "Directories=scalable/actions,scalable/apps,16x16/actions,24x24/actions\n"
		   "[scalable/actions]\nSize=128\nMinSize=8\nMaxSize=512\nType=Scalable\n"
		   "[scalable/apps]\nSize=128\nMinSize=8\nMaxSize=512\nType=Scalable\n"
		   "[16x16/actions]\nSize=16\nType=Threshold\n"
		   "[24x24/actions]\nSize=24\nType=Threshold\n", -1);
	g_free(index_path);

	CHECK(gtk_icon_theme_get_type() != 0);
	CHECK(gtk_icon_paintable_get_type() != 0);
	CHECK(gtk_icon_theme_error_quark() != 0);
	CHECK(GTK_ICON_THEME_ERROR != 0);

	GtkIconTheme *theme = gtk_icon_theme_new();
	CHECK(theme != NULL);
	CHECK(gtk_icon_theme_get_display(theme) == NULL);
	const char *paths[] = { root, NULL };
	gtk_icon_theme_set_search_path(theme, paths);
	gtk_icon_theme_set_theme_name(theme, "compat-theme");
	char *name = gtk_icon_theme_get_theme_name(theme);
	CHECK(g_strcmp0(name, "compat-theme") == 0);
	g_free(name);
	char **got_paths = gtk_icon_theme_get_search_path(theme);
	CHECK(got_paths && g_strv_length(got_paths) == 1 &&
	      g_strcmp0(got_paths[0], root) == 0);
	g_strfreev(got_paths);
	char **rpaths = gtk_icon_theme_get_resource_path(theme);
	CHECK(rpaths != NULL);
	g_strfreev(rpaths);

	CHECK(gtk_icon_theme_has_icon(theme, "foo-symbolic"));
	CHECK(gtk_icon_theme_has_icon(theme, "foo"));
	CHECK(gtk_icon_theme_has_icon(theme, "compat-png"));
	CHECK(!gtk_icon_theme_has_icon(theme, "compat-definitely-missing"));

	char **names = gtk_icon_theme_get_icon_names(theme);
	int found_foo = 0, found_sym = 0;
	for (int i = 0; names && names[i]; i++) {
		if (strcmp(names[i], "foo") == 0)
			found_foo = 1;
		if (strcmp(names[i], "foo-symbolic") == 0)
			found_sym = 1;
	}
	CHECK(found_foo && found_sym);
	g_strfreev(names);
	int *sizes = gtk_icon_theme_get_icon_sizes(theme, "foo-symbolic");
	int has_scalable = 0;
	for (int i = 0; sizes && sizes[i]; i++)
		if (sizes[i] == -1)
			has_scalable = 1;
	CHECK(has_scalable);
	g_free(sizes);

	GtkIconPaintable *icon = gtk_icon_theme_lookup_icon(theme, "foo-symbolic", NULL, 24, 1,
							    GTK_TEXT_DIR_NONE,
							    GTK_ICON_LOOKUP_NONE);
	CHECK(icon != NULL);
	CHECK(GDK_IS_PAINTABLE(icon));
	CHECK(GTK_IS_SYMBOLIC_PAINTABLE(icon));
	char *prop_name = NULL;
	gboolean symbolic = FALSE;
	int size = 0, scale = 0;
	g_object_get(icon, "icon-name", &prop_name, "is-symbolic", &symbolic, "size", &size,
		     "scale", &scale, NULL);
	CHECK(g_strcmp0(prop_name, "foo-symbolic") == 0);
	CHECK(symbolic);
	CHECK(size == 24 && scale == 1);
	g_free(prop_name);
	CHECK(gdk_paintable_get_intrinsic_width(GDK_PAINTABLE(icon)) == 24);
	CHECK(gdk_paintable_get_intrinsic_height(GDK_PAINTABLE(icon)) == 24);
	check_icon_file_suffix(icon, "/scalable/actions/foo-symbolic.svg");
	snapshot_ok(GDK_PAINTABLE(icon), 24);
	GdkPaintable *cur = gdk_paintable_get_current_image(GDK_PAINTABLE(icon));
	CHECK(cur != NULL);
	if (cur)
		g_object_unref(cur);
	g_object_unref(icon);

	icon = gtk_icon_theme_lookup_icon(theme, "foo", NULL, 16, 1, GTK_TEXT_DIR_NONE,
					  GTK_ICON_LOOKUP_NONE);
	CHECK(icon != NULL);
	g_object_get(icon, "is-symbolic", &symbolic, NULL);
	CHECK(!symbolic);
	check_icon_file_suffix(icon, "/scalable/apps/foo.svg");
	snapshot_ok(GDK_PAINTABLE(icon), 16);
	g_object_unref(icon);

	/* Force flags */
	icon = gtk_icon_theme_lookup_icon(theme, "foo", NULL, 16, 1, GTK_TEXT_DIR_NONE,
					  GTK_ICON_LOOKUP_FORCE_SYMBOLIC);
	CHECK(icon != NULL);
	g_object_get(icon, "icon-name", &prop_name, "is-symbolic", &symbolic, NULL);
	CHECK(g_strcmp0(prop_name, "foo-symbolic") == 0 && symbolic);
	g_free(prop_name);
	g_object_unref(icon);
	icon = gtk_icon_theme_lookup_icon(theme, "foo-symbolic", NULL, 16, 1,
					  GTK_TEXT_DIR_NONE, GTK_ICON_LOOKUP_FORCE_REGULAR);
	CHECK(icon != NULL);
	g_object_get(icon, "icon-name", &prop_name, "is-symbolic", &symbolic, NULL);
	CHECK(g_strcmp0(prop_name, "foo") == 0 && !symbolic);
	g_free(prop_name);
	g_object_unref(icon);

	/* Fallback names and missing fallback */
	const char *fallbacks[] = { "foo-symbolic", NULL };
	icon = gtk_icon_theme_lookup_icon(theme, "not-there", fallbacks, 16, 1,
					  GTK_TEXT_DIR_NONE, GTK_ICON_LOOKUP_NONE);
	CHECK(icon != NULL);
	g_object_get(icon, "icon-name", &prop_name, NULL);
	CHECK(g_strcmp0(prop_name, "foo-symbolic") == 0);
	g_free(prop_name);
	g_object_unref(icon);
	icon = gtk_icon_theme_lookup_icon(theme, "not-there-either", NULL, 20, 1,
					  GTK_TEXT_DIR_NONE, GTK_ICON_LOOKUP_NONE);
	CHECK(icon != NULL);
	g_object_get(icon, "icon-name", &prop_name, "is-symbolic", &symbolic, NULL);
	CHECK(g_strcmp0(prop_name, "image-missing") == 0 && !symbolic);
	g_free(prop_name);
	CHECK(gdk_paintable_get_intrinsic_width(GDK_PAINTABLE(icon)) == 20);
	snapshot_ok(GDK_PAINTABLE(icon), 20);
	g_object_unref(icon);

	/* PNG lookup */
	icon = gtk_icon_theme_lookup_icon(theme, "compat-png", NULL, 16, 1, GTK_TEXT_DIR_NONE,
					  GTK_ICON_LOOKUP_NONE);
	CHECK(icon != NULL);
	check_icon_file_suffix(icon, "/16x16/actions/compat-png.png");
	snapshot_ok(GDK_PAINTABLE(icon), 16);
	g_object_unref(icon);

	/* Direct file construction and GIcon lookup */
	char foo_svg[420];
	snprintf(foo_svg, sizeof(foo_svg), "%s/scalable/apps/foo.svg", theme_dir);
	GFile *foo_file = g_file_new_for_path(foo_svg);
	icon = gtk_icon_paintable_new_for_file(foo_file, 32, 2);
	CHECK(icon != NULL);
	g_object_get(icon, "size", &size, "scale", &scale, NULL);
	CHECK(size == 32 && scale == 2);
	CHECK(gdk_paintable_get_intrinsic_width(GDK_PAINTABLE(icon)) == 32);
	snapshot_ok(GDK_PAINTABLE(icon), 32);
	GFile *got_file = gtk_icon_paintable_get_file(icon);
	CHECK(got_file != NULL && g_file_equal(got_file, foo_file));
	if (got_file)
		g_object_unref(got_file);
	g_object_unref(icon);

	GIcon *gicon = g_file_icon_new(foo_file);
	CHECK(gtk_icon_theme_has_gicon(theme, gicon));
	icon = gtk_icon_theme_lookup_by_gicon(theme, gicon, 20, 1, GTK_TEXT_DIR_NONE,
					      GTK_ICON_LOOKUP_NONE);
	CHECK(icon != NULL);
	CHECK(gdk_paintable_get_intrinsic_width(GDK_PAINTABLE(icon)) == 20);
	snapshot_ok(GDK_PAINTABLE(icon), 20);
	g_object_unref(icon);
	g_object_unref(gicon);
	g_object_unref(foo_file);
	g_object_unref(theme);

	/* Display singleton and widget integration using the default theme. */
	GdkDisplay *display = gdk_display_get_default();
	GtkIconTheme *display_theme = gtk_icon_theme_get_for_display(display);
	CHECK(display_theme != NULL);
	CHECK(gtk_icon_theme_get_display(display_theme) == display);

	GtkWidget *window = gtk_window_new();
	gtk_window_set_default_size(GTK_WINDOW(window), 160, 100);
	GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 4);
	GtkWidget *image = gtk_image_new_from_icon_name("image-missing");
	CHECK(gtk_image_get_storage_type(GTK_IMAGE(image)) == GTK_IMAGE_ICON_NAME);
	CHECK(g_strcmp0(gtk_image_get_icon_name(GTK_IMAGE(image)), "image-missing") == 0);
#ifdef DTK_WIDGETS_COMPAT_DTK
	CHECK(gtk_image_get_paintable(GTK_IMAGE(image)) != NULL);
#endif
	int minw = 0, natw = 0;
	gtk_widget_measure(image, GTK_ORIENTATION_HORIZONTAL, -1, &minw, &natw, NULL, NULL);
	CHECK(natw > 0);
	gtk_box_append(GTK_BOX(box), image);
	GtkWidget *image2 = gtk_image_new_from_icon_name("folder");
	gtk_box_append(GTK_BOX(box), image2);
	gtk_image_set_pixel_size(GTK_IMAGE(image2), 24);
	gtk_image_set_icon_size(GTK_IMAGE(image2), GTK_ICON_SIZE_LARGE);
	CHECK(gtk_image_get_pixel_size(GTK_IMAGE(image2)) == 24);
	CHECK(gtk_image_get_icon_size(GTK_IMAGE(image2)) == GTK_ICON_SIZE_LARGE);

	GtkWidget *button = gtk_button_new_from_icon_name("image-missing");
	CHECK(g_strcmp0(gtk_button_get_icon_name(GTK_BUTTON(button)), "image-missing") == 0);
	CHECK(gtk_button_get_child(GTK_BUTTON(button)) != NULL);
	CHECK(GTK_IS_IMAGE(gtk_button_get_child(GTK_BUTTON(button))));
	CHECK(gtk_widget_has_css_class(button, "image-button"));
	gtk_button_set_icon_name(GTK_BUTTON(button), "folder");
	CHECK(g_strcmp0(gtk_button_get_icon_name(GTK_BUTTON(button)), "folder") == 0);
	gtk_button_set_label(GTK_BUTTON(button), "Go");
	CHECK(gtk_button_get_icon_name(GTK_BUTTON(button)) == NULL);
	CHECK(g_strcmp0(gtk_button_get_label(GTK_BUTTON(button)), "Go") == 0);
	CHECK(GTK_IS_LABEL(gtk_button_get_child(GTK_BUTTON(button))));

	GtkWidget *menubutton = gtk_menu_button_new();
	gtk_menu_button_set_icon_name(GTK_MENU_BUTTON(menubutton), "folder");
	CHECK(g_strcmp0(gtk_menu_button_get_icon_name(GTK_MENU_BUTTON(menubutton)), "folder") == 0);
	gtk_box_append(GTK_BOX(box), button);
	gtk_box_append(GTK_BOX(box), menubutton);
	gtk_window_set_child(GTK_WINDOW(window), box);
	gtk_window_present(GTK_WINDOW(window));
	gdk_display_sync(display);
	gtk_window_destroy(GTK_WINDOW(window));

	snprintf(cmd, sizeof(cmd), "rm -rf '%s'", root);
	if (system(cmd) != 0) { /* ignore */ }
	if (failures) {
		fprintf(stderr, "compat-icons: %d failure(s)\n", failures);
		return 1;
	}
	printf("compat-icons: all checks passed\n");
	return 0;
}
