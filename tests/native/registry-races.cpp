#include <polyglue/abi.h>
#include <polyglue/registry.h>

#include <atomic>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <source_location>
#include <thread>
#include <vector>

namespace polyglue::tests {

// Callers racing registration changes either pin a provider before its removal or see the new stack, and every provider is destroyed once.
class RegistryRaces {
   public:
    struct Table {
        polyglue_abi_header header;
        polyglue_status(POLYGLUE_CALL* name)(void* cookie, std::int32_t* out);
    };

    struct Device {
        std::int32_t name;
        std::atomic<int> destroyed{0};
    };

    void run() {
        check(polyglue_context_open(&context) == POLYGLUE_OK);
        check(polyglue_registry_default(context, &registry) == POLYGLUE_OK);
        check(polyglue_registry_get(registry, key(), POLYGLUE_LOOKUP_DYNAMIC, &dynamic) == POLYGLUE_OK);

        std::vector<std::thread> callers;

        for (int index = 0; index < 4; ++index) {
            callers.emplace_back([this] { call(); });
        }

        churn();
        stopping.store(true, std::memory_order_release);

        for (auto& caller : callers) {
            caller.join();
        }

        check(polyglue_provider_release(dynamic) == POLYGLUE_OK);
        check(polyglue_registry_release(registry) == POLYGLUE_OK);
        check(polyglue_context_close(context) == POLYGLUE_OK);
        check(polyglue_context_release(context) == POLYGLUE_OK);

        // The base provider is displaced by every replacement and once more when its last registration goes.
        const auto replacements = (rounds + 2) / 3;
        check(devices[0].destroyed.load() == replacements + 1);
        check(devices[1].destroyed.load() == 1 && devices[2].destroyed.load() == 1);
    }

   private:
    static constexpr int rounds = 2000;

    static void check(bool condition, std::source_location location = std::source_location::current()) {
        if (!condition) {
            std::fprintf(stderr, "registry-races failed at line %u\n", static_cast<unsigned>(location.line()));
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

    static polyglue_service_key key() {
        static const std::uint8_t identity[] = "devices.DeviceService";
        return {{identity, sizeof(identity) - 1}, {{1}}, sizeof(Table)};
    }

    void churn() {
        auto base = install(devices[0]);

        for (int round = 0; round < rounds; ++round) {
            auto& device = devices[1 + round % 2];
            device.destroyed.store(0);
            polyglue_token registration{};
            const auto owner = create(device);
            const auto policy = round % 3 == 0 ? POLYGLUE_REGISTRATION_REPLACE : POLYGLUE_REGISTRATION_SCOPED_OVERRIDE;
            check(polyglue_registry_register(registry, key(), owner, policy, &registration) == POLYGLUE_OK);
            check(polyglue_provider_release(owner) == POLYGLUE_OK);
            check(polyglue_registration_release(registration) == POLYGLUE_OK);

            while (device.destroyed.load() != 1) {
                std::this_thread::yield();
            }

            if (policy == POLYGLUE_REGISTRATION_REPLACE) {
                check(polyglue_registration_release(base) == POLYGLUE_OK);
                base = install(devices[0]);
            }
        }

        check(polyglue_registration_release(base) == POLYGLUE_OK);
    }

    polyglue_token install(Device& device) {
        const auto owner = create(device);
        polyglue_token registration{};
        check(polyglue_registry_register(registry, key(), owner, POLYGLUE_REGISTRATION_REJECT, &registration) == POLYGLUE_OK);
        check(polyglue_provider_release(owner) == POLYGLUE_OK);
        return registration;
    }

    polyglue_token create(Device& device) {
        const polyglue_provider_descriptor descriptor = {{POLYGLUE_ABI_VERSION, sizeof(polyglue_provider_descriptor)}, {{1}}, &table.header, &device, destroy, 0, nullptr};
        polyglue_token owner{};
        check(polyglue_provider_create(context, &descriptor, &owner) == POLYGLUE_OK);
        return owner;
    }

    void call() {
        while (!stopping.load(std::memory_order_acquire)) {
            polyglue_provider_call entered{};
            const auto status = polyglue_provider_enter(dynamic, {{1}}, sizeof(Table), &entered);

            if (status == POLYGLUE_MISSING_SERVICE) {
                continue;
            }

            check(status == POLYGLUE_OK);
            std::int32_t name = 0;
            check(static_cast<const Table*>(static_cast<const void*>(entered.table))->name(entered.cookie, &name) == POLYGLUE_OK);
            check(name >= 1 && name <= 3);
            check(polyglue_provider_leave(entered.pin) == POLYGLUE_OK);
        }
    }

    const Table table{{POLYGLUE_ABI_VERSION, sizeof(Table)}, read};
    Device devices[3]{{1}, {2}, {3}};
    polyglue_token context{};
    polyglue_token registry{};
    polyglue_token dynamic{};
    std::atomic<bool> stopping{false};
};

}  // namespace polyglue::tests

int main() {
    polyglue::tests::RegistryRaces races;
    races.run();
    return 0;
}
