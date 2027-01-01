#include <pairs/slot-partner.h>
#include <polyglue/service.h>

#include "c-clerk.h"
#include "c-host.h"

static polyglue_status set_clerk(void* cookie, int32_t number, polyglue_error_details** details) {
    (void)cookie;
    (void)details;
    return c_clerk_set(NULL, number);
}

static polyglue_status clear_clerk(void* cookie, polyglue_error_details** details) {
    (void)cookie;
    return polyglue_service_clear(polyglue_service("pairs.Clerk"), details);
}

polyglue_status c_host_slot_partner(polyglue_token* partner) {
    static const pairs_slot_partner_table table = {set_clerk, clear_clerk};
    return pairs_slot_partner_implement(&table, NULL, NULL, NULL, partner, NULL);
}
