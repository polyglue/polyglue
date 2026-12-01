#include "arithmetic-providers.hpp"

#include <cmath>
#include <limits>

namespace arithmetic {

const polyglue_arithmetic_interface_probe_table ArithmeticProviders::nativeTable = {{POLYGLUE_ABI_VERSION, sizeof(polyglue_arithmetic_interface_probe_table)}, echo, select, reset};

polyglue_status POLYGLUE_CALL ArithmeticProviders::echo(void*, polyglue_arithmetic_value_sample input, polyglue_arithmetic_value_sample* output, polyglue_error_details**) {
    if (input.index < 0) {
        return POLYGLUE_PROVIDER_FAILED;
    }

    *output = input;
    return POLYGLUE_OK;
}

polyglue_status POLYGLUE_CALL ArithmeticProviders::select(void*, uint64_t input, uint64_t* output, polyglue_error_details**) {
    *output = input ^ (UINT64_C(1) << 63);
    return POLYGLUE_OK;
}

polyglue_status POLYGLUE_CALL ArithmeticProviders::reset(void*, polyglue_error_details**) {
    return POLYGLUE_OK;
}

void POLYGLUE_CALL ArithmeticProviders::destroy(void*) {}

polyglue_status ArithmeticProviders::setService() {
    polyglue_token context{};
    polyglue_token owner{};
    auto status = polyglue_runtime_context(&context);

    if (status == POLYGLUE_OK) {
        status = polyglue_arithmetic_interface_probe_bind(context, &nativeTable, nullptr, destroy, &owner);
    }

    if (status != POLYGLUE_OK) {
        return status;
    }

    status = polyglue_service_set(polyglue_arithmetic_interface_probe_service_key(), owner);
    const auto released = polyglue_provider_release(owner);
    return status != POLYGLUE_OK ? status : released;
}

polyglue_status ArithmeticProviders::verifyService() {
    polyglue_token service{};
    const auto found = polyglue_service_get(polyglue_arithmetic_interface_probe_service_key(), &service);

    if (found != POLYGLUE_OK) {
        return found;
    }

    const auto status = verify(service);
    const auto released = polyglue_provider_release(service);
    return status != POLYGLUE_OK ? status : released;
}

polyglue_status ArithmeticProviders::verify(polyglue_token owner) {
    const polyglue_arithmetic_value_sample sample{{INT64_MIN, UINT64_MAX}, -17, 1, -0.0f, std::numeric_limits<double>::infinity()};
    polyglue_arithmetic_value_sample result{};
    const auto echoed = polyglue_arithmetic_call_probe_echo(owner, sample, &result, nullptr);

    if (echoed != POLYGLUE_OK) {
        return echoed;
    }

    if (result.values.signedValue != INT64_MAX || result.values.unsignedValue != UINT64_MAX || result.index != -17 || result.enabled != 0 || result.ratio != std::numeric_limits<float>::denorm_min() || !std::isnan(result.precision)) {
        return POLYGLUE_INTERNAL_ERROR;
    }

    uint64_t exact = 0;
    const auto selected = polyglue_arithmetic_call_probe_select(owner, UINT64_C(1) << 63, &exact, nullptr);

    if (selected != POLYGLUE_OK || exact != UINT64_MAX) {
        return POLYGLUE_INTERNAL_ERROR;
    }

    return polyglue_arithmetic_call_probe_reset(owner, nullptr);
}

}  // namespace arithmetic
