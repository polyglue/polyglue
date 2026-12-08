#include <chrono>
#include <memory>
#include <polyglue/runtime-error.hpp>
#include <polyglue/service-registry.hpp>
#include <string>
#include <utility>

#include "cpp-store.hpp"
#include "cpp-studio.hpp"

std::shared_ptr<atelier::Studio> atelier::Studio::create(std::string prefix) {
    return std::make_shared<CppStudio>(std::move(prefix));
}

std::shared_ptr<atelier::Store> atelier::Studio::store() {
    return std::make_shared<CppStore>();
}

// C++ reads whatever store the shared slot holds, a C++ or a Python implementation.
int64_t atelier::Studio::total(std::string key) {
    return polyglue::ServiceRegistry::get<Store>()->find(std::move(key)).value_or(-1);
}

// C++ reaches the Python printer before Python ever uses it, so the first call creates it.
std::string atelier::Studio::printed(std::string text) {
    return polyglue::ServiceRegistry::get<Printer>()->label(std::move(text));
}

// The engraver's class is missing, so C++ reports the message of the failed creation.
std::string atelier::Studio::engraving() {
    try {
        return polyglue::ServiceRegistry::get<Engraver>()->engrave("ring");
    } catch (const polyglue::RuntimeError& error) {
        return error.details().message();
    }
}

// Joins the fields of an order, so Python proves that its default values reach C++.
std::string atelier::Studio::summarize(Order order) {
    return order.canvas + " x" + std::to_string(order.count) + (order.mood == Mood::Calm ? " calm " : " busy ") + order.note;
}

// Moves a booking one day, one microsecond and twice as long, keeps its id and sets the reminder one hour before the start, so Python proves each kind crosses both ways.
atelier::Booking atelier::Studio::postpone(Booking booking) {
    const auto day = std::chrono::sys_days{booking.day} + std::chrono::days{1};
    booking.day = std::chrono::year_month_day{day};
    booking.start += std::chrono::microseconds{1};
    booking.length *= 2;
    booking.reminder = booking.start - std::chrono::hours{1};
    return booking;
}

// Sends the inventory through the Python printer and adds one element to every collection, so each kind crosses from Python to C++, into Python and back.
atelier::Inventory atelier::Studio::restock(Inventory inventory) {
    auto counted = polyglue::ServiceRegistry::get<Printer>()->recount(std::move(inventory));
    counted.samples.push_back(7);
    counted.switches.push_back(true);
    counted.weights.push_back(0.5F);
    counted.moods.push_back(Mood::Busy);
    counted.labels.push_back("cpp");
    counted.blobs.push_back({0, 255});
    counted.points.push_back(Point{3, -4});
    counted.marks = counted.marks.has_value() ? std::nullopt : std::optional<std::vector<int16_t>>{std::vector<int16_t>{-1}};
    counted.tags.insert("cpp");
    counted.stock["cpp"] = 1;
    counted.shelves.push_back({"top", "bottom"});
    return counted;
}

int32_t atelier::Studio::alive() {
    return CppStudio::alive();
}
