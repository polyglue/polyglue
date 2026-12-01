#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <polyglue/service-registry.hpp>
#include <string>
#include <vector>

#include "polyglue-native.hpp"

#define CHECK(condition)                                                                 \
    do {                                                                                 \
        if (!(condition)) {                                                              \
            std::fprintf(stderr, "Check failed at line %d: %s\n", __LINE__, #condition); \
            std::abort();                                                                \
        }                                                                                \
    } while (0)

namespace drawing::check {

class Canvas final : public drawing::Canvas {
   public:
    int64_t total(std::vector<drawing::Point> points) override {
        int64_t sum = 0;

        for (const auto& point : points) {
            sum += static_cast<int64_t>(point.x) + point.y;
        }

        return sum;
    }

    std::vector<drawing::Tag> relabel(std::vector<drawing::Tag> tags) override {
        for (auto& tag : tags) {
            tag.label = tag.label == "bad" ? std::string(1, static_cast<char>(0xff)) : tag.label + "!";
            tag.weight *= 2;
        }

        return tags;
    }

    std::vector<drawing::Shape> shapes(int32_t count) override {
        std::vector<drawing::Shape> result;

        for (int32_t index = 0; index < count; ++index) {
            result.push_back({"shape" + std::to_string(index), {{index, index}, {index + 1, index + 2}}, {{"t", index}}});
        }

        return result;
    }

    drawing::Shape echo(drawing::Shape shape) override { return shape; }
};

}  // namespace drawing::check

using drawing::check::Canvas;

// Lists of records cross the C ABI in both directions, and a failed element copy releases what was copied.
int main() {
    polyglue::ServiceRegistry::set<drawing::Canvas>(std::make_shared<Canvas>());

    {
        const auto canvas = polyglue::ServiceRegistry::get<drawing::Canvas>();
        CHECK(canvas->total({{1, 2}, {3, 4}, {-10, 0}}) == 0);
        CHECK(canvas->total({}) == 0);

        const auto tags = canvas->relabel({{"a", 1}, {"b", 2}});
        CHECK(tags.size() == 2 && tags[0].label == "a!" && tags[1].weight == 4);
        CHECK(canvas->relabel({}).empty());

        try {
            (void)canvas->relabel({{"ok", 1}, {"fine", 2}, {"bad", 3}, {"later", 4}});
            CHECK(false);
        } catch (const polyglue::RuntimeError& error) {
            CHECK(error.status() == polyglue::Status::InvalidDescriptor);
        }

        const auto shapes = canvas->shapes(3);
        CHECK(shapes.size() == 3 && shapes[2].name == "shape2" && shapes[2].points[1].y == 4 && shapes[2].tags[0].weight == 2);

        const drawing::Shape original{"star", {{1, 1}, {2, 3}}, {{"red", 5}, {"big", 9}}};
        const auto copy = canvas->echo(original);
        CHECK(copy.name == "star" && copy.points.size() == 2 && copy.points[1].y == 3 && copy.tags[1].label == "big");
    }

    // The C ABI checks each value that reaches it, so C callers get the same validation as the generated proxy.
    polyglue_token owner{};
    CHECK(polyglue_service_get(polyglue_drawing_interface_canvas_service_key(), &owner) == POLYGLUE_OK);
    polyglue_drawing_value_point points[2] = {{1, 1}, {2, 2}};
    int64_t total = 0;
    CHECK(polyglue_drawing_call_canvas_total(owner, polyglue_drawing_list_value_point{points, 2}, &total, nullptr) == POLYGLUE_OK && total == 6);
    CHECK(polyglue_drawing_call_canvas_total(owner, polyglue_drawing_list_value_point{nullptr, 1}, &total, nullptr) == POLYGLUE_INVALID_ARGUMENT);

    CHECK(polyglue_provider_release(owner) == POLYGLUE_OK);
    polyglue::ServiceRegistry::clear<drawing::Canvas>();
    std::puts("Record lists passed");
}
