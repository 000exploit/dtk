/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * Optional Pango interop helpers for DTK.
 *
 * DTK itself never links Pango. When the process contains system Pango
 * (e.g. GNOME Console links pangocairo), boxed types and attribute metadata
 * are resolved at runtime through dlsym(RTLD_DEFAULT), so the GTypes are the
 * genuine system Pango types. Without Pango, lightweight placeholder boxed
 * types keep the public widgets/tests functional.
 */
#include "dtk-pango-private.h"

#include <dlfcn.h>
#include <stdlib.h>
#include <string.h>

typedef GType (*GetTypeFunc)(void);

static GType resolve_pango_type(const char *symbol, const char *boxed_name,
				GBoxedCopyFunc copy, GBoxedFreeFunc free_func)
{
	GetTypeFunc fn = (GetTypeFunc)(void (*)(void))dlsym(RTLD_DEFAULT, symbol);
	if (fn) {
		GType type = fn();
		if (type != G_TYPE_INVALID)
			return type;
	}
	GType existing = g_type_from_name(boxed_name);
	if (existing != G_TYPE_INVALID)
		return existing;
	return g_boxed_type_register_static(boxed_name, copy, free_func);
}

static gpointer fallback_boxed_copy(gpointer boxed)
{
	return boxed;
}

static void fallback_boxed_free(gpointer boxed)
{
	(void)boxed;
}

GType dtk_pango_attr_list_type(void)
{
	return resolve_pango_type("pango_attr_list_get_type", "PangoAttrList",
				  fallback_boxed_copy, fallback_boxed_free);
}

GType dtk_pango_font_description_type(void)
{
	return resolve_pango_type("pango_font_description_get_type",
				  "PangoFontDescription",
				  fallback_boxed_copy, fallback_boxed_free);
}

GType dtk_pango_font_family_type(void)
{
	GetTypeFunc fn = (GetTypeFunc)(void (*)(void))dlsym(RTLD_DEFAULT,
							   "pango_font_family_get_type");
	if (fn) {
		GType t = fn();
		if (t != G_TYPE_INVALID)
			return t;
	}
	return G_TYPE_OBJECT;
}

/* Implement the declarations from the DTK minimal Pango header. */
GType dtk_pango_attr_list_get_type(void)
{
	return dtk_pango_attr_list_type();
}

GType dtk_pango_font_description_get_type(void)
{
	return dtk_pango_font_description_type();
}

GType dtk_pango_font_family_get_type(void)
{
	return dtk_pango_font_family_type();
}

void dtk_pango_font_override_init(DtkPangoFontOverride *out)
{
	if (out)
		memset(out, 0, sizeof(*out));
}

static const char *first_family(const char *family, char *buf, gsize buflen)
{
	if (!family)
		return NULL;
	const char *comma = strchr(family, ',');
	gsize len = comma ? (gsize)(comma - family) : strlen(family);
	while (len > 0 && (family[0] == ' ' || family[0] == '\t')) {
		family++;
		len--;
	}
	while (len > 0 && (family[len - 1] == ' ' || family[len - 1] == '\t'))
		len--;
	if (len == 0)
		return NULL;
	if (len >= buflen)
		len = buflen - 1;
	memcpy(buf, family, len);
	buf[len] = '\0';
	return buf;
}

static void set_family(DtkPangoFontOverride *out, const char *family)
{
	char buf[sizeof(out->family)];
	if (!first_family(family, buf, sizeof(buf)))
		return;
	g_strlcpy(out->family, buf, sizeof(out->family));
	out->has_family = TRUE;
}

static void size_from_pango(DtkPangoFontOverride *out, int pango_size,
			    gboolean absolute)
{
	if (pango_size <= 0)
		return;
	double value = (double)pango_size / (double)PANGO_SCALE;
	double px = absolute ? value : value * (96.0 / 72.0);
	int ipx = (int)(px + 0.5);
	if (ipx < 4)
		ipx = 4;
	if (ipx > 512)
		ipx = 512;
	out->size_px = ipx;
	out->has_size = TRUE;
}

gboolean dtk_pango_font_description_extract(gconstpointer desc,
					    DtkPangoFontOverride *out)
{
	if (!desc || !out)
		return FALSE;
	const char *(*get_family)(gconstpointer) =
		(const char *(*)(gconstpointer))(void (*)(void))dlsym(
			RTLD_DEFAULT, "pango_font_description_get_family");
	int (*get_size)(gconstpointer) =
		(int (*)(gconstpointer))(void (*)(void))dlsym(
			RTLD_DEFAULT, "pango_font_description_get_size");
	gboolean (*get_abs)(gconstpointer) =
		(gboolean (*)(gconstpointer))(void (*)(void))dlsym(
			RTLD_DEFAULT, "pango_font_description_get_size_is_absolute");
	int (*get_weight)(gconstpointer) =
		(int (*)(gconstpointer))(void (*)(void))dlsym(
			RTLD_DEFAULT, "pango_font_description_get_weight");
	int (*get_style)(gconstpointer) =
		(int (*)(gconstpointer))(void (*)(void))dlsym(
			RTLD_DEFAULT, "pango_font_description_get_style");
	gboolean any = FALSE;
	if (get_family) {
		const char *fam = get_family(desc);
		if (fam && *fam) {
			set_family(out, fam);
			any = TRUE;
		}
	}
	if (get_size) {
		int sz = get_size(desc);
		if (sz > 0) {
			size_from_pango(out, sz, get_abs ? get_abs(desc) : FALSE);
			any = TRUE;
		}
	}
	if (get_weight) {
		int w = get_weight(desc);
		if (w >= 100 && w <= 1000) {
			out->weight = w;
			out->has_weight = TRUE;
			any = TRUE;
		}
	}
	if (get_style) {
		int s = get_style(desc);
		out->italic = s != 0; /* OBLIQUE/ITALIC = non-normal */
		out->has_italic = TRUE;
		any = TRUE;
	}
	return any;
}

gboolean dtk_pango_attr_list_extract(gconstpointer attr_list,
				     DtkPangoFontOverride *out)
{
	if (!attr_list || !out)
		return FALSE;
	typedef void *(*GetAttrsFunc)(gconstpointer);
	GetAttrsFunc get_attrs = (GetAttrsFunc)(void (*)(void))dlsym(
		RTLD_DEFAULT, "pango_attr_list_get_attributes");
	if (!get_attrs)
		return FALSE;
	void (*destroy_attr)(gpointer) =
		(void (*)(gpointer))(void (*)(void))dlsym(
			RTLD_DEFAULT, "pango_attribute_destroy");
	GSList *attrs = get_attrs(attr_list);
	gboolean any = FALSE;
	for (GSList *l = attrs; l; l = l->next) {
		PangoAttribute *attr = l->data;
		if (!attr || !attr->klass)
			continue;
		switch (attr->klass->type) {
		case PANGO_ATTR_FAMILY: {
			PangoAttrString *sa = (PangoAttrString *)attr;
			if (sa->value && *sa->value) {
				set_family(out, sa->value);
				any = TRUE;
			}
			break;
		}
		case PANGO_ATTR_FONT_DESC: {
			PangoAttrFontDesc *fd = (PangoAttrFontDesc *)attr;
			if (fd->desc && dtk_pango_font_description_extract(fd->desc, out))
				any = TRUE;
			break;
		}
		case PANGO_ATTR_SIZE: {
			PangoAttrSize *sz = (PangoAttrSize *)attr;
			size_from_pango(out, sz->size, sz->absolute != 0);
			any = TRUE;
			break;
		}
		case PANGO_ATTR_ABSOLUTE_SIZE: {
			PangoAttrSize *sz = (PangoAttrSize *)attr;
			size_from_pango(out, sz->size, TRUE);
			any = TRUE;
			break;
		}
		case PANGO_ATTR_WEIGHT: {
			PangoAttrInt *iv = (PangoAttrInt *)attr;
			if (iv->value >= 100 && iv->value <= 1000) {
				out->weight = iv->value;
				out->has_weight = TRUE;
				any = TRUE;
			}
			break;
		}
		case PANGO_ATTR_STYLE: {
			PangoAttrInt *iv = (PangoAttrInt *)attr;
			out->italic = iv->value != PANGO_STYLE_NORMAL;
			out->has_italic = TRUE;
			any = TRUE;
			break;
		}
		default:
			break;
		}
		if (destroy_attr)
			destroy_attr(attr);
		else if (attr->klass->destroy)
			attr->klass->destroy(attr);
	}
	g_slist_free(attrs);
	return any;
}

void dtk_pango_apply_to_text_style(const DtkPangoFontOverride *ov,
				   DtkTextStyle *style)
{
	if (!ov || !style)
		return;
	if (ov->has_family)
		g_strlcpy(style->font_family, ov->family, sizeof(style->font_family));
	if (ov->has_size)
		style->font_size = ov->size_px;
	if (ov->has_weight)
		style->font_weight = ov->weight;
	if (ov->has_italic)
		style->font_italic = ov->italic;
}

void dtk_widget_apply_font_attributes(GtkWidget *widget, gconstpointer attr_list)
{
	if (!widget || !GTK_IS_WIDGET(widget))
		return;
	GtkWidgetPrivate *wp = dtk_widget_get_priv(widget);
	wp->has_font_family_override = FALSE;
	wp->has_font_size_override = FALSE;
	wp->has_font_weight_override = FALSE;
	wp->has_font_italic_override = FALSE;
	wp->font_family_override[0] = '\0';
	if (attr_list) {
		DtkPangoFontOverride ov;
		dtk_pango_font_override_init(&ov);
		if (dtk_pango_attr_list_extract(attr_list, &ov)) {
			if (ov.has_family) {
				wp->has_font_family_override = TRUE;
				g_strlcpy(wp->font_family_override, ov.family,
					  sizeof(wp->font_family_override));
			}
			if (ov.has_size) {
				wp->has_font_size_override = TRUE;
				wp->font_size_override = ov.size_px;
			}
			if (ov.has_weight) {
				wp->has_font_weight_override = TRUE;
				wp->font_weight_override = ov.weight;
			}
			if (ov.has_italic) {
				wp->has_font_italic_override = TRUE;
				wp->font_italic_override = ov.italic;
			}
		}
	}
	wp->attr_generation++;
	gtk_widget_queue_resize(widget);
	gtk_widget_queue_draw(widget);
}

void dtk_widget_clear_font_attributes(GtkWidget *widget)
{
	dtk_widget_apply_font_attributes(widget, NULL);
}

static void widget_reset_font_overrides(GtkWidgetPrivate *wp)
{
	wp->has_font_family_override = FALSE;
	wp->has_font_size_override = FALSE;
	wp->has_font_weight_override = FALSE;
	wp->has_font_italic_override = FALSE;
	wp->font_family_override[0] = '\0';
	wp->font_size_override = 0;
	wp->font_weight_override = 0;
	wp->font_italic_override = FALSE;
}

void dtk_widget_apply_builder_attributes(GtkWidget *widget, const char *const *names,
					 const char *const *values, guint n)
{
	if (!widget || !GTK_IS_WIDGET(widget))
		return;
	GtkWidgetPrivate *wp = dtk_widget_get_priv(widget);
	widget_reset_font_overrides(wp);
	for (guint i = 0; i < n; i++) {
		const char *name = names ? names[i] : NULL;
		const char *value = values ? values[i] : NULL;
		if (!name || !value)
			continue;
		if (g_ascii_strcasecmp(name, "weight") == 0) {
			int weight = 0;
			if (g_ascii_strcasecmp(value, "thin") == 0)
				weight = 100;
			else if (g_ascii_strcasecmp(value, "ultralight") == 0)
				weight = 200;
			else if (g_ascii_strcasecmp(value, "light") == 0)
				weight = 300;
			else if (g_ascii_strcasecmp(value, "semilight") == 0)
				weight = 350;
			else if (g_ascii_strcasecmp(value, "book") == 0)
				weight = 380;
			else if (g_ascii_strcasecmp(value, "normal") == 0)
				weight = 400;
			else if (g_ascii_strcasecmp(value, "medium") == 0)
				weight = 500;
			else if (g_ascii_strcasecmp(value, "semibold") == 0)
				weight = 600;
			else if (g_ascii_strcasecmp(value, "bold") == 0)
				weight = 700;
			else if (g_ascii_strcasecmp(value, "ultrabold") == 0)
				weight = 800;
			else if (g_ascii_strcasecmp(value, "heavy") == 0)
				weight = 900;
			else if (g_ascii_strcasecmp(value, "ultraheavy") == 0)
				weight = 1000;
			else {
				char *end = NULL;
				long v = strtol(value, &end, 10);
				if (end && *end == '\0' && v >= 100 && v <= 1000)
					weight = (int)v;
			}
			if (weight > 0) {
				wp->has_font_weight_override = TRUE;
				wp->font_weight_override = weight;
			}
		} else if (g_ascii_strcasecmp(name, "style") == 0) {
			if (g_ascii_strcasecmp(value, "italic") == 0 ||
			    g_ascii_strcasecmp(value, "oblique") == 0) {
				wp->has_font_italic_override = TRUE;
				wp->font_italic_override = TRUE;
			} else if (g_ascii_strcasecmp(value, "normal") == 0) {
				wp->has_font_italic_override = TRUE;
				wp->font_italic_override = FALSE;
			}
		} else if (g_ascii_strcasecmp(name, "family") == 0 && *value) {
			wp->has_font_family_override = TRUE;
			g_strlcpy(wp->font_family_override, value,
				  sizeof(wp->font_family_override));
		} else if (g_ascii_strcasecmp(name, "size") == 0) {
			int px = 0;
			if (g_ascii_strcasecmp(value, "xx-small") == 0)
				px = 9;
			else if (g_ascii_strcasecmp(value, "x-small") == 0)
				px = 10;
			else if (g_ascii_strcasecmp(value, "small") == 0 ||
				 g_ascii_strcasecmp(value, "smaller") == 0)
				px = 12;
			else if (g_ascii_strcasecmp(value, "medium") == 0)
				px = 16;
			else if (g_ascii_strcasecmp(value, "large") == 0 ||
				 g_ascii_strcasecmp(value, "larger") == 0)
				px = 20;
			else if (g_ascii_strcasecmp(value, "x-large") == 0)
				px = 24;
			else if (g_ascii_strcasecmp(value, "xx-large") == 0)
				px = 30;
			else {
				char *end = NULL;
				double v = g_ascii_strtod(value, &end);
				if (end && end != value && *end == '%' && end[1] == '\0' &&
				    v > 0.0) {
					px = (int)(16.0 * v / 100.0 + 0.5);
				} else if (end && *end == '\0' && v > 0.0) {
					/* Pango attribute sizes from Builder are points-like;
					 * cap to the same 4..512px range as font desc. */
					px = (int)(v * 96.0 / 72.0 + 0.5);
				}
			}
			if (px >= 4 && px <= 512) {
				wp->has_font_size_override = TRUE;
				wp->font_size_override = px;
			}
		}
	}
	wp->attr_generation++;
	gtk_widget_queue_resize(widget);
	gtk_widget_queue_draw(widget);
}

/* ------------------------------------------------------------------ */
/* Minimal functional Pango subset used by libadwaita and apps          */
/* ------------------------------------------------------------------ */

struct _PangoAttrList {
	int ref_count;
	GPtrArray *attrs;
};

struct _PangoFontDescription {
	char *family;
	int size;
	gboolean absolute;
};

static void dtk_pango_attr_free(PangoAttribute *attr)
{
	if (!attr)
		return;
	if (attr->klass) {
		if (attr->klass->destroy)
			attr->klass->destroy(attr);
		else
			g_free(attr);
	} else {
		g_free(attr);
	}
}

PangoAttrList *pango_attr_list_new(void)
{
	PangoAttrList *list = g_new0(PangoAttrList, 1);
	list->ref_count = 1;
	list->attrs = g_ptr_array_new_with_free_func((GDestroyNotify)dtk_pango_attr_free);
	return list;
}

PangoAttrList *pango_attr_list_ref(PangoAttrList *list)
{
	if (!list)
		return NULL;
	g_atomic_int_inc(&list->ref_count);
	return list;
}

void pango_attr_list_unref(PangoAttrList *list)
{
	if (!list)
		return;
	if (g_atomic_int_dec_and_test(&list->ref_count)) {
		if (list->attrs)
			g_ptr_array_free(list->attrs, TRUE);
		g_free(list);
	}
}

void pango_attr_list_insert(PangoAttrList *list, PangoAttribute *attr)
{
	if (!list || !attr)
		return;
	if (!list->attrs)
		list->attrs = g_ptr_array_new_with_free_func((GDestroyNotify)dtk_pango_attr_free);
	g_ptr_array_add(list->attrs, attr);
}

void pango_attr_list_change(PangoAttrList *list, PangoAttribute *attr)
{
	if (!list || !attr)
		return;
	if (list->attrs && attr->klass) {
		for (guint i = 0; i < list->attrs->len; ) {
			PangoAttribute *old = g_ptr_array_index(list->attrs, i);
			if (old && old->klass && old->klass->type == attr->klass->type) {
				g_ptr_array_remove_index(list->attrs, i);
				continue;
			}
			i++;
		}
	}
	pango_attr_list_insert(list, attr);
}

static PangoAttribute *dtk_pango_attr_new(PangoAttrType type, gsize size)
{
	PangoAttribute *attr = g_malloc0(size);
	PangoAttrClass *klass = g_new0(PangoAttrClass, 1);
	klass->type = type;
	attr->klass = klass;
	attr->start_index = 0;
	attr->end_index = G_MAXUINT;
	return attr;
}

static void dtk_pango_attr_class_destroy(PangoAttribute *attr)
{
	if (attr && attr->klass) {
		PangoAttrClass *klass = (PangoAttrClass *)attr->klass;
		g_free(klass);
	}
	g_free(attr);
}

PangoAttribute *pango_attr_family_new(const char *family)
{
	PangoAttrString *attr = (PangoAttrString *)dtk_pango_attr_new(PANGO_ATTR_FAMILY,
								       sizeof(PangoAttrString));
	attr->value = g_strdup(family);
	((PangoAttrClass *)attr->attr.klass)->destroy = dtk_pango_attr_class_destroy;
	return &attr->attr;
}

PangoAttribute *pango_attr_size_new(int size)
{
	PangoAttrSize *attr = (PangoAttrSize *)dtk_pango_attr_new(PANGO_ATTR_SIZE,
								   sizeof(PangoAttrSize));
	attr->size = size;
	attr->absolute = 0;
	((PangoAttrClass *)attr->attr.klass)->destroy = dtk_pango_attr_class_destroy;
	return &attr->attr;
}

PangoAttribute *pango_attr_size_new_absolute(int size)
{
	PangoAttrSize *attr = (PangoAttrSize *)dtk_pango_attr_new(PANGO_ATTR_ABSOLUTE_SIZE,
								   sizeof(PangoAttrSize));
	attr->size = size;
	attr->absolute = 1;
	((PangoAttrClass *)attr->attr.klass)->destroy = dtk_pango_attr_class_destroy;
	return &attr->attr;
}

PangoAttribute *pango_attr_font_desc_new(const PangoFontDescription *desc)
{
	PangoAttrFontDesc *attr = (PangoAttrFontDesc *)dtk_pango_attr_new(PANGO_ATTR_FONT_DESC,
									   sizeof(PangoAttrFontDesc));
	attr->desc = desc ? pango_font_description_copy(desc) : NULL;
	((PangoAttrClass *)attr->attr.klass)->destroy = dtk_pango_attr_class_destroy;
	return &attr->attr;
}

PangoFontDescription *pango_font_description_new(void)
{
	PangoFontDescription *desc = g_new0(PangoFontDescription, 1);
	return desc;
}

PangoFontDescription *pango_font_description_copy(const PangoFontDescription *desc)
{
	if (!desc)
		return NULL;
	PangoFontDescription *copy = g_new0(PangoFontDescription, 1);
	copy->family = g_strdup(desc->family);
	copy->size = desc->size;
	copy->absolute = desc->absolute;
	return copy;
}

void pango_font_description_free(PangoFontDescription *desc)
{
	if (!desc)
		return;
	g_free(desc->family);
	g_free(desc);
}

gboolean pango_font_description_equal(const PangoFontDescription *a,
				      const PangoFontDescription *b)
{
	if (!a || !b)
		return a == b;
	return g_strcmp0(a->family, b->family) == 0 && a->size == b->size &&
	       a->absolute == b->absolute;
}

PangoFontDescription *pango_font_description_from_string(const char *str)
{
	PangoFontDescription *desc = g_new0(PangoFontDescription, 1);
	if (!str || !*str) {
		desc->size = 10 * PANGO_SCALE;
		return desc;
	}
	char *copy = g_strdup(str);
	char *p = copy + strlen(copy);
	/* Find the last whitespace-delimited token; if numeric, it is the size. */
	while (p > copy && g_ascii_isspace(p[-1]))
		p--;
	char *end = p;
	while (p > copy && !g_ascii_isspace(p[-1]))
		p--;
	if (p > copy) {
		char *tok = g_strndup(p, (gsize)(end - p));
		char *num_end = NULL;
		double sz = g_ascii_strtod(tok, &num_end);
		if (num_end && num_end != tok) {
			desc->size = (int)(sz * PANGO_SCALE + 0.5);
			while (num_end > tok && g_ascii_isspace(num_end[-1]))
				num_end--;
		}
		if (num_end && num_end != tok && *num_end == '\0') {
			char *fam = g_strndup(copy, (gsize)(p - copy));
			char *stripped = g_strstrip(fam);
			if (*stripped)
				desc->family = g_strdup(stripped);
			g_free(fam);
			g_free(tok);
			g_free(copy);
			return desc;
		}
		g_free(tok);
	}
	desc->family = g_strdup(str);
	desc->size = 10 * PANGO_SCALE;
	g_free(copy);
	return desc;
}

char *pango_font_description_to_string(const PangoFontDescription *desc)
{
	if (!desc)
		return g_strdup("");
	const char *fam = desc->family ? desc->family : "";
	double sz = (double)desc->size / PANGO_SCALE;
	return g_strdup_printf("%s %g", fam, sz);
}

void pango_font_description_set_family(PangoFontDescription *desc, const char *family)
{
	if (!desc)
		return;
	g_free(desc->family);
	desc->family = g_strdup(family);
}

const char *pango_font_description_get_family(const PangoFontDescription *desc)
{
	return desc ? desc->family : NULL;
}

void pango_font_description_set_size(PangoFontDescription *desc, int size)
{
	if (!desc)
		return;
	desc->size = size;
	desc->absolute = FALSE;
}

int pango_font_description_get_size(const PangoFontDescription *desc)
{
	return desc ? desc->size : 0;
}

gboolean pango_font_description_get_size_is_absolute(const PangoFontDescription *desc)
{
	return desc ? desc->absolute : FALSE;
}

void pango_font_description_set_absolute_size(PangoFontDescription *desc, double size)
{
	if (!desc)
		return;
	desc->size = (int)(size + 0.5);
	desc->absolute = TRUE;
}

PangoFontMask pango_font_description_get_set_fields(const PangoFontDescription *desc)
{
	PangoFontMask mask = 0;
	if (!desc)
		return 0;
	if (desc->family && *desc->family)
		mask |= PANGO_FONT_MASK_FAMILY;
	if (desc->size > 0)
		mask |= PANGO_FONT_MASK_SIZE;
	return mask;
}

const char *pango_font_family_get_name(PangoFontFamily *family)
{
	return family ? g_type_name(G_OBJECT_TYPE(family)) : NULL;
}

void pango_font_map_list_families(PangoFontMap *fontmap, PangoFontFamily ***families, int *n_families)
{
	(void)fontmap;
	if (families)
		*families = NULL;
	if (n_families)
		*n_families = 0;
}

PangoFontMap *pango_cairo_font_map_get_default(void)
{
	return NULL;
}

const PangoLanguage *pango_language_get_default(void)
{
	return NULL;
}

const char *pango_language_get_sample_string(const PangoLanguage *language)
{
	(void)language;
	return "The quick brown fox jumps over the lazy dog.";
}

void pango_layout_get_pixel_size(PangoLayout *layout, int *width, int *height)
{
	(void)layout;
	if (width)
		*width = 1;
	if (height)
		*height = 1;
}

static void pango_markup_unescape_text(GString *out, const char *text, gsize len,
				       gunichar accel_marker, gunichar *accel_char,
				       gboolean *next_is_accel)
{
	gsize i = 0;
	while (i < len) {
		char c = text[i];
		if (c == '_' && accel_marker == '_') {
			if (i + 1 < len) {
				gunichar ch = g_utf8_get_char(text + i + 1);
				if (ch == '_') {
					g_string_append_c(out, '_');
					i += 2;
					continue;
				}
				if (accel_char && *accel_char == 0)
					*accel_char = ch;
				i += 2;
				const char *next = g_utf8_next_char(text + i);
				g_string_append_len(out, text + i, (gsize)(next - (text + i)));
				i = (gsize)(next - text);
				continue;
			}
			i++;
			continue;
		}
		g_string_append_c(out, c);
		i++;
	}
	(void)next_is_accel;
}

gboolean pango_parse_markup(const char *markup_text, int length, gunichar accel_marker,
			    PangoAttrList **attr_list, char **text, gunichar *accel_char,
			    GError **error)
{
	if (!markup_text) {
		if (text)
			*text = g_strdup("");
		if (attr_list)
			*attr_list = NULL;
		if (accel_char)
			*accel_char = 0;
		return TRUE;
	}
	gsize len = length < 0 ? strlen(markup_text) : (gsize)length;
	GString *out = g_string_new(NULL);
	char *unescaped = NULL;
	/* Strip XML-ish tags; accumulate text content and convert entities. */
	GString *raw = g_string_new(NULL);
	gboolean in_tag = FALSE;
	for (gsize i = 0; i < len; i++) {
		char c = markup_text[i];
		if (c == '<') {
			in_tag = TRUE;
			continue;
		}
		if (c == '>') {
			in_tag = FALSE;
			continue;
		}
		if (!in_tag)
			g_string_append_c(raw, c);
	}
	{
		GString *u = g_string_new(NULL);
		const char *r = raw->str;
		for (gsize i = 0; i < raw->len; ) {
			if (r[i] == '&') {
				if (g_str_has_prefix(r + i, "&amp;")) { g_string_append_c(u, '&'); i += 5; continue; }
				if (g_str_has_prefix(r + i, "&lt;")) { g_string_append_c(u, '<'); i += 4; continue; }
				if (g_str_has_prefix(r + i, "&gt;")) { g_string_append_c(u, '>'); i += 4; continue; }
				if (g_str_has_prefix(r + i, "&quot;")) { g_string_append_c(u, '"'); i += 6; continue; }
				if (g_str_has_prefix(r + i, "&apos;")) { g_string_append_c(u, '\''); i += 6; continue; }
				if (r[i + 1] == '#') {
					char *end = NULL;
					long v = strtol(r + i + 2, &end, 10);
					if (end && *end == ';' && v > 0) {
						g_string_append_unichar(u, (gunichar)v);
						i = (gsize)(end - r) + 1;
						continue;
					}
				}
			}
			g_string_append_c(u, r[i]);
			i++;
		}
		unescaped = g_string_free(u, FALSE);
	}
	g_string_free(raw, TRUE);
	if (accel_marker) {
		if (accel_char)
			*accel_char = 0;
		pango_markup_unescape_text(out, unescaped ? unescaped : "",
					   unescaped ? strlen(unescaped) : 0, accel_marker,
					   accel_char, NULL);
		g_free(unescaped);
	} else {
		g_string_append(out, unescaped ? unescaped : "");
		g_free(unescaped);
	}
	if (text)
		*text = g_string_free(out, FALSE);
	else
		g_string_free(out, TRUE);
	if (attr_list)
		*attr_list = NULL;
	(void)error;
	return TRUE;
}
