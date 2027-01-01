#ifndef POLYGLUE_CORRELATION_IDS_HPP
#define POLYGLUE_CORRELATION_IDS_HPP

#include <atomic>
#include <cstdint>

namespace polyglue {

// Trace events name contexts, attachments and async operations by IDs the runtime generates, never by a handle, a pointer or a thread identity. IDs start at 1, so 0 means none.
class CorrelationIds {
   public:
    static std::uint64_t next() noexcept {
        static std::atomic<std::uint64_t> issued{0};
        return issued.fetch_add(1, std::memory_order_relaxed) + 1;
    }
};

}  // namespace polyglue

#endif
