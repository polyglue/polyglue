#ifndef POLYGLUE_OWNER_HPP
#define POLYGLUE_OWNER_HPP

#include <polyglue/abi.h>

#include <polyglue/runtime-call.hpp>
#include <utility>

namespace polyglue::detail {

// Owns one ticket of the runtime and gives it back with the function of its kind.
template <auto Retain, auto Release>
class Ticket {
   public:
    Ticket() noexcept = default;
    explicit Ticket(abi::Token token) noexcept : storedToken(token) {}
    Ticket(Ticket&& other) noexcept : storedToken(other.release()) {}

    Ticket& operator=(Ticket&& other) noexcept {
        std::swap(storedToken, other.storedToken);
        return *this;
    }

    ~Ticket() {
        if (*this) {
            (void)Release(storedToken, nullptr);
        }
    }

    static Ticket retain(abi::Token token) {
        abi::Token retained{};
        RuntimeCall runtime;
        runtime.require(Retain(token, &retained, runtime.details()));
        return Ticket(retained);
    }

    explicit operator bool() const noexcept { return !polyglue_provider_is_empty(storedToken); }
    abi::Token token() const noexcept { return storedToken; }
    abi::Token release() noexcept { return std::exchange(storedToken, {}); }

   private:
    abi::Token storedToken{};
};

using Owner = Ticket<polyglue_provider_retain, polyglue_provider_release>;
using WeakOwner = Ticket<polyglue_weak_retain, polyglue_weak_release>;

}  // namespace polyglue::detail

#endif
