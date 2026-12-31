/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * AdwLayout, AdwLayoutSlot and AdwMultiLayoutView.
 */
#include "adw-private.h"

#include <string.h>

/* ================================================================== */
/* AdwLayout                                                          */
/* ================================================================== */

struct _AdwLayout {
	GObject parent_instance;
	GtkWidget *content; /* strong ref */
	char *name;
};

G_DEFINE_FINAL_TYPE(AdwLayout, adw_layout, G_TYPE_OBJECT)

enum {
	LAYOUT_PROP_0,
	LAYOUT_PROP_CONTENT,
	LAYOUT_PROP_NAME,
	N_LAYOUT_PROPS
};
static GParamSpec *layout_props[N_LAYOUT_PROPS];

static void adw_layout_get_property(GObject *object, guint prop_id, GValue *value,
				    GParamSpec *pspec)
{
	(void)pspec;
	AdwLayout *self = ADW_LAYOUT(object);
	switch (prop_id) {
	case LAYOUT_PROP_CONTENT:
		g_value_set_object(value, self->content);
		break;
	case LAYOUT_PROP_NAME:
		g_value_set_string(value, self->name);
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
		break;
	}
}

static void adw_layout_set_property(GObject *object, guint prop_id, const GValue *value,
				    GParamSpec *pspec)
{
	(void)pspec;
	AdwLayout *self = ADW_LAYOUT(object);
	switch (prop_id) {
	case LAYOUT_PROP_CONTENT: {
		GtkWidget *content = g_value_get_object(value);
		if (self->content == content)
			break;
		if (self->content) {
			if (gtk_widget_get_parent(self->content))
				gtk_widget_unparent(self->content);
			g_clear_object(&self->content);
		}
		if (content)
			self->content = g_object_ref_sink(content);
		break;
	}
	case LAYOUT_PROP_NAME:
		adw_layout_set_name(self, g_value_get_string(value));
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
		break;
	}
}

static void adw_layout_dispose(GObject *object)
{
	AdwLayout *self = ADW_LAYOUT(object);
	if (self->content) {
		if (gtk_widget_get_parent(self->content))
			gtk_widget_unparent(self->content);
		g_clear_object(&self->content);
	}
	g_clear_pointer(&self->name, g_free);
	G_OBJECT_CLASS(adw_layout_parent_class)->dispose(object);
}

static void adw_layout_class_init(AdwLayoutClass *klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS(klass);
	object_class->get_property = adw_layout_get_property;
	object_class->set_property = adw_layout_set_property;
	object_class->dispose = adw_layout_dispose;

	layout_props[LAYOUT_PROP_CONTENT] =
		g_param_spec_object("content", "Content", "Content widget", GTK_TYPE_WIDGET,
				    G_PARAM_READWRITE | G_PARAM_CONSTRUCT_ONLY);
	layout_props[LAYOUT_PROP_NAME] =
		g_param_spec_string("name", "Name", "Layout name", NULL, G_PARAM_READWRITE);
	g_object_class_install_properties(object_class, N_LAYOUT_PROPS, layout_props);
}

static void adw_layout_init(AdwLayout *self)
{
	self->content = NULL;
	self->name = NULL;
}

AdwLayout *adw_layout_new(GtkWidget *content)
{
	g_return_val_if_fail(!content || GTK_IS_WIDGET(content), NULL);
	AdwLayout *self = g_object_new(ADW_TYPE_LAYOUT, NULL);
	if (content)
		self->content = g_object_ref_sink(content);
	return self;
}

GtkWidget *adw_layout_get_content(AdwLayout *self)
{
	g_return_val_if_fail(ADW_IS_LAYOUT(self), NULL);
	return self->content;
}

const char *adw_layout_get_name(AdwLayout *self)
{
	g_return_val_if_fail(ADW_IS_LAYOUT(self), NULL);
	return self->name;
}

void adw_layout_set_name(AdwLayout *self, const char *name)
{
	g_return_if_fail(ADW_IS_LAYOUT(self));
	if (g_strcmp0(self->name, name) == 0)
		return;
	g_free(self->name);
	self->name = g_strdup(name);
	g_object_notify_by_pspec(G_OBJECT(self), layout_props[LAYOUT_PROP_NAME]);
}

/* ================================================================== */
/* AdwLayoutSlot                                                      */
/* ================================================================== */

struct _AdwLayoutSlot {
	GtkWidget parent_instance;
};

typedef struct {
	char *id;
	GtkWidget *child; /* borrowed, parented to slot */
} AdwLayoutSlotPrivate;

G_DEFINE_FINAL_TYPE_WITH_PRIVATE(AdwLayoutSlot, adw_layout_slot, GTK_TYPE_WIDGET)

enum {
	SLOT_PROP_0 = 4400,
	SLOT_PROP_ID,
	N_SLOT_PROPS
};
static GParamSpec *slot_props[N_SLOT_PROPS];

static AdwLayoutSlotPrivate *slot_priv(AdwLayoutSlot *self)
{
	return g_type_instance_get_private((GTypeInstance *)self, ADW_TYPE_LAYOUT_SLOT);
}

static void adw_layout_slot_get_property(GObject *object, guint prop_id, GValue *value,
					 GParamSpec *pspec)
{
	(void)pspec;
	AdwLayoutSlot *self = ADW_LAYOUT_SLOT(object);
	switch (prop_id) {
	case SLOT_PROP_ID:
		g_value_set_string(value, slot_priv(self)->id);
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
		break;
	}
}

static void adw_layout_slot_set_property(GObject *object, guint prop_id, const GValue *value,
					 GParamSpec *pspec)
{
	(void)pspec;
	AdwLayoutSlot *self = ADW_LAYOUT_SLOT(object);
	switch (prop_id) {
	case SLOT_PROP_ID:
		slot_priv(self)->id = g_strdup(g_value_get_string(value));
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
		break;
	}
}

static void adw_layout_slot_measure(GtkWidget *widget, GtkOrientation orientation,
				    int for_size, int *minimum, int *natural,
				    int *minimum_baseline, int *natural_baseline)
{
	AdwLayoutSlot *self = ADW_LAYOUT_SLOT(widget);
	AdwLayoutSlotPrivate *priv = slot_priv(self);
	int cmin = 0, cnat = 0, cminb = -1, cnatb = -1;
	if (priv->child && gtk_widget_should_layout(priv->child)) {
		const DtkCssStyle *css = dtk_widget_get_css_style(widget);
		int child_for = for_size;
		if (for_size >= 0) {
			int pad = orientation == GTK_ORIENTATION_HORIZONTAL ?
					  css->padding_left + css->padding_right :
					  css->padding_top + css->padding_bottom;
			child_for = for_size - pad;
			if (child_for < 0)
				child_for = 0;
		}
		gtk_widget_measure(priv->child, orientation, child_for, &cmin, &cnat,
				   &cminb, &cnatb);
	}
	const DtkCssStyle *css = dtk_widget_get_css_style(widget);
	int pad = orientation == GTK_ORIENTATION_HORIZONTAL ?
			  css->padding_left + css->padding_right :
			  css->padding_top + css->padding_bottom;
	int floor = orientation == GTK_ORIENTATION_HORIZONTAL ? css->min_width :
								       css->min_height;
	int min = cmin + pad;
	int nat = cnat + pad;
	if (min < floor)
		min = floor;
	if (nat < min)
		nat = min;
	if (minimum)
		*minimum = min;
	if (natural)
		*natural = nat;
	if (minimum_baseline)
		*minimum_baseline = cminb;
	if (natural_baseline)
		*natural_baseline = cnatb;
}

static void adw_layout_slot_size_allocate(GtkWidget *widget, int width, int height,
					  int baseline)
{
	AdwLayoutSlot *self = ADW_LAYOUT_SLOT(widget);
	AdwLayoutSlotPrivate *priv = slot_priv(self);
	if (!priv->child || !gtk_widget_should_layout(priv->child))
		return;
	const DtkCssStyle *css = dtk_widget_get_css_style(widget);
	int cw = width - css->padding_left - css->padding_right;
	int ch = height - css->padding_top - css->padding_bottom;
	if (cw < 0)
		cw = 0;
	if (ch < 0)
		ch = 0;
	dtk_widget_layout_child(widget, priv->child, css->padding_left, css->padding_top, cw,
				ch, baseline);
}

static void adw_layout_slot_snapshot(GtkWidget *widget, GtkSnapshot *snapshot)
{
	dtk_widget_paint_background(widget, snapshot, 0.0f);
	dtk_widget_snapshot_children(widget, snapshot);
}

static void adw_layout_slot_dispose(GObject *object)
{
	AdwLayoutSlot *self = ADW_LAYOUT_SLOT(object);
	AdwLayoutSlotPrivate *priv = slot_priv(self);
	priv->child = NULL;
	g_clear_pointer(&priv->id, g_free);
	G_OBJECT_CLASS(adw_layout_slot_parent_class)->dispose(object);
}

static void adw_layout_slot_class_init(AdwLayoutSlotClass *klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS(klass);
	GtkWidgetClass *widget_class = GTK_WIDGET_CLASS(klass);
	object_class->get_property = adw_layout_slot_get_property;
	object_class->set_property = adw_layout_slot_set_property;
	object_class->dispose = adw_layout_slot_dispose;
	widget_class->measure = adw_layout_slot_measure;
	widget_class->size_allocate = adw_layout_slot_size_allocate;
	widget_class->snapshot = adw_layout_slot_snapshot;
	gtk_widget_class_set_css_name(widget_class, "layoutslot");

	slot_props[SLOT_PROP_ID] =
		g_param_spec_string("id", "ID", "Slot ID", NULL,
				    G_PARAM_READWRITE | G_PARAM_CONSTRUCT_ONLY);
	g_object_class_install_properties(object_class, N_SLOT_PROPS, slot_props);
}

static void adw_layout_slot_init(AdwLayoutSlot *self)
{
	AdwLayoutSlotPrivate *priv = slot_priv(self);
	priv->id = NULL;
	priv->child = NULL;
}

GtkWidget *adw_layout_slot_new(const char *id)
{
	AdwLayoutSlot *self = g_object_new(ADW_TYPE_LAYOUT_SLOT, NULL);
	slot_priv(self)->id = g_strdup(id ? id : "");
	return GTK_WIDGET(self);
}

const char *adw_layout_slot_get_slot_id(AdwLayoutSlot *self)
{
	g_return_val_if_fail(ADW_IS_LAYOUT_SLOT(self), NULL);
	return slot_priv(self)->id;
}

GtkWidget *dtk_adw_layout_slot_get_child(AdwLayoutSlot *slot)
{
	g_return_val_if_fail(ADW_IS_LAYOUT_SLOT(slot), NULL);
	return slot_priv(slot)->child;
}

void dtk_adw_layout_slot_set_child(AdwLayoutSlot *slot, GtkWidget *child)
{
	g_return_if_fail(ADW_IS_LAYOUT_SLOT(slot));
	AdwLayoutSlotPrivate *priv = slot_priv(slot);
	if (priv->child == child)
		return;
	if (priv->child) {
		GtkWidget *old = priv->child;
		priv->child = NULL;
		if (gtk_widget_get_parent(old) == GTK_WIDGET(slot))
			gtk_widget_unparent(old);
	}
	if (child) {
		if (gtk_widget_get_parent(child) != NULL) {
			g_warning("AdwLayoutSlot: child already has a parent");
			return;
		}
		priv->child = child;
		gtk_widget_set_parent(child, GTK_WIDGET(slot));
	}
	dtk_adw_queue_update(GTK_WIDGET(slot));
}

/* ================================================================== */
/* AdwMultiLayoutView                                                 */
/* ================================================================== */

struct _AdwMultiLayoutView {
	GtkWidget parent_instance;
};

typedef struct {
	GPtrArray *layouts; /* AdwLayout* owned (no free func) */
	GHashTable *children; /* char* id -> GtkWidget* strong ref */
	GPtrArray *active_slots; /* AdwLayoutSlot* borrowed */
	AdwLayout *layout; /* borrowed from layouts */
} AdwMultiLayoutViewPrivate;

G_DEFINE_FINAL_TYPE_WITH_PRIVATE(AdwMultiLayoutView, adw_multi_layout_view,
				 GTK_TYPE_WIDGET)

enum {
	MLV_PROP_0 = 4500,
	MLV_PROP_LAYOUT,
	MLV_PROP_LAYOUT_NAME,
	N_MLV_PROPS
};
static GParamSpec *mlv_props[N_MLV_PROPS];

static AdwMultiLayoutViewPrivate *mlv_priv(AdwMultiLayoutView *self)
{
	return g_type_instance_get_private((GTypeInstance *)self,
					   ADW_TYPE_MULTI_LAYOUT_VIEW);
}

static void mlv_collect_slots_rec(GtkWidget *widget, GPtrArray *out)
{
	if (ADW_IS_LAYOUT_SLOT(widget)) {
		g_ptr_array_add(out, widget);
		return;
	}
	for (GtkWidget *child = gtk_widget_get_first_child(widget); child;
	     child = gtk_widget_get_next_sibling(child))
		mlv_collect_slots_rec(child, out);
}

static void mlv_clear_active_slots(AdwMultiLayoutView *self)
{
	AdwMultiLayoutViewPrivate *priv = mlv_priv(self);
	if (!priv->active_slots)
		return;
	for (guint i = 0; i < priv->active_slots->len; i++) {
		AdwLayoutSlot *slot = g_ptr_array_index(priv->active_slots, i);
		if (slot)
			dtk_adw_layout_slot_set_child(slot, NULL);
	}
	g_ptr_array_set_size(priv->active_slots, 0);
}

static void mlv_populate_slots(AdwMultiLayoutView *self)
{
	AdwMultiLayoutViewPrivate *priv = mlv_priv(self);
	if (!priv->active_slots)
		return;
	for (guint i = 0; i < priv->active_slots->len; i++) {
		AdwLayoutSlot *slot = g_ptr_array_index(priv->active_slots, i);
		const char *id = adw_layout_slot_get_slot_id(slot);
		GtkWidget *child = id ? g_hash_table_lookup(priv->children, id) : NULL;
		if (child && gtk_widget_get_parent(child) == NULL)
			dtk_adw_layout_slot_set_child(slot, child);
	}
}

static void mlv_deactivate_current(AdwMultiLayoutView *self)
{
	AdwMultiLayoutViewPrivate *priv = mlv_priv(self);
	if (!priv->layout)
		return;
	mlv_clear_active_slots(self);
	GtkWidget *content = adw_layout_get_content(priv->layout);
	if (content && gtk_widget_get_parent(content) == GTK_WIDGET(self))
		gtk_widget_unparent(content);
	priv->layout = NULL;
}

static void mlv_activate_layout(AdwMultiLayoutView *self, AdwLayout *layout)
{
	AdwMultiLayoutViewPrivate *priv = mlv_priv(self);
	if (priv->layout == layout)
		return;
	mlv_deactivate_current(self);
	priv->layout = layout;
	if (layout) {
		GtkWidget *content = adw_layout_get_content(layout);
		if (content) {
			if (gtk_widget_get_parent(content) != NULL) {
				g_warning("AdwMultiLayoutView: layout content already has a parent");
			} else {
				gtk_widget_set_parent(content, GTK_WIDGET(self));
				mlv_collect_slots_rec(content, priv->active_slots);
				mlv_populate_slots(self);
			}
		}
	}
	g_object_notify_by_pspec(G_OBJECT(self), mlv_props[MLV_PROP_LAYOUT]);
	g_object_notify_by_pspec(G_OBJECT(self), mlv_props[MLV_PROP_LAYOUT_NAME]);
	dtk_adw_queue_update(GTK_WIDGET(self));
}

static void mlv_on_layout_name_changed(GObject *object, GParamSpec *pspec, gpointer user_data)
{
	(void)object;
	(void)pspec;
	AdwMultiLayoutView *self = ADW_MULTI_LAYOUT_VIEW(user_data);
	AdwMultiLayoutViewPrivate *priv = mlv_priv(self);
	if (priv->layout == ADW_LAYOUT(object))
		g_object_notify_by_pspec(G_OBJECT(self), mlv_props[MLV_PROP_LAYOUT_NAME]);
}

static void adw_multi_layout_view_get_property(GObject *object, guint prop_id,
					       GValue *value, GParamSpec *pspec)
{
	(void)pspec;
	AdwMultiLayoutView *self = ADW_MULTI_LAYOUT_VIEW(object);
	AdwMultiLayoutViewPrivate *priv = mlv_priv(self);
	switch (prop_id) {
	case MLV_PROP_LAYOUT:
		g_value_set_object(value, priv->layout);
		break;
	case MLV_PROP_LAYOUT_NAME:
		g_value_set_string(value, priv->layout ? adw_layout_get_name(priv->layout) :
								 NULL);
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
		break;
	}
}

static void adw_multi_layout_view_set_property(GObject *object, guint prop_id,
					       const GValue *value, GParamSpec *pspec)
{
	(void)pspec;
	AdwMultiLayoutView *self = ADW_MULTI_LAYOUT_VIEW(object);
	switch (prop_id) {
	case MLV_PROP_LAYOUT:
		adw_multi_layout_view_set_layout(self, g_value_get_object(value));
		break;
	case MLV_PROP_LAYOUT_NAME:
		adw_multi_layout_view_set_layout_name(self, g_value_get_string(value));
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
		break;
	}
}

static void adw_multi_layout_view_measure(GtkWidget *widget, GtkOrientation orientation,
					  int for_size, int *minimum, int *natural,
					  int *minimum_baseline, int *natural_baseline)
{
	AdwMultiLayoutView *self = ADW_MULTI_LAYOUT_VIEW(widget);
	AdwMultiLayoutViewPrivate *priv = mlv_priv(self);
	GtkWidget *content = priv->layout ? adw_layout_get_content(priv->layout) : NULL;
	int cmin = 0, cnat = 0, cminb = -1, cnatb = -1;
	if (content && gtk_widget_should_layout(content)) {
		const DtkCssStyle *css = dtk_widget_get_css_style(widget);
		int child_for = for_size;
		if (for_size >= 0) {
			int pad = orientation == GTK_ORIENTATION_HORIZONTAL ?
					  css->padding_left + css->padding_right :
					  css->padding_top + css->padding_bottom;
			child_for = for_size - pad;
			if (child_for < 0)
				child_for = 0;
		}
		gtk_widget_measure(content, orientation, child_for, &cmin, &cnat, &cminb,
				   &cnatb);
	}
	const DtkCssStyle *css = dtk_widget_get_css_style(widget);
	int pad = orientation == GTK_ORIENTATION_HORIZONTAL ?
			  css->padding_left + css->padding_right :
			  css->padding_top + css->padding_bottom;
	int floor = orientation == GTK_ORIENTATION_HORIZONTAL ? css->min_width :
								       css->min_height;
	int min = cmin + pad;
	int nat = cnat + pad;
	if (min < floor)
		min = floor;
	if (nat < min)
		nat = min;
	if (minimum)
		*minimum = min;
	if (natural)
		*natural = nat;
	if (minimum_baseline)
		*minimum_baseline = cminb;
	if (natural_baseline)
		*natural_baseline = cnatb;
}

static void adw_multi_layout_view_size_allocate(GtkWidget *widget, int width, int height,
						int baseline)
{
	AdwMultiLayoutView *self = ADW_MULTI_LAYOUT_VIEW(widget);
	AdwMultiLayoutViewPrivate *priv = mlv_priv(self);
	GtkWidget *content = priv->layout ? adw_layout_get_content(priv->layout) : NULL;
	if (!content || !gtk_widget_should_layout(content))
		return;
	const DtkCssStyle *css = dtk_widget_get_css_style(widget);
	int cw = width - css->padding_left - css->padding_right;
	int ch = height - css->padding_top - css->padding_bottom;
	if (cw < 0)
		cw = 0;
	if (ch < 0)
		ch = 0;
	dtk_widget_layout_child(widget, content, css->padding_left, css->padding_top, cw, ch,
				baseline);
}

static void adw_multi_layout_view_snapshot(GtkWidget *widget, GtkSnapshot *snapshot)
{
	dtk_widget_paint_background(widget, snapshot, 0.0f);
	dtk_widget_snapshot_children(widget, snapshot);
}

static void adw_multi_layout_view_dispose(GObject *object)
{
	AdwMultiLayoutView *self = ADW_MULTI_LAYOUT_VIEW(object);
	AdwMultiLayoutViewPrivate *priv = mlv_priv(self);
	mlv_deactivate_current(self);
	if (priv->active_slots)
		g_ptr_array_set_size(priv->active_slots, 0);
	if (priv->children) {
		g_hash_table_remove_all(priv->children);
	}
	if (priv->layouts) {
		for (guint i = 0; i < priv->layouts->len; i++) {
			AdwLayout *layout = g_ptr_array_index(priv->layouts, i);
			if (layout)
				g_object_unref(layout);
		}
		g_ptr_array_set_size(priv->layouts, 0);
	}
	G_OBJECT_CLASS(adw_multi_layout_view_parent_class)->dispose(object);
}

static void adw_multi_layout_view_finalize(GObject *object)
{
	AdwMultiLayoutView *self = ADW_MULTI_LAYOUT_VIEW(object);
	AdwMultiLayoutViewPrivate *priv = mlv_priv(self);
	g_clear_pointer(&priv->layouts, g_ptr_array_unref);
	g_clear_pointer(&priv->active_slots, g_ptr_array_unref);
	if (priv->children) {
		g_hash_table_destroy(priv->children);
		priv->children = NULL;
	}
	G_OBJECT_CLASS(adw_multi_layout_view_parent_class)->finalize(object);
}

static void adw_multi_layout_view_class_init(AdwMultiLayoutViewClass *klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS(klass);
	GtkWidgetClass *widget_class = GTK_WIDGET_CLASS(klass);
	object_class->get_property = adw_multi_layout_view_get_property;
	object_class->set_property = adw_multi_layout_view_set_property;
	object_class->dispose = adw_multi_layout_view_dispose;
	object_class->finalize = adw_multi_layout_view_finalize;
	widget_class->measure = adw_multi_layout_view_measure;
	widget_class->size_allocate = adw_multi_layout_view_size_allocate;
	widget_class->snapshot = adw_multi_layout_view_snapshot;
	gtk_widget_class_set_css_name(widget_class, "multilayoutview");

	mlv_props[MLV_PROP_LAYOUT] =
		g_param_spec_object("layout", "Layout", "Current layout", ADW_TYPE_LAYOUT,
				    G_PARAM_READWRITE);
	mlv_props[MLV_PROP_LAYOUT_NAME] =
		g_param_spec_string("layout-name", "Layout name", "Current layout name", NULL,
				    G_PARAM_READWRITE);
	g_object_class_install_properties(object_class, N_MLV_PROPS, mlv_props);
}

static void adw_multi_layout_view_init(AdwMultiLayoutView *self)
{
	AdwMultiLayoutViewPrivate *priv = mlv_priv(self);
	priv->layouts = g_ptr_array_new();
	priv->children = g_hash_table_new_full(g_str_hash, g_str_equal, g_free,
					       (GDestroyNotify)g_object_unref);
	priv->active_slots = g_ptr_array_new();
	priv->layout = NULL;
}

GtkWidget *adw_multi_layout_view_new(void)
{
	return g_object_new(ADW_TYPE_MULTI_LAYOUT_VIEW, NULL);
}

AdwLayout *adw_multi_layout_view_get_layout(AdwMultiLayoutView *self)
{
	g_return_val_if_fail(ADW_IS_MULTI_LAYOUT_VIEW(self), NULL);
	return mlv_priv(self)->layout;
}

void adw_multi_layout_view_set_layout(AdwMultiLayoutView *self, AdwLayout *layout)
{
	g_return_if_fail(ADW_IS_MULTI_LAYOUT_VIEW(self));
	g_return_if_fail(!layout || ADW_IS_LAYOUT(layout));
	AdwMultiLayoutViewPrivate *priv = mlv_priv(self);
	if (layout && !g_ptr_array_find(priv->layouts, layout, NULL)) {
		g_warning("adw_multi_layout_view_set_layout: layout is not in this view");
		return;
	}
	mlv_activate_layout(self, layout);
}

const char *adw_multi_layout_view_get_layout_name(AdwMultiLayoutView *self)
{
	g_return_val_if_fail(ADW_IS_MULTI_LAYOUT_VIEW(self), NULL);
	AdwLayout *layout = mlv_priv(self)->layout;
	return layout ? adw_layout_get_name(layout) : NULL;
}

void adw_multi_layout_view_set_layout_name(AdwMultiLayoutView *self, const char *name)
{
	g_return_if_fail(ADW_IS_MULTI_LAYOUT_VIEW(self));
	if (!name) {
		adw_multi_layout_view_set_layout(self, NULL);
		return;
	}
	AdwLayout *layout = adw_multi_layout_view_get_layout_by_name(self, name);
	if (layout)
		adw_multi_layout_view_set_layout(self, layout);
}

void adw_multi_layout_view_add_layout(AdwMultiLayoutView *self, AdwLayout *layout)
{
	g_return_if_fail(ADW_IS_MULTI_LAYOUT_VIEW(self));
	g_return_if_fail(ADW_IS_LAYOUT(layout));
	AdwMultiLayoutViewPrivate *priv = mlv_priv(self);
	if (g_ptr_array_find(priv->layouts, layout, NULL))
		return;
	/* Takes ownership of the caller's reference. */
	g_ptr_array_add(priv->layouts, layout);
	g_signal_connect_object(layout, "notify::name",
				G_CALLBACK(mlv_on_layout_name_changed), self, 0);
	if (!priv->layout)
		mlv_activate_layout(self, layout);
}

void adw_multi_layout_view_remove_layout(AdwMultiLayoutView *self, AdwLayout *layout)
{
	g_return_if_fail(ADW_IS_MULTI_LAYOUT_VIEW(self));
	g_return_if_fail(ADW_IS_LAYOUT(layout));
	AdwMultiLayoutViewPrivate *priv = mlv_priv(self);
	guint idx;
	if (!g_ptr_array_find(priv->layouts, layout, &idx))
		return;
	if (priv->layout == layout)
		mlv_activate_layout(self, NULL);
	g_ptr_array_remove_index(priv->layouts, idx);
	g_object_unref(layout);
}

AdwLayout *adw_multi_layout_view_get_layout_by_name(AdwMultiLayoutView *self,
						    const char *name)
{
	g_return_val_if_fail(ADW_IS_MULTI_LAYOUT_VIEW(self), NULL);
	if (!name)
		return NULL;
	AdwMultiLayoutViewPrivate *priv = mlv_priv(self);
	for (guint i = 0; i < priv->layouts->len; i++) {
		AdwLayout *layout = g_ptr_array_index(priv->layouts, i);
		if (g_strcmp0(adw_layout_get_name(layout), name) == 0)
			return layout;
	}
	return NULL;
}

GtkWidget *adw_multi_layout_view_get_child(AdwMultiLayoutView *self, const char *id)
{
	g_return_val_if_fail(ADW_IS_MULTI_LAYOUT_VIEW(self), NULL);
	if (!id)
		return NULL;
	return g_hash_table_lookup(mlv_priv(self)->children, id);
}

void adw_multi_layout_view_set_child(AdwMultiLayoutView *self, const char *id,
				     GtkWidget *child)
{
	g_return_if_fail(ADW_IS_MULTI_LAYOUT_VIEW(self));
	g_return_if_fail(id != NULL);
	g_return_if_fail(!child || GTK_IS_WIDGET(child));
	AdwMultiLayoutViewPrivate *priv = mlv_priv(self);
	if (child && gtk_widget_get_parent(child) != NULL) {
		GtkWidget *parent = gtk_widget_get_parent(child);
		if (ADW_IS_LAYOUT_SLOT(parent))
			gtk_widget_unparent(child);
		else {
			g_warning("adw_multi_layout_view_set_child: child already has a parent");
			return;
		}
	}
	GtkWidget *old = g_hash_table_lookup(priv->children, id);
	if (old == child)
		return;
	/* Clear old child from any active slot first. */
	if (old) {
		for (guint i = 0; i < priv->active_slots->len; i++) {
			AdwLayoutSlot *slot = g_ptr_array_index(priv->active_slots, i);
			if (dtk_adw_layout_slot_get_child(slot) == old)
				dtk_adw_layout_slot_set_child(slot, NULL);
		}
	}
	if (child)
		g_hash_table_replace(priv->children, g_strdup(id),
				     g_object_ref_sink(child));
	else
		g_hash_table_remove(priv->children, id);
	if (child) {
		for (guint i = 0; i < priv->active_slots->len; i++) {
			AdwLayoutSlot *slot = g_ptr_array_index(priv->active_slots, i);
			if (g_strcmp0(adw_layout_slot_get_slot_id(slot), id) == 0 &&
			    gtk_widget_get_parent(child) == NULL)
				dtk_adw_layout_slot_set_child(slot, child);
		}
	}
	dtk_adw_queue_update(GTK_WIDGET(self));
}
