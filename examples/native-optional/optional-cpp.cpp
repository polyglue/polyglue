#include <cstdlib>

#include "managed-fixture.h"

int main() {
    polyglue_token context{};
    polyglue_token owner{};

    if (polyglue_context_open(&context) != POLYGLUE_OK || polyglue_optional_fixture_bind(context, &owner) != POLYGLUE_OK) {
        return EXIT_FAILURE;
    }

    const auto verified = polyglue_optional_fixture_verify(context, owner);
    const auto released = polyglue_provider_release(owner);
    const auto closed = polyglue_context_close(context);
    const auto disposed = polyglue_context_release(context);
    return verified == POLYGLUE_OK && released == POLYGLUE_OK && closed == POLYGLUE_OK && disposed == POLYGLUE_OK ? EXIT_SUCCESS : EXIT_FAILURE;
}
