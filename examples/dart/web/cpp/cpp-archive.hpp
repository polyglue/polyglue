#ifndef JOURNAL_CPP_ARCHIVE_HPP
#define JOURNAL_CPP_ARCHIVE_HPP

#include <algorithm>
#include <atomic>
#include <cstdint>
#include <journal/Archive.hpp>
#include <journal/Arrange.hpp>
#include <journal/Clerk.hpp>
#include <journal/Crowd.hpp>
#include <journal/Journal.hpp>
#include <journal/Shelf.hpp>
#include <journal/Spotter.hpp>
#include <journal/Stamp.hpp>
#include <memory>
#include <optional>
#include <polyglue/task.hpp>
#include <string>
#include <utility>
#include <vector>

#include "cpp-bookcase.hpp"
#include "stream-pump.hpp"

namespace app::journal {

// The archive completes with a count above 2^63, so the caller proves the unsigned 64-bit value stays exact.
class CppArchive final : public Archive {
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

    void shelves(int32_t count, polyglue::Completion<polyglue::StreamSource<int64_t>> completion) override {
        if (count < 0) {
            (void)completion.fail(polyglue::Status::InvalidArgument, "count must not be negative");
            return;
        }

        std::vector<int64_t> numbers;

        for (int32_t shelf = 1; shelf <= count; ++shelf) {
            numbers.push_back(shelf);
        }

        (void)completion.complete(StreamPump<int64_t>::start(std::move(numbers)));
    }

    void stamped(std::string title, int32_t pages, std::optional<Stamp> stamp, polyglue::Completion<std::string> completion) override {
        if (stamp) {
            stampPages(std::move(title), pages, std::move(*stamp)).start(std::move(completion));
        } else {
            (void)completion.complete(std::string());
        }
    }

    Stamp stamper(std::string prefix) override {
        return [prefix](std::string title, int32_t page, polyglue::Completion<std::optional<std::string>> completion) { (void)completion.complete(std::optional<std::string>(prefix + title + std::to_string(page))); };
    }

    void consult(std::shared_ptr<Clerk> clerk, std::string prefix, polyglue::Completion<std::string> completion) override { approve(std::move(clerk), stamper(std::move(prefix))).start(std::move(completion)); }

    void arranged(Arrange arrange, polyglue::Completion<std::string> completion) override {
        label(std::move(arrange)).start(std::move(completion));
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
        relay(std::move(spotter), std::move(lead), std::move(crowd)).start(std::move(completion));
    }

    // The pump offers each member as the reader asks for it, so the stream needs no thread on the Web.
    polyglue::StreamSource<polyglue::WeakRef<Journal>> members(Crowd crowd) override {
        return StreamPump<polyglue::WeakRef<Journal>>::start(std::move(crowd.members));
    }

    polyglue::StreamSource<Crowd> crowds(Crowd crowd) override {
        return StreamPump<Crowd>::start({crowd, crowd});
    }

    polyglue::StreamSource<polyglue::WeakRef<Journal>> relayMembers(std::shared_ptr<Spotter> spotter, Crowd crowd) override {
        return spotter->members(std::move(crowd));
    }

    polyglue::StreamSource<Crowd> relayCrowds(std::shared_ptr<Spotter> spotter, Crowd crowd) override {
        return spotter->crowds(std::move(crowd));
    }

    // Ending a stream needs no demand, so the producer fails it at once.
    decltype(std::declval<Archive&>().broken()) broken() override {
        auto [producer, source] = decltype(std::declval<Archive&>().broken())::create();
        (void)producer.fail(polyglue::Status::ProviderFailed, "The archive is flooded");
        return std::move(source);
    }

   private:
    static polyglue::Task<std::string> stampPages(std::string title, int32_t pages, Stamp stamp) {
        std::string joined;

        for (int32_t page = 1; page <= pages; ++page) {
            const auto stamped = co_await stamp(title, page);
            joined += stamped.value_or("-");
        }

        co_return joined;
    }

    static polyglue::Task<std::string> approve(std::shared_ptr<Clerk> clerk, Stamp stamp) { co_return co_await clerk->approve(std::move(stamp)); }

    // The bell rings twice, so the callback proves that it may use it until it answers.
    static polyglue::Task<std::string> label(Arrange arrange) {
        const auto shelf = co_await arrange(std::make_shared<CppBookcase>(), [](int32_t ring) { return ring < 2; });
        co_return shelf->label();
    }

    static polyglue::Task<Crowd> relay(std::shared_ptr<Spotter> spotter, polyglue::WeakRef<Journal> lead, Crowd crowd) { co_return co_await spotter->regroupLater(std::move(lead), std::move(crowd)); }

    static inline std::atomic<int32_t> storedOpened{0};
};

}  // namespace app::journal

#endif
