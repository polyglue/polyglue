#ifndef POLYGLUE_DART_ENTRY_HPP
#define POLYGLUE_DART_ENTRY_HPP

#include <polyglue/dart-attachment.hpp>

namespace polyglue::dart {

class Entry {
   public:
    explicit Entry(const Attachment* attachment) noexcept : previous(active) {
        if (attachment != nullptr) {
            attachment->follow();
        }

        active = attachment;
    }

    Entry(const Entry&) = delete;
    Entry& operator=(const Entry&) = delete;

    ~Entry() {
        active = previous;
    }

    // Only the thread running the isolate is inside a native call the isolate started, whichever thread of the pool that is.
    static bool admits(const Attachment* attachment) noexcept {
        return attachment != nullptr && active == attachment;
    }

   private:
    const Attachment* previous;
    inline static thread_local const Attachment* active = nullptr;
};

}  // namespace polyglue::dart

#endif
