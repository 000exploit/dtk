# SPDX-License-Identifier: LGPL-2.1-or-later
# Native SVG tests.

glib_compile_resources_prog = find_program('glib-compile-resources', native: true)
svg_test_resource_c = custom_target('svg-test-resource-c',
  input: ['svg-test.gresource.xml', 'svg-test.svg'],
  output: 'svg-test-resource.c',
  command: [
    glib_compile_resources_prog,
    '--generate-source',
    '--internal',
    '--c-name=dtk_svg_test',
    '--target', '@OUTPUT@',
    '--sourcedir', join_paths(meson.current_source_dir()),
    join_paths(meson.current_source_dir(), 'svg-test.gresource.xml'),
  ],
  build_by_default: true)

svg_test = executable('test-svg',
  ['test-svg.c', svg_test_resource_c],
  include_directories: gfx_deps,
  c_args: test_cargs,
  dependencies: gfx_deps_libs,
  link_with: [gtk_internal, gdk_internal, gsk_internal, paint_internal])
test('svg', svg_test, env: {'GDK_BACKEND': 'headless', 'GSK_RENDERER': 'cpu'}, timeout: 120)

compat_svg_test = executable('compat-svg',
  'compat-svg.c',
  include_directories: gfx_inc,
  c_args: test_cargs + ['-DDTK_SVG_COMPAT_DTK'],
  dependencies: gfx_deps_libs,
  link_with: libgtk4)
test('compat-svg', compat_svg_test, env: {'GDK_BACKEND': 'headless', 'GSK_RENDERER': 'cpu'}, timeout: 60)

if sys_gtk4_dep.found()
  compat_svg_sys = executable('compat-svg-system-gtk4',
    'compat-svg.c',
    dependencies: [sys_gtk4_dep],
    c_args: ['-Wall', '-Wextra'],
    build_by_default: true)
  test('compat-svg-system', compat_svg_sys, timeout: 30)
endif
