#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <polyglue/service-registry.hpp>
#include <string>
#include <thread>
#include <utility>

#include "progress-c.h"
#include "transfers.hpp"

#define CHECK(condition)                                                                 \
    do {                                                                                 \
        if (!(condition)) {                                                              \
            std::fprintf(stderr, "Check failed at line %d: %s\n", __LINE__, #condition); \
            std::abort();                                                                \
        }                                                                                \
    } while (0)

namespace transfers::check {

int releasedStates = 0;

struct State {
    int calls = 0;
    ~State() { ++releasedStates; }
};

class Downloader final : public transfers::Downloader {
   public:
    int64_t run(int64_t size, transfers::Progress progress) override {
        int64_t done = 0;

        while (done < size && progress(done + 1, size)) {
            ++done;
        }

        return done;
    }

    void keep(transfers::Progress progress) override { kept = std::move(progress); }
    bool fire(int64_t done) override { return kept(done, done); }
    void forget() override { kept = nullptr; }

    std::string once(transfers::Label label, std::string text) override {
        auto first = label(text);

        try {
            (void)label(text);
            return "invoked twice";
        } catch (const polyglue::RuntimeError& error) {
            return error.status() == polyglue::Status::InvalidState ? first : "unexpected status";
        }
    }

    void escape(transfers::Progress progress) override { escaped = std::move(progress); }

    int32_t late() override {
        try {
            (void)escaped(1, 1);
            return static_cast<int32_t>(polyglue::Status::Ok);
        } catch (const polyglue::RuntimeError& error) {
            return static_cast<int32_t>(error.status());
        }
    }

    int32_t elsewhere(transfers::Progress progress) override {
        auto status = static_cast<int32_t>(polyglue::Status::Ok);

        std::thread worker([&progress, &status] {
            try {
                (void)progress(1, 1);
            } catch (const polyglue::RuntimeError& error) {
                status = static_cast<int32_t>(error.status());
            }
        });
        worker.join();
        return status;
    }

   private:
    transfers::Progress kept;
    transfers::Progress escaped;
};

class CallbackChecks {
   public:
    static void testCppCallbacksKeepTheirDeclaredLifetimes(const std::shared_ptr<transfers::Downloader>& downloader) {
        auto state = std::make_shared<State>();
        CHECK(downloader->run(5, [state](int64_t done, int64_t total) { return ++state->calls < 3 && done <= total; }) == 2);
        CHECK(state->calls == 3);

        downloader->keep([state](int64_t done, int64_t) { return ++state->calls > 3 && done == 7; });
        CHECK(downloader->fire(7));
        state.reset();
        CHECK(releasedStates == 0);
        downloader->forget();
        CHECK(releasedStates == 1);

        CHECK(downloader->once([](std::string value) { return value + "!"; }, "go") == "go!");

        downloader->escape([](int64_t, int64_t) { return true; });
        CHECK(downloader->late() == static_cast<int32_t>(polyglue::Status::StaleHandle));

        try {
            (void)downloader->run(1, nullptr);
            CHECK(false);
        } catch (const polyglue::RuntimeError& error) {
            CHECK(error.status() == polyglue::Status::InvalidArgument);
        }
    }

    // The C++ service runs on any thread, while the C caller's callback admits only its owner thread.
    static void testReverseCallbacksKeepIndependentAffinity() {
        CHECK(transfers_check_c_caller_open() == 0);
        CHECK(transfers_check_c_caller_run() == 0);
        std::thread([] { CHECK(transfers_check_c_caller_run_without_progress() == 0); }).join();
        CHECK(transfers_check_c_caller_close() == 0);
    }
};

}  // namespace transfers::check

using transfers::check::CallbackChecks;
using transfers::check::Downloader;

int main() {
    polyglue::ServiceRegistry::set<transfers::Downloader>(std::make_shared<Downloader>());
    CallbackChecks::testCppCallbacksKeepTheirDeclaredLifetimes(polyglue::ServiceRegistry::get<transfers::Downloader>());
    CallbackChecks::testReverseCallbacksKeepIndependentAffinity();
    polyglue::ServiceRegistry::clear<transfers::Downloader>();
    std::puts("Callbacks passed");
}
