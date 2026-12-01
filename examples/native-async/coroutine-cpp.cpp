#include <coroutine>
#include <cstdio>
#include <cstdlib>
#include <exception>
#include <memory>
#include <optional>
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

using app::async_example::Messages;

namespace app::async_example::check {

// A minimal eager coroutine that records its result and the thread that finished it.
struct Task {
    struct promise_type {
        std::optional<std::string> value;
        std::exception_ptr error;
        std::thread::id finished;

        Task get_return_object() { return Task{std::coroutine_handle<promise_type>::from_promise(*this)}; }
        std::suspend_never initial_suspend() noexcept { return {}; }
        std::suspend_always final_suspend() noexcept { return {}; }
        void return_value(std::string text) {
            value = std::move(text);
            finished = std::this_thread::get_id();
        }
        void unhandled_exception() { error = std::current_exception(); }
    };

    explicit Task(std::coroutine_handle<promise_type> handle) : handle(handle) {}
    Task(Task&& other) noexcept : handle(std::exchange(other.handle, {})) {}
    ~Task() {
        if (handle) {
            handle.destroy();
        }
    }

    std::coroutine_handle<promise_type> handle;
};

class Echo final : public Messages::Provider {
   public:
    void echo(app::async_example::Message input, polyglue::Completion<app::async_example::Message> completion) override {
        if (completion.complete(input) != polyglue::Status::Ok) {
            std::abort();
        }
    }

    void text(std::string input, polyglue::Completion<std::string> completion) override {
        if (input == "inline") {
            CHECK(completion.complete(input) == polyglue::Status::Ok);
            return;
        }

        pending = std::make_unique<polyglue::Completion<std::string>>(std::move(completion));
        value = std::move(input);
    }

    std::unique_ptr<polyglue::Completion<std::string>> pending;
    std::string value;
};

class Relay {
   public:
    static Task run(Messages& client, std::string text) {
        auto first = co_await client.text(std::move(text));
        co_return first + "!";
    }
};

}  // namespace app::async_example::check

using app::async_example::check::Echo;
using app::async_example::check::Relay;

int main() {
    polyglue_token context{};
    polyglue_token owner{};
    auto implementation = std::make_unique<Echo>();
    auto* echo = implementation.get();
    std::unique_ptr<Messages::Provider> provider = std::move(implementation);
    CHECK(polyglue_context_open(&context) == POLYGLUE_OK && Messages::bind(context, provider, &owner) == POLYGLUE_OK);
    auto client = Messages::connect(owner);

    auto ready = Relay::run(*client, "inline");
    CHECK(ready.handle.done() && ready.handle.promise().value == "inline!" && ready.handle.promise().finished == std::this_thread::get_id());

    auto delayed = Relay::run(*client, "later");
    CHECK(!delayed.handle.done() && echo->pending);
    std::thread providerThread([echo] { CHECK(echo->pending->complete(echo->value) == polyglue::Status::Ok); });
    const auto providerId = providerThread.get_id();
    providerThread.join();
    CHECK(delayed.handle.done() && !delayed.handle.promise().error);
    CHECK(delayed.handle.promise().value == "later!" && delayed.handle.promise().finished == providerId);

    echo->pending.reset();
    client.reset();
    CHECK(polyglue_provider_release(owner) == POLYGLUE_OK && polyglue_context_close(context) == POLYGLUE_OK && polyglue_context_release(context) == POLYGLUE_OK);
    std::puts("Coroutines passed");
}
