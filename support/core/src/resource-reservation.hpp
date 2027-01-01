#ifndef POLYGLUE_RESOURCE_RESERVATION_HPP
#define POLYGLUE_RESOURCE_RESERVATION_HPP

#include <cstdint>
#include <utility>

#include "resource-budget.hpp"

namespace polyglue {

// A reservation returns its amount to the budget when it ends. Its owner also keeps the context or attachment of the budget alive.
class ResourceReservation {
   public:
    ResourceReservation() = default;

    ResourceReservation(ResourceReservation&& other) noexcept : storedBudget(std::exchange(other.storedBudget, nullptr)), storedAmount(std::exchange(other.storedAmount, 0)) {}

    ResourceReservation& operator=(ResourceReservation&& other) noexcept {
        if (this != &other) {
            reset();
            storedBudget = std::exchange(other.storedBudget, nullptr);
            storedAmount = std::exchange(other.storedAmount, 0);
        }

        return *this;
    }

    ~ResourceReservation() {
        reset();
    }

    bool acquire(ResourceBudget& budget, std::uint64_t amount) noexcept {
        if (!budget.reserve(amount)) {
            return false;
        }

        reset();
        storedBudget = &budget;
        storedAmount = amount;
        return true;
    }

    void reset() noexcept {
        if (auto* budget = std::exchange(storedBudget, nullptr); budget != nullptr) {
            budget->release(std::exchange(storedAmount, 0));
        }
    }

   private:
    ResourceBudget* storedBudget = nullptr;
    std::uint64_t storedAmount = 0;
};

}  // namespace polyglue

#endif
