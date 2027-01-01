#ifndef CONFORMANCE_PAIRS_CPP_COUNTER_HPP
#define CONFORMANCE_PAIRS_CPP_COUNTER_HPP

#include <pairs/Counter.hpp>
#include <string>
#include <utility>

namespace conformance::pairs {

// A counter that C++ implements.
class CppCounter final : public Counter {
   public:
    CppCounter(std::string label, int32_t start) : storedLabel(std::move(label)), storedTotal(start) {}

    std::string label() override {
        return storedLabel;
    }

    int32_t add(int32_t amount) override {
        storedTotal += amount;
        return storedTotal;
    }

    [[nodiscard]] int32_t total() const {
        return storedTotal;
    }

   private:
    std::string storedLabel;
    int32_t storedTotal;
};

}  // namespace conformance::pairs

#endif
