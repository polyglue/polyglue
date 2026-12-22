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

    static abi::Status POLYGLUE_CALL read(void* cookie, abi::BytesView view) {
        auto& gate = *static_cast<polyglue::test::CallbackGate*>(cookie);
        gate.holdCallback();
        check(view.size == 2 && view.data[0] == 0 && view.data[1] == 255);
        return Status::Ok;
    }
};

}  // namespace polyglue::test

using polyglue::test::ValueLeasesTest;

int main() {
    polyglue::abi::Token context{};
    polyglue::abi::Token owner{};
    const std::array<std::uint8_t, 2> input{0, 255};
    ValueLeasesTest::check(polyglue_context_open(nullptr, &context, nullptr) == polyglue::Status::Ok);
    ValueLeasesTest::check(polyglue_value_copy(context, polyglue::abi::valueBytes, {input.data(), input.size()}, &owner, nullptr) == polyglue::Status::Ok);

    polyglue::test::CallbackGate gate;
    // clang-format off
    std::thread reader([&] {
        ValueLeasesTest::check(polyglue_value_read(owner, polyglue::abi::valueBytes, ValueLeasesTest::read, &gate, nullptr) == polyglue::Status::Ok);
    });
    // clang-format on

    gate.waitUntilEntered();
    ValueLeasesTest::check(polyglue_value_release(owner, nullptr) == polyglue::Status::Ok);
    ValueLeasesTest::check(polyglue_value_read(owner, polyglue::abi::valueBytes, ValueLeasesTest::read, &gate, nullptr) == polyglue::Status::StaleHandle);
    ValueLeasesTest::check(polyglue_context_close(context, nullptr) == polyglue::Status::DrainPending);
    ValueLeasesTest::check(polyglue_context_release(context, nullptr) == polyglue::Status::DrainPending);
    gate.allowReturn();
    reader.join();
    ValueLeasesTest::check(polyglue_context_release(context, nullptr) == polyglue::Status::Ok);
}
