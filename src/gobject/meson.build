# SPDX-License-Identifier: LGPL-2.1-or-later
# DTK GObject library.

if core_is_system
  gobject_dep = sys_gobject
else
  # Generic signal marshalling uses libffi to call arbitrary handler
  # signatures (any number of mixed scalar/pointer parameters).
  ffi_dep = dependency('libffi')

  gobject_lib = library(lib_name_gobject, [
      'gtype.c',
      'gtypemodule.c',
      'genums.c',
      'glib-types.c',
      'gvalue.c',
      'gsignal.c',
      'gclosure.c',
      'gobject.c',
      'gbinding.c',
      'gbindinggroup.c',
      'gsignalgroup.c',
    ],
    include_directories: inc,
    c_args: dtk_cargs + ['-DGOBJECT_COMPILATION'],
    link_args: dtk_link_args,
    dependencies: [threads_dep, ffi_dep],
    link_with: glib_lib,
    version: '0.900.0',
    soversion: '0',
    install: true)

  gobject_dep = declare_dependency(
    link_with: [gobject_lib, glib_lib],
    include_directories: inc,
    dependencies: [ffi_dep],
  )

  pkg = import('pkgconfig')
  pkg.generate(gobject_lib,
    name: 'gobject-2.0',
    filebase: 'gobject-2.0',
    description: 'DTK GObject library (GObject 2.90 compatible subset)',
    version: meson.project_version(),
    subdirs: 'glib-2.0',
    requires: ['glib-2.0'],
    requires_private: ['libffi'],
    libraries_private: ['-pthread'])

  install_subdir('gobject',
    install_dir: get_option('includedir') / 'glib-2.0')
  install_headers('glib-object.h',
    install_dir: get_option('includedir') / 'glib-2.0')
endif
