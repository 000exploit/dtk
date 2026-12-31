/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK GTK base types. */
#ifndef __GTK_TYPES_H__
#define __GTK_TYPES_H__

#include <glib-object.h>
#include <gdk/gdktypes.h>
#include <gsk/gsktypes.h>


/**
 * SECTION:gtktypes
 * @title: GTK Types
 * @short_description: Fundamental GTK types and forward declarations
 *
 * Fundamental GTK types and forward declarations
 */

G_BEGIN_DECLS

#ifndef DTK_PUBLIC
#define DTK_PUBLIC __attribute__((__visibility__("default")))
#endif

#ifndef GTK_AVAILABLE_IN_ALL
/**
 * GTK_AVAILABLE_IN_ALL:
 *
 * Availability compatibility macro; expands to nothing in DTK.
 *
 * Since: 4.0
 */
#define GTK_AVAILABLE_IN_ALL
#endif
#ifndef GTK_AVAILABLE_IN_4_10
/**
 * GTK_AVAILABLE_IN_4_10:
 *
 * Availability compatibility macro; expands to nothing in DTK.
 *
 * Since: 4.0
 */
#define GTK_AVAILABLE_IN_4_10
#endif
#ifndef GTK_AVAILABLE_IN_4_12
/**
 * GTK_AVAILABLE_IN_4_12:
 *
 * Availability compatibility macro; expands to nothing in DTK.
 *
 * Since: 4.0
 */
#define GTK_AVAILABLE_IN_4_12
#endif
#ifndef GTK_AVAILABLE_IN_4_14
/**
 * GTK_AVAILABLE_IN_4_14:
 *
 * Availability compatibility macro; expands to nothing in DTK.
 *
 * Since: 4.0
 */
#define GTK_AVAILABLE_IN_4_14
#endif
#ifndef GTK_AVAILABLE_IN_4_22
/**
 * GTK_AVAILABLE_IN_4_22:
 *
 * Availability compatibility macro; expands to nothing in DTK.
 *
 * Since: 4.22
 */
#define GTK_AVAILABLE_IN_4_22
#endif
#ifndef GTK_AVAILABLE_IN_4_24
/**
 * GTK_AVAILABLE_IN_4_24:
 *
 * Availability compatibility macro; expands to nothing in DTK.
 *
 * Since: 4.24
 */
#define GTK_AVAILABLE_IN_4_24
#endif
#ifndef GTK_DEPRECATED_IN_4_10
/**
 * GTK_DEPRECATED_IN_4_10:
 *
 * Deprecation compatibility macro; expands to nothing in DTK.
 *
 * Since: 4.0
 */
#define GTK_DEPRECATED_IN_4_10
#endif
#ifndef GTK_DEPRECATED_IN_4_14
/**
 * GTK_DEPRECATED_IN_4_14:
 *
 * Deprecation compatibility macro; expands to nothing in DTK.
 *
 * Since: 4.0
 */
#define GTK_DEPRECATED_IN_4_14
#endif

/**
 * GtkWidget:
 *
 * Base class for all GTK widgets. Widgets are initially floating and visible.
 *
 * Since: 4.0
 */
typedef struct _GtkWidget GtkWidget;
typedef struct _GtkWidgetClass GtkWidgetClass;
/**
 * GtkWindow:
 *
 * Toplevel window widget.
 *
 * Since: 4.0
 */
typedef struct _GtkWindow GtkWindow;
typedef struct _GtkWindowClass GtkWindowClass;
typedef struct _GtkBox GtkBox;
typedef struct _GtkBoxClass GtkBoxClass;
typedef struct _GtkLabel GtkLabel;
typedef struct _GtkButton GtkButton;
typedef struct _GtkButtonClass GtkButtonClass;
typedef struct _GtkApplication GtkApplication;
typedef struct _GtkNative GtkNative;
typedef struct _GtkRoot GtkRoot;
/**
 * GtkSelectionModel:
 *
 * Opaque selection model type (not implemented in DTK yet).
 *
 * Since: 4.24
 */
typedef struct _GtkSelectionModel GtkSelectionModel;
typedef struct _GtkSelectionModelInterface GtkSelectionModelInterface;
/**
 * GtkBitset:
 *
 * A set of unsigned integers used for selection masks and range queries.
 *
 * Since: 4.0
 */
typedef struct _GtkBitset GtkBitset;
typedef struct _GtkBitsetIter GtkBitsetIter;
typedef struct _GtkSingleSelection GtkSingleSelection;
typedef struct _GtkListItem GtkListItem;
typedef struct _GtkListItemFactory GtkListItemFactory;
typedef struct _GtkListItemFactoryClass GtkListItemFactoryClass;
typedef struct _GtkSignalListItemFactory GtkSignalListItemFactory;
typedef struct _GtkListView GtkListView;
typedef struct _GtkColumnView GtkColumnView;
typedef struct _GtkColumnViewColumn GtkColumnViewColumn;
typedef struct _GtkSorter GtkSorter;
typedef struct _GtkSorterClass GtkSorterClass;
typedef struct _GtkCustomSorter GtkCustomSorter;
typedef struct _GtkStringSorter GtkStringSorter;
typedef struct _GtkSortListModel GtkSortListModel;
typedef struct _GtkColumnViewSorter GtkColumnViewSorter;
/**
 * GtkScrollInfo:
 *
 * Scroll parameters passed to scroll-to functions. DTK accepts the type in
 * signatures but does not interpret its contents; %NULL is recommended.
 *
 * Since: 4.0
 */
typedef struct _GtkScrollInfo GtkScrollInfo;
typedef struct _GtkGrid GtkGrid;
typedef struct _GtkGridClass GtkGridClass;
typedef struct _GtkStack GtkStack;
typedef struct _GtkStackPage GtkStackPage;
typedef struct _GtkOverlay GtkOverlay;
typedef struct _GtkRevealer GtkRevealer;
typedef struct _GtkCenterBox GtkCenterBox;
typedef struct _GtkCenterBoxClass GtkCenterBoxClass;
typedef struct _GtkFrame GtkFrame;
typedef struct _GtkFrameClass GtkFrameClass;
typedef struct _GtkViewport GtkViewport;
typedef struct _GtkSizeGroup GtkSizeGroup;
typedef struct _GtkImage GtkImage;
typedef struct _GtkPopover GtkPopover;
typedef struct _GtkPopoverClass GtkPopoverClass;
typedef struct _GtkPopoverMenu GtkPopoverMenu;
typedef struct _GtkMenuButton GtkMenuButton;
typedef struct _GtkPopoverBin GtkPopoverBin;
typedef struct _GtkActionable GtkActionable;
/**
 * GtkLayoutManager:
 *
 * Opaque layout manager type (not implemented in DTK).
 *
 * Since: 4.0
 */
typedef struct _GtkLayoutManager GtkLayoutManager;
/**
 * GtkEventController:
 *
 * Base type for event controllers.
 *
 * Since: 4.0
 */
typedef struct _GtkEventController GtkEventController;
typedef struct _GtkEventControllerClass GtkEventControllerClass;
typedef struct _GtkEventControllerKey GtkEventControllerKey;
typedef struct _GtkEventControllerKeyClass GtkEventControllerKeyClass;
typedef struct _GtkEventControllerMotion GtkEventControllerMotion;
typedef struct _GtkEventControllerMotionClass GtkEventControllerMotionClass;
typedef struct _GtkEventControllerScroll GtkEventControllerScroll;
typedef struct _GtkEventControllerScrollClass GtkEventControllerScrollClass;
typedef struct _GtkEventControllerFocus GtkEventControllerFocus;
typedef struct _GtkEventControllerFocusClass GtkEventControllerFocusClass;
/**
 * GtkGesture:
 *
 * Base type for gesture recognition.
 *
 * Since: 4.0
 */
typedef struct _GtkGesture GtkGesture;
typedef struct _GtkGestureClass GtkGestureClass;
typedef struct _GtkGestureSingle GtkGestureSingle;
typedef struct _GtkGestureSingleClass GtkGestureSingleClass;
/**
 * GtkGestureClick:
 *
 * Click gesture type.
 *
 * Since: 4.0
 */
typedef struct _GtkGestureClick GtkGestureClick;
typedef struct _GtkGestureClickClass GtkGestureClickClass;
typedef struct _GtkGestureLongPress GtkGestureLongPress;
typedef struct _GtkGestureLongPressClass GtkGestureLongPressClass;
typedef struct _GtkGestureDrag GtkGestureDrag;
typedef struct _GtkGestureDragClass GtkGestureDragClass;
typedef struct _GtkGestureSwipe GtkGestureSwipe;
typedef struct _GtkGestureSwipeClass GtkGestureSwipeClass;
/**
 * GtkDropTarget:
 *
 * Opaque drag-and-drop target type (forward declaration; drag-and-drop
 * widget API is not implemented yet).
 *
 * Since: 4.0
 */
typedef struct _GtkDropTarget GtkDropTarget;
/**
 * GtkDropTargetClass:
 *
 * Class structure for #GtkDropTarget (not implemented yet).
 *
 * Since: 4.0
 */
typedef struct _GtkDropTargetClass GtkDropTargetClass;
/**
 * GtkDragSource:
 *
 * Opaque drag source type (forward declaration; drag-and-drop widget API
 * is not implemented yet).
 *
 * Since: 4.0
 */
typedef struct _GtkDragSource GtkDragSource;
/**
 * GtkDragSourceClass:
 *
 * Class structure for #GtkDragSource (not implemented yet).
 *
 * Since: 4.0
 */
typedef struct _GtkDragSourceClass GtkDragSourceClass;
/**
 * GtkIMContext:
 *
 * Opaque input method context type (minimal DTK subset).
 *
 * Since: 4.0
 */
typedef struct _GtkIMContext GtkIMContext;
/**
 * GtkTooltip:
 *
 * Opaque tooltip type (not implemented in DTK).
 *
 * Since: 4.0
 */
typedef struct _GtkTooltip GtkTooltip;
/**
 * GtkSettings:
 *
 * Opaque settings object (not implemented in DTK; used only in API
 * signatures such as adw_length_unit_to_px()).
 *
 * Since: 4.0
 */
typedef struct _GtkSettings GtkSettings;

/**
 * GtkSnapshot:
 *
 * An alias of #GdkSnapshot (as in upstream GTK 4).
 *
 * Since: 4.0
 */
typedef GdkSnapshot GtkSnapshot;
/**
 * GtkAllocation:
 *
 * An alias of #GdkRectangle (as in upstream GTK 4).
 *
 * Since: 4.0
 */
typedef GdkRectangle GtkAllocation;

/**
 * GtkRequisition:
 * @width: measured width
 * @height: measured height
 *
 * Size request returned by gtk_widget_get_preferred_size().
 *
 * Since: 4.0
 */
typedef struct _GtkRequisition {
	int width;
	int height;
} GtkRequisition;

/**
 * GTK_INVALID_LIST_POSITION:
 *
 * Value used for an invalid list position, such as an unselected
 * #GtkDropDown.
 *
 * Since: 4.0
 */
#define GTK_INVALID_LIST_POSITION ((guint)0xffffffff)

G_END_DECLS

#endif /* __GTK_TYPES_H__ */
