#include "calendar-c.h"

#include "agenda.h"

int check_c_calendar_caller(void) {
    polyglue_token owner = POLYGLUE_TOKEN_INIT;

    if (polyglue_service_get(agenda_calendar_service_key(), &owner, NULL) != POLYGLUE_OK) {
        return 1;
    }

    polyglue_date result = 0;
    int failures = 0;
    failures += agenda_calendar_next(owner, POLYGLUE_DATE_MAX + 1, &result, NULL) != POLYGLUE_INVALID_ARGUMENT;
    failures += agenda_calendar_next(owner, POLYGLUE_DATE_MIN, &result, NULL) != POLYGLUE_OK || result != POLYGLUE_DATE_MIN + 1;
    failures += polyglue_provider_release(owner, NULL) != POLYGLUE_OK;
    return failures == 0 ? 0 : 1;
}
