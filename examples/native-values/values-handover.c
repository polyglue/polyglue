#include "values-handover.h"

#include <messages/store.h>
#include <polyglue/service.h>

#include "values-interop.h"

void set_c_store_service(value_fixture* fixture) {
    polyglue_token store = POLYGLUE_TOKEN_INIT;
    REQUIRE(bind_c_store(fixture, &store) == POLYGLUE_OK);
    REQUIRE(polyglue_service_set(polyglue_service("messages.Store"), store, NULL) == POLYGLUE_OK);
    REQUIRE(polyglue_provider_release(store, NULL) == POLYGLUE_OK);
}

void check_cpp_store_from_c(void) {
    polyglue_token store = POLYGLUE_TOKEN_INIT;
    polyglue_token owner = POLYGLUE_TOKEN_INIT;
    polyglue_bytes_view answer;
    REQUIRE(set_cpp_value_store_service() == POLYGLUE_OK);
    REQUIRE(get_value_store_service(&store) == POLYGLUE_OK);
    check_c_values(store);

    /* The C++ store answers this text with one that is not UTF-8. */
    REQUIRE(messages_store_text(store, polyglue_text("bad result"), &answer, &owner, NULL) == POLYGLUE_INVALID_DESCRIPTOR);
    REQUIRE(polyglue_value_is_empty(owner));
    REQUIRE(polyglue_provider_release(store, NULL) == POLYGLUE_OK);
}
