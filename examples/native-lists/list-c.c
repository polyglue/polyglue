#include <stdlib.h>

#include "list-fixture.h"

int main(void) {
    polyglue_token store = POLYGLUE_TOKEN_INIT;

    if (create_c_list_store(&store) != POLYGLUE_OK) {
        return EXIT_FAILURE;
    }

    check_c_list_consumer(store);
    check_c_list_capture(store);
    check_c_list_results(store);
    check_c_scalar_lists(store);
    return polyglue_provider_release(store, NULL) == POLYGLUE_OK ? EXIT_SUCCESS : EXIT_FAILURE;
}
