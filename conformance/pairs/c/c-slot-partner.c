#include "c-clerk.h"
#include "c-host.h"

static polyglue_status POLYGLUE_CALL set_clerk(void* cookie, int32_t number, polyglue_error_details** details) {
    (void)cookie;
    (void)details;
    polyglue_token context = POLYGLUE_TOKEN_INIT;
    const polyglue_status status = polyglue_runtime_context(&context, NULL);
    return status == POLYGLUE_OK ? c_clerk_set(context, number) : status;
}

static polyglue_status POLYGLUE_CALL clear_clerk(void* cookie, polyglue_error_details** details) {
    (void)cookie;
    return polyglue_service_clear(pairs_clerk_service_key(), details);
}

static polyglue_status POLYGLUE_CALL notify_clerk(void* cookie, polyglue_error_details** details) {
    (void)cookie;
    return polyglue_service_notify(pairs_clerk_service_key(), details);
}

static void POLYGLUE_CALL destroy(void* cookie) {
    (void)cookie;
}

polyglue_status c_host_slot_partner(polyglue_token* partner) {
    static const pairs_slot_partner_table table = {{POLYGLUE_ABI_VERSION, sizeof(pairs_slot_partner_table)}, set_clerk, clear_clerk, notify_clerk};
    polyglue_token context = POLYGLUE_TOKEN_INIT;
    const polyglue_status status = polyglue_runtime_context(&context, NULL);
    return status == POLYGLUE_OK ? pairs_slot_partner_bind(context, &table, NULL, destroy, partner) : status;
}
