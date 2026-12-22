#include "readings-c.h"

#include <stdatomic.h>
#include <string.h>

#include "telemetry.h"

static polyglue_token readings = POLYGLUE_TOKEN_INIT;
static uint32_t readingsReceived = 0;
static atomic_int readingsResult = -1;

int check_c_unit_offer(void) {
    polyglue_token context = POLYGLUE_TOKEN_INIT;
    polyglue_token producer = POLYGLUE_TOKEN_INIT;
    polyglue_token source = POLYGLUE_TOKEN_INIT;

    if (polyglue_runtime_context(&context, NULL) != POLYGLUE_OK || polyglue_stream_create(context, 1, &producer, &source, NULL) != POLYGLUE_OK) {
        return 1;
    }

    int failures = 0;
    failures += telemetry_stream_unit_offer(producer, 9) != POLYGLUE_INVALID_ARGUMENT;
    failures += polyglue_stream_release(producer, NULL) != POLYGLUE_OK;
    failures += polyglue_stream_release(source, NULL) != POLYGLUE_OK;
    return failures == 0 ? 0 : 1;
}

static void POLYGLUE_CALL forget_readings(void *data) {
    (void)data;
}

/* Takes every reading that has arrived, then asks the stream to call again once, on the thread that sends the next reading or ends the stream. */
static void POLYGLUE_CALL read_readings(void *data) {
    polyglue_token *subscription = data;
    telemetry_stream_reading_event event;

    while (telemetry_stream_reading_take(*subscription, &event) == POLYGLUE_OK) {
        if (event.kind == POLYGLUE_STREAM_END) {
            const int ended = event.status == POLYGLUE_OK && readingsReceived == 5 ? 0 : 1;
            telemetry_stream_reading_event_clear(&event);
            polyglue_stream_clear(subscription);
            atomic_store(&readingsResult, ended);
            return;
        }

        const int ordered = event.value.sensor == readingsReceived;
        telemetry_stream_reading_event_clear(&event);

        if (!ordered) {
            polyglue_stream_clear(subscription);
            atomic_store(&readingsResult, 1);
            return;
        }

        readingsReceived += 1;
    }

    polyglue_notification wake = {subscription, read_readings, forget_readings};

    if (polyglue_stream_watch(*subscription, &wake, NULL) != POLYGLUE_OK) {
        polyglue_stream_clear(subscription);
        atomic_store(&readingsResult, 1);
    }
}

int check_c_readings_start(void) {
    polyglue_token sensor = POLYGLUE_TOKEN_INIT;
    polyglue_token source = POLYGLUE_TOKEN_INIT;

    if (polyglue_service_get(telemetry_sensor_service_key(), &sensor, NULL) != POLYGLUE_OK) {
        return 1;
    }

    const polyglue_status called = telemetry_sensor_readings(sensor, 5, &source, NULL);
    polyglue_provider_clear(&sensor);

    if (called != POLYGLUE_OK || polyglue_stream_subscribe(source, &readings, NULL) != POLYGLUE_OK) {
        polyglue_stream_clear(&source);
        return 1;
    }

    polyglue_stream_clear(&source);

    if (polyglue_stream_request(readings, 5, NULL) != POLYGLUE_OK) {
        polyglue_stream_clear(&readings);
        return 1;
    }

    read_readings(&readings);
    return 0;
}

int check_c_readings_result(void) {
    return atomic_load(&readingsResult);
}

int check_c_broken(void) {
    polyglue_token sensor = POLYGLUE_TOKEN_INIT;
    polyglue_token source = POLYGLUE_TOKEN_INIT;
    polyglue_token subscription = POLYGLUE_TOKEN_INIT;
    telemetry_stream_unit_event event;

    if (polyglue_service_get(telemetry_sensor_service_key(), &sensor, NULL) != POLYGLUE_OK) {
        return 1;
    }

    const polyglue_status called = telemetry_sensor_broken(sensor, &source, NULL);
    polyglue_provider_clear(&sensor);
    const polyglue_status subscribed = called == POLYGLUE_OK ? polyglue_stream_subscribe(source, &subscription, NULL) : called;
    polyglue_stream_clear(&source);

    if (subscribed != POLYGLUE_OK || telemetry_stream_unit_take(subscription, &event) != POLYGLUE_OK) {
        polyglue_stream_clear(&subscription);
        return 1;
    }

    /* A failed end owns the details its producer published until the event is cleared. */
    const polyglue_bytes_view message = polyglue_error_details_message(event.details);
    const int failed = event.kind == POLYGLUE_STREAM_END && event.status == POLYGLUE_PROVIDER_FAILED && message.size == 18 && memcmp(message.data, "the sensor is gone", 18) == 0;
    telemetry_stream_unit_event_clear(&event);
    polyglue_stream_clear(&subscription);
    return failed ? 0 : 1;
}
