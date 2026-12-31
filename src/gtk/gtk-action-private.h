/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* Internal action helper and widget action resolution for DTK GTK. */
#ifndef DTK_GTK_ACTION_PRIVATE_H
#define DTK_GTK_ACTION_PRIVATE_H

#include "gtk-private.h"

G_BEGIN_DECLS

typedef struct DtkActionHelper DtkActionHelper;

DtkActionHelper *dtk_action_helper_new(GtkWidget *widget);
void dtk_action_helper_free(DtkActionHelper *helper);
void dtk_action_helper_set_action_name(DtkActionHelper *helper, const char *action_name);
const char *dtk_action_helper_get_action_name(DtkActionHelper *helper);
void dtk_action_helper_set_target_value(DtkActionHelper *helper, GVariant *target_value);
GVariant *dtk_action_helper_get_target_value(DtkActionHelper *helper);
gboolean dtk_action_helper_activate(DtkActionHelper *helper);
gboolean dtk_action_helper_get_enabled(DtkActionHelper *helper);
gboolean dtk_action_helper_get_active(DtkActionHelper *helper);
gboolean dtk_action_helper_get_present(DtkActionHelper *helper);
int dtk_action_helper_get_role(DtkActionHelper *helper); /* GtkButtonRole numeric */
void dtk_action_helper_refresh(DtkActionHelper *helper);
void dtk_action_helper_action_context_changed(GtkWidget *widget);

/* Variant boxed type used for action-target properties on DTK widgets. */
DTK_PUBLIC GType dtk_variant_boxed_get_type(void);

/* Internal action query/change/activate helpers. */
gboolean dtk_widget_query_action(GtkWidget *widget, const char *name, gboolean *enabled,
				 const GVariantType **parameter_type,
				 const GVariantType **state_type, GVariant **state);
gboolean dtk_widget_activate_action_internal(GtkWidget *widget, const char *name,
					     GVariant *parameter);
guint dtk_widget_class_get_activate_signal(GtkWidget *widget);
gboolean dtk_class_shortcut_activate(GtkWidget *widget, guint keyval, GdkModifierType modifiers);
gboolean dtk_widget_class_activate_binding(GtkWidget *widget, guint keyval,
					    GdkModifierType modifiers);

G_END_DECLS

#endif /* DTK_GTK_ACTION_PRIVATE_H */
