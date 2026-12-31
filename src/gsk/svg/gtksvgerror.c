/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * GtkSvg error domain and GtkSvgLocation accessors.
 *
 * DTK's GError has no extended private storage, so error context (element,
 * attribute, input and source locations) is kept in a fixed-size static ring
 * keyed by the GError and message pointers. This avoids heap lifetime issues
 * while preserving the upstream accessor API for errors emitted by the SVG
 * parser and renderer.
 */
#include "svg-private.h"

#include <stdarg.h>
#include <string.h>

GQuark gtk_svg_error_quark(void)
{
	return g_quark_from_static_string("gtk-svg-error-quark");
}

typedef struct {
	gboolean valid;
	const GError *error;
	char message[256];
	int code;
	char element[64];
	char attribute[64];
	char input[24];
	GtkSvgLocation start;
	GtkSvgLocation end;
	gboolean has_element, has_attribute, has_input;
} SvgErrorSlot;

#define SVG_ERROR_SLOTS 128
static SvgErrorSlot error_slots[SVG_ERROR_SLOTS];
static guint error_next_slot;
static GMutex error_lock = G_MUTEX_INIT;

static void error_lock_acquire(void)
{
	g_mutex_lock(&error_lock);
}

static void error_lock_release(void)
{
	g_mutex_unlock(&error_lock);
}

static void copy_cstr(char *dst, gsize size, const char *src)
{
	if (!dst || size == 0)
		return;
	if (!src) {
		dst[0] = '\0';
		return;
	}
	g_strlcpy(dst, src, size);
}

static SvgErrorSlot *find_slot(const GError *error)
{
	if (!error || error->domain != GTK_SVG_ERROR)
		return NULL;
	for (guint i = 0; i < SVG_ERROR_SLOTS; i++) {
		SvgErrorSlot *slot = &error_slots[i];
		if (slot->valid && slot->error == error && slot->code == error->code &&
		    error->message && !strcmp(slot->message, error->message))
			return slot;
	}
	/* GValue/signal marshalling or g_error_copy may duplicate the GError;
	 * match the most recent slot with identical code and message text. */
	for (guint n = 0; n < SVG_ERROR_SLOTS; n++) {
		guint i = (error_next_slot + SVG_ERROR_SLOTS - 1 - n) % SVG_ERROR_SLOTS;
		SvgErrorSlot *slot = &error_slots[i];
		if (slot->valid && slot->code == error->code &&
		    error->message && !strcmp(slot->message, error->message))
			return slot;
	}
	return NULL;
}

static SvgErrorSlot *match_or_new_slot(const GError *error)
{
	SvgErrorSlot *slot = find_slot(error);
	if (slot)
		return slot;
	slot = &error_slots[error_next_slot++ % SVG_ERROR_SLOTS];
	memset(slot, 0, sizeof(*slot));
	slot->valid = TRUE;
	slot->error = error;
	copy_cstr(slot->message, sizeof(slot->message), error->message);
	slot->code = error->code;
	return slot;
}

void dtk_svg_record_error_meta(const GError *error, const char *element,
			       const char *attribute, const char *input,
			       const GtkSvgLocation *start, const GtkSvgLocation *end)
{
	if (!error || error->domain != GTK_SVG_ERROR)
		return;
	error_lock_acquire();
	SvgErrorSlot *slot = match_or_new_slot(error);
	if (element) {
		copy_cstr(slot->element, sizeof(slot->element), element);
		slot->has_element = TRUE;
	}
	if (attribute) {
		copy_cstr(slot->attribute, sizeof(slot->attribute), attribute);
		slot->has_attribute = TRUE;
	}
	if (input) {
		copy_cstr(slot->input, sizeof(slot->input), input);
		slot->has_input = TRUE;
	}
	if (start) {
		slot->start = *start;
		slot->end = end ? *end : *start;
	} else if (end) {
		slot->end = *end;
	}
	error_lock_release();
}

GError *dtk_svg_error_new(GtkSvg *svg, GtkSvgError code, const char *element,
			  const char *attribute, const char *input,
			  const GtkSvgLocation *start, const GtkSvgLocation *end,
			  const char *format, ...)
{
	va_list args;
	va_start(args, format);
	GError *error = g_error_new_valist(GTK_SVG_ERROR, code, format, args);
	va_end(args);
	dtk_svg_record_error_meta(error, element, attribute, input, start, end);
	if (svg)
		dtk_svg_emit_error_internal(svg, error);
	return error;
}

const char *gtk_svg_error_get_element(const GError *error)
{
	if (!error || error->domain != GTK_SVG_ERROR)
		return NULL;
	error_lock_acquire();
	SvgErrorSlot *slot = find_slot(error);
	const char *res = (slot && slot->has_element) ? slot->element : NULL;
	error_lock_release();
	return res;
}

const char *gtk_svg_error_get_attribute(const GError *error)
{
	if (!error || error->domain != GTK_SVG_ERROR)
		return NULL;
	error_lock_acquire();
	SvgErrorSlot *slot = find_slot(error);
	const char *res = (slot && slot->has_attribute) ? slot->attribute : NULL;
	error_lock_release();
	return res;
}

const GtkSvgLocation *gtk_svg_error_get_start(const GError *error)
{
	if (!error || error->domain != GTK_SVG_ERROR)
		return NULL;
	error_lock_acquire();
	SvgErrorSlot *slot = find_slot(error);
	const GtkSvgLocation *res = slot ? &slot->start : NULL;
	error_lock_release();
	return res;
}

const GtkSvgLocation *gtk_svg_error_get_end(const GError *error)
{
	if (!error || error->domain != GTK_SVG_ERROR)
		return NULL;
	error_lock_acquire();
	SvgErrorSlot *slot = find_slot(error);
	const GtkSvgLocation *res = slot ? &slot->end : NULL;
	error_lock_release();
	return res;
}

const char *gtk_svg_error_get_input(const GError *error)
{
	if (!error || error->domain != GTK_SVG_ERROR)
		return NULL;
	error_lock_acquire();
	SvgErrorSlot *slot = find_slot(error);
	const char *res = (slot && slot->has_input) ? slot->input : NULL;
	error_lock_release();
	return res;
}
