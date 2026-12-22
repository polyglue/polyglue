#include <stdlib.h>

#include "array-fixture.h"
#include "array-provider.h"
#include "arrays.h"

/* The C store and the C++ store each take the service slot in turn, and the other language calls it there. */
int main(void) {
    const polyglue_service_key key = arrays_store_service_key();
    polyglue_token context = POLYGLUE_TOKEN_INIT;
    polyglue_token cOwner = POLYGLUE_TOKEN_INIT;
    polyglue_token cppOwner = POLYGLUE_TOKEN_INIT;

    if (polyglue_runtime_context(&context, NULL) != POLYGLUE_OK || polyglue_fixture_array_bind(context, &cOwner) != POLYGLUE_OK || polyglue_service_set(key, cOwner, NULL) != POLYGLUE_OK) {
        return EXIT_FAILURE;
    }

    const int cppCallerPassed = polyglue_fixture_array_check_service();

    if (polyglue_fixture_array_set_service() != POLYGLUE_OK || polyglue_service_get(key, &cppOwner, NULL) != POLYGLUE_OK) {
        return EXIT_FAILURE;
    }

    const int cCallerPassed = polyglue_fixture_array_check(context, cppOwner);
    const int released = polyglue_provider_release(cOwner, NULL) == POLYGLUE_OK && polyglue_provider_release(cppOwner, NULL) == POLYGLUE_OK && polyglue_service_clear(key, NULL) == POLYGLUE_OK;
    return cppCallerPassed && cCallerPassed && released ? EXIT_SUCCESS : EXIT_FAILURE;
}
