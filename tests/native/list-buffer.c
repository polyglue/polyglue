#include <polyglue/list-capture.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(condition)                                                                 \
    do {                                                                                 \
        if (!(condition)) {                                                              \
            fprintf(stderr, "List check failed at line %d: %s\n", __LINE__, #condition); \
            abort();                                                                     \
        }                                                                                \
    } while (0)

typedef struct list_state {
    pg_token context;
    pg_token owner;
} list_state;

static pg_status PG_CALL check_order(void* cookie, const pg_list_access* access) {
    list_state* state = cookie;
    CHECK(pg_list_count(access) == 4);

    pg_bytes_view item = {0};
    CHECK(pg_list_get(access, 0, &item) == PG_OK && item.size == 1 && item.data[0] == 'z');
    CHECK(pg_list_get(access, 1, &item) == PG_OK && item.size == 0 && item.data == NULL);
    CHECK(pg_list_get(access, 2, &item) == PG_OK && item.size == 3 && memcmp(item.data, "a\0b", 3) == 0);
    CHECK(pg_list_get(access, 3, &item) == PG_OK && item.size == 1 && item.data[0] == 'z');
    CHECK(pg_list_get(access, 4, &item) == PG_INVALID_ARGUMENT && item.size == 1 && item.data[0] == 'z');
    CHECK(pg_list_get(access, 0, NULL) == PG_INVALID_ARGUMENT);
    CHECK(pg_list_get(access, 0, (pg_bytes_view*)access) == PG_INVALID_ARGUMENT);

    CHECK(pg_value_release(state->owner) == PG_OK);
    CHECK(pg_context_close(state->context) == PG_DRAIN_PENDING);
    CHECK(pg_list_get(access, 2, &item) == PG_OK && item.size == 3 && memcmp(item.data, "a\0b", 3) == 0);
    return PG_PROVIDER_FAILED;
}

static pg_status PG_CALL check_bytes(void* cookie, const pg_list_access* access) {
    (void)cookie;
    CHECK(pg_list_count(access) == 1);
    pg_bytes_view item = {0};
    CHECK(pg_list_get(access, 0, &item) == PG_OK && item.size == 1 && item.data[0] == 0xff);
    return PG_OK;
}

static pg_status PG_CALL check_empty(void* cookie, const pg_list_access* access) {
    (void)cookie;
    CHECK(pg_list_count(access) == 0);
    pg_bytes_view item = {0};
    CHECK(pg_list_get(access, 0, &item) == PG_INVALID_ARGUMENT);
    return PG_OK;
}

static pg_status PG_CALL allocate_one_byte_list(void* cookie, uint64_t size, uint8_t** output) {
    CHECK(size == 17);
    *output = cookie;
    return PG_OK;
}

static void check_packed_list(void) {
    uint8_t payload[] = {0xff};
    const pg_bytes_view item = {payload, sizeof(payload)};
    const pg_list_view list = {&item, 1};
    uint8_t packed[17] = {0};
    const uint8_t expected[17] = {[0] = 1, [8] = 1, [16] = 0xff};
    const pg_bytes_view wire = {packed, sizeof(packed)};
    CHECK(pg_list_pack(PG_LIST_BYTES, list, allocate_one_byte_list, packed) == PG_OK);
    CHECK(memcmp(packed, expected, sizeof(packed)) == 0);
    payload[0] = 0;
    CHECK(pg_list_unpack(PG_LIST_BYTES, wire, check_bytes, NULL) == PG_OK);
    CHECK(pg_list_unpack(PG_LIST_UTF8, wire, check_bytes, NULL) == PG_INVALID_ARGUMENT);
    packed[8] = 2;
    CHECK(pg_list_unpack(PG_LIST_BYTES, wire, check_bytes, NULL) == PG_INVALID_ARGUMENT);
    packed[8] = 0;
    CHECK(pg_list_unpack(PG_LIST_BYTES, wire, check_bytes, NULL) == PG_INVALID_ARGUMENT);
    packed[0] = 2;
    CHECK(pg_list_unpack(PG_LIST_BYTES, wire, check_bytes, NULL) == PG_INVALID_ARGUMENT);
}

static void check_invalid_inputs(pg_token context) {
    uint64_t limit = 0;
    CHECK(pg_list_payload_limit(1, &limit) == PG_OK && limit == pg_value_default_limit() - 2 * sizeof(uint64_t));
    CHECK(pg_list_payload_limit(UINT64_MAX, &limit) == PG_RESOURCE_EXHAUSTED && limit == pg_value_default_limit() - 2 * sizeof(uint64_t));
    CHECK(pg_list_payload_limit(0, NULL) == PG_INVALID_ARGUMENT);

    pg_token owner = {0};
    const uint8_t invalid[] = {0xff};
    const pg_bytes_view item = {invalid, sizeof(invalid)};
    const pg_list_view view = {&item, 1};
    CHECK(pg_list_validate(PG_LIST_UTF8, view) == PG_INVALID_ARGUMENT);
    CHECK(pg_list_validate(PG_LIST_BYTES, view) == PG_OK);
    CHECK(pg_list_validate(PG_VALUE_BYTES, view) == PG_INVALID_ARGUMENT);
    CHECK(pg_list_validate(PG_LIST_BYTES, (pg_list_view){NULL, 1}) == PG_INVALID_ARGUMENT);
    CHECK(pg_list_validate(PG_LIST_BYTES, (pg_list_view){&item, UINT64_MAX}) == PG_RESOURCE_EXHAUSTED);
    CHECK(pg_list_validate(PG_LIST_BYTES, (pg_list_view){(const pg_bytes_view*)((const uint8_t*)&item + 1), 1}) == PG_INVALID_ARGUMENT);

    const pg_bytes_view too_large = {invalid, PG_DEFAULT_MAX_VALUE_BYTES};
    CHECK(pg_list_validate(PG_LIST_BYTES, (pg_list_view){&too_large, 1}) == PG_RESOURCE_EXHAUSTED);
    CHECK(pg_list_validate(PG_LIST_UTF8, (pg_list_view){&too_large, 1}) == PG_RESOURCE_EXHAUSTED);
    CHECK(pg_list_copy(context, PG_LIST_UTF8, view, &owner) == PG_INVALID_ARGUMENT);
    CHECK(pg_value_is_empty(owner));
    const uint8_t valid[] = {'x'};
    const pg_bytes_view partial[] = {{valid, sizeof(valid)}, item};
    CHECK(pg_list_copy(context, PG_LIST_UTF8, (pg_list_view){partial, 2}, &owner) == PG_INVALID_ARGUMENT);
    CHECK(pg_value_is_empty(owner));
    CHECK(pg_list_copy(context, PG_LIST_BYTES, view, NULL) == PG_INVALID_ARGUMENT);
    const pg_bytes_view payload_alias = {(const uint8_t*)&owner, sizeof(owner)};
    CHECK(pg_list_copy(context, PG_LIST_BYTES, (pg_list_view){&payload_alias, 1}, &owner) == PG_INVALID_ARGUMENT);
    CHECK(pg_list_copy(context, PG_LIST_BYTES, (pg_list_view){(const pg_bytes_view*)&owner, 1}, &owner) == PG_INVALID_ARGUMENT);
    CHECK(pg_list_get(NULL, 0, NULL) == PG_INVALID_ARGUMENT);

    CHECK(pg_list_copy(context, PG_LIST_BYTES, view, &owner) == PG_OK);
    CHECK(pg_list_read(owner, PG_LIST_BYTES, check_bytes, NULL) == PG_OK);
    CHECK(pg_list_read(owner, PG_LIST_UTF8, check_empty, NULL) == PG_INVALID_DESCRIPTOR);
    CHECK(pg_list_read(owner, PG_VALUE_BYTES, check_empty, NULL) == PG_INVALID_ARGUMENT);
    CHECK(pg_list_read(owner, PG_LIST_BYTES, NULL, NULL) == PG_INVALID_ARGUMENT);
    pg_value_clear(&owner);
    CHECK(pg_list_copy(context, PG_LIST_BYTES, (pg_list_view){NULL, 0}, &owner) == PG_OK);
    CHECK(pg_list_read(owner, PG_LIST_BYTES, check_empty, NULL) == PG_OK);
    pg_value_clear(&owner);
}

int main(void) {
    list_state state = {0};
    CHECK(pg_context_open(&state.context) == PG_OK);
    check_invalid_inputs(state.context);
    check_packed_list();

    uint8_t tail[] = {'z'};
    uint8_t middle[] = {'a', 0, 'b'};
    pg_bytes_view elements[] = {{tail, sizeof(tail)}, {NULL, 0}, {middle, sizeof(middle)}, {tail, sizeof(tail)}};
    CHECK(pg_list_copy(state.context, PG_LIST_UTF8, (pg_list_view){elements, 4}, &state.owner) == PG_OK);
    elements[0] = (pg_bytes_view){0};
    tail[0] = 'q';
    middle[0] = 'p';
    CHECK(pg_list_read(state.owner, PG_LIST_UTF8, check_order, &state) == PG_PROVIDER_FAILED);
    CHECK(pg_list_read(state.owner, PG_LIST_UTF8, check_empty, NULL) == PG_STALE_HANDLE);
    CHECK(pg_context_close(state.context) == PG_OK);
    CHECK(pg_context_release(state.context) == PG_OK);
    return 0;
}
