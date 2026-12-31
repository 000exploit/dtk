/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK GtkComboBoxText — text-only combo box built over an internal
 * GtkDropDown (and an optional GtkEntry for editable boxes).
 */
#include "gtk-private.h"
#include "gtk-keyboard-private.h"
#include "gtk-widgets-private.h"

#include <gtk/gtkcomboboxtext.h>

#include <string.h>

struct _GtkComboBoxText {
	GtkWidget parent_instance;
};

typedef struct {
	GtkWidget *dropdown; /* owned via parent */
	GtkWidget *entry;    /* owned via parent, nullable */
	GtkStringList *model; /* owned; also consumed ref by dropdown */
	char **ids;
	char **texts;
	guint n_items;
	guint alloc;
	int active;
	gboolean updating;
} GtkComboBoxTextPrivate;

G_DEFINE_FINAL_TYPE_WITH_PRIVATE(GtkComboBoxText, gtk_combo_box_text, GTK_TYPE_WIDGET)

typedef enum {
	PROP_COMBO_0 = 2400,
	PROP_COMBO_ACTIVE,
	PROP_COMBO_ACTIVE_ID,
	PROP_COMBO_HAS_ENTRY,
	PROP_COMBO_ENTRY_TEXT,
	N_COMBO_PROPS
} ComboProp;

enum {
	SIG_COMBO_CHANGED,
	N_COMBO_SIGNALS
};

static GParamSpec *combo_props[N_COMBO_PROPS];
static guint combo_signals[N_COMBO_SIGNALS];

static GtkComboBoxTextPrivate *combo_priv(GtkComboBoxText *self)
{
	return g_type_instance_get_private((GTypeInstance *)self, GTK_TYPE_COMBO_BOX_TEXT);
}

static void combo_emit_changed(GtkComboBoxText *self)
{
	g_signal_emit(self, combo_signals[SIG_COMBO_CHANGED], 0);
}

static const char *combo_text_at(GtkComboBoxTextPrivate *priv, int index)
{
	if (index < 0 || (guint)index >= priv->n_items)
		return NULL;
	return priv->texts[index];
}

static void combo_set_entry_text(GtkComboBoxTextPrivate *priv, const char *text)
{
	if (!priv->entry)
		return;
	gboolean old_updating = priv->updating;
	priv->updating = TRUE;
	gtk_entry_set_text(GTK_ENTRY(priv->entry), text ? text : "");
	priv->updating = old_updating;
}

static void combo_sync_dropdown(GtkComboBoxText *self)
{
	GtkComboBoxTextPrivate *priv = combo_priv(self);
	if (!priv->dropdown)
		return;
	gboolean old_updating = priv->updating;
	priv->updating = TRUE;
	if (priv->active >= 0 && (guint)priv->active < priv->n_items)
		gtk_drop_down_set_selected(GTK_DROP_DOWN(priv->dropdown), (guint)priv->active);
	else
		gtk_drop_down_set_selected(GTK_DROP_DOWN(priv->dropdown),
					   GTK_INVALID_LIST_POSITION);
	priv->updating = old_updating;
}

static void combo_notify_active(GtkComboBoxText *self)
{
	g_object_notify_by_pspec(G_OBJECT(self), combo_props[PROP_COMBO_ACTIVE]);
	g_object_notify_by_pspec(G_OBJECT(self), combo_props[PROP_COMBO_ACTIVE_ID]);
}

static void on_dropdown_selected(GObject *dropdown, GParamSpec *pspec, gpointer data)
{
	(void)pspec;
	GtkComboBoxText *self = data;
	GtkComboBoxTextPrivate *priv = combo_priv(self);
	if (priv->updating)
		return;
	guint selected = gtk_drop_down_get_selected(GTK_DROP_DOWN(dropdown));
	int new_active = (selected == GTK_INVALID_LIST_POSITION ||
			  selected >= priv->n_items) ?
				 -1 :
				 (int)selected;
	if (new_active == priv->active)
		return;
	priv->active = new_active;
	if (priv->entry && new_active >= 0)
		combo_set_entry_text(priv, priv->texts[new_active]);
	combo_notify_active(self);
	combo_emit_changed(self);
	gtk_widget_queue_draw(GTK_WIDGET(self));
}

static void on_entry_changed(GtkEntry *entry, gpointer data)
{
	GtkComboBoxText *self = data;
	GtkComboBoxTextPrivate *priv = combo_priv(self);
	if (priv->updating)
		return;
	const char *text = gtk_entry_get_text(entry);
	if (priv->active >= 0 && (guint)priv->active < priv->n_items &&
	    g_strcmp0(priv->texts[priv->active], text) == 0)
		return;
	if (priv->active != -1) {
		priv->active = -1;
		combo_notify_active(self);
	}
	combo_emit_changed(self);
	gtk_widget_queue_draw(GTK_WIDGET(self));
}

static void combo_ensure_capacity(GtkComboBoxTextPrivate *priv, guint need)
{
	if (need <= priv->alloc)
		return;
	guint n = priv->alloc ? priv->alloc : 8;
	while (n < need)
		n *= 2;
	priv->ids = g_realloc_n(priv->ids, n, sizeof(char *));
	priv->texts = g_realloc_n(priv->texts, n, sizeof(char *));
	priv->alloc = n;
}

static void combo_insert_internal(GtkComboBoxText *self, int position, const char *id,
				  const char *text)
{
	GtkComboBoxTextPrivate *priv = combo_priv(self);
	if (position < 0)
		position = 0;
	if ((guint)position > priv->n_items)
		position = (int)priv->n_items;
	combo_ensure_capacity(priv, priv->n_items + 1);
	if ((guint)position < priv->n_items) {
		memmove(priv->ids + position + 1, priv->ids + position,
			(gsize)(priv->n_items - (guint)position) * sizeof(char *));
		memmove(priv->texts + position + 1, priv->texts + position,
			(gsize)(priv->n_items - (guint)position) * sizeof(char *));
	}
	priv->ids[position] = id ? g_strdup(id) : NULL;
	priv->texts[position] = g_strdup(text ? text : "");
	priv->n_items++;
	if (priv->active >= position) {
		priv->active++;
		combo_notify_active(self);
	}
	const char *addition[2] = { text ? text : "", NULL };
	gboolean old = priv->updating;
	priv->updating = TRUE;
	gtk_string_list_splice(priv->model, (guint)position, 0, addition);
	priv->updating = old;
	combo_sync_dropdown(self);
}

static void combo_remove_internal(GtkComboBoxText *self, int position)
{
	GtkComboBoxTextPrivate *priv = combo_priv(self);
	if (position < 0 || (guint)position >= priv->n_items)
		return;
	g_free(priv->ids[position]);
	g_free(priv->texts[position]);
	if ((guint)position + 1 < priv->n_items) {
		memmove(priv->ids + position, priv->ids + position + 1,
			(gsize)(priv->n_items - (guint)position - 1) * sizeof(char *));
		memmove(priv->texts + position, priv->texts + position + 1,
			(gsize)(priv->n_items - (guint)position - 1) * sizeof(char *));
	}
	priv->n_items--;
	priv->ids[priv->n_items] = NULL;
	priv->texts[priv->n_items] = NULL;
	gboolean active_changed = FALSE;
	if (priv->active == position) {
		priv->active = -1;
		active_changed = TRUE;
	} else if (priv->active > position) {
		priv->active--;
		combo_notify_active(self);
	}
	gboolean old = priv->updating;
	priv->updating = TRUE;
	gtk_string_list_remove(priv->model, (guint)position);
	priv->updating = old;
	combo_sync_dropdown(self);
	if (active_changed) {
		combo_notify_active(self);
		combo_emit_changed(self);
	}
	gtk_widget_queue_resize(GTK_WIDGET(self));
	gtk_widget_queue_draw(GTK_WIDGET(self));
}

static void gtk_combo_box_text_set_property(GObject *object, guint prop_id,
					    const GValue *value, GParamSpec *pspec)
{
	GtkComboBoxText *self = GTK_COMBO_BOX_TEXT(object);
	GtkComboBoxTextPrivate *priv = combo_priv(self);
	(void)pspec;
	switch (prop_id) {
	case PROP_COMBO_ACTIVE:
		gtk_combo_box_set_active(self, g_value_get_int(value));
		break;
	case PROP_COMBO_ACTIVE_ID:
		gtk_combo_box_set_active_id(self, g_value_get_string(value));
		break;
	case PROP_COMBO_ENTRY_TEXT:
		if (priv->entry)
			combo_set_entry_text(priv, g_value_get_string(value));
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
		break;
	}
}

static void gtk_combo_box_text_get_property(GObject *object, guint prop_id, GValue *value,
					    GParamSpec *pspec)
{
	GtkComboBoxText *self = GTK_COMBO_BOX_TEXT(object);
	GtkComboBoxTextPrivate *priv = combo_priv(self);
	(void)pspec;
	switch (prop_id) {
	case PROP_COMBO_ACTIVE:
		g_value_set_int(value, priv->active);
		break;
	case PROP_COMBO_ACTIVE_ID: {
		const char *id = gtk_combo_box_get_active_id(self);
		g_value_set_string(value, id);
		break;
	}
	case PROP_COMBO_HAS_ENTRY:
		g_value_set_boolean(value, priv->entry != NULL);
		break;
	case PROP_COMBO_ENTRY_TEXT:
		g_value_set_string(value, priv->entry ?
						    gtk_entry_get_text(GTK_ENTRY(priv->entry)) :
						    "");
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
		break;
	}
}

static void gtk_combo_box_text_measure(GtkWidget *widget, GtkOrientation orientation,
				       int for_size, int *minimum, int *natural,
				       int *minimum_baseline, int *natural_baseline)
{
	GtkComboBoxText *self = GTK_COMBO_BOX_TEXT(widget);
	GtkComboBoxTextPrivate *priv = combo_priv(self);
	/* The widget itself is a transparent wrapper around dropdown/entry. */
	int min = 0, nat = 0, min_b = -1, nat_b = -1;
	if (priv->entry) {
		gtk_widget_measure(priv->entry, orientation, for_size, &min, &nat, &min_b,
				   &nat_b);
		if (orientation == GTK_ORIENTATION_HORIZONTAL) {
			min += 28;
			nat += 28;
		}
	} else if (priv->dropdown) {
		gtk_widget_measure(priv->dropdown, orientation, for_size, &min, &nat, &min_b,
				   &nat_b);
	}
	*minimum = min;
	*natural = nat;
	if (minimum_baseline)
		*minimum_baseline = min_b;
	if (natural_baseline)
		*natural_baseline = nat_b;
}

static void gtk_combo_box_text_size_allocate(GtkWidget *widget, int width, int height,
					    int baseline)
{
	GtkComboBoxText *self = GTK_COMBO_BOX_TEXT(widget);
	GtkComboBoxTextPrivate *priv = combo_priv(self);
	if (priv->entry) {
		int ew = width - 28;
		if (ew < 0)
			ew = 0;
		dtk_widget_layout_child(widget, priv->entry, 0, 0, ew, height, baseline);
		if (priv->dropdown)
			dtk_widget_layout_child(widget, priv->dropdown, ew, 0, width - ew,
						height, baseline);
	} else if (priv->dropdown) {
		dtk_widget_layout_child(widget, priv->dropdown, 0, 0, width, height, baseline);
	}
}

static void gtk_combo_box_text_snapshot(GtkWidget *widget, GtkSnapshot *snapshot)
{
	GtkComboBoxText *self = GTK_COMBO_BOX_TEXT(widget);
	GtkComboBoxTextPrivate *priv = combo_priv(self);
	dtk_widget_snapshot_children(widget, snapshot);
	if (priv->entry) {
		int w = gtk_widget_get_width(widget);
		int h = gtk_widget_get_height(widget);
		GdkRGBA color;
		gtk_widget_get_color(widget, &color);
		int gw = 0, gh = 0;
		dtk_widget_measure_text(widget, "v", &gw, &gh);
		dtk_widget_append_text(widget, snapshot, "v", &color,
				       (float)(w - 12 - gw / 2),
				       (float)((h - gh) / 2));
	}
}

static gboolean gtk_combo_box_text_pointer_press(GtkWidget *widget, double x, double y)
{
	(void)x;
	(void)y;
	if (!gtk_widget_is_sensitive(widget))
		return FALSE;
	return gtk_widget_contains(widget, x, y);
}

static gboolean gtk_combo_box_text_key_handler(GtkWidget *widget, GdkEvent *event, gpointer data)
{
	(void)data;
	GtkComboBoxText *self = GTK_COMBO_BOX_TEXT(widget);
	GtkComboBoxTextPrivate *priv = combo_priv(self);
	if (gdk_event_get_event_type(event) != GDK_KEY_PRESS)
		return FALSE;
	if (!gtk_widget_is_sensitive(widget))
		return FALSE;
	guint keyval = gdk_key_event_get_keyval(event);
	if (keyval == GDK_KEY_Up || keyval == GDK_KEY_KP_Up) {
		if (priv->n_items == 0)
			return TRUE;
		int next = priv->active <= 0 ? 0 : priv->active - 1;
		gtk_combo_box_set_active(self, next);
		return TRUE;
	}
	if (keyval == GDK_KEY_Down || keyval == GDK_KEY_KP_Down) {
		if (priv->n_items == 0)
			return TRUE;
		int next = priv->active < 0 ? 0 :
			   (priv->active + 1 < (int)priv->n_items ? priv->active + 1 :
								    (int)priv->n_items - 1);
		gtk_combo_box_set_active(self, next);
		return TRUE;
	}
	return FALSE;
}

static void gtk_combo_box_text_dispose(GObject *object)
{
	GtkComboBoxText *self = GTK_COMBO_BOX_TEXT(object);
	GtkComboBoxTextPrivate *priv = combo_priv(self);
	if (priv->entry) {
		GtkWidget *entry = priv->entry;
		priv->entry = NULL;
		gtk_widget_unparent(entry);
	}
	if (priv->dropdown) {
		GtkWidget *dropdown = priv->dropdown;
		priv->dropdown = NULL;
		gtk_widget_unparent(dropdown);
	}
	if (priv->model) {
		g_object_unref(priv->model);
		priv->model = NULL;
	}
	G_OBJECT_CLASS(gtk_combo_box_text_parent_class)->dispose(object);
}

static void gtk_combo_box_text_finalize(GObject *object)
{
	GtkComboBoxTextPrivate *priv = combo_priv(GTK_COMBO_BOX_TEXT(object));
	for (guint i = 0; i < priv->n_items; i++) {
		g_free(priv->ids[i]);
		g_free(priv->texts[i]);
	}
	g_free(priv->ids);
	g_free(priv->texts);
	priv->ids = NULL;
	priv->texts = NULL;
	priv->n_items = 0;
	priv->alloc = 0;
	G_OBJECT_CLASS(gtk_combo_box_text_parent_class)->finalize(object);
}

static void gtk_combo_box_text_class_init(GtkComboBoxTextClass *klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS(klass);
	GtkWidgetClass *widget_class = GTK_WIDGET_CLASS(klass);
	object_class->set_property = gtk_combo_box_text_set_property;
	object_class->get_property = gtk_combo_box_text_get_property;
	object_class->dispose = gtk_combo_box_text_dispose;
	object_class->finalize = gtk_combo_box_text_finalize;
	widget_class->measure = gtk_combo_box_text_measure;
	widget_class->size_allocate = gtk_combo_box_text_size_allocate;
	widget_class->snapshot = gtk_combo_box_text_snapshot;
	widget_class->pointer_press = gtk_combo_box_text_pointer_press;
	gtk_widget_class_set_css_name(widget_class, "comboboxtext");

	combo_props[PROP_COMBO_ACTIVE] =
		g_param_spec_int("active", "Active", "Active item index", -1, G_MAXINT, -1,
				 G_PARAM_READWRITE | G_PARAM_EXPLICIT_NOTIFY);
	combo_props[PROP_COMBO_ACTIVE_ID] =
		g_param_spec_string("active-id", "Active id", "Active item id", NULL,
				    G_PARAM_READWRITE | G_PARAM_EXPLICIT_NOTIFY);
	combo_props[PROP_COMBO_HAS_ENTRY] =
		g_param_spec_boolean("has-entry", "Has entry", "Whether the combo has an entry",
				     FALSE, G_PARAM_READABLE);
	combo_props[PROP_COMBO_ENTRY_TEXT] =
		g_param_spec_string("entry-text", "Entry text", "Entry text", "",
				    G_PARAM_READWRITE);
	g_object_class_install_properties(object_class, N_COMBO_PROPS, combo_props);

	combo_signals[SIG_COMBO_CHANGED] =
		g_signal_new("changed", GTK_TYPE_COMBO_BOX_TEXT, G_SIGNAL_RUN_LAST, 0, NULL, NULL,
			     NULL, G_TYPE_NONE, 0);
}

static void gtk_combo_box_text_init(GtkComboBoxText *self)
{
	/* with_entry is set by the concrete constructors after init. */
	GtkComboBoxTextPrivate *priv = combo_priv(self);
	priv->active = -1;
	gtk_widget_set_can_focus(GTK_WIDGET(self), TRUE);
	dtk_widget_set_key_handler(GTK_WIDGET(self), gtk_combo_box_text_key_handler, NULL);
}

static void combo_setup(GtkComboBoxText *self, gboolean with_entry)
{
	GtkComboBoxTextPrivate *priv = combo_priv(self);
	priv->model = gtk_string_list_new(NULL);
	priv->dropdown = gtk_drop_down_new(G_LIST_MODEL(g_object_ref(priv->model)), NULL);
	gtk_widget_set_hexpand(priv->dropdown, TRUE);
	gtk_widget_set_vexpand(priv->dropdown, TRUE);
	gtk_widget_set_parent(priv->dropdown, GTK_WIDGET(self));
	g_signal_connect(priv->dropdown, "notify::selected", G_CALLBACK(on_dropdown_selected),
			 self);
	if (with_entry) {
		priv->entry = gtk_entry_new();
		gtk_widget_set_hexpand(priv->entry, TRUE);
		gtk_widget_set_vexpand(priv->entry, TRUE);
		gtk_widget_set_parent(priv->entry, GTK_WIDGET(self));
		g_signal_connect(priv->entry, "changed", G_CALLBACK(on_entry_changed), self);
	}
}

GtkWidget *gtk_combo_box_text_new(void)
{
	GtkComboBoxText *self = g_object_new(GTK_TYPE_COMBO_BOX_TEXT, NULL);
	combo_setup(self, FALSE);
	return GTK_WIDGET(self);
}

GtkWidget *gtk_combo_box_text_new_with_entry(void)
{
	GtkComboBoxText *self = g_object_new(GTK_TYPE_COMBO_BOX_TEXT, NULL);
	combo_setup(self, TRUE);
	return GTK_WIDGET(self);
}

void gtk_combo_box_text_append(GtkComboBoxText *combo_box, const char *id, const char *text)
{
	g_return_if_fail(GTK_IS_COMBO_BOX_TEXT(combo_box));
	GtkComboBoxTextPrivate *priv = combo_priv(combo_box);
	combo_insert_internal(combo_box, (int)priv->n_items, id, text);
}

void gtk_combo_box_text_prepend(GtkComboBoxText *combo_box, const char *id, const char *text)
{
	g_return_if_fail(GTK_IS_COMBO_BOX_TEXT(combo_box));
	combo_insert_internal(combo_box, 0, id, text);
}

void gtk_combo_box_text_insert(GtkComboBoxText *combo_box, int position, const char *id,
			       const char *text)
{
	g_return_if_fail(GTK_IS_COMBO_BOX_TEXT(combo_box));
	combo_insert_internal(combo_box, position, id, text);
}

void gtk_combo_box_text_append_text(GtkComboBoxText *combo_box, const char *text)
{
	gtk_combo_box_text_append(combo_box, NULL, text);
}

void gtk_combo_box_text_prepend_text(GtkComboBoxText *combo_box, const char *text)
{
	gtk_combo_box_text_prepend(combo_box, NULL, text);
}

void gtk_combo_box_text_insert_text(GtkComboBoxText *combo_box, int position, const char *text)
{
	gtk_combo_box_text_insert(combo_box, position, NULL, text);
}

void gtk_combo_box_text_remove(GtkComboBoxText *combo_box, int position)
{
	g_return_if_fail(GTK_IS_COMBO_BOX_TEXT(combo_box));
	combo_remove_internal(combo_box, position);
}

void gtk_combo_box_text_remove_all(GtkComboBoxText *combo_box)
{
	g_return_if_fail(GTK_IS_COMBO_BOX_TEXT(combo_box));
	GtkComboBoxTextPrivate *priv = combo_priv(combo_box);
	guint old_n = priv->n_items;
	if (old_n == 0)
		return;
	for (guint i = 0; i < old_n; i++) {
		g_free(priv->ids[i]);
		g_free(priv->texts[i]);
		priv->ids[i] = NULL;
		priv->texts[i] = NULL;
	}
	priv->n_items = 0;
	gboolean had_active = priv->active != -1;
	priv->active = -1;
	gboolean old = priv->updating;
	priv->updating = TRUE;
	gtk_string_list_splice(priv->model, 0, old_n, NULL);
	priv->updating = old;
	combo_sync_dropdown(combo_box);
	if (had_active) {
		combo_notify_active(combo_box);
		combo_emit_changed(combo_box);
	}
	gtk_widget_queue_resize(GTK_WIDGET(combo_box));
	gtk_widget_queue_draw(GTK_WIDGET(combo_box));
}

char *gtk_combo_box_text_get_active_text(GtkComboBoxText *combo_box)
{
	g_return_val_if_fail(GTK_IS_COMBO_BOX_TEXT(combo_box), NULL);
	GtkComboBoxTextPrivate *priv = combo_priv(combo_box);
	if (priv->entry)
		return g_strdup(gtk_entry_get_text(GTK_ENTRY(priv->entry)));
	const char *text = combo_text_at(priv, priv->active);
	return text ? g_strdup(text) : NULL;
}

int gtk_combo_box_get_active(GtkComboBoxText *combo_box)
{
	g_return_val_if_fail(GTK_IS_COMBO_BOX_TEXT(combo_box), -1);
	return combo_priv(combo_box)->active;
}

void gtk_combo_box_set_active(GtkComboBoxText *combo_box, int index)
{
	g_return_if_fail(GTK_IS_COMBO_BOX_TEXT(combo_box));
	GtkComboBoxTextPrivate *priv = combo_priv(combo_box);
	if (index < -1 || (index >= 0 && (guint)index >= priv->n_items))
		index = -1;
	if (priv->active == index)
		return;
	priv->active = index;
	if (priv->entry && index >= 0)
		combo_set_entry_text(priv, priv->texts[index]);
	combo_sync_dropdown(combo_box);
	combo_notify_active(combo_box);
	combo_emit_changed(combo_box);
	gtk_widget_queue_draw(GTK_WIDGET(combo_box));
}

const char *gtk_combo_box_get_active_id(GtkComboBoxText *combo_box)
{
	g_return_val_if_fail(GTK_IS_COMBO_BOX_TEXT(combo_box), NULL);
	GtkComboBoxTextPrivate *priv = combo_priv(combo_box);
	if (priv->active < 0 || (guint)priv->active >= priv->n_items)
		return NULL;
	return priv->ids[priv->active];
}

gboolean gtk_combo_box_set_active_id(GtkComboBoxText *combo_box, const char *active_id)
{
	g_return_val_if_fail(GTK_IS_COMBO_BOX_TEXT(combo_box), FALSE);
	GtkComboBoxTextPrivate *priv = combo_priv(combo_box);
	if (!active_id) {
		gtk_combo_box_set_active(combo_box, -1);
		return TRUE;
	}
	for (guint i = 0; i < priv->n_items; i++) {
		if (priv->ids[i] && strcmp(priv->ids[i], active_id) == 0) {
			gtk_combo_box_set_active(combo_box, (int)i);
			return TRUE;
		}
	}
	return FALSE;
}

GtkWidget *gtk_combo_box_get_entry(GtkComboBoxText *combo_box)
{
	g_return_val_if_fail(GTK_IS_COMBO_BOX_TEXT(combo_box), NULL);
	return combo_priv(combo_box)->entry;
}

gboolean gtk_combo_box_get_has_entry(GtkComboBoxText *combo_box)
{
	g_return_val_if_fail(GTK_IS_COMBO_BOX_TEXT(combo_box), FALSE);
	return combo_priv(combo_box)->entry != NULL;
}
