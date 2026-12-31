# SPDX-License-Identifier: LGPL-2.1-or-later
# DTK GIO library.

if gio_is_system
  gio_dep = sys_gio
else
  gio_sources = [
    'gio-task.c',
    'gio-file.c',
    'gio-stream.c',
    'gio-action.c',
    'gio-menu.c',
    'gio-list-model.c',
    'gio-application.c',
    'gio-async.c',
    'gio-file-extra.c',
    'gio-socket.c',
    'gio-extra-core.c',
    'gio-extra-types.c',
    'gio-extra-unix.c',
    'gio-extra-credentials.c',
    'gio-datastream.c',
    'gio-extra-streams.c',
    'gio-extra-compat.c',
    'gio-extra-sockets.c',
    'gio-extra-networking.c',
    'gio-extra-extension.c',
    'gio-settings-schema.c',
    'gio-resource.c',
    'gio-settings-backend.c',
    'gio-settings.c',
    'gio-monitor.c',
    'gio-subprocess.c',
    'third_party/miniz/miniz.c',
    'third_party/shims/deflate_decompress.c',
    'third_party/libdeflate/lib/zlib_decompress.c',
    'third_party/libdeflate/lib/gzip_decompress.c',
    'third_party/libdeflate/lib/adler32.c',
    'third_party/libdeflate/lib/crc32.c',
    'third_party/libdeflate/lib/utils.c',
    'third_party/shims/arm_cpu_features.c',
    'third_party/shims/x86_cpu_features.c',
  ]
  gio_cargs_extra = [
    '-DMINIZ_NO_ARCHIVE_APIS',
    '-DMINIZ_NO_STDIO',
    '-DMINIZ_NO_TIME',
    '-DMINIZ_NO_ZLIB_COMPATIBLE_NAMES',
  ]
  gio_extra_deps = []
  gio_pc_requires_private = []
  gio_pc_libraries_private = ['-pthread']
  if tls_backend == 'gnutls'
    gio_sources += ['gio-tls-gnutls.c']
    gio_cargs_extra += ['-DDTK_ENABLE_TLS=1']
    gio_extra_deps += [gnutls_dep]
    gio_pc_requires_private += ['gnutls']
  elif tls_backend == 'mbedtls'
    gio_sources += ['gio-tls-mbedtls.c']
    gio_cargs_extra += ['-DDTK_ENABLE_TLS=1']
    gio_extra_deps += mbedtls_deps
    gio_pc_requires_private += mbedtls_pc_requires
    gio_pc_libraries_private += mbedtls_pc_libs_private
  endif
  if core_is_system
    # Stage only DTK's gio/ headers so `#include <glib.h>` resolves to the
    # system GLib/GObject headers while `#include <gio/gio.h>` picks DTK GIO.
    # gio-extra.h has a DTK_GIO_SYSTEM_CORE guard for core-owned types.
    gio_stage_rel = 'dtk-gio-include'
    gio_stage = join_paths(meson.current_build_dir(), gio_stage_rel)
    run_command('rm', '-rf', gio_stage, check: true)
    run_command('mkdir', '-p', gio_stage, check: true)
    run_command('ln', '-s', join_paths(meson.current_source_dir(), 'gio'),
                join_paths(gio_stage, 'gio'), check: true)
    run_command('ln', '-s', join_paths(meson.current_source_dir(), 'gio-extra.h'),
                join_paths(gio_stage, 'gio-extra.h'), check: true)
    gio_staged_inc = include_directories(gio_stage_rel)
    gio_build_inc = gio_staged_inc
    gio_cargs = dtk_cargs + gio_cargs_extra + ['-DGIO_COMPILATION', '-DGLIB_COMPILATION', '-DDTK_GIO_SYSTEM_CORE=1']
    gio_lib_deps = [threads_dep, sys_glib, sys_gobject] + gio_extra_deps
    gio_link_with = []
  else
    gio_build_inc = inc
    gio_cargs = dtk_cargs + gio_cargs_extra + ['-DGIO_COMPILATION']
    gio_lib_deps = [threads_dep] + gio_extra_deps
    gio_link_with = [gobject_lib, glib_lib]
  endif
  gio_lib = library(lib_name_gio, gio_sources,
    include_directories: gio_build_inc,
    c_args: gio_cargs,
    link_args: dtk_link_args,
    dependencies: gio_lib_deps,
    link_with: gio_link_with,
    version: '0.900.0',
    soversion: '0',
    install: true)

  if core_is_system
    gio_dep = declare_dependency(
      link_with: gio_lib,
      include_directories: gio_staged_inc,
      compile_args: ['-DDTK_GIO_SYSTEM_CORE=1'],
      dependencies: [sys_glib, sys_gobject],
    )
  else
    gio_dep = declare_dependency(
      link_with: [gio_lib, gobject_lib, glib_lib],
      include_directories: inc,
    )
  endif

  pkg = import('pkgconfig')
  gio_pc_variables = []
  foreach t : [['glib_compile_schemas', 'glib-compile-schemas'], ['glib_compile_resources', 'glib-compile-resources'], ['gio', 'gio'], ['gio_querymodules', 'gio-querymodules'], ['gresource', 'gresource'], ['gsettings', 'gsettings']]
    prog = find_program(t[1], required: false)
    if prog.found()
      gio_pc_variables += t[0] + '=' + prog.full_path()
    endif
  endforeach
  pkg.generate(gio_lib,
    name: 'gio-2.0',
    filebase: 'gio-2.0',
    description: 'DTK GIO library (GIO 2.90 compatible subset)',
    version: meson.project_version(),
    subdirs: 'glib-2.0',
    requires: ['glib-2.0', 'gobject-2.0'],
    requires_private: gio_pc_requires_private,
    variables: gio_pc_variables,
    uninstalled_variables: gio_pc_variables,
    libraries_private: gio_pc_libraries_private)
  pkg.generate(gio_lib,
    name: 'GIO unix specific APIs',
    filebase: 'gio-unix-2.0',
    description: 'DTK GIO Unix API compatibility',
    version: meson.project_version(),
    subdirs: 'glib-2.0',
    requires: ['gio-2.0', 'gobject-2.0'])

  if not core_is_system
    install_subdir('gio',
      install_dir: get_option('includedir') / 'glib-2.0')
    install_headers('gio-extra.h',
      install_dir: get_option('includedir') / 'glib-2.0')
  endif
endif
