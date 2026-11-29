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

pg_status PG_CALL read(void* cookie, pg_bytes_view view) {
    auto& gate = *static_cast<polyglue::test::CallbackGate*>(cookie);
    gate.hold_callback();
    check(view.size == 2 && view.data[0] == 0 && view.data[1] == 255);
    return PG_OK;
}

}  // namespace

int main() {
    pg_token context{};
    pg_token owner{};
    const std::array<std::uint8_t, 2> input{0, 255};
    check(pg_context_open(&context) == PG_OK);
    check(pg_value_copy(context, PG_VALUE_BYTES, {input.data(), input.size()}, &owner) == PG_OK);

    polyglue::test::CallbackGate gate;
    // clang-format off
    std::thread reader([&] {
        check(pg_value_read(owner, PG_VALUE_BYTES, read, &gate) == PG_OK);
    });
    // clang-format on

    gate.wait_until_entered();
    check(pg_value_release(owner) == PG_OK);
    check(pg_value_read(owner, PG_VALUE_BYTES, read, &gate) == PG_STALE_HANDLE);
    check(pg_context_close(context) == PG_DRAIN_PENDING);
    check(pg_context_release(context) == PG_DRAIN_PENDING);
    gate.allow_return();
    reader.join();
    check(pg_context_release(context) == PG_OK);
}
