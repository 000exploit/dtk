/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK internal renderer/presentation abstraction.
 *
 * DtkRendererSession separates UI/render-node state from the disposable
 * presentation backend.  A GPU backend (Vulkan in the future) and a CPU
 * backend are driven through the same vtable.  The session owns the fallback
 * policy: transient swapchain results recreate presentation resources, while
 * a fatal GPU failure falls back to CPU for the current full frame and allows
 * exactly one quick recovery attempt; a second fatal failure permanently
 * disables the GPU for the process lifetime and logs a single warning.
 *
 * This is an internal API (not installed, not in gsk.h): widgets and render
 * nodes stay unchanged and source compatibility is unaffected.
 */
#ifndef DTK_RENDERER_H
#define DTK_RENDERER_H

#include <gsk/gsk.h>
#include "paint-private.h"

G_BEGIN_DECLS

typedef struct _DtkRendererBackend DtkRendererBackend;
typedef struct _DtkRendererBackendClass DtkRendererBackendClass;
typedef struct _DtkRendererSession DtkRendererSession;

typedef enum _DtkRendererBackendKind {
	DTK_RENDERER_BACKEND_KIND_CPU = 0,
	DTK_RENDERER_BACKEND_KIND_GPU = 1,
} DtkRendererBackendKind;

typedef enum _DtkRendererState {
	DTK_RENDERER_STATE_IDLE = 0,
	DTK_RENDERER_STATE_GPU_ACTIVE,
	DTK_RENDERER_STATE_GPU_RECOVERING,
	DTK_RENDERER_STATE_CPU_FALLBACK,
	DTK_RENDERER_STATE_GPU_DISABLED,
	DTK_RENDERER_STATE_DISCONNECTED,
	DTK_RENDERER_STATE_RECONNECTING,
} DtkRendererState;

/* VkResult-like result domain used by every backend vfunc.  The values are
 * intentionally backend-neutral; the future Vulkan adapter maps
 * VK_ERROR_OUT_OF_DATE_KHR/VK_SUBOPTIMAL_KHR/VK_ERROR_SURFACE_LOST_KHR and
 * VK_ERROR_DEVICE_LOST onto these results. */
typedef enum _DtkRendererResult {
	DTK_RENDERER_RESULT_OK = 0,
	DTK_RENDERER_RESULT_OUT_OF_DATE,
	DTK_RENDERER_RESULT_SUBOPTIMAL,
	DTK_RENDERER_RESULT_SURFACE_LOST,
	DTK_RENDERER_RESULT_DEVICE_LOST,
	DTK_RENDERER_RESULT_INIT_FAILED,
	DTK_RENDERER_RESULT_PRESENT_FAILED,
} DtkRendererResult;

/* Opaque, borrowed handles to the compositor connection and window surface.
 * They are deliberately generic: a Wayland backend stores wl_display/wl_surface
 * pointers, DRM stores card/CRTC tokens, headless stores GdkSurface pointers.
 * @serial changes whenever the compositor recreates the native objects. */
typedef struct _DtkRendererSurfaceInfo {
	gpointer display;
	gpointer surface;
	guint64 serial;
} DtkRendererSurfaceInfo;

typedef struct _DtkRendererFrame {
	guint64 generation; /* frame serial; stale completions are rejected */
	guint64 epoch;      /* session/backend/connection epoch */
	int width;
	int height;
	int scale;
	gpointer display;
	gpointer surface;
	guint64 surface_serial;
	const DtkRegion *damage; /* NULL when full_frame is TRUE */
	gboolean full_frame;
} DtkRendererFrame;

typedef struct _DtkRendererStats {
	guint64 frames_presented;
	guint64 gpu_frames;
	guint64 cpu_frames;
	guint64 full_frames;
	guint64 transient_retries;
	guint64 fatal_failures;
	guint64 recovery_attempts;
	guint64 stale_callbacks_ignored;
	guint64 connection_losses;
	guint64 connection_restores;
	gboolean warning_logged;
} DtkRendererStats;

struct _DtkRendererBackend {
	const DtkRendererBackendClass *klass;
	gpointer user_data;
};

/*
 * Backend ownership rules:
 * - The session owns both backend instances (calls destroy on free).
 * - init() activates a backend for @width/@height/@scale and @surface.  It may
 *   be called again after deactivate()/connection_lost().
 * - deactivate() releases the backend's runtime resources (full-frame
 *   buffers, swapchain, presentation objects) while retaining persistent
 *   CPU-side caches in the backend instance.
 * - device_lost() releases device/swapchain resources after a fatal GPU
 *   failure but MUST keep retained CPU-side caches (textures, pipeline cache
 *   concept) allocated so a later recover() can reuse them.
 * - begin_frame() acquires frame-owned buffer/surface resources; present()
 *   consumes them on OK.  If begin_frame() succeeds and render()/present()
 *   returns a non-OK result, the session calls cancel_frame() exactly once.
 * - connection_lost()/connection_restored() only manage disposable
 *   presentation/connection objects; the widget tree and render nodes are
 *   never touched by the session.
 */
struct _DtkRendererBackendClass {
	const char *name;
	DtkRendererBackendKind kind;

	DtkRendererResult (*init)(DtkRendererBackend *backend, DtkRendererSession *session,
				  int width, int height, int scale,
				  const DtkRendererSurfaceInfo *surface, GError **error);
	void (*deactivate)(DtkRendererBackend *backend, DtkRendererSession *session);
	void (*destroy)(DtkRendererBackend *backend);
	DtkRendererResult (*configure)(DtkRendererBackend *backend,
				       DtkRendererSession *session, int width, int height,
				       int scale, GError **error);
	DtkRendererResult (*begin_frame)(DtkRendererBackend *backend,
					 DtkRendererSession *session,
					 const DtkRendererFrame *frame, GError **error);
	DtkRendererResult (*render)(DtkRendererBackend *backend, DtkRendererSession *session,
				    GskRenderNode *root, const DtkRendererFrame *frame,
				    GError **error);
	DtkRendererResult (*present)(DtkRendererBackend *backend, DtkRendererSession *session,
				     const DtkRendererFrame *frame, GError **error);
	void (*cancel_frame)(DtkRendererBackend *backend, DtkRendererSession *session,
			     const DtkRendererFrame *frame);
	void (*device_lost)(DtkRendererBackend *backend, DtkRendererSession *session);
	DtkRendererResult (*recover)(DtkRendererBackend *backend, DtkRendererSession *session,
				     int width, int height, int scale,
				     const DtkRendererSurfaceInfo *surface, GError **error);
	DtkRendererResult (*suspend)(DtkRendererBackend *backend, DtkRendererSession *session);
	DtkRendererResult (*resume)(DtkRendererBackend *backend, DtkRendererSession *session,
				    const DtkRendererSurfaceInfo *surface, GError **error);
	void (*connection_lost)(DtkRendererBackend *backend, DtkRendererSession *session);
	DtkRendererResult (*connection_restored)(DtkRendererBackend *backend,
						 DtkRendererSession *session,
						 const DtkRendererSurfaceInfo *surface,
						 GError **error);
};

/* Optional callback used to schedule a redraw (e.g. gdk_surface_queue_render)
 * after fallback/retry/connection restoration.  It must not render
 * synchronously from inside the callback. */
typedef void (*DtkRendererRequestRedrawFunc)(gpointer user_data);

/* Result helpers. */
const char *dtk_renderer_result_to_string(DtkRendererResult result);
gboolean dtk_renderer_result_is_transient(DtkRendererResult result);
gboolean dtk_renderer_result_is_fatal(DtkRendererResult result);
const char *dtk_renderer_state_to_string(DtkRendererState state);
const char *dtk_renderer_backend_kind_to_string(DtkRendererBackendKind kind);

/* Session lifecycle.  @gpu may be NULL (CPU-only session); @cpu is required.
 * Backend ownership is transferred to the session. */
DtkRendererSession *dtk_renderer_session_new(DtkRendererBackend *gpu,
					      DtkRendererBackend *cpu, int width,
					      int height, int scale,
					      DtkRendererRequestRedrawFunc redraw_func,
					      gpointer redraw_data);
void dtk_renderer_session_free(DtkRendererSession *session);
gboolean dtk_renderer_session_start(DtkRendererSession *session,
				    const DtkRendererSurfaceInfo *surface,
				    GError **error);
gboolean dtk_renderer_session_configure(DtkRendererSession *session, int width,
					int height, int scale, GError **error);

/* Render/present one frame.  On a first fatal GPU failure the same root is
 * rendered as a full CPU fallback frame before this call returns.  The next
 * render (or an explicit try_recover()) performs the single quick GPU recovery
 * attempt.  Returns FALSE only when no fallback can present the frame. */
gboolean dtk_renderer_session_render(DtkRendererSession *session, GskRenderNode *root,
				     const DtkRegion *damage, GError **error);
gboolean dtk_renderer_session_try_recover(DtkRendererSession *session, GError **error);

/* Compositor connection lifecycle.  Presentation resources are disposable;
 * restoration forces a full-frame redraw and never counts as a GPU failure.
 * @surface may be NULL to keep the previous borrowed handles. */
void dtk_renderer_session_connection_lost(DtkRendererSession *session);
gboolean dtk_renderer_session_connection_restored(DtkRendererSession *session,
						  const DtkRendererSurfaceInfo *surface,
						  GError **error);

/* Deferred/async completion hook (e.g. fence or present-queue callback).
 * Completions carrying an old generation/epoch are ignored. */
void dtk_renderer_session_frame_complete(DtkRendererSession *session,
					 guint64 generation, DtkRendererResult result,
					 const char *message);
void dtk_renderer_session_request_full_redraw(DtkRendererSession *session);

DtkRendererState dtk_renderer_session_get_state(const DtkRendererSession *session);
DtkRendererBackendKind dtk_renderer_session_get_active_kind(const DtkRendererSession *session);
guint64 dtk_renderer_session_get_generation(const DtkRendererSession *session);
guint64 dtk_renderer_session_get_epoch(const DtkRendererSession *session);
gboolean dtk_renderer_session_needs_full_redraw(const DtkRendererSession *session);
gboolean dtk_renderer_session_has_content(const DtkRendererSession *session);
/* Drop current content and require a full repaint on the next frame without
 * invoking the redraw callback (used when a window surface is hidden/unmapped
 * and on lifecycle cleanup). */
void dtk_renderer_session_discard_frame(DtkRendererSession *session);
void dtk_renderer_session_get_stats(const DtkRendererSession *session,
				    DtkRendererStats *out_stats);

/* --- CPU backend adapter ------------------------------------------------ */

/* Hooks wrap the existing DTK target/present implementation.  @present is
 * called after the CPU target has been updated; DRM/Wayland pass a hook that
 * commits the direct buffer or calls surface_present(), headless passes a
 * copy-to-front-buffer hook.  @connection_lost/@connection_restored let the
 * caller release/recreate wl_shm/DRM presentation objects. */
typedef struct _DtkRendererCpuHooks {
	gboolean (*present)(gpointer user_data, DtkPaintSurface *target,
			    const DtkRegion *damage, gboolean full_frame,
			    GError **error);
	void (*connection_lost)(gpointer user_data);
	gboolean (*connection_restored)(gpointer user_data, int width, int height,
					int scale, GError **error);
	/* Optional external-target integration (GtkWindow/GSK path).  When
	 * @render_frame is non-NULL the CPU adapter does not allocate, clear or
	 * rasterize its own target: the caller keeps ownership of the existing
	 * GskRenderer target/direct target and renders through @render_frame, and
	 * presents through @present_frame.  This preserves the existing direct
	 * acquire/commit fast path and renderer-owned target without duplicating
	 * surfaces or rendering frames twice. */
	gboolean (*render_frame)(gpointer user_data, GskRenderNode *root,
				 const DtkRegion *damage, gboolean full_frame,
				 GError **error);
	gboolean (*present_frame)(gpointer user_data, const DtkRegion *damage,
				  gboolean full_frame, GError **error);
} DtkRendererCpuHooks;

DtkRendererBackend *dtk_renderer_cpu_backend_new(const DtkRendererCpuHooks *hooks,
						  gpointer user_data,
						  GDestroyNotify user_data_destroy);

G_END_DECLS

#endif /* DTK_RENDERER_H */
