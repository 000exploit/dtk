/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* AdwToast and AdwToastOverlay. */
#include "adw-private.h"
#include "dtk-animation.h"

#include <stdarg.h>
#include <string.h>

/* ================================================================== */
/* AdwToast                                                           */
/* ================================================================== */

typedef struct {
	char *title;
	char *button_label;
	char *action_name;
	GVariant *action_target;
	AdwToastPriority priority;
	guint timeout;
	GtkWidget *custom_title;
	gboolean use_markup;
	AdwToastOverlay *overlay; /* borrowed, cleared by overlay */
	gboolean dismissed;
} AdwToastPrivate;

struct _AdwToast {
	GObject parent_instance;
};

G_DEFINE_FINAL_TYPE_WITH_PRIVATE(AdwToast, adw_toast, G_TYPE_OBJECT)

enum {
	TOAST_PROP_0,
	TOAST_PROP_TITLE,
	TOAST_PROP_BUTTON_LABEL,
	TOAST_PROP_ACTION_NAME,
	TOAST_PROP_ACTION_TARGET,
	TOAST_PROP_PRIORITY,
	TOAST_PROP_TIMEOUT,
	TOAST_PROP_CUSTOM_TITLE,
	TOAST_PROP_USE_MARKUP,
	N_TOAST_PROPS
};
enum {
	TOAST_SIG_DISMISSED,
	TOAST_SIG_BUTTON_CLICKED,
	N_TOAST_SIGNALS
};
static GParamSpec *toast_props[N_TOAST_PROPS];
static guint toast_signals[N_TOAST_SIGNALS];

static AdwToastPrivate *toast_priv(AdwToast *self)
{
	return g_type_instance_get_private((GTypeInstance *)self, ADW_TYPE_TOAST);
}

static void toast_set_string(AdwToast *self, GParamSpec *pspec, char **field,
			     const char *value, gboolean null_allowed)
{
	if (!value && !null_allowed)
		value = "";
	if (g_strcmp0(*field, value) == 0)
		return;
	g_free(*field);
	*field = g_strdup(value);
	g_object_notify_by_pspec(G_OBJECT(self), pspec);
}

static void adw_toast_get_property(GObject *object, guint prop_id, GValue *value,
				   GParamSpec *pspec)
{
	(void)pspec;
	AdwToast *self = ADW_TOAST(object);
	AdwToastPrivate *priv = toast_priv(self);
	switch (prop_id) {
	case TOAST_PROP_TITLE: g_value_set_string(value, priv->title); break;
	case TOAST_PROP_BUTTON_LABEL: g_value_set_string(value, priv->button_label); break;
	case TOAST_PROP_ACTION_NAME: g_value_set_string(value, priv->action_name); break;
	case TOAST_PROP_ACTION_TARGET: g_value_set_boxed(value, priv->action_target); break;
	case TOAST_PROP_PRIORITY: g_value_set_int(value, (int)priv->priority); break;
	case TOAST_PROP_TIMEOUT: g_value_set_uint(value, priv->timeout); break;
	case TOAST_PROP_CUSTOM_TITLE: g_value_set_object(value, priv->custom_title); break;
	case TOAST_PROP_USE_MARKUP: g_value_set_boolean(value, priv->use_markup); break;
	default: G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec); break;
	}
}

static void adw_toast_set_property(GObject *object, guint prop_id, const GValue *value,
				   GParamSpec *pspec)
{
	(void)pspec;
	AdwToast *self = ADW_TOAST(object);
	switch (prop_id) {
	case TOAST_PROP_TITLE: adw_toast_set_title(self, g_value_get_string(value)); break;
	case TOAST_PROP_BUTTON_LABEL:
		adw_toast_set_button_label(self, g_value_get_string(value)); break;
	case TOAST_PROP_ACTION_NAME:
		adw_toast_set_action_name(self, g_value_get_string(value)); break;
	case TOAST_PROP_ACTION_TARGET:
		adw_toast_set_action_target_value(self, g_value_get_boxed(value)); break;
	case TOAST_PROP_PRIORITY:
		adw_toast_set_priority(self, g_value_get_int(value)); break;
	case TOAST_PROP_TIMEOUT:
		adw_toast_set_timeout(self, g_value_get_uint(value)); break;
	case TOAST_PROP_CUSTOM_TITLE:
		adw_toast_set_custom_title(self, g_value_get_object(value)); break;
	case TOAST_PROP_USE_MARKUP:
		adw_toast_set_use_markup(self, g_value_get_boolean(value)); break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
		break;
	}
}

static void adw_toast_dispose(GObject *object)
{
	AdwToast *self = ADW_TOAST(object);
	AdwToastPrivate *priv = toast_priv(self);
	if (priv->overlay) {
		/* Overlay owns a reference to the toast while queued/active; if
		 * we somehow get disposed first, detach from it. */
		priv->overlay = NULL;
	}
	g_clear_pointer(&priv->title, g_free);
	g_clear_pointer(&priv->button_label, g_free);
	g_clear_pointer(&priv->action_name, g_free);
	if (priv->action_target) {
		g_variant_unref(priv->action_target);
		priv->action_target = NULL;
	}
	g_clear_object(&priv->custom_title);
	G_OBJECT_CLASS(adw_toast_parent_class)->dispose(object);
}

static void adw_toast_class_init(AdwToastClass *klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS(klass);
	object_class->get_property = adw_toast_get_property;
	object_class->set_property = adw_toast_set_property;
	object_class->dispose = adw_toast_dispose;

	toast_props[TOAST_PROP_TITLE] = g_param_spec_string(
		"title", "Title", "Toast title", "", G_PARAM_READWRITE);
	toast_props[TOAST_PROP_BUTTON_LABEL] = g_param_spec_string(
		"button-label", "Button label", "Action button label", NULL,
		G_PARAM_READWRITE);
	toast_props[TOAST_PROP_ACTION_NAME] = g_param_spec_string(
		"action-name", "Action name", "Action name", NULL, G_PARAM_READWRITE);
	toast_props[TOAST_PROP_ACTION_TARGET] = g_param_spec_boxed(
		"action-target", "Action target", "Action target",
		dtk_variant_boxed_get_type(), G_PARAM_READWRITE);
	toast_props[TOAST_PROP_PRIORITY] = g_param_spec_int(
		"priority", "Priority", "Toast priority", ADW_TOAST_PRIORITY_NORMAL,
		ADW_TOAST_PRIORITY_HIGH, ADW_TOAST_PRIORITY_NORMAL, G_PARAM_READWRITE);
	toast_props[TOAST_PROP_TIMEOUT] = g_param_spec_uint(
		"timeout", "Timeout", "Timeout in seconds", 0, G_MAXUINT, 5,
		G_PARAM_READWRITE);
	toast_props[TOAST_PROP_CUSTOM_TITLE] = g_param_spec_object(
		"custom-title", "Custom title", "Custom title widget", GTK_TYPE_WIDGET,
		G_PARAM_READWRITE);
	toast_props[TOAST_PROP_USE_MARKUP] = g_param_spec_boolean(
		"use-markup", "Use markup", "Use markup", TRUE, G_PARAM_READWRITE);
	g_object_class_install_properties(object_class, N_TOAST_PROPS, toast_props);

	toast_signals[TOAST_SIG_DISMISSED] =
		g_signal_new("dismissed", ADW_TYPE_TOAST, G_SIGNAL_RUN_LAST, 0, NULL,
			     NULL, NULL, G_TYPE_NONE, 0);
	toast_signals[TOAST_SIG_BUTTON_CLICKED] =
		g_signal_new("button-clicked", ADW_TYPE_TOAST, G_SIGNAL_RUN_LAST, 0, NULL,
			     NULL, NULL, G_TYPE_NONE, 0);
}

static void adw_toast_init(AdwToast *self)
{
	AdwToastPrivate *priv = toast_priv(self);
	priv->title = g_strdup("");
	priv->priority = ADW_TOAST_PRIORITY_NORMAL;
	priv->timeout = 5;
	priv->use_markup = TRUE;
}

AdwToast *adw_toast_new(const char *title)
{
	AdwToast *self = g_object_new(ADW_TYPE_TOAST, "title", title ? title : "", NULL);
	return self;
}

AdwToast *adw_toast_new_format(const char *format, ...)
{
	va_list ap;
	va_start(ap, format);
	char *title = g_strdup_vprintf(format ? format : "", ap);
	va_end(ap);
	AdwToast *self = adw_toast_new(title);
	g_free(title);
	return self;
}

const char *adw_toast_get_title(AdwToast *self)
{
	g_return_val_if_fail(ADW_IS_TOAST(self), NULL);
	return toast_priv(self)->title;
}
void adw_toast_set_title(AdwToast *self, const char *title)
{
	g_return_if_fail(ADW_IS_TOAST(self));
	AdwToastPrivate *priv = toast_priv(self);
	toast_set_string(self, toast_props[TOAST_PROP_TITLE], &priv->title, title, FALSE);
}
const char *adw_toast_get_button_label(AdwToast *self)
{
	g_return_val_if_fail(ADW_IS_TOAST(self), NULL);
	return toast_priv(self)->button_label;
}
void adw_toast_set_button_label(AdwToast *self, const char *button_label)
{
	g_return_if_fail(ADW_IS_TOAST(self));
	AdwToastPrivate *priv = toast_priv(self);
	toast_set_string(self, toast_props[TOAST_PROP_BUTTON_LABEL], &priv->button_label,
			 button_label, TRUE);
}
const char *adw_toast_get_action_name(AdwToast *self)
{
	g_return_val_if_fail(ADW_IS_TOAST(self), NULL);
	return toast_priv(self)->action_name;
}
void adw_toast_set_action_name(AdwToast *self, const char *action_name)
{
	g_return_if_fail(ADW_IS_TOAST(self));
	AdwToastPrivate *priv = toast_priv(self);
	toast_set_string(self, toast_props[TOAST_PROP_ACTION_NAME], &priv->action_name,
			 action_name, TRUE);
}
GVariant *adw_toast_get_action_target_value(AdwToast *self)
{
	g_return_val_if_fail(ADW_IS_TOAST(self), NULL);
	return toast_priv(self)->action_target;
}
void adw_toast_set_action_target_value(AdwToast *self, GVariant *action_target)
{
	g_return_if_fail(ADW_IS_TOAST(self));
	AdwToastPrivate *priv = toast_priv(self);
	if (priv->action_target == action_target)
		return;
	if (action_target)
		g_variant_ref_sink(action_target);
	if (priv->action_target)
		g_variant_unref(priv->action_target);
	priv->action_target = action_target;
	g_object_notify_by_pspec(G_OBJECT(self), toast_props[TOAST_PROP_ACTION_TARGET]);
}
void adw_toast_set_action_target(AdwToast *self, const char *format_string, ...)
{
	g_return_if_fail(ADW_IS_TOAST(self));
	if (!format_string)
		return;
	va_list ap;
	va_start(ap, format_string);
	GVariant *variant = g_variant_new_parsed_va(format_string, &ap);
	va_end(ap);
	if (variant)
		g_variant_ref_sink(variant);
	adw_toast_set_action_target_value(self, variant);
	if (variant)
		g_variant_unref(variant);
}
void adw_toast_set_detailed_action_name(AdwToast *self, const char *detailed_action_name)
{
	g_return_if_fail(ADW_IS_TOAST(self));
	AdwToastPrivate *priv = toast_priv(self);
	char *name = NULL;
	GVariant *target = NULL;
	if (detailed_action_name &&
	    !g_action_parse_detailed_name(detailed_action_name, &name, &target, NULL))
		return;
	adw_toast_set_action_name(self, name);
	adw_toast_set_action_target_value(self, target);
	g_free(name);
	if (target)
		g_variant_unref(target);
	(void)priv;
}
AdwToastPriority adw_toast_get_priority(AdwToast *self)
{
	g_return_val_if_fail(ADW_IS_TOAST(self), ADW_TOAST_PRIORITY_NORMAL);
	return toast_priv(self)->priority;
}
void adw_toast_set_priority(AdwToast *self, AdwToastPriority priority)
{
	g_return_if_fail(ADW_IS_TOAST(self));
	AdwToastPrivate *priv = toast_priv(self);
	if (priv->priority == priority)
		return;
	priv->priority = priority;
	g_object_notify_by_pspec(G_OBJECT(self), toast_props[TOAST_PROP_PRIORITY]);
}
guint adw_toast_get_timeout(AdwToast *self)
{
	g_return_val_if_fail(ADW_IS_TOAST(self), 0);
	return toast_priv(self)->timeout;
}
void adw_toast_set_timeout(AdwToast *self, guint timeout)
{
	g_return_if_fail(ADW_IS_TOAST(self));
	AdwToastPrivate *priv = toast_priv(self);
	if (priv->timeout == timeout)
		return;
	priv->timeout = timeout;
	g_object_notify_by_pspec(G_OBJECT(self), toast_props[TOAST_PROP_TIMEOUT]);
}
GtkWidget *adw_toast_get_custom_title(AdwToast *self)
{
	g_return_val_if_fail(ADW_IS_TOAST(self), NULL);
	return toast_priv(self)->custom_title;
}
void adw_toast_set_custom_title(AdwToast *self, GtkWidget *widget)
{
	g_return_if_fail(ADW_IS_TOAST(self));
	g_return_if_fail(!widget || GTK_IS_WIDGET(widget));
	AdwToastPrivate *priv = toast_priv(self);
	if (priv->custom_title == widget)
		return;
	if (widget) {
		if (g_object_is_floating(widget))
			g_object_ref_sink(widget);
		else
			g_object_ref(widget);
	}
	g_clear_object(&priv->custom_title);
	priv->custom_title = widget;
	g_object_notify_by_pspec(G_OBJECT(self), toast_props[TOAST_PROP_CUSTOM_TITLE]);
}
gboolean adw_toast_get_use_markup(AdwToast *self)
{
	g_return_val_if_fail(ADW_IS_TOAST(self), FALSE);
	return toast_priv(self)->use_markup;
}
void adw_toast_set_use_markup(AdwToast *self, gboolean use_markup)
{
	g_return_if_fail(ADW_IS_TOAST(self));
	use_markup = use_markup != FALSE;
	AdwToastPrivate *priv = toast_priv(self);
	if (priv->use_markup == use_markup)
		return;
	priv->use_markup = use_markup;
	g_object_notify_by_pspec(G_OBJECT(self), toast_props[TOAST_PROP_USE_MARKUP]);
}

/* Overlay hook implemented below. */
static void toast_overlay_dismiss_toast(AdwToastOverlay *overlay, AdwToast *toast);

void adw_toast_dismiss(AdwToast *self)
{
	g_return_if_fail(ADW_IS_TOAST(self));
	AdwToastPrivate *priv = toast_priv(self);
	if (priv->overlay) {
		toast_overlay_dismiss_toast(priv->overlay, self);
		return;
	}
	if (!priv->dismissed) {
		priv->dismissed = TRUE;
		g_signal_emit(self, toast_signals[TOAST_SIG_DISMISSED], 0);
	}
}

/* ================================================================== */
/* AdwToastOverlay                                                    */
/* ================================================================== */

struct _AdwToastOverlay {
	GtkWidget parent_instance;
};

typedef struct {
	GtkWidget *child;
	GtkWidget *toast_box;
	GtkWidget *title_label;
	GtkWidget *action_button;
	AdwToast *active; /* owned */
	GQueue queue;     /* AdwToast* owned */
	guint timer_id;
	/* Show/hide animations and cached layers. */
	DtkTimeline *show_timeline;
	DtkLayer *show_layer;
	double show_progress;
	gboolean show_animating;
	gboolean show_layer_valid;
	int show_w;
	int show_h;
	DtkTimeline *hide_timeline;
	DtkLayer *hide_layer;
	double hide_progress;
	gboolean hide_animating;
	GdkRectangle hide_rect;
} AdwToastOverlayPrivate;

G_DEFINE_FINAL_TYPE_WITH_PRIVATE(AdwToastOverlay, adw_toast_overlay, GTK_TYPE_WIDGET)

enum {
	OVERLAY_PROP_0,
	OVERLAY_PROP_CHILD,
	N_OVERLAY_PROPS
};
static GParamSpec *overlay_props[N_OVERLAY_PROPS];

static AdwToastOverlayPrivate *overlay_priv(AdwToastOverlay *self)
{
	return g_type_instance_get_private((GTypeInstance *)self,
					   ADW_TYPE_TOAST_OVERLAY);
}

static void overlay_damage_toast_rect(AdwToastOverlay *self, const GdkRectangle *local)
{
	if (!local)
		return;
	int ox = 0, oy = 0;
	dtk_widget_get_root_offset(GTK_WIDGET(self), &ox, &oy);
	dtk_widget_queue_damage_rect(GTK_WIDGET(self), ox + local->x - 4,
				     oy + local->y - 4, local->width + 8,
				     local->height + 8);
}

static void overlay_show_drop_layer(AdwToastOverlay *self)
{
	AdwToastOverlayPrivate *priv = overlay_priv(self);
	if (priv->show_layer)
		dtk_layer_drop_surface(priv->show_layer);
	priv->show_layer_valid = FALSE;
	priv->show_w = 0;
	priv->show_h = 0;
}

static void overlay_hide_drop_layer(AdwToastOverlay *self)
{
	AdwToastOverlayPrivate *priv = overlay_priv(self);
	if (priv->hide_layer)
		dtk_layer_drop_surface(priv->hide_layer);
	priv->hide_animating = FALSE;
}

static void overlay_show_progress_cb(double progress, double elapsed_ms, gpointer data)
{
	(void)elapsed_ms;
	AdwToastOverlay *self = data;
	AdwToastOverlayPrivate *priv = overlay_priv(self);
	priv->show_progress = progress;
	if (priv->toast_box) {
		GtkWidgetPrivate *tp = dtk_widget_get_priv(priv->toast_box);
		GdkRectangle r = tp->allocation;
		overlay_damage_toast_rect(self, &r);
		r.y += (int)lrint((1.0 - progress) * (double)r.height);
		overlay_damage_toast_rect(self, &r);
	}
}

static void overlay_show_done_cb(gboolean completed, gpointer data)
{
	if (!completed)
		return;
	AdwToastOverlay *self = data;
	AdwToastOverlayPrivate *priv = overlay_priv(self);
	priv->show_animating = FALSE;
	priv->show_progress = 1.0;
	overlay_show_drop_layer(self);
	if (priv->toast_box) {
		GtkWidgetPrivate *tp = dtk_widget_get_priv(priv->toast_box);
		overlay_damage_toast_rect(self, &tp->allocation);
	}
}

static void overlay_hide_progress_cb(double progress, double elapsed_ms, gpointer data)
{
	(void)elapsed_ms;
	AdwToastOverlay *self = data;
	AdwToastOverlayPrivate *priv = overlay_priv(self);
	priv->hide_progress = progress;
	overlay_damage_toast_rect(self, &priv->hide_rect);
}

static void overlay_hide_done_cb(gboolean completed, gpointer data)
{
	if (!completed)
		return;
	AdwToastOverlay *self = data;
	AdwToastOverlayPrivate *priv = overlay_priv(self);
	GdkRectangle r = priv->hide_rect;
	priv->hide_animating = FALSE;
	priv->hide_progress = 1.0;
	overlay_hide_drop_layer(self);
	overlay_damage_toast_rect(self, &r);
}

static void overlay_start_show_animation(AdwToastOverlay *self)
{
	AdwToastOverlayPrivate *priv = overlay_priv(self);
	if (priv->show_timeline)
		dtk_timeline_stop(priv->show_timeline);
	overlay_show_drop_layer(self);
	priv->show_animating = FALSE;
	priv->show_progress = 1.0;
	if (!dtk_animations_enabled() || !gtk_widget_get_mapped(GTK_WIDGET(self)) ||
	    !priv->toast_box || !gtk_widget_get_visible(priv->toast_box))
		return;
	if (!priv->show_timeline) {
		priv->show_timeline = dtk_timeline_new(GTK_WIDGET(self));
		dtk_timeline_set_progress_func(priv->show_timeline,
					       overlay_show_progress_cb, self);
		dtk_timeline_set_done_func(priv->show_timeline,
					   overlay_show_done_cb, self);
	}
	priv->show_animating = TRUE;
	priv->show_progress = 0.0;
	dtk_timeline_start(priv->show_timeline, 200, 0.0, 1.0, dtk_ease_ease);
	if (!dtk_timeline_is_active(priv->show_timeline)) {
		priv->show_animating = FALSE;
		priv->show_progress = 1.0;
	}
}

static void overlay_start_hide_animation(AdwToastOverlay *self)
{
	AdwToastOverlayPrivate *priv = overlay_priv(self);
	if (priv->hide_timeline)
		dtk_timeline_stop(priv->hide_timeline);
	overlay_hide_drop_layer(self);
	priv->hide_animating = FALSE;
	priv->hide_progress = 1.0;
	if (!dtk_animations_enabled() || !gtk_widget_get_mapped(GTK_WIDGET(self)) ||
	    !priv->toast_box || !gtk_widget_get_visible(priv->toast_box))
		return;
	GtkWidgetPrivate *tp = dtk_widget_get_priv(priv->toast_box);
	int tw = tp->allocation.width;
	int th = tp->allocation.height;
	if (tw <= 0 || th <= 0)
		return;
	if (!priv->hide_layer)
		priv->hide_layer = dtk_layer_new();
	if (!dtk_layer_capture_widget(priv->hide_layer, tw, th, priv->toast_box, 0, 0))
		return;
	priv->hide_rect = tp->allocation;
	if (!priv->hide_timeline) {
		priv->hide_timeline = dtk_timeline_new(GTK_WIDGET(self));
		dtk_timeline_set_progress_func(priv->hide_timeline,
					       overlay_hide_progress_cb, self);
		dtk_timeline_set_done_func(priv->hide_timeline,
					   overlay_hide_done_cb, self);
	}
	priv->hide_animating = TRUE;
	priv->hide_progress = 0.0;
	dtk_timeline_start(priv->hide_timeline, 180, 0.0, 1.0, dtk_ease_out_cubic);
	if (!dtk_timeline_is_active(priv->hide_timeline)) {
		priv->hide_animating = FALSE;
		overlay_hide_drop_layer(self);
	}
}

static void overlay_refresh_content(AdwToastOverlay *self)
{
	AdwToastOverlayPrivate *priv = overlay_priv(self);
	if (!priv->active)
		return;
	AdwToast *toast = priv->active;
	AdwToastPrivate *tp = toast_priv(toast);
	gboolean has_custom = tp->custom_title != NULL;
	if (has_custom) {
		if (!gtk_widget_get_parent(tp->custom_title))
			gtk_widget_insert_before(tp->custom_title, priv->toast_box,
						 priv->action_button);
		gtk_widget_set_visible(tp->custom_title, TRUE);
		gtk_widget_set_visible(priv->title_label, FALSE);
	} else {
		if (tp->custom_title && gtk_widget_get_parent(tp->custom_title) == priv->toast_box)
			gtk_widget_unparent(tp->custom_title);
		gtk_widget_set_visible(priv->title_label, TRUE);
		char *display = tp->use_markup ? dtk_adw_strip_markup(tp->title) :
						 g_strdup(tp->title ? tp->title : "");
		gtk_label_set_text(GTK_LABEL(priv->title_label), display ? display : "");
		g_free(display);
	}
	gboolean has_button = tp->button_label && *tp->button_label;
	gtk_widget_set_visible(priv->action_button, has_button);
	if (has_button)
		gtk_button_set_label(GTK_BUTTON(priv->action_button), tp->button_label);
	dtk_adw_queue_update(GTK_WIDGET(self));
}

static void overlay_clear_timer(AdwToastOverlay *self)
{
	AdwToastOverlayPrivate *priv = overlay_priv(self);
	if (priv->timer_id) {
		guint id = priv->timer_id;
		priv->timer_id = 0;
		g_source_remove(id);
	}
}

static gboolean overlay_timeout_cb(gpointer data);
static void overlay_show_next_fixed(AdwToastOverlay *self);

static void overlay_start_timer(AdwToastOverlay *self)
{
	AdwToastOverlayPrivate *priv = overlay_priv(self);
	if (!priv->active)
		return;
	guint timeout = toast_priv(priv->active)->timeout;
	if (timeout > 0)
		priv->timer_id = g_timeout_add(timeout * 1000, overlay_timeout_cb, self);
}

static void overlay_dismiss_active(AdwToastOverlay *self, gboolean emit_signal)
{
	AdwToastOverlayPrivate *priv = overlay_priv(self);
	if (!priv->active)
		return;
	overlay_clear_timer(self);
	AdwToast *toast = priv->active;
	priv->active = NULL;
	AdwToastPrivate *tp = toast_priv(toast);
	tp->overlay = NULL;
	if (priv->show_timeline)
		dtk_timeline_stop(priv->show_timeline);
	priv->show_animating = FALSE;
	priv->show_progress = 1.0;
	overlay_show_drop_layer(self);
	overlay_start_hide_animation(self);
	if (tp->custom_title && gtk_widget_get_parent(tp->custom_title) == priv->toast_box)
		gtk_widget_unparent(tp->custom_title);
	gtk_widget_set_visible(priv->toast_box, FALSE);
	dtk_adw_queue_update(GTK_WIDGET(self));
	if (emit_signal && !tp->dismissed) {
		tp->dismissed = TRUE;
		g_signal_emit(toast, toast_signals[TOAST_SIG_DISMISSED], 0);
	}
	g_object_unref(toast);
	/* Only show next if overlay still alive and no new toast was placed. */
	overlay_show_next_fixed(self);
}

static gboolean overlay_timeout_cb(gpointer data)
{
	AdwToastOverlay *self = data;
	AdwToastOverlayPrivate *priv = overlay_priv(self);
	priv->timer_id = 0;
	if (priv->active) {
		AdwToast *toast = g_object_ref(priv->active);
		overlay_dismiss_active(self, TRUE);
		g_object_unref(toast);
	}
	return G_SOURCE_REMOVE;
}

/* Fix overlay_show_next timer startup cleanly. */
static void overlay_show_next_fixed(AdwToastOverlay *self)
{
	AdwToastOverlayPrivate *priv = overlay_priv(self);
	if (priv->active)
		return;
	AdwToast *toast = g_queue_pop_head(&priv->queue);
	if (!toast) {
		gtk_widget_set_visible(priv->toast_box, FALSE);
		dtk_adw_queue_update(GTK_WIDGET(self));
		return;
	}
	priv->active = toast;
	toast_priv(toast)->overlay = self;
	toast_priv(toast)->dismissed = FALSE;
	gtk_widget_set_visible(priv->toast_box, TRUE);
	overlay_refresh_content(self);
	overlay_start_show_animation(self);
	overlay_start_timer(self);
}

static void toast_overlay_dismiss_toast(AdwToastOverlay *overlay, AdwToast *toast)
{
	AdwToastOverlayPrivate *priv = overlay_priv(overlay);
	if (!overlay || !ADW_IS_TOAST_OVERLAY(overlay))
		return;
	if (priv->active == toast) {
		g_object_ref(toast);
		overlay_dismiss_active(overlay, TRUE);
		overlay_show_next_fixed(overlay);
		g_object_unref(toast);
		return;
	}
	GList *link = g_queue_find(&priv->queue, toast);
	if (link) {
		g_queue_delete_link(&priv->queue, link);
		AdwToastPrivate *tp = toast_priv(toast);
		tp->overlay = NULL;
		if (!tp->dismissed) {
			tp->dismissed = TRUE;
			g_signal_emit(toast, toast_signals[TOAST_SIG_DISMISSED], 0);
		}
		g_object_unref(toast);
	}
}

static void toast_action_clicked(GtkButton *button, gpointer user_data)
{
	(void)button;
	AdwToastOverlay *self = ADW_TOAST_OVERLAY(user_data);
	AdwToastOverlayPrivate *priv = overlay_priv(self);
	if (!priv->active)
		return;
	AdwToast *toast = g_object_ref(priv->active);
	AdwToastPrivate *tp = toast_priv(toast);
	g_signal_emit(toast, toast_signals[TOAST_SIG_BUTTON_CLICKED], 0);
	if (tp->action_name && *tp->action_name) {
		if (tp->action_target)
			gtk_widget_activate_action_variant(GTK_WIDGET(self), tp->action_name,
							   tp->action_target);
		else
			gtk_widget_activate_action(GTK_WIDGET(self), tp->action_name, NULL);
	}
	if (priv->active == toast) {
		overlay_dismiss_active(self, TRUE);
		overlay_show_next_fixed(self);
	}
	g_object_unref(toast);
}

static void adw_toast_overlay_get_property(GObject *object, guint prop_id, GValue *value,
					   GParamSpec *pspec)
{
	(void)pspec;
	AdwToastOverlay *self = ADW_TOAST_OVERLAY(object);
	AdwToastOverlayPrivate *priv = overlay_priv(self);
	if (prop_id == OVERLAY_PROP_CHILD)
		g_value_set_object(value, priv->child);
	else
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
}

static void adw_toast_overlay_set_property(GObject *object, guint prop_id,
					   const GValue *value, GParamSpec *pspec)
{
	(void)pspec;
	AdwToastOverlay *self = ADW_TOAST_OVERLAY(object);
	if (prop_id == OVERLAY_PROP_CHILD)
		adw_toast_overlay_set_child(self, g_value_get_object(value));
	else
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
}

static void overlay_child_weak(gpointer data, GObject *where)
{
	(void)where;
	AdwToastOverlay *self = ADW_TOAST_OVERLAY(data);
	if (!self || !ADW_IS_TOAST_OVERLAY(self))
		return;
	overlay_priv(self)->child = NULL;
}

static void adw_toast_overlay_compute_expand(GtkWidget *widget, gboolean *hexpand,
					      gboolean *vexpand)
{
	AdwToastOverlay *self = ADW_TOAST_OVERLAY(widget);
	AdwToastOverlayPrivate *priv = overlay_priv(self);
	if (!priv || !priv->child)
		return;
	if (!*hexpand &&
	    dtk_widget_compute_expand(priv->child, GTK_ORIENTATION_HORIZONTAL))
		*hexpand = TRUE;
	if (!*vexpand &&
	    dtk_widget_compute_expand(priv->child, GTK_ORIENTATION_VERTICAL))
		*vexpand = TRUE;
}

static void adw_toast_overlay_measure(GtkWidget *widget, GtkOrientation orientation,
				      int for_size, int *minimum, int *natural,
				      int *minimum_baseline, int *natural_baseline)
{
	AdwToastOverlay *self = ADW_TOAST_OVERLAY(widget);
	AdwToastOverlayPrivate *priv = overlay_priv(self);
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

static void adw_toast_overlay_size_allocate(GtkWidget *widget, int width, int height,
					    int baseline)
{
	AdwToastOverlay *self = ADW_TOAST_OVERLAY(widget);
	AdwToastOverlayPrivate *priv = overlay_priv(self);
	const DtkCssStyle *css = dtk_widget_get_css_style(widget);
	int pl = css->padding_left, pr = css->padding_right;
	int pt = css->padding_top, pb = css->padding_bottom;
	int cw = width - pl - pr, ch = height - pt - pb;
	if (cw < 0)
		cw = 0;
	if (ch < 0)
		ch = 0;
	if (priv->child && gtk_widget_should_layout(priv->child))
		dtk_widget_layout_child(widget, priv->child, pl, pt, cw, ch, baseline);
	if (!priv->toast_box || !gtk_widget_get_visible(priv->toast_box))
		return;
	int min_w = 0, nat_w = 0, min_h = 0, nat_h = 0;
	gtk_widget_measure(priv->toast_box, GTK_ORIENTATION_HORIZONTAL, -1, &min_w,
			   &nat_w, NULL, NULL);
	int tw = nat_w;
	int avail = width - 32;
	if (tw > avail)
		tw = MAX(min_w, avail);
	if (tw < 1)
		tw = 1;
	gtk_widget_measure(priv->toast_box, GTK_ORIENTATION_VERTICAL, tw, &min_h, &nat_h,
			   NULL, NULL);
	int th = nat_h;
	if (th > height - 32)
		th = MAX(min_h, height - 32);
	if (th < 1)
		th = 1;
	int x = (width - tw) / 2;
	if (x < 16)
		x = 16;
	if (x + tw > width - 16)
		x = MAX(0, width - 16 - tw);
	int y = height - th - 24;
	if (y < 16)
		y = 16;
	GtkAllocation alloc = GDK_RECTANGLE_INIT(x, y, tw, th);
	gtk_widget_size_allocate(priv->toast_box, &alloc, -1);
}

static void adw_toast_overlay_snapshot(GtkWidget *widget, GtkSnapshot *snapshot)
{
	AdwToastOverlay *self = ADW_TOAST_OVERLAY(widget);
	AdwToastOverlayPrivate *priv = overlay_priv(self);
	dtk_widget_paint_background(widget, snapshot, 0.0f);
	if (priv->child && gtk_widget_get_visible(priv->child))
		gtk_widget_snapshot_child(widget, priv->child, snapshot);
	if (priv->toast_box && gtk_widget_get_visible(priv->toast_box)) {
		GtkWidgetPrivate *tp = dtk_widget_get_priv(priv->toast_box);
		int tw = tp->allocation.width;
		int th = tp->allocation.height;
		if (priv->show_animating && tw > 0 && th > 0) {
			double p = priv->show_progress;
			if (p < 0.0)
				p = 0.0;
			if (p > 1.0)
				p = 1.0;
			if (!priv->show_layer)
				priv->show_layer = dtk_layer_new();
			if (!priv->show_layer_valid || priv->show_w != tw ||
			    priv->show_h != th) {
				priv->show_layer_valid = dtk_layer_capture_widget(
					priv->show_layer, tw, th, priv->toast_box, 0, 0);
				priv->show_w = tw;
				priv->show_h = th;
			}
			if (priv->show_layer_valid &&
			    dtk_layer_get_surface(priv->show_layer)) {
				float offset = (float)((1.0 - p) * (double)th);
				gtk_snapshot_push_clip(snapshot,
					&GRAPHENE_RECT_INIT(0.0f, 0.0f,
							    (float)gtk_widget_get_width(widget),
							    (float)gtk_widget_get_height(widget)));
				dtk_snapshot_append_layer(snapshot, priv->show_layer,
							  (float)tp->allocation.x,
							  (float)tp->allocation.y + offset,
							  1.0f, 1.0f, (float)p);
				gtk_snapshot_pop(snapshot);
			} else {
				gtk_snapshot_save(snapshot);
				gtk_snapshot_translate(snapshot,
					&GRAPHENE_POINT_INIT(tp->allocation.x,
							     tp->allocation.y +
							     (int)lrint((1.0 - p) * th)));
				gtk_snapshot_push_opacity(snapshot, p);
				gtk_widget_snapshot_child(widget, priv->toast_box, snapshot);
				gtk_snapshot_pop(snapshot);
				gtk_snapshot_restore(snapshot);
			}
		} else {
			gtk_widget_snapshot_child(widget, priv->toast_box, snapshot);
		}
	}
	if (priv->hide_animating && dtk_layer_get_surface(priv->hide_layer)) {
		double p = priv->hide_progress;
		if (p < 0.0)
			p = 0.0;
		if (p > 1.0)
			p = 1.0;
		float scale = (float)(1.0 - 0.15 * p);
		float opacity = (float)(1.0 - p);
		float x = (float)priv->hide_rect.x;
		float y = (float)priv->hide_rect.y;
		float w = (float)priv->hide_rect.width;
		float h = (float)priv->hide_rect.height;
		float sw = w * scale;
		float sh = h * scale;
		gtk_snapshot_push_clip(snapshot,
			&GRAPHENE_RECT_INIT(0.0f, 0.0f, (float)gtk_widget_get_width(widget),
					    (float)gtk_widget_get_height(widget)));
		dtk_snapshot_append_layer(snapshot, priv->hide_layer,
					  x + (w - sw) * 0.5f, y + (h - sh) * 0.5f,
					  scale, scale, opacity);
		gtk_snapshot_pop(snapshot);
	}
}

static void adw_toast_overlay_dispose(GObject *object)
{
	AdwToastOverlay *self = ADW_TOAST_OVERLAY(object);
	AdwToastOverlayPrivate *priv = overlay_priv(self);
	if (priv->timer_id) {
		guint id = priv->timer_id;
		priv->timer_id = 0;
		g_source_remove(id);
	}
	if (priv->active) {
		AdwToast *toast = priv->active;
		priv->active = NULL;
		toast_priv(toast)->overlay = NULL;
		g_object_unref(toast);
	}
	if (priv->show_timeline) {
		dtk_timeline_free(priv->show_timeline);
		priv->show_timeline = NULL;
	}
	if (priv->hide_timeline) {
		dtk_timeline_free(priv->hide_timeline);
		priv->hide_timeline = NULL;
	}
	if (priv->show_layer) {
		dtk_layer_unref(priv->show_layer);
		priv->show_layer = NULL;
	}
	if (priv->hide_layer) {
		dtk_layer_unref(priv->hide_layer);
		priv->hide_layer = NULL;
	}
	AdwToast *toast;
	while ((toast = g_queue_pop_head(&priv->queue))) {
		toast_priv(toast)->overlay = NULL;
		g_object_unref(toast);
	}
	if (priv->child) {
		g_object_weak_unref(G_OBJECT(priv->child), overlay_child_weak, self);
		priv->child = NULL;
	}
	priv->toast_box = NULL;
	priv->title_label = NULL;
	priv->action_button = NULL;
	G_OBJECT_CLASS(adw_toast_overlay_parent_class)->dispose(object);
}

static void adw_toast_overlay_class_init(AdwToastOverlayClass *klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS(klass);
	GtkWidgetClass *widget_class = GTK_WIDGET_CLASS(klass);
	object_class->get_property = adw_toast_overlay_get_property;
	object_class->set_property = adw_toast_overlay_set_property;
	object_class->dispose = adw_toast_overlay_dispose;
	widget_class->measure = adw_toast_overlay_measure;
	widget_class->size_allocate = adw_toast_overlay_size_allocate;
	widget_class->compute_expand = adw_toast_overlay_compute_expand;
	widget_class->snapshot = adw_toast_overlay_snapshot;

	overlay_props[OVERLAY_PROP_CHILD] =
		g_param_spec_object("child", "Child", "Child widget", GTK_TYPE_WIDGET,
				    G_PARAM_READWRITE);
	g_object_class_install_properties(object_class, N_OVERLAY_PROPS, overlay_props);
	gtk_widget_class_set_css_name(widget_class, "toastoverlay");
}

static void adw_toast_overlay_init(AdwToastOverlay *self)
{
	AdwToastOverlayPrivate *priv = overlay_priv(self);
	g_queue_init(&priv->queue);
	priv->toast_box = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 12);
	gtk_widget_add_css_class(priv->toast_box, "toast");
	gtk_widget_set_valign(priv->toast_box, GTK_ALIGN_END);
	gtk_widget_set_halign(priv->toast_box, GTK_ALIGN_CENTER);
	gtk_widget_set_visible(priv->toast_box, FALSE);
	gtk_widget_set_parent(priv->toast_box, GTK_WIDGET(self));

	priv->title_label = gtk_label_new("");
	gtk_widget_set_hexpand(priv->title_label, TRUE);
	gtk_label_set_xalign(GTK_LABEL(priv->title_label), 0.0f);
	gtk_widget_set_valign(priv->title_label, GTK_ALIGN_CENTER);
	gtk_widget_set_can_target(priv->title_label, FALSE);
	gtk_widget_add_css_class(priv->title_label, "toast-title");
	gtk_box_append(GTK_BOX(priv->toast_box), priv->title_label);

	priv->action_button = gtk_button_new_with_label("");
	gtk_widget_add_css_class(priv->action_button, "flat");
	gtk_widget_add_css_class(priv->action_button, "toast-button");
	gtk_widget_set_valign(priv->action_button, GTK_ALIGN_CENTER);
	gtk_widget_set_visible(priv->action_button, FALSE);
	gtk_box_append(GTK_BOX(priv->toast_box), priv->action_button);
	g_signal_connect(priv->action_button, "clicked",
			 G_CALLBACK(toast_action_clicked), self);
}

GtkWidget *adw_toast_overlay_new(void)
{
	return g_object_new(ADW_TYPE_TOAST_OVERLAY, NULL);
}

GtkWidget *adw_toast_overlay_get_child(AdwToastOverlay *self)
{
	g_return_val_if_fail(ADW_IS_TOAST_OVERLAY(self), NULL);
	return overlay_priv(self)->child;
}

void adw_toast_overlay_set_child(AdwToastOverlay *self, GtkWidget *child)
{
	g_return_if_fail(ADW_IS_TOAST_OVERLAY(self));
	g_return_if_fail(!child || GTK_IS_WIDGET(child));
	AdwToastOverlayPrivate *priv = overlay_priv(self);
	if (priv->child == child)
		return;
	if (priv->child) {
		GtkWidget *old = priv->child;
		g_object_weak_unref(G_OBJECT(old), overlay_child_weak, self);
		priv->child = NULL;
		if (gtk_widget_get_parent(old) == GTK_WIDGET(self))
			gtk_widget_unparent(old);
	}
	if (child) {
		if (gtk_widget_get_parent(child)) {
			g_warning("adw_toast_overlay_set_child: child already has a parent");
			return;
		}
		priv->child = child;
		g_object_weak_ref(G_OBJECT(child), overlay_child_weak, self);
		gtk_widget_insert_before(child, GTK_WIDGET(self), priv->toast_box);
	}
	g_object_notify_by_pspec(G_OBJECT(self), overlay_props[OVERLAY_PROP_CHILD]);
	dtk_adw_queue_update(GTK_WIDGET(self));
}

void adw_toast_overlay_add_toast(AdwToastOverlay *self, AdwToast *toast)
{
	g_return_if_fail(ADW_IS_TOAST_OVERLAY(self));
	g_return_if_fail(ADW_IS_TOAST(toast));
	AdwToastOverlayPrivate *priv = overlay_priv(self);
	AdwToastPrivate *tp = toast_priv(toast);
	/* Takes ownership of the caller's reference (transfer full). */
	tp->overlay = self;
	tp->dismissed = FALSE;
	if (!priv->active) {
		priv->active = toast;
		gtk_widget_set_visible(priv->toast_box, TRUE);
		overlay_refresh_content(self);
		overlay_start_show_animation(self);
		overlay_clear_timer(self);
		overlay_start_timer(self);
		dtk_adw_queue_update(GTK_WIDGET(self));
		return;
	}
	if (tp->priority == ADW_TOAST_PRIORITY_HIGH &&
	    toast_priv(priv->active)->priority < ADW_TOAST_PRIORITY_HIGH) {
		g_queue_push_head(&priv->queue, toast);
		g_object_ref(self);
		overlay_dismiss_active(self, TRUE);
		overlay_show_next_fixed(self);
		g_object_unref(self);
		return;
	}
	if (tp->priority == ADW_TOAST_PRIORITY_HIGH) {
		/* Insert after other high priority toasts. */
		GList *link = priv->queue.head;
		while (link) {
			AdwToast *q = link->data;
			if (toast_priv(q)->priority < ADW_TOAST_PRIORITY_HIGH)
				break;
			link = link->next;
		}
		if (link)
			g_queue_insert_before(&priv->queue, link, toast);
		else
			g_queue_push_tail(&priv->queue, toast);
	} else {
		g_queue_push_tail(&priv->queue, toast);
	}
}

void adw_toast_overlay_dismiss_all(AdwToastOverlay *self)
{
	g_return_if_fail(ADW_IS_TOAST_OVERLAY(self));
	AdwToastOverlayPrivate *priv = overlay_priv(self);
	overlay_clear_timer(self);
	if (priv->show_timeline)
		dtk_timeline_stop(priv->show_timeline);
	if (priv->hide_timeline)
		dtk_timeline_stop(priv->hide_timeline);
	priv->show_animating = FALSE;
	overlay_show_drop_layer(self);
	overlay_hide_drop_layer(self);

	if (priv->active) {
		AdwToast *toast = priv->active;
		priv->active = NULL;
		AdwToastPrivate *tp = toast_priv(toast);
		tp->overlay = NULL;
		if (tp->custom_title &&
		    gtk_widget_get_parent(tp->custom_title) == priv->toast_box)
			gtk_widget_unparent(tp->custom_title);
		gtk_widget_set_visible(priv->toast_box, FALSE);
		if (!tp->dismissed) {
			tp->dismissed = TRUE;
			g_signal_emit(toast, toast_signals[TOAST_SIG_DISMISSED], 0);
		}
		g_object_unref(toast);
		dtk_adw_queue_update(GTK_WIDGET(self));
	}
	GPtrArray *queued = g_ptr_array_new();
	AdwToast *toast;
	while ((toast = g_queue_pop_head(&priv->queue)))
		g_ptr_array_add(queued, toast);
	for (guint i = 0; i < queued->len; i++) {
		toast = g_ptr_array_index(queued, i);
		AdwToastPrivate *tp = toast_priv(toast);
		tp->overlay = NULL;
		if (!tp->dismissed) {
			tp->dismissed = TRUE;
			g_signal_emit(toast, toast_signals[TOAST_SIG_DISMISSED], 0);
		}
		g_object_unref(toast);
	}
	g_ptr_array_free(queued, TRUE);
	overlay_show_next_fixed(self);
}
