#ifndef SUBSCRIPTIONS_CPP_LEVEL_METER_HPP
#define SUBSCRIPTIONS_CPP_LEVEL_METER_HPP

#include <cstddef>
#include <cstdint>
#include <memory>
#include <mutex>
#include <optional>
#include <polyglue/status.hpp>
#include <polyglue/task.hpp>
#include <string>
#include <subscriptions/LevelAuditor.hpp>
#include <subscriptions/LevelCheck.hpp>
#include <subscriptions/LevelExchange.hpp>
#include <subscriptions/LevelMeter.hpp>
#include <subscriptions/LevelNote.hpp>
#include <subscriptions/LevelRule.hpp>
#include <subscriptions/LevelUnit.hpp>
#include <utility>
#include <vector>

namespace app::subscriptions {

// Awaits the functions of every language in tasks, so a check that takes long holds no thread, and a caller that cancels also cancels the check it waits for.
class CppLevelMeter final : public LevelMeter {
   public:
    void measure(int32_t levels, LevelCheck check, polyglue::Completion<int32_t> completion) override { count(levels, std::move(check)).start(std::move(completion)); }

    void begin(int32_t level, LevelCheck check) override {
        // The replaced answer is released outside the lock, because releasing it can run code of the app.
        auto answer = std::make_shared<polyglue::Future<bool>>(check(level));

        {
            const std::lock_guard lock(storedMutex);
            std::swap(storedAnswer, answer);
        }
    }

    void outcome(polyglue::Completion<bool> completion) override {
        std::shared_ptr<polyglue::Future<bool>> answer;

        {
            const std::lock_guard lock(storedMutex);
            answer = std::exchange(storedAnswer, nullptr);
        }

        if (!answer) {
            (void)completion.fail(polyglue::Status::InvalidState, "No check began");
            return;
        }

        wait(std::move(*answer)).start(std::move(completion));
    }

    void keep(std::optional<LevelCheck> check) override {
        // The dropped check is released outside the lock, because releasing it can run code of the app.
        LevelCheck dropped;

        {
            const std::lock_guard lock(storedMutex);
            dropped = std::exchange(storedCheck, check.value_or(nullptr));
        }
    }

    void recheck(int32_t level, polyglue::Completion<bool> completion) override {
        LevelCheck check;

        {
            const std::lock_guard lock(storedMutex);
            check = storedCheck;
        }

        if (!check) {
            (void)completion.complete(false);
            return;
        }

        wait(check(level)).start(std::move(completion));
    }

    void annotate(int32_t level, LevelNote note, polyglue::Completion<std::string> completion) override { wait(note(level, std::string(LevelUnit::PERCENT))).start(std::move(completion)); }

    LevelCheck limit(int32_t level) override {
        return [level](int32_t asked, polyglue::Completion<bool> completion) { (void)completion.complete(asked <= level); };
    }

    void apply(LevelRule rule, polyglue::Completion<bool> completion) override { follow(std::move(rule)).start(std::move(completion)); }

    void tally(std::vector<LevelCheck> checks, polyglue::Completion<int32_t> completion) override { ask(std::move(checks)).start(std::move(completion)); }

    void inspect(std::shared_ptr<LevelAuditor> auditor, int32_t limit, polyglue::Completion<bool> completion) override { wait(auditor->audit(this->limit(limit))).start(std::move(completion)); }

    void exchange(LevelExchange exchange, polyglue::Completion<bool> completion) override { trade(std::move(exchange), limit(1)).start(std::move(completion)); }

   private:
    // Answers what a check finds about the first level.
    class FirstLevelAuditor final : public LevelAuditor {
       public:
        void audit(LevelCheck check, polyglue::Completion<bool> completion) override { wait(check(1)).start(std::move(completion)); }
    };

    template <typename T>
    static polyglue::Task<T> wait(polyglue::Future<T> answer) {
        co_return co_await answer;
    }

    static polyglue::Task<bool> trade(LevelExchange exchange, LevelCheck limit) {
        const auto check = co_await exchange(std::make_shared<FirstLevelAuditor>(), std::move(limit));
        co_return co_await check(2);
    }

    static polyglue::Task<int32_t> count(int32_t levels, LevelCheck check) {
        int32_t safe = 0;

        for (int32_t level = 1; level <= levels; ++level) {
            const auto found = co_await check(level);
            safe += found ? 1 : 0;
        }

        co_return safe;
    }

    static polyglue::Task<bool> follow(LevelRule rule) {
        const auto found = co_await rule.check(1);

        if (found || !rule.backup) {
            co_return found;
        }

        co_return co_await (*rule.backup)(1);
    }

    // Starts every check before it waits for the first answer.
    static polyglue::Task<int32_t> ask(std::vector<LevelCheck> checks) {
        std::vector<polyglue::Future<bool>> answers;
        int32_t safe = 0;

        for (const auto& check : checks) {
            answers.push_back(check(1));
        }

        for (auto& answer : answers) {
            const auto found = co_await answer;
            safe += found ? 1 : 0;
        }

        co_return safe;
    }

    std::mutex storedMutex;
    std::shared_ptr<polyglue::Future<bool>> storedAnswer;
    LevelCheck storedCheck;
};

}  // namespace app::subscriptions

#endif
