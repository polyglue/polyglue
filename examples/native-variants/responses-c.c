#include "responses-c.h"

#include <polyglue/service.h>
#include <replies/flag.h>
#include <replies/service.h>

int check_c_replies_caller(void) {
    const uint8_t level = 7;
    const replies_flag on = {REPLIES_FLAG_ON, NULL};
    const replies_flag seven = {REPLIES_FLAG_LEVEL, &level};
    const replies_flag undeclared = {9, NULL};
    const replies_flag incomplete = {REPLIES_FLAG_LEVEL, NULL};
    polyglue_token service = POLYGLUE_TOKEN_INIT;
    polyglue_token owner = POLYGLUE_TOKEN_INIT;
    replies_flag result;

    if (polyglue_service_get(polyglue_service("replies.Service"), &service, NULL) != POLYGLUE_OK) {
        return 1;
    }

    int failures = 0;
    failures += replies_service_toggle(service, on, &result, &owner, NULL) != POLYGLUE_OK || result.tag != REPLIES_FLAG_OFF;
    polyglue_value_clear(&owner);
    failures += replies_service_toggle(service, seven, &result, &owner, NULL) != POLYGLUE_OK || result.tag != REPLIES_FLAG_LEVEL || *(const uint8_t*)result.value != 8;
    polyglue_value_clear(&owner);
    failures += replies_service_toggle(service, undeclared, &result, &owner, NULL) != POLYGLUE_INVALID_ARGUMENT;
    failures += replies_service_toggle(service, incomplete, &result, &owner, NULL) != POLYGLUE_INVALID_ARGUMENT;
    failures += polyglue_provider_release(service, NULL) != POLYGLUE_OK;
    return failures == 0 ? 0 : 1;
}
