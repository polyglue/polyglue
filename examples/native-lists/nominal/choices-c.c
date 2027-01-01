#include <stdlib.h>

#include "choices-fixture.h"

int main(void) {
    polyglue_token choices = POLYGLUE_TOKEN_INIT;

    if (create_c_choices(&choices) != POLYGLUE_OK) {
        return EXIT_FAILURE;
    }

    check_c_choices(choices, finish_c_choices);
    return polyglue_provider_release(choices, NULL) == POLYGLUE_OK ? EXIT_SUCCESS : EXIT_FAILURE;
}
