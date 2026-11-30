#include <polyglue/error-details.h>

#include <cstdint>
#include <new>
#include <span>
#include <string>

#include "utf8.hpp"

struct pg_error_details {
    pg_status code;
    std::string operation;
    std::string phase;
    std::string message;
};

namespace {

bool valid_text(pg_bytes_view view) noexcept {
    if (view.size > PG_MAX_ERROR_DETAIL_BYTES || (view.size != 0 && view.data == nullptr)) {
        return false;
    }

    const std::span<const std::uint8_t> bytes(view.data, static_cast<std::size_t>(view.size));
    return polyglue::valid_utf8(bytes);
}

pg_bytes_view view_of(const std::string& text) noexcept {
    return pg_bytes_view{reinterpret_cast<const std::uint8_t*>(text.data()), text.size()};
}

std::string text_of(pg_bytes_view view) {
    return std::string(reinterpret_cast<const char*>(view.data), static_cast<std::size_t>(view.size));
}

}  // namespace

extern "C" pg_status PG_CALL pg_error_details_create(pg_status code, pg_bytes_view operation, pg_bytes_view phase, pg_bytes_view message, pg_error_details** details) {
    if (details == nullptr || *details != nullptr || code == PG_OK || code > PG_STATUS_LAST) {
        return PG_INVALID_ARGUMENT;
    }

    if (!valid_text(operation) || !valid_text(phase) || !valid_text(message)) {
        return PG_INVALID_ARGUMENT;
    }

    try {
        *details = new pg_error_details{code, text_of(operation), text_of(phase), text_of(message)};
    } catch (const std::bad_alloc&) {
        return PG_RESOURCE_EXHAUSTED;
    }

    return PG_OK;
}

extern "C" pg_status PG_CALL pg_error_details_code(const pg_error_details* details) {
    return details->code;
}

extern "C" pg_bytes_view PG_CALL pg_error_details_operation(const pg_error_details* details) {
    return view_of(details->operation);
}

extern "C" pg_bytes_view PG_CALL pg_error_details_phase(const pg_error_details* details) {
    return view_of(details->phase);
}

extern "C" pg_bytes_view PG_CALL pg_error_details_message(const pg_error_details* details) {
    return view_of(details->message);
}

extern "C" void PG_CALL pg_error_details_destroy(pg_error_details* details) {
    delete details;
}
