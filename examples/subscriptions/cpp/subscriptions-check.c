#include <polyglue/async.h>
#include <polyglue/executor.h>
#include <polyglue/service.h>
#include <stdio.h>
#include <stdlib.h>
#include <subscriptions/battery-listener.h>
#include <subscriptions/battery-monitor.h>
#include <subscriptions/battery-subscription.h>
#include <subscriptions/level-auditor.h>
#include <subscriptions/level-check.h>
#include <subscriptions/level-feed.h>
#include <subscriptions/level-listener.h>
#include <subscriptions/level-mark.h>
#include <subscriptions/level-meter.h>
#include <subscriptions/level-unit.h>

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

static polyglue_status record_level(void* cookie, int32_t level, polyglue_error_details** details) {
    level_recorder* recorder = cookie;

    if (recorder->count == 4) {
        return polyglue_fail(POLYGLUE_INVALID_ARGUMENT, polyglue_text("The recorder is full"), details);
    }

    recorder->levels[recorder->count++] = level;
    return POLYGLUE_OK;
}

static void destroy_recorder(void* cookie) {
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

static polyglue_token listen(level_recorder* recorder) {
    polyglue_token listener = POLYGLUE_TOKEN_INIT;
    CHECK(subscriptions_battery_listener_implement(record_level, recorder, destroy_recorder, NULL, &listener, NULL) == POLYGLUE_OK);
    return listener;
}

/* Keeps every level it receives. A holding listener answers only when the check calls answer. */
typedef struct held_listener {
    int32_t levels[4];
    int count;
    int holds;
    int refuses;
    int destroyed;
    polyglue_completion completion;
} held_listener;

/* The next level can arrive before the completion returns, so the completion of this one is read first. */
static void answer(const held_listener* listener) {
    const polyglue_completion completion = listener->completion;

    if (listener->refuses) {
        CHECK(polyglue_async_fail(completion, POLYGLUE_PROVIDER_FAILED, polyglue_text("The listener is full"), NULL) == POLYGLUE_OK);
    } else {
        CHECK(polyglue_async_complete(completion, NULL, 0, NULL) == POLYGLUE_OK);
    }

    CHECK(polyglue_async_end(completion, NULL) == POLYGLUE_OK);
}

static polyglue_status receive_level(void* cookie, int32_t level, polyglue_completion completion, polyglue_error_details** details) {
    held_listener* listener = cookie;

    if (listener->count == 4) {
        return polyglue_fail(POLYGLUE_INVALID_ARGUMENT, polyglue_text("The listener keeps four levels"), details);
    }

    listener->levels[listener->count++] = level;
    listener->completion = completion;

    if (!listener->holds) {
        answer(listener);
    }

    return POLYGLUE_OK;
}

static void destroy_held(void* cookie) {
    held_listener* listener = cookie;
    ++listener->destroyed;
}

/* Without a scope the listener belongs to the C code of the app. */
static polyglue_token hear(held_listener* listener, const polyglue_token* scope) {
    static const subscriptions_level_listener_table table = {receive_level};
    polyglue_token self = POLYGLUE_TOKEN_INIT;
    CHECK(subscriptions_level_listener_implement(&table, listener, destroy_held, scope, &self, NULL) == POLYGLUE_OK);
    return self;
}

/* Reads the result of an operation that already ended. */
static void finish(polyglue_token operation, void* result, uint64_t size, polyglue_status expected) {
    CHECK(polyglue_async_take(operation, result, size, NULL, NULL) == expected);
    CHECK(polyglue_async_operation_release(operation, NULL) == POLYGLUE_OK);
}

static void set_listener(polyglue_token feed, polyglue_token listener) {
    polyglue_token operation = POLYGLUE_TOKEN_INIT;
    CHECK(subscriptions_level_feed_set_listener(feed, &listener, &operation, NULL) == POLYGLUE_OK);
    finish(operation, NULL, 0, POLYGLUE_OK);
}

static polyglue_token subscribe(polyglue_token feed, polyglue_token listener) {
    polyglue_token operation = POLYGLUE_TOKEN_INIT;
    polyglue_token subscription = POLYGLUE_TOKEN_INIT;
    CHECK(subscriptions_level_feed_subscribe(feed, listener, &operation, NULL) == POLYGLUE_OK);
    finish(operation, &subscription, sizeof(subscription), POLYGLUE_OK);
    return subscription;
}

static polyglue_token publish(polyglue_token feed, int32_t level) {
    polyglue_token operation = POLYGLUE_TOKEN_INIT;
    CHECK(subscriptions_level_feed_publish(feed, level, &operation, NULL) == POLYGLUE_OK);
    return operation;
}

/* The feed sends the second level only after every listener answered the first one, so a slow C listener loses nothing. A listener that fails does not take the level from the other. */
static void deliver_in_order(void) {
    held_listener slow = {.holds = 1};
    held_listener quick = {0};
    polyglue_token feed = POLYGLUE_TOKEN_INIT;
    int32_t delivered = 0;
    CHECK(subscriptions_level_feed_create(4, &feed, NULL) == POLYGLUE_OK);

    const polyglue_token slowListener = hear(&slow, NULL);
    const polyglue_token quickListener = hear(&quick, NULL);
    set_listener(feed, slowListener);
    const polyglue_token subscription = subscribe(feed, quickListener);

    const polyglue_token first = publish(feed, 1);
    const polyglue_token second = publish(feed, 2);
    CHECK(slow.count == 1 && quick.count == 0);
    answer(&slow);
    CHECK(slow.count == 2 && quick.count == 1);
    answer(&slow);
    finish(first, &delivered, sizeof(delivered), POLYGLUE_OK);
    CHECK(delivered == 2);
    finish(second, &delivered, sizeof(delivered), POLYGLUE_OK);
    CHECK(delivered == 2);
    CHECK(slow.levels[0] == 1 && slow.levels[1] == 2 && quick.levels[0] == 1 && quick.levels[1] == 2);

    slow.holds = 0;
    slow.refuses = 1;
    finish(publish(feed, 3), &delivered, sizeof(delivered), POLYGLUE_PROVIDER_FAILED);
    CHECK(slow.count == 3 && quick.count == 3 && quick.levels[2] == 3);

    polyglue_token closed = POLYGLUE_TOKEN_INIT;
    CHECK(subscriptions_level_feed_close(feed, &closed, NULL) == POLYGLUE_OK);
    finish(closed, NULL, 0, POLYGLUE_OK);
    CHECK(polyglue_provider_release(subscription, NULL) == POLYGLUE_OK);
    CHECK(polyglue_provider_release(feed, NULL) == POLYGLUE_OK);
    CHECK(polyglue_provider_release(slowListener, NULL) == POLYGLUE_OK);
    CHECK(polyglue_provider_release(quickListener, NULL) == POLYGLUE_OK);
    CHECK(slow.destroyed == 1 && quick.destroyed == 1);
}

static uint8_t on_any_thread(void* cookie) {
    (void)cookie;
    return 1;
}

/* A language that closes while the feed still holds its listener makes the publish fail, and the other listener still receives the level. */
static void deliver_after_a_language_closed(void) {
    const polyglue_executor executor = {{POLYGLUE_ABI_VERSION, sizeof(polyglue_executor)}, NULL, on_any_thread, NULL};
    held_listener closed = {0};
    held_listener quick = {0};
    polyglue_token context = POLYGLUE_TOKEN_INIT;
    polyglue_token language = POLYGLUE_TOKEN_INIT;
    polyglue_token feed = POLYGLUE_TOKEN_INIT;
    int32_t delivered = 0;
    CHECK(polyglue_runtime_context(&context, NULL) == POLYGLUE_OK);
    CHECK(polyglue_context_attach(context, &executor, POLYGLUE_ENTRY_ANY_THREAD, &language, NULL) == POLYGLUE_OK);
    CHECK(subscriptions_level_feed_create(4, &feed, NULL) == POLYGLUE_OK);

    const polyglue_token closedListener = hear(&closed, &language);
    const polyglue_token quickListener = hear(&quick, NULL);
    set_listener(feed, closedListener);
    const polyglue_token subscription = subscribe(feed, quickListener);
    CHECK(polyglue_attachment_close(language, NULL) == POLYGLUE_DRAIN_PENDING);

    finish(publish(feed, 1), &delivered, sizeof(delivered), POLYGLUE_PROVIDER_FAILED);
    CHECK(closed.count == 0 && quick.count == 1 && quick.levels[0] == 1);

    CHECK(polyglue_provider_release(subscription, NULL) == POLYGLUE_OK);
    CHECK(polyglue_provider_release(feed, NULL) == POLYGLUE_OK);
    CHECK(polyglue_provider_release(closedListener, NULL) == POLYGLUE_OK);
    CHECK(polyglue_provider_release(quickListener, NULL) == POLYGLUE_OK);
    CHECK(closed.destroyed == 1 && quick.destroyed == 1);
    CHECK(polyglue_attachment_close(language, NULL) == POLYGLUE_OK);
}

/* Finds the levels up to its limit safe, and counts what it was asked. */
typedef struct level_limit {
    int32_t limit;
    int asked;
    int destroyed;
} level_limit;

static polyglue_status check_level(void* cookie, int32_t level, polyglue_completion completion, polyglue_error_details** details) {
    level_limit* limit = cookie;
    const uint8_t safe = level <= limit->limit;
    ++limit->asked;
    CHECK(polyglue_async_complete(completion, &safe, sizeof(safe), NULL) == POLYGLUE_OK);
    return polyglue_async_end(completion, details);
}

static void destroy_limit(void* cookie) {
    level_limit* limit = cookie;
    ++limit->destroyed;
}

/* C passes an async callback to the meter and asks one that the meter returns. */
static void check_levels(void) {
    level_limit limit = {2, 0, 0};
    CHECK(SUBSCRIPTIONS_LEVEL_UNIT_PERCENT.size == 1 && SUBSCRIPTIONS_LEVEL_UNIT_PERCENT.data[0] == '%');
    CHECK(SUBSCRIPTIONS_LEVEL_MARK_UNKNOWN == -1 && SUBSCRIPTIONS_LEVEL_MARK_PERCENT == -100 && SUBSCRIPTIONS_LEVEL_MARK_STRICT == 1);
    CHECK(SUBSCRIPTIONS_LEVEL_AUDITOR_FIRST_LEVEL == 1 && SUBSCRIPTIONS_LEVEL_METER_LAST_LEVEL == 100);
    polyglue_token meter = POLYGLUE_TOKEN_INIT;
    polyglue_token check = POLYGLUE_TOKEN_INIT;
    polyglue_token returned = POLYGLUE_TOKEN_INIT;
    polyglue_token operation = POLYGLUE_TOKEN_INIT;
    int32_t safe = 0;
    uint8_t found = 1;
    CHECK(subscriptions_level_meter_create(&meter, NULL) == POLYGLUE_OK);
    CHECK(subscriptions_level_check_implement(check_level, &limit, destroy_limit, NULL, &check, NULL) == POLYGLUE_OK);
    CHECK(subscriptions_level_meter_measure(meter, 4, check, &operation, NULL) == POLYGLUE_OK);
    finish(operation, &safe, sizeof(safe), POLYGLUE_OK);
    CHECK(safe == 2 && limit.asked == 4);
    CHECK(polyglue_provider_release(check, NULL) == POLYGLUE_OK);
    CHECK(limit.destroyed == 1);

    operation = (polyglue_token){0};
    CHECK(subscriptions_level_meter_limit(meter, 1, &returned, NULL) == POLYGLUE_OK);
    CHECK(subscriptions_level_check_call(returned, 2, &operation, NULL) == POLYGLUE_OK);
    finish(operation, &found, sizeof(found), POLYGLUE_OK);
    CHECK(found == 0);
    CHECK(polyglue_provider_release(returned, NULL) == POLYGLUE_OK);
    CHECK(polyglue_provider_release(meter, NULL) == POLYGLUE_OK);
}

/* The slot keeps only the last listener, each subscription is independent and closing the monitor ends them all. The monitor releases every C listener it retained exactly once. */
int main(void) {
    polyglue_token monitor = POLYGLUE_TOKEN_INIT;
    level_recorder first = {{0}, 0, 0};
    level_recorder second = {{0}, 0, 0};
    level_recorder alpha = {{0}, 0, 0};
    level_recorder beta = {{0}, 0, 0};
    CHECK(subscriptions_battery_monitor_create(&monitor, NULL) == POLYGLUE_OK);

    const polyglue_token firstListener = listen(&first);
    const polyglue_token secondListener = listen(&second);
    CHECK(subscriptions_battery_monitor_set_listener(monitor, &firstListener, NULL) == POLYGLUE_OK);
    CHECK(report(monitor, 10) == 1);
    CHECK(subscriptions_battery_monitor_set_listener(monitor, &secondListener, NULL) == POLYGLUE_OK);
    CHECK(report(monitor, 20) == 1);
    CHECK(first.count == 1 && first.levels[0] == 10 && second.count == 1 && second.levels[0] == 20);
    CHECK(subscriptions_battery_monitor_set_listener(monitor, NULL, NULL) == POLYGLUE_OK);
    CHECK(subscriptions_battery_monitor_set_listener(monitor, NULL, NULL) == POLYGLUE_OK);
    CHECK(report(monitor, 30) == 0);

    const polyglue_token alphaListener = listen(&alpha);
    const polyglue_token betaListener = listen(&beta);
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
    deliver_in_order();
    deliver_after_a_language_closed();
    check_levels();
    puts("C listeners and subscriptions passed");
    return 0;
}
