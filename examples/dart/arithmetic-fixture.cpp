#include <polyglue/dart-attachment.hpp>
#include <polyglue/service-registry.hpp>
#include <polyglue/status-guard.hpp>
#include <polyglue/status.hpp>
#include <thread>

#include "arithmetic.hpp"

namespace arithmetic::dart {

// Calls the current probe service from a thread the isolate did not start.
class ForeignCall {
   public:
    static polyglue::Status run() {
        auto status = polyglue::Status::InternalError;
        // clang-format off
        std::thread worker([&status] {
            status = polyglue::StatusGuard::run([] { polyglue::ServiceRegistry::get<arithmetic::Probe>()->reset(); });
        });
        // clang-format on
        worker.join();
        return status;
    }
};

}  // namespace arithmetic::dart

// A thread the isolate did not start can never enter a Dart implementation synchronously.
extern "C" POLYGLUE_DART_EXPORT polyglue_status POLYGLUE_CALL polyglue_fixture_service_foreign_call() {
    return polyglue::StatusGuard::run(arithmetic::dart::ForeignCall::run);
}
