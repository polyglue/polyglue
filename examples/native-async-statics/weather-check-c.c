#include <polyglue/async.h>
#include <polyglue/error-details.h>
#include <polyglue/value.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <weather/gauge.h>
#include <weather/units.h>
#include <weather/weather.h>

#include "gauge.h"

#define CHECK(condition)                                                            \
    do {                                                                            \
        if (!(condition)) {                                                         \
            fprintf(stderr, "Check failed at line %d: %s\n", __LINE__, #condition); \
            abort();                                                                \
        }                                                                           \
    } while (0)

static int is_text(polyglue_bytes_view view, const char* expected) {
    return view.size == strlen(expected) && memcmp(view.data, expected, (size_t)view.size) == 0;
}

/* Every async static operation of this example finishes inside its start, so its result is there at once. */
int main(void) {
    static const polyglue_token empty = POLYGLUE_TOKEN_INIT;
    polyglue_token operation = POLYGLUE_TOKEN_INIT;
    CHECK(weather_refresh(&operation, NULL) == POLYGLUE_OK);
    CHECK(polyglue_async_take(operation, NULL, 0, NULL, NULL) == POLYGLUE_OK);
    CHECK(polyglue_async_operation_release(operation, NULL) == POLYGLUE_OK);

    operation = empty;
    polyglue_bytes_view forecast = {NULL, 0};
    polyglue_token owner = POLYGLUE_TOKEN_INIT;
    CHECK(weather_forecast(polyglue_text("Porto"), 2, &operation, NULL) == POLYGLUE_OK);
    CHECK(polyglue_async_take(operation, &forecast, sizeof(forecast), &owner, NULL) == POLYGLUE_OK);
    CHECK(is_text(forecast, "Porto: sunny for 2 days, update 1"));
    polyglue_value_clear(&owner);
    CHECK(polyglue_async_operation_release(operation, NULL) == POLYGLUE_OK);

    operation = empty;
    polyglue_error_details* details = NULL;
    CHECK(weather_forecast(polyglue_text("Porto"), 0, &operation, NULL) == POLYGLUE_OK);
    CHECK(polyglue_async_take(operation, &forecast, sizeof(forecast), &owner, &details) == POLYGLUE_INVALID_ARGUMENT);
    CHECK(details != NULL && is_text(polyglue_error_details_message(details), "days must be positive"));
    polyglue_error_details_destroy(details);
    CHECK(polyglue_async_operation_release(operation, NULL) == POLYGLUE_OK);

    polyglue_token gauge = POLYGLUE_TOKEN_INIT;
    CHECK(weather_gauge_create(2, &gauge, NULL) == POLYGLUE_OK && gauge_alive() == 1);
    int32_t rain = 0;
    CHECK(weather_gauge_pour(gauge, 3, &rain, NULL) == POLYGLUE_OK && rain == 5);
    CHECK(polyglue_provider_release(gauge, NULL) == POLYGLUE_OK && gauge_alive() == 0);

    operation = empty;
    CHECK(weather_gauge_expect(3, &operation, NULL) == POLYGLUE_OK);
    CHECK(polyglue_async_take(operation, &rain, sizeof(rain), NULL, NULL) == POLYGLUE_OK && rain == 6);
    CHECK(polyglue_async_operation_release(operation, NULL) == POLYGLUE_OK);

    int32_t millimeters = 0;
    CHECK(weather_units_millimeters(3, &millimeters, NULL) == POLYGLUE_OK && millimeters == 30);

    puts("C static operations passed");
    return 0;
}
