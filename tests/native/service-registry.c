#include <polyglue/abi.h>
#include <polyglue/executor.h>
#include <polyglue/registry.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>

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

static polyglue_status POLYGLUE_CALL run_inline(void* cookie, polyglue_task task) {
    (void)cookie;
    task.run(task.data);
    return POLYGLUE_OK;
}

static const device_table table = {{POLYGLUE_ABI_VERSION, sizeof(device_table)}, read_name};
static const uint8_t identity[] = "devices.DeviceService";

static polyglue_service_key device_key(uint8_t contract) {
    const polyglue_service_key key = {{identity, sizeof(identity) - 1}, {{contract}}, sizeof(device_table)};
    return key;
}

static int empty(polyglue_token token) {
    return !token.origin[0] && !token.origin[1] && !token.context && !token.ticket;
}

static polyglue_token create(polyglue_token scope, device* implementation) {
    const polyglue_provider_descriptor descriptor = {{POLYGLUE_ABI_VERSION, sizeof(polyglue_provider_descriptor)}, {{1}}, &table.header, implementation, destroy_device, 0, NULL};
    polyglue_token owner = {{0, 0}, 0, 0};
    CHECK(polyglue_provider_create(scope, &descriptor, &owner) == POLYGLUE_OK);
    return owner;
}

static polyglue_token install(polyglue_token registry, polyglue_token scope, device* implementation, uint32_t policy) {
    const polyglue_token owner = create(scope, implementation);
    polyglue_token registration = {{0, 0}, 0, 0};
    CHECK(polyglue_registry_register(registry, device_key(1), owner, policy, &registration) == POLYGLUE_OK);
    CHECK(polyglue_provider_release(owner) == POLYGLUE_OK);
    return registration;
}

static polyglue_status call(polyglue_token reference, int32_t* name) {
    polyglue_provider_call entered = {{{0, 0}, 0, 0}, NULL, NULL};
    const polyglue_status status = polyglue_provider_enter(reference, (polyglue_contract_id){{1}}, sizeof(device_table), &entered);

    if (status != POLYGLUE_OK) {
        return status;
    }

    CHECK(((const device_table*)entered.table)->name(entered.cookie, name) == POLYGLUE_OK);
    CHECK(polyglue_provider_leave(entered.pin) == POLYGLUE_OK);
    return POLYGLUE_OK;
}

static polyglue_token lookup(polyglue_token registry, uint32_t mode) {
    polyglue_token reference = {{0, 0}, 0, 0};
    CHECK(polyglue_registry_get(registry, device_key(1), mode, &reference) == POLYGLUE_OK);
    return reference;
}

/* The section 14.4 sequence: scoped overrides stack above the base and each removal restores the nearest live entry. */
static void test_scoped_override_restoration(void) {
    polyglue_token context = {{0, 0}, 0, 0};
    polyglue_token registry = {{0, 0}, 0, 0};
    device base = {1, 0};
    device platform = {2, 0};
    device flutter = {3, 0};
    int32_t name = 0;
    CHECK(polyglue_context_open(&context) == POLYGLUE_OK);
    CHECK(polyglue_registry_default(context, &registry) == POLYGLUE_OK);

    const polyglue_token dynamic = lookup(registry, POLYGLUE_LOOKUP_DYNAMIC);
    CHECK(call(dynamic, &name) == POLYGLUE_MISSING_SERVICE);

    const polyglue_token first = install(registry, context, &base, POLYGLUE_REGISTRATION_REJECT);
    const polyglue_token fixed = lookup(registry, POLYGLUE_LOOKUP_FIXED);
    const polyglue_token second = install(registry, context, &platform, POLYGLUE_REGISTRATION_SCOPED_OVERRIDE);
    const polyglue_token third = install(registry, context, &flutter, POLYGLUE_REGISTRATION_SCOPED_OVERRIDE);
    CHECK(call(dynamic, &name) == POLYGLUE_OK && name == 3);
    CHECK(call(fixed, &name) == POLYGLUE_OK && name == 1);

    CHECK(polyglue_registry_unregister(third) == POLYGLUE_OK && flutter.destroyed == 1);
    CHECK(polyglue_registry_unregister(third) == POLYGLUE_OK);
    CHECK(call(dynamic, &name) == POLYGLUE_OK && name == 2);
    CHECK(polyglue_registration_release(second) == POLYGLUE_OK && platform.destroyed == 1);
    CHECK(polyglue_registration_release(second) == POLYGLUE_STALE_HANDLE);
    CHECK(call(dynamic, &name) == POLYGLUE_OK && name == 1);

    /* A fixed reference is an independent owner, so it survives the removal of its registration. */
    CHECK(polyglue_registration_release(first) == POLYGLUE_OK && base.destroyed == 0);
    CHECK(call(dynamic, &name) == POLYGLUE_MISSING_SERVICE);
    CHECK(call(fixed, &name) == POLYGLUE_OK && name == 1);
    CHECK(polyglue_provider_release(fixed) == POLYGLUE_OK && base.destroyed == 1);

    uint8_t present = 1;
    CHECK(polyglue_registry_contains(registry, device_key(1), &present) == POLYGLUE_OK && present == 0);
    CHECK(polyglue_provider_release(dynamic) == POLYGLUE_OK);
    CHECK(polyglue_provider_release(dynamic) == POLYGLUE_STALE_HANDLE);
    CHECK(polyglue_registry_release(registry) == POLYGLUE_OK);
    CHECK(polyglue_context_close(context) == POLYGLUE_OK);
    CHECK(polyglue_context_release(context) == POLYGLUE_OK);
}

/* Reject keeps the stack, Replace clears it, and hidden entries removed out of order are gone for good. */
static void test_policies(void) {
    polyglue_token context = {{0, 0}, 0, 0};
    polyglue_token registry = {{0, 0}, 0, 0};
    polyglue_token refused = {{0, 0}, 0, 0};
    device base = {1, 0};
    device platform = {2, 0};
    device flutter = {3, 0};
    device replacement = {4, 0};
    device extra = {5, 0};
    int32_t name = 0;
    CHECK(polyglue_context_open(&context) == POLYGLUE_OK);
    CHECK(polyglue_registry_default(context, &registry) == POLYGLUE_OK);

    const polyglue_token first = install(registry, context, &base, POLYGLUE_REGISTRATION_REJECT);
    const polyglue_token owner = create(context, &extra);
    CHECK(polyglue_registry_register(registry, device_key(1), owner, POLYGLUE_REGISTRATION_REJECT, &refused) == POLYGLUE_DUPLICATE_REGISTRATION && empty(refused));
    CHECK(polyglue_registry_register(registry, device_key(9), owner, POLYGLUE_REGISTRATION_SCOPED_OVERRIDE, &refused) == POLYGLUE_INCOMPATIBLE_CONTRACT && empty(refused));
    CHECK(polyglue_registry_register(registry, device_key(1), owner, POLYGLUE_REGISTRATION_SCOPED_OVERRIDE + 1, &refused) == POLYGLUE_INVALID_ARGUMENT);
    CHECK(polyglue_provider_release(owner) == POLYGLUE_OK && extra.destroyed == 1);

    const polyglue_token dynamic = lookup(registry, POLYGLUE_LOOKUP_DYNAMIC);
    CHECK(polyglue_registry_register(registry, device_key(1), dynamic, POLYGLUE_REGISTRATION_SCOPED_OVERRIDE, &refused) == POLYGLUE_INVALID_ARGUMENT);

    const polyglue_token second = install(registry, context, &platform, POLYGLUE_REGISTRATION_SCOPED_OVERRIDE);
    const polyglue_token third = install(registry, context, &flutter, POLYGLUE_REGISTRATION_SCOPED_OVERRIDE);
    CHECK(polyglue_registry_unregister(second) == POLYGLUE_OK && platform.destroyed == 1);
    CHECK(call(dynamic, &name) == POLYGLUE_OK && name == 3);
    CHECK(polyglue_registry_unregister(third) == POLYGLUE_OK);
    CHECK(call(dynamic, &name) == POLYGLUE_OK && name == 1);

    const polyglue_token fourth = install(registry, context, &replacement, POLYGLUE_REGISTRATION_REPLACE);
    CHECK(base.destroyed == 1);
    CHECK(call(dynamic, &name) == POLYGLUE_OK && name == 4);
    CHECK(polyglue_registry_unregister(first) == POLYGLUE_OK);
    CHECK(call(dynamic, &name) == POLYGLUE_OK && name == 4);
    CHECK(polyglue_registry_unregister(fourth) == POLYGLUE_OK && replacement.destroyed == 1);
    CHECK(call(dynamic, &name) == POLYGLUE_MISSING_SERVICE);

    const polyglue_token tokens[] = {first, second, third, fourth, dynamic};

    for (size_t index = 0; index < 4; ++index) {
        CHECK(polyglue_registration_release(tokens[index]) == POLYGLUE_OK);
    }

    CHECK(polyglue_registration_release(tokens[4]) == POLYGLUE_WRONG_HANDLE_KIND);
    CHECK(polyglue_provider_release(dynamic) == POLYGLUE_OK);
    CHECK(polyglue_registry_release(registry) == POLYGLUE_OK);
    CHECK(polyglue_context_close(context) == POLYGLUE_OK);
    CHECK(polyglue_context_release(context) == POLYGLUE_OK);
}

/* Closing a scoped registry ends lookup and registration, while fixed references keep their provider and the default registry stays open. */
static void test_registry_close(void) {
    polyglue_token context = {{0, 0}, 0, 0};
    polyglue_token scoped = {{0, 0}, 0, 0};
    polyglue_token primary = {{0, 0}, 0, 0};
    polyglue_token refused = {{0, 0}, 0, 0};
    device base = {1, 0};
    int32_t name = 0;
    uint8_t present = 0;
    CHECK(polyglue_context_open(&context) == POLYGLUE_OK);
    CHECK(polyglue_registry_create(context, &scoped) == POLYGLUE_OK);
    CHECK(polyglue_registry_default(context, &primary) == POLYGLUE_OK);

    const polyglue_token registration = install(scoped, context, &base, POLYGLUE_REGISTRATION_REJECT);
    const polyglue_token fixed = lookup(scoped, POLYGLUE_LOOKUP_FIXED);
    const polyglue_token dynamic = lookup(scoped, POLYGLUE_LOOKUP_DYNAMIC);
    CHECK(polyglue_registry_contains(primary, device_key(1), &present) == POLYGLUE_OK && present == 0);
    CHECK(polyglue_registry_contains(scoped, device_key(1), &present) == POLYGLUE_OK && present == 1);

    CHECK(polyglue_registry_close(primary) == POLYGLUE_INVALID_STATE);
    CHECK(polyglue_registry_close(scoped) == POLYGLUE_OK && base.destroyed == 0);
    CHECK(polyglue_registry_close(scoped) == POLYGLUE_OK);
    CHECK(call(dynamic, &name) == POLYGLUE_CLOSED_REGISTRY);
    CHECK(call(fixed, &name) == POLYGLUE_OK && name == 1);
    CHECK(polyglue_registry_get(scoped, device_key(1), POLYGLUE_LOOKUP_FIXED, &refused) == POLYGLUE_CLOSED_REGISTRY && empty(refused));
    CHECK(polyglue_registry_contains(scoped, device_key(1), &present) == POLYGLUE_CLOSED_REGISTRY);
    CHECK(polyglue_registry_unregister(registration) == POLYGLUE_OK);

    const polyglue_token owner = create(context, &base);
    CHECK(polyglue_registry_register(scoped, device_key(1), owner, POLYGLUE_REGISTRATION_REJECT, &refused) == POLYGLUE_CLOSED_REGISTRY);
    CHECK(polyglue_provider_release(owner) == POLYGLUE_OK);
    CHECK(polyglue_provider_release(fixed) == POLYGLUE_OK && base.destroyed == 2);

    CHECK(polyglue_registration_release(registration) == POLYGLUE_OK);
    CHECK(polyglue_provider_release(dynamic) == POLYGLUE_OK);
    CHECK(polyglue_registry_release(scoped) == POLYGLUE_OK);
    CHECK(polyglue_registry_release(scoped) == POLYGLUE_STALE_HANDLE);
    CHECK(polyglue_registry_release(primary) == POLYGLUE_OK);
    CHECK(polyglue_context_close(context) == POLYGLUE_OK);
    CHECK(polyglue_context_release(context) == POLYGLUE_OK);
}

/* The global registry follows one explicit default selection, and clearing an old selection never removes a newer one. */
static void test_default_selection(void) {
    polyglue_token context = {{0, 0}, 0, 0};
    polyglue_token other = {{0, 0}, 0, 0};
    polyglue_token selection = {{0, 0}, 0, 0};
    polyglue_token newer = {{0, 0}, 0, 0};
    polyglue_token global = {{0, 0}, 0, 0};
    polyglue_token primary = {{0, 0}, 0, 0};
    device base = {1, 0};
    int32_t name = 0;
    CHECK(polyglue_context_open(&context) == POLYGLUE_OK);
    CHECK(polyglue_context_open(&other) == POLYGLUE_OK);
    CHECK(polyglue_registry_global(&global) == POLYGLUE_MISSING_DEFAULT_SELECTION && empty(global));

    CHECK(polyglue_context_select_default(context, &selection) == POLYGLUE_OK);
    CHECK(polyglue_context_select_default(other, &newer) == POLYGLUE_DUPLICATE_DEFAULT_SELECTION && empty(newer));
    CHECK(polyglue_registry_global(&global) == POLYGLUE_OK && global.context == context.context);
    CHECK(polyglue_registry_default(context, &primary) == POLYGLUE_OK);

    const polyglue_token registration = install(global, context, &base, POLYGLUE_REGISTRATION_REJECT);
    const polyglue_token fixed = lookup(primary, POLYGLUE_LOOKUP_FIXED);
    CHECK(call(fixed, &name) == POLYGLUE_OK && name == 1);

    CHECK(polyglue_context_clear_default(selection) == POLYGLUE_OK);
    CHECK(polyglue_context_select_default(other, &newer) == POLYGLUE_OK);
    CHECK(polyglue_context_clear_default(selection) == POLYGLUE_STALE_HANDLE);
    CHECK(polyglue_context_clear_default(newer) == POLYGLUE_OK);

    CHECK(polyglue_provider_release(fixed) == POLYGLUE_OK);
    CHECK(polyglue_registration_release(registration) == POLYGLUE_OK && base.destroyed == 1);
    CHECK(polyglue_registry_release(global) == POLYGLUE_OK);
    CHECK(polyglue_registry_release(primary) == POLYGLUE_OK);
    CHECK(polyglue_context_close(context) == POLYGLUE_OK);
    CHECK(polyglue_context_close(other) == POLYGLUE_OK);
    CHECK(polyglue_context_release(context) == POLYGLUE_OK);
    CHECK(polyglue_context_release(other) == POLYGLUE_OK);
}

/* Closing an attachment removes the registrations it owns or hosts, restores the entries below them and clears its default selection. */
static void test_attachment_detach(void) {
    polyglue_token context = {{0, 0}, 0, 0};
    polyglue_token attachment = {{0, 0}, 0, 0};
    polyglue_token owned = {{0, 0}, 0, 0};
    polyglue_token primary = {{0, 0}, 0, 0};
    polyglue_token selection = {{0, 0}, 0, 0};
    polyglue_token global = {{0, 0}, 0, 0};
    device base = {1, 0};
    device platform = {2, 0};
    device hosted = {3, 0};
    int32_t name = 0;
    const polyglue_executor executor = {{POLYGLUE_ABI_VERSION, sizeof(polyglue_executor)}, NULL, always_current, run_inline, NULL};
    CHECK(polyglue_context_open(&context) == POLYGLUE_OK);
    CHECK(polyglue_context_attach(context, &executor, &attachment) == POLYGLUE_OK);
    CHECK(polyglue_registry_default(context, &primary) == POLYGLUE_OK);
    CHECK(polyglue_registry_default(attachment, &owned) == POLYGLUE_OK);
    CHECK(polyglue_context_select_default(attachment, &selection) == POLYGLUE_OK);

    const polyglue_token first = install(primary, context, &base, POLYGLUE_REGISTRATION_REJECT);
    const polyglue_token second = install(owned, context, &platform, POLYGLUE_REGISTRATION_SCOPED_OVERRIDE);
    const polyglue_token third = install(primary, attachment, &hosted, POLYGLUE_REGISTRATION_SCOPED_OVERRIDE);
    const polyglue_token dynamic = lookup(primary, POLYGLUE_LOOKUP_DYNAMIC);
    CHECK(call(dynamic, &name) == POLYGLUE_OK && name == 3);

    CHECK(polyglue_attachment_close(attachment) == POLYGLUE_OK);
    CHECK(platform.destroyed == 1 && hosted.destroyed == 1 && base.destroyed == 0);
    CHECK(call(dynamic, &name) == POLYGLUE_OK && name == 1);
    CHECK(polyglue_registry_global(&global) == POLYGLUE_MISSING_DEFAULT_SELECTION);
    CHECK(polyglue_registry_unregister(second) == POLYGLUE_OK);
    CHECK(polyglue_attachment_release(attachment) == POLYGLUE_OK);

    /* Full shutdown removes the remaining registrations without restoring anything, so the context drains. */
    CHECK(polyglue_context_close(context) == POLYGLUE_OK && base.destroyed == 1);
    CHECK(call(dynamic, &name) == POLYGLUE_CLOSED_CONTEXT);

    const polyglue_token tokens[] = {first, second, third};

    for (size_t index = 0; index < 3; ++index) {
        CHECK(polyglue_registration_release(tokens[index]) == POLYGLUE_OK);
    }

    CHECK(polyglue_provider_release(dynamic) == POLYGLUE_OK);
    CHECK(polyglue_registry_release(primary) == POLYGLUE_OK);
    CHECK(polyglue_registry_release(owned) == POLYGLUE_OK);
    CHECK(polyglue_context_release(context) == POLYGLUE_OK);
    CHECK(polyglue_registry_release(primary) == POLYGLUE_STALE_HANDLE);
}

/* Keys are validated at the boundary, and a token from another context cannot reach the registry. */
static void test_invalid_arguments(void) {
    polyglue_token context = {{0, 0}, 0, 0};
    polyglue_token other = {{0, 0}, 0, 0};
    polyglue_token registry = {{0, 0}, 0, 0};
    polyglue_token refused = {{0, 0}, 0, 0};
    device base = {1, 0};
    static const uint8_t spaced[] = "devices DeviceService";
    static const uint8_t leading[] = ".DeviceService";
    CHECK(polyglue_context_open(&context) == POLYGLUE_OK);
    CHECK(polyglue_context_open(&other) == POLYGLUE_OK);
    CHECK(polyglue_registry_default(context, &registry) == POLYGLUE_OK);

    polyglue_service_key key = device_key(1);
    key.identity.data = spaced;
    CHECK(polyglue_registry_get(registry, key, POLYGLUE_LOOKUP_FIXED, &refused) == POLYGLUE_INVALID_ARGUMENT);
    key.identity.data = leading;
    key.identity.size = sizeof(leading) - 1;
    CHECK(polyglue_registry_get(registry, key, POLYGLUE_LOOKUP_FIXED, &refused) == POLYGLUE_INVALID_ARGUMENT);
    key = device_key(1);
    key.identity.size = 0;
    CHECK(polyglue_registry_get(registry, key, POLYGLUE_LOOKUP_FIXED, &refused) == POLYGLUE_INVALID_ARGUMENT);
    key = device_key(1);
    key.table_size = 0;
    CHECK(polyglue_registry_get(registry, key, POLYGLUE_LOOKUP_FIXED, &refused) == POLYGLUE_INVALID_ARGUMENT);
    CHECK(polyglue_registry_get(registry, device_key(1), POLYGLUE_LOOKUP_DYNAMIC + 1, &refused) == POLYGLUE_INVALID_ARGUMENT);
    CHECK(polyglue_registry_get(registry, device_key(1), POLYGLUE_LOOKUP_FIXED, &refused) == POLYGLUE_MISSING_SERVICE && empty(refused));
    CHECK(polyglue_registry_get(context, device_key(1), POLYGLUE_LOOKUP_FIXED, &refused) == POLYGLUE_WRONG_HANDLE_KIND);

    const polyglue_token foreign = create(other, &base);
    CHECK(polyglue_registry_register(registry, device_key(1), foreign, POLYGLUE_REGISTRATION_REJECT, &refused) == POLYGLUE_INVALID_ORIGIN);
    CHECK(polyglue_provider_release(foreign) == POLYGLUE_OK && base.destroyed == 1);

    CHECK(polyglue_registry_release(registry) == POLYGLUE_OK);
    CHECK(polyglue_context_close(context) == POLYGLUE_OK);
    CHECK(polyglue_context_close(other) == POLYGLUE_OK);
    CHECK(polyglue_registry_default(context, &registry) == POLYGLUE_CLOSED_CONTEXT);
    CHECK(polyglue_context_release(context) == POLYGLUE_OK);
    CHECK(polyglue_context_release(other) == POLYGLUE_OK);
}

int main(void) {
    test_scoped_override_restoration();
    test_policies();
    test_registry_close();
    test_default_selection();
    test_attachment_detach();
    test_invalid_arguments();
    return 0;
}
