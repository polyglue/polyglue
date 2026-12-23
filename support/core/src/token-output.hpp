#ifndef POLYGLUE_TOKEN_OUTPUT_HPP
#define POLYGLUE_TOKEN_OUTPUT_HPP

#include <polyglue/abi.h>

#include <polyglue/token.hpp>

namespace polyglue {

// A C token the runtime writes through a C++ token. The C token receives the result when the runtime call ends.
class TokenOutput {
   public:
    explicit TokenOutput(abi::Token& target) noexcept : storedTarget(target), storedToken(target) {}

    TokenOutput(const TokenOutput&) = delete;
    TokenOutput& operator=(const TokenOutput&) = delete;

    ~TokenOutput() {
        if (!storedPublished) {
            storedTarget = storedToken.abi();
        }
    }

    operator detail::Token&() noexcept { return storedToken; }

    // Writes the token to the caller at once, for a result the caller may need while the runtime call is still running. The caller owns the output from then on, so the end of the call never writes it again.
    void publish(const detail::Token& token) noexcept {
        storedToken = token;
        storedTarget = token.abi();
        storedPublished = true;
    }

   private:
    abi::Token& storedTarget;
    detail::Token storedToken;
    bool storedPublished = false;
};

}  // namespace polyglue

#endif
