#include <stdlib.h>

#include "list-fixture.h"

int main(void) {
    pg_token context = {0};
    pg_token owner = {0};

    if (pg_context_open(&context) != PG_OK || bind_c_list_store(context, &owner) != PG_OK) {
        return EXIT_FAILURE;
    }

    check_c_list_consumer(owner);
    check_c_list_capture(context, owner);
    check_c_scalar_lists(context, owner);

    return pg_provider_release(owner) == PG_OK && pg_context_close(context) == PG_OK && pg_context_release(context) == PG_OK ? EXIT_SUCCESS : EXIT_FAILURE;
}
