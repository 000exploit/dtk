/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK GDK backend vtable and registry (internal).
 *
 * A backend provides a display connection, toplevel surface storage and
 * presentation. The headless backend is built in; Wayland and DRM are
 * registered as unavailable stubs until their modules are linked in (a
 * module overrides a stub by calling dtk_gdk_backend_register() with the
 * same name and a probe() that succeeds).
 *
 * Selection: GDK_BACKEND (or the DTK_GDK_BACKEND override) is an ordered,
 * comma-separated list of backend names ("headless", "wayland", "drm").
 * Each candidate is probed in order; the first usable one wins. When no
 * list is given, the default order tries wayland when WAYLAND_DISPLAY is
 * set and drm when a DRM device node exists, then headless.
 */
#ifndef DTK_GDK_BACKEND_H
#define DTK_GDK_BACKEND_H

#include <gdk/gdk.h>
#include "paint-private.h"

G_BEGIN_DECLS

typedef struct _DtkGdkBackend DtkGdkBackend;

struct _DtkGdkBackend {
	const char *name;

	/* TRUE when this backend can host client-side decorations (actual use
	 * also depends on the decorated property, xdg-decoration negotiation,
	 * window state and the headless DTK_HEADLESS_CSD opt-in). */
	gboolean supports_csd;

	/* Reports whether this backend can be used; sets @error with a
	 * human-readable reason when it returns FALSE. */
	gboolean (*probe)(GError **error);

	gboolean (*display_open)(GdkDisplay *display, const char *display_name, GError **error);
	void (*display_close)(GdkDisplay *display);
	void (*display_flush)(GdkDisplay *display);
	void (*display_sync)(GdkDisplay *display);

	gboolean (*surface_create)(GdkSurface *surface, GError **error);
	void (*surface_destroy)(GdkSurface *surface);
	void (*surface_show)(GdkSurface *surface);
	void (*surface_hide)(GdkSurface *surface);
	gboolean (*surface_resize)(GdkSurface *surface, int width, int height);
	void (*surface_set_title)(GdkSurface *surface, const char *title);
	void (*surface_present)(GdkSurface *surface, const DtkRegion *damage);

	/* Optional interactive toplevel move/resize requests.  Return TRUE when
	 * the request was accepted and queued to the compositor; backends
	 * without interactive move/resize (headless, DRM) leave these NULL. */
	gboolean (*toplevel_begin_move)(GdkSurface *surface, GdkDevice *device,
					int button, double x, double y,
					guint32 timestamp);
	gboolean (*toplevel_begin_resize)(GdkSurface *surface, GdkSurfaceEdge edge,
					  GdkDevice *device, int button, double x,
					  double y, guint32 timestamp);
	/* Optional toplevel state requests (Wayland forwards xdg_toplevel
	 * set_maximized/set_fullscreen/set_minimized). */
	void (*toplevel_set_maximized)(GdkSurface *surface, gboolean maximized);
	void (*toplevel_set_fullscreen)(GdkSurface *surface, gboolean fullscreen);
	gboolean (*toplevel_minimize)(GdkSurface *surface);

	/* Optional direct presentation: acquire a backend-owned target for the
	 * next frame before GtkWindow snapshots/renders, so GSK can render
	 * straight into a wl_shm or DRM buffer instead of an internal target
	 * that must be copied on present.  Returns a borrowed paint surface
	 * matching @width x @height (with @scale) valid until commit/cancel,
	 * resize, hide or destroy, or NULL to fall back to the normal
	 * renderer-owned target + surface_present() path.  When successful,
	 * *out_preserve_pixels reports whether pixels outside the damage
	 * already match the last presented frame (partial damage safe); FALSE
	 * forces a full-frame snapshot/render into the target. */
	DtkPaintSurface *(*surface_acquire_direct)(GdkSurface *surface, int width,
						   int height, int scale,
						   gboolean *out_preserve_pixels);
	/* Commit the frame rendered into the acquired direct target.  @damage
	 * is the effective damage rendered by GSK.  Returns TRUE when the
	 * frame was presented or queued/deferred by the backend, FALSE on
	 * failure (the caller detaches and re-renders/presents via the
	 * fallback path).  Only called after a successful acquire. */
	gboolean (*surface_commit_direct)(GdkSurface *surface, const DtkRegion *damage);
	/* Release an acquired direct frame without presenting it.  Must be
	 * safe to call after a failed commit as well. */
	void (*surface_cancel_direct)(GdkSurface *surface);

	/* Backing buffer for screenshots (front buffer, premultiplied ARGB8888). */
	DtkPaintSurface *(*surface_get_buffer)(GdkSurface *surface);
	int (*surface_get_scale)(GdkSurface *surface);
	/* Optional fractional output scale exposed via gdk_surface_get_scale().
	 * The integer surface_get_scale() remains 1 for backends whose renderer
	 * rasterizes logical pixels at integer scale 1 (e.g. DRM upscales at
	 * presentation). */
	double (*surface_get_fractional_scale)(GdkSurface *surface);
};

/* Look up a registered backend by name (NULL if absent). */
G_GNUC_INTERNAL const DtkGdkBackend *dtk_gdk_backend_lookup(const char *name);

/* Register (or replace, by name) a backend. */
G_GNUC_INTERNAL void dtk_gdk_backend_register(const DtkGdkBackend *backend);

/* Registers built-in headless + wayland/drm stubs if not already present. */
G_GNUC_INTERNAL void dtk_gdk_backends_register_builtin(void);

/* Resolve a backend from @requested_list (or environment/defaults).
 * Returns NULL and sets @error (with per-candidate reasons) on failure. */
G_GNUC_INTERNAL const DtkGdkBackend *dtk_gdk_backend_select(const char *requested_list,
							    GError **error);

/* Test/diagnostic helper: probes a candidate list and returns the chosen
 * backend name (or NULL), with the full log in @log_out. */
G_GNUC_INTERNAL const char *dtk_gdk_backend_select_for_test(const char *requested_list,
							    char **log_out);

G_END_DECLS

#endif /* DTK_GDK_BACKEND_H */
