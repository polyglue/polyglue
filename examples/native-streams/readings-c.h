#ifndef READINGS_C_CALLER_H
#define READINGS_C_CALLER_H

#ifdef __cplusplus
extern "C" {
#endif

/* Offers an undeclared enum value through a C stream producer, which the C ABI rejects. Returns 0 on success. */
int check_c_unit_offer(void);

#ifdef __cplusplus
}
#endif

#endif
