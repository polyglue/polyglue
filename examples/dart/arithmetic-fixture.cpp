#include <polyglue/dart-entry.hpp>
#include <thread>

#include "arithmetic-providers.hpp"

namespace dart = polyglue::dart;

// C++ sets its own probe as the service, as a C++ core does at startup.
extern "C" POLYGLUE_DART_EXPORT polyglue_status POLYGLUE_CALL polyglue_fixture_service_set_native() {
    return arithmetic::ArithmeticProviders::setService();
}

// C++ calls the current probe service while the isolate is calling into native code, which lets a Dart implementation run.
extern "C" POLYGLUE_DART_EXPORT polyglue_status POLYGLUE_CALL polyglue_fixture_service_verify(dart::Attachment* attachment) {
    const dart::Entry entry(attachment);
    return arithmetic::ArithmeticProviders::verifyService();
}

// A thread the isolate did not start can never enter a Dart implementation synchronously.
extern "C" POLYGLUE_DART_EXPORT polyglue_status POLYGLUE_CALL polyglue_fixture_service_foreign_call() {
    try {
        polyglue_status status = POLYGLUE_INTERNAL_ERROR;
        // clang-format off
        std::thread worker([&] {
            polyglue_token service{};
            status = polyglue_service_get(polyglue_arithmetic_interface_probe_service_key(), &service);

            if (status == POLYGLUE_OK) {
                status = polyglue_arithmetic_call_probe_reset(service, nullptr);
                (void)polyglue_provider_release(service);
            }
        });
        // clang-format on
        worker.join();
        return status;
    } catch (...) {
        return POLYGLUE_INTERNAL_ERROR;
    }
}
