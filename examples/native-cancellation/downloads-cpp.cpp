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

namespace {

using downloads::Downloader;

class Provider final : public Downloader::Provider {
   public:
    int32_t probe(int32_t size, polyglue::CancellationToken cancellation) override {
        ++entries;
        return cancellation.requested() ? -1 : size;
    }

    void download(int32_t size, polyglue::CancellationToken cancellation, polyglue::Completion<int32_t> completion) override {
        ++entries;

        if (size > 0) {
            CHECK(completion.complete(size) == PG_OK);
            return;
        }

        token.emplace(std::move(cancellation));
        pending.emplace(std::move(completion));
    }

    int entries = 0;
    std::optional<polyglue::CancellationToken> token;
    std::optional<polyglue::Completion<int32_t>> pending;
};

polyglue::RuntimeError failure(auto&& action) {
    try {
        action();
    } catch (const polyglue::RuntimeError& error) {
        return error;
    }

    std::fprintf(stderr, "Expected a runtime error\n");
    std::abort();
}

}  // namespace

// A declared token reaches the provider without cancel authority, a cancelled token prevents entry, and the async start observes it.
int main() {
    pg_token context{};
    pg_token owner{};
    CHECK(pg_context_open(&context) == PG_OK);
    auto implementation = std::make_unique<Provider>();
    auto* provider = implementation.get();
    std::unique_ptr<Downloader::Provider> bound = std::move(implementation);
    CHECK(Downloader::bind(context, bound, &owner) == PG_OK);

    {
        const auto client = Downloader::connect(context, owner);
        polyglue::CancellationSource source(context);
        const auto token = source.token();
        CHECK(client->probe(5, token) == 5 && client->download(7, token).get() == 7 && provider->entries == 2);

        auto pending = client->download(0, token);
        CHECK(provider->token && !provider->token->requested());
        source.cancel();
        CHECK(provider->token->requested() && token.requested());
        CHECK(failure([&] { (void)pending.get(); }).status() == PG_CANCELLED);
        (void)provider->pending->complete(1);
        provider->pending.reset();
        provider->token.reset();

        const auto entries = provider->entries;
        CHECK(failure([&] { (void)client->probe(5, token); }).status() == PG_CANCELLED);
        CHECK(failure([&] { (void)client->download(5, token).get(); }).status() == PG_CANCELLED);
        CHECK(provider->entries == entries);

        polyglue::CancellationSource released(context);
        const auto survivor = released.token();
        {
            const auto copy = survivor;
            CHECK(!copy.requested());
        }
        CHECK(client->probe(3, survivor) == 3 && !survivor.requested());
    }

    CHECK(pg_provider_release(owner) == PG_OK);
    CHECK(pg_context_close(context) == PG_OK && pg_context_release(context) == PG_OK);
    std::puts("C++ cancellation passed");
}
