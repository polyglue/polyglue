#ifndef POLYGLUE_EXAMPLE_CPP_PACKER_HPP
#define POLYGLUE_EXAMPLE_CPP_PACKER_HPP

#include <cstdint>
#include <memory>
#include <polyglue/runtime-error.hpp>
#include <string>
#include <utility>

#include "ledger.hpp"

namespace app::ledger {

// Calls the Java lambdas it receives within their declared lifetimes, keeps only the retained one, and drives a Java sorter with C++ lambdas.
class CppPacker final : public Packer {
   public:
    int32_t pack(int32_t count, Progress progress) override {
        int32_t done = 0;

        while (done < count && progress(done + 1, count)) {
            ++done;
        }

        return done;
    }

    void keep(Progress progress) override {
        storedKept = std::move(progress);
    }

    bool fire(int32_t done) override {
        return storedKept(done, done);
    }

    void forget() override {
        storedKept = nullptr;
    }

    // A one-shot label admits one call, so the second call reports InvalidState.
    std::string once(Label label, std::string text) override {
        auto first = label(text);

        try {
            (void)label(text);
            return "invoked twice";
        } catch (const polyglue::RuntimeError& error) {
            return error.status() == polyglue::Status::InvalidState ? first : "unexpected status";
        }
    }

    // Passes C++ lambdas to a Java sorter as scoped callbacks and reports the first broken expectation.
    std::string check(std::shared_ptr<Sorter> sorter) override {
        auto calls = std::make_shared<int32_t>(0);
        // clang-format off
        const auto sorted = sorter->sort(5, [calls](int32_t done, int32_t total) { return ++*calls < 3 && done <= total; });
        // clang-format on

        if (sorted != 2 || *calls != 3) {
            return "scoped progress stopped at " + std::to_string(sorted);
        }

        // clang-format off
        const auto named = sorter->name([](std::string value) { return value + "!"; }, "go");
        // clang-format on
        return named == "go!" ? "ok" : "scoped label returned " + named;
    }

   private:
    Progress storedKept;
};

}  // namespace app::ledger

#endif
