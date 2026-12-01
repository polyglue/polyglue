#ifndef TALLY_CPP_COUNTER_HPP
#define TALLY_CPP_COUNTER_HPP

#include <polyglue-native.hpp>

#include <cstdint>

namespace tally::app {

class CppCounter final : public tally::Counter {
   public:
    explicit CppCounter(std::int32_t start) noexcept : storedValue(start) {}

    std::int32_t next() override {
        return ++storedValue;
    }

   private:
    std::int32_t storedValue;
};

}  // namespace tally::app

#endif
