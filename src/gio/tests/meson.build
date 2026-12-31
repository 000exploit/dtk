# SPDX-License-Identifier: LGPL-2.1-or-later
# GIO tests.

gio_compat_tests = [
  'gio',
  'gio-extra',
  'gio-socket',
  'gio-actions',
  'gio-application',
  'glistmodel',
  'streams',
  'gsettings',
  'gresource',
  'gfilemonitor',
  'subprocess',
  'gio-core',
  'gio-unix-extra',
]

if compat_system_glib
  sys_gio_unix = dependency('gio-unix-2.0')
  foreach name : gio_compat_tests
    exe = executable('compat-test-' + name, 'test-' + name + '.c',
      c_args: test_cargs,
      dependencies: [sys_glib, sys_gobject, sys_gio, sys_gio_unix])
    test('compat-' + name, exe, timeout: 60)
  endforeach
elif not core_is_system
  foreach name : gio_compat_tests
    exe = executable('test-' + name, 'test-' + name + '.c',
      c_args: test_cargs + ['-DDTK_GLIB_BUILD'],
      dependencies: dtk_deps)
    test(name, exe, timeout: 60)
  endforeach
  settings_xml = executable('test-gsettings-xml', 'test-gsettings-xml.c',
    c_args: test_cargs,
    dependencies: dtk_deps)
  test('settings-xml', settings_xml, timeout: 60)
  gio_compat_test = executable('test-gio-compat', 'test-gio-compat.c',
    c_args: test_cargs,
    dependencies: dtk_deps)
  test('gio-compat', gio_compat_test, timeout: 60)
  tls_test_cargs = test_cargs + ['-DDTK_GLIB_BUILD',
    '-DDTK_TLS_FIXTURE_DIR="@0@"'.format(join_paths(meson.current_source_dir(), 'tls-fixtures'))]
  if tls_enabled
    tls_test_cargs += ['-DDTK_ENABLE_TLS']
    if tls_backend == 'gnutls'
      tls_test_cargs += ['-DDTK_TLS_BACKEND_GNUTLS']
    elif tls_backend == 'mbedtls'
      tls_test_cargs += ['-DDTK_TLS_BACKEND_MBEDTLS']
    endif
  endif
  tls_test = executable('test-gio-tls', 'test-gio-tls.c',
    c_args: tls_test_cargs,
    dependencies: dtk_deps)
  if tls_enabled
    test('tls', tls_test, timeout: 90)
  endif
elif not gio_is_system
  foreach name : gio_compat_tests
    exe = executable('test-' + name, 'test-' + name + '.c',
      c_args: test_cargs + ['-DDTK_GIO_BUILD'],
      dependencies: dtk_deps)
    test(name, exe, timeout: 60)
  endforeach
  tls_test_cargs = test_cargs + ['-DDTK_GIO_BUILD',
    '-DDTK_TLS_FIXTURE_DIR="@0@"'.format(join_paths(meson.current_source_dir(), 'tls-fixtures'))]
  if tls_enabled
    tls_test_cargs += ['-DDTK_ENABLE_TLS']
    if tls_backend == 'gnutls'
      tls_test_cargs += ['-DDTK_TLS_BACKEND_GNUTLS']
    elif tls_backend == 'mbedtls'
      tls_test_cargs += ['-DDTK_TLS_BACKEND_MBEDTLS']
    endif
  endif
  tls_test = executable('test-gio-tls', 'test-gio-tls.c',
    c_args: tls_test_cargs,
    dependencies: dtk_deps)
  if tls_enabled
    test('tls', tls_test, timeout: 90)
  endif
endif
