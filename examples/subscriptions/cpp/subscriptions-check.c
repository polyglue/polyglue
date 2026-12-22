#include <stdio.h>
#include <stdlib.h>

#include "subscriptions.h"

#define CHECK(condition)                                                            \
    do {                                                                            \
        if (!(condition)) {                                                         \
            fprintf(stderr, "Check failed at line %d: %s\n", __LINE__, #condition); \
            abort();                                                                \
        }                                                                           \
    } while (0)

typedef struct level_recorder {
    int32_t levels[4];
    int count;
    int destroyed;
} level_recorder;

static polyglue_status POLYGLUE_CALL record_level(void* cookie, int32_t level, polyglue_error_details** details) {
    (void)details;
    level_recorder* recorder = cookie;

    if (recorder->count == 4) {
        return POLYGLUE_INVALID_ARGUMENT;
    }

    recorder->levels[recorder->count++] = level;
    return POLYGLUE_OK;
}

static void POLYGLUE_CALL destroy_recorder(void* cookie) {
    level_recorder* recorder = cookie;
    ++recorder->destroyed;
}

static int32_t report(polyglue_token monitor, int32_t level) {
    int32_t delivered = -1;
    CHECK(subscriptions_battery_monitor_report(monitor, level, &delivered, NULL) == POLYGLUE_OK);
    return delivered;
}

static uint8_t active(polyglue_token subscription) {
    uint8_t result = 2;
    CHECK(subscriptions_battery_subscription_active(subscription, &result, NULL) == POLYGLUE_OK);
    return result;
}

static polyglue_token listen(polyglue_token context, level_recorder* recorder) {
    static const subscriptions_battery_listener_table table = {{POLYGLUE_ABI_VERSION, sizeof(subscriptions_battery_listener_table)}, record_level};
    polyglue_token listener = POLYGLUE_TOKEN_INIT;
    CHECK(subscriptions_battery_listener_bind(context, &table, recorder, destroy_recorder, &listener) == POLYGLUE_OK);
    return listener;
}

/* The slot keeps only the last listener, each subscription is independent and closing the monitor ends them all. The monitor releases every C listener it retained exactly once. */
int main(void) {
    polyglue_token context = POLYGLUE_TOKEN_INIT;
    polyglue_token monitor = POLYGLUE_TOKEN_INIT;
    level_recorder first = {{0}, 0, 0};
    level_recorder second = {{0}, 0, 0};
    level_recorder alpha = {{0}, 0, 0};
    level_recorder beta = {{0}, 0, 0};
    CHECK(polyglue_runtime_context(&context, NULL) == POLYGLUE_OK);
    CHECK(subscriptions_battery_monitor_create(&monitor, NULL) == POLYGLUE_OK);

    polyglue_token firstListener = listen(context, &first);
    polyglue_token secondListener = listen(context, &second);
    CHECK(subscriptions_battery_monitor_set_listener(monitor, subscriptions_optional_battery_listener_some(firstListener), NULL) == POLYGLUE_OK);
    CHECK(report(monitor, 10) == 1);
    CHECK(subscriptions_battery_monitor_set_listener(monitor, subscriptions_optional_battery_listener_some(secondListener), NULL) == POLYGLUE_OK);
    CHECK(report(monitor, 20) == 1);
    CHECK(first.count == 1 && first.levels[0] == 10 && second.count == 1 && second.levels[0] == 20);
    CHECK(subscriptions_battery_monitor_set_listener(monitor, subscriptions_optional_battery_listener_none(), NULL) == POLYGLUE_OK);
    CHECK(subscriptions_battery_monitor_set_listener(monitor, subscriptions_optional_battery_listener_none(), NULL) == POLYGLUE_OK);
    CHECK(report(monitor, 30) == 0);

    polyglue_token alphaListener = listen(context, &alpha);
    polyglue_token betaListener = listen(context, &beta);
    polyglue_token one = POLYGLUE_TOKEN_INIT;
    polyglue_token two = POLYGLUE_TOKEN_INIT;
    CHECK(subscriptions_battery_monitor_subscribe(monitor, alphaListener, &one, NULL) == POLYGLUE_OK);
    CHECK(subscriptions_battery_monitor_subscribe(monitor, betaListener, &two, NULL) == POLYGLUE_OK);
    CHECK(report(monitor, 40) == 2);
    CHECK(subscriptions_battery_subscription_cancel(one, NULL) == POLYGLUE_OK);
    CHECK(subscriptions_battery_subscription_cancel(one, NULL) == POLYGLUE_OK);
    CHECK(active(one) == 0 && active(two) == 1);
    CHECK(report(monitor, 50) == 1);
    CHECK(alpha.count == 1 && alpha.levels[0] == 40 && beta.count == 2 && beta.levels[1] == 50);

    CHECK(subscriptions_battery_monitor_close(monitor, NULL) == POLYGLUE_OK);
    CHECK(active(two) == 0);
    CHECK(report(monitor, 60) == 0 && beta.count == 2);

    CHECK(polyglue_provider_release(firstListener, NULL) == POLYGLUE_OK);
    CHECK(polyglue_provider_release(secondListener, NULL) == POLYGLUE_OK);
    CHECK(polyglue_provider_release(alphaListener, NULL) == POLYGLUE_OK);
    CHECK(polyglue_provider_release(betaListener, NULL) == POLYGLUE_OK);
    CHECK(polyglue_provider_release(one, NULL) == POLYGLUE_OK);
    CHECK(polyglue_provider_release(two, NULL) == POLYGLUE_OK);
    CHECK(polyglue_provider_release(monitor, NULL) == POLYGLUE_OK);
    CHECK(first.destroyed == 1 && second.destroyed == 1 && alpha.destroyed == 1 && beta.destroyed == 1);
    puts("C listeners and subscriptions passed");
    return 0;
}
