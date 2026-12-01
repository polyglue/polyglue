#ifndef POLYGLUE_ERROR_DETAILS_ABI_HPP
#define POLYGLUE_ERROR_DETAILS_ABI_HPP

#include <polyglue/error-details.h>

#include <cstdint>
#include <exception>
#include <memory>
#include <new>
#include <polyglue/error-details.hpp>
#include <polyglue/runtime-error.hpp>
#include <polyglue/status-code.hpp>
#include <string>
#include <string_view>

namespace polyglue::detail {

// Moves error details across the C ABI. Publishing never throws, so a provider failure keeps its status even when the details cannot be built.
class ErrorDetailsAbi {
   public:
    static ErrorDetails adopt(polyglue_error_details* details) {
        const std::unique_ptr<polyglue_error_details, decltype(&polyglue_error_details_destroy)> owned(details, polyglue_error_details_destroy);

        if (!owned) {
            return ErrorDetails();
        }

        return ErrorDetails(text(polyglue_error_details_operation(owned.get())), text(polyglue_error_details_phase(owned.get())), text(polyglue_error_details_message(owned.get())));
    }

    static void publish(polyglue_error_details** details, polyglue_status status, std::string_view operation, std::string_view phase, std::string_view message) noexcept {
        polyglue_error_details_publish(details, status, view(operation), view(phase), view(message));
    }

    // A provider failure keeps the details of the nested call that caused it, and otherwise names this operation and the provider phase.
    static polyglue_status fail(polyglue_error_details** details, std::string_view operation, std::exception_ptr failure) noexcept {
        try {
            std::rethrow_exception(failure);
        } catch (const RuntimeError& error) {
            const auto status = StatusCode::code(error.status());
            const auto& known = error.details();

            if (!known.empty()) {
                publish(details, status, known.operation(), known.phase(), known.message());
                return status;
            }

            publish(details, status, operation, "provider", error.what());
            return status;
        } catch (const std::bad_alloc&) {
            return POLYGLUE_RESOURCE_EXHAUSTED;
        } catch (const std::exception& error) {
            publish(details, POLYGLUE_PROVIDER_FAILED, operation, "provider", error.what());
            return POLYGLUE_PROVIDER_FAILED;
        } catch (...) {
            publish(details, POLYGLUE_PROVIDER_FAILED, operation, "provider", "The provider threw a value that is not an exception");
            return POLYGLUE_PROVIDER_FAILED;
        }
    }

   private:
    static std::string text(polyglue_bytes_view view) {
        return std::string(reinterpret_cast<const char*>(view.data), static_cast<std::size_t>(view.size));
    }

    static polyglue_bytes_view view(std::string_view text) noexcept {
        return polyglue_bytes_view{reinterpret_cast<const std::uint8_t*>(text.data()), text.size()};
    }
};

}  // namespace polyglue::detail

#endif
