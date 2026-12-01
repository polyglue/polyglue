#include "cpp-packer.hpp"

#include <memory>
#include <polyglue/runtime-error.hpp>
#include <polyglue/status-code.hpp>
#include <utility>

namespace app::courier {

int32_t CppPacker::pack(int32_t count, Progress progress) {
    int32_t done = 0;

    while (done < count && progress(done + 1, count)) {
        ++done;
    }

    return done;
}

void CppPacker::keep(Progress progress) {
    storedKept = std::move(progress);
}

bool CppPacker::fire(int32_t done) {
    return storedKept(done, done);
}

void CppPacker::forget() {
    storedKept = nullptr;
}

// A one-shot label admits one call, so the second call reports InvalidState.
std::string CppPacker::once(Label label, std::string text) {
    auto first = label(text);

    try {
        (void)label(text);
        return "invoked twice";
    } catch (const polyglue::RuntimeError& error) {
        return error.status() == polyglue::Status::InvalidState ? first : "unexpected status";
    }
}

void CppPacker::escape(Progress progress) {
    storedEscaped = std::move(progress);
}

// A scoped callback kept past its call is stale, so calling it reports the status instead of reaching Dart.
int32_t CppPacker::stale() {
    try {
        (void)storedEscaped(1, 1);
        return 0;
    } catch (const polyglue::RuntimeError& error) {
        return static_cast<int32_t>(polyglue::StatusCode::code(error.status()));
    }
}

// Passes C++ lambdas to a Dart sorter as scoped callbacks and reports the first broken expectation.
std::string CppPacker::check(std::shared_ptr<Sorter> sorter) {
    auto calls = std::make_shared<int32_t>(0);
    const auto sorted = sorter->sort(5, [calls](int32_t done, int32_t total) { return ++*calls < 3 && done <= total; });

    if (sorted != 2 || *calls != 3) {
        return "scoped progress stopped at " + std::to_string(sorted);
    }

    const auto named = sorter->name([](std::string value) { return value + "!"; }, "go");

    if (named != "go!") {
        return "scoped label returned " + named;
    }

    return "ok";
}

}  // namespace app::courier

std::shared_ptr<app::courier::Packer> app::courier::Packer::create() {
    return std::make_shared<CppPacker>();
}
