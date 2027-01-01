#include "tour-caller.h"

#include <polyglue/async.h>
#include <polyglue/service.h>
#include <polyglue/stream.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <tour/address-value.h>
#include <tour/editor.h>
#include <tour/found.h>
#include <tour/guide.h>
#include <tour/mover.h>
#include <tour/position-value.h>
#include <tour/renamer.h>
#include <tour/stop.h>
#include <tour/trip.h>
#include <tour/watcher.h>

#define CHECK(condition)                                                            \
    do {                                                                            \
        if (!(condition)) {                                                         \
            fprintf(stderr, "Check failed at line %d: %s\n", __LINE__, #condition); \
            abort();                                                                \
        }                                                                           \
    } while (0)

#define HOME "home street, with a name that does not fit in a small string"
#define WORK "work street, with a name that does not fit in a small string"
#define LABEL "a label that does not fit in a small string"
#define BEYOND_THE_RIVER ", on the other side of the river"

static int is_text(polyglue_bytes_view view, const char* expected) {
    return view.size == strlen(expected) && memcmp(view.data, expected, (size_t)view.size) == 0;
}

static tour_address_value address(const char* street) {
    static polyglue_bytes_view label;
    label = polyglue_text(LABEL);
    const tour_address_value value = {polyglue_text(street), {&label, 1}};
    return value;
}

static int is_address(tour_address_value value, const char* street, uint64_t labels) {
    const polyglue_bytes_view* items = value.labels.items;
    return is_text(value.street, street) && value.labels.count == labels && is_text(items[labels - 1], LABEL);
}

/* A trip returns with one more stop at the first address, on the other side of the river. */
static void check_trip(tour_trip trip) {
    const tour_stop* stops = trip.stops.items;
    CHECK(is_text(trip.name, "Ann") && trip.stops.count == 3);
    CHECK(is_address(stops[0].address, HOME, 1) && stops[1].position.latitude == 3.0 && stops[1].position.longitude == 4.0);
    CHECK(is_address(stops[2].address, HOME BEYOND_THE_RIVER, 2));
    CHECK(trip.home != NULL && is_address(*trip.home, HOME, 1));
}

static void check_values(polyglue_token guide) {
    const tour_address_value home = address(HOME);
    polyglue_token owner = POLYGLUE_TOKEN_INIT;
    tour_address_value echoed = {{NULL, 0}, {NULL, 0}};
    CHECK(tour_guide_echo(guide, home, &echoed, &owner, NULL) == POLYGLUE_OK && is_address(echoed, HOME, 1));
    polyglue_value_clear(&owner);

    const tour_stop stops[2] = {{{1.0, 2.0}, home}, {{3.0, 4.0}, address(WORK)}};
    const tour_trip trip = {polyglue_text("Ann"), {stops, 2}, &home};
    tour_trip planned = {{NULL, 0}, {NULL, 0}, NULL};
    CHECK(tour_guide_plan(guide, trip, &planned, &owner, NULL) == POLYGLUE_OK);
    check_trip(planned);
    polyglue_value_clear(&owner);

    polyglue_token operation = POLYGLUE_TOKEN_INIT;
    CHECK(tour_guide_later(guide, trip, &operation, NULL) == POLYGLUE_OK);
    CHECK(polyglue_async_take(operation, &planned, sizeof(planned), &owner, NULL) == POLYGLUE_OK);
    CHECK(polyglue_async_operation_release(operation, NULL) == POLYGLUE_OK);
    check_trip(planned);
    polyglue_value_clear(&owner);

    const tour_found place = {TOUR_FOUND_PLACE, &home};
    tour_found found = {TOUR_FOUND_NOTHING, NULL};
    CHECK(tour_guide_find(guide, place, &found, &owner, NULL) == POLYGLUE_OK);
    CHECK(found.tag == TOUR_FOUND_PLACE && is_address(*(const tour_address_value*)found.value, HOME, 1));
    polyglue_value_clear(&owner);

    const polyglue_bytes_view key = polyglue_text("home");
    const polyglue_map addresses = {&key, &home, 1};
    const polyglue_map nowhere = {NULL, NULL, 0};
    polyglue_result checked = {0, NULL};
    CHECK(tour_guide_check(guide, addresses, &checked, &owner, NULL) == POLYGLUE_OK);
    CHECK(checked.failed == 0 && is_address(*(const tour_address_value*)checked.value, HOME, 1));
    polyglue_value_clear(&owner);
    CHECK(tour_guide_check(guide, nowhere, &checked, &owner, NULL) == POLYGLUE_OK);
    CHECK(checked.failed == 1 && is_text(*(const polyglue_bytes_view*)checked.value, "nobody lives at a street that is not in the map"));
    polyglue_value_clear(&owner);
}

/* Moves one degree north, which leaves the map at the pole. */
static polyglue_status move_north(void* cookie, tour_position_value position, tour_address_value seen, polyglue_reply* reply, polyglue_error_details** details) {
    (void)cookie;
    CHECK(is_address(seen, HOME, 1));
    position.latitude += 1.0;
    return polyglue_submit(reply, &position, sizeof(position), details);
}

/* Takes the last street as the new name, or gives none without an address. */
static polyglue_status take_street(void* cookie, polyglue_bytes_view name, polyglue_list addresses, polyglue_reply* reply, polyglue_error_details** details) {
    (void)cookie;
    (void)name;
    const tour_address_value* items = addresses.items;
    const polyglue_bytes_view* renamed = addresses.count > 0 ? &items[addresses.count - 1].street : NULL;
    return polyglue_submit(reply, &renamed, sizeof(renamed), details);
}

static polyglue_status turn_stop(void* cookie, tour_stop stop, polyglue_reply* reply, polyglue_error_details** details) {
    (void)cookie;
    const tour_stop turned = {{stop.position.longitude, stop.position.latitude}, stop.address};
    return polyglue_submit(reply, &turned, sizeof(turned), details);
}

static void check_callbacks(polyglue_token guide) {
    const tour_address_value addresses[2] = {address(HOME), address(WORK)};
    const tour_position_value start = {1.0, 2.0};
    const tour_position_value pole = {90.0, 2.0};
    polyglue_token owner = POLYGLUE_TOKEN_INIT;
    polyglue_token mover = POLYGLUE_TOKEN_INIT;
    polyglue_token renamer = POLYGLUE_TOKEN_INIT;
    tour_watcher watcher = {POLYGLUE_TOKEN_INIT};
    CHECK(tour_mover_implement(move_north, NULL, NULL, NULL, &mover, NULL) == POLYGLUE_OK);
    CHECK(tour_renamer_implement(take_street, NULL, NULL, NULL, &renamer, NULL) == POLYGLUE_OK);
    CHECK(tour_editor_implement(turn_stop, NULL, NULL, NULL, &watcher.onStop, NULL) == POLYGLUE_OK);

    tour_position_value moved = {0.0, 0.0};
    CHECK(tour_guide_move(guide, mover, start, addresses[0], &moved, NULL) == POLYGLUE_OK && moved.latitude == 2.0 && moved.longitude == 2.0);

    /* The adapter rejects the position the callback answers with. */
    CHECK(tour_guide_move(guide, mover, pole, addresses[0], &moved, NULL) == POLYGLUE_CONVERSION_FAILED && moved.latitude == 2.0);

    const polyglue_list lived = {addresses, 2};
    const polyglue_list none = {NULL, 0};
    const polyglue_bytes_view* renamed = NULL;
    CHECK(tour_guide_relabel(guide, renamer, polyglue_text("Ann"), lived, &renamed, &owner, NULL) == POLYGLUE_OK && renamed != NULL && is_text(*renamed, WORK));
    polyglue_value_clear(&owner);
    CHECK(tour_guide_relabel(guide, renamer, polyglue_text("Ann"), none, &renamed, &owner, NULL) == POLYGLUE_OK && renamed == NULL);
    polyglue_value_clear(&owner);

    /* The guide returns a callback of its own, and gives back the one a record keeps. */
    const tour_stop stop = {{5.0, 6.0}, addresses[0]};
    const tour_stop outside = {{100.0, 0.0}, addresses[0]};
    tour_stop edited = {{0.0, 0.0}, {{NULL, 0}, {NULL, 0}}};
    polyglue_token editor = POLYGLUE_TOKEN_INIT;
    CHECK(tour_guide_editor(guide, &editor, NULL) == POLYGLUE_OK);
    CHECK(tour_editor_call(editor, stop, &edited, &owner, NULL) == POLYGLUE_OK);
    CHECK(edited.position.latitude == 5.0 && is_address(edited.address, HOME BEYOND_THE_RIVER, 2));
    polyglue_value_clear(&owner);
    CHECK(tour_editor_call(editor, outside, &edited, &owner, NULL) == POLYGLUE_CONVERSION_FAILED);
    polyglue_provider_clear(&editor);

    tour_watcher kept = {POLYGLUE_TOKEN_INIT};
    polyglue_token keptOwner = POLYGLUE_TOKEN_INIT;
    CHECK(tour_guide_watch(guide, watcher, &kept, &keptOwner, NULL) == POLYGLUE_OK);
    CHECK(tour_editor_call(kept.onStop, stop, &edited, &owner, NULL) == POLYGLUE_OK);
    CHECK(edited.position.latitude == 6.0 && edited.position.longitude == 5.0 && is_address(edited.address, HOME, 1));
    polyglue_value_clear(&owner);
    polyglue_value_clear(&keptOwner);

    CHECK(polyglue_provider_release(watcher.onStop, NULL) == POLYGLUE_OK);
    CHECK(polyglue_provider_release(renamer, NULL) == POLYGLUE_OK);
    CHECK(polyglue_provider_release(mover, NULL) == POLYGLUE_OK);
}

/* Waits for the next item of a stream, which a thread of the guide sends soon. */
static polyglue_status take_next(polyglue_token subscription, uint8_t* present, void* item, uint64_t size, polyglue_token* owner) {
    CHECK(polyglue_stream_request(subscription, 1, NULL) == POLYGLUE_OK);

    for (;;) {
        const polyglue_status status = polyglue_stream_take(subscription, present, item, size, owner, NULL);

        if (status != POLYGLUE_NOT_READY) {
            return status;
        }
    }
}

static polyglue_token subscribe(polyglue_token source) {
    polyglue_token subscription = POLYGLUE_TOKEN_INIT;
    CHECK(polyglue_stream_subscribe(source, &subscription, NULL) == POLYGLUE_OK);
    CHECK(polyglue_stream_release(source, NULL) == POLYGLUE_OK);
    return subscription;
}

/* The fourth position of the route is outside the map, so its adapter rejects it when it crosses. */
static void check_streams(polyglue_token guide) {
    polyglue_token source = POLYGLUE_TOKEN_INIT;
    CHECK(tour_guide_route(guide, 4, &source, NULL) == POLYGLUE_OK);
    polyglue_token route = subscribe(source);
    tour_position_value position = {0.0, 0.0};
    uint8_t present = 0;

    for (int index = 0; index < 3; ++index) {
        CHECK(take_next(route, &present, &position, sizeof(position), NULL) == POLYGLUE_OK && present == 1);
        CHECK(position.latitude == index * 45.0 && position.longitude == 0.5);
    }

    CHECK(take_next(route, &present, &position, sizeof(position), NULL) == POLYGLUE_CONVERSION_FAILED && position.latitude == 90.0);
    polyglue_stream_clear(&route);

    const tour_address_value home = address(HOME);
    const polyglue_list addresses = {&home, 1};
    tour_address_value reached = {{NULL, 0}, {NULL, 0}};
    polyglue_token owner = POLYGLUE_TOKEN_INIT;
    source = (polyglue_token)POLYGLUE_TOKEN_INIT;
    CHECK(tour_guide_visited(guide, addresses, &source, NULL) == POLYGLUE_OK);
    polyglue_token visited = subscribe(source);
    CHECK(take_next(visited, &present, &reached, sizeof(reached), &owner) == POLYGLUE_OK && present == 1);
    CHECK(is_address(reached, HOME BEYOND_THE_RIVER, 2));
    polyglue_value_clear(&owner);
    CHECK(take_next(visited, &present, &reached, sizeof(reached), &owner) == POLYGLUE_OK && present == 0);
    polyglue_stream_clear(&visited);
}

/* An argument an adapter rejects fails the call at any depth. */
static void check_rejections(polyglue_token guide) {
    const tour_address_value nowhere = address("");
    const tour_stop stop = {{1.0, 2.0}, nowhere};
    const tour_trip trip = {polyglue_text("Ann"), {&stop, 1}, NULL};
    tour_address_value echoed = {{NULL, 0}, {NULL, 0}};
    tour_trip planned = {{NULL, 0}, {NULL, 0}, NULL};
    polyglue_token owner = POLYGLUE_TOKEN_INIT;
    CHECK(tour_guide_echo(guide, nowhere, &echoed, &owner, NULL) == POLYGLUE_CONVERSION_FAILED);
    CHECK(tour_guide_plan(guide, trip, &planned, &owner, NULL) == POLYGLUE_CONVERSION_FAILED);
    CHECK(polyglue_value_is_empty(owner) && echoed.street.data == NULL && planned.stops.count == 0);
}

void tour_caller_run(void) {
    polyglue_token guide = POLYGLUE_TOKEN_INIT;
    CHECK(polyglue_service_get(polyglue_service("tour.Guide"), &guide, NULL) == POLYGLUE_OK);
    check_values(guide);
    check_callbacks(guide);
    check_streams(guide);
    check_rejections(guide);
    CHECK(polyglue_provider_release(guide, NULL) == POLYGLUE_OK);
}
