#ifndef ATELIER_CPP_EASEL_HPP
#define ATELIER_CPP_EASEL_HPP

#include <atelier.hpp>
#include <cstdint>
#include <memory>
#include <optional>
#include <polyglue/runtime-error.hpp>
#include <polyglue/status.hpp>
#include <string>
#include <utility>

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
};

}  // namespace atelier

#endif
