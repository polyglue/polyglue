#include <emscripten.h>

#include "household-interop.h"

extern "C" EMSCRIPTEN_KEEPALIVE polyglue_status polyglue_fixture_set_service() {
    return set_cpp_configuration_service();
}

extern "C" EMSCRIPTEN_KEEPALIVE polyglue_status polyglue_fixture_verify_service() {
    return verify_configuration_service();
}
