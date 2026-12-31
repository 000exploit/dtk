/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK internal renderer/presentation abstraction.
 *
 * Implements the backend-neutral session state machine, GPU fallback/recovery
 * policy, compositor connection restart handling, generation/epoch tracking
 * for stale callbacks and the CPU backend adapter around DtkPaintSurface.
 * No Vulkan headers or runtime dependency are required.
 */
#include "dtk-renderer.h"
#include "gsk-private.h"

#include <string.h>

struct _DtkRendererSession {
	DtkRendererBackend *gpu; /* owned, may be NULL */
	DtkRendererBackend *cpu; /* owned, always present */
	DtkRendererBackend *active;
	DtkRendererBackendKind active_kind;

	DtkRendererState state;
	DtkRendererState pre_disconnect_state;
	DtkRendererSurfaceInfo surface;

	int width;
	int height;
	int scale;

	gboolean gpu_initialized;
	gboolean cpu_initialized; /* logical activation, survives disconnect */
	gboolean has_content;
	gboolean needs_full_redraw;
	gboolean retry_pending;
	gboolean warning_logged;
	gboolean started;

	guint64 epoch;
	guint64 frame_generation;
	guint64 last_accepted_generation;
	guint64 last_accepted_epoch;

	DtkRegion frame_damage;
	DtkRendererStats stats;

	DtkRendererRequestRedrawFunc redraw_func;
	gpointer redraw_data;
};

static const char *result_name(DtkRendererResult result)
{
	switch (result) {
	case DTK_RENDERER_RESULT_OK:
		return "OK";
	case DTK_RENDERER_RESULT_OUT_OF_DATE:
		return "OUT_OF_DATE";
	case DTK_RENDERER_RESULT_SUBOPTIMAL:
		return "SUBOPTIMAL";
	case DTK_RENDERER_RESULT_SURFACE_LOST:
		return "SURFACE_LOST";
	case DTK_RENDERER_RESULT_DEVICE_LOST:
		return "DEVICE_LOST";
	case DTK_RENDERER_RESULT_INIT_FAILED:
		return "INIT_FAILED";
	case DTK_RENDERER_RESULT_PRESENT_FAILED:
		return "PRESENT_FAILED";
	}
	return "UNKNOWN";
}

const char *dtk_renderer_result_to_string(DtkRendererResult result)
{
	return result_name(result);
}

gboolean dtk_renderer_result_is_transient(DtkRendererResult result)
{
	return result == DTK_RENDERER_RESULT_OUT_OF_DATE ||
	       result == DTK_RENDERER_RESULT_SUBOPTIMAL ||
	       result == DTK_RENDERER_RESULT_SURFACE_LOST;
}

gboolean dtk_renderer_result_is_fatal(DtkRendererResult result)
{
	return result == DTK_RENDERER_RESULT_DEVICE_LOST ||
	       result == DTK_RENDERER_RESULT_INIT_FAILED ||
	       result == DTK_RENDERER_RESULT_PRESENT_FAILED;
}

const char *dtk_renderer_state_to_string(DtkRendererState state)
{
	switch (state) {
	case DTK_RENDERER_STATE_IDLE:
		return "IDLE";
	case DTK_RENDERER_STATE_GPU_ACTIVE:
		return "GPU_ACTIVE";
	case DTK_RENDERER_STATE_GPU_RECOVERING:
		return "GPU_RECOVERING";
	case DTK_RENDERER_STATE_CPU_FALLBACK:
		return "CPU_FALLBACK";
	case DTK_RENDERER_STATE_GPU_DISABLED:
		return "GPU_DISABLED";
	case DTK_RENDERER_STATE_DISCONNECTED:
		return "DISCONNECTED";
	case DTK_RENDERER_STATE_RECONNECTING:
		return "RECONNECTING";
	}
	return "UNKNOWN";
}

const char *dtk_renderer_backend_kind_to_string(DtkRendererBackendKind kind)
{
	switch (kind) {
	case DTK_RENDERER_BACKEND_KIND_CPU:
		return "CPU";
	case DTK_RENDERER_BACKEND_KIND_GPU:
		return "GPU";
	}
	return "UNKNOWN";
}

static void session_request_redraw(DtkRendererSession *session)
{
	if (session->redraw_func)
		session->redraw_func(session->redraw_data);
}

static void backend_call_deactivate(DtkRendererBackend *backend,
				    DtkRendererSession *session)
{
	if (backend && backend->klass && backend->klass->deactivate)
		backend->klass->deactivate(backend, session);
}

static void backend_call_destroy(DtkRendererBackend *backend)
{
	if (backend && backend->klass && backend->klass->destroy)
		backend->klass->destroy(backend);
}

static gboolean session_ensure_cpu(DtkRendererSession *session, GError **error)
{
	if (session->cpu_initialized)
		return TRUE;
	DtkRendererResult result = DTK_RENDERER_RESULT_INIT_FAILED;
	if (session->cpu->klass->init) {
		result = session->cpu->klass->init(session->cpu, session,
						   session->width, session->height,
						   session->scale, &session->surface,
						   error);
	} else {
		result = DTK_RENDERER_RESULT_OK;
	}
	if (result != DTK_RENDERER_RESULT_OK) {
		if (error && *error == NULL) {
			g_set_error(error, G_FILE_ERROR, G_FILE_ERROR_FAILED,
				    "CPU renderer backend init failed (%s)",
				    result_name(result));
		}
		return FALSE;
	}
	session->cpu_initialized = TRUE;
	return TRUE;
}

static void session_record_gpu_failure(DtkRendererSession *session,
				       DtkRendererResult result, const char *message)
{
	session->stats.fatal_failures++;
	session->epoch++;
	session->last_accepted_generation = 0;
	session->last_accepted_epoch = 0;
	session->has_content = FALSE;
	session->needs_full_redraw = TRUE;

	if (session->gpu && session->gpu->klass->device_lost)
		session->gpu->klass->device_lost(session->gpu, session);
	session->gpu_initialized = FALSE;

	if (session->stats.fatal_failures == 1) {
		session->state = DTK_RENDERER_STATE_GPU_RECOVERING;
		session->retry_pending = TRUE;
	} else {
		session->state = DTK_RENDERER_STATE_GPU_DISABLED;
		session->retry_pending = FALSE;
		if (!session->warning_logged) {
			g_warning("GPU renderer disabled after repeated failure "
				  "(%s%s%s); continuing on CPU fallback",
				  result_name(result), message ? ": " : "",
				  message ? message : "");
			session->warning_logged = TRUE;
			session->stats.warning_logged = TRUE;
		}
	}
	/* CPU owes the next frame in full; the current failing frame is handled
	 * by the caller, which calls session_ensure_cpu() and renders it. */
	session->active = session->cpu;
	session->active_kind = DTK_RENDERER_BACKEND_KIND_CPU;
	session_request_redraw(session);
}

static DtkRendererResult dispatch_frame(DtkRendererSession *session,
					DtkRendererBackend *backend,
					GskRenderNode *root,
					const DtkRegion *damage,
					gboolean force_full, GError **error)
{
	const DtkRendererBackendClass *klass = backend->klass;
	gboolean full = force_full || !session->has_content || !damage ||
			dtk_region_is_empty(damage);

	session->frame_generation++;
	DtkRendererFrame frame = {
		.generation = session->frame_generation,
		.epoch = session->epoch,
		.width = session->width,
		.height = session->height,
		.scale = session->scale,
		.display = session->surface.display,
		.surface = session->surface.surface,
		.surface_serial = session->surface.serial,
		.damage = NULL,
		.full_frame = full,
	};
	if (!full) {
		dtk_region_clear(&session->frame_damage);
		for (guint i = 0; i < damage->n_rects; i++)
			dtk_region_add(&session->frame_damage, &damage->rects[i]);
		frame.damage = &session->frame_damage;
	}

	gboolean acquired = FALSE;
	DtkRendererResult result = DTK_RENDERER_RESULT_OK;
	if (klass->begin_frame) {
		result = klass->begin_frame(backend, session, &frame, error);
		if (result != DTK_RENDERER_RESULT_OK)
			return result;
		acquired = TRUE;
	}
	if (klass->render) {
		result = klass->render(backend, session, root, &frame, error);
		if (result != DTK_RENDERER_RESULT_OK) {
			if (acquired && klass->cancel_frame)
				klass->cancel_frame(backend, session, &frame);
			return result;
		}
	}
	if (klass->present) {
		result = klass->present(backend, session, &frame, error);
		if (result != DTK_RENDERER_RESULT_OK) {
			if (acquired && klass->cancel_frame)
				klass->cancel_frame(backend, session, &frame);
			return result;
		}
	}

	session->last_accepted_generation = frame.generation;
	session->last_accepted_epoch = frame.epoch;
	session->stats.frames_presented++;
	if (full)
		session->stats.full_frames++;
	if (backend->klass->kind == DTK_RENDERER_BACKEND_KIND_GPU)
		session->stats.gpu_frames++;
	else
		session->stats.cpu_frames++;
	/* A present hook may synchronously observe a compositor connection loss
	 * (e.g. a failed Wayland flush), which moves the session to DISCONNECTED
	 * while dispatch_frame is still on the stack.  Do not mark content live
	 * or clear the forced full redraw in that case. */
	if (session->state == DTK_RENDERER_STATE_DISCONNECTED) {
		session->has_content = FALSE;
		session->needs_full_redraw = TRUE;
	} else {
		session->has_content = TRUE;
		if (full)
			session->needs_full_redraw = FALSE;
	}
	return DTK_RENDERER_RESULT_OK;
}

static DtkRendererResult gpu_recreate_swapchain(DtkRendererSession *session,
						GError **error)
{
	session->stats.transient_retries++;
	session->epoch++;
	session->has_content = FALSE;
	session->needs_full_redraw = TRUE;
	if (session->gpu->klass->configure) {
		return session->gpu->klass->configure(session->gpu, session,
						     session->width, session->height,
						     session->scale, error);
	}
	return DTK_RENDERER_RESULT_OK;
}

static gboolean cpu_render_frame(DtkRendererSession *session, GskRenderNode *root,
				 const DtkRegion *damage, gboolean force_full,
				 GError **error)
{
	if (!session_ensure_cpu(session, error))
		return FALSE;
	session->active = session->cpu;
	session->active_kind = DTK_RENDERER_BACKEND_KIND_CPU;
	DtkRendererResult result = dispatch_frame(session, session->cpu, root,
						  force_full ? NULL : damage,
						  force_full, error);
	if (result != DTK_RENDERER_RESULT_OK) {
		if (error && *error == NULL)
			g_set_error(error, G_FILE_ERROR, G_FILE_ERROR_FAILED,
				    "CPU renderer failed to present fallback frame (%s)",
				    result_name(result));
		return FALSE;
	}
	return TRUE;
}

/* Run one GPU frame, handling transient swapchain errors with a single
 * recreate + full retry, and fatal errors through the fallback policy.
 * Returns TRUE when the frame was presented on the GPU.  On a fatal failure
 * FALSE is returned with *fatal_result/@fatal_message set; the caller then
 * renders the CPU fallback full frame. */
static gboolean gpu_render_frame(DtkRendererSession *session, GskRenderNode *root,
				 const DtkRegion *damage, gboolean force_full,
				 DtkRendererResult *fatal_result,
				 char **fatal_message, GError **error)
{
	gboolean retry_frame = force_full;
	for (int attempt = 0; attempt < 2; attempt++) {
		GError *local_error = NULL;
		DtkRendererResult result = dispatch_frame(session, session->gpu, root,
							  damage, retry_frame,
							  &local_error);
		if (result == DTK_RENDERER_RESULT_OK) {
			g_clear_error(&local_error);
			return TRUE;
		}
		if (dtk_renderer_result_is_transient(result)) {
			g_clear_error(&local_error);
			if (attempt == 1) {
				/* Persistent transient result is not fatal; force a
				 * full redraw and try again on the next frame. */
				session->needs_full_redraw = TRUE;
				session->has_content = FALSE;
				session->epoch++;
				return FALSE;
			}
			GError *recreate_error = NULL;
			DtkRendererResult recreate =
				gpu_recreate_swapchain(session, &recreate_error);
			if (recreate == DTK_RENDERER_RESULT_OK) {
				g_clear_error(&recreate_error);
				retry_frame = TRUE;
				/* Re-run only once; persistent transient results are
				 * not fatal and leave the next frame a full redraw. */
				continue;
			}
			if (dtk_renderer_result_is_fatal(recreate)) {
				*fatal_result = recreate;
				*fatal_message = g_strdup(recreate_error ?
					recreate_error->message : NULL);
				g_clear_error(&recreate_error);
				return FALSE;
			}
			g_clear_error(&recreate_error);
			session->needs_full_redraw = TRUE;
			return FALSE;
		}
		/* Fatal GPU failure (or an unexpected non-transient result). */
		*fatal_result = dtk_renderer_result_is_fatal(result) ?
			result : DTK_RENDERER_RESULT_PRESENT_FAILED;
		*fatal_message = g_strdup(local_error ? local_error->message : NULL);
		g_clear_error(&local_error);
		(void)error;
		return FALSE;
	}
	/* Unreachable: both attempts return above. */
	session->needs_full_redraw = TRUE;
	session->has_content = FALSE;
	session->epoch++;
	return FALSE;
}

DtkRendererSession *dtk_renderer_session_new(DtkRendererBackend *gpu,
					      DtkRendererBackend *cpu, int width,
					      int height, int scale,
					      DtkRendererRequestRedrawFunc redraw_func,
					      gpointer redraw_data)
{
	g_return_val_if_fail(cpu != NULL && cpu->klass != NULL, NULL);
	if (width < 1)
		width = 1;
	if (height < 1)
		height = 1;
	if (scale < 1)
		scale = 1;
	DtkRendererSession *session = g_new0(DtkRendererSession, 1);
	session->gpu = gpu;
	session->cpu = cpu;
	session->width = width;
	session->height = height;
	session->scale = scale;
	session->state = DTK_RENDERER_STATE_IDLE;
	session->active_kind = DTK_RENDERER_BACKEND_KIND_CPU;
	session->redraw_func = redraw_func;
	session->redraw_data = redraw_data;
	dtk_region_init(&session->frame_damage);
	return session;
}

void dtk_renderer_session_free(DtkRendererSession *session)
{
	if (!session)
		return;
	if (session->gpu_initialized)
		backend_call_deactivate(session->gpu, session);
	if (session->cpu_initialized)
		backend_call_deactivate(session->cpu, session);
	backend_call_destroy(session->gpu);
	backend_call_destroy(session->cpu);
	dtk_region_free(&session->frame_damage);
	g_free(session);
}

gboolean dtk_renderer_session_start(DtkRendererSession *session,
				    const DtkRendererSurfaceInfo *surface,
				    GError **error)
{
	g_return_val_if_fail(session != NULL, FALSE);
	if (session->started)
		return TRUE;
	if (surface)
		session->surface = *surface;
	session->epoch++;

	if (session->gpu) {
		GError *gpu_error = NULL;
		DtkRendererResult result = DTK_RENDERER_RESULT_OK;
		if (session->gpu->klass->init) {
			result = session->gpu->klass->init(session->gpu, session,
							   session->width, session->height,
							   session->scale,
							   &session->surface,
							   &gpu_error);
		}
		if (result == DTK_RENDERER_RESULT_OK) {
			session->gpu_initialized = TRUE;
			session->active = session->gpu;
			session->active_kind = DTK_RENDERER_BACKEND_KIND_GPU;
			session->state = DTK_RENDERER_STATE_GPU_ACTIVE;
			session->needs_full_redraw = TRUE;
			session->has_content = FALSE;
			session->started = TRUE;
			g_clear_error(&gpu_error);
			return TRUE;
		}
		if (!dtk_renderer_result_is_fatal(result))
			result = DTK_RENDERER_RESULT_INIT_FAILED;
		session_record_gpu_failure(session, result,
					   gpu_error ? gpu_error->message : NULL);
		g_clear_error(&gpu_error);
	}

	if (!session_ensure_cpu(session, error))
		return FALSE;
	session->active = session->cpu;
	session->active_kind = DTK_RENDERER_BACKEND_KIND_CPU;
	if (!session->gpu)
		session->state = DTK_RENDERER_STATE_CPU_FALLBACK;
	session->needs_full_redraw = TRUE;
	session->has_content = FALSE;
	session->started = TRUE;
	return TRUE;
}

gboolean dtk_renderer_session_configure(DtkRendererSession *session, int width,
					int height, int scale, GError **error)
{
	g_return_val_if_fail(session != NULL, FALSE);
	if (width < 1)
		width = 1;
	if (height < 1)
		height = 1;
	if (scale < 1)
		scale = 1;
	if (session->width == width && session->height == height &&
	    session->scale == scale)
		return TRUE;
	session->width = width;
	session->height = height;
	session->scale = scale;
	session->epoch++;
	session->has_content = FALSE;
	session->needs_full_redraw = TRUE;
	if (!session->started || session->state == DTK_RENDERER_STATE_DISCONNECTED)
		return TRUE;

	if (session->state == DTK_RENDERER_STATE_GPU_ACTIVE && session->gpu) {
		if (session->gpu->klass->configure) {
			GError *local_error = NULL;
			DtkRendererResult result =
				session->gpu->klass->configure(session->gpu, session,
							      width, height, scale,
							      &local_error);
			if (result == DTK_RENDERER_RESULT_OK) {
				g_clear_error(&local_error);
				return TRUE;
			}
			if (dtk_renderer_result_is_transient(result)) {
				g_clear_error(&local_error);
				session->needs_full_redraw = TRUE;
				return TRUE;
			}
			session_record_gpu_failure(session, result,
						   local_error ? local_error->message : NULL);
			g_clear_error(&local_error);
			return session_ensure_cpu(session, error);
		}
		return TRUE;
	}

	/* CPU is active (CPU-only, recovery fallback or disabled GPU). */
	if (session->cpu_initialized && session->cpu->klass->configure) {
		GError *local_error = NULL;
		DtkRendererResult result =
			session->cpu->klass->configure(session->cpu, session, width,
						       height, scale, &local_error);
		if (result != DTK_RENDERER_RESULT_OK) {
			if (error && *error == NULL && local_error)
				*error = local_error;
			else
				g_clear_error(&local_error);
			return FALSE;
		}
		g_clear_error(&local_error);
	}
	return TRUE;
}

gboolean dtk_renderer_session_try_recover(DtkRendererSession *session, GError **error)
{
	(void)error;
	g_return_val_if_fail(session != NULL, FALSE);
	if (session->state != DTK_RENDERER_STATE_GPU_RECOVERING ||
	    !session->retry_pending || !session->gpu ||
	    session->stats.recovery_attempts >= 1)
		return FALSE;

	session->stats.recovery_attempts++;
	session->retry_pending = FALSE;
	session->epoch++;

	GError *local_error = NULL;
	DtkRendererResult result = DTK_RENDERER_RESULT_INIT_FAILED;
	if (session->gpu->klass->recover) {
		result = session->gpu->klass->recover(session->gpu, session,
						      session->width, session->height,
						      session->scale, &session->surface,
						      &local_error);
	} else if (session->gpu->klass->init) {
		result = session->gpu->klass->init(session->gpu, session,
						   session->width, session->height,
						   session->scale, &session->surface,
						   &local_error);
	} else {
		result = DTK_RENDERER_RESULT_INIT_FAILED;
	}

	if (result == DTK_RENDERER_RESULT_OK) {
		g_clear_error(&local_error);
		session->gpu_initialized = TRUE;
		session->state = DTK_RENDERER_STATE_GPU_ACTIVE;
		session->active = session->gpu;
		session->active_kind = DTK_RENDERER_BACKEND_KIND_GPU;
		if (session->cpu_initialized) {
			backend_call_deactivate(session->cpu, session);
			session->cpu_initialized = FALSE;
		}
		session->has_content = FALSE;
		session->needs_full_redraw = TRUE;
		session_request_redraw(session);
		return TRUE;
	}

	if (!dtk_renderer_result_is_fatal(result))
		result = DTK_RENDERER_RESULT_INIT_FAILED;
	const char *message = local_error ? local_error->message : NULL;
	char *copy = g_strdup(message);
	g_clear_error(&local_error);
	session_record_gpu_failure(session, result, copy);
	g_free(copy);
	/* CPU fallback stays active; next render repaints full frame. */
	return FALSE;
}

gboolean dtk_renderer_session_render(DtkRendererSession *session, GskRenderNode *root,
				     const DtkRegion *damage, GError **error)
{
	g_return_val_if_fail(session != NULL, FALSE);
	g_return_val_if_fail(root != NULL, FALSE);
	if (!session->started) {
		if (error && *error == NULL)
			g_set_error(error, G_FILE_ERROR, G_FILE_ERROR_FAILED,
				    "renderer session is not started");
		return FALSE;
	}
	if (session->state == DTK_RENDERER_STATE_DISCONNECTED) {
		/* No compositor: retain UI state, skip presentation. */
		session->needs_full_redraw = TRUE;
		session->has_content = FALSE;
		return TRUE;
	}

	if (session->state == DTK_RENDERER_STATE_GPU_RECOVERING &&
	    session->retry_pending)
		(void)dtk_renderer_session_try_recover(session, NULL);

	if (session->state == DTK_RENDERER_STATE_GPU_ACTIVE && session->gpu) {
		gboolean force_full = session->needs_full_redraw;
		DtkRendererResult fatal_result = DTK_RENDERER_RESULT_OK;
		char *fatal_message = NULL;
		gboolean presented = gpu_render_frame(session, root, damage, force_full,
						      &fatal_result, &fatal_message,
						      error);
		if (presented) {
			g_free(fatal_message);
			return TRUE;
		}
		if (fatal_result == DTK_RENDERER_RESULT_OK) {
			/* Persistent transient result: not fatal; next frame retries
			 * the swapchain recreation. */
			g_free(fatal_message);
			return TRUE;
		}
		session_record_gpu_failure(session, fatal_result, fatal_message);
		g_free(fatal_message);
		/* Fall through to CPU full-frame fallback for this same frame. */
	}

	gboolean force_full = session->needs_full_redraw ||
			      session->state != DTK_RENDERER_STATE_CPU_FALLBACK;
	return cpu_render_frame(session, root, damage, force_full, error);
}

void dtk_renderer_session_connection_lost(DtkRendererSession *session)
{
	g_return_if_fail(session != NULL);
	if (!session->started ||
	    session->state == DTK_RENDERER_STATE_DISCONNECTED)
		return;
	session->pre_disconnect_state = session->state;
	session->stats.connection_losses++;
	session->epoch++;
	session->has_content = FALSE;
	session->needs_full_redraw = TRUE;

	if (session->active_kind == DTK_RENDERER_BACKEND_KIND_GPU &&
	    session->gpu && session->gpu_initialized) {
		if (session->gpu->klass->connection_lost)
			session->gpu->klass->connection_lost(session->gpu, session);
	} else if (session->cpu) {
		if (session->cpu->klass->connection_lost)
			session->cpu->klass->connection_lost(session->cpu, session);
	}
	session->state = DTK_RENDERER_STATE_DISCONNECTED;
}

gboolean dtk_renderer_session_connection_restored(DtkRendererSession *session,
						  const DtkRendererSurfaceInfo *surface,
						  GError **error)
{
	g_return_val_if_fail(session != NULL, FALSE);
	if (session->state != DTK_RENDERER_STATE_DISCONNECTED) {
		if (surface)
			session->surface = *surface;
		return TRUE;
	}
	if (surface)
		session->surface = *surface;
	session->state = DTK_RENDERER_STATE_RECONNECTING;
	session->epoch++;

	DtkRendererState previous = session->pre_disconnect_state;
	GError *local_error = NULL;
	DtkRendererResult result = DTK_RENDERER_RESULT_OK;

	if (previous == DTK_RENDERER_STATE_GPU_ACTIVE && session->gpu) {
		if (session->gpu->klass->connection_restored) {
			result = session->gpu->klass->connection_restored(session->gpu,
									  session,
									  &session->surface,
									  &local_error);
		} else if (session->gpu->klass->init) {
			result = session->gpu->klass->init(session->gpu, session,
							   session->width, session->height,
							   session->scale,
							   &session->surface,
							   &local_error);
		}
		if (result != DTK_RENDERER_RESULT_OK) {
			g_clear_error(&local_error);
			/* Compositor may still be down: not a GPU fatal failure. */
			session->state = DTK_RENDERER_STATE_DISCONNECTED;
			if (error && *error == NULL)
				g_set_error(error, G_FILE_ERROR, G_FILE_ERROR_FAILED,
					    "renderer connection restore failed (%s)",
					    result_name(result));
			return FALSE;
		}
		session->state = DTK_RENDERER_STATE_GPU_ACTIVE;
		session->active = session->gpu;
		session->active_kind = DTK_RENDERER_BACKEND_KIND_GPU;
		session->gpu_initialized = TRUE;
	} else {
		/* CPU fallback / CPU-only / GPU disabled / GPU recovering (CPU
		 * active while retry is pending). */
		if (session->cpu->klass->connection_restored) {
			result = session->cpu->klass->connection_restored(session->cpu,
									  session,
									  &session->surface,
									  &local_error);
		} else if (session->cpu->klass->init) {
			result = session->cpu->klass->init(session->cpu, session,
							   session->width, session->height,
							   session->scale,
							   &session->surface,
							   &local_error);
		}
		if (result != DTK_RENDERER_RESULT_OK) {
			g_clear_error(&local_error);
			session->state = DTK_RENDERER_STATE_DISCONNECTED;
			if (error && *error == NULL)
				g_set_error(error, G_FILE_ERROR, G_FILE_ERROR_FAILED,
					    "CPU renderer connection restore failed (%s)",
					    result_name(result));
			return FALSE;
		}
		session->cpu_initialized = TRUE;
		session->state = previous;
		session->active = session->cpu;
		session->active_kind = DTK_RENDERER_BACKEND_KIND_CPU;
	}
	g_clear_error(&local_error);
	session->stats.connection_restores++;
	session->has_content = FALSE;
	session->needs_full_redraw = TRUE;
	session_request_redraw(session);
	return TRUE;
}

void dtk_renderer_session_frame_complete(DtkRendererSession *session,
					 guint64 generation, DtkRendererResult result,
					 const char *message)
{
	g_return_if_fail(session != NULL);
	gboolean current = session->started &&
			   session->state != DTK_RENDERER_STATE_DISCONNECTED &&
			   generation == session->last_accepted_generation &&
			   generation == session->frame_generation &&
			   session->last_accepted_epoch == session->epoch &&
			   session->active_kind == DTK_RENDERER_BACKEND_KIND_GPU;
	if (!current) {
		session->stats.stale_callbacks_ignored++;
		return;
	}
	if (dtk_renderer_result_is_transient(result))
		return;
	if (!dtk_renderer_result_is_fatal(result))
		return;
	/* A delayed fatal completion for the current accepted GPU frame. */
	session_record_gpu_failure(session, result, message);
}

void dtk_renderer_session_request_full_redraw(DtkRendererSession *session)
{
	g_return_if_fail(session != NULL);
	session->needs_full_redraw = TRUE;
	session->has_content = FALSE;
	session->epoch++;
	session_request_redraw(session);
}

DtkRendererState dtk_renderer_session_get_state(const DtkRendererSession *session)
{
	g_return_val_if_fail(session != NULL, DTK_RENDERER_STATE_IDLE);
	return session->state;
}

DtkRendererBackendKind dtk_renderer_session_get_active_kind(const DtkRendererSession *session)
{
	g_return_val_if_fail(session != NULL, DTK_RENDERER_BACKEND_KIND_CPU);
	return session->active_kind;
}

guint64 dtk_renderer_session_get_generation(const DtkRendererSession *session)
{
	g_return_val_if_fail(session != NULL, 0);
	return session->frame_generation;
}

guint64 dtk_renderer_session_get_epoch(const DtkRendererSession *session)
{
	g_return_val_if_fail(session != NULL, 0);
	return session->epoch;
}

gboolean dtk_renderer_session_needs_full_redraw(const DtkRendererSession *session)
{
	g_return_val_if_fail(session != NULL, FALSE);
	return session->needs_full_redraw;
}

gboolean dtk_renderer_session_has_content(const DtkRendererSession *session)
{
	g_return_val_if_fail(session != NULL, FALSE);
	return session->has_content;
}

void dtk_renderer_session_discard_frame(DtkRendererSession *session)
{
	g_return_if_fail(session != NULL);
	session->has_content = FALSE;
	session->needs_full_redraw = TRUE;
	session->epoch++;
}

void dtk_renderer_session_get_stats(const DtkRendererSession *session,
				    DtkRendererStats *out_stats)
{
	g_return_if_fail(out_stats != NULL);
	if (!session) {
		memset(out_stats, 0, sizeof(*out_stats));
		return;
	}
	*out_stats = session->stats;
}

/* ------------------------------------------------------------------ */
/* CPU backend adapter                                                 */
/* ------------------------------------------------------------------ */

typedef struct {
	DtkRendererBackend parent;
	DtkRendererCpuHooks hooks;
	gpointer user_data;
	GDestroyNotify user_data_destroy;
	DtkPaintSurface *target;
	DtkRegion last_damage;
	int width;
	int height;
	int scale;
	gboolean has_last_damage;
	gboolean last_full;
} DtkCpuBackend;

static DtkCpuBackend *cpu_backend_from(DtkRendererBackend *backend)
{
	return (DtkCpuBackend *)backend;
}

static gboolean cpu_alloc_target(DtkCpuBackend *cpu, int width, int height, int scale,
				 GError **error)
{
	if (width < 1)
		width = 1;
	if (height < 1)
		height = 1;
	if (scale < 1)
		scale = 1;
	gint64 pixel_w = (gint64)width * scale;
	gint64 pixel_h = (gint64)height * scale;
	if (pixel_w > G_MAXINT || pixel_h > G_MAXINT) {
		g_set_error(error, G_FILE_ERROR, G_FILE_ERROR_FAILED,
			    "CPU renderer target too large (%dx%d scale %d)",
			    width, height, scale);
		return FALSE;
	}
	if (cpu->target && cpu->width == width && cpu->height == height &&
	    cpu->scale == scale)
		return TRUE;
	if (cpu->target) {
		dtk_paint_surface_free(cpu->target);
		cpu->target = NULL;
	}
	cpu->target = dtk_paint_surface_new((int)pixel_w, (int)pixel_h,
					   DTK_PAINT_ARGB8888);
	if (!cpu->target) {
		g_set_error(error, G_FILE_ERROR, G_FILE_ERROR_FAILED,
			    "CPU renderer target allocation failed (%dx%d scale %d)",
			    width, height, scale);
		return FALSE;
	}
	dtk_paint_surface_clear(cpu->target, 0);
	cpu->width = width;
	cpu->height = height;
	cpu->scale = scale;
	cpu->has_last_damage = FALSE;
	return TRUE;
}

static void cpu_release_target(DtkCpuBackend *cpu)
{
	if (cpu->target) {
		dtk_paint_surface_free(cpu->target);
		cpu->target = NULL;
	}
	dtk_region_clear(&cpu->last_damage);
	cpu->has_last_damage = FALSE;
	cpu->last_full = FALSE;
}

static gboolean cpu_backend_is_external(const DtkCpuBackend *cpu)
{
	return cpu->hooks.render_frame != NULL;
}

static DtkRendererResult cpu_backend_init(DtkRendererBackend *backend,
					  DtkRendererSession *session,
					  int width, int height, int scale,
					  const DtkRendererSurfaceInfo *surface,
					  GError **error)
{
	(void)session;
	(void)surface;
	DtkCpuBackend *cpu = cpu_backend_from(backend);
	if (cpu_backend_is_external(cpu)) {
		cpu->width = width;
		cpu->height = height;
		cpu->scale = scale;
		return DTK_RENDERER_RESULT_OK;
	}
	if (!cpu_alloc_target(cpu, width, height, scale, error))
		return DTK_RENDERER_RESULT_INIT_FAILED;
	return DTK_RENDERER_RESULT_OK;
}

static void cpu_backend_deactivate(DtkRendererBackend *backend,
				   DtkRendererSession *session)
{
	(void)session;
	DtkCpuBackend *cpu = cpu_backend_from(backend);
	cpu_release_target(cpu);
}

static void cpu_backend_destroy(DtkRendererBackend *backend)
{
	DtkCpuBackend *cpu = cpu_backend_from(backend);
	cpu_release_target(cpu);
	dtk_region_free(&cpu->last_damage);
	if (cpu->user_data_destroy)
		cpu->user_data_destroy(cpu->user_data);
	g_free(cpu);
}

static DtkRendererResult cpu_backend_configure(DtkRendererBackend *backend,
					       DtkRendererSession *session,
					       int width, int height, int scale,
					       GError **error)
{
	(void)session;
	DtkCpuBackend *cpu = cpu_backend_from(backend);
	if (cpu_backend_is_external(cpu)) {
		cpu->width = width;
		cpu->height = height;
		cpu->scale = scale;
		return DTK_RENDERER_RESULT_OK;
	}
	if (!cpu_alloc_target(cpu, width, height, scale, error))
		return DTK_RENDERER_RESULT_INIT_FAILED;
	return DTK_RENDERER_RESULT_OK;
}

static DtkRendererResult cpu_backend_begin_frame(DtkRendererBackend *backend,
						 DtkRendererSession *session,
						 const DtkRendererFrame *frame,
						 GError **error)
{
	(void)session;
	(void)frame;
	DtkCpuBackend *cpu = cpu_backend_from(backend);
	if (cpu_backend_is_external(cpu))
		return DTK_RENDERER_RESULT_OK;
	if (!cpu->target) {
		g_set_error(error, G_FILE_ERROR, G_FILE_ERROR_FAILED,
			    "CPU renderer has no active target");
		return DTK_RENDERER_RESULT_INIT_FAILED;
	}
	return DTK_RENDERER_RESULT_OK;
}

static DtkRendererResult cpu_backend_render(DtkRendererBackend *backend,
					    DtkRendererSession *session,
					    GskRenderNode *root,
					    const DtkRendererFrame *frame,
					    GError **error)
{
	(void)session;
	DtkCpuBackend *cpu = cpu_backend_from(backend);
	if (cpu_backend_is_external(cpu)) {
		if (!cpu->hooks.render_frame(cpu->user_data, root, frame->damage,
					     frame->full_frame, error))
			return DTK_RENDERER_RESULT_PRESENT_FAILED;
		return DTK_RENDERER_RESULT_OK;
	}
	(void)error;
	DtkPaintSurface *target = cpu->target;
	if (!target || !target->pixels) {
		g_set_error(error, G_FILE_ERROR, G_FILE_ERROR_FAILED,
			    "CPU renderer target is unavailable");
		return DTK_RENDERER_RESULT_INIT_FAILED;
	}
	DtkRect surface_rect = { 0, 0, target->width, target->height };
	DtkRegion effective;
	dtk_region_init(&effective);
	gboolean full = frame->full_frame || !frame->damage;
	if (full) {
		dtk_region_add(&effective, &surface_rect);
	} else {
		for (guint i = 0; i < frame->damage->n_rects; i++) {
			DtkRect clipped;
			if (dtk_rect_intersect(&frame->damage->rects[i], &surface_rect,
					       &clipped))
				dtk_region_add(&effective, &clipped);
		}
	}
	dtk_region_clear(&cpu->last_damage);
	cpu->last_full = full;
	cpu->has_last_damage = TRUE;
	if (full)
		dtk_region_add(&cpu->last_damage, &surface_rect);
	else
		dtk_region_union(&cpu->last_damage, &effective);

	if (dtk_region_is_empty(&effective)) {
		dtk_region_free(&effective);
		return DTK_RENDERER_RESULT_OK;
	}
	if (full) {
		dtk_paint_surface_clear(target, 0);
	} else {
		for (guint i = 0; i < effective.n_rects; i++)
			dtk_paint_surface_clear_rect(target, &effective.rects[i], 0);
	}
	for (guint i = 0; i < effective.n_rects; i++) {
		DtkPaintCanvas canvas;
		dtk_canvas_init_with_clip(&canvas, target, &effective.rects[i]);
		dtk_gsk_render_node_draw(root, &canvas);
	}
	dtk_region_free(&effective);
	return DTK_RENDERER_RESULT_OK;
}

static DtkRendererResult cpu_backend_present(DtkRendererBackend *backend,
					     DtkRendererSession *session,
					     const DtkRendererFrame *frame,
					     GError **error)
{
	(void)session;
	DtkCpuBackend *cpu = cpu_backend_from(backend);
	if (cpu_backend_is_external(cpu)) {
		if (!cpu->hooks.present_frame(cpu->user_data, frame->damage,
					      frame->full_frame, error))
			return DTK_RENDERER_RESULT_PRESENT_FAILED;
		return DTK_RENDERER_RESULT_OK;
	}
	if (!cpu->target) {
		g_set_error(error, G_FILE_ERROR, G_FILE_ERROR_FAILED,
			    "CPU renderer has no target to present");
		return DTK_RENDERER_RESULT_PRESENT_FAILED;
	}
	if (cpu->hooks.present) {
		const DtkRegion *damage = cpu->last_full ? NULL : &cpu->last_damage;
		if (!cpu->hooks.present(cpu->user_data, cpu->target, damage,
					cpu->last_full, error))
			return DTK_RENDERER_RESULT_PRESENT_FAILED;
	}
	(void)frame;
	return DTK_RENDERER_RESULT_OK;
}

static void cpu_backend_cancel_frame(DtkRendererBackend *backend,
				     DtkRendererSession *session,
				     const DtkRendererFrame *frame)
{
	(void)backend;
	(void)session;
	(void)frame;
	/* No per-frame acquired buffers in the CPU adapter. */
}

static void cpu_backend_device_lost(DtkRendererBackend *backend,
				    DtkRendererSession *session)
{
	(void)session;
	/* CPU fallback target is retained on transient GPU recovery logic; this
	 * hook is only used if a CPU backend reports a fatal error itself. */
	DtkCpuBackend *cpu = cpu_backend_from(backend);
	cpu_release_target(cpu);
}

static void cpu_backend_connection_lost(DtkRendererBackend *backend,
					DtkRendererSession *session)
{
	(void)session;
	DtkCpuBackend *cpu = cpu_backend_from(backend);
	cpu_release_target(cpu);
	if (cpu->hooks.connection_lost)
		cpu->hooks.connection_lost(cpu->user_data);
}

static DtkRendererResult cpu_backend_connection_restored(DtkRendererBackend *backend,
							 DtkRendererSession *session,
							 const DtkRendererSurfaceInfo *surface,
							 GError **error)
{
	(void)surface;
	DtkCpuBackend *cpu = cpu_backend_from(backend);
	int width = session->width;
	int height = session->height;
	int scale = session->scale;
	if (cpu->hooks.connection_restored &&
	    !cpu->hooks.connection_restored(cpu->user_data, width, height, scale, error))
		return DTK_RENDERER_RESULT_INIT_FAILED;
	if (cpu_backend_is_external(cpu)) {
		cpu->width = width;
		cpu->height = height;
		cpu->scale = scale;
		return DTK_RENDERER_RESULT_OK;
	}
	if (!cpu_alloc_target(cpu, width, height, scale, error))
		return DTK_RENDERER_RESULT_INIT_FAILED;
	return DTK_RENDERER_RESULT_OK;
}

static DtkRendererResult cpu_backend_suspend(DtkRendererBackend *backend,
					     DtkRendererSession *session)
{
	(void)backend;
	(void)session;
	return DTK_RENDERER_RESULT_OK;
}

static DtkRendererResult cpu_backend_resume(DtkRendererBackend *backend,
					    DtkRendererSession *session,
					    const DtkRendererSurfaceInfo *surface,
					    GError **error)
{
	return cpu_backend_connection_restored(backend, session, surface, error);
}

static const DtkRendererBackendClass dtk_cpu_backend_class = {
	.name = "cpu",
	.kind = DTK_RENDERER_BACKEND_KIND_CPU,
	.init = cpu_backend_init,
	.deactivate = cpu_backend_deactivate,
	.destroy = cpu_backend_destroy,
	.configure = cpu_backend_configure,
	.begin_frame = cpu_backend_begin_frame,
	.render = cpu_backend_render,
	.present = cpu_backend_present,
	.cancel_frame = cpu_backend_cancel_frame,
	.device_lost = cpu_backend_device_lost,
	.connection_lost = cpu_backend_connection_lost,
	.connection_restored = cpu_backend_connection_restored,
	.suspend = cpu_backend_suspend,
	.resume = cpu_backend_resume,
};

DtkRendererBackend *dtk_renderer_cpu_backend_new(const DtkRendererCpuHooks *hooks,
						  gpointer user_data,
						  GDestroyNotify user_data_destroy)
{
	DtkCpuBackend *cpu = g_new0(DtkCpuBackend, 1);
	cpu->parent.klass = &dtk_cpu_backend_class;
	cpu->parent.user_data = cpu;
	if (hooks)
		cpu->hooks = *hooks;
	cpu->user_data = user_data;
	cpu->user_data_destroy = user_data_destroy;
	dtk_region_init(&cpu->last_damage);
	return &cpu->parent;
}
