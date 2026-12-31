# SPDX-License-Identifier: LGPL-2.1-or-later
# GSK/CPU paint tests.

paint_test = executable('test-paint',
  'test-paint.c',
  include_directories: gfx_deps,
  c_args: test_cargs,
  dependencies: gfx_deps_libs,
  link_with: paint_internal)
test('paint', paint_test, env: {'GDK_BACKEND': 'headless', 'GSK_RENDERER': 'cpu'}, timeout: 60)

gsk_path_test = executable('test-gsk-path',
  'test-gsk-path.c',
  include_directories: gfx_deps,
  c_args: test_cargs,
  dependencies: gfx_deps_libs,
  link_with: [gtk_internal, gdk_internal, gsk_internal, paint_internal])
test('gsk-path', gsk_path_test, env: {'GDK_BACKEND': 'headless', 'GSK_RENDERER': 'cpu'}, timeout: 120)

renderer_abstraction_test = executable('test-renderer-abstraction',
  'test-renderer-abstraction.c',
  include_directories: gfx_deps,
  c_args: test_cargs,
  dependencies: gfx_deps_libs,
  link_with: [gtk_internal, gdk_internal, gsk_internal, paint_internal])
test('renderer-abstraction', renderer_abstraction_test,
  env: {'GDK_BACKEND': 'headless', 'GSK_RENDERER': 'cpu'}, timeout: 60)

renderer_stub_test = executable('test-renderer-stub',
  'test-renderer-stub.c',
  include_directories: gfx_inc,
  c_args: test_cargs,
  dependencies: gfx_deps_libs,
  link_with: libgtk4)
test('renderer-stub', renderer_stub_test,
  env: {'GDK_BACKEND': 'headless', 'GSK_RENDERER': 'cpu'}, timeout: 30)

compat_gsk_test = executable('compat-gsk-path',
  'compat-gsk-path.c',
  include_directories: gfx_inc,
  c_args: test_cargs,
  dependencies: gfx_deps_libs,
  link_with: libgtk4)
test('compat-gsk-path', compat_gsk_test, env: {'GDK_BACKEND': 'headless', 'GSK_RENDERER': 'cpu'}, timeout: 30)

compat_gsk_renderer_test = executable('compat-gsk-renderer',
  'compat-gsk-renderer.c',
  include_directories: gfx_inc,
  c_args: test_cargs,
  dependencies: gfx_deps_libs,
  link_with: libgtk4)
test('compat-gsk-renderer', compat_gsk_renderer_test,
  env: {'GDK_BACKEND': 'headless', 'GSK_RENDERER': 'cpu'}, timeout: 30)

if sysprof_enabled
  sysprof_test = executable('test-sysprof',
    'test-sysprof.c',
    include_directories: gfx_inc,
    c_args: test_cargs,
    dependencies: gfx_deps_libs + [sysprof_dep],
    link_with: libgtk4)
  test('sysprof', sysprof_test,
    env: {'GDK_BACKEND': 'headless', 'GSK_RENDERER': 'cpu'}, timeout: 120)

  sysprof_vulkan_test = executable('test-sysprof-vulkan',
    'test-sysprof-vulkan.c',
    include_directories: gfx_deps,
    c_args: test_cargs + ['-DDTK_ENABLE_SYSPROF=1'],
    dependencies: gfx_deps_libs + [sysprof_dep],
    link_with: gsk_internal)
  test('sysprof-vulkan', sysprof_vulkan_test, timeout: 60)
endif

if sys_gtk4_dep.found()
  compat_gsk_sys = executable('compat-gsk-path-system-gtk4',
    'compat-gsk-path.c',
    dependencies: [sys_gtk4_dep],
    c_args: ['-Wall', '-Wextra'],
    build_by_default: true)
  test('compat-gsk-path-system', compat_gsk_sys, timeout: 30)
  compat_gsk_renderer_sys = executable('compat-gsk-renderer-system-gtk4',
    'compat-gsk-renderer.c',
    dependencies: [sys_gtk4_dep],
    c_args: ['-Wall', '-Wextra'],
    build_by_default: true)
  test('compat-gsk-renderer-system', compat_gsk_renderer_sys, timeout: 30)
endif
