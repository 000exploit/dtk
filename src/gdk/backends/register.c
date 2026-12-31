/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * Built-in GDK backend registration.
 *
 * headless is always compiled in. wayland and drm are only registered when
 * their Meson options (backend-wayland / backend-drm) are enabled; each
 * enabled option compiles its real backend implementation (no stubs).
 */
#include "../gdk-private.h"

extern const DtkGdkBackend dtk_gdk_backend_headless;
#ifdef DTK_GFX_ENABLE_WAYLAND
extern const DtkGdkBackend dtk_gdk_backend_wayland;
#endif
#ifdef DTK_GFX_ENABLE_DRM
extern const DtkGdkBackend dtk_gdk_backend_drm;
#endif

void dtk_gdk_backends_register_builtin(void)
{
	if (!dtk_gdk_backend_lookup("headless"))
		dtk_gdk_backend_register(&dtk_gdk_backend_headless);
#ifdef DTK_GFX_ENABLE_WAYLAND
	if (!dtk_gdk_backend_lookup("wayland"))
		dtk_gdk_backend_register(&dtk_gdk_backend_wayland);
#endif
#ifdef DTK_GFX_ENABLE_DRM
	if (!dtk_gdk_backend_lookup("drm"))
		dtk_gdk_backend_register(&dtk_gdk_backend_drm);
#endif
}
