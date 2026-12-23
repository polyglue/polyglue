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
    polyglue_token owner;
    polyglue_token context;
} read_state;

static polyglue_status POLYGLUE_CALL read_uint64(void* cookie, polyglue_array_view view) {
    read_state* state = cookie;
    const uint64_t* values = view.data;
    CHECK(view.count == 3 && (uintptr_t)view.data % _Alignof(uint64_t) == 0);
    CHECK(values[0] == 0 && values[1] == (UINT64_C(1) << 53) + 1 && values[2] == UINT64_MAX);
    CHECK(polyglue_value_release(state->owner, NULL) == POLYGLUE_OK);
    CHECK(polyglue_context_close(state->context, NULL) == POLYGLUE_DRAIN_PENDING);
    CHECK(values[2] == UINT64_MAX);
    return POLYGLUE_PROVIDER_FAILED;
}

static polyglue_status POLYGLUE_CALL read_float(void* cookie, polyglue_array_view view) {
    (void)cookie;
    const float* values = view.data;
    CHECK(view.count == 2 && (uintptr_t)view.data % _Alignof(float) == 0);
    CHECK(values[0] == 0.0f && signbit(values[0]) && values[1] == 0.5f);
    return POLYGLUE_OK;
}

static polyglue_status POLYGLUE_CALL read_bool(void* cookie, polyglue_array_view view) {
    (void)cookie;
    const uint8_t* values = view.data;
    CHECK(view.count == 2 && values[0] == 1 && values[1] == 0);
    return POLYGLUE_OK;
}

static polyglue_status POLYGLUE_CALL read_empty(void* cookie, polyglue_array_view view) {
    (void)cookie;
    CHECK(view.count == 0 && view.data == NULL);
    return POLYGLUE_OK;
}

static polyglue_status POLYGLUE_CALL never_value_reader(void* cookie, polyglue_bytes_view view) {
    (void)cookie;
    (void)view;
    abort();
}

static void validate_shapes(void) {
    const uint64_t input[] = {UINT64_MAX, 0};
    const uint8_t boolean[] = {0, 1, 2};
    const polyglue_scalar_kind kinds[] = {POLYGLUE_SCALAR_BOOL, POLYGLUE_SCALAR_I8, POLYGLUE_SCALAR_U8, POLYGLUE_SCALAR_I16, POLYGLUE_SCALAR_U16, POLYGLUE_SCALAR_I32, POLYGLUE_SCALAR_U32, POLYGLUE_SCALAR_I64, POLYGLUE_SCALAR_U64, POLYGLUE_SCALAR_F32, POLYGLUE_SCALAR_F64};
    const polyglue_scalar_kind listKinds[] = {POLYGLUE_LIST_BOOL, POLYGLUE_LIST_I8, POLYGLUE_LIST_U8, POLYGLUE_LIST_I16, POLYGLUE_LIST_U16, POLYGLUE_LIST_I32, POLYGLUE_LIST_U32, POLYGLUE_LIST_I64, POLYGLUE_LIST_U64, POLYGLUE_LIST_F32, POLYGLUE_LIST_F64};
    _Alignas(16) const uint64_t zero = 0;

    for (size_t index = 0; index < sizeof(kinds) / sizeof(kinds[0]); ++index) {
        CHECK(polyglue_array_validate(kinds[index], (polyglue_array_view){NULL, 0}, NULL) == POLYGLUE_OK);
        uint64_t arraySize = 0;
        uint64_t listSize = 0;
        CHECK(polyglue_array_measure(kinds[index], (polyglue_array_view){&zero, 1}, &arraySize, NULL) == POLYGLUE_OK);
        CHECK(polyglue_array_measure(listKinds[index], (polyglue_array_view){&zero, 1}, &listSize, NULL) == POLYGLUE_OK && listSize == arraySize);
    }

    CHECK(polyglue_array_validate(POLYGLUE_VALUE_BYTES, (polyglue_array_view){NULL, 0}, NULL) == POLYGLUE_INVALID_ARGUMENT);
    CHECK(polyglue_array_validate(POLYGLUE_SCALAR_BOOL, (polyglue_array_view){boolean, 2}, NULL) == POLYGLUE_OK);
    CHECK(polyglue_array_validate(POLYGLUE_SCALAR_BOOL, (polyglue_array_view){boolean, 3}, NULL) == POLYGLUE_INVALID_ARGUMENT);
    CHECK(polyglue_array_validate(POLYGLUE_LIST_BOOL, (polyglue_array_view){boolean, 2}, NULL) == POLYGLUE_OK);
    CHECK(polyglue_array_validate(POLYGLUE_LIST_BOOL, (polyglue_array_view){boolean, 3}, NULL) == POLYGLUE_INVALID_ARGUMENT);
    CHECK(polyglue_array_validate(POLYGLUE_LIST_U64, (polyglue_array_view){input, 2}, NULL) == POLYGLUE_OK);
    CHECK(polyglue_array_validate(POLYGLUE_LIST_U64, (polyglue_array_view){(const uint8_t*)input + 1, 1}, NULL) == POLYGLUE_INVALID_ARGUMENT);
    CHECK(polyglue_array_validate(POLYGLUE_SCALAR_U8, (polyglue_array_view){boolean, 3}, NULL) == POLYGLUE_OK);
    CHECK(polyglue_array_validate(POLYGLUE_SCALAR_U64, (polyglue_array_view){NULL, 1}, NULL) == POLYGLUE_INVALID_ARGUMENT);
    CHECK(polyglue_array_validate(POLYGLUE_SCALAR_U64, (polyglue_array_view){input, UINT64_MAX}, NULL) == POLYGLUE_RESOURCE_EXHAUSTED);
    CHECK(polyglue_array_validate(POLYGLUE_SCALAR_U64, (polyglue_array_view){(const uint8_t*)input + 1, 1}, NULL) == POLYGLUE_INVALID_ARGUMENT);
    CHECK(polyglue_array_validate(POLYGLUE_SCALAR_U8, (polyglue_array_view){(const void*)UINTPTR_MAX, 2}, NULL) == POLYGLUE_INVALID_ARGUMENT);
}

static void verify_copies(void) {
    polyglue_token context = POLYGLUE_TOKEN_INIT;
    polyglue_token owner = POLYGLUE_TOKEN_INIT;
    CHECK(polyglue_context_open(NULL, &context, NULL) == POLYGLUE_OK);

    const uint8_t invalid[] = {0, 2};
    CHECK(polyglue_array_copy(context, POLYGLUE_SCALAR_BOOL, (polyglue_array_view){invalid, 2}, &owner, NULL) == POLYGLUE_INVALID_ARGUMENT);
    CHECK(polyglue_value_is_empty(owner));
    CHECK(polyglue_array_copy(context, POLYGLUE_VALUE_UTF8, (polyglue_array_view){NULL, 0}, &owner, NULL) == POLYGLUE_INVALID_ARGUMENT);
    CHECK(polyglue_array_copy(context, POLYGLUE_SCALAR_U8, (polyglue_array_view){&owner, sizeof(owner)}, &owner, NULL) == POLYGLUE_INVALID_ARGUMENT);

    float floats[] = {-0.0f, 0.5f};
    CHECK(polyglue_array_copy(context, POLYGLUE_SCALAR_F32, (polyglue_array_view){floats, 2}, &owner, NULL) == POLYGLUE_OK);
    floats[1] = -1.0f;
    CHECK(polyglue_array_read(owner, POLYGLUE_SCALAR_F32, read_float, NULL, NULL) == POLYGLUE_OK);
    CHECK(polyglue_array_read(owner, POLYGLUE_SCALAR_U32, read_empty, NULL, NULL) == POLYGLUE_INVALID_DESCRIPTOR);
    CHECK(polyglue_value_read(owner, POLYGLUE_VALUE_BYTES, never_value_reader, NULL, NULL) == POLYGLUE_INVALID_DESCRIPTOR);
    CHECK(polyglue_array_read(owner, POLYGLUE_VALUE_BYTES, read_empty, NULL, NULL) == POLYGLUE_INVALID_ARGUMENT);
    CHECK(polyglue_array_read(owner, POLYGLUE_SCALAR_F32, NULL, NULL, NULL) == POLYGLUE_INVALID_ARGUMENT);
    polyglue_value_clear(&owner);

    const uint8_t boolean[] = {1, 0};
    CHECK(polyglue_array_copy(context, POLYGLUE_SCALAR_BOOL, (polyglue_array_view){boolean, 2}, &owner, NULL) == POLYGLUE_OK);
    CHECK(polyglue_array_read(owner, POLYGLUE_SCALAR_U8, read_empty, NULL, NULL) == POLYGLUE_INVALID_DESCRIPTOR);
    CHECK(polyglue_array_read(owner, POLYGLUE_SCALAR_BOOL, read_bool, NULL, NULL) == POLYGLUE_OK);
    polyglue_value_clear(&owner);

    CHECK(polyglue_array_copy(context, POLYGLUE_SCALAR_I64, (polyglue_array_view){NULL, 0}, &owner, NULL) == POLYGLUE_OK);
    CHECK(polyglue_array_read(owner, POLYGLUE_SCALAR_I64, read_empty, NULL, NULL) == POLYGLUE_OK);
    polyglue_value_clear(&owner);

    uint64_t numbers[] = {0, (UINT64_C(1) << 53) + 1, UINT64_MAX};
    CHECK(polyglue_array_copy(context, POLYGLUE_SCALAR_U64, (polyglue_array_view){numbers, 3}, &owner, NULL) == POLYGLUE_OK);
    numbers[2] = 0;
    read_state state = {owner, context};
    CHECK(polyglue_array_read(owner, POLYGLUE_SCALAR_U64, read_uint64, &state, NULL) == POLYGLUE_PROVIDER_FAILED);
    CHECK(polyglue_array_read(owner, POLYGLUE_SCALAR_U64, read_empty, NULL, NULL) == POLYGLUE_STALE_HANDLE);
    CHECK(polyglue_context_release(context, NULL) == POLYGLUE_OK);
}

static void verify_measure(void) {
    const uint32_t numbers[] = {1, 2};
    const polyglue_array_view view = {numbers, 2};
    uint64_t total = 1;
    CHECK(polyglue_array_measure(POLYGLUE_SCALAR_U32, view, NULL, NULL) == POLYGLUE_INVALID_ARGUMENT);
    CHECK(polyglue_array_measure(POLYGLUE_SCALAR_U32, view, &total, NULL) == POLYGLUE_OK && total == 1 + 2 * sizeof(uint32_t) + 3);
}

int main(void) {
    verify_measure();
    validate_shapes();
    verify_copies();
    return EXIT_SUCCESS;
}
