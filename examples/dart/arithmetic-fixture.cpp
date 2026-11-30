#include <memory>
#include <polyglue/dart-entry.hpp>
#include <thread>

#include "arithmetic-providers.h"

namespace dart = polyglue::dart;

extern "C" POLYGLUE_DART_EXPORT polyglue_status POLYGLUE_CALL polyglue_fixture_bind(const polyglue_token* context, polyglue_token* owner) {
    return bind_arithmetic_provider(*context, owner);
}

extern "C" POLYGLUE_DART_EXPORT polyglue_status POLYGLUE_CALL polyglue_fixture_verify(dart::Attachment* attachment, const polyglue_token* owner) {
    const dart::Entry entry(attachment);
    return verify_arithmetic_provider(*owner);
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
