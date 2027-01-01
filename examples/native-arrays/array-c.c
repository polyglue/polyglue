#include <stdlib.h>

#include "array-fixture.h"

int main(void) {
    polyglue_token store = POLYGLUE_TOKEN_INIT;

    if (array_fixture_create(&store) != POLYGLUE_OK) {
        return EXIT_FAILURE;
    }

    const int passed = array_fixture_check(store) && array_fixture_check_deferred();
    return passed && polyglue_provider_release(store, NULL) == POLYGLUE_OK ? EXIT_SUCCESS : EXIT_FAILURE;
}
