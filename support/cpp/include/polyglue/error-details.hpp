#ifndef POLYGLUE_ERROR_DETAILS_HPP
#define POLYGLUE_ERROR_DETAILS_HPP

#include <string>
#include <utility>

namespace polyglue {

// The operation, phase and safe message that explain a failed call. They are empty when the failing side published none.
class ErrorDetails final {
   public:
    ErrorDetails() = default;

    ErrorDetails(std::string operation, std::string phase, std::string message) : storedOperation(std::move(operation)), storedPhase(std::move(phase)), storedMessage(std::move(message)) {}

    const std::string& operation() const noexcept {
        return storedOperation;
    }

    const std::string& phase() const noexcept {
        return storedPhase;
    }

    const std::string& message() const noexcept {
        return storedMessage;
    }

    bool empty() const noexcept {
        return storedOperation.empty() && storedPhase.empty() && storedMessage.empty();
    }

   private:
    std::string storedOperation;
    std::string storedPhase;
    std::string storedMessage;
};

}  // namespace polyglue

#endif
