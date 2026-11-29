#include <memory>
#include <polyglue/dart-entry.hpp>
#include <thread>

#include "arithmetic-providers.h"

namespace dart = polyglue::dart;

extern "C" PG_DART_EXPORT pg_status PG_CALL pg_fixture_bind(const pg_token* context, pg_token* owner) {
    return bind_arithmetic_provider(*context, owner);
}

extern "C" PG_DART_EXPORT pg_status PG_CALL pg_fixture_verify(dart::Attachment* attachment, const pg_token* owner) {
    const dart::Entry entry(attachment);
    return verify_arithmetic_provider(*owner);
}

extern "C" PG_DART_EXPORT pg_status PG_CALL pg_fixture_foreign_call(dart::Attachment*, const pg_token* owner) {
    try {
        pg_status status = PG_INTERNAL_ERROR;
        // clang-format off
        std::thread worker([&] {
            status = pg_arithmetic_call_probe_reset(*owner);
        });
        // clang-format on
        worker.join();
        return status;
    } catch (...) {
        return PG_INTERNAL_ERROR;
    }
}

extern "C" PG_DART_EXPORT pg_token* PG_CALL pg_fixture_retain(dart::Attachment*, const pg_token* owner) {
    auto copy = std::unique_ptr<pg_token>(new (std::nothrow) pg_token{});
    return copy && pg_provider_retain(*owner, copy.get()) == PG_OK ? copy.release() : nullptr;
}

extern "C" PG_DART_EXPORT pg_status PG_CALL pg_fixture_release_on_thread(pg_token* owner) {
    const std::unique_ptr<pg_token> copy(owner);
    try {
        pg_status status = PG_INTERNAL_ERROR;
        // clang-format off
        std::thread worker([&] {
            status = pg_provider_release(*copy);
        });
        // clang-format on
        worker.join();
        return status;
    } catch (...) {
        return PG_INTERNAL_ERROR;
    }
}
