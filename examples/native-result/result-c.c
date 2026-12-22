#include <stdio.h>

#include "auth.h"

#define CHECK(condition)                                                            \
    do {                                                                            \
        if (!(condition)) {                                                         \
            fprintf(stderr, "Check failed at line %d: %s\n", __LINE__, #condition); \
            abort();                                                                \
        }                                                                           \
    } while (0)

static polyglue_bytes_view view(const char* text, size_t size) {
    const polyglue_bytes_view bytes = {(const uint8_t*)text, size};
    return bytes;
}

static void finish(polyglue_token completion, polyglue_token execution) {
    CHECK(polyglue_async_execution_end(execution, NULL) == POLYGLUE_OK);
    CHECK(polyglue_async_execution_release(execution, NULL) == POLYGLUE_OK);
    CHECK(polyglue_async_completion_release(completion, NULL) == POLYGLUE_OK);
}

static polyglue_status POLYGLUE_CALL login(void* cookie, polyglue_token completion, polyglue_token execution, polyglue_bytes_view email, polyglue_bytes_view password) {
    (void)cookie;
    auth_result_7_session_login_error result = {0};
    polyglue_status expected = POLYGLUE_OK;

    if (password.size == 0) {
        result = auth_result_7_session_login_error_failure(AUTH_LOGIN_ERROR_INVALID_CREDENTIALS);
    } else if (password.size == 1) {
        result = auth_result_7_session_login_error_failure(99);
        expected = POLYGLUE_INVALID_DESCRIPTOR;
    } else {
        const auth_session session = {email};
        result = auth_result_7_session_login_error_success(session);
    }

    CHECK(auth_login_service_login_complete(completion, result) == expected);
    finish(completion, execution);
    return POLYGLUE_OK;
}

static polyglue_status POLYGLUE_CALL logout(void* cookie, polyglue_token completion, polyglue_token execution) {
    const int* errors = cookie;
    auth_result_4_void_string result = auth_result_4_void_string_success();

    if (*errors) {
        result = auth_result_4_void_string_failure(view("offline", 7));
    }

    const polyglue_status submitted = auth_login_service_logout_complete(completion, result);
    CHECK(submitted == POLYGLUE_OK);
    finish(completion, execution);
    return POLYGLUE_OK;
}

static polyglue_status POLYGLUE_CALL validate(void* cookie, polyglue_bytes_view email, auth_login_service_validate_submit submit, void* resultCookie, polyglue_error_details** details) {
    (void)details;

    (void)cookie;
    auth_result_5_int32_int32 result = auth_result_5_int32_int32_success(42);

    if (email.size == 0) {
        result.tag = 9;
    }

    return submit(resultCookie, result);
}

static void POLYGLUE_CALL destroy(void* cookie) {
    (void)cookie;
}

static polyglue_status POLYGLUE_CALL check_text(void* cookie, polyglue_bytes_view value) {
    const polyglue_bytes_view* expected = cookie;
    CHECK(value.size == expected->size);
    CHECK(memcmp(value.data, expected->data, (size_t)value.size) == 0);
    return POLYGLUE_OK;
}

int main(void) {
    const auth_login_service_table table = {{POLYGLUE_ABI_VERSION, sizeof(table)}, login, logout, validate};
    int errors = 0;
    polyglue_token context = POLYGLUE_TOKEN_INIT;
    polyglue_token provider = POLYGLUE_TOKEN_INIT;
    CHECK(polyglue_context_open(NULL, &context, NULL) == POLYGLUE_OK);
    CHECK(auth_login_service_bind(context, &table, &errors, destroy, &provider) == POLYGLUE_OK);
    polyglue_bytes_view email = view("user@example.org", 16);
    const polyglue_bytes_view password = view("test", 4);
    const polyglue_bytes_view empty = {0};

    polyglue_token operation = POLYGLUE_TOKEN_INIT;
    auth_result_7_session_login_error_owned result = {0};
    CHECK(auth_login_service_login(context, provider, email, password, &operation) == POLYGLUE_OK);
    CHECK(auth_login_service_login_take(operation, &result, NULL) == POLYGLUE_OK);
    CHECK(result.initialized == 1 && result.tag == 0);
    CHECK(polyglue_value_read(result.payload.success.userId, POLYGLUE_VALUE_UTF8, check_text, &email, NULL) == POLYGLUE_OK);
    CHECK(auth_login_service_login_take(operation, &result, NULL) == POLYGLUE_INVALID_ARGUMENT);
    auth_result_7_session_login_error_owned_clear(&result);
    CHECK(result.initialized == 0);
    CHECK(polyglue_async_operation_release(operation, NULL) == POLYGLUE_OK);

    operation = (polyglue_token){0};
    CHECK(auth_login_service_login(context, provider, email, empty, &operation) == POLYGLUE_OK);
    CHECK(auth_login_service_login_take(operation, &result, NULL) == POLYGLUE_OK);
    CHECK(result.initialized == 1 && result.tag == 1);
    CHECK(result.payload.failure == AUTH_LOGIN_ERROR_INVALID_CREDENTIALS);
    auth_result_7_session_login_error_owned_clear(&result);
    CHECK(polyglue_async_operation_release(operation, NULL) == POLYGLUE_OK);

    operation = (polyglue_token){0};
    CHECK(auth_login_service_login(context, provider, email, view("x", 1), &operation) == POLYGLUE_OK);
    CHECK(auth_login_service_login_take(operation, &result, NULL) == POLYGLUE_INVALID_DESCRIPTOR);
    CHECK(result.initialized == 0);
    CHECK(polyglue_async_operation_release(operation, NULL) == POLYGLUE_OK);

    operation = (polyglue_token){0};
    auth_result_4_void_string_owned signedOut = {0};
    CHECK(auth_login_service_logout(context, provider, &operation) == POLYGLUE_OK);
    CHECK(auth_login_service_logout_take(operation, &signedOut, NULL) == POLYGLUE_OK);
    CHECK(signedOut.initialized == 1 && signedOut.tag == 0);
    auth_result_4_void_string_owned_clear(&signedOut);
    CHECK(polyglue_async_operation_release(operation, NULL) == POLYGLUE_OK);

    errors = 1;
    operation = (polyglue_token){0};
    CHECK(auth_login_service_logout(context, provider, &operation) == POLYGLUE_OK);
    CHECK(auth_login_service_logout_take(operation, &signedOut, NULL) == POLYGLUE_OK);
    CHECK(signedOut.initialized == 1 && signedOut.tag == 1);
    polyglue_bytes_view offline = view("offline", 7);
    CHECK(polyglue_value_read(signedOut.payload.failure, POLYGLUE_VALUE_UTF8, check_text, &offline, NULL) == POLYGLUE_OK);
    auth_result_4_void_string_owned_clear(&signedOut);
    CHECK(polyglue_async_operation_release(operation, NULL) == POLYGLUE_OK);

    auth_result_5_int32_int32_owned validation = {0};
    CHECK(auth_login_service_validate(provider, email, &validation, NULL) == POLYGLUE_OK);
    CHECK(validation.initialized == 1 && validation.tag == 0 && validation.payload.success == 42);
    auth_result_5_int32_int32_owned_clear(&validation);
    CHECK(auth_login_service_validate(provider, empty, &validation, NULL) == POLYGLUE_INVALID_DESCRIPTOR);
    CHECK(validation.initialized == 0);

    CHECK(polyglue_provider_release(provider, NULL) == POLYGLUE_OK);
    CHECK(polyglue_context_close(context, NULL) == POLYGLUE_OK);
    CHECK(polyglue_context_release(context, NULL) == POLYGLUE_OK);
}
