#include <stdlib.h>
#include <string.h>

#include "plugin.h"

#define CHECK(condition)    \
    do {                    \
        if (!(condition)) { \
            abort();        \
        }                   \
    } while (0)

int main(int argc, char** argv) {
    polyglue_token context = POLYGLUE_TOKEN_INIT;
    polyglue_token owner = POLYGLUE_TOKEN_INIT;
    polyglue_token copy = POLYGLUE_TOKEN_INIT;

    CHECK(argc == 2);

#ifdef POLYGLUE_TEST_BORROWED
    // A borrowed library has no core, so it fails until the program hands it the table of the core it owns.
    const polyglue_bootstrap_table* table = 0;
    const polyglue_bootstrap_table* other = 0;
    CHECK(first_open(&context, &owner) == POLYGLUE_INVALID_STATE);
    CHECK(polyglue_bootstrap(POLYGLUE_ABI_VERSION + 1u, &table) == POLYGLUE_INCOMPATIBLE_ABI && table == 0);
    CHECK(polyglue_bootstrap(POLYGLUE_ABI_VERSION, &table) == POLYGLUE_OK && table != 0);
    CHECK(polyglue_borrow(table) == POLYGLUE_INVALID_STATE);
    CHECK(first_attach(table) == POLYGLUE_OK && first_attach(table) == POLYGLUE_OK && second_attach(table) == POLYGLUE_OK);
    CHECK(polyglue_bootstrap(POLYGLUE_ABI_VERSION, &other) == POLYGLUE_OK && other == table);
#endif

    CHECK(first_open(&context, &owner) == POLYGLUE_OK);

    if (strcmp(argv[1], "shared") == 0 || strcmp(argv[1], "borrowed") == 0) {
        CHECK(second_retain(owner, &copy) == POLYGLUE_OK && copy.ticket != 0);
        CHECK(second_release(copy) == POLYGLUE_OK);
    } else {
        CHECK(strcmp(argv[1], "embedded") == 0);
        CHECK(second_retain(owner, &copy) == POLYGLUE_INVALID_ORIGIN && copy.ticket == 0);
    }

    CHECK(first_close(context, owner) == POLYGLUE_OK);
    return 0;
}
