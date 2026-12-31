# SPDX-License-Identifier: LGPL-2.1-or-later
# DTK GLib core library.

if core_is_system
  glib_dep = sys_glib
else
  glib_sources = [
      'glib.c',
      'gmain.c',
      'gthread.c',
      'gutils.c',
      'gchecksum.c',
      'goption.c',
      'gkeyfile.c',
      'gvariant.c',
      'gregex.c',
      'glib-extra-misc.c',
      'glib-extra-convert.c',
      'glib-extra-uri.c',
      'glib-extra-markup.c',
      'gsequence.c',
    ]
  glib_link_args = dtk_link_args
  glib_deps = [threads_dep]
  glib_private_libs = ['-pthread']
  if sysprof_enabled
    glib_sources += ['dtk-profiler.c']
    glib_deps += [sysprof_dep]
    # Keep the statically linked sysprof-capture symbols out of the public
    # libglib ABI; all DTK code goes through the private dtk_profiler_* wrapper.
    glib_link_args += ['-Wl,--exclude-libs,libsysprof-capture-4.a']
    glib_private_libs += ['-lsysprof-capture-4']
  endif

  glib_lib = library(lib_name_glib, glib_sources,
    include_directories: inc,
    c_args: dtk_cargs + ['-DGLIB_COMPILATION'],
    link_args: glib_link_args,
    dependencies: glib_deps,
    version: '0.900.0',
    soversion: '0',
    install: true)

  if sysprof_enabled
    glib_dep = declare_dependency(
      link_with: glib_lib,
      include_directories: inc,
      dependencies: [sysprof_dep],
    )
  else
    glib_dep = declare_dependency(
      link_with: glib_lib,
      include_directories: inc,
    )
  endif

  pkg = import('pkgconfig')
  glib_pc_variables = []
  foreach t : [['glib_genmarshal', 'glib-genmarshal'], ['gobject_query', 'gobject-query'], ['glib_mkenums', 'glib-mkenums']]
    prog = find_program(t[1], required: false)
    if prog.found()
      glib_pc_variables += t[0] + '=' + prog.full_path()
    endif
  endforeach
  pkg.generate(glib_lib,
    name: 'glib-2.0',
    filebase: 'glib-2.0',
    description: 'DTK GLib core library (GLib 2.90 compatible subset)',
    version: meson.project_version(),
    subdirs: 'glib-2.0',
    variables: glib_pc_variables,
    uninstalled_variables: glib_pc_variables,
    libraries_private: glib_private_libs)
  pkg.generate(glib_lib,
    name: 'GModule',
    filebase: 'gmodule-2.0',
    description: 'DTK GModule compatibility (symbols live in libglib-2.0)',
    version: meson.project_version(),
    subdirs: 'glib-2.0',
    requires: ['glib-2.0'],
    libraries_private: ['-Wl,--export-dynamic'])
  pkg.generate(glib_lib,
    name: 'GModule',
    filebase: 'gmodule-no-export-2.0',
    description: 'DTK GModule compatibility (symbols live in libglib-2.0)',
    version: meson.project_version(),
    subdirs: 'glib-2.0',
    requires: ['glib-2.0'])
  pkg.generate(glib_lib,
    name: 'GThread',
    filebase: 'gthread-2.0',
    description: 'DTK GThread compatibility (symbols live in libglib-2.0)',
    version: meson.project_version(),
    subdirs: 'glib-2.0',
    requires: ['glib-2.0'],
    libraries_private: ['-pthread'])

  install_subdir('glib',
    install_dir: get_option('includedir') / 'glib-2.0')
  install_headers('glib.h', 'glib-extra.h', 'gmodule.h', 'glib-unix.h',
    install_dir: get_option('includedir') / 'glib-2.0')
endif
