#include <stdio.h>

#include "polyglue-native.h"

#define CHECK(condition) do { if (!(condition)) { fprintf(stderr, "Check failed at line %d: %s\n", __LINE__, #condition); abort(); } } while (0)

static pg_bytes_view view(const char* text, size_t size) {
    const pg_bytes_view bytes = {(const uint8_t*)text, size};
    return bytes;
}

static void finish(pg_token completion, pg_token execution) {
    CHECK(pg_async_execution_end(execution) == PG_OK);
    CHECK(pg_async_execution_release(execution) == PG_OK);
    CHECK(pg_async_completion_release(completion) == PG_OK);
}

static pg_status PG_CALL login(void* cookie, pg_token completion, pg_token execution, pg_bytes_view email, pg_bytes_view password) {
    (void)cookie;
    pg_auth_result_13_value_session_enum_login_error result = {0};
    pg_status expected = PG_OK;

    if (password.size == 0) {
        result = pg_auth_result_13_value_session_enum_login_error_failure(PG_AUTH_ENUM_LOGIN_ERROR_INVALID_CREDENTIALS);
    } else if (password.size == 1) {
        result = pg_auth_result_13_value_session_enum_login_error_failure(99);
        expected = PG_INVALID_DESCRIPTOR;
    } else {
        const pg_auth_value_session session = {email};
        result = pg_auth_result_13_value_session_enum_login_error_success(session);
    }

    CHECK(pg_auth_async_login_service_login_complete(completion, result) == expected);
    finish(completion, execution);
    return PG_OK;
}

static pg_status PG_CALL logout(void* cookie, pg_token completion, pg_token execution) {
    const int* errors = cookie;
    pg_auth_result_4_void_string result = pg_auth_result_4_void_string_success();

    if (*errors) {
        result = pg_auth_result_4_void_string_failure(view("offline", 7));
    }

    const pg_status submitted = pg_auth_async_login_service_logout_complete(completion, result);
    CHECK(submitted == PG_OK);
    finish(completion, execution);
    return PG_OK;
}

static pg_status PG_CALL validate(void* cookie, pg_bytes_view email, polyglue_submit_pg_auth_call_login_service_validate submit, void* result_cookie) {
    (void)cookie;
    pg_auth_result_5_int32_int32 result = pg_auth_result_5_int32_int32_success(42);

    if (email.size == 0) {
        result.tag = 9;
    }

    return submit(result_cookie, result);
}

static void PG_CALL destroy(void* cookie) {
    (void)cookie;
}

static pg_status PG_CALL check_text(void* cookie, pg_bytes_view value) {
    const pg_bytes_view* expected = cookie;
    CHECK(value.size == expected->size);
    CHECK(memcmp(value.data, expected->data, (size_t)value.size) == 0);
    return PG_OK;
}

int main(void) {
    const pg_auth_interface_login_service_table table = {{PG_ABI_VERSION, sizeof(table)}, login, logout, validate};
    int errors = 0;
    pg_token context = {0};
    pg_token provider = {0};
    CHECK(pg_context_open(&context) == PG_OK);
    CHECK(pg_auth_interface_login_service_bind(context, &table, &errors, destroy, &provider) == PG_OK);
    pg_bytes_view email = view("user@example.org", 16);
    const pg_bytes_view password = view("test", 4);
    const pg_bytes_view empty = {0};

    pg_token operation = {0};
    polyglue_owned_pg_auth_result_13_value_session_enum_login_error result = {0};
    CHECK(pg_auth_call_login_service_login(context, provider, email, password, &operation) == PG_OK);
    CHECK(pg_auth_async_login_service_login_take(operation, &result) == PG_OK);
    CHECK(result.initialized == 1 && result.tag == 0);
    CHECK(pg_value_read(result.payload.success.user_id, PG_VALUE_UTF8, check_text, &email) == PG_OK);
    CHECK(pg_auth_async_login_service_login_take(operation, &result) == PG_INVALID_ARGUMENT);
    polyglue_owned_pg_auth_result_13_value_session_enum_login_error_clear(&result);
    CHECK(result.initialized == 0);
    CHECK(pg_async_operation_release(operation) == PG_OK);

    operation = (pg_token){0};
    CHECK(pg_auth_call_login_service_login(context, provider, email, empty, &operation) == PG_OK);
    CHECK(pg_auth_async_login_service_login_take(operation, &result) == PG_OK);
    CHECK(result.initialized == 1 && result.tag == 1);
    CHECK(result.payload.failure == PG_AUTH_ENUM_LOGIN_ERROR_INVALID_CREDENTIALS);
    polyglue_owned_pg_auth_result_13_value_session_enum_login_error_clear(&result);
    CHECK(pg_async_operation_release(operation) == PG_OK);

    operation = (pg_token){0};
    CHECK(pg_auth_call_login_service_login(context, provider, email, view("x", 1), &operation) == PG_OK);
    CHECK(pg_auth_async_login_service_login_take(operation, &result) == PG_INVALID_DESCRIPTOR);
    CHECK(result.initialized == 0);
    CHECK(pg_async_operation_release(operation) == PG_OK);

    operation = (pg_token){0};
    polyglue_owned_pg_auth_result_4_void_string signed_out = {0};
    CHECK(pg_auth_call_login_service_logout(context, provider, &operation) == PG_OK);
    CHECK(pg_auth_async_login_service_logout_take(operation, &signed_out) == PG_OK);
    CHECK(signed_out.initialized == 1 && signed_out.tag == 0);
    polyglue_owned_pg_auth_result_4_void_string_clear(&signed_out);
    CHECK(pg_async_operation_release(operation) == PG_OK);

    errors = 1;
    operation = (pg_token){0};
    CHECK(pg_auth_call_login_service_logout(context, provider, &operation) == PG_OK);
    CHECK(pg_auth_async_login_service_logout_take(operation, &signed_out) == PG_OK);
    CHECK(signed_out.initialized == 1 && signed_out.tag == 1);
    pg_bytes_view offline = view("offline", 7);
    CHECK(pg_value_read(signed_out.payload.failure, PG_VALUE_UTF8, check_text, &offline) == PG_OK);
    polyglue_owned_pg_auth_result_4_void_string_clear(&signed_out);
    CHECK(pg_async_operation_release(operation) == PG_OK);

    polyglue_owned_pg_auth_result_5_int32_int32 validation = {0};
    CHECK(pg_auth_call_login_service_validate(provider, email, &validation) == PG_OK);
    CHECK(validation.initialized == 1 && validation.tag == 0 && validation.payload.success == 42);
    polyglue_owned_pg_auth_result_5_int32_int32_clear(&validation);
    CHECK(pg_auth_call_login_service_validate(provider, empty, &validation) == PG_INVALID_DESCRIPTOR);
    CHECK(validation.initialized == 0);

    CHECK(pg_provider_release(provider) == PG_OK);
    CHECK(pg_context_close(context) == PG_OK);
    CHECK(pg_context_release(context) == PG_OK);
}
