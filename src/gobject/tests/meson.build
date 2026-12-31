# SPDX-License-Identifier: LGPL-2.1-or-later
# GObject/signals/GType tests.

gobject_compat_tests = [
  'gobject',
  'gtype-compat',
  'gobject-extra',
  'signals-extra',
  'gtype-core',
]

if compat_system_glib
  foreach name : gobject_compat_tests
    exe = executable('compat-test-' + name, 'test-' + name + '.c',
      c_args: test_cargs,
      dependencies: [sys_glib, sys_gobject, sys_gio])
    test('compat-' + name, exe, timeout: 60)
  endforeach
elif not core_is_system
  foreach name : gobject_compat_tests
    exe = executable('test-' + name, 'test-' + name + '.c',
      c_args: test_cargs + ['-DDTK_GLIB_BUILD'],
      dependencies: dtk_deps)
    test(name, exe, timeout: 60)
  endforeach
elif not gio_is_system
  foreach name : gobject_compat_tests
    exe = executable('test-' + name, 'test-' + name + '.c',
      c_args: test_cargs + ['-DDTK_GIO_BUILD'],
      dependencies: dtk_deps)
    test(name, exe, timeout: 60)
  endforeach
endif
