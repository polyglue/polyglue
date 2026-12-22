#include "c-checks.h"
#include "c-host.h"
#include "c-model-equality.h"
#include "c-objects.h"

/* Fails the case unless the condition holds. */
#define C_REQUIRE(condition, id, usage)               \
    do {                                              \
        if (!(condition)) {                           \
            return fail(run, id, usage, POLYGLUE_OK); \
        }                                             \
    } while (0)

/* The objects of one run. The run releases all of them, also after a failure. */
typedef struct c_objects {
    polyglue_token own;
    polyglue_token other;
    polyglue_token named;
    polyglue_token created;
    polyglue_token second;
    polyglue_token createdNamed;
    polyglue_token echoed;
    polyglue_token step;
    polyglue_token createdStep;
    polyglue_token text;
} c_objects;

static int says(c_objects* objects, polyglue_status status, const char* expected) {
    const int same = status == POLYGLUE_OK && c_same_text(objects->text, polyglue_error_text(expected));
    polyglue_value_clear(&objects->text);
    return same;
}

static int adds(polyglue_token counter, int32_t amount, int32_t expected) {
    int32_t total = 0;
    return pairs_counter_add(counter, amount, &total, NULL) == POLYGLUE_OK && total == expected;
}

static int echoes(const c_run* run, c_objects* objects, polyglue_token counter) {
    polyglue_provider_clear(&objects->echoed);
    return pairs_object_partner_echo_counter(run->partner, counter, &objects->echoed, NULL) == POLYGLUE_OK;
}

/* The caller implements these counters and the partner uses them. */
static polyglue_status verify_own_objects(const c_run* run, c_objects* objects) {
    c_counter* own = NULL;
    c_counter* other = NULL;
    c_counter* named = NULL;
    C_EXPECT(c_counter_create(polyglue_error_text("till"), 5, &objects->own, &own));
    C_EXPECT(c_counter_create(polyglue_error_text("door"), 50, &objects->other, &other));
    C_EXPECT(c_named_create(polyglue_error_text("desk"), polyglue_error_text("Ana"), &objects->named, &named));
    C_REQUIRE(says(objects, pairs_object_partner_use_counter(run->partner, objects->own, 2, &objects->text, NULL), "till:7"), "interfaces.interface.both-directions", "input-output");
    C_REQUIRE(own->total == 7 && other->total == 50, "interfaces.interface.identity", "input-output");
    C_REQUIRE(echoes(run, objects, objects->own) && adds(objects->echoed, 3, 10) && own->total == 10 && other->total == 50, "interfaces.interface.identity", "round-trip");
    C_REQUIRE(says(objects, pairs_object_partner_use_named(run->partner, objects->named, 4, &objects->text, NULL), "desk:Ana:4") && named->total == 4, "interfaces.interface.inheritance", "input-output");
    return POLYGLUE_OK;
}

/* The partner implements these counters and the caller uses them. */
static polyglue_status verify_created_objects(const c_run* run, c_objects* objects) {
    C_EXPECT(pairs_object_partner_create_counter(run->partner, polyglue_error_text("one"), 1, &objects->created, NULL));
    C_EXPECT(pairs_object_partner_create_counter(run->partner, polyglue_error_text("two"), 100, &objects->second, NULL));
    C_REQUIRE(says(objects, pairs_counter_label(objects->created, &objects->text, NULL), "one") && says(objects, pairs_counter_label(objects->second, &objects->text, NULL), "two"), "interfaces.interface.factory", "input-output");
    C_REQUIRE(adds(objects->created, 1, 2) && adds(objects->second, 1, 101) && adds(objects->created, 1, 3), "interfaces.interface.multiple-objects", "input-output");
    C_REQUIRE(echoes(run, objects, objects->created) && adds(objects->echoed, 1, 4) && adds(objects->created, 1, 5), "interfaces.interface.factory", "round-trip");
    C_REQUIRE(echoes(run, objects, objects->second) && adds(objects->echoed, 1, 102) && adds(objects->created, 1, 6), "interfaces.interface.multiple-objects", "round-trip");
    C_REQUIRE(says(objects, pairs_object_partner_use_counter(run->partner, objects->created, 4, &objects->text, NULL), "one:10") && adds(objects->created, 1, 11), "interfaces.interface.both-directions", "round-trip");
    return POLYGLUE_OK;
}

/* A derived counter returns as its base, and the base still offers the derived interface. */
static polyglue_status verify_inheritance(const c_run* run, c_objects* objects) {
    const polyglue_contract_id contract = pairs_named_counter_contract();
    const uint32_t size = (uint32_t)sizeof(pairs_named_counter_table);
    C_EXPECT(pairs_object_partner_create_named(run->partner, polyglue_error_text("safe"), polyglue_error_text("Bia"), &objects->createdNamed, NULL));
    polyglue_provider_clear(&objects->echoed);
    C_EXPECT(pairs_object_partner_echo_named(run->partner, objects->createdNamed, &objects->echoed, NULL));
    C_REQUIRE(adds(objects->echoed, 6, 6) && adds(objects->createdNamed, 1, 7), "interfaces.interface.inheritance", "round-trip");
    C_REQUIRE(polyglue_provider_supports(objects->echoed, contract, size, NULL) == POLYGLUE_OK && polyglue_provider_supports(objects->created, contract, size, NULL) != POLYGLUE_OK, "interfaces.interface.inheritance", "round-trip");
    C_REQUIRE(says(objects, pairs_named_counter_owner(objects->echoed, &objects->text, NULL), "Bia"), "interfaces.interface.inheritance", "round-trip");
    return POLYGLUE_OK;
}

static polyglue_status verify_callbacks(const c_run* run, c_objects* objects) {
    static const char* const usage = "callback-and-stream";
    c_step* step = NULL;
    int32_t answer = 0;
    uint8_t refused = 0;
    C_EXPECT(c_step_create(10, &objects->step, &step));
    C_REQUIRE(pairs_object_partner_call_scoped(run->partner, objects->step, &answer, NULL) == POLYGLUE_OK && answer == 36 && step->calls == 3, "callbacks.callback.scoped", usage);
    C_REQUIRE(pairs_object_partner_refuses_late_step(run->partner, &refused, NULL) == POLYGLUE_OK && refused == 1 && step->calls == 3, "callbacks.callback.scoped", usage);
    C_EXPECT(passed(run, "callbacks.callback.scoped", usage));
    C_EXPECT(pairs_object_partner_keep(run->partner, objects->step, NULL));
    C_REQUIRE(pairs_object_partner_call_kept(run->partner, 7, &answer, NULL) == POLYGLUE_OK && answer == 17 && step->calls == 4, "callbacks.callback.retained", usage);
    C_EXPECT(pairs_object_partner_forget(run->partner, NULL));
    C_REQUIRE(pairs_object_partner_call_kept(run->partner, 7, &answer, NULL) != POLYGLUE_OK && step->calls == 4, "callbacks.callback.retained", usage);
    C_EXPECT(passed(run, "callbacks.callback.retained", usage));
    refused = 0;
    C_REQUIRE(pairs_object_partner_call_once(run->partner, objects->step, 1, &refused, NULL) == POLYGLUE_OK && refused == 1 && step->calls == 5, "callbacks.callback.one-shot", usage);
    C_EXPECT(passed(run, "callbacks.callback.one-shot", usage));
    C_REQUIRE(pairs_object_partner_call_from_thread(run->partner, objects->step, 8, &answer, NULL) == POLYGLUE_OK && answer == 18 && step->calls == 6 && !c_thread_same(step->thread, c_thread_current()), "callbacks.callback.thread-affinity", usage);
    C_EXPECT(passed(run, "callbacks.callback.thread-affinity", usage));
    C_EXPECT(pairs_object_partner_create_step(run->partner, 20, &objects->createdStep, NULL));
    C_REQUIRE(pairs_step_invoke(objects->createdStep, 2, &answer, NULL) == POLYGLUE_OK && answer == 22, "callbacks.callback.return-values", usage);
    C_REQUIRE(pairs_object_partner_call_scoped(run->partner, objects->createdStep, &answer, NULL) == POLYGLUE_OK && answer == 66, "callbacks.callback.return-values", usage);
    return passed(run, "callbacks.callback.return-values", usage);
}

static polyglue_status verify_objects(const c_run* run, c_objects* objects) {
    static const char* const ids[] = {"interfaces.interface.identity", "interfaces.interface.multiple-objects", "interfaces.interface.inheritance", "interfaces.interface.factory", "interfaces.interface.both-directions"};
    C_EXPECT(verify_own_objects(run, objects));
    C_EXPECT(verify_created_objects(run, objects));
    C_EXPECT(verify_inheritance(run, objects));

    for (size_t index = 0; index < C_COUNT(ids); ++index) {
        C_EXPECT(passed(run, ids[index], "input-output"));
        C_EXPECT(passed(run, ids[index], "round-trip"));
    }

    return verify_callbacks(run, objects);
}

polyglue_status c_host_verify_objects(polyglue_token partner, const char* provider, char* message, size_t size) {
    const c_run run = {partner, provider, message, size};
    c_objects objects;
    memset(&objects, 0, sizeof(objects));
    const polyglue_status status = verify_objects(&run, &objects);
    polyglue_token* const owners[] = {&objects.own, &objects.other, &objects.named, &objects.created, &objects.second, &objects.createdNamed, &objects.echoed, &objects.step, &objects.createdStep};

    for (size_t index = 0; index < C_COUNT(owners); ++index) {
        polyglue_provider_clear(owners[index]);
    }

    return status;
}
