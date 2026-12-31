/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* AdwTabView / AdwTabPage / AdwTabBar / AdwTabOverview / AdwTabButton. */
#include "adw-private.h"

/* ------------------------------------------------------------------ */
/* AdwTabPage                                                          */
/* ------------------------------------------------------------------ */
struct _AdwTabPage {
	GObject parent_instance;
	GtkWidget *child; /* owned */
	AdwTabView *parent_view; /* borrowed */
	gboolean selected;
	gboolean pinned;
	char *title;
	char *tooltip;
	GIcon *icon;
	gboolean loading;
	GIcon *indicator_icon;
	char *indicator_tooltip;
	gboolean indicator_activatable;
	gboolean needs_attention;
	char *keyword;
	float thumb_xalign, thumb_yalign;
	gboolean live_thumbnail;
};
G_DEFINE_FINAL_TYPE(AdwTabPage, adw_tab_page, G_TYPE_OBJECT)

enum {
	TP_PROP_0, TP_PROP_CHILD, TP_PROP_PARENT, TP_PROP_SELECTED, TP_PROP_PINNED,
	TP_PROP_TITLE, TP_PROP_TOOLTIP, TP_PROP_ICON, TP_PROP_LOADING,
	TP_PROP_INDICATOR_ICON, TP_PROP_INDICATOR_TOOLTIP, TP_PROP_INDICATOR_ACTIVATABLE,
	TP_PROP_NEEDS_ATTENTION, TP_PROP_KEYWORD, TP_PROP_THUMB_XALIGN,
	TP_PROP_THUMB_YALIGN, TP_PROP_LIVE_THUMBNAIL, TP_N_PROPS
};
static GParamSpec *tp_props[TP_N_PROPS];

static void adw_tab_page_finalize(GObject *object)
{
	AdwTabPage *self = ADW_TAB_PAGE(object);
	if (self->child)
		g_object_unref(self->child);
	g_free(self->title);
	g_free(self->tooltip);
	g_free(self->indicator_tooltip);
	g_free(self->keyword);
	if (self->icon) g_object_unref(self->icon);
	if (self->indicator_icon) g_object_unref(self->indicator_icon);
	G_OBJECT_CLASS(adw_tab_page_parent_class)->finalize(object);
}
static void tp_set(GObject *obj, guint id, const GValue *v, GParamSpec *pspec)
{
	AdwTabPage *self = ADW_TAB_PAGE(obj);
	switch (id) {
	case TP_PROP_CHILD: {
		GtkWidget *w = g_value_get_object(v);
		if (self->child == w) return;
		if (self->child) g_object_unref(self->child);
		self->child = w ? g_object_ref_sink(w) : NULL;
		g_object_notify_by_pspec(obj, pspec);
		break;
	}
	case TP_PROP_TITLE:
		g_free(self->title); self->title = g_value_dup_string(v);
		g_object_notify_by_pspec(obj, pspec); break;
	case TP_PROP_TOOLTIP:
		g_free(self->tooltip); self->tooltip = g_value_dup_string(v);
		g_object_notify_by_pspec(obj, pspec); break;
	case TP_PROP_ICON: {
		GIcon *i = g_value_get_object(v);
		if (i == self->icon) break;
		if (self->icon) g_object_unref(self->icon);
		self->icon = i ? g_object_ref(i) : NULL;
		g_object_notify_by_pspec(obj, pspec); break;
	}
	case TP_PROP_LOADING:
		if (self->loading == g_value_get_boolean(v)) break;
		self->loading = g_value_get_boolean(v);
		g_object_notify_by_pspec(obj, pspec); break;
	case TP_PROP_INDICATOR_ICON: {
		GIcon *i = g_value_get_object(v);
		if (i == self->indicator_icon) break;
		if (self->indicator_icon) g_object_unref(self->indicator_icon);
		self->indicator_icon = i ? g_object_ref(i) : NULL;
		g_object_notify_by_pspec(obj, pspec); break;
	}
	case TP_PROP_INDICATOR_TOOLTIP:
		g_free(self->indicator_tooltip); self->indicator_tooltip = g_value_dup_string(v);
		g_object_notify_by_pspec(obj, pspec); break;
	case TP_PROP_INDICATOR_ACTIVATABLE:
		self->indicator_activatable = g_value_get_boolean(v);
		g_object_notify_by_pspec(obj, pspec); break;
	case TP_PROP_NEEDS_ATTENTION:
		if (self->needs_attention == g_value_get_boolean(v)) break;
		self->needs_attention = g_value_get_boolean(v);
		g_object_notify_by_pspec(obj, pspec); break;
	case TP_PROP_KEYWORD:
		g_free(self->keyword); self->keyword = g_value_dup_string(v);
		g_object_notify_by_pspec(obj, pspec); break;
	case TP_PROP_PINNED:
		self->pinned = g_value_get_boolean(v);
		g_object_notify_by_pspec(obj, pspec); break;
	case TP_PROP_THUMB_XALIGN:
		self->thumb_xalign = (float)g_value_get_double(v);
		g_object_notify_by_pspec(obj, pspec); break;
	case TP_PROP_THUMB_YALIGN:
		self->thumb_yalign = (float)g_value_get_double(v);
		g_object_notify_by_pspec(obj, pspec); break;
	case TP_PROP_LIVE_THUMBNAIL:
		self->live_thumbnail = g_value_get_boolean(v);
		g_object_notify_by_pspec(obj, pspec); break;
	default: break;
	}
}
static void tp_get(GObject *obj, guint id, GValue *v, GParamSpec *pspec)
{
	AdwTabPage *self = ADW_TAB_PAGE(obj);
	switch (id) {
	case TP_PROP_CHILD: g_value_set_object(v, self->child); break;
	case TP_PROP_PARENT: g_value_set_object(v, self->parent_view); break;
	case TP_PROP_SELECTED: g_value_set_boolean(v, self->selected); break;
	case TP_PROP_PINNED: g_value_set_boolean(v, self->pinned); break;
	case TP_PROP_TITLE: g_value_set_string(v, self->title); break;
	case TP_PROP_TOOLTIP: g_value_set_string(v, self->tooltip); break;
	case TP_PROP_ICON: g_value_set_object(v, self->icon); break;
	case TP_PROP_LOADING: g_value_set_boolean(v, self->loading); break;
	case TP_PROP_INDICATOR_ICON: g_value_set_object(v, self->indicator_icon); break;
	case TP_PROP_INDICATOR_TOOLTIP: g_value_set_string(v, self->indicator_tooltip); break;
	case TP_PROP_INDICATOR_ACTIVATABLE: g_value_set_boolean(v, self->indicator_activatable); break;
	case TP_PROP_NEEDS_ATTENTION: g_value_set_boolean(v, self->needs_attention); break;
	case TP_PROP_KEYWORD: g_value_set_string(v, self->keyword); break;
	case TP_PROP_THUMB_XALIGN: g_value_set_double(v, self->thumb_xalign); break;
	case TP_PROP_THUMB_YALIGN: g_value_set_double(v, self->thumb_yalign); break;
	case TP_PROP_LIVE_THUMBNAIL: g_value_set_boolean(v, self->live_thumbnail); break;
	default: break;
	}
	(void)pspec;
}
static void adw_tab_page_class_init(AdwTabPageClass *klass)
{
	GObjectClass *oc = G_OBJECT_CLASS(klass);
	oc->finalize = adw_tab_page_finalize;
	oc->set_property = tp_set;
	oc->get_property = tp_get;
	tp_props[TP_PROP_CHILD] = g_param_spec_object("child", NULL, NULL, GTK_TYPE_WIDGET, G_PARAM_READWRITE | G_PARAM_EXPLICIT_NOTIFY);
	tp_props[TP_PROP_PARENT] = g_param_spec_object("parent", NULL, NULL, ADW_TYPE_TAB_VIEW, G_PARAM_READABLE);
	tp_props[TP_PROP_SELECTED] = g_param_spec_boolean("selected", NULL, NULL, FALSE, G_PARAM_READABLE);
	tp_props[TP_PROP_PINNED] = g_param_spec_boolean("pinned", NULL, NULL, FALSE, G_PARAM_READWRITE | G_PARAM_EXPLICIT_NOTIFY);
	tp_props[TP_PROP_TITLE] = g_param_spec_string("title", NULL, NULL, NULL, G_PARAM_READWRITE | G_PARAM_EXPLICIT_NOTIFY);
	tp_props[TP_PROP_TOOLTIP] = g_param_spec_string("tooltip", NULL, NULL, NULL, G_PARAM_READWRITE | G_PARAM_EXPLICIT_NOTIFY);
	tp_props[TP_PROP_ICON] = g_param_spec_object("icon", NULL, NULL, G_TYPE_ICON, G_PARAM_READWRITE | G_PARAM_EXPLICIT_NOTIFY);
	tp_props[TP_PROP_LOADING] = g_param_spec_boolean("loading", NULL, NULL, FALSE, G_PARAM_READWRITE | G_PARAM_EXPLICIT_NOTIFY);
	tp_props[TP_PROP_INDICATOR_ICON] = g_param_spec_object("indicator-icon", NULL, NULL, G_TYPE_ICON, G_PARAM_READWRITE | G_PARAM_EXPLICIT_NOTIFY);
	tp_props[TP_PROP_INDICATOR_TOOLTIP] = g_param_spec_string("indicator-tooltip", NULL, NULL, NULL, G_PARAM_READWRITE | G_PARAM_EXPLICIT_NOTIFY);
	tp_props[TP_PROP_INDICATOR_ACTIVATABLE] = g_param_spec_boolean("indicator-activatable", NULL, NULL, FALSE, G_PARAM_READWRITE | G_PARAM_EXPLICIT_NOTIFY);
	tp_props[TP_PROP_NEEDS_ATTENTION] = g_param_spec_boolean("needs-attention", NULL, NULL, FALSE, G_PARAM_READWRITE | G_PARAM_EXPLICIT_NOTIFY);
	tp_props[TP_PROP_KEYWORD] = g_param_spec_string("keyword", NULL, NULL, NULL, G_PARAM_READWRITE | G_PARAM_EXPLICIT_NOTIFY);
	tp_props[TP_PROP_THUMB_XALIGN] = g_param_spec_double("thumbnail-xalign", NULL, NULL, 0.0, 1.0, 0.0, G_PARAM_READWRITE | G_PARAM_EXPLICIT_NOTIFY);
	tp_props[TP_PROP_THUMB_YALIGN] = g_param_spec_double("thumbnail-yalign", NULL, NULL, 0.0, 1.0, 0.0, G_PARAM_READWRITE | G_PARAM_EXPLICIT_NOTIFY);
	tp_props[TP_PROP_LIVE_THUMBNAIL] = g_param_spec_boolean("live-thumbnail", NULL, NULL, FALSE, G_PARAM_READWRITE | G_PARAM_EXPLICIT_NOTIFY);
	g_object_class_install_properties(oc, TP_N_PROPS, tp_props);
}
static void adw_tab_page_init(AdwTabPage *self)
{
	self->child = NULL;
	self->title = g_strdup("");
	self->tooltip = NULL;
	self->keyword = NULL;
	self->indicator_tooltip = NULL;
}
GtkWidget *adw_tab_page_get_child(AdwTabPage *self) { return self ? self->child : NULL; }
AdwTabView *adw_tab_page_get_parent(AdwTabPage *self) { return self ? self->parent_view : NULL; }
gboolean adw_tab_page_get_selected(AdwTabPage *self) { return self ? self->selected : FALSE; }
gboolean adw_tab_page_get_pinned(AdwTabPage *self) { return self ? self->pinned : FALSE; }
const char *adw_tab_page_get_title(AdwTabPage *self) { return self ? self->title : NULL; }
void adw_tab_page_set_title(AdwTabPage *self, const char *title) { if (self) g_object_set(self, "title", title, NULL); }
const char *adw_tab_page_get_tooltip(AdwTabPage *self) { return self ? self->tooltip : NULL; }
void adw_tab_page_set_tooltip(AdwTabPage *self, const char *tooltip) { if (self) g_object_set(self, "tooltip", tooltip, NULL); }
GIcon *adw_tab_page_get_icon(AdwTabPage *self) { return self ? self->icon : NULL; }
void adw_tab_page_set_icon(AdwTabPage *self, GIcon *icon) { if (self) g_object_set(self, "icon", icon, NULL); }
gboolean adw_tab_page_get_loading(AdwTabPage *self) { return self ? self->loading : FALSE; }
void adw_tab_page_set_loading(AdwTabPage *self, gboolean loading) { if (self) g_object_set(self, "loading", loading, NULL); }
GIcon *adw_tab_page_get_indicator_icon(AdwTabPage *self) { return self ? self->indicator_icon : NULL; }
void adw_tab_page_set_indicator_icon(AdwTabPage *self, GIcon *icon) { if (self) g_object_set(self, "indicator-icon", icon, NULL); }
const char *adw_tab_page_get_indicator_tooltip(AdwTabPage *self) { return self ? self->indicator_tooltip : NULL; }
void adw_tab_page_set_indicator_tooltip(AdwTabPage *self, const char *tooltip) { if (self) g_object_set(self, "indicator-tooltip", tooltip, NULL); }
gboolean adw_tab_page_get_indicator_activatable(AdwTabPage *self) { return self ? self->indicator_activatable : FALSE; }
void adw_tab_page_set_indicator_activatable(AdwTabPage *self, gboolean a) { if (self) g_object_set(self, "indicator-activatable", a, NULL); }
gboolean adw_tab_page_get_needs_attention(AdwTabPage *self) { return self ? self->needs_attention : FALSE; }
void adw_tab_page_set_needs_attention(AdwTabPage *self, gboolean n) { if (self) g_object_set(self, "needs-attention", n, NULL); }
const char *adw_tab_page_get_keyword(AdwTabPage *self) { return self ? self->keyword : NULL; }
void adw_tab_page_set_keyword(AdwTabPage *self, const char *keyword) { if (self) g_object_set(self, "keyword", keyword, NULL); }
float adw_tab_page_get_thumbnail_xalign(AdwTabPage *self) { return self ? self->thumb_xalign : 0.0f; }
void adw_tab_page_set_thumbnail_xalign(AdwTabPage *self, float x) { if (self) g_object_set(self, "thumbnail-xalign", (double)x, NULL); }
float adw_tab_page_get_thumbnail_yalign(AdwTabPage *self) { return self ? self->thumb_yalign : 0.0f; }
void adw_tab_page_set_thumbnail_yalign(AdwTabPage *self, float y) { if (self) g_object_set(self, "thumbnail-yalign", (double)y, NULL); }
gboolean adw_tab_page_get_live_thumbnail(AdwTabPage *self) { return self ? self->live_thumbnail : FALSE; }
void adw_tab_page_set_live_thumbnail(AdwTabPage *self, gboolean live) { if (self) g_object_set(self, "live-thumbnail", live, NULL); }

/* ------------------------------------------------------------------ */
/* AdwTabView                                                          */
/* ------------------------------------------------------------------ */
typedef struct {
	GPtrArray *pages; /* owned refs to AdwTabPage */
	AdwTabPage *selected; /* borrowed from pages */
	GIcon *default_icon;
	GMenuModel *menu_model;
	AdwTabViewShortcuts shortcuts;
	gboolean transferring;
	GtkWidget *shown_child; /* borrowed from selected page; parented to self */
} AdwTabViewPrivate;
struct _AdwTabView { GtkWidget parent_instance; };
G_DEFINE_FINAL_TYPE_WITH_PRIVATE(AdwTabView, adw_tab_view, GTK_TYPE_WIDGET)
#define TV_PRIV(self) ((AdwTabViewPrivate *)g_type_instance_get_private((GTypeInstance *)(self), ADW_TYPE_TAB_VIEW))

enum {
	TV_PROP_0, TV_PROP_N_PAGES, TV_PROP_N_PINNED_PAGES, TV_PROP_IS_TRANSFERRING_PAGE,
	TV_PROP_SELECTED_PAGE, TV_PROP_DEFAULT_ICON, TV_PROP_MENU_MODEL, TV_PROP_SHORTCUTS, TV_N_PROPS
};
static GParamSpec *tv_props[TV_N_PROPS];
enum { TV_SIG_PAGE_ATTACHED, TV_SIG_PAGE_DETACHED, TV_SIG_CREATE_WINDOW, TV_SIG_CLOSE_PAGE,
       TV_SIG_SETUP_MENU, TV_N_SIGS };
static guint tv_signals[TV_N_SIGS];

static void tv_update_child(AdwTabView *self)
{
	AdwTabViewPrivate *priv = TV_PRIV(self);
	GtkWidget *want = priv->selected ? priv->selected->child : NULL;
	if (priv->shown_child && priv->shown_child != want) {
		GtkWidget *old = priv->shown_child;
		priv->shown_child = NULL;
		if (gtk_widget_get_parent(old) == GTK_WIDGET(self))
			gtk_widget_unparent(old);
	}
	priv->shown_child = want;
	if (want && gtk_widget_get_parent(want) != GTK_WIDGET(self))
		gtk_widget_set_parent(want, GTK_WIDGET(self));
	gtk_widget_queue_resize(GTK_WIDGET(self));
	gtk_widget_queue_draw(GTK_WIDGET(self));
}
static void tv_set_selected_internal(AdwTabView *self, AdwTabPage *page)
{
	AdwTabViewPrivate *priv = TV_PRIV(self);
	if (priv->selected == page)
		return;
	if (priv->selected) {
		priv->selected->selected = FALSE;
		g_object_notify(G_OBJECT(priv->selected), "selected");
	}
	priv->selected = page;
	if (page) {
		page->selected = TRUE;
		g_object_notify(G_OBJECT(page), "selected");
	}
	tv_update_child(self);
	if (tv_props[TV_PROP_SELECTED_PAGE])
		g_object_notify_by_pspec(G_OBJECT(self), tv_props[TV_PROP_SELECTED_PAGE]);
}
static void tv_measure(GtkWidget *widget, GtkOrientation orientation, int for_size,
		       int *minimum, int *natural, int *min_b, int *nat_b)
{
	AdwTabView *self = ADW_TAB_VIEW(widget);
	AdwTabViewPrivate *priv = TV_PRIV(self);
	GtkWidget *child = priv->selected ? priv->selected->child : NULL;
	if (child && gtk_widget_get_visible(child)) {
		gtk_widget_measure(child, orientation, for_size, minimum, natural, min_b, nat_b);
		return;
	}
	*minimum = 1; *natural = 1;
	if (min_b) *min_b = -1;
	if (nat_b) *nat_b = -1;
}
static void tv_size_allocate(GtkWidget *widget, int width, int height, int baseline)
{
	AdwTabView *self = ADW_TAB_VIEW(widget);
	AdwTabViewPrivate *priv = TV_PRIV(self);
	GtkWidget *child = priv->selected ? priv->selected->child : NULL;
	if (child && gtk_widget_get_visible(child)) {
		GtkAllocation a = { 0, 0, width, height };
		gtk_widget_size_allocate(child, &a, baseline);
	}
}
static void tv_snapshot(GtkWidget *widget, GtkSnapshot *snapshot)
{
	AdwTabView *self = ADW_TAB_VIEW(widget);
	AdwTabViewPrivate *priv = TV_PRIV(self);
	GtkWidget *child = priv->selected ? priv->selected->child : NULL;
	if (child && gtk_widget_get_visible(child))
		gtk_widget_snapshot_child(widget, child, snapshot);
}
static void tv_dispose(GObject *object)
{
	AdwTabView *self = ADW_TAB_VIEW(object);
	AdwTabViewPrivate *priv = TV_PRIV(self);
	if (priv->shown_child && gtk_widget_get_parent(priv->shown_child) == GTK_WIDGET(self))
		gtk_widget_unparent(priv->shown_child);
	priv->shown_child = NULL;
	for (guint i = 0; i < priv->pages->len; i++) {
		AdwTabPage *page = g_ptr_array_index(priv->pages, i);
		page->parent_view = NULL;
	}
	g_clear_pointer(&priv->pages, g_ptr_array_unref);
	priv->selected = NULL;
	G_OBJECT_CLASS(adw_tab_view_parent_class)->dispose(object);
}
static void tv_finalize(GObject *object)
{
	AdwTabView *self = ADW_TAB_VIEW(object);
	AdwTabViewPrivate *priv = TV_PRIV(self);
	if (priv->default_icon) g_object_unref(priv->default_icon);
	if (priv->menu_model) g_object_unref(priv->menu_model);
	G_OBJECT_CLASS(adw_tab_view_parent_class)->finalize(object);
}
static void tv_set_prop(GObject *obj, guint id, const GValue *v, GParamSpec *pspec)
{
	AdwTabView *self = ADW_TAB_VIEW(obj);
	AdwTabViewPrivate *priv = TV_PRIV(self);
	switch (id) {
	case TV_PROP_SELECTED_PAGE:
		adw_tab_view_set_selected_page(self, g_value_get_object(v)); break;
	case TV_PROP_DEFAULT_ICON: {
		GIcon *i = g_value_get_object(v);
		if (i == priv->default_icon) break;
		if (priv->default_icon) g_object_unref(priv->default_icon);
		priv->default_icon = i ? g_object_ref(i) : NULL;
		g_object_notify_by_pspec(obj, pspec); break;
	}
	case TV_PROP_MENU_MODEL: {
		GMenuModel *m = g_value_get_object(v);
		if (m == priv->menu_model) break;
		if (priv->menu_model) g_object_unref(priv->menu_model);
		priv->menu_model = m ? g_object_ref(m) : NULL;
		g_object_notify_by_pspec(obj, pspec); break;
	}
	case TV_PROP_SHORTCUTS:
		priv->shortcuts = (AdwTabViewShortcuts)g_value_get_uint(v);
		g_object_notify_by_pspec(obj, pspec); break;
	default: break;
	}
}
static void tv_get_prop(GObject *obj, guint id, GValue *v, GParamSpec *pspec)
{
	AdwTabView *self = ADW_TAB_VIEW(obj);
	AdwTabViewPrivate *priv = TV_PRIV(self);
	switch (id) {
	case TV_PROP_N_PAGES: g_value_set_int(v, (int)priv->pages->len); break;
	case TV_PROP_N_PINNED_PAGES: {
		int n = 0;
		for (guint i = 0; i < priv->pages->len; i++)
			if (((AdwTabPage *)g_ptr_array_index(priv->pages, i))->pinned) n++;
		g_value_set_int(v, n); break;
	}
	case TV_PROP_IS_TRANSFERRING_PAGE: g_value_set_boolean(v, priv->transferring); break;
	case TV_PROP_SELECTED_PAGE: g_value_set_object(v, priv->selected); break;
	case TV_PROP_DEFAULT_ICON: g_value_set_object(v, priv->default_icon); break;
	case TV_PROP_MENU_MODEL: g_value_set_object(v, priv->menu_model); break;
	case TV_PROP_SHORTCUTS: g_value_set_uint(v, (guint)priv->shortcuts); break;
	default: break;
	}
	(void)pspec;
}
static void adw_tab_view_class_init(AdwTabViewClass *klass)
{
	GObjectClass *oc = G_OBJECT_CLASS(klass);
	GtkWidgetClass *wc = GTK_WIDGET_CLASS(klass);
	oc->dispose = tv_dispose;
	oc->finalize = tv_finalize;
	oc->set_property = tv_set_prop;
	oc->get_property = tv_get_prop;
	wc->measure = tv_measure;
	wc->size_allocate = tv_size_allocate;
	wc->snapshot = tv_snapshot;
	gtk_widget_class_set_css_name(wc, "tabview");
	tv_props[TV_PROP_N_PAGES] = g_param_spec_int("n-pages", NULL, NULL, 0, G_MAXINT, 0, G_PARAM_READABLE);
	tv_props[TV_PROP_N_PINNED_PAGES] = g_param_spec_int("n-pinned-pages", NULL, NULL, 0, G_MAXINT, 0, G_PARAM_READABLE);
	tv_props[TV_PROP_IS_TRANSFERRING_PAGE] = g_param_spec_boolean("is-transferring-page", NULL, NULL, FALSE, G_PARAM_READABLE);
	tv_props[TV_PROP_SELECTED_PAGE] = g_param_spec_object("selected-page", NULL, NULL, ADW_TYPE_TAB_PAGE, G_PARAM_READWRITE | G_PARAM_EXPLICIT_NOTIFY);
	tv_props[TV_PROP_DEFAULT_ICON] = g_param_spec_object("default-icon", NULL, NULL, G_TYPE_ICON, G_PARAM_READWRITE | G_PARAM_EXPLICIT_NOTIFY);
	tv_props[TV_PROP_MENU_MODEL] = g_param_spec_object("menu-model", NULL, NULL, G_TYPE_MENU_MODEL, G_PARAM_READWRITE | G_PARAM_EXPLICIT_NOTIFY);
	tv_props[TV_PROP_SHORTCUTS] = g_param_spec_uint("shortcuts", NULL, NULL, 0, G_MAXUINT, 0xffff, G_PARAM_READWRITE | G_PARAM_EXPLICIT_NOTIFY);
	g_object_class_install_properties(oc, TV_N_PROPS, tv_props);
	tv_signals[TV_SIG_PAGE_ATTACHED] = g_signal_new("page-attached", ADW_TYPE_TAB_VIEW, G_SIGNAL_RUN_LAST, 0, NULL, NULL, NULL, G_TYPE_NONE, 2, ADW_TYPE_TAB_PAGE, G_TYPE_INT);
	tv_signals[TV_SIG_PAGE_DETACHED] = g_signal_new("page-detached", ADW_TYPE_TAB_VIEW, G_SIGNAL_RUN_LAST, 0, NULL, NULL, NULL, G_TYPE_NONE, 2, ADW_TYPE_TAB_PAGE, G_TYPE_INT);
	tv_signals[TV_SIG_CREATE_WINDOW] = g_signal_new("create-window", ADW_TYPE_TAB_VIEW, G_SIGNAL_RUN_LAST, 0, NULL, NULL, NULL, ADW_TYPE_TAB_VIEW, 0);
	tv_signals[TV_SIG_CLOSE_PAGE] = g_signal_new("close-page", ADW_TYPE_TAB_VIEW, G_SIGNAL_RUN_LAST, 0, NULL, NULL, NULL, G_TYPE_BOOLEAN, 1, ADW_TYPE_TAB_PAGE);
	tv_signals[TV_SIG_SETUP_MENU] = g_signal_new("setup-menu", ADW_TYPE_TAB_VIEW, G_SIGNAL_RUN_LAST, 0, NULL, NULL, NULL, G_TYPE_NONE, 1, ADW_TYPE_TAB_PAGE);
}
static void adw_tab_view_init(AdwTabView *self)
{
	AdwTabViewPrivate *priv = TV_PRIV(self);
	priv->pages = g_ptr_array_new_with_free_func(g_object_unref);
	priv->selected = NULL;
	priv->shortcuts = ADW_TAB_VIEW_SHORTCUT_ALL_SHORTCUTS;
}
AdwTabView *adw_tab_view_new(void) { return g_object_new(ADW_TYPE_TAB_VIEW, NULL); }
int adw_tab_view_get_n_pages(AdwTabView *self) { g_return_val_if_fail(ADW_IS_TAB_VIEW(self), 0); return (int)TV_PRIV(self)->pages->len; }
int adw_tab_view_get_n_pinned_pages(AdwTabView *self)
{
	int n = 0;
	g_return_val_if_fail(ADW_IS_TAB_VIEW(self), 0);
	AdwTabViewPrivate *priv = TV_PRIV(self);
	for (guint i = 0; i < priv->pages->len; i++)
		if (((AdwTabPage *)g_ptr_array_index(priv->pages, i))->pinned) n++;
	return n;
}
gboolean adw_tab_view_get_is_transferring_page(AdwTabView *self) { return self ? TV_PRIV(self)->transferring : FALSE; }
AdwTabPage *adw_tab_view_get_selected_page(AdwTabView *self) { return self ? TV_PRIV(self)->selected : NULL; }
void adw_tab_view_set_selected_page(AdwTabView *self, AdwTabPage *page)
{
	g_return_if_fail(ADW_IS_TAB_VIEW(self));
	if (page && page->parent_view != self) return;
	tv_set_selected_internal(self, page);
}
gboolean adw_tab_view_select_next_page(AdwTabView *self)
{
	AdwTabViewPrivate *priv = TV_PRIV(self);
	if (!priv->selected || priv->pages->len < 2) return FALSE;
	for (guint i = 0; i < priv->pages->len; i++)
		if (g_ptr_array_index(priv->pages, i) == priv->selected) {
			AdwTabPage *next = g_ptr_array_index(priv->pages, (i + 1) % priv->pages->len);
			tv_set_selected_internal(self, next); return TRUE;
		}
	return FALSE;
}
gboolean adw_tab_view_select_previous_page(AdwTabView *self)
{
	AdwTabViewPrivate *priv = TV_PRIV(self);
	if (!priv->selected || priv->pages->len < 2) return FALSE;
	for (guint i = 0; i < priv->pages->len; i++)
		if (g_ptr_array_index(priv->pages, i) == priv->selected) {
			AdwTabPage *prev = g_ptr_array_index(priv->pages, (i + priv->pages->len - 1) % priv->pages->len);
			tv_set_selected_internal(self, prev); return TRUE;
		}
	return FALSE;
}
GIcon *adw_tab_view_get_default_icon(AdwTabView *self) { return self ? TV_PRIV(self)->default_icon : NULL; }
void adw_tab_view_set_default_icon(AdwTabView *self, GIcon *icon) { if (self) g_object_set(self, "default-icon", icon, NULL); }
GMenuModel *adw_tab_view_get_menu_model(AdwTabView *self) { return self ? TV_PRIV(self)->menu_model : NULL; }
void adw_tab_view_set_menu_model(AdwTabView *self, GMenuModel *model) { if (self) g_object_set(self, "menu-model", model, NULL); }
AdwTabViewShortcuts adw_tab_view_get_shortcuts(AdwTabView *self) { return self ? TV_PRIV(self)->shortcuts : 0; }
void adw_tab_view_set_shortcuts(AdwTabView *self, AdwTabViewShortcuts s) { if (self) TV_PRIV(self)->shortcuts = s; }
void adw_tab_view_add_shortcuts(AdwTabView *self, AdwTabViewShortcuts s) { if (self) TV_PRIV(self)->shortcuts |= s; }
void adw_tab_view_remove_shortcuts(AdwTabView *self, AdwTabViewShortcuts s) { if (self) TV_PRIV(self)->shortcuts &= ~s; }
void adw_tab_view_set_page_pinned(AdwTabView *self, AdwTabPage *page, gboolean pinned)
{
	(void)self;
	if (page) g_object_set(page, "pinned", pinned, NULL);
}
AdwTabPage *adw_tab_view_get_page(AdwTabView *self, GtkWidget *child)
{
	AdwTabViewPrivate *priv;
	g_return_val_if_fail(ADW_IS_TAB_VIEW(self), NULL);
	priv = TV_PRIV(self);
	for (guint i = 0; i < priv->pages->len; i++) {
		AdwTabPage *p = g_ptr_array_index(priv->pages, i);
		if (p->child == child) return p;
	}
	return NULL;
}
AdwTabPage *adw_tab_view_get_nth_page(AdwTabView *self, int position)
{
	AdwTabViewPrivate *priv;
	g_return_val_if_fail(ADW_IS_TAB_VIEW(self), NULL);
	priv = TV_PRIV(self);
	if (position < 0 || (guint)position >= priv->pages->len) return NULL;
	return g_ptr_array_index(priv->pages, position);
}
int adw_tab_view_get_page_position(AdwTabView *self, AdwTabPage *page)
{
	AdwTabViewPrivate *priv;
	g_return_val_if_fail(ADW_IS_TAB_VIEW(self), -1);
	priv = TV_PRIV(self);
	for (guint i = 0; i < priv->pages->len; i++)
		if (g_ptr_array_index(priv->pages, i) == page) return (int)i;
	return -1;
}
static AdwTabPage *tv_insert_page(AdwTabView *self, GtkWidget *child, int position, gboolean pinned)
{
	AdwTabViewPrivate *priv;
	g_return_val_if_fail(ADW_IS_TAB_VIEW(self), NULL);
	g_return_val_if_fail(GTK_IS_WIDGET(child), NULL);
	priv = TV_PRIV(self);
	AdwTabPage *page = g_object_new(ADW_TYPE_TAB_PAGE, "child", child, NULL);
	if (pinned) page->pinned = TRUE;
	page->parent_view = self;
	if (position < 0 || (guint)position > priv->pages->len)
		position = (int)priv->pages->len;
	g_ptr_array_insert(priv->pages, position, g_object_ref(page));
	g_object_unref(page); /* array owns ref; page variable borrowed? we return pointer in array */
	page = g_ptr_array_index(priv->pages, position);
	if (tv_props[TV_PROP_N_PAGES]) g_object_notify_by_pspec(G_OBJECT(self), tv_props[TV_PROP_N_PAGES]);
	if (pinned && tv_props[TV_PROP_N_PINNED_PAGES]) g_object_notify_by_pspec(G_OBJECT(self), tv_props[TV_PROP_N_PINNED_PAGES]);
	if (!priv->selected)
		tv_set_selected_internal(self, page);
	g_signal_emit(self, tv_signals[TV_SIG_PAGE_ATTACHED], 0, page, position);
	return page;
}
AdwTabPage *adw_tab_view_add_page(AdwTabView *self, GtkWidget *child, AdwTabPage *parent)
{
	(void)parent;
	return tv_insert_page(self, child, -1, FALSE);
}
AdwTabPage *adw_tab_view_insert(AdwTabView *self, GtkWidget *child, int position) { return tv_insert_page(self, child, position, FALSE); }
AdwTabPage *adw_tab_view_prepend(AdwTabView *self, GtkWidget *child) { return tv_insert_page(self, child, 0, FALSE); }
AdwTabPage *adw_tab_view_append(AdwTabView *self, GtkWidget *child) { return tv_insert_page(self, child, -1, FALSE); }
AdwTabPage *adw_tab_view_insert_pinned(AdwTabView *self, GtkWidget *child, int position) { return tv_insert_page(self, child, position, TRUE); }
AdwTabPage *adw_tab_view_prepend_pinned(AdwTabView *self, GtkWidget *child) { return tv_insert_page(self, child, 0, TRUE); }
AdwTabPage *adw_tab_view_append_pinned(AdwTabView *self, GtkWidget *child) { return tv_insert_page(self, child, -1, TRUE); }
static void tv_remove_page(AdwTabView *self, AdwTabPage *page)
{
	AdwTabViewPrivate *priv = TV_PRIV(self);
	int pos = adw_tab_view_get_page_position(self, page);
	if (pos < 0) return;
	if (priv->selected == page) {
		AdwTabPage *next = NULL;
		if (priv->pages->len > 1)
			next = g_ptr_array_index(priv->pages, ((guint)pos + 1 < priv->pages->len) ? (guint)pos + 1 : (guint)pos - 1);
		tv_set_selected_internal(self, next && next != page ? next : NULL);
	}
	g_object_ref(page);
	g_ptr_array_remove_index(priv->pages, pos);
	page->parent_view = NULL;
	if (page->child && gtk_widget_get_parent(page->child) == GTK_WIDGET(self))
		gtk_widget_unparent(page->child);
	if (tv_props[TV_PROP_N_PAGES]) g_object_notify_by_pspec(G_OBJECT(self), tv_props[TV_PROP_N_PAGES]);
	g_signal_emit(self, tv_signals[TV_SIG_PAGE_DETACHED], 0, page, pos);
	g_object_unref(page);
}
void adw_tab_view_close_page(AdwTabView *self, AdwTabPage *page)
{
	gboolean stop = FALSE;
	g_return_if_fail(ADW_IS_TAB_VIEW(self));
	if (!page) return;
	g_signal_emit(self, tv_signals[TV_SIG_CLOSE_PAGE], 0, page, &stop);
	if (!stop)
		tv_remove_page(self, page);
}
void adw_tab_view_close_page_finish(AdwTabView *self, AdwTabPage *page, gboolean close)
{
	g_return_if_fail(ADW_IS_TAB_VIEW(self));
	g_return_if_fail(page != NULL);
	if (close) {
		if (adw_tab_view_get_page_position(self, page) >= 0)
			tv_remove_page(self, page);
	} else {
		g_signal_emit(self, tv_signals[TV_SIG_SETUP_MENU], 0, page);
	}
}
void adw_tab_view_close_other_pages(AdwTabView *self, AdwTabPage *page)
{
	AdwTabViewPrivate *priv = TV_PRIV(self);
	for (guint i = priv->pages->len; i > 0; i--) {
		AdwTabPage *p = g_ptr_array_index(priv->pages, i - 1);
		if (p != page) adw_tab_view_close_page(self, p);
	}
}
void adw_tab_view_close_pages_before(AdwTabView *self, AdwTabPage *page)
{
	int pos = adw_tab_view_get_page_position(self, page);
	for (int i = pos - 1; i >= 0; i--)
		adw_tab_view_close_page(self, adw_tab_view_get_nth_page(self, i));
}
void adw_tab_view_close_pages_after(AdwTabView *self, AdwTabPage *page)
{
	int pos = adw_tab_view_get_page_position(self, page);
	for (int i = adw_tab_view_get_n_pages(self) - 1; i > pos; i--)
		adw_tab_view_close_page(self, adw_tab_view_get_nth_page(self, i));
}
gboolean adw_tab_view_reorder_page(AdwTabView *self, AdwTabPage *page, int position)
{
	AdwTabViewPrivate *priv;
	int old;
	g_return_val_if_fail(ADW_IS_TAB_VIEW(self), FALSE);
	priv = TV_PRIV(self);
	old = adw_tab_view_get_page_position(self, page);
	if (old < 0) return FALSE;
	if (position < 0) position = (int)priv->pages->len - 1;
	if (position >= (int)priv->pages->len) position = (int)priv->pages->len - 1;
	if (old == position) return FALSE;
	/* array holds one ref per page: keep the page alive while moving */
	gpointer p = g_object_ref(g_ptr_array_index(priv->pages, old));
	g_ptr_array_remove_index(priv->pages, old);
	g_ptr_array_insert(priv->pages, position, p);
	gtk_widget_queue_draw(GTK_WIDGET(self));
	return TRUE;
}
gboolean adw_tab_view_reorder_backward(AdwTabView *self, AdwTabPage *page)
{
	int pos = adw_tab_view_get_page_position(self, page);
	return pos > 0 && adw_tab_view_reorder_page(self, page, pos - 1);
}
gboolean adw_tab_view_reorder_forward(AdwTabView *self, AdwTabPage *page)
{
	int pos = adw_tab_view_get_page_position(self, page);
	return pos >= 0 && pos + 1 < adw_tab_view_get_n_pages(self) &&
	       adw_tab_view_reorder_page(self, page, pos + 1);
}
gboolean adw_tab_view_reorder_first(AdwTabView *self, AdwTabPage *page) { return adw_tab_view_reorder_page(self, page, 0); }
gboolean adw_tab_view_reorder_last(AdwTabView *self, AdwTabPage *page) { return adw_tab_view_reorder_page(self, page, -1); }
void adw_tab_view_transfer_page(AdwTabView *self, AdwTabPage *page, AdwTabView *other_view, int position)
{
	AdwTabViewPrivate *priv, *other;
	int pos;
	g_return_if_fail(ADW_IS_TAB_VIEW(self) && ADW_IS_TAB_VIEW(other_view) && page != NULL);
	if (self == other_view) {
		adw_tab_view_reorder_page(self, page, position);
		return;
	}
	priv = TV_PRIV(self);
	other = TV_PRIV(other_view);
	pos = adw_tab_view_get_page_position(self, page);
	if (pos < 0) return;
	priv->transferring = TRUE;
	if (priv->selected == page) {
		AdwTabPage *next = NULL;
		if (priv->pages->len > 1)
			next = g_ptr_array_index(priv->pages, ((guint)pos + 1 < priv->pages->len) ? (guint)pos + 1 : (guint)pos - 1);
		tv_set_selected_internal(self, next);
	}
	if (page->child && gtk_widget_get_parent(page->child) == GTK_WIDGET(self))
		gtk_widget_unparent(page->child);
	g_object_ref(page); /* temp ref while moving */
	g_ptr_array_remove_index(priv->pages, pos); /* drops array ref */
	page->parent_view = other_view;
	if (position < 0 || (guint)position > other->pages->len)
		position = (int)other->pages->len;
	g_ptr_array_insert(other->pages, position, page); /* takes our temp ref */
	other->transferring = TRUE;
	priv->transferring = FALSE;
	g_signal_emit(self, tv_signals[TV_SIG_PAGE_DETACHED], 0, page, pos);
	g_signal_emit(other_view, tv_signals[TV_SIG_PAGE_ATTACHED], 0, page, position);
	other->transferring = FALSE;
	if (!other->selected)
		tv_set_selected_internal(other_view, page);
	if (tv_props[TV_PROP_N_PAGES]) {
		g_object_notify_by_pspec(G_OBJECT(self), tv_props[TV_PROP_N_PAGES]);
		g_object_notify_by_pspec(G_OBJECT(other_view), tv_props[TV_PROP_N_PAGES]);
	}
}
GtkSelectionModel *adw_tab_view_get_pages(AdwTabView *self) { (void)self; return NULL; }
void adw_tab_view_invalidate_thumbnails(AdwTabView *self) { if (self) gtk_widget_queue_draw(GTK_WIDGET(self)); }

/* ------------------------------------------------------------------ */
/* AdwTabBar                                                           */
/* ------------------------------------------------------------------ */
typedef struct {
	AdwTabView *view; /* borrowed weak-ish strong? use weak via connect? keep ref with notify? */
	GtkWidget *start_widget, *end_widget;
	gboolean autohide, expand_tabs, inverted, extra_preload, revealed;
	AdwTabViewShortcuts dummy;
} AdwTabBarPrivate;
struct _AdwTabBar { GtkWidget parent_instance; };
G_DEFINE_FINAL_TYPE_WITH_PRIVATE(AdwTabBar, adw_tab_bar, GTK_TYPE_WIDGET)
#define TB_PRIV(self) ((AdwTabBarPrivate *)g_type_instance_get_private((GTypeInstance *)(self), ADW_TYPE_TAB_BAR))
enum { TB_PROP_0, TB_PROP_VIEW, TB_PROP_START_WIDGET, TB_PROP_END_WIDGET, TB_PROP_AUTOHIDE,
       TB_PROP_EXPAND_TABS, TB_PROP_INVERTED, TB_PROP_TABS_REVEALED, TB_PROP_EXTRA_PRELOAD, TB_N_PROPS };
static GParamSpec *tb_props[TB_N_PROPS];
enum { TB_SIG_EXTRA_DRAG_DROP, TB_N_SIGS };
static guint tb_signals[TB_N_SIGS];

static void tb_queue_bar(AdwTabBar *self) { gtk_widget_queue_resize(GTK_WIDGET(self)); gtk_widget_queue_draw(GTK_WIDGET(self)); }
static void tb_on_page_notify(GObject *obj, GParamSpec *pspec, gpointer data);
static void tb_on_page_attached(AdwTabView *view, AdwTabPage *page, int position, gpointer data)
{
	(void)view; (void)position;
	g_signal_connect(page, "notify::title", G_CALLBACK(tb_on_page_notify), data);
	tb_queue_bar(ADW_TAB_BAR(data));
}
static void tb_on_page_detached(AdwTabView *view, AdwTabPage *page, int position, gpointer data)
{
	(void)view; (void)position;
	g_signal_handlers_disconnect_by_data(page, data);
	tb_queue_bar(ADW_TAB_BAR(data));
}
static void tb_on_view_notify(GObject *obj, GParamSpec *pspec, gpointer data)
{
	(void)obj; (void)pspec; tb_queue_bar(ADW_TAB_BAR(data));
}
static void tb_on_page_notify(GObject *obj, GParamSpec *pspec, gpointer data)
{
	(void)obj; (void)pspec; tb_queue_bar(ADW_TAB_BAR(data));
}
static void tb_set_view(AdwTabBar *self, AdwTabView *view)
{
	AdwTabBarPrivate *priv = TB_PRIV(self);
	if (priv->view == view) return;
	if (priv->view) {
		g_signal_handlers_disconnect_by_data(priv->view, self);
		guint n = (guint)adw_tab_view_get_n_pages(priv->view);
		for (guint i = 0; i < n; i++) {
			AdwTabPage *p = adw_tab_view_get_nth_page(priv->view, (int)i);
			if (p) g_signal_handlers_disconnect_by_data(p, self);
		}
	}
	priv->view = view;
	if (view) {
		g_signal_connect(view, "page-attached", G_CALLBACK(tb_on_page_attached), self);
		g_signal_connect(view, "page-detached", G_CALLBACK(tb_on_page_detached), self);
		g_signal_connect(view, "notify::selected-page", G_CALLBACK(tb_on_view_notify), self);
		g_signal_connect(view, "notify::n-pages", G_CALLBACK(tb_on_view_notify), self);
		guint n = (guint)adw_tab_view_get_n_pages(view);
		for (guint i = 0; i < n; i++) {
			AdwTabPage *p = adw_tab_view_get_nth_page(view, (int)i);
			if (p) g_signal_connect(p, "notify::title", G_CALLBACK(tb_on_page_notify), self);
		}
	}
	tb_queue_bar(self);
	if (tb_props[TB_PROP_VIEW]) g_object_notify_by_pspec(G_OBJECT(self), tb_props[TB_PROP_VIEW]);
}
static void tb_measure(GtkWidget *widget, GtkOrientation orientation, int for_size,
		       int *minimum, int *natural, int *min_b, int *nat_b)
{
	AdwTabBar *self = ADW_TAB_BAR(widget);
	AdwTabBarPrivate *priv = TB_PRIV(self);
	if (orientation == GTK_ORIENTATION_HORIZONTAL) {
		int n = priv->view ? adw_tab_view_get_n_pages(priv->view) : 0;
		*minimum = n > 0 ? n * 72 : 0;
		*natural = n > 0 ? n * 140 : 0;
	} else {
		int n = priv->view ? adw_tab_view_get_n_pages(priv->view) : 0;
		const DtkCssStyle *css = dtk_widget_get_css_style(widget);
		int h = css && css->min_height > 0 ? css->min_height : 36;
		h += css ? css->padding_top + css->padding_bottom : 0;
		*minimum = *natural = n > 0 ? h : 0;
	}
	if (min_b) *min_b = -1;
	if (nat_b) *nat_b = -1;
	(void)for_size;
}
static void tb_snapshot(GtkWidget *widget, GtkSnapshot *snapshot)
{
	AdwTabBar *self = ADW_TAB_BAR(widget);
	AdwTabBarPrivate *priv = TB_PRIV(self);
	if (!priv->view) return;
	int n = adw_tab_view_get_n_pages(priv->view);
	if (n <= 0) return;
	int width = gtk_widget_get_width(widget);
	int height = gtk_widget_get_height(widget);
	int tab_w = width / n;
	if (tab_w < 1) tab_w = 1;
	AdwTabPage *sel = adw_tab_view_get_selected_page(priv->view);
	for (int i = 0; i < n; i++) {
		AdwTabPage *p = adw_tab_view_get_nth_page(priv->view, i);
		int x0 = i * tab_w;
		GdkRGBA bg = { p == sel ? 0.25f : 0.14f, p == sel ? 0.25f : 0.14f,
			       p == sel ? 0.28f : 0.16f, 1.0f };
		graphene_rect_t r = GRAPHENE_RECT_INIT((float)x0, 0, (float)tab_w, (float)height);
		gtk_snapshot_append_color(snapshot, &bg, &r);
		const char *title = adw_tab_page_get_title(p);
		if (!title || !*title) title = "Terminal";
		GdkRGBA fg = { 0.92f, 0.92f, 0.92f, 1.0f };
		int tw = 0;
		dtk_text_measure_styled(13, 400, FALSE, FALSE, title, -1, &tw, NULL);
		if (tw > tab_w - 12) tw = tab_w - 12;
		if (tw > 0) {
			char *clip = g_strndup(title, strlen(title));
			/* Clip by snapshot clip: simply draw clipped text via push_clip. */
			graphene_rect_t cr = GRAPHENE_RECT_INIT((float)x0 + 6.0f, 4.0f,
							       (float)(tab_w - 12 > 0 ? tab_w - 12 : 0),
							       (float)(height - 8));
			gtk_snapshot_push_clip(snapshot, &cr);
			dtk_snapshot_append_text_styled(snapshot, clip, &fg, (float)x0 + 6.0f,
							9.0f, 13, 400, FALSE, FALSE);
			gtk_snapshot_pop(snapshot);
			g_free(clip);
		}
	}
}
static void tb_dispose(GObject *object)
{
	AdwTabBar *self = ADW_TAB_BAR(object);
	AdwTabBarPrivate *priv = TB_PRIV(self);
	if (priv->view) {
		g_signal_handlers_disconnect_by_data(priv->view, self);
		priv->view = NULL;
	}
	G_OBJECT_CLASS(adw_tab_bar_parent_class)->dispose(object);
}
static gboolean tb_pointer_press(GtkWidget *widget, double x, double y)
{
	AdwTabBar *self = ADW_TAB_BAR(widget);
	AdwTabBarPrivate *priv = TB_PRIV(self);
	if (!priv->view) return FALSE;
	int n = adw_tab_view_get_n_pages(priv->view);
	if (n <= 0) return FALSE;
	int width = gtk_widget_get_width(widget);
	int tab_w = width / n;
	if (tab_w < 1) return FALSE;
	int idx = (int)(x / tab_w);
	if (idx < 0) idx = 0;
	if (idx >= n) idx = n - 1;
	(void)y;
	adw_tab_view_set_selected_page(priv->view, adw_tab_view_get_nth_page(priv->view, idx));
	return TRUE;
}
static void tb_set_prop(GObject *obj, guint id, const GValue *v, GParamSpec *pspec)
{
	AdwTabBar *self = ADW_TAB_BAR(obj);
	AdwTabBarPrivate *priv = TB_PRIV(self);
	switch (id) {
	case TB_PROP_VIEW: tb_set_view(self, g_value_get_object(v)); break;
	case TB_PROP_START_WIDGET: priv->start_widget = g_value_get_object(v); g_object_notify_by_pspec(obj, pspec); break;
	case TB_PROP_END_WIDGET: priv->end_widget = g_value_get_object(v); g_object_notify_by_pspec(obj, pspec); break;
	case TB_PROP_AUTOHIDE: priv->autohide = g_value_get_boolean(v); g_object_notify_by_pspec(obj, pspec); break;
	case TB_PROP_EXPAND_TABS: priv->expand_tabs = g_value_get_boolean(v); g_object_notify_by_pspec(obj, pspec); break;
	case TB_PROP_INVERTED: priv->inverted = g_value_get_boolean(v); g_object_notify_by_pspec(obj, pspec); tb_queue_bar(self); break;
	case TB_PROP_EXTRA_PRELOAD: priv->extra_preload = g_value_get_boolean(v); g_object_notify_by_pspec(obj, pspec); break;
	default: break;
	}
}
static void tb_get_prop(GObject *obj, guint id, GValue *v, GParamSpec *pspec)
{
	AdwTabBar *self = ADW_TAB_BAR(obj);
	AdwTabBarPrivate *priv = TB_PRIV(self);
	switch (id) {
	case TB_PROP_VIEW: g_value_set_object(v, priv->view); break;
	case TB_PROP_START_WIDGET: g_value_set_object(v, priv->start_widget); break;
	case TB_PROP_END_WIDGET: g_value_set_object(v, priv->end_widget); break;
	case TB_PROP_AUTOHIDE: g_value_set_boolean(v, priv->autohide); break;
	case TB_PROP_EXPAND_TABS: g_value_set_boolean(v, priv->expand_tabs); break;
	case TB_PROP_INVERTED: g_value_set_boolean(v, priv->inverted); break;
	case TB_PROP_TABS_REVEALED: g_value_set_boolean(v, priv->revealed); break;
	case TB_PROP_EXTRA_PRELOAD: g_value_set_boolean(v, priv->extra_preload); break;
	default: break;
	}
	(void)pspec;
}
static void adw_tab_bar_class_init(AdwTabBarClass *klass)
{
	GObjectClass *oc = G_OBJECT_CLASS(klass);
	GtkWidgetClass *wc = GTK_WIDGET_CLASS(klass);
	oc->dispose = tb_dispose;
	oc->set_property = tb_set_prop;
	oc->get_property = tb_get_prop;
	wc->measure = tb_measure;
	wc->snapshot = tb_snapshot;
	wc->pointer_press = tb_pointer_press;
	gtk_widget_class_set_css_name(wc, "tabbar");
	tb_props[TB_PROP_VIEW] = g_param_spec_object("view", NULL, NULL, ADW_TYPE_TAB_VIEW, G_PARAM_READWRITE | G_PARAM_EXPLICIT_NOTIFY);
	tb_props[TB_PROP_START_WIDGET] = g_param_spec_object("start-action-widget", NULL, NULL, GTK_TYPE_WIDGET, G_PARAM_READWRITE | G_PARAM_EXPLICIT_NOTIFY);
	tb_props[TB_PROP_END_WIDGET] = g_param_spec_object("end-action-widget", NULL, NULL, GTK_TYPE_WIDGET, G_PARAM_READWRITE | G_PARAM_EXPLICIT_NOTIFY);
	tb_props[TB_PROP_AUTOHIDE] = g_param_spec_boolean("autohide", NULL, NULL, FALSE, G_PARAM_READWRITE | G_PARAM_EXPLICIT_NOTIFY);
	tb_props[TB_PROP_EXPAND_TABS] = g_param_spec_boolean("expand-tabs", NULL, NULL, FALSE, G_PARAM_READWRITE | G_PARAM_EXPLICIT_NOTIFY);
	tb_props[TB_PROP_INVERTED] = g_param_spec_boolean("inverted", NULL, NULL, FALSE, G_PARAM_READWRITE | G_PARAM_EXPLICIT_NOTIFY);
	tb_props[TB_PROP_TABS_REVEALED] = g_param_spec_boolean("tabs-revealed", NULL, NULL, FALSE, G_PARAM_READABLE);
	tb_props[TB_PROP_EXTRA_PRELOAD] = g_param_spec_boolean("extra-drag-preload", NULL, NULL, FALSE, G_PARAM_READWRITE | G_PARAM_EXPLICIT_NOTIFY);
	g_object_class_install_properties(oc, TB_N_PROPS, tb_props);
	tb_signals[TB_SIG_EXTRA_DRAG_DROP] = g_signal_new("extra-drag-drop", ADW_TYPE_TAB_BAR, G_SIGNAL_RUN_LAST, 0, NULL, NULL, NULL, G_TYPE_NONE, 2, ADW_TYPE_TAB_PAGE, G_TYPE_POINTER);
}
static void adw_tab_bar_init(AdwTabBar *self)
{
	AdwTabBarPrivate *priv = TB_PRIV(self);
	priv->view = NULL; priv->start_widget = priv->end_widget = NULL;
	priv->autohide = FALSE; priv->expand_tabs = FALSE; priv->inverted = FALSE;
	priv->extra_preload = FALSE; priv->revealed = TRUE;
}
AdwTabBar *adw_tab_bar_new(void) { return g_object_new(ADW_TYPE_TAB_BAR, NULL); }
AdwTabView *adw_tab_bar_get_view(AdwTabBar *self) { return self ? TB_PRIV(self)->view : NULL; }
void adw_tab_bar_set_view(AdwTabBar *self, AdwTabView *view) { if (self) tb_set_view(self, view); }
GtkWidget *adw_tab_bar_get_start_action_widget(AdwTabBar *self) { return self ? TB_PRIV(self)->start_widget : NULL; }
void adw_tab_bar_set_start_action_widget(AdwTabBar *self, GtkWidget *w) { if (self) g_object_set(self, "start-action-widget", w, NULL); }
GtkWidget *adw_tab_bar_get_end_action_widget(AdwTabBar *self) { return self ? TB_PRIV(self)->end_widget : NULL; }
void adw_tab_bar_set_end_action_widget(AdwTabBar *self, GtkWidget *w) { if (self) g_object_set(self, "end-action-widget", w, NULL); }
gboolean adw_tab_bar_get_autohide(AdwTabBar *self) { return self ? TB_PRIV(self)->autohide : FALSE; }
void adw_tab_bar_set_autohide(AdwTabBar *self, gboolean a) { if (self) g_object_set(self, "autohide", a, NULL); }
gboolean adw_tab_bar_get_tabs_revealed(AdwTabBar *self) { return self ? TB_PRIV(self)->revealed : FALSE; }
gboolean adw_tab_bar_get_expand_tabs(AdwTabBar *self) { return self ? TB_PRIV(self)->expand_tabs : FALSE; }
void adw_tab_bar_set_expand_tabs(AdwTabBar *self, gboolean e) { if (self) g_object_set(self, "expand-tabs", e, NULL); }
gboolean adw_tab_bar_get_inverted(AdwTabBar *self) { return self ? TB_PRIV(self)->inverted : FALSE; }
void adw_tab_bar_set_inverted(AdwTabBar *self, gboolean i) { if (self) g_object_set(self, "inverted", i, NULL); }
void adw_tab_bar_setup_extra_drop_target(AdwTabBar *self, GdkDragAction a, GType *t, gsize n) { (void)self; (void)a; (void)t; (void)n; }
GdkDragAction adw_tab_bar_get_extra_drag_preferred_action(AdwTabBar *self) { (void)self; return GDK_ACTION_COPY; }
gboolean adw_tab_bar_get_extra_drag_preload(AdwTabBar *self) { return self ? TB_PRIV(self)->extra_preload : FALSE; }
void adw_tab_bar_set_extra_drag_preload(AdwTabBar *self, gboolean p) { if (self) g_object_set(self, "extra-drag-preload", p, NULL); }
gboolean adw_tab_bar_get_is_overflowing(AdwTabBar *self) { (void)self; return FALSE; }

/* ------------------------------------------------------------------ */
/* AdwTabOverview                                                      */
/* ------------------------------------------------------------------ */
typedef struct {
	GtkWidget *child;
	AdwTabView *view;
	gboolean open, inverted, enable_search, enable_new_tab, show_start, show_end, extra_preload;
	GMenuModel *secondary_menu;
} AdwTabOverviewPrivate;
struct _AdwTabOverview { GtkWidget parent_instance; };
G_DEFINE_FINAL_TYPE_WITH_PRIVATE(AdwTabOverview, adw_tab_overview, GTK_TYPE_WIDGET)
#define TO_PRIV(self) ((AdwTabOverviewPrivate *)g_type_instance_get_private((GTypeInstance *)(self), ADW_TYPE_TAB_OVERVIEW))
enum { TO_PROP_0, TO_PROP_VIEW, TO_PROP_CHILD, TO_PROP_OPEN, TO_PROP_INVERTED, TO_PROP_ENABLE_SEARCH,
       TO_PROP_SEARCH_ACTIVE, TO_PROP_ENABLE_NEW_TAB, TO_PROP_SECONDARY_MENU,
       TO_PROP_SHOW_START, TO_PROP_SHOW_END, TO_PROP_EXTRA_PRELOAD, TO_N_PROPS };
static GParamSpec *to_props[TO_N_PROPS];
enum { TO_SIG_CREATE_TAB, TO_SIG_EXTRA_DRAG_DROP, TO_N_SIGS };
static guint to_signals[TO_N_SIGS];

static void to_measure(GtkWidget *widget, GtkOrientation orientation, int for_size,
		       int *minimum, int *natural, int *min_b, int *nat_b)
{
	AdwTabOverview *self = ADW_TAB_OVERVIEW(widget);
	if (self && TO_PRIV(self)->child && gtk_widget_get_visible(TO_PRIV(self)->child)) {
		gtk_widget_measure(TO_PRIV(self)->child, orientation, for_size, minimum, natural, min_b, nat_b);
		return;
	}
	*minimum = 1; *natural = 1;
	if (min_b) *min_b = -1;
	if (nat_b) *nat_b = -1;
}
static void to_size_allocate(GtkWidget *widget, int width, int height, int baseline)
{
	AdwTabOverviewPrivate *priv = TO_PRIV(widget);
	if (priv->child && gtk_widget_get_visible(priv->child)) {
		GtkAllocation a = { 0, 0, width, height };
		gtk_widget_size_allocate(priv->child, &a, baseline);
	}
}
static void to_snapshot(GtkWidget *widget, GtkSnapshot *snapshot)
{
	AdwTabOverviewPrivate *priv = TO_PRIV(widget);
	if (priv->child && gtk_widget_get_visible(priv->child))
		gtk_widget_snapshot_child(widget, priv->child, snapshot);
}
static void to_set_child(AdwTabOverview *self, GtkWidget *child)
{
	AdwTabOverviewPrivate *priv = TO_PRIV(self);
	if (priv->child == child) return;
	if (priv->child)
		gtk_widget_unparent(priv->child);
	priv->child = child;
	if (child)
		gtk_widget_set_parent(child, GTK_WIDGET(self));
	gtk_widget_queue_resize(GTK_WIDGET(self));
	if (to_props[TO_PROP_CHILD]) g_object_notify_by_pspec(G_OBJECT(self), to_props[TO_PROP_CHILD]);
}
static void to_dispose(GObject *object)
{
	AdwTabOverview *self = ADW_TAB_OVERVIEW(object);
	if (TO_PRIV(self)->child) {
		GtkWidget *c = TO_PRIV(self)->child;
		TO_PRIV(self)->child = NULL;
		gtk_widget_unparent(c);
	}
	G_OBJECT_CLASS(adw_tab_overview_parent_class)->dispose(object);
}
static void to_finalize(GObject *object)
{
	AdwTabOverview *self = ADW_TAB_OVERVIEW(object);
	if (TO_PRIV(self)->secondary_menu) g_object_unref(TO_PRIV(self)->secondary_menu);
	G_OBJECT_CLASS(adw_tab_overview_parent_class)->finalize(object);
}
static void to_set_prop(GObject *obj, guint id, const GValue *v, GParamSpec *pspec)
{
	AdwTabOverview *self = ADW_TAB_OVERVIEW(obj);
	AdwTabOverviewPrivate *priv = TO_PRIV(self);
	switch (id) {
	case TO_PROP_VIEW: priv->view = g_value_get_object(v); g_object_notify_by_pspec(obj, pspec); break;
	case TO_PROP_CHILD: to_set_child(self, g_value_get_object(v)); break;
	case TO_PROP_OPEN: priv->open = g_value_get_boolean(v); g_object_notify_by_pspec(obj, pspec); break;
	case TO_PROP_INVERTED: priv->inverted = g_value_get_boolean(v); g_object_notify_by_pspec(obj, pspec); break;
	case TO_PROP_ENABLE_SEARCH: priv->enable_search = g_value_get_boolean(v); g_object_notify_by_pspec(obj, pspec); break;
	case TO_PROP_ENABLE_NEW_TAB: priv->enable_new_tab = g_value_get_boolean(v); g_object_notify_by_pspec(obj, pspec); break;
	case TO_PROP_SECONDARY_MENU: {
		GMenuModel *m = g_value_get_object(v);
		if (m == priv->secondary_menu) break;
		if (priv->secondary_menu) g_object_unref(priv->secondary_menu);
		priv->secondary_menu = m ? g_object_ref(m) : NULL;
		g_object_notify_by_pspec(obj, pspec); break;
	}
	case TO_PROP_SHOW_START: priv->show_start = g_value_get_boolean(v); g_object_notify_by_pspec(obj, pspec); break;
	case TO_PROP_SHOW_END: priv->show_end = g_value_get_boolean(v); g_object_notify_by_pspec(obj, pspec); break;
	case TO_PROP_EXTRA_PRELOAD: priv->extra_preload = g_value_get_boolean(v); g_object_notify_by_pspec(obj, pspec); break;
	default: break;
	}
}
static void to_get_prop(GObject *obj, guint id, GValue *v, GParamSpec *pspec)
{
	AdwTabOverview *self = ADW_TAB_OVERVIEW(obj);
	AdwTabOverviewPrivate *priv = TO_PRIV(self);
	switch (id) {
	case TO_PROP_VIEW: g_value_set_object(v, priv->view); break;
	case TO_PROP_CHILD: g_value_set_object(v, priv->child); break;
	case TO_PROP_OPEN: g_value_set_boolean(v, priv->open); break;
	case TO_PROP_INVERTED: g_value_set_boolean(v, priv->inverted); break;
	case TO_PROP_ENABLE_SEARCH: g_value_set_boolean(v, priv->enable_search); break;
	case TO_PROP_SEARCH_ACTIVE: g_value_set_boolean(v, FALSE); break;
	case TO_PROP_ENABLE_NEW_TAB: g_value_set_boolean(v, priv->enable_new_tab); break;
	case TO_PROP_SECONDARY_MENU: g_value_set_object(v, priv->secondary_menu); break;
	case TO_PROP_SHOW_START: g_value_set_boolean(v, priv->show_start); break;
	case TO_PROP_SHOW_END: g_value_set_boolean(v, priv->show_end); break;
	case TO_PROP_EXTRA_PRELOAD: g_value_set_boolean(v, priv->extra_preload); break;
	default: break;
	}
	(void)pspec;
}
static void adw_tab_overview_class_init(AdwTabOverviewClass *klass)
{
	GObjectClass *oc = G_OBJECT_CLASS(klass);
	GtkWidgetClass *wc = GTK_WIDGET_CLASS(klass);
	oc->dispose = to_dispose;
	oc->finalize = to_finalize;
	oc->set_property = to_set_prop;
	oc->get_property = to_get_prop;
	wc->measure = to_measure;
	wc->size_allocate = to_size_allocate;
	wc->snapshot = to_snapshot;
	gtk_widget_class_set_css_name(wc, "taboverview");
	to_props[TO_PROP_VIEW] = g_param_spec_object("view", NULL, NULL, ADW_TYPE_TAB_VIEW, G_PARAM_READWRITE | G_PARAM_EXPLICIT_NOTIFY);
	to_props[TO_PROP_CHILD] = g_param_spec_object("child", NULL, NULL, GTK_TYPE_WIDGET, G_PARAM_READWRITE | G_PARAM_EXPLICIT_NOTIFY);
	to_props[TO_PROP_OPEN] = g_param_spec_boolean("open", NULL, NULL, FALSE, G_PARAM_READWRITE | G_PARAM_EXPLICIT_NOTIFY);
	to_props[TO_PROP_INVERTED] = g_param_spec_boolean("inverted", NULL, NULL, FALSE, G_PARAM_READWRITE | G_PARAM_EXPLICIT_NOTIFY);
	to_props[TO_PROP_ENABLE_SEARCH] = g_param_spec_boolean("enable-search", NULL, NULL, TRUE, G_PARAM_READWRITE | G_PARAM_EXPLICIT_NOTIFY);
	to_props[TO_PROP_SEARCH_ACTIVE] = g_param_spec_boolean("search-active", NULL, NULL, FALSE, G_PARAM_READABLE);
	to_props[TO_PROP_ENABLE_NEW_TAB] = g_param_spec_boolean("enable-new-tab", NULL, NULL, TRUE, G_PARAM_READWRITE | G_PARAM_EXPLICIT_NOTIFY);
	to_props[TO_PROP_SECONDARY_MENU] = g_param_spec_object("secondary-menu", NULL, NULL, G_TYPE_MENU_MODEL, G_PARAM_READWRITE | G_PARAM_EXPLICIT_NOTIFY);
	to_props[TO_PROP_SHOW_START] = g_param_spec_boolean("show-start-title-buttons", NULL, NULL, TRUE, G_PARAM_READWRITE | G_PARAM_EXPLICIT_NOTIFY);
	to_props[TO_PROP_SHOW_END] = g_param_spec_boolean("show-end-title-buttons", NULL, NULL, TRUE, G_PARAM_READWRITE | G_PARAM_EXPLICIT_NOTIFY);
	to_props[TO_PROP_EXTRA_PRELOAD] = g_param_spec_boolean("extra-drag-preload", NULL, NULL, FALSE, G_PARAM_READWRITE | G_PARAM_EXPLICIT_NOTIFY);
	g_object_class_install_properties(oc, TO_N_PROPS, to_props);
	to_signals[TO_SIG_CREATE_TAB] = g_signal_new("create-tab", ADW_TYPE_TAB_OVERVIEW, G_SIGNAL_RUN_LAST, 0, NULL, NULL, NULL, ADW_TYPE_TAB_PAGE, 0);
	to_signals[TO_SIG_EXTRA_DRAG_DROP] = g_signal_new("extra-drag-drop", ADW_TYPE_TAB_OVERVIEW, G_SIGNAL_RUN_LAST, 0, NULL, NULL, NULL, G_TYPE_NONE, 2, ADW_TYPE_TAB_PAGE, G_TYPE_POINTER);
}
static void adw_tab_overview_init(AdwTabOverview *self)
{
	AdwTabOverviewPrivate *priv = TO_PRIV(self);
	priv->child = NULL; priv->view = NULL; priv->open = FALSE;
	priv->enable_search = TRUE; priv->enable_new_tab = TRUE;
	priv->show_start = TRUE; priv->show_end = TRUE;
}
GtkWidget *adw_tab_overview_new(void) { return GTK_WIDGET(g_object_new(ADW_TYPE_TAB_OVERVIEW, NULL)); }
AdwTabView *adw_tab_overview_get_view(AdwTabOverview *self) { return self ? TO_PRIV(self)->view : NULL; }
void adw_tab_overview_set_view(AdwTabOverview *self, AdwTabView *view) { if (self) g_object_set(self, "view", view, NULL); }
GtkWidget *adw_tab_overview_get_child(AdwTabOverview *self) { return self ? TO_PRIV(self)->child : NULL; }
void adw_tab_overview_set_child(AdwTabOverview *self, GtkWidget *child) { if (self) to_set_child(self, child); }
gboolean adw_tab_overview_get_open(AdwTabOverview *self) { return self ? TO_PRIV(self)->open : FALSE; }
void adw_tab_overview_set_open(AdwTabOverview *self, gboolean open) { if (self) g_object_set(self, "open", open, NULL); }
gboolean adw_tab_overview_get_inverted(AdwTabOverview *self) { return self ? TO_PRIV(self)->inverted : FALSE; }
void adw_tab_overview_set_inverted(AdwTabOverview *self, gboolean i) { if (self) g_object_set(self, "inverted", i, NULL); }
gboolean adw_tab_overview_get_enable_search(AdwTabOverview *self) { return self ? TO_PRIV(self)->enable_search : FALSE; }
void adw_tab_overview_set_enable_search(AdwTabOverview *self, gboolean e) { if (self) g_object_set(self, "enable-search", e, NULL); }
gboolean adw_tab_overview_get_search_active(AdwTabOverview *self) { (void)self; return FALSE; }
gboolean adw_tab_overview_get_enable_new_tab(AdwTabOverview *self) { return self ? TO_PRIV(self)->enable_new_tab : FALSE; }
void adw_tab_overview_set_enable_new_tab(AdwTabOverview *self, gboolean e) { if (self) g_object_set(self, "enable-new-tab", e, NULL); }
GMenuModel *adw_tab_overview_get_secondary_menu(AdwTabOverview *self) { return self ? TO_PRIV(self)->secondary_menu : NULL; }
void adw_tab_overview_set_secondary_menu(AdwTabOverview *self, GMenuModel *m) { if (self) g_object_set(self, "secondary-menu", m, NULL); }
gboolean adw_tab_overview_get_show_start_title_buttons(AdwTabOverview *self) { return self ? TO_PRIV(self)->show_start : FALSE; }
void adw_tab_overview_set_show_start_title_buttons(AdwTabOverview *self, gboolean s) { if (self) g_object_set(self, "show-start-title-buttons", s, NULL); }
gboolean adw_tab_overview_get_show_end_title_buttons(AdwTabOverview *self) { return self ? TO_PRIV(self)->show_end : FALSE; }
void adw_tab_overview_set_show_end_title_buttons(AdwTabOverview *self, gboolean s) { if (self) g_object_set(self, "show-end-title-buttons", s, NULL); }
void adw_tab_overview_setup_extra_drop_target(AdwTabOverview *self, GdkDragAction a, GType *t, gsize n) { (void)self; (void)a; (void)t; (void)n; }
GdkDragAction adw_tab_overview_get_extra_drag_preferred_action(AdwTabOverview *self) { (void)self; return GDK_ACTION_COPY; }
gboolean adw_tab_overview_get_extra_drag_preload(AdwTabOverview *self) { return self ? TO_PRIV(self)->extra_preload : FALSE; }
void adw_tab_overview_set_extra_drag_preload(AdwTabOverview *self, gboolean p) { if (self) g_object_set(self, "extra-drag-preload", p, NULL); }

/* ------------------------------------------------------------------ */
/* AdwTabButton                                                        */
/* ------------------------------------------------------------------ */
struct _AdwTabButton { GtkButton parent_instance; AdwTabView *view; };
G_DEFINE_FINAL_TYPE(AdwTabButton, adw_tab_button, GTK_TYPE_BUTTON)
enum { TABB_PROP_0, TABB_PROP_VIEW, TABB_N_PROPS };
static GParamSpec *tabb_props[TABB_N_PROPS];
static void tabb_set_prop(GObject *obj, guint id, const GValue *v, GParamSpec *pspec)
{
	AdwTabButton *self = ADW_TAB_BUTTON(obj);
	if (id == TABB_PROP_VIEW) { self->view = g_value_get_object(v); g_object_notify_by_pspec(obj, pspec); }
}
static void tabb_get_prop(GObject *obj, guint id, GValue *v, GParamSpec *pspec)
{
	AdwTabButton *self = ADW_TAB_BUTTON(obj);
	if (id == TABB_PROP_VIEW) g_value_set_object(v, self->view);
	(void)pspec;
}
static void adw_tab_button_class_init(AdwTabButtonClass *klass)
{
	GObjectClass *oc = G_OBJECT_CLASS(klass);
	oc->set_property = tabb_set_prop;
	oc->get_property = tabb_get_prop;
	tabb_props[TABB_PROP_VIEW] = g_param_spec_object("view", NULL, NULL, ADW_TYPE_TAB_VIEW, G_PARAM_READWRITE | G_PARAM_EXPLICIT_NOTIFY);
	g_object_class_install_properties(oc, TABB_N_PROPS, tabb_props);
}
static void adw_tab_button_init(AdwTabButton *self)
{
	self->view = NULL;
	gtk_button_set_icon_name(GTK_BUTTON(self), "view-grid-symbolic");
	gtk_widget_set_tooltip_text(GTK_WIDGET(self), "Show All Tabs");
}
GtkWidget *adw_tab_button_new(void) { return GTK_WIDGET(g_object_new(ADW_TYPE_TAB_BUTTON, NULL)); }
AdwTabView *adw_tab_button_get_view(AdwTabButton *self) { return self ? self->view : NULL; }
void adw_tab_button_set_view(AdwTabButton *self, AdwTabView *view) { if (self) g_object_set(self, "view", view, NULL); }
