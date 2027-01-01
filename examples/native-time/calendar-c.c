#include "calendar-c.h"

#include <agenda/bell.h>
#include <agenda/calendar.h>
#include <agenda/shift.h>
#include <agenda/week.h>
#include <polyglue/service.h>
#include <polyglue/time.h>

static const polyglue_time hour = INT64_C(3600000000);

/* A date outside of the years 0001 to 9999 is refused as an argument, inside a list and as a result. */
static int check_dates(polyglue_token calendar) {
    const polyglue_date tooLate = POLYGLUE_DATE_MAX + 1;
    const agenda_week week = {{&tooLate, 1}, {NULL, 0}, {NULL, 0}};
    polyglue_token owner = POLYGLUE_TOKEN_INIT;
    polyglue_date date = 0;
    agenda_week reversed;
    int failures = 0;
    failures += agenda_calendar_next(calendar, tooLate, &date, NULL) != POLYGLUE_INVALID_ARGUMENT;
    failures += agenda_calendar_next(calendar, POLYGLUE_DATE_MIN, &date, NULL) != POLYGLUE_OK || date != POLYGLUE_DATE_MIN + 1;
    failures += agenda_calendar_next(calendar, POLYGLUE_DATE_MAX, &date, NULL) != POLYGLUE_INVALID_DESCRIPTOR || date != POLYGLUE_DATE_MIN + 1;
    failures += agenda_calendar_reverse(calendar, week, &reversed, &owner, NULL) != POLYGLUE_INVALID_ARGUMENT;
    return failures;
}

/* A time outside of one day is refused as an argument, as a result, in a variant and in every field of a record. */
static int check_times(polyglue_token calendar) {
    const polyglue_time early = -1;
    const polyglue_time late = POLYGLUE_TIME_MAX + 1;
    const agenda_bell bell = {AGENDA_BELL_AT, &late};
    const agenda_shift lateStart = {late, NULL, {NULL, 0}};
    const agenda_shift earlyPause = {hour, &early, {NULL, 0}};
    const agenda_shift lateBell = {hour, NULL, {&late, 1}};
    polyglue_token owner = POLYGLUE_TOKEN_INIT;
    polyglue_time time = 0;
    agenda_bell swung;
    agenda_shift worked;
    int failures = 0;
    failures += agenda_calendar_move_time(calendar, 9 * hour, &time, NULL) != POLYGLUE_OK || time != 10 * hour;
    failures += agenda_calendar_move_time(calendar, late, &time, NULL) != POLYGLUE_INVALID_ARGUMENT;
    failures += agenda_calendar_move_time(calendar, early, &time, NULL) != POLYGLUE_INVALID_ARGUMENT;
    failures += agenda_calendar_move_time(calendar, 23 * hour, &time, NULL) != POLYGLUE_INVALID_DESCRIPTOR || time != 10 * hour;
    failures += agenda_calendar_swing(calendar, bell, &swung, &owner, NULL) != POLYGLUE_INVALID_ARGUMENT;
    failures += agenda_calendar_work(calendar, lateStart, &worked, &owner, NULL) != POLYGLUE_INVALID_ARGUMENT;
    failures += agenda_calendar_work(calendar, earlyPause, &worked, &owner, NULL) != POLYGLUE_INVALID_ARGUMENT;
    failures += agenda_calendar_work(calendar, lateBell, &worked, &owner, NULL) != POLYGLUE_INVALID_ARGUMENT;
    return failures;
}

int check_c_calendar_caller(void) {
    polyglue_token calendar = POLYGLUE_TOKEN_INIT;

    if (polyglue_service_get(polyglue_service("agenda.Calendar"), &calendar, NULL) != POLYGLUE_OK) {
        return 1;
    }

    const int failures = check_dates(calendar) + check_times(calendar);
    const polyglue_status released = polyglue_provider_release(calendar, NULL);
    return failures == 0 && released == POLYGLUE_OK ? 0 : 1;
}
