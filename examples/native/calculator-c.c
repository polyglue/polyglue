#include <stdlib.h>

#include "calculator-fixture.h"

int main(void) {
    polyglue_token context = POLYGLUE_TOKEN_INIT;
    polyglue_token owner = POLYGLUE_TOKEN_INIT;
    unsigned destructions = 0;

    if (polyglue_context_open(NULL, &context, NULL) != POLYGLUE_OK || bind_c_fixture(context, &destructions, &owner) != POLYGLUE_OK) {
        return EXIT_FAILURE;
    }

    check_c_consumer(owner);

    if (polyglue_provider_release(owner, NULL) != POLYGLUE_OK || destructions != 1 || polyglue_context_close(context, NULL) != POLYGLUE_OK || polyglue_context_release(context, NULL) != POLYGLUE_OK) {
        return EXIT_FAILURE;
    }

    return EXIT_SUCCESS;
}
