#ifndef POLYGLUE_EXAMPLE_CPP_COUNTER_HPP
#define POLYGLUE_EXAMPLE_CPP_COUNTER_HPP

#include <algorithm>
#include <cstdint>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <thread>
#include <utility>
#include <vector>

#include "callbacks.hpp"

namespace app::callbacks::example {

// Counts on its own worker threads, so the Swift closure of a count is called after the call that started it returned.
class CppCounter final : public app::callbacks::Counter::Provider {
   public:
    using Members = decltype(std::declval<app::callbacks::Counter&>().members(std::declval<app::callbacks::Crowd>()));
    using Crowds = decltype(std::declval<app::callbacks::Counter&>().crowds(std::declval<app::callbacks::Crowd>()));

    CppCounter() = default;
    CppCounter(const CppCounter&) = delete;
    CppCounter& operator=(const CppCounter&) = delete;

    ~CppCounter() override {
        for (auto& worker : workers) {
            worker.join();
        }
    }

    void count(int64_t steps, app::callbacks::Progress progress, polyglue::Completion<int64_t> completion) override {
        workers.emplace_back([steps, progress = std::move(progress), completion = std::move(completion)]() mutable {
            int64_t done = 0;

            while (done < steps && progress(done + 1, steps)) {
                ++done;
            }

            (void)completion.complete(done);
        });
    }

    void noticeLater(polyglue::WeakRef<app::callbacks::Receipt> receipt, polyglue::Completion<polyglue::WeakRef<app::callbacks::Receipt>> completion) override {
        (void)completion.complete(std::move(receipt));
    }

    void regroupLater(polyglue::WeakRef<app::callbacks::Receipt> lead, app::callbacks::Crowd crowd, polyglue::Completion<app::callbacks::Crowd> completion) override {
        std::reverse(crowd.members.begin(), crowd.members.end());
        crowd.lead = polyglue::Result<polyglue::WeakRef<app::callbacks::Receipt>, std::string>::success(std::move(lead));
        (void)completion.complete(std::move(crowd));
    }

    // Starts the async operation of the Swift uploader here, and a worker thread waits for its answer, so the caller's task stays free.
    void relayLater(std::shared_ptr<app::callbacks::Uploader> uploader, polyglue::WeakRef<app::callbacks::Receipt> lead, app::callbacks::Crowd crowd, polyglue::Completion<app::callbacks::Crowd> completion) override {
        auto regrouped = uploader->regroupLater(std::move(lead), std::move(crowd));

        workers.emplace_back([regrouped = std::move(regrouped), completion = std::move(completion)]() mutable {
            (void)completion.complete(regrouped.get());
        });
    }

    // A worker thread sends each member and waits while the reader has no room, so the stream works whichever side reads it.
    Members members(app::callbacks::Crowd crowd) override {
        auto [producer, source] = Members::create(2);

        workers.emplace_back([members = std::move(crowd.members), producer = std::move(producer)]() mutable {
            for (const auto& member : members) {
                if (producer.send(member) != polyglue::Status::Ok) {
                    return;
                }
            }

            (void)producer.end();
        });

        return std::move(source);
    }

    Crowds crowds(app::callbacks::Crowd crowd) override {
        auto [producer, source] = Crowds::create(2);

        workers.emplace_back([crowd = std::move(crowd), producer = std::move(producer)]() mutable {
            for (std::int32_t index = 0; index < 2; ++index) {
                if (producer.send(crowd) != polyglue::Status::Ok) {
                    return;
                }
            }

            (void)producer.end();
        });

        return std::move(source);
    }

    Members relayMembers(std::shared_ptr<app::callbacks::Uploader> uploader, app::callbacks::Crowd crowd) override {
        return uploader->members(std::move(crowd));
    }

    Crowds relayCrowds(std::shared_ptr<app::callbacks::Uploader> uploader, app::callbacks::Crowd crowd) override {
        return uploader->crowds(std::move(crowd));
    }

    void pacing(int64_t step, polyglue::Completion<app::callbacks::Progress> completion) override {
        (void)completion.complete(app::callbacks::Progress([step](int64_t done, int64_t total) { return done + step <= total; }));
    }

    // The label works once until the operation completes, so a second call from the worker reports InvalidState.
    void name(app::callbacks::Label label, std::string text, polyglue::Completion<std::string> completion) override {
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

    void probe(int64_t steps, std::optional<app::callbacks::Progress> progress, polyglue::Completion<int64_t> completion) override {
        if (!progress) {
            (void)completion.complete(int64_t{-1});
            return;
        }

        count(steps, std::move(*progress), std::move(completion));
    }

    void stack(app::callbacks::Parcel parcel, polyglue::Completion<std::string> completion) override {
        auto named = parcel.label("a");
        const std::scoped_lock lock(storedMutex);
        storedParcel = std::move(parcel);
        (void)completion.complete(std::move(named));
    }

    std::string restack(std::string text) override {
        const std::scoped_lock lock(storedMutex);
        return storedParcel ? storedParcel->label(text) : "";
    }

   private:
    std::mutex storedMutex;
    std::optional<app::callbacks::Parcel> storedParcel;
    std::vector<std::thread> workers;
};

}  // namespace app::callbacks::example

#endif
