#include <array>
#include <polyglue/byte-values.hpp>
#include <polyglue/dart-entry.hpp>

#include "values-interop.h"

namespace dart = polyglue::dart;

extern "C" POLYGLUE_DART_EXPORT polyglue_status POLYGLUE_CALL polyglue_dart_invoke_polyglue_messages_call_store_text(dart::Attachment*, const polyglue_token*, const std::uint64_t*, const polyglue::detail::ByteValues*, std::uint64_t*, polyglue::detail::ByteValues*, polyglue_error_details**);

extern "C" POLYGLUE_DART_EXPORT polyglue_status POLYGLUE_CALL polyglue_fixture_set_native() {
    return set_cpp_value_store_service();
}

extern "C" POLYGLUE_DART_EXPORT polyglue_status POLYGLUE_CALL polyglue_fixture_verify(dart::Attachment* attachment) {
    const dart::Entry entry(attachment);
    return verify_value_store_service();
}

// Sends absent and invalid UTF-8 text through the Dart call of the current store service.
extern "C" POLYGLUE_DART_EXPORT polyglue_status POLYGLUE_CALL polyglue_fixture_reject_values(dart::Attachment* attachment) {
    const auto input = polyglue::detail::ByteValues::create(1);
    const auto output = polyglue::detail::ByteValues::create(1);

    if (!input || !output) {
        return POLYGLUE_RESOURCE_EXHAUSTED;
    }

    const std::array<std::uint8_t, 2> invalidUtf8{0xc0, 0x80};
    polyglue_token owner{};
    const auto found = get_value_store_service(&owner);

    if (found != POLYGLUE_OK) {
        return found;
    }

    const std::uint64_t arguments = 0;
    std::uint64_t result = 0;
    const auto missing = polyglue_dart_invoke_polyglue_messages_call_store_text(attachment, &owner, &arguments, input.get(), &result, output.get(), nullptr);
    const auto borrowed = input->borrow(0, {invalidUtf8.data(), invalidUtf8.size()});
    const auto invalid = polyglue_dart_invoke_polyglue_messages_call_store_text(attachment, &owner, &arguments, input.get(), &result, output.get(), nullptr);
    const auto released = polyglue_provider_release(owner);

    if (borrowed != POLYGLUE_OK || missing != POLYGLUE_INVALID_ARGUMENT || invalid != POLYGLUE_INVALID_ARGUMENT || output->has(0)) {
        return POLYGLUE_INTERNAL_ERROR;
    }

    return released;
}
