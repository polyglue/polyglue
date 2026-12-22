#include <stdio.h>

#include "c-host.h"
#include "c-tables.h"

#define C_MOST_SPANS 8

/* The mark that this partner keeps. C has no class for it, so it keeps a copy of the representation. */
static char kept_label[64];
static double kept_weight = 0.0;

/* Writes the text with a plus after it. */
static polyglue_status follow_text(char* target, size_t size, polyglue_bytes_view text) {
    const int length = snprintf(target, size, "%.*s+", (int)text.size, (const char*)text.data);
    return length > 0 && (size_t)length < size ? POLYGLUE_OK : POLYGLUE_INVALID_ARGUMENT;
}

static pairs_mark_value make_mark(const char* label, double weight) {
    const pairs_mark_value mark = {polyglue_error_text(label), weight};
    return mark;
}

static polyglue_status POLYGLUE_CALL next_mark(void* cookie, pairs_mark_value mark, pairs_travel_partner_next_mark_submit submit, void* resultCookie, polyglue_error_details** details) {
    (void)cookie;
    (void)details;
    const polyglue_status status = follow_text(kept_label, sizeof(kept_label), mark.label);
    kept_weight = mark.weight * 2;
    return status == POLYGLUE_OK ? submit(resultCookie, make_mark(kept_label, kept_weight)) : status;
}

static polyglue_status POLYGLUE_CALL kept_mark(void* cookie, pairs_travel_partner_kept_mark_submit submit, void* resultCookie, polyglue_error_details** details) {
    (void)cookie;
    (void)details;
    return submit(resultCookie, make_mark(kept_label, kept_weight));
}

static polyglue_status POLYGLUE_CALL later_mark(void* cookie, polyglue_token completion, polyglue_token execution, pairs_mark_value mark) {
    (void)cookie;
    char label[64];
    polyglue_status status = follow_text(label, sizeof(label), mark.label);
    status = status == POLYGLUE_OK ? pairs_travel_partner_later_mark_complete(completion, make_mark(label, mark.weight * 2)) : pairs_travel_partner_later_mark_fail(completion, status);
    polyglue_async_execution_end(execution, NULL);
    polyglue_async_execution_release(execution, NULL);
    polyglue_async_completion_release(completion, NULL);
    return status;
}

static polyglue_status POLYGLUE_CALL wrong_mark(void* cookie, pairs_travel_partner_wrong_mark_submit submit, void* resultCookie, polyglue_error_details** details) {
    (void)cookie;
    (void)details;
    return submit(resultCookie, make_mark("wrong", -1.0));
}

static polyglue_status POLYGLUE_CALL twice(void* cookie, double length, double* result, polyglue_error_details** details) {
    (void)cookie;
    (void)details;
    *result = length * 2;
    return POLYGLUE_OK;
}

static polyglue_status POLYGLUE_CALL twice_all(void* cookie, pairs_list_units_span spans, pairs_optional_external_units_distance extra, pairs_travel_partner_twice_all_submit submit, void* resultCookie, polyglue_error_details** details) {
    (void)cookie;
    (void)details;
    pairs_optional_external_units_distance items[C_MOST_SPANS + 1];

    if (spans.count > C_MOST_SPANS) {
        return POLYGLUE_INVALID_ARGUMENT;
    }

    for (uint64_t index = 0; index < spans.count; ++index) {
        items[index].present = 1;
        items[index].value = spans.items[index].length * 2;
    }

    items[spans.count].present = extra.present;
    items[spans.count].value = extra.present ? extra.value * 2 : 0.0;
    const pairs_list_optional_external_units_distance answer = {items, spans.count + 1};
    return submit(resultCookie, answer);
}

static polyglue_status POLYGLUE_CALL widen(void* cookie, roads_road way, pairs_travel_partner_widen_submit submit, void* resultCookie, polyglue_error_details** details) {
    (void)cookie;
    (void)details;
    char name[64];
    const polyglue_status status = follow_text(name, sizeof(name), way.name);
    const roads_road answer = {polyglue_error_text(name), {way.span.start, way.span.length * 2}};
    return status == POLYGLUE_OK ? submit(resultCookie, answer) : status;
}

static polyglue_status POLYGLUE_CALL wrong_gauge(void* cookie, polyglue_token completion, polyglue_token execution, rails_gauge gauge) {
    (void)cookie;
    (void)gauge;
    const rails_gauge answer = {{-1.0}};
    const polyglue_status status = pairs_travel_partner_wrong_gauge_complete(completion, answer);
    polyglue_async_execution_end(execution, NULL);
    polyglue_async_execution_release(execution, NULL);
    polyglue_async_completion_release(completion, NULL);
    return status;
}

static polyglue_status POLYGLUE_CALL combine(void* cookie, roads_road way, rails_rail rail, pairs_travel_partner_combine_submit submit, void* resultCookie, polyglue_error_details** details) {
    (void)cookie;
    (void)details;
    const units_span answer = {way.span.start, way.span.length + rail.span.length};
    return submit(resultCookie, answer);
}

static polyglue_status POLYGLUE_CALL plan(void* cookie, roads_road way, rails_rail rail, pairs_travel_partner_plan_submit submit, void* resultCookie, polyglue_error_details** details) {
    (void)cookie;
    (void)details;
    const pairs_journey answer = {way, rail, way.span.length + rail.span.length + rail.gauge};
    return submit(resultCookie, answer);
}

static void POLYGLUE_CALL destroy(void* cookie) {
    (void)cookie;
}

polyglue_status c_host_travel_partner(polyglue_token* partner) {
    static const pairs_travel_partner_table table = {{POLYGLUE_ABI_VERSION, sizeof(pairs_travel_partner_table)}, next_mark, kept_mark, later_mark, wrong_mark, twice, twice_all, widen, wrong_gauge, combine, plan};
    polyglue_token context = POLYGLUE_TOKEN_INIT;
    const polyglue_status status = polyglue_runtime_context(&context, NULL);
    return status == POLYGLUE_OK ? pairs_travel_partner_bind(context, &table, NULL, destroy, partner) : status;
}
