#include <auth/login-error.h>
#include <auth/login-service.h>
#include <auth/session.h>
#include <polyglue/async.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(condition)                                                            \
    do {                                                                            \
        if (!(condition)) {                                                         \
            fprintf(stderr, "Check failed at line %d: %s\n", __LINE__, #condition); \
            abort();                                                                \
        }                                                                           \
    } while (0)

static int same(polyglue_bytes_view value, const char* expected) {
    return value.size == strlen(expected) && memcmp(value.data, expected, strlen(expected)) == 0;
}

static polyglue_status login(void* cookie, polyglue_bytes_view email, polyglue_bytes_view password, polyglue_completion completion, polyglue_error_details** details) {
    static const auth_login_error rejected = AUTH_LOGIN_ERROR_INVALID_CREDENTIALS;
    static const auth_login_error undeclared = 99;
    (void)cookie;
    const auth_session session = {email};
    polyglue_result result = {0, &session};
    polyglue_status expected = POLYGLUE_OK;

    if (password.size == 0) {
        result = (polyglue_result){1, &rejected};
    } else if (password.size == 1) {
        result = (polyglue_result){1, &undeclared};
        expected = POLYGLUE_INVALID_DESCRIPTOR;
    }

    CHECK(polyglue_async_complete(completion, &result, sizeof(result), NULL) == expected);
    return polyglue_async_end(completion, details);
}

static polyglue_status logout(void* cookie, polyglue_completion completion, polyglue_error_details** details) {
    const int* offline = cookie;
    const polyglue_bytes_view reason = polyglue_text("offline");
    const polyglue_result result = *offline ? (polyglue_result){1, &reason} : (polyglue_result){0, NULL};
    CHECK(polyglue_async_complete(completion, &result, sizeof(result), NULL) == POLYGLUE_OK);
    return polyglue_async_end(completion, details);
}

static polyglue_status validate(void* cookie, polyglue_bytes_view email, polyglue_reply* reply, polyglue_error_details** details) {
    static const int32_t score = 42;
    (void)cookie;
    const polyglue_result result = {email.size == 0 ? 9 : 0, &score};
    return polyglue_submit(reply, &result, sizeof(result), details);
}

int main(void) {
    static const auth_login_service_table table = {login, logout, validate};
    static const polyglue_token none = POLYGLUE_TOKEN_INIT;
    const polyglue_bytes_view email = polyglue_text("user@example.org");
    const polyglue_bytes_view empty = {0};
    int offline = 0;
    polyglue_token service = POLYGLUE_TOKEN_INIT;
    CHECK(auth_login_service_implement(&table, &offline, NULL, NULL, &service, NULL) == POLYGLUE_OK);

    polyglue_token operation = POLYGLUE_TOKEN_INIT;
    polyglue_token owner = POLYGLUE_TOKEN_INIT;
    polyglue_result result;
    CHECK(auth_login_service_login(service, email, polyglue_text("test"), &operation, NULL) == POLYGLUE_OK);
    CHECK(polyglue_async_take(operation, &result, sizeof(result), &owner, NULL) == POLYGLUE_OK && !result.failed);
    CHECK(same(((const auth_session*)result.value)->userId, "user@example.org"));

    // The owner of an earlier result is cleared before it takes another one.
    CHECK(polyglue_async_take(operation, &result, sizeof(result), &owner, NULL) == POLYGLUE_INVALID_ARGUMENT);
    polyglue_value_clear(&owner);
    CHECK(polyglue_async_operation_release(operation, NULL) == POLYGLUE_OK);

    operation = none;
    CHECK(auth_login_service_login(service, email, empty, &operation, NULL) == POLYGLUE_OK);
    CHECK(polyglue_async_take(operation, &result, sizeof(result), &owner, NULL) == POLYGLUE_OK && result.failed);
    CHECK(*(const auth_login_error*)result.value == AUTH_LOGIN_ERROR_INVALID_CREDENTIALS);
    polyglue_value_clear(&owner);
    CHECK(polyglue_async_operation_release(operation, NULL) == POLYGLUE_OK);

    // An error that the IDL does not declare never reaches the caller.
    operation = none;
    CHECK(auth_login_service_login(service, email, polyglue_text("x"), &operation, NULL) == POLYGLUE_OK);
    CHECK(polyglue_async_take(operation, &result, sizeof(result), &owner, NULL) == POLYGLUE_INVALID_DESCRIPTOR && polyglue_value_is_empty(owner));
    CHECK(polyglue_async_operation_release(operation, NULL) == POLYGLUE_OK);

    operation = none;
    CHECK(auth_login_service_logout(service, &operation, NULL) == POLYGLUE_OK);
    CHECK(polyglue_async_take(operation, &result, sizeof(result), &owner, NULL) == POLYGLUE_OK && !result.failed);
    polyglue_value_clear(&owner);
    CHECK(polyglue_async_operation_release(operation, NULL) == POLYGLUE_OK);

    offline = 1;
    operation = none;
    CHECK(auth_login_service_logout(service, &operation, NULL) == POLYGLUE_OK);
    CHECK(polyglue_async_take(operation, &result, sizeof(result), &owner, NULL) == POLYGLUE_OK && result.failed);
    CHECK(same(*(const polyglue_bytes_view*)result.value, "offline"));
    polyglue_value_clear(&owner);
    CHECK(polyglue_async_operation_release(operation, NULL) == POLYGLUE_OK);

    CHECK(auth_login_service_validate(service, email, &result, &owner, NULL) == POLYGLUE_OK);
    CHECK(!result.failed && *(const int32_t*)result.value == 42);
    polyglue_value_clear(&owner);

    // A result is either a success or a failure.
    CHECK(auth_login_service_validate(service, empty, &result, &owner, NULL) == POLYGLUE_INVALID_DESCRIPTOR && polyglue_value_is_empty(owner));
    CHECK(polyglue_provider_release(service, NULL) == POLYGLUE_OK);
    return 0;
}
