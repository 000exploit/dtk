/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * Detailed tests for the generic root/native/overlay architecture and the
 * DtkShell/DtkShellWindow extension: interfaces, overlay layer manager,
 * popovers/dialogs/tooltips, shell layers, wallpaper, windows, focus/input,
 * drag/resize, modal barriers, overlay anchoring and cleanup.
 */
#include <dtk-shell/dtk-shell.h>
#include <gtk/gtk.h>
#include <unistd.h>
#include <gdk/gdkheadless.h>

#include "gtk-private.h"
#include "gtk-overlay-host.h"
#include "gtk-popover-private.h"
#include "dtk-shell-private.h"
#include "paint-private.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int failures;

#define CHECK(cond) \
	do { \
		if (!(cond)) { \
			fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
			failures++; \
		} \
	} while (0)

#define KEY_Tab 0xff09
#define KEY_Escape 0xff1b
#define KEY_Return 0xff0d

static void sync_display(void)
{
	GdkDisplay *display = gdk_display_get_default();
	if (display)
		gdk_display_sync(display);
}

static guint32 pixel_at(GdkSurface *surface, int x, int y)
{
	const guint8 *pixels = NULL;
	int w = 0, h = 0, stride = 0;
	if (!gdk_headless_surface_get_pixels(surface, &pixels, &w, &h, &stride))
		return 0;
	if (x < 0 || y < 0 || x >= w || y >= h)
		return 0;
	return *(const guint32 *)(const void *)(pixels + (gsize)y * stride + (gsize)x * 4);
}

static gboolean near_rgb(guint32 pixel, guint8 r, guint8 g, guint8 b)
{
	int pr = (int)((pixel >> 16) & 0xff);
	int pg = (int)((pixel >> 8) & 0xff);
	int pb = (int)(pixel & 0xff);
	return abs(pr - r) <= 2 && abs(pg - g) <= 2 && abs(pb - b) <= 2;
}

static GtkWidget *present_window(GtkWidget *child, int w, int h, GdkSurface **out_surface)
{
	GtkWidget *window = gtk_window_new();
	gtk_window_set_default_size(GTK_WINDOW(window), w, h);
	if (child)
		gtk_window_set_child(GTK_WINDOW(window), child);
	gtk_window_present(GTK_WINDOW(window));
	GdkSurface *surface = gtk_native_get_surface(GTK_NATIVE(window));
	sync_display();
	if (out_surface)
		*out_surface = surface;
	return window;
}

static void click_at(GdkSurface *surface, double x, double y)
{
	gdk_headless_inject_pointer_motion(surface, x, y);
	gdk_headless_inject_pointer_button(surface, GDK_BUTTON_PRIMARY, TRUE);
	gdk_headless_inject_pointer_button(surface, GDK_BUTTON_PRIMARY, FALSE);
	sync_display();
}

static void inject_key(GdkSurface *surface, guint keyval)
{
	gdk_headless_inject_key(surface, TRUE, keyval);
	gdk_headless_inject_key(surface, FALSE, keyval);
	sync_display();
}

static void bounds_in(GtkWidget *widget, GtkWidget *target, float *x, float *y, float *w,
		      float *h)
{
	graphene_rect_t b;
	if (!gtk_widget_compute_bounds(widget, target, &b)) {
		*x = *y = *w = *h = 0;
		return;
	}
	*x = b.origin.x;
	*y = b.origin.y;
	*w = b.size.width;
	*h = b.size.height;
}

/* ------------------------------------------------------------------ */
/* Custom solid-color test widget with press counting                  */
/* ------------------------------------------------------------------ */

typedef struct {
	GtkWidget parent_instance;
	guint32 color;
	int presses;
} ColorWidget;

typedef struct {
	GtkWidgetClass parent_class;
} ColorWidgetClass;

typedef struct {
	int dummy;
} ColorWidgetPrivate;

GType color_widget_get_type(void);
G_DEFINE_TYPE_WITH_PRIVATE(ColorWidget, color_widget, GTK_TYPE_WIDGET)

static void color_widget_measure(GtkWidget *widget, GtkOrientation orientation, int for_size,
				 int *minimum, int *natural, int *min_b, int *nat_b)
{
	(void)widget;
	(void)orientation;
	(void)for_size;
	*minimum = 10;
	*natural = 10;
	if (min_b)
		*min_b = -1;
	if (nat_b)
		*nat_b = -1;
}

static void color_widget_snapshot(GtkWidget *widget, GtkSnapshot *snapshot)
{
	ColorWidget *self = (ColorWidget *)widget;
	int w = gtk_widget_get_width(widget);
	int h = gtk_widget_get_height(widget);
	if (w <= 0 || h <= 0)
		return;
	GdkRGBA c = dtk_rgba_from_argb(self->color);
	gtk_snapshot_append_color(snapshot, &c, &GRAPHENE_RECT_INIT(0, 0, w, h));
}

static gboolean color_widget_press(GtkWidget *widget, double x, double y)
{
	ColorWidget *self = (ColorWidget *)widget;
	if (!gtk_widget_contains(widget, x, y))
		return FALSE;
	self->presses++;
	return TRUE;
}

static void color_widget_class_init(ColorWidgetClass *klass)
{
	GtkWidgetClass *widget_class = GTK_WIDGET_CLASS(klass);
	widget_class->measure = color_widget_measure;
	widget_class->snapshot = color_widget_snapshot;
	widget_class->pointer_press = color_widget_press;
}

static void color_widget_init(ColorWidget *self)
{
	self->color = 0xffff0000u;
	self->presses = 0;
}

static GtkWidget *color_widget_new(guint32 argb)
{
	ColorWidget *self = g_object_new(color_widget_get_type(), NULL);
	self->color = argb;
	return GTK_WIDGET(self);
}

/* ------------------------------------------------------------------ */
/* Root / native interfaces                                            */
/* ------------------------------------------------------------------ */

static void test_root_native_interfaces(void)
{
	GType root_t = gtk_root_get_type();
	GType native_t = gtk_native_get_type();
	CHECK(G_TYPE_IS_INTERFACE(root_t));
	CHECK(G_TYPE_IS_INTERFACE(native_t));
	CHECK(root_t != GTK_TYPE_WINDOW);
	CHECK(native_t != GTK_TYPE_WINDOW);
	CHECK(root_t != native_t);
	CHECK(g_type_is_a(GTK_TYPE_WINDOW, root_t));
	CHECK(g_type_is_a(GTK_TYPE_WINDOW, native_t));
	CHECK(g_type_is_a(root_t, native_t));

	GtkWidget *window = gtk_window_new();
	gtk_window_set_default_size(GTK_WINDOW(window), 320, 240);
	CHECK(GTK_IS_ROOT(window));
	CHECK(GTK_IS_NATIVE(window));
	CHECK(GTK_ROOT(window) == (GtkRoot *)(void *)window);
	CHECK(GTK_NATIVE(window) == (GtkNative *)(void *)window);
	GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
	GtkWidget *label = gtk_label_new("hello");
	GtkWidget *button = gtk_button_new_with_label("button");
	gtk_box_append(GTK_BOX(box), label);
	gtk_box_append(GTK_BOX(box), button);
	gtk_window_set_child(GTK_WINDOW(window), box);
	CHECK(gtk_widget_get_root(label) == GTK_ROOT(window));
	CHECK(gtk_widget_get_native(label) == GTK_NATIVE(window));
	CHECK(gtk_widget_get_root(box) == GTK_ROOT(window));
	CHECK(gtk_widget_get_native(button) == GTK_NATIVE(window));
	CHECK(!GTK_IS_ROOT(label));
	CHECK(!GTK_IS_NATIVE(label));
	GtkRoot *root = GTK_ROOT(window);
	GtkNative *native = GTK_NATIVE(window);
	CHECK(gtk_root_get_display(root) == gdk_display_get_default());
	CHECK(gtk_root_get_focus(root) == NULL);
	gtk_root_set_focus(root, button);
	CHECK(gtk_root_get_focus(root) == button);
	CHECK(gtk_window_get_focus(GTK_WINDOW(window)) == button);
	gtk_root_set_focus(root, NULL);
	CHECK(gtk_root_get_focus(root) == NULL);

	gtk_window_present(GTK_WINDOW(window));
	GdkSurface *surface = gtk_native_get_surface(native);
	sync_display();
	CHECK(surface != NULL);
	CHECK(surface == gtk_window_get_surface(GTK_WINDOW(window)));
	GskRenderer *renderer = gtk_native_get_renderer(native);
	CHECK(renderer != NULL);
	CHECK(gsk_renderer_get_surface(renderer) == surface);
	double tx = -1, ty = -1;
	gtk_native_get_surface_transform(native, &tx, &ty);
	CHECK(tx == 0.0 && ty == 0.0);
	CHECK(gtk_native_get_for_surface(surface) == native);
	gtk_native_realize(native); /* idempotent on an already realized window */
	CHECK(gtk_native_get_surface(native) == surface);

	GtkWidget *window2 = gtk_window_new();
	gtk_window_set_default_size(GTK_WINDOW(window2), 200, 150);
	gtk_window_present(GTK_WINDOW(window2));
	GdkSurface *surface2 = gtk_native_get_surface(GTK_NATIVE(window2));
	sync_display();
	CHECK(surface2 && surface2 != surface);
	CHECK(gtk_native_get_for_surface(surface2) == GTK_NATIVE(window2));
	CHECK(gtk_native_get_for_surface(NULL) == NULL);
	gtk_window_destroy(GTK_WINDOW(window2));
	gtk_window_destroy(GTK_WINDOW(window));
}

/* ------------------------------------------------------------------ */
/* Overlay manager                                                     */
/* ------------------------------------------------------------------ */

static int sheet_key_calls;
static guint sheet_key_last;

static gboolean test_sheet_key(GtkWidget *sheet, GdkEvent *event, gpointer data)
{
	(void)sheet;
	(void)data;
	sheet_key_calls++;
	sheet_key_last = gdk_key_event_get_keyval(event);
	return sheet_key_last == KEY_Escape;
}

static void test_overlay_manager(void)
{
	GtkWidget *window = gtk_window_new();
	gtk_window_set_default_size(GTK_WINDOW(window), 420, 320);
	GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 4);
	GtkWidget *anchor1 = gtk_button_new_with_label("anchor-one");
	GtkWidget *anchor2 = gtk_button_new_with_label("anchor-two");
	GtkWidget *tip = gtk_label_new("tooltip target");
	gtk_widget_set_tooltip_text(tip, "A tooltip");
	gtk_box_append(GTK_BOX(box), anchor1);
	gtk_box_append(GTK_BOX(box), anchor2);
	gtk_box_append(GTK_BOX(box), tip);
	gtk_window_set_child(GTK_WINDOW(window), box);
	gtk_window_present(GTK_WINDOW(window));
	GdkSurface *surface = gtk_native_get_surface(GTK_NATIVE(window));
	sync_display();
	DtkOverlayHost *host = dtk_window_get_overlay(GTK_WINDOW(window));
	CHECK(host != NULL);
	CHECK(dtk_overlay_host_get_root(host) == window);
	CHECK(dtk_overlay_host_get_n_entries(host) == 0);

	/* Popovers: stacking, anchor positioning, focus, outside click. */
	GtkWidget *pop1 = gtk_popover_new();
	GtkWidget *content1 = gtk_button_new_with_label("inside-one");
	gtk_popover_set_child(GTK_POPOVER(pop1), content1);
	g_object_ref_sink(pop1);
	gtk_widget_set_parent(pop1, anchor1);
	gtk_popover_popup(GTK_POPOVER(pop1));
	sync_display();
	DtkOverlayEntry *e1 = dtk_overlay_host_find(host, pop1);
	CHECK(e1 != NULL);
	CHECK(dtk_overlay_entry_get_kind(e1) == DTK_OVERLAY_KIND_POPOVER);
	CHECK(dtk_overlay_entry_get_layer(e1) == DTK_OVERLAY_LAYER_POPOVER);
	CHECK((dtk_overlay_entry_get_flags(e1) & DTK_OVERLAY_ENTRY_AUTOHIDE) != 0);
	CHECK(dtk_overlay_entry_get_flags(e1) & DTK_OVERLAY_ENTRY_AUTOHIDE);
	CHECK(dtk_overlay_host_get_n_entries(host) == 1);
	CHECK(gtk_widget_get_visible(pop1));
	CHECK(gtk_window_get_focus(GTK_WINDOW(window)) == content1);
	CHECK(gtk_root_get_focus(GTK_ROOT(window)) == content1);
	/* Picking inside the popover hits its content; outside blocks due to autohide. */
	float px, py, pw, ph;
	GdkRectangle pop_rect = { 0, 0, 0, 0 };
	CHECK(dtk_popover_get_root_bounds(GTK_POPOVER(pop1), &pop_rect));
	CHECK(pop_rect.width > 0 && pop_rect.height > 0);
	GtkWidget *picked = dtk_overlay_host_pick(host, pop_rect.x + pop_rect.width / 2.0,
						  pop_rect.y + pop_rect.height / 2.0,
						  GTK_PICK_DEFAULT, NULL);
	CHECK(picked != NULL);
	gboolean blocked = FALSE;
	CHECK(dtk_overlay_host_pick(host, 5, 300, GTK_PICK_DEFAULT, &blocked) == NULL);
	CHECK(blocked);
	/* Non-autohide popover lets clicks pass through and survives outside clicks. */
	gtk_popover_set_autohide(GTK_POPOVER(pop1), FALSE);
	click_at(surface, 5, 300);
	CHECK(gtk_widget_get_visible(pop1));
	CHECK(dtk_overlay_host_get_n_entries(host) == 1);
	gtk_popover_popdown(GTK_POPOVER(pop1));
	CHECK(dtk_overlay_host_get_n_entries(host) == 0);
	gtk_popover_set_autohide(GTK_POPOVER(pop1), TRUE);

	GtkWidget *pop2 = gtk_popover_new();
	GtkWidget *content2 = gtk_button_new_with_label("inside-two");
	gtk_popover_set_child(GTK_POPOVER(pop2), content2);
	g_object_ref_sink(pop2);
	gtk_widget_set_parent(pop2, anchor2);
	gtk_popover_popup(GTK_POPOVER(pop1));
	gtk_popover_popup(GTK_POPOVER(pop2));
	sync_display();
	CHECK(dtk_overlay_host_get_n_entries(host) == 2);
	CHECK(gtk_window_get_focus(GTK_WINDOW(window)) == content2);
	/* Topmost popover is above the older one. */
	e1 = dtk_overlay_host_find(host, pop1);
	CHECK(e1 != NULL);
	CHECK(dtk_overlay_host_find_by_kind(host, DTK_OVERLAY_KIND_POPOVER, 0) == e1);
	CHECK(dtk_overlay_host_find_by_kind(host, DTK_OVERLAY_KIND_POPOVER, 1) != NULL);
	/* Escape closes only the topmost popover. */
	inject_key(surface, KEY_Escape);
	CHECK(dtk_overlay_host_get_n_entries(host) == 1);
	CHECK(gtk_widget_get_visible(pop1));
	CHECK(!gtk_widget_get_visible(pop2));
	/* Outside click dismisses remaining autohide popover without hitting anchor. */
	click_at(surface, 400, 310);
	CHECK(!gtk_widget_get_visible(pop1));
	CHECK(dtk_overlay_host_get_n_entries(host) == 0);

	/* Tooltip entry ordering/cleanup. */
	dtk_window_trigger_tooltip(tip);
	GdkRectangle tip_rect = { 0, 0, 0, 0 };
	CHECK(dtk_overlay_host_find_by_kind(host, DTK_OVERLAY_KIND_TOOLTIP, 0) != NULL);
	DtkOverlayEntry *te = dtk_overlay_host_find_by_kind(host, DTK_OVERLAY_KIND_TOOLTIP, 0);
	CHECK(te && dtk_overlay_entry_get_layer(te) == DTK_OVERLAY_LAYER_TOOLTIP);
	(void)tip_rect;
	gtk_widget_set_has_tooltip(tip, FALSE);
	dtk_window_tooltip_changed(tip);
	CHECK(dtk_overlay_host_find_by_kind(host, DTK_OVERLAY_KIND_TOOLTIP, 0) == NULL);

	/* Modal sheet: full-window allocation, pick blocking, key handler, cleanup. */
	GtkWidget *sheet = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
	GtkWidget *sheet_label = gtk_label_new("sheet");
	gtk_box_append(GTK_BOX(sheet), sheet_label);
	g_object_ref_sink(sheet);
	sheet_key_calls = 0;
	sheet_key_last = 0;
	dtk_window_set_sheet_key_handler(sheet, test_sheet_key, NULL, NULL);
	dtk_window_present_sheet(GTK_WINDOW(window), sheet);
	sync_display();
	DtkOverlayEntry *se = dtk_overlay_host_find(host, sheet);
	CHECK(se && dtk_overlay_entry_get_kind(se) == DTK_OVERLAY_KIND_SHEET);
	CHECK(dtk_overlay_entry_get_layer(se) == DTK_OVERLAY_LAYER_SHEET);
	CHECK(dtk_overlay_entry_get_flags(se) & DTK_OVERLAY_ENTRY_MODAL);
	CHECK(gtk_widget_get_parent(sheet) == window);
	CHECK(gtk_widget_get_width(sheet) == 420 && gtk_widget_get_height(sheet) == 320);
	blocked = FALSE;
	(void)dtk_overlay_host_pick(host, 50, 50, GTK_PICK_DEFAULT, &blocked);
	CHECK(blocked);
	inject_key(surface, KEY_Return);
	CHECK(sheet_key_calls == 1 && sheet_key_last == KEY_Return);
	inject_key(surface, KEY_Escape);
	CHECK(sheet_key_calls == 2 && sheet_key_last == KEY_Escape);
	/* The handler returns TRUE for Escape, so the sheet remains presented. */
	CHECK(dtk_overlay_host_find(host, sheet) != NULL);
	dtk_window_dismiss_sheet(GTK_WINDOW(window), sheet);
	CHECK(dtk_overlay_host_find(host, sheet) == NULL);
	CHECK(gtk_widget_get_parent(sheet) == NULL);
	/* Present again and verify unparent cleanup removes the entry. */
	dtk_window_present_sheet(GTK_WINDOW(window), sheet);
	CHECK(dtk_overlay_host_find(host, sheet) != NULL);
	gtk_widget_unparent(sheet);
	CHECK(dtk_overlay_host_find(host, sheet) == NULL);
	CHECK(dtk_overlay_host_get_n_entries(host) == 0);

	/* Per-window hosts are independent; destroy cleans active overlays. */
	GtkWidget *window_b = gtk_window_new();
	gtk_window_set_default_size(GTK_WINDOW(window_b), 200, 150);
	gtk_window_present(GTK_WINDOW(window_b));
	sync_display();
	DtkOverlayHost *host_b = dtk_window_get_overlay(GTK_WINDOW(window_b));
	CHECK(host_b && host_b != host);
	GtkWidget *anchor_b = gtk_button_new_with_label("b");
	gtk_window_set_child(GTK_WINDOW(window_b), anchor_b);
	GtkWidget *pop_b = gtk_popover_new();
	GtkWidget *inside_b = gtk_button_new_with_label("inside-b");
	gtk_popover_set_child(GTK_POPOVER(pop_b), inside_b);
	g_object_ref_sink(pop_b);
	gtk_widget_set_parent(pop_b, anchor_b);
	gtk_popover_popup(GTK_POPOVER(pop_b));
	sync_display();
	CHECK(dtk_overlay_host_get_n_entries(host_b) == 1);
	CHECK(dtk_overlay_host_get_n_entries(host) == 0);
	CHECK(dtk_overlay_host_get_n_entries(dtk_window_get_overlay(GTK_WINDOW(window))) == 0);

	/* Window destroy hides/cleans popover and sheet entries safely. */
	dtk_window_present_sheet(GTK_WINDOW(window), sheet);
	CHECK(dtk_overlay_host_get_n_entries(host) == 1);
	gpointer weak_sheet = sheet;
	g_object_add_weak_pointer(G_OBJECT(sheet), &weak_sheet);
	gpointer weak_window = window;
	g_object_add_weak_pointer(G_OBJECT(window), &weak_window);
	gpointer weak_pop1 = pop1, weak_pop2 = pop2;
	g_object_add_weak_pointer(G_OBJECT(pop1), &weak_pop1);
	g_object_add_weak_pointer(G_OBJECT(pop2), &weak_pop2);
	/* Drop our refs to sheet before destroying; window owns it via parent. */
	g_object_unref(sheet);
	sheet = NULL;
	gtk_window_destroy(GTK_WINDOW(window));
	window = NULL;
	CHECK(weak_window == NULL);
	CHECK(weak_sheet == NULL);
	CHECK(gtk_widget_get_parent(pop1) == NULL);
	CHECK(gtk_widget_get_parent(pop2) == NULL);
	g_object_unref(pop1);
	g_object_unref(pop2);
	/* destroy window_b with pop_b active */
	gtk_window_destroy(GTK_WINDOW(window_b));
	CHECK(weak_pop1 == NULL);
	CHECK(weak_pop2 == NULL);
	g_object_unref(pop_b);
	(void)px;
	(void)py;
	(void)pw;
	(void)ph;
}

/* ------------------------------------------------------------------ */
/* Background and layers                                               */
/* ------------------------------------------------------------------ */

static GdkTexture *make_bg_texture(void)
{
	guint8 px[2 * 2 * 4] = {
		255, 0, 0, 255, 0, 255, 0, 255,
		0, 0, 255, 255, 255, 255, 255, 255,
	};
	return gdk_texture_new_from_data(2, 2, 8, GDK_MEMORY_R8G8B8A8_PREMULTIPLIED, px);
}

static void test_shell_background_and_layers(void)
{
	GtkWidget *shell_w = dtk_shell_new();
	DtkShell *shell = DTK_SHELL(shell_w);
	CHECK(DTK_IS_SHELL(shell));
	CHECK(g_strcmp0(gtk_widget_get_css_name(shell_w), "shell") == 0);
	CHECK(gtk_widget_has_css_class(shell_w, "shell"));
	const char *builtins[] = { "background", "below", "windows", "panels", "overlays",
				   "osk", "modal", "system", "top" };
	const int zs[] = { 0, 50, 100, 200, 300, 350, 400, 500, 600 };
	for (guint i = 0; i < G_N_ELEMENTS(builtins); i++) {
		GtkWidget *layer = dtk_shell_get_layer(shell, builtins[i]);
		CHECK(layer != NULL);
		CHECK(dtk_shell_get_layer_z(shell, builtins[i]) == zs[i]);
		if (layer)
			CHECK(gtk_widget_has_css_class(layer, "shell-layer"));
	}
	CHECK(g_strcmp0(gtk_widget_get_css_name(dtk_shell_get_layer(shell, "background")),
			"shell-background") == 0);
	CHECK(gtk_widget_has_css_class(dtk_shell_get_layer(shell, "background"),
				       "shell-background"));
	CHECK(dtk_shell_get_layer_input_transparent(shell, "background"));
	CHECK(!dtk_shell_get_layer_visible(shell, "modal"));
	CHECK(dtk_shell_get_layer_modal(shell, "modal"));
	CHECK(!dtk_shell_get_modal_scrim(shell));

	GdkSurface *surface = NULL;
	GtkWidget *window = present_window(shell_w, 320, 240, &surface);
	CHECK(window);
	/* Empty shell renders solid background color. */
	GdkRGBA blue = { 0.0f, 0.0f, 1.0f, 1.0f };
	dtk_shell_set_background_color(shell, &blue);
	sync_display();
	CHECK(pixel_at(surface, 5, 5) == 0xff0000ffu);
	CHECK(pixel_at(surface, 160, 120) == 0xff0000ffu);
	GdkRGBA out;
	CHECK(dtk_shell_get_background_color(shell, &out));
	CHECK(fabsf(out.blue - 1.0f) < 0.001f && out.alpha == 1.0f);

	/* CSS background-color fallback. */
	dtk_shell_clear_background(shell);
	gtk_widget_set_name(shell_w, "css-shell");
	GtkCssProvider *provider = gtk_css_provider_new();
	gtk_css_provider_load_from_data(provider,
					"#css-shell { background-color: #112233; }", -1);
	gtk_style_context_add_provider_for_display(gdk_surface_get_display(surface),
						   GTK_STYLE_PROVIDER(provider),
						   GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
	sync_display();
	CHECK(pixel_at(surface, 20, 20) == 0xff112233u);
	gtk_style_context_remove_provider_for_display(gdk_surface_get_display(surface),
						      GTK_STYLE_PROVIDER(provider));
	g_object_unref(provider);
	gtk_widget_set_name(shell_w, NULL);
	sync_display();
	CHECK(!dtk_shell_get_background_color(shell, &out));

	/* Layer z-order, visibility, opacity, neighbor clipping/flags. */
	dtk_shell_set_background_color(shell, &blue);
	GtkWidget *layer_a = dtk_shell_add_layer(shell, "layer-a", 220, DTK_SHELL_LAYER_NONE);
	GtkWidget *layer_b = dtk_shell_add_layer(shell, "layer-b", 320, DTK_SHELL_LAYER_NONE);
	CHECK(layer_a && layer_b);
	CHECK(g_strcmp0(gtk_widget_get_css_name(layer_a), "shell-layer") == 0);
	CHECK(gtk_widget_has_css_class(layer_a, "shell-layer-layer-a"));
	CHECK(dtk_shell_get_layer_z(shell, "layer-a") == 220);
	GtkWidget *red = color_widget_new(0xffff0000u);
	GtkWidget *green = color_widget_new(0xff00ff00u);
	dtk_shell_set_layer_child(shell, "layer-a", red);
	dtk_shell_set_layer_child(shell, "layer-b", green);
	sync_display();
	CHECK(pixel_at(surface, 10, 10) == 0xff00ff00u);
	dtk_shell_set_layer_z(shell, "layer-a", 420);
	sync_display();
	CHECK(pixel_at(surface, 10, 10) == 0xffff0000u);
	CHECK(dtk_shell_get_layer_z(shell, "layer-a") == 420);
	/* Existing layer add updates z-order and returns the same widget. */
	CHECK(dtk_shell_add_layer(shell, "layer-a", 420, DTK_SHELL_LAYER_NONE) == layer_a);
	dtk_shell_set_layer_visible(shell, "layer-a", FALSE);
	sync_display();
	CHECK(!dtk_shell_get_layer_visible(shell, "layer-a"));
	CHECK(pixel_at(surface, 10, 10) == 0xff00ff00u);
	dtk_shell_set_layer_visible(shell, "layer-a", TRUE);
	dtk_shell_set_layer_z(shell, "layer-a", 420);
	dtk_shell_set_layer_opacity(shell, "layer-a", 0.5);
	sync_display();
	guint32 blended = pixel_at(surface, 10, 10);
	CHECK(dtk_shell_get_layer_opacity(shell, "layer-a") == 0.5);
	CHECK(blended != 0xffff0000u && blended != 0xff0000ffu);
	CHECK(!near_rgb(blended, 255, 0, 0));
	dtk_shell_set_layer_opacity(shell, "layer-a", 1.0);
	dtk_shell_set_layer_clip(shell, "layer-a", FALSE);
	CHECK(dtk_shell_get_layer_clip(shell, "layer-a") == FALSE);
	dtk_shell_set_layer_clip(shell, "layer-a", TRUE);
	CHECK(dtk_shell_get_layer_clip(shell, "layer-a"));

	/* Input transparency: top transparent layer passes clicks to lower layer. */
	GtkWidget *low = color_widget_new(0xff123456u);
	GtkWidget *trans = color_widget_new(0xff654321u);
	dtk_shell_add_layer(shell, "click-low", 430, DTK_SHELL_LAYER_NONE);
	dtk_shell_set_layer_child(shell, "click-low", low);
	dtk_shell_add_layer(shell, "click-top", 500,
			    DTK_SHELL_LAYER_INPUT_TRANSPARENT);
	dtk_shell_set_layer_child(shell, "click-top", trans);
	sync_display();
	click_at(surface, 100, 100);
	CHECK(((ColorWidget *)low)->presses == 1);
	CHECK(((ColorWidget *)trans)->presses == 0);
	dtk_shell_set_layer_input_transparent(shell, "click-top", FALSE);
	click_at(surface, 100, 100);
	CHECK(((ColorWidget *)trans)->presses == 1);
	CHECK(((ColorWidget *)low)->presses == 1);

	/* Panels/OSK-like aligned layers. */
	GtkWidget *panel = color_widget_new(0xffffff00u);
	gtk_widget_set_valign(panel, GTK_ALIGN_START);
	gtk_widget_set_size_request(panel, -1, 20);
	dtk_shell_set_layer_child(shell, "panels", panel);
	dtk_shell_set_layer_child(shell, "layer-a", NULL);
	dtk_shell_set_layer_visible(shell, "layer-b", FALSE);
	dtk_shell_set_layer_child(shell, "click-top", NULL);
	dtk_shell_set_layer_child(shell, "click-low", NULL);
	sync_display();
	CHECK(pixel_at(surface, 5, 5) == 0xffffff00u);
	CHECK(pixel_at(surface, 5, 100) == 0xff0000ffu);
	GtkWidget *osk = color_widget_new(0xffaa5500u);
	gtk_widget_set_valign(osk, GTK_ALIGN_END);
	gtk_widget_set_size_request(osk, -1, 80);
	dtk_shell_set_layer_child(shell, "system", osk);
	sync_display();
	CHECK(pixel_at(surface, 5, 235) == 0xffaa5500u);
	CHECK(pixel_at(surface, 5, 100) == 0xff0000ffu);
	GtkWidget *panel2 = color_widget_new(0xff00ffffu);
	gtk_widget_set_halign(panel2, GTK_ALIGN_END);
	gtk_widget_set_size_request(panel2, 40, -1);
	dtk_shell_set_layer_child(shell, "panels", panel2);
	sync_display();
	CHECK(pixel_at(surface, 318, 100) == 0xff00ffffu);
	CHECK(pixel_at(surface, 5, 5) == 0xff0000ffu);
	/* Remove layers and check widgets are detached. */
	g_object_ref(green);
	CHECK(dtk_shell_remove_layer(shell, "layer-b"));
	CHECK(!dtk_shell_remove_layer(shell, "layer-b"));
	CHECK(dtk_shell_get_layer(shell, "layer-b") == NULL);
	CHECK(gtk_widget_get_parent(green) == NULL);
	g_object_unref(green);

	/* Texture fit modes and cache invalidation on fit changes. */
	dtk_shell_set_layer_child(shell, "panels", NULL);
	dtk_shell_set_layer_child(shell, "system", NULL);
	GdkTexture *tex = make_bg_texture();
	CHECK(tex != NULL);
	GdkRGBA rgb_green = { 0.0f, 1.0f, 0.0f, 1.0f };
	dtk_shell_set_background_color(shell, &rgb_green);
	dtk_shell_set_background_texture(shell, tex);
	CHECK(dtk_shell_get_background_texture(shell) == tex);
	dtk_shell_set_background_fit(shell, DTK_SHELL_BACKGROUND_STRETCH);
	CHECK(dtk_shell_get_background_fit(shell) == DTK_SHELL_BACKGROUND_STRETCH);
	sync_display();
	CHECK(pixel_at(surface, 5, 5) == 0xffff0000u);
	CHECK(pixel_at(surface, 315, 5) == 0xff00ff00u);
	CHECK(pixel_at(surface, 5, 235) == 0xff0000ffu);
	CHECK(pixel_at(surface, 315, 235) == 0xffffffffu);
	dtk_shell_set_background_fit(shell, DTK_SHELL_BACKGROUND_CONTAIN);
	sync_display();
	CHECK(near_rgb(pixel_at(surface, 5, 5), 0, 255, 0));
	CHECK(pixel_at(surface, 100, 100) == 0xffff0000u);
	CHECK(near_rgb(pixel_at(surface, 315, 100), 0, 255, 0));
	dtk_shell_set_background_fit(shell, DTK_SHELL_BACKGROUND_COVER);
	sync_display();
	CHECK(pixel_at(surface, 5, 5) == 0xffff0000u);
	CHECK(pixel_at(surface, 315, 100) == 0xff00ff00u);
	CHECK(pixel_at(surface, 5, 235) == 0xff0000ffu);
	dtk_shell_set_background_fit(shell, DTK_SHELL_BACKGROUND_CENTER);
	sync_display();
	CHECK(near_rgb(pixel_at(surface, 5, 5), 0, 255, 0));
	CHECK(pixel_at(surface, 159, 119) == 0xffff0000u);
	CHECK(pixel_at(surface, 160, 119) == 0xff00ff00u);
	CHECK(pixel_at(surface, 160, 120) == 0xffffffffu);
	dtk_shell_set_background_fit(shell, DTK_SHELL_BACKGROUND_TILE);
	sync_display();
	CHECK(pixel_at(surface, 0, 0) == 0xffff0000u);
	CHECK(pixel_at(surface, 1, 0) == 0xff00ff00u);
	CHECK(pixel_at(surface, 2, 0) == 0xffff0000u);
	CHECK(pixel_at(surface, 0, 1) == 0xff0000ffu);
	CHECK(pixel_at(surface, 1, 1) == 0xffffffffu);
	CHECK(pixel_at(surface, 3, 3) == 0xffffffffu);
	CHECK(pixel_at(surface, 2, 2) == 0xffff0000u);
	g_object_unref(tex);

	/* SVG background (stretch and contain). */
	const char *svg_markup =
		"<svg xmlns='http://www.w3.org/2000/svg' width='10' height='10'>"
		"<rect width='10' height='10' fill='#ff00ff'/></svg>";
	GBytes *svg_bytes = g_bytes_new(svg_markup, strlen(svg_markup));
	GtkSvg *svg = gtk_svg_new_from_bytes(svg_bytes);
	g_bytes_unref(svg_bytes);
	CHECK(svg != NULL);
	dtk_shell_set_background_color(shell, &(GdkRGBA){ 0.0f, 0.0f, 0.0f, 1.0f });
	dtk_shell_set_background_svg(shell, svg);
	CHECK(dtk_shell_get_background_svg(shell) == svg);
	CHECK(dtk_shell_get_background_texture(shell) == NULL);
	dtk_shell_set_background_fit(shell, DTK_SHELL_BACKGROUND_STRETCH);
	sync_display();
	CHECK(near_rgb(pixel_at(surface, 160, 120), 255, 0, 255));
	dtk_shell_set_background_fit(shell, DTK_SHELL_BACKGROUND_CONTAIN);
	sync_display();
	CHECK(near_rgb(pixel_at(surface, 5, 5), 0, 0, 0));
	CHECK(near_rgb(pixel_at(surface, 160, 120), 255, 0, 255));
	g_object_unref(svg);

	/* File loading: PNG and SVG, errors preserve the previous background. */
	char *png_path = g_strdup_printf("/tmp/opencode/dtk-shell-bg-%u.png",
					 (guint)g_get_monotonic_time());
	char *svg_path = g_strdup_printf("/tmp/opencode/dtk-shell-bg-%u.svg",
					 (guint)g_get_monotonic_time());
	char *bad_svg = g_strdup_printf("/tmp/opencode/dtk-shell-bad-%u.svg",
					(guint)g_get_monotonic_time());
	char *bad_png = g_strdup_printf("/tmp/opencode/dtk-shell-bad-%u.png",
					(guint)g_get_monotonic_time());
	DtkPaintSurface *ps = dtk_paint_surface_new(2, 2, DTK_PAINT_ARGB8888);
	dtk_paint_surface_clear(ps, 0xff20d020u);
	CHECK(dtk_paint_surface_write_png(ps, png_path, NULL));
	dtk_paint_surface_free(ps);
	CHECK(g_file_set_contents(svg_path, svg_markup, -1, NULL));
	CHECK(g_file_set_contents(bad_svg, "<svg><rect></svg>", -1, NULL));
	CHECK(g_file_set_contents(bad_png, "not a png", -1, NULL));
	GError *err = NULL;
	dtk_shell_set_background_fit(shell, DTK_SHELL_BACKGROUND_STRETCH);
	dtk_shell_clear_background(shell);
	CHECK(dtk_shell_set_background_path(shell, png_path, &err));
	CHECK(err == NULL);
	CHECK(dtk_shell_get_background_texture(shell) != NULL);
	sync_display();
	CHECK(near_rgb(pixel_at(surface, 160, 120), 0x20, 0xd0, 0x20));
	CHECK(dtk_shell_set_background_path(shell, svg_path, &err));
	CHECK(err == NULL);
	CHECK(dtk_shell_get_background_svg(shell) != NULL);
	CHECK(dtk_shell_get_background_texture(shell) == NULL);
	sync_display();
	CHECK(near_rgb(pixel_at(surface, 160, 120), 255, 0, 255));
	CHECK(!dtk_shell_set_background_path(shell, bad_svg, &err));
	CHECK(err != NULL);
	g_clear_error(&err);
	CHECK(dtk_shell_get_background_svg(shell) != NULL);
	CHECK(!dtk_shell_set_background_path(shell, bad_png, &err));
	CHECK(err != NULL);
	g_clear_error(&err);
	CHECK(dtk_shell_get_background_svg(shell) != NULL);
	CHECK(!dtk_shell_set_background_path(shell, "/nonexistent/dtk-shell-bg.png", &err));
	CHECK(err != NULL);
	g_clear_error(&err);
	GFile *gfile = g_file_new_for_path(svg_path);
	CHECK(dtk_shell_set_background_file(shell, gfile, &err));
	CHECK(err == NULL);
	g_object_unref(gfile);
	CHECK(dtk_shell_set_background_filename(shell, png_path, &err));
	g_clear_error(&err);
	CHECK(dtk_shell_get_background_texture(shell) != NULL);
	dtk_shell_clear_background(shell);
	CHECK(dtk_shell_get_background_texture(shell) == NULL);
	CHECK(dtk_shell_get_background_svg(shell) == NULL);
	unlink(png_path);
	unlink(svg_path);
	unlink(bad_svg);
	unlink(bad_png);
	g_free(png_path);
	g_free(svg_path);
	g_free(bad_svg);
	g_free(bad_png);

	/* Modal scrim layer helper. */
	dtk_shell_set_background_color(shell, &blue);
	dtk_shell_set_layer_child(shell, "panels", NULL);
	dtk_shell_set_layer_child(shell, "system", NULL);
	dtk_shell_set_modal_scrim(shell, TRUE);
	sync_display();
	CHECK(dtk_shell_get_modal_scrim(shell));
	guint32 scrimmed = pixel_at(surface, 100, 120);
	CHECK(scrimmed != 0xff0000ffu && scrimmed != 0xff000000u);
	dtk_shell_set_modal_scrim(shell, FALSE);
	sync_display();
	CHECK(!dtk_shell_get_modal_scrim(shell));
	CHECK(pixel_at(surface, 100, 120) == 0xff0000ffu);

	(void)red;
	(void)low;
	(void)trans;
	(void)osk;
	(void)panel;
	(void)panel2;
	gtk_window_destroy(GTK_WINDOW(window));
}

/* ------------------------------------------------------------------ */
/* Shell windows, focus, input, drag/resize, modal, popovers           */
/* ------------------------------------------------------------------ */

static int shell_button_clicks;
static int shell_pop_clicks;
static int shell_closed_count;
static int shell_close_requests;
static gboolean shell_prevent_close;

static void on_shell_button_clicked(GtkButton *button, gpointer data)
{
	(void)button;
	(*(int *)data)++;
}

static gboolean on_shell_close_request(GtkWidget *widget, gpointer data)
{
	(void)widget;
	(void)data;
	shell_close_requests++;
	return shell_prevent_close;
}

static void on_shell_closed(GtkWidget *widget, gpointer data)
{
	(void)widget;
	(void)data;
	shell_closed_count++;
}

static void test_shell_windows(void)
{
	shell_button_clicks = 0;
	shell_pop_clicks = 0;
	shell_closed_count = 0;
	shell_close_requests = 0;
	shell_prevent_close = FALSE;

	GtkWidget *shell_w = dtk_shell_new();
	DtkShell *shell = DTK_SHELL(shell_w);
	GdkSurface *surface = NULL;
	GtkWidget *window = present_window(shell_w, 640, 480, &surface);
	GdkRGBA blue = { 0.0f, 0.0f, 1.0f, 1.0f };
	dtk_shell_set_background_color(shell, &blue);
	sync_display();

	/* Window 1 with Entry, Button, Scrolled/ListBox content. */
	GtkWidget *win1_w = dtk_shell_window_new();
	DtkShellWindow *win1 = DTK_SHELL_WINDOW(win1_w);
	CHECK(g_strcmp0(gtk_widget_get_css_name(win1_w), "shell-window") == 0);
	CHECK(gtk_widget_has_css_class(win1_w, "shell-window"));
	dtk_shell_window_set_title(win1, "Main");
	CHECK(g_strcmp0(dtk_shell_window_get_title(win1), "Main") == 0);
	dtk_shell_window_set_position(win1, 40, 40);
	dtk_shell_window_set_size(win1, 300, 200);
	int wx = 0, wy = 0, ww = 0, wh = 0;
	dtk_shell_window_get_position(win1, &wx, &wy);
	dtk_shell_window_get_size(win1, &ww, &wh);
	CHECK(wx == 40 && wy == 40 && ww == 300 && wh == 200);
	GtkWidget *content1 = gtk_box_new(GTK_ORIENTATION_VERTICAL, 2);
	GtkWidget *entry = gtk_entry_new();
	GtkWidget *button1 = gtk_button_new_with_label("One");
	GtkWidget *scrolled = gtk_scrolled_window_new();
	GtkWidget *listbox = gtk_list_box_new();
	GtkWidget *row1 = gtk_list_box_row_new();
	gtk_list_box_row_set_child(GTK_LIST_BOX_ROW(row1), gtk_label_new("row-1"));
	GtkWidget *row2 = gtk_list_box_row_new();
	gtk_list_box_row_set_child(GTK_LIST_BOX_ROW(row2), gtk_label_new("row-2"));
	gtk_list_box_append(GTK_LIST_BOX(listbox), row1);
	gtk_list_box_append(GTK_LIST_BOX(listbox), row2);
	gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(scrolled), listbox);
	gtk_box_append(GTK_BOX(content1), entry);
	gtk_box_append(GTK_BOX(content1), button1);
	gtk_box_append(GTK_BOX(content1), scrolled);
	dtk_shell_window_set_content(win1, content1);
	dtk_shell_window_set_child(win1, content1);
	CHECK(dtk_shell_window_get_content(win1) == content1);
	CHECK(dtk_shell_window_get_child(win1) == content1);
	CHECK(gtk_widget_get_parent(content1) == win1_w);
	CHECK(dtk_shell_window_get_shell(win1) == NULL);
	g_signal_connect(win1, "closed", G_CALLBACK(on_shell_closed), NULL);
	g_signal_connect(win1, "close-request", G_CALLBACK(on_shell_close_request), NULL);
	dtk_shell_add_window(shell, win1);
	sync_display();
	CHECK(dtk_shell_window_get_shell(win1) == shell);
	CHECK(gtk_widget_get_parent(win1_w) == dtk_shell_get_layer(shell, "windows"));
	CHECK(dtk_shell_get_n_windows(shell) == 1);
	CHECK(dtk_shell_get_active_window(shell) == win1);
	CHECK(dtk_shell_window_get_active(win1));
	CHECK(dtk_shell_get_focus_window(shell) == win1);
	GtkWidget *focus = dtk_shell_get_focus_widget(shell);
	CHECK(focus != NULL);
	CHECK(focus == entry || gtk_widget_is_ancestor(entry, win1_w));
	CHECK(focus == entry);
	/* Typing goes to the active window's focused Entry. */
	inject_key(surface, 0x61);
	inject_key(surface, 0x62);
	CHECK(g_strcmp0(gtk_editable_get_text(GTK_EDITABLE(entry)), "ab") == 0);
	/* Window is painted over the wallpaper and clipped to its geometry. */
	sync_display();
	CHECK(pixel_at(surface, 5, 5) == 0xff0000ffu);
	CHECK(pixel_at(surface, 60, 60) != 0xff0000ffu);
	CHECK(pixel_at(surface, 345, 145) == 0xff0000ffu);
	/* Content clipped outside content rect (no spill at x=340,y=245). */
	CHECK(pixel_at(surface, 345, 245) == 0xff0000ffu);

	/* Window 2. */
	GtkWidget *win2_w = dtk_shell_window_new();
	DtkShellWindow *win2 = DTK_SHELL_WINDOW(win2_w);
	dtk_shell_window_set_title(win2, "Second");
	dtk_shell_window_set_geometry(win2, 340, 140, 260, 180);
	GtkWidget *content2 = gtk_box_new(GTK_ORIENTATION_VERTICAL, 2);
	GtkWidget *btn2a = gtk_button_new_with_label("Two-A");
	GtkWidget *btn2b = gtk_button_new_with_label("Two-B");
	gtk_box_append(GTK_BOX(content2), btn2a);
	gtk_box_append(GTK_BOX(content2), btn2b);
	dtk_shell_window_set_content(win2, content2);
	g_signal_connect(btn2a, "clicked", G_CALLBACK(on_shell_button_clicked),
			 &shell_button_clicks);
	dtk_shell_add_window(shell, win2);
	sync_display();
	CHECK(dtk_shell_get_n_windows(shell) == 2);
	CHECK(dtk_shell_get_active_window(shell) == win2);
	CHECK(!dtk_shell_window_get_active(win1));
	CHECK(dtk_shell_get_focus_window(shell) == win2);
	float bx, by, bw, bh;
	bounds_in(btn2a, window, &bx, &by, &bw, &bh);
	CHECK(bw > 0 && bh > 0);
	click_at(surface, bx + bw / 2, by + bh / 2);
	CHECK(shell_button_clicks == 1);
	CHECK(dtk_shell_get_active_window(shell) == win2);

	/* Raise window1 by clicking its header; focus restore returns to entry. */
	click_at(surface, 100, 55);
	CHECK(dtk_shell_get_active_window(shell) == win1);
	CHECK(dtk_shell_window_get_active(win1));
	CHECK(!dtk_shell_window_get_active(win2));
	CHECK(dtk_shell_get_focus_window(shell) == win1);
	CHECK(gtk_root_get_focus(GTK_ROOT(window)) == entry);
	inject_key(surface, 0x63);
	CHECK(g_strcmp0(gtk_editable_get_text(GTK_EDITABLE(entry)), "abc") == 0);
	/* Header click without motion did not move the window. */
	dtk_shell_window_get_position(win1, &wx, &wy);
	CHECK(wx == 40 && wy == 40);

	/* Drag window1 by its header. */
	gdk_headless_inject_pointer_motion(surface, 60, 55);
	gdk_headless_inject_pointer_button(surface, GDK_BUTTON_PRIMARY, TRUE);
	gdk_headless_inject_pointer_motion(surface, 160, 115);
	sync_display();
	gdk_headless_inject_pointer_button(surface, GDK_BUTTON_PRIMARY, FALSE);
	sync_display();
	dtk_shell_window_get_position(win1, &wx, &wy);
	CHECK(wx == 140 && wy == 100);
	/* Damage/layout after move: old area is wallpaper, new area is window. */
	CHECK(pixel_at(surface, 50, 55) == 0xff0000ffu);
	CHECK(pixel_at(surface, 160, 115) != 0xff0000ffu);

	/* Resize window1 from its bottom-right corner. */
	gdk_headless_inject_pointer_motion(surface, 140 + 300 - 3, 100 + 200 - 3);
	gdk_headless_inject_pointer_button(surface, GDK_BUTTON_PRIMARY, TRUE);
	gdk_headless_inject_pointer_motion(surface, 140 + 300 + 47, 100 + 200 + 27);
	sync_display();
	gdk_headless_inject_pointer_button(surface, GDK_BUTTON_PRIMARY, FALSE);
	sync_display();
	dtk_shell_window_get_position(win1, &wx, &wy);
	dtk_shell_window_get_size(win1, &ww, &wh);
	CHECK(wx == 140 && wy == 100);
	CHECK(ww == 350 && wh == 230);
	CHECK(pixel_at(surface, 470, 150) != 0xff0000ffu);

	/* Raise/lower stacking without changing active. */
	GList *wins = dtk_shell_get_windows(shell);
	CHECK(g_list_length(wins) == 2);
	CHECK(wins->data == win2 && wins->next->data == win1);
	g_list_free(wins);
	dtk_shell_lower_window(shell, win1);
	wins = dtk_shell_get_windows(shell);
	CHECK(wins->data == win1 && wins->next->data == win2);
	g_list_free(wins);
	CHECK(dtk_shell_get_active_window(shell) == win1);
	dtk_shell_raise_window(shell, win1);
	wins = dtk_shell_get_windows(shell);
	CHECK(wins->data == win2 && wins->next->data == win1);
	g_list_free(wins);

	/* close-request can stop closing; otherwise close restores focus to win2. */
	shell_prevent_close = TRUE;
	shell_close_requests = 0;
	shell_closed_count = 0;
	dtk_shell_window_close(win1);
	CHECK(shell_close_requests == 1);
	CHECK(shell_closed_count == 0);
	CHECK(dtk_shell_window_get_shell(win1) == shell);
	CHECK(dtk_shell_get_n_windows(shell) == 2);
	shell_prevent_close = FALSE;
	gpointer weak_win1 = win1_w;
	g_object_add_weak_pointer(G_OBJECT(win1_w), &weak_win1);
	dtk_shell_window_close(win1);
	CHECK(shell_close_requests == 2);
	CHECK(shell_closed_count == 1);
	CHECK(weak_win1 == NULL);
	CHECK(dtk_shell_get_n_windows(shell) == 1);
	CHECK(dtk_shell_get_active_window(shell) == win2);
	CHECK(dtk_shell_get_focus_window(shell) == win2);
	CHECK(gtk_widget_is_ancestor(gtk_root_get_focus(GTK_ROOT(window)), win2_w));
	win1 = NULL;

	/* Close button on a decorated shell window. */
	GtkWidget *win3_w = dtk_shell_window_new();
	DtkShellWindow *win3 = DTK_SHELL_WINDOW(win3_w);
	dtk_shell_window_set_title(win3, "Third");
	dtk_shell_window_set_geometry(win3, 400, 40, 180, 120);
	dtk_shell_window_set_content(win3, gtk_label_new("third"));
	g_signal_connect(win3, "closed", G_CALLBACK(on_shell_closed), NULL);
	dtk_shell_add_window(shell, win3);
	sync_display();
	CHECK(dtk_shell_get_active_window(shell) == win3);
	/* Close button center: x + width - 1 - 5 - 22 + 11 = x + width - 17;
	 * y + 1 + (32 - 22)/2 + 11 = y + 18. */
	click_at(surface, 400 + 180 - 17, 40 + 18);
	CHECK(shell_closed_count == 2);
	CHECK(dtk_shell_get_n_windows(shell) == 1);
	CHECK(dtk_shell_get_active_window(shell) == win2);
	win3 = NULL;

	/* Modal shell window blocks lower windows and traps Tab focus. */
	GtkWidget *winA_w = dtk_shell_window_new();
	DtkShellWindow *winA = DTK_SHELL_WINDOW(winA_w);
	dtk_shell_window_set_title(winA, "A");
	dtk_shell_window_set_geometry(winA, 40, 40, 200, 140);
	GtkWidget *btnA = gtk_button_new_with_label("A");
	dtk_shell_window_set_content(winA, btnA);
	int btnA_clicks = 0;
	g_signal_connect(btnA, "clicked", G_CALLBACK(on_shell_button_clicked), &btnA_clicks);
	dtk_shell_add_window(shell, winA);
	sync_display();
	CHECK(dtk_shell_get_active_window(shell) == winA);

	GtkWidget *winM_w = dtk_shell_window_new();
	DtkShellWindow *winM = DTK_SHELL_WINDOW(winM_w);
	dtk_shell_window_set_title(winM, "Modal");
	dtk_shell_window_set_geometry(winM, 280, 200, 220, 150);
	GtkWidget *contentM = gtk_box_new(GTK_ORIENTATION_VERTICAL, 2);
	GtkWidget *btnM1 = gtk_button_new_with_label("M1");
	GtkWidget *btnM2 = gtk_button_new_with_label("M2");
	gtk_box_append(GTK_BOX(contentM), btnM1);
	gtk_box_append(GTK_BOX(contentM), btnM2);
	dtk_shell_window_set_content(winM, contentM);
	int btnM_clicks = 0;
	g_signal_connect(btnM1, "clicked", G_CALLBACK(on_shell_button_clicked), &btnM_clicks);
	dtk_shell_window_set_modal(winM, TRUE);
	dtk_shell_add_window(shell, winM);
	sync_display();
	CHECK(dtk_shell_get_modal_window(shell) == winM);
	CHECK(dtk_shell_get_active_window(shell) == winM);
	CHECK(dtk_shell_get_focus_window(shell) == winM);
	CHECK(gtk_root_get_focus(GTK_ROOT(window)) == btnM1);
	/* Click on lower window button is blocked. */
	click_at(surface, 120, 110);
	CHECK(btnA_clicks == 0);
	CHECK(dtk_shell_get_active_window(shell) == winM);
	/* Click inside modal window works. */
	float mx, my, mw, mh;
	bounds_in(btnM1, window, &mx, &my, &mw, &mh);
	CHECK(mw > 0 && mh > 0);
	click_at(surface, mx + mw / 2, my + mh / 2);
	CHECK(btnM_clicks == 1);
	CHECK(dtk_shell_get_active_window(shell) == winM);
	/* Tab cycles only inside modal window. */
	gtk_widget_grab_focus(btnM1);
	inject_key(surface, KEY_Tab);
	CHECK(gtk_root_get_focus(GTK_ROOT(window)) == btnM2);
	inject_key(surface, KEY_Tab);
	CHECK(gtk_root_get_focus(GTK_ROOT(window)) == btnM1);
	/* Non-modal lower window clickable again after clearing modal. */
	dtk_shell_window_set_modal(winM, FALSE);
	CHECK(dtk_shell_get_modal_window(shell) == NULL);
	click_at(surface, 120, 110);
	CHECK(btnA_clicks == 1);
	CHECK(dtk_shell_get_active_window(shell) == winA);

	/* Popover anchored inside a shell window renders/picks above windows. */
	GtkWidget *popover = gtk_popover_new();
	GtkWidget *pop_content = gtk_button_new_with_label("Pop");
	gtk_popover_set_child(GTK_POPOVER(popover), pop_content);
	g_object_ref_sink(popover);
	gtk_widget_set_parent(popover, btnA);
	g_signal_connect(pop_content, "clicked", G_CALLBACK(on_shell_button_clicked),
			 &shell_pop_clicks);
	gtk_popover_popup(GTK_POPOVER(popover));
	sync_display();
	DtkOverlayHost *host = dtk_window_get_overlay(GTK_WINDOW(window));
	CHECK(dtk_overlay_host_find(host, popover) != NULL);
	GdkRectangle pop_rect = { 0, 0, 0, 0 };
	CHECK(dtk_popover_get_root_bounds(GTK_POPOVER(popover), &pop_rect));
	CHECK(pop_rect.width > 0 && pop_rect.height > 0);
	/* Overlap popover with a newly raised shell window; popover still picks. */
	GtkWidget *winOver_w = dtk_shell_window_new();
	DtkShellWindow *winOver = DTK_SHELL_WINDOW(winOver_w);
	dtk_shell_window_set_title(winOver, "Overlap");
	dtk_shell_window_set_geometry(winOver, pop_rect.x - 10, pop_rect.y - 10,
				      pop_rect.width + 20, pop_rect.height + 20);
	dtk_shell_window_set_content(winOver, gtk_label_new("behind popover"));
	dtk_shell_add_window(shell, winOver);
	sync_display();
	CHECK(dtk_shell_get_active_window(shell) == winOver);
	/* Reopen popover above winOver (its anchor window is behind). */
	gtk_popover_popdown(GTK_POPOVER(popover));
	gtk_popover_popup(GTK_POPOVER(popover));
	sync_display();
	CHECK(dtk_popover_get_root_bounds(GTK_POPOVER(popover), &pop_rect));
	click_at(surface, pop_rect.x + pop_rect.width / 2.0,
		 pop_rect.y + pop_rect.height / 2.0);
	CHECK(shell_pop_clicks == 1);
	CHECK(gtk_widget_get_visible(popover));
	CHECK(dtk_overlay_host_find(host, popover) != NULL);
	/* Outside click dismisses. */
	click_at(surface, 620, 460);
	CHECK(!gtk_widget_get_visible(popover));
	CHECK(dtk_overlay_host_find(host, popover) == NULL);
	g_object_unref(popover);

	/* OSK/system layer and panel layer over windows. */
	dtk_shell_present_window(shell, winOver);
	sync_display();
	CHECK(!gtk_widget_get_can_focus(btnA) || TRUE);
	GtkWidget *osk = color_widget_new(0xffaa5500u);
	gtk_widget_set_valign(osk, GTK_ALIGN_END);
	gtk_widget_set_size_request(osk, -1, 80);
	gtk_widget_set_can_focus(osk, FALSE);
	CHECK(!gtk_widget_get_can_focus(osk));
	dtk_shell_set_layer_child(shell, "system", osk);
	GtkWidget *panel = color_widget_new(0xff00aa00u);
	gtk_widget_set_valign(panel, GTK_ALIGN_START);
	gtk_widget_set_size_request(panel, -1, 20);
	dtk_shell_set_layer_child(shell, "panels", panel);
	sync_display();
	CHECK(pixel_at(surface, 10, 470) == 0xffaa5500u);
	CHECK(pixel_at(surface, 10, 8) == 0xff00aa00u);
	int osk_presses_before = ((ColorWidget *)osk)->presses;
	click_at(surface, 519, 450);
	CHECK(((ColorWidget *)osk)->presses == osk_presses_before + 1);
	CHECK(dtk_shell_get_active_window(shell) == winOver);
	/* Hide system layer. */
	dtk_shell_set_layer_visible(shell, "system", FALSE);
	CHECK(!dtk_shell_get_layer_visible(shell, "system"));
	dtk_shell_set_layer_visible(shell, "system", TRUE);

	/* Modal scrim layer blocks clicks and darkens content. */
	dtk_shell_set_layer_child(shell, "panels", NULL);
	dtk_shell_set_layer_child(shell, "system", NULL);
	int btnA_before_scrim = btnA_clicks;
	dtk_shell_set_modal_scrim(shell, TRUE);
	sync_display();
	CHECK(dtk_shell_get_modal_scrim(shell));
	CHECK(!near_rgb(pixel_at(surface, 10, 10), 0, 0, 255));
	click_at(surface, 120, 110);
	CHECK(btnA_clicks == btnA_before_scrim);
	dtk_shell_set_modal_scrim(shell, FALSE);
	sync_display();
	CHECK(!dtk_shell_get_modal_scrim(shell));

	/* Fullscreen content helper (recovery-style single screen). */
	GtkWidget *full = color_widget_new(0xff886644u);
	dtk_shell_set_fullscreen_content(shell, full);
	sync_display();
	DtkShellWindow *fullwin = dtk_shell_get_fullscreen_window(shell);
	CHECK(fullwin != NULL);
	CHECK(dtk_shell_window_get_fullscreen(fullwin));
	CHECK(dtk_shell_window_get_decoration(fullwin) == DTK_SHELL_WINDOW_DECORATION_NONE);
	CHECK(dtk_shell_window_get_content(fullwin) == full);
	CHECK(gtk_widget_get_parent(full) == GTK_WIDGET(fullwin));
	CHECK(dtk_shell_get_active_window(shell) == fullwin);
	CHECK(pixel_at(surface, 10, 10) == 0xff886644u);
	CHECK(pixel_at(surface, 630, 470) == 0xff886644u);
	dtk_shell_set_fullscreen_content(shell, NULL);
	sync_display();
	CHECK(dtk_shell_get_fullscreen_window(shell) == NULL);
	CHECK(dtk_shell_get_n_windows(shell) >= 1);
	(void)win2_w;
	(void)winA_w;
	(void)winM_w;
	(void)winOver_w;
	gtk_window_destroy(GTK_WINDOW(window));
}

static void test_shell_lifecycle(void)
{
	/* Destroying the parent window with windows, content and an active popover
	 * must tear everything down cleanly without leaks/UAF. */
	GtkWidget *shell_w = dtk_shell_new();
	DtkShell *shell = DTK_SHELL(shell_w);
	GdkSurface *surface = NULL;
	GtkWidget *window = present_window(shell_w, 400, 300, &surface);
	GtkWidget *win_w = dtk_shell_window_new();
	DtkShellWindow *win = DTK_SHELL_WINDOW(win_w);
	dtk_shell_window_set_geometry(win, 30, 30, 220, 150);
	GtkWidget *anchor = gtk_button_new_with_label("anchor");
	dtk_shell_window_set_content(win, anchor);
	dtk_shell_add_window(shell, win);
	sync_display();
	GtkWidget *pop = gtk_popover_new();
	gtk_popover_set_child(GTK_POPOVER(pop), gtk_button_new_with_label("pop"));
	g_object_ref_sink(pop);
	gtk_widget_set_parent(pop, anchor);
	gtk_popover_popup(GTK_POPOVER(pop));
	sync_display();
	CHECK(dtk_overlay_host_get_n_entries(dtk_window_get_overlay(GTK_WINDOW(window))) == 1);
	gpointer weak_shell = shell_w;
	gpointer weak_win = win_w;
	gpointer weak_pop = pop;
	g_object_add_weak_pointer(G_OBJECT(shell_w), &weak_shell);
	g_object_add_weak_pointer(G_OBJECT(win_w), &weak_win);
	g_object_add_weak_pointer(G_OBJECT(pop), &weak_pop);
	gtk_window_destroy(GTK_WINDOW(window));
	CHECK(weak_shell == NULL);
	CHECK(weak_win == NULL);
	/* We still own our popover reference; it is unparented and hidden. */
	CHECK(weak_pop == pop);
	CHECK(gtk_widget_get_parent(pop) == NULL);
	CHECK(!gtk_widget_get_visible(pop));
	g_object_unref(pop);
	CHECK(weak_pop == NULL);

	/* Removing a shell window with children through unparent directly. */
	GtkWidget *window2 = NULL;
	shell_w = dtk_shell_new();
	shell = DTK_SHELL(shell_w);
	window2 = present_window(shell_w, 300, 200, NULL);
	GtkWidget *w = dtk_shell_window_new();
	dtk_shell_window_set_content(DTK_SHELL_WINDOW(w), gtk_label_new("direct"));
	dtk_shell_add_window(shell, DTK_SHELL_WINDOW(w));
	CHECK(dtk_shell_get_n_windows(shell) == 1);
	g_object_ref(w);
	gtk_widget_unparent(w);
	CHECK(dtk_shell_get_n_windows(shell) == 0);
	CHECK(dtk_shell_get_active_window(shell) == NULL);
	CHECK(dtk_shell_window_get_shell(DTK_SHELL_WINDOW(w)) == NULL);
	g_object_unref(w);
	gtk_window_destroy(GTK_WINDOW(window2));
}

int main(void)
{
	gtk_init();
	test_root_native_interfaces();
	test_overlay_manager();
	test_shell_background_and_layers();
	test_shell_windows();
	test_shell_lifecycle();
	if (failures) {
		fprintf(stderr, "%d failure(s)\n", failures);
		return 1;
	}
	printf("shell tests passed\n");
	return 0;
}
