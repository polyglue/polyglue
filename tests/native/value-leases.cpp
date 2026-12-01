#include <polyglue/value.h>

#include <array>
#include <cstdint>
#include <cstdlib>
#include <thread>

#include "callback-gate.hpp"

namespace polyglue::test {

class ValueLeasesTest {
   public:
    static void check(bool condition) {
        if (!condition) {
            std::abort();
        }
    }

    static polyglue_status POLYGLUE_CALL read(void* cookie, polyglue_bytes_view view) {
        auto& gate = *static_cast<polyglue::test::CallbackGate*>(cookie);
        gate.holdCallback();
        check(view.size == 2 && view.data[0] == 0 && view.data[1] == 255);
        return POLYGLUE_OK;
    }
};

}  // namespace polyglue::test

using polyglue::test::ValueLeasesTest;

int main() {
    polyglue_token context{};
    polyglue_token owner{};
    const std::array<std::uint8_t, 2> input{0, 255};
    ValueLeasesTest::check(polyglue_context_open(nullptr, &context) == POLYGLUE_OK);
    ValueLeasesTest::check(polyglue_value_copy(context, POLYGLUE_VALUE_BYTES, {input.data(), input.size()}, &owner) == POLYGLUE_OK);

    polyglue::test::CallbackGate gate;
    // clang-format off
    std::thread reader([&] {
        ValueLeasesTest::check(polyglue_value_read(owner, POLYGLUE_VALUE_BYTES, ValueLeasesTest::read, &gate) == POLYGLUE_OK);
    });
    // clang-format on

    gate.waitUntilEntered();
    ValueLeasesTest::check(polyglue_value_release(owner) == POLYGLUE_OK);
    ValueLeasesTest::check(polyglue_value_read(owner, POLYGLUE_VALUE_BYTES, ValueLeasesTest::read, &gate) == POLYGLUE_STALE_HANDLE);
    ValueLeasesTest::check(polyglue_context_close(context) == POLYGLUE_DRAIN_PENDING);
    ValueLeasesTest::check(polyglue_context_release(context) == POLYGLUE_DRAIN_PENDING);
    gate.allowReturn();
    reader.join();
    ValueLeasesTest::check(polyglue_context_release(context) == POLYGLUE_OK);
}
