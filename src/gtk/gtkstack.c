/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK GtkStack and GtkStackPage.
 *
 * Pages are owned by the stack (GPtrArray of strong references) and each page
 * holds a strong reference to its child widget, which is also parented to the
 * stack. Only the selected visible page is allocated to the full inner area
 * and painted; all other page widgets receive a zero allocation. Page
 * transitions are stored for compatibility but switch immediately (no timers
 * or animation frames are created).
 */
#include "gtk-private.h"
#include "dtk-animation.h"

#include <math.h>
#include <string.h>

struct _GtkStackPage {
	GObject parent_instance;
	GtkStack *stack; /* borrowed; NULL if detached */
	GtkWidget *child; /* owned ref while set; parented to stack when attached */
	char *name;
	char *title;
	char *icon_name;
	gboolean visible;
	gboolean needs_attention;
	gboolean use_underline;
};

typedef struct {
	GPtrArray *pages; /* GtkStackPage* strong refs in page order */
	GtkStackPage *visible_page; /* borrowed from pages, or NULL */
	guint next_page_id;
	gboolean hhomogeneous;
	gboolean vhomogeneous;
	GtkStackTransitionType transition_type;
	guint transition_duration;
	gboolean interpolate_size;
	/* Transition state (layer-cached, frame-clock driven). */
	GtkStackPage *transition_from; /* borrowed page, or NULL */
	DtkLayer *from_layer;
	DtkLayer *to_layer;
	DtkTimeline *timeline;
	double transition_progress;
	GtkStackTransitionType active_transition_type;
	gboolean transition_running;
	gboolean from_layer_valid;
	gboolean to_layer_valid;
	int layer_w;
	int layer_h;
	GObject *pages_model; /* owned GtkStackPages */
} GtkStackPrivate;

static GParamSpec *stack_props[10];
static GParamSpec *page_props[8];

enum {
	SPROP_0 = 0,
	SPROP_HHOMOGENEOUS,
	SPROP_VHOMOGENEOUS,
	SPROP_VISIBLE_CHILD,
	SPROP_VISIBLE_CHILD_NAME,
	SPROP_TRANSITION_DURATION,
	SPROP_TRANSITION_TYPE,
	SPROP_TRANSITION_RUNNING,
	SPROP_INTERPOLATE_SIZE,
	N_STACK_PROPS
};

enum {
	PPROP_0 = 0,
	PPROP_CHILD,
	PPROP_NAME,
	PPROP_TITLE,
	PPROP_ICON_NAME,
	PPROP_VISIBLE,
	PPROP_NEEDS_ATTENTION,
	PPROP_USE_UNDERLINE,
	N_PAGE_PROPS
};

struct _GtkStack {
	GtkWidget parent_instance;
};

G_DEFINE_FINAL_TYPE_WITH_PRIVATE(GtkStack, gtk_stack, GTK_TYPE_WIDGET)

static GtkStackPrivate *stack_priv(GtkStack *stack)
{
	return g_type_instance_get_private((GTypeInstance *)stack, GTK_TYPE_STACK);
}

static void stack_pages_notify_items(GtkStack *stack, guint position, guint removed,
				     guint added);
static void stack_pages_sync_selection(GtkStack *stack);

G_DEFINE_FINAL_TYPE(GtkStackPage, gtk_stack_page, G_TYPE_OBJECT)

/* ------------------------------------------------------------------ */
/* Page implementation                                                 */
/* ------------------------------------------------------------------ */

static void stack_queue_update(GtkStack *stack)
{
	if (!stack)
		return;
	gtk_widget_queue_resize(GTK_WIDGET(stack));
	gtk_widget_queue_draw(GTK_WIDGET(stack));
}

static void stack_transition_notify_running(GtkStack *stack, gboolean running)
{
	g_object_notify_by_pspec(G_OBJECT(stack), stack_props[SPROP_TRANSITION_RUNNING]);
	(void)running;
}

static void stack_transition_drop_layers(GtkStack *stack)
{
	GtkStackPrivate *priv = stack_priv(stack);
	if (priv->from_layer)
		dtk_layer_drop_surface(priv->from_layer);
	if (priv->to_layer)
		dtk_layer_drop_surface(priv->to_layer);
	priv->from_layer_valid = FALSE;
	priv->to_layer_valid = FALSE;
	priv->layer_w = 0;
	priv->layer_h = 0;
}

static void stack_transition_progress_cb(double progress, double elapsed_ms, gpointer data);
static void stack_transition_done_cb(gboolean completed, gpointer data);

static void stack_ensure_timeline(GtkStack *stack)
{
	GtkStackPrivate *priv = stack_priv(stack);
	if (priv->timeline)
		return;
	priv->timeline = dtk_timeline_new(GTK_WIDGET(stack));
	dtk_timeline_set_progress_func(priv->timeline, stack_transition_progress_cb, stack);
	dtk_timeline_set_done_func(priv->timeline, stack_transition_done_cb, stack);
}

/* End/cancel an active transition without emitting a completion. */
static void stack_transition_reset(GtkStack *stack, gboolean notify_running)
{
	GtkStackPrivate *priv = stack_priv(stack);
	gboolean was = priv->transition_running;
	if (priv->timeline)
		dtk_timeline_stop(priv->timeline);
	priv->transition_running = FALSE;
	priv->transition_from = NULL;
	priv->active_transition_type = GTK_STACK_TRANSITION_TYPE_NONE;
	priv->transition_progress = 0.0;
	stack_transition_drop_layers(stack);
	if (was && notify_running)
		stack_transition_notify_running(stack, FALSE);
}

static void stack_transition_progress_cb(double progress, double elapsed_ms, gpointer data)
{
	(void)elapsed_ms;
	GtkStack *stack = data;
	GtkStackPrivate *priv = stack_priv(stack);
	if (!priv->transition_running)
		return;
	priv->transition_progress = progress;
	if (priv->interpolate_size)
		gtk_widget_queue_resize(GTK_WIDGET(stack));
	else
		gtk_widget_queue_draw(GTK_WIDGET(stack));
}

static void stack_transition_done_cb(gboolean completed, gpointer data)
{
	if (!completed)
		return;
	GtkStack *stack = data;
	GtkStackPrivate *priv = stack_priv(stack);
	if (!priv->transition_running)
		return;
	/* Hold a reference: cleanup + notify may destroy the stack. */
	g_object_ref(stack);
	gboolean was = priv->transition_running;
	if (priv->timeline)
		dtk_timeline_stop(priv->timeline);
	priv->transition_running = FALSE;
	priv->transition_from = NULL;
	priv->active_transition_type = GTK_STACK_TRANSITION_TYPE_NONE;
	priv->transition_progress = 0.0;
	stack_transition_drop_layers(stack);
	gtk_widget_queue_resize(GTK_WIDGET(stack));
	gtk_widget_queue_draw(GTK_WIDGET(stack));
	if (was)
		stack_transition_notify_running(stack, FALSE);
	g_object_unref(stack);
}

static void stack_start_transition(GtkStack *stack, GtkStackPage *old_page,
				   GtkStackPage *new_page,
				   GtkStackTransitionType type)
{
	GtkStackPrivate *priv = stack_priv(stack);
	if (!old_page || !new_page || !old_page->child || !new_page->child || old_page == new_page)
		return;
	gboolean animate = type != GTK_STACK_TRANSITION_TYPE_NONE &&
			   priv->transition_duration > 0 && dtk_animations_enabled() &&
			   gtk_widget_get_mapped(GTK_WIDGET(stack));
	if (!animate)
		return;
	gboolean already = priv->transition_running;
	if (already) {
		/* Retarget: keep transition-running true, drop stale layers. */
		if (priv->timeline)
			dtk_timeline_stop(priv->timeline);
		stack_transition_drop_layers(stack);
	}
	priv->transition_from = old_page;
	priv->active_transition_type = type;
	priv->transition_progress = 0.0;
	priv->transition_running = TRUE;
	if (!priv->from_layer)
		priv->from_layer = dtk_layer_new();
	if (!priv->to_layer)
		priv->to_layer = dtk_layer_new();
	stack_ensure_timeline(stack);
	dtk_timeline_start(priv->timeline, priv->transition_duration, 0.0, 1.0,
			   dtk_ease_out_cubic);
	if (!already)
		stack_transition_notify_running(stack, TRUE);
	gtk_widget_queue_resize(GTK_WIDGET(stack));
	gtk_widget_queue_draw(GTK_WIDGET(stack));
}

static void stack_pages_sync_selection(GtkStack *stack);

static void stack_notify_visible_changed(GtkStack *stack)
{
	if (!stack)
		return;
	g_object_notify_by_pspec(G_OBJECT(stack), stack_props[SPROP_VISIBLE_CHILD]);
	g_object_notify_by_pspec(G_OBJECT(stack), stack_props[SPROP_VISIBLE_CHILD_NAME]);
	stack_pages_sync_selection(stack);
}

static GtkStackPage *stack_find_page_by_child(GtkStack *stack, GtkWidget *child)
{
	GtkStackPrivate *priv = stack_priv(stack);
	if (!priv->pages)
		return NULL;
	for (guint i = 0; i < priv->pages->len; i++) {
		GtkStackPage *page = g_ptr_array_index(priv->pages, i);
		if (page->child == child)
			return page;
	}
	return NULL;
}

static GtkStackPage *stack_find_page_by_name(GtkStack *stack, const char *name)
{
	GtkStackPrivate *priv = stack_priv(stack);
	if (!priv->pages || !name)
		return NULL;
	for (guint i = 0; i < priv->pages->len; i++) {
		GtkStackPage *page = g_ptr_array_index(priv->pages, i);
		if (page->name && strcmp(page->name, name) == 0)
			return page;
	}
	return NULL;
}

static gboolean page_can_be_visible(GtkStackPage *page)
{
	return page && page->visible && page->child && page->stack &&
	       gtk_widget_should_layout(page->child);
}

static void stack_set_visible_page_internal(GtkStack *stack, GtkStackPage *page,
					    gboolean notify)
{
	GtkStackPrivate *priv = stack_priv(stack);
	if (priv->visible_page == page)
		return;
	if (priv->transition_running)
		stack_transition_reset(stack, TRUE);
	g_object_ref(stack);
	priv->visible_page = page;
	stack_queue_update(stack);
	if (notify)
		stack_notify_visible_changed(stack);
	g_object_unref(stack);
}

static void stack_set_visible_page_animated(GtkStack *stack, GtkStackPage *page,
					    GtkStackTransitionType type, gboolean notify)
{
	GtkStackPrivate *priv = stack_priv(stack);
	if (priv->visible_page == page)
		return;
	GtkStackPage *old = priv->visible_page;
	gboolean can_animate = old && page && old->child && page->child &&
			       type != GTK_STACK_TRANSITION_TYPE_NONE &&
			       priv->transition_duration > 0 && dtk_animations_enabled() &&
			       gtk_widget_get_mapped(GTK_WIDGET(stack));
	if (!can_animate) {
		stack_set_visible_page_internal(stack, page, notify);
		return;
	}
	g_object_ref(stack);
	priv->visible_page = page;
	stack_start_transition(stack, old, page, type);
	if (notify)
		stack_notify_visible_changed(stack);
	stack_queue_update(stack);
	g_object_unref(stack);
}

/* Choose another visible page when the current one is removed/hidden. */
static GtkStackPage *stack_pick_fallback_page(GtkStack *stack, GtkStackPage *exclude)
{
	GtkStackPrivate *priv = stack_priv(stack);
	if (!priv->pages)
		return NULL;
	for (guint i = 0; i < priv->pages->len; i++) {
		GtkStackPage *page = g_ptr_array_index(priv->pages, i);
		if (page != exclude && page_can_be_visible(page))
			return page;
	}
	return NULL;
}

static void stack_update_visibility_after_page_change(GtkStack *stack, GtkStackPage *changed,
						      gboolean was_selected)
{
	GtkStackPrivate *priv = stack_priv(stack);
	if (was_selected) {
		GtkStackPage *next = stack_pick_fallback_page(stack, changed);
		stack_set_visible_page_internal(stack, next, TRUE);
	} else if (!priv->visible_page && page_can_be_visible(changed)) {
		stack_set_visible_page_internal(stack, changed, TRUE);
	}
	stack_queue_update(stack);
}

static void gtk_stack_page_get_property(GObject *object, guint prop_id, GValue *value,
					GParamSpec *pspec)
{
	GtkStackPage *page = GTK_STACK_PAGE(object);
	(void)pspec;
	switch (prop_id) {
	case PPROP_CHILD:
		g_value_set_object(value, page->child);
		break;
	case PPROP_NAME:
		g_value_set_string(value, page->name);
		break;
	case PPROP_TITLE:
		g_value_set_string(value, page->title);
		break;
	case PPROP_ICON_NAME:
		g_value_set_string(value, page->icon_name);
		break;
	case PPROP_VISIBLE:
		g_value_set_boolean(value, page->visible);
		break;
	case PPROP_NEEDS_ATTENTION:
		g_value_set_boolean(value, page->needs_attention);
		break;
	case PPROP_USE_UNDERLINE:
		g_value_set_boolean(value, page->use_underline);
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
		break;
	}
}

static void gtk_stack_page_set_property(GObject *object, guint prop_id, const GValue *value,
					GParamSpec *pspec)
{
	GtkStackPage *page = GTK_STACK_PAGE(object);
	(void)pspec;
	switch (prop_id) {
	case PPROP_CHILD:
		gtk_stack_page_set_child(page, g_value_get_object(value));
		break;
	case PPROP_NAME:
		gtk_stack_page_set_name(page, g_value_get_string(value));
		break;
	case PPROP_TITLE:
		gtk_stack_page_set_title(page, g_value_get_string(value));
		break;
	case PPROP_ICON_NAME:
		gtk_stack_page_set_icon_name(page, g_value_get_string(value));
		break;
	case PPROP_VISIBLE:
		gtk_stack_page_set_visible(page, g_value_get_boolean(value));
		break;
	case PPROP_NEEDS_ATTENTION:
		gtk_stack_page_set_needs_attention(page, g_value_get_boolean(value));
		break;
	case PPROP_USE_UNDERLINE:
		gtk_stack_page_set_use_underline(page, g_value_get_boolean(value));
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
		break;
	}
}

static void gtk_stack_page_finalize(GObject *object)
{
	GtkStackPage *page = GTK_STACK_PAGE(object);
	if (page->child) {
		g_object_unref(page->child);
		page->child = NULL;
	}
	g_free(page->name);
	g_free(page->title);
	g_free(page->icon_name);
	G_OBJECT_CLASS(gtk_stack_page_parent_class)->finalize(object);
}

static void gtk_stack_page_class_init(GtkStackPageClass *klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS(klass);
	object_class->get_property = gtk_stack_page_get_property;
	object_class->set_property = gtk_stack_page_set_property;
	object_class->finalize = gtk_stack_page_finalize;

	page_props[PPROP_CHILD] = g_param_spec_object("child", "Child", "The child widget",
						      GTK_TYPE_WIDGET, G_PARAM_READWRITE);
	page_props[PPROP_NAME] = g_param_spec_string("name", "Name", "The page name", NULL,
						     G_PARAM_READWRITE);
	page_props[PPROP_TITLE] = g_param_spec_string("title", "Title", "The page title", NULL,
						      G_PARAM_READWRITE);
	page_props[PPROP_ICON_NAME] =
		g_param_spec_string("icon-name", "Icon name", "The page icon name", NULL,
				    G_PARAM_READWRITE);
	page_props[PPROP_VISIBLE] = g_param_spec_boolean("visible", "Visible",
							 "Whether the page is visible", TRUE,
							 G_PARAM_READWRITE);
	page_props[PPROP_NEEDS_ATTENTION] =
		g_param_spec_boolean("needs-attention", "Needs attention",
				     "Whether the page needs attention", FALSE,
				     G_PARAM_READWRITE);
	page_props[PPROP_USE_UNDERLINE] =
		g_param_spec_boolean("use-underline", "Use underline",
				     "Whether the title uses underlines", FALSE,
				     G_PARAM_READWRITE);
	/* Index 0 entry is NULL; install the remainder. */
	g_object_class_install_properties(object_class, N_PAGE_PROPS, page_props);
}

static void gtk_stack_page_init(GtkStackPage *self)
{
	self->stack = NULL;
	self->child = NULL;
	self->visible = TRUE;
	self->needs_attention = FALSE;
	self->use_underline = FALSE;
}

GtkStackPage *gtk_stack_page_new(GtkWidget *child)
{
	GtkStackPage *page = g_object_new(GTK_TYPE_STACK_PAGE, NULL);
	if (child) {
		if (gtk_widget_get_parent(child) != NULL) {
			g_warning("gtk_stack_page_new: child already has a parent");
			return page;
		}
		/* Take ownership of a floating child; otherwise keep a reference. */
		page->child = g_object_ref_sink(child);
	}
	return page;
}

GtkWidget *gtk_stack_page_get_child(GtkStackPage *self)
{
	g_return_val_if_fail(GTK_IS_STACK_PAGE(self), NULL);
	return self->child;
}

void gtk_stack_page_set_child(GtkStackPage *self, GtkWidget *child)
{
	g_return_if_fail(GTK_IS_STACK_PAGE(self));
	if (self->child == child)
		return;
	if (child && gtk_widget_get_parent(child) != NULL) {
		g_warning("gtk_stack_page_set_child: child already has a parent");
		return;
	}
	GtkStack *stack = self->stack;
	gboolean was_selected = stack && stack_priv(stack)->visible_page == self;
	GtkWidget *old = self->child;
	if (old) {
		if (stack && gtk_widget_get_parent(old) == GTK_WIDGET(stack))
			gtk_widget_unparent(old);
		self->child = NULL;
		g_object_unref(old);
	}
	if (child) {
		if (g_object_is_floating(child))
			self->child = g_object_ref_sink(child);
		else
			self->child = g_object_ref(child);
		if (stack && gtk_widget_get_parent(child) == NULL)
			gtk_widget_set_parent(child, GTK_WIDGET(stack));
	}
	if (stack) {
		if (was_selected && (!self->child || !gtk_widget_should_layout(self->child)))
			stack_update_visibility_after_page_change(stack, self, TRUE);
		stack_queue_update(stack);
	}
	g_object_notify_by_pspec(G_OBJECT(self), page_props[PPROP_CHILD]);
}

gboolean gtk_stack_page_get_visible(GtkStackPage *self)
{
	g_return_val_if_fail(GTK_IS_STACK_PAGE(self), FALSE);
	return self->visible;
}

void gtk_stack_page_set_visible(GtkStackPage *self, gboolean visible)
{
	g_return_if_fail(GTK_IS_STACK_PAGE(self));
	visible = visible != FALSE;
	if (self->visible == visible)
		return;
	self->visible = visible;
	GtkStack *stack = self->stack;
	if (stack) {
		gboolean selected = stack_priv(stack)->visible_page == self;
		if (selected && !visible)
			stack_update_visibility_after_page_change(stack, self, TRUE);
		else if (!selected && visible && page_can_be_visible(self) &&
			 !stack_priv(stack)->visible_page)
			stack_update_visibility_after_page_change(stack, self, FALSE);
		else
			stack_queue_update(stack);
	}
	g_object_notify_by_pspec(G_OBJECT(self), page_props[PPROP_VISIBLE]);
}

gboolean gtk_stack_page_get_needs_attention(GtkStackPage *self)
{
	g_return_val_if_fail(GTK_IS_STACK_PAGE(self), FALSE);
	return self->needs_attention;
}

void gtk_stack_page_set_needs_attention(GtkStackPage *self, gboolean setting)
{
	g_return_if_fail(GTK_IS_STACK_PAGE(self));
	setting = setting != FALSE;
	if (self->needs_attention == setting)
		return;
	self->needs_attention = setting;
	g_object_notify_by_pspec(G_OBJECT(self), page_props[PPROP_NEEDS_ATTENTION]);
}

gboolean gtk_stack_page_get_use_underline(GtkStackPage *self)
{
	g_return_val_if_fail(GTK_IS_STACK_PAGE(self), FALSE);
	return self->use_underline;
}

void gtk_stack_page_set_use_underline(GtkStackPage *self, gboolean setting)
{
	g_return_if_fail(GTK_IS_STACK_PAGE(self));
	setting = setting != FALSE;
	if (self->use_underline == setting)
		return;
	self->use_underline = setting;
	g_object_notify_by_pspec(G_OBJECT(self), page_props[PPROP_USE_UNDERLINE]);
}

const char *gtk_stack_page_get_name(GtkStackPage *self)
{
	g_return_val_if_fail(GTK_IS_STACK_PAGE(self), NULL);
	return self->name;
}

void gtk_stack_page_set_name(GtkStackPage *self, const char *setting)
{
	g_return_if_fail(GTK_IS_STACK_PAGE(self));
	if (g_strcmp0(self->name, setting) == 0)
		return;
	g_free(self->name);
	self->name = g_strdup(setting);
	g_object_notify_by_pspec(G_OBJECT(self), page_props[PPROP_NAME]);
	if (self->stack && stack_priv(self->stack)->visible_page == self)
		g_object_notify_by_pspec(G_OBJECT(self->stack),
					 stack_props[SPROP_VISIBLE_CHILD_NAME]);
}

const char *gtk_stack_page_get_title(GtkStackPage *self)
{
	g_return_val_if_fail(GTK_IS_STACK_PAGE(self), NULL);
	return self->title;
}

void gtk_stack_page_set_title(GtkStackPage *self, const char *setting)
{
	g_return_if_fail(GTK_IS_STACK_PAGE(self));
	if (g_strcmp0(self->title, setting) == 0)
		return;
	g_free(self->title);
	self->title = g_strdup(setting);
	g_object_notify_by_pspec(G_OBJECT(self), page_props[PPROP_TITLE]);
}

const char *gtk_stack_page_get_icon_name(GtkStackPage *self)
{
	g_return_val_if_fail(GTK_IS_STACK_PAGE(self), NULL);
	return self->icon_name;
}

void gtk_stack_page_set_icon_name(GtkStackPage *self, const char *setting)
{
	g_return_if_fail(GTK_IS_STACK_PAGE(self));
	if (g_strcmp0(self->icon_name, setting) == 0)
		return;
	g_free(self->icon_name);
	self->icon_name = g_strdup(setting);
	g_object_notify_by_pspec(G_OBJECT(self), page_props[PPROP_ICON_NAME]);
}

/* ------------------------------------------------------------------ */
/* Stack widget implementation                                         */
/* ------------------------------------------------------------------ */

static GtkStackPage *stack_add_internal(GtkStack *stack, GtkWidget *child, const char *name,
					const char *title)
{
	GtkStackPrivate *priv = stack_priv(stack);
	if (!child)
		return NULL;
	if (gtk_widget_get_parent(child) != NULL) {
		g_warning("gtk_stack: child already has a parent");
		return NULL;
	}
	gtk_widget_set_parent(child, GTK_WIDGET(stack));
	GtkStackPage *page = g_object_new(GTK_TYPE_STACK_PAGE, NULL);
	page->stack = stack;
	page->child = g_object_ref(child);
	page->visible = TRUE;
	page->name = name ? g_strdup(name) : NULL;
	page->title = g_strdup(title);
	guint added_pos = priv->pages->len;
	g_ptr_array_add(priv->pages, page);
	if (!priv->visible_page && page_can_be_visible(page))
		stack_set_visible_page_internal(stack, page, TRUE);
	else
		stack_queue_update(stack);
	stack_pages_notify_items(stack, added_pos, 0, 1);
	return page;
}

static void gtk_stack_measure(GtkWidget *widget, GtkOrientation orientation, int for_size,
			      int *minimum, int *natural, int *minimum_baseline,
			      int *natural_baseline)
{
	GtkStack *stack = GTK_STACK(widget);
	GtkStackPrivate *priv = stack_priv(stack);
	if (priv->interpolate_size && priv->transition_running && priv->transition_from &&
	    priv->transition_from->child && priv->visible_page &&
	    priv->visible_page->child) {
		int fmin = 0, fnat = 0, tmin = 0, tnat = 0;
		gtk_widget_measure(priv->transition_from->child, orientation, for_size,
				   &fmin, &fnat, NULL, NULL);
		gtk_widget_measure(priv->visible_page->child, orientation, for_size,
				   &tmin, &tnat, NULL, NULL);
		double p = priv->transition_progress;
		int imin = (int)lrint((double)fmin + ((double)tmin - (double)fmin) * p);
		int inat = (int)lrint((double)fnat + ((double)tnat - (double)fnat) * p);
		const DtkCssStyle *css = dtk_widget_get_css_style(widget);
		int pad = orientation == GTK_ORIENTATION_HORIZONTAL ?
				  css->padding_left + css->padding_right :
				  css->padding_top + css->padding_bottom;
		int floor = orientation == GTK_ORIENTATION_HORIZONTAL ? css->min_width :
								       css->min_height;
		imin += pad;
		inat += pad;
		if (imin < floor)
			imin = floor;
		if (inat < imin)
			inat = imin;
		if (minimum)
			*minimum = imin;
		if (natural)
			*natural = inat;
		if (minimum_baseline)
			*minimum_baseline = -1;
		if (natural_baseline)
			*natural_baseline = -1;
		return;
	}
	gboolean homogeneous = orientation == GTK_ORIENTATION_HORIZONTAL ?
				       priv->hhomogeneous : priv->vhomogeneous;
	gboolean opposite_homogeneous = orientation == GTK_ORIENTATION_HORIZONTAL ?
						priv->vhomogeneous : priv->hhomogeneous;
	int min = 0, nat = 0;
	for (guint i = 0; priv->pages && i < priv->pages->len; i++) {
		GtkStackPage *page = g_ptr_array_index(priv->pages, i);
		GtkWidget *child = page->child;
		if (!child || !gtk_widget_should_layout(child))
			continue;
		if (!homogeneous && page != priv->visible_page)
			continue;
		int cmin = 0, cnat = 0;
		int child_for_size = for_size;
		if (!opposite_homogeneous && page != priv->visible_page && for_size >= 0) {
			int opposite_min = 0;
			gtk_widget_measure(child,
					   orientation == GTK_ORIENTATION_HORIZONTAL ?
						   GTK_ORIENTATION_VERTICAL :
						   GTK_ORIENTATION_HORIZONTAL,
					   -1, &opposite_min, NULL, NULL, NULL);
			if (opposite_min > child_for_size)
				child_for_size = opposite_min;
		}
		gtk_widget_measure(child, orientation, child_for_size, &cmin, &cnat, NULL,
				   NULL);
		if (cmin > min)
			min = cmin;
		if (cnat > nat)
			nat = cnat;
	}
	const DtkCssStyle *css = dtk_widget_get_css_style(widget);
	int pad, floor_size;
	if (orientation == GTK_ORIENTATION_HORIZONTAL) {
		pad = css->padding_left + css->padding_right;
		floor_size = css->min_width;
	} else {
		pad = css->padding_top + css->padding_bottom;
		floor_size = css->min_height;
	}
	min += pad;
	nat += pad;
	if (min < floor_size)
		min = floor_size;
	if (nat < min)
		nat = min;
	if (minimum)
		*minimum = min;
	if (natural)
		*natural = nat;
	if (minimum_baseline)
		*minimum_baseline = -1;
	if (natural_baseline)
		*natural_baseline = -1;
}

static void gtk_stack_size_allocate(GtkWidget *widget, int width, int height, int baseline)
{
	(void)baseline;
	GtkStack *stack = GTK_STACK(widget);
	GtkStackPrivate *priv = stack_priv(stack);
	const DtkCssStyle *css = dtk_widget_get_css_style(widget);
	int inner_w = width - css->padding_left - css->padding_right;
	int inner_h = height - css->padding_top - css->padding_bottom;
	if (inner_w < 0)
		inner_w = 0;
	if (inner_h < 0)
		inner_h = 0;
	for (guint i = 0; priv->pages && i < priv->pages->len; i++) {
		GtkStackPage *page = g_ptr_array_index(priv->pages, i);
		GtkWidget *child = page->child;
		if (!child)
			continue;
		gboolean is_visible = page == priv->visible_page;
		gboolean is_outgoing = priv->transition_running &&
				       page == priv->transition_from;
		if (is_visible || is_outgoing) {
			dtk_widget_layout_child(widget, child, css->padding_left,
						css->padding_top, inner_w, inner_h, -1);
		} else {
			GtkAllocation zero = { 0, 0, 0, 0 };
			gtk_widget_size_allocate(child, &zero, -1);
		}
	}
}

static void stack_snapshot_page_direct(GtkWidget *stack_widget, GtkWidget *child,
				       GtkSnapshot *snapshot, float ox, float oy,
				       float opacity)
{
	gtk_snapshot_save(snapshot);
	if (ox != 0.0f || oy != 0.0f)
		gtk_snapshot_translate(snapshot, &GRAPHENE_POINT_INIT(ox, oy));
	if (opacity < 1.0f)
		gtk_snapshot_push_opacity(snapshot, opacity);
	gtk_widget_snapshot_child(stack_widget, child, snapshot);
	if (opacity < 1.0f)
		gtk_snapshot_pop(snapshot);
	gtk_snapshot_restore(snapshot);
}

static void stack_snapshot_pair(GtkWidget *widget, GtkStackPrivate *priv,
				GtkSnapshot *snapshot, int w, int h)
{
	GtkWidget *old_child = priv->transition_from ? priv->transition_from->child : NULL;
	GtkWidget *new_child = priv->visible_page ? priv->visible_page->child : NULL;
	if (!old_child || !new_child)
		return;
	double t = priv->transition_progress;
	if (t < 0.0)
		t = 0.0;
	if (t > 1.0)
		t = 1.0;
	GtkStackTransitionType type = priv->active_transition_type;
	gboolean horizontal = TRUE;
	float old_x = 0, old_y = 0, old_opacity = 1.0f, old_sx = 1.0f;
	float new_x = 0, new_y = 0, new_opacity = 1.0f, new_sx = 1.0f;
	gboolean new_on_top = TRUE;
	switch (type) {
	case GTK_STACK_TRANSITION_TYPE_CROSSFADE:
		new_opacity = (float)t;
		break;
	case GTK_STACK_TRANSITION_TYPE_SLIDE_LEFT:
		old_x = -w * t;
		new_x = w * (1.0 - t);
		break;
	case GTK_STACK_TRANSITION_TYPE_SLIDE_RIGHT:
		old_x = w * t;
		new_x = -w * (1.0 - t);
		break;
	case GTK_STACK_TRANSITION_TYPE_SLIDE_UP:
		horizontal = FALSE;
		old_y = -h * t;
		new_y = h * (1.0 - t);
		break;
	case GTK_STACK_TRANSITION_TYPE_SLIDE_DOWN:
		horizontal = FALSE;
		old_y = h * t;
		new_y = -h * (1.0 - t);
		break;
	case GTK_STACK_TRANSITION_TYPE_SLIDE_LEFT_RIGHT:
		old_x = -w * t;
		new_x = w * (1.0 - t);
		break;
	case GTK_STACK_TRANSITION_TYPE_SLIDE_UP_DOWN:
		horizontal = FALSE;
		old_y = -h * t;
		new_y = h * (1.0 - t);
		break;
	case GTK_STACK_TRANSITION_TYPE_OVER_LEFT:
	case GTK_STACK_TRANSITION_TYPE_OVER_LEFT_RIGHT:
	case GTK_STACK_TRANSITION_TYPE_OVER_RIGHT_LEFT:
		new_x = w * (1.0 - t);
		break;
	case GTK_STACK_TRANSITION_TYPE_OVER_RIGHT:
		new_x = -w * (1.0 - t);
		break;
	case GTK_STACK_TRANSITION_TYPE_OVER_UP:
	case GTK_STACK_TRANSITION_TYPE_OVER_UP_DOWN:
		horizontal = FALSE;
		new_y = h * (1.0 - t);
		break;
	case GTK_STACK_TRANSITION_TYPE_OVER_DOWN:
	case GTK_STACK_TRANSITION_TYPE_OVER_DOWN_UP:
		horizontal = FALSE;
		new_y = -h * (1.0 - t);
		break;
	case GTK_STACK_TRANSITION_TYPE_UNDER_LEFT:
		new_on_top = FALSE;
		old_x = -w * t;
		break;
	case GTK_STACK_TRANSITION_TYPE_UNDER_RIGHT:
		new_on_top = FALSE;
		old_x = w * t;
		break;
	case GTK_STACK_TRANSITION_TYPE_UNDER_UP:
		horizontal = FALSE;
		new_on_top = FALSE;
		old_y = -h * t;
		break;
	case GTK_STACK_TRANSITION_TYPE_UNDER_DOWN:
		horizontal = FALSE;
		new_on_top = FALSE;
		old_y = h * t;
		break;
	case GTK_STACK_TRANSITION_TYPE_ROTATE_LEFT:
	case GTK_STACK_TRANSITION_TYPE_ROTATE_RIGHT:
	case GTK_STACK_TRANSITION_TYPE_ROTATE_LEFT_RIGHT: {
		double angle = (type == GTK_STACK_TRANSITION_TYPE_ROTATE_RIGHT) ?
				       (1.0 - t) * M_PI / 2.0 : t * M_PI / 2.0;
		old_sx = (float)cos(angle);
		if (old_sx < 0.0f)
			old_sx = 0.0f;
		new_sx = (float)sin(angle);
		if (new_sx < 0.02f)
			new_sx = 0.02f;
		old_x = (float)(w - (double)w * old_sx) * 0.5f;
		new_x = (float)(w - (double)w * new_sx) * 0.5f;
		new_opacity = (float)(0.35 + 0.65 * t);
		new_on_top = TRUE;
		break;
	}
	default:
		new_opacity = (float)t;
		break;
	}
	(void)horizontal;

	gboolean layers_ok = priv->from_layer_valid && priv->to_layer_valid &&
			     priv->layer_w == w && priv->layer_h == h;
	if (layers_ok) {
		if (new_on_top) {
			dtk_snapshot_append_layer(snapshot, priv->from_layer, old_x, old_y,
						  old_sx, 1.0f, old_opacity);
			dtk_snapshot_append_layer(snapshot, priv->to_layer, new_x, new_y,
						  new_sx, 1.0f, new_opacity);
		} else {
			dtk_snapshot_append_layer(snapshot, priv->to_layer, 0, 0, 1.0f, 1.0f,
						  1.0f);
			dtk_snapshot_append_layer(snapshot, priv->from_layer, old_x, old_y,
						  1.0f, 1.0f, 1.0f);
		}
	} else {
		/* Naive fallback: direct subtree snapshots with translation and
		 * opacity only (no scale) so rendering remains correct if the
		 * cached layer surface is unavailable. */
		if (new_on_top) {
			stack_snapshot_page_direct(widget, old_child, snapshot, old_x,
						   old_y, old_opacity);
			stack_snapshot_page_direct(widget, new_child, snapshot, new_x,
						   new_y, new_opacity);
		} else {
			stack_snapshot_page_direct(widget, new_child, snapshot, 0, 0,
						   1.0f);
			stack_snapshot_page_direct(widget, old_child, snapshot, old_x,
						   old_y, 1.0f);
		}
	}
}

static void gtk_stack_snapshot(GtkWidget *widget, GtkSnapshot *snapshot)
{
	GtkStack *stack = GTK_STACK(widget);
	GtkStackPrivate *priv = stack_priv(stack);
	dtk_widget_paint_background(widget, snapshot, 0.0f);
	if (priv->transition_running && priv->transition_from &&
	    priv->transition_from->child && priv->visible_page &&
	    priv->visible_page->child) {
		int w = gtk_widget_get_width(widget);
		int h = gtk_widget_get_height(widget);
		if (w > 0 && h > 0) {
			if (!priv->from_layer)
				priv->from_layer = dtk_layer_new();
			if (!priv->to_layer)
				priv->to_layer = dtk_layer_new();
			if (!priv->from_layer_valid || !priv->to_layer_valid ||
			    priv->layer_w != w || priv->layer_h != h) {
				if (!priv->from_layer_valid || priv->layer_w != w ||
				    priv->layer_h != h)
					priv->from_layer_valid = dtk_layer_capture_child(
						priv->from_layer, widget,
						priv->transition_from->child, w, h);
				if (!priv->to_layer_valid || priv->layer_w != w ||
				    priv->layer_h != h)
					priv->to_layer_valid = dtk_layer_capture_child(
						priv->to_layer, widget,
						priv->visible_page->child, w, h);
				priv->layer_w = w;
				priv->layer_h = h;
			}
			gtk_snapshot_push_clip(snapshot, &GRAPHENE_RECT_INIT(0.0f, 0.0f,
									     (float)w, (float)h));
			stack_snapshot_pair(widget, priv, snapshot, w, h);
			gtk_snapshot_pop(snapshot);
			return;
		}
	}
	if (priv->visible_page && priv->visible_page->child)
		gtk_widget_snapshot_child(widget, priv->visible_page->child, snapshot);
}

static void gtk_stack_compute_expand(GtkWidget *widget, gboolean *hexpand, gboolean *vexpand)
{
	GtkStack *stack = GTK_STACK(widget);
	GtkStackPrivate *priv = stack_priv(stack);
	for (guint i = 0; priv->pages && i < priv->pages->len; i++) {
		GtkStackPage *page = g_ptr_array_index(priv->pages, i);
		if (!page->child)
			continue;
		if (!*hexpand &&
		    dtk_widget_compute_expand(page->child, GTK_ORIENTATION_HORIZONTAL))
			*hexpand = TRUE;
		if (!*vexpand &&
		    dtk_widget_compute_expand(page->child, GTK_ORIENTATION_VERTICAL))
			*vexpand = TRUE;
	}
}

static void gtk_stack_set_property(GObject *object, guint prop_id, const GValue *value,
				   GParamSpec *pspec)
{
	GtkStack *stack = GTK_STACK(object);
	switch (prop_id) {
	case SPROP_HHOMOGENEOUS:
		gtk_stack_set_hhomogeneous(stack, g_value_get_boolean(value));
		break;
	case SPROP_VHOMOGENEOUS:
		gtk_stack_set_vhomogeneous(stack, g_value_get_boolean(value));
		break;
	case SPROP_VISIBLE_CHILD:
		gtk_stack_set_visible_child(stack, g_value_get_object(value));
		break;
	case SPROP_VISIBLE_CHILD_NAME:
		gtk_stack_set_visible_child_name(stack, g_value_get_string(value));
		break;
	case SPROP_TRANSITION_DURATION:
		gtk_stack_set_transition_duration(stack, g_value_get_uint(value));
		break;
	case SPROP_TRANSITION_TYPE:
		gtk_stack_set_transition_type(stack, (GtkStackTransitionType)g_value_get_int(value));
		break;
	case SPROP_INTERPOLATE_SIZE:
		gtk_stack_set_interpolate_size(stack, g_value_get_boolean(value));
		break;
	default:
		G_OBJECT_CLASS(gtk_stack_parent_class)->set_property(object, prop_id, value,
								     pspec);
		break;
	}
}

static void gtk_stack_get_property(GObject *object, guint prop_id, GValue *value,
				   GParamSpec *pspec)
{
	GtkStack *stack = GTK_STACK(object);
	GtkStackPrivate *priv = stack_priv(stack);
	switch (prop_id) {
	case SPROP_HHOMOGENEOUS:
		g_value_set_boolean(value, priv->hhomogeneous);
		break;
	case SPROP_VHOMOGENEOUS:
		g_value_set_boolean(value, priv->vhomogeneous);
		break;
	case SPROP_VISIBLE_CHILD:
		g_value_set_object(value, priv->visible_page ? priv->visible_page->child : NULL);
		break;
	case SPROP_VISIBLE_CHILD_NAME:
		g_value_set_string(value, priv->visible_page ? priv->visible_page->name : NULL);
		break;
	case SPROP_TRANSITION_DURATION:
		g_value_set_uint(value, priv->transition_duration);
		break;
	case SPROP_TRANSITION_TYPE:
		g_value_set_int(value, (int)priv->transition_type);
		break;
	case SPROP_TRANSITION_RUNNING:
		g_value_set_boolean(value, FALSE);
		break;
	case SPROP_INTERPOLATE_SIZE:
		g_value_set_boolean(value, priv->interpolate_size);
		break;
	default:
		G_OBJECT_CLASS(gtk_stack_parent_class)->get_property(object, prop_id, value,
								     pspec);
		break;
	}
}

static void gtk_stack_dispose(GObject *object)
{
	GtkStack *stack = GTK_STACK(object);
	GtkStackPrivate *priv = stack_priv(stack);
	if (priv->timeline) {
		dtk_timeline_free(priv->timeline);
		priv->timeline = NULL;
	}
	if (priv->from_layer) {
		dtk_layer_unref(priv->from_layer);
		priv->from_layer = NULL;
	}
	if (priv->to_layer) {
		dtk_layer_unref(priv->to_layer);
		priv->to_layer = NULL;
	}
	priv->transition_from = NULL;
	priv->transition_running = FALSE;
	priv->visible_page = NULL;
	if (priv->pages) {
		for (guint i = 0; i < priv->pages->len; i++) {
			GtkStackPage *page = g_ptr_array_index(priv->pages, i);
			page->stack = NULL;
			GtkWidget *child = page->child;
			if (child) {
				if (gtk_widget_get_parent(child) == GTK_WIDGET(stack))
					gtk_widget_unparent(child);
				page->child = NULL;
				g_object_unref(child);
			}
		}
		g_ptr_array_set_size(priv->pages, 0);
	}
	G_OBJECT_CLASS(gtk_stack_parent_class)->dispose(object);
}

static void gtk_stack_finalize(GObject *object)
{
	GtkStackPrivate *priv = stack_priv(GTK_STACK(object));
	if (priv->pages_model) {
		g_clear_object(&priv->pages_model);
	}
	if (priv->pages) {
		g_ptr_array_unref(priv->pages);
		priv->pages = NULL;
	}
	G_OBJECT_CLASS(gtk_stack_parent_class)->finalize(object);
}

static void gtk_stack_class_init(GtkStackClass *klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS(klass);
	GtkWidgetClass *widget_class = GTK_WIDGET_CLASS(klass);
	object_class->set_property = gtk_stack_set_property;
	object_class->get_property = gtk_stack_get_property;
	object_class->dispose = gtk_stack_dispose;
	object_class->finalize = gtk_stack_finalize;
	widget_class->measure = gtk_stack_measure;
	widget_class->size_allocate = gtk_stack_size_allocate;
	widget_class->snapshot = gtk_stack_snapshot;
	widget_class->compute_expand = gtk_stack_compute_expand;
	gtk_widget_class_set_css_name(widget_class, "stack");

	stack_props[SPROP_HHOMOGENEOUS] =
		g_param_spec_boolean("hhomogeneous", "H homogeneous",
				     "Whether all pages request the same width", TRUE,
				     G_PARAM_READWRITE);
	stack_props[SPROP_VHOMOGENEOUS] =
		g_param_spec_boolean("vhomogeneous", "V homogeneous",
				     "Whether all pages request the same height", TRUE,
				     G_PARAM_READWRITE);
	stack_props[SPROP_VISIBLE_CHILD] =
		g_param_spec_object("visible-child", "Visible child", "The visible child",
				    GTK_TYPE_WIDGET, G_PARAM_READWRITE);
	stack_props[SPROP_VISIBLE_CHILD_NAME] =
		g_param_spec_string("visible-child-name", "Visible child name",
				    "The name of the visible child", NULL, G_PARAM_READWRITE);
	stack_props[SPROP_TRANSITION_DURATION] =
		g_param_spec_uint("transition-duration", "Transition duration",
				  "Transition duration in milliseconds", 0, G_MAXUINT, 200,
				  G_PARAM_READWRITE);
	stack_props[SPROP_TRANSITION_TYPE] =
		g_param_spec_int("transition-type", "Transition type", "Transition type",
				 GTK_STACK_TRANSITION_TYPE_NONE,
				 GTK_STACK_TRANSITION_TYPE_ROTATE_LEFT_RIGHT,
				 GTK_STACK_TRANSITION_TYPE_NONE, G_PARAM_READWRITE);
	stack_props[SPROP_TRANSITION_RUNNING] =
		g_param_spec_boolean("transition-running", "Transition running",
				     "Whether a transition is running", FALSE,
				     G_PARAM_READABLE);
	stack_props[SPROP_INTERPOLATE_SIZE] =
		g_param_spec_boolean("interpolate-size", "Interpolate size",
				     "Whether size is interpolated during transitions", FALSE,
				     G_PARAM_READWRITE);
	g_object_class_install_properties(object_class, N_STACK_PROPS, stack_props);
}

static void gtk_stack_init(GtkStack *self)
{
	GtkStackPrivate *priv = stack_priv(self);
	priv->pages = g_ptr_array_new_with_free_func(g_object_unref);
	priv->visible_page = NULL;
	priv->next_page_id = 1;
	priv->hhomogeneous = TRUE;
	priv->vhomogeneous = TRUE;
	priv->transition_type = GTK_STACK_TRANSITION_TYPE_NONE;
	priv->transition_duration = 200;
	priv->interpolate_size = FALSE;
}

GtkWidget *gtk_stack_new(void)
{
	return g_object_new(GTK_TYPE_STACK, NULL);
}

GtkStackPage *dtk_stack_add_page_object(GtkStack *stack, GtkStackPage *page)
{
	g_return_val_if_fail(GTK_IS_STACK(stack), NULL);
	g_return_val_if_fail(GTK_IS_STACK_PAGE(page), NULL);
	if (page->stack == stack)
		return page;
	if (page->stack != NULL)
		return NULL;
	GtkStackPrivate *priv = stack_priv(stack);
	if (page->child) {
		if (gtk_widget_get_parent(page->child) != NULL &&
		    gtk_widget_get_parent(page->child) != GTK_WIDGET(stack)) {
			g_warning("dtk_stack_add_page_object: child already has a parent");
			return NULL;
		}
		if (gtk_widget_get_parent(page->child) == NULL)
			gtk_widget_set_parent(page->child, GTK_WIDGET(stack));
	}
	page->stack = stack;
	g_ptr_array_add(priv->pages, g_object_ref(page));
	guint added_pos = priv->pages->len - 1;
	if (!priv->visible_page && page_can_be_visible(page))
		stack_set_visible_page_internal(stack, page, TRUE);
	else
		stack_queue_update(stack);
	stack_pages_notify_items(stack, added_pos, 0, 1);
	return page;
}

GtkStackPage *gtk_stack_add_child(GtkStack *stack, GtkWidget *child)
{
	g_return_val_if_fail(GTK_IS_STACK(stack), NULL);
	g_return_val_if_fail(GTK_IS_WIDGET(child), NULL);
	return stack_add_internal(stack, child, NULL, NULL);
}

GtkStackPage *gtk_stack_add_named(GtkStack *stack, GtkWidget *child, const char *name)
{
	g_return_val_if_fail(GTK_IS_STACK(stack), NULL);
	g_return_val_if_fail(GTK_IS_WIDGET(child), NULL);
	return stack_add_internal(stack, child, name, NULL);
}

GtkStackPage *gtk_stack_add_titled(GtkStack *stack, GtkWidget *child, const char *name,
				   const char *title)
{
	g_return_val_if_fail(GTK_IS_STACK(stack), NULL);
	g_return_val_if_fail(GTK_IS_WIDGET(child), NULL);
	return stack_add_internal(stack, child, name, title);
}

static void stack_remove_internal(GtkStack *stack, GtkWidget *child, gboolean in_dispose)
{
	GtkStackPrivate *priv = stack_priv(stack);
	if (!priv->pages)
		return;
	for (guint i = 0; i < priv->pages->len; i++) {
		GtkStackPage *page = g_ptr_array_index(priv->pages, i);
		if (page->child != child)
			continue;
		gboolean was_selected = priv->visible_page == page;
		if (priv->transition_running &&
		    (priv->transition_from == page || priv->visible_page == page))
			stack_transition_reset(stack, TRUE);
		page->stack = NULL;
		if (priv->visible_page == page)
			priv->visible_page = NULL;
		GtkWidget *widget = page->child;
		page->child = NULL;
		if (widget) {
			if (gtk_widget_get_parent(widget) == GTK_WIDGET(stack))
				gtk_widget_unparent(widget);
			g_object_unref(widget);
		}
		/* Remove the page from the array (unrefs the page). */
		g_ptr_array_remove_index(priv->pages, i);
		if (!in_dispose) {
			g_object_ref(stack);
			if (was_selected) {
				GtkStackPage *next = stack_pick_fallback_page(stack, NULL);
				priv->visible_page = next;
			}
			stack_queue_update(stack);
			stack_pages_notify_items(stack, i, 1, 0);
			if (was_selected)
				stack_notify_visible_changed(stack);
			g_object_unref(stack);
		}
		return;
	}
	if (gtk_widget_get_parent(child) == GTK_WIDGET(stack))
		gtk_widget_unparent(child);
}

void gtk_stack_remove(GtkStack *stack, GtkWidget *child)
{
	g_return_if_fail(GTK_IS_STACK(stack));
	g_return_if_fail(GTK_IS_WIDGET(child));
	stack_remove_internal(stack, child, FALSE);
}

GtkStackPage *gtk_stack_get_page(GtkStack *stack, GtkWidget *child)
{
	g_return_val_if_fail(GTK_IS_STACK(stack), NULL);
	g_return_val_if_fail(GTK_IS_WIDGET(child), NULL);
	return stack_find_page_by_child(stack, child);
}

GtkWidget *gtk_stack_get_child_by_name(GtkStack *stack, const char *name)
{
	g_return_val_if_fail(GTK_IS_STACK(stack), NULL);
	GtkStackPage *page = stack_find_page_by_name(stack, name);
	return page ? page->child : NULL;
}

void gtk_stack_set_visible_child(GtkStack *stack, GtkWidget *child)
{
	g_return_if_fail(GTK_IS_STACK(stack));
	if (!child) {
		stack_set_visible_page_internal(stack, NULL, TRUE);
		return;
	}
	GtkStackPage *page = stack_find_page_by_child(stack, child);
	if (!page) {
		g_warning("Given child of type '%s' not found in GtkStack",
			  G_OBJECT_TYPE_NAME(child));
		return;
	}
	if (!page->visible || !gtk_widget_should_layout(child))
		return;
	GtkStackPrivate *priv = stack_priv(stack);
	stack_set_visible_page_animated(stack, page, priv->transition_type, TRUE);
}

GtkWidget *gtk_stack_get_visible_child(GtkStack *stack)
{
	g_return_val_if_fail(GTK_IS_STACK(stack), NULL);
	GtkStackPrivate *priv = stack_priv(stack);
	return priv->visible_page ? priv->visible_page->child : NULL;
}

void gtk_stack_set_visible_child_name(GtkStack *stack, const char *name)
{
	g_return_if_fail(GTK_IS_STACK(stack));
	if (!name)
		return;
	GtkStackPage *page = stack_find_page_by_name(stack, name);
	if (!page) {
		g_warning("Child name '%s' not found in GtkStack", name);
		return;
	}
	if (!page->visible || !page->child || !gtk_widget_should_layout(page->child))
		return;
	GtkStackPrivate *priv = stack_priv(stack);
	stack_set_visible_page_animated(stack, page, priv->transition_type, TRUE);
}

const char *gtk_stack_get_visible_child_name(GtkStack *stack)
{
	g_return_val_if_fail(GTK_IS_STACK(stack), NULL);
	GtkStackPrivate *priv = stack_priv(stack);
	return priv->visible_page ? priv->visible_page->name : NULL;
}

void gtk_stack_set_visible_child_full(GtkStack *stack, const char *name,
				      GtkStackTransitionType transition)
{
	g_return_if_fail(GTK_IS_STACK(stack));
	if (!name)
		return;
	GtkStackPage *page = stack_find_page_by_name(stack, name);
	if (!page) {
		g_warning("Child name '%s' not found in GtkStack", name);
		return;
	}
	if (!page->visible || !page->child || !gtk_widget_should_layout(page->child))
		return;
	if (transition < GTK_STACK_TRANSITION_TYPE_NONE ||
	    transition > GTK_STACK_TRANSITION_TYPE_ROTATE_LEFT_RIGHT)
		transition = GTK_STACK_TRANSITION_TYPE_NONE;
	stack_set_visible_page_animated(stack, page, transition, TRUE);
}

void gtk_stack_set_hhomogeneous(GtkStack *stack, gboolean hhomogeneous)
{
	g_return_if_fail(GTK_IS_STACK(stack));
	GtkStackPrivate *priv = stack_priv(stack);
	hhomogeneous = hhomogeneous != FALSE;
	if (priv->hhomogeneous == hhomogeneous)
		return;
	priv->hhomogeneous = hhomogeneous;
	g_object_notify_by_pspec(G_OBJECT(stack), stack_props[SPROP_HHOMOGENEOUS]);
	stack_queue_update(stack);
}

gboolean gtk_stack_get_hhomogeneous(GtkStack *stack)
{
	g_return_val_if_fail(GTK_IS_STACK(stack), FALSE);
	return stack_priv(stack)->hhomogeneous;
}

void gtk_stack_set_vhomogeneous(GtkStack *stack, gboolean vhomogeneous)
{
	g_return_if_fail(GTK_IS_STACK(stack));
	GtkStackPrivate *priv = stack_priv(stack);
	vhomogeneous = vhomogeneous != FALSE;
	if (priv->vhomogeneous == vhomogeneous)
		return;
	priv->vhomogeneous = vhomogeneous;
	g_object_notify_by_pspec(G_OBJECT(stack), stack_props[SPROP_VHOMOGENEOUS]);
	stack_queue_update(stack);
}

gboolean gtk_stack_get_vhomogeneous(GtkStack *stack)
{
	g_return_val_if_fail(GTK_IS_STACK(stack), FALSE);
	return stack_priv(stack)->vhomogeneous;
}

void gtk_stack_set_transition_duration(GtkStack *stack, guint duration)
{
	g_return_if_fail(GTK_IS_STACK(stack));
	GtkStackPrivate *priv = stack_priv(stack);
	if (priv->transition_duration == duration)
		return;
	priv->transition_duration = duration;
	g_object_notify_by_pspec(G_OBJECT(stack), stack_props[SPROP_TRANSITION_DURATION]);
}

guint gtk_stack_get_transition_duration(GtkStack *stack)
{
	g_return_val_if_fail(GTK_IS_STACK(stack), 0);
	return stack_priv(stack)->transition_duration;
}

void gtk_stack_set_transition_type(GtkStack *stack, GtkStackTransitionType transition)
{
	g_return_if_fail(GTK_IS_STACK(stack));
	GtkStackPrivate *priv = stack_priv(stack);
	if (transition < GTK_STACK_TRANSITION_TYPE_NONE ||
	    transition > GTK_STACK_TRANSITION_TYPE_ROTATE_LEFT_RIGHT)
		transition = GTK_STACK_TRANSITION_TYPE_NONE;
	if (priv->transition_type == transition)
		return;
	priv->transition_type = transition;
	g_object_notify_by_pspec(G_OBJECT(stack), stack_props[SPROP_TRANSITION_TYPE]);
}

GtkStackTransitionType gtk_stack_get_transition_type(GtkStack *stack)
{
	g_return_val_if_fail(GTK_IS_STACK(stack), GTK_STACK_TRANSITION_TYPE_NONE);
	return stack_priv(stack)->transition_type;
}

gboolean gtk_stack_get_transition_running(GtkStack *stack)
{
	g_return_val_if_fail(GTK_IS_STACK(stack), FALSE);
	return stack_priv(stack)->transition_running;
}

void gtk_stack_set_interpolate_size(GtkStack *stack, gboolean interpolate_size)
{
	g_return_if_fail(GTK_IS_STACK(stack));
	GtkStackPrivate *priv = stack_priv(stack);
	interpolate_size = interpolate_size != FALSE;
	if (priv->interpolate_size == interpolate_size)
		return;
	priv->interpolate_size = interpolate_size;
	g_object_notify_by_pspec(G_OBJECT(stack), stack_props[SPROP_INTERPOLATE_SIZE]);
}

gboolean gtk_stack_get_interpolate_size(GtkStack *stack)
{
	g_return_val_if_fail(GTK_IS_STACK(stack), FALSE);
	return stack_priv(stack)->interpolate_size;
}

/* ------------------------------------------------------------------ */
/* GtkStackPages selection model                                      */
/* ------------------------------------------------------------------ */

typedef struct _GtkStackPages GtkStackPages;
typedef struct { GObjectClass parent_class; } GtkStackPagesClass;
struct _GtkStackPages {
	GObject parent_instance;
	GtkStack *stack; /* weak */
	guint last_selected;
};
GType gtk_stack_pages_get_type(void);
#define GTK_STACK_PAGES(obj) (G_TYPE_CHECK_INSTANCE_CAST((obj), gtk_stack_pages_get_type(), GtkStackPages))

static void stack_pages_list_model_init(GListModelInterface *iface);
static void stack_pages_selection_init(GtkSelectionModelInterface *iface);

G_DEFINE_FINAL_TYPE_WITH_CODE(GtkStackPages, gtk_stack_pages, G_TYPE_OBJECT,
	G_IMPLEMENT_INTERFACE(G_TYPE_LIST_MODEL, stack_pages_list_model_init)
	G_IMPLEMENT_INTERFACE(GTK_TYPE_SELECTION_MODEL, stack_pages_selection_init))

static guint stack_pages_n(GtkStackPages *self)
{
	GtkStackPrivate *priv = self->stack ? stack_priv(self->stack) : NULL;
	return priv && priv->pages ? priv->pages->len : 0;
}

static GtkStackPage *stack_pages_at(GtkStackPages *self, guint position)
{
	GtkStackPrivate *priv = self->stack ? stack_priv(self->stack) : NULL;
	if (!priv || !priv->pages || position >= priv->pages->len)
		return NULL;
	return g_ptr_array_index(priv->pages, position);
}

static int stack_pages_selected_index(GtkStackPages *self)
{
	GtkStackPrivate *priv = self->stack ? stack_priv(self->stack) : NULL;
	if (!priv || !priv->pages || !priv->visible_page)
		return -1;
	for (guint i = 0; i < priv->pages->len; i++) {
		if (g_ptr_array_index(priv->pages, i) == priv->visible_page)
			return (int)i;
	}
	return -1;
}

static GType stack_pages_get_item_type(GListModel *list)
{
	(void)list;
	return GTK_TYPE_STACK_PAGE;
}

static guint stack_pages_get_n_items(GListModel *list)
{
	return stack_pages_n(GTK_STACK_PAGES(list));
}

static gpointer stack_pages_get_item(GListModel *list, guint position)
{
	GtkStackPage *page = stack_pages_at(GTK_STACK_PAGES(list), position);
	return page ? g_object_ref(page) : NULL;
}

static gboolean stack_pages_is_selected(GtkSelectionModel *model, guint position)
{
	GtkStackPages *self = GTK_STACK_PAGES(model);
	GtkStackPage *page = stack_pages_at(self, position);
	return page && self->stack && stack_priv(self->stack)->visible_page == page;
}

static GtkBitset *stack_pages_get_selection_in_range(GtkSelectionModel *model, guint position,
						     guint n_items)
{
	GtkBitset *bits = gtk_bitset_new_empty();
	GtkStackPages *self = GTK_STACK_PAGES(model);
	guint n = stack_pages_n(self);
	for (guint i = position; i < position + n_items && i < n; i++) {
		if (stack_pages_is_selected(model, i))
			gtk_bitset_add(bits, i);
	}
	return bits;
}

static gboolean stack_pages_select_item(GtkSelectionModel *model, guint position,
					gboolean unselect_rest)
{
	(void)unselect_rest;
	GtkStackPages *self = GTK_STACK_PAGES(model);
	GtkStackPage *page = stack_pages_at(self, position);
	if (!page || !self->stack || !page->child)
		return FALSE;
	if (stack_priv(self->stack)->visible_page == page)
		return TRUE;
	gtk_stack_set_visible_child(self->stack, page->child);
	return TRUE;
}

static gboolean stack_pages_unselect_item(GtkSelectionModel *model, guint position)
{
	(void)model;
	(void)position;
	return FALSE;
}

static gboolean stack_pages_select_range(GtkSelectionModel *model, guint position,
					 guint n_items, gboolean unselect_rest)
{
	if (n_items == 0)
		return FALSE;
	return stack_pages_select_item(model, position, unselect_rest);
}

static gboolean stack_pages_unselect_range(GtkSelectionModel *model, guint position,
					   guint n_items)
{
	(void)model;
	(void)position;
	(void)n_items;
	return FALSE;
}

static gboolean stack_pages_select_all(GtkSelectionModel *model)
{
	return stack_pages_select_item(model, 0, FALSE);
}

static gboolean stack_pages_unselect_all(GtkSelectionModel *model)
{
	(void)model;
	return FALSE;
}

static gboolean stack_pages_set_selection(GtkSelectionModel *model, GtkBitset *selected,
					  GtkBitset *mask)
{
	(void)mask;
	if (!selected || gtk_bitset_is_empty(selected))
		return FALSE;
	return stack_pages_select_item(model, gtk_bitset_get_minimum(selected), TRUE);
}

static void stack_pages_list_model_init(GListModelInterface *iface)
{
	iface->get_item_type = stack_pages_get_item_type;
	iface->get_n_items = stack_pages_get_n_items;
	iface->get_item = stack_pages_get_item;
}

static void stack_pages_selection_init(GtkSelectionModelInterface *iface)
{
	iface->is_selected = stack_pages_is_selected;
	iface->get_selection_in_range = stack_pages_get_selection_in_range;
	iface->select_item = stack_pages_select_item;
	iface->unselect_item = stack_pages_unselect_item;
	iface->select_range = stack_pages_select_range;
	iface->unselect_range = stack_pages_unselect_range;
	iface->select_all = stack_pages_select_all;
	iface->unselect_all = stack_pages_unselect_all;
	iface->set_selection = stack_pages_set_selection;
}

static void gtk_stack_pages_finalize(GObject *object)
{
	GtkStackPages *self = GTK_STACK_PAGES(object);
	if (self->stack) {
		g_object_remove_weak_pointer(G_OBJECT(self->stack), (gpointer *)&self->stack);
		self->stack = NULL;
	}
	G_OBJECT_CLASS(gtk_stack_pages_parent_class)->finalize(object);
}

static void gtk_stack_pages_class_init(GtkStackPagesClass *klass)
{
	G_OBJECT_CLASS(klass)->finalize = gtk_stack_pages_finalize;
}

static void gtk_stack_pages_init(GtkStackPages *self)
{
	self->stack = NULL;
	self->last_selected = 0;
}

static void stack_pages_notify_items(GtkStack *stack, guint position, guint removed, guint added)
{
	GtkStackPrivate *priv = stack_priv(stack);
	if (!priv->pages_model)
		return;
	g_list_model_items_changed(G_LIST_MODEL(priv->pages_model), position, removed, added);
	stack_pages_sync_selection(stack);
}

static void stack_pages_sync_selection(GtkStack *stack)
{
	GtkStackPrivate *priv = stack_priv(stack);
	if (!priv->pages_model)
		return;
	GtkStackPages *model = GTK_STACK_PAGES(priv->pages_model);
	int new_sel = stack_pages_selected_index(model);
	guint old_sel = model->last_selected;
	if (new_sel < 0) {
		model->last_selected = G_MAXUINT;
		return;
	}
	model->last_selected = (guint)new_sel;
	if (old_sel == (guint)new_sel)
		return;
	guint pos, n;
	if (old_sel == G_MAXUINT) {
		pos = (guint)new_sel;
		n = 1;
	} else {
		pos = old_sel < (guint)new_sel ? old_sel : (guint)new_sel;
		guint hi = old_sel > (guint)new_sel ? old_sel : (guint)new_sel;
		n = hi - pos + 1;
	}
	gtk_selection_model_selection_changed(GTK_SELECTION_MODEL(model), pos, n);
}

GtkSelectionModel *gtk_stack_get_pages(GtkStack *stack)
{
	g_return_val_if_fail(GTK_IS_STACK(stack), NULL);
	GtkStackPrivate *priv = stack_priv(stack);
	if (!priv->pages_model) {
		GtkStackPages *model = g_object_new(gtk_stack_pages_get_type(), NULL);
		model->stack = stack;
		g_object_add_weak_pointer(G_OBJECT(stack), (gpointer *)&model->stack);
		int sel = stack_pages_selected_index(model);
		model->last_selected = sel >= 0 ? (guint)sel : G_MAXUINT;
		priv->pages_model = G_OBJECT(model);
	}
	return GTK_SELECTION_MODEL(g_object_ref(priv->pages_model));
}
