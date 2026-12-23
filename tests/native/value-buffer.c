#include <polyglue/value-capture.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(condition)    \
    do {                    \
        if (!(condition)) { \
            abort();        \
        }                   \
    } while (0)

static polyglue_status POLYGLUE_CALL compare(void* cookie, polyglue_bytes_view value) {
    const polyglue_bytes_view* expected = cookie;
    CHECK(value.size == expected->size);
    CHECK(value.size == 0 || memcmp(value.data, expected->data, (size_t)value.size) == 0);
    return POLYGLUE_OK;
}

static polyglue_status POLYGLUE_CALL fail_read(void* cookie, polyglue_bytes_view value) {
    (void)cookie;
    (void)value;
    return POLYGLUE_PROVIDER_FAILED;
}

static void POLYGLUE_CALL destroy_provider(void* cookie) {
    (void)cookie;
}

static void verify_validation(void) {
    const uint8_t text[] = {'A', 0, 0xc2, 0x80, 0xe0, 0xa0, 0x80, 0xef, 0xbf, 0xbf, 0xf0, 0x90, 0x80, 0x80, 0xf4, 0x8f, 0xbf, 0xbf};
    const uint8_t invalid[][4] = {
        {0x80},
        {0xc0, 0x80},
        {0xc1, 0xbf},
        {0xc2, 0x7f},
        {0xe0, 0x9f, 0xbf},
        {0xed, 0xa0, 0x80},
        {0xe2, 0x82, 'x'},
        {0xf0, 0x8f, 0xbf, 0xbf},
        {0xf4, 0x90, 0x80, 0x80},
        {0xf5, 0x80, 0x80, 0x80},
        {0xff},
    };

    CHECK(polyglue_value_validate(POLYGLUE_VALUE_UTF8, (polyglue_bytes_view){text, sizeof(text)}, NULL) == POLYGLUE_OK);
    CHECK(polyglue_value_validate(POLYGLUE_VALUE_UTF8, (polyglue_bytes_view){NULL, 0}, NULL) == POLYGLUE_OK);
    CHECK(polyglue_value_validate(POLYGLUE_VALUE_UTF8, (polyglue_bytes_view){NULL, 1}, NULL) == POLYGLUE_INVALID_ARGUMENT);
    CHECK(polyglue_value_validate(POLYGLUE_VALUE_UTF8, (polyglue_bytes_view){text, POLYGLUE_DEFAULT_MAX_VALUE_BYTES + 1}, NULL) == POLYGLUE_RESOURCE_EXHAUSTED);
    CHECK(polyglue_value_validate(POLYGLUE_VALUE_BYTES, (polyglue_bytes_view){(const uint8_t*)UINTPTR_MAX, 2}, NULL) == POLYGLUE_INVALID_ARGUMENT);
    CHECK(polyglue_value_validate(0, (polyglue_bytes_view){text, sizeof(text)}, NULL) == POLYGLUE_INVALID_ARGUMENT);

    for (unsigned index = 0; index < sizeof(invalid) / sizeof(invalid[0]); ++index) {
        const polyglue_bytes_view malformed = {invalid[index], sizeof(invalid[index])};
        CHECK(polyglue_value_validate(POLYGLUE_VALUE_UTF8, malformed, NULL) == POLYGLUE_INVALID_ARGUMENT);
        CHECK(polyglue_value_validate(POLYGLUE_VALUE_BYTES, malformed, NULL) == POLYGLUE_OK);
    }

    const uint8_t incomplete[] = {0xf0, 0x90, 0x80};
    CHECK(polyglue_value_validate(POLYGLUE_VALUE_UTF8, (polyglue_bytes_view){incomplete, sizeof(incomplete)}, NULL) == POLYGLUE_INVALID_ARGUMENT);
}

static void verify_ownership(void) {
    polyglue_token context = POLYGLUE_TOKEN_INIT;
    polyglue_token foreign = POLYGLUE_TOKEN_INIT;
    polyglue_token value = POLYGLUE_TOKEN_INIT;
    polyglue_token empty = POLYGLUE_TOKEN_INIT;
    CHECK(polyglue_context_open(NULL, &context, NULL) == POLYGLUE_OK);
    CHECK(polyglue_context_open(NULL, &foreign, NULL) == POLYGLUE_OK);

    uint8_t source[] = {'a', 0, 0xf0, 0x9f, 0x99, 0x82};
    const uint8_t unchanged[] = {'a', 0, 0xf0, 0x9f, 0x99, 0x82};
    CHECK(polyglue_value_copy(context, POLYGLUE_VALUE_UTF8, (polyglue_bytes_view){source, sizeof(source)}, &value, NULL) == POLYGLUE_OK);
    source[0] = 0xff;

    CHECK(polyglue_value_copy(context, POLYGLUE_VALUE_UTF8, (polyglue_bytes_view){source, sizeof(source)}, &empty, NULL) == POLYGLUE_INVALID_ARGUMENT && empty.ticket == 0);
    CHECK(polyglue_value_copy(context, POLYGLUE_VALUE_BYTES, (polyglue_bytes_view){(const uint8_t*)&empty, sizeof(empty)}, &empty, NULL) == POLYGLUE_INVALID_ARGUMENT);
    CHECK(polyglue_value_copy(context, POLYGLUE_VALUE_BYTES, (polyglue_bytes_view){source, sizeof(source)}, &value, NULL) == POLYGLUE_INVALID_ARGUMENT);
    CHECK(polyglue_value_copy(context, POLYGLUE_VALUE_BYTES, (polyglue_bytes_view){NULL, 0}, &empty, NULL) == POLYGLUE_OK);
    polyglue_bytes_view expected = {unchanged, sizeof(unchanged)};
    polyglue_bytes_view zero = {0};
    CHECK(polyglue_value_read(value, POLYGLUE_VALUE_UTF8, compare, &expected, NULL) == POLYGLUE_OK);
    CHECK(polyglue_value_read(empty, POLYGLUE_VALUE_BYTES, compare, &zero, NULL) == POLYGLUE_OK);
    CHECK(polyglue_value_read(value, POLYGLUE_VALUE_UTF8, fail_read, NULL, NULL) == POLYGLUE_PROVIDER_FAILED);
    CHECK(polyglue_value_read(value, POLYGLUE_VALUE_BYTES, compare, &expected, NULL) == POLYGLUE_INVALID_DESCRIPTOR);
    CHECK(polyglue_value_read(value, POLYGLUE_VALUE_UTF8, NULL, NULL, NULL) == POLYGLUE_INVALID_ARGUMENT);
    CHECK(polyglue_value_release(context, NULL) == POLYGLUE_WRONG_HANDLE_KIND);

    polyglue_token invalid = value;
    invalid.origin[0] ^= UINT64_C(1);
    CHECK(polyglue_value_release(invalid, NULL) == POLYGLUE_INVALID_ORIGIN);
    invalid = value;
    invalid.context = foreign.context;
    CHECK(polyglue_value_release(invalid, NULL) == POLYGLUE_STALE_HANDLE);
    CHECK(polyglue_context_close(foreign, NULL) == POLYGLUE_OK && polyglue_context_release(foreign, NULL) == POLYGLUE_OK);

    CHECK(polyglue_value_release(empty, NULL) == POLYGLUE_OK && polyglue_value_release(empty, NULL) == POLYGLUE_STALE_HANDLE);
    CHECK(polyglue_context_close(context, NULL) == POLYGLUE_DRAIN_PENDING);
    CHECK(polyglue_context_release(context, NULL) == POLYGLUE_DRAIN_PENDING);
    CHECK(polyglue_value_read(value, POLYGLUE_VALUE_UTF8, compare, &expected, NULL) == POLYGLUE_OK);
    CHECK(polyglue_value_release(value, NULL) == POLYGLUE_OK);
    CHECK(polyglue_context_release(context, NULL) == POLYGLUE_OK);
}

static void verify_admitted_conversion(void) {
    polyglue_token context = POLYGLUE_TOKEN_INIT;
    polyglue_token owner = POLYGLUE_TOKEN_INIT;
    polyglue_token value = POLYGLUE_TOKEN_INIT;
    polyglue_provider_call call = {0};
    const polyglue_abi_header table = {POLYGLUE_ABI_VERSION, sizeof(table)};
    const polyglue_contract_id contract = {{8}};
    const polyglue_provider_descriptor descriptor = {{POLYGLUE_ABI_VERSION, sizeof(descriptor)}, contract, &table, NULL, destroy_provider};

    CHECK(polyglue_context_open(NULL, &context, NULL) == POLYGLUE_OK);
    CHECK(polyglue_provider_create(context, &descriptor, &owner, NULL) == POLYGLUE_OK);
    CHECK(polyglue_provider_enter(owner, contract, sizeof(table), &call, NULL) == POLYGLUE_OK);
    CHECK(polyglue_context_close(context, NULL) == POLYGLUE_DRAIN_PENDING);
    CHECK(polyglue_value_copy(context, POLYGLUE_VALUE_BYTES, (polyglue_bytes_view){NULL, 0}, &value, NULL) == POLYGLUE_CLOSED_CONTEXT);
    CHECK(polyglue_value_copy(owner, POLYGLUE_VALUE_BYTES, (polyglue_bytes_view){NULL, 0}, &value, NULL) == POLYGLUE_WRONG_HANDLE_KIND);
    CHECK(polyglue_value_copy(call.pin, POLYGLUE_VALUE_BYTES, (polyglue_bytes_view){NULL, 0}, &value, NULL) == POLYGLUE_OK);
    CHECK(polyglue_provider_leave(call.pin, NULL) == POLYGLUE_OK && polyglue_provider_release(owner, NULL) == POLYGLUE_OK);
    CHECK(polyglue_context_release(context, NULL) == POLYGLUE_DRAIN_PENDING);
    CHECK(polyglue_value_release(value, NULL) == POLYGLUE_OK);
    CHECK(polyglue_context_release(context, NULL) == POLYGLUE_OK);
}

static void verify_measures(void) {
    uint64_t total = 1;
    const polyglue_bytes_view text = {(const uint8_t*)"abc", 3};

    CHECK(polyglue_value_measure(POLYGLUE_VALUE_UTF8, text, NULL) == POLYGLUE_INVALID_ARGUMENT);
    CHECK(polyglue_value_measure(POLYGLUE_VALUE_UTF8, text, &total) == POLYGLUE_OK && total == 4);
    CHECK(polyglue_items_measure(&text, 1, 16, 8, NULL) == POLYGLUE_INVALID_ARGUMENT);
    CHECK(polyglue_items_measure(NULL, 1, 16, 8, &total) == POLYGLUE_INVALID_ARGUMENT && total == 4);
    CHECK(polyglue_items_measure(&text, 1, 16, 8, &total) == POLYGLUE_OK && total == 28);
}

int main(void) {
    verify_measures();
    verify_validation();
    verify_ownership();
    verify_admitted_conversion();
}
