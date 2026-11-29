#include <emscripten.h>
#include <emscripten/heap.h>

#include <polyglue/wasm-values.hpp>

#include "polyglue-native.h"

namespace wasm = polyglue::wasm;

namespace {

pg_status PG_CALL echo(void*, pg_arithmetic_value_sample input, pg_arithmetic_value_sample* output) {
    if (input.index < 0) {
        return PG_PROVIDER_FAILED;
    }

    *output = input;
    return PG_OK;
}

pg_status PG_CALL select(void*, uint64_t input, uint64_t* output) {
    *output = input ^ (UINT64_C(1) << 63);
    return PG_OK;
}

pg_status PG_CALL reset(void*) {
    return PG_OK;
}

void PG_CALL destroy(void*) {}

const pg_arithmetic_interface_probe_table native_table = {{PG_ABI_VERSION, sizeof(pg_arithmetic_interface_probe_table)}, echo, select, reset};

}  // namespace

extern "C" EMSCRIPTEN_KEEPALIVE pg_status pg_fixture_bind(std::uint32_t input, std::uint32_t output) {
    pg_token control{};

    if (!wasm::valid(output, sizeof(pg_token)) || !wasm::read_token(input, control)) {
        return PG_INVALID_ARGUMENT;
    }

    pg_token owner{};
    const auto status = pg_arithmetic_interface_probe_bind(control, &native_table, nullptr, destroy, &owner);

    if (status == PG_OK) {
        wasm::write_token(output, owner);
    }

    return status;
}

extern "C" EMSCRIPTEN_KEEPALIVE pg_status pg_fixture_check_host(std::uint32_t input) {
    pg_token owner{};

    if (!wasm::read_token(input, owner)) {
        return PG_INVALID_ARGUMENT;
    }

    const pg_arithmetic_value_sample sample{{INT64_MIN, UINT64_MAX}, -17};
    pg_arithmetic_value_sample result{};
    const auto echoed = pg_arithmetic_call_probe_echo(owner, sample, &result);

    if (echoed != PG_OK) {
        return echoed;
    }

    if (result.values.signed_value != INT64_MAX || result.values.unsigned_value != UINT64_MAX || result.index != -17) {
        return PG_INTERNAL_ERROR;
    }

    uint64_t exact = 0;
    const auto selected = pg_arithmetic_call_probe_select(owner, UINT64_C(1) << 63, &exact);

    if (selected != PG_OK || exact != UINT64_MAX) {
        return PG_INTERNAL_ERROR;
    }

    return pg_arithmetic_call_probe_reset(owner);
}

extern "C" EMSCRIPTEN_KEEPALIVE int pg_fixture_grow() {
    return emscripten_resize_heap(emscripten_get_heap_size() + 65536);
}
