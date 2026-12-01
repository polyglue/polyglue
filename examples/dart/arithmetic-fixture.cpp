#include <memory>
#include <polyglue/dart-entry.hpp>
#include <thread>

#include "arithmetic-providers.hpp"

namespace dart = polyglue::dart;

extern "C" POLYGLUE_DART_EXPORT polyglue_status POLYGLUE_CALL polyglue_fixture_bind(const polyglue_token* context, polyglue_token* owner) {
    return arithmetic::ArithmeticProviders::bind(*context, owner);
}

extern "C" POLYGLUE_DART_EXPORT polyglue_status POLYGLUE_CALL polyglue_fixture_verify(dart::Attachment* attachment, const polyglue_token* owner) {
    const dart::Entry entry(attachment);
    return arithmetic::ArithmeticProviders::verify(*owner);
}

extern "C" POLYGLUE_DART_EXPORT polyglue_status POLYGLUE_CALL polyglue_fixture_foreign_call(dart::Attachment*, const polyglue_token* owner) {
    try {
        polyglue_status status = POLYGLUE_INTERNAL_ERROR;
        // clang-format off
        std::thread worker([&] {
            status = polyglue_arithmetic_call_probe_reset(*owner);
        });
        // clang-format on
        worker.join();
        return status;
    } catch (...) {
        return POLYGLUE_INTERNAL_ERROR;
    }
}

extern "C" POLYGLUE_DART_EXPORT polyglue_token* POLYGLUE_CALL polyglue_fixture_retain(dart::Attachment*, const polyglue_token* owner) {
    auto copy = std::unique_ptr<polyglue_token>(new (std::nothrow) polyglue_token{});
    return copy && polyglue_provider_retain(*owner, copy.get()) == POLYGLUE_OK ? copy.release() : nullptr;
}

extern "C" POLYGLUE_DART_EXPORT polyglue_status POLYGLUE_CALL polyglue_fixture_release_on_thread(polyglue_token* owner) {
    const std::unique_ptr<polyglue_token> copy(owner);
    try {
        polyglue_status status = POLYGLUE_INTERNAL_ERROR;
        // clang-format off
        std::thread worker([&] {
            status = polyglue_provider_release(*copy);
        });
        // clang-format on
        worker.join();
        return status;
    } catch (...) {
        return POLYGLUE_INTERNAL_ERROR;
    }
}

// C++ sets its own probe as the service, as a C++ core does at startup.
extern "C" POLYGLUE_DART_EXPORT polyglue_status POLYGLUE_CALL polyglue_fixture_service_set_native() {
    polyglue_token context{};
    polyglue_token owner{};
    auto status = polyglue_runtime_context(&context);

    if (status == POLYGLUE_OK) {
        status = arithmetic::ArithmeticProviders::bind(context, &owner);
    }

    if (status != POLYGLUE_OK) {
        return status;
    }

    status = polyglue_service_set(polyglue_arithmetic_interface_probe_service_key(), owner);
    const auto released = polyglue_provider_release(owner);
    return status != POLYGLUE_OK ? status : released;
}

// C++ calls the current probe service while the isolate is calling into native code, which lets a Dart implementation run.
extern "C" POLYGLUE_DART_EXPORT polyglue_status POLYGLUE_CALL polyglue_fixture_service_verify(dart::Attachment* attachment) {
    const dart::Entry entry(attachment);
    polyglue_token service{};
    const auto found = polyglue_service_get(polyglue_arithmetic_interface_probe_service_key(), &service);

    if (found != POLYGLUE_OK) {
        return found;
    }

    const auto status = arithmetic::ArithmeticProviders::verify(service);
    const auto released = polyglue_provider_release(service);
    return status != POLYGLUE_OK ? status : released;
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
                status = polyglue_arithmetic_call_probe_reset(service);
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
