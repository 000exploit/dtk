/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * Unavailable backend stubs.
 *
 * Wayland and DRM now have real backends compiled in when their Meson
 * options are enabled, so no backend is registered as an unavailable stub.
 * Disabled backends are simply absent from the registry and selection
 * reports "backend 'X' is not compiled into this build".
 */
typedef int dtk_gdk_stubs_unused;
