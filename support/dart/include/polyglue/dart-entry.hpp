#ifndef POLYGLUE_DART_ENTRY_HPP
#define POLYGLUE_DART_ENTRY_HPP

#include <polyglue/dart-attachment.hpp>

namespace polyglue::dart {

class Entry {
   public:
    explicit Entry(const Attachment* attachment) noexcept : previous_(active_) {
        active_ = attachment;
    }

    Entry(const Entry&) = delete;
    Entry& operator=(const Entry&) = delete;

    ~Entry() {
        active_ = previous_;
    }

    static bool admits(const Attachment* attachment) noexcept {
        return active_ == attachment && attachment->on_owner_thread();
    }

   private:
    const Attachment* previous_;
    inline static thread_local const Attachment* active_ = nullptr;
};

}  // namespace polyglue::dart

#endif
