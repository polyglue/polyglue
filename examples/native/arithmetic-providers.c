#include "arithmetic-providers.h"

#include <arithmetic/probe.h>
#include <arithmetic/sample.h>
#include <float.h>
#include <math.h>
#include <polyglue/service.h>

static polyglue_status arithmetic_providers_echo(void* cookie, arithmetic_sample input, polyglue_reply* reply, polyglue_error_details** details) {
    (void)cookie;

    if (input.index < 0) {
        return POLYGLUE_PROVIDER_FAILED;
    }

    return polyglue_submit(reply, &input, sizeof(input), details);
}

static polyglue_status arithmetic_providers_select(void* cookie, uint64_t input, polyglue_reply* reply, polyglue_error_details** details) {
    (void)cookie;
    const uint64_t value = input ^ (UINT64_C(1) << 63);
    return polyglue_submit(reply, &value, sizeof(value), details);
}

static polyglue_status arithmetic_providers_reset(void* cookie, polyglue_error_details** details) {
    (void)cookie;
    (void)details;
    return POLYGLUE_OK;
}

static const arithmetic_probe_table nativeTable = {arithmetic_providers_echo, arithmetic_providers_select, arithmetic_providers_reset};

polyglue_status arithmetic_providers_set_service(void) {
    polyglue_token owner = POLYGLUE_TOKEN_INIT;
    polyglue_status status = arithmetic_probe_implement(&nativeTable, NULL, NULL, NULL, &owner, NULL);

    if (status != POLYGLUE_OK) {
        return status;
    }

    status = polyglue_service_set(polyglue_service("arithmetic.Probe"), owner, NULL);
    const polyglue_status released = polyglue_provider_release(owner, NULL);
    return status != POLYGLUE_OK ? status : released;
}

static polyglue_status arithmetic_providers_verify(polyglue_token owner) {
    const arithmetic_sample sample = {{INT64_MIN, UINT64_MAX}, -17, 1, -0.0f, INFINITY};
    arithmetic_sample result = {{0, 0}, 0, 0, 0.0f, 0.0};
    const polyglue_status echoed = arithmetic_probe_echo(owner, sample, &result, NULL);

    if (echoed != POLYGLUE_OK) {
        return echoed;
    }

    if (result.values.signedValue != INT64_MAX || result.values.unsignedValue != UINT64_MAX || result.index != -17 || result.enabled != 0 || result.ratio != FLT_TRUE_MIN || !isnan(result.precision)) {
        return POLYGLUE_INTERNAL_ERROR;
    }

    uint64_t exact = 0;
    const polyglue_status selected = arithmetic_probe_select(owner, UINT64_C(1) << 63, &exact, NULL);

    if (selected != POLYGLUE_OK || exact != UINT64_MAX) {
        return POLYGLUE_INTERNAL_ERROR;
    }

    return arithmetic_probe_reset(owner, NULL);
}

polyglue_status arithmetic_providers_verify_service(void) {
    polyglue_token service = POLYGLUE_TOKEN_INIT;
    const polyglue_status found = polyglue_service_get(polyglue_service("arithmetic.Probe"), &service, NULL);

    if (found != POLYGLUE_OK) {
        return found;
    }

    const polyglue_status status = arithmetic_providers_verify(service);
    const polyglue_status released = polyglue_provider_release(service, NULL);
    return status != POLYGLUE_OK ? status : released;
}

polyglue_status arithmetic_providers_reset_service(void) {
    polyglue_token service = POLYGLUE_TOKEN_INIT;
    polyglue_status status = polyglue_service_get(polyglue_service("arithmetic.Probe"), &service, NULL);

    if (status == POLYGLUE_OK) {
        status = arithmetic_probe_reset(service, NULL);
        (void)polyglue_provider_release(service, NULL);
    }

    return status;
}
