#include <app/repository/repository.h>
#include <polyglue/data.h>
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

static polyglue_status POLYGLUE_CALL find(void* cookie, uint64_t id, repository_users_find_submit submit, void* resultCookie, polyglue_error_details** details) {
    (void)details;

    (void)cookie;
    const dom_user user = {id, {(const uint8_t*)name, sizeof(name) - 1}, 1};
    return submit(resultCookie, user);
}

static polyglue_status POLYGLUE_CALL save(void* cookie, repository_account account, dom_role* result, polyglue_error_details** details) {
    (void)details;

    (void)cookie;
    *result = account.owner.active ? DOM_ROLE_ADMIN : DOM_ROLE_MEMBER;
    return POLYGLUE_OK;
}

static polyglue_status POLYGLUE_CALL visit(void* cookie, dom_tally_int32 score, dom_tally_int32* result, polyglue_error_details** details) {
    (void)details;

    (void)cookie;
    const dom_score counted = {score.value, score.visits + 1};
    *result = counted;
    return POLYGLUE_OK;
}

static polyglue_status POLYGLUE_CALL recount(void* cookie, repository_tally_account tally, repository_users_recount_submit submit, void* resultCookie, polyglue_error_details** details) {
    (void)details;

    (void)cookie;
    tally.visits += 1;
    return submit(resultCookie, tally);
}

static polyglue_status POLYGLUE_CALL latest(void* cookie, repository_tally_list_account history, repository_users_latest_submit submit, void* resultCookie, polyglue_error_details** details) {
    (void)details;

    (void)cookie;
    repository_tally_optional_account last = {{0}, history.visits};

    if (history.value.count > 0) {
        last.value.present = 1;
        last.value.value = history.value.items[history.value.count - 1];
    }

    return submit(resultCookie, last);
}

static polyglue_status POLYGLUE_CALL relay(void* cookie, repository_tally_clock tally, repository_users_relay_submit submit, void* resultCookie, polyglue_error_details** details) {
    (void)details;

    (void)cookie;
    tally.visits += 1;
    return submit(resultCookie, tally);
}

static polyglue_status POLYGLUE_CALL stamp(void* cookie, repository_tally_data_ref tally, repository_users_stamp_submit submit, void* resultCookie, polyglue_error_details** details) {
    (void)details;

    (void)cookie;
    tally.visits += 1;
    return submit(resultCookie, tally);
}

static polyglue_token stopwatchOwner = POLYGLUE_TOKEN_INIT;

static polyglue_status POLYGLUE_CALL stopwatch(void* cookie, repository_users_stopwatch_submit submit, void* resultCookie, polyglue_error_details** details) {
    (void)details;

    (void)cookie;
    return submit(resultCookie, stopwatchOwner);
}

static polyglue_status POLYGLUE_CALL stopwatch_elapsed(void* cookie, int64_t* result, polyglue_error_details** details) {
    (void)details;

    (void)cookie;
    *result = 3;
    return POLYGLUE_OK;
}

static polyglue_status POLYGLUE_CALL clock_now(void* cookie, int64_t* result, polyglue_error_details** details) {
    (void)details;

    (void)cookie;
    *result = 1700000000;
    return POLYGLUE_OK;
}

static polyglue_status POLYGLUE_CALL clock(void* cookie, repository_users_clock_submit submit, void* resultCookie, polyglue_error_details** details) {
    (void)details;

    return submit(resultCookie, *(const polyglue_token*)cookie);
}

static polyglue_token streamScope = POLYGLUE_TOKEN_INIT;

// A stream of the domain module's records ends at once, so the caller receives a source whose stream is complete.
static polyglue_status POLYGLUE_CALL updates(void* cookie, repository_users_updates_submit submit, void* resultCookie, polyglue_error_details** details) {
    (void)details;

    polyglue_token producer = POLYGLUE_TOKEN_INIT;
    polyglue_token source = POLYGLUE_TOKEN_INIT;
    (void)cookie;
    CHECK(polyglue_stream_create(streamScope, POLYGLUE_STREAM_DEFAULT_CAPACITY, &producer, &source, NULL) == POLYGLUE_OK);
    CHECK(polyglue_stream_end(producer, POLYGLUE_OK, NULL) == POLYGLUE_OK && polyglue_stream_release(producer, NULL) == POLYGLUE_OK);
    return submit(resultCookie, source);
}

static void POLYGLUE_CALL destroy(void* cookie) {
    (void)cookie;
}

// A C caller of the repository module uses the domain module's separately generated types and interface.
int main(void) {
    static const repository_users_table usersTable = {{POLYGLUE_ABI_VERSION, sizeof(repository_users_table)}, find, save, clock, updates, visit, recount, latest, relay, stamp, stopwatch};
    static const dom_clock_table clockTable = {{POLYGLUE_ABI_VERSION, sizeof(dom_clock_table)}, clock_now};
    polyglue_token context = POLYGLUE_TOKEN_INIT;
    polyglue_token clockOwner = POLYGLUE_TOKEN_INIT;
    polyglue_token users = POLYGLUE_TOKEN_INIT;
    CHECK(polyglue_context_open(NULL, &context, NULL) == POLYGLUE_OK);
    streamScope = context;
    CHECK(dom_clock_bind(context, &clockTable, NULL, destroy, &clockOwner) == POLYGLUE_OK);
    // The stopwatch table starts with the table of its base, the domain module's clock.
    static const repository_stopwatch_table stopwatchTable = {{POLYGLUE_ABI_VERSION, sizeof(repository_stopwatch_table)}, {{POLYGLUE_ABI_VERSION, sizeof(dom_clock_table)}, clock_now}, stopwatch_elapsed};
    CHECK(repository_stopwatch_bind(context, &stopwatchTable, NULL, destroy, &stopwatchOwner) == POLYGLUE_OK);
    CHECK(repository_users_bind(context, &usersTable, &clockOwner, destroy, &users) == POLYGLUE_OK);

    dom_user_owned found = {0};
    CHECK(repository_users_find(users, 7, &found, NULL) == POLYGLUE_OK && found.id == 7 && found.active == 1);
    dom_user_owned_clear(&found);

    const repository_account account = {{9, {(const uint8_t*)name, 3}, 0}, DOM_ROLE_ADMIN};
    dom_role role = 0;
    CHECK(repository_users_save(users, account, &role, NULL) == POLYGLUE_OK && role == DOM_ROLE_MEMBER);

    const dom_score score = {80, 2};
    dom_tally_int32 counted = {0, 0};
    CHECK(repository_users_visit(users, score, &counted, NULL) == POLYGLUE_OK && counted.value == 80 && counted.visits == 3);

    const repository_tally_account tally = {account, 4};
    repository_tally_account_owned recounted = {0};
    CHECK(repository_users_recount(users, tally, &recounted, NULL) == POLYGLUE_OK && recounted.visits == 5 && recounted.value.owner.id == 9 && recounted.value.role == DOM_ROLE_ADMIN);
    repository_tally_account_owned_clear(&recounted);

    const repository_account history[] = {account, {account.owner, DOM_ROLE_MEMBER}};
    const repository_tally_list_account listed = {{history, 2}, 3};
    repository_tally_optional_account_owned last = {0};
    CHECK(repository_users_latest(users, listed, &last, NULL) == POLYGLUE_OK && last.visits == 3 && last.value.present == 1 && last.value.value.role == DOM_ROLE_MEMBER);
    repository_tally_optional_account_owned_clear(&last);

    polyglue_token returned = POLYGLUE_TOKEN_INIT;
    int64_t now = 0;
    CHECK(repository_users_clock(users, &returned, NULL) == POLYGLUE_OK);
    CHECK(dom_clock_now(returned, &now, NULL) == POLYGLUE_OK && now == 1700000000);
    polyglue_provider_clear(&returned);

    // An instance over an interface reference borrows the clock in and returns an owned reference.
    repository_tally_clock_owned relayed = {0};
    CHECK(repository_users_relay(users, (repository_tally_clock){clockOwner, 1}, &relayed, NULL) == POLYGLUE_OK && relayed.visits == 2);
    CHECK(dom_clock_now(relayed.value, &now, NULL) == POLYGLUE_OK && now == 1700000000);
    repository_tally_clock_owned_clear(&relayed);

    // An instance over a DataRef borrows the buffer in and returns an owned reference to the same bytes.
    polyglue_token data = POLYGLUE_TOKEN_INIT;
    uint64_t size = 0;
    CHECK(polyglue_data_copy(context, (polyglue_bytes_view){(const uint8_t*)name, 3}, &data, NULL) == POLYGLUE_OK);
    repository_tally_data_ref_owned stamped = {0};
    CHECK(repository_users_stamp(users, (repository_tally_data_ref){data, 1}, &stamped, NULL) == POLYGLUE_OK && stamped.visits == 2);
    CHECK(polyglue_data_size(stamped.value, &size, NULL) == POLYGLUE_OK && size == 3);
    repository_tally_data_ref_owned_clear(&stamped);
    polyglue_data_clear(&data);

    // A stopwatch of the repository module answers as the domain module's clock through its base view.
    polyglue_token watch = POLYGLUE_TOKEN_INIT;
    int64_t elapsed = 0;
    CHECK(repository_users_stopwatch(users, &watch, NULL) == POLYGLUE_OK);
    CHECK(dom_clock_now(watch, &now, NULL) == POLYGLUE_OK && now == 1700000000);
    CHECK(repository_stopwatch_elapsed(watch, &elapsed, NULL) == POLYGLUE_OK && elapsed == 3);
    polyglue_provider_clear(&watch);

    polyglue_token stream = POLYGLUE_TOKEN_INIT;
    polyglue_token subscription = POLYGLUE_TOKEN_INIT;
    repository_stream_dom_user_event event;
    CHECK(repository_users_updates(users, &stream, NULL) == POLYGLUE_OK && polyglue_stream_subscribe(stream, &subscription, NULL) == POLYGLUE_OK);
    CHECK(repository_stream_dom_user_take(subscription, &event) == POLYGLUE_OK && event.kind == POLYGLUE_STREAM_END && event.status == POLYGLUE_OK);
    repository_stream_dom_user_event_clear(&event);
    polyglue_stream_clear(&subscription);
    polyglue_stream_clear(&stream);

    CHECK(polyglue_provider_release(users, NULL) == POLYGLUE_OK);
    CHECK(polyglue_provider_release(clockOwner, NULL) == POLYGLUE_OK);
    CHECK(polyglue_provider_release(stopwatchOwner, NULL) == POLYGLUE_OK);
    CHECK(polyglue_context_close(context, NULL) == POLYGLUE_OK);
    CHECK(polyglue_context_release(context, NULL) == POLYGLUE_OK);
    puts("C modules passed");
    return 0;
}
