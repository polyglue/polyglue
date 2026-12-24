#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <mutex>
#include <polyglue/host-attachment.hpp>
#include <polyglue/service-registry.hpp>
#include <polyglue/weak-ref.hpp>
#include <source_location>
#include <string>
#include <utility>

#include "devices.hpp"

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

// A device of another host of the app, such as the JVM, which has an attachment of its own.
class ForeignDevice {
   public:
    explicit ForeignDevice(polyglue::detail::HostAttachment& host) {
        polyglue::detail::RuntimeCall runtime;
        polyglue::abi::Token scope{};
        runtime.require(host.scope(nullptr, scope));
        runtime.require(devices_device_service_bind(scope, &table, this, ignore, &storedOwner));
        runtime.require(polyglue_service_set(devices_device_service_service_key(), storedOwner, runtime.details()));
    }

    ~ForeignDevice() { (void)polyglue_provider_release(storedOwner, nullptr); }

    ForeignDevice(const ForeignDevice&) = delete;
    ForeignDevice& operator=(const ForeignDevice&) = delete;

    std::shared_ptr<DeviceService> receive() const { return polyglue::detail::ServiceTraits<DeviceService>::reference(storedOwner); }

    int calls() const noexcept { return storedCalls; }

   private:
    static polyglue::abi::Status POLYGLUE_CALL deviceName(void* cookie, devices_device_service_device_name_submit submit, void* resultCookie, polyglue::abi::ErrorDetails**) noexcept {
        ++static_cast<ForeignDevice*>(cookie)->storedCalls;
        return submit(resultCookie, {nullptr, 0});
    }

    static polyglue::abi::Status POLYGLUE_CALL batteryLevel(void* cookie, std::int32_t* result, polyglue::abi::ErrorDetails**) noexcept {
        *result = ++static_cast<ForeignDevice*>(cookie)->storedCalls;
        return polyglue::Status::Ok;
    }

    static void POLYGLUE_CALL ignore(void*) noexcept {}

    static constexpr devices_device_service_table table{{polyglue::abi::abiVersion, sizeof(devices_device_service_table)}, deviceName, batteryLevel};

    polyglue::abi::Token storedOwner{};
    int storedCalls = 0;
};

class RegistryExample {
   public:
    void run() {
        lastSetWins();
        observeChanges();
        callAsyncService();
        closeEndsHeldReferences();
        closeWaitsForItsObjects();
        std::puts("C++ service slots passed");
    }

   private:
    static void check(bool condition, std::source_location location = std::source_location::current()) {
        if (!condition) {
            std::fprintf(stderr, "Check failed at line %u\n", static_cast<unsigned>(location.line()));
            std::abort();
        }
    }

    static polyglue::Status failure(auto&& action) {
        try {
            action();
        } catch (const polyglue::RuntimeError& error) {
            return error.status();
        }

        return polyglue::Status::Ok;
    }

    // A service obtained before any layer sets it reaches whichever implementation was set last, and clearing never restores an earlier one.
    void lastSetWins() {
        const auto device = polyglue::ServiceRegistry::get<DeviceService>();
        check(!polyglue::ServiceRegistry::contains<DeviceService>());
        check(failure([&] { device->deviceName(); }) == polyglue::Status::MissingService);

        polyglue::ServiceRegistry::set<DeviceService>(std::make_shared<BatteryDevice>("core"));
        check(polyglue::ServiceRegistry::contains<DeviceService>());
        check(device->deviceName() == "core");

        polyglue::ServiceRegistry::set<DeviceService>(std::make_shared<BatteryDevice>("platform"));
        check(device->deviceName() == "platform");

        polyglue::ServiceRegistry::clear<DeviceService>();
        check(failure([&] { device->deviceName(); }) == polyglue::Status::MissingService);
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

    // Closing C++ ends every reference C++ still holds, so none of them reaches another language again, and a later use attaches C++ again.
    void closeEndsHeldReferences() {
        polyglue::detail::HostAttachment host([](void*) noexcept -> std::uint8_t { return 1; });

        {
            const ForeignDevice foreign(host);
            const auto device = foreign.receive();
            const auto service = polyglue::ServiceRegistry::get<DeviceService>();
            const auto downloader = polyglue::ServiceRegistry::get<Downloader>();
            const polyglue::WeakRef<DeviceService> weak(device);
            check(device->batteryLevel() == 1 && service->batteryLevel() == 2 && weak.lock() != nullptr);

            polyglue::ServiceRegistry::close(std::chrono::milliseconds(0));
            check(failure([&] { device->batteryLevel(); }) == polyglue::Status::ClosedAttachment);
            check(failure([&] { service->batteryLevel(); }) == polyglue::Status::ClosedAttachment);
            check(failure([&] { downloader->fetch("a.txt").get(); }) == polyglue::Status::ClosedAttachment);
            check(failure([&] { weak.lock(); }) == polyglue::Status::ClosedAttachment);
            check(failure([&] { polyglue::WeakRef<DeviceService>{device}; }) == polyglue::Status::ClosedAttachment);
            check(foreign.calls() == 2);

            check(foreign.receive()->batteryLevel() == 3 && polyglue::ServiceRegistry::contains<DeviceService>());
            check(failure([&] { device->batteryLevel(); }) == polyglue::Status::ClosedAttachment);
        }

        check(host.close(0) == polyglue::Status::Ok);
    }

    // Closing C++ takes its services at once and waits for the objects other languages still hold.
    void closeWaitsForItsObjects() {
        check(failure([] { polyglue::ServiceRegistry::close(std::chrono::milliseconds(-1)); }) == polyglue::Status::InvalidArgument);
        const auto battery = std::make_shared<BatteryDevice>("kept");
        polyglue::ServiceRegistry::set<Downloader>(std::make_shared<EchoDownloader>());
        const auto held = polyglue::detail::ServiceTraits<DeviceService>::bind(polyglue::detail::Runtime::attachment(), battery);

        check(failure([] { polyglue::ServiceRegistry::close(std::chrono::milliseconds(0)); }) == polyglue::Status::DrainPending);
        check(!polyglue::ServiceRegistry::contains<Downloader>());
        check(failure([&] { polyglue::ServiceRegistry::set<DeviceService>(battery); }) == polyglue::Status::ClosedAttachment);

        check(polyglue_provider_release(held, nullptr) == polyglue::Status::Ok);
        polyglue::ServiceRegistry::close(std::chrono::milliseconds(0));
        polyglue::ServiceRegistry::set<DeviceService>(battery);
        polyglue::ServiceRegistry::close(std::chrono::milliseconds(0));
        check(!polyglue::ServiceRegistry::contains<DeviceService>());
    }
};

}  // namespace devices::example

int main() {
    devices::example::RegistryExample example;
    example.run();
    return 0;
}
