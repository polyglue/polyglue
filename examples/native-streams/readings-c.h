#ifndef READINGS_C_CALLER_H
#define READINGS_C_CALLER_H

#ifdef __cplusplus
extern "C" {
#endif

/* Offers an undeclared enum value through a C stream producer, which the C ABI rejects. Returns 0 on success. */
int check_c_unit_offer(void);

/* Reads five readings in C, taking what has arrived and watching for the rest. Returns 0 when the reading started. */
int check_c_readings_start(void);

/* Returns -1 while the C reader is still reading, 0 after it read five ordered readings and the end, and 1 on a failure. */
int check_c_readings_result(void);
/* Reads the end of a stream that failed in C and checks the message its producer gave. Returns 0 on success. */
int check_c_broken(void);

#ifdef __cplusplus
}
#endif

#endif
