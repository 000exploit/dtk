# SPDX-License-Identifier: LGPL-2.1-or-later
# Standalone DTK Wayland wire-protocol client (no libwayland dependency).

dtw_include = include_directories('.')

xkbcommon_dep = dependency('xkbcommon', required: false)
dtw_cargs = dtk_cargs
dtw_compile_args = []
if xkbcommon_dep.found()
  dtw_cargs += ['-DDTK_WAYLAND_HAVE_XKBCOMMON']
  dtw_compile_args += ['-DDTK_WAYLAND_HAVE_XKBCOMMON']
endif

dtk_wayland_lib = library('dtk-wayland', [
    'dtw-wire.c',
    'dtw-display.c',
    'dtw-keysyms.c',
    'dtw-xkb.c',
  ],
  include_directories: dtw_include,
  c_args: dtw_cargs,
  link_args: dtk_link_args,
  dependencies: [xkbcommon_dep],
  version: meson.project_version(),
  soversion: '0',
  install: false)

dtk_wayland_dep = declare_dependency(
  link_with: dtk_wayland_lib,
  include_directories: dtw_include,
  compile_args: dtw_compile_args,
  dependencies: [xkbcommon_dep])

wayland_demo = executable('dtk-wayland-demo', 'dtk-wayland-demo.c',
  c_args: test_cargs + dtw_compile_args,
  dependencies: [dtk_wayland_dep],
  link_args: dtk_link_args,
  install: false)

if run_tests
  wayland_wire_test = executable('test-wayland-wire', 'tests/test-wire.c',
    c_args: test_cargs + dtw_compile_args,
    dependencies: [dtk_wayland_dep],
    link_args: dtk_link_args)
  test('wayland-wire', wayland_wire_test, timeout: 30)

  wayland_live_test = executable('test-wayland-live', 'tests/test-live.c',
    c_args: test_cargs + dtw_compile_args,
    dependencies: [dtk_wayland_dep],
    link_args: dtk_link_args)
  test('wayland-live', wayland_live_test, timeout: 60)

  wayland_protocol_test = executable('test-wayland-protocol', 'tests/test-protocol.c',
    c_args: test_cargs + dtw_compile_args,
    dependencies: [dtk_wayland_dep],
    link_args: dtk_link_args)
  test('wayland-protocol', wayland_protocol_test, timeout: 30)

  wayland_toplevel_test = executable('test-wayland-toplevel', 'tests/test-toplevel.c',
    c_args: test_cargs + dtw_compile_args,
    dependencies: [dtk_wayland_dep],
    link_args: dtk_link_args)
  test('wayland-toplevel', wayland_toplevel_test, timeout: 30)

  wayland_csd_test = executable('test-wayland-csd-protocol', 'tests/test-csd-protocol.c',
    c_args: test_cargs + dtw_compile_args,
    dependencies: [dtk_wayland_dep],
    link_args: dtk_link_args)
  test('wayland-csd-protocol', wayland_csd_test, timeout: 30)
endif
