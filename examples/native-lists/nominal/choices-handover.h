#ifndef NOMINAL_LISTS_CHOICES_HANDOVER_H
#define NOMINAL_LISTS_CHOICES_HANDOVER_H

#ifdef __cplusplus
extern "C" {
#endif

/* Creates the C choices and puts them in the service slot. Returns 0 on success. */
int set_c_choices_service(void);

/* Calls the choices in the service slot from C and releases what it holds. Returns 0 on success. */
int check_c_choices_caller(void);

#ifdef __cplusplus
}
#endif

#endif
