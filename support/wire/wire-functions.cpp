#include <polyglue/bootstrap-functions.h>
#include <polyglue/bootstrap.h>
#include <polyglue/wire.h>

// A language of the wire finds the functions of the runtime in the app binary by their names, such as polyglue_async_take_wire. The runtime itself stays hidden, so two binaries of one process never share it by accident.
// clang-format off
#define POLYGLUE_WIRE_STATUS(function, member, parameters, arguments) \
    extern "C" POLYGLUE_WIRE_API polyglue_status function##_wire POLYGLUE_WITH_DETAILS parameters { return function POLYGLUE_PASS_DETAILS arguments; }
#define POLYGLUE_WIRE_DIRECT(function, member, parameters, arguments) \
    extern "C" POLYGLUE_WIRE_API polyglue_status function##_wire parameters { return function arguments; }
#define POLYGLUE_WIRE_VALUE(result, function, member, parameters, arguments) \
    extern "C" POLYGLUE_WIRE_API result function##_wire parameters { return function arguments; }
#define POLYGLUE_WIRE_VOID(function, member, parameters, arguments) \
    extern "C" POLYGLUE_WIRE_API void function##_wire parameters { function arguments; }
// clang-format on

POLYGLUE_BOOTSTRAP_FUNCTIONS(POLYGLUE_WIRE_STATUS, POLYGLUE_WIRE_DIRECT, POLYGLUE_WIRE_VALUE, POLYGLUE_WIRE_VOID)
