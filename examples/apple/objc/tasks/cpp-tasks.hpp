#ifndef OBJC_TASKS_CPP_TASKS_HPP
#define OBJC_TASKS_CPP_TASKS_HPP

#include <polyglue-native.hpp>

#include <mutex>
#include <optional>
#include <string>

namespace fixture {

// C++ tasks that complete async calls, call the blocks Objective-C passes and await an Objective-C worker.
class CppTasks final : public objc_tasks::Tasks::Provider {
   public:
    void count(objc_tasks::Job job, polyglue::Completion<int32_t> completion) override;
    void echo(objc_tasks::Job job, polyglue::Completion<objc_tasks::Job> completion) override;
    void reset(polyglue::Completion<void> completion) override;
    void find(std::string name, polyglue::Completion<std::optional<std::string>> completion) override;
    void open(std::string name, polyglue::Completion<std::shared_ptr<objc_tasks::Handle>> completion) override;
    void flag(bool on, polyglue::Completion<bool> completion) override;
    void refuse(polyglue::Completion<int32_t> completion) override;
    int32_t progress(int32_t steps, objc_tasks::Progress report) override;
    void keep(objc_tasks::Progress report) override;
    int32_t fire(int32_t done) override;
    int32_t once(objc_tasks::Progress report) override;
    std::string apply(objc_tasks::Transform transform, std::string text) override;
    int32_t visit(std::shared_ptr<objc_tasks::Visitor> visitor) override;
    int32_t drive() override;

   private:
    std::mutex storedLock;
    objc_tasks::Progress storedReport;
};

}  // namespace fixture

#endif
