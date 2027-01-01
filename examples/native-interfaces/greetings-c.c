#include "greetings-c.h"

#include <greetings/greeter.h>
#include <greetings/registry.h>
#include <polyglue/service.h>
#include <string.h>

static int cGreeterCalls = 0;
static int cGreeterDestroys = 0;
static polyglue_token callerRegistry = POLYGLUE_TOKEN_INIT;
static polyglue_token callerRelayed = POLYGLUE_TOKEN_INIT;

static polyglue_status greet(void* cookie, polyglue_bytes_view name, polyglue_reply* reply, polyglue_error_details** details) {
    (void)cookie;
    ++cGreeterCalls;

    static const char prefix[] = "C greets ";
    const size_t prefixSize = sizeof(prefix) - 1;
    uint8_t text[64];

    if (name.size > sizeof(text) - prefixSize) {
        return polyglue_fail(POLYGLUE_INVALID_ARGUMENT, polyglue_text("The name is too long"), details);
    }

    memcpy(text, prefix, prefixSize);
    memcpy(text + prefixSize, name.data, (size_t)name.size);
    const polyglue_bytes_view result = {text, prefixSize + name.size};
    return polyglue_submit(reply, &result, sizeof(result), details);
}

static void destroy(void* cookie) {
    (void)cookie;
    ++cGreeterDestroys;
}

int greetings_check_set_c_greeter(void) {
    static const greetings_greeter_table table = {greet};
    polyglue_token greeter = POLYGLUE_TOKEN_INIT;

    if (greetings_greeter_implement(&table, NULL, destroy, NULL, &greeter, NULL) != POLYGLUE_OK) {
        return 1;
    }

    const polyglue_status set = polyglue_service_set(polyglue_service("greetings.Greeter"), greeter, NULL);
    const polyglue_status released = polyglue_provider_release(greeter, NULL);
    return set == POLYGLUE_OK && released == POLYGLUE_OK ? 0 : 1;
}

int greetings_check_c_greeter_calls(void) {
    return cGreeterCalls;
}

int greetings_check_c_greeter_destroys(void) {
    return cGreeterDestroys;
}

int greetings_check_c_caller_create(void) {
    if (polyglue_service_get(polyglue_service("greetings.Registry"), &callerRegistry, NULL) != POLYGLUE_OK) {
        return 1;
    }

    const polyglue_token empty = POLYGLUE_TOKEN_INIT;
    polyglue_token greeter = POLYGLUE_TOKEN_INIT;
    polyglue_token rejected = POLYGLUE_TOKEN_INIT;
    int failures = 0;
    failures += greetings_registry_create(callerRegistry, polyglue_text("C caller"), &greeter, NULL) != POLYGLUE_OK;
    failures += greetings_registry_relay(callerRegistry, greeter, &callerRelayed, NULL) != POLYGLUE_OK;
    failures += greetings_registry_relay(callerRegistry, empty, &rejected, NULL) != POLYGLUE_INVALID_ARGUMENT;
    polyglue_provider_clear(&greeter);
    return failures == 0 ? 0 : 1;
}

static int same_text(polyglue_bytes_view view, const char* expected) {
    return view.size == strlen(expected) && memcmp(view.data, expected, (size_t)view.size) == 0;
}

int greetings_check_c_caller_badge(void) {
    greetings_badge badge;
    polyglue_token badgeOwner = POLYGLUE_TOKEN_INIT;
    polyglue_bytes_view text;
    polyglue_token textOwner = POLYGLUE_TOKEN_INIT;

    if (greetings_registry_wrap(callerRegistry, callerRelayed, polyglue_text("staff"), &badge, &badgeOwner, NULL) != POLYGLUE_OK) {
        return 1;
    }

    int failures = !same_text(badge.label, "staff");
    failures += greetings_registry_open(callerRegistry, badge, polyglue_text("Cy"), &text, &textOwner, NULL) != POLYGLUE_OK || !same_text(text, "staff: C caller, Cy");
    polyglue_value_clear(&textOwner);
    polyglue_value_clear(&badgeOwner);
    return failures == 0 ? 0 : 1;
}

int greetings_check_c_caller_release(void) {
    polyglue_provider_clear(&callerRelayed);
    return polyglue_provider_release(callerRegistry, NULL) == POLYGLUE_OK ? 0 : 1;
}
