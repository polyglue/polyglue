#ifndef POLYGLUE_TOKEN_OUTPUT_HPP
#define POLYGLUE_TOKEN_OUTPUT_HPP

#include <polyglue/abi.h>
#include <polyglue/token.hpp>

namespace polyglue {

// A C token the runtime writes through a C++ token. The C token receives the result when the runtime call ends.
class TokenOutput {
   public:
    explicit TokenOutput(polyglue_token& target) noexcept : storedTarget(target), storedToken(target) {}

    TokenOutput(const TokenOutput&) = delete;
    TokenOutput& operator=(const TokenOutput&) = delete;

    ~TokenOutput() { storedTarget = storedToken.abi(); }

    operator detail::Token&() noexcept { return storedToken; }

    // Writes the token to the caller at once, for a result the caller may need while the runtime call is still running.
    void publish(const detail::Token& token) noexcept {
        storedToken = token;
        storedTarget = token.abi();
    }

   private:
    polyglue_token& storedTarget;
    detail::Token storedToken;
};

}  // namespace polyglue

#endif
