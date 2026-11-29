#include <stdlib.h>

#include "array-fixture.h"

int main(void) {
    pg_token context = {0};
    pg_token owner = {0};

    if (pg_context_open(&context) != PG_OK || pg_fixture_array_bind(context, &owner) != PG_OK) {
        return EXIT_FAILURE;
    }

    const int passed = pg_fixture_array_check(context, owner) && pg_fixture_array_check_deferred(context);
    return passed && pg_provider_release(owner) == PG_OK && pg_context_close(context) == PG_OK && pg_context_release(context) == PG_OK ? EXIT_SUCCESS : EXIT_FAILURE;
}
