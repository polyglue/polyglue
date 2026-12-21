#ifndef POLYGLUE_FAILURE_DETAILS_HPP
#define POLYGLUE_FAILURE_DETAILS_HPP

#include <polyglue/error-details.h>

namespace polyglue {

// A failed completion or a failed stream end keeps its error details as a payload, which the core destroys with the operation or the end event.
class FailureDetails {
   public:
    static void POLYGLUE_CALL destroy(void* details) {
        polyglue_error_details_destroy(static_cast<abi::ErrorDetails*>(details));
    }
};

}  // namespace polyglue

#endif
