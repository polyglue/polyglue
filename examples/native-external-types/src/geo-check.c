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

/* C taps a marker of the app through its interface, because it uses the representation of every external type. */
static void check_markers(void) {
    const polyglue_bytes_view title = {(const uint8_t*)"Tower", 5};
    const polyglue_bytes_view untitled = {(const uint8_t*)"", 0};
    polyglue_token board = {0};
    CHECK(geo_marker_board_create(&board, NULL) == POLYGLUE_OK);

    polyglue_token tower = {0};
    CHECK(geo_marker_board_landmark(board, title, &tower, NULL) == POLYGLUE_OK);

    int32_t taps = 0;
    CHECK(geo_marker_handle_tap(tower, &taps, NULL) == POLYGLUE_OK && taps == 1);

    polyglue_token placed = {0};
    CHECK(geo_marker_board_place(board, tower, &placed, NULL) == POLYGLUE_OK);
    CHECK(geo_marker_handle_tap(placed, &taps, NULL) == POLYGLUE_OK && taps == 2);

    /* The adapter rejects a marker without a title. */
    polyglue_token nameless = {0};
    CHECK(geo_marker_board_landmark(board, untitled, &nameless, NULL) == POLYGLUE_CONVERSION_FAILED);

    CHECK(polyglue_provider_release(placed, NULL) == POLYGLUE_OK);
    CHECK(polyglue_provider_release(tower, NULL) == POLYGLUE_OK);
    CHECK(polyglue_provider_release(board, NULL) == POLYGLUE_OK);
}

int main(void) {
    polyglue_token context = POLYGLUE_TOKEN_INIT;
    polyglue_token service = POLYGLUE_TOKEN_INIT;
    geo_geo_point_value point = {0.0, 0.0};
    polyglue_error_details* details = NULL;

    CHECK(polyglue_runtime_context(&context, NULL) == POLYGLUE_OK);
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

    /* A record and a variant carry the point through the same adapter. */
    geo_stop_owned stop = {POLYGLUE_TOKEN_INIT, {0.0, 0.0}};
    CHECK(geo_location_service_stop(service, (polyglue_bytes_view){(const uint8_t*)"home", 4}, &stop, NULL) == POLYGLUE_OK);
    CHECK(stop.point.latitude == 10.0 && stop.point.longitude == 20.0);
    geo_stop_owned_clear(&stop);

    geo_found found;
    const geo_stop south = {{(const uint8_t*)"port", 4}, {-10.0, 30.0}};
    CHECK(geo_location_service_visit(service, south, &found, NULL) == POLYGLUE_OK);
    CHECK(found.tag == GEO_FOUND_PLACE && found.payload.place.latitude == -10.0 && found.payload.place.longitude == 30.0);

    const geo_stop north = {{(const uint8_t*)"hill", 4}, {10.0, 30.0}};
    CHECK(geo_location_service_visit(service, north, &found, NULL) == POLYGLUE_OK);
    CHECK(found.tag == GEO_FOUND_NOTHING);

    /* The adapter rejects a point outside the map inside a record. */
    const geo_stop lost = {{(const uint8_t*)"lost", 4}, {0.0, 181.0}};
    details = NULL;
    CHECK(geo_location_service_visit(service, lost, &found, &details) == POLYGLUE_CONVERSION_FAILED);
    polyglue_error_details_destroy(details);

    /* A list and an optional carry each point through the adapter. */
    const geo_geo_point_value points[] = {{12.0, 1.0}, {-12.0, 2.0}, {-30.0, 3.0}};
    const geo_list_external_geo_geo_point trail = {points, 3};
    geo_optional_external_geo_geo_point_owned nearest = {0, 0, {0.0, 0.0}};
    CHECK(geo_location_service_nearest(service, trail, &nearest, NULL) == POLYGLUE_OK);
    CHECK(nearest.present == 1 && nearest.value.latitude == -12.0 && nearest.value.longitude == 2.0);
    geo_optional_external_geo_geo_point_owned_clear(&nearest);

    const geo_list_external_geo_geo_point northOnly = {points, 1};
    CHECK(geo_location_service_nearest(service, northOnly, &nearest, NULL) == POLYGLUE_OK);
    CHECK(nearest.present == 0);
    geo_optional_external_geo_geo_point_owned_clear(&nearest);

    /* The adapter rejects a point outside the map inside a list. */
    const geo_geo_point_value broken[] = {{-12.0, 2.0}, {-95.0, 0.0}};
    const geo_list_external_geo_geo_point lostTrail = {broken, 2};
    details = NULL;
    CHECK(geo_location_service_nearest(service, lostTrail, &nearest, &details) == POLYGLUE_CONVERSION_FAILED);
    polyglue_error_details_destroy(details);
    geo_optional_external_geo_geo_point_owned_clear(&nearest);

    /* A distance crosses as a plain double, directly, in a record and as an optional value. */
    const geo_optional_external_geo_distance detour = {1, 250.0};
    geo_leg_owned leg = {0};
    double meters = 0.0;
    CHECK(geo_location_service_leg(service, 1000.0, detour, &leg, NULL) == POLYGLUE_OK);
    CHECK(leg.length == 1000.0 && leg.detour.present == 1 && leg.detour.value == 250.0);
    geo_leg_owned_clear(&leg);

    const geo_leg route = {1000.0, detour};
    CHECK(geo_location_service_remaining(service, route, 400.0, &meters, NULL) == POLYGLUE_OK);
    CHECK(meters == 850.0);
    CHECK(geo_location_service_walked(service, &meters, NULL) == POLYGLUE_OK);
    CHECK(meters == 0.0);

    /* The adapter rejects a negative argument and a negative result. */
    details = NULL;
    CHECK(geo_location_service_remaining(service, route, -1.0, &meters, &details) == POLYGLUE_CONVERSION_FAILED);
    polyglue_error_details_destroy(details);
    details = NULL;
    CHECK(geo_location_service_remaining(service, route, 2000.0, &meters, &details) == POLYGLUE_CONVERSION_FAILED);
    polyglue_error_details_destroy(details);

    CHECK(polyglue_provider_release(service, NULL) == POLYGLUE_OK);
    check_markers();
    puts("geo external type check passed");
    return 0;
}
