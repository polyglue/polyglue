#include <polyglue/value.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "polyglue-native.h"

#define CHECK(condition)                                                            \
    do {                                                                            \
        if (!(condition)) {                                                         \
            fprintf(stderr, "Check failed at line %d: %s\n", __LINE__, #condition); \
            abort();                                                                \
        }                                                                           \
    } while (0)

static polyglue_status POLYGLUE_CALL text(const char* value, polyglue_submit_polyglue_zoo_call_named_name submit, void* resultCookie) {
    const polyglue_bytes_view view = {(const uint8_t*)value, strlen(value)};
    return submit(resultCookie, view);
}

static polyglue_status POLYGLUE_CALL dog_name(void* cookie, polyglue_submit_polyglue_zoo_call_named_name submit, void* resultCookie, polyglue_error_details** details) {
    (void)details;

    (void)cookie;
    return text("Rex", submit, resultCookie);
}

static polyglue_status POLYGLUE_CALL cat_name(void* cookie, polyglue_submit_polyglue_zoo_call_named_name submit, void* resultCookie, polyglue_error_details** details) {
    (void)details;

    (void)cookie;
    return text("Tom", submit, resultCookie);
}

static polyglue_status POLYGLUE_CALL four_legs(void* cookie, int32_t* result, polyglue_error_details** details) {
    (void)details;

    (void)cookie;
    *result = 4;
    return POLYGLUE_OK;
}

static polyglue_status POLYGLUE_CALL bark(void* cookie, int32_t times, polyglue_submit_polyglue_zoo_call_dog_bark submit, void* resultCookie, polyglue_error_details** details) {
    (void)details;

    (void)cookie;
    const char* value = times == 2 ? "woof woof" : "woof";
    const polyglue_bytes_view view = {(const uint8_t*)value, strlen(value)};
    return submit(resultCookie, view);
}

static void POLYGLUE_CALL destroy(void* cookie) {
    ++*(int*)cookie;
}

static polyglue_status POLYGLUE_CALL compare(void* cookie, polyglue_bytes_view view) {
    const char* expected = cookie;
    return view.size == strlen(expected) && memcmp(view.data, expected, view.size) == 0 ? POLYGLUE_OK : POLYGLUE_PROVIDER_FAILED;
}

static void check_text(polyglue_token* value, const char* expected) {
    CHECK(polyglue_value_read(*value, POLYGLUE_VALUE_UTF8, compare, (void*)expected) == POLYGLUE_OK);
    polyglue_value_clear(value);
}

/* A derived C table embeds its base table, so one provider answers calls of its own interface and of every inherited interface. */
int main(void) {
    static const polyglue_zoo_interface_dog_table dogTable = {
        {POLYGLUE_ABI_VERSION, sizeof(polyglue_zoo_interface_dog_table)},
        {{POLYGLUE_ABI_VERSION, sizeof(polyglue_zoo_interface_animal_table)}, {{POLYGLUE_ABI_VERSION, sizeof(polyglue_zoo_interface_named_table)}, dog_name}, four_legs},
        bark,
    };
    static const polyglue_zoo_interface_animal_table catTable = {{POLYGLUE_ABI_VERSION, sizeof(polyglue_zoo_interface_animal_table)}, {{POLYGLUE_ABI_VERSION, sizeof(polyglue_zoo_interface_named_table)}, cat_name}, four_legs};
    polyglue_token context = {{0, 0}, 0, 0};
    polyglue_token dog = {{0, 0}, 0, 0};
    polyglue_token cat = {{0, 0}, 0, 0};
    polyglue_token value = {{0, 0}, 0, 0};
    int destroyed = 0;
    int32_t legs = 0;
    CHECK(polyglue_context_open(NULL, &context) == POLYGLUE_OK);
    CHECK(polyglue_zoo_interface_dog_bind(context, &dogTable, &destroyed, destroy, &dog) == POLYGLUE_OK);
    CHECK(polyglue_zoo_interface_animal_bind(context, &catTable, &destroyed, destroy, &cat) == POLYGLUE_OK);

    CHECK(polyglue_zoo_call_named_name(dog, &value, NULL) == POLYGLUE_OK);
    check_text(&value, "Rex");
    CHECK(polyglue_zoo_call_animal_legs(dog, &legs, NULL) == POLYGLUE_OK && legs == 4);
    CHECK(polyglue_zoo_call_dog_bark(dog, 2, &value, NULL) == POLYGLUE_OK);
    check_text(&value, "woof woof");

    CHECK(polyglue_zoo_call_named_name(cat, &value, NULL) == POLYGLUE_OK);
    check_text(&value, "Tom");
    CHECK(polyglue_zoo_call_dog_bark(cat, 1, &value, NULL) == POLYGLUE_INCOMPATIBLE_CONTRACT && polyglue_value_is_empty(value));
    CHECK(polyglue_provider_supports(cat, polyglue_zoo_interface_dog_contract(), sizeof(polyglue_zoo_interface_dog_table)) == POLYGLUE_INCOMPATIBLE_CONTRACT);
    CHECK(polyglue_provider_supports(dog, polyglue_zoo_interface_named_contract(), sizeof(polyglue_zoo_interface_named_table)) == POLYGLUE_OK);
    CHECK(polyglue_zoo_interface_dog_bind(context, NULL, &destroyed, destroy, &value) == POLYGLUE_INVALID_DESCRIPTOR);

    CHECK(polyglue_provider_release(dog) == POLYGLUE_OK && polyglue_provider_release(cat) == POLYGLUE_OK && destroyed == 2);
    CHECK(polyglue_context_close(context) == POLYGLUE_OK && polyglue_context_release(context) == POLYGLUE_OK);
    puts("C inheritance passed");
    return 0;
}
