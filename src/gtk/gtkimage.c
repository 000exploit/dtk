/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK GtkImage — paintable display widget.
 *
 * Displays a GdkPaintable scaled with aspect-ratio-preserving "contain"
 * layout inside the padded allocation. Named icons and GIcon storage are
 * resolved through the GtkIconTheme of the widget's display and rendered
 * through GtkIconPaintable (native SVG/PNG); symbolic icons use the widget's
 * CSS foreground color and the theme status colors. Icons are re-resolved
 * when the icon theme changes or the effective CSS icon size changes.
 */
#include "gtk-private.h"
#include "gtk-icon-private.h"
#include "svg-private.h"

#include <math.h>
#include <string.h>

struct _GtkImage {
	GtkWidget parent_instance;
};

typedef struct {
	GdkPaintable *paintable;
	char *icon_name;
	GIcon *gicon;
	int pixel_size;
	GtkIconSize icon_size;
	GtkImageType storage_type;
	int resolved_px;
	GtkIconTheme *theme; /* owned reference while connected */
	gulong theme_changed_id;
} GtkImagePrivate;

G_DEFINE_FINAL_TYPE_WITH_PRIVATE(GtkImage, gtk_image, GTK_TYPE_WIDGET)

static GParamSpec *image_props[7];

enum {
	IPROP_0 = 0,
	IPROP_PAINTABLE,
	IPROP_ICON_NAME,
	IPROP_GICON,
	IPROP_PIXEL_SIZE,
	IPROP_ICON_SIZE,
	IPROP_STORAGE_TYPE,
	N_IMAGE_PROPS
};

static GtkImagePrivate *image_priv(GtkImage *self)
{
	return g_type_instance_get_private((GTypeInstance *)self, GTK_TYPE_IMAGE);
}

static int image_icon_px(GtkImage *self)
{
	GtkImagePrivate *priv = image_priv(self);
	if (priv->pixel_size > 0)
		return priv->pixel_size;
	const DtkCssStyle *css = dtk_widget_get_css_style(GTK_WIDGET(self));
	int px = css && css->icon_size > 0 ? css->icon_size : 16;
	return px > 0 ? px : 16;
}

static void image_theme_changed(GtkIconTheme *theme, gpointer data);

static GtkIconTheme *image_get_theme(GtkImage *self)
{
	GtkImagePrivate *priv = image_priv(self);
	GtkWidget *widget = GTK_WIDGET(self);
	GdkDisplay *display = gtk_widget_get_display(widget);
	GtkIconTheme *theme = display ? gtk_icon_theme_get_for_display(display) : NULL;
	if (!theme)
		return NULL;
	if (priv->theme != theme) {
		if (priv->theme) {
			if (priv->theme_changed_id)
				g_signal_handler_disconnect(priv->theme, priv->theme_changed_id);
			g_object_unref(priv->theme);
		}
		priv->theme = g_object_ref(theme);
		priv->theme_changed_id = g_signal_connect(priv->theme, "changed",
							  G_CALLBACK(image_theme_changed), self);
	}
	return priv->theme;
}

static void image_resolve_current(GtkImage *self)
{
	GtkImagePrivate *priv = image_priv(self);
	if (priv->storage_type != GTK_IMAGE_ICON_NAME &&
	    priv->storage_type != GTK_IMAGE_GICON)
		return;
	int px = image_icon_px(self);
	int scale = gtk_widget_get_scale_factor(GTK_WIDGET(self));
	if (scale < 1)
		scale = 1;
	GtkTextDirection dir = gtk_widget_get_direction(GTK_WIDGET(self));
	if (dir != GTK_TEXT_DIR_LTR && dir != GTK_TEXT_DIR_RTL)
		dir = GTK_TEXT_DIR_LTR;
	GtkIconTheme *theme = image_get_theme(self);
	GtkIconPaintable *icon = NULL;
	if (theme) {
		if (priv->storage_type == GTK_IMAGE_ICON_NAME && priv->icon_name) {
			icon = gtk_icon_theme_lookup_icon(theme, priv->icon_name, NULL, px,
							  scale, dir, GTK_ICON_LOOKUP_NONE);
		} else if (priv->storage_type == GTK_IMAGE_GICON && priv->gicon) {
			icon = gtk_icon_theme_lookup_by_gicon(theme, priv->gicon, px, scale,
							      dir, GTK_ICON_LOOKUP_NONE);
		}
	} else {
		GtkIconTheme *tmp = gtk_icon_theme_new();
		if (priv->storage_type == GTK_IMAGE_ICON_NAME && priv->icon_name)
			icon = gtk_icon_theme_lookup_icon(tmp, priv->icon_name, NULL, px,
							  scale, dir, GTK_ICON_LOOKUP_NONE);
		else if (priv->gicon)
			icon = gtk_icon_theme_lookup_by_gicon(tmp, priv->gicon, px, scale, dir,
							      GTK_ICON_LOOKUP_NONE);
		g_object_unref(tmp);
	}
	if (!icon)
		icon = _dtk_icon_paintable_new_builtin_missing(px, scale);
	g_clear_object(&priv->paintable);
	priv->paintable = GDK_PAINTABLE(icon);
	priv->resolved_px = px;
}

static void image_theme_changed(GtkIconTheme *theme, gpointer data)
{
	(void)theme;
	GtkImage *self = GTK_IMAGE(data);
	GtkImagePrivate *priv = image_priv(self);
	if (priv->storage_type != GTK_IMAGE_ICON_NAME &&
	    priv->storage_type != GTK_IMAGE_GICON)
		return;
	image_resolve_current(self);
	g_object_notify_by_pspec(G_OBJECT(self), image_props[IPROP_PAINTABLE]);
	gtk_widget_queue_resize(GTK_WIDGET(self));
	gtk_widget_queue_draw(GTK_WIDGET(self));
}

static void image_sync_size(GtkImage *self)
{
	GtkImagePrivate *priv = image_priv(self);
	if (priv->storage_type != GTK_IMAGE_ICON_NAME &&
	    priv->storage_type != GTK_IMAGE_GICON)
		return;
	if (priv->resolved_px == image_icon_px(self))
		return;
	image_resolve_current(self);
	g_object_notify_by_pspec(G_OBJECT(self), image_props[IPROP_PAINTABLE]);
}

static void image_update_icon(GtkImage *self)
{
	image_resolve_current(self);
	g_object_notify_by_pspec(G_OBJECT(self), image_props[IPROP_PAINTABLE]);
	gtk_widget_queue_resize(GTK_WIDGET(self));
	gtk_widget_queue_draw(GTK_WIDGET(self));
}

static void image_set_paintable_internal(GtkImage *self, GdkPaintable *paintable,
					 GtkImageType storage, const char *icon_name)
{
	GtkImagePrivate *priv = image_priv(self);
	if (priv->paintable != paintable) {
		g_clear_object(&priv->paintable);
		if (paintable)
			priv->paintable = g_object_ref(paintable);
	}
	g_clear_object(&priv->gicon);
	g_free(priv->icon_name);
	priv->icon_name = icon_name ? g_strdup(icon_name) : NULL;
	priv->storage_type = storage;
	g_object_notify_by_pspec(G_OBJECT(self), image_props[IPROP_PAINTABLE]);
	g_object_notify_by_pspec(G_OBJECT(self), image_props[IPROP_ICON_NAME]);
	g_object_notify_by_pspec(G_OBJECT(self), image_props[IPROP_GICON]);
	g_object_notify_by_pspec(G_OBJECT(self), image_props[IPROP_STORAGE_TYPE]);
	gtk_widget_queue_resize(GTK_WIDGET(self));
	gtk_widget_queue_draw(GTK_WIDGET(self));
}

static void gtk_image_measure(GtkWidget *widget, GtkOrientation orientation, int for_size,
			      int *minimum, int *natural, int *minimum_baseline,
			      int *natural_baseline)
{
	(void)for_size;
	GtkImage *self = GTK_IMAGE(widget);
	GtkImagePrivate *priv = image_priv(self);
	if (priv->storage_type == GTK_IMAGE_ICON_NAME ||
	    priv->storage_type == GTK_IMAGE_GICON)
		image_sync_size(self);
	int base_w = 0, base_h = 0;
	switch (priv->storage_type) {
	case GTK_IMAGE_EMPTY:
		base_w = base_h = 0;
		break;
	case GTK_IMAGE_ICON_NAME:
	case GTK_IMAGE_GICON: {
		int px = image_icon_px(self);
		base_w = base_h = px;
		break;
	}
	case GTK_IMAGE_PAINTABLE:
	default:
		if (priv->paintable) {
			int iw = gdk_paintable_get_intrinsic_width(priv->paintable);
			int ih = gdk_paintable_get_intrinsic_height(priv->paintable);
			if (priv->pixel_size > 0) {
				base_w = base_h = priv->pixel_size;
			} else {
				base_w = iw > 0 ? iw : 16;
				base_h = ih > 0 ? ih : 16;
			}
		}
		break;
	}
	int size = orientation == GTK_ORIENTATION_HORIZONTAL ? base_w : base_h;
	const DtkCssStyle *css = dtk_widget_get_css_style(widget);
	int pad, floor_size;
	if (orientation == GTK_ORIENTATION_HORIZONTAL) {
		pad = css->padding_left + css->padding_right;
		floor_size = css->min_width;
	} else {
		pad = css->padding_top + css->padding_bottom;
		floor_size = css->min_height;
	}
	int min = size + pad;
	if (min < floor_size)
		min = floor_size;
	if (minimum)
		*minimum = min;
	if (natural)
		*natural = min;
	if (minimum_baseline)
		*minimum_baseline = -1;
	if (natural_baseline)
		*natural_baseline = -1;
}

static void gtk_image_snapshot(GtkWidget *widget, GtkSnapshot *snapshot)
{
	GtkImage *self = GTK_IMAGE(widget);
	GtkImagePrivate *priv = image_priv(self);
	dtk_widget_paint_background(widget, snapshot, 0.0f);
	if (priv->storage_type == GTK_IMAGE_ICON_NAME ||
	    priv->storage_type == GTK_IMAGE_GICON)
		image_sync_size(self);
	if (!priv->paintable)
		return;
	const DtkCssStyle *css = dtk_widget_get_css_style(widget);
	int w = gtk_widget_get_width(widget);
	int h = gtk_widget_get_height(widget);
	int inner_w = w - css->padding_left - css->padding_right;
	int inner_h = h - css->padding_top - css->padding_bottom;
	if (inner_w <= 0 || inner_h <= 0)
		return;
	double draw_w, draw_h;
	if (priv->storage_type == GTK_IMAGE_ICON_NAME ||
	    priv->storage_type == GTK_IMAGE_GICON) {
		int px = image_icon_px(self);
		int side = inner_w < inner_h ? inner_w : inner_h;
		if (px > 0 && px < side)
			side = px;
		if (side < 1)
			side = 1;
		draw_w = side;
		draw_h = side;
	} else {
		double ratio = gdk_paintable_get_intrinsic_aspect_ratio(priv->paintable);
		if (ratio <= 0.0) {
			draw_w = inner_w;
			draw_h = inner_h;
		} else {
			double box_ratio = (double)inner_w / (double)inner_h;
			if (ratio > box_ratio) {
				draw_w = inner_w;
				draw_h = (double)inner_w / ratio;
			} else {
				draw_h = inner_h;
				draw_w = (double)inner_h * ratio;
			}
		}
	}
	int draw_w_i = (int)ceil(draw_w);
	int draw_h_i = (int)ceil(draw_h);
	if (draw_w_i < 1)
		draw_w_i = 1;
	if (draw_h_i < 1)
		draw_h_i = 1;
	int x = css->padding_left + (inner_w - draw_w_i) / 2;
	int y = css->padding_top + (inner_h - draw_h_i) / 2;
	graphene_rect_t clip = GRAPHENE_RECT_INIT((float)css->padding_left,
						  (float)css->padding_top, (float)inner_w,
						  (float)inner_h);
	gtk_snapshot_push_clip(snapshot, &clip);
	gtk_snapshot_save(snapshot);
	gtk_snapshot_translate(snapshot, &GRAPHENE_POINT_INIT((float)x, (float)y));
	dtk_icon_snapshot_widget(widget, snapshot, priv->paintable, (double)draw_w_i,
				 (double)draw_h_i);
	gtk_snapshot_restore(snapshot);
	gtk_snapshot_pop(snapshot);
}

static void gtk_image_set_property(GObject *object, guint prop_id, const GValue *value,
				   GParamSpec *pspec)
{
	GtkImage *self = GTK_IMAGE(object);
	switch (prop_id) {
	case IPROP_PAINTABLE:
		gtk_image_set_from_paintable(self, g_value_get_object(value));
		break;
	case IPROP_ICON_NAME:
		gtk_image_set_from_icon_name(self, g_value_get_string(value));
		break;
	case IPROP_GICON:
		gtk_image_set_from_gicon(self, g_value_get_object(value));
		break;
	case IPROP_PIXEL_SIZE:
		gtk_image_set_pixel_size(self, g_value_get_int(value));
		break;
	case IPROP_ICON_SIZE:
		gtk_image_set_icon_size(self, (GtkIconSize)g_value_get_int(value));
		break;
	default:
		G_OBJECT_CLASS(gtk_image_parent_class)->set_property(object, prop_id, value, pspec);
		break;
	}
}

static void gtk_image_get_property(GObject *object, guint prop_id, GValue *value,
				   GParamSpec *pspec)
{
	GtkImage *self = GTK_IMAGE(object);
	GtkImagePrivate *priv = image_priv(self);
	switch (prop_id) {
	case IPROP_PAINTABLE:
		if (priv->storage_type == GTK_IMAGE_ICON_NAME ||
		    priv->storage_type == GTK_IMAGE_GICON)
			image_sync_size(self);
		g_value_set_object(value, priv->paintable);
		break;
	case IPROP_ICON_NAME:
		g_value_set_string(value, priv->icon_name);
		break;
	case IPROP_GICON:
		g_value_set_object(value,
				   priv->storage_type == GTK_IMAGE_GICON ? priv->gicon : NULL);
		break;
	case IPROP_PIXEL_SIZE:
		g_value_set_int(value, priv->pixel_size);
		break;
	case IPROP_ICON_SIZE:
		g_value_set_int(value, (int)priv->icon_size);
		break;
	case IPROP_STORAGE_TYPE:
		g_value_set_int(value, (int)priv->storage_type);
		break;
	default:
		G_OBJECT_CLASS(gtk_image_parent_class)->get_property(object, prop_id, value, pspec);
		break;
	}
}

static void gtk_image_finalize(GObject *object)
{
	GtkImagePrivate *priv = image_priv(GTK_IMAGE(object));
	if (priv->theme) {
		if (priv->theme_changed_id)
			g_signal_handler_disconnect(priv->theme, priv->theme_changed_id);
		priv->theme_changed_id = 0;
		g_clear_object(&priv->theme);
	}
	g_clear_object(&priv->paintable);
	g_clear_object(&priv->gicon);
	g_free(priv->icon_name);
	priv->icon_name = NULL;
	G_OBJECT_CLASS(gtk_image_parent_class)->finalize(object);
}

static void gtk_image_class_init(GtkImageClass *klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS(klass);
	GtkWidgetClass *widget_class = GTK_WIDGET_CLASS(klass);
	object_class->set_property = gtk_image_set_property;
	object_class->get_property = gtk_image_get_property;
	object_class->finalize = gtk_image_finalize;
	widget_class->measure = gtk_image_measure;
	widget_class->snapshot = gtk_image_snapshot;
	gtk_widget_class_set_css_name(widget_class, "image");

	image_props[IPROP_PAINTABLE] =
		g_param_spec_object("paintable", "Paintable", "The displayed paintable",
				    GDK_TYPE_PAINTABLE, G_PARAM_READWRITE);
	image_props[IPROP_ICON_NAME] =
		g_param_spec_string("icon-name", "Icon name", "The icon name", NULL,
				    G_PARAM_READWRITE);
	image_props[IPROP_GICON] =
		g_param_spec_object("gicon", "GIcon", "The GIcon being displayed", G_TYPE_ICON,
				    G_PARAM_READWRITE);
	image_props[IPROP_PIXEL_SIZE] =
		g_param_spec_int("pixel-size", "Pixel size", "The pixel size", -1, G_MAXINT, -1,
				 G_PARAM_READWRITE);
	image_props[IPROP_ICON_SIZE] =
		g_param_spec_int("icon-size", "Icon size", "The icon size",
				 GTK_ICON_SIZE_INHERIT, GTK_ICON_SIZE_LARGE, GTK_ICON_SIZE_INHERIT,
				 G_PARAM_READWRITE);
	image_props[IPROP_STORAGE_TYPE] =
		g_param_spec_int("storage-type", "Storage type", "The image storage type",
				 GTK_IMAGE_EMPTY, GTK_IMAGE_PAINTABLE, GTK_IMAGE_EMPTY,
				 G_PARAM_READABLE);
	g_object_class_install_properties(object_class, N_IMAGE_PROPS, image_props);
}

static void gtk_image_init(GtkImage *self)
{
	GtkImagePrivate *priv = image_priv(self);
	priv->paintable = NULL;
	priv->icon_name = NULL;
	priv->gicon = NULL;
	priv->pixel_size = -1;
	priv->icon_size = GTK_ICON_SIZE_INHERIT;
	priv->storage_type = GTK_IMAGE_EMPTY;
	priv->resolved_px = 0;
	priv->theme = NULL;
	priv->theme_changed_id = 0;
}

GtkWidget *gtk_image_new(void)
{
	return g_object_new(GTK_TYPE_IMAGE, NULL);
}

GtkWidget *gtk_image_new_from_file(const char *filename)
{
	GtkWidget *widget = gtk_image_new();
	gtk_image_set_from_file(GTK_IMAGE(widget), filename);
	return widget;
}

GtkWidget *gtk_image_new_from_paintable(GdkPaintable *paintable)
{
	GtkWidget *widget = gtk_image_new();
	gtk_image_set_from_paintable(GTK_IMAGE(widget), paintable);
	return widget;
}

GtkWidget *gtk_image_new_from_icon_name(const char *icon_name)
{
	GtkWidget *widget = gtk_image_new();
	gtk_image_set_from_icon_name(GTK_IMAGE(widget), icon_name);
	return widget;
}

GtkWidget *gtk_image_new_from_gicon(GIcon *icon)
{
	GtkWidget *widget = gtk_image_new();
	gtk_image_set_from_gicon(GTK_IMAGE(widget), icon);
	return widget;
}

GtkWidget *gtk_image_new_from_resource(const char *resource_path)
{
	GtkWidget *widget = gtk_image_new();
	gtk_image_set_from_resource(GTK_IMAGE(widget), resource_path);
	return widget;
}

void gtk_image_clear(GtkImage *image)
{
	g_return_if_fail(GTK_IS_IMAGE(image));
	GtkImagePrivate *priv = image_priv(image);
	g_clear_object(&priv->paintable);
	g_clear_object(&priv->gicon);
	g_free(priv->icon_name);
	priv->icon_name = NULL;
	priv->storage_type = GTK_IMAGE_EMPTY;
	priv->resolved_px = 0;
	g_object_notify_by_pspec(G_OBJECT(image), image_props[IPROP_PAINTABLE]);
	g_object_notify_by_pspec(G_OBJECT(image), image_props[IPROP_ICON_NAME]);
	g_object_notify_by_pspec(G_OBJECT(image), image_props[IPROP_GICON]);
	g_object_notify_by_pspec(G_OBJECT(image), image_props[IPROP_STORAGE_TYPE]);
	gtk_widget_queue_resize(GTK_WIDGET(image));
	gtk_widget_queue_draw(GTK_WIDGET(image));
}

static GdkPaintable *image_load_encoded(const char *path, gboolean is_resource)
{
	GBytes *bytes = NULL;
	GError *error = NULL;
	if (is_resource) {
		bytes = g_resources_lookup_data(path, 0, &error);
	} else {
		char *contents = NULL;
		gsize len = 0;
		if (g_file_get_contents(path, &contents, &len, &error))
			bytes = g_bytes_new_take(contents, len);
	}
	if (!bytes) {
		g_clear_error(&error);
		return NULL;
	}
	GdkPaintable *paintable = NULL;
	if (g_str_has_suffix(path, ".svg")) {
		GtkSvg *svg = gtk_svg_new_from_bytes(bytes);
		if (svg && dtk_svg_get_document(svg))
			paintable = GDK_PAINTABLE(svg);
		else if (svg)
			g_object_unref(svg);
	} else {
		GdkTexture *texture = gdk_texture_new_from_bytes(bytes, &error);
		if (texture)
			paintable = GDK_PAINTABLE(texture);
	}
	g_clear_error(&error);
	g_bytes_unref(bytes);
	return paintable;
}

void gtk_image_set_from_file(GtkImage *image, const char *filename)
{
	g_return_if_fail(GTK_IS_IMAGE(image));
	if (!filename) {
		gtk_image_clear(image);
		return;
	}
	GdkPaintable *paintable = NULL;
	if (g_str_has_suffix(filename, ".svg")) {
		paintable = image_load_encoded(filename, FALSE);
	} else {
		GError *error = NULL;
		GdkTexture *texture = gdk_texture_new_from_filename(filename, &error);
		g_clear_error(&error);
		if (texture)
			paintable = GDK_PAINTABLE(texture);
	}
	if (!paintable) {
		gtk_image_clear(image);
		return;
	}
	GtkImagePrivate *priv = image_priv(image);
	if (priv->paintable == paintable) {
		g_object_unref(paintable);
		return;
	}
	image_set_paintable_internal(image, paintable, GTK_IMAGE_PAINTABLE, NULL);
	g_object_unref(paintable);
}

void gtk_image_set_from_resource(GtkImage *image, const char *resource_path)
{
	g_return_if_fail(GTK_IS_IMAGE(image));
	if (!resource_path || !*resource_path) {
		gtk_image_clear(image);
		return;
	}
	GdkPaintable *paintable = image_load_encoded(resource_path, TRUE);
	if (!paintable) {
		gtk_image_clear(image);
		return;
	}
	GtkImagePrivate *priv = image_priv(image);
	if (priv->paintable == paintable) {
		g_object_unref(paintable);
		return;
	}
	image_set_paintable_internal(image, paintable, GTK_IMAGE_PAINTABLE, NULL);
	g_object_unref(paintable);
}

void gtk_image_set_from_paintable(GtkImage *image, GdkPaintable *paintable)
{
	g_return_if_fail(GTK_IS_IMAGE(image));
	if (!paintable) {
		gtk_image_clear(image);
		return;
	}
	g_return_if_fail(GDK_IS_PAINTABLE(paintable));
	GtkImagePrivate *priv = image_priv(image);
	if (priv->storage_type == GTK_IMAGE_PAINTABLE && priv->paintable == paintable)
		return;
	image_set_paintable_internal(image, paintable, GTK_IMAGE_PAINTABLE, NULL);
}

void gtk_image_set_from_icon_name(GtkImage *image, const char *icon_name)
{
	g_return_if_fail(GTK_IS_IMAGE(image));
	if (!icon_name || !*icon_name) {
		gtk_image_clear(image);
		return;
	}
	GtkImagePrivate *priv = image_priv(image);
	if (priv->storage_type == GTK_IMAGE_ICON_NAME &&
	    g_strcmp0(priv->icon_name, icon_name) == 0 &&
	    priv->resolved_px == image_icon_px(image))
		return;
	image_set_paintable_internal(image, NULL, GTK_IMAGE_ICON_NAME, icon_name);
	image_update_icon(image);
}

void gtk_image_set_from_gicon(GtkImage *image, GIcon *icon)
{
	g_return_if_fail(GTK_IS_IMAGE(image));
	if (!icon) {
		gtk_image_clear(image);
		return;
	}
	GtkImagePrivate *priv = image_priv(image);
	if (priv->storage_type == GTK_IMAGE_GICON && priv->gicon == icon)
		return;
	image_set_paintable_internal(image, NULL, GTK_IMAGE_GICON, NULL);
	priv->gicon = g_object_ref(icon);
	image_update_icon(image);
}

void gtk_image_set_pixel_size(GtkImage *image, int pixel_size)
{
	g_return_if_fail(GTK_IS_IMAGE(image));
	if (pixel_size < -1)
		pixel_size = -1;
	GtkImagePrivate *priv = image_priv(image);
	if (priv->pixel_size == pixel_size)
		return;
	priv->pixel_size = pixel_size;
	if (priv->storage_type == GTK_IMAGE_ICON_NAME ||
	    priv->storage_type == GTK_IMAGE_GICON)
		image_update_icon(image);
	g_object_notify_by_pspec(G_OBJECT(image), image_props[IPROP_PIXEL_SIZE]);
	gtk_widget_queue_resize(GTK_WIDGET(image));
	gtk_widget_queue_draw(GTK_WIDGET(image));
}

int gtk_image_get_pixel_size(GtkImage *image)
{
	g_return_val_if_fail(GTK_IS_IMAGE(image), -1);
	return image_priv(image)->pixel_size;
}

void gtk_image_set_icon_size(GtkImage *image, GtkIconSize icon_size)
{
	g_return_if_fail(GTK_IS_IMAGE(image));
	if (icon_size < GTK_ICON_SIZE_INHERIT || icon_size > GTK_ICON_SIZE_LARGE)
		icon_size = GTK_ICON_SIZE_INHERIT;
	GtkImagePrivate *priv = image_priv(image);
	if (priv->icon_size == icon_size)
		return;
	priv->icon_size = icon_size;
	GtkWidget *widget = GTK_WIDGET(image);
	gtk_widget_remove_css_class(widget, "normal-icons");
	gtk_widget_remove_css_class(widget, "large-icons");
	if (icon_size == GTK_ICON_SIZE_NORMAL)
		gtk_widget_add_css_class(widget, "normal-icons");
	else if (icon_size == GTK_ICON_SIZE_LARGE)
		gtk_widget_add_css_class(widget, "large-icons");
	if (priv->storage_type == GTK_IMAGE_ICON_NAME ||
	    priv->storage_type == GTK_IMAGE_GICON)
		image_update_icon(image);
	g_object_notify_by_pspec(G_OBJECT(image), image_props[IPROP_ICON_SIZE]);
	gtk_widget_queue_resize(widget);
	gtk_widget_queue_draw(widget);
}

GtkIconSize gtk_image_get_icon_size(GtkImage *image)
{
	g_return_val_if_fail(GTK_IS_IMAGE(image), GTK_ICON_SIZE_INHERIT);
	return image_priv(image)->icon_size;
}

GtkImageType gtk_image_get_storage_type(GtkImage *image)
{
	g_return_val_if_fail(GTK_IS_IMAGE(image), GTK_IMAGE_EMPTY);
	return image_priv(image)->storage_type;
}

GdkPaintable *gtk_image_get_paintable(GtkImage *image)
{
	g_return_val_if_fail(GTK_IS_IMAGE(image), NULL);
	GtkImagePrivate *priv = image_priv(image);
	if (priv->storage_type == GTK_IMAGE_ICON_NAME ||
	    priv->storage_type == GTK_IMAGE_GICON)
		image_sync_size(image);
	return priv->paintable;
}

const char *gtk_image_get_icon_name(GtkImage *image)
{
	g_return_val_if_fail(GTK_IS_IMAGE(image), NULL);
	return image_priv(image)->icon_name;
}

GIcon *gtk_image_get_gicon(GtkImage *image)
{
	g_return_val_if_fail(GTK_IS_IMAGE(image), NULL);
	GtkImagePrivate *priv = image_priv(image);
	return priv->storage_type == GTK_IMAGE_GICON ? priv->gicon : NULL;
}
