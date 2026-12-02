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
    CHECK(first_open(&context, &owner) == POLYGLUE_OK);

    if (strcmp(argv[1], "shared") == 0) {
        CHECK(second_retain(owner, &copy) == POLYGLUE_OK && copy.ticket != 0);
        CHECK(second_release(copy) == POLYGLUE_OK);
    } else {
        CHECK(strcmp(argv[1], "embedded") == 0);
        CHECK(second_retain(owner, &copy) == POLYGLUE_INVALID_ORIGIN && copy.ticket == 0);
    }

    CHECK(first_close(context, owner) == POLYGLUE_OK);
    return 0;
}
