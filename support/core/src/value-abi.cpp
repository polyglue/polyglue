#include <polyglue/array-capture.h>
#include <polyglue/value-capture.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>
#include <span>
#include <tuple>
#include <utility>

#include "abi-helpers.hpp"
#include "utf8.hpp"
#include "value-validation.hpp"

namespace {

static_assert(sizeof(float) == 4 && std::numeric_limits<float>::is_iec559);
static_assert(sizeof(double) == 8 && std::numeric_limits<double>::is_iec559);

pg_status validate_shape(pg_bytes_view view) noexcept {
    if (view.size > PG_DEFAULT_MAX_VALUE_BYTES || view.size > std::numeric_limits<std::size_t>::max()) {
        return PG_RESOURCE_EXHAUSTED;
    }

    if (view.size != 0 && (view.data == nullptr || view.size - 1 > std::numeric_limits<std::uintptr_t>::max() - reinterpret_cast<std::uintptr_t>(view.data))) {
        return PG_INVALID_ARGUMENT;
    }

    return PG_OK;
}

std::pair<std::size_t, std::size_t> scalar_layout(pg_scalar_kind kind) noexcept {
    if (kind >= PG_LIST_BOOL && kind <= PG_LIST_F64) {
        kind -= PG_LIST_BOOL - PG_SCALAR_BOOL;
    }

    switch (kind) {
        case PG_SCALAR_BOOL:
        case PG_SCALAR_I8:
        case PG_SCALAR_U8:
            return {sizeof(std::uint8_t), alignof(std::uint8_t)};
        case PG_SCALAR_I16:
        case PG_SCALAR_U16:
            return {sizeof(std::uint16_t), alignof(std::uint16_t)};
        case PG_SCALAR_I32:
        case PG_SCALAR_U32:
            return {sizeof(std::uint32_t), alignof(std::uint32_t)};
        case PG_SCALAR_I64:
        case PG_SCALAR_U64:
            return {sizeof(std::uint64_t), alignof(std::uint64_t)};
        case PG_SCALAR_F32:
            return {sizeof(float), alignof(float)};
        case PG_SCALAR_F64:
            return {sizeof(double), alignof(double)};
        default:
            return {};
    }
}

pg_status array_bytes(pg_scalar_kind kind, pg_array_view input, pg_bytes_view& bytes) noexcept {
    const auto [width, alignment] = scalar_layout(kind);

    if (width == 0) {
        return PG_INVALID_ARGUMENT;
    }

    if (input.count > PG_DEFAULT_MAX_VALUE_BYTES / width) {
        return PG_RESOURCE_EXHAUSTED;
    }

    if (input.count != 0 && reinterpret_cast<std::uintptr_t>(input.data) % alignment != 0) {
        return PG_INVALID_ARGUMENT;
    }

    bytes = {static_cast<const std::uint8_t*>(input.data), input.count * width};
    return validate_shape(bytes);
}

pg_status copy_checked_value(pg_token scope, pg_value_kind kind, pg_bytes_view view, pg_token* owner) {
    if (!polyglue::abi::aligned(owner) || (view.size != 0 && polyglue::abi::overlaps(owner, sizeof(*owner), view.data, static_cast<std::size_t>(view.size))) || !polyglue::abi::empty_token_output(owner)) {
        return PG_INVALID_ARGUMENT;
    }

    const auto capture = [](const void* input, std::span<std::uint8_t> output) noexcept -> pg_status {
        if (!output.empty()) {
            std::memcpy(output.data(), input, output.size());
        }

        return PG_OK;
    };
    return polyglue::abi::call_runtime(&polyglue::Runtime::capture_value, scope, kind, view.size, capture, view.data, *owner);
}

}  // namespace

pg_status polyglue::validate_value_payload(pg_value_kind kind, pg_bytes_view view) noexcept {
    if (view.size == 0) {
        return PG_OK;
    }

    if (kind == PG_VALUE_UTF8) {
        return valid_utf8({view.data, static_cast<std::size_t>(view.size)}) ? PG_OK : PG_INVALID_ARGUMENT;
    }

    if ((kind == PG_SCALAR_BOOL || kind == PG_LIST_BOOL) && !std::all_of(view.data, view.data + view.size, [](std::uint8_t value) { return value <= 1; })) {
        return PG_INVALID_ARGUMENT;
    }

    return PG_OK;
}

extern "C" pg_status PG_CALL pg_value_validate(pg_value_kind kind, pg_bytes_view view) {
    if (kind != PG_VALUE_UTF8 && kind != PG_VALUE_BYTES) {
        return PG_INVALID_ARGUMENT;
    }

    const auto status = validate_shape(view);
    return status == PG_OK ? polyglue::validate_value_payload(kind, view) : status;
}

extern "C" pg_status PG_CALL pg_value_copy(pg_token scope, pg_value_kind kind, pg_bytes_view view, pg_token* owner) {
    if (kind != PG_VALUE_UTF8 && kind != PG_VALUE_BYTES) {
        return PG_INVALID_ARGUMENT;
    }

    const auto status = validate_shape(view);
    return status == PG_OK ? copy_checked_value(scope, kind, view, owner) : status;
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

extern "C" pg_status PG_CALL pg_array_validate(pg_scalar_kind kind, pg_array_view view) {
    pg_bytes_view bytes{};
    const auto status = array_bytes(kind, view, bytes);
    return status == PG_OK ? polyglue::validate_value_payload(kind, bytes) : status;
}

extern "C" pg_status PG_CALL pg_array_copy(pg_token scope, pg_scalar_kind kind, pg_array_view view, pg_token* owner) {
    pg_bytes_view bytes{};
    const auto status = array_bytes(kind, view, bytes);
    return status == PG_OK ? copy_checked_value(scope, kind, bytes, owner) : status;
}

extern "C" pg_status PG_CALL pg_array_read(pg_token owner, pg_scalar_kind kind, pg_array_reader reader, void* cookie) {
    const auto width = scalar_layout(kind).first;

    if (width == 0 || reader == nullptr) {
        return PG_INVALID_ARGUMENT;
    }

    using Read = std::tuple<pg_array_reader, void*, std::size_t>;
    Read state{reader, cookie, width};
    const auto read = [](void* opaque, pg_bytes_view bytes) -> pg_status {
        const auto& [action, callback_cookie, element_width] = *static_cast<const Read*>(opaque);
        return action(callback_cookie, {bytes.data, bytes.size / element_width});
    };

    return polyglue::abi::call_runtime(&polyglue::Runtime::read_value, owner, kind, read, &state);
}

extern "C" pg_status PG_CALL pg_array_measure(pg_scalar_kind kind, pg_array_view view, std::uint64_t* total) {
    const auto status = pg_array_validate(kind, view);

    if (status != PG_OK || view.count == 0) {
        return status;
    }

    const auto [width, alignment] = scalar_layout(kind);
    const auto reserve = view.count * width + alignment - 1;

    if (*total > PG_DEFAULT_MAX_CONVERSION_BYTES || reserve > PG_DEFAULT_MAX_CONVERSION_BYTES - *total) {
        return PG_RESOURCE_EXHAUSTED;
    }

    *total += reserve;
    return PG_OK;
}

extern "C" pg_array_view PG_CALL pg_array_capture(pg_scalar_kind kind, pg_array_view view, std::uint8_t** cursor) {
    if (view.count == 0) {
        return {};
    }

    const auto [width, alignment] = scalar_layout(kind);
    const auto remainder = reinterpret_cast<std::uintptr_t>(*cursor) % alignment;
    auto* const begin = *cursor + (alignment - remainder) % alignment;
    const auto size = static_cast<std::size_t>(view.count * width);
    std::memcpy(begin, view.data, size);
    *cursor = begin + size;
    return {begin, view.count};
}
