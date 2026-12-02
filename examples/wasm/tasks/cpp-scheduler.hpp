#ifndef TASKS_CPP_SCHEDULER_HPP
#define TASKS_CPP_SCHEDULER_HPP

#include <atomic>
#include <cstdint>
#include <memory>
#include <optional>
#include <tasks.hpp>
#include <polyglue/service-registry.hpp>
#include <string>
#include <utility>
#include <vector>

namespace app::tasks {

// The scheduler completes some operations at once and keeps others until flush. It calls the JavaScript worker asynchronously and the callbacks JavaScript passes.
class CppScheduler final : public Scheduler::Provider {
   public:
    CppScheduler() noexcept {
        ++storedOpened;
    }

    // The schedulers C++ has opened, so a check can prove that shared() opens one scheduler and create() opens a new one each time.
    static int32_t opened() noexcept {
        return storedOpened.load();
    }

    void twice(int64_t value, polyglue::Completion<int64_t> completion) override {
        (void)completion.complete(value * 2);
    }

    void describe(Job job, polyglue::Completion<std::string> completion) override {
        (void)completion.complete(job.name + ":" + std::to_string(job.size));
    }

    void later(int32_t value, polyglue::Completion<int32_t> completion) override {
        storedPending.emplace_back(value, std::move(completion));
    }

    void refuse(polyglue::Completion<void> completion) override {
        (void)completion.fail(polyglue::Status::InvalidState);
    }

    // Completes every pending operation with its value plus one, in the order they started.
    int32_t flush() override {
        auto pending = std::move(storedPending);
        storedPending.clear();

        for (auto& [value, completion] : pending) {
            (void)completion.complete(value + 1);
        }

        return static_cast<int32_t>(pending.size());
    }

    void dispatch(Job job, int32_t code) override {
        const auto worker = polyglue::ServiceRegistry::get<Worker>();
        storedRun.emplace(worker->run(std::move(job)));
        storedCheck.emplace(worker->check(code));
    }

    std::string collect() override {
        if (!storedRun || !storedRun->await_ready()) {
            throw polyglue::RuntimeError(polyglue::Status::NotReady);
        }

        auto run = std::move(*storedRun);
        storedRun.reset();
        return run.get();
    }

    // The status the JavaScript worker's check failed with, or zero when it succeeded.
    int32_t failure() override {
        if (!storedCheck || !storedCheck->await_ready()) {
            throw polyglue::RuntimeError(polyglue::Status::NotReady);
        }

        auto check = std::move(*storedCheck);
        storedCheck.reset();

        try {
            check.get();
            return 0;
        } catch (const polyglue::RuntimeError& error) {
            return static_cast<int32_t>(polyglue::StatusCode::code(error.status()));
        }
    }

    // Reports each step until the callback answers false and returns how many steps it accepted.
    int32_t count(int32_t steps, Progress progress) override {
        int32_t done = 0;

        while (done < steps && progress(done + 1, steps)) {
            ++done;
        }

        return done;
    }

    void keep(Progress progress) override {
        storedProgress = std::move(progress);
    }

    bool fire(int32_t done) override {
        if (!storedProgress) {
            throw polyglue::RuntimeError(polyglue::Status::InvalidState);
        }

        return storedProgress(done, 100);
    }

    std::string once(Label label, std::string text) override {
        return label(std::move(text));
    }

    // Passes the JavaScript listener a scoped callback that counts its calls and a retained one that adds a hundred per call.
    int32_t drive(std::shared_ptr<Listener> listener) override {
        auto calls = std::make_shared<int32_t>(0);
        const Progress scoped = [calls](int32_t done, int32_t total) {
            *calls += 1;
            return done < total;
        };
        const auto steps = listener->watch(scoped);
        listener->hold([calls](int32_t done, int32_t) {
            *calls += 100;
            return done > 0;
        });
        return steps * 1000 + *calls;
    }

   private:
    std::vector<std::pair<int32_t, polyglue::Completion<int32_t>>> storedPending;
    std::optional<polyglue::Future<std::string>> storedRun;
    std::optional<polyglue::Future<void>> storedCheck;
    Progress storedProgress;
    static inline std::atomic<int32_t> storedOpened{0};
};

}  // namespace app::tasks

#endif
