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

#include "abi-boundary.hpp"
#include "core-functions.hpp"
#include "utf8.hpp"
#include "value-validation.hpp"

namespace polyglue {

// Value capture checks the shape of a byte or scalar view before the runtime copies it.
class ValueAbi {
   public:
    static_assert(sizeof(float) == 4 && std::numeric_limits<float>::is_iec559);
    static_assert(sizeof(double) == 8 && std::numeric_limits<double>::is_iec559);

    static Status validateShape(abi::BytesView view) noexcept {
        if (view.size > abi::defaultMaxValueBytes || view.size > std::numeric_limits<std::size_t>::max()) {
            return Status::ResourceExhausted;
        }

        if (view.size != 0 && (view.data == nullptr || view.size - 1 > std::numeric_limits<std::uintptr_t>::max() - reinterpret_cast<std::uintptr_t>(view.data))) {
            return Status::InvalidArgument;
        }

        return Status::Ok;
    }

    static std::pair<std::size_t, std::size_t> scalarLayout(abi::ScalarKind kind) noexcept {
        if (kind >= abi::listBool && kind <= abi::listF64) {
            kind -= abi::listBool - abi::scalarBool;
        }

        switch (kind) {
            case abi::scalarBool:
            case abi::scalarI8:
            case abi::scalarU8:
                return {sizeof(std::uint8_t), alignof(std::uint8_t)};
            case abi::scalarI16:
            case abi::scalarU16:
                return {sizeof(std::uint16_t), alignof(std::uint16_t)};
            case abi::scalarI32:
            case abi::scalarU32:
                return {sizeof(std::uint32_t), alignof(std::uint32_t)};
            case abi::scalarI64:
            case abi::scalarU64:
                return {sizeof(std::uint64_t), alignof(std::uint64_t)};
            case abi::scalarF32:
                return {sizeof(float), alignof(float)};
            case abi::scalarF64:
                return {sizeof(double), alignof(double)};
            default:
                return {};
        }
    }

    static Status arrayBytes(abi::ScalarKind kind, abi::ArrayView input, abi::BytesView& bytes) noexcept {
        const auto [width, alignment] = scalarLayout(kind);

        if (width == 0) {
            return Status::InvalidArgument;
        }

        if (input.count > abi::defaultMaxValueBytes / width) {
            return Status::ResourceExhausted;
        }

        if (input.count != 0 && reinterpret_cast<std::uintptr_t>(input.data) % alignment != 0) {
            return Status::InvalidArgument;
        }

        bytes = {static_cast<const std::uint8_t*>(input.data), input.count * width};
        return validateShape(bytes);
    }

    static Status copyCheckedValue(abi::Token scope, abi::ValueKind kind, abi::BytesView view, abi::Token* owner) {
        if (!polyglue::AbiBoundary::aligned(owner) || (view.size != 0 && polyglue::AbiBoundary::overlaps(owner, sizeof(*owner), view.data, static_cast<std::size_t>(view.size))) || !polyglue::AbiBoundary::emptyTokenOutput(owner)) {
            return Status::InvalidArgument;
        }

        const auto capture = [](const void* input, std::span<std::uint8_t> output) noexcept -> polyglue::Status {
            if (!output.empty()) {
                std::memcpy(output.data(), input, output.size());
            }

            return polyglue::Status::Ok;
        };
        return polyglue::AbiBoundary::callRuntime(&polyglue::Runtime::captureValue, scope, kind, view.size, capture, view.data, *owner);
    }
};

}  // namespace polyglue

using polyglue::ValueAbi;

polyglue::Status polyglue::ValueValidation::validatePayload(polyglue::abi::ValueKind kind, polyglue::abi::BytesView view) noexcept {
    if (view.size == 0) {
        return polyglue::Status::Ok;
    }

    if (kind == polyglue::abi::valueUtf8) {
        return Utf8::valid({view.data, static_cast<std::size_t>(view.size)}) ? polyglue::Status::Ok : polyglue::Status::InvalidArgument;
    }

    if ((kind == polyglue::abi::scalarBool || kind == polyglue::abi::listBool) && !std::all_of(view.data, view.data + view.size, [](std::uint8_t value) { return value <= 1; })) {
        return polyglue::Status::InvalidArgument;
    }

    return polyglue::Status::Ok;
}

polyglue::abi::Status polyglue::CoreFunctions::valueValidate(polyglue::abi::ValueKind kind, polyglue::abi::BytesView view) {
    if (kind != polyglue::abi::valueUtf8 && kind != polyglue::abi::valueBytes) {
        return polyglue::Status::InvalidArgument;
    }

    const auto status = ValueAbi::validateShape(view);
    return status == polyglue::Status::Ok ? polyglue::ValueValidation::validatePayload(kind, view) : status;
}

polyglue::abi::Status polyglue::CoreFunctions::valueCopy(polyglue::abi::Token scope, polyglue::abi::ValueKind kind, polyglue::abi::BytesView view, polyglue::abi::Token* owner) {
    if (kind != polyglue::abi::valueUtf8 && kind != polyglue::abi::valueBytes) {
        return polyglue::Status::InvalidArgument;
    }

    const auto status = ValueAbi::validateShape(view);
    return status == polyglue::Status::Ok ? ValueAbi::copyCheckedValue(scope, kind, view, owner) : status;
}

polyglue::abi::Status polyglue::CoreFunctions::valueRead(polyglue::abi::Token owner, polyglue::abi::ValueKind kind, polyglue::abi::ValueReader reader, void* cookie) {
    if (reader == nullptr || (kind != polyglue::abi::valueUtf8 && kind != polyglue::abi::valueBytes)) {
        return polyglue::Status::InvalidArgument;
    }

    return polyglue::AbiBoundary::callRuntime(&polyglue::Runtime::readValue, owner, kind, reader, cookie);
}

polyglue::abi::Status polyglue::CoreFunctions::valueRelease(polyglue::abi::Token owner) {
    return polyglue::AbiBoundary::callRuntime(&polyglue::Runtime::releaseValue, owner);
}

polyglue::abi::Status polyglue::CoreFunctions::arrayValidate(polyglue::abi::ScalarKind kind, polyglue::abi::ArrayView view) {
    polyglue::abi::BytesView bytes{};
    const auto status = ValueAbi::arrayBytes(kind, view, bytes);
    return status == polyglue::Status::Ok ? polyglue::ValueValidation::validatePayload(kind, bytes) : status;
}

polyglue::abi::Status polyglue::CoreFunctions::arrayCopy(polyglue::abi::Token scope, polyglue::abi::ScalarKind kind, polyglue::abi::ArrayView view, polyglue::abi::Token* owner) {
    polyglue::abi::BytesView bytes{};
    const auto status = ValueAbi::arrayBytes(kind, view, bytes);
    return status == polyglue::Status::Ok ? ValueAbi::copyCheckedValue(scope, kind, bytes, owner) : status;
}

polyglue::abi::Status polyglue::CoreFunctions::arrayRead(polyglue::abi::Token owner, polyglue::abi::ScalarKind kind, polyglue::abi::ArrayReader reader, void* cookie) {
    const auto width = ValueAbi::scalarLayout(kind).first;

    if (width == 0 || reader == nullptr) {
        return polyglue::Status::InvalidArgument;
    }

    using Read = std::tuple<polyglue::abi::ArrayReader, void*, std::size_t>;
    Read state{reader, cookie, width};
    const auto read = [](void* opaque, polyglue::abi::BytesView bytes) -> polyglue::abi::Status {
        const auto& [action, callbackCookie, elementWidth] = *static_cast<const Read*>(opaque);
        return action(callbackCookie, {bytes.data, bytes.size / elementWidth});
    };

    return polyglue::AbiBoundary::callRuntime(&polyglue::Runtime::readValue, owner, kind, read, &state);
}

polyglue::abi::Status polyglue::CoreFunctions::arrayMeasure(polyglue::abi::ScalarKind kind, polyglue::abi::ArrayView view, std::uint64_t* total) {
    if (!polyglue::AbiBoundary::aligned(total)) {
        return polyglue::Status::InvalidArgument;
    }

    const auto status = polyglue::CoreFunctions::arrayValidate(kind, view);

    if (status != polyglue::Status::Ok || view.count == 0) {
        return status;
    }

    const auto [width, alignment] = ValueAbi::scalarLayout(kind);
    const auto reserve = view.count * width + alignment - 1;

    if (*total > polyglue::abi::defaultMaxConversionBytes || reserve > polyglue::abi::defaultMaxConversionBytes - *total) {
        return polyglue::Status::ResourceExhausted;
    }

    *total += reserve;
    return polyglue::Status::Ok;
}

extern "C" polyglue_array_view POLYGLUE_CALL polyglue_array_capture(polyglue_scalar_kind kind, polyglue_array_view view, std::uint8_t** cursor) {
    if (view.count == 0) {
        return {};
    }

    const auto [width, alignment] = ValueAbi::scalarLayout(kind);
    const auto remainder = reinterpret_cast<std::uintptr_t>(*cursor) % alignment;
    auto* const begin = *cursor + (alignment - remainder) % alignment;
    const auto size = static_cast<std::size_t>(view.count * width);
    std::memcpy(begin, view.data, size);
    *cursor = begin + size;
    return {begin, view.count};
}
