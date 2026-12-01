#pragma once

#include "polyglue-native.hpp"

namespace objc_catalog::fixture {

// A C++ reader that weighs the title length, so Objective-C can tell the readers apart.
class CppReader final : public Reader {
   public:
    explicit CppReader(int32_t weight) : storedWeight(weight) {}

    int32_t read(Book book) override;

   private:
    int32_t storedWeight;
};

}  // namespace objc_catalog::fixture
