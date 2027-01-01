#ifndef NOMINAL_LISTS_CHOICES_FIXTURE_H
#define NOMINAL_LISTS_CHOICES_FIXTURE_H

#include <polyglue/abi.h>

#ifdef __cplusplus
extern "C" {
#endif

polyglue_status create_c_choices(polyglue_token* choices);

/* Finishes the call of confirm that the C choices keep. An empty list finishes with a value that is no availability, which the runtime refuses. */
void finish_c_choices(void);

/* Checks the choices from C. The finish function ends the calls that the choices keep, and it is NULL for choices that answer at once. */
void check_c_choices(polyglue_token choices, void (*finish)(void));

#ifdef __cplusplus
}
#endif

#endif
