#include "greetings-c.h"

#include <stdint.h>
#include <string.h>

#include "greetings.h"

static int cGreeterCalls = 0;
static int cGreeterDestroys = 0;
static polyglue_token callerRegistry = {0};
static polyglue_token callerRelayed = {0};

static polyglue_status POLYGLUE_CALL greetings_check_c_greet(void* cookie, polyglue_bytes_view name, greetings_greeter_greet_submit submit, void* resultCookie, polyglue_error_details** details) {
    (void)cookie;
    (void)details;
    ++cGreeterCalls;

    static const char prefix[] = "C greets ";
    char text[64];
    const size_t prefixSize = sizeof(prefix) - 1;
    if (name.size > sizeof(text) - prefixSize) {
        return POLYGLUE_INVALID_ARGUMENT;
    }

    memcpy(text, prefix, prefixSize);
    memcpy(text + prefixSize, name.data, (size_t)name.size);
    const polyglue_bytes_view result = {(const uint8_t*)text, prefixSize + (size_t)name.size};
    return submit(resultCookie, result);
}

static void POLYGLUE_CALL greetings_check_c_destroy(void* cookie) {
    (void)cookie;
    ++cGreeterDestroys;
}

int greetings_check_set_c_greeter(void) {
    static const greetings_greeter_table table = {{POLYGLUE_ABI_VERSION, sizeof(greetings_greeter_table)}, greetings_check_c_greet};
    polyglue_token context = {0};
    polyglue_token owner = {0};
    if (polyglue_runtime_context(&context, NULL) != POLYGLUE_OK) {
        return 1;
    }

    if (greetings_greeter_bind(context, &table, NULL, greetings_check_c_destroy, &owner) != POLYGLUE_OK) {
        return 1;
    }

    const polyglue_status set = polyglue_service_set(greetings_greeter_service_key(), owner, NULL);
    const polyglue_status released = polyglue_provider_release(owner, NULL);
    return set == POLYGLUE_OK && released == POLYGLUE_OK ? 0 : 1;
}

int greetings_check_c_greeter_calls(void) {
    return cGreeterCalls;
}

int greetings_check_c_greeter_destroys(void) {
    return cGreeterDestroys;
}

int greetings_check_c_caller_create(void) {
    if (polyglue_service_get(greetings_registry_service_key(), &callerRegistry, NULL) != POLYGLUE_OK) {
        return 1;
    }

    static const char prefix[] = "C caller";
    const polyglue_bytes_view prefixView = {(const uint8_t*)prefix, sizeof(prefix) - 1};
    polyglue_token greeter = {0};
    polyglue_token empty = {0};
    polyglue_token rejected = {0};
    int failures = 0;
    failures += greetings_registry_create(callerRegistry, prefixView, &greeter, NULL) != POLYGLUE_OK;
    failures += greetings_registry_relay(callerRegistry, greeter, &callerRelayed, NULL) != POLYGLUE_OK;
    failures += greetings_registry_relay(callerRegistry, empty, &rejected, NULL) != POLYGLUE_INVALID_ARGUMENT;
    polyglue_provider_clear(&greeter);
    return failures == 0 ? 0 : 1;
}

int greetings_check_c_caller_release(void) {
    polyglue_provider_clear(&callerRelayed);
    return polyglue_provider_release(callerRegistry, NULL) == POLYGLUE_OK ? 0 : 1;
}
