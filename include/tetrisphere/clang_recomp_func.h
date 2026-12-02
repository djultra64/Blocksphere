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
