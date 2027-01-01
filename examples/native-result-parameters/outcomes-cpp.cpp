#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <optional>
#include <outcomes/Court.hpp>
#include <outcomes/Fault.hpp>
#include <outcomes/Judge.hpp>
#include <outcomes/Note.hpp>
#include <outcomes/Referee.hpp>
#include <outcomes/Verdict.hpp>
#include <polyglue/service-registry.hpp>
#include <string>
#include <vector>

#define CHECK(condition)                                                                 \
    do {                                                                                 \
        if (!(condition)) {                                                              \
            std::fprintf(stderr, "Check failed at line %d: %s\n", __LINE__, #condition); \
            std::abort();                                                                \
        }                                                                                \
    } while (0)

namespace outcomes::check {

// The judge adds the points, the note length and 100 for a finished task, and subtracts each failure code.
class Judge final : public outcomes::Judge {
   public:
    int32_t score(polyglue::Result<int32_t, outcomes::Fault> points, polyglue::Result<outcomes::Note, outcomes::Fault> note, polyglue::Result<void, outcomes::Fault> done) override {
        int32_t total = points.isSuccess() ? points.value() : -static_cast<int32_t>(points.error());
        total += note.isSuccess() ? static_cast<int32_t>(note.value().text.size()) : -static_cast<int32_t>(note.error());
        total += done.isSuccess() ? 100 : -static_cast<int32_t>(done.error());
        return total;
    }
};

// The referee doubles successful points and turns a failed note into a Gone failure.
class Referee final : public outcomes::Referee {
   public:
    outcomes::Verdict review(outcomes::Verdict verdict) override {
        auto points = verdict.points.isSuccess() ? polyglue::Result<int32_t, outcomes::Fault>::success(verdict.points.value() * 2) : verdict.points;
        auto note = verdict.note.isSuccess() ? verdict.note : polyglue::Result<outcomes::Note, outcomes::Fault>::failure(outcomes::Fault::Gone);
        return outcomes::Verdict{points, note};
    }

    std::optional<polyglue::Result<int32_t, outcomes::Fault>> pick(std::optional<polyglue::Result<outcomes::Note, outcomes::Fault>> note) override {
        if (!note.has_value()) {
            return std::nullopt;
        }

        return score(*note);
    }

    std::vector<polyglue::Result<int32_t, outcomes::Fault>> tally(std::vector<polyglue::Result<outcomes::Note, outcomes::Fault>> notes) override {
        std::vector<polyglue::Result<int32_t, outcomes::Fault>> scores;

        for (const auto& note : notes) {
            scores.push_back(score(note));
        }

        return scores;
    }

   private:
    // A successful note scores its length, and a failure passes through.
    static polyglue::Result<int32_t, outcomes::Fault> score(const polyglue::Result<outcomes::Note, outcomes::Fault>& note) {
        return note.isSuccess() ? polyglue::Result<int32_t, outcomes::Fault>::success(static_cast<int32_t>(note.value().text.size())) : polyglue::Result<int32_t, outcomes::Fault>::failure(note.error());
    }
};

// The court completes with the first successful length among the note and its appeals, or with no decision when every one failed.
class Court final : public outcomes::Court {
   public:
    void decide(polyglue::Result<outcomes::Note, outcomes::Fault> note, std::vector<polyglue::Result<outcomes::Note, outcomes::Fault>> appeals, polyglue::Completion<std::optional<polyglue::Result<int32_t, outcomes::Fault>>> completion) override {
        appeals.insert(appeals.begin(), note);
        std::optional<polyglue::Result<int32_t, outcomes::Fault>> decision;

        for (const auto& appeal : appeals) {
            if (appeal.isSuccess()) {
                decision = polyglue::Result<int32_t, outcomes::Fault>::success(static_cast<int32_t>(appeal.value().text.size()));
                break;
            }
        }

        CHECK(completion.complete(decision) == polyglue::Status::Ok);
    }
};

}  // namespace outcomes::check

// Business results cross the C ABI as arguments in both directions, success and failure alike.
int main() {
    polyglue::ServiceRegistry::set<outcomes::Judge>(std::make_shared<outcomes::check::Judge>());

    {
        const auto judge = polyglue::ServiceRegistry::get<outcomes::Judge>();
        CHECK(judge->score(polyglue::Result<int32_t, outcomes::Fault>::success(7), polyglue::Result<outcomes::Note, outcomes::Fault>::success(outcomes::Note{"four"}), polyglue::Result<void, outcomes::Fault>::success()) == 111);
        CHECK(judge->score(polyglue::Result<int32_t, outcomes::Fault>::failure(outcomes::Fault::Gone), polyglue::Result<outcomes::Note, outcomes::Fault>::failure(outcomes::Fault::Busy), polyglue::Result<void, outcomes::Fault>::failure(outcomes::Fault::Gone)) == -5);
    }

    polyglue::ServiceRegistry::set<outcomes::Referee>(std::make_shared<outcomes::check::Referee>());

    // A record holds results as fields, and the reviewed record comes back through the C ABI.
    {
        const auto referee = polyglue::ServiceRegistry::get<outcomes::Referee>();
        const auto reviewed = referee->review(outcomes::Verdict{polyglue::Result<int32_t, outcomes::Fault>::success(21), polyglue::Result<outcomes::Note, outcomes::Fault>::success(outcomes::Note{"four"})});
        CHECK(reviewed.points.isSuccess() && reviewed.points.value() == 42);
        CHECK(reviewed.note.isSuccess() && reviewed.note.value().text == "four");

        const auto failed = referee->review(outcomes::Verdict{polyglue::Result<int32_t, outcomes::Fault>::failure(outcomes::Fault::Busy), polyglue::Result<outcomes::Note, outcomes::Fault>::failure(outcomes::Fault::Busy)});
        CHECK(!failed.points.isSuccess() && failed.points.error() == outcomes::Fault::Busy);
        CHECK(!failed.note.isSuccess() && failed.note.error() == outcomes::Fault::Gone);

        // An optional and a list hold results too.
        const auto picked = referee->pick(polyglue::Result<outcomes::Note, outcomes::Fault>::success(outcomes::Note{"four"}));
        CHECK(picked.has_value() && picked->isSuccess() && picked->value() == 4);
        CHECK(!referee->pick(std::nullopt).has_value());

        const auto tallied = referee->tally({polyglue::Result<outcomes::Note, outcomes::Fault>::success(outcomes::Note{"four"}), polyglue::Result<outcomes::Note, outcomes::Fault>::failure(outcomes::Fault::Busy)});
        CHECK(tallied.size() == 2 && tallied[0].isSuccess() && tallied[0].value() == 4);
        CHECK(!tallied[1].isSuccess() && tallied[1].error() == outcomes::Fault::Busy);
    }

    polyglue::ServiceRegistry::set<outcomes::Court>(std::make_shared<outcomes::check::Court>());

    // An async operation takes a result and a list of results and completes with an optional result.
    {
        const auto court = polyglue::ServiceRegistry::get<outcomes::Court>();
        const auto decided = court->decide(polyglue::Result<outcomes::Note, outcomes::Fault>::failure(outcomes::Fault::Busy), {polyglue::Result<outcomes::Note, outcomes::Fault>::success(outcomes::Note{"seven"})}).get();
        CHECK(decided.has_value() && decided->isSuccess() && decided->value() == 5);
        CHECK(!court->decide(polyglue::Result<outcomes::Note, outcomes::Fault>::failure(outcomes::Fault::Gone), {}).get().has_value());
    }

    polyglue::ServiceRegistry::clear<outcomes::Court>();
    polyglue::ServiceRegistry::clear<outcomes::Referee>();
    polyglue::ServiceRegistry::clear<outcomes::Judge>();
    std::puts("C++ result parameters and fields passed");
}
