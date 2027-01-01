#ifndef TRANSFERS_REVIEWER_CPP_HPP
#define TRANSFERS_REVIEWER_CPP_HPP

#include <cstdint>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <thread>
#include <transfers/Approve.hpp>
#include <transfers/Caption.hpp>
#include <transfers/Finished.hpp>
#include <transfers/Receipt.hpp>
#include <transfers/Review.hpp>
#include <transfers/Reviewer.hpp>
#include <transfers/Settle.hpp>
#include <utility>
#include <vector>

#include "receipt-cpp.hpp"

namespace transfers::check {

// Awaits the callbacks it receives on a worker thread, which each operation starts and the destructor joins.
class Reviewer final : public transfers::Reviewer {
   public:
    Reviewer() = default;
    Reviewer(const Reviewer&) = delete;
    Reviewer& operator=(const Reviewer&) = delete;

    ~Reviewer() override {
        for (auto& worker : workers) {
            worker.join();
        }
    }

    void upload(int64_t size, transfers::Approve approve, polyglue::Completion<int64_t> completion) override {
        // clang-format off
        work(std::move(completion), [size, approve = std::move(approve)] {
            int64_t done = 0;

            while (done < size && approve(done + 1, size).get()) {
                ++done;
            }

            return done;
        });
        // clang-format on
    }

    void begin(int64_t done, transfers::Approve approve) override {
        storedAnswer.emplace(approve(done, done));
        storedEnded = std::move(approve);
    }

    void outcome(polyglue::Completion<bool> completion) override {
        // clang-format off
        work(std::move(completion), [answer = std::make_shared<polyglue::Future<bool>>(std::move(storedAnswer.value()))] { return answer->get(); });
        // clang-format on
    }

    int32_t late() override { return status([this] { (void)storedEnded(1, 1); }); }

    void keep(transfers::Approve approve) override { storedKept = std::move(approve); }

    void ask(int64_t done, polyglue::Completion<bool> completion) override {
        // clang-format off
        work(std::move(completion), [done, approve = storedKept] { return approve(done, done).get(); });
        // clang-format on
    }

    void forget() override {
        storedKept = nullptr;
        storedEnded = nullptr;
    }

    void caption(transfers::Caption caption, std::string text, polyglue::Completion<std::string> completion) override {
        // clang-format off
        work(std::move(completion), [caption = std::move(caption), text = std::move(text)] { return caption(text).get(); });
        // clang-format on
    }

    void notify(std::optional<transfers::Finished> finished, polyglue::Completion<bool> completion) override {
        // clang-format off
        work(std::move(completion), [finished = std::move(finished)] {
            if (finished) {
                (*finished)().get();
            }

            return finished.has_value();
        });
        // clang-format on
    }

    transfers::Approve approver(int64_t limit) override {
        return [limit](int64_t done, int64_t, polyglue::Completion<bool> completion) { (void)completion.complete(done <= limit); };
    }

    void approvers(int64_t count, polyglue::Completion<std::vector<transfers::Approve>> completion) override {
        std::vector<transfers::Approve> approvers;

        for (int64_t limit = 1; limit <= count; ++limit) {
            approvers.push_back(approver(limit));
        }

        (void)completion.complete(std::move(approvers));
    }

    void review(transfers::Review review, polyglue::Completion<bool> completion) override {
        // clang-format off
        work(std::move(completion), [review = std::move(review)] {
            const auto approved = review.approve(1, 1).get();

            if (review.finished) {
                (*review.finished)().get();
            }

            return approved;
        });
        // clang-format on
    }

    // Starts every callback before it waits for the first answer.
    void poll(std::vector<transfers::Approve> approve, polyglue::Completion<int64_t> completion) override {
        // clang-format off
        work(std::move(completion), [approve = std::move(approve)] {
            std::vector<polyglue::Future<bool>> answers;
            int64_t approved = 0;

            for (const auto& item : approve) {
                answers.push_back(item(1, 1));
            }

            for (auto& answer : answers) {
                approved += answer.get() ? 1 : 0;
            }

            return approved;
        });
        // clang-format on
    }

    void settle(int64_t total, transfers::Settle settle, polyglue::Completion<int64_t> completion) override {
        // clang-format off
        work(std::move(completion), [total, settle = std::move(settle)] {
            return settle(std::make_shared<Receipt>(total), [](int64_t done, int64_t size) { return done < size; }).get()->total();
        });
        // clang-format on
    }

    void withdraw(transfers::Approve approve, polyglue::Completion<bool> completion) override {
        // clang-format off
        work(std::move(completion), [approve = std::move(approve)] {
            auto answer = approve(1, 1);
            (void)answer.cancel();
            return status([&answer] { (void)answer.get(); }) == static_cast<int32_t>(polyglue::Status::Cancelled);
        });
        // clang-format on
    }

   private:
    // Runs the work on a thread and completes with its value, or fails with the failure of the callback it awaited.
    template <typename T, typename Work>
    void work(polyglue::Completion<T> completion, Work task) {
        const std::lock_guard lock(storedMutex);
        // clang-format off
        workers.emplace_back([task = std::move(task), completion = std::move(completion)]() mutable {
            try {
                (void)completion.complete(task());
            } catch (const polyglue::RuntimeError& error) {
                (void)completion.fail(error.status(), error.what());
            }
        });
        // clang-format on
    }

    template <typename Call>
    static int32_t status(Call call) {
        try {
            call();
            return static_cast<int32_t>(polyglue::Status::Ok);
        } catch (const polyglue::RuntimeError& error) {
            return static_cast<int32_t>(error.status());
        }
    }

    std::mutex storedMutex;
    std::vector<std::thread> workers;
    std::optional<polyglue::Future<bool>> storedAnswer;
    transfers::Approve storedEnded;
    transfers::Approve storedKept;
};

}  // namespace transfers::check

#endif
