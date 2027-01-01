#ifndef COLLECTIONS_CPP_CANVAS_HPP
#define COLLECTIONS_CPP_CANVAS_HPP

#include <collections/Canvas.hpp>

#include "cpp-viewer.hpp"
#include "shape-factory.hpp"

#include <algorithm>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace app::collections {

// The canvas receives and returns lists of records, enums, flags, nested lists and viewers.
class CppCanvas final : public Canvas {
   public:
    int64_t total(std::vector<Point> points) override {
        int64_t sum = 0;

        for (const auto& point : points) {
            sum += static_cast<int64_t>(point.x) + point.y;
        }

        return sum;
    }

    // A label "bad" comes back as invalid UTF-8, so the caller rejects the whole list.
    std::vector<Tag> relabel(std::vector<Tag> tags) override {
        for (auto& tag : tags) {
            tag.label = tag.label == "bad" ? std::string(1, static_cast<char>(0xff)) : tag.label + "!";
            tag.weight *= 2;
        }

        return tags;
    }

    std::vector<Shape> shapes(int32_t count) override {
        return ShapeFactory::make(count);
    }

    Shape echo(Shape shape) override {
        return shape;
    }

    std::vector<Availability> availabilities(std::vector<Availability> input) override {
        std::reverse(input.begin(), input.end());
        return input;
    }

    std::vector<Sharing> grants(std::vector<Sharing> input) override {
        for (auto& sharing : input) {
            sharing = sharing | Sharing::Read;
        }

        return input;
    }

    // An undeclared value reaches the caller, which rejects it.
    std::vector<Availability> invalidAvailabilities() override {
        return {Availability::Active, static_cast<Availability>(3)};
    }

    std::vector<std::vector<Point>> grid(std::vector<std::vector<int32_t>> rounds, std::vector<std::optional<std::string>> names) override {
        std::vector<std::vector<Point>> result;

        for (const auto& round : rounds) {
            std::vector<Point> row;

            for (std::size_t index = 0; index < round.size(); ++index) {
                row.push_back({round[index], static_cast<int32_t>(index)});
            }

            result.push_back(row);
        }

        const auto missing = std::count(names.begin(), names.end(), std::nullopt);
        result.push_back({{static_cast<int32_t>(names.size()), static_cast<int32_t>(missing)}});
        return result;
    }

    int32_t notify(std::vector<std::shared_ptr<Viewer>> viewers, Shape shape) override {
        int32_t sum = 0;

        for (const auto& viewer : viewers) {
            sum += viewer->heard(shape);
        }

        return sum;
    }

    std::vector<std::shared_ptr<Viewer>> viewers(int32_t count) override {
        std::vector<std::shared_ptr<Viewer>> result;

        for (int32_t index = 0; index < count; ++index) {
            result.push_back(std::make_shared<CppViewer>(1000 * (index + 1)));
        }

        return result;
    }
};

}  // namespace app::collections

#endif
