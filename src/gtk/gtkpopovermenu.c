/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK GtkPopoverMenu: menu popover rendered from a GMenuModel.
 *
 * The implementation mirrors GTK 4's structure: a scrolled window containing
 * a GtkStack whose pages hold GtkMenuSectionBox-like vertical boxes of
 * GtkModelButton items.  Sliding menus add one stack page per submenu (with
 * a title/back row), nested menus open child GtkPopoverMenu popovers.  The
 * menu tracks all linked models and rebuilds on items-changed, honors
 * hidden-when/section/separator rules, custom child slots, and the usual
 * menu keyboard navigation (arrows, Return/Space, Escape, Left/Right).
 */
#include "gtk-private.h"
#include "gtk-modelbutton-private.h"
#include "gtk-popover-private.h"
#include "gtk-popovermenu-private.h"
#include "gtk-keyboard-private.h"
#include "gtk-widgets-private.h"

#include <string.h>

struct _GtkPopoverMenu {
	GtkPopover parent_instance;
};

typedef struct _GtkPopoverMenuClass GtkPopoverMenuClass;
struct _GtkPopoverMenuClass {
	GtkPopoverClass parent_class;
};

typedef struct {
	char *id;
	GtkWidget *widget; /* owned ref held by the menu */
} DtkMenuCustom;

typedef struct {
	GMenuModel *model; /* owned */
	gulong handler;
} DtkMenuModelWatch;

typedef struct {
	char *name;
	char *label;
	char *parent_name;
	GtkWidget *page;       /* owned by stack, borrowed */
	GtkWidget *parent_button; /* weak pointer to button on parent page */
	gboolean main_page;
} DtkMenuPage;

typedef struct {
	GMenuModel *model; /* owned */
	GtkPopoverMenuFlags flags;
	GtkWidget *scroller;
	GtkWidget *stack;
	GtkWidget *content; /* alias scroller, borrowed child of popover */
	GPtrArray *model_watches; /* DtkMenuModelWatch* */
	GPtrArray *customs; /* DtkMenuCustom* */
	GPtrArray *pages; /* DtkMenuPage* */
	GtkWidget *active_item; /* weak */
	GtkWidget *open_submenu; /* weak */
	GtkWidget *parent_menu; /* borrowed, nested menus only */
	gboolean rebuilding;
	gboolean syncing_separators;
	gboolean updating_page;
} GtkPopoverMenuPrivate;

static void popover_menu_buildable_iface_init(GtkBuildableIface *iface);
G_DEFINE_TYPE_WITH_CODE(GtkPopoverMenu, gtk_popover_menu, GTK_TYPE_POPOVER,
			G_ADD_PRIVATE(GtkPopoverMenu)
			G_IMPLEMENT_INTERFACE(GTK_TYPE_BUILDABLE,
					      popover_menu_buildable_iface_init))

typedef enum {
	PM_PROP_0 = 1,
	PM_PROP_MENU_MODEL,
	PM_PROP_FLAGS,
	PM_PROP_VISIBLE_SUBMENU,
	N_PM_PROPS
} PopoverMenuProp;

static GParamSpec *pm_props[N_PM_PROPS];

static GtkPopoverMenuPrivate *pm_priv(GtkPopoverMenu *self)
{
	return g_type_instance_get_private((GTypeInstance *)self, GTK_TYPE_POPOVER_MENU);
}

/* ------------------------------------------------------------------ */
/* Small model attribute helpers                                       */
/* ------------------------------------------------------------------ */

static char *model_get_string(GMenuModel *model, gint index, const char *attribute)
{
	GVariant *v = g_menu_model_get_item_attribute_value(model, index, attribute, NULL);
	if (!v)
		return NULL;
	char *result = NULL;
	if (g_variant_is_of_type(v, G_VARIANT_TYPE_STRING))
		result = g_strdup(g_variant_get_string(v, NULL));
	g_variant_unref(v);
	return result;
}

static gboolean model_get_bool(GMenuModel *model, gint index, const char *attribute,
			       gboolean fallback)
{
	GVariant *v = g_menu_model_get_item_attribute_value(model, index, attribute, NULL);
	if (!v)
		return fallback;
	gboolean result = fallback;
	if (g_variant_is_of_type(v, G_VARIANT_TYPE_BOOLEAN))
		result = g_variant_get_boolean(v);
	g_variant_unref(v);
	return result;
}

static GMenuModel *model_get_link(GMenuModel *model, gint index, const char *link)
{
	return g_menu_model_get_item_link(model, index, link);
}

/* ------------------------------------------------------------------ */
/* Metadata helpers                                                    */
/* ------------------------------------------------------------------ */

static void menu_page_free(gpointer data)
{
	DtkMenuPage *page = data;
	if (!page)
		return;
	if (page->parent_button)
		g_object_remove_weak_pointer(G_OBJECT(page->parent_button),
					     (gpointer *)&page->parent_button);
	g_free(page->name);
	g_free(page->label);
	g_free(page->parent_name);
	g_free(page);
}

static DtkMenuPage *pm_find_page(GtkPopoverMenu *self, const char *name)
{
	GtkPopoverMenuPrivate *priv = pm_priv(self);
	if (!priv->pages || !name)
		return NULL;
	for (guint i = 0; i < priv->pages->len; i++) {
		DtkMenuPage *page = g_ptr_array_index(priv->pages, i);
		if (g_strcmp0(page->name, name) == 0)
			return page;
	}
	return NULL;
}

static DtkMenuPage *pm_find_page_by_widget(GtkPopoverMenu *self, GtkWidget *widget)
{
	GtkPopoverMenuPrivate *priv = pm_priv(self);
	if (!priv->pages)
		return NULL;
	for (guint i = 0; i < priv->pages->len; i++) {
		DtkMenuPage *page = g_ptr_array_index(priv->pages, i);
		if (page->page == widget)
			return page;
	}
	return NULL;
}

static DtkMenuPage *pm_current_page(GtkPopoverMenu *self)
{
	GtkPopoverMenuPrivate *priv = pm_priv(self);
	if (!priv->stack)
		return NULL;
	GtkWidget *visible = gtk_stack_get_visible_child(GTK_STACK(priv->stack));
	if (!visible)
		return NULL;
	return pm_find_page_by_widget(self, visible);
}

static void pm_set_page_parent_button(DtkMenuPage *page, GtkWidget *button)
{
	if (page->parent_button)
		g_object_remove_weak_pointer(G_OBJECT(page->parent_button),
					     (gpointer *)&page->parent_button);
	page->parent_button = button;
	if (button)
		g_object_add_weak_pointer(G_OBJECT(button), (gpointer *)&page->parent_button);
}

static void pm_notify_visible_submenu(GtkPopoverMenu *self)
{
	if (pm_props[PM_PROP_VISIBLE_SUBMENU])
		g_object_notify_by_pspec(G_OBJECT(self), pm_props[PM_PROP_VISIBLE_SUBMENU]);
}

/* ------------------------------------------------------------------ */
/* Custom widgets                                                      */
/* ------------------------------------------------------------------ */

static void model_watch_free(gpointer data)
{
	DtkMenuModelWatch *watch = data;
	if (!watch)
		return;
	if (watch->model) {
		if (watch->handler)
			g_signal_handler_disconnect(watch->model, watch->handler);
		g_object_unref(watch->model);
	}
	g_free(watch);
}

static void custom_free(gpointer data)
{
	DtkMenuCustom *custom = data;
	if (!custom)
		return;
	if (custom->widget)
		g_object_unref(custom->widget);
	g_free(custom->id);
	g_free(custom);
}

static gboolean model_has_custom_id(GMenuModel *model, const char *id, guint depth)
{
	if (!model || !id || depth > 16)
		return FALSE;
	gint n = g_menu_model_get_n_items(model);
	for (gint i = 0; i < n; i++) {
		GVariant *v = g_menu_model_get_item_attribute_value(model, i, "custom", NULL);
		if (v) {
			gboolean match = g_variant_is_of_type(v, G_VARIANT_TYPE_STRING) &&
					 g_strcmp0(g_variant_get_string(v, NULL), id) == 0;
			g_variant_unref(v);
			if (match)
				return TRUE;
		}
		GMenuModel *section = model_get_link(model, i, G_MENU_LINK_SECTION);
		if (section) {
			gboolean match = model_has_custom_id(section, id, depth + 1);
			g_object_unref(section);
			if (match)
				return TRUE;
		}
		GMenuModel *submenu = model_get_link(model, i, G_MENU_LINK_SUBMENU);
		if (submenu) {
			gboolean match = model_has_custom_id(submenu, id, depth + 1);
			g_object_unref(submenu);
			if (match)
				return TRUE;
		}
	}
	return FALSE;
}

static GtkWidget *pm_take_custom(GtkPopoverMenu *self, const char *id)
{
	GtkPopoverMenuPrivate *priv = pm_priv(self);
	if (!priv->customs || !id)
		return NULL;
	for (guint i = 0; i < priv->customs->len; i++) {
		DtkMenuCustom *custom = g_ptr_array_index(priv->customs, i);
		if (g_strcmp0(custom->id, id) == 0)
			return custom->widget;
	}
	return NULL;
}

/* ------------------------------------------------------------------ */
/* Separator visibility                                                */
/* ------------------------------------------------------------------ */

static gboolean widget_has_visible_item(GtkWidget *widget)
{
	if (!widget || !gtk_widget_get_visible(widget))
		return FALSE;
	return TRUE;
}

static void sync_section_separators(GtkWidget *page_box, gboolean *seen_any)
{
	if (!page_box)
		return;
	for (GtkWidget *section = gtk_widget_get_first_child(page_box); section;
	     section = gtk_widget_get_next_sibling(section)) {
		if (g_strcmp0(gtk_widget_get_css_name(section), "box") != 0)
			continue;
		GtkWidget *sep = NULL;
		GtkWidget *title = NULL;
		GtkWidget *items = NULL;
		for (GtkWidget *child = gtk_widget_get_first_child(section); child;
		     child = gtk_widget_get_next_sibling(child)) {
			if (g_strcmp0(gtk_widget_get_css_name(child), "separator") == 0)
				sep = child;
			else if (GTK_IS_LABEL(child))
				title = child;
			else if (GTK_IS_BOX(child))
				items = child;
		}
		gboolean section_has_items = FALSE;
		if (items) {
			for (GtkWidget *item = gtk_widget_get_first_child(items); item;
			     item = gtk_widget_get_next_sibling(item)) {
				if (widget_has_visible_item(item)) {
					section_has_items = TRUE;
					break;
				}
			}
		}
		if (section_has_items) {
			if (sep)
				gtk_widget_set_visible(sep, *seen_any);
			if (title)
				gtk_widget_set_visible(title, TRUE);
			if (!gtk_widget_get_visible(section))
				gtk_widget_set_visible(section, TRUE);
			*seen_any = TRUE;
		} else {
			if (sep)
				gtk_widget_set_visible(sep, FALSE);
			if (title)
				gtk_widget_set_visible(title, FALSE);
			if (gtk_widget_get_visible(section))
				gtk_widget_set_visible(section, FALSE);
		}
	}
}

static void pm_sync_separators(GtkPopoverMenu *self)
{
	GtkPopoverMenuPrivate *priv = pm_priv(self);
	if (!priv->pages || priv->syncing_separators)
		return;
	priv->syncing_separators = TRUE;
	for (guint i = 0; i < priv->pages->len; i++) {
		DtkMenuPage *page = g_ptr_array_index(priv->pages, i);
		if (!page->page)
			continue;
		gboolean seen_any = FALSE;
		sync_section_separators(page->page, &seen_any);
	}
	priv->syncing_separators = FALSE;
}

static void on_item_visible_changed(GObject *object, GParamSpec *pspec, gpointer data)
{
	(void)object;
	(void)pspec;
	GtkPopoverMenu *self = data;
	pm_sync_separators(self);
}

/* ------------------------------------------------------------------ */
/* Building pages and items                                            */
/* ------------------------------------------------------------------ */

static void populate_model(GtkPopoverMenu *self, GtkWidget *page_box, GMenuModel *model,
			   const char *page_name, guint depth);

static void add_section_title(GtkWidget *section_box, const char *label)
{
	if (!label || !*label)
		return;
	GtkWidget *title = gtk_label_new(label);
	gtk_label_set_xalign(GTK_LABEL(title), 0.0f);
	gtk_widget_add_css_class(title, "menu-section-title");
	gtk_widget_add_css_class(title, "title");
	gtk_widget_set_halign(title, GTK_ALIGN_START);
	gtk_box_append(GTK_BOX(section_box), title);
}

static GtkWidget *new_section_box(GtkPopoverMenu *self, GtkWidget *page_box, const char *label,
				  const char *hint)
{
	GtkWidget *section_box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
	gtk_widget_add_css_class(section_box, "menu-section");
	GtkWidget *sep = gtk_separator_new(GTK_ORIENTATION_HORIZONTAL);
	gtk_widget_add_css_class(sep, "menu-separator");
	gtk_widget_set_visible(sep, FALSE);
	gtk_box_append(GTK_BOX(section_box), sep);
	add_section_title(section_box, label);
	GtkWidget *items = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
	gtk_widget_add_css_class(items, "menu-items");
	if (hint && strcmp(hint, "horizontal-buttons") == 0) {
		g_object_set(items, "orientation", GTK_ORIENTATION_HORIZONTAL, NULL);
		gtk_box_set_homogeneous(GTK_BOX(items), TRUE);
		gtk_widget_add_css_class(items, "linked");
		gtk_widget_add_css_class(items, "horizontal-buttons");
	} else if (hint && strcmp(hint, "inline-buttons") == 0) {
		g_object_set(items, "orientation", GTK_ORIENTATION_HORIZONTAL, NULL);
		gtk_widget_add_css_class(items, "inline-buttons");
	} else if (hint && strcmp(hint, "circular-buttons") == 0) {
		g_object_set(items, "orientation", GTK_ORIENTATION_HORIZONTAL, NULL);
		gtk_box_set_homogeneous(GTK_BOX(items), TRUE);
		gtk_widget_add_css_class(items, "circular-buttons");
	}
	gtk_box_append(GTK_BOX(section_box), items);
	gtk_box_append(GTK_BOX(page_box), section_box);
	(void)self;
	return items;
}

static char *make_unique_page_name(GtkPopoverMenu *self, const char *base, GMenuModel *model,
				   gint index)
{
	GtkPopoverMenuPrivate *priv = pm_priv(self);
	char *root = (base && *base) ? g_strdup(base) : g_strdup_printf("submenu-%d", index);
	char *name = g_strdup(root);
	guint suffix = 2;
	while (pm_find_page(self, name) ||
	       gtk_stack_get_child_by_name(GTK_STACK(priv->stack), name)) {
		g_free(name);
		name = g_strdup_printf("%s-%u", root, suffix++);
	}
	g_free(root);
	(void)model;
	return name;
}

static GtkWidget *create_submenu_page(GtkPopoverMenu *self, GMenuModel *submenu,
				      const char *label, const char *parent_name,
				      const char *icon, const char *page_name,
				      guint depth);

static void on_nested_child_hide(GtkWidget *submenu, gpointer data)
{
	GtkPopoverMenu *parent = data;
	if (!parent || !GTK_IS_POPOVER_MENU(parent))
		return;
	dtk_popover_menu_submenu_hidden(GTK_WIDGET(parent), submenu);
}

static GtkWidget *create_item_widget(GtkPopoverMenu *self, GtkWidget *items_box,
				     GMenuModel *model, gint index, const char *page_name,
				     gboolean iconic, guint depth)
{
	GtkPopoverMenuPrivate *priv = pm_priv(self);
	char *label = model_get_string(model, index, G_MENU_ATTRIBUTE_LABEL);
	char *action = model_get_string(model, index, G_MENU_ATTRIBUTE_ACTION);
	char *icon = model_get_string(model, index, G_MENU_ATTRIBUTE_ICON);
	char *verb_icon = model_get_string(model, index, "verb-icon");
	char *accel = model_get_string(model, index, "accel");
	char *hidden_when = model_get_string(model, index, "hidden-when");
	char *custom_id = model_get_string(model, index, "custom");
	gboolean use_markup = model_get_bool(model, index, "use-markup", FALSE);
	GVariant *target = g_menu_model_get_item_attribute_value(model, index,
								 G_MENU_ATTRIBUTE_TARGET, NULL);
	GMenuModel *submenu = model_get_link(model, index, G_MENU_LINK_SUBMENU);
	if (!icon && verb_icon)
		icon = g_strdup(verb_icon);
	g_free(verb_icon);
	verb_icon = NULL;

	GtkWidget *widget = NULL;
	if (custom_id) {
		GtkWidget *custom = pm_take_custom(self, custom_id);
		if (custom) {
			if (!gtk_widget_get_parent(custom)) {
				gtk_box_append(GTK_BOX(items_box), custom);
				g_signal_connect_object(custom, "notify::visible",
							 G_CALLBACK(on_item_visible_changed), self, 0);
			}
			widget = custom;
		}
		if (!custom) {
			/* Slot without widget yet: leave empty; add_child() rebuilds. */
			goto cleanup;
		}
		if (label)
			gtk_widget_set_tooltip_text(widget, label);
		goto cleanup;
	}
	if (!label && !action && !submenu && !verb_icon && !icon)
		goto cleanup;
	if (!label && !action && !submenu)
		goto cleanup;

	widget = dtk_model_button_new();
	if (label) {
		g_object_set(widget, "text", label, NULL);
		gtk_widget_set_tooltip_text(widget, label);
	}
	if (use_markup)
		g_object_set(widget, "use-markup", TRUE, NULL);
	if (icon && *icon)
		g_object_set(widget, "icon-name", icon, NULL);
	if (accel)
		g_object_set(widget, "accel", accel, NULL);
	if (action) {
		gtk_actionable_set_action_name(GTK_ACTIONABLE(widget), action);
		if (target)
			gtk_actionable_set_action_target_value(GTK_ACTIONABLE(widget), target);
	}
	if (submenu) {
		if (priv->flags & GTK_POPOVER_MENU_NESTED) {
			GtkWidget *child = gtk_popover_menu_new_from_model_full(submenu,
										 priv->flags);
			gtk_popover_set_position(GTK_POPOVER(child), GTK_POS_RIGHT);
			gtk_popover_set_has_arrow(GTK_POPOVER(child), FALSE);
			gtk_popover_set_cascade_popdown(GTK_POPOVER(child), TRUE);
			gtk_widget_set_valign(child, GTK_ALIGN_START);
			dtk_model_button_set_submenu(widget, child);
			g_signal_connect_object(child, "hide", G_CALLBACK(on_nested_child_hide),
						self, 0);
		} else {
			char *sub_label = label ? g_strdup(label) : g_strdup("submenu");
			char *unique = make_unique_page_name(self, sub_label, submenu, index);
			create_submenu_page(self, submenu, sub_label, page_name, icon, unique,
					    depth + 1);
			dtk_model_button_set_menu_name(widget, unique);
			g_free(unique);
			g_free(sub_label);
		}
	} else if (hidden_when) {
		dtk_model_button_set_hidden_when(widget, hidden_when);
		dtk_model_button_refresh_hidden_when(widget);
	}
	if (iconic && g_strcmp0(gtk_widget_get_css_name(widget), "modelbutton") == 0) {
		/* Iconic buttons display the verb-icon with the label as tooltip. */
		if (icon) {
			if (label) {
				g_object_set(widget, "text", "", NULL);
				gtk_widget_set_tooltip_text(widget, label);
			}
		}
	}
	g_signal_connect(widget, "notify::visible", G_CALLBACK(on_item_visible_changed), self);
	gtk_box_append(GTK_BOX(items_box), widget);

cleanup:
	g_free(label);
	g_free(action);
	g_free(icon);
	g_free(accel);
	g_free(hidden_when);
	g_free(custom_id);
	if (target)
		g_variant_unref(target);
	if (submenu)
		g_object_unref(submenu);
	return widget;
}

static void populate_model_indices(GtkPopoverMenu *self, GtkWidget *page_box, GMenuModel *model,
				   gint start, gint end, const char *label, const char *hint,
				   const char *page_name, guint depth)
{
	GtkPopoverMenuPrivate *priv = pm_priv(self);
	gboolean iconic = hint && (strcmp(hint, "horizontal-buttons") == 0 ||
				   strcmp(hint, "inline-buttons") == 0 ||
				   strcmp(hint, "circular-buttons") == 0);
	GtkWidget *items = new_section_box(self, page_box, label, hint);
	(void)priv;
	for (gint i = start; i < end; i++)
		create_item_widget(self, items, model, i, page_name, iconic, depth);
}

static void populate_model(GtkPopoverMenu *self, GtkWidget *page_box, GMenuModel *model,
			   const char *page_name, guint depth)
{
	if (!model || depth > 12)
		return;
	gint n = g_menu_model_get_n_items(model);
	gint plain_start = -1;
	for (gint i = 0; i < n; i++) {
		GMenuModel *section = model_get_link(model, i, G_MENU_LINK_SECTION);
		if (section) {
			if (plain_start >= 0) {
				populate_model_indices(self, page_box, model, plain_start, i,
						       NULL, NULL, page_name, depth);
				plain_start = -1;
			}
			char *label = model_get_string(model, i, G_MENU_ATTRIBUTE_LABEL);
			char *hint = model_get_string(model, i, "display-hint");
			char *text_dir = model_get_string(model, i, "text-direction");
			GtkWidget *items = new_section_box(self, page_box, label, hint);
			if (text_dir && hint && strcmp(hint, "horizontal-buttons") == 0) {
				GtkTextDirection dir = GTK_TEXT_DIR_NONE;
				if (strcmp(text_dir, "rtl") == 0)
					dir = GTK_TEXT_DIR_RTL;
				else if (strcmp(text_dir, "ltr") == 0)
					dir = GTK_TEXT_DIR_LTR;
				gtk_widget_set_direction(items, dir);
			}
			gboolean iconic = hint && (strcmp(hint, "horizontal-buttons") == 0 ||
						   strcmp(hint, "inline-buttons") == 0 ||
						   strcmp(hint, "circular-buttons") == 0);
			gint sn = g_menu_model_get_n_items(section);
			for (gint j = 0; j < sn; j++) {
				/* Sections in a section model are rare; flatten their items. */
				GMenuModel *nested = model_get_link(section, j,
								    G_MENU_LINK_SECTION);
				if (nested) {
					gint nn = g_menu_model_get_n_items(nested);
					for (gint k = 0; k < nn; k++)
						create_item_widget(self, items, nested, k,
								   page_name, iconic,
								   depth + 1);
					g_object_unref(nested);
				} else {
					create_item_widget(self, items, section, j, page_name,
							   iconic, depth + 1);
				}
			}
			g_free(label);
			g_free(hint);
			g_free(text_dir);
			g_object_unref(section);
		} else {
			if (plain_start < 0)
				plain_start = i;
		}
	}
	if (plain_start >= 0)
		populate_model_indices(self, page_box, model, plain_start, n, NULL, NULL,
				       page_name, depth);
}

static GtkWidget *create_submenu_page(GtkPopoverMenu *self, GMenuModel *submenu,
				      const char *label, const char *parent_name,
				      const char *icon, const char *unique, guint depth)
{
	GtkPopoverMenuPrivate *priv = pm_priv(self);
	if (!priv->stack)
		return NULL;
	GtkWidget *page_box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
	gtk_widget_add_css_class(page_box, "menu-page");
	DtkMenuPage *meta = g_new0(DtkMenuPage, 1);
	meta->name = g_strdup(unique);
	meta->label = g_strdup(label ? label : "");
	meta->parent_name = g_strdup(parent_name ? parent_name : "main");
	meta->page = page_box;
	meta->main_page = FALSE;
	g_ptr_array_add(priv->pages, meta);
	gtk_stack_add_named(GTK_STACK(priv->stack), page_box, unique);

	/* Title row acts as back button. */
	GtkWidget *title = dtk_model_button_new();
	gtk_widget_add_css_class(title, "menu-back");
	g_object_set(title, "text", label ? label : "", "role", 3, NULL);
	if (icon && *icon)
		g_object_set(title, "icon-name", icon, NULL);
	dtk_model_button_set_menu_name(title, parent_name ? parent_name : "main");
	gtk_widget_set_hexpand(title, TRUE);
	gtk_widget_set_halign(title, GTK_ALIGN_FILL);
	gtk_box_append(GTK_BOX(page_box), title);
	populate_model(self, page_box, submenu, unique, depth);
	return page_box;
}

/* ------------------------------------------------------------------ */
/* Model watching / rebuild                                            */
/* ------------------------------------------------------------------ */

static void on_model_items_changed(GMenuModel *model, gint position, gint removed, gint added,
				   gpointer data);

static void pm_watch_model(GtkPopoverMenu *self, GMenuModel *model, guint depth)
{
	GtkPopoverMenuPrivate *priv = pm_priv(self);
	if (!model || depth > 12)
		return;
	for (guint i = 0; i < priv->model_watches->len; i++) {
		DtkMenuModelWatch *watch = g_ptr_array_index(priv->model_watches, i);
		if (watch->model == model)
			return;
	}
	DtkMenuModelWatch *watch = g_new0(DtkMenuModelWatch, 1);
	watch->model = g_object_ref(model);
	watch->handler = g_signal_connect(model, "items-changed",
					  G_CALLBACK(on_model_items_changed), self);
	g_ptr_array_add(priv->model_watches, watch);
	gint n = g_menu_model_get_n_items(model);
	for (gint i = 0; i < n; i++) {
		GMenuModel *sec = model_get_link(model, i, G_MENU_LINK_SECTION);
		if (sec) {
			pm_watch_model(self, sec, depth + 1);
			g_object_unref(sec);
		}
		if (!(priv->flags & GTK_POPOVER_MENU_NESTED)) {
			GMenuModel *sub = model_get_link(model, i, G_MENU_LINK_SUBMENU);
			if (sub) {
				pm_watch_model(self, sub, depth + 1);
				g_object_unref(sub);
			}
		}
	}
}

static void pm_disconnect_models(GtkPopoverMenu *self)
{
	GtkPopoverMenuPrivate *priv = pm_priv(self);
	if (priv->model_watches)
		g_ptr_array_set_size(priv->model_watches, 0);
}

static void pm_clear_pages(GtkPopoverMenu *self)
{
	GtkPopoverMenuPrivate *priv = pm_priv(self);
	if (priv->customs) {
		for (guint i = 0; i < priv->customs->len; i++) {
			DtkMenuCustom *custom = g_ptr_array_index(priv->customs, i);
			if (custom->widget && gtk_widget_get_parent(custom->widget))
				gtk_widget_unparent(custom->widget);
		}
	}
	if (priv->stack) {
		GtkWidget *child;
		while ((child = gtk_widget_get_first_child(priv->stack)))
			gtk_stack_remove(GTK_STACK(priv->stack), child);
	}
	if (priv->pages)
		g_ptr_array_set_size(priv->pages, 0);
	if (priv->active_item) {
		g_object_remove_weak_pointer(G_OBJECT(priv->active_item),
					     (gpointer *)&priv->active_item);
		priv->active_item = NULL;
	}
	if (priv->open_submenu) {
		g_object_remove_weak_pointer(G_OBJECT(priv->open_submenu),
					     (gpointer *)&priv->open_submenu);
		priv->open_submenu = NULL;
	}
}

static void pm_rebuild_contents(GtkPopoverMenu *self)
{
	GtkPopoverMenuPrivate *priv = pm_priv(self);
	if (priv->rebuilding)
		return;
	priv->rebuilding = TRUE;
	char *previous_page = NULL;
	if (priv->stack) {
		const char *visible = gtk_stack_get_visible_child_name(GTK_STACK(priv->stack));
		if (visible && strcmp(visible, "main") != 0)
			previous_page = g_strdup(visible);
	}
	pm_disconnect_models(self);
	pm_clear_pages(self);
	priv->rebuilding = FALSE;

	if (priv->model && priv->stack) {
		GtkWidget *page_box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
		gtk_widget_add_css_class(page_box, "menu-page");
		DtkMenuPage *main_page = g_new0(DtkMenuPage, 1);
		main_page->name = g_strdup("main");
		main_page->label = g_strdup("");
		main_page->page = page_box;
		main_page->main_page = TRUE;
		g_ptr_array_add(priv->pages, main_page);
		gtk_stack_add_named(GTK_STACK(priv->stack), page_box, "main");
		populate_model(self, page_box, priv->model, "main", 0);
	}

	if (previous_page) {
		if (pm_find_page(self, previous_page))
			gtk_stack_set_visible_child_name(GTK_STACK(priv->stack), previous_page);
		else
			gtk_stack_set_visible_child_name(GTK_STACK(priv->stack), "main");
		g_free(previous_page);
	} else if (priv->stack) {
		GtkWidget *main_child =
			gtk_stack_get_child_by_name(GTK_STACK(priv->stack), "main");
		if (main_child)
			gtk_stack_set_visible_child(GTK_STACK(priv->stack), main_child);
	}
	if (priv->model)
		pm_watch_model(self, priv->model, 0);
	pm_sync_separators(self);
	pm_notify_visible_submenu(self);
	GtkWidget *widget = GTK_WIDGET(self);
	GtkWindow *window = dtk_widget_get_window(widget);
	if (window) {
		dtk_window_request_layout(window);
		gtk_widget_queue_draw(widget);
	}
	gtk_widget_queue_resize(widget);
}

static void on_model_items_changed(GMenuModel *model, gint position, gint removed, gint added,
				   gpointer data)
{
	(void)model;
	(void)position;
	(void)removed;
	(void)added;
	GtkPopoverMenu *self = data;
	pm_rebuild_contents(self);
}

/* ------------------------------------------------------------------ */
/* Focus/page navigation                                               */
/* ------------------------------------------------------------------ */

static void pm_switch_to_page(GtkPopoverMenu *self, DtkMenuPage *page, gboolean focus,
			      GtkWidget *focus_widget)
{
	GtkPopoverMenuPrivate *priv = pm_priv(self);
	if (!page || !page->page || !priv->stack)
		return;
	GtkWidget *current = gtk_stack_get_visible_child(GTK_STACK(priv->stack));
	if (current != page->page) {
		priv->updating_page = TRUE;
		gtk_stack_set_visible_child(GTK_STACK(priv->stack), page->page);
		priv->updating_page = FALSE;
		pm_notify_visible_submenu(self);
	}
	if (focus) {
		if (focus_widget && gtk_widget_get_visible(focus_widget) &&
		    gtk_widget_is_sensitive(focus_widget)) {
			gtk_widget_grab_focus(focus_widget);
		} else {
			gtk_widget_child_focus(page->page, GTK_DIR_TAB_FORWARD);
		}
	}
	dtk_window_request_layout(dtk_widget_get_window(GTK_WIDGET(self)));
}

static void pm_focus_first_on_page(GtkPopoverMenu *self, DtkMenuPage *page)
{
	(void)self;
	if (!page || !page->page)
		return;
	gtk_widget_child_focus(page->page, GTK_DIR_TAB_FORWARD);
}

gboolean dtk_popover_menu_activate_submenu(GtkWidget *popover, GtkWidget *button)
{
	if (!popover || !GTK_IS_POPOVER_MENU(popover) || !button)
		return FALSE;
	GtkPopoverMenu *self = GTK_POPOVER_MENU(popover);
	GtkPopoverMenuPrivate *priv = pm_priv(self);
	int role = 0;
	g_object_get(button, "role", &role, NULL);
	if (role == 3)
		return dtk_popover_menu_go_back(popover);
	char *target = NULL;
	g_object_get(button, "menu-name", &target, NULL);
	if (!target)
		return FALSE;
	DtkMenuPage *page = pm_find_page(self, target);
	if (!page) {
		g_free(target);
		return FALSE;
	}
	DtkMenuPage *current = pm_current_page(self);
	if (current) {
		g_free(page->parent_name);
		page->parent_name = g_strdup(current->name ? current->name : "main");
	}
	pm_set_page_parent_button(page, button);
	if (current && current->page == page->page) {
		g_free(target);
		return TRUE;
	}
	pm_switch_to_page(self, page, TRUE, NULL);
	/* Focus the title/back row or first item on the new page. */
	if (!gtk_window_get_focus(dtk_widget_get_window(GTK_WIDGET(self))) ||
	    gtk_window_get_focus(dtk_widget_get_window(GTK_WIDGET(self))) == button)
		pm_focus_first_on_page(self, page);
	g_free(target);
	(void)priv;
	return TRUE;
}

gboolean dtk_popover_menu_go_back(GtkWidget *popover)
{
	if (!popover || !GTK_IS_POPOVER_MENU(popover))
		return FALSE;
	GtkPopoverMenu *self = GTK_POPOVER_MENU(popover);
	GtkPopoverMenuPrivate *priv = pm_priv(self);
	if (priv->open_submenu) {
		GtkWidget *submenu = priv->open_submenu;
		priv->open_submenu = NULL;
		if (GTK_IS_POPOVER_MENU(submenu))
			dtk_popover_menu_set_parent_menu(submenu, NULL);
		if (gtk_widget_get_visible(submenu))
			gtk_widget_set_visible(submenu, FALSE);
		if (priv->active_item && gtk_widget_get_visible(priv->active_item))
			gtk_widget_grab_focus(priv->active_item);
		return TRUE;
	}
	DtkMenuPage *current = pm_current_page(self);
	if (current && !current->main_page) {
		DtkMenuPage *parent = pm_find_page(self, current->parent_name);
		if (!parent)
			parent = pm_find_page(self, "main");
		GtkWidget *focus_button = current->parent_button;
		if (focus_button)
			g_object_ref(focus_button);
		if (parent)
			pm_switch_to_page(self, parent, TRUE,
					  focus_button ? focus_button : NULL);
		if (focus_button)
			g_object_unref(focus_button);
		return TRUE;
	}
	if (priv->parent_menu) {
		GtkWidget *parent = priv->parent_menu;
		GtkWidget *parent_active =
			GTK_IS_POPOVER_MENU(parent) ?
				pm_priv(GTK_POPOVER_MENU(parent))->active_item :
				NULL;
		dtk_popover_menu_set_parent_menu(popover, NULL);
		gtk_widget_set_visible(GTK_WIDGET(popover), FALSE);
		if (parent_active && gtk_widget_get_visible(parent_active))
			gtk_widget_grab_focus(parent_active);
		return TRUE;
	}
	/* Root menu consumes Left without closing. */
	return TRUE;
}

void dtk_popover_menu_submenu_shown(GtkWidget *popover, GtkWidget *button, GtkWidget *submenu)
{
	if (!popover || !GTK_IS_POPOVER_MENU(popover) || !submenu)
		return;
	GtkPopoverMenu *self = GTK_POPOVER_MENU(popover);
	GtkPopoverMenuPrivate *priv = pm_priv(self);
	if (priv->open_submenu && priv->open_submenu != submenu) {
		GtkWidget *old = priv->open_submenu;
		g_object_remove_weak_pointer(G_OBJECT(old), (gpointer *)&priv->open_submenu);
		priv->open_submenu = NULL;
		if (GTK_IS_POPOVER_MENU(old))
			dtk_popover_menu_set_parent_menu(old, NULL);
		if (gtk_widget_get_visible(old))
			gtk_popover_popdown(GTK_POPOVER(old));
	} else if (priv->open_submenu == submenu) {
		return;
	}
	priv->open_submenu = submenu;
	g_object_add_weak_pointer(G_OBJECT(submenu), (gpointer *)&priv->open_submenu);
	if (GTK_IS_POPOVER_MENU(submenu))
		dtk_popover_menu_set_parent_menu(submenu, popover);
	if (button)
		dtk_popover_menu_set_active_item(popover, button);
}

void dtk_popover_menu_submenu_hidden(GtkWidget *popover, GtkWidget *submenu)
{
	if (!popover || !GTK_IS_POPOVER_MENU(popover))
		return;
	GtkPopoverMenuPrivate *priv = pm_priv(GTK_POPOVER_MENU(popover));
	if (priv->open_submenu == submenu) {
		if (priv->open_submenu)
			g_object_remove_weak_pointer(G_OBJECT(priv->open_submenu),
						     (gpointer *)&priv->open_submenu);
		priv->open_submenu = NULL;
	}
	if (submenu && GTK_IS_POPOVER_MENU(submenu))
		dtk_popover_menu_set_parent_menu(submenu, NULL);
}

GtkWidget *dtk_popover_menu_get_open_submenu(GtkWidget *popover)
{
	return popover && GTK_IS_POPOVER_MENU(popover) ?
		       pm_priv(GTK_POPOVER_MENU(popover))->open_submenu :
		       NULL;
}

void dtk_popover_menu_set_open_submenu(GtkWidget *popover, GtkWidget *submenu)
{
	if (!popover || !GTK_IS_POPOVER_MENU(popover))
		return;
	GtkPopoverMenuPrivate *priv = pm_priv(GTK_POPOVER_MENU(popover));
	if (priv->open_submenu == submenu)
		return;
	if (priv->open_submenu)
		g_object_remove_weak_pointer(G_OBJECT(priv->open_submenu),
					     (gpointer *)&priv->open_submenu);
	priv->open_submenu = submenu;
	if (submenu)
		g_object_add_weak_pointer(G_OBJECT(submenu),
					  (gpointer *)&priv->open_submenu);
}

GtkWidget *dtk_popover_menu_get_parent_menu(GtkWidget *popover)
{
	return popover && GTK_IS_POPOVER_MENU(popover) ?
		       pm_priv(GTK_POPOVER_MENU(popover))->parent_menu :
		       NULL;
}

void dtk_popover_menu_set_parent_menu(GtkWidget *popover, GtkWidget *parent)
{
	if (!popover || !GTK_IS_POPOVER_MENU(popover))
		return;
	pm_priv(GTK_POPOVER_MENU(popover))->parent_menu = parent;
}

void dtk_popover_menu_set_active_item(GtkWidget *popover, GtkWidget *item)
{
	if (!popover || !GTK_IS_POPOVER_MENU(popover))
		return;
	GtkPopoverMenuPrivate *priv = pm_priv(GTK_POPOVER_MENU(popover));
	if (priv->active_item == item)
		return;
	if (priv->active_item) {
		gtk_widget_unset_state_flags(priv->active_item, GTK_STATE_FLAG_SELECTED);
		g_object_remove_weak_pointer(G_OBJECT(priv->active_item),
					     (gpointer *)&priv->active_item);
		priv->active_item = NULL;
	}
	if (item) {
		priv->active_item = item;
		g_object_add_weak_pointer(G_OBJECT(item), (gpointer *)&priv->active_item);
		gtk_widget_set_state_flags(item, GTK_STATE_FLAG_SELECTED, FALSE);
	}
}

GtkWidget *dtk_popover_menu_get_visible_page(GtkWidget *popover)
{
	if (!popover || !GTK_IS_POPOVER_MENU(popover))
		return NULL;
	GtkPopoverMenuPrivate *priv = pm_priv(GTK_POPOVER_MENU(popover));
	return priv->stack ? gtk_stack_get_visible_child(GTK_STACK(priv->stack)) : NULL;
}

GtkWidget *dtk_popover_menu_get_main_page(GtkWidget *popover)
{
	if (!popover || !GTK_IS_POPOVER_MENU(popover))
		return NULL;
	DtkMenuPage *page = pm_find_page(GTK_POPOVER_MENU(popover), "main");
	return page ? page->page : NULL;
}

GtkWidget *dtk_popover_menu_get_page_parent_button(GtkWidget *popover, GtkWidget *page_widget)
{
	if (!popover || !GTK_IS_POPOVER_MENU(popover))
		return NULL;
	DtkMenuPage *page = pm_find_page_by_widget(GTK_POPOVER_MENU(popover), page_widget);
	return page ? page->parent_button : NULL;
}

gboolean dtk_popover_menu_is_sliding_page(GtkWidget *popover, GtkWidget *page_widget)
{
	if (!popover || !GTK_IS_POPOVER_MENU(popover))
		return FALSE;
	DtkMenuPage *page = pm_find_page_by_widget(GTK_POPOVER_MENU(popover), page_widget);
	return page && !page->main_page;
}

/* ------------------------------------------------------------------ */
/* Keyboard helpers (mnemonics, accelerators, page back)               */
/* ------------------------------------------------------------------ */

static gboolean button_matches_mnemonic(GtkWidget *button, guint keyval)
{
	if (!button || !gtk_widget_get_visible(button) || !gtk_widget_is_sensitive(button))
		return FALSE;
	char *text = NULL;
	g_object_get(button, "text", &text, NULL);
	if (!text)
		return FALSE;
	gchar want = (keyval < 128) ? g_ascii_tolower((gchar)keyval) : 0;
	gboolean match = FALSE;
	for (const char *p = text; want && *p; p++) {
		if (*p == '_' && p[1]) {
			if (g_ascii_tolower(p[1]) == want)
				match = TRUE;
			break;
		}
	}
	g_free(text);
	return match;
}

static gboolean button_matches_accel(GtkWidget *button, GdkEvent *event)
{
	char *accel = NULL;
	g_object_get(button, "accel", &accel, NULL);
	if (!accel)
		return FALSE;
	guint kv = 0;
	GdkModifierType mods = 0;
	gboolean ok = dtk_accel_parse(accel, &kv, &mods);
	if (ok && dtk_key_event_matches_accel(event, kv, mods)) {
		g_free(accel);
		return TRUE;
	}
	/* Also tolerate uppercase final character in a human accel label being
	 * matched against an unshifted letter when Shift wasn't explicit. */
	if (!ok) {
		g_free(accel);
		return FALSE;
	}
	g_free(accel);
	return FALSE;
}

static gboolean search_and_activate(GtkWidget *widget, GdkEvent *event, guint keyval,
				    gboolean mnemonic)
{
	if (!widget || !gtk_widget_get_visible(widget))
		return FALSE;
	if (GTK_IS_STACK(widget)) {
		GtkWidget *page = gtk_stack_get_visible_child(GTK_STACK(widget));
		return page ? search_and_activate(page, event, keyval, mnemonic) : FALSE;
	}
	if (g_strcmp0(gtk_widget_get_css_name(widget), "modelbutton") == 0) {
		gboolean match = mnemonic ? button_matches_mnemonic(widget, keyval) :
					    button_matches_accel(widget, event);
		if (match && gtk_widget_is_sensitive(widget)) {
			g_signal_emit_by_name(widget, "clicked");
			return TRUE;
		}
	}
	for (GtkWidget *child = gtk_widget_get_first_child(widget); child;
	     child = gtk_widget_get_next_sibling(child)) {
		if (search_and_activate(child, event, keyval, mnemonic))
			return TRUE;
	}
	return FALSE;
}

gboolean dtk_popover_menu_handle_key(GtkWidget *popover, GdkEvent *event)
{
	if (!popover || !GTK_IS_POPOVER_MENU(popover))
		return FALSE;
	GtkPopoverMenu *self = GTK_POPOVER_MENU(popover);
	GtkPopoverMenuPrivate *priv = pm_priv(self);
	guint keyval = gdk_key_event_get_keyval(event);
	GdkModifierType mods = gdk_event_get_modifier_state(event);
	if (keyval == GDK_KEY_Left || keyval == GDK_KEY_KP_Left) {
		return dtk_popover_menu_go_back(popover);
	}
	if (keyval == GDK_KEY_Escape) {
		if (priv->open_submenu) {
			dtk_popover_menu_go_back(popover);
			return TRUE;
		}
		return FALSE;
	}
	if (keyval == GDK_KEY_Right || keyval == GDK_KEY_KP_Right)
		return FALSE;
	gboolean alt = (mods & GDK_ALT_MASK) != 0;
	if (alt && ((keyval >= 'a' && keyval <= 'z') || (keyval >= 'A' && keyval <= 'Z'))) {
		if (priv->stack && search_and_activate(priv->stack, event, keyval, TRUE)) {
			gtk_popover_set_mnemonics_visible(GTK_POPOVER(self), TRUE);
			return TRUE;
		}
	}
	/* Match accelerator labels of visible menu items. */
	if (!alt && priv->stack && search_and_activate(priv->stack, event, keyval, FALSE))
		return TRUE;
	return FALSE;
}

/* ------------------------------------------------------------------ */
/* GtkPopoverMenu signal handlers / lifecycle                          */
/* ------------------------------------------------------------------ */

static void on_stack_visible_child_changed(GObject *object, GParamSpec *pspec, gpointer data)
{
	(void)object;
	(void)pspec;
	GtkPopoverMenu *self = data;
	if (pm_priv(self)->updating_page)
		return;
	pm_notify_visible_submenu(self);
}

static void on_menu_show(GtkWidget *widget, gpointer data)
{
	(void)data;
	GtkPopoverMenu *self = GTK_POPOVER_MENU(widget);
	GtkPopoverMenuPrivate *priv = pm_priv(self);
	priv->rebuilding = TRUE;
	if (priv->stack) {
		GtkWidget *main_page = gtk_stack_get_child_by_name(GTK_STACK(priv->stack), "main");
		if (main_page && gtk_stack_get_visible_child(GTK_STACK(priv->stack)) != main_page)
			gtk_stack_set_visible_child(GTK_STACK(priv->stack), main_page);
	}
	priv->rebuilding = FALSE;
	dtk_popover_menu_set_active_item(widget, NULL);
	pm_notify_visible_submenu(self);
}

static void on_menu_hide(GtkWidget *widget, gpointer data)
{
	(void)data;
	GtkPopoverMenu *self = GTK_POPOVER_MENU(widget);
	GtkPopoverMenuPrivate *priv = pm_priv(self);
	if (priv->open_submenu) {
		GtkWidget *submenu = priv->open_submenu;
		dtk_popover_menu_submenu_hidden(widget, submenu);
		if (gtk_widget_get_visible(submenu))
			gtk_popover_popdown(GTK_POPOVER(submenu));
	}
	dtk_popover_menu_set_active_item(widget, NULL);
	if (priv->stack) {
		GtkWidget *main_page = gtk_stack_get_child_by_name(GTK_STACK(priv->stack), "main");
		if (main_page) {
			priv->updating_page = TRUE;
			gtk_stack_set_visible_child(GTK_STACK(priv->stack), main_page);
			priv->updating_page = FALSE;
		}
	}
	pm_notify_visible_submenu(self);
}

/* ------------------------------------------------------------------ */
/* Properties / disposal                                               */
/* ------------------------------------------------------------------ */

static void gtk_popover_menu_set_property(GObject *object, guint prop_id, const GValue *value,
					  GParamSpec *pspec)
{
	(void)pspec;
	GtkPopoverMenu *self = GTK_POPOVER_MENU(object);
	switch (prop_id) {
	case PM_PROP_MENU_MODEL:
		gtk_popover_menu_set_menu_model(self, g_value_get_object(value));
		break;
	case PM_PROP_FLAGS:
		gtk_popover_menu_set_flags(self, (GtkPopoverMenuFlags)g_value_get_int(value));
		break;
	case PM_PROP_VISIBLE_SUBMENU: {
		const char *name = g_value_get_string(value);
		if (!name)
			name = "main";
		GtkPopoverMenuPrivate *priv = pm_priv(self);
		if (priv->stack && gtk_stack_get_child_by_name(GTK_STACK(priv->stack), name)) {
			priv->updating_page = TRUE;
			gtk_stack_set_visible_child_name(GTK_STACK(priv->stack), name);
			priv->updating_page = FALSE;
			pm_notify_visible_submenu(self);
		}
		break;
	}
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
		break;
	}
}

static void gtk_popover_menu_get_property(GObject *object, guint prop_id, GValue *value,
					  GParamSpec *pspec)
{
	(void)pspec;
	GtkPopoverMenu *self = GTK_POPOVER_MENU(object);
	GtkPopoverMenuPrivate *priv = pm_priv(self);
	switch (prop_id) {
	case PM_PROP_MENU_MODEL:
		g_value_set_object(value, priv->model);
		break;
	case PM_PROP_FLAGS:
		g_value_set_int(value, (int)priv->flags);
		break;
	case PM_PROP_VISIBLE_SUBMENU: {
		const char *name = NULL;
		if (priv->stack)
			name = gtk_stack_get_visible_child_name(GTK_STACK(priv->stack));
		g_value_set_string(value, name ? name : "main");
		break;
	}
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
		break;
	}
}

static void gtk_popover_menu_dispose(GObject *object)
{
	GtkPopoverMenu *self = GTK_POPOVER_MENU(object);
	GtkPopoverMenuPrivate *priv = pm_priv(self);
	if (priv->model_watches) {
		g_ptr_array_unref(priv->model_watches);
		priv->model_watches = NULL;
	}
	if (priv->open_submenu) {
		g_object_remove_weak_pointer(G_OBJECT(priv->open_submenu),
					     (gpointer *)&priv->open_submenu);
		priv->open_submenu = NULL;
	}
	if (priv->active_item) {
		g_object_remove_weak_pointer(G_OBJECT(priv->active_item),
					     (gpointer *)&priv->active_item);
		priv->active_item = NULL;
	}
	if (priv->model) {
		g_object_unref(priv->model);
		priv->model = NULL;
	}
	if (priv->customs) {
		for (guint i = 0; i < priv->customs->len; i++) {
			DtkMenuCustom *custom = g_ptr_array_index(priv->customs, i);
			if (custom->widget && gtk_widget_get_parent(custom->widget))
				gtk_widget_unparent(custom->widget);
		}
		g_ptr_array_unref(priv->customs);
		priv->customs = NULL;
	}
	if (priv->pages) {
		g_ptr_array_unref(priv->pages);
		priv->pages = NULL;
	}
	priv->stack = NULL;
	priv->scroller = NULL;
	priv->content = NULL;
	G_OBJECT_CLASS(gtk_popover_menu_parent_class)->dispose(object);
}

static void gtk_popover_menu_class_init(GtkPopoverMenuClass *klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS(klass);
	object_class->set_property = gtk_popover_menu_set_property;
	object_class->get_property = gtk_popover_menu_get_property;
	object_class->dispose = gtk_popover_menu_dispose;

	pm_props[PM_PROP_MENU_MODEL] =
		g_param_spec_object("menu-model", "Menu model", "Menu model", G_TYPE_MENU_MODEL,
				    G_PARAM_READWRITE);
	pm_props[PM_PROP_FLAGS] =
		g_param_spec_int("flags", "Flags", "Popover menu flags", 0, 1,
				 GTK_POPOVER_MENU_SLIDING, G_PARAM_READWRITE);
	pm_props[PM_PROP_VISIBLE_SUBMENU] =
		g_param_spec_string("visible-submenu", "Visible submenu",
				    "Name of the visible submenu page", "main",
				    G_PARAM_READWRITE);
	g_object_class_install_properties(object_class, N_PM_PROPS, pm_props);
}

static void gtk_popover_menu_init(GtkPopoverMenu *self)
{
	GtkPopoverMenuPrivate *priv = pm_priv(self);
	GtkWidget *widget = GTK_WIDGET(self);
	priv->flags = GTK_POPOVER_MENU_SLIDING;
	priv->model_watches = g_ptr_array_new_with_free_func(model_watch_free);
	priv->customs = g_ptr_array_new_with_free_func(custom_free);
	priv->pages = g_ptr_array_new_with_free_func(menu_page_free);
	gtk_widget_add_css_class(widget, "menu");
	gtk_widget_set_accessible_role(widget, GTK_ACCESSIBLE_ROLE_MENU);
	gtk_popover_set_cascade_popdown(GTK_POPOVER(self), TRUE);

	/* GtkScrolledWindow wrapping the stack; set as popover child directly. */
	priv->scroller = gtk_scrolled_window_new();
	priv->content = priv->scroller;
	gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(priv->scroller),
				       GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
	gtk_widget_add_css_class(priv->scroller, "menu-scroller");

	priv->stack = gtk_stack_new();
	gtk_stack_set_vhomogeneous(GTK_STACK(priv->stack), FALSE);
	gtk_stack_set_transition_type(GTK_STACK(priv->stack),
				      GTK_STACK_TRANSITION_TYPE_SLIDE_LEFT_RIGHT);
	gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(priv->scroller), priv->stack);
	g_signal_connect(priv->stack, "notify::visible-child-name",
			 G_CALLBACK(on_stack_visible_child_changed), self);
	gtk_popover_set_child(GTK_POPOVER(self), priv->scroller);
	g_signal_connect(self, "show", G_CALLBACK(on_menu_show), NULL);
	g_signal_connect(self, "hide", G_CALLBACK(on_menu_hide), NULL);
}

/* ------------------------------------------------------------------ */
/* GtkBuildable                                                        */
/* ------------------------------------------------------------------ */

static void popover_menu_buildable_add_child(GtkBuildable *buildable, GtkBuilder *builder,
					     GObject *child, const char *type)
{
	(void)builder;
	if (child && GTK_IS_WIDGET(child)) {
		if (!type) {
			dtk_widget_buildable_default_add_child(buildable, builder, child, type);
			return;
		}
		if (!gtk_popover_menu_add_child(GTK_POPOVER_MENU(buildable), GTK_WIDGET(child),
						type))
			g_warning("GtkPopoverMenu: no such custom attribute: %s", type);
	}
}

static void popover_menu_buildable_iface_init(GtkBuildableIface *iface)
{
	iface->add_child = popover_menu_buildable_add_child;
}

/* ------------------------------------------------------------------ */
/* Public API                                                          */
/* ------------------------------------------------------------------ */

GtkWidget *gtk_popover_menu_new_from_model(GMenuModel *model)
{
	return gtk_popover_menu_new_from_model_full(model, GTK_POPOVER_MENU_SLIDING);
}

GtkWidget *gtk_popover_menu_new_from_model_full(GMenuModel *model, GtkPopoverMenuFlags flags)
{
	g_return_val_if_fail(model == NULL || G_IS_MENU_MODEL(model), NULL);
	GtkWidget *widget = g_object_new(GTK_TYPE_POPOVER_MENU, NULL);
	gtk_popover_menu_set_flags(GTK_POPOVER_MENU(widget), flags);
	gtk_popover_menu_set_menu_model(GTK_POPOVER_MENU(widget), model);
	return widget;
}

void gtk_popover_menu_set_menu_model(GtkPopoverMenu *popover, GMenuModel *model)
{
	g_return_if_fail(GTK_IS_POPOVER_MENU(popover));
	g_return_if_fail(model == NULL || G_IS_MENU_MODEL(model));
	GtkPopoverMenuPrivate *priv = pm_priv(popover);
	if (priv->model == model)
		return;
	if (priv->model) {
		g_object_unref(priv->model);
		priv->model = NULL;
	}
	if (model)
		priv->model = g_object_ref(model);
	pm_rebuild_contents(popover);
	if (pm_props[PM_PROP_MENU_MODEL])
		g_object_notify_by_pspec(G_OBJECT(popover), pm_props[PM_PROP_MENU_MODEL]);
}

GMenuModel *gtk_popover_menu_get_menu_model(GtkPopoverMenu *popover)
{
	g_return_val_if_fail(GTK_IS_POPOVER_MENU(popover), NULL);
	return pm_priv(popover)->model;
}

void gtk_popover_menu_set_flags(GtkPopoverMenu *popover, GtkPopoverMenuFlags flags)
{
	g_return_if_fail(GTK_IS_POPOVER_MENU(popover));
	GtkPopoverMenuPrivate *priv = pm_priv(popover);
	if (priv->flags == flags)
		return;
	priv->flags = flags;
	if (priv->stack)
		gtk_stack_set_transition_type(GTK_STACK(priv->stack),
					      (flags & GTK_POPOVER_MENU_NESTED) ?
						      GTK_STACK_TRANSITION_TYPE_NONE :
						      GTK_STACK_TRANSITION_TYPE_SLIDE_LEFT_RIGHT);
	if (priv->model)
		pm_rebuild_contents(popover);
	if (pm_props[PM_PROP_FLAGS])
		g_object_notify_by_pspec(G_OBJECT(popover), pm_props[PM_PROP_FLAGS]);
}

GtkPopoverMenuFlags gtk_popover_menu_get_flags(GtkPopoverMenu *popover)
{
	g_return_val_if_fail(GTK_IS_POPOVER_MENU(popover), 0);
	return pm_priv(popover)->flags;
}

gboolean gtk_popover_menu_add_child(GtkPopoverMenu *popover, GtkWidget *child, const char *id)
{
	g_return_val_if_fail(GTK_IS_POPOVER_MENU(popover), FALSE);
	g_return_val_if_fail(GTK_IS_WIDGET(child), FALSE);
	g_return_val_if_fail(id != NULL, FALSE);
	GtkPopoverMenuPrivate *priv = pm_priv(popover);
	if (!priv->model || !model_has_custom_id(priv->model, id, 0))
		return FALSE;
	for (guint i = 0; i < priv->customs->len; i++) {
		DtkMenuCustom *custom = g_ptr_array_index(priv->customs, i);
		if (g_strcmp0(custom->id, id) == 0)
			return custom->widget == child;
	}
	if (gtk_widget_get_parent(child))
		return FALSE;
	DtkMenuCustom *custom = g_new0(DtkMenuCustom, 1);
	custom->id = g_strdup(id);
	custom->widget = g_object_ref_sink(child);
	g_ptr_array_add(priv->customs, custom);
	pm_rebuild_contents(popover);
	return TRUE;
}

gboolean gtk_popover_menu_remove_child(GtkPopoverMenu *popover, GtkWidget *child)
{
	g_return_val_if_fail(GTK_IS_POPOVER_MENU(popover), FALSE);
	g_return_val_if_fail(GTK_IS_WIDGET(child), FALSE);
	GtkPopoverMenuPrivate *priv = pm_priv(popover);
	if (!priv->customs)
		return FALSE;
	for (guint i = 0; i < priv->customs->len; i++) {
		DtkMenuCustom *custom = g_ptr_array_index(priv->customs, i);
		if (custom->widget == child) {
			if (gtk_widget_get_parent(child))
				gtk_widget_unparent(child);
			g_ptr_array_remove_index(priv->customs, i);
			pm_rebuild_contents(popover);
			return TRUE;
		}
	}
	return FALSE;
}
