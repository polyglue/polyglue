#ifndef TIMELINE_CPP_SCHEDULER_HPP
#define TIMELINE_CPP_SCHEDULER_HPP

#include "polyglue-native.hpp"

#include <chrono>
#include <cstdint>

namespace app::timeline {

// The scheduler completes its async operation with a variant built from a date and a duration.
class CppScheduler final : public Scheduler::Provider {
   public:
    void later(std::chrono::year_month_day day, std::chrono::nanoseconds by, polyglue::Completion<Reply> completion) override {
        const auto later = std::chrono::sys_days{day} + std::chrono::duration_cast<std::chrono::days>(by);
        const auto ordinal = static_cast<int32_t>(later.time_since_epoch().count());
        (void)completion.complete(Reply{Reply::Count{ordinal}});
    }
};

}  // namespace app::timeline

#endif
