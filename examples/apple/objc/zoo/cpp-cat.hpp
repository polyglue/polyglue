#ifndef OBJC_ZOO_CPP_CAT_HPP
#define OBJC_ZOO_CPP_CAT_HPP

#include <polyglue-native.hpp>

#include <string>
#include <utility>

namespace fixture {

// A C++ animal that is not a dog, so a cast to a dog finds nothing.
class CppCat final : public objc_zoo::Animal {
   public:
    explicit CppCat(std::string name) : storedName(std::move(name)) {}

    std::string name() override {
        return storedName;
    }

    int32_t legs() override {
        return 4;
    }

   private:
    std::string storedName;
};

}  // namespace fixture

#endif
