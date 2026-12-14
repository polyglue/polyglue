#ifndef TIMELINE_CPP_PLANNER_HPP
#define TIMELINE_CPP_PLANNER_HPP

#include "timeline.hpp"

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <utility>
#include <vector>

namespace app::timeline {

// The planner completes its async operation with a variant built from a date and a duration.
class CppPlanner final : public Planner::Provider {
   public:
    void later(std::chrono::year_month_day day, std::chrono::nanoseconds by, polyglue::Completion<Reply> completion) override {
        const auto later = std::chrono::sys_days{day} + std::chrono::duration_cast<std::chrono::days>(by);
        const auto ordinal = static_cast<int32_t>(later.time_since_epoch().count());
        (void)completion.complete(Reply{Reply::Count{ordinal}});
    }

    // The ranking puts the verdict's points first and the scores after them in reverse order.
    void rank(Verdict verdict, std::vector<polyglue::Result<int32_t, Mood>> scores, polyglue::Completion<std::vector<polyglue::Result<int32_t, Mood>>> completion) override {
        std::ranges::reverse(scores);
        scores.insert(scores.begin(), verdict.points);
        (void)completion.complete(std::move(scores));
    }

    // Completes with a slice of the photo Swift passed, which shares its bytes.
    void develop(polyglue::DataRef photo, polyglue::Completion<polyglue::DataRef> completion) override {
        (void)completion.complete(photo.slice(1, photo.size() - 1));
    }
};

}  // namespace app::timeline

#endif
