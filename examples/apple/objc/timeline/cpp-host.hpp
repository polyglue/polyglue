#pragma once

#include "objc-timeline.hpp"

#include <string>
#include <utility>

namespace objc_timeline::fixture {

// A C++ host that Objective-C receives inside variant cases and hands back.
class CppHost final : public Host {
   public:
    explicit CppHost(std::string name) : storedName(std::move(name)) {}

    std::string name() override {
        return storedName;
    }

   private:
    std::string storedName;
};

}  // namespace objc_timeline::fixture
