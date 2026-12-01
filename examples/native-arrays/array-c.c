#include <stdlib.h>

#include "array-fixture.h"

int main(void) {
    polyglue_token context = {0};
    polyglue_token owner = {0};

    if (polyglue_context_open(NULL, &context) != POLYGLUE_OK || polyglue_fixture_array_bind(context, &owner) != POLYGLUE_OK) {
        return EXIT_FAILURE;
    }

    const int passed = polyglue_fixture_array_check(context, owner) && polyglue_fixture_array_check_deferred(context);
    return passed && polyglue_provider_release(owner) == POLYGLUE_OK && polyglue_context_close(context) == POLYGLUE_OK && polyglue_context_release(context) == POLYGLUE_OK ? EXIT_SUCCESS : EXIT_FAILURE;
}
