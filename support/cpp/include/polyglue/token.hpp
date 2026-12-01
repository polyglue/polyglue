#ifndef POLYGLUE_TOKEN_HPP
#define POLYGLUE_TOKEN_HPP

#include <polyglue/abi.h>

#include <array>
#include <cstdint>

namespace polyglue::detail {

// A handle of the C ABI as C++ code sees it. Its fields mirror the C token, and only code at the C boundary converts between the two.
class Token {
   public:
    constexpr Token() noexcept = default;

    constexpr Token(std::array<std::uint64_t, 2> origin, std::uint64_t context, std::uint64_t ticket) noexcept : origin(origin), context(context), ticket(ticket) {}

    constexpr explicit Token(const polyglue_token& token) noexcept : origin{token.origin[0], token.origin[1]}, context(token.context), ticket(token.ticket) {}

    constexpr polyglue_token abi() const noexcept {
        return {{origin[0], origin[1]}, context, ticket};
    }

    constexpr bool empty() const noexcept {
        return origin[0] == 0 && origin[1] == 0 && context == 0 && ticket == 0;
    }

    constexpr bool operator==(const Token&) const noexcept = default;

    std::array<std::uint64_t, 2> origin{};
    std::uint64_t context = 0;
    std::uint64_t ticket = 0;
};

}  // namespace polyglue::detail

#endif
