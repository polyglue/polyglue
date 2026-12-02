#include <polyglue/abi.h>
#include <polyglue/service.h>

#include <atomic>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <source_location>
#include <thread>
#include <vector>

namespace polyglue::tests {

// Callers racing sets, clears, notifications and observation closes either pin an implementation before it leaves or see the new slot, every implementation is destroyed once and observers never overlap.
class ServiceRaces {
   public:
    struct Table {
        polyglue_abi_header header;
        polyglue_status(POLYGLUE_CALL* name)(void* cookie, std::int32_t* out);
    };

    struct Device {
        std::int32_t name;
        std::atomic<int> destroyed{0};
    };

    struct Watcher {
        std::atomic<int> running{0};
        std::atomic<int> signals{0};
        std::atomic<int> destroyed{0};
    };

    void run() {
        check(polyglue_runtime_context(&context) == POLYGLUE_OK);
        check(polyglue_service_get(key(), &reference) == POLYGLUE_OK);

        std::vector<std::thread> workers;

        for (int index = 0; index < 4; ++index) {
            workers.emplace_back([this] { call(); });
        }

        workers.emplace_back([this] { notify(); });
        workers.emplace_back([this] { observe(); });
        churn();
        stopping.store(true, std::memory_order_release);

        for (auto& worker : workers) {
            worker.join();
        }

        check(polyglue_service_clear(key()) == POLYGLUE_OK);
        check(polyglue_provider_release(reference) == POLYGLUE_OK);
        check(devices[0].destroyed.load() == rounds / 2 && devices[1].destroyed.load() == rounds / 2);
    }

   private:
    static constexpr int rounds = 2000;

    static void check(bool condition, std::source_location location = std::source_location::current()) {
        if (!condition) {
            std::fprintf(stderr, "service-races failed at line %u\n", static_cast<unsigned>(location.line()));
            std::abort();
        }
    }

    static polyglue_status POLYGLUE_CALL read(void* cookie, std::int32_t* out) {
        *out = static_cast<Device*>(cookie)->name;
        return POLYGLUE_OK;
    }

    static void POLYGLUE_CALL destroy(void* cookie) {
        static_cast<Device*>(cookie)->destroyed.fetch_add(1);
    }

    static void POLYGLUE_CALL signaled(void* data) {
        auto* watcher = static_cast<Watcher*>(data);
        check(watcher->running.fetch_add(1) == 0);
        watcher->signals.fetch_add(1);
        watcher->running.fetch_sub(1);
    }

    static void POLYGLUE_CALL released(void* data) {
        auto* watcher = static_cast<Watcher*>(data);
        check(watcher->running.load() == 0);
        watcher->destroyed.fetch_add(1);
    }

    static polyglue_service_key key() {
        static const std::uint8_t identity[] = "devices.RacingService";
        return {{identity, sizeof(identity) - 1}, {{1}}, sizeof(Table)};
    }

    void churn() {
        for (int round = 0; round < rounds; ++round) {
            auto& device = devices[round % 2];
            const polyglue_provider_descriptor descriptor = {{POLYGLUE_ABI_VERSION, sizeof(polyglue_provider_descriptor)}, {{1}}, &table.header, &device, destroy, 0, nullptr};
            polyglue_token owner{};
            check(polyglue_provider_create(context, &descriptor, &owner) == POLYGLUE_OK);
            check(polyglue_service_set(key(), owner) == POLYGLUE_OK);
            check(polyglue_provider_release(owner) == POLYGLUE_OK);

            if (round % 5 == 0) {
                check(polyglue_service_clear(key()) == POLYGLUE_OK);
            }
        }
    }

    void call() {
        while (!stopping.load(std::memory_order_acquire)) {
            polyglue_provider_call entered{};
            const auto status = polyglue_provider_enter(reference, {{1}}, sizeof(Table), &entered, nullptr);

            if (status == POLYGLUE_MISSING_SERVICE) {
                continue;
            }

            check(status == POLYGLUE_OK);
            std::int32_t name = 0;
            check(static_cast<const Table*>(static_cast<const void*>(entered.table))->name(entered.cookie, &name) == POLYGLUE_OK);
            check(name == 1 || name == 2);
            check(polyglue_provider_leave(entered.pin) == POLYGLUE_OK);
        }
    }

    void notify() {
        while (!stopping.load(std::memory_order_acquire)) {
            check(polyglue_service_notify(key()) == POLYGLUE_OK);
        }
    }

    void observe() {
        while (!stopping.load(std::memory_order_acquire)) {
            Watcher watcher;
            polyglue_notification notification{&watcher, signaled, released};
            polyglue_token observation{};
            check(polyglue_service_observe(context, key(), &notification, &observation) == POLYGLUE_OK);
            std::this_thread::yield();
            check(polyglue_service_observation_close(observation) == POLYGLUE_OK);

            // Destroy may run on a signaling thread after close returns, so the watcher must outlive it.
            while (watcher.destroyed.load() == 0) {
                std::this_thread::yield();
            }

            check(watcher.destroyed.load() == 1 && watcher.running.load() == 0);
        }
    }

    const Table table{{POLYGLUE_ABI_VERSION, sizeof(Table)}, read};
    Device devices[2]{{1}, {2}};
    polyglue_token context{};
    polyglue_token reference{};
    std::atomic<bool> stopping{false};
};

}  // namespace polyglue::tests

int main() {
    polyglue::tests::ServiceRaces races;
    races.run();
    return 0;
}
