#include "responses-c.h"

#include <string.h>

#include "replies.h"

int check_c_replies_caller(void) {
    polyglue_token owner = POLYGLUE_TOKEN_INIT;

    if (polyglue_service_get(replies_service_service_key(), &owner, NULL) != POLYGLUE_OK) {
        return 1;
    }

    replies_flag invalid;
    replies_flag result;
    memset(&invalid, 0, sizeof(invalid));
    memset(&result, 0, sizeof(result));
    invalid.tag = 9;
    int failures = 0;
    failures += replies_service_toggle(owner, invalid, &result, NULL) != POLYGLUE_INVALID_ARGUMENT;
    failures += polyglue_provider_release(owner, NULL) != POLYGLUE_OK;
    return failures == 0 ? 0 : 1;
}
