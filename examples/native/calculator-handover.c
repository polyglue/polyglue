#include "calculator-handover.h"

#include <calculator/calculator.h>
#include <polyglue/service.h>

#include "calculator-fixture.h"

int check_c_calculator_caller(void) {
    polyglue_token owner = POLYGLUE_TOKEN_INIT;

    if (polyglue_service_get(polyglue_service("calculator.Calculator"), &owner, NULL) != POLYGLUE_OK) {
        return 1;
    }

    check_c_consumer(owner);
    return polyglue_provider_release(owner, NULL) == POLYGLUE_OK ? 0 : 1;
}

int set_c_calculator_service(unsigned* destructions) {
    polyglue_token owner = POLYGLUE_TOKEN_INIT;

    if (bind_c_fixture(destructions, &owner) != POLYGLUE_OK) {
        return 1;
    }

    const polyglue_status set = polyglue_service_set(polyglue_service("calculator.Calculator"), owner, NULL);
    const polyglue_status released = polyglue_provider_release(owner, NULL);
    return set == POLYGLUE_OK && released == POLYGLUE_OK ? 0 : 1;
}
