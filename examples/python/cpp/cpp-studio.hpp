#ifndef ATELIER_CPP_STUDIO_HPP
#define ATELIER_CPP_STUDIO_HPP

#include <atelier/Guest.hpp>
#include <atelier/Profile.hpp>
#include <atelier/Shape.hpp>
#include <atelier/Studio.hpp>
#include <atomic>
#include <cstdint>
#include <memory>
#include <polyglue/runtime-error.hpp>
#include <polyglue/status.hpp>
#include <string>
#include <utility>
#include <variant>

namespace atelier {

// The C++ studio that Python creates through the static factory. It calls Python guests back and keeps one alive.
class CppStudio final : public Studio {
   public:
    explicit CppStudio(std::string prefix) : storedPrefix(std::move(prefix)) {
        ++storedAlive;
    }

    CppStudio(const CppStudio&) = delete;
    CppStudio& operator=(const CppStudio&) = delete;

    ~CppStudio() override {
        --storedAlive;
    }

    // The studios that are still alive, so a check can prove that Python released the last reference to one.
    static int32_t alive() noexcept {
        return storedAlive.load();
    }

    std::string greet(std::string name) override {
        return storedPrefix + ", " + name;
    }

    Profile echo(Profile profile) override {
        return profile;
    }

    std::string describe(Shape shape) override {
        if (const auto* circle = std::get_if<Shape::Circle>(&shape.value)) {
            return "circle " + std::to_string(circle->value);
        }

        if (const auto* label = std::get_if<Shape::Label>(&shape.value)) {
            return "label " + label->value;
        }

        return "empty";
    }

    Shape mirror(Shape shape) override {
        if (const auto* circle = std::get_if<Shape::Circle>(&shape.value)) {
            return Shape{Shape::Circle{circle->value * 2}};
        }

        if (const auto* label = std::get_if<Shape::Label>(&shape.value)) {
            return Shape{Shape::Label{label->value + label->value}};
        }

        return Shape{Shape::Empty{}};
    }

    int32_t announce(std::shared_ptr<Guest> guest, Profile profile) override {
        return guest->heard(std::move(profile)) + 1;
    }

    // The studio keeps the guest after the call, so its Python implementation stays alive while C++ holds it.
    std::shared_ptr<Guest> remember(std::shared_ptr<Guest> guest) override {
        storedGuest = std::move(guest);
        return storedGuest;
    }

    int32_t fail(int32_t code) override {
        throw polyglue::RuntimeError(static_cast<polyglue::Status>(code));
    }

   private:
    static inline std::atomic<int32_t> storedAlive{0};
    std::string storedPrefix;
    std::shared_ptr<Guest> storedGuest;
};

}  // namespace atelier

#endif
