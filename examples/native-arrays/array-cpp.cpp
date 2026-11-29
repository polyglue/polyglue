#include <cstdlib>

#include "array-fixture.h"
#include "array-provider.h"

int main() {
    pg_token context{};
    pg_token cOwner{};
    pg_token cppOwner{};

    if (pg_context_open(&context) != PG_OK || pg_fixture_array_bind(context, &cOwner) != PG_OK || pg_fixture_array_bind_cpp(context, &cppOwner) != PG_OK) {
        return EXIT_FAILURE;
    }

    const bool passed = pg_fixture_array_check(context, cppOwner) && pg_fixture_array_check_cpp(context, cOwner);
    const bool released = pg_provider_release(cOwner) == PG_OK && pg_provider_release(cppOwner) == PG_OK;
    return passed && released && pg_context_close(context) == PG_OK && pg_context_release(context) == PG_OK ? EXIT_SUCCESS : EXIT_FAILURE;
}
