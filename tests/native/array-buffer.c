#include <math.h>
#include <polyglue/array-capture.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>

#define CHECK(condition)                                                                  \
    do {                                                                                  \
        if (!(condition)) {                                                               \
            fprintf(stderr, "Array check failed at line %d: %s\n", __LINE__, #condition); \
            abort();                                                                      \
        }                                                                                 \
    } while (0)

typedef struct read_state {
    pg_token owner;
    pg_token context;
} read_state;

static pg_status PG_CALL read_uint64(void* cookie, pg_array_view view) {
    read_state* state = cookie;
    const uint64_t* values = view.data;
    CHECK(view.count == 3 && (uintptr_t)view.data % _Alignof(uint64_t) == 0);
    CHECK(values[0] == 0 && values[1] == (UINT64_C(1) << 53) + 1 && values[2] == UINT64_MAX);
    CHECK(pg_value_release(state->owner) == PG_OK);
    CHECK(pg_context_close(state->context) == PG_DRAIN_PENDING);
    CHECK(values[2] == UINT64_MAX);
    return PG_PROVIDER_FAILED;
}

static pg_status PG_CALL read_float(void* cookie, pg_array_view view) {
    (void)cookie;
    const float* values = view.data;
    CHECK(view.count == 2 && (uintptr_t)view.data % _Alignof(float) == 0);
    CHECK(values[0] == 0.0f && signbit(values[0]) && values[1] == 0.5f);
    return PG_OK;
}

static pg_status PG_CALL read_bool(void* cookie, pg_array_view view) {
    (void)cookie;
    const uint8_t* values = view.data;
    CHECK(view.count == 2 && values[0] == 1 && values[1] == 0);
    return PG_OK;
}

static pg_status PG_CALL read_empty(void* cookie, pg_array_view view) {
    (void)cookie;
    CHECK(view.count == 0 && view.data == NULL);
    return PG_OK;
}

static pg_status PG_CALL never_value_reader(void* cookie, pg_bytes_view view) {
    (void)cookie;
    (void)view;
    abort();
}

static void validate_shapes(void) {
    const uint64_t input[] = {UINT64_MAX, 0};
    const uint8_t boolean[] = {0, 1, 2};
    const pg_scalar_kind kinds[] = {PG_SCALAR_BOOL, PG_SCALAR_I8, PG_SCALAR_U8, PG_SCALAR_I16, PG_SCALAR_U16, PG_SCALAR_I32, PG_SCALAR_U32, PG_SCALAR_I64, PG_SCALAR_U64, PG_SCALAR_F32, PG_SCALAR_F64};
    const pg_scalar_kind list_kinds[] = {PG_LIST_BOOL, PG_LIST_I8, PG_LIST_U8, PG_LIST_I16, PG_LIST_U16, PG_LIST_I32, PG_LIST_U32, PG_LIST_I64, PG_LIST_U64, PG_LIST_F32, PG_LIST_F64};
    _Alignas(max_align_t) const uint64_t zero = 0;

    for (size_t index = 0; index < sizeof(kinds) / sizeof(kinds[0]); ++index) {
        CHECK(pg_array_validate(kinds[index], (pg_array_view){NULL, 0}) == PG_OK);
        uint64_t array_size = 0;
        uint64_t list_size = 0;
        CHECK(pg_array_measure(kinds[index], (pg_array_view){&zero, 1}, &array_size) == PG_OK);
        CHECK(pg_array_measure(list_kinds[index], (pg_array_view){&zero, 1}, &list_size) == PG_OK && list_size == array_size);
    }

    CHECK(pg_array_validate(PG_VALUE_BYTES, (pg_array_view){NULL, 0}) == PG_INVALID_ARGUMENT);
    CHECK(pg_array_validate(PG_SCALAR_BOOL, (pg_array_view){boolean, 2}) == PG_OK);
    CHECK(pg_array_validate(PG_SCALAR_BOOL, (pg_array_view){boolean, 3}) == PG_INVALID_ARGUMENT);
    CHECK(pg_array_validate(PG_LIST_BOOL, (pg_array_view){boolean, 2}) == PG_OK);
    CHECK(pg_array_validate(PG_LIST_BOOL, (pg_array_view){boolean, 3}) == PG_INVALID_ARGUMENT);
    CHECK(pg_array_validate(PG_LIST_U64, (pg_array_view){input, 2}) == PG_OK);
    CHECK(pg_array_validate(PG_LIST_U64, (pg_array_view){(const uint8_t*)input + 1, 1}) == PG_INVALID_ARGUMENT);
    CHECK(pg_array_validate(PG_SCALAR_U8, (pg_array_view){boolean, 3}) == PG_OK);
    CHECK(pg_array_validate(PG_SCALAR_U64, (pg_array_view){NULL, 1}) == PG_INVALID_ARGUMENT);
    CHECK(pg_array_validate(PG_SCALAR_U64, (pg_array_view){input, UINT64_MAX}) == PG_RESOURCE_EXHAUSTED);
    CHECK(pg_array_validate(PG_SCALAR_U64, (pg_array_view){(const uint8_t*)input + 1, 1}) == PG_INVALID_ARGUMENT);
    CHECK(pg_array_validate(PG_SCALAR_U8, (pg_array_view){(const void*)UINTPTR_MAX, 2}) == PG_INVALID_ARGUMENT);
}

static void verify_copies(void) {
    pg_token context = {0};
    pg_token owner = {0};
    CHECK(pg_context_open(&context) == PG_OK);

    const uint8_t invalid[] = {0, 2};
    CHECK(pg_array_copy(context, PG_SCALAR_BOOL, (pg_array_view){invalid, 2}, &owner) == PG_INVALID_ARGUMENT);
    CHECK(pg_value_is_empty(owner));
    CHECK(pg_array_copy(context, PG_VALUE_UTF8, (pg_array_view){NULL, 0}, &owner) == PG_INVALID_ARGUMENT);
    CHECK(pg_array_copy(context, PG_SCALAR_U8, (pg_array_view){&owner, sizeof(owner)}, &owner) == PG_INVALID_ARGUMENT);

    float floats[] = {-0.0f, 0.5f};
    CHECK(pg_array_copy(context, PG_SCALAR_F32, (pg_array_view){floats, 2}, &owner) == PG_OK);
    floats[1] = -1.0f;
    CHECK(pg_array_read(owner, PG_SCALAR_F32, read_float, NULL) == PG_OK);
    CHECK(pg_array_read(owner, PG_SCALAR_U32, read_empty, NULL) == PG_INVALID_DESCRIPTOR);
    CHECK(pg_value_read(owner, PG_VALUE_BYTES, never_value_reader, NULL) == PG_INVALID_DESCRIPTOR);
    CHECK(pg_array_read(owner, PG_VALUE_BYTES, read_empty, NULL) == PG_INVALID_ARGUMENT);
    CHECK(pg_array_read(owner, PG_SCALAR_F32, NULL, NULL) == PG_INVALID_ARGUMENT);
    pg_value_clear(&owner);

    const uint8_t boolean[] = {1, 0};
    CHECK(pg_array_copy(context, PG_SCALAR_BOOL, (pg_array_view){boolean, 2}, &owner) == PG_OK);
    CHECK(pg_array_read(owner, PG_SCALAR_U8, read_empty, NULL) == PG_INVALID_DESCRIPTOR);
    CHECK(pg_array_read(owner, PG_SCALAR_BOOL, read_bool, NULL) == PG_OK);
    pg_value_clear(&owner);

    CHECK(pg_array_copy(context, PG_SCALAR_I64, (pg_array_view){NULL, 0}, &owner) == PG_OK);
    CHECK(pg_array_read(owner, PG_SCALAR_I64, read_empty, NULL) == PG_OK);
    pg_value_clear(&owner);

    uint64_t numbers[] = {0, (UINT64_C(1) << 53) + 1, UINT64_MAX};
    CHECK(pg_array_copy(context, PG_SCALAR_U64, (pg_array_view){numbers, 3}, &owner) == PG_OK);
    numbers[2] = 0;
    read_state state = {owner, context};
    CHECK(pg_array_read(owner, PG_SCALAR_U64, read_uint64, &state) == PG_PROVIDER_FAILED);
    CHECK(pg_array_read(owner, PG_SCALAR_U64, read_empty, NULL) == PG_STALE_HANDLE);
    CHECK(pg_context_release(context) == PG_OK);
}

int main(void) {
    validate_shapes();
    verify_copies();
    return EXIT_SUCCESS;
}
