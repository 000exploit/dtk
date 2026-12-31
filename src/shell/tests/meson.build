# SPDX-License-Identifier: LGPL-2.1-or-later
# DtkShell/DtkShellWindow tests (only when -Dshell is enabled).

shell_test = executable('test-shell',
  'test-shell.c',
  include_directories: gfx_deps,
  c_args: test_cargs,
  dependencies: gfx_deps_libs,
  link_with: [gtk_internal, gdk_internal, gsk_internal, paint_internal])
test('shell', shell_test, env: {'GDK_BACKEND': 'headless', 'GSK_RENDERER': 'cpu'}, timeout: 120)
