#ifndef POLYGLUE_CONTEXT_LIMITS_HPP
#define POLYGLUE_CONTEXT_LIMITS_HPP

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>

#include "context-budget.hpp"
#include "context-counter.hpp"

namespace polyglue {

// An absent limit leaves its counter or budget unbounded. A present one is the largest number of live objects of that kind, or the largest amount in use.
class ContextLimits {
   public:
    static constexpr std::size_t counters = 8;
    static constexpr std::size_t budgets = 6;

    std::optional<std::uint64_t> limit(ContextCounter counter) const noexcept {
        return storedCounters[static_cast<std::size_t>(counter)];
    }

    std::optional<std::uint64_t> limit(ContextBudget budget) const noexcept {
        return storedBudgets[static_cast<std::size_t>(budget)];
    }

    void set(ContextCounter counter, std::uint64_t maximum) noexcept {
        storedCounters[static_cast<std::size_t>(counter)] = maximum;
    }

    void set(ContextBudget budget, std::uint64_t maximum) noexcept {
        storedBudgets[static_cast<std::size_t>(budget)] = maximum;
    }

   private:
    std::array<std::optional<std::uint64_t>, counters> storedCounters{};
    std::array<std::optional<std::uint64_t>, budgets> storedBudgets{};
};

}  // namespace polyglue

#endif
