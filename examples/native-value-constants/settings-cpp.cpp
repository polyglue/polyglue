#include <bit>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <limits>
#include <settings/Constants.hpp>
#include <string>
#include <vector>

#define CHECK(condition)                                                                 \
    do {                                                                                 \
        if (!(condition)) {                                                              \
            std::fprintf(stderr, "Check failed at line %d: %s\n", __LINE__, #condition); \
            std::abort();                                                                \
        }                                                                                \
    } while (0)

// Optional scalars are constexpr, so they are checked at compile time.
static_assert(!settings::MISSING && *settings::RETRIES == 3);
static_assert(*settings::FLOOR == std::numeric_limits<int64_t>::min() && *settings::CEILING == std::numeric_limits<uint64_t>::max());
static_assert(std::bit_cast<uint64_t>(*settings::OFFSET) == UINT64_C(0x8000000000000000));

int main() {
    CHECK(settings::SIGNATURE == (std::vector<std::uint8_t>{80, 0, 255}) && settings::BLANK.empty());
    CHECK(settings::GREETING == std::string("ol\xc3\xa1") && !settings::SILENCE);
    CHECK(settings::HEADER == (std::vector<std::uint8_t>{0, 255}));
    std::puts("C++ optional and bytes constants passed");
}
