/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DtkShell: ordered layer/window/background host widget.
 *
 * Layers are real container widgets parented to the shell and kept sorted by
 * (z_order, creation_order) so paint and pick order match. Shell windows are
 * parented to the built-in "windows" layer; that layer's free layout uses
 * each window's geometry and keeps modal windows above non-modal ones.
 * Wallpaper rendering supports solid colors, GdkTexture (PNG) and GtkSvg with
 * cover/contain/stretch/tile/center placement and a per-size texture cache.
 */
#include "dtk-shell-private.h"
#include "gdk-private.h"
#include "gtk-widgets-private.h"

#include <ctype.h>
#include <math.h>
#include <string.h>

/* ------------------------------------------------------------------ */
/* Internal layer container widget                                     */
/* ------------------------------------------------------------------ */

typedef struct {
	gboolean input_transparent;
	gboolean clip;
	gboolean free_layout;
	gboolean modal;
} DtkShellLayerPrivate;

typedef struct _DtkShellLayer DtkShellLayer;
typedef struct _DtkShellLayerClass DtkShellLayerClass;

struct _DtkShellLayer {
	GtkWidget parent_instance;
};

struct _DtkShellLayerClass {
	GtkWidgetClass parent_class;
};

GType dtk_shell_layer_get_type(void);

G_DEFINE_TYPE_WITH_PRIVATE(DtkShellLayer, dtk_shell_layer, GTK_TYPE_WIDGET)

static DtkShellLayerPrivate *layer_priv(GtkWidget *widget)
{
	return g_type_instance_get_private((GTypeInstance *)widget, dtk_shell_layer_get_type());
}

static gboolean layer_contains(GtkWidget *widget, double x, double y)
{
	(void)x;
	(void)y;
	DtkShellLayerPrivate *lp = layer_priv(widget);
	return !lp->input_transparent;
}

static gboolean layer_pointer_press(GtkWidget *widget, double x, double y)
{
	(void)x;
	(void)y;
	DtkShellLayerPrivate *lp = layer_priv(widget);
	return lp->modal && !lp->input_transparent;
}

static void layer_measure(GtkWidget *widget, GtkOrientation orientation, int for_size,
			  int *minimum, int *natural, int *min_baseline, int *nat_baseline)
{
	DtkShellLayerPrivate *lp = layer_priv(widget);
	GtkWidgetPrivate *priv = dtk_widget_get_priv(widget);
	int min = 0, nat = 0;
	if (lp->free_layout) {
		for (GList *l = priv->children; l; l = l->next) {
			GtkWidget *child = l->data;
			if (!DTK_IS_SHELL_WINDOW(child) || !gtk_widget_get_visible(child))
				continue;
			int x = 0, y = 0, w = 0, h = 0;
			dtk_shell_window_internal_get_geometry(DTK_SHELL_WINDOW(child), &x, &y,
							       &w, &h);
			if (gtk_widget_get_visible(child)) {
				if (orientation == GTK_ORIENTATION_HORIZONTAL &&
				    x + w > nat)
					nat = x + w;
				if (orientation == GTK_ORIENTATION_VERTICAL && y + h > nat)
					nat = y + h;
			}
		}
	} else {
		for (GList *l = priv->children; l; l = l->next) {
			GtkWidget *child = l->data;
			if (!gtk_widget_should_layout(child))
				continue;
			int cmin = 0, cnat = 0;
			gtk_widget_measure(child, orientation, for_size, &cmin, &cnat, NULL,
					   NULL);
			if (cmin > min)
				min = cmin;
			if (cnat > nat)
				nat = cnat;
		}
	}
	if (nat < min)
		nat = min;
	*minimum = min;
	*natural = nat;
	if (min_baseline)
		*min_baseline = -1;
	if (nat_baseline)
		*nat_baseline = -1;
}

static GtkAlign layer_effective_align(GtkAlign align)
{
	switch (align) {
	case GTK_ALIGN_CENTER:
	case GTK_ALIGN_BASELINE_CENTER:
		return GTK_ALIGN_CENTER;
	case GTK_ALIGN_END:
	case GTK_ALIGN_BASELINE_END:
		return GTK_ALIGN_END;
	case GTK_ALIGN_FILL:
	case GTK_ALIGN_BASELINE_FILL:
		return GTK_ALIGN_FILL;
	default:
		return GTK_ALIGN_START;
	}
}

static void layer_allocate_aligned(GtkWidget *widget, GtkWidget *child, int width, int height,
				   int baseline)
{
	int cmin_w = 0, cnat_w = 0, cmin_h = 0, cnat_h = 0;
	gtk_widget_measure(child, GTK_ORIENTATION_HORIZONTAL, -1, &cmin_w, &cnat_w, NULL, NULL);
	gtk_widget_measure(child, GTK_ORIENTATION_VERTICAL, -1, &cmin_h, &cnat_h, NULL, NULL);
	GtkAlign ha = layer_effective_align(gtk_widget_get_halign(child));
	GtkAlign va = layer_effective_align(gtk_widget_get_valign(child));
	int w = cnat_w, h = cnat_h;
	if (ha == GTK_ALIGN_FILL)
		w = width;
	else if (w > width)
		w = width;
	if (va == GTK_ALIGN_FILL)
		h = height;
	else if (h > height)
		h = height;
	if (w < 0)
		w = 0;
	if (h < 0)
		h = 0;
	int x = 0, y = 0;
	if (ha == GTK_ALIGN_CENTER)
		x = (width - w) / 2;
	else if (ha == GTK_ALIGN_END)
		x = width - w;
	if (va == GTK_ALIGN_CENTER)
		y = (height - h) / 2;
	else if (va == GTK_ALIGN_END)
		y = height - h;
	dtk_widget_layout_child(widget, child, x, y, w, h, baseline);
}

static void layer_allocate(GtkWidget *widget, int width, int height, int baseline)
{
	DtkShellLayerPrivate *lp = layer_priv(widget);
	GtkWidgetPrivate *priv = dtk_widget_get_priv(widget);
	for (GList *l = priv->children; l; l = l->next) {
		GtkWidget *child = l->data;
		if (lp->free_layout && DTK_IS_SHELL_WINDOW(child)) {
			int x = 0, y = 0, w = 0, h = 0;
			if (dtk_shell_window_internal_is_fullscreen(DTK_SHELL_WINDOW(child))) {
				x = 0;
				y = 0;
				w = width;
				h = height;
			} else {
				dtk_shell_window_internal_get_geometry(DTK_SHELL_WINDOW(child),
								       &x, &y, &w, &h);
			}
			GtkAllocation rect = GDK_RECTANGLE_INIT(x, y, w, h);
			gtk_widget_size_allocate(child, &rect, -1);
		} else {
			layer_allocate_aligned(widget, child, width, height, baseline);
		}
	}
}

static void layer_snapshot_children(GtkWidget *widget, GtkSnapshot *snapshot)
{
	DtkShellLayerPrivate *lp = layer_priv(widget);
	if (lp->clip) {
		dtk_widget_snapshot_children(widget, snapshot);
		return;
	}
	GtkWidgetPrivate *priv = dtk_widget_get_priv(widget);
	for (GList *l = priv->children; l; l = l->next) {
		GtkWidget *child = l->data;
		GtkWidgetPrivate *cp = dtk_widget_get_priv(child);
		if (!(cp->flags & DTK_WIDGET_FLAG_VISIBLE) ||
		    !(cp->flags & DTK_WIDGET_FLAG_CHILD_VISIBLE))
			continue;
		int w = cp->allocation.width, h = cp->allocation.height;
		if (w <= 0 || h <= 0)
			continue;
		const DtkCssStyle *css = dtk_widget_get_css_style(child);
		float opacity = cp->opacity * css->opacity;
		if (opacity <= 0.0f)
			continue;
		gtk_snapshot_save(snapshot);
		if (opacity < 1.0f)
			gtk_snapshot_push_opacity(snapshot, opacity);
		gtk_snapshot_translate(snapshot,
				       &GRAPHENE_POINT_INIT((float)cp->allocation.x,
							    (float)cp->allocation.y));
		dtk_widget_snapshot(child, snapshot);
		if (opacity < 1.0f)
			gtk_snapshot_pop(snapshot);
		gtk_snapshot_restore(snapshot);
	}
}

static void layer_snapshot(GtkWidget *widget, GtkSnapshot *snapshot)
{
	DtkShellLayerPrivate *lp = layer_priv(widget);
	float w = (float)gtk_widget_get_width(widget);
	float h = (float)gtk_widget_get_height(widget);
	if (lp->modal && w > 0.0f && h > 0.0f) {
		GdkRGBA scrim = { 0.0f, 0.0f, 0.0f, 0.5f };
		gtk_snapshot_append_color(snapshot, &scrim, &GRAPHENE_RECT_INIT(0.0f, 0.0f, w, h));
	}
	layer_snapshot_children(widget, snapshot);
}

static void dtk_shell_layer_class_init(DtkShellLayerClass *klass)
{
	GtkWidgetClass *widget_class = GTK_WIDGET_CLASS(klass);
	widget_class->contains = layer_contains;
	widget_class->pointer_press = layer_pointer_press;
	widget_class->measure = layer_measure;
	widget_class->size_allocate = layer_allocate;
	widget_class->snapshot = layer_snapshot;
	gtk_widget_class_set_css_name(widget_class, "shell-layer");
}

static void dtk_shell_layer_init(DtkShellLayer *self)
{
	(void)self;
}

/* ------------------------------------------------------------------ */
/* Shell state                                                         */
/* ------------------------------------------------------------------ */

typedef struct {
	char *name;
	GtkWidget *layer; /* weak pointer */
	int z;
	guint order;
	DtkShellLayerFlags flags;
} DtkShellLayerRecord;

typedef struct {
	GPtrArray *layers; /* DtkShellLayerRecord*, owned */
	guint next_layer_order;
	DtkShellBackgroundFit fit;
	GdkRGBA background_color;
	gboolean has_background_color;
	GdkTexture *background_texture; /* owned */
	GtkSvg *background_svg;         /* owned */
	GdkTexture *cache_texture;      /* owned cached scaled/tiled image */
	int cache_width;
	int cache_height;
	DtkShellBackgroundFit cache_fit;
	GObject *cache_source; /* borrowed identity of source */
	int cache_dx;
	int cache_dy;
	int cache_dw;
	int cache_dh;
	gboolean cache_valid;
	DtkShellWindow *fullscreen_window; /* weak pointer */
	DtkShellWindow *active_window;     /* weak pointer */
	gboolean disposing;
} DtkShellPrivate;

static void dtk_shell_set_property(GObject *object, guint prop_id, const GValue *value,
				   GParamSpec *pspec);
static void dtk_shell_get_property(GObject *object, guint prop_id, GValue *value,
				   GParamSpec *pspec);

G_DEFINE_TYPE_WITH_PRIVATE(DtkShell, dtk_shell, GTK_TYPE_WIDGET)

static DtkShellPrivate *shell_priv(DtkShell *self)
{
	return g_type_instance_get_private((GTypeInstance *)self, DTK_TYPE_SHELL);
}

static gboolean name_ends_with(const char *name, const char *suffix)
{
	if (!name || !suffix)
		return FALSE;
	gsize nl = strlen(name), sl = strlen(suffix);
	if (sl > nl)
		return FALSE;
	for (gsize i = 0; i < sl; i++) {
		if (g_ascii_tolower(name[nl - sl + i]) != g_ascii_tolower(suffix[i]))
			return FALSE;
	}
	return TRUE;
}

static gboolean builtin_layer_name(const char *name)
{
	static const char *const names[] = { "background", "below", "windows", "panels",
					     "overlays", "osk", "modal", "system",
					     "top", NULL };
	for (guint i = 0; names[i]; i++)
		if (g_strcmp0(names[i], name) == 0)
			return TRUE;
	return FALSE;
}

static DtkShellLayerRecord *shell_find_record(DtkShellPrivate *priv, const char *name)
{
	if (!priv || !name)
		return NULL;
	for (guint i = 0; i < priv->layers->len; i++) {
		DtkShellLayerRecord *rec = g_ptr_array_index(priv->layers, i);
		if (g_strcmp0(rec->name, name) == 0)
			return rec;
	}
	return NULL;
}

static GtkWidget *shell_find_layer(DtkShellPrivate *priv, const char *name)
{
	DtkShellLayerRecord *rec = shell_find_record(priv, name);
	return rec ? rec->layer : NULL;
}

static GtkWidget *shell_windows_layer(DtkShell *self)
{
	return shell_find_layer(shell_priv(self), "windows");
}

static void shell_invalidate_bg_cache(DtkShell *self)
{
	DtkShellPrivate *priv = shell_priv(self);
	priv->cache_valid = FALSE;
	g_clear_object(&priv->cache_texture);
	priv->cache_source = NULL;
	priv->cache_dx = priv->cache_dy = priv->cache_dw = priv->cache_dh = 0;
}

static void shell_layer_record_free(gpointer data)
{
	DtkShellLayerRecord *rec = data;
	if (!rec)
		return;
	if (rec->layer)
		g_object_remove_weak_pointer(G_OBJECT(rec->layer), (gpointer *)&rec->layer);
	g_free(rec->name);
	g_free(rec);
}

static int layer_record_compare(gconstpointer a, gconstpointer b)
{
	const DtkShellLayerRecord *ra = *(DtkShellLayerRecord *const *)a;
	const DtkShellLayerRecord *rb = *(DtkShellLayerRecord *const *)b;
	if (ra->z != rb->z)
		return ra->z < rb->z ? -1 : 1;
	if (ra->order != rb->order)
		return ra->order < rb->order ? -1 : 1;
	return 0;
}

static gboolean widget_is_shell_layer(GtkWidget *widget)
{
	return widget && G_TYPE_CHECK_INSTANCE_TYPE(widget, dtk_shell_layer_get_type());
}

static void shell_reorder_layers(DtkShell *self)
{
	DtkShellPrivate *priv = shell_priv(self);
	GtkWidgetPrivate *sp = dtk_widget_get_priv(GTK_WIDGET(self));
	/* Keep any non-layer children (unusual) at the end. */
	GList *extras = NULL;
	for (GList *l = sp->children; l; l = l->next) {
		if (!widget_is_shell_layer(l->data))
			extras = g_list_append(extras, l->data);
	}
	GPtrArray *sorted = g_ptr_array_new();
	for (guint i = 0; i < priv->layers->len; i++) {
		DtkShellLayerRecord *rec = g_ptr_array_index(priv->layers, i);
		if (rec->layer)
			g_ptr_array_add(sorted, rec);
	}
	g_ptr_array_sort(sorted, layer_record_compare);
	g_list_free(sp->children);
	sp->children = NULL;
	for (guint i = 0; i < sorted->len; i++) {
		DtkShellLayerRecord *rec = g_ptr_array_index(sorted, i);
		sp->children = g_list_append(sp->children, rec->layer);
	}
	for (GList *l = extras; l; l = l->next)
		sp->children = g_list_append(sp->children, l->data);
	g_list_free(extras);
	g_ptr_array_free(sorted, TRUE);
}

static void shell_reorder_windows(DtkShell *self)
{
	GtkWidget *layer = shell_windows_layer(self);
	if (!layer)
		return;
	GtkWidgetPrivate *lp = dtk_widget_get_priv(layer);
	GList *normal = NULL, *modal = NULL, *extras = NULL;
	for (GList *l = lp->children; l; l = l->next) {
		GtkWidget *child = l->data;
		if (!DTK_IS_SHELL_WINDOW(child))
			extras = g_list_append(extras, child);
		else if (dtk_shell_window_internal_is_modal(DTK_SHELL_WINDOW(child)))
			modal = g_list_append(modal, child);
		else
			normal = g_list_append(normal, child);
	}
	GList *merged = NULL;
	for (GList *l = normal; l; l = l->next)
		merged = g_list_append(merged, l->data);
	for (GList *l = modal; l; l = l->next)
		merged = g_list_append(merged, l->data);
	for (GList *l = extras; l; l = l->next)
		merged = g_list_append(merged, l->data);
	g_list_free(normal);
	g_list_free(modal);
	g_list_free(extras);
	g_list_free(lp->children);
	lp->children = merged;
}

static void shell_queue_layout_draw(DtkShell *self)
{
	if (!self)
		return;
	gtk_widget_queue_resize(GTK_WIDGET(self));
	gtk_widget_queue_draw(GTK_WIDGET(self));
}

static void shell_apply_layer_flags(GtkWidget *layer, DtkShellLayerFlags flags)
{
	DtkShellLayerPrivate *lp = layer_priv(layer);
	lp->input_transparent = (flags & DTK_SHELL_LAYER_INPUT_TRANSPARENT) != 0;
	lp->clip = (flags & DTK_SHELL_LAYER_NO_CLIP) == 0;
	lp->modal = (flags & DTK_SHELL_LAYER_MODAL) != 0;
	gtk_widget_set_can_target(layer, lp->modal && !lp->input_transparent);
	gtk_widget_queue_draw(layer);
}

static GtkWidget *shell_create_layer(DtkShell *self, const char *name, int z,
				     DtkShellLayerFlags flags)
{
	(void)z;
	GtkWidget *layer = g_object_new(dtk_shell_layer_get_type(), NULL);
	DtkShellLayerPrivate *lp = layer_priv(layer);
	lp->free_layout = g_strcmp0(name, "windows") == 0;
	shell_apply_layer_flags(layer, flags);
	gboolean builtin = builtin_layer_name(name);
	char *css_name = builtin ? g_strdup_printf("shell-%s", name) : g_strdup("shell-layer");
	gtk_widget_set_css_name(layer, css_name);
	g_free(css_name);
	gtk_widget_add_css_class(layer, "shell-layer");
	if (builtin) {
		char *cls = g_strdup_printf("shell-%s", name);
		gtk_widget_add_css_class(layer, cls);
		g_free(cls);
	} else {
		GString *cls = g_string_new("shell-layer-");
		for (const char *p = name; *p; p++) {
			unsigned char c = (unsigned char)*p;
			if (g_ascii_isalnum(c) || c == '-' || c == '_')
				g_string_append_c(cls, (char)g_ascii_tolower(c));
			else
				g_string_append_c(cls, '-');
		}
		gtk_widget_add_css_class(layer, cls->str);
		g_string_free(cls, TRUE);
	}
	gtk_widget_set_parent(layer, GTK_WIDGET(self));
	return layer;
}

static GtkWidget *shell_add_layer_internal(DtkShell *self, const char *name, int z_order,
					   DtkShellLayerFlags flags, gboolean hidden)
{
	g_return_val_if_fail(DTK_IS_SHELL(self), NULL);
	g_return_val_if_fail(name != NULL && *name != '\0', NULL);
	DtkShellPrivate *priv = shell_priv(self);
	DtkShellLayerRecord *rec = shell_find_record(priv, name);
	if (rec) {
		if (!rec->layer) {
			GtkWidget *layer = shell_create_layer(self, name, z_order, flags);
			rec->layer = layer;
			g_object_add_weak_pointer(G_OBJECT(layer), (gpointer *)&rec->layer);
			if (hidden)
				gtk_widget_set_visible(layer, FALSE);
		} else {
			shell_apply_layer_flags(rec->layer, flags);
			DtkShellLayerPrivate *lp = layer_priv(rec->layer);
			lp->free_layout = g_strcmp0(name, "windows") == 0;
		}
		rec->z = z_order;
		rec->flags = flags;
		shell_reorder_layers(self);
		if (g_strcmp0(name, "windows") == 0)
			shell_reorder_windows(self);
		shell_queue_layout_draw(self);
		return rec->layer;
	}
	DtkShellLayerRecord *new_rec = g_new0(DtkShellLayerRecord, 1);
	new_rec->name = g_strdup(name);
	new_rec->z = z_order;
	new_rec->order = priv->next_layer_order++;
	new_rec->flags = flags;
	GtkWidget *layer = shell_create_layer(self, name, z_order, flags);
	new_rec->layer = layer;
	g_object_add_weak_pointer(G_OBJECT(layer), (gpointer *)&new_rec->layer);
	if (hidden)
		gtk_widget_set_visible(layer, FALSE);
	g_ptr_array_add(priv->layers, new_rec);
	shell_reorder_layers(self);
	if (g_strcmp0(name, "windows") == 0)
		shell_reorder_windows(self);
	shell_queue_layout_draw(self);
	return layer;
}

GtkWidget *dtk_shell_add_layer(DtkShell *self, const char *name, int z_order,
			       DtkShellLayerFlags flags)
{
	return shell_add_layer_internal(self, name, z_order, flags, FALSE);
}

GtkWidget *dtk_shell_new(void)
{
	return g_object_new(DTK_TYPE_SHELL, NULL);
}

/* ------------------------------------------------------------------ */
/* Window host management                                              */
/* ------------------------------------------------------------------ */

static void shell_clear_active_weak(DtkShell *self)
{
	DtkShellPrivate *priv = shell_priv(self);
	if (priv->active_window) {
		g_object_remove_weak_pointer(G_OBJECT(priv->active_window),
					     (gpointer *)&priv->active_window);
		priv->active_window = NULL;
	}
}

static void shell_set_active_weak(DtkShell *self, DtkShellWindow *window)
{
	DtkShellPrivate *priv = shell_priv(self);
	if (priv->active_window == window)
		return;
	shell_clear_active_weak(self);
	if (window) {
		priv->active_window = window;
		g_object_add_weak_pointer(G_OBJECT(window), (gpointer *)&priv->active_window);
	}
}

static void shell_clear_fullscreen_weak(DtkShell *self)
{
	DtkShellPrivate *priv = shell_priv(self);
	if (priv->fullscreen_window) {
		g_object_remove_weak_pointer(G_OBJECT(priv->fullscreen_window),
					     (gpointer *)&priv->fullscreen_window);
		priv->fullscreen_window = NULL;
	}
}

static void shell_set_fullscreen_weak(DtkShell *self, DtkShellWindow *window)
{
	DtkShellPrivate *priv = shell_priv(self);
	shell_clear_fullscreen_weak(self);
	if (window) {
		priv->fullscreen_window = window;
		g_object_add_weak_pointer(G_OBJECT(window), (gpointer *)&priv->fullscreen_window);
	}
}

static gboolean shell_contains_window(DtkShell *self, DtkShellWindow *window)
{
	if (!self || !window || !DTK_IS_SHELL_WINDOW(window))
		return FALSE;
	GtkWidget *layer = shell_windows_layer(self);
	if (!layer)
		return FALSE;
	return gtk_widget_get_parent(GTK_WIDGET(window)) == layer;
}

static DtkShellWindow *shell_topmost_visible_window(DtkShell *self)
{
	GtkWidget *layer = shell_windows_layer(self);
	if (!layer)
		return NULL;
	GtkWidgetPrivate *lp = dtk_widget_get_priv(layer);
	for (GList *l = g_list_last(lp->children); l; l = l->prev) {
		GtkWidget *child = l->data;
		if (DTK_IS_SHELL_WINDOW(child) && gtk_widget_get_visible(child))
			return DTK_SHELL_WINDOW(child);
	}
	return NULL;
}

static void shell_activate_internal(DtkShell *self, DtkShellWindow *window, gboolean raise)
{
	DtkShellPrivate *priv = shell_priv(self);
	if (priv->disposing)
		return;
	if (!window)
		return;
	if (!shell_contains_window(self, window))
		return;
	if (raise)
		dtk_shell_raise_window(self, window);
	DtkShellWindow *old = priv->active_window;
	if (old == window) {
		dtk_shell_window_internal_set_active_flag(window, TRUE);
		dtk_shell_window_internal_restore_focus(window);
		return;
	}
	if (old) {
		dtk_shell_window_internal_save_focus(old);
		shell_set_active_weak(self, NULL);
		dtk_shell_window_internal_set_active_flag(old, FALSE);
	}
	shell_set_active_weak(self, window);
	dtk_shell_window_internal_set_active_flag(window, TRUE);
	dtk_shell_window_internal_restore_focus(window);
}

void dtk_shell_add_window(DtkShell *self, DtkShellWindow *window)
{
	g_return_if_fail(DTK_IS_SHELL(self));
	g_return_if_fail(DTK_IS_SHELL_WINDOW(window));
	DtkShellPrivate *priv = shell_priv(self);
	if (priv->disposing)
		return;
	if (gtk_widget_get_parent(GTK_WIDGET(window)) != NULL) {
		g_warning("dtk_shell_add_window: window already has a parent");
		return;
	}
	DtkShell *existing = dtk_shell_window_internal_get_shell(window);
	if (existing && existing != self) {
		g_warning("dtk_shell_add_window: window belongs to another shell");
		return;
	}
	GtkWidget *layer = shell_windows_layer(self);
	if (!layer) {
		layer = shell_add_layer_internal(self, "windows", 100, DTK_SHELL_LAYER_NONE, FALSE);
	}
	gtk_widget_set_parent(GTK_WIDGET(window), layer);
	dtk_shell_window_internal_set_shell(window, self);
	gtk_widget_set_visible(GTK_WIDGET(window), TRUE);
	shell_reorder_windows(self);
	dtk_shell_internal_activate_window(self, window, TRUE);
	shell_queue_layout_draw(self);
}

gboolean dtk_shell_remove_window(DtkShell *self, DtkShellWindow *window)
{
	g_return_val_if_fail(DTK_IS_SHELL(self), FALSE);
	if (!window || !DTK_IS_SHELL_WINDOW(window))
		return FALSE;
	if (!shell_contains_window(self, window))
		return FALSE;
	gtk_widget_unparent(GTK_WIDGET(window));
	return TRUE;
}

void dtk_shell_internal_window_unparented(DtkShell *self, DtkShellWindow *window)
{
	DtkShellPrivate *priv = shell_priv(self);
	if (priv->disposing) {
		if (priv->active_window == window)
			shell_clear_active_weak(self);
		if (priv->fullscreen_window == window)
			shell_clear_fullscreen_weak(self);
		return;
	}
	gboolean was_active = priv->active_window == window;
	if (priv->fullscreen_window == window)
		shell_clear_fullscreen_weak(self);
	if (was_active) {
		shell_clear_active_weak(self);
		dtk_shell_window_internal_set_active_flag(window, FALSE);
	}
	shell_queue_layout_draw(self);
	if (was_active) {
		DtkShellWindow *next = shell_topmost_visible_window(self);
		if (next) {
			shell_activate_internal(self, next, FALSE);
		} else {
			GtkRoot *root = dtk_shell_internal_get_root(self);
			if (root)
				gtk_root_set_focus(root, NULL);
		}
	}
}

void dtk_shell_internal_window_disposing(DtkShell *self, DtkShellWindow *window)
{
	DtkShellPrivate *priv = shell_priv(self);
	if (priv->active_window == window)
		shell_clear_active_weak(self);
	if (priv->fullscreen_window == window)
		shell_clear_fullscreen_weak(self);
}

void dtk_shell_internal_window_geometry_changed(DtkShell *self, DtkShellWindow *window)
{
	(void)window;
	if (!self || shell_priv(self)->disposing)
		return;
	shell_queue_layout_draw(self);
}

void dtk_shell_internal_window_modal_changed(DtkShell *self, DtkShellWindow *window)
{
	(void)window;
	if (!self || shell_priv(self)->disposing)
		return;
	shell_reorder_windows(self);
	shell_queue_layout_draw(self);
}

void dtk_shell_internal_window_visibility_changed(DtkShell *self, DtkShellWindow *window)
{
	(void)window;
	if (!self || shell_priv(self)->disposing)
		return;
	shell_queue_layout_draw(self);
}

void dtk_shell_internal_window_close_requested(DtkShell *self, DtkShellWindow *window)
{
	if (!self || !window || !DTK_IS_SHELL_WINDOW(window))
		return;
	g_object_ref(window);
	if (!dtk_shell_window_internal_emit_close_request(window)) {
		if (shell_contains_window(self, window))
			dtk_shell_remove_window(self, window);
		dtk_shell_window_internal_emit_closed(window);
	}
	g_object_unref(window);
}

void dtk_shell_internal_activate_window(DtkShell *self, DtkShellWindow *window, gboolean raise)
{
	if (!self || !window)
		return;
	shell_activate_internal(self, window, raise);
}

gboolean dtk_shell_internal_is_active_window(DtkShell *self, DtkShellWindow *window)
{
	return self && window && shell_priv(self)->active_window == window;
}

GtkRoot *dtk_shell_internal_get_root(DtkShell *self)
{
	if (!self || !DTK_IS_SHELL(self))
		return NULL;
	GtkWidget *widget = GTK_WIDGET(self);
	if (!gtk_widget_get_parent(widget))
		return NULL;
	GtkRoot *root = gtk_widget_get_root(widget);
	return root && GTK_IS_ROOT(root) ? root : NULL;
}

DtkShellWindow *dtk_shell_internal_get_modal_window(DtkShell *self)
{
	if (!self || !DTK_IS_SHELL(self))
		return NULL;
	GtkWidget *layer = shell_windows_layer(self);
	if (!layer)
		return NULL;
	GtkWidgetPrivate *lp = dtk_widget_get_priv(layer);
	for (GList *l = g_list_last(lp->children); l; l = l->prev) {
		GtkWidget *child = l->data;
		if (DTK_IS_SHELL_WINDOW(child) &&
		    dtk_shell_window_internal_is_modal(DTK_SHELL_WINDOW(child)) &&
		    gtk_widget_get_visible(child))
			return DTK_SHELL_WINDOW(child);
	}
	return NULL;
}

/* Shell widget pointer press capture: enforce modal shell-window barrier. */
static gboolean shell_pointer_press_pre(GtkWidget *widget, double x, double y)
{
	DtkShell *self = DTK_SHELL(widget);
	DtkShellWindow *modal = dtk_shell_internal_get_modal_window(self);
	if (!modal)
		return FALSE;
	graphene_rect_t bounds;
	if (!gtk_widget_compute_bounds(GTK_WIDGET(modal), widget, &bounds))
		return FALSE;
	if (x < (double)bounds.origin.x || y < (double)bounds.origin.y ||
	    x >= (double)(bounds.origin.x + bounds.size.width) ||
	    y >= (double)(bounds.origin.y + bounds.size.height)) {
		/* Block clicks outside the modal window. */
		if (shell_priv(self)->active_window != modal)
			shell_activate_internal(self, modal, TRUE);
		return TRUE;
	}
	return FALSE;
}

void dtk_shell_widget_unparented(GtkWidget *widget, GtkWidget *parent)
{
	(void)parent;
	if (!widget || !DTK_IS_SHELL_WINDOW(widget))
		return;
	DtkShellWindow *window = DTK_SHELL_WINDOW(widget);
	DtkShell *shell = dtk_shell_window_internal_get_shell(window);
	if (!shell)
		return;
	dtk_shell_internal_window_unparented(shell, window);
	dtk_shell_window_internal_set_shell(window, NULL);
}

/* ------------------------------------------------------------------ */
/* Background loading / rendering                                      */
/* ------------------------------------------------------------------ */

typedef struct {
	GError *error;
} SvgErrorCapture;

static void bg_svg_error_cb(GtkSvg *svg, const GError *error, gpointer data)
{
	(void)svg;
	SvgErrorCapture *cap = data;
	if (cap->error == NULL && error != NULL)
		cap->error = g_error_copy(error);
}

static gboolean bytes_look_like_svg(GBytes *bytes, const char *path_hint)
{
	if (path_hint && name_ends_with(path_hint, ".svg"))
		return TRUE;
	gsize len = 0;
	const char *data = g_bytes_get_data(bytes, &len);
	if (!data || len == 0)
		return FALSE;
	gsize off = 0;
	if (len >= 3 && (unsigned char)data[0] == 0xef && (unsigned char)data[1] == 0xbb &&
	    (unsigned char)data[2] == 0xbf)
		off = 3;
	while (off < len && g_ascii_isspace(data[off]))
		off++;
	if (off >= len || data[off] != '<')
		return FALSE;
	gsize probe = len - off;
	if (probe > 2048)
		probe = 2048;
	char *head = g_strndup(data + off, probe);
	gboolean is_svg = strstr(head, "<svg") != NULL || strstr(head, "<SVG") != NULL;
	g_free(head);
	return is_svg;
}

static gboolean shell_set_background_bytes(DtkShell *self, GBytes *bytes, const char *path_hint,
					   GError **error)
{
	DtkShellPrivate *priv = shell_priv(self);
	if (bytes_look_like_svg(bytes, path_hint)) {
		GtkSvg *svg = gtk_svg_new();
		SvgErrorCapture cap = { 0 };
		g_signal_connect(svg, "error", G_CALLBACK(bg_svg_error_cb), &cap);
		gtk_svg_load_from_bytes(svg, bytes);
		if (cap.error) {
			if (error)
				g_set_error_literal(error, cap.error->domain, cap.error->code,
						    cap.error->message);
			g_error_free(cap.error);
			g_object_unref(svg);
			return FALSE;
		}
		g_clear_object(&priv->background_texture);
		g_clear_object(&priv->background_svg);
		priv->background_svg = svg;
		shell_invalidate_bg_cache(self);
		gtk_widget_queue_draw(GTK_WIDGET(self));
		return TRUE;
	}
	GdkTexture *texture = gdk_texture_new_from_bytes(bytes, error);
	if (!texture)
		return FALSE;
	g_clear_object(&priv->background_texture);
	g_clear_object(&priv->background_svg);
	priv->background_texture = texture;
	shell_invalidate_bg_cache(self);
	gtk_widget_queue_draw(GTK_WIDGET(self));
	return TRUE;
}

void dtk_shell_set_background_color(DtkShell *self, const GdkRGBA *color)
{
	g_return_if_fail(DTK_IS_SHELL(self));
	DtkShellPrivate *priv = shell_priv(self);
	if (!color) {
		priv->has_background_color = FALSE;
	} else {
		priv->background_color = *color;
		priv->has_background_color = TRUE;
	}
	gtk_widget_queue_draw(GTK_WIDGET(self));
}

gboolean dtk_shell_get_background_color(DtkShell *self, GdkRGBA *color)
{
	g_return_val_if_fail(DTK_IS_SHELL(self), FALSE);
	DtkShellPrivate *priv = shell_priv(self);
	if (priv->has_background_color && color)
		*color = priv->background_color;
	return priv->has_background_color;
}

void dtk_shell_set_background_texture(DtkShell *self, GdkTexture *texture)
{
	g_return_if_fail(DTK_IS_SHELL(self));
	DtkShellPrivate *priv = shell_priv(self);
	if (priv->background_texture == texture && !priv->background_svg)
		return;
	g_clear_object(&priv->background_svg);
	g_clear_object(&priv->background_texture);
	if (texture)
		priv->background_texture = g_object_ref(texture);
	shell_invalidate_bg_cache(self);
	gtk_widget_queue_draw(GTK_WIDGET(self));
}

GdkTexture *dtk_shell_get_background_texture(DtkShell *self)
{
	g_return_val_if_fail(DTK_IS_SHELL(self), NULL);
	return shell_priv(self)->background_texture;
}

void dtk_shell_set_background_svg(DtkShell *self, GtkSvg *svg)
{
	g_return_if_fail(DTK_IS_SHELL(self));
	g_return_if_fail(svg == NULL || GTK_IS_SVG(svg));
	DtkShellPrivate *priv = shell_priv(self);
	g_clear_object(&priv->background_texture);
	g_clear_object(&priv->background_svg);
	if (svg)
		priv->background_svg = g_object_ref(svg);
	shell_invalidate_bg_cache(self);
	gtk_widget_queue_draw(GTK_WIDGET(self));
}

GtkSvg *dtk_shell_get_background_svg(DtkShell *self)
{
	g_return_val_if_fail(DTK_IS_SHELL(self), NULL);
	return shell_priv(self)->background_svg;
}

gboolean dtk_shell_set_background_file(DtkShell *self, GFile *file, GError **error)
{
	g_return_val_if_fail(DTK_IS_SHELL(self), FALSE);
	g_return_val_if_fail(file != NULL, FALSE);
	g_return_val_if_fail(error == NULL || *error == NULL, FALSE);
	char *contents = NULL;
	gsize length = 0;
	if (!g_file_load_contents(file, NULL, &contents, &length, NULL, error))
		return FALSE;
	GBytes *bytes = g_bytes_new_take(contents, length);
	char *path = g_file_get_path(file);
	gboolean ok = shell_set_background_bytes(self, bytes, path, error);
	g_free(path);
	g_bytes_unref(bytes);
	return ok;
}

gboolean dtk_shell_set_background_path(DtkShell *self, const char *path, GError **error)
{
	g_return_val_if_fail(DTK_IS_SHELL(self), FALSE);
	g_return_val_if_fail(path != NULL, FALSE);
	g_return_val_if_fail(error == NULL || *error == NULL, FALSE);
	char *contents = NULL;
	gsize length = 0;
	if (!g_file_get_contents(path, &contents, &length, error))
		return FALSE;
	GBytes *bytes = g_bytes_new_take(contents, length);
	gboolean ok = shell_set_background_bytes(self, bytes, path, error);
	g_bytes_unref(bytes);
	return ok;
}

gboolean dtk_shell_set_background_filename(DtkShell *self, const char *filename, GError **error)
{
	return dtk_shell_set_background_path(self, filename, error);
}

void dtk_shell_set_background_fit(DtkShell *self, DtkShellBackgroundFit fit)
{
	g_return_if_fail(DTK_IS_SHELL(self));
	DtkShellPrivate *priv = shell_priv(self);
	if (fit < DTK_SHELL_BACKGROUND_STRETCH || fit > DTK_SHELL_BACKGROUND_CENTER)
		return;
	if (priv->fit == fit)
		return;
	priv->fit = fit;
	shell_invalidate_bg_cache(self);
	gtk_widget_queue_draw(GTK_WIDGET(self));
}

DtkShellBackgroundFit dtk_shell_get_background_fit(DtkShell *self)
{
	g_return_val_if_fail(DTK_IS_SHELL(self), DTK_SHELL_BACKGROUND_COVER);
	return shell_priv(self)->fit;
}

void dtk_shell_clear_background(DtkShell *self)
{
	g_return_if_fail(DTK_IS_SHELL(self));
	DtkShellPrivate *priv = shell_priv(self);
	priv->has_background_color = FALSE;
	g_clear_object(&priv->background_texture);
	g_clear_object(&priv->background_svg);
	shell_invalidate_bg_cache(self);
	gtk_widget_queue_draw(GTK_WIDGET(self));
}

static gboolean shell_ensure_bg_cache(DtkShell *self, int width, int height)
{
	DtkShellPrivate *priv = shell_priv(self);
	GdkTexture *texture = priv->background_texture;
	if (!texture || width <= 0 || height <= 0)
		return FALSE;
	if (priv->cache_valid && priv->cache_texture && priv->cache_width == width &&
	    priv->cache_height == height && priv->cache_fit == priv->fit &&
	    priv->cache_source == G_OBJECT(texture))
		return TRUE;
	shell_invalidate_bg_cache(self);
	DtkPaintSurface *src = dtk_texture_get_surface(texture);
	if (!src || src->width <= 0 || src->height <= 0)
		return FALSE;
	int tw = src->width, th = src->height;
	int dx = 0, dy = 0, dw = width, dh = height;
	if (priv->fit == DTK_SHELL_BACKGROUND_TILE) {
		DtkPaintSurface *dst = dtk_paint_surface_new(width, height, DTK_PAINT_ARGB8888);
		if (!dst)
			return FALSE;
		dtk_paint_surface_clear(dst, 0);
		DtkPaintCanvas canvas;
		dtk_canvas_init(&canvas, dst);
		for (int y = 0; y < height; y += th) {
			for (int x = 0; x < width; x += tw) {
				dtk_canvas_blit_premultiplied(&canvas, src, (float)x, (float)y,
							      (float)tw, (float)th);
			}
		}
		GdkTexture *cached = dtk_texture_new_from_surface(dst);
		if (!cached)
			return FALSE;
		priv->cache_texture = cached;
		priv->cache_dx = 0;
		priv->cache_dy = 0;
		priv->cache_dw = width;
		priv->cache_dh = height;
	} else {
		if (priv->fit == DTK_SHELL_BACKGROUND_CENTER) {
			dw = tw;
			dh = th;
		} else if (priv->fit == DTK_SHELL_BACKGROUND_COVER) {
			double sx = (double)width / (double)tw;
			double sy = (double)height / (double)th;
			double s = sx > sy ? sx : sy;
			dw = (int)ceil((double)tw * s);
			dh = (int)ceil((double)th * s);
		} else if (priv->fit == DTK_SHELL_BACKGROUND_CONTAIN) {
			double sx = (double)width / (double)tw;
			double sy = (double)height / (double)th;
			double s = sx < sy ? sx : sy;
			dw = (int)ceil((double)tw * s);
			dh = (int)ceil((double)th * s);
		}
		if (dw < 1)
			dw = 1;
		if (dh < 1)
			dh = 1;
		dx = (width - dw) / 2;
		dy = (height - dh) / 2;
		if (dw == tw && dh == th) {
			priv->cache_texture = g_object_ref(texture);
		} else {
			DtkPaintSurface *dst =
				dtk_paint_surface_new(dw, dh, DTK_PAINT_ARGB8888);
			if (!dst)
				return FALSE;
			dtk_paint_surface_clear(dst, 0);
			DtkPaintCanvas canvas;
			dtk_canvas_init(&canvas, dst);
			dtk_canvas_blit_premultiplied(&canvas, src, 0.0f, 0.0f, (float)dw,
						      (float)dh);
			GdkTexture *cached = dtk_texture_new_from_surface(dst);
			if (!cached)
				return FALSE;
			priv->cache_texture = cached;
		}
		priv->cache_dx = dx;
		priv->cache_dy = dy;
		priv->cache_dw = dw;
		priv->cache_dh = dh;
	}
	priv->cache_source = G_OBJECT(texture);
	priv->cache_width = width;
	priv->cache_height = height;
	priv->cache_fit = priv->fit;
	priv->cache_valid = TRUE;
	return TRUE;
}

static void shell_paint_background(DtkShell *self, GtkSnapshot *snapshot, int width, int height)
{
	DtkShellPrivate *priv = shell_priv(self);
	if (priv->has_background_color) {
		GdkRGBA color = priv->background_color;
		gtk_snapshot_append_color(snapshot, &color,
					  &GRAPHENE_RECT_INIT(0.0f, 0.0f, (float)width,
							      (float)height));
	}
	if (priv->background_texture && shell_ensure_bg_cache(self, width, height)) {
		int dx = priv->cache_dx;
		int dy = priv->cache_dy;
		int dw = priv->cache_dw;
		int dh = priv->cache_dh;
		gtk_snapshot_save(snapshot);
		gtk_snapshot_push_clip(snapshot,
				       &GRAPHENE_RECT_INIT(0.0f, 0.0f, (float)width,
							   (float)height));
		gtk_snapshot_translate(snapshot, &GRAPHENE_POINT_INIT((float)dx, (float)dy));
		gdk_paintable_snapshot(GDK_PAINTABLE(priv->cache_texture), snapshot, (double)dw,
				       (double)dh);
		gtk_snapshot_pop(snapshot);
		gtk_snapshot_restore(snapshot);
	} else if (priv->background_svg && width > 0 && height > 0) {
		GtkSvg *svg = priv->background_svg;
		int tw = gdk_paintable_get_intrinsic_width(GDK_PAINTABLE(svg));
		int th = gdk_paintable_get_intrinsic_height(GDK_PAINTABLE(svg));
		if (tw <= 0 || th <= 0) {
			tw = width;
			th = height;
		}
		gtk_snapshot_save(snapshot);
		gtk_snapshot_push_clip(snapshot,
				       &GRAPHENE_RECT_INIT(0.0f, 0.0f, (float)width,
							   (float)height));
		if (priv->fit == DTK_SHELL_BACKGROUND_TILE) {
			for (int y = 0; y < height; y += th) {
				for (int x = 0; x < width; x += tw) {
					gtk_snapshot_save(snapshot);
					gtk_snapshot_translate(snapshot,
							       &GRAPHENE_POINT_INIT((float)x,
										    (float)y));
					gdk_paintable_snapshot(GDK_PAINTABLE(svg), snapshot,
							       (double)tw, (double)th);
					gtk_snapshot_restore(snapshot);
				}
			}
		} else {
			int dx = 0, dy = 0, dw = width, dh = height;
			if (priv->fit == DTK_SHELL_BACKGROUND_CENTER) {
				dw = tw;
				dh = th;
			} else if (priv->fit == DTK_SHELL_BACKGROUND_COVER) {
				double sx = (double)width / (double)tw;
				double sy = (double)height / (double)th;
				double s = sx > sy ? sx : sy;
				dw = (int)ceil((double)tw * s);
				dh = (int)ceil((double)th * s);
			} else if (priv->fit == DTK_SHELL_BACKGROUND_CONTAIN) {
				double sx = (double)width / (double)tw;
				double sy = (double)height / (double)th;
				double s = sx < sy ? sx : sy;
				dw = (int)ceil((double)tw * s);
				dh = (int)ceil((double)th * s);
			}
			if (dw < 1)
				dw = 1;
			if (dh < 1)
				dh = 1;
			dx = (width - dw) / 2;
			dy = (height - dh) / 2;
			gtk_snapshot_translate(snapshot, &GRAPHENE_POINT_INIT((float)dx, (float)dy));
			gdk_paintable_snapshot(GDK_PAINTABLE(svg), snapshot, (double)dw,
					       (double)dh);
		}
		gtk_snapshot_pop(snapshot);
		gtk_snapshot_restore(snapshot);
	}
}

/* ------------------------------------------------------------------ */
/* Public layer API                                                    */
/* ------------------------------------------------------------------ */

gboolean dtk_shell_remove_layer(DtkShell *self, const char *name)
{
	g_return_val_if_fail(DTK_IS_SHELL(self), FALSE);
	g_return_val_if_fail(name != NULL, FALSE);
	DtkShellPrivate *priv = shell_priv(self);
	for (guint i = 0; i < priv->layers->len; i++) {
		DtkShellLayerRecord *rec = g_ptr_array_index(priv->layers, i);
		if (g_strcmp0(rec->name, name) != 0)
			continue;
		g_ptr_array_remove_index(priv->layers, i);
		GtkWidget *layer = rec->layer;
		if (layer) {
			g_object_remove_weak_pointer(G_OBJECT(layer), (gpointer *)&rec->layer);
			rec->layer = NULL;
			if (gtk_widget_get_parent(layer) == GTK_WIDGET(self))
				gtk_widget_unparent(layer);
		}
		shell_layer_record_free(rec);
		shell_reorder_layers(self);
		shell_queue_layout_draw(self);
		return TRUE;
	}
	return FALSE;
}

GtkWidget *dtk_shell_get_layer(DtkShell *self, const char *name)
{
	g_return_val_if_fail(DTK_IS_SHELL(self), NULL);
	g_return_val_if_fail(name != NULL, NULL);
	return shell_find_layer(shell_priv(self), name);
}

void dtk_shell_set_layer_z(DtkShell *self, const char *name, int z_order)
{
	g_return_if_fail(DTK_IS_SHELL(self));
	g_return_if_fail(name != NULL);
	DtkShellPrivate *priv = shell_priv(self);
	DtkShellLayerRecord *rec = shell_find_record(priv, name);
	if (!rec || rec->z == z_order)
		return;
	rec->z = z_order;
	shell_reorder_layers(self);
	shell_queue_layout_draw(self);
}

int dtk_shell_get_layer_z(DtkShell *self, const char *name)
{
	g_return_val_if_fail(DTK_IS_SHELL(self), 0);
	DtkShellLayerRecord *rec = shell_find_record(shell_priv(self), name);
	return rec ? rec->z : 0;
}

void dtk_shell_set_layer_input_transparent(DtkShell *self, const char *name, gboolean transparent)
{
	g_return_if_fail(DTK_IS_SHELL(self));
	DtkShellPrivate *priv = shell_priv(self);
	DtkShellLayerRecord *rec = shell_find_record(priv, name);
	if (!rec || !rec->layer)
		return;
	if (transparent)
		rec->flags |= DTK_SHELL_LAYER_INPUT_TRANSPARENT;
	else
		rec->flags &= ~DTK_SHELL_LAYER_INPUT_TRANSPARENT;
	shell_apply_layer_flags(rec->layer, rec->flags);
	gtk_widget_queue_draw(GTK_WIDGET(self));
}

gboolean dtk_shell_get_layer_input_transparent(DtkShell *self, const char *name)
{
	g_return_val_if_fail(DTK_IS_SHELL(self), FALSE);
	DtkShellLayerRecord *rec = shell_find_record(shell_priv(self), name);
	return rec && (rec->flags & DTK_SHELL_LAYER_INPUT_TRANSPARENT) != 0;
}

void dtk_shell_set_layer_visible(DtkShell *self, const char *name, gboolean visible)
{
	g_return_if_fail(DTK_IS_SHELL(self));
	GtkWidget *layer = shell_find_layer(shell_priv(self), name);
	if (layer)
		gtk_widget_set_visible(layer, visible);
}

gboolean dtk_shell_get_layer_visible(DtkShell *self, const char *name)
{
	g_return_val_if_fail(DTK_IS_SHELL(self), FALSE);
	GtkWidget *layer = shell_find_layer(shell_priv(self), name);
	return layer && gtk_widget_get_visible(layer);
}

void dtk_shell_set_layer_opacity(DtkShell *self, const char *name, double opacity)
{
	g_return_if_fail(DTK_IS_SHELL(self));
	GtkWidget *layer = shell_find_layer(shell_priv(self), name);
	if (layer)
		gtk_widget_set_opacity(layer, opacity);
}

double dtk_shell_get_layer_opacity(DtkShell *self, const char *name)
{
	g_return_val_if_fail(DTK_IS_SHELL(self), 1.0);
	GtkWidget *layer = shell_find_layer(shell_priv(self), name);
	return layer ? gtk_widget_get_opacity(layer) : 1.0;
}

void dtk_shell_set_layer_clip(DtkShell *self, const char *name, gboolean clip)
{
	g_return_if_fail(DTK_IS_SHELL(self));
	DtkShellLayerRecord *rec = shell_find_record(shell_priv(self), name);
	if (!rec || !rec->layer)
		return;
	if (clip)
		rec->flags &= ~DTK_SHELL_LAYER_NO_CLIP;
	else
		rec->flags |= DTK_SHELL_LAYER_NO_CLIP;
	shell_apply_layer_flags(rec->layer, rec->flags);
	gtk_widget_queue_draw(rec->layer);
}

gboolean dtk_shell_get_layer_clip(DtkShell *self, const char *name)
{
	g_return_val_if_fail(DTK_IS_SHELL(self), TRUE);
	DtkShellLayerRecord *rec = shell_find_record(shell_priv(self), name);
	return rec ? (rec->flags & DTK_SHELL_LAYER_NO_CLIP) == 0 : TRUE;
}

void dtk_shell_set_layer_modal(DtkShell *self, const char *name, gboolean modal)
{
	g_return_if_fail(DTK_IS_SHELL(self));
	DtkShellPrivate *priv = shell_priv(self);
	DtkShellLayerRecord *rec = shell_find_record(priv, name);
	if (!rec || !rec->layer)
		return;
	if (modal)
		rec->flags |= DTK_SHELL_LAYER_MODAL;
	else
		rec->flags &= ~DTK_SHELL_LAYER_MODAL;
	shell_apply_layer_flags(rec->layer, rec->flags);
	gtk_widget_queue_draw(GTK_WIDGET(self));
}

gboolean dtk_shell_get_layer_modal(DtkShell *self, const char *name)
{
	g_return_val_if_fail(DTK_IS_SHELL(self), FALSE);
	DtkShellLayerRecord *rec = shell_find_record(shell_priv(self), name);
	return rec && (rec->flags & DTK_SHELL_LAYER_MODAL) != 0;
}

void dtk_shell_set_layer_child(DtkShell *self, const char *name, GtkWidget *child)
{
	g_return_if_fail(DTK_IS_SHELL(self));
	g_return_if_fail(child == NULL || GTK_IS_WIDGET(child));
	DtkShellLayerRecord *rec = shell_find_record(shell_priv(self), name);
	if (!rec || !rec->layer)
		return;
	GtkWidget *layer = rec->layer;
	GtkWidgetPrivate *lp = dtk_widget_get_priv(layer);
	while (lp->children) {
		GtkWidget *old = lp->children->data;
		gtk_widget_unparent(old);
	}
	if (child) {
		if (gtk_widget_get_parent(child) != NULL) {
			g_warning("dtk_shell_set_layer_child: child already has a parent");
		} else {
			gtk_widget_set_parent(child, layer);
		}
	}
	shell_queue_layout_draw(self);
}

/* ------------------------------------------------------------------ */
/* Public window management API                                        */
/* ------------------------------------------------------------------ */

GList *dtk_shell_get_windows(DtkShell *self)
{
	g_return_val_if_fail(DTK_IS_SHELL(self), NULL);
	GList *out = NULL;
	GtkWidget *layer = shell_windows_layer(self);
	if (!layer)
		return NULL;
	GtkWidgetPrivate *lp = dtk_widget_get_priv(layer);
	for (GList *l = lp->children; l; l = l->next) {
		if (DTK_IS_SHELL_WINDOW(l->data))
			out = g_list_append(out, l->data);
	}
	return out;
}

guint dtk_shell_get_n_windows(DtkShell *self)
{
	GList *list = dtk_shell_get_windows(self);
	guint n = g_list_length(list);
	g_list_free(list);
	return n;
}

DtkShellWindow *dtk_shell_get_active_window(DtkShell *self)
{
	g_return_val_if_fail(DTK_IS_SHELL(self), NULL);
	DtkShellWindow *win = shell_priv(self)->active_window;
	if (!win || !shell_contains_window(self, win))
		return NULL;
	return win;
}

void dtk_shell_set_active_window(DtkShell *self, DtkShellWindow *window)
{
	g_return_if_fail(DTK_IS_SHELL(self));
	DtkShellPrivate *priv = shell_priv(self);
	if (!window) {
		DtkShellWindow *old = priv->active_window;
		if (old) {
			dtk_shell_window_internal_save_focus(old);
			shell_clear_active_weak(self);
			dtk_shell_window_internal_set_active_flag(old, FALSE);
		}
		return;
	}
	if (!DTK_IS_SHELL_WINDOW(window) || !shell_contains_window(self, window))
		return;
	shell_activate_internal(self, window, FALSE);
}

DtkShellWindow *dtk_shell_get_focus_window(DtkShell *self)
{
	g_return_val_if_fail(DTK_IS_SHELL(self), NULL);
	DtkShellWindow *active = dtk_shell_get_active_window(self);
	if (!active)
		return NULL;
	GtkRoot *root = dtk_shell_internal_get_root(self);
	if (!root)
		return NULL;
	GtkWidget *focus = gtk_root_get_focus(root);
	for (GtkWidget *w = focus; w; w = gtk_widget_get_parent(w)) {
		if (w == GTK_WIDGET(active))
			return active;
	}
	return NULL;
}

GtkWidget *dtk_shell_get_focus_widget(DtkShell *self)
{
	g_return_val_if_fail(DTK_IS_SHELL(self), NULL);
	GtkRoot *root = dtk_shell_internal_get_root(self);
	if (!root)
		return NULL;
	GtkWidget *focus = gtk_root_get_focus(root);
	if (focus && gtk_widget_is_ancestor(focus, GTK_WIDGET(self)))
		return focus;
	return NULL;
}

void dtk_shell_raise_window(DtkShell *self, DtkShellWindow *window)
{
	g_return_if_fail(DTK_IS_SHELL(self));
	if (!shell_contains_window(self, window))
		return;
	GtkWidget *layer = shell_windows_layer(self);
	GtkWidgetPrivate *lp = dtk_widget_get_priv(layer);
	GtkWidget *widget = GTK_WIDGET(window);
	lp->children = g_list_remove(lp->children, widget);
	lp->children = g_list_append(lp->children, widget);
	shell_reorder_windows(self);
	shell_queue_layout_draw(self);
}

void dtk_shell_lower_window(DtkShell *self, DtkShellWindow *window)
{
	g_return_if_fail(DTK_IS_SHELL(self));
	if (!shell_contains_window(self, window))
		return;
	GtkWidget *layer = shell_windows_layer(self);
	GtkWidgetPrivate *lp = dtk_widget_get_priv(layer);
	GtkWidget *widget = GTK_WIDGET(window);
	lp->children = g_list_remove(lp->children, widget);
	lp->children = g_list_prepend(lp->children, widget);
	shell_reorder_windows(self);
	shell_queue_layout_draw(self);
}

void dtk_shell_present_window(DtkShell *self, DtkShellWindow *window)
{
	g_return_if_fail(DTK_IS_SHELL(self));
	g_return_if_fail(DTK_IS_SHELL_WINDOW(window));
	if (!shell_contains_window(self, window)) {
		if (gtk_widget_get_parent(GTK_WIDGET(window)) != NULL)
			return;
		dtk_shell_add_window(self, window);
		return;
	}
	gtk_widget_set_visible(GTK_WIDGET(window), TRUE);
	dtk_shell_raise_window(self, window);
	dtk_shell_internal_activate_window(self, window, TRUE);
	shell_queue_layout_draw(self);
}

void dtk_shell_close_window(DtkShell *self, DtkShellWindow *window)
{
	g_return_if_fail(DTK_IS_SHELL(self));
	if (!shell_contains_window(self, window))
		return;
	dtk_shell_internal_window_close_requested(self, window);
}

DtkShellWindow *dtk_shell_get_modal_window(DtkShell *self)
{
	return dtk_shell_internal_get_modal_window(self);
}

void dtk_shell_set_fullscreen_content(DtkShell *self, GtkWidget *content)
{
	g_return_if_fail(DTK_IS_SHELL(self));
	g_return_if_fail(content == NULL || GTK_IS_WIDGET(content));
	DtkShellPrivate *priv = shell_priv(self);
	if (!content) {
		DtkShellWindow *win = priv->fullscreen_window;
		if (win) {
			if (shell_contains_window(self, win)) {
				g_object_ref(win);
				if (dtk_shell_remove_window(self, win))
					dtk_shell_window_internal_emit_closed(win);
				g_object_unref(win);
			}
			shell_clear_fullscreen_weak(self);
		}
		return;
	}
	DtkShellWindow *win = priv->fullscreen_window;
	if (!win || !shell_contains_window(self, win)) {
		win = DTK_SHELL_WINDOW(dtk_shell_window_new());
		gtk_widget_set_can_focus(GTK_WIDGET(win), FALSE);
		dtk_shell_window_set_decoration(win, DTK_SHELL_WINDOW_DECORATION_NONE);
		dtk_shell_window_set_fullscreen(win, TRUE);
		dtk_shell_window_set_movable(win, FALSE);
		dtk_shell_window_set_resizable(win, FALSE);
		dtk_shell_window_set_closable(win, FALSE);
		dtk_shell_window_set_title(win, "Fullscreen");
		dtk_shell_add_window(self, win);
		shell_set_fullscreen_weak(self, win);
	}
	dtk_shell_window_set_content(win, content);
	gtk_widget_set_visible(GTK_WIDGET(win), TRUE);
	dtk_shell_present_window(self, win);
}

DtkShellWindow *dtk_shell_get_fullscreen_window(DtkShell *self)
{
	g_return_val_if_fail(DTK_IS_SHELL(self), NULL);
	return shell_priv(self)->fullscreen_window;
}

void dtk_shell_set_modal_scrim(DtkShell *self, gboolean active)
{
	g_return_if_fail(DTK_IS_SHELL(self));
	DtkShellLayerRecord *rec = shell_find_record(shell_priv(self), "modal");
	if (!rec) {
		if (!active)
			return;
		shell_add_layer_internal(self, "modal", 400, DTK_SHELL_LAYER_MODAL, !active);
		rec = shell_find_record(shell_priv(self), "modal");
	}
	if (!rec || !rec->layer)
		return;
	rec->flags |= DTK_SHELL_LAYER_MODAL;
	shell_apply_layer_flags(rec->layer, rec->flags);
	gtk_widget_set_visible(rec->layer, active);
	gtk_widget_queue_draw(GTK_WIDGET(self));
}

gboolean dtk_shell_get_modal_scrim(DtkShell *self)
{
	g_return_val_if_fail(DTK_IS_SHELL(self), FALSE);
	DtkShellLayerRecord *rec = shell_find_record(shell_priv(self), "modal");
	return rec && rec->layer && gtk_widget_get_visible(rec->layer) &&
	       (rec->flags & DTK_SHELL_LAYER_MODAL) != 0;
}

/* ------------------------------------------------------------------ */
/* Widget vfuncs                                                       */
/* ------------------------------------------------------------------ */

static void dtk_shell_measure(GtkWidget *widget, GtkOrientation orientation, int for_size,
			      int *minimum, int *natural, int *min_baseline, int *nat_baseline)
{
	(void)for_size;
	DtkShellPrivate *priv = shell_priv(DTK_SHELL(widget));
	int min = 0, nat = 0;
	for (guint i = 0; i < priv->layers->len; i++) {
		DtkShellLayerRecord *rec = g_ptr_array_index(priv->layers, i);
		if (!rec->layer || !gtk_widget_get_visible(rec->layer))
			continue;
		int lmin = 0, lnat = 0;
		gtk_widget_measure(rec->layer, orientation, -1, &lmin, &lnat, NULL, NULL);
		if (lmin > min)
			min = lmin;
		if (lnat > nat)
			nat = lnat;
	}
	if (nat < min)
		nat = min;
	const DtkCssStyle *style = dtk_widget_get_css_style(widget);
	int pad = orientation == GTK_ORIENTATION_HORIZONTAL ?
			  style->padding_left + style->padding_right :
			  style->padding_top + style->padding_bottom;
	min += pad;
	nat += pad;
	*minimum = min;
	*natural = nat;
	if (min_baseline)
		*min_baseline = -1;
	if (nat_baseline)
		*nat_baseline = -1;
}

static void dtk_shell_size_allocate(GtkWidget *widget, int width, int height, int baseline)
{
	(void)baseline;
	DtkShell *self = DTK_SHELL(widget);
	DtkShellPrivate *priv = shell_priv(self);
	const DtkCssStyle *style = dtk_widget_get_css_style(widget);
	int pl = style->padding_left, pr = style->padding_right;
	int pt = style->padding_top, pb = style->padding_bottom;
	int cw = width - pl - pr;
	int ch = height - pt - pb;
	if (cw < 0)
		cw = 0;
	if (ch < 0)
		ch = 0;
	for (guint i = 0; i < priv->layers->len; i++) {
		DtkShellLayerRecord *rec = g_ptr_array_index(priv->layers, i);
		if (!rec->layer)
			continue;
		GtkAllocation rect = GDK_RECTANGLE_INIT(pl, pt, cw, ch);
		gtk_widget_size_allocate(rec->layer, &rect, -1);
	}
	/* Any non-layer children fill the content area. */
	GtkWidgetPrivate *sp = dtk_widget_get_priv(widget);
	for (GList *l = sp->children; l; l = l->next) {
		if (!widget_is_shell_layer(l->data))
			dtk_widget_layout_child(widget, l->data, pl, pt, cw, ch, -1);
	}
}

static void dtk_shell_snapshot(GtkWidget *widget, GtkSnapshot *snapshot)
{
	DtkShell *self = DTK_SHELL(widget);
	int w = gtk_widget_get_width(widget);
	int h = gtk_widget_get_height(widget);
	dtk_widget_paint_background(widget, snapshot, 0.0f);
	if (w > 0 && h > 0)
		shell_paint_background(self, snapshot, w, h);
	dtk_widget_snapshot_children(widget, snapshot);
}

static void dtk_shell_set_property(GObject *object, guint prop_id, const GValue *value,
				   GParamSpec *pspec)
{
	(void)prop_id;
	(void)value;
	(void)pspec;
	(void)object;
}

static void dtk_shell_get_property(GObject *object, guint prop_id, GValue *value, GParamSpec *pspec)
{
	(void)prop_id;
	(void)value;
	(void)pspec;
	(void)object;
}

static void dtk_shell_dispose(GObject *object)
{
	DtkShell *self = DTK_SHELL(object);
	DtkShellPrivate *priv = shell_priv(self);
	priv->disposing = TRUE;
	shell_clear_active_weak(self);
	shell_clear_fullscreen_weak(self);
	shell_invalidate_bg_cache(self);
	G_OBJECT_CLASS(dtk_shell_parent_class)->dispose(object);
}

static void dtk_shell_finalize(GObject *object)
{
	DtkShell *self = DTK_SHELL(object);
	DtkShellPrivate *priv = shell_priv(self);
	shell_clear_active_weak(self);
	shell_clear_fullscreen_weak(self);
	if (priv->layers) {
		for (guint i = 0; i < priv->layers->len; i++)
			shell_layer_record_free(g_ptr_array_index(priv->layers, i));
		g_ptr_array_free(priv->layers, TRUE);
		priv->layers = NULL;
	}
	g_clear_object(&priv->background_texture);
	g_clear_object(&priv->background_svg);
	shell_invalidate_bg_cache(self);
	G_OBJECT_CLASS(dtk_shell_parent_class)->finalize(object);
}

static void dtk_shell_class_init(DtkShellClass *klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS(klass);
	GtkWidgetClass *widget_class = GTK_WIDGET_CLASS(klass);
	object_class->set_property = dtk_shell_set_property;
	object_class->get_property = dtk_shell_get_property;
	object_class->dispose = dtk_shell_dispose;
	object_class->finalize = dtk_shell_finalize;
	widget_class->measure = dtk_shell_measure;
	widget_class->size_allocate = dtk_shell_size_allocate;
	widget_class->snapshot = dtk_shell_snapshot;
	widget_class->pointer_press_pre = shell_pointer_press_pre;
	gtk_widget_class_set_css_name(widget_class, "shell");
}

static void dtk_shell_init(DtkShell *self)
{
	DtkShellPrivate *priv = shell_priv(self);
	priv->layers = g_ptr_array_new();
	priv->fit = DTK_SHELL_BACKGROUND_COVER;
	priv->has_background_color = FALSE;
	priv->next_layer_order = 1;
	gtk_widget_add_css_class(GTK_WIDGET(self), "shell");
	gtk_widget_set_can_target(GTK_WIDGET(self), FALSE);
	static const struct {
		const char *name;
		int z;
		DtkShellLayerFlags flags;
		gboolean hidden;
	} builtins[] = {
		{ "background", 0, DTK_SHELL_LAYER_INPUT_TRANSPARENT, FALSE },
		{ "below", 50, DTK_SHELL_LAYER_NONE, FALSE },
		{ "windows", 100, DTK_SHELL_LAYER_NONE, FALSE },
		{ "panels", 200, DTK_SHELL_LAYER_NONE, FALSE },
		{ "overlays", 300, DTK_SHELL_LAYER_NONE, FALSE },
		{ "osk", 350, DTK_SHELL_LAYER_NONE, FALSE },
		{ "modal", 400, DTK_SHELL_LAYER_MODAL, TRUE },
		{ "system", 500, DTK_SHELL_LAYER_NONE, FALSE },
		{ "top", 600, DTK_SHELL_LAYER_NONE, FALSE },
	};
	for (guint i = 0; i < G_N_ELEMENTS(builtins); i++)
		shell_add_layer_internal(self, builtins[i].name, builtins[i].z,
					 builtins[i].flags, builtins[i].hidden);
}
