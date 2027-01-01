#ifndef RESPONSES_C_CALLER_H
#define RESPONSES_C_CALLER_H

#ifdef __cplusplus
extern "C" {
#endif

/* Calls the service in its slot from C with declared cases, a tag it does not declare and a case without its value. Returns 0 on success. */
int check_c_replies_caller(void);

#ifdef __cplusplus
}
#endif

#endif
