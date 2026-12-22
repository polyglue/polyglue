#include <stdlib.h>

#include "managed-fixture.h"
#include "preferences.h"

/* The C++ preferences service is set in its slot and called back through the C ABI. */
int main(void) {
    const polyglue_status set = polyglue_optional_fixture_set_service();
    const polyglue_status verified = polyglue_optional_fixture_verify_service();
    const polyglue_status cleared = polyglue_service_clear(preferences_preferences_service_key(), NULL);
    return set == POLYGLUE_OK && verified == POLYGLUE_OK && cleared == POLYGLUE_OK ? EXIT_SUCCESS : EXIT_FAILURE;
}
