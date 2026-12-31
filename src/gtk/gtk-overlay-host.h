/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * Generic per-root overlay/layer manager used by GtkWindow (and available to
 * other native roots).  It owns overlay entries (popovers, modal sheets,
 * tooltips, custom layers), their z-order, anchoring, snapshot order,
 * hit-testing, pointer/key routing, grabs, focus save/restore and cleanup.
 */
#ifndef DTK_GTK_OVERLAY_HOST_H
#define DTK_GTK_OVERLAY_HOST_H

#include "gtk-private.h"

G_BEGIN_DECLS

typedef enum {
	DTK_OVERLAY_KIND_CUSTOM = 0,
	DTK_OVERLAY_KIND_POPOVER,
	DTK_OVERLAY_KIND_SHEET,
	DTK_OVERLAY_KIND_TOOLTIP,
} DtkOverlayKind;

#define DTK_OVERLAY_LAYER_CUSTOM 0
#define DTK_OVERLAY_LAYER_SHEET 100
#define DTK_OVERLAY_LAYER_SYSTEM 150
#define DTK_OVERLAY_LAYER_POPOVER 200
#define DTK_OVERLAY_LAYER_TOOLTIP 300

#define DTK_OVERLAY_ENTRY_AUTOHIDE (1u << 0)
#define DTK_OVERLAY_ENTRY_MODAL (1u << 1)
#define DTK_OVERLAY_ENTRY_INPUT_TRANSPARENT (1u << 2)

typedef struct _DtkOverlayHost DtkOverlayHost;
typedef struct _DtkOverlayEntry DtkOverlayEntry;
typedef struct _DtkOverlayGhost DtkOverlayGhost;

typedef gboolean (*DtkSheetKeyHandler)(GtkWidget *sheet, GdkEvent *event, gpointer data);

struct _DtkOverlayEntry {
	DtkOverlayHost *host;
	DtkOverlayKind kind;
	int layer;
	guint order;
	guint flags;
	GtkWidget *widget; /* overlay widget (popover/sheet/custom); NULL for tooltip */
	GdkRectangle bounds;
	gboolean has_bounds;
	GtkWidget *saved_focus; /* weak pointer owned by this entry */
	gboolean removed;
};

struct _DtkOverlayHost {
	GtkWidget *root_widget; /* borrowed */
	GPtrArray *entries;     /* DtkOverlayEntry*, sorted on demand */
	GList *dead_entries;
	guint next_order;
	guint iteration_depth;
	GtkWidget *hover_widget;   /* weak */
	GtkWidget *pressed_widget; /* weak */
	GtkWidget *pointer_target; /* weak implicit pointer grab target */
	GtkWidget *touch_target;   /* weak implicit touch grab target */
	GdkEventSequence *touch_sequence; /* active touch sequence (borrowed) */
	gboolean touch_active;
	gboolean grab_claimed;
	/* Touch drag-to-scroll on the nearest ancestor scrolled window. */
	GtkScrolledWindow *drag_sw;
	GtkAdjustment *drag_adj_v;
	GtkAdjustment *drag_adj_h;
	double drag_start_x;
	double drag_start_y;
	double drag_start_v;
	double drag_start_h;
	double drag_last_v;
	double drag_last_h;
	double drag_vel_v;
	double drag_vel_h;
	gint64 drag_last_time_us;
	gboolean touch_drag_armed;
	gboolean touch_drag_active;
	GList *hover_chain;        /* borrowed widgets target->root for crossing */
	GtkWidget *tooltip_widget; /* weak */
	DtkOverlayEntry *tooltip_entry;
	guint tooltip_timer;
	double tooltip_x;
	double tooltip_y;
	gboolean destroying;
	GList *closing_ghosts; /* DtkOverlayGhost* owned */
};

DtkOverlayHost *dtk_overlay_host_new(GtkWidget *root_widget);
void dtk_overlay_host_free(DtkOverlayHost *host);
void dtk_overlay_host_clear(DtkOverlayHost *host);
void dtk_overlay_host_unrealize(DtkOverlayHost *host);
GtkWidget *dtk_overlay_host_get_root(DtkOverlayHost *host);

/* Entry management */
DtkOverlayEntry *dtk_overlay_host_add(DtkOverlayHost *host, DtkOverlayKind kind,
				      GtkWidget *widget, int layer, guint flags);
void dtk_overlay_host_remove(DtkOverlayHost *host, GtkWidget *widget);
void dtk_overlay_host_remove_entry(DtkOverlayHost *host, DtkOverlayEntry *entry);
DtkOverlayEntry *dtk_overlay_host_find(DtkOverlayHost *host, GtkWidget *widget);
gboolean dtk_overlay_host_contains(DtkOverlayHost *host, GtkWidget *widget);
guint dtk_overlay_host_get_n_entries(DtkOverlayHost *host);
DtkOverlayEntry *dtk_overlay_host_get_entry(DtkOverlayHost *host, guint index);
DtkOverlayEntry *dtk_overlay_host_find_by_kind(DtkOverlayHost *host, DtkOverlayKind kind,
					       guint index);
int dtk_overlay_entry_get_layer(DtkOverlayEntry *entry);
guint dtk_overlay_entry_get_flags(DtkOverlayEntry *entry);
DtkOverlayKind dtk_overlay_entry_get_kind(DtkOverlayEntry *entry);
GtkWidget *dtk_overlay_entry_get_widget(DtkOverlayEntry *entry);
void dtk_overlay_entry_save_focus(DtkOverlayEntry *entry);
void dtk_overlay_entry_restore_focus(DtkOverlayEntry *entry);

/* Layout/snapshot/input */
void dtk_overlay_host_layout(DtkOverlayHost *host, int width, int height);
void dtk_overlay_host_snapshot(DtkOverlayHost *host, GtkSnapshot *snapshot);
gboolean dtk_overlay_host_handle_key(DtkOverlayHost *host, GdkEvent *event);
void dtk_overlay_host_pointer_press_event(DtkOverlayHost *host, GdkEvent *event,
					  double x, double y);
void dtk_overlay_host_pointer_motion_event(DtkOverlayHost *host, GdkEvent *event,
					   double x, double y);
void dtk_overlay_host_pointer_hover_event(DtkOverlayHost *host, GdkEvent *event,
					  double x, double y);
void dtk_overlay_host_pointer_release_event(DtkOverlayHost *host, GdkEvent *event,
					    double x, double y);
void dtk_overlay_host_pointer_cancel_event(DtkOverlayHost *host, GdkEvent *event,
					   double x, double y);
void dtk_overlay_host_scroll_event(DtkOverlayHost *host, GdkEvent *event, double x,
				   double y);
void dtk_overlay_host_gesture_claimed(DtkOverlayHost *host);
void dtk_overlay_host_clear_hover_chain(DtkOverlayHost *host);
void dtk_overlay_host_update_hover(DtkOverlayHost *host, double x, double y);
void dtk_overlay_host_update_hover_ex(DtkOverlayHost *host, double x, double y,
				      GtkWidget *skip);
void dtk_overlay_host_refresh_cursor(DtkOverlayHost *host);
GtkWidget *dtk_overlay_host_pick(DtkOverlayHost *host, double x, double y, GtkPickFlags flags,
				 gboolean *blocked);

/* Closing animations: composite a cached layer over the root while fading /
 * sliding out after the real widget/entry has already been hidden/removed.
 * Takes its own reference on @layer. */
DTK_PUBLIC void dtk_overlay_host_add_closing_layer(DtkOverlayHost *host, DtkLayer *layer,
					 const GdkRectangle *bounds, guint duration_ms,
					 float dx, float dy, float end_scale,
					 float end_opacity, float scrim_alpha_from);
DTK_PUBLIC guint dtk_overlay_host_get_n_closing_layers(DtkOverlayHost *host);

/* Sheets (AdwDialog integration) */
void dtk_overlay_host_present_sheet(DtkOverlayHost *host, GtkWidget *sheet);
void dtk_overlay_host_dismiss_sheet(DtkOverlayHost *host, GtkWidget *sheet);
void dtk_overlay_host_sheet_unparented(DtkOverlayHost *host, GtkWidget *sheet);
void dtk_overlay_host_set_sheet_key_handler(GtkWidget *sheet, DtkSheetKeyHandler handler,
					    gpointer data, GDestroyNotify destroy);

/* Tooltips */
void dtk_overlay_host_schedule_tooltip_internal(DtkOverlayHost *host);
void dtk_overlay_host_tooltip_changed(DtkOverlayHost *host, GtkWidget *widget);
void dtk_overlay_host_trigger_tooltip(DtkOverlayHost *host, GtkWidget *widget);

G_END_DECLS

#endif /* DTK_GTK_OVERLAY_HOST_H */
