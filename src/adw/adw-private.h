/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK Adwaita shared private helpers. */
#ifndef DTK_ADW_PRIVATE_H
#define DTK_ADW_PRIVATE_H

#include <adwaita.h>

#include "gtk-private.h"
#include "gtk-widgets-private.h"
#include "gtk-action-private.h"
#include "gtk-keyboard-private.h"

#include <math.h>
#include <string.h>

G_BEGIN_DECLS

/* Convert a length in AdwLengthUnit to integer pixels using widget scale. */
int dtk_adw_unit_to_px(AdwLengthUnit unit, double value, GtkWidget *widget);

/* Queue both resize and redraw on a widget. */
void dtk_adw_queue_update(GtkWidget *widget);
void dtk_adw_builder_init(void);

/* Create a non-interactive GtkLabel with optional CSS class. */
GtkWidget *dtk_adw_label_new(const char *text, const char *css_class);
/* Create a GtkImage for icon_name (placeholder icon in DTK), or NULL. */
GtkWidget *dtk_adw_image_new(const char *icon_name, int pixel_size,
			     const char *css_class);

/* Remove HTML-like markup tags for plain text rendering. */
char *dtk_adw_strip_markup(const char *markup);

/* Avatar helpers. */
GdkRGBA dtk_adw_avatar_color(const char *text);
char *dtk_adw_avatar_initials(const char *text);
void dtk_adw_paint_avatar(GtkSnapshot *snapshot, int width, int height, const char *text,
			  gboolean show_initials, GdkPaintable *custom_image,
			  const char *icon_name);

/* Set/unset a single CSS class based on a boolean. */
void dtk_adw_set_css_class(GtkWidget *widget, const char *name, gboolean enabled);

/* Weakly remove a stored child pointer when the child is finalized. */
void dtk_adw_weak_ptr(GObject *object, GtkWidget **slot);
void dtk_adw_clear_weak_ptr(GtkWidget **slot);

/* Breakpoint internals (adw-breakpoint.c). */
gboolean dtk_adw_breakpoint_condition_evaluate(AdwBreakpointCondition *condition,
					       double width, double height,
					       double scale);
void dtk_adw_breakpoint_apply(AdwBreakpoint *breakpoint);
void dtk_adw_breakpoint_unapply(AdwBreakpoint *breakpoint);
gboolean dtk_adw_breakpoint_is_applied(AdwBreakpoint *breakpoint);

/* Layout slot internals (adw-multi-layout.c). */
GtkWidget *dtk_adw_layout_slot_get_child(AdwLayoutSlot *slot);
void dtk_adw_layout_slot_set_child(AdwLayoutSlot *slot, GtkWidget *child);

/* Navigation view internals. */
gboolean dtk_adw_navigation_view_can_pop(AdwNavigationView *view);

/* Font/color helpers for themed painting. */

/* Shared drawing helper using widget CSS color when available. */
void dtk_adw_get_foreground(GtkWidget *widget, GdkRGBA *out);

/* Preferences row internals. */
GtkWidget *dtk_adw_entry_row_get_entry(AdwEntryRow *self);

/* Window dialog accessors (adw-dialog.c). */
GListModel *dtk_adw_window_get_dialogs(GtkWindow *window);
AdwDialog *dtk_adw_window_get_visible_dialog(GtkWindow *window);

G_END_DECLS

#endif /* DTK_ADW_PRIVATE_H */

void adw_view_stack_add_page_object(AdwViewStack *self, AdwViewStackPage *page);
