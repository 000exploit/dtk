/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DtkShellWindow: window-like surface hosted inside a DtkShell.
 *
 * Handles content/header/close-button layout, painting, activation,
 * focus save/restore, keyboard focus cycling and in-shell drag/resize
 * through the widget pointer hooks (implicit grab in the root overlay host).
 */
#include "dtk-shell-private.h"
#include "gtk-widgets-private.h"
#include "gtk-keyboard-private.h"

#include <math.h>
#include <string.h>

#define SHELL_WINDOW_HEADER_HEIGHT 32
#define SHELL_WINDOW_BORDER 1
#define SHELL_WINDOW_MIN_WIDTH 60
#define SHELL_WINDOW_MIN_HEIGHT 40
#define SHELL_WINDOW_EDGE 6.0

typedef enum {
	WIN_DRAG_NONE = 0,
	WIN_DRAG_MOVE,
	WIN_DRAG_RESIZE,
} ShellWindowDragMode;

typedef struct {
	GtkWidget *content;      /* owned through parent */
	GtkWidget *custom_title; /* owned through parent */
	GtkWidget *close_button; /* owned through parent */
	char *title;
	int x;
	int y;
	int width;
	int height;
	gboolean active;
	gboolean modal;
	gboolean resizable;
	gboolean movable;
	gboolean fullscreen;
	gboolean closable;
	DtkShellWindowDecoration decoration;
	DtkShell *shell;        /* weak pointer */
	GtkWidget *last_focus;  /* weak pointer */
	ShellWindowDragMode drag_mode;
	int drag_edge;          /* bitmask: 1 left, 2 right, 4 top, 8 bottom */
	double drag_start_root_x;
	double drag_start_root_y;
	int drag_orig_x;
	int drag_orig_y;
	int drag_orig_width;
	int drag_orig_height;
} DtkShellWindowPrivate;

static void dtk_shell_window_set_property(GObject *object, guint prop_id, const GValue *value,
					  GParamSpec *pspec);
static void dtk_shell_window_get_property(GObject *object, guint prop_id, GValue *value,
					  GParamSpec *pspec);

G_DEFINE_TYPE_WITH_PRIVATE(DtkShellWindow, dtk_shell_window, GTK_TYPE_WIDGET)

enum {
	PROP_WIN_0 = 5000,
	PROP_WIN_TITLE,
	PROP_WIN_CONTENT,
	PROP_WIN_CHILD,
	PROP_WIN_X,
	PROP_WIN_Y,
	PROP_WIN_WIDTH,
	PROP_WIN_HEIGHT,
	PROP_WIN_ACTIVE,
	PROP_WIN_FOCUSED,
	PROP_WIN_MODAL,
	PROP_WIN_RESIZABLE,
	PROP_WIN_MOVABLE,
	PROP_WIN_FULLSCREEN,
	PROP_WIN_DECORATION,
	PROP_WIN_CUSTOM_TITLE,
	PROP_WIN_CLOSABLE,
	N_WIN_PROPS
};

enum {
	SIG_CLOSE_REQUEST,
	SIG_CLOSED,
	N_WIN_SIGNALS
};

static GParamSpec *win_props[N_WIN_PROPS];
static guint win_signals[N_WIN_SIGNALS];

static DtkShellWindowPrivate *win_priv(DtkShellWindow *self)
{
	return g_type_instance_get_private((GTypeInstance *)self, DTK_TYPE_SHELL_WINDOW);
}

static gboolean widget_is_descendant(GtkWidget *widget, GtkWidget *ancestor)
{
	for (GtkWidget *w = widget; w; w = gtk_widget_get_parent(w)) {
		if (w == ancestor)
			return TRUE;
	}
	return FALSE;
}

static void win_clear_weak(GtkWidget **slot)
{
	if (*slot) {
		g_object_remove_weak_pointer(G_OBJECT(*slot), (gpointer *)slot);
		*slot = NULL;
	}
}

static void win_set_weak(GtkWidget **slot, GtkWidget *widget)
{
	win_clear_weak(slot);
	if (widget) {
		*slot = widget;
		g_object_add_weak_pointer(G_OBJECT(widget), (gpointer *)slot);
	}
}

static void win_queue_geometry_changed(DtkShellWindow *self)
{
	DtkShellWindowPrivate *priv = win_priv(self);
	if (priv->shell)
		dtk_shell_internal_window_geometry_changed(priv->shell, self);
	gtk_widget_queue_draw(GTK_WIDGET(self));
}

static gboolean win_header_visible(DtkShellWindow *self)
{
	return win_priv(self)->decoration != DTK_SHELL_WINDOW_DECORATION_NONE;
}

static int win_header_height(DtkShellWindow *self)
{
	return win_header_visible(self) ? SHELL_WINDOW_HEADER_HEIGHT : 0;
}

static void win_update_close_button(DtkShellWindow *self)
{
	DtkShellWindowPrivate *priv = win_priv(self);
	if (!priv->close_button)
		return;
	gboolean visible = win_header_visible(self) && priv->closable;
	if (gtk_widget_get_visible(priv->close_button) != visible)
		gtk_widget_set_visible(priv->close_button, visible);
}

static int win_frame_border(DtkShellWindow *self)
{
	DtkShellWindowPrivate *priv = win_priv(self);
	if (priv->fullscreen && priv->decoration == DTK_SHELL_WINDOW_DECORATION_NONE)
		return 0;
	return SHELL_WINDOW_BORDER;
}

static void win_content_rect(DtkShellWindow *self, int width, int height, int *cx, int *cy,
			     int *cw, int *ch)
{
	int border = win_frame_border(self);
	int top = border + win_header_height(self);
	int left = border;
	int w = width - left - border;
	int h = height - top - border;
	if (w < 0)
		w = 0;
	if (h < 0)
		h = 0;
	if (cx)
		*cx = left;
	if (cy)
		*cy = top;
	if (cw)
		*cw = w;
	if (ch)
		*ch = h;
}

static void win_close_button_rect(DtkShellWindow *self, int width, int height, int *bx, int *by,
				  int *bw, int *bh)
{
	(void)height;
	int size = 22;
	int margin = 5;
	int x = width - SHELL_WINDOW_BORDER - margin - size;
	if (x < SHELL_WINDOW_BORDER + 4)
		x = SHELL_WINDOW_BORDER + 4;
	int y = SHELL_WINDOW_BORDER + (win_header_height(self) - size) / 2;
	if (bx)
		*bx = x;
	if (by)
		*by = y;
	if (bw)
		*bw = size;
	if (bh)
		*bh = size;
}

static void win_custom_title_rect(DtkShellWindow *self, int width, int height, int *tx, int *ty,
				  int *tw, int *th)
{
	(void)height;
	int x = SHELL_WINDOW_BORDER + 10;
	int y = SHELL_WINDOW_BORDER + 4;
	int w = width - SHELL_WINDOW_BORDER - 10 - SHELL_WINDOW_BORDER - 8;
	if (win_priv(self)->closable)
		w -= 26;
	if (w < 0)
		w = 0;
	int h = SHELL_WINDOW_HEADER_HEIGHT - 8;
	if (tx)
		*tx = x;
	if (ty)
		*ty = y;
	if (tw)
		*tw = w;
	if (th)
		*th = h;
}

/* ------------------------------------------------------------------ */
/* Geometry / properties                                               */
/* ------------------------------------------------------------------ */

void dtk_shell_window_internal_get_geometry(DtkShellWindow *window, int *x, int *y, int *width,
					    int *height)
{
	DtkShellWindowPrivate *priv = win_priv(window);
	if (x)
		*x = priv->x;
	if (y)
		*y = priv->y;
	if (width)
		*width = priv->width;
	if (height)
		*height = priv->height;
}

void dtk_shell_window_internal_set_active_flag(DtkShellWindow *window, gboolean active)
{
	DtkShellWindowPrivate *priv = win_priv(window);
	active = active != FALSE;
	if (priv->active == active)
		return;
	priv->active = active;
	if (active)
		gtk_widget_add_css_class(GTK_WIDGET(window), "active");
	else
		gtk_widget_remove_css_class(GTK_WIDGET(window), "active");
	if (win_props[PROP_WIN_ACTIVE])
		g_object_notify_by_pspec(G_OBJECT(window), win_props[PROP_WIN_ACTIVE]);
	gtk_widget_queue_draw(GTK_WIDGET(window));
}

DtkShell *dtk_shell_window_internal_get_shell(DtkShellWindow *window)
{
	return window ? win_priv(window)->shell : NULL;
}

void dtk_shell_window_internal_set_shell(DtkShellWindow *window, DtkShell *shell)
{
	DtkShellWindowPrivate *priv = win_priv(window);
	if (priv->shell == shell)
		return;
	if (priv->shell) {
		g_object_remove_weak_pointer(G_OBJECT(priv->shell), (gpointer *)&priv->shell);
		priv->shell = NULL;
	}
	if (shell) {
		priv->shell = shell;
		g_object_add_weak_pointer(G_OBJECT(shell), (gpointer *)&priv->shell);
	}
}

gboolean dtk_shell_window_internal_is_modal(DtkShellWindow *window)
{
	return window && win_priv(window)->modal;
}

gboolean dtk_shell_window_internal_is_fullscreen(DtkShellWindow *window)
{
	return window && win_priv(window)->fullscreen;
}

gboolean dtk_shell_window_internal_is_visible(DtkShellWindow *window)
{
	return window && gtk_widget_get_visible(GTK_WIDGET(window));
}

GtkWidget *dtk_shell_window_new(void)
{
	return g_object_new(DTK_TYPE_SHELL_WINDOW, NULL);
}

void dtk_shell_window_set_content(DtkShellWindow *self, GtkWidget *content)
{
	g_return_if_fail(DTK_IS_SHELL_WINDOW(self));
	g_return_if_fail(content == NULL || GTK_IS_WIDGET(content));
	DtkShellWindowPrivate *priv = win_priv(self);
	if (priv->content == content)
		return;
	if (priv->content) {
		GtkWidget *old = priv->content;
		priv->content = NULL;
		gtk_widget_unparent(old);
	}
	if (content) {
		if (gtk_widget_get_parent(content) != NULL) {
			g_warning("dtk_shell_window_set_content: content already has a parent");
		} else {
			priv->content = content;
			gtk_widget_set_parent(content, GTK_WIDGET(self));
		}
	}
	if (win_props[PROP_WIN_CONTENT])
		g_object_notify_by_pspec(G_OBJECT(self), win_props[PROP_WIN_CONTENT]);
	if (win_props[PROP_WIN_CHILD])
		g_object_notify_by_pspec(G_OBJECT(self), win_props[PROP_WIN_CHILD]);
	gtk_widget_queue_resize(GTK_WIDGET(self));
	gtk_widget_queue_draw(GTK_WIDGET(self));
}

GtkWidget *dtk_shell_window_get_content(DtkShellWindow *self)
{
	g_return_val_if_fail(DTK_IS_SHELL_WINDOW(self), NULL);
	return win_priv(self)->content;
}

void dtk_shell_window_set_child(DtkShellWindow *self, GtkWidget *child)
{
	dtk_shell_window_set_content(self, child);
}

GtkWidget *dtk_shell_window_get_child(DtkShellWindow *self)
{
	return dtk_shell_window_get_content(self);
}

void dtk_shell_window_set_title(DtkShellWindow *self, const char *title)
{
	g_return_if_fail(DTK_IS_SHELL_WINDOW(self));
	DtkShellWindowPrivate *priv = win_priv(self);
	if (g_strcmp0(priv->title, title) == 0)
		return;
	g_free(priv->title);
	priv->title = g_strdup(title ? title : "");
	if (win_props[PROP_WIN_TITLE])
		g_object_notify_by_pspec(G_OBJECT(self), win_props[PROP_WIN_TITLE]);
	gtk_widget_queue_draw(GTK_WIDGET(self));
}

const char *dtk_shell_window_get_title(DtkShellWindow *self)
{
	g_return_val_if_fail(DTK_IS_SHELL_WINDOW(self), NULL);
	return win_priv(self)->title;
}

void dtk_shell_window_set_position(DtkShellWindow *self, int x, int y)
{
	g_return_if_fail(DTK_IS_SHELL_WINDOW(self));
	DtkShellWindowPrivate *priv = win_priv(self);
	gboolean changed = priv->x != x || priv->y != y;
	priv->x = x;
	priv->y = y;
	if (changed) {
		if (win_props[PROP_WIN_X])
			g_object_notify_by_pspec(G_OBJECT(self), win_props[PROP_WIN_X]);
		if (win_props[PROP_WIN_Y])
			g_object_notify_by_pspec(G_OBJECT(self), win_props[PROP_WIN_Y]);
		win_queue_geometry_changed(self);
	}
}

void dtk_shell_window_get_position(DtkShellWindow *self, int *x, int *y)
{
	g_return_if_fail(DTK_IS_SHELL_WINDOW(self));
	DtkShellWindowPrivate *priv = win_priv(self);
	if (x)
		*x = priv->x;
	if (y)
		*y = priv->y;
}

void dtk_shell_window_set_size(DtkShellWindow *self, int width, int height)
{
	g_return_if_fail(DTK_IS_SHELL_WINDOW(self));
	if (width < 1)
		width = 1;
	if (height < 1)
		height = 1;
	DtkShellWindowPrivate *priv = win_priv(self);
	gboolean changed = priv->width != width || priv->height != height;
	priv->width = width;
	priv->height = height;
	if (changed) {
		if (win_props[PROP_WIN_WIDTH])
			g_object_notify_by_pspec(G_OBJECT(self), win_props[PROP_WIN_WIDTH]);
		if (win_props[PROP_WIN_HEIGHT])
			g_object_notify_by_pspec(G_OBJECT(self), win_props[PROP_WIN_HEIGHT]);
		win_queue_geometry_changed(self);
		gtk_widget_queue_resize(GTK_WIDGET(self));
	}
}

void dtk_shell_window_get_size(DtkShellWindow *self, int *width, int *height)
{
	g_return_if_fail(DTK_IS_SHELL_WINDOW(self));
	DtkShellWindowPrivate *priv = win_priv(self);
	if (width)
		*width = priv->width;
	if (height)
		*height = priv->height;
}

void dtk_shell_window_set_geometry(DtkShellWindow *self, int x, int y, int width, int height)
{
	dtk_shell_window_set_position(self, x, y);
	dtk_shell_window_set_size(self, width, height);
}

gboolean dtk_shell_window_get_active(DtkShellWindow *self)
{
	g_return_val_if_fail(DTK_IS_SHELL_WINDOW(self), FALSE);
	return win_priv(self)->active;
}

gboolean dtk_shell_window_get_focused(DtkShellWindow *self)
{
	g_return_val_if_fail(DTK_IS_SHELL_WINDOW(self), FALSE);
	DtkShellWindowPrivate *priv = win_priv(self);
	if (!priv->shell || !priv->active)
		return FALSE;
	GtkRoot *root = dtk_shell_internal_get_root(priv->shell);
	if (!root)
		return FALSE;
	GtkWidget *focus = gtk_root_get_focus(root);
	return focus && (focus == GTK_WIDGET(self) ||
			 gtk_widget_is_ancestor(focus, GTK_WIDGET(self)));
}

void dtk_shell_window_set_active(DtkShellWindow *self, gboolean active)
{
	g_return_if_fail(DTK_IS_SHELL_WINDOW(self));
	DtkShellWindowPrivate *priv = win_priv(self);
	if (active) {
		if (priv->shell)
			dtk_shell_internal_activate_window(priv->shell, self, TRUE);
	} else if (priv->shell && dtk_shell_internal_is_active_window(priv->shell, self)) {
		dtk_shell_set_active_window(priv->shell, NULL);
	}
}

void dtk_shell_window_set_modal(DtkShellWindow *self, gboolean modal)
{
	g_return_if_fail(DTK_IS_SHELL_WINDOW(self));
	DtkShellWindowPrivate *priv = win_priv(self);
	modal = modal != FALSE;
	if (priv->modal == modal)
		return;
	priv->modal = modal;
	if (win_props[PROP_WIN_MODAL])
		g_object_notify_by_pspec(G_OBJECT(self), win_props[PROP_WIN_MODAL]);
	dtk_widget_style_invalidate_subtree(GTK_WIDGET(self));
	if (priv->shell)
		dtk_shell_internal_window_modal_changed(priv->shell, self);
	if (modal && priv->shell) {
		dtk_shell_present_window(priv->shell, self);
	}
}

gboolean dtk_shell_window_get_modal(DtkShellWindow *self)
{
	g_return_val_if_fail(DTK_IS_SHELL_WINDOW(self), FALSE);
	return win_priv(self)->modal;
}

void dtk_shell_window_set_resizable(DtkShellWindow *self, gboolean resizable)
{
	g_return_if_fail(DTK_IS_SHELL_WINDOW(self));
	DtkShellWindowPrivate *priv = win_priv(self);
	resizable = resizable != FALSE;
	if (priv->resizable == resizable)
		return;
	priv->resizable = resizable;
	if (win_props[PROP_WIN_RESIZABLE])
		g_object_notify_by_pspec(G_OBJECT(self), win_props[PROP_WIN_RESIZABLE]);
}

gboolean dtk_shell_window_get_resizable(DtkShellWindow *self)
{
	g_return_val_if_fail(DTK_IS_SHELL_WINDOW(self), FALSE);
	return win_priv(self)->resizable;
}

void dtk_shell_window_set_movable(DtkShellWindow *self, gboolean movable)
{
	g_return_if_fail(DTK_IS_SHELL_WINDOW(self));
	DtkShellWindowPrivate *priv = win_priv(self);
	movable = movable != FALSE;
	if (priv->movable == movable)
		return;
	priv->movable = movable;
	if (win_props[PROP_WIN_MOVABLE])
		g_object_notify_by_pspec(G_OBJECT(self), win_props[PROP_WIN_MOVABLE]);
}

gboolean dtk_shell_window_get_movable(DtkShellWindow *self)
{
	g_return_val_if_fail(DTK_IS_SHELL_WINDOW(self), FALSE);
	return win_priv(self)->movable;
}

void dtk_shell_window_set_fullscreen(DtkShellWindow *self, gboolean fullscreen)
{
	g_return_if_fail(DTK_IS_SHELL_WINDOW(self));
	DtkShellWindowPrivate *priv = win_priv(self);
	fullscreen = fullscreen != FALSE;
	if (priv->fullscreen == fullscreen)
		return;
	priv->fullscreen = fullscreen;
	if (win_props[PROP_WIN_FULLSCREEN])
		g_object_notify_by_pspec(G_OBJECT(self), win_props[PROP_WIN_FULLSCREEN]);
	if (priv->shell)
		dtk_shell_internal_window_geometry_changed(priv->shell, self);
	gtk_widget_queue_draw(GTK_WIDGET(self));
}

gboolean dtk_shell_window_get_fullscreen(DtkShellWindow *self)
{
	g_return_val_if_fail(DTK_IS_SHELL_WINDOW(self), FALSE);
	return win_priv(self)->fullscreen;
}

void dtk_shell_window_set_decoration(DtkShellWindow *self, DtkShellWindowDecoration decoration)
{
	g_return_if_fail(DTK_IS_SHELL_WINDOW(self));
	if (decoration < DTK_SHELL_WINDOW_DECORATION_NONE ||
	    decoration > DTK_SHELL_WINDOW_DECORATION_CUSTOM)
		return;
	DtkShellWindowPrivate *priv = win_priv(self);
	if (priv->decoration == decoration)
		return;
	priv->decoration = decoration;
	win_update_close_button(self);
	dtk_widget_style_invalidate_subtree(GTK_WIDGET(self));
	if (win_props[PROP_WIN_DECORATION])
		g_object_notify_by_pspec(G_OBJECT(self), win_props[PROP_WIN_DECORATION]);
	gtk_widget_queue_resize(GTK_WIDGET(self));
	gtk_widget_queue_draw(GTK_WIDGET(self));
	if (priv->shell)
		dtk_shell_internal_window_geometry_changed(priv->shell, self);
}

DtkShellWindowDecoration dtk_shell_window_get_decoration(DtkShellWindow *self)
{
	g_return_val_if_fail(DTK_IS_SHELL_WINDOW(self), DTK_SHELL_WINDOW_DECORATION_NONE);
	return win_priv(self)->decoration;
}

void dtk_shell_window_set_custom_title(DtkShellWindow *self, GtkWidget *title_widget)
{
	g_return_if_fail(DTK_IS_SHELL_WINDOW(self));
	g_return_if_fail(title_widget == NULL || GTK_IS_WIDGET(title_widget));
	DtkShellWindowPrivate *priv = win_priv(self);
	if (priv->custom_title == title_widget)
		return;
	if (priv->custom_title) {
		GtkWidget *old = priv->custom_title;
		priv->custom_title = NULL;
		gtk_widget_unparent(old);
	}
	if (title_widget) {
		if (gtk_widget_get_parent(title_widget) != NULL) {
			g_warning("dtk_shell_window_set_custom_title: widget already has a parent");
		} else {
			priv->custom_title = title_widget;
			gtk_widget_set_parent(title_widget, GTK_WIDGET(self));
			gtk_widget_set_can_target(title_widget, FALSE);
		}
	}
	if (win_props[PROP_WIN_CUSTOM_TITLE])
		g_object_notify_by_pspec(G_OBJECT(self), win_props[PROP_WIN_CUSTOM_TITLE]);
	gtk_widget_queue_resize(GTK_WIDGET(self));
	gtk_widget_queue_draw(GTK_WIDGET(self));
}

GtkWidget *dtk_shell_window_get_custom_title(DtkShellWindow *self)
{
	g_return_val_if_fail(DTK_IS_SHELL_WINDOW(self), NULL);
	return win_priv(self)->custom_title;
}

void dtk_shell_window_set_closable(DtkShellWindow *self, gboolean closable)
{
	g_return_if_fail(DTK_IS_SHELL_WINDOW(self));
	DtkShellWindowPrivate *priv = win_priv(self);
	closable = closable != FALSE;
	if (priv->closable == closable)
		return;
	priv->closable = closable;
	win_update_close_button(self);
	if (win_props[PROP_WIN_CLOSABLE])
		g_object_notify_by_pspec(G_OBJECT(self), win_props[PROP_WIN_CLOSABLE]);
	gtk_widget_queue_resize(GTK_WIDGET(self));
	gtk_widget_queue_draw(GTK_WIDGET(self));
}

gboolean dtk_shell_window_get_closable(DtkShellWindow *self)
{
	g_return_val_if_fail(DTK_IS_SHELL_WINDOW(self), TRUE);
	return win_priv(self)->closable;
}

void dtk_shell_window_close(DtkShellWindow *self)
{
	g_return_if_fail(DTK_IS_SHELL_WINDOW(self));
	DtkShellWindowPrivate *priv = win_priv(self);
	if (priv->shell) {
		dtk_shell_internal_window_close_requested(priv->shell, self);
		return;
	}
	if (dtk_shell_window_internal_emit_close_request(self))
		return;
	dtk_shell_window_internal_emit_closed(self);
}

DtkShell *dtk_shell_window_get_shell(DtkShellWindow *self)
{
	g_return_val_if_fail(DTK_IS_SHELL_WINDOW(self), NULL);
	return win_priv(self)->shell;
}

/* ------------------------------------------------------------------ */
/* Focus / signals                                                     */
/* ------------------------------------------------------------------ */

static void win_append_focusable(GtkWidget *widget, GPtrArray *out)
{
	if (!widget || !gtk_widget_get_visible(widget) || !gtk_widget_get_child_visible(widget) ||
	    !gtk_widget_is_sensitive(widget))
		return;
	if (gtk_widget_has_css_class(widget, "shell-window-close"))
		return;
	if (gtk_widget_get_can_focus(widget) || GTK_IS_BUTTON(widget))
		g_ptr_array_add(out, widget);
	GtkWidgetPrivate *priv = dtk_widget_get_priv(widget);
	for (GList *l = priv->children; l; l = l->next)
		win_append_focusable(l->data, out);
}

void dtk_shell_window_internal_save_focus(DtkShellWindow *window)
{
	DtkShellWindowPrivate *priv = win_priv(window);
	win_clear_weak(&priv->last_focus);
	if (!priv->shell)
		return;
	GtkRoot *root = dtk_shell_internal_get_root(priv->shell);
	if (!root)
		return;
	GtkWidget *focus = gtk_root_get_focus(root);
	if (focus && focus != GTK_WIDGET(window) &&
	    widget_is_descendant(focus, GTK_WIDGET(window)))
		win_set_weak(&priv->last_focus, focus);
}

void dtk_shell_window_internal_focus_default(DtkShellWindow *window)
{
	DtkShellWindowPrivate *priv = win_priv(window);
	GtkWidget *widget = GTK_WIDGET(window);
	GtkRoot *root = priv->shell ? dtk_shell_internal_get_root(priv->shell) : NULL;
	if (priv->last_focus) {
		GtkWidget *target = priv->last_focus;
		if (widget_is_descendant(target, widget) && gtk_widget_get_visible(target) &&
		    gtk_widget_is_sensitive(target)) {
			if (gtk_widget_grab_focus(target))
				return;
		}
	}
	GPtrArray *list = g_ptr_array_new();
	win_append_focusable(widget, list);
	GtkWidget *first = list->len > 0 ? g_ptr_array_index(list, 0) : NULL;
	g_ptr_array_free(list, TRUE);
	if (first && gtk_widget_grab_focus(first))
		return;
	if (root)
		gtk_root_set_focus(root, widget);
}

void dtk_shell_window_internal_restore_focus(DtkShellWindow *window)
{
	DtkShellWindowPrivate *priv = win_priv(window);
	if (!priv->shell)
		return;
	GtkRoot *root = dtk_shell_internal_get_root(priv->shell);
	if (!root)
		return;
	GtkWidget *focus = gtk_root_get_focus(root);
	if (focus && widget_is_descendant(focus, GTK_WIDGET(window)))
		return;
	dtk_shell_window_internal_focus_default(window);
}

void dtk_shell_window_internal_focus_to_window(DtkShellWindow *window)
{
	DtkShellWindowPrivate *priv = win_priv(window);
	GtkRoot *root = priv->shell ? dtk_shell_internal_get_root(priv->shell) : NULL;
	if (!root)
		return;
	GtkWidget *focus = gtk_root_get_focus(root);
	if (focus && widget_is_descendant(focus, GTK_WIDGET(window)))
		return;
	dtk_shell_window_internal_focus_default(window);
}

gboolean dtk_shell_window_internal_emit_close_request(DtkShellWindow *window)
{
	gboolean handled = FALSE;
	g_signal_emit(window, win_signals[SIG_CLOSE_REQUEST], 0, &handled);
	return handled;
}

void dtk_shell_window_internal_emit_closed(DtkShellWindow *window)
{
	g_signal_emit(window, win_signals[SIG_CLOSED], 0);
}

static void win_close_clicked(GtkButton *button, gpointer data)
{
	(void)button;
	dtk_shell_window_close(DTK_SHELL_WINDOW(data));
}

/* ------------------------------------------------------------------ */
/* Layout / snapshot                                                   */
/* ------------------------------------------------------------------ */

static void dtk_shell_window_measure(GtkWidget *widget, GtkOrientation orientation, int for_size,
				     int *minimum, int *natural, int *min_baseline,
				     int *nat_baseline)
{
	DtkShellWindow *self = DTK_SHELL_WINDOW(widget);
	DtkShellWindowPrivate *priv = win_priv(self);
	int cmin = 0, cnat = 0;
	if (priv->content && gtk_widget_get_visible(priv->content)) {
		gtk_widget_measure(priv->content, orientation, for_size, &cmin, &cnat, NULL, NULL);
	}
	int header = win_header_height(self);
	int extra = 2 * SHELL_WINDOW_BORDER + (orientation == GTK_ORIENTATION_VERTICAL ? header : 0);
	int min = cmin + extra;
	int nat = cnat + extra;
	int explicit = orientation == GTK_ORIENTATION_HORIZONTAL ? priv->width : priv->height;
	if (explicit > nat)
		nat = explicit;
	if (nat < min)
		nat = min;
	if (min < 1)
		min = 1;
	*minimum = min;
	*natural = nat;
	if (min_baseline)
		*min_baseline = -1;
	if (nat_baseline)
		*nat_baseline = -1;
}

static void dtk_shell_window_allocate(GtkWidget *widget, int width, int height, int baseline)
{
	(void)baseline;
	DtkShellWindow *self = DTK_SHELL_WINDOW(widget);
	DtkShellWindowPrivate *priv = win_priv(self);
	if (priv->content && gtk_widget_get_visible(priv->content)) {
		int cx = 0, cy = 0, cw = 0, ch = 0;
		win_content_rect(self, width, height, &cx, &cy, &cw, &ch);
		dtk_widget_layout_child(widget, priv->content, cx, cy, cw, ch, -1);
	}
	if (priv->custom_title && gtk_widget_get_visible(priv->custom_title)) {
		if (priv->decoration == DTK_SHELL_WINDOW_DECORATION_CUSTOM &&
		    win_header_visible(self)) {
			int tx = 0, ty = 0, tw = 0, th = 0;
			win_custom_title_rect(self, width, height, &tx, &ty, &tw, &th);
				GtkAllocation trect = GDK_RECTANGLE_INIT(tx, ty, tw, th);
			gtk_widget_size_allocate(priv->custom_title, &trect, -1);
		} else {
			GtkAllocation zrect = GDK_RECTANGLE_INIT(0, 0, 0, 0);
			gtk_widget_size_allocate(priv->custom_title, &zrect, -1);
		}
	}
	if (priv->close_button && gtk_widget_get_visible(priv->close_button)) {
		int bx = 0, by = 0, bw = 0, bh = 0;
		win_close_button_rect(self, width, height, &bx, &by, &bw, &bh);
		GtkAllocation brect = GDK_RECTANGLE_INIT(bx, by, bw, bh);
		gtk_widget_size_allocate(priv->close_button, &brect, -1);
	}
}

static void dtk_shell_window_snapshot(GtkWidget *widget, GtkSnapshot *snapshot)
{
	DtkShellWindow *self = DTK_SHELL_WINDOW(widget);
	DtkShellWindowPrivate *priv = win_priv(self);
	int w = gtk_widget_get_width(widget);
	int h = gtk_widget_get_height(widget);
	if (w <= 0 || h <= 0)
		return;
	gboolean active = priv->active;
	guint32 border = active ? 0xff3584e4u : 0xff5a5a5au;
	guint32 bg = 0xff2d2d2du;
	guint32 header_bg = active ? 0xff3d3d3du : 0xff373737u;
	dtk_wx_draw_rounded(snapshot, 0.0f, 0.0f, (float)w, (float)h, 8.0f, border);
	dtk_wx_draw_rounded(snapshot, 1.0f, 1.0f, (float)w - 2.0f, (float)h - 2.0f, 7.0f, bg);
	if (win_header_visible(self)) {
		int header = win_header_height(self);
		float hh = (float)header;
		if (1.0f + hh > (float)h - 1.0f)
			hh = (float)h > 2.0f ? (float)h - 2.0f : 0.0f;
		if (hh > 0.0f) {
			dtk_wx_draw_rounded(snapshot, 1.0f, 1.0f, (float)w - 2.0f, hh, 7.0f,
					    header_bg);
			GdkRGBA line = dtk_rgba_from_argb(0x44555555u);
			graphene_rect_t lr = GRAPHENE_RECT_INIT(1.0f, 1.0f + hh - 1.0f,
								(float)w - 2.0f, 1.0f);
			gtk_snapshot_append_color(snapshot, &line, &lr);
		}
		const char *title = priv->title ? priv->title : "";
		if (priv->decoration != DTK_SHELL_WINDOW_DECORATION_CUSTOM && title && *title) {
			int th = 0;
			dtk_text_measure_styled(13, 600, FALSE, FALSE, title, -1, NULL, &th);
			float ty = 1.0f + (hh - (float)(th > 0 ? th : 16)) * 0.5f;
			GdkRGBA fg = dtk_rgba_from_argb(0xffeeeeecu);
			dtk_widget_append_text(widget, snapshot, title, &fg, 10.0f, ty);
		}
	}
	if (priv->custom_title && gtk_widget_get_visible(priv->custom_title) &&
	    priv->decoration == DTK_SHELL_WINDOW_DECORATION_CUSTOM)
		gtk_widget_snapshot_child(widget, priv->custom_title, snapshot);
	if (priv->content && gtk_widget_get_visible(priv->content)) {
		int cx = 0, cy = 0, cw = 0, ch = 0;
		win_content_rect(self, w, h, &cx, &cy, &cw, &ch);
		if (cw > 0 && ch > 0) {
			gtk_snapshot_save(snapshot);
			gtk_snapshot_push_clip(snapshot,
					       &GRAPHENE_RECT_INIT((float)cx, (float)cy,
								   (float)cw, (float)ch));
			dtk_widget_snapshot(priv->content, snapshot);
			gtk_snapshot_pop(snapshot);
			gtk_snapshot_restore(snapshot);
		}
	}
	if (priv->close_button && gtk_widget_get_visible(priv->close_button))
		gtk_widget_snapshot_child(widget, priv->close_button, snapshot);
}

/* ------------------------------------------------------------------ */
/* Pointer / keyboard                                                  */
/* ------------------------------------------------------------------ */

static gboolean win_pointer_press_pre(GtkWidget *widget, double x, double y)
{
	(void)x;
	(void)y;
	DtkShellWindow *self = DTK_SHELL_WINDOW(widget);
	DtkShellWindowPrivate *priv = win_priv(self);
	if (priv->shell)
		dtk_shell_internal_activate_window(priv->shell, self, TRUE);
	return FALSE;
}

static void win_begin_drag(DtkShellWindow *self, double root_x, double root_y, gboolean resize,
			   int edge)
{
	DtkShellWindowPrivate *priv = win_priv(self);
	priv->drag_mode = resize ? WIN_DRAG_RESIZE : WIN_DRAG_MOVE;
	priv->drag_edge = edge;
	priv->drag_start_root_x = root_x;
	priv->drag_start_root_y = root_y;
	priv->drag_orig_x = priv->x;
	priv->drag_orig_y = priv->y;
	priv->drag_orig_width = priv->width;
	priv->drag_orig_height = priv->height;
}

static int win_edge_at(double x, double y, int width, int height)
{
	double edge = SHELL_WINDOW_EDGE;
	int bits = 0;
	if (x < edge)
		bits |= 1;
	else if (x > (double)width - edge)
		bits |= 2;
	if (y < edge)
		bits |= 4;
	else if (y > (double)height - edge)
		bits |= 8;
	return bits;
}

static gboolean win_pointer_press(GtkWidget *widget, double x, double y)
{
	DtkShellWindow *self = DTK_SHELL_WINDOW(widget);
	DtkShellWindowPrivate *priv = win_priv(self);
	if (!gtk_widget_is_sensitive(widget) || !gtk_widget_contains(widget, x, y))
		return FALSE;
	if (priv->shell)
		dtk_shell_internal_activate_window(priv->shell, self, TRUE);
	int width = gtk_widget_get_width(widget);
	int height = gtk_widget_get_height(widget);
	int ox = 0, oy = 0;
	dtk_widget_get_root_offset(widget, &ox, &oy);
	double root_x = (double)ox + x;
	double root_y = (double)oy + y;
	if (priv->resizable && !priv->fullscreen) {
		int edge = win_edge_at(x, y, width, height);
		if (edge) {
			win_begin_drag(self, root_x, root_y, TRUE, edge);
			return TRUE;
		}
	}
	if (priv->movable && !priv->fullscreen) {
		int header = win_header_height(self);
		gboolean in_header = priv->decoration != DTK_SHELL_WINDOW_DECORATION_NONE &&
				     y < (double)header + SHELL_WINDOW_BORDER;
		gboolean undecorated_body =
			priv->decoration == DTK_SHELL_WINDOW_DECORATION_NONE;
		if (in_header || undecorated_body) {
			win_begin_drag(self, root_x, root_y, FALSE, 0);
			return TRUE;
		}
	}
	return TRUE;
}

static gboolean win_pointer_motion(GtkWidget *widget, double x, double y)
{
	DtkShellWindow *self = DTK_SHELL_WINDOW(widget);
	DtkShellWindowPrivate *priv = win_priv(self);
	if (priv->drag_mode == WIN_DRAG_NONE)
		return FALSE;
	if (!priv->shell)
		return TRUE;
	int ox = 0, oy = 0;
	dtk_widget_get_root_offset(widget, &ox, &oy);
	double root_x = (double)ox + x;
	double root_y = (double)oy + y;
	double dx = root_x - priv->drag_start_root_x;
	double dy = root_y - priv->drag_start_root_y;
	if (priv->drag_mode == WIN_DRAG_MOVE) {
		int nx = priv->drag_orig_x + (int)llround(dx);
		int ny = priv->drag_orig_y + (int)llround(dy);
		if (nx != priv->x || ny != priv->y)
			dtk_shell_window_set_position(self, nx, ny);
		return TRUE;
	}
	int nx = priv->drag_orig_x;
	int ny = priv->drag_orig_y;
	int nw = priv->drag_orig_width;
	int nh = priv->drag_orig_height;
	int edge = priv->drag_edge;
	if (edge & 1) {
		int delta = (int)llround(dx);
		nx = priv->drag_orig_x + delta;
		nw = priv->drag_orig_width - delta;
		if (nw < SHELL_WINDOW_MIN_WIDTH) {
			nw = SHELL_WINDOW_MIN_WIDTH;
			nx = priv->drag_orig_x + priv->drag_orig_width - nw;
		}
	} else if (edge & 2) {
		nw = priv->drag_orig_width + (int)llround(dx);
		if (nw < SHELL_WINDOW_MIN_WIDTH)
			nw = SHELL_WINDOW_MIN_WIDTH;
	}
	if (edge & 4) {
		int delta = (int)llround(dy);
		ny = priv->drag_orig_y + delta;
		nh = priv->drag_orig_height - delta;
		if (nh < SHELL_WINDOW_MIN_HEIGHT) {
			nh = SHELL_WINDOW_MIN_HEIGHT;
			ny = priv->drag_orig_y + priv->drag_orig_height - nh;
		}
	} else if (edge & 8) {
		nh = priv->drag_orig_height + (int)llround(dy);
		if (nh < SHELL_WINDOW_MIN_HEIGHT)
			nh = SHELL_WINDOW_MIN_HEIGHT;
	}
	if (nx != priv->x || ny != priv->y)
		dtk_shell_window_set_position(self, nx, ny);
	if (nw != priv->width || nh != priv->height)
		dtk_shell_window_set_size(self, nw, nh);
	return TRUE;
}

static gboolean win_pointer_release(GtkWidget *widget, double x, double y)
{
	(void)x;
	(void)y;
	DtkShellWindowPrivate *priv = win_priv(DTK_SHELL_WINDOW(widget));
	gboolean was_dragging = priv->drag_mode != WIN_DRAG_NONE;
	priv->drag_mode = WIN_DRAG_NONE;
	return was_dragging || gtk_widget_contains(widget, x, y);
}

static void win_pointer_cancel(GtkWidget *widget)
{
	win_priv(DTK_SHELL_WINDOW(widget))->drag_mode = WIN_DRAG_NONE;
}

static gboolean win_key_handler(GtkWidget *widget, GdkEvent *event, gpointer data)
{
	(void)data;
	if (gdk_event_get_event_type(event) != GDK_KEY_PRESS)
		return FALSE;
	guint keyval = gdk_key_event_get_keyval(event);
	if (keyval != GDK_KEY_Tab && keyval != GDK_KEY_ISO_Left_Tab)
		return FALSE;
	gboolean backward = keyval == GDK_KEY_ISO_Left_Tab ||
			    (gdk_event_get_modifier_state(event) & GDK_SHIFT_MASK) != 0;
	GPtrArray *list = g_ptr_array_new();
	win_append_focusable(widget, list);
	if (list->len == 0) {
		g_ptr_array_free(list, TRUE);
		return TRUE;
	}
	DtkShellWindow *self = DTK_SHELL_WINDOW(widget);
	DtkShellWindowPrivate *priv = win_priv(self);
	GtkRoot *root = priv->shell ? dtk_shell_internal_get_root(priv->shell) : NULL;
	GtkWidget *focus = root ? gtk_root_get_focus(root) : NULL;
	int idx = -1;
	for (guint i = 0; i < list->len; i++) {
		if (g_ptr_array_index(list, i) == focus) {
			idx = (int)i;
			break;
		}
	}
	int target;
	if (backward)
		target = idx < 0 ? (int)list->len - 1 :
				   (idx + (int)list->len - 1) % (int)list->len;
	else
		target = idx < 0 ? 0 : (idx + 1) % (int)list->len;
	GtkWidget *next = g_ptr_array_index(list, (guint)target);
	g_ptr_array_free(list, TRUE);
	if (next != focus)
		gtk_widget_grab_focus(next);
	return TRUE;
}

/* ------------------------------------------------------------------ */
/* GObject plumbing                                                    */
/* ------------------------------------------------------------------ */

static void dtk_shell_window_set_property(GObject *object, guint prop_id, const GValue *value,
					  GParamSpec *pspec)
{
	(void)pspec;
	DtkShellWindow *self = DTK_SHELL_WINDOW(object);
	switch (prop_id) {
	case PROP_WIN_TITLE:
		dtk_shell_window_set_title(self, g_value_get_string(value));
		break;
	case PROP_WIN_CONTENT:
	case PROP_WIN_CHILD:
		dtk_shell_window_set_content(self, g_value_get_object(value));
		break;
	case PROP_WIN_X:
		dtk_shell_window_set_position(self, g_value_get_int(value), win_priv(self)->y);
		break;
	case PROP_WIN_Y:
		dtk_shell_window_set_position(self, win_priv(self)->x, g_value_get_int(value));
		break;
	case PROP_WIN_WIDTH:
		dtk_shell_window_set_size(self, g_value_get_int(value), win_priv(self)->height);
		break;
	case PROP_WIN_HEIGHT:
		dtk_shell_window_set_size(self, win_priv(self)->width, g_value_get_int(value));
		break;
	case PROP_WIN_ACTIVE:
		dtk_shell_window_set_active(self, g_value_get_boolean(value));
		break;
	case PROP_WIN_MODAL:
		dtk_shell_window_set_modal(self, g_value_get_boolean(value));
		break;
	case PROP_WIN_RESIZABLE:
		dtk_shell_window_set_resizable(self, g_value_get_boolean(value));
		break;
	case PROP_WIN_MOVABLE:
		dtk_shell_window_set_movable(self, g_value_get_boolean(value));
		break;
	case PROP_WIN_FULLSCREEN:
		dtk_shell_window_set_fullscreen(self, g_value_get_boolean(value));
		break;
	case PROP_WIN_DECORATION:
		dtk_shell_window_set_decoration(self,
						(DtkShellWindowDecoration)g_value_get_int(value));
		break;
	case PROP_WIN_CUSTOM_TITLE:
		dtk_shell_window_set_custom_title(self, g_value_get_object(value));
		break;
	case PROP_WIN_CLOSABLE:
		dtk_shell_window_set_closable(self, g_value_get_boolean(value));
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
		break;
	}
}

static void dtk_shell_window_get_property(GObject *object, guint prop_id, GValue *value,
					  GParamSpec *pspec)
{
	(void)pspec;
	DtkShellWindow *self = DTK_SHELL_WINDOW(object);
	DtkShellWindowPrivate *priv = win_priv(self);
	switch (prop_id) {
	case PROP_WIN_TITLE:
		g_value_set_string(value, priv->title);
		break;
	case PROP_WIN_CONTENT:
	case PROP_WIN_CHILD:
		g_value_set_object(value, priv->content);
		break;
	case PROP_WIN_X:
		g_value_set_int(value, priv->x);
		break;
	case PROP_WIN_Y:
		g_value_set_int(value, priv->y);
		break;
	case PROP_WIN_WIDTH:
		g_value_set_int(value, priv->width);
		break;
	case PROP_WIN_HEIGHT:
		g_value_set_int(value, priv->height);
		break;
	case PROP_WIN_ACTIVE:
		g_value_set_boolean(value, priv->active);
		break;
	case PROP_WIN_FOCUSED:
		g_value_set_boolean(value, dtk_shell_window_get_focused(self));
		break;
	case PROP_WIN_MODAL:
		g_value_set_boolean(value, priv->modal);
		break;
	case PROP_WIN_RESIZABLE:
		g_value_set_boolean(value, priv->resizable);
		break;
	case PROP_WIN_MOVABLE:
		g_value_set_boolean(value, priv->movable);
		break;
	case PROP_WIN_FULLSCREEN:
		g_value_set_boolean(value, priv->fullscreen);
		break;
	case PROP_WIN_DECORATION:
		g_value_set_int(value, (int)priv->decoration);
		break;
	case PROP_WIN_CUSTOM_TITLE:
		g_value_set_object(value, priv->custom_title);
		break;
	case PROP_WIN_CLOSABLE:
		g_value_set_boolean(value, priv->closable);
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
		break;
	}
}

static void dtk_shell_window_dispose(GObject *object)
{
	DtkShellWindow *self = DTK_SHELL_WINDOW(object);
	DtkShellWindowPrivate *priv = win_priv(self);
	if (priv->shell) {
		DtkShell *shell = priv->shell;
		dtk_shell_internal_window_disposing(shell, self);
		dtk_shell_window_internal_set_shell(self, NULL);
	}
	win_clear_weak(&priv->last_focus);
	priv->content = NULL;
	priv->custom_title = NULL;
	priv->close_button = NULL;
	G_OBJECT_CLASS(dtk_shell_window_parent_class)->dispose(object);
}

static void dtk_shell_window_finalize(GObject *object)
{
	DtkShellWindow *self = DTK_SHELL_WINDOW(object);
	DtkShellWindowPrivate *priv = win_priv(self);
	g_free(priv->title);
	G_OBJECT_CLASS(dtk_shell_window_parent_class)->finalize(object);
}

static void dtk_shell_window_class_init(DtkShellWindowClass *klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS(klass);
	GtkWidgetClass *widget_class = GTK_WIDGET_CLASS(klass);
	object_class->set_property = dtk_shell_window_set_property;
	object_class->get_property = dtk_shell_window_get_property;
	object_class->dispose = dtk_shell_window_dispose;
	object_class->finalize = dtk_shell_window_finalize;
	widget_class->measure = dtk_shell_window_measure;
	widget_class->size_allocate = dtk_shell_window_allocate;
	widget_class->snapshot = dtk_shell_window_snapshot;
	widget_class->pointer_press_pre = win_pointer_press_pre;
	widget_class->pointer_press = win_pointer_press;
	widget_class->pointer_motion = win_pointer_motion;
	widget_class->pointer_release = win_pointer_release;
	widget_class->pointer_cancel = win_pointer_cancel;
	gtk_widget_class_set_css_name(widget_class, "shell-window");

	win_props[PROP_WIN_TITLE] = g_param_spec_string("title", "Title", "Window title", "",
							G_PARAM_READWRITE);
	win_props[PROP_WIN_CONTENT] =
		g_param_spec_object("content", "Content", "Content widget", GTK_TYPE_WIDGET,
				    G_PARAM_READWRITE);
	win_props[PROP_WIN_CHILD] =
		g_param_spec_object("child", "Child", "Content widget alias", GTK_TYPE_WIDGET,
				    G_PARAM_READWRITE);
	win_props[PROP_WIN_X] =
		g_param_spec_int("x", "X", "Horizontal position", -100000, 100000, 0,
				 G_PARAM_READWRITE);
	win_props[PROP_WIN_Y] =
		g_param_spec_int("y", "Y", "Vertical position", -100000, 100000, 0,
				 G_PARAM_READWRITE);
	win_props[PROP_WIN_WIDTH] =
		g_param_spec_int("width", "Width", "Window width", 1, 100000, 320,
				 G_PARAM_READWRITE);
	win_props[PROP_WIN_HEIGHT] =
		g_param_spec_int("height", "Height", "Window height", 1, 100000, 200,
				 G_PARAM_READWRITE);
	win_props[PROP_WIN_ACTIVE] = g_param_spec_boolean("active", "Active", "Is active window",
							  FALSE, G_PARAM_READWRITE);
	win_props[PROP_WIN_FOCUSED] = g_param_spec_boolean(
		"focused", "Focused", "Is active window owning keyboard focus", FALSE,
		G_PARAM_READABLE);
	win_props[PROP_WIN_MODAL] = g_param_spec_boolean("modal", "Modal", "Is modal", FALSE,
							 G_PARAM_READWRITE);
	win_props[PROP_WIN_RESIZABLE] = g_param_spec_boolean("resizable", "Resizable",
							     "Can resize interactively", TRUE,
							     G_PARAM_READWRITE);
	win_props[PROP_WIN_MOVABLE] = g_param_spec_boolean("movable", "Movable",
							   "Can move interactively", TRUE,
							   G_PARAM_READWRITE);
	win_props[PROP_WIN_FULLSCREEN] = g_param_spec_boolean("fullscreen", "Fullscreen",
							      "Fill the shell area", FALSE,
							      G_PARAM_READWRITE);
	win_props[PROP_WIN_DECORATION] =
		g_param_spec_int("decoration", "Decoration", "Decoration mode", 0, 2,
				 DTK_SHELL_WINDOW_DECORATION_SIMPLE, G_PARAM_READWRITE);
	win_props[PROP_WIN_CUSTOM_TITLE] =
		g_param_spec_object("custom-title", "Custom title", "Custom title widget",
				    GTK_TYPE_WIDGET, G_PARAM_READWRITE);
	win_props[PROP_WIN_CLOSABLE] = g_param_spec_boolean("closable", "Closable",
							    "Show close button", TRUE,
							    G_PARAM_READWRITE);
	g_object_class_install_properties(object_class, N_WIN_PROPS, win_props);

	win_signals[SIG_CLOSE_REQUEST] =
		g_signal_new("close-request", DTK_TYPE_SHELL_WINDOW, G_SIGNAL_RUN_LAST, 0, NULL,
			     NULL, NULL, G_TYPE_BOOLEAN, 0);
	win_signals[SIG_CLOSED] = g_signal_new("closed", DTK_TYPE_SHELL_WINDOW,
					       G_SIGNAL_RUN_LAST, 0, NULL, NULL, NULL,
					       G_TYPE_NONE, 0);
}

static void dtk_shell_window_init(DtkShellWindow *self)
{
	DtkShellWindowPrivate *priv = win_priv(self);
	priv->x = 0;
	priv->y = 0;
	priv->width = 320;
	priv->height = 200;
	priv->resizable = TRUE;
	priv->movable = TRUE;
	priv->closable = TRUE;
	priv->decoration = DTK_SHELL_WINDOW_DECORATION_SIMPLE;
	priv->title = g_strdup("");
	priv->drag_mode = WIN_DRAG_NONE;
	gtk_widget_add_css_class(GTK_WIDGET(self), "shell-window");
	gtk_widget_set_can_target(GTK_WIDGET(self), TRUE);
	priv->close_button = gtk_button_new_with_label("x");
	gtk_widget_set_css_name(priv->close_button, "shell-window-close");
	gtk_widget_add_css_class(priv->close_button, "shell-window-close");
	gtk_widget_set_can_focus(priv->close_button, FALSE);
	gtk_widget_set_size_request(priv->close_button, 22, 22);
	gtk_widget_set_parent(priv->close_button, GTK_WIDGET(self));
	g_signal_connect(priv->close_button, "clicked", G_CALLBACK(win_close_clicked), self);
	win_update_close_button(self);
	dtk_widget_set_key_handler(GTK_WIDGET(self), win_key_handler, NULL);
}
