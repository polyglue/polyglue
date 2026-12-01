#ifndef POLYGLUE_CONTEXT_LIMITS_HPP
#define POLYGLUE_CONTEXT_LIMITS_HPP

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>

#include "context-counter.hpp"

namespace polyglue {

// An absent limit leaves its counter unbounded, and a present limit is the largest number of live objects of that kind.
class ContextLimits {
   public:
    static constexpr std::size_t count = 8;

    std::optional<std::uint64_t> limit(ContextCounter counter) const noexcept {
        return storedLimits[static_cast<std::size_t>(counter)];
    }

    void set(ContextCounter counter, std::uint64_t maximum) noexcept {
        storedLimits[static_cast<std::size_t>(counter)] = maximum;
    }

   private:
    std::array<std::optional<std::uint64_t>, count> storedLimits{};
};

}  // namespace polyglue

#endif
