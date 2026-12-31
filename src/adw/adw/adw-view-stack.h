/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK AdwViewStack and AdwViewStackPage. */
#ifndef __ADW_VIEW_STACK_H__
#define __ADW_VIEW_STACK_H__

#if !defined(_ADWAITA_INSIDE) && !defined(ADWAITA_COMPILATION)
#error "Only <adwaita.h> can be included directly."
#endif

#include "adw-version.h"

#include <gtk/gtk.h>

/**
 * SECTION:adw-view-stack
 * @title: AdwViewStack
 * @short_description: Stack of view pages
 *
 * Stack of view pages.
 */

G_BEGIN_DECLS

/**
 * ADW_TYPE_VIEW_STACK_PAGE:
 *
 * Gets the #GType of #AdwViewStackPage.
 *
 * Since: 1.0
 */
#define ADW_TYPE_VIEW_STACK_PAGE (adw_view_stack_page_get_type())
/**
 * adw_view_stack_page_get_type:
 *
 * Returns the #GType of #AdwViewStackPage.
 *
 * Returns: the #GType
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL GType adw_view_stack_page_get_type(void);
/**
 * AdwViewStackPage:
 *
 * Auxiliary object describing a page of an #AdwViewStack.
 *
 * Since: 1.0
 */
G_DECLARE_FINAL_TYPE(AdwViewStackPage, adw_view_stack_page, ADW, VIEW_STACK_PAGE, GObject)

/**
 * adw_view_stack_page_get_child:
 * @self: an #AdwViewStackPage
 *
 * Gets the page child widget.
 *
 * Returns: (transfer none) (nullable): the child widget
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL GtkWidget *adw_view_stack_page_get_child(AdwViewStackPage *self);
/**
 * adw_view_stack_page_get_name:
 * @self: an #AdwViewStackPage
 *
 * Gets the page name.
 *
 * Returns: (transfer none) (nullable): the name
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL const char *adw_view_stack_page_get_name(AdwViewStackPage *self);
/**
 * adw_view_stack_page_set_name:
 * @self: an #AdwViewStackPage
 * @name: (nullable): the name
 *
 * Sets the page name.
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL void adw_view_stack_page_set_name(AdwViewStackPage *self,
							const char *name);
/**
 * adw_view_stack_page_get_title:
 * @self: an #AdwViewStackPage
 *
 * Gets the page title.
 *
 * Returns: (transfer none) (nullable): the title
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL const char *adw_view_stack_page_get_title(AdwViewStackPage *self);
/**
 * adw_view_stack_page_set_title:
 * @self: an #AdwViewStackPage
 * @title: (nullable): the title
 *
 * Sets the page title.
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL void adw_view_stack_page_set_title(AdwViewStackPage *self,
							 const char *title);
/**
 * adw_view_stack_page_get_use_underline:
 * @self: an #AdwViewStackPage
 *
 * Gets whether the title uses underlines.
 *
 * Returns: %TRUE if underlines are used
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL gboolean
adw_view_stack_page_get_use_underline(AdwViewStackPage *self);
/**
 * adw_view_stack_page_set_use_underline:
 * @self: an #AdwViewStackPage
 * @use_underline: whether to use underlines
 *
 * Sets whether the title uses underlines.
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL void adw_view_stack_page_set_use_underline(AdwViewStackPage *self,
								 gboolean use_underline);
/**
 * adw_view_stack_page_get_icon_name:
 * @self: an #AdwViewStackPage
 *
 * Gets the icon name.
 *
 * Returns: (transfer none) (nullable): the icon name
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL const char *adw_view_stack_page_get_icon_name(AdwViewStackPage *self);
/**
 * adw_view_stack_page_set_icon_name:
 * @self: an #AdwViewStackPage
 * @icon_name: (nullable): the icon name
 *
 * Sets the icon name.
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL void adw_view_stack_page_set_icon_name(AdwViewStackPage *self,
							     const char *icon_name);
/**
 * adw_view_stack_page_get_needs_attention:
 * @self: an #AdwViewStackPage
 *
 * Gets whether the page needs attention.
 *
 * Returns: %TRUE if attention is needed
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL gboolean
adw_view_stack_page_get_needs_attention(AdwViewStackPage *self);
/**
 * adw_view_stack_page_set_needs_attention:
 * @self: an #AdwViewStackPage
 * @needs_attention: whether attention is needed
 *
 * Sets whether the page needs attention.
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL void adw_view_stack_page_set_needs_attention(AdwViewStackPage *self,
								   gboolean needs_attention);
/**
 * adw_view_stack_page_get_badge_number:
 * @self: an #AdwViewStackPage
 *
 * Gets the badge number.
 *
 * Returns: the badge number
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL guint adw_view_stack_page_get_badge_number(AdwViewStackPage *self);
/**
 * adw_view_stack_page_set_badge_number:
 * @self: an #AdwViewStackPage
 * @badge_number: the badge number
 *
 * Sets the badge number.
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL void adw_view_stack_page_set_badge_number(AdwViewStackPage *self,
								guint badge_number);
/**
 * adw_view_stack_page_get_visible:
 * @self: an #AdwViewStackPage
 *
 * Gets whether the page is visible.
 *
 * Returns: %TRUE if visible
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL gboolean adw_view_stack_page_get_visible(AdwViewStackPage *self);
/**
 * adw_view_stack_page_set_visible:
 * @self: an #AdwViewStackPage
 * @visible: whether the page is visible
 *
 * Sets whether the page is visible; invisible pages are hidden from view
 * switchers and cannot be selected.
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL void adw_view_stack_page_set_visible(AdwViewStackPage *self,
							   gboolean visible);
/**
 * adw_view_stack_page_get_starts_section:
 * @self: an #AdwViewStackPage
 *
 * Gets whether the page starts a new section.
 *
 * Returns: %TRUE if it starts a section
 *
 * Since: 1.9
 */
ADW_AVAILABLE_IN_1_9 gboolean
adw_view_stack_page_get_starts_section(AdwViewStackPage *self);
/**
 * adw_view_stack_page_set_starts_section:
 * @self: an #AdwViewStackPage
 * @starts_section: whether the page starts a section
 *
 * Sets whether the page starts a new section (stored only).
 *
 * Since: 1.9
 */
ADW_AVAILABLE_IN_1_9 void adw_view_stack_page_set_starts_section(AdwViewStackPage *self,
								  gboolean starts_section);
/**
 * adw_view_stack_page_get_section_title:
 * @self: an #AdwViewStackPage
 *
 * Gets the section title.
 *
 * Returns: (transfer none) (nullable): the section title
 *
 * Since: 1.9
 */
ADW_AVAILABLE_IN_1_9 const char *
adw_view_stack_page_get_section_title(AdwViewStackPage *self);
/**
 * adw_view_stack_page_set_section_title:
 * @self: an #AdwViewStackPage
 * @section_title: (nullable): the section title
 *
 * Sets the section title (stored only).
 *
 * Since: 1.9
 */
ADW_AVAILABLE_IN_1_9 void adw_view_stack_page_set_section_title(AdwViewStackPage *self,
								 const char *section_title);

/**
 * ADW_TYPE_VIEW_STACK:
 *
 * Gets the #GType of #AdwViewStack.
 *
 * Since: 1.0
 */
#define ADW_TYPE_VIEW_STACK (adw_view_stack_get_type())
/**
 * adw_view_stack_get_type:
 *
 * Returns the #GType of #AdwViewStack.
 *
 * Returns: the #GType
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL GType adw_view_stack_get_type(void);
/**
 * AdwViewStack:
 *
 * A stack of pages with one visible page, paired with view switchers. CSS
 * node name is `viewstack`. Transitions switch immediately.
 *
 * Since: 1.0
 */
G_DECLARE_FINAL_TYPE(AdwViewStack, adw_view_stack, ADW, VIEW_STACK, GtkWidget)

/**
 * adw_view_stack_new:
 *
 * Creates a new #AdwViewStack.
 *
 * Returns: (transfer none): a new floating widget
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL GtkWidget *adw_view_stack_new(void) G_GNUC_WARN_UNUSED_RESULT;
/**
 * adw_view_stack_add:
 * @self: an #AdwViewStack
 * @child: the page child widget
 *
 * Adds a page with an automatically generated name.
 *
 * Returns: (transfer none): the new page
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL AdwViewStackPage *adw_view_stack_add(AdwViewStack *self,
							   GtkWidget *child);
/**
 * adw_view_stack_add_named:
 * @self: an #AdwViewStack
 * @child: the page child widget
 * @name: (nullable): the page name
 *
 * Adds a named page.
 *
 * Returns: (transfer none): the new page
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL AdwViewStackPage *adw_view_stack_add_named(AdwViewStack *self,
								 GtkWidget *child,
								 const char *name);
/**
 * adw_view_stack_add_titled:
 * @self: an #AdwViewStack
 * @child: the page child widget
 * @name: (nullable): the page name
 * @title: the page title
 *
 * Adds a named and titled page.
 *
 * Returns: (transfer none): the new page
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL AdwViewStackPage *adw_view_stack_add_titled(AdwViewStack *self,
								  GtkWidget *child,
								  const char *name,
								  const char *title);
/**
 * adw_view_stack_add_titled_with_icon:
 * @self: an #AdwViewStack
 * @child: the page child widget
 * @name: (nullable): the page name
 * @title: the page title
 * @icon_name: the icon name
 *
 * Adds a named, titled page with an icon.
 *
 * Returns: (transfer none): the new page
 *
 * Since: 1.2
 */
ADW_AVAILABLE_IN_1_2 AdwViewStackPage *
adw_view_stack_add_titled_with_icon(AdwViewStack *self, GtkWidget *child, const char *name,
				    const char *title, const char *icon_name);
/**
 * adw_view_stack_remove:
 * @self: an #AdwViewStack
 * @child: the page child widget
 *
 * Removes the page for @child.
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL void adw_view_stack_remove(AdwViewStack *self, GtkWidget *child);
/**
 * adw_view_stack_get_page:
 * @self: an #AdwViewStack
 * @child: a child widget
 *
 * Gets the page for @child.
 *
 * Returns: (transfer none) (nullable): the page
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL AdwViewStackPage *adw_view_stack_get_page(AdwViewStack *self,
								GtkWidget *child);
/**
 * adw_view_stack_get_child_by_name:
 * @self: an #AdwViewStack
 * @name: the page name
 *
 * Gets the child widget with page name @name.
 *
 * Returns: (transfer none) (nullable): the child widget
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL GtkWidget *adw_view_stack_get_child_by_name(AdwViewStack *self,
								  const char *name);
/**
 * adw_view_stack_get_visible_child:
 * @self: an #AdwViewStack
 *
 * Gets the visible child.
 *
 * Returns: (transfer none) (nullable): the visible child
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL GtkWidget *adw_view_stack_get_visible_child(AdwViewStack *self);
/**
 * adw_view_stack_set_visible_child:
 * @self: an #AdwViewStack
 * @child: a child widget
 *
 * Makes @child the visible page.
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL void adw_view_stack_set_visible_child(AdwViewStack *self,
							    GtkWidget *child);
/**
 * adw_view_stack_get_visible_child_name:
 * @self: an #AdwViewStack
 *
 * Gets the visible page name.
 *
 * Returns: (transfer none) (nullable): the name
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL const char *
adw_view_stack_get_visible_child_name(AdwViewStack *self);
/**
 * adw_view_stack_set_visible_child_name:
 * @self: an #AdwViewStack
 * @name: the page name
 *
 * Makes the page named @name visible.
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL void adw_view_stack_set_visible_child_name(AdwViewStack *self,
								 const char *name);
/**
 * adw_view_stack_get_hhomogeneous:
 * @self: an #AdwViewStack
 *
 * Gets whether pages request the same width.
 *
 * Returns: %TRUE if homogeneous horizontally
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL gboolean adw_view_stack_get_hhomogeneous(AdwViewStack *self);
/**
 * adw_view_stack_set_hhomogeneous:
 * @self: an #AdwViewStack
 * @hhomogeneous: whether pages request the same width
 *
 * Sets whether pages request the same width.
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL void adw_view_stack_set_hhomogeneous(AdwViewStack *self,
							   gboolean hhomogeneous);
/**
 * adw_view_stack_get_vhomogeneous:
 * @self: an #AdwViewStack
 *
 * Gets whether pages request the same height.
 *
 * Returns: %TRUE if homogeneous vertically
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL gboolean adw_view_stack_get_vhomogeneous(AdwViewStack *self);
/**
 * adw_view_stack_set_vhomogeneous:
 * @self: an #AdwViewStack
 * @vhomogeneous: whether pages request the same height
 *
 * Sets whether pages request the same height.
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL void adw_view_stack_set_vhomogeneous(AdwViewStack *self,
							   gboolean vhomogeneous);
/**
 * adw_view_stack_get_enable_transitions:
 * @self: an #AdwViewStack
 *
 * Gets whether transitions are enabled (stored only).
 *
 * Returns: %TRUE if enabled
 *
 * Since: 1.7
 */
ADW_AVAILABLE_IN_1_7 gboolean
adw_view_stack_get_enable_transitions(AdwViewStack *self);
/**
 * adw_view_stack_set_enable_transitions:
 * @self: an #AdwViewStack
 * @enable_transitions: whether to enable transitions
 *
 * Sets whether transitions are enabled (stored only).
 *
 * Since: 1.7
 */
ADW_AVAILABLE_IN_1_7 void adw_view_stack_set_enable_transitions(AdwViewStack *self,
								 gboolean enable_transitions);
/**
 * adw_view_stack_get_transition_duration:
 * @self: an #AdwViewStack
 *
 * Gets the transition duration in milliseconds (stored only).
 *
 * Returns: the duration
 *
 * Since: 1.7
 */
ADW_AVAILABLE_IN_1_7 guint adw_view_stack_get_transition_duration(AdwViewStack *self);
/**
 * adw_view_stack_set_transition_duration:
 * @self: an #AdwViewStack
 * @duration: the duration in milliseconds
 *
 * Sets the transition duration (stored only).
 *
 * Since: 1.7
 */
ADW_AVAILABLE_IN_1_7 void adw_view_stack_set_transition_duration(AdwViewStack *self,
								  guint duration);
/**
 * adw_view_stack_get_transition_running:
 * @self: an #AdwViewStack
 *
 * Gets whether a transition is running. DTK always returns %FALSE.
 *
 * Returns: %FALSE
 *
 * Since: 1.7
 */
ADW_AVAILABLE_IN_1_7 gboolean adw_view_stack_get_transition_running(AdwViewStack *self);
/**
 * adw_view_stack_get_pages:
 * @self: an #AdwViewStack
 *
 * Gets a selection model of pages. DTK does not implement
 * #GtkSelectionModel and returns %NULL.
 *
 * Returns: (transfer full) (nullable): %NULL
 *
 * Since: 1.0
 */
ADW_AVAILABLE_IN_ALL GtkSelectionModel *adw_view_stack_get_pages(AdwViewStack *self)
	G_GNUC_WARN_UNUSED_RESULT;

/**
 * ADW_TYPE_VIEW_STACK_PAGES:
 *
 * Gets the #GType of #AdwViewStackPages.
 *
 * Since: 1.4
 */
#define ADW_TYPE_VIEW_STACK_PAGES (adw_view_stack_pages_get_type())
/**
 * adw_view_stack_pages_get_type:
 *
 * Returns the #GType of #AdwViewStackPages.
 *
 * Returns: the #GType
 *
 * Since: 1.4
 */
ADW_AVAILABLE_IN_1_4 GType adw_view_stack_pages_get_type(void);
/**
 * AdwViewStackPages:
 *
 * Minimal page selection helper object.
 *
 * Since: 1.4
 */
G_DECLARE_FINAL_TYPE(AdwViewStackPages, adw_view_stack_pages, ADW, VIEW_STACK_PAGES, GObject)

/**
 * adw_view_stack_pages_get_selected_page:
 * @self: an #AdwViewStackPages
 *
 * Gets the selected page.
 *
 * Returns: (transfer none) (nullable): the selected page
 *
 * Since: 1.4
 */
ADW_AVAILABLE_IN_1_4 AdwViewStackPage *
adw_view_stack_pages_get_selected_page(AdwViewStackPages *self);
/**
 * adw_view_stack_pages_set_selected_page:
 * @self: an #AdwViewStackPages
 * @page: (nullable): the selected page
 *
 * Sets the selected page stored on @self.
 *
 * Since: 1.4
 */
ADW_AVAILABLE_IN_1_4 void adw_view_stack_pages_set_selected_page(AdwViewStackPages *self,
								  AdwViewStackPage *page);

G_END_DECLS

#endif /* __ADW_VIEW_STACK_H__ */
