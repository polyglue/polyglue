#include <cstdlib>

#include "managed-fixture.h"
#include "polyglue-native.h"

// The C++ preferences service is set in its slot and called back through the C ABI.
int main() {
    const auto set = polyglue_optional_fixture_set_service();
    const auto verified = polyglue_optional_fixture_verify_service();
    const auto cleared = polyglue_service_clear(polyglue_preferences_interface_preferences_service_key());
    return set == POLYGLUE_OK && verified == POLYGLUE_OK && cleared == POLYGLUE_OK ? EXIT_SUCCESS : EXIT_FAILURE;
}
