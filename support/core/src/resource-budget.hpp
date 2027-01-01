#ifndef POLYGLUE_RESOURCE_BUDGET_HPP
#define POLYGLUE_RESOURCE_BUDGET_HPP

#include <atomic>
#include <cstdint>
#include <optional>

namespace polyglue {

// A budget counts bytes or accesses in use and never lets them pass its maximum. A budget of one queue also counts in the total of its context.
class ResourceBudget {
   public:
    explicit ResourceBudget(std::optional<std::uint64_t> maximum = std::nullopt, ResourceBudget* total = nullptr) noexcept : storedMaximum(maximum), storedTotal(total) {}

    ResourceBudget(const ResourceBudget&) = delete;
    ResourceBudget& operator=(const ResourceBudget&) = delete;

    // A refused reservation changes nothing.
    bool reserve(std::uint64_t amount) noexcept {
        auto current = storedUsed.load(std::memory_order_relaxed);

        do {
            if (!fits(current, amount)) {
                return false;
            }
        } while (!storedUsed.compare_exchange_weak(current, current + amount, std::memory_order_acq_rel, std::memory_order_relaxed));

        if (storedTotal != nullptr && !storedTotal->reserve(amount)) {
            storedUsed.fetch_sub(amount, std::memory_order_acq_rel);
            return false;
        }

        return true;
    }

    void release(std::uint64_t amount) noexcept {
        storedUsed.fetch_sub(amount, std::memory_order_acq_rel);

        if (storedTotal != nullptr) {
            storedTotal->release(amount);
        }
    }

    // Tells whether the amount fits now, next to what is already in use.
    bool admits(std::uint64_t amount) const noexcept { return fits(used(), amount); }

    // Tells whether the amount fits in an empty budget. A larger one never does.
    bool holds(std::uint64_t amount) const noexcept { return fits(0, amount); }

    std::uint64_t used() const noexcept { return storedUsed.load(std::memory_order_acquire); }

   private:
    bool fits(std::uint64_t current, std::uint64_t amount) const noexcept {
        const auto maximum = storedMaximum.value_or(UINT64_MAX);
        return amount <= maximum && current <= maximum - amount;
    }

    const std::optional<std::uint64_t> storedMaximum;
    ResourceBudget* const storedTotal;
    std::atomic<std::uint64_t> storedUsed{0};
};

}  // namespace polyglue

#endif
