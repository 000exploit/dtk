# SPDX-License-Identifier: LGPL-2.1-or-later
# libadwaita-1 tests.

compat_adw_test = executable('compat-adw-shell',
  'compat-adw-shell.c',
  include_directories: [gfx_inc, adw_inc],
  c_args: test_cargs + ['-DDTK_ADW_COMPAT_DTK'],
  dependencies: gfx_deps_libs,
  link_with: [libadwaita, libgtk4])
test('compat-adw-shell', compat_adw_test, env: {'GDK_BACKEND': 'headless', 'GSK_RENDERER': 'cpu'},
  timeout: 60)

adw_rows_test = executable('test-adw-rows',
  'test-adw-rows.c',
  include_directories: [gfx_inc, adw_inc],
  c_args: test_cargs,
  dependencies: gfx_deps_libs,
  link_with: [libadwaita, libgtk4])
test('adw-rows', adw_rows_test, env: {'GDK_BACKEND': 'headless', 'GSK_RENDERER': 'cpu'}, timeout: 120)

adw_dialogs_test = executable('test-adw-dialogs',
  'test-adw-dialogs.c',
  include_directories: [gfx_inc, adw_inc],
  c_args: test_cargs,
  dependencies: gfx_deps_libs,
  link_with: [libadwaita, libgtk4])
test('adw-dialogs', adw_dialogs_test, env: {'GDK_BACKEND': 'headless', 'GSK_RENDERER': 'cpu'}, timeout: 120)

adw_animation_test = executable('test-adw-animation',
  'test-adw-animation.c',
  include_directories: [gfx_inc, adw_inc],
  c_args: test_cargs,
  dependencies: gfx_deps_libs + [math_dep],
  link_with: [libadwaita, libgtk4])
test('adw-animation', adw_animation_test, env: {'GDK_BACKEND': 'headless', 'GSK_RENDERER': 'cpu'}, timeout: 120)

compat_adw_part2_test = executable('compat-adw-part2',
  'compat-adw-part2.c',
  include_directories: [gfx_inc, adw_inc],
  c_args: test_cargs + ['-DDTK_ADW_COMPAT_DTK', '-Wno-deprecated-declarations'],
  dependencies: gfx_deps_libs + [math_dep],
  link_with: [libadwaita, libgtk4])
test('compat-adw-part2', compat_adw_part2_test, env: {'GDK_BACKEND': 'headless', 'GSK_RENDERER': 'cpu'},
  timeout: 120)

adw_shell_test = executable('test-adw-shell',
  'test-adw-shell.c',
  include_directories: [gfx_deps, adw_inc],
  c_args: test_cargs,
  dependencies: gfx_deps_libs,
  link_with: [libadwaita, libgtk4])
test('adw-shell', adw_shell_test, env: {'GDK_BACKEND': 'headless', 'GSK_RENDERER': 'cpu'}, timeout: 120)

keyboard_nav_test = executable('test-keyboard-nav',
  'test-keyboard-nav.c',
  include_directories: [gfx_deps, adw_inc],
  c_args: test_cargs,
  dependencies: gfx_deps_libs,
  link_with: [libadwaita, libgtk4])
test('keyboard-nav', keyboard_nav_test, env: {'GDK_BACKEND': 'headless', 'GSK_RENDERER': 'cpu'},
  timeout: 120)

animation_test = executable('test-animation',
  'test-animation.c',
  include_directories: gfx_deps + [adw_inc],
  c_args: test_cargs,
  dependencies: gfx_deps_libs,
  link_with: [libadwaita, libgtk4])
test('animation', animation_test, env: {'GDK_BACKEND': 'headless', 'GSK_RENDERER': 'cpu'},
  timeout: 120)

compat_animation_test = executable('compat-animation',
  'compat-animation.c',
  include_directories: [gfx_inc, adw_inc],
  c_args: test_cargs,
  dependencies: gfx_deps_libs,
  link_with: [libadwaita, libgtk4])
test('compat-animation', compat_animation_test,
  env: {'GDK_BACKEND': 'headless', 'GSK_RENDERER': 'cpu'}, timeout: 60)

if sys_gtk4_dep.found() and sys_adw_dep.found()
  compat_adw_sys = executable('compat-adw-shell-system-gtk4',
    'compat-adw-shell.c',
    dependencies: [sys_adw_dep],
    c_args: ['-Wall', '-Wextra'],
    build_by_default: true)
  test('compat-adw-shell-system', compat_adw_sys, timeout: 60)
  compat_adw_part2_sys = executable('compat-adw-part2-system-gtk4',
    'compat-adw-part2.c',
    dependencies: [sys_adw_dep],
    c_args: ['-Wall', '-Wextra', '-Wno-deprecated-declarations'],
    build_by_default: true)
  test('compat-adw-part2-system', compat_adw_part2_sys, timeout: 120)
  compat_animation_sys = executable('compat-animation-system-gtk4',
    'compat-animation.c',
    dependencies: [sys_adw_dep],
    c_args: ['-Wall', '-Wextra'],
    build_by_default: true)
  test('compat-animation-system', compat_animation_sys, timeout: 60)
endif
