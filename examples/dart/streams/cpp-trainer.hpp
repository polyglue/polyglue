#pragma once

#include <cstdint>
#include <kennel/Kennel.hpp>
#include <kennel/Pacer.hpp>
#include <kennel/Trainer.hpp>
#include <kennel/Walker.hpp>
#include <memory>
#include <polyglue/runtime-error.hpp>
#include <polyglue/service-registry.hpp>
#include <string>
#include <string_view>
#include <thread>
#include <utility>
#include <vector>

#include "cpp-tag.hpp"

namespace kennel {

// Takes each stream from the Dart walker during the call and reads it on its own worker thread, because a blocking read on the isolate would stop the Dart producer.
class CppTrainer final : public Trainer {
   public:
    using Drills = decltype(std::declval<Walker&>().steps(0));
    using Badges = decltype(std::declval<Kennel&>().tags(0));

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

    // A Dart stream that fails ends the native stream with the status of its PolyGlueError, or -1 when its message did not reach C++.
    void failure(std::shared_ptr<Walker> walker, polyglue::Completion<int32_t> completion) override {
        workers.emplace_back([items = walker->failing(), completion = std::move(completion)]() mutable {
            auto subscription = items.subscribe();

            try {
                while (subscription.next()) {
                }
            } catch (const polyglue::RuntimeError& error) {
                const auto explained = std::string_view(error.what()) == "The walker tripped" && error.details().phase() == "provider";
                (void)completion.complete(explained ? static_cast<int32_t>(error.status()) : -1);
                return;
            }

            (void)completion.complete(0);
        });
    }

    // Returns the message of the failure that ends a stream whose item Dart cannot pass on.
    void refusal(std::shared_ptr<Walker> walker, polyglue::Completion<std::string> completion) override {
        workers.emplace_back([items = walker->oversized(), completion = std::move(completion)]() mutable {
            auto subscription = items.subscribe();

            try {
                (void)subscription.next();
            } catch (const polyglue::RuntimeError& error) {
                (void)completion.complete(std::string(error.what()));
                return;
            }

            (void)completion.complete(std::string("The item arrived"));
        });
    }

    // Completes at once with a stream that a worker thread fills, so Dart listens to a stream an async operation returns.
    void drills(int32_t count, polyglue::Completion<Drills> completion) override {
        auto [producer, source] = Drills::create(2);

        workers.emplace_back([count, producer = std::move(producer)]() mutable {
            for (int64_t drill = 1; drill <= count; ++drill) {
                if (producer.send(drill) != polyglue::Status::Ok) {
                    return;
                }
            }

            (void)producer.end();
        });

        (void)completion.complete(std::move(source));
    }

    // Each badge is a reference to a new C++ tag, which Dart keeps after the item is read.
    void badges(int32_t count, polyglue::Completion<Badges> completion) override {
        auto [producer, source] = Badges::create(2);

        workers.emplace_back([count, producer = std::move(producer)]() mutable {
            for (int32_t index = 0; index < count; ++index) {
                if (producer.send(std::make_shared<CppTag>("badge " + std::to_string(index))) != polyglue::Status::Ok) {
                    return;
                }
            }

            (void)producer.end();
        });

        (void)completion.complete(std::move(source));
    }

    // Starts the async operation of the Dart pacer in the service slot and reads the stream it returns on a worker thread, because the isolate runs the pacer after this call returns.
    void paced(polyglue::Completion<int64_t> completion) override {
        workers.emplace_back([laps = polyglue::ServiceRegistry::get<Pacer>()->laps(4), completion = std::move(completion)]() mutable {
            auto subscription = laps.get().subscribe();
            int64_t total = 0;

            while (const auto lap = subscription.next()) {
                total = total * 10 + *lap;
            }

            (void)completion.complete(total);
        });
    }

    // The tags are C++ objects that Dart streams back, so a worker thread may call them.
    void tagged(std::shared_ptr<Walker> walker, polyglue::Completion<std::string> completion) override {
        workers.emplace_back([tags = walker->tags(), completion = std::move(completion)]() mutable {
            auto subscription = tags.subscribe();
            std::string names;

            while (const auto tag = subscription.next()) {
                names += (names.empty() ? "" : ",") + (*tag)->name();
            }

            (void)completion.complete(names);
        });
    }

    // Each buffer Dart streams is shared, so C++ reads its size and first byte without a copy from Dart.
    void photographed(std::shared_ptr<Walker> walker, polyglue::Completion<int64_t> completion) override {
        workers.emplace_back([photos = walker->photos(), completion = std::move(completion)]() mutable {
            auto subscription = photos.subscribe();
            int64_t total = 0;

            while (const auto photo = subscription.next()) {
                const auto bytes = photo->bytes();
                total = total * 10 + static_cast<int64_t>(photo->size());
                total = total * 10 + (bytes.empty() ? 0 : bytes.front());
            }

            (void)completion.complete(total);
        });
    }

    // Names the labels and bytes of the frames a Dart stream sends, read on a worker thread.
    void framed(std::shared_ptr<Walker> walker, polyglue::Completion<std::string> completion) override {
        workers.emplace_back([frames = walker->frames(), completion = std::move(completion)]() mutable {
            auto subscription = frames.subscribe();
            std::string framed;

            while (const auto frame = subscription.next()) {
                framed += "[" + frame->label + ":";

                for (const auto byte : frame->photo.bytes()) {
                    framed += std::to_string(byte);
                }

                framed += "]";
            }

            (void)completion.complete(framed);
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
