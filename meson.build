# SPDX-License-Identifier: LGPL-2.1-or-later
project('dtk-glib', 'c',
  version: '2.90.0',
  license: 'LGPL-2.1-or-later',
  meson_version: '>= 0.63.0',
  default_options: [
    'c_std=gnu17',
    'optimization=3',
    'warning_level=1',
    'b_lto=false',
    'default_library=both',
  ])

vapi_datadir = get_option('datadir') / 'vala' / 'vapi'
vapi_installed_vapidir = vapi_datadir
if not vapi_datadir.startswith('/')
  vapi_installed_vapidir = '${prefix}/' + vapi_datadir
endif

cc = meson.get_compiler('c')
# GNU ifunc attribute support is probed because some cross toolchains
# (e.g. GCC/Clang targeting *-linux-musl) reject it even on ELF Linux.
# Native builds also verify runtime resolution: static musl on aarch64
# accepts the attribute at compile time but leaves its PLT entries unresolved.
dtk_ifunc_supported = false
if host_machine.cpu_family() == 'aarch64' or host_machine.cpu_family() == 'x86_64'
  dtk_ifunc_supported = cc.compiles('''
    static int dtk_ifunc_impl(void) { return 1; }
    static int (*dtk_ifunc_resolve(void))(void) { return dtk_ifunc_impl; }
    int dtk_ifunc_probe(void) __attribute__((ifunc("dtk_ifunc_resolve")));
    ''',
    args: ['-Werror'],
    name: 'GNU ifunc attribute')
endif
# Non-glibc C libraries (musl, bionic) may accept the attribute at compile
# time but not resolve static IRELATIVE relocations at runtime, leaving PLT
# self-loops. Restrict ifunc to glibc toolchains; musl uses compile-time ISA
# selection (NEON/SSE2 baseline) instead.
if dtk_ifunc_supported and cc.get_define('__GLIBC__') == ''
  dtk_ifunc_supported = false
endif
if dtk_ifunc_supported and meson.can_run_host_binaries()
  dtk_ifunc_run = cc.run('''
    static int dtk_ifunc_impl(void) { return 42; }
    static int (*dtk_ifunc_resolve(void))(void) { return dtk_ifunc_impl; }
    int dtk_ifunc_probe(void) __attribute__((ifunc("dtk_ifunc_resolve")));
    int main(void) { return dtk_ifunc_probe() == 42 ? 0 : 1; }
    ''',
    args: ['-Werror'],
    name: 'GNU ifunc runtime resolution')
  if dtk_ifunc_run.compiled() and dtk_ifunc_run.returncode() == 0
    dtk_ifunc_supported = true
  else
    dtk_ifunc_supported = false
  endif
endif
if dtk_ifunc_supported
  add_project_arguments('-DDTK_ARCH_HAVE_IFUNC=1', language: 'c')
endif
threads_dep = dependency('threads')
ffi_dep = dependency('libffi')

compat_system_glib = get_option('compat_system_glib')
core_backend = get_option('core-backend')
gio_backend = get_option('gio-backend')

# Two installed-library naming profiles. C API, headers, include directories
# and pkg-config file/package names are identical in both; only installed
# library basenames/SONAMEs (and .pc Libs) change.
if get_option('library-names') == 'dtk'
  lib_name_glib = 'dlib-2.0'
  lib_name_gobject = 'dobject-2.0'
  lib_name_gio = 'dio-2.0'
  lib_name_gtk = 'dtk-4'
  lib_name_vte = 'vte-2.91-dtk4'
else
  lib_name_glib = 'glib-2.0'
  lib_name_gobject = 'gobject-2.0'
  lib_name_gio = 'gio-2.0'
  lib_name_gtk = 'gtk-4'
  lib_name_vte = 'vte-2.91-gtk4'
endif

tls_enabled = false
tls_backend = 'none'
tls_opt = get_option('tls')
gnutls_dep = disabler()
mbedtls_deps = []
mbedtls_pc_requires = []
mbedtls_pc_libs_private = []

if compat_system_glib
  inc = include_directories()
else
  if core_backend == 'dtk' and gio_backend == 'system'
    error('Unsupported backend combination: -Dcore-backend=dtk with -Dgio-backend=system is not supported. ' +
          'System libgio-2.0 is built against upstream GLib/GObject ABI; use -Dcore-backend=system ' +
          '-Dgio-backend=system (system-core) or keep -Dgio-backend=dtk.')
  endif
  core_is_system = (core_backend == 'system')
  gio_is_system = (gio_backend == 'system')
  if gio_is_system
    if tls_opt != 'disabled'
      error('-Dtls requires DTK GIO (gio-backend=dtk)')
    endif
  else
    if tls_opt == 'gnutls' or tls_opt == 'auto'
      gnutls_dep = dependency('gnutls', required: tls_opt == 'gnutls')
      if gnutls_dep.found()
        tls_enabled = true
        tls_backend = 'gnutls'
      endif
    endif
    if tls_opt == 'mbedtls' or (tls_opt == 'auto' and not tls_enabled)
      # Prefer the upstream pkg-config names (mbedtls/mbedx509/mbedcrypto),
      # then distro-suffixed names (mbedtls-3/...), then a compiler/link probe.
      _mbed_found = false
      foreach _names : [['mbedtls', 'mbedx509', 'mbedcrypto'],
                        ['mbedtls-3', 'mbedx509-3', 'mbedcrypto-3']]
        if not _mbed_found
          _d1 = dependency(_names[0], required: false)
          if _d1.found()
            _d2 = dependency(_names[1], required: false)
            _d3 = dependency(_names[2], required: false)
            if _d2.found() and _d3.found()
              mbedtls_deps = [_d1, _d2, _d3]
              mbedtls_pc_requires = _names
              _mbed_found = true
            endif
          endif
        endif
      endforeach
      if not _mbed_found
        _mbed_libs = []
        foreach _lib : ['mbedtls', 'mbedx509', 'mbedcrypto']
          _l = cc.find_library(_lib, required: false)
          if _l.found()
            _mbed_libs += _l
          endif
        endforeach
        _mbed_code = '''#include <mbedtls/ssl.h>
#include <mbedtls/version.h>
int main(void) { char s[32]; mbedtls_version_get_string(s); return s[0] == 0; }
'''
        if _mbed_libs.length() == 3
          _mbed_args = []
          _mbed_ok = cc.links(_mbed_code, dependencies: _mbed_libs, args: _mbed_args)
          if not _mbed_ok
            _mbed_args = ['-I/usr/include/mbedtls3']
            _mbed_ok = cc.links(_mbed_code, dependencies: _mbed_libs,
              args: _mbed_args)
          endif
          if _mbed_ok
            mbedtls_deps = [declare_dependency(dependencies: _mbed_libs,
              compile_args: _mbed_args)]
            mbedtls_pc_libs_private = ['-lmbedtls', '-lmbedx509', '-lmbedcrypto']
            _mbed_found = true
          endif
        endif
      endif
      if _mbed_found
        tls_enabled = true
        tls_backend = 'mbedtls'
        message('DTK TLS backend: mbedTLS')
      elif tls_opt == 'mbedtls'
        error('-Dtls=mbedtls requires mbedTLS (pkg-config mbedtls/mbedx509/mbedcrypto, mbedtls-3, or libmbedtls/mbedx509/mbedcrypto + headers)')
      endif
    endif
  endif
  if core_is_system
    # Do not put DTK core headers ahead of system headers.
    inc = include_directories()
  else
    inc = include_directories('src/glib', 'src/gobject', 'src/gio')
  endif
endif

dtk_cargs = [
  '-Wall', '-Wextra',
  '-Wstrict-prototypes', '-Wmissing-prototypes',
  '-Wpointer-arith', '-Wformat=2',
  '-D_GNU_SOURCE',
  '-fvisibility=hidden',
  '-ffunction-sections', '-fdata-sections',
]
# Internal profiler header lives in src/glib; for system-core builds search it
# after system includes so <glib.h> resolves to the host unchanged. All-dtk
# builds already put src/glib ahead via include_directories(); adding the same
# path as -idirafter there makes GCC drop the earlier -I entry, which breaks
# all-dtk builds with dependencies (FreeType/HarfBuzz/Fontconfig) that pull in
# system glib-2.0 CFLAGS.
if core_backend == 'system' or compat_system_glib
  dtk_cargs += ['-idirafter', join_paths(meson.current_source_dir(), 'src', 'glib')]
endif
dtk_link_args = ['-Wl,--gc-sections', '-Wl,--as-needed']
if get_option('hardening')
  dtk_cargs += [
    '-fstack-protector-strong',
    '-fstack-clash-protection',
    '-fno-common',
    '-U_FORTIFY_SOURCE', '-D_FORTIFY_SOURCE=3',
  ]
  dtk_link_args += ['-Wl,-z,relro', '-Wl,-z,now', '-Wl,-z,noexecstack']
endif
test_cargs = ['-Wall', '-Wextra', '-D_GNU_SOURCE']
if get_option('hardening')
  test_cargs += ['-fstack-protector-strong', '-fno-common']
endif

run_tests = get_option('tests')

sysprof_opt = get_option('sysprof')
sysprof_tool_opt = get_option('sysprof-tool')
sysprof_enabled = false
sysprof_tool_enabled = false

if compat_system_glib
  if get_option('sysprof').enabled()
    error('-Dsysprof=enabled requires -Dcore-backend=dtk (the profiler writer lives in DTK libglib)')
  endif
  # Legacy mode: compile and run only the shared compatibility tests against
  # the host GLib/GObject/GIO, without building any DTK library or module.
  sys_glib = dependency('glib-2.0')
  sys_gobject = dependency('gobject-2.0')
  sys_gio = dependency('gio-2.0')
  if run_tests
    subdir('src/glib/tests')
    subdir('src/gobject/tests')
    subdir('src/gio/tests')
  endif
else
  if core_is_system
    sys_glib = dependency('glib-2.0')
    sys_gobject = dependency('gobject-2.0')
    if gio_is_system
      sys_gio = dependency('gio-2.0')
    endif
  endif

  # Optional Sysprof capture instrumentation (internal profiler in libglib).
  # Disabled by default: no dependency, no code, no symbols.  Requires the DTK
  # core backend because the single capture writer lives in libglib.
  if core_is_system
    if sysprof_opt.enabled()
      error('-Dsysprof=enabled requires -Dcore-backend=dtk (the profiler writer lives in DTK libglib)')
    endif
  elif sysprof_opt.disabled()
    sysprof_enabled = false
  elif sysprof_opt.enabled()
    sysprof_dep = dependency('sysprof-capture-4', required: true)
    sysprof_enabled = true
  else
    sysprof_dep = dependency('sysprof-capture-4', required: false)
    sysprof_enabled = sysprof_dep.found()
  endif
  if sysprof_enabled
    dtk_cargs += ['-DDTK_ENABLE_SYSPROF=1']
    message('DTK sysprof instrumentation enabled (sysprof-capture-4 @0@)'.format(sysprof_dep.version()))
  endif
  if sysprof_tool_opt.enabled()
    sysprof_tool_dep = dependency('sysprof-capture-4', required: true)
    sysprof_tool_enabled = true
  elif sysprof_tool_opt.auto() and sysprof_enabled
    sysprof_tool_dep = sysprof_dep
    sysprof_tool_enabled = true
  endif
  if sysprof_tool_enabled
    message('DTK sysprof tool (dtk-sysprof) enabled')
  endif

  subdir('src/glib')
  subdir('src/gobject')
  subdir('src/gio')

  if core_is_system and not gio_is_system
    # DTK GIO headers must win over the system gio/ headers that live in the
    # same glib-2.0 include directory.
    dtk_deps = [gio_dep, glib_dep, gobject_dep]
  else
    dtk_deps = [glib_dep, gobject_dep, gio_dep]
  endif

  if run_tests
    subdir('src/glib/tests')
    subdir('src/gobject/tests')
    subdir('src/gio/tests')
  endif

  if not compat_system_glib and core_is_system
    # Modules compiled against host system GLib/GObject need a few DTK
    # convenience shims; keep the DTK GIO/core build above unshimmed.
    dtk_cargs += [
      '-DG_MUTEX_INIT={ NULL }',
      '-include', join_paths(meson.current_source_dir(), 'src', 'tools', 'system-core-compat.h'),
    ]
    test_cargs += [
      '-Dg_unlink=unlink',
      '-include', join_paths(meson.current_source_dir(), 'src', 'tools', 'system-core-compat.h'),
    ]
    if gio_is_system
      dtk_cargs += ['-DDTK_SYSTEM_GIO=1']
      test_cargs += ['-DDTK_SYSTEM_GIO=1']
    endif
  endif

  subdir('src/fonts')

  if sysprof_tool_enabled
    dtk_sysprof = executable('dtk-sysprof',
      'src/tools/dtk-sysprof.c',
      include_directories: inc,
      c_args: dtk_cargs,
      link_args: dtk_link_args,
      dependencies: dtk_deps + [sysprof_tool_dep],
      install: true)
  endif

  if get_option('graphics')
    math_dep = cc.find_library('m', required: true)
    # Public/include roots for the graphics stack. Each directory mirrors an
    # installed include prefix fragment (src/gtk -> <gtk/...>,
    # src/gsk/svg -> <gtk/svg/...>, src/adw -> <adwaita.h> + <adw/...>).
    gfx_inc = include_directories(
      'src/gtk', 'src/gdk', 'src/gsk', 'src/gsk/svg',
      'src/shell', 'src/osk', 'src/pango', 'src/arch')
    gfx_src_inc = include_directories('src/gsk/paint')
    adw_inc = include_directories('src/adw')
    gfx_deps = [gfx_inc, gfx_src_inc]
    gfx_deps_libs = dtk_deps + [math_dep, threads_dep, ffi_dep, dtk_fonts_dep]
    gfx_backend_deps = []
    gfx_backend_cargs = []
    gfx_backend_sources = []
    gfx_backend_inc = []
    _gtk4_private_libs = ['-lm', '-pthread', '-lffi']
    sys_gtk4_dep = dependency('gtk4', required: false)
    sys_adw_dep = dependency('libadwaita-1', required: false)

    subdir('src/gsk')
    subdir('src/gdk')
    subdir('src/shell')
    subdir('src/osk')
    subdir('src/gtk')
    subdir('src/adw')

    if get_option('docs')
      alias_target('dtk-docs', dtk_gtk_doc_t, dtk_adw_doc_t)
    endif

    # Cross-subsystem profiling harness (source lives in src/tools).
    # With default_library=both the static half is linked directly; static-only
    # and shared-only builds link the sole target.
    if get_option('default_library') == 'both'
      _libadwaita_link = libadwaita.get_static_lib()
    else
      _libadwaita_link = libadwaita
    endif
    dtk_perf = executable('dtk-perf',
      'src/tools/dtk-perf.c',
      include_directories: gfx_deps + [adw_inc],
      c_args: dtk_cargs,
      dependencies: gfx_deps_libs,
      link_with: [_libadwaita_link, gtk_internal, gdk_internal,
                  gsk_internal, paint_internal])

    if run_tests
      subdir('src/gdk/tests')
      subdir('src/gsk/tests')
      subdir('src/gsk/svg/tests')
      subdir('src/gtk/tests')
      subdir('src/adw/tests')
      if shell_enabled
        subdir('src/shell/tests')
      endif
      if osk_enabled
        subdir('src/osk/tests')
      endif
    endif
  elif get_option('wayland')
    # GDK is disabled, but keep the standalone internal Wayland transport
    # available when explicitly requested (-Dwayland=true).
    subdir('src/gdk/wayland')
  endif

  if sysprof_tool_enabled and run_tests
    subdir('src/tools/tests')
  endif

  if get_option('vte')
    if not get_option('graphics')
      warning('vte=true requires graphics=true; skipping the VTE compatibility library')
    else
      subdir('src/vte')
    endif
  endif
  if get_option('sourceview')
    if not get_option('graphics')
      warning('sourceview=true requires graphics=true; skipping the GtkSourceView compatibility library')
    else
      subdir('src/sourceview')
    endif
  endif
  if get_option('media')
    subdir('src/media')
  endif
  subdir('src/vala')

  # ---------------------------------------------------------------------
  # Optional real gtk-doc target (-Ddocs=true).  No documentation tree is
  # committed: headers are the single source of truth and the tiny main XML
  # files are generated into the build directory at configure time.
  # ---------------------------------------------------------------------
  if get_option('docs')
    gtkdoc_py = import('python').find_installation('python3')
    gtkdoc_abs_build = meson.current_build_dir()
    gtkdoc_src = meson.current_source_dir()

    _docs_core_args = [
      '--module=dtk-core',
      '--book-id=dtk-core',
      '--title=DTK Core Reference',
      '--out-dir=' + join_paths(gtkdoc_abs_build, 'gtkdoc', 'core'),
      '--stamp=' + join_paths(gtkdoc_abs_build, 'gtkdoc', 'dtk-core-doc.stamp'),
      '--src-dir=' + join_paths(gtkdoc_src, 'src', 'glib'),
      '--src-dir=' + join_paths(gtkdoc_src, 'src', 'gobject'),
      '--src-dir=' + join_paths(gtkdoc_src, 'src', 'gio'),
      '--chapter=GLib=glib',
      '--chapter=GObject=glib-object',
      '--chapter=GIO=gio',
      '--ignore-headers=glib',
      '--ignore-headers=gobject',
      '--ignore-headers=gobject-private.h',
      '--ignore-headers=gio-private.h',
      '--ignore-headers=gio-settings-private.h',
      '--ignore-headers=dtk-profiler.h',
    ]
    dtk_core_doc_t = custom_target('dtk-core-doc-stamp',
      output: 'dtk-core-doc.stamp',
      command: [gtkdoc_py, files('src/tools/gtkdoc-build.py')] + _docs_core_args,
      build_by_default: false,
      build_always_stale: true)
    alias_target('dtk-core-doc', dtk_core_doc_t)

    if get_option('wayland')
      _docs_wl_args = [
        '--module=dtk-wayland',
        '--book-id=dtk-wayland',
        '--title=DTK Wayland Client',
        '--out-dir=' + join_paths(gtkdoc_abs_build, 'gtkdoc', 'wayland'),
        '--stamp=' + join_paths(gtkdoc_abs_build, 'gtkdoc', 'dtk-wayland-doc.stamp'),
        '--src-dir=' + join_paths(gtkdoc_src, 'src', 'gdk', 'wayland'),
        '--chapter=Wayland Client=dtk-wayland',
        '--ignore-headers=dtw-wire.h',
      ]
      dtk_wayland_doc_t = custom_target('dtk-wayland-doc-stamp',
        output: 'dtk-wayland-doc.stamp',
        command: [gtkdoc_py, files('src/tools/gtkdoc-build.py')] + _docs_wl_args,
        build_by_default: false,
        build_always_stale: true)
      alias_target('dtk-wayland-doc', dtk_wayland_doc_t)
      _docs_targets = [dtk_core_doc_t, dtk_wayland_doc_t]
    else
      _docs_targets = [dtk_core_doc_t]
    endif

    if get_option('graphics')
      _docs_targets += dtk_gtk_doc_t
    endif
    if get_option('vte') and get_option('graphics')
      _docs_targets += dtk_vte_doc_t
    endif
    if get_option('media')
      _docs_targets += dtk_media_doc_t
    endif
    alias_target('docs', _docs_targets)
  endif

endif
