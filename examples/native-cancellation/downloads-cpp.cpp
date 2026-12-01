#include "polyglue-native.hpp"

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <optional>
#include <utility>

#define CHECK(condition)                                                                 \
    do {                                                                                 \
        if (!(condition)) {                                                              \
            std::fprintf(stderr, "Check failed at line %d: %s\n", __LINE__, #condition); \
            std::abort();                                                                \
        }                                                                                \
    } while (0)

using downloads::Downloader;

namespace downloads::check {

class Provider final : public Downloader::Provider {
   public:
    int32_t probe(int32_t size, polyglue::CancellationToken cancellation) override {
        ++entries;
        return cancellation.requested() ? -1 : size;
    }

    void download(int32_t size, polyglue::CancellationToken cancellation, polyglue::Completion<int32_t> completion) override {
        ++entries;

        if (size > 0) {
            CHECK(completion.complete(size) == polyglue::Status::Ok);
            return;
        }

        token.emplace(std::move(cancellation));
        pending.emplace(std::move(completion));
    }

    int entries = 0;
    std::optional<polyglue::CancellationToken> token;
    std::optional<polyglue::Completion<int32_t>> pending;
};

class Failures {
   public:
    static polyglue::RuntimeError of(auto&& action) {
        try {
            action();
        } catch (const polyglue::RuntimeError& error) {
            return error;
        }

        std::fprintf(stderr, "Expected a runtime error\n");
        std::abort();
    }
};

}  // namespace downloads::check

using downloads::check::Provider;
using downloads::check::Failures;

// A declared token reaches the provider without cancel authority, a cancelled token prevents entry, and the async start observes it.
int main() {
    polyglue_token context{};
    polyglue_token owner{};
    CHECK(polyglue_context_open(&context) == POLYGLUE_OK);
    auto implementation = std::make_unique<Provider>();
    auto* provider = implementation.get();
    std::unique_ptr<Downloader::Provider> bound = std::move(implementation);
    CHECK(Downloader::bind(context, bound, &owner) == POLYGLUE_OK);

    {
        const auto client = Downloader::connect(owner);
        polyglue::CancellationSource source(context);
        const auto token = source.token();
        CHECK(client->probe(5, token) == 5 && client->download(7, token).get() == 7 && provider->entries == 2);

        auto pending = client->download(0, token);
        CHECK(provider->token && !provider->token->requested());
        source.cancel();
        CHECK(provider->token->requested() && token.requested());
        CHECK(Failures::of([&] { (void)pending.get(); }).status() == polyglue::Status::Cancelled);
        (void)provider->pending->complete(1);
        provider->pending.reset();
        provider->token.reset();

        const auto entries = provider->entries;
        CHECK(Failures::of([&] { (void)client->probe(5, token); }).status() == polyglue::Status::Cancelled);
        CHECK(Failures::of([&] { (void)client->download(5, token).get(); }).status() == polyglue::Status::Cancelled);
        CHECK(provider->entries == entries);

        polyglue::CancellationSource released(context);
        const auto survivor = released.token();
        {
            const auto copy = survivor;
            CHECK(!copy.requested());
        }
        CHECK(client->probe(3, survivor) == 3 && !survivor.requested());
    }

    CHECK(polyglue_provider_release(owner) == POLYGLUE_OK);
    CHECK(polyglue_context_close(context) == POLYGLUE_OK && polyglue_context_release(context) == POLYGLUE_OK);
    std::puts("C++ cancellation passed");
}
