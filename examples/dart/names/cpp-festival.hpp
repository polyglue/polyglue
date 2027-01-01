#pragma once

#include <cstdint>
#include <festival/Festival.hpp>
#include <festival/Future.hpp>
#include <festival/List.hpp>
#include <festival/Map.hpp>
#include <festival/Object.hpp>
#include <festival/PolyGlueError.hpp>
#include <festival/Set.hpp>
#include <memory>
#include <optional>
#include <polyglue/async.hpp>
#include <stdexcept>
#include <string>
#include <utility>
#include <variant>
#include <vector>

namespace festival {

// Plans sets whose types share their names with the types of Dart.
class CppFestival final : public Festival {
   public:
    List plan(std::vector<Set> sets) override {
        std::int64_t total = 0;

        for (const Set& item : sets) {
            for (const auto& [song, minutes] : item.minutes) {
                total += minutes;
            }
        }

        return List{std::move(sets), total};
    }

    std::optional<Set> opener(Map site, std::string stage) override {
        const auto found = site.openers.find(stage);
        return found == site.openers.end() ? std::nullopt : std::optional<Set>(found->second);
    }

    polyglue::Result<Set, PolyGlueError> next(Future future) override {
        using Next = polyglue::Result<Set, PolyGlueError>;
        const auto* planned = std::get_if<Future::Planned>(&future.value);
        return planned == nullptr ? Next::failure(PolyGlueError{404, "No band is planned"}) : Next::success(planned->value);
    }

    void load(std::string band, polyglue::Completion<Set> completion) override {
        (void)completion.complete(Set{std::move(band), {"Intro"}, {{"Intro", 3}}, {"live"}, {1, 2, 3}});
    }

    std::string show(std::shared_ptr<Object> screen, Set item) override {
        return screen->describe(std::move(item)) + "!";
    }

    void cancel() override {
        throw std::runtime_error("The festival cannot be canceled");
    }
};

}  // namespace festival
