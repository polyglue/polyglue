#include <chrono>
#include <concepts>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <limits>
#include <shapes/Access.hpp>
#include <shapes/Canvas.hpp>
#include <shapes/Fault.hpp>
#include <shapes/Measures.hpp>
#include <shapes/Moment.hpp>
#include <shapes/Outcomes.hpp>
#include <shapes/Pair.hpp>
#include <shapes/Point.hpp>
#include <shapes/Scene.hpp>
#include <shapes/Shape.hpp>
#include <shapes/Tone.hpp>
#include <shapes/Voucher.hpp>
#include <vector>

namespace shapes::check {

// Generated C++ records compare structurally: all NaNs are equal, +0 differs from -0, and containers, optionals, results, variants and nested records compare their contents. A record that holds an interface or a DataRef gets no equality.
class EqualityCheck {
   public:
    static void require(bool condition) {
        if (!condition) {
            std::abort();
        }
    }

    static shapes::Measures measures() {
        const auto nan = std::numeric_limits<double>::quiet_NaN();
        return shapes::Measures{{nan, 2.5}, {std::numeric_limits<float>::quiet_NaN(), -0.0F}, std::vector<bool>{true}, {{"x", nan}, {"y", 1.0}}};
    }

    static shapes::Outcomes outcomes() {
        const auto nan = std::numeric_limits<double>::quiet_NaN();
        return shapes::Outcomes{polyglue::Result<shapes::Point, shapes::Fault>::success(shapes::Point{nan, 0.0F}), polyglue::Result<double, shapes::Tone>::success(nan), polyglue::Result<void, shapes::Fault>::success()};
    }

    static shapes::Moment moment() {
        const auto day = std::chrono::year_month_day{std::chrono::year{2026}, std::chrono::month{12}, std::chrono::day{15}};
        return shapes::Moment{day, std::chrono::sys_time<std::chrono::microseconds>{std::chrono::microseconds{5}}, std::chrono::nanoseconds{7}, polyglue::Uuid{}};
    }

    static shapes::Scene scene() {
        const auto nan = std::numeric_limits<double>::quiet_NaN();
        const auto figures = std::vector<shapes::Shape>{shapes::Shape{shapes::Shape::Circle{nan}}, shapes::Shape{shapes::Shape::Dot{}}};
        return shapes::Scene{"hall", shapes::Tone::Warm, shapes::Point{nan, 1.0F}, {shapes::Point{0.0, -0.0F}}, {"a", "b"}, figures, {1, 2}, shapes::Pair<int32_t, double>{1, nan}, shapes::Access::Read, measures(), outcomes(), moment()};
    }

    static void run() {
        static_assert(std::equality_comparable<shapes::Scene>);
        static_assert(!std::equality_comparable<shapes::Canvas>);

        const auto nan = std::numeric_limits<double>::quiet_NaN();
        require(shapes::Point{nan, 0.0F} == shapes::Point{-nan, 0.0F});
        require(shapes::Point{0.0, 0.0F} != shapes::Point{-0.0, 0.0F});
        require(shapes::Point{0.0, 0.0F} != shapes::Point{0.0, -0.0F});
        require(shapes::Point{1.0, std::numeric_limits<float>::quiet_NaN()} == shapes::Point{1.0, std::numeric_limits<float>::quiet_NaN()});
        require(scene() == scene());

        auto changed = scene();
        changed.measures.weights[1] = 2.25;
        require(changed != scene());

        changed = scene();
        changed.measures.samples[1] = 0.0F;
        require(changed != scene());

        changed = scene();
        changed.measures.scores["x"] = -0.0;
        require(changed != scene());

        changed = scene();
        changed.shapes[1] = shapes::Shape{shapes::Shape::Polygon{{}}};
        require(changed != scene());

        changed = scene();
        changed.outcomes.outcome = polyglue::Result<shapes::Point, shapes::Fault>::failure(shapes::Fault{3});
        require(changed != scene());

        changed = scene();
        changed.outcomes.check = polyglue::Result<double, shapes::Tone>::failure(shapes::Tone::Cool);
        require(changed != scene());

        changed = scene();
        changed.outcomes.done = polyglue::Result<void, shapes::Fault>::failure(shapes::Fault{1});
        require(changed != scene());

        changed = scene();
        changed.origin.reset();
        require(changed != scene());

        changed = scene();
        changed.blob.push_back(3);
        require(changed != scene());

        const shapes::Voucher voucher{"spring"};
        const std::chrono::year_month_day leapDay{std::chrono::year{2028}, std::chrono::month{2}, std::chrono::day{29}};
        const std::chrono::sys_time<std::chrono::microseconds> lastInstant{std::chrono::sys_days{std::chrono::year{9999} / 12 / 31} + std::chrono::days{1} - std::chrono::microseconds{1}};
        require(voucher.day == leapDay && voucher.opens == std::chrono::sys_time<std::chrono::microseconds>{std::chrono::microseconds{-1}} && voucher.lasts == std::chrono::minutes{90});
        require(voucher.stamp == std::vector<std::uint8_t>{0, 127, 255} && voucher.seal == std::vector<std::uint8_t>{1, 2});
        require(voucher.expires == lastInstant && voucher.grace == std::chrono::nanoseconds::min());

        std::puts("C++ record equality passed");
    }
};

}  // namespace shapes::check

int main() {
    shapes::check::EqualityCheck::run();
    return 0;
}
