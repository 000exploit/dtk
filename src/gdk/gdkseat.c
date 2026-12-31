/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK GDK seat, device and monitor objects. */
#include "gdk-private.h"

G_DEFINE_TYPE(GdkDevice, gdk_device, G_TYPE_OBJECT)
G_DEFINE_TYPE(GdkSeat, gdk_seat, G_TYPE_OBJECT)
G_DEFINE_TYPE(GdkMonitor, gdk_monitor, G_TYPE_OBJECT)

/* ------------------------------------------------------------------ */
/* GdkDevice                                                           */
/* ------------------------------------------------------------------ */

static void gdk_device_finalize(GObject *object)
{
	GdkDevice *device = GDK_DEVICE(object);
	g_free(device->name);
	G_OBJECT_CLASS(gdk_device_parent_class)->finalize(object);
}

static void gdk_device_class_init(GdkDeviceClass *klass)
{
	G_OBJECT_CLASS(klass)->finalize = gdk_device_finalize;
}

static void gdk_device_init(GdkDevice *self)
{
	(void)self;
}

static GdkDevice *device_new(GdkDisplay *display, GdkSeat *seat, const char *name,
			     GdkInputSource source, GdkSeatCapabilities caps)
{
	GdkDevice *device = g_object_new(GDK_TYPE_DEVICE, NULL);
	device->display = display;
	device->seat = seat;
	device->name = g_strdup(name);
	device->source = source;
	device->mode = GDK_MODE_WINDOW;
	device->capabilities = caps;
	device->has_cursor = source != GDK_SOURCE_KEYBOARD;
	return device;
}

const char *gdk_device_get_name(GdkDevice *device)
{
	g_return_val_if_fail(GDK_IS_DEVICE(device), NULL);
	return device->name;
}

GdkDisplay *gdk_device_get_display(GdkDevice *device)
{
	g_return_val_if_fail(GDK_IS_DEVICE(device), NULL);
	return device->display;
}

GdkSeat *gdk_device_get_seat(GdkDevice *device)
{
	g_return_val_if_fail(GDK_IS_DEVICE(device), NULL);
	return device->seat;
}

GdkInputSource gdk_device_get_source(GdkDevice *device)
{
	g_return_val_if_fail(GDK_IS_DEVICE(device), GDK_SOURCE_MOUSE);
	return device->source;
}

GdkInputMode gdk_device_get_mode(GdkDevice *device)
{
	g_return_val_if_fail(GDK_IS_DEVICE(device), GDK_MODE_DISABLED);
	return device->mode;
}

gboolean gdk_device_get_has_cursor(GdkDevice *device)
{
	g_return_val_if_fail(GDK_IS_DEVICE(device), FALSE);
	return device->has_cursor;
}

gboolean gdk_device_get_caps_lock_state(GdkDevice *device)
{
	g_return_val_if_fail(GDK_IS_DEVICE(device), FALSE);
	(void)device;
	return FALSE;
}

GdkSurface *gdk_device_get_surface_at_position(GdkDevice *device, double *win_x, double *win_y)
{
	g_return_val_if_fail(GDK_IS_DEVICE(device), NULL);
	GdkDisplay *display = device->display;
	if (!display)
		return NULL;
	/* In the headless backend every pointer event targets the most
	 * recently used surface. */
	for (GList *l = display->surfaces; l; l = l->next) {
		GdkSurface *surface = l->data;
		if (!surface->destroyed && surface->mapped) {
			if (win_x)
				*win_x = surface->pointer_x;
			if (win_y)
				*win_y = surface->pointer_y;
			return surface;
		}
	}
	return NULL;
}

/* ------------------------------------------------------------------ */
/* GdkSeat                                                             */
/* ------------------------------------------------------------------ */

static void gdk_seat_dispose(GObject *object)
{
	GdkSeat *seat = GDK_SEAT(object);
	g_clear_object(&seat->pointer);
	g_clear_object(&seat->keyboard);
	g_clear_object(&seat->touch);
	G_OBJECT_CLASS(gdk_seat_parent_class)->dispose(object);
}

static void gdk_seat_class_init(GdkSeatClass *klass)
{
	G_OBJECT_CLASS(klass)->dispose = gdk_seat_dispose;
}

static void gdk_seat_init(GdkSeat *self)
{
	(void)self;
}

GdkSeat *dtk_gdk_seat_new(GdkDisplay *display)
{
	GdkSeat *seat = g_object_new(GDK_TYPE_SEAT, NULL);
	seat->display = display;
	seat->pointer = device_new(display, seat, "headless-pointer", GDK_SOURCE_MOUSE,
				   GDK_SEAT_CAPABILITY_POINTER);
	seat->keyboard = device_new(display, seat, "headless-keyboard", GDK_SOURCE_KEYBOARD,
				    GDK_SEAT_CAPABILITY_KEYBOARD);
	seat->touch = device_new(display, seat, "headless-touch", GDK_SOURCE_TOUCHSCREEN,
				 GDK_SEAT_CAPABILITY_TOUCH);
	seat->capabilities = GDK_SEAT_CAPABILITY_ALL;
	return seat;
}

GdkDisplay *gdk_seat_get_display(GdkSeat *seat)
{
	g_return_val_if_fail(GDK_IS_SEAT(seat), NULL);
	return seat->display;
}

GdkSeatCapabilities gdk_seat_get_capabilities(GdkSeat *seat)
{
	g_return_val_if_fail(GDK_IS_SEAT(seat), GDK_SEAT_CAPABILITY_NONE);
	return seat->capabilities;
}

GdkDevice *gdk_seat_get_pointer(GdkSeat *seat)
{
	g_return_val_if_fail(GDK_IS_SEAT(seat), NULL);
	return seat->pointer;
}

GdkDevice *gdk_seat_get_keyboard(GdkSeat *seat)
{
	g_return_val_if_fail(GDK_IS_SEAT(seat), NULL);
	return seat->keyboard;
}

GdkDevice *dtk_gdk_seat_get_touch(GdkSeat *seat)
{
	g_return_val_if_fail(GDK_IS_SEAT(seat), NULL);
	return seat->touch;
}

GdkDevice *dtk_gdk_seat_get_keyboard(GdkSeat *seat)
{
	g_return_val_if_fail(GDK_IS_SEAT(seat), NULL);
	return seat->keyboard;
}

GList *gdk_seat_get_devices(GdkSeat *seat, GdkSeatCapabilities capabilities)
{
	g_return_val_if_fail(GDK_IS_SEAT(seat), NULL);
	GList *result = NULL;
	if (seat->touch && (capabilities & seat->touch->capabilities))
		result = g_list_append(result, seat->touch);
	if (seat->pointer && (capabilities & seat->pointer->capabilities))
		result = g_list_append(result, seat->pointer);
	if (seat->keyboard && (capabilities & seat->keyboard->capabilities))
		result = g_list_append(result, seat->keyboard);
	return result;
}

/* ------------------------------------------------------------------ */
/* GdkMonitor                                                          */
/* ------------------------------------------------------------------ */

static void gdk_monitor_finalize(GObject *object)
{
	GdkMonitor *monitor = GDK_MONITOR(object);
	g_free(monitor->model);
	G_OBJECT_CLASS(gdk_monitor_parent_class)->finalize(object);
}

static void gdk_monitor_class_init(GdkMonitorClass *klass)
{
	G_OBJECT_CLASS(klass)->finalize = gdk_monitor_finalize;
}

static void gdk_monitor_init(GdkMonitor *self)
{
	self->geometry = GDK_RECTANGLE_INIT(0, 0, 1280, 720);
	self->scale_factor = 1;
}

GdkMonitor *dtk_gdk_monitor_new(GdkDisplay *display)
{
	GdkMonitor *monitor = g_object_new(GDK_TYPE_MONITOR, NULL);
	monitor->display = display;
	monitor->model = g_strdup("DTK Headless Monitor");
	return monitor;
}

GdkDisplay *gdk_monitor_get_display(GdkMonitor *monitor)
{
	g_return_val_if_fail(GDK_IS_MONITOR(monitor), NULL);
	return monitor->display;
}

void gdk_monitor_get_geometry(GdkMonitor *monitor, GdkRectangle *geometry)
{
	g_return_if_fail(GDK_IS_MONITOR(monitor));
	if (geometry)
		*geometry = monitor->geometry;
}

int gdk_monitor_get_width(GdkMonitor *monitor)
{
	g_return_val_if_fail(GDK_IS_MONITOR(monitor), 0);
	return monitor->geometry.width;
}

int gdk_monitor_get_height(GdkMonitor *monitor)
{
	g_return_val_if_fail(GDK_IS_MONITOR(monitor), 0);
	return monitor->geometry.height;
}

int gdk_monitor_get_scale_factor(GdkMonitor *monitor)
{
	g_return_val_if_fail(GDK_IS_MONITOR(monitor), 1);
	return monitor->scale_factor;
}

const char *gdk_monitor_get_model(GdkMonitor *monitor)
{
	g_return_val_if_fail(GDK_IS_MONITOR(monitor), NULL);
	return monitor->model;
}

gboolean gdk_monitor_is_valid(GdkMonitor *monitor)
{
	return GDK_IS_MONITOR(monitor);
}

void dtk_gdk_monitor_set_info(GdkMonitor *monitor, const GdkRectangle *geometry, int scale,
			      const char *model)
{
	if (!monitor)
		return;
	if (geometry && geometry->width > 0 && geometry->height > 0)
		monitor->geometry = *geometry;
	if (scale > 0)
		monitor->scale_factor = scale;
	if (model) {
		g_free(monitor->model);
		monitor->model = g_strdup(model);
	}
}

void dtk_gdk_seat_set_capabilities(GdkSeat *seat, GdkSeatCapabilities capabilities)
{
	if (!seat)
		return;
	seat->capabilities = capabilities;
	if (seat->pointer)
		seat->pointer->capabilities = (capabilities & GDK_SEAT_CAPABILITY_POINTER) ?
						      GDK_SEAT_CAPABILITY_POINTER :
						      (GdkSeatCapabilities)0;
	if (seat->keyboard)
		seat->keyboard->capabilities = (capabilities & GDK_SEAT_CAPABILITY_KEYBOARD) ?
						       GDK_SEAT_CAPABILITY_KEYBOARD :
						       (GdkSeatCapabilities)0;
	if (seat->touch)
		seat->touch->capabilities = (capabilities & GDK_SEAT_CAPABILITY_TOUCH) ?
						    GDK_SEAT_CAPABILITY_TOUCH :
						    (GdkSeatCapabilities)0;
}
