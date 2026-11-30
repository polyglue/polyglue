#include "polyglue-native.hpp"

#include <bit>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <limits>
#include <string_view>

#define CHECK(condition)                                                                 \
    do {                                                                                 \
        if (!(condition)) {                                                              \
            std::fprintf(stderr, "Check failed at line %d: %s\n", __LINE__, #condition); \
            std::abort();                                                                \
        }                                                                                \
    } while (0)

// Scalar, enum, flags and text constants are constexpr, so they are checked at compile time.
static_assert(limits::MAX_ITEMS == 128 && limits::ALIAS == limits::MAX_ITEMS);
static_assert(limits::SMALLEST == std::numeric_limits<int64_t>::min() && limits::LARGEST == std::numeric_limits<uint64_t>::max());
static_assert(limits::TINY == -128 && limits::ENABLED);
static_assert(limits::DEFAULT_LEVEL == limits::Level::High && limits::WRITE_ACCESS == limits::Access::Write);
static_assert(std::bit_cast<uint64_t>(limits::RATIO) == UINT64_C(0x3fb999999999999a));
static_assert(std::bit_cast<uint32_t>(limits::NEGATIVE_ZERO) == UINT32_C(0x80000000));
static_assert(limits::NAME == std::string_view("Ol\xc3\xa1 \"PolyGlue\" \?\?=") && limits::EMPTY.empty());

int main() {
    CHECK(limits::PRIMES == (std::vector<int32_t>{2, 3, 5, 7}) && limits::NOTHING.empty());
    CHECK(limits::WEIGHTS.size() == 3 && std::bit_cast<uint64_t>(limits::WEIGHTS[1]) == UINT64_C(0x8000000000000000) && limits::WEIGHTS[2] == 1e308);
    CHECK(limits::LABELS == (std::vector<std::string>{"a", "", "\xc3\xa7"}));
    CHECK(limits::LEVELS == (std::vector<limits::Level>{limits::Level::Low, limits::Level::High}));
    std::puts("C++ constants passed");
}
