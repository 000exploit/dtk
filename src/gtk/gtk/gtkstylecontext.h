/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK GtkStyleContext — minimal compatibility object for deprecated GTK4
 * styling entry points. Modern code should use GtkCssProvider +
 * gtk_style_context_add_provider_for_display() and widget CSS classes.
 */
#ifndef __GTK_STYLE_CONTEXT_H__
#define __GTK_STYLE_CONTEXT_H__

#include <glib-object.h>
#include <gdk/gdk.h>
#include <gtk/gtktypes.h>
#include <gtk/gtkenums.h>
#include <gtk/gtkborder.h>
#include <gtk/gtkstyleprovider.h>

/**
 * SECTION:gtkstylecontext
 * @title: Style Context
 * @short_description: Minimal deprecated style compatibility object
 *
 * Minimal deprecated style compatibility object
 */

G_BEGIN_DECLS

#ifndef DTK_PUBLIC
#define DTK_PUBLIC __attribute__((__visibility__("default")))
#endif

#ifndef __GTK_STYLE_CONTEXT_TYPE_DEFINED__
#define __GTK_STYLE_CONTEXT_TYPE_DEFINED__
typedef struct _GtkStyleContext GtkStyleContext;
#endif
typedef struct _GtkStyleContextClass GtkStyleContextClass;

/**
 * GtkStyleContext:
 *
 * Minimal deprecated compatibility style object.
 *
 * Since: 4.0
 */
/**
 * GTK_TYPE_STYLE_CONTEXT:
 *
 * Gets the #GType of #GtkStyleContext.
 *
 * Since: 4.0
 */
#define GTK_TYPE_STYLE_CONTEXT (gtk_style_context_get_type())
/**
 * GTK_STYLE_CONTEXT:
 * @o: a #GObject
 *
 * Casts @o to a #GtkStyleContext.
 *
 * Since: 4.0
 */
#define GTK_STYLE_CONTEXT(o) \
	(G_TYPE_CHECK_INSTANCE_CAST((o), GTK_TYPE_STYLE_CONTEXT, GtkStyleContext))
/**
 * GTK_STYLE_CONTEXT_CLASS:
 * @c: a #GObjectClass
 *
 * Casts @c to a #GtkStyleContextClass.
 *
 * Since: 4.0
 */
#define GTK_STYLE_CONTEXT_CLASS(c) \
	(G_TYPE_CHECK_CLASS_CAST((c), GTK_TYPE_STYLE_CONTEXT, GtkStyleContextClass))
/**
 * GTK_IS_STYLE_CONTEXT:
 * @o: a #GObject
 *
 * Checks whether @o is a #GtkStyleContext.
 *
 * Since: 4.0
 */
#define GTK_IS_STYLE_CONTEXT(o) \
	(G_TYPE_CHECK_INSTANCE_TYPE((o), GTK_TYPE_STYLE_CONTEXT))
/**
 * GTK_IS_STYLE_CONTEXT_CLASS:
 * @c: a #GObjectClass
 *
 * Checks whether @c is a #GtkStyleContextClass.
 *
 * Since: 4.0
 */
#define GTK_IS_STYLE_CONTEXT_CLASS(c) \
	(G_TYPE_CHECK_CLASS_TYPE((c), GTK_TYPE_STYLE_CONTEXT))
/**
 * GTK_STYLE_CONTEXT_GET_CLASS:
 * @o: a #GtkStyleContext
 *
 * Gets the class structure of @o.
 *
 * Since: 4.0
 */
#define GTK_STYLE_CONTEXT_GET_CLASS(o) \
	(G_TYPE_INSTANCE_GET_CLASS((o), GTK_TYPE_STYLE_CONTEXT, GtkStyleContextClass))

/**
 * GtkStyleContext:
 * @parent_object: parent #GObject
 *
 * Minimal deprecated compatibility object for GTK 4 styling entry points.
 * It stores a state stack, CSS classes and state flags but styles are
 * computed globally from the display's provider list.
 *
 * Since: 4.0
 */
struct _GtkStyleContext {
	GObject parent_object;
};

/**
 * GtkStyleContextClass:
 * @parent_class: parent class
 * @changed: class handler for the ::changed signal
 * @_gtk_reserved1: reserved
 * @_gtk_reserved2: reserved
 * @_gtk_reserved3: reserved
 * @_gtk_reserved4: reserved
 *
 * Class structure of #GtkStyleContext.
 *
 * Since: 4.0
 */
struct _GtkStyleContextClass {
	GObjectClass parent_class;

	void (*changed)(GtkStyleContext *context);

	gpointer _gtk_reserved1;
	gpointer _gtk_reserved2;
	gpointer _gtk_reserved3;
	gpointer _gtk_reserved4;
};

/**
 * GtkStyleContextPrintFlags:
 * @GTK_STYLE_CONTEXT_PRINT_NONE: print nothing extra
 * @GTK_STYLE_CONTEXT_PRINT_RECURSE: print child contexts recursively
 * @GTK_STYLE_CONTEXT_PRINT_SHOW_STYLE: print style properties
 * @GTK_STYLE_CONTEXT_PRINT_SHOW_CHANGE: print style change information
 *
 * Flags controlling gtk_style_context_to_string().
 *
 * Since: 4.0
 */
typedef enum {
	GTK_STYLE_CONTEXT_PRINT_NONE = 0,
	GTK_STYLE_CONTEXT_PRINT_RECURSE = 1 << 0,
	GTK_STYLE_CONTEXT_PRINT_SHOW_STYLE = 1 << 1,
	GTK_STYLE_CONTEXT_PRINT_SHOW_CHANGE = 1 << 2
} GtkStyleContextPrintFlags;

/**
 * gtk_style_context_get_type:
 *
 * Returns the #GType identifier for #GtkStyleContext.
 *
 * Since: 4.0
 */
DTK_PUBLIC GType gtk_style_context_get_type(void);
/**
 * gtk_style_context_add_provider:
 * @context: a #GtkStyleContext
 * @provider: a #GtkStyleProvider
 * @priority: the provider priority
 *
 * Adds @provider to the style context provider list.
 *
 * DTK applies per-context providers to the global provider list.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_style_context_add_provider(GtkStyleContext *context,
					       GtkStyleProvider *provider, guint priority);
/**
 * gtk_style_context_remove_provider:
 * @context: a #GtkStyleContext
 * @provider: a #GtkStyleProvider
 *
 * Removes @provider from the style context provider list.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_style_context_remove_provider(GtkStyleContext *context,
						  GtkStyleProvider *provider);
/**
 * gtk_style_context_save:
 * @context: a #GtkStyleContext
 *
 * Saves the current state, class list and state flags of @context.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_style_context_save(GtkStyleContext *context);
/**
 * gtk_style_context_restore:
 * @context: a #GtkStyleContext
 *
 * Restores the previously saved state of @context.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_style_context_restore(GtkStyleContext *context);
/**
 * gtk_style_context_set_state:
 * @context: a #GtkStyleContext
 * @flags: the flags
 *
 * Sets the state flags of @context.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_style_context_set_state(GtkStyleContext *context, GtkStateFlags flags);
/**
 * gtk_style_context_get_state:
 * @context: a #GtkStyleContext
 *
 * Returns the state flags of @context.
 *
 * Returns: (transfer none) the state
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkStateFlags gtk_style_context_get_state(GtkStyleContext *context);
/**
 * gtk_style_context_set_scale:
 * @context: a #GtkStyleContext
 * @scale: a #GtkScale
 *
 * Sets the scale of @context.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_style_context_set_scale(GtkStyleContext *context, int scale);
/**
 * gtk_style_context_get_scale:
 * @context: a #GtkStyleContext
 *
 * Returns the scale of @context.
 *
 * Returns: the scale
 *
 * Since: 4.0
 */
DTK_PUBLIC int gtk_style_context_get_scale(GtkStyleContext *context);
/**
 * gtk_style_context_add_class:
 * @context: a #GtkStyleContext
 * @class_name: the CSS class name
 *
 * Adds a CSS class to @context.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_style_context_add_class(GtkStyleContext *context,
					     const char *class_name);
/**
 * gtk_style_context_remove_class:
 * @context: a #GtkStyleContext
 * @class_name: the CSS class name
 *
 * Removes a CSS class from @context.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_style_context_remove_class(GtkStyleContext *context,
						const char *class_name);
/**
 * gtk_style_context_has_class:
 * @context: a #GtkStyleContext
 * @class_name: the CSS class name
 *
 * Returns whether @context has the given CSS class.
 *
 * Returns: %TRUE if the class is present
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gtk_style_context_has_class(GtkStyleContext *context,
						 const char *class_name);
/**
 * gtk_style_context_set_display:
 * @context: a #GtkStyleContext
 * @display: a #GdkDisplay
 *
 * Sets the #GdkDisplay of @context.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_style_context_set_display(GtkStyleContext *context,
					       GdkDisplay *display);
/**
 * gtk_style_context_get_display:
 * @context: a #GtkStyleContext
 *
 * Returns the #GdkDisplay of @context.
 *
 * Returns: (transfer none) the #GdkDisplay
 *
 * Since: 4.0
 */
DTK_PUBLIC GdkDisplay *gtk_style_context_get_display(GtkStyleContext *context);
/**
 * gtk_style_context_lookup_color:
 * @context: a #GtkStyleContext
 * @color_name: the named color
 * @color: (out) the color
 *
 * Looks up a named color for @context.
 *
 * Returns: %TRUE if the color was found
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gtk_style_context_lookup_color(GtkStyleContext *context,
						    const char *color_name,
						    GdkRGBA *color);
/**
 * gtk_style_context_get_color:
 * @context: a #GtkStyleContext
 * @color: (out) the color
 *
 * Stores the foreground color of @context in @color.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_style_context_get_color(GtkStyleContext *context, GdkRGBA *color);
/**
 * gtk_style_context_get_border:
 * @context: a #GtkStyleContext
 * @border: (out) return location for the border
 *
 * Stores the border widths of @context in @border.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_style_context_get_border(GtkStyleContext *context, GtkBorder *border);
/**
 * gtk_style_context_get_padding:
 * @context: a #GtkStyleContext
 * @padding: (out) return location for the padding
 *
 * Stores the padding of @context in @padding.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_style_context_get_padding(GtkStyleContext *context, GtkBorder *padding);
/**
 * gtk_style_context_get_margin:
 * @context: a #GtkStyleContext
 * @margin: (out) return location for the margin
 *
 * Stores the margin of @context in @margin.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_style_context_get_margin(GtkStyleContext *context, GtkBorder *margin);
/**
 * gtk_style_context_to_string:
 * @context: a #GtkStyleContext
 * @flags: the flags
 *
 * Dumps the state of @context as a string.
 *
 * The returned text is a concise compatibility dump, not the full upstream
 * diagnostic format.
 *
 * Returns: (transfer full) a newly allocated diagnostic string
 *
 * Since: 4.0
 */
DTK_PUBLIC char *gtk_style_context_to_string(GtkStyleContext *context,
					      GtkStyleContextPrintFlags flags);

G_DEFINE_AUTOPTR_CLEANUP_FUNC(GtkStyleContext, g_object_unref)

G_END_DECLS

#endif /* __GTK_STYLE_CONTEXT_H__ */
