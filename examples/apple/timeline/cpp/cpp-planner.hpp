#ifndef TIMELINE_CPP_PLANNER_HPP
#define TIMELINE_CPP_PLANNER_HPP

#include <timeline/Entry.hpp>
#include <timeline/Guest.hpp>
#include <timeline/Mood.hpp>
#include <timeline/Pass.hpp>
#include <timeline/Planner.hpp>
#include <timeline/Proof.hpp>
#include <timeline/Reply.hpp>
#include <timeline/Verdict.hpp>

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <memory>
#include <utility>
#include <vector>

namespace app::timeline {

// The planner completes its async operation with a variant built from a date and a duration.
class CppPlanner final : public Planner {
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

    // Completes with the proof Swift passed and a copy that shares a slice of its photo, so DataRef values cross inside async values.
    void album(Proof proof, polyglue::Completion<std::vector<Proof>> completion) override {
        Proof copy{proof.photo.slice(1, proof.photo.size() - 1), proof.caption + " copy"};
        (void)completion.complete(std::vector<Proof>{std::move(proof), std::move(copy)});
    }

    // Completes with a slice of the photo Swift passed, which shares its bytes.
    void develop(polyglue::DataRef photo, polyglue::Completion<polyglue::DataRef> completion) override {
        (void)completion.complete(photo.slice(1, photo.size() - 1));
    }

    // Seats the first guest of the group in the seat of the pass, or keeps the pass when the group is empty.
    void seat(std::vector<std::shared_ptr<Guest>> group, Pass pass, polyglue::Completion<Entry> completion) override {
        if (group.empty()) {
            (void)completion.complete(Entry{Entry::Seated{std::move(pass)}});
            return;
        }

        (void)completion.complete(Entry{Entry::Seated{Pass{group.front(), pass.seat}}});
    }
};

}  // namespace app::timeline

#endif
