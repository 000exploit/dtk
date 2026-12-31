/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK GDK snapshot object (GtkSnapshot is an alias of GdkSnapshot). */
#ifndef __GDK_SNAPSHOT_H__
#define __GDK_SNAPSHOT_H__

#include <gdk/gdktypes.h>

/**
 * SECTION:gdksnapshot
 * @title: Snapshots
 * @short_description: Base snapshot object
 *
 * Base snapshot object
 */

G_BEGIN_DECLS

#ifndef DTK_PUBLIC
#define DTK_PUBLIC __attribute__((__visibility__("default")))
#endif

/**
 * GDK_TYPE_SNAPSHOT:
 *
 * Gets the #GType of #GdkSnapshot.
 *
 * Since: 4.0
 */
#define GDK_TYPE_SNAPSHOT (gdk_snapshot_get_type())
/**
 * gdk_snapshot_get_type:
 *
 * Returns the #GType identifier for #GdkSnapshot.
 *
 * Since: 4.0
 */
DTK_PUBLIC GType gdk_snapshot_get_type(void);
/**
 * GdkSnapshot:
 *
 * Records rendering operations into a render node tree.
 *
 * Since: 4.0
 */
G_DECLARE_FINAL_TYPE(GdkSnapshot, gdk_snapshot, GDK, SNAPSHOT, GObject)

/**
 * gdk_snapshot_ref:
 * @snapshot: a #GtkSnapshot
 *
 * Increases the reference count of @snapshot.
 *
 * Returns: (transfer full) @snapshot
 *
 * Since: 4.24
 */
DTK_PUBLIC GdkSnapshot *gdk_snapshot_ref(GdkSnapshot *snapshot);
/**
 * gdk_snapshot_unref:
 * @snapshot: a #GtkSnapshot
 *
 * Decreases the reference count of @snapshot and frees it at zero.
 *
 * Since: 4.24
 */
DTK_PUBLIC void gdk_snapshot_unref(GdkSnapshot *snapshot);

G_END_DECLS

#endif /* __GDK_SNAPSHOT_H__ */
