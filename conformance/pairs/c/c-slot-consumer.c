#include <polyglue/executor.h>

#include "c-checks.h"
#include "c-clerk.h"
#include "c-host.h"
#include "c-model-equality.h"
#include "c-thread.h"

static const char* const c_slot_usage = "input-output";

/* The signals that the observation counted. The lock guards it, because a signal runs on the thread that changed the slot. */
static c_lock lock = C_LOCK_INIT;
static int signals = 0;

/* The attachment of C and the clerk that it called before another host detached. */
static polyglue_token attachment;
static polyglue_token met_clerk;

static void POLYGLUE_CALL count_signal(void* data) {
    (void)data;
    c_lock_enter(&lock);
    ++signals;
    c_lock_leave(&lock);
}

static void POLYGLUE_CALL forget_observer(void* data) {
    (void)data;
}

static int signal_count(void) {
    c_lock_enter(&lock);
    const int count = signals;
    c_lock_leave(&lock);
    return count;
}

static int signaled_after(int count) {
    for (int patience = 10000; patience > 0 && signal_count() == count; --patience) {
        c_thread_pause();
    }

    return signal_count() > count;
}

/* Calls the clerk in the slot and compares its name. An empty slot gives its own status. */
static polyglue_status call_clerk(polyglue_token clerk, const char* host, int number, int* same) {
    char expected[32];
    polyglue_token name = POLYGLUE_TOKEN_INIT;
    const polyglue_status status = pairs_clerk_name(clerk, &name, NULL);
    *same = 0;

    if (status != POLYGLUE_OK) {
        return status;
    }

    snprintf(expected, sizeof(expected), "%s:%d", host, number);

    *same = c_same_text(name, polyglue_error_text(expected));
    polyglue_value_clear(&name);
    return POLYGLUE_OK;
}

static int is_empty(polyglue_token clerk) {
    uint8_t present = 1;
    int same = 0;
    return polyglue_service_contains(pairs_clerk_service_key(), &present, NULL) == POLYGLUE_OK && !present && call_clerk(clerk, "", 0, &same) == POLYGLUE_MISSING_SERVICE;
}

static int holds(polyglue_token clerk, const char* host, int number) {
    uint8_t present = 0;
    int same = 0;
    return polyglue_service_contains(pairs_clerk_service_key(), &present, NULL) == POLYGLUE_OK && present && call_clerk(clerk, host, number, &same) == POLYGLUE_OK && same;
}

static polyglue_status finish(const c_run* run, int same, const char* name) {
    return same ? passed(run, name, c_slot_usage) : fail(run, name, c_slot_usage, POLYGLUE_OK);
}

polyglue_status c_host_verify_slots(polyglue_token partner, const char* provider, char* message, size_t size) {
    const polyglue_service_key key = pairs_clerk_service_key();
    const c_run entry = {partner, provider, message, size};
    const c_run* const run = &entry;
    polyglue_token context = POLYGLUE_TOKEN_INIT;
    polyglue_token clerk = POLYGLUE_TOKEN_INIT;
    polyglue_token observation = POLYGLUE_TOKEN_INIT;
    polyglue_notification notification = {&signals, count_signal, forget_observer};
    C_EXPECT(polyglue_runtime_context(&context, NULL));
    C_EXPECT(polyglue_service_clear(key, NULL));
    C_EXPECT(polyglue_service_get(key, &clerk, NULL));
    C_EXPECT(finish(run, is_empty(clerk), "services.slot.missing-service"));
    C_EXPECT(polyglue_service_observe(context, key, &notification, &observation, NULL));
    int count = signal_count();
    C_EXPECT(pairs_slot_partner_set_clerk(partner, 1, NULL));
    int observed = signaled_after(count);
    C_EXPECT(finish(run, holds(clerk, provider, 1), "services.slot.set"));
    count = signal_count();
    C_EXPECT(pairs_slot_partner_notify_clerk(partner, NULL));
    observed = observed && signaled_after(count);
    C_EXPECT(pairs_slot_partner_set_clerk(partner, 2, NULL));
    C_EXPECT(finish(run, holds(clerk, provider, 2), "services.slot.replace"));
    C_EXPECT(polyglue_service_observation_close(observation, NULL));
    count = signal_count();
    C_EXPECT(pairs_slot_partner_clear_clerk(partner, NULL));
    C_EXPECT(finish(run, observed && signal_count() == count, "services.slot.observe"));
    const int cleared = is_empty(clerk);
    polyglue_provider_release(clerk, NULL);
    return finish(run, cleared, "services.slot.clear");
}

static uint8_t POLYGLUE_CALL is_current(void* cookie) {
    (void)cookie;
    return 1;
}

static polyglue_status POLYGLUE_CALL reject_task(void* cookie, polyglue_task task) {
    (void)cookie;
    (void)task;
    return POLYGLUE_SCHEDULER_REJECTED;
}

polyglue_status c_host_attach(void) {
    const polyglue_executor executor = {{POLYGLUE_ABI_VERSION, sizeof(polyglue_executor)}, NULL, is_current, reject_task, NULL};
    polyglue_token context = POLYGLUE_TOKEN_INIT;
    C_EXPECT(polyglue_runtime_context(&context, NULL));
    C_EXPECT(polyglue_context_attach(context, &executor, POLYGLUE_ENTRY_ANY_THREAD, &attachment, NULL));
    return c_clerk_set(attachment, 9);
}

polyglue_status c_host_detach(void) {
    const polyglue_token empty = POLYGLUE_TOKEN_INIT;
    polyglue_status status = polyglue_attachment_close(attachment, NULL);

    if (status == POLYGLUE_DRAIN_PENDING) {
        status = polyglue_attachment_await_closed(attachment, 10000, NULL);
    }

    C_EXPECT(status);
    C_EXPECT(polyglue_attachment_release(attachment, NULL));
    attachment = empty;
    return POLYGLUE_OK;
}

polyglue_status c_host_meet_clerk(const char* provider) {
    C_EXPECT(polyglue_service_get(pairs_clerk_service_key(), &met_clerk, NULL));
    return holds(met_clerk, provider, 9) ? POLYGLUE_OK : POLYGLUE_PROVIDER_FAILED;
}

polyglue_status c_host_miss_clerk(const char* provider, char* message, size_t size) {
    const polyglue_token empty = POLYGLUE_TOKEN_INIT;
    const c_run run = {met_clerk, provider, message, size};
    const int missing = is_empty(met_clerk);
    polyglue_provider_release(met_clerk, NULL);
    met_clerk = empty;
    return finish(&run, missing, "services.slot.host-detach");
}
