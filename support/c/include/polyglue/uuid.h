#ifndef POLYGLUE_UUID_H
#define POLYGLUE_UUID_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* A uuid is 16 bytes in network order, so byte 0 is the most significant byte of the canonical text form. */
typedef struct polyglue_uuid {
    uint8_t bytes[16];
} polyglue_uuid;

#ifdef __cplusplus
}

// The C++ names of this header's types and constants.
namespace polyglue::abi {

using Uuid = polyglue_uuid;

}  // namespace polyglue::abi
#endif

#endif
