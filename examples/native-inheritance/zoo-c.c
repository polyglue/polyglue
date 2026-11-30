#include "polyglue-native.h"

#include <polyglue/value.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(condition)                                                            \
    do {                                                                            \
        if (!(condition)) {                                                         \
            fprintf(stderr, "Check failed at line %d: %s\n", __LINE__, #condition); \
            abort();                                                                \
        }                                                                           \
    } while (0)

static pg_status PG_CALL text(const char *value, polyglue_submit_pg_zoo_call_named_name submit, void *result_cookie) {
    const pg_bytes_view view = {(const uint8_t *)value, strlen(value)};
    return submit(result_cookie, view);
}

static pg_status PG_CALL dog_name(void *cookie, polyglue_submit_pg_zoo_call_named_name submit, void *result_cookie) {
    (void)cookie;
    return text("Rex", submit, result_cookie);
}

static pg_status PG_CALL cat_name(void *cookie, polyglue_submit_pg_zoo_call_named_name submit, void *result_cookie) {
    (void)cookie;
    return text("Tom", submit, result_cookie);
}

static pg_status PG_CALL four_legs(void *cookie, int32_t *result) {
    (void)cookie;
    *result = 4;
    return PG_OK;
}

static pg_status PG_CALL bark(void *cookie, int32_t times, polyglue_submit_pg_zoo_call_dog_bark submit, void *result_cookie) {
    (void)cookie;
    const char *value = times == 2 ? "woof woof" : "woof";
    const pg_bytes_view view = {(const uint8_t *)value, strlen(value)};
    return submit(result_cookie, view);
}

static void PG_CALL destroy(void *cookie) {
    ++*(int *)cookie;
}

static pg_status PG_CALL compare(void *cookie, pg_bytes_view view) {
    const char *expected = cookie;
    return view.size == strlen(expected) && memcmp(view.data, expected, view.size) == 0 ? PG_OK : PG_PROVIDER_FAILED;
}

static void check_text(pg_token *value, const char *expected) {
    CHECK(pg_value_read(*value, PG_VALUE_UTF8, compare, (void *)expected) == PG_OK);
    pg_value_clear(value);
}

/* A derived C table embeds its base table, so one provider answers calls of its own interface and of every inherited interface. */
int main(void) {
    static const pg_zoo_interface_dog_table dog_table = {
        {PG_ABI_VERSION, sizeof(pg_zoo_interface_dog_table)},
        {{PG_ABI_VERSION, sizeof(pg_zoo_interface_animal_table)}, {{PG_ABI_VERSION, sizeof(pg_zoo_interface_named_table)}, dog_name}, four_legs},
        bark,
    };
    static const pg_zoo_interface_animal_table cat_table = {{PG_ABI_VERSION, sizeof(pg_zoo_interface_animal_table)}, {{PG_ABI_VERSION, sizeof(pg_zoo_interface_named_table)}, cat_name}, four_legs};
    pg_token context = {{0, 0}, 0, 0};
    pg_token dog = {{0, 0}, 0, 0};
    pg_token cat = {{0, 0}, 0, 0};
    pg_token value = {{0, 0}, 0, 0};
    int destroyed = 0;
    int32_t legs = 0;
    CHECK(pg_context_open(&context) == PG_OK);
    CHECK(pg_zoo_interface_dog_bind(context, &dog_table, &destroyed, destroy, &dog) == PG_OK);
    CHECK(pg_zoo_interface_animal_bind(context, &cat_table, &destroyed, destroy, &cat) == PG_OK);

    CHECK(pg_zoo_call_named_name(dog, &value) == PG_OK);
    check_text(&value, "Rex");
    CHECK(pg_zoo_call_animal_legs(dog, &legs) == PG_OK && legs == 4);
    CHECK(pg_zoo_call_dog_bark(dog, 2, &value) == PG_OK);
    check_text(&value, "woof woof");

    CHECK(pg_zoo_call_named_name(cat, &value) == PG_OK);
    check_text(&value, "Tom");
    CHECK(pg_zoo_call_dog_bark(cat, 1, &value) == PG_INCOMPATIBLE_CONTRACT && pg_value_is_empty(value));
    CHECK(pg_provider_supports(cat, pg_zoo_interface_dog_contract(), sizeof(pg_zoo_interface_dog_table)) == PG_INCOMPATIBLE_CONTRACT);
    CHECK(pg_provider_supports(dog, pg_zoo_interface_named_contract(), sizeof(pg_zoo_interface_named_table)) == PG_OK);
    CHECK(pg_zoo_interface_dog_bind(context, NULL, &destroyed, destroy, &value) == PG_INVALID_DESCRIPTOR);

    CHECK(pg_provider_release(dog) == PG_OK && pg_provider_release(cat) == PG_OK && destroyed == 2);
    CHECK(pg_context_close(context) == PG_OK && pg_context_release(context) == PG_OK);
    puts("C inheritance passed");
    return 0;
}
