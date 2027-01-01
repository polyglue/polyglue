#include <polyglue/service.h>
#include <preferences/preferences.h>
#include <stdlib.h>

#include "managed-fixture.h"

/* C calls the C++ preferences in the service slot. */
static int call_from_c(void) {
    const int32_t limit = -1;
    polyglue_token preferences = POLYGLUE_TOKEN_INIT;
    polyglue_token owner = POLYGLUE_TOKEN_INIT;
    polyglue_result result;

    if (polyglue_service_get(polyglue_service("preferences.Preferences"), &preferences, NULL) != POLYGLUE_OK) {
        return 0;
    }

    const int called = preferences_probe(preferences, &limit, &result, &owner, NULL) == POLYGLUE_OK;
    const int rejected = called && result.failed == 1 && *(const polyglue_bytes_view* const*)result.value == NULL;
    polyglue_value_clear(&owner);
    return polyglue_provider_release(preferences, NULL) == POLYGLUE_OK && rejected;
}

/* The C++ preferences service is set in its slot, and C++ and C call it there. */
int main(void) {
    const polyglue_status set = polyglue_optional_fixture_set_service();
    const polyglue_status verified = polyglue_optional_fixture_verify_service();
    const int called = call_from_c();
    const polyglue_status cleared = polyglue_service_clear(polyglue_service("preferences.Preferences"), NULL);
    return set == POLYGLUE_OK && verified == POLYGLUE_OK && called && cleared == POLYGLUE_OK ? EXIT_SUCCESS : EXIT_FAILURE;
}
