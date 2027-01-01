#ifndef OBJC_TASKS_CPP_RECEIPT_HPP
#define OBJC_TASKS_CPP_RECEIPT_HPP

#include <tasks/Receipt.hpp>

#include <string>
#include <utility>

namespace fixture {

// A C++ receipt that an async operation returns to Objective-C.
class CppReceipt final : public tasks::Receipt {
   public:
    explicit CppReceipt(std::string label) : storedLabel(std::move(label)) {}

    std::string label() override {
        return storedLabel;
    }

   private:
    std::string storedLabel;
};

}  // namespace fixture

#endif
