/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* AdwDialog and its GtkWindow sheet integration. */
#include "adw-private.h"
#include "dtk-animation.h"
#include "gtk-overlay-host.h"

#include <string.h>

typedef struct {
	GtkWidget *child;
	char *title;
	gboolean can_close;
	int content_width;
	int content_height;
	gboolean follows_content_size;
	AdwDialogPresentationMode presentation_mode;
	GtkWidget *focus_widget;
	GtkWidget *default_widget;
	GtkWindow *window;
	gulong window_destroy_handler;
	GtkWidget *saved_focus;
	gboolean presented;
	gboolean bottom_sheet;
	gboolean scrim_pressed;
	int alloc_width;
	int alloc_height;
	GPtrArray *breakpoints;
	/* Open animation + cached content layer. */
	DtkTimeline *timeline;
	DtkLayer *content_layer;
	double anim_progress;
	gboolean animating;
	gboolean content_layer_valid;
	int content_w;
	int content_h;
} AdwDialogPrivate;

G_DEFINE_TYPE_WITH_PRIVATE(AdwDialog, adw_dialog, GTK_TYPE_WIDGET)

enum {
	DIALOG_PROP_0 = 6000,
	DIALOG_PROP_CHILD,
	DIALOG_PROP_TITLE,
	DIALOG_PROP_CAN_CLOSE,
	DIALOG_PROP_CONTENT_WIDTH,
	DIALOG_PROP_CONTENT_HEIGHT,
	DIALOG_PROP_FOLLOWS_CONTENT_SIZE,
	DIALOG_PROP_PRESENTATION_MODE,
	DIALOG_PROP_FOCUS_WIDGET,
	DIALOG_PROP_DEFAULT_WIDGET,
	DIALOG_PROP_CURRENT_BREAKPOINT,
	N_DIALOG_PROPS
};
enum {
	DIALOG_SIG_CLOSE_ATTEMPT,
	DIALOG_SIG_CLOSED,
	N_DIALOG_SIGNALS
};
static GParamSpec *dialog_props[N_DIALOG_PROPS];
static guint dialog_signals[N_DIALOG_SIGNALS];

static AdwDialogPrivate *dialog_priv(AdwDialog *self)
{
	return g_type_instance_get_private((GTypeInstance *)self, ADW_TYPE_DIALOG);
}

#define DIALOG_STORE_KEY "dtk-adw-dialog-store"

static GListStore *window_dialog_store(GtkWindow *window, gboolean create)
{
	if (!window || !GTK_IS_WINDOW(window))
		return NULL;
	GListStore *store = g_object_get_data(G_OBJECT(window), DIALOG_STORE_KEY);
	if (!store && create) {
		store = g_list_store_new(ADW_TYPE_DIALOG);
		g_object_set_data_full(G_OBJECT(window), DIALOG_STORE_KEY, store,
				       g_object_unref);
	}
	return store;
}

/* Returns a new reference to the top dialog, or NULL. */
static AdwDialog *window_dialog_top(GtkWindow *window)
{
	GListStore *store = window_dialog_store(window, FALSE);
	if (!store)
		return NULL;
	guint n = g_list_model_get_n_items(G_LIST_MODEL(store));
	if (n == 0)
		return NULL;
	gpointer item = g_list_model_get_item(G_LIST_MODEL(store), n - 1);
	if (!item)
		return NULL;
	if (!ADW_IS_DIALOG(item)) {
		g_object_unref(item);
		return NULL;
	}
	return ADW_DIALOG(item);
}

static void window_dialog_notify_top(GtkWindow *window, AdwDialog *old_top)
{
	AdwDialog *new_top = window_dialog_top(window);
	if (new_top != old_top &&
	    g_object_class_find_property(G_OBJECT_GET_CLASS(window),
					 "visible-dialog"))
		g_object_notify(G_OBJECT(window), "visible-dialog");
	if (new_top)
		g_object_unref(new_top);
}

static void window_dialog_store_add(GtkWindow *window, AdwDialog *dialog)
{
	AdwDialog *old_top = window_dialog_top(window);
	GListStore *store = window_dialog_store(window, TRUE);
	guint pos = 0;
	if (!g_list_store_find(store, dialog, &pos))
		g_list_store_append(store, dialog);
	window_dialog_notify_top(window, old_top);
	if (old_top)
		g_object_unref(old_top);
}

static void window_dialog_store_remove(GtkWindow *window, AdwDialog *dialog)
{
	AdwDialog *old_top = window_dialog_top(window);
	GListStore *store = window_dialog_store(window, FALSE);
	if (store) {
		guint pos = 0;
		if (g_list_store_find(store, dialog, &pos))
			g_list_store_remove(store, pos);
	}
	window_dialog_notify_top(window, old_top);
	if (old_top)
		g_object_unref(old_top);
}

GListModel *dtk_adw_window_get_dialogs(GtkWindow *window)
{
	return G_LIST_MODEL(window_dialog_store(window, TRUE));
}

AdwDialog *dtk_adw_window_get_visible_dialog(GtkWindow *window)
{
	AdwDialog *top = window_dialog_top(window);
	if (top)
		g_object_unref(top);
	return top;
}

static gboolean dialog_widget_focusable(GtkWidget *widget)
{
	if (!widget || !gtk_widget_get_visible(widget) ||
	    !gtk_widget_get_child_visible(widget) ||
	    !gtk_widget_is_sensitive(widget))
		return FALSE;
	if (gtk_widget_get_can_focus(widget))
		return TRUE;
	if (GTK_IS_BUTTON(widget) || GTK_IS_ENTRY(widget) ||
	    GTK_IS_SPIN_BUTTON(widget) || GTK_IS_SWITCH(widget) ||
	    GTK_IS_DROP_DOWN(widget))
		return TRUE;
	return FALSE;
}

static void dialog_collect_focusable(GtkWidget *widget, GPtrArray *out)
{
	if (!widget)
		return;
	for (GtkWidget *child = gtk_widget_get_first_child(widget); child;
	     child = gtk_widget_get_next_sibling(child)) {
		if (!gtk_widget_get_visible(child) ||
		    !gtk_widget_get_child_visible(child))
			continue;
		if (dialog_widget_focusable(child))
			g_ptr_array_add(out, child);
		dialog_collect_focusable(child, out);
	}
}

static gboolean dialog_cycle_focus(AdwDialog *self, gboolean backward)
{
	AdwDialogPrivate *priv = dialog_priv(self);
	GPtrArray *list = g_ptr_array_new();
	if (priv->child)
		dialog_collect_focusable(priv->child, list);
	GtkWidget *root = GTK_WIDGET(self);
	while (root && gtk_widget_get_parent(root))
		root = gtk_widget_get_parent(root);
	GtkWindow *window = priv->window;
	GtkWidget *focus = window ? gtk_window_get_focus(window) : NULL;
	guint idx = 0;
	gboolean found = FALSE;
	for (guint i = 0; i < list->len; i++) {
		if (g_ptr_array_index(list, i) == focus) {
			idx = i;
			found = TRUE;
			break;
		}
	}
	if (list->len == 0) {
		g_ptr_array_free(list, TRUE);
		if (window) {
			gtk_widget_set_can_focus(GTK_WIDGET(self), TRUE);
			gtk_window_set_focus(window, GTK_WIDGET(self));
		}
		return TRUE;
	}
	guint target;
	if (backward)
		target = found ? (idx + list->len - 1) % list->len : list->len - 1;
	else
		target = found ? (idx + 1) % list->len : 0;
	GtkWidget *next = g_ptr_array_index(list, target);
	g_ptr_array_free(list, TRUE);
	if (next != focus)
		gtk_widget_grab_focus(next);
	return TRUE;
}

static gboolean dialog_sheet_key_handler(GtkWidget *sheet, GdkEvent *event, gpointer data)
{
	AdwDialog *self = ADW_DIALOG(sheet);
	(void)data;
	GdkEventType type = gdk_event_get_event_type(event);
	if (type != GDK_KEY_PRESS)
		return FALSE;
	guint keyval = gdk_key_event_get_keyval(event);
	if (keyval == GDK_KEY_Escape) {
		adw_dialog_close(self);
		return TRUE;
	}
	if (keyval == GDK_KEY_Tab || keyval == GDK_KEY_ISO_Left_Tab) {
		gboolean backward = keyval == GDK_KEY_ISO_Left_Tab ||
				    (gdk_event_get_modifier_state(event) &
				     GDK_SHIFT_MASK) != 0;
		return dialog_cycle_focus(self, backward);
	}
	if (keyval == GDK_KEY_Return || keyval == GDK_KEY_KP_Enter) {
		AdwDialogPrivate *priv = dialog_priv(self);
		if (!priv->window)
			return FALSE;
		GtkWidget *focus = gtk_window_get_focus(priv->window);
		if (focus && (GTK_IS_EDITABLE(focus) || GTK_IS_BUTTON(focus) ||
			      GTK_IS_SPIN_BUTTON(focus) || GTK_IS_DROP_DOWN(focus)))
			return FALSE;
		GtkWidget *target = priv->default_widget;
		if (target && gtk_widget_is_sensitive(target) &&
		    gtk_widget_is_visible(target)) {
			if (GTK_IS_SWITCH(target))
				gtk_switch_set_active(
					GTK_SWITCH(target),
					!gtk_switch_get_active(GTK_SWITCH(target)));
			else
				gtk_widget_activate(target);
			return TRUE;
		}
	}
	return FALSE;
}

static void dialog_window_destroyed(GtkWindow *window, gpointer data)
{
	(void)window;
	AdwDialog *self = ADW_DIALOG(data);
	adw_dialog_force_close(self);
}

static void dialog_restore_focus(AdwDialog *self, GtkWindow *window)
{
	AdwDialogPrivate *priv = dialog_priv(self);
	GtkWidget *saved = priv->saved_focus;
	if (saved) {
		g_object_remove_weak_pointer(G_OBJECT(saved),
					     (gpointer *)&priv->saved_focus);
		priv->saved_focus = NULL;
	}
	if (!window || !GTK_IS_WINDOW(window))
		return;
	GtkWindowPrivate *wp = g_type_instance_get_private((GTypeInstance *)window,
							   GTK_TYPE_WINDOW);
	if (wp->destroyed)
		return;
	if (saved && gtk_widget_get_parent(saved) &&
	    gtk_widget_get_visible(saved) && gtk_widget_is_sensitive(saved))
		gtk_window_set_focus(window, saved);
	else
		gtk_window_set_focus(window, NULL);
}

static void dialog_real_close_attempt(AdwDialog *self)
{
	if (dialog_priv(self)->can_close)
		adw_dialog_force_close(self);
}

static void dialog_apply_focus(AdwDialog *self)
{
	AdwDialogPrivate *priv = dialog_priv(self);
	if (!priv->presented || !priv->window)
		return;
	AdwDialogPrivate *p = priv;
	GtkWidget *target = p->focus_widget;
	if (!target || !gtk_widget_get_parent(target))
		target = p->default_widget;
	if (!target || !gtk_widget_get_parent(target)) {
		GPtrArray *list = g_ptr_array_new();
		if (p->child)
			dialog_collect_focusable(p->child, list);
		if (list->len > 0)
			target = g_ptr_array_index(list, 0);
		g_ptr_array_free(list, TRUE);
	}
	if (!target) {
		gtk_widget_set_can_focus(GTK_WIDGET(self), TRUE);
		target = GTK_WIDGET(self);
	}
	gtk_window_set_focus(p->window, target);
}

#define DIALOG_PORTRAIT_WIDTH 450
#define DIALOG_LANDSCAPE_HEIGHT 360
#define DIALOG_SHEET_TOP_GAP 30

static gboolean dialog_compute_bottom_sheet(AdwDialog *self, int width, int height)
{
	AdwDialogPrivate *priv = dialog_priv(self);
	if (priv->presentation_mode == ADW_DIALOG_BOTTOM_SHEET)
		return TRUE;
	if (priv->presentation_mode == ADW_DIALOG_FLOATING)
		return FALSE;
	if (width <= 0 || height <= 0)
		return FALSE;
	return width <= DIALOG_PORTRAIT_WIDTH || height <= DIALOG_LANDSCAPE_HEIGHT;
}

static gboolean dialog_update_presentation_mode(AdwDialog *self, int width, int height)
{
	AdwDialogPrivate *priv = dialog_priv(self);
	gboolean bottom = dialog_compute_bottom_sheet(self, width, height);
	gboolean narrow = width > 0 && width <= DIALOG_PORTRAIT_WIDTH;
	gboolean shallow = height > 0 && height <= DIALOG_LANDSCAPE_HEIGHT;
	gboolean changed = priv->bottom_sheet != bottom;
	GtkWidget *widget = GTK_WIDGET(self);

	priv->bottom_sheet = bottom;
	priv->alloc_width = width;
	priv->alloc_height = height;
	dtk_adw_set_css_class(widget, "bottom-sheet", bottom);
	dtk_adw_set_css_class(widget, "floating", !bottom);
	dtk_adw_set_css_class(widget, "narrow", narrow);
	dtk_adw_set_css_class(widget, "short", shallow);
	return changed;
}

static void dialog_paint_sheet(AdwDialog *self, GtkSnapshot *snapshot, float x, float y,
			       float w, float h)
{
	const DtkCssStyle *style = dtk_widget_get_css_style(GTK_WIDGET(self));
	float radius = style->radius > 0.0f ? style->radius : 12.0f;
	GskRoundedRect clip = GSK_ROUNDED_RECT_INIT(x, y, w, h);
	graphene_size_t top = GRAPHENE_SIZE_INIT(radius, radius);
	graphene_size_t zero = GRAPHENE_SIZE_INIT(0.0f, 0.0f);
	clip.corner[0] = clip.corner[1] = (graphene_size_t)top;
	clip.corner[2] = clip.corner[3] = (graphene_size_t)zero;
	gtk_snapshot_push_rounded_clip(snapshot, &clip);
	if (style->background) {
		GdkRGBA c = dtk_rgba_from_argb(style->background);
		gtk_snapshot_append_color(snapshot, &c, &GRAPHENE_RECT_INIT(x, y, w, h));
	}
	int bt = dtk_css_border_top(style);
	int br = dtk_css_border_right(style);
	int bl = dtk_css_border_left(style);
	if (bt > 0) {
		GdkRGBA c = dtk_rgba_from_argb(dtk_css_border_top_color(style));
		gtk_snapshot_append_color(snapshot, &c,
					  &GRAPHENE_RECT_INIT(x, y, w, (float)bt));
	}
	if (bl > 0) {
		GdkRGBA c = dtk_rgba_from_argb(dtk_css_border_left_color(style));
		gtk_snapshot_append_color(snapshot, &c,
					  &GRAPHENE_RECT_INIT(x, y, (float)bl, h));
	}
	if (br > 0) {
		GdkRGBA c = dtk_rgba_from_argb(dtk_css_border_right_color(style));
		gtk_snapshot_append_color(snapshot, &c,
					  &GRAPHENE_RECT_INIT(x + w - (float)br, y,
							      (float)br, h));
	}
	gtk_snapshot_pop(snapshot);
}

static void adw_dialog_get_property(GObject *object, guint prop_id, GValue *value,
				    GParamSpec *pspec)
{
	(void)pspec;
	AdwDialog *self = ADW_DIALOG(object);
	AdwDialogPrivate *priv = dialog_priv(self);
	switch (prop_id) {
	case DIALOG_PROP_CHILD: g_value_set_object(value, priv->child); break;
	case DIALOG_PROP_TITLE: g_value_set_string(value, priv->title); break;
	case DIALOG_PROP_CAN_CLOSE: g_value_set_boolean(value, priv->can_close); break;
	case DIALOG_PROP_CONTENT_WIDTH: g_value_set_int(value, priv->content_width); break;
	case DIALOG_PROP_CONTENT_HEIGHT: g_value_set_int(value, priv->content_height); break;
	case DIALOG_PROP_FOLLOWS_CONTENT_SIZE:
		g_value_set_boolean(value, priv->follows_content_size); break;
	case DIALOG_PROP_PRESENTATION_MODE:
		g_value_set_int(value, (int)priv->presentation_mode); break;
	case DIALOG_PROP_FOCUS_WIDGET:
		g_value_set_object(value, priv->focus_widget); break;
	case DIALOG_PROP_DEFAULT_WIDGET:
		g_value_set_object(value, priv->default_widget); break;
	case DIALOG_PROP_CURRENT_BREAKPOINT: g_value_set_object(value, NULL); break;
	default: G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec); break;
	}
}

static void adw_dialog_set_property(GObject *object, guint prop_id, const GValue *value,
				    GParamSpec *pspec)
{
	(void)pspec;
	AdwDialog *self = ADW_DIALOG(object);
	switch (prop_id) {
	case DIALOG_PROP_CHILD:
		adw_dialog_set_child(self, g_value_get_object(value)); break;
	case DIALOG_PROP_TITLE:
		adw_dialog_set_title(self, g_value_get_string(value)); break;
	case DIALOG_PROP_CAN_CLOSE:
		adw_dialog_set_can_close(self, g_value_get_boolean(value)); break;
	case DIALOG_PROP_CONTENT_WIDTH:
		adw_dialog_set_content_width(self, g_value_get_int(value)); break;
	case DIALOG_PROP_CONTENT_HEIGHT:
		adw_dialog_set_content_height(self, g_value_get_int(value)); break;
	case DIALOG_PROP_FOLLOWS_CONTENT_SIZE:
		adw_dialog_set_follows_content_size(self,
						    g_value_get_boolean(value)); break;
	case DIALOG_PROP_PRESENTATION_MODE:
		adw_dialog_set_presentation_mode(self, g_value_get_int(value)); break;
	case DIALOG_PROP_FOCUS_WIDGET:
		adw_dialog_set_focus(self, g_value_get_object(value)); break;
	case DIALOG_PROP_DEFAULT_WIDGET:
		adw_dialog_set_default_widget(self, g_value_get_object(value)); break;
	default: G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec); break;
	}
}

static void adw_dialog_measure(GtkWidget *widget, GtkOrientation orientation,
			       int for_size, int *minimum, int *natural,
			       int *minimum_baseline, int *natural_baseline)
{
	AdwDialog *self = ADW_DIALOG(widget);
	AdwDialogPrivate *priv = dialog_priv(self);
	int cmin = 0, cnat = 0, cminb = -1, cnatb = -1;
	if (priv->child && gtk_widget_should_layout(priv->child)) {
		gtk_widget_measure(priv->child, orientation, for_size, &cmin, &cnat,
				   &cminb, &cnatb);
	}
	if (minimum)
		*minimum = cmin;
	if (natural)
		*natural = cnat;
	if (minimum_baseline)
		*minimum_baseline = cminb;
	if (natural_baseline)
		*natural_baseline = cnatb;
}

static void adw_dialog_size_allocate(GtkWidget *widget, int width, int height,
				     int baseline)
{
	AdwDialog *self = ADW_DIALOG(widget);
	AdwDialogPrivate *priv = dialog_priv(self);
	dialog_update_presentation_mode(self, width, height);
	if (!priv->child || !gtk_widget_should_layout(priv->child))
		return;
	int min_w = 0, nat_w = 0, min_h = 0, nat_h = 0;
	gtk_widget_measure(priv->child, GTK_ORIENTATION_HORIZONTAL, -1, &min_w, &nat_w,
			   NULL, NULL);
	/* Upstream floating sheets use adaptive edge padding (30px at 720px
	 * growing to 120px at 1440px horizontally; 20px to 120px vertically).
	 * Bottom sheets are full width when narrow and inset 30px otherwise. */
	double hpad = 30.0;
	if (width > 720)
		hpad += 90.0 * MIN(1.0, (double)(width - 720) / 720.0);
	double vpad = 20.0;
	if (height > 720)
		vpad += 100.0 * MIN(1.0, (double)(height - 720) / 720.0);
	int side = priv->bottom_sheet && width > DIALOG_PORTRAIT_WIDTH ? 30 : 0;
	int max_w = priv->bottom_sheet ? MAX(1, width - 2 * side) :
					 MAX(1, width - 2 * (int)lround(hpad));
	int max_h = priv->bottom_sheet ? MAX(1, height - DIALOG_SHEET_TOP_GAP) :
					 MAX(1, height - 2 * (int)lround(vpad));
	int cw;
	if (priv->follows_content_size || priv->content_width <= 0)
		cw = nat_w;
	else
		cw = MAX(priv->content_width, min_w);
	if (priv->bottom_sheet)
		cw = max_w;
	if (cw > max_w)
		cw = max_w;
	if (cw < 1)
		cw = 1;
	gtk_widget_measure(priv->child, GTK_ORIENTATION_VERTICAL, cw, &min_h, &nat_h,
			   NULL, NULL);
	int ch;
	if (priv->follows_content_size || priv->content_height <= 0)
		ch = nat_h;
	else
		ch = MAX(priv->content_height, min_h);
	if (ch > max_h)
		ch = max_h;
	if (ch < 1)
		ch = 1;
	int x, y;
	if (priv->bottom_sheet) {
		x = side;
		y = height - ch;
	} else {
		x = (width - cw) / 2;
		y = (height - ch) / 2;
	}
	if (x < 0)
		x = 0;
	if (y < 0)
		y = 0;
	dtk_widget_layout_child(widget, priv->child, x, y, cw, ch, baseline);
}

static void adw_dialog_snapshot(GtkWidget *widget, GtkSnapshot *snapshot)
{
	AdwDialog *self = ADW_DIALOG(widget);
	AdwDialogPrivate *priv = dialog_priv(self);
	float w = (float)gtk_widget_get_width(widget);
	float h = (float)gtk_widget_get_height(widget);
	double p = priv->animating ? priv->anim_progress : 1.0;
	if (p < 0.0)
		p = 0.0;
	if (p > 1.0)
		p = 1.0;
	if (w > 0.0f && h > 0.0f && p > 0.0) {
		GdkRGBA scrim = { 0.0f, 0.0f, 0.0f, 0.5f * (float)p };
		gtk_snapshot_append_color(snapshot, &scrim,
					  &GRAPHENE_RECT_INIT(0.0f, 0.0f, w, h));
	}
	if (!priv->child || !gtk_widget_get_visible(priv->child))
		return;
	if (priv->bottom_sheet) {
		int cw = gtk_widget_get_width(priv->child);
		int ch = gtk_widget_get_height(priv->child);
		if (cw > 0 && ch > 0) {
			GtkAllocation ca;
			gtk_widget_get_allocation(priv->child, &ca);
			float offset = 0.0f;
			if (priv->animating && p < 1.0)
				offset = (float)((1.0 - p) * (double)(ca.y + ca.height));
			float radius = 12.0f;
			const DtkCssStyle *style = dtk_widget_get_css_style(widget);
			if (style->radius > 0.0f)
				radius = style->radius;
			GskRoundedRect clip = GSK_ROUNDED_RECT_INIT(
				(float)ca.x, (float)ca.y, (float)cw, (float)ch);
			graphene_size_t top = GRAPHENE_SIZE_INIT(radius, radius);
			graphene_size_t zero = GRAPHENE_SIZE_INIT(0.0f, 0.0f);
			clip.corner[0] = clip.corner[1] = (graphene_size_t)top;
			clip.corner[2] = clip.corner[3] = (graphene_size_t)zero;
			gtk_snapshot_save(snapshot);
			if (offset != 0.0f)
				gtk_snapshot_translate(
					snapshot,
					&GRAPHENE_POINT_INIT(0.0f, offset));
			dialog_paint_sheet(self, snapshot, (float)ca.x, (float)ca.y,
					   (float)cw, (float)ch);
			gtk_snapshot_push_rounded_clip(snapshot, &clip);
			gtk_widget_snapshot_child(widget, priv->child, snapshot);
			gtk_snapshot_pop(snapshot);
			gtk_snapshot_restore(snapshot);
			return;
		}
	}
	if (priv->animating && p < 1.0) {
		int cw = gtk_widget_get_width(priv->child);
		int ch = gtk_widget_get_height(priv->child);
		GtkWidgetPrivate *cp = dtk_widget_get_priv(priv->child);
		int cx = cp->allocation.x;
		int cy = cp->allocation.y;
		if (cw > 0 && ch > 0) {
			if (!priv->content_layer)
				priv->content_layer = dtk_layer_new();
			if (!priv->content_layer_valid || priv->content_w != cw ||
			    priv->content_h != ch) {
				priv->content_layer_valid = dtk_layer_capture_widget(
					priv->content_layer, cw, ch, priv->child, 0, 0);
				priv->content_w = cw;
				priv->content_h = ch;
			}
			float offset = (float)((1.0 - p) * 14.0);
			float scale = (float)(0.92 + 0.08 * p);
			float opacity = (float)p;
			if (priv->content_layer_valid &&
			    dtk_layer_get_surface(priv->content_layer)) {
				float sw = (float)cw * scale;
				float sh = (float)ch * scale;
				float x = (float)cx + ((float)cw - sw) * 0.5f;
				float y = (float)cy + offset + ((float)ch - sh) * 0.5f;
				dtk_snapshot_append_layer(snapshot, priv->content_layer,
							  x, y, scale, scale, opacity);
				return;
			}
			gtk_snapshot_save(snapshot);
			if (offset != 0.0f)
				gtk_snapshot_translate(snapshot,
						       &GRAPHENE_POINT_INIT(0.0f, offset));
			gtk_snapshot_push_opacity(snapshot, opacity);
			gtk_widget_snapshot_child(widget, priv->child, snapshot);
			gtk_snapshot_pop(snapshot);
			gtk_snapshot_restore(snapshot);
			return;
		}
	}
	gtk_widget_snapshot_child(widget, priv->child, snapshot);
}

static void dialog_timeline_progress(double progress, double elapsed_ms, gpointer data)
{
	(void)elapsed_ms;
	AdwDialog *self = data;
	AdwDialogPrivate *priv = dialog_priv(self);
	priv->anim_progress = progress;
	gtk_widget_queue_draw(GTK_WIDGET(self));
}

static void dialog_timeline_done(gboolean completed, gpointer data)
{
	if (!completed)
		return;
	AdwDialog *self = data;
	AdwDialogPrivate *priv = dialog_priv(self);
	priv->animating = FALSE;
	priv->anim_progress = 1.0;
	priv->scrim_pressed = FALSE;
	if (priv->content_layer) {
		dtk_layer_drop_surface(priv->content_layer);
		priv->content_layer_valid = FALSE;
	}
	gtk_widget_queue_draw(GTK_WIDGET(self));
}

static void dialog_start_enter_animation(AdwDialog *self)
{
	AdwDialogPrivate *priv = dialog_priv(self);
	priv->anim_progress = 0.0;
	priv->animating = FALSE;
	if (!dtk_animations_enabled() || !gtk_widget_get_mapped(GTK_WIDGET(self))) {
		priv->anim_progress = 1.0;
		return;
	}
	if (!priv->timeline) {
		priv->timeline = dtk_timeline_new(GTK_WIDGET(self));
		dtk_timeline_set_progress_func(priv->timeline, dialog_timeline_progress,
					       self);
		dtk_timeline_set_done_func(priv->timeline, dialog_timeline_done, self);
	}
	priv->animating = TRUE;
	dtk_timeline_start(priv->timeline, 220, 0.0, 1.0, dtk_ease_out_cubic);
	if (!dtk_timeline_is_active(priv->timeline)) {
		priv->animating = FALSE;
		priv->anim_progress = 1.0;
	}
}

static void dialog_emit_closing_ghost(AdwDialog *self, GtkWindow *window)
{
	AdwDialogPrivate *priv = dialog_priv(self);
	if (!window || !priv->child || !dtk_animations_enabled() ||
	    !gtk_widget_get_mapped(GTK_WIDGET(self)) || priv->bottom_sheet)
		return;
	GtkWindowPrivate *wp = dtk_window_get_priv(window);
	if (!wp->overlay)
		return;
	int cw = gtk_widget_get_width(priv->child);
	int ch = gtk_widget_get_height(priv->child);
	if (cw <= 0 || ch <= 0)
		return;
	GtkWidgetPrivate *cp = dtk_widget_get_priv(priv->child);
	int rx = 0, ry = 0;
	dtk_widget_get_root_offset(priv->child, &rx, &ry);
	(void)cp;
	DtkLayer *layer = dtk_layer_new();
	if (!dtk_layer_capture_widget(layer, cw, ch, priv->child, 0, 0)) {
		dtk_layer_unref(layer);
		return;
	}
	GdkRectangle bounds = GDK_RECTANGLE_INIT(rx, ry, cw, ch);
	gboolean bottom = priv->presentation_mode == ADW_DIALOG_BOTTOM_SHEET;
	float dx = 0.0f;
	float dy = bottom ? (float)(ch + 48) : 12.0f;
	float end_scale = bottom ? 1.0f : 0.96f;
	float end_opacity = bottom ? 0.0f : 0.0f;
	dtk_overlay_host_add_closing_layer(wp->overlay, layer, &bounds, 200, dx, dy,
					   end_scale, end_opacity, 0.5f);
	dtk_layer_unref(layer);
}

static void adw_dialog_dispose(GObject *object)
{
	AdwDialog *self = ADW_DIALOG(object);
	AdwDialogPrivate *priv = dialog_priv(self);
	if (priv->window) {
		if (priv->window_destroy_handler)
			g_signal_handler_disconnect(priv->window,
						    priv->window_destroy_handler);
		priv->window_destroy_handler = 0;
		g_object_remove_weak_pointer(G_OBJECT(priv->window),
					     (gpointer *)&priv->window);
		priv->window = NULL;
	}
	dtk_adw_clear_weak_ptr(&priv->focus_widget);
	dtk_adw_clear_weak_ptr(&priv->default_widget);
	if (priv->saved_focus) {
		g_object_remove_weak_pointer(G_OBJECT(priv->saved_focus),
					     (gpointer *)&priv->saved_focus);
		priv->saved_focus = NULL;
	}
	if (priv->timeline) {
		dtk_timeline_free(priv->timeline);
		priv->timeline = NULL;
	}
	if (priv->content_layer) {
		dtk_layer_unref(priv->content_layer);
		priv->content_layer = NULL;
	}
	priv->content_layer_valid = FALSE;
	priv->animating = FALSE;
	g_clear_pointer(&priv->title, g_free);
	if (priv->breakpoints) {
		g_ptr_array_unref(priv->breakpoints);
		priv->breakpoints = NULL;
	}
	priv->child = NULL;
	priv->presented = FALSE;
	G_OBJECT_CLASS(adw_dialog_parent_class)->dispose(object);
}

static void dialog_action_window_close(GtkWidget *widget, const char *action_name,
				       GVariant *parameter)
{
	(void)action_name;
	(void)parameter;
	adw_dialog_close(ADW_DIALOG(widget));
}

static gboolean dialog_pointer_press(GtkWidget *widget, double x, double y)
{
	AdwDialog *self = ADW_DIALOG(widget);
	AdwDialogPrivate *priv = dialog_priv(self);
	if (!priv->bottom_sheet || !priv->child ||
	    !gtk_widget_get_visible(priv->child))
		return FALSE;
	GtkWidgetPrivate *cp = dtk_widget_get_priv(priv->child);
	GdkRectangle r = cp->allocation;
	if (x >= (double)r.x && y >= (double)r.y &&
	    x < (double)(r.x + r.width) && y < (double)(r.y + r.height))
		return FALSE;
	priv->scrim_pressed = TRUE;
	return TRUE;
}

static gboolean dialog_pointer_release(GtkWidget *widget, double x, double y)
{
	AdwDialog *self = ADW_DIALOG(widget);
	AdwDialogPrivate *priv = dialog_priv(self);
	(void)x;
	(void)y;
	if (!priv->scrim_pressed)
		return FALSE;
	priv->scrim_pressed = FALSE;
	if (priv->bottom_sheet)
		adw_dialog_close(self);
	return TRUE;
}

static void dialog_pointer_cancel(GtkWidget *widget)
{
	dialog_priv(ADW_DIALOG(widget))->scrim_pressed = FALSE;
}

static void adw_dialog_class_init(AdwDialogClass *klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS(klass);
	GtkWidgetClass *widget_class = GTK_WIDGET_CLASS(klass);
	object_class->get_property = adw_dialog_get_property;
	object_class->set_property = adw_dialog_set_property;
	object_class->dispose = adw_dialog_dispose;
	widget_class->measure = adw_dialog_measure;
	widget_class->size_allocate = adw_dialog_size_allocate;
	widget_class->snapshot = adw_dialog_snapshot;
	widget_class->pointer_press = dialog_pointer_press;
	widget_class->pointer_release = dialog_pointer_release;
	widget_class->pointer_cancel = dialog_pointer_cancel;
	gtk_widget_class_set_css_name(widget_class, "dialog");
	klass->close_attempt = dialog_real_close_attempt;
	/* Header bar window controls inside a dialog target the dialog, not the
	 * parent window; the action resolves before the GtkWindow action. */
	gtk_widget_class_install_action(widget_class, "window.close", NULL,
					dialog_action_window_close);

	dialog_props[DIALOG_PROP_CHILD] = g_param_spec_object(
		"child", "Child", "Child widget", GTK_TYPE_WIDGET, G_PARAM_READWRITE);
	dialog_props[DIALOG_PROP_TITLE] = g_param_spec_string(
		"title", "Title", "Title", "", G_PARAM_READWRITE);
	dialog_props[DIALOG_PROP_CAN_CLOSE] = g_param_spec_boolean(
		"can-close", "Can close", "Can close", TRUE, G_PARAM_READWRITE);
	dialog_props[DIALOG_PROP_CONTENT_WIDTH] = g_param_spec_int(
		"content-width", "Content width", "Content width", -1, 100000, -1,
		G_PARAM_READWRITE);
	dialog_props[DIALOG_PROP_CONTENT_HEIGHT] = g_param_spec_int(
		"content-height", "Content height", "Content height", -1, 100000, -1,
		G_PARAM_READWRITE);
	dialog_props[DIALOG_PROP_FOLLOWS_CONTENT_SIZE] = g_param_spec_boolean(
		"follows-content-size", "Follows content size", "Follows content size",
		FALSE, G_PARAM_READWRITE);
	dialog_props[DIALOG_PROP_PRESENTATION_MODE] = g_param_spec_int(
		"presentation-mode", "Presentation mode", "Presentation mode",
		ADW_DIALOG_AUTO, ADW_DIALOG_BOTTOM_SHEET, ADW_DIALOG_AUTO,
		G_PARAM_READWRITE);
	dialog_props[DIALOG_PROP_FOCUS_WIDGET] = g_param_spec_object(
		"focus-widget", "Focus widget", "Focus widget", GTK_TYPE_WIDGET,
		G_PARAM_READWRITE);
	dialog_props[DIALOG_PROP_DEFAULT_WIDGET] = g_param_spec_object(
		"default-widget", "Default widget", "Default widget", GTK_TYPE_WIDGET,
		G_PARAM_READWRITE);
	dialog_props[DIALOG_PROP_CURRENT_BREAKPOINT] = g_param_spec_object(
		"current-breakpoint", "Current breakpoint", "Current breakpoint",
		ADW_TYPE_BREAKPOINT, G_PARAM_READABLE);
	g_object_class_install_properties(object_class, N_DIALOG_PROPS, dialog_props);

	dialog_signals[DIALOG_SIG_CLOSE_ATTEMPT] = g_signal_new(
		"close-attempt", ADW_TYPE_DIALOG, G_SIGNAL_RUN_LAST,
		G_STRUCT_OFFSET(AdwDialogClass, close_attempt), NULL, NULL, NULL,
		G_TYPE_NONE, 0);
	dialog_signals[DIALOG_SIG_CLOSED] = g_signal_new(
		"closed", ADW_TYPE_DIALOG, G_SIGNAL_RUN_LAST,
		G_STRUCT_OFFSET(AdwDialogClass, closed), NULL, NULL, NULL,
		G_TYPE_NONE, 0);
}

static void adw_dialog_init(AdwDialog *self)
{
	AdwDialogPrivate *priv = dialog_priv(self);
	priv->title = g_strdup("");
	priv->can_close = TRUE;
	priv->content_width = -1;
	priv->content_height = -1;
	priv->presentation_mode = ADW_DIALOG_AUTO;
	priv->breakpoints = g_ptr_array_new_with_free_func(g_object_unref);
	gtk_widget_set_can_focus(GTK_WIDGET(self), TRUE);
}

AdwDialog *adw_dialog_new(void)
{
	return g_object_new(ADW_TYPE_DIALOG, NULL);
}

GtkWidget *adw_dialog_get_child(AdwDialog *self)
{
	g_return_val_if_fail(ADW_IS_DIALOG(self), NULL);
	return dialog_priv(self)->child;
}

void adw_dialog_set_child(AdwDialog *self, GtkWidget *child)
{
	g_return_if_fail(ADW_IS_DIALOG(self));
	g_return_if_fail(!child || GTK_IS_WIDGET(child));
	AdwDialogPrivate *priv = dialog_priv(self);
	if (priv->child == child)
		return;
	if (priv->child) {
		GtkWidget *old = priv->child;
		priv->child = NULL;
		if (gtk_widget_get_parent(old) == GTK_WIDGET(self))
			gtk_widget_unparent(old);
	}
	if (child) {
		if (gtk_widget_get_parent(child)) {
			g_warning("adw_dialog_set_child: child already has a parent");
			return;
		}
		priv->child = child;
		gtk_widget_set_parent(child, GTK_WIDGET(self));
	}
	g_object_notify_by_pspec(G_OBJECT(self), dialog_props[DIALOG_PROP_CHILD]);
	dtk_adw_queue_update(GTK_WIDGET(self));
}

const char *adw_dialog_get_title(AdwDialog *self)
{
	g_return_val_if_fail(ADW_IS_DIALOG(self), NULL);
	return dialog_priv(self)->title;
}
void adw_dialog_set_title(AdwDialog *self, const char *title)
{
	g_return_if_fail(ADW_IS_DIALOG(self));
	AdwDialogPrivate *priv = dialog_priv(self);
	if (!title)
		title = "";
	if (g_strcmp0(priv->title, title) == 0)
		return;
	g_free(priv->title);
	priv->title = g_strdup(title);
	g_object_notify_by_pspec(G_OBJECT(self), dialog_props[DIALOG_PROP_TITLE]);
}
gboolean adw_dialog_get_can_close(AdwDialog *self)
{
	g_return_val_if_fail(ADW_IS_DIALOG(self), FALSE);
	return dialog_priv(self)->can_close;
}
void adw_dialog_set_can_close(AdwDialog *self, gboolean can_close)
{
	g_return_if_fail(ADW_IS_DIALOG(self));
	AdwDialogPrivate *priv = dialog_priv(self);
	can_close = can_close != FALSE;
	if (priv->can_close == can_close)
		return;
	priv->can_close = can_close;
	g_object_notify_by_pspec(G_OBJECT(self), dialog_props[DIALOG_PROP_CAN_CLOSE]);
}
int adw_dialog_get_content_width(AdwDialog *self)
{
	g_return_val_if_fail(ADW_IS_DIALOG(self), -1);
	return dialog_priv(self)->content_width;
}
void adw_dialog_set_content_width(AdwDialog *self, int content_width)
{
	g_return_if_fail(ADW_IS_DIALOG(self));
	if (content_width < -1)
		content_width = -1;
	AdwDialogPrivate *priv = dialog_priv(self);
	if (priv->content_width == content_width)
		return;
	priv->content_width = content_width;
	g_object_notify_by_pspec(G_OBJECT(self), dialog_props[DIALOG_PROP_CONTENT_WIDTH]);
	dtk_adw_queue_update(GTK_WIDGET(self));
}
int adw_dialog_get_content_height(AdwDialog *self)
{
	g_return_val_if_fail(ADW_IS_DIALOG(self), -1);
	return dialog_priv(self)->content_height;
}
void adw_dialog_set_content_height(AdwDialog *self, int content_height)
{
	g_return_if_fail(ADW_IS_DIALOG(self));
	if (content_height < -1)
		content_height = -1;
	AdwDialogPrivate *priv = dialog_priv(self);
	if (priv->content_height == content_height)
		return;
	priv->content_height = content_height;
	g_object_notify_by_pspec(G_OBJECT(self),
				 dialog_props[DIALOG_PROP_CONTENT_HEIGHT]);
	dtk_adw_queue_update(GTK_WIDGET(self));
}
gboolean adw_dialog_get_follows_content_size(AdwDialog *self)
{
	g_return_val_if_fail(ADW_IS_DIALOG(self), FALSE);
	return dialog_priv(self)->follows_content_size;
}
void adw_dialog_set_follows_content_size(AdwDialog *self, gboolean follows)
{
	g_return_if_fail(ADW_IS_DIALOG(self));
	AdwDialogPrivate *priv = dialog_priv(self);
	follows = follows != FALSE;
	if (priv->follows_content_size == follows)
		return;
	priv->follows_content_size = follows;
	g_object_notify_by_pspec(G_OBJECT(self),
				 dialog_props[DIALOG_PROP_FOLLOWS_CONTENT_SIZE]);
	dtk_adw_queue_update(GTK_WIDGET(self));
}
AdwDialogPresentationMode adw_dialog_get_presentation_mode(AdwDialog *self)
{
	g_return_val_if_fail(ADW_IS_DIALOG(self), ADW_DIALOG_AUTO);
	return dialog_priv(self)->presentation_mode;
}
void adw_dialog_set_presentation_mode(AdwDialog *self,
				      AdwDialogPresentationMode mode)
{
	g_return_if_fail(ADW_IS_DIALOG(self));
	if ((int)mode < ADW_DIALOG_AUTO || (int)mode > ADW_DIALOG_BOTTOM_SHEET)
		return;
	AdwDialogPrivate *priv = dialog_priv(self);
	if (priv->presentation_mode == mode)
		return;
	priv->presentation_mode = mode;
	if (dialog_update_presentation_mode(self, priv->alloc_width,
					    priv->alloc_height))
		gtk_widget_queue_draw(GTK_WIDGET(self));
	g_object_notify_by_pspec(G_OBJECT(self),
				 dialog_props[DIALOG_PROP_PRESENTATION_MODE]);
	dtk_adw_queue_update(GTK_WIDGET(self));
}
GtkWidget *adw_dialog_get_focus(AdwDialog *self)
{
	g_return_val_if_fail(ADW_IS_DIALOG(self), NULL);
	return dialog_priv(self)->focus_widget;
}
void adw_dialog_set_focus(AdwDialog *self, GtkWidget *focus)
{
	g_return_if_fail(ADW_IS_DIALOG(self));
	g_return_if_fail(!focus || GTK_IS_WIDGET(focus));
	AdwDialogPrivate *priv = dialog_priv(self);
	if (priv->focus_widget == focus)
		return;
	dtk_adw_clear_weak_ptr(&priv->focus_widget);
	priv->focus_widget = focus;
	if (focus)
		g_object_add_weak_pointer(G_OBJECT(focus),
					  (gpointer *)&priv->focus_widget);
	g_object_notify_by_pspec(G_OBJECT(self), dialog_props[DIALOG_PROP_FOCUS_WIDGET]);
	if (priv->presented)
		dialog_apply_focus(self);
}
GtkWidget *adw_dialog_get_default_widget(AdwDialog *self)
{
	g_return_val_if_fail(ADW_IS_DIALOG(self), NULL);
	return dialog_priv(self)->default_widget;
}
void adw_dialog_set_default_widget(AdwDialog *self, GtkWidget *widget)
{
	g_return_if_fail(ADW_IS_DIALOG(self));
	g_return_if_fail(!widget || GTK_IS_WIDGET(widget));
	AdwDialogPrivate *priv = dialog_priv(self);
	if (priv->default_widget == widget)
		return;
	dtk_adw_clear_weak_ptr(&priv->default_widget);
	priv->default_widget = widget;
	if (widget)
		g_object_add_weak_pointer(G_OBJECT(widget),
					  (gpointer *)&priv->default_widget);
	g_object_notify_by_pspec(G_OBJECT(self),
				 dialog_props[DIALOG_PROP_DEFAULT_WIDGET]);
}

gboolean adw_dialog_close(AdwDialog *self)
{
	g_return_val_if_fail(ADW_IS_DIALOG(self), FALSE);
	AdwDialogPrivate *priv = dialog_priv(self);
	if (!priv->presented)
		return FALSE;
	g_signal_emit(self, dialog_signals[DIALOG_SIG_CLOSE_ATTEMPT], 0);
	return !priv->presented;
}

void adw_dialog_force_close(AdwDialog *self)
{
	g_return_if_fail(ADW_IS_DIALOG(self));
	AdwDialogPrivate *priv = dialog_priv(self);
	if (!priv->presented)
		return;
	g_object_ref(self);
	GtkWindow *window = priv->window;
	if (window) {
		g_object_ref(window);
		dialog_emit_closing_ghost(self, window);
	}
	if (priv->timeline)
		dtk_timeline_stop(priv->timeline);
	priv->animating = FALSE;
	priv->anim_progress = 1.0;
	if (priv->content_layer) {
		dtk_layer_drop_surface(priv->content_layer);
		priv->content_layer_valid = FALSE;
	}
	priv->presented = FALSE;
	if (gtk_widget_get_visible(GTK_WIDGET(self)))
		gtk_widget_set_visible(GTK_WIDGET(self), FALSE);
	dtk_window_set_sheet_key_handler(GTK_WIDGET(self), NULL, NULL, NULL);
	if (window) {
		if (priv->window_destroy_handler) {
			g_signal_handler_disconnect(window,
						    priv->window_destroy_handler);
			priv->window_destroy_handler = 0;
		}
		g_object_remove_weak_pointer(G_OBJECT(window),
					     (gpointer *)&priv->window);
		priv->window = NULL;
		window_dialog_store_remove(window, self);
		dtk_window_dismiss_sheet(window, GTK_WIDGET(self));
		dialog_restore_focus(self, window);
	}
	g_signal_emit(self, dialog_signals[DIALOG_SIG_CLOSED], 0);
	if (window)
		g_object_unref(window);
	g_object_unref(self);
}

void adw_dialog_add_breakpoint(AdwDialog *self, AdwBreakpoint *breakpoint)
{
	g_return_if_fail(ADW_IS_DIALOG(self));
	g_return_if_fail(ADW_IS_BREAKPOINT(breakpoint));
	AdwDialogPrivate *priv = dialog_priv(self);
	g_ptr_array_add(priv->breakpoints, breakpoint);
}

AdwBreakpoint *adw_dialog_get_current_breakpoint(AdwDialog *self)
{
	g_return_val_if_fail(ADW_IS_DIALOG(self), NULL);
	return NULL;
}

void adw_dialog_present(AdwDialog *self, GtkWidget *parent)
{
	g_return_if_fail(ADW_IS_DIALOG(self));
	g_return_if_fail(GTK_IS_WIDGET(parent));
	AdwDialogPrivate *priv = dialog_priv(self);
	if (priv->presented)
		return;
	GtkWidget *w = parent;
	while (w && !GTK_IS_WINDOW(w))
		w = gtk_widget_get_parent(w);
	if (!w) {
		g_warning("adw_dialog_present: parent is not inside a GtkWindow");
		return;
	}
	GtkWindow *window = GTK_WINDOW(w);
	priv->window = window;
	g_object_add_weak_pointer(G_OBJECT(window), (gpointer *)&priv->window);
	priv->window_destroy_handler = g_signal_connect(
		window, "destroy", G_CALLBACK(dialog_window_destroyed), self);
	GtkWidget *focus = gtk_window_get_focus(window);
	if (focus) {
		priv->saved_focus = focus;
		g_object_add_weak_pointer(G_OBJECT(focus),
					  (gpointer *)&priv->saved_focus);
	}
	priv->presented = TRUE;
	int ww = gtk_widget_get_width(GTK_WIDGET(window));
	int wh = gtk_widget_get_height(GTK_WIDGET(window));
	if (ww <= 0 || wh <= 0) {
		int dw = 0, dh = 0;
		gtk_window_get_default_size(window, &dw, &dh);
		if (ww <= 0)
			ww = dw;
		if (wh <= 0)
			wh = dh;
	}
	dialog_update_presentation_mode(self, ww, wh);
	dtk_window_present_sheet(window, GTK_WIDGET(self));
	dtk_window_set_sheet_key_handler(GTK_WIDGET(self),
					 dialog_sheet_key_handler, self, NULL);
	dialog_apply_focus(self);
	window_dialog_store_add(window, self);
	dialog_start_enter_animation(self);
}
