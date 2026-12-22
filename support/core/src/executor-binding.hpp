#ifndef POLYGLUE_EXECUTOR_BINDING_HPP
#define POLYGLUE_EXECUTOR_BINDING_HPP

#include <polyglue/executor.h>

#include <polyglue/status.hpp>
#include <utility>

#include "library-lease.hpp"

namespace polyglue {

// A binding owns its executor only after publication, so a failed attach or bind leaves the executor with its caller. It also leases the library of the executor, which stays loaded until the destroy callback returned.
class ExecutorBinding {
   public:
    ExecutorBinding(abi::Executor descriptor, LibraryLease library) noexcept : storedLibrary(std::move(library)), storedDescriptor(descriptor) {}

    ~ExecutorBinding() {
        if (storedAccepted && storedDescriptor.destroy != nullptr) {
            storedDescriptor.destroy(storedDescriptor.cookie);
        }
    }

    ExecutorBinding(const ExecutorBinding&) = delete;
    ExecutorBinding& operator=(const ExecutorBinding&) = delete;

    void accept() noexcept { storedAccepted = true; }
    bool isCurrent() const noexcept { return storedDescriptor.isCurrent(storedDescriptor.cookie) != 0; }
    Status submit(abi::Task task) const noexcept { return static_cast<Status>(storedDescriptor.submit(storedDescriptor.cookie, task)); }

   private:
    LibraryLease storedLibrary;
    abi::Executor storedDescriptor;
    bool storedAccepted = false;
};

}  // namespace polyglue

#endif
