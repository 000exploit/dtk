/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK internal architecture layer.
 *
 * Compile-time baseline ISA selection lives here; optional extensions use
 * separate translation units with isolated target flags and GNU ifunc
 * runtime dispatch (see paint-sve2.c and paint-x86-impl.h).  Escape switches
 * are compile-time only: -DDTK_SCALAR removes all SIMD kernels, -DDTK_NO_IFUNC
 * disables GNU ifunc (and therefore optional ifunc-dispatched extensions),
 * -DDTK_NO_SVE2 disables the SVE2 translation unit.
 *
 * Baseline NEON is available on AArch64 (ASIMD is part of the base ISA) and
 * on 32-bit ARM builds compiled for NEON (-march=armv7-a -mfpu=neon*), on
 * both little-endian and big-endian (BE8) targets.  ARMv7 NEON kernels use
 * the same DTK_HAVE_NEON dispatch path as AArch64 NEON, with AArch32-
 * compatible intrinsics/helpers (see dtk-neon.h) and explicit byte-order
 * handling for native 32-bit pixel words on big-endian.  SVE2 remains
 * AArch64-only and little-endian-only.
 *
 * x86_64 has SSE2 as its mandatory baseline (unless DTK_SCALAR); optional
 * SSSE3/SSE4.1/AVX2 variants live in isolated TUs and are selected by GNU
 * ifunc after CPUID/XGETBV probes.  x86_32 selects its ISA at compile time
 * from compiler target flags on baselines without ifunc (K6/i486: K6/MMX/
 * 3DNow!, SSE, SSE2, SSSE3, SSE4.1, AVX2), with scalar reference fallbacks;
 * when the Meson ifunc runtime probe confirms compiler+libc support (e.g.
 * i686 glibc) isolated x86_32 variants are runtime-dispatched instead.
 */
#ifndef DTK_ARCH_H
#define DTK_ARCH_H

#include <glib.h>
#include <stdint.h>

/* Host byte order.  The scalar pixel paths operate on native uint32_t
 * 0xAARRGGBB words and are endian-independent; NEON pixel kernels use the
 * DTK_NEON_CH_* channel indices from dtk-neon.h so the same code handles the
 * little-endian B,G,R,A and big-endian A,R,G,B in-memory byte layouts. */
#if defined(__BYTE_ORDER__) && defined(__ORDER_LITTLE_ENDIAN__) && \
    defined(__ORDER_BIG_ENDIAN__)
#define DTK_ARCH_LITTLE_ENDIAN (__BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__)
#define DTK_ARCH_BIG_ENDIAN (__BYTE_ORDER__ == __ORDER_BIG_ENDIAN__)
#else
#define DTK_ARCH_LITTLE_ENDIAN 1
#define DTK_ARCH_BIG_ENDIAN 0
#endif

#if defined(__aarch64__)
#define DTK_ARCH_AARCH64 1
#else
#define DTK_ARCH_AARCH64 0
#endif

#if defined(__arm__) && !defined(__aarch64__)
#define DTK_ARCH_ARM32 1
#else
#define DTK_ARCH_ARM32 0
#endif

#if defined(__x86_64__) || defined(__amd64__)
#define DTK_ARCH_X86_64 1
#else
#define DTK_ARCH_X86_64 0
#endif

#if defined(__i386__) && !defined(__x86_64__) && !defined(__amd64__)
#define DTK_ARCH_X86_32 1
#else
#define DTK_ARCH_X86_32 0
#endif

#define DTK_ARCH_X86 (DTK_ARCH_X86_64 || DTK_ARCH_X86_32)

/* ARMv7 NEON ABI: __ARM_NEON is defined by the compiler for NEON FPUs.
 * Supported on both little-endian and big-endian (BE8) ARMv7 targets; the
 * BE8 kernels in paint.c/png.c/drm-helpers.c select endian-correct channel
 * layouts and byte-order conversions explicitly. */
#if DTK_ARCH_ARM32 && defined(__ARM_NEON) && \
    (!defined(__ARM_ARCH) || __ARM_ARCH >= 7)
#define DTK_ARCH_ARM32_NEON 1
#else
#define DTK_ARCH_ARM32_NEON 0
#endif

/* Compile-time baseline: NEON/ASIMD is part of the AArch64 base ISA and is
 * enabled explicitly on 32-bit ARM builds via -mfpu=neon*.  AArch64 NEON
 * kernels keep their little-endian assumption; ARMv7 NEON supports both
 * byte orders. */
#if ((DTK_ARCH_AARCH64 && DTK_ARCH_LITTLE_ENDIAN) || DTK_ARCH_ARM32_NEON) && \
    !defined(DTK_SCALAR)
#define DTK_HAVE_NEON 1
#else
#define DTK_HAVE_NEON 0
#endif

/* x86_64 baseline SSE2 is mandatory in the x86_64 ABI. */
#if DTK_ARCH_X86_64 && !defined(DTK_SCALAR)
#define DTK_HAVE_X86_64_SSE2 1
#else
#define DTK_HAVE_X86_64_SSE2 0
#endif

/* x86_32 compile-time ISA matrix.  No GNU ifunc on x86_32: the compiler
 * target flags choose the active implementation.  A K6-class baseline
 * (-march=k6 -mmmx -m3dnow or -march=i486 -mmmx -m3dnow with SSE disabled)
 * has MMX/3DNow! but no SSE; SSE/SSE2/SSSE3/SSE4.1/AVX2 levels are enabled
 * only when the compiler defines the matching feature macro. */
#if DTK_ARCH_X86_32 && !defined(DTK_SCALAR)
#define DTK_HAVE_X86_32_SIMD 1
#else
#define DTK_HAVE_X86_32_SIMD 0
#endif
#if DTK_ARCH_X86_32 && defined(__MMX__)
#define DTK_X86_32_HAVE_MMX 1
#else
#define DTK_X86_32_HAVE_MMX 0
#endif
#if DTK_ARCH_X86_32 && defined(__3dNOW__)
#define DTK_X86_32_HAVE_3DNOW 1
#else
#define DTK_X86_32_HAVE_3DNOW 0
#endif
#if DTK_ARCH_X86_32 && defined(__SSE__)
#define DTK_X86_32_HAVE_SSE 1
#else
#define DTK_X86_32_HAVE_SSE 0
#endif
#if DTK_ARCH_X86_32 && defined(__SSE2__)
#define DTK_X86_32_HAVE_SSE2 1
#else
#define DTK_X86_32_HAVE_SSE2 0
#endif
#if DTK_ARCH_X86_32 && defined(__SSSE3__)
#define DTK_X86_32_HAVE_SSSE3 1
#else
#define DTK_X86_32_HAVE_SSSE3 0
#endif
#if DTK_ARCH_X86_32 && defined(__SSE4_1__)
#define DTK_X86_32_HAVE_SSE41 1
#else
#define DTK_X86_32_HAVE_SSE41 0
#endif
#if DTK_ARCH_X86_32 && defined(__AVX2__)
#define DTK_X86_32_HAVE_AVX2 1
#else
#define DTK_X86_32_HAVE_AVX2 0
#endif

/* GNU ifunc is available on AArch64 and x86_64 Linux toolchains, and on
 * x86_32 only when the Meson probe confirms the compiler/libc target
 * supports it (e.g. i686 glibc; i486/K6 musl falls back to compile-time
 * selection).  GCC's 32-bit ARM backend rejects the ifunc attribute, so
 * ARMv7 always selects its NEON ISA at compile time. */
#if (DTK_ARCH_AARCH64 || DTK_ARCH_X86_64 || DTK_ARCH_X86_32) && \
    defined(__GNUC__) && defined(__linux__) && \
    defined(DTK_ARCH_HAVE_IFUNC) && !defined(DTK_NO_IFUNC)
#define DTK_HAVE_IFUNC 1
#else
#define DTK_HAVE_IFUNC 0
#endif

/* x86_32 runtime ifunc dispatch is used only when the compiler/libc target
 * accepts GNU ifunc (e.g. i686-linux-gnu) and the build configured isolated
 * variants; i486/K6 musl baselines stay compile-time. */
#define DTK_HAVE_X86_32_IFUNC (DTK_ARCH_X86_32 && DTK_HAVE_IFUNC && DTK_HAVE_X86_32_SIMD)
#if DTK_HAVE_X86_32_IFUNC && defined(DTK_ARCH_ENABLE_X86_SSE) && \
    !defined(DTK_SCALAR)
#define DTK_HAVE_X86_32_SSE 1
#else
#define DTK_HAVE_X86_32_SSE 0
#endif
#if DTK_HAVE_X86_32_IFUNC && defined(DTK_ARCH_ENABLE_X86_SSE2) && \
    !defined(DTK_SCALAR)
#define DTK_HAVE_X86_32_SSE2 1
#else
#define DTK_HAVE_X86_32_SSE2 0
#endif
#if DTK_HAVE_X86_32_IFUNC && defined(DTK_ARCH_ENABLE_X86_SSSE3) && \
    !defined(DTK_SCALAR)
#define DTK_HAVE_X86_32_SSSE3 1
#else
#define DTK_HAVE_X86_32_SSSE3 0
#endif
#if DTK_HAVE_X86_32_IFUNC && defined(DTK_ARCH_ENABLE_X86_SSE41) && \
    !defined(DTK_SCALAR)
#define DTK_HAVE_X86_32_SSE41 1
#else
#define DTK_HAVE_X86_32_SSE41 0
#endif
#if DTK_HAVE_X86_32_IFUNC && defined(DTK_ARCH_ENABLE_X86_AVX2) && \
    !defined(DTK_SCALAR)
#define DTK_HAVE_X86_32_AVX2 1
#else
#define DTK_HAVE_X86_32_AVX2 0
#endif

/* x86_64 optional ISA variants.  The build system defines
 * DTK_ARCH_ENABLE_X86_SSSE3/SSE41/AVX2 only when the matching isolated TU
 * compiled successfully; they are only used with GNU ifunc. */
#if DTK_HAVE_X86_64_SSE2 && DTK_HAVE_IFUNC && \
    defined(DTK_ARCH_ENABLE_X86_SSSE3) && !defined(DTK_NO_IFUNC) && \
    !defined(DTK_SCALAR)
#define DTK_HAVE_X86_64_SSSE3 1
#else
#define DTK_HAVE_X86_64_SSSE3 0
#endif
#if DTK_HAVE_X86_64_SSE2 && DTK_HAVE_IFUNC && \
    defined(DTK_ARCH_ENABLE_X86_SSE41) && !defined(DTK_NO_IFUNC) && \
    !defined(DTK_SCALAR)
#define DTK_HAVE_X86_64_SSE41 1
#else
#define DTK_HAVE_X86_64_SSE41 0
#endif
#if DTK_HAVE_X86_64_SSE2 && DTK_HAVE_IFUNC && \
    defined(DTK_ARCH_ENABLE_X86_AVX2) && !defined(DTK_NO_IFUNC) && \
    !defined(DTK_SCALAR)
#define DTK_HAVE_X86_64_AVX2 1
#else
#define DTK_HAVE_X86_64_AVX2 0
#endif

/*
 * Optional SVE2 extension: the build system defines DTK_ARCH_ENABLE_SVE2=1
 * only when the SVE2 TU was successfully compiled with SVE2 target flags.
 * SVE2 is dispatched exclusively through GNU ifunc, so builds without
 * ifunc fall back to the baseline NEON or scalar path.
 */
#if DTK_ARCH_AARCH64 && DTK_HAVE_NEON && DTK_HAVE_IFUNC && \
    defined(DTK_ARCH_ENABLE_SVE2) && !defined(DTK_NO_SVE2) && \
    !defined(DTK_SCALAR) && !defined(DTK_NO_IFUNC)
#define DTK_HAVE_SVE2 1
#else
#define DTK_HAVE_SVE2 0
#endif

#if (DTK_ARCH_AARCH64 || DTK_ARCH_ARM32) && defined(__linux__)
#include <sys/auxv.h>
#if DTK_ARCH_AARCH64
#include <sys/prctl.h>
#endif
#ifndef HWCAP_ASIMD
#define HWCAP_ASIMD (1UL << 1)
#endif
#ifndef HWCAP_NEON
#define HWCAP_NEON (1UL << 12)
#endif
#ifndef HWCAP_SVE
#define HWCAP_SVE (1UL << 22)
#endif
#ifndef HWCAP2_SVE2
#define HWCAP2_SVE2 (1UL << 1)
#endif

/* Runtime feature probes.  These are inline so GNU ifunc resolvers can call
 * them without depending on an external symbol or library relocation order. */
static inline gboolean dtk_arch_cpu_has_neon(void)
{
#if DTK_ARCH_AARCH64
	return (getauxval(AT_HWCAP) & HWCAP_ASIMD) != 0;
#elif DTK_ARCH_ARM32_NEON
	/* Compiled-in NEON instructions require the kernel to have enabled
	 * the VFP/NEON context; HWCAP_NEON reports that on ARMv7 Linux. */
	return (getauxval(AT_HWCAP) & HWCAP_NEON) != 0;
#else
	return FALSE;
#endif
}

static inline gboolean dtk_arch_cpu_has_sve2(void)
{
#if DTK_ARCH_AARCH64
	unsigned long hwcap = getauxval(AT_HWCAP);
	if ((hwcap & HWCAP_SVE) == 0)
		return FALSE;
	return (getauxval(AT_HWCAP2) & HWCAP2_SVE2) != 0;
#else
	return FALSE;
#endif
}

/* SVE vector length in bytes without executing SVE instructions; returns 0
 * when SVE/SVE2 is unavailable. */
static inline int dtk_arch_cpu_sve_vector_bytes(void)
{
#if DTK_ARCH_AARCH64
	if (!dtk_arch_cpu_has_sve2())
		return 0;
	int vl = prctl(PR_SVE_GET_VL);
	if (vl < 0)
		return 0;
	return vl & 0xffff;
#else
	return 0;
#endif
}
#else
static inline gboolean dtk_arch_cpu_has_neon(void)
{
	return FALSE;
}

static inline gboolean dtk_arch_cpu_has_sve2(void)
{
	return FALSE;
}

static inline int dtk_arch_cpu_sve_vector_bytes(void)
{
	return 0;
}
#endif

/* x86 runtime CPU feature probes (CPUID + XGETBV for AVX OS state).  These
 * are self-contained inline helpers so ifunc resolvers do not depend on
 * libgcc initialisation or external libraries.  On x86_32 only ifunc-enabled
 * (e.g. i686-linux-gnu) builds use runtime probing; K6/i486 compile-time
 * builds use the compiler macros through the fallback branch below. */
#if (DTK_ARCH_X86_64 || (DTK_ARCH_X86_32 && DTK_HAVE_X86_32_IFUNC)) && \
    defined(__linux__)
static inline void dtk_x86_cpuid(guint32 leaf, guint32 subleaf, guint32 *eax,
				 guint32 *ebx, guint32 *ecx, guint32 *edx)
{
	guint32 a, b, c, d;
#if DTK_ARCH_X86_64
	__asm__ __volatile__("cpuid"
			     : "=a"(a), "=b"(b), "=c"(c), "=d"(d)
			     : "a"(leaf), "c"(subleaf));
#else
	b = 0;
	__asm__ __volatile__("xchgl %%ebx, %1\n\t"
			     "cpuid\n\t"
			     "xchgl %%ebx, %1"
			     : "=a"(a), "+r"(b), "=c"(c), "=d"(d)
			     : "0"(leaf), "2"(subleaf)
			     : "memory");
#endif
	*eax = a;
	*ebx = b;
	*ecx = c;
	*edx = d;
}

static inline guint64 dtk_x86_xgetbv(guint32 index)
{
	guint32 lo, hi;
	__asm__ __volatile__(".byte 0x0f, 0x01, 0xd0"
			     : "=a"(lo), "=d"(hi) : "c"(index));
	return ((guint64)hi << 32) | lo;
}

static inline guint32 dtk_x86_features(void)
{
	/* bit0 = valid, bit1 = SSSE3, bit2 = SSE4.1, bit3 = AVX,
	 * bit4 = AVX2, bit5 = SSE, bit6 = SSE2 */
	static guint32 cache;
	guint32 v = __atomic_load_n(&cache, __ATOMIC_ACQUIRE);
	if (v != 0)
		return v;
	guint32 eax, ebx, ecx, edx;
	dtk_x86_cpuid(0, 0, &eax, &ebx, &ecx, &edx);
	guint32 max_leaf = eax;
	guint32 f = 1u;
#if DTK_ARCH_X86_64
	f |= (1u << 5) | (1u << 6); /* x86_64 ABI guarantees SSE/SSE2 */
#endif
	if (max_leaf >= 1) {
		dtk_x86_cpuid(1, 0, &eax, &ebx, &ecx, &edx);
		if (edx & (1u << 25))
			f |= 1u << 5; /* SSE */
		if (edx & (1u << 26))
			f |= 1u << 6; /* SSE2 */
		if (ecx & (1u << 9))
			f |= 1u << 1; /* SSSE3 */
		if (ecx & (1u << 19))
			f |= 1u << 2; /* SSE4.1 */
		gboolean osxsave = (ecx & (1u << 27)) != 0;
		gboolean avx_cpu = (ecx & (1u << 28)) != 0;
		gboolean avx_os = FALSE;
		if (osxsave && avx_cpu) {
			guint64 xcr0 = dtk_x86_xgetbv(0);
			avx_os = (xcr0 & 0x6u) == 0x6u; /* XMM + YMM state */
		}
		if (avx_os)
			f |= 1u << 3; /* AVX */
		if (avx_os && max_leaf >= 7) {
			dtk_x86_cpuid(7, 0, &eax, &ebx, &ecx, &edx);
			if (ebx & (1u << 5))
				f |= 1u << 4; /* AVX2 */
		}
	}
	__atomic_store_n(&cache, f, __ATOMIC_RELEASE);
	return f;
}

static inline gboolean dtk_arch_cpu_has_sse(void)
{
	return (dtk_x86_features() & (1u << 5)) != 0;
}

static inline gboolean dtk_arch_cpu_has_sse2(void)
{
	return (dtk_x86_features() & (1u << 6)) != 0;
}

static inline gboolean dtk_arch_cpu_has_ssse3(void)
{
	return (dtk_x86_features() & (1u << 1)) != 0;
}

static inline gboolean dtk_arch_cpu_has_sse4_1(void)
{
	return (dtk_x86_features() & (1u << 2)) != 0;
}

static inline gboolean dtk_arch_cpu_has_avx(void)
{
	return (dtk_x86_features() & (1u << 3)) != 0;
}

static inline gboolean dtk_arch_cpu_has_avx2(void)
{
	return (dtk_x86_features() & (1u << 4)) != 0;
}
#else
static inline gboolean dtk_arch_cpu_has_sse(void)
{
#if DTK_ARCH_X86_32 && DTK_X86_32_HAVE_SSE
	return TRUE;
#else
	return FALSE;
#endif
}

static inline gboolean dtk_arch_cpu_has_sse2(void)
{
#if DTK_ARCH_X86_32 && DTK_X86_32_HAVE_SSE2
	return TRUE;
#else
	return FALSE;
#endif
}

static inline gboolean dtk_arch_cpu_has_ssse3(void)
{
#if DTK_ARCH_X86_32 && DTK_X86_32_HAVE_SSSE3
	return TRUE;
#else
	return FALSE;
#endif
}

static inline gboolean dtk_arch_cpu_has_sse4_1(void)
{
#if DTK_ARCH_X86_32 && DTK_X86_32_HAVE_SSE41
	return TRUE;
#else
	return FALSE;
#endif
}

static inline gboolean dtk_arch_cpu_has_avx(void)
{
#if DTK_ARCH_X86_32 && DTK_X86_32_HAVE_AVX2
	return TRUE;
#else
	return FALSE;
#endif
}

static inline gboolean dtk_arch_cpu_has_avx2(void)
{
#if DTK_ARCH_X86_32 && DTK_X86_32_HAVE_AVX2
	return TRUE;
#else
	return FALSE;
#endif
}
#endif

/* Human-readable compile-time ISA name for test/benchmark logs. */
static inline const char *dtk_arch_isa_name(void)
{
#if DTK_ARCH_AARCH64
#if DTK_HAVE_SVE2
	return "aarch64-neon-sve2-ifunc";
#else
	return "aarch64-neon";
#endif
#elif DTK_ARCH_ARM32
#if DTK_ARCH_ARM32_NEON && DTK_ARCH_BIG_ENDIAN
	return "armeb-neon";
#elif DTK_ARCH_ARM32_NEON
	return "armv7-neon";
#elif DTK_ARCH_BIG_ENDIAN
	return "armeb-scalar";
#else
	return "armv7-scalar";
#endif
#elif DTK_ARCH_X86_64
#if DTK_HAVE_X86_64_AVX2
	return "x86_64-sse2-avx2-ifunc";
#elif DTK_HAVE_X86_64_SSE41
	return "x86_64-sse2-sse41-ifunc";
#elif DTK_HAVE_X86_64_SSSE3
	return "x86_64-sse2-ssse3-ifunc";
#elif DTK_HAVE_X86_64_SSE2
	return "x86_64-sse2";
#else
	return "x86_64-scalar";
#endif
#elif DTK_ARCH_X86_32
#if defined(__AVX2__)
	return "x86_32-avx2";
#elif defined(__SSE4_1__)
	return "x86_32-sse4.1";
#elif defined(__SSSE3__)
	return "x86_32-ssse3";
#elif defined(__SSE2__)
	return "x86_32-sse2";
#elif defined(__SSE__)
	return "x86_32-sse";
#elif defined(__MMX__)
	return "x86_32-k6-mmx3dnow";
#else
	return "x86_32-scalar";
#endif
#else
	return "scalar";
#endif
}

/* GNU ifunc function attribute helper for internal dispatch tables. */
#if DTK_HAVE_IFUNC
#define DTK_ARCH_IFUNC(resolver) __attribute__((ifunc(#resolver)))
#else
#define DTK_ARCH_IFUNC(resolver)
#endif

#endif /* DTK_ARCH_H */
