#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <span>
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

namespace ticker::check {

using Quotes = decltype(std::declval<ticker::Ticker&>().quotes(0).get());

// The provider moves the stream source into its completion and keeps producing from a worker.
class Ticker final : public ticker::Ticker::Provider {
   public:
    explicit Ticker(polyglue_token context) : storedContext(context) {}

    ~Ticker() override {
        for (auto& worker : storedWorkers) {
            worker.join();
        }
    }

    void quotes(int32_t count, polyglue::Completion<Quotes> completion) override {
        auto [producer, source] = Quotes::create(storedContext, 2);

        storedWorkers.emplace_back([count, producer = std::move(producer)]() mutable {
            for (int32_t index = 0; index < count; ++index) {
                const auto status = producer.send(ticker::Quote{"Q" + std::to_string(index), index * 100});

                // The caller released an unclaimed source, so the stream rejects further items.
                if (status != polyglue::Status::Ok) {
                    return;
                }
            }

            CHECK(producer.end() == polyglue::Status::Ok);
        });

        CHECK(completion.complete(std::move(source)) == polyglue::Status::Ok);
    }

   private:
    polyglue_token storedContext;
    std::vector<std::thread> storedWorkers;
};

using Snapshots = decltype(std::declval<ticker::Exchange&>().snapshots());
using Brokers = decltype(std::declval<ticker::Exchange&>().brokers());

class Broker final : public ticker::Broker {
   public:
    std::string name() override { return "Ana"; }
};

// Each item retains its own owner, so the provider drops its references right after sending.
class Exchange final : public ticker::Exchange {
   public:
    explicit Exchange(polyglue_token context) : storedContext(context) {}

    Snapshots snapshots() override {
        auto [producer, source] = Snapshots::create(storedContext, 2);
        const std::vector<std::uint8_t> bytes{1, 2, 3};
        auto data = polyglue::DataRef::copy(storedContext, bytes);
        data.read([this](std::span<const std::uint8_t> view) { storage = view.data(); });
        sent = std::thread([producer = std::move(producer), data = std::move(data)]() mutable {
            CHECK(producer.send(data) == polyglue::Status::Ok);
            data = polyglue::DataRef();
            CHECK(producer.end() == polyglue::Status::Ok);
        });
        return std::move(source);
    }

    Brokers brokers() override {
        auto [producer, source] = Brokers::create(storedContext, 2);
        broker = std::make_shared<Broker>();
        sentBrokers = std::thread([producer = std::move(producer), item = broker]() mutable {
            CHECK(producer.send(item) == polyglue::Status::Ok);
            item.reset();
            CHECK(producer.end() == polyglue::Status::Ok);
        });
        return std::move(source);
    }

    void join() {
        sent.join();
        sentBrokers.join();
    }

    const std::uint8_t* storage = nullptr;
    std::shared_ptr<ticker::Broker> broker;

   private:
    polyglue_token storedContext;
    std::thread sent;
    std::thread sentBrokers;
};

}  // namespace ticker::check

using ticker::check::Ticker;
using ticker::check::Exchange;

// An async operation returns a stream source that moves to the caller once, and an unclaimed source is released.
int main() {
    polyglue_token context{};
    polyglue_token owner{};
    CHECK(polyglue_context_open(&context) == POLYGLUE_OK);
    std::unique_ptr<ticker::Ticker::Provider> bound = std::make_unique<Ticker>(context);
    CHECK(ticker::Ticker::bind(context, bound, &owner) == POLYGLUE_OK);

    {
        const auto client = ticker::Ticker::connect(owner);
        auto quotes = client->quotes(3).get().subscribe();
        quotes.request(3);

        for (int32_t index = 0; index < 3; ++index) {
            const auto quote = quotes.next();
            CHECK(quote && quote->symbol == "Q" + std::to_string(index) && quote->price == index * 100);
        }

        CHECK(!quotes.next());

        {
            auto unclaimed = client->quotes(5);
            (void)unclaimed;
        }
    }

    // Releasing the provider joins its workers, which ends only because the unclaimed source was released.
    CHECK(polyglue_provider_release(owner) == POLYGLUE_OK);

    polyglue_token exchangeOwner{};
    auto exchangeImplementation = std::make_unique<Exchange>(context);
    auto* exchange = exchangeImplementation.get();
    auto boundExchange = std::unique_ptr<ticker::Exchange>(std::move(exchangeImplementation));
    CHECK(ticker::Exchange::bind(context, boundExchange, &exchangeOwner) == POLYGLUE_OK);

    {
        const auto client = ticker::Exchange::connect(exchangeOwner);
        auto snapshots = client->snapshots().subscribe();
        snapshots.request(1);
        const auto snapshot = snapshots.next();
        const std::uint8_t* received = nullptr;
        snapshot->read([&received](std::span<const std::uint8_t> view) { received = view.data(); });
        CHECK(received == exchange->storage && snapshot->size() == 3 && !snapshots.next());

        auto brokers = client->brokers().subscribe();
        brokers.request(1);
        const auto broker = brokers.next();
        CHECK(broker && broker->get() == exchange->broker.get() && (*broker)->name() == "Ana" && !brokers.next());
        exchange->join();
        exchange->broker.reset();
    }

    CHECK(polyglue_provider_release(exchangeOwner) == POLYGLUE_OK);
    CHECK(polyglue_context_close(context) == POLYGLUE_OK && polyglue_context_release(context) == POLYGLUE_OK);
    std::puts("C++ async streams passed");
}
