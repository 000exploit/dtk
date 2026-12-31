/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* GtkSourceStyle, style schemes and scheme manager loading upstream XML. */
#include "gtksource-private.h"
#include "sv-xml.h"

#include <string.h>

enum {
	SV_STYLE_USE_FOREGROUND = 1 << 0,
	SV_STYLE_USE_BACKGROUND = 1 << 1,
	SV_STYLE_USE_LINE_BACKGROUND = 1 << 2,
	SV_STYLE_USE_BOLD = 1 << 3,
	SV_STYLE_USE_ITALIC = 1 << 4,
	SV_STYLE_USE_UNDERLINE = 1 << 5,
	SV_STYLE_USE_STRIKETHROUGH = 1 << 6,
	SV_STYLE_USE_SCALE = 1 << 7,
	SV_STYLE_USE_UNDERLINE_COLOR = 1 << 8,
	SV_STYLE_USE_WEIGHT = 1 << 9
};

struct _GtkSourceStyle {
	GObject parent_instance;
	GtkSourceStyleMask mask;
	char *foreground;
	char *background;
	char *line_background;
	char *underline_color;
	char *scale;
	int underline;
	int weight;
	gboolean bold;
	gboolean italic;
	gboolean strikethrough;
};

enum {
	STYLE_PROP_0 = 1,
	STYLE_PROP_LINE_BACKGROUND,
	STYLE_PROP_BACKGROUND,
	STYLE_PROP_FOREGROUND,
	STYLE_PROP_BOLD,
	STYLE_PROP_ITALIC,
	STYLE_PROP_UNDERLINE,
	STYLE_PROP_STRIKETHROUGH,
	STYLE_PROP_SCALE,
	STYLE_PROP_UNDERLINE_COLOR,
	STYLE_PROP_WEIGHT,
	STYLE_PROP_LINE_BACKGROUND_SET,
	STYLE_PROP_FOREGROUND_SET,
	STYLE_PROP_BACKGROUND_SET,
	STYLE_PROP_BOLD_SET,
	STYLE_PROP_ITALIC_SET,
	STYLE_PROP_UNDERLINE_SET,
	STYLE_PROP_STRIKETHROUGH_SET,
	STYLE_PROP_SCALE_SET,
	STYLE_PROP_WEIGHT_SET,
	STYLE_PROP_UNDERLINE_COLOR_SET
};

G_DEFINE_TYPE(GtkSourceStyle, gtk_source_style, G_TYPE_OBJECT)

static void style_set_property(GObject *obj, guint id, const GValue *v, GParamSpec *pspec)
{
	GtkSourceStyle *s = GTK_SOURCE_STYLE(obj);
	(void)pspec;
	switch (id) {
	case STYLE_PROP_LINE_BACKGROUND:
		g_free(s->line_background);
		s->line_background = g_value_dup_string(v);
		if (s->line_background) s->mask |= SV_STYLE_USE_LINE_BACKGROUND;
		break;
	case STYLE_PROP_BACKGROUND:
		g_free(s->background);
		s->background = g_value_dup_string(v);
		if (s->background) s->mask |= SV_STYLE_USE_BACKGROUND;
		break;
	case STYLE_PROP_FOREGROUND:
		g_free(s->foreground);
		s->foreground = g_value_dup_string(v);
		if (s->foreground) s->mask |= SV_STYLE_USE_FOREGROUND;
		break;
	case STYLE_PROP_BOLD:
		s->bold = g_value_get_boolean(v);
		if (s->bold) s->mask |= SV_STYLE_USE_BOLD;
		break;
	case STYLE_PROP_ITALIC:
		s->italic = g_value_get_boolean(v);
		if (s->italic) s->mask |= SV_STYLE_USE_ITALIC;
		break;
	case STYLE_PROP_UNDERLINE:
		s->underline = g_value_get_int(v);
		if (s->underline) s->mask |= SV_STYLE_USE_UNDERLINE;
		break;
	case STYLE_PROP_STRIKETHROUGH:
		s->strikethrough = g_value_get_boolean(v);
		if (s->strikethrough) s->mask |= SV_STYLE_USE_STRIKETHROUGH;
		break;
	case STYLE_PROP_SCALE:
		g_free(s->scale);
		s->scale = g_value_dup_string(v);
		if (s->scale) s->mask |= SV_STYLE_USE_SCALE;
		break;
	case STYLE_PROP_UNDERLINE_COLOR:
		g_free(s->underline_color);
		s->underline_color = g_value_dup_string(v);
		if (s->underline_color) s->mask |= SV_STYLE_USE_UNDERLINE_COLOR;
		break;
	case STYLE_PROP_WEIGHT:
		s->weight = g_value_get_int(v);
		if (s->weight) s->mask |= SV_STYLE_USE_WEIGHT;
		break;
	case STYLE_PROP_LINE_BACKGROUND_SET:
		if (g_value_get_boolean(v)) s->mask |= SV_STYLE_USE_LINE_BACKGROUND;
		else s->mask &= ~SV_STYLE_USE_LINE_BACKGROUND;
		break;
	case STYLE_PROP_FOREGROUND_SET:
		if (g_value_get_boolean(v)) s->mask |= SV_STYLE_USE_FOREGROUND;
		else s->mask &= ~SV_STYLE_USE_FOREGROUND;
		break;
	case STYLE_PROP_BACKGROUND_SET:
		if (g_value_get_boolean(v)) s->mask |= SV_STYLE_USE_BACKGROUND;
		else s->mask &= ~SV_STYLE_USE_BACKGROUND;
		break;
	case STYLE_PROP_BOLD_SET:
		if (g_value_get_boolean(v)) s->mask |= SV_STYLE_USE_BOLD;
		else s->mask &= ~SV_STYLE_USE_BOLD;
		break;
	case STYLE_PROP_ITALIC_SET:
		if (g_value_get_boolean(v)) s->mask |= SV_STYLE_USE_ITALIC;
		else s->mask &= ~SV_STYLE_USE_ITALIC;
		break;
	case STYLE_PROP_UNDERLINE_SET:
		if (g_value_get_boolean(v)) s->mask |= SV_STYLE_USE_UNDERLINE;
		else s->mask &= ~SV_STYLE_USE_UNDERLINE;
		break;
	case STYLE_PROP_STRIKETHROUGH_SET:
		if (g_value_get_boolean(v)) s->mask |= SV_STYLE_USE_STRIKETHROUGH;
		else s->mask &= ~SV_STYLE_USE_STRIKETHROUGH;
		break;
	case STYLE_PROP_SCALE_SET:
		if (g_value_get_boolean(v)) s->mask |= SV_STYLE_USE_SCALE;
		else s->mask &= ~SV_STYLE_USE_SCALE;
		break;
	case STYLE_PROP_WEIGHT_SET:
		if (g_value_get_boolean(v)) s->mask |= SV_STYLE_USE_WEIGHT;
		else s->mask &= ~SV_STYLE_USE_WEIGHT;
		break;
	case STYLE_PROP_UNDERLINE_COLOR_SET:
		if (g_value_get_boolean(v)) s->mask |= SV_STYLE_USE_UNDERLINE_COLOR;
		else s->mask &= ~SV_STYLE_USE_UNDERLINE_COLOR;
		break;
	default: break;
	}
}

static void style_get_property(GObject *obj, guint id, GValue *v, GParamSpec *pspec)
{
	GtkSourceStyle *s = GTK_SOURCE_STYLE(obj);
	(void)pspec;
	switch (id) {
	case STYLE_PROP_LINE_BACKGROUND: g_value_set_string(v, s->line_background); break;
	case STYLE_PROP_BACKGROUND: g_value_set_string(v, s->background); break;
	case STYLE_PROP_FOREGROUND: g_value_set_string(v, s->foreground); break;
	case STYLE_PROP_BOLD: g_value_set_boolean(v, s->bold); break;
	case STYLE_PROP_ITALIC: g_value_set_boolean(v, s->italic); break;
	case STYLE_PROP_UNDERLINE: g_value_set_int(v, s->underline); break;
	case STYLE_PROP_STRIKETHROUGH: g_value_set_boolean(v, s->strikethrough); break;
	case STYLE_PROP_SCALE: g_value_set_string(v, s->scale); break;
	case STYLE_PROP_UNDERLINE_COLOR: g_value_set_string(v, s->underline_color); break;
	case STYLE_PROP_WEIGHT: g_value_set_int(v, s->weight); break;
	case STYLE_PROP_LINE_BACKGROUND_SET: g_value_set_boolean(v, !!(s->mask & SV_STYLE_USE_LINE_BACKGROUND)); break;
	case STYLE_PROP_FOREGROUND_SET: g_value_set_boolean(v, !!(s->mask & SV_STYLE_USE_FOREGROUND)); break;
	case STYLE_PROP_BACKGROUND_SET: g_value_set_boolean(v, !!(s->mask & SV_STYLE_USE_BACKGROUND)); break;
	case STYLE_PROP_BOLD_SET: g_value_set_boolean(v, !!(s->mask & SV_STYLE_USE_BOLD)); break;
	case STYLE_PROP_ITALIC_SET: g_value_set_boolean(v, !!(s->mask & SV_STYLE_USE_ITALIC)); break;
	case STYLE_PROP_UNDERLINE_SET: g_value_set_boolean(v, !!(s->mask & SV_STYLE_USE_UNDERLINE)); break;
	case STYLE_PROP_STRIKETHROUGH_SET: g_value_set_boolean(v, !!(s->mask & SV_STYLE_USE_STRIKETHROUGH)); break;
	case STYLE_PROP_SCALE_SET: g_value_set_boolean(v, !!(s->mask & SV_STYLE_USE_SCALE)); break;
	case STYLE_PROP_WEIGHT_SET: g_value_set_boolean(v, !!(s->mask & SV_STYLE_USE_WEIGHT)); break;
	case STYLE_PROP_UNDERLINE_COLOR_SET: g_value_set_boolean(v, !!(s->mask & SV_STYLE_USE_UNDERLINE_COLOR)); break;
	default: break;
	}
}

static void style_finalize(GObject *obj)
{
	GtkSourceStyle *s = GTK_SOURCE_STYLE(obj);
	g_free(s->foreground); g_free(s->background); g_free(s->line_background);
	g_free(s->underline_color); g_free(s->scale);
	G_OBJECT_CLASS(gtk_source_style_parent_class)->finalize(obj);
}

static void gtk_source_style_class_init(GtkSourceStyleClass *klass)
{
	GObjectClass *oc = G_OBJECT_CLASS(klass);
	oc->set_property = style_set_property;
	oc->get_property = style_get_property;
	oc->finalize = style_finalize;
	struct { const char *name; guint id; GParamSpec *(*make)(void); } dummy; (void)dummy;
#define INSTALL_STR(ID, NAME) g_object_class_install_property(oc, ID, g_param_spec_string(NAME, NAME, NAME, NULL, G_PARAM_READWRITE))
#define INSTALL_BOOL(ID, NAME, DEF) g_object_class_install_property(oc, ID, g_param_spec_boolean(NAME, NAME, NAME, DEF, G_PARAM_READWRITE))
#define INSTALL_INT(ID, NAME, DEF) g_object_class_install_property(oc, ID, g_param_spec_int(NAME, NAME, NAME, 0, 1000, DEF, G_PARAM_READWRITE))
	INSTALL_STR(STYLE_PROP_LINE_BACKGROUND, "line-background");
	INSTALL_STR(STYLE_PROP_BACKGROUND, "background");
	INSTALL_STR(STYLE_PROP_FOREGROUND, "foreground");
	INSTALL_BOOL(STYLE_PROP_BOLD, "bold", FALSE);
	INSTALL_BOOL(STYLE_PROP_ITALIC, "italic", FALSE);
	INSTALL_INT(STYLE_PROP_UNDERLINE, "pango-underline", 0);
	INSTALL_BOOL(STYLE_PROP_STRIKETHROUGH, "strikethrough", FALSE);
	INSTALL_STR(STYLE_PROP_SCALE, "scale");
	INSTALL_STR(STYLE_PROP_UNDERLINE_COLOR, "underline-color");
	INSTALL_INT(STYLE_PROP_WEIGHT, "weight", 400);
	INSTALL_BOOL(STYLE_PROP_LINE_BACKGROUND_SET, "line-background-set", FALSE);
	INSTALL_BOOL(STYLE_PROP_FOREGROUND_SET, "foreground-set", FALSE);
	INSTALL_BOOL(STYLE_PROP_BACKGROUND_SET, "background-set", FALSE);
	INSTALL_BOOL(STYLE_PROP_BOLD_SET, "bold-set", FALSE);
	INSTALL_BOOL(STYLE_PROP_ITALIC_SET, "italic-set", FALSE);
	INSTALL_BOOL(STYLE_PROP_UNDERLINE_SET, "underline-set", FALSE);
	INSTALL_BOOL(STYLE_PROP_STRIKETHROUGH_SET, "strikethrough-set", FALSE);
	INSTALL_BOOL(STYLE_PROP_SCALE_SET, "scale-set", FALSE);
	INSTALL_BOOL(STYLE_PROP_WEIGHT_SET, "weight-set", FALSE);
	INSTALL_BOOL(STYLE_PROP_UNDERLINE_COLOR_SET, "underline-color-set", FALSE);
#undef INSTALL_STR
#undef INSTALL_BOOL
#undef INSTALL_INT
}

static void gtk_source_style_init(GtkSourceStyle *s)
{
	memset((char *)s + sizeof(GObject), 0, sizeof(*s) - sizeof(GObject));
	s->underline = 0;
	s->weight = 400;
}

GtkSourceStyle *gtk_source_style_copy(const GtkSourceStyle *style)
{
	g_return_val_if_fail(style != NULL && GTK_SOURCE_IS_STYLE((GtkSourceStyle *)style), NULL);
	GtkSourceStyle *copy = g_object_new(GTK_SOURCE_TYPE_STYLE, NULL);
	copy->mask = style->mask;
	copy->foreground = g_strdup(style->foreground);
	copy->background = g_strdup(style->background);
	copy->line_background = g_strdup(style->line_background);
	copy->underline_color = g_strdup(style->underline_color);
	copy->scale = g_strdup(style->scale);
	copy->underline = style->underline;
	copy->weight = style->weight;
	copy->bold = style->bold;
	copy->italic = style->italic;
	copy->strikethrough = style->strikethrough;
	return copy;
}

void gtk_source_style_apply(const GtkSourceStyle *style, GtkTextTag *tag)
{
	g_return_if_fail(GTK_IS_TEXT_TAG(tag));
	if (!style) {
		g_object_set(tag,
			     "background-set", FALSE,
			     "foreground-set", FALSE,
			     "paragraph-background-set", FALSE,
			     "style-set", FALSE,
			     "weight-set", FALSE,
			     "underline-set", FALSE,
			     "underline-rgba-set", FALSE,
			     "strikethrough-set", FALSE,
			     "scale-set", FALSE,
			     NULL);
		return;
	}
	g_object_freeze_notify(G_OBJECT(tag));
	if (style->mask & SV_STYLE_USE_BACKGROUND)
		g_object_set(tag, "background", style->background, NULL);
	else
		g_object_set(tag, "background-set", FALSE, NULL);
	if (style->mask & SV_STYLE_USE_FOREGROUND)
		g_object_set(tag, "foreground", style->foreground, NULL);
	else
		g_object_set(tag, "foreground-set", FALSE, NULL);
	if (style->mask & SV_STYLE_USE_LINE_BACKGROUND)
		g_object_set(tag, "paragraph-background", style->line_background, NULL);
	else
		g_object_set(tag, "paragraph-background-set", FALSE, NULL);
	if (style->mask & SV_STYLE_USE_ITALIC)
		g_object_set(tag, "style", style->italic ? 2 : 0, NULL);
	else
		g_object_set(tag, "style-set", FALSE, NULL);
	if (style->mask & SV_STYLE_USE_WEIGHT)
		g_object_set(tag, "weight", style->weight, NULL);
	else if (style->mask & SV_STYLE_USE_BOLD)
		g_object_set(tag, "weight", style->bold ? 700 : 400, NULL);
	else
		g_object_set(tag, "weight-set", FALSE, NULL);
	if (style->mask & SV_STYLE_USE_UNDERLINE)
		g_object_set(tag, "underline", style->underline, NULL);
	else
		g_object_set(tag, "underline-set", FALSE, NULL);
	if (style->mask & SV_STYLE_USE_STRIKETHROUGH)
		g_object_set(tag, "strikethrough", style->strikethrough, NULL);
	else
		g_object_set(tag, "strikethrough-set", FALSE, NULL);
	if (style->mask & SV_STYLE_USE_SCALE) {
		double scale = 1.0;
		if (!g_ascii_strcasecmp(style->scale, "large")) scale = 1.2;
		else if (!g_ascii_strcasecmp(style->scale, "x-large")) scale = 1.4;
		else if (!g_ascii_strcasecmp(style->scale, "xx-large")) scale = 1.7;
		else if (!g_ascii_strcasecmp(style->scale, "small")) scale = 0.83;
		else if (!g_ascii_strcasecmp(style->scale, "x-small")) scale = 0.72;
		else if (!g_ascii_strcasecmp(style->scale, "xx-small")) scale = 0.6;
		else {
			double v = g_ascii_strtod(style->scale, NULL);
			if (v > 0.0) scale = v;
		}
		g_object_set(tag, "scale", scale, NULL);
	} else {
		g_object_set(tag, "scale-set", FALSE, NULL);
	}
	g_object_thaw_notify(G_OBJECT(tag));
}

GtkSourceStyleMask sv_style_get_mask(GtkSourceStyle *style)
{
	return style ? style->mask : 0;
}
const char *sv_style_get_foreground(GtkSourceStyle *style) { return style ? style->foreground : NULL; }
const char *sv_style_get_background(GtkSourceStyle *style) { return style ? style->background : NULL; }
const char *sv_style_get_line_background(GtkSourceStyle *style) { return style ? style->line_background : NULL; }
const char *sv_style_get_underline_color(GtkSourceStyle *style) { return style ? style->underline_color : NULL; }
int sv_style_get_underline(GtkSourceStyle *style) { return style ? style->underline : 0; }
int sv_style_get_weight(GtkSourceStyle *style) { return style ? style->weight : 400; }
gboolean sv_style_get_bold(GtkSourceStyle *style) { return style ? style->bold : FALSE; }
gboolean sv_style_get_italic(GtkSourceStyle *style) { return style ? style->italic : FALSE; }
gboolean sv_style_get_strikethrough(GtkSourceStyle *style) { return style ? style->strikethrough : FALSE; }

/* ------------------------------------------------------------------ */
/* GtkSourceStyleScheme                                                */
/* ------------------------------------------------------------------ */

struct _GtkSourceStyleScheme {
	GObject parent_instance;
	char *id;
	char *name;
	char *description;
	char *filename;
	char **authors;
	GHashTable *metadata;
	GHashTable *defined_styles; /* name -> GtkSourceStyle owning */
	GHashTable *style_cache;    /* name -> GtkSourceStyle owning */
	GHashTable *named_colors;   /* name -> char* value */
	char *parent_id;
	GtkSourceStyleScheme *parent; /* borrowed, owned by manager */
};

G_DEFINE_TYPE(GtkSourceStyleScheme, gtk_source_style_scheme, G_TYPE_OBJECT)

static void scheme_finalize(GObject *obj)
{
	GtkSourceStyleScheme *s = GTK_SOURCE_STYLE_SCHEME(obj);
	g_free(s->id); g_free(s->name); g_free(s->description); g_free(s->filename);
	g_free(s->parent_id);
	if (s->authors) g_strfreev(s->authors);
	if (s->metadata) g_hash_table_destroy(s->metadata);
	if (s->defined_styles) g_hash_table_destroy(s->defined_styles);
	if (s->style_cache) g_hash_table_destroy(s->style_cache);
	if (s->named_colors) g_hash_table_destroy(s->named_colors);
	G_OBJECT_CLASS(gtk_source_style_scheme_parent_class)->finalize(obj);
}

static void gtk_source_style_scheme_class_init(GtkSourceStyleSchemeClass *klass)
{
	G_OBJECT_CLASS(klass)->finalize = scheme_finalize;
}

static void gtk_source_style_scheme_init(GtkSourceStyleScheme *s)
{
	memset((char *)s + sizeof(GObject), 0, sizeof(*s) - sizeof(GObject));
	s->defined_styles = g_hash_table_new_full(g_str_hash, g_str_equal, g_free, g_object_unref);
	s->style_cache = g_hash_table_new_full(g_str_hash, g_str_equal, g_free, g_object_unref);
	s->named_colors = g_hash_table_new_full(g_str_hash, g_str_equal, g_free, g_free);
	s->metadata = g_hash_table_new_full(g_str_hash, g_str_equal, g_free, g_free);
}

const char *gtk_source_style_scheme_get_id(GtkSourceStyleScheme *s)
{
	g_return_val_if_fail(GTK_SOURCE_IS_STYLE_SCHEME(s), NULL);
	return s->id;
}
const char *gtk_source_style_scheme_get_name(GtkSourceStyleScheme *s)
{
	g_return_val_if_fail(GTK_SOURCE_IS_STYLE_SCHEME(s), NULL);
	return s->name;
}
const char *gtk_source_style_scheme_get_description(GtkSourceStyleScheme *s)
{
	g_return_val_if_fail(GTK_SOURCE_IS_STYLE_SCHEME(s), NULL);
	return s->description;
}
const char *const *gtk_source_style_scheme_get_authors(GtkSourceStyleScheme *s)
{
	g_return_val_if_fail(GTK_SOURCE_IS_STYLE_SCHEME(s), NULL);
	return s->authors ? (const char *const *)s->authors : NULL;
}
const char *gtk_source_style_scheme_get_filename(GtkSourceStyleScheme *s)
{
	g_return_val_if_fail(GTK_SOURCE_IS_STYLE_SCHEME(s), NULL);
	return s->filename;
}
const char *gtk_source_style_scheme_get_metadata(GtkSourceStyleScheme *s, const char *name)
{
	g_return_val_if_fail(GTK_SOURCE_IS_STYLE_SCHEME(s), NULL);
	return name ? g_hash_table_lookup(s->metadata, name) : NULL;
}

static gboolean parse_color_string(const char *str, GdkRGBA *rgba)
{
	if (!str)
		return FALSE;
	if (str[0] == '#' && gdk_rgba_parse(rgba, str + 1))
		return TRUE;
	return gdk_rgba_parse(rgba, str);
}

static const char *scheme_lookup_named_color(GtkSourceStyleScheme *s, const char *name)
{
	if (!s || !name)
		return NULL;
	const char *val = g_hash_table_lookup(s->named_colors, name);
	if (val)
		return val;
	if (s->parent)
		return scheme_lookup_named_color(s->parent, name);
	return NULL;
}

static const char *scheme_resolve_color(GtkSourceStyleScheme *s, const char *color)
{
	if (!color)
		return NULL;
	GdkRGBA rgba;
	if (color[0] == '#') {
		if (parse_color_string(color, &rgba))
			return color;
		return color;
	}
	const char *named = scheme_lookup_named_color(s, color);
	if (named)
		return scheme_resolve_color(s, named);
	/* fall back to a standard color name */
	if (parse_color_string(color, &rgba))
		return color;
	return color;
}

static void fix_style_colors(GtkSourceStyleScheme *s, GtkSourceStyle *style)
{
	if (style->mask & SV_STYLE_USE_BACKGROUND) {
		const char *resolved = scheme_resolve_color(s, style->background);
		char *copy = g_strdup(resolved);
		g_free(style->background);
		style->background = copy;
	}
	if (style->mask & SV_STYLE_USE_FOREGROUND) {
		const char *resolved = scheme_resolve_color(s, style->foreground);
		char *copy = g_strdup(resolved);
		g_free(style->foreground);
		style->foreground = copy;
	}
	if (style->mask & SV_STYLE_USE_LINE_BACKGROUND) {
		const char *resolved = scheme_resolve_color(s, style->line_background);
		char *copy = g_strdup(resolved);
		g_free(style->line_background);
		style->line_background = copy;
	}
	if (style->mask & SV_STYLE_USE_UNDERLINE_COLOR) {
		const char *resolved = scheme_resolve_color(s, style->underline_color);
		char *copy = g_strdup(resolved);
		g_free(style->underline_color);
		style->underline_color = copy;
	}
}

static GtkSourceStyle *scheme_get_style_internal(GtkSourceStyleScheme *s, const char *id)
{
	GtkSourceStyle *cached = g_hash_table_lookup(s->style_cache, id);
	if (cached)
		return cached;
	GtkSourceStyle *real = g_hash_table_lookup(s->defined_styles, id);
	GtkSourceStyle *style = NULL;
	if (real) {
		style = gtk_source_style_copy(real);
		fix_style_colors(s, style);
	} else if (s->parent) {
		GtkSourceStyle *parent_style = gtk_source_style_scheme_get_style(s->parent, id);
		if (parent_style)
			style = g_object_ref(parent_style);
	}
	if (style)
		g_hash_table_insert(s->style_cache, g_strdup(id), style);
	return style;
}

GtkSourceStyle *gtk_source_style_scheme_get_style(GtkSourceStyleScheme *s, const char *id)
{
	g_return_val_if_fail(GTK_SOURCE_IS_STYLE_SCHEME(s), NULL);
	g_return_val_if_fail(id != NULL, NULL);
	GtkSourceStyle *style = scheme_get_style_internal(s, id);
	if (!style && strcmp(id, "def:net-address") == 0)
		style = scheme_get_style_internal(s, "def:underlined");
	return style;
}

static int parse_style_bool(const char *v)
{
	return v && (!g_ascii_strcasecmp(v, "true") || !g_ascii_strcasecmp(v, "yes") ||
		     !g_ascii_strcasecmp(v, "1"));
}

static GtkSourceStyle *parse_scheme_style_node(GtkSourceStyleScheme *scheme, SvXmlNode *node)
{
	SvXmlNode *n = node;
	const char *use_style = sv_xml_attr(n, "use-style");
	const char *name = sv_xml_attr(n, "name");
	if (!name)
		return NULL;
	GtkSourceStyle *style = NULL;
	if (use_style) {
		GtkSourceStyle *used = gtk_source_style_scheme_get_style(scheme, use_style);
		if (used)
			style = gtk_source_style_copy(used);
		if (style) {
			/* keep raw names? used style already resolved; okay */
		}
	} else {
		style = g_object_new(GTK_SOURCE_TYPE_STYLE, NULL);
		const char *fg = sv_xml_attr(n, "foreground");
		const char *bg = sv_xml_attr(n, "background");
		const char *lbg = sv_xml_attr(n, "line-background");
		const char *underline = sv_xml_attr(n, "underline");
		const char *ulcolor = sv_xml_attr(n, "underline-color");
		const char *scale = sv_xml_attr(n, "scale");
		const char *weight = sv_xml_attr(n, "weight");
		const char *bold = sv_xml_attr(n, "bold");
		const char *italic = sv_xml_attr(n, "italic");
		const char *strike = sv_xml_attr(n, "strikethrough");
		if (fg) { style->foreground = g_strdup(fg); style->mask |= SV_STYLE_USE_FOREGROUND; }
		if (bg) { style->background = g_strdup(bg); style->mask |= SV_STYLE_USE_BACKGROUND; }
		if (lbg) { style->line_background = g_strdup(lbg); style->mask |= SV_STYLE_USE_LINE_BACKGROUND; }
		if (bold) { style->bold = parse_style_bool(bold); style->mask |= SV_STYLE_USE_BOLD; }
		if (italic) { style->italic = parse_style_bool(italic); style->mask |= SV_STYLE_USE_ITALIC; }
		if (strike) { style->strikethrough = parse_style_bool(strike); style->mask |= SV_STYLE_USE_STRIKETHROUGH; }
		if (underline) {
			if (parse_style_bool(underline))
				style->underline = 1;
			else if (!g_ascii_strcasecmp(underline, "double"))
				style->underline = 2;
			else if (!g_ascii_strcasecmp(underline, "low"))
				style->underline = 3;
			else if (!g_ascii_strcasecmp(underline, "error"))
				style->underline = 4;
			else if (!g_ascii_strcasecmp(underline, "none"))
				style->underline = 0;
			else
				style->underline = 1;
			style->mask |= SV_STYLE_USE_UNDERLINE;
		}
		if (ulcolor) { style->underline_color = g_strdup(ulcolor); style->mask |= SV_STYLE_USE_UNDERLINE_COLOR; }
		if (scale) { style->scale = g_strdup(scale); style->mask |= SV_STYLE_USE_SCALE; }
		if (weight) {
			int w = 400;
			if (!g_ascii_strcasecmp(weight, "bold")) w = 700;
			else if (!g_ascii_strcasecmp(weight, "normal")) w = 400;
			else if (!g_ascii_strcasecmp(weight, "light")) w = 300;
			else if (!g_ascii_strcasecmp(weight, "ultralight")) w = 200;
			else if (!g_ascii_strcasecmp(weight, "semibold")) w = 600;
			else if (!g_ascii_strcasecmp(weight, "heavy")) w = 900;
			else if (!g_ascii_strcasecmp(weight, "ultrabold")) w = 800;
			else {
				int v = atoi(weight);
				if (v > 0) w = v;
			}
			style->weight = w;
			style->mask |= SV_STYLE_USE_WEIGHT;
			style->mask &= ~SV_STYLE_USE_BOLD;
		}
	}
	if (!style)
		return NULL;
	(void)scheme;
	return style;
}

static GtkSourceStyleScheme *scheme_new_from_file(const char *filename)
{
	GError *err = NULL;
	SvXmlNode *root = sv_xml_parse_file(filename, &err);
	if (!root) {
		if (err) g_clear_error(&err);
		return NULL;
	}
	if (!root->name || strcmp(root->name, "style-scheme") != 0) {
		sv_xml_node_free(root);
		return NULL;
	}
	const char *version = sv_xml_attr(root, "version");
	if (!version || strcmp(version, "1.0") != 0) {
		sv_xml_node_free(root);
		return NULL;
	}
	const char *id = sv_xml_attr(root, "id");
	if (!id) {
		sv_xml_node_free(root);
		return NULL;
	}
	GtkSourceStyleScheme *scheme = g_object_new(GTK_SOURCE_TYPE_STYLE_SCHEME, NULL);
	scheme->id = g_strdup(id);
	const char *name = sv_xml_attr(root, "_name");
	if (!name) name = sv_xml_attr(root, "name");
	scheme->name = g_strdup(name ? name : id);
	scheme->filename = g_strdup(filename);
	const char *parent = sv_xml_attr(root, "parent-scheme");
	if (parent)
		scheme->parent_id = g_strdup(parent);

	GPtrArray *authors = g_ptr_array_new_with_free_func(g_free);
	for (guint i = 0; i < root->children->len; i++) {
		SvXmlNode *child = g_ptr_array_index(root->children, i);
		const char *cn = child->name;
		if (!cn) continue;
		if (strcmp(cn, "color") == 0) {
			const char *cname = sv_xml_attr(child, "name");
			const char *value = sv_xml_attr(child, "value");
			if (cname && value)
				g_hash_table_replace(scheme->named_colors, g_strdup(cname), g_strdup(value));
		} else if (strcmp(cn, "style") == 0) {
			const char *sname = sv_xml_attr(child, "name");
			if (!sname) continue;
			GtkSourceStyle *style = parse_scheme_style_node(scheme, child);
			if (style)
				g_hash_table_replace(scheme->defined_styles, g_strdup(sname), style);
		} else if (strcmp(cn, "author") == 0) {
			char *txt = sv_xml_text(child);
			if (txt) g_ptr_array_add(authors, g_strdup(g_strstrip(txt)));
			g_free(txt);
		} else if (strcmp(cn, "description") == 0 || strcmp(cn, "_description") == 0) {
			char *txt = sv_xml_text(child);
			g_free(scheme->description);
			scheme->description = g_strstrip(txt ? txt : g_strdup(""));
		} else if (strcmp(cn, "metadata") == 0) {
			for (guint j = 0; j < child->children->len; j++) {
				SvXmlNode *prop = g_ptr_array_index(child->children, j);
				if (prop->name && strcmp(prop->name, "property") == 0) {
					const char *pn = sv_xml_attr(prop, "name");
					char *pv = sv_xml_text(prop);
					if (pn && pv)
						g_hash_table_replace(scheme->metadata, g_strdup(pn),
								     g_strdup(g_strstrip(pv)));
					g_free(pv);
				}
			}
		}
	}
	if (authors->len > 0) {
		g_ptr_array_add(authors, NULL);
		scheme->authors = (char **)g_ptr_array_free(authors, FALSE);
	} else {
		g_ptr_array_free(authors, TRUE);
	}
	/* Scheme styles may use use-style referring to later/earlier definitions;
	 * parse_scheme_style_node resolved existing ones already. */
	sv_xml_node_free(root);
	return scheme;
}

static void scheme_add_builtin_style(GtkSourceStyleScheme *s, const char *name,
				     const char *fg, const char *bg, int weight,
				     gboolean italic, gboolean underline, gboolean strike,
				     const char *scale)
{
	GtkSourceStyle *st = g_object_new(GTK_SOURCE_TYPE_STYLE, NULL);
	if (fg) { st->foreground = g_strdup(fg); st->mask |= SV_STYLE_USE_FOREGROUND; }
	if (bg) { st->background = g_strdup(bg); st->mask |= SV_STYLE_USE_BACKGROUND; }
	if (weight) { st->weight = weight; st->mask |= SV_STYLE_USE_WEIGHT; }
	if (italic) { st->italic = TRUE; st->mask |= SV_STYLE_USE_ITALIC; }
	if (underline) { st->underline = 1; st->mask |= SV_STYLE_USE_UNDERLINE; }
	if (strike) { st->strikethrough = TRUE; st->mask |= SV_STYLE_USE_STRIKETHROUGH; }
	if (scale) { st->scale = g_strdup(scale); st->mask |= SV_STYLE_USE_SCALE; }
	g_hash_table_replace(s->defined_styles, g_strdup(name), st);
}

static GtkSourceStyleScheme *scheme_new_builtin(const char *id)
{
	gboolean dark = strcmp(id, "Classic-dark") == 0;
	GtkSourceStyleScheme *s = g_object_new(GTK_SOURCE_TYPE_STYLE_SCHEME, NULL);
	s->id = g_strdup(id);
	s->name = g_strdup(dark ? "Classic Dark" : "Classic");
	s->description = g_strdup(dark ? "DTK built-in dark style scheme" : "DTK built-in light style scheme");
	const char *comment = dark ? "#80A0FF" : "#0000FF";
	const char *constant = dark ? "#FF60FF" : "#FF00FF";
	const char *special = dark ? "#B0A0FF" : "#6A5ACD";
	const char *ident = dark ? "#40F0FF" : "#008A8C";
	const char *stmt = dark ? "#FFFF60" : "#A52A2A";
	const char *type = dark ? "#60FF60" : "#2E8B57";
	const char *preproc = dark ? "#C060FF" : "#A020F0";
	const char *fg = dark ? "#E0E0E0" : "#000000";
	const char *bg = dark ? "#101010" : "#FFFFFF";
	scheme_add_builtin_style(s, "text", fg, bg, 0, FALSE, FALSE, FALSE, NULL);
	scheme_add_builtin_style(s, "def:comment", comment, NULL, 0, FALSE, FALSE, FALSE, NULL);
	scheme_add_builtin_style(s, "def:constant", constant, NULL, 0, FALSE, FALSE, FALSE, NULL);
	scheme_add_builtin_style(s, "def:special-char", special, NULL, 0, FALSE, FALSE, FALSE, NULL);
	scheme_add_builtin_style(s, "def:identifier", ident, NULL, 0, FALSE, FALSE, FALSE, NULL);
	scheme_add_builtin_style(s, "def:statement", stmt, NULL, 700, FALSE, FALSE, FALSE, NULL);
	scheme_add_builtin_style(s, "def:keyword", stmt, NULL, 700, FALSE, FALSE, FALSE, NULL);
	scheme_add_builtin_style(s, "def:type", type, NULL, 700, FALSE, FALSE, FALSE, NULL);
	scheme_add_builtin_style(s, "def:preprocessor", preproc, NULL, 0, FALSE, FALSE, FALSE, NULL);
	scheme_add_builtin_style(s, "def:function", ident, NULL, 0, FALSE, FALSE, FALSE, NULL);
	scheme_add_builtin_style(s, "def:boolean", special, NULL, 0, FALSE, FALSE, FALSE, NULL);
	scheme_add_builtin_style(s, "def:integer", constant, NULL, 0, FALSE, FALSE, FALSE, NULL);
	scheme_add_builtin_style(s, "def:floating-point", constant, NULL, 0, FALSE, FALSE, FALSE, NULL);
	scheme_add_builtin_style(s, "def:decimal", constant, NULL, 0, FALSE, FALSE, FALSE, NULL);
	scheme_add_builtin_style(s, "def:base-n-integer", constant, NULL, 0, FALSE, FALSE, FALSE, NULL);
	scheme_add_builtin_style(s, "def:special-constant", special, NULL, 0, FALSE, FALSE, FALSE, NULL);
	scheme_add_builtin_style(s, "def:operator", stmt, NULL, 0, FALSE, FALSE, FALSE, NULL);
	scheme_add_builtin_style(s, "def:error", fg, dark ? "#FF0000" : "#FF0000", 700, FALSE, FALSE, FALSE, NULL);
	scheme_add_builtin_style(s, "def:warning", fg, "#FFFF00", 0, FALSE, FALSE, FALSE, NULL);
	scheme_add_builtin_style(s, "def:note", fg, "#FFFF00", 700, FALSE, FALSE, FALSE, NULL);
	scheme_add_builtin_style(s, "def:net-address", NULL, NULL, 0, TRUE, TRUE, FALSE, NULL);
	scheme_add_builtin_style(s, "def:heading", type, NULL, 700, FALSE, FALSE, FALSE, NULL);
	scheme_add_builtin_style(s, "def:emphasis", NULL, NULL, 0, TRUE, FALSE, FALSE, NULL);
	scheme_add_builtin_style(s, "def:strong-emphasis", stmt, NULL, 700, FALSE, FALSE, FALSE, NULL);
	scheme_add_builtin_style(s, "def:inline-code", ident, NULL, 0, FALSE, FALSE, FALSE, NULL);
	scheme_add_builtin_style(s, "def:link-text", comment, NULL, 0, FALSE, FALSE, FALSE, NULL);
	scheme_add_builtin_style(s, "def:link-symbol", comment, NULL, 700, FALSE, FALSE, FALSE, NULL);
	scheme_add_builtin_style(s, "def:link-destination", NULL, NULL, 0, TRUE, TRUE, FALSE, NULL);
	scheme_add_builtin_style(s, "def:insertion", NULL, NULL, 0, FALSE, TRUE, FALSE, NULL);
	scheme_add_builtin_style(s, "def:deletion", NULL, NULL, 0, FALSE, FALSE, TRUE, NULL);
	return s;
}

/* ------------------------------------------------------------------ */
/* GtkSourceStyleSchemeManager                                         */
/* ------------------------------------------------------------------ */

struct _GtkSourceStyleSchemeManager {
	GObject parent_instance;
	GHashTable *schemes; /* id -> scheme */
	char **ids;
	char **search_path;
	gboolean need_reload;
};

G_DEFINE_TYPE(GtkSourceStyleSchemeManager, gtk_source_style_scheme_manager, G_TYPE_OBJECT)
static GtkSourceStyleSchemeManager *default_manager;

static void gtk_source_style_scheme_manager_finalize(GObject *obj)
{
	GtkSourceStyleSchemeManager *m = GTK_SOURCE_STYLE_SCHEME_MANAGER(obj);
	if (m->schemes) g_hash_table_destroy(m->schemes);
	g_strfreev(m->ids);
	g_strfreev(m->search_path);
	G_OBJECT_CLASS(gtk_source_style_scheme_manager_parent_class)->finalize(obj);
}

static void gtk_source_style_scheme_manager_class_init(GtkSourceStyleSchemeManagerClass *klass)
{
	G_OBJECT_CLASS(klass)->finalize = gtk_source_style_scheme_manager_finalize;
}

static void gtk_source_style_scheme_manager_init(GtkSourceStyleSchemeManager *m)
{
	m->schemes = NULL;
	m->ids = NULL;
	m->search_path = NULL;
	m->need_reload = TRUE;
}

static char **sv_default_dirs(const char *basename)
{
	GPtrArray *dirs = g_ptr_array_new_with_free_func(g_free);
	g_ptr_array_add(dirs, g_build_filename(g_get_user_data_dir(), "gtksourceview-5", basename, NULL));
	g_ptr_array_add(dirs, g_build_filename(g_get_user_data_dir(), "gtksourceview-4", basename, NULL));
	const char *const *sys = g_get_system_data_dirs();
	for (guint i = 0; sys && sys[i]; i++) {
		g_ptr_array_add(dirs, g_build_filename(sys[i], "gtksourceview-5", basename, NULL));
		g_ptr_array_add(dirs, g_build_filename(sys[i], "gtksourceview-4", basename, NULL));
	}
	g_ptr_array_add(dirs, g_strdup("/usr/share/gtksourceview-5/" ""));
	g_ptr_array_add(dirs, NULL);
	/* Fix last entry to actual full dir; simpler build direct. */
	g_free(g_ptr_array_index(dirs, dirs->len - 2));
	g_ptr_array_index(dirs, dirs->len - 2) = g_build_filename("/usr/share", "gtksourceview-5", basename, NULL);
	GPtrArray *out = g_ptr_array_new_with_free_func(g_free);
	/* dedupe */
	for (guint i = 0; i + 1 < dirs->len; i++) {
		const char *d = g_ptr_array_index(dirs, i);
		gboolean dup = FALSE;
		for (guint j = 0; j < out->len; j++)
			if (strcmp(d, g_ptr_array_index(out, j)) == 0) { dup = TRUE; break; }
		if (!dup) g_ptr_array_add(out, g_strdup(d));
	}
	g_ptr_array_add(out, NULL);
	g_ptr_array_free(dirs, TRUE);
	return (char **)g_ptr_array_free(out, FALSE);
}

static int scheme_compare(gconstpointer a, gconstpointer b)
{
	GtkSourceStyleScheme *sa = *(GtkSourceStyleScheme * const *)a;
	GtkSourceStyleScheme *sb = *(GtkSourceStyleScheme * const *)b;
	return strcmp(sa->name ? sa->name : "", sb->name ? sb->name : "");
}

static void scheme_manager_reload(GtkSourceStyleSchemeManager *m)
{
	if (!m->need_reload)
		return;
	GHashTable *hash = g_hash_table_new_full(g_str_hash, g_str_equal, g_free, g_object_unref);
	GPtrArray *list = g_ptr_array_new();
	if (!m->search_path)
		m->search_path = sv_default_dirs("styles");
	for (guint i = 0; m->search_path && m->search_path[i]; i++) {
		const char *path = m->search_path[i];
		if (!path) continue;
		if (g_file_test(path, G_FILE_TEST_IS_REGULAR)) {
			if (g_str_has_suffix(path, ".xml")) {
				GtkSourceStyleScheme *s = scheme_new_from_file(path);
				if (s && !g_hash_table_contains(hash, s->id)) {
					g_ptr_array_add(list, s);
					g_hash_table_insert(hash, g_strdup(s->id), s);
				} else if (s) {
					g_object_unref(s);
				}
			}
			continue;
		}
		GDir *dir = g_dir_open(path, 0, NULL);
		if (!dir) continue;
		const char *name;
		while ((name = g_dir_read_name(dir))) {
			if (!g_str_has_suffix(name, ".xml"))
				continue;
			char *full = g_build_filename(path, name, NULL);
			if (g_file_test(full, G_FILE_TEST_IS_REGULAR)) {
				GtkSourceStyleScheme *s = scheme_new_from_file(full);
				if (s && !g_hash_table_contains(hash, s->id)) {
					g_ptr_array_add(list, s);
					g_hash_table_insert(hash, g_strdup(s->id), s);
				} else if (s) {
					g_object_unref(s);
				}
			}
			g_free(full);
		}
		g_dir_close(dir);
	}
	/* Resolve parent schemes. */
	for (guint i = 0; i < list->len; i++) {
		GtkSourceStyleScheme *s = g_ptr_array_index(list, i);
		if (s->parent_id) {
			GtkSourceStyleScheme *p = g_hash_table_lookup(hash, s->parent_id);
			if (p)
				s->parent = p;
		}
	}
	/* Built-in fallback schemes when not supplied by files. */
	if (!g_hash_table_contains(hash, "Classic")) {
		GtkSourceStyleScheme *s = scheme_new_builtin("Classic");
		g_ptr_array_add(list, s);
		g_hash_table_insert(hash, g_strdup("Classic"), s);
	}
	if (!g_hash_table_contains(hash, "Classic-dark")) {
		GtkSourceStyleScheme *s = scheme_new_builtin("Classic-dark");
		g_ptr_array_add(list, s);
		g_hash_table_insert(hash, g_strdup("Classic-dark"), s);
	}
	g_ptr_array_sort(list, scheme_compare);
	g_strfreev(m->ids);
	m->ids = g_new0(char *, list->len + 1);
	for (guint i = 0; i < list->len; i++) {
		GtkSourceStyleScheme *s = g_ptr_array_index(list, i);
		m->ids[i] = g_strdup(s->id);
	}
	g_ptr_array_free(list, TRUE);
	if (m->schemes) g_hash_table_destroy(m->schemes);
	m->schemes = hash;
	m->need_reload = FALSE;
}

GtkSourceStyleSchemeManager *gtk_source_style_scheme_manager_new(void)
{
	return g_object_new(GTK_SOURCE_TYPE_STYLE_SCHEME_MANAGER, NULL);
}
GtkSourceStyleSchemeManager *gtk_source_style_scheme_manager_get_default(void)
{
	if (!default_manager) {
		default_manager = gtk_source_style_scheme_manager_new();
		g_object_add_weak_pointer(G_OBJECT(default_manager), (gpointer *)&default_manager);
	}
	return default_manager;
}

void gtk_source_style_scheme_manager_set_search_path(GtkSourceStyleSchemeManager *m,
						     const char *const *path)
{
	g_return_if_fail(GTK_SOURCE_IS_STYLE_SCHEME_MANAGER(m));
	g_strfreev(m->search_path);
	m->search_path = path ? g_strdupv((char **)path) : NULL;
	m->need_reload = TRUE;
}
void gtk_source_style_scheme_manager_append_search_path(GtkSourceStyleSchemeManager *m, const char *path)
{
	g_return_if_fail(GTK_SOURCE_IS_STYLE_SCHEME_MANAGER(m));
	g_return_if_fail(path != NULL);
	if (!m->search_path) m->search_path = sv_default_dirs("styles");
	guint len = g_strv_length(m->search_path);
	m->search_path = g_renew(char *, m->search_path, len + 2);
	m->search_path[len] = g_strdup(path);
	m->search_path[len + 1] = NULL;
	m->need_reload = TRUE;
}
void gtk_source_style_scheme_manager_prepend_search_path(GtkSourceStyleSchemeManager *m, const char *path)
{
	g_return_if_fail(GTK_SOURCE_IS_STYLE_SCHEME_MANAGER(m));
	g_return_if_fail(path != NULL);
	if (!m->search_path) m->search_path = sv_default_dirs("styles");
	guint len = g_strv_length(m->search_path);
	char **n = g_new0(char *, len + 2);
	n[0] = g_strdup(path);
	for (guint i = 0; i < len; i++) n[i + 1] = m->search_path[i];
	g_free(m->search_path);
	m->search_path = n;
	m->need_reload = TRUE;
}
const char *const *gtk_source_style_scheme_manager_get_search_path(GtkSourceStyleSchemeManager *m)
{
	g_return_val_if_fail(GTK_SOURCE_IS_STYLE_SCHEME_MANAGER(m), NULL);
	if (!m->search_path) m->search_path = sv_default_dirs("styles");
	return (const char *const *)m->search_path;
}
void gtk_source_style_scheme_manager_force_rescan(GtkSourceStyleSchemeManager *m)
{
	g_return_if_fail(GTK_SOURCE_IS_STYLE_SCHEME_MANAGER(m));
	m->need_reload = TRUE;
}
const char *const *gtk_source_style_scheme_manager_get_scheme_ids(GtkSourceStyleSchemeManager *m)
{
	g_return_val_if_fail(GTK_SOURCE_IS_STYLE_SCHEME_MANAGER(m), NULL);
	scheme_manager_reload(m);
	return (const char *const *)m->ids;
}
GtkSourceStyleScheme *gtk_source_style_scheme_manager_get_scheme(GtkSourceStyleSchemeManager *m,
								 const char *id)
{
	g_return_val_if_fail(GTK_SOURCE_IS_STYLE_SCHEME_MANAGER(m), NULL);
	if (!id) return NULL;
	scheme_manager_reload(m);
	return g_hash_table_lookup(m->schemes, id);
}
