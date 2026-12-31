/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK GDK events.
 *
 * GdkEvent is opaque in public headers (as in GTK 4); internal constructors
 * build reference-counted events and dtk_gdk_event_emit() dispatches them
 * to the handler installed by the GTK layer (the headless test backend
 * injects events through the same path as future Wayland/DRM backends).
 */
#include "gdk-private.h"
#include "dtk-profiler.h"

/* ------------------------------------------------------------------ */
/* GType                                                               */
/* ------------------------------------------------------------------ */

static gpointer event_copy(gpointer boxed)
{
	return gdk_event_ref(boxed);
}

static void event_free(gpointer boxed)
{
	gdk_event_unref(boxed);
}

GType gdk_event_get_type(void)
{
	static gsize id;
	if (g_once_init_enter(&id)) {
		GType t = g_boxed_type_register_static("GdkEvent", event_copy, event_free);
		g_once_init_leave(&id, t);
	}
	return (GType)id;
}

GType gdk_event_sequence_get_type(void)
{
	static gsize id;
	if (g_once_init_enter(&id)) {
		GType t = g_pointer_type_register_static("GdkEventSequence");
		g_once_init_leave(&id, t);
	}
	return (GType)id;
}

GdkEvent *gdk_event_ref(GdkEvent *event)
{
	if (event)
		event->ref_count++;
	return event;
}

void gdk_event_unref(GdkEvent *event)
{
	if (!event)
		return;
	if (--event->ref_count > 0)
		return;
	g_clear_object(&event->surface);
	g_free(event);
}

/* ------------------------------------------------------------------ */
/* Internal constructors                                               */
/* ------------------------------------------------------------------ */

static GdkEvent *event_alloc(GdkDisplay *display, GdkEventType type, GdkSurface *surface)
{
	GdkEvent *event = g_new0(GdkEvent, 1);
	event->ref_count = 1;
	event->type = type;
	event->surface = surface ? g_object_ref(surface) : NULL;
	event->display = display;
	event->seat = display ? display->seat : NULL;
	return event;
}

GdkEvent *dtk_gdk_event_new_pointer(GdkDisplay *display, GdkEventType type, GdkSurface *surface,
				    double x, double y, guint button, GdkModifierType state)
{
	GdkEvent *event = event_alloc(display, type, surface);
	event->device = display && display->seat ? display->seat->pointer : NULL;
	event->x = x;
	event->y = y;
	event->button = button;
	event->state = state;
	if (display)
		event->time = ++display->event_time;
	return event;
}

GdkEvent *dtk_gdk_event_new_touch_ex(GdkDisplay *display, GdkEventType type,
				     GdkSurface *surface, double x, double y,
				     GdkModifierType state, GdkEventSequence *sequence,
				     gboolean emulated)
{
	GdkEvent *event = event_alloc(display, type, surface);
	event->device = display && display->seat ? display->seat->touch : NULL;
	event->x = x;
	event->y = y;
	event->state = state;
	event->sequence = sequence;
	event->emulated = emulated;
	if (display)
		event->time = ++display->event_time;
	return event;
}

GdkEvent *dtk_gdk_event_new_touch(GdkDisplay *display, GdkEventType type, GdkSurface *surface,
				  double x, double y, GdkModifierType state)
{
	static GdkEventSequence sequence;

	return dtk_gdk_event_new_touch_ex(display, type, surface, x, y, state, &sequence, TRUE);
}

GdkEvent *dtk_gdk_event_new_key_full(GdkDisplay *display, gboolean press, GdkSurface *surface,
				     guint keyval, guint keycode, GdkModifierType state,
				     guint32 unicode, GdkModifierType consumed, guint layout,
				     guint level, gboolean is_modifier)
{
	GdkEvent *event = event_alloc(display, press ? GDK_KEY_PRESS : GDK_KEY_RELEASE, surface);
	event->device = display && display->seat ? display->seat->keyboard : NULL;
	event->keyval = keyval;
	event->keycode = keycode;
	event->state = state;
	event->unicode = unicode;
	event->consumed_modifiers = consumed;
	event->key_layout = layout;
	event->key_level = level;
	event->key_is_modifier = is_modifier;
	if (display)
		event->time = ++display->event_time;
	return event;
}

GdkEvent *dtk_gdk_event_new_key(GdkDisplay *display, gboolean press, GdkSurface *surface,
				guint keyval, GdkModifierType state)
{
	return dtk_gdk_event_new_key_full(display, press, surface, keyval, keyval & 0xff, state,
					  (keyval >= 0x20 && keyval <= 0x10ffff && keyval != 0x7f) ?
						  keyval : 0,
					  0, 0, 0, FALSE);
}

GdkEvent *dtk_gdk_event_new_scroll(GdkDisplay *display, GdkSurface *surface, double x, double y,
				   GdkModifierType state, GdkScrollDirection direction,
				   double delta_x, double delta_y, gboolean is_stop,
				   GdkScrollUnit unit)
{
	GdkEvent *event = event_alloc(display, GDK_SCROLL, surface);
	event->device = display && display->seat ? display->seat->pointer : NULL;
	event->x = x;
	event->y = y;
	event->state = state;
	event->direction = direction;
	event->delta_x = delta_x;
	event->delta_y = delta_y;
	event->scroll_is_stop = is_stop;
	event->scroll_unit = unit;
	if (display)
		event->time = ++display->event_time;
	return event;
}

GdkEvent *dtk_gdk_event_new_delete(GdkSurface *surface)
{
	GdkDisplay *display = surface ? surface->display : NULL;
	GdkEvent *event = event_alloc(display, GDK_DELETE, surface);
	if (display)
		event->time = ++display->event_time;
	return event;
}

#ifdef DTK_ENABLE_SYSPROF
static const char *dtk_event_type_label(GdkEventType type)
{
	switch (type) {
	case GDK_MOTION_NOTIFY:
		return "motion";
	case GDK_BUTTON_PRESS:
		return "button-press";
	case GDK_BUTTON_RELEASE:
		return "button-release";
	case GDK_KEY_PRESS:
		return "key-press";
	case GDK_KEY_RELEASE:
		return "key-release";
	case GDK_SCROLL:
		return "scroll";
	case GDK_TOUCH_BEGIN:
		return "touch-begin";
	case GDK_TOUCH_UPDATE:
		return "touch-update";
	case GDK_TOUCH_END:
		return "touch-end";
	case GDK_TOUCH_CANCEL:
		return "touch-cancel";
	case GDK_DELETE:
		return "delete";
	case GDK_FOCUS_CHANGE:
		return "focus";
	case GDK_ENTER_NOTIFY:
		return "enter";
	case GDK_LEAVE_NOTIFY:
		return "leave";
	case GDK_CONFIGURE:
		return "configure";
	default:
		return "other";
	}
}
#endif

void dtk_gdk_event_emit(GdkDisplay *display, GdkEvent *event)
{
	DTK_PROFILER_SCOPE_DECL(event_scope);
	if (!display || !event)
		return;
	DTK_PROFILER_SCOPE_BEGIN(event_scope, "GDK", "event.dispatch",
				  dtk_event_type_label(event->type));
	gdk_event_ref(event);
	/* Track pointer state on the target surface. */
	GdkSurface *surface = event->surface;
	if (surface && !surface->destroyed) {
		switch (event->type) {
		case GDK_MOTION_NOTIFY:
			surface->pointer_x = event->x;
			surface->pointer_y = event->y;
			surface->pointer_inside = TRUE;
			surface->pointer_modifiers = event->state;
			break;
		case GDK_BUTTON_PRESS:
			if (event->button >= 1 && event->button <= 3)
				surface->pointer_modifiers |= (GdkModifierType)(1 << (7 + event->button));
			break;
		case GDK_BUTTON_RELEASE:
			if (event->button >= 1 && event->button <= 3)
				surface->pointer_modifiers &= ~(GdkModifierType)(1 << (7 + event->button));
			break;
		case GDK_TOUCH_BEGIN:
		case GDK_TOUCH_UPDATE:
		case GDK_TOUCH_END:
			surface->pointer_x = event->x;
			surface->pointer_y = event->y;
			break;
		default:
			break;
		}
	}
	if (display->event_handler)
		display->event_handler(event, display->event_data);
	DTK_PROFILER_SCOPE_END(event_scope);
	gdk_event_unref(event);
}

/* ------------------------------------------------------------------ */
/* Public accessors                                                    */
/* ------------------------------------------------------------------ */

GdkEventType gdk_event_get_event_type(GdkEvent *event)
{
	g_return_val_if_fail(event != NULL, GDK_NOTHING);
	return event->type;
}

GdkSurface *gdk_event_get_surface(GdkEvent *event)
{
	g_return_val_if_fail(event != NULL, NULL);
	return event->surface;
}

GdkSeat *gdk_event_get_seat(GdkEvent *event)
{
	g_return_val_if_fail(event != NULL, NULL);
	return event->seat;
}

GdkDevice *gdk_event_get_device(GdkEvent *event)
{
	g_return_val_if_fail(event != NULL, NULL);
	return event->device;
}

guint32 gdk_event_get_time(GdkEvent *event)
{
	g_return_val_if_fail(event != NULL, 0);
	return event->time;
}

GdkDisplay *gdk_event_get_display(GdkEvent *event)
{
	g_return_val_if_fail(event != NULL, NULL);
	return event->display;
}

GdkEventSequence *gdk_event_get_event_sequence(GdkEvent *event)
{
	g_return_val_if_fail(event != NULL, NULL);
	return event->sequence;
}

GdkModifierType gdk_event_get_modifier_state(GdkEvent *event)
{
	g_return_val_if_fail(event != NULL, 0);
	return event->state;
}

gboolean gdk_event_get_position(GdkEvent *event, double *x, double *y)
{
	g_return_val_if_fail(event != NULL, FALSE);
	switch (event->type) {
	case GDK_MOTION_NOTIFY:
	case GDK_BUTTON_PRESS:
	case GDK_BUTTON_RELEASE:
	case GDK_ENTER_NOTIFY:
	case GDK_LEAVE_NOTIFY:
	case GDK_TOUCH_BEGIN:
	case GDK_TOUCH_UPDATE:
	case GDK_TOUCH_END:
	case GDK_TOUCH_CANCEL:
	case GDK_SCROLL:
		if (x)
			*x = event->x;
		if (y)
			*y = event->y;
		return TRUE;
	default:
		return FALSE;
	}
}

gboolean gdk_event_get_pointer_emulated(GdkEvent *event)
{
	return event && event->emulated;
}

gboolean gdk_touch_event_get_emulating_pointer(GdkEvent *event)
{
	return event && event->emulated;
}

gboolean gdk_touch_event_get_emulated(GdkEvent *event)
{
	return event && event->emulated;
}

guint gdk_event_get_button(GdkEvent *event)
{
	return event ? event->button : 0;
}

guint gdk_event_get_keyval(GdkEvent *event)
{
	return event ? event->keyval : 0;
}

void gdk_event_get_scroll_deltas(GdkEvent *event, double *dx, double *dy)
{
	if (dx)
		*dx = event ? event->delta_x : 0.0;
	if (dy)
		*dy = event ? event->delta_y : 0.0;
}

gboolean gdk_event_triggers_context_menu(GdkEvent *event)
{
	g_return_val_if_fail(event != NULL, FALSE);
	if (event->type != GDK_BUTTON_PRESS)
		return FALSE;
	if (event->button == GDK_BUTTON_SECONDARY &&
	    !(event->state & (GDK_BUTTON1_MASK | GDK_BUTTON2_MASK)))
		return TRUE;
	return FALSE;
}

guint gdk_button_event_get_button(GdkEvent *event)
{
	g_return_val_if_fail(event != NULL, 0);
	return event->button;
}

guint gdk_key_event_get_keyval(GdkEvent *event)
{
	g_return_val_if_fail(event != NULL, 0);
	return event->keyval;
}

guint gdk_key_event_get_keycode(GdkEvent *event)
{
	g_return_val_if_fail(event != NULL, 0);
	return event->keycode;
}

GdkModifierType gdk_key_event_get_consumed_modifiers(GdkEvent *event)
{
	g_return_val_if_fail(event != NULL, 0);
	return event->consumed_modifiers;
}

guint gdk_key_event_get_layout(GdkEvent *event)
{
	g_return_val_if_fail(event != NULL, 0);
	return event->key_layout;
}

guint gdk_key_event_get_level(GdkEvent *event)
{
	g_return_val_if_fail(event != NULL, 0);
	return event->key_level;
}

gboolean gdk_key_event_is_modifier(GdkEvent *event)
{
	g_return_val_if_fail(event != NULL, FALSE);
	return event->key_is_modifier;
}

gboolean gdk_key_event_get_match(GdkEvent *event, guint *keyval, GdkModifierType *modifiers)
{
	g_return_val_if_fail(event != NULL, FALSE);
	if (keyval)
		*keyval = event->keyval;
	if (modifiers)
		*modifiers = event->state & ~event->consumed_modifiers;
	return event->type == GDK_KEY_PRESS || event->type == GDK_KEY_RELEASE;
}

guint32 gdk_key_event_get_unicode(GdkEvent *event)
{
	g_return_val_if_fail(event != NULL, 0);
	return event->unicode;
}

GdkScrollDirection gdk_scroll_event_get_direction(GdkEvent *event)
{
	g_return_val_if_fail(event != NULL, GDK_SCROLL_UP);
	return event->direction;
}

void gdk_scroll_event_get_deltas(GdkEvent *event, double *dx, double *dy)
{
	g_return_if_fail(event != NULL);
	if (dx)
		*dx = event->delta_x;
	if (dy)
		*dy = event->delta_y;
}

gboolean gdk_scroll_event_is_stop(GdkEvent *event)
{
	g_return_val_if_fail(event != NULL, FALSE);
	return event->scroll_is_stop;
}

GdkScrollUnit gdk_scroll_event_get_unit(GdkEvent *event)
{
	g_return_val_if_fail(event != NULL, GDK_SCROLL_UNIT_WHEEL);
	return event->scroll_unit;
}

gunichar gdk_keyval_to_unicode(guint keyval)
{
	if (keyval >= 0x20 && keyval <= 0x7e)
		return (gunichar)keyval;
	if (keyval >= 0xa0 && keyval <= 0xff)
		return (gunichar)keyval;
	if ((keyval & 0xff000000u) == 0x01000000u)
		return (gunichar)(keyval & 0x00ffffffu);
	if (keyval >= 0xffb0 && keyval <= 0xffb9) /* KP_0 .. KP_9 */
		return (gunichar)('0' + (keyval - 0xffb0));
	if (keyval == 0xffac) /* KP_Separator */
		return ',';
	if (keyval == 0xffae) /* KP_Decimal */
		return '.';
	if (keyval == 0xffab) /* KP_Add */
		return '+';
	if (keyval == 0xffad) /* KP_Subtract */
		return '-';
	if (keyval == 0xffaa) /* KP_Multiply */
		return '*';
	if (keyval == 0xffaf) /* KP_Divide */
		return '/';
	if (keyval == 0xffbd) /* KP_Equal */
		return '=';
	return 0;
}

const char *gdk_keyval_name(guint keyval)
{
	/* Common X11/GDK keysyms used by shortcut labels. */
	static char namebuf[32];
	if (keyval == 0)
		return NULL;
	if ((keyval >= 'a' && keyval <= 'z') || (keyval >= 'A' && keyval <= 'Z') ||
	    (keyval >= '0' && keyval <= '9')) {
		namebuf[0] = (char)keyval;
		namebuf[1] = '\0';
		return namebuf;
	}
	if ((keyval & 0xff000000u) == 0x01000000u) {
		gunichar ch = keyval & 0x00ffffffu;
		if (ch >= 0x20 && ch < 0x7f && ch != ' ') {
			g_unichar_to_utf8(ch, namebuf);
			return namebuf;
		}
	}
	switch (keyval) {
	case GDK_KEY_BackSpace: return "BackSpace";
	case GDK_KEY_Tab: return "Tab";
	case GDK_KEY_Return: return "Return";
	case GDK_KEY_Escape: return "Escape";
	case GDK_KEY_Delete: return "Delete";
	case GDK_KEY_Left: return "Left";
	case GDK_KEY_Right: return "Right";
	case GDK_KEY_Up: return "Up";
	case GDK_KEY_Down: return "Down";
	case GDK_KEY_Page_Up: return "Page_Up";
	case GDK_KEY_Page_Down: return "Page_Down";
	case GDK_KEY_Home: return "Home";
	case GDK_KEY_End: return "End";
	case GDK_KEY_space: return "space";
	case GDK_KEY_Shift_L: return "Shift_L";
	case GDK_KEY_Shift_R: return "Shift_R";
	case GDK_KEY_Control_L: return "Control_L";
	case GDK_KEY_Control_R: return "Control_R";
	case GDK_KEY_Alt_L: return "Alt_L";
	case GDK_KEY_Alt_R: return "Alt_R";
	case GDK_KEY_Meta_L: return "Meta_L";
	case GDK_KEY_Meta_R: return "Meta_R";
	case GDK_KEY_Super_L: return "Super_L";
	case GDK_KEY_Super_R: return "Super_R";
	case GDK_KEY_Hyper_L: return "Hyper_L";
	case GDK_KEY_Hyper_R: return "Hyper_R";
	case GDK_KEY_ISO_Enter: return "ISO_Enter";
	case GDK_KEY_KP_Enter: return "KP_Enter";
	case GDK_KEY_KP_Space: return "KP_Space";
	case GDK_KEY_KP_0: return "KP_0";
	case GDK_KEY_KP_1: return "KP_1";
	case GDK_KEY_KP_2: return "KP_2";
	case GDK_KEY_KP_3: return "KP_3";
	case GDK_KEY_KP_4: return "KP_4";
	case GDK_KEY_KP_5: return "KP_5";
	case GDK_KEY_KP_6: return "KP_6";
	case GDK_KEY_KP_7: return "KP_7";
	case GDK_KEY_KP_8: return "KP_8";
	case GDK_KEY_KP_9: return "KP_9";
	case GDK_KEY_F1: return "F1";
	case GDK_KEY_F2: return "F2";
	case GDK_KEY_F3: return "F3";
	case GDK_KEY_F4: return "F4";
	case GDK_KEY_F5: return "F5";
	case GDK_KEY_F6: return "F6";
	case GDK_KEY_F7: return "F7";
	case GDK_KEY_F8: return "F8";
	case GDK_KEY_F9: return "F9";
	case GDK_KEY_F10: return "F10";
	case GDK_KEY_F11: return "F11";
	case GDK_KEY_F12: return "F12";
	default:
		return NULL;
	}
}

guint gdk_keyval_to_lower(guint keyval)
{
	if (keyval >= 'A' && keyval <= 'Z')
		return keyval + ('a' - 'A');
	return keyval;
}
