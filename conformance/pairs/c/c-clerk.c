#include "c-clerk.h"

#include <stdio.h>
#include <stdlib.h>

static polyglue_status POLYGLUE_CALL clerk_name(void* cookie, pairs_clerk_name_submit submit, void* resultCookie, polyglue_error_details** details) {
    (void)details;
    char name[16];
    snprintf(name, sizeof(name), "c:%d", (int)*(const int32_t*)cookie);
    return submit(resultCookie, polyglue_error_text(name));
}

static void POLYGLUE_CALL release_memory(void* cookie) {
    free(cookie);
}

polyglue_status c_clerk_set(polyglue_token scope, int32_t number) {
    static const pairs_clerk_table table = {{POLYGLUE_ABI_VERSION, sizeof(pairs_clerk_table)}, clerk_name};
    polyglue_token clerk = POLYGLUE_TOKEN_INIT;
    int32_t* const state = (int32_t*)malloc(sizeof(*state));

    if (!state) {
        return POLYGLUE_RESOURCE_EXHAUSTED;
    }

    *state = number;
    polyglue_status status = pairs_clerk_bind(scope, &table, state, release_memory, &clerk);

    if (status != POLYGLUE_OK) {
        free(state);
        return status;
    }

    status = polyglue_service_set(pairs_clerk_service_key(), clerk, NULL);
    polyglue_provider_release(clerk, NULL);
    return status;
}
