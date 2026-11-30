#include <polyglue/error-details.h>

#include <cstdint>
#include <new>
#include <span>
#include <string>

#include "utf8.hpp"

struct polyglue_error_details {
    polyglue_status code;
    std::string operation;
    std::string phase;
    std::string message;
};

namespace {

bool valid_text(polyglue_bytes_view view) noexcept {
    if (view.size > POLYGLUE_MAX_ERROR_DETAIL_BYTES || (view.size != 0 && view.data == nullptr)) {
        return false;
    }

    const std::span<const std::uint8_t> bytes(view.data, static_cast<std::size_t>(view.size));
    return polyglue::valid_utf8(bytes);
}

polyglue_bytes_view view_of(const std::string& text) noexcept {
    return polyglue_bytes_view{reinterpret_cast<const std::uint8_t*>(text.data()), text.size()};
}

std::string text_of(polyglue_bytes_view view) {
    return std::string(reinterpret_cast<const char*>(view.data), static_cast<std::size_t>(view.size));
}

}  // namespace

extern "C" polyglue_status POLYGLUE_CALL polyglue_error_details_create(polyglue_status code, polyglue_bytes_view operation, polyglue_bytes_view phase, polyglue_bytes_view message, polyglue_error_details** details) {
    if (details == nullptr || *details != nullptr || code == POLYGLUE_OK || code > POLYGLUE_STATUS_LAST) {
        return POLYGLUE_INVALID_ARGUMENT;
    }

    if (!valid_text(operation) || !valid_text(phase) || !valid_text(message)) {
        return POLYGLUE_INVALID_ARGUMENT;
    }

    try {
        *details = new polyglue_error_details{code, text_of(operation), text_of(phase), text_of(message)};
    } catch (const std::bad_alloc&) {
        return POLYGLUE_RESOURCE_EXHAUSTED;
    }

    return POLYGLUE_OK;
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_error_details_code(const polyglue_error_details* details) {
    return details->code;
}

extern "C" polyglue_bytes_view POLYGLUE_CALL polyglue_error_details_operation(const polyglue_error_details* details) {
    return view_of(details->operation);
}

extern "C" polyglue_bytes_view POLYGLUE_CALL polyglue_error_details_phase(const polyglue_error_details* details) {
    return view_of(details->phase);
}

extern "C" polyglue_bytes_view POLYGLUE_CALL polyglue_error_details_message(const polyglue_error_details* details) {
    return view_of(details->message);
}

extern "C" void POLYGLUE_CALL polyglue_error_details_destroy(polyglue_error_details* details) {
    delete details;
}
