#pragma once

#include <kennel/Tag.hpp>
#include <string>
#include <utility>

namespace kennel {

// A C++ tag that the kennel streams to Dart as a reference.
class CppTag final : public Tag {
   public:
    explicit CppTag(std::string name) : storedName(std::move(name)) {}

    std::string name() override {
        return storedName;
    }

   private:
    std::string storedName;
};

}  // namespace kennel
