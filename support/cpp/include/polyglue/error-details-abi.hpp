#ifndef POLYGLUE_ERROR_DETAILS_ABI_HPP
#define POLYGLUE_ERROR_DETAILS_ABI_HPP

#include <polyglue/error-details.h>

#include <cstdint>
#include <exception>
#include <memory>
#include <new>
#include <polyglue/error-details.hpp>
#include <polyglue/runtime-error.hpp>
#include <polyglue/status.hpp>
#include <string>
#include <string_view>

namespace polyglue::detail {

// Moves error details across the C ABI. Publishing never throws, so a provider failure keeps its status even when the details cannot be built.
class ErrorDetailsAbi {
   public:
    static ErrorDetails adopt(abi::ErrorDetails* details) {
        const std::unique_ptr<abi::ErrorDetails, decltype(&polyglue_error_details_destroy)> owned(details, polyglue_error_details_destroy);

        if (!owned) {
            return ErrorDetails();
        }

        return ErrorDetails(text(polyglue_error_details_operation(owned.get())), text(polyglue_error_details_phase(owned.get())), text(polyglue_error_details_message(owned.get())));
    }

    static void publish(abi::ErrorDetails** details, Status status, std::string_view operation, std::string_view phase, std::string_view message) noexcept {
        polyglue_error_details_publish(details, status, view(operation), view(phase), view(message));
    }

    // A provider failure keeps the details of the nested call that caused it, and otherwise names this operation and the provider phase.
    static Status fail(abi::ErrorDetails** details, std::string_view operation, std::exception_ptr failure) noexcept {
        try {
            std::rethrow_exception(failure);
        } catch (const RuntimeError& error) {
            const auto status = error.status();
            const auto& known = error.details();

            if (!known.empty()) {
                publish(details, status, known.operation(), known.phase(), known.message());
                return status;
            }

            publish(details, status, operation, "provider", error.what());
            return status;
        } catch (const std::bad_alloc&) {
            return Status::ResourceExhausted;
        } catch (const std::exception& error) {
            publish(details, Status::ProviderFailed, operation, "provider", error.what());
            return Status::ProviderFailed;
        } catch (...) {
            publish(details, Status::ProviderFailed, operation, "provider", "The provider threw a value that is not an exception");
            return Status::ProviderFailed;
        }
    }

   private:
    static std::string text(abi::BytesView view) {
        return std::string(reinterpret_cast<const char*>(view.data), static_cast<std::size_t>(view.size));
    }

    static abi::BytesView view(std::string_view text) noexcept {
        return abi::BytesView{reinterpret_cast<const std::uint8_t*>(text.data()), text.size()};
    }
};

}  // namespace polyglue::detail

#endif
