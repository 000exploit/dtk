/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * Source-compatibility probe for the DTK GDK/GSK/GTK public subset.
 *
 * This file only uses API that exists in upstream GTK/GDK/GSK 4.24 as well
 * as in DTK, so it is compiled against both header sets:
 *  - DTK build: dtk_gdk_gsk_compat_probe() is compiled and linked into the
 *    compat test binary.
 *  - Upstream build: compiled and linked against the host's gtk4 via
 *    pkg-config (compile/link check only; never executed without a display).
 *
 * The probe deliberately takes objects as parameters and is not executed;
 * it exists to catch signature, type and enum mismatches in headers.
 */
#include <gtk/gtk.h>

static void G_GNUC_UNUSED probe_gdk_color_geometry(void)
{
	GdkRGBA c = { 0, 0, 0, 1 };
	GdkRGBA *copy;
	char *str;
	gboolean ok;
	(void)gdk_rgba_parse(&c, "#3584e4");
	ok = gdk_rgba_equal(&c, &c);
	(void)ok;
	(void)gdk_rgba_is_clear(&c);
	(void)gdk_rgba_is_opaque(&c);
	(void)gdk_rgba_hash(&c);
	copy = gdk_rgba_copy(&c);
	gdk_rgba_free(copy);
	str = gdk_rgba_to_string(&c);
	g_free(str);

	GdkRectangle a = { 0, 0, 10, 10 };
	GdkRectangle b = { 5, 5, 10, 10 };
	GdkRectangle out;
	(void)gdk_rectangle_intersect(&a, &b, &out);
	gdk_rectangle_union(&a, &b, &out);
	(void)gdk_rectangle_contains_point(&a, 1, 1);
	(void)gdk_rectangle_equal(&a, &b);
}

static void G_GNUC_UNUSED probe_gdk_display(GdkDisplay *display, GdkSurface *surface,
					    GdkDevice *device)
{
	GdkSeat *seat;
	GdkMonitor *monitor;
	GdkRectangle geom;
	double x = 0, y = 0;
	(void)gdk_display_get_name(display);
	(void)gdk_display_is_closed(display);
	gdk_display_flush(display);
	gdk_display_sync(display);
	seat = gdk_display_get_default_seat(display);
	(void)gdk_seat_get_capabilities(seat);
	(void)gdk_seat_get_pointer(seat);
	(void)gdk_seat_get_keyboard(seat);
	GPtrArray *dummy = NULL;
	(void)dummy;
	monitor = gdk_display_get_monitor_at_surface(display, surface);
	if (monitor) {
		gdk_monitor_get_geometry(monitor, &geom);
		(void)gdk_monitor_get_scale_factor(monitor);
		(void)gdk_monitor_get_model(monitor);
		(void)gdk_monitor_get_display(monitor);
		(void)gdk_monitor_is_valid(monitor);
	}
	(void)gdk_device_get_name(device);
	(void)gdk_device_get_display(device);
	(void)gdk_device_get_seat(device);
	(void)gdk_device_get_source(device);
	(void)gdk_device_get_has_cursor(device);
	(void)gdk_device_get_surface_at_position(device, &x, &y);

	GdkDisplay *opened = gdk_display_open("headless");
	if (opened)
		gdk_display_close(opened);
}

static void G_GNUC_UNUSED probe_gdk_surface(GdkSurface *surface, GdkToplevel *toplevel)
{
	GdkFrameClock *clock;
	gint64 interval = 0, present = 0;
	(void)gdk_surface_get_display(surface);
	(void)gdk_surface_get_mapped(surface);
	(void)gdk_surface_get_width(surface);
	(void)gdk_surface_get_height(surface);
	(void)gdk_surface_get_scale_factor(surface);
	(void)gdk_surface_get_scale(surface);
	(void)gdk_surface_translate_coordinates(surface, surface, NULL, NULL);
	(void)gdk_surface_get_device_position(surface, NULL, NULL, NULL, NULL);
	gdk_surface_queue_render(surface);
	gdk_surface_request_layout(surface);
	gdk_surface_hide(surface);
	(void)gdk_surface_is_destroyed(surface);

	GdkToplevelState state = gdk_toplevel_get_state(toplevel);
	(void)(state & GDK_TOPLEVEL_STATE_FOCUSED);
	(void)GDK_IS_TOPLEVEL(surface);
	(void)(GdkToplevel *)GDK_TOPLEVEL(surface);

	GdkToplevelLayout *layout = gdk_toplevel_layout_new();
	GdkToplevelLayout *copy;
	gboolean fs = FALSE;
	gdk_toplevel_layout_set_maximized(layout, FALSE);
	gdk_toplevel_layout_set_fullscreen(layout, FALSE, NULL);
	gdk_toplevel_layout_set_resizable(layout, TRUE);
	(void)gdk_toplevel_layout_get_resizable(layout);
	(void)gdk_toplevel_layout_get_maximized(layout, &fs);
	copy = gdk_toplevel_layout_copy(layout);
	(void)gdk_toplevel_layout_equal(layout, copy);
	gdk_toplevel_layout_unref(copy);
	gdk_toplevel_set_title(toplevel, "title");
	gdk_toplevel_set_modal(toplevel, FALSE);
	gdk_toplevel_set_decorated(toplevel, TRUE);
	gdk_toplevel_focus(toplevel, 0);
	gdk_toplevel_present(toplevel, layout);
	(void)gdk_toplevel_minimize(toplevel);
	(void)gdk_toplevel_begin_resize(toplevel, GDK_SURFACE_EDGE_NORTH_WEST, NULL, 0, 0, 0, 0);
	gdk_toplevel_begin_move(toplevel, NULL, 1, 0, 0, 0);
	gdk_toplevel_set_transient_for(toplevel, NULL);
	gdk_toplevel_layout_unref(layout);

	clock = gdk_surface_get_frame_clock(surface);
	if (clock) {
		(void)gdk_frame_clock_get_frame_time(clock);
		(void)gdk_frame_clock_get_frame_counter(clock);
		(void)gdk_frame_clock_get_history_start(clock);
		(void)gdk_frame_clock_get_fps(clock);
		(void)gdk_frame_clock_get_current_timings(clock);
		(void)gdk_frame_clock_get_timings(clock, 0);
		gdk_frame_clock_get_refresh_info(clock, 0, &interval, &present);
		gdk_frame_clock_request_phase(clock, GDK_FRAME_CLOCK_PHASE_PAINT |
							     GDK_FRAME_CLOCK_PHASE_LAYOUT);
		gdk_frame_clock_begin_updating(clock);
		gdk_frame_clock_end_updating(clock);
	}
}

static void G_GNUC_UNUSED probe_gdk_events(GdkEvent *event)
{
	GdkEventType type = gdk_event_get_event_type(event);
	double x = 0, y = 0;
	GdkSurface *surface = gdk_event_get_surface(event);
	GdkSeat *seat = gdk_event_get_seat(event);
	GdkDevice *device = gdk_event_get_device(event);
	GdkDisplay *display = gdk_event_get_display(event);
	GdkModifierType mods = gdk_event_get_modifier_state(event);
	GdkScrollDirection dir = GDK_SCROLL_UP;
	GdkEventSequence *seq = gdk_event_get_event_sequence(event);
	(void)type;
	(void)gdk_event_get_time(event);
	(void)gdk_event_get_position(event, &x, &y);
	(void)gdk_event_get_pointer_emulated(event);
	(void)gdk_touch_event_get_emulating_pointer(event);
	(void)gdk_button_event_get_button(event);
	(void)gdk_key_event_get_keyval(event);
	(void)gdk_key_event_get_keycode(event);
	(void)gdk_scroll_event_get_direction(event);
	(void)gdk_scroll_event_is_stop(event);
	(void)dir;
	(void)seq;
	(void)surface;
	(void)seat;
	(void)device;
	(void)display;
	(void)mods;
	(void)gdk_event_get_type();
	(void)gdk_display_get_type();
	(void)gdk_surface_get_type();
	(void)gdk_frame_clock_get_type();
	(void)gdk_seat_get_type();
	(void)gdk_device_get_type();
	(void)gdk_monitor_get_type();
	(void)gdk_rectangle_get_type();
	(void)gdk_rgba_get_type();
}

static void G_GNUC_UNUSED probe_gsk(GskRenderer *renderer, GdkSurface *surface,
				    GskRenderNode *child, GskTransform *transform,
				    const GdkRGBA *color, const graphene_rect_t *bounds)
{
	GskRenderNode *cnode, *container, *clip, *rclip, *tnode, *onode;
	gsize n = 0;
	graphene_rect_t out_bounds;
	graphene_point_t pt = GRAPHENE_POINT_INIT(1, 2);
	GskRoundedRect rr = GSK_ROUNDED_RECT_INIT(0, 0, 10, 10);
	GskRoundedRect rr2;
	graphene_size_t size = GRAPHENE_SIZE_INIT(4, 4);
	float dx = 0, dy = 0;
	float xx = 1, yx = 0, xy = 0, yy = 1, ddx = 0, ddy = 0;
	GskRenderNode **children;

	gsk_rounded_rect_init(&rr2, bounds, &size, &size, &size, &size);
	gsk_rounded_rect_init_from_rect(&rr2, bounds, 4.0f);
	gsk_rounded_rect_normalize(&rr2);
	gsk_rounded_rect_offset(&rr2, 1, 1);
	gsk_rounded_rect_shrink(&rr2, 1, 1, 1, 1);
	(void)gsk_rounded_rect_contains_point(&rr, &pt);
	(void)gsk_rounded_rect_intersects_rect(&rr, bounds);

	transform = gsk_transform_translate(transform, &pt);
	transform = gsk_transform_scale(transform, 2, 2);
	transform = gsk_transform_rotate(transform, 90);
	(void)gsk_transform_get_category(transform);
	gsk_transform_to_translate(transform, &dx, &dy);
	(void)gsk_transform_to_2d(transform, &xx, &yx, &xy, &yy, &ddx, &ddy);
	gsk_transform_transform_point(transform, &pt, &pt);

	cnode = gsk_color_node_new(color, bounds);
	container = gsk_container_node_new(&child, 1);
	clip = gsk_clip_node_new(child, bounds);
	rclip = gsk_rounded_clip_node_new(child, &rr);
	tnode = gsk_transform_node_new(child, transform);
	onode = gsk_opacity_node_new(child, 0.5f);
	(void)gsk_color_node_get_color(cnode);
	(void)gsk_container_node_get_n_children(container);
	(void)gsk_container_node_get_child(container, 0);
	(void)gsk_clip_node_get_child(clip);
	(void)gsk_clip_node_get_clip(clip);
	(void)gsk_rounded_clip_node_get_child(rclip);
	(void)gsk_rounded_clip_node_get_clip(rclip);
	(void)gsk_transform_node_get_child(tnode);
	(void)gsk_transform_node_get_transform(tnode);
	(void)gsk_opacity_node_get_child(onode);
	(void)gsk_opacity_node_get_opacity(onode);
	(void)gsk_render_node_get_node_type(container);
	gsk_render_node_get_bounds(cnode, &out_bounds);
	children = gsk_render_node_get_children(container, &n);
	g_free(children);
	gboolean opaque = gsk_render_node_get_opaque_rect(cnode, &out_bounds);
	(void)opaque;
	(void)gsk_render_node_get_type();
	(void)gsk_transform_get_type();

	gsk_render_node_unref(cnode);
	gsk_render_node_unref(container);
	gsk_render_node_unref(clip);
	gsk_render_node_unref(rclip);
	gsk_render_node_unref(tnode);
	gsk_render_node_unref(onode);
	gsk_transform_unref(transform);

	(void)gsk_renderer_get_surface(renderer);
	(void)gsk_renderer_realize(renderer, surface, NULL);
	(void)gsk_renderer_realize_for_display(renderer, NULL, NULL);
	(void)gsk_renderer_is_realized(renderer);
	gsk_renderer_render(renderer, child, NULL);
	gsk_renderer_unrealize(renderer);
}

static void G_GNUC_UNUSED probe_gtk_widget(GtkWidget *widget, GtkWidget *parent,
					   GtkSnapshot *snapshot, GskRenderNode *child)
{
	GtkAllocation alloc = { 0, 0, 10, 10 };
	int min = 0, nat = 0;
	graphene_rect_t bounds;
	graphene_point_t in = GRAPHENE_POINT_INIT(1, 1), out;
	GskTransform *transform = NULL;
	GdkRGBA color;
	(void)g_object_is_floating(widget);
	gtk_widget_set_parent(widget, parent);
	gtk_widget_unparent(widget);
	(void)gtk_widget_get_parent(widget);
	(void)gtk_widget_get_root(widget);
	(void)gtk_widget_get_native(widget);
	gtk_widget_set_visible(widget, TRUE);
	(void)gtk_widget_get_visible(widget);
	(void)gtk_widget_get_mapped(widget);
	(void)gtk_widget_get_realized(widget);
	gtk_widget_set_sensitive(widget, TRUE);
	(void)gtk_widget_get_sensitive(widget);
	(void)gtk_widget_is_sensitive(widget);
	gtk_widget_set_can_focus(widget, TRUE);
	(void)gtk_widget_get_can_focus(widget);
	gtk_widget_set_focusable(widget, TRUE);
	(void)gtk_widget_get_focusable(widget);
	gtk_widget_set_can_target(widget, TRUE);
	(void)gtk_widget_get_can_target(widget);
	(void)gtk_widget_grab_focus(widget);
	(void)gtk_widget_has_focus(widget);
	gtk_widget_queue_draw(widget);
	gtk_widget_queue_resize(widget);
	gtk_widget_queue_allocate(widget);
	gtk_widget_measure(widget, GTK_ORIENTATION_HORIZONTAL, -1, &min, &nat, NULL, NULL);
	GtkRequisition req_min, req_nat;
	gtk_widget_get_preferred_size(widget, &req_min, &req_nat);
	gtk_widget_allocate(widget, 10, 10, -1, transform);
	gtk_widget_size_allocate(widget, &alloc, -1);
	(void)gtk_widget_get_width(widget);
	(void)gtk_widget_get_height(widget);
	gboolean have_bounds = gtk_widget_compute_bounds(widget, parent, &bounds);
	gboolean have_point = gtk_widget_compute_point(widget, parent, &in, &out);
	(void)have_bounds;
	(void)have_point;
	(void)gtk_widget_get_request_mode(widget);
	gtk_widget_set_hexpand(widget, TRUE);
	(void)gtk_widget_get_hexpand(widget);
	gtk_widget_set_vexpand(widget, TRUE);
	(void)gtk_widget_get_vexpand(widget);
	gtk_widget_set_halign(widget, GTK_ALIGN_CENTER);
	(void)gtk_widget_get_halign(widget);
	gtk_widget_set_valign(widget, GTK_ALIGN_START);
	(void)gtk_widget_get_valign(widget);
	gtk_widget_set_size_request(widget, 10, 10);
	gtk_widget_set_margin_start(widget, 1);
	gtk_widget_set_margin_end(widget, 1);
	gtk_widget_set_margin_top(widget, 1);
	gtk_widget_set_margin_bottom(widget, 1);
	(void)gtk_widget_get_margin_start(widget);
	(void)gtk_widget_get_margin_end(widget);
	(void)gtk_widget_get_margin_top(widget);
	(void)gtk_widget_get_margin_bottom(widget);
	gtk_widget_set_opacity(widget, 1.0);
	(void)gtk_widget_get_opacity(widget);
	(void)gtk_widget_contains(widget, 1.0, 1.0);
	(void)gtk_widget_pick(widget, 1.0, 1.0, GTK_PICK_DEFAULT);
	gtk_widget_set_state_flags(widget, GTK_STATE_FLAG_FOCUSED, FALSE);
	gtk_widget_unset_state_flags(widget, GTK_STATE_FLAG_FOCUSED);
	(void)gtk_widget_get_state_flags(widget);
	gtk_widget_add_css_class(widget, "x");
	(void)gtk_widget_has_css_class(widget, "x");
	gtk_widget_remove_css_class(widget, "x");
	gtk_widget_get_color(widget, &color);
	(void)gtk_widget_get_display(widget);
	(void)gtk_widget_get_frame_clock(widget);
	gtk_widget_snapshot_child(widget, parent, snapshot);
	(void)color;
	(void)req_min;
	(void)req_nat;
	(void)min;
	(void)nat;
	(void)bounds;
	(void)out;

	GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 6);
	GtkWidget *label = gtk_label_new("Hello");
	GtkWidget *button = gtk_button_new_with_label("Click");
	GtkWidget *button2 = gtk_button_new();
	(void)gtk_button_new_from_icon_name("icon");
	gtk_box_append(GTK_BOX(box), label);
	gtk_box_prepend(GTK_BOX(box), button);
	gtk_box_set_spacing(GTK_BOX(box), 8);
	(void)gtk_box_get_spacing(GTK_BOX(box));
	gtk_box_set_homogeneous(GTK_BOX(box), TRUE);
	(void)gtk_box_get_homogeneous(GTK_BOX(box));
	(void)gtk_box_get_type();
	gtk_button_set_child(GTK_BUTTON(button2), gtk_label_new("x"));
	(void)gtk_button_get_child(GTK_BUTTON(button2));
	gtk_button_set_label(GTK_BUTTON(button), "Go");
	(void)gtk_button_get_label(GTK_BUTTON(button));
	gtk_button_set_has_frame(GTK_BUTTON(button), TRUE);
	(void)gtk_button_get_has_frame(GTK_BUTTON(button));
	gtk_label_set_text(GTK_LABEL(label), "T");
	(void)gtk_label_get_text(GTK_LABEL(label));
	gtk_label_set_label(GTK_LABEL(label), "T");
	(void)gtk_label_get_label(GTK_LABEL(label));
	gtk_label_set_xalign(GTK_LABEL(label), 0.5f);
	(void)gtk_label_get_xalign(GTK_LABEL(label));
	gtk_label_set_yalign(GTK_LABEL(label), 0.5f);
	(void)gtk_label_get_yalign(GTK_LABEL(label));
	gtk_label_set_justify(GTK_LABEL(label), GTK_JUSTIFY_CENTER);
	(void)gtk_label_get_justify(GTK_LABEL(label));
	g_signal_connect(button, "clicked", G_CALLBACK(g_free), NULL);
	(void)g_signal_connect(button, "activate", G_CALLBACK(g_free), NULL);
	gtk_box_remove(GTK_BOX(box), button);
	g_object_unref(box);
	(void)gtk_widget_get_type();
	(void)gtk_box_get_type();
	(void)gtk_label_get_type();
	(void)gtk_button_get_type();

	/* GtkSnapshot / GskRenderNode nodes and clipped/text-free drawing */
	GtkSnapshot *snap = gtk_snapshot_new();
	GskRenderNode *node;
	graphene_rect_t rect = GRAPHENE_RECT_INIT(0, 0, 10, 10);
	GskRoundedRect rrounded;
	graphene_point_t p1 = GRAPHENE_POINT_INIT(2, 3);
	graphene_point_t p2 = GRAPHENE_POINT_INIT(1, 1);
	GskTransform *tr = gsk_transform_translate(NULL, &p1);
	gsk_rounded_rect_init_from_rect(&rrounded, &rect, 6.0f);
	gtk_snapshot_save(snap);
	gtk_snapshot_push_opacity(snap, 0.5);
	gtk_snapshot_push_clip(snap, &rect);
	gtk_snapshot_push_rounded_clip(snap, &rrounded);
	gtk_snapshot_append_color(snap, &color, &rect);
	gtk_snapshot_append_node(snap, child);
	gtk_snapshot_pop(snap);
	gtk_snapshot_pop(snap);
	gtk_snapshot_pop(snap);
	gtk_snapshot_restore(snap);
	gtk_snapshot_translate(snap, &p2);
	gtk_snapshot_transform(snap, tr);
	gtk_snapshot_scale(snap, 2.0f, 2.0f);
	gtk_snapshot_rotate(snap, 45.0f);
	node = gtk_snapshot_to_node(snap);
	gsk_render_node_unref(node);
	node = gtk_snapshot_free_to_node(snap);
	gsk_render_node_unref(node);
	(void)node;
	(void)rect;
	(void)rrounded;
}

static void G_GNUC_UNUSED probe_gtk_window(GtkWindow *window)
{
	graphene_rect_t bounds;
	GtkNative *native = gtk_widget_get_native(GTK_WIDGET(window));
	GdkSurface *surface = gtk_native_get_surface(native);
	GskRenderer *renderer = gtk_native_get_renderer(native);
	double sx = 0, sy = 0;
	int w = 0, h = 0;

	gtk_window_set_title(window, "Title");
	(void)gtk_window_get_title(window);
	gtk_window_set_default_size(window, 320, 240);
	gtk_window_get_default_size(window, &w, &h);
	gtk_window_set_child(window, gtk_label_new("child"));
	(void)gtk_window_get_child(window);
	gtk_window_set_resizable(window, TRUE);
	(void)gtk_window_get_resizable(window);
	gtk_window_set_decorated(window, TRUE);
	(void)gtk_window_get_decorated(window);
	gtk_window_set_modal(window, FALSE);
	(void)gtk_window_get_modal(window);
	gtk_window_set_hide_on_close(window, FALSE);
	(void)gtk_window_get_hide_on_close(window);
	gtk_window_set_focus(window, NULL);
	(void)gtk_window_get_focus(window);
	gtk_window_present(window);
	gtk_native_realize(native);
	gtk_native_unrealize(native);
	gtk_native_get_surface_transform(native, &sx, &sy);
	(void)renderer;
	(void)surface;
	(void)sx;
	(void)sy;
	(void)gtk_native_get_for_surface(surface);
	gtk_root_set_focus((GtkRoot *)window, NULL);
	(void)gtk_root_get_focus((GtkRoot *)window);
	(void)gtk_root_get_display((GtkRoot *)window);
	gboolean have_bounds = gtk_widget_compute_bounds(GTK_WIDGET(window), GTK_WIDGET(window), &bounds);
	(void)have_bounds;
	gtk_window_close(window);
	gtk_window_destroy(window);
	(void)gtk_window_get_type();
	(void)gtk_native_get_type();
	(void)gtk_root_get_type();
}

static void G_GNUC_UNUSED probe_gtk_init(void)
{
	(void)gtk_init_check();
	gtk_init();
	(void)gtk_is_initialized();
	gtk_disable_setlocale();
	(void)gtk_get_major_version();
	(void)gtk_get_minor_version();
	(void)gtk_get_micro_version();
	(void)gtk_check_version(4, 0, 0);
}

/* Non-static anchor referenced from main() so compilers do not strip the
 * probe translation unit. */
void dtk_gdk_gsk_compat_probe(GdkDisplay *display, GdkSurface *surface, GdkToplevel *toplevel,
			      GdkDevice *device, GdkEvent *event, GskRenderer *renderer,
			      GskRenderNode *child, GskTransform *transform,
			      const GdkRGBA *color, const graphene_rect_t *bounds,
			      GtkWidget *widget, GtkWidget *parent, GtkSnapshot *snapshot,
			      GtkWindow *window)
{
	probe_gdk_color_geometry();
	probe_gdk_display(display, surface, device);
	probe_gdk_surface(surface, toplevel);
	probe_gdk_events(event);
	probe_gsk(renderer, surface, child, transform, color, bounds);
	probe_gtk_widget(widget, parent, snapshot, child);
	probe_gtk_window(window);
	probe_gtk_init();
}

#ifdef DTK_COMPAT_PROBE_MAIN
int main(void)
{
	/* Compile/link-only probe: the entry point above is never executed, but
	 * every call in it must resolve against the public libgtk-4 exports. */
	return 0;
}
#endif
