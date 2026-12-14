#pragma once

#include <cstdint>
#include <memory>
#include <polyglue/runtime-error.hpp>
#include <string>
#include <thread>
#include <utility>
#include <vector>

#include "kennel.hpp"

namespace kennel {

// Takes each stream from the Dart walker during the call and reads it on its own worker thread, because a blocking read on the isolate would stop the Dart producer.
class CppTrainer final : public Trainer::Provider {
   public:
    CppTrainer() = default;
    CppTrainer(const CppTrainer&) = delete;
    CppTrainer& operator=(const CppTrainer&) = delete;

    ~CppTrainer() override {
        for (auto& worker : workers) {
            worker.join();
        }
    }

    void follow(std::shared_ptr<Walker> walker, polyglue::Completion<int64_t> completion) override {
        workers.emplace_back([steps = walker->steps(4), completion = std::move(completion)]() mutable {
            auto subscription = steps.subscribe();
            int64_t total = 0;

            while (const auto step = subscription.next()) {
                total = total * 10 + *step;
            }

            (void)completion.complete(total);
        });
    }

    void route(std::shared_ptr<Walker> walker, polyglue::Completion<std::string> completion) override {
        workers.emplace_back([routes = walker->routes(), completion = std::move(completion)]() mutable {
            auto subscription = routes.subscribe();
            std::string route;

            while (const auto walk = subscription.next()) {
                route += (route.empty() ? "" : ",") + walk->dog + ":" + std::to_string(walk->minutes);

                for (const auto& tag : walk->tags) {
                    route += "+" + tag;
                }
            }

            (void)completion.complete(route);
        });
    }

    // A Dart stream that fails ends the native stream with the status of its PolyGlueError.
    void failure(std::shared_ptr<Walker> walker, polyglue::Completion<int32_t> completion) override {
        workers.emplace_back([items = walker->failing(), completion = std::move(completion)]() mutable {
            auto subscription = items.subscribe();

            try {
                while (subscription.next()) {
                }
            } catch (const polyglue::RuntimeError& error) {
                (void)completion.complete(static_cast<int32_t>(error.status()));
                return;
            }

            (void)completion.complete(0);
        });
    }

    // Reads three items of an endless Dart stream and cancels, so Dart cancels its own subscription.
    void stopEarly(std::shared_ptr<Walker> walker, polyglue::Completion<int64_t> completion) override {
        workers.emplace_back([items = walker->endless(), completion = std::move(completion)]() mutable {
            auto subscription = items.subscribe();
            int64_t total = 0;

            for (int index = 0; index < 3; ++index) {
                total += subscription.next().value_or(0);
            }

            subscription.cancel();
            (void)completion.complete(total);
        });
    }

   private:
    std::vector<std::thread> workers;
};

}  // namespace kennel
