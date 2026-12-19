// Force-included into N64Recomp-generated sources when compiling with Clang.
//
// recomp.h defines RECOMP_FUNC as `extern inline __attribute__((weak,noinline))`
// for Clang. That relies on C99 inline semantics, where `extern inline` emits
// a definition. This port compiles the generated files as C++, where an inline
// function is only emitted if its own translation unit uses it, so most
// recompiled functions would be missing at link time. GCC (Linux) and MSVC
// (Windows) use RECOMP_FUNC definitions without `inline` and are unaffected.
//
// `weak` alone still lets duplicate definitions merge at link time, and
// `noinline` still prevents inter-procedural optimisation across functions.
#pragma once

#include "recomp.h"

#if defined(__clang__) && !defined(_MSC_VER)
#undef RECOMP_FUNC
#define RECOMP_FUNC __attribute__((weak, noinline))
#endif

// Apple Silicon: make float-to-integer conversions match x86-64.
//
// The recompiled code converts floats to integers with plain C casts and
// lrint (TRUNC_W_S, CVT_W_S, S32(floorf(...)) and so on). For NaN or values
// outside the integer range C leaves the result undefined, and the CPUs
// differ: x86-64 returns the "integer indefinite" value (INT_MIN), while
// arm64 saturates (INT_MAX / INT_MIN) and turns NaN into 0. The Intel build
// is the reference the game was verified on, so arm64 reproduces the x86-64
// results exactly. In-range conversions are unchanged.
//
// TETRISPHERE_DEBUG_FCVT=1 logs the first out-of-range conversions to stderr.
// TETRISPHERE_ARM_NATIVE_FCVT=1 returns arm64's own results instead, for
// comparison.
#if (defined(__aarch64__) || defined(__arm64__)) && defined(__cplusplus)
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>

namespace tetrisphere_fcvt {

inline bool arm_native() {
    static const bool value = std::getenv("TETRISPHERE_ARM_NATIVE_FCVT") != nullptr;
    return value;
}

__attribute__((noinline, cold)) inline void report(const char* kind, double value) {
    static const bool enabled = std::getenv("TETRISPHERE_DEBUG_FCVT") != nullptr;
    static std::atomic<int> count{0};
    if (enabled && count.fetch_add(1, std::memory_order_relaxed) < 200) {
        std::fprintf(stderr, "[fcvt] %s out of range: %.17g\n", kind, value);
    }
}

// Saturating results, as arm64 produces them natively.
inline int64_t arm_s64(double v) {
    if (v != v) return 0;
    return v < 0 ? INT64_MIN : INT64_MAX;
}
inline int32_t arm_s32(double v) {
    if (v != v) return 0;
    return v < 0 ? INT32_MIN : INT32_MAX;
}

// Truncating conversions, as x86-64's cvttss2si / cvttsd2si.
inline int32_t trunc_s32(double v) {
    if (v > -2147483649.0 && v < 2147483648.0) return static_cast<int32_t>(v);
    report("trunc.w", v);
    return arm_native() ? arm_s32(v) : INT32_MIN;
}
inline int64_t trunc_s64(double v) {
    if (v >= -9223372036854775808.0 && v < 9223372036854775808.0) return static_cast<int64_t>(v);
    report("trunc.l", v);
    return arm_native() ? arm_s64(v) : INT64_MIN;
}

// Rounding-mode-aware conversions: recomp.h uses (int32_t)lrint(v), and
// x86-64's lrint returns INT64_MIN when out of range.
inline int64_t rint_s64(double v, const char* kind) {
    double r = std::nearbyint(v);
    if (r >= -9223372036854775808.0 && r < 9223372036854775808.0) return static_cast<int64_t>(r);
    report(kind, v);
    return arm_native() ? arm_s64(r) : INT64_MIN;
}

// S32()/S64() are applied both to integer registers and to floorf/ceilf
// results; only the floating-point overloads change anything.
template <typename T> constexpr int32_t s32(T v) { return static_cast<int32_t>(v); }
inline int32_t s32(float v) { return trunc_s32(v); }
inline int32_t s32(double v) { return trunc_s32(v); }
template <typename T> constexpr int64_t s64(T v) { return static_cast<int64_t>(v); }
inline int64_t s64(float v) { return trunc_s64(v); }
inline int64_t s64(double v) { return trunc_s64(v); }

} // namespace tetrisphere_fcvt

#undef S32
#define S32(val) tetrisphere_fcvt::s32(val)
#undef S64
#define S64(val) tetrisphere_fcvt::s64(val)
#undef TRUNC_W_S
#define TRUNC_W_S(val) tetrisphere_fcvt::trunc_s32(val)
#undef TRUNC_W_D
#define TRUNC_W_D(val) tetrisphere_fcvt::trunc_s32(val)
#undef TRUNC_L_S
#define TRUNC_L_S(val) tetrisphere_fcvt::trunc_s64(val)
#undef TRUNC_L_D
#define TRUNC_L_D(val) tetrisphere_fcvt::trunc_s64(val)
#undef CVT_W_S
#define CVT_W_S(val) static_cast<int32_t>(tetrisphere_fcvt::rint_s64(val, "cvt.w.s"))
#undef CVT_W_D
#define CVT_W_D(val) static_cast<int32_t>(tetrisphere_fcvt::rint_s64(val, "cvt.w.d"))
#undef CVT_L_S
#define CVT_L_S(val) tetrisphere_fcvt::rint_s64(val, "cvt.l.s")
#undef CVT_L_D
#define CVT_L_D(val) tetrisphere_fcvt::rint_s64(val, "cvt.l.d")
#endif
