#ifndef POLYGLUE_EXAMPLE_CPP_SHELTER_HPP
#define POLYGLUE_EXAMPLE_CPP_SHELTER_HPP

#include <algorithm>
#include <atomic>
#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <polyglue/data-ref.hpp>
#include <polyglue/runtime-error.hpp>
#include <polyglue/status.hpp>
#include <polyglue/weak-ref.hpp>
#include <span>
#include <string>
#include <string_view>
#include <thread>
#include <utility>
#include <vector>

#include "cpp-night-feeder.hpp"
#include "shelter.hpp"

namespace app::shelter {

// A C++ dog that Kotlin reaches through every interface it inherits.
class CppDog final : public Dog {
   public:
    explicit CppDog(std::string name) : storedName(std::move(name)) {}

    std::string name() override {
        return storedName;
    }

    std::string name(bool formal) override {
        return formal ? "Sir " + storedName : storedName;
    }

    int32_t legs() override {
        return 4;
    }

    std::string bark(int32_t times) override {
        std::string text;

        for (int32_t index = 0; index < times; ++index) {
            text += index == 0 ? "woof" : " woof";
        }

        return text;
    }

   private:
    std::string storedName;
};

// A C++ object that only offers the root interface, so a cast to a derived interface finds nothing.
class CppTag final : public Resident {
   public:
    explicit CppTag(std::string name) : storedName(std::move(name)) {}

    std::string name() override {
        return storedName;
    }

   private:
    std::string storedName;
};

// Calls animals through their base interfaces, hands out C++ animals as the root interface, and produces streams from worker threads that wait for demand.
class CppShelter final : public Shelter {
   public:
    using Walks = decltype(std::declval<Shelter&>().walks(0));
    using Refusals = decltype(std::declval<Shelter&>().refusals());
    using Tags = decltype(std::declval<Shelter&>().tags(0));
    using Photos = decltype(std::declval<Shelter&>().photos(0));
    using Members = decltype(std::declval<Shelter&>().members(std::declval<Crowd>()));
    using Crowds = decltype(std::declval<Shelter&>().crowds(std::declval<Crowd>()));

    CppShelter() noexcept {
        ++storedAlive;
    }

    CppShelter(const CppShelter&) = delete;
    CppShelter& operator=(const CppShelter&) = delete;

    ~CppShelter() override {
        for (auto& worker : workers) {
            worker.join();
        }

        --storedAlive;
    }

    // The shelters that are still alive, so a check can prove that Kotlin released the last reference to one.
    static std::int32_t alive() noexcept {
        return storedAlive.load();
    }

    // The walk producers still running, so a check can prove that a stream Kotlin dropped without collecting it released its source and stopped its producer.
    static std::int32_t walking() noexcept {
        return storedWalking.load();
    }

    std::string describe(std::shared_ptr<Animal> animal) override {
        return animal->name() + " has " + std::to_string(animal->legs()) + " legs";
    }

    Album file(Album album) override {
        return album;
    }

    Search search(Album album) override {
        if (album.pictures.empty()) {
            return Search{Search::Nothing{}};
        }

        return Search{Search::Pictures{std::move(album.pictures)}};
    }

    std::string title(std::shared_ptr<Dog> dog) override {
        return dog->name(true);
    }

    std::shared_ptr<Resident> admit(std::string name, bool dog) override {
        if (dog) {
            return std::make_shared<CppDog>(std::move(name));
        }

        return std::make_shared<CppTag>(std::move(name));
    }

    bool isDog(std::shared_ptr<Resident> resident) override {
        return Dog::cast(resident) != nullptr;
    }

    bool isNightFeeder(std::shared_ptr<Feeder> feeder) override {
        return NightFeeder::cast(feeder) != nullptr;
    }

    std::shared_ptr<NightFeeder> nightFeeder() override {
        return NightFeeder::wrap(std::make_shared<CppNightFeeder>());
    }

    bool isAviary(std::shared_ptr<Resident> resident) override {
        return Aviary::cast(resident) != nullptr;
    }

    VisitPage visits(int32_t count) override {
        std::vector<Visit> items;

        for (int32_t index = 0; index < count; ++index) {
            items.push_back(Visit{"visit " + std::to_string(index), 10 * (index + 1)});
        }

        return VisitPage(std::move(items), count);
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

    // A successful score gains one point and a successful note an exclamation mark, while each failure passes through unchanged and the history reverses.
    Verdict review(Verdict verdict) override {
        using Score = polyglue::Result<int32_t, Refusal>;
        using Note = polyglue::Result<std::string, Visit>;
        const auto points = verdict.points.isSuccess() ? Score::success(verdict.points.value() + 1) : verdict.points;
        const auto note = verdict.note.isSuccess() ? Note::success(verdict.note.value() + "!") : verdict.note;
        std::ranges::reverse(verdict.history);
        return Verdict{points, note, std::move(verdict.history), std::move(verdict.pending)};
    }

    std::vector<polyglue::Result<int64_t, Refusal>> repeat(std::optional<polyglue::Result<int64_t, Refusal>> step) override {
        if (!step.has_value()) {
            return {};
        }

        return {*step, *step};
    }

    std::optional<polyglue::Result<int32_t, Refusal>> pick(std::optional<polyglue::Result<int32_t, Refusal>> score) override {
        if (!score.has_value() || !score->isSuccess()) {
            return score;
        }

        return polyglue::Result<int32_t, Refusal>::success(score->value() * 2);
    }

    std::string settle(polyglue::Result<void, Visit> done) override {
        return done.isSuccess() ? "done" : done.error().name;
    }

    Verdict ask(std::shared_ptr<Walker> walker, Verdict verdict) override {
        return walker->judge(std::move(verdict), polyglue::Result<void, Visit>::failure(Visit{"rain", 7}));
    }

    // The dogs reverse, a pack without spares keeps its dogs as spares, and the first dog is picked, or an empty pack is full.
    Pack regroup(Pack pack) override {
        using Picked = polyglue::Result<std::vector<std::shared_ptr<Dog>>, Refusal>;
        auto spare = pack.spare.has_value() ? std::nullopt : std::optional(pack.dogs);
        auto picked = pack.dogs.empty() ? Picked::failure(Refusal::Full) : Picked::success({pack.dogs.front()});
        std::ranges::reverse(pack.dogs);
        return Pack{std::move(pack.dogs), std::move(spare), std::move(picked)};
    }

    Pack herd(std::shared_ptr<Walker> walker, Pack pack) override {
        return walker->gather(std::move(pack));
    }

    // Reverses the collars and adds one for a C++ dog, so a list of records carries both lent and new references.
    std::vector<Collar> collars(std::vector<Collar> collars) override {
        std::ranges::reverse(collars);
        collars.push_back(Collar{std::make_shared<CppDog>("bo"), "green"});
        return collars;
    }

    // The collars reverse, and a leash without spares keeps its collars as spares.
    Leash leash(Leash leash) override {
        auto spare = leash.spare.has_value() ? std::nullopt : std::optional(leash.collars);
        std::ranges::reverse(leash.collars);
        return Leash{std::move(leash.collars), std::move(spare)};
    }

    // Reverses the days and adds an empty one, so nested lists of records cross both ways.
    std::vector<std::vector<Visit>> rounds(std::vector<std::vector<Visit>> days) override {
        std::ranges::reverse(days);
        days.emplace_back();
        return days;
    }

    // Reverses each team and adds a team of one C++ dog, so nested lists of references cross both ways.
    std::vector<std::vector<std::shared_ptr<Dog>>> teams(std::vector<std::vector<std::shared_ptr<Dog>>> teams) override {
        for (auto& team : teams) {
            std::ranges::reverse(team);
        }

        teams.push_back({std::make_shared<CppDog>("bo")});
        return teams;
    }

    // Turns a held dog into a tagged collar and a tagged collar into its held dog, so variant cases carry references both ways.
    Spot swap(Spot spot) override {
        if (const auto* held = std::get_if<Spot::Held>(&spot.value)) {
            return Spot{Spot::Tagged{Collar{held->value, "swapped"}}};
        }

        if (const auto* tagged = std::get_if<Spot::Tagged>(&spot.value)) {
            return Spot{Spot::Held{tagged->value.dog}};
        }

        // A pack lets its last dog stray, and a stray dog joins a C++ dog in a new pack.
        if (const auto* pack = std::get_if<Spot::Pack>(&spot.value)) {
            return pack->value.empty() ? Spot{Spot::Stray{std::nullopt}} : Spot{Spot::Stray{pack->value.back()}};
        }

        if (const auto* stray = std::get_if<Spot::Stray>(&spot.value)) {
            auto dogs = stray->value.has_value() ? std::vector<std::shared_ptr<Dog>>{*stray->value} : std::vector<std::shared_ptr<Dog>>{};
            dogs.push_back(std::make_shared<CppDog>("bo"));
            return Spot{Spot::Pack{std::move(dogs)}};
        }

        // A board becomes one tier of its values, and tiers become a board keyed by position.
        if (const auto* board = std::get_if<Spot::Board>(&spot.value)) {
            std::vector<std::shared_ptr<Dog>> tier;

            for (const auto& [key, item] : board->value) {
                tier.push_back(item);
            }

            return Spot{Spot::Tiers{{std::move(tier)}}};
        }

        if (const auto* tiers = std::get_if<Spot::Tiers>(&spot.value)) {
            std::map<std::string, std::shared_ptr<Dog>> keyed;

            for (const auto& tier : tiers->value) {
                for (const auto& item : tier) {
                    keyed.emplace(std::to_string(keyed.size()), item);
                }
            }

            return Spot{Spot::Board{std::move(keyed)}};
        }

        // A blob comes back as it is, so its shared bytes cross both ways.
        if (std::holds_alternative<Spot::Blob>(spot.value)) {
            return spot;
        }

        // A picked value comes back as it is, and a failure comes back with a C++ note.
        if (const auto* pick = std::get_if<Spot::Pick>(&spot.value)) {
            if (pick->value.isSuccess()) {
                return Spot{*pick};
            }

            return Spot{Spot::Pick{polyglue::Result<std::shared_ptr<Dog>, std::string>::failure(pick->value.error() + " in C++")}};
        }

        return Spot{Spot::Held{std::make_shared<CppDog>("bo")}};
    }

    // Hands a Kotlin walker a spot that holds a C++ dog and names the dog and tag of the collar it returns.
    // Lends a Kotlin retoucher views of a photo, pins a shared photo with it and reads the photo it prints, so buffers reach a Kotlin implementation and come back.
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

    // Lends a Kotlin lambda a photo to tint and a shared negative, and reads the print it returns, so buffers reach a Kotlin callback and come back.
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

    // Hands a Kotlin retoucher and a Kotlin lambda a proof that holds a shared photo, and reads the proofs they return, so a DataRef inside a record reaches Kotlin and comes back.
    std::string frame(std::shared_ptr<Retoucher> retoucher, Mount mount) override {
        const std::vector<std::uint8_t> photo{5, 6};
        const auto framed = retoucher->frame(Proof{polyglue::DataRef::copy(photo), "dawn"});
        const auto mounted = mount(Proof{polyglue::DataRef::copy(photo), "dusk"});
        return describe(framed) + "|" + describe(mounted);
    }

    // Hands a Kotlin retoucher a list, an optional and a result that hold shared photos, and reads what it returns, so a DataRef inside a collection reaches Kotlin and comes back.
    std::string collect(std::shared_ptr<Retoucher> retoucher) override {
        std::string result;
        const std::vector<std::uint8_t> first{1};
        const std::vector<std::uint8_t> second{2};
        const std::vector<std::uint8_t> extra{3};

        for (const auto& gathered : retoucher->gather({polyglue::DataRef::copy(first), polyglue::DataRef::copy(second)}, polyglue::DataRef::copy(extra))) {
            result += bytes(gathered);
        }

        const auto chosen = retoucher->choose(polyglue::DataRef::copy(extra));
        return result + "|" + (chosen.isSuccess() ? bytes(chosen.value()) : chosen.error());
    }

    // Hands a Kotlin retoucher an album of shared photos and reads the album it returns, so a DataRef inside a map reaches Kotlin and comes back.
    std::string catalog(std::shared_ptr<Retoucher> retoucher) override {
        const std::vector<std::uint8_t> dawn{5};
        const std::vector<std::uint8_t> dusk{6};
        std::string result;

        for (const auto& [name, photo] : retoucher->shelve({{"dawn", polyglue::DataRef::copy(dawn)}, {"dusk", polyglue::DataRef::copy(dusk)}})) {
            result += (result.empty() ? "" : "|") + name + ":" + bytes(photo);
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
    polyglue::Result<polyglue::DataRef, std::string> choosePhoto(std::optional<polyglue::DataRef> photo) override {
        if (!photo) {
            return polyglue::Result<polyglue::DataRef, std::string>::failure("missing");
        }

        return polyglue::Result<polyglue::DataRef, std::string>::success(std::move(*photo));
    }

    std::string walkSpot(std::shared_ptr<Walker> walker) override {
        const auto placed = walker->place(Spot{Spot::Held{std::make_shared<CppDog>("rex")}});
        const auto* tagged = std::get_if<Spot::Tagged>(&placed.value);
        const auto strayed = walker->place(Spot{Spot::Pack{{std::make_shared<CppDog>("ace"), std::make_shared<CppDog>("max")}}});
        const auto* stray = std::get_if<Spot::Stray>(&strayed.value);
        const auto strayName = stray == nullptr || !stray->value.has_value() ? std::string{} : (*stray->value)->name();
        return tagged == nullptr ? "" : tagged->value.dog->name() + ":" + tagged->value.tag + "|" + strayName;
    }

    // Keeps every run and adds a C++ dog in the east run, so a map carries both lent and new references.
    std::map<std::string, std::shared_ptr<Dog>> runs(std::map<std::string, std::shared_ptr<Dog>> runs) override {
        runs.emplace("east", std::make_shared<CppDog>("bo"));
        return runs;
    }

    // Hands a Kotlin walker a yard with one C++ dog and joins the runs and dogs of the yard it returns.
    std::string walkYard(std::shared_ptr<Walker> walker) override {
        const auto fenced = walker->fence(Yard{{{"north", std::make_shared<CppDog>("rex")}}});
        std::string names;

        for (const auto& [run, dog] : fenced.runs) {
            const auto entry = run + ":" + dog->name();
            names += names.empty() ? entry : "," + entry;
        }

        return names;
    }

    // Hands a Kotlin walker a leash with one C++ dog and joins the dogs and tags of the collars and spares it returns.
    std::string walkLeash(std::shared_ptr<Walker> walker) override {
        const auto tied = walker->tie(Leash{{Collar{std::make_shared<CppDog>("rex"), "red"}}, std::nullopt});

        if (!tied.spare.has_value()) {
            return "";
        }

        std::string names;

        for (const auto* collars : {&tied.collars, &tied.spare.value()}) {
            std::string group;

            for (const auto& collar : *collars) {
                const auto entry = collar.dog->name() + ":" + collar.tag;
                group += group.empty() ? entry : "," + entry;
            }

            names += names.empty() ? group : "|" + group;
        }

        return names;
    }

    int32_t tally(Page<std::string> names) override {
        int32_t letters = 0;

        for (const auto& name : names.items) {
            letters += static_cast<int32_t>(name.size());
        }

        return letters + names.total;
    }

    Walks walks(int32_t count) override {
        auto [producer, source] = Walks::create(2);

        ++storedWalking;

        workers.emplace_back([count, producer = std::move(producer)]() mutable {
            for (int32_t index = 0; index < count; ++index) {
                if (producer.send(Visit{"walk " + std::to_string(index), index}) != polyglue::Status::Ok) {
                    --storedWalking;
                    return;
                }
            }

            (void)producer.end();
            --storedWalking;
        });

        return std::move(source);
    }

    Refusals refusals() override {
        auto [producer, source] = Refusals::create();
        (void)producer.fail(polyglue::Status::ProviderFailed, "The shelter refuses new walks");
        return std::move(source);
    }

    // Each item is a reference to a new C++ tag, which the reader keeps.
    Tags tags(int32_t count) override {
        auto [producer, source] = Tags::create(2);

        workers.emplace_back([count, producer = std::move(producer)]() mutable {
            for (int32_t index = 0; index < count; ++index) {
                if (producer.send(std::make_shared<CppTag>("tag " + std::to_string(index))) != polyglue::Status::Ok) {
                    return;
                }
            }

            (void)producer.end();
        });

        return std::move(source);
    }

    // Each item owns its own shared bytes, filled with its index.
    Photos photos(int32_t count) override {
        auto [producer, source] = Photos::create(2);

        workers.emplace_back([count, producer = std::move(producer)]() mutable {
            for (int32_t index = 0; index < count; ++index) {
                const std::vector<std::uint8_t> bytes(static_cast<std::size_t>(index + 1), static_cast<std::uint8_t>(index));

                if (producer.send(polyglue::DataRef::copy(bytes)) != polyglue::Status::Ok) {
                    return;
                }
            }

            (void)producer.end();
        });

        return std::move(source);
    }

    // Joins the names of the residents a Kotlin flow produces, which are Kotlin and C++ objects.
    std::string names(std::shared_ptr<Walker> walker) override {
        auto subscription = walker->residents().subscribe();
        std::string names;

        while (const auto resident = subscription.next()) {
            names += (names.empty() ? "" : ",") + (*resident)->name();
        }

        return names;
    }

    // Adds the sizes of the shared buffers a Kotlin flow produces.
    int64_t sizes(std::shared_ptr<Walker> walker) override {
        auto subscription = walker->photos().subscribe();
        int64_t total = 0;

        while (const auto photo = subscription.next()) {
            total += static_cast<int64_t>(photo->size());
        }

        return total;
    }

    // Adds the minutes of the visits a Kotlin flow produces, in order.
    int32_t follow(std::shared_ptr<Walker> walker) override {
        auto subscription = walker->visits(4).subscribe();
        int32_t minutes = 0;

        while (const auto visit = subscription.next()) {
            minutes = minutes * 10 + visit->minutes;
        }

        return minutes;
    }

    std::string roll(std::shared_ptr<Walker> walker) override {
        auto subscription = walker->names().subscribe();
        std::string names;

        while (const auto name = subscription.next()) {
            names += "[" + *name + "]";
        }

        return names;
    }

    // Returns the status of a Kotlin flow that throws after one item, or -1 when its message did not reach C++.
    int32_t trip(std::shared_ptr<Walker> walker) override {
        auto subscription = walker->failing().subscribe();

        try {
            while (subscription.next()) {
            }

            return 0;
        } catch (const polyglue::RuntimeError& error) {
            const auto explained = std::string_view(error.what()) == "The walker tripped" && error.details().phase() == "provider";
            return explained ? static_cast<int32_t>(error.status()) : -1;
        }
    }

    // Reads two items of an endless Kotlin flow, then cancels it.
    int64_t stopEarly(std::shared_ptr<Walker> walker) override {
        auto subscription = walker->endless().subscribe();
        const auto first = subscription.next();
        const auto second = subscription.next();
        subscription.cancel();
        return first.value_or(0) + second.value_or(0);
    }

    void remember(polyglue::WeakRef<Resident> resident) override {
        storedRemembered = std::move(resident);
    }

    polyglue::WeakRef<Resident> recall() override {
        return storedRemembered;
    }

    // The Kotlin retoucher receives the weak resident and answers with one, which C++ locks.
    std::string recognize(std::shared_ptr<Retoucher> retoucher, polyglue::WeakRef<Resident> resident) override {
        const auto noticed = retoucher->notice(std::move(resident)).lock();
        return noticed ? noticed->name() : "gone";
    }

    Sighting resight(Sighting sighting) override {
        sighting.name += "!";
        return sighting;
    }

    // The retoucher picks one resident of the sighting and redirects the sighting to it, so weak references cross into Kotlin and back.
    Sighting relaySighting(std::shared_ptr<Retoucher> retoucher, Sighting sighting) override {
        auto picked = retoucher->pickSighted(sighting);
        return retoucher->redirect(std::move(picked), std::move(sighting));
    }

    Crowd regroup(Crowd crowd) override {
        std::reverse(crowd.members.begin(), crowd.members.end());
        return crowd;
    }

    Crowd relayCrowd(std::shared_ptr<Retoucher> retoucher, Crowd crowd) override {
        return retoucher->regroup(std::move(crowd));
    }

    Members members(Crowd crowd) override {
        auto [producer, source] = Members::create(2);

        workers.emplace_back([members = std::move(crowd.members), producer = std::move(producer)]() mutable {
            for (auto& member : members) {
                if (producer.send(std::move(member)) != polyglue::Status::Ok) {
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
            for (int32_t index = 0; index < 2; ++index) {
                if (producer.send(crowd) != polyglue::Status::Ok) {
                    return;
                }
            }

            (void)producer.end();
        });

        return std::move(source);
    }

    std::vector<polyglue::WeakRef<Resident>> relayMembers(std::shared_ptr<Retoucher> retoucher, Crowd crowd) override {
        std::vector<polyglue::WeakRef<Resident>> members;
        auto streamed = retoucher->members(crowd).subscribe();

        while (auto member = streamed.next()) {
            members.push_back(std::move(*member));
        }

        auto crowds = retoucher->crowds(std::move(crowd)).subscribe();

        while (auto item = crowds.next()) {
            members.insert(members.end(), item->members.begin(), item->members.end());
        }

        return members;
    }

    // The Kotlin retoucher reverses the line, keeps the rooms that start with a vowel and names the first resident, and C++ answers with the ones it still reaches.
    std::vector<polyglue::WeakRef<Resident>> roster(std::shared_ptr<Retoucher> retoucher, std::vector<polyglue::WeakRef<Resident>> residents, std::map<std::string, polyglue::WeakRef<Resident>> rooms) override {
        auto lined = retoucher->line(residents);
        const auto kept = retoucher->rooms(std::move(rooms));
        const auto first = retoucher->first(std::move(residents));
        std::vector<polyglue::WeakRef<Resident>> reached;

        if (first.isSuccess() && first.value().lock()) {
            reached.push_back(first.value());
        }

        for (auto& resident : lined) {
            if (resident.lock()) {
                reached.push_back(std::move(resident));
            }
        }

        for (const auto& [room, resident] : kept) {
            if (resident.lock()) {
                reached.push_back(resident);
            }
        }

        return reached;
    }

    polyglue::Result<polyglue::WeakRef<Resident>, std::string> occupant(std::map<std::string, polyglue::WeakRef<Resident>> rooms, std::string room) override {
        const auto found = rooms.find(room);

        if (found == rooms.end() || !found->second.lock()) {
            return polyglue::Result<polyglue::WeakRef<Resident>, std::string>::failure(room + " is empty");
        }

        return polyglue::Result<polyglue::WeakRef<Resident>, std::string>::success(found->second);
    }

   private:
    // The caption of a proof followed by the bytes of its photo.
    static std::string describe(const Proof& proof) {
        return proof.caption + ":" + bytes(proof.photo);
    }

    // The bytes of a shared photo as decimal digits.
    static std::string bytes(const polyglue::DataRef& photo) {
        std::string result;
        // clang-format off
        photo.read([&](std::span<const std::uint8_t> view) {
            for (const auto byte : view) {
                result += std::to_string(byte);
            }
        });
        // clang-format on
        return result;
    }

    std::vector<std::thread> workers;
    polyglue::WeakRef<Resident> storedRemembered;
    static inline std::atomic<std::int32_t> storedAlive{0};
    static inline std::atomic<std::int32_t> storedWalking{0};
};

// Checks declared tokens: a cancelled token never reaches checkup, treat keeps one start pending until its token cancels, and ask lends its token to a Kotlin watch.
class CppClinic final : public Clinic::Provider {
   public:
    using Rounds = decltype(std::declval<Walker&>().names());
    using Prints = decltype(std::declval<Groomer&>().proofs(0).get());

    CppClinic() noexcept {
        ++storedOpened;
    }

    CppClinic(const CppClinic&) = delete;
    CppClinic& operator=(const CppClinic&) = delete;

    ~CppClinic() override {
        for (auto& worker : workers) {
            worker.join();
        }
    }

    // The clinics C++ has opened, so a check can prove that shared() opens one clinic and create() opens a new one each time.
    static std::int32_t opened() noexcept {
        return storedOpened.load();
    }

    std::string checkup(std::string name, polyglue::CancellationToken cancellation) override {
        return cancellation.requested() ? "late " + name : "checked " + name;
    }

    void treat(std::string name, polyglue::CancellationToken cancellation, polyglue::Completion<std::string> completion) override {
        if (name != "slow") {
            (void)completion.complete("treated " + name);
            return;
        }

        token.emplace(std::move(cancellation));
        pending.emplace(std::move(completion));
    }

    // Completes with a slice of the photo Kotlin passed, which shares its bytes.
    void develop(polyglue::DataRef photo, polyglue::Completion<polyglue::DataRef> completion) override {
        (void)completion.complete(photo.slice(1, photo.size() - 1));
    }

    bool waiting() override {
        return pending.has_value();
    }

    void drop() override {
        if (pending) {
            (void)pending->complete(std::string("dropped"));
        }

        pending.reset();
        token.reset();
    }

    bool ask(std::shared_ptr<Watch> watch, polyglue::CancellationToken cancellation) override {
        return watch->stopped(cancellation);
    }

    void noticeLater(polyglue::WeakRef<Resident> resident, polyglue::Completion<polyglue::WeakRef<Resident>> completion) override {
        (void)completion.complete(std::move(resident));
    }

    void regroupLater(polyglue::WeakRef<Resident> lead, Crowd crowd, polyglue::Completion<Crowd> completion) override {
        std::reverse(crowd.members.begin(), crowd.members.end());
        crowd.lead = polyglue::Result<polyglue::WeakRef<Resident>, std::string>::success(std::move(lead));
        (void)completion.complete(std::move(crowd));
    }

    // Starts the async operation of the Kotlin retoucher here, and a worker thread waits for its answer, so the caller's thread stays free to run it.
    void relayLater(std::shared_ptr<Retoucher> retoucher, polyglue::WeakRef<Resident> lead, Crowd crowd, polyglue::Completion<Crowd> completion) override {
        auto regrouped = retoucher->regroupLater(std::move(lead), std::move(crowd));

        workers.emplace_back([regrouped = std::move(regrouped), completion = std::move(completion)]() mutable {
            (void)completion.complete(regrouped.get());
        });
    }

    // Completes with a stream whose rounds a worker thread sends as Kotlin asks for them.
    // The ranking puts the verdict's points first and the scores after them in reverse order.
    void leash(std::vector<Collar> collars, polyglue::Completion<std::optional<Collar>> completion) override {
        (void)completion.complete(collars.empty() ? std::optional<Collar>() : std::optional<Collar>(collars.back()));
    }

    void album(Proof proof, polyglue::Completion<std::vector<Proof>> completion) override {
        Proof copy{proof.photo.slice(1, proof.photo.size() - 1), proof.caption + " copy"};
        (void)completion.complete(std::vector<Proof>{std::move(proof), std::move(copy)});
    }

    void rank(Verdict verdict, std::vector<polyglue::Result<int32_t, Refusal>> scores, polyglue::Completion<std::vector<polyglue::Result<int32_t, Refusal>>> completion) override {
        std::ranges::reverse(scores);
        scores.insert(scores.begin(), verdict.points);
        (void)completion.complete(std::move(scores));
    }

    void rounds(int32_t count, polyglue::Completion<Rounds> completion) override {
        auto [producer, source] = Rounds::create(2);

        workers.emplace_back([count, producer = std::move(producer)]() mutable {
            for (int32_t index = 0; index < count; ++index) {
                if (producer.send("round " + std::to_string(index)) != polyglue::Status::Ok) {
                    return;
                }
            }

            (void)producer.end();
        });

        (void)completion.complete(std::move(source));
    }

    void walk(int32_t laps, Lap lap, polyglue::Completion<int32_t> completion) override {
        workers.emplace_back([laps, lap = std::move(lap), completion = std::move(completion)]() mutable {
            int32_t walked = 0;

            while (walked < laps && lap(walked + 1)) {
                ++walked;
            }

            (void)completion.complete(walked);
        });
    }

    int32_t walk(Walk walk) override {
        const int32_t accepted = (walk.lap(1) ? 1 : 0) + (walk.spare && (*walk.spare)(1) ? 1 : 0);
        storedWalk = std::move(walk);
        return accepted;
    }

    bool rewalk(int32_t lap) override { return storedWalk && storedWalk->lap(lap); }

    Walk route(int32_t limit) override {
        return Walk{"route", [limit](int32_t lap) { return lap < limit; }, [](int32_t lap) { return lap == 1; }};
    }

    int32_t stride(Stride stride) override {
        int32_t accepted = 0;

        if (const auto* steady = std::get_if<Stride::Steady>(&stride.value)) {
            accepted = steady->value;
        } else if (const auto* paced = std::get_if<Stride::Paced>(&stride.value)) {
            accepted = paced->value(1) ? 1 : 0;
        } else if (const auto* spare = std::get_if<Stride::Spare>(&stride.value)) {
            accepted = spare->value && (*spare->value)(1) ? 1 : 0;
        } else if (const auto* many = std::get_if<Stride::Many>(&stride.value)) {
            accepted = tally(many->value);
        }

        storedStride = std::move(stride);
        return accepted;
    }

    bool restride(int32_t lap) override {
        const auto* paced = storedStride ? std::get_if<Stride::Paced>(&storedStride->value) : nullptr;
        return paced != nullptr && paced->value(lap);
    }

    Stride strideOf(int32_t limit) override {
        return Stride{Stride::Paced{[limit](int32_t lap) { return lap < limit; }}};
    }

    int32_t board(std::map<std::string, Lap> laps) override {
        int32_t accepted = 0;

        for (const auto& [name, lap] : laps) {
            accepted += lap(1) ? 1 : 0;
        }

        return accepted;
    }

    std::map<int32_t, Lap> boards(int32_t count) override {
        std::map<int32_t, Lap> boards;

        for (int32_t limit = 1; limit <= count; ++limit) {
            boards.emplace(limit, [limit](int32_t lap) { return lap < limit; });
        }

        return boards;
    }

    int32_t tally(std::vector<Lap> laps) override {
        int32_t accepted = 0;

        for (const auto& lap : laps) {
            accepted += lap(1) ? 1 : 0;
        }

        return accepted;
    }

    std::vector<Lap> limits(int32_t count) override {
        std::vector<Lap> limits;

        for (int32_t limit = 1; limit <= count; ++limit) {
            limits.push_back([limit](int32_t lap) { return lap < limit; });
        }

        return limits;
    }

    std::optional<Lap> spare(int32_t limit) override {
        if (limit <= 0) {
            return std::nullopt;
        }

        return [limit](int32_t lap) { return lap < limit; };
    }

    polyglue::Result<Lap, Refusal> attempt(int32_t limit) override {
        if (limit <= 0) {
            return polyglue::Result<Lap, Refusal>::failure(Refusal::Full);
        }

        return polyglue::Result<Lap, Refusal>::success([limit](int32_t lap) { return lap < limit; });
    }

    int32_t course(int32_t laps, Course course) override {
        return course(laps, [](int32_t lap) { return lap != 2; });
    }

    std::string coach(Coach coach) override {
        const auto lap = coach(2);
        return std::string(lap(1) ? "go" : "stop") + "," + (lap(2) ? "go" : "stop");
    }

    int32_t maybe(int32_t laps, std::optional<Lap> lap) override {
        if (!lap) {
            return -1;
        }

        int32_t accepted = 0;

        for (int32_t index = 1; index <= laps; ++index) {
            accepted += (*lap)(index) ? 1 : 0;
        }

        return accepted;
    }

    Lap pacer(int32_t limit) override {
        return [limit](int32_t lap) { return lap < limit; };
    }

    // A one-shot lap admits one call, so the second call reports InvalidState.
    bool lapOnce(Lap lap) override {
        const auto first = lap(1);

        try {
            (void)lap(2);
            return false;
        } catch (const polyglue::RuntimeError& error) {
            return first && error.status() == polyglue::Status::InvalidState;
        }
    }

    bool examine(std::string name, Inspect inspect) override {
        return inspect(std::make_shared<CppDog>(std::move(name)));
    }

    std::string fetchWith(Fetch fetch) override {
        return fetch("rex")->name(true);
    }

    void prints(int32_t count, polyglue::Completion<Prints> completion) override {
        auto [producer, source] = Prints::create(2);

        workers.emplace_back([count, producer = std::move(producer)]() mutable {
            for (int32_t index = 0; index < count; ++index) {
                const std::vector<std::uint8_t> bytes{static_cast<std::uint8_t>(index), 9};
                auto photo = polyglue::DataRef::copy(bytes);

                if (producer.send(Proof{photo, "print " + std::to_string(index)}) != polyglue::Status::Ok) {
                    return;
                }
            }

            (void)producer.end();
        });

        (void)completion.complete(std::move(source));
    }

    void pacing(int32_t limit, polyglue::Completion<Lap> completion) override { (void)completion.complete(pacer(limit)); }

    // The lap works once until the operation completes, so a second call from the worker reports InvalidState.
    void lapLater(Lap lap, polyglue::Completion<bool> completion) override {
        workers.emplace_back([lap = std::move(lap), completion = std::move(completion)]() mutable {
            const auto first = lap(1);

            try {
                (void)lap(2);
                (void)completion.complete(false);
            } catch (const polyglue::RuntimeError& error) {
                (void)completion.complete(first && error.status() == polyglue::Status::InvalidState);
            }
        });
    }

    void listen(int32_t laps, std::optional<Lap> lap, polyglue::Completion<int32_t> completion) override {
        workers.emplace_back([this, laps, lap = std::move(lap), completion = std::move(completion)]() mutable { (void)completion.complete(maybe(laps, std::move(lap))); });
    }

    void queue(Walk walk, polyglue::Completion<bool> completion) override {
        const auto first = walk.lap(1);
        storedWalk = std::move(walk);
        (void)completion.complete(first);
    }

   private:
    std::optional<Walk> storedWalk;
    std::optional<Stride> storedStride;
    std::vector<std::thread> workers;
    std::optional<polyglue::CancellationToken> token;
    std::optional<polyglue::Completion<std::string>> pending;
    static inline std::atomic<std::int32_t> storedOpened{0};
};

}  // namespace app::shelter

#endif
