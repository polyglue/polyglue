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
    polyglue_token context;
    polyglue_token owner;
} list_state;

static polyglue_status POLYGLUE_CALL check_order(void* cookie, const polyglue_list_access* access) {
    list_state* state = cookie;
    CHECK(polyglue_list_count(access) == 4);

    polyglue_bytes_view item = {0};
    CHECK(polyglue_list_get(access, 0, &item, NULL) == POLYGLUE_OK && item.size == 1 && item.data[0] == 'z');
    CHECK(polyglue_list_get(access, 1, &item, NULL) == POLYGLUE_OK && item.size == 0 && item.data == NULL);
    CHECK(polyglue_list_get(access, 2, &item, NULL) == POLYGLUE_OK && item.size == 3 && memcmp(item.data, "a\0b", 3) == 0);
    CHECK(polyglue_list_get(access, 3, &item, NULL) == POLYGLUE_OK && item.size == 1 && item.data[0] == 'z');
    CHECK(polyglue_list_get(access, 4, &item, NULL) == POLYGLUE_INVALID_ARGUMENT && item.size == 1 && item.data[0] == 'z');
    CHECK(polyglue_list_get(access, 0, NULL, NULL) == POLYGLUE_INVALID_ARGUMENT);
    CHECK(polyglue_list_get(access, 0, (polyglue_bytes_view*)access, NULL) == POLYGLUE_INVALID_ARGUMENT);

    CHECK(polyglue_value_release(state->owner, NULL) == POLYGLUE_OK);
    CHECK(polyglue_context_close(state->context, NULL) == POLYGLUE_DRAIN_PENDING);
    CHECK(polyglue_list_get(access, 2, &item, NULL) == POLYGLUE_OK && item.size == 3 && memcmp(item.data, "a\0b", 3) == 0);
    return POLYGLUE_PROVIDER_FAILED;
}

static polyglue_status POLYGLUE_CALL check_bytes(void* cookie, const polyglue_list_access* access) {
    (void)cookie;
    CHECK(polyglue_list_count(access) == 1);
    polyglue_bytes_view item = {0};
    CHECK(polyglue_list_get(access, 0, &item, NULL) == POLYGLUE_OK && item.size == 1 && item.data[0] == 0xff);
    return POLYGLUE_OK;
}

static polyglue_status POLYGLUE_CALL check_empty(void* cookie, const polyglue_list_access* access) {
    (void)cookie;
    CHECK(polyglue_list_count(access) == 0);
    polyglue_bytes_view item = {0};
    CHECK(polyglue_list_get(access, 0, &item, NULL) == POLYGLUE_INVALID_ARGUMENT);
    return POLYGLUE_OK;
}

static polyglue_status POLYGLUE_CALL allocate_one_byte_list(void* cookie, uint64_t size, uint8_t** output) {
    CHECK(size == 17);
    *output = cookie;
    return POLYGLUE_OK;
}

static void check_packed_list(void) {
    uint8_t payload[] = {0xff};
    const polyglue_bytes_view item = {payload, sizeof(payload)};
    const polyglue_list_view list = {&item, 1};
    uint8_t packed[17] = {0};
    const uint8_t expected[17] = {[0] = 1, [8] = 1, [16] = 0xff};
    const polyglue_bytes_view wire = {packed, sizeof(packed)};
    CHECK(polyglue_list_pack(POLYGLUE_LIST_BYTES, list, allocate_one_byte_list, packed, NULL) == POLYGLUE_OK);
    CHECK(memcmp(packed, expected, sizeof(packed)) == 0);
    payload[0] = 0;
    CHECK(polyglue_list_unpack(POLYGLUE_LIST_BYTES, wire, check_bytes, NULL, NULL) == POLYGLUE_OK);
    CHECK(polyglue_list_unpack(POLYGLUE_LIST_UTF8, wire, check_bytes, NULL, NULL) == POLYGLUE_INVALID_ARGUMENT);
    packed[8] = 2;
    CHECK(polyglue_list_unpack(POLYGLUE_LIST_BYTES, wire, check_bytes, NULL, NULL) == POLYGLUE_INVALID_ARGUMENT);
    packed[8] = 0;
    CHECK(polyglue_list_unpack(POLYGLUE_LIST_BYTES, wire, check_bytes, NULL, NULL) == POLYGLUE_INVALID_ARGUMENT);
    packed[0] = 2;
    CHECK(polyglue_list_unpack(POLYGLUE_LIST_BYTES, wire, check_bytes, NULL, NULL) == POLYGLUE_INVALID_ARGUMENT);
}

static void check_invalid_inputs(polyglue_token context) {
    uint64_t limit = 0;
    CHECK(polyglue_list_payload_limit(1, &limit, NULL) == POLYGLUE_OK && limit == polyglue_value_default_limit() - 2 * sizeof(uint64_t));
    CHECK(polyglue_list_payload_limit(UINT64_MAX, &limit, NULL) == POLYGLUE_RESOURCE_EXHAUSTED && limit == polyglue_value_default_limit() - 2 * sizeof(uint64_t));
    CHECK(polyglue_list_payload_limit(0, NULL, NULL) == POLYGLUE_INVALID_ARGUMENT);

    polyglue_token owner = POLYGLUE_TOKEN_INIT;
    const uint8_t invalid[] = {0xff};
    const polyglue_bytes_view item = {invalid, sizeof(invalid)};
    const polyglue_list_view view = {&item, 1};
    CHECK(polyglue_list_validate(POLYGLUE_LIST_UTF8, view, NULL) == POLYGLUE_INVALID_ARGUMENT);
    CHECK(polyglue_list_measure(POLYGLUE_LIST_BYTES, view, NULL, NULL) == POLYGLUE_INVALID_ARGUMENT);
    CHECK(polyglue_list_validate(POLYGLUE_LIST_BYTES, view, NULL) == POLYGLUE_OK);
    CHECK(polyglue_list_validate(POLYGLUE_VALUE_BYTES, view, NULL) == POLYGLUE_INVALID_ARGUMENT);
    CHECK(polyglue_list_validate(POLYGLUE_LIST_BYTES, (polyglue_list_view){NULL, 1}, NULL) == POLYGLUE_INVALID_ARGUMENT);
    CHECK(polyglue_list_validate(POLYGLUE_LIST_BYTES, (polyglue_list_view){&item, UINT64_MAX}, NULL) == POLYGLUE_RESOURCE_EXHAUSTED);
    CHECK(polyglue_list_validate(POLYGLUE_LIST_BYTES, (polyglue_list_view){(const polyglue_bytes_view*)((const uint8_t*)&item + 1), 1}, NULL) == POLYGLUE_INVALID_ARGUMENT);

    const polyglue_bytes_view tooLarge = {invalid, POLYGLUE_DEFAULT_MAX_VALUE_BYTES};
    CHECK(polyglue_list_validate(POLYGLUE_LIST_BYTES, (polyglue_list_view){&tooLarge, 1}, NULL) == POLYGLUE_RESOURCE_EXHAUSTED);
    CHECK(polyglue_list_validate(POLYGLUE_LIST_UTF8, (polyglue_list_view){&tooLarge, 1}, NULL) == POLYGLUE_RESOURCE_EXHAUSTED);
    CHECK(polyglue_list_copy(context, POLYGLUE_LIST_UTF8, view, &owner, NULL) == POLYGLUE_INVALID_ARGUMENT);
    CHECK(polyglue_value_is_empty(owner));
    const uint8_t valid[] = {'x'};
    const polyglue_bytes_view partial[] = {{valid, sizeof(valid)}, item};
    CHECK(polyglue_list_copy(context, POLYGLUE_LIST_UTF8, (polyglue_list_view){partial, 2}, &owner, NULL) == POLYGLUE_INVALID_ARGUMENT);
    CHECK(polyglue_value_is_empty(owner));
    CHECK(polyglue_list_copy(context, POLYGLUE_LIST_BYTES, view, NULL, NULL) == POLYGLUE_INVALID_ARGUMENT);
    const polyglue_bytes_view payloadAlias = {(const uint8_t*)&owner, sizeof(owner)};
    CHECK(polyglue_list_copy(context, POLYGLUE_LIST_BYTES, (polyglue_list_view){&payloadAlias, 1}, &owner, NULL) == POLYGLUE_INVALID_ARGUMENT);
    CHECK(polyglue_list_copy(context, POLYGLUE_LIST_BYTES, (polyglue_list_view){(const polyglue_bytes_view*)&owner, 1}, &owner, NULL) == POLYGLUE_INVALID_ARGUMENT);
    CHECK(polyglue_list_get(NULL, 0, NULL, NULL) == POLYGLUE_INVALID_ARGUMENT);

    CHECK(polyglue_list_copy(context, POLYGLUE_LIST_BYTES, view, &owner, NULL) == POLYGLUE_OK);
    CHECK(polyglue_list_read(owner, POLYGLUE_LIST_BYTES, check_bytes, NULL, NULL) == POLYGLUE_OK);
    CHECK(polyglue_list_read(owner, POLYGLUE_LIST_UTF8, check_empty, NULL, NULL) == POLYGLUE_INVALID_DESCRIPTOR);
    CHECK(polyglue_list_read(owner, POLYGLUE_VALUE_BYTES, check_empty, NULL, NULL) == POLYGLUE_INVALID_ARGUMENT);
    CHECK(polyglue_list_read(owner, POLYGLUE_LIST_BYTES, NULL, NULL, NULL) == POLYGLUE_INVALID_ARGUMENT);
    polyglue_value_clear(&owner);
    CHECK(polyglue_list_copy(context, POLYGLUE_LIST_BYTES, (polyglue_list_view){NULL, 0}, &owner, NULL) == POLYGLUE_OK);
    CHECK(polyglue_list_read(owner, POLYGLUE_LIST_BYTES, check_empty, NULL, NULL) == POLYGLUE_OK);
    polyglue_value_clear(&owner);
}

int main(void) {
    list_state state = {0};
    CHECK(polyglue_context_open(NULL, &state.context, NULL) == POLYGLUE_OK);
    check_invalid_inputs(state.context);
    check_packed_list();

    uint8_t tail[] = {'z'};
    uint8_t middle[] = {'a', 0, 'b'};
    polyglue_bytes_view elements[] = {{tail, sizeof(tail)}, {NULL, 0}, {middle, sizeof(middle)}, {tail, sizeof(tail)}};
    CHECK(polyglue_list_copy(state.context, POLYGLUE_LIST_UTF8, (polyglue_list_view){elements, 4}, &state.owner, NULL) == POLYGLUE_OK);
    elements[0] = (polyglue_bytes_view){0};
    tail[0] = 'q';
    middle[0] = 'p';
    CHECK(polyglue_list_read(state.owner, POLYGLUE_LIST_UTF8, check_order, &state, NULL) == POLYGLUE_PROVIDER_FAILED);
    CHECK(polyglue_list_read(state.owner, POLYGLUE_LIST_UTF8, check_empty, NULL, NULL) == POLYGLUE_STALE_HANDLE);
    CHECK(polyglue_context_close(state.context, NULL) == POLYGLUE_OK);
    CHECK(polyglue_context_release(state.context, NULL) == POLYGLUE_OK);
    return 0;
}
