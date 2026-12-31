# SPDX-License-Identifier: LGPL-2.1-or-later
#
# libvte-2.91-gtk4 compatibility library built on DTK GTK4 and libvterm.
#
# The vendored libvterm sources (MIT, see libvterm/LICENSE) are compiled into
# an internal hidden static library; all public VTE symbols use _VTE_PUBLIC
# (default visibility) while everything else stays hidden.

vte_inc = include_directories('include')
vte_src_inc = include_directories('src')
vte_vterm_inc = include_directories('libvterm/include')
vte_math_dep = cc.find_library('m', required: true)
vte_pcre2_dep = dependency('libpcre2-8', required: false)
vte_extra_deps = [vte_math_dep]
vte_extra_cargs = []
if vte_pcre2_dep.found()
  vte_extra_deps += [vte_pcre2_dep]
  vte_extra_cargs += ['-DHAVE_PCRE2']
endif

vte_libvterm_cargs = [
  '-fvisibility=hidden',
  '-fno-strict-aliasing',
  '-O3',
  '-Wno-unused-but-set-variable',
]
if cc.get_id() == 'gcc'
  vte_libvterm_cargs += ['-Wno-maybe-uninitialized']
endif
vte_libvterm = static_library('vte-libvterm',
  [
    'libvterm/src/encoding.c',
    'libvterm/src/keyboard.c',
    'libvterm/src/mouse.c',
    'libvterm/src/parser.c',
    'libvterm/src/pen.c',
    'libvterm/src/screen.c',
    'libvterm/src/state.c',
    'libvterm/src/unicode.c',
    'libvterm/src/vterm.c',
  ],
  include_directories: vte_vterm_inc,
  c_args: vte_libvterm_cargs,
  pic: true,
  install: false)

vte_sources = [
  'src/vte-enums.c',
  'src/vteglobals.c',
  'src/vtepty.c',
  'src/vte-render.c',
  'src/vte-regex.c',
  'src/vte-termprops.c',
  'src/vte-sixel.c',
  'src/vte-terminal.c',
]

libvte_gtk4 = library(lib_name_vte,
  vte_sources,
  include_directories: [vte_inc, vte_src_inc, vte_vterm_inc, gfx_inc],
  c_args: dtk_cargs + ['-DVTE_COMPILATION'] + vte_extra_cargs,
  link_args: dtk_link_args,
  dependencies: [dtk_deps] + vte_extra_deps,
  link_with: [libgtk4, vte_libvterm],
  version: '0',
  install: true)

# Primary pkg-config file libvte-2.91-gtk4.pc (task spelling; Meson tracks
# this one for the library target) plus the upstream canonical
# vte-2.91-gtk4.pc alias (generated through pkg.generate as well so both
# installed and meson-uninstalled trees expose it to apps like GNOME Console).
_vte_pc_requires = ['gtk4 >= 4.24.0', 'gio-2.0 >= 2.72.0']
if vte_pcre2_dep.found()
  _vte_pc_requires += ['libpcre2-8']
endif
pkg.generate(libvte_gtk4,
  name: 'vte',
  description: 'VTE widget for GTK+ 4.0 (DTK source-compatible implementation)',
  version: '0.84.3',
  filebase: 'libvte-2.91-gtk4',
  subdirs: 'vte-2.91-gtk4',
  requires: _vte_pc_requires,
  libraries_private: ['-lm'])
pkg.generate(libvte_gtk4,
  name: 'vte',
  description: 'VTE widget for GTK+ 4.0 (DTK source-compatible implementation)',
  version: '0.84.3',
  filebase: 'vte-2.91-gtk4',
  subdirs: 'vte-2.91-gtk4',
  requires: _vte_pc_requires,
  libraries_private: ['-lm'])

# Canonical upstream include layout (include/vte-2.91-gtk4/vte) plus the
# historical include/vte-2.91/vte spelling for convenience.
install_subdir('include/vte',
  install_dir: get_option('includedir') / 'vte-2.91-gtk4')
install_subdir('include/vte',
  install_dir: get_option('includedir') / 'vte-2.91')

if run_tests
  test_vte_terminal = executable('test-vte-terminal',
    'tests/test-vte-terminal.c',
    include_directories: [vte_inc, gfx_inc],
    c_args: test_cargs + ['-Wno-deprecated-declarations'],
    dependencies: [dtk_deps] + vte_extra_deps,
    link_with: [libvte_gtk4, libgtk4])
  test('vte-terminal', test_vte_terminal,
    env: {'GDK_BACKEND': 'headless', 'GSK_RENDERER': 'cpu'}, timeout: 90)

  test_vte_compact_layout = executable('test-vte-compact-layout',
    'tests/test-vte-compact-layout.c',
    include_directories: [vte_inc, gfx_inc, adw_inc],
    c_args: test_cargs + ['-Wno-deprecated-declarations'],
    dependencies: [dtk_deps] + vte_extra_deps,
    link_with: [libvte_gtk4, libadwaita, libgtk4])
  test('vte-compact-layout', test_vte_compact_layout,
    env: {'GDK_BACKEND': 'headless', 'GSK_RENDERER': 'cpu'}, timeout: 60)

  test_vte_pty = executable('test-vte-pty',
    'tests/test-vte-pty.c',
    include_directories: [vte_inc, gfx_inc],
    c_args: test_cargs + ['-Wno-deprecated-declarations'],
    dependencies: [dtk_deps] + vte_extra_deps,
    link_with: [libvte_gtk4, libgtk4])
  test('vte-pty', test_vte_pty,
    env: {'GDK_BACKEND': 'headless', 'GSK_RENDERER': 'cpu'}, timeout: 90)

  if sysprof_enabled
    test_vte_sysprof = executable('test-vte-sysprof',
      'tests/test-vte-sysprof.c',
      include_directories: [vte_inc, gfx_inc],
      c_args: test_cargs + ['-Wno-deprecated-declarations'],
      dependencies: [dtk_deps] + vte_extra_deps + [sysprof_dep],
      link_with: [libvte_gtk4, libgtk4])
    test('vte-sysprof', test_vte_sysprof,
      env: {'GDK_BACKEND': 'headless', 'GSK_RENDERER': 'cpu'}, timeout: 90)
  endif

  test_vte_headers = executable('test-vte-headers',
    'tests/test-vte-headers.c',
    include_directories: [vte_inc, gfx_inc],
    c_args: ['-Wall', '-Wextra', '-Werror', '-D_GNU_SOURCE', '-Wno-deprecated-declarations'],
    dependencies: [dtk_deps] + vte_extra_deps,
    link_with: [libvte_gtk4, libgtk4])
  test('vte-headers', test_vte_headers,
    env: {'GDK_BACKEND': 'headless', 'GSK_RENDERER': 'cpu'}, timeout: 30)

  if osk_enabled
    test_vte_osk = executable('test-vte-osk',
      'tests/test-vte-osk.c',
      include_directories: [vte_inc, gfx_inc],
      c_args: test_cargs + ['-Wno-deprecated-declarations'],
      dependencies: [dtk_deps] + vte_extra_deps,
      link_with: [libvte_gtk4, libgtk4])
    test('vte-osk', test_vte_osk,
      env: {'GDK_BACKEND': 'headless', 'GSK_RENDERER': 'cpu'}, timeout: 90)
  endif

  # Terminal output/render benchmark (not run as a unit test).
  bench_vte = executable('dtk-vte-bench',
    'tests/bench-vte.c',
    include_directories: [vte_inc, gfx_inc],
    c_args: test_cargs + ['-Wno-deprecated-declarations'],
    dependencies: [dtk_deps] + vte_extra_deps,
    link_with: [libvte_gtk4, libgtk4])
  alias_target('dtk-vte-bench', bench_vte)

  # Shared VTE compatibility probe: the same source compiles/runs against
  # DTK libvte-2.91-gtk4 and against a system libvte-2.91-gtk4 when present.
  compat_dtk = executable('compat-vte-dtk',
    'tests/compat-vte-system.c',
    include_directories: [vte_inc, gfx_inc],
    c_args: test_cargs + ['-DDTK_VTE_COMPAT_DTK', '-Wno-deprecated-declarations'],
    dependencies: [dtk_deps] + vte_extra_deps,
    link_with: [libvte_gtk4, libgtk4])
  test('compat-vte-dtk', compat_dtk,
    env: {'GDK_BACKEND': 'headless', 'GSK_RENDERER': 'cpu'}, timeout: 60)

  sys_gtk4_tests = dependency('gtk4', required: false)
  sys_vte_tests = dependency('vte-2.91-gtk4', required: false)
  if sys_gtk4_tests.found() and sys_vte_tests.found()
    compat_sys = executable('compat-vte-system',
      'tests/compat-vte-system.c',
      c_args: test_cargs + ['-DDTK_VTE_COMPAT_SYSTEM', '-Wno-deprecated-declarations'],
      dependencies: [sys_gtk4_tests, sys_vte_tests])
    test('compat-vte-system', compat_sys, timeout: 60)
  endif
endif

# Optional gtk-doc reference documentation (-Ddocs=true).
if get_option('docs')
  gtkdoc_py_vte = import('python').find_installation('python3')
  vte_doc_root = join_paths(meson.project_build_root(), 'gtkdoc', 'vte')
  _docs_vte_args = [
    '--module=dtk-vte',
    '--book-id=dtk-vte',
    '--title=DTK VTE Compatibility Reference',
    '--out-dir=' + vte_doc_root,
    '--stamp=' + join_paths(meson.current_build_dir(), 'dtk-vte-doc.stamp'),
    '--src-dir=' + join_paths(meson.current_source_dir(), 'include', 'vte'),
    '--ignore-headers=vte.h',
    '--ignore-decorators=_GLIB_EXTERN|G_GNUC_|G_DEPRECATED|GLIB_DEPRECATED|GLIB_AVAILABLE|GTK_DEPRECATED|GTK_AVAILABLE|GDK_DEPRECATED|GDK_AVAILABLE|DTK_PUBLIC|_VTE_PUBLIC|_VTE_DEPRECATED|_VTE_CXX_NOEXCEPT|_VTE_GNUC_NONNULL',
    '--chapter=Version=vteversion',
    '--chapter=Macros=vtemacros',
    '--chapter=Enumerations=vteenums',
    '--chapter=Globals=vteglobals',
    '--chapter=PTY=vtepty',
    '--chapter=Terminal=vteterminal',
    '--chapter=Enum Types=vtetypebuiltins',
    '--chapter=Deprecated=vtedeprecated',
  ]
  dtk_vte_doc_t = custom_target('dtk-vte-doc-stamp',
    output: 'dtk-vte-doc.stamp',
    command: [gtkdoc_py_vte,
      meson.current_source_dir() / '..' / 'tools' / 'gtkdoc-build.py'] + _docs_vte_args,
    build_by_default: false,
    build_always_stale: true)
  alias_target('dtk-vte-doc', dtk_vte_doc_t)
endif
