#pragma once

#include <algorithm>
#include <cstdint>
#include <memory>
#include <optional>
#include <referee/Denial.hpp>
#include <referee/Failure.hpp>
#include <referee/Referee.hpp>
#include <referee/Scorer.hpp>
#include <referee/Verdict.hpp>
#include <stdexcept>
#include <string>
#include <vector>

namespace referee {

// Reviews, picks and tallies results, and checks that a Dart scorer answers the same way.
class CppReferee final : public Referee {
   public:
    using Score = polyglue::Result<int32_t, Denial>;
    using Note = polyglue::Result<std::string, Failure>;
    using Done = polyglue::Result<void, Failure>;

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
    std::vector<Score> tally(std::vector<Score> scores, Done done) override {
        if (!done.isSuccess()) {
            return {};
        }

        std::reverse(scores.begin(), scores.end());
        return scores;
    }

    // Calls the Dart scorer with results in every position and checks each answer.
    int32_t consult(std::shared_ptr<Scorer> scorer) override {
        const auto reviewed = scorer->review(Verdict{Score::success(41), Note::failure(Failure{3, "late"})});

        if (!reviewed.points.isSuccess() || reviewed.points.value() != 42 || reviewed.note.isSuccess() || reviewed.note.error().code != 3 || reviewed.note.error().detail != "late") {
            throw std::runtime_error("reviewed verdict differs");
        }

        const auto doubled = scorer->pick(Score::success(21));
        const auto denied = scorer->pick(Score::failure(Denial::Expired));

        if (!doubled || !doubled->isSuccess() || doubled->value() != 42 || !denied || denied->isSuccess() || denied->error() != Denial::Expired || scorer->pick(std::nullopt).has_value()) {
            throw std::runtime_error("picked scores differ");
        }

        const auto tallied = scorer->tally({Score::success(1), Score::failure(Denial::Locked)}, Done::success());
        const auto stopped = scorer->tally({Score::success(1)}, Done::failure(Failure{9, "stop"}));

        if (tallied.size() != 2 || tallied[0].isSuccess() || tallied[0].error() != Denial::Locked || !tallied[1].isSuccess() || tallied[1].value() != 1 || !stopped.empty()) {
            throw std::runtime_error("tallied scores differ");
        }

        return 8;
    }
};

}  // namespace referee
