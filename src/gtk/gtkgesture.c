/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK GtkGesture base class.
 *
 * Tracks GdkEventSequences (the NULL sequence for pointer events), manages
 * sequence states and grouping, and emits begin/update/end/cancel signals.
 */
#include "gtkeventcontroller-private.h"
#include <gtk/gtkgesture.h>
#include "gtk-overlay-host.h"

#include <string.h>

typedef struct {
	GdkEvent *event; /* owned */
	GtkWidget *target; /* owned while point active */
	double x;
	double y;
	GtkEventSequenceState state;
	gboolean cancelled;
} PointData;

typedef struct {
	gint ref_count;
	GList *members; /* borrowed GtkGesture pointers */
} GestureGroup;

typedef struct {
	GHashTable *points;
	GdkEventSequence *last_sequence;
	GdkDevice *device; /* borrowed from display seat */
	GestureGroup *group;
	guint n_points;
	gboolean recognized;
} GtkGesturePrivate;

enum { PROP_0, PROP_N_POINTS, N_PROPS };
enum { SIG_BEGIN, SIG_END, SIG_UPDATE, SIG_CANCEL, SIG_SEQUENCE_STATE_CHANGED, N_SIGNALS };

static GParamSpec *gesture_props[N_PROPS];
static guint gesture_signals[N_SIGNALS];

G_DEFINE_ABSTRACT_TYPE_WITH_PRIVATE(GtkGesture, gtk_gesture, GTK_TYPE_EVENT_CONTROLLER)

static GtkGesturePrivate *gesture_priv(GtkGesture *self)
{
	return g_type_instance_get_private((GTypeInstance *)self, GTK_TYPE_GESTURE);
}

static void point_free(gpointer data)
{
	PointData *point = data;
	if (!point)
		return;
	g_clear_pointer(&point->event, gdk_event_unref);
	g_clear_object(&point->target);
	g_free(point);
}

/* ------------------------------------------------------------------ */
/* Groups                                                              */
/* ------------------------------------------------------------------ */

static GestureGroup *group_new(GtkGesture *gesture)
{
	GestureGroup *group = g_new0(GestureGroup, 1);
	group->ref_count = 1;
	group->members = g_list_append(group->members, gesture);
	return group;
}

static void group_unref(GestureGroup *group)
{
	if (!group)
		return;
	if (--group->ref_count > 0)
		return;
	g_list_free(group->members);
	g_free(group);
}

static void gesture_detach_group(GtkGesture *gesture)
{
	GtkGesturePrivate *priv = gesture_priv(gesture);
	GestureGroup *group = priv->group;
	if (!group)
		return;
	group->members = g_list_remove(group->members, gesture);
	priv->group = NULL;
	group_unref(group);
}

static gboolean gesture_in_group(GtkGesture *gesture, GestureGroup *group)
{
	return gesture && group && gesture_priv(gesture)->group == group;
}

static GtkEventSequenceState gesture_group_state(GtkGesture *gesture, GdkEventSequence *sequence)
{
	GtkGesturePrivate *priv = gesture_priv(gesture);
	if (!priv->group)
		return GTK_EVENT_SEQUENCE_NONE;
	for (GList *l = priv->group->members; l; l = l->next) {
		GtkGesture *member = l->data;
		if (member == gesture)
			continue;
		GtkGesturePrivate *mpriv = gesture_priv(member);
		if (!mpriv->points)
			continue;
		PointData *p = g_hash_table_lookup(mpriv->points, sequence);
		if (p && p->state != GTK_EVENT_SEQUENCE_NONE)
			return p->state;
	}
	return GTK_EVENT_SEQUENCE_NONE;
}

/* ------------------------------------------------------------------ */
/* Point bookkeeping                                                   */
/* ------------------------------------------------------------------ */

static gboolean point_is_active_event(const PointData *point)
{
	if (!point || !point->event || point->state == GTK_EVENT_SEQUENCE_DENIED)
		return FALSE;
	GdkEventType type = gdk_event_get_event_type(point->event);
	return type != GDK_BUTTON_RELEASE && type != GDK_TOUCH_END &&
	       type != GDK_TOUCH_CANCEL;
}

static guint gesture_active_count(GtkGesture *gesture)
{
	GtkGesturePrivate *priv = gesture_priv(gesture);
	guint count = 0;
	GHashTableIter iter;
	gpointer key, value;
	g_hash_table_iter_init(&iter, priv->points);
	while (g_hash_table_iter_next(&iter, &key, &value)) {
		if (point_is_active_event(value))
			count++;
	}
	return count;
}

static gboolean gesture_check_impl(GtkGesture *gesture)
{
	GtkGesturePrivate *priv = gesture_priv(gesture);
	guint active = gesture_active_count(gesture);
	guint total = g_hash_table_size(priv->points);
	return active == priv->n_points && total == priv->n_points;
}

static void gesture_set_recognized(GtkGesture *gesture, gboolean recognized,
				   GdkEventSequence *sequence)
{
	GtkGesturePrivate *priv = gesture_priv(gesture);
	if (priv->recognized == recognized)
		return;
	priv->recognized = recognized;
	if (recognized)
		g_signal_emit(gesture, gesture_signals[SIG_BEGIN], 0, sequence);
	else
		g_signal_emit(gesture, gesture_signals[SIG_END], 0, sequence);
}

static gboolean gesture_check_recognized(GtkGesture *gesture, GdkEventSequence *sequence)
{
	GtkGesturePrivate *priv = gesture_priv(gesture);
	guint active = gesture_active_count(gesture);
	guint total = g_hash_table_size(priv->points);
	gboolean has_matching = active == priv->n_points && total == priv->n_points;
	if (priv->recognized && !has_matching) {
		gesture_set_recognized(gesture, FALSE, sequence);
	} else if (!priv->recognized && has_matching) {
		GtkGestureClass *klass = GTK_GESTURE_GET_CLASS(gesture);
		gboolean ok = TRUE;
		if (klass->check)
			ok = klass->check(gesture);
		if (ok)
			gesture_set_recognized(gesture, TRUE, sequence);
	}
	return priv->recognized;
}

static PointData *gesture_lookup_point(GtkGesture *gesture, GdkEventSequence *sequence)
{
	GtkGesturePrivate *priv = gesture_priv(gesture);
	if (!priv->points)
		return NULL;
	return g_hash_table_lookup(priv->points, sequence);
}

static void gesture_remove_point(GtkGesture *gesture, GdkEventSequence *sequence)
{
	GtkGesturePrivate *priv = gesture_priv(gesture);
	g_hash_table_remove(priv->points, sequence);
	if (g_hash_table_size(priv->points) == 0)
		priv->device = NULL;
}

static gboolean gesture_update_point(GtkGesture *gesture, GdkEvent *event, double x, double y,
				     gboolean add)
{
	GtkGesturePrivate *priv = gesture_priv(gesture);
	GdkDevice *device = gdk_event_get_device(event);
	if (!device)
		return FALSE;
	if (add) {
		if (priv->device && priv->device != device)
			return FALSE;
	} else if (!priv->device || priv->device != device) {
		return FALSE;
	}
	GdkEventSequence *sequence = gdk_event_get_event_sequence(event);
	PointData *point = g_hash_table_lookup(priv->points, sequence);
	gboolean existed = point != NULL;
	if (!existed) {
		if (!add)
			return FALSE;
		if (!priv->device)
			priv->device = device;
		point = g_new0(PointData, 1);
		g_hash_table_insert(priv->points, sequence, point);
		GtkEventSequenceState state;
		if (g_hash_table_size(priv->points) > priv->n_points)
			state = GTK_EVENT_SEQUENCE_DENIED;
		else
			state = gesture_group_state(gesture, sequence);
		point->state = state;
		if (state != GTK_EVENT_SEQUENCE_NONE) {
			g_signal_emit(gesture, gesture_signals[SIG_SEQUENCE_STATE_CHANGED], 0,
				      sequence, state);
		}
	}
	/* A denied point only updates its last event and coordinates. */
	g_clear_pointer(&point->event, gdk_event_unref);
	point->event = gdk_event_ref(event);
	GtkWidget *target = dtk_event_controller_get_current_target(GTK_EVENT_CONTROLLER(gesture));
	if (target && point->target != target) {
		g_clear_object(&point->target);
		point->target = g_object_ref(target);
	}
	point->x = x;
	point->y = y;
	priv->last_sequence = sequence;
	return TRUE;
}

/* ------------------------------------------------------------------ */
/* Sequence state propagation                                          */
/* ------------------------------------------------------------------ */

static void gesture_set_raw_state(GtkGesture *gesture, GdkEventSequence *sequence,
				  GtkEventSequenceState state)
{
	GtkGesturePrivate *priv = gesture_priv(gesture);
	PointData *point = gesture_lookup_point(gesture, sequence);
	if (!point || point->state == state)
		return;
	point->state = state;
	g_signal_emit(gesture, gesture_signals[SIG_SEQUENCE_STATE_CHANGED], 0, sequence, state);
	if (state == GTK_EVENT_SEQUENCE_DENIED) {
		if (!point->cancelled) {
			point->cancelled = TRUE;
			g_signal_emit(gesture, gesture_signals[SIG_CANCEL], 0, sequence);
		}
		if (priv->recognized)
			gesture_set_recognized(gesture, FALSE, sequence);
	}
}

static void gesture_deny_for_sequence(GtkGesture *gesture, GdkEventSequence *sequence)
{
	PointData *point = gesture_lookup_point(gesture, sequence);
	if (!point)
		return;
	if (point->state == GTK_EVENT_SEQUENCE_DENIED)
		return;
	gesture_set_raw_state(gesture, sequence, GTK_EVENT_SEQUENCE_DENIED);
}

static void deny_other_gestures(GtkGesture *gesture, GdkEventSequence *sequence)
{
	GtkGesturePrivate *priv = gesture_priv(gesture);
	GestureGroup *group = priv->group;
	PointData *point = gesture_lookup_point(gesture, sequence);
	GtkWidget *start = point && point->target ? point->target :
			   gtk_event_controller_get_widget(GTK_EVENT_CONTROLLER(gesture));
	for (GtkWidget *w = start; w && GTK_IS_WIDGET(w); w = gtk_widget_get_parent(w)) {
		GtkWidgetPrivate *wpriv = dtk_widget_get_priv(w);
		for (GList *l = wpriv->controllers; l; l = l->next) {
			GtkEventController *controller = l->data;
			if (!controller || !GTK_IS_GESTURE(controller))
				continue;
			GtkGesture *other = GTK_GESTURE(controller);
			if (other == gesture)
				continue;
			if (group && gesture_in_group(other, group))
				continue;
			gesture_deny_for_sequence(other, sequence);
		}
	}
}

void dtk_gesture_notify_claimed(GtkGesture *gesture)
{
	GtkWidget *widget = gtk_event_controller_get_widget(GTK_EVENT_CONTROLLER(gesture));
	if (!widget)
		return;
	GtkWindow *window = dtk_widget_get_window(widget);
	if (!window)
		return;
	GtkWindowPrivate *wp = dtk_window_get_priv(window);
	if (wp && wp->overlay)
		dtk_overlay_host_gesture_claimed(wp->overlay);
}

gboolean dtk_gesture_get_sequence_state_internal(GtkGesture *gesture, GdkEventSequence *sequence,
						 gboolean *exists)
{
	PointData *point = gesture_lookup_point(gesture, sequence);
	if (exists)
		*exists = point != NULL;
	return point ? point->state : GTK_EVENT_SEQUENCE_NONE;
}

static void gesture_propagate_claimed(GtkGesture *gesture, GdkEventSequence *sequence)
{
	GtkGesturePrivate *priv = gesture_priv(gesture);
	if (priv->group) {
		GList *copy = g_list_copy(priv->group->members);
		for (GList *l = copy; l; l = l->next) {
			GtkGesture *member = l->data;
			if (member == gesture)
				continue;
			PointData *mp = gesture_lookup_point(member, sequence);
			if (!mp)
				continue;
			if (mp->state == GTK_EVENT_SEQUENCE_NONE)
				gesture_set_raw_state(member, sequence,
						      GTK_EVENT_SEQUENCE_CLAIMED);
		}
		g_list_free(copy);
	}
	deny_other_gestures(gesture, sequence);
	dtk_gesture_notify_claimed(gesture);
}

static gboolean gesture_set_sequence_state_internal(GtkGesture *gesture, GdkEventSequence *sequence,
						    GtkEventSequenceState state,
						    gboolean propagate)
{
	GtkGesturePrivate *priv = gesture_priv(gesture);
	PointData *point = gesture_lookup_point(gesture, sequence);
	if (!point)
		return FALSE;
	if (point->state == state)
		return FALSE;
	if (point->state == GTK_EVENT_SEQUENCE_DENIED)
		return FALSE;
	if (state == GTK_EVENT_SEQUENCE_NONE && point->state != GTK_EVENT_SEQUENCE_NONE)
		return FALSE;
	point->state = state;
	g_signal_emit(gesture, gesture_signals[SIG_SEQUENCE_STATE_CHANGED], 0, sequence, state);
	if (state == GTK_EVENT_SEQUENCE_DENIED) {
		if (!point->cancelled) {
			point->cancelled = TRUE;
			g_signal_emit(gesture, gesture_signals[SIG_CANCEL], 0, sequence);
		}
		if (priv->recognized)
			gesture_set_recognized(gesture, FALSE, sequence);
		gesture_check_recognized(gesture, sequence);
	} else if (state == GTK_EVENT_SEQUENCE_CLAIMED && propagate) {
		gesture_propagate_claimed(gesture, sequence);
	}
	return TRUE;
}

/* ------------------------------------------------------------------ */
/* Controller vfuncs                                                   */
/* ------------------------------------------------------------------ */

static void gtk_gesture_reset(GtkEventController *controller)
{
	GtkGesture *gesture = GTK_GESTURE(controller);
	GtkGesturePrivate *priv = gesture_priv(gesture);
	GList *sequences = g_hash_table_get_keys(priv->points);
	for (GList *l = sequences; l; l = l->next) {
		GdkEventSequence *sequence = l->data;
		PointData *point = gesture_lookup_point(gesture, sequence);
		if (!point)
			continue;
		g_signal_emit(gesture, gesture_signals[SIG_CANCEL], 0, sequence);
		gesture_remove_point(gesture, sequence);
	}
	g_list_free(sequences);
	if (priv->recognized)
		gesture_set_recognized(gesture, FALSE, priv->last_sequence);
	priv->device = NULL;
	GTK_EVENT_CONTROLLER_CLASS(gtk_gesture_parent_class)->reset(controller);
}

static gboolean gtk_gesture_handle_event(GtkEventController *controller, GdkEvent *event,
					 double x, double y)
{
	GtkGesture *gesture = GTK_GESTURE(controller);
	GtkGesturePrivate *priv = gesture_priv(gesture);
	GdkDevice *device = gdk_event_get_device(event);
	if (!device)
		return FALSE;
	GdkEventType type = gdk_event_get_event_type(event);
	GdkEventSequence *sequence = gdk_event_get_event_sequence(event);
	if (sequence != NULL && priv->last_sequence == NULL)
		priv->last_sequence = sequence;
	if (type == GDK_BUTTON_PRESS || type == GDK_TOUCH_BEGIN) {
		if (!gesture_update_point(gesture, event, x, y, TRUE)) {
			PointData *p = gesture_lookup_point(gesture, sequence);
			return p && p->state == GTK_EVENT_SEQUENCE_CLAIMED && priv->recognized;
		}
		if (sequence != NULL)
			priv->last_sequence = sequence;
		gesture_check_recognized(gesture, sequence);
		PointData *p = gesture_lookup_point(gesture, sequence);
		return p && p->state == GTK_EVENT_SEQUENCE_CLAIMED && priv->recognized;
	}
	if (type == GDK_MOTION_NOTIFY || type == GDK_TOUCH_UPDATE) {
		if (type == GDK_MOTION_NOTIFY) {
			GdkModifierType state = gdk_event_get_modifier_state(event);
			if ((state & (GDK_BUTTON1_MASK | GDK_BUTTON2_MASK | GDK_BUTTON3_MASK |
				      GDK_BUTTON4_MASK | GDK_BUTTON5_MASK)) == 0)
				return FALSE;
		}
		PointData *p = gesture_lookup_point(gesture, sequence);
		if (!p)
			return FALSE;
		if (!gesture_update_point(gesture, event, x, y, FALSE))
			return FALSE;
		p = gesture_lookup_point(gesture, sequence);
		if (p && p->state == GTK_EVENT_SEQUENCE_DENIED)
			return FALSE;
		gboolean was_recognized = priv->recognized;
		if (gesture_check_recognized(gesture, sequence) && was_recognized)
			g_signal_emit(gesture, gesture_signals[SIG_UPDATE], 0, sequence);
		p = gesture_lookup_point(gesture, sequence);
		return p && p->state == GTK_EVENT_SEQUENCE_CLAIMED && priv->recognized;
	}
	if (type == GDK_BUTTON_RELEASE || type == GDK_TOUCH_END) {
		PointData *p = gesture_lookup_point(gesture, sequence);
		if (!p)
			return FALSE;
		if (!gesture_update_point(gesture, event, x, y, FALSE))
			return FALSE;
		p = gesture_lookup_point(gesture, sequence);
		if (!p)
			return FALSE;
		if (p->state == GTK_EVENT_SEQUENCE_DENIED) {
			gesture_remove_point(gesture, sequence);
			return FALSE;
		}
		gboolean was_recognized = priv->recognized;
		gboolean was_claimed = p->state == GTK_EVENT_SEQUENCE_CLAIMED;
		gesture_check_recognized(gesture, sequence);
		gesture_remove_point(gesture, sequence);
		return was_claimed && was_recognized;
	}
	if (type == GDK_TOUCH_CANCEL) {
		PointData *p = gesture_lookup_point(gesture, sequence);
		if (!p)
			return FALSE;
		g_signal_emit(gesture, gesture_signals[SIG_CANCEL], 0, sequence);
		gesture_remove_point(gesture, sequence);
		gesture_check_recognized(gesture, sequence);
		return FALSE;
	}
	return FALSE;
}

static void gtk_gesture_set_property(GObject *object, guint prop_id, const GValue *value,
				     GParamSpec *pspec)
{
	(void)pspec;
	(void)pspec;
	GtkGesturePrivate *priv = gesture_priv(GTK_GESTURE(object));
	switch (prop_id) {
	case PROP_N_POINTS:
		priv->n_points = g_value_get_uint(value) ? g_value_get_uint(value) : 1;
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
		break;
	}
}

static void gtk_gesture_get_property(GObject *object, guint prop_id, GValue *value,
				     GParamSpec *pspec)
{
	(void)pspec;
	(void)pspec;
	GtkGesturePrivate *priv = gesture_priv(GTK_GESTURE(object));
	switch (prop_id) {
	case PROP_N_POINTS:
		g_value_set_uint(value, priv->n_points);
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
		break;
	}
}

static void gtk_gesture_finalize(GObject *object)
{
	GtkGesture *gesture = GTK_GESTURE(object);
	GtkGesturePrivate *priv = gesture_priv(gesture);
	gesture_detach_group(gesture);
	if (priv->points) {
		g_hash_table_destroy(priv->points);
		priv->points = NULL;
	}
	G_OBJECT_CLASS(gtk_gesture_parent_class)->finalize(object);
}

static void gtk_gesture_class_init(GtkGestureClass *klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS(klass);
	GtkEventControllerClass *controller_class = GTK_EVENT_CONTROLLER_CLASS(klass);
	object_class->set_property = gtk_gesture_set_property;
	object_class->get_property = gtk_gesture_get_property;
	object_class->finalize = gtk_gesture_finalize;
	controller_class->handle_event = gtk_gesture_handle_event;
	controller_class->reset = gtk_gesture_reset;
	klass->check = gesture_check_impl;

	gesture_props[PROP_N_POINTS] =
		g_param_spec_uint("n-points", "Number of points", "Number of touch points",
				  1, G_MAXUINT, 1,
				  G_PARAM_READWRITE | G_PARAM_STATIC_NAME |
					  G_PARAM_CONSTRUCT_ONLY);
	g_object_class_install_properties(object_class, N_PROPS, gesture_props);

	gesture_signals[SIG_BEGIN] =
		g_signal_new("begin", GTK_TYPE_GESTURE, G_SIGNAL_RUN_LAST,
			     G_STRUCT_OFFSET(GtkGestureClass, begin), NULL, NULL, NULL,
			     G_TYPE_NONE, 1, GDK_TYPE_EVENT_SEQUENCE);
	gesture_signals[SIG_END] =
		g_signal_new("end", GTK_TYPE_GESTURE, G_SIGNAL_RUN_LAST,
			     G_STRUCT_OFFSET(GtkGestureClass, end), NULL, NULL, NULL,
			     G_TYPE_NONE, 1, GDK_TYPE_EVENT_SEQUENCE);
	gesture_signals[SIG_UPDATE] =
		g_signal_new("update", GTK_TYPE_GESTURE, G_SIGNAL_RUN_LAST,
			     G_STRUCT_OFFSET(GtkGestureClass, update), NULL, NULL, NULL,
			     G_TYPE_NONE, 1, GDK_TYPE_EVENT_SEQUENCE);
	gesture_signals[SIG_CANCEL] =
		g_signal_new("cancel", GTK_TYPE_GESTURE, G_SIGNAL_RUN_LAST,
			     G_STRUCT_OFFSET(GtkGestureClass, cancel), NULL, NULL, NULL,
			     G_TYPE_NONE, 1, GDK_TYPE_EVENT_SEQUENCE);
	gesture_signals[SIG_SEQUENCE_STATE_CHANGED] =
		g_signal_new("sequence-state-changed", GTK_TYPE_GESTURE,
			     G_SIGNAL_RUN_LAST,
			     G_STRUCT_OFFSET(GtkGestureClass, sequence_state_changed), NULL,
			     NULL, NULL, G_TYPE_NONE, 2, GDK_TYPE_EVENT_SEQUENCE,
			     GTK_TYPE_EVENT_SEQUENCE_STATE);
}

static void gtk_gesture_init(GtkGesture *gesture)
{
	GtkGesturePrivate *priv = gesture_priv(gesture);
	priv->points = g_hash_table_new_full(g_direct_hash, g_direct_equal, NULL, point_free);
	priv->n_points = 1;
	priv->group = group_new(gesture);
}

GdkDevice *gtk_gesture_get_device(GtkGesture *gesture)
{
	g_return_val_if_fail(GTK_IS_GESTURE(gesture), NULL);
	return gesture_priv(gesture)->device;
}

GtkWidget *gtk_gesture_get_widget(GtkGesture *gesture)
{
	g_return_val_if_fail(GTK_IS_GESTURE(gesture), NULL);
	return gtk_event_controller_get_widget(GTK_EVENT_CONTROLLER(gesture));
}

guint gtk_gesture_get_n_points(GtkGesture *gesture)
{
	g_return_val_if_fail(GTK_IS_GESTURE(gesture), 0);
	return gesture_priv(gesture)->n_points;
}

gboolean gtk_gesture_set_sequence_state(GtkGesture *gesture, GdkEventSequence *sequence,
					GtkEventSequenceState state)
{
	g_return_val_if_fail(GTK_IS_GESTURE(gesture), FALSE);
	g_return_val_if_fail(state >= GTK_EVENT_SEQUENCE_NONE &&
			     state <= GTK_EVENT_SEQUENCE_DENIED, FALSE);
	return gesture_set_sequence_state_internal(gesture, sequence, state, TRUE);
}

gboolean gtk_gesture_set_state(GtkGesture *gesture, GtkEventSequenceState state)
{
	g_return_val_if_fail(GTK_IS_GESTURE(gesture), FALSE);
	g_return_val_if_fail(state >= GTK_EVENT_SEQUENCE_NONE &&
			     state <= GTK_EVENT_SEQUENCE_DENIED, FALSE);
	GtkGesturePrivate *priv = gesture_priv(gesture);
	GList *sequences = g_hash_table_get_keys(priv->points);
	gboolean handled = FALSE;
	for (GList *l = sequences; l; l = l->next)
		handled |= gesture_set_sequence_state_internal(gesture, l->data, state, TRUE);
	g_list_free(sequences);
	return handled;
}

GtkEventSequenceState gtk_gesture_get_sequence_state(GtkGesture *gesture, GdkEventSequence *sequence)
{
	g_return_val_if_fail(GTK_IS_GESTURE(gesture), GTK_EVENT_SEQUENCE_NONE);
	gboolean exists = FALSE;
	GtkEventSequenceState state =
		dtk_gesture_get_sequence_state_internal(gesture, sequence, &exists);
	return exists ? state : GTK_EVENT_SEQUENCE_NONE;
}

GList *gtk_gesture_get_sequences(GtkGesture *gesture)
{
	g_return_val_if_fail(GTK_IS_GESTURE(gesture), NULL);
	GtkGesturePrivate *priv = gesture_priv(gesture);
	GList *result = NULL;
	GHashTableIter iter;
	gpointer key, value;
	g_hash_table_iter_init(&iter, priv->points);
	while (g_hash_table_iter_next(&iter, &key, &value)) {
		if (point_is_active_event(value))
			result = g_list_prepend(result, key);
	}
	return result;
}

GdkEventSequence *gtk_gesture_get_last_updated_sequence(GtkGesture *gesture)
{
	g_return_val_if_fail(GTK_IS_GESTURE(gesture), NULL);
	return gesture_priv(gesture)->last_sequence;
}

gboolean gtk_gesture_handles_sequence(GtkGesture *gesture, GdkEventSequence *sequence)
{
	g_return_val_if_fail(GTK_IS_GESTURE(gesture), FALSE);
	PointData *point = gesture_lookup_point(gesture, sequence);
	if (!point)
		return FALSE;
	return point->state != GTK_EVENT_SEQUENCE_DENIED;
}

GdkEvent *gtk_gesture_get_last_event(GtkGesture *gesture, GdkEventSequence *sequence)
{
	g_return_val_if_fail(GTK_IS_GESTURE(gesture), NULL);
	PointData *point = gesture_lookup_point(gesture, sequence);
	return point ? point->event : NULL;
}

gboolean gtk_gesture_get_point(GtkGesture *gesture, GdkEventSequence *sequence, double *x, double *y)
{
	g_return_val_if_fail(GTK_IS_GESTURE(gesture), FALSE);
	PointData *point = gesture_lookup_point(gesture, sequence);
	if (!point)
		return FALSE;
	if (x)
		*x = point->x;
	if (y)
		*y = point->y;
	return TRUE;
}

gboolean gtk_gesture_get_bounding_box(GtkGesture *gesture, GdkRectangle *rect)
{
	g_return_val_if_fail(GTK_IS_GESTURE(gesture), FALSE);
	g_return_val_if_fail(rect != NULL, FALSE);
	GtkGesturePrivate *priv = gesture_priv(gesture);
	gboolean found = FALSE;
	double min_x = 0, min_y = 0, max_x = 0, max_y = 0;
	GHashTableIter iter;
	gpointer key, value;
	g_hash_table_iter_init(&iter, priv->points);
	while (g_hash_table_iter_next(&iter, &key, &value)) {
		PointData *p = value;
		if (!point_is_active_event(p))
			continue;
		if (!found) {
			min_x = max_x = p->x;
			min_y = max_y = p->y;
			found = TRUE;
		} else {
			if (p->x < min_x) min_x = p->x;
			if (p->y < min_y) min_y = p->y;
			if (p->x > max_x) max_x = p->x;
			if (p->y > max_y) max_y = p->y;
		}
	}
	if (!found)
		return FALSE;
	rect->x = (int)min_x;
	rect->y = (int)min_y;
	rect->width = (int)(max_x - min_x + 0.5);
	rect->height = (int)(max_y - min_y + 0.5);
	if (rect->width < 1)
		rect->width = 1;
	if (rect->height < 1)
		rect->height = 1;
	return TRUE;
}

gboolean gtk_gesture_get_bounding_box_center(GtkGesture *gesture, double *x, double *y)
{
	GdkRectangle rect;
	if (!gtk_gesture_get_bounding_box(gesture, &rect))
		return FALSE;
	if (x)
		*x = rect.x + rect.width / 2.0;
	if (y)
		*y = rect.y + rect.height / 2.0;
	return TRUE;
}

gboolean gtk_gesture_is_active(GtkGesture *gesture)
{
	g_return_val_if_fail(GTK_IS_GESTURE(gesture), FALSE);
	GtkGesturePrivate *priv = gesture_priv(gesture);
	return g_hash_table_size(priv->points) > 0;
}

gboolean gtk_gesture_is_recognized(GtkGesture *gesture)
{
	g_return_val_if_fail(GTK_IS_GESTURE(gesture), FALSE);
	return gesture_priv(gesture)->recognized;
}

void gtk_gesture_group(GtkGesture *group_gesture, GtkGesture *gesture)
{
	g_return_if_fail(GTK_IS_GESTURE(group_gesture));
	g_return_if_fail(GTK_IS_GESTURE(gesture));
	if (group_gesture == gesture)
		return;
	GtkWidget *w1 = gtk_event_controller_get_widget(GTK_EVENT_CONTROLLER(group_gesture));
	GtkWidget *w2 = gtk_event_controller_get_widget(GTK_EVENT_CONTROLLER(gesture));
	if (w1 && w2 && w1 != w2)
		return;
	if (gesture_priv(gesture)->group == gesture_priv(group_gesture)->group)
		return;
	gesture_detach_group(gesture);
	GestureGroup *group = gesture_priv(group_gesture)->group;
	gesture_priv(gesture)->group = group;
	group->ref_count++;
	group->members = g_list_append(group->members, gesture);
}

void gtk_gesture_ungroup(GtkGesture *gesture)
{
	g_return_if_fail(GTK_IS_GESTURE(gesture));
	if (!gesture_priv(gesture)->group)
		return;
	gesture_detach_group(gesture);
	gesture_priv(gesture)->group = group_new(gesture);
}

GList *gtk_gesture_get_group(GtkGesture *gesture)
{
	g_return_val_if_fail(GTK_IS_GESTURE(gesture), NULL);
	GestureGroup *group = gesture_priv(gesture)->group;
	if (!group)
		return NULL;
	return g_list_copy(group->members);
}

gboolean gtk_gesture_is_grouped_with(GtkGesture *gesture, GtkGesture *other)
{
	g_return_val_if_fail(GTK_IS_GESTURE(gesture), FALSE);
	g_return_val_if_fail(GTK_IS_GESTURE(other), FALSE);
	return gesture_priv(gesture)->group == gesture_priv(other)->group;
}
