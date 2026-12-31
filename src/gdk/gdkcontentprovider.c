/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK GdkContentProvider — in-process value/bytes content providers used by
 * clipboard and drag-and-drop setup code. Full stream serialization and
 * platform DnD negotiation are outside the DTK subset.
 */
#include "gdk-private.h"

#include <string.h>
#include <stdarg.h>

enum { SIG_CONTENT_CHANGED, N_SIGNALS };
static guint content_provider_signals[N_SIGNALS];

G_DEFINE_TYPE(GdkContentProvider, gdk_content_provider, G_TYPE_OBJECT)

static GdkContentFormats *provider_ref_formats_default(GdkContentProvider *provider)
{
	(void)provider;
	return gdk_content_formats_new_for_gtype(G_TYPE_INVALID);
}

static gboolean provider_get_value_default(GdkContentProvider *provider, GValue *value,
					    GError **error)
{
	(void)provider;
	(void)value;
	g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_NOT_SUPPORTED,
			    "Content provider does not support value transfer");
	return FALSE;
}

static void gdk_content_provider_class_init(GdkContentProviderClass *klass)
{
	klass->ref_formats = provider_ref_formats_default;
	klass->ref_storable_formats = provider_ref_formats_default;
	klass->get_value = provider_get_value_default;
	content_provider_signals[SIG_CONTENT_CHANGED] = g_signal_new(
		"content-changed", GDK_TYPE_CONTENT_PROVIDER, G_SIGNAL_RUN_LAST, 0, NULL, NULL, NULL,
		G_TYPE_NONE, 0);
}

static void gdk_content_provider_init(GdkContentProvider *self)
{
	(void)self;
}

GdkContentFormats *gdk_content_provider_ref_formats(GdkContentProvider *provider)
{
	g_return_val_if_fail(GDK_IS_CONTENT_PROVIDER(provider), NULL);
	GdkContentProviderClass *klass = GDK_CONTENT_PROVIDER_GET_CLASS(provider);
	if (klass && klass->ref_formats)
		return klass->ref_formats(provider);
	return provider_ref_formats_default(provider);
}

GdkContentFormats *gdk_content_provider_ref_storable_formats(GdkContentProvider *provider)
{
	g_return_val_if_fail(GDK_IS_CONTENT_PROVIDER(provider), NULL);
	GdkContentProviderClass *klass = GDK_CONTENT_PROVIDER_GET_CLASS(provider);
	if (klass && klass->ref_storable_formats)
		return klass->ref_storable_formats(provider);
	return provider_ref_formats_default(provider);
}

void gdk_content_provider_content_changed(GdkContentProvider *provider)
{
	g_return_if_fail(GDK_IS_CONTENT_PROVIDER(provider));
	if (content_provider_signals[SIG_CONTENT_CHANGED])
		g_signal_emit(provider, content_provider_signals[SIG_CONTENT_CHANGED], 0);
	GdkContentProviderClass *klass = GDK_CONTENT_PROVIDER_GET_CLASS(provider);
	if (klass && klass->content_changed)
		klass->content_changed(provider);
}

gboolean gdk_content_provider_get_value(GdkContentProvider *provider, GValue *value,
					GError **error)
{
	g_return_val_if_fail(GDK_IS_CONTENT_PROVIDER(provider), FALSE);
	g_return_val_if_fail(value != NULL, FALSE);
	GdkContentProviderClass *klass = GDK_CONTENT_PROVIDER_GET_CLASS(provider);
	if (klass && klass->get_value)
		return klass->get_value(provider, value, error);
	return provider_get_value_default(provider, value, error);
}

/* ------------------------------------------------------------------ */
/* Value provider                                                      */
/* ------------------------------------------------------------------ */

#define GDK_TYPE_CONTENT_PROVIDER_VALUE (gdk_content_provider_value_get_type())
G_DECLARE_FINAL_TYPE(GdkContentProviderValue, gdk_content_provider_value, GDK,
		     CONTENT_PROVIDER_VALUE, GdkContentProvider)

struct _GdkContentProviderValue {
	GdkContentProvider parent_instance;
	GValue value;
};

G_DEFINE_FINAL_TYPE(GdkContentProviderValue, gdk_content_provider_value, GDK_TYPE_CONTENT_PROVIDER)

static void gdk_content_provider_value_finalize(GObject *object)
{
	GdkContentProviderValue *self = GDK_CONTENT_PROVIDER_VALUE(object);
	if (G_IS_VALUE(&self->value))
		g_value_unset(&self->value);
	G_OBJECT_CLASS(gdk_content_provider_value_parent_class)->finalize(object);
}

static GdkContentFormats *value_ref_formats(GdkContentProvider *provider)
{
	GdkContentProviderValue *self = GDK_CONTENT_PROVIDER_VALUE(provider);
	GType type = G_IS_VALUE(&self->value) ? G_VALUE_TYPE(&self->value) : G_TYPE_INVALID;
	return gdk_content_formats_new_for_gtype(type);
}

static gboolean value_get_value(GdkContentProvider *provider, GValue *value, GError **error)
{
	GdkContentProviderValue *self = GDK_CONTENT_PROVIDER_VALUE(provider);
	if (!G_IS_VALUE(&self->value)) {
		g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_NOT_SUPPORTED,
				    "Content provider has no value");
		return FALSE;
	}
	if (G_VALUE_TYPE(value) == G_VALUE_TYPE(&self->value)) {
		g_value_copy(&self->value, value);
		return TRUE;
	}
	if (G_VALUE_TYPE(value) == G_TYPE_INVALID) {
		g_value_init(value, G_VALUE_TYPE(&self->value));
		g_value_copy(&self->value, value);
		return TRUE;
	}
	if (g_value_transform(&self->value, value))
		return TRUE;
	g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_NOT_SUPPORTED,
			    "Cannot transform content provider value");
	return FALSE;
}

static void gdk_content_provider_value_class_init(GdkContentProviderValueClass *klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS(klass);
	GdkContentProviderClass *provider_class = GDK_CONTENT_PROVIDER_CLASS(klass);
	object_class->finalize = gdk_content_provider_value_finalize;
	provider_class->ref_formats = value_ref_formats;
	provider_class->ref_storable_formats = value_ref_formats;
	provider_class->get_value = value_get_value;
}

static void gdk_content_provider_value_init(GdkContentProviderValue *self)
{
	memset(&self->value, 0, sizeof(self->value));
}

GdkContentProvider *gdk_content_provider_new_typed(GType type, ...)
{
	GValue value = G_VALUE_INIT;
	va_list ap;
	va_start(ap, type);
	g_value_init(&value, type);
	GType fund = G_TYPE_FUNDAMENTAL(type);
	switch (fund) {
	case G_TYPE_STRING:
		g_value_set_string(&value, va_arg(ap, const char *));
		break;
	case G_TYPE_BOOLEAN:
		g_value_set_boolean(&value, va_arg(ap, int));
		break;
	case G_TYPE_INT:
	case G_TYPE_ENUM:
		g_value_set_int(&value, va_arg(ap, int));
		break;
	case G_TYPE_UINT:
	case G_TYPE_FLAGS:
		g_value_set_uint(&value, va_arg(ap, guint));
		break;
	case G_TYPE_LONG:
		g_value_set_long(&value, va_arg(ap, glong));
		break;
	case G_TYPE_ULONG:
		g_value_set_ulong(&value, va_arg(ap, gulong));
		break;
	case G_TYPE_INT64:
		g_value_set_int64(&value, va_arg(ap, gint64));
		break;
	case G_TYPE_UINT64:
		g_value_set_uint64(&value, va_arg(ap, guint64));
		break;
	case G_TYPE_DOUBLE:
		g_value_set_double(&value, va_arg(ap, double));
		break;
	case G_TYPE_FLOAT:
		g_value_set_float(&value, (float)va_arg(ap, double));
		break;
	case G_TYPE_POINTER:
		g_value_set_pointer(&value, va_arg(ap, gpointer));
		break;
	default:
		if (G_TYPE_IS_OBJECT(type) || g_type_is_a(type, G_TYPE_INTERFACE))
			g_value_set_object(&value, va_arg(ap, gpointer));
		else if (G_TYPE_IS_BOXED(type))
			g_value_set_boxed(&value, va_arg(ap, gpointer));
		else
			g_value_set_pointer(&value, va_arg(ap, gpointer));
		break;
	}
	va_end(ap);
	GdkContentProvider *provider = gdk_content_provider_new_for_value(&value);
	g_value_unset(&value);
	return provider;
}

GdkContentProvider *gdk_content_provider_new_for_value(const GValue *value)
{
	g_return_val_if_fail(G_IS_VALUE(value), NULL);
	GdkContentProviderValue *self = g_object_new(GDK_TYPE_CONTENT_PROVIDER_VALUE, NULL);
	g_value_init(&self->value, G_VALUE_TYPE(value));
	g_value_copy(value, &self->value);
	return GDK_CONTENT_PROVIDER(self);
}

/* ------------------------------------------------------------------ */
/* Bytes provider                                                      */
/* ------------------------------------------------------------------ */

#define GDK_TYPE_CONTENT_PROVIDER_BYTES (gdk_content_provider_bytes_get_type())
G_DECLARE_FINAL_TYPE(GdkContentProviderBytes, gdk_content_provider_bytes, GDK,
		     CONTENT_PROVIDER_BYTES, GdkContentProvider)

struct _GdkContentProviderBytes {
	GdkContentProvider parent_instance;
	char *mime_type;
	GBytes *bytes;
};

G_DEFINE_FINAL_TYPE(GdkContentProviderBytes, gdk_content_provider_bytes, GDK_TYPE_CONTENT_PROVIDER)

static void bytes_finalize(GObject *object)
{
	GdkContentProviderBytes *self = GDK_CONTENT_PROVIDER_BYTES(object);
	g_free(self->mime_type);
	if (self->bytes)
		g_bytes_unref(self->bytes);
	G_OBJECT_CLASS(gdk_content_provider_bytes_parent_class)->finalize(object);
}

static GdkContentFormats *bytes_ref_formats(GdkContentProvider *provider)
{
	GdkContentProviderBytes *self = GDK_CONTENT_PROVIDER_BYTES(provider);
	const char *mimes[1] = { self->mime_type };
	if (!self->mime_type)
		return gdk_content_formats_new(NULL, 0);
	return gdk_content_formats_new(mimes, 1);
}

static void gdk_content_provider_bytes_class_init(GdkContentProviderBytesClass *klass)
{
	G_OBJECT_CLASS(klass)->finalize = bytes_finalize;
	GDK_CONTENT_PROVIDER_CLASS(klass)->ref_formats = bytes_ref_formats;
	GDK_CONTENT_PROVIDER_CLASS(klass)->ref_storable_formats = bytes_ref_formats;
}

static void gdk_content_provider_bytes_init(GdkContentProviderBytes *self)
{
	self->mime_type = NULL;
	self->bytes = NULL;
}

GdkContentProvider *gdk_content_provider_new_for_bytes(const char *mime_type, GBytes *bytes)
{
	g_return_val_if_fail(mime_type != NULL, NULL);
	g_return_val_if_fail(bytes != NULL, NULL);
	GdkContentProviderBytes *self = g_object_new(GDK_TYPE_CONTENT_PROVIDER_BYTES, NULL);
	self->mime_type = g_strdup(mime_type);
	self->bytes = g_bytes_ref(bytes);
	return GDK_CONTENT_PROVIDER(self);
}

/* ------------------------------------------------------------------ */
/* Union provider (keeps the first provider; API-compatible fallback)  */
/* ------------------------------------------------------------------ */

GdkContentProvider *gdk_content_provider_new_union(GdkContentProvider **providers,
						    gsize n_providers)
{
	if (!providers || n_providers == 0)
		return NULL;
	return g_object_ref(providers[0]);
}

/* ------------------------------------------------------------------ */
/* GdkDragAction flags GType (declared in gdkenums.h)                  */
/* ------------------------------------------------------------------ */

GType gdk_drag_action_get_type(void)
{
	static gsize id;
	if (g_once_init_enter(&id)) {
		static const GFlagsValue values[] = {
			{ GDK_ACTION_NONE, "GDK_ACTION_NONE", "none" },
			{ GDK_ACTION_COPY, "GDK_ACTION_COPY", "copy" },
			{ GDK_ACTION_MOVE, "GDK_ACTION_MOVE", "move" },
			{ GDK_ACTION_LINK, "GDK_ACTION_LINK", "link" },
			{ GDK_ACTION_ASK, "GDK_ACTION_ASK", "ask" },
			{ 0, NULL, NULL }
		};
		GType t = g_flags_register_static("GdkDragAction", values);
		g_once_init_leave(&id, t);
	}
	return (GType)id;
}
