#ifndef POLYGLUE_EXECUTOR_BINDING_HPP
#define POLYGLUE_EXECUTOR_BINDING_HPP

#include <polyglue/executor.h>
#include <polyglue/status-code.hpp>

namespace polyglue {

// A binding owns its executor only after publication, so a failed attach or bind leaves the executor with its caller.
class ExecutorBinding {
   public:
    explicit ExecutorBinding(polyglue_executor descriptor) noexcept : storedDescriptor(descriptor) {}

    ~ExecutorBinding() {
        if (storedAccepted && storedDescriptor.destroy != nullptr) {
            storedDescriptor.destroy(storedDescriptor.cookie);
        }
    }

    ExecutorBinding(const ExecutorBinding&) = delete;
    ExecutorBinding& operator=(const ExecutorBinding&) = delete;

    void accept() noexcept { storedAccepted = true; }
    bool isCurrent() const noexcept { return storedDescriptor.isCurrent(storedDescriptor.cookie) != 0; }
    Status submit(polyglue_task task) const noexcept { return StatusCode::from(storedDescriptor.submit(storedDescriptor.cookie, task)); }

   private:
    polyglue_executor storedDescriptor;
    bool storedAccepted = false;
};

}  // namespace polyglue

#endif
