/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK GtkSearchEntry — search entry wrapping an internal GtkEntry.
 *
 * Implements GtkEditable by delegation, paints a search icon and a clear
 * icon (placeholder glyphs), delays ::search-changed by search-delay, and
 * maps Escape to clear + ::stop-search.
 */
#include "gtk-private.h"
#include "gtk-keyboard-private.h"
#include "gtk-widgets-private.h"

#include <gtk/gtksearchentry.h>

#include <math.h>
#include <string.h>

struct _GtkSearchEntry {
	GtkWidget parent_instance;
};

typedef struct {
	GtkWidget *entry; /* internal GtkEntry child */
	char *placeholder;
	guint search_delay;
	guint changed_timer;
	GtkWidget *capture_widget; /* weak */
	GtkInputPurpose input_purpose;
	GtkInputHints input_hints;
	gboolean activates_default;
	gboolean editable;
} GtkSearchEntryPrivate;

static void search_editable_init(GtkEditableInterface *iface);

G_DEFINE_FINAL_TYPE_WITH_CODE(GtkSearchEntry, gtk_search_entry, GTK_TYPE_WIDGET,
			      G_ADD_PRIVATE(GtkSearchEntry)
			      G_IMPLEMENT_INTERFACE(GTK_TYPE_EDITABLE, search_editable_init))

typedef enum {
	PROP_SEARCH_0 = 1900,
	PROP_SEARCH_PLACEHOLDER,
	PROP_SEARCH_SEARCH_DELAY,
	PROP_SEARCH_KEY_CAPTURE,
	PROP_SEARCH_INPUT_PURPOSE,
	PROP_SEARCH_INPUT_HINTS,
	PROP_SEARCH_ACTIVATES_DEFAULT,
	PROP_SEARCH_EDITABLE,
	PROP_SEARCH_TEXT,
	PROP_SEARCH_WIDTH_CHARS,
	PROP_SEARCH_MAX_WIDTH_CHARS,
	PROP_SEARCH_XALIGN,
	PROP_SEARCH_ENABLE_UNDO,
	PROP_SEARCH_INPUT_INTERCEPTOR,
	PROP_SEARCH_CURSOR_POSITION,
	PROP_SEARCH_SELECTION_BOUND,
	PROP_SEARCH_COMPLETE_TEXT,
	N_SEARCH_PROPS
} SearchProp;

enum {
	SIG_SEARCH_CHANGED,
	SIG_SEARCH_ACTIVATE,
	SIG_SEARCH_SEARCH_CHANGED,
	SIG_SEARCH_NEXT_MATCH,
	SIG_SEARCH_PREVIOUS_MATCH,
	SIG_SEARCH_STOP_SEARCH,
	SIG_SEARCH_SEARCH_STARTED,
	N_SEARCH_SIGNALS
};

static GParamSpec *search_props[N_SEARCH_PROPS];
static guint search_signals[N_SEARCH_SIGNALS];

static GtkSearchEntryPrivate *search_priv(GtkSearchEntry *self)
{
	return g_type_instance_get_private((GTypeInstance *)self, GTK_TYPE_SEARCH_ENTRY);
}

static const char *search_text(GtkSearchEntry *self)
{
	GtkSearchEntryPrivate *priv = search_priv(self);
	if (!priv->entry)
		return "";
	return gtk_entry_get_text(GTK_ENTRY(priv->entry));
}

static void search_emit_search_changed_now(GtkSearchEntry *self)
{
	GtkSearchEntryPrivate *priv = search_priv(self);
	if (priv->changed_timer) {
		g_source_remove(priv->changed_timer);
		priv->changed_timer = 0;
	}
	g_signal_emit(self, search_signals[SIG_SEARCH_SEARCH_CHANGED], 0);
}

static gboolean search_changed_timeout(gpointer data)
{
	GtkSearchEntry *self = data;
	GtkSearchEntryPrivate *priv = search_priv(self);
	priv->changed_timer = 0;
	g_signal_emit(self, search_signals[SIG_SEARCH_SEARCH_CHANGED], 0);
	return G_SOURCE_REMOVE;
}

static void search_schedule_changed(GtkSearchEntry *self)
{
	GtkSearchEntryPrivate *priv = search_priv(self);
	if (priv->changed_timer) {
		g_source_remove(priv->changed_timer);
		priv->changed_timer = 0;
	}
	priv->changed_timer =
		g_timeout_add(priv->search_delay, search_changed_timeout, self);
}

static void on_inner_changed(GtkEntry *entry, gpointer data)
{
	(void)entry;
	GtkSearchEntry *self = data;
	GtkSearchEntryPrivate *priv = search_priv(self);
	g_signal_emit(self, search_signals[SIG_SEARCH_CHANGED], 0);
	g_object_notify_by_pspec(G_OBJECT(self), search_props[PROP_SEARCH_TEXT]);
	const char *text = search_text(self);
	if (!text || !*text)
		search_emit_search_changed_now(self);
	else
		search_schedule_changed(self);
	gtk_widget_queue_draw(GTK_WIDGET(self));
	(void)priv;
}

static void on_inner_notify(GObject *entry, GParamSpec *pspec, gpointer data)
{
	(void)entry;
	GtkSearchEntry *self = GTK_SEARCH_ENTRY(data);
	if (!pspec)
		return;
	const char *name = pspec->name;
	if (g_strcmp0(name, "cursor-position") == 0)
		g_object_notify_by_pspec(G_OBJECT(self), search_props[PROP_SEARCH_CURSOR_POSITION]);
	else if (g_strcmp0(name, "selection-bound") == 0)
		g_object_notify_by_pspec(G_OBJECT(self), search_props[PROP_SEARCH_SELECTION_BOUND]);
	else if (g_strcmp0(name, "complete-text") == 0)
		g_object_notify_by_pspec(G_OBJECT(self), search_props[PROP_SEARCH_COMPLETE_TEXT]);
}

static void on_inner_activate(GtkEntry *entry, gpointer data)
{
	(void)entry;
	GtkSearchEntry *self = data;
	g_signal_emit(self, search_signals[SIG_SEARCH_ACTIVATE], 0);
}

static void search_editable_do_insert_text(GtkEditable *editable, const char *text, int length,
					   int *position)
{
	GtkSearchEntryPrivate *priv = search_priv(GTK_SEARCH_ENTRY(editable));
	gtk_editable_insert_text(GTK_EDITABLE(priv->entry), text, length, position);
}

static void search_editable_do_delete_text(GtkEditable *editable, int start_pos, int end_pos)
{
	GtkSearchEntryPrivate *priv = search_priv(GTK_SEARCH_ENTRY(editable));
	gtk_editable_delete_text(GTK_EDITABLE(priv->entry), start_pos, end_pos);
}

static const char *search_editable_get_text(GtkEditable *editable)
{
	return search_text(GTK_SEARCH_ENTRY(editable));
}

static gboolean search_editable_get_selection_bounds(GtkEditable *editable, int *start_pos,
						     int *end_pos)
{
	GtkSearchEntryPrivate *priv = search_priv(GTK_SEARCH_ENTRY(editable));
	return gtk_editable_get_selection_bounds(GTK_EDITABLE(priv->entry), start_pos, end_pos);
}

static void search_editable_set_selection_bounds(GtkEditable *editable, int start_pos,
						 int end_pos)
{
	GtkSearchEntryPrivate *priv = search_priv(GTK_SEARCH_ENTRY(editable));
	gtk_editable_select_region(GTK_EDITABLE(priv->entry), start_pos, end_pos);
}

static GtkEditable *search_editable_get_delegate(GtkEditable *editable)
{
	GtkSearchEntryPrivate *priv = search_priv(GTK_SEARCH_ENTRY(editable));
	return GTK_EDITABLE(priv->entry);
}

static char *search_editable_get_complete_text(GtkEditable *editable)
{
	return g_strdup(search_text(GTK_SEARCH_ENTRY(editable)));
}

static void search_editable_init(GtkEditableInterface *iface)
{
	iface->get_text = search_editable_get_text;
	iface->do_insert_text = search_editable_do_insert_text;
	iface->do_delete_text = search_editable_do_delete_text;
	iface->get_selection_bounds = search_editable_get_selection_bounds;
	iface->set_selection_bounds = search_editable_set_selection_bounds;
	iface->get_delegate = search_editable_get_delegate;
	iface->get_complete_text = search_editable_get_complete_text;
}

/* ------------------------------------------------------------------ */
/* Properties                                                          */
/* ------------------------------------------------------------------ */

static void search_set_key_capture(GtkSearchEntry *self, GtkWidget *widget)
{
	GtkSearchEntryPrivate *priv = search_priv(self);
	if (priv->capture_widget == widget)
		return;
	if (priv->capture_widget) {
		g_object_remove_weak_pointer(G_OBJECT(priv->capture_widget),
					     (gpointer *)&priv->capture_widget);
		priv->capture_widget = NULL;
	}
	if (widget) {
		priv->capture_widget = widget;
		g_object_add_weak_pointer(G_OBJECT(widget), (gpointer *)&priv->capture_widget);
	}
	g_object_notify_by_pspec(G_OBJECT(self), search_props[PROP_SEARCH_KEY_CAPTURE]);
}

static void gtk_search_entry_set_property(GObject *object, guint prop_id, const GValue *value,
					  GParamSpec *pspec)
{
	GtkSearchEntry *self = GTK_SEARCH_ENTRY(object);
	GtkSearchEntryPrivate *priv = search_priv(self);
	(void)pspec;
	switch (prop_id) {
	case PROP_SEARCH_PLACEHOLDER:
		gtk_search_entry_set_placeholder_text(self, g_value_get_string(value));
		break;
	case PROP_SEARCH_SEARCH_DELAY:
		gtk_search_entry_set_search_delay(self, g_value_get_uint(value));
		break;
	case PROP_SEARCH_KEY_CAPTURE:
		search_set_key_capture(self, g_value_get_object(value));
		break;
	case PROP_SEARCH_INPUT_PURPOSE:
		gtk_search_entry_set_input_purpose(self, (GtkInputPurpose)g_value_get_int(value));
		break;
	case PROP_SEARCH_INPUT_HINTS:
		gtk_search_entry_set_input_hints(self, (GtkInputHints)g_value_get_int(value));
		break;
	case PROP_SEARCH_ACTIVATES_DEFAULT:
		priv->activates_default = g_value_get_boolean(value) != FALSE;
		break;
	case PROP_SEARCH_EDITABLE:
		priv->editable = g_value_get_boolean(value) != FALSE;
		if (priv->entry)
			gtk_entry_set_editable(GTK_ENTRY(priv->entry), priv->editable);
		break;
	case PROP_SEARCH_TEXT:
		if (priv->entry)
			gtk_entry_set_text(GTK_ENTRY(priv->entry),
					   g_value_get_string(value) ? g_value_get_string(value) : "");
		break;
	case PROP_SEARCH_WIDTH_CHARS:
		if (priv->entry)
			gtk_editable_set_width_chars(GTK_EDITABLE(priv->entry),
						     g_value_get_int(value));
		break;
	case PROP_SEARCH_MAX_WIDTH_CHARS:
		if (priv->entry)
			gtk_editable_set_max_width_chars(GTK_EDITABLE(priv->entry),
							 g_value_get_int(value));
		break;
	case PROP_SEARCH_XALIGN:
		if (priv->entry)
			gtk_editable_set_alignment(GTK_EDITABLE(priv->entry),
						   g_value_get_float(value));
		break;
	case PROP_SEARCH_ENABLE_UNDO:
		if (priv->entry)
			gtk_editable_set_enable_undo(GTK_EDITABLE(priv->entry),
						     g_value_get_boolean(value));
		break;
	case PROP_SEARCH_INPUT_INTERCEPTOR:
		if (priv->entry)
			gtk_editable_set_input_interceptor(GTK_EDITABLE(priv->entry),
							   g_value_get_object(value));
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
		break;
	}
}

static void gtk_search_entry_get_property(GObject *object, guint prop_id, GValue *value,
					  GParamSpec *pspec)
{
	GtkSearchEntry *self = GTK_SEARCH_ENTRY(object);
	GtkSearchEntryPrivate *priv = search_priv(self);
	(void)pspec;
	switch (prop_id) {
	case PROP_SEARCH_PLACEHOLDER:
		g_value_set_string(value, priv->placeholder);
		break;
	case PROP_SEARCH_SEARCH_DELAY:
		g_value_set_uint(value, priv->search_delay);
		break;
	case PROP_SEARCH_KEY_CAPTURE:
		g_value_set_object(value, priv->capture_widget);
		break;
	case PROP_SEARCH_INPUT_PURPOSE:
		g_value_set_int(value, (int)priv->input_purpose);
		break;
	case PROP_SEARCH_INPUT_HINTS:
		g_value_set_int(value, (int)priv->input_hints);
		break;
	case PROP_SEARCH_ACTIVATES_DEFAULT:
		g_value_set_boolean(value, priv->activates_default);
		break;
	case PROP_SEARCH_EDITABLE:
		g_value_set_boolean(value, priv->editable);
		break;
	case PROP_SEARCH_TEXT:
		g_value_set_string(value, search_text(self));
		break;
	case PROP_SEARCH_WIDTH_CHARS:
		g_value_set_int(value, priv->entry ?
			gtk_editable_get_width_chars(GTK_EDITABLE(priv->entry)) : -1);
		break;
	case PROP_SEARCH_MAX_WIDTH_CHARS:
		g_value_set_int(value, priv->entry ?
			gtk_editable_get_max_width_chars(GTK_EDITABLE(priv->entry)) : -1);
		break;
	case PROP_SEARCH_XALIGN:
		g_value_set_float(value, priv->entry ?
			gtk_editable_get_alignment(GTK_EDITABLE(priv->entry)) : 0.0f);
		break;
	case PROP_SEARCH_ENABLE_UNDO:
		g_value_set_boolean(value, priv->entry ?
			gtk_editable_get_enable_undo(GTK_EDITABLE(priv->entry)) : FALSE);
		break;
	case PROP_SEARCH_INPUT_INTERCEPTOR:
		g_value_set_object(value, priv->entry ?
			gtk_editable_get_input_interceptor(GTK_EDITABLE(priv->entry)) : NULL);
		break;
	case PROP_SEARCH_CURSOR_POSITION: {
		int start = 0, end = 0;
		if (priv->entry)
			gtk_editable_get_selection_bounds(GTK_EDITABLE(priv->entry),
							  &start, &end);
		g_value_set_int(value, end);
		break;
	}
	case PROP_SEARCH_SELECTION_BOUND: {
		int start = 0, end = 0;
		if (priv->entry)
			gtk_editable_get_selection_bounds(GTK_EDITABLE(priv->entry),
							  &start, &end);
		g_value_set_int(value, start);
		break;
	}
	case PROP_SEARCH_COMPLETE_TEXT: {
		char *text = priv->entry ?
			gtk_editable_get_complete_text(GTK_EDITABLE(priv->entry)) :
			g_strdup("");
		g_value_take_string(value, text);
		break;
	}
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
		break;
	}
}

/* ------------------------------------------------------------------ */
/* Layout and painting                                                 */
/* ------------------------------------------------------------------ */

#define SEARCH_ICON_WIDTH 24

static void gtk_search_entry_measure(GtkWidget *widget, GtkOrientation orientation,
				     int for_size, int *minimum, int *natural,
				     int *minimum_baseline, int *natural_baseline)
{
	GtkSearchEntryPrivate *priv = search_priv(GTK_SEARCH_ENTRY(widget));
	int cmin = 0, cnat = 0, cmin_b = -1, cnat_b = -1;
	if (priv->entry)
		gtk_widget_measure(priv->entry, orientation,
				   orientation == GTK_ORIENTATION_VERTICAL && for_size >= 0 ?
					   for_size - 2 * SEARCH_ICON_WIDTH > 0 ?
						   for_size - 2 * SEARCH_ICON_WIDTH :
						   0 :
					   for_size,
				   &cmin, &cnat, &cmin_b, &cnat_b);
	const DtkCssStyle *style = dtk_widget_get_css_style(widget);
	int floor_w = 60, floor_h = 34;
	dtk_wx_min_size(widget, 60, 34, &floor_w, &floor_h);
	if (orientation == GTK_ORIENTATION_HORIZONTAL) {
		int min = cmin + 2 * SEARCH_ICON_WIDTH;
		int nat = cnat + 2 * SEARCH_ICON_WIDTH;
		if (min < floor_w && floor_w > 0)
			min = floor_w;
		if (nat < min)
			nat = min;
		*minimum = min;
		*natural = nat;
	} else {
		int min = cmin;
		int nat = cnat;
		if (min < floor_h)
			min = floor_h;
		if (nat < min)
			nat = min;
		*minimum = min;
		*natural = nat;
	}
	(void)style;
	if (minimum_baseline)
		*minimum_baseline = minimum_baseline ? -1 : -1;
	if (natural_baseline)
		*natural_baseline = -1;
}

static void gtk_search_entry_size_allocate(GtkWidget *widget, int width, int height,
					   int baseline)
{
	GtkSearchEntryPrivate *priv = search_priv(GTK_SEARCH_ENTRY(widget));
	if (!priv->entry)
		return;
	int x = SEARCH_ICON_WIDTH;
	int w = width - 2 * SEARCH_ICON_WIDTH;
	if (w < 0)
		w = 0;
	dtk_widget_layout_child(widget, priv->entry, x, 0, w, height, baseline);
}

static void draw_magnifier(GtkSnapshot *snapshot, float x, float y, const GdkRGBA *color)
{
	GdkRGBA c = *color;
	c.alpha *= 0.7f;
	/* Simple magnifier placeholder: ring blocks and diagonal handle. */
	gtk_snapshot_append_color(snapshot, &c, &GRAPHENE_RECT_INIT(x + 1.0f, y + 2.0f, 8.0f, 2.0f));
	gtk_snapshot_append_color(snapshot, &c, &GRAPHENE_RECT_INIT(x + 1.0f, y + 9.0f, 8.0f, 2.0f));
	gtk_snapshot_append_color(snapshot, &c, &GRAPHENE_RECT_INIT(x + 1.0f, y + 3.0f, 2.0f, 7.0f));
	gtk_snapshot_append_color(snapshot, &c, &GRAPHENE_RECT_INIT(x + 7.0f, y + 3.0f, 2.0f, 7.0f));
	gtk_snapshot_append_color(snapshot, &c, &GRAPHENE_RECT_INIT(x + 8.0f, y + 9.0f, 2.0f, 2.0f));
	gtk_snapshot_append_color(snapshot, &c, &GRAPHENE_RECT_INIT(x + 9.0f, y + 10.0f, 2.0f, 2.0f));
	gtk_snapshot_append_color(snapshot, &c, &GRAPHENE_RECT_INIT(x + 10.0f, y + 11.0f, 2.0f, 2.0f));
}

static void gtk_search_entry_snapshot(GtkWidget *widget, GtkSnapshot *snapshot)
{
	GtkSearchEntry *self = GTK_SEARCH_ENTRY(widget);
	GtkSearchEntryPrivate *priv = search_priv(self);
	const DtkStyle *style = dtk_style_get();
	GtkStateFlags state = gtk_widget_get_state_flags(widget);
	gboolean insensitive = !gtk_widget_is_sensitive(widget) ||
			       (state & GTK_STATE_FLAG_INSENSITIVE) != 0;
	guint32 bg = insensitive ? style->button_disabled_bg : style->button_bg;
	guint32 border = insensitive ? style->button_disabled_border : style->button_border;
	/* Reflect focus of the internal entry in the outer frame. */
	if (priv->entry && gtk_widget_has_focus(priv->entry))
		border = style->accent;
	dtk_wx_paint_box(widget, snapshot, (float)style->radius, bg, border);
	int w = gtk_widget_get_width(widget);
	int h = gtk_widget_get_height(widget);
	if (w <= 0 || h <= 0)
		return;
	dtk_widget_snapshot_children(widget, snapshot);
	GdkRGBA color;
	gtk_widget_get_color(widget, &color);
	if (insensitive)
		color.alpha *= 0.6f;
	float icon_y = roundf((float)h * 0.5f) - 8.0f;
	if (icon_y < 0.0f)
		icon_y = 0.0f;
	draw_magnifier(snapshot, 8.0f, icon_y, &color);
	const char *text = search_text(self);
	if (text && *text) {
		GdkRGBA xc = color;
		xc.alpha *= 0.7f;
		gtk_snapshot_append_color(snapshot, &xc,
					  &GRAPHENE_RECT_INIT((float)(w - SEARCH_ICON_WIDTH + 2),
							       icon_y + 4.0f, 2.0f, 10.0f));
		gtk_snapshot_append_color(snapshot, &xc,
					  &GRAPHENE_RECT_INIT((float)(w - SEARCH_ICON_WIDTH + 8),
							       icon_y + 4.0f, 2.0f, 10.0f));
		gtk_snapshot_append_color(snapshot, &xc,
					  &GRAPHENE_RECT_INIT((float)(w - SEARCH_ICON_WIDTH + 4),
							       icon_y + 4.0f, 2.0f, 2.0f));
		gtk_snapshot_append_color(snapshot, &xc,
					  &GRAPHENE_RECT_INIT((float)(w - SEARCH_ICON_WIDTH + 4),
							       icon_y + 7.0f, 2.0f, 2.0f));
		gtk_snapshot_append_color(snapshot, &xc,
					  &GRAPHENE_RECT_INIT((float)(w - SEARCH_ICON_WIDTH + 4),
							       icon_y + 11.0f, 2.0f, 2.0f));
	}
}

/* ------------------------------------------------------------------ */
/* Input                                                               */
/* ------------------------------------------------------------------ */

static void search_clear_text(GtkSearchEntry *self)
{
	GtkSearchEntryPrivate *priv = search_priv(self);
	if (priv->entry)
		gtk_entry_set_text(GTK_ENTRY(priv->entry), "");
}

static gboolean search_key_handler(GtkWidget *widget, GdkEvent *event, gpointer data)
{
	(void)data;
	GtkSearchEntry *self = GTK_SEARCH_ENTRY(widget);
	if (gdk_event_get_event_type(event) != GDK_KEY_PRESS)
		return FALSE;
	guint keyval = gdk_key_event_get_keyval(event);
	GdkModifierType modifiers = gdk_event_get_modifier_state(event);
	if (keyval == GDK_KEY_Escape) {
		const char *text = search_text(self);
		if (text && *text)
			search_clear_text(self);
		g_signal_emit(self, search_signals[SIG_SEARCH_STOP_SEARCH], 0);
		return TRUE;
	}
	if ((modifiers & GDK_CONTROL_MASK) && (keyval == 'g' || keyval == 'G')) {
		if (modifiers & GDK_SHIFT_MASK)
			g_signal_emit(self, search_signals[SIG_SEARCH_PREVIOUS_MATCH], 0);
		else
			g_signal_emit(self, search_signals[SIG_SEARCH_NEXT_MATCH], 0);
		return TRUE;
	}
	return FALSE;
}

static gboolean gtk_search_entry_pointer_press(GtkWidget *widget, double x, double y)
{
	(void)y;
	if (!gtk_widget_is_sensitive(widget))
		return FALSE;
	if (!gtk_widget_contains(widget, x, y))
		return FALSE;
	GtkSearchEntry *self = GTK_SEARCH_ENTRY(widget);
	GtkSearchEntryPrivate *priv = search_priv(self);
	int w = gtk_widget_get_width(widget);
	const char *text = search_text(self);
	if (x >= (double)(w - SEARCH_ICON_WIDTH)) {
		if (text && *text)
			search_clear_text(self);
		else if (priv->entry)
			gtk_widget_grab_focus(priv->entry);
		return TRUE;
	}
	if (priv->entry)
		gtk_widget_grab_focus(priv->entry);
	return TRUE;
}

/* ------------------------------------------------------------------ */
/* GObject lifecycle                                                   */
/* ------------------------------------------------------------------ */

static void gtk_search_entry_dispose(GObject *object)
{
	GtkSearchEntry *self = GTK_SEARCH_ENTRY(object);
	GtkSearchEntryPrivate *priv = search_priv(self);
	if (priv->changed_timer) {
		g_source_remove(priv->changed_timer);
		priv->changed_timer = 0;
	}
	search_set_key_capture(self, NULL);
	if (priv->entry) {
		GtkWidget *entry = priv->entry;
		priv->entry = NULL;
		gtk_widget_unparent(entry);
	}
	G_OBJECT_CLASS(gtk_search_entry_parent_class)->dispose(object);
}

static void gtk_search_entry_finalize(GObject *object)
{
	GtkSearchEntryPrivate *priv = search_priv(GTK_SEARCH_ENTRY(object));
	g_free(priv->placeholder);
	priv->placeholder = NULL;
	G_OBJECT_CLASS(gtk_search_entry_parent_class)->finalize(object);
}

static void gtk_search_entry_class_init(GtkSearchEntryClass *klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS(klass);
	GtkWidgetClass *widget_class = GTK_WIDGET_CLASS(klass);
	object_class->set_property = gtk_search_entry_set_property;
	object_class->get_property = gtk_search_entry_get_property;
	object_class->dispose = gtk_search_entry_dispose;
	object_class->finalize = gtk_search_entry_finalize;
	widget_class->measure = gtk_search_entry_measure;
	widget_class->size_allocate = gtk_search_entry_size_allocate;
	widget_class->snapshot = gtk_search_entry_snapshot;
	widget_class->pointer_press = gtk_search_entry_pointer_press;
	gtk_widget_class_set_css_name(widget_class, "entry");

	search_props[PROP_SEARCH_PLACEHOLDER] =
		g_param_spec_string("placeholder-text", "Placeholder", "Placeholder text", NULL,
				    G_PARAM_READWRITE);
	search_props[PROP_SEARCH_SEARCH_DELAY] =
		g_param_spec_uint("search-delay", "Search delay", "Search delay in ms", 0,
				  60000, 150, G_PARAM_READWRITE);
	search_props[PROP_SEARCH_KEY_CAPTURE] =
		g_param_spec_object("key-capture-widget", "Key capture widget",
				    "Widget whose keys are captured", GTK_TYPE_WIDGET,
				    G_PARAM_READWRITE);
	search_props[PROP_SEARCH_INPUT_PURPOSE] =
		g_param_spec_int("input-purpose", "Input purpose", "Input purpose",
				 GTK_INPUT_PURPOSE_FREE_FORM, GTK_INPUT_PURPOSE_TERMINAL,
				 GTK_INPUT_PURPOSE_FREE_FORM, G_PARAM_READWRITE);
	search_props[PROP_SEARCH_INPUT_HINTS] =
		g_param_spec_int("input-hints", "Input hints", "Input hints", 0, 0x7fffffff,
				 GTK_INPUT_HINT_NONE, G_PARAM_READWRITE);
	search_props[PROP_SEARCH_ACTIVATES_DEFAULT] =
		g_param_spec_boolean("activates-default", "Activates default",
				     "Activate default on Enter", FALSE, G_PARAM_READWRITE);
	search_props[PROP_SEARCH_EDITABLE] =
		g_param_spec_boolean("editable", "Editable", "Whether text is editable", TRUE,
				     G_PARAM_READWRITE);
	search_props[PROP_SEARCH_TEXT] =
		g_param_spec_string("text", "Text", "The entry text", "", G_PARAM_READWRITE);
	search_props[PROP_SEARCH_WIDTH_CHARS] =
		g_param_spec_int("width-chars", "Width chars", "Width in characters", -1,
				 10000, -1, G_PARAM_READWRITE);
	search_props[PROP_SEARCH_MAX_WIDTH_CHARS] =
		g_param_spec_int("max-width-chars", "Max width chars", "Maximum width in chars",
				 -1, 10000, -1, G_PARAM_READWRITE);
	search_props[PROP_SEARCH_XALIGN] =
		g_param_spec_float("xalign", "X align", "Horizontal alignment", 0.0f, 1.0f,
				   0.0f, G_PARAM_READWRITE);
	search_props[PROP_SEARCH_ENABLE_UNDO] =
		g_param_spec_boolean("enable-undo", "Enable undo", "Enable undo", FALSE,
				     G_PARAM_READWRITE);
	search_props[PROP_SEARCH_INPUT_INTERCEPTOR] =
		g_param_spec_object("input-interceptor", "Input interceptor",
				    "Input interceptor", GTK_TYPE_WIDGET, G_PARAM_READWRITE);
	search_props[PROP_SEARCH_CURSOR_POSITION] =
		g_param_spec_int("cursor-position", "Cursor position", "Cursor position", 0,
				 G_MAXINT, 0, G_PARAM_READABLE);
	search_props[PROP_SEARCH_SELECTION_BOUND] =
		g_param_spec_int("selection-bound", "Selection bound", "Selection bound", 0,
				 G_MAXINT, 0, G_PARAM_READABLE);
	search_props[PROP_SEARCH_COMPLETE_TEXT] =
		g_param_spec_string("complete-text", "Complete text", "Complete text", "",
				    G_PARAM_READABLE);
	g_object_class_install_properties(object_class, N_SEARCH_PROPS, search_props);

	search_signals[SIG_SEARCH_CHANGED] =
		g_signal_new("changed", GTK_TYPE_SEARCH_ENTRY, G_SIGNAL_RUN_LAST, 0, NULL, NULL, NULL,
			     G_TYPE_NONE, 0);
	search_signals[SIG_SEARCH_ACTIVATE] =
		g_signal_new("activate", GTK_TYPE_SEARCH_ENTRY,
			     G_SIGNAL_RUN_LAST | G_SIGNAL_ACTION, 0, NULL, NULL, NULL, G_TYPE_NONE,
			     0);
	search_signals[SIG_SEARCH_SEARCH_CHANGED] =
		g_signal_new("search-changed", GTK_TYPE_SEARCH_ENTRY, G_SIGNAL_RUN_LAST, 0, NULL,
			     NULL, NULL, G_TYPE_NONE, 0);
	search_signals[SIG_SEARCH_NEXT_MATCH] =
		g_signal_new("next-match", GTK_TYPE_SEARCH_ENTRY,
			     G_SIGNAL_RUN_LAST | G_SIGNAL_ACTION, 0, NULL, NULL, NULL, G_TYPE_NONE,
			     0);
	search_signals[SIG_SEARCH_PREVIOUS_MATCH] =
		g_signal_new("previous-match", GTK_TYPE_SEARCH_ENTRY,
			     G_SIGNAL_RUN_LAST | G_SIGNAL_ACTION, 0, NULL, NULL, NULL, G_TYPE_NONE,
			     0);
	search_signals[SIG_SEARCH_STOP_SEARCH] =
		g_signal_new("stop-search", GTK_TYPE_SEARCH_ENTRY,
			     G_SIGNAL_RUN_LAST | G_SIGNAL_ACTION, 0, NULL, NULL, NULL, G_TYPE_NONE,
			     0);
	search_signals[SIG_SEARCH_SEARCH_STARTED] =
		g_signal_new("search-started", GTK_TYPE_SEARCH_ENTRY, G_SIGNAL_RUN_LAST, 0, NULL,
			     NULL, NULL, G_TYPE_NONE, 0);
}

static void gtk_search_entry_init(GtkSearchEntry *self)
{
	GtkSearchEntryPrivate *priv = search_priv(self);
	priv->search_delay = 150;
	priv->input_purpose = GTK_INPUT_PURPOSE_FREE_FORM;
	priv->input_hints = GTK_INPUT_HINT_NONE;
	priv->activates_default = FALSE;
	priv->editable = TRUE;
	gtk_widget_add_css_class(GTK_WIDGET(self), "search");
	priv->entry = gtk_entry_new();
	gtk_widget_set_css_name(priv->entry, "searchentry-text");
	gtk_entry_set_has_frame(GTK_ENTRY(priv->entry), FALSE);
	gtk_widget_set_hexpand(priv->entry, TRUE);
	gtk_widget_set_parent(priv->entry, GTK_WIDGET(self));
	g_signal_connect(priv->entry, "changed", G_CALLBACK(on_inner_changed), self);
	g_signal_connect(priv->entry, "activate", G_CALLBACK(on_inner_activate), self);
	g_signal_connect(priv->entry, "notify::cursor-position",
			 G_CALLBACK(on_inner_notify), self);
	g_signal_connect(priv->entry, "notify::selection-bound",
			 G_CALLBACK(on_inner_notify), self);
	g_signal_connect(priv->entry, "notify::complete-text",
			 G_CALLBACK(on_inner_notify), self);
	dtk_widget_set_key_handler(GTK_WIDGET(self), search_key_handler, NULL);
}

/* ------------------------------------------------------------------ */
/* Public API                                                          */
/* ------------------------------------------------------------------ */

GtkWidget *gtk_search_entry_new(void)
{
	return g_object_new(GTK_TYPE_SEARCH_ENTRY, NULL);
}

void gtk_search_entry_set_key_capture_widget(GtkSearchEntry *entry, GtkWidget *widget)
{
	g_return_if_fail(GTK_IS_SEARCH_ENTRY(entry));
	g_return_if_fail(widget == NULL || GTK_IS_WIDGET(widget));
	search_set_key_capture(entry, widget);
}

GtkWidget *gtk_search_entry_get_key_capture_widget(GtkSearchEntry *entry)
{
	g_return_val_if_fail(GTK_IS_SEARCH_ENTRY(entry), NULL);
	return search_priv(entry)->capture_widget;
}

void gtk_search_entry_set_search_delay(GtkSearchEntry *entry, guint delay)
{
	g_return_if_fail(GTK_IS_SEARCH_ENTRY(entry));
	GtkSearchEntryPrivate *priv = search_priv(entry);
	if (priv->search_delay == delay)
		return;
	priv->search_delay = delay;
	const char *text = search_text(entry);
	if (text && *text)
		search_schedule_changed(entry);
	g_object_notify_by_pspec(G_OBJECT(entry), search_props[PROP_SEARCH_SEARCH_DELAY]);
}

guint gtk_search_entry_get_search_delay(GtkSearchEntry *entry)
{
	g_return_val_if_fail(GTK_IS_SEARCH_ENTRY(entry), 0);
	return search_priv(entry)->search_delay;
}

void gtk_search_entry_set_placeholder_text(GtkSearchEntry *entry, const char *text)
{
	g_return_if_fail(GTK_IS_SEARCH_ENTRY(entry));
	GtkSearchEntryPrivate *priv = search_priv(entry);
	if (g_strcmp0(priv->placeholder, text) == 0)
		return;
	g_free(priv->placeholder);
	priv->placeholder = g_strdup(text);
	if (priv->entry)
		gtk_entry_set_placeholder_text(GTK_ENTRY(priv->entry), text);
	g_object_notify_by_pspec(G_OBJECT(entry), search_props[PROP_SEARCH_PLACEHOLDER]);
	gtk_widget_queue_draw(GTK_WIDGET(entry));
}

const char *gtk_search_entry_get_placeholder_text(GtkSearchEntry *entry)
{
	g_return_val_if_fail(GTK_IS_SEARCH_ENTRY(entry), NULL);
	return search_priv(entry)->placeholder;
}

void gtk_search_entry_set_input_purpose(GtkSearchEntry *entry, GtkInputPurpose purpose)
{
	g_return_if_fail(GTK_IS_SEARCH_ENTRY(entry));
	GtkSearchEntryPrivate *priv = search_priv(entry);
	if (priv->input_purpose == purpose)
		return;
	priv->input_purpose = purpose;
	g_object_notify_by_pspec(G_OBJECT(entry), search_props[PROP_SEARCH_INPUT_PURPOSE]);
}

GtkInputPurpose gtk_search_entry_get_input_purpose(GtkSearchEntry *entry)
{
	g_return_val_if_fail(GTK_IS_SEARCH_ENTRY(entry), GTK_INPUT_PURPOSE_FREE_FORM);
	return search_priv(entry)->input_purpose;
}

void gtk_search_entry_set_input_hints(GtkSearchEntry *entry, GtkInputHints hints)
{
	g_return_if_fail(GTK_IS_SEARCH_ENTRY(entry));
	GtkSearchEntryPrivate *priv = search_priv(entry);
	if (priv->input_hints == hints)
		return;
	priv->input_hints = hints;
	g_object_notify_by_pspec(G_OBJECT(entry), search_props[PROP_SEARCH_INPUT_HINTS]);
}

GtkInputHints gtk_search_entry_get_input_hints(GtkSearchEntry *entry)
{
	g_return_val_if_fail(GTK_IS_SEARCH_ENTRY(entry), GTK_INPUT_HINT_NONE);
	return search_priv(entry)->input_hints;
}
