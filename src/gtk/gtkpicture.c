/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK GtkPicture — paintable display widget with content-fit modes.
 */
#include "gtk-private.h"

#include <gtk/gtkpicture.h>

#include <math.h>
#include <string.h>

struct _GtkPicture {
	GtkWidget parent_instance;
};

typedef struct {
	GdkPaintable *paintable; /* owned */
	GFile *file;             /* owned */
	guint8 content_fit;
	gboolean can_shrink;
	gboolean isolate_contents;
	char *alternative_text;
} GtkPicturePrivate;

G_DEFINE_FINAL_TYPE_WITH_PRIVATE(GtkPicture, gtk_picture, GTK_TYPE_WIDGET)

typedef enum {
	PROP_PIC_0 = 3100,
	PROP_PIC_PAINTABLE,
	PROP_PIC_FILE,
	PROP_PIC_KEEP_ASPECT,
	PROP_PIC_CAN_SHRINK,
	PROP_PIC_CONTENT_FIT,
	PROP_PIC_ISOLATE,
	PROP_PIC_ALT_TEXT,
	N_PIC_PROPS
} PictureProp;

static GParamSpec *pic_props[N_PIC_PROPS];

static GtkPicturePrivate *pic_priv(GtkPicture *self)
{
	return g_type_instance_get_private((GTypeInstance *)self, GTK_TYPE_PICTURE);
}

static void pic_set_paintable_internal(GtkPicture *self, GdkPaintable *paintable, GFile *file,
				       gboolean clear_file)
{
	GtkPicturePrivate *priv = pic_priv(self);
	gboolean changed = FALSE;
	if (priv->paintable != paintable) {
		if (priv->paintable)
			g_object_unref(priv->paintable);
		priv->paintable = paintable ? g_object_ref(paintable) : NULL;
		changed = TRUE;
	}
	if (clear_file && priv->file) {
		g_object_unref(priv->file);
		priv->file = NULL;
		changed = TRUE;
	}
	if (file) {
		if (priv->file != file) {
			if (priv->file)
				g_object_unref(priv->file);
			priv->file = g_object_ref(file);
			changed = TRUE;
		}
	}
	if (changed) {
		g_object_notify_by_pspec(G_OBJECT(self), pic_props[PROP_PIC_PAINTABLE]);
		g_object_notify_by_pspec(G_OBJECT(self), pic_props[PROP_PIC_FILE]);
		gtk_widget_queue_resize(GTK_WIDGET(self));
		gtk_widget_queue_draw(GTK_WIDGET(self));
	}
}

static void pic_load_file(GtkPicture *self, GFile *file)
{
	if (!file) {
		pic_set_paintable_internal(self, NULL, NULL, TRUE);
		return;
	}
	GError *error = NULL;
	GdkTexture *texture = gdk_texture_new_from_file(file, &error);
	if (error)
		g_clear_error(&error);
	pic_set_paintable_internal(self, texture ? GDK_PAINTABLE(texture) : NULL, file, FALSE);
	if (texture)
		g_object_unref(texture);
}

static void gtk_picture_set_property(GObject *object, guint prop_id, const GValue *value,
				     GParamSpec *pspec)
{
	GtkPicture *self = GTK_PICTURE(object);
	(void)pspec;
	switch (prop_id) {
	case PROP_PIC_PAINTABLE:
		gtk_picture_set_paintable(self, g_value_get_object(value));
		break;
	case PROP_PIC_FILE:
		gtk_picture_set_file(self, g_value_get_object(value));
		break;
	case PROP_PIC_KEEP_ASPECT:
		gtk_picture_set_keep_aspect_ratio(self, g_value_get_boolean(value));
		break;
	case PROP_PIC_CAN_SHRINK:
		gtk_picture_set_can_shrink(self, g_value_get_boolean(value));
		break;
	case PROP_PIC_CONTENT_FIT:
		gtk_picture_set_content_fit(self, (GtkContentFit)g_value_get_int(value));
		break;
	case PROP_PIC_ISOLATE:
		gtk_picture_set_isolate_contents(self, g_value_get_boolean(value));
		break;
	case PROP_PIC_ALT_TEXT:
		gtk_picture_set_alternative_text(self, g_value_get_string(value));
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
		break;
	}
}

static void gtk_picture_get_property(GObject *object, guint prop_id, GValue *value,
				     GParamSpec *pspec)
{
	GtkPicture *self = GTK_PICTURE(object);
	GtkPicturePrivate *priv = pic_priv(self);
	(void)pspec;
	switch (prop_id) {
	case PROP_PIC_PAINTABLE:
		g_value_set_object(value, priv->paintable);
		break;
	case PROP_PIC_FILE:
		g_value_set_object(value, priv->file);
		break;
	case PROP_PIC_KEEP_ASPECT:
		g_value_set_boolean(value, gtk_picture_get_keep_aspect_ratio(self));
		break;
	case PROP_PIC_CAN_SHRINK:
		g_value_set_boolean(value, priv->can_shrink);
		break;
	case PROP_PIC_CONTENT_FIT:
		g_value_set_int(value, (int)priv->content_fit);
		break;
	case PROP_PIC_ISOLATE:
		g_value_set_boolean(value, priv->isolate_contents);
		break;
	case PROP_PIC_ALT_TEXT:
		g_value_set_string(value, priv->alternative_text);
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
		break;
	}
}

static void gtk_picture_measure(GtkWidget *widget, GtkOrientation orientation, int for_size,
				int *minimum, int *natural, int *minimum_baseline,
				int *natural_baseline)
{
	GtkPicture *self = GTK_PICTURE(widget);
	GtkPicturePrivate *priv = pic_priv(self);
	const DtkCssStyle *style = dtk_widget_get_css_style(widget);
	int pl = style ? style->padding_left : 0;
	int pr = style ? style->padding_right : 0;
	int pt = style ? style->padding_top : 0;
	int pb = style ? style->padding_bottom : 0;
	int iw = 0, ih = 0;
	if (priv->paintable) {
		iw = gdk_paintable_get_intrinsic_width(priv->paintable);
		ih = gdk_paintable_get_intrinsic_height(priv->paintable);
	}
	if (orientation == GTK_ORIENTATION_HORIZONTAL) {
		int nat = iw > 0 ? iw : 0;
		int min = priv->can_shrink ? 0 : nat;
		nat += pl + pr;
		min += pl + pr;
		if (style && style->min_width > 0 && min < style->min_width)
			min = style->min_width;
		if (nat < min)
			nat = min;
		*minimum = min;
		*natural = nat;
	} else {
		int nat_h = ih > 0 ? ih : 0;
		if (for_size >= 0 && priv->paintable) {
			int inner_w = for_size - pl - pr;
			double ratio = gdk_paintable_get_intrinsic_aspect_ratio(priv->paintable);
			if (inner_w > 0 && ratio > 0.0 &&
			    priv->content_fit != GTK_CONTENT_FIT_FILL)
				nat_h = (int)ceil((double)inner_w / ratio);
		}
		int min_h = priv->can_shrink ? 0 : nat_h;
		nat_h += pt + pb;
		min_h += pt + pb;
		if (style && style->min_height > 0 && min_h < style->min_height)
			min_h = style->min_height;
		if (nat_h < min_h)
			nat_h = min_h;
		*minimum = min_h;
		*natural = nat_h;
	}
	if (minimum_baseline)
		*minimum_baseline = -1;
	if (natural_baseline)
		*natural_baseline = -1;
}

static void gtk_picture_snapshot(GtkWidget *widget, GtkSnapshot *snapshot)
{
	GtkPicture *self = GTK_PICTURE(widget);
	GtkPicturePrivate *priv = pic_priv(self);
	dtk_widget_paint_background(widget, snapshot, 0.0f);
	if (!priv->paintable)
		return;
	const DtkCssStyle *css = dtk_widget_get_css_style(widget);
	int w = gtk_widget_get_width(widget);
	int h = gtk_widget_get_height(widget);
	int pl = css ? css->padding_left : 0;
	int pr = css ? css->padding_right : 0;
	int pt = css ? css->padding_top : 0;
	int pb = css ? css->padding_bottom : 0;
	int inner_w = w - pl - pr;
	int inner_h = h - pt - pb;
	if (inner_w <= 0 || inner_h <= 0)
		return;
	int iw = gdk_paintable_get_intrinsic_width(priv->paintable);
	int ih = gdk_paintable_get_intrinsic_height(priv->paintable);
	double ratio = gdk_paintable_get_intrinsic_aspect_ratio(priv->paintable);
	if (ratio <= 0.0 && iw > 0 && ih > 0)
		ratio = (double)iw / (double)ih;
	double draw_w = (double)inner_w;
	double draw_h = (double)inner_h;
	switch (priv->content_fit) {
	case GTK_CONTENT_FIT_FILL:
		break;
	case GTK_CONTENT_FIT_CONTAIN:
		if (ratio > 0.0) {
			double box_ratio = (double)inner_w / (double)inner_h;
			if (ratio > box_ratio) {
				draw_w = (double)inner_w;
				draw_h = (double)inner_w / ratio;
			} else {
				draw_h = (double)inner_h;
				draw_w = (double)inner_h * ratio;
			}
		}
		break;
	case GTK_CONTENT_FIT_COVER:
		if (ratio > 0.0) {
			double box_ratio = (double)inner_w / (double)inner_h;
			if (ratio > box_ratio) {
				draw_h = (double)inner_h;
				draw_w = (double)inner_h * ratio;
			} else {
				draw_w = (double)inner_w;
				draw_h = (double)inner_w / ratio;
			}
		}
		break;
	case GTK_CONTENT_FIT_SCALE_DOWN:
		if (ratio > 0.0) {
			double box_ratio = (double)inner_w / (double)inner_h;
			if (ratio > box_ratio) {
				draw_w = (double)inner_w;
				draw_h = (double)inner_w / ratio;
			} else {
				draw_h = (double)inner_h;
				draw_w = (double)inner_h * ratio;
			}
			if (iw > 0 && ih > 0 && draw_w >= (double)iw && draw_h >= (double)ih) {
				draw_w = (double)iw;
				draw_h = (double)ih;
			}
		}
		break;
	default:
		break;
	}
	int draw_w_i = (int)ceil(draw_w);
	int draw_h_i = (int)ceil(draw_h);
	if (draw_w_i < 1)
		draw_w_i = 1;
	if (draw_h_i < 1)
		draw_h_i = 1;
	int x = pl + (inner_w - draw_w_i) / 2;
	int y = pt + (inner_h - draw_h_i) / 2;
	graphene_rect_t clip = GRAPHENE_RECT_INIT((float)pl, (float)pt, (float)inner_w,
						  (float)inner_h);
	gtk_snapshot_push_clip(snapshot, &clip);
	gtk_snapshot_save(snapshot);
	gtk_snapshot_translate(snapshot, &GRAPHENE_POINT_INIT((float)x, (float)y));
	gdk_paintable_snapshot(priv->paintable, snapshot, (double)draw_w_i, (double)draw_h_i);
	gtk_snapshot_restore(snapshot);
	gtk_snapshot_pop(snapshot);
}

static void gtk_picture_dispose(GObject *object)
{
	GtkPicturePrivate *priv = pic_priv(GTK_PICTURE(object));
	if (priv->paintable) {
		g_object_unref(priv->paintable);
		priv->paintable = NULL;
	}
	if (priv->file) {
		g_object_unref(priv->file);
		priv->file = NULL;
	}
	G_OBJECT_CLASS(gtk_picture_parent_class)->dispose(object);
}

static void gtk_picture_finalize(GObject *object)
{
	GtkPicturePrivate *priv = pic_priv(GTK_PICTURE(object));
	g_free(priv->alternative_text);
	priv->alternative_text = NULL;
	G_OBJECT_CLASS(gtk_picture_parent_class)->finalize(object);
}

static void gtk_picture_class_init(GtkPictureClass *klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS(klass);
	GtkWidgetClass *widget_class = GTK_WIDGET_CLASS(klass);
	object_class->set_property = gtk_picture_set_property;
	object_class->get_property = gtk_picture_get_property;
	object_class->dispose = gtk_picture_dispose;
	object_class->finalize = gtk_picture_finalize;
	widget_class->measure = gtk_picture_measure;
	widget_class->snapshot = gtk_picture_snapshot;
	gtk_widget_class_set_css_name(widget_class, "picture");

	pic_props[PROP_PIC_PAINTABLE] =
		g_param_spec_object("paintable", "Paintable", "The paintable", GDK_TYPE_PAINTABLE,
				    G_PARAM_READWRITE);
	pic_props[PROP_PIC_FILE] =
		g_param_spec_object("file", "File", "The file", G_TYPE_FILE, G_PARAM_READWRITE);
	pic_props[PROP_PIC_KEEP_ASPECT] =
		g_param_spec_boolean("keep-aspect-ratio", "Keep aspect ratio",
				     "Keep the aspect ratio", TRUE, G_PARAM_READWRITE);
	pic_props[PROP_PIC_CAN_SHRINK] =
		g_param_spec_boolean("can-shrink", "Can shrink", "Allow shrinking", FALSE,
				     G_PARAM_READWRITE);
	pic_props[PROP_PIC_CONTENT_FIT] =
		g_param_spec_int("content-fit", "Content fit", "Content fit mode", 0, 3,
				 GTK_CONTENT_FIT_CONTAIN, G_PARAM_READWRITE);
	pic_props[PROP_PIC_ISOLATE] =
		g_param_spec_boolean("isolate-contents", "Isolate contents",
				     "Isolate contents", FALSE, G_PARAM_READWRITE);
	pic_props[PROP_PIC_ALT_TEXT] =
		g_param_spec_string("alternative-text", "Alternative text", "Text alternative",
				    NULL, G_PARAM_READWRITE);
	g_object_class_install_properties(object_class, N_PIC_PROPS, pic_props);
}

static void gtk_picture_init(GtkPicture *self)
{
	GtkPicturePrivate *priv = pic_priv(self);
	priv->paintable = NULL;
	priv->file = NULL;
	priv->content_fit = GTK_CONTENT_FIT_CONTAIN;
	priv->can_shrink = TRUE;
	priv->isolate_contents = TRUE;
	priv->alternative_text = NULL;
}

GtkWidget *gtk_picture_new(void)
{
	return g_object_new(GTK_TYPE_PICTURE, NULL);
}

GtkWidget *gtk_picture_new_for_paintable(GdkPaintable *paintable)
{
	return g_object_new(GTK_TYPE_PICTURE, "paintable", paintable, NULL);
}

GtkWidget *gtk_picture_new_for_file(GFile *file)
{
	return g_object_new(GTK_TYPE_PICTURE, "file", file, NULL);
}

GtkWidget *gtk_picture_new_for_filename(const char *filename)
{
	GtkWidget *widget = g_object_new(GTK_TYPE_PICTURE, NULL);
	gtk_picture_set_filename(GTK_PICTURE(widget), filename);
	return widget;
}

GtkWidget *gtk_picture_new_for_resource(const char *resource_path)
{
	GtkWidget *widget = g_object_new(GTK_TYPE_PICTURE, NULL);
	gtk_picture_set_resource(GTK_PICTURE(widget), resource_path);
	return widget;
}

void gtk_picture_set_paintable(GtkPicture *self, GdkPaintable *paintable)
{
	g_return_if_fail(GTK_IS_PICTURE(self));
	pic_set_paintable_internal(self, paintable, NULL, TRUE);
}

GdkPaintable *gtk_picture_get_paintable(GtkPicture *self)
{
	g_return_val_if_fail(GTK_IS_PICTURE(self), NULL);
	return pic_priv(self)->paintable;
}

void gtk_picture_set_file(GtkPicture *self, GFile *file)
{
	g_return_if_fail(GTK_IS_PICTURE(self));
	pic_load_file(self, file);
}

GFile *gtk_picture_get_file(GtkPicture *self)
{
	g_return_val_if_fail(GTK_IS_PICTURE(self), NULL);
	return pic_priv(self)->file;
}

void gtk_picture_set_filename(GtkPicture *self, const char *filename)
{
	g_return_if_fail(GTK_IS_PICTURE(self));
	if (!filename) {
		pic_load_file(self, NULL);
		return;
	}
	GFile *file = g_file_new_for_path(filename);
	pic_load_file(self, file);
	g_object_unref(file);
}

void gtk_picture_set_resource(GtkPicture *self, const char *resource_path)
{
	g_return_if_fail(GTK_IS_PICTURE(self));
	if (!resource_path) {
		gtk_picture_set_paintable(self, NULL);
		return;
	}
	GError *error = NULL;
	GBytes *bytes = g_resources_lookup_data(resource_path, 0, &error);
	if (!bytes) {
		if (error)
			g_clear_error(&error);
		gtk_picture_set_paintable(self, NULL);
		return;
	}
	GdkTexture *texture = gdk_texture_new_from_bytes(bytes, &error);
	g_bytes_unref(bytes);
	if (error)
		g_clear_error(&error);
	gtk_picture_set_paintable(self, texture ? GDK_PAINTABLE(texture) : NULL);
	if (texture)
		g_object_unref(texture);
}

void gtk_picture_set_keep_aspect_ratio(GtkPicture *self, gboolean keep_aspect_ratio)
{
	g_return_if_fail(GTK_IS_PICTURE(self));
	GtkPicturePrivate *priv = pic_priv(self);
	if (keep_aspect_ratio) {
		if (priv->content_fit == GTK_CONTENT_FIT_FILL)
			gtk_picture_set_content_fit(self, GTK_CONTENT_FIT_CONTAIN);
	} else {
		gtk_picture_set_content_fit(self, GTK_CONTENT_FIT_FILL);
	}
	g_object_notify_by_pspec(G_OBJECT(self), pic_props[PROP_PIC_KEEP_ASPECT]);
}

gboolean gtk_picture_get_keep_aspect_ratio(GtkPicture *self)
{
	g_return_val_if_fail(GTK_IS_PICTURE(self), FALSE);
	return pic_priv(self)->content_fit != GTK_CONTENT_FIT_FILL;
}

void gtk_picture_set_can_shrink(GtkPicture *self, gboolean can_shrink)
{
	g_return_if_fail(GTK_IS_PICTURE(self));
	GtkPicturePrivate *priv = pic_priv(self);
	can_shrink = can_shrink != FALSE;
	if (priv->can_shrink == can_shrink)
		return;
	priv->can_shrink = can_shrink;
	g_object_notify_by_pspec(G_OBJECT(self), pic_props[PROP_PIC_CAN_SHRINK]);
	gtk_widget_queue_resize(GTK_WIDGET(self));
}

gboolean gtk_picture_get_can_shrink(GtkPicture *self)
{
	g_return_val_if_fail(GTK_IS_PICTURE(self), FALSE);
	return pic_priv(self)->can_shrink;
}

void gtk_picture_set_content_fit(GtkPicture *self, GtkContentFit content_fit)
{
	g_return_if_fail(GTK_IS_PICTURE(self));
	GtkPicturePrivate *priv = pic_priv(self);
	if ((guint8)content_fit > GTK_CONTENT_FIT_SCALE_DOWN)
		return;
	if (priv->content_fit == (guint8)content_fit)
		return;
	priv->content_fit = (guint8)content_fit;
	g_object_notify_by_pspec(G_OBJECT(self), pic_props[PROP_PIC_CONTENT_FIT]);
	g_object_notify_by_pspec(G_OBJECT(self), pic_props[PROP_PIC_KEEP_ASPECT]);
	gtk_widget_queue_resize(GTK_WIDGET(self));
	gtk_widget_queue_draw(GTK_WIDGET(self));
}

GtkContentFit gtk_picture_get_content_fit(GtkPicture *self)
{
	g_return_val_if_fail(GTK_IS_PICTURE(self), GTK_CONTENT_FIT_CONTAIN);
	return (GtkContentFit)pic_priv(self)->content_fit;
}

void gtk_picture_set_isolate_contents(GtkPicture *self, gboolean isolate_contents)
{
	g_return_if_fail(GTK_IS_PICTURE(self));
	GtkPicturePrivate *priv = pic_priv(self);
	isolate_contents = isolate_contents != FALSE;
	if (priv->isolate_contents == isolate_contents)
		return;
	priv->isolate_contents = isolate_contents;
	g_object_notify_by_pspec(G_OBJECT(self), pic_props[PROP_PIC_ISOLATE]);
}

gboolean gtk_picture_get_isolate_contents(GtkPicture *self)
{
	g_return_val_if_fail(GTK_IS_PICTURE(self), FALSE);
	return pic_priv(self)->isolate_contents;
}

void gtk_picture_set_alternative_text(GtkPicture *self, const char *alternative_text)
{
	g_return_if_fail(GTK_IS_PICTURE(self));
	GtkPicturePrivate *priv = pic_priv(self);
	if (g_strcmp0(priv->alternative_text, alternative_text) == 0)
		return;
	g_free(priv->alternative_text);
	priv->alternative_text = g_strdup(alternative_text);
	g_object_notify_by_pspec(G_OBJECT(self), pic_props[PROP_PIC_ALT_TEXT]);
}

const char *gtk_picture_get_alternative_text(GtkPicture *self)
{
	g_return_val_if_fail(GTK_IS_PICTURE(self), NULL);
	return pic_priv(self)->alternative_text;
}
