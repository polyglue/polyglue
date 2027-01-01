#include <domain/bell.h>
#include <domain/clock.h>
#include <domain/meter.h>
#include <domain/notice.h>
#include <domain/score.h>
#include <polyglue/data.h>
#include <polyglue/service.h>
#include <polyglue/stream.h>
#include <repository/catalog.h>
#include <repository/constants.h>
#include <repository/gauge.h>
#include <repository/stopwatch.h>
#include <repository/users.h>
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

typedef struct users_state {
    polyglue_token context;
    polyglue_token clock;
    polyglue_token stopwatch;
    polyglue_token producer;
} users_state;

static polyglue_status submit_int32(int32_t value, polyglue_reply* reply, polyglue_error_details** details) {
    return polyglue_submit(reply, &value, sizeof(value), details);
}

static polyglue_status submit_int64(int64_t value, polyglue_reply* reply, polyglue_error_details** details) {
    return polyglue_submit(reply, &value, sizeof(value), details);
}

static polyglue_status submit_token(polyglue_token value, polyglue_reply* reply, polyglue_error_details** details) {
    return polyglue_submit(reply, &value, sizeof(value), details);
}

static int same_text(polyglue_bytes_view view, const char* expected) {
    return view.size == strlen(expected) && memcmp(view.data, expected, (size_t)view.size) == 0;
}

static polyglue_status find(void* cookie, uint64_t id, polyglue_reply* reply, polyglue_error_details** details) {
    (void)cookie;
    const dom_user user = {id, polyglue_text("Ana"), 1};
    return polyglue_submit(reply, &user, sizeof(user), details);
}

static polyglue_status save(void* cookie, repository_account account, polyglue_reply* reply, polyglue_error_details** details) {
    (void)cookie;
    const dom_role role = account.owner.active ? DOM_ROLE_ADMIN : DOM_ROLE_MEMBER;
    return polyglue_submit(reply, &role, sizeof(role), details);
}

static polyglue_status clock_of_users(void* cookie, polyglue_reply* reply, polyglue_error_details** details) {
    const users_state* state = cookie;
    return submit_token(state->clock, reply, details);
}

/* The state keeps the producer, which gives the reader its users later. */
static polyglue_status updates(void* cookie, polyglue_reply* reply, polyglue_error_details** details) {
    users_state* state = cookie;
    polyglue_token source = POLYGLUE_TOKEN_INIT;
    CHECK(polyglue_stream_create(state->context, POLYGLUE_STREAM_DEFAULT_CAPACITY, &state->producer, &source, NULL) == POLYGLUE_OK);
    return submit_token(source, reply, details);
}

static polyglue_status visit(void* cookie, dom_tally_int32 score, polyglue_reply* reply, polyglue_error_details** details) {
    (void)cookie;
    const dom_score counted = {score.value, score.visits + 1};
    return polyglue_submit(reply, &counted, sizeof(counted), details);
}

static polyglue_status recount(void* cookie, repository_tally_account tally, polyglue_reply* reply, polyglue_error_details** details) {
    (void)cookie;
    ++tally.visits;
    return polyglue_submit(reply, &tally, sizeof(tally), details);
}

static polyglue_status latest(void* cookie, repository_tally_list_account history, polyglue_reply* reply, polyglue_error_details** details) {
    (void)cookie;
    const repository_account* accounts = history.value.items;
    const repository_tally_optional_account last = {history.value.count == 0 ? NULL : &accounts[history.value.count - 1], history.visits};
    return polyglue_submit(reply, &last, sizeof(last), details);
}

static polyglue_status relay(void* cookie, repository_tally_clock tally, polyglue_reply* reply, polyglue_error_details** details) {
    (void)cookie;
    ++tally.visits;
    return polyglue_submit(reply, &tally, sizeof(tally), details);
}

static polyglue_status stamp(void* cookie, repository_tally_data_ref tally, polyglue_reply* reply, polyglue_error_details** details) {
    (void)cookie;
    ++tally.visits;
    return polyglue_submit(reply, &tally, sizeof(tally), details);
}

static polyglue_status stopwatch_of_users(void* cookie, polyglue_reply* reply, polyglue_error_details** details) {
    const users_state* state = cookie;
    return submit_token(state->stopwatch, reply, details);
}

static polyglue_status now(void* cookie, polyglue_reply* reply, polyglue_error_details** details) {
    (void)cookie;
    return submit_int64(1700000000, reply, details);
}

static polyglue_status elapsed(void* cookie, polyglue_reply* reply, polyglue_error_details** details) {
    (void)cookie;
    return submit_int64(3, reply, details);
}

static polyglue_status sizes(void* cookie, polyglue_list values, polyglue_reply* reply, polyglue_error_details** details) {
    (void)cookie;
    return submit_int32((int32_t)values.count, reply, details);
}

static polyglue_status weigh(void* cookie, polyglue_map shipments, polyglue_reply* reply, polyglue_error_details** details) {
    (void)cookie;
    const dom_shipment* items = shipments.values;
    int32_t total = 0;

    for (uint64_t index = 0; index < shipments.count; ++index) {
        total += items[index].weight;
    }

    return submit_int32(total, reply, details);
}

static polyglue_status settle(void* cookie, polyglue_result refund, polyglue_reply* reply, polyglue_error_details** details) {
    (void)cookie;

    if (refund.failed) {
        return submit_int32(-1, reply, details);
    }

    const polyglue_list* refunds = refund.value;
    const dom_refund* first = refunds->items;
    return submit_int32(first->amount, reply, details);
}

static polyglue_status watch(void* cookie, polyglue_token weak, polyglue_reply* reply, polyglue_error_details** details) {
    (void)cookie;
    polyglue_token bell = POLYGLUE_TOKEN_INIT;
    uint32_t present = 0;
    int32_t rings = 0;
    CHECK(polyglue_weak_upgrade(weak, &bell, &present, NULL) == POLYGLUE_OK);

    if (present == 0) {
        return submit_int32(0, reply, details);
    }

    CHECK(dom_bell_ring(bell, &rings, NULL) == POLYGLUE_OK);
    polyglue_provider_clear(&bell);
    return submit_int32(rings, reply, details);
}

static polyglue_status notify(void* cookie, const polyglue_token* notice, polyglue_reply* reply, polyglue_error_details** details) {
    (void)cookie;
    int32_t answer = 0;

    if (notice != NULL) {
        CHECK(dom_notice_call(*notice, 5, &answer, NULL) == POLYGLUE_OK);
    }

    return submit_int32(answer, reply, details);
}

static polyglue_status label(void* cookie, polyglue_reply* reply, polyglue_error_details** details) {
    (void)cookie;
    static const dom_shade accents[] = {DOM_SHADE_LIGHT, DOM_SHADE_DARK};
    const repository_label result = {REPOSITORY_DEFAULT_SHADE, {accents, 2}, polyglue_text("none")};
    return polyglue_submit(reply, &result, sizeof(result), details);
}

static polyglue_status ring(void* cookie, polyglue_reply* reply, polyglue_error_details** details) {
    (void)cookie;
    return submit_int32(4, reply, details);
}

static polyglue_status twice(void* cookie, int32_t code, polyglue_reply* reply, polyglue_error_details** details) {
    (void)cookie;
    return submit_int32(code * 2, reply, details);
}

static polyglue_status readings(void* cookie, const dom_refund* first, polyglue_reply* reply, polyglue_error_details** details) {
    (void)cookie;
    const dom_refund refunds[] = {{first == NULL ? 1 : first->amount}, {2}};
    const polyglue_list result = {refunds, 2};
    return polyglue_submit(reply, &result, sizeof(result), details);
}

static polyglue_status totals(void* cookie, polyglue_map refunds, polyglue_reply* reply, polyglue_error_details** details) {
    (void)cookie;
    const polyglue_list amounts = {refunds.values, refunds.count};
    const polyglue_bytes_view message = polyglue_text("no refunds");
    const polyglue_result result = {refunds.count == 0, refunds.count == 0 ? (const void*)&message : &amounts};
    return polyglue_submit(reply, &result, sizeof(result), details);
}

static polyglue_status changes(void* cookie, polyglue_reply* reply, polyglue_error_details** details) {
    (void)cookie;
    (void)reply;
    return polyglue_fail(POLYGLUE_UNSUPPORTED_CAPABILITY, polyglue_text("The gauge reports no changes"), details);
}

static polyglue_status level(void* cookie, polyglue_reply* reply, polyglue_error_details** details) {
    (void)cookie;
    return submit_int32(9, reply, details);
}

static void check_records(polyglue_token users) {
    polyglue_token owner = POLYGLUE_TOKEN_INIT;
    dom_user found;
    CHECK(repository_users_find(users, 7, &found, &owner, NULL) == POLYGLUE_OK && found.id == 7 && same_text(found.name, "Ana") && found.active == 1);
    polyglue_value_clear(&owner);

    const repository_account account = {{9, polyglue_text("Ana"), 0}, DOM_ROLE_ADMIN};
    dom_role role = 0;
    CHECK(repository_users_save(users, account, &role, NULL) == POLYGLUE_OK && role == DOM_ROLE_MEMBER);

    dom_score counted;
    CHECK(repository_users_visit(users, (dom_score){80, 2}, &counted, NULL) == POLYGLUE_OK && counted.value == 80 && counted.visits == 3);

    repository_tally_account recounted;
    CHECK(repository_users_recount(users, (repository_tally_account){account, 4}, &recounted, &owner, NULL) == POLYGLUE_OK);
    CHECK(recounted.visits == 5 && recounted.value.owner.id == 9 && recounted.value.role == DOM_ROLE_ADMIN);
    polyglue_value_clear(&owner);

    const repository_account history[] = {account, {account.owner, DOM_ROLE_MEMBER}};
    repository_tally_optional_account last;
    CHECK(repository_users_latest(users, (repository_tally_list_account){{history, 2}, 3}, &last, &owner, NULL) == POLYGLUE_OK);
    CHECK(last.visits == 3 && last.value != NULL && last.value->role == DOM_ROLE_MEMBER);
    polyglue_value_clear(&owner);
    CHECK(repository_users_latest(users, (repository_tally_list_account){{NULL, 0}, 0}, &last, &owner, NULL) == POLYGLUE_OK && last.value == NULL);
    polyglue_value_clear(&owner);
}

static void check_references(polyglue_token users, const users_state* state) {
    int64_t time = 0;
    int64_t measured = 0;
    polyglue_token clock = POLYGLUE_TOKEN_INIT;
    CHECK(repository_users_clock(users, &clock, NULL) == POLYGLUE_OK);
    CHECK(dom_clock_now(clock, &time, NULL) == POLYGLUE_OK && time == 1700000000);
    polyglue_provider_clear(&clock);

    // An instance over an interface reference borrows the clock in, and its result owns the clock it returns.
    repository_tally_clock relayed;
    polyglue_token owner = POLYGLUE_TOKEN_INIT;
    CHECK(repository_users_relay(users, (repository_tally_clock){state->clock, 1}, &relayed, &owner, NULL) == POLYGLUE_OK && relayed.visits == 2);
    CHECK(dom_clock_now(relayed.value, &time, NULL) == POLYGLUE_OK && time == 1700000000);
    polyglue_value_clear(&owner);

    // An instance over a DataRef borrows the buffer in, and its result owns a reference to the same bytes.
    polyglue_token data = POLYGLUE_TOKEN_INIT;
    uint64_t size = 0;
    repository_tally_data_ref stamped;
    CHECK(polyglue_data_copy(state->context, polyglue_text("Ana"), &data, NULL) == POLYGLUE_OK);
    CHECK(repository_users_stamp(users, (repository_tally_data_ref){data, 1}, &stamped, &owner, NULL) == POLYGLUE_OK && stamped.visits == 2);
    polyglue_data_clear(&data);
    CHECK(polyglue_data_size(stamped.value, &size, NULL) == POLYGLUE_OK && size == 3);
    polyglue_value_clear(&owner);

    // A stopwatch of the repository module answers as the domain module's clock.
    polyglue_token stopwatch = POLYGLUE_TOKEN_INIT;
    CHECK(repository_users_stopwatch(users, &stopwatch, NULL) == POLYGLUE_OK);
    CHECK(dom_clock_now(stopwatch, &time, NULL) == POLYGLUE_OK && time == 1700000000);
    CHECK(repository_stopwatch_elapsed(stopwatch, &measured, NULL) == POLYGLUE_OK && measured == 3);
    polyglue_provider_clear(&stopwatch);
}

/* A stream of the domain module's records gives one user and ends. */
static void check_updates(polyglue_token users, users_state* state) {
    polyglue_token stream = POLYGLUE_TOKEN_INIT;
    polyglue_token subscription = POLYGLUE_TOKEN_INIT;
    polyglue_token owner = POLYGLUE_TOKEN_INIT;
    uint8_t present = 0;
    const dom_user updated = {8, polyglue_text("Bo"), 1};
    dom_user user;
    CHECK(repository_users_updates(users, &stream, NULL) == POLYGLUE_OK && polyglue_stream_subscribe(stream, &subscription, NULL) == POLYGLUE_OK);
    CHECK(polyglue_stream_request(subscription, 1, NULL) == POLYGLUE_OK);
    CHECK(polyglue_stream_offer(state->producer, &updated, sizeof(updated), NULL) == POLYGLUE_OK);
    CHECK(polyglue_stream_end(state->producer, POLYGLUE_OK, NULL) == POLYGLUE_OK);
    polyglue_stream_clear(&state->producer);
    CHECK(polyglue_stream_take(subscription, &present, &user, sizeof(user), &owner, NULL) == POLYGLUE_OK && present == 1);
    CHECK(user.id == 8 && same_text(user.name, "Bo") && user.active == 1);
    polyglue_value_clear(&owner);
    CHECK(polyglue_stream_take(subscription, &present, &user, sizeof(user), &owner, NULL) == POLYGLUE_OK && present == 0);
    CHECK(polyglue_value_is_empty(owner));
    polyglue_stream_clear(&subscription);
    polyglue_stream_clear(&stream);
}

/* Each domain type that the repository module names in one position alone crosses with its own values. */
static void check_catalog(void) {
    static const repository_catalog_table table = {sizes, weigh, settle, watch, notify, label};
    static const dom_bell_table bellTable = {ring};
    polyglue_token catalog = POLYGLUE_TOKEN_INIT;
    int32_t result = 0;
    CHECK(repository_catalog_implement(&table, NULL, NULL, NULL, &catalog, NULL) == POLYGLUE_OK);

    const dom_size both[] = {DOM_SIZE_SMALL, DOM_SIZE_LARGE};
    CHECK(repository_catalog_sizes(catalog, (polyglue_list){both, 2}, &result, NULL) == POLYGLUE_OK && result == 2);

    const polyglue_bytes_view keys[] = {polyglue_text("a"), polyglue_text("b")};
    const dom_shipment shipments[] = {{1}, {2}};
    CHECK(repository_catalog_weigh(catalog, (polyglue_map){keys, shipments, 2}, &result, NULL) == POLYGLUE_OK && result == 3);

    const dom_refund refund = {8};
    const polyglue_list refunds = {&refund, 1};
    CHECK(repository_catalog_settle(catalog, (polyglue_result){0, &refunds}, &result, NULL) == POLYGLUE_OK && result == 8);
    CHECK(repository_catalog_settle(catalog, (polyglue_result){1, &keys[0]}, &result, NULL) == POLYGLUE_OK && result == -1);

    polyglue_token bell = POLYGLUE_TOKEN_INIT;
    polyglue_token weak = POLYGLUE_TOKEN_INIT;
    CHECK(dom_bell_implement(&bellTable, NULL, NULL, NULL, &bell, NULL) == POLYGLUE_OK && polyglue_provider_weaken(bell, &weak, NULL) == POLYGLUE_OK);
    CHECK(repository_catalog_watch(catalog, weak, &result, NULL) == POLYGLUE_OK && result == 4);
    polyglue_provider_clear(&bell);
    CHECK(repository_catalog_watch(catalog, weak, &result, NULL) == POLYGLUE_OK && result == 0);
    polyglue_weak_clear(&weak);

    polyglue_token notice = POLYGLUE_TOKEN_INIT;
    CHECK(dom_notice_implement(twice, NULL, NULL, NULL, &notice, NULL) == POLYGLUE_OK);
    CHECK(repository_catalog_notify(catalog, &notice, &result, NULL) == POLYGLUE_OK && result == 10);
    CHECK(repository_catalog_notify(catalog, NULL, &result, NULL) == POLYGLUE_OK && result == 0);
    polyglue_provider_clear(&notice);

    repository_label text;
    polyglue_token owner = POLYGLUE_TOKEN_INIT;
    CHECK(repository_catalog_label(catalog, &text, &owner, NULL) == POLYGLUE_OK);
    CHECK(text.shade == DOM_SHADE_DARK && text.accents.count == 2 && *(const dom_shade*)text.accents.items == DOM_SHADE_LIGHT && same_text(text.text, "none"));
    polyglue_value_clear(&owner);
    CHECK(polyglue_provider_release(catalog, NULL) == POLYGLUE_OK);
}

/* The operations a derived interface inherits are called through the domain module. */
static void check_gauge(void) {
    static const repository_gauge_table table = {readings, totals, changes, level};
    polyglue_token gauge = POLYGLUE_TOKEN_INIT;
    polyglue_token owner = POLYGLUE_TOKEN_INIT;
    int32_t height = 0;
    CHECK(repository_gauge_implement(&table, NULL, NULL, NULL, &gauge, NULL) == POLYGLUE_OK);
    CHECK(repository_gauge_level(gauge, &height, NULL) == POLYGLUE_OK && height == 9);

    const dom_refund first = {5};
    polyglue_list refunds;
    CHECK(dom_meter_readings(gauge, &first, &refunds, &owner, NULL) == POLYGLUE_OK && refunds.count == 2);
    CHECK(((const dom_refund*)refunds.items)[0].amount == 5 && ((const dom_refund*)refunds.items)[1].amount == 2);
    polyglue_value_clear(&owner);
    CHECK(dom_meter_readings(gauge, NULL, &refunds, &owner, NULL) == POLYGLUE_OK && ((const dom_refund*)refunds.items)[0].amount == 1);
    polyglue_value_clear(&owner);

    const polyglue_bytes_view key = polyglue_text("a");
    polyglue_result total;
    CHECK(dom_meter_totals(gauge, (polyglue_map){&key, &first, 1}, &total, &owner, NULL) == POLYGLUE_OK && total.failed == 0);
    const polyglue_list* amounts = total.value;
    CHECK(amounts->count == 1 && ((const dom_refund*)amounts->items)->amount == 5);
    polyglue_value_clear(&owner);
    CHECK(dom_meter_totals(gauge, (polyglue_map){NULL, NULL, 0}, &total, &owner, NULL) == POLYGLUE_OK && total.failed == 1);
    CHECK(same_text(*(const polyglue_bytes_view*)total.value, "no refunds"));
    polyglue_value_clear(&owner);

    polyglue_token stream = POLYGLUE_TOKEN_INIT;
    CHECK(dom_meter_changes(gauge, &stream, NULL) == POLYGLUE_UNSUPPORTED_CAPABILITY && polyglue_value_is_empty(stream));
    CHECK(polyglue_provider_release(gauge, NULL) == POLYGLUE_OK);
}

/* A C caller of the repository module uses the domain module's separately generated types and interfaces. */
int main(void) {
    static const repository_users_table usersTable = {find, save, clock_of_users, updates, visit, recount, latest, relay, stamp, stopwatch_of_users};
    static const dom_clock_table clockTable = {now};
    static const repository_stopwatch_table stopwatchTable = {now, elapsed};
    users_state state = {POLYGLUE_TOKEN_INIT, POLYGLUE_TOKEN_INIT, POLYGLUE_TOKEN_INIT, POLYGLUE_TOKEN_INIT};
    polyglue_token users = POLYGLUE_TOKEN_INIT;
    CHECK(polyglue_runtime_context(&state.context, NULL) == POLYGLUE_OK);
    CHECK(dom_clock_implement(&clockTable, NULL, NULL, NULL, &state.clock, NULL) == POLYGLUE_OK);
    CHECK(repository_stopwatch_implement(&stopwatchTable, NULL, NULL, NULL, &state.stopwatch, NULL) == POLYGLUE_OK);
    CHECK(repository_users_implement(&usersTable, &state, NULL, NULL, &users, NULL) == POLYGLUE_OK);

    check_records(users);
    check_references(users, &state);
    check_updates(users, &state);
    check_catalog();
    check_gauge();

    CHECK(polyglue_provider_release(users, NULL) == POLYGLUE_OK);
    CHECK(polyglue_provider_release(state.clock, NULL) == POLYGLUE_OK);
    CHECK(polyglue_provider_release(state.stopwatch, NULL) == POLYGLUE_OK);
    puts("C modules passed");
    return 0;
}
