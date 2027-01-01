#ifndef VAULT_FAULTS_H
#define VAULT_FAULTS_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Sets the C++ vault in its service slot. */
void vault_faults_install(void);

/* Fails the allocation at this index on the calling thread, counted from zero. */
void vault_faults_arm(int64_t point);

/* Stops failing allocations and returns 1 when the armed failure happened. */
int32_t vault_faults_disarm(void);

/* The number of live C++ allocations of the process. */
int64_t vault_faults_live(void);

/* The number of C++ allocations of the process so far. */
int64_t vault_faults_total(void);

/* Clears the vault's service slot. */
void vault_faults_clear(void);

#ifdef __cplusplus
}
#endif

#endif
