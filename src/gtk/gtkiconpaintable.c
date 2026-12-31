/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK GtkIconPaintable — icon paintable backed by native GtkSvg or GdkTexture.
 *
 * Source-compatible with GTK 4.24 gtk/gtkiconpaintable.h and
 * gtk/gtkiconpaintable.c (original API design by Red Hat, 2002-2003;
 * https://gitlab.gnome.org/GNOME/gtk/-/blob/main/gtk/gtkiconpaintable.c).
 * SVG icons are loaded into GtkSvg (symbolic files enable traditional
 * symbolic rendering), PNG icons are decoded into GdkTexture; symbolic PNGs
 * are alpha-tinted with the symbolic foreground color. No GdkPixbuf or
 * external SVG/image library is used.
 */
#include "gtk-private.h"
#include "gtk-icon-private.h"
#include "svg-private.h"

#include <math.h>
#include <string.h>

struct _GtkIconPaintable {
	GObject parent_instance;
	GFile *file; /* owned, when created from a local GFile */
	char *filename; /* local path or resource path */
	char *icon_name;
	gboolean is_resource;
	gboolean is_svg;
	gboolean is_symbolic;
	gboolean use_builtin_missing;
	int desired_size;
	int desired_scale;
	gboolean loaded;
	GtkSvg *svg;
	GdkTexture *texture;
	GdkTexture *tinted;
	gboolean has_tint;
	GdkRGBA tint_color;
};

static void gtk_icon_paintable_paintable_init(GdkPaintableInterface *iface);
static void gtk_icon_paintable_symbolic_init(GtkSymbolicPaintableInterface *iface);
G_DEFINE_TYPE_WITH_CODE(GtkIconPaintable, gtk_icon_paintable, G_TYPE_OBJECT,
			G_IMPLEMENT_INTERFACE(GDK_TYPE_PAINTABLE,
					      gtk_icon_paintable_paintable_init)
			G_IMPLEMENT_INTERFACE(GTK_TYPE_SYMBOLIC_PAINTABLE,
					      gtk_icon_paintable_symbolic_init))

static void gtk_icon_paintable_snapshot(GdkPaintable *paintable, GdkSnapshot *snapshot,
					double width, double height);
static void gtk_icon_paintable_snapshot_symbolic(GtkSymbolicPaintable *paintable,
						 GdkSnapshot *snapshot, double width,
						 double height, const GdkRGBA *colors,
						 gsize n_colors);
static void gtk_icon_paintable_snapshot_with_weight(GtkSymbolicPaintable *paintable,
						    GdkSnapshot *snapshot, double width,
						    double height, const GdkRGBA *colors,
						    gsize n_colors, double weight);

enum {
	PROP_0 = 0,
	PROP_FILE,
	PROP_ICON_NAME,
	PROP_IS_SYMBOLIC,
	PROP_SIZE,
	PROP_SCALE,
	N_PROPS
};

static GParamSpec *icon_props[N_PROPS];

static const char builtin_missing_svg[] =
	"<svg xmlns='http://www.w3.org/2000/svg' width='16' height='16' viewBox='0 0 16 16'>"
	"<rect x='1' y='1' width='14' height='14' rx='2.5' fill='#b0b0b0'/>"
	"<rect x='4' y='4' width='8' height='2' fill='#303030'/>"
	"<rect x='7' y='7' width='2' height='4' fill='#303030'/>"
	"<rect x='7' y='12' width='2' height='2' fill='#303030'/>"
	"</svg>";

static gboolean icon_filename_is_symbolic(const char *filename)
{
	if (!filename)
		return FALSE;
	return g_str_has_suffix(filename, "-symbolic.svg") ||
	       g_str_has_suffix(filename, ".symbolic.png") ||
	       g_str_has_suffix(filename, "-symbolic-ltr.svg") ||
	       g_str_has_suffix(filename, "-symbolic-rtl.svg");
}

static void gtk_icon_paintable_clear_loaded(GtkIconPaintable *self)
{
	g_clear_object(&self->svg);
	g_clear_object(&self->texture);
	g_clear_object(&self->tinted);
	self->has_tint = FALSE;
	self->loaded = FALSE;
}

static void gtk_icon_paintable_set_file_internal(GtkIconPaintable *self, GFile *file)
{
	if (!file)
		return;
	if (self->file == file)
		return;
	g_clear_object(&self->file);
	self->file = g_object_ref(file);
	g_free(self->filename);
	self->filename = g_file_get_path(file);
	self->is_resource = FALSE;
	self->use_builtin_missing = FALSE;
	self->is_svg = self->filename && g_str_has_suffix(self->filename, ".svg");
	self->is_symbolic = icon_filename_is_symbolic(self->filename);
	gtk_icon_paintable_clear_loaded(self);
}

void dtk_icon_paintable_set_icon_name_internal(GtkIconPaintable *self, const char *icon_name)
{
	g_return_if_fail(GTK_IS_ICON_PAINTABLE(self));
	if (g_strcmp0(self->icon_name, icon_name) == 0)
		return;
	g_free(self->icon_name);
	self->icon_name = g_strdup(icon_name);
}

GtkIconPaintable *gtk_icon_paintable_new_for_file(GFile *file, int size, int scale)
{
	g_return_val_if_fail(G_IS_FILE(file), NULL);
	if (size < 1)
		size = 16;
	if (scale < 1)
		scale = 1;
	return g_object_new(GTK_TYPE_ICON_PAINTABLE,
			    "file", file, "size", size, "scale", scale, NULL);
}

GtkIconPaintable *_dtk_icon_paintable_new_for_resource(const char *resource_path,
						       const char *icon_name, int size,
						       int scale)
{
	g_return_val_if_fail(resource_path != NULL, NULL);
	if (size < 1)
		size = 16;
	if (scale < 1)
		scale = 1;
	GtkIconPaintable *self = g_object_new(GTK_TYPE_ICON_PAINTABLE, "size", size,
					      "scale", scale, NULL);
	self->filename = g_strdup(resource_path);
	self->is_resource = TRUE;
	self->is_svg = g_str_has_suffix(resource_path, ".svg");
	self->is_symbolic = icon_filename_is_symbolic(resource_path);
	self->icon_name = g_strdup(icon_name);
	return self;
}

GtkIconPaintable *_dtk_icon_paintable_new_builtin_missing(int size, int scale)
{
	if (size < 1)
		size = 16;
	if (scale < 1)
		scale = 1;
	GtkIconPaintable *self = g_object_new(GTK_TYPE_ICON_PAINTABLE, "size", size,
					      "scale", scale, NULL);
	self->use_builtin_missing = TRUE;
	self->is_symbolic = FALSE;
	self->is_svg = TRUE;
	self->icon_name = g_strdup("image-missing");
	return self;
}

static void load_builtin_missing(GtkIconPaintable *self)
{
	GBytes *bytes = g_bytes_new_static(builtin_missing_svg,
					   sizeof(builtin_missing_svg) - 1);
	GtkSvg *svg = gtk_svg_new_from_bytes(bytes);
	g_bytes_unref(bytes);
	if (svg) {
		g_clear_object(&self->svg);
		self->svg = svg;
	}
}

static gboolean ensure_loaded(GtkIconPaintable *self)
{
	if (self->loaded)
		return self->svg != NULL || self->texture != NULL;
	self->loaded = TRUE;
	if (self->use_builtin_missing) {
		load_builtin_missing(self);
		return self->svg != NULL;
	}
	if (!self->filename) {
		self->use_builtin_missing = TRUE;
		g_free(self->icon_name);
		self->icon_name = g_strdup("image-missing");
		self->is_symbolic = FALSE;
		load_builtin_missing(self);
		return self->svg != NULL;
	}
	GBytes *bytes = NULL;
	GError *error = NULL;
	if (self->is_resource) {
		bytes = g_resources_lookup_data(self->filename, 0, &error);
	} else {
		char *data = NULL;
		gsize len = 0;
		if (g_file_get_contents(self->filename, &data, &len, &error))
			bytes = g_bytes_new_take(data, len);
	}
	gboolean ok = FALSE;
	if (bytes) {
		if (self->is_svg) {
			GtkSvg *svg = gtk_svg_new();
			if (svg && self->is_symbolic)
				gtk_svg_set_features(svg,
						     GTK_SVG_DEFAULT_FEATURES |
						     GTK_SVG_TRADITIONAL_SYMBOLIC);
			if (svg)
				gtk_svg_load_from_bytes(svg, bytes);
			double svg_w = 0, svg_h = 0;
			if (svg && dtk_svg_get_document(svg) &&
			    dtk_svg_get_size(svg, &svg_w, &svg_h)) {
				g_clear_object(&self->svg);
				self->svg = svg;
				ok = TRUE;
			} else {
				if (svg)
					g_object_unref(svg);
				if (!error)
					g_set_error_literal(&error, GTK_SVG_ERROR,
							    GTK_SVG_ERROR_INVALID_SYNTAX,
							    "Failed to parse SVG icon");
			}
		} else {
			GdkTexture *texture = gdk_texture_new_from_bytes(bytes, &error);
			if (texture) {
				g_clear_object(&self->texture);
				self->texture = texture;
				ok = TRUE;
			}
		}
		g_bytes_unref(bytes);
	}
	if (!ok) {
		g_warning("Failed to load icon %s: %s", self->filename,
			  error && error->message ? error->message : "unknown error");
		g_clear_error(&error);
		self->use_builtin_missing = TRUE;
		self->is_symbolic = FALSE;
		g_free(self->icon_name);
		self->icon_name = g_strdup("image-missing");
		load_builtin_missing(self);
		return self->svg != NULL;
	}
	g_clear_error(&error);
	return TRUE;
}

static gboolean rgba_near(const GdkRGBA *a, const GdkRGBA *b)
{
	return fabs(a->red - b->red) < 1e-4 && fabs(a->green - b->green) < 1e-4 &&
	       fabs(a->blue - b->blue) < 1e-4 && fabs(a->alpha - b->alpha) < 1e-4;
}

static GdkTexture *icon_get_tinted_texture(GtkIconPaintable *self, const GdkRGBA *fg)
{
	if (!self->texture)
		return NULL;
	if (self->tinted && self->has_tint && rgba_near(&self->tint_color, fg))
		return self->tinted;
	DtkPaintSurface *src = dtk_texture_get_surface(self->texture);
	if (!src || src->width <= 0 || src->height <= 0)
		return self->texture;
	DtkPaintSurface *dst = dtk_paint_surface_new(src->width, src->height,
						     DTK_PAINT_ARGB8888);
	if (!dst)
		return self->texture;
	for (int y = 0; y < src->height; y++) {
		const guint32 *srow =
			(const guint32 *)(const void *)(src->pixels + (gsize)y * src->stride);
		guint32 *drow = (guint32 *)(void *)(dst->pixels + (gsize)y * dst->stride);
		for (int x = 0; x < src->width; x++) {
			guint32 sp = srow[x];
			guint32 sa = sp >> 24;
			if (sa == 0) {
				drow[x] = 0;
				continue;
			}
			double a = ((double)sa / 255.0) * fg->alpha;
			guint32 oa = (guint32)lrint(fmin(fmax(a, 0.0), 1.0) * 255.0);
			if (oa == 0) {
				drow[x] = 0;
				continue;
			}
			guint32 r = (guint32)lrint(fmin(fmax(fg->red * a, 0.0), 1.0) * 255.0);
			guint32 g = (guint32)lrint(fmin(fmax(fg->green * a, 0.0), 1.0) * 255.0);
			guint32 b = (guint32)lrint(fmin(fmax(fg->blue * a, 0.0), 1.0) * 255.0);
			if (r > oa)
				r = oa;
			if (g > oa)
				g = oa;
			if (b > oa)
				b = oa;
			drow[x] = (oa << 24) | (r << 16) | (g << 8) | b;
		}
	}
	GdkTexture *tinted = dtk_texture_new_from_surface(dst);
	if (!tinted)
		return self->texture;
	g_clear_object(&self->tinted);
	self->tinted = tinted;
	self->tint_color = *fg;
	self->has_tint = TRUE;
	return self->tinted;
}

static void icon_paintable_snapshot_full(GtkIconPaintable *self, GdkSnapshot *snapshot,
					 double width, double height,
					 const GdkRGBA *colors, gsize n_colors,
					 double weight)
{
	if (width <= 0.0 || height <= 0.0)
		return;
	if (!ensure_loaded(self))
		return;
	if (self->svg) {
		if (GTK_IS_SYMBOLIC_PAINTABLE(self->svg))
			gtk_symbolic_paintable_snapshot_with_weight(
				GTK_SYMBOLIC_PAINTABLE(self->svg), snapshot, width, height,
				colors, n_colors, weight);
		else
			gdk_paintable_snapshot(GDK_PAINTABLE(self->svg), snapshot, width,
					       height);
		return;
	}
	if (self->texture) {
		if (self->is_symbolic) {
			GdkRGBA fallback = { 0.7450980392156863, 0.7450980392156863,
					     0.7450980392156863, 1.0 };
			const GdkRGBA *fg = (colors && n_colors > 0) ? &colors[0] : &fallback;
			GdkTexture *tinted = icon_get_tinted_texture(self, fg);
			if (tinted)
				gdk_paintable_snapshot(GDK_PAINTABLE(tinted), snapshot, width,
						       height);
		} else {
			gdk_paintable_snapshot(GDK_PAINTABLE(self->texture), snapshot, width,
					       height);
		}
	}
}

static void gtk_icon_paintable_snapshot(GdkPaintable *paintable, GdkSnapshot *snapshot,
					double width, double height)
{
	gtk_symbolic_paintable_snapshot_with_weight(GTK_SYMBOLIC_PAINTABLE(paintable),
						    snapshot, width, height, NULL, 0, 400.0);
}

static void gtk_icon_paintable_snapshot_symbolic(GtkSymbolicPaintable *paintable,
						 GdkSnapshot *snapshot, double width,
						 double height, const GdkRGBA *colors,
						 gsize n_colors)
{
	gtk_icon_paintable_snapshot_with_weight(paintable, snapshot, width, height, colors,
						n_colors, 400.0);
}

static void gtk_icon_paintable_snapshot_with_weight(GtkSymbolicPaintable *paintable,
						    GdkSnapshot *snapshot, double width,
						    double height, const GdkRGBA *colors,
						    gsize n_colors, double weight)
{
	icon_paintable_snapshot_full(GTK_ICON_PAINTABLE(paintable), snapshot, width, height,
				     colors, n_colors, weight);
}

static GdkPaintableFlags gtk_icon_paintable_get_flags(GdkPaintable *paintable)
{
	(void)paintable;
	return GDK_PAINTABLE_STATIC_SIZE | GDK_PAINTABLE_STATIC_CONTENTS;
}

static int gtk_icon_paintable_get_intrinsic_width(GdkPaintable *paintable)
{
	return GTK_ICON_PAINTABLE(paintable)->desired_size;
}

static int gtk_icon_paintable_get_intrinsic_height(GdkPaintable *paintable)
{
	return GTK_ICON_PAINTABLE(paintable)->desired_size;
}

static double gtk_icon_paintable_get_intrinsic_aspect_ratio(GdkPaintable *paintable)
{
	return GTK_ICON_PAINTABLE(paintable)->desired_size > 0 ? 1.0 : 0.0;
}

static void gtk_icon_paintable_paintable_init(GdkPaintableInterface *iface)
{
	iface->snapshot = gtk_icon_paintable_snapshot;
	iface->get_flags = gtk_icon_paintable_get_flags;
	iface->get_intrinsic_width = gtk_icon_paintable_get_intrinsic_width;
	iface->get_intrinsic_height = gtk_icon_paintable_get_intrinsic_height;
	iface->get_intrinsic_aspect_ratio = gtk_icon_paintable_get_intrinsic_aspect_ratio;
}

static void gtk_icon_paintable_symbolic_init(GtkSymbolicPaintableInterface *iface)
{
	iface->snapshot_symbolic = gtk_icon_paintable_snapshot_symbolic;
	iface->snapshot_with_weight = gtk_icon_paintable_snapshot_with_weight;
}

GFile *gtk_icon_paintable_get_file(GtkIconPaintable *self)
{
	g_return_val_if_fail(GTK_IS_ICON_PAINTABLE(self), NULL);
	if (self->file)
		return g_object_ref(self->file);
	if (self->filename && !self->use_builtin_missing) {
		/* DTK's GIO only provides local POSIX GFile; for resource icons
		 * this returns a GFile carrying the resource path. */
		return g_file_new_for_path(self->filename);
	}
	return NULL;
}

const char *gtk_icon_paintable_get_icon_name(GtkIconPaintable *self)
{
	g_return_val_if_fail(GTK_IS_ICON_PAINTABLE(self), NULL);
	return self->icon_name;
}

gboolean gtk_icon_paintable_is_symbolic(GtkIconPaintable *self)
{
	g_return_val_if_fail(GTK_IS_ICON_PAINTABLE(self), FALSE);
	return self->is_symbolic;
}

static void gtk_icon_paintable_get_property(GObject *object, guint prop_id, GValue *value,
					    GParamSpec *pspec)
{
	(void)pspec;
	GtkIconPaintable *self = GTK_ICON_PAINTABLE(object);
	switch (prop_id) {
	case PROP_FILE:
		g_value_take_object(value, gtk_icon_paintable_get_file(self));
		break;
	case PROP_ICON_NAME:
		g_value_set_string(value, self->icon_name);
		break;
	case PROP_IS_SYMBOLIC:
		g_value_set_boolean(value, self->is_symbolic);
		break;
	case PROP_SIZE:
		g_value_set_int(value, self->desired_size);
		break;
	case PROP_SCALE:
		g_value_set_int(value, self->desired_scale);
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
		break;
	}
}

static void gtk_icon_paintable_set_property(GObject *object, guint prop_id,
					    const GValue *value, GParamSpec *pspec)
{
	GtkIconPaintable *self = GTK_ICON_PAINTABLE(object);
	switch (prop_id) {
	case PROP_FILE:
		gtk_icon_paintable_set_file_internal(self, g_value_get_object(value));
		break;
	case PROP_ICON_NAME:
		g_free(self->icon_name);
		self->icon_name = g_value_dup_string(value);
		break;
	case PROP_IS_SYMBOLIC: {
		gboolean symbolic = g_value_get_boolean(value) != FALSE;
		if (self->is_symbolic != symbolic) {
			self->is_symbolic = symbolic;
			g_object_notify_by_pspec(object, pspec);
		}
		break;
	}
	case PROP_SIZE: {
		int size = g_value_get_int(value);
		if (self->desired_size != size) {
			self->desired_size = size;
			g_object_notify_by_pspec(object, pspec);
		}
		break;
	}
	case PROP_SCALE: {
		int scale = g_value_get_int(value);
		if (self->desired_scale != scale) {
			self->desired_scale = scale;
			g_object_notify_by_pspec(object, pspec);
		}
		break;
	}
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
		break;
	}
}

static void gtk_icon_paintable_finalize(GObject *object)
{
	GtkIconPaintable *self = GTK_ICON_PAINTABLE(object);
	g_clear_object(&self->file);
	g_free(self->filename);
	g_free(self->icon_name);
	g_clear_object(&self->svg);
	g_clear_object(&self->texture);
	g_clear_object(&self->tinted);
	G_OBJECT_CLASS(gtk_icon_paintable_parent_class)->finalize(object);
}

static void gtk_icon_paintable_class_init(GtkIconPaintableClass *klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS(klass);
	object_class->get_property = gtk_icon_paintable_get_property;
	object_class->set_property = gtk_icon_paintable_set_property;
	object_class->finalize = gtk_icon_paintable_finalize;

	icon_props[PROP_FILE] =
		g_param_spec_object("file", "File", "The file representing the icon",
				    G_TYPE_FILE,
				    G_PARAM_CONSTRUCT_ONLY | G_PARAM_READWRITE |
				    G_PARAM_STATIC_NAME);
	icon_props[PROP_ICON_NAME] =
		g_param_spec_string("icon-name", "Icon name",
				    "The icon name that was chosen during lookup", NULL,
				    G_PARAM_CONSTRUCT_ONLY | G_PARAM_READWRITE |
				    G_PARAM_STATIC_NAME);
	icon_props[PROP_IS_SYMBOLIC] =
		g_param_spec_boolean("is-symbolic", "Is symbolic",
				     "Whether the icon is symbolic or not", FALSE,
				     G_PARAM_READWRITE | G_PARAM_EXPLICIT_NOTIFY |
				     G_PARAM_STATIC_NAME);
	icon_props[PROP_SIZE] =
		g_param_spec_int("size", "Size", "Desired icon size", 0, G_MAXINT, 16,
				 G_PARAM_READWRITE | G_PARAM_EXPLICIT_NOTIFY |
				 G_PARAM_STATIC_NAME);
	icon_props[PROP_SCALE] =
		g_param_spec_int("scale", "Scale", "Desired icon scale", 0, G_MAXINT, 1,
				 G_PARAM_READWRITE | G_PARAM_EXPLICIT_NOTIFY |
				 G_PARAM_STATIC_NAME);
	g_object_class_install_properties(object_class, N_PROPS, icon_props);
}

static void gtk_icon_paintable_init(GtkIconPaintable *self)
{
	self->desired_size = 16;
	self->desired_scale = 1;
}

/* ------------------------------------------------------------------ */
/* Widget integration helpers                                         */
/* ------------------------------------------------------------------ */

void dtk_icon_get_symbolic_colors(GtkWidget *widget, GdkRGBA colors[5])
{
	const DtkCssStyle *css = dtk_widget_get_css_style(widget);
	guint32 fg = css ? css->color : 0xffffffffu;
	colors[0] = dtk_rgba_from_argb(fg);
	colors[1] = dtk_rgba_from_argb(
		dtk_style_token_color("error_color", 0xffcc0000u));
	colors[2] = dtk_rgba_from_argb(
		dtk_style_token_color("warning_color", 0xfff57900u));
	colors[3] = dtk_rgba_from_argb(
		dtk_style_token_color("success_color", 0xff26ab62u));
	colors[4] = dtk_rgba_from_argb(
		dtk_style_token_color("accent_color", 0xff3584e4u));
}

void dtk_icon_snapshot_widget(GtkWidget *widget, GtkSnapshot *snapshot, GdkPaintable *paintable,
			      double width, double height)
{
	if (!paintable || width <= 0.0 || height <= 0.0 || !snapshot)
		return;
	if (GTK_IS_SYMBOLIC_PAINTABLE(paintable)) {
		GdkRGBA colors[5];
		dtk_icon_get_symbolic_colors(widget, colors);
		if (colors[0].alpha <= 0.0)
			return;
		gtk_symbolic_paintable_snapshot_with_weight(
			GTK_SYMBOLIC_PAINTABLE(paintable), snapshot, width, height, colors,
			5, 400.0);
	} else {
		gdk_paintable_snapshot(paintable, snapshot, width, height);
	}
}

GtkIconPaintable *dtk_icon_theme_lookup_for_widget(GtkWidget *widget, const char *icon_name,
						   int size, GtkIconLookupFlags flags)
{
	if (!icon_name || !*icon_name)
		return NULL;
	GdkDisplay *display = widget ? gtk_widget_get_display(widget) : NULL;
	if (!display)
		display = gdk_display_get_default();
	int scale = widget ? gtk_widget_get_scale_factor(widget) : 1;
	if (scale < 1)
		scale = 1;
	GtkTextDirection dir = widget ? gtk_widget_get_direction(widget) : GTK_TEXT_DIR_LTR;
	if (dir != GTK_TEXT_DIR_LTR && dir != GTK_TEXT_DIR_RTL)
		dir = GTK_TEXT_DIR_LTR;
	if (size <= 0)
		size = 16;
	if (display) {
		GtkIconTheme *theme = gtk_icon_theme_get_for_display(display);
		if (theme)
			return gtk_icon_theme_lookup_icon(theme, icon_name, NULL, size, scale,
							  dir, flags);
	}
	GtkIconTheme *theme = gtk_icon_theme_new();
	GtkIconPaintable *icon = gtk_icon_theme_lookup_icon(theme, icon_name, NULL, size,
							    scale, dir, flags);
	g_object_unref(theme);
	return icon;
}

void dtk_icon_snapshot_named(GtkWidget *widget, GtkSnapshot *snapshot, const char *icon_name,
			     float x, float y, double width, double height)
{
	if (!snapshot || !icon_name || !*icon_name || width <= 0.0 || height <= 0.0)
		return;
	int size = (int)ceil(width > height ? width : height);
	GtkIconPaintable *icon = dtk_icon_theme_lookup_for_widget(widget, icon_name, size,
								  GTK_ICON_LOOKUP_NONE);
	if (!icon)
		return;
	gtk_snapshot_save(snapshot);
	gtk_snapshot_translate(snapshot, &GRAPHENE_POINT_INIT(x, y));
	dtk_icon_snapshot_widget(widget, snapshot, GDK_PAINTABLE(icon), width, height);
	gtk_snapshot_restore(snapshot);
	g_object_unref(icon);
}
