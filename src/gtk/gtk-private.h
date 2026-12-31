/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK GTK internal state, style tokens and cross-file helpers. */
#ifndef DTK_GTK_PRIVATE_H
#define DTK_GTK_PRIVATE_H

#include <gtk/gtk.h>
#include "paint-private.h"
#include "gdk-private.h"
#include "gsk-private.h"
#include "dtk-renderer.h"

G_BEGIN_DECLS

/* Object data key shared by GtkEditable implementations for the
 * input-interceptor property (kept in sync with gtkeditable.c). */
#define DTK_EDITABLE_INPUT_INTERCEPTOR_KEY "dtk-input-interceptor"

struct _GtkTooltip {
	char *text;
	char *markup;
};

/* Animatable CSS properties and parsed transition entry. */
enum {
	DTK_CSS_TRANSITION_NONE = 0,
	DTK_CSS_TRANSITION_ALL,
	DTK_CSS_TRANSITION_OPACITY,
	DTK_CSS_TRANSITION_COLOR,
	DTK_CSS_TRANSITION_BACKGROUND_COLOR,
	DTK_CSS_TRANSITION_BORDER_COLOR,
	DTK_CSS_TRANSITION_BORDER_WIDTH,
	DTK_CSS_TRANSITION_BORDER_RADIUS,
	DTK_CSS_TRANSITION_OUTLINE_COLOR,
	DTK_CSS_TRANSITION_OUTLINE_WIDTH,
	DTK_CSS_TRANSITION_OUTLINE_OFFSET,
};

typedef struct {
	guint8 property; /* DTK_CSS_TRANSITION_* */
	guint32 duration_ms;
	guint32 delay_ms;
	float x1, y1, x2, y2; /* cubic-bezier timing function */
} DtkCssTransitionSpec;

/* Parsed CSS animation shorthand/longhand entry (animation-*). */
#define DTK_CSS_MAX_ANIMATIONS 4
#define DTK_CSS_ANIM_NAME_MAX 48

enum {
	DTK_CSS_ANIM_DIRECTION_NORMAL = 0,
	DTK_CSS_ANIM_DIRECTION_REVERSE,
	DTK_CSS_ANIM_DIRECTION_ALTERNATE,
	DTK_CSS_ANIM_DIRECTION_ALTERNATE_REVERSE,
};

enum {
	DTK_CSS_ANIM_FILL_NONE = 0,
	DTK_CSS_ANIM_FILL_FORWARDS,
	DTK_CSS_ANIM_FILL_BACKWARDS,
	DTK_CSS_ANIM_FILL_BOTH,
};

enum {
	DTK_CSS_ANIM_PLAY_RUNNING = 0,
	DTK_CSS_ANIM_PLAY_PAUSED,
};

typedef struct {
	char name[DTK_CSS_ANIM_NAME_MAX]; /* empty = none */
	guint32 duration_ms;
	guint32 delay_ms;
	float x1, y1, x2, y2; /* cubic-bezier timing function */
	double iteration_count; /* > 0; ignored when infinite */
	gboolean infinite;
	guint8 direction;  /* DTK_CSS_ANIM_DIRECTION_* */
	guint8 fill_mode;  /* DTK_CSS_ANIM_FILL_* */
	guint8 play_state; /* DTK_CSS_ANIM_PLAY_* */
} DtkCssAnimationSpec;

typedef struct _DtkWidgetCssTransition DtkWidgetCssTransition;
typedef struct _DtkWidgetCssAnimation DtkWidgetCssAnimation;

#define DTK_CSS_MAX_SHADOWS 8

/* One parsed CSS box-shadow. Offsets/blur/spread are CSS pixels. */
typedef struct {
	float offset_x;
	float offset_y;
	float blur;
	float spread;
	guint32 color; /* ARGB */
	gboolean inset;
} DtkCssShadow;

/* Computed CSS style used by widgets (stable shared contract; the CSS engine
 * in gtkcss.c computes these fields from the cascade and inherits them). */
typedef struct {
	guint32 color;       /* foreground ARGB */
	guint32 background;  /* background ARGB, 0 = transparent */
	guint32 bg_image_start; /* background-image gradient start/end ARGB */
	guint32 bg_image_end;
	float bg_image_start_pos;
	float bg_image_end_pos;
	gboolean bg_image_start_abs;
	gboolean bg_image_end_abs;
	int bg_image_kind;   /* 0 none, 1 linear to top, 2 linear to bottom, 3 solid */
	guint32 border_color;
	int border_width;
	/* Per-side border widths/colors (CSS border-top/right/bottom/left;
	 * border shorthand sets both these and the uniform fields above). */
	guint32 border_top_color;
	guint32 border_right_color;
	guint32 border_bottom_color;
	guint32 border_left_color;
	int border_top_width;
	int border_right_width;
	int border_bottom_width;
	int border_left_width;
	float radius;
	/* Per-corner border-radius in CSS order: TL, TR, BR, BL.  Effective
	 * when radius_set is TRUE; radius holds the maximum for legacy code. */
	float radius_tl;
	float radius_tr;
	float radius_br;
	float radius_bl;
	int padding_top;
	int padding_right;
	int padding_bottom;
	int padding_left;
	int min_width;
	int min_height;
	float opacity;
	gboolean padding_set; /* TRUE if padding was specified (incl. 0) */
	/* DTK appended extensions (optional for consumers). */
	int margin_top;
	int margin_right;
	int margin_bottom;
	int margin_left;
	gboolean radius_set; /* TRUE if border-radius was specified (incl. 0) */
	int border_spacing_x;
	int border_spacing_y;
	int font_size;       /* px, default 15 */
	int root_font_size;  /* computed font-size of the root widget (rem basis) */
	int icon_size;       /* px, CSS -gtk-icon-size, default 16 */
	int font_weight;     /* CSS numeric weight, default 400 */
	gboolean font_italic;
	gboolean font_monospace; /* TRUE when font-family resolves to a mono family */
	/* DTK appended extensions (outline + parsed CSS transitions). */
	int outline_width;
	guint32 outline_color;
	int outline_offset;
	/* Parsed CSS transform scale factors (default 1.0; non-inherited). */
	float transform_scale_x;
	float transform_scale_y;
	guint8 n_transitions;
	DtkCssTransitionSpec transitions[8];
	/* Parsed CSS box-shadow list (not inherited). */
	guint8 n_shadows;
	DtkCssShadow shadows[DTK_CSS_MAX_SHADOWS];
	/* Parsed CSS animations (not inherited). */
	guint8 n_animations;
	DtkCssAnimationSpec animations[DTK_CSS_MAX_ANIMATIONS];
} DtkCssStyle;

/* Per-side border accessors: a style parsed only through the uniform
 * border-width/border-color longhands (or hand-initialized) falls back to the
 * uniform fields; side-specific declarations use their own fields. */
/* Return effective per-corner radii in CSS order (TL, TR, BR, BL).  A style
 * produced by the CSS engine always sets all four fields when radius_set;
 * legacy hand-initialised styles with only @radius fall back to uniform. */
static inline void dtk_css_style_get_radii(const DtkCssStyle *s, float default_radius,
					   float radii[4])
{
	float r = default_radius;
	if (s) {
		if (s->radius_set) {
			float tl = s->radius_tl, tr = s->radius_tr;
			float br = s->radius_br, bl = s->radius_bl;
			if (tl == 0.0f && tr == 0.0f && br == 0.0f && bl == 0.0f &&
			    s->radius > 0.0f)
				tl = tr = br = bl = s->radius;
			radii[0] = tl;
			radii[1] = tr;
			radii[2] = br;
			radii[3] = bl;
			for (int i = 0; i < 4; i++)
				if (radii[i] < 0.0f)
					radii[i] = 0.0f;
			return;
		}
		if (s->radius > 0.0f)
			r = s->radius;
	}
	if (r < 0.0f)
		r = 0.0f;
	radii[0] = radii[1] = radii[2] = radii[3] = r;
}

static inline float dtk_css_style_max_radius(const DtkCssStyle *s, float default_radius)
{
	float r[4];
	dtk_css_style_get_radii(s, default_radius, r);
	float m = r[0];
	for (int i = 1; i < 4; i++)
		if (r[i] > m)
			m = r[i];
	return m;
}

static inline gboolean dtk_css_border_has_side_values(const DtkCssStyle *s)
{
	return s && (s->border_top_width || s->border_right_width ||
		     s->border_bottom_width || s->border_left_width ||
		     s->border_top_color || s->border_right_color ||
		     s->border_bottom_color || s->border_left_color);
}

static inline int dtk_css_border_top(const DtkCssStyle *s)
{
	if (!s)
		return 0;
	if (!dtk_css_border_has_side_values(s))
		return s->border_width > 0 ? s->border_width : 0;
	return s->border_top_width > 0 ? s->border_top_width : 0;
}

static inline int dtk_css_border_right(const DtkCssStyle *s)
{
	if (!s)
		return 0;
	if (!dtk_css_border_has_side_values(s))
		return s->border_width > 0 ? s->border_width : 0;
	return s->border_right_width > 0 ? s->border_right_width : 0;
}

static inline int dtk_css_border_bottom(const DtkCssStyle *s)
{
	if (!s)
		return 0;
	if (!dtk_css_border_has_side_values(s))
		return s->border_width > 0 ? s->border_width : 0;
	return s->border_bottom_width > 0 ? s->border_bottom_width : 0;
}

static inline int dtk_css_border_left(const DtkCssStyle *s)
{
	if (!s)
		return 0;
	if (!dtk_css_border_has_side_values(s))
		return s->border_width > 0 ? s->border_width : 0;
	return s->border_left_width > 0 ? s->border_left_width : 0;
}

static inline guint32 dtk_css_border_top_color(const DtkCssStyle *s)
{
	if (!s)
		return 0;
	if (!dtk_css_border_has_side_values(s))
		return s->border_color;
	return s->border_top_color;
}

static inline guint32 dtk_css_border_right_color(const DtkCssStyle *s)
{
	if (!s)
		return 0;
	if (!dtk_css_border_has_side_values(s))
		return s->border_color;
	return s->border_right_color;
}

static inline guint32 dtk_css_border_bottom_color(const DtkCssStyle *s)
{
	if (!s)
		return 0;
	if (!dtk_css_border_has_side_values(s))
		return s->border_color;
	return s->border_bottom_color;
}

static inline guint32 dtk_css_border_left_color(const DtkCssStyle *s)
{
	if (!s)
		return 0;
	if (!dtk_css_border_has_side_values(s))
		return s->border_color;
	return s->border_left_color;
}

typedef struct DtkActionHelper DtkActionHelper;

/* --- GtkWidget private state --- */
enum {
	DTK_WIDGET_FLAG_VISIBLE = 1u << 0,
	DTK_WIDGET_FLAG_SENSITIVE = 1u << 1,
	DTK_WIDGET_FLAG_CAN_FOCUS = 1u << 2,
	DTK_WIDGET_FLAG_FOCUSABLE = 1u << 3,
	DTK_WIDGET_FLAG_CAN_TARGET = 1u << 4,
	DTK_WIDGET_FLAG_HEXPAND = 1u << 5,
	DTK_WIDGET_FLAG_VEXPAND = 1u << 6,
	DTK_WIDGET_FLAG_REALIZED = 1u << 7,
	DTK_WIDGET_FLAG_MAPPED = 1u << 8,
	DTK_WIDGET_FLAG_NEEDS_LAYOUT = 1u << 9,
	DTK_WIDGET_FLAG_CHILD_VISIBLE = 1u << 10,
	DTK_WIDGET_FLAG_OVERLAY_INSTANCE = 1u << 11,
	DTK_WIDGET_FLAG_IN_DESTRUCTION = 1u << 12,
	DTK_WIDGET_FLAG_HEXPAND_SET = 1u << 13,
	DTK_WIDGET_FLAG_VEXPAND_SET = 1u << 14
};

typedef struct {
	GtkWidget *parent;
	GList *children; /* strong refs, paint order (first = bottom) */
	GdkRectangle allocation;
	int width_request;
	int height_request;
	int margin_start;
	int margin_end;
	int margin_top;
	int margin_bottom;
	float opacity;
	guint flags;
	GtkAlign halign;
	GtkAlign valign;
	GtkAccessibleRole accessible_role;
	GtkStateFlags state_flags;
	char *css_name;
	const char *css_name_resolved; /* borrowed resolved CSS element name */
	char *name; /* CSS id (`#name`) */
	gboolean focus_on_click;
	gboolean receives_default;
	gboolean use_underline;
	GPtrArray *css_classes;
	/* Computed CSS style cache (valid until css_generation/invalidation). */
	DtkCssStyle css_style;
	GHashTable *css_custom_props; /* char* name -> char* raw value */
	char *css_font_family;
	gboolean css_valid;
	guint css_generation;
	GtkStyleContext *style_context; /* owned lazily by the widget */
	GtkLayoutManager *layout_manager; /* owned lazily by the widget */
	GHashTable *template_children; /* char* name -> borrowed GtkWidget* */
	GPtrArray *template_objects; /* owned GObject* created by template builder */
	GSList *size_groups; /* borrowed GtkSizeGroup* memberships */
	GList *controllers; /* strong refs (event controllers) */
	/* Interaction/menu foundation state. */
	GtkTextDirection direction; /* GTK_TEXT_DIR_NONE = inherit */
	GtkOverflow overflow;
	char *tooltip_text;
	char *tooltip_markup;
	gboolean has_tooltip;
	GdkCursor *cursor; /* owned */
	GtkWidget *focus_child; /* borrowed */
	GList *overlays; /* strong refs owned like children (popovers) */
	GHashTable *action_groups; /* prefix -> GActionGroup* (owned refs) */
	GHashTable *disabled_actions; /* action name -> GINT_TO_POINTER(1) */
	GSList *action_helpers; /* borrowed DtkActionHelper* owned by widgets */
	GList *ticks; /* DtkWidgetTick* entries */
	GdkFrameClock *tick_clock; /* borrowed */
	gulong tick_clock_handler;
	int tick_dispatch;
	DtkWidgetCssTransition *css_transition; /* owned, gtkcss.c */
	DtkWidgetCssAnimation *css_animation; /* owned, gtkcss.c */
	/* Cached CSS box-shadow layers (gtk-shadow.c): outer behind the
	 * background, inset above it. */
	DtkLayer *box_shadow_layer; /* owned */
	guint64 box_shadow_sig;
	int box_shadow_layer_w;
	int box_shadow_layer_h;
	int box_shadow_left;
	int box_shadow_top;
	int box_shadow_right;
	int box_shadow_bottom;
	gboolean box_shadow_valid;
	DtkLayer *box_inset_shadow_layer; /* owned */
	guint64 box_inset_shadow_sig;
	int box_inset_shadow_layer_w;
	int box_inset_shadow_layer_h;
	gboolean box_inset_shadow_valid;
	/* Per-widget Pango attribute font override (dtk-pango-compat.c). */
	guint attr_generation;
	gboolean has_font_family_override;
	char font_family_override[64];
	gboolean has_font_size_override;
	int font_size_override;
	gboolean has_font_weight_override;
	int font_weight_override;
	gboolean has_font_italic_override;
	gboolean font_italic_override;
} GtkWidgetPrivate;

typedef struct {
	GtkOrientation orientation;
	int spacing;
	gboolean homogeneous;
} GtkBoxPrivate;

struct DtkLabelLine;

typedef struct {
	char *text;
	float xalign;
	float yalign;
	GtkJustification justify;
	/* GTK4-compatible wrapping/ellipsize properties. */
	gboolean wrap;
	PangoWrapMode wrap_mode;
	PangoEllipsizeMode ellipsize;
	int max_width_chars;
	gboolean use_markup;
	gboolean use_underline;
	gboolean selectable;
	gboolean single_line_mode;
	guint revision;
	/* Cached intrinsic metrics (text/style/wrap-mode keyed). */
	gboolean metric_valid;
	guint metric_rev;
	guint metric_style_gen;
	PangoWrapMode metric_wrap_mode;
	int metric_min_width;
	int metric_nat_width;
	int metric_full_height;
	int metric_line_height;
	int metric_char_width;
	/* Cached wrapped line breaks for a specific content width. */
	gboolean wrap_valid;
	guint wrap_rev;
	guint wrap_style_gen;
	int wrap_width;
	PangoWrapMode wrap_mode_key;
	struct DtkLabelLine *wrap_lines;
	int wrap_n_lines;
	int wrap_height;
	/* Cached single-line ellipsized display string. */
	gboolean ell_valid;
	guint ell_rev;
	guint ell_style_gen;
	int ell_width;
	PangoEllipsizeMode ell_mode;
	char *ell_text;
	/* Cached parsed Pango-markup runs (use_markup). */
	gboolean markup_valid;
	guint markup_rev;
	guint markup_style_gen;
	char *markup_plain;
	gpointer markup_runs;
	int markup_n_runs;
	int markup_cap;
	/* Cached mnemonic-stripped display text. */
	gboolean display_valid;
	guint display_rev;
	gboolean display_markup;
	char *display_text;
	PangoAttrList *attributes; /* owned boxed copy */
	int lines;
	GtkWidget *mnemonic_widget; /* borrowed */
} GtkLabelPrivate;

typedef struct {
	char *label;
	char *icon_name;
	GtkWidget *child;
	gboolean internal_label;
	gboolean internal_icon;
	gboolean can_shrink;
	gboolean has_frame;
	DtkActionHelper *action_helper;
} GtkButtonPrivate;

typedef struct _DtkOverlayHost DtkOverlayHost;
typedef struct _WindowFrame WindowFrame;
struct _GtkLayoutManager;

typedef struct {
	char *title;
	char *icon_name;
	int default_width;
	int default_height;
	GtkWidget *child;
	GdkSurface *surface; /* owned reference */
	GskRenderer *renderer; /* owned reference */
	DtkRendererSession *session; /* owned, internal presentation state */
	WindowFrame *frame_ctx; /* active paint frame context, stack-owned */
	GdkDisplay *display; /* borrowed */
	GdkToplevelLayout *layout; /* owned, last presented layout */
	GtkApplication *application;
	GtkWidget *focus_widget; /* borrowed */
	DtkRegion damage; /* pending damage in window coordinates */
	gboolean destroyed;
	gboolean layout_dirty;
	gboolean needs_paint;
	gboolean in_layout;
	gboolean resizable;
	gboolean deletable;
	gboolean decorated;
	gboolean modal;
	gboolean hide_on_close;
	gboolean maximized;
	gboolean fullscreen;
	gboolean tiled;
	gboolean focused;
	gboolean focus_visible;
	gboolean csd_active;
	gboolean auto_compact;
	gboolean auto_compact_enabled;
	int shadow_left;
	int shadow_top;
	int shadow_right;
	int shadow_bottom;
	int csd_radius;
	int pre_fullscreen_content_w;
	int pre_fullscreen_content_h;
	gboolean csd_syncing;
	guint clock_layout_handler;
	guint clock_paint_handler;
	DtkOverlayHost *overlay; /* owned overlay/layer manager */
} GtkWindowPrivate;

/* Private data accessors (instance private offset via GType). */
static inline GtkWidgetPrivate *dtk_widget_get_priv(GtkWidget *widget)
{
	return g_type_instance_get_private((GTypeInstance *)widget, GTK_TYPE_WIDGET);
}

const char *dtk_widget_get_css_name_fast(GtkWidget *widget);

static inline GtkWindowPrivate *dtk_window_get_priv(GtkWindow *window)
{
	return g_type_instance_get_private((GTypeInstance *)window, GTK_TYPE_WINDOW);
}

static inline GtkBoxPrivate *dtk_box_get_priv(GtkBox *box)
{
	return g_type_instance_get_private((GTypeInstance *)box, GTK_TYPE_BOX);
}

static inline GtkLabelPrivate *dtk_label_get_priv(GtkLabel *label)
{
	return g_type_instance_get_private((GTypeInstance *)label, GTK_TYPE_LABEL);
}

gboolean dtk_widget_class_get_template(GtkWidgetClass *klass, const char **resource_name,
				       GBytes **bytes, GHashTable **children,
				       GHashTable **callbacks);
void dtk_widget_template_child_register(GtkWidget *widget, const char *name, GtkWidget *child);
void dtk_builder_init_template(GtkWidget *widget);
GType dtk_builder_lookup_type_name(GtkBuilder *builder, const char *type_name);
GCallback dtk_builder_resolve_callback(GtkBuilder *builder, const char *name);
void dtk_builder_release_owned_objects(GtkBuilder *builder);


/* GtkBuilder Adw child-attachment hook (set by libadwaita's adw_init). */
typedef gboolean (*DtkBuilderAttachChildFunc)(GObject *parent, GObject *child,
					      const char *child_type, GError **error);
DTK_PUBLIC void dtk_builder_set_adw_attach_hook(DtkBuilderAttachChildFunc hook);
void dtk_gtk_register_builder_types(void);
GObject *dtk_builder_build_menu(GtkBuilder *builder, void *node, GError **error);

gboolean dtk_grid_query_child_position(GtkGrid *grid, GtkWidget *child, int *left, int *top,
					int *width, int *height);
void dtk_grid_update_child_position(GtkGrid *grid, GtkWidget *child, int left, int top);

static inline GtkButtonPrivate *dtk_button_get_priv(GtkButton *button)
{
	return g_type_instance_get_private((GTypeInstance *)button, GTK_TYPE_BUTTON);
}

/* --- Size group private hooks (gtksizegroup.c) --- */
void dtk_size_group_widget_destroyed(GtkSizeGroup *group, GtkWidget *widget);
gboolean dtk_size_group_affects(GtkSizeGroup *group, GtkOrientation orientation);
GSList *dtk_size_group_peek_widgets(GtkSizeGroup *group);
void dtk_widget_add_size_group(GtkWidget *widget, GtkSizeGroup *group);
void dtk_widget_remove_size_group(GtkWidget *widget, GtkSizeGroup *group);

/* --- Text tag ranges / style attributes (gtktextbuffer.c) --- */
typedef struct {
	GtkTextTag *tag;
	int start;
	int end;
} DtkTextTagRange;

typedef struct {
	gboolean foreground_set;
	GdkRGBA foreground;
	gboolean background_set;
	GdkRGBA background;
	gboolean weight_set;
	int weight;
	gboolean style_set;
	int style;
	gboolean underline_set;
	int underline;
	gboolean strikethrough_set;
	gboolean strikethrough;
	gboolean scale_set;
	double scale;
	gboolean size_set;
	int size;
	gboolean family_set;
	const char *family;
	gboolean paragraph_background_set;
	GdkRGBA paragraph_background;
} DtkTextTagAttrs;

DTK_PUBLIC guint dtk_text_buffer_collect_tag_ranges(GtkTextBuffer *buffer, int start, int end,
						    GPtrArray *out);
DTK_PUBLIC void dtk_text_buffer_remove_tags_in_range(GtkTextBuffer *buffer, GHashTable *tag_set,
						     int start, int end);
DTK_PUBLIC const char *dtk_text_buffer_peek_text(GtkTextBuffer *buffer, int *byte_len,
						  int *char_len);
DTK_PUBLIC void dtk_text_tag_get_attrs(GtkTextTag *tag, DtkTextTagAttrs *attrs);

/* --- Widget helpers (gtkwidget.c) --- */
void dtk_widget_insert_child(GtkWidget *parent, GtkWidget *child, int position);
void dtk_widget_remove_overlay(GtkWidget *parent, GtkWidget *child);
void dtk_widget_class_set_overlay(GtkWidgetClass *klass, gboolean overlay);
void dtk_button_sync_use_underline(GtkButton *button);
gboolean dtk_widget_is_overlay(GtkWidget *widget);
void dtk_widget_action_context_changed(GtkWidget *widget);
gboolean dtk_widget_has_disabled_action(GtkWidget *widget, const char *name);
void dtk_window_popover_removed(GtkWindow *window, GtkWidget *popover);
void dtk_widget_remove_child(GtkWidget *parent, GtkWidget *child);
GtkWindow *dtk_widget_get_window(GtkWidget *widget);
DTK_PUBLIC void dtk_widget_get_root_offset(GtkWidget *widget, int *x, int *y);
DTK_PUBLIC void dtk_widget_snapshot_children(GtkWidget *widget, GtkSnapshot *snapshot);
DTK_PUBLIC void dtk_widget_layout_child(GtkWidget *parent, GtkWidget *child, int x, int y, int width,
			     int height, int baseline);
DTK_PUBLIC gboolean dtk_widget_compute_expand(GtkWidget *widget, GtkOrientation orientation);
DTK_PUBLIC void dtk_widget_queue_resize_up(GtkWidget *widget);
DTK_PUBLIC void dtk_widget_queue_draw_up(GtkWidget *widget);
void dtk_widget_set_snapshot_damage(const DtkRegion *damage);
const DtkRegion *dtk_widget_get_snapshot_damage(void);

/* --- Window helpers (gtk-window.c) --- */
void dtk_window_request_layout(GtkWindow *window);
void dtk_window_request_paint(GtkWindow *window);
void dtk_window_layout(GtkWindow *window);
void dtk_window_paint(GtkWindow *window);
G_GNUC_INTERNAL DtkRendererSession *dtk_window_get_renderer_session(GtkWindow *window);
G_GNUC_INTERNAL void dtk_window_get_renderer_stats(GtkWindow *window,
						   DtkRendererStats *out_stats);
void dtk_window_set_auto_compact_enabled(GtkWindow *window, gboolean enabled);
gboolean dtk_window_is_csd_active(GtkWindow *window);
void dtk_window_toggle_maximize(GtkWindow *window);
void dtk_window_toggle_fullscreen(GtkWindow *window);
void dtk_window_tooltip_changed(GtkWidget *widget);
void dtk_window_trigger_tooltip(GtkWidget *widget);
void dtk_window_refresh_cursor(GtkWindow *window);
void dtk_check_button_activate(GtkCheckButton *check_button);
GtkStackPage *dtk_stack_add_page_object(GtkStack *stack, GtkStackPage *page);

gboolean dtk_menu_button_activate(GtkMenuButton *menu_button);
GtkWindow *dtk_gtk_window_for_surface(GdkSurface *surface);
void dtk_gtk_install_event_handler(GdkDisplay *display);
void dtk_window_set_application_internal(GtkWindow *window, GtkApplication *application);
GdkSurface *dtk_window_get_surface(GtkWindow *window);
DTK_PUBLIC DtkOverlayHost *dtk_window_get_overlay(GtkWindow *window);

/* --- Style tokens (gtk-style.c) --- */
typedef struct {
	guint32 window_bg;
	guint32 fg;
	guint32 fg_disabled;
	guint32 window_border;
	guint32 button_bg;
	guint32 button_border;
	guint32 button_hover_bg;
	guint32 button_hover_border;
	guint32 button_active_bg;
	guint32 button_active_border;
	guint32 button_disabled_bg;
	guint32 button_disabled_border;
	guint32 accent;
	int radius;
	int button_pad_x;
	int button_pad_y;
	int button_min_width;
	int button_min_height;
} DtkStyle;

const DtkStyle *dtk_style_get(void);
guint32 dtk_style_token_color(const char *name, guint32 fallback);
void dtk_style_button_colors(GtkWidget *button, gboolean has_frame, guint32 *bg, guint32 *border,
			     guint32 *fg);

DTK_PUBLIC const DtkCssStyle *dtk_widget_get_css_style(GtkWidget *widget);
DTK_PUBLIC void dtk_widget_paint_background(GtkWidget *widget, GtkSnapshot *snapshot,
				 float default_radius);
void dtk_widget_paint_outline(GtkWidget *widget, GtkSnapshot *snapshot,
			      float default_radius);
void dtk_widget_paint_background_ex(GtkWidget *widget, GtkSnapshot *snapshot,
				    float default_radius, gboolean paint_outline);

/* --- CSS box-shadow / cached shadow rendering (gtk-shadow.c) --- */
DTK_PUBLIC void dtk_css_shadow_extents(const DtkCssStyle *style, int *left, int *top,
				       int *right, int *bottom);
void dtk_widget_paint_box_shadow(GtkWidget *widget, GtkSnapshot *snapshot, float x,
				 float y, float w, float h, float radius);
void dtk_widget_paint_box_shadow_corners(GtkWidget *widget, GtkSnapshot *snapshot,
					 float x, float y, float w, float h,
					 const float radii[4]);
void dtk_widget_paint_box_shadow_inset(GtkWidget *widget, GtkSnapshot *snapshot, float x,
				       float y, float w, float h, float radius);
void dtk_widget_paint_box_shadow_inset_corners(GtkWidget *widget, GtkSnapshot *snapshot,
					       float x, float y, float w, float h,
					       const float radii[4]);
void dtk_widget_box_shadow_invalidate(GtkWidget *widget);
gboolean dtk_widget_has_box_shadow(GtkWidget *widget);
DTK_PUBLIC guint64 dtk_shadow_render_count(void);

/* --- CSS-aware text helpers --- */
/* Derive the embedded-font text style from a widget's computed CSS style. */
static inline void dtk_widget_text_style(GtkWidget *widget, DtkTextStyle *out)
{
	const DtkCssStyle *style = dtk_widget_get_css_style(widget);
	int size = style ? style->font_size : 16;
	int weight = style ? style->font_weight : 400;
	out->font_size = size > 0 ? size : 16;
	out->font_weight = weight > 0 ? weight : 400;
	out->font_italic = style ? style->font_italic : FALSE;
	out->font_monospace = style ? style->font_monospace : FALSE;
	out->font_family[0] = '\0';
	if (widget && GTK_IS_WIDGET(widget)) {
		GtkWidgetPrivate *wp = dtk_widget_get_priv(widget);
		if (wp->has_font_family_override)
			g_strlcpy(out->font_family, wp->font_family_override,
				  sizeof(out->font_family));
		if (wp->has_font_size_override && wp->font_size_override > 0)
			out->font_size = wp->font_size_override;
		if (wp->has_font_weight_override && wp->font_weight_override > 0)
			out->font_weight = wp->font_weight_override;
		if (wp->has_font_italic_override)
			out->font_italic = wp->font_italic_override;
	}
}

/* TRUE when CSS 13px is served by the compact atlas's clamped 12px face;
 * the optional FreeType backend has a real 13px face whose metrics match
 * Pango directly and must not receive the atlas compensation offset. */
static inline gboolean dtk_widget_text_13px_compensated(const DtkTextStyle *st)
{
	if (st->font_size != 13)
		return FALSE;
	const DtkFontFace *face = dtk_text_resolve_face(st->font_size,
							st->font_weight,
							st->font_italic,
							st->font_monospace);
	return face && dtk_font_face_get_pixel_size(face) == 12;
}

static inline void dtk_widget_measure_text(GtkWidget *widget, const char *text,
					   int *width, int *height)
{
	DtkTextStyle st;
	dtk_widget_text_style(widget, &st);
	dtk_text_measure_style(&st, text ? text : "", width, height);
	/* Pango/Adwaita 13px labels use a 16px line box while the compact
	 * atlas resolves 13px to the 12px face (15px line height). */
	if (height && *height > 0 &&
	    dtk_widget_text_13px_compensated(&st))
		*height += 1;
}

static inline int dtk_widget_text_line_height(GtkWidget *widget)
{
	DtkTextStyle st;
	dtk_widget_text_style(widget, &st);
	int h = 0;
	dtk_text_measure_style(&st, "", NULL, &h);
	if (h > 0 && dtk_widget_text_13px_compensated(&st))
		h += 1;
	return h > 0 ? h : 16;
}

DTK_PUBLIC void dtk_snapshot_append_text_style(GtkSnapshot *snapshot, const char *text,
					      const GdkRGBA *color, float x, float y,
					      const DtkTextStyle *style);
DTK_PUBLIC void dtk_snapshot_append_text_style_scaled(GtkSnapshot *snapshot,
						     const char *text,
						     const GdkRGBA *color,
						     float x, float y,
						     const DtkTextStyle *style,
						     float scale_x, float scale_y);

static inline void dtk_widget_append_text(GtkWidget *widget, GtkSnapshot *snapshot,
					  const char *text, const GdkRGBA *color,
					  float x, float y)
{
	DtkTextStyle st;
	dtk_widget_text_style(widget, &st);
	if (dtk_widget_text_13px_compensated(&st))
		y += 1.0f;
	dtk_snapshot_append_text_style(snapshot, text, color, x, y, &st);
}

/* Resolve the embedded face for a widget's current CSS font properties. */
const DtkFontFace *dtk_widget_resolve_face(GtkWidget *widget);

/* Style invalidation hooks (gtkwidget.c). */
DTK_PUBLIC void dtk_widget_style_invalidate_subtree(GtkWidget *widget);
DTK_PUBLIC void dtk_widget_style_theme_changed(void);

/* --- Window sheet (dialog) overlay helpers --- */
typedef gboolean (*DtkSheetKeyHandler)(GtkWidget *sheet, GdkEvent *event, gpointer data);
void dtk_window_sheet_unparented(GtkWindow *window, GtkWidget *sheet);
DTK_PUBLIC void dtk_window_present_sheet(GtkWindow *window, GtkWidget *sheet);
DTK_PUBLIC void dtk_window_dismiss_sheet(GtkWindow *window, GtkWidget *sheet);
DTK_PUBLIC void dtk_window_set_sheet_key_handler(GtkWidget *sheet,
						 DtkSheetKeyHandler handler,
						 gpointer data, GDestroyNotify destroy);
DTK_PUBLIC void dtk_widget_set_overlay_instance(GtkWidget *widget, gboolean overlay);
void dtk_shell_widget_unparented(GtkWidget *widget, GtkWidget *parent);
DTK_PUBLIC double dtk_revealer_get_progress(GtkRevealer *revealer);

G_END_DECLS

#endif /* DTK_GTK_PRIVATE_H */
