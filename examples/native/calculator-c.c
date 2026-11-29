#include <stdlib.h>

#include "calculator-fixture.h"

int main(void) {
    pg_token context = {0};
    pg_token owner = {0};
    unsigned destructions = 0;

    if (pg_context_open(&context) != PG_OK || bind_c_fixture(context, &destructions, &owner) != PG_OK) {
        return EXIT_FAILURE;
    }

    check_c_consumer(owner);

    if (pg_provider_release(owner) != PG_OK || destructions != 1 || pg_context_close(context) != PG_OK || pg_context_release(context) != PG_OK) {
        return EXIT_FAILURE;
    }

    return EXIT_SUCCESS;
}
