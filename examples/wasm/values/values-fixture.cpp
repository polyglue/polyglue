#include <emscripten.h>

#include "values-interop.h"

extern "C" EMSCRIPTEN_KEEPALIVE polyglue_status polyglue_fixture_set_service() {
    return set_cpp_value_store_service();
}

extern "C" EMSCRIPTEN_KEEPALIVE polyglue_status polyglue_fixture_verify_service() {
    return verify_value_store_service();
}
