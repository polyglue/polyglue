#include <polyglue/executor.h>

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <string>
#include <thread>
#include <utility>

#include "polyglue-native.hpp"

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
            return POLYGLUE_OK;
        } catch (const polyglue::RuntimeError& error) {
            return static_cast<int32_t>(error.status());
        }
    }

    int32_t elsewhere(transfers::Progress progress) override {
        int32_t status = POLYGLUE_OK;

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

struct ThreadExecutor {
    std::thread::id owner = std::this_thread::get_id();
    bool anyThread = false;
};

class CallbackChecks {
   public:
    static uint8_t POLYGLUE_CALL isCurrent(void* cookie) {
        const auto& executor = *static_cast<ThreadExecutor*>(cookie);
        return executor.anyThread || executor.owner == std::this_thread::get_id() ? 1 : 0;
    }

    static polyglue_status POLYGLUE_CALL reject(void*, polyglue_task) {
        return POLYGLUE_SCHEDULER_REJECTED;
    }

    static void testCppCallbacksKeepTheirDeclaredLifetimes(const std::unique_ptr<transfers::Downloader>& downloader) {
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
        CHECK(downloader->late() == POLYGLUE_STALE_HANDLE);

        try {
            (void)downloader->run(1, nullptr);
            CHECK(false);
        } catch (const polyglue::RuntimeError& error) {
            CHECK(error.status() == polyglue::Status::InvalidArgument);
        }
    }

    static inline int cProgressCalls = 0;

    static polyglue_status POLYGLUE_CALL cProgress(void*, int64_t, int64_t, uint8_t* result) {
        ++cProgressCalls;
        *result = 1;
        return POLYGLUE_OK;
    }

    static void POLYGLUE_CALL cDestroy(void*) {}

    // The provider runs on any thread, while the C caller's callback admits only its owner thread.
    static void testReverseCallbacksKeepIndependentAffinity(polyglue_token context) {
        ThreadExecutor callerExecutor;
        ThreadExecutor providerExecutor{std::this_thread::get_id(), true};
        const polyglue_executor caller{{POLYGLUE_ABI_VERSION, sizeof(polyglue_executor)}, &callerExecutor, isCurrent, reject, nullptr};
        const polyglue_executor provider{{POLYGLUE_ABI_VERSION, sizeof(polyglue_executor)}, &providerExecutor, isCurrent, reject, nullptr};
        polyglue_token callerAttachment{};
        polyglue_token providerAttachment{};
        polyglue_token downloader{};
        polyglue_token progress{};
        CHECK(polyglue_context_attach(context, &caller, &callerAttachment) == POLYGLUE_OK);
        CHECK(polyglue_context_attach(context, &provider, &providerAttachment) == POLYGLUE_OK);

        auto implementation = std::unique_ptr<transfers::Downloader>(std::make_unique<Downloader>());
        CHECK(transfers::Downloader::bind(providerAttachment, implementation, &downloader) == POLYGLUE_OK);
        static const polyglue_transfers_callback_progress_table table = {{POLYGLUE_ABI_VERSION, sizeof(polyglue_transfers_callback_progress_table)}, cProgress};
        CHECK(polyglue_transfers_callback_progress_bind(callerAttachment, &table, nullptr, cDestroy, &progress) == POLYGLUE_OK);

        int64_t done = 0;
        CHECK(polyglue_transfers_call_downloader_run(downloader, 3, progress, &done) == POLYGLUE_OK && done == 3 && cProgressCalls == 3);

        int32_t status = POLYGLUE_OK;
        CHECK(polyglue_transfers_call_downloader_elsewhere(downloader, progress, &status) == POLYGLUE_OK && status == POLYGLUE_WRONG_EXECUTOR && cProgressCalls == 3);

        std::thread([downloader] {
            int64_t remote = 0;
            polyglue_token empty{};
            CHECK(polyglue_transfers_call_downloader_run(downloader, 1, empty, &remote) == POLYGLUE_INVALID_ARGUMENT);
        }).join();

        CHECK(polyglue_provider_release(progress) == POLYGLUE_OK);
        CHECK(polyglue_provider_release(downloader) == POLYGLUE_OK);
        CHECK(polyglue_attachment_close(callerAttachment) == POLYGLUE_OK && polyglue_attachment_release(callerAttachment) == POLYGLUE_OK);
        CHECK(polyglue_attachment_close(providerAttachment) == POLYGLUE_OK && polyglue_attachment_release(providerAttachment) == POLYGLUE_OK);
    }
};

}  // namespace transfers::check

using transfers::check::Downloader;
using transfers::check::CallbackChecks;

int main() {
    polyglue_token context{};
    CHECK(polyglue_context_open(&context) == POLYGLUE_OK);

    polyglue_token owner{};
    auto implementation = std::unique_ptr<transfers::Downloader>(std::make_unique<Downloader>());
    CHECK(transfers::Downloader::bind(context, implementation, &owner) == POLYGLUE_OK);

    {
        const auto downloader = transfers::Downloader::connect(owner);
        CallbackChecks::testCppCallbacksKeepTheirDeclaredLifetimes(downloader);
    }

    CallbackChecks::testReverseCallbacksKeepIndependentAffinity(context);
    CHECK(polyglue_provider_release(owner) == POLYGLUE_OK);
    CHECK(polyglue_context_close(context) == POLYGLUE_OK);
    CHECK(polyglue_context_release(context) == POLYGLUE_OK);
    std::puts("Callbacks passed");
}
