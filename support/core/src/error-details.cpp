#include <polyglue/error-details.h>

#include <cstdint>
#include <new>
#include <span>
#include <string>

#include "utf8.hpp"

struct polyglue_error_details {
    polyglue::Status code;
    std::string operation;
    std::string phase;
    std::string message;
};

namespace polyglue {

class ErrorText {
   public:
    static bool validText(abi::BytesView view) noexcept {
        if (view.size > abi::maxErrorDetailBytes || (view.size != 0 && view.data == nullptr)) {
            return false;
        }

        const std::span<const std::uint8_t> bytes(view.data, static_cast<std::size_t>(view.size));
        return polyglue::Utf8::valid(bytes);
    }

    static abi::BytesView viewOf(const std::string& text) noexcept {
        return abi::BytesView{reinterpret_cast<const std::uint8_t*>(text.data()), text.size()};
    }

    static std::string textOf(abi::BytesView view) {
        return std::string(reinterpret_cast<const char*>(view.data), static_cast<std::size_t>(view.size));
    }

    // A published text keeps at most the detail limit and never splits a UTF-8 sequence, so a long provider message still crosses.
    static abi::BytesView bounded(abi::BytesView view) noexcept {
        if (view.size != 0 && view.data == nullptr) {
            return abi::BytesView{nullptr, 0};
        }

        auto size = view.size > abi::maxErrorDetailBytes ? abi::maxErrorDetailBytes : view.size;

        while (size > 0 && size < view.size && (view.data[size] & 0xC0U) == 0x80U) {
            --size;
        }

        return abi::BytesView{view.data, size};
    }

    static abi::BytesView safe(abi::BytesView view, Status code) noexcept {
        const auto cut = bounded(view);

        if (validText(cut)) {
            return cut;
        }

        const char* name = polyglue_status_name(code);
        return polyglue_error_text(name != nullptr ? name : "UNKNOWN_STATUS");
    }
};

}  // namespace polyglue

using polyglue::ErrorText;

extern "C" polyglue_status POLYGLUE_CALL polyglue_error_details_create(polyglue_status code, polyglue_bytes_view operation, polyglue_bytes_view phase, polyglue_bytes_view message, polyglue_error_details** details) {
    if (details == nullptr || *details != nullptr || code == polyglue::Status::Ok || code > polyglue::Status::MissingBinary) {
        return polyglue::Status::InvalidArgument;
    }

    if (!ErrorText::validText(operation) || !ErrorText::validText(phase) || !ErrorText::validText(message)) {
        return polyglue::Status::InvalidArgument;
    }

    try {
        *details = new polyglue::abi::ErrorDetails{static_cast<polyglue::Status>(code), ErrorText::textOf(operation), ErrorText::textOf(phase), ErrorText::textOf(message)};
    } catch (const std::bad_alloc&) {
        return polyglue::Status::ResourceExhausted;
    }

    return polyglue::Status::Ok;
}

extern "C" polyglue_status POLYGLUE_CALL polyglue_error_details_code(const polyglue_error_details* details) {
    return details->code;
}

extern "C" polyglue_bytes_view POLYGLUE_CALL polyglue_error_details_operation(const polyglue_error_details* details) {
    return ErrorText::viewOf(details->operation);
}

extern "C" polyglue_bytes_view POLYGLUE_CALL polyglue_error_details_phase(const polyglue_error_details* details) {
    return ErrorText::viewOf(details->phase);
}

extern "C" polyglue_bytes_view POLYGLUE_CALL polyglue_error_details_message(const polyglue_error_details* details) {
    return ErrorText::viewOf(details->message);
}

extern "C" void POLYGLUE_CALL polyglue_error_details_destroy(polyglue_error_details* details) {
    delete details;
}

extern "C" void POLYGLUE_CALL polyglue_error_details_publish(polyglue_error_details** details, polyglue_status code, polyglue_bytes_view operation, polyglue_bytes_view phase, polyglue_bytes_view message) {
    if (details == nullptr || *details != nullptr || code == polyglue::Status::Ok || code > polyglue::Status::MissingBinary) {
        return;
    }

    const auto created = polyglue_error_details_create(code, ErrorText::safe(operation, static_cast<polyglue::Status>(code)), ErrorText::safe(phase, static_cast<polyglue::Status>(code)), ErrorText::safe(message, static_cast<polyglue::Status>(code)), details);

    if (created != polyglue::Status::Ok) {
        *details = nullptr;
    }
}

extern "C" void POLYGLUE_CALL polyglue_error_details_copy(const polyglue_error_details* source, polyglue_error_details** details) {
    if (source == nullptr) {
        return;
    }

    polyglue_error_details_publish(details, source->code, ErrorText::viewOf(source->operation), ErrorText::viewOf(source->phase), ErrorText::viewOf(source->message));
}
