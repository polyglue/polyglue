#ifndef POLYGLUE_WIRE_H
#define POLYGLUE_WIRE_H

/* The bridge of the languages that cannot read the objects of C++, which are Dart, C# and WebAssembly. The values of a call cross as one block of bytes in the order of the IDL. The format is private to one version of the support. */

#include <polyglue/async.h>
#include <polyglue/error-details.h>
#include <polyglue/value.h>

#ifdef __cplusplus
extern "C" {
#endif

/* A function of the module that another language finds by its name. */
#ifdef _WIN32
#define POLYGLUE_WIRE_API __declspec(dllexport)
#else
#define POLYGLUE_WIRE_API __attribute__((visibility("default"), used))
#endif

/* One call into the module. The caller fills in the owner of the object and the arguments, and the call writes the rest. */
typedef struct polyglue_wire_call {
    polyglue_token self;
    polyglue_bytes_view arguments;
    /* The result, which borrows from the owner. */
    polyglue_bytes_view result;
    /* The owner of the result, or the operation that an async call started. */
    polyglue_token owner;
    polyglue_error_details* details;
} polyglue_wire_call;

/* One call of the module to an object of the language. The arguments are borrowed until the call returns, or until polyglue_async_end when it is async. */
typedef struct polyglue_wire_request {
    void* object;
    /* The position of the method, with the inherited ones first. */
    uint32_t method;
    polyglue_bytes_view arguments;
    /* Takes the result as bytes through polyglue_submit. It is NULL for an async call, which finishes its completion instead. */
    polyglue_reply* reply;
    polyglue_completion completion;
    polyglue_error_details* details;
} polyglue_wire_request;

/* The functions through which the module reaches the objects of one language. */
typedef struct polyglue_wire_host {
    polyglue_status(POLYGLUE_CALL* call)(polyglue_wire_request* request);
    polyglue_destroy destroy;
} polyglue_wire_host;

/* An object of the language that becomes an owner of the module. The language keeps the object when the call fails. */
typedef struct polyglue_wire_object {
    const polyglue_wire_host* host;
    void* object;
    /* The attachment of the language, which the owner ends with. */
    polyglue_token attachment;
    polyglue_token owner;
    polyglue_error_details* details;
} polyglue_wire_object;

#ifdef __cplusplus
}

// The C++ names of this header's types and constants.
namespace polyglue::abi {

using WireCall = polyglue_wire_call;
using WireRequest = polyglue_wire_request;
using WireHost = polyglue_wire_host;
using WireObject = polyglue_wire_object;

}  // namespace polyglue::abi
#endif

#endif
