#include <app/repository/repository.h>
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

static const char name[] = "Ana";

static polyglue_status POLYGLUE_CALL find(void* cookie, uint64_t id, polyglue_submit_polyglue_repository_call_users_find submit, void* resultCookie, polyglue_error_details** details) {
    (void)details;

    (void)cookie;
    const dom_value_user user = {id, {(const uint8_t*)name, sizeof(name) - 1}, 1};
    return submit(resultCookie, user);
}

static polyglue_status POLYGLUE_CALL save(void* cookie, polyglue_repository_value_account account, dom_enum_role* result, polyglue_error_details** details) {
    (void)details;

    (void)cookie;
    *result = account.owner.active ? DOM_ENUM_ROLE_ADMIN : DOM_ENUM_ROLE_MEMBER;
    return POLYGLUE_OK;
}

static polyglue_status POLYGLUE_CALL clock_now(void* cookie, int64_t* result, polyglue_error_details** details) {
    (void)details;

    (void)cookie;
    *result = 1700000000;
    return POLYGLUE_OK;
}

static polyglue_status POLYGLUE_CALL clock(void* cookie, polyglue_submit_polyglue_repository_call_users_clock submit, void* resultCookie, polyglue_error_details** details) {
    (void)details;

    return submit(resultCookie, *(const polyglue_token*)cookie);
}

static polyglue_token streamScope = {0};

// A stream of the domain module's records ends at once, so the caller receives a source whose stream is complete.
static polyglue_status POLYGLUE_CALL updates(void* cookie, polyglue_submit_polyglue_repository_call_users_updates submit, void* resultCookie, polyglue_error_details** details) {
    (void)details;

    polyglue_token producer = {0};
    polyglue_token source = {0};
    (void)cookie;
    CHECK(polyglue_stream_create(streamScope, POLYGLUE_STREAM_DEFAULT_CAPACITY, &producer, &source) == POLYGLUE_OK);
    CHECK(polyglue_stream_end(producer, POLYGLUE_OK) == POLYGLUE_OK && polyglue_stream_release(producer) == POLYGLUE_OK);
    return submit(resultCookie, source);
}

static void POLYGLUE_CALL destroy(void* cookie) {
    (void)cookie;
}

// A C caller of the repository module uses the domain module's separately generated types and interface.
int main(void) {
    static const polyglue_repository_interface_users_table usersTable = {{POLYGLUE_ABI_VERSION, sizeof(polyglue_repository_interface_users_table)}, find, save, clock, updates};
    static const dom_interface_clock_table clockTable = {{POLYGLUE_ABI_VERSION, sizeof(dom_interface_clock_table)}, clock_now};
    polyglue_token context = {0};
    polyglue_token clockOwner = {0};
    polyglue_token users = {0};
    CHECK(polyglue_context_open(NULL, &context) == POLYGLUE_OK);
    streamScope = context;
    CHECK(dom_interface_clock_bind(context, &clockTable, NULL, destroy, &clockOwner) == POLYGLUE_OK);
    CHECK(polyglue_repository_interface_users_bind(context, &usersTable, &clockOwner, destroy, &users) == POLYGLUE_OK);

    polyglue_owned_dom_value_user found = {0};
    CHECK(polyglue_repository_call_users_find(users, 7, &found, NULL) == POLYGLUE_OK && found.id == 7 && found.active == 1);
    polyglue_owned_dom_value_user_clear(&found);

    const polyglue_repository_value_account account = {{9, {(const uint8_t*)name, 3}, 0}, DOM_ENUM_ROLE_ADMIN};
    dom_enum_role role = 0;
    CHECK(polyglue_repository_call_users_save(users, account, &role, NULL) == POLYGLUE_OK && role == DOM_ENUM_ROLE_MEMBER);

    polyglue_token returned = {0};
    int64_t now = 0;
    CHECK(polyglue_repository_call_users_clock(users, &returned, NULL) == POLYGLUE_OK);
    CHECK(dom_call_clock_now(returned, &now, NULL) == POLYGLUE_OK && now == 1700000000);
    polyglue_provider_clear(&returned);

    polyglue_token stream = {0};
    polyglue_token subscription = {0};
    polyglue_repository_stream_dom_value_user_event event;
    CHECK(polyglue_repository_call_users_updates(users, &stream, NULL) == POLYGLUE_OK && polyglue_stream_subscribe(stream, &subscription) == POLYGLUE_OK);
    CHECK(polyglue_repository_stream_dom_value_user_take(subscription, &event) == POLYGLUE_OK && event.kind == POLYGLUE_STREAM_END && event.status == POLYGLUE_OK);
    polyglue_repository_stream_dom_value_user_event_clear(&event);
    polyglue_stream_clear(&subscription);
    polyglue_stream_clear(&stream);

    CHECK(polyglue_provider_release(users) == POLYGLUE_OK);
    CHECK(polyglue_provider_release(clockOwner) == POLYGLUE_OK);
    CHECK(polyglue_context_close(context) == POLYGLUE_OK);
    CHECK(polyglue_context_release(context) == POLYGLUE_OK);
    puts("C modules passed");
    return 0;
}
