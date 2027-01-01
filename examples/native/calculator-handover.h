#ifndef CALCULATOR_HANDOVER_H
#define CALCULATOR_HANDOVER_H

#ifdef __cplusplus
extern "C" {
#endif

/* Calls the calculator in the service slot from C. Returns 0 on success. */
int check_c_calculator_caller(void);

/* Binds the C calculator, which counts its destructions, and puts it in the service slot. Returns 0 on success. */
int set_c_calculator_service(unsigned* destructions);

#ifdef __cplusplus
}
#endif

#endif
