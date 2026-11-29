#include <polyglue/value.h>

#include <cstddef>
#include <cstdint>
#include <limits>

#include "abi-helpers.hpp"
#include "utf8.hpp"

namespace {

pg_status validate_shape(pg_value_kind kind, pg_bytes_view view) noexcept {
    if (kind != PG_VALUE_UTF8 && kind != PG_VALUE_BYTES) {
        return PG_INVALID_ARGUMENT;
    }

    if (view.size > PG_DEFAULT_MAX_VALUE_BYTES || view.size > std::numeric_limits<std::size_t>::max()) {
        return PG_RESOURCE_EXHAUSTED;
    }

    if (view.size != 0 && (view.data == nullptr || view.size - 1 > std::numeric_limits<std::uintptr_t>::max() - reinterpret_cast<std::uintptr_t>(view.data))) {
        return PG_INVALID_ARGUMENT;
    }

    return PG_OK;
}

}  // namespace

extern "C" pg_status PG_CALL pg_value_validate(pg_value_kind kind, pg_bytes_view view) {
    const auto status = validate_shape(kind, view);

    if (status != PG_OK || kind == PG_VALUE_BYTES || view.size == 0) {
        return status;
    }

    return polyglue::valid_utf8({view.data, static_cast<std::size_t>(view.size)}) ? PG_OK : PG_INVALID_ARGUMENT;
}

extern "C" pg_status PG_CALL pg_value_copy(pg_token scope, pg_value_kind kind, pg_bytes_view view, pg_token* owner) {
    const auto status = validate_shape(kind, view);

    if (status != PG_OK) {
        return status;
    }

    if (!polyglue::abi::aligned(owner) || (view.size != 0 && polyglue::abi::overlaps(owner, sizeof(*owner), view.data, static_cast<std::size_t>(view.size))) || !polyglue::abi::empty_token_output(owner)) {
        return PG_INVALID_ARGUMENT;
    }

    return polyglue::abi::call_runtime(&polyglue::Runtime::copy_value, scope, kind, view, *owner);
}

extern "C" pg_status PG_CALL pg_value_read(pg_token owner, pg_value_kind kind, pg_value_reader reader, void* cookie) {
    if (reader == nullptr || (kind != PG_VALUE_UTF8 && kind != PG_VALUE_BYTES)) {
        return PG_INVALID_ARGUMENT;
    }

    return polyglue::abi::call_runtime(&polyglue::Runtime::read_value, owner, kind, reader, cookie);
}

extern "C" pg_status PG_CALL pg_value_release(pg_token owner) {
    return polyglue::abi::call_runtime(&polyglue::Runtime::release_value, owner);
}
