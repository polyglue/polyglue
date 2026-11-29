#include <polyglue/value.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(condition)    \
    do {                    \
        if (!(condition)) { \
            abort();        \
        }                   \
    } while (0)

static pg_status PG_CALL compare(void* cookie, pg_bytes_view value) {
    const pg_bytes_view* expected = cookie;
    CHECK(value.size == expected->size);
    CHECK(value.size == 0 || memcmp(value.data, expected->data, (size_t)value.size) == 0);
    return PG_OK;
}

static pg_status PG_CALL fail_read(void* cookie, pg_bytes_view value) {
    (void)cookie;
    (void)value;
    return PG_PROVIDER_FAILED;
}

static void PG_CALL destroy_provider(void* cookie) {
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

    CHECK(pg_value_validate(PG_VALUE_UTF8, (pg_bytes_view){text, sizeof(text)}) == PG_OK);
    CHECK(pg_value_validate(PG_VALUE_UTF8, (pg_bytes_view){NULL, 0}) == PG_OK);
    CHECK(pg_value_validate(PG_VALUE_UTF8, (pg_bytes_view){NULL, 1}) == PG_INVALID_ARGUMENT);
    CHECK(pg_value_validate(PG_VALUE_UTF8, (pg_bytes_view){text, PG_DEFAULT_MAX_VALUE_BYTES + 1}) == PG_RESOURCE_EXHAUSTED);
    CHECK(pg_value_validate(PG_VALUE_BYTES, (pg_bytes_view){(const uint8_t*)UINTPTR_MAX, 2}) == PG_INVALID_ARGUMENT);
    CHECK(pg_value_validate(0, (pg_bytes_view){text, sizeof(text)}) == PG_INVALID_ARGUMENT);

    for (unsigned index = 0; index < sizeof(invalid) / sizeof(invalid[0]); ++index) {
        const pg_bytes_view malformed = {invalid[index], sizeof(invalid[index])};
        CHECK(pg_value_validate(PG_VALUE_UTF8, malformed) == PG_INVALID_ARGUMENT);
        CHECK(pg_value_validate(PG_VALUE_BYTES, malformed) == PG_OK);
    }

    const uint8_t incomplete[] = {0xf0, 0x90, 0x80};
    CHECK(pg_value_validate(PG_VALUE_UTF8, (pg_bytes_view){incomplete, sizeof(incomplete)}) == PG_INVALID_ARGUMENT);
}

static void verify_ownership(void) {
    pg_token context = {0};
    pg_token foreign = {0};
    pg_token value = {0};
    pg_token empty = {0};
    CHECK(pg_context_open(&context) == PG_OK);
    CHECK(pg_context_open(&foreign) == PG_OK);

    uint8_t source[] = {'a', 0, 0xf0, 0x9f, 0x99, 0x82};
    const uint8_t unchanged[] = {'a', 0, 0xf0, 0x9f, 0x99, 0x82};
    CHECK(pg_value_copy(context, PG_VALUE_UTF8, (pg_bytes_view){source, sizeof(source)}, &value) == PG_OK);
    source[0] = 0xff;

    CHECK(pg_value_copy(context, PG_VALUE_UTF8, (pg_bytes_view){source, sizeof(source)}, &empty) == PG_INVALID_ARGUMENT && empty.ticket == 0);
    CHECK(pg_value_copy(context, PG_VALUE_BYTES, (pg_bytes_view){(const uint8_t*)&empty, sizeof(empty)}, &empty) == PG_INVALID_ARGUMENT);
    CHECK(pg_value_copy(context, PG_VALUE_BYTES, (pg_bytes_view){source, sizeof(source)}, &value) == PG_INVALID_ARGUMENT);
    CHECK(pg_value_copy(context, PG_VALUE_BYTES, (pg_bytes_view){NULL, 0}, &empty) == PG_OK);
    pg_bytes_view expected = {unchanged, sizeof(unchanged)};
    pg_bytes_view zero = {0};
    CHECK(pg_value_read(value, PG_VALUE_UTF8, compare, &expected) == PG_OK);
    CHECK(pg_value_read(empty, PG_VALUE_BYTES, compare, &zero) == PG_OK);
    CHECK(pg_value_read(value, PG_VALUE_UTF8, fail_read, NULL) == PG_PROVIDER_FAILED);
    CHECK(pg_value_read(value, PG_VALUE_BYTES, compare, &expected) == PG_INVALID_DESCRIPTOR);
    CHECK(pg_value_read(value, PG_VALUE_UTF8, NULL, NULL) == PG_INVALID_ARGUMENT);
    CHECK(pg_value_release(context) == PG_WRONG_HANDLE_KIND);

    pg_token invalid = value;
    invalid.origin[0] ^= UINT64_C(1);
    CHECK(pg_value_release(invalid) == PG_INVALID_ORIGIN);
    invalid = value;
    invalid.context = foreign.context;
    CHECK(pg_value_release(invalid) == PG_STALE_HANDLE);
    CHECK(pg_context_close(foreign) == PG_OK && pg_context_release(foreign) == PG_OK);

    CHECK(pg_value_release(empty) == PG_OK && pg_value_release(empty) == PG_STALE_HANDLE);
    CHECK(pg_context_close(context) == PG_DRAIN_PENDING);
    CHECK(pg_context_release(context) == PG_DRAIN_PENDING);
    CHECK(pg_value_read(value, PG_VALUE_UTF8, compare, &expected) == PG_OK);
    CHECK(pg_value_release(value) == PG_OK);
    CHECK(pg_context_release(context) == PG_OK);
}

static void verify_admitted_conversion(void) {
    pg_token context = {0};
    pg_token owner = {0};
    pg_token value = {0};
    pg_provider_call call = {0};
    const pg_abi_header table = {PG_ABI_VERSION, sizeof(table)};
    const pg_contract_id contract = {{8}};
    const pg_provider_descriptor descriptor = {{PG_ABI_VERSION, sizeof(descriptor)}, contract, &table, NULL, destroy_provider};

    CHECK(pg_context_open(&context) == PG_OK);
    CHECK(pg_provider_create(context, &descriptor, &owner) == PG_OK);
    CHECK(pg_provider_enter(owner, contract, sizeof(table), &call) == PG_OK);
    CHECK(pg_context_close(context) == PG_DRAIN_PENDING);
    CHECK(pg_value_copy(context, PG_VALUE_BYTES, (pg_bytes_view){NULL, 0}, &value) == PG_CLOSED_CONTEXT);
    CHECK(pg_value_copy(owner, PG_VALUE_BYTES, (pg_bytes_view){NULL, 0}, &value) == PG_WRONG_HANDLE_KIND);
    CHECK(pg_value_copy(call.pin, PG_VALUE_BYTES, (pg_bytes_view){NULL, 0}, &value) == PG_OK);
    CHECK(pg_provider_leave(call.pin) == PG_OK && pg_provider_release(owner) == PG_OK);
    CHECK(pg_context_release(context) == PG_DRAIN_PENDING);
    CHECK(pg_value_release(value) == PG_OK);
    CHECK(pg_context_release(context) == PG_OK);
}

int main(void) {
    verify_validation();
    verify_ownership();
    verify_admitted_conversion();
}
