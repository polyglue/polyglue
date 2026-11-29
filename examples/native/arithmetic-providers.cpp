#include "arithmetic-providers.h"

#include <cmath>
#include <limits>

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

pg_status bind_arithmetic_provider(pg_token context, pg_token* owner) {
    return pg_arithmetic_interface_probe_bind(context, &native_table, nullptr, destroy, owner);
}

pg_status verify_arithmetic_provider(pg_token owner) {
    const pg_arithmetic_value_sample sample{{INT64_MIN, UINT64_MAX}, -17, 1, -0.0f, std::numeric_limits<double>::infinity()};
    pg_arithmetic_value_sample result{};
    const auto echoed = pg_arithmetic_call_probe_echo(owner, sample, &result);

    if (echoed != PG_OK) {
        return echoed;
    }

    if (result.values.signed_value != INT64_MAX || result.values.unsigned_value != UINT64_MAX || result.index != -17 || result.enabled != 0 || result.ratio != std::numeric_limits<float>::denorm_min() || !std::isnan(result.precision)) {
        return PG_INTERNAL_ERROR;
    }

    uint64_t exact = 0;
    const auto selected = pg_arithmetic_call_probe_select(owner, UINT64_C(1) << 63, &exact);

    if (selected != PG_OK || exact != UINT64_MAX) {
        return PG_INTERNAL_ERROR;
    }

    return pg_arithmetic_call_probe_reset(owner);
}
