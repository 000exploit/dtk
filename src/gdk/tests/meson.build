# SPDX-License-Identifier: LGPL-2.1-or-later
# GDK core/backend tests.

gdk_test = executable('test-gdk',
  'test-gdk.c',
  include_directories: gfx_deps,
  c_args: test_cargs + gfx_backend_cargs,
  dependencies: gfx_deps_libs,
  link_with: [gdk_internal, gsk_internal, paint_internal])
test('gdk', gdk_test, env: {'GDK_BACKEND': 'headless', 'GSK_RENDERER': 'cpu'}, timeout: 60)

wayland_input_test = executable('test-wayland-input',
  'test-wayland-input.c',
  include_directories: gfx_deps,
  c_args: test_cargs + gfx_backend_cargs,
  dependencies: gfx_deps_libs,
  link_with: [gdk_internal, gsk_internal, paint_internal])
test('wayland-input', wayland_input_test, env: {'GDK_BACKEND': 'headless', 'GSK_RENDERER': 'cpu'}, timeout: 60)

if backend_wayland
  wayland_gdk_test = executable('test-wayland-gdk',
    'test-wayland-gdk.c',
    include_directories: gfx_deps,
    c_args: test_cargs + gfx_backend_cargs,
    dependencies: gfx_deps_libs,
    link_with: [gtk_internal, gdk_internal, gsk_internal, paint_internal])
  test('wayland-gdk', wayland_gdk_test, env: {'GSK_RENDERER': 'cpu'}, timeout: 60)

  wayland_csd_test = executable('test-wayland-csd',
    'test-wayland-csd.c',
    include_directories: gfx_deps,
    c_args: test_cargs + gfx_backend_cargs,
    dependencies: gfx_deps_libs,
    link_with: [gtk_internal, gdk_internal, gsk_internal, paint_internal])
  test('wayland-csd', wayland_csd_test, env: {'GSK_RENDERER': 'cpu'}, timeout: 60)

  wayland_reconnect_test = executable('test-wayland-reconnect',
    'test-wayland-reconnect.c',
    include_directories: gfx_deps + gfx_backend_inc,
    c_args: test_cargs + gfx_backend_cargs,
    dependencies: gfx_deps_libs,
    link_with: [gtk_internal, gdk_internal, gsk_internal, paint_internal])
  test('wayland-reconnect', wayland_reconnect_test, env: {'GSK_RENDERER': 'cpu'}, timeout: 60)

  wayland_drag_test = executable('test-wayland-drag',
    'test-wayland-drag.c',
    include_directories: gfx_deps + gfx_backend_inc,
    c_args: test_cargs + gfx_backend_cargs,
    dependencies: gfx_deps_libs,
    link_with: [gdk_internal, gsk_internal, paint_internal])
  test('wayland-drag', wayland_drag_test, env: {'GSK_RENDERER': 'cpu'}, timeout: 60)
endif

if backend_drm
  drm_test = executable('test-drm',
    'test-drm.c',
    include_directories: gfx_deps,
    c_args: test_cargs + gfx_backend_cargs,
    dependencies: gfx_deps_libs,
    link_with: [gtk_internal, gdk_internal, gsk_internal, paint_internal])
  test('drm', drm_test, env: {'GSK_RENDERER': 'cpu'}, timeout: 90)
endif
