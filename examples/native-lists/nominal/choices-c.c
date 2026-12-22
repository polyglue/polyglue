#include <stdlib.h>

#include "choices-fixture.h"

int main(void) {
    polyglue_token context = POLYGLUE_TOKEN_INIT;
    polyglue_token owner = POLYGLUE_TOKEN_INIT;

    if (polyglue_context_open(NULL, &context, NULL) != POLYGLUE_OK || bind_c_choices(context, &owner) != POLYGLUE_OK) {
        return EXIT_FAILURE;
    }

    check_c_choices(context, owner, finish_c_choices);
    return polyglue_provider_release(owner, NULL) == POLYGLUE_OK && polyglue_context_close(context, NULL) == POLYGLUE_OK && polyglue_context_release(context, NULL) == POLYGLUE_OK ? EXIT_SUCCESS : EXIT_FAILURE;
}
