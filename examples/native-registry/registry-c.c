#include <stdio.h>
#include <stdlib.h>

#include "polyglue-native.h"

#define CHECK(condition)                                            \
    do {                                                            \
        if (!(condition)) {                                         \
            fprintf(stderr, "Check failed at line %d\n", __LINE__); \
            abort();                                                \
        }                                                           \
    } while (0)

typedef struct battery_device {
    int32_t level;
    int destroyed;
} battery_device;

typedef struct battery_watcher {
    int signals;
    int destroyed;
} battery_watcher;

static polyglue_status POLYGLUE_CALL device_name(void* cookie, polyglue_submit_polyglue_devices_call_device_service_device_name submit, void* resultCookie, polyglue_error_details** details) {
    (void)details;

    static const uint8_t name[] = "c device";
    (void)cookie;
    return submit(resultCookie, (polyglue_bytes_view){name, sizeof(name) - 1});
}

static polyglue_status POLYGLUE_CALL battery_level(void* cookie, int32_t* result, polyglue_error_details** details) {
    (void)details;

    *result = ((battery_device*)cookie)->level;
    return POLYGLUE_OK;
}

static void POLYGLUE_CALL destroy_device(void* cookie) {
    ++((battery_device*)cookie)->destroyed;
}

static void POLYGLUE_CALL battery_changed(void* data) {
    ++((battery_watcher*)data)->signals;
}

static void POLYGLUE_CALL watcher_released(void* data) {
    ++((battery_watcher*)data)->destroyed;
}

static const polyglue_devices_interface_device_service_table device_table = {{POLYGLUE_ABI_VERSION, sizeof(polyglue_devices_interface_device_service_table)}, device_name, battery_level};

int main(void) {
    const polyglue_service_key key = polyglue_devices_interface_device_service_service_key();
    polyglue_token context = {{0, 0}, 0, 0};
    polyglue_token owner = {{0, 0}, 0, 0};
    polyglue_token device = {{0, 0}, 0, 0};
    polyglue_token observation = {{0, 0}, 0, 0};
    battery_device battery = {90, 0};
    battery_watcher watcher = {0, 0};
    polyglue_notification notification = {&watcher, battery_changed, watcher_released};
    int32_t level = 0;

    CHECK(polyglue_runtime_context(&context) == POLYGLUE_OK);
    CHECK(polyglue_service_observe(context, key, &notification, &observation) == POLYGLUE_OK);
    CHECK(polyglue_service_get(key, &device) == POLYGLUE_OK);
    CHECK(polyglue_devices_call_device_service_battery_level(device, &level, NULL) == POLYGLUE_MISSING_SERVICE);

    CHECK(polyglue_devices_interface_device_service_bind(context, &device_table, &battery, destroy_device, &owner) == POLYGLUE_OK);
    CHECK(polyglue_service_set(key, owner) == POLYGLUE_OK);
    CHECK(polyglue_provider_release(owner) == POLYGLUE_OK);
    CHECK(watcher.signals == 1);
    CHECK(polyglue_devices_call_device_service_battery_level(device, &level, NULL) == POLYGLUE_OK && level == 90);

    battery.level = 60;
    CHECK(polyglue_service_notify(key) == POLYGLUE_OK && watcher.signals == 2);
    CHECK(polyglue_devices_call_device_service_battery_level(device, &level, NULL) == POLYGLUE_OK && level == 60);

    CHECK(polyglue_service_clear(key) == POLYGLUE_OK && battery.destroyed == 1 && watcher.signals == 3);
    CHECK(polyglue_service_observation_close(observation) == POLYGLUE_OK && watcher.destroyed == 1);
    CHECK(polyglue_provider_release(device) == POLYGLUE_OK);
    puts("C service slots passed");
    return 0;
}
