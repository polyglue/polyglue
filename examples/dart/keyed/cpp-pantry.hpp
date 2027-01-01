#ifndef POLYGLUE_EXAMPLE_CPP_PANTRY_HPP
#define POLYGLUE_EXAMPLE_CPP_PANTRY_HPP

#include <cstdint>
#include <keyed/Color.hpp>
#include <keyed/Counter.hpp>
#include <keyed/Pantry.hpp>
#include <keyed/Shelf.hpp>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace app::keyed {

// Answers the Dart keyed check: it echoes and builds sets and maps, calls a Dart counter with them and resolves the two find overloads.
class CppPantry final : public Pantry {
   public:
    Shelf echo(Shelf shelf) override {
        return shelf;
    }

    std::set<int32_t> merge(std::set<int32_t> left, std::set<int32_t> right) override {
        left.insert(right.begin(), right.end());
        return left;
    }

    std::map<int32_t, std::set<std::string>> invert(std::map<std::string, int32_t> counts) override {
        std::map<int32_t, std::set<std::string>> result;

        for (const auto& [word, count] : counts) {
            result[count].insert(word);
        }

        return result;
    }

    std::map<std::string, int32_t> countWith(std::shared_ptr<Counter> counter, std::vector<std::string> words) override {
        return counter->count(std::move(words));
    }

    std::set<Color> keepWith(std::shared_ptr<Counter> counter, std::set<Color> colors) override {
        return counter->keep(std::move(colors));
    }

    std::string find(int32_t id) override {
        return "id " + std::to_string(id);
    }

    int32_t find(std::string name) override {
        return static_cast<int32_t>(name.size());
    }
};

}  // namespace app::keyed

#endif
