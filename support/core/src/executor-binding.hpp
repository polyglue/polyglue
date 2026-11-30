#ifndef POLYGLUE_EXECUTOR_BINDING_HPP
#define POLYGLUE_EXECUTOR_BINDING_HPP

#include <polyglue/executor.h>

namespace polyglue {

// A binding owns its executor only after publication, so a failed attach or bind leaves the executor with its caller.
class ExecutorBinding {
   public:
    explicit ExecutorBinding(polyglue_executor descriptor) noexcept : descriptor_(descriptor) {}

    ~ExecutorBinding() {
        if (accepted_ && descriptor_.destroy != nullptr) {
            descriptor_.destroy(descriptor_.cookie);
        }
    }

    ExecutorBinding(const ExecutorBinding&) = delete;
    ExecutorBinding& operator=(const ExecutorBinding&) = delete;

    void accept() noexcept { accepted_ = true; }
    bool is_current() const noexcept { return descriptor_.is_current(descriptor_.cookie) != 0; }
    polyglue_status submit(polyglue_task task) const noexcept { return descriptor_.submit(descriptor_.cookie, task); }

   private:
    polyglue_executor descriptor_;
    bool accepted_ = false;
};

}  // namespace polyglue

#endif
