#ifndef POLYGLUE_FAILURE_HPP
#define POLYGLUE_FAILURE_HPP

#include <polyglue/abi.h>

#include <exception>
#include <new>
#include <polyglue/error-details-abi.hpp>
#include <polyglue/error-details.hpp>
#include <polyglue/runtime-error.hpp>
#include <string_view>
#include <utility>

namespace polyglue::detail {

// Turns what a call threw into the error its caller receives: the status, the operation, the phase and a safe message.
class Failure {
   public:
    // Reads the exception a handler is handling. A failure that already names its operation keeps it, because a nested call caused it.
    static RuntimeError current(std::string_view operation, std::string_view phase) noexcept {
        try {
            throw;
        } catch (const RuntimeError& error) {
            const auto& details = error.details();

            if (details.empty()) {
                return make(error.status(), operation, phase, error.what());
            }

            // The runtime names its own function, and a function of the app names nothing.
            const auto runtime = details.phase() == "runtime";
            return runtime || details.operation().empty() ? make(error.status(), operation, runtime ? std::string_view("call") : std::string_view(details.phase()), details.message()) : error;
        } catch (const std::bad_alloc&) {
            return RuntimeError(Status::ResourceExhausted);
        } catch (const std::exception& error) {
            return make(Status::ProviderFailed, operation, phase, error.what());
        } catch (...) {
            return make(Status::ProviderFailed, operation, phase, "The provider threw a value that is not an exception");
        }
    }

    // The runtime bounds the texts and replaces the ones that are not valid UTF-8.
    static RuntimeError make(Status status, std::string_view operation, std::string_view phase, std::string_view message) noexcept {
        try {
            abi::ErrorDetails* details = nullptr;
            ErrorDetailsAbi::publish(&details, status, operation, phase, message);
            return RuntimeError(status, ErrorDetailsAbi::adopt(details));
        } catch (...) {
            return RuntimeError(status);
        }
    }

    // Reads what a function of the C ABI returned. A failure without an operation belongs to the given one.
    static RuntimeError adopt(abi::Status status, abi::ErrorDetails* details, std::string_view operation = {}) noexcept {
        try {
            const auto code = static_cast<Status>(status);
            auto known = ErrorDetailsAbi::adopt(details);

            if (!known.operation().empty() || operation.empty()) {
                return RuntimeError(code, std::move(known));
            }

            const RuntimeError unnamed(code, known);
            return make(code, operation, known.phase().empty() ? std::string_view("provider") : std::string_view(known.phase()), unnamed.what());
        } catch (...) {
            return RuntimeError(static_cast<Status>(status));
        }
    }

    // Reports a result that cannot cross, which is the fault of the code that made it and not of the caller that waits for it.
    static Status refuse(abi::ErrorDetails** details) noexcept {
        const auto error = current("", "provider");
        return publish(details, error.status() == Status::InvalidArgument ? make(Status::InvalidDescriptor, "", "provider", "The value is not valid for its type") : error);
    }

    static Status publish(abi::ErrorDetails** details, const RuntimeError& error) noexcept {
        const auto& known = error.details();
        ErrorDetailsAbi::publish(details, error.status(), known.operation(), known.phase(), known.empty() ? std::string_view(error.what()) : std::string_view(known.message()));
        return error.status();
    }
};

}  // namespace polyglue::detail

#endif
