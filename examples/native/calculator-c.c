#include <stdlib.h>

#include "calculator-fixture.h"

int main(void) {
    polyglue_token owner = POLYGLUE_TOKEN_INIT;
    unsigned destructions = 0;

    if (bind_c_fixture(&destructions, &owner) != POLYGLUE_OK) {
        return EXIT_FAILURE;
    }

    check_c_consumer(owner);

    if (polyglue_provider_release(owner, NULL) != POLYGLUE_OK || destructions != 1) {
        return EXIT_FAILURE;
    }

    return EXIT_SUCCESS;
}
