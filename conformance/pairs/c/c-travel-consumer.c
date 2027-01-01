#include <pairs/journey.h>
#include <pairs/mark-value.h>
#include <pairs/travel-partner.h>
#include <rails/gauge.h>
#include <rails/rail.h>
#include <roads/road.h>
#include <units/span.h>

#include "c-async.h"
#include "c-checks.h"
#include "c-host.h"

static polyglue_status finish_type(const c_run* run, int same, const char* name) {
    return same ? passed(run, name, "custom-type") : fail(run, name, "custom-type", POLYGLUE_OK);
}

static polyglue_status finish_module(const c_run* run, int same, const char* name) {
    return same ? passed(run, name, "input-output") : fail(run, name, "input-output", POLYGLUE_OK);
}

static pairs_mark_value make_mark(const char* label, double weight) {
    return (pairs_mark_value){polyglue_text(label), weight};
}

/* Compares a mark that a call returned and releases its memory. */
static int is_mark(polyglue_status status, const pairs_mark_value* mark, polyglue_token* owner, const char* label, double weight) {
    const int same = status == POLYGLUE_OK && c_view_is(mark->label, polyglue_text(label)) && mark->weight == weight;
    polyglue_value_clear(owner);
    return same;
}

static int is_span(units_span span, const char* start, double length) {
    return c_view_is(span.start, polyglue_text(start)) && span.length == length;
}

/* Calls twiceAll and compares the two lengths. A negative last length means that none is expected. */
static int doubles(const c_run* run, const units_span* spans, uint64_t count, const double* extra, const double* expected) {
    const polyglue_list list = {spans, count};
    polyglue_list answer = {NULL, 0};
    polyglue_token owner = POLYGLUE_TOKEN_INIT;
    int same = pairs_travel_partner_twice_all(run->partner, list, extra, &answer, &owner, NULL) == POLYGLUE_OK && answer.count == count + 1;

    for (uint64_t index = 0; same && index <= count; ++index) {
        const double* const length = ((const double* const*)answer.items)[index];
        same = expected[index] >= 0.0 ? length && *length == expected[index] : !length;
    }

    polyglue_value_clear(&owner);
    return same;
}

/* Calls wrongGauge and returns how it ended. */
static polyglue_status wrong_gauge(const c_run* run, double width) {
    const rails_gauge gauge = {{width}};
    rails_gauge answer = {{0.0}};
    polyglue_token operation = POLYGLUE_TOKEN_INIT;
    const polyglue_status status = pairs_travel_partner_wrong_gauge(run->partner, gauge, &operation, NULL);
    return status == POLYGLUE_OK ? c_async_await(&operation, &answer, sizeof(answer), NULL) : status;
}

/* Records of other modules hold a distance that an adapter rejects, in a call and in an async argument and result. */
static int rejects_records(const c_run* run) {
    const roads_road wrong = {polyglue_text("A1"), {polyglue_text("north"), -1.0}};
    roads_road answer;
    polyglue_token owner = POLYGLUE_TOKEN_INIT;
    const polyglue_status sent = pairs_travel_partner_widen(run->partner, wrong, &answer, &owner, NULL);
    polyglue_value_clear(&owner);
    return sent == POLYGLUE_CONVERSION_FAILED && wrong_gauge(run, -1.0) == POLYGLUE_CONVERSION_FAILED && wrong_gauge(run, 1.0) == POLYGLUE_CONVERSION_FAILED;
}

static polyglue_status verify_types(const c_run* run) {
    const units_span spans[] = {{polyglue_text("a"), 1.0}, {polyglue_text("b"), 2.5}};
    const double extra = 4.0;
    const double all[] = {2.0, 5.0, 8.0};
    const double some[] = {2.0, 5.0, -1.0};
    pairs_mark_value mark;
    polyglue_token owner = POLYGLUE_TOKEN_INIT;
    polyglue_status status = pairs_travel_partner_next_mark(run->partner, make_mark("pin", 1.5), &mark, &owner, NULL);
    C_EXPECT(finish_type(run, is_mark(status, &mark, &owner, "pin+", 3.0), "external-types.external.descriptor-resolution"));
    C_EXPECT(finish_type(run, doubles(run, spans, 2, &extra, all) && doubles(run, spans, 2, NULL, some), "external-types.external.both-conversions"));
    status = pairs_travel_partner_next_mark(run->partner, make_mark("pin", -1.0), &mark, &owner, NULL);
    polyglue_value_clear(&owner);
    const polyglue_status received = pairs_travel_partner_wrong_mark(run->partner, &mark, &owner, NULL);
    polyglue_value_clear(&owner);
    return finish_type(run, status == POLYGLUE_CONVERSION_FAILED && received == POLYGLUE_CONVERSION_FAILED && rejects_records(run), "external-types.external.invalid-input");
}

static polyglue_status verify_lifetime(const c_run* run) {
    pairs_mark_value mark;
    polyglue_token owner = POLYGLUE_TOKEN_INIT;
    polyglue_token operation = POLYGLUE_TOKEN_INIT;
    double length = 0.0;
    polyglue_status status = pairs_travel_partner_kept_mark(run->partner, &mark, &owner, NULL);
    const int kept = is_mark(status, &mark, &owner, "pin+", 3.0);
    C_EXPECT(pairs_travel_partner_later_mark(run->partner, make_mark("late", 2.0), &operation, NULL));
    status = c_async_await(&operation, &mark, sizeof(mark), &owner);
    const int later = is_mark(status, &mark, &owner, "late+", 4.0);
    C_EXPECT(finish_type(run, kept && later, "external-types.external.lifetime"));
    C_EXPECT(pairs_travel_partner_twice(run->partner, 21.5, &length, NULL));
    return finish_type(run, length == 43.0, "external-types.external.separate-module-import");
}

static polyglue_status verify_modules(const c_run* run) {
    const roads_road way = {polyglue_text("A1"), {polyglue_text("north"), 10.0}};
    const rails_rail rail = {1.5, {polyglue_text("south"), 3.0}};
    const units_span spans[] = {way.span, rail.span};
    const double lengths[] = {20.0, 6.0, -1.0};
    roads_road wider;
    units_span both;
    pairs_journey journey;
    polyglue_token owner = POLYGLUE_TOKEN_INIT;
    C_EXPECT(finish_module(run, doubles(run, spans, 2, NULL, lengths), "modules.module.imports"));
    C_EXPECT(pairs_travel_partner_widen(run->partner, way, &wider, &owner, NULL));
    const int widened = c_view_is(wider.name, polyglue_text("A1+")) && is_span(wider.span, "north", 20.0);
    polyglue_value_clear(&owner);
    C_EXPECT(finish_module(run, widened, "modules.module.aliases"));
    C_EXPECT(pairs_travel_partner_combine(run->partner, way, rail, &both, &owner, NULL));
    const int combined = is_span(both, "north", 13.0);
    polyglue_value_clear(&owner);
    C_EXPECT(finish_module(run, combined, "modules.module.independent-paths"));
    C_EXPECT(pairs_travel_partner_plan(run->partner, way, rail, &journey, &owner, NULL));
    const int same_way = c_view_is(journey.way.name, way.name) && is_span(journey.way.span, "north", 10.0);
    const int same_rail = journey.rail.gauge == 1.5 && is_span(journey.rail.span, "south", 3.0);
    const int planned = same_way && same_rail && journey.total == 14.5;
    polyglue_value_clear(&owner);
    return finish_module(run, planned, "modules.module.dependency-graph");
}

polyglue_status c_host_verify_travels(polyglue_token partner, const char* provider, char* message, size_t size) {
    static const c_check checks[] = {verify_types, verify_lifetime, verify_modules};
    const c_run run = {partner, provider, message, size};
    return run_checks(&run, checks, C_COUNT(checks));
}
