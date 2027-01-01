#include <atomic>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <mutex>
#include <polyglue/service-registry.hpp>
#include <stdexcept>
#include <string>
#include <thread>
#include <transfers/Approve.hpp>
#include <transfers/Progress.hpp>
#include <transfers/Receipt.hpp>
#include <transfers/Review.hpp>
#include <transfers/Reviewer.hpp>
#include <utility>
#include <vector>

#include "review-c.h"
#include "reviewer-cpp.hpp"

#define CHECK(condition)                                                                 \
    do {                                                                                 \
        if (!(condition)) {                                                              \
            std::fprintf(stderr, "Check failed at line %d: %s\n", __LINE__, #condition); \
            std::abort();                                                                \
        }                                                                                \
    } while (0)

namespace transfers::check {

// Approves the steps up to a limit on a thread of its own, some time after the callback returned.
class SlowApproval {
   public:
    explicit SlowApproval(int64_t limit) : storedLimit(limit) {}
    SlowApproval(const SlowApproval&) = delete;
    SlowApproval& operator=(const SlowApproval&) = delete;

    ~SlowApproval() {
        for (auto& worker : workers) {
            worker.join();
        }
    }

    void approve(int64_t done, polyglue::Completion<bool> completion) {
        CHECK(!busy.exchange(true));
        const std::lock_guard lock(storedMutex);
        // clang-format off
        workers.emplace_back([this, done, completion = std::move(completion)] {
            std::this_thread::sleep_for(std::chrono::milliseconds(2));
            asked.push_back(done);
            busy = false;
            (void)completion.complete(done <= storedLimit);
        });
        // clang-format on
    }

    std::vector<int64_t> asked;

   private:
    const int64_t storedLimit;
    std::atomic<bool> busy = false;
    std::mutex storedMutex;
    std::vector<std::thread> workers;
};

class ReviewChecks {
   public:
    // The reviewer asks about a step only after the answer to the one before it, so no answer is lost or overtaken.
    static void testStepsWaitForTheirAnswers(const std::shared_ptr<transfers::Reviewer>& reviewer) {
        SlowApproval approval(3);
        const auto approve = [&approval](int64_t done, int64_t, polyglue::Completion<bool> completion) { approval.approve(done, std::move(completion)); };
        CHECK(reviewer->upload(9, approve).get() == 3);
        CHECK((approval.asked == std::vector<int64_t>{1, 2, 3, 4}));
    }

    static void testCallbacksKeepTheirDeclaredLifetimes(const std::shared_ptr<transfers::Reviewer>& reviewer) {
        // A callback of a synchronous call starts inside it, answers after it and cannot start again.
        SlowApproval approval(3);
        const auto approve = [&approval](int64_t done, int64_t, polyglue::Completion<bool> completion) { approval.approve(done, std::move(completion)); };
        reviewer->begin(3, approve);
        CHECK(reviewer->outcome().get());
        CHECK(reviewer->late() == static_cast<int32_t>(polyglue::Status::StaleHandle));

        // A retained callback answers until the reviewer drops it.
        auto kept = std::make_shared<int>(5);
        const std::weak_ptr<int> watched = kept;
        reviewer->keep([kept](int64_t done, int64_t, polyglue::Completion<bool> completion) { (void)completion.complete(done == *kept); });
        kept.reset();
        CHECK(reviewer->ask(5).get() && !reviewer->ask(6).get());
        CHECK(!watched.expired());
        reviewer->forget();

        // The worker of the last answer holds its own copy of the callback until it ends.
        for (int patience = 10000; patience > 0 && !watched.expired(); --patience) {
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }

        CHECK(watched.expired());

        // A callback answers with text.
        const auto caption = [](std::string text, polyglue::Completion<std::string> completion) { (void)completion.complete("<" + text + ">"); };
        CHECK(reviewer->caption(caption, "sea").get() == "<sea>");
    }

    static void testValuesHoldAndReturnCallbacks(const std::shared_ptr<transfers::Reviewer>& reviewer) {
        int finished = 0;
        const auto finish = [&finished](polyglue::Completion<void> completion) {
            ++finished;
            (void)completion.complete();
        };
        CHECK(reviewer->notify(finish).get() && finished == 1 && !reviewer->notify(std::nullopt).get());

        const auto always = [](int64_t, int64_t, polyglue::Completion<bool> completion) { (void)completion.complete(true); };
        const auto never = [](int64_t, int64_t, polyglue::Completion<bool> completion) { (void)completion.complete(false); };
        CHECK(reviewer->review(transfers::Review{"first", always, finish}).get() && finished == 2);
        CHECK(!reviewer->review(transfers::Review{"second", never, std::nullopt}).get());
        CHECK(reviewer->poll({always, never, always}).get() == 2);

        // The caller owns a returned callback, may copy it and may pass it on.
        const auto approver = reviewer->approver(2);
        const auto copied = approver;
        CHECK(approver(2, 9).get() && !copied(3, 9).get());
        CHECK(reviewer->upload(9, approver).get() == 2);
        const auto approvers = reviewer->approvers(2).get();
        CHECK(approvers.size() == 2 && !approvers[0](2, 2).get() && approvers[1](2, 2).get());

        // The callback receives a reference and a callback it may use until it completes, and answers with a reference.
        // clang-format off
        CHECK(reviewer->settle(4, [](std::shared_ptr<transfers::Receipt> receipt, transfers::Progress progress, polyglue::Completion<std::shared_ptr<transfers::Receipt>> completion) {
            CHECK(progress(1, 2) && !progress(2, 2));
            (void)completion.complete(std::shared_ptr<transfers::Receipt>(std::make_shared<Receipt>(receipt->total() * 2)));
        }).get() == 8);
        // clang-format on

        // A function of this program answers its own program the same way.
        const transfers::Approve local = always;
        CHECK(local && !transfers::Approve() && local(1, 1).get());
        CHECK(!transfers::Approve(transfers::Approve::Function()));
    }

    static void testFailuresAndCancellationReachTheCaller(const std::shared_ptr<transfers::Reviewer>& reviewer) {
        const auto failing = [](int64_t, int64_t, polyglue::Completion<bool> completion) { (void)completion.fail(polyglue::Status::ProviderFailed, "The review desk is closed"); };
        const auto silent = [](int64_t, int64_t, polyglue::Completion<bool>) {};
        const auto throwing = [](int64_t, int64_t, polyglue::Completion<bool>) { throw std::runtime_error("broken"); };

        try {
            (void)reviewer->upload(1, failing).get();
            CHECK(false);
        } catch (const polyglue::RuntimeError& error) {
            CHECK(error.status() == polyglue::Status::ProviderFailed && std::string(error.what()).find("The review desk is closed") != std::string::npos);
        }

        // A dropped completion fails the call, and so does one an exception destroys inside the callback or on its way out.
        const auto handled = [](int64_t, int64_t, polyglue::Completion<bool> completion) {
            try {
                const auto dropped = std::move(completion);
                throw std::runtime_error("handled");
            } catch (const std::runtime_error&) {
            }
        };

        for (const transfers::Approve& unanswered : {transfers::Approve(silent), transfers::Approve(handled)}) {
            try {
                (void)unanswered(1, 1).get();
                CHECK(false);
            } catch (const polyglue::RuntimeError& error) {
                CHECK(error.status() == polyglue::Status::ProviderFailed);
            }
        }

        const auto moving = [](int64_t, int64_t, polyglue::Completion<bool> completion) {
            const auto owned = std::move(completion);
            throw std::runtime_error("broken");
        };

        for (const transfers::Approve& broken : {transfers::Approve(throwing), transfers::Approve(moving)}) {
            try {
                (void)broken(1, 1).get();
                CHECK(false);
            } catch (const polyglue::RuntimeError& error) {
                CHECK(error.status() == polyglue::Status::ProviderFailed && error.details().message() == "broken");
            }
        }

        // The callback sees that its caller no longer waits.
        std::unique_ptr<polyglue::Completion<bool>> held;
        std::atomic<bool> stopped = false;
        // clang-format off
        CHECK(reviewer->withdraw([&](int64_t, int64_t, polyglue::Completion<bool> completion) {
            held = std::make_unique<polyglue::Completion<bool>>(std::move(completion));
            (void)held->onCancel([&stopped]() noexcept { stopped = true; });
        }).get());
        // clang-format on
        CHECK(stopped);
        held.reset();
    }
};

}  // namespace transfers::check

using transfers::check::ReviewChecks;

int main() {
    polyglue::ServiceRegistry::set<transfers::Reviewer>(std::make_shared<transfers::check::Reviewer>());
    const auto reviewer = polyglue::ServiceRegistry::get<transfers::Reviewer>();
    ReviewChecks::testStepsWaitForTheirAnswers(reviewer);
    ReviewChecks::testCallbacksKeepTheirDeclaredLifetimes(reviewer);
    ReviewChecks::testValuesHoldAndReturnCallbacks(reviewer);
    ReviewChecks::testFailuresAndCancellationReachTheCaller(reviewer);
    CHECK(transfers_review_c_caller() == 0);
    polyglue::ServiceRegistry::clear<transfers::Reviewer>();
    std::puts("Async callbacks passed");
}
