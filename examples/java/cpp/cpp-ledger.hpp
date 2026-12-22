#ifndef POLYGLUE_EXAMPLE_JAVA_CPP_LEDGER_HPP
#define POLYGLUE_EXAMPLE_JAVA_CPP_LEDGER_HPP

#include <algorithm>
#include <atomic>
#include <cstdint>
#include <ledger.hpp>
#include <map>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <thread>
#include <utility>
#include <vector>

#include "cpp-recorder.hpp"

namespace app::ledger {

// Keeps members by name and answers the Java checks.
class CppLedger final : public Ledger {
   public:
    explicit CppLedger(std::string owner) : storedOwner(std::move(owner)) {
        ++storedAlive;
    }

    CppLedger(const CppLedger&) = delete;
    CppLedger& operator=(const CppLedger&) = delete;

    ~CppLedger() override {
        --storedAlive;
    }

    // The ledgers that are still alive, so a check can prove that Java released the last reference to one.
    static std::int32_t alive() noexcept {
        return storedAlive.load();
    }

    Receipt save(Member member) override {
        const auto total = member.balance + static_cast<std::int64_t>(member.points);
        storedMembers.insert_or_assign(member.name, member);
        return Receipt{std::move(member), storedOwner, total};
    }

    // An empty name fails with a safe message, which the Java caller reads from the error details.
    std::optional<Member> find(std::string name) override {
        if (name.empty()) {
            throw std::invalid_argument("A member name is required");
        }

        const auto found = storedMembers.find(name);

        if (found == storedMembers.end()) {
            return std::nullopt;
        }

        return found->second;
    }

    std::uint32_t count() override { return static_cast<std::uint32_t>(storedMembers.size()); }

    std::int32_t announce(std::shared_ptr<Notifier> notifier, std::string message) override { return notifier->deliver(storedOwner + ": " + message); }

    std::shared_ptr<Notifier> relay(std::shared_ptr<Notifier> notifier) override { return notifier; }

    std::int32_t broadcast(std::vector<std::shared_ptr<Notifier>> notifiers, std::string message) override {
        std::int32_t total = 0;

        for (const auto& notifier : notifiers) {
            total += notifier->deliver(message);
        }

        return total;
    }

    std::vector<std::shared_ptr<Notifier>> rotate(std::vector<std::shared_ptr<Notifier>> notifiers) override {
        std::ranges::rotate(notifiers, notifiers.begin() + (notifiers.empty() ? 0 : 1));
        return notifiers;
    }

    // The notifiers reverse, a desk without spares keeps its notifiers as spares, and the first notifier is picked, or an empty desk is blocked.
    Desk reorder(Desk desk) override {
        using Picked = polyglue::Result<std::vector<std::shared_ptr<Notifier>>, Decline>;
        auto spare = desk.spare.has_value() ? std::nullopt : std::optional(desk.notifiers);
        auto picked = desk.notifiers.empty() ? Picked::failure(Decline::Blocked) : Picked::success({desk.notifiers.front()});
        std::ranges::reverse(desk.notifiers);
        return Desk{std::move(desk.notifiers), std::move(spare), std::move(picked)};
    }

    // Reverses the seats and adds one for a C++ recorder, so a list of records carries both lent and new references.
    std::vector<Seat> seats(std::vector<Seat> seats) override {
        std::ranges::reverse(seats);
        seats.push_back(Seat{std::make_shared<CppRecorder>(), "cpp"});
        return seats;
    }

    // Seats a staffing notifier and staffs the notifier of a seat, so variant cases carry references both ways.
    Post rotate(Post post) override {
        if (const auto* staffed = std::get_if<Post::Staffed>(&post.value)) {
            return Post{Post::Seated{Seat{staffed->value, "cpp"}}};
        }

        if (const auto* seated = std::get_if<Post::Seated>(&post.value)) {
            return Post{Post::Staffed{seated->value.notifier}};
        }

        // A crew sends its last notifier as the spare, and a spare joins a C++ recorder in a new crew.
        if (const auto* crew = std::get_if<Post::Crew>(&post.value)) {
            return crew->value.empty() ? Post{Post::Spare{std::nullopt}} : Post{Post::Spare{crew->value.back()}};
        }

        if (const auto* spare = std::get_if<Post::Spare>(&post.value)) {
            auto notifiers = spare->value.has_value() ? std::vector<std::shared_ptr<Notifier>>{*spare->value} : std::vector<std::shared_ptr<Notifier>>{};
            notifiers.push_back(std::make_shared<CppRecorder>());
            return Post{Post::Crew{std::move(notifiers)}};
        }

        // A board becomes one tier of its values, and tiers become a board keyed by position.
        if (const auto* board = std::get_if<Post::Board>(&post.value)) {
            std::vector<std::shared_ptr<Notifier>> tier;

            for (const auto& [key, item] : board->value) {
                tier.push_back(item);
            }

            return Post{Post::Tiers{{std::move(tier)}}};
        }

        if (const auto* tiers = std::get_if<Post::Tiers>(&post.value)) {
            std::map<std::string, std::shared_ptr<Notifier>> keyed;

            for (const auto& tier : tiers->value) {
                for (const auto& item : tier) {
                    keyed.emplace(std::to_string(keyed.size()), item);
                }
            }

            return Post{Post::Board{std::move(keyed)}};
        }

        // A blob comes back as it is, so its shared bytes cross both ways.
        if (std::holds_alternative<Post::Blob>(post.value)) {
            return post;
        }

        // A picked value comes back as it is, and a failure comes back with a C++ note.
        if (const auto* pick = std::get_if<Post::Pick>(&post.value)) {
            if (pick->value.isSuccess()) {
                return Post{*pick};
            }

            return Post{Post::Pick{polyglue::Result<std::shared_ptr<Notifier>, std::string>::failure(pick->value.error() + " in C++")}};
        }

        return Post{Post::Staffed{std::make_shared<CppRecorder>()}};
    }

    // Reverses the rows and adds one with a C++ recorder, so nested lists of records that hold references cross both ways.
    std::vector<std::vector<Seat>> sections(std::vector<std::vector<Seat>> rows) override {
        std::ranges::reverse(rows);
        rows.push_back({Seat{std::make_shared<CppRecorder>(), "cpp"}});
        return rows;
    }

    // Keeps every channel and adds a C++ recorder on the audit channel, so a map carries both lent and new references.
    std::map<std::string, std::shared_ptr<Notifier>> channels(std::map<std::string, std::shared_ptr<Notifier>> channels) override {
        channels.emplace("audit", std::make_shared<CppRecorder>());
        return channels;
    }

    // The seats reverse, and a row without spares keeps its seats as spares.
    Row row(Row row) override {
        auto spare = row.spare.has_value() ? std::nullopt : std::optional(row.seats);
        std::ranges::reverse(row.seats);
        return Row{std::move(row.seats), std::move(spare)};
    }

    std::vector<std::shared_ptr<Ledger>> branches(std::vector<std::string> owners) override {
        std::vector<std::shared_ptr<Ledger>> ledgers;

        for (auto& owner : owners) {
            ledgers.push_back(std::make_shared<CppLedger>(std::move(owner)));
        }

        return ledgers;
    }

   private:
    std::string storedOwner;
    std::map<std::string, Member> storedMembers;
    static inline std::atomic<std::int32_t> storedAlive{0};
};

// Completes its async operations inline, so Java receives one result and one failure.
class CppBank final : public Bank::Provider {
   public:
    using Members = decltype(std::declval<Bank&>().members(std::declval<Crowd>()));
    using Crowds = decltype(std::declval<Bank&>().crowds(std::declval<Crowd>()));

    CppBank() noexcept {
        ++storedOpened;
    }

    CppBank(const CppBank&) = delete;
    CppBank& operator=(const CppBank&) = delete;

    ~CppBank() override {
        for (auto& worker : workers) {
            worker.join();
        }
    }

    // The banks C++ has opened, so a check can prove that shared() opens one bank and create() opens a new one each time.
    static std::int32_t opened() noexcept {
        return storedOpened.load();
    }

    void total(std::int64_t first, std::int64_t second, polyglue::Completion<std::int64_t> completion) override { (void)completion.complete(first + second); }

    void fail(polyglue::Completion<std::int32_t> completion) override { (void)completion.fail(polyglue::Status::ProviderFailed, "The bank is offline"); }

    // Completes with a slice of the photo Java passed, which shares its bytes.
    void develop(polyglue::DataRef photo, polyglue::Completion<polyglue::DataRef> completion) override { (void)completion.complete(photo.slice(1, photo.size() - 1)); }

    void noticeLater(polyglue::WeakRef<Darkroom> room, polyglue::Completion<polyglue::WeakRef<Darkroom>> completion) override {
        (void)completion.complete(std::move(room));
    }

    void regroupLater(polyglue::WeakRef<Darkroom> lead, Crowd crowd, polyglue::Completion<Crowd> completion) override {
        std::reverse(crowd.members.begin(), crowd.members.end());
        crowd.lead = polyglue::Result<polyglue::WeakRef<Darkroom>, std::string>::success(std::move(lead));
        (void)completion.complete(std::move(crowd));
    }

    // Starts the async operation of the Java retoucher here, and a worker thread waits for its answer, so the caller's thread stays free.
    void relayLater(std::shared_ptr<Retoucher> retoucher, polyglue::WeakRef<Darkroom> lead, Crowd crowd, polyglue::Completion<Crowd> completion) override {
        auto regrouped = retoucher->regroupLater(std::move(lead), std::move(crowd));

        workers.emplace_back([regrouped = std::move(regrouped), completion = std::move(completion)]() mutable {
            (void)completion.complete(regrouped.get());
        });
    }

    void seat(std::vector<Seat> seats, polyglue::Completion<std::optional<Seat>> completion) override {
        (void)completion.complete(seats.empty() ? std::optional<Seat>() : std::optional<Seat>(seats.back()));
    }

    void album(Snapshot snapshot, polyglue::Completion<std::vector<Snapshot>> completion) override {
        Snapshot copy{snapshot.label + " copy", snapshot.photo.slice(1, snapshot.photo.size() - 1)};
        (void)completion.complete(std::vector<Snapshot>{std::move(snapshot), std::move(copy)});
    }

    // The ranking puts the verdict's points first and the scores after them in reverse order.
    void rank(Verdict verdict, std::vector<polyglue::Result<std::int32_t, Decline>> scores, polyglue::Completion<std::vector<polyglue::Result<std::int32_t, Decline>>> completion) override {
        std::ranges::reverse(scores);
        scores.insert(scores.begin(), verdict.points);
        (void)completion.complete(std::move(scores));
    }

    void count(std::int32_t steps, Progress progress, polyglue::Completion<std::int32_t> completion) override {
        workers.emplace_back([steps, progress = std::move(progress), completion = std::move(completion)]() mutable {
            std::int32_t done = 0;

            while (done < steps && progress(done + 1, steps)) {
                ++done;
            }

            (void)completion.complete(done);
        });
    }

    void pacing(std::int32_t step, polyglue::Completion<Progress> completion) override {
        (void)completion.complete(Progress([step](std::int32_t done, std::int32_t total) { return done + step <= total; }));
    }

    // The label works once until the operation completes, so a second call from the worker reports InvalidState.
    void name(Label label, std::string text, polyglue::Completion<std::string> completion) override {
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

    void probe(std::int32_t steps, std::optional<Progress> progress, polyglue::Completion<std::int32_t> completion) override {
        if (!progress) {
            (void)completion.complete(std::int32_t{-1});
            return;
        }

        workers.emplace_back([steps, progress = std::move(*progress), completion = std::move(completion)]() mutable {
            std::int32_t done = 0;

            while (done < steps && progress(done + 1, steps)) {
                ++done;
            }

            (void)completion.complete(done);
        });
    }

    void stack(Parcel parcel, polyglue::Completion<std::string> completion) override {
        auto named = parcel.label("a");
        storedParcel = std::move(parcel);
        (void)completion.complete(std::move(named));
    }

    std::string restack(std::string text) override { return storedParcel ? storedParcel->label(text) : ""; }

    void unstack() override { storedParcel.reset(); }

    // A worker thread sends each member and waits while the reader has no room, so the stream works whichever side reads it.
    Members members(Crowd crowd) override {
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

    Crowds crowds(Crowd crowd) override {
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

    Members relayMembers(std::shared_ptr<Retoucher> retoucher, Crowd crowd) override {
        return retoucher->members(std::move(crowd));
    }

    Crowds relayCrowds(std::shared_ptr<Retoucher> retoucher, Crowd crowd) override {
        return retoucher->crowds(std::move(crowd));
    }

   private:
    static inline std::atomic<std::int32_t> storedOpened{0};
    std::optional<Parcel> storedParcel;
    std::vector<std::thread> workers;
};

}  // namespace app::ledger

#endif
