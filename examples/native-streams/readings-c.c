#include "readings-c.h"

#include <polyglue/error-details.h>
#include <polyglue/service.h>
#include <polyglue/stream.h>
#include <stdatomic.h>
#include <string.h>
#include <telemetry/reading.h>
#include <telemetry/sensor.h>
#include <telemetry/unit.h>

static polyglue_token readings = POLYGLUE_TOKEN_INIT;
static uint32_t readingsReceived = 0;
static atomic_int readingsResult = -1;

/* A sensor in C that streams only units. Its cookie receives the producer of the stream. */
static polyglue_status refuse_readings(void* cookie, int32_t count, polyglue_reply* reply, polyglue_error_details** details) {
    (void)cookie;
    (void)count;
    (void)reply;
    return polyglue_fail(POLYGLUE_UNSUPPORTED_CAPABILITY, polyglue_text("This sensor has no readings"), details);
}

static polyglue_status refuse_ticks(void* cookie, polyglue_reply* reply, polyglue_error_details** details) {
    (void)cookie;
    (void)reply;
    return polyglue_fail(POLYGLUE_UNSUPPORTED_CAPABILITY, polyglue_text("This sensor has no ticks"), details);
}

static polyglue_status refuse_sum(void* cookie, int64_t limit, polyglue_token ticker, polyglue_reply* reply, polyglue_error_details** details) {
    (void)cookie;
    (void)limit;
    (void)ticker;
    (void)reply;
    return polyglue_fail(POLYGLUE_UNSUPPORTED_CAPABILITY, polyglue_text("This sensor sums nothing"), details);
}

static polyglue_status open_units(void* cookie, polyglue_reply* reply, polyglue_error_details** details) {
    polyglue_token* producer = cookie;
    polyglue_token context = POLYGLUE_TOKEN_INIT;
    polyglue_token source = POLYGLUE_TOKEN_INIT;
    polyglue_status status = polyglue_runtime_context(&context, details);

    if (status == POLYGLUE_OK) {
        status = polyglue_stream_create(context, 1, producer, &source, details);
    }

    /* The source moves to the reader. */
    return status == POLYGLUE_OK ? polyglue_submit(reply, &source, sizeof(source), details) : status;
}

int check_c_unit_offer(void) {
    static const telemetry_sensor_table table = {refuse_readings, refuse_ticks, open_units, refuse_sum};
    const telemetry_unit undeclared = 9;
    const telemetry_unit celsius = TELEMETRY_UNIT_CELSIUS;
    polyglue_token producer = POLYGLUE_TOKEN_INIT;
    polyglue_token sensor = POLYGLUE_TOKEN_INIT;
    polyglue_token source = POLYGLUE_TOKEN_INIT;
    polyglue_token subscription = POLYGLUE_TOKEN_INIT;
    telemetry_unit unit = 0;
    uint8_t present = 0;

    if (telemetry_sensor_implement(&table, &producer, NULL, NULL, &sensor, NULL) != POLYGLUE_OK || telemetry_sensor_broken(sensor, &source, NULL) != POLYGLUE_OK) {
        polyglue_provider_clear(&sensor);
        return 1;
    }

    int failures = 0;
    failures += polyglue_stream_subscribe(source, &subscription, NULL) != POLYGLUE_OK;
    failures += polyglue_stream_request(subscription, 1, NULL) != POLYGLUE_OK;
    failures += polyglue_stream_offer(producer, &undeclared, sizeof(undeclared), NULL) != POLYGLUE_INVALID_DESCRIPTOR;
    failures += polyglue_stream_offer(producer, &celsius, sizeof(celsius), NULL) != POLYGLUE_OK;
    failures += polyglue_stream_end(producer, POLYGLUE_OK, NULL) != POLYGLUE_OK;
    failures += polyglue_stream_take(subscription, &present, &unit, sizeof(unit), NULL, NULL) != POLYGLUE_OK || !present || unit != TELEMETRY_UNIT_CELSIUS;
    failures += polyglue_stream_take(subscription, &present, &unit, sizeof(unit), NULL, NULL) != POLYGLUE_OK || present;
    failures += polyglue_stream_release(subscription, NULL) != POLYGLUE_OK;
    failures += polyglue_stream_release(source, NULL) != POLYGLUE_OK;
    failures += polyglue_stream_release(producer, NULL) != POLYGLUE_OK;
    failures += polyglue_provider_release(sensor, NULL) != POLYGLUE_OK;
    return failures == 0 ? 0 : 1;
}

/* A notification needs a destroy function, and this one owns nothing, because the subscription is static. */
static void forget_readings(void* data) {
    (void)data;
}

static void finish_readings(polyglue_token* subscription, int result) {
    polyglue_stream_clear(subscription);
    atomic_store(&readingsResult, result);
}

/* Takes every reading that has arrived, then asks the stream to call again once, on the thread that sends the next reading or ends the stream. */
static void read_readings(void* data) {
    polyglue_token* subscription = data;
    telemetry_reading reading;
    uint8_t present = 0;
    polyglue_status taken = polyglue_stream_take(*subscription, &present, &reading, sizeof(reading), NULL, NULL);

    while (taken == POLYGLUE_OK && present && reading.sensor == readingsReceived) {
        readingsReceived += 1;
        taken = polyglue_stream_take(*subscription, &present, &reading, sizeof(reading), NULL, NULL);
    }

    if (taken != POLYGLUE_NOT_READY) {
        finish_readings(subscription, taken == POLYGLUE_OK && !present && readingsReceived == 5 ? 0 : 1);
        return;
    }

    polyglue_notification wake = {subscription, read_readings, forget_readings};

    if (polyglue_stream_watch(*subscription, &wake, NULL) != POLYGLUE_OK) {
        finish_readings(subscription, 1);
    }
}

int check_c_readings_start(void) {
    polyglue_token sensor = POLYGLUE_TOKEN_INIT;
    polyglue_token source = POLYGLUE_TOKEN_INIT;

    if (polyglue_service_get(polyglue_service("telemetry.Sensor"), &sensor, NULL) != POLYGLUE_OK) {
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
    static const char expected[] = "the sensor is gone";
    polyglue_token sensor = POLYGLUE_TOKEN_INIT;
    polyglue_token source = POLYGLUE_TOKEN_INIT;
    polyglue_token subscription = POLYGLUE_TOKEN_INIT;
    polyglue_error_details* details = NULL;
    telemetry_unit unit = 0;
    uint8_t present = 0;

    if (polyglue_service_get(polyglue_service("telemetry.Sensor"), &sensor, NULL) != POLYGLUE_OK) {
        return 1;
    }

    const polyglue_status called = telemetry_sensor_broken(sensor, &source, NULL);
    polyglue_provider_clear(&sensor);
    const polyglue_status subscribed = called == POLYGLUE_OK ? polyglue_stream_subscribe(source, &subscription, NULL) : called;
    polyglue_stream_clear(&source);

    if (subscribed != POLYGLUE_OK) {
        return 1;
    }

    const polyglue_status taken = polyglue_stream_take(subscription, &present, &unit, sizeof(unit), NULL, &details);
    int failed = 0;

    if (taken == POLYGLUE_PROVIDER_FAILED && details != NULL) {
        const polyglue_bytes_view message = polyglue_error_details_message(details);
        failed = message.size == strlen(expected) && memcmp(message.data, expected, strlen(expected)) == 0;
    }

    polyglue_error_details_destroy(details);
    polyglue_stream_clear(&subscription);
    return failed ? 0 : 1;
}
