#include <cstdint>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

#include "cpp-referee.hpp"

namespace app::checks {

// C++ checks a referee implemented in another language: results cross inside a record, an optional and a list, and as parameters.
class RefereeVerification {
   public:
    static int32_t run(const std::shared_ptr<Referee>& other) {
        using Score = CppReferee::Score;
        using Note = CppReferee::Note;
        const auto reviewed = other->review(Verdict{Score::success(41), Note::failure(Failure{3, "late"})});

        if (!reviewed.points.isSuccess() || reviewed.points.value() != 42 || reviewed.note.isSuccess() || reviewed.note.error().code != 3 || reviewed.note.error().detail != "late") {
            throw std::runtime_error("reviewed verdict differs");
        }

        const auto doubled = other->pick(Score::success(21));
        const auto denied = other->pick(Score::failure(Denial::Expired));

        if (!doubled || !doubled->isSuccess() || doubled->value() != 42 || !denied || denied->isSuccess() || denied->error() != Denial::Expired || other->pick(std::nullopt).has_value()) {
            throw std::runtime_error("picked scores differ");
        }

        const auto tallied = other->tally({Score::success(1), Score::failure(Denial::Locked)}, polyglue::Result<void, Failure>::success());
        const auto stopped = other->tally({Score::success(1)}, polyglue::Result<void, Failure>::failure(Failure{9, "stop"}));

        if (tallied.size() != 2 || tallied[0].isSuccess() || tallied[0].error() != Denial::Locked || !tallied[1].isSuccess() || tallied[1].value() != 1 || !stopped.empty()) {
            throw std::runtime_error("tallied scores differ");
        }

        return 8;
    }
};

}  // namespace app::checks

std::shared_ptr<app::checks::Referee> app::checks::Referee::create() {
    return std::make_shared<CppReferee>();
}

int32_t app::checks::Referee::verify(std::shared_ptr<Referee> other) {
    return RefereeVerification::run(other);
}
