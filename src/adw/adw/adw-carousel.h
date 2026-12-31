/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK AdwCarousel widget. */
#ifndef __ADW_CAROUSEL_H__
#define __ADW_CAROUSEL_H__

#if !defined(_ADWAITA_INSIDE) && !defined(ADWAITA_COMPILATION)
#error "Only <adwaita.h> can be included directly."
#endif

#include "adw-version.h"

#include <gtk/gtk.h>

#include "adw-spring-params.h"

/**
 * SECTION:adw-carousel
 * @title: AdwCarousel
 * @short_description: Horizontally swipeable page container
 *
 * Horizontally swipeable page container.
 */

G_BEGIN_DECLS

/**
 * ADW_TYPE_CAROUSEL:
 *
 * Gets the #GType of #AdwCarousel.
 *
 * Since: 1.0
 */
#define ADW_TYPE_CAROUSEL (adw_carousel_get_type())
/**
 * adw_carousel_get_type:
 *
 * Returns the #GType of #AdwCarousel.
 *
 * Returns: the #GType
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL GType adw_carousel_get_type(void);
/**
 * AdwCarousel:
 *
 * A paginated scrolling widget with swipe/drag navigation. CSS node name
 * is `carousel`. Pages switch immediately or after pointer drag; spring
 * animations are not implemented in part 1.
 *
 * Since: 1.0
 */
G_DECLARE_FINAL_TYPE(AdwCarousel, adw_carousel, ADW, CAROUSEL, GtkWidget)

/**
 * adw_carousel_new:
 *
 * Creates a new #AdwCarousel.
 *
 * Returns: (transfer none): a new floating widget
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL GtkWidget *adw_carousel_new(void) G_GNUC_WARN_UNUSED_RESULT;
/**
 * adw_carousel_prepend:
 * @self: an #AdwCarousel
 * @child: the page widget
 *
 * Prepends a page.
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL void adw_carousel_prepend(AdwCarousel *self, GtkWidget *child);
/**
 * adw_carousel_append:
 * @self: an #AdwCarousel
 * @child: the page widget
 *
 * Appends a page.
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL void adw_carousel_append(AdwCarousel *self, GtkWidget *child);
/**
 * adw_carousel_insert:
 * @self: an #AdwCarousel
 * @child: the page widget
 * @position: the insertion position
 *
 * Inserts a page at @position.
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL void adw_carousel_insert(AdwCarousel *self, GtkWidget *child,
					      int position);
/**
 * adw_carousel_reorder:
 * @self: an #AdwCarousel
 * @child: the page widget
 * @position: the new position
 *
 * Moves @child to @position.
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL void adw_carousel_reorder(AdwCarousel *self, GtkWidget *child,
					       int position);
/**
 * adw_carousel_remove:
 * @self: an #AdwCarousel
 * @child: the page widget
 *
 * Removes @child.
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL void adw_carousel_remove(AdwCarousel *self, GtkWidget *child);
/**
 * adw_carousel_scroll_to:
 * @self: an #AdwCarousel
 * @widget: a page in @self
 * @animate: whether to animate
 *
 * Scrolls to @widget. DTK switches immediately; @animate is ignored.
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL void adw_carousel_scroll_to(AdwCarousel *self, GtkWidget *widget,
						 gboolean animate);
/**
 * adw_carousel_get_nth_page:
 * @self: an #AdwCarousel
 * @n: the page index
 *
 * Gets the page at @n.
 *
 * Returns: (transfer none) (nullable): the page widget
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL GtkWidget *adw_carousel_get_nth_page(AdwCarousel *self, guint n);
/**
 * adw_carousel_get_n_pages:
 * @self: an #AdwCarousel
 *
 * Gets the number of pages.
 *
 * Returns: the page count
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL guint adw_carousel_get_n_pages(AdwCarousel *self);
/**
 * adw_carousel_get_position:
 * @self: an #AdwCarousel
 *
 * Gets the current scroll position in pages.
 *
 * Returns: the position
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL double adw_carousel_get_position(AdwCarousel *self);
/**
 * adw_carousel_get_interactive:
 * @self: an #AdwCarousel
 *
 * Gets whether the carousel can be navigated.
 *
 * Returns: %TRUE if interactive
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL gboolean adw_carousel_get_interactive(AdwCarousel *self);
/**
 * adw_carousel_set_interactive:
 * @self: an #AdwCarousel
 * @interactive: whether navigation is allowed
 *
 * Sets whether the carousel can be navigated.
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL void adw_carousel_set_interactive(AdwCarousel *self,
						       gboolean interactive);
/**
 * adw_carousel_get_spacing:
 * @self: an #AdwCarousel
 *
 * Gets spacing between pages.
 *
 * Returns: the spacing in pixels
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL guint adw_carousel_get_spacing(AdwCarousel *self);
/**
 * adw_carousel_set_spacing:
 * @self: an #AdwCarousel
 * @spacing: the spacing in pixels
 *
 * Sets spacing between pages.
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL void adw_carousel_set_spacing(AdwCarousel *self, guint spacing);
/**
 * adw_carousel_get_scroll_params:
 * @self: an #AdwCarousel
 *
 * Gets the spring parameters used for scrolling.
 *
 * Returns: (transfer none) (nullable): the #AdwSpringParams
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL AdwSpringParams *adw_carousel_get_scroll_params(AdwCarousel *self);
/**
 * adw_carousel_set_scroll_params:
 * @self: an #AdwCarousel
 * @params: (nullable): #AdwSpringParams
 *
 * Sets the spring parameters used for scrolling (stored only).
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL void adw_carousel_set_scroll_params(AdwCarousel *self,
							 AdwSpringParams *params);
/**
 * adw_carousel_get_allow_mouse_drag:
 * @self: an #AdwCarousel
 *
 * Gets whether mouse dragging is allowed.
 *
 * Returns: %TRUE if mouse drag is allowed
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL gboolean adw_carousel_get_allow_mouse_drag(AdwCarousel *self);
/**
 * adw_carousel_set_allow_mouse_drag:
 * @self: an #AdwCarousel
 * @allow_mouse_drag: whether to allow mouse dragging
 *
 * Sets whether mouse dragging is allowed.
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL void adw_carousel_set_allow_mouse_drag(AdwCarousel *self,
							    gboolean allow_mouse_drag);
/**
 * adw_carousel_get_allow_scroll_wheel:
 * @self: an #AdwCarousel
 *
 * Gets whether scroll wheel navigation is allowed.
 *
 * Returns: %TRUE if allowed
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL gboolean adw_carousel_get_allow_scroll_wheel(AdwCarousel *self);
/**
 * adw_carousel_set_allow_scroll_wheel:
 * @self: an #AdwCarousel
 * @allow_scroll_wheel: whether to allow scroll wheel navigation
 *
 * Sets whether scroll wheel navigation is allowed (stored; DTK widgets do
 * not yet receive scroll events).
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL void adw_carousel_set_allow_scroll_wheel(AdwCarousel *self,
							      gboolean allow_scroll_wheel);
/**
 * adw_carousel_get_allow_long_swipes:
 * @self: an #AdwCarousel
 *
 * Gets whether long swipes across multiple pages are allowed.
 *
 * Returns: %TRUE if allowed
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL gboolean adw_carousel_get_allow_long_swipes(AdwCarousel *self);
/**
 * adw_carousel_set_allow_long_swipes:
 * @self: an #AdwCarousel
 * @allow_long_swipes: whether to allow long swipes
 *
 * Sets whether long swipes across multiple pages are allowed.
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL void adw_carousel_set_allow_long_swipes(AdwCarousel *self,
							     gboolean allow_long_swipes);
/**
 * adw_carousel_get_reveal_duration:
 * @self: an #AdwCarousel
 *
 * Gets the reveal animation duration.
 *
 * Returns: the duration in milliseconds
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL guint adw_carousel_get_reveal_duration(AdwCarousel *self);
/**
 * adw_carousel_set_reveal_duration:
 * @self: an #AdwCarousel
 * @reveal_duration: the duration in milliseconds
 *
 * Sets the reveal animation duration (stored only).
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL void adw_carousel_set_reveal_duration(AdwCarousel *self,
							   guint reveal_duration);

G_END_DECLS

#endif /* __ADW_CAROUSEL_H__ */
