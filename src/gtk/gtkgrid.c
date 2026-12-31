/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK GtkGrid — row/column layout container.
 *
 * Geometry is recomputed from attached child records on every measure and
 * allocation: single-cell children determine base column/row sizes, spanning
 * children distribute their remaining need across spanned tracks, homogeneous
 * tracks are equalized, and spare space is given to tracks containing
 * expanding children. Hidden children are skipped. Negative attach positions
 * are supported by normalizing the track origin to the minimum coordinate.
 */
#include "gtk-private.h"

#include <string.h>

typedef struct {
	GtkWidget *child; /* borrowed, owned by grid's child list */
	GtkGrid *grid;    /* borrowed; NULL while being torn down */
	int left;
	int top;
	int width;
	int height;
} GridChild;

typedef struct {
	GList *children; /* GridChild* */
	guint row_spacing;
	guint col_spacing;
	gboolean row_homogeneous;
	gboolean col_homogeneous;
	int baseline_row;
	GHashTable *row_baseline_pos; /* GINT_TO_POINTER(row + 1) -> GINT_TO_POINTER(pos) */
} GtkGridPrivate;

G_DEFINE_TYPE_WITH_PRIVATE(GtkGrid, gtk_grid, GTK_TYPE_WIDGET)

typedef enum {
	PROP_GRID_0 = 600,
	PROP_GRID_ROW_SPACING,
	PROP_GRID_COLUMN_SPACING,
	PROP_GRID_ROW_HOMOGENEOUS,
	PROP_GRID_COLUMN_HOMOGENEOUS,
	PROP_GRID_BASELINE_ROW,
	N_GRID_PROPS
} GridProp;

static GParamSpec *grid_props[N_GRID_PROPS];

static GtkGridPrivate *dtk_grid_get_priv(GtkGrid *grid)
{
	return g_type_instance_get_private((GTypeInstance *)grid, GTK_TYPE_GRID);
}

static int grid_css_spacing(GtkGrid *grid, GtkOrientation orientation)
{
	const DtkCssStyle *style = dtk_widget_get_css_style(GTK_WIDGET(grid));
	if (!style)
		return 0;
	return orientation == GTK_ORIENTATION_HORIZONTAL ? style->border_spacing_x :
							   style->border_spacing_y;
}

static int grid_col_spacing(GtkGrid *grid)
{
	return (int)dtk_grid_get_priv(grid)->col_spacing +
	       grid_css_spacing(grid, GTK_ORIENTATION_HORIZONTAL);
}

static int grid_row_spacing(GtkGrid *grid)
{
	return (int)dtk_grid_get_priv(grid)->row_spacing +
	       grid_css_spacing(grid, GTK_ORIENTATION_VERTICAL);
}

static GridChild *grid_find_record(GtkGrid *grid, GtkWidget *child)
{
	GtkGridPrivate *priv = dtk_grid_get_priv(grid);
	for (GList *l = priv->children; l; l = l->next) {
		GridChild *rec = l->data;
		if (rec->child == child)
			return rec;
	}
	return NULL;
}

static void grid_child_weak_notify(gpointer data, GObject *where_the_object_was)
{
	(void)where_the_object_was;
	GridChild *rec = data;
	GtkGrid *grid = rec->grid;
	rec->child = NULL;
	rec->grid = NULL;
	if (grid && GTK_IS_GRID(grid)) {
		GtkGridPrivate *priv = dtk_grid_get_priv(grid);
		priv->children = g_list_remove(priv->children, rec);
		dtk_widget_queue_resize_up(GTK_WIDGET(grid));
	}
	g_free(rec);
}

/* Drop records for children that were unparented externally (possibly still
 * alive due to an external reference). */
static void grid_prune_records(GtkGrid *grid)
{
	GtkGridPrivate *priv = dtk_grid_get_priv(grid);
	GList *l = priv->children;
	while (l) {
		GList *next = l->next;
		GridChild *rec = l->data;
		if (!rec->child || gtk_widget_get_parent(rec->child) != GTK_WIDGET(grid)) {
			priv->children = g_list_delete_link(priv->children, l);
			rec->grid = NULL;
			if (rec->child)
				g_object_weak_unref(G_OBJECT(rec->child), grid_child_weak_notify, rec);
			rec->child = NULL;
			g_free(rec);
		}
		l = next;
	}
}

static void grid_records_bounds(GtkGrid *grid, int *min_col, int *max_col, int *min_row,
				int *max_row)
{
	GtkGridPrivate *priv = dtk_grid_get_priv(grid);
	gboolean any = FALSE;
	int c0 = 0, c1 = 0, r0 = 0, r1 = 0;
	for (GList *l = priv->children; l; l = l->next) {
		GridChild *rec = l->data;
		if (!rec->child || !gtk_widget_should_layout(rec->child))
			continue;
		if (!any) {
			c0 = rec->left;
			c1 = rec->left + rec->width;
			r0 = rec->top;
			r1 = rec->top + rec->height;
			any = TRUE;
		} else {
			if (rec->left < c0)
				c0 = rec->left;
			if (rec->left + rec->width > c1)
				c1 = rec->left + rec->width;
			if (rec->top < r0)
				r0 = rec->top;
			if (rec->top + rec->height > r1)
				r1 = rec->top + rec->height;
		}
	}
	if (min_col)
		*min_col = c0;
	if (max_col)
		*max_col = c1;
	if (min_row)
		*min_row = r0;
	if (max_row)
		*max_row = r1;
}

static int grid_col_span_width(const int *widths, int n_cols, int min_col, int left, int span,
			       guint spacing)
{
	int idx = left - min_col;
	if (idx < 0)
		idx = 0;
	int w = 0;
	for (int i = 0; i < span && idx + i < n_cols; i++)
		w += widths[idx + i];
	if (span > 1)
		w += (int)spacing * (span - 1);
	return w;
}

static void grid_distribute_spans(int *mins, int *nats, int n, GridChild *rec, int cm, int rm,
				  int index_base, int span_axis, int other_axis, int child_min,
				  int child_nat, guint spacing)
{
	int idx = (span_axis == 0 ? rec->left - cm : rec->top - rm);
	int span = span_axis == 0 ? rec->width : rec->height;
	(void)index_base;
	(void)other_axis;
	if (idx < 0 || idx + span > n)
		return;
	int spacing_total = (int)spacing * (span - 1);
	int sum_min = 0, sum_nat = 0;
	for (int i = 0; i < span; i++) {
		sum_min += mins[idx + i];
		sum_nat += nats[idx + i];
	}
	int need_min = child_min - spacing_total;
	int need_nat = child_nat - spacing_total;
	if (need_min > sum_min) {
		int deficit = need_min - sum_min;
		int base = deficit / span;
		int rem = deficit % span;
		for (int i = 0; i < span; i++)
			mins[idx + i] += base + (i < rem ? 1 : 0);
		sum_min = need_min;
	}
	if (need_nat > sum_nat) {
		int deficit = need_nat - sum_nat;
		int base = deficit / span;
		int rem = deficit % span;
		for (int i = 0; i < span; i++)
			nats[idx + i] += base + (i < rem ? 1 : 0);
	}
	for (int i = 0; i < span; i++) {
		if (nats[idx + i] < mins[idx + i])
			nats[idx + i] = mins[idx + i];
	}
}

/* Measure columns from scratch. Arrays returned are owned by caller. */
static void grid_compute_columns_full(GtkGrid *grid, int *n_cols_out, int *min_col_out,
				      int **col_min_out, int **col_nat_out)
{
	GtkGridPrivate *priv = dtk_grid_get_priv(grid);
	grid_prune_records(grid);
	int min_col = 0, max_col = 0, min_row = 0, max_row = 0;
	grid_records_bounds(grid, &min_col, &max_col, &min_row, &max_row);
	(void)min_row;
	(void)max_row;
	int n_cols = max_col - min_col;
	if (n_cols < 0)
		n_cols = 0;
	int *cmin = n_cols > 0 ? g_new0(int, n_cols) : NULL;
	int *cnat = n_cols > 0 ? g_new0(int, n_cols) : NULL;
	if (n_cols > 0) {
		/* Base sizes from single-column children. */
		for (GList *l = priv->children; l; l = l->next) {
			GridChild *rec = l->data;
			if (!rec->child || !gtk_widget_should_layout(rec->child) ||
			    rec->width != 1)
				continue;
			int idx = rec->left - min_col;
			if (idx < 0 || idx >= n_cols)
				continue;
			int cm = 0, cn = 0;
			gtk_widget_measure(rec->child, GTK_ORIENTATION_HORIZONTAL, -1, &cm,
					   &cn, NULL, NULL);
			if (cm > cmin[idx])
				cmin[idx] = cm;
			if (cn > cnat[idx])
				cnat[idx] = cn;
		}
		/* Spanning children distribute remaining need across their columns. */
		for (int pass = 0; pass < 2; pass++) {
			for (GList *l = priv->children; l; l = l->next) {
				GridChild *rec = l->data;
				if (!rec->child || !gtk_widget_should_layout(rec->child) ||
				    rec->width <= 1)
					continue;
				int cm = 0, cn = 0;
				gtk_widget_measure(rec->child, GTK_ORIENTATION_HORIZONTAL, -1,
						   &cm, &cn, NULL, NULL);
				grid_distribute_spans(cmin, cnat, n_cols, rec, min_col, 0, 0, 0,
						      0, cm, cn, (guint)grid_col_spacing(grid));
			}
		}
		for (int i = 0; i < n_cols; i++) {
			if (cnat[i] < cmin[i])
				cnat[i] = cmin[i];
		}
		if (priv->col_homogeneous) {
			int mmax = 0, nmax = 0;
			for (int i = 0; i < n_cols; i++) {
				if (cmin[i] > mmax)
					mmax = cmin[i];
				if (cnat[i] > nmax)
					nmax = cnat[i];
			}
			for (int i = 0; i < n_cols; i++) {
				cmin[i] = mmax;
				cnat[i] = nmax;
			}
		}
	}
	if (n_cols_out)
		*n_cols_out = n_cols;
	if (min_col_out)
		*min_col_out = min_col;
	if (col_min_out)
		*col_min_out = cmin;
	else
		g_free(cmin);
	if (col_nat_out)
		*col_nat_out = cnat;
	else
		g_free(cnat);
}

static void grid_distribute_axis(const int *mins, const int *nats, const gboolean *expands,
				 int n, guint spacing, int avail_total, gboolean homogeneous,
				 int *out)
{
	if (n <= 0)
		return;
	int spacing_total = (int)spacing * (n - 1);
	int space = avail_total - spacing_total;
	if (space < 0)
		space = 0;
	if (homogeneous) {
		int share = space / n;
		int rem = space % n;
		for (int i = 0; i < n; i++)
			out[i] = share + (i < rem ? 1 : 0);
		return;
	}
	int total_min = 0, total_nat = 0;
	for (int i = 0; i < n; i++) {
		total_min += mins[i];
		total_nat += nats[i];
	}
	if (space >= total_nat) {
		for (int i = 0; i < n; i++)
			out[i] = nats[i];
		int extra = space - total_nat;
		int expand_count = 0;
		for (int i = 0; i < n; i++) {
			if (expands && expands[i])
				expand_count++;
		}
		if (expand_count > 0 && extra > 0) {
			int share = extra / expand_count;
			int rem = extra % expand_count;
			for (int i = 0; i < n; i++) {
				if (!expands || !expands[i])
					continue;
				out[i] += share;
				if (rem > 0) {
					out[i] += 1;
					rem--;
				}
			}
		}
		return;
	}
	if (space >= total_min) {
		for (int i = 0; i < n; i++)
			out[i] = mins[i];
		int remaining = space - total_min;
		int total_deficit = total_nat - total_min;
		int used = 0;
		if (total_deficit > 0) {
			for (int i = 0; i < n; i++) {
				int deficit = nats[i] - mins[i];
				int add = (int)(((gint64)deficit * remaining) / total_deficit);
				out[i] += add;
				used += add;
			}
		}
		int slack = remaining - used;
		for (int i = 0; i < n && slack > 0; i++) {
			out[i] += 1;
			slack--;
		}
		return;
	}
	/* space < total_min: shrink proportionally to minimum sizes. */
	int rem_space = space;
	int used = 0;
	for (int i = 0; i < n; i++) {
		int w = total_min > 0 ? (int)(((gint64)mins[i] * space) / total_min) : 0;
		if (w > rem_space)
			w = rem_space;
		out[i] = w;
		used += w;
	}
	rem_space = space - used;
	gboolean progress = TRUE;
	while (rem_space > 0 && progress) {
		progress = FALSE;
		for (int i = 0; i < n && rem_space > 0; i++) {
			if (out[i] < mins[i]) {
				out[i]++;
				rem_space--;
				progress = TRUE;
			}
		}
	}
}

/* Measure rows from scratch. @col_widths may be NULL (measure without
 * width-for-height). Returns allocated row arrays. */
static void grid_compute_rows_full(GtkGrid *grid, const int *col_widths, int n_cols, int min_col,
				   int *n_rows_out, int *min_row_out, int **row_min_out,
				   int **row_nat_out)
{
	GtkGridPrivate *priv = dtk_grid_get_priv(grid);
	grid_prune_records(grid);
	int min_c = 0, max_c = 0, min_row = 0, max_row = 0;
	grid_records_bounds(grid, &min_c, &max_c, &min_row, &max_row);
	(void)min_c;
	(void)max_c;
	int n_rows = max_row - min_row;
	if (n_rows < 0)
		n_rows = 0;
	int *rmin = n_rows > 0 ? g_new0(int, n_rows) : NULL;
	int *rnat = n_rows > 0 ? g_new0(int, n_rows) : NULL;
	if (n_rows > 0) {
		for (GList *l = priv->children; l; l = l->next) {
			GridChild *rec = l->data;
			if (!rec->child || !gtk_widget_should_layout(rec->child) ||
			    rec->height != 1)
				continue;
			int idx = rec->top - min_row;
			if (idx < 0 || idx >= n_rows)
				continue;
			int for_size = -1;
			if (col_widths && n_cols > 0)
				for_size = grid_col_span_width(col_widths, n_cols, min_col,
								rec->left, rec->width,
								(guint)grid_col_spacing(grid));
			int cm = 0, cn = 0;
			gtk_widget_measure(rec->child, GTK_ORIENTATION_VERTICAL, for_size, &cm,
					   &cn, NULL, NULL);
			if (cm > rmin[idx])
				rmin[idx] = cm;
			if (cn > rnat[idx])
				rnat[idx] = cn;
		}
		for (int pass = 0; pass < 2; pass++) {
			for (GList *l = priv->children; l; l = l->next) {
				GridChild *rec = l->data;
				if (!rec->child || !gtk_widget_should_layout(rec->child) ||
				    rec->height <= 1)
					continue;
				int for_size = -1;
				if (col_widths && n_cols > 0)
					for_size = grid_col_span_width(col_widths, n_cols,
									min_col, rec->left,
									rec->width,
									(guint)grid_col_spacing(grid));
				int cm = 0, cn = 0;
				gtk_widget_measure(rec->child, GTK_ORIENTATION_VERTICAL,
						   for_size, &cm, &cn, NULL, NULL);
				grid_distribute_spans(rmin, rnat, n_rows, rec, 0, min_row, 0,
						      1, 0, cm, cn, (guint)grid_row_spacing(grid));
			}
		}
		for (int i = 0; i < n_rows; i++) {
			if (rnat[i] < rmin[i])
				rnat[i] = rmin[i];
		}
		if (priv->row_homogeneous) {
			int mmax = 0, nmax = 0;
			for (int i = 0; i < n_rows; i++) {
				if (rmin[i] > mmax)
					mmax = rmin[i];
				if (rnat[i] > nmax)
					nmax = rnat[i];
			}
			for (int i = 0; i < n_rows; i++) {
				rmin[i] = mmax;
				rnat[i] = nmax;
			}
		}
	}
	if (n_rows_out)
		*n_rows_out = n_rows;
	if (min_row_out)
		*min_row_out = min_row;
	if (row_min_out)
		*row_min_out = rmin;
	else
		g_free(rmin);
	if (row_nat_out)
		*row_nat_out = rnat;
	else
		g_free(rnat);
}

static void grid_compute_columns_for_alloc(GtkGrid *grid, int inner_w, int *n_cols_out,
					   int *min_col_out, int **widths_out)
{
	GtkGridPrivate *priv = dtk_grid_get_priv(grid);
	int n_cols = 0, min_col = 0;
	int *cmin = NULL, *cnat = NULL;
	grid_compute_columns_full(grid, &n_cols, &min_col, &cmin, &cnat);
	int *widths = n_cols > 0 ? g_new0(int, n_cols) : NULL;
	if (n_cols > 0) {
		gboolean *expand = g_new0(gboolean, n_cols);
		for (GList *l = priv->children; l; l = l->next) {
			GridChild *rec = l->data;
			if (!rec->child || !gtk_widget_should_layout(rec->child))
				continue;
			if (!dtk_widget_compute_expand(rec->child, GTK_ORIENTATION_HORIZONTAL))
				continue;
			for (int c = rec->left; c < rec->left + rec->width; c++) {
				int idx = c - min_col;
				if (idx >= 0 && idx < n_cols)
					expand[idx] = TRUE;
			}
		}
		grid_distribute_axis(cmin, cnat, expand, n_cols, (guint)grid_col_spacing(grid), inner_w,
				     priv->col_homogeneous, widths);
		g_free(expand);
	}
	g_free(cmin);
	g_free(cnat);
	if (n_cols_out)
		*n_cols_out = n_cols;
	if (min_col_out)
		*min_col_out = min_col;
	if (widths_out)
		*widths_out = widths;
	else
		g_free(widths);
}

static void grid_compute_rows_for_alloc(GtkGrid *grid, const int *col_widths, int n_cols,
					int min_col, int inner_h, int *n_rows_out,
					int *min_row_out, int **heights_out)
{
	GtkGridPrivate *priv = dtk_grid_get_priv(grid);
	int n_rows = 0, min_row = 0;
	int *rmin = NULL, *rnat = NULL;
	grid_compute_rows_full(grid, col_widths, n_cols, min_col, &n_rows, &min_row, &rmin,
			       &rnat);
	int *heights = n_rows > 0 ? g_new0(int, n_rows) : NULL;
	if (n_rows > 0) {
		gboolean *expand = g_new0(gboolean, n_rows);
		for (GList *l = priv->children; l; l = l->next) {
			GridChild *rec = l->data;
			if (!rec->child || !gtk_widget_should_layout(rec->child))
				continue;
			if (!dtk_widget_compute_expand(rec->child, GTK_ORIENTATION_VERTICAL))
				continue;
			for (int r = rec->top; r < rec->top + rec->height; r++) {
				int idx = r - min_row;
				if (idx >= 0 && idx < n_rows)
					expand[idx] = TRUE;
			}
		}
		grid_distribute_axis(rmin, rnat, expand, n_rows, (guint)grid_row_spacing(grid), inner_h,
				     priv->row_homogeneous, heights);
		g_free(expand);
	}
	g_free(rmin);
	g_free(rnat);
	if (n_rows_out)
		*n_rows_out = n_rows;
	if (min_row_out)
		*min_row_out = min_row;
	if (heights_out)
		*heights_out = heights;
	else
		g_free(heights);
}

static void gtk_grid_get_css_padding(GtkWidget *widget, int *l, int *r, int *t, int *b)
{
	const DtkCssStyle *css = dtk_widget_get_css_style(widget);
	*l = css->padding_left;
	*r = css->padding_right;
	*t = css->padding_top;
	*b = css->padding_bottom;
}

static void gtk_grid_measure(GtkWidget *widget, GtkOrientation orientation, int for_size,
			     int *minimum, int *natural, int *minimum_baseline,
			     int *natural_baseline)
{
	GtkGrid *grid = GTK_GRID(widget);
	GtkWidget *w = widget;
	int pl, pr, pt, pb;
	gtk_grid_get_css_padding(w, &pl, &pr, &pt, &pb);
	int min = 0, nat = 0;
	if (orientation == GTK_ORIENTATION_HORIZONTAL) {
		int n_cols = 0, min_col = 0;
		int *cmin = NULL, *cnat = NULL;
		grid_compute_columns_full(grid, &n_cols, &min_col, &cmin, &cnat);
		if (n_cols > 0) {
			int spacing = grid_col_spacing(grid) *
				      (n_cols - 1);
			for (int i = 0; i < n_cols; i++) {
				min += cmin[i];
				nat += cnat[i];
			}
			min += spacing;
			nat += spacing;
		}
		g_free(cmin);
		g_free(cnat);
		min += pl + pr;
		nat += pl + pr;
	} else {
		const DtkCssStyle *css = dtk_widget_get_css_style(widget);
		int *widths = NULL;
		int n_cols = 0, min_col = 0;
		if (for_size >= 0) {
			int inner_w = for_size - pl - pr;
			if (inner_w < 0)
				inner_w = 0;
			grid_compute_columns_for_alloc(grid, inner_w, &n_cols, &min_col,
						       &widths);
		}
		int n_rows = 0, min_row = 0;
		int *rmin = NULL, *rnat = NULL;
		grid_compute_rows_full(grid, widths, n_cols, min_col, &n_rows, &min_row,
				       &rmin, &rnat);
		if (n_rows > 0) {
			int spacing = grid_row_spacing(grid) *
				      (n_rows - 1);
			for (int i = 0; i < n_rows; i++) {
				min += rmin[i];
				nat += rnat[i];
			}
			min += spacing;
			nat += spacing;
		}
		g_free(rmin);
		g_free(rnat);
		g_free(widths);
		min += pt + pb;
		nat += pt + pb;
		int floor_size = css->min_height;
		if (min < floor_size)
			min = floor_size;
	}
	if (orientation == GTK_ORIENTATION_HORIZONTAL) {
		const DtkCssStyle *css = dtk_widget_get_css_style(widget);
		int floor_size = css->min_width;
		if (min < floor_size)
			min = floor_size;
	}
	if (nat < min)
		nat = min;
	if (minimum)
		*minimum = min;
	if (natural)
		*natural = nat;
	if (minimum_baseline)
		*minimum_baseline = -1;
	if (natural_baseline)
		*natural_baseline = -1;
}

static GtkAlign grid_effective_align(GtkAlign align)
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

static void grid_allocate_child(GtkGrid *grid, GridChild *rec, int cell_x, int cell_y,
				int cell_w, int cell_h)
{
	GtkWidget *child = rec->child;
	int x = cell_x, y = cell_y, w = cell_w, h = cell_h;
	if (cell_w < 0)
		cell_w = 0;
	if (cell_h < 0)
		cell_h = 0;
	GtkAlign ha = grid_effective_align(gtk_widget_get_halign(child));
	if (ha != GTK_ALIGN_FILL) {
		int cmin = 0, cnat = 0;
		gtk_widget_measure(child, GTK_ORIENTATION_HORIZONTAL, -1, &cmin, &cnat, NULL,
				   NULL);
		int tw = cnat;
		if (tw > cell_w)
			tw = cell_w;
		if (tw < 0)
			tw = 0;
		if (ha == GTK_ALIGN_CENTER)
			x += (cell_w - tw) / 2;
		else if (ha == GTK_ALIGN_END)
			x += cell_w - tw;
		w = tw;
	}
	GtkAlign va = grid_effective_align(gtk_widget_get_valign(child));
	if (va != GTK_ALIGN_FILL) {
		int cmin = 0, cnat = 0;
		gtk_widget_measure(child, GTK_ORIENTATION_VERTICAL, -1, &cmin, &cnat, NULL,
				   NULL);
		int th = cnat;
		if (th > cell_h)
			th = cell_h;
		if (th < 0)
			th = 0;
		if (va == GTK_ALIGN_CENTER)
			y += (cell_h - th) / 2;
		else if (va == GTK_ALIGN_END)
			y += cell_h - th;
		h = th;
	}
	dtk_widget_layout_child(GTK_WIDGET(grid), child, x, y, w, h, -1);
}

static void gtk_grid_size_allocate(GtkWidget *widget, int width, int height, int baseline)
{
	(void)baseline;
	GtkGrid *grid = GTK_GRID(widget);
	GtkGridPrivate *priv = dtk_grid_get_priv(grid);
	int pl, pr, pt, pb;
	gtk_grid_get_css_padding(widget, &pl, &pr, &pt, &pb);
	int inner_w = width - pl - pr;
	int inner_h = height - pt - pb;
	if (inner_w < 0)
		inner_w = 0;
	if (inner_h < 0)
		inner_h = 0;
	int n_cols = 0, min_col = 0;
	int *col_widths = NULL;
	grid_compute_columns_for_alloc(grid, inner_w, &n_cols, &min_col, &col_widths);
	int n_rows = 0, min_row = 0;
	int *row_heights = NULL;
	grid_compute_rows_for_alloc(grid, col_widths, n_cols, min_col, inner_h, &n_rows,
				    &min_row, &row_heights);
	int *col_pos = n_cols > 0 ? g_new0(int, n_cols) : NULL;
	int *row_pos = n_rows > 0 ? g_new0(int, n_rows) : NULL;
	int cursor = 0;
	for (int i = 0; i < n_cols; i++) {
		col_pos[i] = cursor;
		cursor += col_widths[i] + grid_col_spacing(grid);
	}
	cursor = 0;
	for (int i = 0; i < n_rows; i++) {
		row_pos[i] = cursor;
		cursor += row_heights[i] + grid_row_spacing(grid);
	}
	for (GList *l = priv->children; l; l = l->next) {
		GridChild *rec = l->data;
		if (!rec->child || !gtk_widget_should_layout(rec->child))
			continue;
		int ci = rec->left - min_col;
		int ri = rec->top - min_row;
		if (ci < 0 || ri < 0 || ci >= n_cols || ri >= n_rows)
			continue;
		int cell_x = pl;
		int cell_y = pt;
		if (n_cols > 0)
			cell_x += col_pos[ci];
		if (n_rows > 0)
			cell_y += row_pos[ri];
		int cell_w = 0, cell_h = 0;
		for (int i = 0; i < rec->width && ci + i < n_cols; i++) {
			cell_w += col_widths[ci + i];
			if (i > 0)
				cell_w += grid_col_spacing(grid);
		}
		for (int i = 0; i < rec->height && ri + i < n_rows; i++) {
			cell_h += row_heights[ri + i];
			if (i > 0)
				cell_h += grid_row_spacing(grid);
		}
		grid_allocate_child(grid, rec, cell_x, cell_y, cell_w, cell_h);
	}
	g_free(col_pos);
	g_free(row_pos);
	g_free(col_widths);
	g_free(row_heights);
}

static void gtk_grid_snapshot(GtkWidget *widget, GtkSnapshot *snapshot)
{
	dtk_widget_paint_background(widget, snapshot, 0.0f);
	dtk_widget_snapshot_children(widget, snapshot);
}

static void gtk_grid_compute_expand(GtkWidget *widget, gboolean *hexpand, gboolean *vexpand)
{
	GtkGrid *grid = GTK_GRID(widget);
	GtkGridPrivate *priv = dtk_grid_get_priv(grid);
	for (GList *l = priv->children; l; l = l->next) {
		GridChild *rec = l->data;
		if (!rec->child || !gtk_widget_should_layout(rec->child))
			continue;
		if (dtk_widget_compute_expand(rec->child, GTK_ORIENTATION_HORIZONTAL))
			*hexpand = TRUE;
		if (dtk_widget_compute_expand(rec->child, GTK_ORIENTATION_VERTICAL))
			*vexpand = TRUE;
	}
}

/* ------------------------------------------------------------------ */
/* Properties                                                          */
/* ------------------------------------------------------------------ */

static void gtk_grid_set_property(GObject *object, guint prop_id, const GValue *value,
				  GParamSpec *pspec)
{
	GtkGrid *grid = GTK_GRID(object);
	switch (prop_id) {
	case PROP_GRID_ROW_SPACING:
		gtk_grid_set_row_spacing(grid, (guint)g_value_get_int(value));
		break;
	case PROP_GRID_COLUMN_SPACING:
		gtk_grid_set_column_spacing(grid, (guint)g_value_get_int(value));
		break;
	case PROP_GRID_ROW_HOMOGENEOUS:
		gtk_grid_set_row_homogeneous(grid, g_value_get_boolean(value));
		break;
	case PROP_GRID_COLUMN_HOMOGENEOUS:
		gtk_grid_set_column_homogeneous(grid, g_value_get_boolean(value));
		break;
	case PROP_GRID_BASELINE_ROW:
		gtk_grid_set_baseline_row(grid, g_value_get_int(value));
		break;
	default:
		G_OBJECT_CLASS(gtk_grid_parent_class)->set_property(object, prop_id, value,
								     pspec);
		break;
	}
}

static void gtk_grid_get_property(GObject *object, guint prop_id, GValue *value,
				  GParamSpec *pspec)
{
	GtkGrid *grid = GTK_GRID(object);
	GtkGridPrivate *priv = dtk_grid_get_priv(grid);
	switch (prop_id) {
	case PROP_GRID_ROW_SPACING:
		g_value_set_int(value, (int)priv->row_spacing);
		break;
	case PROP_GRID_COLUMN_SPACING:
		g_value_set_int(value, (int)priv->col_spacing);
		break;
	case PROP_GRID_ROW_HOMOGENEOUS:
		g_value_set_boolean(value, priv->row_homogeneous);
		break;
	case PROP_GRID_COLUMN_HOMOGENEOUS:
		g_value_set_boolean(value, priv->col_homogeneous);
		break;
	case PROP_GRID_BASELINE_ROW:
		g_value_set_int(value, priv->baseline_row);
		break;
	default:
		G_OBJECT_CLASS(gtk_grid_parent_class)->get_property(object, prop_id, value,
								     pspec);
		break;
	}
}

static void gtk_grid_dispose(GObject *object)
{
	GtkGrid *grid = GTK_GRID(object);
	GtkGridPrivate *priv = dtk_grid_get_priv(grid);
	while (priv->children) {
		GList *link = priv->children;
		GridChild *rec = link->data;
		priv->children = g_list_delete_link(priv->children, link);
		GtkWidget *child = rec->child;
		rec->child = NULL;
		rec->grid = NULL;
		if (child)
			g_object_weak_unref(G_OBJECT(child), grid_child_weak_notify, rec);
		g_free(rec);
		if (child && gtk_widget_get_parent(child) == GTK_WIDGET(grid))
			gtk_widget_unparent(child);
	}
	if (priv->row_baseline_pos) {
		g_hash_table_unref(priv->row_baseline_pos);
		priv->row_baseline_pos = NULL;
	}
	G_OBJECT_CLASS(gtk_grid_parent_class)->dispose(object);
}

static void gtk_grid_class_init(GtkGridClass *klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS(klass);
	GtkWidgetClass *widget_class = GTK_WIDGET_CLASS(klass);
	object_class->set_property = gtk_grid_set_property;
	object_class->get_property = gtk_grid_get_property;
	object_class->dispose = gtk_grid_dispose;
	widget_class->measure = gtk_grid_measure;
	widget_class->size_allocate = gtk_grid_size_allocate;
	widget_class->snapshot = gtk_grid_snapshot;
	widget_class->compute_expand = gtk_grid_compute_expand;
	gtk_widget_class_set_css_name(widget_class, "grid");

	grid_props[PROP_GRID_ROW_SPACING] =
		g_param_spec_int("row-spacing", "Row spacing", "Space between rows", 0,
				 32767, 0, G_PARAM_READWRITE);
	grid_props[PROP_GRID_COLUMN_SPACING] =
		g_param_spec_int("column-spacing", "Column spacing", "Space between columns",
				  0, 32767, 0, G_PARAM_READWRITE);
	grid_props[PROP_GRID_ROW_HOMOGENEOUS] =
		g_param_spec_boolean("row-homogeneous", "Row homogeneous",
				     "Whether all rows have equal height", FALSE,
				     G_PARAM_READWRITE);
	grid_props[PROP_GRID_COLUMN_HOMOGENEOUS] =
		g_param_spec_boolean("column-homogeneous", "Column homogeneous",
				     "Whether all columns have equal width", FALSE,
				     G_PARAM_READWRITE);
	grid_props[PROP_GRID_BASELINE_ROW] =
		g_param_spec_int("baseline-row", "Baseline row", "Row defining the baseline",
				 -1, 100000, -1, G_PARAM_READWRITE);
	g_object_class_install_properties(object_class, N_GRID_PROPS, grid_props);
}

static void gtk_grid_init(GtkGrid *self)
{
	GtkGridPrivate *priv = dtk_grid_get_priv(self);
	priv->children = NULL;
	priv->row_spacing = 0;
	priv->col_spacing = 0;
	priv->row_homogeneous = FALSE;
	priv->col_homogeneous = FALSE;
	priv->baseline_row = -1;
	priv->row_baseline_pos = g_hash_table_new(g_direct_hash, g_direct_equal);
}

GtkWidget *gtk_grid_new(void)
{
	return g_object_new(GTK_TYPE_GRID, NULL);
}

void gtk_grid_attach(GtkGrid *grid, GtkWidget *child, int column, int row, int width,
		     int height)
{
	g_return_if_fail(GTK_IS_GRID(grid));
	g_return_if_fail(GTK_IS_WIDGET(child));
	if (width < 1)
		width = 1;
	if (height < 1)
		height = 1;
	GtkGridPrivate *priv = dtk_grid_get_priv(grid);
	grid_prune_records(grid);
	GtkWidget *parent = gtk_widget_get_parent(child);
	if (parent && parent != GTK_WIDGET(grid)) {
		g_warning("gtk_grid_attach: widget already has a different parent");
		return;
	}
	GridChild *rec = grid_find_record(grid, child);
	if (!rec) {
		if (!parent)
			gtk_widget_set_parent(child, GTK_WIDGET(grid));
		rec = g_new0(GridChild, 1);
		rec->child = child;
		rec->grid = grid;
		g_object_weak_ref(G_OBJECT(child), grid_child_weak_notify, rec);
		priv->children = g_list_append(priv->children, rec);
	}
	rec->left = column;
	rec->top = row;
	rec->width = width;
	rec->height = height;
	gtk_widget_queue_resize(GTK_WIDGET(grid));
	gtk_widget_queue_draw(GTK_WIDGET(grid));
}

void gtk_grid_attach_next_to(GtkGrid *grid, GtkWidget *child, GtkWidget *sibling,
			     GtkPositionType side, int width, int height)
{
	g_return_if_fail(GTK_IS_GRID(grid));
	g_return_if_fail(GTK_IS_WIDGET(child));
	if (width < 1)
		width = 1;
	if (height < 1)
		height = 1;
	GtkGridPrivate *priv = dtk_grid_get_priv(grid);
	grid_prune_records(grid);
	int left = 0, top = 0;
	GridChild *sib = NULL;
	if (sibling) {
		sib = grid_find_record(grid, sibling);
		if (!sib) {
			g_warning("gtk_grid_attach_next_to: sibling is not a child of grid");
			return;
		}
	}
	if (sib) {
		switch (side) {
		case GTK_POS_LEFT:
			left = sib->left - width;
			top = sib->top;
			break;
		case GTK_POS_RIGHT:
			left = sib->left + sib->width;
			top = sib->top;
			break;
		case GTK_POS_TOP:
			left = sib->left;
			top = sib->top - height;
			break;
		case GTK_POS_BOTTOM:
			left = sib->left;
			top = sib->top + sib->height;
			break;
		default:
			break;
		}
	} else {
		int min_col = 0, max_col = 0, min_row = 0, max_row = 0;
		grid_records_bounds(grid, &min_col, &max_col, &min_row, &max_row);
		if (gtk_widget_get_parent(child) == NULL && priv->children == NULL) {
			min_col = max_col = 0;
			min_row = max_row = 0;
		}
		switch (side) {
		case GTK_POS_LEFT:
			left = min_col - width;
			top = 0;
			break;
		case GTK_POS_RIGHT:
			left = max_col;
			top = 0;
			break;
		case GTK_POS_TOP:
			left = 0;
			top = min_row - height;
			break;
		case GTK_POS_BOTTOM:
			left = 0;
			top = max_row;
			break;
		default:
			break;
		}
	}
	gtk_grid_attach(grid, child, left, top, width, height);
}

GtkWidget *gtk_grid_get_child_at(GtkGrid *grid, int column, int row)
{
	g_return_val_if_fail(GTK_IS_GRID(grid), NULL);
	grid_prune_records(grid);
	GtkGridPrivate *priv = dtk_grid_get_priv(grid);
	for (GList *l = priv->children; l; l = l->next) {
		GridChild *rec = l->data;
		if (rec->left <= column && rec->left + rec->width > column &&
		    rec->top <= row && rec->top + rec->height > row)
			return rec->child;
	}
	return NULL;
}

void gtk_grid_remove(GtkGrid *grid, GtkWidget *child)
{
	g_return_if_fail(GTK_IS_GRID(grid));
	g_return_if_fail(GTK_IS_WIDGET(child));
	grid_prune_records(grid);
	GtkGridPrivate *priv = dtk_grid_get_priv(grid);
	for (GList *l = priv->children; l; l = l->next) {
		GridChild *rec = l->data;
		if (rec->child != child)
			continue;
		priv->children = g_list_delete_link(priv->children, l);
		rec->child = NULL;
		rec->grid = NULL;
		g_object_weak_unref(G_OBJECT(child), grid_child_weak_notify, rec);
		g_free(rec);
		if (gtk_widget_get_parent(child) == GTK_WIDGET(grid))
			gtk_widget_unparent(child);
		gtk_widget_queue_resize(GTK_WIDGET(grid));
		gtk_widget_queue_draw(GTK_WIDGET(grid));
		return;
	}
	if (gtk_widget_get_parent(child) == GTK_WIDGET(grid))
		gtk_widget_unparent(child);
}

void gtk_grid_query_child(GtkGrid *grid, GtkWidget *child, int *column, int *row, int *width,
			  int *height)
{
	g_return_if_fail(GTK_IS_GRID(grid));
	g_return_if_fail(GTK_IS_WIDGET(child));
	grid_prune_records(grid);
	GridChild *rec = grid_find_record(grid, child);
	if (!rec) {
		if (column)
			*column = -1;
		if (row)
			*row = -1;
		if (width)
			*width = 0;
		if (height)
			*height = 0;
		return;
	}
	if (column)
		*column = rec->left;
	if (row)
		*row = rec->top;
	if (width)
		*width = rec->width;
	if (height)
		*height = rec->height;
}

void gtk_grid_set_row_spacing(GtkGrid *grid, guint spacing)
{
	g_return_if_fail(GTK_IS_GRID(grid));
	GtkGridPrivate *priv = dtk_grid_get_priv(grid);
	if (priv->row_spacing == spacing)
		return;
	priv->row_spacing = spacing;
	g_object_notify_by_pspec(G_OBJECT(grid), grid_props[PROP_GRID_ROW_SPACING]);
	gtk_widget_queue_resize(GTK_WIDGET(grid));
}

guint gtk_grid_get_row_spacing(GtkGrid *grid)
{
	g_return_val_if_fail(GTK_IS_GRID(grid), 0);
	return dtk_grid_get_priv(grid)->row_spacing;
}

void gtk_grid_set_column_spacing(GtkGrid *grid, guint spacing)
{
	g_return_if_fail(GTK_IS_GRID(grid));
	GtkGridPrivate *priv = dtk_grid_get_priv(grid);
	if (priv->col_spacing == spacing)
		return;
	priv->col_spacing = spacing;
	g_object_notify_by_pspec(G_OBJECT(grid), grid_props[PROP_GRID_COLUMN_SPACING]);
	gtk_widget_queue_resize(GTK_WIDGET(grid));
}

guint gtk_grid_get_column_spacing(GtkGrid *grid)
{
	g_return_val_if_fail(GTK_IS_GRID(grid), 0);
	return dtk_grid_get_priv(grid)->col_spacing;
}

void gtk_grid_set_row_homogeneous(GtkGrid *grid, gboolean homogeneous)
{
	g_return_if_fail(GTK_IS_GRID(grid));
	GtkGridPrivate *priv = dtk_grid_get_priv(grid);
	gboolean v = homogeneous != FALSE;
	if (priv->row_homogeneous == v)
		return;
	priv->row_homogeneous = v;
	g_object_notify_by_pspec(G_OBJECT(grid), grid_props[PROP_GRID_ROW_HOMOGENEOUS]);
	gtk_widget_queue_resize(GTK_WIDGET(grid));
}

gboolean gtk_grid_get_row_homogeneous(GtkGrid *grid)
{
	g_return_val_if_fail(GTK_IS_GRID(grid), FALSE);
	return dtk_grid_get_priv(grid)->row_homogeneous;
}

void gtk_grid_set_column_homogeneous(GtkGrid *grid, gboolean homogeneous)
{
	g_return_if_fail(GTK_IS_GRID(grid));
	GtkGridPrivate *priv = dtk_grid_get_priv(grid);
	gboolean v = homogeneous != FALSE;
	if (priv->col_homogeneous == v)
		return;
	priv->col_homogeneous = v;
	g_object_notify_by_pspec(G_OBJECT(grid), grid_props[PROP_GRID_COLUMN_HOMOGENEOUS]);
	gtk_widget_queue_resize(GTK_WIDGET(grid));
}

gboolean gtk_grid_get_column_homogeneous(GtkGrid *grid)
{
	g_return_val_if_fail(GTK_IS_GRID(grid), FALSE);
	return dtk_grid_get_priv(grid)->col_homogeneous;
}

void gtk_grid_set_baseline_row(GtkGrid *grid, int row)
{
	g_return_if_fail(GTK_IS_GRID(grid));
	GtkGridPrivate *priv = dtk_grid_get_priv(grid);
	if (row < 0)
		row = -1;
	if (priv->baseline_row == row)
		return;
	priv->baseline_row = row;
	g_object_notify_by_pspec(G_OBJECT(grid), grid_props[PROP_GRID_BASELINE_ROW]);
	gtk_widget_queue_resize(GTK_WIDGET(grid));
}

int gtk_grid_get_baseline_row(GtkGrid *grid)
{
	g_return_val_if_fail(GTK_IS_GRID(grid), -1);
	return dtk_grid_get_priv(grid)->baseline_row;
}

void gtk_grid_set_row_baseline_position(GtkGrid *grid, int row,
					GtkBaselinePosition pos)
{
	g_return_if_fail(GTK_IS_GRID(grid));
	if (row < 0)
		return;
	if (pos < GTK_BASELINE_POSITION_TOP || pos > GTK_BASELINE_POSITION_BOTTOM)
		pos = GTK_BASELINE_POSITION_CENTER;
	GtkGridPrivate *priv = dtk_grid_get_priv(grid);
	g_hash_table_replace(priv->row_baseline_pos, GINT_TO_POINTER(row + 1),
			     GINT_TO_POINTER((int)pos));
	gtk_widget_queue_resize(GTK_WIDGET(grid));
}

GtkBaselinePosition gtk_grid_get_row_baseline_position(GtkGrid *grid, int row)
{
	g_return_val_if_fail(GTK_IS_GRID(grid), GTK_BASELINE_POSITION_CENTER);
	if (row < 0)
		return GTK_BASELINE_POSITION_CENTER;
	GtkGridPrivate *priv = dtk_grid_get_priv(grid);
	gpointer key = GINT_TO_POINTER(row + 1);
	gpointer val = NULL;
	if (!g_hash_table_lookup_extended(priv->row_baseline_pos, key, NULL, &val))
		return GTK_BASELINE_POSITION_CENTER;
	return (GtkBaselinePosition)GPOINTER_TO_INT(val);
}

gboolean dtk_grid_query_child_position(GtkGrid *grid, GtkWidget *child, int *left, int *top,
				       int *width, int *height)
{
	GridChild *rec = grid_find_record(grid, child);
	if (!rec)
		return FALSE;
	if (left)
		*left = rec->left;
	if (top)
		*top = rec->top;
	if (width)
		*width = rec->width;
	if (height)
		*height = rec->height;
	return TRUE;
}

void dtk_grid_update_child_position(GtkGrid *grid, GtkWidget *child, int left, int top)
{
	grid_prune_records(grid);
	GridChild *rec = grid_find_record(grid, child);
	if (!rec)
		return;
	if (rec->left == left && rec->top == top)
		return;
	rec->left = left;
	rec->top = top;
	dtk_widget_queue_resize_up(GTK_WIDGET(grid));
}
