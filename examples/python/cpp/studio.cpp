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

int32_t atelier::Studio::alive() {
    return CppStudio::alive();
}
