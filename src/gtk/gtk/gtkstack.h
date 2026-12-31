/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK GtkStack and GtkStackPage. */
#ifndef __GTK_STACK_H__
#define __GTK_STACK_H__

#include <gtk/gtkwidget.h>

/**
 * SECTION:gtkstack
 * @title: Stack
 * @short_description: Stack of pages with only one visible at a time
 *
 * #GtkStack is a container that stacks its children and displays only one
 * page at a time. Each child is represented by a #GtkStackPage carrying a
 * name, title, icon name and flags. Pages are added with
 * gtk_stack_add_child(), gtk_stack_add_named() or gtk_stack_add_titled() and
 * selected with gtk_stack_set_visible_child() or
 * gtk_stack_set_visible_child_name().
 *
 * DTK allocates only the visible page and switches pages immediately.
 * Transition type and duration are stored for API compatibility but no
 * animation frames are generated (gtk_stack_get_transition_running() always
 * returns %FALSE).
 */

G_BEGIN_DECLS

#ifndef DTK_PUBLIC
#define DTK_PUBLIC __attribute__((__visibility__("default")))
#endif

/**
 * GTK_TYPE_STACK_PAGE:
 *
 * Gets the #GType of #GtkStackPage.
 *
 * Since: 4.10
 */
#define GTK_TYPE_STACK_PAGE (gtk_stack_page_get_type())
/**
 * gtk_stack_page_get_type:
 *
 * Returns the #GType identifier for #GtkStackPage.
 *
 * Returns: the #GType of #GtkStackPage
 *
 * Since: 4.10
 */
DTK_PUBLIC GType gtk_stack_page_get_type(void);
/**
 * GtkStackPage:
 *
 * An auxiliary object describing a child page of a #GtkStack.
 *
 * Since: 4.10
 */
G_DECLARE_FINAL_TYPE(GtkStackPage, gtk_stack_page, GTK, STACK_PAGE, GObject)

/**
 * gtk_stack_page_new:
 * @child: (nullable) the child widget for the page
 *
 * Creates a standalone #GtkStackPage for @child (DTK convenience).
 *
 * Upstream GTK creates pages through gtk_stack_add_child(); in DTK the page
 * can be created first and its child later set with gtk_stack_page_set_child().
 *
 * Returns: (transfer full) a new #GtkStackPage
 *
 * Since: 4.24
 */
DTK_PUBLIC GtkStackPage *gtk_stack_page_new(GtkWidget *child);
/**
 * gtk_stack_page_get_child:
 * @self: a #GtkStackPage
 *
 * Returns the child widget of @self.
 *
 * Returns: (transfer none) (nullable) the child widget
 *
 * Since: 4.10
 */
DTK_PUBLIC GtkWidget *gtk_stack_page_get_child(GtkStackPage *self);
/**
 * gtk_stack_page_set_child:
 * @self: a #GtkStackPage
 * @child: (nullable) the new child widget
 *
 * Sets the child widget of @self (DTK extension). When @self is attached to
 * a #GtkStack, the old child is removed and @child is parented to the stack.
 *
 * Since: 4.24
 */
DTK_PUBLIC void gtk_stack_page_set_child(GtkStackPage *self, GtkWidget *child);
/**
 * gtk_stack_page_get_visible:
 * @self: a #GtkStackPage
 *
 * Returns whether @self is the visible page of its stack.
 *
 * Returns: %TRUE if visible
 *
 * Since: 4.10
 */
DTK_PUBLIC gboolean gtk_stack_page_get_visible(GtkStackPage *self);
/**
 * gtk_stack_page_set_visible:
 * @self: a #GtkStackPage
 * @visible: whether to make this page visible
 *
 * Makes @self the visible page of its stack (if @visible is %TRUE).
 *
 * Since: 4.10
 */
DTK_PUBLIC void gtk_stack_page_set_visible(GtkStackPage *self, gboolean visible);
/**
 * gtk_stack_page_get_needs_attention:
 * @self: a #GtkStackPage
 *
 * Returns whether @self needs attention.
 *
 * Returns: %TRUE if attention is needed
 *
 * Since: 4.10
 */
DTK_PUBLIC gboolean gtk_stack_page_get_needs_attention(GtkStackPage *self);
/**
 * gtk_stack_page_set_needs_attention:
 * @self: a #GtkStackPage
 * @setting: whether the page needs attention
 *
 * Sets whether @self needs attention.
 *
 * Since: 4.10
 */
DTK_PUBLIC void gtk_stack_page_set_needs_attention(GtkStackPage *self, gboolean setting);
/**
 * gtk_stack_page_get_use_underline:
 * @self: a #GtkStackPage
 *
 * Returns whether the title of @self uses underlines for mnemonics.
 *
 * Returns: %TRUE if underlines are enabled
 *
 * Since: 4.10
 */
DTK_PUBLIC gboolean gtk_stack_page_get_use_underline(GtkStackPage *self);
/**
 * gtk_stack_page_set_use_underline:
 * @self: a #GtkStackPage
 * @setting: whether to use underlines
 *
 * Sets whether the title of @self uses underlines for mnemonics.
 *
 * Since: 4.10
 */
DTK_PUBLIC void gtk_stack_page_set_use_underline(GtkStackPage *self, gboolean setting);
/**
 * gtk_stack_page_get_name:
 * @self: a #GtkStackPage
 *
 * Returns the name of @self.
 *
 * Returns: (transfer none) the page name
 *
 * Since: 4.10
 */
DTK_PUBLIC const char *gtk_stack_page_get_name(GtkStackPage *self);
/**
 * gtk_stack_page_set_name:
 * @self: a #GtkStackPage
 * @setting: the new name
 *
 * Sets the name of @self.
 *
 * Since: 4.10
 */
DTK_PUBLIC void gtk_stack_page_set_name(GtkStackPage *self, const char *setting);
/**
 * gtk_stack_page_get_title:
 * @self: a #GtkStackPage
 *
 * Returns the title of @self.
 *
 * Returns: (transfer none) the title
 *
 * Since: 4.10
 */
DTK_PUBLIC const char *gtk_stack_page_get_title(GtkStackPage *self);
/**
 * gtk_stack_page_set_title:
 * @self: a #GtkStackPage
 * @setting: the new title
 *
 * Sets the title of @self.
 *
 * Since: 4.10
 */
DTK_PUBLIC void gtk_stack_page_set_title(GtkStackPage *self, const char *setting);
/**
 * gtk_stack_page_get_icon_name:
 * @self: a #GtkStackPage
 *
 * Returns the icon name of @self.
 *
 * Returns: (transfer none) the icon name
 *
 * Since: 4.10
 */
DTK_PUBLIC const char *gtk_stack_page_get_icon_name(GtkStackPage *self);
/**
 * gtk_stack_page_set_icon_name:
 * @self: a #GtkStackPage
 * @setting: the new icon name
 *
 * Sets the icon name of @self.
 *
 * Since: 4.10
 */
DTK_PUBLIC void gtk_stack_page_set_icon_name(GtkStackPage *self, const char *setting);

/**
 * GTK_TYPE_STACK:
 *
 * Gets the #GType of #GtkStack.
 *
 * Since: 4.0
 */
#define GTK_TYPE_STACK (gtk_stack_get_type())
/**
 * gtk_stack_get_type:
 *
 * Returns the #GType identifier for #GtkStack.
 *
 * Returns: the #GType of #GtkStack
 *
 * Since: 4.0
 */
DTK_PUBLIC GType gtk_stack_get_type(void);
/**
 * GtkStack:
 *
 * Stack of pages with one visible page.
 *
 * Since: 4.0
 */
G_DECLARE_FINAL_TYPE(GtkStack, gtk_stack, GTK, STACK, GtkWidget)

/**
 * gtk_stack_new:
 *
 * Creates a new #GtkStack.
 *
 * Returns: (transfer none) a new #GtkWidget
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkWidget *gtk_stack_new(void);
/**
 * gtk_stack_add_child:
 * @stack: a #GtkStack
 * @child: the #GtkWidget to add
 *
 * Adds @child as a new page of @stack and returns its #GtkStackPage.
 *
 * Returns: (transfer none) the new #GtkStackPage
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkStackPage *gtk_stack_add_child(GtkStack *stack, GtkWidget *child);
/**
 * gtk_stack_add_named:
 * @stack: a #GtkStack
 * @child: the #GtkWidget to add
 * @name: (nullable) the page name
 *
 * Adds @child as a new page of @stack with the given name.
 *
 * Returns: (transfer none) the new #GtkStackPage
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkStackPage *gtk_stack_add_named(GtkStack *stack, GtkWidget *child,
					     const char *name);
/**
 * gtk_stack_add_titled:
 * @stack: a #GtkStack
 * @child: the #GtkWidget to add
 * @name: (nullable) the page name
 * @title: the page title
 *
 * Adds @child as a new page of @stack with the given name and title.
 *
 * Returns: (transfer none) the new #GtkStackPage
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkStackPage *gtk_stack_add_titled(GtkStack *stack, GtkWidget *child,
					      const char *name, const char *title);
/**
 * gtk_stack_remove:
 * @stack: a #GtkStack
 * @child: the #GtkWidget to remove
 *
 * Removes @child and its page from @stack.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_stack_remove(GtkStack *stack, GtkWidget *child);
/**
 * gtk_stack_get_page:
 * @stack: a #GtkStack
 * @child: a child of @stack
 *
 * Returns the #GtkStackPage for @child, or %NULL.
 *
 * Returns: (transfer none) (nullable) the page
 *
 * Since: 4.10
 */
DTK_PUBLIC GtkStackPage *gtk_stack_get_page(GtkStack *stack, GtkWidget *child);
/**
 * gtk_stack_get_child_by_name:
 * @stack: a #GtkStack
 * @name: the page name
 *
 * Returns the child of the page named @name, or %NULL.
 *
 * Returns: (transfer none) (nullable) the child widget
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkWidget *gtk_stack_get_child_by_name(GtkStack *stack, const char *name);
/**
 * gtk_stack_set_visible_child:
 * @stack: a #GtkStack
 * @child: (nullable) a child of @stack
 *
 * Makes @child the visible page of @stack.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_stack_set_visible_child(GtkStack *stack, GtkWidget *child);
/**
 * gtk_stack_get_visible_child:
 * @stack: a #GtkStack
 *
 * Returns the currently visible child of @stack, or %NULL.
 *
 * Returns: (transfer none) (nullable) the visible child
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkWidget *gtk_stack_get_visible_child(GtkStack *stack);
/**
 * gtk_stack_set_visible_child_name:
 * @stack: a #GtkStack
 * @name: (nullable) the page name
 *
 * Makes the page named @name the visible page of @stack.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_stack_set_visible_child_name(GtkStack *stack, const char *name);
/**
 * gtk_stack_get_visible_child_name:
 * @stack: a #GtkStack
 *
 * Returns the name of the visible page of @stack, or %NULL.
 *
 * Returns: (transfer none) (nullable) the page name
 *
 * Since: 4.0
 */
DTK_PUBLIC const char *gtk_stack_get_visible_child_name(GtkStack *stack);
/**
 * gtk_stack_set_visible_child_full:
 * @stack: a #GtkStack
 * @name: the page name
 * @transition: the #GtkStackTransitionType
 *
 * Makes the page named @name visible, requesting @transition.
 *
 * DTK switches immediately; @transition is ignored.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_stack_set_visible_child_full(GtkStack *stack, const char *name,
						 GtkStackTransitionType transition);
/**
 * gtk_stack_set_hhomogeneous:
 * @stack: a #GtkStack
 * @hhomogeneous: whether pages request the same width
 *
 * Sets whether all pages of @stack request the same width.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_stack_set_hhomogeneous(GtkStack *stack, gboolean hhomogeneous);
/**
 * gtk_stack_get_hhomogeneous:
 * @stack: a #GtkStack
 *
 * Returns whether pages of @stack request the same width.
 *
 * Returns: %TRUE if horizontally homogeneous
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gtk_stack_get_hhomogeneous(GtkStack *stack);
/**
 * gtk_stack_set_vhomogeneous:
 * @stack: a #GtkStack
 * @vhomogeneous: whether pages request the same height
 *
 * Sets whether all pages of @stack request the same height.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_stack_set_vhomogeneous(GtkStack *stack, gboolean vhomogeneous);
/**
 * gtk_stack_get_vhomogeneous:
 * @stack: a #GtkStack
 *
 * Returns whether pages of @stack request the same height.
 *
 * Returns: %TRUE if vertically homogeneous
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gtk_stack_get_vhomogeneous(GtkStack *stack);
/**
 * gtk_stack_set_transition_duration:
 * @stack: a #GtkStack
 * @duration: duration in milliseconds
 *
 * Sets the transition duration stored by @stack.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_stack_set_transition_duration(GtkStack *stack, guint duration);
/**
 * gtk_stack_get_transition_duration:
 * @stack: a #GtkStack
 *
 * Returns the transition duration stored by @stack.
 *
 * Returns: the duration in milliseconds
 *
 * Since: 4.0
 */
DTK_PUBLIC guint gtk_stack_get_transition_duration(GtkStack *stack);
/**
 * gtk_stack_set_transition_type:
 * @stack: a #GtkStack
 * @transition: the #GtkStackTransitionType
 *
 * Sets the transition type stored by @stack.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_stack_set_transition_type(GtkStack *stack, GtkStackTransitionType transition);
/**
 * gtk_stack_get_transition_type:
 * @stack: a #GtkStack
 *
 * Returns the transition type stored by @stack.
 *
 * Returns: the #GtkStackTransitionType
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkStackTransitionType gtk_stack_get_transition_type(GtkStack *stack);
/**
 * gtk_stack_get_transition_running:
 * @stack: a #GtkStack
 *
 * Returns whether a transition is currently running.
 *
 * DTK does not animate stack transitions, so this always returns %FALSE.
 *
 * Returns: %FALSE
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gtk_stack_get_transition_running(GtkStack *stack);
/**
 * gtk_stack_set_interpolate_size:
 * @stack: a #GtkStack
 * @interpolate_size: whether to interpolate size during transitions
 *
 * Sets whether size changes during transitions should be interpolated.
 * The value is stored for compatibility; DTK does not animate transitions.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_stack_set_interpolate_size(GtkStack *stack, gboolean interpolate_size);
/**
 * gtk_stack_get_interpolate_size:
 * @stack: a #GtkStack
 *
 * Returns whether size interpolation is enabled.
 *
 * Returns: the stored setting
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gtk_stack_get_interpolate_size(GtkStack *stack);
/**
 * gtk_stack_get_pages:
 * @stack: a #GtkStack
 *
 * Returns the pages of @stack as a selection model.
 *
 * Returns a #GtkSelectionModel for the stack pages. The model reflects the
 * visible child and selecting a page changes the visible child. Use gtk_stack_get_page() or gtk_stack_get_child_by_name() instead.
 *
 * Returns: (transfer full) (nullable) always %NULL in DTK
 *
 * Since: 4.10
 */
DTK_PUBLIC GtkSelectionModel *gtk_stack_get_pages(GtkStack *stack);

G_END_DECLS

#endif /* __GTK_STACK_H__ */
