#ifndef ATELIER_CPP_EASEL_HPP
#define ATELIER_CPP_EASEL_HPP

#include <atelier.hpp>
#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <polyglue/runtime-error.hpp>
#include <polyglue/status.hpp>
#include <string>
#include <utility>
#include <variant>
#include <vector>

#include "cpp-ruler.hpp"

namespace atelier {

// Calls the Python functions it receives within their declared lifetimes, and keeps only the retained one.
class CppEasel final : public Easel {
   public:
    std::string lend(Borrow borrow) override {
        return borrow(std::make_shared<CppRuler>());
    }

    std::string forge(Forge forge) override {
        return forge("pencil")->name();
    }

    int32_t survey(int32_t count, Survey survey) override {
        return survey(count, [](int32_t done, int32_t total) { return done < total; });
    }

    std::string brand(Brand brand) override {
        const auto caption = brand("#");
        return caption("a") + caption("b");
    }

    std::string hang(Mount mount) override {
        const auto hung = mount.caption("a") + (mount.spare ? (*mount.spare)("b") : "");
        storedMount = std::move(mount);
        return hung;
    }

    std::string rehang(std::string title) override { return storedMount ? storedMount->caption(title) : ""; }

    Mount mount(std::string prefix) override {
        return Mount{"cpp", [prefix](std::string title) { return prefix + title; }, [](std::string title) { return title + "?"; }};
    }

    std::string plaque(Plaque plaque) override {
        std::string captioned;

        if (const auto* plain = std::get_if<Plaque::Plain>(&plaque.value)) {
            captioned = plain->value;
        } else if (const auto* caption = std::get_if<Plaque::Captioned>(&plaque.value)) {
            captioned = caption->value("a");
        } else if (const auto* spare = std::get_if<Plaque::Spare>(&plaque.value)) {
            captioned = spare->value ? (*spare->value)("s") : "-";
        } else if (const auto* many = std::get_if<Plaque::Many>(&plaque.value)) {
            captioned = tally(many->value);
        }

        storedPlaque = std::move(plaque);
        return captioned;
    }

    std::string replaque(std::string title) override {
        const auto* caption = storedPlaque ? std::get_if<Plaque::Captioned>(&storedPlaque->value) : nullptr;
        return caption != nullptr ? caption->value(title) : "";
    }

    Plaque plaqueOf(std::string prefix) override {
        return Plaque{Plaque::Captioned{[prefix](std::string title) { return prefix + title; }}};
    }

    std::string board(std::map<std::string, Caption> captions) override {
        std::string boarded;

        for (const auto& [key, caption] : captions) {
            boarded += caption(key);
        }

        return boarded;
    }

    std::map<std::string, Caption> boards(std::vector<std::string> prefixes) override {
        std::map<std::string, Caption> boards;

        for (const auto& prefix : prefixes) {
            boards.emplace(prefix, [prefix](std::string title) { return prefix + title; });
        }

        return boards;
    }

    std::string tally(std::vector<Caption> captions) override {
        std::string tallied;

        for (const auto& caption : captions) {
            tallied += caption("x");
        }

        return tallied;
    }

    std::vector<Caption> captions(std::vector<std::string> prefixes) override {
        std::vector<Caption> captions;

        for (const auto& prefix : prefixes) {
            captions.push_back([prefix](std::string title) { return prefix + title; });
        }

        return captions;
    }

    polyglue::Result<Caption, SeatError> attempt(std::string prefix) override {
        if (prefix.empty()) {
            return polyglue::Result<Caption, SeatError>::failure(SeatError::Full);
        }

        return polyglue::Result<Caption, SeatError>::success([prefix](std::string title) { return prefix + title; });
    }

    int32_t maybe(int32_t count, std::optional<Progress> progress) override {
        if (!progress) {
            return -1;
        }

        int32_t accepted = 0;

        for (int32_t done = 1; done <= count; ++done) {
            accepted += (*progress)(done, count) ? 1 : 0;
        }

        return accepted;
    }

    Progress pacer(int32_t step) override {
        return [step](int32_t done, int32_t total) { return done + step <= total; };
    }

    int32_t render(int32_t size, Progress progress) override {
        int32_t done = 0;

        while (done < size && progress(done + 1, size)) {
            ++done;
        }

        return done;
    }

    void keep(Progress progress) override { kept = std::move(progress); }

    bool fire(int32_t done) override { return kept(done, done); }

    // A one-shot caption admits one call, so the second call reports InvalidState.
    std::string once(Caption caption, std::string title) override {
        auto first = caption(title);

        try {
            (void)caption(title);
            return "called twice";
        } catch (const polyglue::RuntimeError& error) {
            return error.status() == polyglue::Status::InvalidState ? first : "unexpected status";
        }
    }

    void escape(Progress progress) override { escaped = std::move(progress); }

    // A scoped callback kept past its call is stale, so calling it reports the status instead of reaching Python.
    int32_t late() override {
        try {
            (void)escaped(1, 1);
            return 0;
        } catch (const polyglue::RuntimeError& error) {
            return static_cast<int32_t>(error.status());
        }
    }

    // Stops at the first stroke after the token reports cancellation, so a Python source cancelled from the progress callback stops the loop.
    int32_t paint(int32_t strokes, polyglue::CancellationToken token, Progress progress) override {
        int32_t done = 0;

        while (done < strokes && !token.requested()) {
            ++done;
            (void)progress(done, strokes);
        }

        return done;
    }

   private:
    Progress kept;
    Progress escaped;
    std::optional<Mount> storedMount;
    std::optional<Plaque> storedPlaque;
};

}  // namespace atelier

#endif
