#ifndef APP_LEDGER_CPP_TICKER_HPP
#define APP_LEDGER_CPP_TICKER_HPP

#include <algorithm>
#include <atomic>
#include <cstdint>
#include <ledger.hpp>
#include <memory>
#include <mutex>
#include <optional>
#include <polyglue/data-ref.hpp>
#include <string>
#include <thread>
#include <utility>
#include <vector>

#include "cpp-accounts.hpp"

namespace app::ledger {

// Streams payments from worker threads that wait for demand, so C# receives each payment only after it asked for it.
class CppTicker final : public Ticker::Provider {
   public:
    using Payments = decltype(std::declval<Ticker::Provider&>().payments(0));
    using Payees = decltype(std::declval<Ticker::Provider&>().payees());
    using Halted = decltype(std::declval<Ticker::Provider&>().halted());
    using Accounts = decltype(std::declval<Ticker::Provider&>().accounts());
    using Scans = decltype(std::declval<Ticker::Provider&>().scans());
    using Prints = decltype(std::declval<Ticker::Provider&>().prints());
    using Members = decltype(std::declval<Ticker::Provider&>().members(std::declval<Crowd>()));
    using Crowds = decltype(std::declval<Ticker::Provider&>().crowds(std::declval<Crowd>()));

    CppTicker() = default;
    CppTicker(const CppTicker&) = delete;
    CppTicker& operator=(const CppTicker&) = delete;

    ~CppTicker() override {
        for (auto& worker : storedWorkers) {
            worker.join();
        }
    }

    static std::int32_t running() noexcept {
        return storedRunning.load();
    }

    Payments payments(std::int32_t count) override {
        auto [producer, source] = Payments::create(2);
        ++storedRunning;
        // clang-format off
        start([count, producer = std::move(producer)]() mutable {
            for (std::int32_t index = 0; index < count; ++index) {
                // A loop that stops early cancels its subscription, so the next send fails and the worker stops.
                if (producer.send(Amount{index * 100, "BRL"}) != polyglue::Status::Ok) {
                    --storedRunning;
                    return;
                }
            }

            (void)producer.end();
            --storedRunning;
        });
        // clang-format on
        return std::move(source);
    }

    Payees payees() override {
        auto [producer, source] = Payees::create(4);
        // clang-format off
        start([producer = std::move(producer)]() mutable {
            for (const auto* name : {"market", "", "caf\xc3\xa9"}) {
                (void)producer.send(std::string(name));
            }

            (void)producer.end();
        });
        // clang-format on
        return std::move(source);
    }

    // Streams two loans, which C# keeps after their events end.
    Accounts accounts() override {
        auto [producer, source] = Accounts::create(2);
        // clang-format off
        start([producer = std::move(producer)]() mutable {
            (void)producer.send(std::make_shared<CppLoan>());
            (void)producer.send(std::make_shared<CppLoan>());
            (void)producer.end();
        });
        // clang-format on
        return std::move(source);
    }

    // Streams attachments whose images the worker releases after sending them.
    Prints prints() override {
        auto [producer, source] = Prints::create(2);
        // clang-format off
        start([producer = std::move(producer)]() mutable {
            (void)producer.send(Attachment{"print 0", polyglue::DataRef::copy(std::vector<std::uint8_t>{0, 9})});
            (void)producer.send(Attachment{"print 1", polyglue::DataRef::copy(std::vector<std::uint8_t>{1, 9})});
            (void)producer.end();
        });
        // clang-format on
        return std::move(source);
    }

    // Streams shared scans that C# keeps after their events end.
    Scans scans() override {
        auto [producer, source] = Scans::create(2);
        // clang-format off
        start([producer = std::move(producer)]() mutable {
            (void)producer.send(polyglue::DataRef::copy(std::vector<std::uint8_t>{1}));
            (void)producer.send(polyglue::DataRef::copy(std::vector<std::uint8_t>{2, 2}));
            (void)producer.end();
        });
        // clang-format on
        return std::move(source);
    }

    // The feed broke, so the stream ends with a failure before any item.
    Halted halted() override {
        auto [producer, source] = Halted::create();
        (void)producer.fail(polyglue::Status::ProviderFailed, "The feed broke");
        return std::move(source);
    }

    void rentLater(polyglue::DataRef image, std::int32_t days, polyglue::Completion<Rental> completion) override {
        (void)completion.complete(Rental{RentalPeriod{days}, std::move(image)});
    }

    void seat(std::vector<Booth> booths, polyglue::Completion<std::optional<Booth>> completion) override {
        (void)completion.complete(booths.empty() ? std::optional<Booth>() : std::optional<Booth>(booths.back()));
    }

    void noticeLater(polyglue::WeakRef<Scanner> scanner, polyglue::Completion<polyglue::WeakRef<Scanner>> completion) override {
        (void)completion.complete(std::move(scanner));
    }

    void regroupLater(polyglue::WeakRef<Scanner> lead, Crowd crowd, polyglue::Completion<Crowd> completion) override {
        std::reverse(crowd.members.begin(), crowd.members.end());
        crowd.lead = polyglue::Result<polyglue::WeakRef<Scanner>, std::string>::success(std::move(lead));
        (void)completion.complete(std::move(crowd));
    }

    // Starts the async operation of the C# spotter here, and a worker thread waits for its answer, so the caller's thread stays free.
    void relayLater(std::shared_ptr<Spotter> spotter, polyglue::WeakRef<Scanner> lead, Crowd crowd, polyglue::Completion<Crowd> completion) override {
        auto regrouped = spotter->regroupLater(std::move(lead), std::move(crowd));

        // clang-format off
        start([regrouped = std::move(regrouped), completion = std::move(completion)]() mutable {
            (void)completion.complete(regrouped.get());
        });
        // clang-format on
    }

    // A worker thread sends each member and waits while the reader has no room, so the stream works whichever side reads it.
    Members members(Crowd crowd) override {
        auto [producer, source] = Members::create(2);

        // clang-format off
        start([members = std::move(crowd.members), producer = std::move(producer)]() mutable {
            for (const auto& member : members) {
                if (producer.send(member) != polyglue::Status::Ok) {
                    return;
                }
            }

            (void)producer.end();
        });
        // clang-format on

        return std::move(source);
    }

    Crowds crowds(Crowd crowd) override {
        auto [producer, source] = Crowds::create(2);

        // clang-format off
        start([crowd = std::move(crowd), producer = std::move(producer)]() mutable {
            for (std::int32_t index = 0; index < 2; ++index) {
                if (producer.send(crowd) != polyglue::Status::Ok) {
                    return;
                }
            }

            (void)producer.end();
        });
        // clang-format on

        return std::move(source);
    }

    Members relayMembers(std::shared_ptr<Spotter> spotter, Crowd crowd) override {
        return spotter->members(std::move(crowd));
    }

    Crowds relayCrowds(std::shared_ptr<Spotter> spotter, Crowd crowd) override {
        return spotter->crowds(std::move(crowd));
    }

    void album(Attachment attachment, polyglue::Completion<std::vector<Attachment>> completion) override {
        Attachment copy{attachment.title + " copy", attachment.image.slice(1, attachment.image.size() - 1)};
        (void)completion.complete(std::vector<Attachment>{std::move(attachment), std::move(copy)});
    }

    void settle(std::int32_t steps, Progress progress, polyglue::Completion<std::int32_t> completion) override {
        // clang-format off
        start([steps, progress = std::move(progress), completion = std::move(completion)]() mutable {
            std::int32_t done = 0;

            while (done < steps && progress(done + 1, steps)) {
                ++done;
            }

            (void)completion.complete(done);
        });
        // clang-format on
    }

    void pacing(std::int32_t step, polyglue::Completion<Progress> completion) override {
        (void)completion.complete(Progress([step](std::int32_t done, std::int32_t total) { return done + step <= total; }));
    }

    // The caption works once until the operation completes, so a second call from the worker reports InvalidState.
    void title(Caption caption, std::string letter, polyglue::Completion<std::string> completion) override {
        // clang-format off
        start([caption = std::move(caption), letter = std::move(letter), completion = std::move(completion)]() mutable {
            auto first = caption(letter);

            try {
                (void)caption(letter);
                (void)completion.complete(std::string("invoked twice"));
            } catch (const polyglue::RuntimeError& error) {
                (void)completion.complete(error.status() == polyglue::Status::InvalidState ? std::move(first) : std::string("unexpected status"));
            }
        });
        // clang-format on
    }

    void probe(std::int32_t steps, std::optional<Progress> progress, polyglue::Completion<std::int32_t> completion) override {
        if (!progress) {
            (void)completion.complete(std::int32_t{-1});
            return;
        }

        settle(steps, std::move(*progress), std::move(completion));
    }

    void stack(Envelope envelope, polyglue::Completion<std::string> completion) override {
        auto titled = envelope.caption("a");
        const std::scoped_lock lock(storedMutex);
        storedEnvelope = std::move(envelope);
        (void)completion.complete(std::move(titled));
    }

    std::string restack(std::string letter) override {
        const std::scoped_lock lock(storedMutex);
        return storedEnvelope ? storedEnvelope->caption(letter) : "";
    }

    void replay(std::int32_t count, polyglue::Completion<Halted> completion) override {
        auto [producer, source] = Halted::create(2);
        // clang-format off
        start([count, producer = std::move(producer)]() mutable {
            for (std::int32_t index = 0; index < count; ++index) {
                (void)producer.send(index);
            }

            (void)producer.end();
        });
        // clang-format on
        (void)completion.complete(std::move(source));
    }

   private:
    template <typename Work>
    void start(Work work) {
        const std::scoped_lock lock(storedMutex);
        storedWorkers.emplace_back(std::move(work));
    }

    std::mutex storedMutex;
    std::optional<Envelope> storedEnvelope;
    std::vector<std::thread> storedWorkers;
    static inline std::atomic<std::int32_t> storedRunning{0};
};

}  // namespace app::ledger

#endif
