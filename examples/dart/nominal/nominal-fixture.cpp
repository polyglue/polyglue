#include <array>
#include <cstdint>
#include <polyglue/dart-entry.hpp>

#include "modes-interop.h"

namespace dart = polyglue::dart;

extern "C" POLYGLUE_DART_EXPORT polyglue_status POLYGLUE_CALL polyglue_dart_invoke_polyglue_modes_call_configuration_select(dart::Attachment*, const polyglue_token*, const std::uint64_t*, const polyglue::detail::ByteValues*, std::uint64_t*, polyglue::detail::ByteValues*, polyglue_error_details**);

extern "C" POLYGLUE_DART_EXPORT polyglue_status POLYGLUE_CALL polyglue_fixture_set_native() {
    return set_cpp_configuration_service();
}

extern "C" POLYGLUE_DART_EXPORT polyglue_status POLYGLUE_CALL polyglue_fixture_verify(dart::Attachment* attachment) {
    const dart::Entry entry(attachment);
    return verify_configuration_service();
}

// Sends oversized enum and flags words through the Dart call of the current configuration service.
extern "C" POLYGLUE_DART_EXPORT polyglue_status POLYGLUE_CALL polyglue_fixture_reject_words(dart::Attachment* attachment) {
    polyglue_token owner{};
    const auto found = get_configuration_service(&owner);

    if (found != POLYGLUE_OK) {
        return found;
    }

    const std::array<std::uint64_t, 2> invalidEnum{0x100000007ull, 1};
    const std::array<std::uint64_t, 2> invalidFlags{7, 0x100000001ull};
    std::uint64_t result = 99;
    const auto enumStatus = polyglue_dart_invoke_polyglue_modes_call_configuration_select(attachment, &owner, invalidEnum.data(), nullptr, &result, nullptr, nullptr);
    const auto flagsStatus = polyglue_dart_invoke_polyglue_modes_call_configuration_select(attachment, &owner, invalidFlags.data(), nullptr, &result, nullptr, nullptr);
    const auto released = polyglue_provider_release(owner);

    if (enumStatus != POLYGLUE_INVALID_ARGUMENT || flagsStatus != POLYGLUE_INVALID_ARGUMENT || result != 99) {
        return POLYGLUE_INTERNAL_ERROR;
    }

    return released;
}
