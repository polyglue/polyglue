#include <array>
#include <polyglue/byte-values.hpp>
#include <polyglue/dart-attachment.hpp>

#include "values-interop.h"

namespace dart = polyglue::dart;

extern "C" POLYGLUE_DART_EXPORT polyglue_status POLYGLUE_CALL polyglue_dart_invoke_messages_store_text(dart::Attachment*, const polyglue_token*, const std::uint64_t*, const polyglue::detail::ByteValues*, std::uint64_t*, polyglue::detail::ByteValues*, polyglue_error_details**);

// Sends absent and invalid UTF-8 text through the Dart call of the current store service.
extern "C" POLYGLUE_DART_EXPORT polyglue_status POLYGLUE_CALL polyglue_fixture_reject_values(dart::Attachment* attachment) {
    const auto input = polyglue::detail::ByteValues::create(1);
    const auto output = polyglue::detail::ByteValues::create(1);

    if (!input || !output) {
        return polyglue::Status::ResourceExhausted;
    }

    const std::array<std::uint8_t, 2> invalidUtf8{0xc0, 0x80};
    polyglue::abi::Token owner{};
    const auto found = get_value_store_service(&owner);

    if (found != polyglue::Status::Ok) {
        return found;
    }

    const std::uint64_t arguments = 0;
    std::uint64_t result = 0;
    const auto missing = polyglue_dart_invoke_messages_store_text(attachment, &owner, &arguments, input.get(), &result, output.get(), nullptr);
    const auto borrowed = input->borrow(0, {invalidUtf8.data(), invalidUtf8.size()});
    const auto invalid = polyglue_dart_invoke_messages_store_text(attachment, &owner, &arguments, input.get(), &result, output.get(), nullptr);
    const auto released = polyglue_provider_release(owner, nullptr);

    if (borrowed != polyglue::Status::Ok || missing != polyglue::Status::InvalidArgument || invalid != polyglue::Status::InvalidArgument || output->has(0)) {
        return polyglue::Status::InternalError;
    }

    return released;
}
