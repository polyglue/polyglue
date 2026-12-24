#include <stdio.h>
#include <stdlib.h>

#include "devices.h"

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

static polyglue_status POLYGLUE_CALL device_name(void* cookie, devices_device_service_device_name_submit submit, void* resultCookie, polyglue_error_details** details) {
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

static const devices_device_service_table device_table = {{POLYGLUE_ABI_VERSION, sizeof(devices_device_service_table)}, device_name, battery_level};

/* Closing C ends every ticket C holds, so none of them reaches another language again, and a later use attaches C again. */
static void close_ends_held_tickets(void) {
    const polyglue_service_key key = devices_device_service_service_key();
    polyglue_token attachment = POLYGLUE_TOKEN_INIT;
    polyglue_token context = POLYGLUE_TOKEN_INIT;
    polyglue_token foreign = POLYGLUE_TOKEN_INIT;
    polyglue_token device = POLYGLUE_TOKEN_INIT;
    polyglue_token service = POLYGLUE_TOKEN_INIT;
    polyglue_token later = POLYGLUE_TOKEN_INIT;
    battery_device battery = {70, 0};
    int32_t level = 0;

    /* The device belongs to the context and not to C, as the device of another language does. */
    CHECK(polyglue_runtime_context(&context, NULL) == POLYGLUE_OK);
    CHECK(devices_device_service_bind(context, &device_table, &battery, destroy_device, &foreign) == POLYGLUE_OK);
    CHECK(polyglue_service_set(key, foreign, NULL) == POLYGLUE_OK);

    CHECK(polyglue_runtime_attachment(&attachment, NULL) == POLYGLUE_OK);
    CHECK(polyglue_provider_retain(foreign, &device, NULL) == POLYGLUE_OK && polyglue_attachment_hold(attachment, device, NULL) == POLYGLUE_OK);
    CHECK(polyglue_service_get(key, &service, NULL) == POLYGLUE_OK && polyglue_attachment_hold(attachment, service, NULL) == POLYGLUE_OK);
    CHECK(devices_device_service_battery_level(device, &level, NULL) == POLYGLUE_OK && level == 70);
    CHECK(devices_device_service_battery_level(service, &level, NULL) == POLYGLUE_OK && level == 70);

    level = 0;
    CHECK(polyglue_runtime_attachment_close(0, NULL) == POLYGLUE_OK);
    CHECK(devices_device_service_battery_level(device, &level, NULL) == POLYGLUE_CLOSED_ATTACHMENT && level == 0);
    CHECK(devices_device_service_battery_level(service, &level, NULL) == POLYGLUE_CLOSED_ATTACHMENT && level == 0);

    CHECK(polyglue_runtime_attachment(&attachment, NULL) == POLYGLUE_OK);
    CHECK(polyglue_provider_retain(foreign, &later, NULL) == POLYGLUE_OK && polyglue_attachment_hold(attachment, later, NULL) == POLYGLUE_OK);
    CHECK(devices_device_service_battery_level(later, &level, NULL) == POLYGLUE_OK && level == 70);
    CHECK(devices_device_service_battery_level(device, &level, NULL) == POLYGLUE_CLOSED_ATTACHMENT);

    CHECK(polyglue_provider_release(device, NULL) == POLYGLUE_OK && polyglue_provider_release(service, NULL) == POLYGLUE_OK && polyglue_provider_release(later, NULL) == POLYGLUE_OK);
    CHECK(polyglue_service_clear(key, NULL) == POLYGLUE_OK && polyglue_provider_release(foreign, NULL) == POLYGLUE_OK && battery.destroyed == 1);
    CHECK(polyglue_runtime_attachment_close(0, NULL) == POLYGLUE_OK);
}

int main(void) {
    const polyglue_service_key key = devices_device_service_service_key();
    polyglue_token attachment = POLYGLUE_TOKEN_INIT;
    polyglue_token owner = POLYGLUE_TOKEN_INIT;
    polyglue_token device = POLYGLUE_TOKEN_INIT;
    polyglue_token observation = POLYGLUE_TOKEN_INIT;
    battery_device battery = {90, 0};
    battery_watcher watcher = {0, 0};
    polyglue_notification notification = {&watcher, battery_changed, watcher_released};
    int32_t level = 0;

    CHECK(polyglue_runtime_attachment(&attachment, NULL) == POLYGLUE_OK);
    CHECK(polyglue_service_observe(attachment, key, &notification, &observation, NULL) == POLYGLUE_OK);
    CHECK(polyglue_service_get(key, &device, NULL) == POLYGLUE_OK);
    CHECK(devices_device_service_battery_level(device, &level, NULL) == POLYGLUE_MISSING_SERVICE);

    CHECK(devices_device_service_bind(attachment, &device_table, &battery, destroy_device, &owner) == POLYGLUE_OK);
    CHECK(polyglue_service_set(key, owner, NULL) == POLYGLUE_OK);
    CHECK(polyglue_provider_release(owner, NULL) == POLYGLUE_OK);
    CHECK(watcher.signals == 1);
    CHECK(devices_device_service_battery_level(device, &level, NULL) == POLYGLUE_OK && level == 90);

    battery.level = 60;
    CHECK(polyglue_service_notify(key, NULL) == POLYGLUE_OK && watcher.signals == 2);
    CHECK(devices_device_service_battery_level(device, &level, NULL) == POLYGLUE_OK && level == 60);

    CHECK(polyglue_service_clear(key, NULL) == POLYGLUE_OK && battery.destroyed == 1 && watcher.signals == 3);
    CHECK(polyglue_service_observation_close(observation, NULL) == POLYGLUE_OK && watcher.destroyed == 1);
    CHECK(polyglue_provider_release(device, NULL) == POLYGLUE_OK);
    close_ends_held_tickets();
    puts("C service slots passed");
    return 0;
}
