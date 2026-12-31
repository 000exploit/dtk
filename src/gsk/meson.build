# SPDX-License-Identifier: LGPL-2.1-or-later
# DTK GSK + internal CPU paint layer + native SVG subsystem.

# --- internal: paint (src/gsk/paint) ---------------------------------------
# Optional AArch64 SVE2 kernels live in their own translation unit compiled
# with isolated target flags; baseline objects never see -march=...+sve2.
# -DDTK_NO_SVE2 / -DDTK_SCALAR / -DDTK_NO_IFUNC via -Dc_args disable the TU.
paint_c_args = dtk_cargs
paint_link_with = []
paint_sve2_enabled = false
if host_machine.cpu_family() == 'aarch64'
  _user_c_args = get_option('c_args')
  _disable_defs = false
  foreach _def : ['DTK_SCALAR', 'DTK_NO_IFUNC', 'DTK_NO_SVE2']
    _val = cc.get_define(_def, args: _user_c_args + dtk_cargs)
    if _val != '' and _val != '0'
      _disable_defs = true
    endif
  endforeach
  if not _disable_defs
    paint_sve2_enabled = cc.compiles('''
      #include <arm_sve.h>
      svuint32_t dtk_sve2_probe(svuint32_t v) {
        svbool_t pg = svwhilelt_b32_s32(0, 4);
        return svadd_u32_x(pg, v, v);
      }
      ''',
      args: dtk_cargs + ['-march=armv8-a+sve2'],
      name: 'aarch64 SVE2 intrinsics')
  endif
endif

if paint_sve2_enabled
  paint_sve2_internal = static_library('dtk-paint-sve2',
    ['paint/paint-sve2.c', 'paint/png-sve2.c'],
    include_directories: gfx_deps,
    c_args: dtk_cargs + ['-march=armv8-a+sve2', '-DDTK_ARCH_ENABLE_SVE2=1'],
    link_args: dtk_link_args,
    dependencies: gfx_deps_libs,
    install: false)
  paint_c_args += ['-DDTK_ARCH_ENABLE_SVE2=1']
  paint_link_with += [paint_sve2_internal]
endif

paint_sources = [
  'paint/paint.c',
  'paint/png.c',
]

# x86 translation units.  x86_64 uses a distinct SSE2 baseline TU plus
# optional SSSE3/SSE4.1/AVX2 TUs compiled with isolated target flags and
# ifunc dispatch.  x86_32 selects its ISA at compile time from the compiler
# target flags (K6/MMX/3DNow!, SSE, SSE2, SSSE3, SSE4.1, AVX2).
x86_64_enabled = host_machine.cpu_family() == 'x86_64'
x86_32_enabled = host_machine.cpu_family() == 'x86' or \
  host_machine.cpu_family() == 'i386' or host_machine.cpu_family() == 'i686'
if x86_64_enabled
  paint_sources += [
    'paint/paint-x86_64-sse2.c',
    'paint/png-x86_64-sse2.c',
  ]
  paint_x86_64_ssse3_enabled = false
  paint_x86_64_sse41_enabled = false
  paint_x86_64_avx2_enabled = false
  _user_c_args_x86 = get_option('c_args')
  _disable_x86_opts = false
  foreach _def : ['DTK_SCALAR', 'DTK_NO_IFUNC']
    _val = cc.get_define(_def, args: _user_c_args_x86 + dtk_cargs)
    if _val != '' and _val != '0'
      _disable_x86_opts = true
    endif
  endforeach
  if not _disable_x86_opts and dtk_ifunc_supported
    paint_x86_64_ssse3_enabled = cc.compiles('''
      #include <tmmintrin.h>
      __m128i dtk_x86_ssse3_probe(__m128i a, __m128i b) {
        return _mm_shuffle_epi8(a, b);
      }
      ''',
      args: dtk_cargs + ['-mssse3'],
      name: 'x86_64 SSSE3 intrinsics')
    paint_x86_64_sse41_enabled = cc.compiles('''
      #include <smmintrin.h>
      __m128i dtk_x86_sse41_probe(__m128i a, __m128i b) {
        return _mm_blendv_epi8(a, b, a);
      }
      ''',
      args: dtk_cargs + ['-mssse3', '-msse4.1'],
      name: 'x86_64 SSE4.1 intrinsics')
    paint_x86_64_avx2_enabled = cc.compiles('''
      #include <immintrin.h>
      __m256i dtk_x86_avx2_probe(__m256i a, __m256i b) {
        return _mm256_add_epi32(a, b);
      }
      ''',
      args: dtk_cargs + ['-mavx2'],
      name: 'x86_64 AVX2 intrinsics')
  endif
  if paint_x86_64_ssse3_enabled
    paint_x86_64_ssse3_internal = static_library('dtk-paint-x86_64-ssse3',
      ['paint/paint-x86_64-ssse3.c', 'paint/png-x86_64-ssse3.c'],
      include_directories: gfx_deps,
      c_args: dtk_cargs + ['-mssse3', '-DDTK_ARCH_ENABLE_X86_SSSE3=1'],
      link_args: dtk_link_args,
      dependencies: gfx_deps_libs,
      install: false)
    paint_c_args += ['-DDTK_ARCH_ENABLE_X86_SSSE3=1']
    paint_link_with += [paint_x86_64_ssse3_internal]
  endif
  if paint_x86_64_sse41_enabled
    paint_x86_64_sse41_internal = static_library('dtk-paint-x86_64-sse41',
      ['paint/paint-x86_64-sse41.c', 'paint/png-x86_64-sse41.c'],
      include_directories: gfx_deps,
      c_args: dtk_cargs + ['-mssse3', '-msse4.1', '-DDTK_ARCH_ENABLE_X86_SSE41=1'],
      link_args: dtk_link_args,
      dependencies: gfx_deps_libs,
      install: false)
    paint_c_args += ['-DDTK_ARCH_ENABLE_X86_SSE41=1']
    paint_link_with += [paint_x86_64_sse41_internal]
  endif
  if paint_x86_64_avx2_enabled
    paint_x86_64_avx2_internal = static_library('dtk-paint-x86_64-avx2',
      ['paint/paint-x86_64-avx2.c', 'paint/png-x86_64-avx2.c'],
      include_directories: gfx_deps,
      c_args: dtk_cargs + ['-mavx2', '-DDTK_ARCH_ENABLE_X86_AVX2=1'],
      link_args: dtk_link_args,
      dependencies: gfx_deps_libs,
      install: false)
    paint_c_args += ['-DDTK_ARCH_ENABLE_X86_AVX2=1']
    paint_link_with += [paint_x86_64_avx2_internal]
  endif
elif x86_32_enabled
  paint_sources += [
    'paint/paint-x86_32.c',
    'paint/png-x86_32.c',
  ]
  # i686-class toolchains that support GNU ifunc get runtime-dispatched
  # optional variants; the K6/i486 baseline (and DTK_NO_IFUNC builds) keeps
  # compile-time ISA selection in the baseline TU.
  if dtk_ifunc_supported
    _user_c_args_x86 = get_option('c_args')
    _disable_x86_opts = false
    foreach _def : ['DTK_SCALAR', 'DTK_NO_IFUNC']
      _val = cc.get_define(_def, args: _user_c_args_x86 + dtk_cargs)
      if _val != '' and _val != '0'
        _disable_x86_opts = true
      endif
    endforeach
    if not _disable_x86_opts
      x86_32_variants = [
        ['sse', '-msse', '-mno-sse2', 'DTK_ARCH_ENABLE_X86_SSE'],
        ['sse2', '-msse2', '', 'DTK_ARCH_ENABLE_X86_SSE2'],
        ['ssse3', '-mssse3', '', 'DTK_ARCH_ENABLE_X86_SSSE3'],
        ['sse41', '-msse4.1', '', 'DTK_ARCH_ENABLE_X86_SSE41'],
        ['avx2', '-mavx2', '', 'DTK_ARCH_ENABLE_X86_AVX2'],
      ]
      foreach _v : x86_32_variants
        _isa = _v[0]
        _flags = [_v[1]]
        if _v[2] != ''
          _flags += [_v[2]]
        endif
        _def = _v[3]
        _probe = '''
          #if defined(__SSE2__)
          #include <emmintrin.h>
          __m128i dtk_x86_32_probe(__m128i a, __m128i b) { return _mm_add_epi32(a, b); }
          #else
          #include <xmmintrin.h>
          __m128 dtk_x86_32_probe(__m128 a, __m128 b) { return _mm_add_ps(a, b); }
          #endif
          '''
        if cc.compiles(_probe, args: dtk_cargs + _flags,
                       name: 'x86_32 @0@ intrinsics'.format(_isa))
          _lib = static_library('dtk-paint-x86_32-' + _isa,
            ['paint/paint-x86_32-' + _isa + '.c',
             'paint/png-x86_32-' + _isa + '.c'],
            include_directories: gfx_deps,
            c_args: dtk_cargs + _flags + ['-D' + _def + '=1'],
            link_args: dtk_link_args,
            dependencies: gfx_deps_libs,
            install: false)
          paint_c_args += ['-D' + _def + '=1']
          paint_link_with += [_lib]
        endif
      endforeach
    endif
  endif
endif

paint_internal = static_library('dtk-paint',
  paint_sources,
  include_directories: gfx_deps,
  c_args: paint_c_args,
  link_args: dtk_link_args,
  link_with: paint_link_with,
  dependencies: gfx_deps_libs,
  install: false)

# --- internal: gsk ---------------------------------------------------------
gsk_sources = [
  'gskrendernode.c',
  'gsklayer.c',
  'gskrenderer.c',
  'dtk-renderer.c',
  'gskpath.c',
  'gskpathbuilder.c',
  'gskpathmeasure.c',
  'gskstroke.c',
  'gskfillstroke.c',
  'gskgradient.c',
  'gskraster.c',
  'gskgraphene.c',
]
if sysprof_enabled
  gsk_sources += ['gskvulkanprofiler.c']
endif

gsk_internal = static_library('dtk-gsk',
  gsk_sources,
  include_directories: gfx_deps,
  c_args: dtk_cargs,
  link_args: dtk_link_args,
  link_with: paint_internal,
  dependencies: gfx_deps_libs,
  install: false)

# SVG is a native GSK subsystem; its sources are compiled into the GTK
# library target (see src/gtk/meson.build) but owned here.
subdir('svg')

install_subdir('gsk',
  install_dir: get_option('includedir') / 'gtk-4.0')
install_data('graphene-gobject.h',
  install_dir: get_option('includedir') / 'gtk-4.0')
