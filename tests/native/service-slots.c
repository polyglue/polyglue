#include <polyglue/abi.h>
#include <polyglue/executor.h>
#include <polyglue/service.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(condition)    \
    do {                    \
        if (!(condition)) { \
            abort();        \
        }                   \
    } while (0)

typedef struct {
    polyglue_abi_header header;
    polyglue_status(POLYGLUE_CALL* name)(void* cookie, int32_t* out);
} device_table;

typedef struct {
    int32_t name;
    int destroyed;
} device;

static polyglue_status POLYGLUE_CALL read_name(void* cookie, int32_t* out) {
    *out = ((device*)cookie)->name;
    return POLYGLUE_OK;
}

static void POLYGLUE_CALL destroy_device(void* cookie) {
    ++((device*)cookie)->destroyed;
}

static uint8_t POLYGLUE_CALL always_current(void* cookie) {
    (void)cookie;
    return 1;
}

static const device_table table = {{POLYGLUE_ABI_VERSION, sizeof(device_table)}, read_name};

static polyglue_service_key key_named(const char* identity, uint8_t contract) {
    const polyglue_service_key key = {{(const uint8_t*)identity, strlen(identity)}, {{contract}}, sizeof(device_table)};
    return key;
}

static polyglue_token empty_token(void) {
    const polyglue_token token = POLYGLUE_TOKEN_INIT;
    return token;
}

static polyglue_token process_context(void) {
    polyglue_token context = empty_token();
    CHECK(polyglue_runtime_context(&context, NULL) == POLYGLUE_OK);
    return context;
}

static polyglue_token create(polyglue_token scope, device* implementation) {
    const polyglue_provider_descriptor descriptor = {{POLYGLUE_ABI_VERSION, sizeof(polyglue_provider_descriptor)}, {{1}}, &table.header, implementation, destroy_device, 0, NULL};
    polyglue_token owner = empty_token();
    CHECK(polyglue_provider_create(scope, &descriptor, &owner, NULL) == POLYGLUE_OK);
    return owner;
}

static void set(polyglue_service_key key, polyglue_token scope, device* implementation) {
    const polyglue_token owner = create(scope, implementation);
    CHECK(polyglue_service_set(key, owner, NULL) == POLYGLUE_OK);
    CHECK(polyglue_provider_release(owner, NULL) == POLYGLUE_OK);
}

static polyglue_token get(polyglue_service_key key) {
    polyglue_token reference = empty_token();
    CHECK(polyglue_service_get(key, &reference, NULL) == POLYGLUE_OK);
    return reference;
}

static polyglue_status call(polyglue_token reference, int32_t* name) {
    polyglue_provider_call entered = {POLYGLUE_TOKEN_INIT, NULL, NULL};
    const polyglue_status status = polyglue_provider_enter(reference, (polyglue_contract_id){{1}}, sizeof(device_table), &entered, NULL);

    if (status != POLYGLUE_OK) {
        return status;
    }

    CHECK(((const device_table*)entered.table)->name(entered.cookie, name) == POLYGLUE_OK);
    CHECK(polyglue_provider_leave(entered.pin, NULL) == POLYGLUE_OK);
    return POLYGLUE_OK;
}

static int contains(polyglue_service_key key) {
    uint8_t present = 2;
    CHECK(polyglue_service_contains(key, &present, NULL) == POLYGLUE_OK);
    return present;
}

/* The last implementation set wins, a reference taken before the first set reaches it and clearing never restores anything. */
static void test_last_set_wins(void) {
    const polyglue_service_key key = key_named("devices.LastSetWins", 1);
    const polyglue_token context = process_context();
    device cpp = {1, 0};
    device platform = {2, 0};
    int32_t name = 0;

    const polyglue_token early = get(key);
    CHECK(call(early, &name) == POLYGLUE_MISSING_SERVICE);
    CHECK(!contains(key));

    set(key, context, &cpp);
    CHECK(contains(key));
    CHECK(call(early, &name) == POLYGLUE_OK && name == 1);

    set(key, context, &platform);
    CHECK(cpp.destroyed == 1);
    CHECK(call(early, &name) == POLYGLUE_OK && name == 2);

    CHECK(polyglue_service_clear(key, NULL) == POLYGLUE_OK && platform.destroyed == 1);
    CHECK(call(early, &name) == POLYGLUE_MISSING_SERVICE);
    CHECK(polyglue_service_clear(key, NULL) == POLYGLUE_OK);
    CHECK(!contains(key));

    CHECK(polyglue_provider_release(early, NULL) == POLYGLUE_OK);
    CHECK(polyglue_provider_release(early, NULL) == POLYGLUE_STALE_HANDLE);
}

/* A call admitted before a set keeps its implementation, which is released when the call leaves. */
static void test_replace_during_call(void) {
    const polyglue_service_key key = key_named("devices.ReplaceDuringCall", 1);
    const polyglue_token context = process_context();
    device first = {1, 0};
    device second = {2, 0};
    int32_t name = 0;
    set(key, context, &first);

    const polyglue_token reference = get(key);
    polyglue_provider_call entered = {POLYGLUE_TOKEN_INIT, NULL, NULL};
    CHECK(polyglue_provider_enter(reference, (polyglue_contract_id){{1}}, sizeof(device_table), &entered, NULL) == POLYGLUE_OK);

    set(key, context, &second);
    CHECK(first.destroyed == 0);
    CHECK(((const device_table*)entered.table)->name(entered.cookie, &name) == POLYGLUE_OK && name == 1);
    CHECK(polyglue_provider_leave(entered.pin, NULL) == POLYGLUE_OK);
    CHECK(first.destroyed == 1);
    CHECK(call(reference, &name) == POLYGLUE_OK && name == 2);

    CHECK(polyglue_provider_release(reference, NULL) == POLYGLUE_OK);
    CHECK(polyglue_service_clear(key, NULL) == POLYGLUE_OK && second.destroyed == 1);
}

/* Closing an attachment clears only the slots it hosts. */
static void test_host_detach(void) {
    const polyglue_service_key hostedKey = key_named("devices.HostedByAttachment", 1);
    const polyglue_service_key nativeKey = key_named("devices.HostedByNative", 1);
    const polyglue_token context = process_context();
    const polyglue_executor executor = {{POLYGLUE_ABI_VERSION, sizeof(polyglue_executor)}, NULL, always_current, NULL};
    polyglue_token attachment = empty_token();
    device hosted = {1, 0};
    device native = {2, 0};
    int32_t name = 0;
    CHECK(polyglue_context_attach(context, &executor, POLYGLUE_ENTRY_OWNER_THREAD, &attachment, NULL) == POLYGLUE_OK);

    set(hostedKey, attachment, &hosted);
    set(nativeKey, context, &native);
    const polyglue_token reference = get(hostedKey);
    CHECK(call(reference, &name) == POLYGLUE_OK && name == 1);

    CHECK(polyglue_attachment_close(attachment, NULL) == POLYGLUE_OK);
    CHECK(hosted.destroyed == 1 && native.destroyed == 0);
    CHECK(call(reference, &name) == POLYGLUE_MISSING_SERVICE);
    CHECK(contains(nativeKey));

    CHECK(polyglue_attachment_await_closed(attachment, 1000, NULL) == POLYGLUE_OK);
    CHECK(polyglue_attachment_release(attachment, NULL) == POLYGLUE_OK);

    device late = {3, 0};
    set(hostedKey, context, &late);
    CHECK(call(reference, &name) == POLYGLUE_OK && name == 3);

    CHECK(polyglue_provider_release(reference, NULL) == POLYGLUE_OK);
    CHECK(polyglue_service_clear(hostedKey, NULL) == POLYGLUE_OK && late.destroyed == 1);
    CHECK(polyglue_service_clear(nativeKey, NULL) == POLYGLUE_OK && native.destroyed == 1);
}

/* Foreign contexts, other contracts, references and malformed keys never change a slot, and the process context cannot be closed. */
static void test_rejections(void) {
    const polyglue_service_key key = key_named("devices.Rejections", 1);
    const polyglue_token context = process_context();
    polyglue_token other = empty_token();
    polyglue_token reference = empty_token();
    device foreign = {1, 0};
    device local = {2, 0};
    device spare = {3, 0};
    int32_t name = 0;
    CHECK(polyglue_context_open(NULL, &other, NULL) == POLYGLUE_OK);

    const polyglue_token outsider = create(other, &foreign);
    CHECK(polyglue_service_set(key, outsider, NULL) == POLYGLUE_INVALID_ORIGIN);
    CHECK(polyglue_provider_release(outsider, NULL) == POLYGLUE_OK && foreign.destroyed == 1);

    set(key, context, &local);
    const polyglue_token owner = create(context, &spare);
    CHECK(polyglue_service_set(key_named("devices.Rejections", 2), owner, NULL) == POLYGLUE_INCOMPATIBLE_CONTRACT);

    polyglue_service_key wider = key;
    wider.tableSize = sizeof(device_table) + sizeof(void*);
    CHECK(polyglue_service_get(wider, &reference, NULL) == POLYGLUE_INCOMPATIBLE_ABI);
    CHECK(polyglue_provider_release(owner, NULL) == POLYGLUE_OK && spare.destroyed == 1);

    reference = get(key);
    CHECK(polyglue_service_set(key, reference, NULL) == POLYGLUE_INVALID_ARGUMENT);
    CHECK(call(reference, &name) == POLYGLUE_OK && name == 2);
    CHECK(polyglue_provider_release(reference, NULL) == POLYGLUE_OK);

    reference = empty_token();
    CHECK(polyglue_service_get(key_named("1devices", 1), &reference, NULL) == POLYGLUE_INVALID_ARGUMENT);
    CHECK(polyglue_service_get(key_named("", 1), &reference, NULL) == POLYGLUE_INVALID_ARGUMENT);
    CHECK(polyglue_service_get(key, NULL, NULL) == POLYGLUE_INVALID_ARGUMENT);

    CHECK(polyglue_context_close(context, NULL) == POLYGLUE_INVALID_STATE);
    CHECK(polyglue_context_close(other, NULL) == POLYGLUE_OK);
    CHECK(polyglue_context_release(other, NULL) == POLYGLUE_OK);
    CHECK(polyglue_service_clear(key, NULL) == POLYGLUE_OK && local.destroyed == 1);
}

int main(void) {
    test_last_set_wins();
    test_replace_during_call();
    test_host_detach();
    test_rejections();
    return 0;
}
