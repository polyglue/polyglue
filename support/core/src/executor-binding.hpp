#ifndef POLYGLUE_EXECUTOR_BINDING_HPP
#define POLYGLUE_EXECUTOR_BINDING_HPP

#include <polyglue/executor.h>

namespace polyglue {

// A binding owns its executor only after publication, so a failed attach or bind leaves the executor with its caller.
class ExecutorBinding {
   public:
    explicit ExecutorBinding(polyglue_executor descriptor) noexcept : stored_descriptor(descriptor) {}

    ~ExecutorBinding() {
        if (stored_accepted && stored_descriptor.destroy != nullptr) {
            stored_descriptor.destroy(stored_descriptor.cookie);
        }
    }

    ExecutorBinding(const ExecutorBinding&) = delete;
    ExecutorBinding& operator=(const ExecutorBinding&) = delete;

    void accept() noexcept { stored_accepted = true; }
    bool is_current() const noexcept { return stored_descriptor.is_current(stored_descriptor.cookie) != 0; }
    polyglue_status submit(polyglue_task task) const noexcept { return stored_descriptor.submit(stored_descriptor.cookie, task); }

   private:
    polyglue_executor stored_descriptor;
    bool stored_accepted = false;
};

}  // namespace polyglue

#endif
