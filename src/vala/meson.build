# SPDX-License-Identifier: LGPL-2.1-or-later
#
# Vala VAPI descriptions for the GTK 4, libadwaita-1, vte-2.91-gtk4 and
# gtksourceview-5 compatible libraries, DTK extensions and libdtk-media-1.

vapi_install_dir = get_option('datadir') / 'vala' / 'vapi'
vapi_build_dir = meson.current_build_dir()

vapi_files = []
if get_option('graphics')
  vapi_files += [
    'gtk4.vapi',
    'gtk4.deps',
    'libadwaita-1.vapi',
    'libadwaita-1.deps',
    'cairo.vapi',
    'cairo.deps',
    'cairo-gobject.vapi',
    'cairo-gobject.deps',
    'pango.vapi',
    'pango.deps',
    'pangocairo.vapi',
    'pangocairo.deps',
    'gdk-pixbuf-2.0.vapi',
    'gdk-pixbuf-2.0.deps',
    'graphene-gobject-1.0.vapi',
    'graphene-gobject-1.0.deps',
    'graphene-1.0.vapi',
    'graphene-1.0.deps',
    'dtk-1.vapi',
    'dtk-1.deps',
  ]
  if get_option('vte')
    vapi_files += [
      'vte-2.91-gtk4.vapi',
      'vte-2.91-gtk4.deps',
    ]
  endif
  if get_option('sourceview')
    vapi_files += [
      'gtksourceview-5.vapi',
      'gtksourceview-5.deps',
    ]
  endif
endif
if get_option('media')
  vapi_files += ['dtk-media-1.vapi', 'dtk-media-1.deps']
endif

foreach vapi : vapi_files
  # Copy next to the build so uninstalled pkg-config trees can point at them.
  configure_file(input: vapi, output: vapi, copy: true)
endforeach

if vapi_files.length() > 0
  install_data(vapi_files, install_dir: vapi_install_dir)
endif

# The DTK VAPIs for GTK/Pango/Cairo/GdkPixbuf/Graphene keep the upstream
# package names so `--pkg gtk4`, `--pkg pango`, `--pkg cairo`, etc. resolve to
# DTK's descriptions when the DTK vapidir is first.  Install link-neutral
# pkg-config shims for those package names so valac does not add the host
# Pango/Cairo/GdkPixbuf/Graphene libraries (which are linked against the host
# GLib) to a DTK application link line.
if run_tests and get_option('graphics') and get_option('media') and find_program('valac', required: false).found()
  test('vala-vapi-smoke',
    find_program('sh'),
    args: [
      files('tests/run-vala-smoke.sh'),
      meson.project_build_root(),
      meson.project_source_root(),
    ],
    timeout: 120)
endif

if get_option('graphics')
  pkg = import('pkgconfig')
  vapi_pc_shims = {
    'cairo': '1.18.4',
    'cairo-gobject': '1.18.4',
    'gdk-pixbuf-2.0': '2.44.0',
    'graphene-1.0': '1.10.0',
    'graphene-gobject-1.0': '1.10.0',
    'pango': '1.52.0',
    'pangocairo': '1.52.0',
  }
  foreach name, version : vapi_pc_shims
    pkg.generate(
      name: name,
      filebase: name,
      description: 'DTK link-neutral pkg-config shim for the DTK VAPI package',
      version: version,
      dataonly: true,
      install_dir: get_option('libdir') / 'pkgconfig',
    )
  endforeach
endif
