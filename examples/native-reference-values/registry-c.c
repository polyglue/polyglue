#include <polyglue/value.h>
#include <registry/failure.h>
#include <registry/greeter.h>
#include <registry/registry.h>
#include <registry/slot.h>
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

typedef struct greeter_directory {
    polyglue_token greeter;
} greeter_directory;

static int is_known(polyglue_bytes_view name) {
    return name.size == 5 && memcmp(name.data, "hello", 5) == 0;
}

static polyglue_status greet(void* cookie, polyglue_bytes_view name, polyglue_reply* reply, polyglue_error_details** details) {
    (void)cookie;
    return polyglue_submit(reply, &name, sizeof(name), details);
}

static void destroy_greeter(void* cookie) {
    ++*(int*)cookie;
}

static polyglue_status find(void* cookie, polyglue_bytes_view name, polyglue_reply* reply, polyglue_error_details** details) {
    const greeter_directory* directory = cookie;
    const polyglue_token* found = is_known(name) ? &directory->greeter : NULL;
    return polyglue_submit(reply, &found, sizeof(found), details);
}

static polyglue_status load(void* cookie, polyglue_bytes_view name, polyglue_reply* reply, polyglue_error_details** details) {
    static const registry_failure missing = REGISTRY_FAILURE_MISSING;
    const greeter_directory* directory = cookie;
    const polyglue_result loaded = is_known(name) ? (polyglue_result){0, &directory->greeter} : (polyglue_result){1, &missing};
    return polyglue_submit(reply, &loaded, sizeof(loaded), details);
}

static polyglue_status keep(void* cookie, const polyglue_token* greeter, polyglue_reply* reply, polyglue_error_details** details) {
    (void)cookie;
    const uint8_t present = greeter != NULL;
    return polyglue_submit(reply, &present, sizeof(present), details);
}

static polyglue_status echo(void* cookie, registry_slot slot, polyglue_reply* reply, polyglue_error_details** details) {
    (void)cookie;
    return polyglue_submit(reply, &slot, sizeof(slot), details);
}

static polyglue_status all(void* cookie, polyglue_reply* reply, polyglue_error_details** details) {
    const greeter_directory* directory = cookie;
    const polyglue_token greeters[] = {directory->greeter, directory->greeter};
    const polyglue_list list = {greeters, 2};
    return polyglue_submit(reply, &list, sizeof(list), details);
}

static polyglue_status count(void* cookie, polyglue_list greeters, polyglue_reply* reply, polyglue_error_details** details) {
    (void)cookie;
    const int32_t total = (int32_t)greeters.count;
    return polyglue_submit(reply, &total, sizeof(total), details);
}

static polyglue_status wrap(void* cookie, const registry_slot* slot, polyglue_reply* reply, polyglue_error_details** details) {
    (void)cookie;
    return polyglue_submit(reply, &slot, sizeof(slot), details);
}

static void check_greeter(polyglue_token greeter) {
    polyglue_token owner = POLYGLUE_TOKEN_INIT;
    polyglue_bytes_view greeting;
    CHECK(registry_greeter_greet(greeter, polyglue_text("hello"), &greeting, &owner, NULL) == POLYGLUE_OK);
    CHECK(greeting.size == 5 && memcmp(greeting.data, "hello", 5) == 0);
    polyglue_value_clear(&owner);
}

/* Optional values, results, lists and records lend their references, which belong to the owner of the result. */
int main(void) {
    static const registry_greeter_table greeterTable = {greet};
    static const registry_table registryTable = {find, load, keep, echo, all, count, wrap};
    const polyglue_bytes_view hello = polyglue_text("hello");
    const polyglue_bytes_view other = polyglue_text("other");
    greeter_directory directory = {POLYGLUE_TOKEN_INIT};
    polyglue_token registry = POLYGLUE_TOKEN_INIT;
    polyglue_token owner = POLYGLUE_TOKEN_INIT;
    int greetersDestroyed = 0;
    CHECK(registry_greeter_implement(&greeterTable, &greetersDestroyed, destroy_greeter, NULL, &directory.greeter, NULL) == POLYGLUE_OK);
    CHECK(registry_implement(&registryTable, &directory, NULL, NULL, &registry, NULL) == POLYGLUE_OK);

    const polyglue_token* found = NULL;
    CHECK(registry_find(registry, hello, &found, &owner, NULL) == POLYGLUE_OK && found != NULL);
    check_greeter(*found);
    polyglue_value_clear(&owner);
    CHECK(registry_find(registry, other, &found, &owner, NULL) == POLYGLUE_OK && found == NULL);
    polyglue_value_clear(&owner);

    polyglue_result loaded;
    CHECK(registry_load(registry, other, &loaded, &owner, NULL) == POLYGLUE_OK && loaded.failed);
    CHECK(*(const registry_failure*)loaded.value == REGISTRY_FAILURE_MISSING);
    polyglue_value_clear(&owner);
    CHECK(registry_load(registry, hello, &loaded, &owner, NULL) == POLYGLUE_OK && !loaded.failed);
    check_greeter(*(const polyglue_token*)loaded.value);
    polyglue_value_clear(&owner);

    uint8_t kept = 0;
    CHECK(registry_keep(registry, &directory.greeter, &kept, NULL) == POLYGLUE_OK && kept == 1);
    CHECK(registry_keep(registry, NULL, &kept, NULL) == POLYGLUE_OK && kept == 0);

    int32_t total = 0;
    const polyglue_token missing = POLYGLUE_TOKEN_INIT;
    const polyglue_list rejected = {&missing, 1};
    CHECK(registry_count(registry, rejected, &total, NULL) == POLYGLUE_INVALID_ARGUMENT);

    polyglue_list greeters;
    CHECK(registry_all(registry, &greeters, &owner, NULL) == POLYGLUE_OK && greeters.count == 2);
    CHECK(registry_count(registry, greeters, &total, NULL) == POLYGLUE_OK && total == 2);
    polyglue_value_clear(&owner);

    const registry_slot slot = {&directory.greeter, {&directory.greeter, 1}};
    registry_slot echoed;
    CHECK(registry_echo(registry, slot, &echoed, &owner, NULL) == POLYGLUE_OK && echoed.greeter != NULL && echoed.team.count == 1);
    check_greeter(*echoed.greeter);

    /* A reference that outlives its result is retained. */
    polyglue_token retained = POLYGLUE_TOKEN_INIT;
    CHECK(polyglue_provider_retain(*(const polyglue_token*)echoed.team.items, &retained, NULL) == POLYGLUE_OK);
    polyglue_value_clear(&owner);
    check_greeter(retained);
    CHECK(polyglue_provider_release(retained, NULL) == POLYGLUE_OK);

    const registry_slot* wrapped = NULL;
    CHECK(registry_wrap(registry, &slot, &wrapped, &owner, NULL) == POLYGLUE_OK && wrapped != NULL && wrapped->greeter != NULL);
    polyglue_value_clear(&owner);
    CHECK(registry_wrap(registry, NULL, &wrapped, &owner, NULL) == POLYGLUE_OK && wrapped == NULL);
    polyglue_value_clear(&owner);

    CHECK(polyglue_provider_release(registry, NULL) == POLYGLUE_OK && greetersDestroyed == 0);
    CHECK(polyglue_provider_release(directory.greeter, NULL) == POLYGLUE_OK && greetersDestroyed == 1);
    puts("C reference values passed");
    return 0;
}
