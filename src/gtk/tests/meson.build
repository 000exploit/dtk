# SPDX-License-Identifier: LGPL-2.1-or-later
# GTK widget/CSS/input tests + shared source-compatibility probes.

if sys_gtk4_dep.found()
  executable('sample-first-surface-system-gtk4',
    'sample-first-surface.c',
    dependencies: [sys_gtk4_dep],
    c_args: ['-Wall', '-Wextra'],
    build_by_default: true)
  executable('compat-gdk-gsk-system-gtk4',
    'compat-gdk-gsk.c',
    dependencies: [sys_gtk4_dep],
    c_args: ['-Wall', '-Wextra', '-DDTK_COMPAT_PROBE_MAIN'],
    build_by_default: true)
  compat_widgets_sys = executable('compat-widgets-layout-system-gtk4',
    'compat-widgets-layout.c',
    dependencies: [sys_gtk4_dep],
    c_args: ['-Wall', '-Wextra'],
    build_by_default: true)
  test('compat-widgets-layout-system', compat_widgets_sys, timeout: 30)
  compat_font_sys = executable('compat-font-system-gtk4',
    'compat-font.c',
    dependencies: [sys_gtk4_dep],
    c_args: ['-Wall', '-Wextra'],
    build_by_default: true)
  test('compat-font-system', compat_font_sys, timeout: 30)
  compat_popover_sys = executable('compat-popover-actions-system-gtk4',
    'compat-popover-actions.c',
    dependencies: [sys_gtk4_dep],
    c_args: ['-Wall', '-Wextra'],
    build_by_default: true)
  test('compat-popover-actions-system', compat_popover_sys, timeout: 60)
  compat_icons_sys = executable('compat-icons-system-gtk4',
    'compat-icons.c',
    dependencies: [sys_gtk4_dep],
    c_args: ['-Wall', '-Wextra', '-Wno-deprecated-declarations'],
    build_by_default: true)
  test('compat-icons-system', compat_icons_sys, timeout: 60)
  compat_input_sys = executable('compat-input-widgets-system-gtk4',
    'compat-input-widgets.c',
    dependencies: [sys_gtk4_dep],
    c_args: ['-Wall', '-Wextra', '-Wno-deprecated-declarations'],
    build_by_default: true)
  test('compat-input-widgets-system', compat_input_sys, timeout: 60)
  compat_gestures_sys = executable('compat-gestures-system-gtk4',
    'compat-gestures.c',
    dependencies: [sys_gtk4_dep],
    c_args: ['-Wall', '-Wextra'],
    build_by_default: true)
  test('compat-gestures-system', compat_gestures_sys, timeout: 30)
  compat_list_views_sys = executable('compat-list-views-system-gtk4',
    'compat-list-views.c',
    dependencies: [sys_gtk4_dep],
    c_args: ['-Wall', '-Wextra', '-Wno-deprecated-declarations'],
    build_by_default: true)
  test('compat-list-views-system', compat_list_views_sys, timeout: 60)
  executable('sample-gtk-application-system-gtk4',
    'sample-gtk-application.c',
    dependencies: [sys_gtk4_dep],
    c_args: ['-Wall', '-Wextra'],
    build_by_default: true)
  executable('compat-gtk-css-system-gtk4',
    'test-css.c',
    dependencies: [sys_gtk4_dep],
    c_args: ['-Wall', '-Wextra', '-DDTK_CSS_COMPAT_PROBE'],
    build_by_default: true)
endif

# Normal runtime-selected samples (for host Wayland compositor runs).
executable('sample-first-surface-run', 'sample-first-surface.c',
  include_directories: gfx_inc,
  c_args: test_cargs,
  dependencies: gfx_deps_libs,
  link_with: libgtk4)
executable('sample-gtk-application-run', 'sample-gtk-application.c',
  include_directories: gfx_inc,
  c_args: test_cargs,
  dependencies: gfx_deps_libs,
  link_with: libgtk4)

sample_dtk = executable('sample-first-surface',
  'sample-first-surface.c',
  include_directories: gfx_inc,
  c_args: test_cargs + ['-DDTK_HEADLESS_HOOKS'],
  dependencies: gfx_deps_libs,
  link_with: libgtk4)
test('first-surface-sample', sample_dtk,
  args: ['--screenshot', join_paths(meson.current_build_dir(), 'dtk-first-surface.png')],
  env: {'GDK_BACKEND': 'headless', 'GSK_RENDERER': 'cpu'},
  timeout: 45)

sample_app_dtk = executable('sample-gtk-application',
  'sample-gtk-application.c',
  include_directories: gfx_inc,
  c_args: test_cargs + ['-DDTK_HEADLESS_HOOKS'],
  dependencies: gfx_deps_libs,
  link_with: libgtk4)
test('gtk-application', sample_app_dtk, env: {'GDK_BACKEND': 'headless', 'GSK_RENDERER': 'cpu'}, timeout: 30)

compat_test = executable('compat-gdk-gsk',
  'compat-gdk-gsk.c',
  include_directories: gfx_inc,
  c_args: test_cargs + ['-DDTK_COMPAT_PROBE_MAIN'],
  dependencies: gfx_deps_libs,
  link_with: libgtk4)
test('compat-gdk-gsk', compat_test, env: {'GDK_BACKEND': 'headless', 'GSK_RENDERER': 'cpu'}, timeout: 30)

compat_font_test = executable('compat-font',
  'compat-font.c',
  include_directories: gfx_inc,
  c_args: test_cargs,
  dependencies: gfx_deps_libs,
  link_with: libgtk4)
test('compat-font', compat_font_test, env: {'GDK_BACKEND': 'headless', 'GSK_RENDERER': 'cpu'}, timeout: 30)

compat_popover_test = executable('compat-popover-actions',
  'compat-popover-actions.c',
  include_directories: gfx_inc,
  c_args: test_cargs + ['-DDTK_WIDGETS_COMPAT_DTK'],
  dependencies: gfx_deps_libs,
  link_with: libgtk4)
test('compat-popover-actions', compat_popover_test, env: {'GDK_BACKEND': 'headless', 'GSK_RENDERER': 'cpu'}, timeout: 60)

compat_gestures_test = executable('compat-gestures',
  'compat-gestures.c',
  include_directories: gfx_inc,
  c_args: test_cargs,
  dependencies: gfx_deps_libs,
  link_with: libgtk4)
test('compat-gestures', compat_gestures_test, env: {'GDK_BACKEND': 'headless', 'GSK_RENDERER': 'cpu'}, timeout: 30)

compat_widgets_test = executable('compat-widgets-layout',
  'compat-widgets-layout.c',
  include_directories: gfx_inc,
  c_args: test_cargs + ['-DDTK_WIDGETS_COMPAT_DTK'],
  dependencies: gfx_deps_libs,
  link_with: libgtk4)
test('compat-widgets-layout', compat_widgets_test, env: {'GDK_BACKEND': 'headless', 'GSK_RENDERER': 'cpu'}, timeout: 30)

icon_test_resource_c = custom_target('icon-test-resource-c',
  input: [
    'icon-test.gresource.xml',
    'icon-test-icons/scalable/actions/foo-symbolic.svg',
    'icon-test-icons/scalable/apps/foo.svg',
    'icon-test-icons/direct-star.svg',
    'icon-test-icons/hicolor/scalable/actions/wrapped-symbolic.svg',
  ],
  output: 'icon-test-resource.c',
  command: [
    glib_compile_resources_prog,
    '--generate-source',
    '--internal',
    '--c-name=dtk_icon_test',
    '--target', '@OUTPUT@',
    '--sourcedir', join_paths(meson.current_source_dir(), 'icon-test-icons'),
    join_paths(meson.current_source_dir(), 'icon-test.gresource.xml'),
  ],
  build_by_default: true)
icon_theme_test = executable('test-icon-theme',
  ['test-icon-theme.c', icon_test_resource_c],
  include_directories: gfx_deps,
  c_args: test_cargs,
  dependencies: gfx_deps_libs,
  link_with: [gtk_internal, gdk_internal, gsk_internal, paint_internal])
test('icon-theme', icon_theme_test, env: {'GDK_BACKEND': 'headless', 'GSK_RENDERER': 'cpu'}, timeout: 120)

compat_icons_test = executable('compat-icons',
  'compat-icons.c',
  include_directories: gfx_inc,
  c_args: test_cargs + ['-Wno-deprecated-declarations', '-DDTK_WIDGETS_COMPAT_DTK'],
  dependencies: gfx_deps_libs,
  link_with: libgtk4)
test('compat-icons', compat_icons_test, env: {'GDK_BACKEND': 'headless', 'GSK_RENDERER': 'cpu'}, timeout: 60)

widgets_test = executable('test-widgets',
  'test-widgets.c',
  include_directories: gfx_deps,
  c_args: test_cargs,
  dependencies: gfx_deps_libs,
  link_with: [gtk_internal, gdk_internal, gsk_internal, paint_internal])
test('widgets', widgets_test, env: {'GDK_BACKEND': 'headless', 'GSK_RENDERER': 'cpu'}, timeout: 60)

css_fixture_dtkcss = custom_target('css-fixture-dtkcss',
  input: 'css-fixture.css',
  output: 'css-fixture.dtkcss',
  command: [dtkcss_compile, '@INPUT@', '@OUTPUT@'])
css_fixture_resources = custom_target('css-fixture-resources',
  input: 'css-fixture.gresource.xml',
  output: 'css-fixture-resource.c',
  depends: [css_fixture_dtkcss],
  command: [
    glib_compile_resources,
    '--sourcedir=' + meson.current_build_dir(),
    '--generate-source',
    '--internal',
    '--c-name=dtk_css_test_fixture',
    '--target=@OUTPUT@',
    '@INPUT@',
  ])
css_test = executable('test-css',
  ['test-css.c', css_fixture_resources],
  include_directories: gfx_deps,
  c_args: test_cargs,
  dependencies: gfx_deps_libs,
  link_with: [gtk_internal, gdk_internal, gsk_internal, paint_internal])
test('css', css_test, env: {'GDK_BACKEND': 'headless', 'GSK_RENDERER': 'cpu'}, timeout: 60)
test('css-tool', find_program('sh'),
  args: [
    files('test-css-tool.sh'),
    dtkcss_compile,
    files('css-fixture.css'),
    join_paths(meson.current_build_dir(), 'css-fixture.dtkcss'),
  ],
  depends: [css_fixture_dtkcss],
  timeout: 60)

csd_test = executable('test-csd',
  'test-csd.c',
  include_directories: gfx_deps + [adw_inc],
  c_args: test_cargs,
  dependencies: gfx_deps_libs,
  link_with: [libadwaita, libgtk4])
test('csd', csd_test, env: {'GDK_BACKEND': 'headless', 'GSK_RENDERER': 'cpu'}, timeout: 120)

mainloop_test = executable('test-mainloop',
  'test-mainloop.c',
  include_directories: gfx_deps,
  c_args: test_cargs,
  dependencies: gfx_deps_libs,
  link_with: [gtk_internal, gdk_internal, gsk_internal, paint_internal])
test('mainloop', mainloop_test, env: {'GDK_BACKEND': 'headless', 'GSK_RENDERER': 'cpu'}, timeout: 60)

damage_test = executable('test-damage',
  'test-damage.c',
  include_directories: gfx_deps,
  c_args: test_cargs,
  dependencies: gfx_deps_libs,
  link_with: [gtk_internal, gdk_internal, gsk_internal, paint_internal])
test('damage', damage_test, env: {'GDK_BACKEND': 'headless', 'GSK_RENDERER': 'cpu'}, timeout: 60)

renderer_wiring_test = executable('test-renderer-wiring',
  'test-renderer-wiring.c',
  include_directories: gfx_deps,
  c_args: test_cargs,
  dependencies: gfx_deps_libs,
  link_with: [gtk_internal, gdk_internal, gsk_internal, paint_internal])
test('renderer-wiring', renderer_wiring_test,
  env: {'GDK_BACKEND': 'headless', 'GSK_RENDERER': 'cpu'}, timeout: 60)

direct_present_test = executable('test-direct-present',
  'test-direct-present.c',
  include_directories: gfx_deps,
  c_args: test_cargs,
  dependencies: gfx_deps_libs,
  link_with: [gtk_internal, gdk_internal, gsk_internal, paint_internal])
test('direct-present', direct_present_test,
  env: {'GDK_BACKEND': 'headless', 'GSK_RENDERER': 'cpu'}, timeout: 60)

widgets_extra_test = executable('test-widgets-extra',
  'test-widgets-extra.c',
  include_directories: gfx_deps,
  c_args: test_cargs,
  dependencies: gfx_deps_libs,
  link_with: [gtk_internal, gdk_internal, gsk_internal, paint_internal])
test('widgets-extra', widgets_extra_test, env: {'GDK_BACKEND': 'headless', 'GSK_RENDERER': 'cpu'}, timeout: 60)

widgets_layout_test = executable('test-widgets-layout',
  'test-widgets-layout.c',
  include_directories: gfx_deps,
  c_args: test_cargs,
  dependencies: gfx_deps_libs,
  link_with: [gtk_internal, gdk_internal, gsk_internal, paint_internal])
test('widgets-layout', widgets_layout_test, env: {'GDK_BACKEND': 'headless', 'GSK_RENDERER': 'cpu'}, timeout: 60)

label_wrap_test = executable('test-label-wrap',
  'test-label-wrap.c',
  include_directories: gfx_deps,
  c_args: test_cargs,
  dependencies: gfx_deps_libs,
  link_with: [gtk_internal, gdk_internal, gsk_internal, paint_internal])
test('label-wrap', label_wrap_test, env: {'GDK_BACKEND': 'headless', 'GSK_RENDERER': 'cpu'}, timeout: 60)

popover_actions_test = executable('test-popover-actions',
  'test-popover-actions.c',
  include_directories: gfx_deps,
  c_args: test_cargs,
  dependencies: gfx_deps_libs,
  link_with: [gtk_internal, gdk_internal, gsk_internal, paint_internal])
test('popover-actions', popover_actions_test, env: {'GDK_BACKEND': 'headless', 'GSK_RENDERER': 'cpu'}, timeout: 60)

gestures_test = executable('test-gestures',
  'test-gestures.c',
  include_directories: gfx_deps,
  c_args: test_cargs,
  dependencies: gfx_deps_libs,
  link_with: [gtk_internal, gdk_internal, gsk_internal, paint_internal])
test('gestures', gestures_test, env: {'GDK_BACKEND': 'headless', 'GSK_RENDERER': 'cpu'}, timeout: 90)

input_widgets_test = executable('test-input-widgets',
  'test-input-widgets.c',
  include_directories: gfx_deps,
  c_args: test_cargs,
  dependencies: gfx_deps_libs,
  link_with: [gtk_internal, gdk_internal, gsk_internal, paint_internal])
test('input-widgets', input_widgets_test, env: {'GDK_BACKEND': 'headless', 'GSK_RENDERER': 'cpu'}, timeout: 90)

screenshot_test = executable('test-screenshot',
  'test-screenshot.c',
  include_directories: gfx_deps,
  c_args: test_cargs,
  dependencies: gfx_deps_libs,
  link_with: [gtk_internal, gdk_internal, gsk_internal, paint_internal])
test('screenshot', screenshot_test, env: {'GDK_BACKEND': 'headless', 'GSK_RENDERER': 'cpu'}, timeout: 60)

list_views_test = executable('test-list-views',
  'test-list-views.c',
  include_directories: gfx_deps,
  c_args: test_cargs,
  dependencies: gfx_deps_libs,
  link_with: [gtk_internal, gdk_internal, gsk_internal, paint_internal])
test('list-views', list_views_test, env: {'GDK_BACKEND': 'headless', 'GSK_RENDERER': 'cpu'}, timeout: 120)

compat_input_test = executable('compat-input-widgets',
  'compat-input-widgets.c',
  include_directories: gfx_inc,
  c_args: test_cargs + ['-DDTK_WIDGETS_COMPAT_DTK'],
  dependencies: gfx_deps_libs,
  link_with: libgtk4)
test('compat-input-widgets', compat_input_test, env: {'GDK_BACKEND': 'headless', 'GSK_RENDERER': 'cpu'},
  timeout: 60)

compat_list_views_test = executable('compat-list-views',
  'compat-list-views.c',
  include_directories: gfx_inc,
  c_args: test_cargs,
  dependencies: gfx_deps_libs,
  link_with: libgtk4)
test('compat-list-views', compat_list_views_test, env: {'GDK_BACKEND': 'headless', 'GSK_RENDERER': 'cpu'},
  timeout: 60)

font_render_test = executable('test-font-render',
  'test-font-render.c',
  include_directories: gfx_deps + [adw_inc],
  c_args: test_cargs + gfx_backend_cargs,
  dependencies: gfx_deps_libs,
  link_with: [libadwaita, libgtk4])
test('font-render', font_render_test, env: {'GDK_BACKEND': 'headless', 'GSK_RENDERER': 'cpu'}, timeout: 120)

window_drag_test = executable('test-window-drag',
  'test-window-drag.c',
  include_directories: [gfx_inc, adw_inc],
  c_args: test_cargs,
  dependencies: gfx_deps_libs,
  link_with: [libadwaita, libgtk4])
test('window-drag', window_drag_test, env: {'GDK_BACKEND': 'headless', 'GSK_RENDERER': 'cpu'}, timeout: 90)

preferences_test = executable('test-preferences',
  'test-preferences.c',
  include_directories: gfx_deps,
  c_args: test_cargs,
  dependencies: gfx_deps_libs,
  link_with: libgtk4)
test('preferences', preferences_test, env: {'GDK_BACKEND': 'headless', 'GSK_RENDERER': 'cpu'}, timeout: 60)

console_compat_test = executable('test-console-compat',
  'test-console-compat.c',
  include_directories: gfx_deps + [adw_inc],
  c_args: test_cargs,
  dependencies: gfx_deps_libs,
  link_with: [libadwaita, libgtk4])
test('console-compat', console_compat_test, env: {'GDK_BACKEND': 'headless', 'GSK_RENDERER': 'cpu'}, timeout: 60)

app_compat_test = executable('test-app-compat',
  'test-app-compat.c',
  include_directories: gfx_deps + [adw_inc],
  c_args: test_cargs,
  dependencies: gfx_deps_libs,
  link_with: [libadwaita, libgtk4])
test('app-compat', app_compat_test, env: {'GDK_BACKEND': 'headless', 'GSK_RENDERER': 'cpu'}, timeout: 60)

builder_test = executable('test-builder',
  'test-builder.c',
  include_directories: gfx_deps + [adw_inc],
  c_args: test_cargs,
  dependencies: gfx_deps_libs,
  link_with: [libadwaita, libgtk4])
test('builder', builder_test, env: {'GDK_BACKEND': 'headless', 'GSK_RENDERER': 'cpu'}, timeout: 60)

# Compiled binary GtkBuilder fixtures (.dtkui) plus the original XML copy for
# XML/binary semantic comparison.
builder_fixture_copy = configure_file(
  input: 'builder-fixture.ui',
  output: 'builder-fixture-source.ui',
  copy: true)
builder_fixture_targets = []
foreach pair : [
  ['builder-fixture.ui', 'builder-fixture.dtkui'],
  ['builder-template-fixture.ui', 'builder-template-fixture.dtkui'],
  ['builder-expression-fixture.ui', 'builder-expression-fixture.dtkui'],
]
  builder_fixture_targets += custom_target('dtkui-' + pair.get(1),
    input: pair.get(0),
    output: pair.get(1),
    command: [dtkbuilder_compile, '@INPUT@', '@OUTPUT@'])
endforeach
builder_fixture_resources = custom_target('builder-fixture-resources',
  input: 'builder-fixture.gresource.xml',
  output: 'builder-fixture-resource.c',
  depends: builder_fixture_targets,
  depend_files: builder_fixture_copy,
  command: [
    glib_compile_resources,
    '--sourcedir=' + meson.current_build_dir(),
    '--generate-source',
    '--internal',
    '--c-name=dtk_builder_test_fixture',
    '--target=@OUTPUT@',
    '@INPUT@',
  ])
builder_binary_test = executable('test-builder-binary',
  ['test-builder-binary.c', builder_fixture_resources],
  include_directories: gfx_deps,
  c_args: test_cargs,
  dependencies: gfx_deps_libs,
  link_with: [gtk_internal, gdk_internal, gsk_internal, paint_internal])
test('builder-binary', builder_binary_test,
  env: {'GDK_BACKEND': 'headless', 'GSK_RENDERER': 'cpu'}, timeout: 60)
