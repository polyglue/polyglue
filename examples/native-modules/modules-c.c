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

static pg_status PG_CALL find(void* cookie, uint64_t id, polyglue_submit_pg_repository_call_users_find submit, void* result_cookie) {
    (void)cookie;
    const dom_value_user user = {id, {(const uint8_t*)name, sizeof(name) - 1}, 1};
    return submit(result_cookie, user);
}

static pg_status PG_CALL save(void* cookie, pg_repository_value_account account, dom_enum_role* result) {
    (void)cookie;
    *result = account.owner.active ? DOM_ENUM_ROLE_ADMIN : DOM_ENUM_ROLE_MEMBER;
    return PG_OK;
}

static pg_status PG_CALL clock_now(void* cookie, int64_t* result) {
    (void)cookie;
    *result = 1700000000;
    return PG_OK;
}

static pg_status PG_CALL clock(void* cookie, polyglue_submit_pg_repository_call_users_clock submit, void* result_cookie) {
    return submit(result_cookie, *(const pg_token*)cookie);
}

static pg_token stream_scope = {0};

// A stream of the domain module's records ends at once, so the caller receives a source whose stream is complete.
static pg_status PG_CALL updates(void* cookie, polyglue_submit_pg_repository_call_users_updates submit, void* result_cookie) {
    pg_token producer = {0};
    pg_token source = {0};
    (void)cookie;
    CHECK(pg_stream_create(stream_scope, PG_STREAM_DEFAULT_CAPACITY, &producer, &source) == PG_OK);
    CHECK(pg_stream_end(producer, PG_OK) == PG_OK && pg_stream_release(producer) == PG_OK);
    return submit(result_cookie, source);
}

static void PG_CALL destroy(void* cookie) {
    (void)cookie;
}

// A C caller of the repository module uses the domain module's separately generated types and interface.
int main(void) {
    static const pg_repository_interface_users_table users_table = {{PG_ABI_VERSION, sizeof(pg_repository_interface_users_table)}, find, save, clock, updates};
    static const dom_interface_clock_table clock_table = {{PG_ABI_VERSION, sizeof(dom_interface_clock_table)}, clock_now};
    pg_token context = {0};
    pg_token clock_owner = {0};
    pg_token users = {0};
    CHECK(pg_context_open(&context) == PG_OK);
    stream_scope = context;
    CHECK(dom_interface_clock_bind(context, &clock_table, NULL, destroy, &clock_owner) == PG_OK);
    CHECK(pg_repository_interface_users_bind(context, &users_table, &clock_owner, destroy, &users) == PG_OK);

    polyglue_owned_dom_value_user found = {0};
    CHECK(pg_repository_call_users_find(users, 7, &found) == PG_OK && found.id == 7 && found.active == 1);
    polyglue_owned_dom_value_user_clear(&found);

    const pg_repository_value_account account = {{9, {(const uint8_t*)name, 3}, 0}, DOM_ENUM_ROLE_ADMIN};
    dom_enum_role role = 0;
    CHECK(pg_repository_call_users_save(users, account, &role) == PG_OK && role == DOM_ENUM_ROLE_MEMBER);

    pg_token returned = {0};
    int64_t now = 0;
    CHECK(pg_repository_call_users_clock(users, &returned) == PG_OK);
    CHECK(dom_call_clock_now(returned, &now) == PG_OK && now == 1700000000);
    pg_provider_clear(&returned);

    pg_token stream = {0};
    pg_token subscription = {0};
    pg_repository_stream_dom_value_user_event event;
    CHECK(pg_repository_call_users_updates(users, &stream) == PG_OK && pg_stream_subscribe(stream, &subscription) == PG_OK);
    CHECK(pg_repository_stream_dom_value_user_take(subscription, &event) == PG_OK && event.kind == PG_STREAM_END && event.status == PG_OK);
    pg_repository_stream_dom_value_user_event_clear(&event);
    pg_stream_clear(&subscription);
    pg_stream_clear(&stream);

    CHECK(pg_provider_release(users) == PG_OK);
    CHECK(pg_provider_release(clock_owner) == PG_OK);
    CHECK(pg_context_close(context) == PG_OK);
    CHECK(pg_context_release(context) == PG_OK);
    puts("C modules passed");
    return 0;
}
