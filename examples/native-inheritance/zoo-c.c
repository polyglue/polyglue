#include <polyglue/value.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "zoo.h"

#define CHECK(condition)                                                            \
    do {                                                                            \
        if (!(condition)) {                                                         \
            fprintf(stderr, "Check failed at line %d: %s\n", __LINE__, #condition); \
            abort();                                                                \
        }                                                                           \
    } while (0)

static polyglue_status POLYGLUE_CALL text(const char* value, zoo_resident_name_submit submit, void* resultCookie) {
    const polyglue_bytes_view view = {(const uint8_t*)value, strlen(value)};
    return submit(resultCookie, view);
}

static polyglue_status POLYGLUE_CALL dog_name(void* cookie, zoo_resident_name_submit submit, void* resultCookie, polyglue_error_details** details) {
    (void)details;

    (void)cookie;
    return text("Rex", submit, resultCookie);
}

static polyglue_status POLYGLUE_CALL cat_name(void* cookie, zoo_resident_name_submit submit, void* resultCookie, polyglue_error_details** details) {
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

static polyglue_status POLYGLUE_CALL bark(void* cookie, int32_t times, zoo_dog_bark_submit submit, void* resultCookie, polyglue_error_details** details) {
    (void)details;

    (void)cookie;
    const char* value = times == 2 ? "woof woof" : "woof";
    const polyglue_bytes_view view = {(const uint8_t*)value, strlen(value)};
    return submit(resultCookie, view);
}

static polyglue_status POLYGLUE_CALL formal_name(void* cookie, uint8_t formal, zoo_dog_name_bool_submit submit, void* resultCookie, polyglue_error_details** details) {
    (void)details;

    (void)cookie;
    const char* value = formal ? "Sir Rex" : "Rex";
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
    CHECK(polyglue_value_read(*value, POLYGLUE_VALUE_UTF8, compare, (void*)expected, NULL) == POLYGLUE_OK);
    polyglue_value_clear(value);
}

/* A derived C table embeds its base table, so one provider answers calls of its own interface and of every inherited interface, and an overload of an inherited operation gets its own C name. */
int main(void) {
    static const zoo_dog_table dogTable = {
        {POLYGLUE_ABI_VERSION, sizeof(zoo_dog_table)},
        {{POLYGLUE_ABI_VERSION, sizeof(zoo_animal_table)}, {{POLYGLUE_ABI_VERSION, sizeof(zoo_resident_table)}, dog_name}, four_legs},
        bark,
        formal_name,
    };
    static const zoo_animal_table catTable = {{POLYGLUE_ABI_VERSION, sizeof(zoo_animal_table)}, {{POLYGLUE_ABI_VERSION, sizeof(zoo_resident_table)}, cat_name}, four_legs};
    polyglue_token context = POLYGLUE_TOKEN_INIT;
    polyglue_token dog = POLYGLUE_TOKEN_INIT;
    polyglue_token cat = POLYGLUE_TOKEN_INIT;
    polyglue_token value = POLYGLUE_TOKEN_INIT;
    int destroyed = 0;
    int32_t legs = 0;
    CHECK(polyglue_context_open(NULL, &context, NULL) == POLYGLUE_OK);
    CHECK(zoo_dog_bind(context, &dogTable, &destroyed, destroy, &dog) == POLYGLUE_OK);
    CHECK(zoo_animal_bind(context, &catTable, &destroyed, destroy, &cat) == POLYGLUE_OK);

    CHECK(zoo_resident_name(dog, &value, NULL) == POLYGLUE_OK);
    check_text(&value, "Rex");
    CHECK(zoo_animal_legs(dog, &legs, NULL) == POLYGLUE_OK && legs == 4);
    CHECK(zoo_dog_bark(dog, 2, &value, NULL) == POLYGLUE_OK);
    check_text(&value, "woof woof");
    CHECK(zoo_dog_name_bool(dog, 1, &value, NULL) == POLYGLUE_OK);
    check_text(&value, "Sir Rex");

    CHECK(zoo_resident_name(cat, &value, NULL) == POLYGLUE_OK);
    check_text(&value, "Tom");
    CHECK(zoo_dog_bark(cat, 1, &value, NULL) == POLYGLUE_INCOMPATIBLE_CONTRACT && polyglue_value_is_empty(value));
    CHECK(polyglue_provider_supports(cat, zoo_dog_contract(), sizeof(zoo_dog_table), NULL) == POLYGLUE_INCOMPATIBLE_CONTRACT);
    CHECK(polyglue_provider_supports(dog, zoo_resident_contract(), sizeof(zoo_resident_table), NULL) == POLYGLUE_OK);
    CHECK(zoo_dog_bind(context, NULL, &destroyed, destroy, &value) == POLYGLUE_INVALID_DESCRIPTOR);

    CHECK(polyglue_provider_release(dog, NULL) == POLYGLUE_OK && polyglue_provider_release(cat, NULL) == POLYGLUE_OK && destroyed == 2);
    CHECK(polyglue_context_close(context, NULL) == POLYGLUE_OK && polyglue_context_release(context, NULL) == POLYGLUE_OK);
    puts("C inheritance passed");
    return 0;
}
