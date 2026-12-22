#include "values-handover.h"

#include "values-interop.h"

void set_c_store_service(value_fixture* fixture) {
    polyglue_token context = POLYGLUE_TOKEN_INIT;
    polyglue_token owner = POLYGLUE_TOKEN_INIT;
    REQUIRE(polyglue_runtime_context(&context, NULL) == POLYGLUE_OK);
    REQUIRE(bind_c_store(context, fixture, &owner) == POLYGLUE_OK);
    REQUIRE(polyglue_service_set(messages_store_service_key(), owner, NULL) == POLYGLUE_OK);
    REQUIRE(polyglue_provider_release(owner, NULL) == POLYGLUE_OK);
}

void check_cpp_store_from_c(void) {
    polyglue_token owner = POLYGLUE_TOKEN_INIT;
    REQUIRE(set_cpp_value_store_service() == POLYGLUE_OK);
    REQUIRE(get_value_store_service(&owner) == POLYGLUE_OK);
    check_c_values(owner);
    REQUIRE(polyglue_provider_release(owner, NULL) == POLYGLUE_OK);
}
