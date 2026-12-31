/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK AdwNavigationPage and AdwNavigationView. */
#ifndef __ADW_NAVIGATION_VIEW_H__
#define __ADW_NAVIGATION_VIEW_H__

#if !defined(_ADWAITA_INSIDE) && !defined(ADWAITA_COMPILATION)
#error "Only <adwaita.h> can be included directly."
#endif

#include "adw-version.h"

#include <gtk/gtk.h>

/**
 * SECTION:adw-navigation-view
 * @title: AdwNavigationView
 * @short_description: Stack-based navigation container
 *
 * Stack-based navigation container.
 */

G_BEGIN_DECLS

/**
 * ADW_TYPE_NAVIGATION_PAGE:
 *
 * Gets the #GType of #AdwNavigationPage.
 *
 * Since: 1.4
 */
#define ADW_TYPE_NAVIGATION_PAGE (adw_navigation_page_get_type())
/**
 * adw_navigation_page_get_type:
 *
 * Returns the #GType of #AdwNavigationPage.
 *
 * Returns: the #GType
 *
 * Since: 1.4
 */
ADW_AVAILABLE_IN_1_4 GType adw_navigation_page_get_type(void);
/**
 * AdwNavigationPage:
 *
 * A page widget for #AdwNavigationView. It holds a child widget, a title,
 * an optional tag and a can-pop flag.
 *
 * Since: 1.4
 */
G_DECLARE_DERIVABLE_TYPE(AdwNavigationPage, adw_navigation_page, ADW, NAVIGATION_PAGE,
			 GtkWidget)

/**
 * AdwNavigationPageClass:
 * @parent_class: the parent class
 * @showing: called when the page starts showing
 * @shown: called when the page has finished showing
 * @hiding: called when the page starts hiding
 * @hidden: called when the page has finished hiding
 * @padding: reserved for future expansion
 *
 * Class structure of #AdwNavigationPage.
 *
 * Since: 1.4
 */
struct _AdwNavigationPageClass {
	GtkWidgetClass parent_class;

	void (*showing)(AdwNavigationPage *self);
	void (*shown)(AdwNavigationPage *self);
	void (*hiding)(AdwNavigationPage *self);
	void (*hidden)(AdwNavigationPage *self);

	gpointer padding[8];
};

/**
 * adw_navigation_page_new:
 * @child: the page content
 * @title: the page title
 *
 * Creates a new #AdwNavigationPage.
 *
 * Returns: (transfer none): a new floating page
 *
 * Since: 1.4
 */
ADW_AVAILABLE_IN_1_4 AdwNavigationPage *adw_navigation_page_new(GtkWidget *child,
								 const char *title)
	G_GNUC_WARN_UNUSED_RESULT;
/**
 * adw_navigation_page_new_with_tag:
 * @child: the page content
 * @title: the page title
 * @tag: the page tag
 *
 * Creates a new #AdwNavigationPage with a tag.
 *
 * Returns: (transfer none): a new floating page
 *
 * Since: 1.4
 */
ADW_AVAILABLE_IN_1_4 AdwNavigationPage *
adw_navigation_page_new_with_tag(GtkWidget *child, const char *title, const char *tag)
	G_GNUC_WARN_UNUSED_RESULT;
/**
 * adw_navigation_page_get_child:
 * @self: an #AdwNavigationPage
 *
 * Gets the page content.
 *
 * Returns: (transfer none) (nullable): the child widget
 *
 * Since: 1.4
 */
ADW_AVAILABLE_IN_1_4 GtkWidget *adw_navigation_page_get_child(AdwNavigationPage *self);
/**
 * adw_navigation_page_set_child:
 * @self: an #AdwNavigationPage
 * @child: (nullable): the child widget
 *
 * Sets the page content.
 *
 * Since: 1.4
 */
ADW_AVAILABLE_IN_1_4 void adw_navigation_page_set_child(AdwNavigationPage *self,
							 GtkWidget *child);
/**
 * adw_navigation_page_get_tag:
 * @self: an #AdwNavigationPage
 *
 * Gets the page tag.
 *
 * Returns: (transfer none) (nullable): the tag
 *
 * Since: 1.4
 */
ADW_AVAILABLE_IN_1_4 const char *adw_navigation_page_get_tag(AdwNavigationPage *self);
/**
 * adw_navigation_page_set_tag:
 * @self: an #AdwNavigationPage
 * @tag: (nullable): the tag
 *
 * Sets the page tag.
 *
 * Since: 1.4
 */
ADW_AVAILABLE_IN_1_4 void adw_navigation_page_set_tag(AdwNavigationPage *self,
						       const char *tag);
/**
 * adw_navigation_page_get_title:
 * @self: an #AdwNavigationPage
 *
 * Gets the page title.
 *
 * Returns: (transfer none): the title
 *
 * Since: 1.4
 */
ADW_AVAILABLE_IN_1_4 const char *adw_navigation_page_get_title(AdwNavigationPage *self);
/**
 * adw_navigation_page_set_title:
 * @self: an #AdwNavigationPage
 * @title: the title
 *
 * Sets the page title.
 *
 * Since: 1.4
 */
ADW_AVAILABLE_IN_1_4 void adw_navigation_page_set_title(AdwNavigationPage *self,
							 const char *title);
/**
 * adw_navigation_page_get_can_pop:
 * @self: an #AdwNavigationPage
 *
 * Gets whether the page can be popped.
 *
 * Returns: %TRUE if it can be popped
 *
 * Since: 1.4
 */
ADW_AVAILABLE_IN_1_4 gboolean adw_navigation_page_get_can_pop(AdwNavigationPage *self);
/**
 * adw_navigation_page_set_can_pop:
 * @self: an #AdwNavigationPage
 * @can_pop: whether the page can be popped
 *
 * Sets whether the page can be popped.
 *
 * Since: 1.4
 */
ADW_AVAILABLE_IN_1_4 void adw_navigation_page_set_can_pop(AdwNavigationPage *self,
							   gboolean can_pop);

/**
 * ADW_TYPE_NAVIGATION_VIEW:
 *
 * Gets the #GType of #AdwNavigationView.
 *
 * Since: 1.4
 */
#define ADW_TYPE_NAVIGATION_VIEW (adw_navigation_view_get_type())
/**
 * adw_navigation_view_get_type:
 *
 * Returns the #GType of #AdwNavigationView.
 *
 * Returns: the #GType
 *
 * Since: 1.4
 */
ADW_AVAILABLE_IN_1_4 GType adw_navigation_view_get_type(void);
/**
 * AdwNavigationView:
 *
 * A page-based navigation container with a stack of #AdwNavigationPage
 * widgets. Transitions switch immediately in DTK. CSS node name is
 * `navigationview`.
 *
 * Since: 1.4
 */
G_DECLARE_FINAL_TYPE(AdwNavigationView, adw_navigation_view, ADW, NAVIGATION_VIEW, GtkWidget)

/**
 * adw_navigation_view_new:
 *
 * Creates a new #AdwNavigationView.
 *
 * Returns: (transfer none): a new floating widget
 *
 * Since: 1.4
 */
ADW_AVAILABLE_IN_1_4 GtkWidget *adw_navigation_view_new(void) G_GNUC_WARN_UNUSED_RESULT;
/**
 * adw_navigation_view_add:
 * @self: an #AdwNavigationView
 * @page: the page to add
 *
 * Permanently adds @page to @self. The first added page is pushed
 * automatically when the stack is empty.
 *
 * Since: 1.4
 */
ADW_AVAILABLE_IN_1_4 void adw_navigation_view_add(AdwNavigationView *self,
						   AdwNavigationPage *page);
/**
 * adw_navigation_view_remove:
 * @self: an #AdwNavigationView
 * @page: the page to remove
 *
 * Permanently removes @page from @self.
 *
 * Since: 1.4
 */
ADW_AVAILABLE_IN_1_4 void adw_navigation_view_remove(AdwNavigationView *self,
						      AdwNavigationPage *page);
/**
 * adw_navigation_view_find_page:
 * @self: an #AdwNavigationView
 * @tag: the page tag
 *
 * Finds a page by tag.
 *
 * Returns: (transfer none) (nullable): the page
 *
 * Since: 1.4
 */
ADW_AVAILABLE_IN_1_4 AdwNavigationPage *adw_navigation_view_find_page(AdwNavigationView *self,
								       const char *tag);
/**
 * adw_navigation_view_push:
 * @self: an #AdwNavigationView
 * @page: the page to push
 *
 * Pushes @page onto the navigation stack.
 *
 * Since: 1.4
 */
ADW_AVAILABLE_IN_1_4 void adw_navigation_view_push(AdwNavigationView *self,
						    AdwNavigationPage *page);
/**
 * adw_navigation_view_push_by_tag:
 * @self: an #AdwNavigationView
 * @tag: the page tag
 *
 * Pushes the page with @tag if found.
 *
 * Since: 1.4
 */
ADW_AVAILABLE_IN_1_4 void adw_navigation_view_push_by_tag(AdwNavigationView *self,
							   const char *tag);
/**
 * adw_navigation_view_pop:
 * @self: an #AdwNavigationView
 *
 * Pops the visible page if allowed.
 *
 * Returns: %TRUE if a page was popped
 *
 * Since: 1.4
 */
ADW_AVAILABLE_IN_1_4 gboolean adw_navigation_view_pop(AdwNavigationView *self);
/**
 * adw_navigation_view_pop_to_page:
 * @self: an #AdwNavigationView
 * @page: the target page
 *
 * Pops pages until @page is visible.
 *
 * Returns: %TRUE if at least one page was popped
 *
 * Since: 1.4
 */
ADW_AVAILABLE_IN_1_4 gboolean adw_navigation_view_pop_to_page(AdwNavigationView *self,
							       AdwNavigationPage *page);
/**
 * adw_navigation_view_pop_to_tag:
 * @self: an #AdwNavigationView
 * @tag: the target page tag
 *
 * Pops pages until the page with @tag is visible.
 *
 * Returns: %TRUE if at least one page was popped
 *
 * Since: 1.4
 */
ADW_AVAILABLE_IN_1_4 gboolean adw_navigation_view_pop_to_tag(AdwNavigationView *self,
							      const char *tag);
/**
 * adw_navigation_view_replace:
 * @self: an #AdwNavigationView
 * @pages: (array length=n_pages): the new page stack
 * @n_pages: the number of pages
 *
 * Replaces the navigation stack with @pages.
 *
 * Since: 1.4
 */
ADW_AVAILABLE_IN_1_4 void adw_navigation_view_replace(AdwNavigationView *self,
						       AdwNavigationPage **pages,
						       int n_pages);
/**
 * adw_navigation_view_replace_with_tags:
 * @self: an #AdwNavigationView
 * @tags: (array length=n_tags): page tags
 * @n_tags: the number of tags
 *
 * Replaces the navigation stack with pages found by @tags.
 *
 * Since: 1.4
 */
ADW_AVAILABLE_IN_1_4 void adw_navigation_view_replace_with_tags(AdwNavigationView *self,
								 const char *const *tags,
								 int n_tags);
/**
 * adw_navigation_view_get_visible_page:
 * @self: an #AdwNavigationView
 *
 * Gets the visible page.
 *
 * Returns: (transfer none) (nullable): the visible page
 *
 * Since: 1.4
 */
ADW_AVAILABLE_IN_1_4 AdwNavigationPage *
adw_navigation_view_get_visible_page(AdwNavigationView *self);
/**
 * adw_navigation_view_get_visible_page_tag:
 * @self: an #AdwNavigationView
 *
 * Gets the tag of the visible page.
 *
 * Returns: (transfer none) (nullable): the tag
 *
 * Since: 1.7
 */
ADW_AVAILABLE_IN_1_7 const char *
adw_navigation_view_get_visible_page_tag(AdwNavigationView *self);
/**
 * adw_navigation_view_get_previous_page:
 * @self: an #AdwNavigationView
 * @page: a page
 *
 * Gets the page before @page in the navigation stack.
 *
 * Returns: (transfer none) (nullable): the previous page
 *
 * Since: 1.4
 */
ADW_AVAILABLE_IN_1_4 AdwNavigationPage *
adw_navigation_view_get_previous_page(AdwNavigationView *self, AdwNavigationPage *page);
/**
 * adw_navigation_view_get_hhomogeneous:
 * @self: an #AdwNavigationView
 *
 * Gets whether all pages request the same width.
 *
 * Returns: %TRUE if horizontally homogeneous
 *
 * Since: 1.7
 */
ADW_AVAILABLE_IN_1_7 gboolean adw_navigation_view_get_hhomogeneous(AdwNavigationView *self);
/**
 * adw_navigation_view_set_hhomogeneous:
 * @self: an #AdwNavigationView
 * @hhomogeneous: whether to homogenize width
 *
 * Sets whether all pages request the same width.
 *
 * Since: 1.7
 */
ADW_AVAILABLE_IN_1_7 void adw_navigation_view_set_hhomogeneous(AdwNavigationView *self,
								gboolean hhomogeneous);
/**
 * adw_navigation_view_get_vhomogeneous:
 * @self: an #AdwNavigationView
 *
 * Gets whether all pages request the same height.
 *
 * Returns: %TRUE if vertically homogeneous
 *
 * Since: 1.7
 */
ADW_AVAILABLE_IN_1_7 gboolean adw_navigation_view_get_vhomogeneous(AdwNavigationView *self);
/**
 * adw_navigation_view_set_vhomogeneous:
 * @self: an #AdwNavigationView
 * @vhomogeneous: whether to homogenize height
 *
 * Sets whether all pages request the same height.
 *
 * Since: 1.7
 */
ADW_AVAILABLE_IN_1_7 void adw_navigation_view_set_vhomogeneous(AdwNavigationView *self,
								gboolean vhomogeneous);
/**
 * adw_navigation_view_get_animate_transitions:
 * @self: an #AdwNavigationView
 *
 * Gets whether transitions are animated. Stored only; transitions switch
 * immediately in DTK.
 *
 * Returns: %TRUE if animations are enabled
 *
 * Since: 1.4
 */
ADW_AVAILABLE_IN_1_4 gboolean
adw_navigation_view_get_animate_transitions(AdwNavigationView *self);
/**
 * adw_navigation_view_set_animate_transitions:
 * @self: an #AdwNavigationView
 * @animate_transitions: whether to animate
 *
 * Sets whether transitions are animated (stored only).
 *
 * Since: 1.4
 */
ADW_AVAILABLE_IN_1_4 void adw_navigation_view_set_animate_transitions(AdwNavigationView *self,
								       gboolean animate_transitions);
/**
 * adw_navigation_view_get_pop_on_escape:
 * @self: an #AdwNavigationView
 *
 * Gets whether Escape pops the current page. Stored; DTK has no widget key
 * event hook yet.
 *
 * Returns: %TRUE if Escape pops
 *
 * Since: 1.4
 */
ADW_AVAILABLE_IN_1_4 gboolean adw_navigation_view_get_pop_on_escape(AdwNavigationView *self);
/**
 * adw_navigation_view_set_pop_on_escape:
 * @self: an #AdwNavigationView
 * @pop_on_escape: whether Escape pops
 *
 * Sets whether Escape pops the current page.
 *
 * Since: 1.4
 */
ADW_AVAILABLE_IN_1_4 void adw_navigation_view_set_pop_on_escape(AdwNavigationView *self,
								 gboolean pop_on_escape);
/**
 * adw_navigation_view_get_navigation_stack:
 * @self: an #AdwNavigationView
 *
 * Gets a #GListModel containing the pages in the navigation stack.
 *
 * Returns: (transfer full): a #GListModel
 *
 * Since: 1.4
 */
ADW_AVAILABLE_IN_1_4 GListModel *
adw_navigation_view_get_navigation_stack(AdwNavigationView *self);

G_END_DECLS

#endif /* __ADW_NAVIGATION_VIEW_H__ */
