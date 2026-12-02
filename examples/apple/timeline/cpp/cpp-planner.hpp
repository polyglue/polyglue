#ifndef TIMELINE_CPP_PLANNER_HPP
#define TIMELINE_CPP_PLANNER_HPP

#include "timeline.hpp"

#include <chrono>
#include <cstdint>

namespace app::timeline {

// The planner completes its async operation with a variant built from a date and a duration.
class CppPlanner final : public Planner::Provider {
   public:
    void later(std::chrono::year_month_day day, std::chrono::nanoseconds by, polyglue::Completion<Reply> completion) override {
        const auto later = std::chrono::sys_days{day} + std::chrono::duration_cast<std::chrono::days>(by);
        const auto ordinal = static_cast<int32_t>(later.time_since_epoch().count());
        (void)completion.complete(Reply{Reply::Count{ordinal}});
    }
};

}  // namespace app::timeline

#endif
