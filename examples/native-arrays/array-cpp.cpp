#include <cstdlib>

#include "array-fixture.h"
#include "array-provider.h"

int main() {
    polyglue_token context{};
    polyglue_token cOwner{};
    polyglue_token cppOwner{};

    if (polyglue_context_open(&context) != POLYGLUE_OK || polyglue_fixture_array_bind(context, &cOwner) != POLYGLUE_OK || polyglue_fixture_array_bind_cpp(context, &cppOwner) != POLYGLUE_OK) {
        return EXIT_FAILURE;
    }

    const bool passed = polyglue_fixture_array_check(context, cppOwner) && polyglue_fixture_array_check_cpp(context, cOwner);
    const bool released = polyglue_provider_release(cOwner) == POLYGLUE_OK && polyglue_provider_release(cppOwner) == POLYGLUE_OK;
    return passed && released && polyglue_context_close(context) == POLYGLUE_OK && polyglue_context_release(context) == POLYGLUE_OK ? EXIT_SUCCESS : EXIT_FAILURE;
}
