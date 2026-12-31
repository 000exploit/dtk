# SPDX-License-Identifier: LGPL-2.1-or-later
# GLib core tests (shared compatibility tests live in this subsystem).

glib_compat_tests = [
  'glib',
  'glib-extra',
  'gmain-fd',
  'uri',
  'gvariant-extra',
  'gmarkup',
  'gnome-apis',
  'threads',
  'bluez-compat',
  'source-destroy',
]

if compat_system_glib
  foreach name : glib_compat_tests
    exe = executable('compat-test-' + name, 'test-' + name + '.c',
      c_args: test_cargs,
      dependencies: [sys_glib, sys_gobject, sys_gio])
    test('compat-' + name, exe, timeout: 60)
  endforeach
elif not core_is_system
  foreach name : glib_compat_tests
    exe = executable('test-' + name, 'test-' + name + '.c',
      c_args: test_cargs + ['-DDTK_GLIB_BUILD'],
      dependencies: dtk_deps)
    test(name, exe, timeout: 60)
  endforeach
  extra = executable('test-dtk-extra', 'test-dtk-extra.c',
    c_args: test_cargs,
    dependencies: dtk_deps)
  test('dtk-extra', extra, timeout: 60)
  variant_dtk = executable('test-gvariant-dtk', 'test-gvariant-dtk.c',
    c_args: test_cargs,
    dependencies: dtk_deps)
  test('gvariant-dtk', variant_dtk, timeout: 60)
  hardening = executable('test-hardening', 'test-hardening.c',
    c_args: test_cargs,
    dependencies: dtk_deps)
  test('hardening', hardening, timeout: 60)
  endian = executable('test-endian', 'test-endian.c',
    c_args: test_cargs,
    dependencies: dtk_deps)
  test('endian', endian, timeout: 60)
elif not gio_is_system
  foreach name : glib_compat_tests
    exe = executable('test-' + name, 'test-' + name + '.c',
      c_args: test_cargs + ['-DDTK_GIO_BUILD'],
      dependencies: dtk_deps)
    test(name, exe, timeout: 60)
  endforeach
endif
