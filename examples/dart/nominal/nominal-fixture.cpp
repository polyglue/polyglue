#include <array>
#include <cstdint>
#include <polyglue/dart-attachment.hpp>

#include "household-interop.h"

namespace dart = polyglue::dart;

extern "C" POLYGLUE_DART_EXPORT polyglue_status POLYGLUE_CALL polyglue_dart_invoke_household_configuration_select(dart::Attachment*, const polyglue_token*, const std::uint64_t*, const polyglue::detail::ByteValues*, std::uint64_t*, polyglue::detail::ByteValues*, polyglue_error_details**);

// Sends oversized enum and flags words through the Dart call of the current configuration service.
extern "C" POLYGLUE_DART_EXPORT polyglue_status POLYGLUE_CALL polyglue_fixture_reject_words(dart::Attachment* attachment) {
    polyglue::abi::Token owner{};
    const auto found = get_configuration_service(&owner);

    if (found != polyglue::Status::Ok) {
        return found;
    }

    const std::array<std::uint64_t, 2> invalidEnum{0x100000007ull, 1};
    const std::array<std::uint64_t, 2> invalidFlags{7, 0x100000001ull};
    std::uint64_t result = 99;
    const auto enumStatus = polyglue_dart_invoke_household_configuration_select(attachment, &owner, invalidEnum.data(), nullptr, &result, nullptr, nullptr);
    const auto flagsStatus = polyglue_dart_invoke_household_configuration_select(attachment, &owner, invalidFlags.data(), nullptr, &result, nullptr, nullptr);
    const auto released = polyglue_provider_release(owner, nullptr);

    if (enumStatus != polyglue::Status::InvalidArgument || flagsStatus != polyglue::Status::InvalidArgument || result != 99) {
        return polyglue::Status::InternalError;
    }

    return released;
}
