# SPDX-License-Identifier: LGPL-2.1-or-later
# DTK GDK core, backends (headless/wayland/drm) and direct Wayland transport.

# Standalone internal Wayland wire-protocol client (no libwayland dependency).
if get_option('wayland')
  subdir('wayland')
endif

backend_wayland = get_option('backend-wayland')
if backend_wayland
  if not get_option('wayland')
    error('backend-wayland requires the Wayland transport (-Dwayland=true)')
  endif
  message('DTK graphics: backend-wayland enabled')
endif
backend_drm = get_option('backend-drm')
if backend_drm
  drm_dep = dependency('libdrm', required: false)
  if not drm_dep.found()
    error('backend-drm=true requires libdrm development files (pkg-config libdrm)')
  endif
  message('DTK graphics: backend-drm enabled (libdrm @0@)'.format(drm_dep.version()))
endif

if backend_wayland
  gfx_backend_cargs += ['-DDTK_GFX_ENABLE_WAYLAND']
  gfx_backend_sources += [
    'backends/wayland.c',
    'wayland/dtw-wire.c',
    'wayland/dtw-display.c',
    'wayland/dtw-keysyms.c',
    'wayland/dtw-xkb.c',
  ]
  gfx_backend_inc += include_directories('wayland')
  xkbcommon_dep = dependency('xkbcommon', required: false)
  if xkbcommon_dep.found()
    gfx_backend_cargs += ['-DDTK_WAYLAND_HAVE_XKBCOMMON']
    gfx_backend_deps += xkbcommon_dep
    gfx_deps_libs += xkbcommon_dep
    _gtk4_private_libs += ['-lxkbcommon']
  endif
endif
drm_link_with = []
if backend_drm
  gfx_backend_cargs += ['-DDTK_GFX_ENABLE_DRM']
  gfx_backend_sources += [
    'backends/drm.c',
    'backends/drm-helpers.c',
    'backends/drm-input.c',
  ]
  drm_x86_64_enabled = host_machine.cpu_family() == 'x86_64'
  drm_x86_32_enabled = host_machine.cpu_family() == 'x86' or \
    host_machine.cpu_family() == 'i386' or host_machine.cpu_family() == 'i686'
  if drm_x86_64_enabled
    gfx_backend_sources += ['backends/drm-x86_64-sse2.c']
  elif drm_x86_32_enabled
    gfx_backend_sources += ['backends/drm-x86_32.c']
  endif
  drm_sve2_enabled = false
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
      drm_sve2_enabled = cc.compiles('''
        #include <arm_sve.h>
        svuint32_t dtk_drm_sve2_probe(svuint32_t v) {
          svbool_t pg = svwhilelt_b32_s32(0, 4);
          return svadd_u32_x(pg, v, v);
        }
        ''',
        args: dtk_cargs + ['-march=armv8-a+sve2'],
        name: 'aarch64 DRM SVE2 intrinsics')
    endif
  endif
  if drm_sve2_enabled
    drm_sve2_internal = static_library('dtk-drm-sve2',
      ['backends/drm-sve2.c'],
      include_directories: gfx_deps,
      c_args: dtk_cargs + ['-march=armv8-a+sve2', '-DDTK_ARCH_ENABLE_SVE2=1'],
      link_args: dtk_link_args,
      dependencies: gfx_deps_libs,
      install: false)
    gfx_backend_cargs += ['-DDTK_ARCH_ENABLE_SVE2=1']
    drm_link_with += [drm_sve2_internal]
  endif
  if drm_x86_64_enabled
    drm_x86_64_ssse3_enabled = false
    drm_x86_64_sse41_enabled = false
    drm_x86_64_avx2_enabled = false
    _user_c_args_x86 = get_option('c_args')
    _disable_x86_opts = false
    foreach _def : ['DTK_SCALAR', 'DTK_NO_IFUNC']
      _val = cc.get_define(_def, args: _user_c_args_x86 + dtk_cargs)
      if _val != '' and _val != '0'
        _disable_x86_opts = true
      endif
    endforeach
    if not _disable_x86_opts and dtk_ifunc_supported
      drm_x86_64_ssse3_enabled = cc.compiles('''
        #include <tmmintrin.h>
        __m128i dtk_drm_x86_ssse3_probe(__m128i a, __m128i b) {
          return _mm_shuffle_epi8(a, b);
        }
        ''',
        args: dtk_cargs + ['-mssse3'],
        name: 'x86_64 DRM SSSE3 intrinsics')
      drm_x86_64_sse41_enabled = cc.compiles('''
        #include <smmintrin.h>
        __m128i dtk_drm_x86_sse41_probe(__m128i a, __m128i b) {
          return _mm_blendv_epi8(a, b, a);
        }
        ''',
        args: dtk_cargs + ['-mssse3', '-msse4.1'],
        name: 'x86_64 DRM SSE4.1 intrinsics')
      drm_x86_64_avx2_enabled = cc.compiles('''
        #include <immintrin.h>
        __m256i dtk_drm_x86_avx2_probe(__m256i a, __m256i b) {
          return _mm256_add_epi32(a, b);
        }
        ''',
        args: dtk_cargs + ['-mavx2'],
        name: 'x86_64 DRM AVX2 intrinsics')
    endif
    if drm_x86_64_ssse3_enabled
      drm_x86_64_ssse3_internal = static_library('dtk-drm-x86_64-ssse3',
        ['backends/drm-x86_64-ssse3.c'],
        include_directories: gfx_deps,
        c_args: dtk_cargs + ['-mssse3', '-DDTK_ARCH_ENABLE_X86_SSSE3=1'],
        link_args: dtk_link_args,
        dependencies: gfx_deps_libs,
        install: false)
      gfx_backend_cargs += ['-DDTK_ARCH_ENABLE_X86_SSSE3=1']
      drm_link_with += [drm_x86_64_ssse3_internal]
    endif
    if drm_x86_64_sse41_enabled
      drm_x86_64_sse41_internal = static_library('dtk-drm-x86_64-sse41',
        ['backends/drm-x86_64-sse41.c'],
        include_directories: gfx_deps,
        c_args: dtk_cargs + ['-mssse3', '-msse4.1', '-DDTK_ARCH_ENABLE_X86_SSE41=1'],
        link_args: dtk_link_args,
        dependencies: gfx_deps_libs,
        install: false)
      gfx_backend_cargs += ['-DDTK_ARCH_ENABLE_X86_SSE41=1']
      drm_link_with += [drm_x86_64_sse41_internal]
    endif
    if drm_x86_64_avx2_enabled
      drm_x86_64_avx2_internal = static_library('dtk-drm-x86_64-avx2',
        ['backends/drm-x86_64-avx2.c'],
        include_directories: gfx_deps,
        c_args: dtk_cargs + ['-mavx2', '-DDTK_ARCH_ENABLE_X86_AVX2=1'],
        link_args: dtk_link_args,
        dependencies: gfx_deps_libs,
        install: false)
      gfx_backend_cargs += ['-DDTK_ARCH_ENABLE_X86_AVX2=1']
      drm_link_with += [drm_x86_64_avx2_internal]
    endif
  endif
  if drm_x86_32_enabled and dtk_ifunc_supported
    _user_c_args_x86 = get_option('c_args')
    _disable_x86_opts = false
    foreach _def : ['DTK_SCALAR', 'DTK_NO_IFUNC']
      _val = cc.get_define(_def, args: _user_c_args_x86 + dtk_cargs)
      if _val != '' and _val != '0'
        _disable_x86_opts = true
      endif
    endforeach
    if not _disable_x86_opts
      drm_x86_32_variants = [
        ['sse', '-msse', '-mno-sse2', 'DTK_ARCH_ENABLE_X86_SSE'],
        ['sse2', '-msse2', '', 'DTK_ARCH_ENABLE_X86_SSE2'],
        ['ssse3', '-mssse3', '', 'DTK_ARCH_ENABLE_X86_SSSE3'],
        ['sse41', '-msse4.1', '', 'DTK_ARCH_ENABLE_X86_SSE41'],
        ['avx2', '-mavx2', '', 'DTK_ARCH_ENABLE_X86_AVX2'],
      ]
      foreach _v : drm_x86_32_variants
        _isa = _v[0]
        _flags = [_v[1]]
        if _v[2] != ''
          _flags += [_v[2]]
        endif
        _def = _v[3]
        _probe = '''
          #if defined(__SSE2__)
          #include <emmintrin.h>
          __m128i dtk_drm_x86_32_probe(__m128i a, __m128i b) { return _mm_add_epi32(a, b); }
          #else
          #include <xmmintrin.h>
          __m128 dtk_drm_x86_32_probe(__m128 a, __m128 b) { return _mm_add_ps(a, b); }
          #endif
          '''
        if cc.compiles(_probe, args: dtk_cargs + _flags,
                       name: 'x86_32 DRM @0@ intrinsics'.format(_isa))
          _lib = static_library('dtk-drm-x86_32-' + _isa,
            ['backends/drm-x86_32-' + _isa + '.c'],
            include_directories: gfx_deps,
            c_args: dtk_cargs + _flags + ['-D' + _def + '=1'],
            link_args: dtk_link_args,
            dependencies: gfx_deps_libs,
            install: false)
          gfx_backend_cargs += ['-D' + _def + '=1']
          drm_link_with += [_lib]
        endif
      endforeach
    endif
  endif
  gfx_backend_deps += drm_dep
  gfx_deps_libs += drm_dep
  _gtk4_private_libs += ['-ldrm']
  if cc.has_function('drmModeCreateDumbBuffer',
      dependencies: drm_dep,
      prefix: '#include <xf86drmMode.h>')
    gfx_backend_cargs += ['-DDTK_DRM_HAVE_MODERN_DUMB_API']
  endif
endif

# --- internal: gdk ---------------------------------------------------------
gdk_internal = static_library('dtk-gdk',
  [
    'gdktypes.c',
    'gdkevents.c',
    'gdkdisplay.c',
    'gdkdisplaymanager.c',
    'gdkdrag.c',
    'gdksurface.c',
    'gdktoplevel.c',
    'gdkframeclock.c',
    'gdkseat.c',
    'gdkcursor.c',
    'gdkpopup.c',
    'gdkclipboard.c',
    'gdkcontentprovider.c',
  'gdkapplaunchcontext.c',
    'gdkpaintable.c',
    'gdktexture.c',
    'gdksnapshot.c',
    'backends/register.c',
    'backends/headless.c',
  ] + gfx_backend_sources,
  include_directories: gfx_deps + gfx_backend_inc,
  c_args: dtk_cargs + gfx_backend_cargs,
  link_args: dtk_link_args,
  link_with: [gsk_internal, paint_internal] + drm_link_with,
  dependencies: gfx_deps_libs + gfx_backend_deps,
  install: false)

install_subdir('gdk',
  install_dir: get_option('includedir') / 'gtk-4.0')
