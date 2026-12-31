# SPDX-License-Identifier: LGPL-2.1-or-later
#
# DTK embedded font pipeline (build-time atlas + optional FreeType runtime).
# The embedded atlas is always built and linked as the internal static
# library `dtk-fonts`; optional FreeType support is a compile-time feature
# disabled by default so recovery/lean builds have no FreeType dependency.

_fs = import('fs')

if meson.is_cross_build()
  add_languages('c', native: true, required: true)
endif
font_host_cc = meson.get_compiler('c', native: true)
font_host_freetype = dependency('freetype2', native: true, required: false)
if not font_host_freetype.found()
  error('dtk/fonts build-time atlas generator requires host FreeType development files (pkg-config freetype2, native/build machine)')
endif
message('dtk/fonts: host FreeType @0@ (build-time atlas generator)'.format(font_host_freetype.version()))
font_host_math = font_host_cc.find_library('m', required: false)
font_host_deps = [font_host_freetype]
if font_host_math.found()
  font_host_deps += font_host_math
endif

font_gen = executable('dtk-font-atlas',
  'tools/dtk-font-atlas.c',
  c_args: ['-Wall', '-Wextra', '-Wstrict-prototypes', '-Wmissing-prototypes',
           '-D_GNU_SOURCE'],
  dependencies: font_host_deps,
  native: true,
  install: false)

glib_compile_resources = find_program('glib-compile-resources', native: true)

# --- Configure-time font discovery (Adwaita first, overridable) ----------
font_regular = get_option('font-regular')
if font_regular == ''
  foreach cand : [
      '/usr/share/fonts/Adwaita/AdwaitaSans-Regular.ttf',
      '/usr/share/fonts/adwaita/AdwaitaSans-Regular.ttf',
      '/usr/share/fonts/truetype/adwaita/AdwaitaSans-Regular.ttf',
      '/usr/local/share/fonts/Adwaita/AdwaitaSans-Regular.ttf',
    ]
    if font_regular == '' and _fs.exists(cand)
      font_regular = cand
    endif
  endforeach
else
  if not _fs.exists(font_regular)
    _abs = join_paths(meson.project_source_root(), font_regular)
    if _fs.exists(_abs)
      font_regular = _abs
    endif
  endif
endif
if font_regular == '' or not _fs.exists(font_regular)
  error('Adwaita Sans Regular not found; install adwaita-fonts or pass -Dfont-regular=/path/to/AdwaitaSans-Regular.ttf (or another TTF/OTF)')
endif

font_italic = get_option('font-italic')
if font_italic == ''
  foreach cand : [
      '/usr/share/fonts/Adwaita/AdwaitaSans-Italic.ttf',
      '/usr/share/fonts/adwaita/AdwaitaSans-Italic.ttf',
      '/usr/share/fonts/truetype/adwaita/AdwaitaSans-Italic.ttf',
      '/usr/local/share/fonts/Adwaita/AdwaitaSans-Italic.ttf',
    ]
    if font_italic == '' and _fs.exists(cand)
      font_italic = cand
    endif
  endforeach
else
  if not _fs.exists(font_italic)
    _abs = join_paths(meson.project_source_root(), font_italic)
    if _fs.exists(_abs)
      font_italic = _abs
    endif
  endif
  if not _fs.exists(font_italic)
    error('font-italic path not found: @0@'.format(font_italic))
  endif
endif

font_bold = get_option('font-bold')
if font_bold != ''
  if not _fs.exists(font_bold)
    _abs = join_paths(meson.project_source_root(), font_bold)
    if _fs.exists(_abs)
      font_bold = _abs
    endif
  endif
  if not _fs.exists(font_bold)
    error('font-bold path not found: @0@'.format(font_bold))
  endif
endif

font_mono = get_option('font-mono')
if font_mono == ''
  foreach cand : [
      '/usr/share/fonts/Adwaita/AdwaitaMono-Regular.ttf',
      '/usr/share/fonts/adwaita/AdwaitaMono-Regular.ttf',
      '/usr/share/fonts/truetype/adwaita/AdwaitaMono-Regular.ttf',
      '/usr/local/share/fonts/Adwaita/AdwaitaMono-Regular.ttf',
    ]
    if font_mono == '' and _fs.exists(cand)
      font_mono = cand
    endif
  endforeach
else
  if not _fs.exists(font_mono)
    _abs = join_paths(meson.project_source_root(), font_mono)
    if _fs.exists(_abs)
      font_mono = _abs
    endif
  endif
endif
if font_mono == '' or not _fs.exists(font_mono)
  error('Adwaita Mono Regular not found; install adwaita-fonts or pass -Dfont-mono=/path/to/AdwaitaMono-Regular.ttf')
endif

font_mono_bold = get_option('font-mono-bold')
if font_mono_bold == ''
  foreach cand : [
      '/usr/share/fonts/Adwaita/AdwaitaMono-Bold.ttf',
      '/usr/share/fonts/adwaita/AdwaitaMono-Bold.ttf',
      '/usr/share/fonts/truetype/adwaita/AdwaitaMono-Bold.ttf',
      '/usr/local/share/fonts/Adwaita/AdwaitaMono-Bold.ttf',
    ]
    if font_mono_bold == '' and _fs.exists(cand)
      font_mono_bold = cand
    endif
  endforeach
else
  if not _fs.exists(font_mono_bold)
    _abs = join_paths(meson.project_source_root(), font_mono_bold)
    if _fs.exists(_abs)
      font_mono_bold = _abs
    endif
  endif
  if not _fs.exists(font_mono_bold)
    error('font-mono-bold path not found: @0@'.format(font_mono_bold))
  endif
endif

font_mono_italic = get_option('font-mono-italic')
if font_mono_italic == ''
  foreach cand : [
      '/usr/share/fonts/Adwaita/AdwaitaMono-Italic.ttf',
      '/usr/share/fonts/adwaita/AdwaitaMono-Italic.ttf',
      '/usr/share/fonts/truetype/adwaita/AdwaitaMono-Italic.ttf',
      '/usr/local/share/fonts/Adwaita/AdwaitaMono-Italic.ttf',
    ]
    if font_mono_italic == '' and _fs.exists(cand)
      font_mono_italic = cand
    endif
  endforeach
else
  if not _fs.exists(font_mono_italic)
    _abs = join_paths(meson.project_source_root(), font_mono_italic)
    if _fs.exists(_abs)
      font_mono_italic = _abs
    endif
  endif
  if not _fs.exists(font_mono_italic)
    error('font-mono-italic path not found: @0@'.format(font_mono_italic))
  endif
endif

font_mono_bold_italic = get_option('font-mono-bold-italic')
if font_mono_bold_italic == ''
  foreach cand : [
      '/usr/share/fonts/Adwaita/AdwaitaMono-BoldItalic.ttf',
      '/usr/share/fonts/adwaita/AdwaitaMono-BoldItalic.ttf',
      '/usr/share/fonts/truetype/adwaita/AdwaitaMono-BoldItalic.ttf',
      '/usr/local/share/fonts/Adwaita/AdwaitaMono-BoldItalic.ttf',
    ]
    if font_mono_bold_italic == '' and _fs.exists(cand)
      font_mono_bold_italic = cand
    endif
  endforeach
else
  if not _fs.exists(font_mono_bold_italic)
    _abs = join_paths(meson.project_source_root(), font_mono_bold_italic)
    if _fs.exists(_abs)
      font_mono_bold_italic = _abs
    endif
  endif
  if not _fs.exists(font_mono_bold_italic)
    error('font-mono-bold-italic path not found: @0@'.format(font_mono_bold_italic))
  endif
endif

font_fallbacks = []
_fb_opt = get_option('font-fallback')
if _fb_opt != ''
  foreach p : _fb_opt.split(':')
    if not _fs.exists(p)
      _abs = join_paths(meson.project_source_root(), p)
      if _fs.exists(_abs)
        p = _abs
      endif
    endif
    if not _fs.exists(p)
      error('font-fallback path not found: @0@'.format(p))
    endif
    font_fallbacks += p
  endforeach
else
  foreach cand : [
      '/usr/share/fonts/noto/NotoSansSymbols-Regular.ttf',
      '/usr/share/fonts/truetype/noto/NotoSansSymbols-Regular.ttf',
      '/usr/share/fonts/noto/NotoSansMono-Regular.ttf',
      '/usr/share/fonts/truetype/noto/NotoSansMono-Regular.ttf',
      '/usr/share/fonts/dejavu/DejaVuSansMono.ttf',
      '/usr/share/fonts/truetype/dejavu/DejaVuSansMono.ttf',
    ]
    if _fs.exists(cand)
      font_fallbacks += cand
    endif
  endforeach
endif
message('dtk/fonts: regular=' + font_regular + ' mono=' + font_mono)
if font_italic != ''
  message('dtk/fonts: italic=' + font_italic)
endif
if font_fallbacks.length() > 0
  message('dtk/fonts: symbol fallbacks=' + ' '.join(font_fallbacks))
else
  warning('dtk/fonts: no symbol fallback fonts found (Noto Sans Symbols/Mono or DejaVu Sans Mono); some required symbol codepoints may resolve to .notdef')
endif

# --- Compact face ladder ---------------------------------------------------
# Tuned for CSS UI sizes and recovery text:
#  - Sans regular/bold 400/700 at 11,12,13,14,15,16,18,20,24,27,32 (variable
#    weight axis); 11px and 13px give compact UI labels exact-size faces
#    instead of clamping 11/13px to the 12px face.
#  - Sans italic 400 at 12,16 (other sizes use synthetic italic flag)
#  - Mono regular 400 at 12,14,16,20,24 (full coverage incl. box/arrows)
#  - Mono bold 700 at 16, mono italic 400/700 at 16 when the static files exist
# Missing Sans symbols are resolved at runtime through the matching Mono face
# (cross-face fallback) to avoid duplicating symbol bitmaps; Mono embeds only
# the small set of symbol gaps from Noto/DejaVu fallbacks.
_font_sans_sizes = [11, 12, 13, 14, 15, 16, 18, 20, 24, 27, 32]
_font_sans_weights = [400, 700]
_font_italic_sizes = [12, 16]
_font_mono_sizes = [12, 14, 16, 20, 24]
_font_mono_bold_sizes = [16]
_font_mono_italic_sizes = [16]

font_atlas_outputs = ['manifest.txt', 'dtk-fonts.gresource.xml']
foreach size : _font_sans_sizes
  foreach weight : _font_sans_weights
    font_atlas_outputs += 'sans-@0@-@1@.dtkfont'.format(weight, size)
  endforeach
endforeach
if font_italic != ''
  foreach size : _font_italic_sizes
    font_atlas_outputs += 'sansitalic-400-@0@.dtkfont'.format(size)
  endforeach
endif
foreach size : _font_mono_sizes
  font_atlas_outputs += 'mono-400-@0@.dtkfont'.format(size)
endforeach
if font_mono_bold != ''
  foreach size : _font_mono_bold_sizes
    font_atlas_outputs += 'mono-700-@0@.dtkfont'.format(size)
  endforeach
endif
if font_mono_italic != ''
  foreach size : _font_mono_italic_sizes
    font_atlas_outputs += 'monoitalic-400-@0@.dtkfont'.format(size)
    if font_mono_bold_italic != ''
      font_atlas_outputs += 'monoitalic-700-@0@.dtkfont'.format(size)
    endif
  endforeach
endif

font_gen_args = [
  font_gen,
  '--output-dir', '@OUTDIR@',
  '--regular', font_regular,
  '--mono', font_mono,
  '--sans-sizes', '11,12,13,14,15,16,18,20,24,27,32',
  '--sans-weights', '400,700',
  '--mono-sizes', '12,14,16,20,24',
  '--mono-weights', '400',
  # UI-sized upright faces use lossless 8-bit coverage so small text keeps
  # smooth antialiasing instead of 16-level (4bpp) quantization; large display
  # and italic faces stay 4bpp to keep the embedded resource compact.
  '--coverage-bits', 'selective',
]
if font_bold != ''
  font_gen_args += ['--bold', font_bold]
endif
if font_italic != ''
  font_gen_args += [
    '--italic', font_italic,
    '--sans-italic-sizes', '12,16',
    '--sans-italic-weights', '400',
  ]
endif
if font_mono_bold != ''
  font_gen_args += [
    '--mono-bold', font_mono_bold,
    '--mono-bold-sizes', '16',
  ]
endif
if font_mono_italic != ''
  font_gen_args += [
    '--mono-italic', font_mono_italic,
    '--mono-italic-sizes', '16',
    '--mono-italic-weights', font_mono_bold_italic != '' ? '400,700' : '400',
  ]
endif
if font_mono_bold_italic != ''
  font_gen_args += ['--mono-bold-italic', font_mono_bold_italic]
endif
foreach fb : font_fallbacks
  font_gen_args += ['--fallback', fb]
endforeach
if not get_option('font-compress')
  font_gen_args += ['--no-resource-compress']
endif

font_atlas_files = custom_target('dtk-font-atlas-files',
  output: font_atlas_outputs,
  command: font_gen_args,
  build_by_default: true,
  install: false)

font_resource_c = custom_target('dtk-font-resource-c',
  input: font_atlas_files,
  output: 'dtk-fonts-resource.c',
  command: [
    glib_compile_resources,
    '--generate-source',
    '--internal',
    '--c-name=dtk_fonts',
    '--target', '@OUTPUT@',
    '--sourcedir', '@OUTDIR@',
    join_paths(meson.current_build_dir(), 'dtk-fonts.gresource.xml'),
  ],
  build_by_default: true,
  install: false)

# --- Optional FreeType desktop backend ------------------------------------
freetype_opt = get_option('freetype')
freetype_enabled = false
freetype_dep = disabler()
if freetype_opt.disabled()
  freetype_enabled = false
elif freetype_opt.enabled()
  freetype_dep = dependency('freetype2', required: true)
  freetype_enabled = true
else
  freetype_dep = dependency('freetype2', required: false)
  freetype_enabled = freetype_dep.found()
endif
if freetype_enabled
  message('dtk-fonts: optional FreeType desktop runtime backend enabled (@0@)'.format(freetype_dep.version()))
else
  message('dtk-fonts: optional FreeType desktop runtime backend disabled')
endif

dtk_fonts_inc = include_directories('include', 'src')
dtk_fonts_sources = [
  'src/dtk-font.c',
  'src/dtk-font-shape.c',
  font_resource_c,
]
dtk_fonts_cargs = dtk_cargs + ['-DDTK_FONT_COMPILATION']
harfbuzz_enabled = false
if freetype_enabled
  dtk_fonts_sources += 'src/dtk-font-freetype.c'
  dtk_fonts_cargs += ['-DDTK_FONT_HAVE_FREETYPE']
  dtk_fonts_deps = dtk_deps + [freetype_dep]
  # Optional shaping layer: only probed when the FreeType desktop backend is
  # enabled. Default/recovery builds (-Dfreetype=disabled) never link or probe
  # HarfBuzz.
  harfbuzz_dep = dependency('harfbuzz', required: false, method: 'pkg-config')
  if harfbuzz_dep.found() and \
     cc.has_header('hb.h', dependencies: harfbuzz_dep) and \
     cc.has_header('hb-ft.h', dependencies: [harfbuzz_dep, freetype_dep])
    harfbuzz_enabled = true
    dtk_fonts_cargs += ['-DDTK_FONT_HAVE_HARFBUZZ']
    dtk_fonts_deps += harfbuzz_dep
    # Host HarfBuzz calls GLib Unicode helpers. DTK-core builds provide the
    # compatibility shim; system-core builds link genuine GLib, which already
    # exports those symbols (compiling the shim there would conflict).
    if get_option('core-backend') == 'dtk'
      dtk_fonts_sources += 'src/dtk-font-hb-compat.c'
      dtk_fonts_cargs += ['-DDTK_FONT_HAVE_HB_COMPAT']
    endif
  endif
else
  dtk_fonts_deps = dtk_deps
endif
if freetype_enabled
  if harfbuzz_enabled
    message('dtk-fonts: optional HarfBuzz shaping enabled (@0@)'.format(harfbuzz_dep.version()))
  else
    message('dtk-fonts: optional HarfBuzz shaping unavailable (legacy FT_Get_Kerning fallback)')
  endif
endif

# --- Optional Fontconfig system font backend ------------------------------
# Only available together with the FreeType desktop backend; default and
# recovery builds (-Dfreetype=disabled) never probe or link Fontconfig.
fontconfig_opt = get_option('fontconfig')
fontconfig_enabled = false
if fontconfig_opt.disabled()
  fontconfig_enabled = false
elif not freetype_enabled
  if fontconfig_opt.enabled()
    error('-Dfontconfig=enabled requires the FreeType desktop backend (-Dfreetype=enabled or auto)')
  endif
  fontconfig_enabled = false
elif fontconfig_opt.enabled()
  fontconfig_dep = dependency('fontconfig', required: true)
  fontconfig_enabled = true
else
  fontconfig_dep = dependency('fontconfig', required: false)
  fontconfig_enabled = fontconfig_dep.found()
endif
if fontconfig_enabled
  dtk_fonts_sources += 'src/dtk-font-fontconfig.c'
  dtk_fonts_cargs += ['-DDTK_FONT_HAVE_FONTCONFIG']
  dtk_fonts_deps += fontconfig_dep
  message('dtk-fonts: optional Fontconfig system font backend enabled (@0@)'.format(fontconfig_dep.version()))
else
  message('dtk-fonts: optional Fontconfig system font backend disabled')
endif

dtk_fonts = static_library('dtk-fonts',
  dtk_fonts_sources,
  include_directories: [inc, dtk_fonts_inc],
  c_args: dtk_fonts_cargs,
  link_args: dtk_link_args,
  dependencies: dtk_fonts_deps,
  install: false)

dtk_fonts_dep = declare_dependency(
  link_with: dtk_fonts,
  include_directories: dtk_fonts_inc,
  dependencies: dtk_fonts_deps)

if run_tests
  font_test = executable('test-dtk-font',
    'tests/test-dtk-font.c',
    include_directories: [inc, dtk_fonts_inc],
    c_args: test_cargs + [
      '-DDTK_GLIB_BUILD',
      '-DDTK_FONT_TEST_REGULAR_PATH="@0@"'.format(font_regular),
      '-DDTK_FONT_TEST_MONO_PATH="@0@"'.format(font_mono),
      '-DDTK_FONT_TEST_MONO_BOLD_PATH="@0@"'.format(font_mono_bold),
      '-DDTK_FONT_TEST_COMPRESSED=@0@'.format(get_option('font-compress') ? 1 : 0),
      '-DDTK_FONT_TEST_FREETYPE=@0@'.format(freetype_enabled ? 1 : 0),
    ],
    dependencies: dtk_fonts_dep)
  test('dtk-font', font_test, timeout: 120)

  font_fc_test = executable('test-dtk-font-fontconfig',
    'tests/test-dtk-font-fontconfig.c',
    include_directories: [inc, dtk_fonts_inc],
    c_args: test_cargs + [
      '-DDTK_FONT_TEST_HAS_FONTCONFIG=@0@'.format(fontconfig_enabled ? 1 : 0),
    ],
    dependencies: dtk_fonts_dep)
  test('dtk-font-fontconfig', font_fc_test, timeout: 120)

  font_test_py = import('python').find_installation('python3')
  font_gen_test_args = [
    files('tests/test-dtk-font-generator.py'),
    font_gen,
    font_regular,
    font_mono,
  ]
  if font_italic != ''
    font_gen_test_args += font_italic
  else
    font_gen_test_args += ''
  endif
  if font_mono_bold != ''
    font_gen_test_args += font_mono_bold
  else
    font_gen_test_args += ''
  endif
  if font_mono_italic != ''
    font_gen_test_args += font_mono_italic
  else
    font_gen_test_args += ''
  endif
  if font_mono_bold_italic != ''
    font_gen_test_args += font_mono_bold_italic
  else
    font_gen_test_args += ''
  endif
  test('dtk-font-generator', font_test_py,
    args: font_gen_test_args,
    timeout: 180)
endif
