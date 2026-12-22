#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "weather.h"

#define CHECK(condition)                                                            \
    do {                                                                            \
        if (!(condition)) {                                                         \
            fprintf(stderr, "Check failed at line %d: %s\n", __LINE__, #condition); \
            abort();                                                                \
        }                                                                           \
    } while (0)

typedef struct Outcome {
    unsigned calls;
    polyglue_status status;
} Outcome;

static polyglue_status POLYGLUE_CALL compare_text(void* cookie, polyglue_bytes_view view) {
    const char* expected = cookie;
    CHECK(view.size == strlen(expected));
    CHECK(memcmp(view.data, expected, (size_t)view.size) == 0);
    return POLYGLUE_OK;
}

static void POLYGLUE_CALL refreshed(void* user, polyglue_status status, const polyglue_error_details* details) {
    (void)details;
    Outcome* outcome = user;
    outcome->calls += 1;
    outcome->status = status;
}

static void POLYGLUE_CALL forecasted(void* user, polyglue_status status, polyglue_token* result, const polyglue_error_details* details) {
    (void)details;
    Outcome* outcome = user;
    outcome->calls += 1;
    outcome->status = status;

    if (result) {
        CHECK(polyglue_value_read(*result, POLYGLUE_VALUE_UTF8, compare_text, "Porto: sunny for 2 days, update 1", NULL) == POLYGLUE_OK);
        polyglue_value_clear(result);
    }
}

int main(void) {
    Outcome refresh = {0, POLYGLUE_INVALID_STATE};
    CHECK(weather_weather_refresh_start_completion(refreshed, &refresh) == POLYGLUE_OK);
    CHECK(refresh.calls == 1 && refresh.status == POLYGLUE_OK);

    const char city[] = "Porto";
    const polyglue_bytes_view name = {(const uint8_t*)city, sizeof(city) - 1};
    Outcome forecast = {0, POLYGLUE_INVALID_STATE};
    CHECK(weather_weather_forecast_start_completion(name, 2, forecasted, &forecast) == POLYGLUE_OK);
    CHECK(forecast.calls == 1 && forecast.status == POLYGLUE_OK);

    polyglue_token operation = {0};
    polyglue_token result = {0};
    polyglue_error_details* details = NULL;
    CHECK(weather_weather_forecast(name, 0, &operation) == POLYGLUE_OK);
    CHECK(weather_weather_forecast_take(operation, &result, &details) == POLYGLUE_INVALID_ARGUMENT);
    CHECK(details != NULL);
    polyglue_error_details_destroy(details);
    CHECK(polyglue_async_operation_release(operation, NULL) == POLYGLUE_OK);

    puts("C static async operations passed");
    return 0;
}
