/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * Generic per-root overlay/layer manager.
 *
 * Entries carry an explicit layer z-order and ordering sequence, and the
 * host executes layout, snapshot, picking, pointer/key routing, modal
 * barriers, focus save/restore and cleanup for them.  GtkWindow attaches
 * one host to its root; popovers, modal sheets and tooltips register here.
 */
#include "gtk-overlay-host.h"
#include "gtkeventcontroller-private.h"
#include "gtk-popover-private.h"
#include "dtk-animation.h"
#include "gtk-widgets-private.h"
#include "gtk-keyboard-private.h"
#include <gtk/gtkscrolledwindow.h>

#include <math.h>
#include <string.h>

/* ------------------------------------------------------------------ */
/* Closing animation ghosts                                            */
/* ------------------------------------------------------------------ */

struct _DtkOverlayGhost {
	DtkOverlayHost *host; /* borrowed */
	DtkLayer *layer;      /* owned ref */
	GdkRectangle bounds;
	DtkTimeline *timeline;
	double progress;
	float dx, dy;
	float end_scale;
	float end_opacity;
	float scrim_alpha_from;
};

static void host_damage_root_rect(DtkOverlayHost *host, const GdkRectangle *rect)
{
	if (!host || host->destroying || !host->root_widget ||
	    !GTK_IS_WINDOW(host->root_widget))
		return;
	GtkWindow *window = GTK_WINDOW(host->root_widget);
	GtkWindowPrivate *wp = dtk_window_get_priv(window);
	if (!wp->surface || wp->destroyed || gdk_surface_is_destroyed(wp->surface))
		return;
	int sw = gdk_surface_get_width(wp->surface);
	int sh = gdk_surface_get_height(wp->surface);
	DtkRect r = { rect->x, rect->y, rect->width, rect->height };
	DtkRect full = { 0, 0, sw, sh };
	DtkRect clipped;
	if (!dtk_rect_intersect(&r, &full, &clipped))
		return;
	GdkRectangle g = GDK_RECTANGLE_INIT(clipped.x, clipped.y, clipped.width,
					    clipped.height);
	dtk_gdk_surface_add_damage(wp->surface, &g);
	wp->needs_paint = TRUE;
	gdk_surface_queue_render(wp->surface);
}

static void ghost_free(DtkOverlayGhost *ghost)
{
	if (!ghost)
		return;
	if (ghost->timeline) {
		dtk_timeline_free(ghost->timeline);
		ghost->timeline = NULL;
	}
	if (ghost->layer) {
		dtk_layer_unref(ghost->layer);
		ghost->layer = NULL;
	}
	g_free(ghost);
}

static gboolean host_gdk_dimensions(DtkOverlayHost *host, int *w, int *h);

static void host_clear_ghosts(DtkOverlayHost *host)
{
	if (!host)
		return;
	while (host->closing_ghosts) {
		DtkOverlayGhost *ghost = host->closing_ghosts->data;
		host->closing_ghosts = g_list_delete_link(host->closing_ghosts,
							  host->closing_ghosts);
		ghost_free(ghost);
	}
}

static void ghost_progress_cb(double progress, double elapsed_ms, gpointer data)
{
	(void)elapsed_ms;
	DtkOverlayGhost *ghost = data;
	ghost->progress = progress;
	if (!ghost->host)
		return;
	GdkRectangle b = ghost->bounds;
	int ox = (int)lrintf(ghost->dx * (float)progress);
	int oy = (int)lrintf(ghost->dy * (float)progress);
	GdkRectangle r1 = b;
	GdkRectangle r2 = GDK_RECTANGLE_INIT(b.x + ox, b.y + oy, b.width, b.height);
	GdkRectangle u;
	gdk_rectangle_union(&r1, &r2, &u);
	host_damage_root_rect(ghost->host, &u);
	if (ghost->scrim_alpha_from > 0.0f) {
		int sw = 0, sh = 0;
		if (host_gdk_dimensions(ghost->host, &sw, &sh)) {
			GdkRectangle full = GDK_RECTANGLE_INIT(0, 0, sw, sh);
			host_damage_root_rect(ghost->host, &full);
		}
	}
}

static gboolean host_gdk_dimensions(DtkOverlayHost *host, int *w, int *h)
{
	if (!host || !host->root_widget || !GTK_IS_WINDOW(host->root_widget))
		return FALSE;
	GtkWindowPrivate *wp = dtk_window_get_priv(GTK_WINDOW(host->root_widget));
	if (!wp->surface || wp->destroyed || gdk_surface_is_destroyed(wp->surface))
		return FALSE;
	if (w)
		*w = gdk_surface_get_width(wp->surface);
	if (h)
		*h = gdk_surface_get_height(wp->surface);
	return TRUE;
}

static void ghost_done_cb(gboolean completed, gpointer data)
{
	(void)completed;
	DtkOverlayGhost *ghost = data;
	DtkOverlayHost *host = ghost->host;
	if (!host)
		return;
	GdkRectangle b = ghost->bounds;
	int ox = (int)lrintf(ghost->dx);
	int oy = (int)lrintf(ghost->dy);
	GdkRectangle r2 = GDK_RECTANGLE_INIT(b.x + ox, b.y + oy, b.width, b.height);
	GdkRectangle u;
	gdk_rectangle_union(&b, &r2, &u);
	host->closing_ghosts = g_list_remove(host->closing_ghosts, ghost);
	DtkTimeline *tl = ghost->timeline;
	ghost->timeline = NULL;
	if (tl)
		dtk_timeline_free(tl);
	ghost_free(ghost);
	host_damage_root_rect(host, &u);
	int sw = 0, sh = 0;
	if (host->closing_ghosts == NULL && host_gdk_dimensions(host, &sw, &sh) &&
	    sw > 0 && sh > 0)
		host_damage_root_rect(host, &(GdkRectangle){ 0, 0, sw, sh });
}

void dtk_overlay_host_add_closing_layer(DtkOverlayHost *host, DtkLayer *layer,
					const GdkRectangle *bounds, guint duration_ms,
					float dx, float dy, float end_scale,
					float end_opacity, float scrim_alpha_from)
{
	if (!host || !layer || !bounds)
		return;
	if (!dtk_layer_get_surface(layer) || !dtk_animations_enabled() ||
	    duration_ms == 0 || !host->root_widget ||
	    !gtk_widget_get_mapped(host->root_widget))
		return;
	DtkOverlayGhost *ghost = g_new0(DtkOverlayGhost, 1);
	ghost->host = host;
	ghost->layer = dtk_layer_ref(layer);
	ghost->bounds = *bounds;
	ghost->dx = dx;
	ghost->dy = dy;
	ghost->end_scale = end_scale;
	ghost->end_opacity = end_opacity;
	ghost->scrim_alpha_from = scrim_alpha_from;
	ghost->progress = 0.0;
	ghost->timeline = dtk_timeline_new(host->root_widget);
	dtk_timeline_set_progress_func(ghost->timeline, ghost_progress_cb, ghost);
	dtk_timeline_set_done_func(ghost->timeline, ghost_done_cb, ghost);
	host->closing_ghosts = g_list_append(host->closing_ghosts, ghost);
	dtk_timeline_start(ghost->timeline, duration_ms, 0.0, 1.0, dtk_ease_out_cubic);
	if (!dtk_timeline_is_active(ghost->timeline)) {
		/* Immediate disable/duration path was not active; cleanup safely. */
		host->closing_ghosts = g_list_remove(host->closing_ghosts, ghost);
		ghost_free(ghost);
	} else {
		GdkRectangle b = ghost->bounds;
		host_damage_root_rect(host, &b);
	}
}

guint dtk_overlay_host_get_n_closing_layers(DtkOverlayHost *host)
{
	return host ? (guint)g_list_length(host->closing_ghosts) : 0;
}

static void host_snapshot_ghosts(DtkOverlayHost *host, GtkSnapshot *snapshot)
{
	if (!host || !host->closing_ghosts || !snapshot)
		return;
	int sw = 0, sh = 0;
	gboolean have_dims = host_gdk_dimensions(host, &sw, &sh);
	for (GList *l = host->closing_ghosts; l; l = l->next) {
		DtkOverlayGhost *ghost = l->data;
		double p = ghost->progress;
		if (p < 0.0)
			p = 0.0;
		if (p > 1.0)
			p = 1.0;
		if (ghost->scrim_alpha_from > 0.0f && have_dims &&
		    sw > 0 && sh > 0) {
			GdkRGBA scrim = { 0.0f, 0.0f, 0.0f,
					  ghost->scrim_alpha_from * (float)(1.0 - p) };
			if (scrim.alpha > 0.0f)
				gtk_snapshot_append_color(snapshot, &scrim,
					&GRAPHENE_RECT_INIT(0.0f, 0.0f, (float)sw,
							    (float)sh));
		}
		float scale = 1.0f + (ghost->end_scale - 1.0f) * (float)p;
		float opacity = 1.0f + (ghost->end_opacity - 1.0f) * (float)p;
		if (opacity <= 0.0f || scale <= 0.0f)
			continue;
		float x = (float)ghost->bounds.x + ghost->dx * (float)p;
		float y = (float)ghost->bounds.y + ghost->dy * (float)p;
		float w = (float)ghost->bounds.width * scale;
		float h = (float)ghost->bounds.height * scale;
		x += ((float)ghost->bounds.width - w) * 0.5f;
		y += ((float)ghost->bounds.height - h) * 0.5f;
		dtk_snapshot_append_layer(snapshot, ghost->layer, x, y, scale, scale,
					  opacity);
	}
}

/* ------------------------------------------------------------------ */
/* Entry bookkeeping                                                   */
/* ------------------------------------------------------------------ */

static void set_weak_widget(GtkWidget **slot, GtkWidget *widget)
{
	if (*slot) {
		g_object_remove_weak_pointer(G_OBJECT(*slot), (gpointer *)slot);
		*slot = NULL;
	}
	if (widget) {
		*slot = widget;
		g_object_add_weak_pointer(G_OBJECT(widget), (gpointer *)slot);
	}
}

static void hover_chain_weak_gone(gpointer data, GObject *where)
{
	DtkOverlayHost *host = data;
	if (!host)
		return;
	host->hover_chain = g_list_remove(host->hover_chain, where);
}

static void host_clear_hover_chain_internal(DtkOverlayHost *host)
{
	if (!host)
		return;
	for (GList *l = host->hover_chain; l; l = l->next) {
		if (l->data && GTK_IS_WIDGET(l->data))
			g_object_weak_unref(G_OBJECT(l->data), hover_chain_weak_gone, host);
	}
	g_list_free(host->hover_chain);
	host->hover_chain = NULL;
}

static void host_pointer_crossing(DtkOverlayHost *host, GList *new_chain, GdkEvent *event,
				  double x, double y)
{
	if (!host)
		return;
	GList *prev = g_list_copy(host->hover_chain);
	dtk_event_controllers_pointer_crossing(&host->hover_chain, new_chain, event, x, y);
	for (GList *l = prev; l; l = l->next) {
		if (l->data && GTK_IS_WIDGET(l->data))
			g_object_weak_unref(G_OBJECT(l->data), hover_chain_weak_gone, host);
	}
	g_list_free(prev);
	for (GList *l = host->hover_chain; l; l = l->next) {
		if (l->data && GTK_IS_WIDGET(l->data))
			g_object_weak_ref(G_OBJECT(l->data), hover_chain_weak_gone, host);
	}
}

void dtk_overlay_host_clear_hover_chain(DtkOverlayHost *host)
{
	host_clear_hover_chain_internal(host);
}

static void entry_free(DtkOverlayEntry *entry)
{
	if (!entry)
		return;
	if (entry->saved_focus) {
		g_object_remove_weak_pointer(G_OBJECT(entry->saved_focus),
					     (gpointer *)&entry->saved_focus);
		entry->saved_focus = NULL;
	}
	g_free(entry);
}

static void host_prune_dead(DtkOverlayHost *host)
{
	if (!host || host->iteration_depth > 0)
		return;
	while (host->dead_entries) {
		DtkOverlayEntry *entry = host->dead_entries->data;
		host->dead_entries = g_list_delete_link(host->dead_entries, host->dead_entries);
		entry_free(entry);
	}
}

static int entry_compare(gconstpointer a, gconstpointer b)
{
	const DtkOverlayEntry *ea = *(DtkOverlayEntry *const *)a;
	const DtkOverlayEntry *eb = *(DtkOverlayEntry *const *)b;
	if (!ea && !eb)
		return 0;
	if (!ea)
		return -1;
	if (!eb)
		return 1;
	if (ea->layer != eb->layer)
		return ea->layer < eb->layer ? -1 : 1;
	if (ea->order != eb->order)
		return ea->order < eb->order ? -1 : 1;
	return 0;
}

static GPtrArray *host_begin_iter(DtkOverlayHost *host)
{
	host->iteration_depth++;
	GPtrArray *list = g_ptr_array_new();
	for (guint i = 0; i < host->entries->len; i++) {
		DtkOverlayEntry *entry = g_ptr_array_index(host->entries, i);
		if (entry && !entry->removed)
			g_ptr_array_add(list, entry);
	}
	g_ptr_array_sort(list, entry_compare);
	return list;
}

static void host_end_iter(DtkOverlayHost *host, GPtrArray *list)
{
	if (list)
		g_ptr_array_free(list, TRUE);
	if (host->iteration_depth > 0)
		host->iteration_depth--;
	host_prune_dead(host);
}

static void host_remove_entry_internal(DtkOverlayHost *host, DtkOverlayEntry *entry)
{
	if (!entry || entry->removed)
		return;
	entry->removed = TRUE;
	if (host) {
		for (guint i = 0; i < host->entries->len; i++) {
			if (g_ptr_array_index(host->entries, i) == entry) {
				g_ptr_array_remove_index(host->entries, i);
				break;
			}
		}
		if (host->tooltip_entry == entry)
			host->tooltip_entry = NULL;
		if (host->iteration_depth > 0) {
			host->dead_entries = g_list_append(host->dead_entries, entry);
			return;
		}
	}
	entry_free(entry);
}

static void host_drag_scroll_reset(DtkOverlayHost *host)
{
	if (!host)
		return;
	g_clear_object(&host->drag_sw);
	g_clear_object(&host->drag_adj_v);
	g_clear_object(&host->drag_adj_h);
	host->touch_drag_armed = FALSE;
	host->touch_drag_active = FALSE;
	host->drag_start_x = host->drag_start_y = 0.0;
	host->drag_start_v = host->drag_start_h = 0.0;
	host->drag_last_v = host->drag_last_h = 0.0;
	host->drag_vel_v = host->drag_vel_h = 0.0;
	host->drag_last_time_us = 0;
}

static void host_drag_scroll_begin(DtkOverlayHost *host, GtkWidget *target,
				   double x, double y)
{
	host_drag_scroll_reset(host);
	if (!host || !target)
		return;
	GtkScrolledWindow *sw = NULL;
	for (GtkWidget *w = target; w; w = gtk_widget_get_parent(w)) {
		const char *tn = G_OBJECT_TYPE_NAME(w);
		/* Let sliders and text widgets own their drag gestures. */
		if (g_strcmp0(tn, "GtkRange") == 0 ||
		    g_strcmp0(tn, "GtkTextView") == 0)
			return;
		if (GTK_IS_SCROLLED_WINDOW(w)) {
			sw = GTK_SCROLLED_WINDOW(w);
			break;
		}
	}
	if (!sw)
		return;
	GtkAdjustment *vadj = gtk_scrolled_window_get_vadjustment(sw);
	GtkAdjustment *hadj = gtk_scrolled_window_get_hadjustment(sw);
	if (vadj && gtk_adjustment_get_upper(vadj) -
		    gtk_adjustment_get_page_size(vadj) >
		    gtk_adjustment_get_lower(vadj) + 0.5)
		host->drag_adj_v = g_object_ref(vadj);
	if (hadj && gtk_adjustment_get_upper(hadj) -
		    gtk_adjustment_get_page_size(hadj) >
		    gtk_adjustment_get_lower(hadj) + 0.5)
		host->drag_adj_h = g_object_ref(hadj);
	if (!host->drag_adj_v && !host->drag_adj_h) {
		host_drag_scroll_reset(host);
		return;
	}
	host->drag_sw = g_object_ref(sw);
	host->drag_start_x = x;
	host->drag_start_y = y;
	host->drag_start_v = host->drag_adj_v ?
		gtk_adjustment_get_value(host->drag_adj_v) : 0.0;
	host->drag_start_h = host->drag_adj_h ?
		gtk_adjustment_get_value(host->drag_adj_h) : 0.0;
	host->drag_last_v = host->drag_start_v;
	host->drag_last_h = host->drag_start_h;
	host->drag_vel_v = 0.0;
	host->drag_vel_h = 0.0;
	host->drag_last_time_us = 0;
	host->touch_drag_armed = TRUE;
}

static gboolean host_drag_scroll_update(DtkOverlayHost *host, double x, double y)
{
	if (!host || !host->touch_drag_armed)
		return FALSE;
	double dx = x - host->drag_start_x;
	double dy = y - host->drag_start_y;
	if (!host->touch_drag_active) {
		if (fabs(dx) < 8.0 && fabs(dy) < 8.0)
			return FALSE;
		host->touch_drag_active = TRUE;
		GtkWidget *w = host->pressed_widget;
		if (w) {
			gtk_widget_unset_state_flags(w, GTK_STATE_FLAG_ACTIVE);
			gtk_widget_queue_draw(w);
		}
	}
	if (host->drag_adj_v) {
		double lower = gtk_adjustment_get_lower(host->drag_adj_v);
		double max = gtk_adjustment_get_upper(host->drag_adj_v) -
			     gtk_adjustment_get_page_size(host->drag_adj_v);
		if (max < lower)
			max = lower;
		double val = host->drag_start_v - dy;
		if (val < lower)
			val = lower;
		if (val > max)
			val = max;
		if (fabs(val - gtk_adjustment_get_value(host->drag_adj_v)) > 0.01)
			gtk_adjustment_set_value(host->drag_adj_v, val);
	}
	if (host->drag_adj_h) {
		double lower = gtk_adjustment_get_lower(host->drag_adj_h);
		double max = gtk_adjustment_get_upper(host->drag_adj_h) -
			     gtk_adjustment_get_page_size(host->drag_adj_h);
		if (max < lower)
			max = lower;
		double val = host->drag_start_h - dx;
		if (val < lower)
			val = lower;
		if (val > max)
			val = max;
		if (fabs(val - gtk_adjustment_get_value(host->drag_adj_h)) > 0.01)
			gtk_adjustment_set_value(host->drag_adj_h, val);
	}
	double nv = host->drag_adj_v ?
		gtk_adjustment_get_value(host->drag_adj_v) : 0.0;
	double nh = host->drag_adj_h ?
		gtk_adjustment_get_value(host->drag_adj_h) : 0.0;
	gint64 now = g_get_monotonic_time();
	if (host->drag_last_time_us > 0 && now > host->drag_last_time_us) {
		double dt = (double)(now - host->drag_last_time_us) / 1e6;
		double iv = (dt > 0.0) ? (nv - host->drag_last_v) / dt : 0.0;
		double ih = (dt > 0.0) ? (nh - host->drag_last_h) / dt : 0.0;
		host->drag_vel_v = host->drag_vel_v == 0.0 ? iv :
			host->drag_vel_v * 0.5 + iv * 0.5;
		host->drag_vel_h = host->drag_vel_h == 0.0 ? ih :
			host->drag_vel_h * 0.5 + ih * 0.5;
	} else {
		host->drag_vel_v = 0.0;
		host->drag_vel_h = 0.0;
	}
	host->drag_last_time_us = now;
	host->drag_last_v = nv;
	host->drag_last_h = nh;
	return TRUE;
}

DtkOverlayHost *dtk_overlay_host_new(GtkWidget *root_widget)
{
	g_return_val_if_fail(GTK_IS_WIDGET(root_widget), NULL);
	DtkOverlayHost *host = g_new0(DtkOverlayHost, 1);
	host->root_widget = root_widget;
	host->entries = g_ptr_array_new();
	return host;
}

void dtk_overlay_host_unrealize(DtkOverlayHost *host)
{
	if (!host)
		return;
	host_clear_ghosts(host);
	if (host->tooltip_timer) {
		g_source_remove(host->tooltip_timer);
		host->tooltip_timer = 0;
	}
	set_weak_widget(&host->hover_widget, NULL);
	set_weak_widget(&host->pressed_widget, NULL);
	set_weak_widget(&host->tooltip_widget, NULL);
	set_weak_widget(&host->pointer_target, NULL);
	set_weak_widget(&host->touch_target, NULL);
	host_clear_hover_chain_internal(host);
	host->touch_sequence = NULL;
	host->touch_active = FALSE;
	host->grab_claimed = FALSE;
	host_drag_scroll_reset(host);
	if (host->tooltip_entry)
		host_remove_entry_internal(host, host->tooltip_entry);
	host_prune_dead(host);
}

static void host_dirty_full(DtkOverlayHost *host)
{
	if (!host || host->destroying || !GTK_IS_WINDOW(host->root_widget))
		return;
	GtkWindow *window = GTK_WINDOW(host->root_widget);
	GtkWindowPrivate *wp = dtk_window_get_priv(window);
	if (!wp->surface || wp->destroyed || gdk_surface_is_destroyed(wp->surface))
		return;
	GdkRectangle full = GDK_RECTANGLE_INIT(0, 0, gdk_surface_get_width(wp->surface),
					       gdk_surface_get_height(wp->surface));
	dtk_gdk_surface_add_damage(wp->surface, &full);
	wp->layout_dirty = TRUE;
	wp->needs_paint = TRUE;
	gdk_surface_request_layout(wp->surface);
	gdk_surface_queue_render(wp->surface);
}

void dtk_overlay_host_clear(DtkOverlayHost *host)
{
	if (!host || host->destroying)
		return;
	host->destroying = TRUE;
	host_clear_ghosts(host);
	if (host->tooltip_timer) {
		g_source_remove(host->tooltip_timer);
		host->tooltip_timer = 0;
	}
	set_weak_widget(&host->hover_widget, NULL);
	set_weak_widget(&host->pressed_widget, NULL);
	set_weak_widget(&host->tooltip_widget, NULL);
	set_weak_widget(&host->pointer_target, NULL);
	set_weak_widget(&host->touch_target, NULL);
	host_clear_hover_chain_internal(host);
	host->touch_sequence = NULL;
	host->touch_active = FALSE;
	host->grab_claimed = FALSE;
	host_drag_scroll_reset(host);
	host->tooltip_entry = NULL;

	GPtrArray *list = host_begin_iter(host);
	for (gint i = (gint)list->len - 1; i >= 0; i--) {
		DtkOverlayEntry *entry = g_ptr_array_index(list, (guint)i);
		if (!entry || entry->removed)
			continue;
		if (entry->kind == DTK_OVERLAY_KIND_POPOVER && entry->widget &&
		    GTK_IS_POPOVER(entry->widget)) {
			GtkPopover *popover = GTK_POPOVER(entry->widget);
			if (gtk_widget_get_visible(GTK_WIDGET(popover)))
				gtk_widget_set_visible(GTK_WIDGET(popover), FALSE);
			if (!entry->removed)
				host_remove_entry_internal(host, entry);
		} else if (entry->kind == DTK_OVERLAY_KIND_SHEET && entry->widget) {
			GtkWidget *sheet = entry->widget;
			g_object_ref(sheet);
			host_remove_entry_internal(host, entry);
			if (gtk_widget_get_parent(sheet) == host->root_widget)
				gtk_widget_unparent(sheet);
			g_object_unref(sheet);
		} else {
			host_remove_entry_internal(host, entry);
		}
	}
	host_end_iter(host, list);
	while (host->entries->len > 0) {
		DtkOverlayEntry *entry = g_ptr_array_index(host->entries, 0);
		g_ptr_array_remove_index(host->entries, 0);
		entry_free(entry);
	}
	host->tooltip_entry = NULL;
	host->destroying = FALSE;
}

void dtk_overlay_host_free(DtkOverlayHost *host)
{
	if (!host)
		return;
	if (host->entries && host->entries->len > 0)
		dtk_overlay_host_clear(host);
	host_clear_ghosts(host);
	if (host->tooltip_timer) {
		g_source_remove(host->tooltip_timer);
		host->tooltip_timer = 0;
	}
	set_weak_widget(&host->hover_widget, NULL);
	set_weak_widget(&host->pressed_widget, NULL);
	set_weak_widget(&host->tooltip_widget, NULL);
	set_weak_widget(&host->pointer_target, NULL);
	set_weak_widget(&host->touch_target, NULL);
	host_clear_hover_chain_internal(host);
	while (host->dead_entries) {
		DtkOverlayEntry *entry = host->dead_entries->data;
		host->dead_entries = g_list_delete_link(host->dead_entries, host->dead_entries);
		entry_free(entry);
	}
	if (host->entries)
		g_ptr_array_free(host->entries, TRUE);
	g_free(host);
}

GtkWidget *dtk_overlay_host_get_root(DtkOverlayHost *host)
{
	return host ? host->root_widget : NULL;
}

DtkOverlayEntry *dtk_overlay_host_add(DtkOverlayHost *host, DtkOverlayKind kind,
				      GtkWidget *widget, int layer, guint flags)
{
	g_return_val_if_fail(host != NULL, NULL);
	for (guint i = 0; i < host->entries->len; i++) {
		DtkOverlayEntry *entry = g_ptr_array_index(host->entries, i);
		if (!entry->removed && entry->kind == kind && entry->widget == widget &&
		    widget != NULL) {
			entry->layer = layer;
			entry->flags = flags;
			return entry;
		}
	}
	DtkOverlayEntry *entry = g_new0(DtkOverlayEntry, 1);
	entry->host = host;
	entry->kind = kind;
	entry->widget = widget;
	entry->layer = layer;
	entry->order = host->next_order++;
	entry->flags = flags;
	g_ptr_array_add(host->entries, entry);
	host_prune_dead(host);
	return entry;
}

void dtk_overlay_host_remove_entry(DtkOverlayHost *host, DtkOverlayEntry *entry)
{
	host_remove_entry_internal(host, entry);
	host_prune_dead(host);
}

void dtk_overlay_host_remove(DtkOverlayHost *host, GtkWidget *widget)
{
	if (!host || !widget)
		return;
	for (guint i = 0; i < host->entries->len; i++) {
		DtkOverlayEntry *entry = g_ptr_array_index(host->entries, i);
		if (entry && entry->widget == widget) {
			host_remove_entry_internal(host, entry);
			break;
		}
	}
	host_prune_dead(host);
}

DtkOverlayEntry *dtk_overlay_host_find(DtkOverlayHost *host, GtkWidget *widget)
{
	if (!host || !widget)
		return NULL;
	for (guint i = 0; i < host->entries->len; i++) {
		DtkOverlayEntry *entry = g_ptr_array_index(host->entries, i);
		if (entry && !entry->removed && entry->widget == widget)
			return entry;
	}
	return NULL;
}

gboolean dtk_overlay_host_contains(DtkOverlayHost *host, GtkWidget *widget)
{
	return dtk_overlay_host_find(host, widget) != NULL;
}

guint dtk_overlay_host_get_n_entries(DtkOverlayHost *host)
{
	guint n = 0;
	if (!host)
		return 0;
	for (guint i = 0; i < host->entries->len; i++) {
		DtkOverlayEntry *entry = g_ptr_array_index(host->entries, i);
		if (entry && !entry->removed)
			n++;
	}
	return n;
}

DtkOverlayEntry *dtk_overlay_host_get_entry(DtkOverlayHost *host, guint index)
{
	if (!host)
		return NULL;
	GPtrArray *list = host_begin_iter(host);
	DtkOverlayEntry *entry = index < list->len ? g_ptr_array_index(list, index) : NULL;
	host_end_iter(host, list);
	return entry;
}

DtkOverlayEntry *dtk_overlay_host_find_by_kind(DtkOverlayHost *host, DtkOverlayKind kind,
					       guint index)
{
	if (!host)
		return NULL;
	GPtrArray *list = host_begin_iter(host);
	DtkOverlayEntry *found = NULL;
	guint seen = 0;
	for (guint i = 0; i < list->len; i++) {
		DtkOverlayEntry *entry = g_ptr_array_index(list, i);
		if (entry->kind != kind)
			continue;
		if (seen == index) {
			found = entry;
			break;
		}
		seen++;
	}
	host_end_iter(host, list);
	return found;
}

int dtk_overlay_entry_get_layer(DtkOverlayEntry *entry)
{
	return entry ? entry->layer : 0;
}

guint dtk_overlay_entry_get_flags(DtkOverlayEntry *entry)
{
	return entry ? entry->flags : 0;
}

DtkOverlayKind dtk_overlay_entry_get_kind(DtkOverlayEntry *entry)
{
	return entry ? entry->kind : DTK_OVERLAY_KIND_CUSTOM;
}

GtkWidget *dtk_overlay_entry_get_widget(DtkOverlayEntry *entry)
{
	return entry ? entry->widget : NULL;
}

void dtk_overlay_entry_save_focus(DtkOverlayEntry *entry)
{
	if (!entry || !entry->host || !entry->host->root_widget)
		return;
	if (entry->saved_focus) {
		g_object_remove_weak_pointer(G_OBJECT(entry->saved_focus),
					     (gpointer *)&entry->saved_focus);
		entry->saved_focus = NULL;
	}
	if (!GTK_IS_ROOT(entry->host->root_widget))
		return;
	GtkWidget *focus = gtk_root_get_focus(GTK_ROOT(entry->host->root_widget));
	if (focus && focus != entry->widget) {
		entry->saved_focus = focus;
		g_object_add_weak_pointer(G_OBJECT(focus), (gpointer *)&entry->saved_focus);
	}
}

void dtk_overlay_entry_restore_focus(DtkOverlayEntry *entry)
{
	if (!entry || !entry->host)
		return;
	GtkWidget *saved = entry->saved_focus;
	if (saved) {
		g_object_remove_weak_pointer(G_OBJECT(saved), (gpointer *)&entry->saved_focus);
		entry->saved_focus = NULL;
	}
	if (!entry->host->root_widget || !GTK_IS_ROOT(entry->host->root_widget))
		return;
	GtkWidget *root = entry->host->root_widget;
	GtkWidget *focus = gtk_root_get_focus(GTK_ROOT(root));
	gboolean focus_inside = FALSE;
	for (GtkWidget *w = focus; w; w = gtk_widget_get_parent(w)) {
		if (w == entry->widget) {
			focus_inside = TRUE;
			break;
		}
	}
	if (!focus_inside && focus)
		return;
	GtkWidget *target = saved;
	if (!target && entry->widget)
		target = gtk_widget_get_parent(entry->widget);
	if (target && gtk_widget_get_visible(target))
		gtk_root_set_focus(GTK_ROOT(root), target);
	else
		gtk_root_set_focus(GTK_ROOT(root), NULL);
}

/* ------------------------------------------------------------------ */
/* Sheets                                                              */
/* ------------------------------------------------------------------ */

typedef struct {
	DtkSheetKeyHandler handler;
	gpointer data;
	GDestroyNotify destroy;
} DtkSheetKeyData;

static void sheet_key_data_free(gpointer data)
{
	DtkSheetKeyData *info = data;
	if (!info)
		return;
	if (info->destroy)
		info->destroy(info->data);
	g_free(info);
}

void dtk_overlay_host_set_sheet_key_handler(GtkWidget *sheet, DtkSheetKeyHandler handler,
					    gpointer data, GDestroyNotify destroy)
{
	g_return_if_fail(GTK_IS_WIDGET(sheet));
	if (!handler) {
		g_object_set_qdata_full(G_OBJECT(sheet),
					g_quark_from_static_string("dtk-window-sheet-key"),
					NULL, NULL);
		return;
	}
	DtkSheetKeyData *info = g_new0(DtkSheetKeyData, 1);
	info->handler = handler;
	info->data = data;
	info->destroy = destroy;
	g_object_set_qdata_full(G_OBJECT(sheet),
				g_quark_from_static_string("dtk-window-sheet-key"), info,
				sheet_key_data_free);
}

static gboolean entry_is_active_sheet(DtkOverlayHost *host, DtkOverlayEntry *entry)
{
	if (!entry || entry->removed || entry->kind != DTK_OVERLAY_KIND_SHEET ||
	    !entry->widget)
		return FALSE;
	return gtk_widget_get_visible(entry->widget) &&
	       gtk_widget_get_parent(entry->widget) == host->root_widget;
}

void dtk_overlay_host_present_sheet(DtkOverlayHost *host, GtkWidget *sheet)
{
	g_return_if_fail(host != NULL);
	g_return_if_fail(GTK_IS_WIDGET(sheet));
	GtkWidget *root = host->root_widget;
	if (gtk_widget_get_parent(sheet) == root) {
		if (!dtk_overlay_host_contains(host, sheet))
			dtk_overlay_host_add(host, DTK_OVERLAY_KIND_SHEET, sheet,
					     DTK_OVERLAY_LAYER_SHEET,
					     DTK_OVERLAY_ENTRY_MODAL);
		return;
	}
	if (gtk_widget_get_parent(sheet) != NULL) {
		g_warning("dtk_window_present_sheet: sheet already has a parent");
		return;
	}
	dtk_widget_set_overlay_instance(sheet, TRUE);
	gtk_widget_set_parent(sheet, root);
	dtk_overlay_host_add(host, DTK_OVERLAY_KIND_SHEET, sheet, DTK_OVERLAY_LAYER_SHEET,
			     DTK_OVERLAY_ENTRY_MODAL);
	gtk_widget_set_visible(sheet, TRUE);
	if (gtk_widget_get_realized(root)) {
		if (!gtk_widget_get_realized(sheet))
			gtk_widget_realize(sheet);
		if (gtk_widget_get_mapped(root) && !gtk_widget_get_mapped(sheet))
			gtk_widget_map(sheet);
	}
	host_dirty_full(host);
}

void dtk_overlay_host_dismiss_sheet(DtkOverlayHost *host, GtkWidget *sheet)
{
	g_return_if_fail(host != NULL);
	g_return_if_fail(GTK_IS_WIDGET(sheet));
	DtkOverlayEntry *entry = dtk_overlay_host_find(host, sheet);
	if (!entry || entry->kind != DTK_OVERLAY_KIND_SHEET)
		return;
	host_remove_entry_internal(host, entry);
	if (gtk_widget_get_parent(sheet) == host->root_widget) {
		g_object_ref(sheet);
		gtk_widget_unparent(sheet);
		g_object_unref(sheet);
	}
	host_prune_dead(host);
	host_dirty_full(host);
}

void dtk_overlay_host_sheet_unparented(DtkOverlayHost *host, GtkWidget *sheet)
{
	if (!host || !sheet)
		return;
	DtkOverlayEntry *entry = dtk_overlay_host_find(host, sheet);
	if (!entry || entry->kind != DTK_OVERLAY_KIND_SHEET)
		return;
	host_remove_entry_internal(host, entry);
	host_prune_dead(host);
	host_dirty_full(host);
}

/* ------------------------------------------------------------------ */
/* Layout / snapshot                                                   */
/* ------------------------------------------------------------------ */

void dtk_overlay_host_layout(DtkOverlayHost *host, int width, int height)
{
	if (!host || host->destroying)
		return;
	GtkWindow *window = GTK_IS_WINDOW(host->root_widget) ? GTK_WINDOW(host->root_widget) : NULL;
	GtkWindowPrivate *wp = window ? dtk_window_get_priv(window) : NULL;
	gboolean had_sheet = FALSE;
	GPtrArray *list = host_begin_iter(host);
	for (guint i = 0; i < list->len; i++) {
		DtkOverlayEntry *entry = g_ptr_array_index(list, i);
		if (!entry || entry->removed)
			continue;
		if (entry->kind == DTK_OVERLAY_KIND_SHEET) {
			GtkWidget *sheet = entry->widget;
			if (!sheet || gtk_widget_get_parent(sheet) != host->root_widget)
				continue;
			if (gtk_widget_get_realized(host->root_widget)) {
				if (!gtk_widget_get_realized(sheet))
					gtk_widget_realize(sheet);
				if (gtk_widget_get_mapped(host->root_widget) &&
				    !gtk_widget_get_mapped(sheet) &&
				    gtk_widget_get_visible(sheet))
					gtk_widget_map(sheet);
			}
			GtkAllocation salloc = GDK_RECTANGLE_INIT(0, 0, width, height);
			gtk_widget_size_allocate(sheet, &salloc, -1);
			had_sheet = TRUE;
		} else if (entry->kind == DTK_OVERLAY_KIND_POPOVER && entry->widget &&
			   GTK_IS_POPOVER(entry->widget) && window) {
			if (!entry->removed)
				dtk_popover_layout(GTK_POPOVER(entry->widget), window);
		}
	}
	host_end_iter(host, list);
	if (had_sheet && wp && wp->surface && !wp->destroyed &&
	    !gdk_surface_is_destroyed(wp->surface)) {
		int rox = 0, roy = 0;
		dtk_widget_get_root_offset(host->root_widget, &rox, &roy);
		GdkRectangle full = GDK_RECTANGLE_INIT(rox, roy, width, height);
		dtk_gdk_surface_add_damage(wp->surface, &full);
		wp->needs_paint = TRUE;
	}
}

static void host_snapshot_tooltip(DtkOverlayHost *host, GtkSnapshot *snapshot)
{
	GtkWidget *target = host->tooltip_widget;
	if (!target || !gtk_widget_get_visible(target) || !gtk_widget_get_has_tooltip(target))
		return;
	const char *text = gtk_widget_get_tooltip_text(target);
	if (!text)
		text = gtk_widget_get_tooltip_markup(target);
	GtkTooltip query = { 0 };
	int tx = 0, ty = 0;
	dtk_widget_get_root_offset(target, &tx, &ty);
	int lx = (int)host->tooltip_x - tx;
	int ly = (int)host->tooltip_y - ty;
	gboolean handled = FALSE;
	g_signal_emit_by_name(target, "query-tooltip", lx, ly, FALSE, &query, &handled);
	if (handled) {
		if (query.text && *query.text)
			text = query.text;
		else if (query.markup && *query.markup)
			text = query.markup;
	}
	if (!text || !*text) {
		g_free(query.text);
		g_free(query.markup);
		return;
	}
	int tw = 0, th = 0;
	dtk_widget_measure_text(target, text, &tw, &th);
	float bw = (float)tw + 14.0f;
	float bh = (float)th + 10.0f;
	int rox = 0, roy = 0;
	dtk_widget_get_root_offset(host->root_widget, &rox, &roy);
	float x = (float)host->tooltip_x + 14.0f;
	float y = (float)host->tooltip_y + 20.0f;
	float sw = (float)(rox + gtk_widget_get_width(host->root_widget));
	float sh = (float)(roy + gtk_widget_get_height(host->root_widget));
	if (x + bw > sw - 4.0f)
		x = sw - bw - 4.0f;
	if (y + bh > sh - 4.0f)
		y = sh - bh - 4.0f;
	if (x < (float)rox + 4.0f)
		x = (float)rox + 4.0f;
	if (y < (float)roy + 4.0f)
		y = (float)roy + 4.0f;
	dtk_wx_draw_rounded(snapshot, x, y, bw, bh, 5.0f, 0xff555555u);
	dtk_wx_draw_rounded(snapshot, x + 1.0f, y + 1.0f, bw - 2.0f, bh - 2.0f, 4.0f,
			    0xff1e1e1eu);
	GdkRGBA fg = { 1.0f, 1.0f, 1.0f, 1.0f };
	dtk_widget_append_text(target, snapshot, text, &fg, x + 7.0f, y + 5.0f);
	g_free(query.text);
	g_free(query.markup);
}

void dtk_overlay_host_snapshot(DtkOverlayHost *host, GtkSnapshot *snapshot)
{
	if (!host || !snapshot || host->destroying)
		return;
	GPtrArray *list = host_begin_iter(host);
	for (guint i = 0; i < list->len; i++) {
		DtkOverlayEntry *entry = g_ptr_array_index(list, i);
		if (!entry || entry->removed)
			continue;
		switch (entry->kind) {
		case DTK_OVERLAY_KIND_SHEET: {
			if (entry->widget && gtk_widget_get_visible(entry->widget) &&
			    gtk_widget_get_parent(entry->widget) == host->root_widget) {
				int rox = 0, roy = 0;
				dtk_widget_get_root_offset(host->root_widget, &rox, &roy);
				gtk_snapshot_save(snapshot);
				gtk_snapshot_translate(snapshot,
						       &GRAPHENE_POINT_INIT((float)rox,
									    (float)roy));
				gtk_widget_snapshot_child(host->root_widget, entry->widget,
							  snapshot);
				gtk_snapshot_restore(snapshot);
			}
			break;
		}
		case DTK_OVERLAY_KIND_POPOVER:
			if (entry->widget && GTK_IS_POPOVER(entry->widget) &&
			    dtk_popover_is_popped(GTK_POPOVER(entry->widget)) &&
			    gtk_widget_get_visible(entry->widget))
				dtk_popover_snapshot(GTK_POPOVER(entry->widget), snapshot);
			break;
		case DTK_OVERLAY_KIND_TOOLTIP:
			host_snapshot_tooltip(host, snapshot);
			break;
		case DTK_OVERLAY_KIND_CUSTOM: {
			if (entry->widget && gtk_widget_get_visible(entry->widget) &&
			    gtk_widget_get_parent(entry->widget) == host->root_widget) {
				int rox = 0, roy = 0;
				dtk_widget_get_root_offset(host->root_widget, &rox, &roy);
				gtk_snapshot_save(snapshot);
				gtk_snapshot_translate(snapshot,
						       &GRAPHENE_POINT_INIT((float)rox,
									    (float)roy));
				gtk_widget_snapshot_child(host->root_widget, entry->widget,
							  snapshot);
				gtk_snapshot_restore(snapshot);
			}
			break;
		}
		default:
			break;
		}
	}
	host_snapshot_ghosts(host, snapshot);
	host_end_iter(host, list);
}

/* ------------------------------------------------------------------ */
/* Picking / keyboard                                                  */
/* ------------------------------------------------------------------ */

static GtkPopover *host_popover_at(DtkOverlayHost *host, double x, double y)
{
	GPtrArray *list = host_begin_iter(host);
	GtkPopover *found = NULL;
	for (gint i = (gint)list->len - 1; i >= 0; i--) {
		DtkOverlayEntry *entry = g_ptr_array_index(list, (guint)i);
		if (!entry || entry->removed || entry->kind != DTK_OVERLAY_KIND_POPOVER ||
		    !entry->widget || !GTK_IS_POPOVER(entry->widget))
			continue;
		GtkPopover *popover = GTK_POPOVER(entry->widget);
		if (!dtk_popover_is_popped(popover))
			continue;
		GdkRectangle r;
		if (!dtk_popover_get_root_bounds(popover, &r))
			continue;
		if (x >= (double)r.x && y >= (double)r.y && x < (double)(r.x + r.width) &&
		    y < (double)(r.y + r.height)) {
			found = popover;
			break;
		}
	}
	host_end_iter(host, list);
	return found;
}

static gboolean host_has_visible_autohide_popover(DtkOverlayHost *host)
{
	GPtrArray *list = host_begin_iter(host);
	gboolean found = FALSE;
	for (guint i = 0; i < list->len; i++) {
		DtkOverlayEntry *entry = g_ptr_array_index(list, i);
		if (!entry || entry->removed || entry->kind != DTK_OVERLAY_KIND_POPOVER ||
		    !entry->widget || !GTK_IS_POPOVER(entry->widget))
			continue;
		if (dtk_popover_is_popped(GTK_POPOVER(entry->widget)) &&
		    dtk_popover_is_autohide(GTK_POPOVER(entry->widget))) {
			found = TRUE;
			break;
		}
	}
	host_end_iter(host, list);
	return found;
}

static void host_dismiss_autohide_popovers(DtkOverlayHost *host)
{
	GPtrArray *list = host_begin_iter(host);
	for (gint i = (gint)list->len - 1; i >= 0; i--) {
		DtkOverlayEntry *entry = g_ptr_array_index(list, (guint)i);
		if (!entry || entry->removed || entry->kind != DTK_OVERLAY_KIND_POPOVER ||
		    !entry->widget || !GTK_IS_POPOVER(entry->widget))
			continue;
		GtkPopover *popover = GTK_POPOVER(entry->widget);
		if (!entry->removed && dtk_popover_is_autohide(popover))
			gtk_popover_popdown(popover);
	}
	host_end_iter(host, list);
}

GtkWidget *dtk_overlay_host_pick(DtkOverlayHost *host, double x, double y, GtkPickFlags flags,
				 gboolean *blocked)
{
	if (blocked)
		*blocked = FALSE;
	if (!host || host->destroying)
		return NULL;
	GPtrArray *list = host_begin_iter(host);
	/* Popovers are above sheets and capture input inside their bounds. */
	for (gint i = (gint)list->len - 1; i >= 0; i--) {
		DtkOverlayEntry *entry = g_ptr_array_index(list, (guint)i);
		if (!entry || entry->removed || entry->kind != DTK_OVERLAY_KIND_POPOVER ||
		    !entry->widget || !GTK_IS_POPOVER(entry->widget))
			continue;
		GtkPopover *popover = GTK_POPOVER(entry->widget);
		if (!dtk_popover_is_popped(popover))
			continue;
		GdkRectangle r;
		if (!dtk_popover_get_root_bounds(popover, &r))
			continue;
		if (x >= (double)r.x && y >= (double)r.y && x < (double)(r.x + r.width) &&
		    y < (double)(r.y + r.height)) {
			GtkWidget *res = gtk_widget_pick(GTK_WIDGET(popover), x - r.x,
							 y - r.y, flags);
			host_end_iter(host, list);
			return res;
		}
	}
	int rox = 0, roy = 0;
	dtk_widget_get_root_offset(host->root_widget, &rox, &roy);
	double lx = x - (double)rox;
	double ly = y - (double)roy;
	/* Modal sheets sit above the main content and capture input. */
	for (gint i = (gint)list->len - 1; i >= 0; i--) {
		DtkOverlayEntry *entry = g_ptr_array_index(list, (guint)i);
		if (!entry || !entry_is_active_sheet(host, entry))
			continue;
		if (blocked)
			*blocked = TRUE;
		GtkWidget *res = gtk_widget_pick(entry->widget, lx, ly, flags);
		host_end_iter(host, list);
		return res;
	}
	if (host_has_visible_autohide_popover(host)) {
		if (blocked)
			*blocked = TRUE;
		host_end_iter(host, list);
		return NULL;
	}
	host_end_iter(host, list);
	return gtk_widget_pick(host->root_widget, lx, ly, flags);
}

static gboolean host_focus_inside_widget(DtkOverlayHost *host, GtkWidget *widget)
{
	if (!host || !host->root_widget || !GTK_IS_ROOT(host->root_widget))
		return FALSE;
	GtkWidget *focus = gtk_root_get_focus(GTK_ROOT(host->root_widget));
	for (GtkWidget *w = focus; w; w = gtk_widget_get_parent(w)) {
		if (w == widget)
			return TRUE;
	}
	return FALSE;
}

gboolean dtk_overlay_host_handle_key(DtkOverlayHost *host, GdkEvent *event)
{
	if (!host || !event)
		return FALSE;
	GdkEventType type = gdk_event_get_event_type(event);
	if (type != GDK_KEY_PRESS)
		return FALSE;
	guint keyval = gdk_key_event_get_keyval(event);
	GPtrArray *list = host_begin_iter(host);
	GtkPopover *topmost = NULL;
	for (gint i = (gint)list->len - 1; i >= 0; i--) {
		DtkOverlayEntry *entry = g_ptr_array_index(list, (guint)i);
		if (!entry || entry->removed || entry->kind != DTK_OVERLAY_KIND_POPOVER ||
		    !entry->widget || !GTK_IS_POPOVER(entry->widget))
			continue;
		GtkPopover *popover = GTK_POPOVER(entry->widget);
		if (dtk_popover_is_popped(popover) && gtk_widget_get_visible(entry->widget)) {
			topmost = popover;
			break;
		}
	}
	if (topmost) {
		if (keyval == GDK_KEY_Escape) {
			gtk_popover_popdown(topmost);
			host_end_iter(host, list);
			return TRUE;
		}
		if (keyval == GDK_KEY_Tab || keyval == GDK_KEY_ISO_Left_Tab) {
			if (!host_focus_inside_widget(host, GTK_WIDGET(topmost)) &&
			    !dtk_popover_is_autohide(topmost)) {
				host_end_iter(host, list);
				return FALSE;
			}
			gboolean backward = keyval == GDK_KEY_ISO_Left_Tab ||
					    (gdk_event_get_modifier_state(event) &
					     GDK_SHIFT_MASK) != 0;
			gboolean handled = dtk_popover_cycle_focus(topmost, backward);
			host_end_iter(host, list);
			return handled;
		}
	}
	/* Topmost visible sheet gets its registered key handler. */
	for (gint i = (gint)list->len - 1; i >= 0; i--) {
		DtkOverlayEntry *entry = g_ptr_array_index(list, (guint)i);
		if (!entry_is_active_sheet(host, entry))
			continue;
		DtkSheetKeyData *info =
			g_object_get_qdata(G_OBJECT(entry->widget),
					   g_quark_from_static_string("dtk-window-sheet-key"));
		gboolean handled = info && info->handler ?
					   info->handler(entry->widget, event, info->data) :
					   FALSE;
		host_end_iter(host, list);
		return handled;
	}
	host_end_iter(host, list);
	return FALSE;
}

/* ------------------------------------------------------------------ */
/* Pointer input                                                       */
/* ------------------------------------------------------------------ */

static void host_local_coords(GtkWidget *widget, double wx, double wy, double *lx, double *ly)
{
	int ox = 0, oy = 0;
	dtk_widget_get_root_offset(widget, &ox, &oy);
	*lx = wx - (double)ox;
	*ly = wy - (double)oy;
}

static void host_update_pressed(DtkOverlayHost *host, double x, double y)
{
	GtkWidget *w = host->pressed_widget;
	if (!w)
		return;
	double lx = 0, ly = 0;
	host_local_coords(w, x, y, &lx, &ly);
	gboolean inside = gtk_widget_contains(w, lx, ly) && gtk_widget_is_sensitive(w);
	gboolean active = (gtk_widget_get_state_flags(w) & GTK_STATE_FLAG_ACTIVE) != 0;
	if (inside == active)
		return;
	gtk_widget_set_state_flags(w, GTK_STATE_FLAG_ACTIVE, !inside);
	gtk_widget_queue_draw(w);
}

void dtk_overlay_host_update_hover_ex(DtkOverlayHost *host, double x, double y, GtkWidget *skip)
{
	if (!host || host->destroying || !host->root_widget)
		return;
	GtkWidget *root = host->root_widget;
	GtkWidget *target = dtk_overlay_host_pick(host, x, y, GTK_PICK_DEFAULT, NULL);
	GtkWidget *owner = NULL;
	for (GtkWidget *w = target; w && w != root; w = gtk_widget_get_parent(w)) {
		if (w == skip) {
			owner = w;
			break;
		}
		double lx = 0, ly = 0;
		host_local_coords(w, x, y, &lx, &ly);
		GtkWidgetClass *klass = GTK_WIDGET_GET_CLASS(w);
		if (klass->pointer_motion && klass->pointer_motion(w, lx, ly)) {
			owner = w;
			break;
		}
	}
	host->tooltip_x = x;
	host->tooltip_y = y;
	if (owner == host->hover_widget) {
		if (host->tooltip_widget)
			gtk_widget_queue_draw(root);
		return;
	}
	if (host->hover_widget) {
		GtkWidget *old = host->hover_widget;
		set_weak_widget(&host->hover_widget, NULL);
		gtk_widget_unset_state_flags(old, GTK_STATE_FLAG_PRELIGHT);
		gtk_widget_queue_draw(old);
	}
	set_weak_widget(&host->hover_widget, owner);
	if (owner) {
		gtk_widget_set_state_flags(owner, GTK_STATE_FLAG_PRELIGHT, FALSE);
		gtk_widget_queue_draw(owner);
	}
	dtk_overlay_host_schedule_tooltip_internal(host);
	dtk_overlay_host_refresh_cursor(host);
}

void dtk_overlay_host_update_hover(DtkOverlayHost *host, double x, double y)
{
	dtk_overlay_host_update_hover_ex(host, x, y, NULL);
}

void dtk_overlay_host_gesture_claimed(DtkOverlayHost *host)
{
	if (!host || host->destroying)
		return;
	host->grab_claimed = TRUE;
	GtkWidget *w = host->pressed_widget;
	if (!w)
		return;
	set_weak_widget(&host->pressed_widget, NULL);
	g_object_ref(w);
	GtkWidgetClass *klass = GTK_WIDGET_GET_CLASS(w);
	if (klass->pointer_cancel)
		klass->pointer_cancel(w);
	gtk_widget_unset_state_flags(w, GTK_STATE_FLAG_ACTIVE);
	gtk_widget_queue_draw(w);
	g_object_unref(w);
}

void dtk_overlay_host_pointer_press_event(DtkOverlayHost *host, GdkEvent *event, double x, double y)
{
	if (!host || host->destroying || !host->root_widget)
		return;
	GtkWidget *root = host->root_widget;
	if (!host_popover_at(host, x, y)) {
		if (host_has_visible_autohide_popover(host)) {
			host_dismiss_autohide_popovers(host);
			return;
		}
	}
	gboolean blocked = FALSE;
	GtkWidget *target = dtk_overlay_host_pick(host, x, y, GTK_PICK_DEFAULT, &blocked);
	if (!target)
		return;
	GdkEventType type = event ? gdk_event_get_event_type(event) : GDK_BUTTON_PRESS;
	gboolean is_touch = type == GDK_TOUCH_BEGIN;
	if (is_touch) {
		set_weak_widget(&host->touch_target, target);
		host->touch_sequence = event ? gdk_event_get_event_sequence(event) : NULL;
		host->touch_active = TRUE;
		host_drag_scroll_begin(host, target, x, y);
	} else {
		set_weak_widget(&host->pointer_target, target);
	}
	host->grab_claimed = FALSE;

	gboolean consumed = FALSE;
	if (event)
		consumed = dtk_widget_dispatch_controllers_phase(target, event, x, y,
								  GTK_PHASE_CAPTURE);
	if (!consumed) {
		GList *chain = dtk_event_build_widget_chain(target);
		for (GList *l = g_list_last(chain); l; l = l->prev) {
			GtkWidget *w = l->data;
			GtkWidgetClass *klass = GTK_WIDGET_GET_CLASS(w);
			if (!klass->pointer_press_pre)
				continue;
			double lx = 0, ly = 0;
			host_local_coords(w, x, y, &lx, &ly);
			if (klass->pointer_press_pre(w, lx, ly)) {
				consumed = TRUE;
				break;
			}
		}
		g_list_free(chain);
	}
	if (!consumed && event) {
		consumed = dtk_widget_dispatch_controllers_phase(target, event, x, y,
								  GTK_PHASE_TARGET);
		if (!consumed)
			consumed = dtk_widget_dispatch_controllers_phase(target, event, x, y,
									  GTK_PHASE_BUBBLE);
	}
	if (consumed) {
	 (void)root;
		return;
	}
	guint press_button = event ? gdk_button_event_get_button(event) : 0;
	gboolean primary_press = press_button == 0 || press_button == GDK_BUTTON_PRIMARY;
	for (GtkWidget *w = target; w; w = gtk_widget_get_parent(w)) {
		double lx = 0, ly = 0;
		host_local_coords(w, x, y, &lx, &ly);
		GtkWidgetClass *klass = GTK_WIDGET_GET_CLASS(w);
		g_object_ref(w);
		gboolean handled = FALSE;
		if (klass->pointer_press_event)
			handled = klass->pointer_press_event(w, event, lx, ly);
		else if (primary_press && klass->pointer_press)
			handled = klass->pointer_press(w, lx, ly);
		if (handled) {
			if (!host->destroying && host->root_widget) {
				set_weak_widget(&host->pressed_widget, w);
				if (!(gtk_widget_get_state_flags(w) & GTK_STATE_FLAG_ACTIVE)) {
					gtk_widget_set_state_flags(w, GTK_STATE_FLAG_ACTIVE, FALSE);
					gtk_widget_queue_draw(w);
				}
			}
			g_object_unref(w);
			return;
		}
		g_object_unref(w);
		if (w == root)
			break;
	}
}

void dtk_overlay_host_pointer_motion_event(DtkOverlayHost *host, GdkEvent *event, double x,
					   double y)
{
	if (!host || host->destroying)
		return;
	GdkEventType type = event ? gdk_event_get_event_type(event) : GDK_MOTION_NOTIFY;
	gboolean is_touch_motion = type == GDK_TOUCH_UPDATE;
	if (is_touch_motion && host_drag_scroll_update(host, x, y) &&
	    host->touch_drag_active)
		return;
	GtkWidget *grab = is_touch_motion ? host->touch_target : host->pointer_target;
	gboolean consumed = FALSE;
	if (event) {
		GtkWidget *target = grab;
		gboolean pinned = FALSE;
		if (!target) {
			target = dtk_overlay_host_pick(host, x, y, GTK_PICK_DEFAULT, NULL);
		} else {
			g_object_ref(target);
			pinned = TRUE;
		}
		if (target) {
			consumed = dtk_widget_dispatch_controllers(target, event, x, y);
			if (pinned)
				g_object_unref(target);
		}
		if (host->destroying)
			return;
	}
	if (!is_touch_motion && type != GDK_LEAVE_NOTIFY) {
		GtkWidget *hover_target =
			dtk_overlay_host_pick(host, x, y, GTK_PICK_DEFAULT, NULL);
		GList *new_chain = hover_target ? dtk_event_build_widget_chain(hover_target) : NULL;
		host_pointer_crossing(host, new_chain, event, x, y);
		g_list_free(new_chain);
	}
	GtkWidget *pressed = host->pressed_widget;
	GtkWidget *skip = NULL;
	if (pressed && !consumed) {
		GtkWidgetClass *klass = GTK_WIDGET_GET_CLASS(pressed);
		g_object_ref(pressed);
		if (klass->pointer_motion_event || klass->pointer_motion) {
			double lx = 0, ly = 0;
			host_local_coords(pressed, x, y, &lx, &ly);
			skip = pressed;
			if (klass->pointer_motion_event)
				klass->pointer_motion_event(pressed, event, lx, ly);
			else
				klass->pointer_motion(pressed, lx, ly);
		}
		if (host->destroying || host->pressed_widget != pressed) {
			g_object_unref(pressed);
			return;
		}
		g_object_unref(pressed);
	}
	if (!consumed)
		dtk_overlay_host_update_hover_ex(host, x, y, skip);
	host_update_pressed(host, x, y);
}

void dtk_overlay_host_pointer_hover_event(DtkOverlayHost *host, GdkEvent *event, double x,
					  double y)
{
	if (!host || host->destroying)
		return;
	GdkEventType type = event ? gdk_event_get_event_type(event) : GDK_ENTER_NOTIFY;
	GtkWidget *hover_target = NULL;
	if (type != GDK_LEAVE_NOTIFY && x >= 0.0 && y >= 0.0)
		hover_target = dtk_overlay_host_pick(host, x, y, GTK_PICK_DEFAULT, NULL);
	GList *new_chain = hover_target ? dtk_event_build_widget_chain(hover_target) : NULL;
	host_pointer_crossing(host, new_chain, event, x, y);
	g_list_free(new_chain);
	if (type == GDK_LEAVE_NOTIFY)
		dtk_overlay_host_update_hover(host, -1.0, -1.0);
	else
		dtk_overlay_host_update_hover(host, x, y);
}

void dtk_overlay_host_pointer_release_event(DtkOverlayHost *host, GdkEvent *event, double x,
					    double y)
{
	if (!host || host->destroying)
		return;
	GdkEventType type = event ? gdk_event_get_event_type(event) : GDK_BUTTON_RELEASE;
	gboolean is_touch = type == GDK_TOUCH_END || type == GDK_TOUCH_CANCEL;
	if (is_touch && host->touch_drag_active) {
		GtkWidget *pressed = host->pressed_widget;
		if (pressed) {
			set_weak_widget(&host->pressed_widget, NULL);
			g_object_ref(pressed);
			gtk_widget_unset_state_flags(pressed, GTK_STATE_FLAG_ACTIVE);
			gtk_widget_queue_draw(pressed);
			g_object_unref(pressed);
		}
		gint64 now = g_get_monotonic_time();
		if (host->drag_sw && host->drag_last_time_us > 0 &&
		    now - host->drag_last_time_us < 180000) {
			double vx = fabs(host->drag_vel_h) >= 40.0 ?
				host->drag_vel_h : 0.0;
			double vy = fabs(host->drag_vel_v) >= 40.0 ?
				host->drag_vel_v : 0.0;
			if (vx != 0.0 || vy != 0.0)
				dtk_scrolled_window_start_kinetic(host->drag_sw, vx, vy);
		}
		host->touch_active = FALSE;
		host->touch_sequence = NULL;
		set_weak_widget(&host->touch_target, NULL);
		host_drag_scroll_reset(host);
		return;
	}
	if (is_touch)
		host_drag_scroll_reset(host);
	GtkWidget *grab = is_touch ? host->touch_target : host->pointer_target;
	gboolean consumed = FALSE;
	if (event) {
		GtkWidget *target = grab;
		gboolean pinned = FALSE;
		if (!target) {
			target = dtk_overlay_host_pick(host, x, y, GTK_PICK_DEFAULT, NULL);
		} else if (GTK_IS_WIDGET(target)) {
			g_object_ref(target);
			pinned = TRUE;
		}
		if (target && GTK_IS_WIDGET(target)) {
			consumed = dtk_widget_dispatch_controllers(target, event, x, y);
			if (pinned)
				g_object_unref(target);
		}
		if (host->destroying)
			return;
	}
	if (is_touch) {
		host->touch_active = FALSE;
		host->touch_sequence = NULL;
		set_weak_widget(&host->touch_target, NULL);
	} else {
		set_weak_widget(&host->pointer_target, NULL);
	}
	GtkWidget *w = host->pressed_widget;
	if (w) {
		set_weak_widget(&host->pressed_widget, NULL);
		g_object_ref(w);
		gtk_widget_unset_state_flags(w, GTK_STATE_FLAG_ACTIVE);
		double lx = 0, ly = 0;
		host_local_coords(w, x, y, &lx, &ly);
		if (!consumed && !host->grab_claimed && gtk_widget_is_sensitive(w)) {
			GtkWidgetClass *klass = GTK_WIDGET_GET_CLASS(w);
			if (klass->pointer_release_event)
				klass->pointer_release_event(w, event, lx, ly);
			else if (klass->pointer_release)
				klass->pointer_release(w, lx, ly);
		}
		if (!host->destroying) {
			gtk_widget_queue_draw(w);
			dtk_overlay_host_update_hover(host, x, y);
		}
		g_object_unref(w);
	} else if (!consumed && !is_touch) {
		dtk_overlay_host_update_hover(host, x, y);
	}
	host->grab_claimed = FALSE;
}

void dtk_overlay_host_pointer_cancel_event(DtkOverlayHost *host, GdkEvent *event, double x,
					   double y)
{
	if (!host || host->destroying)
		return;
	GtkWidget *grab = host->touch_target ? host->touch_target : host->pointer_target;
	if (event && grab && GTK_IS_WIDGET(grab)) {
		g_object_ref(grab);
		dtk_widget_dispatch_controllers(grab, event, x, y);
		g_object_unref(grab);
		if (host->destroying)
			return;
	}
	host->touch_active = FALSE;
	host->touch_sequence = NULL;
	host_drag_scroll_reset(host);
	set_weak_widget(&host->touch_target, NULL);
	set_weak_widget(&host->pointer_target, NULL);
	host->grab_claimed = FALSE;
	GtkWidget *w = host->pressed_widget;
	if (!w)
		return;
	set_weak_widget(&host->pressed_widget, NULL);
	g_object_ref(w);
	GtkWidgetClass *klass = GTK_WIDGET_GET_CLASS(w);
	if (klass->pointer_cancel)
		klass->pointer_cancel(w);
	if (!host->destroying) {
		gtk_widget_unset_state_flags(w, GTK_STATE_FLAG_ACTIVE);
		gtk_widget_queue_draw(w);
	}
	g_object_unref(w);
}

static gboolean host_legacy_scroll(GtkWidget *target, GdkEvent *event)
{
	if (!event)
		return FALSE;
	double dx = 0.0, dy = 0.0;
	gdk_scroll_event_get_deltas(event, &dx, &dy);
	GdkScrollUnit unit = gdk_scroll_event_get_unit(event);
	double factor = unit == GDK_SCROLL_UNIT_WHEEL ? 48.0 : 1.0;
	if (dx == 0.0 && dy == 0.0) {
		GdkScrollDirection dir = gdk_scroll_event_get_direction(event);
		if (dir == GDK_SCROLL_UP)
			dy = -1.0;
		else if (dir == GDK_SCROLL_DOWN)
			dy = 1.0;
		else if (dir == GDK_SCROLL_LEFT)
			dx = -1.0;
		else if (dir == GDK_SCROLL_RIGHT)
			dx = 1.0;
		factor = 48.0;
	}
	dx *= factor;
	dy *= factor;
	/* Cap a single event so a large touchpad/wheel delta cannot jump pages. */
	if (dx > 144.0)
		dx = 144.0;
	else if (dx < -144.0)
		dx = -144.0;
	if (dy > 144.0)
		dy = 144.0;
	else if (dy < -144.0)
		dy = -144.0;
	double remain_x = dx, remain_y = dy;
	gboolean any = FALSE;
	/* Innermost scrolled window under the pointer takes the wheel first;
	 * only leftover delta at its edge propagates to ancestor scrollers. */
	for (GtkWidget *w = target; w; w = gtk_widget_get_parent(w)) {
		if (!GTK_IS_SCROLLED_WINDOW(w))
			continue;
		double rx = remain_x, ry = remain_y;
		if (dtk_scrolled_window_scroll_by(GTK_SCROLLED_WINDOW(w), remain_x, remain_y,
						  TRUE, &rx, &ry))
			any = TRUE;
		remain_x = rx;
		remain_y = ry;
		if (fabs(remain_x) < 0.01 && fabs(remain_y) < 0.01)
			break;
	}
	return any;
}

static gboolean host_widget_scroll(GtkWidget *target, GdkEvent *event, double x, double y)
{
	GtkWidget *root = target;
	while (gtk_widget_get_parent(root))
		root = gtk_widget_get_parent(root);
	for (GtkWidget *w = target; w; w = gtk_widget_get_parent(w)) {
		GtkWidgetClass *klass = GTK_WIDGET_GET_CLASS(w);
		if (klass->scroll_event) {
			double lx = 0, ly = 0;
			host_local_coords(w, x, y, &lx, &ly);
			if (klass->scroll_event(w, event, lx, ly))
				return TRUE;
		}
		if (w == root)
			break;
	}
	return FALSE;
}

void dtk_overlay_host_scroll_event(DtkOverlayHost *host, GdkEvent *event, double x, double y)
{
	if (!host || host->destroying || !event)
		return;
	GtkWidget *target = dtk_overlay_host_pick(host, x, y, GTK_PICK_DEFAULT, NULL);
	if (!target)
		return;
	g_object_ref(target);
	gboolean consumed = dtk_widget_dispatch_controllers(target, event, x, y);
	if (!consumed)
		consumed = host_widget_scroll(target, event, x, y);
	if (!consumed)
		consumed = host_legacy_scroll(target, event);
	g_object_unref(target);
}

void dtk_overlay_host_refresh_cursor(DtkOverlayHost *host)
{
	if (!host || !host->root_widget || !GTK_IS_WINDOW(host->root_widget))
		return;
	GtkWindow *window = GTK_WINDOW(host->root_widget);
	GtkWindowPrivate *wp = dtk_window_get_priv(window);
	if (!wp->surface || wp->destroyed || gdk_surface_is_destroyed(wp->surface))
		return;
	GdkCursor *cursor = NULL;
	for (GtkWidget *w = host->hover_widget; w; w = gtk_widget_get_parent(w)) {
		cursor = gtk_widget_get_cursor(w);
		if (cursor)
			break;
	}
	if (gdk_surface_get_cursor(wp->surface) != cursor)
		gdk_surface_set_cursor(wp->surface, cursor);
}

/* ------------------------------------------------------------------ */
/* Tooltips                                                            */
/* ------------------------------------------------------------------ */

static void host_hide_tooltip(DtkOverlayHost *host)
{
	if (!host)
		return;
	if (host->tooltip_timer) {
		g_source_remove(host->tooltip_timer);
		host->tooltip_timer = 0;
	}
	gboolean had = host->tooltip_widget || host->tooltip_entry;
	set_weak_widget(&host->tooltip_widget, NULL);
	if (host->tooltip_entry)
		host_remove_entry_internal(host, host->tooltip_entry);
	if (had && host->root_widget)
		gtk_widget_queue_draw(host->root_widget);
	host_prune_dead(host);
}

static gboolean tooltip_timeout_cb(gpointer data)
{
	DtkOverlayHost *host = data;
	if (!host)
		return G_SOURCE_REMOVE;
	host->tooltip_timer = 0;
	if (host->destroying || !host->hover_widget)
		return G_SOURCE_REMOVE;
	if (!gtk_widget_get_visible(host->hover_widget) ||
	    !gtk_widget_get_has_tooltip(host->hover_widget))
		return G_SOURCE_REMOVE;
	set_weak_widget(&host->tooltip_widget, host->hover_widget);
	if (!host->tooltip_entry)
		host->tooltip_entry = dtk_overlay_host_add(host, DTK_OVERLAY_KIND_TOOLTIP,
							   NULL, DTK_OVERLAY_LAYER_TOOLTIP, 0);
	if (host->root_widget)
		gtk_widget_queue_draw(host->root_widget);
	return G_SOURCE_REMOVE;
}

void dtk_overlay_host_schedule_tooltip_internal(DtkOverlayHost *host)
{
	if (!host)
		return;
	if (host->tooltip_timer) {
		g_source_remove(host->tooltip_timer);
		host->tooltip_timer = 0;
	}
	if (host->tooltip_widget || host->tooltip_entry)
		host_hide_tooltip(host);
	if (!host->hover_widget || !gtk_widget_get_has_tooltip(host->hover_widget))
		return;
	host->tooltip_timer = g_timeout_add(500, tooltip_timeout_cb, host);
}

void dtk_overlay_host_tooltip_changed(DtkOverlayHost *host, GtkWidget *widget)
{
	if (!host || !widget || host->destroying)
		return;
	if (host->hover_widget == widget || host->tooltip_widget == widget) {
		dtk_overlay_host_schedule_tooltip_internal(host);
		if (host->tooltip_widget == widget && !gtk_widget_get_has_tooltip(widget))
			host_hide_tooltip(host);
	}
}

void dtk_overlay_host_trigger_tooltip(DtkOverlayHost *host, GtkWidget *widget)
{
	if (!host || !widget || !gtk_widget_get_has_tooltip(widget) ||
	    !gtk_widget_get_mapped(widget))
		return;
	if (host->tooltip_timer) {
		g_source_remove(host->tooltip_timer);
		host->tooltip_timer = 0;
	}
	if (!host->tooltip_widget) {
		int ox = 0, oy = 0;
		dtk_widget_get_root_offset(widget, &ox, &oy);
		host->tooltip_x = ox + gtk_widget_get_width(widget) * 0.5;
		host->tooltip_y = oy + gtk_widget_get_height(widget) * 0.5;
	}
	if (host->tooltip_entry)
		host_remove_entry_internal(host, host->tooltip_entry);
	set_weak_widget(&host->tooltip_widget, widget);
	host->tooltip_entry = dtk_overlay_host_add(host, DTK_OVERLAY_KIND_TOOLTIP, NULL,
						   DTK_OVERLAY_LAYER_TOOLTIP, 0);
	if (host->root_widget)
		gtk_widget_queue_draw(host->root_widget);
	host_prune_dead(host);
}
