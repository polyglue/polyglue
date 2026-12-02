#ifndef OBJC_TASKS_CPP_BAKERY_HPP
#define OBJC_TASKS_CPP_BAKERY_HPP

#include <objc-tasks.hpp>

#include <mutex>
#include <optional>
#include <string>

namespace fixture {

// A C++ bakery that completes async calls, call the blocks Objective-C passes and await an Objective-C baker.
class CppBakery final : public objc_tasks::Bakery::Provider {
   public:
    void count(objc_tasks::Order order, polyglue::Completion<int32_t> completion) override;
    void repeat(objc_tasks::Order order, polyglue::Completion<objc_tasks::Order> completion) override;
    void reset(polyglue::Completion<void> completion) override;
    void find(std::string name, polyglue::Completion<std::optional<std::string>> completion) override;
    void open(std::string name, polyglue::Completion<std::shared_ptr<objc_tasks::Receipt>> completion) override;
    void flag(bool on, polyglue::Completion<bool> completion) override;
    void refuse(polyglue::Completion<int32_t> completion) override;
    int32_t progress(int32_t steps, objc_tasks::Progress report) override;
    void keep(objc_tasks::Progress report) override;
    int32_t fire(int32_t done) override;
    int32_t once(objc_tasks::Progress report) override;
    std::string apply(objc_tasks::Transform transform, std::string text) override;
    int32_t visit(std::shared_ptr<objc_tasks::Taster> taster) override;
    int32_t serve() override;

   private:
    std::mutex storedLock;
    objc_tasks::Progress storedReport;
};

}  // namespace fixture

#endif
