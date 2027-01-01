#include "gauge.h"

#include <polyglue/async.h>
#include <polyglue/value.h>
#include <stdatomic.h>
#include <stdlib.h>
#include <weather/gauge.h>
#include <weather/report.h>

typedef struct Gauge {
    atomic_int rain;
} Gauge;

static atomic_int gaugesAlive = 0;

static polyglue_status gauge_pour(void* cookie, int32_t rain, polyglue_reply* reply, polyglue_error_details** details) {
    Gauge* gauge = cookie;
    const int32_t total = atomic_fetch_add(&gauge->rain, rain) + rain;
    return polyglue_submit(reply, &total, sizeof(total), details);
}

static void gauge_destroy(void* cookie) {
    free(cookie);
    atomic_fetch_sub(&gaugesAlive, 1);
}

polyglue_status weather_gauge_create_implementation(int32_t rain, polyglue_reply* reply, polyglue_error_details** details) {
    static const weather_gauge_table table = {gauge_pour};
    Gauge* gauge = malloc(sizeof(Gauge));

    if (gauge == NULL) {
        return polyglue_fail(POLYGLUE_RESOURCE_EXHAUSTED, polyglue_text("There is no memory for another gauge"), details);
    }

    atomic_init(&gauge->rain, rain);
    polyglue_token self = POLYGLUE_TOKEN_INIT;
    const polyglue_status implemented = weather_gauge_implement(&table, gauge, gauge_destroy, NULL, &self, details);

    if (implemented != POLYGLUE_OK) {
        free(gauge);
        return implemented;
    }

    atomic_fetch_add(&gaugesAlive, 1);
    const polyglue_status submitted = polyglue_submit(reply, &self, sizeof(self), details);
    polyglue_provider_release(self, NULL);
    return submitted;
}

polyglue_status weather_gauge_total_implementation(weather_report report, polyglue_reply* reply, polyglue_error_details** details) {
    if (report.temperatures.count == 0) {
        return polyglue_fail(POLYGLUE_INVALID_ARGUMENT, polyglue_text("The report has no temperatures"), details);
    }

    const int32_t* temperatures = report.temperatures.items;
    int32_t total = 0;

    for (uint64_t index = 0; index < report.temperatures.count; ++index) {
        total += temperatures[index];
    }

    return polyglue_submit(reply, &total, sizeof(total), details);
}

polyglue_status weather_gauge_expect_implementation(int32_t days, polyglue_completion completion, polyglue_error_details** details) {
    const int32_t rain = days * 2;

    if (days > 0) {
        polyglue_async_complete(completion, &rain, sizeof(rain), NULL);
    } else {
        polyglue_async_fail(completion, POLYGLUE_INVALID_ARGUMENT, polyglue_text("The number of days is not positive"), NULL);
    }

    return polyglue_async_end(completion, details);
}

int gauge_alive(void) {
    return atomic_load(&gaugesAlive);
}
