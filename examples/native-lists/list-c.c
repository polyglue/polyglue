#include <stdlib.h>

#include "list-fixture.h"

int main(void) {
    polyglue_token context = POLYGLUE_TOKEN_INIT;
    polyglue_token owner = POLYGLUE_TOKEN_INIT;

    if (polyglue_context_open(NULL, &context, NULL) != POLYGLUE_OK || bind_c_list_store(context, &owner) != POLYGLUE_OK) {
        return EXIT_FAILURE;
    }

    check_c_list_consumer(owner);
    check_c_list_capture(context, owner);
    check_c_scalar_lists(context, owner);

    return polyglue_provider_release(owner, NULL) == POLYGLUE_OK && polyglue_context_close(context, NULL) == POLYGLUE_OK && polyglue_context_release(context, NULL) == POLYGLUE_OK ? EXIT_SUCCESS : EXIT_FAILURE;
}
