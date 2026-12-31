/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK GtkDropDown — model-backed selection widget with an in-window popover
 * list, built-in item text rendering, expression evaluation and factory
 * storage.
 */
#include "gtk-private.h"
#include "gtk-icon-private.h"
#include "gtk-keyboard-private.h"
#include "gtk-widgets-private.h"

#include <gtk/gtkdropdown.h>

#include <math.h>
#include <string.h>

/* ------------------------------------------------------------------ */
/* GtkDropDown and internal popover list widget                        */
/* ------------------------------------------------------------------ */

struct _GtkDropDown {
	GtkWidget parent_instance;
};

typedef struct {
	GListModel *model; /* owned */
	gulong model_handler;
	GtkExpression *expression; /* owned */
	GtkListItemFactory *factory;
	GtkListItemFactory *list_factory;
	GtkListItemFactory *header_factory;
	guint selected;
	gboolean enable_search;
	gboolean show_arrow;
	GtkStringFilterMatchMode search_match_mode;
	GtkWidget *popover; /* overlay child, owned through parent */
	GtkWidget *list;    /* child of popover contents */
	GObject *selected_item; /* owned ref to the current item */
} GtkDropDownPrivate;

static GParamSpec *dropdown_props[11];
enum {
	DPROP_0 = 0,
	DPROP_MODEL,
	DPROP_SELECTED,
	DPROP_SELECTED_ITEM,
	DPROP_EXPRESSION,
	DPROP_FACTORY,
	DPROP_LIST_FACTORY,
	DPROP_HEADER_FACTORY,
	DPROP_ENABLE_SEARCH,
	DPROP_SHOW_ARROW,
	DPROP_SEARCH_MATCH_MODE,
	N_DROPDOWN_PROPS
};

static GtkDropDownPrivate *dropdown_priv(GtkDropDown *self)
{
	return g_type_instance_get_private((GTypeInstance *)self, GTK_TYPE_DROP_DOWN);
}

static guint dropdown_n_items(GtkDropDown *self)
{
	GtkDropDownPrivate *priv = dropdown_priv(self);
	return priv->model ? g_list_model_get_n_items(priv->model) : 0;
}

static char *dropdown_item_text(GtkDropDown *self, gpointer item)
{
	GtkDropDownPrivate *priv = dropdown_priv(self);
	if (!item)
		return g_strdup("");
	if (priv->expression) {
		GValue value = G_VALUE_INIT;
		if (gtk_expression_evaluate(priv->expression, item, &value)) {
			if (G_VALUE_HOLDS_STRING(&value)) {
				char *result = g_strdup(g_value_get_string(&value));
				g_value_unset(&value);
				return result;
			}
			if (G_VALUE_HOLDS_OBJECT(&value) &&
			    GTK_IS_STRING_OBJECT(g_value_get_object(&value))) {
				char *result =
					g_strdup(gtk_string_object_get_string(
						GTK_STRING_OBJECT(g_value_get_object(&value))));
				g_value_unset(&value);
				return result;
			}
			g_value_unset(&value);
		}
	}
	if (GTK_IS_STRING_OBJECT(item))
		return g_strdup(gtk_string_object_get_string(GTK_STRING_OBJECT(item)));
	if (G_IS_OBJECT(item)) {
		GObject *object = G_OBJECT(item);
		GParamSpec *pspec =
			g_object_class_find_property(G_OBJECT_GET_CLASS(object), "string");
		if (pspec && pspec->value_type == G_TYPE_STRING) {
			GValue value = G_VALUE_INIT;
			g_value_init(&value, G_TYPE_STRING);
			g_object_get_property(object, "string", &value);
			char *result = g_strdup(g_value_get_string(&value));
			g_value_unset(&value);
			return result;
		}
		return g_strdup(G_OBJECT_TYPE_NAME(object));
	}
	return g_strdup("");
}

static char *dropdown_selected_text(GtkDropDown *self)
{
	GtkDropDownPrivate *priv = dropdown_priv(self);
	if (!priv->model || priv->selected == GTK_INVALID_LIST_POSITION)
		return g_strdup("");
	gpointer item = g_list_model_get_item(priv->model, priv->selected);
	if (!item)
		return g_strdup("");
	char *text = dropdown_item_text(self, item);
	g_object_unref(item);
	return text;
}

static void dropdown_refresh_selected_item(GtkDropDown *self)
{
	GtkDropDownPrivate *priv = dropdown_priv(self);
	GObject *item = NULL;
	if (priv->model && priv->selected != GTK_INVALID_LIST_POSITION &&
	    priv->selected < g_list_model_get_n_items(priv->model)) {
		gpointer raw = g_list_model_get_item(priv->model, priv->selected);
		if (raw && G_IS_OBJECT(raw))
			item = G_OBJECT(raw);
		else if (raw)
			g_free(raw);
	}
	if (priv->selected_item == item) {
		g_clear_object(&item);
		return;
	}
	g_clear_object(&priv->selected_item);
	priv->selected_item = item;
}

static void dropdown_emit_selected_changed(GtkDropDown *self, gboolean item_changed)
{
	(void)item_changed;
	dropdown_refresh_selected_item(self);
	g_object_notify_by_pspec(G_OBJECT(self), dropdown_props[DPROP_SELECTED]);
	g_object_notify_by_pspec(G_OBJECT(self), dropdown_props[DPROP_SELECTED_ITEM]);
	gtk_widget_queue_resize(GTK_WIDGET(self));
	gtk_widget_queue_draw(GTK_WIDGET(self));
}

static gboolean dropdown_set_selected_internal(GtkDropDown *self, guint position)
{
	GtkDropDownPrivate *priv = dropdown_priv(self);
	guint n = dropdown_n_items(self);
	if (position != GTK_INVALID_LIST_POSITION && position >= n)
		return FALSE;
	/* Autoselect semantics: an invalid position is only accepted when the
	 * model is empty; otherwise keep the current selection. */
	if (position == GTK_INVALID_LIST_POSITION && n > 0)
		return FALSE;
	if (priv->selected == position)
		return FALSE;
	priv->selected = position;
	return TRUE;
}

static void dropdown_items_changed(GListModel *model, guint position, guint removed,
				   guint added, gpointer data)
{
	(void)model;
	GtkDropDown *self = data;
	GtkDropDownPrivate *priv = dropdown_priv(self);
	guint n = dropdown_n_items(self);
	gboolean selected_changed = FALSE;
	gboolean item_changed = FALSE;
	if (priv->selected == GTK_INVALID_LIST_POSITION) {
		if (n > 0) {
			priv->selected = 0;
			selected_changed = TRUE;
			item_changed = TRUE;
		}
	} else if (priv->selected < position) {
		/* Before the changed range: unaffected. */
	} else if (priv->selected >= position + removed) {
		guint new_pos = priv->selected + added - removed;
		if (new_pos >= n)
			new_pos = n ? n - 1 : GTK_INVALID_LIST_POSITION;
		if (new_pos != priv->selected) {
			priv->selected = new_pos;
			selected_changed = TRUE;
			item_changed = TRUE;
		}
	} else {
		/* Selected item was removed or moved within the splice. */
		if (added > 0) {
			guint offset = priv->selected - position;
			guint factor = removed > 0 ? offset * added / removed : 0;
			guint new_pos = position + factor;
			if (new_pos >= n)
				new_pos = n ? n - 1 : GTK_INVALID_LIST_POSITION;
			priv->selected = new_pos;
		} else if (position > 0) {
			priv->selected = position - 1;
		} else {
			priv->selected = n ? 0 : GTK_INVALID_LIST_POSITION;
		}
		if (priv->selected >= n)
			priv->selected = n ? n - 1 : GTK_INVALID_LIST_POSITION;
		selected_changed = TRUE;
		item_changed = TRUE;
	}
	if (n == 0 && priv->selected != GTK_INVALID_LIST_POSITION) {
		priv->selected = GTK_INVALID_LIST_POSITION;
		selected_changed = TRUE;
		item_changed = TRUE;
	}
	if (selected_changed) {
		dropdown_emit_selected_changed(self, TRUE);
		(void)item_changed;
	} else {
		dropdown_refresh_selected_item(self);
		gtk_widget_queue_draw(GTK_WIDGET(self));
	}
}

/* ------------------------------------------------------------------ */
/* Internal drop-down list widget                                      */
/* ------------------------------------------------------------------ */

typedef struct {
	GtkDropDown *owner;
	int hover;
} DtkDropDownListPrivate;

typedef struct _DtkDropDownList DtkDropDownList;
typedef struct {
	GtkWidgetClass parent_class;
} DtkDropDownListClass;

struct _DtkDropDownList {
	GtkWidget parent_instance;
};

GType dtk_drop_down_list_get_type(void);
#define DTK_TYPE_DROP_DOWN_LIST (dtk_drop_down_list_get_type())
G_DEFINE_TYPE_WITH_PRIVATE(DtkDropDownList, dtk_drop_down_list, GTK_TYPE_WIDGET)

#define DTK_ROW_HEIGHT 30

static DtkDropDownListPrivate *ddlist_priv(DtkDropDownList *self)
{
	return g_type_instance_get_private((GTypeInstance *)self, DTK_TYPE_DROP_DOWN_LIST);
}

static void ddlist_measure(GtkWidget *widget, GtkOrientation orientation, int for_size,
			   int *minimum, int *natural, int *minimum_baseline,
			   int *natural_baseline)
{
	(void)for_size;
	DtkDropDownList *list = (DtkDropDownList *)widget;
	DtkDropDownListPrivate *priv = ddlist_priv(list);
	GtkDropDown *owner = priv->owner;
	guint n = owner ? dropdown_n_items(owner) : 0;
	if (orientation == GTK_ORIENTATION_HORIZONTAL) {
		int maxw = 0;
		for (guint i = 0; owner && i < n; i++) {
			gpointer item = g_list_model_get_item(dropdown_priv(owner)->model, i);
			if (!item)
				continue;
			char *text = dropdown_item_text(owner, item);
			int tw = 0, th = 0;
			dtk_widget_measure_text(widget, text, &tw, &th);
			if (tw > maxw)
				maxw = tw;
			g_free(text);
			g_object_unref(item);
		}
		int min = maxw + 32;
		if (min < 60)
			min = 60;
		*minimum = min;
		*natural = min;
	} else {
		int h = (int)n * DTK_ROW_HEIGHT + 8;
		if (h < 8)
			h = 8;
		*minimum = h;
		*natural = h;
	}
	if (minimum_baseline)
		*minimum_baseline = -1;
	if (natural_baseline)
		*natural_baseline = -1;
}

static void ddlist_snapshot(GtkWidget *widget, GtkSnapshot *snapshot)
{
	DtkDropDownList *list = (DtkDropDownList *)widget;
	DtkDropDownListPrivate *priv = ddlist_priv(list);
	GtkDropDown *owner = priv->owner;
	if (!owner)
		return;
	GtkDropDownPrivate *dpriv = dropdown_priv(owner);
	guint n = dropdown_n_items(owner);
	if (n == 0)
		return;
	const DtkStyle *style = dtk_style_get();
	const DtkCssStyle *css = dtk_widget_get_css_style(widget);
	int pad = 4;
	if (css && (css->padding_left || css->padding_top))
		pad = css->padding_left;
	int w = gtk_widget_get_width(widget);
	int h = gtk_widget_get_height(widget);
	(void)h;
	GdkRGBA fg;
	gtk_widget_get_color(widget, &fg);
	for (guint i = 0; i < n; i++) {
		float y = (float)(pad + (int)i * DTK_ROW_HEIGHT);
		float rowh = (float)DTK_ROW_HEIGHT;
		if ((int)i == priv->hover && i != dpriv->selected) {
			dtk_wx_draw_rounded(snapshot, (float)pad, y + 1.0f,
					    (float)(w - 2 * pad), rowh - 2.0f, 6.0f,
					    style->button_hover_bg);
		}
		if (i == dpriv->selected) {
			dtk_wx_draw_rounded(snapshot, (float)pad, y + 1.0f,
					    (float)(w - 2 * pad), rowh - 2.0f, 6.0f,
					    style->accent);
		}
		gpointer item = g_list_model_get_item(dpriv->model, i);
		if (!item)
			continue;
		char *text = dropdown_item_text(owner, item);
		int tw = 0, th = 0;
		dtk_widget_measure_text(widget, text, &tw, &th);
		GdkRGBA tc = fg;
		if (i == dpriv->selected)
			tc = (GdkRGBA){ 1.0f, 1.0f, 1.0f, 1.0f };
		graphene_rect_t clip = GRAPHENE_RECT_INIT((float)pad, y + 1.0f,
							  (float)(w - 2 * pad), rowh - 2.0f);
		gtk_snapshot_push_clip(snapshot, &clip);
		dtk_widget_append_text(widget, snapshot, text, &tc, (float)(pad + 8),
					 y + roundf((rowh - (float)th) * 0.5f));
		gtk_snapshot_pop(snapshot);
		g_free(text);
		g_object_unref(item);
	}
}

static gboolean ddlist_press(GtkWidget *widget, double x, double y)
{
	(void)x;
	DtkDropDownList *list = (DtkDropDownList *)widget;
	DtkDropDownListPrivate *priv = ddlist_priv(list);
	GtkDropDown *owner = priv->owner;
	if (!owner || !gtk_widget_is_sensitive(widget))
		return FALSE;
	guint n = dropdown_n_items(owner);
	int row = ((int)y - 4) / DTK_ROW_HEIGHT;
	if (row < 0 || (guint)row >= n)
		return FALSE;
	priv->hover = row;
	if (dropdown_set_selected_internal(owner, (guint)row)) {
		dropdown_emit_selected_changed(owner, TRUE);
	} else {
		gtk_widget_queue_draw(widget);
	}
	GtkDropDownPrivate *dpriv = dropdown_priv(owner);
	if (dpriv->popover && GTK_IS_POPOVER(dpriv->popover))
		gtk_popover_popdown(GTK_POPOVER(dpriv->popover));
	return TRUE;
}

static gboolean ddlist_motion(GtkWidget *widget, double x, double y)
{
	(void)x;
	DtkDropDownList *list = (DtkDropDownList *)widget;
	DtkDropDownListPrivate *priv = ddlist_priv(list);
	GtkDropDown *owner = priv->owner;
	if (!owner)
		return FALSE;
	guint n = dropdown_n_items(owner);
	int row = ((int)y - 4) / DTK_ROW_HEIGHT;
	if (row < 0 || (guint)row >= n)
		return FALSE;
	if (priv->hover != row) {
		priv->hover = row;
		gtk_widget_queue_draw(widget);
	}
	return TRUE;
}

static void ddlist_select_hover(DtkDropDownList *list)
{
	DtkDropDownListPrivate *priv = ddlist_priv(list);
	GtkDropDown *owner = priv->owner;
	if (!owner)
		return;
	guint n = dropdown_n_items(owner);
	if (n == 0)
		return;
	guint pos = priv->hover >= 0 ? (guint)priv->hover : 0;
	if (pos >= n)
		pos = n - 1;
	if (dropdown_set_selected_internal(owner, pos))
		dropdown_emit_selected_changed(owner, TRUE);
	GtkDropDownPrivate *dpriv = dropdown_priv(owner);
	if (dpriv->popover && GTK_IS_POPOVER(dpriv->popover))
		gtk_popover_popdown(GTK_POPOVER(dpriv->popover));
}

static gboolean ddlist_key_handler(GtkWidget *widget, GdkEvent *event, gpointer data)
{
	(void)data;
	DtkDropDownList *list = (DtkDropDownList *)widget;
	DtkDropDownListPrivate *priv = ddlist_priv(list);
	GtkDropDown *owner = priv->owner;
	if (!owner || gdk_event_get_event_type(event) != GDK_KEY_PRESS)
		return FALSE;
	guint keyval = gdk_key_event_get_keyval(event);
	guint n = dropdown_n_items(owner);
	if (n == 0)
		return keyval == GDK_KEY_Escape;
	if (keyval == GDK_KEY_Up || keyval == GDK_KEY_KP_Up) {
		if (priv->hover < 0)
			priv->hover = dropdown_priv(owner)->selected != GTK_INVALID_LIST_POSITION ?
					      (int)dropdown_priv(owner)->selected :
					      0;
		if (priv->hover > 0)
			priv->hover--;
		gtk_widget_queue_draw(widget);
		return TRUE;
	}
	if (keyval == GDK_KEY_Down || keyval == GDK_KEY_KP_Down) {
		if (priv->hover < 0)
			priv->hover = dropdown_priv(owner)->selected != GTK_INVALID_LIST_POSITION ?
					      (int)dropdown_priv(owner)->selected :
					      -1;
		if ((guint)(priv->hover + 1) < n)
			priv->hover++;
		gtk_widget_queue_draw(widget);
		return TRUE;
	}
	if (keyval == GDK_KEY_Home) {
		priv->hover = 0;
		gtk_widget_queue_draw(widget);
		return TRUE;
	}
	if (keyval == GDK_KEY_End) {
		priv->hover = (int)n - 1;
		gtk_widget_queue_draw(widget);
		return TRUE;
	}
	if (keyval == GDK_KEY_Return || keyval == GDK_KEY_KP_Enter || keyval == GDK_KEY_space) {
		ddlist_select_hover(list);
		return TRUE;
	}
	if (keyval == GDK_KEY_Escape) {
		gtk_popover_popdown(GTK_POPOVER(dropdown_priv(owner)->popover));
		return TRUE;
	}
	return FALSE;
}

static void dtk_drop_down_list_class_init(DtkDropDownListClass *klass)
{
	GtkWidgetClass *widget_class = GTK_WIDGET_CLASS(klass);
	widget_class->measure = ddlist_measure;
	widget_class->snapshot = ddlist_snapshot;
	widget_class->pointer_press = ddlist_press;
	widget_class->pointer_motion = ddlist_motion;
	gtk_widget_class_set_css_name(widget_class, "dropdownlist");
}

static void dtk_drop_down_list_init(DtkDropDownList *self)
{
	DtkDropDownListPrivate *priv = ddlist_priv(self);
	priv->hover = -1;
	priv->owner = NULL;
	gtk_widget_set_can_focus(GTK_WIDGET(self), TRUE);
	dtk_widget_set_key_handler(GTK_WIDGET(self), ddlist_key_handler, NULL);
}

/* ------------------------------------------------------------------ */
/* DropDown lifecycle and layout                                       */
/* ------------------------------------------------------------------ */

G_DEFINE_FINAL_TYPE_WITH_PRIVATE(GtkDropDown, gtk_drop_down, GTK_TYPE_WIDGET)

static void dropdown_clear_factory(GtkDropDown *self, GtkListItemFactory **slot)
{
	(void)self;
	if (*slot) {
		g_object_unref(*slot);
		*slot = NULL;
	}
}

static void dropdown_set_factory_slot(GtkDropDown *self, GtkListItemFactory **slot,
				      GtkListItemFactory *factory, GParamSpec *pspec)
{
	if (*slot == factory)
		return;
	if (*slot)
		g_object_unref(*slot);
	*slot = factory ? g_object_ref(factory) : NULL;
	g_object_notify_by_pspec(G_OBJECT(self), pspec);
	gtk_widget_queue_draw(GTK_WIDGET(self));
}

static void dropdown_open_popup(GtkDropDown *self)
{
	GtkDropDownPrivate *priv = dropdown_priv(self);
	if (!priv->popover || !GTK_IS_POPOVER(priv->popover))
		return;
	DtkDropDownList *list = (DtkDropDownList *)priv->list;
	if (list) {
		DtkDropDownListPrivate *lpriv = ddlist_priv(list);
		lpriv->hover = priv->selected != GTK_INVALID_LIST_POSITION ?
				       (int)priv->selected :
				       (dropdown_n_items(self) > 0 ? 0 : -1);
		gtk_widget_queue_draw(priv->list);
	}
	gtk_popover_popup(GTK_POPOVER(priv->popover));
}

static void dropdown_close_popup(GtkDropDown *self)
{
	GtkDropDownPrivate *priv = dropdown_priv(self);
	if (priv->popover && GTK_IS_POPOVER(priv->popover))
		gtk_popover_popdown(GTK_POPOVER(priv->popover));
}

static void on_popover_closed(GtkPopover *popover, gpointer data)
{
	(void)popover;
	GtkDropDown *self = data;
	gtk_widget_queue_draw(GTK_WIDGET(self));
}

static void gtk_drop_down_set_property(GObject *object, guint prop_id, const GValue *value,
				       GParamSpec *pspec)
{
	GtkDropDown *self = GTK_DROP_DOWN(object);
	(void)pspec;
	switch (prop_id) {
	case DPROP_MODEL:
		gtk_drop_down_set_model(self, g_value_get_object(value));
		break;
	case DPROP_SELECTED:
		gtk_drop_down_set_selected(self, g_value_get_uint(value));
		break;
	case DPROP_EXPRESSION:
		gtk_drop_down_set_expression(self, g_value_get_object(value));
		break;
	case DPROP_FACTORY:
		gtk_drop_down_set_factory(self, g_value_get_object(value));
		break;
	case DPROP_LIST_FACTORY:
		gtk_drop_down_set_list_factory(self, g_value_get_object(value));
		break;
	case DPROP_HEADER_FACTORY:
		gtk_drop_down_set_header_factory(self, g_value_get_object(value));
		break;
	case DPROP_ENABLE_SEARCH:
		gtk_drop_down_set_enable_search(self, g_value_get_boolean(value));
		break;
	case DPROP_SHOW_ARROW:
		gtk_drop_down_set_show_arrow(self, g_value_get_boolean(value));
		break;
	case DPROP_SEARCH_MATCH_MODE:
		gtk_drop_down_set_search_match_mode(
			self, (GtkStringFilterMatchMode)g_value_get_int(value));
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
		break;
	}
}

static void gtk_drop_down_get_property(GObject *object, guint prop_id, GValue *value,
				       GParamSpec *pspec)
{
	GtkDropDown *self = GTK_DROP_DOWN(object);
	GtkDropDownPrivate *priv = dropdown_priv(self);
	(void)pspec;
	switch (prop_id) {
	case DPROP_MODEL:
		g_value_set_object(value, priv->model);
		break;
	case DPROP_SELECTED:
		g_value_set_uint(value, priv->selected);
		break;
	case DPROP_SELECTED_ITEM:
		g_value_set_object(value, priv->selected_item);
		break;
	case DPROP_EXPRESSION:
		g_value_set_object(value, priv->expression);
		break;
	case DPROP_FACTORY:
		g_value_set_object(value, priv->factory);
		break;
	case DPROP_LIST_FACTORY:
		g_value_set_object(value, priv->list_factory);
		break;
	case DPROP_HEADER_FACTORY:
		g_value_set_object(value, priv->header_factory);
		break;
	case DPROP_ENABLE_SEARCH:
		g_value_set_boolean(value, priv->enable_search);
		break;
	case DPROP_SHOW_ARROW:
		g_value_set_boolean(value, priv->show_arrow);
		break;
	case DPROP_SEARCH_MATCH_MODE:
		g_value_set_int(value, (int)priv->search_match_mode);
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
		break;
	}
}

static void gtk_drop_down_measure(GtkWidget *widget, GtkOrientation orientation, int for_size,
				  int *minimum, int *natural, int *minimum_baseline,
				  int *natural_baseline)
{
	(void)for_size;
	GtkDropDown *self = GTK_DROP_DOWN(widget);
	GtkDropDownPrivate *priv = dropdown_priv(self);
	int pl = 12, pr = 12, pt = 8, pb = 8;
	dtk_wx_padding(widget, 12, 12, 8, 8, &pl, &pr, &pt, &pb);
	int floor_w = 60, floor_h = 34;
	dtk_wx_min_size(widget, 60, 34, &floor_w, &floor_h);
	if (orientation == GTK_ORIENTATION_HORIZONTAL) {
		int textw = 0;
		char *text = dropdown_selected_text(self);
		if (text && *text) {
			int th = 0;
			dtk_widget_measure_text(widget, text, &textw, &th);
		}
		g_free(text);
		int extra = priv->show_arrow ? 20 : 0;
		int min = floor_w;
		int nat = textw + pl + pr + extra;
		if (nat < min)
			nat = min;
		*minimum = min;
		*natural = nat;
	} else {
		int th = 0, tw = 0;
		char *text = dropdown_selected_text(self);
		if (text && *text)
			dtk_widget_measure_text(widget, text, &tw, &th);
		g_free(text);
		int min = floor_h;
		int nat = th + pt + pb;
		if (nat < min)
			nat = min;
		*minimum = min;
		*natural = nat;
	}
	if (minimum_baseline)
		*minimum_baseline = -1;
	if (natural_baseline)
		*natural_baseline = -1;
}

static void gtk_drop_down_size_allocate(GtkWidget *widget, int width, int height, int baseline)
{
	(void)height;
	(void)baseline;
	GtkDropDown *self = GTK_DROP_DOWN(widget);
	GtkDropDownPrivate *priv = dropdown_priv(self);
	if (priv->popover)
		gtk_widget_set_size_request(priv->popover, width, -1);
}

static void gtk_drop_down_snapshot(GtkWidget *widget, GtkSnapshot *snapshot)
{
	GtkDropDown *self = GTK_DROP_DOWN(widget);
	GtkDropDownPrivate *priv = dropdown_priv(self);
	const DtkStyle *style = dtk_style_get();
	GtkStateFlags state = gtk_widget_get_state_flags(widget);
	gboolean insensitive = !gtk_widget_is_sensitive(widget) ||
			       (state & GTK_STATE_FLAG_INSENSITIVE) != 0;
	gboolean focused = (state & GTK_STATE_FLAG_FOCUSED) != 0;
	guint32 bg = insensitive ? style->button_disabled_bg : style->button_bg;
	guint32 border = insensitive ? style->button_disabled_border :
				      (focused ? style->accent : style->button_border);
	const DtkCssStyle *css = dtk_widget_get_css_style(widget);
	gboolean css_transparent = css && css->background == 0 && css->border_width == 0;
	if (css_transparent)
		; /* Explicitly flat CSS box (e.g. row combos). */
	else if (dtk_wx_has_box(css))
		dtk_widget_paint_background(widget, snapshot, (float)style->radius);
	else
		dtk_wx_paint_box(widget, snapshot, (float)style->radius, bg, border);
	float w = (float)gtk_widget_get_width(widget);
	float h = (float)gtk_widget_get_height(widget);
	if (w <= 0.0f || h <= 0.0f)
		return;
	int pl = 12, pr = 12, pt = 8, pb = 8;
	dtk_wx_padding(widget, 12, 12, 8, 8, &pl, &pr, &pt, &pb);
	float inner_x = (float)pl;
	float inner_y = (float)pt;
	float inner_w = w - (float)(pl + pr);
	float inner_h = h - (float)(pt + pb);
	if (inner_w <= 0.0f || inner_h <= 0.0f)
		return;
	GdkRGBA color;
	gtk_widget_get_color(widget, &color);
	char *text = dropdown_selected_text(self);
	int tw = 0, th = 0;
	if (text && *text)
		dtk_widget_measure_text(widget, text, &tw, &th);
	float arrow_w = priv->show_arrow ? 16.0f : 0.0f;
	float text_area = inner_w - arrow_w - (priv->show_arrow ? 4.0f : 0.0f);
	if (text_area < 0.0f)
		text_area = 0.0f;
	graphene_rect_t clip = GRAPHENE_RECT_INIT(inner_x, inner_y, text_area, inner_h);
	gtk_snapshot_push_clip(snapshot, &clip);
	if (text && *text) {
		float ty = inner_y + roundf((inner_h - (float)th) * 0.5f);
		if (ty < inner_y)
			ty = inner_y;
		dtk_widget_append_text(widget, snapshot, text, &color, inner_x, ty);
	}
	gtk_snapshot_pop(snapshot);
	g_free(text);
	if (priv->show_arrow) {
		float icon = 16.0f;
		float ax = w - (float)pr - arrow_w * 0.5f - icon * 0.5f;
		float ay = roundf((h - icon) * 0.5f);
		dtk_icon_snapshot_named(widget, snapshot, "pan-down-symbolic",
					ax, ay, (double)icon, (double)icon);
	}
}

static gboolean gtk_drop_down_pointer_press(GtkWidget *widget, double x, double y)
{
	if (!gtk_widget_is_sensitive(widget))
		return FALSE;
	if (!gtk_widget_contains(widget, x, y))
		return FALSE;
	GtkDropDown *self = GTK_DROP_DOWN(widget);
	GtkDropDownPrivate *priv = dropdown_priv(self);
	gtk_widget_grab_focus(widget);
	if (priv->popover && gtk_widget_get_visible(priv->popover))
		dropdown_close_popup(self);
	else
		dropdown_open_popup(self);
	return TRUE;
}

static gboolean gtk_drop_down_pointer_release(GtkWidget *widget, double x, double y)
{
	if (!gtk_widget_is_sensitive(widget))
		return FALSE;
	return gtk_widget_contains(widget, x, y);
}

static gboolean gtk_drop_down_key_handler(GtkWidget *widget, GdkEvent *event, gpointer data)
{
	(void)data;
	GtkDropDown *self = GTK_DROP_DOWN(widget);
	GtkDropDownPrivate *priv = dropdown_priv(self);
	if (gdk_event_get_event_type(event) != GDK_KEY_PRESS)
		return FALSE;
	if (!gtk_widget_is_sensitive(widget))
		return FALSE;
	guint keyval = gdk_key_event_get_keyval(event);
	guint n = dropdown_n_items(self);
	if (keyval == GDK_KEY_Return || keyval == GDK_KEY_KP_Enter || keyval == GDK_KEY_space) {
		if (priv->popover && gtk_widget_get_visible(priv->popover))
			dropdown_close_popup(self);
		else
			dropdown_open_popup(self);
		return TRUE;
	}
	if (keyval == GDK_KEY_Escape) {
		if (priv->popover && gtk_widget_get_visible(priv->popover)) {
			dropdown_close_popup(self);
			return TRUE;
		}
		return FALSE;
	}
	if (n == 0)
		return FALSE;
	if (keyval == GDK_KEY_Up || keyval == GDK_KEY_KP_Up) {
		guint pos = priv->selected == GTK_INVALID_LIST_POSITION ? 0 :
			    (priv->selected > 0 ? priv->selected - 1 : 0);
		if (dropdown_set_selected_internal(self, pos))
			dropdown_emit_selected_changed(self, TRUE);
		return TRUE;
	}
	if (keyval == GDK_KEY_Down || keyval == GDK_KEY_KP_Down) {
		guint pos = priv->selected == GTK_INVALID_LIST_POSITION ?
				    0 :
				    (priv->selected + 1 < n ? priv->selected + 1 : n - 1);
		if (dropdown_set_selected_internal(self, pos))
			dropdown_emit_selected_changed(self, TRUE);
		return TRUE;
	}
	if (keyval == GDK_KEY_Home) {
		if (dropdown_set_selected_internal(self, 0))
			dropdown_emit_selected_changed(self, TRUE);
		return TRUE;
	}
	if (keyval == GDK_KEY_End) {
		if (dropdown_set_selected_internal(self, n - 1))
			dropdown_emit_selected_changed(self, TRUE);
		return TRUE;
	}
	return FALSE;
}

static void gtk_drop_down_dispose(GObject *object)
{
	GtkDropDown *self = GTK_DROP_DOWN(object);
	GtkDropDownPrivate *priv = dropdown_priv(self);
	if (priv->model && priv->model_handler) {
		g_signal_handler_disconnect(priv->model, priv->model_handler);
		priv->model_handler = 0;
	}
	g_clear_object(&priv->model);
	if (priv->expression) {
		gtk_expression_unref(priv->expression);
		priv->expression = NULL;
	}
	dropdown_clear_factory(self, &priv->factory);
	dropdown_clear_factory(self, &priv->list_factory);
	dropdown_clear_factory(self, &priv->header_factory);
	g_clear_object(&priv->selected_item);
	if (priv->popover) {
		GtkWidget *popover = priv->popover;
		priv->popover = NULL;
		priv->list = NULL;
		gtk_widget_unparent(popover);
	}
	G_OBJECT_CLASS(gtk_drop_down_parent_class)->dispose(object);
}

static void gtk_drop_down_class_init(GtkDropDownClass *klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS(klass);
	GtkWidgetClass *widget_class = GTK_WIDGET_CLASS(klass);
	object_class->set_property = gtk_drop_down_set_property;
	object_class->get_property = gtk_drop_down_get_property;
	object_class->dispose = gtk_drop_down_dispose;
	widget_class->measure = gtk_drop_down_measure;
	widget_class->size_allocate = gtk_drop_down_size_allocate;
	widget_class->snapshot = gtk_drop_down_snapshot;
	widget_class->pointer_press = gtk_drop_down_pointer_press;
	widget_class->pointer_release = gtk_drop_down_pointer_release;
	gtk_widget_class_set_css_name(widget_class, "dropdown");

	dropdown_props[DPROP_MODEL] =
		g_param_spec_object("model", "Model", "The model", G_TYPE_LIST_MODEL,
				    G_PARAM_READWRITE);
	dropdown_props[DPROP_SELECTED] =
		g_param_spec_uint("selected", "Selected", "Selected position", 0, G_MAXUINT,
				  GTK_INVALID_LIST_POSITION, G_PARAM_READWRITE);
	dropdown_props[DPROP_SELECTED_ITEM] =
		g_param_spec_object("selected-item", "Selected item", "Selected item",
				    G_TYPE_OBJECT, G_PARAM_READABLE);
	dropdown_props[DPROP_EXPRESSION] =
		g_param_spec_object("expression", "Expression", "Display expression",
				    GTK_TYPE_EXPRESSION, G_PARAM_READWRITE);
	dropdown_props[DPROP_FACTORY] =
		g_param_spec_object("factory", "Factory", "Factory", GTK_TYPE_LIST_ITEM_FACTORY,
				    G_PARAM_READWRITE);
	dropdown_props[DPROP_LIST_FACTORY] =
		g_param_spec_object("list-factory", "List factory", "List factory",
				    GTK_TYPE_LIST_ITEM_FACTORY, G_PARAM_READWRITE);
	dropdown_props[DPROP_HEADER_FACTORY] =
		g_param_spec_object("header-factory", "Header factory", "Header factory",
				    GTK_TYPE_LIST_ITEM_FACTORY, G_PARAM_READWRITE);
	dropdown_props[DPROP_ENABLE_SEARCH] =
		g_param_spec_boolean("enable-search", "Enable search", "Enable search", FALSE,
				     G_PARAM_READWRITE);
	dropdown_props[DPROP_SHOW_ARROW] =
		g_param_spec_boolean("show-arrow", "Show arrow", "Show arrow", TRUE,
				     G_PARAM_READWRITE);
	dropdown_props[DPROP_SEARCH_MATCH_MODE] =
		g_param_spec_int("search-match-mode", "Search match mode", "Search match mode", 0,
				 2, GTK_STRING_FILTER_MATCH_MODE_PREFIX, G_PARAM_READWRITE);
	g_object_class_install_properties(object_class, N_DROPDOWN_PROPS, dropdown_props);
}

static void gtk_drop_down_init(GtkDropDown *self)
{
	GtkDropDownPrivate *priv = dropdown_priv(self);
	priv->selected = GTK_INVALID_LIST_POSITION;
	priv->show_arrow = TRUE;
	priv->search_match_mode = GTK_STRING_FILTER_MATCH_MODE_PREFIX;
	gtk_widget_set_can_focus(GTK_WIDGET(self), TRUE);
	dtk_widget_set_key_handler(GTK_WIDGET(self), gtk_drop_down_key_handler, NULL);
	priv->popover = gtk_popover_new();
	gtk_popover_set_position(GTK_POPOVER(priv->popover), GTK_POS_BOTTOM);
	gtk_popover_set_autohide(GTK_POPOVER(priv->popover), TRUE);
	gtk_widget_add_css_class(priv->popover, "dropdown");
	priv->list = g_object_new(dtk_drop_down_list_get_type(), NULL);
	DtkDropDownList *list = (DtkDropDownList *)priv->list;
	ddlist_priv(list)->owner = self;
	gtk_popover_set_child(GTK_POPOVER(priv->popover), priv->list);
	gtk_widget_set_parent(priv->popover, GTK_WIDGET(self));
	g_signal_connect(priv->popover, "closed", G_CALLBACK(on_popover_closed), self);
}

/* ------------------------------------------------------------------ */
/* Public API                                                          */
/* ------------------------------------------------------------------ */

GtkWidget *gtk_drop_down_new(GListModel *model, GtkExpression *expression)
{
	GtkDropDown *self = g_object_new(GTK_TYPE_DROP_DOWN, NULL);
	gtk_drop_down_set_model(self, model);
	if (model)
		g_object_unref(model);
	gtk_drop_down_set_expression(self, expression);
	if (expression)
		gtk_expression_unref(expression);
	return GTK_WIDGET(self);
}

GtkWidget *gtk_drop_down_new_from_strings(const char *const *strings)
{
	GtkStringList *list = gtk_string_list_new(strings);
	return gtk_drop_down_new(G_LIST_MODEL(list), NULL);
}

void gtk_drop_down_set_model(GtkDropDown *self, GListModel *model)
{
	g_return_if_fail(GTK_IS_DROP_DOWN(self));
	g_return_if_fail(model == NULL || G_IS_LIST_MODEL(model));
	GtkDropDownPrivate *priv = dropdown_priv(self);
	if (priv->model == model)
		return;
	if (priv->model) {
		if (priv->model_handler)
			g_signal_handler_disconnect(priv->model, priv->model_handler);
		priv->model_handler = 0;
		g_object_unref(priv->model);
		priv->model = NULL;
	}
	if (model) {
		priv->model = g_object_ref(model);
		priv->model_handler = g_signal_connect(priv->model, "items-changed",
						       G_CALLBACK(dropdown_items_changed), self);
	}
	guint old_selected = priv->selected;
	guint n = dropdown_n_items(self);
	priv->selected = n > 0 ? 0 : GTK_INVALID_LIST_POSITION;
	dropdown_refresh_selected_item(self);
	g_object_notify_by_pspec(G_OBJECT(self), dropdown_props[DPROP_MODEL]);
	if (old_selected != priv->selected)
		g_object_notify_by_pspec(G_OBJECT(self), dropdown_props[DPROP_SELECTED]);
	g_object_notify_by_pspec(G_OBJECT(self), dropdown_props[DPROP_SELECTED_ITEM]);
	gtk_widget_queue_resize(GTK_WIDGET(self));
	gtk_widget_queue_draw(GTK_WIDGET(self));
}

GListModel *gtk_drop_down_get_model(GtkDropDown *self)
{
	g_return_val_if_fail(GTK_IS_DROP_DOWN(self), NULL);
	return dropdown_priv(self)->model;
}

void gtk_drop_down_set_selected(GtkDropDown *self, guint position)
{
	g_return_if_fail(GTK_IS_DROP_DOWN(self));
	if (dropdown_set_selected_internal(self, position))
		dropdown_emit_selected_changed(self, TRUE);
}

guint gtk_drop_down_get_selected(GtkDropDown *self)
{
	g_return_val_if_fail(GTK_IS_DROP_DOWN(self), GTK_INVALID_LIST_POSITION);
	return dropdown_priv(self)->selected;
}

gpointer gtk_drop_down_get_selected_item(GtkDropDown *self)
{
	g_return_val_if_fail(GTK_IS_DROP_DOWN(self), NULL);
	return dropdown_priv(self)->selected_item;
}

void gtk_drop_down_set_factory(GtkDropDown *self, GtkListItemFactory *factory)
{
	g_return_if_fail(GTK_IS_DROP_DOWN(self));
	dropdown_set_factory_slot(self, &dropdown_priv(self)->factory, factory,
				  dropdown_props[DPROP_FACTORY]);
}

GtkListItemFactory *gtk_drop_down_get_factory(GtkDropDown *self)
{
	g_return_val_if_fail(GTK_IS_DROP_DOWN(self), NULL);
	return dropdown_priv(self)->factory;
}

void gtk_drop_down_set_list_factory(GtkDropDown *self, GtkListItemFactory *factory)
{
	g_return_if_fail(GTK_IS_DROP_DOWN(self));
	dropdown_set_factory_slot(self, &dropdown_priv(self)->list_factory, factory,
				  dropdown_props[DPROP_LIST_FACTORY]);
}

GtkListItemFactory *gtk_drop_down_get_list_factory(GtkDropDown *self)
{
	g_return_val_if_fail(GTK_IS_DROP_DOWN(self), NULL);
	return dropdown_priv(self)->list_factory;
}

void gtk_drop_down_set_header_factory(GtkDropDown *self, GtkListItemFactory *factory)
{
	g_return_if_fail(GTK_IS_DROP_DOWN(self));
	dropdown_set_factory_slot(self, &dropdown_priv(self)->header_factory, factory,
				  dropdown_props[DPROP_HEADER_FACTORY]);
}

GtkListItemFactory *gtk_drop_down_get_header_factory(GtkDropDown *self)
{
	g_return_val_if_fail(GTK_IS_DROP_DOWN(self), NULL);
	return dropdown_priv(self)->header_factory;
}

void gtk_drop_down_set_expression(GtkDropDown *self, GtkExpression *expression)
{
	g_return_if_fail(GTK_IS_DROP_DOWN(self));
	GtkDropDownPrivate *priv = dropdown_priv(self);
	if (priv->expression == expression)
		return;
	if (priv->expression)
		gtk_expression_unref(priv->expression);
	priv->expression = expression ? gtk_expression_ref(expression) : NULL;
	g_object_notify_by_pspec(G_OBJECT(self), dropdown_props[DPROP_EXPRESSION]);
	g_object_notify_by_pspec(G_OBJECT(self), dropdown_props[DPROP_SELECTED_ITEM]);
	gtk_widget_queue_resize(GTK_WIDGET(self));
	gtk_widget_queue_draw(GTK_WIDGET(self));
}

GtkExpression *gtk_drop_down_get_expression(GtkDropDown *self)
{
	g_return_val_if_fail(GTK_IS_DROP_DOWN(self), NULL);
	return dropdown_priv(self)->expression;
}

void gtk_drop_down_set_enable_search(GtkDropDown *self, gboolean enable_search)
{
	g_return_if_fail(GTK_IS_DROP_DOWN(self));
	GtkDropDownPrivate *priv = dropdown_priv(self);
	if (priv->enable_search == (enable_search != FALSE))
		return;
	priv->enable_search = enable_search != FALSE;
	g_object_notify_by_pspec(G_OBJECT(self), dropdown_props[DPROP_ENABLE_SEARCH]);
}

gboolean gtk_drop_down_get_enable_search(GtkDropDown *self)
{
	g_return_val_if_fail(GTK_IS_DROP_DOWN(self), FALSE);
	return dropdown_priv(self)->enable_search;
}

void gtk_drop_down_set_show_arrow(GtkDropDown *self, gboolean show_arrow)
{
	g_return_if_fail(GTK_IS_DROP_DOWN(self));
	GtkDropDownPrivate *priv = dropdown_priv(self);
	if (priv->show_arrow == (show_arrow != FALSE))
		return;
	priv->show_arrow = show_arrow != FALSE;
	g_object_notify_by_pspec(G_OBJECT(self), dropdown_props[DPROP_SHOW_ARROW]);
	gtk_widget_queue_resize(GTK_WIDGET(self));
	gtk_widget_queue_draw(GTK_WIDGET(self));
}

gboolean gtk_drop_down_get_show_arrow(GtkDropDown *self)
{
	g_return_val_if_fail(GTK_IS_DROP_DOWN(self), FALSE);
	return dropdown_priv(self)->show_arrow;
}

void gtk_drop_down_set_search_match_mode(GtkDropDown *self,
					 GtkStringFilterMatchMode search_match_mode)
{
	g_return_if_fail(GTK_IS_DROP_DOWN(self));
	GtkDropDownPrivate *priv = dropdown_priv(self);
	if (priv->search_match_mode == search_match_mode)
		return;
	priv->search_match_mode = search_match_mode;
	g_object_notify_by_pspec(G_OBJECT(self), dropdown_props[DPROP_SEARCH_MATCH_MODE]);
}

GtkStringFilterMatchMode gtk_drop_down_get_search_match_mode(GtkDropDown *self)
{
	g_return_val_if_fail(GTK_IS_DROP_DOWN(self), GTK_STRING_FILTER_MATCH_MODE_PREFIX);
	return dropdown_priv(self)->search_match_mode;
}
