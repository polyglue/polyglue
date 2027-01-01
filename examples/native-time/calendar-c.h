#ifndef CALENDAR_C_CALLER_H
#define CALENDAR_C_CALLER_H

#ifdef __cplusplus
extern "C" {
#endif

/* Calls the calendar in the service slot from C with dates and times in and out of range. Returns 0 on success. */
int check_c_calendar_caller(void);

#ifdef __cplusplus
}
#endif

#endif
