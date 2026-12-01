#include <cstdlib>

#include "array-fixture.h"
#include "array-provider.h"
#include "polyglue-native.h"

// The C store and the C++ store each take the service slot in turn, and the other language calls it there.
int main() {
    const auto key = polyglue_arrays_interface_store_service_key();
    polyglue_token context{};
    polyglue_token cOwner{};
    polyglue_token cppOwner{};

    if (polyglue_runtime_context(&context) != POLYGLUE_OK || polyglue_fixture_array_bind(context, &cOwner) != POLYGLUE_OK || polyglue_service_set(key, cOwner) != POLYGLUE_OK) {
        return EXIT_FAILURE;
    }

    const bool cppCallerPassed = polyglue_fixture_array_check_service();

    if (polyglue_fixture_array_set_service() != POLYGLUE_OK || polyglue_service_get(key, &cppOwner) != POLYGLUE_OK) {
        return EXIT_FAILURE;
    }

    const bool cCallerPassed = polyglue_fixture_array_check(context, cppOwner);
    const bool released = polyglue_provider_release(cOwner) == POLYGLUE_OK && polyglue_provider_release(cppOwner) == POLYGLUE_OK && polyglue_service_clear(key) == POLYGLUE_OK;
    return cppCallerPassed && cCallerPassed && released ? EXIT_SUCCESS : EXIT_FAILURE;
}
