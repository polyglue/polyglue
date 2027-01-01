#ifndef POLYGLUE_CORE_FUNCTIONS_HPP
#define POLYGLUE_CORE_FUNCTIONS_HPP

#include <polyglue/bootstrap.h>

namespace polyglue {

// The implementation of every fallible C ABI function. Each one only returns its status, and the exported function publishes the error details.
class CoreFunctions {
   public:
#define POLYGLUE_CORE_STATUS(function, member, parameters, arguments) static polyglue_status member parameters;
#define POLYGLUE_CORE_DIRECT(function, member, parameters, arguments)
#define POLYGLUE_CORE_VALUE(result, function, member, parameters, arguments)
#define POLYGLUE_CORE_VOID(function, member, parameters, arguments)
    POLYGLUE_BOOTSTRAP_FUNCTIONS(POLYGLUE_CORE_STATUS, POLYGLUE_CORE_DIRECT, POLYGLUE_CORE_VALUE, POLYGLUE_CORE_VOID)
#undef POLYGLUE_CORE_STATUS
#undef POLYGLUE_CORE_DIRECT
#undef POLYGLUE_CORE_VALUE
#undef POLYGLUE_CORE_VOID
};

}  // namespace polyglue

#endif
