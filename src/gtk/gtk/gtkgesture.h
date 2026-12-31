/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK GtkGesture base class. */
#ifndef __GTK_GESTURE_H__
#define __GTK_GESTURE_H__

#include <gtk/gtkeventcontroller.h>
#include <gtk/gtkenums.h>

/**
 * SECTION:gtkgesture
 * @title: Gestures
 * @short_description: Base class for gesture recognition
 *
 * #GtkGesture is the base class for gesture recognition. It tracks input
 * sequences, emits begin/update/end/cancel signals and manages the sequence
 * state (none, claimed or denied) used by gesture groups to cooperate.
 */

G_BEGIN_DECLS

#ifndef DTK_PUBLIC
#define DTK_PUBLIC __attribute__((__visibility__("default")))
#endif

/**
 * GTK_TYPE_GESTURE:
 *
 * Gets the #GType of #GtkGesture.
 *
 * Since: 4.0
 */
#define GTK_TYPE_GESTURE (gtk_gesture_get_type())
/**
 * gtk_gesture_get_type:
 *
 * Returns the #GType identifier for #GtkGesture.
 *
 * Returns: the #GType of #GtkGesture
 *
 * Since: 4.0
 */
DTK_PUBLIC GType gtk_gesture_get_type(void);
/**
 * GtkGesture:
 *
 * Base class for gesture recognition.
 *
 * Since: 4.0
 */
G_DECLARE_DERIVABLE_TYPE(GtkGesture, gtk_gesture, GTK, GESTURE, GtkEventController)

/**
 * GtkGestureClass:
 * @parent_class: parent class
 * @begin: class handler for ::begin
 * @end: class handler for ::end
 * @update: class handler for ::update
 * @cancel: class handler for ::cancel
 * @sequence_state_changed: class handler for ::sequence-state-changed
 * @check: checks whether the gesture is recognized
 * @padding: reserved for future expansion
 *
 * Class structure of #GtkGesture.
 *
 * Since: 4.24
 */
struct _GtkGestureClass {
	GtkEventControllerClass parent_class;

	void (*begin)(GtkGesture *gesture, GdkEventSequence *sequence);
	void (*end)(GtkGesture *gesture, GdkEventSequence *sequence);
	void (*update)(GtkGesture *gesture, GdkEventSequence *sequence);
	void (*cancel)(GtkGesture *gesture, GdkEventSequence *sequence);
	void (*sequence_state_changed)(GtkGesture *gesture, GdkEventSequence *sequence,
				       GtkEventSequenceState state);
	gboolean (*check)(GtkGesture *gesture);

	gpointer padding[8];
};

/**
 * gtk_gesture_get_device:
 * @gesture: a #GtkGesture
 *
 * Returns the logical device currently operating on @gesture, or %NULL.
 *
 * Returns: (nullable) (transfer none): the #GdkDevice
 *
 * Since: 4.0
 */
DTK_PUBLIC GdkDevice *gtk_gesture_get_device(GtkGesture *gesture);
/**
 * gtk_gesture_get_widget:
 * @gesture: a #GtkGesture
 *
 * DTK convenience alias for gtk_event_controller_get_widget().
 *
 * Returns: (nullable) (transfer none): the #GtkWidget
 *
 * Since: 4.24
 */
DTK_PUBLIC GtkWidget *gtk_gesture_get_widget(GtkGesture *gesture);
/**
 * gtk_gesture_get_n_points:
 * @gesture: a #GtkGesture
 *
 * DTK convenience accessor for the n-points property.
 *
 * Returns: the number of touch points
 *
 * Since: 4.24
 */
DTK_PUBLIC guint gtk_gesture_get_n_points(GtkGesture *gesture);
/**
 * gtk_gesture_set_state:
 * @gesture: a #GtkGesture
 * @state: the new #GtkEventSequenceState
 *
 * Sets the state of all sequences currently tracked by @gesture.
 *
 * Returns: %TRUE if at least one sequence state changed
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gtk_gesture_set_state(GtkGesture *gesture, GtkEventSequenceState state);
/**
 * gtk_gesture_get_sequence_state:
 * @gesture: a #GtkGesture
 * @sequence: (nullable): a #GdkEventSequence
 *
 * Returns the state of @sequence in @gesture.
 *
 * Returns: the #GtkEventSequenceState
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkEventSequenceState gtk_gesture_get_sequence_state(GtkGesture *gesture,
								GdkEventSequence *sequence);
/**
 * gtk_gesture_set_sequence_state:
 * @gesture: a #GtkGesture
 * @sequence: (nullable): a #GdkEventSequence
 * @state: the new #GtkEventSequenceState
 *
 * Sets the state of @sequence in @gesture and propagates a claim to other
 * gestures on the widget and its ancestors.
 *
 * Returns: %TRUE if the sequence state changed
 *
 * Since: 4.0
 * Deprecated: 4.10
 */
DTK_PUBLIC gboolean gtk_gesture_set_sequence_state(GtkGesture *gesture, GdkEventSequence *sequence,
						   GtkEventSequenceState state);
/**
 * gtk_gesture_get_sequences:
 * @gesture: a #GtkGesture
 *
 * Returns the list of active #GdkEventSequence in @gesture.
 *
 * Returns: (transfer container) (element-type GdkEventSequence): a newly
 *   allocated #GList of sequences
 *
 * Since: 4.0
 */
DTK_PUBLIC GList *gtk_gesture_get_sequences(GtkGesture *gesture);
/**
 * gtk_gesture_get_last_updated_sequence:
 * @gesture: a #GtkGesture
 *
 * Returns the sequence that was last updated on @gesture.
 *
 * Returns: (nullable) (transfer none): the #GdkEventSequence
 *
 * Since: 4.0
 */
DTK_PUBLIC GdkEventSequence *gtk_gesture_get_last_updated_sequence(GtkGesture *gesture);
/**
 * gtk_gesture_handles_sequence:
 * @gesture: a #GtkGesture
 * @sequence: (nullable): a #GdkEventSequence
 *
 * Returns whether @gesture currently handles @sequence.
 *
 * Returns: %TRUE if the sequence is handled
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gtk_gesture_handles_sequence(GtkGesture *gesture, GdkEventSequence *sequence);
/**
 * gtk_gesture_get_last_event:
 * @gesture: a #GtkGesture
 * @sequence: (nullable): a #GdkEventSequence
 *
 * Returns the last event processed for @sequence.
 *
 * Returns: (nullable) (transfer none): the last #GdkEvent
 *
 * Since: 4.0
 */
DTK_PUBLIC GdkEvent *gtk_gesture_get_last_event(GtkGesture *gesture, GdkEventSequence *sequence);
/**
 * gtk_gesture_get_point:
 * @gesture: a #GtkGesture
 * @sequence: (nullable): a #GdkEventSequence
 * @x: (out) (nullable): return location for the x coordinate
 * @y: (out) (nullable): return location for the y coordinate
 *
 * Retrieves the current point of @sequence in widget coordinates.
 *
 * Returns: %TRUE if the point is known
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gtk_gesture_get_point(GtkGesture *gesture, GdkEventSequence *sequence,
					  double *x, double *y);
/**
 * gtk_gesture_get_bounding_box:
 * @gesture: a #GtkGesture
 * @rect: (out): return location for the bounding box
 *
 * Retrieves the bounding box of all active points.
 *
 * Returns: %TRUE if a bounding box is available
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gtk_gesture_get_bounding_box(GtkGesture *gesture, GdkRectangle *rect);
/**
 * gtk_gesture_get_bounding_box_center:
 * @gesture: a #GtkGesture
 * @x: (out) (nullable): return location for the center x coordinate
 * @y: (out) (nullable): return location for the center y coordinate
 *
 * Retrieves the center of the bounding box of all active points.
 *
 * Returns: %TRUE if a center is available
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gtk_gesture_get_bounding_box_center(GtkGesture *gesture, double *x, double *y);
/**
 * gtk_gesture_is_active:
 * @gesture: a #GtkGesture
 *
 * Returns whether @gesture is currently tracking an interaction sequence.
 *
 * Returns: %TRUE if active
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gtk_gesture_is_active(GtkGesture *gesture);
/**
 * gtk_gesture_is_recognized:
 * @gesture: a #GtkGesture
 *
 * Returns whether @gesture is currently recognized.
 *
 * Returns: %TRUE if recognized
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gtk_gesture_is_recognized(GtkGesture *gesture);
/**
 * gtk_gesture_group:
 * @group_gesture: the gesture to add to
 * @gesture: the gesture to group
 *
 * Adds @gesture to the same group as @group_gesture.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_gesture_group(GtkGesture *group_gesture, GtkGesture *gesture);
/**
 * gtk_gesture_ungroup:
 * @gesture: a #GtkGesture
 *
 * Separates @gesture into its own isolated group.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_gesture_ungroup(GtkGesture *gesture);
/**
 * gtk_gesture_get_group:
 * @gesture: a #GtkGesture
 *
 * Returns all gestures in the group of @gesture.
 *
 * Returns: (transfer container) (element-type GtkGesture): a newly allocated
 *   #GList of gestures
 *
 * Since: 4.0
 */
DTK_PUBLIC GList *gtk_gesture_get_group(GtkGesture *gesture);
/**
 * gtk_gesture_is_grouped_with:
 * @gesture: a #GtkGesture
 * @other: another #GtkGesture
 *
 * Returns whether @gesture and @other are in the same group.
 *
 * Returns: %TRUE if both gestures are grouped together
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gtk_gesture_is_grouped_with(GtkGesture *gesture, GtkGesture *other);

G_END_DECLS

#endif /* __GTK_GESTURE_H__ */
