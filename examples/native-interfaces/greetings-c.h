#ifndef GREETINGS_CHECK_C_H
#define GREETINGS_CHECK_C_H

#ifdef __cplusplus
extern "C" {
#endif

// Sets a greeter written in C as the greeter service. Returns 0 on success.
int greetings_check_set_c_greeter(void);

// Counts the calls and destroys the C greeter has seen.
int greetings_check_c_greeter_calls(void);
int greetings_check_c_greeter_destroys(void);

// Creates a greeter from C through the registry service and keeps a relayed copy. Returns 0 on success.
int greetings_check_c_caller_create(void);

// Puts the relayed greeter in a badge and opens the badge again. Returns 0 on success.
int greetings_check_c_caller_badge(void);

// Releases the relayed greeter and the registry the C caller holds. Returns 0 on success.
int greetings_check_c_caller_release(void);

#ifdef __cplusplus
}
#endif

#endif
