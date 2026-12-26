#include "tetrisphere/clang_recomp_func.h"

#include <cassert>
#include <limits>

int main() {
    const auto nan = std::numeric_limits<double>::quiet_NaN();
    const auto inf = std::numeric_limits<double>::infinity();
    assert(TRUNC_W_D(nan) == INT32_MIN);
    assert(TRUNC_W_D(2147483648.0) == INT32_MIN);
    assert(TRUNC_W_D(2147483647.9) == INT32_MAX);
    assert(TRUNC_W_S(-3.75f) == -3);
    assert(TRUNC_L_D(inf) == INT64_MIN);
    assert(TRUNC_L_D(-inf) == INT64_MIN);
    assert(CVT_L_D(nan) == INT64_MIN);
    assert(CVT_W_D(nan) == 0);
    assert(CVT_W_S(2.5f) == 2 && CVT_W_S(3.5f) == 4);
    assert(S32(inf) == INT32_MIN && S64(nan) == INT64_MIN);
    static_assert(S32(0xffffffffu) == -1);
    static_assert(S64(42) == 42);
}
