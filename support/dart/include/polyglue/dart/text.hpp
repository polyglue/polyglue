#ifndef POLYGLUE_DART_TEXT_HPP
#define POLYGLUE_DART_TEXT_HPP

#include <polyglue/error-details.h>

#include <cstdint>

namespace polyglue::dart {

// The reasons the support itself gives for a call that never reached Dart code.
class Text {
   public:
    Text() = delete;

    static constexpr const char* isolateEnded = "The isolate that runs this Dart implementation has ended";
    static constexpr const char* finalizer = "A finalizer or a leaf call on the isolate thread cannot run Dart code";
    static constexpr const char* cancelled = "The caller cancelled the call before it started";

    static Status refuse(abi::ErrorDetails** details, Status status, const char* message) noexcept {
        polyglue_error_details_publish(details, status, abi::BytesView{}, polyglue_text("entry"), polyglue_text(message));
        return status;
    }
};

}  // namespace polyglue::dart

#endif
