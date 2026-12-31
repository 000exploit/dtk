/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK DRM/KMS GDK backend internal interfaces and testable helpers.
 *
 * These declarations are internal to libdtk-gdk.  They are exposed in this
 * header so the DRM unit tests can exercise pure mode/framebuffer/evdev
 * helpers without touching real hardware.
 */
#ifndef DTK_DRM_PRIVATE_H
#define DTK_DRM_PRIVATE_H

#include <gdk/gdk.h>
#include "paint-private.h"
#include <linux/input.h>
#include <stddef.h>
#include <stdint.h>

G_BEGIN_DECLS

#define DTK_DRM_MAX_DIMENSION 16384u
#define DTK_DRM_MAX_INPUT_DEVICES 16u
#define DTK_DRM_EVDEV_MAX_PENDING 32u
#define DTK_DRM_EVDEV_MAX_OUT 64u
#define DTK_DRM_MAX_TOUCH_SLOTS 10u

typedef struct {
	uint32_t width;
	uint32_t height;
	uint32_t refresh; /* Hz; 0 means unknown or "any" in a request */
	gboolean preferred;
	gboolean current;
} DtkDrmModeCandidate;

typedef struct {
	uint32_t width;
	uint32_t height;
	uint32_t refresh; /* Hz; 0 means any refresh rate */
} DtkDrmModeRequest;

G_GNUC_INTERNAL gboolean dtk_drm_parse_mode_spec(const char *spec, DtkDrmModeRequest *out);
G_GNUC_INTERNAL int dtk_drm_choose_mode(const DtkDrmModeCandidate *modes, guint n_modes,
					const DtkDrmModeRequest *request);
G_GNUC_INTERNAL uint32_t dtk_drm_mode_vrefresh(uint32_t clock_khz, uint32_t htotal,
					       uint32_t vtotal);
G_GNUC_INTERNAL gboolean dtk_drm_validate_fb_geometry(uint32_t width, uint32_t height,
						      uint32_t pitch, uint64_t size,
						      uint32_t bpp);
typedef enum {
	DTK_DRM_SCALE_SOURCE_DEFAULT = 0,
	DTK_DRM_SCALE_SOURCE_ENV_SCALE,
	DTK_DRM_SCALE_SOURCE_ENV_DPI,
	DTK_DRM_SCALE_SOURCE_EDID,
} DtkDrmScaleSource;

typedef struct {
	double scale;
	DtkDrmScaleSource source;
	gboolean scale_env_invalid;
	gboolean dpi_env_invalid;
} DtkDrmScaleResult;

typedef enum {
	DTK_DRM_SCALE_FILTER_NEAREST = 0,
	DTK_DRM_SCALE_FILTER_BILINEAR,
} DtkDrmScaleFilter;

G_GNUC_INTERNAL double dtk_drm_dpi_from_edid(const guint8 *buf, size_t len,
					     int width, int height);
G_GNUC_INTERNAL DtkDrmScaleResult dtk_drm_resolve_scale(double edid_dpi,
							const char *scale_env,
							const char *dpi_env);
G_GNUC_INTERNAL void dtk_drm_logical_size(uint32_t display_w, uint32_t display_h,
					  double scale, int *out_w, int *out_h);
G_GNUC_INTERNAL gboolean dtk_drm_parse_scale_filter(const char *spec,
						    DtkDrmScaleFilter *out);
G_GNUC_INTERNAL DtkDrmScaleFilter dtk_drm_default_scale_filter(double scale);
typedef enum {
	DTK_DRM_SCANOUT_XRGB8888 = 0,
	DTK_DRM_SCANOUT_RGB565,
} DtkDrmScanoutFormat;

G_GNUC_INTERNAL gboolean dtk_drm_parse_scanout_format(const char *spec,
						      DtkDrmScanoutFormat *out);
G_GNUC_INTERNAL uint32_t dtk_drm_scanout_bpp(DtkDrmScanoutFormat format);
G_GNUC_INTERNAL guint16 dtk_drm_rgb565_from_argb(guint32 argb);

G_GNUC_INTERNAL gboolean dtk_drm_blit_surface(guint8 *dst, uint32_t dst_w, uint32_t dst_h,
					      uint32_t dst_pitch, uint64_t dst_size,
					      const DtkPaintSurface *src);
G_GNUC_INTERNAL gboolean dtk_drm_blit_surface_filtered_fmt(
	guint8 *dst, uint32_t dst_w, uint32_t dst_h, uint32_t dst_pitch, uint64_t dst_size,
	const DtkPaintSurface *src, DtkDrmScaleFilter filter,
	DtkDrmScanoutFormat dst_format);
G_GNUC_INTERNAL gboolean dtk_drm_map_damage_to_scanout(
	int src_w, int src_h, int dst_w, int dst_h, const DtkRegion *damage,
	DtkRegion *out_region);
G_GNUC_INTERNAL gboolean dtk_drm_blit_surface_damage_filtered(
	guint8 *dst, uint32_t dst_w, uint32_t dst_h, uint32_t dst_pitch, uint64_t dst_size,
	const DtkPaintSurface *src, DtkDrmScaleFilter filter,
	DtkDrmScanoutFormat dst_format, const DtkRegion *damage);
G_GNUC_INTERNAL void dtk_drm_copy_scanout_region(
	guint8 *dst, uint32_t dst_pitch, const guint8 *src, uint32_t src_pitch,
	uint32_t width, uint32_t height, uint32_t bpp, const DtkRect *rect);
G_GNUC_INTERNAL gboolean dtk_drm_blit_surface_filtered(guint8 *dst, uint32_t dst_w,
						       uint32_t dst_h, uint32_t dst_pitch,
						       uint64_t dst_size,
						       const DtkPaintSurface *src,
						       DtkDrmScaleFilter filter);
G_GNUC_INTERNAL gboolean dtk_drm_blit_surface_filtered_scalar(guint8 *dst, uint32_t dst_w,
							      uint32_t dst_h,
							      uint32_t dst_pitch,
							      uint64_t dst_size,
							      const DtkPaintSurface *src,
							      DtkDrmScaleFilter filter);
G_GNUC_INTERNAL gboolean dtk_drm_fit_rect(int src_w, int src_h, int dst_w, int dst_h,
					  int *out_x, int *out_y, int *out_w, int *out_h);
G_GNUC_INTERNAL void dtk_drm_map_display_to_logical(double x, double y, int display_w,
						    int display_h, int logical_w,
						    int logical_h, double *out_x,
						    double *out_y);
G_GNUC_INTERNAL void dtk_drm_connector_name(uint32_t connector_type,
					    uint32_t connector_type_id, char *buf,
					    size_t buflen);

G_GNUC_INTERNAL guint dtk_drm_evdev_key_to_keysym(guint keycode, gboolean shift,
						  gboolean caps_lock);
G_GNUC_INTERNAL int dtk_drm_evdev_scale_abs(int raw, int min, int max, int size);

typedef enum {
	DTK_DRM_EV_NONE = 0,
	DTK_DRM_EV_MOTION,
	DTK_DRM_EV_BUTTON,
	DTK_DRM_EV_TOUCH,
	DTK_DRM_EV_KEY,
	DTK_DRM_EV_SCROLL,
} DtkDrmEvKind;

typedef enum {
	DTK_DRM_TOUCH_BEGIN,
	DTK_DRM_TOUCH_UPDATE,
	DTK_DRM_TOUCH_END,
	DTK_DRM_TOUCH_CANCEL,
} DtkDrmTouchPhase;

typedef struct {
	DtkDrmEvKind kind;
	double x;
	double y;
	guint button;
	gboolean press;
	guint keyval;
	guint state;
	DtkDrmTouchPhase touch_phase;
	double dx;
	double dy;
} DtkDrmEvEvent;

typedef struct {
	gboolean has_abs;
	gboolean has_mt;
	gboolean mt_seen_tracking;
	int mt_slot;
	gboolean mt_active[DTK_DRM_MAX_TOUCH_SLOTS];
	int mt_raw_x[DTK_DRM_MAX_TOUCH_SLOTS];
	int mt_raw_y[DTK_DRM_MAX_TOUCH_SLOTS];
	int abs_x_code;
	int abs_y_code;
	int abs_xmin;
	int abs_xmax;
	int abs_ymin;
	int abs_ymax;
	int width;
	int height;
	gboolean has_rel;
	double rel_x;
	double rel_y;
	int rel_dx;
	int rel_dy;
	int wheel;
	int hwheel;
	gboolean down;
	gboolean was_down;
	int abs_raw_x;
	int abs_raw_y;
	gboolean have_pos;
	double last_x;
	double last_y;
	gboolean has_keyboard;
	gboolean shift;
	gboolean ctrl;
	gboolean alt;
	gboolean super;
	gboolean capslock;
	guint buttons_mask;
	DtkDrmEvEvent pending[DTK_DRM_EVDEV_MAX_PENDING];
	guint n_pending;
} DtkDrmEvdevParser;

G_GNUC_INTERNAL void dtk_drm_evdev_parser_init(DtkDrmEvdevParser *parser, int width,
					       int height);
G_GNUC_INTERNAL guint dtk_drm_evdev_parser_feed(DtkDrmEvdevParser *parser,
						const struct input_event *event,
						DtkDrmEvEvent *out, guint max_out);

typedef gboolean (*DtkDrmInputEventFunc)(gpointer user_data, const DtkDrmEvEvent *event);
typedef struct _DtkDrmInput DtkDrmInput;

G_GNUC_INTERNAL DtkDrmInput *dtk_drm_input_new(int width, int height);
G_GNUC_INTERNAL void dtk_drm_input_free(DtkDrmInput *input);
G_GNUC_INTERNAL guint dtk_drm_input_get_count(const DtkDrmInput *input);
G_GNUC_INTERNAL int dtk_drm_input_get_fd(const DtkDrmInput *input, guint index);
G_GNUC_INTERNAL gboolean dtk_drm_input_read_fd(DtkDrmInput *input, int fd,
					       DtkDrmInputEventFunc func,
					       gpointer user_data);

typedef struct {
	guint width;
	guint height;
	guint logical_width;
	guint logical_height;
	double scale;
	guint presented;
	guint flips;
	guint setcrtc_fallbacks;
	guint input_devices;
	gboolean flip_pending;
	gboolean modeset_done;
	uint32_t scanout_bpp;
	gboolean rgb565;
	gboolean direct_enabled;
	guint direct_frames;
	guint direct_partial_frames;
	guint direct_full_frames;
	guint scaled_partial_frames;
	guint sync_copies;
	guint64 sync_pixels;
} DtkDrmStats;

G_GNUC_INTERNAL void dtk_gdk_drm_get_stats(GdkSurface *surface, DtkDrmStats *stats);

G_END_DECLS

#endif /* DTK_DRM_PRIVATE_H */
