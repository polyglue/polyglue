#include <array>
#include <cstdint>
#include <polyglue/dart-entry.hpp>

#include "modes-interop.h"

namespace dart = polyglue::dart;

extern "C" POLYGLUE_DART_EXPORT polyglue_status POLYGLUE_CALL polyglue_dart_invoke_polyglue_modes_call_configuration_select(dart::Attachment*, const polyglue_token*, const std::uint64_t*, const polyglue::ByteValues*, std::uint64_t*, polyglue::ByteValues*);

extern "C" POLYGLUE_DART_EXPORT polyglue_status POLYGLUE_CALL polyglue_fixture_bind(const polyglue_token* context, polyglue_token* owner) {
    return bind_cpp_configuration(*context, owner);
}

extern "C" POLYGLUE_DART_EXPORT polyglue_status POLYGLUE_CALL polyglue_fixture_verify(dart::Attachment* attachment, const polyglue_token* owner) {
    const dart::Entry entry(attachment);
    return verify_foreign_configuration(*owner);
}

extern "C" POLYGLUE_DART_EXPORT polyglue_status POLYGLUE_CALL polyglue_fixture_reject_words(dart::Attachment* attachment, const polyglue_token* owner) {
    const std::array<std::uint64_t, 2> invalid_enum{0x100000007ull, 1};
    const std::array<std::uint64_t, 2> invalid_flags{7, 0x100000001ull};
    std::uint64_t result = 99;
    const auto enum_status = polyglue_dart_invoke_polyglue_modes_call_configuration_select(attachment, owner, invalid_enum.data(), nullptr, &result, nullptr);
    const auto flags_status = polyglue_dart_invoke_polyglue_modes_call_configuration_select(attachment, owner, invalid_flags.data(), nullptr, &result, nullptr);
    return enum_status == POLYGLUE_INVALID_ARGUMENT && flags_status == POLYGLUE_INVALID_ARGUMENT && result == 99 ? POLYGLUE_OK : POLYGLUE_INTERNAL_ERROR;
}
