#ifndef JOURNAL_CPP_ARCHIVE_HPP
#define JOURNAL_CPP_ARCHIVE_HPP

#include <algorithm>
#include <atomic>
#include <cstdint>
#include <journal.hpp>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "cpp-errand.hpp"
#include "stream-pump.hpp"

namespace app::journal {

// The archive completes with a count above 2^63, so the caller proves the unsigned 64-bit value stays exact.
class CppArchive final : public Archive::Provider {
   public:
    CppArchive() noexcept {
        ++storedOpened;
    }

    // The archives C++ has opened, so a check can prove that shared() opens one archive and create() opens a new one each time.
    static int32_t opened() noexcept {
        return storedOpened.load();
    }

    void total(polyglue::Completion<uint64_t> completion) override {
        (void)completion.complete(UINT64_C(18446744073709551557));
    }

    void shelves(int32_t count, polyglue::Completion<polyglue::StreamSource<int64_t, detail::StreamInt64Codec>> completion) override {
        if (count < 0) {
            (void)completion.fail(polyglue::Status::InvalidArgument, "count must not be negative");
            return;
        }

        std::vector<int64_t> numbers;

        for (int32_t shelf = 1; shelf <= count; ++shelf) {
            numbers.push_back(shelf);
        }

        (void)completion.complete(StreamPump<int64_t, detail::StreamInt64Codec>::start(std::move(numbers)));
    }

    void noticeLater(polyglue::WeakRef<Journal> journal, polyglue::Completion<polyglue::WeakRef<Journal>> completion) override {
        (void)completion.complete(std::move(journal));
    }

    void regroupLater(polyglue::WeakRef<Journal> lead, Crowd crowd, polyglue::Completion<Crowd> completion) override {
        std::reverse(crowd.members.begin(), crowd.members.end());
        crowd.lead = polyglue::Result<polyglue::WeakRef<Journal>, std::string>::success(std::move(lead));
        (void)completion.complete(std::move(crowd));
    }

    // A coroutine awaits the Dart spotter and completes when its future settles, so it needs no thread on the Web and never blocks the isolate.
    void relayLater(std::shared_ptr<Spotter> spotter, polyglue::WeakRef<Journal> lead, Crowd crowd, polyglue::Completion<Crowd> completion) override {
        CppArchive::relay(std::move(spotter), std::move(lead), std::move(crowd), std::move(completion));
    }

    // The pump offers each member as the reader asks for it, so the stream needs no thread on the Web.
    polyglue::StreamSource<polyglue::WeakRef<Journal>, detail::StreamWeakRefJournalJournalCodec> members(Crowd crowd) override {
        return StreamPump<polyglue::WeakRef<Journal>, detail::StreamWeakRefJournalJournalCodec>::start(std::move(crowd.members));
    }

    polyglue::StreamSource<Crowd, detail::StreamJournalCrowdCodec> crowds(Crowd crowd) override {
        return StreamPump<Crowd, detail::StreamJournalCrowdCodec>::start({crowd, crowd});
    }

    polyglue::StreamSource<polyglue::WeakRef<Journal>, detail::StreamWeakRefJournalJournalCodec> relayMembers(std::shared_ptr<Spotter> spotter, Crowd crowd) override {
        return spotter->members(std::move(crowd));
    }

    polyglue::StreamSource<Crowd, detail::StreamJournalCrowdCodec> relayCrowds(std::shared_ptr<Spotter> spotter, Crowd crowd) override {
        return spotter->crowds(std::move(crowd));
    }

    // Ending a stream needs no demand, so the producer fails it at once.
    decltype(std::declval<Archive&>().broken()) broken() override {
        auto [producer, source] = decltype(std::declval<Archive&>().broken())::create();
        (void)producer.fail(polyglue::Status::ProviderFailed, "The archive is flooded");
        return std::move(source);
    }

   private:
    static Errand relay(std::shared_ptr<Spotter> spotter, polyglue::WeakRef<Journal> lead, Crowd crowd, polyglue::Completion<Crowd> completion) {
        try {
            auto regrouped = co_await spotter->regroupLater(std::move(lead), std::move(crowd));
            (void)completion.complete(std::move(regrouped));
        } catch (const polyglue::RuntimeError& error) {
            (void)completion.fail(error.status());
        }
    }

    static inline std::atomic<int32_t> storedOpened{0};
};

}  // namespace app::journal

#endif
