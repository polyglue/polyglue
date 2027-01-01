#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <future>
#include <memory>
#include <polyglue/service-registry.hpp>
#include <span>
#include <string>
#include <thread>
#include <ticker/Broker.hpp>
#include <ticker/Exchange.hpp>
#include <ticker/Quote.hpp>
#include <ticker/Ticker.hpp>
#include <utility>
#include <vector>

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
class Ticker final : public ticker::Ticker {
   public:
    ~Ticker() override {
        for (auto& worker : storedWorkers) {
            worker.join();
        }
    }

    void quotes(int32_t count, polyglue::Completion<Quotes> completion) override {
        auto [producer, source] = Quotes::create(2);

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
    Snapshots snapshots() override {
        auto [producer, source] = Snapshots::create(2);
        const std::vector<std::uint8_t> bytes{1, 2, 3};
        auto data = polyglue::DataRef::copy(bytes);
        data.read([this](std::span<const std::uint8_t> view) { storage = view.data(); });
        sent = std::thread([producer = std::move(producer), data = std::move(data)]() mutable {
            CHECK(producer.send(data) == polyglue::Status::Ok);
            data = polyglue::DataRef();
            CHECK(producer.end() == polyglue::Status::Ok);
        });
        return std::move(source);
    }

    Brokers brokers() override {
        auto [producer, source] = Brokers::create(2);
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
    std::thread sent;
    std::thread sentBrokers;
};

}  // namespace ticker::check

using ticker::check::Exchange;
using ticker::check::Ticker;

// An async operation returns a stream source that moves to the caller once, and an unclaimed source is released.
int main() {
    polyglue::ServiceRegistry::set<ticker::Ticker>(std::make_shared<Ticker>());

    {
        const auto client = polyglue::ServiceRegistry::get<ticker::Ticker>();
        auto quotes = client->quotes(3).get().subscribe();
        quotes.request(3);

        for (int32_t index = 0; index < 3; ++index) {
            const auto quote = quotes.next();
            CHECK(quote && quote->symbol == "Q" + std::to_string(index) && quote->price == index * 100);
        }

        CHECK(!quotes.next());

        // A reader that never waits in next asks for one quote with its watch, which runs on the worker that sends it, or at once when the quote is already there.
        auto watched = client->quotes(2).get().subscribe();

        for (const int32_t price : {0, 100}) {
            const auto ready = std::make_shared<std::promise<void>>();
            watched.watch([ready] { ready->set_value(); });
            ready->get_future().wait();
            CHECK(watched.next()->price == price);
        }

        CHECK(!watched.next());

        {
            auto unclaimed = client->quotes(5);
            (void)unclaimed;
        }
    }

    // Clearing the slot releases the provider and joins its workers, which ends only because the unclaimed source was released.
    polyglue::ServiceRegistry::clear<ticker::Ticker>();

    const auto exchange = std::make_shared<Exchange>();
    polyglue::ServiceRegistry::set<ticker::Exchange>(exchange);

    {
        const auto client = polyglue::ServiceRegistry::get<ticker::Exchange>();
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

    polyglue::ServiceRegistry::clear<ticker::Exchange>();
    std::puts("C++ async streams passed");
}
