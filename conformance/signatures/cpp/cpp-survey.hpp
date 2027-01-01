#ifndef ATLAS_CPP_SURVEY_HPP
#define ATLAS_CPP_SURVEY_HPP

#include <atlas/Place.hpp>
#include <atlas/Survey.hpp>
#include <atlas/Terrain.hpp>
#include <atlas/Visit.hpp>
#include <cmath>
#include <cstdint>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace atlas {

// Every result depends on the order of its arguments, so a caller that swaps two arguments of one type receives a different value.
class CppSurvey final : public Survey {
   public:
    explicit CppSurvey(std::string name) : storedName(std::move(name)) {}

    int32_t locate(int32_t row, int32_t column) override {
        return row * 1000 + column;
    }

    std::string name(std::string prefix, std::string suffix) override {
        return prefix + "<" + storedName + ">" + suffix;
    }

    int64_t add(Place place, std::optional<std::string> note) override {
        storedPlaces.push_back(place);
        const int64_t noted = note ? static_cast<int64_t>(note->size()) : -1;
        return static_cast<int64_t>(locate(place.row, place.column)) * 100 + noted;
    }

    std::vector<Place> places(Terrain terrain, int32_t limit) override {
        std::vector<Place> found;

        for (const auto& place : storedPlaces) {
            if (place.terrain == terrain && static_cast<int32_t>(found.size()) < limit) {
                found.push_back(place);
            }
        }

        return found;
    }

    int32_t visit(Visit visitor, int32_t limit) override {
        int32_t visited = 0;

        for (const auto& place : storedPlaces) {
            if (visited == limit || !visitor(place)) {
                break;
            }

            ++visited;
        }

        return visited;
    }

    void distance(Place from, Place to, polyglue::Completion<double> completion) override {
        const double rows = static_cast<double>(to.row - from.row);
        const double columns = static_cast<double>(to.column - from.column);
        (void)completion.complete(std::atan2(rows, columns));
    }

    int32_t tally(int32_t status, int32_t result, int32_t details) override {
        return status * 100 + result * 10 + details;
    }

   private:
    std::string storedName;
    std::vector<Place> storedPlaces;
};

}  // namespace atlas

#endif
