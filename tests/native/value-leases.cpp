#include <polyglue/value.h>

#include <array>
#include <cstdint>
#include <cstdlib>
#include <thread>

#include "callback-gate.hpp"

namespace {

void check(bool condition) {
    if (!condition) {
        std::abort();
    }
}

polyglue_status POLYGLUE_CALL read(void* cookie, polyglue_bytes_view view) {
    auto& gate = *static_cast<polyglue::test::CallbackGate*>(cookie);
    gate.hold_callback();
    check(view.size == 2 && view.data[0] == 0 && view.data[1] == 255);
    return POLYGLUE_OK;
}

}  // namespace

int main() {
    polyglue_token context{};
    polyglue_token owner{};
    const std::array<std::uint8_t, 2> input{0, 255};
    check(polyglue_context_open(&context) == POLYGLUE_OK);
    check(polyglue_value_copy(context, POLYGLUE_VALUE_BYTES, {input.data(), input.size()}, &owner) == POLYGLUE_OK);

    polyglue::test::CallbackGate gate;
    // clang-format off
    std::thread reader([&] {
        check(polyglue_value_read(owner, POLYGLUE_VALUE_BYTES, read, &gate) == POLYGLUE_OK);
    });
    // clang-format on

    gate.wait_until_entered();
    check(polyglue_value_release(owner) == POLYGLUE_OK);
    check(polyglue_value_read(owner, POLYGLUE_VALUE_BYTES, read, &gate) == POLYGLUE_STALE_HANDLE);
    check(polyglue_context_close(context) == POLYGLUE_DRAIN_PENDING);
    check(polyglue_context_release(context) == POLYGLUE_DRAIN_PENDING);
    gate.allow_return();
    reader.join();
    check(polyglue_context_release(context) == POLYGLUE_OK);
}
