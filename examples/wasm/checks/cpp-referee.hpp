#ifndef CHECKS_CPP_REFEREE_HPP
#define CHECKS_CPP_REFEREE_HPP

#include <algorithm>
#include <checks/Denial.hpp>
#include <checks/Failure.hpp>
#include <checks/Referee.hpp>
#include <checks/Verdict.hpp>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace app::checks {

class CppReferee final : public Referee {
   public:
    using Score = polyglue::Result<int32_t, Denial>;
    using Note = polyglue::Result<std::string, Failure>;

    // A successful score gains one point and a successful note an exclamation mark, while each failure passes through unchanged.
    Verdict review(Verdict verdict) override {
        const auto points = verdict.points.isSuccess() ? Score::success(verdict.points.value() + 1) : verdict.points;
        const auto note = verdict.note.isSuccess() ? Note::success(verdict.note.value() + "!") : verdict.note;
        return Verdict{points, note};
    }

    // A successful score is doubled, and no score stays absent.
    std::optional<Score> pick(std::optional<Score> score) override {
        if (!score.has_value() || !score->isSuccess()) {
            return score;
        }

        return Score::success(score->value() * 2);
    }

    // A finished tally returns the scores in reverse order, and an unfinished one returns no scores.
    std::vector<Score> tally(std::vector<Score> scores, polyglue::Result<void, Failure> done) override {
        if (!done.isSuccess()) {
            return {};
        }

        std::reverse(scores.begin(), scores.end());
        return scores;
    }
};

}  // namespace app::checks

#endif
