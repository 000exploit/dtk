# SPDX-License-Identifier: LGPL-2.1-or-later
#
# libdtk-media-1 — portable media toolkit core (decoders, metadata, cover art,
# image codecs, audio sinks). Depends only on GLib/GObject/GIO (DTK or system).
# Audio backends and optional system image codecs are feature options; the
# "null" sink and stb_image fallback codecs are always built.

media_version = '0.1.0'
media_inc = include_directories('include', 'src')
math_dep = cc.find_library('m', required: true)

media_core_sources = [
  'src/dtk-media-util.c',
  'src/dtk-media-id3.c',
  'src/dtk-media-metadata.c',
  'src/dtk-media-decoder.c',
  'src/dtk-media-decoder-mp3.c',
  'src/dtk-media-decoder-flac.c',
  'src/dtk-media-decoder-wav.c',
  'src/dtk-media-decoder-ogg.c',
  'src/dtk-media-minimp3_impl.c',
  'src/dtk-media-dr_flac_impl.c',
  'src/dtk-media-dr_wav_impl.c',
  'src/dtk-media-stb_vorbis_impl.c',
  'src/dtk-media-stream.c',
  'src/dtk-media-sink.c',
  'src/dtk-media-image.c',
  'src/dtk-media-stb_image_impl.c',
]

media_sources = media_core_sources
media_cargs = dtk_cargs + [
  '-DDTK_MEDIA_COMPILATION',
  '-DSTBI_NO_PNG',
  '-DSTBI_NO_LINEAR',
]
media_deps = dtk_deps + [threads_dep, math_dep]
media_private_requires = []

# --- optional audio backends ----------------------------------------------
media_alsa_opt = get_option('media-alsa')
have_alsa = false
if not media_alsa_opt.disabled()
  alsa_dep = dependency('alsa', required: media_alsa_opt.enabled())
  if alsa_dep.found()
    have_alsa = true
    media_cargs += ['-DDTK_MEDIA_HAVE_ALSA']
    media_sources += 'src/dtk-media-alsa.c'
    media_deps += alsa_dep
    media_private_requires += 'alsa'
  endif
endif
if not have_alsa and media_alsa_opt.enabled()
  error('media-alsa=enabled but pkg-config alsa was not found')
endif

media_pipewire_opt = get_option('media-pipewire')
have_pipewire = false
if not media_pipewire_opt.disabled()
  pipewire_dep = dependency('libpipewire-0.3', required: media_pipewire_opt.enabled())
  if pipewire_dep.found()
    have_pipewire = true
    media_cargs += ['-DDTK_MEDIA_HAVE_PIPEWIRE']
    media_sources += 'src/dtk-media-pipewire.c'
    media_deps += pipewire_dep
    media_private_requires += 'libpipewire-0.3'
  endif
endif
if not have_pipewire and media_pipewire_opt.enabled()
  error('media-pipewire=enabled but pkg-config libpipewire-0.3 was not found')
endif

# --- optional system image codecs (stb_image remains the fallback) ---------
media_jpeg_opt = get_option('media-jpeg')
have_jpeg = false
if not media_jpeg_opt.disabled()
  jpeg_dep = dependency('libjpeg', required: media_jpeg_opt.enabled())
  if jpeg_dep.found()
    have_jpeg = true
    media_cargs += ['-DDTK_MEDIA_HAVE_JPEG', '-DSTBI_NO_JPEG']
    media_sources += 'src/dtk-media-image-jpeg.c'
    media_deps += jpeg_dep
    media_private_requires += 'libjpeg'
  endif
endif
if not have_jpeg and media_jpeg_opt.enabled()
  error('media-jpeg=enabled but pkg-config libjpeg was not found')
endif

media_webp_opt = get_option('media-webp')
have_webp = false
if not media_webp_opt.disabled()
  webp_dep = dependency('libwebp', required: media_webp_opt.enabled())
  if webp_dep.found()
    have_webp = true
    media_cargs += ['-DDTK_MEDIA_HAVE_WEBP']
    media_sources += 'src/dtk-media-image-webp.c'
    media_deps += webp_dep
    media_private_requires += 'libwebp'
  endif
endif
if not have_webp and media_webp_opt.enabled()
  error('media-webp=enabled but pkg-config libwebp was not found')
endif

media_tiff_opt = get_option('media-tiff')
have_tiff = false
if not media_tiff_opt.disabled()
  tiff_dep = dependency('libtiff-4', required: media_tiff_opt.enabled())
  if tiff_dep.found()
    have_tiff = true
    media_cargs += ['-DDTK_MEDIA_HAVE_TIFF']
    media_sources += 'src/dtk-media-image-tiff.c'
    media_deps += tiff_dep
    media_private_requires += 'libtiff-4'
  endif
endif
if not have_tiff and media_tiff_opt.enabled()
  error('media-tiff=enabled but pkg-config libtiff-4 was not found')
endif

message('dtk-media: alsa=@0@ pipewire=@1@ jpeg=@2@ webp=@3@ tiff=@4@'.format(
  have_alsa, have_pipewire, have_jpeg, have_webp, have_tiff))

libdtk_media = library('dtk-media-1', media_sources,
  include_directories: media_inc,
  c_args: media_cargs,
  link_args: dtk_link_args,
  dependencies: media_deps,
  version: media_version,
  soversion: '0',
  install: true)

media_dep = declare_dependency(
  link_with: libdtk_media,
  include_directories: media_inc,
  dependencies: media_deps)

pkg = import('pkgconfig')
pkg.generate(libdtk_media,
  name: 'dtk-media-1',
  filebase: 'dtk-media-1',
  description: 'DTK portable media toolkit core (decoders, metadata, images, audio sinks)',
  version: media_version,
  requires: ['glib-2.0', 'gobject-2.0', 'gio-2.0'],
  requires_private: media_private_requires,
  subdirs: 'dtk-media-1',
  variables: ['vapidir=' + vapi_installed_vapidir],
  uninstalled_variables: [
    'vapidir=' + join_paths(meson.project_build_root(), 'src', 'vala'),
  ],
  libraries_private: ['-lm', '-lpthread'])

install_subdir('include',
  install_dir: get_option('includedir') / 'dtk-media-1',
  strip_directory: true)

if run_tests
  media_fixture_dir = join_paths(meson.current_source_dir(), 'tests', 'fixtures')
  media_test_cargs = test_cargs + [
    '-DDTK_MEDIA_FIXTURE_DIR="@0@"'.format(media_fixture_dir),
  ]

  media_stream_test = executable('test-media-stream',
    'tests/test-media-stream.c',
    include_directories: media_inc,
    c_args: media_test_cargs,
    dependencies: media_dep)
  test('media-stream', media_stream_test, timeout: 120)

  media_sink_test = executable('test-media-sink',
    'tests/test-media-sink.c',
    include_directories: media_inc,
    c_args: media_test_cargs,
    dependencies: media_dep)
  test('media-sink', media_sink_test, timeout: 120)

  media_image_test = executable('test-media-image',
    'tests/test-media-image.c',
    include_directories: media_inc,
    c_args: media_test_cargs,
    dependencies: media_dep)
  test('media-image', media_image_test, timeout: 180)

  # --- standalone system-GLib/GIO build of the same public sources --------
  sys_glib_dep = dependency('glib-2.0', required: false)
  sys_gobject_dep = dependency('gobject-2.0', required: false)
  sys_gio_dep = dependency('gio-2.0', required: false)
  if sys_glib_dep.found() and sys_gobject_dep.found() and sys_gio_dep.found()
    media_sys_core = static_library('dtk-media-system-core', media_core_sources,
      include_directories: media_inc,
      c_args: test_cargs + [
        '-DDTK_MEDIA_SYSTEM_TEST',
        '-DSTBI_NO_PNG',
        '-DSTBI_NO_LINEAR',
        '-fvisibility=hidden',
      ],
      dependencies: [sys_glib_dep, sys_gobject_dep, sys_gio_dep,
                     threads_dep, math_dep],
      install: false)
    media_sys_deps = [sys_glib_dep, sys_gobject_dep, sys_gio_dep,
                      threads_dep, math_dep]
    media_system_test = executable('test-media-system-glib',
      'tests/test-media-system.c',
      include_directories: media_inc,
      c_args: test_cargs + [
        '-DDTK_MEDIA_SYSTEM_TEST',
        '-DDTK_MEDIA_FIXTURE_DIR="@0@"'.format(media_fixture_dir),
      ],
      link_with: media_sys_core,
      dependencies: media_sys_deps)
    test('media-system-glib', media_system_test, timeout: 180)

    # Optional probe against the upstream GTK4 development stack (system
    # GLib/GObject/GIO as pulled in by gtk4; no DTK libraries linked).
    sys_gtk4_dep = dependency('gtk4', required: false)
    if sys_gtk4_dep.found()
      media_gtk4_test = executable('test-media-system-gtk4',
        'tests/test-media-system-gtk4.c',
        include_directories: media_inc,
        c_args: test_cargs + [
          '-DDTK_MEDIA_FIXTURE_DIR="@0@"'.format(media_fixture_dir),
        ],
        link_with: media_sys_core,
        dependencies: media_sys_deps + [sys_gtk4_dep])
      test('media-system-gtk4', media_gtk4_test, timeout: 180)
    endif
  endif
endif

if get_option('docs')
  media_doc_py = import('python').find_installation('python3')
  media_doc_out = join_paths(meson.current_build_dir(), 'gtkdoc', 'media')
  dtk_media_doc_t = custom_target('dtk-media-doc-stamp',
    output: 'dtk-media-doc.stamp',
    command: [
      media_doc_py, files('../tools/gtkdoc-build.py'),
      '--module=dtk-media',
      '--book-id=dtk-media',
      '--title=DTK Media Reference',
      '--out-dir=' + media_doc_out,
      '--stamp=' + join_paths(meson.current_build_dir(), 'gtkdoc', 'dtk-media-doc.stamp'),
      '--src-dir=' + join_paths(meson.current_source_dir(), 'include', 'dtk-media'),
      '--chapter=Media Types=dtk-media-types',
      '--chapter=Media Stream=dtk-media-stream',
      '--chapter=Audio Sink=dtk-media-sink',
      '--chapter=Media Image=dtk-media-image',
      '--ignore-headers=dtk-media.h',
      '--ignore-decorators=_GLIB_EXTERN|G_GNUC_|G_DEPRECATED|GLIB_DEPRECATED|GLIB_AVAILABLE|DTK_PUBLIC|DTK_MEDIA_API|DTW_API|G_BEGIN_DECLS|G_END_DECLS',
    ],
    build_by_default: false,
    build_always_stale: true)
  alias_target('dtk-media-doc', dtk_media_doc_t)
endif
