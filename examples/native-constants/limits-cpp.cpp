#include <quotas/Constants.hpp>
#include <quotas/Level.hpp>
#include <quotas/Sharing.hpp>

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
static_assert(quotas::MAX_ITEMS == 128 && quotas::ALIAS == quotas::MAX_ITEMS);
static_assert(quotas::SMALLEST == std::numeric_limits<int64_t>::min() && quotas::LARGEST == std::numeric_limits<uint64_t>::max());
static_assert(quotas::TINY == -128 && quotas::ENABLED);
static_assert(quotas::DEFAULT_LEVEL == quotas::Level::High && quotas::WRITE_SHARING == quotas::Sharing::Write);
static_assert(std::bit_cast<uint64_t>(quotas::RATIO) == UINT64_C(0x3fb999999999999a));
static_assert(std::bit_cast<uint32_t>(quotas::NEGATIVE_ZERO) == UINT32_C(0x80000000));
static_assert(quotas::NAME == std::string_view("Ol\xc3\xa1 \"PolyGlue\" \?\?=") && quotas::EMPTY.empty());

int main() {
    CHECK(quotas::PRIMES == (std::vector<int32_t>{2, 3, 5, 7}) && quotas::NOTHING.empty());
    CHECK(quotas::WEIGHTS.size() == 3 && std::bit_cast<uint64_t>(quotas::WEIGHTS[1]) == UINT64_C(0x8000000000000000) && std::bit_cast<uint64_t>(quotas::WEIGHTS[2]) == UINT64_C(0x7fe1ccf385ebc8a0));
    CHECK(quotas::LABELS == (std::vector<std::string>{"a", "", "\xc3\xa7"}));
    CHECK(quotas::LEVELS == (std::vector<quotas::Level>{quotas::Level::Low, quotas::Level::High}));
    std::puts("C++ constants passed");
}
