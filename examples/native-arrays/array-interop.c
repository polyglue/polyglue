#include <polyglue/service.h>
#include <stdlib.h>

#include "array-fixture.h"
#include "array-provider.h"

/* The C store and the C++ store each take the service slot in turn, and the other language calls it there. */
int main(void) {
    const polyglue_service_key key = polyglue_service("arrays.Store");
    polyglue_token fromC = POLYGLUE_TOKEN_INIT;
    polyglue_token fromCpp = POLYGLUE_TOKEN_INIT;

    if (array_fixture_create(&fromC) != POLYGLUE_OK || polyglue_service_set(key, fromC, NULL) != POLYGLUE_OK) {
        return EXIT_FAILURE;
    }

    const int cppCallerPassed = array_provider_check_service();

    if (array_provider_set_service() != POLYGLUE_OK || polyglue_service_get(key, &fromCpp, NULL) != POLYGLUE_OK) {
        return EXIT_FAILURE;
    }

    const int cCallerPassed = array_fixture_check(fromCpp);
    const int released = polyglue_provider_release(fromC, NULL) == POLYGLUE_OK && polyglue_provider_release(fromCpp, NULL) == POLYGLUE_OK && polyglue_service_clear(key, NULL) == POLYGLUE_OK;
    return cppCallerPassed && cCallerPassed && released ? EXIT_SUCCESS : EXIT_FAILURE;
}
