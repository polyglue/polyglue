#ifndef POLYGLUE_DART_FAILURE_HPP
#define POLYGLUE_DART_FAILURE_HPP

#include <polyglue/abi.h>
#include <polyglue/error-details.h>

#include <cstdint>
#include <memory>
#include <string_view>

namespace polyglue::dart {

// Owns the details a Dart implementation reports for one failure until the native caller takes them.
class Failure {
   public:
    // Publishes the reported details to the caller. A failure that names no operation or phase gets the operation it ran in and the provider phase.
    static void publish(abi::ErrorDetails** details, Status status, const abi::ErrorDetails* reported, std::string_view operationName) noexcept {
        const auto reportedOperation = polyglue_error_details_operation(reported);
        const auto reportedPhase = polyglue_error_details_phase(reported);
        const auto name = reportedOperation.size != 0 ? reportedOperation : abi::BytesView{reinterpret_cast<const std::uint8_t*>(operationName.data()), operationName.size()};
        const auto phase = reportedPhase.size != 0 ? reportedPhase : polyglue_error_text("provider");
        polyglue_error_details_publish(details, status, name, phase, polyglue_error_details_message(reported));
    }

    // Publishes the reason for a failure that happens outside the Dart implementation.
    static void explain(abi::ErrorDetails** details, Status status, const char* message) noexcept {
        polyglue_error_details_publish(details, status, abi::BytesView{}, polyglue_error_text("entry"), polyglue_error_text(message));
    }

    using Owner = std::unique_ptr<abi::ErrorDetails, decltype(&polyglue_error_details_destroy)>;

    static Owner own(abi::ErrorDetails* details) noexcept {
        return Owner(details, polyglue_error_details_destroy);
    }

    static constexpr const char* isolateEnded = "The isolate that runs this Dart implementation has ended";
};

}  // namespace polyglue::dart

#endif
