#include "choices-handover.h"

#include "choices-fixture.h"
#include "nominal-lists.h"

static polyglue_token context = POLYGLUE_TOKEN_INIT;
static polyglue_token cOwner = POLYGLUE_TOKEN_INIT;

int set_c_choices_service(void) {
    if (polyglue_runtime_context(&context, NULL) != POLYGLUE_OK || bind_c_choices(context, &cOwner) != POLYGLUE_OK) {
        return 1;
    }

    return polyglue_service_set(nominal_lists_choices_service_key(), cOwner, NULL) == POLYGLUE_OK ? 0 : 1;
}

int check_c_choices_caller(void) {
    polyglue_token slotOwner = POLYGLUE_TOKEN_INIT;

    if (polyglue_service_get(nominal_lists_choices_service_key(), &slotOwner, NULL) != POLYGLUE_OK) {
        return 1;
    }

    check_c_choices(context, slotOwner, NULL);
    const polyglue_status cReleased = polyglue_provider_release(cOwner, NULL);
    const polyglue_status slotReleased = polyglue_provider_release(slotOwner, NULL);
    return cReleased == POLYGLUE_OK && slotReleased == POLYGLUE_OK ? 0 : 1;
}
