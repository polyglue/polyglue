#pragma once

#include <string>
#include <utility>

#include "refuge.hpp"

namespace refuge {

// A C++ object that only offers the root interface, so Dart sees a plain resident.
class CppTag final : public Resident {
   public:
    explicit CppTag(std::string name) : storedName(std::move(name)) {}

    std::string name() override {
        return storedName;
    }

   private:
    std::string storedName;
};

}  // namespace refuge
