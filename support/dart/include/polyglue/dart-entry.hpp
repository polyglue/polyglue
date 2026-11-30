#ifndef POLYGLUE_DART_ENTRY_HPP
#define POLYGLUE_DART_ENTRY_HPP

#include <polyglue/dart-attachment.hpp>

namespace polyglue::dart {

class Entry {
   public:
    explicit Entry(const Attachment* attachment) noexcept : previous(active) {
        active = attachment;
    }

    Entry(const Entry&) = delete;
    Entry& operator=(const Entry&) = delete;

    ~Entry() {
        active = previous;
    }

    static bool admits(const Attachment* attachment) noexcept {
        return active == attachment && attachment->on_owner_thread();
    }

   private:
    const Attachment* previous;
    inline static thread_local const Attachment* active = nullptr;
};

}  // namespace polyglue::dart

#endif
