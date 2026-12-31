/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* Internal shared virtualized list base for GtkListView/GtkColumnView. */
#ifndef DTK_LISTBASE_PRIVATE_H
#define DTK_LISTBASE_PRIVATE_H

#include "gtk-private.h"
#include "gtk-keyboard-private.h"

#include <gtk/gtklistitem.h>
#include <gtk/gtklistheader.h>
#include <gtk/gtklistitemfactory.h>
#include <gtk/gtkselectionmodel.h>

G_BEGIN_DECLS

typedef struct _DtkListBase DtkListBase;
typedef struct _DtkListBaseClass DtkListBaseClass;
typedef struct _DtkListRow DtkListRow;

#define DTK_TYPE_LIST_BASE (dtk_list_base_get_type())
#define DTK_TYPE_LIST_ROW (dtk_list_row_get_type())
#define DTK_LIST_BASE(o) ((DtkListBase *)(o))
#define DTK_LIST_ROW(o) ((DtkListRow *)(o))

struct _DtkListRow {
	GtkWidget parent_instance;
	DtkListBase *base; /* borrowed */
	guint position;
	gboolean bound;
	gboolean selected;
	gboolean selectable;
	gboolean activatable;
	gboolean focusable;
	gboolean keep;
	int height;
	GtkWidget *content; /* child of this row widget, owned via parent */
	GtkWidget *section_header; /* optional section header host (ListView) */
	GtkListHeader *list_header; /* owned section header binding object */
	gboolean header_bound;
	gpointer content_data;
	GtkGesture *click_gesture; /* borrowed, owned by controller list */
	gboolean drag_scroll_active;
	gboolean drag_scroll_moved;
	double drag_scroll_start_y;
	double drag_scroll_start_value;
	double drag_scroll_velocity;
	gint64 drag_scroll_last_time;
};

struct _DtkListBase {
	GtkWidget parent_instance;
};

typedef struct {
	/* Row content hooks (subclass). */
	GtkWidget *(*row_create_content)(DtkListBase *self, DtkListRow *row);
	void (*row_bind)(DtkListBase *self, DtkListRow *row, guint position,
			 gpointer item);
	void (*row_unbind)(DtkListBase *self, DtkListRow *row);
	void (*row_teardown)(DtkListBase *self, DtkListRow *row);
	void (*row_query_flags)(DtkListBase *self, DtkListRow *row);
	void (*row_set_selected)(DtkListBase *self, DtkListRow *row, gboolean selected);
	gboolean (*row_is_activatable)(DtkListBase *self, DtkListRow *row);
	gboolean (*row_is_activatable_at)(DtkListBase *self, guint position);

	/* Geometry/header hooks (subclass). */
	void (*update_geometry)(DtkListBase *self, int content_width, int viewport_width);
	int (*get_header_height)(DtkListBase *self);
	int (*get_min_width)(DtkListBase *self);
	int (*get_nat_width)(DtkListBase *self);
	void (*snapshot_extra)(DtkListBase *self, GtkSnapshot *snapshot, int x, int y, int w,
			       int h);
	gboolean (*key_extra)(DtkListBase *self, guint keyval, GdkModifierType modifiers);
	void (*dispose_extra)(DtkListBase *self);
} DtkListBaseHooks;

struct _DtkListBaseClass {
	GtkWidgetClass parent_class;
};

DTK_PUBLIC GType dtk_list_base_get_type(void);
DTK_PUBLIC GType dtk_list_row_get_type(void);

DtkListRow *dtk_list_row_new(DtkListBase *base);

void dtk_list_base_set_model_internal(DtkListBase *self, GtkSelectionModel *model);
GtkSelectionModel *dtk_list_base_get_model_internal(DtkListBase *self);
void dtk_list_base_set_single_click_internal(DtkListBase *self, gboolean single_click);
gboolean dtk_list_base_get_single_click_internal(DtkListBase *self);
void dtk_list_base_set_show_separators_internal(DtkListBase *self, gboolean show);
gboolean dtk_list_base_get_show_separators_internal(DtkListBase *self);
void dtk_list_base_scroll_to_internal(DtkListBase *self, guint pos, GtkListScrollFlags flags,
				      GtkScrollInfo *scroll);
void dtk_list_base_set_header_widget(DtkListBase *self, GtkWidget *header);
void dtk_list_base_reset_heights(DtkListBase *self);
void dtk_list_base_rebuild_rows(DtkListBase *self);
void dtk_list_base_request_relayout(DtkListBase *self);
void dtk_list_base_activate_position(DtkListBase *self, guint pos);
void dtk_list_base_select_position(DtkListBase *self, guint pos, gboolean unselect_rest);
gboolean dtk_list_base_position_selected(DtkListBase *self, guint pos);
void dtk_list_base_set_cursor(DtkListBase *self, guint pos);
guint dtk_list_base_get_cursor(DtkListBase *self);
guint dtk_list_base_n_items(DtkListBase *self);
guint dtk_list_base_get_active_row_count(DtkListBase *self);
guint dtk_list_base_get_pool_row_count(DtkListBase *self);
void dtk_list_base_refresh_selection(DtkListBase *self);
void dtk_list_base_set_hooks(DtkListBase *self, const DtkListBaseHooks *hooks);
DtkListRow *dtk_list_base_find_active_row(DtkListBase *self, guint position);

/* ListItem / cell helpers used by subclasses. */
struct _DtkListCell {
	GtkWidget parent_instance;
	GtkListItem *listitem; /* owned */
};
typedef struct _DtkListCell DtkListCell;
GType dtk_list_cell_get_type(void);
#define DTK_TYPE_LIST_CELL (dtk_list_cell_get_type())
GtkWidget *dtk_list_cell_new(GtkListItem *listitem);
GtkListItem *dtk_list_cell_get_listitem(DtkListCell *self);
void dtk_list_cell_set_listitem(DtkListCell *self, GtkListItem *listitem);

/* GtkListHeader internal helpers. */
GtkListHeader *dtk_list_header_new_internal(void);
void dtk_list_header_set_parent_widget(GtkListHeader *self, GtkWidget *parent_widget);
void dtk_list_header_update_internal(GtkListHeader *self, gpointer item, guint start,
				     guint end);
GType dtk_list_header_host_get_type(void);
GtkWidget *dtk_list_header_host_new(void);

/* GtkListItem internal setters. */
void dtk_list_item_set_parent_widget(GtkListItem *self, GtkWidget *parent_widget);
void dtk_list_item_set_item_internal(GtkListItem *self, gpointer item);
void dtk_list_item_set_position_internal(GtkListItem *self, guint position);
void dtk_list_item_set_selected_internal(GtkListItem *self, gboolean selected);
void dtk_list_item_reset_flags_internal(GtkListItem *self);

/* GtkListItemFactory virtual call helpers. */
void dtk_list_item_factory_setup(GtkListItemFactory *self, GObject *list_item);
void dtk_list_item_factory_bind(GtkListItemFactory *self, GObject *list_item);
void dtk_list_item_factory_unbind(GtkListItemFactory *self, GObject *list_item);
void dtk_list_item_factory_teardown(GtkListItemFactory *self, GObject *list_item);

/* GtkColumnViewSorter hooks. */
void dtk_column_view_sorter_set_primary(GtkColumnViewSorter *self,
					GtkColumnViewColumn *column, GtkSortType order);
void dtk_column_view_sorter_column_changed(GtkColumnViewSorter *self,
					   GtkColumnViewColumn *column);

/* GtkColumnViewColumn internal accessors. */
void dtk_column_view_column_set_view_internal(GtkColumnViewColumn *self,
					      GtkColumnView *view);
GtkListItemFactory *dtk_column_view_column_get_factory_internal(GtkColumnViewColumn *self);
int dtk_column_view_column_get_measured_width(GtkColumnViewColumn *self);
void dtk_column_view_column_set_measured_width(GtkColumnViewColumn *self, int width);
void dtk_column_view_column_changed(GtkColumnViewColumn *column, int change_kind);
void dtk_column_view_column_set_view_internal(GtkColumnViewColumn *self,
					      GtkColumnView *view);

G_END_DECLS

#endif /* DTK_LISTBASE_PRIVATE_H */
