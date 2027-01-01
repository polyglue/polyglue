#ifndef TIMELINE_CPP_TIMELINE_HPP
#define TIMELINE_CPP_TIMELINE_HPP

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <polyglue/data-ref.hpp>
#include <set>
#include <span>
#include <string>
#include <timeline/Agenda.hpp>
#include <timeline/Attendee.hpp>
#include <timeline/Entry.hpp>
#include <timeline/Event.hpp>
#include <timeline/Frame.hpp>
#include <timeline/Guest.hpp>
#include <timeline/Mood.hpp>
#include <timeline/Mount.hpp>
#include <timeline/Pass.hpp>
#include <timeline/Person.hpp>
#include <timeline/Proof.hpp>
#include <timeline/Reply.hpp>
#include <timeline/Retoucher.hpp>
#include <timeline/Signal.hpp>
#include <timeline/Timeline.hpp>
#include <timeline/Tint.hpp>
#include <timeline/Verdict.hpp>
#include <variant>
#include <vector>

#include "cpp-guest.hpp"

namespace app::timeline {

// The timeline answers with every variant case and moves dates and instants with exact calendar and microsecond arithmetic.
class CppTimeline final : public Timeline {
   public:
    Reply lookup(int32_t id) override {
        switch (id) {
            case 1:
                return {Reply::Found{{"Ana", 31}}};
            case 2:
                return {Reply::Missing{"nobody"}};
            case 3:
                return {Reply::Count{-7}};
            default:
                return {Reply::Nothing{}};
        }
    }

    Signal toggle(Signal signal) override {
        if (std::holds_alternative<Signal::Level>(signal.value)) {
            const auto level = std::get<Signal::Level>(signal.value).value;
            return {Signal::Level{static_cast<uint8_t>(level + 1)}};
        }

        return std::holds_alternative<Signal::On>(signal.value) ? Signal{Signal::Off{}} : Signal{Signal::On{}};
    }

    Event echo(Event event) override {
        return event;
    }

    std::chrono::year_month_day next(std::chrono::year_month_day day) override {
        return std::chrono::year_month_day{std::chrono::sys_days{day} + std::chrono::days{1}};
    }

    std::chrono::sys_time<std::chrono::microseconds> shift(std::chrono::sys_time<std::chrono::microseconds> at, std::chrono::nanoseconds by) override {
        return at + std::chrono::duration_cast<std::chrono::microseconds>(by);
    }

    // The newest id is the greatest in network byte order, so it proves the 16 bytes arrive in order.
    polyglue::Uuid newest(std::set<polyglue::Uuid> ids, polyglue::Uuid id) override {
        ids.insert(id);
        return *ids.rbegin();
    }

    Agenda reverse(Agenda agenda) override {
        std::ranges::reverse(agenda.days);
        std::ranges::reverse(agenda.starts);
        std::ranges::reverse(agenda.lengths);
        std::ranges::reverse(agenda.ids);
        std::ranges::reverse(agenda.groups);
        std::ranges::reverse(agenda.tables);
        return agenda;
    }

    std::vector<Reply> history() override {
        return {lookup(1), lookup(2), lookup(3), lookup(4)};
    }

    std::optional<Reply> first(std::vector<Reply> replies) override {
        if (replies.empty()) {
            return std::nullopt;
        }

        return replies.front();
    }

    std::shared_ptr<Guest> invite(std::string name) override {
        return std::make_shared<CppGuest>(std::move(name));
    }

    // Seats an invited guest and invites the guest of a pass, so variant cases carry references both ways.
    // A frame comes back as it is, so its shared bytes cross both ways.
    Frame frame(Frame frame) override { return frame; }

    Entry admit(Entry entry) override {
        if (const auto* invited = std::get_if<Entry::Invited>(&entry.value)) {
            return Entry{Entry::Seated{Pass{invited->value, 7}}};
        }

        if (const auto* seated = std::get_if<Entry::Seated>(&entry.value)) {
            return Entry{Entry::Invited{seated->value.guest}};
        }

        // A group brings its last guest as a plus one, and a plus one joins a C++ guest in a new group.
        if (const auto* group = std::get_if<Entry::Group>(&entry.value)) {
            return group->value.empty() ? Entry{Entry::Plus{std::nullopt}} : Entry{Entry::Plus{group->value.back()}};
        }

        if (const auto* plus = std::get_if<Entry::Plus>(&entry.value)) {
            auto guests = plus->value.has_value() ? std::vector<std::shared_ptr<Guest>>{*plus->value} : std::vector<std::shared_ptr<Guest>>{};
            guests.push_back(std::make_shared<CppGuest>("Bia"));
            return Entry{Entry::Group{std::move(guests)}};
        }

        // A board becomes one tier of its guests, and tiers become a board keyed by each guest's name.
        if (const auto* board = std::get_if<Entry::Board>(&entry.value)) {
            std::vector<std::shared_ptr<Guest>> tier;

            for (const auto& [seat, guest] : board->value) {
                tier.push_back(guest);
            }

            return Entry{Entry::Tiers{{std::move(tier)}}};
        }

        if (const auto* tiers = std::get_if<Entry::Tiers>(&entry.value)) {
            std::map<std::string, std::shared_ptr<Guest>> named;

            for (const auto& tier : tiers->value) {
                for (const auto& guest : tier) {
                    named.emplace(guest->name(), guest);
                }
            }

            return Entry{Entry::Board{std::move(named)}};
        }

        // A picked value comes back as it is, and a failure comes back with a C++ note.
        if (const auto* pick = std::get_if<Entry::Pick>(&entry.value)) {
            if (pick->value.isSuccess()) {
                return Entry{*pick};
            }

            return Entry{Entry::Pick{polyglue::Result<std::shared_ptr<Guest>, std::string>::failure(pick->value.error() + " in C++")}};
        }

        return Entry{Entry::Invited{std::make_shared<CppGuest>("Bia")}};
    }

    // Hands a Swift attendee an invited C++ guest and names the guest and seat of the pass it returns.
    std::string usher(std::shared_ptr<Attendee> attendee) override {
        const auto seated = attendee->seat(Entry{Entry::Invited{std::make_shared<CppGuest>("Rui")}});
        const auto* pass = std::get_if<Entry::Seated>(&seated.value);
        return pass == nullptr ? "" : pass->value.guest->name() + ":" + std::to_string(pass->value.seat);
    }

    // Awaits a Swift attendee that greets a group of C++ guests and names the guest it answers with.
    std::string welcome(std::shared_ptr<Attendee> attendee, std::string name) override {
        const auto last = attendee->greet({std::make_shared<CppGuest>("Ada"), std::make_shared<CppGuest>(std::move(name))}).get();
        return last.has_value() ? (*last)->name() : "";
    }

    // Lends a Swift retoucher views of a photo, pins a shared photo with it and reads the photo it prints, so buffers reach a Swift implementation and come back.
    std::string retouch(std::shared_ptr<Retoucher> retoucher) override {
        std::vector<std::uint8_t> photo{1, 2, 3};
        const auto measured = retoucher->measure(photo);
        retoucher->brighten(photo);
        retoucher->pin(polyglue::DataRef::copy(photo));
        std::string printed;
        // clang-format off
        retoucher->print(2).read([&](std::span<const std::uint8_t> bytes) {
            for (const auto byte : bytes) {
                printed += std::to_string(byte);
            }
        });
        // clang-format on
        return std::to_string(measured) + ":" + std::to_string(photo[0]) + std::to_string(photo[1]) + std::to_string(photo[2]) + ":" + printed;
    }

    // Hands a Swift retoucher a shared photo to develop, awaits the shared photo it returns and reads it.
    std::string develop(std::shared_ptr<Retoucher> retoucher) override {
        const std::vector<std::uint8_t> photo{5, 6};
        const auto developed = retoucher->develop(polyglue::DataRef::copy(photo)).get();
        std::string result;
        // clang-format off
        developed.read([&](std::span<const std::uint8_t> bytes) {
            for (const auto byte : bytes) {
                result += std::to_string(byte);
            }
        });
        // clang-format on
        return result;
    }

    // Hands a Swift retoucher proofs that hold shared photos, awaits the proof it mounts and names its caption and bytes.
    std::string mountWith(std::shared_ptr<Retoucher> retoucher) override {
        const std::vector<std::uint8_t> dawn{7};
        const std::vector<std::uint8_t> dusk{8, 9};
        const auto mounted = retoucher->mount({Proof{polyglue::DataRef::copy(dawn), "dawn"}, Proof{polyglue::DataRef::copy(dusk), "dusk"}}).get();
        std::string result = mounted ? mounted->caption + ":" : "none";

        if (!mounted) {
            return result;
        }

        // clang-format off
        mounted->photo.read([&](std::span<const std::uint8_t> bytes) {
            for (const auto byte : bytes) {
                result += std::to_string(byte);
            }
        });
        // clang-format on
        return result;
    }

    // Hands a Swift retoucher and a Swift closure a proof that holds a shared photo, and reads the proofs they return, so a DataRef inside a record reaches Swift and comes back.
    std::string frame(std::shared_ptr<Retoucher> retoucher, Mount mount) override {
        const std::vector<std::uint8_t> photo{5, 6};
        // clang-format off
        const auto describe = [](const Proof& proof) {
            std::string result = proof.caption + ":";
            proof.photo.read([&](std::span<const std::uint8_t> bytes) {
                for (const auto byte : bytes) {
                    result += std::to_string(byte);
                }
            });
            return result;
        };
        // clang-format on
        const auto framed = retoucher->frame(Proof{polyglue::DataRef::copy(photo), "dawn"});
        const auto mounted = mount(Proof{polyglue::DataRef::copy(photo), "dusk"});
        return describe(framed) + "|" + describe(mounted);
    }

    // Hands a Swift retoucher a list, an optional and a result that hold shared photos, and reads what it returns, so a DataRef inside a collection reaches Swift and comes back.
    std::string collect(std::shared_ptr<Retoucher> retoucher) override {
        std::string result;
        // clang-format off
        const auto append = [&](const polyglue::DataRef& data) {
            data.read([&](std::span<const std::uint8_t> bytes) {
                for (const auto byte : bytes) {
                    result += std::to_string(byte);
                }
            });
        };
        // clang-format on
        const std::vector<std::uint8_t> first{1};
        const std::vector<std::uint8_t> second{2};
        const std::vector<std::uint8_t> extra{3};

        for (const auto& gathered : retoucher->gather({polyglue::DataRef::copy(first), polyglue::DataRef::copy(second)}, polyglue::DataRef::copy(extra))) {
            append(gathered);
        }

        result += "|";
        const auto chosen = retoucher->choose(polyglue::DataRef::copy(extra));

        if (chosen.isSuccess()) {
            append(chosen.value());
        } else {
            result += chosen.error();
        }

        return result;
    }

    // Hands a Swift retoucher an album of shared photos and reads the album it returns, so a DataRef inside a map reaches Swift and comes back.
    std::string catalog(std::shared_ptr<Retoucher> retoucher) override {
        const std::vector<std::uint8_t> dawn{5};
        const std::vector<std::uint8_t> dusk{6};
        std::string result;

        for (const auto& [name, photo] : retoucher->shelve({{"dawn", polyglue::DataRef::copy(dawn)}, {"dusk", polyglue::DataRef::copy(dusk)}})) {
            result += (result.empty() ? "" : "|") + name + ":";
            // clang-format off
            photo.read([&](std::span<const std::uint8_t> bytes) {
                for (const auto byte : bytes) {
                    result += std::to_string(byte);
                }
            });
            // clang-format on
        }

        return result;
    }

    // An album that holds the photo under its own name.
    std::map<std::string, polyglue::DataRef> albumOf(polyglue::DataRef photo) override {
        return {{"photo", std::move(photo)}};
    }

    // The photo of the proof, followed by the extra photo when there is one.
    std::vector<polyglue::DataRef> bundle(Proof proof, std::optional<polyglue::DataRef> extra) override {
        std::vector<polyglue::DataRef> bundled{std::move(proof.photo)};

        if (extra) {
            bundled.push_back(std::move(*extra));
        }

        return bundled;
    }

    // The photo when there is one, or a failure that says it is missing.
    polyglue::Result<polyglue::DataRef, std::string> pick(std::optional<polyglue::DataRef> photo) override {
        if (!photo) {
            return polyglue::Result<polyglue::DataRef, std::string>::failure("missing");
        }

        return polyglue::Result<polyglue::DataRef, std::string>::success(std::move(*photo));
    }

    // Lends a Swift closure a photo to tint and a shared negative, and reads the print it returns, so buffers reach a closure and come back.
    std::string tint(Tint tint) override {
        std::vector<std::uint8_t> photo{1, 2, 3};
        const std::vector<std::uint8_t> negative{9};
        const auto printed = tint(photo, polyglue::DataRef::copy(negative));
        std::string result = std::to_string(photo[0]) + std::to_string(photo[1]) + std::to_string(photo[2]) + ":";
        // clang-format off
        printed.read([&](std::span<const std::uint8_t> bytes) {
            for (const auto byte : bytes) {
                result += std::to_string(byte);
            }
        });
        // clang-format on
        return result;
    }

    int32_t notify(std::shared_ptr<Attendee> attendee, Reply reply) override {
        const auto day = std::chrono::year_month_day{std::chrono::year{2024}, std::chrono::February, std::chrono::day{29}};
        return attendee->heard(std::move(reply), day);
    }

    Agenda consult(std::shared_ptr<Attendee> attendee, Agenda agenda) override {
        return attendee->plan(std::move(agenda));
    }

    // A successful score gains one point and a successful note an exclamation mark, while each failure passes through unchanged and the history reverses.
    Verdict review(Verdict verdict) override {
        using Score = polyglue::Result<int32_t, Mood>;
        using Note = polyglue::Result<std::string, Person>;
        const auto points = verdict.points.isSuccess() ? Score::success(verdict.points.value() + 1) : verdict.points;
        const auto note = verdict.note.isSuccess() ? Note::success(verdict.note.value() + "!") : verdict.note;
        std::ranges::reverse(verdict.history);
        return Verdict{points, note, std::move(verdict.history), std::move(verdict.pending)};
    }

    std::vector<polyglue::Result<int64_t, Mood>> repeat(std::optional<polyglue::Result<int64_t, Mood>> step) override {
        if (!step.has_value()) {
            return {};
        }

        return {*step, *step};
    }

    std::optional<polyglue::Result<int32_t, Mood>> pick(std::optional<polyglue::Result<int32_t, Mood>> score) override {
        if (!score.has_value() || !score->isSuccess()) {
            return score;
        }

        return polyglue::Result<int32_t, Mood>::success(score->value() * 2);
    }

    std::string settle(polyglue::Result<void, Person> done) override {
        return done.isSuccess() ? "done" : done.error().name;
    }

    Verdict ask(std::shared_ptr<Attendee> attendee, Verdict verdict) override {
        return attendee->judge(std::move(verdict), polyglue::Result<void, Person>::failure(Person{"Rui", 7}));
    }
};

}  // namespace app::timeline

#endif
