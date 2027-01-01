#include "c-clerk.h"

#include <pairs/clerk.h>
#include <polyglue/service.h>
#include <stdio.h>
#include <stdlib.h>

static polyglue_status clerk_name(void* cookie, polyglue_reply* reply, polyglue_error_details** details) {
    char name[16];
    snprintf(name, sizeof(name), "c:%d", (int)*(const int32_t*)cookie);
    const polyglue_bytes_view result = polyglue_text(name);
    return polyglue_submit(reply, &result, sizeof(result), details);
}

polyglue_status c_clerk_set(const polyglue_token* scope, int32_t number) {
    static const pairs_clerk_table table = {clerk_name};
    polyglue_token clerk = POLYGLUE_TOKEN_INIT;
    int32_t* const state = (int32_t*)malloc(sizeof(*state));

    if (!state) {
        return POLYGLUE_RESOURCE_EXHAUSTED;
    }

    *state = number;
    polyglue_status status = pairs_clerk_implement(&table, state, free, scope, &clerk, NULL);

    if (status != POLYGLUE_OK) {
        free(state);
        return status;
    }

    status = polyglue_service_set(polyglue_service("pairs.Clerk"), clerk, NULL);
    polyglue_provider_release(clerk, NULL);
    return status;
}
