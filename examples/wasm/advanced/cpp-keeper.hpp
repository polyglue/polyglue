#ifndef APP_ADVANCED_CPP_KEEPER_HPP
#define APP_ADVANCED_CPP_KEEPER_HPP

#include <advanced/Animal.hpp>
#include <advanced/Aviary.hpp>
#include <advanced/Collar.hpp>
#include <advanced/Dog.hpp>
#include <advanced/Feed.hpp>
#include <advanced/Fencer.hpp>
#include <advanced/Groomer.hpp>
#include <advanced/Keeper.hpp>
#include <advanced/Lantern.hpp>
#include <advanced/Leash.hpp>
#include <advanced/Pack.hpp>
#include <advanced/Page.hpp>
#include <advanced/Refusal.hpp>
#include <advanced/Resident.hpp>
#include <advanced/Spot.hpp>
#include <advanced/StormLantern.hpp>
#include <advanced/Tag.hpp>
#include <advanced/Walker.hpp>
#include <advanced/Yard.hpp>
#include <algorithm>
#include <cstdint>
#include <map>
#include <memory>
#include <numeric>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "cpp-dog.hpp"
#include "cpp-storm-lantern.hpp"
#include "stream-pump.hpp"

namespace app::advanced::fixture {

class CppKeeper final : public Keeper {
   public:
    std::shared_ptr<Resident> adopt() override {
        return std::make_shared<CppDog>();
    }

    std::string describe(std::shared_ptr<Animal> animal) override {
        return animal->name() + " has " + std::to_string(animal->legs()) + " legs";
    }

    bool isStormLantern(std::shared_ptr<Lantern> lantern) override {
        return std::dynamic_pointer_cast<StormLantern>(lantern) != nullptr;
    }

    std::shared_ptr<StormLantern> stormLantern() override {
        return std::make_shared<CppStormLantern>();
    }

    bool isAviary(std::shared_ptr<Resident> resident) override {
        return std::dynamic_pointer_cast<Aviary>(resident) != nullptr;
    }

    // Reverses the dogs and adds a C++ dog, so a list carries both lent and new references.
    std::vector<std::shared_ptr<Dog>> line(std::vector<std::shared_ptr<Dog>> dogs) override {
        std::ranges::reverse(dogs);
        dogs.push_back(std::make_shared<CppDog>());
        return dogs;
    }

    // The dogs reverse, a pack without spares keeps its dogs as spares, and the first dog is picked, or an empty pack is full.
    Pack regroup(Pack pack) override {
        using Picked = polyglue::Result<std::vector<std::shared_ptr<Dog>>, Refusal>;
        auto spare = pack.spare.has_value() ? std::nullopt : std::optional(pack.dogs);
        auto picked = pack.dogs.empty() ? Picked::failure(Refusal::Full) : Picked::success({pack.dogs.front()});
        std::ranges::reverse(pack.dogs);
        return Pack{std::move(pack.dogs), std::move(spare), std::move(picked)};
    }

    // Reverses the collars and adds one for a C++ dog, so a list of records carries both lent and new references.
    std::vector<Collar> collars(std::vector<Collar> collars) override {
        std::ranges::reverse(collars);
        collars.push_back(Collar{std::make_shared<CppDog>(), "green"});
        return collars;
    }

    // Turns a held dog into a tagged collar and a tagged collar into its held dog, so variant cases carry references both ways.
    Spot swap(Spot spot) override {
        if (const auto* held = std::get_if<Spot::Held>(&spot.value)) {
            return Spot{Spot::Tagged{Collar{held->value, "swapped"}}};
        }

        if (const auto* tagged = std::get_if<Spot::Tagged>(&spot.value)) {
            return Spot{Spot::Held{tagged->value.dog}};
        }

        // A litter lets its last dog stray, and a stray dog joins a C++ dog in a new litter.
        if (const auto* litter = std::get_if<Spot::Litter>(&spot.value)) {
            return litter->value.empty() ? Spot{Spot::Stray{std::nullopt}} : Spot{Spot::Stray{litter->value.back()}};
        }

        if (const auto* stray = std::get_if<Spot::Stray>(&spot.value)) {
            auto dogs = stray->value.has_value() ? std::vector<std::shared_ptr<Dog>>{*stray->value} : std::vector<std::shared_ptr<Dog>>{};
            dogs.push_back(std::make_shared<CppDog>());
            return Spot{Spot::Litter{std::move(dogs)}};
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

        return Spot{Spot::Held{std::make_shared<CppDog>()}};
    }

    // Keeps every run and adds a C++ dog in the east run, so a map carries both lent and new references.
    std::map<std::string, std::shared_ptr<Dog>> runs(std::map<std::string, std::shared_ptr<Dog>> runs) override {
        runs.emplace("east", std::make_shared<CppDog>());
        return runs;
    }

    // Hands a JavaScript fencer a yard with one C++ dog and joins the runs and dogs of the yard it returns.
    std::string walkYard(std::shared_ptr<Fencer> fencer) override {
        const auto fenced = fencer->fence(Yard{{{"north", std::make_shared<CppDog>()}}});
        std::string names;

        for (const auto& [run, dog] : fenced.runs) {
            const auto entry = run + ":" + dog->name();
            names += names.empty() ? entry : "," + entry;
        }

        return names;
    }

    // Hands a JavaScript groomer a leash with one C++ dog and joins the dogs and tags of the collars it returns.
    std::string groom(std::shared_ptr<Groomer> groomer) override {
        const auto tied = groomer->tie(Leash{{Collar{std::make_shared<CppDog>(), "red"}}});
        std::string names;

        for (const auto& collar : tied.collars) {
            const auto entry = collar.dog->name() + ":" + collar.tag;
            names += names.empty() ? entry : "," + entry;
        }

        return names;
    }

    // Hands a JavaScript walker one C++ dog and joins the names of the dogs, spares and picked dogs it returns.
    std::string herd(std::shared_ptr<Walker> walker) override {
        using Picked = polyglue::Result<std::vector<std::shared_ptr<Dog>>, Refusal>;
        const auto gathered = walker->gather(Pack{{std::make_shared<CppDog>()}, std::nullopt, Picked::failure(Refusal::Closed)});

        if (!gathered.spare.has_value() || !gathered.picked.isSuccess()) {
            return "";
        }

        std::string names;

        for (const auto* dogs : {&gathered.dogs, &gathered.spare.value(), &gathered.picked.value()}) {
            std::string group;

            for (const auto& dog : *dogs) {
                group += group.empty() ? dog->name() : "," + dog->name();
            }

            names += names.empty() ? group : "|" + group;
        }

        return names;
    }

    Page<Tag> tags(int32_t count) override {
        Page<Tag> page{};

        for (int32_t index = 0; index < count; ++index) {
            page.items.push_back(Tag{"tag" + std::to_string(index), index * 10});
        }

        page.total = count;
        return page;
    }

    Page<int64_t> counts(int32_t count) override {
        Page<int64_t> page{};

        for (int32_t index = 0; index < count; ++index) {
            page.items.push_back(INT64_MIN + index);
        }

        page.total = count;
        return page;
    }

    polyglue::StreamSource<int64_t> count(int64_t limit) override {
        std::vector<int64_t> values(static_cast<std::size_t>(limit));
        std::iota(values.begin(), values.end(), 1);
        return StreamPump<int64_t>::start(std::move(values));
    }

    polyglue::StreamSource<int64_t> relay(std::shared_ptr<Feed> feed) override {
        return feed->values();
    }

    // Text and record items cross their own byte values in each direction, so JavaScript reads back the names and tags it produced.
    polyglue::StreamSource<std::string> relayNames(std::shared_ptr<Feed> feed) override {
        return feed->names();
    }

    polyglue::StreamSource<Tag> relayLabels(std::shared_ptr<Feed> feed) override {
        return feed->labels();
    }

    polyglue::StreamSource<Page<Tag>> relayPages(std::shared_ptr<Feed> feed) override {
        return feed->pages();
    }

    // Each dog is a reference the stream keeps, so JavaScript calls it after the item was read.
    polyglue::StreamSource<std::shared_ptr<Dog>> relayDogs(std::shared_ptr<Feed> feed) override {
        return feed->dogs();
    }

    // Each photo is a shared buffer the stream keeps, so JavaScript reads it after the item was taken.
    polyglue::StreamSource<polyglue::DataRef> relayPhotos(std::shared_ptr<Feed> feed) override {
        return feed->photos();
    }

    polyglue::StreamSource<Proof> relayProofs(std::shared_ptr<Feed> feed) override {
        return feed->proofs();
    }
};

}  // namespace app::advanced::fixture

#endif
