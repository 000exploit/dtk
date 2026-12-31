/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK GtkColumnView — virtualized multi-column list widget built on the
 * internal DtkListBase foundation. Rows contain one DtkListCell per visible
 * column; the header bar is pinned at the top and scrolls horizontally with
 * the columns. Column header clicks toggle sorting through
 * GtkColumnViewSorter.
 */
#include "dtk-listbase-private.h"
#include "gtk-widgets-private.h"

#include <gtk/gtkcolumnview.h>
#include <gtk/gtkcolumnviewcolumn.h>
#include <gtk/gtkgrid.h>
#include <gtk/gtklabel.h>
#include <gtk/gtkscrolledwindow.h>
#include <gtk/gtkviewport.h>

#include <math.h>
#include <string.h>

struct _GtkColumnView {
	DtkListBase parent_instance;
};

typedef struct {
	GtkColumnViewColumn *column; /* borrowed (owned by column store) */
	int x;
	int w;
} DtkColumnRect;

typedef struct {
	GListStore *columns; /* owned */
	gulong columns_handler;
	GtkColumnViewSorter *sorter; /* owned */
	GtkWidget *header_bar; /* borrowed, owned by base header_widget */
	GPtrArray *visible_columns; /* borrowed column pointers */
	GArray *col_rects; /* DtkColumnRect */
	gboolean show_row_separators;
	gboolean show_column_separators;
	gboolean single_click_activate;
	gboolean reorderable;
	gboolean enable_rubberband;
	GtkListTabBehavior tab_behavior_value;
	GtkListItemFactory *row_factory; /* owned */
	GtkListItemFactory *header_factory; /* owned */
	gboolean columns_dirty;
} GtkColumnViewPrivate;

enum {
	PROP_CV_0 = 0,
	PROP_CV_COLUMNS,
	PROP_CV_MODEL,
	PROP_CV_SHOW_ROW_SEPARATORS,
	PROP_CV_SHOW_COLUMN_SEPARATORS,
	PROP_CV_SORTER,
	PROP_CV_SINGLE_CLICK_ACTIVATE,
	PROP_CV_REORDERABLE,
	PROP_CV_ENABLE_RUBBERBAND,
	PROP_CV_TAB_BEHAVIOR,
	PROP_CV_ROW_FACTORY,
	PROP_CV_HEADER_FACTORY,
	N_CV_PROPS
};

static GParamSpec *cv_props[N_CV_PROPS];

G_DEFINE_FINAL_TYPE_WITH_PRIVATE(GtkColumnView, gtk_column_view, DTK_TYPE_LIST_BASE)

static GtkColumnViewPrivate *cv_priv(GtkColumnView *self)
{
	return g_type_instance_get_private((GTypeInstance *)self, GTK_TYPE_COLUMN_VIEW);
}

static void columns_sync_header_and_rows(GtkColumnView *self);

/* ------------------------------------------------------------------ */
/* Header cell and header bar widgets                                  */
/* ------------------------------------------------------------------ */

typedef struct {
	GtkWidget parent_instance;
} DtkColumnHeader;

typedef struct {
	GtkWidgetClass parent_class;
} DtkColumnHeaderClass;

typedef struct {
	GtkWidget parent_instance;
} DtkColumnHeaderBar;

typedef struct {
	GtkWidgetClass parent_class;
} DtkColumnHeaderBarClass;

typedef struct {
	GtkColumnView *view; /* borrowed */
	GtkColumnViewColumn *column; /* owned ref */
	GtkWidget *label; /* owned via parent */
} DtkColumnHeaderData;

typedef struct {
	GtkColumnView *view; /* borrowed */
	GPtrArray *cells; /* borrowed DtkColumnHeader* children */
} DtkColumnHeaderBarData;

static GType dtk_column_view_header_get_type(void);
static GType dtk_column_view_header_bar_get_type(void);
#define DTK_TYPE_COLUMN_HEADER (dtk_column_view_header_get_type())
#define DTK_COLUMN_HEADER(o) ((DtkColumnHeader *)(o))
#define DTK_TYPE_COLUMN_HEADER_BAR (dtk_column_view_header_bar_get_type())
#define DTK_COLUMN_HEADER_BAR(o) ((DtkColumnHeaderBar *)(o))

static DtkColumnHeaderData *header_data(DtkColumnHeader *self)
{
	return g_object_get_data(G_OBJECT(self), "dtk-column-header-data");
}

static DtkColumnHeaderBarData *header_bar_data(DtkColumnHeaderBar *self)
{
	return g_object_get_data(G_OBJECT(self), "dtk-column-header-bar-data");
}

static int cv_header_height(GtkColumnView *self)
{
	int line = dtk_widget_text_line_height(GTK_WIDGET(self));
	if (line <= 0)
		line = 20;
	return line + 14;
}

static void header_measure(GtkWidget *widget, GtkOrientation orientation, int for_size,
			   int *minimum, int *natural, int *minimum_baseline,
			   int *natural_baseline)
{
	(void)for_size;
	DtkColumnHeaderData *d = header_data(DTK_COLUMN_HEADER(widget));
	int lmin = 0, lnat = 0, lminh = 0, lnath = 0;
	if (d && d->label) {
		gtk_widget_measure(d->label, GTK_ORIENTATION_HORIZONTAL, -1, &lmin, &lnat, NULL,
				   NULL);
		gtk_widget_measure(d->label, GTK_ORIENTATION_VERTICAL, -1, &lminh, &lnath, NULL,
				   NULL);
	}
	if (orientation == GTK_ORIENTATION_HORIZONTAL) {
		*minimum = lmin + 10 + 26;
		*natural = lnat + 10 + 26;
		if (*minimum < 48)
			*minimum = 48;
		if (*natural < *minimum)
			*natural = *minimum;
	} else {
		*minimum = lminh + 12;
		*natural = lnath + 12;
	}
	if (minimum_baseline)
		*minimum_baseline = -1;
	if (natural_baseline)
		*natural_baseline = -1;
}

static void header_size_allocate(GtkWidget *widget, int width, int height, int baseline)
{
	(void)baseline;
	DtkColumnHeaderData *d = header_data(DTK_COLUMN_HEADER(widget));
	if (!d || !d->label)
		return;
	int cw = width - 10 - 26;
	int ch = height - 12;
	if (cw < 0)
		cw = 0;
	if (ch < 0)
		ch = 0;
	dtk_widget_layout_child(widget, d->label, 10, 6, cw, ch, -1);
}

static void header_snapshot(GtkWidget *widget, GtkSnapshot *snapshot)
{
	DtkColumnHeaderData *d = header_data(DTK_COLUMN_HEADER(widget));
	const DtkStyle *style = dtk_style_get();
	const DtkCssStyle *css = dtk_widget_get_css_style(widget);
	float w = (float)gtk_widget_get_width(widget);
	float h = (float)gtk_widget_get_height(widget);
	if (w <= 0.0f || h <= 0.0f)
		return;
	GtkStateFlags state = gtk_widget_get_state_flags(widget);
	if (dtk_wx_has_box(css)) {
		dtk_widget_paint_background(widget, snapshot, 0.0f);
	} else if (state & GTK_STATE_FLAG_ACTIVE) {
		dtk_wx_draw_rounded(snapshot, 0.0f, 0.0f, w, h, 0.0f, style->button_active_bg);
	} else if (state & GTK_STATE_FLAG_PRELIGHT) {
		dtk_wx_draw_rounded(snapshot, 0.0f, 0.0f, w, h, 0.0f, style->button_hover_bg);
	}
	if (d && d->label)
		gtk_widget_snapshot_child(widget, d->label, snapshot);
	if (d && d->view && d->column) {
		GtkColumnViewPrivate *priv = cv_priv(d->view);
		if (priv->sorter &&
		    gtk_column_view_sorter_get_primary_sort_column(priv->sorter) == d->column) {
			GtkSortType order =
				gtk_column_view_sorter_get_primary_sort_order(priv->sorter);
			guint32 color = dtk_style_token_color("accent_color",
							     style->accent);
			float cx = w - 16.0f;
			float cy = h * 0.5f;
			if (order == GTK_SORT_ASCENDING) {
				for (int i = 0; i < 4; i++) {
					float rw = (float)(2 * i + 1);
					dtk_wx_draw_rounded(snapshot, cx - rw * 0.5f,
							    cy - 4.0f + (float)i, rw, 1.0f,
							    0.0f, color);
				}
			} else {
				for (int i = 0; i < 4; i++) {
					float rw = (float)(7 - 2 * i);
					dtk_wx_draw_rounded(snapshot, cx - rw * 0.5f,
							    cy - 4.0f + (float)i, rw, 1.0f,
							    0.0f, color);
				}
			}
		}
	}
}

static gboolean header_pointer_motion(GtkWidget *widget, double x, double y)
{
	(void)x;
	(void)y;
	return gtk_widget_is_sensitive(widget);
}

static gboolean header_pointer_press(GtkWidget *widget, double x, double y)
{
	(void)x;
	(void)y;
	DtkColumnHeaderData *d = header_data(DTK_COLUMN_HEADER(widget));
	if (!d || !d->view || !d->column)
		return FALSE;
	GtkColumnView *view = d->view;
	GtkColumnViewPrivate *priv = cv_priv(view);
	gtk_widget_grab_focus(GTK_WIDGET(view));
	if (!gtk_column_view_column_get_sorter(d->column))
		return TRUE;
	GtkColumnViewColumn *primary =
		gtk_column_view_sorter_get_primary_sort_column(priv->sorter);
	GtkSortType cur = gtk_column_view_sorter_get_primary_sort_order(priv->sorter);
	GtkSortType next = GTK_SORT_ASCENDING;
	if (primary == d->column && cur == GTK_SORT_ASCENDING)
		next = GTK_SORT_DESCENDING;
	gtk_column_view_sort_by_column(view, d->column, next);
	return TRUE;
}

static void header_dispose(GObject *object)
{
	DtkColumnHeaderData *d = header_data(DTK_COLUMN_HEADER(object));
	if (d) {
		if (d->column) {
			g_object_unref(d->column);
			d->column = NULL;
		}
		d->view = NULL;
		d->label = NULL;
	}
	G_OBJECT_CLASS(g_type_class_peek_parent(G_OBJECT_GET_CLASS(object)))->dispose(object);
}

static void header_finalize(GObject *object)
{
	DtkColumnHeaderData *d = header_data(DTK_COLUMN_HEADER(object));
	if (d) {
		/* The data slot owns d through g_object_set_data_full(). */
		g_object_set_data(G_OBJECT(object), "dtk-column-header-data", NULL);
	}
	G_OBJECT_CLASS(g_type_class_peek_parent(G_OBJECT_GET_CLASS(object)))->finalize(object);
}

static void header_class_init(DtkColumnHeaderClass *klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS(klass);
	GtkWidgetClass *widget_class = GTK_WIDGET_CLASS(klass);
	object_class->dispose = header_dispose;
	object_class->finalize = header_finalize;
	widget_class->measure = header_measure;
	widget_class->size_allocate = header_size_allocate;
	widget_class->snapshot = header_snapshot;
	widget_class->pointer_motion = header_pointer_motion;
	widget_class->pointer_press = header_pointer_press;
	gtk_widget_class_set_css_name(widget_class, "columnheader");
}

static void header_init(DtkColumnHeader *self)
{
	DtkColumnHeaderData *d = g_new0(DtkColumnHeaderData, 1);
	g_object_set_data_full(G_OBJECT(self), "dtk-column-header-data", d,
			       (GDestroyNotify)g_free);
	GtkWidget *label = gtk_label_new("");
	gtk_label_set_xalign(GTK_LABEL(label), 0.0f);
	gtk_widget_add_css_class(label, "column-title");
	gtk_widget_set_parent(label, GTK_WIDGET(self));
	d->label = label;
	gtk_widget_add_css_class(GTK_WIDGET(self), "column-title");
}

static GType dtk_column_view_header_get_type(void)
{
	static gsize id;
	if (g_once_init_enter(&id)) {
		GType t = g_type_register_static_simple(
			GTK_TYPE_WIDGET, "DtkColumnHeader", sizeof(DtkColumnHeaderClass),
			(GClassInitFunc)(void (*)(void))header_class_init,
			sizeof(DtkColumnHeader), (GInstanceInitFunc)(void (*)(void))header_init,
			0);
		g_once_init_leave(&id, t);
	}
	return (GType)id;
}

static void header_bar_measure(GtkWidget *widget, GtkOrientation orientation, int for_size,
			       int *minimum, int *natural, int *minimum_baseline,
			       int *natural_baseline)
{
	(void)for_size;
	DtkColumnHeaderBarData *d = header_bar_data(DTK_COLUMN_HEADER_BAR(widget));
	int sum = 0, maxw = 0, maxh = 0;
	if (d && d->cells) {
		for (guint i = 0; i < d->cells->len; i++) {
			GtkWidget *cell = g_ptr_array_index(d->cells, i);
			int mn = 0, nat = 0, mnh = 0, nath = 0;
			gtk_widget_measure(cell, GTK_ORIENTATION_HORIZONTAL, -1, &mn, &nat,
					   NULL, NULL);
			gtk_widget_measure(cell, GTK_ORIENTATION_VERTICAL, -1, &mnh, &nath,
					   NULL, NULL);
			sum += nat;
			if (mn > maxw)
				maxw = mn;
			if (nat > maxh)
				maxh = nat;
			if (nath > maxh)
				maxh = nath;
		}
	}
	if (orientation == GTK_ORIENTATION_HORIZONTAL) {
		*minimum = 0;
		*natural = sum;
	} else {
		*minimum = maxh;
		*natural = maxh;
	}
	if (minimum_baseline)
		*minimum_baseline = -1;
	if (natural_baseline)
		*natural_baseline = -1;
}

static void header_bar_size_allocate(GtkWidget *widget, int width, int height, int baseline)
{
	(void)width;
	(void)baseline;
	DtkColumnHeaderBarData *d = header_bar_data(DTK_COLUMN_HEADER_BAR(widget));
	if (!d || !d->view || !d->cells)
		return;
	GtkColumnViewPrivate *priv = cv_priv(d->view);
	for (guint i = 0; i < d->cells->len; i++) {
		GtkWidget *cell = g_ptr_array_index(d->cells, i);
		if (i >= priv->col_rects->len)
			break;
		DtkColumnRect *rect = &g_array_index(priv->col_rects, DtkColumnRect, i);
		dtk_widget_layout_child(widget, cell, rect->x, 0, rect->w, height, -1);
	}
}

static void header_bar_snapshot(GtkWidget *widget, GtkSnapshot *snapshot)
{
	const DtkStyle *style = dtk_style_get();
	const DtkCssStyle *css = dtk_widget_get_css_style(widget);
	float w = (float)gtk_widget_get_width(widget);
	float h = (float)gtk_widget_get_height(widget);
	if (w <= 0.0f || h <= 0.0f)
		return;
	if (dtk_wx_has_box(css)) {
		dtk_widget_paint_background(widget, snapshot, 0.0f);
	} else {
		guint32 bg = dtk_style_token_color("headerbar_bg_color", style->button_bg);
		dtk_wx_draw_rounded(snapshot, 0.0f, 0.0f, w, h, 0.0f, bg);
	}
	guint32 border = dtk_style_token_color("dtk_row_border", style->button_border);
	dtk_wx_draw_rounded(snapshot, 0.0f, h - 1.0f, w, 1.0f, 0.0f, border);
	dtk_widget_snapshot_children(widget, snapshot);
}

static void header_bar_dispose(GObject *object)
{
	DtkColumnHeaderBarData *d = header_bar_data(DTK_COLUMN_HEADER_BAR(object));
	if (d) {
		if (d->cells) {
			g_ptr_array_unref(d->cells);
			d->cells = NULL;
		}
		d->view = NULL;
	}
	G_OBJECT_CLASS(g_type_class_peek_parent(G_OBJECT_GET_CLASS(object)))->dispose(object);
}

static void header_bar_class_init(DtkColumnHeaderBarClass *klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS(klass);
	GtkWidgetClass *widget_class = GTK_WIDGET_CLASS(klass);
	object_class->dispose = header_bar_dispose;
	widget_class->measure = header_bar_measure;
	widget_class->size_allocate = header_bar_size_allocate;
	widget_class->snapshot = header_bar_snapshot;
	gtk_widget_class_set_css_name(widget_class, "header");
}

static void header_bar_init(DtkColumnHeaderBar *self)
{
	DtkColumnHeaderBarData *d = g_new0(DtkColumnHeaderBarData, 1);
	d->cells = g_ptr_array_new();
	g_object_set_data_full(G_OBJECT(self), "dtk-column-header-bar-data", d,
			       (GDestroyNotify)g_free);
	gtk_widget_add_css_class(GTK_WIDGET(self), "columnview-header");
}

static GType dtk_column_view_header_bar_get_type(void)
{
	static gsize id;
	if (g_once_init_enter(&id)) {
		GType t = g_type_register_static_simple(
			GTK_TYPE_WIDGET, "DtkColumnHeaderBar",
			sizeof(DtkColumnHeaderBarClass),
			(GClassInitFunc)(void (*)(void))header_bar_class_init,
			sizeof(DtkColumnHeaderBar),
			(GInstanceInitFunc)(void (*)(void))header_bar_init, 0);
		g_once_init_leave(&id, t);
	}
	return (GType)id;
}

/* ------------------------------------------------------------------ */
/* Column rows                                                         */
/* ------------------------------------------------------------------ */

typedef struct {
	GtkWidget parent_instance;
	GtkColumnView *view; /* borrowed */
	GPtrArray *cells; /* ColCell* (owned) */
} DtkColumnRow;

typedef struct {
	GtkWidgetClass parent_class;
} DtkColumnRowClass;

typedef struct {
	DtkListCell *cell; /* borrowed child widget */
	GtkListItemFactory *factory; /* owned ref */
} ColCell;

#define DTK_TYPE_COLUMN_ROW (dtk_column_row_get_type())
#define DTK_COLUMN_ROW(o) ((DtkColumnRow *)(o))

static void col_cell_free(gpointer data)
{
	ColCell *cc = data;
	if (!cc)
		return;
	if (cc->factory)
		g_object_unref(cc->factory);
	g_free(cc);
}

static void column_row_measure(GtkWidget *widget, GtkOrientation orientation, int for_size,
			       int *minimum, int *natural, int *minimum_baseline,
			       int *natural_baseline)
{
	(void)for_size;
	DtkColumnRow *self = DTK_COLUMN_ROW(widget);
	int total = 0, maxh = 0;
	if (self->cells && self->view) {
		GtkColumnViewPrivate *priv = cv_priv(self->view);
		for (guint i = 0; i < self->cells->len; i++) {
			ColCell *cc = g_ptr_array_index(self->cells, i);
			if (!cc || !cc->cell)
				continue;
			int cw = 0;
			if (i < priv->col_rects->len)
				cw = g_array_index(priv->col_rects, DtkColumnRect, i).w;
			int mn = 0, nat = 0;
			if (orientation == GTK_ORIENTATION_HORIZONTAL) {
				gtk_widget_measure(GTK_WIDGET(cc->cell), orientation, -1, &mn,
						   &nat, NULL, NULL);
				total += nat;
			} else {
				gtk_widget_measure(GTK_WIDGET(cc->cell), orientation, cw,
						   &mn, &nat, NULL, NULL);
				if (nat > maxh)
					maxh = nat;
				if (mn > maxh)
					maxh = mn;
			}
		}
	}
	if (orientation == GTK_ORIENTATION_HORIZONTAL) {
		*minimum = total;
		*natural = total;
	} else {
		*minimum = maxh;
		*natural = maxh;
	}
	if (minimum_baseline)
		*minimum_baseline = -1;
	if (natural_baseline)
		*natural_baseline = -1;
}

static void column_row_size_allocate(GtkWidget *widget, int width, int height, int baseline)
{
	(void)width;
	(void)baseline;
	DtkColumnRow *self = DTK_COLUMN_ROW(widget);
	if (!self->cells || !self->view)
		return;
	GtkColumnViewPrivate *priv = cv_priv(self->view);
	for (guint i = 0; i < self->cells->len; i++) {
		ColCell *cc = g_ptr_array_index(self->cells, i);
		if (!cc || !cc->cell || i >= priv->col_rects->len)
			continue;
		DtkColumnRect *rect = &g_array_index(priv->col_rects, DtkColumnRect, i);
		dtk_widget_layout_child(widget, GTK_WIDGET(cc->cell), rect->x, 0, rect->w,
					height, -1);
	}
}

static void column_row_snapshot(GtkWidget *widget, GtkSnapshot *snapshot)
{
	dtk_widget_snapshot_children(widget, snapshot);
}

static void column_row_dispose(GObject *object)
{
	DtkColumnRow *self = DTK_COLUMN_ROW(object);
	if (self->cells) {
		g_ptr_array_unref(self->cells);
		self->cells = NULL;
	}
	self->view = NULL;
	G_OBJECT_CLASS(g_type_class_peek_parent(G_OBJECT_GET_CLASS(object)))->dispose(object);
}

static void column_row_class_init(DtkColumnRowClass *klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS(klass);
	GtkWidgetClass *widget_class = GTK_WIDGET_CLASS(klass);
	object_class->dispose = column_row_dispose;
	widget_class->measure = column_row_measure;
	widget_class->size_allocate = column_row_size_allocate;
	widget_class->snapshot = column_row_snapshot;
	gtk_widget_class_set_css_name(widget_class, "columnrow");
}

static void column_row_init(DtkColumnRow *self)
{
	self->view = NULL;
	self->cells = g_ptr_array_new_with_free_func(col_cell_free);
	gtk_widget_add_css_class(GTK_WIDGET(self), "columnrow");
}

static GType dtk_column_row_get_type(void)
{
	static gsize id;
	if (g_once_init_enter(&id)) {
		GType t = g_type_register_static_simple(
			GTK_TYPE_WIDGET, "DtkColumnRow", sizeof(DtkColumnRowClass),
			(GClassInitFunc)(void (*)(void))column_row_class_init,
			sizeof(DtkColumnRow),
			(GInstanceInitFunc)(void (*)(void))column_row_init, 0);
		g_once_init_leave(&id, t);
	}
	return (GType)id;
}

/* ------------------------------------------------------------------ */
/* Geometry helpers                                                    */
/* ------------------------------------------------------------------ */

static guint cv_visible_count_from_store(GtkColumnView *self)
{
	GtkColumnViewPrivate *priv = cv_priv(self);
	guint n = g_list_model_get_n_items(G_LIST_MODEL(priv->columns));
	guint count = 0;
	for (guint i = 0; i < n; i++) {
		gpointer item = g_list_model_get_item(G_LIST_MODEL(priv->columns), i);
		GtkColumnViewColumn *col = item ? GTK_COLUMN_VIEW_COLUMN(item) : NULL;
		if (col && gtk_column_view_column_get_visible(col))
			count++;
		if (item)
			g_object_unref(item);
	}
	return count;
}

static int column_base_width(GtkColumnView *self, GtkColumnViewColumn *col)
{
	int fixed = gtk_column_view_column_get_fixed_width(col);
	if (fixed >= 0)
		return fixed;
	const char *title = gtk_column_view_column_get_title(col);
	int tw = 0, th = 0;
	if (title && *title)
		dtk_widget_measure_text(GTK_WIDGET(self), title, &tw, &th);
	int w = tw + 36;
	int mw = dtk_column_view_column_get_measured_width(col) + 16;
	if (mw > w)
		w = mw;
	if (w < 48)
		w = 48;
	return w;
}

/* Minimum width for an expandable column: its header must still fit, but
 * measured cell content is allowed to ellipsize when the viewport is narrow. */
static int column_min_width(GtkColumnView *self, GtkColumnViewColumn *col, int base)
{
	int fixed = gtk_column_view_column_get_fixed_width(col);
	if (fixed >= 0)
		return base;
	if (!gtk_column_view_column_get_expand(col))
		return base;
	const char *title = gtk_column_view_column_get_title(col);
	int tw = 0, th = 0;
	if (title && *title)
		dtk_widget_measure_text(GTK_WIDGET(self), title, &tw, &th);
	int min = tw + 36;
	if (min < 48)
		min = 48;
	if (min > base)
		min = base;
	return min;
}

static int cv_sum_widths(GtkColumnView *self, gboolean minimum, int *expand_count)
{
	GtkColumnViewPrivate *priv = cv_priv(self);
	guint n = g_list_model_get_n_items(G_LIST_MODEL(priv->columns));
	int sum = 0;
	int expand = 0;
	for (guint i = 0; i < n; i++) {
		gpointer item = g_list_model_get_item(G_LIST_MODEL(priv->columns), i);
		GtkColumnViewColumn *col = item ? GTK_COLUMN_VIEW_COLUMN(item) : NULL;
		if (col && gtk_column_view_column_get_visible(col)) {
			int bw = column_base_width(self, col);
			sum += minimum ? column_min_width(self, col, bw) : bw;
			if (gtk_column_view_column_get_expand(col))
				expand++;
		}
		if (item)
			g_object_unref(item);
	}
	if (expand_count)
		*expand_count = expand;
	return sum;
}

static gboolean cv_compute_geometry(GtkColumnView *self, int available_width)
{
	GtkColumnViewPrivate *priv = cv_priv(self);
	guint n = g_list_model_get_n_items(G_LIST_MODEL(priv->columns));
	GPtrArray *new_vis = g_ptr_array_new();
	GArray *new_rects = g_array_new(FALSE, FALSE, sizeof(DtkColumnRect));
	GArray *base_widths = g_array_new(FALSE, FALSE, sizeof(int));
	GArray *min_widths = g_array_new(FALSE, FALSE, sizeof(int));
	GArray *expand_flags = g_array_new(FALSE, FALSE, sizeof(gboolean));
	int sum = 0;
	int expand_count = 0;
	int shrink_base = 0;
	int shrink_min = 0;
	for (guint i = 0; i < n; i++) {
		gpointer item = g_list_model_get_item(G_LIST_MODEL(priv->columns), i);
		GtkColumnViewColumn *col = item ? GTK_COLUMN_VIEW_COLUMN(item) : NULL;
		if (col && gtk_column_view_column_get_visible(col)) {
			int bw = column_base_width(self, col);
			int mw = column_min_width(self, col, bw);
			gboolean expand = gtk_column_view_column_get_expand(col);
			gboolean shrinkable = expand &&
					      gtk_column_view_column_get_fixed_width(col) < 0;
			g_ptr_array_add(new_vis, col);
			g_array_append_val(base_widths, bw);
			g_array_append_val(min_widths, mw);
			g_array_append_val(expand_flags, expand);
			sum += bw;
			if (expand)
				expand_count++;
			if (shrinkable) {
				shrink_base += bw;
				shrink_min += mw;
			}
		}
		if (item)
			g_object_unref(item);
	}

	gboolean shrinkable = shrink_base > shrink_min;
	int other_total = sum - shrink_base;
	int target_shrink = available_width - other_total;
	if (target_shrink < shrink_min)
		target_shrink = shrink_min;
	if (target_shrink > shrink_base)
		target_shrink = shrink_base;
	if (available_width >= sum)
		target_shrink = shrink_base;
	GArray *widths = g_array_new(FALSE, FALSE, sizeof(int));
	g_array_set_size(widths, new_vis->len);

	if (available_width >= sum) {
		/* Enough room: give each expandable column an equal share of the
		 * extra width. */
		int extra = available_width - sum;
		int per_expand = expand_count > 0 ? extra / expand_count : 0;
		int rem = expand_count > 0 ? extra % expand_count : 0;
		int exp_idx = 0;
		for (guint j = 0; j < new_vis->len; j++) {
			GtkColumnViewColumn *col = g_ptr_array_index(new_vis, j);
			int w = g_array_index(base_widths, int, j);
			if (gtk_column_view_column_get_expand(col)) {
				w += per_expand;
				if (exp_idx < rem)
					w++;
				exp_idx++;
			}
			g_array_index(widths, int, j) = w;
		}
	} else {
		/* Narrow viewport: shrink flexible expand columns towards their
		 * header/content minimum while keeping fixed columns intact. */
		int cap_total = shrink_base - shrink_min;
		int extra_over_min = target_shrink - shrink_min;
		double scale = cap_total > 0 ?
			(double)extra_over_min / (double)cap_total : 0.0;
		int used = 0;
		for (guint j = 0; j < new_vis->len; j++) {
			GtkColumnViewColumn *col = g_ptr_array_index(new_vis, j);
			int bw = g_array_index(base_widths, int, j);
			int mw = g_array_index(min_widths, int, j);
			gboolean expand = g_array_index(expand_flags, gboolean, j);
			gboolean can_shrink = expand && shrinkable &&
				gtk_column_view_column_get_fixed_width(col) < 0;
			int w = bw;
			if (can_shrink) {
				int cap = bw - mw;
				int add = cap_total > 0 ?
					(int)floor(scale * (double)cap + 1e-9) : 0;
				if (add > cap)
					add = cap;
				if (add < 0)
					add = 0;
				w = mw + add;
				used += w;
			}
			g_array_index(widths, int, j) = w;
		}
		int leftover = target_shrink - used;
		while (leftover > 0) {
			gboolean progressed = FALSE;
			for (guint j = 0; j < new_vis->len && leftover > 0; j++) {
				GtkColumnViewColumn *col = g_ptr_array_index(new_vis, j);
				gboolean expand = g_array_index(expand_flags, gboolean, j);
				int bw = g_array_index(base_widths, int, j);
				int mw = g_array_index(min_widths, int, j);
				int *w = &g_array_index(widths, int, j);
				if (expand && shrinkable &&
				    gtk_column_view_column_get_fixed_width(col) < 0 &&
				    *w < bw && *w >= mw) {
					(*w)++;
					leftover--;
					progressed = TRUE;
				}
			}
			if (!progressed)
				break;
		}
	}

	int x = 0;
	for (guint j = 0; j < new_vis->len; j++) {
		GtkColumnViewColumn *col = g_ptr_array_index(new_vis, j);
		int w = g_array_index(widths, int, j);
		DtkColumnRect rect = { col, x, w };
		g_array_append_val(new_rects, rect);
		x += w;
	}
	g_array_unref(widths);
	g_array_unref(expand_flags);
	g_array_unref(min_widths);
	g_array_unref(base_widths);

	gboolean changed = FALSE;
	if (!priv->col_rects || !priv->visible_columns) {
		changed = TRUE;
	} else if (priv->col_rects->len != new_rects->len ||
		   priv->visible_columns->len != new_vis->len) {
		changed = TRUE;
	} else {
		for (guint i = 0; i < new_rects->len; i++) {
			DtkColumnRect *a = &g_array_index(priv->col_rects, DtkColumnRect, i);
			DtkColumnRect *b = &g_array_index(new_rects, DtkColumnRect, i);
			if (a->column != b->column || a->x != b->x || a->w != b->w) {
				changed = TRUE;
				break;
			}
		}
	}
	if (priv->visible_columns)
		g_ptr_array_unref(priv->visible_columns);
	if (priv->col_rects)
		g_array_unref(priv->col_rects);
	priv->visible_columns = new_vis;
	priv->col_rects = new_rects;
	return changed;
}

/* ------------------------------------------------------------------ */
/* Header sync                                                         */
/* ------------------------------------------------------------------ */

static void header_bar_sync(GtkColumnView *self)
{
	GtkColumnViewPrivate *priv = cv_priv(self);
	if (!priv->header_bar)
		return;
	DtkColumnHeaderBar *bar = DTK_COLUMN_HEADER_BAR(priv->header_bar);
	DtkColumnHeaderBarData *bd = header_bar_data(bar);
	if (!bd)
		return;
	for (guint i = 0; i < bd->cells->len; i++) {
		GtkWidget *cell = g_ptr_array_index(bd->cells, i);
		if (gtk_widget_get_parent(cell) == GTK_WIDGET(bar))
			gtk_widget_unparent(cell);
		else if (cell)
			g_object_unref(cell);
	}
	g_ptr_array_set_size(bd->cells, 0);
	guint n = g_list_model_get_n_items(G_LIST_MODEL(priv->columns));
	for (guint i = 0; i < n; i++) {
		gpointer item = g_list_model_get_item(G_LIST_MODEL(priv->columns), i);
		GtkColumnViewColumn *col = item ? GTK_COLUMN_VIEW_COLUMN(item) : NULL;
		if (col && gtk_column_view_column_get_visible(col)) {
			DtkColumnHeader *cell = g_object_new(DTK_TYPE_COLUMN_HEADER, NULL);
			DtkColumnHeaderData *d = header_data(cell);
			d->view = self;
			d->column = g_object_ref(col);
			gtk_label_set_text(GTK_LABEL(d->label),
					   gtk_column_view_column_get_title(col) ?
						   gtk_column_view_column_get_title(col) : "");
			gtk_widget_set_parent(GTK_WIDGET(cell), GTK_WIDGET(bar));
			if (gtk_widget_get_realized(GTK_WIDGET(bar))) {
				if (!gtk_widget_get_realized(GTK_WIDGET(cell)))
					gtk_widget_realize(GTK_WIDGET(cell));
				if (gtk_widget_get_mapped(GTK_WIDGET(bar)) &&
				    !gtk_widget_get_mapped(GTK_WIDGET(cell)))
					gtk_widget_map(GTK_WIDGET(cell));
			}
			g_ptr_array_add(bd->cells, cell);
		}
		if (item)
			g_object_unref(item);
	}
	gtk_widget_queue_resize(priv->header_bar);
	gtk_widget_queue_draw(priv->header_bar);
}

static void columns_sync_header_and_rows(GtkColumnView *self)
{
	GtkColumnViewPrivate *priv = cv_priv(self);
	if (priv->columns_dirty)
		return;
	priv->columns_dirty = TRUE;
	header_bar_sync(self);
	dtk_list_base_rebuild_rows(DTK_LIST_BASE(self));
	priv->columns_dirty = FALSE;
}

static void cv_columns_changed(GListModel *model, guint position, guint removed, guint added,
			       gpointer data)
{
	(void)model;
	(void)position;
	(void)removed;
	(void)added;
	GtkColumnView *self = GTK_COLUMN_VIEW(data);
	columns_sync_header_and_rows(self);
}

/* ------------------------------------------------------------------ */
/* Hooks                                                               */
/* ------------------------------------------------------------------ */

static GtkWidget *cv_row_create_content(DtkListBase *base, DtkListRow *row)
{
	GtkColumnView *self = GTK_COLUMN_VIEW(base);
	GtkColumnViewPrivate *priv = cv_priv(self);
	gtk_widget_add_css_class(GTK_WIDGET(row), "columnview-row");
	DtkColumnRow *crow = g_object_new(DTK_TYPE_COLUMN_ROW, NULL);
	crow->view = self;
	gtk_widget_set_parent(GTK_WIDGET(crow), GTK_WIDGET(row));
	row->content = GTK_WIDGET(crow);
	if (priv->visible_columns) {
		for (guint i = 0; i < priv->visible_columns->len; i++) {
			GtkColumnViewColumn *col =
				g_ptr_array_index(priv->visible_columns, i);
			GtkListItemFactory *factory =
				dtk_column_view_column_get_factory_internal(col);
			GtkListItem *listitem =
				g_object_new(GTK_TYPE_LIST_ITEM, NULL);
			GtkWidget *cell = dtk_list_cell_new(listitem);
			gtk_widget_set_parent(cell, GTK_WIDGET(crow));
			dtk_list_item_set_parent_widget(listitem, cell);
			ColCell *cc = g_new0(ColCell, 1);
			cc->cell = (DtkListCell *)cell;
			cc->factory = factory ? g_object_ref(factory) : NULL;
			g_ptr_array_add(crow->cells, cc);
			if (factory)
				dtk_list_item_factory_setup(factory, G_OBJECT(listitem));
			g_object_unref(listitem);
		}
	}
	return GTK_WIDGET(crow);
}

static void cv_row_bind(DtkListBase *base, DtkListRow *row, guint position, gpointer item)
{
	(void)base;
	DtkColumnRow *crow = row->content ? DTK_COLUMN_ROW(row->content) : NULL;
	if (!crow || !crow->cells)
		return;
	for (guint i = 0; i < crow->cells->len; i++) {
		ColCell *cc = g_ptr_array_index(crow->cells, i);
		GtkListItem *listitem =
			cc && cc->cell ? dtk_list_cell_get_listitem(cc->cell) : NULL;
		if (!listitem)
			continue;
		dtk_list_item_reset_flags_internal(listitem);
		dtk_list_item_set_item_internal(listitem, item);
		dtk_list_item_set_position_internal(listitem, position);
		if (cc->factory)
			dtk_list_item_factory_bind(cc->factory, G_OBJECT(listitem));
	}
	/* Update measured natural widths of columns from bound cells. */
	if (crow->view) {
		GtkColumnViewPrivate *priv = cv_priv(crow->view);
		gboolean widths_changed = FALSE;
		for (guint i = 0; i < crow->cells->len; i++) {
			ColCell *cc = g_ptr_array_index(crow->cells, i);
			if (!cc || !cc->cell || !priv->visible_columns ||
			    i >= priv->visible_columns->len)
				continue;
			GtkListItem *listitem = dtk_list_cell_get_listitem(cc->cell);
			GtkWidget *child = listitem ? gtk_list_item_get_child(listitem) :
						      NULL;
			if (!child || !gtk_widget_should_layout(child))
				continue;
			int mn = 0, nat = 0;
			gtk_widget_measure(child, GTK_ORIENTATION_HORIZONTAL, -1, &mn, &nat,
					   NULL, NULL);
			if (nat < 0)
				nat = 0;
			GtkColumnViewColumn *col =
				g_ptr_array_index(priv->visible_columns, i);
			if (nat > dtk_column_view_column_get_measured_width(col)) {
				dtk_column_view_column_set_measured_width(col, nat);
				widths_changed = TRUE;
			}
		}
		if (widths_changed)
			dtk_list_base_request_relayout(base);
	}
}

static void cv_row_unbind(DtkListBase *base, DtkListRow *row)
{
	(void)base;
	DtkColumnRow *crow = row->content ? DTK_COLUMN_ROW(row->content) : NULL;
	if (!crow || !crow->cells)
		return;
	for (guint i = 0; i < crow->cells->len; i++) {
		ColCell *cc = g_ptr_array_index(crow->cells, i);
		GtkListItem *listitem =
			cc && cc->cell ? dtk_list_cell_get_listitem(cc->cell) : NULL;
		if (!listitem)
			continue;
		if (cc->factory)
			dtk_list_item_factory_unbind(cc->factory, G_OBJECT(listitem));
		dtk_list_item_set_item_internal(listitem, NULL);
		dtk_list_item_set_position_internal(listitem, GTK_INVALID_LIST_POSITION);
		dtk_list_item_set_selected_internal(listitem, FALSE);
	}
}

static void cv_row_teardown(DtkListBase *base, DtkListRow *row)
{
	(void)base;
	DtkColumnRow *crow = row->content ? DTK_COLUMN_ROW(row->content) : NULL;
	if (!crow || !crow->cells)
		return;
	for (guint i = 0; i < crow->cells->len; i++) {
		ColCell *cc = g_ptr_array_index(crow->cells, i);
		if (!cc || !cc->cell)
			continue;
		GtkListItem *listitem = dtk_list_cell_get_listitem(cc->cell);
		if (listitem) {
			if (cc->factory)
				dtk_list_item_factory_teardown(cc->factory, G_OBJECT(listitem));
			gtk_list_item_set_child(listitem, NULL);
			dtk_list_cell_set_listitem(cc->cell, NULL);
		}
		cc->cell = NULL;
	}
	g_ptr_array_set_size(crow->cells, 0);
}

static void cv_row_set_selected(DtkListBase *base, DtkListRow *row, gboolean selected)
{
	(void)base;
	DtkColumnRow *crow = row->content ? DTK_COLUMN_ROW(row->content) : NULL;
	if (!crow || !crow->cells)
		return;
	for (guint i = 0; i < crow->cells->len; i++) {
		ColCell *cc = g_ptr_array_index(crow->cells, i);
		if (!cc || !cc->cell)
			continue;
		GtkListItem *listitem = dtk_list_cell_get_listitem(cc->cell);
		if (listitem)
			dtk_list_item_set_selected_internal(listitem, selected);
	}
}

static void cv_row_query_flags(DtkListBase *base, DtkListRow *row)
{
	(void)base;
	row->selectable = TRUE;
	row->activatable = TRUE;
	row->focusable = TRUE;
}

static void cv_update_geometry(DtkListBase *base, int content_width, int viewport_width)
{
	(void)viewport_width;
	GtkColumnView *self = GTK_COLUMN_VIEW(base);
	GtkColumnViewPrivate *priv = cv_priv(self);
	if (cv_compute_geometry(self, content_width)) {
		if (priv->header_bar)
			gtk_widget_queue_resize(priv->header_bar);
	}
}

static int cv_get_header_height(DtkListBase *base)
{
	GtkColumnView *self = GTK_COLUMN_VIEW(base);
	if (cv_visible_count_from_store(self) == 0)
		return 0;
	return cv_header_height(self);
}

static int cv_get_min_width(DtkListBase *base)
{
	return cv_sum_widths(GTK_COLUMN_VIEW(base), TRUE, NULL);
}

static int cv_get_nat_width(DtkListBase *base)
{
	return cv_sum_widths(GTK_COLUMN_VIEW(base), FALSE, NULL);
}

static void cv_snapshot_extra(DtkListBase *base, GtkSnapshot *snapshot, int x, int y, int w,
			      int h)
{
	(void)x;
	(void)w;
	GtkColumnView *self = GTK_COLUMN_VIEW(base);
	GtkColumnViewPrivate *priv = cv_priv(self);
	if (!priv->show_column_separators || !priv->col_rects)
		return;
	const DtkStyle *style = dtk_style_get();
	guint32 line = dtk_style_token_color("dtk_row_border", style->button_border);
	for (guint i = 1; i < priv->col_rects->len; i++) {
		DtkColumnRect *rect = &g_array_index(priv->col_rects, DtkColumnRect, i);
		dtk_wx_draw_rounded(snapshot, (float)rect->x, (float)y, 1.0f, (float)h,
				    0.0f, line);
	}
}

static gboolean cv_key_extra(DtkListBase *base, guint keyval, GdkModifierType modifiers)
{
	(void)modifiers;
	GtkColumnView *self = GTK_COLUMN_VIEW(base);
	GtkColumnViewPrivate *priv = cv_priv(self);
	if (!priv->col_rects || priv->col_rects->len == 0)
		return FALSE;
	if (keyval == GDK_KEY_Left || keyval == GDK_KEY_Right) {
		/* Horizontal scrolling in scrolled windows already handles arrows when
		 * policy allows; return FALSE so the parent handler can act. */
		return FALSE;
	}
	return FALSE;
}

static const DtkListBaseHooks column_view_hooks = {
	.row_create_content = cv_row_create_content,
	.row_bind = cv_row_bind,
	.row_unbind = cv_row_unbind,
	.row_teardown = cv_row_teardown,
	.row_query_flags = cv_row_query_flags,
	.row_set_selected = cv_row_set_selected,
	.update_geometry = cv_update_geometry,
	.get_header_height = cv_get_header_height,
	.get_min_width = cv_get_min_width,
	.get_nat_width = cv_get_nat_width,
	.snapshot_extra = cv_snapshot_extra,
	.key_extra = cv_key_extra,
};

/* ------------------------------------------------------------------ */
/* Column changes                                                      */
/* ------------------------------------------------------------------ */

void dtk_column_view_column_changed(GtkColumnViewColumn *column, int change_kind)
{
	if (!column)
		return;
	GtkColumnView *self = gtk_column_view_column_get_column_view(column);
	if (!self)
		return;
	GtkColumnViewPrivate *priv = cv_priv(self);
	if (change_kind == 0) {
		dtk_column_view_sorter_column_changed(priv->sorter, column);
		if (priv->header_bar)
			gtk_widget_queue_draw(priv->header_bar);
	} else if (change_kind == 1) {
		header_bar_sync(self);
		dtk_list_base_request_relayout(DTK_LIST_BASE(self));
	} else {
		columns_sync_header_and_rows(self);
	}
}

/* ------------------------------------------------------------------ */
/* Public API                                                          */
/* ------------------------------------------------------------------ */

GtkWidget *gtk_column_view_new(GtkSelectionModel *model)
{
	GtkColumnView *self = g_object_new(GTK_TYPE_COLUMN_VIEW, NULL);
	gtk_column_view_set_model(self, model);
	if (model)
		g_object_unref(model);
	return GTK_WIDGET(self);
}

GListModel *gtk_column_view_get_columns(GtkColumnView *self)
{
	g_return_val_if_fail(GTK_IS_COLUMN_VIEW(self), NULL);
	return G_LIST_MODEL(cv_priv(self)->columns);
}

void gtk_column_view_append_column(GtkColumnView *self, GtkColumnViewColumn *column)
{
	g_return_if_fail(GTK_IS_COLUMN_VIEW(self));
	g_return_if_fail(GTK_IS_COLUMN_VIEW_COLUMN(column));
	GtkColumnViewPrivate *priv = cv_priv(self);
	guint n = g_list_model_get_n_items(G_LIST_MODEL(priv->columns));
	if (gtk_column_view_column_get_column_view(column) != NULL) {
		return;
	}
	dtk_column_view_column_set_view_internal(column, self);
	g_list_store_append(priv->columns, column);
	(void)n;
}

void gtk_column_view_insert_column(GtkColumnView *self, guint position,
				   GtkColumnViewColumn *column)
{
	g_return_if_fail(GTK_IS_COLUMN_VIEW(self));
	g_return_if_fail(GTK_IS_COLUMN_VIEW_COLUMN(column));
	GtkColumnViewPrivate *priv = cv_priv(self);
	if (gtk_column_view_column_get_column_view(column) != NULL)
		return;
	guint n = g_list_model_get_n_items(G_LIST_MODEL(priv->columns));
	if (position > n)
		position = n;
	dtk_column_view_column_set_view_internal(column, self);
	g_list_store_insert(priv->columns, position, column);
}

void gtk_column_view_remove_column(GtkColumnView *self, GtkColumnViewColumn *column)
{
	g_return_if_fail(GTK_IS_COLUMN_VIEW(self));
	if (!column)
		return;
	GtkColumnViewPrivate *priv = cv_priv(self);
	guint pos = 0;
	if (!g_list_store_find(priv->columns, column, &pos))
		return;
	if (gtk_column_view_sorter_get_primary_sort_column(priv->sorter) == column)
		dtk_column_view_sorter_set_primary(priv->sorter, NULL, GTK_SORT_ASCENDING);
	g_object_ref(column);
	g_list_store_remove(priv->columns, pos);
	dtk_column_view_column_set_view_internal(column, NULL);
	g_object_unref(column);
}

GtkSelectionModel *gtk_column_view_get_model(GtkColumnView *self)
{
	g_return_val_if_fail(GTK_IS_COLUMN_VIEW(self), NULL);
	return dtk_list_base_get_model_internal(DTK_LIST_BASE(self));
}

void gtk_column_view_set_model(GtkColumnView *self, GtkSelectionModel *model)
{
	g_return_if_fail(GTK_IS_COLUMN_VIEW(self));
	if (dtk_list_base_get_model_internal(DTK_LIST_BASE(self)) == model) {
		g_object_notify_by_pspec(G_OBJECT(self), cv_props[PROP_CV_MODEL]);
		return;
	}
	dtk_list_base_set_model_internal(DTK_LIST_BASE(self), model);
	g_object_notify_by_pspec(G_OBJECT(self), cv_props[PROP_CV_MODEL]);
}

gboolean gtk_column_view_get_show_row_separators(GtkColumnView *self)
{
	g_return_val_if_fail(GTK_IS_COLUMN_VIEW(self), FALSE);
	return cv_priv(self)->show_row_separators;
}

void gtk_column_view_set_show_row_separators(GtkColumnView *self, gboolean show_row_separators)
{
	g_return_if_fail(GTK_IS_COLUMN_VIEW(self));
	show_row_separators = show_row_separators != FALSE;
	GtkColumnViewPrivate *priv = cv_priv(self);
	if (priv->show_row_separators == show_row_separators)
		return;
	priv->show_row_separators = show_row_separators;
	dtk_list_base_set_show_separators_internal(DTK_LIST_BASE(self), show_row_separators);
	g_object_notify_by_pspec(G_OBJECT(self), cv_props[PROP_CV_SHOW_ROW_SEPARATORS]);
}

gboolean gtk_column_view_get_show_column_separators(GtkColumnView *self)
{
	g_return_val_if_fail(GTK_IS_COLUMN_VIEW(self), FALSE);
	return cv_priv(self)->show_column_separators;
}

void gtk_column_view_set_show_column_separators(GtkColumnView *self,
						gboolean show_column_separators)
{
	g_return_if_fail(GTK_IS_COLUMN_VIEW(self));
	show_column_separators = show_column_separators != FALSE;
	GtkColumnViewPrivate *priv = cv_priv(self);
	if (priv->show_column_separators == show_column_separators)
		return;
	priv->show_column_separators = show_column_separators;
	if (show_column_separators)
		gtk_widget_add_css_class(GTK_WIDGET(self), "column-separators");
	else
		gtk_widget_remove_css_class(GTK_WIDGET(self), "column-separators");
	g_object_notify_by_pspec(G_OBJECT(self), cv_props[PROP_CV_SHOW_COLUMN_SEPARATORS]);
	gtk_widget_queue_draw(GTK_WIDGET(self));
}

GtkSorter *gtk_column_view_get_sorter(GtkColumnView *self)
{
	g_return_val_if_fail(GTK_IS_COLUMN_VIEW(self), NULL);
	return GTK_SORTER(cv_priv(self)->sorter);
}

void gtk_column_view_sort_by_column(GtkColumnView *self, GtkColumnViewColumn *column,
				    GtkSortType direction)
{
	g_return_if_fail(GTK_IS_COLUMN_VIEW(self));
	GtkColumnViewPrivate *priv = cv_priv(self);
	dtk_column_view_sorter_set_primary(priv->sorter, column, direction);
	if (priv->header_bar)
		gtk_widget_queue_draw(priv->header_bar);
}

void gtk_column_view_set_single_click_activate(GtkColumnView *self,
					       gboolean single_click_activate)
{
	g_return_if_fail(GTK_IS_COLUMN_VIEW(self));
	single_click_activate = single_click_activate != FALSE;
	GtkColumnViewPrivate *priv = cv_priv(self);
	if (priv->single_click_activate == single_click_activate)
		return;
	priv->single_click_activate = single_click_activate;
	dtk_list_base_set_single_click_internal(DTK_LIST_BASE(self), single_click_activate);
	g_object_notify_by_pspec(G_OBJECT(self), cv_props[PROP_CV_SINGLE_CLICK_ACTIVATE]);
}

gboolean gtk_column_view_get_single_click_activate(GtkColumnView *self)
{
	g_return_val_if_fail(GTK_IS_COLUMN_VIEW(self), FALSE);
	return cv_priv(self)->single_click_activate;
}

void gtk_column_view_set_reorderable(GtkColumnView *self, gboolean reorderable)
{
	g_return_if_fail(GTK_IS_COLUMN_VIEW(self));
	reorderable = reorderable != FALSE;
	GtkColumnViewPrivate *priv = cv_priv(self);
	if (priv->reorderable == reorderable)
		return;
	priv->reorderable = reorderable;
	g_object_notify_by_pspec(G_OBJECT(self), cv_props[PROP_CV_REORDERABLE]);
}

gboolean gtk_column_view_get_reorderable(GtkColumnView *self)
{
	g_return_val_if_fail(GTK_IS_COLUMN_VIEW(self), TRUE);
	return cv_priv(self)->reorderable;
}

void gtk_column_view_set_enable_rubberband(GtkColumnView *self, gboolean enable_rubberband)
{
	g_return_if_fail(GTK_IS_COLUMN_VIEW(self));
	enable_rubberband = enable_rubberband != FALSE;
	GtkColumnViewPrivate *priv = cv_priv(self);
	if (priv->enable_rubberband == enable_rubberband)
		return;
	priv->enable_rubberband = enable_rubberband;
	g_object_notify_by_pspec(G_OBJECT(self), cv_props[PROP_CV_ENABLE_RUBBERBAND]);
}

gboolean gtk_column_view_get_enable_rubberband(GtkColumnView *self)
{
	g_return_val_if_fail(GTK_IS_COLUMN_VIEW(self), FALSE);
	return cv_priv(self)->enable_rubberband;
}

void gtk_column_view_set_tab_behavior(GtkColumnView *self, GtkListTabBehavior tab_behavior)
{
	g_return_if_fail(GTK_IS_COLUMN_VIEW(self));
	GtkColumnViewPrivate *priv = cv_priv(self);
	if (priv->tab_behavior_value == tab_behavior)
		return;
	priv->tab_behavior_value = tab_behavior;
	g_object_notify_by_pspec(G_OBJECT(self), cv_props[PROP_CV_TAB_BEHAVIOR]);
}

GtkListTabBehavior gtk_column_view_get_tab_behavior(GtkColumnView *self)
{
	g_return_val_if_fail(GTK_IS_COLUMN_VIEW(self), GTK_LIST_TAB_ALL);
	return cv_priv(self)->tab_behavior_value;
}

void gtk_column_view_set_row_factory(GtkColumnView *self, GtkListItemFactory *factory)
{
	g_return_if_fail(GTK_IS_COLUMN_VIEW(self));
	GtkColumnViewPrivate *priv = cv_priv(self);
	if (priv->row_factory == factory)
		return;
	if (priv->row_factory)
		g_object_unref(priv->row_factory);
	priv->row_factory = factory ? g_object_ref(factory) : NULL;
	g_object_notify_by_pspec(G_OBJECT(self), cv_props[PROP_CV_ROW_FACTORY]);
}

GtkListItemFactory *gtk_column_view_get_row_factory(GtkColumnView *self)
{
	g_return_val_if_fail(GTK_IS_COLUMN_VIEW(self), NULL);
	return cv_priv(self)->row_factory;
}

void gtk_column_view_set_header_factory(GtkColumnView *self, GtkListItemFactory *factory)
{
	g_return_if_fail(GTK_IS_COLUMN_VIEW(self));
	GtkColumnViewPrivate *priv = cv_priv(self);
	if (priv->header_factory == factory)
		return;
	if (priv->header_factory)
		g_object_unref(priv->header_factory);
	priv->header_factory = factory ? g_object_ref(factory) : NULL;
	g_object_notify_by_pspec(G_OBJECT(self), cv_props[PROP_CV_HEADER_FACTORY]);
}

GtkListItemFactory *gtk_column_view_get_header_factory(GtkColumnView *self)
{
	g_return_val_if_fail(GTK_IS_COLUMN_VIEW(self), NULL);
	return cv_priv(self)->header_factory;
}

void gtk_column_view_scroll_to(GtkColumnView *self, guint pos, GtkColumnViewColumn *column,
			       GtkListScrollFlags flags, GtkScrollInfo *scroll)
{
	g_return_if_fail(GTK_IS_COLUMN_VIEW(self));
	dtk_list_base_scroll_to_internal(DTK_LIST_BASE(self), pos, flags, scroll);
	if (!column)
		return;
	GtkColumnViewPrivate *priv = cv_priv(self);
	if (!priv->col_rects)
		return;
	DtkColumnRect *target = NULL;
	int total_width = 0;
	for (guint i = 0; i < priv->col_rects->len; i++) {
		DtkColumnRect *rect = &g_array_index(priv->col_rects, DtkColumnRect, i);
		if (rect->column == column)
			target = rect;
		if (rect->x + rect->w > total_width)
			total_width = rect->x + rect->w;
	}
	if (!target)
		return;
	GtkWidget *parent = gtk_widget_get_parent(GTK_WIDGET(self));
	GtkAdjustment *hadj = NULL;
	int viewport_w = 0;
	if (parent && GTK_IS_SCROLLED_WINDOW(parent)) {
		hadj = gtk_scrolled_window_get_hadjustment(GTK_SCROLLED_WINDOW(parent));
		viewport_w = gtk_widget_get_width(parent);
	} else if (parent && GTK_IS_VIEWPORT(parent)) {
		hadj = gtk_viewport_get_hadjustment(GTK_VIEWPORT(parent));
		viewport_w = gtk_widget_get_width(parent);
	}
	if (!hadj || viewport_w <= 0)
		return;
	double sx = gtk_adjustment_get_value(hadj);
	double new_x = sx;
	if (target->x < sx)
		new_x = target->x;
	else if (target->x + target->w > sx + viewport_w)
		new_x = target->x + target->w - viewport_w;
	double max_x = total_width - viewport_w;
	if (max_x < 0.0)
		max_x = 0.0;
	if (new_x < 0.0)
		new_x = 0.0;
	if (new_x > max_x)
		new_x = max_x;
	if (fabs(new_x - sx) > 0.01)
		gtk_adjustment_set_value(hadj, new_x);
}

/* ------------------------------------------------------------------ */
/* GObject plumbing                                                    */
/* ------------------------------------------------------------------ */

static void gtk_column_view_set_property(GObject *object, guint prop_id, const GValue *value,
					 GParamSpec *pspec)
{
	(void)pspec;
	GtkColumnView *self = GTK_COLUMN_VIEW(object);
	switch (prop_id) {
	case PROP_CV_MODEL:
		gtk_column_view_set_model(self, g_value_get_object(value));
		break;
	case PROP_CV_SHOW_ROW_SEPARATORS:
		gtk_column_view_set_show_row_separators(self, g_value_get_boolean(value));
		break;
	case PROP_CV_SHOW_COLUMN_SEPARATORS:
		gtk_column_view_set_show_column_separators(self, g_value_get_boolean(value));
		break;
	case PROP_CV_SINGLE_CLICK_ACTIVATE:
		gtk_column_view_set_single_click_activate(self, g_value_get_boolean(value));
		break;
	case PROP_CV_REORDERABLE:
		gtk_column_view_set_reorderable(self, g_value_get_boolean(value));
		break;
	case PROP_CV_ENABLE_RUBBERBAND:
		gtk_column_view_set_enable_rubberband(self, g_value_get_boolean(value));
		break;
	case PROP_CV_TAB_BEHAVIOR:
		gtk_column_view_set_tab_behavior(self,
						 (GtkListTabBehavior)g_value_get_enum(value));
		break;
	case PROP_CV_ROW_FACTORY:
		gtk_column_view_set_row_factory(self, g_value_get_object(value));
		break;
	case PROP_CV_HEADER_FACTORY:
		gtk_column_view_set_header_factory(self, g_value_get_object(value));
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
		break;
	}
}

static void gtk_column_view_get_property(GObject *object, guint prop_id, GValue *value,
					 GParamSpec *pspec)
{
	(void)pspec;
	GtkColumnView *self = GTK_COLUMN_VIEW(object);
	GtkColumnViewPrivate *priv = cv_priv(self);
	switch (prop_id) {
	case PROP_CV_COLUMNS:
		g_value_set_object(value, priv->columns);
		break;
	case PROP_CV_MODEL:
		g_value_set_object(value, gtk_column_view_get_model(self));
		break;
	case PROP_CV_SHOW_ROW_SEPARATORS:
		g_value_set_boolean(value, priv->show_row_separators);
		break;
	case PROP_CV_SHOW_COLUMN_SEPARATORS:
		g_value_set_boolean(value, priv->show_column_separators);
		break;
	case PROP_CV_SORTER:
		g_value_set_object(value, priv->sorter);
		break;
	case PROP_CV_SINGLE_CLICK_ACTIVATE:
		g_value_set_boolean(value, priv->single_click_activate);
		break;
	case PROP_CV_REORDERABLE:
		g_value_set_boolean(value, priv->reorderable);
		break;
	case PROP_CV_ENABLE_RUBBERBAND:
		g_value_set_boolean(value, priv->enable_rubberband);
		break;
	case PROP_CV_TAB_BEHAVIOR:
		g_value_set_enum(value, (int)priv->tab_behavior_value);
		break;
	case PROP_CV_ROW_FACTORY:
		g_value_set_object(value, priv->row_factory);
		break;
	case PROP_CV_HEADER_FACTORY:
		g_value_set_object(value, priv->header_factory);
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
		break;
	}
}

static void gtk_column_view_dispose(GObject *object)
{
	GtkColumnView *self = GTK_COLUMN_VIEW(object);
	GtkColumnViewPrivate *priv = cv_priv(self);
	if (priv->columns) {
		if (priv->columns_handler) {
			g_signal_handler_disconnect(priv->columns, priv->columns_handler);
			priv->columns_handler = 0;
		}
		guint n = g_list_model_get_n_items(G_LIST_MODEL(priv->columns));
		for (guint i = 0; i < n; i++) {
			gpointer item = g_list_model_get_item(G_LIST_MODEL(priv->columns), i);
			if (item) {
				dtk_column_view_column_set_view_internal(
					GTK_COLUMN_VIEW_COLUMN(item), NULL);
				g_object_unref(item);
			}
		}
	}
	priv->header_bar = NULL;
	if (priv->visible_columns) {
		g_ptr_array_unref(priv->visible_columns);
		priv->visible_columns = NULL;
	}
	if (priv->col_rects) {
		g_array_unref(priv->col_rects);
		priv->col_rects = NULL;
	}
	if (priv->columns) {
		g_object_unref(priv->columns);
		priv->columns = NULL;
	}
	if (priv->sorter) {
		g_object_unref(priv->sorter);
		priv->sorter = NULL;
	}
	if (priv->row_factory) {
		g_object_unref(priv->row_factory);
		priv->row_factory = NULL;
	}
	if (priv->header_factory) {
		g_object_unref(priv->header_factory);
		priv->header_factory = NULL;
	}
	G_OBJECT_CLASS(gtk_column_view_parent_class)->dispose(object);
}

static void gtk_column_view_class_init(GtkColumnViewClass *klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS(klass);
	GtkWidgetClass *widget_class = GTK_WIDGET_CLASS(klass);
	object_class->set_property = gtk_column_view_set_property;
	object_class->get_property = gtk_column_view_get_property;
	object_class->dispose = gtk_column_view_dispose;
	gtk_widget_class_set_css_name(widget_class, "columnview");

	cv_props[PROP_CV_COLUMNS] =
		g_param_spec_object("columns", "Columns", "Column list model", G_TYPE_LIST_MODEL,
				    G_PARAM_READABLE);
	cv_props[PROP_CV_MODEL] =
		g_param_spec_object("model", "Model", "The selection model",
				    GTK_TYPE_SELECTION_MODEL, G_PARAM_READWRITE);
	cv_props[PROP_CV_SHOW_ROW_SEPARATORS] =
		g_param_spec_boolean("show-row-separators", "Show row separators",
				     "Show row separators", FALSE, G_PARAM_READWRITE);
	cv_props[PROP_CV_SHOW_COLUMN_SEPARATORS] =
		g_param_spec_boolean("show-column-separators", "Show column separators",
				     "Show column separators", FALSE, G_PARAM_READWRITE);
	cv_props[PROP_CV_SORTER] =
		g_param_spec_object("sorter", "Sorter", "The column view sorter",
				    GTK_TYPE_SORTER, G_PARAM_READABLE);
	cv_props[PROP_CV_SINGLE_CLICK_ACTIVATE] =
		g_param_spec_boolean("single-click-activate", "Single click activate",
				     "Activate on single click", FALSE, G_PARAM_READWRITE);
	cv_props[PROP_CV_REORDERABLE] =
		g_param_spec_boolean("reorderable", "Reorderable", "Columns are reorderable",
				     TRUE, G_PARAM_READWRITE);
	cv_props[PROP_CV_ENABLE_RUBBERBAND] =
		g_param_spec_boolean("enable-rubberband", "Enable rubberband",
				     "Enable rubberband selection", FALSE,
				     G_PARAM_READWRITE);
	cv_props[PROP_CV_TAB_BEHAVIOR] =
		g_param_spec_enum("tab-behavior", "Tab behavior", "Tab key behavior",
				  GTK_TYPE_LIST_TAB_BEHAVIOR, GTK_LIST_TAB_ALL,
				  G_PARAM_READWRITE);
	cv_props[PROP_CV_ROW_FACTORY] =
		g_param_spec_object("row-factory", "Row factory", "Row factory",
				    GTK_TYPE_LIST_ITEM_FACTORY, G_PARAM_READWRITE);
	cv_props[PROP_CV_HEADER_FACTORY] =
		g_param_spec_object("header-factory", "Header factory", "Header factory",
				    GTK_TYPE_LIST_ITEM_FACTORY, G_PARAM_READWRITE);
	g_object_class_install_properties(object_class, N_CV_PROPS, cv_props);

	g_signal_new("activate", GTK_TYPE_COLUMN_VIEW,
					  G_SIGNAL_RUN_LAST, 0, NULL, NULL, NULL, G_TYPE_NONE, 1,
					  G_TYPE_UINT);
}

static void gtk_column_view_init(GtkColumnView *self)
{
	GtkColumnViewPrivate *priv = cv_priv(self);
	priv->columns = g_list_store_new(GTK_TYPE_COLUMN_VIEW_COLUMN);
	priv->columns_handler =
		g_signal_connect(priv->columns, "items-changed",
				 G_CALLBACK(cv_columns_changed), self);
	priv->sorter = g_object_new(GTK_TYPE_COLUMN_VIEW_SORTER, NULL);
	priv->visible_columns = g_ptr_array_new();
	priv->col_rects = g_array_new(FALSE, FALSE, sizeof(DtkColumnRect));
	priv->show_row_separators = FALSE;
	priv->show_column_separators = FALSE;
	priv->single_click_activate = FALSE;
	priv->reorderable = TRUE;
	priv->enable_rubberband = FALSE;
	priv->tab_behavior_value = GTK_LIST_TAB_ALL;
	priv->row_factory = NULL;
	priv->header_factory = NULL;
	priv->columns_dirty = FALSE;
	dtk_list_base_set_hooks(DTK_LIST_BASE(self), &column_view_hooks);
	gtk_widget_add_css_class(GTK_WIDGET(self), "columnview");
	DtkColumnHeaderBar *bar = g_object_new(DTK_TYPE_COLUMN_HEADER_BAR, NULL);
	DtkColumnHeaderBarData *bd = header_bar_data(bar);
	bd->view = self;
	priv->header_bar = GTK_WIDGET(bar);
	dtk_list_base_set_header_widget(DTK_LIST_BASE(self), GTK_WIDGET(bar));
}
