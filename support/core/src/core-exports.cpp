#include "core-functions.hpp"
#include "runtime-failure.hpp"

// clang-format off
#define POLYGLUE_EXPORT_STATUS(function, member, parameters, arguments) \
    extern "C" polyglue_status POLYGLUE_CALL function POLYGLUE_WITH_DETAILS parameters { \
        if (!polyglue::RuntimeFailure::validOutput(details)) { \
            return polyglue::Status::InvalidArgument; \
        } \
        return polyglue::RuntimeFailure::report(details, #function, polyglue::CoreFunctions::member arguments); \
    }
#define POLYGLUE_EXPORT_DIRECT(function, member, parameters, arguments)
#define POLYGLUE_EXPORT_VALUE(result, function, member, parameters, arguments)
#define POLYGLUE_EXPORT_VOID(function, member, parameters, arguments)
// clang-format on

// Every exported function comes from the frozen table, so none can skip its error details.
POLYGLUE_BOOTSTRAP_FUNCTIONS(POLYGLUE_EXPORT_STATUS, POLYGLUE_EXPORT_DIRECT, POLYGLUE_EXPORT_VALUE, POLYGLUE_EXPORT_VOID)
