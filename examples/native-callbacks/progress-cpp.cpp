#include "polyglue-native.hpp"

#include <polyglue/executor.h>

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <string>
#include <thread>
#include <utility>

#define CHECK(condition)                                                                 \
    do {                                                                                 \
        if (!(condition)) {                                                              \
            std::fprintf(stderr, "Check failed at line %d: %s\n", __LINE__, #condition); \
            std::abort();                                                                \
        }                                                                                \
    } while (0)

namespace {

int released_states = 0;

struct State {
    int calls = 0;
    ~State() { ++released_states; }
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

    void keep(transfers::Progress progress) override { kept_ = std::move(progress); }
    bool fire(int64_t done) override { return kept_(done, done); }
    void forget() override { kept_ = nullptr; }

    std::string once(transfers::Label label, std::string text) override {
        auto first = label(text);

        try {
            (void)label(text);
            return "invoked twice";
        } catch (const polyglue::RuntimeError& error) {
            return error.status() == PG_INVALID_STATE ? first : "unexpected status";
        }
    }

    void escape(transfers::Progress progress) override { escaped_ = std::move(progress); }

    int32_t late() override {
        try {
            (void)escaped_(1, 1);
            return PG_OK;
        } catch (const polyglue::RuntimeError& error) {
            return static_cast<int32_t>(error.status());
        }
    }

    int32_t elsewhere(transfers::Progress progress) override {
        int32_t status = PG_OK;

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
    transfers::Progress kept_;
    transfers::Progress escaped_;
};

struct ThreadExecutor {
    std::thread::id owner = std::this_thread::get_id();
    bool any_thread = false;
};

uint8_t PG_CALL is_current(void* cookie) {
    const auto& executor = *static_cast<ThreadExecutor*>(cookie);
    return executor.any_thread || executor.owner == std::this_thread::get_id() ? 1 : 0;
}

pg_status PG_CALL reject(void*, pg_task) {
    return PG_SCHEDULER_REJECTED;
}

void test_cpp_callbacks_keep_their_declared_lifetimes(const std::unique_ptr<transfers::Downloader>& downloader) {
    auto state = std::make_shared<State>();
    CHECK(downloader->run(5, [state](int64_t done, int64_t total) { return ++state->calls < 3 && done <= total; }) == 2);
    CHECK(state->calls == 3);

    downloader->keep([state](int64_t done, int64_t) { return ++state->calls > 3 && done == 7; });
    CHECK(downloader->fire(7));
    state.reset();
    CHECK(released_states == 0);
    downloader->forget();
    CHECK(released_states == 1);

    CHECK(downloader->once([](std::string value) { return value + "!"; }, "go") == "go!");

    downloader->escape([](int64_t, int64_t) { return true; });
    CHECK(downloader->late() == PG_STALE_HANDLE);

    try {
        (void)downloader->run(1, nullptr);
        CHECK(false);
    } catch (const polyglue::RuntimeError& error) {
        CHECK(error.status() == PG_INVALID_ARGUMENT);
    }
}

int c_progress_calls = 0;

pg_status PG_CALL c_progress(void*, int64_t, int64_t, uint8_t* result) {
    ++c_progress_calls;
    *result = 1;
    return PG_OK;
}

void PG_CALL c_destroy(void*) {}

// The provider runs on any thread, while the C caller's callback admits only its owner thread.
void test_reverse_callbacks_keep_independent_affinity(pg_token context) {
    ThreadExecutor caller_executor;
    ThreadExecutor provider_executor{std::this_thread::get_id(), true};
    const pg_executor caller{{PG_ABI_VERSION, sizeof(pg_executor)}, &caller_executor, is_current, reject, nullptr};
    const pg_executor provider{{PG_ABI_VERSION, sizeof(pg_executor)}, &provider_executor, is_current, reject, nullptr};
    pg_token caller_attachment{};
    pg_token provider_attachment{};
    pg_token downloader{};
    pg_token progress{};
    CHECK(pg_context_attach(context, &caller, &caller_attachment) == PG_OK);
    CHECK(pg_context_attach(context, &provider, &provider_attachment) == PG_OK);

    auto implementation = std::unique_ptr<transfers::Downloader>(std::make_unique<Downloader>());
    CHECK(transfers::Downloader::bind(provider_attachment, implementation, &downloader) == PG_OK);
    static const pg_transfers_callback_progress_table table = {{PG_ABI_VERSION, sizeof(pg_transfers_callback_progress_table)}, c_progress};
    CHECK(pg_transfers_callback_progress_bind(caller_attachment, &table, nullptr, c_destroy, &progress) == PG_OK);

    int64_t done = 0;
    CHECK(pg_transfers_call_downloader_run(downloader, 3, progress, &done) == PG_OK && done == 3 && c_progress_calls == 3);

    int32_t status = PG_OK;
    CHECK(pg_transfers_call_downloader_elsewhere(downloader, progress, &status) == PG_OK && status == PG_WRONG_EXECUTOR && c_progress_calls == 3);

    std::thread([downloader] {
        int64_t remote = 0;
        pg_token empty{};
        CHECK(pg_transfers_call_downloader_run(downloader, 1, empty, &remote) == PG_INVALID_ARGUMENT);
    }).join();

    CHECK(pg_provider_release(progress) == PG_OK);
    CHECK(pg_provider_release(downloader) == PG_OK);
    CHECK(pg_attachment_close(caller_attachment) == PG_OK && pg_attachment_release(caller_attachment) == PG_OK);
    CHECK(pg_attachment_close(provider_attachment) == PG_OK && pg_attachment_release(provider_attachment) == PG_OK);
}

}  // namespace

int main() {
    pg_token context{};
    CHECK(pg_context_open(&context) == PG_OK);

    pg_token owner{};
    auto implementation = std::unique_ptr<transfers::Downloader>(std::make_unique<Downloader>());
    CHECK(transfers::Downloader::bind(context, implementation, &owner) == PG_OK);

    {
        const auto downloader = transfers::Downloader::connect(owner);
        test_cpp_callbacks_keep_their_declared_lifetimes(downloader);
    }

    test_reverse_callbacks_keep_independent_affinity(context);
    CHECK(pg_provider_release(owner) == PG_OK);
    CHECK(pg_context_close(context) == PG_OK);
    CHECK(pg_context_release(context) == PG_OK);
    std::puts("Callbacks passed");
}
