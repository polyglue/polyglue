#ifndef JOURNAL_CPP_JOURNAL_HPP
#define JOURNAL_CPP_JOURNAL_HPP

#include <algorithm>
#include <atlas/Compass.hpp>
#include <atlas/Lens.hpp>
#include <atlas/Marker.hpp>
#include <atlas/Place.hpp>
#include <cctype>
#include <chrono>
#include <cstdint>
#include <journal/Beacon.hpp>
#include <journal/Bell.hpp>
#include <journal/Browse.hpp>
#include <journal/Cairn.hpp>
#include <journal/CampHearth.hpp>
#include <journal/Carillon.hpp>
#include <journal/Crowd.hpp>
#include <journal/Desk.hpp>
#include <journal/Entry.hpp>
#include <journal/EntryPage.hpp>
#include <journal/Fetch.hpp>
#include <journal/Grew.hpp>
#include <journal/Hearth.hpp>
#include <journal/Inspect.hpp>
#include <journal/Journal.hpp>
#include <journal/Marks.hpp>
#include <journal/Mood.hpp>
#include <journal/Object.hpp>
#include <journal/Page.hpp>
#include <journal/Peal.hpp>
#include <journal/Plan.hpp>
#include <journal/Reader.hpp>
#include <journal/Ringer.hpp>
#include <journal/Round.hpp>
#include <journal/Shelf.hpp>
#include <journal/Sighting.hpp>
#include <journal/SignalBeacon.hpp>
#include <journal/Spotter.hpp>
#include <journal/Suggest.hpp>
#include <journal/Tone.hpp>
#include <journal/Torch.hpp>
#include <journal/Tower.hpp>
#include <journal/Visit.hpp>
#include <limits>
#include <map>
#include <memory>
#include <optional>
#include <polyglue/data-ref.hpp>
#include <polyglue/result.hpp>
#include <polyglue/service-registry.hpp>
#include <polyglue/uuid.hpp>
#include <polyglue/weak-ref.hpp>
#include <set>
#include <span>
#include <string>
#include <utility>
#include <variant>
#include <vector>

#include "cpp-bookcase.hpp"
#include "cpp-signal-beacon.hpp"
#include "cpp-spyglass.hpp"
#include "stream-pump.hpp"

namespace app::journal {

// The journal keeps the entries it receives and tells a reader about a new entry whose 64-bit values sit at the edges of their range.
class CppJournal final : public Journal {
   public:
    explicit CppJournal(std::string owner) : storedOwner(std::move(owner)) {}

    std::string owner() override {
        return storedOwner;
    }

    int32_t add(Entry entry) override {
        storedEntries.push_back(std::move(entry));

        if (storedListener) {
            storedListener(static_cast<int64_t>(storedEntries.size()));
        }

        return static_cast<int32_t>(storedEntries.size());
    }

    int32_t browse(Browse browser) override {
        int32_t seen = 0;

        while (seen < static_cast<int32_t>(storedEntries.size()) && browser(storedEntries[static_cast<size_t>(seen)], seen)) {
            ++seen;
        }

        return seen;
    }

    decltype(std::declval<Journal&>().entries()) entries() override {
        return StreamPump<Entry>::start(storedEntries);
    }

    app::atlas::Place visit(app::atlas::Place place) override {
        for (auto& letter : place.name) {
            letter = static_cast<char>(std::toupper(static_cast<unsigned char>(letter)));
        }

        return place;
    }

    std::shared_ptr<app::atlas::Compass> compass() override {
        return app::atlas::Compass::create();
    }

    std::shared_ptr<Shelf> shelf() override {
        return std::make_shared<CppBookcase>();
    }

    std::shared_ptr<Beacon> beacon() override {
        return std::make_shared<CppSignalBeacon>();
    }

    int32_t hearthLogs() override {
        const auto hearth = std::dynamic_pointer_cast<CampHearth>(polyglue::ServiceRegistry::get<Hearth>());
        return hearth == nullptr ? -1 : hearth->logs();
    }

    int32_t ringWith(std::shared_ptr<Ringer> ringer) override {
        ringer->keep([](int32_t ring) { return ring < 3; });
        return ringer->ring();
    }

    int32_t inspect(Inspect inspect) override {
        return inspect(std::make_shared<CppBookcase>());
    }

    std::string fetchWith(Fetch fetch) override {
        return fetch("pine")->label();
    }

    std::string fetchedBy(std::shared_ptr<Ringer> ringer) override {
        return ringer->fetch([](const std::string&) { return std::make_shared<CppBookcase>(); });
    }

    Bell pacer(int32_t limit) override {
        return [limit](int32_t ring) { return ring < limit; };
    }

    Suggest suggester(int32_t ideas) override {
        return [ideas, next = 0]() mutable -> std::optional<std::string> {
            return next < ideas ? std::optional("idea " + std::to_string(++next)) : std::nullopt;
        };
    }

    int32_t maybe(int32_t rings, std::optional<Bell> bell) override {
        if (!bell) {
            return -1;
        }

        int32_t answered = 0;

        for (int32_t ring = 1; ring <= rings; ++ring) {
            answered += (*bell)(ring) ? 1 : 0;
        }

        return answered;
    }

    int32_t round(int32_t rings, Round round) override {
        return round(rings, [](int32_t ring) { return ring != 2; });
    }

    std::string tower(Tower tower) override {
        const auto bell = tower(2);
        return std::string(bell(1) ? "ring" : "quiet") + "," + (bell(2) ? "ring" : "quiet");
    }

    int32_t hang(Peal peal) override {
        const int32_t answered = (peal.bell(1) ? 1 : 0) + (peal.spare && (*peal.spare)(1) ? 1 : 0);
        storedPeal = std::move(peal);
        return answered;
    }

    bool rehang(int32_t ring) override { return storedPeal && storedPeal->bell(ring); }

    Peal peal(int32_t limit) override {
        return Peal{"cpp", [limit](int32_t ring) { return ring < limit; }, [](int32_t ring) { return ring == 1; }};
    }

    int32_t toll(std::vector<Bell> bells) override {
        int32_t answered = 0;

        for (const auto& bell : bells) {
            answered += bell(1) ? 1 : 0;
        }

        return answered;
    }

    std::vector<Bell> bells(int32_t count) override {
        std::vector<Bell> bells;

        for (int32_t limit = 1; limit <= count; ++limit) {
            bells.push_back([limit](int32_t ring) { return ring < limit; });
        }

        return bells;
    }

    polyglue::Result<Bell, Tone> attempt(int32_t limit) override {
        if (limit <= 0) {
            return polyglue::Result<Bell, Tone>::failure(Tone::Loud);
        }

        return polyglue::Result<Bell, Tone>::success([limit](int32_t ring) { return ring < limit; });
    }

    // C++ reads Dart bells inside a peal, a list and a result, and hands a Dart ringer a peal of C++ bells that it keeps.
    std::string pealedBy(std::shared_ptr<Ringer> ringer) override {
        const auto peal = ringer->peal(2);
        const auto bells = ringer->bells(2);
        const auto attempted = ringer->attempt(2);
        const auto refused = ringer->attempt(0);
        const auto hung = ringer->hang(Peal{"cpp", [](int32_t ring) { return ring % 2 == 1; }, std::nullopt});
        const auto pealed = peal.bell(1) && !peal.bell(2) && peal.spare && (*peal.spare)(1);
        const auto listed = bells.size() == 2 && !bells[0](1) && bells[1](1);
        const auto tried = attempted.isSuccess() && attempted.value()(1) && !refused.isSuccess() && refused.error() == Tone::Loud;
        return std::string(pealed ? "peal" : "no peal") + "," + (hung && ringer->rehang(3) && !ringer->rehang(2) ? "hang" : "no hang") + "," + (listed ? "bells" : "no bells") + "," + (tried ? "attempt" : "no attempt");
    }

    int32_t carillon(Carillon carillon) override {
        int32_t answered = 0;

        if (const auto* steady = std::get_if<Carillon::Steady>(&carillon.value)) {
            answered = steady->value;
        } else if (const auto* rung = std::get_if<Carillon::Rung>(&carillon.value)) {
            answered = rung->value(1) ? 1 : 0;
        } else if (const auto* spare = std::get_if<Carillon::Spare>(&carillon.value)) {
            answered = spare->value && (*spare->value)(1) ? 1 : 0;
        } else if (const auto* many = std::get_if<Carillon::Many>(&carillon.value)) {
            answered = toll(many->value);
        }

        storedCarillon = std::move(carillon);
        return answered;
    }

    bool recarillon(int32_t ring) override {
        const auto* rung = storedCarillon ? std::get_if<Carillon::Rung>(&storedCarillon->value) : nullptr;
        return rung != nullptr && rung->value(ring);
    }

    Carillon carillonOf(int32_t limit) override {
        return Carillon{Carillon::Rung{[limit](int32_t ring) { return ring < limit; }}};
    }

    int32_t board(std::map<std::string, Bell> bells) override {
        int32_t answered = 0;

        for (const auto& [name, bell] : bells) {
            answered += bell(1) ? 1 : 0;
        }

        return answered;
    }

    std::map<int32_t, Bell> towers(int32_t count) override {
        std::map<int32_t, Bell> towers;

        for (int32_t limit = 1; limit <= count; ++limit) {
            towers.emplace(limit, [limit](int32_t ring) { return ring < limit; });
        }

        return towers;
    }

    // C++ reads Dart bells inside a carillon and a map, and hands a Dart ringer C++ bells in both.
    std::string rungBy(std::shared_ptr<Ringer> ringer) override {
        const auto carillonOf = ringer->carillonOf(2);
        const auto* rung = std::get_if<Carillon::Rung>(&carillonOf.value);
        const auto towers = ringer->towers(2);
        const auto rang = ringer->carillon(Carillon{Carillon::Rung{[](int32_t ring) { return ring == 1; }}}) && !ringer->carillon(Carillon{Carillon::Steady{1}});
        const auto boarded = ringer->board({{"odd", [](int32_t ring) { return ring % 2 == 1; }}, {"even", [](int32_t ring) { return ring % 2 == 0; }}});
        const auto carilloned = rung != nullptr && rung->value(1) && !rung->value(2);
        const auto listed = towers.size() == 2 && !towers.at(1)(1) && towers.at(2)(1);
        return std::string(carilloned ? "carillon" : "no carillon") + "," + (rang ? "rung" : "not rung") + "," + (listed ? "towers" : "no towers") + "," + std::to_string(boarded);
    }

    // A Dart ringer calls a C++ round lambda with a Dart bell, and a C++ tower lambda that returns a C++ bell.
    std::string roundedBy(std::shared_ptr<Ringer> ringer) override {
        // clang-format off
        const auto answered = ringer->round(4, [](int32_t rings, Bell bell) {
            int32_t count = 0;

            for (int32_t ring = 1; ring <= rings; ++ring) {
                count += bell(ring) ? 1 : 0;
            }

            return count;
        });
        // clang-format on
        const auto bell = ringer->tower([](int32_t limit) { return [limit](int32_t ring) { return ring < limit; }; });
        return std::to_string(answered) + "," + bell;
    }

    // A Dart ringer takes an absent and a present optional bell.
    std::string listenedBy(std::shared_ptr<Ringer> ringer) override {
        return std::to_string(ringer->listen(4, std::nullopt)) + "," + std::to_string(ringer->listen(4, [](int32_t ring) { return ring % 2 == 0; }));
    }

    // C++ owns the bell a Dart ringer returns, so it rings after the call and through a copy.
    std::string chimedBy(std::shared_ptr<Ringer> ringer) override {
        const auto bell = ringer->chime(2);
        const auto copied = bell;
        return std::string(bell(1) ? "ring" : "quiet") + "," + (copied(2) ? "ring" : "quiet");
    }

    int32_t shine(std::shared_ptr<Torch> torch) override {
        return torch->glow() + torch->beam();
    }

    // A marker of the atlas module casts to the cairn of this module only when its provider advertises it.
    int32_t stonesOf(std::shared_ptr<app::atlas::Marker> marker) override {
        const auto cairn = std::dynamic_pointer_cast<Cairn>(marker);
        return cairn ? cairn->stones() : -1;
    }

    std::shared_ptr<app::atlas::Lens> lens() override {
        return std::make_shared<CppSpyglass>();
    }

    uint32_t brighten(std::span<std::uint8_t> photo, uint8_t amount) override {
        for (auto& pixel : photo) {
            pixel = static_cast<uint8_t>(pixel + amount);
        }

        return static_cast<uint32_t>(photo.size());
    }

    void cover(polyglue::DataRef photo) override {
        storedCover = std::move(photo);
    }

    std::optional<polyglue::DataRef> coverPhoto() override {
        return storedCover;
    }

    void follow(Grew listener) override {
        storedListener = std::move(listener);
    }

    std::optional<Entry> last() override {
        if (storedEntries.empty()) {
            return std::nullopt;
        }

        return storedEntries.back();
    }

    void keep(std::shared_ptr<Reader> reader) override {
        storedReader = std::move(reader);
    }

    std::shared_ptr<Reader> kept() override {
        return storedReader;
    }

    int32_t tell(std::shared_ptr<Reader> reader, std::string title) override {
        const std::vector<std::uint8_t> data{0, 127, 255};
        reader->heard(Entry{std::move(title), std::numeric_limits<int64_t>::min(), std::numeric_limits<uint64_t>::max(), -0.0, data, std::nullopt, Tone::Loud, Marks::Starred | Marks::Shared});
        return 1;
    }

    int64_t stamp() override {
        return std::numeric_limits<int64_t>::max() - 6;
    }

    std::vector<Object> found(std::vector<Object> objects) override {
        std::reverse(objects.begin(), objects.end());
        return objects;
    }

    std::vector<Entry> batch(std::vector<Entry> entries) override {
        return {entries.rbegin(), entries.rend()};
    }

    std::string measure(std::vector<int32_t> sizes, std::vector<double> weights, std::vector<int64_t> ids, std::vector<bool> open, std::vector<std::vector<int32_t>> groups, std::vector<std::optional<std::string>> tags) override {
        std::string text = std::to_string(sizes.size()) + ":" + std::to_string(sizes.back()) + "|" + std::to_string(static_cast<int>(weights.front() * 2)) + "|" + std::to_string(ids.front()) + "|" + (open[0] ? "1" : "0") + (open[1] ? "1" : "0") + "|";

        for (const auto& group : groups) {
            text += std::to_string(group.size());
        }

        for (const auto& tag : tags) {
            text += "|" + tag.value_or("-");
        }

        return text;
    }

    std::vector<uint64_t> scales() override {
        return {std::numeric_limits<uint64_t>::max(), 0};
    }

    Visit postpone(Visit visit) override {
        const auto day = std::chrono::sys_days{visit.day} + std::chrono::days{1};
        visit.day = std::chrono::year_month_day{day};
        visit.start += std::chrono::seconds{1};
        visit.length += std::chrono::minutes{1};
        auto bytes = visit.id.bytes();
        bytes.back() = static_cast<uint8_t>(bytes.back() + 1);
        visit.id = polyglue::Uuid(bytes);
        visit.stops.push_back(static_cast<int32_t>(visit.tags.size()));
        visit.rating = visit.rating.has_value() ? std::optional<float>(*visit.rating / 2) : std::nullopt;
        visit.photo = std::nullopt;
        return visit;
    }

    polyglue::Result<std::vector<Visit>, Tone> book(std::chrono::year_month_day day, polyglue::Result<int64_t, std::string> ticket) override {
        if (!ticket.isSuccess()) {
            return polyglue::Result<std::vector<Visit>, Tone>::failure(ticket.error() == "loud" ? Tone::Loud : Tone::Plain);
        }

        const auto start = std::chrono::sys_time<std::chrono::microseconds>{std::chrono::milliseconds{ticket.value()}};
        Visit visit{polyglue::Uuid{}, day, start, std::chrono::nanoseconds{0}, {}, {}, std::nullopt, std::nullopt};
        return polyglue::Result<std::vector<Visit>, Tone>::success({visit});
    }

    std::vector<Mood> feel(Mood mood) override {
        if (std::holds_alternative<Mood::Score>(mood.value)) {
            mood = Mood{Mood::Score{static_cast<int8_t>(std::get<Mood::Score>(mood.value).value + 1)}};
        }

        return {mood, Mood{Mood::Quiet{}}};
    }

    Page<std::string> titles(EntryPage page) override {
        std::vector<std::string> names;

        for (const auto& entry : page.items) {
            names.push_back(entry.title);
        }

        return Page<std::string>(std::move(names), page.left - 1);
    }

    Desk swap(Desk desk) override {
        if (!desk.spare.has_value()) {
            return desk;
        }

        return Desk{*desk.spare, desk.main};
    }

    Plan stretch(Plan plan) override {
        plan.days.push_back(static_cast<int32_t>(plan.days.size()) + 1);
        plan.budget += 1;
        return plan;
    }

    polyglue::Result<void, std::string> confirm(bool ready) override {
        if (!ready) {
            return polyglue::Result<void, std::string>::failure("not ready");
        }

        return polyglue::Result<void, std::string>::success();
    }

    std::map<std::string, std::set<int64_t>> index(std::set<std::string> tags, std::map<std::string, int64_t> counts, std::map<int32_t, std::vector<Tone>> shelves) override {
        std::map<std::string, std::set<int64_t>> seen;

        for (const auto& tag : tags) {
            seen[tag] = {counts[tag], static_cast<int64_t>(shelves.size())};
        }

        seen["loud"] = {static_cast<int64_t>(shelves[1].size()), std::numeric_limits<int64_t>::min()};
        return seen;
    }

    void remember(polyglue::WeakRef<Journal> journal) override {
        storedRemembered = std::move(journal);
    }

    polyglue::WeakRef<Journal> recall() override {
        return storedRemembered;
    }

    // The Dart spotter receives the weak journal and answers with one, which C++ locks.
    std::string recognize(std::shared_ptr<Spotter> spotter, polyglue::WeakRef<Journal> journal) override {
        return spotter->notice(std::move(journal)).lock() ? "live" : "gone";
    }

    Sighting resight(Sighting sighting) override {
        sighting.name += "!";
        return sighting;
    }

    // The spotter picks one journal of the sighting and redirects the sighting to it, so weak references cross into Dart and back.
    Sighting relaySighting(std::shared_ptr<Spotter> spotter, Sighting sighting) override {
        auto picked = spotter->pickSighted(sighting);
        return spotter->redirect(std::move(picked), std::move(sighting));
    }

    Crowd regroup(Crowd crowd) override {
        std::reverse(crowd.members.begin(), crowd.members.end());
        return crowd;
    }

    Crowd relayCrowd(std::shared_ptr<Spotter> spotter, Crowd crowd) override {
        return spotter->regroup(std::move(crowd));
    }

    // The Dart spotter reverses the line, keeps the rooms that start with a vowel and names the first journal, and C++ answers with the ones it still reaches.
    std::vector<polyglue::WeakRef<Journal>> roster(std::shared_ptr<Spotter> spotter, std::vector<polyglue::WeakRef<Journal>> journals, std::map<std::string, polyglue::WeakRef<Journal>> named) override {
        auto lined = spotter->line(journals);
        const auto kept = spotter->rooms(std::move(named));
        const auto first = spotter->first(std::move(journals));
        std::vector<polyglue::WeakRef<Journal>> reached;

        if (first.isSuccess() && first.value().lock()) {
            reached.push_back(first.value());
        }

        for (auto& journal : lined) {
            if (journal.lock()) {
                reached.push_back(std::move(journal));
            }
        }

        for (const auto& [name, journal] : kept) {
            if (journal.lock()) {
                reached.push_back(journal);
            }
        }

        return reached;
    }

    polyglue::Result<polyglue::WeakRef<Journal>, std::string> occupant(std::map<std::string, polyglue::WeakRef<Journal>> named, std::string name) override {
        const auto found = named.find(name);

        if (found == named.end() || !found->second.lock()) {
            return polyglue::Result<polyglue::WeakRef<Journal>, std::string>::failure(name + " is empty");
        }

        return polyglue::Result<polyglue::WeakRef<Journal>, std::string>::success(found->second);
    }

   private:
    std::optional<Peal> storedPeal;
    std::optional<Carillon> storedCarillon;
    std::string storedOwner;
    std::vector<Entry> storedEntries;
    std::shared_ptr<Reader> storedReader;
    Grew storedListener;
    std::optional<polyglue::DataRef> storedCover;
    polyglue::WeakRef<Journal> storedRemembered;
};

}  // namespace app::journal

#endif
