#ifndef CONFORMANCE_PAIRS_CPP_NAMED_COUNTER_HPP
#define CONFORMANCE_PAIRS_CPP_NAMED_COUNTER_HPP

#include <pairs/NamedCounter.hpp>
#include <string>
#include <utility>

namespace conformance::pairs {

// A counter with an owner that C++ implements.
class CppNamedCounter final : public NamedCounter {
   public:
    CppNamedCounter(std::string label, std::string owner) : storedLabel(std::move(label)), storedOwner(std::move(owner)) {}

    std::string label() override {
        return storedLabel;
    }

    std::string owner() override {
        return storedOwner;
    }

    int32_t add(int32_t amount) override {
        storedTotal += amount;
        return storedTotal;
    }

   private:
    std::string storedLabel;
    std::string storedOwner;
    int32_t storedTotal = 0;
};

}  // namespace conformance::pairs

#endif
