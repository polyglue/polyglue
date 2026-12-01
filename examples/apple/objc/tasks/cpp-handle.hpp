#ifndef OBJC_TASKS_CPP_HANDLE_HPP
#define OBJC_TASKS_CPP_HANDLE_HPP

#include <polyglue-native.hpp>

#include <string>
#include <utility>

namespace fixture {

// A C++ handle that an async operation returns to Objective-C.
class CppHandle final : public objc_tasks::Handle {
   public:
    explicit CppHandle(std::string label) : storedLabel(std::move(label)) {}

    std::string label() override {
        return storedLabel;
    }

   private:
    std::string storedLabel;
};

}  // namespace fixture

#endif
