#include "list-handover.h"

#include <polyglue/service.h>
#include <stdio.h>
#include <stdlib.h>

#include "list-fixture.h"

#define REQUIRE(condition)                                                  \
    do {                                                                    \
        if (!(condition)) {                                                 \
            fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #condition); \
            abort();                                                        \
        }                                                                   \
    } while (0)

static polyglue_token cStore = POLYGLUE_TOKEN_INIT;
static polyglue_token slotStore = POLYGLUE_TOKEN_INIT;

void create_c_list_handover(void) {
    REQUIRE(create_c_list_store(&cStore) == POLYGLUE_OK);
}

void check_c_list_callers(void) {
    REQUIRE(polyglue_service_get(polyglue_service("lists.Store"), &slotStore, NULL) == POLYGLUE_OK);
    check_c_list_consumer(cStore);
    check_c_list_consumer(slotStore);
    check_c_list_capture(cStore);
    check_c_list_results(cStore);
    check_c_list_results(slotStore);
    check_c_scalar_lists(cStore);
    check_c_scalar_lists(slotStore);
}

void set_c_list_store_service(void) {
    REQUIRE(polyglue_service_set(polyglue_service("lists.Store"), cStore, NULL) == POLYGLUE_OK);
}

void release_c_list_store(void) {
    REQUIRE(polyglue_provider_release(cStore, NULL) == POLYGLUE_OK);
    REQUIRE(polyglue_provider_release(slotStore, NULL) == POLYGLUE_OK);
}
