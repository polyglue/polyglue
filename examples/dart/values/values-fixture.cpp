#include <array>
#include <polyglue/byte-values.hpp>
#include <polyglue/dart-entry.hpp>

#include "values-interop.h"

namespace dart = polyglue::dart;

extern "C" POLYGLUE_DART_EXPORT polyglue_status POLYGLUE_CALL polyglue_dart_invoke_polyglue_messages_call_store_text(dart::Attachment*, const polyglue_token*, const std::uint64_t*, const polyglue::ByteValues*, std::uint64_t*, polyglue::ByteValues*);

extern "C" POLYGLUE_DART_EXPORT polyglue_status POLYGLUE_CALL polyglue_fixture_bind(const polyglue_token* context, polyglue_token* owner) {
    return bind_cpp_value_store(*context, owner);
}

extern "C" POLYGLUE_DART_EXPORT polyglue_status POLYGLUE_CALL polyglue_fixture_verify(dart::Attachment* attachment, const polyglue_token* owner) {
    const dart::Entry entry(attachment);
    return verify_foreign_value_store(*owner);
}

extern "C" POLYGLUE_DART_EXPORT polyglue_status POLYGLUE_CALL polyglue_fixture_reject_values(dart::Attachment* attachment, const polyglue_token* owner) {
    const auto input = polyglue::ByteValues::create(1);
    const auto output = polyglue::ByteValues::create(1);

    if (!input || !output) {
        return POLYGLUE_RESOURCE_EXHAUSTED;
    }

    const std::uint64_t arguments = 0;
    std::uint64_t result = 0;
    const auto missing = polyglue_dart_invoke_polyglue_messages_call_store_text(attachment, owner, &arguments, input.get(), &result, output.get());
    const std::array<std::uint8_t, 2> invalid_utf8{0xc0, 0x80};

    if (input->borrow(0, {invalid_utf8.data(), invalid_utf8.size()}) != POLYGLUE_OK) {
        return POLYGLUE_INTERNAL_ERROR;
    }

    const auto invalid = polyglue_dart_invoke_polyglue_messages_call_store_text(attachment, owner, &arguments, input.get(), &result, output.get());
    return missing == POLYGLUE_INVALID_ARGUMENT && invalid == POLYGLUE_INVALID_ARGUMENT && !output->has(0) ? POLYGLUE_OK : POLYGLUE_INTERNAL_ERROR;
}
