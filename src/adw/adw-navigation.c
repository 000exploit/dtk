/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * AdwNavigationPage, AdwNavigationView, AdwNavigationSplitView and
 * AdwOverlaySplitView.
 */
#include "adw-private.h"
#include "dtk-animation.h"

#include <math.h>
#include <string.h>

/* ================================================================== */
/* AdwNavigationPage                                                  */
/* ================================================================== */

typedef struct {
	GtkWidget *child;
	char *tag;
	char *title;
	gboolean can_pop;
} AdwNavigationPagePrivate;

G_DEFINE_TYPE_WITH_PRIVATE(AdwNavigationPage, adw_navigation_page, GTK_TYPE_WIDGET)

enum {
	NP_PROP_0 = 3500,
	NP_PROP_CHILD,
	NP_PROP_TAG,
	NP_PROP_TITLE,
	NP_PROP_CAN_POP,
	N_NP_PROPS
};
static GParamSpec *np_props[N_NP_PROPS];

static guint np_signals[] = { 0, 0, 0, 0 }; /* showing, shown, hiding, hidden */
enum { NP_SIG_SHOWING, NP_SIG_SHOWN, NP_SIG_HIDING, NP_SIG_HIDDEN };


static AdwNavigationPagePrivate *np_priv(AdwNavigationPage *self)
{
	return g_type_instance_get_private((GTypeInstance *)self,
					   ADW_TYPE_NAVIGATION_PAGE);
}

static void adw_navigation_page_get_property(GObject *object, guint prop_id, GValue *value,
					     GParamSpec *pspec)
{
	(void)pspec;
	AdwNavigationPage *self = ADW_NAVIGATION_PAGE(object);
	AdwNavigationPagePrivate *priv = np_priv(self);
	switch (prop_id) {
	case NP_PROP_CHILD:
		g_value_set_object(value, priv->child);
		break;
	case NP_PROP_TAG:
		g_value_set_string(value, priv->tag);
		break;
	case NP_PROP_TITLE:
		g_value_set_string(value, priv->title);
		break;
	case NP_PROP_CAN_POP:
		g_value_set_boolean(value, priv->can_pop);
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
		break;
	}
}

static void adw_navigation_page_set_property(GObject *object, guint prop_id,
					     const GValue *value, GParamSpec *pspec)
{
	(void)pspec;
	AdwNavigationPage *self = ADW_NAVIGATION_PAGE(object);
	switch (prop_id) {
	case NP_PROP_CHILD:
		adw_navigation_page_set_child(self, g_value_get_object(value));
		break;
	case NP_PROP_TAG:
		adw_navigation_page_set_tag(self, g_value_get_string(value));
		break;
	case NP_PROP_TITLE:
		adw_navigation_page_set_title(self, g_value_get_string(value));
		break;
	case NP_PROP_CAN_POP:
		adw_navigation_page_set_can_pop(self, g_value_get_boolean(value));
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
		break;
	}
}

static void adw_navigation_page_measure(GtkWidget *widget, GtkOrientation orientation,
					int for_size, int *minimum, int *natural,
					int *minimum_baseline, int *natural_baseline)
{
	AdwNavigationPage *self = ADW_NAVIGATION_PAGE(widget);
	AdwNavigationPagePrivate *priv = np_priv(self);
	int cmin = 0, cnat = 0, cminb = -1, cnatb = -1;
	if (priv->child && gtk_widget_should_layout(priv->child)) {
		const DtkCssStyle *css = dtk_widget_get_css_style(widget);
		int child_for = for_size;
		if (for_size >= 0) {
			int pad = orientation == GTK_ORIENTATION_HORIZONTAL ?
					  css->padding_left + css->padding_right :
					  css->padding_top + css->padding_bottom;
			child_for = for_size - pad;
			if (child_for < 0)
				child_for = 0;
		}
		gtk_widget_measure(priv->child, orientation, child_for, &cmin, &cnat,
				   &cminb, &cnatb);
	}
	const DtkCssStyle *css = dtk_widget_get_css_style(widget);
	int pad = orientation == GTK_ORIENTATION_HORIZONTAL ?
			  css->padding_left + css->padding_right :
			  css->padding_top + css->padding_bottom;
	int floor = orientation == GTK_ORIENTATION_HORIZONTAL ? css->min_width :
								       css->min_height;
	int min = cmin + pad;
	int nat = cnat + pad;
	if (min < floor)
		min = floor;
	if (nat < min)
		nat = min;
	if (minimum)
		*minimum = min;
	if (natural)
		*natural = nat;
	if (minimum_baseline)
		*minimum_baseline = cminb;
	if (natural_baseline)
		*natural_baseline = cnatb;
}

static void adw_navigation_page_size_allocate(GtkWidget *widget, int width, int height,
					      int baseline)
{
	AdwNavigationPage *self = ADW_NAVIGATION_PAGE(widget);
	AdwNavigationPagePrivate *priv = np_priv(self);
	if (!priv->child || !gtk_widget_should_layout(priv->child))
		return;
	const DtkCssStyle *css = dtk_widget_get_css_style(widget);
	int cw = width - css->padding_left - css->padding_right;
	int ch = height - css->padding_top - css->padding_bottom;
	if (cw < 0)
		cw = 0;
	if (ch < 0)
		ch = 0;
	dtk_widget_layout_child(widget, priv->child, css->padding_left, css->padding_top, cw,
				ch, baseline);
}

static void adw_navigation_page_snapshot(GtkWidget *widget, GtkSnapshot *snapshot)
{
	dtk_widget_paint_background(widget, snapshot, 0.0f);
	dtk_widget_snapshot_children(widget, snapshot);
}

static void adw_navigation_page_dispose(GObject *object)
{
	AdwNavigationPage *self = ADW_NAVIGATION_PAGE(object);
	AdwNavigationPagePrivate *priv = np_priv(self);
	priv->child = NULL;
	g_clear_pointer(&priv->tag, g_free);
	g_clear_pointer(&priv->title, g_free);
	G_OBJECT_CLASS(adw_navigation_page_parent_class)->dispose(object);
}

static void adw_navigation_page_class_init(AdwNavigationPageClass *klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS(klass);
	GtkWidgetClass *widget_class = GTK_WIDGET_CLASS(klass);
	object_class->get_property = adw_navigation_page_get_property;
	object_class->set_property = adw_navigation_page_set_property;
	object_class->dispose = adw_navigation_page_dispose;
	widget_class->measure = adw_navigation_page_measure;
	widget_class->size_allocate = adw_navigation_page_size_allocate;
	widget_class->snapshot = adw_navigation_page_snapshot;
	gtk_widget_class_set_css_name(widget_class, "navigationpage");

	np_signals[NP_SIG_SHOWING] = g_signal_new("showing", ADW_TYPE_NAVIGATION_PAGE,
		G_SIGNAL_RUN_LAST, G_STRUCT_OFFSET(AdwNavigationPageClass, showing),
		NULL, NULL, NULL, G_TYPE_NONE, 0);
	np_signals[NP_SIG_SHOWN] = g_signal_new("shown", ADW_TYPE_NAVIGATION_PAGE,
		G_SIGNAL_RUN_LAST, G_STRUCT_OFFSET(AdwNavigationPageClass, shown),
		NULL, NULL, NULL, G_TYPE_NONE, 0);
	np_signals[NP_SIG_HIDING] = g_signal_new("hiding", ADW_TYPE_NAVIGATION_PAGE,
		G_SIGNAL_RUN_LAST, G_STRUCT_OFFSET(AdwNavigationPageClass, hiding),
		NULL, NULL, NULL, G_TYPE_NONE, 0);
	np_signals[NP_SIG_HIDDEN] = g_signal_new("hidden", ADW_TYPE_NAVIGATION_PAGE,
		G_SIGNAL_RUN_LAST, G_STRUCT_OFFSET(AdwNavigationPageClass, hidden),
		NULL, NULL, NULL, G_TYPE_NONE, 0);

	np_props[NP_PROP_CHILD] =
		g_param_spec_object("child", "Child", "Child widget", GTK_TYPE_WIDGET,
				    G_PARAM_READWRITE);
	np_props[NP_PROP_TAG] =
		g_param_spec_string("tag", "Tag", "Page tag", NULL, G_PARAM_READWRITE);
	np_props[NP_PROP_TITLE] =
		g_param_spec_string("title", "Title", "Page title", "", G_PARAM_READWRITE);
	np_props[NP_PROP_CAN_POP] =
		g_param_spec_boolean("can-pop", "Can pop", "Whether the page can be popped",
				     TRUE, G_PARAM_READWRITE);
	g_object_class_install_properties(object_class, N_NP_PROPS, np_props);
}

static void adw_navigation_page_init(AdwNavigationPage *self)
{
	AdwNavigationPagePrivate *priv = np_priv(self);
	priv->child = NULL;
	priv->tag = NULL;
	priv->title = g_strdup("");
	priv->can_pop = TRUE;
}

AdwNavigationPage *adw_navigation_page_new(GtkWidget *child, const char *title)
{
	AdwNavigationPage *page = g_object_new(ADW_TYPE_NAVIGATION_PAGE, NULL);
	if (child)
		adw_navigation_page_set_child(page, child);
	if (title)
		adw_navigation_page_set_title(page, title);
	return page;
}

AdwNavigationPage *adw_navigation_page_new_with_tag(GtkWidget *child, const char *title,
						    const char *tag)
{
	AdwNavigationPage *page = adw_navigation_page_new(child, title);
	if (tag)
		adw_navigation_page_set_tag(page, tag);
	return page;
}

GtkWidget *adw_navigation_page_get_child(AdwNavigationPage *self)
{
	g_return_val_if_fail(ADW_IS_NAVIGATION_PAGE(self), NULL);
	return np_priv(self)->child;
}

void adw_navigation_page_set_child(AdwNavigationPage *self, GtkWidget *child)
{
	g_return_if_fail(ADW_IS_NAVIGATION_PAGE(self));
	g_return_if_fail(!child || GTK_IS_WIDGET(child));
	AdwNavigationPagePrivate *priv = np_priv(self);
	if (priv->child == child)
		return;
	if (priv->child) {
		GtkWidget *old = priv->child;
		priv->child = NULL;
		if (gtk_widget_get_parent(old) == GTK_WIDGET(self))
			gtk_widget_unparent(old);
	}
	if (child) {
		if (gtk_widget_get_parent(child) != NULL) {
			g_warning("adw_navigation_page_set_child: child already has a parent");
			return;
		}
		priv->child = child;
		gtk_widget_set_parent(child, GTK_WIDGET(self));
	}
	g_object_notify_by_pspec(G_OBJECT(self), np_props[NP_PROP_CHILD]);
	dtk_adw_queue_update(GTK_WIDGET(self));
}

const char *adw_navigation_page_get_tag(AdwNavigationPage *self)
{
	g_return_val_if_fail(ADW_IS_NAVIGATION_PAGE(self), NULL);
	return np_priv(self)->tag;
}

void adw_navigation_page_set_tag(AdwNavigationPage *self, const char *tag)
{
	g_return_if_fail(ADW_IS_NAVIGATION_PAGE(self));
	AdwNavigationPagePrivate *priv = np_priv(self);
	if (g_strcmp0(priv->tag, tag) == 0)
		return;
	g_free(priv->tag);
	priv->tag = g_strdup(tag);
	g_object_notify_by_pspec(G_OBJECT(self), np_props[NP_PROP_TAG]);
}

const char *adw_navigation_page_get_title(AdwNavigationPage *self)
{
	g_return_val_if_fail(ADW_IS_NAVIGATION_PAGE(self), NULL);
	return np_priv(self)->title;
}

void adw_navigation_page_set_title(AdwNavigationPage *self, const char *title)
{
	g_return_if_fail(ADW_IS_NAVIGATION_PAGE(self));
	AdwNavigationPagePrivate *priv = np_priv(self);
	if (!title)
		title = "";
	if (g_strcmp0(priv->title, title) == 0)
		return;
	g_free(priv->title);
	priv->title = g_strdup(title);
	g_object_notify_by_pspec(G_OBJECT(self), np_props[NP_PROP_TITLE]);
	dtk_adw_queue_update(GTK_WIDGET(self));
}

gboolean adw_navigation_page_get_can_pop(AdwNavigationPage *self)
{
	g_return_val_if_fail(ADW_IS_NAVIGATION_PAGE(self), FALSE);
	return np_priv(self)->can_pop;
}

void adw_navigation_page_set_can_pop(AdwNavigationPage *self, gboolean can_pop)
{
	g_return_if_fail(ADW_IS_NAVIGATION_PAGE(self));
	AdwNavigationPagePrivate *priv = np_priv(self);
	can_pop = can_pop != FALSE;
	if (priv->can_pop == can_pop)
		return;
	priv->can_pop = can_pop;
	g_object_notify_by_pspec(G_OBJECT(self), np_props[NP_PROP_CAN_POP]);
}

/* ================================================================== */
/* AdwNavigationView                                                  */
/* ================================================================== */

struct _AdwNavigationView {
	GtkWidget parent_instance;
};

typedef struct {
	GPtrArray *pages; /* static pages, strong refs */
	GPtrArray *stack; /* navigation stack, strong refs */
	GListStore *stack_model;
	gboolean hhomogeneous;
	gboolean vhomogeneous;
	gboolean animate_transitions;
	gboolean pop_on_escape;
	/* Animated page transition state. */
	AdwNavigationPage *trans_showing; /* strong ref while transitioning */
	AdwNavigationPage *trans_hiding;  /* strong ref while transitioning */
	gboolean trans_pop;
	gboolean transition_running;
	double transition_progress;
	DtkLayer *from_layer; /* static page layer */
	DtkLayer *to_layer;   /* moving page layer */
	DtkTimeline *timeline;
	gboolean from_layer_valid;
	gboolean to_layer_valid;
	int layer_w;
	int layer_h;
} AdwNavigationViewPrivate;

G_DEFINE_FINAL_TYPE_WITH_PRIVATE(AdwNavigationView, adw_navigation_view, GTK_TYPE_WIDGET)

enum {
	NV_PROP_0 = 3600,
	NV_PROP_VISIBLE_PAGE,
	NV_PROP_VISIBLE_PAGE_TAG,
	NV_PROP_HHOMOGENEOUS,
	NV_PROP_VHOMOGENEOUS,
	NV_PROP_ANIMATE_TRANSITIONS,
	NV_PROP_POP_ON_ESCAPE,
	NV_PROP_NAVIGATION_STACK,
	N_NV_PROPS
};
enum {
	NV_SIG_PUSHED,
	NV_SIG_POPPED,
	NV_SIG_REPLACED,
	N_NV_SIGNALS
};
static GParamSpec *nv_props[N_NV_PROPS];
static guint nv_signals[N_NV_SIGNALS];

static AdwNavigationViewPrivate *nv_priv(AdwNavigationView *self)
{
	return g_type_instance_get_private((GTypeInstance *)self,
					   ADW_TYPE_NAVIGATION_VIEW);
}

static AdwNavigationPage *nv_visible_page(AdwNavigationView *self)
{
	AdwNavigationViewPrivate *priv = nv_priv(self);
	if (!priv->stack || priv->stack->len == 0)
		return NULL;
	return g_ptr_array_index(priv->stack, priv->stack->len - 1);
}

gboolean dtk_adw_navigation_view_can_pop(AdwNavigationView *view)
{
	g_return_val_if_fail(ADW_IS_NAVIGATION_VIEW(view), FALSE);
	AdwNavigationViewPrivate *priv = nv_priv(view);
	if (!priv->stack || priv->stack->len < 2)
		return FALSE;
	AdwNavigationPage *top = nv_visible_page(view);
	return top && np_priv(top)->can_pop;
}

static void nv_call_page_vfunc(AdwNavigationPage *page, const char *which)
{
	if (!page)
		return;
	guint sig = 0;
	if (g_strcmp0(which, "showing") == 0)
		sig = np_signals[NP_SIG_SHOWING];
	else if (g_strcmp0(which, "shown") == 0)
		sig = np_signals[NP_SIG_SHOWN];
	else if (g_strcmp0(which, "hiding") == 0)
		sig = np_signals[NP_SIG_HIDING];
	else if (g_strcmp0(which, "hidden") == 0)
		sig = np_signals[NP_SIG_HIDDEN];
	if (sig)
		g_signal_emit(page, sig, 0);
}

static void nv_rebuild_stack_model(AdwNavigationView *self)
{
	AdwNavigationViewPrivate *priv = nv_priv(self);
	g_list_store_remove_all(priv->stack_model);
	for (guint i = 0; i < priv->stack->len; i++) {
		AdwNavigationPage *page = g_ptr_array_index(priv->stack, i);
		g_list_store_append(priv->stack_model, page);
	}
	g_object_notify_by_pspec(G_OBJECT(self), nv_props[NV_PROP_NAVIGATION_STACK]);
}

static void nv_queue_update(AdwNavigationView *self)
{
	dtk_adw_queue_update(GTK_WIDGET(self));
}

static void nv_notify_visible(AdwNavigationView *self)
{
	g_object_notify_by_pspec(G_OBJECT(self), nv_props[NV_PROP_VISIBLE_PAGE]);
	g_object_notify_by_pspec(G_OBJECT(self), nv_props[NV_PROP_VISIBLE_PAGE_TAG]);
	nv_queue_update(self);
}

static gboolean nv_widget_in_page(AdwNavigationPage *page, GtkWidget *widget);
static gboolean nv_save_focus(AdwNavigationView *self, AdwNavigationPage *page);
static void nv_restore_focus(AdwNavigationView *self, AdwNavigationPage *page);

static void nv_on_page_property_changed(GObject *page_obj, GParamSpec *pspec,
					gpointer user_data)
{
	AdwNavigationView *self = ADW_NAVIGATION_VIEW(user_data);
	AdwNavigationPage *page = ADW_NAVIGATION_PAGE(page_obj);
	if (page == nv_visible_page(self) && pspec &&
	    g_strcmp0(pspec->name, "tag") == 0)
		g_object_notify_by_pspec(G_OBJECT(self), nv_props[NV_PROP_VISIBLE_PAGE_TAG]);
	if (pspec && (g_strcmp0(pspec->name, "title") == 0 ||
		      g_strcmp0(pspec->name, "can-pop") == 0)) {
		/* HeaderBar title/back-button update on next layout. */
		nv_queue_update(self);
	}
}

static void nv_watch_page(AdwNavigationView *self, AdwNavigationPage *page)
{
	g_signal_connect_object(page, "notify::tag", G_CALLBACK(nv_on_page_property_changed),
				self, 0);
	g_signal_connect_object(page, "notify::title",
				G_CALLBACK(nv_on_page_property_changed), self, 0);
	g_signal_connect_object(page, "notify::can-pop",
				G_CALLBACK(nv_on_page_property_changed), self, 0);
}

static void nv_transition_progress_cb(double progress, double elapsed_ms, gpointer data);
static void nv_transition_done_cb(gboolean completed, gpointer data);

static void nv_drop_layers(AdwNavigationView *self)
{
	AdwNavigationViewPrivate *priv = nv_priv(self);
	if (priv->from_layer)
		dtk_layer_drop_surface(priv->from_layer);
	if (priv->to_layer)
		dtk_layer_drop_surface(priv->to_layer);
	priv->from_layer_valid = FALSE;
	priv->to_layer_valid = FALSE;
	priv->layer_w = 0;
	priv->layer_h = 0;
}

static void nv_ensure_timeline(AdwNavigationView *self)
{
	AdwNavigationViewPrivate *priv = nv_priv(self);
	if (priv->timeline)
		return;
	priv->timeline = dtk_timeline_new(GTK_WIDGET(self));
	dtk_timeline_set_progress_func(priv->timeline, nv_transition_progress_cb, self);
	dtk_timeline_set_done_func(priv->timeline, nv_transition_done_cb, self);
}

static void nv_transition_finish(AdwNavigationView *self, gboolean completed)
{
	AdwNavigationViewPrivate *priv = nv_priv(self);
	if (!priv->transition_running &&
	    !priv->trans_showing && !priv->trans_hiding)
		return;
	g_object_ref(self);
	if (priv->timeline)
		dtk_timeline_stop(priv->timeline);
	priv->transition_running = FALSE;
	priv->transition_progress = 0.0;
	AdwNavigationPage *showing = priv->trans_showing;
	AdwNavigationPage *hiding = priv->trans_hiding;
	priv->trans_showing = NULL;
	priv->trans_hiding = NULL;
	priv->trans_pop = FALSE;
	nv_drop_layers(self);
	if (completed) {
		if (showing)
			nv_call_page_vfunc(showing, "shown");
		if (hiding)
			nv_call_page_vfunc(hiding, "hidden");
	}
	if (showing && hiding && showing != hiding) {
		GtkRoot *root = gtk_widget_get_root(GTK_WIDGET(self));
		GtkWidget *focus = root ? gtk_root_get_focus(root) : NULL;
		if (focus && nv_widget_in_page(hiding, focus))
			nv_restore_focus(self, showing);
	}
	if (hiding && gtk_widget_get_parent(GTK_WIDGET(hiding)) == GTK_WIDGET(self) &&
	    showing != hiding)
		gtk_widget_unparent(GTK_WIDGET(hiding));
	if (showing) {
		if (gtk_widget_get_parent(GTK_WIDGET(showing)) != GTK_WIDGET(self))
			gtk_widget_set_parent(GTK_WIDGET(showing), GTK_WIDGET(self));
		gtk_widget_set_visible(GTK_WIDGET(showing), TRUE);
	}
	if (hiding)
		g_object_unref(hiding);
	if (showing)
		g_object_unref(showing);
	nv_queue_update(self);
	g_object_unref(self);
}

static void nv_transition_start(AdwNavigationView *self, AdwNavigationPage *showing,
				AdwNavigationPage *hiding, gboolean pop)
{
	AdwNavigationViewPrivate *priv = nv_priv(self);
	if (!showing || !hiding || showing == hiding)
		return;
	if (priv->transition_running)
		nv_transition_finish(self, TRUE);
	priv->trans_showing = g_object_ref(showing);
	priv->trans_hiding = g_object_ref(hiding);
	priv->trans_pop = pop;
	priv->transition_progress = 0.0;
	priv->transition_running = TRUE;
	if (gtk_widget_get_parent(GTK_WIDGET(showing)) == NULL)
		gtk_widget_set_parent(GTK_WIDGET(showing), GTK_WIDGET(self));
	if (gtk_widget_get_parent(GTK_WIDGET(hiding)) == NULL)
		gtk_widget_set_parent(GTK_WIDGET(hiding), GTK_WIDGET(self));
	gtk_widget_set_visible(GTK_WIDGET(showing), TRUE);
	gtk_widget_set_visible(GTK_WIDGET(hiding), TRUE);
	gtk_widget_set_child_visible(GTK_WIDGET(showing), TRUE);
	gtk_widget_set_child_visible(GTK_WIDGET(hiding), TRUE);
	nv_call_page_vfunc(showing, "showing");
	nv_call_page_vfunc(hiding, "hiding");
	if (nv_save_focus(self, hiding))
		nv_restore_focus(self, showing);
	if (!priv->from_layer)
		priv->from_layer = dtk_layer_new();
	if (!priv->to_layer)
		priv->to_layer = dtk_layer_new();
	nv_ensure_timeline(self);
	dtk_timeline_start(priv->timeline, 250, 0.0, 1.0, dtk_ease_out_cubic);
	gtk_widget_queue_resize(GTK_WIDGET(self));
	gtk_widget_queue_draw(GTK_WIDGET(self));
}

static gboolean nv_can_animate(AdwNavigationView *self, AdwNavigationPage *showing,
			       AdwNavigationPage *hiding)
{
	AdwNavigationViewPrivate *priv = nv_priv(self);
	return priv->animate_transitions && dtk_animations_enabled() &&
	       gtk_widget_get_mapped(GTK_WIDGET(self)) && showing && hiding &&
	       showing != hiding && gtk_widget_get_visible(GTK_WIDGET(showing));
}

static void nv_transition_progress_cb(double progress, double elapsed_ms, gpointer data)
{
	(void)elapsed_ms;
	AdwNavigationView *self = data;
	AdwNavigationViewPrivate *priv = nv_priv(self);
	if (!priv->transition_running)
		return;
	priv->transition_progress = progress;
	gtk_widget_queue_draw(GTK_WIDGET(self));
}

static void nv_transition_done_cb(gboolean completed, gpointer data)
{
	if (!completed)
		return;
	AdwNavigationView *self = data;
	AdwNavigationViewPrivate *priv = nv_priv(self);
	if (!priv->transition_running)
		return;
	nv_transition_finish(self, TRUE);
}

/* ------------------------------------------------------------------ */
/* Per-page focus save/restore and keyboard navigation                 */
/* ------------------------------------------------------------------ */

typedef struct {
	GtkWidget *widget; /* weak, NULL after destruction */
} NavSavedFocus;

static void nv_saved_focus_weak(gpointer data, GObject *where)
{
	(void)where;
	NavSavedFocus *saved = data;
	if (saved)
		saved->widget = NULL;
}

static void nv_saved_focus_free(gpointer data)
{
	NavSavedFocus *saved = data;
	if (!saved)
		return;
	if (saved->widget)
		g_object_weak_unref(G_OBJECT(saved->widget), nv_saved_focus_weak, saved);
	g_free(saved);
}

static gboolean nv_widget_in_page(AdwNavigationPage *page, GtkWidget *widget)
{
	for (GtkWidget *w = widget; w; w = gtk_widget_get_parent(w)) {
		if (w == GTK_WIDGET(page))
			return TRUE;
	}
	return FALSE;
}

static gboolean nv_save_focus(AdwNavigationView *self, AdwNavigationPage *page)
{
	(void)self;
	if (!page)
		return FALSE;
	GtkRoot *root = gtk_widget_get_root(GTK_WIDGET(self));
	GtkWidget *focus = root ? gtk_root_get_focus(root) : NULL;
	if (!focus || !nv_widget_in_page(page, focus)) {
		/* Keep existing saved focus when the page itself does not own focus. */
		return FALSE;
	}
	NavSavedFocus *saved = g_new0(NavSavedFocus, 1);
	saved->widget = focus;
	g_object_weak_ref(G_OBJECT(focus), nv_saved_focus_weak, saved);
	g_object_set_data_full(G_OBJECT(page), "dtk-adw-nav-saved-focus", saved,
			       nv_saved_focus_free);
	return TRUE;
}

static void nv_restore_focus(AdwNavigationView *self, AdwNavigationPage *page)
{
	if (!page)
		return;
	GtkWidget *view_widget = GTK_WIDGET(self);
	GtkRoot *root = gtk_widget_get_root(view_widget);
	if (!root)
		return;
	GtkWidget *focus = gtk_root_get_focus(root);
	if (focus && nv_widget_in_page(page, focus))
		return;
	NavSavedFocus *saved =
		g_object_get_data(G_OBJECT(page), "dtk-adw-nav-saved-focus");
	if (saved && saved->widget && nv_widget_in_page(page, saved->widget) &&
	    gtk_widget_get_visible(saved->widget) &&
	    gtk_widget_is_sensitive(saved->widget)) {
		if (gtk_widget_grab_focus(saved->widget))
			return;
	}
	if (gtk_widget_get_visible(GTK_WIDGET(page)) &&
	    gtk_widget_is_sensitive(GTK_WIDGET(page)) &&
	    gtk_widget_child_focus(GTK_WIDGET(page), GTK_DIR_TAB_FORWARD))
		return;
	/* Fallback to the view itself so navigation shortcuts still work even
	 * when the visible page has no focusable descendants. */
	gtk_widget_grab_focus(view_widget);
}

static void nv_on_map(GtkWidget *widget, gpointer data)
{
	(void)data;
	AdwNavigationView *self = ADW_NAVIGATION_VIEW(widget);
	AdwNavigationPage *visible = nv_visible_page(self);
	if (visible)
		nv_restore_focus(self, visible);
}

static gboolean nv_hide_page(AdwNavigationView *self, AdwNavigationPage *page)
{
	gboolean had_focus = nv_save_focus(self, page);
	if (!page)
		return had_focus;
	nv_call_page_vfunc(page, "hiding");
	nv_call_page_vfunc(page, "hidden");
	if (gtk_widget_get_parent(GTK_WIDGET(page)) == GTK_WIDGET(self))
		gtk_widget_unparent(GTK_WIDGET(page));
	return had_focus;
}

static void nv_show_page(AdwNavigationView *self, AdwNavigationPage *page,
			 gboolean restore_focus)
{
	if (!page)
		return;
	if (gtk_widget_get_parent(GTK_WIDGET(page)) == NULL)
		gtk_widget_set_parent(GTK_WIDGET(page), GTK_WIDGET(self));
	gtk_widget_set_visible(GTK_WIDGET(page), TRUE);
	nv_call_page_vfunc(page, "showing");
	nv_call_page_vfunc(page, "shown");
	if (restore_focus)
		nv_restore_focus(self, page);
}

static GListStore *nv_stack_model(AdwNavigationView *self)
{
	return nv_priv(self)->stack_model;
}

static void adw_navigation_view_get_property(GObject *object, guint prop_id, GValue *value,
					     GParamSpec *pspec)
{
	(void)pspec;
	AdwNavigationView *self = ADW_NAVIGATION_VIEW(object);
	AdwNavigationViewPrivate *priv = nv_priv(self);
	switch (prop_id) {
	case NV_PROP_VISIBLE_PAGE:
		g_value_set_object(value, nv_visible_page(self));
		break;
	case NV_PROP_VISIBLE_PAGE_TAG: {
		AdwNavigationPage *page = nv_visible_page(self);
		g_value_set_string(value, page ? np_priv(page)->tag : NULL);
		break;
	}
	case NV_PROP_HHOMOGENEOUS:
		g_value_set_boolean(value, priv->hhomogeneous);
		break;
	case NV_PROP_VHOMOGENEOUS:
		g_value_set_boolean(value, priv->vhomogeneous);
		break;
	case NV_PROP_ANIMATE_TRANSITIONS:
		g_value_set_boolean(value, priv->animate_transitions);
		break;
	case NV_PROP_POP_ON_ESCAPE:
		g_value_set_boolean(value, priv->pop_on_escape);
		break;
	case NV_PROP_NAVIGATION_STACK:
		g_value_set_object(value, priv->stack_model);
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
		break;
	}
}

static void adw_navigation_view_set_property(GObject *object, guint prop_id,
					     const GValue *value, GParamSpec *pspec)
{
	(void)pspec;
	AdwNavigationView *self = ADW_NAVIGATION_VIEW(object);
	switch (prop_id) {
	case NV_PROP_HHOMOGENEOUS:
		adw_navigation_view_set_hhomogeneous(self, g_value_get_boolean(value));
		break;
	case NV_PROP_VHOMOGENEOUS:
		adw_navigation_view_set_vhomogeneous(self, g_value_get_boolean(value));
		break;
	case NV_PROP_ANIMATE_TRANSITIONS:
		adw_navigation_view_set_animate_transitions(self,
							    g_value_get_boolean(value));
		break;
	case NV_PROP_POP_ON_ESCAPE:
		adw_navigation_view_set_pop_on_escape(self, g_value_get_boolean(value));
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
		break;
	}
}

static void nv_measure_page_max(AdwNavigationView *self, GtkOrientation orientation,
				int for_size, int *out_min, int *out_nat)
{
	AdwNavigationViewPrivate *priv = nv_priv(self);
	int max_min = 0, max_nat = 0;
	for (guint i = 0; i < priv->pages->len; i++) {
		GtkWidget *page = g_ptr_array_index(priv->pages, i);
		int mn = 0, nat = 0;
		gtk_widget_measure(page, orientation, for_size, &mn, &nat, NULL, NULL);
		max_min = MAX(max_min, mn);
		max_nat = MAX(max_nat, nat);
	}
	for (guint i = 0; i < priv->stack->len; i++) {
		AdwNavigationPage *page = g_ptr_array_index(priv->stack, i);
		if (g_ptr_array_find(priv->pages, page, NULL))
			continue;
		int mn = 0, nat = 0;
		gtk_widget_measure(GTK_WIDGET(page), orientation, for_size, &mn, &nat, NULL,
				   NULL);
		max_min = MAX(max_min, mn);
		max_nat = MAX(max_nat, nat);
	}
	*out_min = max_min;
	*out_nat = max_nat;
}

static void adw_navigation_view_measure(GtkWidget *widget, GtkOrientation orientation,
					int for_size, int *minimum, int *natural,
					int *minimum_baseline, int *natural_baseline)
{
	AdwNavigationView *self = ADW_NAVIGATION_VIEW(widget);
	AdwNavigationViewPrivate *priv = nv_priv(self);
	const DtkCssStyle *css = dtk_widget_get_css_style(widget);
	int pad_h = css->padding_left + css->padding_right;
	int pad_v = css->padding_top + css->padding_bottom;
	int cmin = 0, cnat = 0, cminb = -1, cnatb = -1;
	int child_for = for_size;
	if (for_size >= 0) {
		int pad = orientation == GTK_ORIENTATION_HORIZONTAL ? pad_h : pad_v;
		child_for = for_size - pad;
		if (child_for < 0)
			child_for = 0;
	}
	AdwNavigationPage *visible = nv_visible_page(self);
	gboolean hom = orientation == GTK_ORIENTATION_HORIZONTAL ? priv->hhomogeneous :
								   priv->vhomogeneous;
	if (hom) {
		nv_measure_page_max(self, orientation, child_for, &cmin, &cnat);
	} else if (visible) {
		gtk_widget_measure(GTK_WIDGET(visible), orientation, child_for, &cmin, &cnat,
				   &cminb, &cnatb);
	}
	int pad = orientation == GTK_ORIENTATION_HORIZONTAL ? pad_h : pad_v;
	int floor = orientation == GTK_ORIENTATION_HORIZONTAL ? css->min_width :
								       css->min_height;
	int min = cmin + pad;
	int nat = cnat + pad;
	if (min < floor)
		min = floor;
	if (nat < min)
		nat = min;
	if (minimum)
		*minimum = min;
	if (natural)
		*natural = nat;
	if (minimum_baseline)
		*minimum_baseline = cminb;
	if (natural_baseline)
		*natural_baseline = cnatb;
}

static void adw_navigation_view_size_allocate(GtkWidget *widget, int width, int height,
					      int baseline)
{
	AdwNavigationView *self = ADW_NAVIGATION_VIEW(widget);
	AdwNavigationViewPrivate *priv = nv_priv(self);
	const DtkCssStyle *css = dtk_widget_get_css_style(widget);
	int cw = width - css->padding_left - css->padding_right;
	int ch = height - css->padding_top - css->padding_bottom;
	if (cw < 0)
		cw = 0;
	if (ch < 0)
		ch = 0;
	if (priv->transition_running && priv->trans_showing && priv->trans_hiding) {
		if (gtk_widget_get_parent(GTK_WIDGET(priv->trans_showing)) == widget)
			dtk_widget_layout_child(widget, GTK_WIDGET(priv->trans_showing),
						css->padding_left, css->padding_top, cw, ch,
						baseline);
		if (gtk_widget_get_parent(GTK_WIDGET(priv->trans_hiding)) == widget)
			dtk_widget_layout_child(widget, GTK_WIDGET(priv->trans_hiding),
						css->padding_left, css->padding_top, cw, ch,
						baseline);
		return;
	}
	AdwNavigationPage *visible = nv_visible_page(self);
	if (!visible)
		return;
	dtk_widget_layout_child(widget, GTK_WIDGET(visible), css->padding_left,
				css->padding_top, cw, ch, baseline);
}

static void adw_navigation_view_snapshot(GtkWidget *widget, GtkSnapshot *snapshot)
{
	AdwNavigationView *self = ADW_NAVIGATION_VIEW(widget);
	AdwNavigationViewPrivate *priv = nv_priv(self);
	dtk_widget_paint_background(widget, snapshot, 0.0f);
	if (priv->transition_running && priv->trans_showing && priv->trans_hiding) {
		int w = gtk_widget_get_width(widget);
		int h = gtk_widget_get_height(widget);
		if (w > 0 && h > 0) {
			double t = priv->transition_progress;
			if (t < 0.0)
				t = 0.0;
			if (t > 1.0)
				t = 1.0;
			GtkWidget *showing = GTK_WIDGET(priv->trans_showing);
			GtkWidget *hiding = GTK_WIDGET(priv->trans_hiding);
			/* Determine static (under) and moving (sliding) page and its
			 * horizontal offset. Push: old static, new enters from right.
			 * Pop: previous static underneath, old top exits right. */
			GtkWidget *static_page = priv->trans_pop ? showing : hiding;
			GtkWidget *moving_page = priv->trans_pop ? hiding : showing;
			double move_t = priv->trans_pop ? t : (1.0 - t);
			float dir = gtk_widget_get_direction(widget) == GTK_TEXT_DIR_RTL ? -1.0f : 1.0f;
			float offset = (float)((double)w * move_t * dir);
			if (!priv->from_layer)
				priv->from_layer = dtk_layer_new();
			if (!priv->to_layer)
				priv->to_layer = dtk_layer_new();
			if (!priv->from_layer_valid || !priv->to_layer_valid ||
			    priv->layer_w != w || priv->layer_h != h) {
				if (!priv->from_layer_valid || priv->layer_w != w ||
				    priv->layer_h != h)
					priv->from_layer_valid = dtk_layer_capture_child(
						priv->from_layer, widget, static_page, w, h);
				if (!priv->to_layer_valid || priv->layer_w != w ||
				    priv->layer_h != h)
					priv->to_layer_valid = dtk_layer_capture_child(
						priv->to_layer, widget, moving_page, w, h);
				priv->layer_w = w;
				priv->layer_h = h;
			}
			gtk_snapshot_push_clip(snapshot, &GRAPHENE_RECT_INIT(0.0f, 0.0f,
									     (float)w, (float)h));
			if (priv->from_layer_valid && priv->to_layer_valid) {
				dtk_snapshot_append_layer(snapshot, priv->from_layer, 0, 0,
							  1.0f, 1.0f, 1.0f);
				dtk_snapshot_append_layer(snapshot, priv->to_layer, offset,
							  0, 1.0f, 1.0f, 1.0f);
			} else {
				gtk_widget_snapshot_child(widget, static_page, snapshot);
				gtk_snapshot_save(snapshot);
				if (offset != 0.0f)
					gtk_snapshot_translate(snapshot,
							       &GRAPHENE_POINT_INIT(offset, 0.0f));
				gtk_widget_snapshot_child(widget, moving_page, snapshot);
				gtk_snapshot_restore(snapshot);
			}
			/* Subtle edge shadow between pages while sliding. */
			float edge = offset;
			if (priv->trans_pop)
				edge = offset;
			else
				edge = (float)w - (float)w * t * dir;
			if (edge > 0.0f && edge < (float)w) {
				GdkRGBA shade = { 0.0f, 0.0f, 0.0f, 0.12f };
				gtk_snapshot_append_color(snapshot, &shade,
					&GRAPHENE_RECT_INIT(dir > 0 ? edge - 2.0f : edge,
							    0.0f, 2.0f, (float)h));
			}
			gtk_snapshot_pop(snapshot);
			return;
		}
	}
	if (nv_visible_page(self))
		gtk_widget_snapshot_child(widget, GTK_WIDGET(nv_visible_page(self)), snapshot);
	else
		dtk_widget_snapshot_children(widget, snapshot);
}

static void adw_navigation_view_dispose(GObject *object)
{
	AdwNavigationView *self = ADW_NAVIGATION_VIEW(object);
	AdwNavigationViewPrivate *priv = nv_priv(self);
	if (priv->timeline) {
		dtk_timeline_free(priv->timeline);
		priv->timeline = NULL;
	}
	if (priv->trans_hiding) {
		AdwNavigationPage *hiding = priv->trans_hiding;
		priv->trans_hiding = NULL;
		if (gtk_widget_get_parent(GTK_WIDGET(hiding)) == GTK_WIDGET(self))
			gtk_widget_unparent(GTK_WIDGET(hiding));
		g_object_unref(hiding);
	}
	if (priv->trans_showing) {
		AdwNavigationPage *showing = priv->trans_showing;
		priv->trans_showing = NULL;
		g_object_unref(showing);
	}
	if (priv->from_layer) {
		dtk_layer_unref(priv->from_layer);
		priv->from_layer = NULL;
	}
	if (priv->to_layer) {
		dtk_layer_unref(priv->to_layer);
		priv->to_layer = NULL;
	}
	priv->transition_running = FALSE;
	if (priv->stack) {
		AdwNavigationPage *top = nv_visible_page(self);
		if (top && gtk_widget_get_parent(GTK_WIDGET(top)) == GTK_WIDGET(self))
			gtk_widget_unparent(GTK_WIDGET(top));
		for (guint i = 0; i < priv->stack->len; i++) {
			AdwNavigationPage *page = g_ptr_array_index(priv->stack, i);
			if (page && gtk_widget_get_parent(GTK_WIDGET(page)) ==
					     GTK_WIDGET(self))
				gtk_widget_unparent(GTK_WIDGET(page));
			if (page)
				g_object_unref(page);
		}
		g_ptr_array_set_size(priv->stack, 0);
	}
	if (priv->pages) {
		for (guint i = 0; i < priv->pages->len; i++) {
			AdwNavigationPage *page = g_ptr_array_index(priv->pages, i);
			if (page && gtk_widget_get_parent(GTK_WIDGET(page)) ==
					     GTK_WIDGET(self))
				gtk_widget_unparent(GTK_WIDGET(page));
			if (page)
				g_object_unref(page);
		}
		g_ptr_array_set_size(priv->pages, 0);
	}
	g_clear_object(&priv->stack_model);
	G_OBJECT_CLASS(adw_navigation_view_parent_class)->dispose(object);
}

static void adw_navigation_view_finalize(GObject *object)
{
	AdwNavigationView *self = ADW_NAVIGATION_VIEW(object);
	AdwNavigationViewPrivate *priv = nv_priv(self);
	g_clear_pointer(&priv->pages, g_ptr_array_unref);
	g_clear_pointer(&priv->stack, g_ptr_array_unref);
	G_OBJECT_CLASS(adw_navigation_view_parent_class)->finalize(object);
}

static void nv_action_push(GtkWidget *widget, const char *action_name, GVariant *params)
{
	(void)action_name;
	AdwNavigationView *self = ADW_NAVIGATION_VIEW(widget);
	if (params && g_variant_is_of_type(params, G_VARIANT_TYPE_STRING)) {
		const char *tag = g_variant_get_string(params, NULL);
		AdwNavigationPage *page = adw_navigation_view_find_page(self, tag);
		if (page) {
			adw_navigation_view_push(self, page);
			return;
		}
	}
	GtkWidget *parent = gtk_widget_get_parent(widget);
	if (parent && gtk_widget_activate_action_variant(parent, "navigation.push", params))
		return;
	if (params) {
		const char *tag = g_variant_get_string(params, NULL);
		g_critical("No page with the tag '%s' found in AdwNavigationView %p", tag, self);
	}
}

static void nv_action_pop(GtkWidget *widget, const char *action_name, GVariant *params)
{
	(void)action_name;
	(void)params;
	AdwNavigationView *self = ADW_NAVIGATION_VIEW(widget);
	if (adw_navigation_view_pop(self))
		return;
	GtkWidget *parent = gtk_widget_get_parent(widget);
	if (parent)
		gtk_widget_activate_action(parent, "navigation.pop", NULL);
}

static void adw_navigation_view_class_init(AdwNavigationViewClass *klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS(klass);
	GtkWidgetClass *widget_class = GTK_WIDGET_CLASS(klass);
	object_class->get_property = adw_navigation_view_get_property;
	object_class->set_property = adw_navigation_view_set_property;
	object_class->dispose = adw_navigation_view_dispose;
	object_class->finalize = adw_navigation_view_finalize;
	widget_class->measure = adw_navigation_view_measure;
	widget_class->size_allocate = adw_navigation_view_size_allocate;
	widget_class->snapshot = adw_navigation_view_snapshot;
	gtk_widget_class_set_css_name(widget_class, "navigationview");

	nv_props[NV_PROP_VISIBLE_PAGE] =
		g_param_spec_object("visible-page", "Visible page", "Visible page",
				    ADW_TYPE_NAVIGATION_PAGE, G_PARAM_READABLE);
	nv_props[NV_PROP_VISIBLE_PAGE_TAG] =
		g_param_spec_string("visible-page-tag", "Visible page tag",
				    "Tag of the visible page", NULL, G_PARAM_READABLE);
	nv_props[NV_PROP_HHOMOGENEOUS] =
		g_param_spec_boolean("hhomogeneous", "Horizontally homogeneous",
				     "Homogeneous width", FALSE, G_PARAM_READWRITE);
	nv_props[NV_PROP_VHOMOGENEOUS] =
		g_param_spec_boolean("vhomogeneous", "Vertically homogeneous",
				     "Homogeneous height", FALSE, G_PARAM_READWRITE);
	nv_props[NV_PROP_ANIMATE_TRANSITIONS] =
		g_param_spec_boolean("animate-transitions", "Animate transitions",
				     "Animate transitions", TRUE, G_PARAM_READWRITE);
	nv_props[NV_PROP_POP_ON_ESCAPE] =
		g_param_spec_boolean("pop-on-escape", "Pop on escape", "Pop on Escape", TRUE,
				     G_PARAM_READWRITE);
	nv_props[NV_PROP_NAVIGATION_STACK] =
		g_param_spec_object("navigation-stack", "Navigation stack",
				    "Navigation stack model", G_TYPE_LIST_MODEL,
				    G_PARAM_READABLE);
	g_object_class_install_properties(object_class, N_NV_PROPS, nv_props);
	nv_signals[NV_SIG_PUSHED] = g_signal_new("pushed", ADW_TYPE_NAVIGATION_VIEW,
						 G_SIGNAL_RUN_LAST, 0, NULL, NULL, NULL,
						 G_TYPE_NONE, 0);
	nv_signals[NV_SIG_POPPED] = g_signal_new("popped", ADW_TYPE_NAVIGATION_VIEW,
						 G_SIGNAL_RUN_LAST, 0, NULL, NULL, NULL,
						 G_TYPE_NONE, 1,
						 ADW_TYPE_NAVIGATION_PAGE);
	nv_signals[NV_SIG_REPLACED] = g_signal_new("replaced", ADW_TYPE_NAVIGATION_VIEW,
						   G_SIGNAL_RUN_LAST, 0, NULL, NULL, NULL,
						   G_TYPE_NONE, 0);
	gtk_widget_class_install_action(widget_class, "navigation.push", "s", nv_action_push);
	gtk_widget_class_install_action(widget_class, "navigation.pop", NULL, nv_action_pop);
}

static gboolean nv_key_handler(GtkWidget *widget, GdkEvent *event, gpointer data)
{
	(void)data;
	if (gdk_event_get_event_type(event) != GDK_KEY_PRESS)
		return FALSE;
	AdwNavigationView *self = ADW_NAVIGATION_VIEW(widget);
	AdwNavigationViewPrivate *priv = nv_priv(self);
	guint keyval = gdk_key_event_get_keyval(event);
	GdkModifierType modifiers = gdk_event_get_modifier_state(event);
	gboolean rtl = gtk_widget_get_direction(widget) == GTK_TEXT_DIR_RTL;
	gboolean is_pop = FALSE;
	if (keyval == GDK_KEY_Escape) {
		if (!priv->pop_on_escape)
			return FALSE;
		is_pop = TRUE;
	} else if (keyval == GDK_KEY_Back || keyval == GDK_KEY_Forward ||
		   ((keyval == GDK_KEY_Left || keyval == GDK_KEY_KP_Left ||
		     keyval == GDK_KEY_Right || keyval == GDK_KEY_KP_Right) &&
		    (modifiers & GDK_ALT_MASK) != 0)) {
		is_pop = (keyval == GDK_KEY_Back || keyval == GDK_KEY_Left ||
			  keyval == GDK_KEY_KP_Left);
		if (rtl)
			is_pop = !is_pop;
		if (!is_pop)
			return FALSE;
	} else {
		return FALSE;
	}
	AdwNavigationPage *page = nv_visible_page(self);
	if (!page)
		return FALSE;
	/* Match libadwaita: a page that cannot be popped swallows the shortcut
	 * so it doesn't propagate to a parent navigation view. */
	if (!np_priv(page)->can_pop)
		return TRUE;
	return adw_navigation_view_pop(self);
}

static void adw_navigation_view_init(AdwNavigationView *self)
{
	AdwNavigationViewPrivate *priv = nv_priv(self);
	priv->pages = g_ptr_array_new();
	priv->stack = g_ptr_array_new();
	priv->stack_model = g_list_store_new(ADW_TYPE_NAVIGATION_PAGE);
	priv->hhomogeneous = FALSE;
	priv->vhomogeneous = FALSE;
	priv->animate_transitions = TRUE;
	priv->pop_on_escape = TRUE;
	dtk_widget_set_key_handler(GTK_WIDGET(self), nv_key_handler, self);
	g_signal_connect(self, "map", G_CALLBACK(nv_on_map), NULL);
}

GtkWidget *adw_navigation_view_new(void)
{
	return g_object_new(ADW_TYPE_NAVIGATION_VIEW, NULL);
}

void adw_navigation_view_add(AdwNavigationView *self, AdwNavigationPage *page)
{
	g_return_if_fail(ADW_IS_NAVIGATION_VIEW(self));
	g_return_if_fail(ADW_IS_NAVIGATION_PAGE(page));
	AdwNavigationViewPrivate *priv = nv_priv(self);
	if (g_ptr_array_find(priv->pages, page, NULL))
		return;
	g_object_ref_sink(page);
	g_ptr_array_add(priv->pages, page);
	nv_watch_page(self, page);
	if (priv->stack->len == 0)
		adw_navigation_view_push(self, page);
}

void adw_navigation_view_remove(AdwNavigationView *self, AdwNavigationPage *page)
{
	g_return_if_fail(ADW_IS_NAVIGATION_VIEW(self));
	g_return_if_fail(ADW_IS_NAVIGATION_PAGE(page));
	AdwNavigationViewPrivate *priv = nv_priv(self);
	if (priv->transition_running &&
	    (priv->trans_showing == page || priv->trans_hiding == page))
		nv_transition_finish(self, TRUE);
	guint idx;
	if (!g_ptr_array_find(priv->pages, page, &idx))
		return;
	g_ptr_array_remove_index(priv->pages, idx);
	/* If the page is not in the stack, drop the last reference; if it is in
	 * the stack, the stack reference keeps it alive until popped. */
	g_object_unref(page);
}

AdwNavigationPage *adw_navigation_view_find_page(AdwNavigationView *self, const char *tag)
{
	g_return_val_if_fail(ADW_IS_NAVIGATION_VIEW(self), NULL);
	if (!tag)
		return NULL;
	AdwNavigationViewPrivate *priv = nv_priv(self);
	for (guint i = 0; i < priv->pages->len; i++) {
		AdwNavigationPage *page = g_ptr_array_index(priv->pages, i);
		if (g_strcmp0(np_priv(page)->tag, tag) == 0)
			return page;
	}
	for (guint i = 0; i < priv->stack->len; i++) {
		AdwNavigationPage *page = g_ptr_array_index(priv->stack, i);
		if (g_strcmp0(np_priv(page)->tag, tag) == 0)
			return page;
	}
	return NULL;
}

void adw_navigation_view_push(AdwNavigationView *self, AdwNavigationPage *page)
{
	g_return_if_fail(ADW_IS_NAVIGATION_VIEW(self));
	g_return_if_fail(ADW_IS_NAVIGATION_PAGE(page));
	AdwNavigationViewPrivate *priv = nv_priv(self);
	if (g_ptr_array_find(priv->stack, page, NULL)) {
		g_warning("adw_navigation_view_push: page is already in the navigation stack");
		return;
	}
	if (priv->transition_running)
		nv_transition_finish(self, TRUE);
	AdwNavigationPage *previous = nv_visible_page(self);
	/* Take a stack reference. Non-floating widgets simply gain a ref; a
	 * floating page's initial reference becomes the stack reference. */
	g_object_ref_sink(page);
	if (!g_ptr_array_find(priv->pages, page, NULL))
		nv_watch_page(self, page);
	g_ptr_array_add(priv->stack, page);
	if (previous && nv_can_animate(self, page, previous)) {
		/* Parent the incoming page before measuring transition preconditions. */
		if (gtk_widget_get_parent(GTK_WIDGET(page)) == NULL)
			gtk_widget_set_parent(GTK_WIDGET(page), GTK_WIDGET(self));
		gtk_widget_set_visible(GTK_WIDGET(page), TRUE);
		nv_transition_start(self, page, previous, FALSE);
	} else {
		gboolean had_focus = previous ? nv_hide_page(self, previous) : FALSE;
		nv_show_page(self, page, had_focus);
	}
	nv_rebuild_stack_model(self);
	nv_notify_visible(self);
	g_signal_emit(self, nv_signals[NV_SIG_PUSHED], 0);
}

void adw_navigation_view_push_by_tag(AdwNavigationView *self, const char *tag)
{
	g_return_if_fail(ADW_IS_NAVIGATION_VIEW(self));
	AdwNavigationPage *page = adw_navigation_view_find_page(self, tag);
	if (page)
		adw_navigation_view_push(self, page);
}

gboolean adw_navigation_view_pop(AdwNavigationView *self)
{
	g_return_val_if_fail(ADW_IS_NAVIGATION_VIEW(self), FALSE);
	AdwNavigationViewPrivate *priv = nv_priv(self);
	if (priv->stack->len < 2)
		return FALSE;
	if (priv->transition_running)
		nv_transition_finish(self, TRUE);
	AdwNavigationPage *top = nv_visible_page(self);
	if (!top || !np_priv(top)->can_pop)
		return FALSE;
	AdwNavigationPage *previous = g_ptr_array_index(priv->stack, priv->stack->len - 2);
	g_ptr_array_remove_index(priv->stack, priv->stack->len - 1);
	gboolean animate = priv->animate_transitions && dtk_animations_enabled() &&
			   gtk_widget_get_mapped(GTK_WIDGET(self));
	if (animate) {
		/* Previous page may be unparented while hidden; transition_start
		 * re-parents both pages for the slide. */
		nv_transition_start(self, previous, top, TRUE);
	} else {
		gboolean had_focus = nv_hide_page(self, top);
		if (gtk_widget_get_parent(GTK_WIDGET(previous)) == NULL)
			gtk_widget_set_parent(GTK_WIDGET(previous), GTK_WIDGET(self));
		gtk_widget_set_visible(GTK_WIDGET(previous), TRUE);
		nv_call_page_vfunc(previous, "showing");
		nv_call_page_vfunc(previous, "shown");
		if (had_focus)
			nv_restore_focus(self, previous);
	}
	nv_rebuild_stack_model(self);
	nv_notify_visible(self);
	g_signal_emit(self, nv_signals[NV_SIG_POPPED], 0, top);
	g_object_unref(top);
	return TRUE;
}

gboolean adw_navigation_view_pop_to_page(AdwNavigationView *self,
					 AdwNavigationPage *page)
{
	g_return_val_if_fail(ADW_IS_NAVIGATION_VIEW(self), FALSE);
	g_return_val_if_fail(ADW_IS_NAVIGATION_PAGE(page), FALSE);
	AdwNavigationViewPrivate *priv = nv_priv(self);
	guint idx;
	if (!g_ptr_array_find(priv->stack, page, &idx))
		return FALSE;
	guint old_len = priv->stack->len;
	if (idx == old_len - 1)
		return FALSE;
	if (priv->transition_running)
		nv_transition_finish(self, TRUE);
	AdwNavigationPage *top = nv_visible_page(self);
	if (!top || !np_priv(top)->can_pop)
		return FALSE;
	/* Collapse all intermediate pages and animate a single transition from
	 * the current top back to @page, matching pop()'s slide direction while
	 * avoiding back-to-back animations cancelled on every loop iteration. */
	GPtrArray *removed = g_ptr_array_new();
	for (guint i = old_len; i-- > idx + 1;)
		g_ptr_array_add(removed, g_ptr_array_index(priv->stack, i));
	g_ptr_array_set_size(priv->stack, idx + 1);
	/* Intermediate pages disappear immediately; the top page remains the
	 * moving layer until the pop transition completes. */
	for (guint i = 1; i < removed->len; i++) {
		AdwNavigationPage *p = g_ptr_array_index(removed, i);
		nv_hide_page(self, p);
	}
	gboolean animate = priv->animate_transitions && dtk_animations_enabled() &&
			   gtk_widget_get_mapped(GTK_WIDGET(self));
	if (animate) {
		nv_transition_start(self, page, top, TRUE);
	} else {
		gboolean had_focus = nv_hide_page(self, top);
		nv_show_page(self, page, had_focus);
	}
	nv_rebuild_stack_model(self);
	nv_notify_visible(self);
	for (guint i = 0; i < removed->len; i++) {
		AdwNavigationPage *p = g_ptr_array_index(removed, i);
		g_signal_emit(self, nv_signals[NV_SIG_POPPED], 0, p);
		g_object_unref(p);
	}
	g_ptr_array_free(removed, TRUE);
	return TRUE;
}

gboolean adw_navigation_view_pop_to_tag(AdwNavigationView *self, const char *tag)
{
	g_return_val_if_fail(ADW_IS_NAVIGATION_VIEW(self), FALSE);
	AdwNavigationPage *page = NULL;
	AdwNavigationViewPrivate *priv = nv_priv(self);
	for (guint i = 0; i < priv->stack->len; i++) {
		AdwNavigationPage *p = g_ptr_array_index(priv->stack, i);
		if (g_strcmp0(np_priv(p)->tag, tag) == 0) {
			page = p;
			break;
		}
	}
	if (!page)
		return FALSE;
	return adw_navigation_view_pop_to_page(self, page);
}

void adw_navigation_view_replace(AdwNavigationView *self, AdwNavigationPage **pages,
				 int n_pages)
{
	g_return_if_fail(ADW_IS_NAVIGATION_VIEW(self));
	if (n_pages < 0)
		return;
	AdwNavigationViewPrivate *priv = nv_priv(self);
	if (n_pages > 0 && !pages)
		return;

	if (priv->transition_running)
		nv_transition_finish(self, TRUE);
	/* Hide old top. */
	AdwNavigationPage *old_top = nv_visible_page(self);
	gboolean had_focus = old_top ? nv_hide_page(self, old_top) : FALSE;
	/* Drop old stack references (pages stay alive if added statically). */
	GPtrArray *old_stack = priv->stack;
	priv->stack = g_ptr_array_new();
	for (guint i = 0; i < old_stack->len; i++) {
		AdwNavigationPage *p = g_ptr_array_index(old_stack, i);
		if (p && p != old_top && gtk_widget_get_parent(GTK_WIDGET(p)) ==
						 GTK_WIDGET(self))
			gtk_widget_unparent(GTK_WIDGET(p));
		if (p)
			g_object_unref(p);
	}
	g_ptr_array_unref(old_stack);
	/* Add new stack entries. */
	for (int i = 0; i < n_pages; i++) {
		AdwNavigationPage *p = pages[i];
		if (!p)
			continue;
		g_object_ref_sink(p);
		if (!g_ptr_array_find(priv->pages, p, NULL))
			nv_watch_page(self, p);
		g_ptr_array_add(priv->stack, p);
	}
	AdwNavigationPage *new_top = nv_visible_page(self);
	if (new_top)
		nv_show_page(self, new_top, had_focus);
	nv_rebuild_stack_model(self);
	nv_notify_visible(self);
	g_signal_emit(self, nv_signals[NV_SIG_REPLACED], 0);
}

void adw_navigation_view_replace_with_tags(AdwNavigationView *self,
					   const char *const *tags, int n_tags)
{
	g_return_if_fail(ADW_IS_NAVIGATION_VIEW(self));
	if (n_tags < 0)
		return;
	AdwNavigationPage **pages = g_new0(AdwNavigationPage *, n_tags);
	int count = 0;
	for (int i = 0; i < n_tags; i++) {
		AdwNavigationPage *p = adw_navigation_view_find_page(self, tags[i]);
		if (p)
			pages[count++] = p;
	}
	adw_navigation_view_replace(self, pages, count);
	g_free(pages);
}

AdwNavigationPage *adw_navigation_view_get_visible_page(AdwNavigationView *self)
{
	g_return_val_if_fail(ADW_IS_NAVIGATION_VIEW(self), NULL);
	return nv_visible_page(self);
}

const char *adw_navigation_view_get_visible_page_tag(AdwNavigationView *self)
{
	g_return_val_if_fail(ADW_IS_NAVIGATION_VIEW(self), NULL);
	AdwNavigationPage *page = nv_visible_page(self);
	return page ? np_priv(page)->tag : NULL;
}

AdwNavigationPage *adw_navigation_view_get_previous_page(AdwNavigationView *self,
							 AdwNavigationPage *page)
{
	g_return_val_if_fail(ADW_IS_NAVIGATION_VIEW(self), NULL);
	g_return_val_if_fail(ADW_IS_NAVIGATION_PAGE(page), NULL);
	AdwNavigationViewPrivate *priv = nv_priv(self);
	guint idx;
	if (!g_ptr_array_find(priv->stack, page, &idx) || idx == 0)
		return NULL;
	return g_ptr_array_index(priv->stack, idx - 1);
}

gboolean adw_navigation_view_get_hhomogeneous(AdwNavigationView *self)
{
	g_return_val_if_fail(ADW_IS_NAVIGATION_VIEW(self), FALSE);
	return nv_priv(self)->hhomogeneous;
}

void adw_navigation_view_set_hhomogeneous(AdwNavigationView *self, gboolean hhomogeneous)
{
	g_return_if_fail(ADW_IS_NAVIGATION_VIEW(self));
	AdwNavigationViewPrivate *priv = nv_priv(self);
	hhomogeneous = hhomogeneous != FALSE;
	if (priv->hhomogeneous == hhomogeneous)
		return;
	priv->hhomogeneous = hhomogeneous;
	g_object_notify_by_pspec(G_OBJECT(self), nv_props[NV_PROP_HHOMOGENEOUS]);
	nv_queue_update(self);
}

gboolean adw_navigation_view_get_vhomogeneous(AdwNavigationView *self)
{
	g_return_val_if_fail(ADW_IS_NAVIGATION_VIEW(self), FALSE);
	return nv_priv(self)->vhomogeneous;
}

void adw_navigation_view_set_vhomogeneous(AdwNavigationView *self, gboolean vhomogeneous)
{
	g_return_if_fail(ADW_IS_NAVIGATION_VIEW(self));
	AdwNavigationViewPrivate *priv = nv_priv(self);
	vhomogeneous = vhomogeneous != FALSE;
	if (priv->vhomogeneous == vhomogeneous)
		return;
	priv->vhomogeneous = vhomogeneous;
	g_object_notify_by_pspec(G_OBJECT(self), nv_props[NV_PROP_VHOMOGENEOUS]);
	nv_queue_update(self);
}

gboolean adw_navigation_view_get_animate_transitions(AdwNavigationView *self)
{
	g_return_val_if_fail(ADW_IS_NAVIGATION_VIEW(self), FALSE);
	return nv_priv(self)->animate_transitions;
}

void adw_navigation_view_set_animate_transitions(AdwNavigationView *self,
						  gboolean animate_transitions)
{
	g_return_if_fail(ADW_IS_NAVIGATION_VIEW(self));
	AdwNavigationViewPrivate *priv = nv_priv(self);
	animate_transitions = animate_transitions != FALSE;
	if (priv->animate_transitions == animate_transitions)
		return;
	priv->animate_transitions = animate_transitions;
	g_object_notify_by_pspec(G_OBJECT(self), nv_props[NV_PROP_ANIMATE_TRANSITIONS]);
}

gboolean adw_navigation_view_get_pop_on_escape(AdwNavigationView *self)
{
	g_return_val_if_fail(ADW_IS_NAVIGATION_VIEW(self), FALSE);
	return nv_priv(self)->pop_on_escape;
}

void adw_navigation_view_set_pop_on_escape(AdwNavigationView *self, gboolean pop_on_escape)
{
	g_return_if_fail(ADW_IS_NAVIGATION_VIEW(self));
	AdwNavigationViewPrivate *priv = nv_priv(self);
	pop_on_escape = pop_on_escape != FALSE;
	if (priv->pop_on_escape == pop_on_escape)
		return;
	priv->pop_on_escape = pop_on_escape;
	g_object_notify_by_pspec(G_OBJECT(self), nv_props[NV_PROP_POP_ON_ESCAPE]);
}

GListModel *adw_navigation_view_get_navigation_stack(AdwNavigationView *self)
{
	g_return_val_if_fail(ADW_IS_NAVIGATION_VIEW(self), NULL);
	return G_LIST_MODEL(g_object_ref(nv_stack_model(self)));
}

/* ================================================================== */
/* AdwNavigationSplitView                                             */
/* ================================================================== */

struct _AdwNavigationSplitView {
	GtkWidget parent_instance;
};

typedef struct {
	AdwNavigationPage *sidebar; /* strong ref */
	AdwNavigationPage *content; /* strong ref */
	GtkPackType sidebar_position;
	gboolean collapsed;
	gboolean show_content;
	double min_sidebar_width;
	double max_sidebar_width;
	double sidebar_width_fraction;
	AdwLengthUnit sidebar_width_unit;
} AdwNavigationSplitViewPrivate;

G_DEFINE_FINAL_TYPE_WITH_PRIVATE(AdwNavigationSplitView, adw_navigation_split_view,
				 GTK_TYPE_WIDGET)

enum {
	NSV_PROP_0 = 3700,
	NSV_PROP_SIDEBAR,
	NSV_PROP_CONTENT,
	NSV_PROP_SIDEBAR_POSITION,
	NSV_PROP_COLLAPSED,
	NSV_PROP_SHOW_CONTENT,
	NSV_PROP_MIN_SIDEBAR_WIDTH,
	NSV_PROP_MAX_SIDEBAR_WIDTH,
	NSV_PROP_SIDEBAR_WIDTH_FRACTION,
	NSV_PROP_SIDEBAR_WIDTH_UNIT,
	N_NSV_PROPS
};
static GParamSpec *nsv_props[N_NSV_PROPS];

static AdwNavigationSplitViewPrivate *nsv_priv(AdwNavigationSplitView *self)
{
	return g_type_instance_get_private((GTypeInstance *)self,
					   ADW_TYPE_NAVIGATION_SPLIT_VIEW);
}

static void nsv_update_visibility(AdwNavigationSplitView *self)
{
	AdwNavigationSplitViewPrivate *priv = nsv_priv(self);
	gboolean show_sidebar = TRUE, show_content = TRUE;
	if (priv->collapsed) {
		if (priv->show_content && priv->content) {
			show_content = TRUE;
			show_sidebar = FALSE;
		} else if (priv->sidebar) {
			show_sidebar = TRUE;
			show_content = FALSE;
		}
	}
	GtkWidget *pages[2] = { GTK_WIDGET(priv->sidebar), GTK_WIDGET(priv->content) };
	gboolean show[2] = { show_sidebar, show_content };
	for (int i = 0; i < 2; i++) {
		if (!pages[i])
			continue;
		if (show[i]) {
			if (gtk_widget_get_parent(pages[i]) == NULL)
				gtk_widget_set_parent(pages[i], GTK_WIDGET(self));
			gtk_widget_set_visible(pages[i], TRUE);
		} else if (gtk_widget_get_parent(pages[i]) == GTK_WIDGET(self)) {
			gtk_widget_unparent(pages[i]);
		}
	}
}

static void adw_navigation_split_view_get_property(GObject *object, guint prop_id,
						    GValue *value, GParamSpec *pspec)
{
	(void)pspec;
	AdwNavigationSplitView *self = ADW_NAVIGATION_SPLIT_VIEW(object);
	AdwNavigationSplitViewPrivate *priv = nsv_priv(self);
	switch (prop_id) {
	case NSV_PROP_SIDEBAR:
		g_value_set_object(value, priv->sidebar);
		break;
	case NSV_PROP_CONTENT:
		g_value_set_object(value, priv->content);
		break;
	case NSV_PROP_SIDEBAR_POSITION:
		g_value_set_int(value, (int)priv->sidebar_position);
		break;
	case NSV_PROP_COLLAPSED:
		g_value_set_boolean(value, priv->collapsed);
		break;
	case NSV_PROP_SHOW_CONTENT:
		g_value_set_boolean(value, priv->show_content);
		break;
	case NSV_PROP_MIN_SIDEBAR_WIDTH:
		g_value_set_double(value, priv->min_sidebar_width);
		break;
	case NSV_PROP_MAX_SIDEBAR_WIDTH:
		g_value_set_double(value, priv->max_sidebar_width);
		break;
	case NSV_PROP_SIDEBAR_WIDTH_FRACTION:
		g_value_set_double(value, priv->sidebar_width_fraction);
		break;
	case NSV_PROP_SIDEBAR_WIDTH_UNIT:
		g_value_set_int(value, (int)priv->sidebar_width_unit);
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
		break;
	}
}

static void adw_navigation_split_view_set_property(GObject *object, guint prop_id,
						    const GValue *value, GParamSpec *pspec)
{
	(void)pspec;
	AdwNavigationSplitView *self = ADW_NAVIGATION_SPLIT_VIEW(object);
	switch (prop_id) {
	case NSV_PROP_SIDEBAR:
		adw_navigation_split_view_set_sidebar(self, g_value_get_object(value));
		break;
	case NSV_PROP_CONTENT:
		adw_navigation_split_view_set_content(self, g_value_get_object(value));
		break;
	case NSV_PROP_SIDEBAR_POSITION:
		adw_navigation_split_view_set_sidebar_position(self, g_value_get_int(value));
		break;
	case NSV_PROP_COLLAPSED:
		adw_navigation_split_view_set_collapsed(self, g_value_get_boolean(value));
		break;
	case NSV_PROP_SHOW_CONTENT:
		adw_navigation_split_view_set_show_content(self, g_value_get_boolean(value));
		break;
	case NSV_PROP_MIN_SIDEBAR_WIDTH:
		adw_navigation_split_view_set_min_sidebar_width(self,
								 g_value_get_double(value));
		break;
	case NSV_PROP_MAX_SIDEBAR_WIDTH:
		adw_navigation_split_view_set_max_sidebar_width(self,
								 g_value_get_double(value));
		break;
	case NSV_PROP_SIDEBAR_WIDTH_FRACTION:
		adw_navigation_split_view_set_sidebar_width_fraction(
			self, g_value_get_double(value));
		break;
	case NSV_PROP_SIDEBAR_WIDTH_UNIT:
		adw_navigation_split_view_set_sidebar_width_unit(self,
								 g_value_get_int(value));
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
		break;
	}
}

static AdwNavigationPage *nsv_visible_page(AdwNavigationSplitView *self)
{
	AdwNavigationSplitViewPrivate *priv = nsv_priv(self);
	if (priv->collapsed) {
		if (priv->show_content && priv->content)
			return priv->content;
		return priv->sidebar ? priv->sidebar : priv->content;
	}
	return priv->sidebar ? priv->sidebar : priv->content;
}

static void adw_navigation_split_view_measure(GtkWidget *widget, GtkOrientation orientation,
					      int for_size, int *minimum, int *natural,
					      int *minimum_baseline,
					      int *natural_baseline)
{
	AdwNavigationSplitView *self = ADW_NAVIGATION_SPLIT_VIEW(widget);
	AdwNavigationSplitViewPrivate *priv = nsv_priv(self);
	const DtkCssStyle *css = dtk_widget_get_css_style(widget);
	int pad_h = css->padding_left + css->padding_right;
	int pad_v = css->padding_top + css->padding_bottom;
	int pad = orientation == GTK_ORIENTATION_HORIZONTAL ? pad_h : pad_v;
	int floor = orientation == GTK_ORIENTATION_HORIZONTAL ? css->min_width :
								       css->min_height;
	int cmin = 0, cnat = 0;
	int child_for = for_size;
	if (for_size >= 0) {
		child_for = for_size - pad;
		if (child_for < 0)
			child_for = 0;
	}
	if (priv->collapsed) {
		AdwNavigationPage *page = nsv_visible_page(self);
		if (page) {
			if (orientation == GTK_ORIENTATION_VERTICAL) {
				int local_for = for_size >= 0 ? for_size - pad_h : -1;
				gtk_widget_measure(GTK_WIDGET(page), orientation, local_for,
						   &cmin, &cnat, NULL, NULL);
			} else {
				gtk_widget_measure(GTK_WIDGET(page), orientation, child_for,
						   &cmin, &cnat, NULL, NULL);
			}
		}
	} else {
		int smin = 0, snat = 0, cmin2 = 0, cnat2 = 0;
		if (priv->sidebar) {
			gtk_widget_measure(GTK_WIDGET(priv->sidebar), orientation, child_for,
					   &smin, &snat, NULL, NULL);
		}
		if (priv->content) {
			gtk_widget_measure(GTK_WIDGET(priv->content), orientation, child_for,
					   &cmin2, &cnat2, NULL, NULL);
		}
		if (orientation == GTK_ORIENTATION_HORIZONTAL) {
			cmin = smin + cmin2;
			cnat = snat + cnat2;
		} else {
			cmin = MAX(smin, cmin2);
			cnat = MAX(snat, cnat2);
		}
	}
	int min = cmin + pad;
	int nat = cnat + pad;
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

static int nsv_sidebar_width(AdwNavigationSplitView *self, int total_w)
{
	AdwNavigationSplitViewPrivate *priv = nsv_priv(self);
	GtkWidget *widget = GTK_WIDGET(self);
	int min_w = dtk_adw_unit_to_px(priv->sidebar_width_unit, priv->min_sidebar_width,
				       widget);
	int max_w = dtk_adw_unit_to_px(priv->sidebar_width_unit, priv->max_sidebar_width,
				       widget);
	if (max_w < min_w)
		max_w = min_w;
	if (total_w <= 320)
		return total_w;
	int w = (int)llround((double)total_w * priv->sidebar_width_fraction);
	if (w < min_w)
		w = min_w;
	if (w > max_w)
		w = max_w;
	if (w > total_w)
		w = total_w;
	if (w < 0)
		w = 0;
	return w;
}

static void adw_navigation_split_view_size_allocate(GtkWidget *widget, int width, int height,
						    int baseline)
{
	AdwNavigationSplitView *self = ADW_NAVIGATION_SPLIT_VIEW(widget);
	AdwNavigationSplitViewPrivate *priv = nsv_priv(self);
	const DtkCssStyle *css = dtk_widget_get_css_style(widget);
	int inner_x = css->padding_left;
	int inner_y = css->padding_top;
	int inner_w = width - css->padding_left - css->padding_right;
	int inner_h = height - css->padding_top - css->padding_bottom;
	if (inner_w < 0)
		inner_w = 0;
	if (inner_h < 0)
		inner_h = 0;
	if (priv->collapsed) {
		AdwNavigationPage *page = nsv_visible_page(self);
		if (page)
			dtk_widget_layout_child(widget, GTK_WIDGET(page), inner_x, inner_y,
						inner_w, inner_h, baseline);
		return;
	}
	if (!priv->sidebar && !priv->content)
		return;
	if (priv->sidebar && priv->content) {
		int side_w = nsv_sidebar_width(self, inner_w);
		int content_w = inner_w - side_w;
		if (content_w < 0)
			content_w = 0;
		if (priv->sidebar_position == GTK_PACK_END) {
			dtk_widget_layout_child(widget, GTK_WIDGET(priv->content), inner_x,
						inner_y, content_w, inner_h, baseline);
			dtk_widget_layout_child(widget, GTK_WIDGET(priv->sidebar),
						inner_x + content_w, inner_y, side_w,
						inner_h, baseline);
		} else {
			dtk_widget_layout_child(widget, GTK_WIDGET(priv->sidebar), inner_x,
						inner_y, side_w, inner_h, baseline);
			dtk_widget_layout_child(widget, GTK_WIDGET(priv->content),
						inner_x + side_w, inner_y, content_w,
						inner_h, baseline);
		}
	} else if (priv->sidebar) {
		dtk_widget_layout_child(widget, GTK_WIDGET(priv->sidebar), inner_x, inner_y,
					inner_w, inner_h, baseline);
	} else if (priv->content) {
		dtk_widget_layout_child(widget, GTK_WIDGET(priv->content), inner_x, inner_y,
					inner_w, inner_h, baseline);
	}
}

static void adw_navigation_split_view_snapshot(GtkWidget *widget, GtkSnapshot *snapshot)
{
	dtk_widget_paint_background(widget, snapshot, 0.0f);
	dtk_widget_snapshot_children(widget, snapshot);
}

static void nsv_clear_page(GtkWidget *self_widget, AdwNavigationPage **slot)
{
	if (*slot) {
		if (gtk_widget_get_parent(GTK_WIDGET(*slot)) == self_widget)
			gtk_widget_unparent(GTK_WIDGET(*slot));
		g_clear_object(slot);
	}
}

static void adw_navigation_split_view_dispose(GObject *object)
{
	AdwNavigationSplitView *self = ADW_NAVIGATION_SPLIT_VIEW(object);
	AdwNavigationSplitViewPrivate *priv = nsv_priv(self);
	nsv_clear_page(GTK_WIDGET(self), &priv->sidebar);
	nsv_clear_page(GTK_WIDGET(self), &priv->content);
	G_OBJECT_CLASS(adw_navigation_split_view_parent_class)->dispose(object);
}

static void adw_navigation_split_view_class_init(AdwNavigationSplitViewClass *klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS(klass);
	GtkWidgetClass *widget_class = GTK_WIDGET_CLASS(klass);
	object_class->get_property = adw_navigation_split_view_get_property;
	object_class->set_property = adw_navigation_split_view_set_property;
	object_class->dispose = adw_navigation_split_view_dispose;
	widget_class->measure = adw_navigation_split_view_measure;
	widget_class->size_allocate = adw_navigation_split_view_size_allocate;
	widget_class->snapshot = adw_navigation_split_view_snapshot;
	gtk_widget_class_set_css_name(widget_class, "navigationsplitview");

	nsv_props[NSV_PROP_SIDEBAR] =
		g_param_spec_object("sidebar", "Sidebar", "Sidebar page",
				    ADW_TYPE_NAVIGATION_PAGE, G_PARAM_READWRITE);
	nsv_props[NSV_PROP_CONTENT] =
		g_param_spec_object("content", "Content", "Content page",
				    ADW_TYPE_NAVIGATION_PAGE, G_PARAM_READWRITE);
	nsv_props[NSV_PROP_SIDEBAR_POSITION] =
		g_param_spec_int("sidebar-position", "Sidebar position", "Sidebar position",
				 GTK_PACK_START, GTK_PACK_END, GTK_PACK_START,
				 G_PARAM_READWRITE);
	nsv_props[NSV_PROP_COLLAPSED] =
		g_param_spec_boolean("collapsed", "Collapsed", "Collapsed", FALSE,
				     G_PARAM_READWRITE);
	nsv_props[NSV_PROP_SHOW_CONTENT] =
		g_param_spec_boolean("show-content", "Show content", "Show content", FALSE,
				     G_PARAM_READWRITE);
	nsv_props[NSV_PROP_MIN_SIDEBAR_WIDTH] =
		g_param_spec_double("min-sidebar-width", "Min sidebar width",
				    "Minimum sidebar width", 0.0, 100000.0, 180.0,
				    G_PARAM_READWRITE);
	nsv_props[NSV_PROP_MAX_SIDEBAR_WIDTH] =
		g_param_spec_double("max-sidebar-width", "Max sidebar width",
				    "Maximum sidebar width", 0.0, 100000.0, 280.0,
				    G_PARAM_READWRITE);
	nsv_props[NSV_PROP_SIDEBAR_WIDTH_FRACTION] =
		g_param_spec_double("sidebar-width-fraction", "Sidebar width fraction",
				    "Sidebar width fraction", 0.0, 1.0, 0.25,
				    G_PARAM_READWRITE);
	nsv_props[NSV_PROP_SIDEBAR_WIDTH_UNIT] =
		g_param_spec_int("sidebar-width-unit", "Sidebar width unit",
				 "Sidebar width unit", ADW_LENGTH_UNIT_PX, ADW_LENGTH_UNIT_SP,
				 ADW_LENGTH_UNIT_PX, G_PARAM_READWRITE);
	g_object_class_install_properties(object_class, N_NSV_PROPS, nsv_props);
}

static void adw_navigation_split_view_init(AdwNavigationSplitView *self)
{
	AdwNavigationSplitViewPrivate *priv = nsv_priv(self);
	priv->sidebar = NULL;
	priv->content = NULL;
	priv->sidebar_position = GTK_PACK_START;
	priv->collapsed = FALSE;
	priv->show_content = FALSE;
	priv->min_sidebar_width = 180.0;
	priv->max_sidebar_width = 280.0;
	priv->sidebar_width_fraction = 0.25;
	priv->sidebar_width_unit = ADW_LENGTH_UNIT_PX;
}

GtkWidget *adw_navigation_split_view_new(void)
{
	return g_object_new(ADW_TYPE_NAVIGATION_SPLIT_VIEW, NULL);
}

AdwNavigationPage *adw_navigation_split_view_get_sidebar(AdwNavigationSplitView *self)
{
	g_return_val_if_fail(ADW_IS_NAVIGATION_SPLIT_VIEW(self), NULL);
	return nsv_priv(self)->sidebar;
}

void adw_navigation_split_view_set_sidebar(AdwNavigationSplitView *self,
					   AdwNavigationPage *sidebar)
{
	g_return_if_fail(ADW_IS_NAVIGATION_SPLIT_VIEW(self));
	g_return_if_fail(!sidebar || ADW_IS_NAVIGATION_PAGE(sidebar));
	AdwNavigationSplitViewPrivate *priv = nsv_priv(self);
	if (priv->sidebar == sidebar)
		return;
	nsv_clear_page(GTK_WIDGET(self), &priv->sidebar);
	if (sidebar) {
		priv->sidebar = g_object_ref_sink(sidebar);
		gtk_widget_add_css_class(GTK_WIDGET(sidebar), "sidebar-pane");
	}
	nsv_update_visibility(self);
	g_object_notify_by_pspec(G_OBJECT(self), nsv_props[NSV_PROP_SIDEBAR]);
	dtk_adw_queue_update(GTK_WIDGET(self));
}

AdwNavigationPage *adw_navigation_split_view_get_content(AdwNavigationSplitView *self)
{
	g_return_val_if_fail(ADW_IS_NAVIGATION_SPLIT_VIEW(self), NULL);
	return nsv_priv(self)->content;
}

void adw_navigation_split_view_set_content(AdwNavigationSplitView *self,
					   AdwNavigationPage *content)
{
	g_return_if_fail(ADW_IS_NAVIGATION_SPLIT_VIEW(self));
	g_return_if_fail(!content || ADW_IS_NAVIGATION_PAGE(content));
	AdwNavigationSplitViewPrivate *priv = nsv_priv(self);
	if (priv->content == content)
		return;
	nsv_clear_page(GTK_WIDGET(self), &priv->content);
	if (content) {
		priv->content = g_object_ref_sink(content);
		gtk_widget_add_css_class(GTK_WIDGET(content), "content-pane");
	}
	nsv_update_visibility(self);
	g_object_notify_by_pspec(G_OBJECT(self), nsv_props[NSV_PROP_CONTENT]);
	dtk_adw_queue_update(GTK_WIDGET(self));
}

GtkPackType adw_navigation_split_view_get_sidebar_position(AdwNavigationSplitView *self)
{
	g_return_val_if_fail(ADW_IS_NAVIGATION_SPLIT_VIEW(self), GTK_PACK_START);
	return nsv_priv(self)->sidebar_position;
}

void adw_navigation_split_view_set_sidebar_position(AdwNavigationSplitView *self,
						    GtkPackType position)
{
	g_return_if_fail(ADW_IS_NAVIGATION_SPLIT_VIEW(self));
	if (position != GTK_PACK_START && position != GTK_PACK_END)
		return;
	AdwNavigationSplitViewPrivate *priv = nsv_priv(self);
	if (priv->sidebar_position == position)
		return;
	priv->sidebar_position = position;
	g_object_notify_by_pspec(G_OBJECT(self), nsv_props[NSV_PROP_SIDEBAR_POSITION]);
	dtk_adw_queue_update(GTK_WIDGET(self));
}

gboolean adw_navigation_split_view_get_collapsed(AdwNavigationSplitView *self)
{
	g_return_val_if_fail(ADW_IS_NAVIGATION_SPLIT_VIEW(self), FALSE);
	return nsv_priv(self)->collapsed;
}

void adw_navigation_split_view_set_collapsed(AdwNavigationSplitView *self,
					     gboolean collapsed)
{
	g_return_if_fail(ADW_IS_NAVIGATION_SPLIT_VIEW(self));
	AdwNavigationSplitViewPrivate *priv = nsv_priv(self);
	collapsed = collapsed != FALSE;
	if (priv->collapsed == collapsed)
		return;
	priv->collapsed = collapsed;
	nsv_update_visibility(self);
	g_object_notify_by_pspec(G_OBJECT(self), nsv_props[NSV_PROP_COLLAPSED]);
	dtk_adw_queue_update(GTK_WIDGET(self));
}

gboolean adw_navigation_split_view_get_show_content(AdwNavigationSplitView *self)
{
	g_return_val_if_fail(ADW_IS_NAVIGATION_SPLIT_VIEW(self), FALSE);
	return nsv_priv(self)->show_content;
}

void adw_navigation_split_view_set_show_content(AdwNavigationSplitView *self,
						gboolean show_content)
{
	g_return_if_fail(ADW_IS_NAVIGATION_SPLIT_VIEW(self));
	AdwNavigationSplitViewPrivate *priv = nsv_priv(self);
	show_content = show_content != FALSE;
	if (priv->show_content == show_content)
		return;
	priv->show_content = show_content;
	nsv_update_visibility(self);
	g_object_notify_by_pspec(G_OBJECT(self), nsv_props[NSV_PROP_SHOW_CONTENT]);
	dtk_adw_queue_update(GTK_WIDGET(self));
}

double adw_navigation_split_view_get_min_sidebar_width(AdwNavigationSplitView *self)
{
	g_return_val_if_fail(ADW_IS_NAVIGATION_SPLIT_VIEW(self), 0.0);
	return nsv_priv(self)->min_sidebar_width;
}

void adw_navigation_split_view_set_min_sidebar_width(AdwNavigationSplitView *self,
						     double width)
{
	g_return_if_fail(ADW_IS_NAVIGATION_SPLIT_VIEW(self));
	AdwNavigationSplitViewPrivate *priv = nsv_priv(self);
	if (width < 0.0)
		width = 0.0;
	if (priv->min_sidebar_width == width)
		return;
	priv->min_sidebar_width = width;
	g_object_notify_by_pspec(G_OBJECT(self), nsv_props[NSV_PROP_MIN_SIDEBAR_WIDTH]);
	dtk_adw_queue_update(GTK_WIDGET(self));
}

double adw_navigation_split_view_get_max_sidebar_width(AdwNavigationSplitView *self)
{
	g_return_val_if_fail(ADW_IS_NAVIGATION_SPLIT_VIEW(self), 0.0);
	return nsv_priv(self)->max_sidebar_width;
}

void adw_navigation_split_view_set_max_sidebar_width(AdwNavigationSplitView *self,
						     double width)
{
	g_return_if_fail(ADW_IS_NAVIGATION_SPLIT_VIEW(self));
	AdwNavigationSplitViewPrivate *priv = nsv_priv(self);
	if (width < 0.0)
		width = 0.0;
	if (priv->max_sidebar_width == width)
		return;
	priv->max_sidebar_width = width;
	g_object_notify_by_pspec(G_OBJECT(self), nsv_props[NSV_PROP_MAX_SIDEBAR_WIDTH]);
	dtk_adw_queue_update(GTK_WIDGET(self));
}

double adw_navigation_split_view_get_sidebar_width_fraction(AdwNavigationSplitView *self)
{
	g_return_val_if_fail(ADW_IS_NAVIGATION_SPLIT_VIEW(self), 0.0);
	return nsv_priv(self)->sidebar_width_fraction;
}

void adw_navigation_split_view_set_sidebar_width_fraction(AdwNavigationSplitView *self,
							  double fraction)
{
	g_return_if_fail(ADW_IS_NAVIGATION_SPLIT_VIEW(self));
	AdwNavigationSplitViewPrivate *priv = nsv_priv(self);
	if (fraction < 0.0)
		fraction = 0.0;
	if (fraction > 1.0)
		fraction = 1.0;
	if (priv->sidebar_width_fraction == fraction)
		return;
	priv->sidebar_width_fraction = fraction;
	g_object_notify_by_pspec(G_OBJECT(self), nsv_props[NSV_PROP_SIDEBAR_WIDTH_FRACTION]);
	dtk_adw_queue_update(GTK_WIDGET(self));
}

AdwLengthUnit adw_navigation_split_view_get_sidebar_width_unit(AdwNavigationSplitView *self)
{
	g_return_val_if_fail(ADW_IS_NAVIGATION_SPLIT_VIEW(self), ADW_LENGTH_UNIT_PX);
	return nsv_priv(self)->sidebar_width_unit;
}

void adw_navigation_split_view_set_sidebar_width_unit(AdwNavigationSplitView *self,
						      AdwLengthUnit unit)
{
	g_return_if_fail(ADW_IS_NAVIGATION_SPLIT_VIEW(self));
	if ((int)unit < ADW_LENGTH_UNIT_PX || (int)unit > ADW_LENGTH_UNIT_SP)
		return;
	AdwNavigationSplitViewPrivate *priv = nsv_priv(self);
	if (priv->sidebar_width_unit == unit)
		return;
	priv->sidebar_width_unit = unit;
	g_object_notify_by_pspec(G_OBJECT(self), nsv_props[NSV_PROP_SIDEBAR_WIDTH_UNIT]);
	dtk_adw_queue_update(GTK_WIDGET(self));
}

/* ================================================================== */
/* AdwOverlaySplitView                                                */
/* ================================================================== */

struct _AdwOverlaySplitView {
	GtkWidget parent_instance;
};

typedef struct {
	GtkWidget *sidebar; /* strong ref */
	GtkWidget *content; /* strong ref */
	GtkPackType sidebar_position;
	gboolean collapsed;
	gboolean show_sidebar;
	gboolean pin_sidebar;
	gboolean enable_show_gesture;
	gboolean enable_hide_gesture;
	double min_sidebar_width;
	double max_sidebar_width;
	double sidebar_width_fraction;
	AdwLengthUnit sidebar_width_unit;
} AdwOverlaySplitViewPrivate;

G_DEFINE_FINAL_TYPE_WITH_PRIVATE(AdwOverlaySplitView, adw_overlay_split_view,
				 GTK_TYPE_WIDGET)

enum {
	OSV_PROP_0 = 3800,
	OSV_PROP_SIDEBAR,
	OSV_PROP_CONTENT,
	OSV_PROP_SIDEBAR_POSITION,
	OSV_PROP_COLLAPSED,
	OSV_PROP_SHOW_SIDEBAR,
	OSV_PROP_PIN_SIDEBAR,
	OSV_PROP_ENABLE_SHOW_GESTURE,
	OSV_PROP_ENABLE_HIDE_GESTURE,
	OSV_PROP_MIN_SIDEBAR_WIDTH,
	OSV_PROP_MAX_SIDEBAR_WIDTH,
	OSV_PROP_SIDEBAR_WIDTH_FRACTION,
	OSV_PROP_SIDEBAR_WIDTH_UNIT,
	N_OSV_PROPS
};
static GParamSpec *osv_props[N_OSV_PROPS];

static AdwOverlaySplitViewPrivate *osv_priv(AdwOverlaySplitView *self)
{
	return g_type_instance_get_private((GTypeInstance *)self,
					   ADW_TYPE_OVERLAY_SPLIT_VIEW);
}

static void osv_fix_child_order(AdwOverlaySplitView *self)
{
	AdwOverlaySplitViewPrivate *priv = osv_priv(self);
	if (!priv->content || !priv->sidebar)
		return;
	if (gtk_widget_get_parent(priv->content) == GTK_WIDGET(self) &&
	    gtk_widget_get_parent(priv->sidebar) == GTK_WIDGET(self))
		gtk_widget_insert_after(priv->sidebar, GTK_WIDGET(self), priv->content);
}

static void adw_overlay_split_view_get_property(GObject *object, guint prop_id,
						GValue *value, GParamSpec *pspec)
{
	(void)pspec;
	AdwOverlaySplitView *self = ADW_OVERLAY_SPLIT_VIEW(object);
	AdwOverlaySplitViewPrivate *priv = osv_priv(self);
	switch (prop_id) {
	case OSV_PROP_SIDEBAR:
		g_value_set_object(value, priv->sidebar);
		break;
	case OSV_PROP_CONTENT:
		g_value_set_object(value, priv->content);
		break;
	case OSV_PROP_SIDEBAR_POSITION:
		g_value_set_int(value, (int)priv->sidebar_position);
		break;
	case OSV_PROP_COLLAPSED:
		g_value_set_boolean(value, priv->collapsed);
		break;
	case OSV_PROP_SHOW_SIDEBAR:
		g_value_set_boolean(value, priv->show_sidebar);
		break;
	case OSV_PROP_PIN_SIDEBAR:
		g_value_set_boolean(value, priv->pin_sidebar);
		break;
	case OSV_PROP_ENABLE_SHOW_GESTURE:
		g_value_set_boolean(value, priv->enable_show_gesture);
		break;
	case OSV_PROP_ENABLE_HIDE_GESTURE:
		g_value_set_boolean(value, priv->enable_hide_gesture);
		break;
	case OSV_PROP_MIN_SIDEBAR_WIDTH:
		g_value_set_double(value, priv->min_sidebar_width);
		break;
	case OSV_PROP_MAX_SIDEBAR_WIDTH:
		g_value_set_double(value, priv->max_sidebar_width);
		break;
	case OSV_PROP_SIDEBAR_WIDTH_FRACTION:
		g_value_set_double(value, priv->sidebar_width_fraction);
		break;
	case OSV_PROP_SIDEBAR_WIDTH_UNIT:
		g_value_set_int(value, (int)priv->sidebar_width_unit);
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
		break;
	}
}

static void adw_overlay_split_view_set_property(GObject *object, guint prop_id,
						const GValue *value, GParamSpec *pspec)
{
	(void)pspec;
	AdwOverlaySplitView *self = ADW_OVERLAY_SPLIT_VIEW(object);
	switch (prop_id) {
	case OSV_PROP_SIDEBAR:
		adw_overlay_split_view_set_sidebar(self, g_value_get_object(value));
		break;
	case OSV_PROP_CONTENT:
		adw_overlay_split_view_set_content(self, g_value_get_object(value));
		break;
	case OSV_PROP_SIDEBAR_POSITION:
		adw_overlay_split_view_set_sidebar_position(self, g_value_get_int(value));
		break;
	case OSV_PROP_COLLAPSED:
		adw_overlay_split_view_set_collapsed(self, g_value_get_boolean(value));
		break;
	case OSV_PROP_SHOW_SIDEBAR:
		adw_overlay_split_view_set_show_sidebar(self, g_value_get_boolean(value));
		break;
	case OSV_PROP_PIN_SIDEBAR:
		adw_overlay_split_view_set_pin_sidebar(self, g_value_get_boolean(value));
		break;
	case OSV_PROP_ENABLE_SHOW_GESTURE:
		adw_overlay_split_view_set_enable_show_gesture(self,
							       g_value_get_boolean(value));
		break;
	case OSV_PROP_ENABLE_HIDE_GESTURE:
		adw_overlay_split_view_set_enable_hide_gesture(self,
							       g_value_get_boolean(value));
		break;
	case OSV_PROP_MIN_SIDEBAR_WIDTH:
		adw_overlay_split_view_set_min_sidebar_width(self, g_value_get_double(value));
		break;
	case OSV_PROP_MAX_SIDEBAR_WIDTH:
		adw_overlay_split_view_set_max_sidebar_width(self, g_value_get_double(value));
		break;
	case OSV_PROP_SIDEBAR_WIDTH_FRACTION:
		adw_overlay_split_view_set_sidebar_width_fraction(
			self, g_value_get_double(value));
		break;
	case OSV_PROP_SIDEBAR_WIDTH_UNIT:
		adw_overlay_split_view_set_sidebar_width_unit(self, g_value_get_int(value));
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
		break;
	}
}

static int osv_sidebar_width(AdwOverlaySplitView *self, int total_w)
{
	AdwOverlaySplitViewPrivate *priv = osv_priv(self);
	GtkWidget *widget = GTK_WIDGET(self);
	int min_w = dtk_adw_unit_to_px(priv->sidebar_width_unit, priv->min_sidebar_width,
				       widget);
	int max_w = dtk_adw_unit_to_px(priv->sidebar_width_unit, priv->max_sidebar_width,
				       widget);
	if (max_w < min_w)
		max_w = min_w;
	if (total_w <= 320)
		return total_w;
	int w = (int)llround((double)total_w * priv->sidebar_width_fraction);
	if (w < min_w)
		w = min_w;
	if (w > max_w)
		w = max_w;
	if (w > total_w)
		w = total_w;
	if (w < 0)
		w = 0;
	return w;
}

static void adw_overlay_split_view_measure(GtkWidget *widget, GtkOrientation orientation,
					   int for_size, int *minimum, int *natural,
					   int *minimum_baseline,
					   int *natural_baseline)
{
	AdwOverlaySplitView *self = ADW_OVERLAY_SPLIT_VIEW(widget);
	AdwOverlaySplitViewPrivate *priv = osv_priv(self);
	const DtkCssStyle *css = dtk_widget_get_css_style(widget);
	int pad_h = css->padding_left + css->padding_right;
	int pad_v = css->padding_top + css->padding_bottom;
	int pad = orientation == GTK_ORIENTATION_HORIZONTAL ? pad_h : pad_v;
	int floor = orientation == GTK_ORIENTATION_HORIZONTAL ? css->min_width :
								       css->min_height;
	int child_for = for_size;
	if (for_size >= 0) {
		int use_pad = orientation == GTK_ORIENTATION_VERTICAL ? pad_h : pad;
		child_for = for_size - use_pad;
		if (child_for < 0)
			child_for = 0;
	}
	int cmin = 0, cnat = 0;
	int smin = 0, snat = 0, cmin2 = 0, cnat2 = 0;
	if (priv->content && gtk_widget_should_layout(priv->content))
		gtk_widget_measure(priv->content, orientation, child_for, &cmin2, &cnat2, NULL,
				   NULL);
	if (priv->sidebar && gtk_widget_should_layout(priv->sidebar) && priv->show_sidebar)
		gtk_widget_measure(priv->sidebar, orientation, child_for, &smin, &snat, NULL,
				   NULL);
	if (priv->collapsed) {
		if (priv->content) {
			cmin = cmin2;
			cnat = cnat2;
			if (orientation == GTK_ORIENTATION_VERTICAL) {
				cmin = MAX(cmin, smin);
				cnat = MAX(cnat, snat);
			}
		} else if (priv->sidebar) {
			cmin = smin;
			cnat = snat;
		}
	} else if (priv->sidebar && priv->content && priv->show_sidebar) {
		if (orientation == GTK_ORIENTATION_HORIZONTAL) {
			cmin = smin + cmin2;
			cnat = snat + cnat2;
		} else {
			cmin = MAX(smin, cmin2);
			cnat = MAX(snat, cnat2);
		}
	} else if (priv->content) {
		cmin = cmin2;
		cnat = cnat2;
	} else if (priv->sidebar) {
		cmin = smin;
		cnat = snat;
	}
	int min = cmin + pad;
	int nat = cnat + pad;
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

static void adw_overlay_split_view_size_allocate(GtkWidget *widget, int width, int height,
						 int baseline)
{
	AdwOverlaySplitView *self = ADW_OVERLAY_SPLIT_VIEW(widget);
	AdwOverlaySplitViewPrivate *priv = osv_priv(self);
	const DtkCssStyle *css = dtk_widget_get_css_style(widget);
	int inner_x = css->padding_left;
	int inner_y = css->padding_top;
	int inner_w = width - css->padding_left - css->padding_right;
	int inner_h = height - css->padding_top - css->padding_bottom;
	if (inner_w < 0)
		inner_w = 0;
	if (inner_h < 0)
		inner_h = 0;

	if (priv->collapsed) {
		if (priv->content)
			dtk_widget_layout_child(widget, priv->content, inner_x, inner_y,
						inner_w, inner_h, baseline);
		if (priv->sidebar) {
			if (priv->show_sidebar) {
				int side_w = osv_sidebar_width(self, inner_w);
				int sx = priv->sidebar_position == GTK_PACK_END ?
						 inner_x + inner_w - side_w :
						 inner_x;
				dtk_widget_layout_child(widget, priv->sidebar, sx, inner_y,
							side_w, inner_h, baseline);
			} else {
				dtk_widget_layout_child(widget, priv->sidebar, inner_x,
							inner_y, 0, 0, baseline);
			}
		}
		return;
	}
	if (priv->sidebar && priv->show_sidebar && priv->sidebar) {
		int side_w = osv_sidebar_width(self, inner_w);
		int content_w = inner_w - side_w;
		if (content_w < 0)
			content_w = 0;
		if (priv->content) {
			if (priv->sidebar_position == GTK_PACK_END) {
				dtk_widget_layout_child(widget, priv->content, inner_x,
							inner_y, content_w, inner_h,
							baseline);
				dtk_widget_layout_child(widget, priv->sidebar,
							inner_x + content_w, inner_y,
							side_w, inner_h, baseline);
			} else {
				dtk_widget_layout_child(widget, priv->sidebar, inner_x,
							inner_y, side_w, inner_h,
							baseline);
				dtk_widget_layout_child(widget, priv->content,
							inner_x + side_w, inner_y,
							content_w, inner_h, baseline);
			}
		} else {
			dtk_widget_layout_child(widget, priv->sidebar, inner_x, inner_y,
						inner_w, inner_h, baseline);
		}
	} else {
		if (priv->content)
			dtk_widget_layout_child(widget, priv->content, inner_x, inner_y,
						inner_w, inner_h, baseline);
		if (priv->sidebar)
			dtk_widget_layout_child(widget, priv->sidebar, inner_x, inner_y, 0, 0,
						baseline);
	}
}

static void adw_overlay_split_view_snapshot(GtkWidget *widget, GtkSnapshot *snapshot)
{
	AdwOverlaySplitView *self = ADW_OVERLAY_SPLIT_VIEW(widget);
	AdwOverlaySplitViewPrivate *priv = osv_priv(self);
	dtk_widget_paint_background(widget, snapshot, 0.0f);
	int w = gtk_widget_get_width(widget);
	int h = gtk_widget_get_height(widget);
	/* On very narrow surfaces the collapsed overlay sidebar takes the full
	 * width; avoid painting the covered content underneath it. */
	gboolean cover = priv->collapsed && priv->show_sidebar && priv->sidebar &&
			 w > 0 && w <= 320;
	if (priv->content && !cover)
		gtk_widget_snapshot_child(widget, priv->content, snapshot);
	if (priv->collapsed && priv->show_sidebar && priv->sidebar) {
		if (w > 0 && h > 0 && !cover)
			dtk_wx_draw_rounded(snapshot, 0.0f, 0.0f, (float)w, (float)h, 0.0f,
					    0x59000000u);
	}
	if (priv->sidebar)
		gtk_widget_snapshot_child(widget, priv->sidebar, snapshot);
}

static gboolean adw_overlay_split_view_pointer_press(GtkWidget *widget, double x, double y)
{
	AdwOverlaySplitView *self = ADW_OVERLAY_SPLIT_VIEW(widget);
	AdwOverlaySplitViewPrivate *priv = osv_priv(self);
	if (!priv->collapsed || !priv->show_sidebar || !priv->sidebar)
		return FALSE;
	graphene_rect_t bounds;
	if (gtk_widget_compute_bounds(priv->sidebar, widget, &bounds) &&
	    x >= bounds.origin.x && y >= bounds.origin.y &&
	    x < bounds.origin.x + bounds.size.width &&
	    y < bounds.origin.y + bounds.size.height)
		return FALSE;
	adw_overlay_split_view_set_show_sidebar(self, FALSE);
	return TRUE;
}

static void osv_clear_child(GtkWidget *self_widget, GtkWidget **slot)
{
	if (*slot) {
		if (gtk_widget_get_parent(*slot) == self_widget)
			gtk_widget_unparent(*slot);
		g_clear_object(slot);
	}
}

static void adw_overlay_split_view_dispose(GObject *object)
{
	AdwOverlaySplitView *self = ADW_OVERLAY_SPLIT_VIEW(object);
	AdwOverlaySplitViewPrivate *priv = osv_priv(self);
	osv_clear_child(GTK_WIDGET(self), &priv->sidebar);
	osv_clear_child(GTK_WIDGET(self), &priv->content);
	G_OBJECT_CLASS(adw_overlay_split_view_parent_class)->dispose(object);
}

static void adw_overlay_split_view_class_init(AdwOverlaySplitViewClass *klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS(klass);
	GtkWidgetClass *widget_class = GTK_WIDGET_CLASS(klass);
	object_class->get_property = adw_overlay_split_view_get_property;
	object_class->set_property = adw_overlay_split_view_set_property;
	object_class->dispose = adw_overlay_split_view_dispose;
	widget_class->measure = adw_overlay_split_view_measure;
	widget_class->size_allocate = adw_overlay_split_view_size_allocate;
	widget_class->snapshot = adw_overlay_split_view_snapshot;
	widget_class->pointer_press = adw_overlay_split_view_pointer_press;
	gtk_widget_class_set_css_name(widget_class, "overlaysplitview");

	osv_props[OSV_PROP_SIDEBAR] =
		g_param_spec_object("sidebar", "Sidebar", "Sidebar widget", GTK_TYPE_WIDGET,
				    G_PARAM_READWRITE);
	osv_props[OSV_PROP_CONTENT] =
		g_param_spec_object("content", "Content", "Content widget", GTK_TYPE_WIDGET,
				    G_PARAM_READWRITE);
	osv_props[OSV_PROP_SIDEBAR_POSITION] =
		g_param_spec_int("sidebar-position", "Sidebar position", "Sidebar position",
				 GTK_PACK_START, GTK_PACK_END, GTK_PACK_START,
				 G_PARAM_READWRITE);
	osv_props[OSV_PROP_COLLAPSED] =
		g_param_spec_boolean("collapsed", "Collapsed", "Collapsed", FALSE,
				     G_PARAM_READWRITE);
	osv_props[OSV_PROP_SHOW_SIDEBAR] =
		g_param_spec_boolean("show-sidebar", "Show sidebar", "Show sidebar", TRUE,
				     G_PARAM_READWRITE);
	osv_props[OSV_PROP_PIN_SIDEBAR] =
		g_param_spec_boolean("pin-sidebar", "Pin sidebar", "Pin sidebar", FALSE,
				     G_PARAM_READWRITE);
	osv_props[OSV_PROP_ENABLE_SHOW_GESTURE] =
		g_param_spec_boolean("enable-show-gesture", "Enable show gesture",
				     "Enable show gesture", TRUE, G_PARAM_READWRITE);
	osv_props[OSV_PROP_ENABLE_HIDE_GESTURE] =
		g_param_spec_boolean("enable-hide-gesture", "Enable hide gesture",
				     "Enable hide gesture", TRUE, G_PARAM_READWRITE);
	osv_props[OSV_PROP_MIN_SIDEBAR_WIDTH] =
		g_param_spec_double("min-sidebar-width", "Min sidebar width",
				    "Minimum sidebar width", 0.0, 100000.0, 180.0,
				    G_PARAM_READWRITE);
	osv_props[OSV_PROP_MAX_SIDEBAR_WIDTH] =
		g_param_spec_double("max-sidebar-width", "Max sidebar width",
				    "Maximum sidebar width", 0.0, 100000.0, 280.0,
				    G_PARAM_READWRITE);
	osv_props[OSV_PROP_SIDEBAR_WIDTH_FRACTION] =
		g_param_spec_double("sidebar-width-fraction", "Sidebar width fraction",
				    "Sidebar width fraction", 0.0, 1.0, 0.25,
				    G_PARAM_READWRITE);
	osv_props[OSV_PROP_SIDEBAR_WIDTH_UNIT] =
		g_param_spec_int("sidebar-width-unit", "Sidebar width unit",
				 "Sidebar width unit", ADW_LENGTH_UNIT_PX, ADW_LENGTH_UNIT_SP,
				 ADW_LENGTH_UNIT_PX, G_PARAM_READWRITE);
	g_object_class_install_properties(object_class, N_OSV_PROPS, osv_props);
}

static void adw_overlay_split_view_init(AdwOverlaySplitView *self)
{
	AdwOverlaySplitViewPrivate *priv = osv_priv(self);
	priv->sidebar = NULL;
	priv->content = NULL;
	priv->sidebar_position = GTK_PACK_START;
	priv->collapsed = FALSE;
	priv->show_sidebar = TRUE;
	priv->pin_sidebar = FALSE;
	priv->enable_show_gesture = TRUE;
	priv->enable_hide_gesture = TRUE;
	priv->min_sidebar_width = 180.0;
	priv->max_sidebar_width = 280.0;
	priv->sidebar_width_fraction = 0.25;
	priv->sidebar_width_unit = ADW_LENGTH_UNIT_PX;
}

GtkWidget *adw_overlay_split_view_new(void)
{
	return g_object_new(ADW_TYPE_OVERLAY_SPLIT_VIEW, NULL);
}

GtkWidget *adw_overlay_split_view_get_sidebar(AdwOverlaySplitView *self)
{
	g_return_val_if_fail(ADW_IS_OVERLAY_SPLIT_VIEW(self), NULL);
	return osv_priv(self)->sidebar;
}

void adw_overlay_split_view_set_sidebar(AdwOverlaySplitView *self, GtkWidget *sidebar)
{
	g_return_if_fail(ADW_IS_OVERLAY_SPLIT_VIEW(self));
	g_return_if_fail(!sidebar || GTK_IS_WIDGET(sidebar));
	AdwOverlaySplitViewPrivate *priv = osv_priv(self);
	if (priv->sidebar == sidebar)
		return;
	osv_clear_child(GTK_WIDGET(self), &priv->sidebar);
	if (sidebar) {
		if (gtk_widget_get_parent(sidebar) != NULL) {
			g_warning("adw_overlay_split_view_set_sidebar: widget already has a parent");
			return;
		}
		priv->sidebar = g_object_ref_sink(sidebar);
		gtk_widget_add_css_class(sidebar, "sidebar-pane");
		gtk_widget_set_parent(sidebar, GTK_WIDGET(self));
		osv_fix_child_order(self);
	}
	g_object_notify_by_pspec(G_OBJECT(self), osv_props[OSV_PROP_SIDEBAR]);
	dtk_adw_queue_update(GTK_WIDGET(self));
}

GtkWidget *adw_overlay_split_view_get_content(AdwOverlaySplitView *self)
{
	g_return_val_if_fail(ADW_IS_OVERLAY_SPLIT_VIEW(self), NULL);
	return osv_priv(self)->content;
}

void adw_overlay_split_view_set_content(AdwOverlaySplitView *self, GtkWidget *content)
{
	g_return_if_fail(ADW_IS_OVERLAY_SPLIT_VIEW(self));
	g_return_if_fail(!content || GTK_IS_WIDGET(content));
	AdwOverlaySplitViewPrivate *priv = osv_priv(self);
	if (priv->content == content)
		return;
	osv_clear_child(GTK_WIDGET(self), &priv->content);
	if (content) {
		if (gtk_widget_get_parent(content) != NULL) {
			g_warning("adw_overlay_split_view_set_content: widget already has a parent");
			return;
		}
		priv->content = g_object_ref_sink(content);
		gtk_widget_add_css_class(content, "content-pane");
		gtk_widget_set_parent(content, GTK_WIDGET(self));
		osv_fix_child_order(self);
	}
	g_object_notify_by_pspec(G_OBJECT(self), osv_props[OSV_PROP_CONTENT]);
	dtk_adw_queue_update(GTK_WIDGET(self));
}

gboolean adw_overlay_split_view_get_collapsed(AdwOverlaySplitView *self)
{
	g_return_val_if_fail(ADW_IS_OVERLAY_SPLIT_VIEW(self), FALSE);
	return osv_priv(self)->collapsed;
}

void adw_overlay_split_view_set_collapsed(AdwOverlaySplitView *self, gboolean collapsed)
{
	g_return_if_fail(ADW_IS_OVERLAY_SPLIT_VIEW(self));
	AdwOverlaySplitViewPrivate *priv = osv_priv(self);
	collapsed = collapsed != FALSE;
	if (priv->collapsed == collapsed)
		return;
	priv->collapsed = collapsed;
	if (!priv->pin_sidebar) {
		/* Hide on collapse, show on expand (also notifies show-sidebar). */
		adw_overlay_split_view_set_show_sidebar(self, !collapsed);
	}
	g_object_notify_by_pspec(G_OBJECT(self), osv_props[OSV_PROP_COLLAPSED]);
	dtk_adw_queue_update(GTK_WIDGET(self));
}

GtkPackType adw_overlay_split_view_get_sidebar_position(AdwOverlaySplitView *self)
{
	g_return_val_if_fail(ADW_IS_OVERLAY_SPLIT_VIEW(self), GTK_PACK_START);
	return osv_priv(self)->sidebar_position;
}

void adw_overlay_split_view_set_sidebar_position(AdwOverlaySplitView *self,
						 GtkPackType position)
{
	g_return_if_fail(ADW_IS_OVERLAY_SPLIT_VIEW(self));
	if (position != GTK_PACK_START && position != GTK_PACK_END)
		return;
	AdwOverlaySplitViewPrivate *priv = osv_priv(self);
	if (priv->sidebar_position == position)
		return;
	priv->sidebar_position = position;
	g_object_notify_by_pspec(G_OBJECT(self), osv_props[OSV_PROP_SIDEBAR_POSITION]);
	dtk_adw_queue_update(GTK_WIDGET(self));
}

gboolean adw_overlay_split_view_get_show_sidebar(AdwOverlaySplitView *self)
{
	g_return_val_if_fail(ADW_IS_OVERLAY_SPLIT_VIEW(self), FALSE);
	return osv_priv(self)->show_sidebar;
}

void adw_overlay_split_view_set_show_sidebar(AdwOverlaySplitView *self,
					     gboolean show_sidebar)
{
	g_return_if_fail(ADW_IS_OVERLAY_SPLIT_VIEW(self));
	AdwOverlaySplitViewPrivate *priv = osv_priv(self);
	show_sidebar = show_sidebar != FALSE;
	if (priv->show_sidebar == show_sidebar)
		return;
	priv->show_sidebar = show_sidebar;
	g_object_notify_by_pspec(G_OBJECT(self), osv_props[OSV_PROP_SHOW_SIDEBAR]);
	dtk_adw_queue_update(GTK_WIDGET(self));
}

gboolean adw_overlay_split_view_get_pin_sidebar(AdwOverlaySplitView *self)
{
	g_return_val_if_fail(ADW_IS_OVERLAY_SPLIT_VIEW(self), FALSE);
	return osv_priv(self)->pin_sidebar;
}

void adw_overlay_split_view_set_pin_sidebar(AdwOverlaySplitView *self,
					    gboolean pin_sidebar)
{
	g_return_if_fail(ADW_IS_OVERLAY_SPLIT_VIEW(self));
	AdwOverlaySplitViewPrivate *priv = osv_priv(self);
	pin_sidebar = pin_sidebar != FALSE;
	if (priv->pin_sidebar == pin_sidebar)
		return;
	priv->pin_sidebar = pin_sidebar;
	g_object_notify_by_pspec(G_OBJECT(self), osv_props[OSV_PROP_PIN_SIDEBAR]);
}

gboolean adw_overlay_split_view_get_enable_show_gesture(AdwOverlaySplitView *self)
{
	g_return_val_if_fail(ADW_IS_OVERLAY_SPLIT_VIEW(self), FALSE);
	return osv_priv(self)->enable_show_gesture;
}

void adw_overlay_split_view_set_enable_show_gesture(AdwOverlaySplitView *self,
						    gboolean enable_show_gesture)
{
	g_return_if_fail(ADW_IS_OVERLAY_SPLIT_VIEW(self));
	AdwOverlaySplitViewPrivate *priv = osv_priv(self);
	enable_show_gesture = enable_show_gesture != FALSE;
	if (priv->enable_show_gesture == enable_show_gesture)
		return;
	priv->enable_show_gesture = enable_show_gesture;
	g_object_notify_by_pspec(G_OBJECT(self), osv_props[OSV_PROP_ENABLE_SHOW_GESTURE]);
}

gboolean adw_overlay_split_view_get_enable_hide_gesture(AdwOverlaySplitView *self)
{
	g_return_val_if_fail(ADW_IS_OVERLAY_SPLIT_VIEW(self), FALSE);
	return osv_priv(self)->enable_hide_gesture;
}

void adw_overlay_split_view_set_enable_hide_gesture(AdwOverlaySplitView *self,
						    gboolean enable_hide_gesture)
{
	g_return_if_fail(ADW_IS_OVERLAY_SPLIT_VIEW(self));
	AdwOverlaySplitViewPrivate *priv = osv_priv(self);
	enable_hide_gesture = enable_hide_gesture != FALSE;
	if (priv->enable_hide_gesture == enable_hide_gesture)
		return;
	priv->enable_hide_gesture = enable_hide_gesture;
	g_object_notify_by_pspec(G_OBJECT(self), osv_props[OSV_PROP_ENABLE_HIDE_GESTURE]);
}

double adw_overlay_split_view_get_min_sidebar_width(AdwOverlaySplitView *self)
{
	g_return_val_if_fail(ADW_IS_OVERLAY_SPLIT_VIEW(self), 0.0);
	return osv_priv(self)->min_sidebar_width;
}

void adw_overlay_split_view_set_min_sidebar_width(AdwOverlaySplitView *self,
						  double width)
{
	g_return_if_fail(ADW_IS_OVERLAY_SPLIT_VIEW(self));
	AdwOverlaySplitViewPrivate *priv = osv_priv(self);
	if (width < 0.0)
		width = 0.0;
	if (priv->min_sidebar_width == width)
		return;
	priv->min_sidebar_width = width;
	g_object_notify_by_pspec(G_OBJECT(self), osv_props[OSV_PROP_MIN_SIDEBAR_WIDTH]);
	dtk_adw_queue_update(GTK_WIDGET(self));
}

double adw_overlay_split_view_get_max_sidebar_width(AdwOverlaySplitView *self)
{
	g_return_val_if_fail(ADW_IS_OVERLAY_SPLIT_VIEW(self), 0.0);
	return osv_priv(self)->max_sidebar_width;
}

void adw_overlay_split_view_set_max_sidebar_width(AdwOverlaySplitView *self,
						  double width)
{
	g_return_if_fail(ADW_IS_OVERLAY_SPLIT_VIEW(self));
	AdwOverlaySplitViewPrivate *priv = osv_priv(self);
	if (width < 0.0)
		width = 0.0;
	if (priv->max_sidebar_width == width)
		return;
	priv->max_sidebar_width = width;
	g_object_notify_by_pspec(G_OBJECT(self), osv_props[OSV_PROP_MAX_SIDEBAR_WIDTH]);
	dtk_adw_queue_update(GTK_WIDGET(self));
}

double adw_overlay_split_view_get_sidebar_width_fraction(AdwOverlaySplitView *self)
{
	g_return_val_if_fail(ADW_IS_OVERLAY_SPLIT_VIEW(self), 0.0);
	return osv_priv(self)->sidebar_width_fraction;
}

void adw_overlay_split_view_set_sidebar_width_fraction(AdwOverlaySplitView *self,
						       double fraction)
{
	g_return_if_fail(ADW_IS_OVERLAY_SPLIT_VIEW(self));
	AdwOverlaySplitViewPrivate *priv = osv_priv(self);
	if (fraction < 0.0)
		fraction = 0.0;
	if (fraction > 1.0)
		fraction = 1.0;
	if (priv->sidebar_width_fraction == fraction)
		return;
	priv->sidebar_width_fraction = fraction;
	g_object_notify_by_pspec(G_OBJECT(self), osv_props[OSV_PROP_SIDEBAR_WIDTH_FRACTION]);
	dtk_adw_queue_update(GTK_WIDGET(self));
}

AdwLengthUnit adw_overlay_split_view_get_sidebar_width_unit(AdwOverlaySplitView *self)
{
	g_return_val_if_fail(ADW_IS_OVERLAY_SPLIT_VIEW(self), ADW_LENGTH_UNIT_PX);
	return osv_priv(self)->sidebar_width_unit;
}

void adw_overlay_split_view_set_sidebar_width_unit(AdwOverlaySplitView *self,
						   AdwLengthUnit unit)
{
	g_return_if_fail(ADW_IS_OVERLAY_SPLIT_VIEW(self));
	if ((int)unit < ADW_LENGTH_UNIT_PX || (int)unit > ADW_LENGTH_UNIT_SP)
		return;
	AdwOverlaySplitViewPrivate *priv = osv_priv(self);
	if (priv->sidebar_width_unit == unit)
		return;
	priv->sidebar_width_unit = unit;
	g_object_notify_by_pspec(G_OBJECT(self), osv_props[OSV_PROP_SIDEBAR_WIDTH_UNIT]);
	dtk_adw_queue_update(GTK_WIDGET(self));
}
