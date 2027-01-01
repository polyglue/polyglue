#include <geo/found.h>
#include <geo/geo-point-value.h>
#include <geo/leg.h>
#include <geo/location-service.h>
#include <geo/marker-board.h>
#include <geo/marker-handle.h>
#include <geo/stop.h>
#include <polyglue/async.h>
#include <polyglue/value.h>
#include <stdio.h>
#include <stdlib.h>

#define CHECK(condition)                                                            \
    do {                                                                            \
        if (!(condition)) {                                                         \
            fprintf(stderr, "Check failed at line %d: %s\n", __LINE__, #condition); \
            abort();                                                                \
        }                                                                           \
    } while (0)

/* The last point of the service, whose operation finishes inside its start. */
static polyglue_status read_last(polyglue_token service, geo_geo_point_value* point) {
    polyglue_token operation = POLYGLUE_TOKEN_INIT;
    CHECK(geo_location_service_last(service, &operation, NULL) == POLYGLUE_OK);
    const polyglue_status status = polyglue_async_take(operation, point, sizeof(*point), NULL, NULL);
    CHECK(polyglue_async_operation_release(operation, NULL) == POLYGLUE_OK);
    return status;
}

static void check_points(polyglue_token service) {
    geo_geo_point_value point = {0.0, 0.0};
    CHECK(geo_location_service_current(service, &point, NULL) == POLYGLUE_OK);
    CHECK(point.latitude == -23.5 && point.longitude == -46.6);

    const geo_geo_point_value start = {10.0, 20.0};
    CHECK(geo_location_service_move(service, start, 111000.0, &point, NULL) == POLYGLUE_OK);
    CHECK(point.latitude == 11.0 && point.longitude == 20.0);

    /* The adapter rejects an argument and a result outside the map, and the call fails with a conversion error. */
    const geo_geo_point_value outside = {91.0, 0.0};
    CHECK(geo_location_service_move(service, outside, 0.0, &point, NULL) == POLYGLUE_CONVERSION_FAILED);
    CHECK(geo_location_service_move(service, start, 111000.0 * 81.0, &point, NULL) == POLYGLUE_CONVERSION_FAILED);
    CHECK(read_last(service, &point) == POLYGLUE_CONVERSION_FAILED && point.latitude == 11.0);

    CHECK(geo_location_service_move(service, start, 0.0, &point, NULL) == POLYGLUE_OK);
    CHECK(read_last(service, &point) == POLYGLUE_OK && point.latitude == 10.0);
}

/* A record and a variant carry the point through the same adapter. */
static void check_stops(polyglue_token service) {
    polyglue_token owner = POLYGLUE_TOKEN_INIT;
    geo_stop stop = {{NULL, 0}, {0.0, 0.0}};
    CHECK(geo_location_service_stop(service, polyglue_text("home"), &stop, &owner, NULL) == POLYGLUE_OK);
    CHECK(stop.name.size == 4 && stop.point.latitude == 10.0 && stop.point.longitude == 20.0);
    polyglue_value_clear(&owner);

    geo_found found = {GEO_FOUND_NOTHING, NULL};
    const geo_stop south = {polyglue_text("port"), {-10.0, 30.0}};
    CHECK(geo_location_service_visit(service, south, &found, &owner, NULL) == POLYGLUE_OK && found.tag == GEO_FOUND_PLACE);
    const geo_geo_point_value* place = found.value;
    CHECK(place->latitude == -10.0 && place->longitude == 30.0);
    polyglue_value_clear(&owner);

    const geo_stop north = {polyglue_text("hill"), {10.0, 30.0}};
    CHECK(geo_location_service_visit(service, north, &found, &owner, NULL) == POLYGLUE_OK && found.tag == GEO_FOUND_NOTHING);
    polyglue_value_clear(&owner);

    const geo_stop lost = {polyglue_text("lost"), {0.0, 181.0}};
    CHECK(geo_location_service_visit(service, lost, &found, &owner, NULL) == POLYGLUE_CONVERSION_FAILED);
}

/* A list and an optional value carry each point through the adapter. */
static void check_trails(polyglue_token service) {
    const geo_geo_point_value points[] = {{12.0, 1.0}, {-12.0, 2.0}, {-30.0, 3.0}};
    const polyglue_list trail = {points, 3};
    const polyglue_list north = {points, 1};
    const geo_geo_point_value* nearest = NULL;
    polyglue_token owner = POLYGLUE_TOKEN_INIT;
    CHECK(geo_location_service_nearest(service, trail, &nearest, &owner, NULL) == POLYGLUE_OK);
    CHECK(nearest != NULL && nearest->latitude == -12.0 && nearest->longitude == 2.0);
    polyglue_value_clear(&owner);
    CHECK(geo_location_service_nearest(service, north, &nearest, &owner, NULL) == POLYGLUE_OK && nearest == NULL);
    polyglue_value_clear(&owner);

    const geo_geo_point_value broken[] = {{-12.0, 2.0}, {-95.0, 0.0}};
    const polyglue_list lost = {broken, 2};
    CHECK(geo_location_service_nearest(service, lost, &nearest, &owner, NULL) == POLYGLUE_CONVERSION_FAILED);
}

/* A distance crosses as a plain double, directly, in a record and as an optional value. */
static void check_distances(polyglue_token service) {
    const double detour = 250.0;
    geo_leg leg = {0.0, NULL};
    polyglue_token owner = POLYGLUE_TOKEN_INIT;
    CHECK(geo_location_service_leg(service, 1000.0, &detour, &leg, &owner, NULL) == POLYGLUE_OK);
    CHECK(leg.length == 1000.0 && leg.detour != NULL && *leg.detour == 250.0);
    polyglue_value_clear(&owner);

    const geo_leg route = {1000.0, &detour};
    double meters = 0.0;
    CHECK(geo_location_service_remaining(service, route, 400.0, &meters, NULL) == POLYGLUE_OK && meters == 850.0);
    CHECK(geo_location_service_walked(service, &meters, NULL) == POLYGLUE_OK && meters == 0.0);

    /* The adapter rejects a negative argument and a negative result. */
    CHECK(geo_location_service_remaining(service, route, -1.0, &meters, NULL) == POLYGLUE_CONVERSION_FAILED);
    CHECK(geo_location_service_remaining(service, route, 2000.0, &meters, NULL) == POLYGLUE_CONVERSION_FAILED);
}

/* C taps a marker of the app through its interface, because it uses the representation of every external type. */
static void check_markers(void) {
    polyglue_token board = POLYGLUE_TOKEN_INIT;
    polyglue_token tower = POLYGLUE_TOKEN_INIT;
    polyglue_token placed = POLYGLUE_TOKEN_INIT;
    polyglue_token nameless = POLYGLUE_TOKEN_INIT;
    int32_t taps = 0;
    CHECK(geo_marker_board_create(&board, NULL) == POLYGLUE_OK);
    CHECK(geo_marker_board_landmark(board, polyglue_text("Tower"), &tower, NULL) == POLYGLUE_OK);
    CHECK(geo_marker_handle_tap(tower, &taps, NULL) == POLYGLUE_OK && taps == 1);
    CHECK(geo_marker_board_place(board, tower, &placed, NULL) == POLYGLUE_OK);
    CHECK(geo_marker_handle_tap(placed, &taps, NULL) == POLYGLUE_OK && taps == 2);

    /* The adapter rejects a marker without a title. */
    CHECK(geo_marker_board_landmark(board, polyglue_text(""), &nameless, NULL) == POLYGLUE_CONVERSION_FAILED);

    CHECK(polyglue_provider_release(placed, NULL) == POLYGLUE_OK);
    CHECK(polyglue_provider_release(tower, NULL) == POLYGLUE_OK);
    CHECK(polyglue_provider_release(board, NULL) == POLYGLUE_OK);
}

int main(void) {
    polyglue_token service = POLYGLUE_TOKEN_INIT;
    CHECK(geo_location_service_create(&service, NULL) == POLYGLUE_OK);
    check_points(service);
    check_stops(service);
    check_trails(service);
    check_distances(service);
    CHECK(polyglue_provider_release(service, NULL) == POLYGLUE_OK);
    check_markers();
    puts("geo external type check passed");
    return 0;
}
