#ifndef POLYGLUE_TASK_MEETING_HPP
#define POLYGLUE_TASK_MEETING_HPP

#include <atomic>

namespace polyglue::detail {

// Where the suspension of a coroutine and the end of what it waits for meet, on one thread or on two. Only the second one to arrive continues the coroutine.
// So a coroutine never continues before its suspension is complete, and a loop over work that ends at once uses no stack. A symmetric transfer needs a tail call for that, which Emscripten does not make.
class TaskMeeting {
   public:
    // True for the second arrival, which then sees everything the first one wrote. The first one touches nothing of the coroutine afterwards.
    [[nodiscard]] bool arrive() noexcept { return storedArrived.exchange(true, std::memory_order_acq_rel); }

   private:
    std::atomic<bool> storedArrived = false;
};

}  // namespace polyglue::detail

#endif
