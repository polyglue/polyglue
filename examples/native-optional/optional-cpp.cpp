#include <cstdlib>

#include "managed-fixture.h"

int main() {
    pg_token context{};
    pg_token owner{};

    if (pg_context_open(&context) != PG_OK || pg_optional_fixture_bind(context, &owner) != PG_OK) {
        return EXIT_FAILURE;
    }

    const auto verified = pg_optional_fixture_verify(context, owner);
    const auto released = pg_provider_release(owner);
    const auto closed = pg_context_close(context);
    const auto disposed = pg_context_release(context);
    return verified == PG_OK && released == PG_OK && closed == PG_OK && disposed == PG_OK ? EXIT_SUCCESS : EXIT_FAILURE;
}
