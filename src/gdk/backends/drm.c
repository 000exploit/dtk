/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK GDK DRM/KMS backend using libdrm only.
 *
 * Single primary surface: opens a DRM card (DTK_DRM_DEVICE or
 * /dev/dri/card0), becomes DRM master (fails cleanly with EBUSY when a
 * compositor already owns the device), picks a connected connector and its
 * preferred/current mode (DTK_DRM_CONNECTOR, DTK_DRM_MODE overrides),
 * allocates two dumb XRGB8888 framebuffers and presents with legacy
 * drmModePageFlip(page-flip-event) double buffering (SETCRTC fallback when
 * page flips are unavailable).  The DRM and evdev fds are watched by a
 * GSource on the default main context; evdev input (mice, touchscreens,
 * US-layout keyboards) is translated into GDK events.
 *
 * The CRTC is switched to the display mode only when the surface is shown,
 * blanked on hide/destroy and the previous CRTC configuration is restored
 * best-effort when the display is closed.
 */
#include "../gdk-private.h"
#include "drm-private.h"
#include "dtk-profiler.h"

#include <drm.h>
#include <drm_fourcc.h>
#include <drm_mode.h>
#include <xf86drm.h>
#include <xf86drmMode.h>

#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <math.h>
#include <poll.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>

#define DTK_DRM_DEFAULT_DEVICE "/dev/dri/card0"
#define DTK_DRM_RETRY_MS 10u
#define DTK_DRM_EVENT_BUF_SIZE 8192u
#define DTK_DRM_MAX_MODES 4096

typedef struct _DrmDisplay DrmDisplay;
typedef struct _DrmSurface DrmSurface;

typedef struct {
	uint32_t handle;
	uint32_t fb_id;
	uint32_t width;
	uint32_t height;
	uint32_t pitch;
	uint64_t size;
	guint8 *map;
} DrmBuffer;

struct _DrmSurface {
	GdkSurface *surface; /* borrowed */
	DrmDisplay *dd; /* borrowed */
	DrmBuffer buf[2];
	int front;
	int flip_target;
	gboolean flip_pending;
	gboolean present_pending;
	gboolean modeset_done;
	gboolean use_page_flip;
	gboolean destroying;
	gboolean warned_flip;
	gboolean warned_setcrtc;
	gboolean warned_present;
	guint32 flip_token;
	guint presented;
	guint flips;
	guint setcrtc_fallbacks;
	int logical_w;
	int logical_h;
	double scale;

	/* Direct rendering into the back scanout dumb buffer (scale 1). */
	DtkPaintSurface direct_surface; /* wrapper over direct buffer */
	int direct_buf;
	gboolean direct_active;
	gboolean direct_preserve;
	gboolean pending_direct;
	int pending_idx;

	/* Double-buffered scanout content tracking.  Buffer generation 0
	 * means unknown/blank and forces a full update; generations > 1 allow
	 * syncing only the previous frame's damage from the front buffer. */
	guint64 frame_gen;
	guint64 buf_gen[2];
	DtkRegion last_scanout_damage;
	DtkRegion pending_damage;
	gboolean pending_full;

	guint direct_frames;
	guint direct_partial_frames;
	guint direct_full_frames;
	guint scaled_partial_frames;
	guint sync_copies;
	guint64 sync_pixels;
};

struct _DrmDisplay {
	GdkDisplay *display; /* borrowed */
	int fd;
	gboolean master;
	uint32_t connector_id;
	char connector_name[64];
	uint32_t crtc_id;
	uint32_t width;
	uint32_t height;
	double scale;
	DtkDrmScaleFilter filter;
	DtkDrmScanoutFormat scanout_format;
	uint32_t scanout_bpp;
	gboolean direct_enabled;
	drmModeModeInfo mode;
	gboolean saved_crtc_valid;
	uint32_t saved_fb_id;
	uint32_t saved_x;
	uint32_t saved_y;
	gboolean saved_mode_valid;
	drmModeModeInfo saved_mode;
	gboolean modeset_changed;
	DrmSurface *surface; /* borrowed primary surface state */
	DtkDrmInput *input;
	GSource *source;
	guint source_id;
	guint retry_source_id;
	guint dispatch_depth;
	gboolean closing;
	gboolean pending_free;
	gboolean in_event_read;
	gboolean warned_read;
	guint32 next_flip_token;
};

/* Forward declarations for cross-calls within this file. */
static void drm_display_destroy(DrmDisplay *dd);
static gboolean drm_read_events(DrmDisplay *dd);
static void drm_schedule_retry(DrmDisplay *dd);
static void drm_surface_try_present(DrmSurface *ds);
static void drm_wait_for_flip(DrmSurface *ds, int timeout_ms);

/* ------------------------------------------------------------------ */
/* Small helpers                                                       */
/* ------------------------------------------------------------------ */

static void drm_set_error(GError **error, const char *fmt, ...) G_GNUC_PRINTF(2, 3);

static void drm_set_error(GError **error, const char *fmt, ...)
{
	if (!error)
		return;
	char msg[512];
	va_list ap;
	va_start(ap, fmt);
	vsnprintf(msg, sizeof(msg), fmt, ap);
	va_end(ap);
	msg[sizeof(msg) - 1] = '\0';
	g_set_error(error, G_FILE_ERROR, G_FILE_ERROR_FAILED, "%s", msg);
}

static gboolean drm_device_path(char *buf, size_t buflen)
{
	if (!buf || buflen == 0)
		return FALSE;
	const char *env = getenv("DTK_DRM_DEVICE");
	const char *path = (env && *env) ? env : DTK_DRM_DEFAULT_DEVICE;
	size_t len = strlen(path);
	if (len == 0 || len >= buflen)
		return FALSE;
	memcpy(buf, path, len + 1);
	return TRUE;
}

static DrmDisplay *drm_display_from(GdkDisplay *display)
{
	if (!display || !display->backend ||
	    strcmp(display->backend->name, "drm") != 0)
		return NULL;
	return display->backend_data;
}

static DrmSurface *drm_surface_from(GdkSurface *surface)
{
	if (!surface || !surface->display || !surface->display->backend ||
	    strcmp(surface->display->backend->name, "drm") != 0)
		return NULL;
	return surface->backend_data;
}

static gboolean drm_is_digit_string(const char *s)
{
	if (!s || !*s)
		return FALSE;
	for (const char *p = s; *p; p++)
		if (*p < '0' || *p > '9')
			return FALSE;
	return TRUE;
}

static double drm_read_edid_dpi(int width, int height)
{
	DIR *dir = opendir("/sys/class/drm");
	if (!dir)
		return 0.0;
	double dpi = 0.0;
	struct dirent *de;
	while ((de = readdir(dir))) {
		if (strncmp(de->d_name, "card", 4) != 0)
			continue;
		char path[512];
		if (snprintf(path, sizeof(path), "/sys/class/drm/%s/edid",
			     de->d_name) >= (int)sizeof(path))
			continue;
		FILE *f = fopen(path, "rb");
		if (!f)
			continue;
		guint8 buf[256];
		size_t n = fread(buf, 1, sizeof(buf), f);
		fclose(f);
		if (n < 128)
			continue;
		double d = dtk_drm_dpi_from_edid(buf, n, width, height);
		if (d > 0.0) {
			dpi = d;
			break;
		}
	}
	closedir(dir);
	return dpi;
}

static const char *drm_scale_source_name(DtkDrmScaleSource source)
{
	switch (source) {
	case DTK_DRM_SCALE_SOURCE_ENV_SCALE:
		return "DTK_DRM_SCALE";
	case DTK_DRM_SCALE_SOURCE_ENV_DPI:
		return "DTK_DRM_DPI";
	case DTK_DRM_SCALE_SOURCE_EDID:
		return "EDID";
	case DTK_DRM_SCALE_SOURCE_DEFAULT:
	default:
		return "default";
	}
}

/* ------------------------------------------------------------------ */
/* Dumb buffers                                                        */
/* ------------------------------------------------------------------ */

#ifdef DTK_DRM_HAVE_MODERN_DUMB_API
static int drm_dumb_create(int fd, uint32_t width, uint32_t height, uint32_t bpp,
			   uint32_t *handle, uint32_t *pitch, uint64_t *size)
{
	int r = drmModeCreateDumbBuffer(fd, width, height, bpp, 0, handle, pitch, size);
	if (r == 0)
		return 0;
	return r < 0 ? r : -EIO;
}

static int drm_dumb_map(int fd, uint32_t handle, uint64_t *offset)
{
	int r = drmModeMapDumbBuffer(fd, handle, offset);
	if (r == 0)
		return 0;
	return r < 0 ? r : -EIO;
}

static void drm_dumb_destroy(int fd, uint32_t handle)
{
	if (fd >= 0 && handle != 0)
		(void)drmModeDestroyDumbBuffer(fd, handle);
}
#else
static int drm_dumb_create(int fd, uint32_t width, uint32_t height, uint32_t bpp,
			   uint32_t *handle, uint32_t *pitch, uint64_t *size)
{
	struct drm_mode_create_dumb creq;
	memset(&creq, 0, sizeof(creq));
	creq.width = width;
	creq.height = height;
	creq.bpp = bpp;
	if (drmIoctl(fd, DRM_IOCTL_MODE_CREATE_DUMB, &creq) < 0)
		return errno ? -errno : -EIO;
	*handle = creq.handle;
	*pitch = creq.pitch;
	*size = creq.size;
	return 0;
}

static int drm_dumb_map(int fd, uint32_t handle, uint64_t *offset)
{
	struct drm_mode_map_dumb mreq;
	memset(&mreq, 0, sizeof(mreq));
	mreq.handle = handle;
	if (drmIoctl(fd, DRM_IOCTL_MODE_MAP_DUMB, &mreq) < 0)
		return errno ? -errno : -EIO;
	*offset = mreq.offset;
	return 0;
}

static void drm_dumb_destroy(int fd, uint32_t handle)
{
	if (fd >= 0 && handle != 0) {
		struct drm_mode_destroy_dumb dreq;
		memset(&dreq, 0, sizeof(dreq));
		dreq.handle = handle;
		(void)drmIoctl(fd, DRM_IOCTL_MODE_DESTROY_DUMB, &dreq);
	}
}
#endif

static void drm_buffer_clear(DrmBuffer *buf)
{
	if (buf && buf->map && buf->size > 0 && buf->size <= SIZE_MAX)
		memset(buf->map, 0, (size_t)buf->size);
}

static void drm_buffer_destroy(DrmBuffer *buf, int fd)
{
	if (!buf)
		return;
	if (buf->fb_id != 0 && fd >= 0)
		(void)drmModeRmFB(fd, buf->fb_id);
	if (buf->map && buf->size > 0 && buf->size <= SIZE_MAX)
		(void)munmap(buf->map, (size_t)buf->size);
	if (buf->handle != 0)
		drm_dumb_destroy(fd, buf->handle);
	memset(buf, 0, sizeof(*buf));
}

static gboolean drm_buffer_create(DrmBuffer *buf, int fd, uint32_t width, uint32_t height,
				  DtkDrmScanoutFormat format, GError **error)
{
	if (!buf || fd < 0)
		return FALSE;
	memset(buf, 0, sizeof(*buf));
	if (width == 0 || height == 0 || width > DTK_DRM_MAX_DIMENSION ||
	    height > DTK_DRM_MAX_DIMENSION) {
		drm_set_error(error, "invalid DRM framebuffer size %ux%u", width, height);
		return FALSE;
	}
	uint32_t handle = 0;
	uint32_t pitch = 0;
	uint64_t size = 0;
	uint32_t bpp = dtk_drm_scanout_bpp(format);
	int r = drm_dumb_create(fd, width, height, bpp, &handle, &pitch, &size);
	if (r != 0) {
		drm_set_error(error, "cannot create %ux%u dumb buffer: %s", width, height,
			      strerror(-r));
		if (handle != 0)
			drm_dumb_destroy(fd, handle);
		return FALSE;
	}
	if (!dtk_drm_validate_fb_geometry(width, height, pitch, size, bpp)) {
		drm_set_error(error,
			      "dumb buffer returned invalid geometry: %ux%u pitch=%u size=%llu",
			      width, height, pitch, (unsigned long long)size);
		drm_dumb_destroy(fd, handle);
		return FALSE;
	}
	uint64_t offset = 0;
	r = drm_dumb_map(fd, handle, &offset);
	if (r != 0) {
		drm_set_error(error, "cannot map dumb buffer: %s", strerror(-r));
		drm_dumb_destroy(fd, handle);
		return FALSE;
	}
	if (offset > (uint64_t)INT64_MAX) {
		drm_set_error(error, "dumb buffer mmap offset is out of range");
		drm_dumb_destroy(fd, handle);
		return FALSE;
	}
	void *map = mmap(NULL, (size_t)size, PROT_READ | PROT_WRITE, MAP_SHARED, fd,
			 (off_t)offset);
	if (map == MAP_FAILED) {
		int err = errno;
		drm_set_error(error, "mmap of dumb buffer failed: %s", strerror(err));
		drm_dumb_destroy(fd, handle);
		return FALSE;
	}
	memset(map, 0, (size_t)size);
	uint32_t fb_id = 0;
	int add_err = 0;
	uint32_t handles[4] = { handle, 0, 0, 0 };
	uint32_t pitches[4] = { pitch, 0, 0, 0 };
	uint32_t offsets[4] = { 0, 0, 0, 0 };
	if (format == DTK_DRM_SCANOUT_RGB565) {
		if (drmModeAddFB2(fd, width, height, DRM_FORMAT_RGB565, handles,
				  pitches, offsets, &fb_id, 0) != 0) {
			add_err = errno;
			if (drmModeAddFB(fd, width, height, 16, 16, pitch, handle,
					 &fb_id) != 0) {
				int err2 = errno;
				drm_set_error(error,
					      "cannot create RGB565 framebuffer: %s (AddFB: %s)",
					      strerror(add_err), strerror(err2));
				(void)munmap(map, (size_t)size);
				drm_dumb_destroy(fd, handle);
				return FALSE;
			}
		}
	} else if (drmModeAddFB(fd, width, height, 24, 32, pitch, handle, &fb_id) != 0) {
		add_err = errno;
		if (drmModeAddFB2(fd, width, height, DRM_FORMAT_XRGB8888, handles,
				  pitches, offsets, &fb_id, 0) != 0) {
			int err2 = errno;
			drm_set_error(error,
				      "cannot create framebuffer for dumb buffer: %s (AddFB2: %s)",
				      strerror(add_err), strerror(err2));
			(void)munmap(map, (size_t)size);
			drm_dumb_destroy(fd, handle);
			return FALSE;
		}
	}
	buf->handle = handle;
	buf->fb_id = fb_id;
	buf->width = width;
	buf->height = height;
	buf->pitch = pitch;
	buf->size = size;
	buf->map = map;
	return TRUE;
}

/* ------------------------------------------------------------------ */
/* Probe                                                               */
/* ------------------------------------------------------------------ */

static gboolean drm_check_kms_device(int fd, const char *path, GError **error)
{
	errno = 0;
	int kms = drmIsKMS(fd);
	if (kms > 0)
		return TRUE;
	int err = errno;
	if (kms < 0) {
		int e = -kms;
		drm_set_error(error, "DRM device %s is not usable: %s", path, strerror(e));
	} else if (err != 0) {
		drm_set_error(error, "DRM device %s does not support KMS/modesetting: %s",
			      path, strerror(err));
	} else {
		drm_set_error(error, "DRM device %s does not support KMS/modesetting", path);
	}
	return FALSE;
}

static gboolean drm_probe_device(const char *path, GError **error)
{
	int fd = open(path, O_RDWR | O_CLOEXEC);
	if (fd < 0) {
		int err = errno;
		if (err == ENOENT)
			drm_set_error(error,
				      "DRM device %s not found (set DTK_DRM_DEVICE to select a card)",
				      path);
		else if (err == EACCES || err == EPERM)
			drm_set_error(error, "DRM device %s: permission denied (%s)", path,
				      strerror(err));
		else
			drm_set_error(error, "cannot open DRM device %s: %s", path,
				      strerror(err));
		return FALSE;
	}
	if (!drm_check_kms_device(fd, path, error)) {
		close(fd);
		return FALSE;
	}
	if (drmSetMaster(fd) < 0) {
		int err = errno;
		if (err == EBUSY)
			drm_set_error(error,
				      "DRM device %s is busy (another DRM master/compositor is active)",
				      path);
		else if (err == EACCES || err == EPERM)
			drm_set_error(error,
				      "DRM device %s: not permitted to become DRM master (%s)",
				      path, strerror(err));
		else
			drm_set_error(error, "DRM device %s: cannot become DRM master: %s",
				      path, strerror(err));
		close(fd);
		return FALSE;
	}
	gboolean ok = FALSE;
	drmModeRes *res = drmModeGetResources(fd);
	if (!res) {
		int err = errno;
		drm_set_error(error, "DRM device %s: cannot query KMS resources: %s", path,
			      strerror(err));
		goto out;
	}
	if (res->count_crtcs <= 0 || res->count_connectors <= 0 || !res->crtcs ||
	    !res->connectors) {
		drm_set_error(error, "DRM device %s has no CRTCs or connectors", path);
		drmModeFreeResources(res);
		goto out;
	}
	gboolean connected = FALSE;
	for (int i = 0; i < res->count_connectors; i++) {
		drmModeConnector *conn = drmModeGetConnector(fd, res->connectors[i]);
		if (!conn)
			continue;
		if (conn->connection == DRM_MODE_CONNECTED && conn->count_modes > 0 &&
		    conn->modes)
			connected = TRUE;
		drmModeFreeConnector(conn);
		if (connected)
			break;
	}
	drmModeFreeResources(res);
	if (!connected) {
		drm_set_error(error, "DRM device %s has no connected connector with modes",
			      path);
		goto out;
	}
	ok = TRUE;
out:
	(void)drmDropMaster(fd);
	close(fd);
	return ok;
}

static gboolean drm_probe(GError **error)
{
	char path[256];
	if (!drm_device_path(path, sizeof(path))) {
		drm_set_error(error, "DRM device path from DTK_DRM_DEVICE is too long");
		return FALSE;
	}
	return drm_probe_device(path, error);
}

/* ------------------------------------------------------------------ */
/* Connector/CRTC/mode selection                                       */
/* ------------------------------------------------------------------ */

static uint32_t drm_pick_crtc_for_mask(const drmModeRes *res, uint32_t possible)
{
	if (!res || !res->crtcs)
		return 0;
	for (int i = 0; i < res->count_crtcs && i < 32; i++) {
		if ((possible & (1u << i)) != 0)
			return res->crtcs[i];
	}
	return 0;
}

static uint32_t drm_select_crtc(int fd, const drmModeRes *res,
				const drmModeConnector *conn)
{
	if (!res || !conn)
		return 0;
	if (conn->encoder_id != 0) {
		drmModeEncoder *enc = drmModeGetEncoder(fd, conn->encoder_id);
		if (enc) {
			uint32_t id = enc->crtc_id;
			if (id == 0)
				id = drm_pick_crtc_for_mask(res, enc->possible_crtcs);
			drmModeFreeEncoder(enc);
			if (id != 0)
				return id;
		}
	}
	if (conn->encoders) {
		for (int i = 0; i < conn->count_encoders; i++) {
			drmModeEncoder *enc = drmModeGetEncoder(fd, conn->encoders[i]);
			if (!enc)
				continue;
			uint32_t id = enc->crtc_id;
			if (id == 0)
				id = drm_pick_crtc_for_mask(res, enc->possible_crtcs);
			drmModeFreeEncoder(enc);
			if (id != 0)
				return id;
		}
	}
	if (res->count_crtcs > 0 && res->crtcs)
		return res->crtcs[0];
	return 0;
}

static gboolean drm_mode_matches(const drmModeModeInfo *a, const drmModeModeInfo *b)
{
	if (!a || !b)
		return FALSE;
	return a->clock == b->clock && a->hdisplay == b->hdisplay &&
	       a->vdisplay == b->vdisplay && a->htotal == b->htotal &&
	       a->vtotal == b->vtotal;
}

static gboolean drm_connector_matches(const char *want, const drmModeConnector *conn)
{
	if (!want || !*want)
		return TRUE;
	if (!conn)
		return FALSE;
	if (drm_is_digit_string(want)) {
		errno = 0;
		char *end = NULL;
		unsigned long id = strtoul(want, &end, 10);
		if (errno == 0 && end != want && end && *end == '\0')
			return (uint32_t)id == conn->connector_id;
		return FALSE;
	}
	char name[64];
	dtk_drm_connector_name(conn->connector_type, conn->connector_type_id, name,
			       sizeof(name));
	return g_ascii_strcasecmp(want, name) == 0;
}

/* ------------------------------------------------------------------ */
/* Modeset / CRTC state                                                */
/* ------------------------------------------------------------------ */

static int drm_do_setcrtc(DrmSurface *ds, uint32_t fb_id)
{
	DrmDisplay *dd = ds ? ds->dd : NULL;
	if (!dd || dd->fd < 0 || dd->crtc_id == 0 || dd->connector_id == 0)
		return -EINVAL;
	errno = 0;
	if (drmModeSetCrtc(dd->fd, dd->crtc_id, fb_id, 0, 0, &dd->connector_id, 1,
			   &dd->mode) == 0)
		return 0;
	return errno != 0 ? -errno : -EIO;
}

static gboolean drm_do_disable_crtc(DrmDisplay *dd)
{
	if (!dd || dd->fd < 0 || dd->crtc_id == 0)
		return FALSE;
	errno = 0;
	return drmModeSetCrtc(dd->fd, dd->crtc_id, 0, 0, 0, NULL, 0, NULL) == 0;
}

static void drm_restore_crtc(DrmDisplay *dd)
{
	if (!dd || dd->fd < 0 || dd->crtc_id == 0)
		return;
	if (dd->saved_crtc_valid && dd->saved_fb_id != 0 && dd->saved_mode_valid) {
		if (drmModeSetCrtc(dd->fd, dd->crtc_id, dd->saved_fb_id, dd->saved_x,
				   dd->saved_y, &dd->connector_id, 1,
				   &dd->saved_mode) == 0)
			return;
	}
	(void)drm_do_disable_crtc(dd);
}

/* ------------------------------------------------------------------ */
/* Presentation: copy renderer target and flip                         */
/* ------------------------------------------------------------------ */

#if defined(__BYTE_ORDER__) && defined(__ORDER_LITTLE_ENDIAN__) && \
	__BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__
#define DRM_NATIVE_LITTLE_ENDIAN 1
#else
#define DRM_NATIVE_LITTLE_ENDIAN 0
#endif

/* DRM_FORMAT_XRGB8888 is defined as a little-endian 32-bit word [31:0]
 * x:R:G:B, so on a big-endian host the native 0x00RRGGBB pixels written by
 * the CPU blitter have bytes x,R,G,B and must be byte-swapped for scanout. */
static void drm_swap_framebuffer_endian(DrmBuffer *dst)
{
#if !DRM_NATIVE_LITTLE_ENDIAN && defined(__GNUC__)
	for (uint32_t y = 0; y < dst->height; y++) {
		guint8 *row = dst->map + (gsize)y * dst->pitch;
		for (uint32_t x = 0; x < dst->width; x++) {
			uint32_t v;
			memcpy(&v, row + (gsize)x * 4u, sizeof(v));
			v = __builtin_bswap32(v);
			memcpy(row + (gsize)x * 4u, &v, sizeof(v));
		}
	}
#else
	(void)dst;
#endif
}

static void drm_reset_direct_state(DrmSurface *ds)
{
	if (!ds)
		return;
	if (ds->direct_active && ds->surface && !ds->surface->destroyed) {
		GskRenderer *renderer =
			dtk_gdk_surface_get_renderer(ds->surface);
		if (renderer &&
		    dtk_gsk_renderer_get_target(renderer) == &ds->direct_surface)
			dtk_gsk_renderer_detach_external_target(renderer);
	}
	ds->direct_active = FALSE;
	ds->direct_preserve = FALSE;
	ds->direct_buf = -1;
	memset(&ds->direct_surface, 0, sizeof(ds->direct_surface));
	ds->pending_direct = FALSE;
	ds->pending_idx = 0;
}

static void drm_reset_scanout_tracking(DrmSurface *ds)
{
	if (!ds)
		return;
	drm_reset_direct_state(ds);
	ds->frame_gen = 0;
	ds->buf_gen[0] = 0;
	ds->buf_gen[1] = 0;
	dtk_region_clear(&ds->last_scanout_damage);
	dtk_region_clear(&ds->pending_damage);
	ds->pending_full = TRUE;
}


static void drm_sync_scanout_damage(DrmSurface *ds, DrmBuffer *dst)
{
	if (!ds || !dst || !dst->map)
		return;
	DrmDisplay *dd = ds->dd;
	int front = ds->front;
	if (front < 0 || front > 1 || front == (int)(dst - &ds->buf[0]))
		return;
	DrmBuffer *src = &ds->buf[front];
	if (!src->map)
		return;
	uint32_t bpp = dd->scanout_bpp;
	for (guint i = 0; i < ds->last_scanout_damage.n_rects; i++) {
		const DtkRect *r = &ds->last_scanout_damage.rects[i];
		dtk_drm_copy_scanout_region(dst->map, dst->pitch, src->map,
					    src->pitch, dst->width, dst->height, bpp, r);
		if (r->width > 0 && r->height > 0)
			ds->sync_pixels += (guint64)r->width * (guint64)r->height;
	}
	ds->sync_copies++;
}


static gboolean drm_copy_target(DrmSurface *ds, DrmBuffer *dst,
				const DtkPaintSurface *target, const DtkRegion *damage,
				gboolean force_full, DtkRegion *out_region,
				gboolean *out_full)
{
	if (!ds || !dst || !dst->map || !target || !out_region)
		return FALSE;
	DrmDisplay *dd = ds->dd;
	if (!dd || dst->width != dd->width || dst->height != dd->height)
		return FALSE;
	dtk_region_clear(out_region);
	gboolean full = force_full || !damage || damage->n_rects == 0;
	/* Scaled XRGB8888 output uses the vectorized full-surface blit; do not
	 * pay the double-buffer previous-frame sync copy just to overwrite the
	 * whole scanout afterwards. */
	if (dd->scanout_format == DTK_DRM_SCANOUT_XRGB8888 &&
	    (target->width != (int)dd->width || target->height != (int)dd->height))
		full = TRUE;
	int back = (int)(dst - &ds->buf[0]);
	if (!full) {
		/* Double buffering: the recycled back buffer holds an older
		 * frame.  It must contain the immediately previous frame
		 * (generation frame_gen - 1) before a damage-only update can
		 * preserve untouched pixels. */
		if (!DRM_NATIVE_LITTLE_ENDIAN || ds->frame_gen <= 1 ||
		    back < 0 || back > 1 || ds->buf_gen[back] != ds->frame_gen - 1 ||
		    ds->last_scanout_damage.n_rects == 0)
			full = TRUE;
	}
	if (full) {
		if (!dtk_drm_blit_surface_filtered_fmt(dst->map, dst->width, dst->height,
						       dst->pitch, dst->size, target,
						       dd->filter, dd->scanout_format))
			return FALSE;
		if (dd->scanout_format == DTK_DRM_SCANOUT_XRGB8888)
			drm_swap_framebuffer_endian(dst);
		dtk_region_add_xywh(out_region, 0, 0, (int)dst->width,
				    (int)dst->height);
		if (out_full)
			*out_full = TRUE;
	} else {
		if (!dtk_drm_map_damage_to_scanout(target->width, target->height,
						   (int)dst->width, (int)dst->height,
						   damage, out_region) ||
		    dtk_region_is_empty(out_region))
			return FALSE;
		drm_sync_scanout_damage(ds, dst);
		if (!dtk_drm_blit_surface_damage_filtered(
			    dst->map, dst->width, dst->height, dst->pitch, dst->size,
			    target, dd->filter, dd->scanout_format, damage))
			return FALSE;
		ds->scaled_partial_frames++;
		if (out_full)
			*out_full = FALSE;
	}
	ds->logical_w = target->width;
	ds->logical_h = target->height;
	return TRUE;
}

static gboolean drm_retry_cb(gpointer data)
{
	DrmDisplay *dd = data;
	if (!dd)
		return G_SOURCE_REMOVE;
	dd->retry_source_id = 0;
	if (dd->closing)
		return G_SOURCE_REMOVE;
	(void)drm_read_events(dd);
	DrmSurface *ds = dd->surface;
	if (ds && (ds->present_pending || ds->pending_direct) && !ds->flip_pending)
		drm_surface_try_present(ds);
	return G_SOURCE_REMOVE;
}

static void drm_schedule_retry(DrmDisplay *dd)
{
	if (!dd || dd->closing || dd->retry_source_id != 0)
		return;
	dd->retry_source_id = g_timeout_add(DTK_DRM_RETRY_MS, drm_retry_cb, dd);
}

typedef enum {
	DRM_SUBMIT_OK = 0,
	DRM_SUBMIT_PENDING,
	DRM_SUBMIT_FAILED,
} DrmSubmitResult;

static DrmSubmitResult drm_submit_buffer(DrmSurface *ds, int idx, gboolean direct)
{
	DrmDisplay *dd = ds ? ds->dd : NULL;
	if (!ds || !dd || dd->fd < 0 || idx < 0 || idx > 1)
		return DRM_SUBMIT_FAILED;
	DrmBuffer *dst = &ds->buf[idx];
	if (!dst->map)
		return DRM_SUBMIT_FAILED;
	if (ds->use_page_flip) {
		dd->next_flip_token++;
		if (dd->next_flip_token == 0)
			dd->next_flip_token = 1;
		ds->flip_token = dd->next_flip_token;
		errno = 0;
		int r = drmModePageFlip(dd->fd, dd->crtc_id, dst->fb_id,
					DRM_MODE_PAGE_FLIP_EVENT,
					(void *)(uintptr_t)ds->flip_token);
		if (r == 0) {
			ds->flip_pending = TRUE;
			ds->flip_target = idx;
			ds->presented++;
			return DRM_SUBMIT_OK;
		}
		int err = errno;
		if (err == EBUSY || err == EINPROGRESS || err == EAGAIN) {
			if (direct) {
				ds->pending_direct = TRUE;
				ds->pending_idx = idx;
			} else {
				ds->present_pending = TRUE;
			}
			drm_schedule_retry(dd);
			return DRM_SUBMIT_PENDING;
		}
		if (!ds->warned_flip) {
			g_warning("drm: page flip failed (%s); falling back to SETCRTC",
				  strerror(err));
			ds->warned_flip = TRUE;
		}
		ds->use_page_flip = FALSE;
	}
	int r = drm_do_setcrtc(ds, dst->fb_id);
	if (r == 0) {
		ds->front = idx;
		ds->presented++;
		ds->setcrtc_fallbacks++;
		dd->modeset_changed = TRUE;
		return DRM_SUBMIT_OK;
	}
	int err = -r;
	if (err == EBUSY || err == EINPROGRESS || err == EAGAIN) {
		if (direct) {
			ds->pending_direct = TRUE;
			ds->pending_idx = idx;
		} else {
			ds->present_pending = TRUE;
		}
		drm_schedule_retry(dd);
		return DRM_SUBMIT_PENDING;
	}
	if (!ds->warned_setcrtc) {
		g_warning("drm: present SETCRTC failed: %s", strerror(err));
		ds->warned_setcrtc = TRUE;
	}
	return DRM_SUBMIT_FAILED;
}

static void drm_surface_try_present(DrmSurface *ds)
{
	if (!ds || ds->destroying || !ds->dd || ds->dd->closing)
		return;
	if (!ds->modeset_done || (!ds->present_pending && !ds->pending_direct) ||
	    ds->flip_pending)
		return;
	if (!ds->surface || ds->surface->destroyed || !ds->surface->mapped)
		return;
	DrmDisplay *dd = ds->dd;
	if (dd->fd < 0)
		return;
	if (ds->pending_direct) {
		int idx = ds->pending_idx;
		DrmSubmitResult r = drm_submit_buffer(ds, idx, TRUE);
		if (r == DRM_SUBMIT_OK) {
			ds->pending_direct = FALSE;
		} else if (r == DRM_SUBMIT_FAILED) {
			ds->pending_direct = FALSE;
			if (idx >= 0 && idx <= 1)
				ds->buf_gen[idx] = 0;
			if (!ds->warned_present) {
				g_warning("drm: direct page flip retry failed");
				ds->warned_present = TRUE;
			}
		}
		if (!ds->pending_direct && ds->present_pending && !ds->flip_pending)
			drm_surface_try_present(ds);
		return;
	}
	GskRenderer *renderer = dtk_gdk_surface_get_renderer(ds->surface);
	DtkPaintSurface *target = dtk_gsk_renderer_get_target(renderer);
	if (!target || !target->pixels)
		return;
	int back = 1 - ds->front;
	if (back < 0 || back > 1)
		return;
	DrmBuffer *dst = &ds->buf[back];
	if (!dst->map)
		return;
	DtkRegion scan_damage;
	dtk_region_init(&scan_damage);
	gboolean full = FALSE;
	DTK_PROFILER_SCOPE("GDK", "drm.present", "copy and page flip");
	DTK_PROFILER_SCOPE_DECL(copy_scope) = { 0 };
	DTK_PROFILER_SCOPE_BEGINF(copy_scope, "GDK", "drm.buffer_copy",
				  "target=%dx%d scanout=%dx%d filter=%d",
				  target->width, target->height, dst->width, dst->height,
				  (int)ds->dd->filter);
	gboolean copied = drm_copy_target(ds, dst, target,
					  ds->pending_full ? NULL : &ds->pending_damage,
					  ds->pending_full, &scan_damage, &full);
	DTK_PROFILER_SCOPE_END(copy_scope);
	if (!copied) {
		ds->present_pending = FALSE;
		dtk_region_free(&scan_damage);
		if (!ds->warned_present) {
			g_warning("drm: cannot copy renderer target into framebuffer");
			ds->warned_present = TRUE;
		}
		return;
	}
	DrmSubmitResult r = drm_submit_buffer(ds, back, FALSE);
	if (r == DRM_SUBMIT_PENDING) {
		dtk_region_free(&scan_damage);
		return;
	}
	ds->present_pending = FALSE;
	if (r == DRM_SUBMIT_FAILED) {
		dtk_region_free(&scan_damage);
		return;
	}
	ds->frame_gen++;
	if (ds->frame_gen == 0)
		ds->frame_gen = 1;
	ds->buf_gen[back] = ds->frame_gen;
	dtk_region_clear(&ds->last_scanout_damage);
	dtk_region_union(&ds->last_scanout_damage, &scan_damage);
	dtk_region_free(&scan_damage);
}

static gboolean drm_read_events(DrmDisplay *dd)
{
	if (!dd || dd->fd < 0 || dd->in_event_read)
		return TRUE;
	DTK_PROFILER_SCOPE("GDK", "drm.events", "read drm events");
	dd->in_event_read = TRUE;
	gboolean ok = TRUE;
	guint8 buf[DTK_DRM_EVENT_BUF_SIZE];
	for (;;) {
		ssize_t n = read(dd->fd, buf, sizeof(buf));
		if (n < 0) {
			if (errno == EINTR)
				continue;
			if (errno == EAGAIN || errno == EWOULDBLOCK)
				break;
			if (!dd->warned_read) {
				g_warning("drm: event read failed: %s", strerror(errno));
				dd->warned_read = TRUE;
			}
			ok = FALSE;
			break;
		}
		if (n == 0) {
			if (!dd->warned_read) {
				g_warning("drm: DRM device closed while reading events");
				dd->warned_read = TRUE;
			}
			ok = FALSE;
			break;
		}
		size_t off = 0;
		while (off + sizeof(struct drm_event) <= (size_t)n) {
			const struct drm_event *ev =
				(const struct drm_event *)(const void *)(buf + off);
			if (ev->length < sizeof(struct drm_event) ||
			    (size_t)ev->length > (size_t)n - off) {
				if (!dd->warned_read) {
					g_warning("drm: malformed event on DRM fd");
					dd->warned_read = TRUE;
				}
				ok = FALSE;
				break;
			}
			if (ev->type == DRM_EVENT_FLIP_COMPLETE &&
			    ev->length >= sizeof(struct drm_event_vblank)) {
				const struct drm_event_vblank *vbl =
					(const struct drm_event_vblank *)(const void *)ev;
				DrmSurface *ds = dd->surface;
				if (ds && ds->flip_pending &&
				    vbl->user_data == (uint64_t)(uintptr_t)ds->flip_token) {
					ds->flip_pending = FALSE;
					ds->front = ds->flip_target;
					ds->flips++;
					if (ds->modeset_done && dd->surface == ds &&
					    ds->surface && !ds->surface->destroyed &&
					    !ds->surface->mapped && !ds->destroying) {
						if (drm_do_disable_crtc(dd)) {
							ds->modeset_done = FALSE;
							drm_buffer_clear(&ds->buf[0]);
							drm_buffer_clear(&ds->buf[1]);
							ds->front = 0;
							ds->flip_target = 0;
							drm_reset_scanout_tracking(ds);
						}
					}
					if ((ds->present_pending || ds->pending_direct) &&
					    dd->surface == ds && ds->surface &&
					    !ds->surface->destroyed && ds->surface->mapped)
						drm_surface_try_present(ds);
				}
			}
			off += ev->length;
		}
	}
	dd->in_event_read = FALSE;
	return ok;
}

static void drm_wait_for_flip(DrmSurface *ds, int timeout_ms)
{
	if (!ds || !ds->flip_pending || !ds->dd || ds->dd->fd < 0)
		return;
	DTK_PROFILER_SCOPE("GDK", "drm.flip_wait", "wait page flip event");
	gint64 end = g_get_monotonic_time() + (gint64)timeout_ms * 1000;
	while (ds->flip_pending && ds->dd && !ds->dd->closing) {
		gint64 now = g_get_monotonic_time();
		if (now >= end)
			break;
		gint64 remaining_us = end - now;
		int wait_ms = (int)((remaining_us + 999) / 1000);
		if (wait_ms < 1)
			wait_ms = 1;
		struct pollfd pfd = { .fd = ds->dd->fd, .events = POLLIN };
		int pr = poll(&pfd, 1, wait_ms);
		if (pr > 0) {
			if (!drm_read_events(ds->dd))
				break;
		} else if (pr == 0) {
			break;
		} else if (errno != EINTR) {
			break;
		}
	}
}

/* ------------------------------------------------------------------ */
/* Surface vtable                                                      */
/* ------------------------------------------------------------------ */

static gboolean drm_surface_create(GdkSurface *surface, GError **error)
{
	DrmDisplay *dd = drm_display_from(surface ? surface->display : NULL);
	if (!dd || dd->closing) {
		drm_set_error(error, "DRM display is not available");
		return FALSE;
	}
	if (dd->surface != NULL) {
		drm_set_error(error,
			      "DRM backend supports a single primary surface (no popups/multi-window)");
		return FALSE;
	}
	if (dd->width == 0 || dd->height == 0 || dd->width > DTK_DRM_MAX_DIMENSION ||
	    dd->height > DTK_DRM_MAX_DIMENSION) {
		drm_set_error(error, "DRM mode has invalid dimensions %ux%u", dd->width,
			      dd->height);
		return FALSE;
	}
	DrmSurface *ds = g_new0(DrmSurface, 1);
	ds->surface = surface;
	ds->dd = dd;
	ds->use_page_flip = TRUE;
	ds->front = 0;
	ds->direct_buf = -1;
	ds->pending_full = TRUE;
	dtk_region_init(&ds->last_scanout_damage);
	dtk_region_init(&ds->pending_damage);
	if (!drm_buffer_create(&ds->buf[0], dd->fd, dd->width, dd->height,
			       dd->scanout_format, error)) {
		g_free(ds);
		return FALSE;
	}
	if (!drm_buffer_create(&ds->buf[1], dd->fd, dd->width, dd->height,
			       dd->scanout_format, error)) {
		drm_buffer_destroy(&ds->buf[0], dd->fd);
		g_free(ds);
		return FALSE;
	}
	int logical_w = (int)dd->width;
	int logical_h = (int)dd->height;
	dtk_drm_logical_size(dd->width, dd->height, dd->scale, &logical_w, &logical_h);
	ds->scale = dd->scale;
	ds->logical_w = logical_w;
	ds->logical_h = logical_h;
	surface->backend_data = ds;
	surface->width = logical_w;
	surface->height = logical_h;
	dd->surface = ds;
	GdkDisplay *display = surface->display;
	if (display && display->monitor) {
		display->monitor->geometry =
			(GdkRectangle){ 0, 0, logical_w, logical_h };
		display->monitor->scale_factor = 1;
		g_free(display->monitor->model);
		display->monitor->model =
			g_strdup_printf("DRM %s %ux%u", dd->connector_name, dd->width,
					dd->height);
	}
	return TRUE;
}

static void drm_surface_destroy(GdkSurface *surface)
{
	DrmSurface *ds = drm_surface_from(surface);
	if (!ds)
		return;
	DrmDisplay *dd = ds->dd;
	ds->destroying = TRUE;
	ds->present_pending = FALSE;
	if (ds->flip_pending)
		drm_wait_for_flip(ds, 50);
	drm_reset_scanout_tracking(ds);
	dtk_region_free(&ds->last_scanout_damage);
	dtk_region_free(&ds->pending_damage);
	ds->direct_active = FALSE;
	if (dd && dd->fd >= 0) {
		if (ds->modeset_done)
			(void)drm_do_disable_crtc(dd);
		ds->modeset_done = FALSE;
		drm_buffer_destroy(&ds->buf[0], dd->fd);
		drm_buffer_destroy(&ds->buf[1], dd->fd);
		if (dd->surface == ds)
			dd->surface = NULL;
	} else if (dd && dd->surface == ds) {
		dd->surface = NULL;
	}
	if (surface)
		surface->backend_data = NULL;
	g_free(ds);
}

static void drm_surface_show(GdkSurface *surface)
{
	DrmSurface *ds = drm_surface_from(surface);
	if (!ds || !ds->dd || ds->dd->closing || ds->destroying)
		return;
	DrmDisplay *dd = ds->dd;
	if (dd->fd < 0)
		return;
	if (!ds->modeset_done) {
		int r = drm_do_setcrtc(ds, ds->buf[ds->front].fb_id);
		if (r != 0) {
			if (!ds->warned_setcrtc) {
				g_warning("drm: initial SETCRTC failed: %s", strerror(-r));
				ds->warned_setcrtc = TRUE;
			}
			return;
		}
		ds->modeset_done = TRUE;
		dd->modeset_changed = TRUE;
	}
}

static void drm_surface_hide(GdkSurface *surface)
{
	DrmSurface *ds = drm_surface_from(surface);
	if (!ds)
		return;
	DrmDisplay *dd = ds->dd;
	ds->present_pending = FALSE;
	if (ds->flip_pending)
		drm_wait_for_flip(ds, 20);
	drm_reset_direct_state(ds);
	if (dd && dd->fd >= 0) {
		if (ds->modeset_done && drm_do_disable_crtc(dd))
			ds->modeset_done = FALSE;
	}
	if (!ds->modeset_done) {
		drm_buffer_clear(&ds->buf[0]);
		drm_buffer_clear(&ds->buf[1]);
		ds->front = 0;
		ds->flip_target = 0;
		drm_reset_scanout_tracking(ds);
	}
	ds->present_pending = FALSE;
}

static gboolean drm_surface_resize(GdkSurface *surface, int width, int height)
{
	(void)width;
	(void)height;
	DrmSurface *ds = drm_surface_from(surface);
	if (!ds || !ds->dd)
		return FALSE;
	/* The display mode and output scale are fixed.  Keep GTK's logical
	 * surface size at the scaled logical dimensions so layout fills the
	 * screen; DTK's configure path writes the requested size before calling
	 * us, so restore it here. */
	if (surface->width != ds->logical_w || surface->height != ds->logical_h) {
		surface->width = ds->logical_w;
		surface->height = ds->logical_h;
	}
	return TRUE;
}

static void drm_surface_set_title(GdkSurface *surface, const char *title)
{
	(void)surface;
	(void)title;
}

static void drm_surface_present(GdkSurface *surface, const DtkRegion *damage)
{
	DrmSurface *ds = drm_surface_from(surface);
	if (!ds || ds->destroying || !ds->dd || ds->dd->closing)
		return;
	/* Wait for the previous page flip before writing the next back buffer;
	 * otherwise animations can race ahead and queue several renders per
	 * vblank, causing visible frame jumping/jitter. */
	if (ds->flip_pending) {
		ds->present_pending = FALSE;
		ds->pending_direct = FALSE;
		drm_wait_for_flip(ds, 20);
	}
	dtk_region_clear(&ds->pending_damage);
	gboolean any = FALSE;
	if (damage) {
		DtkRect bounds = { 0, 0, ds->logical_w, ds->logical_h };
		for (guint i = 0; i < damage->n_rects; i++) {
			DtkRect clipped;
			if (dtk_rect_intersect(&damage->rects[i], &bounds, &clipped)) {
				dtk_region_add(&ds->pending_damage, &clipped);
				any = TRUE;
			}
		}
	}
	ds->pending_full = !any;
	ds->present_pending = TRUE;
	if (!surface->mapped || !ds->modeset_done)
		return;
	drm_surface_try_present(ds);
}

static DtkPaintSurface *drm_surface_acquire_direct(GdkSurface *surface, int width,
						   int height, int scale,
						   gboolean *out_preserve_pixels)
{
	if (out_preserve_pixels)
		*out_preserve_pixels = FALSE;
	DrmSurface *ds = drm_surface_from(surface);
	if (!ds || ds->destroying || !ds->dd || ds->dd->closing)
		return NULL;
	DrmDisplay *dd = ds->dd;
	if (!dd->direct_enabled || dd->fd < 0 || !surface->mapped ||
	    !ds->modeset_done)
		return NULL;
	if (scale != 1 || !ds->scale || fabs(ds->scale - 1.0) > 1e-9)
		return NULL;
	if (dd->scanout_format != DTK_DRM_SCANOUT_XRGB8888 ||
	    !DRM_NATIVE_LITTLE_ENDIAN)
		return NULL;
	if (width <= 0 || height <= 0 || width != ds->logical_w ||
	    height != ds->logical_h || width != (int)dd->width ||
	    height != (int)dd->height)
		return NULL;
	if (ds->direct_active)
		return NULL;
	if (ds->flip_pending) {
		drm_wait_for_flip(ds, 50);
		if (ds->flip_pending)
			return NULL;
	}
	if (ds->pending_direct) {
		drm_surface_try_present(ds);
		if (ds->pending_direct)
			return NULL;
	}
	if (ds->present_pending)
		return NULL;
	if (ds->flip_pending)
		return NULL;
	int back = 1 - ds->front;
	if (back < 0 || back > 1)
		return NULL;
	DrmBuffer *buf = &ds->buf[back];
	if (!buf->map || buf->width != (uint32_t)width ||
	    buf->height != (uint32_t)height || buf->pitch < (uint32_t)width * 4u)
		return NULL;
	gboolean preserve = FALSE;
	if (ds->frame_gen > 1 && ds->buf_gen[back] == ds->frame_gen - 1 &&
	    ds->last_scanout_damage.n_rects > 0) {
		drm_sync_scanout_damage(ds, buf);
		preserve = TRUE;
	}
	ds->direct_surface.width = width;
	ds->direct_surface.height = height;
	ds->direct_surface.stride = (int)buf->pitch;
	ds->direct_surface.pixels = buf->map;
	ds->direct_surface.format = DTK_PAINT_ARGB8888;
	ds->direct_buf = back;
	ds->direct_active = TRUE;
	ds->direct_preserve = preserve;
	if (out_preserve_pixels)
		*out_preserve_pixels = preserve;
	return &ds->direct_surface;
}

static gboolean drm_surface_commit_direct(GdkSurface *surface,
					  const DtkRegion *damage)
{
	DrmSurface *ds = drm_surface_from(surface);
	if (!ds || !ds->direct_active || ds->direct_buf < 0 ||
	    ds->direct_buf > 1) {
		if (ds) {
			ds->direct_active = FALSE;
			ds->direct_preserve = FALSE;
			ds->direct_buf = -1;
		}
		return FALSE;
	}
	DrmDisplay *dd = ds->dd;
	int idx = ds->direct_buf;
	ds->direct_active = FALSE;
	ds->direct_preserve = FALSE;
	ds->direct_buf = -1;
	memset(&ds->direct_surface, 0, sizeof(ds->direct_surface));
	if (!dd || dd->fd < 0 || ds->destroying)
		return FALSE;
	DtkRegion scan_damage;
	dtk_region_init(&scan_damage);
	if (damage && damage->n_rects == 0) {
		/* Nothing was rendered (zero visible damage); do not flip a
		 * possibly stale back buffer and force a full sync next time. */
		ds->buf_gen[idx] = 0;
		dtk_region_free(&scan_damage);
		return TRUE;
	}
	gboolean full = !damage;
	if (!full) {
		if (!dtk_drm_map_damage_to_scanout(ds->logical_w, ds->logical_h,
						   (int)dd->width, (int)dd->height,
						   damage, &scan_damage) ||
		    dtk_region_is_empty(&scan_damage)) {
			dtk_region_free(&scan_damage);
			ds->buf_gen[idx] = 0;
			return FALSE;
		}
		if (scan_damage.n_rects == 1 &&
		    scan_damage.rects[0].x == 0 && scan_damage.rects[0].y == 0 &&
		    scan_damage.rects[0].width == (int)dd->width &&
		    scan_damage.rects[0].height == (int)dd->height)
			full = TRUE;
	} else {
		dtk_region_add_xywh(&scan_damage, 0, 0, (int)dd->width,
				    (int)dd->height);
	}
	if (!ds->modeset_done || !surface->mapped) {
		dtk_region_free(&scan_damage);
		ds->buf_gen[idx] = 0;
		return FALSE;
	}
	DTK_PROFILER_SCOPE("GDK", "drm.present_direct", "direct scanout page flip");
	DrmSubmitResult r = drm_submit_buffer(ds, idx, TRUE);
	if (r == DRM_SUBMIT_FAILED) {
		dtk_region_free(&scan_damage);
		ds->buf_gen[idx] = 0;
		return FALSE;
	}
	ds->frame_gen++;
	if (ds->frame_gen == 0)
		ds->frame_gen = 1;
	ds->buf_gen[idx] = ds->frame_gen;
	dtk_region_clear(&ds->last_scanout_damage);
	dtk_region_union(&ds->last_scanout_damage, &scan_damage);
	dtk_region_free(&scan_damage);
	ds->direct_frames++;
	if (full)
		ds->direct_full_frames++;
	else
		ds->direct_partial_frames++;
	return TRUE;
}

static void drm_surface_cancel_direct(GdkSurface *surface)
{
	DrmSurface *ds = drm_surface_from(surface);
	if (!ds)
		return;
	if (ds->direct_buf >= 0 && ds->direct_buf <= 1)
		ds->buf_gen[ds->direct_buf] = 0;
	ds->direct_active = FALSE;
	ds->direct_preserve = FALSE;
	ds->direct_buf = -1;
	memset(&ds->direct_surface, 0, sizeof(ds->direct_surface));
}

static DtkPaintSurface *drm_surface_get_buffer(GdkSurface *surface)
{
	(void)surface;
	return NULL;
}

static int drm_surface_get_scale(GdkSurface *surface)
{
	(void)surface;
	/* DTK's CPU renderer only rasterizes at integer scale 1; output
	 * scaling is applied when the logical render target is presented to
	 * the physical framebuffer.  Keep the integer scale at 1 so GSK sizes
	 * the target to logical pixels.  Use the fractional hook below (and
	 * gdk_surface_get_scale()) for the effective output scale. */
	return 1;
}

static double drm_surface_get_fractional_scale(GdkSurface *surface)
{
	DrmSurface *ds = drm_surface_from(surface);
	if (!ds || !(ds->scale > 0.0) || !isfinite(ds->scale))
		return 1.0;
	return ds->scale;
}

/* ------------------------------------------------------------------ */
/* Input events                                                        */
/* ------------------------------------------------------------------ */

static void drm_emit_event(GdkDisplay *display, GdkEvent *event)
{
	if (!display || !event)
		return;
	dtk_gdk_event_emit(display, event);
	gdk_event_unref(event);
}

static gboolean drm_input_event_cb(gpointer user_data, const DtkDrmEvEvent *ev)
{
	DrmDisplay *dd = user_data;
	if (!dd || dd->closing)
		return FALSE;
	if (!ev)
		return TRUE;
	DrmSurface *ds = dd->surface;
	if (!ds || !ds->surface || ds->surface->destroyed || !ds->surface->mapped)
		return TRUE;
	GdkSurface *surface = ds->surface;
	GdkDisplay *display = dd->display;
	if (!display || display->closed)
		return TRUE;
	double mx = ev->x;
	double my = ev->y;
	int logical_w = ds->logical_w > 0 ? ds->logical_w : surface->width;
	int logical_h = ds->logical_h > 0 ? ds->logical_h : surface->height;
	dtk_drm_map_display_to_logical(ev->x, ev->y, (int)dd->width,
				       (int)dd->height, logical_w, logical_h, &mx,
				       &my);
	switch (ev->kind) {
	case DTK_DRM_EV_MOTION: {
		GdkEvent *event = dtk_gdk_event_new_pointer(
			display, GDK_MOTION_NOTIFY, surface, mx, my, 0,
			(GdkModifierType)ev->state);
		drm_emit_event(display, event);
		return TRUE;
	}
	case DTK_DRM_EV_BUTTON: {
		GdkEventType type = ev->press ? GDK_BUTTON_PRESS : GDK_BUTTON_RELEASE;
		GdkEvent *event = dtk_gdk_event_new_pointer(
			display, type, surface, surface->pointer_x, surface->pointer_y,
			ev->button, (GdkModifierType)ev->state);
		drm_emit_event(display, event);
		return TRUE;
	}
	case DTK_DRM_EV_TOUCH: {
		GdkEventType type;
		switch (ev->touch_phase) {
		case DTK_DRM_TOUCH_BEGIN:
			type = GDK_TOUCH_BEGIN;
			break;
		case DTK_DRM_TOUCH_UPDATE:
			type = GDK_TOUCH_UPDATE;
			break;
		case DTK_DRM_TOUCH_END:
			type = GDK_TOUCH_END;
			break;
		case DTK_DRM_TOUCH_CANCEL:
		default:
			type = GDK_TOUCH_CANCEL;
			break;
		}
		GdkEvent *event = dtk_gdk_event_new_touch(
			display, type, surface, mx, my, (GdkModifierType)ev->state);
		drm_emit_event(display, event);
		return TRUE;
	}
	case DTK_DRM_EV_KEY: {
		GdkEvent *event = dtk_gdk_event_new_key(
			display, ev->press, surface, ev->keyval,
			(GdkModifierType)ev->state);
		drm_emit_event(display, event);
		return TRUE;
	}
	case DTK_DRM_EV_SCROLL: {
		if (ev->dx == 0.0 && ev->dy == 0.0)
			return TRUE;
		GdkEvent *event = dtk_gdk_event_new_pointer(
			display, GDK_SCROLL, surface, surface->pointer_x,
			surface->pointer_y, 0, (GdkModifierType)ev->state);
		if (ev->dy < 0.0)
			event->direction = GDK_SCROLL_UP;
		else if (ev->dy > 0.0)
			event->direction = GDK_SCROLL_DOWN;
		else if (ev->dx < 0.0)
			event->direction = GDK_SCROLL_LEFT;
		else
			event->direction = GDK_SCROLL_RIGHT;
		event->delta_x = ev->dx;
		event->delta_y = ev->dy;
		drm_emit_event(display, event);
		return TRUE;
	}
	case DTK_DRM_EV_NONE:
	default:
		return TRUE;
	}
}

/* ------------------------------------------------------------------ */
/* GSource integration                                                 */
/* ------------------------------------------------------------------ */

typedef struct {
	GSource source;
	DrmDisplay *dd;
	gpointer drm_tag;
	gpointer input_tags[DTK_DRM_MAX_INPUT_DEVICES];
} DrmSource;

static gboolean drm_source_prepare(GSource *source, gint *timeout)
{
	(void)source;
	if (timeout)
		*timeout = -1;
	return FALSE;
}

static gboolean drm_source_check(GSource *source)
{
	DrmSource *src = (DrmSource *)source;
	DrmDisplay *dd = src->dd;
	if (!dd)
		return FALSE;
	if (src->drm_tag) {
		GIOCondition rev = g_source_query_unix_fd(source, src->drm_tag);
		if (rev & (G_IO_IN | G_IO_HUP | G_IO_ERR))
			return TRUE;
	}
	for (guint i = 0; i < DTK_DRM_MAX_INPUT_DEVICES; i++) {
		gpointer tag = src->input_tags[i];
		if (!tag)
			continue;
		GIOCondition rev = g_source_query_unix_fd(source, tag);
		if (rev & (G_IO_IN | G_IO_HUP | G_IO_ERR))
			return TRUE;
	}
	return FALSE;
}

static gboolean drm_source_dispatch(GSource *source, GSourceFunc callback, gpointer user_data)
{
	(void)callback;
	(void)user_data;
	DrmSource *src = (DrmSource *)source;
	DrmDisplay *dd = src->dd;
	if (!dd || dd->closing)
		return G_SOURCE_REMOVE;
	dd->dispatch_depth++;
	gboolean ok = TRUE;
	if (src->drm_tag) {
		GIOCondition rev = g_source_query_unix_fd(source, src->drm_tag);
		if (rev & (G_IO_IN | G_IO_HUP | G_IO_ERR)) {
			if (!drm_read_events(dd))
				ok = FALSE;
		}
	}
	if (ok && !dd->closing) {
		DrmSurface *ds = dd->surface;
		if (ds && ds->present_pending && !ds->flip_pending)
			drm_surface_try_present(ds);
	}
	if (ok && !dd->closing && dd->input) {
		guint n = dtk_drm_input_get_count(dd->input);
		if (n > DTK_DRM_MAX_INPUT_DEVICES)
			n = DTK_DRM_MAX_INPUT_DEVICES;
		for (guint i = 0; i < n; i++) {
			gpointer tag = src->input_tags[i];
			if (!tag)
				continue;
			GIOCondition rev = g_source_query_unix_fd(source, tag);
			if (!(rev & (G_IO_IN | G_IO_HUP | G_IO_ERR)))
				continue;
			int fd = dtk_drm_input_get_fd(dd->input, i);
			if (fd < 0) {
				g_source_remove_unix_fd(source, tag);
				src->input_tags[i] = NULL;
				continue;
			}
			if (!dtk_drm_input_read_fd(dd->input, fd, drm_input_event_cb,
						   dd)) {
				g_source_remove_unix_fd(source, tag);
				src->input_tags[i] = NULL;
			}
			if (dd->closing)
				break;
		}
	}
	gboolean closing = dd->closing;
	dd->dispatch_depth--;
	if (closing) {
		if (dd->dispatch_depth == 0) {
			GSource *s = dd->source;
			dd->source = NULL;
			dd->source_id = 0;
			if (s) {
				g_source_destroy(s);
				g_source_unref(s);
			}
			gboolean free_dd = dd->pending_free;
			if (free_dd) {
				dd->pending_free = FALSE;
				drm_display_destroy(dd);
			}
		}
		return G_SOURCE_REMOVE;
	}
	return ok ? G_SOURCE_CONTINUE : G_SOURCE_REMOVE;
}

static void drm_source_finalize(GSource *source)
{
	(void)source;
}

static GSourceFuncs drm_source_funcs = {
	.prepare = drm_source_prepare,
	.check = drm_source_check,
	.dispatch = drm_source_dispatch,
	.finalize = drm_source_finalize,
};

/* ------------------------------------------------------------------ */
/* Display vtable                                                      */
/* ------------------------------------------------------------------ */

static void drm_display_destroy(DrmDisplay *dd)
{
	if (!dd)
		return;
	if (dd->retry_source_id != 0) {
		g_source_remove(dd->retry_source_id);
		dd->retry_source_id = 0;
	}
	if (dd->source) {
		g_source_destroy(dd->source);
		g_source_unref(dd->source);
		dd->source = NULL;
		dd->source_id = 0;
	}
	if (dd->surface) {
		DrmSurface *ds = dd->surface;
		ds->destroying = TRUE;
		ds->present_pending = FALSE;
		if (ds->flip_pending)
			drm_wait_for_flip(ds, 20);
		if (dd->fd >= 0) {
			if (ds->modeset_done)
				(void)drm_do_disable_crtc(dd);
			ds->modeset_done = FALSE;
			drm_buffer_destroy(&ds->buf[0], dd->fd);
			drm_buffer_destroy(&ds->buf[1], dd->fd);
		}
		dd->surface = NULL;
	}
	if (dd->input) {
		dtk_drm_input_free(dd->input);
		dd->input = NULL;
	}
	if (dd->fd >= 0) {
		if (dd->modeset_changed)
			drm_restore_crtc(dd);
		if (dd->master) {
			(void)drmDropMaster(dd->fd);
			dd->master = FALSE;
		}
		close(dd->fd);
		dd->fd = -1;
	}
	g_free(dd);
}

static gboolean drm_display_open(GdkDisplay *display, const char *display_name,
				 GError **error)
{
	(void)display_name;
	char path[256];
	if (!drm_device_path(path, sizeof(path))) {
		drm_set_error(error, "DRM device path from DTK_DRM_DEVICE is too long");
		return FALSE;
	}
	int fd = open(path, O_RDWR | O_CLOEXEC);
	if (fd < 0) {
		int err = errno;
		if (err == ENOENT)
			drm_set_error(error,
				      "DRM device %s not found (set DTK_DRM_DEVICE to select a card)",
				      path);
		else if (err == EACCES || err == EPERM)
			drm_set_error(error, "DRM device %s: permission denied (%s)", path,
				      strerror(err));
		else
			drm_set_error(error, "cannot open DRM device %s: %s", path,
				      strerror(err));
		return FALSE;
	}
	int flags = fcntl(fd, F_GETFL, 0);
	if (flags >= 0)
		(void)fcntl(fd, F_SETFL, flags | O_NONBLOCK);
	if (!drm_check_kms_device(fd, path, error)) {
		close(fd);
		return FALSE;
	}
	DrmDisplay *dd = g_new0(DrmDisplay, 1);
	dd->display = display;
	dd->fd = fd;
	if (drmSetMaster(fd) < 0) {
		int err = errno;
		if (err == EBUSY)
			drm_set_error(error,
				      "DRM device %s is busy (another DRM master/compositor is active)",
				      path);
		else if (err == EACCES || err == EPERM)
			drm_set_error(error,
				      "DRM device %s: not permitted to become DRM master (%s)",
				      path, strerror(err));
		else
			drm_set_error(error, "DRM device %s: cannot become DRM master: %s",
				      path, strerror(err));
		close(fd);
		dd->fd = -1;
		g_free(dd);
		return FALSE;
	}
	dd->master = TRUE;

	DtkDrmModeRequest mode_request;
	memset(&mode_request, 0, sizeof(mode_request));
	const char *mode_env = getenv("DTK_DRM_MODE");
	gboolean mode_forced = mode_env && *mode_env;
	if (mode_forced && !dtk_drm_parse_mode_spec(mode_env, &mode_request)) {
		drm_set_error(error,
			      "invalid DTK_DRM_MODE '%s' (expected WxH or WxH@Hz)", mode_env);
		goto fail;
	}
	const char *want_conn = getenv("DTK_DRM_CONNECTOR");
	if (want_conn && !*want_conn)
		want_conn = NULL;

	drmModeRes *res = drmModeGetResources(fd);
	if (!res) {
		int err = errno;
		drm_set_error(error, "DRM device %s: cannot query KMS resources: %s", path,
			      strerror(err));
		goto fail;
	}
	if (res->count_crtcs <= 0 || res->count_connectors <= 0 || !res->crtcs ||
	    !res->connectors) {
		drm_set_error(error, "DRM device %s has no CRTCs or connectors", path);
		drmModeFreeResources(res);
		goto fail;
	}
	gboolean found = FALSE;
	char reason[256] = { 0 };
	for (int i = 0; i < res->count_connectors && !found; i++) {
		drmModeConnector *conn = drmModeGetConnector(fd, res->connectors[i]);
		if (!conn)
			continue;
		if (!drm_connector_matches(want_conn, conn)) {
			drmModeFreeConnector(conn);
			continue;
		}
		char cname[64];
		dtk_drm_connector_name(conn->connector_type, conn->connector_type_id,
				       cname, sizeof(cname));
		if (conn->connection != DRM_MODE_CONNECTED) {
			if (want_conn && !reason[0])
				snprintf(reason, sizeof(reason),
					 "connector %s is not connected", cname);
			drmModeFreeConnector(conn);
			continue;
		}
		if (conn->count_modes <= 0 || !conn->modes ||
		    conn->count_modes > DTK_DRM_MAX_MODES) {
			if (want_conn && !reason[0])
				snprintf(reason, sizeof(reason),
					 "connector %s has no usable modes", cname);
			drmModeFreeConnector(conn);
			continue;
		}
		uint32_t crtc_id = drm_select_crtc(fd, res, conn);
		if (crtc_id == 0) {
			if (!reason[0])
				snprintf(reason, sizeof(reason),
					 "no CRTC available for connector %s", cname);
			drmModeFreeConnector(conn);
			continue;
		}
		drmModeCrtc *cur = drmModeGetCrtc(fd, crtc_id);
		gboolean have_current = FALSE;
		drmModeModeInfo current_mode;
		memset(&current_mode, 0, sizeof(current_mode));
		if (cur && cur->mode_valid) {
			have_current = TRUE;
			current_mode = cur->mode;
		}
		guint nmodes = (guint)conn->count_modes;
		DtkDrmModeCandidate *cands = g_new0(DtkDrmModeCandidate, nmodes);
		for (guint k = 0; k < nmodes; k++) {
			const drmModeModeInfo *m = &conn->modes[k];
			cands[k].width = m->hdisplay;
			cands[k].height = m->vdisplay;
			cands[k].refresh = m->vrefresh != 0 ? m->vrefresh :
							     dtk_drm_mode_vrefresh(
								     m->clock, m->htotal,
								     m->vtotal);
			cands[k].preferred = (m->type & DRM_MODE_TYPE_PREFERRED) != 0;
			cands[k].current = have_current &&
					   drm_mode_matches(m, &current_mode);
		}
		int mode_index = dtk_drm_choose_mode(cands, nmodes,
						     mode_forced ? &mode_request : NULL);
		g_free(cands);
		if (mode_index < 0) {
			if (mode_forced && !reason[0]) {
				if (mode_request.refresh > 0)
					snprintf(reason, sizeof(reason),
						 "connector %s has no mode %ux%u@%u", cname,
						 mode_request.width, mode_request.height,
						 mode_request.refresh);
				else
					snprintf(reason, sizeof(reason),
						 "connector %s has no mode %ux%u", cname,
						 mode_request.width, mode_request.height);
			} else if (!reason[0]) {
				snprintf(reason, sizeof(reason),
					 "connector %s has no valid modes", cname);
			}
			if (cur)
				drmModeFreeCrtc(cur);
			drmModeFreeConnector(conn);
			continue;
		}
		drmModeModeInfo chosen = conn->modes[mode_index];
		dd->mode = chosen;
		dd->width = chosen.hdisplay;
		dd->height = chosen.vdisplay;
		dd->connector_id = conn->connector_id;
		dd->crtc_id = crtc_id;
		dtk_drm_connector_name(conn->connector_type, conn->connector_type_id,
				       dd->connector_name, sizeof(dd->connector_name));
		dd->saved_crtc_valid = cur != NULL;
		if (cur) {
			dd->saved_fb_id = cur->buffer_id;
			dd->saved_x = cur->x;
			dd->saved_y = cur->y;
			dd->saved_mode_valid = cur->mode_valid != 0;
			dd->saved_mode = cur->mode;
			drmModeFreeCrtc(cur);
		}
		drmModeFreeConnector(conn);
		found = TRUE;
	}
	drmModeFreeResources(res);
	if (!found) {
		if (reason[0])
			drm_set_error(error, "cannot select DRM connector/mode: %s", reason);
		else if (want_conn)
			drm_set_error(error, "DRM connector '%s' was not found", want_conn);
		else
			drm_set_error(error, "DRM device %s has no connected connector with modes",
				      path);
		goto fail;
	}
	if (dd->width == 0 || dd->height == 0 || dd->width > DTK_DRM_MAX_DIMENSION ||
	    dd->height > DTK_DRM_MAX_DIMENSION) {
		drm_set_error(error, "selected DRM mode has invalid dimensions %ux%u",
			      dd->width, dd->height);
		goto fail;
	}

	double edid_dpi = drm_read_edid_dpi((int)dd->width, (int)dd->height);
	const char *scale_env = getenv("DTK_DRM_SCALE");
	const char *dpi_env = getenv("DTK_DRM_DPI");
	DtkDrmScaleResult scale_result =
		dtk_drm_resolve_scale(edid_dpi, scale_env, dpi_env);
	if (scale_result.scale_env_invalid)
		g_warning("drm: invalid DTK_DRM_SCALE '%s' (expected 0.4..4); ignoring",
			  scale_env ? scale_env : "");
	if (scale_result.dpi_env_invalid)
		g_warning("drm: invalid DTK_DRM_DPI '%s' (expected positive number); ignoring",
			  dpi_env ? dpi_env : "");
	dd->scale = scale_result.scale;
	const char *filter_env = getenv("DTK_DRM_SCALE_FILTER");
	if (!filter_env || !*filter_env) {
		dd->filter = dtk_drm_default_scale_filter(dd->scale);
	} else if (!dtk_drm_parse_scale_filter(filter_env, &dd->filter)) {
		g_warning("drm: invalid DTK_DRM_SCALE_FILTER '%s' (expected nearest or "
			  "bilinear); using nearest",
			  filter_env ? filter_env : "");
		dd->filter = DTK_DRM_SCALE_FILTER_NEAREST;
	}
	dd->scanout_format = DTK_DRM_SCANOUT_XRGB8888;
	const char *format_env = getenv("DTK_DRM_FORMAT");
	if (format_env && *format_env &&
	    !dtk_drm_parse_scanout_format(format_env, &dd->scanout_format)) {
		g_warning("drm: invalid DTK_DRM_FORMAT '%s' (expected xrgb8888 or "
			  "rgb565); using xrgb8888",
			  format_env);
		dd->scanout_format = DTK_DRM_SCANOUT_XRGB8888;
	}
	dd->scanout_bpp = dtk_drm_scanout_bpp(dd->scanout_format);
	const char *direct_env = getenv("DTK_DRM_DIRECT");
	dd->direct_enabled = dd->scanout_format == DTK_DRM_SCANOUT_XRGB8888 &&
			     DRM_NATIVE_LITTLE_ENDIAN &&
			     (!direct_env || strcmp(direct_env, "0") != 0);
	int logical_w = (int)dd->width;
	int logical_h = (int)dd->height;
	dtk_drm_logical_size(dd->width, dd->height, dd->scale, &logical_w, &logical_h);
	g_message("drm: %s %ux%u scale=%.3f (%s) logical=%dx%d filter=%s "
		  "format=%s direct=%s",
		  dd->connector_name, dd->width, dd->height, dd->scale,
		  drm_scale_source_name(scale_result.source), logical_w, logical_h,
		  dd->filter == DTK_DRM_SCALE_FILTER_NEAREST ? "nearest" : "bilinear",
		  dd->scanout_format == DTK_DRM_SCANOUT_RGB565 ? "rgb565" : "xrgb8888",
		  dd->direct_enabled ? "on" : "off");

	dd->input = dtk_drm_input_new((int)dd->width, (int)dd->height);
	DrmSource *src = (DrmSource *)g_source_new(&drm_source_funcs, sizeof(DrmSource));
	src->dd = dd;
	src->drm_tag = g_source_add_unix_fd((GSource *)src, fd,
					    G_IO_IN | G_IO_HUP | G_IO_ERR);
	guint ninput = dtk_drm_input_get_count(dd->input);
	if (ninput > DTK_DRM_MAX_INPUT_DEVICES)
		ninput = DTK_DRM_MAX_INPUT_DEVICES;
	for (guint i = 0; i < ninput; i++) {
		int ifd = dtk_drm_input_get_fd(dd->input, i);
		if (ifd >= 0)
			src->input_tags[i] = g_source_add_unix_fd(
				(GSource *)src, ifd, G_IO_IN | G_IO_HUP | G_IO_ERR);
	}
	dd->source = (GSource *)src;
	dd->source_id = g_source_attach(dd->source, NULL);
	if (dd->source_id == 0) {
		g_source_destroy(dd->source);
		g_source_unref(dd->source);
		dd->source = NULL;
		drm_set_error(error, "cannot attach DRM event source to main context");
		goto fail;
	}
	display->backend_data = dd;
	return TRUE;

fail:
	drm_display_destroy(dd);
	return FALSE;
}

static void drm_display_close(GdkDisplay *display)
{
	DrmDisplay *dd = drm_display_from(display);
	if (!dd)
		return;
	if (dd->dispatch_depth > 0) {
		dd->closing = TRUE;
		dd->pending_free = TRUE;
		display->backend_data = NULL;
		return;
	}
	display->backend_data = NULL;
	drm_display_destroy(dd);
}

static void drm_display_flush(GdkDisplay *display)
{
	DrmDisplay *dd = drm_display_from(display);
	if (!dd || dd->closing)
		return;
	(void)drm_read_events(dd);
	DrmSurface *ds = dd->surface;
	if (ds && ds->present_pending && !ds->flip_pending)
		drm_surface_try_present(ds);
}

static void drm_display_sync(GdkDisplay *display)
{
	DrmDisplay *dd = drm_display_from(display);
	if (!dd || dd->closing)
		return;
	(void)drm_read_events(dd);
	DrmSurface *ds = dd->surface;
	if (ds && ds->flip_pending && dd->fd >= 0) {
		for (int attempt = 0; attempt < 2 && ds->flip_pending && dd->fd >= 0;
		     attempt++) {
			struct pollfd pfd = { .fd = dd->fd, .events = POLLIN };
			int pr = poll(&pfd, 1, 25);
			if (pr > 0) {
				if (!drm_read_events(dd))
					break;
			} else if (pr == 0) {
				break;
			} else if (errno != EINTR) {
				break;
			}
		}
	}
	ds = dd->surface;
	if (ds && ds->present_pending && !ds->flip_pending && !ds->destroying)
		drm_surface_try_present(ds);
}

const DtkGdkBackend dtk_gdk_backend_drm = {
	.name = "drm",
	.probe = drm_probe,
	.display_open = drm_display_open,
	.display_close = drm_display_close,
	.display_flush = drm_display_flush,
	.display_sync = drm_display_sync,
	.surface_create = drm_surface_create,
	.surface_destroy = drm_surface_destroy,
	.surface_show = drm_surface_show,
	.surface_hide = drm_surface_hide,
	.surface_resize = drm_surface_resize,
	.surface_set_title = drm_surface_set_title,
	.surface_present = drm_surface_present,
	.surface_acquire_direct = drm_surface_acquire_direct,
	.surface_commit_direct = drm_surface_commit_direct,
	.surface_cancel_direct = drm_surface_cancel_direct,
	.surface_get_buffer = drm_surface_get_buffer,
	.surface_get_scale = drm_surface_get_scale,
	.surface_get_fractional_scale = drm_surface_get_fractional_scale,
};

void dtk_gdk_drm_get_stats(GdkSurface *surface, DtkDrmStats *stats)
{
	if (stats)
		memset(stats, 0, sizeof(*stats));
	DrmSurface *ds = drm_surface_from(surface);
	if (!ds || !ds->dd)
		return;
	if (stats) {
		stats->width = ds->dd->width;
		stats->height = ds->dd->height;
		stats->logical_width = (guint)ds->logical_w;
		stats->logical_height = (guint)ds->logical_h;
		stats->scale = ds->scale;
		stats->presented = ds->presented;
		stats->flips = ds->flips;
		stats->setcrtc_fallbacks = ds->setcrtc_fallbacks;
		stats->input_devices = dtk_drm_input_get_count(ds->dd->input);
		stats->flip_pending = ds->flip_pending;
		stats->modeset_done = ds->modeset_done;
		stats->scanout_bpp = ds->dd->scanout_bpp;
		stats->rgb565 = ds->dd->scanout_format == DTK_DRM_SCANOUT_RGB565;
		stats->direct_enabled = ds->dd->direct_enabled;
		stats->direct_frames = ds->direct_frames;
		stats->direct_partial_frames = ds->direct_partial_frames;
		stats->direct_full_frames = ds->direct_full_frames;
		stats->scaled_partial_frames = ds->scaled_partial_frames;
		stats->sync_copies = ds->sync_copies;
		stats->sync_pixels = ds->sync_pixels;
	}
}
