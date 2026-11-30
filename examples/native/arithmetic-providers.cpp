#include "arithmetic-providers.h"

#include <cmath>
#include <limits>

namespace {

polyglue_status POLYGLUE_CALL echo(void*, polyglue_arithmetic_value_sample input, polyglue_arithmetic_value_sample* output) {
    if (input.index < 0) {
        return POLYGLUE_PROVIDER_FAILED;
    }

    *output = input;
    return POLYGLUE_OK;
}

polyglue_status POLYGLUE_CALL select(void*, uint64_t input, uint64_t* output) {
    *output = input ^ (UINT64_C(1) << 63);
    return POLYGLUE_OK;
}

polyglue_status POLYGLUE_CALL reset(void*) {
    return POLYGLUE_OK;
}

void POLYGLUE_CALL destroy(void*) {}

const polyglue_arithmetic_interface_probe_table native_table = {{POLYGLUE_ABI_VERSION, sizeof(polyglue_arithmetic_interface_probe_table)}, echo, select, reset};

}  // namespace

polyglue_status bind_arithmetic_provider(polyglue_token context, polyglue_token* owner) {
    return polyglue_arithmetic_interface_probe_bind(context, &native_table, nullptr, destroy, owner);
}

polyglue_status verify_arithmetic_provider(polyglue_token owner) {
    const polyglue_arithmetic_value_sample sample{{INT64_MIN, UINT64_MAX}, -17, 1, -0.0f, std::numeric_limits<double>::infinity()};
    polyglue_arithmetic_value_sample result{};
    const auto echoed = polyglue_arithmetic_call_probe_echo(owner, sample, &result);

    if (echoed != POLYGLUE_OK) {
        return echoed;
    }

    if (result.values.signed_value != INT64_MAX || result.values.unsigned_value != UINT64_MAX || result.index != -17 || result.enabled != 0 || result.ratio != std::numeric_limits<float>::denorm_min() || !std::isnan(result.precision)) {
        return POLYGLUE_INTERNAL_ERROR;
    }

    uint64_t exact = 0;
    const auto selected = polyglue_arithmetic_call_probe_select(owner, UINT64_C(1) << 63, &exact);

    if (selected != POLYGLUE_OK || exact != UINT64_MAX) {
        return POLYGLUE_INTERNAL_ERROR;
    }

    return polyglue_arithmetic_call_probe_reset(owner);
}
