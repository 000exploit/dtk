/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK GtkWidget base class. */
#ifndef __GTK_WIDGET_H__
#define __GTK_WIDGET_H__

#include <gtk/gtktypes.h>
#include <gtk/gtkenums.h>
#include <gtk/gtkaccessible.h>
#include <gdk/gdk.h>

/**
 * SECTION:gtkwidget
 * @title: Widgets
 * @short_description: Base widget class, layout, input and CSS state
 *
 * Base widget class, layout, input and CSS state
 */

G_BEGIN_DECLS

#ifndef DTK_PUBLIC
#define DTK_PUBLIC __attribute__((__visibility__("default")))
#endif

/**
 * GTK_TYPE_WIDGET:
 *
 * Gets the #GType of #GtkWidget.
 *
 * Since: 4.0
 */
#define GTK_TYPE_WIDGET (gtk_widget_get_type())
/**
 * gtk_widget_get_type:
 *
 * Returns the #GType of #GtkWidget.
 *
 * Returns: the #GType of #GtkWidget
 *
 * Since: 4.0
 */
DTK_PUBLIC GType gtk_widget_get_type(void);
G_DECLARE_DERIVABLE_TYPE(GtkWidget, gtk_widget, GTK, WIDGET, GInitiallyUnowned)

/**
 * GtkWidgetClass:
 * @parent_class: parent class
 * @show: shows the widget
 * @hide: hides the widget
 * @map: maps the widget
 * @unmap: unmaps the widget
 * @realize: realizes the widget
 * @unrealize: unrealizes the widget
 * @root: called when the widget becomes rooted
 * @unroot: called when the widget loses its root
 * @size_allocate: allocate children given the widget's own size
 * @state_flags_changed: called when state flags change
 * @direction_changed: called when text direction changes
 * @get_request_mode: preferred size request mode
 * @measure: measure minimum/natural size
 * @mnemonic_activate: activates a mnemonic
 * @grab_focus: grabs keyboard focus
 * @focus: handles focus movement
 * @set_focus_child: sets the focused child
 * @move_focus: moves focus in a direction
 * @keynav_failed: forward key navigation failure
 * @query_tooltip: describes a tooltip at a position
 * @compute_expand: compute effective expand flags
 * @css_changed: called when computed CSS changes
 * @system_setting_changed: called when a system setting changes
 * @snapshot: draw the widget into a snapshot
 * @contains: hit-test in widget-local coordinates
 * @pointer_press: DTK-internal pointer press hook
 * @pointer_release: DTK-internal pointer release hook
 * @pointer_motion: DTK-internal pointer motion hook
 * @pointer_cancel: DTK-internal pointer/touch cancel hook
 * @pointer_press_pre: DTK-internal top-down press capture hook
 * @pointer_press_event: DTK-internal press hook with the triggering #GdkEvent
 * @pointer_motion_event: DTK-internal motion hook with the triggering #GdkEvent
 * @pointer_release_event: DTK-internal release hook with the triggering #GdkEvent
 * @scroll_event: DTK-internal scroll hook with the triggering #GdkEvent
 *
 * Widget class structure. The vfunc list follows upstream GTK 4.24 for the
 * commonly implemented slots; the trailing pointer hooks are DTK-internal
 * input hooks used by the simple event dispatch.
 *
 * Since: 4.0
 */
struct _GtkWidgetClass {
	GInitiallyUnownedClass parent_class;

	void (*show)(GtkWidget *widget);
	void (*hide)(GtkWidget *widget);
	void (*map)(GtkWidget *widget);
	void (*unmap)(GtkWidget *widget);
	void (*realize)(GtkWidget *widget);
	void (*unrealize)(GtkWidget *widget);
	void (*root)(GtkWidget *widget);
	void (*unroot)(GtkWidget *widget);
	void (*size_allocate)(GtkWidget *widget, int width, int height, int baseline);
	void (*state_flags_changed)(GtkWidget *widget, GtkStateFlags previous_state_flags);
	void (*direction_changed)(GtkWidget *widget, GtkTextDirection previous_direction);
	GtkSizeRequestMode (*get_request_mode)(GtkWidget *widget);
	void (*measure)(GtkWidget *widget, GtkOrientation orientation, int for_size,
			int *minimum, int *natural, int *minimum_baseline,
			int *natural_baseline);
	gboolean (*mnemonic_activate)(GtkWidget *widget, gboolean group_cycling);
	gboolean (*grab_focus)(GtkWidget *widget);
	gboolean (*focus)(GtkWidget *widget, GtkDirectionType direction);
	void (*set_focus_child)(GtkWidget *widget, GtkWidget *child);
	void (*move_focus)(GtkWidget *widget, GtkDirectionType direction);
	gboolean (*keynav_failed)(GtkWidget *widget, GtkDirectionType direction);
	gboolean (*query_tooltip)(GtkWidget *widget, int x, int y, gboolean keyboard_tooltip,
				  GtkTooltip *tooltip);
	void (*compute_expand)(GtkWidget *widget, gboolean *hexpand_p, gboolean *vexpand_p);
	void (*css_changed)(GtkWidget *widget, gpointer change);
	void (*system_setting_changed)(GtkWidget *widget, GtkSystemSetting settings);
	void (*snapshot)(GtkWidget *widget, GtkSnapshot *snapshot);
	gboolean (*contains)(GtkWidget *widget, double x, double y);

	/* DTK-internal pointer hooks (bubbling dispatch, not upstream API). */
	gboolean (*pointer_press)(GtkWidget *widget, double x, double y);
	gboolean (*pointer_release)(GtkWidget *widget, double x, double y);
	gboolean (*pointer_motion)(GtkWidget *widget, double x, double y);
	void (*pointer_cancel)(GtkWidget *widget);
	/* DTK-internal top-down pointer press capture hook (root to target):
	 * return TRUE to consume the press before normal bubbling. */
	gboolean (*pointer_press_pre)(GtkWidget *widget, double x, double y);
	/* DTK-internal event-aware input hooks. When set they are preferred over
	 * the legacy coordinate-only hooks above, giving widgets access to
	 * button number, modifiers and scroll deltas. Coordinates are widget
	 * local; the event's surface coordinates are unchanged. */
	gboolean (*pointer_press_event)(GtkWidget *widget, GdkEvent *event, double x,
					double y);
	gboolean (*pointer_motion_event)(GtkWidget *widget, GdkEvent *event, double x,
					 double y);
	gboolean (*pointer_release_event)(GtkWidget *widget, GdkEvent *event, double x,
					  double y);
	gboolean (*scroll_event)(GtkWidget *widget, GdkEvent *event, double x, double y);
};

/* Hierarchy and lifecycle */
/**
 * gtk_widget_set_parent:
 * @widget: a #GtkWidget
 * @parent: the parent widget or surface, or %NULL
 *
 * Sets @parent as the parent widget of @widget.
 *
 * Parenting sinks floating references and queues layout/redraw on the new
 * parent.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_widget_set_parent(GtkWidget *widget, GtkWidget *parent);
/**
 * gtk_widget_unparent:
 * @widget: a #GtkWidget
 *
 * Removes @widget from its current parent.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_widget_unparent(GtkWidget *widget);
/**
 * gtk_widget_get_parent:
 * @widget: a #GtkWidget
 *
 * Returns the parent widget of @widget, or %NULL.
 *
 * Returns: (transfer none) (nullable) the parent #GtkWidget
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkWidget *gtk_widget_get_parent(GtkWidget *widget);
/**
 * gtk_widget_get_root:
 * @widget: a #GtkWidget
 *
 * Returns the root widget of @widget, or %NULL.
 *
 * Returns: (transfer none) (nullable) the root #GtkRoot
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkRoot *gtk_widget_get_root(GtkWidget *widget);
/**
 * gtk_widget_get_native:
 * @widget: a #GtkWidget
 *
 * Returns the native widget for @widget, or %NULL.
 *
 * In DTK a native is the toplevel #GtkWidget itself.
 *
 * Returns: (transfer none) (nullable) the native #GtkNative
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkNative *gtk_widget_get_native(GtkWidget *widget);
/**
 * gtk_widget_map:
 * @widget: a #GtkWidget
 *
 * Maps @widget and, recursively, its children.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_widget_map(GtkWidget *widget);
/**
 * gtk_widget_unmap:
 * @widget: a #GtkWidget
 *
 * Unmaps @widget and, recursively, its children.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_widget_unmap(GtkWidget *widget);
/**
 * gtk_widget_realize:
 * @widget: a #GtkWidget
 *
 * Realizes @widget and its children.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_widget_realize(GtkWidget *widget);
/**
 * gtk_widget_unrealize:
 * @widget: a #GtkWidget
 *
 * Unrealizes @widget and its children.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_widget_unrealize(GtkWidget *widget);
/**
 * gtk_widget_get_realized:
 * @widget: a #GtkWidget
 *
 * Returns whether @widget is realized.
 *
 * Returns: %TRUE if @widget is realized
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gtk_widget_get_realized(GtkWidget *widget);
/**
 * gtk_widget_get_mapped:
 * @widget: a #GtkWidget
 *
 * Returns whether @widget is mapped.
 *
 * Returns: %TRUE if @widget is mapped
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gtk_widget_get_mapped(GtkWidget *widget);
/**
 * gtk_widget_set_visible:
 * @widget: a #GtkWidget
 * @visible: whether the widget should be visible
 *
 * Sets whether @widget is visible.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_widget_set_visible(GtkWidget *widget, gboolean visible);
/**
 * gtk_widget_in_destruction:
 * @widget: a #GtkWidget
 *
 * Returns whether @widget is currently being destroyed.
 *
 * Returns: %TRUE while the widget is in dispose
 */
DTK_PUBLIC gboolean gtk_widget_in_destruction(GtkWidget *widget);

/**
 * gtk_widget_get_visible:
 * @widget: a #GtkWidget
 *
 * Returns whether @widget is visible.
 *
 * Returns: the visibility of @widget
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gtk_widget_get_visible(GtkWidget *widget);
/**
 * gtk_widget_show:
 * @widget: a #GtkWidget
 *
 * Shows @widget by setting it visible.
 *
 * Since: 4.0
 * Deprecated: 4.10
 */
DTK_PUBLIC void gtk_widget_show(GtkWidget *widget) G_GNUC_DEPRECATED;
/**
 * gtk_widget_hide:
 * @widget: a #GtkWidget
 *
 * Hides @widget by clearing its visible flag.
 *
 * Since: 4.0
 * Deprecated: 4.10
 */
DTK_PUBLIC void gtk_widget_hide(GtkWidget *widget) G_GNUC_DEPRECATED;
/**
 * gtk_widget_set_sensitive:
 * @widget: a #GtkWidget
 * @sensitive: whether the widget should be sensitive
 *
 * Sets whether @widget is sensitive.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_widget_set_sensitive(GtkWidget *widget, gboolean sensitive);
/**
 * gtk_widget_get_sensitive:
 * @widget: a #GtkWidget
 *
 * Returns the sensitive flag of @widget.
 *
 * Returns: the sensitivity of @widget
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gtk_widget_get_sensitive(GtkWidget *widget);
/**
 * gtk_widget_is_sensitive:
 * @widget: a #GtkWidget
 *
 * Returns whether @widget is effectively sensitive, including parent
 * sensitivity.
 *
 * Returns: %TRUE if @widget is effectively sensitive, %FALSE otherwise
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gtk_widget_is_sensitive(GtkWidget *widget);
/**
 * gtk_widget_set_can_focus:
 * @widget: a #GtkWidget
 * @can_focus: the can focus flag
 *
 * Sets whether @widget can receive keyboard focus.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_widget_set_can_focus(GtkWidget *widget, gboolean can_focus);
/**
 * gtk_widget_get_can_focus:
 * @widget: a #GtkWidget
 *
 * Returns whether @widget can receive keyboard focus.
 *
 * Returns: %TRUE if @widget can focus
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gtk_widget_get_can_focus(GtkWidget *widget);
/**
 * gtk_widget_set_focusable:
 * @widget: a #GtkWidget
 * @focusable: the focusable flag
 *
 * Sets whether @widget can be focused by focus traversal.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_widget_set_focusable(GtkWidget *widget, gboolean focusable);
/**
 * gtk_widget_get_focusable:
 * @widget: a #GtkWidget
 *
 * Returns whether @widget can be focused by focus traversal.
 *
 * Returns: %TRUE if @widget is focusable
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gtk_widget_get_focusable(GtkWidget *widget);
/**
 * gtk_widget_set_can_target:
 * @widget: a #GtkWidget
 * @can_target: the can target flag
 *
 * Sets whether @widget can be the target of input events.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_widget_set_can_target(GtkWidget *widget, gboolean can_target);
/**
 * gtk_widget_get_can_target:
 * @widget: a #GtkWidget
 *
 * Returns whether @widget can be the target of input events.
 *
 * Returns: %TRUE if @widget can receive input
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gtk_widget_get_can_target(GtkWidget *widget);
/**
 * gtk_widget_grab_focus:
 * @widget: a #GtkWidget
 *
 * Attempts to give keyboard focus to @widget.
 *
 * Returns: %TRUE if focus was gained
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gtk_widget_grab_focus(GtkWidget *widget);
/**
 * gtk_widget_has_focus:
 * @widget: a #GtkWidget
 *
 * Returns whether @widget has keyboard focus.
 *
 * Returns: %TRUE if @widget has focus
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gtk_widget_has_focus(GtkWidget *widget);
/**
 * gtk_widget_add_controller:
 * @widget: a #GtkWidget
 * @controller: (transfer full): a #GtkEventController not yet attached
 *
 * Adds an event controller to @widget. Takes ownership of @controller.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_widget_add_controller(GtkWidget *widget, GtkEventController *controller);
/**
 * gtk_widget_remove_controller:
 * @widget: a #GtkWidget
 * @controller: (transfer none): an attached #GtkEventController
 *
 * Removes @controller from @widget and drops the widget's reference to it.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_widget_remove_controller(GtkWidget *widget, GtkEventController *controller);

/* Layout */
/**
 * gtk_widget_queue_draw:
 * @widget: a #GtkWidget
 *
 * Queues a redraw of @widget.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_widget_queue_draw(GtkWidget *widget);
/**
 * gtk_widget_queue_resize:
 * @widget: a #GtkWidget
 *
 * Queues a resize/layout pass for @widget.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_widget_queue_resize(GtkWidget *widget);
/**
 * gtk_widget_queue_allocate:
 * @widget: a #GtkWidget
 *
 * Queues an allocation pass for @widget.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_widget_queue_allocate(GtkWidget *widget);
/**
 * gtk_widget_measure:
 * @widget: a #GtkWidget
 * @orientation: the #GtkOrientation
 * @for_size: the size to measure for, or -1
 * @minimum: (out) return location for the minimum size
 * @natural: (out) return location for the natural size
 * @minimum_baseline: (out) (nullable) return location for the minimum baseline
 * @natural_baseline: (out) (nullable) return location for the natural baseline
 *
 * Measures @widget along @orientation.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_widget_measure(GtkWidget *widget, GtkOrientation orientation, int for_size,
				   int *minimum, int *natural, int *minimum_baseline,
				   int *natural_baseline);
/**
 * gtk_widget_get_preferred_size:
 * @widget: a #GtkWidget
 * @minimum_size: (out) (nullable) return location for the minimum size
 * @natural_size: (out) (nullable) return location for the natural size
 *
 * Retrieves the minimum and natural sizes of @widget.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_widget_get_preferred_size(GtkWidget *widget, GtkRequisition *minimum_size,
					      GtkRequisition *natural_size);
/**
 * gtk_widget_allocate:
 * @widget: a #GtkWidget
 * @width: the width
 * @height: the height
 * @baseline: the baseline position
 * @transform: (nullable) the transform
 *
 * Allocates @widget with the given size, baseline and optional transform.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_widget_allocate(GtkWidget *widget, int width, int height, int baseline,
				    GskTransform *transform);
/**
 * gtk_widget_size_allocate:
 * @widget: a #GtkWidget
 * @allocation: the allocation to apply
 * @baseline: the baseline position
 *
 * Allocates @widget to @allocation.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_widget_size_allocate(GtkWidget *widget, const GtkAllocation *allocation,
					 int baseline);
/**
 * gtk_widget_get_width:
 * @widget: a #GtkWidget
 *
 * Returns the allocated width of @widget.
 *
 * Returns: the width
 *
 * Since: 4.0
 */
DTK_PUBLIC int gtk_widget_get_width(GtkWidget *widget);
/**
 * gtk_widget_get_height:
 * @widget: a #GtkWidget
 *
 * Returns the allocated height of @widget.
 *
 * Returns: the height
 *
 * Since: 4.0
 */
DTK_PUBLIC int gtk_widget_get_height(GtkWidget *widget);
/**
 * gtk_widget_get_allocation:
 * @widget: a #GtkWidget
 * @allocation: (out) the allocation rectangle
 *
 * Stores the current allocation of @widget in @allocation.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_widget_get_allocation(GtkWidget *widget, GtkAllocation *allocation);
/**
 * gtk_widget_compute_bounds:
 * @widget: a #GtkWidget
 * @target: a #GtkWidget
 * @out_bounds: (out) return location for the bounds
 *
 * Computes the bounds of @widget in @target coordinates.
 *
 * Returns: %TRUE if bounds were computed
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gtk_widget_compute_bounds(const GtkWidget *widget, const GtkWidget *target,
					      graphene_rect_t *out_bounds);
/**
 * gtk_widget_compute_point:
 * @widget: a #GtkWidget
 * @target: a #GtkWidget
 * @point: the point in @widget coordinates
 * @out_point: (out) return location for the transformed point
 *
 * Transforms @point from @widget coordinates into @target coordinates.
 *
 * Returns: %TRUE if the point was transformed
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gtk_widget_compute_transform(GtkWidget *widget, GtkWidget *target,
					       graphene_matrix_t *out_transform);
DTK_PUBLIC gboolean gtk_widget_compute_point(const GtkWidget *widget, const GtkWidget *target,
					     const graphene_point_t *point,
					     graphene_point_t *out_point);
/**
 * gtk_widget_get_request_mode:
 * @widget: a #GtkWidget
 *
 * Returns the #GtkSizeRequestMode of @widget.
 *
 * Returns: (transfer none) the size request mode
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkSizeRequestMode gtk_widget_get_request_mode(GtkWidget *widget);
/**
 * gtk_widget_set_hexpand:
 * @widget: a #GtkWidget
 * @expand: whether to expand
 *
 * Sets whether @widget expands horizontally.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_widget_set_hexpand(GtkWidget *widget, gboolean expand);
/**
 * gtk_widget_get_hexpand:
 * @widget: a #GtkWidget
 *
 * Returns whether @widget expands horizontally.
 *
 * Returns: the horizontal expand setting of @widget
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gtk_widget_get_hexpand(GtkWidget *widget);
/**
 * gtk_widget_set_vexpand:
 * @widget: a #GtkWidget
 * @expand: whether to expand
 *
 * Sets whether @widget expands vertically.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_widget_set_vexpand(GtkWidget *widget, gboolean expand);
/**
 * gtk_widget_get_vexpand:
 * @widget: a #GtkWidget
 *
 * Returns whether @widget expands vertically.
 *
 * Returns: the vertical expand setting of @widget
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gtk_widget_get_vexpand(GtkWidget *widget);
DTK_PUBLIC gboolean gtk_widget_get_hexpand_set(GtkWidget *widget);
DTK_PUBLIC gboolean gtk_widget_get_vexpand_set(GtkWidget *widget);
DTK_PUBLIC void gtk_widget_set_hexpand_set(GtkWidget *widget, gboolean set);
/**
 * gtk_widget_set_halign:
 * @widget: a #GtkWidget
 * @align: the align
 *
 * Sets the horizontal alignment of @widget.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_widget_set_halign(GtkWidget *widget, GtkAlign align);
/**
 * gtk_widget_get_halign:
 * @widget: a #GtkWidget
 *
 * Returns the horizontal alignment of @widget.
 *
 * Returns: (transfer none) the horizontal alignment
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkAlign gtk_widget_get_halign(GtkWidget *widget);
/**
 * gtk_widget_set_valign:
 * @widget: a #GtkWidget
 * @align: the align
 *
 * Sets the vertical alignment of @widget.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_widget_set_valign(GtkWidget *widget, GtkAlign align);
/**
 * gtk_widget_get_valign:
 * @widget: a #GtkWidget
 *
 * Returns the vertical alignment of @widget.
 *
 * Returns: (transfer none) the vertical alignment
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkAlign gtk_widget_get_valign(GtkWidget *widget);
/**
 * gtk_widget_set_size_request:
 * @widget: a #GtkWidget
 * @width: the width
 * @height: the height
 *
 * Sets the minimum size request of @widget.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_widget_set_size_request(GtkWidget *widget, int width, int height);
/**
 * gtk_widget_set_margin_start:
 * @widget: a #GtkWidget
 * @margin: (out) return location for the margin
 *
 * Sets the start margin of @widget.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_widget_set_margin_start(GtkWidget *widget, int margin);
/**
 * gtk_widget_set_margin_end:
 * @widget: a #GtkWidget
 * @margin: (out) return location for the margin
 *
 * Sets the end margin of @widget.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_widget_set_margin_end(GtkWidget *widget, int margin);
/**
 * gtk_widget_set_margin_top:
 * @widget: a #GtkWidget
 * @margin: (out) return location for the margin
 *
 * Sets the top margin of @widget.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_widget_set_margin_top(GtkWidget *widget, int margin);
/**
 * gtk_widget_set_margin_bottom:
 * @widget: a #GtkWidget
 * @margin: (out) return location for the margin
 *
 * Sets the bottom margin of @widget.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_widget_set_margin_bottom(GtkWidget *widget, int margin);
/**
 * gtk_widget_get_margin_start:
 * @widget: a #GtkWidget
 *
 * Returns the start margin of @widget.
 *
 * Returns: the start margin
 *
 * Since: 4.0
 */
DTK_PUBLIC int gtk_widget_get_margin_start(GtkWidget *widget);
/**
 * gtk_widget_get_margin_end:
 * @widget: a #GtkWidget
 *
 * Returns the end margin of @widget.
 *
 * Returns: the end margin
 *
 * Since: 4.0
 */
DTK_PUBLIC int gtk_widget_get_margin_end(GtkWidget *widget);
/**
 * gtk_widget_get_margin_top:
 * @widget: a #GtkWidget
 *
 * Returns the top margin of @widget.
 *
 * Returns: the top margin
 *
 * Since: 4.0
 */
DTK_PUBLIC int gtk_widget_get_margin_top(GtkWidget *widget);
/**
 * gtk_widget_get_margin_bottom:
 * @widget: a #GtkWidget
 *
 * Returns the bottom margin of @widget.
 *
 * Returns: the bottom margin
 *
 * Since: 4.0
 */
DTK_PUBLIC int gtk_widget_get_margin_bottom(GtkWidget *widget);
/**
 * gtk_widget_set_opacity:
 * @widget: a #GtkWidget
 * @opacity: the opacity factor, between 0.0 and 1.0
 *
 * Sets the opacity of @widget.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_widget_set_opacity(GtkWidget *widget, double opacity);
/**
 * gtk_widget_get_opacity:
 * @widget: a #GtkWidget
 *
 * Returns the opacity of @widget.
 *
 * Returns: the opacity
 *
 * Since: 4.0
 */
DTK_PUBLIC double gtk_widget_get_opacity(GtkWidget *widget);

/* Hit testing and state */
/**
 * gtk_widget_contains:
 * @widget: a #GtkWidget
 * @x: the x coordinate
 * @y: the y coordinate
 *
 * Tests whether the point lies inside @widget.
 *
 * Returns: %TRUE if the point is inside @widget
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gtk_widget_contains(GtkWidget *widget, double x, double y);
/**
 * gtk_widget_pick:
 * @widget: a #GtkWidget
 * @x: the x coordinate
 * @y: the y coordinate
 * @flags: the flags
 *
 * Finds the deepest pickable widget at the given position.
 *
 * Children are tested in reverse paint order. By default invisible,
 * insensitive and non-targetable widgets are skipped unless @flags requests
 * them.
 *
 * Returns: (transfer none) (nullable) the picked #GtkWidget
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkWidget *gtk_widget_pick(GtkWidget *widget, double x, double y,
				      GtkPickFlags flags);
/**
 * gtk_widget_set_state_flags:
 * @widget: a #GtkWidget
 * @flags: the flags
 * @clear: whether to clear the flags
 *
 * Sets state flags on @widget, optionally clearing other flags first.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_widget_set_state_flags(GtkWidget *widget, GtkStateFlags flags,
					   gboolean clear);
/**
 * gtk_widget_unset_state_flags:
 * @widget: a #GtkWidget
 * @flags: the flags
 *
 * Clears the given state flags on @widget.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_widget_unset_state_flags(GtkWidget *widget, GtkStateFlags flags);
/**
 * gtk_widget_get_state_flags:
 * @widget: a #GtkWidget
 *
 * Returns the state flags of @widget.
 *
 * Returns: (transfer none) the state flags
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkStateFlags gtk_widget_get_state_flags(GtkWidget *widget);
/**
 * gtk_widget_set_css_name:
 * @widget: a #GtkWidget
 * @name: the name
 *
 * Sets the CSS element name of @widget.
 *
 * Since: 4.24
 */
DTK_PUBLIC void gtk_widget_set_css_name(GtkWidget *widget, const char *name);
/**
 * gtk_widget_get_css_name:
 * @widget: a #GtkWidget
 *
 * Returns the CSS element name of @widget.
 *
 * Returns: (transfer none) the string
 *
 * Since: 4.0
 */
DTK_PUBLIC const char *gtk_widget_get_css_name(GtkWidget *widget);
/**
 * gtk_widget_set_name:
 * @widget: a #GtkWidget
 * @name: the name
 *
 * Sets the widget name of @widget, used as a CSS #id selector.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_widget_set_name(GtkWidget *widget, const char *name);
/**
 * gtk_widget_get_name:
 * @widget: a #GtkWidget
 *
 * Returns the widget name of @widget, falling back to its type name.
 *
 * Returns: (transfer none) the string
 *
 * Since: 4.0
 */
DTK_PUBLIC const char *gtk_widget_get_name(GtkWidget *widget);
/**
 * gtk_widget_add_css_class:
 * @widget: a #GtkWidget
 * @css_class: the CSS class name
 *
 * Adds a CSS class to @widget.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_widget_add_css_class(GtkWidget *widget, const char *css_class);
/**
 * gtk_widget_remove_css_class:
 * @widget: a #GtkWidget
 * @css_class: the CSS class name
 *
 * Removes a CSS class from @widget.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_widget_remove_css_class(GtkWidget *widget, const char *css_class);
/**
 * gtk_widget_has_css_class:
 * @widget: a #GtkWidget
 * @css_class: the CSS class name
 *
 * Returns whether @widget has the given CSS class.
 *
 * Returns: %TRUE if @widget has the class
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gtk_widget_has_css_class(GtkWidget *widget, const char *css_class);
/**
 * gtk_widget_get_color:
 * @widget: a #GtkWidget
 * @color: (out) the color
 *
 * Stores the computed foreground color of @widget in @color.
 *
 * Since: 4.10
 */
DTK_PUBLIC void gtk_widget_get_color(GtkWidget *widget, GdkRGBA *color);
#ifndef __GTK_STYLE_CONTEXT_TYPE_DEFINED__
#define __GTK_STYLE_CONTEXT_TYPE_DEFINED__
typedef struct _GtkStyleContext GtkStyleContext;
#endif
/**
 * gtk_widget_get_style_context:
 * @widget: a #GtkWidget
 *
 * Returns a #GtkStyleContext compatibility object for @widget.
 *
 * Returns: (transfer none) a #GtkStyleContext
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkStyleContext *gtk_widget_get_style_context(GtkWidget *widget);
/**
 * gtk_widget_get_display:
 * @widget: a #GtkWidget
 *
 * Returns the #GdkDisplay of @widget, or %NULL.
 *
 * Returns: (transfer none) (nullable) the #GdkDisplay
 *
 * Since: 4.0
 */
DTK_PUBLIC GdkDisplay *gtk_widget_get_display(GtkWidget *widget);
/**
 * gtk_widget_get_frame_clock:
 * @widget: a #GtkWidget
 *
 * Returns the #GdkFrameClock of @widget, or %NULL.
 *
 * Returns: (transfer none) (nullable) the #GdkFrameClock
 *
 * Since: 4.0
 */
DTK_PUBLIC GdkFrameClock *gtk_widget_get_frame_clock(GtkWidget *widget);
/**
 * gtk_widget_class_set_css_name:
 * @widget_class: a #GtkWidgetClass
 * @name: the name
 *
 * Sets the CSS element name for the class.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_widget_class_set_css_name(GtkWidgetClass *widget_class, const char *name);
DTK_PUBLIC void gtk_widget_class_set_accessible_role(GtkWidgetClass *widget_class, GtkAccessibleRole role);
/**
 * gtk_widget_class_get_css_name:
 * @widget_class: a #GtkWidgetClass
 *
 * Returns the CSS element name for the class.
 *
 * Returns: (transfer none) the string
 *
 * Since: 4.0
 */
DTK_PUBLIC const char *gtk_widget_class_get_css_name(GtkWidgetClass *widget_class);
/**
 * gtk_widget_snapshot_child:
 * @widget: a #GtkWidget
 * @child: the child node or widget
 * @snapshot: a #GtkSnapshot
 *
 * Snapshots @child into @snapshot as part of @widget rendering.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_widget_snapshot_child(GtkWidget *widget, GtkWidget *child,
					  GtkSnapshot *snapshot);

/* Template support (minimal GtkBuilder subset; see gtkwidget.c). */
DTK_PUBLIC void gtk_widget_class_set_template(GtkWidgetClass *widget_class, GBytes *template_bytes);
DTK_PUBLIC void gtk_widget_class_set_template_from_resource(GtkWidgetClass *widget_class,
							    const char *resource_name);
DTK_PUBLIC void gtk_widget_class_bind_template_child_full(GtkWidgetClass *widget_class,
							  const char *name,
							  gboolean internal_child,
							  gssize struct_offset);
DTK_PUBLIC void gtk_widget_class_bind_template_callback_full(GtkWidgetClass *widget_class,
							     const char *callback_name,
							     GCallback callback_symbol);
DTK_PUBLIC void gtk_widget_init_template(GtkWidget *widget);
#ifndef gtk_widget_class_bind_template_child
#define gtk_widget_class_bind_template_child(widget_class, TypeName, member_name) \
	gtk_widget_class_bind_template_child_full(widget_class, #member_name, FALSE, \
						  G_STRUCT_OFFSET(TypeName, member_name))
#endif
#ifndef gtk_widget_class_bind_template_child_private
#define gtk_widget_class_bind_template_child_private(widget_class, TypeName, member_name) \
	gtk_widget_class_bind_template_child_full(widget_class, #member_name, TRUE, \
						  G_PRIVATE_OFFSET(TypeName, member_name))
#endif
#ifndef gtk_widget_class_bind_template_callback
#define gtk_widget_class_bind_template_callback(widget_class, callback) \
	gtk_widget_class_bind_template_callback_full(widget_class, #callback, \
						     G_CALLBACK(callback))
#endif

/**
 * gtk_widget_dispose_template:
 * @widget: a #GtkWidget
 * @widget_type: the #GType of the template class
 *
 * Disposes template children and template objects created by
 * gtk_widget_init_template().  Call this from the widget dispose handler
 * before dropping references held by the instance.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_widget_dispose_template(GtkWidget *widget, GType widget_type);

DTK_PUBLIC GtkWidget *gtk_widget_get_template_child(GtkWidget *widget, GType widget_type,
						    const char *name);
DTK_PUBLIC void gtk_widget_set_vexpand_set(GtkWidget *widget, gboolean set);
DTK_PUBLIC void gtk_widget_get_size_request(GtkWidget *widget, int *width, int *height);
DTK_PUBLIC gboolean gtk_widget_keynav_failed(GtkWidget *widget, GtkDirectionType direction);
DTK_PUBLIC GtkLayoutManager *gtk_widget_get_layout_manager(GtkWidget *widget);
DTK_PUBLIC void gtk_widget_set_layout_manager(GtkWidget *widget, GtkLayoutManager *layout_manager);
/**
 * gtk_widget_class_set_layout_manager_type:
 * @widget_class: a #GtkWidgetClass
 * @type: a #GtkLayoutManager subclass type
 *
 * Sets the default layout manager type created for instances of the class.
 */
DTK_PUBLIC void gtk_widget_class_set_layout_manager_type(GtkWidgetClass *widget_class, GType type);


/* Internal helpers shared between DTK widget implementations. */
/**
 * dtk_widget_snapshot:
 * @widget: a #GtkWidget
 * @snapshot: a #GtkSnapshot
 *
 * Snapshots @widget into @snapshot.
 *
 * This is an internal DTK helper shared between widget implementations.
 *
 * Since: 4.24
 */
DTK_PUBLIC void dtk_widget_snapshot(GtkWidget *widget, GtkSnapshot *snapshot);
/**
 * dtk_widget_get_children:
 * @widget: a #GtkWidget
 *
 * Returns the child list of @widget.
 *
 * This is an internal DTK helper; the returned #GList is owned by @widget.
 *
 * Returns: (transfer none) the child #GList
 *
 * Since: 4.24
 */
GList *dtk_widget_get_children(GtkWidget *widget);

/* Child iteration, focus and interaction helpers (GTK interaction batch). */
/**
 * gtk_widget_get_first_child:
 * @widget: a #GtkWidget
 *
 * Returns the first child of @widget, or %NULL.
 *
 * Returns: (transfer none) (nullable): the first child
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkWidget *gtk_widget_get_first_child(GtkWidget *widget);
/**
 * gtk_widget_get_last_child:
 * @widget: a #GtkWidget
 *
 * Returns the last child of @widget, or %NULL.
 *
 * Returns: (transfer none) (nullable): the last child
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkWidget *gtk_widget_get_last_child(GtkWidget *widget);
/**
 * gtk_widget_get_next_sibling:
 * @widget: a #GtkWidget
 *
 * Returns the next sibling of @widget, or %NULL.
 *
 * Returns: (transfer none) (nullable): the next sibling
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkWidget *gtk_widget_get_next_sibling(GtkWidget *widget);
/**
 * gtk_widget_get_prev_sibling:
 * @widget: a #GtkWidget
 *
 * Returns the previous sibling of @widget, or %NULL.
 *
 * Returns: (transfer none) (nullable): the previous sibling
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkWidget *gtk_widget_get_prev_sibling(GtkWidget *widget);
/**
 * gtk_widget_get_ancestor:
 * @widget: a #GtkWidget
 * @widget_type: an ancestor #GType
 *
 * Finds the first ancestor of @widget of type @widget_type.
 *
 * Returns: (transfer none) (nullable): the ancestor widget
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkWidget *gtk_widget_get_ancestor(GtkWidget *widget, GType widget_type);
/**
 * gtk_widget_is_ancestor:
 * @widget: a #GtkWidget
 * @ancestor: another #GtkWidget
 *
 * Determines whether @widget is inside @ancestor.
 *
 * Returns: %TRUE if @ancestor contains @widget
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gtk_widget_is_ancestor(GtkWidget *widget, GtkWidget *ancestor);
/**
 * gtk_widget_insert_before:
 * @widget: the widget to insert
 * @parent: the parent widget
 * @next_sibling: (nullable): the sibling to insert before
 *
 * Inserts @widget into @parent before @next_sibling.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_widget_insert_before(GtkWidget *widget, GtkWidget *parent,
					 GtkWidget *next_sibling);
/**
 * gtk_widget_insert_after:
 * @widget: the widget to insert
 * @parent: the parent widget
 * @previous_sibling: (nullable): the sibling to insert after
 *
 * Inserts @widget into @parent after @previous_sibling.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_widget_insert_after(GtkWidget *widget, GtkWidget *parent,
					GtkWidget *previous_sibling);
/**
 * gtk_widget_set_child_visible:
 * @widget: a #GtkWidget
 * @child_visible: whether @widget should be visible in its parent
 *
 * Sets whether @widget is mapped and laid out along with its parent.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_widget_set_child_visible(GtkWidget *widget, gboolean child_visible);
/**
 * gtk_widget_get_child_visible:
 * @widget: a #GtkWidget
 *
 * Returns the child-visible setting of @widget.
 *
 * Returns: %TRUE if @widget should be visible in its parent
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gtk_widget_get_child_visible(GtkWidget *widget);
/**
 * gtk_widget_set_tooltip_text:
 * @widget: a #GtkWidget
 * @text: (nullable): the tooltip text
 *
 * Sets the tooltip text of @widget.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_widget_set_tooltip_text(GtkWidget *widget, const char *text);
/**
 * gtk_tooltip_set_text:
 * @tooltip: a #GtkTooltip
 * @text: (nullable): the tooltip text
 *
 * Sets the text displayed by a #GtkTooltip passed to a widget's
 * query-tooltip handler.
 */
DTK_PUBLIC void gtk_tooltip_set_text(GtkTooltip *tooltip, const char *text);
/**
 * gtk_tooltip_set_markup:
 * @tooltip: a #GtkTooltip
 * @markup: (nullable): markup text
 *
 * Sets the tooltip text with markup stripped (DTK renders plain text).
 */
DTK_PUBLIC void gtk_tooltip_set_markup(GtkTooltip *tooltip, const char *markup);

/**
 * gtk_widget_get_tooltip_text:
 * @widget: a #GtkWidget
 *
 * Returns the tooltip text of @widget.
 *
 * Returns: (transfer none) (nullable): the tooltip text
 *
 * Since: 4.0
 */
DTK_PUBLIC const char *gtk_widget_get_tooltip_text(GtkWidget *widget);
/**
 * gtk_widget_set_tooltip_markup:
 * @widget: a #GtkWidget
 * @markup: (nullable): the tooltip markup
 *
 * Sets the tooltip markup of @widget.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_widget_set_tooltip_markup(GtkWidget *widget, const char *markup);
/**
 * gtk_widget_get_tooltip_markup:
 * @widget: a #GtkWidget
 *
 * Returns the tooltip markup of @widget.
 *
 * Returns: (transfer none) (nullable): the tooltip markup
 *
 * Since: 4.0
 */
DTK_PUBLIC const char *gtk_widget_get_tooltip_markup(GtkWidget *widget);
/**
 * gtk_widget_set_has_tooltip:
 * @widget: a #GtkWidget
 * @has_tooltip: whether @widget has a tooltip
 *
 * Sets whether @widget may display a tooltip.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_widget_set_has_tooltip(GtkWidget *widget, gboolean has_tooltip);
/**
 * gtk_widget_get_has_tooltip:
 * @widget: a #GtkWidget
 *
 * Returns whether @widget may display a tooltip.
 *
 * Returns: the has-tooltip flag
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gtk_widget_get_has_tooltip(GtkWidget *widget);
/**
 * gtk_widget_trigger_tooltip_query:
 * @widget: a #GtkWidget
 *
 * Shows the tooltip of @widget immediately when mapped.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_widget_trigger_tooltip_query(GtkWidget *widget);
/**
 * gtk_widget_set_cursor:
 * @widget: a #GtkWidget
 * @cursor: (nullable): a #GdkCursor
 *
 * Sets the cursor of @widget.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_widget_set_cursor(GtkWidget *widget, GdkCursor *cursor);
/**
 * gtk_widget_set_cursor_from_name:
 * @widget: a #GtkWidget
 * @name: (nullable): a cursor name
 *
 * Sets the cursor of @widget from a named cursor shape.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_widget_set_cursor_from_name(GtkWidget *widget, const char *name);
/**
 * gtk_widget_get_cursor:
 * @widget: a #GtkWidget
 *
 * Returns the cursor of @widget.
 *
 * Returns: (transfer none) (nullable): the #GdkCursor
 *
 * Since: 4.0
 */
DTK_PUBLIC GdkCursor *gtk_widget_get_cursor(GtkWidget *widget);
/**
 * gtk_widget_set_direction:
 * @widget: a #GtkWidget
 * @dir: the #GtkTextDirection
 *
 * Sets the text direction of @widget.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_widget_set_accessible_role(GtkWidget *widget, GtkAccessibleRole role);
/**
 * gtk_widget_get_accessible_role:
 * @widget: a #GtkWidget
 *
 * Returns the accessibility role of @widget.
 *
 * Returns: the #GtkAccessibleRole
 * Since: 4.0
 */
DTK_PUBLIC GtkAccessibleRole gtk_widget_get_accessible_role(GtkWidget *widget);

DTK_PUBLIC void gtk_widget_set_direction(GtkWidget *widget, GtkTextDirection dir);
/**
 * gtk_widget_get_direction:
 * @widget: a #GtkWidget
 *
 * Returns the effective text direction of @widget.
 *
 * Returns: the #GtkTextDirection
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkTextDirection gtk_widget_get_direction(GtkWidget *widget);
/**
 * gtk_widget_set_default_direction:
 * @dir: the default #GtkTextDirection
 *
 * Sets the global default text direction.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_widget_set_default_direction(GtkTextDirection dir);
/**
 * gtk_widget_get_default_direction:
 *
 * Returns the global default text direction.
 *
 * Returns: the default #GtkTextDirection
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkTextDirection gtk_widget_get_default_direction(void);
/**
 * gtk_widget_get_scale_factor:
 * @widget: a #GtkWidget
 *
 * Returns the scale factor of the surface displaying @widget.
 *
 * Returns: the integer scale factor, or 1
 *
 * Since: 4.0
 */
DTK_PUBLIC int gtk_widget_get_scale_factor(GtkWidget *widget);
/**
 * gtk_widget_get_clipboard:
 * @widget: a #GtkWidget
 *
 * Returns the clipboard for the display of @widget.
 *
 * Returns: (transfer none) (nullable): the #GdkClipboard
 *
 * Since: 4.0
 */
DTK_PUBLIC GdkClipboard *gtk_widget_get_clipboard(GtkWidget *widget);
/**
 * gtk_widget_set_overflow:
 * @widget: a #GtkWidget
 * @overflow: the #GtkOverflow policy
 *
 * Sets the overflow policy of @widget.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_widget_set_overflow(GtkWidget *widget, GtkOverflow overflow);
/**
 * gtk_widget_get_overflow:
 * @widget: a #GtkWidget
 *
 * Returns the overflow policy of @widget.
 *
 * Returns: the #GtkOverflow policy
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkOverflow gtk_widget_get_overflow(GtkWidget *widget);
/**
 * gtk_widget_get_css_classes:
 * @widget: a #GtkWidget
 *
 * Returns the CSS classes of @widget as a newly allocated string array.
 *
 * Returns: (transfer full) (array zero-terminated=1): the CSS classes
 *
 * Since: 4.0
 */
DTK_PUBLIC char **gtk_widget_get_css_classes(GtkWidget *widget);
/**
 * gtk_widget_set_css_classes:
 * @widget: a #GtkWidget
 * @classes: (array zero-terminated=1): the new CSS classes
 *
 * Replaces the CSS classes of @widget.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_widget_set_css_classes(GtkWidget *widget, const char **classes);
/**
 * gtk_widget_should_layout:
 * @widget: a #GtkWidget
 *
 * Returns whether @widget should contribute to its parent's layout.
 *
 * Returns: %TRUE if @widget should be measured and allocated
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gtk_widget_should_layout(GtkWidget *widget);
/**
 * gtk_widget_is_visible:
 * @widget: a #GtkWidget
 *
 * Returns whether @widget and all of its ancestors are visible.
 *
 * Returns: %TRUE if @widget is effectively visible
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gtk_widget_is_visible(GtkWidget *widget);
/**
 * gtk_widget_is_focus:
 * @widget: a #GtkWidget
 *
 * Returns whether @widget currently has keyboard focus.
 *
 * Returns: %TRUE if @widget has focus
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gtk_widget_is_focus(GtkWidget *widget);
/**
 * gtk_widget_child_focus:
 * @widget: a #GtkWidget
 * @direction: the #GtkDirectionType
 *
 * Moves keyboard focus into @widget in @direction.
 *
 * Returns: %TRUE if focus moved into @widget
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gtk_widget_child_focus(GtkWidget *widget, GtkDirectionType direction);
/**
 * gtk_widget_set_focus_child:
 * @widget: a #GtkWidget
 * @child: (nullable): a child widget
 *
 * Sets the focused child of @widget.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_widget_set_focus_child(GtkWidget *widget, GtkWidget *child);
/**
 * gtk_widget_get_focus_child:
 * @widget: a #GtkWidget
 *
 * Returns the focused child of @widget.
 *
 * Returns: (transfer none) (nullable): the focused child
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkWidget *gtk_widget_get_focus_child(GtkWidget *widget);
/**
 * gtk_widget_activate:
 * @widget: a #GtkWidget
 *
 * Activates @widget if it supports activation.
 *
 * Returns: %TRUE if @widget was activated
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gtk_widget_activate(GtkWidget *widget);
/**
 * gtk_widget_activate_action:
 * @widget: a #GtkWidget
 * @name: the action name
 * @format_string: (nullable): a #GVariant format string
 * @...: arguments for @format_string
 *
 * Activates the named action found on @widget or its ancestors.
 *
 * Returns: %TRUE if the action was activated
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gtk_widget_activate_action(GtkWidget *widget, const char *name,
					       const char *format_string, ...);
/**
 * gtk_widget_activate_action_variant:
 * @widget: a #GtkWidget
 * @name: the action name
 * @args: (nullable): the action parameter
 *
 * Activates an action with a variant parameter.
 *
 * Returns: %TRUE if the action was activated
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gtk_widget_activate_action_variant(GtkWidget *widget, const char *name,
						       GVariant *args);
/**
 * gtk_widget_activate_default:
 * @widget: a #GtkWidget
 *
 * Activates the default.activate action for @widget.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_widget_activate_default(GtkWidget *widget);
/**
 * gtk_widget_insert_action_group:
 * @widget: a #GtkWidget
 * @name: the prefix for actions in @group
 * @group: (nullable): a #GActionGroup
 *
 * Inserts an action group into @widget's actions.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_widget_insert_action_group(GtkWidget *widget, const char *name,
					       GActionGroup *group);
/**
 * gtk_widget_action_set_enabled:
 * @widget: a #GtkWidget
 * @action_name: the action name
 * @enabled: whether the action is enabled
 *
 * Enables or disables an action installed on the widget's class.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_widget_action_set_enabled(GtkWidget *widget, const char *action_name,
					      gboolean enabled);
/**
 * GtkWidgetActionActivateFunc:
 * @widget: the widget that owns the action
 * @action_name: the action name
 * @parameter: (nullable): the action parameter
 *
 * Callback type used with gtk_widget_class_install_action().
 *
 * Since: 4.0
 */
typedef void (*GtkWidgetActionActivateFunc)(GtkWidget *widget, const char *action_name,
					    GVariant *parameter);
/**
 * gtk_widget_class_install_action:
 * @widget_class: a #GtkWidgetClass
 * @action_name: the action name
 * @parameter_type: (nullable): the action parameter #GVariantType string
 * @activate: the activation callback
 *
 * Installs a class action on @widget_class.
 *
 * Since: 4.0
 */
typedef struct _GtkShortcut GtkShortcut;
typedef gboolean (*GtkShortcutFunc)(GtkWidget *widget, GVariant *args, gpointer user_data);
DTK_PUBLIC void gtk_widget_class_add_binding(GtkWidgetClass *widget_class, guint keyval,
					     GdkModifierType mods, GtkShortcutFunc callback,
					     const char *format_string, ...);
DTK_PUBLIC void gtk_widget_class_add_binding_signal(GtkWidgetClass *widget_class, guint keyval,
						    GdkModifierType mods, const char *signal,
						    const char *format_string, ...);
DTK_PUBLIC void gtk_widget_class_add_shortcut(GtkWidgetClass *widget_class,
					      GtkShortcut *shortcut);
DTK_PUBLIC void gtk_widget_class_set_activate_signal(GtkWidgetClass *widget_class,
						     guint signal_id);
DTK_PUBLIC void gtk_widget_class_set_activate_signal_from_name(GtkWidgetClass *widget_class,
							       const char *signal_name);
DTK_PUBLIC void gtk_widget_class_add_binding_action(GtkWidgetClass *widget_class, guint keyval,
					   GdkModifierType mods, const char *action_name,
					   const char *format_string, ...);
DTK_PUBLIC void gtk_widget_class_install_action(GtkWidgetClass *widget_class,
						const char *action_name,
						const char *parameter_type,
						GtkWidgetActionActivateFunc activate);
/**
 * gtk_widget_class_install_property_action:
 * @widget_class: a #GtkWidgetClass
 * @action_name: the action name
 * @property_name: the property bound to the action
 *
 * Installs a property action on @widget_class.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_widget_class_install_property_action(GtkWidgetClass *widget_class,
							 const char *action_name,
							 const char *property_name);
/**
 * gtk_widget_class_query_action:
 * @widget_class: a #GtkWidgetClass
 * @index_: the action index
 * @owner: (out) (nullable): the class that installed the action
 * @action_name: (out) (nullable): the action name
 * @parameter_type: (out) (nullable): the parameter type
 * @property_name: (out) (nullable): the property name for property actions
 *
 * Queries an installed class action by index.
 *
 * Returns: %TRUE if an action exists at @index_
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gtk_widget_class_query_action(GtkWidgetClass *widget_class, guint index_,
						  GType *owner, const char **action_name,
						  const GVariantType **parameter_type,
						  const char **property_name);
/**
 * GtkTickCallback:
 * @widget: the widget
 * @frame_clock: the frame clock of @widget
 * @user_data: data passed to gtk_widget_add_tick_callback()
 *
 * Callback invoked on each frame update for an animation tick.
 *
 * Returns: %G_SOURCE_CONTINUE to keep the callback, %G_SOURCE_REMOVE to stop
 *
 * Since: 4.0
 */
typedef gboolean (*GtkTickCallback)(GtkWidget *widget, GdkFrameClock *frame_clock,
				    gpointer user_data);
/**
 * gtk_widget_add_tick_callback:
 * @widget: a #GtkWidget
 * @callback: the #GtkTickCallback
 * @user_data: data passed to @callback
 * @notify: (nullable): destroy notifier for @user_data
 *
 * Adds a tick callback driven by the widget's frame clock.
 *
 * Returns: a callback id for gtk_widget_remove_tick_callback()
 *
 * Since: 4.0
 */
DTK_PUBLIC guint gtk_widget_add_tick_callback(GtkWidget *widget, GtkTickCallback callback,
					      gpointer user_data, GDestroyNotify notify);
/**
 * gtk_widget_remove_tick_callback:
 * @widget: a #GtkWidget
 * @id: the callback id
 *
 * Removes a tick callback added with gtk_widget_add_tick_callback().
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_widget_remove_tick_callback(GtkWidget *widget, guint id);


DTK_PUBLIC GtkSettings *gtk_widget_get_settings(GtkWidget *widget);
DTK_PUBLIC gboolean gtk_widget_compute_expand(GtkWidget *widget, GtkOrientation orientation);
DTK_PUBLIC void gtk_widget_error_bell(GtkWidget *widget);
DTK_PUBLIC gboolean gtk_widget_mnemonic_activate(GtkWidget *widget, gboolean group_cycling);
DTK_PUBLIC void gtk_widget_set_focus_on_click(GtkWidget *widget, gboolean focus_on_click);
DTK_PUBLIC gboolean gtk_widget_get_focus_on_click(GtkWidget *widget);
DTK_PUBLIC gboolean gtk_widget_get_receives_default(GtkWidget *widget);
DTK_PUBLIC void gtk_widget_set_receives_default(GtkWidget *widget, gboolean receives_default);
DTK_PUBLIC gboolean gtk_widget_has_default(GtkWidget *widget);
DTK_PUBLIC gboolean gtk_widget_has_visible_focus(GtkWidget *widget);
DTK_PUBLIC void gtk_widget_set_limit_events(GtkWidget *widget, gboolean limit_events);
DTK_PUBLIC gboolean gtk_widget_get_limit_events(GtkWidget *widget);
DTK_PUBLIC GListModel *gtk_widget_observe_children(GtkWidget *widget);
DTK_PUBLIC GListModel *gtk_widget_observe_controllers(GtkWidget *widget);
DTK_PUBLIC guint gtk_widget_class_get_activate_signal(GtkWidgetClass *widget_class);
G_END_DECLS

#endif /* __GTK_WIDGET_H__ */
