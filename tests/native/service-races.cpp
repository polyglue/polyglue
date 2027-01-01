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

// Callers racing sets and clears either pin an implementation before it leaves or see the new slot, and every implementation is destroyed once.
class ServiceRaces {
   public:
    struct Table {
        abi::AbiHeader header;
        abi::Status(POLYGLUE_CALL* name)(void* cookie, std::int32_t* out);
    };

    struct Device {
        std::int32_t name;
        std::atomic<int> destroyed{0};
    };

    void run() {
        check(polyglue_runtime_context(&context, nullptr) == Status::Ok);
        check(polyglue_service_get(key(), &reference, nullptr) == Status::Ok);

        std::vector<std::thread> workers;

        for (int index = 0; index < 4; ++index) {
            workers.emplace_back([this] { call(); });
        }

        churn();
        stopping.store(true, std::memory_order_release);

        for (auto& worker : workers) {
            worker.join();
        }

        check(polyglue_service_clear(key(), nullptr) == Status::Ok);
        check(polyglue_provider_release(reference, nullptr) == Status::Ok);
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

    static abi::Status POLYGLUE_CALL read(void* cookie, std::int32_t* out) {
        *out = static_cast<Device*>(cookie)->name;
        return Status::Ok;
    }

    static void POLYGLUE_CALL destroy(void* cookie) {
        static_cast<Device*>(cookie)->destroyed.fetch_add(1);
    }

    static abi::ServiceKey key() {
        static const std::uint8_t identity[] = "devices.RacingService";
        return {{identity, sizeof(identity) - 1}, {{1}}, sizeof(Table)};
    }

    void churn() {
        for (int round = 0; round < rounds; ++round) {
            auto& device = devices[round % 2];
            const abi::ProviderDescriptor descriptor = {{abi::abiVersion, sizeof(abi::ProviderDescriptor)}, {{1}}, &table.header, &device, destroy, 0, nullptr};
            abi::Token owner{};
            check(polyglue_provider_create(context, &descriptor, &owner, nullptr) == Status::Ok);
            check(polyglue_service_set(key(), owner, nullptr) == Status::Ok);
            check(polyglue_provider_release(owner, nullptr) == Status::Ok);

            if (round % 5 == 0) {
                check(polyglue_service_clear(key(), nullptr) == Status::Ok);
            }
        }
    }

    void call() {
        while (!stopping.load(std::memory_order_acquire)) {
            abi::ProviderCall entered{};
            const auto status = polyglue_provider_enter(reference, {{1}}, sizeof(Table), &entered, nullptr);

            if (status == Status::MissingService) {
                continue;
            }

            check(status == Status::Ok);
            std::int32_t name = 0;
            check(static_cast<const Table*>(static_cast<const void*>(entered.table))->name(entered.cookie, &name) == Status::Ok);
            check(name == 1 || name == 2);
            check(polyglue_provider_leave(entered.pin, nullptr) == Status::Ok);
        }
    }

    const Table table{{abi::abiVersion, sizeof(Table)}, read};
    Device devices[2]{{1}, {2}};
    abi::Token context{};
    abi::Token reference{};
    std::atomic<bool> stopping{false};
};

}  // namespace polyglue::tests

int main() {
    polyglue::tests::ServiceRaces races;
    races.run();
    return 0;
}
