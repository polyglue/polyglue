#include <atomic>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <memory>
#include <optional>
#include <polyglue/service-registry.hpp>
#include <string>
#include <thread>
#include <utility>
#include <vector>

#include "progress-c.h"
#include "receipt-cpp.hpp"
#include "transfers.hpp"

#define CHECK(condition)                                                                 \
    do {                                                                                 \
        if (!(condition)) {                                                              \
            std::fprintf(stderr, "Check failed at line %d: %s\n", __LINE__, #condition); \
            std::abort();                                                                \
        }                                                                                \
    } while (0)

namespace transfers::check {

std::atomic<int> releasedStates = 0;

struct State {
    int calls = 0;
    ~State() { ++releasedStates; }
};

class Downloader final : public transfers::Downloader::Provider {
   public:
    Downloader() = default;
    Downloader(const Downloader&) = delete;
    Downloader& operator=(const Downloader&) = delete;

    ~Downloader() override {
        for (auto& worker : workers) {
            worker.join();
        }
    }

    int64_t run(int64_t size, transfers::Progress progress) override {
        int64_t done = 0;

        while (done < size && progress(done + 1, size)) {
            ++done;
        }

        return done;
    }

    void keep(transfers::Progress progress) override { kept = std::move(progress); }
    bool fire(int64_t done) override { return kept(done, done); }
    void forget() override {
        kept = nullptr;
        storedTask.reset();
        storedPlan.reset();
        storedBoard.clear();
    }

    int64_t maybe(int64_t size, std::optional<transfers::Progress> progress) override {
        if (!progress) {
            return -1;
        }

        escaped = *progress;
        int64_t done = 0;

        while (done < size && (*progress)(done + 1, size)) {
            ++done;
        }

        return done;
    }

    void follow(std::optional<transfers::Progress> progress) override { kept = progress ? std::move(*progress) : nullptr; }

    std::string once(transfers::Label label, std::string text) override {
        auto first = label(text);

        try {
            (void)label(text);
            return "invoked twice";
        } catch (const polyglue::RuntimeError& error) {
            return error.status() == polyglue::Status::InvalidState ? first : "unexpected status";
        }
    }

    void escape(transfers::Progress progress) override { escaped = std::move(progress); }

    // Joins the finished count workers first, so their operations have ended and released the callbacks they held.
    int32_t late() override {
        for (auto& worker : workers) {
            worker.join();
        }

        workers.clear();

        try {
            (void)escaped(1, 1);
            return static_cast<int32_t>(polyglue::Status::Ok);
        } catch (const polyglue::RuntimeError& error) {
            return static_cast<int32_t>(error.status());
        }
    }

    int32_t elsewhere(transfers::Progress progress) override {
        auto status = static_cast<int32_t>(polyglue::Status::Ok);

        std::thread worker([&progress, &status] {
            try {
                (void)progress(1, 1);
            } catch (const polyglue::RuntimeError& error) {
                status = static_cast<int32_t>(error.status());
            }
        });
        worker.join();
        return status;
    }

    // Reports each step from a worker thread and keeps a copy of the callback, which goes stale once the count completes.
    void count(int64_t size, transfers::Progress progress, polyglue::Completion<int64_t> completion) override {
        escaped = progress;
        workers.emplace_back([size, progress = std::move(progress), completion = std::move(completion)]() mutable {
            int64_t done = 0;

            while (done < size && progress(done + 1, size)) {
                ++done;
            }

            (void)completion.complete(done);
        });
    }

    void hold(transfers::Progress progress, polyglue::Completion<void> completion) override {
        kept = std::move(progress);
        (void)completion.complete();
    }

    void queue(transfers::Task task, polyglue::Completion<int64_t> completion) override {
        const int64_t first = task.progress(1, 2) ? 1 : 0;
        storedTask = std::move(task);
        (void)completion.complete(first);
    }

    void lineup(int64_t count, polyglue::Completion<std::vector<transfers::Progress>> completion) override { (void)completion.complete(paces(count)); }

    void pacing(int64_t step, polyglue::Completion<transfers::Progress> completion) override { (void)completion.complete(pacer(step)); }

    int64_t chart(transfers::Plan plan) override {
        int64_t charted = 0;

        if (const auto* fixed = std::get_if<transfers::Plan::Fixed>(&plan.value)) {
            charted = fixed->value;
        } else if (const auto* paced = std::get_if<transfers::Plan::Paced>(&plan.value)) {
            charted = paced->value(1, 2) ? 1 : 0;
        } else if (const auto* spare = std::get_if<transfers::Plan::Spare>(&plan.value)) {
            charted = spare->value && spare->value.value()(1, 2) ? 1 : 0;
        } else if (const auto* many = std::get_if<transfers::Plan::Many>(&plan.value)) {
            charted = tally(many->value);
        }

        storedPlan = std::move(plan);
        return charted;
    }

    bool rechart(int64_t done) override {
        const auto* paced = storedPlan ? std::get_if<transfers::Plan::Paced>(&storedPlan->value) : nullptr;
        return paced != nullptr && paced->value(done, done + 1);
    }

    transfers::Plan route(int64_t step) override { return transfers::Plan{transfers::Plan::Paced{pacer(step)}}; }

    int64_t board(std::map<std::string, transfers::Progress> progress) override {
        int64_t accepted = 0;

        for (const auto& [name, item] : progress) {
            accepted += item(1, 2) ? 1 : 0;
        }

        storedBoard = std::move(progress);
        return accepted;
    }

    std::map<int64_t, transfers::Progress> boards(int64_t count) override {
        std::map<int64_t, transfers::Progress> boards;

        for (int64_t step = 1; step <= count; ++step) {
            boards.emplace(step, pacer(step));
        }

        return boards;
    }

    void chartLater(transfers::Plan plan, int64_t step, polyglue::Completion<transfers::Plan> completion) override {
        workers.emplace_back([this, plan = std::move(plan), step, completion = std::move(completion)]() mutable {
            const auto* paced = std::get_if<transfers::Plan::Paced>(&plan.value);
            (void)completion.complete(paced != nullptr && paced->value(1, 2) ? route(step) : transfers::Plan{transfers::Plan::Fixed{0}});
        });
    }

    // Names the text from a worker thread after the call returns, and a second call proves the label was one-shot.
    void name(transfers::Label label, std::string text, polyglue::Completion<std::string> completion) override {
        workers.emplace_back([label = std::move(label), text = std::move(text), completion = std::move(completion)]() mutable {
            auto first = label(text);

            try {
                (void)label(text);
                (void)completion.complete(std::string("invoked twice"));
            } catch (const polyglue::RuntimeError& error) {
                (void)completion.complete(error.status() == polyglue::Status::InvalidState ? std::move(first) : std::string("unexpected status"));
            }
        });
    }

    void probe(int64_t size, std::optional<transfers::Progress> progress, polyglue::Completion<int64_t> completion) override {
        if (!progress) {
            (void)completion.complete(int64_t{-1});
            return;
        }

        workers.emplace_back([size, progress = std::move(*progress), completion = std::move(completion)]() mutable {
            int64_t done = 0;

            while (done < size && progress(done + 1, size)) {
                ++done;
            }

            (void)completion.complete(done);
        });
    }

    bool audit(int64_t total, transfers::Inspect inspect) override { return inspect(std::make_shared<Receipt>(total)); }

    int64_t settle(int64_t total, transfers::Issue issue) override { return issue(total)->total(); }

    transfers::Progress pacer(int64_t step) override {
        return [step](int64_t done, int64_t total) { return done + step <= total; };
    }

    int64_t survey(int64_t size, transfers::Survey survey) override {
        return survey(size, [](int64_t done, int64_t total) { return done < total; });
    }

    std::string brand(transfers::Brand brand) override {
        const auto label = brand("#");
        return label("a") + label("b");
    }

    int64_t start(transfers::Task task) override {
        const auto first = task.progress(1, 2) ? 1 : 0;
        const auto later = task.later && (*task.later)(1, 2) ? 1 : 0;
        storedTask = std::move(task);
        return first + later;
    }

    bool resume(int64_t done) override { return storedTask && storedTask->progress(done, done + 1); }

    transfers::Task plan(int64_t step) override {
        // clang-format off
        return transfers::Task{"planned", [step](int64_t done, int64_t total) { return done + step <= total; }, [](int64_t done, int64_t) { return done == 1; }};
        // clang-format on
    }

    int64_t tally(std::vector<transfers::Progress> progress) override {
        int64_t accepted = 0;

        for (const auto& item : progress) {
            accepted += item(1, 1) ? 1 : 0;
        }

        return accepted;
    }

    std::vector<transfers::Progress> paces(int64_t count) override {
        std::vector<transfers::Progress> paces;

        for (int64_t step = 1; step <= count; ++step) {
            paces.push_back([step](int64_t done, int64_t total) { return done + step <= total; });
        }

        return paces;
    }

    std::optional<transfers::Progress> spare(int64_t step) override {
        if (step <= 0) {
            return std::nullopt;
        }

        return pacer(step);
    }

    polyglue::Result<transfers::Progress, transfers::PaceError> attempt(int64_t step) override {
        if (step <= 0) {
            return polyglue::Result<transfers::Progress, transfers::PaceError>::failure(transfers::PaceError::Stalled);
        }

        return polyglue::Result<transfers::Progress, transfers::PaceError>::success(pacer(step));
    }

   private:
    std::optional<transfers::Task> storedTask;
    std::optional<transfers::Plan> storedPlan;
    std::map<std::string, transfers::Progress> storedBoard;
    transfers::Progress kept;
    transfers::Progress escaped;
    std::vector<std::thread> workers;
};

class CallbackChecks {
   public:
    static void testCppCallbacksKeepTheirDeclaredLifetimes(const std::shared_ptr<transfers::Downloader>& downloader) {
        auto state = std::make_shared<State>();
        CHECK(downloader->run(5, [state](int64_t done, int64_t total) { return ++state->calls < 3 && done <= total; }) == 2);
        CHECK(state->calls == 3);

        downloader->keep([state](int64_t done, int64_t) { return ++state->calls > 3 && done == 7; });
        CHECK(downloader->fire(7));
        state.reset();
        CHECK(releasedStates == 0);
        downloader->forget();
        CHECK(releasedStates == 1);

        CHECK(downloader->once([](std::string value) { return value + "!"; }, "go") == "go!");

        // An optional callback may be absent, a present scoped one ends with the call, and a retained one stays until the implementation drops it.
        CHECK(downloader->maybe(3, std::nullopt) == -1);
        CHECK(downloader->maybe(3, [](int64_t done, int64_t) { return done < 2; }) == 1);
        CHECK(downloader->late() == static_cast<int32_t>(polyglue::Status::StaleHandle));
        auto followed = std::make_shared<State>();
        downloader->follow([followed](int64_t done, int64_t) { return done == 9; });
        followed.reset();
        CHECK(downloader->fire(9));
        downloader->follow(std::nullopt);
        CHECK(releasedStates == 2);

        downloader->escape([](int64_t, int64_t) { return true; });
        CHECK(downloader->late() == static_cast<int32_t>(polyglue::Status::StaleHandle));

        // An async operation keeps a scoped callback until it completes, and a worker thread calls it meanwhile.
        CHECK(downloader->count(4, [state = std::make_shared<State>()](int64_t done, int64_t) { return ++state->calls < 3 && done < 4; }).get() == 2);
        CHECK(downloader->late() == static_cast<int32_t>(polyglue::Status::StaleHandle));

        // A retained callback of an async operation works after the operation completed, until the implementation drops it.
        auto kept = std::make_shared<State>();
        const std::weak_ptr<State> watched = kept;
        downloader->hold([kept](int64_t done, int64_t) { return ++kept->calls == 1 && done == 9; }).get();
        kept.reset();
        CHECK(downloader->fire(9) && !watched.expired());
        downloader->forget();
        CHECK(watched.expired());

        // A callback receives a reference it may keep after the call, and returns one the implementation reads.
        std::shared_ptr<transfers::Receipt> audited;
        // clang-format off
        CHECK(downloader->audit(5, [&audited](std::shared_ptr<transfers::Receipt> receipt) {
            audited = std::move(receipt);
            return audited->total() == 5;
        }));
        // clang-format on
        CHECK(audited->total() == 5);
        CHECK(downloader->settle(7, [](int64_t total) { return std::make_shared<Receipt>(total * 2); }) == 14);

        // A returned callback belongs to the caller, so it works after the call and after a copy.
        const auto pace = downloader->pacer(2);
        const auto copied = pace;
        CHECK(pace(1, 3) && !copied(2, 3));

        // A callback receives a scoped callback for its own call, so it may call it then and finds it stale afterwards.
        transfers::Progress surveyed;
        // clang-format off
        CHECK(downloader->survey(4, [&surveyed](int64_t size, transfers::Progress progress) {
            int64_t done = 0;

            while (done < size && progress(done + 1, size)) {
                ++done;
            }

            surveyed = progress;
            return done;
        }) == 3);
        // clang-format on

        try {
            (void)surveyed(1, 2);
            CHECK(false);
        } catch (const polyglue::RuntimeError& error) {
            CHECK(error.status() == polyglue::Status::StaleHandle);
        }

        // A record keeps its callbacks, so an implementation may call them after the call that passed it.
        const auto releasedBefore = releasedStates.load();
        auto started = std::make_shared<State>();
        CHECK(downloader->start(transfers::Task{"fetch", [started](int64_t done, int64_t total) { return ++started->calls > 0 && done < total; }, std::nullopt}) == 1);
        started.reset();
        CHECK(downloader->resume(1) && releasedStates == releasedBefore);
        const auto planned = downloader->plan(2);
        CHECK(planned.name == "planned" && planned.progress(1, 3) && !planned.progress(2, 3) && planned.later && (*planned.later)(1, 1));

        // An async operation keeps the callbacks its values hold until it completes, and its result holds callbacks the caller owns.
        CHECK(downloader->queue(transfers::Task{"queued", [](int64_t done, int64_t total) { return done < total; }, std::nullopt}).get() == 1 && downloader->resume(3));
        const auto lineup = downloader->lineup(2).get();
        CHECK(lineup.size() == 2 && lineup[0](1, 2) && !lineup[1](1, 2));

        // An async operation completes with a callback the caller owns, and keeps one-shot and optional callbacks until execution ends.
        const auto pacing = downloader->pacing(2).get();
        CHECK(pacing(1, 3) && !pacing(2, 3));
        CHECK(downloader->name([](std::string value) { return "<" + value + ">"; }, "file").get() == "<file>");
        CHECK(downloader->probe(5, [](int64_t done, int64_t total) { return done + 2 <= total; }).get() == 3 && downloader->probe(5, std::nullopt).get() == -1);

        // Lists, optionals and results hold callbacks their reader owns.
        CHECK(downloader->tally({[](int64_t, int64_t) { return true; }, [](int64_t, int64_t) { return false; }, [](int64_t, int64_t) { return true; }}) == 2);
        const auto paces = downloader->paces(2);
        CHECK(paces.size() == 2 && paces[0](1, 2) && !paces[1](1, 2));
        const auto spare = downloader->spare(1);
        CHECK(spare && (*spare)(1, 2) && !downloader->spare(0));
        const auto attempted = downloader->attempt(1);
        CHECK(attempted.isSuccess() && attempted.value()(1, 2) && !downloader->attempt(0).isSuccess());

        // A variant case holds callbacks its reader owns, so an implementation may keep them.
        const auto progress = [](int64_t done, int64_t total) { return done <= total; };
        CHECK(downloader->chart(transfers::Plan{transfers::Plan::Fixed{7}}) == 7 && downloader->chart(transfers::Plan{transfers::Plan::Spare{std::nullopt}}) == 0);
        CHECK(downloader->chart(transfers::Plan{transfers::Plan::Many{{progress, progress}}}) == 2 && downloader->chart(transfers::Plan{transfers::Plan::Spare{progress}}) == 1);
        CHECK(downloader->chart(transfers::Plan{transfers::Plan::Paced{progress}}) == 1 && downloader->rechart(1));
        const auto routed = downloader->route(2);
        const auto* routedPace = std::get_if<transfers::Plan::Paced>(&routed.value);
        CHECK(routedPace != nullptr && routedPace->value(1, 3) && !routedPace->value(2, 3));
        // A map holds callbacks its reader owns.
        CHECK(downloader->board({{"fast", progress}, {"slow", [](int64_t done, int64_t total) { return done > total; }}}) == 1);
        const auto boards = downloader->boards(2);
        CHECK(boards.size() == 2 && boards.at(1)(2, 3) && !boards.at(2)(2, 3));
        const auto later = downloader->chartLater(transfers::Plan{transfers::Plan::Paced{progress}}, 2).get();
        const auto* laterPace = std::get_if<transfers::Plan::Paced>(&later.value);
        CHECK(laterPace != nullptr && laterPace->value(1, 3) && !laterPace->value(2, 3));

        // A callback returns a callback that its caller owns.
        CHECK(downloader->brand([](std::string prefix) { return [prefix](std::string value) { return prefix + value; }; }) == "#a#b");

        try {
            (void)downloader->run(1, nullptr);
            CHECK(false);
        } catch (const polyglue::RuntimeError& error) {
            CHECK(error.status() == polyglue::Status::InvalidArgument);
        }
    }

    // The C++ service runs on any thread, while the C caller's callback admits only its owner thread.
    static void testReverseCallbacksKeepIndependentAffinity() {
        CHECK(transfers_check_c_caller_open() == 0);
        CHECK(transfers_check_c_caller_run() == 0);
        std::thread([] { CHECK(transfers_check_c_caller_run_without_progress() == 0); }).join();
        CHECK(transfers_check_c_caller_close() == 0);
    }
};

}  // namespace transfers::check

using transfers::check::CallbackChecks;
using transfers::check::Downloader;

int main() {
    polyglue::ServiceRegistry::set<transfers::Downloader>(std::make_shared<Downloader>());
    CallbackChecks::testCppCallbacksKeepTheirDeclaredLifetimes(polyglue::ServiceRegistry::get<transfers::Downloader>());
    CallbackChecks::testReverseCallbacksKeepIndependentAffinity();
    polyglue::ServiceRegistry::clear<transfers::Downloader>();
    std::puts("Callbacks passed");
}
