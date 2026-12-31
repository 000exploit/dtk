/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * AdwViewStack, AdwViewStackPage and AdwViewStackPages.
 */
#include "adw-private.h"
#include "dtk-animation.h"

#include <string.h>

struct _AdwViewStackPage {
	GObject parent_instance;
	AdwViewStack *stack; /* borrowed */
	GtkWidget *child;    /* owned ref, parented to stack */
	char *name;
	char *title;
	char *icon_name;
	char *section_title;
	gboolean visible;
	gboolean needs_attention;
	gboolean use_underline;
	gboolean starts_section;
	guint badge_number;
};

typedef struct {
	GPtrArray *pages; /* AdwViewStackPage* strong refs */
	AdwViewStackPage *visible_page; /* borrowed */
	guint next_page_id;
	gboolean hhomogeneous;
	gboolean vhomogeneous;
	gboolean enable_transitions;
	guint transition_duration;
	AdwViewStackPage *transition_from; /* borrowed, cleared on remove/dispose */
	DtkLayer *from_layer;
	DtkLayer *to_layer;
	DtkTimeline *timeline;
	double transition_progress;
	gboolean transition_running;
	gboolean from_layer_valid;
	gboolean to_layer_valid;
	int layer_w;
	int layer_h;
} AdwViewStackPrivate;

enum {
	VS_PROP_0 = 3900,
	VS_PROP_HHOMOGENEOUS,
	VS_PROP_VHOMOGENEOUS,
	VS_PROP_VISIBLE_CHILD,
	VS_PROP_VISIBLE_CHILD_NAME,
	VS_PROP_ENABLE_TRANSITIONS,
	VS_PROP_TRANSITION_DURATION,
	VS_PROP_TRANSITION_RUNNING,
	VS_PROP_PAGES,
	N_VS_PROPS
};
enum {
	VSP_PROP_0 = 0,
	VSP_PROP_CHILD,
	VSP_PROP_NAME,
	VSP_PROP_TITLE,
	VSP_PROP_USE_UNDERLINE,
	VSP_PROP_ICON_NAME,
	VSP_PROP_NEEDS_ATTENTION,
	VSP_PROP_BADGE_NUMBER,
	VSP_PROP_VISIBLE,
	VSP_PROP_STARTS_SECTION,
	VSP_PROP_SECTION_TITLE,
	N_VSP_PROPS
};
enum {
	VS_SIG_INTERNAL_CHANGED,
	N_VS_SIGNALS
};
static GParamSpec *vs_props[N_VS_PROPS];
static GParamSpec *vsp_props[N_VSP_PROPS];
static guint vs_signals[N_VS_SIGNALS];

struct _AdwViewStack {
	GtkWidget parent_instance;
};

G_DEFINE_FINAL_TYPE_WITH_PRIVATE(AdwViewStack, adw_view_stack, GTK_TYPE_WIDGET)
G_DEFINE_FINAL_TYPE(AdwViewStackPage, adw_view_stack_page, G_TYPE_OBJECT)

static AdwViewStackPrivate *vs_priv(AdwViewStack *self)
{
	return g_type_instance_get_private((GTypeInstance *)self, ADW_TYPE_VIEW_STACK);
}

static void view_stack_notify_visible(AdwViewStack *self)
{
	g_object_notify_by_pspec(G_OBJECT(self), vs_props[VS_PROP_VISIBLE_CHILD]);
	g_object_notify_by_pspec(G_OBJECT(self), vs_props[VS_PROP_VISIBLE_CHILD_NAME]);
}

static void view_stack_emit_changed(AdwViewStack *self)
{
	if (!self)
		return;
	g_signal_emit(self, vs_signals[VS_SIG_INTERNAL_CHANGED], 0);
	dtk_adw_queue_update(GTK_WIDGET(self));
}

static gboolean view_stack_page_can_show(AdwViewStackPage *page)
{
	return page && page->visible && page->child && page->stack &&
	       gtk_widget_should_layout(page->child);
}

static AdwViewStackPage *view_stack_find_page_by_name(AdwViewStack *self, const char *name)
{
	AdwViewStackPrivate *priv = vs_priv(self);
	if (!priv->pages || !name)
		return NULL;
	for (guint i = 0; i < priv->pages->len; i++) {
		AdwViewStackPage *page = g_ptr_array_index(priv->pages, i);
		if (g_strcmp0(page->name, name) == 0)
			return page;
	}
	return NULL;
}

static AdwViewStackPage *view_stack_find_page_by_child(AdwViewStack *self, GtkWidget *child)
{
	AdwViewStackPrivate *priv = vs_priv(self);
	if (!priv->pages)
		return NULL;
	for (guint i = 0; i < priv->pages->len; i++) {
		AdwViewStackPage *page = g_ptr_array_index(priv->pages, i);
		if (page->child == child)
			return page;
	}
	return NULL;
}

static AdwViewStackPage *view_stack_pick_fallback(AdwViewStack *self,
						  AdwViewStackPage *exclude)
{
	AdwViewStackPrivate *priv = vs_priv(self);
	if (!priv->pages)
		return NULL;
	for (guint i = 0; i < priv->pages->len; i++) {
		AdwViewStackPage *page = g_ptr_array_index(priv->pages, i);
		if (page != exclude && view_stack_page_can_show(page))
			return page;
	}
	return NULL;
}

static void vs_transition_notify_running(AdwViewStack *self, gboolean running)
{
	(void)running;
	g_object_notify_by_pspec(G_OBJECT(self), vs_props[VS_PROP_TRANSITION_RUNNING]);
}

static void vs_transition_drop_layers(AdwViewStack *self)
{
	AdwViewStackPrivate *priv = vs_priv(self);
	if (priv->from_layer)
		dtk_layer_drop_surface(priv->from_layer);
	if (priv->to_layer)
		dtk_layer_drop_surface(priv->to_layer);
	priv->from_layer_valid = FALSE;
	priv->to_layer_valid = FALSE;
	priv->layer_w = 0;
	priv->layer_h = 0;
}

static void vs_transition_progress_cb(double progress, double elapsed_ms, gpointer data);
static void vs_transition_done_cb(gboolean completed, gpointer data);

static void vs_ensure_timeline(AdwViewStack *self)
{
	AdwViewStackPrivate *priv = vs_priv(self);
	if (priv->timeline)
		return;
	priv->timeline = dtk_timeline_new(GTK_WIDGET(self));
	dtk_timeline_set_progress_func(priv->timeline, vs_transition_progress_cb, self);
	dtk_timeline_set_done_func(priv->timeline, vs_transition_done_cb, self);
}

static void vs_transition_reset(AdwViewStack *self, gboolean notify_running)
{
	AdwViewStackPrivate *priv = vs_priv(self);
	gboolean was = priv->transition_running;
	if (priv->timeline)
		dtk_timeline_stop(priv->timeline);
	priv->transition_running = FALSE;
	priv->transition_from = NULL;
	priv->transition_progress = 0.0;
	vs_transition_drop_layers(self);
	if (was && notify_running)
		vs_transition_notify_running(self, FALSE);
}

static void vs_transition_progress_cb(double progress, double elapsed_ms, gpointer data)
{
	(void)elapsed_ms;
	AdwViewStack *self = data;
	AdwViewStackPrivate *priv = vs_priv(self);
	if (!priv->transition_running)
		return;
	priv->transition_progress = progress;
	gtk_widget_queue_draw(GTK_WIDGET(self));
}

static void vs_transition_done_cb(gboolean completed, gpointer data)
{
	if (!completed)
		return;
	AdwViewStack *self = data;
	AdwViewStackPrivate *priv = vs_priv(self);
	if (!priv->transition_running)
		return;
	g_object_ref(self);
	if (priv->timeline)
		dtk_timeline_stop(priv->timeline);
	priv->transition_running = FALSE;
	priv->transition_from = NULL;
	priv->transition_progress = 0.0;
	vs_transition_drop_layers(self);
	gtk_widget_queue_draw(GTK_WIDGET(self));
	vs_transition_notify_running(self, FALSE);
	g_object_unref(self);
}

static void vs_start_transition(AdwViewStack *self, AdwViewStackPage *old_page,
				AdwViewStackPage *new_page)
{
	AdwViewStackPrivate *priv = vs_priv(self);
	if (!priv->enable_transitions || priv->transition_duration == 0 ||
	    !dtk_animations_enabled() || !gtk_widget_get_mapped(GTK_WIDGET(self)))
		return;
	if (!old_page || !new_page || !old_page->child || !new_page->child ||
	    old_page == new_page)
		return;
	gboolean already = priv->transition_running;
	if (already) {
		if (priv->timeline)
			dtk_timeline_stop(priv->timeline);
		vs_transition_drop_layers(self);
	}
	priv->transition_from = old_page;
	priv->transition_progress = 0.0;
	priv->transition_running = TRUE;
	if (!priv->from_layer)
		priv->from_layer = dtk_layer_new();
	if (!priv->to_layer)
		priv->to_layer = dtk_layer_new();
	vs_ensure_timeline(self);
	dtk_timeline_start(priv->timeline, priv->transition_duration, 0.0, 1.0,
			   dtk_ease_out_cubic);
	if (!already)
		vs_transition_notify_running(self, TRUE);
	gtk_widget_queue_resize(GTK_WIDGET(self));
}

static void view_stack_set_visible_page_internal(AdwViewStack *self,
						 AdwViewStackPage *page,
						 gboolean notify)
{
	AdwViewStackPrivate *priv = vs_priv(self);
	if (priv->visible_page == page)
		return;
	if (priv->transition_running)
		vs_transition_reset(self, TRUE);
	g_object_ref(self);
	priv->visible_page = page;
	dtk_adw_queue_update(GTK_WIDGET(self));
	if (notify)
		view_stack_notify_visible(self);
	g_object_unref(self);
}

static void view_stack_set_visible_page_animated(AdwViewStack *self,
						 AdwViewStackPage *page,
						 gboolean notify)
{
	AdwViewStackPrivate *priv = vs_priv(self);
	if (priv->visible_page == page)
		return;
	AdwViewStackPage *old = priv->visible_page;
	g_object_ref(self);
	priv->visible_page = page;
	if (old && page && priv->enable_transitions)
		vs_start_transition(self, old, page);
	else if (priv->transition_running)
		vs_transition_reset(self, TRUE);
	dtk_adw_queue_update(GTK_WIDGET(self));
	if (notify)
		view_stack_notify_visible(self);
	g_object_unref(self);
}

static void view_stack_after_page_change(AdwViewStack *self, AdwViewStackPage *page,
					 gboolean was_visible)
{
	AdwViewStackPrivate *priv = vs_priv(self);
	if (was_visible || !view_stack_page_can_show(priv->visible_page)) {
		AdwViewStackPage *next = view_stack_pick_fallback(self, was_visible ? page : NULL);
		if (was_visible && next != page)
			view_stack_set_visible_page_internal(self, next, TRUE);
		else if (!was_visible && page->visible && page->child && page->stack &&
			 !priv->visible_page)
			view_stack_set_visible_page_internal(self, page, TRUE);
	}
	if (priv->visible_page && !view_stack_page_can_show(priv->visible_page)) {
		AdwViewStackPage *next = view_stack_pick_fallback(self, priv->visible_page);
		view_stack_set_visible_page_internal(self, next, TRUE);
	}
	view_stack_emit_changed(self);
}

/* ---- Page property accessors ---- */

static void adw_view_stack_page_get_property(GObject *object, guint prop_id, GValue *value,
					     GParamSpec *pspec)
{
	(void)pspec;
	AdwViewStackPage *self = ADW_VIEW_STACK_PAGE(object);
	switch (prop_id) {
	case VSP_PROP_CHILD:
		g_value_set_object(value, self->child);
		break;
	case VSP_PROP_NAME:
		g_value_set_string(value, self->name);
		break;
	case VSP_PROP_TITLE:
		g_value_set_string(value, self->title);
		break;
	case VSP_PROP_USE_UNDERLINE:
		g_value_set_boolean(value, self->use_underline);
		break;
	case VSP_PROP_ICON_NAME:
		g_value_set_string(value, self->icon_name);
		break;
	case VSP_PROP_NEEDS_ATTENTION:
		g_value_set_boolean(value, self->needs_attention);
		break;
	case VSP_PROP_BADGE_NUMBER:
		g_value_set_uint(value, self->badge_number);
		break;
	case VSP_PROP_VISIBLE:
		g_value_set_boolean(value, self->visible);
		break;
	case VSP_PROP_STARTS_SECTION:
		g_value_set_boolean(value, self->starts_section);
		break;
	case VSP_PROP_SECTION_TITLE:
		g_value_set_string(value, self->section_title);
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
		break;
	}
}

static void adw_view_stack_page_set_property(GObject *object, guint prop_id,
					     const GValue *value, GParamSpec *pspec)
{
	(void)pspec;
	AdwViewStackPage *self = ADW_VIEW_STACK_PAGE(object);
	switch (prop_id) {
	case VSP_PROP_CHILD: {
		GtkWidget *child = g_value_get_object(value);
		if (self->child == child)
			break;
		if (self->child) {
			if (gtk_widget_get_parent(self->child))
				gtk_widget_unparent(self->child);
			g_clear_object(&self->child);
		}
		if (child) {
			if (g_object_is_floating(child))
				g_object_ref_sink(child);
			else
				g_object_ref(child);
			self->child = child;
			if (self->stack)
				gtk_widget_set_parent(child, GTK_WIDGET(self->stack));
		}
		break;
	}
	case VSP_PROP_NAME:
		adw_view_stack_page_set_name(self, g_value_get_string(value));
		break;
	case VSP_PROP_TITLE:
		adw_view_stack_page_set_title(self, g_value_get_string(value));
		break;
	case VSP_PROP_USE_UNDERLINE:
		adw_view_stack_page_set_use_underline(self, g_value_get_boolean(value));
		break;
	case VSP_PROP_ICON_NAME:
		adw_view_stack_page_set_icon_name(self, g_value_get_string(value));
		break;
	case VSP_PROP_NEEDS_ATTENTION:
		adw_view_stack_page_set_needs_attention(self, g_value_get_boolean(value));
		break;
	case VSP_PROP_BADGE_NUMBER:
		adw_view_stack_page_set_badge_number(self, g_value_get_uint(value));
		break;
	case VSP_PROP_VISIBLE:
		adw_view_stack_page_set_visible(self, g_value_get_boolean(value));
		break;
	case VSP_PROP_STARTS_SECTION:
		adw_view_stack_page_set_starts_section(self, g_value_get_boolean(value));
		break;
	case VSP_PROP_SECTION_TITLE:
		adw_view_stack_page_set_section_title(self, g_value_get_string(value));
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
		break;
	}
}

static void adw_view_stack_page_dispose(GObject *object)
{
	AdwViewStackPage *self = ADW_VIEW_STACK_PAGE(object);
	if (self->child) {
		if (gtk_widget_get_parent(self->child))
			gtk_widget_unparent(self->child);
		g_clear_object(&self->child);
	}
	g_clear_pointer(&self->name, g_free);
	g_clear_pointer(&self->title, g_free);
	g_clear_pointer(&self->icon_name, g_free);
	g_clear_pointer(&self->section_title, g_free);
	G_OBJECT_CLASS(adw_view_stack_page_parent_class)->dispose(object);
}

static void adw_view_stack_page_class_init(AdwViewStackPageClass *klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS(klass);
	object_class->get_property = adw_view_stack_page_get_property;
	object_class->set_property = adw_view_stack_page_set_property;
	object_class->dispose = adw_view_stack_page_dispose;

	vsp_props[VSP_PROP_CHILD] =
		g_param_spec_object("child", "Child", "Child widget", GTK_TYPE_WIDGET,
				    G_PARAM_READWRITE | G_PARAM_CONSTRUCT_ONLY);
	vsp_props[VSP_PROP_NAME] =
		g_param_spec_string("name", "Name", "Page name", NULL, G_PARAM_READWRITE);
	vsp_props[VSP_PROP_TITLE] =
		g_param_spec_string("title", "Title", "Page title", NULL, G_PARAM_READWRITE);
	vsp_props[VSP_PROP_USE_UNDERLINE] =
		g_param_spec_boolean("use-underline", "Use underline", "Use underline", FALSE,
				     G_PARAM_READWRITE);
	vsp_props[VSP_PROP_ICON_NAME] =
		g_param_spec_string("icon-name", "Icon name", "Icon name", NULL,
				    G_PARAM_READWRITE);
	vsp_props[VSP_PROP_NEEDS_ATTENTION] =
		g_param_spec_boolean("needs-attention", "Needs attention", "Needs attention",
				     FALSE, G_PARAM_READWRITE);
	vsp_props[VSP_PROP_BADGE_NUMBER] =
		g_param_spec_uint("badge-number", "Badge number", "Badge number", 0, G_MAXUINT,
				  0, G_PARAM_READWRITE);
	vsp_props[VSP_PROP_VISIBLE] =
		g_param_spec_boolean("visible", "Visible", "Page visible", TRUE,
				     G_PARAM_READWRITE);
	vsp_props[VSP_PROP_STARTS_SECTION] =
		g_param_spec_boolean("starts-section", "Starts section", "Starts section",
				     FALSE, G_PARAM_READWRITE);
	vsp_props[VSP_PROP_SECTION_TITLE] =
		g_param_spec_string("section-title", "Section title", "Section title", NULL,
				    G_PARAM_READWRITE);
	g_object_class_install_properties(object_class, N_VSP_PROPS, vsp_props);
}

static void adw_view_stack_page_init(AdwViewStackPage *self)
{
	self->stack = NULL;
	self->child = NULL;
	self->name = NULL;
	self->title = NULL;
	self->icon_name = NULL;
	self->section_title = NULL;
	self->visible = TRUE;
	self->needs_attention = FALSE;
	self->use_underline = FALSE;
	self->starts_section = FALSE;
	self->badge_number = 0;
}

GtkWidget *adw_view_stack_page_get_child(AdwViewStackPage *self)
{
	g_return_val_if_fail(ADW_IS_VIEW_STACK_PAGE(self), NULL);
	return self->child;
}

const char *adw_view_stack_page_get_name(AdwViewStackPage *self)
{
	g_return_val_if_fail(ADW_IS_VIEW_STACK_PAGE(self), NULL);
	return self->name;
}

void adw_view_stack_page_set_name(AdwViewStackPage *self, const char *name)
{
	g_return_if_fail(ADW_IS_VIEW_STACK_PAGE(self));
	if (g_strcmp0(self->name, name) == 0)
		return;
	g_free(self->name);
	self->name = g_strdup(name);
	g_object_notify_by_pspec(G_OBJECT(self), vsp_props[VSP_PROP_NAME]);
	if (self->stack) {
		if (vs_priv(self->stack)->visible_page == self)
			view_stack_notify_visible(self->stack);
		view_stack_emit_changed(self->stack);
	}
}

const char *adw_view_stack_page_get_title(AdwViewStackPage *self)
{
	g_return_val_if_fail(ADW_IS_VIEW_STACK_PAGE(self), NULL);
	return self->title;
}

void adw_view_stack_page_set_title(AdwViewStackPage *self, const char *title)
{
	g_return_if_fail(ADW_IS_VIEW_STACK_PAGE(self));
	if (g_strcmp0(self->title, title) == 0)
		return;
	g_free(self->title);
	self->title = g_strdup(title);
	g_object_notify_by_pspec(G_OBJECT(self), vsp_props[VSP_PROP_TITLE]);
	if (self->stack)
		view_stack_emit_changed(self->stack);
}

gboolean adw_view_stack_page_get_use_underline(AdwViewStackPage *self)
{
	g_return_val_if_fail(ADW_IS_VIEW_STACK_PAGE(self), FALSE);
	return self->use_underline;
}

void adw_view_stack_page_set_use_underline(AdwViewStackPage *self, gboolean use_underline)
{
	g_return_if_fail(ADW_IS_VIEW_STACK_PAGE(self));
	use_underline = use_underline != FALSE;
	if (self->use_underline == use_underline)
		return;
	self->use_underline = use_underline;
	g_object_notify_by_pspec(G_OBJECT(self), vsp_props[VSP_PROP_USE_UNDERLINE]);
	if (self->stack)
		view_stack_emit_changed(self->stack);
}

const char *adw_view_stack_page_get_icon_name(AdwViewStackPage *self)
{
	g_return_val_if_fail(ADW_IS_VIEW_STACK_PAGE(self), NULL);
	return self->icon_name;
}

void adw_view_stack_page_set_icon_name(AdwViewStackPage *self, const char *icon_name)
{
	g_return_if_fail(ADW_IS_VIEW_STACK_PAGE(self));
	if (g_strcmp0(self->icon_name, icon_name) == 0)
		return;
	g_free(self->icon_name);
	self->icon_name = g_strdup(icon_name);
	g_object_notify_by_pspec(G_OBJECT(self), vsp_props[VSP_PROP_ICON_NAME]);
	if (self->stack)
		view_stack_emit_changed(self->stack);
}

gboolean adw_view_stack_page_get_needs_attention(AdwViewStackPage *self)
{
	g_return_val_if_fail(ADW_IS_VIEW_STACK_PAGE(self), FALSE);
	return self->needs_attention;
}

void adw_view_stack_page_set_needs_attention(AdwViewStackPage *self,
					     gboolean needs_attention)
{
	g_return_if_fail(ADW_IS_VIEW_STACK_PAGE(self));
	needs_attention = needs_attention != FALSE;
	if (self->needs_attention == needs_attention)
		return;
	self->needs_attention = needs_attention;
	g_object_notify_by_pspec(G_OBJECT(self), vsp_props[VSP_PROP_NEEDS_ATTENTION]);
	if (self->stack)
		view_stack_emit_changed(self->stack);
}

guint adw_view_stack_page_get_badge_number(AdwViewStackPage *self)
{
	g_return_val_if_fail(ADW_IS_VIEW_STACK_PAGE(self), 0);
	return self->badge_number;
}

void adw_view_stack_page_set_badge_number(AdwViewStackPage *self, guint badge_number)
{
	g_return_if_fail(ADW_IS_VIEW_STACK_PAGE(self));
	if (self->badge_number == badge_number)
		return;
	self->badge_number = badge_number;
	g_object_notify_by_pspec(G_OBJECT(self), vsp_props[VSP_PROP_BADGE_NUMBER]);
	if (self->stack)
		view_stack_emit_changed(self->stack);
}

gboolean adw_view_stack_page_get_visible(AdwViewStackPage *self)
{
	g_return_val_if_fail(ADW_IS_VIEW_STACK_PAGE(self), FALSE);
	return self->visible;
}

void adw_view_stack_page_set_visible(AdwViewStackPage *self, gboolean visible)
{
	g_return_if_fail(ADW_IS_VIEW_STACK_PAGE(self));
	visible = visible != FALSE;
	if (self->visible == visible)
		return;
	AdwViewStack *stack = self->stack;
	gboolean was_visible = stack && vs_priv(stack)->visible_page == self;
	self->visible = visible;
	g_object_notify_by_pspec(G_OBJECT(self), vsp_props[VSP_PROP_VISIBLE]);
	if (stack)
		view_stack_after_page_change(stack, self, was_visible);
}

gboolean adw_view_stack_page_get_starts_section(AdwViewStackPage *self)
{
	g_return_val_if_fail(ADW_IS_VIEW_STACK_PAGE(self), FALSE);
	return self->starts_section;
}

void adw_view_stack_page_set_starts_section(AdwViewStackPage *self,
					    gboolean starts_section)
{
	g_return_if_fail(ADW_IS_VIEW_STACK_PAGE(self));
	starts_section = starts_section != FALSE;
	if (self->starts_section == starts_section)
		return;
	self->starts_section = starts_section;
	g_object_notify_by_pspec(G_OBJECT(self), vsp_props[VSP_PROP_STARTS_SECTION]);
	if (self->stack)
		view_stack_emit_changed(self->stack);
}

const char *adw_view_stack_page_get_section_title(AdwViewStackPage *self)
{
	g_return_val_if_fail(ADW_IS_VIEW_STACK_PAGE(self), NULL);
	return self->section_title;
}

void adw_view_stack_page_set_section_title(AdwViewStackPage *self,
					   const char *section_title)
{
	g_return_if_fail(ADW_IS_VIEW_STACK_PAGE(self));
	if (g_strcmp0(self->section_title, section_title) == 0)
		return;
	g_free(self->section_title);
	self->section_title = g_strdup(section_title);
	g_object_notify_by_pspec(G_OBJECT(self), vsp_props[VSP_PROP_SECTION_TITLE]);
	if (self->stack)
		view_stack_emit_changed(self->stack);
}

/* ---- ViewStack ---- */

static void adw_view_stack_get_property(GObject *object, guint prop_id, GValue *value,
					GParamSpec *pspec)
{
	(void)pspec;
	AdwViewStack *self = ADW_VIEW_STACK(object);
	AdwViewStackPrivate *priv = vs_priv(self);
	switch (prop_id) {
	case VS_PROP_HHOMOGENEOUS:
		g_value_set_boolean(value, priv->hhomogeneous);
		break;
	case VS_PROP_VHOMOGENEOUS:
		g_value_set_boolean(value, priv->vhomogeneous);
		break;
	case VS_PROP_VISIBLE_CHILD:
		g_value_set_object(value, priv->visible_page ? priv->visible_page->child :
							       NULL);
		break;
	case VS_PROP_VISIBLE_CHILD_NAME:
		g_value_set_string(value, priv->visible_page ? priv->visible_page->name :
							       NULL);
		break;
	case VS_PROP_ENABLE_TRANSITIONS:
		g_value_set_boolean(value, priv->enable_transitions);
		break;
	case VS_PROP_TRANSITION_DURATION:
		g_value_set_uint(value, priv->transition_duration);
		break;
	case VS_PROP_TRANSITION_RUNNING:
		g_value_set_boolean(value, FALSE);
		break;
	case VS_PROP_PAGES:
		g_value_set_pointer(value, NULL);
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
		break;
	}
}

static void adw_view_stack_set_property(GObject *object, guint prop_id, const GValue *value,
					GParamSpec *pspec)
{
	(void)pspec;
	AdwViewStack *self = ADW_VIEW_STACK(object);
	switch (prop_id) {
	case VS_PROP_HHOMOGENEOUS:
		adw_view_stack_set_hhomogeneous(self, g_value_get_boolean(value));
		break;
	case VS_PROP_VHOMOGENEOUS:
		adw_view_stack_set_vhomogeneous(self, g_value_get_boolean(value));
		break;
	case VS_PROP_VISIBLE_CHILD:
		adw_view_stack_set_visible_child(self, g_value_get_object(value));
		break;
	case VS_PROP_VISIBLE_CHILD_NAME:
		adw_view_stack_set_visible_child_name(self, g_value_get_string(value));
		break;
	case VS_PROP_ENABLE_TRANSITIONS:
		adw_view_stack_set_enable_transitions(self, g_value_get_boolean(value));
		break;
	case VS_PROP_TRANSITION_DURATION:
		adw_view_stack_set_transition_duration(self, g_value_get_uint(value));
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
		break;
	}
}

static void adw_view_stack_measure(GtkWidget *widget, GtkOrientation orientation,
				   int for_size, int *minimum, int *natural,
				   int *minimum_baseline, int *natural_baseline)
{
	AdwViewStack *self = ADW_VIEW_STACK(widget);
	AdwViewStackPrivate *priv = vs_priv(self);
	gboolean homogeneous = orientation == GTK_ORIENTATION_HORIZONTAL ?
				       priv->hhomogeneous : priv->vhomogeneous;
	gboolean opposite_homogeneous = orientation == GTK_ORIENTATION_HORIZONTAL ?
						priv->vhomogeneous : priv->hhomogeneous;
	int min = 0, nat = 0;
	for (guint i = 0; priv->pages && i < priv->pages->len; i++) {
		AdwViewStackPage *page = g_ptr_array_index(priv->pages, i);
		GtkWidget *child = page->child;
		if (!child || !gtk_widget_should_layout(child))
			continue;
		if (!homogeneous && page != priv->visible_page)
			continue;
		int cmin = 0, cnat = 0;
		int child_for = for_size;
		if (!opposite_homogeneous && page != priv->visible_page && for_size >= 0) {
			int opposite_min = 0;
			gtk_widget_measure(child,
					   orientation == GTK_ORIENTATION_HORIZONTAL ?
						   GTK_ORIENTATION_VERTICAL :
						   GTK_ORIENTATION_HORIZONTAL,
					   -1, &opposite_min, NULL, NULL, NULL);
			if (opposite_min > child_for)
				child_for = opposite_min;
		}
		gtk_widget_measure(child, orientation, child_for, &cmin, &cnat, NULL,
				   NULL);
		min = MAX(min, cmin);
		nat = MAX(nat, cnat);
	}
	const DtkCssStyle *css = dtk_widget_get_css_style(widget);
	int pad = orientation == GTK_ORIENTATION_HORIZONTAL ?
			  css->padding_left + css->padding_right :
			  css->padding_top + css->padding_bottom;
	int floor = orientation == GTK_ORIENTATION_HORIZONTAL ? css->min_width :
								       css->min_height;
	min += pad;
	nat += pad;
	if (min < floor)
		min = floor;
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

static void adw_view_stack_size_allocate(GtkWidget *widget, int width, int height,
					 int baseline)
{
	AdwViewStack *self = ADW_VIEW_STACK(widget);
	AdwViewStackPrivate *priv = vs_priv(self);
	const DtkCssStyle *css = dtk_widget_get_css_style(widget);
	int inner_w = width - css->padding_left - css->padding_right;
	int inner_h = height - css->padding_top - css->padding_bottom;
	if (inner_w < 0)
		inner_w = 0;
	if (inner_h < 0)
		inner_h = 0;
	for (guint i = 0; priv->pages && i < priv->pages->len; i++) {
		AdwViewStackPage *page = g_ptr_array_index(priv->pages, i);
		GtkWidget *child = page->child;
		if (!child)
			continue;
		gboolean is_visible = page == priv->visible_page;
		gboolean is_outgoing = priv->transition_running &&
				       page == priv->transition_from;
		if (is_visible || is_outgoing) {
			dtk_widget_layout_child(widget, child, css->padding_left,
						css->padding_top, inner_w, inner_h, baseline);
		} else {
			GtkAllocation zero = { 0, 0, 0, 0 };
			gtk_widget_size_allocate(child, &zero, -1);
		}
	}
}

static void adw_view_stack_snapshot(GtkWidget *widget, GtkSnapshot *snapshot)
{
	AdwViewStack *self = ADW_VIEW_STACK(widget);
	AdwViewStackPrivate *priv = vs_priv(self);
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
			double t = priv->transition_progress;
			if (t < 0.0)
				t = 0.0;
			if (t > 1.0)
				t = 1.0;
			gtk_snapshot_push_clip(snapshot, &GRAPHENE_RECT_INIT(0.0f, 0.0f,
									     (float)w, (float)h));
			if (priv->from_layer_valid && priv->to_layer_valid) {
				dtk_snapshot_append_layer(snapshot, priv->from_layer, 0, 0,
							  1.0f, 1.0f, 1.0f);
				dtk_snapshot_append_layer(snapshot, priv->to_layer, 0, 0,
							  1.0f, 1.0f, (float)t);
			} else {
				gtk_widget_snapshot_child(widget,
							  priv->transition_from->child,
							  snapshot);
				gtk_snapshot_save(snapshot);
				if (t < 1.0)
					gtk_snapshot_push_opacity(snapshot, t);
				gtk_widget_snapshot_child(widget, priv->visible_page->child,
							  snapshot);
				if (t < 1.0)
					gtk_snapshot_pop(snapshot);
				gtk_snapshot_restore(snapshot);
			}
			gtk_snapshot_pop(snapshot);
			return;
		}
	}
	if (priv->visible_page && priv->visible_page->child)
		gtk_widget_snapshot_child(widget, priv->visible_page->child, snapshot);
}

static void adw_view_stack_compute_expand(GtkWidget *widget, gboolean *hexpand,
					  gboolean *vexpand)
{
	AdwViewStack *self = ADW_VIEW_STACK(widget);
	AdwViewStackPrivate *priv = vs_priv(self);
	for (guint i = 0; priv->pages && i < priv->pages->len; i++) {
		AdwViewStackPage *page = g_ptr_array_index(priv->pages, i);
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

static void adw_view_stack_dispose(GObject *object)
{
	AdwViewStack *self = ADW_VIEW_STACK(object);
	AdwViewStackPrivate *priv = vs_priv(self);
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
	G_OBJECT_CLASS(adw_view_stack_parent_class)->dispose(object);
}

static void adw_view_stack_finalize(GObject *object)
{
	AdwViewStack *self = ADW_VIEW_STACK(object);
	AdwViewStackPrivate *priv = vs_priv(self);
	if (priv->pages) {
		for (guint i = 0; i < priv->pages->len; i++) {
			AdwViewStackPage *page = g_ptr_array_index(priv->pages, i);
			if (page)
				page->stack = NULL;
		}
		g_ptr_array_unref(priv->pages);
		priv->pages = NULL;
	}
	G_OBJECT_CLASS(adw_view_stack_parent_class)->finalize(object);
}

static void adw_view_stack_class_init(AdwViewStackClass *klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS(klass);
	GtkWidgetClass *widget_class = GTK_WIDGET_CLASS(klass);
	object_class->get_property = adw_view_stack_get_property;
	object_class->set_property = adw_view_stack_set_property;
	object_class->dispose = adw_view_stack_dispose;
	object_class->finalize = adw_view_stack_finalize;
	widget_class->measure = adw_view_stack_measure;
	widget_class->size_allocate = adw_view_stack_size_allocate;
	widget_class->snapshot = adw_view_stack_snapshot;
	widget_class->compute_expand = adw_view_stack_compute_expand;
	gtk_widget_class_set_css_name(widget_class, "viewstack");

	vs_props[VS_PROP_HHOMOGENEOUS] =
		g_param_spec_boolean("hhomogeneous", "Horizontally homogeneous",
				     "Homogeneous width", TRUE, G_PARAM_READWRITE);
	vs_props[VS_PROP_VHOMOGENEOUS] =
		g_param_spec_boolean("vhomogeneous", "Vertically homogeneous",
				     "Homogeneous height", TRUE, G_PARAM_READWRITE);
	vs_props[VS_PROP_VISIBLE_CHILD] =
		g_param_spec_object("visible-child", "Visible child", "Visible child",
				    GTK_TYPE_WIDGET, G_PARAM_READWRITE);
	vs_props[VS_PROP_VISIBLE_CHILD_NAME] =
		g_param_spec_string("visible-child-name", "Visible child name",
				    "Visible child name", NULL, G_PARAM_READWRITE);
	vs_props[VS_PROP_ENABLE_TRANSITIONS] =
		g_param_spec_boolean("enable-transitions", "Enable transitions",
				     "Enable transitions", FALSE, G_PARAM_READWRITE);
	vs_props[VS_PROP_TRANSITION_DURATION] =
		g_param_spec_uint("transition-duration", "Transition duration",
				  "Transition duration", 0, 100000, 200, G_PARAM_READWRITE);
	vs_props[VS_PROP_TRANSITION_RUNNING] =
		g_param_spec_boolean("transition-running", "Transition running",
				     "Transition running", FALSE, G_PARAM_READABLE);
	vs_props[VS_PROP_PAGES] =
		g_param_spec_pointer("pages", "Pages", "Selection model (DTK: NULL)",
				     G_PARAM_READABLE);
	g_object_class_install_properties(object_class, N_VS_PROPS, vs_props);
	vs_signals[VS_SIG_INTERNAL_CHANGED] =
		g_signal_new("dtk-pages-changed", ADW_TYPE_VIEW_STACK, G_SIGNAL_RUN_LAST, 0,
			     NULL, NULL, NULL, G_TYPE_NONE, 0);
}

static void adw_view_stack_init(AdwViewStack *self)
{
	AdwViewStackPrivate *priv = vs_priv(self);
	priv->pages = g_ptr_array_new_with_free_func(g_object_unref);
	priv->visible_page = NULL;
	priv->next_page_id = 1;
	priv->hhomogeneous = TRUE;
	priv->vhomogeneous = TRUE;
	priv->enable_transitions = FALSE;
	priv->transition_duration = 200;
}

GtkWidget *adw_view_stack_new(void)
{
	return g_object_new(ADW_TYPE_VIEW_STACK, NULL);
}

static AdwViewStackPage *view_stack_page_new(AdwViewStack *self, GtkWidget *child,
					     const char *name, const char *title,
					     const char *icon_name)
{
	AdwViewStackPrivate *priv = vs_priv(self);
	if (gtk_widget_get_parent(child) != NULL) {
		g_warning("adw_view_stack: child already has a parent");
		return NULL;
	}
	AdwViewStackPage *page = g_object_new(ADW_TYPE_VIEW_STACK_PAGE, NULL);
	page->stack = self;
	if (name)
		page->name = g_strdup(name);
	else {
		/* Generate a unique name. */
		char *candidate = NULL;
		do {
			g_free(candidate);
			candidate = g_strdup_printf("page%u", priv->next_page_id++);
		} while (view_stack_find_page_by_name(self, candidate) != NULL);
		page->name = candidate;
	}
	page->title = title ? g_strdup(title) : NULL;
	page->icon_name = icon_name ? g_strdup(icon_name) : NULL;
	g_object_ref_sink(child);
	page->child = child;
	g_ptr_array_add(priv->pages, page);
	gtk_widget_set_parent(child, GTK_WIDGET(self));
	if (!priv->visible_page && view_stack_page_can_show(page))
		view_stack_set_visible_page_internal(self, page, TRUE);
	view_stack_emit_changed(self);
	return page;
}

void adw_view_stack_add_page_object(AdwViewStack *self, AdwViewStackPage *page)
{
	g_return_if_fail(ADW_IS_VIEW_STACK(self));
	g_return_if_fail(ADW_IS_VIEW_STACK_PAGE(page));
	AdwViewStackPrivate *priv = vs_priv(self);
	if (page->stack)
		return;
	if (!page->child) {
		g_warning("adw_view_stack: page has no child");
		return;
	}
	page->stack = self;
	g_ptr_array_add(priv->pages, g_object_ref(page));
	gtk_widget_set_parent(page->child, GTK_WIDGET(self));
	if (!priv->visible_page && view_stack_page_can_show(page))
		view_stack_set_visible_page_internal(self, page, TRUE);
	view_stack_emit_changed(self);
}

AdwViewStackPage *adw_view_stack_add(AdwViewStack *self, GtkWidget *child)
{
	return view_stack_page_new(self, child, NULL, NULL, NULL);
}

AdwViewStackPage *adw_view_stack_add_named(AdwViewStack *self, GtkWidget *child,
					   const char *name)
{
	return view_stack_page_new(self, child, name, NULL, NULL);
}

AdwViewStackPage *adw_view_stack_add_titled(AdwViewStack *self, GtkWidget *child,
					    const char *name, const char *title)
{
	return view_stack_page_new(self, child, name, title, NULL);
}

AdwViewStackPage *adw_view_stack_add_titled_with_icon(AdwViewStack *self, GtkWidget *child,
						      const char *name, const char *title,
						      const char *icon_name)
{
	return view_stack_page_new(self, child, name, title, icon_name);
}

void adw_view_stack_remove(AdwViewStack *self, GtkWidget *child)
{
	g_return_if_fail(ADW_IS_VIEW_STACK(self));
	AdwViewStackPrivate *priv = vs_priv(self);
	AdwViewStackPage *page = view_stack_find_page_by_child(self, child);
	if (!page)
		return;
	gboolean was_visible = priv->visible_page == page;
	if (priv->transition_running &&
	    (priv->transition_from == page || priv->visible_page == page))
		vs_transition_reset(self, TRUE);
	guint index = 0;
	g_ptr_array_find(priv->pages, page, &index);
	if (was_visible)
		priv->visible_page = NULL;
	page->stack = NULL;
	if (gtk_widget_get_parent(child) == GTK_WIDGET(self))
		gtk_widget_unparent(child);
	/* The pages array owns the page reference and frees it on removal. */
	g_ptr_array_remove_index(priv->pages, index);
	if (was_visible) {
		AdwViewStackPage *next = view_stack_pick_fallback(self, NULL);
		view_stack_set_visible_page_internal(self, next, TRUE);
	}
	view_stack_emit_changed(self);
}

AdwViewStackPage *adw_view_stack_get_page(AdwViewStack *self, GtkWidget *child)
{
	g_return_val_if_fail(ADW_IS_VIEW_STACK(self), NULL);
	return view_stack_find_page_by_child(self, child);
}

GtkWidget *adw_view_stack_get_child_by_name(AdwViewStack *self, const char *name)
{
	g_return_val_if_fail(ADW_IS_VIEW_STACK(self), NULL);
	AdwViewStackPage *page = view_stack_find_page_by_name(self, name);
	return page ? page->child : NULL;
}

GtkWidget *adw_view_stack_get_visible_child(AdwViewStack *self)
{
	g_return_val_if_fail(ADW_IS_VIEW_STACK(self), NULL);
	AdwViewStackPage *page = vs_priv(self)->visible_page;
	return page ? page->child : NULL;
}

void adw_view_stack_set_visible_child(AdwViewStack *self, GtkWidget *child)
{
	g_return_if_fail(ADW_IS_VIEW_STACK(self));
	AdwViewStackPage *page = view_stack_find_page_by_child(self, child);
	if (!page)
		return;
	if (!page->visible)
		return;
	view_stack_set_visible_page_animated(self, page, TRUE);
}

const char *adw_view_stack_get_visible_child_name(AdwViewStack *self)
{
	g_return_val_if_fail(ADW_IS_VIEW_STACK(self), NULL);
	AdwViewStackPage *page = vs_priv(self)->visible_page;
	return page ? page->name : NULL;
}

void adw_view_stack_set_visible_child_name(AdwViewStack *self, const char *name)
{
	g_return_if_fail(ADW_IS_VIEW_STACK(self));
	AdwViewStackPage *page = view_stack_find_page_by_name(self, name);
	if (!page)
		return;
	if (!page->visible)
		return;
	view_stack_set_visible_page_animated(self, page, TRUE);
}

gboolean adw_view_stack_get_hhomogeneous(AdwViewStack *self)
{
	g_return_val_if_fail(ADW_IS_VIEW_STACK(self), FALSE);
	return vs_priv(self)->hhomogeneous;
}

void adw_view_stack_set_hhomogeneous(AdwViewStack *self, gboolean hhomogeneous)
{
	g_return_if_fail(ADW_IS_VIEW_STACK(self));
	AdwViewStackPrivate *priv = vs_priv(self);
	hhomogeneous = hhomogeneous != FALSE;
	if (priv->hhomogeneous == hhomogeneous)
		return;
	priv->hhomogeneous = hhomogeneous;
	g_object_notify_by_pspec(G_OBJECT(self), vs_props[VS_PROP_HHOMOGENEOUS]);
	dtk_adw_queue_update(GTK_WIDGET(self));
}

gboolean adw_view_stack_get_vhomogeneous(AdwViewStack *self)
{
	g_return_val_if_fail(ADW_IS_VIEW_STACK(self), FALSE);
	return vs_priv(self)->vhomogeneous;
}

void adw_view_stack_set_vhomogeneous(AdwViewStack *self, gboolean vhomogeneous)
{
	g_return_if_fail(ADW_IS_VIEW_STACK(self));
	AdwViewStackPrivate *priv = vs_priv(self);
	vhomogeneous = vhomogeneous != FALSE;
	if (priv->vhomogeneous == vhomogeneous)
		return;
	priv->vhomogeneous = vhomogeneous;
	g_object_notify_by_pspec(G_OBJECT(self), vs_props[VS_PROP_VHOMOGENEOUS]);
	dtk_adw_queue_update(GTK_WIDGET(self));
}

gboolean adw_view_stack_get_enable_transitions(AdwViewStack *self)
{
	g_return_val_if_fail(ADW_IS_VIEW_STACK(self), FALSE);
	return vs_priv(self)->enable_transitions;
}

void adw_view_stack_set_enable_transitions(AdwViewStack *self, gboolean enable_transitions)
{
	g_return_if_fail(ADW_IS_VIEW_STACK(self));
	AdwViewStackPrivate *priv = vs_priv(self);
	enable_transitions = enable_transitions != FALSE;
	if (priv->enable_transitions == enable_transitions)
		return;
	priv->enable_transitions = enable_transitions;
	g_object_notify_by_pspec(G_OBJECT(self), vs_props[VS_PROP_ENABLE_TRANSITIONS]);
}

guint adw_view_stack_get_transition_duration(AdwViewStack *self)
{
	g_return_val_if_fail(ADW_IS_VIEW_STACK(self), 0);
	return vs_priv(self)->transition_duration;
}

void adw_view_stack_set_transition_duration(AdwViewStack *self, guint duration)
{
	g_return_if_fail(ADW_IS_VIEW_STACK(self));
	AdwViewStackPrivate *priv = vs_priv(self);
	if (priv->transition_duration == duration)
		return;
	priv->transition_duration = duration;
	g_object_notify_by_pspec(G_OBJECT(self), vs_props[VS_PROP_TRANSITION_DURATION]);
}

gboolean adw_view_stack_get_transition_running(AdwViewStack *self)
{
	g_return_val_if_fail(ADW_IS_VIEW_STACK(self), FALSE);
	return vs_priv(self)->transition_running;
}

GtkSelectionModel *adw_view_stack_get_pages(AdwViewStack *self)
{
	g_return_val_if_fail(ADW_IS_VIEW_STACK(self), NULL);
	return NULL;
}

/* ---- AdwViewStackPages minimal object ---- */

struct _AdwViewStackPages {
	GObject parent_instance;
	AdwViewStackPage *selected_page; /* borrowed */
};

G_DEFINE_FINAL_TYPE(AdwViewStackPages, adw_view_stack_pages, G_TYPE_OBJECT)

enum {
	VSPGS_PROP_0,
	VSPGS_PROP_SELECTED_PAGE,
	N_VSPGS_PROPS
};
static GParamSpec *vspgs_props[N_VSPGS_PROPS];

static void adw_view_stack_pages_get_property(GObject *object, guint prop_id, GValue *value,
					      GParamSpec *pspec)
{
	(void)pspec;
	AdwViewStackPages *self = ADW_VIEW_STACK_PAGES(object);
	switch (prop_id) {
	case VSPGS_PROP_SELECTED_PAGE:
		g_value_set_object(value, self->selected_page);
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
		break;
	}
}

static void adw_view_stack_pages_set_property(GObject *object, guint prop_id,
					      const GValue *value, GParamSpec *pspec)
{
	(void)pspec;
	AdwViewStackPages *self = ADW_VIEW_STACK_PAGES(object);
	switch (prop_id) {
	case VSPGS_PROP_SELECTED_PAGE:
		self->selected_page = g_value_get_object(value);
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
		break;
	}
}

static void adw_view_stack_pages_class_init(AdwViewStackPagesClass *klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS(klass);
	object_class->get_property = adw_view_stack_pages_get_property;
	object_class->set_property = adw_view_stack_pages_set_property;
	vspgs_props[VSPGS_PROP_SELECTED_PAGE] =
		g_param_spec_object("selected-page", "Selected page", "Selected page",
				    ADW_TYPE_VIEW_STACK_PAGE, G_PARAM_READWRITE);
	g_object_class_install_properties(object_class, N_VSPGS_PROPS, vspgs_props);
}

static void adw_view_stack_pages_init(AdwViewStackPages *self)
{
	self->selected_page = NULL;
}

AdwViewStackPage *adw_view_stack_pages_get_selected_page(AdwViewStackPages *self)
{
	g_return_val_if_fail(ADW_IS_VIEW_STACK_PAGES(self), NULL);
	return self->selected_page;
}

void adw_view_stack_pages_set_selected_page(AdwViewStackPages *self,
					    AdwViewStackPage *page)
{
	g_return_if_fail(ADW_IS_VIEW_STACK_PAGES(self));
	if (self->selected_page == page)
		return;
	self->selected_page = page;
	g_object_notify_by_pspec(G_OBJECT(self), vspgs_props[VSPGS_PROP_SELECTED_PAGE]);
}
