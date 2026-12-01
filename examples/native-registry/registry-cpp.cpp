#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <mutex>
#include <polyglue/service-registry.hpp>
#include <source_location>
#include <string>
#include <utility>

#include "polyglue-native.hpp"

namespace devices::example {

// The device keeps its data behind its own lock, because other languages call it from their threads.
class BatteryDevice final : public DeviceService {
   public:
    explicit BatteryDevice(std::string name) : storedName(std::move(name)) {}

    std::string deviceName() override { return storedName; }

    std::int32_t batteryLevel() override {
        const std::lock_guard lock(mutex);
        return level;
    }

    void drain(std::int32_t amount) {
        {
            const std::lock_guard lock(mutex);
            level -= amount;
        }

        polyglue::ServiceRegistry::notify<DeviceService>();
    }

   private:
    const std::string storedName;
    std::mutex mutex;
    std::int32_t level = 100;
};

class EchoDownloader final : public Downloader::Provider {
   public:
    void fetch(std::string url, polyglue::Completion<std::string> completion) override { (void)completion.complete("downloaded " + url); }
};

class RegistryExample {
   public:
    void run() {
        lastSetWins();
        observeChanges();
        callAsyncService();
        std::puts("C++ service slots passed");
    }

   private:
    static void check(bool condition, std::source_location location = std::source_location::current()) {
        if (!condition) {
            std::fprintf(stderr, "Check failed at line %u\n", static_cast<unsigned>(location.line()));
            std::abort();
        }
    }

    static polyglue_status failure(auto&& action) {
        try {
            action();
        } catch (const polyglue::RuntimeError& error) {
            return polyglue::StatusCode::code(error.status());
        }

        return POLYGLUE_OK;
    }

    // A service obtained before any layer sets it reaches whichever implementation was set last, and clearing never restores an earlier one.
    void lastSetWins() {
        const auto device = polyglue::ServiceRegistry::get<DeviceService>();
        check(!polyglue::ServiceRegistry::contains<DeviceService>());
        check(failure([&] { device->deviceName(); }) == POLYGLUE_MISSING_SERVICE);

        polyglue::ServiceRegistry::set<DeviceService>(std::make_shared<BatteryDevice>("core"));
        check(polyglue::ServiceRegistry::contains<DeviceService>());
        check(device->deviceName() == "core");

        polyglue::ServiceRegistry::set<DeviceService>(std::make_shared<BatteryDevice>("platform"));
        check(device->deviceName() == "platform");

        polyglue::ServiceRegistry::clear<DeviceService>();
        check(failure([&] { device->deviceName(); }) == POLYGLUE_MISSING_SERVICE);
    }

    // Observers hear every set, clear and notify, and read the new data through the service's methods.
    void observeChanges() {
        const auto battery = std::make_shared<BatteryDevice>("sensor");
        const auto device = polyglue::ServiceRegistry::get<DeviceService>();
        std::atomic<std::int32_t> seen{-1};
        std::atomic<int> signals{0};

        auto observation = polyglue::ServiceRegistry::observe<DeviceService>([&] {
            signals.fetch_add(1);

            if (polyglue::ServiceRegistry::contains<DeviceService>()) {
                seen.store(device->batteryLevel());
            }
        });

        polyglue::ServiceRegistry::set<DeviceService>(battery);
        check(signals.load() == 1 && seen.load() == 100);

        battery->drain(25);
        check(signals.load() == 2 && seen.load() == 75);

        polyglue::ServiceRegistry::clear<DeviceService>();
        check(signals.load() == 3);

        observation.close();
        polyglue::ServiceRegistry::set<DeviceService>(battery);
        check(signals.load() == 3);
        polyglue::ServiceRegistry::clear<DeviceService>();
    }

    void callAsyncService() {
        polyglue::ServiceRegistry::set<Downloader>(std::make_shared<EchoDownloader>());
        const auto downloader = polyglue::ServiceRegistry::get<Downloader>();
        check(downloader->fetch("a.txt").get() == "downloaded a.txt");
        polyglue::ServiceRegistry::clear<Downloader>();
    }
};

}  // namespace devices::example

int main() {
    devices::example::RegistryExample example;
    example.run();
    return 0;
}
