#ifndef POLYGLUE_DART_VISIT_HPP
#define POLYGLUE_DART_VISIT_HPP

#include <polyglue/dart-entry.hpp>

namespace polyglue::dart {

// Runs an isolate on the thread it is pinned to while the thread runs no Dart code of that isolate, and gives the thread back to the isolate it ran before. Flutter pins the isolates of its engines to the platform thread, where native code of the app and other engines call them.
class Visit {
   public:
    explicit Visit(const Attachment& attachment) noexcept : storedVm(attachment.vm()), storedPrevious(storedVm.currentIsolate()) {
        if (storedPrevious != nullptr) {
            storedVm.exitIsolate();
        }

        storedVm.enterIsolate(attachment.isolate());
    }

    Visit(const Visit&) = delete;
    Visit& operator=(const Visit&) = delete;

    ~Visit() {
        storedVm.exitIsolate();

        if (storedPrevious != nullptr) {
            storedVm.enterIsolate(storedPrevious);
        }
    }

    // A thread that runs another isolate may leave it only inside a native call that isolate started, because a finalizer runs while the VM collects.
    static bool admits(const Attachment& attachment) noexcept {
        const auto current = attachment.vm().currentIsolate();
        return current != attachment.isolate() && attachment.onIsolate() && (current == nullptr || Entry::current() != nullptr);
    }

   private:
    const Vm& storedVm;
    const Vm::Isolate storedPrevious;
    // The visited isolate has not called native code yet, so no call is inline until it does.
    const Entry storedEntry{nullptr};
};

}  // namespace polyglue::dart

#endif
