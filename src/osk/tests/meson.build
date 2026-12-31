# SPDX-License-Identifier: LGPL-2.1-or-later
# DtkVirtualKeyboard tests (only when -Dosk is enabled).

virtual_keyboard_test = executable('test-virtual-keyboard',
  'test-virtual-keyboard.c',
  include_directories: gfx_deps,
  c_args: test_cargs,
  dependencies: gfx_deps_libs,
  link_with: [gtk_internal, gdk_internal, gsk_internal, paint_internal])
test('virtual-keyboard', virtual_keyboard_test,
  env: {'GDK_BACKEND': 'headless', 'GSK_RENDERER': 'cpu'}, timeout: 120)
