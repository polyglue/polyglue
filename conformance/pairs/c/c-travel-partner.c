#include <pairs/journey.h>
#include <pairs/mark-value.h>
#include <pairs/travel-partner.h>
#include <rails/gauge.h>
#include <rails/rail.h>
#include <roads/road.h>
#include <stdio.h>
#include <units/span.h>

#include "c-async.h"
#include "c-host.h"

#define C_MOST_SPANS 8

/* The mark that this partner keeps. C has no class for it, so it keeps a copy of the representation. */
static char kept_label[64];
static double kept_weight = 0.0;

/* Writes the text with a plus after it. */
static polyglue_status follow_text(char* target, size_t size, polyglue_bytes_view text) {
    const int length = snprintf(target, size, "%.*s+", (int)text.size, (const char*)text.data);
    return length > 0 && (size_t)length < size ? POLYGLUE_OK : POLYGLUE_INVALID_ARGUMENT;
}

static polyglue_status next_mark(void* cookie, pairs_mark_value mark, polyglue_reply* reply, polyglue_error_details** details) {
    (void)cookie;
    const polyglue_status status = follow_text(kept_label, sizeof(kept_label), mark.label);

    if (status != POLYGLUE_OK) {
        return status;
    }

    kept_weight = mark.weight * 2;
    const pairs_mark_value next = {polyglue_text(kept_label), kept_weight};
    return polyglue_submit(reply, &next, sizeof(next), details);
}

static polyglue_status kept_mark(void* cookie, polyglue_reply* reply, polyglue_error_details** details) {
    (void)cookie;
    const pairs_mark_value mark = {polyglue_text(kept_label), kept_weight};
    return polyglue_submit(reply, &mark, sizeof(mark), details);
}

static polyglue_status later_mark(void* cookie, pairs_mark_value mark, polyglue_completion completion, polyglue_error_details** details) {
    (void)cookie;
    (void)details;
    char label[64];
    const polyglue_status status = follow_text(label, sizeof(label), mark.label);

    if (status != POLYGLUE_OK) {
        return status;
    }

    const pairs_mark_value later = {polyglue_text(label), mark.weight * 2};
    return c_async_finish(completion, &later, sizeof(later));
}

static polyglue_status wrong_mark(void* cookie, polyglue_reply* reply, polyglue_error_details** details) {
    (void)cookie;
    const pairs_mark_value wrong = {polyglue_text("wrong"), -1.0};
    return polyglue_submit(reply, &wrong, sizeof(wrong), details);
}

static polyglue_status twice(void* cookie, double length, polyglue_reply* reply, polyglue_error_details** details) {
    (void)cookie;
    const double answer = length * 2;
    return polyglue_submit(reply, &answer, sizeof(answer), details);
}

/* The answer is a list of optional values, whose elements are pointers. */
static polyglue_status twice_all(void* cookie, polyglue_list spans, const double* extra, polyglue_reply* reply, polyglue_error_details** details) {
    (void)cookie;
    const units_span* const items = (const units_span*)spans.items;
    double lengths[C_MOST_SPANS + 1];
    const double* views[C_MOST_SPANS + 1];

    if (spans.count > C_MOST_SPANS) {
        return POLYGLUE_INVALID_ARGUMENT;
    }

    for (uint64_t index = 0; index < spans.count; ++index) {
        lengths[index] = items[index].length * 2;
        views[index] = &lengths[index];
    }

    lengths[spans.count] = extra ? *extra * 2 : 0.0;
    views[spans.count] = extra ? &lengths[spans.count] : NULL;
    const polyglue_list answer = {views, spans.count + 1};
    return polyglue_submit(reply, &answer, sizeof(answer), details);
}

static polyglue_status widen(void* cookie, roads_road way, polyglue_reply* reply, polyglue_error_details** details) {
    (void)cookie;
    char name[64];
    const polyglue_status status = follow_text(name, sizeof(name), way.name);

    if (status != POLYGLUE_OK) {
        return status;
    }

    const roads_road wider = {polyglue_text(name), {way.span.start, way.span.length * 2}};
    return polyglue_submit(reply, &wider, sizeof(wider), details);
}

static polyglue_status wrong_gauge(void* cookie, rails_gauge gauge, polyglue_completion completion, polyglue_error_details** details) {
    (void)cookie;
    (void)gauge;
    (void)details;
    const rails_gauge wrong = {{-1.0}};
    return c_async_finish(completion, &wrong, sizeof(wrong));
}

static polyglue_status combine(void* cookie, roads_road way, rails_rail rail, polyglue_reply* reply, polyglue_error_details** details) {
    (void)cookie;
    const units_span both = {way.span.start, way.span.length + rail.span.length};
    return polyglue_submit(reply, &both, sizeof(both), details);
}

static polyglue_status plan(void* cookie, roads_road way, rails_rail rail, polyglue_reply* reply, polyglue_error_details** details) {
    (void)cookie;
    const pairs_journey journey = {way, rail, way.span.length + rail.span.length + rail.gauge};
    return polyglue_submit(reply, &journey, sizeof(journey), details);
}

polyglue_status c_host_travel_partner(polyglue_token* partner) {
    static const pairs_travel_partner_table table = {next_mark, kept_mark, later_mark, wrong_mark, twice, twice_all, widen, wrong_gauge, combine, plan};
    return pairs_travel_partner_implement(&table, NULL, NULL, NULL, partner, NULL);
}
