#ifndef CONFORMANCE_PAIRS_C_CLERK_H
#define CONFORMANCE_PAIRS_C_CLERK_H

#include <polyglue/service.h>

#include "pairs.h"

/* Puts a new clerk of C in its slot. The scope is the runtime or an attachment. */
polyglue_status c_clerk_set(polyglue_token scope, int32_t number);

#endif
