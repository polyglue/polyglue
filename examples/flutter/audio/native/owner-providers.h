#ifndef FLUTTER_OWNER_PROVIDERS_H
#define FLUTTER_OWNER_PROVIDERS_H

#include <polyglue/abi.h>
#include <stdint.h>

// The live providers of the process runtime and the status of reading them, returned by value so Dart reads them without allocating.
typedef struct flutter_owner_providers {
    polyglue_status status;
    uint64_t live;
} flutter_owner_providers;

#endif
