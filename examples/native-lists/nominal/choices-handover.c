#include "choices-handover.h"

#include <polyglue/service.h>

#include "choices-fixture.h"

static polyglue_token cChoices = POLYGLUE_TOKEN_INIT;

int set_c_choices_service(void) {
    if (create_c_choices(&cChoices) != POLYGLUE_OK) {
        return 1;
    }

    return polyglue_service_set(polyglue_service("nominal_lists.Choices"), cChoices, NULL) == POLYGLUE_OK ? 0 : 1;
}

int check_c_choices_caller(void) {
    polyglue_token slotChoices = POLYGLUE_TOKEN_INIT;

    if (polyglue_service_get(polyglue_service("nominal_lists.Choices"), &slotChoices, NULL) != POLYGLUE_OK) {
        return 1;
    }

    check_c_choices(slotChoices, NULL);
    const polyglue_status cReleased = polyglue_provider_release(cChoices, NULL);
    const polyglue_status slotReleased = polyglue_provider_release(slotChoices, NULL);
    return cReleased == POLYGLUE_OK && slotReleased == POLYGLUE_OK ? 0 : 1;
}
