#include "list-handover.h"

#include <stdio.h>
#include <stdlib.h>

#include "list-fixture.h"
#include "lists.h"

#define REQUIRE(condition)                                                  \
    do {                                                                    \
        if (!(condition)) {                                                 \
            fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #condition); \
            abort();                                                        \
        }                                                                   \
    } while (0)

static polyglue_token context = POLYGLUE_TOKEN_INIT;
static polyglue_token cOwner = POLYGLUE_TOKEN_INIT;
static polyglue_token slotOwner = POLYGLUE_TOKEN_INIT;

void bind_c_list_handover(void) {
    REQUIRE(polyglue_runtime_context(&context, NULL) == POLYGLUE_OK);
    REQUIRE(bind_c_list_store(context, &cOwner) == POLYGLUE_OK);
}

void check_c_list_callers(void) {
    REQUIRE(polyglue_service_get(lists_store_service_key(), &slotOwner, NULL) == POLYGLUE_OK);
    check_c_list_consumer(cOwner);
    check_c_list_consumer(slotOwner);
    check_c_list_capture(context, cOwner);
    check_c_scalar_lists(context, cOwner);
    check_c_scalar_lists(context, slotOwner);
}

void set_c_list_store_service(void) {
    REQUIRE(polyglue_service_set(lists_store_service_key(), cOwner, NULL) == POLYGLUE_OK);
}

void release_c_list_store(void) {
    REQUIRE(polyglue_provider_release(cOwner, NULL) == POLYGLUE_OK);
    REQUIRE(polyglue_provider_release(slotOwner, NULL) == POLYGLUE_OK);
}
