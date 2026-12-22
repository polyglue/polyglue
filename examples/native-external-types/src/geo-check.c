#include <stdio.h>
#include <stdlib.h>

#include "geo.h"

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
    geo_geo_point_value point;
} Outcome;

static void POLYGLUE_CALL located(void* user, polyglue_status status, geo_geo_point_value* result, const polyglue_error_details* details) {
    (void)details;
    Outcome* outcome = user;
    outcome->calls += 1;
    outcome->status = status;

    if (result) {
        outcome->point = *result;
    }
}

int main(void) {
    polyglue_token context = POLYGLUE_TOKEN_INIT;
    polyglue_token service = POLYGLUE_TOKEN_INIT;
    geo_geo_point_value point = {0.0, 0.0};
    polyglue_error_details* details = NULL;

    CHECK(polyglue_runtime_context(&context) == POLYGLUE_OK);
    CHECK(geo_location_service_create(&service, NULL) == POLYGLUE_OK);
    CHECK(geo_location_service_current(service, &point, NULL) == POLYGLUE_OK);
    CHECK(point.latitude == -23.5 && point.longitude == -46.6);

    const geo_geo_point_value start = {10.0, 20.0};
    CHECK(geo_location_service_move(service, start, 111000.0, &point, NULL) == POLYGLUE_OK);
    CHECK(point.latitude == 11.0 && point.longitude == 20.0);

    /* The adapter rejects an argument outside the map, and the call fails with a conversion error. */
    const geo_geo_point_value outside = {91.0, 0.0};
    CHECK(geo_location_service_move(service, outside, 0.0, &point, &details) == POLYGLUE_CONVERSION_FAILED);
    polyglue_error_details_destroy(details);
    details = NULL;

    /* The adapter rejects a result outside the map. */
    CHECK(geo_location_service_move(service, start, 111000.0 * 81.0, &point, &details) == POLYGLUE_CONVERSION_FAILED);
    polyglue_error_details_destroy(details);

    Outcome last = {0, POLYGLUE_OK, {0.0, 0.0}};
    CHECK(geo_location_service_last_start_completion(context, service, located, &last) == POLYGLUE_OK);
    CHECK(last.calls == 1 && last.status == POLYGLUE_CONVERSION_FAILED);

    CHECK(geo_location_service_move(service, start, 0.0, &point, NULL) == POLYGLUE_OK);
    last.calls = 0;
    CHECK(geo_location_service_last_start_completion(context, service, located, &last) == POLYGLUE_OK);
    CHECK(last.calls == 1 && last.status == POLYGLUE_OK && last.point.latitude == 10.0);

    CHECK(polyglue_provider_release(service) == POLYGLUE_OK);
    puts("geo external type check passed");
    return 0;
}
