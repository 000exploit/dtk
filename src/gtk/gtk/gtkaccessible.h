/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK GtkAccessible interface subset (announcement only). */
#ifndef __GTK_ACCESSIBLE_H__
#define __GTK_ACCESSIBLE_H__

#include <glib-object.h>
#include <gtk/gtkenums.h>
#include <gtk/gtktypes.h>

G_BEGIN_DECLS

#ifndef DTK_PUBLIC
#define DTK_PUBLIC __attribute__((__visibility__("default")))
#endif



typedef enum {
	GTK_ACCESSIBLE_STATE_BUSY,
	GTK_ACCESSIBLE_STATE_CHECKED,
	GTK_ACCESSIBLE_STATE_DISABLED,
	GTK_ACCESSIBLE_STATE_EXPANDED,
	GTK_ACCESSIBLE_STATE_HIDDEN,
	GTK_ACCESSIBLE_STATE_INVALID,
	GTK_ACCESSIBLE_STATE_PRESSED,
	GTK_ACCESSIBLE_STATE_SELECTED,
	GTK_ACCESSIBLE_STATE_VISITED
} GtkAccessibleState;

typedef enum {
	GTK_ACCESSIBLE_TRISTATE_FALSE,
	GTK_ACCESSIBLE_TRISTATE_TRUE,
	GTK_ACCESSIBLE_TRISTATE_MIXED
} GtkAccessibleTristate;

typedef struct _GtkAccessible GtkAccessible;
typedef struct _GdkDisplay GdkDisplay;

typedef enum {
	GTK_ACCESSIBLE_PLATFORM_STATE_FOCUSABLE,
	GTK_ACCESSIBLE_PLATFORM_STATE_FOCUSED,
	GTK_ACCESSIBLE_PLATFORM_STATE_ACTIVE
} GtkAccessiblePlatformState;

typedef struct _GtkATContext GtkATContext;
typedef struct _GtkATContextClass GtkATContextClass;
#define GTK_TYPE_AT_CONTEXT (gtk_at_context_get_type())
DTK_PUBLIC GType gtk_at_context_get_type(void);
struct _GtkATContext {
	GObject parent_instance;
	int role;
	GtkAccessible *accessible;
	GdkDisplay *display;
};
struct _GtkATContextClass {
	GObjectClass parent_class;
};
DTK_PUBLIC GtkATContext *gtk_at_context_create(int accessible_role, GtkAccessible *accessible,
					       GdkDisplay *display);

typedef enum {
	GTK_ACCESSIBLE_RELATION_ACTIVE_DESCENDANT,
	GTK_ACCESSIBLE_RELATION_COL_COUNT,
	GTK_ACCESSIBLE_RELATION_COL_INDEX,
	GTK_ACCESSIBLE_RELATION_COL_INDEX_TEXT,
	GTK_ACCESSIBLE_RELATION_COL_SPAN,
	GTK_ACCESSIBLE_RELATION_CONTROLS,
	GTK_ACCESSIBLE_RELATION_DESCRIBED_BY,
	GTK_ACCESSIBLE_RELATION_DETAILS,
	GTK_ACCESSIBLE_RELATION_ERROR_MESSAGE,
	GTK_ACCESSIBLE_RELATION_FLOW_TO,
	GTK_ACCESSIBLE_RELATION_LABELLED_BY,
	GTK_ACCESSIBLE_RELATION_OWNS,
	GTK_ACCESSIBLE_RELATION_POS_IN_SET,
	GTK_ACCESSIBLE_RELATION_ROW_COUNT,
	GTK_ACCESSIBLE_RELATION_ROW_INDEX,
	GTK_ACCESSIBLE_RELATION_ROW_INDEX_TEXT,
	GTK_ACCESSIBLE_RELATION_ROW_SPAN,
	GTK_ACCESSIBLE_RELATION_SET_SIZE,
	GTK_ACCESSIBLE_RELATION_LABEL_FOR,
	GTK_ACCESSIBLE_RELATION_DESCRIPTION_FOR,
	GTK_ACCESSIBLE_RELATION_CONTROLLED_BY,
	GTK_ACCESSIBLE_RELATION_DETAILS_FOR,
	GTK_ACCESSIBLE_RELATION_ERROR_MESSAGE_FOR,
	GTK_ACCESSIBLE_RELATION_FLOW_FROM
} GtkAccessibleRelation;

#define GTK_TYPE_ACCESSIBLE_ROLE (gtk_accessible_role_get_type())
DTK_PUBLIC GType gtk_accessible_role_get_type(void);

/**
 * GtkAccessibleProperty:
 * @GTK_ACCESSIBLE_PROPERTY_AUTOCOMPLETE: autocomplete property
 * @GTK_ACCESSIBLE_PROPERTY_DESCRIPTION: description property
 * @GTK_ACCESSIBLE_PROPERTY_HAS_POPUP: has-popup property
 * @GTK_ACCESSIBLE_PROPERTY_KEY_SHORTCUTS: key-shortcuts property
 * @GTK_ACCESSIBLE_PROPERTY_LABEL: label property
 * @GTK_ACCESSIBLE_PROPERTY_LEVEL: level property
 * @GTK_ACCESSIBLE_PROPERTY_MODAL: modal property
 * @GTK_ACCESSIBLE_PROPERTY_MULTISELECTABLE: multiselectable property
 * @GTK_ACCESSIBLE_PROPERTY_ORIENTATION: orientation property
 * @GTK_ACCESSIBLE_PROPERTY_PLACEHOLDER: placeholder property
 * @GTK_ACCESSIBLE_PROPERTY_READ_ONLY: read-only property
 * @GTK_ACCESSIBLE_PROPERTY_REQUIRED: required property
 * @GTK_ACCESSIBLE_PROPERTY_ROLE_DESCRIPTION: role-description property
 * @GTK_ACCESSIBLE_PROPERTY_SORT: sort property
 * @GTK_ACCESSIBLE_PROPERTY_VALID: valid property
 * @GTK_ACCESSIBLE_PROPERTY_VALUE_MAX: value-max property
 * @GTK_ACCESSIBLE_PROPERTY_VALUE_MIN: value-min property
 * @GTK_ACCESSIBLE_PROPERTY_VALUE_NOW: value-now property
 * @GTK_ACCESSIBLE_PROPERTY_VALUE_TEXT: value-text property
 *
 * Accessibility properties (subset compatible with GTK 4.24 ordering).
 */
typedef enum {
	GTK_ACCESSIBLE_PROPERTY_AUTOCOMPLETE,
	GTK_ACCESSIBLE_PROPERTY_DESCRIPTION,
	GTK_ACCESSIBLE_PROPERTY_HAS_POPUP,
	GTK_ACCESSIBLE_PROPERTY_KEY_SHORTCUTS,
	GTK_ACCESSIBLE_PROPERTY_LABEL,
	GTK_ACCESSIBLE_PROPERTY_LEVEL,
	GTK_ACCESSIBLE_PROPERTY_MODAL,
	GTK_ACCESSIBLE_PROPERTY_MULTI_LINE,
	GTK_ACCESSIBLE_PROPERTY_MULTISELECTABLE,
	GTK_ACCESSIBLE_PROPERTY_ORIENTATION,
	GTK_ACCESSIBLE_PROPERTY_PLACEHOLDER,
	GTK_ACCESSIBLE_PROPERTY_READ_ONLY,
	GTK_ACCESSIBLE_PROPERTY_REQUIRED,
	GTK_ACCESSIBLE_PROPERTY_ROLE_DESCRIPTION,
	GTK_ACCESSIBLE_PROPERTY_SORT,
	GTK_ACCESSIBLE_PROPERTY_VALID,
	GTK_ACCESSIBLE_PROPERTY_VALUE_MAX,
	GTK_ACCESSIBLE_PROPERTY_VALUE_MIN,
	GTK_ACCESSIBLE_PROPERTY_VALUE_NOW,
	GTK_ACCESSIBLE_PROPERTY_VALUE_TEXT,
	GTK_ACCESSIBLE_PROPERTY_HELP_TEXT
} GtkAccessibleProperty;

typedef enum {
	GTK_ACCESSIBLE_ANNOUNCEMENT_PRIORITY_LOW,
	GTK_ACCESSIBLE_ANNOUNCEMENT_PRIORITY_MEDIUM,
	GTK_ACCESSIBLE_ANNOUNCEMENT_PRIORITY_HIGH
} GtkAccessibleAnnouncementPriority;

#define GTK_TYPE_ACCESSIBLE (gtk_accessible_get_type())
DTK_PUBLIC GType gtk_accessible_get_type(void);
#define GTK_TYPE_ACCESSIBLE_ROLE (gtk_accessible_role_get_type())
DTK_PUBLIC GType gtk_accessible_role_get_type(void);
G_DECLARE_INTERFACE(GtkAccessible, gtk_accessible, GTK, ACCESSIBLE, GObject)
struct _GtkAccessibleInterface {
	GTypeInterface g_iface;

	GtkATContext *(*get_at_context)(GtkAccessible *self);
	gboolean (*get_platform_state)(GtkAccessible *self, GtkAccessiblePlatformState state);
	GtkAccessible *(*get_accessible_parent)(GtkAccessible *self);
	GtkAccessible *(*get_first_accessible_child)(GtkAccessible *self);
	GtkAccessible *(*get_next_accessible_sibling)(GtkAccessible *self);
	gboolean (*get_bounds)(GtkAccessible *self, int *x, int *y, int *width, int *height);
	char *(*get_accessible_id)(GtkAccessible *self);
};

DTK_PUBLIC GtkATContext *gtk_accessible_get_at_context(GtkAccessible *self);
DTK_PUBLIC gboolean gtk_accessible_get_platform_state(GtkAccessible *self,
						      GtkAccessiblePlatformState state);
DTK_PUBLIC GtkAccessible *gtk_accessible_get_accessible_parent(GtkAccessible *self);
DTK_PUBLIC void gtk_accessible_set_accessible_parent(GtkAccessible *self,
						     GtkAccessible *parent,
						     GtkAccessible *next_sibling);
DTK_PUBLIC GtkAccessible *gtk_accessible_get_first_accessible_child(GtkAccessible *self);
DTK_PUBLIC GtkAccessible *gtk_accessible_get_next_accessible_sibling(GtkAccessible *self);
DTK_PUBLIC gboolean gtk_accessible_get_bounds(GtkAccessible *self, int *x, int *y,
					      int *width, int *height);
DTK_PUBLIC char *gtk_accessible_get_accessible_id(GtkAccessible *self);
DTK_PUBLIC void gtk_accessible_update_platform_state(GtkAccessible *self,
						     GtkAccessiblePlatformState state);
DTK_PUBLIC void gtk_accessible_announce(GtkAccessible *self, const char *message,
					GtkAccessibleAnnouncementPriority priority);
DTK_PUBLIC void gtk_accessible_update_property(GtkAccessible *self, int first_property, ...);
DTK_PUBLIC GtkAccessibleRole gtk_accessible_get_accessible_role(GtkAccessible *self);
DTK_PUBLIC void gtk_accessible_update_state(GtkAccessible *self, GtkAccessibleState first_state, ...);
DTK_PUBLIC void gtk_accessible_update_relation(GtkAccessible *self, GtkAccessibleRelation first_relation, ...);
DTK_PUBLIC void gtk_accessible_reset_state(GtkAccessible *self, GtkAccessibleState state);
DTK_PUBLIC void gtk_accessible_reset_property(GtkAccessible *self, GtkAccessibleProperty property);
DTK_PUBLIC void gtk_accessible_reset_relation(GtkAccessible *self, GtkAccessibleRelation relation);

G_END_DECLS

#endif /* __GTK_ACCESSIBLE_H__ */
