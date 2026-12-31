# SPDX-License-Identifier: LGPL-2.1-or-later
# Minimal GtkSourceView 5 compatibility library built on DTK GTK4.

sourceview_inc = include_directories('.')
sourceview_pcre2 = dependency('libpcre2-8', required: true)

libsourceview5 = library('gtksourceview-5',
  'gtksourceview.c',
  'gtksource-language.c',
  'gtksource-style.c',
  'gtksource-regex.c',
  'gtksource-highlighter.c',
  'sv-xml.c',
  include_directories: [sourceview_inc, gfx_inc],
  c_args: dtk_cargs + ['-DGTK_SOURCE_COMPILATION'],
  link_args: dtk_link_args,
  dependencies: dtk_deps + [sourceview_pcre2],
  link_with: libgtk4,
  version: '5.22.0',
  soversion: '0',
  install: true)

pkg = import('pkgconfig')
pkg.generate(libsourceview5,
  name: 'gtksourceview-5',
  filebase: 'gtksourceview-5',
  description: 'DTK GtkSourceView 5 compatible subset (GtkSourceBuffer/View/Completion)',
  version: '5.22.0',
  requires: ['gtk4 >= 4.24.0', 'libpcre2-8'],
  subdirs: 'gtksourceview-5',
  libraries_private: ['-lm'])

install_subdir('gtksourceview',
  install_dir: get_option('includedir') / 'gtksourceview-5')

if run_tests
  sourceview_test = executable('test-sourceview',
    'tests/test-sourceview.c',
    include_directories: [sourceview_inc, gfx_inc],
    c_args: test_cargs,
    dependencies: dtk_deps + [sourceview_pcre2],
    link_with: [libsourceview5, libgtk4])
  test('sourceview', sourceview_test,
    env: {'GDK_BACKEND': 'headless', 'GSK_RENDERER': 'cpu'}, timeout: 60)

  sv_data_dir = join_paths(meson.project_source_root(), '..', 'refs', 'gtksourceview-5.22.1', 'data')
  sourceview_highlight_test = executable('test-sourceview-highlight',
    'tests/test-sourceview-highlight.c',
    include_directories: [sourceview_inc, gfx_inc],
    c_args: test_cargs + ['-DSV_UPSTREAM_DATA_DIR="@0@"'.format(sv_data_dir)],
    dependencies: dtk_deps + [sourceview_pcre2],
    link_with: [libsourceview5, libgtk4])
  test('sourceview-highlight', sourceview_highlight_test,
    env: {'GDK_BACKEND': 'headless', 'GSK_RENDERER': 'cpu'}, timeout: 120)

  sourceview_bench = executable('bench-sourceview',
    'tests/bench-sourceview.c',
    include_directories: [sourceview_inc, gfx_inc],
    c_args: test_cargs + ['-DSV_UPSTREAM_DATA_DIR="@0@"'.format(sv_data_dir)],
    dependencies: dtk_deps + [sourceview_pcre2],
    link_with: [libsourceview5, libgtk4])

  sourceview_render_test = executable('test-sourceview-render',
    'tests/test-sourceview-render.c',
    include_directories: [sourceview_inc, gfx_inc],
    c_args: test_cargs + ['-DSV_UPSTREAM_DATA_DIR="@0@"'.format(sv_data_dir)],
    dependencies: dtk_deps + [sourceview_pcre2],
    link_with: [libsourceview5, libgtk4])
  test('sourceview-render', sourceview_render_test,
    env: {'GDK_BACKEND': 'headless', 'GSK_RENDERER': 'cpu'}, timeout: 120)
endif
