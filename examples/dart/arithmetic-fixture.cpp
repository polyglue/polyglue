#include <polyglue/dart-attachment.hpp>
#include <polyglue/service-registry.hpp>
#include <polyglue/status-guard.hpp>
#include <polyglue/status.hpp>
#include <thread>

#include "arithmetic.hpp"

namespace arithmetic::dart {

// Calls the current probe service from a thread the isolate did not start. That thread waits while the isolate runs the call, so the isolate stays free until finish joins the thread.
class ForeignCall {
   public:
    static polyglue::Status start() {
        if (worker.joinable()) {
            return polyglue::Status::InvalidState;
        }

        status = polyglue::Status::InternalError;
        // clang-format off
        worker = std::thread([] {
            status = polyglue::StatusGuard::run([] { polyglue::ServiceRegistry::get<arithmetic::Probe>()->reset(); });
        });
        // clang-format on
        return polyglue::Status::Ok;
    }

    static polyglue::Status finish() {
        if (!worker.joinable()) {
            return polyglue::Status::InvalidState;
        }

        worker.join();
        return status;
    }

   private:
    inline static std::thread worker;
    inline static polyglue::Status status = polyglue::Status::InternalError;
};

}  // namespace arithmetic::dart

extern "C" POLYGLUE_DART_EXPORT polyglue_status POLYGLUE_CALL polyglue_fixture_service_foreign_start() {
    return polyglue::StatusGuard::run(arithmetic::dart::ForeignCall::start);
}

extern "C" POLYGLUE_DART_EXPORT polyglue_status POLYGLUE_CALL polyglue_fixture_service_foreign_finish() {
    return polyglue::StatusGuard::run(arithmetic::dart::ForeignCall::finish);
}
