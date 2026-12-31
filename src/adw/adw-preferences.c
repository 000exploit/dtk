/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * AdwPreferencesGroup, AdwPreferencesPage and AdwPreferencesDialog.
 */
#include "adw-private.h"

#include <math.h>
#include <string.h>

/* ================================================================== */
/* AdwPreferencesGroup                                                */
/* ================================================================== */

typedef struct {
	GtkWidget *root_box;
	GtkWidget *header_box;
	GtkWidget *title_label;
	GtkWidget *description_label;
	GtkWidget *listbox;
	GtkWidget *header_suffix;
	char *title;
	char *description;
	gboolean separate_rows;
	GListModel *model;
	gulong model_handler;
	GtkListBoxCreateWidgetFunc create_func;
	gpointer user_data;
	GDestroyNotify user_data_free_func;
} AdwPreferencesGroupPrivate;

G_DEFINE_TYPE_WITH_PRIVATE(AdwPreferencesGroup, adw_preferences_group,
			   GTK_TYPE_WIDGET)

enum {
	PG_PROP_0 = 5400,
	PG_PROP_TITLE,
	PG_PROP_DESCRIPTION,
	PG_PROP_HEADER_SUFFIX,
	PG_PROP_SEPARATE_ROWS,
	N_PG_PROPS
};
static GParamSpec *pg_props[N_PG_PROPS];

static AdwPreferencesGroupPrivate *pg_priv(AdwPreferencesGroup *self)
{
	return g_type_instance_get_private((GTypeInstance *)self,
					   ADW_TYPE_PREFERENCES_GROUP);
}

static void pg_update_header(AdwPreferencesGroup *self)
{
	AdwPreferencesGroupPrivate *priv = pg_priv(self);
	gtk_label_set_text(GTK_LABEL(priv->title_label), priv->title ? priv->title : "");
	gtk_widget_set_visible(priv->title_label, priv->title && *priv->title);
	gtk_label_set_text(GTK_LABEL(priv->description_label),
			   priv->description ? priv->description : "");
	gtk_widget_set_visible(priv->description_label,
			       priv->description && *priv->description);
	if (priv->header_box)
		gtk_widget_set_visible(priv->header_box,
				       (priv->title && *priv->title) ||
				       (priv->description && *priv->description) ||
				       priv->header_suffix != NULL);
	dtk_adw_queue_update(GTK_WIDGET(self));
}

static void adw_preferences_group_get_property(GObject *object, guint prop_id,
					       GValue *value, GParamSpec *pspec)
{
	(void)pspec;
	AdwPreferencesGroup *self = ADW_PREFERENCES_GROUP(object);
	AdwPreferencesGroupPrivate *priv = pg_priv(self);
	switch (prop_id) {
	case PG_PROP_TITLE: g_value_set_string(value, priv->title); break;
	case PG_PROP_DESCRIPTION: g_value_set_string(value, priv->description); break;
	case PG_PROP_HEADER_SUFFIX: g_value_set_object(value, priv->header_suffix); break;
	case PG_PROP_SEPARATE_ROWS: g_value_set_boolean(value, priv->separate_rows); break;
	default: G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec); break;
	}
}

static void adw_preferences_group_set_property(GObject *object, guint prop_id,
					       const GValue *value, GParamSpec *pspec)
{
	(void)pspec;
	AdwPreferencesGroup *self = ADW_PREFERENCES_GROUP(object);
	switch (prop_id) {
	case PG_PROP_TITLE:
		adw_preferences_group_set_title(self, g_value_get_string(value)); break;
	case PG_PROP_DESCRIPTION:
		adw_preferences_group_set_description(self, g_value_get_string(value)); break;
	case PG_PROP_HEADER_SUFFIX:
		adw_preferences_group_set_header_suffix(self, g_value_get_object(value)); break;
	case PG_PROP_SEPARATE_ROWS:
		adw_preferences_group_set_separate_rows(self,
							g_value_get_boolean(value)); break;
	default: G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec); break;
	}
}

static void pg_detach_model(AdwPreferencesGroup *self)
{
	AdwPreferencesGroupPrivate *priv = pg_priv(self);
	if (priv->model) {
		if (priv->model_handler)
			g_signal_handler_disconnect(priv->model, priv->model_handler);
		g_clear_object(&priv->model);
	}
	priv->model_handler = 0;
	if (priv->user_data_free_func) {
		GDestroyNotify free_func = priv->user_data_free_func;
		priv->user_data_free_func = NULL;
		free_func(priv->user_data);
	}
	priv->user_data = NULL;
	priv->create_func = NULL;
}

static void adw_preferences_group_dispose(GObject *object)
{
	AdwPreferencesGroup *self = ADW_PREFERENCES_GROUP(object);
	AdwPreferencesGroupPrivate *priv = pg_priv(self);
	pg_detach_model(self);
	if (priv->header_suffix) {
		g_object_remove_weak_pointer(G_OBJECT(priv->header_suffix),
					     (gpointer *)&priv->header_suffix);
		priv->header_suffix = NULL;
	}
	g_clear_pointer(&priv->title, g_free);
	g_clear_pointer(&priv->description, g_free);
	priv->root_box = NULL;
	priv->header_box = NULL;
	priv->title_label = NULL;
	priv->description_label = NULL;
	priv->listbox = NULL;
	G_OBJECT_CLASS(adw_preferences_group_parent_class)->dispose(object);
}

static void adw_preferences_group_measure(GtkWidget *widget, GtkOrientation orientation,
					  int for_size, int *minimum, int *natural,
					  int *minimum_baseline, int *natural_baseline)
{
	AdwPreferencesGroupPrivate *priv =
		pg_priv(ADW_PREFERENCES_GROUP(widget));
	int cmin = 0, cnat = 0, cminb = -1, cnatb = -1;
	if (priv->root_box && gtk_widget_should_layout(priv->root_box)) {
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
		gtk_widget_measure(priv->root_box, orientation, child_for, &cmin, &cnat,
				   &cminb, &cnatb);
	}
	const DtkCssStyle *css = dtk_widget_get_css_style(widget);
	int pad = orientation == GTK_ORIENTATION_HORIZONTAL ?
			  css->padding_left + css->padding_right :
			  css->padding_top + css->padding_bottom;
	int floor = orientation == GTK_ORIENTATION_HORIZONTAL ? css->min_width :
								       css->min_height;
	int min = cmin + pad, nat = cnat + pad;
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

static void adw_preferences_group_size_allocate(GtkWidget *widget, int width, int height,
						int baseline)
{
	AdwPreferencesGroupPrivate *priv =
		pg_priv(ADW_PREFERENCES_GROUP(widget));
	if (!priv->root_box || !gtk_widget_should_layout(priv->root_box))
		return;
	const DtkCssStyle *css = dtk_widget_get_css_style(widget);
	int cw = width - css->padding_left - css->padding_right;
	int ch = height - css->padding_top - css->padding_bottom;
	if (cw < 0)
		cw = 0;
	if (ch < 0)
		ch = 0;
	dtk_widget_layout_child(widget, priv->root_box, css->padding_left,
				css->padding_top, cw, ch, baseline);
}

static float pg_profile_side(float d)
{
	static const float v[] = { 0.092f, 0.040f, 0.024f, 0.012f, 0.004f, 0.004f };
	if (d <= 0.5f)
		return v[0];
	int i = (int)floorf(d - 0.5f);
	float t = (d - 0.5f) - (float)i;
	if (i >= 5)
		return 0.0f;
	if (i < 0)
		return v[0];
	if (i == 4)
		return v[4] * (1.0f - t) + v[5] * t;
	return v[i] * (1.0f - t) + v[i + 1] * t;
}

static float pg_profile_bottom(float d)
{
	static const float v[] = { 0.112f, 0.070f, 0.045f, 0.029f,
				   0.016f, 0.008f, 0.004f, 0.004f };
	if (d <= 0.5f)
		return v[0];
	int i = (int)floorf(d - 0.5f);
	float t = (d - 0.5f) - (float)i;
	if (i >= 7)
		return 0.0f;
	return v[i] * (1.0f - t) + v[i + 1] * t;
}

static float pg_profile_top(float d)
{
	static const float v[] = { 0.064f, 0.020f, 0.008f, 0.004f };
	if (d <= 0.5f)
		return v[0];
	int i = (int)floorf(d - 0.5f);
	float t = (d - 0.5f) - (float)i;
	if (i >= 3)
		return 0.0f;
	return v[i] * (1.0f - t) + v[i + 1] * t;
}

static float pg_shadow_alpha(float px, float py, float rx, float ry, float rw, float rh)
{
	const float r = 12.0f;
	float cx = rx + rw * 0.5f;
	float cy = ry + rh * 0.5f;
	float qx = fabsf(px - cx) - (rw * 0.5f - r);
	float qy = fabsf(py - cy) - (rh * 0.5f - r);
	float ax = qx > 0.0f ? qx : 0.0f;
	float ay = qy > 0.0f ? qy : 0.0f;
	float dist;
	if (ax > 0.0f && ay > 0.0f)
		dist = sqrtf(ax * ax + ay * ay) - r;
	else
		dist = (qx > qy ? qx : qy) - r;
	if (dist <= 0.0f || dist > 8.5f)
		return 0.0f;
	float nx = 0.0f, ny = 0.0f;
	if (ax > 0.0f && ay > 0.0f) {
		float len = sqrtf(ax * ax + ay * ay);
		if (len > 0.0f) {
			nx = (px < cx ? -ax : ax) / len;
			ny = (py < cy ? -ay : ay) / len;
		}
	} else if (qx > qy) {
		nx = px < cx ? -1.0f : 1.0f;
	} else {
		ny = py < cy ? -1.0f : 1.0f;
	}
	float fx = fabsf(nx), fy = fabsf(ny);
	float a = 0.0f;
	if (fx > 0.0f)
		a += fx * pg_profile_side(dist);
	if (fy > 0.0f)
		a += fy * (ny > 0.0f ? pg_profile_bottom(dist) : pg_profile_top(dist));
	return a;
}

static void pg_paint_shadow_pixel(GtkSnapshot *snapshot, float x, float y, float alpha)
{
	if (alpha <= 0.002f)
		return;
	GdkRGBA c = { 0.0f, 0.0f, 6.0f / 255.0f, alpha };
	gtk_snapshot_append_color(snapshot, &c, &GRAPHENE_RECT_INIT(x, y, 1.0f, 1.0f));
}

static void pg_shadow_run(GtkSnapshot *snapshot, int x0, int x1, int y,
			  float rx, float ry, float rw, float rh, gboolean horizontal)
{
	if (horizontal) {
		for (int x = x0; x < x1; x++)
			pg_paint_shadow_pixel(snapshot, (float)x, (float)y,
					      pg_shadow_alpha((float)x + 0.5f, (float)y + 0.5f,
							      rx, ry, rw, rh));
	} else {
		for (int yy = x0; yy < x1; yy++)
			pg_paint_shadow_pixel(snapshot, (float)y, (float)yy,
					      pg_shadow_alpha((float)y + 0.5f, (float)yy + 0.5f,
							      rx, ry, rw, rh));
	}
}

static void pg_shadow_center_run(GtkSnapshot *snapshot, int a0, int a1, int fixed,
				 float rx, float ry, float rw, float rh, gboolean horizontal)
{
	if (a1 <= a0)
		return;
	float px, py;
	if (horizontal) {
		px = (float)((a0 + a1) / 2) + 0.5f;
		py = (float)fixed + 0.5f;
	} else {
		px = (float)fixed + 0.5f;
		py = (float)((a0 + a1) / 2) + 0.5f;
	}
	float a = pg_shadow_alpha(px, py, rx, ry, rw, rh);
	if (a <= 0.002f)
		return;
	GdkRGBA c = { 0.0f, 0.0f, 6.0f / 255.0f, a };
	if (horizontal)
		gtk_snapshot_append_color(snapshot, &c,
					  &GRAPHENE_RECT_INIT((float)a0, (float)fixed,
							      (float)(a1 - a0), 1.0f));
	else
		gtk_snapshot_append_color(snapshot, &c,
					  &GRAPHENE_RECT_INIT((float)fixed, (float)a0,
							      1.0f, (float)(a1 - a0)));
}

static void adw_preferences_group_paint_shadow(GtkWidget *widget, GtkSnapshot *snapshot,
					       GtkWidget *listbox)
{
	if (!listbox || !gtk_widget_should_layout(listbox) ||
	    !gtk_widget_has_css_class(listbox, "boxed-list"))
		return;
	graphene_rect_t r;
	if (!gtk_widget_compute_bounds(listbox, widget, &r))
		return;
	float rx = r.origin.x, ry = r.origin.y, rw = r.size.width, rh = r.size.height;
	if (rw <= 0.0f || rh <= 0.0f)
		return;
	int x0 = (int)floorf(rx - 6.0f), x1 = (int)ceilf(rx + rw + 6.0f);
	int y0 = (int)floorf(ry - 4.0f), y1 = (int)ceilf(ry + rh + 8.0f);
	int c0 = (int)floorf(rx + 12.0f), c1 = (int)ceilf(rx + rw - 12.0f);
	int left_end = (int)floorf(rx), right_start = (int)ceilf(rx + rw);
	/* Top and bottom bands. */
	for (int y = y0; y < left_end + 1000; y++) {
		if (y >= (int)floorf(ry) && y < (int)ceilf(ry + rh))
			break;
		if (y < y0 || y >= y1)
			break;
		if (y < (int)floorf(ry)) {
			pg_shadow_run(snapshot, x0, c0, y, rx, ry, rw, rh, TRUE);
			pg_shadow_center_run(snapshot, c0, c1, y, rx, ry, rw, rh, TRUE);
			pg_shadow_run(snapshot, c1, x1, y, rx, ry, rw, rh, TRUE);
		}
	}
	for (int y = right_start; y < y1; y++) {
		pg_shadow_run(snapshot, x0, c0, y, rx, ry, rw, rh, TRUE);
		pg_shadow_center_run(snapshot, c0, c1, y, rx, ry, rw, rh, TRUE);
		pg_shadow_run(snapshot, c1, x1, y, rx, ry, rw, rh, TRUE);
	}
	/* Left and right side bands beside the card. */
	int sy0 = (int)ceilf(ry), sy1 = (int)floorf(ry + rh);
	int sc0 = (int)floorf(ry + 12.0f), sc1 = (int)ceilf(ry + rh - 12.0f);
	for (int x = x0; x < left_end; x++) {
		pg_shadow_run(snapshot, sy0, sc0, x, rx, ry, rw, rh, FALSE);
		pg_shadow_center_run(snapshot, sc0, sc1, x, rx, ry, rw, rh, FALSE);
		pg_shadow_run(snapshot, sc1, sy1, x, rx, ry, rw, rh, FALSE);
	}
	for (int x = right_start; x < x1; x++) {
		pg_shadow_run(snapshot, sy0, sc0, x, rx, ry, rw, rh, FALSE);
		pg_shadow_center_run(snapshot, sc0, sc1, x, rx, ry, rw, rh, FALSE);
		pg_shadow_run(snapshot, sc1, sy1, x, rx, ry, rw, rh, FALSE);
	}
}

static void adw_preferences_group_snapshot(GtkWidget *widget, GtkSnapshot *snapshot)
{
	AdwPreferencesGroupPrivate *priv = pg_priv(ADW_PREFERENCES_GROUP(widget));
	dtk_widget_paint_background(widget, snapshot, 0.0f);
	adw_preferences_group_paint_shadow(widget, snapshot, priv->listbox);
	dtk_widget_snapshot_children(widget, snapshot);
}

static void adw_preferences_group_class_init(AdwPreferencesGroupClass *klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS(klass);
	GtkWidgetClass *widget_class = GTK_WIDGET_CLASS(klass);
	object_class->get_property = adw_preferences_group_get_property;
	object_class->set_property = adw_preferences_group_set_property;
	object_class->dispose = adw_preferences_group_dispose;
	widget_class->measure = adw_preferences_group_measure;
	widget_class->size_allocate = adw_preferences_group_size_allocate;
	widget_class->snapshot = adw_preferences_group_snapshot;
	gtk_widget_class_set_css_name(widget_class, "preferencesgroup");

	pg_props[PG_PROP_TITLE] = g_param_spec_string(
		"title", "Title", "Group title", "", G_PARAM_READWRITE);
	pg_props[PG_PROP_DESCRIPTION] = g_param_spec_string(
		"description", "Description", "Group description", "",
		G_PARAM_READWRITE);
	pg_props[PG_PROP_HEADER_SUFFIX] = g_param_spec_object(
		"header-suffix", "Header suffix", "Header suffix widget",
		GTK_TYPE_WIDGET, G_PARAM_READWRITE);
	pg_props[PG_PROP_SEPARATE_ROWS] = g_param_spec_boolean(
		"separate-rows", "Separate rows", "Separate rows", FALSE,
		G_PARAM_READWRITE);
	g_object_class_install_properties(object_class, N_PG_PROPS, pg_props);
}

static void adw_preferences_group_init(AdwPreferencesGroup *self)
{
	AdwPreferencesGroupPrivate *priv = pg_priv(self);
	gtk_widget_add_css_class(GTK_WIDGET(self), "preferences-group");
	priv->title = g_strdup("");
	priv->description = g_strdup("");

	priv->root_box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 6);
	gtk_widget_add_css_class(priv->root_box, "preferences-group-content");
	gtk_widget_set_parent(priv->root_box, GTK_WIDGET(self));

	priv->header_box = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
	gtk_widget_add_css_class(priv->header_box, "preferences-group-header");
	gtk_widget_set_valign(priv->header_box, GTK_ALIGN_END);
	gtk_box_append(GTK_BOX(priv->root_box), priv->header_box);

	GtkWidget *text_box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 2);
	gtk_widget_set_hexpand(text_box, TRUE);
	gtk_widget_set_valign(text_box, GTK_ALIGN_CENTER);
	gtk_box_append(GTK_BOX(priv->header_box), text_box);

	priv->title_label = dtk_adw_label_new("", "heading");
	gtk_label_set_xalign(GTK_LABEL(priv->title_label), 0.0f);
	gtk_widget_set_visible(priv->title_label, FALSE);
	gtk_box_append(GTK_BOX(text_box), priv->title_label);

	priv->description_label = dtk_adw_label_new("", "description");
	gtk_widget_add_css_class(priv->description_label, "dim-label");
	gtk_label_set_xalign(GTK_LABEL(priv->description_label), 0.0f);
	gtk_widget_set_visible(priv->description_label, FALSE);
	gtk_box_append(GTK_BOX(text_box), priv->description_label);

	priv->listbox = gtk_list_box_new();
	gtk_widget_add_css_class(priv->listbox, "boxed-list");
	gtk_list_box_set_selection_mode(GTK_LIST_BOX(priv->listbox), GTK_SELECTION_NONE);
	gtk_list_box_set_activate_on_single_click(GTK_LIST_BOX(priv->listbox), TRUE);
	gtk_box_append(GTK_BOX(priv->root_box), priv->listbox);

	pg_update_header(self);
}

GtkWidget *adw_preferences_group_new(void)
{
	return g_object_new(ADW_TYPE_PREFERENCES_GROUP, NULL);
}

void adw_preferences_group_add(AdwPreferencesGroup *self, GtkWidget *child)
{
	g_return_if_fail(ADW_IS_PREFERENCES_GROUP(self));
	g_return_if_fail(GTK_IS_WIDGET(child));
	AdwPreferencesGroupPrivate *priv = pg_priv(self);
	if (gtk_widget_get_parent(child))
		return;
	GtkWidget *row = child;
	if (!GTK_IS_LIST_BOX_ROW(child)) {
		row = gtk_list_box_row_new();
		g_object_set_data(G_OBJECT(row), "dtk-adw-original-child", child);
		g_object_set_data(G_OBJECT(child), "dtk-adw-wrapper-row", row);
		gtk_list_box_row_set_child(GTK_LIST_BOX_ROW(row), child);
	}
	gtk_list_box_append(GTK_LIST_BOX(priv->listbox), row);
	dtk_adw_queue_update(GTK_WIDGET(self));
}

void adw_preferences_group_remove(AdwPreferencesGroup *self, GtkWidget *child)
{
	g_return_if_fail(ADW_IS_PREFERENCES_GROUP(self));
	g_return_if_fail(GTK_IS_WIDGET(child));
	AdwPreferencesGroupPrivate *priv = pg_priv(self);
	GtkWidget *row = g_object_get_data(G_OBJECT(child), "dtk-adw-wrapper-row");
	if (!row)
		row = child;
	if (gtk_widget_get_parent(row) == priv->listbox) {
		gtk_list_box_remove(GTK_LIST_BOX(priv->listbox), row);
		dtk_adw_queue_update(GTK_WIDGET(self));
	}
}

GtkWidget *adw_preferences_group_get_row(AdwPreferencesGroup *self, guint index)
{
	g_return_val_if_fail(ADW_IS_PREFERENCES_GROUP(self), NULL);
	AdwPreferencesGroupPrivate *priv = pg_priv(self);
	GtkListBoxRow *row = gtk_list_box_get_row_at_index(GTK_LIST_BOX(priv->listbox),
							   (int)index);
	if (!row)
		return NULL;
	GtkWidget *orig = g_object_get_data(G_OBJECT(row), "dtk-adw-original-child");
	return orig ? orig : GTK_WIDGET(row);
}

const char *adw_preferences_group_get_title(AdwPreferencesGroup *self)
{
	g_return_val_if_fail(ADW_IS_PREFERENCES_GROUP(self), NULL);
	return pg_priv(self)->title;
}
void adw_preferences_group_set_title(AdwPreferencesGroup *self, const char *title)
{
	g_return_if_fail(ADW_IS_PREFERENCES_GROUP(self));
	AdwPreferencesGroupPrivate *priv = pg_priv(self);
	if (!title)
		title = "";
	if (g_strcmp0(priv->title, title) == 0)
		return;
	g_free(priv->title);
	priv->title = g_strdup(title);
	pg_update_header(self);
	g_object_notify_by_pspec(G_OBJECT(self), pg_props[PG_PROP_TITLE]);
}
const char *adw_preferences_group_get_description(AdwPreferencesGroup *self)
{
	g_return_val_if_fail(ADW_IS_PREFERENCES_GROUP(self), NULL);
	return pg_priv(self)->description;
}
void adw_preferences_group_set_description(AdwPreferencesGroup *self, const char *description)
{
	g_return_if_fail(ADW_IS_PREFERENCES_GROUP(self));
	AdwPreferencesGroupPrivate *priv = pg_priv(self);
	if (!description)
		description = "";
	if (g_strcmp0(priv->description, description) == 0)
		return;
	g_free(priv->description);
	priv->description = g_strdup(description);
	pg_update_header(self);
	g_object_notify_by_pspec(G_OBJECT(self), pg_props[PG_PROP_DESCRIPTION]);
}
GtkWidget *adw_preferences_group_get_header_suffix(AdwPreferencesGroup *self)
{
	g_return_val_if_fail(ADW_IS_PREFERENCES_GROUP(self), NULL);
	return pg_priv(self)->header_suffix;
}
void adw_preferences_group_set_header_suffix(AdwPreferencesGroup *self,
					     GtkWidget *suffix)
{
	g_return_if_fail(ADW_IS_PREFERENCES_GROUP(self));
	g_return_if_fail(!suffix || GTK_IS_WIDGET(suffix));
	AdwPreferencesGroupPrivate *priv = pg_priv(self);
	if (priv->header_suffix == suffix)
		return;
	if (priv->header_suffix) {
		GtkWidget *old = priv->header_suffix;
		priv->header_suffix = NULL;
		g_object_remove_weak_pointer(G_OBJECT(old),
					     (gpointer *)&priv->header_suffix);
		if (gtk_widget_get_parent(old) == priv->header_box)
			gtk_widget_unparent(old);
	}
	if (suffix) {
		if (gtk_widget_get_parent(suffix)) {
			g_warning("adw_preferences_group_set_header_suffix: suffix "
				  "already has a parent");
			return;
		}
		priv->header_suffix = suffix;
		g_object_add_weak_pointer(G_OBJECT(suffix),
					  (gpointer *)&priv->header_suffix);
		gtk_widget_set_valign(suffix, GTK_ALIGN_END);
		gtk_box_append(GTK_BOX(priv->header_box), suffix);
	}
	pg_update_header(self);
	g_object_notify_by_pspec(G_OBJECT(self), pg_props[PG_PROP_HEADER_SUFFIX]);
}
gboolean adw_preferences_group_get_separate_rows(AdwPreferencesGroup *self)
{
	g_return_val_if_fail(ADW_IS_PREFERENCES_GROUP(self), FALSE);
	return pg_priv(self)->separate_rows;
}
void adw_preferences_group_set_separate_rows(AdwPreferencesGroup *self,
					     gboolean separate_rows)
{
	g_return_if_fail(ADW_IS_PREFERENCES_GROUP(self));
	AdwPreferencesGroupPrivate *priv = pg_priv(self);
	separate_rows = separate_rows != FALSE;
	if (priv->separate_rows == separate_rows)
		return;
	priv->separate_rows = separate_rows;
	gtk_list_box_set_show_separators(GTK_LIST_BOX(priv->listbox), separate_rows);
	dtk_adw_set_css_class(priv->listbox, "separate-rows", separate_rows);
	dtk_adw_queue_update(GTK_WIDGET(self));
	g_object_notify_by_pspec(G_OBJECT(self), pg_props[PG_PROP_SEPARATE_ROWS]);
}

static void pg_model_items_changed(GListModel *model, guint position, guint removed,
				   guint added, gpointer data)
{
	(void)position; (void)removed; (void)added;
	AdwPreferencesGroup *self = ADW_PREFERENCES_GROUP(data);
	AdwPreferencesGroupPrivate *priv = pg_priv(self);
	/* Rebuild rows. */
	if (!priv->create_func)
		return;
	gtk_list_box_remove_all(GTK_LIST_BOX(priv->listbox));
	guint n = g_list_model_get_n_items(model);
	for (guint i = 0; i < n; i++) {
		gpointer item = g_list_model_get_item(model, i);
		GtkWidget *row = priv->create_func(item, priv->user_data);
		if (row) {
			if (g_object_is_floating(row))
				g_object_ref_sink(row);
			adw_preferences_group_add(self, row);
			g_object_unref(row);
		}
		if (item)
			g_object_unref(item);
	}
	dtk_adw_queue_update(GTK_WIDGET(self));
}

void adw_preferences_group_bind_model(AdwPreferencesGroup *self, GListModel *model,
				      GtkListBoxCreateWidgetFunc create_row_func,
				      gpointer user_data,
				      GDestroyNotify user_data_free_func)
{
	g_return_if_fail(ADW_IS_PREFERENCES_GROUP(self));
	AdwPreferencesGroupPrivate *priv = pg_priv(self);
	pg_detach_model(self);
	gtk_list_box_remove_all(GTK_LIST_BOX(priv->listbox));
	if (!model || !create_row_func)
		return;
	priv->model = g_object_ref(model);
	priv->create_func = create_row_func;
	priv->user_data = user_data;
	priv->user_data_free_func = user_data_free_func;
	priv->model_handler = g_signal_connect(model, "items-changed",
					       G_CALLBACK(pg_model_items_changed), self);
	pg_model_items_changed(model, 0, 0, g_list_model_get_n_items(model), self);
}

/* ================================================================== */
/* AdwPreferencesPage                                                 */
/* ================================================================== */

typedef struct {
	GtkWidget *scrolled;
	GtkWidget *clamp;
	GtkWidget *content;
	GtkWidget *title_label;
	GtkWidget *description_label;
	GtkWidget *groups_box;
	AdwBanner *banner;
	char *title;
	char *description;
	char *icon_name;
	char *name;
	gboolean use_underline;
	gboolean description_centered;
} AdwPreferencesPagePrivate;

G_DEFINE_TYPE_WITH_PRIVATE(AdwPreferencesPage, adw_preferences_page,
			   GTK_TYPE_WIDGET)

enum {
	PP_PROP_0 = 5600,
	PP_PROP_ICON_NAME,
	PP_PROP_TITLE,
	PP_PROP_DESCRIPTION,
	PP_PROP_NAME,
	PP_PROP_USE_UNDERLINE,
	PP_PROP_DESCRIPTION_CENTERED,
	PP_PROP_BANNER,
	N_PP_PROPS
};
static GParamSpec *pp_props[N_PP_PROPS];

static AdwPreferencesPagePrivate *pp_priv(AdwPreferencesPage *self)
{
	return g_type_instance_get_private((GTypeInstance *)self,
					   ADW_TYPE_PREFERENCES_PAGE);
}

static void pp_update_header(AdwPreferencesPage *self)
{
	AdwPreferencesPagePrivate *priv = pp_priv(self);
	gtk_label_set_text(GTK_LABEL(priv->title_label), priv->title ? priv->title : "");
	gtk_widget_set_visible(priv->title_label, priv->title && *priv->title);
	gtk_label_set_text(GTK_LABEL(priv->description_label),
			   priv->description ? priv->description : "");
	gtk_widget_set_visible(priv->description_label,
			       priv->description && *priv->description);
	gtk_label_set_xalign(GTK_LABEL(priv->description_label),
			     priv->description_centered ? 0.5f : 0.0f);
	dtk_adw_queue_update(GTK_WIDGET(self));
}

static void adw_preferences_page_get_property(GObject *object, guint prop_id,
					      GValue *value, GParamSpec *pspec)
{
	(void)pspec;
	AdwPreferencesPage *self = ADW_PREFERENCES_PAGE(object);
	AdwPreferencesPagePrivate *priv = pp_priv(self);
	switch (prop_id) {
	case PP_PROP_ICON_NAME: g_value_set_string(value, priv->icon_name); break;
	case PP_PROP_TITLE: g_value_set_string(value, priv->title); break;
	case PP_PROP_DESCRIPTION: g_value_set_string(value, priv->description); break;
	case PP_PROP_NAME: g_value_set_string(value, priv->name); break;
	case PP_PROP_USE_UNDERLINE: g_value_set_boolean(value, priv->use_underline); break;
	case PP_PROP_DESCRIPTION_CENTERED:
		g_value_set_boolean(value, priv->description_centered); break;
	case PP_PROP_BANNER: g_value_set_object(value, priv->banner); break;
	default: G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec); break;
	}
}

static void adw_preferences_page_set_property(GObject *object, guint prop_id,
					      const GValue *value, GParamSpec *pspec)
{
	(void)pspec;
	AdwPreferencesPage *self = ADW_PREFERENCES_PAGE(object);
	switch (prop_id) {
	case PP_PROP_ICON_NAME:
		adw_preferences_page_set_icon_name(self, g_value_get_string(value)); break;
	case PP_PROP_TITLE:
		adw_preferences_page_set_title(self, g_value_get_string(value)); break;
	case PP_PROP_DESCRIPTION:
		adw_preferences_page_set_description(self, g_value_get_string(value)); break;
	case PP_PROP_NAME:
		adw_preferences_page_set_name(self, g_value_get_string(value)); break;
	case PP_PROP_USE_UNDERLINE:
		adw_preferences_page_set_use_underline(self,
						       g_value_get_boolean(value)); break;
	case PP_PROP_DESCRIPTION_CENTERED:
		adw_preferences_page_set_description_centered(
			self, g_value_get_boolean(value)); break;
	case PP_PROP_BANNER:
		adw_preferences_page_set_banner(self, g_value_get_object(value)); break;
	default: G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec); break;
	}
}

static void adw_preferences_page_dispose(GObject *object)
{
	AdwPreferencesPage *self = ADW_PREFERENCES_PAGE(object);
	AdwPreferencesPagePrivate *priv = pp_priv(self);
	if (priv->banner) {
		g_object_remove_weak_pointer(G_OBJECT(priv->banner),
					     (gpointer *)&priv->banner);
		priv->banner = NULL;
	}
	g_clear_pointer(&priv->title, g_free);
	g_clear_pointer(&priv->description, g_free);
	g_clear_pointer(&priv->icon_name, g_free);
	g_clear_pointer(&priv->name, g_free);
	priv->scrolled = NULL;
	priv->clamp = NULL;
	priv->content = NULL;
	priv->title_label = NULL;
	priv->description_label = NULL;
	priv->groups_box = NULL;
	G_OBJECT_CLASS(adw_preferences_page_parent_class)->dispose(object);
}

static void adw_preferences_page_measure(GtkWidget *widget, GtkOrientation orientation,
					 int for_size, int *minimum, int *natural,
					 int *minimum_baseline, int *natural_baseline)
{
	AdwPreferencesPagePrivate *priv =
		pp_priv(ADW_PREFERENCES_PAGE(widget));
	int cmin = 0, cnat = 0, cminb = -1, cnatb = -1;
	if (priv->scrolled && gtk_widget_should_layout(priv->scrolled)) {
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
		gtk_widget_measure(priv->scrolled, orientation, child_for, &cmin, &cnat,
				   &cminb, &cnatb);
	}
	const DtkCssStyle *css = dtk_widget_get_css_style(widget);
	int pad = orientation == GTK_ORIENTATION_HORIZONTAL ?
			  css->padding_left + css->padding_right :
			  css->padding_top + css->padding_bottom;
	int floor = orientation == GTK_ORIENTATION_HORIZONTAL ? css->min_width :
								       css->min_height;
	int min = cmin + pad, nat = cnat + pad;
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

static void adw_preferences_page_size_allocate(GtkWidget *widget, int width, int height,
					       int baseline)
{
	AdwPreferencesPagePrivate *priv =
		pp_priv(ADW_PREFERENCES_PAGE(widget));
	if (!priv->scrolled || !gtk_widget_should_layout(priv->scrolled))
		return;
	const DtkCssStyle *css = dtk_widget_get_css_style(widget);
	int cw = width - css->padding_left - css->padding_right;
	int ch = height - css->padding_top - css->padding_bottom;
	if (cw < 0)
		cw = 0;
	if (ch < 0)
		ch = 0;
	dtk_widget_layout_child(widget, priv->scrolled, css->padding_left,
				css->padding_top, cw, ch, baseline);
}

static void adw_preferences_page_snapshot(GtkWidget *widget, GtkSnapshot *snapshot)
{
	dtk_widget_paint_background(widget, snapshot, 0.0f);
	dtk_widget_snapshot_children(widget, snapshot);
}

static void adw_preferences_page_class_init(AdwPreferencesPageClass *klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS(klass);
	GtkWidgetClass *widget_class = GTK_WIDGET_CLASS(klass);
	object_class->get_property = adw_preferences_page_get_property;
	object_class->set_property = adw_preferences_page_set_property;
	object_class->dispose = adw_preferences_page_dispose;
	widget_class->measure = adw_preferences_page_measure;
	widget_class->size_allocate = adw_preferences_page_size_allocate;
	widget_class->snapshot = adw_preferences_page_snapshot;
	gtk_widget_class_set_css_name(widget_class, "preferencespage");

	pp_props[PP_PROP_ICON_NAME] = g_param_spec_string(
		"icon-name", "Icon name", "Icon name", "", G_PARAM_READWRITE);
	pp_props[PP_PROP_TITLE] = g_param_spec_string(
		"title", "Title", "Title", "", G_PARAM_READWRITE);
	pp_props[PP_PROP_DESCRIPTION] = g_param_spec_string(
		"description", "Description", "Description", "", G_PARAM_READWRITE);
	pp_props[PP_PROP_NAME] = g_param_spec_string(
		"name", "Name", "Name", NULL, G_PARAM_READWRITE);
	pp_props[PP_PROP_USE_UNDERLINE] = g_param_spec_boolean(
		"use-underline", "Use underline", "Use underline", FALSE,
		G_PARAM_READWRITE);
	pp_props[PP_PROP_DESCRIPTION_CENTERED] = g_param_spec_boolean(
		"description-centered", "Description centered", "Description centered",
		FALSE, G_PARAM_READWRITE);
	pp_props[PP_PROP_BANNER] = g_param_spec_object(
		"banner", "Banner", "Banner", ADW_TYPE_BANNER, G_PARAM_READWRITE);
	g_object_class_install_properties(object_class, N_PP_PROPS, pp_props);
}

static void adw_preferences_page_init(AdwPreferencesPage *self)
{
	AdwPreferencesPagePrivate *priv = pp_priv(self);
	gtk_widget_add_css_class(GTK_WIDGET(self), "preferences-page");
	priv->title = g_strdup("");
	priv->description = g_strdup("");
	priv->icon_name = g_strdup("");

	priv->scrolled = gtk_scrolled_window_new();
	gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(priv->scrolled),
				       GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
	gtk_widget_set_parent(priv->scrolled, GTK_WIDGET(self));

	priv->content = gtk_box_new(GTK_ORIENTATION_VERTICAL, 24);
	gtk_widget_add_css_class(priv->content, "preferences-page-content");
	gtk_widget_set_halign(priv->content, GTK_ALIGN_FILL);
	gtk_widget_set_valign(priv->content, GTK_ALIGN_START);
	priv->clamp = adw_clamp_new();
	adw_clamp_set_child(ADW_CLAMP(priv->clamp), priv->content);
	gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(priv->scrolled), priv->clamp);

	priv->title_label = dtk_adw_label_new("", "title-1");
	gtk_widget_add_css_class(priv->title_label, "page-title");
	gtk_label_set_xalign(GTK_LABEL(priv->title_label), 0.0f);
	gtk_widget_set_visible(priv->title_label, FALSE);
	gtk_box_append(GTK_BOX(priv->content), priv->title_label);

	priv->description_label = dtk_adw_label_new("", "page-description");
	gtk_widget_add_css_class(priv->description_label, "dim-label");
	gtk_label_set_xalign(GTK_LABEL(priv->description_label), 0.0f);
	gtk_widget_set_visible(priv->description_label, FALSE);
	gtk_box_append(GTK_BOX(priv->content), priv->description_label);

	priv->groups_box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 24);
	gtk_widget_add_css_class(priv->groups_box, "groups");
	gtk_box_append(GTK_BOX(priv->content), priv->groups_box);
	pp_update_header(self);
}

GtkWidget *adw_preferences_page_new(void)
{
	return g_object_new(ADW_TYPE_PREFERENCES_PAGE, NULL);
}

static void pp_add_group_internal(AdwPreferencesPage *self, AdwPreferencesGroup *group,
				  int position)
{
	AdwPreferencesPagePrivate *priv = pp_priv(self);
	if (gtk_widget_get_parent(GTK_WIDGET(group))) {
		if (gtk_widget_get_parent(GTK_WIDGET(group)) != priv->groups_box)
			return;
		/* Reposition existing group. */
		int idx = 0;
		for (GtkWidget *c = gtk_widget_get_first_child(priv->groups_box); c;
		     c = gtk_widget_get_next_sibling(c)) {
			if (c == GTK_WIDGET(group))
				break;
			idx++;
		}
		if (position < 0 || position > idx)
			position = idx;
		if (position == idx)
			return;
		/* Fall back to removing/reinserting when order changes. */
		gtk_box_remove(GTK_BOX(priv->groups_box), GTK_WIDGET(group));
	}
	GtkWidget *before = NULL;
	int idx = 0;
	if (position >= 0) {
		for (GtkWidget *c = gtk_widget_get_first_child(priv->groups_box); c;
		     c = gtk_widget_get_next_sibling(c), idx++) {
			if (idx == position) {
				before = c;
				break;
			}
		}
	}
	if (before)
		gtk_widget_insert_before(GTK_WIDGET(group), priv->groups_box, before);
	else
		gtk_box_append(GTK_BOX(priv->groups_box), GTK_WIDGET(group));
	dtk_adw_queue_update(GTK_WIDGET(self));
}

void adw_preferences_page_add(AdwPreferencesPage *self, AdwPreferencesGroup *group)
{
	g_return_if_fail(ADW_IS_PREFERENCES_PAGE(self));
	g_return_if_fail(ADW_IS_PREFERENCES_GROUP(group));
	pp_add_group_internal(self, group, -1);
}

void adw_preferences_page_insert(AdwPreferencesPage *self, AdwPreferencesGroup *group,
				 int index)
{
	g_return_if_fail(ADW_IS_PREFERENCES_PAGE(self));
	g_return_if_fail(ADW_IS_PREFERENCES_GROUP(group));
	if (index < 0)
		index = 0;
	pp_add_group_internal(self, group, index);
}

void adw_preferences_page_remove(AdwPreferencesPage *self, AdwPreferencesGroup *group)
{
	g_return_if_fail(ADW_IS_PREFERENCES_PAGE(self));
	g_return_if_fail(ADW_IS_PREFERENCES_GROUP(group));
	AdwPreferencesPagePrivate *priv = pp_priv(self);
	if (gtk_widget_get_parent(GTK_WIDGET(group)) == priv->groups_box)
		gtk_box_remove(GTK_BOX(priv->groups_box), GTK_WIDGET(group));
	dtk_adw_queue_update(GTK_WIDGET(self));
}

AdwPreferencesGroup *adw_preferences_page_get_group(AdwPreferencesPage *self, guint index)
{
	g_return_val_if_fail(ADW_IS_PREFERENCES_PAGE(self), NULL);
	AdwPreferencesPagePrivate *priv = pp_priv(self);
	guint i = 0;
	for (GtkWidget *c = gtk_widget_get_first_child(priv->groups_box); c;
	     c = gtk_widget_get_next_sibling(c)) {
		if (!ADW_IS_PREFERENCES_GROUP(c))
			continue;
		if (i == index)
			return ADW_PREFERENCES_GROUP(c);
		i++;
	}
	return NULL;
}

const char *adw_preferences_page_get_icon_name(AdwPreferencesPage *self)
{
	g_return_val_if_fail(ADW_IS_PREFERENCES_PAGE(self), NULL);
	return pp_priv(self)->icon_name;
}
void adw_preferences_page_set_icon_name(AdwPreferencesPage *self, const char *icon_name)
{
	g_return_if_fail(ADW_IS_PREFERENCES_PAGE(self));
	AdwPreferencesPagePrivate *priv = pp_priv(self);
	if (!icon_name)
		icon_name = "";
	if (g_strcmp0(priv->icon_name, icon_name) == 0)
		return;
	g_free(priv->icon_name);
	priv->icon_name = g_strdup(icon_name);
	g_object_notify_by_pspec(G_OBJECT(self), pp_props[PP_PROP_ICON_NAME]);
}
const char *adw_preferences_page_get_title(AdwPreferencesPage *self)
{
	g_return_val_if_fail(ADW_IS_PREFERENCES_PAGE(self), NULL);
	return pp_priv(self)->title;
}
void adw_preferences_page_set_title(AdwPreferencesPage *self, const char *title)
{
	g_return_if_fail(ADW_IS_PREFERENCES_PAGE(self));
	AdwPreferencesPagePrivate *priv = pp_priv(self);
	if (!title)
		title = "";
	if (g_strcmp0(priv->title, title) == 0)
		return;
	g_free(priv->title);
	priv->title = g_strdup(title);
	pp_update_header(self);
	g_object_notify_by_pspec(G_OBJECT(self), pp_props[PP_PROP_TITLE]);
}
const char *adw_preferences_page_get_description(AdwPreferencesPage *self)
{
	g_return_val_if_fail(ADW_IS_PREFERENCES_PAGE(self), NULL);
	return pp_priv(self)->description;
}
void adw_preferences_page_set_description(AdwPreferencesPage *self, const char *description)
{
	g_return_if_fail(ADW_IS_PREFERENCES_PAGE(self));
	AdwPreferencesPagePrivate *priv = pp_priv(self);
	if (!description)
		description = "";
	if (g_strcmp0(priv->description, description) == 0)
		return;
	g_free(priv->description);
	priv->description = g_strdup(description);
	pp_update_header(self);
	g_object_notify_by_pspec(G_OBJECT(self), pp_props[PP_PROP_DESCRIPTION]);
}
const char *adw_preferences_page_get_name(AdwPreferencesPage *self)
{
	g_return_val_if_fail(ADW_IS_PREFERENCES_PAGE(self), NULL);
	return pp_priv(self)->name;
}
void adw_preferences_page_set_name(AdwPreferencesPage *self, const char *name)
{
	g_return_if_fail(ADW_IS_PREFERENCES_PAGE(self));
	AdwPreferencesPagePrivate *priv = pp_priv(self);
	if (g_strcmp0(priv->name, name) == 0)
		return;
	g_free(priv->name);
	priv->name = g_strdup(name);
	g_object_notify_by_pspec(G_OBJECT(self), pp_props[PP_PROP_NAME]);
}
gboolean adw_preferences_page_get_use_underline(AdwPreferencesPage *self)
{
	g_return_val_if_fail(ADW_IS_PREFERENCES_PAGE(self), FALSE);
	return pp_priv(self)->use_underline;
}
void adw_preferences_page_set_use_underline(AdwPreferencesPage *self, gboolean use_underline)
{
	g_return_if_fail(ADW_IS_PREFERENCES_PAGE(self));
	AdwPreferencesPagePrivate *priv = pp_priv(self);
	use_underline = use_underline != FALSE;
	if (priv->use_underline == use_underline)
		return;
	priv->use_underline = use_underline;
	g_object_notify_by_pspec(G_OBJECT(self), pp_props[PP_PROP_USE_UNDERLINE]);
}
gboolean adw_preferences_page_get_description_centered(AdwPreferencesPage *self)
{
	g_return_val_if_fail(ADW_IS_PREFERENCES_PAGE(self), FALSE);
	return pp_priv(self)->description_centered;
}
void adw_preferences_page_set_description_centered(AdwPreferencesPage *self,
						   gboolean centered)
{
	g_return_if_fail(ADW_IS_PREFERENCES_PAGE(self));
	AdwPreferencesPagePrivate *priv = pp_priv(self);
	centered = centered != FALSE;
	if (priv->description_centered == centered)
		return;
	priv->description_centered = centered;
	pp_update_header(self);
	g_object_notify_by_pspec(G_OBJECT(self), pp_props[PP_PROP_DESCRIPTION_CENTERED]);
}
AdwBanner *adw_preferences_page_get_banner(AdwPreferencesPage *self)
{
	g_return_val_if_fail(ADW_IS_PREFERENCES_PAGE(self), NULL);
	return pp_priv(self)->banner;
}
void adw_preferences_page_set_banner(AdwPreferencesPage *self, AdwBanner *banner)
{
	g_return_if_fail(ADW_IS_PREFERENCES_PAGE(self));
	AdwPreferencesPagePrivate *priv = pp_priv(self);
	if (priv->banner == banner)
		return;
	if (priv->banner) {
		AdwBanner *old = priv->banner;
		priv->banner = NULL;
		g_object_remove_weak_pointer(G_OBJECT(old), (gpointer *)&priv->banner);
		if (gtk_widget_get_parent(GTK_WIDGET(old)) == priv->content)
			gtk_widget_unparent(GTK_WIDGET(old));
	}
	if (banner) {
		if (gtk_widget_get_parent(GTK_WIDGET(banner))) {
			g_warning("adw_preferences_page_set_banner: banner already "
				  "has a parent");
			return;
		}
		priv->banner = banner;
		g_object_add_weak_pointer(G_OBJECT(banner),
					  (gpointer *)&priv->banner);
		gtk_widget_insert_before(GTK_WIDGET(banner), priv->content,
					 priv->groups_box);
	}
	dtk_adw_queue_update(GTK_WIDGET(self));
	g_object_notify_by_pspec(G_OBJECT(self), pp_props[PP_PROP_BANNER]);
}
void adw_preferences_page_scroll_to_top(AdwPreferencesPage *self)
{
	g_return_if_fail(ADW_IS_PREFERENCES_PAGE(self));
	AdwPreferencesPagePrivate *priv = pp_priv(self);
	GtkAdjustment *adj = gtk_scrolled_window_get_vadjustment(
		GTK_SCROLLED_WINDOW(priv->scrolled));
	if (adj)
		gtk_adjustment_set_value(adj, gtk_adjustment_get_lower(adj));
}

/* ================================================================== */
/* AdwPreferencesDialog                                               */
/* ================================================================== */

typedef struct {
	AdwPreferencesPage *page;      /* borrowed */
	AdwNavigationPage *nav_page;   /* owned by navigation view */
} PagePair;

typedef struct {
	GtkWidget *root;
	GtkWidget *header;
	GtkWidget *back_button;
	GtkWidget *title_label;
	GtkWidget *close_button;
	GtkWidget *toast_overlay;
	GtkWidget *nav_view;
	GPtrArray *pairs; /* PagePair* */
	gboolean search_enabled;
} AdwPreferencesDialogPrivate;

G_DEFINE_TYPE_WITH_PRIVATE(AdwPreferencesDialog, adw_preferences_dialog,
			   ADW_TYPE_DIALOG)

enum {
	PD_PROP_0 = 5800,
	PD_PROP_VISIBLE_PAGE,
	PD_PROP_VISIBLE_PAGE_NAME,
	PD_PROP_SEARCH_ENABLED,
	N_PD_PROPS
};
static GParamSpec *pd_props[N_PD_PROPS];

static AdwPreferencesDialogPrivate *pd_priv(AdwPreferencesDialog *self)
{
	return g_type_instance_get_private((GTypeInstance *)self,
					   ADW_TYPE_PREFERENCES_DIALOG);
}

static PagePair *pd_find_pair(AdwPreferencesDialog *self, AdwPreferencesPage *page)
{
	AdwPreferencesDialogPrivate *priv = pd_priv(self);
	for (guint i = 0; i < priv->pairs->len; i++) {
		PagePair *pair = g_ptr_array_index(priv->pairs, i);
		if (pair->page == page)
			return pair;
	}
	return NULL;
}

static PagePair *pd_pair_for_nav(AdwPreferencesDialog *self, AdwNavigationPage *np)
{
	AdwPreferencesDialogPrivate *priv = pd_priv(self);
	for (guint i = 0; i < priv->pairs->len; i++) {
		PagePair *pair = g_ptr_array_index(priv->pairs, i);
		if (pair->nav_page == np)
			return pair;
	}
	return NULL;
}

static void pd_update_header(AdwPreferencesDialog *self)
{
	AdwPreferencesDialogPrivate *priv = pd_priv(self);
	GtkWidget *back = priv->back_button;
	AdwNavigationPage *visible = adw_navigation_view_get_visible_page(
		ADW_NAVIGATION_VIEW(priv->nav_view));
	AdwNavigationPage *prev = visible ?
		adw_navigation_view_get_previous_page(
			ADW_NAVIGATION_VIEW(priv->nav_view), visible) : NULL;
	gtk_widget_set_visible(back, prev != NULL);
	if (visible) {
		const char *title = adw_navigation_page_get_title(visible);
		if (!title || !*title) {
			PagePair *pair = pd_pair_for_nav(self, visible);
			if (pair)
				title = adw_preferences_page_get_title(pair->page);
		}
		gtk_label_set_text(GTK_LABEL(priv->title_label), title ? title : "Preferences");
	}
}

static void pd_nav_changed(AdwNavigationView *nav, GParamSpec *pspec, gpointer data)
{
	(void)nav; (void)pspec;
	AdwPreferencesDialog *self = ADW_PREFERENCES_DIALOG(data);
	pd_update_header(self);
	g_object_notify_by_pspec(G_OBJECT(self), pd_props[PD_PROP_VISIBLE_PAGE]);
	g_object_notify_by_pspec(G_OBJECT(self), pd_props[PD_PROP_VISIBLE_PAGE_NAME]);
	dtk_adw_queue_update(GTK_WIDGET(self));
}

static void pd_page_title_changed(GObject *page, GParamSpec *pspec, gpointer data)
{
	(void)pspec;
	AdwPreferencesDialog *self = ADW_PREFERENCES_DIALOG(data);
	PagePair *pair = pd_find_pair(self, ADW_PREFERENCES_PAGE(page));
	if (!pair)
		return;
	adw_navigation_page_set_title(pair->nav_page,
				      adw_preferences_page_get_title(pair->page));
	pd_update_header(self);
}

static void pd_back_clicked(GtkButton *button, gpointer data)
{
	(void)button;
	AdwPreferencesDialog *self = ADW_PREFERENCES_DIALOG(data);
	adw_preferences_dialog_pop_subpage(self);
}

static void pd_close_clicked(GtkButton *button, gpointer data)
{
	(void)button;
	adw_dialog_close(ADW_DIALOG(data));
}

static void adw_preferences_dialog_get_property(GObject *object, guint prop_id,
						GValue *value, GParamSpec *pspec)
{
	(void)pspec;
	AdwPreferencesDialog *self = ADW_PREFERENCES_DIALOG(object);
	AdwPreferencesDialogPrivate *priv = pd_priv(self);
	switch (prop_id) {
	case PD_PROP_VISIBLE_PAGE:
		g_value_set_object(value, adw_preferences_dialog_get_visible_page(self));
		break;
	case PD_PROP_VISIBLE_PAGE_NAME:
		g_value_set_string(value,
				   adw_preferences_dialog_get_visible_page_name(self));
		break;
	case PD_PROP_SEARCH_ENABLED:
		g_value_set_boolean(value, priv->search_enabled);
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
		break;
	}
}

static void adw_preferences_dialog_set_property(GObject *object, guint prop_id,
						const GValue *value, GParamSpec *pspec)
{
	(void)pspec;
	AdwPreferencesDialog *self = ADW_PREFERENCES_DIALOG(object);
	switch (prop_id) {
	case PD_PROP_VISIBLE_PAGE:
		adw_preferences_dialog_set_visible_page(self, g_value_get_object(value));
		break;
	case PD_PROP_VISIBLE_PAGE_NAME:
		adw_preferences_dialog_set_visible_page_name(self,
							     g_value_get_string(value));
		break;
	case PD_PROP_SEARCH_ENABLED:
		adw_preferences_dialog_set_search_enabled(self,
							  g_value_get_boolean(value));
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
		break;
	}
}

static void adw_preferences_dialog_dispose(GObject *object)
{
	AdwPreferencesDialog *self = ADW_PREFERENCES_DIALOG(object);
	AdwPreferencesDialogPrivate *priv = pd_priv(self);
	if (priv->pairs) {
		g_ptr_array_unref(priv->pairs);
		priv->pairs = NULL;
	}
	priv->root = NULL;
	priv->header = NULL;
	priv->back_button = NULL;
	priv->title_label = NULL;
	priv->close_button = NULL;
	priv->toast_overlay = NULL;
	priv->nav_view = NULL;
	G_OBJECT_CLASS(adw_preferences_dialog_parent_class)->dispose(object);
}

static void pd_action_navigation_pop(GtkWidget *widget, const char *action_name,
				     GVariant *params)
{
	(void)action_name;
	(void)params;
	AdwPreferencesDialog *self = ADW_PREFERENCES_DIALOG(widget);
	if (adw_preferences_dialog_pop_subpage(self))
		return;
	GtkWidget *parent = gtk_widget_get_parent(widget);
	if (parent)
		gtk_widget_activate_action(parent, "navigation.pop", NULL);
}

static void adw_preferences_dialog_class_init(AdwPreferencesDialogClass *klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS(klass);
	object_class->get_property = adw_preferences_dialog_get_property;
	object_class->set_property = adw_preferences_dialog_set_property;
	object_class->dispose = adw_preferences_dialog_dispose;

	pd_props[PD_PROP_VISIBLE_PAGE] = g_param_spec_object(
		"visible-page", "Visible page", "Visible page",
		ADW_TYPE_PREFERENCES_PAGE, G_PARAM_READWRITE);
	pd_props[PD_PROP_VISIBLE_PAGE_NAME] = g_param_spec_string(
		"visible-page-name", "Visible page name", "Visible page name", NULL,
		G_PARAM_READWRITE);
	pd_props[PD_PROP_SEARCH_ENABLED] = g_param_spec_boolean(
		"search-enabled", "Search enabled", "Search enabled", FALSE,
		G_PARAM_READWRITE);
	g_object_class_install_properties(object_class, N_PD_PROPS, pd_props);
	GtkWidgetClass *widget_class = GTK_WIDGET_CLASS(klass);
	gtk_widget_class_install_action(widget_class, "navigation.pop", NULL,
					pd_action_navigation_pop);
}

static void adw_preferences_dialog_init(AdwPreferencesDialog *self)
{
	AdwPreferencesDialogPrivate *priv = pd_priv(self);
	priv->pairs = g_ptr_array_new_with_free_func(g_free);
	adw_dialog_set_title(ADW_DIALOG(self), "Preferences");
	adw_dialog_set_content_width(ADW_DIALOG(self), 640);

	priv->root = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
	gtk_widget_add_css_class(priv->root, "preferences-dialog");
	adw_dialog_set_child(ADW_DIALOG(self), priv->root);

	priv->header = gtk_center_box_new();
	gtk_widget_add_css_class(priv->header, "preferences-dialog-header");
	gtk_box_append(GTK_BOX(priv->root), priv->header);

	priv->back_button = gtk_button_new_from_icon_name("go-previous-symbolic");
	gtk_widget_add_css_class(priv->back_button, "flat");
	gtk_widget_add_css_class(priv->back_button, "back");
	gtk_widget_add_css_class(priv->back_button, "back-button");
	gtk_widget_set_valign(priv->back_button, GTK_ALIGN_CENTER);
	gtk_widget_set_tooltip_text(priv->back_button, "Back");
	gtk_widget_set_accessible_role(priv->back_button, GTK_ACCESSIBLE_ROLE_BUTTON);
	gtk_accessible_update_property(GTK_ACCESSIBLE(priv->back_button),
				       GTK_ACCESSIBLE_PROPERTY_LABEL, "Back", -1);
	gtk_widget_set_visible(priv->back_button, FALSE);
	g_signal_connect(priv->back_button, "clicked", G_CALLBACK(pd_back_clicked), self);
	gtk_center_box_set_start_widget(GTK_CENTER_BOX(priv->header), priv->back_button);

	priv->title_label = dtk_adw_label_new("Preferences", "title");
	gtk_widget_add_css_class(priv->title_label, "heading");
	gtk_label_set_xalign(GTK_LABEL(priv->title_label), 0.5f);
	gtk_label_set_justify(GTK_LABEL(priv->title_label), GTK_JUSTIFY_CENTER);
	gtk_label_set_ellipsize(GTK_LABEL(priv->title_label), PANGO_ELLIPSIZE_END);
	gtk_widget_set_halign(priv->title_label, GTK_ALIGN_CENTER);
	gtk_center_box_set_center_widget(GTK_CENTER_BOX(priv->header), priv->title_label);

	priv->close_button = gtk_button_new_from_icon_name("window-close-symbolic");
	gtk_widget_add_css_class(priv->close_button, "flat");
	gtk_widget_add_css_class(priv->close_button, "close-button");
	gtk_widget_add_css_class(priv->close_button, "dialog-close-button");
	gtk_widget_set_valign(priv->close_button, GTK_ALIGN_CENTER);
	gtk_widget_set_tooltip_text(priv->close_button, "Close");
	gtk_widget_set_accessible_role(priv->close_button, GTK_ACCESSIBLE_ROLE_BUTTON);
	gtk_accessible_update_property(GTK_ACCESSIBLE(priv->close_button),
				       GTK_ACCESSIBLE_PROPERTY_LABEL, "Close", -1);
	gtk_center_box_set_end_widget(GTK_CENTER_BOX(priv->header), priv->close_button);
	g_signal_connect(priv->close_button, "clicked", G_CALLBACK(pd_close_clicked),
			 self);

	priv->toast_overlay = adw_toast_overlay_new();
	gtk_widget_set_vexpand(priv->toast_overlay, TRUE);
	gtk_box_append(GTK_BOX(priv->root), priv->toast_overlay);

	priv->nav_view = adw_navigation_view_new();
	adw_toast_overlay_set_child(ADW_TOAST_OVERLAY(priv->toast_overlay),
				    priv->nav_view);
	adw_navigation_view_set_pop_on_escape(ADW_NAVIGATION_VIEW(priv->nav_view),
					      FALSE);
	g_signal_connect(priv->nav_view, "notify::visible-page",
			 G_CALLBACK(pd_nav_changed), self);
}

AdwDialog *adw_preferences_dialog_new(void)
{
	return ADW_DIALOG(g_object_new(ADW_TYPE_PREFERENCES_DIALOG, NULL));
}

void adw_preferences_dialog_add(AdwPreferencesDialog *self, AdwPreferencesPage *page)
{
	g_return_if_fail(ADW_IS_PREFERENCES_DIALOG(self));
	g_return_if_fail(ADW_IS_PREFERENCES_PAGE(page));
	AdwPreferencesDialogPrivate *priv = pd_priv(self);
	if (pd_find_pair(self, page))
		return;
	if (gtk_widget_get_parent(GTK_WIDGET(page))) {
		g_warning("adw_preferences_dialog_add: page already has a parent");
		return;
	}
	PagePair *pair = g_new0(PagePair, 1);
	pair->page = page;
	const char *title = adw_preferences_page_get_title(page);
	const char *name = adw_preferences_page_get_name(page);
	pair->nav_page = ADW_NAVIGATION_PAGE(
		g_object_new(ADW_TYPE_NAVIGATION_PAGE,
			     "child", GTK_WIDGET(page),
			     "title", title ? title : "",
			     "tag", name, NULL));
	g_ptr_array_add(priv->pairs, pair);
	adw_navigation_view_add(ADW_NAVIGATION_VIEW(priv->nav_view), pair->nav_page);
	g_signal_connect_object(page, "notify::title", G_CALLBACK(pd_page_title_changed),
				self, 0);
	pd_update_header(self);
	dtk_adw_queue_update(GTK_WIDGET(self));
}

void adw_preferences_dialog_remove(AdwPreferencesDialog *self, AdwPreferencesPage *page)
{
	g_return_if_fail(ADW_IS_PREFERENCES_DIALOG(self));
	g_return_if_fail(ADW_IS_PREFERENCES_PAGE(page));
	AdwPreferencesDialogPrivate *priv = pd_priv(self);
	for (guint i = 0; i < priv->pairs->len; i++) {
		PagePair *pair = g_ptr_array_index(priv->pairs, i);
		if (pair->page != page)
			continue;
		adw_navigation_view_remove(ADW_NAVIGATION_VIEW(priv->nav_view),
					   pair->nav_page);
		g_signal_handlers_disconnect_by_data(page, self);
		g_ptr_array_remove_index(priv->pairs, i);
		break;
	}
	pd_update_header(self);
	dtk_adw_queue_update(GTK_WIDGET(self));
}

AdwPreferencesPage *adw_preferences_dialog_get_visible_page(AdwPreferencesDialog *self)
{
	g_return_val_if_fail(ADW_IS_PREFERENCES_DIALOG(self), NULL);
	AdwPreferencesDialogPrivate *priv = pd_priv(self);
	AdwNavigationPage *visible = adw_navigation_view_get_visible_page(
		ADW_NAVIGATION_VIEW(priv->nav_view));
	if (!visible)
		return NULL;
	PagePair *pair = pd_pair_for_nav(self, visible);
	return pair ? pair->page : NULL;
}

void adw_preferences_dialog_set_visible_page(AdwPreferencesDialog *self,
					     AdwPreferencesPage *page)
{
	g_return_if_fail(ADW_IS_PREFERENCES_DIALOG(self));
	g_return_if_fail(!page || ADW_IS_PREFERENCES_PAGE(page));
	AdwPreferencesDialogPrivate *priv = pd_priv(self);
	if (!page) {
		return;
	}
	PagePair *pair = pd_find_pair(self, page);
	if (!pair)
		return;
	AdwNavigationPage *pages[1] = { pair->nav_page };
	adw_navigation_view_replace(ADW_NAVIGATION_VIEW(priv->nav_view), pages, 1);
}

const char *adw_preferences_dialog_get_visible_page_name(AdwPreferencesDialog *self)
{
	g_return_val_if_fail(ADW_IS_PREFERENCES_DIALOG(self), NULL);
	AdwPreferencesPage *page = adw_preferences_dialog_get_visible_page(self);
	if (!page)
		return NULL;
	return adw_preferences_page_get_name(page);
}

void adw_preferences_dialog_set_visible_page_name(AdwPreferencesDialog *self,
						  const char *name)
{
	g_return_if_fail(ADW_IS_PREFERENCES_DIALOG(self));
	AdwPreferencesDialogPrivate *priv = pd_priv(self);
	if (!name)
		return;
	for (guint i = 0; i < priv->pairs->len; i++) {
		PagePair *pair = g_ptr_array_index(priv->pairs, i);
		const char *pname = adw_preferences_page_get_name(pair->page);
		if (g_strcmp0(pname, name) == 0) {
			adw_preferences_dialog_set_visible_page(self, pair->page);
			return;
		}
	}
	/* Try matching a pushed subpage tag. */
	AdwNavigationPage *np = adw_navigation_view_find_page(
		ADW_NAVIGATION_VIEW(priv->nav_view), name);
	if (np) {
		if (np == adw_navigation_view_get_visible_page(
				  ADW_NAVIGATION_VIEW(priv->nav_view)))
			return;
		adw_navigation_view_pop_to_page(ADW_NAVIGATION_VIEW(priv->nav_view), np);
		if (adw_navigation_view_get_visible_page(
			    ADW_NAVIGATION_VIEW(priv->nav_view)) != np)
			adw_navigation_view_push(ADW_NAVIGATION_VIEW(priv->nav_view), np);
	}
}

gboolean adw_preferences_dialog_get_search_enabled(AdwPreferencesDialog *self)
{
	g_return_val_if_fail(ADW_IS_PREFERENCES_DIALOG(self), FALSE);
	return pd_priv(self)->search_enabled;
}
void adw_preferences_dialog_set_search_enabled(AdwPreferencesDialog *self,
					       gboolean search_enabled)
{
	g_return_if_fail(ADW_IS_PREFERENCES_DIALOG(self));
	AdwPreferencesDialogPrivate *priv = pd_priv(self);
	search_enabled = search_enabled != FALSE;
	if (priv->search_enabled == search_enabled)
		return;
	priv->search_enabled = search_enabled;
	g_object_notify_by_pspec(G_OBJECT(self), pd_props[PD_PROP_SEARCH_ENABLED]);
}

void adw_preferences_dialog_push_subpage(AdwPreferencesDialog *self,
					 AdwNavigationPage *page)
{
	g_return_if_fail(ADW_IS_PREFERENCES_DIALOG(self));
	g_return_if_fail(ADW_IS_NAVIGATION_PAGE(page));
	adw_navigation_view_push(ADW_NAVIGATION_VIEW(pd_priv(self)->nav_view), page);
	pd_update_header(self);
}

gboolean adw_preferences_dialog_pop_subpage(AdwPreferencesDialog *self)
{
	g_return_val_if_fail(ADW_IS_PREFERENCES_DIALOG(self), FALSE);
	gboolean res = adw_navigation_view_pop(ADW_NAVIGATION_VIEW(pd_priv(self)->nav_view));
	pd_update_header(self);
	return res;
}

void adw_preferences_dialog_add_toast(AdwPreferencesDialog *self, AdwToast *toast)
{
	g_return_if_fail(ADW_IS_PREFERENCES_DIALOG(self));
	g_return_if_fail(ADW_IS_TOAST(toast));
	adw_toast_overlay_add_toast(
		ADW_TOAST_OVERLAY(pd_priv(self)->toast_overlay), toast);
}
