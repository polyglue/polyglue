#include <polyglue/value.h>

#include <cstddef>
#include <cstdint>
#include <limits>

#include "abi-boundary.hpp"
#include "core-functions.hpp"
#include "utf8.hpp"

polyglue::abi::Status polyglue::CoreFunctions::valueValidate(polyglue::abi::ValueKind kind, polyglue::abi::BytesView view) {
    if (kind != polyglue::abi::valueUtf8 && kind != polyglue::abi::valueBytes) {
        return polyglue::Status::InvalidArgument;
    }

    if (view.size > polyglue::abi::defaultMaxValueBytes || view.size > std::numeric_limits<std::size_t>::max()) {
        return polyglue::Status::ResourceExhausted;
    }

    if (view.size != 0 && (view.data == nullptr || view.size - 1 > std::numeric_limits<std::uintptr_t>::max() - reinterpret_cast<std::uintptr_t>(view.data))) {
        return polyglue::Status::InvalidArgument;
    }

    const auto valid = view.size == 0 || kind == polyglue::abi::valueBytes || Utf8::valid({view.data, static_cast<std::size_t>(view.size)});
    return valid ? polyglue::Status::Ok : polyglue::Status::InvalidArgument;
}

polyglue::abi::Status polyglue::CoreFunctions::valueRelease(polyglue::abi::Token owner) {
    return polyglue::AbiBoundary::callRuntime(&polyglue::Runtime::releaseValue, owner);
}
