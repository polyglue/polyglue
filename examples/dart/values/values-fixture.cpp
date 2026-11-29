#include <array>
#include <polyglue/byte-values.hpp>
#include <polyglue/dart-entry.hpp>

#include "values-interop.h"

namespace dart = polyglue::dart;

extern "C" PG_DART_EXPORT pg_status PG_CALL pg_dart_invoke_pg_messages_call_store_text(dart::Attachment*, const pg_token*, const std::uint64_t*, const polyglue::ByteValues*, std::uint64_t*, polyglue::ByteValues*);

extern "C" PG_DART_EXPORT pg_status PG_CALL pg_fixture_bind(const pg_token* context, pg_token* owner) {
    return bind_cpp_value_store(*context, owner);
}

extern "C" PG_DART_EXPORT pg_status PG_CALL pg_fixture_verify(dart::Attachment* attachment, const pg_token* owner) {
    const dart::Entry entry(attachment);
    return verify_foreign_value_store(*owner);
}

extern "C" PG_DART_EXPORT pg_status PG_CALL pg_fixture_reject_values(dart::Attachment* attachment, const pg_token* owner) {
    const auto input = polyglue::ByteValues::create(1);
    const auto output = polyglue::ByteValues::create(1);

    if (!input || !output) {
        return PG_RESOURCE_EXHAUSTED;
    }

    const std::uint64_t arguments = 0;
    std::uint64_t result = 0;
    const auto missing = pg_dart_invoke_pg_messages_call_store_text(attachment, owner, &arguments, input.get(), &result, output.get());
    const std::array<std::uint8_t, 2> invalid_utf8{0xc0, 0x80};

    if (input->borrow(0, {invalid_utf8.data(), invalid_utf8.size()}) != PG_OK) {
        return PG_INTERNAL_ERROR;
    }

    const auto invalid = pg_dart_invoke_pg_messages_call_store_text(attachment, owner, &arguments, input.get(), &result, output.get());
    return missing == PG_INVALID_ARGUMENT && invalid == PG_INVALID_ARGUMENT && !output->has(0) ? PG_OK : PG_INTERNAL_ERROR;
}
