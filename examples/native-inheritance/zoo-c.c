#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <zoo/animal.h>
#include <zoo/dog.h>
#include <zoo/keeper.h>
#include <zoo/resident.h>

#define CHECK(condition)                                                            \
    do {                                                                            \
        if (!(condition)) {                                                         \
            fprintf(stderr, "Check failed at line %d: %s\n", __LINE__, #condition); \
            abort();                                                                \
        }                                                                           \
    } while (0)

static polyglue_status submit_text(const char* text, polyglue_reply* reply, polyglue_error_details** details) {
    const polyglue_bytes_view view = polyglue_text(text);
    return polyglue_submit(reply, &view, sizeof(view), details);
}

static polyglue_status dog_name(void* cookie, polyglue_reply* reply, polyglue_error_details** details) {
    (void)cookie;
    return submit_text("Rex", reply, details);
}

static polyglue_status cat_name(void* cookie, polyglue_reply* reply, polyglue_error_details** details) {
    (void)cookie;
    return submit_text("Tom", reply, details);
}

static polyglue_status four_legs(void* cookie, polyglue_reply* reply, polyglue_error_details** details) {
    (void)cookie;
    const int32_t legs = 4;
    return polyglue_submit(reply, &legs, sizeof(legs), details);
}

static polyglue_status bark(void* cookie, int32_t times, polyglue_reply* reply, polyglue_error_details** details) {
    (void)cookie;
    return submit_text(times == 2 ? "woof woof" : "woof", reply, details);
}

static polyglue_status formal_name(void* cookie, uint8_t formal, polyglue_reply* reply, polyglue_error_details** details) {
    (void)cookie;
    return submit_text(formal ? "Sir Rex" : "Rex", reply, details);
}

/* The keeper calls the operations that an animal inherits and declares. */
static polyglue_status describe(void* cookie, polyglue_token animal, polyglue_reply* reply, polyglue_error_details** details) {
    (void)cookie;
    int32_t legs = 0;
    polyglue_bytes_view name;
    polyglue_token owner = POLYGLUE_TOKEN_INIT;
    CHECK(zoo_animal_legs(animal, &legs, NULL) == POLYGLUE_OK && legs == 4);
    CHECK(zoo_resident_name(animal, &name, &owner, NULL) == POLYGLUE_OK);
    const polyglue_status status = polyglue_submit(reply, &name, sizeof(name), details);
    polyglue_value_clear(&owner);
    return status;
}

static polyglue_status adopt(void* cookie, polyglue_token animal, polyglue_reply* reply, polyglue_error_details** details) {
    (void)cookie;
    return polyglue_submit(reply, &animal, sizeof(animal), details);
}

static void destroy(void* cookie) {
    ++*(int*)cookie;
}

static void check_text(polyglue_bytes_view view, polyglue_token* owner, const char* expected) {
    CHECK(view.size == strlen(expected) && memcmp(view.data, expected, (size_t)view.size) == 0);
    polyglue_value_clear(owner);
}

/* An animal argument takes every derived implementation, and a result of the base type still answers the derived calls. */
static void check_keeper(polyglue_token dog, polyglue_token cat) {
    static const zoo_keeper_table table = {describe, adopt};
    polyglue_token keeper = POLYGLUE_TOKEN_INIT;
    polyglue_token adopted = POLYGLUE_TOKEN_INIT;
    polyglue_token owner = POLYGLUE_TOKEN_INIT;
    polyglue_bytes_view text;
    CHECK(zoo_keeper_implement(&table, NULL, NULL, NULL, &keeper, NULL) == POLYGLUE_OK);

    CHECK(zoo_keeper_describe(keeper, dog, &text, &owner, NULL) == POLYGLUE_OK);
    check_text(text, &owner, "Rex");
    CHECK(zoo_keeper_describe(keeper, cat, &text, &owner, NULL) == POLYGLUE_OK);
    check_text(text, &owner, "Tom");

    CHECK(zoo_keeper_adopt(keeper, dog, &adopted, NULL) == POLYGLUE_OK);
    CHECK(zoo_dog_bark(adopted, 1, &text, &owner, NULL) == POLYGLUE_OK);
    check_text(text, &owner, "woof");
    CHECK(polyglue_provider_release(adopted, NULL) == POLYGLUE_OK && polyglue_provider_release(keeper, NULL) == POLYGLUE_OK);
}

/* A derived C table starts with the functions of its base, so one implementation answers calls of its own interface and of every inherited interface, and an overload of an inherited operation gets its own C name. */
int main(void) {
    static const zoo_dog_table dogTable = {dog_name, four_legs, bark, formal_name};
    static const zoo_animal_table catTable = {cat_name, four_legs};
    polyglue_token dog = POLYGLUE_TOKEN_INIT;
    polyglue_token cat = POLYGLUE_TOKEN_INIT;
    polyglue_token rejected = POLYGLUE_TOKEN_INIT;
    polyglue_token owner = POLYGLUE_TOKEN_INIT;
    polyglue_bytes_view text;
    int destroyed = 0;
    int32_t legs = 0;
    CHECK(zoo_dog_implement(&dogTable, &destroyed, destroy, NULL, &dog, NULL) == POLYGLUE_OK);
    CHECK(zoo_animal_implement(&catTable, &destroyed, destroy, NULL, &cat, NULL) == POLYGLUE_OK);

    CHECK(zoo_resident_name(dog, &text, &owner, NULL) == POLYGLUE_OK);
    check_text(text, &owner, "Rex");
    CHECK(zoo_animal_legs(dog, &legs, NULL) == POLYGLUE_OK && legs == 4);
    CHECK(zoo_dog_bark(dog, 2, &text, &owner, NULL) == POLYGLUE_OK);
    check_text(text, &owner, "woof woof");
    CHECK(zoo_dog_name_bool(dog, 1, &text, &owner, NULL) == POLYGLUE_OK);
    check_text(text, &owner, "Sir Rex");

    CHECK(zoo_resident_name(cat, &text, &owner, NULL) == POLYGLUE_OK);
    check_text(text, &owner, "Tom");
    CHECK(zoo_dog_bark(cat, 1, &text, &owner, NULL) == POLYGLUE_INCOMPATIBLE_CONTRACT && polyglue_value_is_empty(owner));
    CHECK(zoo_dog_implement(NULL, &destroyed, destroy, NULL, &rejected, NULL) == POLYGLUE_INVALID_ARGUMENT && polyglue_provider_is_empty(rejected));

    // The key of the derived interface tells whether a reference can be cast to it.
    const polyglue_service_key dogKey = zoo_dog_key();
    CHECK(polyglue_provider_supports(dog, dogKey.contract, dogKey.tableSize, NULL) == POLYGLUE_OK);
    CHECK(polyglue_provider_supports(cat, dogKey.contract, dogKey.tableSize, NULL) == POLYGLUE_INCOMPATIBLE_CONTRACT);

    check_keeper(dog, cat);
    CHECK(destroyed == 0);
    CHECK(polyglue_provider_release(dog, NULL) == POLYGLUE_OK && polyglue_provider_release(cat, NULL) == POLYGLUE_OK && destroyed == 2);
    puts("C inheritance passed");
    return 0;
}
