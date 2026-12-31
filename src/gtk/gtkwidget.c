/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK GtkWidget base class.
 *
 * GtkWidget derives from GInitiallyUnowned so constructors return floating
 * references; parenting sinks the child. Each widget owns a private state
 * block (GtkWidgetPrivate) with parent/children list, allocation, margins,
 * visibility/sensitivity/expand flags, state flags and CSS classes.
 */
#include "gtkcss-private.h"
#include "gtk-action-private.h"
#include "gtk-keyboard-private.h"
#include "gtk-popover-private.h"
#include "gtkeventcontroller-private.h"
#include <gtk/gtkbuildable.h>

#include <string.h>

static void gtk_widget_buildable_iface_init(GtkBuildableIface *iface);

G_DEFINE_TYPE_WITH_CODE(GtkWidget, gtk_widget, G_TYPE_INITIALLY_UNOWNED,
	G_ADD_PRIVATE(GtkWidget)
	G_IMPLEMENT_INTERFACE(GTK_TYPE_ACCESSIBLE, NULL)
	G_IMPLEMENT_INTERFACE(GTK_TYPE_BUILDABLE, gtk_widget_buildable_iface_init))

typedef enum {
	PROP_WIDGET_0,
	PROP_VISIBLE,
	PROP_SENSITIVE,
	PROP_CAN_FOCUS,
	PROP_FOCUSABLE,
	PROP_CAN_TARGET,
	PROP_WIDTH_REQUEST,
	PROP_HEIGHT_REQUEST,
	PROP_HEXPAND,
	PROP_VEXPAND,
	PROP_HEXPAND_SET,
	PROP_VEXPAND_SET,
	PROP_HALIGN,
	PROP_VALIGN,
	PROP_MARGIN_START,
	PROP_MARGIN_END,
	PROP_MARGIN_TOP,
	PROP_MARGIN_BOTTOM,
	PROP_OPACITY,
	PROP_CHILD_VISIBLE,
	PROP_TOOLTIP_TEXT,
	PROP_TOOLTIP_MARKUP,
	PROP_HAS_TOOLTIP,
	PROP_OVERFLOW,
	PROP_CURSOR,
	PROP_HAS_FOCUS,
	PROP_FOCUS_ON_CLICK,
	PROP_RECEIVES_DEFAULT,
	PROP_USE_UNDERLINE,
	PROP_NAME,
	PROP_DIRECTION,
	PROP_ACCESSIBLE_ROLE,
	PROP_CSS_CLASSES,
	PROP_CSS_NAME,
	N_WIDGET_PROPS
} WidgetProp;

static GParamSpec *widget_props[N_WIDGET_PROPS];
static GHashTable *class_css_names;
static GHashTable *class_overlay_flags;
static GHashTable *live_widgets;
static GtkTextDirection default_direction = GTK_TEXT_DIR_LTR;
static guint next_tick_id = 1;
static gboolean widget_is_ancestor(GtkWidget *ancestor, GtkWidget *widget);
static void dtk_widget_tick_attach(GtkWidget *widget);
static void dtk_widget_tick_detach(GtkWidget *widget);
static void dtk_widget_tick_clear(GtkWidget *widget);
static GType dtk_widget_find_layout_type(GType widget_type);

static void registry_add(GtkWidget *widget)
{
	if (!live_widgets)
		live_widgets = g_hash_table_new(g_direct_hash, g_direct_equal);
	g_hash_table_insert(live_widgets, widget, widget);
}

static void registry_remove(GtkWidget *widget)
{
	if (live_widgets)
		g_hash_table_remove(live_widgets, widget);
}

static const char *css_name_from_class_table(GtkWidgetClass *klass)
{
	if (!class_css_names || !klass)
		return NULL;
	return g_hash_table_lookup(class_css_names, klass);
}

/* ------------------------------------------------------------------ */
/* Default vfuncs                                                      */
/* ------------------------------------------------------------------ */

static void gtk_widget_default_snapshot(GtkWidget *widget, GtkSnapshot *snapshot)
{
	dtk_widget_snapshot_children(widget, snapshot);
}

/* ------------------------------------------------------------------ */
/* Class / instance init                                               */
/* ------------------------------------------------------------------ */

void gtk_widget_class_set_css_name(GtkWidgetClass *widget_class, const char *name)
{
	g_return_if_fail(widget_class != NULL);
	if (!class_css_names)
		class_css_names = g_hash_table_new(g_direct_hash, g_direct_equal);
	/* Store an owned copy; class tables live for the process lifetime. */
	g_hash_table_replace(class_css_names, widget_class, g_strdup(name));
}

void gtk_widget_class_set_accessible_role(GtkWidgetClass *widget_class, GtkAccessibleRole role)
{
	(void)widget_class;
	(void)role;
}

static void gtk_widget_set_property(GObject *object, guint prop_id, const GValue *value,
				    GParamSpec *pspec)
{
	GtkWidget *widget = GTK_WIDGET(object);
	GtkWidgetPrivate *priv = dtk_widget_get_priv(widget);
	(void)pspec;
	switch (prop_id) {
	case PROP_VISIBLE:
		gtk_widget_set_visible(widget, g_value_get_boolean(value));
		break;
	case PROP_SENSITIVE:
		gtk_widget_set_sensitive(widget, g_value_get_boolean(value));
		break;
	case PROP_CAN_FOCUS:
		gtk_widget_set_can_focus(widget, g_value_get_boolean(value));
		break;
	case PROP_FOCUSABLE:
		gtk_widget_set_focusable(widget, g_value_get_boolean(value));
		break;
	case PROP_CAN_TARGET:
		gtk_widget_set_can_target(widget, g_value_get_boolean(value));
		break;
	case PROP_WIDTH_REQUEST:
		gtk_widget_set_size_request(widget, g_value_get_int(value), -1);
		break;
	case PROP_HEIGHT_REQUEST:
		gtk_widget_set_size_request(widget, -1, g_value_get_int(value));
		break;
	case PROP_HEXPAND:
		gtk_widget_set_hexpand(widget, g_value_get_boolean(value));
		break;
	case PROP_VEXPAND:
		gtk_widget_set_vexpand(widget, g_value_get_boolean(value));
		break;
	case PROP_HEXPAND_SET:
		gtk_widget_set_hexpand_set(widget, g_value_get_boolean(value));
		break;
	case PROP_VEXPAND_SET:
		gtk_widget_set_vexpand_set(widget, g_value_get_boolean(value));
		break;
	case PROP_HALIGN:
		gtk_widget_set_halign(widget, (GtkAlign)g_value_get_int(value));
		break;
	case PROP_VALIGN:
		gtk_widget_set_valign(widget, (GtkAlign)g_value_get_int(value));
		break;
	case PROP_MARGIN_START:
		gtk_widget_set_margin_start(widget, g_value_get_int(value));
		break;
	case PROP_MARGIN_END:
		gtk_widget_set_margin_end(widget, g_value_get_int(value));
		break;
	case PROP_MARGIN_TOP:
		gtk_widget_set_margin_top(widget, g_value_get_int(value));
		break;
	case PROP_MARGIN_BOTTOM:
		gtk_widget_set_margin_bottom(widget, g_value_get_int(value));
		break;
	case PROP_OPACITY:
		gtk_widget_set_opacity(widget, g_value_get_double(value));
		break;
	case PROP_CHILD_VISIBLE:
		gtk_widget_set_child_visible(widget, g_value_get_boolean(value));
		break;
	case PROP_TOOLTIP_TEXT:
		gtk_widget_set_tooltip_text(widget, g_value_get_string(value));
		break;
	case PROP_TOOLTIP_MARKUP:
		gtk_widget_set_tooltip_markup(widget, g_value_get_string(value));
		break;
	case PROP_HAS_TOOLTIP:
		gtk_widget_set_has_tooltip(widget, g_value_get_boolean(value));
		break;
	case PROP_OVERFLOW:
		gtk_widget_set_overflow(widget, (GtkOverflow)g_value_get_int(value));
		break;
	case PROP_CURSOR:
		gtk_widget_set_cursor(widget, g_value_get_object(value));
		break;
	case PROP_FOCUS_ON_CLICK:
		priv->focus_on_click = g_value_get_boolean(value);
		break;
	case PROP_RECEIVES_DEFAULT:
		priv->receives_default = g_value_get_boolean(value);
		break;
	case PROP_USE_UNDERLINE:
		priv->use_underline = g_value_get_boolean(value);
		if (GTK_IS_BUTTON(widget))
			dtk_button_sync_use_underline(GTK_BUTTON(widget));
		break;
	case PROP_NAME:
		gtk_widget_set_name(widget, g_value_get_string(value));
		break;
	case PROP_DIRECTION:
		gtk_widget_set_direction(widget, (GtkTextDirection)g_value_get_int(value));
		break;
	case PROP_ACCESSIBLE_ROLE:
		gtk_widget_set_accessible_role(widget, (GtkAccessibleRole)g_value_get_enum(value));
		break;
	case PROP_CSS_CLASSES:
		gtk_widget_set_css_classes(widget, (const char **)g_value_get_boxed(value));
		break;
	case PROP_CSS_NAME:
		gtk_widget_set_css_name(widget, g_value_get_string(value));
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
		break;
	}
}

static void gtk_widget_get_property(GObject *object, guint prop_id, GValue *value,
				    GParamSpec *pspec)
{
	GtkWidget *widget = GTK_WIDGET(object);
	GtkWidgetPrivate *priv = dtk_widget_get_priv(widget);
	(void)pspec;
	switch (prop_id) {
	case PROP_VISIBLE:
		g_value_set_boolean(value, (priv->flags & DTK_WIDGET_FLAG_VISIBLE) != 0);
		break;
	case PROP_SENSITIVE:
		g_value_set_boolean(value, (priv->flags & DTK_WIDGET_FLAG_SENSITIVE) != 0);
		break;
	case PROP_CAN_FOCUS:
		g_value_set_boolean(value, (priv->flags & DTK_WIDGET_FLAG_CAN_FOCUS) != 0);
		break;
	case PROP_FOCUSABLE:
		g_value_set_boolean(value, (priv->flags & DTK_WIDGET_FLAG_FOCUSABLE) != 0);
		break;
	case PROP_CAN_TARGET:
		g_value_set_boolean(value, (priv->flags & DTK_WIDGET_FLAG_CAN_TARGET) != 0);
		break;
	case PROP_WIDTH_REQUEST:
		g_value_set_int(value, priv->width_request);
		break;
	case PROP_HEIGHT_REQUEST:
		g_value_set_int(value, priv->height_request);
		break;
	case PROP_HEXPAND:
		g_value_set_boolean(value, (priv->flags & DTK_WIDGET_FLAG_HEXPAND) != 0);
		break;
	case PROP_VEXPAND:
		g_value_set_boolean(value, (priv->flags & DTK_WIDGET_FLAG_VEXPAND) != 0);
		break;
	case PROP_HALIGN:
		g_value_set_int(value, (int)priv->halign);
		break;
	case PROP_VALIGN:
		g_value_set_int(value, (int)priv->valign);
		break;
	case PROP_MARGIN_START:
		g_value_set_int(value, priv->margin_start);
		break;
	case PROP_MARGIN_END:
		g_value_set_int(value, priv->margin_end);
		break;
	case PROP_MARGIN_TOP:
		g_value_set_int(value, priv->margin_top);
		break;
	case PROP_MARGIN_BOTTOM:
		g_value_set_int(value, priv->margin_bottom);
		break;
	case PROP_OPACITY:
		g_value_set_double(value, priv->opacity);
		break;
	case PROP_CHILD_VISIBLE:
		g_value_set_boolean(value, (priv->flags & DTK_WIDGET_FLAG_CHILD_VISIBLE) != 0);
		break;
	case PROP_TOOLTIP_TEXT:
		g_value_set_string(value, priv->tooltip_text);
		break;
	case PROP_TOOLTIP_MARKUP:
		g_value_set_string(value, priv->tooltip_markup);
		break;
	case PROP_HAS_TOOLTIP:
		g_value_set_boolean(value, gtk_widget_get_has_tooltip(widget));
		break;
	case PROP_OVERFLOW:
		g_value_set_int(value, (int)priv->overflow);
		break;
	case PROP_CURSOR:
		g_value_set_object(value, priv->cursor);
		break;
	case PROP_HAS_FOCUS: {
		GtkWidget *focus = NULL;
		GtkRoot *root = gtk_widget_get_root(widget);
		if (root && GTK_IS_WINDOW(root))
			focus = gtk_window_get_focus(GTK_WINDOW(root));
		gboolean has = FALSE;
		for (GtkWidget *w = focus; w; w = gtk_widget_get_parent(w)) {
			if (w == widget) {
				has = TRUE;
				break;
			}
		}
		g_value_set_boolean(value, has);
		break;
	}
	case PROP_FOCUS_ON_CLICK:
		g_value_set_boolean(value, priv->focus_on_click);
		break;
	case PROP_RECEIVES_DEFAULT:
		g_value_set_boolean(value, priv->receives_default);
		break;
	case PROP_USE_UNDERLINE:
		g_value_set_boolean(value, priv->use_underline);
		break;
	case PROP_NAME:
		g_value_set_string(value, priv->name ? priv->name : "");
		break;
	case PROP_DIRECTION:
		g_value_set_int(value, (int)priv->direction);
		break;
	case PROP_ACCESSIBLE_ROLE:
		g_value_set_enum(value, (gint)priv->accessible_role);
		break;
	case PROP_CSS_CLASSES:
		g_value_take_boxed(value, gtk_widget_get_css_classes(widget));
		break;
	case PROP_CSS_NAME:
		g_value_set_string(value, gtk_widget_get_css_name(widget));
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
		break;
	}
}

static void dtk_widget_tick_clear(GtkWidget *widget);
static GType dtk_widget_find_layout_type(GType widget_type);

static void gtk_widget_dispose(GObject *object)
{
	GtkWidget *widget = GTK_WIDGET(object);
	GtkWidgetPrivate *priv = dtk_widget_get_priv(widget);
	priv->flags |= DTK_WIDGET_FLAG_IN_DESTRUCTION;
	while (priv->controllers) {
		GtkEventController *controller = priv->controllers->data;
		if (controller)
			gtk_widget_remove_controller(widget, controller);
		else
			priv->controllers = g_list_delete_link(priv->controllers,
							       priv->controllers);
	}
	dtk_widget_css_transition_clear(widget);
	dtk_widget_css_animation_clear(widget);
	dtk_widget_tick_clear(widget);
	if (priv->box_shadow_layer) {
		DtkLayer *layer = priv->box_shadow_layer;
		priv->box_shadow_layer = NULL;
		priv->box_shadow_valid = FALSE;
		dtk_layer_unref(layer);
	}
	if (priv->box_inset_shadow_layer) {
		DtkLayer *layer = priv->box_inset_shadow_layer;
		priv->box_inset_shadow_layer = NULL;
		priv->box_inset_shadow_valid = FALSE;
		dtk_layer_unref(layer);
	}
	while (priv->children) {
		GtkWidget *child = priv->children->data;
		gtk_widget_unparent(child);
	}
	while (priv->overlays) {
		GtkWidget *child = priv->overlays->data;
		gtk_widget_unparent(child);
	}
	G_OBJECT_CLASS(gtk_widget_parent_class)->dispose(object);
}

static void gtk_widget_finalize(GObject *object)
{
	GtkWidget *widget = GTK_WIDGET(object);
	GtkWidgetPrivate *priv = dtk_widget_get_priv(widget);
	registry_remove(widget);
	while (priv->size_groups) {
		GtkSizeGroup *group = priv->size_groups->data;
		priv->size_groups = g_slist_remove(priv->size_groups, group);
		dtk_size_group_widget_destroyed(group, widget);
	}
	if (priv->style_context) {
		GtkStyleContext *context = priv->style_context;
		priv->style_context = NULL;
		dtk_style_context_detach(context);
		g_object_unref(context);
	}
	if (priv->layout_manager) {
		g_clear_object(&priv->layout_manager);
		priv->layout_manager = NULL;
	}
	if (priv->template_children) {
		g_hash_table_destroy(priv->template_children);
		priv->template_children = NULL;
	}
	if (priv->template_objects) {
		g_ptr_array_free(priv->template_objects, TRUE);
		priv->template_objects = NULL;
	}
	if (priv->css_custom_props) {
		g_hash_table_unref(priv->css_custom_props);
		priv->css_custom_props = NULL;
	}
	g_free(priv->css_font_family);
	g_free(priv->css_name);
	g_free(priv->name);
	g_free(priv->tooltip_text);
	g_free(priv->tooltip_markup);
	g_clear_object(&priv->cursor);
	if (priv->action_groups) {
		g_hash_table_destroy(priv->action_groups);
		priv->action_groups = NULL;
	}
	if (priv->disabled_actions) {
		g_hash_table_destroy(priv->disabled_actions);
		priv->disabled_actions = NULL;
	}
	g_clear_pointer(&priv->css_classes, g_ptr_array_unref);
	G_OBJECT_CLASS(gtk_widget_parent_class)->finalize(object);
}

void dtk_widget_buildable_default_add_child(GtkBuildable *buildable, GtkBuilder *builder,
					    GObject *child, const char *type)
{
	(void)builder;
	(void)type;
	if (!buildable || !GTK_IS_WIDGET(buildable) || !child)
		return;
	GtkWidget *parent = GTK_WIDGET(buildable);
	if (GTK_IS_EVENT_CONTROLLER(child)) {
		gtk_widget_add_controller(parent,
					  g_object_ref(GTK_EVENT_CONTROLLER(child)));
		return;
	}
	if (!GTK_IS_WIDGET(child))
		return;
	GtkWidget *widget = GTK_WIDGET(child);
	if (GTK_IS_BOX(parent))
		gtk_box_append(GTK_BOX(parent), widget);
	else if (GTK_IS_GRID(parent))
		gtk_grid_attach(GTK_GRID(parent), widget, 0, 0, 1, 1);
	else if (GTK_IS_STACK(parent))
		gtk_stack_add_child(GTK_STACK(parent), widget);
	else if (GTK_IS_LIST_BOX(parent))
		gtk_list_box_append(GTK_LIST_BOX(parent), widget);
	else if (GTK_IS_WINDOW(parent))
		gtk_window_set_child(GTK_WINDOW(parent), widget);
	else if (g_object_class_find_property(G_OBJECT_GET_CLASS(parent), "child"))
		g_object_set(parent, "child", widget, NULL);
	else if (g_object_class_find_property(G_OBJECT_GET_CLASS(parent), "content"))
		g_object_set(parent, "content", widget, NULL);
	else
		gtk_widget_set_parent(widget, parent);
}

static void gtk_widget_buildable_iface_init(GtkBuildableIface *iface)
{
	iface->add_child = dtk_widget_buildable_default_add_child;
}

static void gtk_widget_default_map(GtkWidget *widget)
{
	(void)widget;
}

static void gtk_widget_default_unmap(GtkWidget *widget)
{
	(void)widget;
}

static void gtk_widget_default_size_allocate(GtkWidget *widget, int width, int height, int baseline);
static void gtk_widget_default_measure(GtkWidget *widget, GtkOrientation orientation, int for_size,
				       int *minimum, int *natural, int *minimum_baseline,
				       int *natural_baseline);
static GtkSizeRequestMode gtk_widget_default_get_request_mode(GtkWidget *widget);
static gboolean gtk_widget_default_grab_focus(GtkWidget *widget);
static gboolean gtk_widget_default_focus(GtkWidget *widget, GtkDirectionType direction);
static gboolean gtk_widget_default_contains(GtkWidget *widget, double x, double y);
static void gtk_widget_default_compute_expand(GtkWidget *widget, gboolean *hexpand, gboolean *vexpand);
static void gtk_widget_default_root(GtkWidget *widget);
static void gtk_widget_default_unroot(GtkWidget *widget);
static void gtk_widget_default_realize(GtkWidget *widget);
static void gtk_widget_default_unrealize(GtkWidget *widget);
static void gtk_widget_default_direction_changed(GtkWidget *widget, GtkTextDirection previous);
static void gtk_widget_default_move_focus(GtkWidget *widget, GtkDirectionType direction);
static gboolean gtk_widget_default_mnemonic_activate(GtkWidget *widget, gboolean group_cycling);
static gboolean gtk_widget_default_query_tooltip(GtkWidget *widget, int x, int y, gboolean keyboard,
						 GtkTooltip *tooltip);
static gboolean gtk_widget_default_keynav_failed(GtkWidget *widget, GtkDirectionType direction);
static void gtk_widget_default_state_flags_changed(GtkWidget *widget, GtkStateFlags previous);
static void gtk_widget_default_css_changed(GtkWidget *widget, gpointer change);
static void gtk_widget_default_system_setting_changed(GtkWidget *widget, GtkSystemSetting setting);

static void gtk_widget_class_init(GtkWidgetClass *klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS(klass);
	object_class->set_property = gtk_widget_set_property;
	object_class->get_property = gtk_widget_get_property;
	object_class->dispose = gtk_widget_dispose;
	object_class->finalize = gtk_widget_finalize;

	klass->snapshot = gtk_widget_default_snapshot;
	klass->map = gtk_widget_default_map;
	klass->unmap = gtk_widget_default_unmap;
	klass->size_allocate = gtk_widget_default_size_allocate;
	klass->measure = gtk_widget_default_measure;
	klass->get_request_mode = gtk_widget_default_get_request_mode;
	klass->grab_focus = gtk_widget_default_grab_focus;
	klass->focus = gtk_widget_default_focus;
	klass->contains = gtk_widget_default_contains;
	klass->compute_expand = gtk_widget_default_compute_expand;
	klass->root = gtk_widget_default_root;
	klass->unroot = gtk_widget_default_unroot;
	klass->realize = gtk_widget_default_realize;
	klass->unrealize = gtk_widget_default_unrealize;
	klass->direction_changed = gtk_widget_default_direction_changed;
	klass->move_focus = gtk_widget_default_move_focus;
	klass->mnemonic_activate = gtk_widget_default_mnemonic_activate;
	klass->query_tooltip = gtk_widget_default_query_tooltip;
	klass->keynav_failed = gtk_widget_default_keynav_failed;
	klass->state_flags_changed = gtk_widget_default_state_flags_changed;
	klass->css_changed = gtk_widget_default_css_changed;
	klass->system_setting_changed = gtk_widget_default_system_setting_changed;

	widget_props[PROP_VISIBLE] = g_param_spec_boolean("visible", "Visible", "Visible", TRUE,
							  G_PARAM_READWRITE);
	widget_props[PROP_SENSITIVE] = g_param_spec_boolean("sensitive", "Sensitive", "Sensitive",
							    TRUE, G_PARAM_READWRITE);
	widget_props[PROP_CAN_FOCUS] = g_param_spec_boolean("can-focus", "Can focus", "Can focus",
							    FALSE, G_PARAM_READWRITE);
	widget_props[PROP_FOCUSABLE] = g_param_spec_boolean("focusable", "Focusable", "Focusable",
							    TRUE, G_PARAM_READWRITE);
	widget_props[PROP_CAN_TARGET] = g_param_spec_boolean("can-target", "Can target",
							     "Can target", TRUE,
							     G_PARAM_READWRITE);
	widget_props[PROP_WIDTH_REQUEST] = g_param_spec_int("width-request", "Width request",
							    "Width request", -1, 100000, -1,
							    G_PARAM_READWRITE);
	widget_props[PROP_HEIGHT_REQUEST] = g_param_spec_int("height-request", "Height request",
							     "Height request", -1, 100000, -1,
							     G_PARAM_READWRITE);
	widget_props[PROP_HEXPAND] = g_param_spec_boolean("hexpand", "Hex pand", "Horizontal expand",
							  FALSE, G_PARAM_READWRITE);
	widget_props[PROP_VEXPAND] = g_param_spec_boolean("vexpand", "Vexpand", "Vertical expand",
							  FALSE, G_PARAM_READWRITE);
	widget_props[PROP_HEXPAND_SET] =
		g_param_spec_boolean("hexpand-set", "Hexpand set", "Horizontal expand is set",
				     FALSE, G_PARAM_READWRITE | G_PARAM_EXPLICIT_NOTIFY);
	widget_props[PROP_VEXPAND_SET] =
		g_param_spec_boolean("vexpand-set", "Vexpand set", "Vertical expand is set",
				     FALSE, G_PARAM_READWRITE | G_PARAM_EXPLICIT_NOTIFY);
	widget_props[PROP_HALIGN] = g_param_spec_int("halign", "Halign", "Horizontal alignment",
						     GTK_ALIGN_FILL, GTK_ALIGN_BASELINE_END,
						     GTK_ALIGN_FILL, G_PARAM_READWRITE);
	widget_props[PROP_VALIGN] = g_param_spec_int("valign", "Valign", "Vertical alignment",
						     GTK_ALIGN_FILL, GTK_ALIGN_BASELINE_END,
						     GTK_ALIGN_FILL, G_PARAM_READWRITE);
	widget_props[PROP_MARGIN_START] = g_param_spec_int("margin-start", "Margin start",
							   "Margin start", 0, 100000, 0,
							   G_PARAM_READWRITE);
	widget_props[PROP_MARGIN_END] = g_param_spec_int("margin-end", "Margin end", "Margin end",
							 0, 100000, 0, G_PARAM_READWRITE);
	widget_props[PROP_MARGIN_TOP] = g_param_spec_int("margin-top", "Margin top", "Margin top", 0,
							 100000, 0, G_PARAM_READWRITE);
	widget_props[PROP_MARGIN_BOTTOM] = g_param_spec_int("margin-bottom", "Margin bottom",
							    "Margin bottom", 0, 100000, 0,
							    G_PARAM_READWRITE);
	widget_props[PROP_OPACITY] = g_param_spec_double("opacity", "Opacity", "Opacity", 0.0, 1.0,
							 1.0, G_PARAM_READWRITE);
	widget_props[PROP_CHILD_VISIBLE] =
		g_param_spec_boolean("child-visible", "Child visible", "Visible in parent", TRUE,
				     G_PARAM_READWRITE);
	widget_props[PROP_TOOLTIP_TEXT] =
		g_param_spec_string("tooltip-text", "Tooltip text", "Tooltip text", NULL,
				    G_PARAM_READWRITE);
	widget_props[PROP_TOOLTIP_MARKUP] =
		g_param_spec_string("tooltip-markup", "Tooltip markup", "Tooltip markup", NULL,
				    G_PARAM_READWRITE);
	widget_props[PROP_HAS_TOOLTIP] =
		g_param_spec_boolean("has-tooltip", "Has tooltip", "Has tooltip", FALSE,
				     G_PARAM_READWRITE);
	widget_props[PROP_OVERFLOW] =
		g_param_spec_int("overflow", "Overflow", "Overflow policy", 0, 2,
				 GTK_OVERFLOW_VISIBLE, G_PARAM_READWRITE);
	widget_props[PROP_CURSOR] =
		g_param_spec_object("cursor", "Cursor", "Cursor", GDK_TYPE_CURSOR,
				    G_PARAM_READWRITE);
	widget_props[PROP_HAS_FOCUS] =
		g_param_spec_boolean("has-focus", "Has focus", "Whether the widget has focus",
				     FALSE, G_PARAM_READABLE);
	widget_props[PROP_FOCUS_ON_CLICK] =
		g_param_spec_boolean("focus-on-click", "Focus on click", "Focus on click", TRUE,
				     G_PARAM_READWRITE);
	widget_props[PROP_RECEIVES_DEFAULT] =
		g_param_spec_boolean("receives-default", "Receives default", "Receives default",
				     FALSE, G_PARAM_READWRITE);
	widget_props[PROP_USE_UNDERLINE] =
		g_param_spec_boolean("use-underline", "Use underline", "Use underline", FALSE,
				     G_PARAM_READWRITE);
	widget_props[PROP_NAME] =
		g_param_spec_string("name", "Name", "Widget name", NULL, G_PARAM_READWRITE);
	widget_props[PROP_DIRECTION] =
		g_param_spec_int("direction", "Direction", "Text direction", 0, 2,
				 GTK_TEXT_DIR_NONE, G_PARAM_READWRITE);
	widget_props[PROP_ACCESSIBLE_ROLE] =
		g_param_spec_enum("accessible-role", "Accessible role", "Accessible role",
				  GTK_TYPE_ACCESSIBLE_ROLE, GTK_ACCESSIBLE_ROLE_WIDGET,
				  G_PARAM_READWRITE | G_PARAM_EXPLICIT_NOTIFY);
	widget_props[PROP_CSS_CLASSES] =
		g_param_spec_boxed("css-classes", "CSS classes", "CSS classes", G_TYPE_STRV,
				   G_PARAM_READWRITE);
	widget_props[PROP_CSS_NAME] =
		g_param_spec_string("css-name", "CSS name", "CSS element name", NULL,
				    G_PARAM_READWRITE | G_PARAM_STATIC_NAME);
	g_object_class_install_properties(object_class, N_WIDGET_PROPS, widget_props);

	g_signal_new("destroy", GTK_TYPE_WIDGET, G_SIGNAL_RUN_CLEANUP | G_SIGNAL_NO_RECURSE,
		     0, NULL, NULL, NULL, G_TYPE_NONE, 0);
	g_signal_new("show", GTK_TYPE_WIDGET, G_SIGNAL_RUN_FIRST, 0, NULL, NULL, NULL, G_TYPE_NONE,
		     0);
	g_signal_new("hide", GTK_TYPE_WIDGET, G_SIGNAL_RUN_FIRST, 0, NULL, NULL, NULL, G_TYPE_NONE,
		     0);
	g_signal_new("map", GTK_TYPE_WIDGET, G_SIGNAL_RUN_FIRST, 0, NULL, NULL, NULL, G_TYPE_NONE,
		     0);
	g_signal_new("unmap", GTK_TYPE_WIDGET, G_SIGNAL_RUN_FIRST, 0, NULL, NULL, NULL, G_TYPE_NONE,
		     0);
	g_signal_new("realize", GTK_TYPE_WIDGET, G_SIGNAL_RUN_FIRST, 0, NULL, NULL, NULL,
		     G_TYPE_NONE, 0);
	g_signal_new("unrealize", GTK_TYPE_WIDGET, G_SIGNAL_RUN_FIRST, 0, NULL, NULL, NULL,
		     G_TYPE_NONE, 0);
	g_signal_new("state-flags-changed", GTK_TYPE_WIDGET, G_SIGNAL_RUN_FIRST, 0, NULL, NULL, NULL,
		     G_TYPE_NONE, 1, G_TYPE_UINT);
	g_signal_new("move-focus", GTK_TYPE_WIDGET,
		     G_SIGNAL_RUN_LAST | G_SIGNAL_ACTION,
		     (guint)G_STRUCT_OFFSET(GtkWidgetClass, move_focus),
		     NULL, NULL, NULL, G_TYPE_NONE, 1, G_TYPE_INT);
	g_signal_new("keynav-failed", GTK_TYPE_WIDGET, G_SIGNAL_RUN_LAST,
		     (guint)G_STRUCT_OFFSET(GtkWidgetClass, keynav_failed),
		     g_signal_accumulator_true_handled, NULL, NULL, G_TYPE_BOOLEAN, 1,
		     G_TYPE_INT);
	g_signal_new("query-tooltip", GTK_TYPE_WIDGET, G_SIGNAL_RUN_LAST,
		     (guint)G_STRUCT_OFFSET(GtkWidgetClass, query_tooltip),
		     g_signal_accumulator_true_handled, NULL, NULL, G_TYPE_BOOLEAN, 4,
		     G_TYPE_INT, G_TYPE_INT, G_TYPE_BOOLEAN, G_TYPE_POINTER);
}

static void gtk_widget_init(GtkWidget *self)
{
	GtkWidgetPrivate *priv = dtk_widget_get_priv(self);
	priv->flags = DTK_WIDGET_FLAG_VISIBLE | DTK_WIDGET_FLAG_SENSITIVE |
		      DTK_WIDGET_FLAG_FOCUSABLE | DTK_WIDGET_FLAG_CAN_TARGET |
		      DTK_WIDGET_FLAG_CHILD_VISIBLE;
	priv->direction = GTK_TEXT_DIR_NONE;
	priv->accessible_role = GTK_ACCESSIBLE_ROLE_WIDGET;
	priv->overflow = GTK_OVERFLOW_VISIBLE;
	priv->accessible_role = GTK_ACCESSIBLE_ROLE_WIDGET;
	priv->focus_on_click = TRUE;
	priv->receives_default = FALSE;
	priv->use_underline = FALSE;
	priv->width_request = -1;
	priv->height_request = -1;
	priv->opacity = 1.0;
	priv->halign = GTK_ALIGN_FILL;
	priv->valign = GTK_ALIGN_FILL;
	priv->state_flags = GTK_STATE_FLAG_NORMAL | GTK_STATE_FLAG_DIR_LTR;
	priv->css_classes = g_ptr_array_new_with_free_func(g_free);
	priv->size_groups = NULL;
	priv->css_valid = FALSE;
	priv->css_generation = 0;
	priv->css_style.color = 0xffffffffu;
	priv->css_style.opacity = 1.0f;
	priv->css_style.font_size = 15;
	priv->css_style.icon_size = 16;
	priv->css_style.font_weight = 400;
	priv->css_style.font_italic = FALSE;
	priv->css_style.font_monospace = FALSE;
	GType lm_type = dtk_widget_find_layout_type(G_OBJECT_TYPE(self));
	if (lm_type) {
		GObject *lm = g_object_new(lm_type, "widget", self, NULL);
		priv->layout_manager = GTK_LAYOUT_MANAGER(lm);
	}
	registry_add(self);
}

/* ------------------------------------------------------------------ */
/* Hierarchy                                                           */
/* ------------------------------------------------------------------ */

void dtk_widget_insert_child(GtkWidget *parent, GtkWidget *child, int position)
{
	GtkWidgetPrivate *pp = dtk_widget_get_priv(parent);
	if (position < 0 || position >= (int)g_list_length(pp->children))
		pp->children = g_list_append(pp->children, child);
	else
		pp->children = g_list_insert(pp->children, child, position);
}

void dtk_widget_remove_child(GtkWidget *parent, GtkWidget *child)
{
	GtkWidgetPrivate *pp = dtk_widget_get_priv(parent);
	pp->children = g_list_remove(pp->children, child);
}

GList *dtk_widget_get_children(GtkWidget *widget)
{
	g_return_val_if_fail(GTK_IS_WIDGET(widget), NULL);
	return dtk_widget_get_priv(widget)->children;
}

void dtk_widget_class_set_overlay(GtkWidgetClass *klass, gboolean overlay)
{
	if (!klass)
		return;
	if (!class_overlay_flags)
		class_overlay_flags = g_hash_table_new(g_direct_hash, g_direct_equal);
	if (overlay)
		g_hash_table_insert(class_overlay_flags, klass, GINT_TO_POINTER(1));
	else
		g_hash_table_remove(class_overlay_flags, klass);
}

void dtk_widget_set_overlay_instance(GtkWidget *widget, gboolean overlay)
{
	g_return_if_fail(GTK_IS_WIDGET(widget));
	GtkWidgetPrivate *priv = dtk_widget_get_priv(widget);
	if (overlay)
		priv->flags |= DTK_WIDGET_FLAG_OVERLAY_INSTANCE;
	else
		priv->flags &= ~DTK_WIDGET_FLAG_OVERLAY_INSTANCE;
}

gboolean dtk_widget_is_overlay(GtkWidget *widget)
{
	if (!widget)
		return FALSE;
	if (dtk_widget_get_priv(widget)->flags & DTK_WIDGET_FLAG_OVERLAY_INSTANCE)
		return TRUE;
	if (!class_overlay_flags)
		return FALSE;
	return g_hash_table_contains(class_overlay_flags, GTK_WIDGET_GET_CLASS(widget));
}

void dtk_widget_remove_overlay(GtkWidget *parent, GtkWidget *child)
{
	GtkWidgetPrivate *pp = dtk_widget_get_priv(parent);
	pp->overlays = g_list_remove(pp->overlays, child);
	if (pp->focus_child == child)
		pp->focus_child = NULL;
}

static void widget_map_internal(GtkWidget *widget);

void gtk_widget_set_parent(GtkWidget *widget, GtkWidget *parent)
{
	g_return_if_fail(GTK_IS_WIDGET(widget));
	g_return_if_fail(GTK_IS_WIDGET(parent));
	GtkWidgetPrivate *priv = dtk_widget_get_priv(widget);
	if (priv->parent == parent)
		return;
	if (priv->parent != NULL) {
		g_warning("gtk_widget_set_parent: widget '%s' already has a parent",
			  G_OBJECT_TYPE_NAME(widget));
		return;
	}
	/* Sinks a floating reference; otherwise takes a new reference. */
	g_object_ref_sink(widget);
	priv->parent = parent;
	if (dtk_widget_is_overlay(widget)) {
		GtkWidgetPrivate *pp = dtk_widget_get_priv(parent);
		pp->overlays = g_list_append(pp->overlays, widget);
	} else {
		dtk_widget_insert_child(parent, widget, -1);
	}
	dtk_widget_style_invalidate_subtree(widget);
	/* A child added to an already realized/mapped tree must follow that
	 * state immediately, just like upstream GTK; otherwise dynamically
	 * appended rows/tiles stay unmapped and never render. */
	if (gtk_widget_get_realized(parent))
		gtk_widget_realize(widget);
	if (gtk_widget_get_mapped(parent) &&
	    (priv->flags & DTK_WIDGET_FLAG_VISIBLE) &&
	    (priv->flags & DTK_WIDGET_FLAG_CHILD_VISIBLE))
		widget_map_internal(widget);
	dtk_widget_queue_resize_up(parent);
	gtk_widget_queue_draw(parent);
	dtk_widget_action_context_changed(widget);
}

void gtk_widget_unparent(GtkWidget *widget)
{
	g_return_if_fail(GTK_IS_WIDGET(widget));
	GtkWidgetPrivate *priv = dtk_widget_get_priv(widget);
	GtkWidget *parent = priv->parent;
	if (!parent)
		return;
	gboolean overlay = dtk_widget_is_overlay(widget);
	/* Drop window focus if it points inside this subtree before the
	 * subtree can be finalized. */
	GtkWindow *focus_window = dtk_widget_get_window(widget);
	if (focus_window) {
		GtkWidget *focus = gtk_window_get_focus(focus_window);
		for (GtkWidget *w = focus; w; w = dtk_widget_get_priv(w)->parent) {
			if (w == widget) {
				gtk_window_set_focus(focus_window, NULL);
				break;
			}
		}
	}
	if (overlay && GTK_IS_POPOVER(widget))
		dtk_popover_widget_unparented(GTK_POPOVER(widget));
	if (overlay && GTK_IS_WINDOW(parent))
		dtk_window_sheet_unparented(GTK_WINDOW(parent), widget);
	if (priv->flags & DTK_WIDGET_FLAG_MAPPED)
		gtk_widget_unmap(widget);
	if (priv->flags & DTK_WIDGET_FLAG_REALIZED)
		gtk_widget_unrealize(widget);
	if (overlay)
		dtk_widget_remove_overlay(parent, widget);
	else
		dtk_widget_remove_child(parent, widget);
	GtkWidgetPrivate *pp = dtk_widget_get_priv(parent);
	if (pp->focus_child == widget)
		pp->focus_child = NULL;
	priv->parent = NULL;
#ifdef DTK_ENABLE_SHELL
	dtk_shell_widget_unparented(widget, parent);
#endif
	gtk_widget_set_child_visible(widget, TRUE);
	dtk_widget_style_invalidate_subtree(widget);
	dtk_widget_queue_resize_up(parent);
	gtk_widget_queue_draw(parent);
	dtk_widget_action_context_changed(widget);
	g_object_unref(widget);
}

/* Child / sibling iteration and reordering. */
GtkWidget *gtk_widget_get_first_child(GtkWidget *widget)
{
	g_return_val_if_fail(GTK_IS_WIDGET(widget), NULL);
	GtkWidgetPrivate *priv = dtk_widget_get_priv(widget);
	return priv->children ? priv->children->data : NULL;
}

GtkWidget *gtk_widget_get_last_child(GtkWidget *widget)
{
	g_return_val_if_fail(GTK_IS_WIDGET(widget), NULL);
	GtkWidgetPrivate *priv = dtk_widget_get_priv(widget);
	return priv->children ? g_list_last(priv->children)->data : NULL;
}

GtkWidget *gtk_widget_get_next_sibling(GtkWidget *widget)
{
	g_return_val_if_fail(GTK_IS_WIDGET(widget), NULL);
	GtkWidgetPrivate *priv = dtk_widget_get_priv(widget);
	if (!priv->parent || dtk_widget_is_overlay(widget))
		return NULL;
	GtkWidgetPrivate *pp = dtk_widget_get_priv(priv->parent);
	GList *link = g_list_find(pp->children, widget);
	return link && link->next ? link->next->data : NULL;
}

GtkWidget *gtk_widget_get_prev_sibling(GtkWidget *widget)
{
	g_return_val_if_fail(GTK_IS_WIDGET(widget), NULL);
	GtkWidgetPrivate *priv = dtk_widget_get_priv(widget);
	if (!priv->parent || dtk_widget_is_overlay(widget))
		return NULL;
	GtkWidgetPrivate *pp = dtk_widget_get_priv(priv->parent);
	GList *link = g_list_find(pp->children, widget);
	return link && link->prev ? link->prev->data : NULL;
}

GtkWidget *gtk_widget_get_ancestor(GtkWidget *widget, GType widget_type)
{
	g_return_val_if_fail(GTK_IS_WIDGET(widget), NULL);
	for (GtkWidget *w = dtk_widget_get_priv(widget)->parent; w;
	     w = dtk_widget_get_priv(w)->parent) {
		if (G_TYPE_CHECK_INSTANCE_TYPE(w, widget_type))
			return w;
	}
	return NULL;
}

gboolean gtk_widget_is_ancestor(GtkWidget *widget, GtkWidget *ancestor)
{
	g_return_val_if_fail(GTK_IS_WIDGET(widget), FALSE);
	g_return_val_if_fail(GTK_IS_WIDGET(ancestor), FALSE);
	for (GtkWidget *w = dtk_widget_get_priv(widget)->parent; w;
	     w = dtk_widget_get_priv(w)->parent) {
		if (w == ancestor)
			return TRUE;
	}
	return FALSE;
}

static void widget_reorder_child(GtkWidget *widget, GtkWidget *parent, GtkWidget *sibling,
				 gboolean before)
{
	g_return_if_fail(GTK_IS_WIDGET(widget));
	g_return_if_fail(GTK_IS_WIDGET(parent));
	GtkWidgetPrivate *priv = dtk_widget_get_priv(widget);
	if (priv->parent != NULL && priv->parent != parent) {
		g_warning("gtk_widget_insert_: widget '%s' already has a different parent",
			  G_OBJECT_TYPE_NAME(widget));
		return;
	}
	if (dtk_widget_is_overlay(widget)) {
		g_warning("gtk_widget_insert_: cannot reorder overlay widget");
		return;
	}
	if (sibling && dtk_widget_get_priv(sibling)->parent != parent) {
		g_warning("gtk_widget_insert_: sibling has wrong parent");
		return;
	}
	if (priv->parent == NULL)
		gtk_widget_set_parent(widget, parent);
	GtkWidgetPrivate *pp = dtk_widget_get_priv(parent);
	pp->children = g_list_remove(pp->children, widget);
	int pos = -1;
	if (sibling) {
		GList *link = g_list_find(pp->children, sibling);
		int idx = link ? (int)g_list_position(pp->children, link) : -1;
		if (idx < 0)
			idx = (int)g_list_length(pp->children);
		pos = before ? idx : idx + 1;
	} else {
		/* Upstream semantics: insert_before(w, parent, NULL) appends at the
		 * end; insert_after(w, parent, NULL) prepends at the beginning. */
		pos = before ? (int)g_list_length(pp->children) : 0;
	}
	dtk_widget_insert_child(parent, widget, pos);
	dtk_widget_queue_resize_up(parent);
	gtk_widget_queue_draw(parent);
}

void gtk_widget_insert_before(GtkWidget *widget, GtkWidget *parent, GtkWidget *next_sibling)
{
	widget_reorder_child(widget, parent, next_sibling, TRUE);
}

void gtk_widget_insert_after(GtkWidget *widget, GtkWidget *parent, GtkWidget *previous_sibling)
{
	widget_reorder_child(widget, parent, previous_sibling, FALSE);
}

GtkWidget *gtk_widget_get_parent(GtkWidget *widget)
{
	g_return_val_if_fail(GTK_IS_WIDGET(widget), NULL);
	return dtk_widget_get_priv(widget)->parent;
}

static GtkWidget *dtk_widget_get_root_widget(GtkWidget *widget)
{
	GtkWidget *top = widget;
	while (top) {
		GtkWidget *parent = dtk_widget_get_priv(top)->parent;
		if (!parent)
			break;
		top = parent;
	}
	return top;
}

GtkRoot *gtk_widget_get_root(GtkWidget *widget)
{
	g_return_val_if_fail(GTK_IS_WIDGET(widget), NULL);
	GtkWidget *top = dtk_widget_get_root_widget(widget);
	return top && GTK_IS_ROOT(top) ? GTK_ROOT(top) : NULL;
}

GtkNative *gtk_widget_get_native(GtkWidget *widget)
{
	g_return_val_if_fail(GTK_IS_WIDGET(widget), NULL);
	GtkWidget *top = dtk_widget_get_root_widget(widget);
	return top && GTK_IS_NATIVE(top) ? GTK_NATIVE(top) : NULL;
}

GtkWindow *dtk_widget_get_window(GtkWidget *widget)
{
	GtkWidget *top = widget ? dtk_widget_get_root_widget(widget) : NULL;
	return top && GTK_IS_WINDOW(top) ? GTK_WINDOW(top) : NULL;
}

void dtk_widget_get_root_offset(GtkWidget *widget, int *x, int *y)
{
	int ox = 0, oy = 0;
	for (GtkWidget *w = widget; w; w = dtk_widget_get_priv(w)->parent) {
		GtkWidgetPrivate *priv = dtk_widget_get_priv(w);
		ox += priv->allocation.x;
		oy += priv->allocation.y;
	}
	if (x)
		*x = ox;
	if (y)
		*y = oy;
}

/* ------------------------------------------------------------------ */
/* Realize / map                                                       */
/* ------------------------------------------------------------------ */

static void gtk_widget_default_size_allocate(GtkWidget *widget, int width, int height, int baseline)
{
	GtkWidgetPrivate *priv = dtk_widget_get_priv(widget);
	if (priv->layout_manager)
		gtk_layout_manager_allocate(priv->layout_manager, widget, width, height, baseline);
}

static void gtk_widget_default_measure(GtkWidget *widget, GtkOrientation orientation, int for_size,
				       int *minimum, int *natural, int *minimum_baseline,
				       int *natural_baseline)
{
	GtkWidgetPrivate *priv = dtk_widget_get_priv(widget);
	if (priv->layout_manager) {
		gtk_layout_manager_measure(priv->layout_manager, widget, orientation, for_size,
					   minimum, natural, minimum_baseline, natural_baseline);
		return;
	}
	if (minimum)
		*minimum = 0;
	if (natural)
		*natural = 0;
	if (minimum_baseline)
		*minimum_baseline = -1;
	if (natural_baseline)
		*natural_baseline = -1;
}

static GtkSizeRequestMode gtk_widget_default_get_request_mode(GtkWidget *widget)
{
	GtkWidgetPrivate *priv = dtk_widget_get_priv(widget);
	if (priv->layout_manager)
		return gtk_layout_manager_get_request_mode(priv->layout_manager);
	return GTK_SIZE_REQUEST_CONSTANT_SIZE;
}

static gboolean gtk_widget_default_grab_focus(GtkWidget *widget)
{
	GtkWindow *window = dtk_widget_get_window(widget);
	if (!window || !gtk_widget_get_visible(widget) || !gtk_widget_is_sensitive(widget))
		return FALSE;
	gtk_window_set_focus(window, widget);
	return TRUE;
}

static gboolean gtk_widget_default_focus(GtkWidget *widget, GtkDirectionType direction)
{
	(void)widget;
	(void)direction;
	return FALSE;
}

static gboolean gtk_widget_default_contains(GtkWidget *widget, double x, double y)
{
	GtkWidgetPrivate *priv = dtk_widget_get_priv(widget);
	if (!(priv->flags & DTK_WIDGET_FLAG_VISIBLE) ||
	    !(priv->flags & DTK_WIDGET_FLAG_CHILD_VISIBLE))
		return FALSE;
	return x >= 0 && y >= 0 && x < priv->allocation.width && y < priv->allocation.height;
}

static void gtk_widget_default_compute_expand(GtkWidget *widget, gboolean *hexpand, gboolean *vexpand)
{
	(void)widget;
	(void)hexpand;
	(void)vexpand;
}

static void gtk_widget_default_root(GtkWidget *widget) { (void)widget; }
static void gtk_widget_default_unroot(GtkWidget *widget) { (void)widget; }
static void gtk_widget_default_realize(GtkWidget *widget) { (void)widget; }
static void gtk_widget_default_unrealize(GtkWidget *widget) { (void)widget; }
static void gtk_widget_default_direction_changed(GtkWidget *widget, GtkTextDirection previous)
{
	(void)widget;
	(void)previous;
}
static void gtk_widget_default_move_focus(GtkWidget *widget, GtkDirectionType direction)
{
	(void)widget;
	(void)direction;
}
static gboolean gtk_widget_default_mnemonic_activate(GtkWidget *widget, gboolean group_cycling)
{
	(void)widget;
	(void)group_cycling;
	return FALSE;
}
static gboolean gtk_widget_default_query_tooltip(GtkWidget *widget, int x, int y, gboolean keyboard,
						 GtkTooltip *tooltip)
{
	(void)x;
	(void)y;
	(void)keyboard;
	GtkWidgetPrivate *priv = dtk_widget_get_priv(widget);
	const char *markup = gtk_widget_get_tooltip_markup(widget);
	if (priv->has_tooltip && markup && *markup) {
		gtk_tooltip_set_markup(tooltip, markup);
		return TRUE;
	}
	const char *text = gtk_widget_get_tooltip_text(widget);
	if (priv->has_tooltip && text && *text) {
		gtk_tooltip_set_text(tooltip, text);
		return TRUE;
	}
	return FALSE;
}
static gboolean gtk_widget_default_keynav_failed(GtkWidget *widget, GtkDirectionType direction)
{
	(void)widget;
	(void)direction;
	return FALSE;
}
static void gtk_widget_default_state_flags_changed(GtkWidget *widget, GtkStateFlags previous)
{
	(void)widget;
	(void)previous;
}
static void gtk_widget_default_css_changed(GtkWidget *widget, gpointer change)
{
	(void)widget;
	(void)change;
}
static void gtk_widget_default_system_setting_changed(GtkWidget *widget, GtkSystemSetting setting)
{
	(void)widget;
	(void)setting;
}

void gtk_widget_realize(GtkWidget *widget)
{
	g_return_if_fail(GTK_IS_WIDGET(widget));
	GtkWidgetPrivate *priv = dtk_widget_get_priv(widget);
	if (priv->flags & DTK_WIDGET_FLAG_REALIZED)
		return;
	priv->flags |= DTK_WIDGET_FLAG_REALIZED;
	GtkWidgetClass *klass = GTK_WIDGET_GET_CLASS(widget);
	if (klass->realize)
		klass->realize(widget);
	g_signal_emit_by_name(widget, "realize");
	for (GList *l = priv->children; l; l = l->next)
		gtk_widget_realize(l->data);
}

void gtk_widget_unrealize(GtkWidget *widget)
{
	g_return_if_fail(GTK_IS_WIDGET(widget));
	GtkWidgetPrivate *priv = dtk_widget_get_priv(widget);
	if (!(priv->flags & DTK_WIDGET_FLAG_REALIZED))
		return;
	if (priv->flags & DTK_WIDGET_FLAG_MAPPED)
		gtk_widget_unmap(widget);
	for (GList *l = priv->children; l; l = l->next)
		gtk_widget_unrealize(l->data);
	dtk_widget_tick_clear(widget);
	GtkWidgetClass *klass = GTK_WIDGET_GET_CLASS(widget);
	if (klass->unrealize)
		klass->unrealize(widget);
	priv->flags &= ~DTK_WIDGET_FLAG_REALIZED;
	g_signal_emit_by_name(widget, "unrealize");
}

gboolean gtk_widget_get_realized(GtkWidget *widget)
{
	g_return_val_if_fail(GTK_IS_WIDGET(widget), FALSE);
	return (dtk_widget_get_priv(widget)->flags & DTK_WIDGET_FLAG_REALIZED) != 0;
}

static void widget_map_internal(GtkWidget *widget)
{
	GtkWidgetPrivate *priv = dtk_widget_get_priv(widget);
	if (!(priv->flags & DTK_WIDGET_FLAG_REALIZED) ||
	    !(priv->flags & DTK_WIDGET_FLAG_VISIBLE) ||
	    !(priv->flags & DTK_WIDGET_FLAG_CHILD_VISIBLE))
		return;
	if (priv->flags & DTK_WIDGET_FLAG_MAPPED)
		return;
	priv->flags |= DTK_WIDGET_FLAG_MAPPED;
	GtkWidgetClass *klass = GTK_WIDGET_GET_CLASS(widget);
	if (klass->map)
		klass->map(widget);
	g_signal_emit_by_name(widget, "map");
	dtk_widget_tick_attach(widget);
	for (GList *l = priv->children; l; l = l->next)
		widget_map_internal(l->data);
}

void gtk_widget_map(GtkWidget *widget)
{
	g_return_if_fail(GTK_IS_WIDGET(widget));
	widget_map_internal(widget);
}

static void widget_unmap_internal(GtkWidget *widget)
{
	GtkWidgetPrivate *priv = dtk_widget_get_priv(widget);
	if (!(priv->flags & DTK_WIDGET_FLAG_MAPPED))
		return;
	for (GList *l = priv->children; l; l = l->next)
		widget_unmap_internal(l->data);
	dtk_widget_tick_detach(widget);
	priv->flags &= ~DTK_WIDGET_FLAG_MAPPED;
	dtk_widget_reset_controllers(widget);
	GtkWidgetClass *klass = GTK_WIDGET_GET_CLASS(widget);
	if (klass->unmap)
		klass->unmap(widget);
	g_signal_emit_by_name(widget, "unmap");
}

void gtk_widget_unmap(GtkWidget *widget)
{
	g_return_if_fail(GTK_IS_WIDGET(widget));
	widget_unmap_internal(widget);
}

gboolean gtk_widget_get_mapped(GtkWidget *widget)
{
	g_return_val_if_fail(GTK_IS_WIDGET(widget), FALSE);
	return (dtk_widget_get_priv(widget)->flags & DTK_WIDGET_FLAG_MAPPED) != 0;
}

/* ------------------------------------------------------------------ */
/* Basic properties                                                    */
/* ------------------------------------------------------------------ */

void gtk_widget_set_visible(GtkWidget *widget, gboolean visible)
{
	g_return_if_fail(GTK_IS_WIDGET(widget));
	GtkWidgetPrivate *priv = dtk_widget_get_priv(widget);
	gboolean was = (priv->flags & DTK_WIDGET_FLAG_VISIBLE) != 0;
	if (was == (visible != FALSE))
		return;
	if (visible) {
		priv->flags |= DTK_WIDGET_FLAG_VISIBLE;
		g_signal_emit_by_name(widget, "show");
		GtkWidget *parent = priv->parent;
		if (parent && gtk_widget_get_realized(parent) &&
		    !gtk_widget_get_realized(widget))
			gtk_widget_realize(widget);
		if (parent && gtk_widget_get_mapped(parent))
			widget_map_internal(widget);
	} else {
		gtk_widget_queue_draw(widget);
		widget_unmap_internal(widget);
		priv->flags &= ~DTK_WIDGET_FLAG_VISIBLE;
		g_signal_emit_by_name(widget, "hide");
	}
	if (priv->parent)
		gtk_widget_queue_resize(priv->parent);
	if (widget_props[PROP_VISIBLE])
		g_object_notify_by_pspec(G_OBJECT(widget), widget_props[PROP_VISIBLE]);
}

gboolean gtk_widget_get_visible(GtkWidget *widget)
{
	g_return_val_if_fail(GTK_IS_WIDGET(widget), FALSE);
	return (dtk_widget_get_priv(widget)->flags & DTK_WIDGET_FLAG_VISIBLE) != 0;
}

void gtk_widget_set_child_visible(GtkWidget *widget, gboolean child_visible)
{
	g_return_if_fail(GTK_IS_WIDGET(widget));
	GtkWidgetPrivate *priv = dtk_widget_get_priv(widget);
	gboolean value = child_visible != FALSE;
	gboolean was = (priv->flags & DTK_WIDGET_FLAG_CHILD_VISIBLE) != 0;
	if (was == value)
		return;
	if (value)
		priv->flags |= DTK_WIDGET_FLAG_CHILD_VISIBLE;
	else
		priv->flags &= ~DTK_WIDGET_FLAG_CHILD_VISIBLE;
	GtkWidget *parent = priv->parent;
	if (parent && gtk_widget_get_mapped(parent)) {
		if (value && gtk_widget_get_visible(widget))
			widget_map_internal(widget);
		else
			widget_unmap_internal(widget);
	}
	if (parent) {
		gtk_widget_queue_resize(parent);
		gtk_widget_queue_draw(parent);
	}
	if (widget_props[PROP_CHILD_VISIBLE])
		g_object_notify_by_pspec(G_OBJECT(widget), widget_props[PROP_CHILD_VISIBLE]);
}

gboolean gtk_widget_get_child_visible(GtkWidget *widget)
{
	g_return_val_if_fail(GTK_IS_WIDGET(widget), FALSE);
	return (dtk_widget_get_priv(widget)->flags & DTK_WIDGET_FLAG_CHILD_VISIBLE) != 0;
}

gboolean gtk_widget_should_layout(GtkWidget *widget)
{
	g_return_val_if_fail(GTK_IS_WIDGET(widget), FALSE);
	GtkWidgetPrivate *priv = dtk_widget_get_priv(widget);
	if (!(priv->flags & DTK_WIDGET_FLAG_VISIBLE) ||
	    !(priv->flags & DTK_WIDGET_FLAG_CHILD_VISIBLE))
		return FALSE;
	if (dtk_widget_is_overlay(widget))
		return FALSE;
	return TRUE;
}

gboolean gtk_widget_is_visible(GtkWidget *widget)
{
	g_return_val_if_fail(GTK_IS_WIDGET(widget), FALSE);
	for (GtkWidget *w = widget; w; w = dtk_widget_get_priv(w)->parent) {
		if (!(dtk_widget_get_priv(w)->flags & DTK_WIDGET_FLAG_VISIBLE))
			return FALSE;
	}
	return TRUE;
}

void gtk_widget_show(GtkWidget *widget)
{
	gtk_widget_set_visible(widget, TRUE);
}

void gtk_widget_hide(GtkWidget *widget)
{
	gtk_widget_set_visible(widget, FALSE);
}

void gtk_widget_set_sensitive(GtkWidget *widget, gboolean sensitive)
{
	g_return_if_fail(GTK_IS_WIDGET(widget));
	GtkWidgetPrivate *priv = dtk_widget_get_priv(widget);
	gboolean was = (priv->flags & DTK_WIDGET_FLAG_SENSITIVE) != 0;
	if (was == (sensitive != FALSE))
		return;
	GtkStateFlags prev = gtk_widget_get_state_flags(widget);
	if (sensitive)
		priv->flags |= DTK_WIDGET_FLAG_SENSITIVE;
	else
		priv->flags &= ~DTK_WIDGET_FLAG_SENSITIVE;
	if (!sensitive) {
		priv->state_flags &= ~(GTK_STATE_FLAG_PRELIGHT | GTK_STATE_FLAG_ACTIVE);
	}
	GtkWidgetClass *klass = GTK_WIDGET_GET_CLASS(widget);
	if (klass->state_flags_changed)
		klass->state_flags_changed(widget, prev);
	dtk_widget_style_invalidate_subtree(widget);
	gtk_widget_queue_draw(widget);
	if (widget_props[PROP_SENSITIVE])
		g_object_notify_by_pspec(G_OBJECT(widget), widget_props[PROP_SENSITIVE]);
}

gboolean gtk_widget_get_sensitive(GtkWidget *widget)
{
	g_return_val_if_fail(GTK_IS_WIDGET(widget), FALSE);
	return (dtk_widget_get_priv(widget)->flags & DTK_WIDGET_FLAG_SENSITIVE) != 0;
}

gboolean gtk_widget_is_sensitive(GtkWidget *widget)
{
	g_return_val_if_fail(GTK_IS_WIDGET(widget), FALSE);
	for (GtkWidget *w = widget; w; w = dtk_widget_get_priv(w)->parent) {
		if (!(dtk_widget_get_priv(w)->flags & DTK_WIDGET_FLAG_SENSITIVE))
			return FALSE;
	}
	return TRUE;
}

void gtk_widget_set_can_focus(GtkWidget *widget, gboolean can_focus)
{
	g_return_if_fail(GTK_IS_WIDGET(widget));
	GtkWidgetPrivate *priv = dtk_widget_get_priv(widget);
	gboolean was = (priv->flags & DTK_WIDGET_FLAG_CAN_FOCUS) != 0;
	can_focus = can_focus != FALSE;
	if (was == can_focus)
		return;
	if (can_focus)
		priv->flags |= DTK_WIDGET_FLAG_CAN_FOCUS;
	else
		priv->flags &= ~DTK_WIDGET_FLAG_CAN_FOCUS;
	if (widget_props[PROP_CAN_FOCUS])
		g_object_notify_by_pspec(G_OBJECT(widget), widget_props[PROP_CAN_FOCUS]);
}

gboolean gtk_widget_get_can_focus(GtkWidget *widget)
{
	g_return_val_if_fail(GTK_IS_WIDGET(widget), FALSE);
	return (dtk_widget_get_priv(widget)->flags & DTK_WIDGET_FLAG_CAN_FOCUS) != 0;
}

void gtk_widget_set_focusable(GtkWidget *widget, gboolean focusable)
{
	g_return_if_fail(GTK_IS_WIDGET(widget));
	GtkWidgetPrivate *priv = dtk_widget_get_priv(widget);
	gboolean was = (priv->flags & DTK_WIDGET_FLAG_FOCUSABLE) != 0;
	focusable = focusable != FALSE;
	if (was == focusable)
		return;
	if (focusable)
		priv->flags |= DTK_WIDGET_FLAG_FOCUSABLE;
	else
		priv->flags &= ~DTK_WIDGET_FLAG_FOCUSABLE;
	if (widget_props[PROP_FOCUSABLE])
		g_object_notify_by_pspec(G_OBJECT(widget), widget_props[PROP_FOCUSABLE]);
}

gboolean gtk_widget_get_focusable(GtkWidget *widget)
{
	g_return_val_if_fail(GTK_IS_WIDGET(widget), FALSE);
	return (dtk_widget_get_priv(widget)->flags & DTK_WIDGET_FLAG_FOCUSABLE) != 0;
}

void gtk_widget_set_can_target(GtkWidget *widget, gboolean can_target)
{
	g_return_if_fail(GTK_IS_WIDGET(widget));
	GtkWidgetPrivate *priv = dtk_widget_get_priv(widget);
	gboolean was = (priv->flags & DTK_WIDGET_FLAG_CAN_TARGET) != 0;
	can_target = can_target != FALSE;
	if (was == can_target)
		return;
	if (can_target)
		priv->flags |= DTK_WIDGET_FLAG_CAN_TARGET;
	else
		priv->flags &= ~DTK_WIDGET_FLAG_CAN_TARGET;
	if (widget_props[PROP_CAN_TARGET])
		g_object_notify_by_pspec(G_OBJECT(widget), widget_props[PROP_CAN_TARGET]);
}

gboolean gtk_widget_get_can_target(GtkWidget *widget)
{
	g_return_val_if_fail(GTK_IS_WIDGET(widget), FALSE);
	return (dtk_widget_get_priv(widget)->flags & DTK_WIDGET_FLAG_CAN_TARGET) != 0;
}

gboolean gtk_widget_grab_focus(GtkWidget *widget)
{
	g_return_val_if_fail(GTK_IS_WIDGET(widget), FALSE);
	GtkWindow *window = dtk_widget_get_window(widget);
	if (!window || !gtk_widget_get_visible(widget) || !gtk_widget_is_sensitive(widget))
		return FALSE;
	GtkWidgetClass *klass = GTK_WIDGET_GET_CLASS(widget);
	if (klass->grab_focus)
		return klass->grab_focus(widget);
	gtk_window_set_focus(window, widget);
	return TRUE;
}

gboolean gtk_widget_has_focus(GtkWidget *widget)
{
	g_return_val_if_fail(GTK_IS_WIDGET(widget), FALSE);
	GtkWindow *window = dtk_widget_get_window(widget);
	return window && dtk_window_get_priv(window)->focus_widget == widget;
}

/* ------------------------------------------------------------------ */
/* Event controllers                                                   */
/* ------------------------------------------------------------------ */

void gtk_widget_add_controller(GtkWidget *widget, GtkEventController *controller)
{
	g_return_if_fail(GTK_IS_WIDGET(widget));
	g_return_if_fail(GTK_IS_EVENT_CONTROLLER(controller));
	g_return_if_fail(gtk_event_controller_get_widget(controller) == NULL);
	GtkWidgetPrivate *priv = dtk_widget_get_priv(widget);
	dtk_event_controller_attach_widget(controller, widget);
	priv->controllers = g_list_prepend(priv->controllers, controller);
}

void gtk_widget_remove_controller(GtkWidget *widget, GtkEventController *controller)
{
	g_return_if_fail(GTK_IS_WIDGET(widget));
	g_return_if_fail(GTK_IS_EVENT_CONTROLLER(controller));
	g_return_if_fail(gtk_event_controller_get_widget(controller) == widget);
	GtkWidgetPrivate *priv = dtk_widget_get_priv(widget);
	GList *link = g_list_find(priv->controllers, controller);
	if (!link)
		return;
	priv->controllers = g_list_delete_link(priv->controllers, link);
	dtk_event_controller_detach_widget(controller);
	g_object_unref(controller);
}

/* ------------------------------------------------------------------ */
/* CSS classes and color                                               */
/* ------------------------------------------------------------------ */

static const char *css_name_for_type(GType type)
{
	for (GType t = type; t; t = g_type_parent(t)) {
		gpointer klass = g_type_class_peek(t);
		const char *name = css_name_from_class_table(klass);
		if (name)
			return name;
	}
	return "widget";
}

void gtk_widget_set_css_name(GtkWidget *widget, const char *name)
{
	g_return_if_fail(GTK_IS_WIDGET(widget));
	GtkWidgetPrivate *priv = dtk_widget_get_priv(widget);
	if (g_strcmp0(priv->css_name, name) == 0)
		return;
	g_free(priv->css_name);
	priv->css_name = g_strdup(name);
	dtk_widget_style_invalidate_subtree(widget);
}

void gtk_widget_set_name(GtkWidget *widget, const char *name)
{
	g_return_if_fail(GTK_IS_WIDGET(widget));
	GtkWidgetPrivate *priv = dtk_widget_get_priv(widget);
	if (g_strcmp0(priv->name, name) == 0)
		return;
	g_free(priv->name);
	priv->name = g_strdup(name);
	dtk_widget_style_invalidate_subtree(widget);
}

const char *gtk_widget_get_name(GtkWidget *widget)
{
	g_return_val_if_fail(GTK_IS_WIDGET(widget), NULL);
	GtkWidgetPrivate *priv = dtk_widget_get_priv(widget);
	/* Matches upstream GTK4: fall back to the GObject type name; only an
	 * explicitly set name is used as CSS id (`#name`). */
	if (priv->name)
		return priv->name;
	return G_OBJECT_TYPE_NAME(widget);
}

static gboolean invalidate_style_subtree_rec(GtkWidget *widget)
{
	GtkWidgetPrivate *priv = dtk_widget_get_priv(widget);
	if (!priv->css_valid)
		return FALSE;
	if (priv->css_transition)
		dtk_widget_css_transition_clear(widget);
	/* Rendered shadow layers stay cached: widget_paint_shadow_kind checks
	 * the shadow style signature/size and re-renders only when it changes. */
	priv->css_valid = FALSE;
	for (GList *l = priv->children; l; l = l->next)
		invalidate_style_subtree_rec(l->data);
	return TRUE;
}

static void queue_draw_invalidated_subtree(GtkWidget *widget)
{
	gtk_widget_queue_draw(widget);
	GtkWidgetPrivate *priv = dtk_widget_get_priv(widget);
	for (GList *l = priv->children; l; l = l->next)
		queue_draw_invalidated_subtree(l->data);
}

void dtk_widget_style_invalidate_subtree(GtkWidget *widget)
{
	if (!widget || !GTK_IS_WIDGET(widget))
		return;
	gboolean invalidated = invalidate_style_subtree_rec(widget);
	dtk_widget_queue_resize_up(widget);
	/* Style invalidation only affects this widget and its descendants;
	 * repaint their allocations instead of the whole toplevel. */
	if (invalidated)
		queue_draw_invalidated_subtree(widget);
	else
		gtk_widget_queue_draw(widget);
}

void dtk_widget_style_theme_changed(void)
{
	if (!live_widgets || g_hash_table_size(live_widgets) == 0)
		return;
	GHashTable *roots = g_hash_table_new(g_direct_hash, g_direct_equal);
	GHashTableIter iter;
	gpointer key = NULL, value = NULL;
	g_hash_table_iter_init(&iter, live_widgets);
	while (g_hash_table_iter_next(&iter, &key, &value)) {
		GtkWidget *widget = key;
		GtkWidgetPrivate *priv = dtk_widget_get_priv(widget);
		priv->css_valid = FALSE;
		GtkWidget *root = widget;
		while (gtk_widget_get_parent(root))
			root = gtk_widget_get_parent(root);
		g_hash_table_insert(roots, root, root);
	}
	g_hash_table_iter_init(&iter, roots);
	while (g_hash_table_iter_next(&iter, &key, &value)) {
		GtkWidget *root = key;
		dtk_widget_queue_resize_up(root);
		gtk_widget_queue_draw(root);
	}
	g_hash_table_unref(roots);
}

const char *gtk_widget_class_get_css_name(GtkWidgetClass *widget_class)
{
	g_return_val_if_fail(widget_class != NULL, "widget");
	const char *name = css_name_from_class_table(widget_class);
	if (name)
		return name;
	return css_name_for_type(G_TYPE_FROM_CLASS(widget_class));
}

const char *gtk_widget_get_css_name(GtkWidget *widget)
{
	g_return_val_if_fail(GTK_IS_WIDGET(widget), "widget");
	return dtk_widget_get_css_name_fast(widget);
}

/* Internal hot-path variant without the runtime type check. */
const char *dtk_widget_get_css_name_fast(GtkWidget *widget)
{
	GtkWidgetPrivate *priv = dtk_widget_get_priv(widget);
	if (priv->css_name)
		return priv->css_name;
	if (!priv->css_name_resolved)
		priv->css_name_resolved = css_name_for_type(G_OBJECT_TYPE(widget));
	return priv->css_name_resolved;
}

void gtk_widget_add_css_class(GtkWidget *widget, const char *css_class)
{
	g_return_if_fail(GTK_IS_WIDGET(widget));
	g_return_if_fail(css_class != NULL);
	if (gtk_widget_has_css_class(widget, css_class))
		return;
	GtkWidgetPrivate *priv = dtk_widget_get_priv(widget);
	g_ptr_array_add(priv->css_classes, g_strdup(css_class));
	dtk_widget_style_invalidate_subtree(widget);
}

void gtk_widget_remove_css_class(GtkWidget *widget, const char *css_class)
{
	g_return_if_fail(GTK_IS_WIDGET(widget));
	g_return_if_fail(css_class != NULL);
	GtkWidgetPrivate *priv = dtk_widget_get_priv(widget);
	for (guint i = 0; i < priv->css_classes->len; i++) {
		if (strcmp(g_ptr_array_index(priv->css_classes, i), css_class) == 0) {
			g_ptr_array_remove_index(priv->css_classes, i);
			dtk_widget_style_invalidate_subtree(widget);
			return;
		}
	}
}

gboolean gtk_widget_has_css_class(GtkWidget *widget, const char *css_class)
{
	g_return_val_if_fail(GTK_IS_WIDGET(widget), FALSE);
	g_return_val_if_fail(css_class != NULL, FALSE);
	GtkWidgetPrivate *priv = dtk_widget_get_priv(widget);
	for (guint i = 0; i < priv->css_classes->len; i++) {
		if (strcmp(g_ptr_array_index(priv->css_classes, i), css_class) == 0)
			return TRUE;
	}
	return FALSE;
}

void gtk_widget_get_color(GtkWidget *widget, GdkRGBA *color)
{
	g_return_if_fail(color != NULL);
	guint32 argb = 0xffffffffu;
	if (widget && GTK_IS_WIDGET(widget))
		argb = dtk_widget_get_css_style(widget)->color;
	*color = dtk_rgba_from_argb(argb);
}

GdkDisplay *gtk_widget_get_display(GtkWidget *widget)
{
	g_return_val_if_fail(GTK_IS_WIDGET(widget), NULL);
	GtkWindow *window = dtk_widget_get_window(widget);
	if (!window)
		return gdk_display_get_default();
	GtkWindowPrivate *wp = dtk_window_get_priv(window);
	if (wp->surface)
		return gdk_surface_get_display(wp->surface);
	return gdk_display_get_default();
}

GdkFrameClock *gtk_widget_get_frame_clock(GtkWidget *widget)
{
	g_return_val_if_fail(GTK_IS_WIDGET(widget), NULL);
	GtkWindow *window = dtk_widget_get_window(widget);
	if (!window)
		return NULL;
	GdkSurface *surface = dtk_window_get_surface(window);
	return surface ? gdk_surface_get_frame_clock(surface) : NULL;
}

/* ------------------------------------------------------------------ */
/* Layout                                                              */
/* ------------------------------------------------------------------ */

void gtk_widget_queue_draw(GtkWidget *widget)
{
	g_return_if_fail(GTK_IS_WIDGET(widget));
	GtkWindow *window = dtk_widget_get_window(widget);
	if (!window)
		return;
	GtkWindowPrivate *wp = dtk_window_get_priv(window);
	if (!wp->surface || wp->destroyed || gdk_surface_is_destroyed(wp->surface))
		return;
	int ox = 0, oy = 0;
	dtk_widget_get_root_offset(widget, &ox, &oy);
	GdkRectangle rect = { ox, oy, gtk_widget_get_width(widget), gtk_widget_get_height(widget) };
	if (rect.width <= 0 || rect.height <= 0) {
		rect = (GdkRectangle){ 0, 0, gdk_surface_get_width(wp->surface),
				       gdk_surface_get_height(wp->surface) };
	} else {
		GtkWidgetPrivate *priv = dtk_widget_get_priv(widget);
		/* Avoid forcing a style recomputation (and ancestor cascade)
		 * while damage is being collected; use the cached style when
		 * invalid and let paint recompute it lazily. */
		const DtkCssStyle *style = priv->css_valid ?
						   dtk_widget_get_css_style(widget) :
						   &priv->css_style;
		int sl = 0, st = 0, sr = 0, sb = 0;
		dtk_css_shadow_extents(style, &sl, &st, &sr, &sb);
		rect.x -= sl;
		rect.y -= st;
		rect.width += sl + sr;
		rect.height += st + sb;
	}
	dtk_gdk_surface_add_damage(wp->surface, &rect);
	wp->needs_paint = TRUE;
	gdk_surface_queue_render(wp->surface);
}

static gboolean size_group_resize_propagation;

void dtk_widget_queue_resize_up(GtkWidget *widget)
{
	GtkWidget *w = widget;
	while (w) {
		GtkWidgetPrivate *priv = dtk_widget_get_priv(w);
		priv->flags |= DTK_WIDGET_FLAG_NEEDS_LAYOUT;
		w = priv->parent;
	}
	GtkWindow *window = dtk_widget_get_window(widget);
	if (window)
		dtk_window_request_layout(window);
	if (size_group_resize_propagation)
		return;
	GtkWidgetPrivate *wp = dtk_widget_get_priv(widget);
	if (!wp->size_groups)
		return;
	size_group_resize_propagation = TRUE;
	for (GSList *g = wp->size_groups; g; g = g->next) {
		GSList *members = dtk_size_group_peek_widgets(g->data);
		for (GSList *m = members; m; m = m->next) {
			GtkWidget *other = m->data;
			if (other && other != widget && GTK_IS_WIDGET(other))
				dtk_widget_queue_resize_up(other);
		}
	}
	size_group_resize_propagation = FALSE;
}

void dtk_widget_add_size_group(GtkWidget *widget, GtkSizeGroup *group)
{
	GtkWidgetPrivate *priv = dtk_widget_get_priv(widget);
	if (!g_slist_find(priv->size_groups, group))
		priv->size_groups = g_slist_append(priv->size_groups, group);
}

void dtk_widget_remove_size_group(GtkWidget *widget, GtkSizeGroup *group)
{
	GtkWidgetPrivate *priv = dtk_widget_get_priv(widget);
	priv->size_groups = g_slist_remove(priv->size_groups, group);
}

void gtk_widget_queue_resize(GtkWidget *widget)
{
	g_return_if_fail(GTK_IS_WIDGET(widget));
	dtk_widget_queue_resize_up(widget);
}

void gtk_widget_queue_allocate(GtkWidget *widget)
{
	g_return_if_fail(GTK_IS_WIDGET(widget));
	dtk_widget_queue_resize_up(widget);
}

void dtk_widget_queue_draw_up(GtkWidget *widget)
{
	gtk_widget_queue_draw(widget);
}

/* Snapshot culling region used during GtkWindow paint: children whose
 * root-space allocation does not intersect the current damage are left
 * out of the render-node tree (their pixels are preserved in the target). */
static const DtkRegion *snapshot_damage_region;

void dtk_widget_set_snapshot_damage(const DtkRegion *damage)
{
	snapshot_damage_region = damage;
}

const DtkRegion *dtk_widget_get_snapshot_damage(void)
{
	return snapshot_damage_region;
}

static GHashTable *size_group_measure_skips;

static gboolean size_group_measure_is_skipped(GtkWidget *widget)
{
	if (!size_group_measure_skips)
		return FALSE;
	gsize count = GPOINTER_TO_SIZE(g_hash_table_lookup(size_group_measure_skips, widget));
	return count > 0;
}

static void size_group_measure_skip_inc(GtkWidget *widget)
{
	if (!size_group_measure_skips)
		size_group_measure_skips = g_hash_table_new(g_direct_hash, g_direct_equal);
	gsize count = GPOINTER_TO_SIZE(g_hash_table_lookup(size_group_measure_skips, widget));
	g_hash_table_replace(size_group_measure_skips, widget,
			     GSIZE_TO_POINTER(count + 1));
}

static void size_group_measure_skip_dec(GtkWidget *widget)
{
	if (!size_group_measure_skips)
		return;
	gsize count = GPOINTER_TO_SIZE(g_hash_table_lookup(size_group_measure_skips, widget));
	if (count <= 1)
		g_hash_table_remove(size_group_measure_skips, widget);
	else
		g_hash_table_replace(size_group_measure_skips, widget,
				     GSIZE_TO_POINTER(count - 1));
}

void gtk_widget_measure(GtkWidget *widget, GtkOrientation orientation, int for_size, int *minimum,
			int *natural, int *minimum_baseline, int *natural_baseline)
{
	g_return_if_fail(GTK_IS_WIDGET(widget));
	GtkWidgetPrivate *priv = dtk_widget_get_priv(widget);
	int min = 0, nat = 0, min_b = -1, nat_b = -1;
	if (!(priv->flags & DTK_WIDGET_FLAG_VISIBLE) ||
	    !(priv->flags & DTK_WIDGET_FLAG_CHILD_VISIBLE)) {
		if (minimum)
			*minimum = 0;
		if (natural)
			*natural = 0;
		if (minimum_baseline)
			*minimum_baseline = -1;
		if (natural_baseline)
			*natural_baseline = -1;
		return;
	}
	const DtkCssStyle *css = dtk_widget_get_css_style(widget);
	int margin_start = priv->margin_start + (css ? css->margin_left : 0);
	int margin_end = priv->margin_end + (css ? css->margin_right : 0);
	int margin_top = priv->margin_top + (css ? css->margin_top : 0);
	int margin_bottom = priv->margin_bottom + (css ? css->margin_bottom : 0);
	/* for_size is the space offered to the widget including its margins;
	 * the widget content (and height-for-width computation) sees the space
	 * remaining after margins on the constrained axis. */
	int content_for = for_size;
	if (for_size >= 0) {
		int margin_along = orientation == GTK_ORIENTATION_HORIZONTAL ?
					   margin_top + margin_bottom :
					   margin_start + margin_end;
		content_for = for_size - margin_along;
		if (content_for < 0)
			content_for = 0;
	}
	GtkWidgetClass *klass = GTK_WIDGET_GET_CLASS(widget);
	if (klass->measure) {
		klass->measure(widget, orientation, content_for, &min, &nat, &min_b, &nat_b);
	} else if (priv->layout_manager) {
		gtk_layout_manager_measure(priv->layout_manager, widget, orientation, content_for,
					   &min, &nat, &min_b, &nat_b);
	}
	if (min < 0)
		min = 0;
	if (nat < min)
		nat = min;
	int request = orientation == GTK_ORIENTATION_HORIZONTAL ? priv->width_request :
							       priv->height_request;
	if (request >= 0) {
		if (min < request)
			min = request;
		if (nat < min)
			nat = min;
	}
	if (orientation == GTK_ORIENTATION_HORIZONTAL) {
		min += margin_start + margin_end;
		nat += margin_start + margin_end;
	} else {
		min += margin_top + margin_bottom;
		nat += margin_top + margin_bottom;
	}
	if (priv->size_groups && !size_group_measure_is_skipped(widget)) {
		size_group_measure_skip_inc(widget);
		for (GSList *g = priv->size_groups; g; g = g->next) {
			GtkSizeGroup *group = g->data;
			if (!dtk_size_group_affects(group, orientation))
				continue;
			int gmin = min, gnat = nat;
			for (GSList *m = dtk_size_group_peek_widgets(group); m; m = m->next) {
				GtkWidget *other = m->data;
				if (!other || other == widget || !GTK_IS_WIDGET(other))
					continue;
				size_group_measure_skip_inc(other);
				int omin = 0, onat = 0;
				gtk_widget_measure(other, orientation, content_for, &omin, &onat,
						   NULL, NULL);
				size_group_measure_skip_dec(other);
				if (omin > gmin)
					gmin = omin;
				if (onat > gnat)
					gnat = onat;
			}
			if (gmin > min)
				min = gmin;
			if (gnat > nat)
				nat = gnat;
		}
		size_group_measure_skip_dec(widget);
		if (nat < min)
			nat = min;
	}
	if (minimum)
		*minimum = min;
	if (natural)
		*natural = nat;
	if (minimum_baseline)
		*minimum_baseline = min_b;
	if (natural_baseline)
		*natural_baseline = nat_b;
}

void gtk_widget_get_preferred_size(GtkWidget *widget, GtkRequisition *minimum_size,
				   GtkRequisition *natural_size)
{
	g_return_if_fail(GTK_IS_WIDGET(widget));
	int min_w = 0, nat_w = 0, min_h = 0, nat_h = 0;
	gtk_widget_measure(widget, GTK_ORIENTATION_HORIZONTAL, -1, &min_w, &nat_w, NULL, NULL);
	gtk_widget_measure(widget, GTK_ORIENTATION_VERTICAL, -1, &min_h, &nat_h, NULL, NULL);
	if (minimum_size)
		*minimum_size = (GtkRequisition){ min_w, min_h };
	if (natural_size)
		*natural_size = (GtkRequisition){ nat_w, nat_h };
}

void gtk_widget_size_allocate(GtkWidget *widget, const GtkAllocation *allocation, int baseline)
{
	g_return_if_fail(GTK_IS_WIDGET(widget));
	g_return_if_fail(allocation != NULL);
	GtkWidgetPrivate *priv = dtk_widget_get_priv(widget);
	priv->allocation = *allocation;
	GtkWidgetClass *klass = GTK_WIDGET_GET_CLASS(widget);
	if (klass->size_allocate)
		klass->size_allocate(widget, allocation->width, allocation->height, baseline);
	else if (priv->layout_manager)
		gtk_layout_manager_allocate(priv->layout_manager, widget, allocation->width,
					    allocation->height, baseline);
}

void gtk_widget_allocate(GtkWidget *widget, int width, int height, int baseline,
			 GskTransform *transform)
{
	g_return_if_fail(GTK_IS_WIDGET(widget));
	(void)transform;
	GtkWidgetPrivate *priv = dtk_widget_get_priv(widget);
	priv->allocation.width = width;
	priv->allocation.height = height;
	GtkWidgetClass *klass = GTK_WIDGET_GET_CLASS(widget);
	if (klass->size_allocate)
		klass->size_allocate(widget, width, height, baseline);
	else if (priv->layout_manager)
		gtk_layout_manager_allocate(priv->layout_manager, widget, width, height, baseline);
}

void dtk_widget_layout_child(GtkWidget *parent, GtkWidget *child, int x, int y, int width,
			     int height, int baseline)
{
	(void)parent;
	GtkWidgetPrivate *cp = dtk_widget_get_priv(child);
	const DtkCssStyle *css = dtk_widget_get_css_style(child);
	int margin_start = cp->margin_start + (css ? css->margin_left : 0);
	int margin_end = cp->margin_end + (css ? css->margin_right : 0);
	int margin_top = cp->margin_top + (css ? css->margin_top : 0);
	int margin_bottom = cp->margin_bottom + (css ? css->margin_bottom : 0);
	GdkRectangle rect;
	rect.x = x + margin_start;
	rect.y = y + margin_top;
	rect.width = width - margin_start - margin_end;
	rect.height = height - margin_top - margin_bottom;
	if (rect.width < 0)
		rect.width = 0;
	if (rect.height < 0)
		rect.height = 0;
	gtk_widget_size_allocate(child, &rect, baseline);
}

int gtk_widget_get_width(GtkWidget *widget)
{
	g_return_val_if_fail(GTK_IS_WIDGET(widget), 0);
	return dtk_widget_get_priv(widget)->allocation.width;
}

int gtk_widget_get_height(GtkWidget *widget)
{
	g_return_val_if_fail(GTK_IS_WIDGET(widget), 0);
	return dtk_widget_get_priv(widget)->allocation.height;
}

void gtk_widget_get_allocation(GtkWidget *widget, GtkAllocation *allocation)
{
	g_return_if_fail(GTK_IS_WIDGET(widget));
	g_return_if_fail(allocation != NULL);
	*allocation = dtk_widget_get_priv(widget)->allocation;
}

static gboolean widget_is_ancestor(GtkWidget *ancestor, GtkWidget *widget)
{
	for (GtkWidget *w = widget; w; w = dtk_widget_get_priv(w)->parent)
		if (w == ancestor)
			return TRUE;
	return FALSE;
}

gboolean gtk_widget_compute_bounds(const GtkWidget *widget, const GtkWidget *target,
				   graphene_rect_t *out_bounds)
{
	g_return_val_if_fail(widget != NULL, FALSE);
	g_return_val_if_fail(out_bounds != NULL, FALSE);
	GtkWidget *w = (GtkWidget *)(void *)widget;
	GtkWidget *t = (GtkWidget *)(void *)target;
	if (t && !widget_is_ancestor(t, w))
		return FALSE;
	int wx = 0, wy = 0, tx = 0, ty = 0;
	dtk_widget_get_root_offset(w, &wx, &wy);
	if (t)
		dtk_widget_get_root_offset(t, &tx, &ty);
	*out_bounds = GRAPHENE_RECT_INIT((float)(wx - tx), (float)(wy - ty),
					 (float)gtk_widget_get_width(w),
					 (float)gtk_widget_get_height(w));
	return TRUE;
}

gboolean gtk_widget_compute_point(const GtkWidget *widget, const GtkWidget *target,
				  const graphene_point_t *point, graphene_point_t *out_point)
{
	g_return_val_if_fail(widget != NULL, FALSE);
	g_return_val_if_fail(point != NULL, FALSE);
	g_return_val_if_fail(out_point != NULL, FALSE);
	GtkWidget *w = (GtkWidget *)(void *)widget;
	GtkWidget *t = (GtkWidget *)(void *)target;
	if (t && !widget_is_ancestor(t, w))
		return FALSE;
	int wx = 0, wy = 0, tx = 0, ty = 0;
	dtk_widget_get_root_offset(w, &wx, &wy);
	if (t)
		dtk_widget_get_root_offset(t, &tx, &ty);
	*out_point = GRAPHENE_POINT_INIT(point->x + (float)(wx - tx),
					 point->y + (float)(wy - ty));
	return TRUE;
}

gboolean gtk_widget_compute_transform(GtkWidget *widget, GtkWidget *target,
				      graphene_matrix_t *out_transform)
{
	g_return_val_if_fail(GTK_IS_WIDGET(widget), FALSE);
	g_return_val_if_fail(GTK_IS_WIDGET(target), FALSE);
	g_return_val_if_fail(out_transform != NULL, FALSE);
	memset(out_transform, 0, sizeof(*out_transform));
	for (guint i = 0; i < 4; i++)
		out_transform->value[i * 4 + i] = 1.0f;
	return TRUE;
}

GtkSizeRequestMode gtk_widget_get_request_mode(GtkWidget *widget)
{
	g_return_val_if_fail(GTK_IS_WIDGET(widget), GTK_SIZE_REQUEST_CONSTANT_SIZE);
	GtkWidgetClass *klass = GTK_WIDGET_GET_CLASS(widget);
	if (klass->get_request_mode)
		return klass->get_request_mode(widget);
	GtkWidgetPrivate *priv = dtk_widget_get_priv(widget);
	if (priv->layout_manager)
		return gtk_layout_manager_get_request_mode(priv->layout_manager);
	return GTK_SIZE_REQUEST_CONSTANT_SIZE;
}

void gtk_widget_set_hexpand(GtkWidget *widget, gboolean expand)
{
	g_return_if_fail(GTK_IS_WIDGET(widget));
	GtkWidgetPrivate *priv = dtk_widget_get_priv(widget);
	gboolean was_set = (priv->flags & DTK_WIDGET_FLAG_HEXPAND_SET) != 0;
	gboolean was = (priv->flags & DTK_WIDGET_FLAG_HEXPAND) != 0;
	if (expand)
		priv->flags |= DTK_WIDGET_FLAG_HEXPAND;
	else
		priv->flags &= ~DTK_WIDGET_FLAG_HEXPAND;
	priv->flags |= DTK_WIDGET_FLAG_HEXPAND_SET;
	if (was != (expand != FALSE) || !was_set) {
		if (was != (expand != FALSE))
			g_object_notify_by_pspec(G_OBJECT(widget), widget_props[PROP_HEXPAND]);
		if (!was_set)
			g_object_notify_by_pspec(G_OBJECT(widget),
						 widget_props[PROP_HEXPAND_SET]);
	}
	if (priv->parent)
		gtk_widget_queue_resize(priv->parent);
}

gboolean gtk_widget_get_hexpand(GtkWidget *widget)
{
	g_return_val_if_fail(GTK_IS_WIDGET(widget), FALSE);
	return (dtk_widget_get_priv(widget)->flags & DTK_WIDGET_FLAG_HEXPAND) != 0;
}

gboolean gtk_widget_get_hexpand_set(GtkWidget *widget)
{
	g_return_val_if_fail(GTK_IS_WIDGET(widget), FALSE);
	return (dtk_widget_get_priv(widget)->flags & DTK_WIDGET_FLAG_HEXPAND_SET) != 0;
}

void gtk_widget_set_hexpand_set(GtkWidget *widget, gboolean set)
{
	g_return_if_fail(GTK_IS_WIDGET(widget));
	GtkWidgetPrivate *priv = dtk_widget_get_priv(widget);
	gboolean was = (priv->flags & DTK_WIDGET_FLAG_HEXPAND_SET) != 0;
	if (was == (set != FALSE))
		return;
	if (set)
		priv->flags |= DTK_WIDGET_FLAG_HEXPAND_SET;
	else
		priv->flags &= ~DTK_WIDGET_FLAG_HEXPAND_SET;
	g_object_notify_by_pspec(G_OBJECT(widget), widget_props[PROP_HEXPAND_SET]);
	if (priv->parent)
		gtk_widget_queue_resize(priv->parent);
}

void gtk_widget_set_vexpand(GtkWidget *widget, gboolean expand)
{
	g_return_if_fail(GTK_IS_WIDGET(widget));
	GtkWidgetPrivate *priv = dtk_widget_get_priv(widget);
	gboolean was_set = (priv->flags & DTK_WIDGET_FLAG_VEXPAND_SET) != 0;
	gboolean was = (priv->flags & DTK_WIDGET_FLAG_VEXPAND) != 0;
	if (expand)
		priv->flags |= DTK_WIDGET_FLAG_VEXPAND;
	else
		priv->flags &= ~DTK_WIDGET_FLAG_VEXPAND;
	priv->flags |= DTK_WIDGET_FLAG_VEXPAND_SET;
	if (was != (expand != FALSE) || !was_set) {
		if (was != (expand != FALSE))
			g_object_notify_by_pspec(G_OBJECT(widget), widget_props[PROP_VEXPAND]);
		if (!was_set)
			g_object_notify_by_pspec(G_OBJECT(widget),
						 widget_props[PROP_VEXPAND_SET]);
	}
	if (priv->parent)
		gtk_widget_queue_resize(priv->parent);
}

gboolean gtk_widget_get_vexpand(GtkWidget *widget)
{
	g_return_val_if_fail(GTK_IS_WIDGET(widget), FALSE);
	return (dtk_widget_get_priv(widget)->flags & DTK_WIDGET_FLAG_VEXPAND) != 0;
}

gboolean gtk_widget_get_vexpand_set(GtkWidget *widget)
{
	g_return_val_if_fail(GTK_IS_WIDGET(widget), FALSE);
	return (dtk_widget_get_priv(widget)->flags & DTK_WIDGET_FLAG_VEXPAND_SET) != 0;
}

void gtk_widget_set_vexpand_set(GtkWidget *widget, gboolean set)
{
	g_return_if_fail(GTK_IS_WIDGET(widget));
	GtkWidgetPrivate *priv = dtk_widget_get_priv(widget);
	gboolean was = (priv->flags & DTK_WIDGET_FLAG_VEXPAND_SET) != 0;
	if (was == (set != FALSE))
		return;
	if (set)
		priv->flags |= DTK_WIDGET_FLAG_VEXPAND_SET;
	else
		priv->flags &= ~DTK_WIDGET_FLAG_VEXPAND_SET;
	g_object_notify_by_pspec(G_OBJECT(widget), widget_props[PROP_VEXPAND_SET]);
	if (priv->parent)
		gtk_widget_queue_resize(priv->parent);
}

void gtk_widget_set_halign(GtkWidget *widget, GtkAlign align)
{
	g_return_if_fail(GTK_IS_WIDGET(widget));
	GtkWidgetPrivate *priv = dtk_widget_get_priv(widget);
	if (priv->halign == align)
		return;
	priv->halign = align;
	if (priv->parent)
		gtk_widget_queue_resize(priv->parent);
}

GtkAlign gtk_widget_get_halign(GtkWidget *widget)
{
	g_return_val_if_fail(GTK_IS_WIDGET(widget), GTK_ALIGN_FILL);
	return dtk_widget_get_priv(widget)->halign;
}

void gtk_widget_set_valign(GtkWidget *widget, GtkAlign align)
{
	g_return_if_fail(GTK_IS_WIDGET(widget));
	GtkWidgetPrivate *priv = dtk_widget_get_priv(widget);
	if (priv->valign == align)
		return;
	priv->valign = align;
	if (priv->parent)
		gtk_widget_queue_resize(priv->parent);
}

GtkAlign gtk_widget_get_valign(GtkWidget *widget)
{
	g_return_val_if_fail(GTK_IS_WIDGET(widget), GTK_ALIGN_FILL);
	return dtk_widget_get_priv(widget)->valign;
}

void gtk_widget_set_size_request(GtkWidget *widget, int width, int height)
{
	g_return_if_fail(GTK_IS_WIDGET(widget));
	GtkWidgetPrivate *priv = dtk_widget_get_priv(widget);
	priv->width_request = width;
	priv->height_request = height;
	if (priv->parent)
		gtk_widget_queue_resize(priv->parent);
	else
		dtk_widget_queue_resize_up(widget);
}

#define DEFINE_MARGIN_SETTER(name_, field_) \
	void gtk_widget_set_##name_(GtkWidget *widget, int margin) \
	{ \
		g_return_if_fail(GTK_IS_WIDGET(widget)); \
		GtkWidgetPrivate *priv = dtk_widget_get_priv(widget); \
		if (priv->field_ == margin) \
			return; \
		priv->field_ = margin; \
		if (priv->parent) \
			gtk_widget_queue_resize(priv->parent); \
	} \
	int gtk_widget_get_##name_(GtkWidget *widget) \
	{ \
		g_return_val_if_fail(GTK_IS_WIDGET(widget), 0); \
		return dtk_widget_get_priv(widget)->field_; \
	}

DEFINE_MARGIN_SETTER(margin_start, margin_start)
DEFINE_MARGIN_SETTER(margin_end, margin_end)
DEFINE_MARGIN_SETTER(margin_top, margin_top)
DEFINE_MARGIN_SETTER(margin_bottom, margin_bottom)

void gtk_widget_set_opacity(GtkWidget *widget, double opacity)
{
	g_return_if_fail(GTK_IS_WIDGET(widget));
	GtkWidgetPrivate *priv = dtk_widget_get_priv(widget);
	if (opacity < 0.0)
		opacity = 0.0;
	if (opacity > 1.0)
		opacity = 1.0;
	priv->opacity = (float)opacity;
	gtk_widget_queue_draw(widget);
}

double gtk_widget_get_opacity(GtkWidget *widget)
{
	g_return_val_if_fail(GTK_IS_WIDGET(widget), 0.0);
	return dtk_widget_get_priv(widget)->opacity;
}

/* ------------------------------------------------------------------ */
/* Hit testing and state                                               */
/* ------------------------------------------------------------------ */

gboolean gtk_widget_contains(GtkWidget *widget, double x, double y)
{
	g_return_val_if_fail(GTK_IS_WIDGET(widget), FALSE);
	GtkWidgetPrivate *priv = dtk_widget_get_priv(widget);
	if (!(priv->flags & DTK_WIDGET_FLAG_VISIBLE) ||
	    !(priv->flags & DTK_WIDGET_FLAG_CHILD_VISIBLE))
		return FALSE;
	if (x < 0 || y < 0 || x >= priv->allocation.width || y >= priv->allocation.height)
		return FALSE;
	GtkWidgetClass *klass = GTK_WIDGET_GET_CLASS(widget);
	if (klass->contains)
		return klass->contains(widget, x, y);
	return TRUE;
}

GtkWidget *gtk_widget_pick(GtkWidget *widget, double x, double y, GtkPickFlags flags)
{
	g_return_val_if_fail(GTK_IS_WIDGET(widget), NULL);
	GtkWidgetPrivate *priv = dtk_widget_get_priv(widget);
	if (!(priv->flags & DTK_WIDGET_FLAG_VISIBLE) ||
	    !(priv->flags & DTK_WIDGET_FLAG_CHILD_VISIBLE))
		return NULL;
	if (x < 0 || y < 0 || x >= priv->allocation.width || y >= priv->allocation.height)
		return NULL;
	GtkWidgetClass *klass = GTK_WIDGET_GET_CLASS(widget);
	if (klass->contains && !klass->contains(widget, x, y))
		return NULL;
	for (GList *l = g_list_last(priv->children); l; l = l->prev) {
		GtkWidget *child = l->data;
		GtkWidgetPrivate *cp = dtk_widget_get_priv(child);
		if (!(cp->flags & DTK_WIDGET_FLAG_VISIBLE) ||
		    !(cp->flags & DTK_WIDGET_FLAG_CHILD_VISIBLE))
			continue;
		double cx = x - cp->allocation.x;
		double cy = y - cp->allocation.y;
		if (cx < 0 || cy < 0 || cx >= cp->allocation.width ||
		    cy >= cp->allocation.height)
			continue;
		GtkWidget *res = gtk_widget_pick(child, cx, cy, flags);
		if (res)
			return res;
	}
	if (!(priv->flags & DTK_WIDGET_FLAG_CAN_TARGET) &&
	    !(flags & GTK_PICK_NON_TARGETABLE))
		return NULL;
	if (!(priv->flags & DTK_WIDGET_FLAG_SENSITIVE) && !(flags & GTK_PICK_INSENSITIVE))
		return NULL;
	return widget;
}

static void dtk_widget_style_invalidate_self(GtkWidget *widget)
{
	GtkWidgetPrivate *priv = dtk_widget_get_priv(widget);
	if (!priv->css_valid)
		return;
	if (priv->css_transition)
		dtk_widget_css_transition_clear(widget);
	priv->css_valid = FALSE;
	dtk_widget_queue_resize_up(widget);
	gtk_widget_queue_draw(widget);
}

void gtk_widget_set_state_flags(GtkWidget *widget, GtkStateFlags flags, gboolean clear)
{
	g_return_if_fail(GTK_IS_WIDGET(widget));
	GtkWidgetPrivate *priv = dtk_widget_get_priv(widget);
	GtkStateFlags prev = gtk_widget_get_state_flags(widget);
	flags &= ~GTK_STATE_FLAG_INSENSITIVE;
	if (clear)
		priv->state_flags &= ~flags;
	else
		priv->state_flags |= flags;
	GtkStateFlags now = gtk_widget_get_state_flags(widget);
	if (now == prev)
		return;
	GtkWidgetClass *klass = GTK_WIDGET_GET_CLASS(widget);
	if (klass->state_flags_changed)
		klass->state_flags_changed(widget, prev);
	g_signal_emit_by_name(widget, "state-flags-changed", (guint)now);
	GtkStateFlags changed = prev ^ now;
	if (dtk_css_state_flags_affect_style(changed)) {
		if (dtk_css_state_flags_affect_descendants(changed))
			dtk_widget_style_invalidate_subtree(widget);
		else
			dtk_widget_style_invalidate_self(widget);
	}
	gtk_widget_queue_draw(widget);
}

void gtk_widget_unset_state_flags(GtkWidget *widget, GtkStateFlags flags)
{
	gtk_widget_set_state_flags(widget, flags, TRUE);
}

GtkStateFlags gtk_widget_get_state_flags(GtkWidget *widget)
{
	g_return_val_if_fail(GTK_IS_WIDGET(widget), GTK_STATE_FLAG_NORMAL);
	GtkWidgetPrivate *priv = dtk_widget_get_priv(widget);
	GtkStateFlags flags = priv->state_flags;
	if (!(priv->flags & DTK_WIDGET_FLAG_SENSITIVE) || !gtk_widget_is_sensitive(widget))
		flags |= GTK_STATE_FLAG_INSENSITIVE;
	/* Backdrop is inherited from the toplevel so child widgets such as
	 * headerbar contents can match :backdrop selectors like upstream GTK. */
	if (!(flags & GTK_STATE_FLAG_BACKDROP)) {
		for (GtkWidget *p = priv->parent; p; p = dtk_widget_get_priv(p)->parent) {
			if (dtk_widget_get_priv(p)->state_flags & GTK_STATE_FLAG_BACKDROP) {
				flags |= GTK_STATE_FLAG_BACKDROP;
				break;
			}
		}
	}
	return flags;
}

/* ------------------------------------------------------------------ */
/* Snapshot                                                            */
/* ------------------------------------------------------------------ */

void dtk_widget_snapshot(GtkWidget *widget, GtkSnapshot *snapshot)
{
	g_return_if_fail(GTK_IS_WIDGET(widget));
	GtkWidgetClass *klass = GTK_WIDGET_GET_CLASS(widget);
	if (klass->snapshot)
		klass->snapshot(widget, snapshot);
}

void gtk_widget_snapshot_child(GtkWidget *widget, GtkWidget *child, GtkSnapshot *snapshot)
{
	(void)widget;
	g_return_if_fail(GTK_IS_WIDGET(child));
	g_return_if_fail(GDK_IS_SNAPSHOT(snapshot));
	if (!gtk_widget_get_visible(child) || !gtk_widget_get_child_visible(child))
		return;
	int w = gtk_widget_get_width(child);
	int h = gtk_widget_get_height(child);
	if (w <= 0 || h <= 0)
		return;
	GtkWidgetPrivate *cp = dtk_widget_get_priv(child);
	const DtkCssStyle *css = dtk_widget_get_css_style(child);
	int shadow_l = 0, shadow_t = 0, shadow_r = 0, shadow_b = 0;
	dtk_css_shadow_extents(css, &shadow_l, &shadow_t, &shadow_r, &shadow_b);
	int clip_x = cp->allocation.x - shadow_l;
	int clip_y = cp->allocation.y - shadow_t;
	int clip_w = w + shadow_l + shadow_r;
	int clip_h = h + shadow_t + shadow_b;
	if (snapshot_damage_region) {
		int ox = 0, oy = 0;
		dtk_widget_get_root_offset(child, &ox, &oy);
		DtkRect rect = { ox - shadow_l, oy - shadow_t, clip_w, clip_h };
		if (!dtk_region_intersects_rect(snapshot_damage_region, &rect))
			return;
	}
	float opacity = cp->opacity * css->opacity;
	if (opacity <= 0.0f)
		return;
	gtk_snapshot_save(snapshot);
	if (opacity < 1.0f)
		gtk_snapshot_push_opacity(snapshot, opacity);
	gboolean allow_overflow = gtk_widget_has_css_class(child, "preferences-group");
	if (!allow_overflow)
		gtk_snapshot_push_clip(snapshot,
				       &GRAPHENE_RECT_INIT((float)clip_x,
									    (float)clip_y,
									    (float)clip_w,
									    (float)clip_h));
	gtk_snapshot_translate(snapshot,
			       &GRAPHENE_POINT_INIT(cp->allocation.x,
								      cp->allocation.y));
	dtk_widget_snapshot(child, snapshot);
	if (!allow_overflow)
		gtk_snapshot_pop(snapshot);
	if (opacity < 1.0f)
		gtk_snapshot_pop(snapshot);
	gtk_snapshot_restore(snapshot);
}

void dtk_widget_snapshot_children(GtkWidget *widget, GtkSnapshot *snapshot)
{
	GtkWidgetPrivate *priv = dtk_widget_get_priv(widget);
	for (GList *l = priv->children; l; l = l->next)
		gtk_widget_snapshot_child(widget, l->data, snapshot);
}

gboolean dtk_widget_compute_expand(GtkWidget *widget, GtkOrientation orientation)
{
	GtkWidgetPrivate *priv = dtk_widget_get_priv(widget);
	gboolean hexp_set = (priv->flags & DTK_WIDGET_FLAG_HEXPAND_SET) != 0;
	gboolean vexp_set = (priv->flags & DTK_WIDGET_FLAG_VEXPAND_SET) != 0;
	gboolean hexp = (priv->flags & DTK_WIDGET_FLAG_HEXPAND) != 0;
	gboolean vexp = (priv->flags & DTK_WIDGET_FLAG_VEXPAND) != 0;
	GtkWidgetClass *klass = GTK_WIDGET_GET_CLASS(widget);
	if (klass->compute_expand && !(hexp_set && vexp_set)) {
		gboolean ch = hexp, cv = vexp;
		klass->compute_expand(widget, &ch, &cv);
		if (!hexp_set)
			hexp = ch;
		if (!vexp_set)
			vexp = cv;
	}
	return orientation == GTK_ORIENTATION_HORIZONTAL ? hexp : vexp;
}

/* ================================================================== */
/* Interaction/menu-foundation helpers                                 */
/* ================================================================== */

/* ---- Tooltips ---------------------------------------------------- */

static char *tooltip_escape_text(const char *text)
{
	if (!text)
		return NULL;
	GString *out = g_string_new(NULL);
	for (const char *p = text; *p; p++) {
		switch (*p) {
		case '&': g_string_append(out, "&amp;"); break;
		case '<': g_string_append(out, "&lt;"); break;
		case '>': g_string_append(out, "&gt;"); break;
		case '"': g_string_append(out, "&quot;"); break;
		case '\'': g_string_append(out, "&apos;"); break;
		default: g_string_append_c(out, *p); break;
		}
	}
	return g_string_free(out, FALSE);
}

static char *tooltip_strip_markup(const char *markup)
{
	if (!markup)
		return NULL;
	GString *out = g_string_new(NULL);
	gboolean in_tag = FALSE;
	for (const char *p = markup; *p; p++) {
		if (*p == '<') {
			in_tag = TRUE;
			continue;
		}
		if (*p == '>') {
			in_tag = FALSE;
			continue;
		}
		if (!in_tag)
			g_string_append_c(out, *p);
	}
	return g_string_free(out, FALSE);
}

void gtk_widget_set_tooltip_text(GtkWidget *widget, const char *text)
{
	g_return_if_fail(GTK_IS_WIDGET(widget));
	GtkWidgetPrivate *priv = dtk_widget_get_priv(widget);
	if (text && !*text)
		text = NULL;
	if (g_strcmp0(priv->tooltip_text, text) == 0 && priv->has_tooltip == (text != NULL))
		return;
	g_free(priv->tooltip_text);
	g_free(priv->tooltip_markup);
	priv->tooltip_text = g_strdup(text);
	priv->tooltip_markup = text ? tooltip_escape_text(text) : NULL;
	priv->has_tooltip = text != NULL;
	if (widget_props[PROP_TOOLTIP_TEXT]) {
		g_object_notify_by_pspec(G_OBJECT(widget), widget_props[PROP_TOOLTIP_TEXT]);
		g_object_notify_by_pspec(G_OBJECT(widget), widget_props[PROP_TOOLTIP_MARKUP]);
		g_object_notify_by_pspec(G_OBJECT(widget), widget_props[PROP_HAS_TOOLTIP]);
	}
	dtk_window_tooltip_changed(widget);
}

const char *gtk_widget_get_tooltip_text(GtkWidget *widget)
{
	g_return_val_if_fail(GTK_IS_WIDGET(widget), NULL);
	return dtk_widget_get_priv(widget)->tooltip_text;
}

void gtk_widget_set_tooltip_markup(GtkWidget *widget, const char *markup)
{
	g_return_if_fail(GTK_IS_WIDGET(widget));
	GtkWidgetPrivate *priv = dtk_widget_get_priv(widget);
	if (markup && !*markup)
		markup = NULL;
	if (g_strcmp0(priv->tooltip_markup, markup) == 0 &&
	    priv->has_tooltip == (markup != NULL))
		return;
	g_free(priv->tooltip_markup);
	g_free(priv->tooltip_text);
	priv->tooltip_markup = g_strdup(markup);
	priv->tooltip_text = tooltip_strip_markup(markup);
	priv->has_tooltip = markup != NULL;
	if (widget_props[PROP_TOOLTIP_TEXT]) {
		g_object_notify_by_pspec(G_OBJECT(widget), widget_props[PROP_TOOLTIP_TEXT]);
		g_object_notify_by_pspec(G_OBJECT(widget), widget_props[PROP_TOOLTIP_MARKUP]);
		g_object_notify_by_pspec(G_OBJECT(widget), widget_props[PROP_HAS_TOOLTIP]);
	}
	dtk_window_tooltip_changed(widget);
}

const char *gtk_widget_get_tooltip_markup(GtkWidget *widget)
{
	g_return_val_if_fail(GTK_IS_WIDGET(widget), NULL);
	return dtk_widget_get_priv(widget)->tooltip_markup;
}

void gtk_widget_set_has_tooltip(GtkWidget *widget, gboolean has_tooltip)
{
	g_return_if_fail(GTK_IS_WIDGET(widget));
	GtkWidgetPrivate *priv = dtk_widget_get_priv(widget);
	gboolean value = has_tooltip != FALSE;
	if (priv->has_tooltip == value)
		return;
	priv->has_tooltip = value;
	dtk_window_tooltip_changed(widget);
	if (widget_props[PROP_HAS_TOOLTIP])
		g_object_notify_by_pspec(G_OBJECT(widget), widget_props[PROP_HAS_TOOLTIP]);
}

gboolean gtk_widget_get_has_tooltip(GtkWidget *widget)
{
	g_return_val_if_fail(GTK_IS_WIDGET(widget), FALSE);
	return dtk_widget_get_priv(widget)->has_tooltip;
}

void gtk_widget_trigger_tooltip_query(GtkWidget *widget)
{
	g_return_if_fail(GTK_IS_WIDGET(widget));
	if (!gtk_widget_get_mapped(widget))
		return;
	dtk_window_trigger_tooltip(widget);
}

/* ---- Cursors ----------------------------------------------------- */

void gtk_widget_set_cursor(GtkWidget *widget, GdkCursor *cursor)
{
	g_return_if_fail(GTK_IS_WIDGET(widget));
	GtkWidgetPrivate *priv = dtk_widget_get_priv(widget);
	if (priv->cursor == cursor)
		return;
	if (cursor)
		g_object_ref(cursor);
	g_clear_object(&priv->cursor);
	priv->cursor = cursor;
	GtkWindow *window = dtk_widget_get_window(widget);
	if (window)
		dtk_window_refresh_cursor(window);
}

void gtk_widget_set_cursor_from_name(GtkWidget *widget, const char *name)
{
	g_return_if_fail(GTK_IS_WIDGET(widget));
	if (!name) {
		gtk_widget_set_cursor(widget, NULL);
		return;
	}
	GdkDisplay *display = gtk_widget_get_display(widget);
	GdkCursor *cursor = gdk_cursor_new_from_name(name, NULL);
	gtk_widget_set_cursor(widget, cursor);
	if (cursor)
		g_object_unref(cursor);
	(void)display;
}

GdkCursor *gtk_widget_get_cursor(GtkWidget *widget)
{
	g_return_val_if_fail(GTK_IS_WIDGET(widget), NULL);
	return dtk_widget_get_priv(widget)->cursor;
}

/* ---- Direction, scale factor, clipboard, overflow, CSS classes --- */

static GtkTextDirection widget_resolve_direction(GtkWidget *widget)
{
	for (GtkWidget *w = widget; w; w = dtk_widget_get_priv(w)->parent) {
		GtkTextDirection dir = dtk_widget_get_priv(w)->direction;
		if (dir != GTK_TEXT_DIR_NONE)
			return dir;
	}
	return default_direction;
}

static void widget_apply_direction_state(GtkWidget *widget, GtkTextDirection old_dir)
{
	GtkTextDirection new_dir = widget_resolve_direction(widget);
	if (new_dir == old_dir)
		return;
	GtkWidgetPrivate *priv = dtk_widget_get_priv(widget);
	priv->state_flags &= ~(GTK_STATE_FLAG_DIR_LTR | GTK_STATE_FLAG_DIR_RTL);
	if (new_dir == GTK_TEXT_DIR_RTL)
		priv->state_flags |= GTK_STATE_FLAG_DIR_RTL;
	else
		priv->state_flags |= GTK_STATE_FLAG_DIR_LTR;
	GtkWidgetClass *klass = GTK_WIDGET_GET_CLASS(widget);
	if (klass->direction_changed)
		klass->direction_changed(widget, old_dir);
	for (GList *l = priv->children; l; l = l->next) {
		GtkWidget *child = l->data;
		GtkWidgetPrivate *cp = dtk_widget_get_priv(child);
		if (cp->direction == GTK_TEXT_DIR_NONE)
			widget_apply_direction_state(child, old_dir);
	}
	dtk_widget_style_invalidate_subtree(widget);
	gtk_widget_queue_draw(widget);
	gtk_widget_queue_resize(widget);
}

void gtk_widget_set_accessible_role(GtkWidget *widget, GtkAccessibleRole role)
{
	g_return_if_fail(GTK_IS_WIDGET(widget));
	GtkWidgetPrivate *priv = dtk_widget_get_priv(widget);
	if (priv->accessible_role == role)
		return;
	priv->accessible_role = role;
	g_object_notify(G_OBJECT(widget), "accessible-role");
}

GtkAccessibleRole gtk_widget_get_accessible_role(GtkWidget *widget)
{
	g_return_val_if_fail(GTK_IS_WIDGET(widget), GTK_ACCESSIBLE_ROLE_WIDGET);
	return dtk_widget_get_priv(widget)->accessible_role;
}

void gtk_widget_set_direction(GtkWidget *widget, GtkTextDirection dir)
{
	g_return_if_fail(GTK_IS_WIDGET(widget));
	GtkWidgetPrivate *priv = dtk_widget_get_priv(widget);
	if (dir != GTK_TEXT_DIR_NONE && dir != GTK_TEXT_DIR_LTR && dir != GTK_TEXT_DIR_RTL)
		dir = GTK_TEXT_DIR_NONE;
	if (priv->direction == dir)
		return;
	GtkTextDirection old = gtk_widget_get_direction(widget);
	priv->direction = dir;
	GtkTextDirection now = gtk_widget_get_direction(widget);
	if (old != now)
		widget_apply_direction_state(widget, old);
}

GtkTextDirection gtk_widget_get_direction(GtkWidget *widget)
{
	g_return_val_if_fail(GTK_IS_WIDGET(widget), GTK_TEXT_DIR_LTR);
	return widget_resolve_direction(widget);
}

void gtk_widget_set_default_direction(GtkTextDirection dir)
{
	if (dir != GTK_TEXT_DIR_LTR && dir != GTK_TEXT_DIR_RTL)
		return;
	if (default_direction == dir)
		return;
	GtkTextDirection old = default_direction;
	default_direction = dir;
	if (!live_widgets)
		return;
	GHashTable *roots = g_hash_table_new(g_direct_hash, g_direct_equal);
	GHashTableIter iter;
	gpointer key = NULL, value = NULL;
	g_hash_table_iter_init(&iter, live_widgets);
	while (g_hash_table_iter_next(&iter, &key, &value)) {
		GtkWidget *widget = key;
		/* find topmost ancestor */
		GtkWidget *root = widget;
		while (dtk_widget_get_priv(root)->parent)
			root = dtk_widget_get_priv(root)->parent;
		g_hash_table_insert(roots, root, root);
	}
	g_hash_table_iter_init(&iter, roots);
	while (g_hash_table_iter_next(&iter, &key, &value))
		widget_apply_direction_state(key, old);
	g_hash_table_unref(roots);
}

GtkTextDirection gtk_widget_get_default_direction(void)
{
	return default_direction;
}

int gtk_widget_get_scale_factor(GtkWidget *widget)
{
	g_return_val_if_fail(GTK_IS_WIDGET(widget), 1);
	GtkWindow *window = dtk_widget_get_window(widget);
	if (window) {
		GdkSurface *surface = dtk_window_get_surface(window);
		if (surface)
			return gdk_surface_get_scale_factor(surface);
	}
	return 1;
}

GdkClipboard *gtk_widget_get_clipboard(GtkWidget *widget)
{
	g_return_val_if_fail(GTK_IS_WIDGET(widget), NULL);
	GdkDisplay *display = gtk_widget_get_display(widget);
	return display ? gdk_display_get_clipboard(display) : NULL;
}

void gtk_widget_set_overflow(GtkWidget *widget, GtkOverflow overflow)
{
	g_return_if_fail(GTK_IS_WIDGET(widget));
	GtkWidgetPrivate *priv = dtk_widget_get_priv(widget);
	if (priv->overflow == overflow)
		return;
	priv->overflow = overflow;
	if (widget_props[PROP_OVERFLOW])
		g_object_notify_by_pspec(G_OBJECT(widget), widget_props[PROP_OVERFLOW]);
	gtk_widget_queue_resize(widget);
}

GtkOverflow gtk_widget_get_overflow(GtkWidget *widget)
{
	g_return_val_if_fail(GTK_IS_WIDGET(widget), GTK_OVERFLOW_VISIBLE);
	return dtk_widget_get_priv(widget)->overflow;
}

char **gtk_widget_get_css_classes(GtkWidget *widget)
{
	g_return_val_if_fail(GTK_IS_WIDGET(widget), NULL);
	GtkWidgetPrivate *priv = dtk_widget_get_priv(widget);
	guint n = priv->css_classes ? priv->css_classes->len : 0;
	char **strv = g_new0(char *, n + 1);
	for (guint i = 0; i < n; i++)
		strv[i] = g_strdup(g_ptr_array_index(priv->css_classes, i));
	return strv;
}

void gtk_widget_set_css_classes(GtkWidget *widget, const char **classes)
{
	g_return_if_fail(GTK_IS_WIDGET(widget));
	GtkWidgetPrivate *priv = dtk_widget_get_priv(widget);
	g_ptr_array_set_size(priv->css_classes, 0);
	if (classes) {
		for (guint i = 0; classes[i]; i++) {
			if (!*classes[i])
				continue;
			g_ptr_array_add(priv->css_classes, g_strdup(classes[i]));
		}
	}
	dtk_widget_style_invalidate_subtree(widget);
	gtk_widget_queue_draw(widget);
}

/* ---- Focus ------------------------------------------------------- */

gboolean gtk_widget_is_focus(GtkWidget *widget)
{
	g_return_val_if_fail(GTK_IS_WIDGET(widget), FALSE);
	GtkWindow *window = dtk_widget_get_window(widget);
	return window && dtk_window_get_priv(window)->focus_widget == widget;
}

void gtk_widget_set_focus_child(GtkWidget *widget, GtkWidget *child)
{
	g_return_if_fail(GTK_IS_WIDGET(widget));
	GtkWidgetPrivate *priv = dtk_widget_get_priv(widget);
	if (child)
		g_return_if_fail(gtk_widget_get_parent(child) == widget ||
				 dtk_widget_get_priv(widget)->parent == NULL);
	priv->focus_child = child;
}

GtkWidget *gtk_widget_get_focus_child(GtkWidget *widget)
{
	g_return_val_if_fail(GTK_IS_WIDGET(widget), NULL);
	return dtk_widget_get_priv(widget)->focus_child;
}

static gboolean widget_is_focus_eligible(GtkWidget *widget)
{
	if (!widget || !gtk_widget_get_visible(widget) ||
	    !gtk_widget_get_child_visible(widget) || !gtk_widget_is_sensitive(widget))
		return FALSE;
	if (gtk_widget_get_can_focus(widget))
		return TRUE;
	if (GTK_IS_BUTTON(widget) || GTK_IS_CHECK_BUTTON(widget))
		return TRUE;
	return FALSE;
}

static void collect_focusable_desc(GtkWidget *widget, GPtrArray *out)
{
	if (!widget || !gtk_widget_get_visible(widget) ||
	    !gtk_widget_get_child_visible(widget))
		return;
	if (widget_is_focus_eligible(widget))
		g_ptr_array_add(out, widget);
	GtkWidgetPrivate *priv = dtk_widget_get_priv(widget);
	for (GList *l = priv->children; l; l = l->next)
		collect_focusable_desc(l->data, out);
}

gboolean gtk_widget_child_focus(GtkWidget *widget, GtkDirectionType direction)
{
	g_return_val_if_fail(GTK_IS_WIDGET(widget), FALSE);
	if (!gtk_widget_is_visible(widget) || !gtk_widget_is_sensitive(widget))
		return FALSE;
	GtkWidgetClass *klass = GTK_WIDGET_GET_CLASS(widget);
	if (klass->focus && klass->focus(widget, direction))
		return TRUE;
	GPtrArray *list = g_ptr_array_new();
	collect_focusable_desc(widget, list);
	if (list->len == 0) {
		g_ptr_array_free(list, TRUE);
		return FALSE;
	}
	GtkWindow *window = dtk_widget_get_window(widget);
	GtkWidget *focus = window ? gtk_window_get_focus(window) : NULL;
	guint idx = 0;
	gboolean found = FALSE;
	for (guint i = 0; i < list->len; i++) {
		if (g_ptr_array_index(list, i) == focus) {
			idx = i;
			found = TRUE;
			break;
		}
	}
	gboolean backward = direction == GTK_DIR_TAB_BACKWARD || direction == GTK_DIR_UP ||
			    direction == GTK_DIR_LEFT;
	guint target;
	if (found)
		target = backward ? (idx + list->len - 1) % list->len :
				    (idx + 1) % list->len;
	else
		target = backward ? list->len - 1 : 0;
	GtkWidget *next = g_ptr_array_index(list, target);
	g_ptr_array_free(list, TRUE);
	if (next == focus)
		return TRUE;
	return gtk_widget_grab_focus(next);
}

/* ---- Activation and actions -------------------------------------- */

gboolean gtk_widget_activate(GtkWidget *widget)
{
	g_return_val_if_fail(GTK_IS_WIDGET(widget), FALSE);
	if (!gtk_widget_is_sensitive(widget) || !gtk_widget_is_visible(widget))
		return FALSE;
	if (GTK_IS_BUTTON(widget)) {
		g_signal_emit_by_name(widget, "activate");
		gtk_button_clicked(GTK_BUTTON(widget));
		return TRUE;
	}
	if (GTK_IS_CHECK_BUTTON(widget)) {
		dtk_check_button_activate(GTK_CHECK_BUTTON(widget));
		return TRUE;
	}
	if (GTK_IS_MENU_BUTTON(widget))
		return dtk_menu_button_activate(GTK_MENU_BUTTON(widget));
	guint sig = dtk_widget_class_get_activate_signal(widget);
	if (!sig)
		sig = g_signal_lookup("activate", G_OBJECT_TYPE(widget));
	if (sig != 0) {
		g_signal_emit(widget, sig, 0);
		return TRUE;
	}
	return FALSE;
}

void gtk_widget_insert_action_group(GtkWidget *widget, const char *name, GActionGroup *group)
{
	g_return_if_fail(GTK_IS_WIDGET(widget));
	g_return_if_fail(name != NULL);
	GtkWidgetPrivate *priv = dtk_widget_get_priv(widget);
	if (!priv->action_groups) {
		priv->action_groups =
			g_hash_table_new_full(g_str_hash, g_str_equal, g_free,
					      (GDestroyNotify)g_object_unref);
	}
	if (group)
		g_hash_table_replace(priv->action_groups, g_strdup(name),
				     g_object_ref(group));
	else
		g_hash_table_remove(priv->action_groups, name);
	dtk_widget_action_context_changed(widget);
}

gboolean dtk_widget_has_disabled_action(GtkWidget *widget, const char *name)
{
	if (!widget || !GTK_IS_WIDGET(widget) || !name)
		return FALSE;
	GtkWidgetPrivate *priv = dtk_widget_get_priv(widget);
	return priv->disabled_actions &&
	       g_hash_table_contains(priv->disabled_actions, name);
}

void gtk_widget_action_set_enabled(GtkWidget *widget, const char *action_name, gboolean enabled)
{
	g_return_if_fail(GTK_IS_WIDGET(widget));
	g_return_if_fail(action_name != NULL);
	GtkWidgetPrivate *priv = dtk_widget_get_priv(widget);
	if (enabled) {
		if (priv->disabled_actions)
			g_hash_table_remove(priv->disabled_actions, action_name);
	} else {
		if (!priv->disabled_actions)
			priv->disabled_actions = g_hash_table_new_full(g_str_hash, g_str_equal,
								       g_free, NULL);
		g_hash_table_replace(priv->disabled_actions, g_strdup(action_name),
				     GINT_TO_POINTER(1));
	}
	dtk_widget_action_context_changed(widget);
}

gboolean gtk_widget_activate_action_variant(GtkWidget *widget, const char *name, GVariant *args)
{
	g_return_val_if_fail(GTK_IS_WIDGET(widget), FALSE);
	g_return_val_if_fail(name != NULL, FALSE);
	return dtk_widget_activate_action_internal(widget, name, args);
}

gboolean gtk_widget_activate_action(GtkWidget *widget, const char *name, const char *format_string,
				    ...)
{
	g_return_val_if_fail(GTK_IS_WIDGET(widget), FALSE);
	GVariant *parameters = NULL;
	if (format_string != NULL) {
		va_list args;
		va_start(args, format_string);
		parameters = g_variant_new_va(format_string, NULL, &args);
		va_end(args);
		if (parameters)
			g_variant_ref_sink(parameters);
	}
	gboolean result = gtk_widget_activate_action_variant(widget, name, parameters);
	if (parameters)
		g_variant_unref(parameters);
	return result;
}

void gtk_widget_activate_default(GtkWidget *widget)
{
	gtk_widget_activate_action(widget, "default.activate", NULL);
}

/* ---- Tick callbacks ---------------------------------------------- */

typedef struct {
	guint id;
	GtkTickCallback callback;
	gpointer data;
	GDestroyNotify notify;
	gboolean alive;
} DtkWidgetTick;

static void tick_sweep(GtkWidget *widget)
{
	GtkWidgetPrivate *priv = dtk_widget_get_priv(widget);
	GList *l = priv->ticks;
	while (l) {
		GList *next = l->next;
		DtkWidgetTick *tick = l->data;
		if (!tick->alive) {
			if (priv->tick_dispatch > 0) {
				/* Keep the tombstone until the dispatch loop ends. */
				l = next;
				continue;
			}
			priv->ticks = g_list_delete_link(priv->ticks, l);
			if (tick->notify) {
				GDestroyNotify notify = tick->notify;
				tick->notify = NULL;
				notify(tick->data);
			}
			g_free(tick);
		}
		l = next;
	}
}

static void tick_detach_clock(GtkWidget *widget)
{
	GtkWidgetPrivate *priv = dtk_widget_get_priv(widget);
	if (priv->tick_clock) {
		if (priv->tick_clock_handler)
			g_signal_handler_disconnect(priv->tick_clock, priv->tick_clock_handler);
		priv->tick_clock = NULL;
		priv->tick_clock_handler = 0;
	}
}

static void dtk_widget_tick_clear(GtkWidget *widget)
{
	if (!widget || !GTK_IS_WIDGET(widget))
		return;
	GtkWidgetPrivate *priv = dtk_widget_get_priv(widget);
	tick_detach_clock(widget);
	if (!priv->ticks)
		return;
	for (GList *l = priv->ticks; l; l = l->next) {
		DtkWidgetTick *tick = l->data;
		if (tick->alive) {
			tick->alive = FALSE;
			if (tick->notify) {
				GDestroyNotify notify = tick->notify;
				tick->notify = NULL;
				notify(tick->data);
			}
		}
	}
	if (priv->tick_dispatch == 0) {
		for (GList *l = priv->ticks; l; l = l->next)
			g_free(l->data);
		g_list_free(priv->ticks);
		priv->ticks = NULL;
	} else {
		for (GList *l = priv->ticks; l; l = l->next) {
			DtkWidgetTick *tick = l->data;
			/* Deferred: sweep after the active dispatch. */
			tick->data = NULL;
			tick->callback = NULL;
			tick->notify = NULL;
		}
	}
}


static void on_tick_clock_update(GdkFrameClock *clock, gpointer user_data)
{
	GtkWidget *widget = user_data;
	if (!widget || !GTK_IS_WIDGET(widget))
		return;
	GtkWidgetPrivate *priv = dtk_widget_get_priv(widget);
	if (priv->tick_clock != clock)
		return;
	g_object_ref(widget);
	priv->tick_dispatch++;
	GList *copy = g_list_copy(priv->ticks);
	for (GList *l = copy; l; l = l->next) {
		DtkWidgetTick *tick = l->data;
		if (!tick || !tick->alive || !tick->callback)
			continue;
		if (!tick->callback(widget, clock, tick->data))
			tick->alive = FALSE;
	}
	g_list_free(copy);
	priv->tick_dispatch--;
	tick_sweep(widget);
	if (priv->ticks && (priv->flags & DTK_WIDGET_FLAG_MAPPED) &&
	    priv->tick_clock == clock)
		gdk_frame_clock_request_phase(clock, GDK_FRAME_CLOCK_PHASE_UPDATE);
	g_object_unref(widget);
}

static void dtk_widget_tick_attach(GtkWidget *widget)
{
	GtkWidgetPrivate *priv = dtk_widget_get_priv(widget);
	if (priv->tick_clock || !priv->ticks)
		return;
	if (!(priv->flags & DTK_WIDGET_FLAG_MAPPED))
		return;
	GdkFrameClock *clock = gtk_widget_get_frame_clock(widget);
	if (!clock)
		return;
	priv->tick_clock = clock;
	priv->tick_clock_handler = g_signal_connect(clock, "update",
						    G_CALLBACK(on_tick_clock_update), widget);
	gdk_frame_clock_request_phase(clock, GDK_FRAME_CLOCK_PHASE_UPDATE);
}

static void dtk_widget_tick_detach(GtkWidget *widget)
{
	tick_detach_clock(widget);
}

guint gtk_widget_add_tick_callback(GtkWidget *widget, GtkTickCallback callback, gpointer user_data,
				   GDestroyNotify notify)
{
	g_return_val_if_fail(GTK_IS_WIDGET(widget), 0);
	g_return_val_if_fail(callback != NULL, 0);
	GtkWidgetPrivate *priv = dtk_widget_get_priv(widget);
	DtkWidgetTick *tick = g_new0(DtkWidgetTick, 1);
	tick->id = next_tick_id++;
	tick->callback = callback;
	tick->data = user_data;
	tick->notify = notify;
	tick->alive = TRUE;
	priv->ticks = g_list_append(priv->ticks, tick);
	if (priv->flags & DTK_WIDGET_FLAG_MAPPED)
		dtk_widget_tick_attach(widget);
	return tick->id;
}

void gtk_widget_remove_tick_callback(GtkWidget *widget, guint id)
{
	g_return_if_fail(GTK_IS_WIDGET(widget));
	if (!id)
		return;
	GtkWidgetPrivate *priv = dtk_widget_get_priv(widget);
	for (GList *l = priv->ticks; l; l = l->next) {
		DtkWidgetTick *tick = l->data;
		if (tick->id != id)
			continue;
		if (tick->alive) {
			tick->alive = FALSE;
			if (tick->notify) {
				GDestroyNotify notify = tick->notify;
				tick->notify = NULL;
				notify(tick->data);
			}
			tick->data = NULL;
			tick->callback = NULL;
		}
		if (priv->tick_dispatch == 0) {
			priv->ticks = g_list_delete_link(priv->ticks, l);
			g_free(tick);
		}
		if (!priv->ticks) {
			tick_detach_clock(widget);
		}
		return;
	}
}

void gtk_widget_get_size_request(GtkWidget *widget, int *width, int *height)
{
	g_return_if_fail(GTK_IS_WIDGET(widget));
	GtkWidgetPrivate *priv = dtk_widget_get_priv(widget);
	if (width)
		*width = priv->width_request;
	if (height)
		*height = priv->height_request;
}

gboolean gtk_widget_keynav_failed(GtkWidget *widget, GtkDirectionType direction)
{
	g_return_val_if_fail(GTK_IS_WIDGET(widget), FALSE);
	GtkWidgetClass *klass = GTK_WIDGET_GET_CLASS(widget);
	if (klass && klass->keynav_failed)
		return klass->keynav_failed(widget, direction);
	return FALSE;
}

GtkLayoutManager *gtk_widget_get_layout_manager(GtkWidget *widget)
{
	g_return_val_if_fail(GTK_IS_WIDGET(widget), NULL);
	GtkWidgetPrivate *priv = dtk_widget_get_priv(widget);
	if (!priv->layout_manager) {
		GType lm_type = dtk_widget_find_layout_type(G_OBJECT_TYPE(widget));
		if (!lm_type && GTK_IS_GRID(widget))
			lm_type = GTK_TYPE_GRID_LAYOUT;
		if (lm_type)
			priv->layout_manager = GTK_LAYOUT_MANAGER(
				g_object_new(lm_type, "widget", widget, NULL));
	}
	return priv->layout_manager;
}

void gtk_widget_set_layout_manager(GtkWidget *widget, GtkLayoutManager *layout_manager)
{
	g_return_if_fail(GTK_IS_WIDGET(widget));
	GtkWidgetPrivate *priv = dtk_widget_get_priv(widget);
	if (priv->layout_manager == layout_manager)
		return;
	if (priv->layout_manager)
		g_object_unref(priv->layout_manager);
	priv->layout_manager = layout_manager ? g_object_ref(layout_manager) : NULL;
	if (priv->layout_manager)
		g_object_set(priv->layout_manager, "widget", widget, NULL);
	dtk_widget_queue_resize_up(widget);
}

typedef struct { GType widget_type; GType lm_type; } DtkLayoutTypeEntry;
static GArray *dtk_layout_types;
static void dtk_widget_record_layout_type(GType widget_type, GType lm_type)
{
	if (!dtk_layout_types)
		dtk_layout_types = g_array_new(FALSE, FALSE, sizeof(DtkLayoutTypeEntry));
	for (guint i = 0; i < dtk_layout_types->len; i++) {
		DtkLayoutTypeEntry *e = &g_array_index(dtk_layout_types, DtkLayoutTypeEntry, i);
		if (e->widget_type == widget_type) { e->lm_type = lm_type; return; }
	}
	DtkLayoutTypeEntry e = { widget_type, lm_type };
	g_array_append_val(dtk_layout_types, e);
}
static GType dtk_widget_layout_type_for(GType widget_type)
{
	if (!dtk_layout_types) return 0;
	for (guint i = 0; i < dtk_layout_types->len; i++) {
		DtkLayoutTypeEntry *e = &g_array_index(dtk_layout_types, DtkLayoutTypeEntry, i);
		if (e->widget_type == widget_type) return e->lm_type;
	}
	return 0;
}
/* Walk parent chain to find a registered layout manager type. */
static GType dtk_widget_find_layout_type(GType widget_type)
{
	for (GType t = widget_type; t; t = g_type_parent(t)) {
		GType lt = dtk_widget_layout_type_for(t);
		if (lt) return lt;
	}
	return 0;
}
void gtk_widget_class_set_layout_manager_type(GtkWidgetClass *widget_class, GType type)
{
	g_return_if_fail(widget_class != NULL);
	dtk_widget_record_layout_type(G_TYPE_FROM_CLASS(widget_class), type);
}

gboolean gtk_widget_in_destruction(GtkWidget *widget)
{
	g_return_val_if_fail(GTK_IS_WIDGET(widget), FALSE);
	return (dtk_widget_get_priv(widget)->flags & DTK_WIDGET_FLAG_IN_DESTRUCTION) != 0;
}

void gtk_tooltip_set_text(GtkTooltip *tooltip, const char *text)
{
	if (!tooltip)
		return;
	g_free(tooltip->text);
	tooltip->text = g_strdup(text);
}

void gtk_tooltip_set_markup(GtkTooltip *tooltip, const char *markup)
{
	if (!tooltip)
		return;
	g_free(tooltip->markup);
	tooltip->markup = g_strdup(markup);
}

/* ------------------------------------------------------------------ */
/* Widget templates                                                    */
/* ------------------------------------------------------------------ */

typedef struct {
	char *resource_name;
	GBytes *bytes;
	GHashTable *children; /* char* name -> gssize offset (GUINT_TO_POINTER not enough on 64-bit; allocate) */
	GHashTable *callbacks; /* char* name -> GCallback */
} WidgetTemplateClass;

static GHashTable *widget_template_classes;

static WidgetTemplateClass *widget_template_class_get(GtkWidgetClass *klass, gboolean create)
{
	if (!widget_template_classes) {
		if (!create)
			return NULL;
		widget_template_classes = g_hash_table_new(g_direct_hash, g_direct_equal);
	}
	WidgetTemplateClass *info = g_hash_table_lookup(widget_template_classes, klass);
	if (!info && create) {
		info = g_new0(WidgetTemplateClass, 1);
		info->children = g_hash_table_new_full(g_str_hash, g_str_equal, g_free, g_free);
		info->callbacks = g_hash_table_new_full(g_str_hash, g_str_equal, g_free, NULL);
		g_hash_table_insert(widget_template_classes, klass, info);
	}
	return info;
}

void gtk_widget_class_set_template(GtkWidgetClass *widget_class, GBytes *template_bytes)
{
	g_return_if_fail(widget_class != NULL);
	WidgetTemplateClass *info = widget_template_class_get(widget_class, TRUE);
	if (info->bytes)
		g_bytes_unref(info->bytes);
	info->bytes = template_bytes ? g_bytes_ref(template_bytes) : NULL;
	g_free(info->resource_name);
	info->resource_name = NULL;
}

void gtk_widget_class_set_template_from_resource(GtkWidgetClass *widget_class,
						 const char *resource_name)
{
	g_return_if_fail(widget_class != NULL);
	WidgetTemplateClass *info = widget_template_class_get(widget_class, TRUE);
	g_free(info->resource_name);
	info->resource_name = resource_name ? g_strdup(resource_name) : NULL;
	if (info->bytes) {
		g_bytes_unref(info->bytes);
		info->bytes = NULL;
	}
}

void gtk_widget_class_bind_template_child_full(GtkWidgetClass *widget_class, const char *name,
					       gboolean internal_child, gssize struct_offset)
{
	(void)internal_child;
	g_return_if_fail(widget_class != NULL);
	g_return_if_fail(name != NULL);
	WidgetTemplateClass *info = widget_template_class_get(widget_class, TRUE);
	gssize *off = g_new(gssize, 1);
	*off = struct_offset;
	g_hash_table_replace(info->children, g_strdup(name), off);
}

void gtk_widget_class_bind_template_callback_full(GtkWidgetClass *widget_class,
						  const char *callback_name,
						  GCallback callback_symbol)
{
	g_return_if_fail(widget_class != NULL);
	g_return_if_fail(callback_name != NULL);
	WidgetTemplateClass *info = widget_template_class_get(widget_class, TRUE);
	g_hash_table_replace(info->callbacks, g_strdup(callback_name), (gpointer)callback_symbol);
}

/* Internal accessors used by the minimal GtkBuilder. */
typedef struct {
	const char *resource_name;
	GBytes *bytes;
	GHashTable *children;
	GHashTable *callbacks;
} DtkTemplateInfo;

gboolean dtk_widget_class_get_template(GtkWidgetClass *klass, const char **resource_name,
				       GBytes **bytes, GHashTable **children,
				       GHashTable **callbacks)
{
	WidgetTemplateClass *info = widget_template_class_get(klass, FALSE);
	if (!info || (!info->resource_name && !info->bytes))
		return FALSE;
	if (resource_name)
		*resource_name = info->resource_name;
	if (bytes)
		*bytes = info->bytes;
	if (children)
		*children = info->children;
	if (callbacks)
		*callbacks = info->callbacks;
	return TRUE;
}

void dtk_widget_template_child_register(GtkWidget *widget, const char *name, GtkWidget *child)
{
	g_return_if_fail(GTK_IS_WIDGET(widget));
	GtkWidgetPrivate *priv = dtk_widget_get_priv(widget);
	if (!priv->template_children)
		priv->template_children = g_hash_table_new_full(g_str_hash, g_str_equal, g_free,
							       NULL);
	g_hash_table_replace(priv->template_children, g_strdup(name), child);
}

GtkWidget *gtk_widget_get_template_child(GtkWidget *widget, GType widget_type, const char *name)
{
	(void)widget_type;
	g_return_val_if_fail(GTK_IS_WIDGET(widget), NULL);
	g_return_val_if_fail(name != NULL, NULL);
	GtkWidgetPrivate *priv = dtk_widget_get_priv(widget);
	if (!priv->template_children)
		return NULL;
	return g_hash_table_lookup(priv->template_children, name);
}

void gtk_widget_init_template(GtkWidget *widget)
{
	g_return_if_fail(GTK_IS_WIDGET(widget));
	/* Implemented by the minimal builder in gtk-builder.c. */
	dtk_builder_init_template(widget);
}

void gtk_widget_dispose_template(GtkWidget *widget, GType widget_type)
{
	g_return_if_fail(GTK_IS_WIDGET(widget));
	if (!G_TYPE_CHECK_INSTANCE_TYPE(widget, widget_type)) {
		g_warning("gtk_widget_dispose_template: widget type '%s' is not a '%s'",
			  G_OBJECT_TYPE_NAME(widget), g_type_name(widget_type));
		return;
	}
	GtkWidgetPrivate *priv = dtk_widget_get_priv(widget);
	if (priv->template_children) {
		GPtrArray *children = g_ptr_array_new_with_free_func(g_object_unref);
		GHashTableIter iter;
		gpointer key, value;
		g_hash_table_iter_init(&iter, priv->template_children);
		while (g_hash_table_iter_next(&iter, &key, &value)) {
			if (value)
				g_ptr_array_add(children, g_object_ref(value));
		}
		g_hash_table_remove_all(priv->template_children);
		for (guint i = 0; i < children->len; i++) {
			GtkWidget *child = g_ptr_array_index(children, i);
			if (GTK_IS_WIDGET(child) && gtk_widget_get_parent(child))
				gtk_widget_unparent(child);
		}
		g_ptr_array_free(children, TRUE);
	}
	if (priv->template_objects) {
		/* Owned refs to all objects created by the template builder. */
		g_ptr_array_set_size(priv->template_objects, 0);
	}
}
