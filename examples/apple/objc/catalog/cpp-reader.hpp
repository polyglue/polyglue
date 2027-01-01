#pragma once

#include <catalog/Book.hpp>
#include <catalog/Reader.hpp>

namespace catalog::fixture {

// A C++ reader that weighs the title length, so Objective-C can tell the readers apart.
class CppReader final : public Reader {
   public:
    explicit CppReader(int32_t weight) : storedWeight(weight) {}

    int32_t read(Book book) override;

   private:
    int32_t storedWeight;
};

}  // namespace catalog::fixture
