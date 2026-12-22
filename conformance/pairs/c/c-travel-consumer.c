#include "c-checks.h"
#include "c-host.h"
#include "c-model-equality.h"
#include "c-thread.h"

static polyglue_status finish_type(const c_run* run, int same, const char* name) {
    return same ? passed(run, name, "custom-type") : fail(run, name, "custom-type", POLYGLUE_OK);
}

static polyglue_status finish_module(const c_run* run, int same, const char* name) {
    return same ? passed(run, name, "input-output") : fail(run, name, "input-output", POLYGLUE_OK);
}

static pairs_mark_value make_mark(const char* label, double weight) {
    const pairs_mark_value mark = {polyglue_error_text(label), weight};
    return mark;
}

/* Compares a mark that a call returned and releases it. */
static int is_mark(polyglue_status status, pairs_mark_value_owned* mark, const char* label, double weight) {
    const int same = status == POLYGLUE_OK && c_same_text(mark->label, polyglue_error_text(label)) && mark->weight == weight;
    pairs_mark_value_owned_clear(mark);
    return same;
}

static int is_span(const units_span_owned* span, const char* start, double length) {
    return c_same_text(span->start, polyglue_error_text(start)) && span->length == length;
}

/* Calls twiceAll and compares the two lengths. A negative last length means that none is expected. */
static int doubles(const c_run* run, const units_span* spans, uint64_t count, double extra, const double* expected) {
    const pairs_list_units_span list = {spans, count};
    const pairs_optional_external_units_distance sent = {extra >= 0.0 ? 1u : 0u, extra >= 0.0 ? extra : 0.0};
    pairs_list_optional_external_units_distance_owned answer;
    memset(&answer, 0, sizeof(answer));
    int same = pairs_travel_partner_twice_all(run->partner, list, sent, &answer, NULL) == POLYGLUE_OK && answer.count == count + 1;

    for (uint64_t index = 0; same && index <= count; ++index) {
        const int present = expected[index] >= 0.0;
        same = (int)answer.items[index].present == present && (!present || answer.items[index].value == expected[index]);
    }

    pairs_list_optional_external_units_distance_owned_clear(&answer);
    return same;
}

/* Calls wrongGauge and returns how it ended. */
static polyglue_status wrong_gauge(const c_run* run, double width) {
    const rails_gauge gauge = {{width}};
    polyglue_token context = POLYGLUE_TOKEN_INIT;
    polyglue_token operation = POLYGLUE_TOKEN_INIT;
    rails_gauge answer;
    memset(&answer, 0, sizeof(answer));
    polyglue_status status = polyglue_runtime_context(&context, NULL);
    status = status == POLYGLUE_OK ? pairs_travel_partner_wrong_gauge(context, run->partner, gauge, &operation) : status;

    if (status != POLYGLUE_OK) {
        return status;
    }

    status = POLYGLUE_NOT_READY;

    for (int patience = 10000; patience > 0 && status == POLYGLUE_NOT_READY; --patience) {
        status = pairs_travel_partner_wrong_gauge_take(operation, &answer, NULL);
        c_thread_pause();
    }

    polyglue_async_operation_release(operation, NULL);
    return status;
}

/* Records of other modules hold a distance that an adapter rejects, in a call and in an async argument and result. */
static int rejects_records(const c_run* run) {
    const roads_road wrong = {polyglue_error_text("A1"), {polyglue_error_text("north"), -1.0}};
    roads_road_owned answer;
    memset(&answer, 0, sizeof(answer));
    const polyglue_status sent = pairs_travel_partner_widen(run->partner, wrong, &answer, NULL);
    roads_road_owned_clear(&answer);
    return sent == POLYGLUE_CONVERSION_FAILED && wrong_gauge(run, -1.0) == POLYGLUE_CONVERSION_FAILED && wrong_gauge(run, 1.0) == POLYGLUE_CONVERSION_FAILED;
}

static polyglue_status verify_types(const c_run* run) {
    const units_span spans[] = {{polyglue_error_text("a"), 1.0}, {polyglue_error_text("b"), 2.5}};
    const double all[] = {2.0, 5.0, 8.0};
    const double some[] = {2.0, 5.0, -1.0};
    pairs_mark_value_owned mark;
    memset(&mark, 0, sizeof(mark));
    const int followed = is_mark(pairs_travel_partner_next_mark(run->partner, make_mark("pin", 1.5), &mark, NULL), &mark, "pin+", 3.0);
    C_EXPECT(finish_type(run, followed, "external-types.external.descriptor-resolution"));
    C_EXPECT(finish_type(run, doubles(run, spans, 2, 4.0, all) && doubles(run, spans, 2, -1.0, some), "external-types.external.both-conversions"));
    const polyglue_status sent = pairs_travel_partner_next_mark(run->partner, make_mark("pin", -1.0), &mark, NULL);
    pairs_mark_value_owned_clear(&mark);
    const polyglue_status received = pairs_travel_partner_wrong_mark(run->partner, &mark, NULL);
    pairs_mark_value_owned_clear(&mark);
    return finish_type(run, sent == POLYGLUE_CONVERSION_FAILED && received == POLYGLUE_CONVERSION_FAILED && rejects_records(run), "external-types.external.invalid-input");
}

static polyglue_status verify_lifetime(const c_run* run) {
    polyglue_token context = POLYGLUE_TOKEN_INIT;
    polyglue_token operation = POLYGLUE_TOKEN_INIT;
    pairs_mark_value_owned mark;
    memset(&mark, 0, sizeof(mark));
    const int kept = is_mark(pairs_travel_partner_kept_mark(run->partner, &mark, NULL), &mark, "pin+", 3.0);
    C_EXPECT(polyglue_runtime_context(&context, NULL));
    C_EXPECT(pairs_travel_partner_later_mark(context, run->partner, make_mark("late", 2.0), &operation));
    polyglue_status status = POLYGLUE_NOT_READY;

    for (int patience = 10000; patience > 0 && status == POLYGLUE_NOT_READY; --patience) {
        status = pairs_travel_partner_later_mark_take(operation, &mark, NULL);
        c_thread_pause();
    }

    polyglue_async_operation_release(operation, NULL);
    const int later = is_mark(status, &mark, "late+", 4.0);
    C_EXPECT(finish_type(run, kept && later, "external-types.external.lifetime"));
    double length = 0.0;
    C_EXPECT(pairs_travel_partner_twice(run->partner, 21.5, &length, NULL));
    return finish_type(run, length == 43.0, "external-types.external.separate-module-import");
}

static polyglue_status verify_modules(const c_run* run) {
    const roads_road way = {polyglue_error_text("A1"), {polyglue_error_text("north"), 10.0}};
    const rails_rail rail = {1.5, {polyglue_error_text("south"), 3.0}};
    const units_span spans[] = {way.span, rail.span};
    const double lengths[] = {20.0, 6.0, -1.0};
    roads_road_owned wider;
    units_span_owned both;
    pairs_journey_owned journey;
    memset(&wider, 0, sizeof(wider));
    memset(&both, 0, sizeof(both));
    memset(&journey, 0, sizeof(journey));
    C_EXPECT(finish_module(run, doubles(run, spans, 2, -1.0, lengths), "modules.module.imports"));
    C_EXPECT(pairs_travel_partner_widen(run->partner, way, &wider, NULL));
    const int widened = c_same_text(wider.name, polyglue_error_text("A1+")) && is_span(&wider.span, "north", 20.0);
    roads_road_owned_clear(&wider);
    C_EXPECT(finish_module(run, widened, "modules.module.aliases"));
    C_EXPECT(pairs_travel_partner_combine(run->partner, way, rail, &both, NULL));
    const int combined = is_span(&both, "north", 13.0);
    units_span_owned_clear(&both);
    C_EXPECT(finish_module(run, combined, "modules.module.independent-paths"));
    C_EXPECT(pairs_travel_partner_plan(run->partner, way, rail, &journey, NULL));
    const int same_way = c_same_text(journey.way.name, way.name) && is_span(&journey.way.span, "north", 10.0);
    const int same_rail = journey.rail.gauge == 1.5 && is_span(&journey.rail.span, "south", 3.0);
    const int planned = same_way && same_rail && journey.total == 14.5;
    pairs_journey_owned_clear(&journey);
    return finish_module(run, planned, "modules.module.dependency-graph");
}

polyglue_status c_host_verify_travels(polyglue_token partner, const char* provider, char* message, size_t size) {
    static const c_check checks[] = {verify_types, verify_lifetime, verify_modules};
    const c_run run = {partner, provider, message, size};
    return run_checks(&run, checks, C_COUNT(checks));
}
