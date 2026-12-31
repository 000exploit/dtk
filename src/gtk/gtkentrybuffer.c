/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK GtkEntryBuffer — text storage for GtkEntry. */
#include "gtk-private.h"

#include <gtk/gtkentrybuffer.h>

#include <string.h>

typedef struct {
	char *text;
	int max_length;
	gboolean updating;
} GtkEntryBufferPrivate;

G_DEFINE_TYPE_WITH_PRIVATE(GtkEntryBuffer, gtk_entry_buffer, G_TYPE_OBJECT)

enum {
	BUF_PROP_0,
	BUF_PROP_TEXT,
	BUF_PROP_LENGTH,
	BUF_PROP_MAX_LENGTH,
	N_BUF_PROPS
};
static GParamSpec *buf_props[N_BUF_PROPS];
static guint buf_signals[2];

static const char *utf8_advance_chars(const char *text, int n_chars)
{
	const char *p = text ? text : "";
	int chars = 0;
	while (*p && chars < n_chars) {
		p++;
		while (*p && ((unsigned char)*p & 0xc0) == 0x80)
			p++;
		chars++;
	}
	return p;
}

static GtkEntryBufferPrivate *buf_priv(GtkEntryBuffer *self)
{
	return g_type_instance_get_private((GTypeInstance *)self, GTK_TYPE_ENTRY_BUFFER);
}

static void gtk_entry_buffer_finalize(GObject *object)
{
	GtkEntryBufferPrivate *priv = buf_priv(GTK_ENTRY_BUFFER(object));
	g_free(priv->text);
	priv->text = NULL;
	G_OBJECT_CLASS(gtk_entry_buffer_parent_class)->finalize(object);
}

static void gtk_entry_buffer_get_property(GObject *object, guint prop_id, GValue *value,
					  GParamSpec *pspec)
{
	(void)pspec;
	GtkEntryBufferPrivate *priv = buf_priv(GTK_ENTRY_BUFFER(object));
	switch (prop_id) {
	case BUF_PROP_TEXT:
		g_value_set_string(value, priv->text ? priv->text : "");
		break;
	case BUF_PROP_LENGTH:
		g_value_set_uint(value, priv->text ? (guint)g_utf8_strlen(priv->text, -1) : 0);
		break;
	case BUF_PROP_MAX_LENGTH:
		g_value_set_int(value, priv->max_length);
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
		break;
	}
}

static void gtk_entry_buffer_set_property(GObject *object, guint prop_id, const GValue *value,
					  GParamSpec *pspec)
{
	(void)pspec;
	switch (prop_id) {
	case BUF_PROP_TEXT:
		gtk_entry_buffer_set_text(GTK_ENTRY_BUFFER(object), g_value_get_string(value), -1);
		break;
	case BUF_PROP_MAX_LENGTH:
		gtk_entry_buffer_set_max_length(GTK_ENTRY_BUFFER(object),
						g_value_get_int(value));
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
		break;
	}
}

static void gtk_entry_buffer_class_init(GtkEntryBufferClass *klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS(klass);
	object_class->finalize = gtk_entry_buffer_finalize;
	object_class->get_property = gtk_entry_buffer_get_property;
	object_class->set_property = gtk_entry_buffer_set_property;
	buf_props[BUF_PROP_TEXT] = g_param_spec_string("text", "Text", "The text", "",
						       G_PARAM_READWRITE);
	buf_props[BUF_PROP_LENGTH] = g_param_spec_uint("length", "Length", "Text length",
						       0, G_MAXUINT, 0, G_PARAM_READABLE);
	buf_props[BUF_PROP_MAX_LENGTH] = g_param_spec_int("max-length", "Max length",
							  "Maximum length", 0, 1000000, 0,
							  G_PARAM_READWRITE);
	g_object_class_install_properties(object_class, N_BUF_PROPS, buf_props);
	buf_signals[0] = g_signal_new("changed", GTK_TYPE_ENTRY_BUFFER, G_SIGNAL_RUN_LAST,
				      0, NULL, NULL, NULL, G_TYPE_NONE, 0);
	buf_signals[1] = g_signal_new("deleted-text", GTK_TYPE_ENTRY_BUFFER, G_SIGNAL_RUN_LAST,
				      0, NULL, NULL, NULL, G_TYPE_NONE, 2, G_TYPE_UINT,
				      G_TYPE_UINT);
}

static void gtk_entry_buffer_init(GtkEntryBuffer *self)
{
	GtkEntryBufferPrivate *priv = buf_priv(self);
	priv->text = g_strdup("");
	priv->max_length = 0;
}

GtkEntryBuffer *gtk_entry_buffer_new(const char *initial_text, int n_initial_chars)
{
	GtkEntryBuffer *buffer = g_object_new(GTK_TYPE_ENTRY_BUFFER, NULL);
	if (initial_text)
		gtk_entry_buffer_set_text(buffer, initial_text, n_initial_chars);
	return buffer;
}

const char *gtk_entry_buffer_get_text(GtkEntryBuffer *buffer)
{
	g_return_val_if_fail(GTK_IS_ENTRY_BUFFER(buffer), "");
	GtkEntryBufferPrivate *priv = buf_priv(buffer);
	return priv->text ? priv->text : "";
}

void gtk_entry_buffer_set_text(GtkEntryBuffer *buffer, const char *text, int n_chars)
{
	g_return_if_fail(GTK_IS_ENTRY_BUFFER(buffer));
	GtkEntryBufferPrivate *priv = buf_priv(buffer);
	if (!text)
		text = "";
	char *new_text;
	if (n_chars >= 0) {
		gsize len = strlen(text);
		if ((gsize)n_chars < len)
			len = (gsize)n_chars;
		new_text = g_strndup(text, len);
	} else {
		new_text = g_strdup(text);
	}
	if (priv->max_length > 0) {
		int chars = (int)g_utf8_strlen(new_text, -1);
		if (chars > priv->max_length) {
			const char *end = utf8_advance_chars(new_text, priv->max_length);
			gsize len = (gsize)(end - new_text);
			char *cut = g_strndup(new_text, len);
			g_free(new_text);
			new_text = cut;
		}
	}
	if (strcmp(priv->text ? priv->text : "", new_text) == 0) {
		g_free(new_text);
		return;
	}
	g_free(priv->text);
	priv->text = new_text;
	priv->updating = TRUE;
	g_object_notify_by_pspec(G_OBJECT(buffer), buf_props[BUF_PROP_TEXT]);
	g_object_notify_by_pspec(G_OBJECT(buffer), buf_props[BUF_PROP_LENGTH]);
	priv->updating = FALSE;
	g_signal_emit(buffer, buf_signals[0], 0);
}

guint gtk_entry_buffer_get_length(GtkEntryBuffer *buffer)
{
	g_return_val_if_fail(GTK_IS_ENTRY_BUFFER(buffer), 0);
	GtkEntryBufferPrivate *priv = buf_priv(buffer);
	return priv->text ? (guint)g_utf8_strlen(priv->text, -1) : 0;
}

int gtk_entry_buffer_get_max_length(GtkEntryBuffer *buffer)
{
	g_return_val_if_fail(GTK_IS_ENTRY_BUFFER(buffer), 0);
	return buf_priv(buffer)->max_length;
}

void gtk_entry_buffer_set_max_length(GtkEntryBuffer *buffer, int max_length)
{
	g_return_if_fail(GTK_IS_ENTRY_BUFFER(buffer));
	if (max_length < 0)
		max_length = 0;
	GtkEntryBufferPrivate *priv = buf_priv(buffer);
	if (priv->max_length == max_length)
		return;
	priv->max_length = max_length;
	g_object_notify_by_pspec(G_OBJECT(buffer), buf_props[BUF_PROP_MAX_LENGTH]);
	if (max_length > 0) {
		int chars = (int)g_utf8_strlen(priv->text ? priv->text : "", -1);
		if (chars > max_length) {
			const char *text = priv->text ? priv->text : "";
			const char *end = utf8_advance_chars(text, max_length);
			char *cut = g_strndup(text, (gsize)(end - text));
			gtk_entry_buffer_set_text(buffer, cut, -1);
			g_free(cut);
		}
	}
}

/* ------------------------------------------------------------------ */
/* GtkPasswordEntryBuffer                                              */
/* ------------------------------------------------------------------ */

struct _GtkPasswordEntryBuffer { GtkEntryBuffer parent_instance; };
G_DEFINE_FINAL_TYPE(GtkPasswordEntryBuffer, gtk_password_entry_buffer, GTK_TYPE_ENTRY_BUFFER)
static void gtk_password_entry_buffer_class_init(GtkPasswordEntryBufferClass *klass) { (void)klass; }
static void gtk_password_entry_buffer_init(GtkPasswordEntryBuffer *self) { (void)self; }
GtkEntryBuffer *gtk_password_entry_buffer_new(void)
{
	return g_object_new(GTK_TYPE_PASSWORD_ENTRY_BUFFER, NULL);
}
