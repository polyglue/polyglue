#include <array>
#include <cstdint>
#include <polyglue/dart-entry.hpp>

#include "modes-interop.h"

namespace dart = polyglue::dart;

extern "C" PG_DART_EXPORT pg_status PG_CALL pg_dart_invoke_pg_modes_call_configuration_select(dart::Attachment*, const pg_token*, const std::uint64_t*, const polyglue::ByteValues*, std::uint64_t*, polyglue::ByteValues*);

extern "C" PG_DART_EXPORT pg_status PG_CALL pg_fixture_bind(const pg_token* context, pg_token* owner) {
    return bind_cpp_configuration(*context, owner);
}

extern "C" PG_DART_EXPORT pg_status PG_CALL pg_fixture_verify(dart::Attachment* attachment, const pg_token* owner) {
    const dart::Entry entry(attachment);
    return verify_foreign_configuration(*owner);
}

extern "C" PG_DART_EXPORT pg_status PG_CALL pg_fixture_reject_words(dart::Attachment* attachment, const pg_token* owner) {
    const std::array<std::uint64_t, 2> invalid_enum{0x100000007ull, 1};
    const std::array<std::uint64_t, 2> invalid_flags{7, 0x100000001ull};
    std::uint64_t result = 99;
    const auto enum_status = pg_dart_invoke_pg_modes_call_configuration_select(attachment, owner, invalid_enum.data(), nullptr, &result, nullptr);
    const auto flags_status = pg_dart_invoke_pg_modes_call_configuration_select(attachment, owner, invalid_flags.data(), nullptr, &result, nullptr);
    return enum_status == PG_INVALID_ARGUMENT && flags_status == PG_INVALID_ARGUMENT && result == 99 ? PG_OK : PG_INTERNAL_ERROR;
}
