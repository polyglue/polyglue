#ifndef CONFORMANCE_PAIRS_C_CLERK_H
#define CONFORMANCE_PAIRS_C_CLERK_H

#include <polyglue/abi.h>
#include <stdint.h>

/* Puts a new clerk of C in its slot. The scope is an attachment, or NULL for the one that C and C++ share. */
polyglue_status c_clerk_set(const polyglue_token* scope, int32_t number);

#endif
