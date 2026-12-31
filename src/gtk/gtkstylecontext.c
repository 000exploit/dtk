/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * Minimal GtkStyleContext compatibility object and GtkBorder boxed type.
 * Widget styling is computed by the CSS engine; this object exposes the
 * deprecated query helpers over the widget's computed style.
 */
#include "gtkcss-private.h"

#include <string.h>

/* ------------------------------------------------------------------ */
/* GtkBorder                                                           */
/* ------------------------------------------------------------------ */

static gpointer border_copy(gpointer boxed)
{
	if (!boxed)
		return NULL;
	GtkBorder *copy = g_new(GtkBorder, 1);
	*copy = *(const GtkBorder *)boxed;
	return copy;
}

GType gtk_border_get_type(void)
{
	static gsize id;
	if (g_once_init_enter(&id)) {
		GType t = g_boxed_type_register_static("GtkBorder", border_copy, g_free);
		g_once_init_leave(&id, t);
	}
	return (GType)id;
}

GtkBorder *gtk_border_new(void)
{
	return g_new0(GtkBorder, 1);
}

GtkBorder *gtk_border_copy(const GtkBorder *border_)
{
	g_return_val_if_fail(border_ != NULL, NULL);
	GtkBorder *copy = g_new(GtkBorder, 1);
	*copy = *border_;
	return copy;
}

void gtk_border_free(GtkBorder *border_)
{
	g_free(border_);
}

/* ------------------------------------------------------------------ */
/* GtkStyleContext                                                     */
/* ------------------------------------------------------------------ */

typedef struct {
	GtkStateFlags state;
	gboolean has_state;
	GPtrArray *classes; /* char* copies of the widget's CSS classes at save() */
} StyleContextSaved;

typedef struct {
	GtkWidget *widget; /* borrowed; cleared when widget is finalized */
	GdkDisplay *display; /* borrowed override, NULL = default */
	int scale;
	GtkStateFlags state;
	gboolean has_state;
	GPtrArray *saved; /* StyleContextSaved* */
} GtkStyleContextPrivate;

static void saved_free(gpointer data)
{
	StyleContextSaved *saved = data;
	if (!saved)
		return;
	if (saved->classes)
		g_ptr_array_unref(saved->classes);
	g_free(saved);
}

G_DEFINE_TYPE_WITH_PRIVATE(GtkStyleContext, gtk_style_context, G_TYPE_OBJECT)

static inline GtkStyleContextPrivate *context_get_priv(GtkStyleContext *context)
{
	return g_type_instance_get_private((GTypeInstance *)context, GTK_TYPE_STYLE_CONTEXT);
}

void dtk_style_context_detach(GtkStyleContext *context)
{
	if (!context || !GTK_IS_STYLE_CONTEXT(context))
		return;
	GtkStyleContextPrivate *priv = context_get_priv(context);
	priv->widget = NULL;
}

static void gtk_style_context_finalize(GObject *object)
{
	GtkStyleContextPrivate *priv = context_get_priv(GTK_STYLE_CONTEXT(object));
	if (priv->saved)
		g_ptr_array_unref(priv->saved);
	G_OBJECT_CLASS(gtk_style_context_parent_class)->finalize(object);
}

static void gtk_style_context_class_init(GtkStyleContextClass *klass)
{
	G_OBJECT_CLASS(klass)->finalize = gtk_style_context_finalize;
}

static void gtk_style_context_init(GtkStyleContext *self)
{
	GtkStyleContextPrivate *priv = context_get_priv(self);
	priv->scale = 1;
	priv->state = GTK_STATE_FLAG_NORMAL;
	priv->saved = g_ptr_array_new_with_free_func(saved_free);
}

GtkStyleContext *gtk_widget_get_style_context(GtkWidget *widget)
{
	g_return_val_if_fail(GTK_IS_WIDGET(widget), NULL);
	GtkWidgetPrivate *wp = dtk_widget_get_priv(widget);
	if (!wp->style_context) {
		GtkStyleContext *context = g_object_new(GTK_TYPE_STYLE_CONTEXT, NULL);
		context_get_priv(context)->widget = widget;
		wp->style_context = context;
	}
	return wp->style_context;
}

void gtk_style_context_add_provider(GtkStyleContext *context, GtkStyleProvider *provider,
				    guint priority)
{
	g_return_if_fail(GTK_IS_STYLE_CONTEXT(context));
	g_return_if_fail(GTK_IS_STYLE_PROVIDER(provider));
	gtk_style_context_add_provider_for_display(gtk_style_context_get_display(context),
						   provider, priority);
}

void gtk_style_context_remove_provider(GtkStyleContext *context, GtkStyleProvider *provider)
{
	g_return_if_fail(GTK_IS_STYLE_CONTEXT(context));
	g_return_if_fail(GTK_IS_STYLE_PROVIDER(provider));
	gtk_style_context_remove_provider_for_display(gtk_style_context_get_display(context),
						      provider);
}

static gboolean class_list_contains(GPtrArray *classes, const char *name)
{
	if (!classes)
		return FALSE;
	for (guint i = 0; i < classes->len; i++) {
		if (strcmp(g_ptr_array_index(classes, i), name) == 0)
			return TRUE;
	}
	return FALSE;
}

void gtk_style_context_save(GtkStyleContext *context)
{
	g_return_if_fail(GTK_IS_STYLE_CONTEXT(context));
	GtkStyleContextPrivate *priv = context_get_priv(context);
	StyleContextSaved *snapshot = g_new0(StyleContextSaved, 1);
	snapshot->state = priv->state;
	snapshot->has_state = priv->has_state;
	if (priv->widget) {
		GtkWidgetPrivate *wp = dtk_widget_get_priv(priv->widget);
		snapshot->classes = g_ptr_array_new_with_free_func(g_free);
		for (guint i = 0; i < wp->css_classes->len; i++) {
			g_ptr_array_add(snapshot->classes,
					g_strdup(g_ptr_array_index(wp->css_classes, i)));
		}
	}
	g_ptr_array_add(priv->saved, snapshot);
}

void gtk_style_context_restore(GtkStyleContext *context)
{
	g_return_if_fail(GTK_IS_STYLE_CONTEXT(context));
	GtkStyleContextPrivate *priv = context_get_priv(context);
	if (priv->saved->len == 0)
		return;
	/* DTK's g_ptr_array_remove_index frees the element via free_func, so
	 * apply the snapshot before removing it from the stack. */
	guint last = priv->saved->len - 1;
	StyleContextSaved *snapshot = g_ptr_array_index(priv->saved, last);
	if (!snapshot)
		return;
	priv->state = snapshot->state;
	priv->has_state = snapshot->has_state;
	if (priv->widget && snapshot->classes) {
		GtkWidget *widget = priv->widget;
		GtkWidgetPrivate *wp = dtk_widget_get_priv(widget);
		for (guint i = wp->css_classes->len; i > 0; i--) {
			const char *cls = g_ptr_array_index(wp->css_classes, i - 1);
			if (!class_list_contains(snapshot->classes, cls))
				gtk_widget_remove_css_class(widget, cls);
		}
		for (guint i = 0; i < snapshot->classes->len; i++) {
			const char *cls = g_ptr_array_index(snapshot->classes, i);
			if (!gtk_widget_has_css_class(widget, cls))
				gtk_widget_add_css_class(widget, cls);
		}
	}
	g_ptr_array_remove_index(priv->saved, last);
}

void gtk_style_context_set_state(GtkStyleContext *context, GtkStateFlags flags)
{
	g_return_if_fail(GTK_IS_STYLE_CONTEXT(context));
	GtkStyleContextPrivate *priv = context_get_priv(context);
	priv->state = flags;
	priv->has_state = TRUE;
}

GtkStateFlags gtk_style_context_get_state(GtkStyleContext *context)
{
	g_return_val_if_fail(GTK_IS_STYLE_CONTEXT(context), GTK_STATE_FLAG_NORMAL);
	GtkStyleContextPrivate *priv = context_get_priv(context);
	if (priv->has_state)
		return priv->state;
	if (priv->widget)
		return gtk_widget_get_state_flags(priv->widget);
	return GTK_STATE_FLAG_NORMAL;
}

void gtk_style_context_set_scale(GtkStyleContext *context, int scale)
{
	g_return_if_fail(GTK_IS_STYLE_CONTEXT(context));
	if (scale < 1)
		scale = 1;
	context_get_priv(context)->scale = scale;
}

int gtk_style_context_get_scale(GtkStyleContext *context)
{
	g_return_val_if_fail(GTK_IS_STYLE_CONTEXT(context), 1);
	return context_get_priv(context)->scale;
}

void gtk_style_context_add_class(GtkStyleContext *context, const char *class_name)
{
	g_return_if_fail(GTK_IS_STYLE_CONTEXT(context));
	g_return_if_fail(class_name != NULL);
	GtkStyleContextPrivate *priv = context_get_priv(context);
	if (priv->widget)
		gtk_widget_add_css_class(priv->widget, class_name);
}

void gtk_style_context_remove_class(GtkStyleContext *context, const char *class_name)
{
	g_return_if_fail(GTK_IS_STYLE_CONTEXT(context));
	g_return_if_fail(class_name != NULL);
	GtkStyleContextPrivate *priv = context_get_priv(context);
	if (priv->widget)
		gtk_widget_remove_css_class(priv->widget, class_name);
}

gboolean gtk_style_context_has_class(GtkStyleContext *context, const char *class_name)
{
	g_return_val_if_fail(GTK_IS_STYLE_CONTEXT(context), FALSE);
	g_return_val_if_fail(class_name != NULL, FALSE);
	GtkStyleContextPrivate *priv = context_get_priv(context);
	return priv->widget ? gtk_widget_has_css_class(priv->widget, class_name) : FALSE;
}

void gtk_style_context_set_display(GtkStyleContext *context, GdkDisplay *display)
{
	g_return_if_fail(GTK_IS_STYLE_CONTEXT(context));
	g_return_if_fail(display == NULL || GDK_IS_DISPLAY(display));
	context_get_priv(context)->display = display;
}

GdkDisplay *gtk_style_context_get_display(GtkStyleContext *context)
{
	g_return_val_if_fail(GTK_IS_STYLE_CONTEXT(context), NULL);
	GtkStyleContextPrivate *priv = context_get_priv(context);
	if (priv->display)
		return priv->display;
	if (priv->widget)
		return gtk_widget_get_display(priv->widget);
	return gdk_display_get_default();
}

gboolean gtk_style_context_lookup_color(GtkStyleContext *context, const char *color_name,
					GdkRGBA *color)
{
	g_return_val_if_fail(GTK_IS_STYLE_CONTEXT(context), FALSE);
	g_return_val_if_fail(color_name != NULL, FALSE);
	g_return_val_if_fail(color != NULL, FALSE);
	guint32 argb = 0;
	if (!dtk_css_lookup_named_color(color_name, &argb))
		return FALSE;
	*color = dtk_rgba_from_argb(argb);
	return TRUE;
}

void gtk_style_context_get_color(GtkStyleContext *context, GdkRGBA *color)
{
	g_return_if_fail(GTK_IS_STYLE_CONTEXT(context));
	g_return_if_fail(color != NULL);
	GtkStyleContextPrivate *priv = context_get_priv(context);
	if (priv->widget)
		gtk_widget_get_color(priv->widget, color);
	else
		*color = dtk_rgba_from_argb(0xffffffffu);
}

void gtk_style_context_get_border(GtkStyleContext *context, GtkBorder *border)
{
	g_return_if_fail(GTK_IS_STYLE_CONTEXT(context));
	g_return_if_fail(border != NULL);
	memset(border, 0, sizeof(*border));
	GtkStyleContextPrivate *priv = context_get_priv(context);
	if (!priv->widget)
		return;
	const DtkCssStyle *style = dtk_widget_get_css_style(priv->widget);
	int w = style->border_width;
	border->left = border->right = border->top = border->bottom = (gint16)w;
}

void gtk_style_context_get_padding(GtkStyleContext *context, GtkBorder *padding)
{
	g_return_if_fail(GTK_IS_STYLE_CONTEXT(context));
	g_return_if_fail(padding != NULL);
	memset(padding, 0, sizeof(*padding));
	GtkStyleContextPrivate *priv = context_get_priv(context);
	if (!priv->widget)
		return;
	const DtkCssStyle *style = dtk_widget_get_css_style(priv->widget);
	padding->top = (gint16)style->padding_top;
	padding->right = (gint16)style->padding_right;
	padding->bottom = (gint16)style->padding_bottom;
	padding->left = (gint16)style->padding_left;
}

void gtk_style_context_get_margin(GtkStyleContext *context, GtkBorder *margin)
{
	g_return_if_fail(GTK_IS_STYLE_CONTEXT(context));
	g_return_if_fail(margin != NULL);
	memset(margin, 0, sizeof(*margin));
	GtkStyleContextPrivate *priv = context_get_priv(context);
	if (!priv->widget)
		return;
	const DtkCssStyle *style = dtk_widget_get_css_style(priv->widget);
	margin->top = (gint16)style->margin_top;
	margin->right = (gint16)style->margin_right;
	margin->bottom = (gint16)style->margin_bottom;
	margin->left = (gint16)style->margin_left;
}

char *gtk_style_context_to_string(GtkStyleContext *context, GtkStyleContextPrintFlags flags)
{
	g_return_val_if_fail(GTK_IS_STYLE_CONTEXT(context), NULL);
	(void)flags;
	GtkStyleContextPrivate *priv = context_get_priv(context);
	if (!priv->widget)
		return g_strdup("GtkStyleContext (no widget)");
	char *result = g_strdup_printf("GtkStyleContext(%s)",
				       gtk_widget_get_css_name(priv->widget) ?
					       gtk_widget_get_css_name(priv->widget) :
					       "widget");
	return result;
}
