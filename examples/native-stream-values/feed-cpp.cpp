#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <optional>
#include <string>
#include <thread>
#include <utility>
#include <vector>

#include "polyglue-native.hpp"

#define CHECK(condition)                                                                 \
    do {                                                                                 \
        if (!(condition)) {                                                              \
            std::fprintf(stderr, "Check failed at line %d: %s\n", __LINE__, #condition); \
            std::abort();                                                                \
        }                                                                                \
    } while (0)

namespace feed::check {

using Titles = decltype(std::declval<feed::Feed&>().titles());
using Posts = decltype(std::declval<feed::Feed&>().posts(0));
using Batches = decltype(std::declval<feed::Feed&>().batches());

// Workers send items as demand arrives, and each item is a snapshot that outlives the worker's own values.
class Feed final : public feed::Feed {
   public:
    explicit Feed(polyglue_token context) : storedContext(context) {}

    ~Feed() override {
        for (auto& worker : workers) {
            worker.join();
        }
    }

    Titles titles() override {
        auto [producer, source] = Titles::create(storedContext, 4);

        workers.emplace_back([producer = std::move(producer)]() mutable {
            for (const auto* title : {"first", "", "\xc3\xa9t\xc3\xa9"}) {
                CHECK(producer.send(std::string(title)) == polyglue::Status::Ok);
            }

            CHECK(producer.send(std::string("\xff")) == polyglue::Status::InvalidArgument);
            CHECK(producer.end() == polyglue::Status::Ok);
        });

        return std::move(source);
    }

    Posts posts(int32_t count) override {
        auto [producer, source] = Posts::create(storedContext, 2);

        workers.emplace_back([count, producer = std::move(producer)]() mutable {
            for (int32_t index = 0; index < count; ++index) {
                feed::Post post{"post " + std::to_string(index), {"a", std::string(static_cast<std::size_t>(index), 'x')}, index % 2 == 0 ? std::optional<int32_t>(index) : std::nullopt};
                CHECK(producer.send(post) == polyglue::Status::Ok);
            }

            CHECK(producer.end() == polyglue::Status::Ok);
        });

        return std::move(source);
    }

    Batches batches() override {
        auto [producer, source] = Batches::create(storedContext, 2);

        workers.emplace_back([producer = std::move(producer)]() mutable {
            CHECK(producer.send({1, 2, 3}) == polyglue::Status::Ok && producer.send({}) == polyglue::Status::Ok && producer.end() == polyglue::Status::Ok);
        });

        return std::move(source);
    }

    // Items still queued when the consumer releases the stream are dropped and released by the stream.
    Posts pending() override {
        auto [producer, source] = Posts::create(storedContext, 4);

        workers.emplace_back([producer = std::move(producer)]() mutable {
            CHECK(producer.send(feed::Post{"kept", {"one", "two"}, 7}) == polyglue::Status::Ok);
            (void)producer.send(feed::Post{"dropped", {"three"}, std::nullopt});
            (void)producer.end();
        });

        return std::move(source);
    }

   private:
    polyglue_token storedContext;
    std::vector<std::thread> workers;
};

}  // namespace feed::check

using feed::check::Feed;

// Owned stream elements are copied into items that the consumer releases after reading, and items left in a stream are released with it.
int main() {
    polyglue_token context{};
    polyglue_token owner{};
    CHECK(polyglue_context_open(&context) == POLYGLUE_OK);
    auto implementation = std::unique_ptr<feed::Feed>(std::make_unique<Feed>(context));
    CHECK(feed::Feed::bind(context, implementation, &owner) == POLYGLUE_OK);

    {
        const auto client = feed::Feed::connect(owner);
        auto titles = client->titles().subscribe();
        titles.request(10);
        CHECK(titles.next() == std::string("first") && titles.next() == std::string() && titles.next() == std::string("\xc3\xa9t\xc3\xa9") && !titles.next());

        auto posts = client->posts(3).subscribe();
        posts.request(3);

        for (int32_t index = 0; index < 3; ++index) {
            const auto post = posts.next();
            CHECK(post && post->title == "post " + std::to_string(index) && post->tags.size() == 2 && post->tags[1].size() == static_cast<std::size_t>(index));
            CHECK(post->score.has_value() == (index % 2 == 0));
        }

        CHECK(!posts.next());

        auto batches = client->batches().subscribe();
        batches.request(2);
        CHECK(batches.next() == (std::vector<int32_t>{1, 2, 3}) && batches.next() == std::vector<int32_t>{} && !batches.next());

        auto pending = client->pending().subscribe();
        pending.request(2);
        CHECK(pending.next()->title == "kept");
    }

    CHECK(polyglue_provider_release(owner) == POLYGLUE_OK);
    CHECK(polyglue_context_close(context) == POLYGLUE_OK && polyglue_context_release(context) == POLYGLUE_OK);
    std::puts("C++ stream values passed");
}
