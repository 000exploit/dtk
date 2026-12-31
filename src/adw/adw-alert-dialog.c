/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * AdwAlertDialog and the deprecated AdwMessageDialog.
 */
#include "adw-private.h"

#include <stdarg.h>
#include <string.h>

typedef struct {
	char *id;
	char *label;
	AdwResponseAppearance appearance;
	gboolean enabled;
	GtkWidget *button;
} AlertResponse;

typedef struct {
	GObject *owner;
	GtkWidget *box;
	GtkWidget *heading_label;
	GtkWidget *body_label;
	GtkWidget *extra_box;
	GtkWidget *response_box;
	char *heading;
	char *body;
	gboolean heading_markup;
	gboolean body_markup;
	GtkWidget *extra_child;
	GPtrArray *responses;
	char *default_response;
	char *close_response;
	gboolean prefer_wide;
	guint response_signal;
	GTask *task;
	GCancellable *cancellable;
	guint cancel_poll_id;
	char *last_response;
} AlertData;

typedef struct {
	AlertData alert;
} AdwAlertDialogPrivate;

typedef struct {
	AlertData alert;
} AdwMessageDialogPrivate;

static guint message_signals[2];

static void alert_dialog_emit_response(AdwAlertDialog *self, const char *id);
static void alert_data_emit_response(AlertData *data, const char *id);
static void alert_data_rebuild_buttons(AlertData *data);

static void alert_response_free(gpointer p)
{
	AlertResponse *r = p;
	g_free(r->id);
	g_free(r->label);
	g_free(r);
}

static AlertResponse *alert_find_response(AlertData *data, const char *id)
{
	if (!id)
		return NULL;
	for (guint i = 0; i < data->responses->len; i++) {
		AlertResponse *r = g_ptr_array_index(data->responses, i);
		if (g_strcmp0(r->id, id) == 0)
			return r;
	}
	return NULL;
}

static void alert_data_init(AlertData *data, GObject *owner, guint response_signal,
			    const char *extra_class)
{
	memset(data, 0, sizeof(*data));
	data->owner = owner;
	data->response_signal = response_signal;
	data->heading = g_strdup("");
	data->body = g_strdup("");
	data->close_response = g_strdup("close");
	data->responses = g_ptr_array_new_with_free_func(alert_response_free);

	/* Match libadwaita's alert layout: a message area with centered heading
	 * and body, followed by a homogeneous response area whose buttons fill the
	 * available width equally. */
	data->box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
	gtk_widget_add_css_class(data->box, "alert-dialog");
	if (extra_class)
		gtk_widget_add_css_class(data->box, extra_class);

	GtkWidget *message_box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
	gtk_widget_add_css_class(message_box, "message-area");
	gtk_box_append(GTK_BOX(data->box), message_box);

	data->heading_label = dtk_adw_label_new("", "alert-dialog-heading");
	gtk_label_set_xalign(GTK_LABEL(data->heading_label), 0.5f);
	gtk_label_set_justify(GTK_LABEL(data->heading_label), GTK_JUSTIFY_CENTER);
	gtk_label_set_wrap(GTK_LABEL(data->heading_label), TRUE);
	gtk_label_set_wrap_mode(GTK_LABEL(data->heading_label), PANGO_WRAP_WORD_CHAR);
	gtk_widget_add_css_class(data->heading_label, "title-2");
	gtk_widget_add_css_class(data->heading_label, "heading-bin");
	gtk_widget_set_visible(data->heading_label, FALSE);
	gtk_box_append(GTK_BOX(message_box), data->heading_label);

	data->body_label = dtk_adw_label_new("", "alert-dialog-body");
	gtk_label_set_xalign(GTK_LABEL(data->body_label), 0.5f);
	gtk_label_set_justify(GTK_LABEL(data->body_label), GTK_JUSTIFY_CENTER);
	gtk_label_set_wrap(GTK_LABEL(data->body_label), TRUE);
	gtk_label_set_wrap_mode(GTK_LABEL(data->body_label), PANGO_WRAP_WORD_CHAR);
	gtk_widget_add_css_class(data->body_label, "body");
	gtk_widget_set_visible(data->body_label, FALSE);
	gtk_box_append(GTK_BOX(message_box), data->body_label);

	data->extra_box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 6);
	gtk_widget_add_css_class(data->extra_box, "extra-child");
	gtk_widget_add_css_class(data->extra_box, "child");
	gtk_box_append(GTK_BOX(message_box), data->extra_box);

	data->response_box = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
	gtk_widget_add_css_class(data->response_box, "response-area");
	gtk_box_set_homogeneous(GTK_BOX(data->response_box), TRUE);
	gtk_widget_set_halign(data->response_box, GTK_ALIGN_FILL);
	gtk_widget_set_valign(data->response_box, GTK_ALIGN_END);
	gtk_widget_set_hexpand(data->response_box, TRUE);
	gtk_box_append(GTK_BOX(data->box), data->response_box);
}

static void alert_data_update_labels(AlertData *data)
{
	char *h = data->heading_markup ? dtk_adw_strip_markup(data->heading) :
					 g_strdup(data->heading);
	char *b = data->body_markup ? dtk_adw_strip_markup(data->body) :
				      g_strdup(data->body);
	gtk_label_set_text(GTK_LABEL(data->heading_label), h ? h : "");
	gtk_label_set_text(GTK_LABEL(data->body_label), b ? b : "");
	gboolean has_heading = h && *h;
	gboolean has_body = b && *b;
	gtk_widget_set_visible(data->heading_label, has_heading);
	gtk_widget_set_visible(data->body_label, has_body);
	GtkWidget *message_box = gtk_widget_get_first_child(data->box);
	if (message_box) {
		if (has_heading)
			gtk_widget_add_css_class(message_box, "has-heading");
		else
			gtk_widget_remove_css_class(message_box, "has-heading");
		if (has_body)
			gtk_widget_add_css_class(message_box, "has-body");
		else
			gtk_widget_remove_css_class(message_box, "has-body");
	}
	g_free(h);
	g_free(b);
	dtk_adw_queue_update(data->box);
}

static gboolean alert_cancel_poll(gpointer user_data)
{
	AlertData *data = user_data;
	if (!data->task) {
		data->cancel_poll_id = 0;
		return G_SOURCE_REMOVE;
	}
	if (data->cancellable && g_cancellable_is_cancelled(data->cancellable)) {
		data->cancel_poll_id = 0;
		if (ADW_IS_DIALOG(data->owner))
			adw_dialog_force_close(ADW_DIALOG(data->owner));
		else if (GTK_IS_WINDOW(data->owner))
			gtk_window_close(GTK_WINDOW(data->owner));
		return G_SOURCE_REMOVE;
	}
	return G_SOURCE_CONTINUE;
}

static void alert_data_finish_task(AlertData *data, gboolean ok)
{
	if (data->cancel_poll_id) {
		guint id = data->cancel_poll_id;
		data->cancel_poll_id = 0;
		g_source_remove(id);
	}
	if (data->cancellable)
		g_clear_object(&data->cancellable);
	if (data->task) {
		GTask *task = data->task;
		data->task = NULL;
		g_task_return_boolean(task, ok);
		g_object_unref(task);
	}
}

static void alert_data_closed(AlertData *data)
{
	alert_data_finish_task(data, FALSE);
}

static void alert_data_dispose(AlertData *data)
{
	alert_data_finish_task(data, FALSE);
	if (data->extra_child) {
		g_object_remove_weak_pointer(G_OBJECT(data->extra_child),
					     (gpointer *)&data->extra_child);
		data->extra_child = NULL;
	}
	if (data->responses) {
		g_ptr_array_unref(data->responses);
		data->responses = NULL;
	}
	g_clear_pointer(&data->heading, g_free);
	g_clear_pointer(&data->body, g_free);
	g_clear_pointer(&data->default_response, g_free);
	g_clear_pointer(&data->close_response, g_free);
	g_clear_pointer(&data->last_response, g_free);
	data->box = NULL;
	data->heading_label = NULL;
	data->body_label = NULL;
	data->extra_box = NULL;
	data->response_box = NULL;
}

static void alert_data_response_stored(AlertData *data, const char *id)
{
	g_free(data->last_response);
	data->last_response = id ? g_strdup(id) : NULL;
	if (data->task) {
		if (id) {
			if (!data->cancellable ||
			    !g_cancellable_is_cancelled(data->cancellable)) {
				alert_data_finish_task(data, TRUE);
				return;
			}
		}
		alert_data_finish_task(data, FALSE);
	} else if (data->cancellable) {
		alert_data_finish_task(data, TRUE);
	}
}

static void alert_button_clicked(GtkButton *button, gpointer user_data)
{
	AlertData *data = user_data;
	const char *id = g_object_get_data(G_OBJECT(button), "dtk-alert-response-id");
	if (!id)
		return;
	if (ADW_IS_ALERT_DIALOG(data->owner))
		alert_dialog_emit_response(ADW_ALERT_DIALOG(data->owner), id);
	else
		adw_message_dialog_response(ADW_MESSAGE_DIALOG(data->owner), id);
}

static void alert_apply_button_style(GtkWidget *button, AdwResponseAppearance appearance)
{
	gtk_widget_remove_css_class(button, "suggested-action");
	gtk_widget_remove_css_class(button, "destructive-action");
	if (appearance == ADW_RESPONSE_SUGGESTED)
		gtk_widget_add_css_class(button, "suggested-action");
	else if (appearance == ADW_RESPONSE_DESTRUCTIVE)
		gtk_widget_add_css_class(button, "destructive-action");
}

static void alert_data_rebuild_buttons(AlertData *data)
{
	while (gtk_widget_get_first_child(data->response_box)) {
		GtkWidget *c = gtk_widget_get_first_child(data->response_box);
		gtk_box_remove(GTK_BOX(data->response_box), c);
	}
	for (guint i = 0; i < data->responses->len; i++) {
		AlertResponse *r = g_ptr_array_index(data->responses, i);
		r->button = NULL;
		GtkWidget *button = gtk_button_new_with_label(
			r->label ? r->label : (r->id ? r->id : ""));
		alert_apply_button_style(button, r->appearance);
		gtk_widget_set_sensitive(button, r->enabled);
		if (r->id)
			g_object_set_data_full(G_OBJECT(button),
					       "dtk-alert-response-id",
					       g_strdup(r->id), g_free);
		g_signal_connect(button, "clicked", G_CALLBACK(alert_button_clicked),
				 data);
		gtk_box_append(GTK_BOX(data->response_box), button);
		r->button = button;
	}
	dtk_adw_queue_update(data->box);
}

static void alert_dialog_sync_default(AdwAlertDialog *self)
{
	AdwAlertDialogPrivate *priv =
		g_type_instance_get_private((GTypeInstance *)self,
					    ADW_TYPE_ALERT_DIALOG);
	AlertData *data = &priv->alert;
	if (!data->default_response || !*data->default_response) {
		adw_dialog_set_default_widget(ADW_DIALOG(self), NULL);
		return;
	}
	AlertResponse *r = alert_find_response(data, data->default_response);
	adw_dialog_set_default_widget(ADW_DIALOG(self),
				      r && r->enabled ? r->button : NULL);
}

static void alert_data_emit_response(AlertData *data, const char *id)
{
	if (!data || !data->owner)
		return;
	g_signal_emit(data->owner, data->response_signal, 0, id ? id : "");
}

static const char *alert_data_get_response_label(AlertData *data, const char *id)
{
	AlertResponse *r = alert_find_response(data, id);
	return r ? r->label : NULL;
}

static AdwResponseAppearance alert_data_get_response_appearance(AlertData *data,
								const char *id)
{
	AlertResponse *r = alert_find_response(data, id);
	return r ? r->appearance : ADW_RESPONSE_DEFAULT;
}

static gboolean alert_data_get_response_enabled(AlertData *data, const char *id)
{
	AlertResponse *r = alert_find_response(data, id);
	return r ? r->enabled : TRUE;
}

static void alert_data_add_response(AlertData *data, const char *id,
				    const char *label)
{
	if (!id)
		return;
	AlertResponse *r = alert_find_response(data, id);
	if (r) {
		g_free(r->label);
		r->label = g_strdup(label);
	} else {
		r = g_new0(AlertResponse, 1);
		r->id = g_strdup(id);
		r->label = g_strdup(label);
		r->appearance = ADW_RESPONSE_DEFAULT;
		r->enabled = TRUE;
		g_ptr_array_add(data->responses, r);
	}
	alert_data_rebuild_buttons(data);
}

static void alert_data_remove_response(AlertData *data, const char *id)
{
	for (guint i = 0; i < data->responses->len; i++) {
		AlertResponse *r = g_ptr_array_index(data->responses, i);
		if (g_strcmp0(r->id, id) == 0) {
			g_ptr_array_remove_index(data->responses, i);
			alert_data_rebuild_buttons(data);
			return;
		}
	}
}

/* ================================================================== */
/* AdwAlertDialog                                                     */
/* ================================================================== */

G_DEFINE_TYPE_WITH_PRIVATE(AdwAlertDialog, adw_alert_dialog, ADW_TYPE_DIALOG)

enum {
	AD_PROP_0 = 6200,
	AD_PROP_HEADING,
	AD_PROP_HEADING_USE_MARKUP,
	AD_PROP_BODY,
	AD_PROP_BODY_USE_MARKUP,
	AD_PROP_EXTRA_CHILD,
	AD_PROP_PREFER_WIDE_LAYOUT,
	AD_PROP_DEFAULT_RESPONSE,
	AD_PROP_CLOSE_RESPONSE,
	N_AD_PROPS
};
enum {
	AD_SIG_RESPONSE,
	N_AD_SIGNALS
};
static GParamSpec *ad_props[N_AD_PROPS];
static guint ad_signals[N_AD_SIGNALS];

static AdwAlertDialogPrivate *ad_priv(AdwAlertDialog *self)
{
	return g_type_instance_get_private((GTypeInstance *)self,
					   ADW_TYPE_ALERT_DIALOG);
}

static void adw_alert_dialog_get_property(GObject *object, guint prop_id, GValue *value,
					  GParamSpec *pspec)
{
	(void)pspec;
	AdwAlertDialog *self = ADW_ALERT_DIALOG(object);
	AlertData *d = &ad_priv(self)->alert;
	switch (prop_id) {
	case AD_PROP_HEADING: g_value_set_string(value, d->heading); break;
	case AD_PROP_HEADING_USE_MARKUP:
		g_value_set_boolean(value, d->heading_markup); break;
	case AD_PROP_BODY: g_value_set_string(value, d->body); break;
	case AD_PROP_BODY_USE_MARKUP: g_value_set_boolean(value, d->body_markup); break;
	case AD_PROP_EXTRA_CHILD: g_value_set_object(value, d->extra_child); break;
	case AD_PROP_PREFER_WIDE_LAYOUT:
		g_value_set_boolean(value, d->prefer_wide); break;
	case AD_PROP_DEFAULT_RESPONSE:
		g_value_set_string(value, d->default_response); break;
	case AD_PROP_CLOSE_RESPONSE: g_value_set_string(value, d->close_response); break;
	default: G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec); break;
	}
}

static void adw_alert_dialog_set_property(GObject *object, guint prop_id,
					  const GValue *value, GParamSpec *pspec)
{
	(void)pspec;
	AdwAlertDialog *self = ADW_ALERT_DIALOG(object);
	switch (prop_id) {
	case AD_PROP_HEADING:
		adw_alert_dialog_set_heading(self, g_value_get_string(value)); break;
	case AD_PROP_HEADING_USE_MARKUP:
		adw_alert_dialog_set_heading_use_markup(self,
						       g_value_get_boolean(value)); break;
	case AD_PROP_BODY:
		adw_alert_dialog_set_body(self, g_value_get_string(value)); break;
	case AD_PROP_BODY_USE_MARKUP:
		adw_alert_dialog_set_body_use_markup(self,
						    g_value_get_boolean(value)); break;
	case AD_PROP_EXTRA_CHILD:
		adw_alert_dialog_set_extra_child(self, g_value_get_object(value)); break;
	case AD_PROP_PREFER_WIDE_LAYOUT:
		adw_alert_dialog_set_prefer_wide_layout(
			self, g_value_get_boolean(value)); break;
	case AD_PROP_DEFAULT_RESPONSE:
		adw_alert_dialog_set_default_response(self,
						      g_value_get_string(value)); break;
	case AD_PROP_CLOSE_RESPONSE:
		adw_alert_dialog_set_close_response(self,
						    g_value_get_string(value)); break;
	default: G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec); break;
	}
}

static void alert_dialog_response_vfunc(AdwAlertDialog *self, const char *response)
{
	AlertData *d = &ad_priv(self)->alert;
	alert_data_response_stored(d, response);
}

static void alert_dialog_close_attempt(AdwDialog *dialog)
{
	AdwAlertDialog *self = ADW_ALERT_DIALOG(dialog);
	AlertData *d = &ad_priv(self)->alert;
	if (!adw_dialog_get_can_close(dialog))
		return;
	if (d->close_response && *d->close_response) {
		alert_dialog_emit_response(self, d->close_response);
		return;
	}
	AdwDialogClass *parent =
		ADW_DIALOG_CLASS(g_type_class_peek_parent(ADW_ALERT_DIALOG_GET_CLASS(self)));
	if (parent && parent->close_attempt)
		parent->close_attempt(dialog);
}

static void alert_dialog_on_closed(AdwDialog *dialog, gpointer data)
{
	(void)data;
	alert_data_closed(&ad_priv(ADW_ALERT_DIALOG(dialog))->alert);
}

static void adw_alert_dialog_dispose(GObject *object)
{
	AdwAlertDialog *self = ADW_ALERT_DIALOG(object);
	g_signal_handlers_disconnect_by_func(self, G_CALLBACK(alert_dialog_on_closed),
					     NULL);
	alert_data_dispose(&ad_priv(self)->alert);
	G_OBJECT_CLASS(adw_alert_dialog_parent_class)->dispose(object);
}

static void adw_alert_dialog_class_init(AdwAlertDialogClass *klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS(klass);
	AdwDialogClass *dialog_class = ADW_DIALOG_CLASS(klass);
	object_class->get_property = adw_alert_dialog_get_property;
	object_class->set_property = adw_alert_dialog_set_property;
	object_class->dispose = adw_alert_dialog_dispose;
	dialog_class->close_attempt = alert_dialog_close_attempt;
	klass->response = alert_dialog_response_vfunc;

	ad_props[AD_PROP_HEADING] = g_param_spec_string(
		"heading", "Heading", "Heading", "", G_PARAM_READWRITE);
	ad_props[AD_PROP_HEADING_USE_MARKUP] = g_param_spec_boolean(
		"heading-use-markup", "Heading use markup", "Heading use markup",
		FALSE, G_PARAM_READWRITE);
	ad_props[AD_PROP_BODY] = g_param_spec_string(
		"body", "Body", "Body", "", G_PARAM_READWRITE);
	ad_props[AD_PROP_BODY_USE_MARKUP] = g_param_spec_boolean(
		"body-use-markup", "Body use markup", "Body use markup", FALSE,
		G_PARAM_READWRITE);
	ad_props[AD_PROP_EXTRA_CHILD] = g_param_spec_object(
		"extra-child", "Extra child", "Extra child", GTK_TYPE_WIDGET,
		G_PARAM_READWRITE);
	ad_props[AD_PROP_PREFER_WIDE_LAYOUT] = g_param_spec_boolean(
		"prefer-wide-layout", "Prefer wide layout", "Prefer wide layout",
		FALSE, G_PARAM_READWRITE);
	ad_props[AD_PROP_DEFAULT_RESPONSE] = g_param_spec_string(
		"default-response", "Default response", "Default response", NULL,
		G_PARAM_READWRITE);
	ad_props[AD_PROP_CLOSE_RESPONSE] = g_param_spec_string(
		"close-response", "Close response", "Close response", "close",
		G_PARAM_READWRITE);
	g_object_class_install_properties(object_class, N_AD_PROPS, ad_props);

	ad_signals[AD_SIG_RESPONSE] = g_signal_new(
		"response", ADW_TYPE_ALERT_DIALOG, G_SIGNAL_RUN_LAST,
		G_STRUCT_OFFSET(AdwAlertDialogClass, response), NULL, NULL, NULL,
		G_TYPE_NONE, 1, G_TYPE_STRING);
}

static void adw_alert_dialog_init(AdwAlertDialog *self)
{
	AdwAlertDialogPrivate *priv = ad_priv(self);
	alert_data_init(&priv->alert, G_OBJECT(self), ad_signals[AD_SIG_RESPONSE],
			"alert-dialog");
	gtk_widget_add_css_class(GTK_WIDGET(self), "alert");
	adw_dialog_set_child(ADW_DIALOG(self), priv->alert.box);
	alert_data_update_labels(&priv->alert);
	g_signal_connect(self, "closed", G_CALLBACK(alert_dialog_on_closed), NULL);
	adw_dialog_set_content_width(ADW_DIALOG(self), 360);
}

AdwDialog *adw_alert_dialog_new(const char *heading, const char *body)
{
	return ADW_DIALOG(g_object_new(ADW_TYPE_ALERT_DIALOG,
				       "heading", heading ? heading : "",
				       "body", body ? body : "", NULL));
}

const char *adw_alert_dialog_get_heading(AdwAlertDialog *self)
{
	g_return_val_if_fail(ADW_IS_ALERT_DIALOG(self), NULL);
	return ad_priv(self)->alert.heading;
}
void adw_alert_dialog_set_heading(AdwAlertDialog *self, const char *heading)
{
	g_return_if_fail(ADW_IS_ALERT_DIALOG(self));
	AdwAlertDialogPrivate *priv = ad_priv(self);
	if (!heading)
		heading = "";
	if (g_strcmp0(priv->alert.heading, heading) == 0)
		return;
	g_free(priv->alert.heading);
	priv->alert.heading = g_strdup(heading);
	alert_data_update_labels(&priv->alert);
	g_object_notify_by_pspec(G_OBJECT(self), ad_props[AD_PROP_HEADING]);
}
gboolean adw_alert_dialog_get_heading_use_markup(AdwAlertDialog *self)
{
	g_return_val_if_fail(ADW_IS_ALERT_DIALOG(self), FALSE);
	return ad_priv(self)->alert.heading_markup;
}
void adw_alert_dialog_set_heading_use_markup(AdwAlertDialog *self, gboolean markup)
{
	g_return_if_fail(ADW_IS_ALERT_DIALOG(self));
	AdwAlertDialogPrivate *priv = ad_priv(self);
	markup = markup != FALSE;
	if (priv->alert.heading_markup == markup)
		return;
	priv->alert.heading_markup = markup;
	alert_data_update_labels(&priv->alert);
	g_object_notify_by_pspec(G_OBJECT(self), ad_props[AD_PROP_HEADING_USE_MARKUP]);
}
void adw_alert_dialog_format_heading(AdwAlertDialog *self, const char *format, ...)
{
	g_return_if_fail(ADW_IS_ALERT_DIALOG(self));
	va_list ap;
	va_start(ap, format);
	char *text = g_strdup_vprintf(format ? format : "", ap);
	va_end(ap);
	adw_alert_dialog_set_heading_use_markup(self, FALSE);
	adw_alert_dialog_set_heading(self, text);
	g_free(text);
}
void adw_alert_dialog_format_heading_markup(AdwAlertDialog *self, const char *format, ...)
{
	g_return_if_fail(ADW_IS_ALERT_DIALOG(self));
	va_list ap;
	va_start(ap, format);
	char *text = g_strdup_vprintf(format ? format : "", ap);
	va_end(ap);
	adw_alert_dialog_set_heading_use_markup(self, TRUE);
	adw_alert_dialog_set_heading(self, text);
	g_free(text);
}
const char *adw_alert_dialog_get_body(AdwAlertDialog *self)
{
	g_return_val_if_fail(ADW_IS_ALERT_DIALOG(self), NULL);
	return ad_priv(self)->alert.body;
}
void adw_alert_dialog_set_body(AdwAlertDialog *self, const char *body)
{
	g_return_if_fail(ADW_IS_ALERT_DIALOG(self));
	AdwAlertDialogPrivate *priv = ad_priv(self);
	if (!body)
		body = "";
	if (g_strcmp0(priv->alert.body, body) == 0)
		return;
	g_free(priv->alert.body);
	priv->alert.body = g_strdup(body);
	alert_data_update_labels(&priv->alert);
	g_object_notify_by_pspec(G_OBJECT(self), ad_props[AD_PROP_BODY]);
}
gboolean adw_alert_dialog_get_body_use_markup(AdwAlertDialog *self)
{
	g_return_val_if_fail(ADW_IS_ALERT_DIALOG(self), FALSE);
	return ad_priv(self)->alert.body_markup;
}
void adw_alert_dialog_set_body_use_markup(AdwAlertDialog *self, gboolean markup)
{
	g_return_if_fail(ADW_IS_ALERT_DIALOG(self));
	AdwAlertDialogPrivate *priv = ad_priv(self);
	markup = markup != FALSE;
	if (priv->alert.body_markup == markup)
		return;
	priv->alert.body_markup = markup;
	alert_data_update_labels(&priv->alert);
	g_object_notify_by_pspec(G_OBJECT(self), ad_props[AD_PROP_BODY_USE_MARKUP]);
}
void adw_alert_dialog_format_body(AdwAlertDialog *self, const char *format, ...)
{
	g_return_if_fail(ADW_IS_ALERT_DIALOG(self));
	va_list ap;
	va_start(ap, format);
	char *text = g_strdup_vprintf(format ? format : "", ap);
	va_end(ap);
	adw_alert_dialog_set_body_use_markup(self, FALSE);
	adw_alert_dialog_set_body(self, text);
	g_free(text);
}
void adw_alert_dialog_format_body_markup(AdwAlertDialog *self, const char *format, ...)
{
	g_return_if_fail(ADW_IS_ALERT_DIALOG(self));
	va_list ap;
	va_start(ap, format);
	char *text = g_strdup_vprintf(format ? format : "", ap);
	va_end(ap);
	adw_alert_dialog_set_body_use_markup(self, TRUE);
	adw_alert_dialog_set_body(self, text);
	g_free(text);
}
GtkWidget *adw_alert_dialog_get_extra_child(AdwAlertDialog *self)
{
	g_return_val_if_fail(ADW_IS_ALERT_DIALOG(self), NULL);
	return ad_priv(self)->alert.extra_child;
}
void adw_alert_dialog_set_extra_child(AdwAlertDialog *self, GtkWidget *child)
{
	g_return_if_fail(ADW_IS_ALERT_DIALOG(self));
	g_return_if_fail(!child || GTK_IS_WIDGET(child));
	AdwAlertDialogPrivate *priv = ad_priv(self);
	AlertData *d = &priv->alert;
	if (d->extra_child == child)
		return;
	if (d->extra_child) {
		GtkWidget *old = d->extra_child;
		d->extra_child = NULL;
		g_object_remove_weak_pointer(G_OBJECT(old), (gpointer *)&d->extra_child);
		if (gtk_widget_get_parent(old) == d->extra_box)
			gtk_widget_unparent(old);
	}
	if (child) {
		if (gtk_widget_get_parent(child)) {
			g_warning("adw_alert_dialog_set_extra_child: child already "
				  "has a parent");
			return;
		}
		d->extra_child = child;
		g_object_add_weak_pointer(G_OBJECT(child),
					  (gpointer *)&d->extra_child);
		gtk_box_append(GTK_BOX(d->extra_box), child);
	}
	dtk_adw_queue_update(d->box);
	g_object_notify_by_pspec(G_OBJECT(self), ad_props[AD_PROP_EXTRA_CHILD]);
}
gboolean adw_alert_dialog_get_prefer_wide_layout(AdwAlertDialog *self)
{
	g_return_val_if_fail(ADW_IS_ALERT_DIALOG(self), FALSE);
	return ad_priv(self)->alert.prefer_wide;
}
void adw_alert_dialog_set_prefer_wide_layout(AdwAlertDialog *self, gboolean prefer)
{
	g_return_if_fail(ADW_IS_ALERT_DIALOG(self));
	AdwAlertDialogPrivate *priv = ad_priv(self);
	prefer = prefer != FALSE;
	if (priv->alert.prefer_wide == prefer)
		return;
	priv->alert.prefer_wide = prefer;
	dtk_adw_set_css_class(priv->alert.box, "wide", prefer);
	dtk_adw_queue_update(priv->alert.box);
	g_object_notify_by_pspec(G_OBJECT(self), ad_props[AD_PROP_PREFER_WIDE_LAYOUT]);
}
void adw_alert_dialog_add_response(AdwAlertDialog *self, const char *id,
				   const char *label)
{
	g_return_if_fail(ADW_IS_ALERT_DIALOG(self));
	g_return_if_fail(id != NULL);
	AlertData *d = &ad_priv(self)->alert;
	alert_data_add_response(d, id, label);
	alert_dialog_sync_default(self);
}
void adw_alert_dialog_add_responses(AdwAlertDialog *self, const char *first_id, ...)
{
	g_return_if_fail(ADW_IS_ALERT_DIALOG(self));
	if (!first_id)
		return;
	va_list ap;
	va_start(ap, first_id);
	const char *id = first_id;
	while (id) {
		const char *label = va_arg(ap, const char *);
		if (!label)
			break;
		adw_alert_dialog_add_response(self, id, label);
		id = va_arg(ap, const char *);
	}
	va_end(ap);
}
void adw_alert_dialog_remove_response(AdwAlertDialog *self, const char *id)
{
	g_return_if_fail(ADW_IS_ALERT_DIALOG(self));
	alert_data_remove_response(&ad_priv(self)->alert, id);
	alert_dialog_sync_default(self);
}
const char *adw_alert_dialog_get_response_label(AdwAlertDialog *self, const char *response)
{
	g_return_val_if_fail(ADW_IS_ALERT_DIALOG(self), NULL);
	return alert_data_get_response_label(&ad_priv(self)->alert, response);
}
void adw_alert_dialog_set_response_label(AdwAlertDialog *self, const char *response,
					 const char *label)
{
	g_return_if_fail(ADW_IS_ALERT_DIALOG(self));
	AlertResponse *r = alert_find_response(&ad_priv(self)->alert, response);
	if (!r)
		return;
	g_free(r->label);
	r->label = g_strdup(label ? label : "");
	if (r->button)
		gtk_button_set_label(GTK_BUTTON(r->button), r->label);
	dtk_adw_queue_update(ad_priv(self)->alert.box);
}
AdwResponseAppearance adw_alert_dialog_get_response_appearance(AdwAlertDialog *self,
							       const char *response)
{
	g_return_val_if_fail(ADW_IS_ALERT_DIALOG(self), ADW_RESPONSE_DEFAULT);
	return alert_data_get_response_appearance(&ad_priv(self)->alert, response);
}
void adw_alert_dialog_set_response_appearance(AdwAlertDialog *self, const char *response,
					      AdwResponseAppearance appearance)
{
	g_return_if_fail(ADW_IS_ALERT_DIALOG(self));
	AlertResponse *r = alert_find_response(&ad_priv(self)->alert, response);
	if (!r)
		return;
	r->appearance = appearance;
	if (r->button)
		alert_apply_button_style(r->button, appearance);
}
gboolean adw_alert_dialog_get_response_enabled(AdwAlertDialog *self, const char *response)
{
	g_return_val_if_fail(ADW_IS_ALERT_DIALOG(self), FALSE);
	return alert_data_get_response_enabled(&ad_priv(self)->alert, response);
}
void adw_alert_dialog_set_response_enabled(AdwAlertDialog *self, const char *response,
					   gboolean enabled)
{
	g_return_if_fail(ADW_IS_ALERT_DIALOG(self));
	AlertResponse *r = alert_find_response(&ad_priv(self)->alert, response);
	if (!r)
		return;
	enabled = enabled != FALSE;
	r->enabled = enabled;
	if (r->button)
		gtk_widget_set_sensitive(r->button, enabled);
	alert_dialog_sync_default(self);
}
const char *adw_alert_dialog_get_default_response(AdwAlertDialog *self)
{
	g_return_val_if_fail(ADW_IS_ALERT_DIALOG(self), NULL);
	return ad_priv(self)->alert.default_response;
}
void adw_alert_dialog_set_default_response(AdwAlertDialog *self, const char *response)
{
	g_return_if_fail(ADW_IS_ALERT_DIALOG(self));
	AlertData *d = &ad_priv(self)->alert;
	if (g_strcmp0(d->default_response, response) == 0)
		return;
	g_free(d->default_response);
	d->default_response = g_strdup(response);
	alert_dialog_sync_default(self);
	g_object_notify_by_pspec(G_OBJECT(self), ad_props[AD_PROP_DEFAULT_RESPONSE]);
}
const char *adw_alert_dialog_get_close_response(AdwAlertDialog *self)
{
	g_return_val_if_fail(ADW_IS_ALERT_DIALOG(self), NULL);
	return ad_priv(self)->alert.close_response;
}
void adw_alert_dialog_set_close_response(AdwAlertDialog *self, const char *response)
{
	g_return_if_fail(ADW_IS_ALERT_DIALOG(self));
	AlertData *d = &ad_priv(self)->alert;
	if (g_strcmp0(d->close_response, response) == 0)
		return;
	g_free(d->close_response);
	d->close_response = g_strdup(response);
	g_object_notify_by_pspec(G_OBJECT(self), ad_props[AD_PROP_CLOSE_RESPONSE]);
}
gboolean adw_alert_dialog_has_response(AdwAlertDialog *self, const char *response)
{
	g_return_val_if_fail(ADW_IS_ALERT_DIALOG(self), FALSE);
	return alert_find_response(&ad_priv(self)->alert, response) != NULL;
}

static void alert_dialog_emit_response(AdwAlertDialog *self, const char *id)
{
	AdwAlertDialogPrivate *priv = ad_priv(self);
	alert_data_emit_response(&priv->alert, id);
	adw_dialog_force_close(ADW_DIALOG(self));
}

void adw_alert_dialog_choose(AdwAlertDialog *self, GtkWidget *parent,
			     GCancellable *cancellable, GAsyncReadyCallback callback,
			     gpointer user_data)
{
	g_return_if_fail(ADW_IS_ALERT_DIALOG(self));
	AdwAlertDialogPrivate *priv = ad_priv(self);
	AlertData *d = &priv->alert;
	if (d->task) {
		g_warning("adw_alert_dialog_choose: dialog is already being chosen");
		return;
	}
	g_clear_pointer(&d->last_response, g_free);
	d->task = g_task_new(self, cancellable, callback, user_data);
	g_task_set_check_cancellable(d->task, TRUE);
	if (cancellable) {
		d->cancellable = g_object_ref(cancellable);
		d->cancel_poll_id = g_timeout_add(20, alert_cancel_poll, d);
	}
	if (parent)
		adw_dialog_present(ADW_DIALOG(self), parent);
	if (cancellable && g_cancellable_is_cancelled(cancellable))
		adw_dialog_force_close(ADW_DIALOG(self));
}

const char *adw_alert_dialog_choose_finish(AdwAlertDialog *self, GAsyncResult *result)
{
	g_return_val_if_fail(ADW_IS_ALERT_DIALOG(self), NULL);
	g_return_val_if_fail(G_IS_TASK(result), NULL);
	GTask *task = G_TASK(result);
	if (!g_task_is_valid(result, self))
		return NULL;
	GError *error = NULL;
	gboolean ok = g_task_propagate_boolean(task, &error);
	if (error)
		g_error_free(error);
	if (!ok)
		return NULL;
	return ad_priv(self)->alert.last_response;
}

/* ================================================================== */
/* AdwMessageDialog (deprecated)                                      */
/* ================================================================== */

G_DEFINE_TYPE_WITH_PRIVATE(AdwMessageDialog, adw_message_dialog, GTK_TYPE_WINDOW)

enum {
	MD_PROP_0 = 6400,
	MD_PROP_HEADING,
	MD_PROP_HEADING_USE_MARKUP,
	MD_PROP_BODY,
	MD_PROP_BODY_USE_MARKUP,
	MD_PROP_EXTRA_CHILD,
	MD_PROP_DEFAULT_RESPONSE,
	MD_PROP_CLOSE_RESPONSE,
	N_MD_PROPS
};
static GParamSpec *md_props[N_MD_PROPS];

static AdwMessageDialogPrivate *md_priv(AdwMessageDialog *self)
{
	return g_type_instance_get_private((GTypeInstance *)self,
					   ADW_TYPE_MESSAGE_DIALOG);
}

static void message_update_window_title(AdwMessageDialog *self)
{
	AlertData *d = &md_priv(self)->alert;
	char *h = d->heading_markup ? dtk_adw_strip_markup(d->heading) :
				      g_strdup(d->heading);
	gtk_window_set_title(GTK_WINDOW(self), h ? h : "");
	g_free(h);
}

static void adw_message_dialog_get_property(GObject *object, guint prop_id,
					    GValue *value, GParamSpec *pspec)
{
	(void)pspec;
	AdwMessageDialog *self = ADW_MESSAGE_DIALOG(object);
	AlertData *d = &md_priv(self)->alert;
	switch (prop_id) {
	case MD_PROP_HEADING: g_value_set_string(value, d->heading); break;
	case MD_PROP_HEADING_USE_MARKUP:
		g_value_set_boolean(value, d->heading_markup); break;
	case MD_PROP_BODY: g_value_set_string(value, d->body); break;
	case MD_PROP_BODY_USE_MARKUP:
		g_value_set_boolean(value, d->body_markup); break;
	case MD_PROP_EXTRA_CHILD: g_value_set_object(value, d->extra_child); break;
	case MD_PROP_DEFAULT_RESPONSE:
		g_value_set_string(value, d->default_response); break;
	case MD_PROP_CLOSE_RESPONSE: g_value_set_string(value, d->close_response); break;
	default: G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec); break;
	}
}

static void adw_message_dialog_set_property(GObject *object, guint prop_id,
					    const GValue *value, GParamSpec *pspec)
{
	(void)pspec;
	AdwMessageDialog *self = ADW_MESSAGE_DIALOG(object);
	switch (prop_id) {
	case MD_PROP_HEADING:
		adw_message_dialog_set_heading(self, g_value_get_string(value)); break;
	case MD_PROP_HEADING_USE_MARKUP:
		adw_message_dialog_set_heading_use_markup(
			self, g_value_get_boolean(value)); break;
	case MD_PROP_BODY:
		adw_message_dialog_set_body(self, g_value_get_string(value)); break;
	case MD_PROP_BODY_USE_MARKUP:
		adw_message_dialog_set_body_use_markup(
			self, g_value_get_boolean(value)); break;
	case MD_PROP_EXTRA_CHILD:
		adw_message_dialog_set_extra_child(self, g_value_get_object(value)); break;
	case MD_PROP_DEFAULT_RESPONSE:
		adw_message_dialog_set_default_response(
			self, g_value_get_string(value)); break;
	case MD_PROP_CLOSE_RESPONSE:
		adw_message_dialog_set_close_response(self,
						      g_value_get_string(value)); break;
	default: G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec); break;
	}
}

static void message_dialog_response_vfunc(AdwMessageDialog *self, const char *response)
{
	alert_data_response_stored(&md_priv(self)->alert, response);
}

static void message_dialog_destroyed(GtkWidget *widget, gpointer data)
{
	(void)data;
	AlertData *d = &md_priv(ADW_MESSAGE_DIALOG(widget))->alert;
	alert_data_closed(d);
}

static void message_dialog_on_destroy(GtkWidget *widget, gpointer data)
{
	(void)data;
	message_dialog_destroyed(widget, NULL);
}

static void adw_message_dialog_dispose(GObject *object)
{
	AdwMessageDialog *self = ADW_MESSAGE_DIALOG(object);
	alert_data_dispose(&md_priv(self)->alert);
	G_OBJECT_CLASS(adw_message_dialog_parent_class)->dispose(object);
}

static void adw_message_dialog_class_init(AdwMessageDialogClass *klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS(klass);
	object_class->get_property = adw_message_dialog_get_property;
	object_class->set_property = adw_message_dialog_set_property;
	object_class->dispose = adw_message_dialog_dispose;
	klass->response = message_dialog_response_vfunc;

	md_props[MD_PROP_HEADING] = g_param_spec_string(
		"heading", "Heading", "Heading", "", G_PARAM_READWRITE);
	md_props[MD_PROP_HEADING_USE_MARKUP] = g_param_spec_boolean(
		"heading-use-markup", "Heading use markup", "Heading use markup",
		FALSE, G_PARAM_READWRITE);
	md_props[MD_PROP_BODY] = g_param_spec_string(
		"body", "Body", "Body", "", G_PARAM_READWRITE);
	md_props[MD_PROP_BODY_USE_MARKUP] = g_param_spec_boolean(
		"body-use-markup", "Body use markup", "Body use markup", FALSE,
		G_PARAM_READWRITE);
	md_props[MD_PROP_EXTRA_CHILD] = g_param_spec_object(
		"extra-child", "Extra child", "Extra child", GTK_TYPE_WIDGET,
		G_PARAM_READWRITE);
	md_props[MD_PROP_DEFAULT_RESPONSE] = g_param_spec_string(
		"default-response", "Default response", "Default response", NULL,
		G_PARAM_READWRITE);
	md_props[MD_PROP_CLOSE_RESPONSE] = g_param_spec_string(
		"close-response", "Close response", "Close response", "close",
		G_PARAM_READWRITE);
	g_object_class_install_properties(object_class, N_MD_PROPS, md_props);

	message_signals[0] = g_signal_new(
		"response", ADW_TYPE_MESSAGE_DIALOG, G_SIGNAL_RUN_LAST,
		G_STRUCT_OFFSET(AdwMessageDialogClass, response), NULL, NULL, NULL,
		G_TYPE_NONE, 1, G_TYPE_STRING);
}

static void adw_message_dialog_init(AdwMessageDialog *self)
{
	AdwMessageDialogPrivate *priv = md_priv(self);
	alert_data_init(&priv->alert, G_OBJECT(self), message_signals[0],
			"message-dialog");
	gtk_window_set_child(GTK_WINDOW(self), priv->alert.box);
	alert_data_update_labels(&priv->alert);
	g_signal_connect(self, "destroy", G_CALLBACK(message_dialog_on_destroy), NULL);
}

GtkWidget *adw_message_dialog_new(GtkWindow *parent, const char *heading, const char *body)
{
	AdwMessageDialog *self = g_object_new(ADW_TYPE_MESSAGE_DIALOG,
					      "heading", heading ? heading : "",
					      "body", body ? body : "", NULL);
	g_object_ref_sink(self);
	if (parent)
		gtk_window_set_application(GTK_WINDOW(self),
					   gtk_window_get_application(parent));
	gtk_window_set_modal(GTK_WINDOW(self), parent != NULL);
	return GTK_WIDGET(self);
}

const char *adw_message_dialog_get_heading(AdwMessageDialog *self)
{
	g_return_val_if_fail(ADW_IS_MESSAGE_DIALOG(self), NULL);
	return md_priv(self)->alert.heading;
}
void adw_message_dialog_set_heading(AdwMessageDialog *self, const char *heading)
{
	g_return_if_fail(ADW_IS_MESSAGE_DIALOG(self));
	AlertData *d = &md_priv(self)->alert;
	if (!heading)
		heading = "";
	if (g_strcmp0(d->heading, heading) == 0)
		return;
	g_free(d->heading);
	d->heading = g_strdup(heading);
	alert_data_update_labels(d);
	message_update_window_title(self);
	g_object_notify_by_pspec(G_OBJECT(self), md_props[MD_PROP_HEADING]);
}
gboolean adw_message_dialog_get_heading_use_markup(AdwMessageDialog *self)
{
	g_return_val_if_fail(ADW_IS_MESSAGE_DIALOG(self), FALSE);
	return md_priv(self)->alert.heading_markup;
}
void adw_message_dialog_set_heading_use_markup(AdwMessageDialog *self, gboolean markup)
{
	g_return_if_fail(ADW_IS_MESSAGE_DIALOG(self));
	AlertData *d = &md_priv(self)->alert;
	markup = markup != FALSE;
	if (d->heading_markup == markup)
		return;
	d->heading_markup = markup;
	alert_data_update_labels(d);
	message_update_window_title(self);
	g_object_notify_by_pspec(G_OBJECT(self), md_props[MD_PROP_HEADING_USE_MARKUP]);
}
void adw_message_dialog_format_heading(AdwMessageDialog *self, const char *format, ...)
{
	g_return_if_fail(ADW_IS_MESSAGE_DIALOG(self));
	va_list ap;
	va_start(ap, format);
	char *text = g_strdup_vprintf(format ? format : "", ap);
	va_end(ap);
	adw_message_dialog_set_heading_use_markup(self, FALSE);
	adw_message_dialog_set_heading(self, text);
	g_free(text);
}
void adw_message_dialog_format_heading_markup(AdwMessageDialog *self, const char *format, ...)
{
	g_return_if_fail(ADW_IS_MESSAGE_DIALOG(self));
	va_list ap;
	va_start(ap, format);
	char *text = g_strdup_vprintf(format ? format : "", ap);
	va_end(ap);
	adw_message_dialog_set_heading_use_markup(self, TRUE);
	adw_message_dialog_set_heading(self, text);
	g_free(text);
}
const char *adw_message_dialog_get_body(AdwMessageDialog *self)
{
	g_return_val_if_fail(ADW_IS_MESSAGE_DIALOG(self), NULL);
	return md_priv(self)->alert.body;
}
void adw_message_dialog_set_body(AdwMessageDialog *self, const char *body)
{
	g_return_if_fail(ADW_IS_MESSAGE_DIALOG(self));
	AlertData *d = &md_priv(self)->alert;
	if (!body)
		body = "";
	if (g_strcmp0(d->body, body) == 0)
		return;
	g_free(d->body);
	d->body = g_strdup(body);
	alert_data_update_labels(d);
	g_object_notify_by_pspec(G_OBJECT(self), md_props[MD_PROP_BODY]);
}
gboolean adw_message_dialog_get_body_use_markup(AdwMessageDialog *self)
{
	g_return_val_if_fail(ADW_IS_MESSAGE_DIALOG(self), FALSE);
	return md_priv(self)->alert.body_markup;
}
void adw_message_dialog_set_body_use_markup(AdwMessageDialog *self, gboolean markup)
{
	g_return_if_fail(ADW_IS_MESSAGE_DIALOG(self));
	AlertData *d = &md_priv(self)->alert;
	markup = markup != FALSE;
	if (d->body_markup == markup)
		return;
	d->body_markup = markup;
	alert_data_update_labels(d);
	g_object_notify_by_pspec(G_OBJECT(self), md_props[MD_PROP_BODY_USE_MARKUP]);
}
void adw_message_dialog_format_body(AdwMessageDialog *self, const char *format, ...)
{
	g_return_if_fail(ADW_IS_MESSAGE_DIALOG(self));
	va_list ap;
	va_start(ap, format);
	char *text = g_strdup_vprintf(format ? format : "", ap);
	va_end(ap);
	adw_message_dialog_set_body_use_markup(self, FALSE);
	adw_message_dialog_set_body(self, text);
	g_free(text);
}
void adw_message_dialog_format_body_markup(AdwMessageDialog *self, const char *format, ...)
{
	g_return_if_fail(ADW_IS_MESSAGE_DIALOG(self));
	va_list ap;
	va_start(ap, format);
	char *text = g_strdup_vprintf(format ? format : "", ap);
	va_end(ap);
	adw_message_dialog_set_body_use_markup(self, TRUE);
	adw_message_dialog_set_body(self, text);
	g_free(text);
}
GtkWidget *adw_message_dialog_get_extra_child(AdwMessageDialog *self)
{
	g_return_val_if_fail(ADW_IS_MESSAGE_DIALOG(self), NULL);
	return md_priv(self)->alert.extra_child;
}
void adw_message_dialog_set_extra_child(AdwMessageDialog *self, GtkWidget *child)
{
	g_return_if_fail(ADW_IS_MESSAGE_DIALOG(self));
	g_return_if_fail(!child || GTK_IS_WIDGET(child));
	AlertData *d = &md_priv(self)->alert;
	if (d->extra_child == child)
		return;
	if (d->extra_child) {
		GtkWidget *old = d->extra_child;
		d->extra_child = NULL;
		g_object_remove_weak_pointer(G_OBJECT(old), (gpointer *)&d->extra_child);
		if (gtk_widget_get_parent(old) == d->extra_box)
			gtk_widget_unparent(old);
	}
	if (child) {
		if (gtk_widget_get_parent(child)) {
			g_warning("adw_message_dialog_set_extra_child: child already "
				  "has a parent");
			return;
		}
		d->extra_child = child;
		g_object_add_weak_pointer(G_OBJECT(child),
					  (gpointer *)&d->extra_child);
		gtk_box_append(GTK_BOX(d->extra_box), child);
	}
	dtk_adw_queue_update(d->box);
	g_object_notify_by_pspec(G_OBJECT(self), md_props[MD_PROP_EXTRA_CHILD]);
}
void adw_message_dialog_add_response(AdwMessageDialog *self, const char *id,
				     const char *label)
{
	g_return_if_fail(ADW_IS_MESSAGE_DIALOG(self));
	g_return_if_fail(id != NULL);
	alert_data_add_response(&md_priv(self)->alert, id, label);
}
void adw_message_dialog_remove_response(AdwMessageDialog *self, const char *id)
{
	g_return_if_fail(ADW_IS_MESSAGE_DIALOG(self));
	alert_data_remove_response(&md_priv(self)->alert, id);
}
void adw_message_dialog_add_responses(AdwMessageDialog *self, const char *first_id, ...)
{
	g_return_if_fail(ADW_IS_MESSAGE_DIALOG(self));
	if (!first_id)
		return;
	va_list ap;
	va_start(ap, first_id);
	const char *id = first_id;
	while (id) {
		const char *label = va_arg(ap, const char *);
		if (!label)
			break;
		adw_message_dialog_add_response(self, id, label);
		id = va_arg(ap, const char *);
	}
	va_end(ap);
}
const char *adw_message_dialog_get_response_label(AdwMessageDialog *self,
						  const char *response)
{
	g_return_val_if_fail(ADW_IS_MESSAGE_DIALOG(self), NULL);
	return alert_data_get_response_label(&md_priv(self)->alert, response);
}
void adw_message_dialog_set_response_label(AdwMessageDialog *self, const char *response,
					   const char *label)
{
	g_return_if_fail(ADW_IS_MESSAGE_DIALOG(self));
	AlertResponse *r = alert_find_response(&md_priv(self)->alert, response);
	if (!r)
		return;
	g_free(r->label);
	r->label = g_strdup(label ? label : "");
	if (r->button)
		gtk_button_set_label(GTK_BUTTON(r->button), r->label);
}
AdwResponseAppearance adw_message_dialog_get_response_appearance(AdwMessageDialog *self,
								 const char *response)
{
	g_return_val_if_fail(ADW_IS_MESSAGE_DIALOG(self), ADW_RESPONSE_DEFAULT);
	return alert_data_get_response_appearance(&md_priv(self)->alert, response);
}
void adw_message_dialog_set_response_appearance(AdwMessageDialog *self,
						const char *response,
						AdwResponseAppearance appearance)
{
	g_return_if_fail(ADW_IS_MESSAGE_DIALOG(self));
	AlertResponse *r = alert_find_response(&md_priv(self)->alert, response);
	if (!r)
		return;
	r->appearance = appearance;
	if (r->button)
		alert_apply_button_style(r->button, appearance);
}
gboolean adw_message_dialog_get_response_enabled(AdwMessageDialog *self,
						 const char *response)
{
	g_return_val_if_fail(ADW_IS_MESSAGE_DIALOG(self), FALSE);
	return alert_data_get_response_enabled(&md_priv(self)->alert, response);
}
void adw_message_dialog_set_response_enabled(AdwMessageDialog *self, const char *response,
					     gboolean enabled)
{
	g_return_if_fail(ADW_IS_MESSAGE_DIALOG(self));
	AlertResponse *r = alert_find_response(&md_priv(self)->alert, response);
	if (!r)
		return;
	enabled = enabled != FALSE;
	r->enabled = enabled;
	if (r->button)
		gtk_widget_set_sensitive(r->button, enabled);
}
const char *adw_message_dialog_get_default_response(AdwMessageDialog *self)
{
	g_return_val_if_fail(ADW_IS_MESSAGE_DIALOG(self), NULL);
	return md_priv(self)->alert.default_response;
}
void adw_message_dialog_set_default_response(AdwMessageDialog *self, const char *response)
{
	g_return_if_fail(ADW_IS_MESSAGE_DIALOG(self));
	AlertData *d = &md_priv(self)->alert;
	if (g_strcmp0(d->default_response, response) == 0)
		return;
	g_free(d->default_response);
	d->default_response = g_strdup(response);
	g_object_notify_by_pspec(G_OBJECT(self), md_props[MD_PROP_DEFAULT_RESPONSE]);
}
const char *adw_message_dialog_get_close_response(AdwMessageDialog *self)
{
	g_return_val_if_fail(ADW_IS_MESSAGE_DIALOG(self), NULL);
	return md_priv(self)->alert.close_response;
}
void adw_message_dialog_set_close_response(AdwMessageDialog *self, const char *response)
{
	g_return_if_fail(ADW_IS_MESSAGE_DIALOG(self));
	AlertData *d = &md_priv(self)->alert;
	if (g_strcmp0(d->close_response, response) == 0)
		return;
	g_free(d->close_response);
	d->close_response = g_strdup(response);
	g_object_notify_by_pspec(G_OBJECT(self), md_props[MD_PROP_CLOSE_RESPONSE]);
}
void adw_message_dialog_response(AdwMessageDialog *self, const char *response)
{
	g_return_if_fail(ADW_IS_MESSAGE_DIALOG(self));
	alert_data_emit_response(&md_priv(self)->alert, response);
	gtk_window_close(GTK_WINDOW(self));
}
gboolean adw_message_dialog_has_response(AdwMessageDialog *self, const char *response)
{
	g_return_val_if_fail(ADW_IS_MESSAGE_DIALOG(self), FALSE);
	return alert_find_response(&md_priv(self)->alert, response) != NULL;
}

void adw_message_dialog_choose(AdwMessageDialog *self, GCancellable *cancellable,
			       GAsyncReadyCallback callback, gpointer user_data)
{
	g_return_if_fail(ADW_IS_MESSAGE_DIALOG(self));
	AlertData *d = &md_priv(self)->alert;
	if (d->task) {
		g_warning("adw_message_dialog_choose: dialog is already being chosen");
		return;
	}
	g_clear_pointer(&d->last_response, g_free);
	d->task = g_task_new(self, cancellable, callback, user_data);
	g_task_set_check_cancellable(d->task, TRUE);
	if (cancellable) {
		d->cancellable = g_object_ref(cancellable);
		d->cancel_poll_id = g_timeout_add(20, alert_cancel_poll, d);
	}
	gtk_window_present(GTK_WINDOW(self));
	if (cancellable && g_cancellable_is_cancelled(cancellable))
		gtk_window_close(GTK_WINDOW(self));
}

const char *adw_message_dialog_choose_finish(AdwMessageDialog *self, GAsyncResult *result)
{
	g_return_val_if_fail(ADW_IS_MESSAGE_DIALOG(self), NULL);
	g_return_val_if_fail(G_IS_TASK(result), NULL);
	GTask *task = G_TASK(result);
	if (!g_task_is_valid(result, self))
		return NULL;
	GError *error = NULL;
	gboolean ok = g_task_propagate_boolean(task, &error);
	if (error)
		g_error_free(error);
	if (!ok)
		return NULL;
	return md_priv(self)->alert.last_response;
}
